# Area C — Rappresentazione del terreno e navigazione

Legenda: **[V]** verificato sulla fonte primaria il 25 dicembre 2026; **[R]** riportato da terzi o
da documentazione non riletta quel giorno; **[S]** stima. Nessun benchmark è stato eseguito per
quest'area: ogni numero di carico sul Pi 4 è una stima.

## Conclusione

Nav2 pianifica su una costmap 2D e non ha, né ha in roadmap, un layer di elevazione [V]: serve una
mappa 2.5D esterna, convertita in costo da un ponte da scrivere. A bordo la mappa è piccola e locale
(FastDEM su depth decimata), sulla GPU remota è densa (`elevation_mapping_cupy` v2.2.0), e la
locomozione non aspetta mai la rete. Le scale sono un arco di un grafo `nav2_route` eseguito da
un'azione `ClimbStairs`; che Hexy le salga resta da dimostrare
([04-locomozione.md](04-locomozione.md)).

## Candidati considerati

Una mappa di elevazione (o mappa 2.5D) è una griglia vista dall'alto in cui ogni cella contiene
una quota: l'equivalente di una height field di Houdini centrata sul robot. Una costmap è la stessa
griglia con, al posto della quota, un costo di attraversamento da 0 a "ostacolo".

### C1. Mappa di elevazione su CPU

| Candidato | Manutenzione | Licenza | Requisiti | Maturità e verdetto |
|---|---|---|---|---|
| ANYbotics/elevation_mapping | push 2024-11-04, **archiviata**; branch `ros2` fermo al 2022-02-02 [V] | BSD-3 | ROS 1, PCL, kindr | **Scartata**: il README dice "no longer actively maintained" [V] |
| Fork ROS 2 di terzi (Muhammad540, 68 stelle, 2024-12, senza licenza; hosogaya, GoAMATEUR, Beauhowe, siddarth09) | 2024-2026, sporadici [V metadati] | assente o MIT | ROS 2 Humble di norma | **Scartati**: fork personali, senza licenza o senza manutenzione |
| **Ikhyeon-Cho/FastDEM** | push 2026-09-04, nessuna release [V] | BSD-3 | Eigen, yaml-cpp, spdlog; ROS 2 Humble testato, altre distro "non testate" | **Primo candidato**: core C++17 senza ROS, adattatore ROS 2, uscita `grid_map_msgs` [V] |
| ANYbotics/grid_map | push 2026-12-11; branch `jazzy` 2.2.2 (2025-09-23) [V] | BSD-3 | binari apt `ros-jazzy-grid-map` 2.2.2-2 per arm64 [V] | Libreria di base, matura; non costruisce la mappa da sola |
| Mappa minimale propria su `grid_map_core` | — | propria | Eigen | **Riserva**: poche centinaia di righe, controllo totale [S] |
| OctoMap/octomap_mapping (`octomap_server`) | push 2026-11-14; 2.3.1 apt Jazzy arm64 [V] | BSD | PCL | Mantenuto; 3D a occupazione, lento sulle nuvole dense [R]; non dà elevazione continua |
| iKrishneel/octomap_server2 | push 2024-07 [V] | assente | — | **Scartato**: superato dal branch `ros2` ufficiale |
| Nav2 voxel layer | Nav2 1.3.14 Jazzy [V] | Apache-2.0 / BSD | — | Ostacoli 3D proiettati in 2D; nessuna quota per i piedi |
| SteveMacenski/spatio_temporal_voxel_layer (STVL) | release 2.7.0 2026-08-05; apt Jazzy 2.5.5 arm64 [V] | **LGPL-2.1** | OpenVDB | Mantenuto; layer ostacoli con decadimento temporale, non una mappa di elevazione |
| facontidavide/Bonxai | v0.8.0 2026-09-29 [V] | MPL-2.0 | header-only | Voxel grid sparso veloce; non in rosdistro Jazzy [V]. Mattone, non soluzione |
| ethz-asl/wavemap | v2.2.1 2024-12-10, ultimo push 2024-12-30 [V] | BSD-3 | C++/Python, interfaccia ROS 1 | **Scartato**: nessuna interfaccia ROS 2 nel README, fermo da due anni |
| ethz-asl/voxblox | push 2024-07 [V] | BSD-3 | ROS 1 | **Scartato**: ROS 1, fermo |
| nvblox su CPU | — | — | CUDA obbligatoria | **Scartato**: il README lo definisce libreria per GPU NVIDIA [V] |
| naturerobots/mesh_navigation | 3.0.0 2025-09-10, push 2026-12-17; CI Humble/Jazzy/Lyrical [V] | BSD-3 | Move Base Flex, lvr2; non in rosdistro Jazzy | Naviga su mesh 3D ma vuole una mesh già costruita e usa MBF al posto di Nav2 [V]; da tenere per la fase "più piani" |
| leggedrobotics/traversability_estimation | push 2024-06 [V] | non riconosciuta da GitHub | ROS 1 | **Scartata** |
| FAST-LIO e simili | — | — | LiDAR | Non pertinenti senza LiDAR |

### C2. Mappa di elevazione su GPU remota

| Candidato | Manutenzione | Licenza | Requisiti | Maturità e verdetto |
|---|---|---|---|---|
| **leggedrobotics/elevation_mapping_cupy** (branch `ros2`) | **v2.2.0** 2026-07-20; ultimo commit `ros2` 2026-10-03; push 2026-11-27 [V] | MIT | Ubuntu 24.04, ROS 2 Jazzy, GPU NVIDIA con CUDA 12, Python/CuPy, PyTorch per il filtro appreso | **Scelta**. Usata su ANYmal; il branch `main` è ROS 1 legacy [V] |
| iit-DLSLab/elevation_mapping_gpu_ros2 | push 2026-11-27, 15 issue aperte [V] | MIT | port per Humble, x64 | **Scartato**: superato dal branch ufficiale Jazzy |
| NVIDIA-ISAAC-ROS/isaac_ros_nvblox | **v5.2-0** 2026-12-22 [V] | Apache-2.0 (wrapper); libreria `nvblox`: licenza non riconosciuta da GitHub, da leggere | **ROS 2 Lyrical**, x86_64 Ubuntu 24.04, GPU Ampere o successiva con almeno 8 GB, driver 580/595+, CUDA 13.x; Docker consigliato [V] | **Riserva**. Maturo e documentato; conflitto di distro |
| Isaac ROS 4.x nvblox | 4.0 verificata: Jazzy, Ubuntu 24.04, driver 580+, CUDA 13.0+ [V]; v4.6-0 del 2026-08-19 è l'ultima 4.x [V tag], distro della 4.6 **non verificata** | idem | idem | Riserva compatibile con Jazzy, ma serie non più di punta |

### C3. Percorribilità e ponte verso Nav2

Percorribilità (traversability): un numero per cella che dice quanto è facile metterci un piede.

| Candidato per la percorribilità | Manutenzione | Licenza | Requisiti | Verdetto |
|---|---|---|---|---|
| **Filtri `grid_map_filters`** (normali, finestra scorrevole, soglie) | Jazzy 2.2.2 [V] | BSD-3 | CPU, apt arm64 | **Scelta di partenza** |
| Feature di FastDEM (`slope`, `step`, `roughness`, `curvature`) | 2026-09 [V] | BSD-3 | CPU | Equivalente, già calcolate nel mapper |
| Layer `traversability` di `elevation_mapping_cupy` | 2026-10 [V] | MIT | GPU remota | Usabile come confronto; rete tarata su ANYmal [R] |
| leggedrobotics/wild_visual_navigation | 2026-05-27 [V] | MIT | ROS 1, GPU, DINO | **Scartato per ora**: ROS 1, e impara dalla trazione misurata, che Hexy non misura [V README] |
| LeSTA (stesso autore di FastDEM, RA-L 2024) | non verificata | non verificata | — | Solo citato: apprendimento auto-supervisionato, da valutare più avanti |
| StrataSLAM, modulo traversability | v1.1.0, push 2026-12-25 [V] | Apache-2.0 | Jazzy/Lyrical | Produce una costmap per piano dai limiti del robot [V README]; giovane |

