# Area B — Percezione e localizzazione

Documento di decisione, scritto il 25 dicembre 2026 sulle note di ricerca dello stesso giorno.
Legenda: **[V]** verificato sulla fonte primaria, **[R]** riportato da terzi e non confermato,
**[S]** stima o ragionamento. "Misura del repository" indica un dato preso sul robot e registrato in
[doc/vision.md](../../doc/vision.md). Per questo documento non è stato eseguito alcun benchmark e
non è stata consultata alcuna fonte oltre a quelle delle note.

Tre termini usati in tutto il testo. **Odometria**: la stima, passo dopo passo, di quanto il robot
si è spostato; deriva nel tempo perché somma piccoli errori. **VIO** (visual-inertial odometry):
odometria che unisce le immagini a un'IMU, cioè accelerometro più giroscopio. **SLAM**: odometria
più una mappa che, riconoscendo i luoghi già visti, corregge la deriva.

## Conclusione

Nessuna fonte misura una VIO stereo con la D455 su un Raspberry Pi 4, e nessun lavoro copre un
esapode a servo hobbistici senza feedback: ogni scelta qui sotto va confermata su registrazioni del
robot che cammina [V per l'assenza nelle fonti consultate]. La base è l'odometria solo visuale di
RTAB-Map su colore e depth, con l'emettitore IR acceso; la VIO (OpenVINS oppure OKVIS2) si prova
dopo, su bag. L'IMU della D455 sul Pi non è supportata dal produttore e non verrà corretta [V]:
serve un'IMU esterna rigida col corpo, e l'IMU interna resta la migliore per una VIO solo su una
scheda supportata. Gli appoggi cadono nella zona cieca della depth: per salire basta la D455
inclinata con una mappa di elevazione con memoria, per scendere servono in più sei contatti ai piedi
e un ToF multizona.

## Candidati considerati

Date dell'ultimo push e licenze sono state lette il 25/12/2026 dai metadati dei repository [V],
salvo dove la cella dice altro.

### B1. Odometria visuale e visual-inerziale

| Candidato | Ultimo push / release | Licenza | ROS 2 | Requisiti | Maturità ed esito |
|---|---|---|---|---|---|
| **RTAB-Map**, odometria F2M/F2F (`introlab/rtabmap`, `rtabmap_ros`) | 22/12/2026; rel. 0.24.2 del 25/10/2026 | BSD-3 | ramo `ros2`, pacchetto apt per Jazzy | CPU, x86 e ARM; RGB-D o stereo IR, IMU solo come aiuto di gravità | Alta. **Scelta di base** |
| **OpenVINS** (`rpng/open_vins`) | 30/11/2025; rel. v2.7 del 20/06/2023 | **GPL-3.0** | Jazzy solo con le PR aperte #500 e #556 | CPU, filtro MSCKF; mono o stereo + IMU; `config/rs_d455` | Alta, in rallentamento. **Primo candidato VIO sul piano tecnico** |
| **OKVIS2** (`ethz-mrl/okvis2`) | 21/12/2026 | BSD a 3 clausole | `BUILD_ROS2=ON`, il README cita Jazzy | CPU, costo su ARM non trovato; stereo + IMU; `config/realsense_D455.yaml` | Media-alta. **Primo candidato VIO sul piano della licenza** |
| OKVIS2-X (`ethz-mrl/OKVIS2-X`) | 23/12/2026 | BSD | sì | come sopra più depth, LiDAR, GNSS; reti opzionali con LibTorch (`USE_NN=OFF` le toglie) | Recente (2025), più pesante. Non approfondito |
| cuVSLAM (`nvidia-isaac/cuVSLAM`) | 23/12/2026; rel. v17.0.1 del 13/10/2026 | NVIDIA Community License | `isaac_ros_visual_slam` (Apache-2.0, 22/12/2026) | **CUDA obbligatorio**: x86_64 con GPU NVIDIA, Jetson Orin/Thor | Alta. Solo riserva sul remoto: lega a NVIDIA |
| Basalt (`VladyslavUsenko/basalt`, mirror) | 22/03/2026 | BSD-3 | solo wrapper di terzi, piccoli | CPU; stereo + IMU | Scartato per ora: integrazione ROS 2 da fare in proprio |
| Kimera-VIO (`MIT-SPARK/Kimera-VIO`) | 06/08/2026 | BSD-2 | wrapper ufficiale fermo al 07/05/2020 | CPU, pesante [R] | Scartato: ROS 2 non mantenuto |
| VINS-Fusion (`HKUST-Aerial-Robotics/VINS-Fusion`) | 23/05/2024 | GPL-3.0 | fork `zinuok/VINS-Fusion-ROS2` (15/04/2026) per Foxy e Ubuntu 20.04 | CPU, ottimizzazione Ceres | Scartato: GPL, upstream fermo, fork su distro EOL |
| ORB-SLAM3 (`UZ-SLAMLab/ORB_SLAM3`) | 24/07/2024 | GPL-3.0 | solo wrapper di terzi, uno senza licenza | CPU; 26-62 ms per frame su Pi 5 [V, abstract] | Scartato: GPL, upstream fermo, perde spesso il tracking |
| HybVIO (`SpectacularAI/HybVIO`) | 05/05/2022 | GPL-3.0 | no | CPU; 49 ms per frame stereo su Pi 4 [V] | Scartato come software; utile come misura di riferimento |
| DM-VIO (`lukasvst/dm-vio`) | 27/10/2024 | GPL-3.0 | no [R] | CPU; mono + IMU [R] | Scartato: fermo, GPL, non usa lo stereo |
| SVO Pro (`uzh-rpg/rpg_svo_pro_open`) | 19/01/2024 | GPL-3.0 | no, ROS 1 [R] | CPU | Scartato: fermo, GPL, ROS 1 |
| ROVIO (`ethz-asl/rovio`) | 03/09/2026 | BSD [R] | ROS 1 [R] | CPU; mono + IMU | Scartato: non usa lo stereo, ROS 1 |
| MSCKF-VIO (`KumarRobotics/msckf_vio`) | 22/11/2023 | licenza Penn, non standard [R] | ROS 1 [R] | CPU | Scartato: fermo, licenza da leggere |
| AirSLAM (`sair-lab/AirSLAM`) | 18/12/2026 | GPL-3.0 | ROS 1 [R] | GPU NVIDIA, TensorRT [R] | Scartato a bordo |
| MAC-VO (`MAC-VO/MAC-VO`) | 13/12/2026 | MIT | — | GPU [R] | Solo remoto, non approfondito |
| DPVO, DROID-SLAM (`princeton-vl`) | 20/09/2026, 05/05/2025 | MIT, BSD-3 | no | GPU CUDA [R] | Solo remoto, non pensati per il tempo reale |
| stella_vslam (`stella-cv/stella_vslam`) | 26/08/2026 | BSD-2 [R] | wrapper proprio [R] | CPU; senza IMU [R] | Alternativa BSD a ORB-SLAM, non approfondita |
| MINS (`rpng/MINS`) | 25/11/2026 | GPL-3.0 | — | CPU; multi-sensore | Non approfondito |
| "OpenVIO" (arXiv 2610.41671, ottobre 2026) | — | — | — | — | Emerso nella ricerca, **non esaminato** |

### B2. Fusione con la cinematica delle zampe

| Candidato | Ultimo push | Licenza | Requisiti | Maturità ed esito |
|---|---|---|---|---|
| **`robot_localization`** (`cra-ros-pkg`) | 02/11/2026, ramo `jazzy-devel` | BSD | CPU; accetta pose, velocità e IMU con covarianza | Alta. **Scelto** come EKF di fusione |
| Pronto (`ori-drs/pronto`) | 20/06/2026 | LGPL-2.1 | stati dei giunti; ROS 2 **Humble** da novembre 2025 | Scartato: vuole encoder, non è su Jazzy |
| DRIFT (`UMich-CURLY/drift`) | 01/06/2026 | BSD-3 | encoder e contatti; ROS 1 opzionale | Scartato: vuole encoder |
| Invariant EKF (`RossHartley/invariant-ekf`) | fermo al 2019 | BSD-3 | IMU e contatti | Scartato: fermo |
| Cerberus (`ShuoYangRobotics/Cerberus`) | 23/07/2023; la 2.0 è AGPL-3.0, 11/2023 | GPL-3.0 | encoder e forze | Scartato: fermo, GPL, modelli costruiti su encoder |
| VILENS (Oxford) | — | — | encoder e contatti | Scartato: codice non risulta pubblico [R, non verificato] |
| WALK-VIO | — | — | encoder | Non cercato come codice |

### B3. Driver, calibrazione, IMU

| Candidato | Ultimo push / release | Licenza | Requisiti | Maturità ed esito |
|---|---|---|---|---|
| **librealsense** (`realsenseai/librealsense`) | 25/12/2026; v2.59.2 del 15/11/2026 | Apache-2.0 | Ubuntu 20.04-26.04, kernel 5.x, 6.2, 6.5, 6.8, 6.11, 6.14; Jetson. **Nessun Raspberry Pi, nessun kernel 6.12** | Alta. Da aggiornare: il robot ha la 2.59.1 |
| **realsense-ros** (`realsenseai/realsense-ros`) | 4.59.2 del 15/11/2026, ramo `ros2-master` | Apache-2.0 | Rolling, Kilted, Jazzy, Iron, Humble | Alta. Da aggiornare: il robot ha la 4.59.1 |
| `rs-imu-calibration.py` (in librealsense, `tools/`) | nel repository corrente | Apache-2.0 | nessun ROS | Bias e scala dell'IMU scritti nella EEPROM. **Primo passo** |
| Calibrazione online di OpenVINS | vedi B1 | GPL-3.0 | — | Estrinseci, offset temporale, intrinseci. **Scelta per cominciare**, se si usa OpenVINS |
| Kalibr (`ethz-asl/kalibr`) | 30/03/2024 | BSD [R] | **solo ROS 1**, Docker ufficiale | Riferimento. In Docker su una workstation x86 |
| `yuhang0131/kalibr_ros2` | 19/10/2026 | BSD-2 | port a Humble, 51 stelle | Scartato per ora: un solo autore, non provato da terzi |
| `allan_variance_ros` (`ori-drs`) | 23/01/2025 | BSD-3 | ROS 1 | Rumore dell'IMU da un bag statico di ore |
| `CruxDevStuff/allan_ros2`, `ripl-lab/allan_variance_ros2` | 07/2025, 03/2025 | BSD-3 | ROS 2 | Come sopra, progetti piccoli |

IMU esterne, per il caso in cui quella interna resti inutilizzabile:

| Chip | Driver ROS 2 | Licenza, ultimo push | Esito |
|---|---|---|---|
| BNO085 / BNO086 | `bnbhat/bno08x_ros2_driver` | Apache-2.0, 31/05/2026, 12 stelle | Dà anche l'orientamento già fuso: comodo per l'equilibrio |
| ICM-42688 | `ctu-mrs/mrs_icm_imu_driver` | MIT, 15/12/2026, 2 stelle | IMU grezza a basso rumore [R]; la più adatta a una VIO |
| BNO055 | `flynneva/bno055` | BSD-3, 17/02/2024, 135 stelle | Il più diffuso, fermo da quasi tre anni; 100 Hz [R], lenta per una VIO |
| BMI270 | non cercato | — | — |
| MPU-6050 | non cercato | — | Un utente l'ha usata con OpenVINS su Pi 4 [V, aneddoto] |

### B4. Sensori per i punti ciechi

| Opzione | Costo | Peso, consumo | Driver ROS 2 | Esito |
|---|---|---|---|---|
| **D455 inclinata + mappa con memoria** | 0 | — | — | Base obbligata |
| **Depth a risoluzione più bassa da vicino** | 0 | — | parametro del profilo | Gratis, da provare |
| **Contatti ai piedi** | pochi euro [S] | trascurabile | da scrivere | Raccomandato: conferma l'appoggio dove la camera non vede |
| **VL53L5CX / VL53L8CX sotto il fronte** | 10-25 EUR per breakout [S] | pochi grammi | `adityakamath/tof_imager_ros` (Apache-2.0, 05/12/2026, 18 stelle) [V] | Raccomandato: 8x8 zone, FoV 65° diagonale, fino a 4 m, 15 Hz a 8x8 e 60 Hz a 4x4 [R] |
| Servo di tilt per la camera | un servo; 7 canali liberi per PCA9685 [V, `CLAUDE.md`] | circa 50 g [S] | da scrivere | Riserva: senza encoder l'angolo è incerto [S] |
| RealSense D405 rivolta in basso | 259 USD al lancio [R] | — | stesso driver; esempi `rtabmap_D405x2/x3` [V] | Riserva: Min-Z 70 mm a 848x480 [V], ma un secondo flusso USB 3 sul Pi |
| RealSense D421 | non verificato | modulo 95 x 32 x 10,2 mm | stesso driver | FOV 75°x50°, global shutter, niente RGB [V]; prezzo e Min-Z non verificati |
| OAK-D Lite | 123 USD in un listino non più attivo [R] | 61 g [R] | `luxonis/depthai-ros` (MIT, 09/12/2026) [V] | Scartato: range ideale da 40 cm [R], non copre il vicino |
| Arducam ToF | MSRP 50 USD [R] | 46 g [R] | `ArduCAM/Arducam_tof_camera` (15/10/2026) [V] | Scartato: **repository senza licenza**; 240x180, 4 m [R] |
| LiDAR 2D LD19 / STL-19P | kit D500 circa 70 USD [R] | 47 g, 0,9 W [R] | `Myzhar/ldrobot-lidar-ros2` (Apache-2.0, 11/06/2026) [V]; l'ufficiale è fermo al 01/02/2024 [V] | Non per le scale: il piano di scansione si inclina |
| LiDAR 2D RPLIDAR C1 | non verificato | non verificato | `Slamtec/sllidar_ros2` (BSD-2, 12/07/2024) [V] | 12 m, 5000 campioni/s, zona cieca 0,05 m [V]; stesso giudizio |
| Livox Mid-360 / Mid-360L | 979 USD / circa 600 USD [R] | Mid-360L 245 g e 4,2 W; Mid-360 6,5 W [R] | `Livox-SDK/livox_ros_driver2` (21/09/2026) [V]; FAST-LIO è GPL-2.0 [V] | Rinviato: peso, consumo e prezzo forse eccessivi |
| Unitree L2 | 419 USD [R] | 230 g, 10 W [R] | `unilidar_sdk2` (BSD-3, fermo al 10/03/2025) [V] | Rinviato: come sopra, consumo più alto |

## Analisi

### B1. Quale odometria sulla sola CPU

**Il carico.** Il Pi 4 spende già dal 39 al 61 % di un core per il nodo camera e, con la detection
accesa, altri 0,8 core (misure del repository): restano circa due core [S]. Su un **Pi 5**, RGB-D a
640x480, il front end di RTAB-Map costa 38-74 ms per frame e la pipeline intera 150-462 ms, con
RTAB-Map forzato a elaborare ogni frame [V, abstract di arXiv 2611.16472]. Il Pi 4 è più lento e non
è stato misurato. L'unico numero di VIO stereo su un Cortex-A72 è quello di HybVIO: 49 ms per frame
su Pi 4 con EuRoC a 752x480 e 20 Hz, contro 8,3 ms su un Ryzen 9 [V]. Dice che 20 Hz sul Pi 4 sono
al limite anche per un filtro ottimizzato [S]. Per OpenVINS e OKVIS2 non esiste alcun numero su ARM.

**L'accuratezza.** I confronti pubblicati usano EuRoC, cioè droni. Dalla tabella 2 di HybVIO, RMSE
della traiettoria (ATE) medio in metri, stereo più IMU [V sul PDF; l'attribuzione di alcune righe ai
gruppi "online" e "post-processed" va ricontrollata]:

| Sistema | Media EuRoC |
|---|---:|
| ORB-SLAM3 | 0,036 |
| HybVIO, SLAM post-processed | 0,041 |
| BASALT | 0,051 |
| Kimera | 0,12 |
| VINS-Fusion | 0,14 |
| OKVIS (versione del 2015, non OKVIS2) | 0,23 |

OpenVINS e OKVIS2 non sono in quella tabella. EuRoC e TUM-VI sono droni e camere a mano: non
predicono il comportamento su un esapode [S]. Un confronto in magazzino dà cuVSLAM più accurato di
ORB-SLAM3 e RTAB-Map, con 2,3 ms per frame su GPU [R].

**La robustezza alle vibrazioni.** Non esiste un benchmark indipendente che confronti i candidati su
un robot a zampe senza propriocezione: la domanda resta **irrisolta** e si chiude solo con le
registrazioni proposte più sotto. I dati parziali: nella misura su Pi 5 RTAB-Map ha mantenuto il
tracking in 12 corse su 18 e ORB-SLAM3 in 9 su 18 [R, tabella in `doc/vision.md`]; RTAB-Map ha
`Odom/ResetCountdown`, che fa ripartire l'odometria da sola dopo una perdita [V].

**RTAB-Map.** Licenza BSD, un `apt install`, esempi RealSense pronti
(`realsense_d435i_stereo.launch.py`, `..._infra`, `..._color`, `realsense_d400`) che valgono per la
D455 cambiando i topic [V]. `Odom/Strategy` elenca quindici strategie, da 0 (F2M) e 1 (F2F) fino a
10 (OpenVINS), 13 (cuVSLAM) e 14 (LIO-SAM) [V, `Parameters.h`]; quelle esterne richiedono di
ricompilare la libreria [V per VINS-Fusion, S per le altre]. L'odometria è il front end: la mappa
può girare a 1 Hz, oppure altrove. `doc/vision.md` cita la 0.23.13: la libreria è alla 0.24.2 [V];
la versione nel pacchetto apt di Jazzy non è stata controllata.

**OpenVINS.** È un filtro MSCKF, la famiglia di VIO meno costosa. Ha lo zero-velocity update (ZUPT:
quando il robot è fermo il filtro azzera la velocità stimata) e la calibrazione online di
estrinseci, offset temporale e intrinseci [V]. La guida ufficiale di calibrazione usa proprio la
camera colore della D455 con la sua IMU [V]: mono più IMU, quindi l'emettitore può restare acceso.
Tre ostacoli. Primo, Jazzy: le PR #500 (17/04/2025) e #556 (25/09/2026) sono ancora aperte, e un
utente il 23/11/2026 conferma che l'upstream non compila su Jazzy mentre il fork sì [V]. Secondo, il
Pi 4: nell'issue #435, aperta, la posa diverge con il bag EuRoC; un utente riferisce che con stereo
dal vivo e una MPU-6050 "non divergeva, almeno non in fretta" [V]. Un lavoro del 2026 (Argus)
avrebbe usato OpenVINS mono a 640x400 e 20 Hz su Pi 4 con parametri ridotti [R: l'abstract non lo
nomina]. Terzo, la GPL-3.0 [V].

**OKVIS2.** Licenza BSD, config D455, un'applicazione che legge la camera direttamente con
librealsense, build ROS 2 con riferimento a Jazzy e Ubuntu 24.04, ultimo push il 21/12/2026 [V]. È
un'ottimizzazione a keyframe con loop closure, più cara di un filtro [S].

**La GPL-3.0.** Chi distribuisce il binario deve distribuire il sorgente con le modifiche. Tenuto
come processo ROS separato che parla per topic, il resto del repository MIT non diventa GPL [S, non
è un parere legale]; un prodotto venduto con OpenVINS dentro deve comunque onorare la GPL per quel
componente. Compilare OpenVINS dentro RTAB-Map (`Odom/Strategy 10`) produce un binario unico: da
evitare se la licenza conta.

**cuVSLAM.** La licenza concede l'uso "solely on systems with NVIDIA GPUs or CPUs" e il codice
richiede CUDA [V]. Ha le modalità stereo più IMU e RGB-D più IMU, e vuole immagini sincronizzate
entro 1 ms, cosa che la coppia IR della D455 garantisce [V]. Resta riserva, in linea con la
decisione trasversale 1.

**Dove gira.** L'odometria che chiude l'anello di locomozione resta a bordo. Verso il remoto la
coppia IR a 848x480 e 30 Hz non compressa vale 24,4 MB/s, circa 195 Mbit/s; a 640x360 e 15 Hz circa
55 Mbit/s [S, calcolo]: su Wi-Fi servono compressione o Ethernet.

### B2. La VIO e il passo a scatti

**L'hardware aiuta.** I due imager IR e il sensore colore OV9782 sono tutti global shutter [V,
datasheet]: l'immagine non si deforma mentre la camera si muove. Restano il motion blur e gli urti.
L'IMU ha accelerometro a ±4 g, giroscopio a ±1000 °/s e timestamp accurato a 50 µs [V]. Un urto
oltre 4 g satura l'accelerometro; su un esapode lento è improbabile [S], ma va controllato su un
bag.

