# Area F: voxelizzare uno splat che arriva a pezzi

28 dicembre 2026. **[V]** letto oggi sulla fonte primaria; **[NV]** non verificato; **[S]** ragionamento
o stima mia; **[M]** misurato oggi con un prototipo mio (vedi §3), mai con `splat-transform`. Estende
C, B e D; dove li corregge è detto.

## In breve

1. Il video descrive bene l'algoritmo, ma alcuni dettagli cambiano il progetto: la «capsula» è una
   **scatola**, il carve **tappa le buche** più strette del robot, la mesh predefinita non è a
   rettangoli.
2. Lo stesso algoritmo **esiste già in GDScript per Godot**: GDGS 3.1.0+, il plugin che B
   raccomanda per disegnare. Gli allegati non lo dicono. Non è incrementale.
3. Si può rendere incrementale con risultato **identico** al ricalcolo completo: nel prototipo, 16
   modifiche su 16, a 24-210 ms contro 980-1340 ms a 2 cm sull'N5105 [M].
4. La GPU non è indispensabile: l'intera stanza (1,59 M gaussiane, 2 cm) costa 5,6 s di
   accumulo in JavaScript su **un** core dell'N5105 [M].
5. Oggi nessuno produce uno splat a pezzi (B). Prima si prova il ricalcolo completo; l'incrementale si
   costruisce solo se quello è troppo lento (regola 8 del progetto).

## Parte 1. Che cosa fa davvero lo strumento