| Candidato per il ponte grid_map → Nav2 | Manutenzione | Licenza | Requisiti | Verdetto |
|---|---|---|---|---|
| `GridMapRosConverter::toOccupancyGrid` + `StaticLayer` di Nav2 | Jazzy 2.2.2 | BSD-3 | CPU | **Scelta**: funzione di libreria stabile [V presenza del pacchetto, R firma] |
| `grid_map_costmap_2d` | Jazzy 2.2.2, apt arm64 [V] | BSD-3 | CPU | Converte nel verso **opposto** (costmap → grid_map) [V]: non risolve |
| SirErico/nav2_gridmap_traversability_layer | 2026-09-06, 0 stelle [V] | BSD-3 | Jazzy, Nav2 1.3+ | Layer costmap che legge il layer `traversability` in [0,1] di cupy; esempio da leggere, non da adottare alla cieca |
| abulhasnat-abdullah/Nav2-Traversability-Layer | 2026-09-11, 0 stelle [V] | MIT | feature di FastDEM | Layer costmap con correzione del gradino per la pendenza [V README]; idem |
| sacrover/traversability-nav2 | 2024-09 [V] | assente | — | **Scartato** |

### C4. Più piani e scale come transizione

| Candidato | Manutenzione | Licenza | Requisiti | Verdetto |
|---|---|---|---|---|
| **`nav2_route`** (Jazzy 1.3.14) | 2026-10 [V] | Apache-2.0 | apt arm64 | **Scelta** per il grafo. Il README cita "Multi-floor navigation using graph nodes as terminals for stairs, elevators, etc"; operazioni plugin all'ingresso e all'uscita di un arco; servizio per cambiare grafo a runtime [V] |
| Nav2 map server, servizio `LoadMap` + behavior tree proprio | Jazzy | Apache-2.0 | — | Meccanismo per il cambio mappa [R] |
| introlab/rtabmap_ros | 0.23.13 (2026-10-04), apt Jazzy arm64 [V] | BSD-3 | CPU | Multi-sessione in un unico database [V wiki]; la pagina non dice nulla su piani e scale [V] |
| **EasyNavigation/StrataSLAM** | **v1.1.0**, creato 2026-11-03, push 2026-12-25, 167 stelle [V] | Apache-2.0 | Jazzy / Lyrical, CPU (GTSAM, small_gicp); RGB-D o LiDAR; IMU e barometro opzionali | **Da provare**: una submap per piano, rilevamento e classificazione delle transizioni, costmap per piano [V README]. Sette settimane di vita, carico CPU ignoto |
| naturerobots/mesh_navigation | push 2026-12-17 [V] | BSD-3 | MBF, mesh pre-costruita | Un'unica mesh 3D con le scale dentro, niente cambio mappa [V]; Hexy non sa costruire la mesh a bordo |
| byangw/PCT_planner | 2025-02-17 [V] | **GPL-2.0** | nuvola globale già pronta | **Scartato**: GPL, mappa a priori |
| RAEM (arXiv 2608.25366, 2026-08-26) | — | — | quadrupede + LiDAR | Esplorazione di cinque piani con grafo topologico; nessun codice indicato [V abstract]. Riferimento di progetto |
| Open-RMF | — | Apache-2.0 | flotte | **Scartato**: gestisce ascensori; "non supportiamo le scale" secondo una risposta sul forum [R] |
| jabrail-chumakov/Multi-floor-navigation-with-ROS2 e simili | 2023-06 [V metadati] | assente | — | **Scartati**: progetti di tesi senza licenza |
| zxinyu-robot/legged-navigation-runtime | 2026-11-10, 0 stelle [V metadati] | MIT | — | Non valutato: repository personale appena nato |
| Spot (Boston Dynamics), GraphNav | — | proprietario | — | Riferimento di disegno: waypoint e archi, con le scale annotate sull'arco [R] |

### C5. Rilevamento e modello delle scale

| Candidato | Manutenzione | Licenza | Requisiti | Verdetto |
|---|---|---|---|---|
| **Prassi07/staircase_autonomy** (ICRA 2023 + RA-L 2025, arXiv 2501.04170) | 2025-06-19, 29 stelle [V] | BSD-3 | ROS 2 Humble, CPU, nuvole 3D; nodo standalone per ZED 2i / RealSense | **Miglior punto di partenza**. EKF sui parametri della scala; il nodo standalone "si aspetta la camera allineata alla gravità (rollio e beccheggio zero)" [V README] |
| Shiaoming/stair-perception | 2020-07 [V metadati] | BSD-3 | ROS 1, PCL | Vecchio ma leggibile: segmentazione di piani con PCL |
| szturobotics/Stair-detection-and-modelling-project (arXiv 2405.01918) | 2023-09 [V metadati] | **GPL-3.0** | — | **Scartato** per la licenza; il metodo (RANSAC per pedata, allineamento delle normali) è nel paper [R] |
| peter-nebe/stair-step-detector | 2024-01, 18 stelle [V] | **GPL-3.0** | RealSense L515 (LiDAR, fuori produzione) | **Scartato**: GPL e sensore diverso |
| MrChenWang/StairNet-DepthIn / -DepthOut (StairNetV3, arXiv 2308.06715) | 2024-08, 12 stelle [V metadati] | **nessuna** | PyTorch, GPU consigliata | **Scartato**: senza licenza non è usabile; rete addestrata su immagini ad altezza d'uomo [R] |
| `convex_plane_decomposition` di `elevation_mapping_cupy` | disabilitato in ROS 2, issue #139 [V] | MIT | — | Non disponibile oggi in ROS 2 |
| Metodi tipo PlaneRCNN | — | varie, spesso non commerciali | GPU | **Scartati**: pesanti, e la depth c'è già |
| **Rilevatore proprio** (RANSAC di piani + profilo di quota) | — | propria | PCL o Eigen, CPU | **Scelta**, con `staircase_autonomy` come riferimento [S] |

### C6. Esplorazione autonoma