**La letteratura.** Il lavoro più vicino è Fischer e altri, IROS 2016: S-PTAM stereo assistito da
un'IMU Xsens su un esapode in terreno accidentato. Indica nello scuotimento della camera e nel
motion blur indotti dall'andatura l'ostacolo principale, e lo risolve con l'IMU che predice la posa
tra un frame e l'altro [V, testo del PDF]. Bayer e Faigl, ECMR 2019, fanno esplorare un piccolo
esapode con una T265 e una D435, con errore di circa 10 cm in laboratorio [R]; la T265 è fuori
produzione [R]. Tutti gli altri lavori (VILENS, Pronto, Cerberus, WALK-VIO, Invariant EKF, DRIFT)
fondono la cinematica delle zampe e presuppongono encoder e rilevazione del contatto, che Hexy non
ha. La fusione stretta tra visione e zampe non è quindi riusabile.

**Cosa resta senza encoder**, in ordine di costo:

1. **Esposizione corta**: autoesposizione spenta, pochi millisecondi, guadagno più alto. Il README
   di cuVSLAM indica nel blur il primo nemico e suggerisce esposizioni brevi o più fps [V]. I nomi
   dei parametri nel wrapper non sono stati verificati.
2. **Angoli comandati come odometria cinematica.** I servo sono comandati in posizione: a carico
   leggero l'angolo reale segue il comando con ritardo ed errore di cedevolezza [S]. Dalle zampe in
   appoggio secondo `gait/state` si ricava la velocità del corpo, pubblicata come
   `TwistWithCovarianceStamped` con covarianza larga. Non sostituisce la visione, ma dà scala e
   continuità quando il tracking cade. Mente quando una zampa non tocca o scivola, cioè proprio
   sulle scale.
