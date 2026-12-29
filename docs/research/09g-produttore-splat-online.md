# G. Un produttore di splat che cresce mentre il robot cammina

29 dicembre 2026. **[V]** letto oggi sulla fonte primaria (repository, sorgente, paper,
documentazione); **[NV]** non verificato; **[S]** ragionamento, aritmetica o stima mia; **[P]**
proposta. **Non ho eseguito nulla**: ogni fps, GB o centimetro qui sotto è di chi l'ha pubblicato,
sul suo hardware, e nessuno è una misura sulla RTX 2080 Super o sul LattePanda. Riesamina il §2 di
[09a](09a-creazione-splat.md), che rimandava il SLAM a splat online.

## In breve

1. **Un programma che accetta colore e depth da ROS 2 e fa crescere uno splat adesso esiste**:
   [RGBD-3DGS-SLAM](https://github.com/jagennath-hari/RGBD-3DGS-SLAM), BSD-3, riscritto a dicembre
   2026 [V]. 09a e 09 non lo conoscevano. Ma non ha chiusura d'anello, tiene al massimo 60.000
   gaussiane **buttando via le vecchie**, e nella prova dal vivo del suo autore insegue male la
   camera [V].
2. **Nessun programma pronto trovato soddisfa tutto insieme**: colore e depth, crescita, anello, 8
   GB e una licenza libera in ogni sua parte. Quelli con chiusura d'anello contengono codice Inria,
   solo per uso non commerciale, anche dove il repository dice MIT [V].
3. **Raccomandazione**: separare le due metà. **RTAB-Map dà le pose; un piccolo mapper nostro sopra
   gsplat fa crescere lo splat a sottomappe**, che dopo la chiusura non cambiano più. Al PC con la
   GPU bastano i keyframe: 2-5 Mbit/s [S], quindi attraverso il gateway.
4. **Ripiego**: RGBD-3DGS-SLAM così com'è, sulla stessa registrazione.
5. Prima di tutto serve la registrazione già in `TODO.md`. Senza, nessuna delle due prove parte.

## 1. I candidati

### 1.1 La licenza va letta nelle sottocartelle

Il rasterizzatore originale (`diff-gaussian-rasterization`, `diff-surfel-rasterization`) porta la
licenza Inria/MPII, solo ricerca e valutazione non commerciale. Molti repository con «MIT» o
«Apache-2.0» in cima lo contengono [V, file `LICENSE.md` delle sottocartelle]. Altri non hanno la
sottocartella, ma singoli file con la stessa intestazione: GPS-SLAM, RTG-SLAM, LoopSplat [V].

**Fra i sistemi della tabella con chiusura d'anello, tutti quelli di cui ho letto i file ne
contengono.** Ne è libera la libreria [gsplat](https://github.com/nerfstudio-project/gsplat)
(Apache-2.0): cita il backend Inria solo in una funzione facoltativa che lo richiama, se installato
a parte [V]. Se l'uso non commerciale vada bene è una domanda per il proprietario.

### 1.2 SLAM a splat RGB-D

| Sistema | Licenza effettiva | Ultima attività | Ingresso dal vivo | Velocità e memoria pubblicate | Anello |
|---|---|---|---|---|---|
| **[RGBD-3DGS-SLAM](https://github.com/jagennath-hari/RGBD-3DGS-SLAM)** | BSD-3; mapper da SplatSLAM (MIT) su gsplat 0.1.3; **ricalca MonoGS**, vedi 1.3 [V] | 28/12/2026 [V] | **topic ROS 2**: RGB, `CameraInfo`, depth registrata [V] | 3,2-5,1 fps, 2,5-3,0 GB, RTX A6000 [V] | **no** [V] |
| [2DGS-SLAM](https://github.com/PRBonn/2DGS-SLAM) | MIT in cima, **Inria dentro** [V] | 05/12/2026 [V] | **D455 via `pyrealsense2`**, USB locale [V] | 0,92 fps, **10,8 GB**, A6000 [V, [paper](https://www.ipb.uni-bonn.de/wp-content/papercite-data/pdf/zhong2026tro.pdf), tab. X] | sì |
| [LightSplat](https://github.com/saguru23/LightSplat) | MIT in cima, **file Inria dentro** [V] | 14/09/2026 [V] | RealSense via **ROS 1** (`rospy`) [V] | 5,8 fps, 6,4 GB, RTX 4080 [V, [paper](https://arxiv.org/abs/2609.07274)] | sì, a sottomappe |
| [GS-ICP SLAM](https://github.com/Lab-of-AI-and-Robotics/GS_ICP_SLAM) | MIT in cima, rasterizzatore **Inria** [V] | codice 2024, README 06/2026 [V] | nessuno [V] | 30-107 fps, RTX 4090 [V, [paper](https://arxiv.org/abs/2403.12550)]; 5,9-10,3 GB misurati da GPS-SLAM [V] | no [NV] |
| [GPS-SLAM](https://github.com/MisEty/GPS-SLAM) | AGPL-3.0, più file **Inria** [V] | 20/10/2025 [V] | non documentato [V]; il viewer in linea è ancora da fare [V] | 151 fps, 4,1 GB nel loro interno, RTX 4090 [V, [paper](https://arxiv.org/abs/2509.11574)] | non trovata |
| [RTG-SLAM](https://github.com/MisEty/RTG-SLAM) | GPL-3.0, più file **Inria** [V] | 09/12/2025 [V] | Azure Kinect nel paper [V] | circa 16 fps, RTX 4090 [V, [paper](https://arxiv.org/abs/2404.19706)]; 2,9-5,1 GB in GPS-SLAM [V] | non ricercata |
| [GSFusion](https://github.com/ethz-mrl/GSFusion) | BSD-3 più **Inria** [V] | 18/11/2025 [V] | solo dataset; nel paper D455 su drone, **pose esterne** da OKVIS2 [V] | 6,1-9,7 fps, 2,8-7,3 GB, RTX 3060 [V, [paper](https://arxiv.org/abs/2408.12677)] | nelle pose esterne |
| [DiskChunGS](https://github.com/leggedrobotics/DiskChunGS), [fork RealSense](https://github.com/rootlesswater/DiskChunGS-RealSense) | GPL-3.0 più **Inria** [V] | 16/04 e 25/06/2026 [V] | il fork: RealSense via **TCP verso un server con GPU** [V] | non lette | ORB-SLAM3 |
| [CG-SLAM](https://github.com/hjr37/CG-SLAM) | Apache-2.0 in cima, **Inria dentro** [V] | 13/03/2026 [V] | non trovato | non riletta | non ricercata |
| MonoGS, SplaTAM, Photo-SLAM | vedi [09a](09a-creazione-splat.md) | fermi al 2024 [V] | vedi 09a | vedi 09a | vedi 09a |

Gaussian-SLAM (07/2024) e LoopSplat (02/2025) sono fermi [V]; il secondo contiene file Inria e fa
0,17 fps con 9,6 GB su A6000 [V, tab. X di 2DGS-SLAM].

**Che cosa resta su 8 GB.** 2DGS-SLAM è fuori per memoria. LightSplat e GS-ICP sono al limite, e
Windows e Godot occupano già parte della scheda [S]. La 2080 Super è più vecchia di tutte le schede
della tabella: **ci si aspetti meno fps**, di quanto non è noto.

### 1.3 RGBD-3DGS-SLAM, letto nel codice

È il candidato pronto più vicino alla richiesta, quindi conta il dettaglio.

**A favore** [V]:

- Con `--depth-topic` e `--camera-info-topic` usa **la depth e gli intrinseci del sensore** e salta
  la rete neurale; accetta `16UC1` in millimetri
  ([ingressi](https://github.com/jagennath-hari/RGBD-3DGS-SLAM/blob/main/docs/inputs.md)).
- **La mappa si legge mentre cresce**: dopo ogni frame il mapper riscrive, con sostituzione atomica,
  un `current.npz` in `/dev/shm` con tutte le gaussiane (centro, scala, quaternione, colore,
  opacità: 14 numeri), posa, intrinseci e depth a metà risoluzione
  ([`live_map.py`](https://github.com/jagennath-hari/RGBD-3DGS-SLAM/blob/main/src/mapper/live_map.py)).
- Il mapper **non conosce ROS**: riceve pacchetti binari su stdin
  ([`stream.py`](https://github.com/jagennath-hari/RGBD-3DGS-SLAM/blob/main/src/shared/stream.py)).
  Un client del gateway potrebbe scriverli senza DDS [S].
- Il build elenca l'architettura CUDA 7.5, cioè Turing. PLY 3DGS standard, in metri.

**Contro** [V]:

- **Niente chiusura d'anello né rilocalizzazione.**
- **La mappa non cresce davvero**: `max_points=60000`, e al limite elimina fino al 10% per frame,
  dalle meno opache. L'opzione per alzarlo non è fra gli argomenti. Una scrivania d'ufficio
  (`fr3-office`) finisce già a 60.000. Per un voxelizzatore, un vecchio muro può quindi sparire.
- **Dal vivo insegue male**: la prova dell'autore a 30 Hz, circa 25 s, elabora 52-167 frame su 750,
  con ATE da 18 a 73 cm secondo le impostazioni
  ([confronto](https://github.com/jagennath-hari/RGBD-3DGS-SLAM/blob/main/docs/tum-comparison.md)).
  Usava depth **stimata da rete**, non da sensore: con la D455 può andare meglio o peggio.
- **Geometria grossolana**: F1 di 74-84% con tolleranza **10 cm**. I nostri voxel sono di 2 cm.
- Provato solo su dataset: «A moving physical camera requires separate validation».
- Solo Linux x86-64 con Docker. Il launcher passa `--gpus device=N`, mentre NVIDIA dice che **in
  WSL2 vale solo `--gpus all`** ([guida](https://docs.nvidia.com/cuda/wsl-user-guide/index.html)):
  probabile una modifica [S].
- Un solo autore, codice di pochi giorni.
- **La licenza è meno chiara di quanto dica il file.** Il mapper non porta intestazioni Inria né di
  MonoGS, ma i suoi commenti dicono che segue MonoGS, in un punto «literally»
  ([sorgente](https://github.com/jagennath-hari/SplatSLAM/tree/54174c5b2f771f9215a1c9d0a440bcd8991eed17/gaussian_splatting_slam)),
  e MonoGS è solo non commerciale. Se sia una riscrittura o un'opera derivata non lo so dire. Il
  fork non ha un file di licenza alla revisione fissata; il progetto a monte sì (MIT).

### 1.4 Trainer «on the fly» e trainer offline

| Programma | Che cosa fa oggi | Perché non basta |
|---|---|---|
| [on-the-fly-nvs](https://github.com/graphdeco-inria/on-the-fly-nvs) | cresce da uno stream video; **provato su Windows 11** [V] | solo RGB, niente chiusura d'anello, licenza Inria [V]. Un [wrapper](https://github.com/dhruba564/live-3d-reconstruction) lo dichiara su un portatile Windows da 4 GB [V] |
| [LichtFeld Studio](https://github.com/MrNeRF/LichtFeld-Studio) 0.5.5, 23/12/2026 | novità: **SLAM nativo su GPU** con anello, da registrazioni; anche Windows [V] | traccia una registrazione, **poi** addestra; fra gli ingressi delle note non c'è l'RGB-D [V]. GPL-3.0 |
| [Brush](https://github.com/ArthurBrussee/brush) | training da dataset | nessuna modalità incrementale trovata fra titoli delle issue e release [NV: assenza, non prova] |
| [gsplat](https://github.com/nerfstudio-project/gsplat) 1.5.3 | **libreria**: rasterizza colore e depth con gradienti [V] | non è un programma, ma è il mattone giusto |
| [JetFast](https://github.com/leggedrobotics/jetfast) | online su robot a zampe, BSD-3 | **codice non ancora pubblicato**, e usa un LiDAR [V]. Da ricontrollare |

### 1.5 Pose classiche più un mapper incrementale

Esistono esempi che mostrano la forma:

- [ORB2GS](https://github.com/SuperDiver/ORB2GS): ORB-SLAM3 → keyframe con posa su ZeroMQ → gsplat
  incrementale, su Ubuntu/**WSL2** [V]. GPL-3.0, solo TUM, nessun numero di qualità. **Tiene spento
  l'anello** proprio perché l'ottimizzazione sposterebbe pose già pubblicate [V]: è il problema da
  risolvere, non da copiare.
- [realsense-to-usd](https://github.com/chenyuting3077/realsense-to-usd): D455 a mano, OpenVINS più
  RTAB-Map dal vivo, splat **dopo** [V]. Utile per il suo
  [confronto](https://github.com/chenyuting3077/realsense-to-usd/blob/main/docs/vslam/README.md) su
  cinque registrazioni D455 [V], senza verità a terra e su Jetson Thor: OpenVINS con RTAB-Map zero
  salti; ORB-SLAM3 un salto finale di 3 m; **cuVSLAM stereo con IMU diverge**.
- [Gaussian_Splat](https://github.com/Sanidhya-Verma/Gaussian_Splat) (MIT): gaussiane piatte
  **direttamente dalla depth D455, senza training** [V]. Mostra che il passo a zero iterazioni è
  possibile; non è un sistema online.

| Tracker | Licenza | Nota |
|---|---|---|
| **RTAB-Map** 0.24.2 | BSD | pacchetto Jazzy, CPU, RGB-D, anello; **binari Windows** [V]. Scelto anche in [02](02-percezione.md) |
| OpenVINS | GPL-3.0 | serve stereo IR più IMU; nessun anello da solo [V]. Secondo passo, se l'RGB-D si perde |
| ORB-SLAM3 | GPL-3.0, fermo al 07/2024 | vedi sopra |
| [cuVSLAM](https://github.com/nvidia-isaac/cuVSLAM) | NVIDIA Community License, solo su piattaforme NVIDIA [V] | Ubuntu, ha un modo RGB-D; serve la GPU, quindi non sul LattePanda |
| Kimera-VIO | BSD-2 [V] | non approfondito |

## 2. Dove gira ogni pezzo

```mermaid
flowchart LR
    CAM["D455"] --> RT["LattePanda: RTAB-Map<br/>posa, anello"]
    RT -->|"keyframe: JPEG, depth senza perdite,<br/>posa, revisione del grafo"| GW["hexapod_gateway"]
    GW --> MAP["MSI: mapper su gsplat<br/>sottomappe"]
    MAP -->|"sottomappe e pose"| VOX["voxel_worker"]
    MAP -->|"idem"| GD["viewer Godot"]
```

### 2.1 Le pose: LattePanda o MSI?

| | Sul LattePanda | Sull'MSI |
|---|---|---|
| Rete | solo keyframe | **tutto** il flusso, e un buco di rete perde il tracking |
| A che altro serve | odometria del robot, che oggi manca, anche senza rete | niente a rete caduta |
| Rischio | la CPU | la banda |

Consiglio il LattePanda [P]. Il costo **non è noto**: l'unico riferimento è un Pi 5, 38-74 ms a
frame per il front end e 150-462 ms per la pipeline intera, forzata su ogni frame
([02](02-percezione.md)). RTAB-Map aggiunge nodi a 1 Hz di default [V,
[`Parameters.h`](https://github.com/introlab/rtabmap/blob/master/corelib/include/rtabmap/core/Parameters.h)].
L'N5105 porta già camera, streaming e gateway. Se non regge, si passa le pose all'MSI.

Il robot fa al massimo 20 cm/s (`doc/gait.md`): a 1 Hz, al più 20 cm fra due keyframe [S].

### 2.2 La banda

Depth 640x480 a 16 bit, 614.400 byte a frame. Le righe compresse sono **stime [S]**: per RVL e PNG
riscalo le stime di [01](01-architettura-calcolo.md); per Zdepth applico i rapporti pubblicati su
Azure Kinect. La D455 è più rumorosa e può comprimere peggio.

| Codec | kB a frame | 15 Hz | 30 Hz | Note |
|---|---|---|---|---|
| nessuno | 614 | 74 Mbit/s | 147 Mbit/s | aritmetica |
| **RVL** | 113-189 | 14-23 | 27-45 | senza perdite su `16UC1`, già in `compressedDepth` ([09a](09a-creazione-splat.md)); 1,2 ms a 512x424 nel [paper](https://www.microsoft.com/en-us/research/uploads/prod/2018/09/p100-wilson.pdf) [V] |
| PNG livello 1 | 75-151 | 9-18 | 18-36 | più piccolo, più CPU |
| [Zdepth](https://github.com/catid/Zdepth) | 52-79 | 6-9 | 12-19 | rapporti 7,8-11,9 [V]; **quantizza** secondo il sensore Azure, quindi non è esatto per la D455 |

Il colore JPEG misurato qui è 61 kB a q80 e 143 kB a q95, cioè 14 e 33 Mbit/s a 30 Hz
(`doc/dashboard.md`) [V].

| Che cosa si manda | Mbit/s |
|---|---|
| Tutto grezzo, colore e depth a 30 Hz | 369 |
| Tutto compresso, 15 Hz (q80 + RVL) | 21-30 |
| **Keyframe a 1 Hz** (q95 + RVL) | **2-3** |
| Keyframe a 2 Hz | 4-5 |
| Keyframe a 1 Hz, depth non compressa | 6 |

### 2.3 Gateway o ROS diretto?

| | Attraverso il gateway | L'MSI si iscrive a ROS |
|---|---|---|
| Regola del proprietario | rispettata | **deviazione da decidere** |
| Lavoro nostro | un messaggio nuovo per i keyframe | quasi nessuno |
| Sull'MSI | un client Windows o Linux qualunque | ROS 2 in WSL2 o Linux; DDS tra macchine diverse |
| Rete | un porto TCP, anche su Tailscale | in WSL2 il multicast richiede la rete «mirrored», da Windows 11 22H2 [V, [Microsoft](https://learn.microsoft.com/en-us/windows/wsl/networking)] |

**Per la via principale: gateway.** Due vincoli dal protocollo attuale [V,
`doc/gateway-protocol.md`]:

- non porta la depth in millimetri, perché i frame binari della versione 1 sono JPEG;
- tiene **un solo posto per topic**, il più recente. Va bene per un video, non per i keyframe, che
  non si possono perdere. Meglio il modello di [09b](09b-streaming-godot.md): sul WebSocket un
  manifesto piccolo, i keyframe con HTTP GET per numero, da un anello limitato [P].

Per il ripiego serve il flusso intero. In prova si riproduce il bag **sulla stessa macchina** del
mapper, senza decidere nulla sulla rete.

## 3. L'interfaccia verso voxelizzatore e viewer

### 3.1 L'anello è il punto difficile

Quando un anello si chiude, le pose passate cambiano e **le gaussiane già consegnate si spostano**.
09f sottrae esattamente una vecchia revisione, ma se tutto si muove deve rifare tutto. Con un'unica
mappa globale ogni passo di ottimizzazione tocca gaussiane ovunque nella vista e le revisioni non
finiscono mai.

**Proposta: sottomappe rigide** [P]. L'idea è usata in LoopSplat e LightSplat; qui serve
soprattutto a rendere stabile l'uscita.

- Ogni sottomappa raccoglie una decina di keyframe, con gaussiane **nel sistema del suo keyframe
  àncora**.
- Quando si chiude, **le gaussiane non cambiano più**: revisione finale.
- Un anello cambia solo la **posa** delle sottomappe, non il loro contenuto.
- Una nuova posa si pubblica solo se sposta la sottomappa di più di 1 cm (mezzo voxel) o 0,5° [P].

Costo: dentro una sottomappa l'errore non si corregge, e nelle sovrapposizioni restano strati doppi.
Si misura nella prova.

### 3.2 Il messaggio

| Dato | Uso in 09f | RGBD-3DGS-SLAM | Mapper nostro |
|---|---|---|---|
| Gaussiane in metri | densità | sì, **tutte ogni volta** | sì, per sottomappa |
| Identificatore e revisione | sottrarre la vecchia | **no** | sì |
| Pezzi congelati | non rifare il lontano | **no** | sì |
| Pose e intrinseci | «osservato» | sì, dell'ultimo frame; le correzioni sono nel log | sì, per keyframe |
| Depth ridotta 160x120 | «osservato» | sì, 320x240 | sì, dal keyframe |
| Revisione del grafo | anello | non esiste l'anello | sì, da `MapGraph` di RTAB-Map |

[`MapGraph`](https://github.com/introlab/rtabmap_ros/blob/ros2/rtabmap_msgs/msg/MapGraph.msg) porta
identificatori e pose ottimizzate di tutti i nodi; `MapData` anche immagini e depth compresse [V].

**Le tessere restano del voxelizzatore.** Il produttore consegna sottomappe; `voxel_worker` accumula
ogni gaussiana nelle tessere da 32³ che copre, e conserva la vecchia versione per sottrarla. Il
conteggio «osservato» si aggiorna allo stesso modo quando cambia la posa di un keyframe. Se un
anello sposta quasi tutto, vale il ricalcolo completo già previsto da 09f.

**Verso Godot.** GDGS non documenta il caricamento a runtime e ordina ogni nodo da solo: le
sottomappe vanno fuse in un nodo solo ([09b](09b-streaming-godot.md)). Il viewer può aggiornare
ogni pochi secondi; il voxelizzatore non deve aspettarlo. Conversione degli assi: §6 di 09a.

### 3.3 Che cosa scriveremmo noi

| Pezzo | Via principale | Ripiego |
|---|---|---|
| RTAB-Map sul LattePanda, launch e parametri | sì | no |
| Keyframe nel gateway | sì | flusso intero, oppure ROS |
| Mapper: inserimento dalla depth, pochi passi, congelamento | **sì, il grosso** | no |
| Uscita a revisioni | sì | confronto fra istantanee, fragile perché le gaussiane non hanno nome |
| Anello | sì, pose di sottomappa | **non risolvibile da fuori** |

## 4. Raccomandazione

### Via principale: RTAB-Map più mapper a sottomappe su gsplat

Perché: licenze libere in ogni pezzo (BSD e Apache-2.0); la posa serve comunque al robot; pochi dati
in rete, nel rispetto della regola del gateway; anello gestibile; costo limitato per keyframe. Ci
sono **wheel Windows** di gsplat 1.5.3 per Python 3.10, PyTorch 2.4 e CUDA 12.4 [V,
[indice](https://docs.gsplat.studio/whl/pt24cu124/gsplat/)]: forse non serve Linux sull'MSI [S, da
provare]. **Svantaggio onesto: è codice nostro da scrivere e mantenere, non un programma da
avviare.**

*Prova di un giorno*, su una registrazione, senza toccare il gateway. Mattina: RTAB-Map sul bag, sul
LattePanda, con i servizi abituali accesi. Pomeriggio: uno script usa e getta sull'MSI che legge i
keyframe in ordine, inserisce gaussiane piatte dalla depth fino a 3 m, fa N passi di gsplat con loss
su colore e depth, chiude una sottomappa ogni 10 keyframe. Sempre anche con **N = 0**, come
controllo.

| Misura | Si scarta se |
|---|---|
| Tracking | perso più di una volta, o anello non chiuso |
| RTAB-Map sul LattePanda | odometria sotto 10 Hz o più di 1,5 core: le pose passano all'MSI, non si scarta la via |
| Tempo per keyframe, p95 | oltre 1 s |
| Picco di VRAM | oltre 6 GB, per lasciarne 2 a Windows e Godot |
| PSNR, un keyframe su otto escluso | sotto 20 dB |
| Tre distanze note | errore oltre il 3% |
| Pavimento a 2 cm | oltre l'1% delle celle a più di un voxel dalla mediana locale, come in 09f |
| Guadagno di N passi su N = 0 | sotto 2 dB **e** pavimento non migliore: **si toglie l'ottimizzatore**, resta lo splat diretto |

L'ultima riga conta: lo splat diretto è comunque fatto di colore e depth, cresce, ed è molto più
semplice.

### Ripiego: RGBD-3DGS-SLAM così com'è

Quando: il mapper non regge il tempo o la memoria, oppure non si vuole mantenere codice proprio.
Richiede Linux o WSL2 con Docker e GPU sull'MSI.

*Prova di un giorno*: stesso bag riprodotto a velocità reale sulla stessa macchina, colore
rettificato 640x480, depth **allineata** (`align_depth`, oggi spenta), `camera_info`,
`--tracking-steps 60 --motion-prior smooth`, l'impostazione con l'ATE più basso nella prova
dell'autore.

| Misura | Si scarta se |
|---|---|
| Avvio sull'MSI | non parte in mezza giornata |
| Pose | sotto 2 al secondo, cioè 10 cm fra una e l'altra a passo pieno |
| Distanza dalla traiettoria di RTAB-Map, RMSE allineato | oltre 10 cm |
| Picco di VRAM | oltre 6 GB |
| Limite di 60.000 | raggiunto prima della fine della stanza |
| Muri già visti e usciti di vista da 30 s | oltre l'1% dei voxel solidi cambia |
| Pavimento a 2 cm | come sopra |

Se cadono entrambi: splat offline alla fine del giro, oppure voxel dalla depth (09c). Tutti e due
riaprono una decisione del proprietario.

## 5. Domande per il proprietario

1. **L'MSI può avere WSL2 o Linux, con Docker e CUDA?** Quale versione di Windows ha? Il ripiego non
   esiste senza; la via principale forse sì. La 2080 Super è una scheda Turing, supportata da CUDA
   13.x in WSL2 [V, guida NVIDIA].
2. **Va bene mantenere un mapper nostro**, o si preferisce un programma pronto anche se peggiore?
3. **Licenze solo non commerciali** (Inria): accettabili? E GPL/AGPL come programmi separati? Il sì
   riapre LightSplat e GSFusion e toglie il dubbio su MonoGS nel ripiego.
4. **Il produttore passa dal gateway**, con i keyframe da aggiungere al protocollo, o può essere un
   nodo ROS 2 sull'MSI, in deviazione dalla regola?
5. **Dopo un anello la mappa salta.** Il robot si ferma mentre voxel e percorsi si ricalcolano?

## 6. Non verificato

- Tutto ciò che riguarda il nostro hardware: tempi e VRAM sulla 2080 Super, RTAB-Map sull'N5105,
  gsplat su quel Windows, compressione della depth vera, Tailscale o Wi-Fi.
- Se la D455 a 20 cm da terra, su un robot che cammina, tiene il tracking. Nessun confronto trovato
  su un esapode.
- RGBD-3DGS-SLAM con la depth di una D455 e in WSL2: nessuna prova pubblicata trovata.
- Se 2 cm siano raggiungibili: il rumore del pavimento non è misurato, e a 10 cm di tolleranza i
  numeri pubblicati sono già imperfetti.
- La qualità ai bordi fra sottomappe, e quanto spesso un anello supera la soglia di 1 cm.
- L'assenza di altri programmi: ho cercato su GitHub e sul web in un giorno; il campo cambia ogni
  settimana.

## 7. Correzioni a 09a

- **2DGS-SLAM e GS-ICP non sono MIT in tutto**: contengono codice Inria non commerciale [V]. 09a li
  indicava come primi da provare. Lo stesso vale per RTG-SLAM e GPS-SLAM, dati come GPL e AGPL.
- **2DGS-SLAM**: memoria ora pubblicata, 10,8 GB su ScanNet. Non sta in 8 GB.
- **GS-ICP**: 09a riporta 1,1-4,2 GB da MemGS; GPS-SLAM misura 5,9-10,3 GB. Le misure non
  concordano.
- «Nessun nodo ROS 2 che faccia splatting online» è superato: RGBD-3DGS-SLAM.
- LichtFeld 0.5.5 ha ora un SLAM proprio, ma da registrazioni.

## Fonti

Consultate il 29 dicembre 2026. Le date di attività vengono dall'API di GitHub.

| URL | Consultata | Tipo | Doc. | Cosa ne è stato ricavato |
|---|---|---|---|---|
| <https://arxiv.org/abs/2403.12550> | 29/12/2026 | paper | 09g | GS-ICP SLAM: fps su RTX 4090 |
| <https://arxiv.org/abs/2404.19706> | 29/12/2026 | paper | 09g | RTG-SLAM: 16 fps con Azure Kinect, RTX 4090 |
| <https://arxiv.org/abs/2408.12677> | 29/12/2026 | paper | 09g | GSFusion: fps e memoria su RTX 3060, D455 su drone con pose OKVIS2 |
| <https://arxiv.org/abs/2509.11574> | 29/12/2026 | paper | 09g | GPS-SLAM: fps e memoria, anche di RTG-SLAM, GSFusion e GS-ICP |
| <https://arxiv.org/abs/2609.07274> | 29/12/2026 | paper | 09g | LightSplat: 5,84 fps e 6,4 GB su RTX 4080 |
| <https://docs.gsplat.studio/whl/pt24cu124/gsplat/> | 29/12/2026 | indice ufficiale | 09g | wheel Windows di gsplat 1.5.3 |
| <https://docs.nvidia.com/cuda/wsl-user-guide/index.html> | 29/12/2026 | documentazione | 09g | WSL2: Turing supportata, solo `--gpus all`, limiti |
| <https://github.com/ArthurBrussee/brush> | 29/12/2026 | repository | 09g | release; nessuna modalità incrementale trovata |
| <https://github.com/catid/Zdepth> | 29/12/2026 | repository | 09g | rapporti di compressione e tempi su Azure Kinect |
| <https://github.com/chenyuting3077/realsense-to-usd> | 29/12/2026 | repository | 09g | confronto di tracker su registrazioni D455 |
| <https://github.com/dhruba564/live-3d-reconstruction> | 29/12/2026 | repository | 09g | on-the-fly-nvs su un portatile Windows da 4 GB |
| <https://github.com/ethz-mrl/GSFusion> | 29/12/2026 | repository | 09g | licenze, ingressi solo da dataset |
| <https://github.com/GradientSpaces/LoopSplat> | 29/12/2026 | repository | 09g | attività, file Inria |
| <https://github.com/graphdeco-inria/on-the-fly-nvs> | 29/12/2026 | repository | 09g | Windows 11, solo RGB, niente anello, licenza Inria |
| <https://github.com/hjr37/CG-SLAM> | 29/12/2026 | repository | 09g | licenza e rasterizzatore Inria |
| <https://github.com/introlab/rtabmap> | 29/12/2026 | repository | 09g | release 0.24.2, binari Windows, frequenza dei nodi |
| <https://github.com/introlab/rtabmap_ros> | 29/12/2026 | repository | 09g | pacchetti Jazzy, messaggi `MapGraph` e `MapData` |
| <https://github.com/jagennath-hari/RGBD-3DGS-SLAM> | 29/12/2026 | repository, sorgente | 09g | ingressi ROS 2, istantanee, limite di 60.000, misure dell'autore |
| <https://github.com/jagennath-hari/SplatSLAM> | 29/12/2026 | sorgente (`54174c5`) | 09g | mapper incrementale, eliminazione al limite, commenti su MonoGS |
| <https://github.com/alepot55/SplatSLAM> | 29/12/2026 | repository | 09g | licenza MIT a monte |
| <https://github.com/Lab-of-AI-and-Robotics/GS_ICP_SLAM> | 29/12/2026 | repository | 09g | licenza del rasterizzatore, nessun ingresso dal vivo |
| <https://github.com/leggedrobotics/DiskChunGS> | 29/12/2026 | repository | 09g | GPL-3.0 con parti Inria |
| <https://github.com/leggedrobotics/jetfast> | 29/12/2026 | repository | 09g | codice non ancora pubblicato, LiDAR |
| <https://github.com/MisEty/GPS-SLAM> | 29/12/2026 | repository | 09g | AGPL-3.0 con file Inria, viewer in linea da fare |
| <https://github.com/MisEty/RTG-SLAM> | 29/12/2026 | repository | 09g | GPL-3.0 con file Inria, attività |
| <https://github.com/MrNeRF/LichtFeld-Studio/releases/tag/v0.5.5> | 29/12/2026 | release | 09g | SLAM nativo da registrazioni |
| <https://github.com/muskie82/MonoGS> | 29/12/2026 | repository | 09g | licenza non commerciale di Imperial College |
| <https://github.com/nerfstudio-project/gsplat> | 29/12/2026 | repository, sorgente | 09g | Apache-2.0, resa di colore e depth, Windows |
| <https://github.com/nvidia-isaac/cuVSLAM> | 29/12/2026 | repository | 09g | licenza, piattaforme, modi RGB-D e inerziale |
| <https://github.com/PRBonn/2DGS-SLAM> | 29/12/2026 | repository, sorgente | 09g | D455 dal vivo, licenze Inria nelle sottocartelle |
| <https://github.com/rootlesswater/DiskChunGS-RealSense> | 29/12/2026 | repository | 09g | RealSense via TCP verso un server con GPU |
| <https://github.com/saguru23/LightSplat> | 29/12/2026 | repository, sorgente | 09g | ingresso ROS 1, file Inria |
| <https://github.com/Sanidhya-Verma/Gaussian_Splat> | 29/12/2026 | repository | 09g | gaussiane dalla depth D455 senza training |
| <https://github.com/SuperDiver/ORB2GS> | 29/12/2026 | repository | 09g | pose più gsplat incrementale, anello spento |
| <https://learn.microsoft.com/en-us/windows/wsl/networking> | 29/12/2026 | documentazione | 09g | rete «mirrored» e multicast |
| <https://www.ipb.uni-bonn.de/wp-content/papercite-data/pdf/zhong2026tro.pdf> | 29/12/2026 | paper | 09g | 2DGS-SLAM: 0,92 fps e 10,8 GB su A6000; LoopSplat |
| <https://www.microsoft.com/en-us/research/uploads/prod/2018/09/p100-wilson.pdf> | 29/12/2026 | paper | 09g | RVL: tempo di compressione |