| Candidato | Manutenzione | Licenza | Requisiti | Verdetto |
|---|---|---|---|---|
| **robo-friends/m-explore-ros2** (`explore_lite`) | push **2026-12-22**: correzioni per OpenCV 5, parametro `blacklist_reached` il 21/12 [V] | BSD nel `package.xml`; GitHub non riconosce il file `LICENSE` | Nav2 + una `OccupancyGrid`; non in rosdistro Jazzy, da sorgente | **Scelta**: semplice, CPU trascurabile, mantenuto |
| mertgulerx/frontier_exploration_ros2 | 2026-11-21; creato 2026-04-06; 141 stelle; CI Jazzy [V] | Apache-2.0 | Nav2, C++ | **Riserva**: moderno, core C++ separato da ROS, ma ha otto mesi |
| mertgulerx/mrtsp_exploration_ros2 | 2026-11-21 [V metadati] | Apache-2.0 | Jazzy | Variante con ordinamento MRTSP delle frontiere; stesso autore |
| suchetanrs/roadmap-explorer | 2026-07-06 | Apache-2.0 | Humble testato, Jazzy non testato [R] | Non prioritario |
| SeanReg/nav2_wavefront_frontier_exploration | 2025-08-22, 60 stelle [V] | MIT | Python, Nav2 | Script dimostrativo, fermo da 16 mesi |
| DaniGarciaLopez/ros2_explorer | 2024-06 [V] | assente | — | **Scartato** |
| gcairone/exploration_go2 | 2026-12-10, 18 stelle [V metadati] | assente | Go2, Nav2 | Solo come esempio su robot a zampe; senza licenza |
| ntnu-arl/gbplanner_ros (GBPlanner 3 / OmniPlanner, arXiv 2603.04284) | 2026-10-13 [V] | BSD-3 | mappa volumetrica, LiDAR/depth; il README guida all'installazione su Ubuntu 20.04 | **Scartato per ora**: pesante, per robot con sensori a largo campo |
| caochao39/tare_planner | 2026-05-25; branch `humble-jazzy` e `lyrical` [V] | **nessuna** | LiDAR 3D, ambiente CMU | **Scartato**: licenza assente |
| MichaelFYang/far_planner | 2026-10-27; testato Humble e Jazzy [V] | **nessuna** | LiDAR 3D, ambiente CMU | **Scartato**: idem |
| RRT exploration | — | — | ROS 1 | **Scartato** [R] |

## Analisi

### C1. Mappa di elevazione su CPU in ROS 2

**Non esiste un port mantenuto di `elevation_mapping`.** Il repository di ANYbotics è archiviato e
il suo branch `ros2` è fermo al 2 febbraio 2022 [V]; i fork ROS 2 sono personali, senza licenza o
senza manutenzione [V metadati]. L'alternativa è FastDEM, oppure una mappa propria sopra
`grid_map_core`.

