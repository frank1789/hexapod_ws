# A. Creare un Gaussian splat dai dati della D455

Data: 28 dicembre 2026. **[V]** = letto oggi sulla fonte primaria (pagina, sorgente o API del
repository), o misurato in questo repository. **[NV]** = non verificato sulla primaria. **[S]** =
ragionamento o stima mia, non misurato.

## 0. In breve

- **Offline, sulla workstation.** Si registra dove sta la camera, RTAB-Map calcola pose metriche,
  Brush addestra partendo da una nuvola ricavata dalla depth. Il mondo dello splat è il frame `map`
  di RTAB-Map, in metri.
- **Il SLAM a splat online non conviene oggi**: licenze restrittive o GPL, codice in gran parte
  fermo, nessun wrapper ROS 2 trovato, e MonoGS non sta in 8 GB.
- **Il robot non cammina ancora**: le prime registrazioni si fanno con la camera in mano. Che
  l'andatura rovini lo splat resta una domanda aperta.

## 1. Addestramento offline

### 1.1 Pose

| Strumento | Versione, licenza | Scala | Note |
|---|---|---|---|
| **RTAB-Map** (RGB-D) | 0.24.2 del 25/10/2026, BSD-3 [V, `02-percezione.md`, [releases](https://github.com/introlab/rtabmap/releases)] | metrica | loop closure, CPU, lo stesso SLAM già scelto per la navigazione |
| **COLMAP** (con il mapper globale, ex GLOMAP) | 4.2.1 del 29/09 [V, [releases](https://github.com/colmap/colmap/releases)]; GLOMAP integrato dalla 4.0 [NV, [radiancefields](https://radiancefields.com/colmap-4.0-introduces-major-performance-and-infrastructure-updates)]; BSD [NV] | arbitraria | solo RGB: la scala va poi riallineata alla depth [S] |

`rtabmap-export` esporta immagini, depth, calibrazione (`--images`), pose della camera
(`--poses_camera`) e nuvola (`--cloud`), ma **non ha un'uscita COLMAP né Nerfstudio** [V,
[sorgente](https://raw.githubusercontent.com/introlab/rtabmap/master/tools/Export/main.cpp);
richiesta aperta in [#1422](https://github.com/introlab/rtabmap/issues/1422), letta solo dai
risultati di ricerca]. La voce di TODO "convert RTAB-Map positions" resta quindi lavoro nostro: un
piccolo programma offline (C++ o Rust) che scrive `transforms.json` e `init.ply`. Meglio
`transforms.json` di COLMAP: è un solo file di testo e accetta `ply_file_path` [V, sorgente di Brush].

### 1.2 Trainer

| Trainer | Ultima release / attività | Licenza | GPU | Depth |
|---|---|---|---|---|
| **[Brush](https://github.com/ArthurBrussee/brush)** (Rust) | v0.3.0 del 14/09/2025; push 23/12/2026 [V] | Apache-2.0 [V] | qualsiasi (WebGPU/Vulkan), Windows e Linux [V] | **nessuna supervisione**; inizializza da `init.ply` [V, sorgente al commit `f0c682c`] |
| **[LichtFeld Studio](https://github.com/MrNeRF/LichtFeld-Studio)** (C++) | v0.5.5 del 23/12/2026 [V] | GPL-3.0; binari Windows da portale a pagamento [V] | solo NVIDIA RTX/GTX 16+, driver 570+ [V] | **sì**: `--depth-loss-mode metric`, depth in `depths/`, per la modalità metrica TIFF float in metri [V, sorgente `trainer.cpp`] |
| **[gsplat](https://github.com/nerfstudio-project/gsplat)** (libreria) | v1.5.3 del 04/07/2025; push 03/12/2026 [V] | Apache-2.0 [V] | CUDA | l'esempio usa solo i punti **sparsi** di COLMAP, non immagini depth [V, [sorgente](https://raw.githubusercontent.com/nerfstudio-project/gsplat/main/examples/datasets/colmap.py)] |
| [Nerfstudio](https://github.com/nerfstudio-project/nerfstudio) splatfacto | v1.1.5 del 11/11/2024; push 07/2025 [V] | Apache-2.0 | CUDA | serve [dn-splatter](https://github.com/maturk/dn-splatter), fermo a novembre 2024 [V]. Scartato |
| [INRIA originale](https://github.com/graphdeco-inria/gaussian-splatting) | aggiornamento di ottobre 2024 [V] | **solo ricerca, non commerciale** [V, [LICENSE](https://raw.githubusercontent.com/graphdeco-inria/gaussian-splatting/main/LICENSE.md)] | 24 GB per la qualità del paper [V] | solo depth monoculare [V]. Scartato |

### 1.3 Cosa sta in 8 GB

- gsplat, media di 7 scene Mip-NeRF 360 su TITAN RTX: a 30k iterazioni 5,7 GB con circa 3,2 M di
  gaussiane (36 min); l'originale INRIA 9,0 GB, quindi **non ci sta**. A 7k: 4,3 GB, circa 6 min [V,
  [eval](https://raw.githubusercontent.com/nerfstudio-project/gsplat/main/docs/source/tests/eval.rst);
  le medie sulle gaussiane sono calcolate dalla tabella].
- Brush: nessuna misura di VRAM pubblicata trovata. `max_splats` vale 10 M di default [V, sorgente]:
  su 8 GB va abbassato, per esempio a 1,5-2 M [S].
- LichtFeld 0.5.5 dichiara il 46% in meno di picco sul benchmark a 5 M di splat [V,
  [annuncio](https://lichtfeld.io/blog/release-lichtfeld-studio-v0-5-5/)].
- Una stanza da 200-600 keyframe a 640x480 dovrebbe stare comoda [S]. Il tempo sulla 2080 Super
  **non è noto**.

## 2. SLAM a splat online (RGB-D, incrementale)

| Sistema | Licenza, ultimo push | Memoria GPU / fps | Note |
|---|---|---|---|
| [SplaTAM](https://github.com/spla-tam/SplaTAM) | BSD-3, 06/2024 [V] | 1,3-9,4 GB, 0,06-0,3 fps | non è tempo reale |
| [MonoGS](https://github.com/muskie82/MonoGS) | [solo non commerciale](https://raw.githubusercontent.com/muskie82/MonoGS/main/LICENSE.md), 08/2024 [V] | 2,4-13,5 GB, 1-3 fps | demo live provata con D455 [V] |
| [Photo-SLAM](https://github.com/HuajianUP/Photo-SLAM) | GPL-3.0, 06/2024 [V] | 0,6-2,5 GB, >30 fps | esempio D455; LibTorch < 2.1.2 [V] |
| [GS-ICP SLAM](https://github.com/Lab-of-AI-and-Robotics/GS_ICP_SLAM) | MIT [V] | 1,1-4,2 GB, >30 fps | la depth guida il tracking (G-ICP); nessuna demo RealSense [V] |
| [RTG-SLAM](https://github.com/MisEty/RTG-SLAM) | GPL-3.0 [V] | circa 7 fps [V, tabella di RoMo-GS] | il successore [GPS-SLAM](https://github.com/MisEty/GPS-SLAM) è AGPL-3.0, provato su RTX 4090, dichiara >150 fps [V] |
| [2DGS-SLAM](https://github.com/PRBonn/2DGS-SLAM) | MIT, 12/2026 [V] | non pubblicata | RGB-D con loop closure, demo live D455 [V] |

Le cifre di memoria e fps delle prime quattro righe vengono dal paper di terzi
[MemGS](https://arxiv.org/html/2509.13536), su **RTX 4080 Super 16 GB**, Replica e TUM [V].
Tutti inizializzano o supervisionano con la depth in modalità RGB-D [S per 2DGS e RTG, non riletto
il codice]. Per la sfocatura da zampe il lavoro più vicino è
[RoMo-GS](https://arxiv.org/html/2610.24605): modella l'esposizione, prova anche sequenze Spot con
D455, gira a circa 9 fps su RTX A6000, e nel testo non ho trovato il codice [V].

Nessun nodo ROS 2 che faccia splatting online da RealSense è emerso dalla ricerca [NV: assenza,
non prova].

## 3. Registrazione

**Dove.** Sulla macchina che ha la camera (oggi la stazione), mai attraverso la rete: il colore
grezzo da solo è 27,6 MB/s e la porta del Pi è a 100 Mbit/s [V, `doc/docker.md`]. La stazione deve
solo scrivere su disco; l'N5105 non calcola né SLAM né splat.

**Cosa.** `color/compressed` (JPEG qualità 95), depth **senza perdite**, `camera_info`, `/tf_static`,
e l'IMU se attiva. Formato MCAP.

**Depth: quale compressione.** `compressedDepth` su `16UC1` è senza perdite sia in `png` sia in
`rvl`; `depth_quantization` agisce solo su `32FC1`, mentre `depth_max` azzera i pixel oltre la
soglia anche su `16UC1` [V,
[codec](https://raw.githubusercontent.com/ros-perception/image_transport_plugins/jazzy/compressed_depth_image_transport/src/codec.cpp)].
Il trasporto `compressed` (JPEG/PNG) sulla depth qui non va bene: in questo sistema scrive JPEG
[V, `doc/dashboard.md`, letto dal sorgente]. `compressed_depth_image_transport` **non è elencato
nei Dockerfile** [V]: va aggiunto, oppure si registra grezza.

| Flusso | 15 Hz | 1 ora |
|---|---|---|
| colore JPEG q95 (143 kB, misurato, scena buia e rumorosa) | 2,1 MB/s | 7,7 GB |
| depth allineata 640x480 grezza | 9,2 MB/s | 33 GB |
| depth 848x480 grezza | 12,2 MB/s | 44 GB |

Calcoli da dimensioni e frequenza; il rapporto di compressione RVL sulle nostre scene **non è
misurato**. Cinque minuti grezzi (circa 3,4 GB) bastano per una stanza: il primo giorno non serve
comprimere. L'allineamento (`align_depth`) costa CPU nel nodo [V, launch]; se la stazione perde
frame si registra la depth nativa e si riproietta offline con gli estrinseci.

## 4. Qualità

- **Shutter.** Colore e imager IR della D455 sono global shutter [V,
  [pagina prodotto](https://www.intelrealsense.com/depth-camera-d455/), e datasheet citato in `02`]:
  niente rolling shutter.
- **Motion blur** è il rischio vero. Esposizione manuale corta (nomi dei parametri da leggere con
  `ros2 param list`), molta luce, e scelta del frame più nitido in ogni finestra prima del training
  [S]. MonoGS raccomanda movimenti non bruschi [V]. Sul passo dell'esapode non c'è nessuna misura.
- **Rumore della depth.** Errore entro il 2% fino a 4 m [NV, articolo del produttore letto solo dai
  risultati di ricerca]. Cresce circa col quadrato della distanza [S]: usare la depth fino a 3 m
  nell'`init.ply`. Sotto 350 mm a 848x480 non c'è depth [V in `02`]. Vetri, specchi e pareti lisce
  restano buchi o galleggianti [S].
- **Esposizione e bilanciamento** vanno bloccati, altrimenti il colore cambia tra le viste [S].
- **Punto di vista.** Da un esapode alto pochi centimetri lo splat è valido solo vicino alle quote
  percorse: visto dall'alto in Godot mostrerà artefatti [S]. Con la camera in mano conviene fare due
  quote.

## 5. IMU

I trainer non la usano. Serve a RTAB-Map come vincolo di gravità, quindi a tenere `map` con Z
verticale, e in futuro a una VIO se la depth non basta [V, `02-percezione.md`; S]. Per le
registrazioni sulla stazione serve l'accesso ai file IIO (`compose.imu.yaml`) [V, launch]. Si
registra, ma il primo esperimento non deve dipenderne.

## 6. Formati, frame e scala

| Formato | Uso | Stato |
|---|---|---|
| `.ply` (layout 3DGS) | **originale da conservare** | esportato da tutti; non dichiara assi né unità [S] |
| `.spz` | consegna compatta | v4, ZSTD, MIT, assi RUB [V, [repo](https://github.com/nianticlabs/spz)]; rilasciata a maggio 2026 [NV] |
| `.sog` | consegna web | esportato da LichtFeld [V]; licenza non verificata |
| `.splat` | nessuno | perde le armoniche sferiche [NV] |
| glTF `KHR_gaussian_splatting` | scambio futuro | **ratificato** [V, [specifica](https://raw.githubusercontent.com/KhronosGroup/glTF/main/extensions/2.0/Khronos/KHR_gaussian_splatting/README.md)]; a settembre 2026 [NV]; la compressione è lasciata a estensioni separate [V] |

**Origine comune.** Il mondo dello splat è il frame `map` del database RTAB-Map: metri, Z in alto,
origine all'inizio della mappatura.

- Con `transforms.json` la posa è camera→mondo in convenzione OpenGL:
  `T_map_gl = T_map_optical · diag(1,-1,-1,1)`. Che `--poses_camera` dia il frame ottico va
  controllato nell'esperimento [S].
- Nel codice dei loader di Brush non ho trovato ricentrature o riscalature (`units_per_meter` vale 1
  di default) [V, lettura del sorgente; non eseguito].
- gsplat (`normalize_world_space=True`) e Nerfstudio riorientano e riscalano: va disattivato o
  invertito [V per gsplat; per Nerfstudio NV].
- Godot è Y in alto: `(x, y, z)_godot = (-y, z, -x)_ros`. La rotazione va applicata anche a
  quaternioni e armoniche sferiche, e una volta sola [S].
- Accanto a ogni splat: `rtabmap.db` e un manifest (`map_id`, frame, unità, asse verticale,
  trasformazione applicata, data, trainer e versione, SHA-256).
- L'URDF non ha un link della camera [V, nessun risultato nel file]: per legare robot e mappa serve
  la trasformazione corpo→camera (già in TODO).

## 7. Dove calcolare e ritorno verso ROS

| Macchina | Fa | Non fa |
|---|---|---|
| Pi 4 | niente per lo splat (al più registra, se avrà la camera) | SLAM a splat, training |
| Stazione N5105 | registra su disco | training, rendering di splat |
| Workstation 2080 Super | RTAB-Map offline, conversione, training | — |
| Browser WebGL 2 | al più visualizza (area di un altro rapporto) | training |

**Nodo ROS o client Godot?** Né l'uno né l'altro. Il training è un lavoro batch di minuti: uno
script o container separato sulla workstation, che legge un bag e scrive una cartella. Il client
Godot (`gl_compatibility`) può al massimo lanciarlo come processo esterno, cosa che lega il
visualizzatore a CUDA/Vulkan e ai percorsi locali senza alcun guadagno [S].

```
camera -> (stazione) bag MCAP -> copia su file -> (workstation) RTAB-Map -> converter -> Brush
   -> places/<map_id>/{splat.ply, rtabmap.db, manifest.yaml}
```

**Ritorno verso ROS.** Per creare lo splat non serve: basta copiare la cartella. Se ROS deve sapere
quali posti esistono, un nodo `places` separato legge i manifest e pubblica in sola uscita (QoS
transient local) `places/catalog`, con un messaggio tipizzato. Nessun caricamento attraverso
`hexapod_gateway`, che resta in sola lettura. Rischi: uno splat allineato a una mappa sbagliata
(confrontare `map_id`), file grandi sul Wi-Fi, e la tentazione di usare lo splat come mappa di
collisione senza averne misurato la geometria.

## 8. Raccomandazione

**Via preferita: RTAB-Map offline + Brush con `init.ply` dalla depth.** Coincide con TODO e con la
ricerca precedente. Due correzioni: serve un convertitore nostro, e la depth in Brush inizializza
soltanto, non supervisiona.

*Esperimento di un giorno.* Camera in mano sulla stazione, 3-5 minuti, un anello in una stanza a due
quote; `rtabmap` sul bag sulla workstation; export; convertitore; Brush con un frame su 8 tenuto
fuori. Misure e soglie di abbandono (proposte mie, non standard):

| Misura | Abbandono se |
|---|---|
| tracking di RTAB-Map | perso più di una volta, o anello non chiuso |
| PSNR sui frame esclusi | sotto 22 dB |
| tre distanze note, misurate nello splat/nuvola | errore oltre il 3% |
| picco di VRAM / tempo di training | oltre 7,5 GB / oltre 1 ora con 1,5 M di splat |

**Ripiego: LichtFeld Studio compilato dai sorgenti, con depth metrica.** Stesso dataset più
`depths/*.tiff` in metri. Si usa se Brush lascia galleggianti o pareti doppie. Primo passo: compilare
e confrontare con e senza `--depth-loss-mode metric` sugli stessi frame; abbandonare se non compila
in mezza giornata o se l'errore geometrico non migliora. GPL-3.0: va bene come strumento esterno,
non da incorporare. Se a fallire sono le **pose**, il ripiego è COLMAP globale sul colore, scalato
sulla nuvola di RTAB-Map.

**Online: rimandare.** Se diventerà un requisito, provare per primo GS-ICP (MIT) e 2DGS-SLAM (MIT)
su bag, con la soglia di 6 GB di picco.

## 9. Domande aperte

| Domanda | Come si verifica |
|---|---|
| Lo splat regge le immagini riprese camminando? | stesso percorso a mano e a piedi, varianza del laplaciano e PSNR; serve prima il nodo andatura→giunti |
| VRAM e tempo di Brush sulla 2080 Super | l'esperimento, con `nvidia-smi` |
| La stazione registra a 15 Hz senza perdite? | `ros2 bag info`: messaggi attesi contro registrati, con e senza `align_depth` |
| Compressione RVL e PNG sulle nostre scene | registrare 60 s in tutti e tre i modi |
| Brush conserva davvero il frame di ingresso? | tre punti noti confrontati con il `.ply` esportato |
| Metodi feed-forward (VGGT, MASt3R e simili) | non ricercati in questo rapporto |

## 10. Proposte

TODO (sostituisce le tre righe sotto "Places as Gaussian splats"):

```markdown
- [ ] Add `compressed_depth_image_transport` to the images, or record raw depth for short runs
- [ ] Record colour, lossless depth, camera_info and tf to MCAP on the machine with the camera
- [ ] Measure dropped frames and depth compression ratio on that machine
- [ ] Run RTAB-Map on the recording on the workstation and export images, poses and cloud
- [ ] Write a converter from the RTAB-Map export to `transforms.json` and `init.ply`, with tests
- [ ] Train a first splat with Brush, capped splat count; record PSNR, VRAM and time
- [ ] Check three known distances and the map origin against the exported splat
- [ ] Compare with LichtFeld metric depth loss if floaters or doubled walls remain
- [ ] Store each splat with its RTAB-Map database and a manifest (map_id, frame, units, checksum)
- [ ] Repeat with footage taken while walking, once the robot walks
```

Riga per STATUS.md:

```markdown
| Gaussian splat creation | researched, not started | Offline: RTAB-Map poses, Brush on the workstation; no recording yet |
```

## 11. Fonti

I link sono nel testo, ciascuno con il suo marcatore. Le date di release e di push marcate [V]
vengono dall'API o dalle pagine dei repository lette oggi (per COLMAP e RTAB-Map la pagina non mostra
l'anno). Le misure di banda e dimensioni vengono da `doc/docker.md`, `doc/dashboard.md` e
`doc/vision.md`.
