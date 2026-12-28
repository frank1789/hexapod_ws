# Area C: voxelizzare uno splat gaussiano (occupazione e percorribilità)

Ricerca del 28 dicembre 2026. **[V]** letto oggi sulla fonte primaria, **[NV]** non verificato (è
detto che cosa è stato letto), **[S]** ragionamento o stima mia. Nessun benchmark è stato eseguito.

## In breve

1. Voxelizzare uno splat è un problema già risolto da un tool MIT: `splat-transform` di PlayCanvas
   scrive un octree sparso di voxel solidi, con calcolo su GPU via WebGPU [V]. Non serve scriverlo.
2. Per **pianificare**, lo splat è una sorgente di geometria peggiore della depth da cui nasce.
   Brush, quello previsto in `TODO.md`, non ha una loss di depth: nessuna traccia nel codice di
   `main` del 22/12 [V, ricerca testuale nel clone]. Uno splat così è supervisionato solo dal colore
   [S].
3. Una griglia di una stanza è piccola (pochi MB anche a 2 cm): basta una griglia densa a tre stati.
   OpenVDB, hashing e compute shader non sono necessari a questa scala [S].

## 1. Metodi: da gaussiane a occupazione

| Metodo | Come | Pro | Contro |
|---|---|---|---|
| Centri nei voxel | un voxel è pieno se contiene una media (con soglia di opacità) | banale, O(N) | buchi sulle superfici uniformi, floater interi. Usato da FOCI solo come inizializzazione [V](https://arxiv.org/html/2611.33380) |
| Impronta dell'ellissoide (AABB o 1-3 sigma) | marca i voxel coperti | conservativo | gonfia gli ostacoli; il taglio in sigma va tarato. Splat-Nav usa 1 sigma perché concorda meglio con la depth [V](https://arxiv.org/html/2403.02751v3) |
| Densità pesata dall'opacità, con soglia | somma `opacity * exp(-d²/2)`, poi Beer-Lambert | le gaussiane si sommano, i floater deboli spariscono | dipende da due soglie |
| Campioni casuali dalle gaussiane | nuvola, poi voxel | riusa OctoMap o Bonxai | rumoroso, senza raggi non dà spazio libero [S] |
| Depth renderizzata dallo splat, poi TSDF | come 2DGS | dà libero e ignoto per raggio | errori dello splat più fusione; costa un renderer |
| Splat "a superficie" (2DGS, GOF, SuGaR, MILo) | mesh, poi voxel | geometria migliore | riaddestramento con altro software |

**Il metodo di riferimento, letto nel sorgente.** `splat-transform` 3.13.1 (2/12/2026, MIT, Node 22+)
[V](https://registry.npmjs.org/@playcanvas/splat-transform) divide la griglia in blocchi 4x4x4, sceglie
con un BVH su CPU le gaussiane che li toccano e in un compute shader WGSL calcola, nel punto del
voxel più vicino al centro di ogni gaussiana (entro l'AABB a 3 sigma),
`sigma = sum(opacity * exp(-0.5 * d²))`. Il voxel è solido se `1 - exp(-sigma) >= 0.1`
(`--voxel-opacity`) [V](https://github.com/playcanvas/splat-transform/blob/main/src/lib/gpu/gpu-voxelization.ts).
Dimensione di default 5 cm. Ha `--filter-cluster` e `--filter-floaters`, riempimento dell'esterno o
del suolo e `--voxel-carve`, che scava lo spazio navigabile con una capsula a partire da un punto;
può emettere una mesh di collisione GLB [V](https://github.com/playcanvas/splat-transform).
L'uscita `.voxel.json` + `.voxel.bin` richiede la GPU; `-g cpu` disattiva le funzioni GPU-only, e il
README non dice chiaramente se la voxelizzazione ne faccia parte [V]. Nessun tempo pubblicato [V].

Due conseguenze [S]. Con soglia 0,1 basta **una** gaussiana con opacità sopra 0,105 per riempire un
voxel: i floater contano. E il formato dice solo "solido": **non conosce l'ignoto**; riempimenti e
carve sono euristiche per videogiochi, che possono dichiarare percorribile un vano mai osservato.

### Superfici allineate

- **2DGS**: su RTX 3090, 5,5 min a 15k iterazioni e 10,9 a 30k su DTU; mesh da depth renderizzata
  fusa in TSDF (Open3D, voxel 0,004, unità di scena); dichiara difficoltà con vetro e
  semitrasparenze [V](https://arxiv.org/html/2403.17888).
- **GOF**: estrae l'insieme di livello dell'opacità con Marching Tetrahedra, senza TSDF
  [V](https://arxiv.org/abs/2404.10772).
- **MILo**: su RTX 4090, 10-17 GB di VRAM, 25-50 min (versione densa fino a 2 h)
  [NV, sintesi di ricerca di [arXiv 2506.24096](https://arxiv.org/pdf/2506.24096)]: non sta in 8 GB.
- Le licenze di 2DGS, SuGaR e MILo non sono riconosciute da GitHub [V, API]; vanno lette prima
  dell'uso (ricordo clausole non commerciali [NV]). `gsplat` è Apache-2.0 [V].

## 2. Navigazione negli splat: che cosa è stato misurato

| Lavoro | Che fa | Misure | Nota |
|---|---|---|---|
| [Splat-Nav](https://arxiv.org/html/2403.02751v3) (T-RO 2025) | collisioni ellissoide-ellissoide, griglia binaria dagli AABB per il primo percorso | RTX 4090 + i9-13900K: ripianifica a 2 Hz; 100-525k gaussiane [V] | "non può evitare un ostacolo assente dalla scena" |
| [SAFER-Splat](https://arxiv.org/html/2409.09868) (ICRA 2025) | barriera di controllo sulle gaussiane, mappa online | RTX 4090 fuori bordo, 15 Hz, 150-500k gaussiane [V] | codice MIT ma fermo dal 9/5/2025 [V] |
| [FOCI](https://arxiv.org/html/2611.33380) | ottimizzazione di traiettoria, anche ANYmal | i7-8750H + RTX 2070: soluzione 0,45-2,1 s [V] | pianifica solo il corpo, non gli appoggi |
| [2DGS-Planner](https://arxiv.org/html/2610.11752) (ott. 2026) | interroga lo splat rasterizzando | RTX 4090: batte un ESDF da depth *renderizzata* (48/50 contro 38/50) [V] | i raggi non osservati non valgono come liberi; restano falsi "sicuri" |
| [GaussNav](https://arxiv.org/abs/2403.11625) | ricerca di un oggetto da immagine | SPL da 0,347 a 0,578 su HM3D [V] | non riguarda l'occupazione |
| [GOFusion](https://arxiv.org/html/2610.25261) (ott. 2026) | va al contrario: submap di occupazione che inizializzano le gaussiane | circa 30-35 FPS su RTX 4090 [V] | l'occupazione viene dai sensori |
| [Splatblox](https://arxiv.org/abs/2511.18525) | ESDF di percorribilità da LiDAR + immagini, quadrupede | [NV, solo abstract da ricerca] | richiede LiDAR |
| [splat-navmap](https://github.com/guilhem0908/splat-navmap) (MIT) | griglie 2D dalle gaussiane contro geometria esatta | vedi sotto [V] | gaussiane **sintetiche**, non addestrate |

`splat-navmap` è il confronto più utile: 1000 coppie start-goal, robot di raggio 0,20 m, celle da
5 cm. Contando i centri a soglia 0,3: IoU 0,73, 1,8 % di percorsi in collisione; a soglia 0,5 le
collisioni salgono al 28,8 %. Accumulando l'impronta a 0,5: IoU 0,65, collisioni 1,6 %. L'IoU non
predice la qualità del piano. E una banda di quote che parte da 0 o 2 cm dal pavimento ha reso
**irraggiungibili il 100 % delle coppie** (serve partire da 5 cm). Per un robot che al più supera
2-4 cm (`00-sintesi.md`) questo è il dato peggiore: gli ostacoli che contano stanno nel rumore del
pavimento [S, con il limite che i dati sono sintetici].

## 3. Guasti noti

- **Floater**: blocchi nel vuoto. Rimedi: soglia, numero minimo di gaussiane per voxel (una demo ne
  chiede tre [V](https://github.com/rsasaki0109/robot-navigation)), componente connessa dal punto di
  partenza, carve con i raggi delle camere [S].
- **Semitrasparenze**: vetro e specchi diventano buchi o stanze fantasma [V per 2DGS, S per il resto].
- **Densità non è solidità**: 3DGS densifica il dettaglio fine e non garantisce l'interno
  [V](https://arxiv.org/html/2611.33380). Pareti e pavimenti senza texture hanno poche gaussiane
  grandi e mal piazzate [S].
- **Ignoto non è libero**. Lo splat non contiene l'informazione "qui nessun raggio è passato". La si
  ricostruisce solo dalle pose: ray casting dalle camere (fino alla depth misurata, non oltre). Tre
  stati, sempre: libero, occupato, ignoto. Il pianificatore tratta l'ignoto come non percorribile.
- **Scala e gravità**: lo splat è metrico solo se addestrato con pose metriche (RTAB-Map). Uno scarto
  di 1° in pitch vale 5 cm a 3 m [S].
- **Staticità**: lo splat fotografa il passato.

## 4. Strutture dati e librerie

| Libreria | Versione, licenza | ROS 2 Jazzy | CPU/GPU, incrementale | Giudizio |
|---|---|---|---|---|
| Griglia densa propria | nessuna dipendenza | messaggio proprio | CPU, sì | **basta per una stanza** |
| [Bonxai](https://github.com/facontidavide/Bonxai) | 0.8.0 (29/9/2026), MPL-2.0 [V] | non in rosdistro [V]; il repo ha `bonxai_ros` con server di occupazione [V, clone] | CPU, sì | **scelta per la depth**: mappa probabilistica con ignoto, stessi default di OctoMap |
| [OctoMap](https://github.com/OctoMap/octomap) | 2.0.1 upstream (27/11/2026) [V]; BSD [NV] | sì, con `octomap_msgs` 2.0.1 [V rosdistro] | CPU, sì | standard, più lento |
| [nvblox](https://github.com/nvidia-isaac/nvblox) core | v0.0.10, Apache-2.0 (`LICENSE.md`) [V] | nessun pacchetto in rosdistro [V] | CUDA 11.4-13.2, compute capability >= 7.5 [V](https://nvidia-isaac.github.io/nvblox/public/pages/installation.html) | la 2080 Super (Turing, 7.5 [NV, catalogo NVIDIA non riletto]) rientra; il wrapper Isaac ROS no (Ampere) |
| [OpenVDB/NanoVDB](https://github.com/AcademySoftwareFoundation/openvdb) | 14.0.0, Apache-2.0 [V] | solo `openvdb_vendor` dentro STVL | CPU; NanoVDB anche GPU | sovradimensionato |
| [VDBFusion](https://github.com/PRBonn/vdbfusion) | 0.1.6 (2022), push 1/2025, MIT [V] | no | CPU, TSDF | poco mantenuto |
| voxblox, [wavemap](https://github.com/ethz-asl/wavemap) | wavemap 2.2.1 (12/2024), BSD-3 [V] | no (solo fork di terzi) [NV] | CPU | scartati, come in `03` |

Benchmark Bonxai contro OctoMap dal README, hardware non dichiarato e "da prendere con le pinze":
aggiornamento 851 µs contro 3824 [V].

**Correzioni alla ricerca precedente.** `03-terreno-navigazione.md` dice che la licenza di `nvblox`
non è riconosciuta e che con RTX 20xx nvblox è escluso: il file di licenza è Apache-2.0 e la libreria
accetta Turing; l'esclusione vale per il wrapper Isaac ROS. Compilazione non provata.

nvblox misurato (voxel 5 cm, dataset Replica, desktop/laptop/Jetson): TSDF 0,4/0,6/1,6 ms per frame,
ESDF 1,9/3,6/8,4 ms; voxblox su CPU: ESDF 163/292/232 ms
[V](https://arxiv.org/html/2311.00626v2).

## 5. Complessità e tempi

**Dimensioni** (stanza 6 x 5 x 2,5 m), calcolo [S]:

| Voxel | Celle | Densa a 2 bit |
|---|---|---|
| 5 cm | 600 000 | 150 kB |
| 2 cm | 9,4 milioni | 2,3 MB |

**Voxelizzare lo splat** costa O(N gaussiane x voxel coperti). Ipotesi [S]: 0,5-2 M gaussiane,
20-60 coppie gaussiana-voxel a 2 cm (5-20 a 5 cm), 10 ns a coppia su un core desktop e 30 ns su
N5105. Non sono misure; le gaussiane grandi possono dominare.

| Macchina | 2 cm | 5 cm |
|---|---|---|
| Desktop, 8 core | 0,02-0,2 s | sotto 0,05 s |
| N5105, 4 core | 0,1-1 s | 0,03-0,3 s |
| RTX 2080 Super | millisecondi di shader; domina caricare il PLY e il BVH su CPU | idem |

Il collo di bottiglia non è la voxelizzazione ma **l'addestramento** (minuti o più, solo sulla
workstation). Ottimizzare la voxelizzazione prima di averla misurata va contro la regola 8.

**Integrare la depth** con ray casting (CPU) [S]: 424x240 sono 102 000 raggi, fino a 150 passi a 2 cm,
circa 15 milioni di visite per frame: troppo per il N5105 a 15 Hz. Con un pixel su 4 e voxel da 5 cm
sono circa 1,5 milioni, 10-50 ms: praticabile a 5 Hz.

## 6. Compute shader in Godot o nodo C++?

- Compatibility (quello del progetto) **non ha** compute shader né `RenderingDevice`; il Web supporta
  solo Compatibility [V](https://docs.godotengine.org/en/stable/tutorials/rendering/renderers.html).
  `create_local_rendering_device()` restituisce `null` con OpenGL e **in headless**
  [V](https://docs.godotengine.org/en/stable/classes/class_renderingserver.html).
- Passare a Forward+ sui soli export desktop è possibile, ma divide il client in due, rende il
  calcolo non testabile headless e va gestito il TDR di Windows
  [V per il TDR](https://docs.godotengine.org/en/stable/tutorials/shaders/compute_shaders.html).
- **Raccomandazione [S]: calcolare in ROS o in un tool a riga di comando sulla workstation; Godot
  disegna soltanto.** Flusso: bag -> pose RTAB-Map -> (a) Brush -> PLY -> `splat-transform`;
  (b) depth -> nodo C++ -> `voxel_map` -> gateway -> Godot. Tutto a senso unico, la regola di sola
  lettura resta intatta.

**Se un giorno Godot dovesse restituire risultati**: mai dal gateway. Un processo separato e una
porta separata, che accetti un solo tipo di messaggio e pubblichi solo
`/offboard/voxel_map`, con limiti di dimensione, timestamp, ID della mappa sorgente, ACL Tailscale e
un test sul grafo ROS come `test_gateway_node`. Rischio: una mappa falsa o vecchia che dichiara
"libero" muove il robot quanto un `joint_command`. Quindi solo consultiva: il remoto può aggiungere
ostacoli, mai cancellare quelli visti a bordo.

## 7. Che cosa serve a un esapode

- **Appoggi e gradini**: 2,5D, per cella quota (float), rugosità, altezza libera sopra, stato noto.
  Celle da 2 cm, locali, **dalla depth fresca** (`elevation_mapping`/FastDEM, vedi `03`). Un voxel da
  2 cm quantizza a ±1 cm, metà del gradino superabile: per l'altezza di passo non usare voxel [S].
- **Percorso nella stanza**: occupazione 2D con gonfiamento, ricavata dalla banda di quote del corpo.
- **3D vero**: solo per sottopassi, più piani o il pathfinding 3D richiesto in Godot. 5 cm bastano.

**Messaggi ROS.** `grid_map_msgs/GridMap` (layer `elevation`, `clearance`, `known`);
`nav_msgs/OccupancyGrid` per Nav2 (-1 = ignoto); `octomap_msgs/Octomap` per RViz e MoveIt;
`nvblox_msgs` (`VoxelBlockLayer`, `DistanceMapSlice`) solo se si usa nvblox
[V](https://github.com/NVIDIA-ISAAC-ROS/isaac_ros_nvblox/tree/main/nvblox_msgs/msg). Per il dashboard
conviene un messaggio proprio, con soli campi primitivi come gli altri di `hexapod_msgs`:

```
# hexapod_msgs/msg/VoxelMap (proposta)
builtin_interfaces/Time stamp
float32 resolution
float32 origin_x
float32 origin_y
float32 origin_z
uint16 size_x
uint16 size_y
uint16 size_z
uint8 source        # 0 depth, 1 splat
uint8[] data        # 2 bit per voxel: unknown, free, occupied; x fastest
```

**Verso Godot**: frame binario del gateway con intestazione uguale ai campi e `data` in zstd, che
Godot decomprime nativamente [NV, non riletto]. Una stanza a 5 cm sta in decine di kB [S]; si invia al
cambio, non a frequenza fissa. Godot disegna solo i voxel di superficie con `MultiMeshInstance3D`.
Per gli aggiornamenti incrementali, in seguito: blocchi 8x8x8 (128 byte) con indice.

## 8. Lo splat contro la depth

La depth dà quote metriche, raggi (quindi spazio libero) e funziona in tempo reale su CPU. L'errore
dichiarato della D455 è sotto il 2 % a 4 m
[NV, sintesi di ricerca della [pagina Intel](https://www.intel.com/content/www/us/en/products/sku/205847/intel-realsense-depth-camera-d455/specifications.html)],
con crescita circa quadratica con la distanza [S]. Lo splat è peggiore quando: è addestrato solo sul
colore; le superfici sono uniformi, lucide o viste da pochi angoli; la scena è cambiata; serve sapere
che cosa è ignoto. Può aggiungere: l'aspetto fotorealistico per l'operatore, geometria dove il colore
vede e la depth no (oltre portata, entro la zona cieca se già vista) e superfici più continue. Con
depth supervisionata (DN-Splatter) la geometria migliora molto rispetto a 2DGS
[NV, sintesi di ricerca di [arXiv 2403.17822](https://arxiv.org/pdf/2403.17822)], ma **non ho trovato**
un confronto controllato con la TSDF della depth grezza.

## 9. Raccomandazione

**Preferita: geometria dalla depth + pose; lo splat per guardare.** Nodo C++ con Bonxai (o griglia
densa propria), tre stati, `VoxelMap` e `GridMap`; splat mostrato in Godot, mai letto dal planner.

Esperimento di un giorno (workstation, D455 a mano, nessun robot in moto): registrare una stanza con
scatole misurate di 3, 5 e 10 cm, gambe di sedia e un muro bianco; pose con RTAB-Map; riprodurre il
bag in `bonxai_server` a 5 e 2 cm. Metriche: errore di quota delle scatole, quota del pavimento
(95° percentile), celle del pavimento marcate occupate, tempo per frame e CPU sul N5105. Si scarta se:
pavimento oltre ±2 cm, oppure più dell'1 % di celle libere marcate occupate, oppure meno di 5 Hz sul
N5105 a 5 cm.

**Riserva: voxelizzare lo splat offline** con `splat-transform` sulla workstation, poi fondere lo
spazio libero dai raggi delle pose (nessuna cella "libera" senza un raggio di depth).

Esperimento di un giorno, stesso bag: Brush, poi `splat-transform` a 5 e 2 cm con soglie 0,1, 0,3 e
0,5, con e senza filtri floater. Metriche: tempo e memoria, falsi liberi e falsi occupati contro la
griglia da depth e le misure a metro. Si scarta se: più dello 0,5 % delle celle occupate di
riferimento risulta vuota nella banda del corpo, oppure le scatole da 5 cm non sono distinguibili dal
pavimento, oppure il tool non gira su Vulkan sulla 2080 Super.

Le soglie dei due esperimenti sono proposte mie [S].

## 10. Domande aperte

| Domanda | Come si chiude |
|---|---|
| `splat-transform` gira headless su Linux con la 2080 Super? Quanto impiega? | secondo esperimento |
| `bonxai_ros` compila su Jazzy e regge sul N5105? | primo esperimento |
| Brush in 8 GB su una stanza; formato di esportazione e assi | prova, con un oggetto di misura nota |
| Quanto è peggiore uno splat RGB rispetto alla depth, in casa | confronto dei due esperimenti |
| `nvblox` core compila sulla 2080 Super | build in container, solo se la CPU non basta |
| La workstation può ospitare un container ROS (Linux o solo Windows)? | chiedere al proprietario |

## Proposte per TODO.md

```
Voxel map and traversability:
- [ ] Record one room by hand: colour, aligned depth, poses, measured boxes of 3, 5, 10 cm
- [ ] Voxelise depth and poses with Bonxai; three states: unknown, free, occupied
- [ ] Measure floor error, false occupied, and time per frame on the station
- [ ] Voxelise a Brush splat of the same room with splat-transform on the workstation
- [ ] Score the splat grid against the depth grid before any planner reads it
- [ ] Add hexapod_msgs/VoxelMap and a zstd binary frame to the gateway protocol
- [ ] Draw the voxel map in Godot; no computing in the viewer
- [ ] Keep footholds on a fresh 2.5D elevation map, never on the splat
```

## Riga per STATUS.md

| Area | State | Note |
|---|---|---|
| Voxel map / splat occupancy | Research | Geometry from depth for planning; splat voxelised offline as a comparison; nothing measured |