**FastDEM.** Il README dichiara "100+ Hz su Jetson Orin, circa 10 ms per scan, solo CPU", con un
Velodyne VLP-16 (circa 30 000 punti per scan) su mappa 15x15 m a 0,1 m [V come dichiarazione
dell'autore: non è un benchmark indipendente]. Ha modelli di sensore per RGB-D, stimatori Kalman e
a quantili, raycasting, inpainting ed estrazione di feature (`slope`, `step`, `roughness`,
`curvature`) [V]. I punti deboli: un solo autore, nessuna release etichettata, ROS 2 testato solo su
Humble, 4 issue aperte [V]. Su Jazzy va compilato da sorgente e provato: è l'incognita principale.

**Sul Pi 4 la depth va decimata.** A 848x480 pieni arrivano 407 000 punti per frame, 12 milioni al
secondo a 30 Hz: nessun candidato CPU è realistico [S]. Il bersaglio è circa 25 000 punti per frame
a 10 Hz. Un core Cortex-A72 rende circa la metà di un A78AE dell'Orin, quindi l'attesa è di 20-40 ms
per aggiornamento, cioè il 20-40 % di un core a 10 Hz, più la conversione da depth a nuvola di punti
[S]. Con una mappa di 4x4 m a 2 cm (200x200, 40 000 celle) il post-processing è piccolo [S].

Le leve per arrivare a 25 000 punti sono tre e si sommano: un profilo depth nativo più basso
(424x240 o 480x270), il filtro di decimazione di librealsense, il ritaglio della metà inferiore
dell'immagine. C'è un effetto collaterale utile: la distanza minima misurabile di una stereo camera
scala con la risoluzione orizzontale, quindi a 424 px si dimezza rispetto a 848 px [R, valore per
la D455 non riletto sul datasheet]. Il valore di partenza è 350 mm a 848x480 (dato dell'area
percezione, riportato nelle decisioni comuni).

**`grid_map` e i suoi filtri.** `grid_map_filters` in Jazzy contiene `NormalVectorsFilter`,
`CurvatureFilter`, `MathExpressionFilter`, `SlidingWindowMathExpressionFilter`,
`MeanInRadiusFilter`, `MinInRadiusFilter`, `ThresholdFilter` e altri [V]. Bastano a calcolare
pendenza (dalle normali), rugosità (deviazione in finestra) e gradino (massimo meno minimo in
finestra) con il solo YAML. `grid_map_pcl` converte nuvole in grid_map ma è pensato per l'uso
offline [R].

**OctoMap e STVL** servono a un solo compito: marcare nella costmap gli ostacoli alti, come pareti
e gambe di tavoli. STVL è LGPL-2.1: caricato come plugin dinamico non contamina il codice MIT del
repository, ma in un uso commerciale va distribuito rispettando la LGPL [S, non è un parere legale].

**Limiti che non dipendono dalla libreria.**

- Tutte le mappe di elevazione integrano le misure usando la posa del robot. Hexy non ha feedback
  dei servo né, oggi, contatti ai piedi: la posa viene solo dalla visione, e ogni errore di posa
  diventa un gradino finto nella mappa. La mappa di ANYbotics propagava l'incertezza di posa;
  FastDEM offre una fusione dell'incertezza non verificata nel dettaglio [R].
- Con la camera a 10-15 cm da terra (quota ipotizzata: non è nel repository) l'incidenza sul
  pavimento è radente: a 1 m una cella di 2 cm riceve pochissimi pixel e l'errore di profondità
  diventa quasi tutto errore di quota [S].
- Tra la distanza minima della camera e i piedi anteriori c'è terreno che non si vede più: gli
  appoggi si scelgono sulla memoria della mappa, non sulla vista corrente [S].
- Corpo e zampe entrano nel campo: serve un filtro di auto-occlusione, anche solo un ritaglio in
  frame `base_link` [S].

**Per scheda di bordo [S].** Pi 4: mappa a 5-10 Hz con depth decimata, niente di più. LattePanda
Delta (Celeron N5105, 4 core): circa il doppio. LattePanda Alpha (Core m3-8100Y, 2 core / 4
thread): simile in multi-thread, migliore in single-thread. In nessuno dei tre casi la mappa a
piena risoluzione sta a bordo.

### C2. Mappa di elevazione su GPU remota

**`elevation_mapping_cupy`** è allineato alla distro scelta e attivo nel 2026 [V]. L'ipotesi
iniziale di un port ROS 2 "a funzioni ridotte" è vera in parte, e in via di recupero:

- La v2.1.0 (2026-02-16) dichiarava supportato il solo ingresso `PointCloud2`, con fusione di
  immagini e semantica fuori dal percorso supportato e `plane_segmentation/` disabilitata con un
  file `COLCON_IGNORE` [V].
- La v2.2.0 (2026-07-20) riporta in elenco i "semantic workflows", il servizio `clear_map`, i filtri
  di inpainting e despike, e tempi misurati su RTX 4090 [V].
- Sul branch `ros2` la cartella `plane_segmentation/` contiene ancora `COLCON_IGNORE`, e l'issue
  #139 "ROS 2 Port of convex_plane_decomposition_ros" (2026-02-25) è aperta [V]. Manca quindi la
  decomposizione in piani convessi, cioè il pezzo che i quadrupedi ETH usano per scegliere gli
  appoggi sulle scale: va sostituita (vedi C5).
- La configurazione di default è per robot grandi: risoluzione 0,1 m, mappa di 20 m, pubblicazione
  a 5 Hz, esempi per `menzi` (un escavatore), `turtle_bot`, `synthetic` [V]. Per Hexy si portano a
  0,02 m e 4 m; è solo configurazione, ma nessuno ha pubblicato un setup per un robot di 30 cm [S].
- Il filtro di percorribilità appreso è una piccola CNN addestrata per robot della taglia di ANYmal
  [R]: su celle da 2 cm e per un esapode il suo significato cambia. Conviene usare i layer
  geometrici e una soglia propria finché un simulatore non permette di riaddestrarla.
- L'issue #141 "ros2 docker not working" (2026-03-04) è aperta [V]: mezza giornata di messa in
  opera va messa in conto [S].
- Wild Visual Navigation si integra solo con il branch ROS 1 [V].

**nvblox** ricostruisce su GPU un volume TSDF e il suo campo di distanza ESDF, e pubblica una mesh
e una fetta 2D per Nav2 attraverso il plugin `nvblox_nav2` [V]. NVIDIA dichiara 0,1-0,8 ms per
integrazione TSDF a 5 cm su desktop con 3090/5090 [V come numeri del produttore]. Funziona con
RealSense su x86_64 con GPU discreta, e chiede 30 Hz con jitter di ±2 ms sugli imager [V]. Per Hexy
i limiti sono tre: la fetta 2D presuppone un pavimento a quota nota, che sulle scale non esiste;
il voxel da 5 cm è grosso per un robot con passo di pochi centimetri; l'ultima serie richiede
Lyrical. Un nodo Lyrical nel container remoto può parlare con nodi Jazzy finché i tipi di messaggio
coincidono, ma non è una configurazione garantita [S].

**La latenza è accettabile? Dipende da che cosa aspetta la mappa.** La depth grezza a 848x480,
16 bit, 30 Hz pesa 24,4 MB/s, cioè 195 Mbit/s (calcolo): non passa su un Wi-Fi reale. Le opzioni
in salita, tutte stimate [S]:

| Flusso in salita | Banda | Costo CPU sul Pi 4 |
|---|---|---|
| 848x480 a 30 Hz, lossless (PNG `compressedDepth` o zstd) | 40-65 Mbit/s | alto: 15-30 ms per frame, un core quasi pieno |
| 424x240 a 15 Hz, lossless | 3-6 Mbit/s | basso: 2-5 ms per frame |
| 424x240 a 15 Hz, RVL (in `compressed_depth_image_transport`) | 4-8 Mbit/s | molto basso |
| Depth come video H.264/H.265 a 10-12 bit | 1-3 Mbit/s | sconsigliato per la geometria: artefatti sui bordi |

`image_transport_plugins` 4.0.7 e `point_cloud_transport_plugins` 4.0.4 sono in Jazzy;
`zstd_image_transport` non risulta nel rosdistro Jazzy [V]. Il budget temporale per il percorso
424x240 a 15 Hz, anch'esso stimato [S]:

| Tappa | Tipico | Coda (5 % peggiore) |
|---|---|---|
| Esposizione e lettura USB | 20-35 ms | 50 ms |
| Compressione a bordo | 3-8 ms | 15 ms |
| Wi-Fi in salita (5 GHz, stessa stanza) | 2-8 ms | 50-200 ms |
| Decompressione, depth → nuvola, fusione su GPU | 5-15 ms | 30 ms |
| Attesa della pubblicazione della mappa (10 Hz) | 0-100 ms, media 50 | 100 ms |
| Wi-Fi in discesa e deserializzazione | 3-10 ms | 50-200 ms |
| **Totale** | **80-180 ms** | **300-600 ms** |

Anche la discesa va tenuta piccola: 200x200 celle per 4 byte fanno 160 kB per layer, e tre layer a
10 Hz 38 Mbit/s (calcolo), troppo. Un ritaglio di 2x2 m (100x100) con due layer costa 6,4 Mbit/s, o
meno con `float16` o compressione.

Il giudizio, per uso:

- **Mappa per la pianificazione** (globale, lenta): 100-500 ms sono irrilevanti. Sì, in remoto.
- **Scelta degli appoggi**: un esapode di questa taglia cammina a 0,05-0,15 m/s [S, da confermare
  in [04-locomozione.md](04-locomozione.md)]; in 150 ms si sposta di 0,7-2 cm, circa una cella. Il
  terreno è statico e la mappa è in un frame fisso (`odom`): una mappa vecchia di 150 ms è ancora
  giusta, a patto che la posa sia stimata a bordo e la mappa venga riletta con la posa corrente.
  A queste condizioni il remoto regge la scelta degli appoggi fatta un passo prima [S]. Per
  confronto, i quadrupedi ETH aggiornano la mappa a bordo a 20-30 Hz [R, arXiv 2204.12876:
  l'abstract non riporta numeri] e camminano 5-10 volte più veloci [R].
- **Riflessi** (piede che scivola, gradino mancato): non possono dipendere dalla rete. Hexy oggi
  non ha i sensori per averli nemmeno a bordo: è un limite della locomozione, non della rete.

Tre condizioni tecniche accompagnano il remoto. Gli orologi dei due computer vanno sincronizzati
(chrony o PTP), perché la fusione usa la posa all'istante dello scatto: 20 ms di errore a 0,1 m/s
valgono 2 mm, tollerabili; una deriva non controllata no [S]. I messaggi grandi su Wi-Fi si
frammentano e si perdono con DDS: la scelta comune è `rmw_zenoh` (0.2.13 in Jazzy [V]), con depth
sempre lossless. CUDA 12 per cupy e CUDA 13 per Isaac ROS chiedono due container distinti, se mai
servissero entrambi [V requisiti, S conseguenza].

### C3. Percorribilità per un esapode e integrazione con Nav2

**Stato di Nav2.** L'ultima release è la 1.5.4 (2026-12-12), serie Lyrical; Jazzy è alla 1.3.14
(2026-10-17), Kilted alla 1.4.2; i binari Lyrical sono per Ubuntu 26.04 (`resolute`) [V]. Per
Jazzy esistono binari arm64 di `navigation2`, `nav2-mppi-controller`, `nav2-smac-planner`,
`nav2-route` e `opennav-docking`, tutti 1.3.14 [V]. La pagina dei plugin non elenca alcun layer di
elevazione, percorribilità, grid_map o nvblox; i più vicini sono il *Ground Consistency Layer*
(tutorial, per LiDAR 3D) e il *Semantic Segmentation Layer* [V]. La roadmap (Lyrical e "M-Turtle")
non ha voci su 3D o 2.5D, navigazione non planare, più piani, robot a zampe o esplorazione; l'unica
affine è "initial prototype of a framework for environmental modeling, sensor processing, and
external model integration" [V]. Il supporto "Legged" è una colonna della tabella dei plugin: il
robot è trattato come una base che accetta un comando di velocità `cmd_vel`, senza pianificazione
degli appoggi [V tabella, S interpretazione].

**Percorribilità geometrica.** Per Hexy va definita da tre grandezze sulla mappa 2.5D: pendenza,
rugosità e altezza del gradino, con soglie ricavate dalla cinematica della zampa [S]. I metodi
appresi esistenti sono tarati su robot dieci volte più grandi e su ROS 1 [R]. Le soglie dipendono
da altezza massima del passo, massa e coppia reale dei servo, nessuna nota: con zampa distesa di
226 mm il gradino superabile camminando è probabilmente 3-5 cm, e oltre serve una manovra dedicata
[S, da confermare in [04-locomozione.md](04-locomozione.md)].

**Il ponte va scritto e posseduto.** Non c'è un plugin ufficiale. La via breve è un nodo che
pubblica un `OccupancyGrid` con `GridMapRosConverter::toOccupancyGrid`, letto da uno `StaticLayer`;
la via pulita è un layer costmap proprio. I due layer di terzi in tabella sono repository personali
con zero stelle [V]: servono da traccia, non da dipendenza. Con una mappa che scorre insieme al
robot lo `StaticLayer` va usato in modalità rolling con aggiornamenti completi [S].

**Planner e controller per un olonomo lento.** Dalla tabella ufficiale dei plugin [V]:

| Plugin | Drivetrain dichiarati | Giudizio per Hexy |
|---|---|---|
| NavFn | Differential, Omnidirectional, Legged | Va bene, il più leggero |
| **SmacPlanner2D** | Differential, Omnidirectional, Legged | **Scelta**: A* su griglia, rispetta il costo graduato |
| SmacPlannerHybrid | Ackermann (principale), Differential, Omni, Legged | Inutile: Hexy ruota sul posto |
| SmacPlannerLattice | tutti, anche "Arbitrary / Custom" | Più avanti, per primitive di moto specifiche |
| **MPPI** | Differential, Omni, Ackermann (`mppi::OmniMotionModel`) | **Scelta** se la CPU regge; "100+ Hz su Intel i5 di quarta generazione" [V dichiarazione], nessun dato ARM nella pagina [V] |
| **DWB** | Differential, Omnidirectional, Legged | **Riserva leggera**, supporta la velocità laterale |
| Regulated Pure Pursuit | Ackermann, Legged, Differential | No: non usa la traslazione laterale |
| Graceful | Differential, Omni, Legged | Alternativa semplice |
| Rotation Shim | Differential, Omni | Davanti a MPPI o DWB: ruota verso il percorso prima di partire, così la camera guarda dove si va |

Con una sola camera frontale conviene penalizzare il moto laterale e all'indietro anche se il robot
è olonomo, perché lì non vede: lo si fa con i limiti di velocità e i critic di MPPI o DWB [S].
Carico sul Pi 4 [S]: MPPI a 20 Hz con 500-1000 traiettorie e orizzonte breve dovrebbe stare in un
core; i default (2000 traiettorie a 30 Hz) no. Costmap locale di 3x3 m a 2-3 cm; il robot è lento,
quindi 10 Hz di controllo bastano.

**Il limite della costmap 2D.** Non distingue una salita di 3 cm da una discesa di 3 cm, né la
direzione di attraversamento: un gradino è percorribile di fronte e non di lato [S]. Va bene per il
terreno irregolare basso; per le scale no.

### C4. Navigazione su più piani e scale come transizione

Non esiste un pacchetto ROS 2 pronto che faccia "Nav2, scale e cambio mappa" per un robot a zampe.
Il disegno consolidato è una mappa 2D per piano più un grafo topologico i cui archi speciali sono
le scale. `nav2_route`, il server che pianifica su un grafo di nodi e archi invece che su una
griglia, è già nel branch `jazzy` insieme a `nav2_docking`, `nav2_following`, `nav2_loopback_sim` e
`nav2_graceful_controller` [V]: non serve cambiare distro per averlo.

Disegno proposto [S]:

1. Ogni piano ha la sua mappa 2D e la sua costmap. Le scale compaiono in entrambe come zone non
   percorribili dal planner libero.
2. Il grafo `nav2_route` (GeoJSON) ha nodi "piede della scala, piano 0" e "testa della scala,
   piano 1", uniti da un arco con metadati: numero di gradini, alzata, pedata, direzione, mappa di
   destinazione.
3. Un'operazione plugin sull'arco lancia l'azione `ClimbStairs`, che usa il modello della scala di
   C5 e non Nav2. In uscita: `LoadMap` del piano nuovo, rilocalizzazione, ripresa.
4. All'inizio il grafo è scritto a mano dopo una mappatura telecomandata. L'esplorazione che
   scopre le scale e aggiunge archi è l'ultimo passo, non il primo.

**RTAB-Map** gestisce la multi-sessione caricando sessioni successive nello stesso database [V].
Con una localizzazione a 6 gradi di libertà la quota è nota, quindi il piano si ricava dalla z; ma
la mappa 2D proiettata schiaccia i piani uno sull'altro se non si filtra per quota, una RGB-D in
una tromba di scale ha poca texture e campo stretto, e la perdita di tracking durante la salita è
il rischio concreto [S]. Il carico (462 ms per frame su Pi 5, misura esterna citata nel contesto)
lo colloca sul remoto o su x86.

**StrataSLAM** dichiara proprio ciò che manca: una submap per piano, il riconoscimento delle
transizioni (scale, rampe, ascensori) e la gestione dei piani identici, che producono falsi loop
closure [V README]. Ha sette settimane di vita, un carico CPU ignoto, e nel thread di annuncio non
c'è alcuna risposta critica [V]: va provato su una registrazione, non adottato.

Due riserve pesano su tutta la domanda. Ciò che è pubblicato su scale e più piani usa LiDAR 3D e
quadrupedi con propriocezione: con sola RGB-D e nessun feedback, Hexy è fuori dal perimetro di quei
lavori [S]. E il rilevamento della transizione di piano con IMU o barometro oggi non è disponibile,
perché l'IMU della D455 sul Pi non è affidabile; lo diventa con l'IMU esterno previsto dalle
decisioni comuni.

### C5. Rilevamento e modellazione delle scale da depth

`staircase_autonomy` è il codice riusabile più vicino, ma è su Humble, vuole nuvole registrate da
uno SLAM oppure una camera perfettamente livellata, ed è nato per LiDAR su robot grandi [V]. Per
Hexy la proposta è un rilevatore proprio, piccolo, su CPU [S]:

1. Nuvola decimata (circa 20 000 punti), ruotata in un frame allineato alla gravità. La gravità
   viene dall'IMU se affidabile, altrimenti dal piano del pavimento stimato con RANSAC prima di
   avvicinarsi.
2. Estrazione iterativa di piani; scarto di quelli né orizzontali né verticali, con tolleranza 10°.
3. Raggruppamento dei piani verticali con normale comune: sono le alzate. La normale comune dà la
   **direzione** della scala, la distanza orizzontale tra alzate consecutive la **pedata**, la
   differenza di quota tra i bordi superiori l'**alzata**.
4. Conferma con almeno tre gradini coerenti: alzata e pedata costanti entro il 15 %.
5. **Numero di gradini**: da sotto è spesso non osservabile oltre i primi 3-5, e si aggiorna
   salendo. Il modello deve dichiarare "almeno N", non "N".

Costo sul Pi 4 [S]: RANSAC di 6-8 piani su 20 000 punti, 30-80 ms. Non deve girare sempre: parte
quando la mappa di elevazione segnala una discontinuità periodica davanti al robot, a 2-5 Hz.
Un'alternativa più economica lavora sulla mappa di elevazione: il profilo di quota lungo la
direzione di marcia mostra la gradinata come funzione a scalini, e l'autocorrelazione del gradiente
dà la pedata. È però più sensibile ai buchi della mappa [S].

I limiti sono fisici. L'errore di una stereo cresce con il quadrato della distanza [R]: a 1,5-2 m
un'alzata di pochi centimetri può sparire nel rumore, e la finestra utile per modellare è stretta,
indicativamente tra 0,4 e 1,5 m [S]. Alzate aperte (scale senza frontalino), moquette scura e
superfici lucide mettono in difficoltà la stereo attiva [R]. Durante la salita il corpo si inclina,
la camera guarda in alto e il gradino sotto le zampe esce di vista: serve la memoria della mappa o
una seconda vista [S]. L'occlusione delle pedate è trattata nei rischi.

### C6. Esplorazione autonoma di ambienti sconosciuti

Nav2 non ha un modulo di esplorazione e non lo ha in roadmap [V]. Per un robot lento, con campo
visivo di circa 87° orizzontali [R, datasheet della D455 non riletto], la soluzione ragionevole è
l'esplorazione a frontiere su griglia 2D: `explore_lite` prende la mappa di occupazione, trova le
celle di confine tra noto e ignoto, sceglie una frontiera con un costo (distanza, dimensione) e
manda un goal a Nav2. I planner da competizione (TARE, FAR, GBPlanner) presuppongono LiDAR 3D a
360°, e i primi due non hanno licenza [V].

Tre adattamenti per Hexy [S]:

- **Campo stretto.** All'arrivo su una frontiera, ruotare di 360° (o ±90°) prima di ricalcolare;
  altrimenti la mappa cresce solo in un cono e le frontiere laterali restano aperte a lungo. Basta
  il behavior `Spin` di Nav2.
- **Robot lento.** A 0,1 m/s dieci metri costano 100 secondi: il peso della distanza deve dominare
  nel costo, con un'isteresi sul cambio di frontiera per non oscillare.
- **Sorgente della griglia.** La mappa 2D viene dalla proiezione dello SLAM visivo o dalla
  percorribilità accumulata; con una depth rumorosa le frontiere fasulle abbondano. Un progetto
  didattico del 2026 segnala che "l'inflazione del costmap marcava come bloccate frontiere valide"
  [R].

L'esplorazione a frontiere 2D non scopre le scale come passaggi: le vede come ostacoli. Collegare
il rilevatore di C5 all'esplorazione per annotare "qui c'è una scala" è lavoro proprio [S].

## Raccomandazione

### Risposte alle sei domande

- **C1.** Nessun port mantenuto di `elevation_mapping`. Usare **FastDEM** su depth decimata, con
  `grid_map` 2.2.2 da apt; riserva: mappa propria di 200-300 righe su `grid_map_core`.
- **C2.** **`elevation_mapping_cupy` v2.2.0** nel container remoto Jazzy con CUDA 12. La latenza è
  accettabile per la pianificazione; per gli appoggi solo con posa a bordo e 95° percentile sotto
  250 ms (benchmark B3); mai per i riflessi. nvblox resta riserva.
- **C3.** Percorribilità geometrica (pendenza, rugosità, gradino) con soglie fornite dalla
  locomozione; ponte proprio verso la costmap; `SmacPlanner2D`, MPPI con modello `Omni` a parametri
  ridotti, `Rotation Shim` davanti; riserva `DWB`.
- **C4.** Una mappa per piano, grafo `nav2_route`, scala come arco che lancia `ClimbStairs`, cambio
  mappa con `LoadMap`. StrataSLAM da provare su registrazione. **Subordinata** alla prova che un
  gradino si sale.
- **C5.** Rilevatore proprio con RANSAC di piani, modello "almeno N gradini", `staircase_autonomy`
  come riferimento di lettura. Prima di scrivere codice: il benchmark B5.
- **C6.** `m-explore-ros2` (`explore_lite`) da sorgente, con rotazione sul posto a ogni frontiera;
  riserva `frontier_exploration_ros2`.

Tutto ciò che è raccomandato è BSD-3, MIT o Apache-2.0; STVL (LGPL-2.1) è un plugin opzionale. Sono
stati evitati i repository GPL e quelli senza licenza.

### Architettura: a bordo e in remoto

**A bordo** (Pi 4 oggi):

- Depth D455 a profilo ridotto (424x240 o 480x270, 15 Hz), con ritaglio e decimazione.
- Mappa di elevazione locale robot-centrica: 3-4 m, celle da 2 cm, 5-10 Hz, FastDEM. È la mappa
  degli appoggi e quella che garantisce il funzionamento senza rete.
- Feature di percorribilità geometriche e conversione in costmap locale (nodo proprio).
- Nav2 1.3.14: `SmacPlanner2D`, MPPI `Omni` ridotto (o `DWB`), `Rotation Shim`, `nav2_route` per il
  grafo dei piani, `collision_monitor` come ultima difesa.
- Rilevatore di scale a richiesta, 2-5 Hz.
- Cane da guardia sull'età della mappa remota: oltre una soglia (per esempio 500 ms) il robot
  rallenta o si ferma in appoggio statico. Un esapode è staticamente stabile da fermo.

**In remoto** (container con GPU NVIDIA, Jazzy, CUDA 12):

- `elevation_mapping_cupy` v2.2.0: mappa più grande e più densa, layer di percorribilità di
  confronto, inpainting e despike.
- SLAM pesante e mappa globale, eventualmente StrataSLAM per i piani.
- Esplorazione e pianificazione globale possono stare da entrambe le parti; in remoto alleggeriscono
  il Pi. In coerenza con le decisioni comuni, dal remoto arrivano piani con scadenza, mai setpoint.

**Requisiti verso le altre aree.** Rete: 5-10 Mbit/s garantiti in salita e altrettanti in discesa,
orologi sincronizzati, messaggi da 50-200 kB [S]. Percezione: una posa a 6 gradi di libertà in
`odom` a 15 Hz o più, stimata a bordo, con deriva verticale contenuta e direzione di gravità.
Locomozione: gradino e pendenza massimi, ingombro dei piedi, velocità di crociera, un'azione
`ClimbStairs` separata da `cmd_vel`, e `cmd_vel` olonomo (vx, vy, wz).

### Alternative di riserva

- **Wi-Fi o GPU non all'altezza**: tutto a bordo, solo mappa locale; navigazione su costmap 2D con
  STVL per gli ostacoli. Funziona su terreno piano e piccoli dislivelli; le scale restano fuori.
- **Il Pi 4 non regge mappa locale, odometria visuale e Nav2 insieme**: a bordo restano camera,
  odometria visuale e controllo; mappa e Nav2 vanno in remoto e il robot si ferma quando la rete
  cade. Accettabile solo come tappa intermedia.
- **RTX 30xx o superiore con 8 GB, e si accetta un container Lyrical o Isaac ROS 4.x**: nvblox per
  ostacoli 3D ed ESDF, mantenendo la mappa 2.5D a bordo.

## Rischi e incognite

### I quattro conflitti segnalati

1. **Isaac ROS su Lyrical.** Isaac ROS corrente (nvblox v5.2-0) richiede ROS 2 Lyrical; robot,
   Nav2 1.3.14, `grid_map` 2.2.2 ed `elevation_mapping_cupy` v2.2.0 sono su Jazzy [V]. L'ultima
   serie verificata per Jazzy è la 4.0; la distro della 4.6 non è stata verificata. Decisione
   comune: Isaac ROS resta riserva. Verifica, se servisse: leggere i requisiti della 4.6 e la
   licenza della libreria `nvblox`, che GitHub riporta come "NOASSERTION".
2. **Inclinazione della camera.** La mappa di elevazione la vuole verso il basso, SLAM e
   rilevamento delle scale orizzontale o verso l'alto: una sola camera fissa non soddisfa tutti.
   Le note di quest'area indicano 20-30° come inclinazione utile alla mappa e 15-20° come
   compromesso; le decisioni comuni scrivono 30-45°. **I due intervalli non coincidono** e nessuno
   è misurato. Opzioni: compromesso fisso, servo di tilt, seconda camera [S]. Verifica: benchmark
   B5 a 0° e a 20°, più la scatola di altezza nota descritta sotto.
3. **La camera bassa non vede le pedate.** Con l'occhio a quota h, la pedata del gradino k è
   visibile solo se k per l'alzata è minore di h, più ciò che l'inclinazione concede. Con h = 12 cm
   e alzata di 17 cm non si vede **nessuna** pedata: solo alzate e spigoli [S, geometria]. La scala
   si modella dalle alzate e gli appoggi si deducono dal modello, non dall'osservazione. L'altezza
   di montaggio non è nel repository: va misurata.
4. **Il robot non si accorge di essere bloccato.** Una segnalazione del 23 dicembre 2026 su un
   quadrupede piccolo (Mini Pupper 4, LiDAR 2D, slam_toolbox, Nav2 Jazzy) descrive Nav2 che
   dichiara "goal reached" con il robot fermo sul primo gradino: l'odometria da velocità comandata
   avanza mentre il robot è incastrato, e il goal checker usa una trasformata `map → odom` vecchia;
   l'autore cita la PR #5499 di Lyrical come correzione non ancora provata [V il post, R il
   contenuto]. Hexy ha lo stesso difetto di fondo: senza feedback dei servo un'odometria "da
   comando" mente. L'odometria deve venire dalla visione; i contatti ai piedi e l'IMU esterno
   previsti dalle decisioni comuni sono il rimedio da progettare.

### Altri rischi

- **Fattibilità meccanica delle scale.** Le note di quest'area dicono che con alzata standard di
  16-18 cm e femore più tibia di 197 mm la salita è "al limite cinematico e quasi certamente oltre
  la coppia dei servo" [S]. La stima del coordinatore è più severa: alzata massima teorica 139 mm a
  corpo orizzontale, quindi un gradino standard è oltre il limite, non al limite. Con gradini
  bassi (5-8 cm) il problema cambia natura. C4 e C5 hanno senso solo se
  [04-locomozione.md](04-locomozione.md) dimostra che un gradino si sale.
- **Carico sul Pi 4.** L'architettura mette a bordo mappa locale, Nav2 e la posa a 15 Hz; le
  decisioni comuni dicono che il Pi 4 non regge SLAM e mappa di elevazione insieme. Regge solo se a
  bordo resta la sola odometria visuale e lo SLAM completo va in remoto: da misurare (B2, B4).
- **LattePanda.** Le note stimano un margine di 2-4 volte sul Pi 4 [S]; le decisioni comuni
  sconsigliano l'acquisto. Non cambia la raccomandazione: la decimazione resta necessaria.
- **FastDEM, `m-explore-ros2` e `staircase_autonomy` su Jazzy**: nessuno dei tre è stato compilato.
- **API non rilette**: `LoadMap`, gli hook di `nav2_route` in Jazzy e la firma di
  `toOccupancyGrid` vanno riletti sulla documentazione prima di progettare il behavior tree.
- **Qualità della mappa con camera radente**: registrare un bag con una scatola di altezza nota
  (5 cm) a 0,5 / 1 / 1,5 m e misurare l'altezza ricostruita.
- **StrataSLAM con una D455 da sola** e `elevation_mapping_cupy` a 2 cm: riprodurre nel container
  remoto un bag registrato sul robot.
- **Non verificati**: i numeri del datasheet D455; il contenuto dei paper oltre l'abstract (arXiv
  2204.12876, 2501.04170, 2405.01918, 2308.06715, 2603.04284); GraphNav di Spot; Open-RMF sulle
  scale; la taglia del robot su cui è addestrato il filtro di percorribilità di cupy.