Sorgente: clone di [splat-transform](https://github.com/playcanvas/splat-transform), MIT, versione
**3.13.1 del 2/12/2026** [V]. I percorsi sono relativi a
[`src/lib/`](https://github.com/playcanvas/splat-transform/tree/v3.13.1/src/lib).

### Storia [V, tag e commit]

| Versione | Data | Che cosa |
|---|---|---|
| 1.8.0 | 24/2/2026 | octree sparso di voxel |
| 1.9.2 | 19/3/2026 | mesh di collisione |
| 1.10.0 | 24/3/2026 | semplificazione con capsula |
| 2.0.0 | 27/4/2026 | griglia sparsa, riempimento esterno e del suolo, filtri su GPU |
| 2.0.4 | 5/5/2026 | mesh `faces` |
| 3.1.0 | 16/7/2026 | meno memoria, limiti espliciti |

### I passi, dal codice [V]

**1. Densità** ([`gpu/gpu-voxelization.ts`](https://github.com/playcanvas/splat-transform/blob/v3.13.1/src/lib/gpu/gpu-voxelization.ts)).
Blocchi di 4x4x4 voxel; un BVH su CPU trova le gaussiane di ogni gruppo di 16³ blocchi. Per voxel:

```
sigma = Σ opacity · exp(-0.5 · d²)      d = Mahalanobis, nel punto del voxel più vicino al centro
solido se 1 - exp(-sigma) >= 0.1        cioè sigma >= 0.105
```

Il taglio è la scatola allineata agli assi che contiene la scatola ruotata a 3 sigma
(`data-table/gaussian-aabb.ts`). La scala entra solo in `d`: nessuna normalizzazione per volume. La
somma si ferma a sigma = 7. Usare il punto più vicino, non il centro, **gonfia** le superfici fino a un
voxel [S].

**2. Pulizia** (`voxel/block-cleanup.ts`). Toglie i voxel senza alcun vicino sulle 6 facce e riempie
quelli con tutti e 6 pieni. Solo singoli voxel: un floater di due voxel resta. Per i floater c'è
`--filter-cluster`, che lavora prima, a voxel di 1 m.

**3. Esterno** (`voxel/fill-exterior.ts`). Dilata i solidi (1,6 m di default), allaga dal bordo, dilata
di nuovo il visitato, unisce. Se il seme è raggiungibile da fuori, **salta il passo** e lo scrive solo
nel log.

**3b. Suolo** (`voxel/fill-floor.ts`). Dilata in XZ, risale ogni colonna fino al primo solido,
ridilata, unisce. Una colonna vuota diventa un pilastro fino in cima.

**4. Carve** (`voxel/carve.ts`). Dilata i solidi di `ceil(r/v)` in X e Z e `ceil(h/2v)` in Y; allaga dal
seme sui 6 vicini; ridilata il raggiunto; **tutto il resto diventa solido**. Le dilatazioni sono
separabili per asse (`gpu/shaders/dilation.ts`): l'elemento è un parallelepipedo. Default h 1,6 m,
r 0,2 m. Il seme è `--seed-pos`, default `0,0,0`; se è bloccato cerca la cella libera più vicina entro
due volte l'ingombro, altrimenti salta il carve con un avviso.

**5. Mesh** (`writers/collision-glb.ts`). Default `smooth`: marching cubes più fusione senza perdita dei
triangoli complanari. `faces`: rettangoli greedy, divisi agli spigoli per evitare giunzioni a T. Il GLB
contiene solo posizioni float32 e indici uint32.

**6. Octree** ([formato 1.1](https://developer.playcanvas.com/user-manual/splat-transform/voxel-format/)).
`.voxel.json` con limiti, risoluzione e conteggi; `.voxel.bin` con due array uint32: nodi
(8 bit di maschera figli, 24 bit di indice) e maschere a 64 bit delle foglie 4³. Al più 16,7 M di
foglie miste. Chi legge tratta l'esterno della griglia come **solido**.

### Parametri [V, README e `src/cli/index.ts`]

| Opzione | Default |
|---|---|
| `--voxel-size` | 0.05 |
| `--voxel-opacity` | 0.1 |
| `--voxel-external-fill [size]` | spento; 1.6 se senza valore |
| `--voxel-floor-fill [size]` | spento; 1.6 |
| `--voxel-carve [h,r]` | spento; 1.6,0.2 |
| `--seed-pos x,y,z` | 0,0,0 |
| `--collision-mesh [smooth\|faces]` | spento; `smooth` |
| `--filter-cluster [res,op,min]` | spento; 1.0,0.999,0.1 |
| `--filter-floaters [size,op,min]` | spento; 0.05,0.1,1/255 |

### Su che cosa gira [V]

WebGPU compute dentro Node, con Dawn dal pacchetto npm `webgpu` 0.6.2 (`src/cli/node-device.ts`).
Su Linux passa da Vulkan. **La voxelizzazione non ha un percorso CPU**: `writeVoxel` fallisce senza
dispositivo e `-g cpu` è incompatibile. Questo chiude il dubbio lasciato aperto da C. Allagamenti,
pulizia e mesh girano invece in JavaScript su CPU; su GPU ci sono densità e dilatazioni. La pagina di
`node-webgpu` cita lavapipe come adattatore software; non provato.

### Tempi pubblicati

Quasi nulla, e mai con l'hardware dichiarato [V]:

- [PR #220](https://github.com/playcanvas/splat-transform/pull/220) (30/4/2026): 4,21 M di gaussiane,
  suolo più carve, **circa 12 minuti, 10,4 GB**, `.bin` da 27,8 MB. Precede le ottimizzazioni di
  maggio e luglio; dimensione del voxel non detta.
- [PR #224](https://github.com/playcanvas/splat-transform/pull/224): picco della voxelizzazione da 1,52
  a 1,21 GB.
- Oggi una griglia modificabile stimata oltre 1 GiB è rifiutata con un errore (`write-voxel.ts`).

### Il video contro il codice

| Il video dice | Il codice fa |
|---|---|
| ogni voxel somma la densità intorno | sì, ma valutata nel punto più vicino, con taglio a 3 sigma e Beer-Lambert |
| via i voxel solitari, chiusi i buchi piccoli | solo singoli voxel |
| l'allagamento esterno rende solido il fuori | solo se il seme non è raggiungibile; altrimenti nulla |
| una capsula si espande | una **scatola**; r = 0,24 m ha una semidiagonale di 0,34 m |
| il carve scava la stanza | è un'**apertura morfologica**: anche le buche più strette della scatola diventano solide |
| facce fuse in rettangoli | solo con `faces`; il default è `smooth` |
| 10.000 triangoli, meno di 200 kB | coerente: circa 180 kB con indici uint32 [S] |
| JSON e BIN nascono sul server | li scrive anche la CLI |

Walk Mode usa poi una sua capsula vera, alta 1,5 m e di raggio 0,2 m
([`walk-controller.ts`](https://github.com/playcanvas/supersplat-viewer/blob/main/src/cameras/walk-controller.ts),
viewer 1.44.0, MIT) [V]. Non ho visto le immagini del video.

### Altre implementazioni

- **GDGS** ([repository](https://github.com/ReconWorldLab/godot-gaussian-splatting), MIT, 3.1.0 del
  16/7/2026) [V]: port in GDScript di tutto quanto sopra, con rettangoli o marching cubes, e uscita in
  `StaticBody3D` con `ConcavePolygonShape3D`. Accumulo su CPU o su `RenderingDevice` locale, con
  ripiego automatico. Limiti nel codice: 16,78 M di voxel (la stanza di §3 a 2 cm ne ha 17,0), 2 M di gaussiane (oltre, sottocampiona e
  compensa l'opacità). È pensato per l'editor; la pipeline non usa classi dell'editor, quindi può forse
  girare a runtime [S]. Allagamento e dilatazione sono cicli GDScript su griglia densa: lenti a 2 cm [S].
- **XGRIDS LCC** ([white paper](https://github.com/xgrids/LCCWhitepaper)) [V]: `collision.lci` tiene mesh
  e BVH **per lo stesso pezzo** in cui è diviso lo splat. Conferma le tessere; non dice come aggiornarle.
- **Arrival.Space** ([guida](https://codex.arrival.space/edit/3d-content/splats)) [V]: opacità minima e
  **scala massima** come filtri; al più 500 k indici e 10 MB. Lo splat a bassa risoluzione per la
  collisione l'ho visto solo in un riassunto [NV].
- **Spark**: nessuna voxelizzazione trovata [NV]. GaussianSplats3D: nulla di pertinente trovato [NV].
- **Splatblox** ([arXiv](https://arxiv.org/html/2511.18525)) [V]: ESDF aggiornato in linea, circa
  2 Hz su RTX 3070 portatile, 100 k gaussiane; non spiega come tratta le modifiche. **GOFusion**
  ([arXiv](https://arxiv.org/html/2610.25261)) [V]: occupazione dai sensori, non dalle gaussiane.

**Nessuna variante incrementale di questo algoritmo trovata.** La parte 2 è una proposta.

## Parte 2. Il disegno a flusso

### 1. Che cosa è locale e che cosa no

| Passo | Natura | Come diventa incrementale |
|---|---|---|
| Densità | locale, additiva | somma e sottrazione per tessera |
| Soglia e pulizia | locale, alone di 1 voxel | solo dove un bit cambia |
| Ostacoli gonfiati | locale, alone = ingombro del robot | ridilatare la zona sporca più l'alone |
| Raggiungibilità dal seme | **globale** | etichette per tessera, portali, union-find |
| Seconda dilatazione | locale | solo tessere in cui cambia il raggiunto |
| Mesh | locale | greedy per tessera |
| Riempimento esterno | globale | **eliminato** |
| Riempimento del suolo | per colonna | non serve in casa |

**Il riempimento esterno non serve al robot.** Esiste per impedire che il fuori sembri libero. Se
«fuori mappa» e «mai osservato» contano come bloccati, il carve dal robot dà lo stesso effetto senza
dilatazioni di 1,6 m [S].

### 2. L'algoritmo

Griglia hash di tessere da **32³ voxel** (0,64 m a 2 cm). Per tessera: accumulatore uint32 (128 KiB) e
bitmask da 4 KiB per solido, osservato, bloccato, raggiunto; etichette uint16 (64 KiB).

1. **Accumulo.** Ogni gaussiana aggiunge `round(opacity · exp(-0.5 d²) · 65536)`. Interi, quindi
   sottrarre la vecchia revisione è **esatto**: residuo zero in sei prove [M]. Tre condizioni: la vecchia
   tessera va conservata, la stessa implementazione deve sommare e sottrarre (CPU e GPU arrotondano
   diversamente [S]), e **mai fermarsi alla saturazione**. Il massimo visto è sigma = 134 [M]: uint16
   non basta. L'uscita anticipata del punto 1 vale quindi solo nel ricalcolo completo.
2. **Bit cambiati.** Solo i voxel che attraversano la soglia proseguono. Togliendo un cubo di 1,28 m con
   50 k gaussiane: 176 k voxel toccati, 45 k cambiati [M].
3. **Bloccato** = solido **o ignoto**, dilatato dell'ingombro. È il passo «erosione dello spazio
   libero». Una distance transform darebbe un cilindro vero; la scatola separabile costa meno e sbaglia
   per eccesso.
4. **Etichette.** Componenti connesse dentro ogni tessera sporca; per ogni faccia fra tessere, le coppie
   di etichette che si toccano (portali).
5. **Union-find** su tutto il grafo dei portali, rifatto da zero: 497 etichette e 998 archi per la
   stanza, 6 ms [M]. Non serve connettività dinamica: togliere un muro o aggiungerlo costa uguale.
6. **Raggiunto** = etichette nella componente del robot. Si ridilata e si rifà la mesh solo dove cambia.

**Bordi.** Nessuna cucitura nei voxel: una gaussiana scrive in tutte le tessere che copre. Le gaussiane
enormi vanno in una lista a parte, perché sporcano mezza mappa.

**Costo per aggiornamento**: O(coppie della tessera) + O(voxel sporchi più alone) + O(etichette totali).
Solo l'ultimo termine cresce con la mappa, ed è minuscolo. Il caso peggiore è una porta che si chiude:
le etichette costano poco, ma cambia la mesh di tutte le stanze staccate.

**Ricalcolo completo inevitabile** quando cambiano voxel, soglia, ingombro o origine, e dopo una chiusura
d'anello che sposta le pose. Conviene anche a intervalli, come verifica.

### 3. Le misure di oggi

Prototipo in Node 22, un thread, sull'N5105 a circa 2,1-2,3 GHz con altri processi attivi. Scena
pubblica `room` di [cakewalk/splat-data](https://huggingface.co/cakewalk/splat-data), 1,59 M di
gaussiane. **La scala non è metrica**: ho assunto 0,6 m per unità dalle altezze dei piani, quindi i
numeri valgono come ordine di grandezza. Volume 4,2 x 3,5 x 9,1 m.

| Accumulo | 5 cm | 2 cm |
|---|---|---|
| Voxel | 1,1 M | 17,0 M |
| Coppie, regola dello strumento | 54,8 M (40 a gaussiana) | 624 M (466 a gaussiana) |
| Tempo | 4,0 s | 36 s |
| Coppie, versione ridotta | 24 M | 252 M |
| Tempo | **0,85 s** | **5,6 s** |
| Solidi persi rispetto alla regola | 1,7% | 2,1% |

«Ridotta»: via le gaussiane con opacità sotto 0,02, scatola stretta sull'ellissoide, taglio vero a
3 sigma. **C stimava 20-60 coppie a 2 cm: sono circa dieci volte di più**, e l'1% delle gaussiane fa il
60-70% del lavoro.

| Passi globali, r 0,24 m, h 0,25 m | 5 cm | 2 cm |
|---|---|---|
| Dilata + allaga + ridilata | 114 ms | 1,62 s |
| Etichette, portali e union-find, tutto | 153 ms | 0,73 s |
| Una tessera modificata: aggiornare la raggiungibilità | 3-12 ms | **24-210 ms** |
| Lo stesso, da zero | 50-76 ms | 0,98-1,34 s |
| Voxel diversi fra i due metodi | 0 | 0 |
| Rettangoli, mesh intera / divisa in tessere | 8.379 / 10.024 | 34.056 / 38.403 |

Le modifiche erano sintetiche: tessera svuotata, o parete aggiunta. I tempi incrementali non
comprendono la seconda dilatazione né la mesh. La mia mesh greedy non corregge le giunzioni a T.

### 4. I parametri dell'esapode

| Dato | Valore | Fonte |
|---|---|---|
| Corpo | 20 x 15 x 5,4 cm | `TODO.md` [V] |
| Camera | 20 cm da terra | `TODO.md` [V] |
| Piedi a riposo, anteriori | (±0,139; ±0,139) m | `gait.yaml` [V] |
| Passo | 0,10 m | `gait.yaml` [V] |
| Alzata del piede | 0,03 m | `gait.yaml` [V] |

- **Raggio**: piede anteriore più mezzo passo = 0,234 m → **0,24 m**. È un raggio da campo libero: nei
  passaggi stretti il corpo è molto più piccolo, ma richiede un'andatura più raccolta che non esiste.
- **Altezza**: **0,25 m** con la camera [S].
- **Gradino**: 3 cm è quanto si *alza* il piede, non quanto si supera. Con margine, `agent_max_climb`
  **2 cm** finché non si misura.

**Voxel: 2 cm.** L'osservazione della sintesi è corretta. A 5 cm una sola cella di rumore è uno scalino
di 5 cm, che il robot non passa. A 2 cm un voxel di rumore passa e un ostacolo vero di 3 cm occupa due
voxel e blocca: sbaglia dalla parte prudente. Sotto 2 cm comanda il rumore dello splat, che **non è
misurato**: se supera 2 cm nemmeno questo basta. Gli appoggi restano sulla mappa di elevazione, come in C.

**Le buche tappate.** Il carve dichiara solida ogni buca più stretta di 0,48 m. Per una telecamera va
bene; per sei zampe è un pavimento inventato. Proposta: due classi di faccia. Quelle fra spazio
raggiunto e **solido osservato** sono vere; le altre sono «virtuali». Le virtuali restano nella
collisione e si **escludono dalla geometria della navmesh**: Recast lì non trova pavimento.

**L'ignoto raggiungibile.** Un bit «osservato» per voxel: è libero solo ciò che un raggio ha attraversato
prima di fermarsi. Il solo frustum non basta, perché ignora le occlusioni: serve una profondità, della
D455 o renderizzata dallo splat. Il produttore deve quindi mandare, oltre alle gaussiane: pose e
intrinseci dei fotogrammi, profondità ridotta (basta 160x120) e revisione. Oppure la bitmask già fatta,
4 KiB a tessera. Meglio un conteggio (almeno 3 viste) che un bit. **Senza questi dati il metodo non è
sicuro per pianificare.**

Dal bitmask «solido» in poi tutto è uguale se la sorgente è la depth, come raccomanda C: la scelta della
sorgente non blocca questo lavoro.

### 5. Mesh, collisioni e navmesh in Godot 4.8

**Che cosa riceve.** Array grezzi per tessera (posizioni, indici, classe), non GLB: il GLB aggiunge un
parser e nessun dato. Il GLB resta per l'esportazione. Una stanza a 2 cm sono circa 77 k triangoli e
2,8 MB; a 5 cm circa 20 k [S, da M]. È uno splat rumoroso; il conteggio scende con `--filter-cluster`.

**Collisioni.** Un `StaticBody3D` per tessera con `ConcavePolygonShape3D.set_faces()`. La forma è cava,
adatta a corpi statici, ed è la più lenta da interrogare
([documentazione](https://docs.godotengine.org/en/stable/classes/class_concavepolygonshape3d.html)) [V].
Con Jolt ogni modifica ricostruisce la forma intera
([sorgente 4.8](https://github.com/godotengine/godot/blob/4.8-stable/modules/jolt_physics/shapes/jolt_concave_polygon_shape_3d.cpp))
[V]: da qui le tessere. Per la domanda «il corpo ci sta qui?» basta leggere il bit «bloccato»: O(1),
anche in GDScript. La trimesh serve al clic e alla fisica.

**Navmesh.** Una region per tessera di 1,28 m in pianta [V le API, S le misure]:

- `NavigationMeshSourceGeometryData3D.add_faces()` o `append_arrays()`, poi
  `bake_from_source_geometry_data_async()`;
- `filter_baking_aabb` allargata di `border_size`, almeno raggio più qualche cella; `edge_max_error`
  al più 1,0, come chiede la documentazione per tessere allineate;
- `border_size` agisce solo in XZ: più piani nella stessa colonna vanno nella stessa region;
- `cell_size` 0,02, `cell_height` 0,01, `agent_radius` 0,24, `agent_height` 0,25. La mappa deve avere le
  stesse celle;
- una tessera sporca ricuoce sé e le vicine entro il bordo, al più 9;
- region e mappa si sincronizzano in un thread di default, con un ritardo in più;
- due bake sulla stessa `NavigationMesh` danno errore: serve una coda per tessera.

Le classi sono ancora sperimentali. Esistono segnalazioni di
[bordi disallineati](https://forum.godotengine.org/t/chunked-navmesh-regions-are-misaligned-or-missing-vertices/127573)
su 4.4.1 [NV]. L'export web senza thread resta come descritto da D.

### 6. Dove gira

| | (a) Dentro Godot | (b) Processo accanto al client | (c) Stazione, senza GPU |
|---|---|---|---|
| Flusso | tessere → client → mesh in memoria | tessere → processo → mesh a Godot, risultati al gateway | uguale a (b), in locale |
| Costo | un'estensione per tre bersagli | un secondo programma da avviare | CPU condivisa con camera e stream |
| Guasto | ferma il viewer | il viewer continua | rallenta la stazione |
| Web | difficile | no | è il ripiego del web |

**(a) nel dettaglio.** `create_local_rendering_device()` restituisce **sempre `null`** con OpenGL e in
headless ([sorgente 4.8](https://github.com/godotengine/godot/blob/4.8-stable/doc/classes/RenderingServer.xml))
[V]. Il motore stesso apre un dispositivo Vulkan proprio per cuocere le lightmap in quel caso
(`lightmapper_rd.cpp`) [V], ma non lo espone agli script. Un progetto **può** avere Forward+ sul desktop e
Compatibility sul web: esiste `rendering_method.web`, che vale già `gl_compatibility` [V]. Costa
ricontrollare l'aspetto del viewer due volte.

Un'estensione costruita per una minor precedente «dovrebbe» funzionare nelle successive
([documentazione](https://docs.godotengine.org/en/stable/tutorials/scripting/cpp/about_godot_cpp.html))
[V]: non va ricompilata per forza a ogni versione. Sul web va compilata apposta e attivata nell'export
([documentazione](https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_web.html)) [V].

Il trucco con i fragment shader è praticato per le mesh: Babylon.js voxelizza a fette in una texture 3D,
con più bersagli per passata, anche in WebGL 2
([sorgente](https://app.unpkg.com/@babylonjs/core@9.18.0/files/Rendering/IBLShadows/iblShadowsVoxelRenderer.pure.js))
[V, letto tramite sintesi]. Per le gaussiane **non ho trovato nessuno**. In Godot si dovrebbe usare un
atlante 2D in un `SubViewport`, con somma in mezza precisione (addio sottrazione esatta) e rilettura
bloccante [S]. Sconsigliato.

**Raccomandazione: (b) e (c) sono lo stesso eseguibile.**

- `voxel_core`: libreria **C++20** senza ROS, Godot né rete. Ingresso: tessere di gaussiane o di
  occupazione, posa del robot. Uscita: bitmask, mesh, navmesh per tessera. Test con gtest su griglie note.
- `voxel_worker`: un processo che parla **solo il protocollo del gateway**. Sulla workstation si collega
  alla stazione, sulla stazione a se stessa. Un solo percorso di scrittura, una sola lista chiusa da
  difendere.
- **Perché C++ e non Rust**: vcpkg ha già `highway` 1.4.0 (SIMD per SSE4, AVX2 e NEON) e
  `recastnavigation` 1.6.0 [V]. Con la seconda la stazione può cuocere la navmesh **senza Godot**, con lo
  stesso Recast. Rust offrirebbe wgpu, ma aggiunge una toolchain alle immagini.
- **GPU dopo, e solo se una misura la chiede.** Vcpkg ha `dawn` [V]; `wgpu-native` no [V].

Resta da decidere con il proprietario: il calcolo sta sulla macchina del client, ma non *dentro* il
client.

### 7. Bilancio di efficienza

Costo misurato: circa 22-35 ns a coppia in JavaScript [M]. Una tessera di 1,28 m con 50 k gaussiane ha
2,2-5,4 M di coppie a 2 cm: **0,22-0,40 s** con accumulatore intero, in codice non ottimizzato [M].

| Lavoro a 2 cm | N5105, JS, 1 thread | N5105, C++, 4 thread | N5105 a 400 MHz | Workstation, CPU |
|---|---|---|---|---|
| Tessera da 50 k | 0,2-0,4 s [M] | 40-130 ms [S] | 0,2-0,7 s [S] | 10-40 ms [S] |
| Raggiungibilità | 24-210 ms [M] | 10-100 ms [S] | 50-500 ms [S] | 5-30 ms [S] |
| Stanza intera, solo accumulo | 5,6 s [M] | 1-2 s [S] | 5-11 s [S] | 0,2-0,5 s [S] |

Le stime C++ assumono un guadagno di 3-6 volte. **L'N5105 non ha AVX** [V, `lscpu`]: quattro float per
istruzione, non otto. Per 0,5 e 3 M di gaussiane si scala circa in proporzione, se la distribuzione delle
taglie è simile. Sulla RTX 2080 Super l'accumulo sarebbe di millisecondi; peserebbero caricamento e
rilettura [S].

**Memoria** a 2 cm: 630 tessere, circa 130 MB con tutto denso; molto meno allocando solo quelle toccate
[S]. L'octree non serve: è un formato di consegna.

**Le tre ottimizzazioni che contano**:

1. **Scatola stretta e taglio vero a 3 sigma**, con l'intervallo per riga calcolato in anticipo. Da 36 a
   5,6 s insieme al filtro di opacità [M].
2. **Solo la fascia di quote del robot.** Con 64 cm attorno al pavimento: da 5,6 a **1,3 s** [M].
   Soffitto e scaffali non interessano. Con più piani, una fascia per piano.
3. **Le gaussiane enormi a parte.** Attenzione: 3.191 gaussiane, lo 0,3%, reggono da sole il **25% dei
   solidi** [M]. Possono essere muri lisci o nebbia: scartarle alla cieca, come permette Arrival.Space,
   può aprire buchi.

Lo splat a bassa risoluzione per la collisione viene dopo: decimare cambia la densità, quindi la soglia
va ritarata [S].

## Primo esperimento, un giorno

Workstation, `room` o qualsiasi PLY di una stanza con scala nota.

1. **Strumento intero**, a 5 e 2 cm, tre ripetizioni:

   ```
   splat-transform --memory --seed-pos X,Y,Z --voxel-size 0.02 \
     --voxel-carve 0.25,0.24 --collision-mesh faces room.ply room.voxel.json
   ```

   Misurare tempo per fase, RAM, VRAM, triangoli, byte. Ripetere con `--voxel-external-fill`.
2. **Godot 4.8**: caricare il GLB come collisione, cuocere la navmesh, cinque percorsi a mano.
3. **GDGS** sullo stesso splat a 5 cm, su una copia del viewer: tempo e mesh a confronto.
4. **A tessere**: tagliare con `--filter-box` in cubi di 1,28 m, voxelizzare ognuno senza carve, unire.
   Confrontare con la griglia intera: dà l'errore ai bordi di chi non somma fra tessere. Poi rifare il
   carve globale e cronometrarlo: è il costo che l'incrementale deve battere.

| Misura | Si scarta se |
|---|---|
| Strumento su RTX 2080 Super | non parte, o supera 60 s a 2 cm |
| **Ricalcolo completo sotto 5 s a 2 cm** | **si rinuncia all'incrementale**: basta rifare tutto |
| Pavimento a 2 cm | oltre l'1% delle celle a più di un voxel dalla mediana locale |
| Navmesh | bake oltre 2 s, o un percorso su cinque sbagliato |
| Mesh | oltre 100 k triangoli o 10 MB per stanza |

Le soglie sono proposte [S].

## Rischi, e che cosa smentirebbe il disegno

- **Il pavimento dello splat è troppo ruvido.** Se il rumore supera 2 cm, la navmesh si spezza e nessuna
  ottimizzazione aiuta: si torna alla depth.
- **Nessun produttore a pezzi.** Un addestramento tocca tutte le gaussiane: ogni revisione sporcherebbe
  tutto e l'incrementale varrebbe zero. Serve un produttore che congeli le tessere lontane.
- **Chiusure d'anello** frequenti: ricalcoli completi continui.
- **Il prototipo non è il prodotto.** Una scena, scala assunta, modifiche sintetiche, JavaScript. Il
  risultato solido è la correttezza, non i millisecondi.
- **Il robot cambia componente**: se la posa salta oltre un muro, cambia tutto il raggiunto. Serve un
  controllo sul seme, e un errore esplicito se cade in una zona bloccata; lo strumento avvisa e prosegue.
- **Mappa falsa.** Il robot continua a verificare con i propri dati (`path_guard`): questa mesh propone.

I due script del prototipo sono usa e getta, fuori dal repository.

## Correzioni agli allegati

- **B e C**: GDGS genera anche collisioni; «greedy meshing: non ricercato» nella sintesi è superato.
- **C §1**: `-g cpu` esclude la voxelizzazione. **C §5**: coppie sottostimate di circa dieci volte a 2 cm;
  i tempi da 0,02-0,2 s su desktop sono ottimistici.
- **Sintesi, contraddizione 14**: 2 cm, con la riserva sul rumore.

## Proposta per TODO.md

```markdown
Voxels from a splat that arrives in tiles, from
[the research](docs/research/09-splat-voxel-pathfinding.md). The thresholds are proposals:

- [ ] **One day: the reference tool.** `splat-transform` on one room at 5 and 2 cm, carve 0.25 m
      by 0.24 m, on the RTX 2080 Super. Drop it if it does not start, takes over 60 s at 2 cm,
      or writes over 100k triangles
- [ ] Load its GLB in Godot 4.8 as collision and bake a navmesh. Drop the splat as a source if
      over 1% of the floor strays by more than one voxel, or one path in five is wrong
- [ ] Try the collision generator of GDGS on the same splat, on a copy of the viewer
- [ ] Cut the splat into 1.28 m tiles and time the global steps again. Do not build the
      incremental version if a full pass takes under 5 s at 2 cm
- [ ] **Decide** (owner): a worker process beside the client, or code inside the client
- [ ] Write `voxel_core` in C++20, without ROS or Godot: density, threshold, carve, mesh, with
      tests on known grids
- [ ] Treat voxels never observed as blocked, and ask the producer for poses and depth
- [ ] Mark the faces the carve invents, and keep them out of the navmesh: it closes every hole
      narrower than the robot
- [ ] Add tiles: exact subtraction, labels and portals. Test each update against a full pass
- [ ] Send the mesh of changed tiles only, and rebuild their collision and navigation regions
- [ ] Run the same program on the LattePanda and record its clock. Drop 2 cm there if a tile
      takes over 1 s
- [ ] Add a GPU backend only if a measured tile takes over 100 ms on the workstation
```

## Riga per STATUS.md

```markdown
| Voxels from a streamed splat | 🔴 | designed on 28 December 2026; a throwaway prototype gave the same reachable space as a full pass, `splat-transform` itself not run; no producer of splat tiles exists |
```

## Non verificato

- `splat-transform` e GDGS non sono stati eseguiti; nessun tempo su RTX 2080 Super, nulla in Godot.
- La scala metrica di `room` e il rumore del suo pavimento.
- Le stime C++, a 400 MHz e su workstation.
- Sottrazione esatta su GPU; `dawn` compilato da vcpkg nelle nostre immagini.
- La pipeline di GDGS a runtime, fuori dall'editor, e su Godot 4.8.
- Le tessere di navmesh a `cell_size` 2 cm: allineamento e durata.
- I valori scelti da Splat Studio e dal server di SuperSplat; le immagini del video.

## Domande per il proprietario

Alle domande 1 e 2 il proprietario ha poi risposto: vedi le decisioni 12 e 13 in
[09](09-splat-voxel-pathfinding.md).

1. Va bene un programma separato sulla macchina del client, avviato con il viewer, o il calcolo deve stare
   dentro Godot?
2. Lo splat crescerà davvero mentre il robot si muove, o basta rifarlo a fine giro? Nel secondo caso
   l'incrementale non serve.
3. Quale ostacolo deve superare senza una manovra dedicata: 2 o 3 cm?
4. Può passare in punti più stretti di 48 cm con le zampe raccolte? Oggi il raggio li chiude.
5. Un pavimento mai visto è vietato, o percorribile con avviso?
