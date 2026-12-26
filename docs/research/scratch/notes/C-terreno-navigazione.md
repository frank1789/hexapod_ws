# Area C — Rappresentazione del terreno e navigazione

Data di consultazione di tutte le fonti: **25 dicembre 2026**. Marcatura: **[V]** verificato oggi sulla
fonte primaria, **[R]** riportato da terzi o ricordato da documentazione non riletta oggi, **[S]** stima
mia. Nessun benchmark è stato eseguito (regola 4): i numeri di carico sul Pi 4 sono tutti [S].

## Sintesi in dieci righe

1. L'ipotesi preliminare è **confermata**: Nav2 pianifica su costmap 2D; nessun layer di elevazione o
   di percorribilità è nel progetto, né è nella roadmap [V]. Le scale richiedono una mappa 2.5D
   esterna, convertita in costo.
2. `elevation_mapping` di ANYbotics è **archiviata** e dichiarata non mantenuta; il suo branch `ros2`
   è fermo al 2022 [V]. Non usarla.
3. Su CPU il candidato migliore è **FastDEM** (BSD-3, solo Eigen, pensato per CPU embedded, uscita
   `grid_map`), con `grid_map` 2.2.2 disponibile come binario apt Jazzy arm64 [V].
4. Su GPU remota **`elevation_mapping_cupy` v2.2.0** (MIT, branch `ros2`, Jazzy + CUDA 12) è attiva e
   allineata alla nostra distro; manca ancora la plane segmentation in ROS 2 [V].
5. **Isaac ROS nvblox** oggi (5.2) richiede **ROS 2 Lyrical**; l'ultima serie verificata per Jazzy è
   la 4.x [V]. Produce ESDF/costmap 2D e mesh, non una mappa 2.5D: è una riserva, non la scelta.
6. `nav2_route` (route server) **è già in Jazzy** (1.3.14, binario arm64) [V]: il passaggio di piano
   come arco di un grafo si può fare senza cambiare distro.
7. La latenza Wi-Fi va bene per la mappa di pianificazione; per il piazzamento dei piedi va bene solo
   se la locomozione non aspetta mai la rete e a bordo resta una mappa locale minima [S].
8. Limite geometrico che pesa più del software: una camera a 10-15 cm da terra **non vede le pedate**
   dei gradini sopra di sé, e la D455 ha una distanza minima di lavoro di decine di centimetri [S]/[R].
9. Per le scale esiste codice riusabile (`staircase_autonomy`, BSD-3, CPU) ma su Humble e con ipotesi
   sulla camera che Hexy non rispetta [V].
10. Nav2 non ha esplorazione [V]; `m-explore-ros2` è vivo ma non pacchettizzato [V].

---

## C1. Mappa di elevazione su CPU in ROS 2

### Conclusione provvisoria

Non esiste un port mantenuto di `elevation_mapping` ANYbotics. Per il Pi 4 la strada è una mappa
robot-centrica piccola (3-4 m di lato, celle da 2 cm) alimentata da una depth **decimata** (circa
25 000 punti per frame a 10 Hz), costruita con FastDEM oppure con 200-300 righe proprie sopra
`grid_map_core`. A 848x480 pieni (407 000 punti per frame, 12 milioni al secondo a 30 Hz) nessun
candidato CPU è realistico sul Pi 4 [S]. Su LattePanda il margine cresce di 2-4 volte secondo il
modello [S], ma la decimazione resta necessaria.

### Candidati

| Candidato | Ultimo push / release | Licenza | Requisiti | Maturità e verdetto |
|---|---|---|---|---|
| ANYbotics/elevation_mapping | push 2024-11-04, **archiviata**; branch `ros2` fermo al 2022-02-02 | BSD-3 | ROS 1, PCL, kindr | **Scartata**: README: "no longer actively maintained" [V] |
| Fork ROS 2 di terzi (Muhammad540, 68 stelle, 2024-12, senza licenza; hosogaya, GoAMATEUR, Beauhowe, siddarth09) | 2024-2026, sporadici | assente o MIT | ROS 2 Humble di norma | **Scartati**: fork personali, senza licenza o senza manutenzione [V metadati] |
| **Ikhyeon-Cho/FastDEM** | push 2026-09-04, nessuna release | BSD-3 | Eigen, yaml-cpp, spdlog; ROS 2 Humble testato, altre distro "non testate" | **Primo candidato**. Core C++17 senza ROS, adattatore ROS 2, uscita `grid_map_msgs` [V] |
| ANYbotics/grid_map | push 2026-12-11; branch `jazzy` 2.2.2 (2025-09-23) | BSD-3 | binari apt `ros-jazzy-grid-map` 2.2.2-2 per **arm64** [V] | Libreria di base, matura. Non costruisce la mappa da sola |
| Mappa minimale scritta a mano su `grid_map_core` | — | propria | Eigen | **Riserva**: poche centinaia di righe, controllo totale [S] |
| OctoMap/octomap_mapping (`octomap_server`) | push 2026-11-14, 2.3.1 apt Jazzy arm64 | BSD | PCL | Mantenuto. 3D a occupazione, lento sulle nuvole dense; **non** dà elevazione continua [V stato] / [R] prestazioni |
| iKrishneel/octomap_server2 | push 2024-07 | assente | — | **Scartato**: superato dal branch `ros2` ufficiale [V] |
| Nav2 voxel layer | Nav2 1.3.14 Jazzy | Apache-2.0 / BSD | — | Ostacoli 3D proiettati in 2D; nessuna informazione di altezza per i piedi [V elenco plugin] |
| SteveMacenski/spatio_temporal_voxel_layer (STVL) | release 2.7.0 2026-08-05; apt Jazzy 2.5.5 arm64 | **LGPL-2.1** | OpenVDB | Mantenuto. Utile come layer ostacoli con decadimento temporale; non è una mappa di elevazione [V] |
| facontidavide/Bonxai | v0.8.0 2026-09-29 | MPL-2.0 | header-only | Voxel grid sparso veloce; non in rosdistro Jazzy [V]. Mattone, non soluzione |
| ethz-asl/wavemap | v2.2.1 2024-12-10, ultimo push 2024-12-30 | BSD-3 | C++/Python, **interfaccia ROS 1** | **Scartato**: nessuna interfaccia ROS 2 nel README, fermo da due anni [V] |
| ethz-asl/voxblox | push 2024-07 | BSD-3 | ROS 1 | **Scartato**: ROS 1, fermo [V] |
| nvblox su CPU | — | — | CUDA obbligatoria | **Scartato**: il README lo definisce libreria per GPU NVIDIA [V] |
| naturerobots/mesh_navigation | 3.0.0 2025-09-10, push 2026-12-17; CI Humble/Jazzy/Lyrical | BSD-3 | Move Base Flex, lvr2; **non** in rosdistro Jazzy (solo `move_base_flex` e `lvr2`) | Interessante per le scale (naviga su mesh 3D) ma vuole una **mesh già costruita** e usa MBF al posto di Nav2 [V]. Da tenere per la fase "più piani" |
| leggedrobotics/traversability_estimation | push 2024-06 | non riconosciuta da GitHub | ROS 1 | **Scartata** [V] |
| FAST-LIO e simili | — | — | LiDAR | Non pertinenti senza LiDAR |

### Analisi