### Benchmark da eseguire

Da fare quando il Pi non è condiviso. I nomi di topic e launch marcati vanno confermati.

**B1 — FastDEM compila su Jazzy/arm64**, nel dev container:

```sh
mkdir -p /tmp/fastdem_ws/src && cd /tmp/fastdem_ws/src
git clone --depth 1 https://github.com/Ikhyeon-Cho/FastDEM.git
cd /tmp/fastdem_ws && source /opt/ros/jazzy/setup.bash
sudo apt-get install -y ros-jazzy-grid-map-msgs ros-jazzy-tf2-eigen libyaml-cpp-dev libspdlog-dev
colcon build --packages-up-to fastdem_ros2 --cmake-args -DCMAKE_BUILD_TYPE=Release
```

**B2 — Carico della mappa sul Pi 4.** Ripetere a 848x480, 424x240 e con decimazione 2 e 4.
Criterio: meno del 50 % di un core a 10 Hz.

```sh
ros2 bag record -o /tmp/hexy_depth /camera/camera/depth/image_rect_raw \
  /camera/camera/depth/camera_info /tf /tf_static --max-cache-size 200000000
ros2 launch fastdem_ros2 run.launch.py &
ros2 bag play /tmp/hexy_depth --rate 1.0
pidstat -u -r -p "$(pgrep -f fastdem)" 1 60
ros2 topic hz /fastdem/elevation_map        # nome del topic da confermare nel launch
```