3. **`robot_localization`**: un EKF che fonde posa visuale, IMU e velocità cinematica e pubblica
   `odom → base_link` a frequenza fissa [V per ramo e licenza]. È loosely coupled, cioè combina i
   risultati dei sensori senza entrare nei loro calcoli: non salva una VIO che diverge, copre i
   buchi.
4. **Stop-and-look.** Un esapode fermo è stabile. Una sosta di 200-300 ms prima di un passo critico
   dà immagini nitide, depth pulita e, con OpenVINS, uno ZUPT [V per lo ZUPT, S per l'uso].
5. **Sincronizzazione con l'andatura.** `GaitNode` conosce la fase a 50 Hz [V, `CLAUDE.md`]: i frame
   presi negli istanti di appoggio si possono scartare o pesare meno.
6. **Montaggio.** Con l'IMU interna un supporto smorzato non rompe la VIO, ma rende variabile la
   trasformazione tra camera e corpo che serve alla mappa di elevazione. Con un'IMU esterna sul
   corpo il supporto deve essere rigido. Rigido per cominciare [S].
7. **Sei contatti ai piedi.** Danno il contatto vero per la velocità cinematica, lo ZUPT e la
   verifica degli appoggi. È la modifica hardware che rende di più [S].

### B3. Driver, IMU sul Pi, calibrazione

**Il driver.** I repository sono migrati: `IntelRealSense/librealsense` reindirizza a
`realsenseai/librealsense` [V]. Il robot ha librealsense 2.59.1 e realsense-ros 4.59.1 (misura del
repository); le correnti sono 2.59.2 e 4.59.2, del 15/11/2026 [V]. La 4.59.2 contiene "Fix IMU
synchronization mode forwarding in motion callback" (PR #3581) [V]. ROS 1 non è più supportato [V].

**`unite_imu_method`.** Il valore 0 non unisce i topic, 1 copia l'ultimo campione dell'accelerometro
su ogni campione del giroscopio, 2 interpola linearmente l'accelerometro al timestamp del
giroscopio; il topic `imu` esce alla frequenza del giroscopio [V]. La scelta è 2. L'esempio stereo
di RTAB-Map usa 2 e annota di passare a 1 se i topic IMU smettono di essere pubblicati [V].
`hold_back_imu_for_frames` mantiene l'ordine di pubblicazione tra IMU e immagini [V].

**L'emettitore IR.** Il proiettore disegna punti infrarossi che aiutano la depth e disturbano chi
cerca feature nelle immagini IR. `depth_module.emitter_enabled` vale 0 spento, 1 laser, 2 laser
automatico, 3 LED [V]. Le tre strade:

- **Spento**: la depth diventa stereo passivo e perde punti sulle superfici uniformi, cioè muri
  bianchi e pedate lisce [R, supporto RealSense].
- **Alternato a ogni frame** (`RS2_OPTION_EMITTER_ON_OFF`) [V]: a 30 fps restano 15 Hz di IR puliti
  e 15 Hz di depth con pattern [S]. Il wrapper pubblica tutti i frame e la selezione spetta a chi li
  consuma, leggendo il topic `metadata` [V, risposta del maintainer nell'issue #1657 del 2021; non
  verificato se dopo sia stato aggiunto un filtro]. Il supporto avverte che in certe luci il pattern
  resta visibile anche nei frame "spenti" e non lo raccomanda [V].
- **Sempre acceso, odometria sul colore** (global shutter, 90°x65°) con la depth allineata. È ciò
  che il robot già trasmette, ed evita il problema. Lo stereo IR serve solo per una VIO stereo.

Non è verificato se il sensore colore abbia un filtro IR-cut, cioè se il pattern sia invisibile nel
colore.

**L'IMU sul Raspberry Pi.** Il kernel in esecuzione, `6.12.119+rpt-rpi-v8`, ha
`CONFIG_HID_SENSOR_HUB` non impostato [V, lettura locale], e il `bcm2711_defconfig` del ramo
`rpi-6.12.y` non contiene alcuna voce `HID_SENSOR` [V]. Con il backend RSUSB l'IMU arriva, ma in 22
avvii l'accelerometro ha letto 19,2 m/s² invece di 9,46 per tre volte, e accelerometro e giroscopio
si sono fermati per 2 secondi quattro volte (misura del repository). Il produttore scrive che i
problemi di accesso all'IMU sui Raspberry Pi sono noti e che non c'è una correzione perché la
piattaforma non è supportata [V, issue #14712]. Un'issue del 2022, D455 su Pi 4B con RSUSB, descrive
l'IMU che si blocca dopo qualche minuto ed è stata chiusa senza soluzione [V, #11089].

Due indizi, nessuna diagnosi. La PR #15976, unita in `development` il 17/11/2026 e **non contenuta
nella v2.59.2**, dice che i backend HID, libusb compreso, scrivevano una sensibilità fissa a ogni
apertura [V]. Un accelerometro che legge il doppio è compatibile con una scala di sensibilità
sbagliata: è un'ipotesi [S]. `doc/vision.md` riporta però che librealsense ha letto e scritto le
stesse impostazioni negli avvii buoni e in quello cattivo: i due fatti vanno messi a confronto con
il benchmark 5. L'issue #16072 avverte poi che a ogni avvio arrivano circa 128 campioni del
giroscopio della sessione precedente, che con `global_time_enabled` possono avere timestamp nel
futuro: una VIO scarterebbe tutto il resto [V, misurata su un Jetson].

Le vie d'uscita, in ordine di costo:

| Via | Cosa comporta | Stato |
|---|---|---|
| Aggiornare a 2.59.2 / 4.59.2 e ripetere i 22 avvii | ricostruire l'immagine | correzione IMU documentata, effetto sul difetto ignoto |
| Provare librealsense `development` con RSUSB | build da sorgente in un'immagine di prova | verifica l'ipotesi della sensibilità |
| Moduli `hid-sensor-hub`, `hid-sensor-iio-common`, `hid-sensor-trigger`, `hid-sensor-accel-3d`, `hid-sensor-gyro-3d` fuori albero (DKMS) | sorgente `rpi-6.12.y` allo stesso tag; header già installati, firma dei moduli non attiva [V] | fattibile sulla carta [S], **non provato**; da rifare a ogni aggiornamento del kernel |
| Camera su un PC x86 | nessun acquisto | già proposta in `doc/vision.md`: separa il difetto della camera da quello del Pi |
| Scheda x86 con Ubuntu 24.04 e kernel 6.8 | cambio di computer | configurazione dichiarata supportata [V] |
| IMU esterna | 10-30 EUR [S], driver, calibrazione camera-IMU | richiesta comunque dalla locomozione |

Un'IMU esterna perde la sincronizzazione hardware con i frame: il timestamp nasce sul computer, con
il jitter del bus [S]. Servono estrinseci camera-IMU e offset temporale. Per la VIO l'IMU interna è
preferibile quando funziona; per assetto ed equilibrio quella esterna serve comunque [S].

Un dettaglio sulla frequenza: l'accelerometro è stato misurato a 239 Hz su 250 richiesti e il
giroscopio a 187 Hz su 200 (misura del repository). Il datasheet prevede due varianti, BMI055
(accelerometro a 62,5/250 Hz) e BMI085 (100/200 Hz) [V]: questa camera sarebbe una BMI055 [S,
deduzione].

**Calibrazione camera-IMU.** Procedura proposta [S], costruita sulla guida di OpenVINS [V]:

1. `rs-imu-calibration.py`: l'accelerometro legge 9,45 m/s² invece di 9,81 (misura del repository).
   Il README parla della D435i: che scriva correttamente sulla D455 è da verificare.
2. Intrinseci ed estrinseci di fabbrica: il driver pubblica `camera_info`, i topic `extrinsics/...`,
   `accel/imu_info` e `gyro/imu_info` [V]. Per una prima VIO bastano.
3. Un bag statico dell'IMU di almeno 3 ore, poi l'Allan variance, che ricava dal segnale fermo le
   densità di rumore da dare al filtro.
4. Kalibr in Docker su una workstation x86, con un bersaglio Aprilgrid, convertendo il bag da ROS 2
   a ROS 1 (strumento `rosbags`, non verificato). Raffina estrinseci e offset temporale.
5. In OpenVINS, calibrazione online di estrinseci e offset lasciata attiva.

**Estrinseci camera-corpo.** Nessuno strumento dedicato è stato trovato. Procedura proposta [S]:

1. Valori di progetto dal supporto, presi dal rig Maya o dall'URDF, come stima iniziale.
2. Roll e pitch: robot fermo su un pavimento piano in posa nota. Il vettore gravità dell'IMU e il
   piano stimato dalla depth danno entrambi l'inclinazione della camera; il piano dà anche
   l'altezza.
3. Yaw e traslazione laterale: un AprilTag a terra, in posizione misurata rispetto al corpo.
4. Controllo incrociato: se la camera vede i piedi anteriori, la punta in appoggio deve cadere dove
   la cinematica diretta la prevede. Lo scarto misura insieme estrinseci e zeri dei servo.

Un grado di errore in pitch sposta di 17 mm in altezza un punto a 1 m [S, calcolo]: è dell'ordine
dell'alzata del piede.

### B4. Punti ciechi e scale

**La camera.** Depth in 16:9: 87° x 58°; in 4:3: 75° x 62°; colore 90° x 65°; baseline 95 mm; 116 g;
3,46 W in modalità massima, di cui 1,62 W per il proiettore [V, datasheet]. La distanza minima a cui
la depth è valida (Min-Z) dipende dalla risoluzione: 520 mm a 1280x720, **350 mm a 848x480** (il
profilo usato oggi), 320 mm a 640x480, 260 mm a 640x360, 200 mm a 480x270, 180 mm a 424x240 [V]. La
2.59.2 cita una depth migliorata da vicino e un `embedded_close_range_filter` [V]; la depth "sotto i
12 cm" della pagina prodotto vale su Jetson [R].

**La geometria.** Con la camera ad altezza h, inclinata di θ sotto l'orizzonte, un raggio a α sotto
l'orizzonte tocca il suolo a distanza r = h / sin α, con profondità z = r·cos(α − θ); il punto è
valido se z ≥ Min-Z [S]. L'altezza del corpo è ignota, quindi i casi sono ipotetici.

| h | θ | Modo depth | Primo suolo valido, in orizzontale (note) | Ricalcolo con la formula |
|---|---|---|---|---|
| 0,15 m | 30° | 848x480 (350 mm) | circa 0,40 m | circa 0,32 m |
| 0,30 m | 45° | 848x480 (350 mm) | circa 0,30 m | circa 0,20 m |
| 0,30 m | 45° | 480x270 (200 mm) | circa 0,09 m, bordo basso del FOV | circa 0,09 m |

Le prime due righe delle note non coincidono con la formula che le accompagna: l'ultima colonna è il
ricalcolo fatto scrivendo questo documento [S]. L'ordine di grandezza, tra 0,2 e 0,4 m, non cambia
la conclusione, e il valore vero si misura con il benchmark 7. Tre conseguenze [S]: abbassare la
risoluzione della depth riduce la zona cieca; alzare la camera su un piccolo montante conta più
dell'inclinazione; con zampe da 226 mm gli appoggi cadono quasi sempre nella zona cieca, quindi
vanno letti da una mappa costruita uno o due passi prima.

**Salita.** La camera inclinata vede alzate e pedate davanti; il beccheggio del corpo sposta lo
sguardo più in alto e non crea buchi [S].

**Discesa.** Dal pianerottolo, con la camera a h sopra il piano e arretrata di s dal bordo, la linea
di vista oltre lo spigolo tocca la pedata inferiore a `alzata × s / h` oltre il bordo. Con h = 0,15
m, s = 0,10 m e un'alzata ipotetica di 0,17 m sono 0,11 m: si vede solo la parte esterna della
pedata, a circa 0,38 m dalla camera, al limite del Min-Z a 848x480 [S]. È fattibile ma marginale, e
da qui nasce la richiesta di una conferma vicina. La letteratura sui quadrupedi indica gli stessi
rimedi: più camere, sensore inclinato di 35-55°, mappa con memoria [R]. Scendere all'indietro non
aiuta con una sola camera: sposta il punto cieco [S].

**Quali sensori.** Un ToF multizona VL53L5CX o VL53L8CX rivolto in basso sul fronte rileva il vuoto
e la pedata con pochi grammi e pochi euro. La D405 è la migliore per gli appoggi (Min-Z 70 mm [V])
ma porta un secondo flusso USB 3 e un secondo nodo camera su un Pi già carico. Un LiDAR 2D aiuta a
localizzarsi in piano con poca CPU, non sulle scale, dove il piano di scansione si inclina. Un LiDAR
3D darebbe un'odometria robusta a vibrazioni e luce, ma con 230-245 g e 4-10 W [R] va deciso solo
dopo aver pesato il robot. Dietro il corpo nessuna delle opzioni economiche guarda: la memoria della
mappa copre ciò che il robot ha già attraversato, non ciò che cambia dopo [S].

## Raccomandazione

### B1. Odometria

1. **Base**: odometria visuale di RTAB-Map in RGB-D sul colore con la depth allineata, emettitore
   acceso, a bordo. Sul Pi 4 a risoluzione e frequenza ridotte, da fissare con il benchmark 2. La
   mappa di RTAB-Map a 1 Hz oppure sul remoto.
2. **VIO, dopo**: su registrazioni, in un container separato. Se un uso commerciale è possibile,
   prima OKVIS2; altrimenti prima OpenVINS, come processo separato e mai compilato dentro RTAB-Map.
3. **Riserva**: cuVSLAM sul container remoto con GPU NVIDIA, fuori dal percorso principale.

Per scheda di bordo. **Pi 4**: solo il punto 1; la VIO soltanto se il bag la dimostra sostenibile.
**x86 con Ubuntu 24.04 e kernel 6.8** (mini PC N100/N150, o un LattePanda già posseduto): l'IMU
interna con ogni probabilità funziona [S] e tutte le opzioni su CPU diventano praticabili [S].
**Jetson Orin Nano Super**: in più cuVSLAM a bordo [V per il requisito], con il vincolo di licenza.

### B2. Movimento a scatti

Supporto camera rigido; esposizione manuale corta; `robot_localization` che fonde odometria visuale,
IMU del corpo e velocità dagli angoli comandati a bassa fiducia; soste di 200-300 ms prima dei passi
critici; sei contatti ai piedi. L'area della locomozione deve pubblicare gli angoli comandati come
`JointState` con timestamp a frequenza fissa, insieme alla fase dell'andatura: vedi
[04-locomozione.md](04-locomozione.md). Riserva: pesare o scartare i frame secondo la fase del
passo.

### B3. Driver, IMU, calibrazione

1. Aggiornare a librealsense 2.59.2 e realsense-ros 4.59.2, con `unite_imu_method:=2`, e ripetere i
   22 avvii.
2. Montare un'IMU esterna rigida col corpo, letta dal microcontrollore di basso livello (decisione
   trasversale 4). Tra i chip delle note: BNO085/086 se conta l'orientamento già fuso, ICM-42688 se
   conta il dato grezzo per una VIO.
3. Non usare l'IMU della D455 sul Pi per SLAM o equilibrio finché i due difetti non spariscono.
   Riserva, solo come esperimento su una SD di prova: i moduli HID fuori albero.
4. Calibrazione: `rs-imu-calibration.py`, valori di fabbrica e calibrazione online per cominciare;
   Kalibr in Docker su una workstation quando la VIO è scelta. Estrinseci camera-corpo con la
   procedura a quattro passi.

### B4. Punti ciechi e configurazione minima per le scale

1. **Livello 0, nessun acquisto, per salire**: D455 rigida, inclinata di 30-45°, alta e avanzata;
   mappa di elevazione robot-centrica con memoria (vedi
   [03-terreno-navigazione.md](03-terreno-navigazione.md)); prova dei profili depth a bassa
   risoluzione.
2. **Livello 1, minimo per scendere**: sei contatti ai piedi, un VL53L8CX frontale rivolto in basso
   e in avanti, un'IMU sul corpo.
3. **Livello 2, se il livello 1 non basta**: una D405 rivolta in basso, oppure un servo di tilt.
4. LiDAR 2D solo se la localizzazione visuale in piano si rivela fragile; LiDAR 3D solo dopo aver
   pesato il robot.

La fattibilità meccanica delle scale viene prima della percezione: secondo la decisione trasversale
8 una scala domestica è quasi certamente fuori portata con questi servo.

## Rischi e incognite

### Conflitti con le decisioni trasversali

- **Inclinazione della camera** (conflitto aperto, decisione 6). Questo documento raccomanda 30-45°
  verso il basso per la mappa di elevazione e la discesa; SLAM e riconoscimento delle scale la
  vogliono più orizzontale. Le note non lo risolvono. Verifica: il bag di riferimento registrato a
  due inclinazioni, confrontando tenuta dell'odometria e zona cieca; il servo di tilt è l'uscita
  hardware.
- **Contatti e IMU**: le note li collegano al GPIO del Pi, la decisione 4 li assegna al
  microcontrollore. Vale la decisione 4.
- **LattePanda**: le note lo indicano come via d'uscita per l'IMU; la decisione 3 dice di non
  comprarlo. L'argomento delle note vale per qualunque x86 con Ubuntu 24.04 e kernel 6.8.
- **Acquisto suggerito in `doc/vision.md`** (Pi 5 con AI HAT+): superato dalla decisione 3, e un Pi
  5 non risolve l'IMU, perché il produttore non supporta alcun Raspberry Pi [V].

### B1. Odometria

- Costo reale di RTAB-Map, OpenVINS e OKVIS2 sul Pi 4: ignoto. Benchmark 1 e 2.
- OpenVINS e OKVIS2 compilano su arm64 con Jazzy? Solo provandolo in un container separato.
- La versione di RTAB-Map nel pacchetto apt di Jazzy non è stata controllata: `apt-cache policy
  ros-jazzy-rtabmap`.
- La licenza di cuVSLAM lega a hardware NVIDIA; "OpenVIO" e OKVIS2-X non sono stati esaminati a
  fondo.

### B2. Movimento a scatti

- Quanto degrada l'odometria camminando: benchmark 3.
- Se l'accelerometro satura a ±4 g: benchmark 4.
- Accuratezza dell'odometria da angoli comandati: sconosciuta, benchmark 3. Dipende da segni e zeri
  dei 18 giunti, non ancora misurati.
- Nessun lavoro pubblicato copre questo caso: il rischio che la VIO non regga il passo è reale.

### B3. Driver, IMU, calibrazione

- Il valore doppio dipende dalla sensibilità? Benchmark 5, leggendo l'opzione di sensibilità
  dell'accelerometro in un avvio buono e in uno cattivo.
- I moduli HID si compilano e si caricano? Benchmark 6. Legano il robot a una versione del kernel.
- Il kernel `raspi` di Ubuntu ha `CONFIG_HID_SENSOR_HUB`? Non verificato.
- `rs-imu-calibration.py` scrive correttamente sulla D455? Non verificato.
- Nomi dei parametri di esposizione e di `emitter_on_off` nel wrapper 4.59.x: da leggere con `ros2
  param list`.
- Kalibr non gira su Jazzy; il port ROS 2 è di un singolo autore.

### B4. Punti ciechi

- Zona cieca reale e qualità della depth a bassa risoluzione sugli spigoli: benchmark 7, poi lo
  stesso con un gradino vero.
- Prezzi, pesi e consumi di LiDAR, D405, D421, OAK-D Lite, Arducam ToF e VL53L8CX vengono quasi
  tutti da rivenditori o riassunti [R]: da rileggere sul datasheet prima di un acquisto.
- La mappa con memoria chiede all'odometria una deriva di pochi centimetri sul mezzo metro [S]: non
  dimostrata.

### Benchmark proposti

Da eseguire dal proprietario. I topic `/d455/...` sono quelli di `doc/vision.md`; i nomi di IR e IMU
vanno confermati con `ros2 topic list`.

1. **Bag di riferimento**, 60 s per scenario: fermo; marcia sul posto; 2 m in linea retta misurati
   col metro; anello chiuso. Prima con l'emettitore acceso, poi spento per l'IR.

   ```sh
   ros2 bag record -s mcap -o walk_straight \
     /d455/color/image_raw /d455/color/camera_info \
     /d455/aligned_depth_to_color/image_raw /d455/aligned_depth_to_color/camera_info \
     /d455/infra1/image_rect_raw /d455/infra1/camera_info \
     /d455/infra2/image_rect_raw /d455/infra2/camera_info \
     /d455/imu /joint_command /gait/state /tf_static
   ```

2. **Costo dell'odometria RTAB-Map sul Pi 4**, riproducendo il bag. Ripetere con `stereo_odometry`
   sulla coppia IR e con `--Odom/Strategy 1` (F2F) contro 0 (F2M).

   ```sh
   ros2 run rtabmap_odom rgbd_odometry --ros-args -p frame_id:=d455_link \
     -r rgb/image:=/d455/color/image_raw -r rgb/camera_info:=/d455/color/camera_info \
     -r depth/image:=/d455/aligned_depth_to_color/image_raw &
   ros2 bag play walk_straight --clock
   pidstat -u -p "$(pgrep -f rgbd_odometry)" 1 60
   ros2 topic hz /odom
   ```

3. **Effetto dell'andatura**: errore di posa finale nei quattro scenari. Fermo e marcia sul posto
   devono dare spostamento nullo: la differenza isola vibrazioni e blur. Sui 2 m, confronto tra
   odometria visuale, odometria da angoli comandati e metro.
4. **Saturazione dell'accelerometro**: massimo di |a| nel bag contro 39,2 m/s².

   ```sh
   ros2 topic echo /d455/imu --field linear_acceleration --csv > accel.csv
   ```

5. **IMU dopo l'aggiornamento**: immagine con 2.59.2 / 4.59.2, i 22 avvii di `doc/vision.md`
   contando valore doppio e pause; poi lo stesso con il ramo `development` di librealsense.
6. **Moduli HID fuori albero**, su una SD di prova [S, comando non verificato]:

   ```sh
   git clone --depth 1 --branch rpi-6.12.y https://github.com/raspberrypi/linux
   # allineare il tag a `uname -r`, poi compilare contro gli header installati
   make -C /lib/modules/$(uname -r)/build M=$PWD/linux/drivers/hid CONFIG_HID_SENSOR_HUB=m modules
   ```

   Riuscito se compaiono i dispositivi IIO `accel_3d` e `gyro_3d` in `/sys/bus/iio/devices/` e il
   nodo non scrive più "No HID info provided".
7. **Zona cieca**: robot fermo su un pavimento piano con un metro a terra; prima distanza a cui la
   depth è valida, a 848x480, 640x360 e 424x240, per due inclinazioni.

### Dati del proprietario che servono a questo documento

- **Scheda di bordo** (Pi 4, x86 già posseduto, acquisto): decide IMU interna o esterna e se una VIO
  a bordo è realistica.
- **GPU remota e tipo di Wi-Fi**: decidono se cuVSLAM o RTAB-Map remoti sono praticabili.
- **Uso commerciale**: decide tra OpenVINS e OKVIS2.
- **Dimensioni del corpo**: fissano h e s, quindi tutta la geometria della zona cieca.
- **Alzata e pedata dei gradini**: fissano quanto si vede in discesa e quanto ruota la camera.
- **Massa e batteria**: decidono se un LiDAR 3D è ammissibile.

## Fonti

| URL | Consultata | Tipo | Cosa ne è stato ricavato |
|---|---|---|---|
| `doc/vision.md` (repository) | 25/12/2026 | misure del repository, del 24/12/2026 | frequenze, carico del nodo camera, difetti dell'IMU in 22 avvii, versioni installate, corse con tracking su Pi 5 |
| `/boot/config-6.12.119+rpt-rpi-v8` (file locale) | 25/12/2026 | file locale | configurazione del kernel in esecuzione |
| https://dev.realsenseai.com/download/42003/ | 25/12/2026 | datasheet ufficiale D400, doc. 337029 | Min-Z, FOV, shutter, OV9782, IMU BMI055/BMI085, peso, potenza |
| https://www.realsenseai.com/products/real-sense-depth-camera-d455/ | 25/12/2026 | pagina prodotto, via riassunto | depth ravvicinata su Jetson [R] |
| https://github.com/realsenseai/librealsense | 25/12/2026 | repository ufficiale | release v2.59.2, piattaforme, opzioni dell'emettitore, metadati, `rs-imu-calibration` |
| https://github.com/realsenseai/realsense-ros | 25/12/2026 | repository ufficiale | release 4.59.2, distro, `unite_imu_method`, `emitter_enabled`, correzione IMU |
| https://github.com/realsenseai/librealsense/issues/14712 | 25/12/2026 | issue ufficiale | IMU su Raspberry Pi: problema noto, nessuna correzione |
| https://github.com/realsenseai/librealsense/issues/11089 | 25/12/2026 | issue ufficiale | D455 su Pi 4B con RSUSB: l'IMU si blocca |
| https://github.com/realsenseai/librealsense/pull/15976 | 25/12/2026 | PR ufficiale | sensibilità IMU riscritta a ogni apertura, non in una release |
| https://github.com/realsenseai/librealsense/issues/16072 | 25/12/2026 | issue ufficiale | campioni gyro vecchi all'avvio, timestamp nel futuro |
| https://github.com/realsenseai/realsense-ros/issues/1657 | 25/12/2026 | issue ufficiale | emettitore alternato: tutti i frame pubblicati, selezione via metadati |
| https://github.com/raspberrypi/linux | 25/12/2026 | repository ufficiale | `bcm2711_defconfig` di `rpi-6.12.y` senza voci `HID_SENSOR` |
| https://github.com/introlab/rtabmap | 25/12/2026 | repository ufficiale | strategie di odometria, licenza BSD, release 0.24.2 |
| https://github.com/introlab/rtabmap_ros | 25/12/2026 | repository ufficiale | esempi RealSense, emettitore spento, nota su `unite_imu_method` |
| https://github.com/rpng/open_vins | 25/12/2026 | repository ufficiale | GPL-3.0, config D455, guida di calibrazione, issue #435, PR #500 e #556 |
| https://github.com/ethz-mrl/okvis2 | 25/12/2026 | repository ufficiale | licenza BSD, config D455, ROS 2 |
| https://github.com/ethz-mrl/OKVIS2-X | 25/12/2026 | repository ufficiale | data, licenza, sensori aggiuntivi |
| https://github.com/nvidia-isaac/cuVSLAM | 25/12/2026 | repository ufficiale | modalità, requisito CUDA, licenza limitata a NVIDIA, consiglio sull'esposizione |
| https://github.com/NVIDIA-ISAAC-ROS/isaac_ros_visual_slam | 25/12/2026 | repository ufficiale | wrapper ROS 2, Apache-2.0 |
| https://github.com/zinuok/VINS-Fusion-ROS2 | 25/12/2026 | repository | Foxy, Ubuntu 20.04 |
| https://github.com/HKUST-Aerial-Robotics/VINS-Fusion | 25/12/2026 | metadati del repository | data, licenza |
| https://github.com/UZ-SLAMLab/ORB_SLAM3 | 25/12/2026 | metadati del repository | data, licenza |
| https://github.com/MIT-SPARK/Kimera-VIO | 25/12/2026 | metadati del repository | data, licenza, stato del wrapper ROS 2 |
| https://github.com/VladyslavUsenko/basalt | 25/12/2026 | metadati del repository | data, licenza |
| https://github.com/SpectacularAI/HybVIO | 25/12/2026 | metadati del repository | data, licenza |
| https://github.com/lukasvst/dm-vio | 25/12/2026 | metadati del repository | data, licenza |
| https://github.com/uzh-rpg/rpg_svo_pro_open | 25/12/2026 | metadati del repository | data, licenza |
| https://github.com/ethz-asl/rovio | 25/12/2026 | metadati del repository | data |
| https://github.com/KumarRobotics/msckf_vio | 25/12/2026 | metadati del repository | data |
| https://github.com/sair-lab/AirSLAM | 25/12/2026 | metadati del repository | data, licenza |
| https://github.com/MAC-VO/MAC-VO | 25/12/2026 | metadati del repository | data, licenza |
| https://github.com/princeton-vl/DPVO | 25/12/2026 | metadati del repository | data, licenza |
| https://github.com/princeton-vl/DROID-SLAM | 25/12/2026 | metadati del repository | data, licenza |
| https://github.com/stella-cv/stella_vslam | 25/12/2026 | metadati del repository | data |
| https://github.com/rpng/MINS | 25/12/2026 | metadati del repository | data, licenza |
| https://arxiv.org/abs/2611.16472 | 25/12/2026 | paper, abstract | RTAB-Map e ORB-SLAM3 su Pi 5: tempi per frame |
| https://arxiv.org/pdf/2106.11857 | 25/12/2026 | paper, PDF | EuRoC di più sistemi; 49 ms per frame stereo su Pi 4 |
| https://arxiv.org/abs/2611.35124 | 25/12/2026 | paper, abstract | Argus: VIO su Raspberry Pi; l'abstract non nomina OpenVINS |
| https://arxiv.org/html/2603.16240 | 25/12/2026 | paper, via riassunto | confronto cuVSLAM, ORB-SLAM3, RTAB-Map [R] |
| https://comrob.fel.cvut.cz/papers/iros16sptam.pdf | 25/12/2026 | paper IROS 2016, PDF | S-PTAM con IMU su esapode; scuotimento e blur |
| https://ieeexplore.ieee.org/document/8870968 | 25/12/2026 | paper ECMR 2019, via riassunto | esapode con T265 e D435 [R] |
| https://arxiv.org/pdf/2111.15164 | 25/12/2026 | paper, via riassunto | WALK-VIO o VILENS: dipendenza da encoder [R] |
| https://arxiv.org/pdf/2107.07243 | 25/12/2026 | paper, via riassunto | WALK-VIO o VILENS: dipendenza da encoder [R] |
| https://github.com/ori-drs/pronto | 25/12/2026 | repository | LGPL-2.1, Humble, stati dei giunti |
| https://github.com/UMich-CURLY/drift | 25/12/2026 | repository | BSD-3, encoder e contatti |
| https://github.com/RossHartley/invariant-ekf | 25/12/2026 | repository | BSD-3, fermo al 2019 |
| https://github.com/ShuoYangRobotics/Cerberus | 25/12/2026 | repository | GPL-3.0, fermo al 2023 |
| https://github.com/cra-ros-pkg/robot_localization | 25/12/2026 | repository ufficiale | ramo `jazzy-devel`, BSD, data |
| https://github.com/ethz-asl/kalibr | 25/12/2026 | repository | solo ROS 1, Docker ufficiale |
| https://github.com/yuhang0131/kalibr_ros2 | 25/12/2026 | repository | port a Humble |
| https://github.com/ori-drs/allan_variance_ros | 25/12/2026 | repository | ROS 1, BSD-3 |
| https://github.com/CruxDevStuff/allan_ros2 | 25/12/2026 | repository | ROS 2, BSD-3 |
| https://github.com/bnbhat/bno08x_ros2_driver | 25/12/2026 | repository | driver BNO08x |
| https://github.com/ctu-mrs/mrs_icm_imu_driver | 25/12/2026 | repository | driver ICM-42688 |
| https://github.com/flynneva/bno055 | 25/12/2026 | repository | driver BNO055 |
| https://github.com/adityakamath/tof_imager_ros | 25/12/2026 | repository | driver VL53L5CX/L8CX |
| https://www.st.com/resource/en/datasheet/vl53l8cx.pdf | 25/12/2026 | datasheet, via riassunto | 8x8, 65°, 4 m, 15 Hz [R] |
| https://www.realsenseai.com/products/stereo-depth-camera-module-d421/ | 25/12/2026 | pagina prodotto | FOV e dimensioni della D421 |
| https://www.slamtec.com/en/C1 | 25/12/2026 | pagina prodotto | RPLIDAR C1: 12 m, 5000 campioni/s, zona cieca 0,05 m |
| https://github.com/Myzhar/ldrobot-lidar-ros2 | 25/12/2026 | repository | driver LD19, Apache-2.0 |
| https://github.com/ldrobotSensorTeam/ldlidar_stl_ros2 | 25/12/2026 | repository | driver ufficiale fermo al 01/02/2024 |
| https://github.com/Slamtec/sllidar_ros2 | 25/12/2026 | repository | driver RPLIDAR, BSD-2 |
| https://github.com/Livox-SDK/livox_ros_driver2 | 25/12/2026 | repository | driver Livox, data |
| https://github.com/hku-mars/FAST_LIO | 25/12/2026 | repository | licenza GPL-2.0 |
| https://github.com/unitreerobotics/unilidar_sdk2 | 25/12/2026 | repository | BSD-3, fermo al 10/03/2025 |
| https://github.com/luxonis/depthai-ros | 25/12/2026 | repository | MIT, data |
| https://github.com/ArduCAM/Arducam_tof_camera | 25/12/2026 | repository | nessuna licenza |
| https://unitree.com/L2/ | 25/12/2026 | produttore, via riassunto | prezzo, peso, consumo [R] |
| https://dronexl.co/2026/09/21/livox-mid-360l-lidar-half-point-rate-robots/ | 25/12/2026 | stampa, via riassunto | prezzo, peso, consumo del Mid-360L [R] |
| https://waveshare.com/wiki/DTOF_LIDAR_LD19 | 25/12/2026 | rivenditore, via riassunto | peso e consumo dell'LD19 [R] |
| https://www.arducam.com/time-of-flight-camera-raspberry-pi/ | 25/12/2026 | produttore, via riassunto | risoluzione, portata, prezzo [R] |
| https://patents.google.com/patent/US20240053761A1/en | 25/12/2026 | brevetto, via riassunto | punti ciechi in discesa e rimedi [R] |
| https://arxiv.org/pdf/2606.25765 | 25/12/2026 | paper, via riassunto | punti ciechi in discesa e rimedi [R] |