**FastDEM.** Il README dichiara "100+ Hz su Jetson Orin, circa 10 ms per scan, solo CPU", misurato
con un Velodyne VLP-16 (circa 30 000 punti per scan) su mappa 15x15 m a 0,1 m [V come dichiarazione
dell'autore; non è un benchmark indipendente]
(https://github.com/Ikhyeon-Cho/FastDEM). Ha modelli di sensore per RGB-D, stimatori Kalman e a
quantili, raycasting, inpainting ed estrazione di feature (`slope`, `step`, `roughness`, `curvature`)
[V README e README del plugin di terzi che le consuma]. Punti deboli: un solo autore, nessuna release
etichettata, ROS 2 testato solo su Humble, 4 issue aperte [V]. Su Jazzy va compilato da sorgente e
provato: è l'incognita principale.

Trasposizione al Pi 4 [S]: un core Cortex-A72 rende circa la metà di un A78AE dell'Orin; con 25 000
punti per frame mi aspetto 20-40 ms per aggiornamento, cioè 20-40 % di un core a 10 Hz. A questo si
somma la conversione depth → point cloud. Con mappa 4x4 m a 2 cm (200x200 celle, 40 000 celle) il
post-processing è piccolo.

**Come arrivare a 25 000 punti.** Tre leve, cumulabili: profilo depth nativo più basso della D455
(424x240 o 480x270), filtro di decimazione di librealsense, ritaglio della metà inferiore
dell'immagine (il soffitto non serve). Un effetto collaterale utile: la distanza minima misurabile
di una stereo camera scala con la risoluzione orizzontale, quindi a 424 px si dimezza rispetto a
848 px [R, proprietà nota delle D400; valore esatto per la D455 non riletto oggi sul datasheet].

**`grid_map` + filtri.** `grid_map_filters` in Jazzy contiene `NormalVectorsFilter`,
`CurvatureFilter`, `MathExpressionFilter`, `SlidingWindowMathExpressionFilter`, `MeanInRadiusFilter`,
`MinInRadiusFilter`, `ThresholdFilter` e altri [V, elenco dei sorgenti del branch `jazzy`]
(https://github.com/ANYbotics/grid_map/tree/jazzy/grid_map_filters/src). Con questi si calcolano
pendenza (dalle normali), rugosità (deviazione in finestra) e gradino (max − min in finestra) senza
scrivere codice: basta YAML. `grid_map_pcl` converte nuvole in grid_map ma è pensato per l'uso
offline [R].

**OctoMap / STVL.** Restano utili per un solo compito: marcare ostacoli alti (pareti, gambe di
tavoli) nel costmap di Nav2. STVL è LGPL-2.1: come plugin caricato dinamicamente non contamina il
codice MIT del repository, ma in caso di uso commerciale va distribuito rispettando la LGPL [S, non
è un parere legale].

### Controindicazioni e limiti noti

- **Nessuna odometria propriocettiva.** Tutte le mappe di elevazione integrano le misure usando la
  posa del robot. Hexy non ha feedback dei servo né contatti dei piedi: la posa viene solo dalla
  visione (area B). Ogni errore di posa diventa un gradino finto nella mappa. La mappa originale di
  ANYbotics propagava l'incertezza di posa; FastDEM offre fusione dell'incertezza ma non l'ho
  verificata nel dettaglio [R].
- **Camera bassa.** A 10-15 cm da terra l'angolo di incidenza sul pavimento è radente: a 1 m di
  distanza una cella di 2 cm riceve pochissimi pixel e l'errore di profondità si proietta quasi tutto
  in errore di quota [S]. Inclinare la camera verso il basso di 20-30° migliora molto la mappa ma
  toglie campo allo SLAM: è un conflitto da dichiarare all'area B.
- **Zona cieca.** Tra la distanza minima della camera e i piedi anteriori c'è terreno che la camera
  non vede più: gli appoggi si scelgono sulla **memoria** della mappa, non sulla vista corrente [S].
- Il corpo e le zampe entrano nel campo: serve un filtro di auto-occlusione (robot self filter o un
  semplice ritaglio in frame `base_link`).

### Dipendenze dai dati mancanti

- **Scheda di bordo.** Pi 4: mappa a 5-10 Hz con depth decimata, niente di più. LattePanda Delta
  (Celeron N5105, 4 core) circa 2x; Alpha (Core m3-8100Y, 2 core / 4 thread) simile in multi-thread ma
  migliore in single-thread [S]. In nessuno dei tre casi la mappa a piena risoluzione sta a bordo.
- **Altezza di montaggio e inclinazione della camera**: non sono nel repository; cambiano la qualità
  della mappa più della scelta della libreria.

### Incognite e come verificarle

- FastDEM compila e gira su Jazzy/arm64? → compilarlo nel dev container, vedi benchmark B1.
- Carico reale sul Pi 4 con la D455 → benchmark B2.
- Qualità della mappa con camera radente → registrare un bag con una scatola di altezza nota (5 cm)
  a 0,5 / 1 / 1,5 m e misurare l'altezza ricostruita.

---

## C2. Mappa di elevazione su GPU remota

### Conclusione provvisoria

`elevation_mapping_cupy` è la scelta per la GPU remota: stessa distro (Jazzy, Ubuntu 24.04), licenza
MIT, sviluppo attivo nel 2026, uscita `grid_map` con layer di percorribilità. nvblox è tecnicamente
eccellente ma oggi impone Lyrical, vuole una GPU Ampere o successiva con 8 GB e non produce una mappa
2.5D. La latenza andata e ritorno via Wi-Fi è accettabile per la pianificazione e, con riserve, per
scegliere gli appoggi un passo avanti; non lo è per qualunque anello che debba reagire entro un ciclo
di passo.

### Candidati

| Candidato | Ultimo push / release | Licenza | Requisiti | Maturità e verdetto |
|---|---|---|---|---|
| **leggedrobotics/elevation_mapping_cupy** (branch `ros2`) | **v2.2.0** 2026-07-20; ultimo commit `ros2` 2026-10-03; push repo 2026-11-27 | MIT | Ubuntu 24.04, **ROS 2 Jazzy**, GPU NVIDIA con **CUDA 12**, Python/CuPy, PyTorch per il filtro appreso | **Scelta**. Usata su ANYmal; branch `main` = ROS 1 legacy [V] |
| iit-DLSLab/elevation_mapping_gpu_ros2 | push 2026-11-27, 15 issue aperte | MIT | port per Humble, x64 | **Scartato**: superato dal branch ufficiale Jazzy [V] |
| NVIDIA-ISAAC-ROS/isaac_ros_nvblox | **v5.2-0** 2026-12-22 | Apache-2.0 (wrapper); libreria `nvblox`: licenza non riconosciuta da GitHub, **da leggere** | Isaac ROS "latest": **ROS 2 Lyrical**, x86_64 Ubuntu 24.04, GPU Ampere+ ≥ 8 GB, driver 580/595+, CUDA 13.x; Docker consigliato [V] | **Riserva**. Maturo e documentato; conflitto di distro |
| Isaac ROS 4.x nvblox | 4.0 verificata: Jazzy, Ubuntu 24.04, driver 580+, CUDA 13.0+ [V]; v4.6-0 del 2026-08-19 è l'ultima 4.x [V tag], distro della 4.6 **non verificata** | idem | idem | Riserva compatibile con Jazzy, ma serie non più di punta |

### Analisi

**`elevation_mapping_cupy`: cosa c'è e cosa manca in ROS 2** (ipotesi preliminare "funzioni ridotte":
**vera in parte, e in via di recupero**).

- La release v2.1.0 (2026-02-16) dichiarava: superficie supportata **solo PointCloud2** (fusione di
  immagini e semantica tolta dal percorso supportato), `plane_segmentation/` disabilitata con
  `COLCON_IGNORE` [V] (https://github.com/leggedrobotics/elevation_mapping_cupy/releases).
- La v2.2.0 (2026-07-20) riporta in elenco "semantic workflows", servizio `clear_map`, filtri di
  inpainting e despike, e tempi misurati su RTX 4090 [V].
- Oggi sul branch `ros2` la cartella `plane_segmentation/` contiene ancora `COLCON_IGNORE` [V], e
  l'issue #139 "ROS 2 Port of convex_plane_decomposition_ros" (2026-02-25) è aperta [V]. Quindi
  **niente decomposizione in piani convessi in ROS 2**: è proprio il pezzo che i quadrupedi ETH usano
  per scegliere gli appoggi sulle scale. Va sostituito (vedi C5).
- Wild Visual Navigation si integra solo con il branch ROS 1 [V README di WVN].
- Configurazione di default: risoluzione 0,1 m, mappa 20 m, pubblicazione a 5 Hz, setup di esempio
  per `menzi` (escavatore), `turtle_bot`, `synthetic` [V `core_param.yaml`]. Per Hexy vanno portati a
  0,02 m e 4 m: è solo configurazione, ma **nessuno ha pubblicato un setup per un robot di 30 cm** [S].
- Il filtro di percorribilità appreso è una piccola CNN addestrata per robot della taglia di ANYmal
  [R, paper IROS 2022]; su celle da 2 cm e per un esapode il suo significato cambia. Usare i layer
  geometrici e una soglia propria finché non si ha un simulatore per riaddestrarla.
- Issue #141 "ros2 docker not working" (2026-03-04) aperta [V]: mettere in conto mezza giornata di
  messa in opera.

**nvblox.** Ricostruisce TSDF + ESDF su GPU e pubblica mesh e una fetta 2D per Nav2 attraverso un
plugin costmap (`nvblox_nav2`) [V README e pagina concetti]. Tempi dichiarati da NVIDIA: 0,1-0,8 ms
per integrazione TSDF a 5 cm su desktop con 3090/5090 [V come numeri del produttore]. Funziona con
RealSense (pagine di esempio dedicate; requisito di 30 Hz e jitter ±2 ms sugli imager) su x86_64 con
GPU discreta [V]. Per Hexy i limiti sono tre: la fetta 2D presuppone un pavimento a quota nota, che
sulle scale non esiste; il voxel da 5 cm è grosso per un robot con passo di pochi centimetri; l'ultima
serie richiede Lyrical. Un nodo Lyrical nel container remoto può parlare con nodi Jazzy sul robot
finché i tipi di messaggio coincidono, ma non è una configurazione garantita [S].

**Latenza andata e ritorno via Wi-Fi [S]**

Larghezza di banda in salita: la depth grezza a 848x480, 16 bit, 30 Hz pesa 24,4 MB/s, cioè
**195 Mbit/s** (calcolo). Non passa su un Wi-Fi reale. Opzioni:

| Flusso in salita | Banda stimata [S] | Costo CPU sul Pi 4 [S] |
|---|---|---|
| 848x480 a 30 Hz, compressione lossless (PNG `compressedDepth` o zstd) | 40-65 Mbit/s | alto: 15-30 ms per frame, un core quasi pieno |
| 424x240 a 15 Hz, lossless | 3-6 Mbit/s | basso: 2-5 ms per frame |
| 424x240 a 15 Hz, RVL (in `compressed_depth_image_transport`) | 4-8 Mbit/s | molto basso |
| Depth come video H.264/H.265 a 10-12 bit | 1-3 Mbit/s | **sconsigliato** per la geometria: artefatti sui bordi |

`image_transport_plugins` 4.0.7 e `point_cloud_transport_plugins` 4.0.4 sono in Jazzy [V rosdistro].
`zstd_image_transport` non risulta nel rosdistro Jazzy [V].

Budget temporale per il percorso 424x240 a 15 Hz:

| Tappa | Tipico | Coda (5 % peggiore) |
|---|---|---|
| Esposizione e lettura USB | 20-35 ms | 50 ms |
| Compressione a bordo | 3-8 ms | 15 ms |
| Wi-Fi in salita (5 GHz, stessa stanza) | 2-8 ms | 50-200 ms |
| Decompressione + depth → nuvola + fusione GPU | 5-15 ms | 30 ms |
| Attesa della pubblicazione della mappa (10 Hz) | 0-100 ms, media 50 | 100 ms |
| Wi-Fi in discesa + deserializzazione | 3-10 ms | 50-200 ms |
| **Totale** | **80-180 ms** | **300-600 ms** |

La discesa va tenuta piccola: 200x200 celle x 4 byte = 160 kB per layer; tre layer a 10 Hz fanno
38 Mbit/s (calcolo), troppo. Mandare giù un ritaglio di 2x2 m (100x100) con due layer: 6,4 Mbit/s, o
meno con `float16`/compressione.

**Giudizio.**

- *Mappa per la pianificazione* (globale, lenta): 100-500 ms sono irrilevanti. **Sì, in remoto.**
- *Percezione per il piazzamento dei piedi*: un esapode di questa taglia cammina a 0,05-0,15 m/s [S]
  (dato da confermare con l'area D). In 150 ms si sposta di 0,7-2 cm, circa una cella. Il terreno è
  statico e la mappa è espressa in un frame fisso (`odom`), quindi una mappa vecchia di 150 ms è
  ancora giusta **se la posa del robot è stimata a bordo e la mappa viene riletta con la posa
  corrente**. In queste condizioni il remoto regge la scelta degli appoggi fatta un passo prima.
  Riferimento di confronto: i quadrupedi ETH aggiornano la mappa a bordo a 20-30 Hz [R, paper
  "Elevation Mapping for Locomotion and Navigation using GPU", arXiv 2204.12876; l'abstract non
  riporta numeri, letto oggi] e camminano 5-10 volte più veloci.
- *Riflessi* (piede che scivola, gradino mancato): non possono dipendere dalla rete. Ma Hexy oggi non
  ha i sensori per averli nemmeno a bordo (nessun feedback dai servo). È un limite dell'area D, non
  della rete.
- **Regola di progetto**: la locomozione non deve mai bloccarsi in attesa della mappa remota. Se la
  mappa è più vecchia di una soglia (per esempio 500 ms) il robot rallenta o si ferma in appoggio
  statico. Un esapode ha il vantaggio di essere staticamente stabile da fermo.

### Controindicazioni

- La timestamp della depth e l'orologio dei due computer devono essere sincronizzati (chrony/PTP):
  la fusione usa la posa all'istante dello scatto. Un errore di 20 ms a 0,1 m/s vale 2 mm, tollerabile;
  la deriva non controllata no.
- DDS su Wi-Fi con messaggi grandi frammenta e perde: valutare `rmw_zenoh` (0.2.13 in Jazzy [V
  rosdistro]) o un ponte dedicato. Coordinare con l'area A.
- CUDA 12 per cupy contro CUDA 13 per Isaac ROS: due container distinti se si volessero entrambi.

### Dipendenze dai dati mancanti

- **Modello della GPU**: per `elevation_mapping_cupy` basta qualunque scheda con CUDA 12 e 4 GB [S];
  per Isaac ROS serve Ampere (RTX 30xx) o successiva con 8 GB [V]. Con una GTX 10xx o una RTX 20xx
  nvblox ufficiale è escluso.
- **Tipo di Wi-Fi**: con 2,4 GHz o 802.11n affollato le code della tabella raddoppiano [S]; in quel
  caso solo la mappa di pianificazione va in remoto e gli appoggi si decidono sulla mappa di bordo.
- **Servizi cloud**: non pertinenti, la latenza verso un cloud pubblico esclude il secondo uso.

### Incognite

- Latenza reale → benchmark B3. Qualità di `elevation_mapping_cupy` a 2 cm con nuvola D455 →
  riprodurre un bag registrato sul robot nel container remoto.

---

## C3. Percorribilità e integrazione con Nav2

### Conclusione provvisoria

Per Hexy la percorribilità va definita **geometricamente** da tre grandezze sulla mappa 2.5D:
pendenza, rugosità e altezza del gradino, con soglie ricavate dalla cinematica della zampa (area D).
I metodi appresi esistenti sono tarati su robot dieci volte più grandi e su ROS 1. La conversione
verso Nav2 non ha un plugin ufficiale: si fa con un nodo che pubblica un `OccupancyGrid` (dieci righe
con `GridMapRosConverter`) letto da uno `StaticLayer`, oppure con un layer costmap proprio. Planner
`SmacPlanner2D` e controller `MPPI` con modello `Omni`, con `DWB` come riserva leggera.

### Stato di Nav2 al 25 dicembre 2026

- Ultima release: **1.5.4** (2026-12-12), serie Lyrical; Jazzy è alla **1.3.14** (2026-10-17), Kilted
  alla 1.4.2 [V] (https://github.com/ros-navigation/navigation2/releases). I binari Lyrical sono per
  Ubuntu 26.04 (`resolute`) [V indice apt].
- Binari **arm64 Jazzy** presenti per `navigation2`, `nav2-mppi-controller`, `nav2-smac-planner`,
  `nav2-route`, `opennav-docking` (tutti 1.3.14) [V, `packages.ros.org` indice `binary-arm64`].
- Il branch `jazzy` contiene `nav2_route`, `nav2_docking`, `nav2_following`, `nav2_loopback_sim`,
  `nav2_graceful_controller` [V]. **Il route server non richiede Kilted**: è stato portato su Jazzy.
- Pagina dei plugin: nessun layer di elevazione, percorribilità, grid_map o nvblox. I più vicini sono
  il *Ground Consistency Layer* (tutorial, per LiDAR 3D) e il *Semantic Segmentation Layer* [V].
- Roadmap (Lyrical e "M-Turtle"): nessuna voce su 3D/2.5D, navigazione non planare, più piani, robot
  a zampe o esplorazione. Unica voce affine: "initial prototype of a framework for environmental
  modeling, sensor processing, and external model integration" [V]
  (https://docs.nav2.org/rolling/community/roadmaps/).
- Supporto ai robot a zampe: è una colonna nella tabella dei plugin ("Legged"), nel senso che il
  robot viene trattato come una base che accetta `cmd_vel`; non c'è pianificazione degli appoggi [V
  tabella, S interpretazione]. La home mostra Unitree G1 e Go2 tra i robot che usano Nav2 [V].

### Candidati per la percorribilità

| Candidato | Ultimo push | Licenza | Requisiti | Verdetto |
|---|---|---|---|---|
| **Filtri `grid_map_filters`** (normali, finestra scorrevole, soglie) | Jazzy 2.2.2 | BSD-3 | CPU, apt arm64 | **Scelta di partenza** [V] |
| Feature di FastDEM (`slope`, `step`, `roughness`, `curvature`) | 2026-09 | BSD-3 | CPU | Equivalente, già calcolate nel mapper [V README plugin] |
| Layer `traversability` di `elevation_mapping_cupy` | 2026-10 | MIT | GPU remota | Usabile come confronto; rete tarata su ANYmal [R] |
| leggedrobotics/wild_visual_navigation | 2026-05-27 | MIT | ROS 1, GPU, DINO | **Scartato per ora**: ROS 1, e impara dalla trazione misurata, che Hexy non misura [V README] |
| LeSTA (stesso autore di FastDEM, RA-L 2024) | non verificato | non verificata | — | Solo citato: apprendimento auto-supervisionato della percorribilità; da valutare più avanti |
| StrataSLAM, modulo traversability | v1.1.0, push 2026-12-25 | Apache-2.0 | Jazzy/Lyrical | Produce un costmap per piano a partire dai limiti del robot [V README]; giovane |

### Candidati per il ponte grid_map → Nav2

| Candidato | Ultimo push | Licenza | Stato |
|---|---|---|---|
| `grid_map_ros::GridMapRosConverter::toOccupancyGrid` + `StaticLayer` di Nav2 | Jazzy 2.2.2 | BSD-3 | **Scelta**: funzione di libreria stabile [R per la firma, V per la presenza del pacchetto] |
| `grid_map_costmap_2d` | Jazzy 2.2.2, apt arm64 | BSD-3 | Converte nel verso **opposto** (costmap → grid_map): header `costmap_2d_converter.hpp` [V]. Non risolve |
| SirErico/nav2_gridmap_traversability_layer | 2026-09-06, 0 stelle | BSD-3 | Layer costmap che legge il layer `traversability` in [0,1] di elevation_mapping_cupy; Jazzy, Nav2 1.3+ [V]. Da leggere come esempio, non da adottare alla cieca |
| abulhasnat-abdullah/Nav2-Traversability-Layer | 2026-09-11, 0 stelle | MIT | Layer costmap per le feature di FastDEM, con correzione del gradino per la pendenza [V README]. Idem |
| sacrover/traversability-nav2 | 2024-09, senza licenza | — | **Scartato** [V] |

Nessuno di questi è un progetto mantenuto da una comunità: sono repository personali con zero stelle.
La conclusione onesta è che **il ponte va scritto e posseduto**; i due repository servono da traccia.

### Analisi: planner e controller per un olonomo lento

Dalla tabella ufficiale dei plugin [V]
(https://docs.nav2.org/rolling/configuration_and_development/navigation_plugins/):

| Plugin | Drivetrain dichiarati | Giudizio per Hexy |
|---|---|---|
| NavFn | Differential, Omnidirectional, Legged | Va bene, il più leggero |
| **SmacPlanner2D** | Differential, Omnidirectional, Legged | **Scelta**: A* su griglia, rispetta il costo graduato |
| SmacPlannerHybrid | Ackermann (principale), Differential, Omni, Legged | Inutile: Hexy ruota sul posto |
| SmacPlannerLattice | tutti, anche "Arbitrary / Custom" | Più avanti, se servono primitive di moto specifiche (per esempio "sali il gradino di fronte") |
| **MPPI** | Differential, Omni, Ackermann (`mppi::OmniMotionModel`) | **Scelta** se la CPU regge; "100+ Hz su Intel i5 di quarta generazione" [V dichiarazione]; nessun dato ARM nella pagina [V] |
| **DWB** | Differential, Omnidirectional, Legged | **Riserva leggera**, supporta la velocità laterale |
| Regulated Pure Pursuit | Ackermann, Legged, Differential | **No**: non usa la traslazione laterale (omni assente dall'elenco) |
| Graceful | Differential, Omni, Legged | Alternativa semplice |
| Rotation Shim | Differential, Omni | Utile davanti a MPPI/DWB: ruota verso il percorso prima di partire, così la camera guarda dove si va |

Nota importante per un robot con una sola camera frontale: anche se Hexy è olonomo, **conviene
penalizzare il moto laterale e all'indietro**, perché lì non vede. Si fa con i limiti di velocità e i
critic di MPPI/DWB [S].

Carico su Pi 4 [S]: MPPI a 20 Hz con 500-1000 traiettorie e orizzonte breve dovrebbe stare in un
core; i default (2000 traiettorie a 30 Hz) no. Costmap locale 3x3 m a 2-3 cm. Robot lento, quindi
10 Hz di controllo bastano. Da misurare (B4).

### Controindicazioni e limiti noti

- **"Goal reached" con il robot fermo sul primo gradino.** Segnalazione del 23 dicembre 2026 su un
  quadrupede piccolo (Mini Pupper 4, LiDAR 2D, slam_toolbox, Nav2 Jazzy): l'odometria da velocità
  comandata continua ad avanzare mentre il robot è bloccato, e il goal checker usa una trasformata
  `map → odom` vecchia; l'autore cita la PR #5499 di Lyrical come correzione, non ancora provata [V
  post, R contenuto]
  (https://discourse.openrobotics.org/t/mini-pupper-4-on-an-obstacle-course-nav2-reports-goal-reached-too-early/61373).
  **Hexy ha lo stesso difetto di fondo**: senza feedback, un'odometria "da comando" mente quando il
  robot è incastrato. L'odometria deve venire dalla visione.
- Un costmap 2D non distingue "salita di 3 cm" da "discesa di 3 cm" né la direzione di
  attraversamento: un gradino è percorribile frontalmente e non di lato. Per il terreno irregolare
  basso va bene; per le scale no (vedi C4).
- `StaticLayer` con mappa che scorre: usare la modalità rolling e aggiornamenti completi, oppure il
  layer proprio.

### Dipendenze dai dati mancanti

- Le soglie (gradino massimo, pendenza massima) dipendono da **altezza massima del passo, massa e
  coppia reale dei servo**: nessuna è nota. Con zampa distesa di 226 mm il gradino superabile
  camminando è probabilmente 3-5 cm; oltre serve una manovra dedicata [S, da confermare in area D].

### Incognite

- Costo CPU di Nav2 completo sul Pi 4 insieme a camera e SLAM → B4.
- Stabilità del layer proprio con mappe aggiornate a 5-10 Hz.

---

## C4. Navigazione su più piani e scale come transizione

### Conclusione provvisoria

Non esiste un pacchetto ROS 2 pronto che faccia "Nav2 + scale + cambio mappa" per un robot a zampe.
Il disegno consolidato è: **una mappa 2D per piano**, un **grafo topologico** i cui archi speciali
sono le scale, e un comportamento dedicato che esegue l'arco (rilevamento, allineamento, salita,
rilocalizzazione). In Jazzy il grafo e gli archi con operazioni si realizzano con `nav2_route`, il cui
README cita esplicitamente questo uso; il cambio mappa con il servizio `LoadMap` del map server. La
salita in sé non è navigazione: è un comportamento di locomozione (area D).

### Candidati

| Candidato | Ultimo push / release | Licenza | Requisiti | Verdetto |
|---|---|---|---|---|
| **`nav2_route`** (Jazzy 1.3.14) | 2026-10 | Apache-2.0 | apt arm64 | **Scelta** per il grafo. README: "Multi-floor navigation using graph nodes as terminals for stairs, elevators, etc" tra le architetture previste; operazioni plugin all'ingresso/uscita di un arco; servizio per cambiare grafo a runtime [V] |
| Nav2 map server, servizio `LoadMap` + BT personalizzato | Jazzy | Apache-2.0 | — | Meccanismo per il cambio mappa [R, non riletto oggi] |
| introlab/rtabmap_ros | 0.23.13 (2026-10-04), apt Jazzy arm64 | BSD-3 | CPU | Multi-sessione in un unico database [V wiki]; la pagina **non dice nulla** su piani e scale [V]. La mappa 2D proiettata schiaccia i piani uno sull'altro se non si filtra per quota [S] |
| **EasyNavigation/StrataSLAM** | **v1.1.0**, creato 2026-11-03, push 2026-12-25, 167 stelle | Apache-2.0 | Jazzy / Lyrical, CPU (GTSAM, small_gicp); RGB-D **o** LiDAR; IMU e barometro opzionali | **Da provare**: una submap per piano, rilevamento e classificazione delle transizioni (scale, rampe, ascensori), costmap per piano [V README]. Ha sette settimane di vita; carico CPU ignoto; nessuna risposta critica nel thread di annuncio [V] |
| naturerobots/mesh_navigation | 2026-12-17 | BSD-3 | MBF, mesh pre-costruita | Alternativa concettuale: un'unica mesh 3D con le scale dentro, niente cambio mappa [V]. Richiede una mesh, che Hexy non sa costruire a bordo |
| byangw/PCT_planner (tomografia di nuvole di punti) | 2025-02-17 | **GPL-2.0** | nuvola globale già pronta | **Scartato**: GPL, mappa a priori [V metadati] |
| RAEM (arXiv 2608.25366, 2026-08-26) | — | — | quadrupede + **LiDAR** | Esplorazione di cinque piani con grafo topologico "elevation-aware"; **nessun codice** indicato [V abstract]. Utile come progetto di riferimento |
| Open-RMF | — | Apache-2.0 | flotte | **Scartato**: gestisce ascensori; "non supportiamo le scale" secondo una risposta sul forum [R] |
| jabrail-chumakov/Multi-floor-navigation-with-ROS2 e simili | 2023-06 | assente | — | **Scartati**: progetti di tesi senza licenza [V metadati] |
| zxinyu-robot/legged-navigation-runtime | 2026-11-10, 0 stelle | MIT | — | Non valutato: repository personale appena nato [V metadati] |
| Spot (Boston Dynamics) | — | proprietario | — | Riferimento di disegno: GraphNav usa waypoint e archi, con le scale annotate sull'arco [R, non riletto oggi] |

### Analisi

**Disegno proposto [S].**

1. Ogni piano ha la sua mappa 2D e il suo costmap. Le scale compaiono in entrambe come zone
   non percorribili dal planner libero.
2. Il grafo `nav2_route` (GeoJSON) ha nodi "piede della scala, piano 0" e "testa della scala, piano 1"
   uniti da un arco con metadati: numero di gradini, alzata, pedata, direzione, mappa di destinazione.
3. Un'operazione plugin sull'arco lancia l'azione `ClimbStairs` (area D), che usa il modello della
   scala di C5 e **non** Nav2. In uscita: `LoadMap` del piano nuovo, rilocalizzazione, ripresa.
4. All'inizio il grafo è scritto a mano dopo una mappatura telecomandata; l'esplorazione autonoma che
   scopre scale e aggiunge archi è l'ultimo passo, non il primo.

**RTAB-Map.** La multi-sessione funziona caricando sessioni successive nello stesso database [V]
(https://github.com/introlab/rtabmap/wiki/Multi-session). Con localizzazione in 6 gradi di libertà la
quota è nota, quindi "su quale piano sono" si ricava dalla z; ma una RGB-D in una tromba di scale ha
poca texture e campo stretto, e la perdita di tracking durante la salita è il rischio concreto [S].
Riferimento di carico: 462 ms per frame su Pi 5 (dal contesto): RTAB-Map sta sul remoto o su x86.

### Controindicazioni

- Tutto ciò che è pubblicato su scale + più piani usa **LiDAR 3D** e quadrupedi con propriocezione.
  Con sola RGB-D e nessun feedback, Hexy è fuori dal perimetro di quei lavori.
- Piani identici producono falsi loop closure: è proprio il problema che StrataSLAM dichiara di
  trattare [V], e che RTAB-Map non tratta in modo specifico [S].

### Dipendenze dai dati mancanti

- **Altezza dei gradini**: con alzata standard di 16-18 cm e femore + tibia di 197 mm la salita è al
  limite cinematico e quasi certamente oltre la coppia dei servo; con gradini bassi (5-8 cm) il
  problema cambia natura. Tutta la C4 ha senso solo se l'area D dimostra che un gradino si sale.
- IMU inaffidabile sul Pi (dal contesto): il rilevamento della transizione di piano tramite IMU o
  barometro non è disponibile oggi.

### Incognite

- StrataSLAM regge una D455 da sola, e su quale hardware? → provarlo su un bag nel container remoto.
- Il servizio `LoadMap` e gli hook di `nav2_route` vanno riletti sulla documentazione Jazzy prima di
  progettare il behavior tree: oggi li ho verificati solo attraverso il README del pacchetto.

---

## C5. Rilevamento e modellazione delle scale da depth

### Conclusione provvisoria

Esiste un pacchetto riusabile su CPU, `staircase_autonomy` (BSD-3), ma è su Humble, vuole nuvole
registrate da uno SLAM oppure una camera perfettamente livellata, ed è nato per LiDAR su robot grandi.
Per Hexy propongo un rilevatore proprio, piccolo e dedicato: RANSAC di piani sulla nuvola decimata,
classificazione in alzate (verticali) e pedate (orizzontali), stima di alzata, pedata e direzione da
tre o più piani paralleli. Sta su CPU. Il vero limite è il punto di vista: da 10-15 cm di altezza si
vedono le alzate e gli spigoli, **non le pedate superiori**.

### Candidati

| Candidato | Ultimo push | Licenza | Requisiti | Verdetto |
|---|---|---|---|---|
| **Prassi07/staircase_autonomy** (ICRA 2023 + RA-L 2025, arXiv 2501.04170) | 2025-06-19, 29 stelle | BSD-3 | ROS 2 **Humble**, CPU, nuvole 3D; nodo standalone per ZED 2i / RealSense | **Miglior punto di partenza**. Stima con EKF dei parametri della scala, segmentazione delle superfici. Il nodo standalone "si aspetta la camera allineata alla gravità (rollio e beccheggio zero)" [V README] |
| Shiaoming/stair-perception | 2020-07 | BSD-3 | ROS 1, PCL | Vecchio ma leggibile: segmentazione di piani con PCL [V metadati] |
| szturobotics/Stair-detection-and-modelling-project (arXiv 2405.01918) | 2023-09 | **GPL-3.0** | — | **Scartato** per la licenza; il metodo (RANSAC per pedata, allineamento delle normali) è descritto nel paper [V metadati, R metodo] |
| peter-nebe/stair-step-detector | 2024-01, 18 stelle | **GPL-3.0** | RealSense **L515** (LiDAR, fuori produzione) | **Scartato**: GPL e sensore diverso [V] |
| MrChenWang/StairNet-DepthIn / -DepthOut (StairNetV3, arXiv 2308.06715) | 2024-08, 12 stelle | **nessuna licenza** | PyTorch, GPU consigliata | **Scartato**: senza licenza non è usabile; rete addestrata su immagini ad altezza d'uomo [V metadati, R contenuto] |
| `convex_plane_decomposition` di elevation_mapping_cupy | disabilitato in ROS 2 (issue #139) | MIT | — | Non disponibile oggi in ROS 2 [V] |
| Metodi tipo PlaneRCNN | — | varie, spesso non commerciali | GPU | **Scartati**: pesanti, e la depth c'è già |
| **Rilevatore proprio** (RANSAC piani + profilo di quota) | — | propria | PCL o Eigen, CPU | **Scelta**, con `staircase_autonomy` come riferimento [S] |

### Analisi

**Rilevatore proprio, schema [S].**

1. Nuvola decimata (circa 20 000 punti), ruotata in un frame allineato alla gravità. La gravità viene
   dall'IMU se affidabile, altrimenti dal piano del pavimento stimato con RANSAC prima di avvicinarsi.
2. Estrazione iterativa di piani; scarto di quelli né orizzontali né verticali (tolleranza 10°).
3. Raggruppamento dei piani verticali con normale comune: sono le alzate. La normale comune dà la
   **direzione** della scala; la distanza orizzontale tra alzate consecutive dà la **pedata**; la
   differenza di quota tra i bordi superiori dà l'**alzata**.
4. Conferma con almeno tre gradini coerenti (alzata e pedata costanti entro il 15 %).
5. **Numero di gradini**: da sotto è spesso non osservabile oltre i primi 3-5; si aggiorna salendo.
   Il modello deve dichiarare "almeno N" e non "N".

Costo su Pi 4 [S]: RANSAC di 6-8 piani su 20 000 punti, 30-80 ms; non deve girare sempre, solo quando
la mappa di elevazione segnala una discontinuità periodica davanti al robot. Frequenza 2-5 Hz.

In alternativa, sulla mappa di elevazione: un profilo di quota lungo la direzione di marcia mostra una
gradinata come funzione a scalini; autocorrelazione del gradiente per trovare la pedata. Più economico
ma più sensibile ai buchi della mappa [S].

### Controindicazioni

- **Occlusione geometrica.** Con l'occhio a quota h, la pedata del gradino k (quota k·alzata) è
  visibile solo se k·alzata < h più quello che l'inclinazione della camera concede. Con h = 12 cm e
  alzata 17 cm non si vede **nessuna** pedata: solo alzate e spigoli [S, geometria]. La scala si
  modella dalle alzate, e gli appoggi sulle pedate si deducono dal modello, non dall'osservazione.
- Durante la salita il corpo si inclina, la camera guarda in alto e il gradino sotto le zampe non è
  più in vista: serve la memoria della mappa o una seconda vista.
- Distanza minima della D455 e rumore di profondità: l'errore di una stereo cresce con il quadrato
  della distanza [R]; a 1,5-2 m un'alzata di pochi centimetri può sparire nel rumore. La finestra
  utile per modellare è stretta, indicativamente tra 0,4 e 1,5 m [S].
- Alzate aperte (scale senza frontalino), moquette scura, superfici lucide: la stereo attiva fatica
  [R].

### Dipendenze dai dati mancanti

- Altezza dei gradini reali da superare; altezza e inclinazione di montaggio della camera.
- IMU: senza una direzione di gravità affidabile il passo 1 dipende dal pavimento visibile.

### Incognite

- Precisione ottenibile su alzata e pedata con la D455 a bassa quota → registrare un bag davanti a
  una scala misurata con il metro e confrontare. È il primo esperimento da fare, prima di scrivere
  codice.

---

## C6. Esplorazione autonoma

### Conclusione provvisoria

Nav2 non ha un modulo di esplorazione e non lo ha in roadmap [V]. Per un robot lento con campo
visivo di circa 87° orizzontali [R, datasheet D455 non riletto oggi] la soluzione ragionevole è
l'esplorazione a frontiere su griglia 2D con `m-explore-ros2` (attivo nel dicembre 2026), aggiungendo
una rotazione sul posto all'arrivo su ogni frontiera. I planner da competizione (TARE, FAR, GBPlanner)
presuppongono LiDAR 3D a 360° e non hanno licenza chiara: fuori perimetro.

### Candidati

| Candidato | Ultimo push | Licenza | Requisiti | Verdetto |
|---|---|---|---|---|
| **robo-friends/m-explore-ros2** (`explore_lite`) | **2026-12-22** (correzioni per OpenCV 5, nuovo parametro `blacklist_reached` il 21/12) | BSD nel `package.xml`; GitHub non riconosce il file `LICENSE` | Nav2 + una `OccupancyGrid`; **non** in rosdistro Jazzy, da sorgente | **Scelta**: semplice, CPU trascurabile, mantenuto [V] |
| mertgulerx/frontier_exploration_ros2 | 2026-11-21; creato 2026-04-06; 141 stelle; CI Jazzy | Apache-2.0 | Nav2, C++ | **Riserva**: moderno, core C++ separato dal ROS, ma ha otto mesi [V] |
| mertgulerx/mrtsp_exploration_ros2 | 2026-11-21 | Apache-2.0 | Jazzy | Variante con ordinamento MRTSP delle frontiere; stesso autore [V metadati] |
| suchetanrs/roadmap-explorer | 2026-07-06 | Apache-2.0 | Humble testato, Jazzy non testato [R] | Non prioritario |
| SeanReg/nav2_wavefront_frontier_exploration | 2025-08-22, 60 stelle | MIT | Python, Nav2 | Script dimostrativo; fermo da 16 mesi [V] |
| DaniGarciaLopez/ros2_explorer | 2024-06 | assente | — | **Scartato** [V] |
| gcairone/exploration_go2 | 2026-12-10, 18 stelle | assente | Go2, Nav2 | Solo come esempio su robot a zampe; senza licenza [V metadati] |
| ntnu-arl/gbplanner_ros (GBPlanner 3 / OmniPlanner, arXiv 2603.04284) | 2026-10-13 | BSD-3 | mappa volumetrica, LiDAR/depth; il README guida all'installazione su Ubuntu 20.04 | **Scartato per ora**: pesante, pensato per robot con sensori a largo campo [V README] |
| caochao39/tare_planner | 2026-05-25; branch `humble-jazzy` e `lyrical` | **nessuna licenza** | LiDAR 3D, ambiente CMU | **Scartato**: licenza assente [V] |
| MichaelFYang/far_planner | 2026-10-27; testato Humble e Jazzy | **nessuna licenza** | LiDAR 3D, ambiente CMU | **Scartato**: idem [V] |
| RRT exploration | — | — | ROS 1 | **Scartato** [R] |

### Analisi

`explore_lite` prende la mappa di occupazione, trova le celle di confine tra noto e ignoto, sceglie
una frontiera con un costo (distanza, dimensione) e manda un goal a Nav2. Tre adattamenti per Hexy
[S]:

- **Campo stretto**: all'arrivo, ruotare di 360° (o ±90°) prima di ricalcolare; altrimenti la mappa
  cresce solo in un cono e le frontiere laterali restano aperte a lungo. Il behavior `Spin` di Nav2
  basta.
- **Robot lento**: a 0,1 m/s dieci metri costano 100 secondi. Il peso della distanza nel costo deve
  dominare, e conviene un'isteresi sul cambio di frontiera per non oscillare.
- **Sorgente della griglia**: la mappa 2D viene dallo SLAM visivo (proiezione) o dalla percorribilità
  accumulata; con depth rumorosa le frontiere fasulle abbondano. La segnalazione di un progetto
  didattico del 2026 ("l'inflazione del costmap marcava come bloccate frontiere valide") va nella
  stessa direzione [R].

### Controindicazioni

- Batteria e autonomia sconosciute: un'esplorazione completa di un appartamento può richiedere
  decine di minuti di cammino continuo.
- L'esplorazione a frontiere 2D non scopre le scale come passaggi: le vede come ostacoli. Collegare
  C5 (rilevatore) all'esplorazione per annotare "qui c'è una scala" è lavoro proprio.

### Incognite

- `m-explore-ros2` compila su Jazzy con l'OpenCV di Ubuntu 24.04? L'ultimo commit parla di OpenCV 5
  e di "test active distro": probabile, da provare nel dev container.

---

## Architettura raccomandata

**A bordo (Pi 4 oggi; LattePanda con più margine)**

- Depth D455 a profilo ridotto (424x240 o 480x270, 15 Hz) con ritaglio e decimazione.
- **Mappa di elevazione locale robot-centrica**: 3-4 m, celle 2 cm, 5-10 Hz, FastDEM (o mappa propria
  su `grid_map_core`). È la mappa che serve agli appoggi e che garantisce il funzionamento senza rete.
- Feature di percorribilità geometriche e conversione in costmap locale (nodo proprio).
- **Nav2 1.3.14 Jazzy**: `SmacPlanner2D`, `MPPI` Omni a parametri ridotti (o `DWB`), `Rotation Shim`,
  `nav2_route` per il grafo dei piani, `collision_monitor` come ultima difesa.
- Rilevatore di scale a richiesta (2-5 Hz, solo quando serve).
- Cane da guardia sull'età della mappa remota.

**In remoto (container con GPU NVIDIA, Jazzy, CUDA 12)**

- `elevation_mapping_cupy` v2.2.0: mappa più grande e più densa, layer di percorribilità di
  confronto, inpainting e despike.
- SLAM pesante e mappa globale (area B), eventualmente StrataSLAM per i piani.
- Esplorazione (`explore_lite`) e pianificazione globale possono stare da entrambe le parti; in remoto
  alleggeriscono il Pi.

**Alternativa di riserva**

- *Se il Wi-Fi o la GPU non sono all'altezza*: tutto a bordo, solo mappa locale, niente mappa densa;
  navigazione su costmap 2D con STVL per gli ostacoli. Funziona per il terreno piano e i piccoli
  dislivelli; le scale restano fuori.
- *Se il Pi 4 non regge nemmeno la mappa locale insieme a SLAM e Nav2*: a bordo restano camera,
  odometria visiva e controllo; mappa e Nav2 vanno in remoto, e il robot si ferma quando la rete cade.
  È accettabile solo come tappa intermedia.
- *Se in remoto c'è una RTX 30xx o superiore con 8 GB e si accetta un container Lyrical o Isaac ROS
  4.x*: nvblox al posto di cupy per gli ostacoli 3D e l'ESDF, mantenendo la mappa 2.5D a bordo.

## Conflitti e punti da segnalare nella sintesi

1. **Isaac ROS corrente richiede Lyrical**, il robot è su Jazzy. Chi raccomanda Isaac ROS in altre
   aree (cuVSLAM, nvblox) deve scegliere: serie 4.x su Jazzy, oppure container Lyrical separato.
2. **Inclinazione della camera**: la mappa di elevazione la vuole verso il basso, lo SLAM e il
   rilevamento delle scale la vogliono orizzontale o verso l'alto. Una sola camera fissa non soddisfa
   tutti. Opzioni: compromesso a 15-20°, servo di tilt, seconda camera.
3. **Nessun feedback dai servo** rende inattendibile ogni odometria non visiva e impedisce di
   accorgersi che il robot è bloccato: è il difetto documentato nel caso Mini Pupper.
4. La fattibilità delle scale è una questione **meccanica** prima che percettiva.

## Benchmark proposti (da eseguire quando il Pi non è condiviso)

**B1 — FastDEM compila su Jazzy/arm64.** Nel dev container, in una cartella temporanea:

```sh
mkdir -p /tmp/fastdem_ws/src && cd /tmp/fastdem_ws/src
git clone --depth 1 https://github.com/Ikhyeon-Cho/FastDEM.git
cd /tmp/fastdem_ws && source /opt/ros/jazzy/setup.bash
sudo apt-get install -y ros-jazzy-grid-map-msgs ros-jazzy-tf2-eigen libyaml-cpp-dev libspdlog-dev
colcon build --packages-up-to fastdem_ros2 --cmake-args -DCMAKE_BUILD_TYPE=Release
```

**B2 — Carico della mappa di elevazione sul Pi 4.** Registrare una volta, riprodurre più volte:

```sh
ros2 bag record -o /tmp/hexy_depth /camera/camera/depth/image_rect_raw \
  /camera/camera/depth/camera_info /tf /tf_static --max-cache-size 200000000
ros2 launch fastdem_ros2 run.launch.py &
ros2 bag play /tmp/hexy_depth --rate 1.0
pidstat -u -r -p "$(pgrep -f fastdem)" 1 60
ros2 topic hz /fastdem/elevation_map        # nome del topic da confermare nel launch
```

Ripetere a 848x480, 424x240 e con decimazione 2 e 4. Criterio: meno del 50 % di un core a 10 Hz.

**B3 — Latenza andata e ritorno.** Con `chrony` sincronizzato tra Pi e host remoto:

```sh
chronyc tracking                                   # offset sotto 1 ms prima di misurare
iperf3 -c <host-remoto> -t 30 -u -b 20M            # perdita e jitter del collegamento
ros2 topic delay /camera/camera/depth/image_rect_raw/compressedDepth   # sul remoto
ros2 topic delay /elevation_mapping_cupy/elevation_map                 # sul Pi
ros2 topic bw /elevation_mapping_cupy/elevation_map
```

Registrare mediana, 95° e 99° percentile su 5 minuti, con il robot fermo e in movimento per la casa.
Criterio: 95° percentile sotto 250 ms per usare la mappa remota per gli appoggi.

**B4 — Nav2 sul Pi 4.** Con `nav2_loopback_sim` (nessun hardware):

```sh
ros2 launch nav2_bringup tb3_loopback_simulation.launch.py   # nome del launch da confermare in Jazzy
pidstat -u -p "$(pgrep -d, -f 'controller_server|planner_server')" 1 60
```

Confrontare MPPI (batch 500 / 1000 / 2000, 10 e 20 Hz) con DWB. Criterio: controller sotto il 60 % di
un core senza superare il periodo di controllo.

**B5 — Precisione sulle scale.** Bag davanti a una scala misurata, da 0,5 / 1 / 1,5 m, camera a 0° e
a 20°; confronto di alzata e pedata stimate con il metro. Criterio: errore sotto 1 cm sull'alzata.

## Vincoli per le altre aree

- **Distro**: ROS 2 **Jazzy** su Ubuntu 24.04, a bordo e in remoto. Nav2 **1.3.14**, `grid_map`
  **2.2.2**, `elevation_mapping_cupy` **v2.2.0** (branch `ros2`). Nessun motivo in quest'area per
  passare a Kilted o Lyrical; il route server è già in Jazzy.
- **Remoto**: GPU NVIDIA con **CUDA 12** (cupy). Se si vuole Isaac ROS: Ampere+ con 8 GB, driver
  580+, CUDA 13, e serie 4.x per restare su Jazzy.
- **Area A (calcolo/rete)**: salita 5-10 Mbit/s garantiti per la depth ridotta, discesa 5-10 Mbit/s;
  orologi sincronizzati; middleware che regga messaggi da 50-200 kB su Wi-Fi.
- **Area B (percezione)**: serve una posa a 6 gradi di libertà in frame `odom` a ≥ 15 Hz **stimata a
  bordo**, con deriva verticale contenuta; TF `odom → base_link → camera` coerenti; direzione di
  gravità. Concordare inclinazione e altezza della camera.
- **Area D (locomozione)**: deve fornire gradino massimo, pendenza massima, ingombro dei piedi e
  velocità di crociera, che diventano le soglie di percorribilità; deve esporre un'azione
  `ClimbStairs` separata da `cmd_vel`; deve accettare `cmd_vel` olonomo (vx, vy, wz) da Nav2.
- **Dashboard**: i dati da mostrare sono `grid_map_msgs/GridMap` (layer `elevation`,
  `traversability`), `nav_msgs/OccupancyGrid`, `nav_msgs/Path`, il route graph e il modello della
  scala (messaggio proprio).
- **Licenze**: tutto ciò che è raccomandato è BSD-3, MIT o Apache-2.0. STVL è LGPL-2.1 (plugin
  opzionale). Evitati GPL (PCT_planner, stair-step-detector, szturobotics) e i repository senza
  licenza (TARE, FAR, StairNet).

## Cosa non sono riuscito a verificare

- Prestazioni reali di qualunque candidato su Pi 4 o LattePanda (divieto di benchmark): tutte [S].
- Distro richiesta da Isaac ROS 4.6 (verificate solo la 4.0 = Jazzy e la "latest" = Lyrical).
- Licenza della libreria `nvblox` (GitHub riporta "NOASSERTION").
- Numeri del datasheet D455 (distanza minima per risoluzione, campo visivo, errore di profondità).
- API esatte di `LoadMap` e degli hook di `nav2_route` in Jazzy; firma di `toOccupancyGrid`.
- Contenuto tecnico dei paper citati oltre l'abstract (arXiv 2204.12876, 2501.04170, 2405.01918,
  2308.06715, 2603.04284); GraphNav di Spot; stato di Open-RMF sulle scale.
- Se `staircase_autonomy`, FastDEM e `m-explore-ros2` compilano su Jazzy.
- Modello appreso di percorribilità di `elevation_mapping_cupy`: taglia del robot di addestramento.

## Fonti

Tutte consultate il 25/12/2026.

| URL | Tipo | Cosa ne ho ricavato |
|---|---|---|
| https://github.com/ANYbotics/elevation_mapping | repository | archiviata, "no longer actively maintained", branch `ros2` fermo al 2022-02 |
| https://github.com/ANYbotics/grid_map (branch `jazzy`) | repository | versione 2.2.2, elenco pacchetti e filtri, verso di `grid_map_costmap_2d` |
| https://raw.githubusercontent.com/ros/rosdistro/master/jazzy/distribution.yaml | indice ufficiale | versioni Jazzy di grid_map, navigation2, octomap_mapping, STVL, rtabmap, transport plugin, rmw_zenoh; assenze (mesh_navigation, Bonxai, explore_lite, nvblox) |
| http://packages.ros.org/ros2/ubuntu/dists/noble/main/binary-arm64/Packages.gz | indice apt | binari arm64 Jazzy presenti e loro versioni; `nav2-route` in Jazzy |
| https://github.com/Ikhyeon-Cho/FastDEM | repository | README, dipendenze, prestazioni dichiarate, licenza, date |
| https://github.com/leggedrobotics/elevation_mapping_cupy (branch `ros2`, release, issue) | repository | v2.0.0/2.1.0/2.2.0, requisiti, plane segmentation disabilitata, issue #139 e #141, `core_param.yaml`, `plugin_config.yaml` |
| https://arxiv.org/abs/2204.12876 | paper (abstract) | contesto di `elevation_mapping_cupy`; nessun numero nell'abstract |
| https://github.com/iit-DLSLab/elevation_mapping_gpu_ros2 | repository | port Humble di terzi, stato |
| https://github.com/NVIDIA-ISAAC-ROS/isaac_ros_nvblox | repository | v5.2-0, uscite (costmap 2D, mesh), tempi dichiarati, licenza |
| https://github.com/nvidia-isaac/nvblox | repository | libreria solo GPU; licenza non riconosciuta |
| https://nvidia-isaac-ros.github.io/getting_started/requirements.html | documentazione ufficiale | "latest": ROS 2 Lyrical, GPU Ampere+ 8 GB, driver, CUDA 13 |
| https://nvidia-isaac-ros.github.io/v/release-4.0/getting_started/index.html | documentazione ufficiale | 4.0: ROS 2 Jazzy, Ubuntu 24.04 |
| https://nvidia-isaac-ros.github.io/repositories_and_packages/isaac_ros_nvblox/index.html e https://nvidia-isaac-ros.github.io/concepts/scene_reconstruction/nvblox/index.html | documentazione ufficiale | ingressi, uscite, esempi RealSense, requisiti sugli imager |
| https://github.com/ros-navigation/navigation2 (release, branch, `nav2_route/README.md`) | repository | 1.5.4 / 1.3.14 / 1.4.2, pacchetti per branch, uso multi-piano del route server |
| https://docs.nav2.org/rolling/ | documentazione ufficiale | struttura del sito, distro attiva (Lyrical), robot che usano Nav2 |
| https://docs.nav2.org/rolling/configuration_and_development/navigation_plugins/ | documentazione ufficiale | drivetrain per planner e controller, elenco dei layer costmap |
| https://docs.nav2.org/rolling/configuration_and_development/configuration_guide/controller_plugins/mppi_controller/configuring_mppic/ | documentazione ufficiale | modelli di moto MPPI, prestazione dichiarata, valori di partenza |
| https://docs.nav2.org/rolling/community/roadmaps/ | documentazione ufficiale | assenza di 3D, più piani, zampe, esplorazione |
| https://discourse.openrobotics.org/t/mini-pupper-4-on-an-obstacle-course-nav2-reports-goal-reached-too-early/61373 | forum ufficiale | caso reale: Nav2 dichiara il goal raggiunto con il robot fermo sul gradino |
| https://github.com/SteveMacenski/spatio_temporal_voxel_layer | repository | 2.7.0, LGPL-2.1, branch per distro |
| https://github.com/OctoMap/octomap_mapping | repository | branch `ros2`, 2.3.1, BSD |
| https://github.com/facontidavide/Bonxai | repository | v0.8.0, MPL-2.0 |
| https://github.com/ethz-asl/wavemap, https://github.com/ethz-asl/voxblox | repository | fermi dal 2024, interfaccia ROS 1 |
| https://github.com/naturerobots/mesh_navigation | repository | 3.0.0, Humble/Jazzy/Lyrical, basato su MBF |
| https://github.com/leggedrobotics/wild_visual_navigation | repository | ROS 1, integrazione con il branch `main` di cupy |
| https://github.com/SirErico/nav2_gridmap_traversability_layer, https://github.com/abulhasnat-abdullah/Nav2-Traversability-Layer | repository di terzi | esempi di layer costmap da grid_map; nessuna comunità |
| https://github.com/introlab/rtabmap_ros, https://github.com/introlab/rtabmap/wiki/Multi-session | repository e wiki | 0.23.13; multi-sessione; nulla su piani e scale |
| https://github.com/EasyNavigation/StrataSLAM e https://discourse.openrobotics.org/t/strataslam-open-source-multi-floor-slam-for-ros-2-stairs-elevators-ramps-identical-floors/59649 | repository e forum | v1.1.0, Apache-2.0, Jazzy/Lyrical, RGB-D, submap per piano |
| https://arxiv.org/abs/2608.25366 | paper (abstract) | RAEM: esplorazione multi-piano con quadrupede e LiDAR, nessun codice |
| https://github.com/byangw/PCT_planner | repository | GPL-2.0, fermo al 2025-02 |
| https://github.com/Prassi07/staircase_autonomy | repository | ROS 2 Humble, BSD-3, ipotesi sulla camera |
| https://github.com/Shiaoming/stair-perception, https://github.com/szturobotics/Stair-detection-and-modelling-project, https://github.com/peter-nebe/stair-step-detector, https://github.com/MrChenWang/StairNet-DepthIn | repository | licenze e date; scartati |
| https://github.com/robo-friends/m-explore-ros2 | repository | commit del 21-22/12/2026, BSD nel package.xml |
| https://github.com/mertgulerx/frontier_exploration_ros2 | repository | Apache-2.0, CI Jazzy, creato 2026-04 |
| https://github.com/SeanReg/nav2_wavefront_frontier_exploration, https://github.com/suchetanrs/roadmap-explorer | repository | stato e licenza |
| https://github.com/ntnu-arl/gbplanner_ros, https://github.com/caochao39/tare_planner, https://github.com/MichaelFYang/far_planner | repository | stato, branch ROS 2, licenze assenti per TARE e FAR |
| Ricerche web (stair detection, Nav2 grid_map layer, multi-floor, frontier exploration) | aggregatore | solo per trovare i candidati, poi verificati sui repository |