**B3 — Latenza andata e ritorno.** Mediana, 95° e 99° percentile su 5 minuti, robot fermo e in
movimento per la casa. Criterio: 95° percentile sotto 250 ms per usare la mappa remota per gli
appoggi.

```sh
chronyc tracking                                   # offset sotto 1 ms prima di misurare
iperf3 -c <host-remoto> -t 30 -u -b 20M            # perdita e jitter del collegamento
ros2 topic delay /camera/camera/depth/image_rect_raw/compressedDepth   # sul remoto
ros2 topic delay /elevation_mapping_cupy/elevation_map                 # sul Pi
ros2 topic bw /elevation_mapping_cupy/elevation_map
```

**B4 — Nav2 sul Pi 4**, con `nav2_loopback_sim` e nessun hardware. Confrontare MPPI (batch 500 /
1000 / 2000, a 10 e 20 Hz) con DWB. Criterio: controller sotto il 60 % di un core senza superare il
periodo di controllo.

```sh
ros2 launch nav2_bringup tb3_loopback_simulation.launch.py   # nome da confermare in Jazzy
pidstat -u -p "$(pgrep -d, -f 'controller_server|planner_server')" 1 60
```

**B5 — Precisione sulle scale.** Bag davanti a una scala misurata con il metro, da 0,5 / 1 / 1,5 m,
camera a 0° e a 20°; confronto di alzata e pedata stimate. Criterio: errore sotto 1 cm sull'alzata.

### Dati del proprietario che servono a quest'area

- **Alzata e pedata dei gradini** da superare: decidono se C4 e C5 hanno un seguito.
- **Altezza e inclinazione di montaggio della camera**: non sono nel repository, e pesano sulla
  mappa più della scelta della libreria.
- **Modello della GPU remota.** Per cupy basta una scheda con CUDA 12 e 4 GB [S]; per Isaac ROS
  serve Ampere (RTX 30xx) o successiva con 8 GB [V]. Con una GTX 10xx o una RTX 20xx nvblox
  ufficiale è escluso.
- **Tipo di Wi-Fi.** Con 2,4 GHz o 802.11n affollato le code della tabella di latenza raddoppiano
  [S]: in quel caso va in remoto solo la mappa di pianificazione.
- **Scheda di bordo**, se cambia; **massa e coppia reale dei servo**, per le soglie di
  percorribilità; **batteria**, perché esplorare un appartamento può chiedere decine di minuti di
  cammino continuo [S].
- **Cloud a pagamento**: non pertinente qui, la latenza verso un cloud pubblico esclude l'uso per
  gli appoggi [S].

## Fonti

| URL | Consultata | Tipo | Cosa ne è stato ricavato |
|---|---|---|---|
| https://github.com/ANYbotics/elevation_mapping | 2026-12-25 | repository | archiviata, "no longer actively maintained", branch `ros2` fermo al 2022-02 |
| https://github.com/ANYbotics/grid_map | 2026-12-25 | repository | branch `jazzy` 2.2.2, pacchetti, verso di `grid_map_costmap_2d` |
| https://github.com/ANYbotics/grid_map/tree/jazzy/grid_map_filters/src | 2026-12-25 | repository | elenco dei filtri disponibili in Jazzy |
| https://raw.githubusercontent.com/ros/rosdistro/master/jazzy/distribution.yaml | 2026-12-25 | indice ufficiale | versioni Jazzy di grid_map, navigation2, octomap_mapping, STVL, rtabmap, transport plugin, rmw_zenoh; assenze (mesh_navigation, Bonxai, explore_lite, nvblox, zstd) |
| http://packages.ros.org/ros2/ubuntu/dists/noble/main/binary-arm64/Packages.gz | 2026-12-25 | indice apt | binari arm64 Jazzy e loro versioni; `nav2-route` in Jazzy |
| https://github.com/Ikhyeon-Cho/FastDEM | 2026-12-25 | repository | README, dipendenze, prestazioni dichiarate, licenza, date |
| https://github.com/leggedrobotics/elevation_mapping_cupy | 2026-12-25 | repository | branch `ros2`, requisiti, `plane_segmentation/COLCON_IGNORE`, issue #139 e #141, `core_param.yaml` |
| https://github.com/leggedrobotics/elevation_mapping_cupy/releases | 2026-12-25 | release notes | contenuto di v2.1.0 e v2.2.0 |
| https://arxiv.org/abs/2204.12876 | 2026-12-25 | paper (abstract) | contesto di `elevation_mapping_cupy`; nessun numero nell'abstract |
| https://github.com/iit-DLSLab/elevation_mapping_gpu_ros2 | 2026-12-25 | repository | port Humble di terzi, stato |
| https://github.com/NVIDIA-ISAAC-ROS/isaac_ros_nvblox | 2026-12-25 | repository | v5.2-0, uscite (costmap 2D, mesh), tempi dichiarati, licenza |
| https://github.com/nvidia-isaac/nvblox | 2026-12-25 | repository | libreria solo GPU; licenza non riconosciuta |
| https://nvidia-isaac-ros.github.io/getting_started/requirements.html | 2026-12-25 | documentazione ufficiale | "latest": ROS 2 Lyrical, GPU Ampere+ 8 GB, driver, CUDA 13 |
| https://nvidia-isaac-ros.github.io/v/release-4.0/getting_started/index.html | 2026-12-25 | documentazione ufficiale | 4.0: ROS 2 Jazzy, Ubuntu 24.04 |
| https://nvidia-isaac-ros.github.io/repositories_and_packages/isaac_ros_nvblox/index.html | 2026-12-25 | documentazione ufficiale | ingressi, uscite, esempi RealSense |
| https://nvidia-isaac-ros.github.io/concepts/scene_reconstruction/nvblox/index.html | 2026-12-25 | documentazione ufficiale | TSDF/ESDF, requisiti sugli imager |
| https://github.com/ros-navigation/navigation2 | 2026-12-25 | repository | pacchetti del branch `jazzy`, `nav2_route/README.md` e uso multi-piano |
| https://github.com/ros-navigation/navigation2/releases | 2026-12-25 | release notes | 1.5.4, 1.3.14, 1.4.2 e relative date |
| https://docs.nav2.org/rolling/configuration_and_development/navigation_plugins/ | 2026-12-25 | documentazione ufficiale | drivetrain per planner e controller, elenco dei layer costmap |
| https://docs.nav2.org/rolling/configuration_and_development/configuration_guide/controller_plugins/mppi_controller/configuring_mppic/ | 2026-12-25 | documentazione ufficiale | modelli di moto MPPI, prestazione dichiarata |
| https://docs.nav2.org/rolling/community/roadmaps/ | 2026-12-25 | documentazione ufficiale | assenza di 3D, più piani, zampe, esplorazione |
| https://discourse.openrobotics.org/t/mini-pupper-4-on-an-obstacle-course-nav2-reports-goal-reached-too-early/61373 | 2026-12-25 | forum ufficiale | Nav2 dichiara il goal raggiunto con il robot fermo sul gradino |
| https://github.com/SteveMacenski/spatio_temporal_voxel_layer | 2026-12-25 | repository | 2.7.0, LGPL-2.1 |
| https://github.com/OctoMap/octomap_mapping | 2026-12-25 | repository | branch `ros2`, 2.3.1, BSD |
| https://github.com/facontidavide/Bonxai | 2026-12-25 | repository | v0.8.0, MPL-2.0 |
| https://github.com/ethz-asl/wavemap | 2026-12-25 | repository | fermo dal 2024, interfaccia ROS 1 |
| https://github.com/ethz-asl/voxblox | 2026-12-25 | repository | fermo dal 2024, ROS 1 |
| https://github.com/naturerobots/mesh_navigation | 2026-12-25 | repository | 3.0.0, Humble/Jazzy/Lyrical, basato su MBF |
| https://github.com/leggedrobotics/wild_visual_navigation | 2026-12-25 | repository | ROS 1, integrazione con il branch `main` di cupy |
| https://github.com/SirErico/nav2_gridmap_traversability_layer | 2026-12-25 | repository di terzi | esempio di layer costmap da grid_map |
| https://github.com/abulhasnat-abdullah/Nav2-Traversability-Layer | 2026-12-25 | repository di terzi | layer costmap per le feature di FastDEM |
| https://github.com/introlab/rtabmap_ros | 2026-12-25 | repository | 0.23.13, binari Jazzy |
| https://github.com/introlab/rtabmap/wiki/Multi-session | 2026-12-25 | wiki ufficiale | multi-sessione; nulla su piani e scale |
| https://github.com/EasyNavigation/StrataSLAM | 2026-12-25 | repository | v1.1.0, Apache-2.0, Jazzy/Lyrical, RGB-D, submap per piano |
| https://discourse.openrobotics.org/t/strataslam-open-source-multi-floor-slam-for-ros-2-stairs-elevators-ramps-identical-floors/59649 | 2026-12-25 | forum ufficiale | annuncio di StrataSLAM, assenza di risposte critiche |
| https://arxiv.org/abs/2608.25366 | 2026-12-25 | paper (abstract) | RAEM: esplorazione multi-piano con quadrupede e LiDAR, nessun codice |
| https://github.com/byangw/PCT_planner | 2026-12-25 | repository | GPL-2.0, fermo al 2025-02 |
| https://github.com/Prassi07/staircase_autonomy | 2026-12-25 | repository | ROS 2 Humble, BSD-3, ipotesi sulla camera |
| https://github.com/Shiaoming/stair-perception | 2026-12-25 | repository | licenza e data |
| https://github.com/szturobotics/Stair-detection-and-modelling-project | 2026-12-25 | repository | GPL-3.0, scartato |
| https://github.com/peter-nebe/stair-step-detector | 2026-12-25 | repository | GPL-3.0, sensore L515 |
| https://github.com/MrChenWang/StairNet-DepthIn | 2026-12-25 | repository | nessuna licenza, scartato |
| https://github.com/robo-friends/m-explore-ros2 | 2026-12-25 | repository | commit del 21-22/12/2026, BSD nel `package.xml` |
| https://github.com/mertgulerx/frontier_exploration_ros2 | 2026-12-25 | repository | Apache-2.0, CI Jazzy, creato 2026-04 |
| https://github.com/SeanReg/nav2_wavefront_frontier_exploration | 2026-12-25 | repository | stato e licenza |
| https://github.com/suchetanrs/roadmap-explorer | 2026-12-25 | repository | stato e licenza |
| https://github.com/ntnu-arl/gbplanner_ros | 2026-12-25 | repository | stato, BSD-3, requisiti |
| https://github.com/caochao39/tare_planner | 2026-12-25 | repository | branch ROS 2, licenza assente |
| https://github.com/MichaelFYang/far_planner | 2026-12-25 | repository | distro testate, licenza assente |
