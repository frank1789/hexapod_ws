# Area B — Percezione e localizzazione con la RealSense D455

Note di ricerca, consultazione del 25 dicembre 2026. Legenda: **[V]** verificato oggi sulla fonte
primaria, **[R]** riportato da terzi o da un riassunto di ricerca non riletto sulla fonte, **[S]** stima
o ragionamento mio. Nessun benchmark eseguito, nulla installato, camera e container non toccati.
Le uniche letture locali sono `/boot/config-6.12.119+rpt-rpi-v8` e l'elenco dei pacchetti `linux-headers`.

## Ipotesi preliminari risultate false, imprecise o superate

| Ipotesi di partenza | Esito |
|---|---|
| Min-Z della D455 "0,4-0,6 m secondo la risoluzione" | **Imprecisa.** Datasheet: 520 mm a 1280x720, **350 mm a 848x480** (il profilo usato oggi), 320 mm a 640x480, 260 mm a 640x360, 200 mm a 480x270, 180 mm a 424x240 [V] |
| "Verifica quali sensori sono global shutter" | **Tutti e tre**: i due imager IR e l'RGB (OV9782) [V] |
| FOV circa 87°x58° | Confermato per i formati 16:9; in 4:3 (640x480) la depth scende a 75°x62°. RGB 90°x65° [V] |
| cuVSLAM "utilizzabile anche fuori da Isaac" | Vero come libreria autonoma (C++/Python, repo `nvidia-isaac/cuVSLAM`), ma **solo su hardware NVIDIA**: lo impongono sia CUDA sia la licenza [V] |
| Repository migrati a `realsenseai` | Confermato: `IntelRealSense/librealsense` reindirizza a `realsenseai/librealsense` [V] |
| `doc/vision.md`: RTAB-Map 0.23.13 | Superato: ultima release della libreria **0.24.2** del 25/10/2026 [V]; la versione nel pacchetto apt di Jazzy non è stata controllata |
| `doc/vision.md`: librealsense 2.59.1 è la corrente | Superato: **2.59.2 / realsense-ros 4.59.2** del 15/11/2026, con una correzione sull'IMU [V] |
| "IMU a 200 Hz" senza altro | L'accelerometro di questa camera lavora a 250 Hz nominali (misurati 239): è la variante **BMI055**, non la BMI085 (100/200 Hz) [V datasheet + misura in `doc/vision.md`; l'abbinamento è una mia deduzione, S] |
| MPU-6050 "sconsigliata?" | Non verificato su fonte primaria. Unico dato: un utente dichiara di aver fatto girare OpenVINS stereo su Pi 4 proprio con una MPU-6050 [V, aneddoto] |

---

## B1 — Odometria visuale o visual-inerziale su sola CPU

### Conclusione provvisoria

Non esiste, tra le fonti trovate, **nessuna misura di una VIO stereo con D455 su Pi 4**: ogni scelta va
confermata su registrazioni del robot che cammina. Con l'IMU oggi inaffidabile sul Pi, il primo passo
realistico è l'odometria **solo visuale di RTAB-Map** (BSD, pacchetto apt per Jazzy): RGB-D sul sensore
colore global shutter con l'emettitore acceso, oppure stereo sulla coppia IR con l'emettitore spento.
Per la VIO i due candidati da provare sono **OpenVINS** (il più leggero e documentato, config D455
pronta, ma GPL-3.0 e non compila su Jazzy senza una PR non integrata) e **OKVIS2** (licenza BSD, config
D455, ROS 2 Jazzy, attivo a dicembre 2026, costo CPU su ARM ignoto). cuVSLAM è utilizzabile solo sul
container remoto con GPU NVIDIA.

### Candidati

Date dell'ultimo push e licenze lette oggi con `gh api repos/...` [V]. "Req." = requisiti di calcolo.

| Candidato | Ultimo push / release | Licenza | ROS 2 | Sensori D455 | Req. | Maturità e motivo |
|---|---|---|---|---|---|---|
| **RTAB-Map** odometria F2M/F2F (`introlab/rtabmap`, `rtabmap_ros`) | 22/12/2026; rel. 0.24.2 (25/10/2026) | BSD-3 | sì, ramo `ros2`, apt Jazzy | RGB-D, stereo IR, IMU solo come aiuto di gravità | CPU, x86 e ARM | Alta. **Scelta di base**: licenza pulita, un `apt install`, esempi RealSense |
| **OpenVINS** (`rpng/open_vins`) | 30/11/2025; rel. v2.7 (20/06/2023) | **GPL-3.0** | sì, ma Jazzy solo con PR aperte #500 e #556 | mono/stereo + IMU; cartella `config/rs_d455` | CPU, filtro MSCKF leggero | Alta ma in rallentamento. **Candidato VIO n. 1 sul piano tecnico** |
| **OKVIS2** (`ethz-mrl/okvis2`) | 21/12/2026 | BSD (testo a 3 clausole) | sì (`BUILD_ROS2=ON`, README cita Jazzy) | stereo + IMU; `config/realsense_D455.yaml` | CPU; costo su ARM non trovato | Media-alta. **Candidato VIO n. 1 sul piano della licenza** |
| OKVIS2-X (`ethz-mrl/OKVIS2-X`) | 23/12/2026 | BSD | sì | come sopra + depth/LiDAR/GNSS | reti opzionali con LibTorch (`USE_NN=OFF` le toglie) | Recente (2025). Interessante per la depth, più pesante |
| Basalt (`VladyslavUsenko/basalt`, mirror) | 22/03/2026 | BSD-3 | solo wrapper di terzi, piccoli (`berndpfrommer/basalt_ros2` 2023, altri <5 stelle) | stereo + IMU | CPU | Algoritmo forte (vedi tabella EuRoC), integrazione ROS 2 da fare in proprio |
| Kimera-VIO (`MIT-SPARK/Kimera-VIO`) | 06/08/2026 | BSD-2 | wrapper ufficiale `Kimera-VIO-ROS2` fermo al 07/05/2020 | stereo + IMU | CPU, pesante [R] | Scartato per ora: ROS 2 non mantenuto |
| VINS-Fusion (`HKUST-Aerial-Robotics/VINS-Fusion`) | 23/05/2024 | GPL-3.0 | fork `zinuok/VINS-Fusion-ROS2` (15/04/2026): README dichiara Ubuntu 20.04, **Foxy**, D435i | stereo + IMU | CPU (ottimizzazione Ceres, più cara di un filtro) | Scartato come prima scelta: GPL, upstream fermo, fork su distro EOL |
| ORB-SLAM3 (`UZ-SLAMLab/ORB_SLAM3`) | 24/07/2024 | GPL-3.0 | solo wrapper di terzi (`zang09/ORB_SLAM3_ROS2` senza licenza, 07/2024; molti cloni a 0 stelle) | RGB-D, stereo, ± IMU | CPU; 26-62 ms/frame su Pi 5 [V abstract] | Scartato: GPL, upstream fermo, perde spesso il tracking nelle misure indipendenti |
| cuVSLAM (`nvidia-isaac/cuVSLAM`, ex `NVlabs/PyCuVSLAM`) | 23/12/2026; rel. v17.0.1 (13/10/2026) | NVIDIA Community License | `isaac_ros_visual_slam` (Apache-2.0, 22/12/2026) | stereo, stereo+IMU, RGB-D+IMU; esempi RealSense | **CUDA obbligatorio**: x86_64 con GPU NVIDIA, Jetson Orin/Thor | Alta. Solo sul container remoto o su un Jetson |
| DM-VIO (`lukasvst/dm-vio`) | 27/10/2024 | GPL-3.0 | no [R] | mono + IMU [R] | CPU | Scartato: fermo, GPL, non usa lo stereo |
| SVO Pro (`uzh-rpg/rpg_svo_pro_open`) | 19/01/2024 | GPL-3.0 | no (ROS 1) [R] | mono/stereo + IMU | CPU | Scartato: fermo, GPL, ROS 1 |
| ROVIO (`ethz-asl/rovio`) | 03/09/2026 | BSD [R; SPDX non rilevato] | ROS 1 [R] | mono + IMU | CPU | Scartato: non usa lo stereo, ROS 1 |
| MSCKF-VIO (`KumarRobotics/msckf_vio`) | 22/11/2023 | licenza Penn, non standard [R] | ROS 1 [R] | stereo + IMU | CPU | Scartato: fermo, licenza da leggere |
| HybVIO (`SpectacularAI/HybVIO`) | 05/05/2022 | GPL-3.0 | no | mono/stereo + IMU | CPU; **49 ms/frame stereo su Pi 4** [V] | Scartato come software (fermo), utile come misura di riferimento |
| AirSLAM / AirVO (`sair-lab/AirSLAM`; AirVO reindirizza lì) | 18/12/2026 | GPL-3.0 | ROS 1 [R] | stereo (+IMU) | GPU NVIDIA/TensorRT [R] | Scartato a bordo |
| MAC-VO (`MAC-VO/MAC-VO`) | 13/12/2026 | MIT | — | stereo | GPU [R] | Solo remoto; non approfondito |
| DPVO / DROID-SLAM (`princeton-vl/*`) | 20/09/2026 / 05/05/2025 | MIT / BSD-3 | no | mono/stereo/RGB-D | GPU CUDA [R] | Solo remoto; non pensati per il tempo reale su robot |
| stella_vslam (`stella-cv/stella_vslam`) | 26/08/2026 | BSD-2 [R; SPDX non rilevato] | wrapper proprio [R] | mono/stereo/RGB-D, **senza IMU** [R] | CPU | Alternativa BSD a ORB-SLAM; non approfondita |
| MINS (`rpng/MINS`) | 25/11/2026 | GPL-3.0 | — | multi-sensore (camera, IMU, ruote, LiDAR, GPS) | CPU | Non approfondito |
| "OpenVIO" (arXiv 2610.41671, ottobre 2026) | — | — | — | — | — | Emerso nella ricerca, **non esaminato** |

### Analisi dei migliori

**RTAB-Map (odometria visuale).**
- `Odom/Strategy` elenca oggi: 0 F2M, 1 F2F, 2 Fovis, 3 viso2, 4 DVO, 5 ORB_SLAM, 6 OKVIS, 7 LOAM,
  8 MSCKF_VIO, 9 VINS-Fusion, 10 OpenVINS, 11 FLOAM, 12 Open3D, **13 cuVSLAM**, 14 LIO-SAM [V,
  `corelib/include/rtabmap/core/Parameters.h`]. Le strategie esterne richiedono di ricompilare la
  libreria (`-DWITH_VINS_FUSION=ON` e simili): il pacchetto apt offre solo quelle interne [V per
  VINS-Fusion nel commento del launch di esempio; S per le altre].
- Esempi ROS 2 pronti: `realsense_d435i_stereo.launch.py`, `..._infra`, `..._color`, `realsense_d400`
  [V]. Valgono per la D455 cambiando i topic. L'esempio stereo spegne l'emettitore con
  `'depth_module.emitter_enabled': 0` e usa `unite_imu_method` 2, con la nota "usa 1 se i topic IMU
  smettono di essere pubblicati" [V].
- Costo: su **Pi 5**, RGB-D 640x480, front end 38-74 ms per frame, pipeline intera 150-462 ms con
  RTAB-Map forzato a elaborare ogni frame [V, abstract di arXiv 2611.16472]. Il Pi 4 è più lento: non
  misurato. L'odometria è il front end; la mappa può girare a 1 Hz o altrove.
- `Odom/ResetCountdown` permette la ripartenza automatica dopo una perdita di tracking [V]: utile su
  un robot che scuote la camera.

**OpenVINS.**
- Filtro MSCKF: tra le VIO è la famiglia meno costosa. Ha zero-velocity update (ZUPT), calibrazione
  online di estrinseci camera-IMU, offset temporale e intrinseci [V, parametri `OdomOpenVINS/*` in
  RTAB-Map e pagine `update-zerovelocity.dox`, `gs-calibration.dox`].
- La guida di calibrazione ufficiale usa proprio "the Intel Realsense D455 **color camera** and
  internal IMU" [V]: mono colore + IMU, quindi l'emettitore può restare acceso.
- Jazzy: PR #500 (17/04/2025) e #556 (25/09/2026) ancora aperte; un utente il 23/11/2026 conferma che
  l'upstream non compila su Jazzy e il fork sì [V]. Ultima release 2023: manutenzione rallentata.
- Pi 4: issue #435 (aperta) — con il bag EuRoC la posa diverge; un utente riferisce che con stereo dal
  vivo e MPU-6050 "non divergeva, almeno non in fretta"; l'autore sospetta la lettura del bag dal disco
  [V]. Nessun numero di CPU. Un lavoro del 2026 (Argus, arXiv 2611.35124) avrebbe usato OpenVINS mono
  640x400 a 20 Hz su Pi 4 dopo aver ridotto i parametri [R: lo dice il riassunto della ricerca, non
  l'abstract che ho letto].
- Licenza GPL-3.0 [V]: vedi "Controindicazioni".

**OKVIS2.**
- Licenza BSD, `config/realsense_D455.yaml`, app `okvis_app_realsense` che legge la camera direttamente
  con librealsense, build ROS 2 opzionale con riferimento a Jazzy / Ubuntu 24.04, ultimo push 21/12/2026
  [V]. È ottimizzazione a keyframe con loop closure, più cara di un filtro [S]. Nessun dato su ARM.

**cuVSLAM (solo remoto).**
- Licenza: "Works are commercially usable", ma l'uso è concesso "solely on systems with NVIDIA GPUs or
  CPUs" [V, file LICENSE]. Wheel per x86_64 (Ubuntu ≥ 22.04, CUDA 12/13) e Jetson [V, README].
- Modalità `Inertial` (stereo + IMU) e `Multisensor` (RGB-D + IMU) [V]. Richiede immagini sincronizzate
  entro 1 ms [V]: la coppia IR della D455 lo è.
- Un confronto indipendente in magazzino (arXiv 2603.16240) lo dà più accurato di ORB-SLAM3 e RTAB-Map
  con 2,3 ms per frame su GPU [R].

### Accuratezza da fonti terze

EuRoC, RMSE ATE medio in metri, dalla tabella 2 di HybVIO (arXiv 2106.11857) [V sul PDF; l'attribuzione
delle righe a "online" o "post-processed" va ricontrollata, l'estrazione del testo confonde i gruppi]:

| Sistema (stereo + IMU) | Media EuRoC |
|---|---:|
| ORB-SLAM3 | 0,036 |
| HybVIO, SLAM post-processed | 0,041 |
| BASALT | 0,051 |
| Kimera | 0,12 |
| VINS-Fusion | 0,14 |
| OKVIS (la versione del 2015, non OKVIS2) | 0,23 |

HybVIO "Fast VIO" stereo: 0,12 m di errore medio a 8,3 ms per frame su Ryzen 9 e **49 ms per frame su
Raspberry Pi 4** (EuRoC, 752x480 a 20 Hz) [V]. È l'unico numero di VIO stereo su Cortex-A72 che ho
trovato, e dice che 20 Hz su Pi 4 sono al limite anche per un filtro ottimizzato. OpenVINS e OKVIS2 non
sono in quella tabella. EuRoC e TUM-VI sono droni e camere a mano: **non predicono il comportamento su
un esapode**.

### Controindicazioni e limiti noti

- **GPL-3.0** (OpenVINS, VINS-Fusion, ORB-SLAM3, DM-VIO, SVO Pro, AirSLAM, HybVIO, MINS): chi
  distribuisce il binario deve distribuire il sorgente con le modifiche. Tenuto come processo ROS
  separato che parla per topic, il resto del repository MIT non diventa per questo GPL [S, non è un
  parere legale]; ma un prodotto venduto con OpenVINS dentro deve onorare la GPL per quel componente.
  Compilare OpenVINS dentro RTAB-Map (`Odom/Strategy 10`) produce invece un binario unico: da evitare
  se la licenza conta.
- Il Pi 4 esegue già camera (39-61 % di un core) e, se attivata, detection (0,8 core) [V,
  `doc/vision.md`]: restano circa due core.
- Nessuna VIO ha un'IMU affidabile su questo Pi oggi (vedi B3).

### Dipendenze dai dati mancanti

- **Scheda di bordo.** Pi 4: odometria visuale RTAB-Map a risoluzione e frequenza ridotte, VIO solo se
  la prova su bag lo permette. LattePanda (x86): l'IMU funziona con il kernel supportato, la CPU è più
  veloce, tutte le opzioni CPU diventano praticabili [S, dipende dal modello].
- **GPU remota e rete.** Con GPU NVIDIA: cuVSLAM o RTAB-Map remoti. Ma la coppia IR 848x480 a 30 Hz non
  compressa vale 24,4 MB/s, circa 195 Mbit/s [S, calcolo]; a 640x360 e 15 Hz circa 55 Mbit/s. Su Wi-Fi
  servono compressione o Ethernet. L'odometria che chiude l'anello di locomozione deve restare a bordo.
- **Uso commerciale**: decide tra OpenVINS e OKVIS2.

### Incognite e come verificarle

1. Costo reale di odometria RTAB-Map, OpenVINS e OKVIS2 su Pi 4: benchmark 1 e 2 in coda.
2. Tenuta del tracking mentre il robot cammina: benchmark 3.
3. OKVIS2 e OpenVINS compilano su arm64 con Jazzy? Solo provandolo in un container separato.

---

## B2 — VIO e movimento a scatti di un esapode

### Conclusione provvisoria

L'hardware aiuta: tutti i sensori della D455 sono global shutter, quindi niente deformazione da rolling
shutter; restano motion blur e urti. I lavori sui robot a zampe risolvono il problema fondendo la
cinematica delle zampe, ma **tutti presuppongono encoder e rilevazione del contatto**, che Hexy non ha.
Senza propriocezione si può comunque: accorciare l'esposizione, usare gli angoli comandati come misura
di velocità a bassa fiducia in un EKF (`robot_localization`), sfruttare la stabilità statica
dell'esapode (fermarsi è gratis: ZUPT e riallineamento), sincronizzare la percezione con la fase
dell'andatura. Aggiungere sei interruttori di contatto ai piedi è la modifica hardware che rende più di
ogni altra.

### Fatti sulla camera

- Imager sinistro e destro: global shutter; sensore colore OV9782: global shutter [V, datasheet D400,
  tabelle delle sezioni 3.6-3.7].
- IMU: accelerometro ±4 g, giroscopio ±1000 °/s, accuratezza del timestamp 50 µs; BMI055 con
  accelerometro a 62,5/250 Hz e giroscopio a 200/400 Hz, oppure BMI085 con 100/200 e 200/400 Hz secondo
  il lotto [V, tabelle 4-24 e 4-25]. Un urto oltre 4 g satura l'accelerometro: su un esapode lento è
  improbabile [S], va controllato sul bag (benchmark 4).

### Cosa dice la letteratura

| Lavoro | Cosa fa | Serve propriocezione? | Codice |
|---|---|---|---|
| Fischer, Pire, Čížek, De Cristóforis, Faigl, IROS 2016 | S-PTAM stereo assistito da IMU (EKF loosely coupled) su esapode in terreno accidentato | No per la parte visuale; IMU Xsens MTi-30 | non cercato |
| Bayer e Faigl, ECMR 2019 | Esplorazione autonoma di un piccolo esapode con RealSense T265 + D435; errore circa 10 cm in laboratorio [R] | No: la T265 è una VIO chiusa | T265 fuori produzione [R] |
| VILENS (Oxford) | Visione + IMU + LiDAR + zampe su ANYmal; bias di velocità preintegrato | Sì: encoder e contatti | non risulta pubblico [R, non verificato] |
| Pronto (`ori-drs/pronto`) | EKF IMU + odometria delle zampe, con stima probabilistica di contatto e impatto | Sì: stati dei giunti | LGPL-2.1, 20/06/2026, **ROS 2 Humble** da novembre 2025 [V] |
| Cerberus (`ShuoYangRobotics/Cerberus`) | VINS + cinematica delle zampe | Sì | GPL-3.0, fermo al 23/07/2023 [V]; Cerberus 2.0 AGPL-3.0, 11/2023 [V] |
| WALK-VIO | Vincolo cinematico adattato alla fase del passo | Sì | non cercato |
| Invariant EKF (`RossHartley/invariant-ekf`) | Filtro IMU + contatti | Sì | BSD-3, fermo al 2019 [V] |
| DRIFT (`UMich-CURLY/drift`) | InEKF propriocettivo, anche per robot a zampe | Sì: encoder + contatti | BSD-3, 01/06/2026, ROS 1 opzionale [V] |

Il lavoro IROS 2016 nomina esplicitamente "unpredictable camera shaking and motion blur" indotti
dall'andatura come ostacolo principale e risolve con l'IMU che predice la posa tra i frame [V, testo del
PDF]. WALK-VIO conferma: vibrazioni e impatti rendono camera e IMU meno accurate [R]. Non ho trovato
nessun lavoro su VIO con esapode a servo hobbistici senza feedback: **è un caso non coperto**.

### Cosa è utilizzabile senza encoder

1. **Esposizione corta.** Autoesposizione spenta sul modulo stereo, esposizione manuale di pochi
   millisecondi e guadagno più alto. Lo stesso README di cuVSLAM indica nel blur il primo nemico e
   suggerisce esposizioni brevi o più fps [V]. I nomi esatti dei parametri vanno letti con
   `ros2 param list` (non verificati qui).
2. **Angoli comandati come "odometria cinematica".** I servo sono in posizione: a carico leggero
   l'angolo reale segue il comando con ritardo ed errore di cedevolezza [S]. Dalle zampe in appoggio
   secondo `gait/state` si ricava la velocità del corpo e la si pubblica come
   `geometry_msgs/TwistWithCovarianceStamped` con covarianza larga. Non sostituisce la visione (slitta,
   non misura la rotazione vera), ma dà scala e continuità quando il tracking cade. Accuratezza
   sconosciuta: benchmark 3.
3. **`robot_localization`** (ramo `jazzy-devel` presente, BSD, ultimo push 02/11/2026 [V]): EKF che fonde
   posa visuale, IMU e la velocità cinematica, e pubblica `odom → base_link` a frequenza fissa. È
   loosely coupled: non salva una VIO che diverge, ma copre i buchi.
4. **Stop-and-look.** Un esapode fermo è stabile. Fermarsi 200-300 ms prima di un passo critico (bordo
   di un gradino) dà immagini nitide, depth pulita e, con OpenVINS, uno ZUPT che azzera la deriva di
   velocità [V per l'esistenza dello ZUPT; S per l'uso].
5. **Sincronizzazione con l'andatura.** `GaitNode` conosce la fase a 50 Hz [V, CLAUDE.md]: si possono
   scartare o pesare meno i frame presi negli istanti di appoggio.
6. **Montaggio.** Con l'IMU interna alla camera un supporto smorzato non rompe la VIO (camera e IMU
   restano rigide tra loro), ma rende variabile la trasformazione camera → corpo, che serve alla mappa
   di elevazione. Con un'IMU esterna sul corpo il supporto deve essere **rigido**. Consiglio: rigido
   per cominciare, smorzamento solo se i bag mostrano urti che saturano [S].
7. **Sensori di contatto ai piedi** (microswitch o FSR, pochi euro, ingressi GPIO): abilitano Pronto,
   DRIFT e simili solo in parte (mancano comunque gli encoder), ma danno il contatto vero per la
   velocità cinematica, lo ZUPT e la verifica degli appoggi sulle scale. È una richiesta per l'area D.

### Controindicazioni

- La fusione stretta visione-zampe (VILENS, Cerberus) non è riusabile: modelli di misura costruiti su
  encoder e forze.
- L'odometria da angoli comandati mente quando una zampa non tocca o scivola, cioè proprio sulle scale.
- Pronto è su Humble, non Jazzy.

### Dipendenze dai dati mancanti

Massa e rigidità del robot decidono ampiezza degli urti e cedevolezza dei servo: nessuna stima seria
senza un bag. L'altezza dei gradini decide quanto il corpo deve inclinarsi, quindi quanto ruota la camera.

### Incognite e verifica

Quanto degrada l'odometria visuale camminando rispetto a fermo: benchmark 3 (marcia sul posto). Se
l'accelerometro satura: benchmark 4.

---

## B3 — Calibrazione, driver, IMU sul Raspberry Pi

### Conclusione provvisoria

Driver: passare a **librealsense 2.59.2 / realsense-ros 4.59.2**, che correggono un difetto di
sincronizzazione dell'IMU; `unite_imu_method:=2` è confermato. Per l'IMU sul Pi il produttore dichiara
che i problemi sono noti e che non verranno corretti perché la piattaforma non è supportata: le vie
sono (a) compilare i moduli `hid-sensor-*` fuori albero, possibile in linea di principio su questo
kernel ma non provato, (b) una scheda x86 con kernel supportato, (c) un'IMU esterna. Calibrazione:
Kalibr resta lo strumento di riferimento ma è ROS 1, da usare in Docker su una workstation; per
cominciare bastano la calibrazione di fabbrica e la calibrazione online di OpenVINS.

### Driver RealSense

- `realsenseai/librealsense`: Apache-2.0, ultimo push 25/12/2026, release **v2.59.2** del 15/11/2026.
  `realsenseai/realsense-ros`: Apache-2.0, ramo `ros2-master`, release **4.59.2** del 15/11/2026 [V].
- Distro nel README: Rolling, Kilted, **Jazzy**, Iron, Humble; Foxy solo da sorgente. ROS 1 non più
  supportato [V].
- Piattaforme dichiarate dalla 2.59.2: Ubuntu 26.04/24.04/22.04/20.04 con kernel 6.2, 6.5, 6.8, 6.11,
  6.14 e 5.x; Jetson; **nessun Raspberry Pi, nessun kernel 6.12** [V, note di release].
- `unite_imu_method`: 0 nessun topic unito, 1 copia l'ultimo accel su ogni gyro, 2 interpolazione
  lineare dell'accel al timestamp del gyro; il topic `imu` esce alla frequenza del giroscopio [V].
  `hold_back_imu_for_frames` mantiene l'ordine di pubblicazione tra IMU e immagini [V].
- La 4.59.2 contiene "Fix IMU synchronization mode forwarding in motion callback" (PR #3581) [V]: il
  robot ha la 4.59.1.

### Emettitore IR e SLAM sulle immagini infrarosse

- `depth_module.emitter_enabled`: 0 spento, 1 laser, 2 laser automatico, 3 LED [V, `rs_option.h` ed
  esempio nel README]. È il metodo usato dall'esempio stereo di RTAB-Map [V].
- `RS2_OPTION_EMITTER_ON_OFF`: "switch the emitter state every frame" [V]. Lo stato per frame è nei
  metadati: `RS2_FRAME_METADATA_FRAME_LASER_POWER_MODE`, deprecato a favore di
  `RS2_FRAME_METADATA_FRAME_EMITTER_MODE` [V, `rs_frame.h`]. Il wrapper ROS pubblica **tutti** i frame:
  la selezione va fatta da chi li consuma, leggendo il topic `metadata` [V, risposta del maintainer
  nell'issue realsense-ros #1657 del 2021; non ho verificato se in seguito sia stato aggiunto un filtro].
  Nel codice di realsense-ros la stringa `emitter_on_off` non compare [V, ricerca nel codice]: se
  esiste, il parametro nasce dall'esposizione generica delle opzioni del sensore [S].
- Conseguenze:
  - Emettitore spento: la depth diventa stereo passivo e perde punti sulle superfici uniformi, cioè
    muri bianchi e pedate lisce [R, supporto RealSense].
  - Alternato: a 30 fps restano 15 Hz di IR puliti e 15 Hz di depth con pattern [S]; il supporto
    avverte che in certe luci il pattern resta visibile anche nei frame "spenti" e non lo raccomanda
    [V, issue #1657].
  - Dalla 2.59.2 emettitore e potenza laser si possono cambiare anche con HDR attivo su USB [V].
- **Via che evita il problema**: odometria su colore (global shutter, 90°x65°) + depth allineata, con
  l'emettitore sempre acceso. È ciò che il robot già trasmette. Lo stereo IR serve solo se si vuole una
  VIO stereo.

### L'IMU sul Raspberry Pi

Fatti verificati oggi:

- Kernel in esecuzione `6.12.119+rpt-rpi-v8`: `# CONFIG_HID_SENSOR_HUB is not set`, `CONFIG_HIDRAW=y`,
  `CONFIG_IIO=m`, `CONFIG_IIO_TRIGGERED_BUFFER=m`, `CONFIG_IIO_KFIFO_BUF=m`, `CONFIG_MFD_CORE=y`,
  `CONFIG_MODVERSIONS=y`, firma dei moduli non attiva; `linux-headers-6.12.119+rpt-rpi-v8` installato
  [V, lettura locale].
- `bcm2711_defconfig` del ramo `rpi-6.12.y` di `raspberrypi/linux` non contiene alcuna voce
  `HID_SENSOR` [V]. Nessuna issue in `raspberrypi/linux` che lo chieda [V, ricerca vuota].
- librealsense #14712 (11/02/2026, D435i su Pi 5): il supporto scrive "Raspberry Pi boards are known to
  have issues with accessing the IMU... A fix has not been implemented because... the Pi platform is
  not officially supported" [V].
- librealsense #11089 (2022, **D455 su Pi 4B, backend RSUSB**): l'IMU si blocca dopo qualche minuto,
  anche nel viewer; chiusa senza soluzione [V]. È la stessa famiglia delle pause di 2 s.
- PR #15976 "Follow FW gyro/accel sensitivity on USB HID instead of overriding it", unita in
  `development` il 17/11/2026 e **non contenuta nella v2.59.2** (il commit è 232 commit avanti) [V].
  Dice che i backend HID, libusb compreso, scrivevano una sensibilità fissa a ogni apertura, e cita test
  su D455 con RSUSB. Un accelerometro che legge esattamente il doppio (19,2 contro 9,46 m/s²) è
  compatibile con una scala di sensibilità sbagliata: **è un'ipotesi mia [S]**, non una diagnosi.
- Issue #16072 (chiusa 26/11/2026): a ogni avvio arrivano circa 128 campioni gyro della sessione
  precedente; con `global_time_enabled` possono avere timestamp nel futuro e una VIO scarta tutto il
  resto. Misurata sul backend V4L2/IIO di un Jetson [V]. Da tenere presente quando si collega una VIO.
- librealsense #14911 (2026, D455 su Jetson, JetPack 6): stesso messaggio "No HID info provided", RSUSB
  come rimedio consigliato, a volte con firmware 5.13.0.50 [V].

Vie possibili, in ordine di costo:

| Via | Cosa comporta | Stato |
|---|---|---|
| Aggiornare a 2.59.2 / 4.59.2 e ripetere i 22 avvii | ricostruire l'immagine | correzione IMU documentata, effetto sul difetto ignoto |
| Provare librealsense `development` con RSUSB | build da sorgente in un'immagine di prova | verifica l'ipotesi della sensibilità |
| Moduli `hid-sensor-hub`, `hid-sensor-iio-common`, `hid-sensor-trigger`, `hid-sensor-accel-3d`, `hid-sensor-gyro-3d` compilati fuori albero (DKMS) | sorgente `rpi-6.12.y` allo stesso tag, header già presenti, niente firma | **fattibile sulla carta [S], non provato**; poi basta la librealsense dei pacchetti ROS. Da rifare a ogni aggiornamento del kernel |
| Camera su un PC x86 | nessun acquisto | già proposta in `doc/vision.md`: separa difetto della camera da difetto del Pi |
| Scheda x86 con Ubuntu 24.04 e kernel 6.8 | cambio di computer | unica configurazione dichiarata supportata [V] |
| IMU esterna | 10-30 EUR [S], driver, calibrazione camera-IMU | vedi sotto |

### IMU esterna rigida col corpo

| Chip | Driver ROS 2 trovato | Stato | Nota |
|---|---|---|---|
| BNO085/BNO086 | `bnbhat/bno08x_ros2_driver` (Apache-2.0, 31/05/2026, 12 stelle) e altri minori | piccoli progetti [V] | dà anche l'orientamento già fuso: comodo per l'equilibrio |
| ICM-42688 | `ctu-mrs/mrs_icm_imu_driver` (MIT, 15/12/2026, 2 stelle) | piccolo ma di un laboratorio noto [V] | IMU grezza a basso rumore [R] |
| BNO055 | `flynneva/bno055` (BSD-3, 17/02/2024, 135 stelle) | il più diffuso, fermo da quasi tre anni [V] | 100 Hz [R]: lenta per una VIO |
| BMI270 | non cercato | — | — |
| MPU-6050 | non cercato | — | usata con OpenVINS su Pi 4 da un utente [V, aneddoto] |

Avvertenze [S]: un'IMU esterna perde la sincronizzazione hardware con i frame (50 µs sull'IMU interna
[V]); il timestamp nasce sul Pi con il jitter di I2C. Servono estrinseci camera-IMU e offset temporale:
Kalibr, oppure la stima online di OpenVINS. **Per la VIO è preferibile l'IMU interna quando funziona;
per assetto ed equilibrio del corpo un'IMU esterna è utile comunque.**

### Strumenti di calibrazione

| Strumento | Ultimo push | Licenza | ROS | Uso |
|---|---|---|---|---|
| Kalibr (`ethz-asl/kalibr`) | 30/03/2024 | BSD [R; SPDX non rilevato] | **solo ROS 1** (CI su Ubuntu 16.04-20.04), Docker ufficiale [V] | intrinseci, camera-camera, camera-IMU, offset temporale |
| `yuhang0131/kalibr_ros2` | 19/10/2026 | BSD-2 | port a Humble, "34 pacchetti compilati", 51 stelle [V] | non provato da fonti terze |
| `allan_variance_ros` (`ori-drs`) | 23/01/2025 | BSD-3 | ROS 1 [V] | rumore e random walk dell'IMU da un bag statico di ore |
| `CruxDevStuff/allan_ros2`, `ripl-lab/allan_variance_ros2` | 07/2025, 03/2025 | BSD-3 | ROS 2 [V] | come sopra, progetti piccoli |
| `rs-imu-calibration.py` (librealsense `tools/`) | nel repo corrente | Apache-2.0 | nessuno | bias e scala dell'IMU, scritti nella EEPROM e applicati dal driver [V] |
| Calibrazione online di OpenVINS | — | GPL-3.0 | — | estrinseci, offset temporale, intrinseci camera e IMU [V] |

Procedura proposta [S, costruita sulla guida di OpenVINS, che usa la D455 [V]]:

1. `rs-imu-calibration.py`: l'accelerometro legge 9,45 m/s² invece di 9,81 [V, `doc/vision.md`]. Il
   README parla di D435i; che scriva correttamente sulla D455 va verificato sul white paper.
2. Intrinseci ed estrinseci di fabbrica: il driver pubblica `camera_info`, i topic `extrinsics/...` e
   `accel/imu_info`, `gyro/imu_info` [V]. Per una prima VIO bastano.
3. Bag statico di 3 ore o più dell'IMU, poi Allan variance per le densità di rumore.
4. Kalibr in Docker su workstation x86 con un Aprilgrid, convertendo il bag ROS 2 in ROS 1 (strumento
   `rosbags`, non verificato oggi). Raffina estrinseci camera-IMU e offset temporale.
5. In OpenVINS lasciare attiva la calibrazione online di estrinseci e offset.

### Estrinseci camera-corpo senza encoder

Nessuno strumento dedicato trovato. Procedura proposta [S]:

1. Valori di progetto dal supporto (rig Maya o URDF) come stima iniziale.
2. Roll e pitch: robot fermo su un pavimento piano in posa nota; il vettore gravità dell'IMU e il piano
   stimato dalla depth danno entrambi l'inclinazione della camera rispetto al suolo, e il piano dà
   l'altezza.
3. Yaw e traslazione laterale: un tag AprilTag a terra in posizione misurata rispetto al corpo.
4. Controllo incrociato: se la camera vede i piedi anteriori, la punta in appoggio deve cadere dove la
   cinematica diretta la prevede. Lo scarto misura insieme estrinseci e zeri dei servo.

Sensibilità: 1° di errore in pitch sposta di 17 mm in altezza un punto a 1 m (tan 1° × 1000 mm) [S,
calcolo]: è dell'ordine dell'alzata del piede.

### Controindicazioni

- Kalibr non gira su Jazzy; il port ROS 2 è di un singolo autore.
- I moduli fuori albero legano il robot a una versione del kernel.
- Ogni via per l'IMU sul Pi resta fuori dal supporto ufficiale.

### Dipendenze dai dati mancanti

Quale scheda: con un LattePanda e Ubuntu 24.04 il problema IMU con ogni probabilità sparisce [S].

### Incognite e verifica

- Il valore doppio dipende dalla sensibilità? Leggere l'opzione di sensibilità dell'accelerometro in
  un avvio buono e in uno cattivo, e provare `development` (benchmark 5).
- I moduli HID si compilano e si caricano? Benchmark 6, su una scheda SD di prova.
- Il kernel `raspi` di Ubuntu ha `CONFIG_HID_SENSOR_HUB`? Non verificato.

---

## B4 — Punti ciechi con una sola D455 frontale

### Conclusione provvisoria

Con la camera bassa su un robot piccolo, **il terreno sotto e subito davanti ai piedi non è mai
visibile nel momento dell'appoggio**: a 848x480 la depth è valida solo oltre 350 mm. La soluzione
standard è una mappa di elevazione mobile con memoria, alimentata da una camera inclinata verso il
basso e da un'odometria che derivi poco sul mezzo metro. Per **salire** basta questo. Per **scendere**
servono in più una conferma vicina: la configurazione minima che raccomando è D455 inclinata di 30-45°,
montata il più in alto e in avanti possibile, più sei contatti ai piedi e un ToF multizona
(VL53L5CX/L8CX) rivolto in basso sul fronte. Un LiDAR non è necessario per le scale.

### Dati della D455 [V, datasheet D400, documento 337029, scaricato oggi da dev.realsenseai.com]

- Depth FOV 16:9: H 87° / V 58° / D 95°. In 4:3: H 75° / V 62° / D 89°. Tolleranza circa ±3°.
- Colore: OV9782, H 90° / V 65° / D 98°. Proiettore IR: H 90° / V 63°.
- Baseline 95 mm. Peso 116 g ± 10 %. Dimensioni 124 x 29 x 26 mm.
- Potenza in modalità massima 3,46 W, di cui proiettore 1,62 W.
- Min-Z: 520 / 350 / 320 / 260 / 200 / 180 mm a 1280x720 / 848x480 / 640x480 / 640x360 / 480x270 /
  424x240.
- La 2.59.2 cita "Improved Close Range Depth" e un `embedded_close_range_filter` [V, note di release];
  la pagina prodotto parla di depth "sotto i 12 cm" con Perception Studio **su Jetson** [R].
- Prezzo sul sito: 499 USD [R, pagina prodotto letta tramite riassunto].

### Geometria [S, calcolo; altezza del corpo ignota]

Camera ad altezza h, inclinata di θ sotto l'orizzonte. Un raggio a α sotto l'orizzonte tocca il suolo a
distanza r = h / sin α, con profondità z = r·cos(α − θ). Il punto è valido se z ≥ Min-Z.

| h | θ | Modo depth | Primo suolo valido, in orizzontale dalla camera |
|---|---|---|---|
| 0,15 m | 30° | 848x480 (350 mm) | circa 0,40 m |
| 0,30 m | 45° | 848x480 (350 mm) | circa 0,30 m |
| 0,30 m | 45° | 480x270 (200 mm) | fino al bordo basso del FOV, circa 0,09 m |

Conseguenze: abbassare la risoluzione della depth riduce la zona cieca; alzare la camera su un piccolo
montante conta più dell'inclinazione; con zampe da 226 mm [V, contesto] gli appoggi cadono quasi sempre
dentro la zona cieca, quindi vanno letti dalla mappa costruita uno o due passi prima.

### Opzioni

| Opzione | Costo indicativo | Peso / consumo | Driver ROS 2 | Giudizio |
|---|---|---|---|---|
| D455 inclinata + mappa con memoria | 0 | — | — | **Base obbligata** |
| Depth a risoluzione più bassa da vicino | 0 | — | parametro del profilo | Gratis: da provare |
| Servo di tilt per la camera | un servo; i due PCA9685 hanno 7 canali liberi ciascuno [V, CLAUDE.md: pin 0-8 usati] | circa 50 g [S] | da scrivere | Utile, ma senza encoder l'angolo è incerto: usare fine corsa meccanici o ricavare il pitch dall'IMU della camera [S] |
| Contatti ai piedi | pochi euro [S] | trascurabile | GPIO, da scrivere | **Raccomandato**: conferma l'appoggio dove la camera non vede |
| VL53L5CX / VL53L8CX sotto il fronte | 10-25 EUR per breakout [S] | pochi grammi | `adityakamath/tof_imager_ros` (Apache-2.0, 05/12/2026, 18 stelle) [V] | **Raccomandato** come rilevatore di vuoto e pedata. 8x8 zone, FoV 65° diagonale, fino a 4 m, 15 Hz a 8x8 e 60 Hz a 4x4 [R, datasheet ST via riassunto] |
| RealSense D405 rivolta in basso | 259 USD al lancio [R] | — | stesso driver; RTAB-Map ha esempi `rtabmap_D405x2/x3` [V] | Min-Z 70 mm a 848x480 [V]: la migliore per gli appoggi, ma un secondo flusso USB 3 e un secondo nodo camera sul Pi |
| RealSense D421 | non sulla pagina | modulo 95 x 32 x 10,2 mm | stesso driver | FOV 75°x50°, global shutter, niente RGB [V, pagina prodotto]; prezzo e Min-Z non verificati |
| OAK-D Lite | 123 USD in un listino non più attivo [R] | 61 g [R] | `luxonis/depthai-ros` (MIT, 09/12/2026) [V] | Calcola la depth a bordo e scarica il Pi, ma range ideale da 40 cm [R]: non copre il vicino |
| Arducam ToF | MSRP 50 USD [R] | 46 g [R] | `ArduCAM/Arducam_tof_camera` (15/10/2026, **senza licenza**) [V] | 240x180, 4 m, 30 fps su Pi 4 via CSI [R]; licenza assente = problema per uso commerciale |
| LiDAR 2D LD19 / STL-19P | D500 kit circa 70 USD [R] | 47 g, 0,9 W [R] | `Myzhar/ldrobot-lidar-ros2` (Apache-2.0, 11/06/2026) [V]; quello ufficiale `ldlidar_stl_ros2` è fermo al 01/02/2024 [V] | Ottimo per localizzarsi in piano con poca CPU; sulle scale il piano di scansione si inclina: **non aiuta** |
| LiDAR 2D RPLIDAR C1 | non verificato | non sulla pagina | `Slamtec/sllidar_ros2` (BSD-2, 12/07/2024) [V] | 12 m, 5000 campioni/s, zona cieca 0,05 m [V]; stesso giudizio |
| Livox Mid-360 / Mid-360L | 979 USD di listino / circa 600 USD [R] | Mid-360L 245 g, 4,2 W; Mid-360 6,5 W [R] | `Livox-SDK/livox_ros_driver2` (21/09/2026) [V]; FAST-LIO è GPL-2.0 [V] | Odometria robusta a vibrazioni e luce, vista a 360°; peso, consumo e prezzo forse eccessivi |
| Unitree L2 | 419 USD [R] | 230 g, 10 W [R] | `unilidar_sdk2` (BSD-3, fermo al 10/03/2025) [V] | Come sopra, consumo più alto |

### Scale

- **Salita**: la camera inclinata vede alzate e pedate davanti; il beccheggio del corpo sposta lo
  sguardo più in alto, non crea buchi [S].
- **Discesa in avanti**: dal pianerottolo, con la camera a h sopra il piano e arretrata di s dal bordo,
  la linea di vista oltre lo spigolo tocca la pedata inferiore a `alzata × s / h` oltre il bordo. Con
  h = 0,15 m, s = 0,10 m e alzata 0,17 m: 0,11 m, cioè si vede la parte esterna della pedata a circa
  0,38 m di distanza, al limite del Min-Z a 848x480 [S, calcolo con gradino ipotetico]. Fattibile ma
  marginale: da qui la conferma con ToF verso il basso e contatti.
- La letteratura conferma problema e rimedi: più camere, sensore inclinato di 35-55°, mappa con memoria
  [R, brevetti e articoli sui quadrupedi].
- Scendere all'indietro non aiuta un esapode con una sola camera: sposta il punto cieco [S].

### Raccomandazione

1. **Livello 0, nessun acquisto**: D455 rigida, inclinata di 30-45°, alta e avanzata; mappa di
   elevazione mobile; prova dei profili depth a bassa risoluzione. Obiettivo: salire.
2. **Livello 1, minimo per scendere**: sei contatti ai piedi, un VL53L8CX frontale rivolto in basso e
   in avanti, un'IMU sul corpo.
3. **Livello 2, se il livello 1 non basta**: D405 rivolta in basso oppure servo di tilt.
4. LiDAR 2D solo se la localizzazione visuale in piano si rivela fragile; LiDAR 3D solo dopo aver
   pesato il robot.

### Dipendenze dai dati mancanti

- **Altezza dei gradini**: un'alzata di 17 cm è vicina alla zampa distesa di 226 mm [V per la zampa]:
  la fattibilità meccanica è dell'area D e viene prima della percezione.
- **Massa e batteria**: decidono se 250 g e 4-10 W di LiDAR sono ammissibili.
- **Dimensioni del corpo**: fissano h e s, quindi tutta la tabella della geometria.

### Incognite e verifica

Zona cieca reale: benchmark 7. Qualità della depth a bassa risoluzione sugli spigoli: stesso test con
un gradino vero.

---

## Benchmark proposti

Da eseguire dal proprietario, non da questa ricerca. I topic `/d455/...` sono quelli di
`doc/vision.md`; i nomi di IR e IMU vanno confermati con `ros2 topic list`.

1. **Bag di riferimento**, 60 s per scenario: fermo; marcia sul posto; 2 m in linea retta misurati col
   metro; anello chiuso. Emettitore acceso per colore + depth, poi ripetere con emettitore spento per IR.

   ```sh
   ros2 bag record -s mcap -o walk_straight \
     /d455/color/image_raw /d455/color/camera_info \
     /d455/aligned_depth_to_color/image_raw /d455/aligned_depth_to_color/camera_info \
     /d455/infra1/image_rect_raw /d455/infra1/camera_info \
     /d455/infra2/image_rect_raw /d455/infra2/camera_info \
     /d455/imu /joint_command /gait/state /tf_static
   ```

2. **Costo dell'odometria RTAB-Map sul Pi 4**, riproducendo il bag:

   ```sh
   ros2 run rtabmap_odom rgbd_odometry --ros-args -p frame_id:=d455_link \
     -r rgb/image:=/d455/color/image_raw -r rgb/camera_info:=/d455/color/camera_info \
     -r depth/image:=/d455/aligned_depth_to_color/image_raw &
   ros2 bag play walk_straight --clock
   pidstat -u -p "$(pgrep -f rgbd_odometry)" 1 60
   ros2 topic hz /odom
   ```

   Ripetere con `stereo_odometry` sulla coppia IR, e con `--Odom/Strategy 1` (F2F) contro 0 (F2M).

3. **Effetto dell'andatura**: errore di posa finale nei quattro scenari. Marcia sul posto e fermo
   devono dare spostamento nullo: la differenza tra i due isola vibrazioni e blur. Sui 2 m, confronto
   tra odometria visuale, odometria da angoli comandati e metro.

4. **Saturazione dell'accelerometro**: massimo di |a| nel bag contro 39,2 m/s² (±4 g).

   ```sh
   ros2 topic echo /d455/imu --field linear_acceleration --csv > accel.csv
   ```

5. **IMU dopo l'aggiornamento**: ricostruire l'immagine con librealsense 2.59.2 / realsense-ros 4.59.2,
   ripetere i 22 avvii di `doc/vision.md` contando valore doppio e pause; poi lo stesso con il ramo
   `development` di librealsense.

6. **Moduli HID fuori albero**, su una SD di prova [S, non verificato]:

   ```sh
   git clone --depth 1 --branch rpi-6.12.y https://github.com/raspberrypi/linux
   # allineare il tag a `uname -r`, poi compilare contro gli header installati
   # drivers/hid/hid-sensor-hub.c e drivers/iio/{common/hid-sensors,accel,gyro}/hid-sensor-*
   make -C /lib/modules/$(uname -r)/build M=$PWD/linux/drivers/hid CONFIG_HID_SENSOR_HUB=m modules
   ```

   Riuscito se, con la camera collegata, compaiono dispositivi IIO `accel_3d` e `gyro_3d` in
   `/sys/bus/iio/devices/` e il nodo ROS non scrive più "No HID info provided".

7. **Zona cieca**: robot fermo su pavimento piano con un metro a terra davanti; leggere la prima
   distanza a cui la depth è valida, per 848x480, 640x360 e 424x240 e per due inclinazioni.

---

## Vincoli per le altre aree

- **Distro**: ROS 2 **Jazzy** va bene per realsense-ros 4.59.2, rtabmap_ros e robot_localization
  (`jazzy-devel`). Eccezioni: OpenVINS richiede una PR non integrata; Pronto è su Humble; Kalibr è
  ROS 1 e va in un container a parte su una workstation.
- **Area A (calcolo)**: l'IMU della D455 non è supportata sul Pi e il produttore non la correggerà: è
  l'argomento più forte per una scheda x86 con Ubuntu 24.04 e kernel 6.8. L'odometria deve stare a
  bordo; SLAM e mappa possono stare sul remoto, ma la coppia IR grezza vale circa 195 Mbit/s. cuVSLAM
  solo su GPU NVIDIA.
- **Area C (terreno)**: mappa di elevazione robot-centrica con memoria; zona cieca di 0,3-0,4 m davanti;
  serve una deriva dell'odometria di pochi centimetri sul mezzo metro [S].
- **Area D (locomozione)**: pubblicare gli angoli comandati come `JointState` con timestamp a frequenza
  fissa e la fase dell'andatura; prevedere soste brevi prima dei passi critici; valutare sei contatti
  ai piedi e un'IMU sul corpo; supporto camera rigido, inclinato, alto e avanzato; un canale PCA9685
  libero per un eventuale tilt.
- **Licenze**: componenti GPL-3.0 solo come processi separati e dichiarati; cuVSLAM lega a NVIDIA;
  `Arducam_tof_camera` non ha licenza.

## Cosa non sono riuscito a verificare

- Carico CPU di qualunque VIO con la D455 su Pi 4 o su x86 a basso consumo: nessuna fonte.
- Robustezza comparata a urti e vibrazioni tra i candidati: nessun benchmark indipendente su robot a
  zampe senza propriocezione.
- Requisiti e stato ROS di DM-VIO, SVO Pro, ROVIO, MSCKF-VIO, AirSLAM, MAC-VO, DPVO, stella_vslam oltre
  ai metadati del repository: marcati [R].
- Disponibilità pubblica del codice di VILENS; i numeri del lavoro ECMR 2019 con la T265.
- Prezzi, pesi e consumi di LiDAR, D405, D421, OAK-D Lite, Arducam ToF, VL53L8CX: quasi tutti da
  rivenditori o riassunti, marcati [R].
- Se `rs-imu-calibration.py` scriva correttamente sulla D455; nomi esatti dei parametri di esposizione
  e di `emitter_on_off` nel wrapper 4.59.x.
- Se i moduli HID fuori albero risolvano davvero l'IMU; se il kernel `raspi` di Ubuntu li includa.
- Se il sensore colore della D455 abbia un filtro IR-cut, cioè se il pattern sia invisibile nel colore.

---

## Fonti

Tutte consultate il 25/12/2026.

| URL | Tipo | Cosa ne ho ricavato |
|---|---|---|
| https://dev.realsenseai.com/download/42003/ (datasheet D400, doc. 337029) | datasheet ufficiale | Min-Z, FOV, shutter, OV9782, IMU BMI055/BMI085, peso, potenza |
| https://www.realsenseai.com/products/real-sense-depth-camera-d455/ | pagina prodotto | global shutter, range ideale 0,6-6 m, prezzo |
| https://github.com/realsenseai/librealsense (release v2.59.2, `rs_option.h`, `rs_frame.h`, `tools/rs-imu-calibration`) | repository ufficiale | versioni, piattaforme, opzioni emettitore, metadati, tool IMU |
| https://github.com/realsenseai/realsense-ros (README, release 4.59.2) | repository ufficiale | distro, `unite_imu_method`, `emitter_enabled`, correzione IMU |
| https://github.com/realsenseai/librealsense/issues/14712 | issue ufficiale | IMU su Raspberry Pi: problema noto, nessuna correzione prevista |
| https://github.com/realsenseai/librealsense/issues/11089 | issue ufficiale | D455 su Pi 4 con RSUSB: l'IMU si blocca |
| https://github.com/realsenseai/librealsense/issues/14911 | issue ufficiale | "No HID info provided" su Jetson, rimedi consigliati |
| https://github.com/realsenseai/librealsense/pull/15976 | PR ufficiale | sensibilità IMU riscritta a ogni apertura, non ancora in una release |
| https://github.com/realsenseai/librealsense/issues/16072 | issue ufficiale | campioni gyro vecchi all'avvio, timestamp nel futuro |
| https://github.com/realsenseai/realsense-ros/issues/1657 | issue ufficiale | `emitter_on_off`: tutti i frame pubblicati, selezione via metadati |
| https://github.com/raspberrypi/linux (`arch/arm64/configs/bcm2711_defconfig`, ramo `rpi-6.12.y`) | repository ufficiale | nessuna voce HID_SENSOR |
| `/boot/config-6.12.119+rpt-rpi-v8` | file locale | configurazione del kernel in esecuzione |
| https://github.com/introlab/rtabmap (`Parameters.h`, LICENSE, release 0.24.2) | repository ufficiale | strategie di odometria, licenza BSD |
| https://github.com/introlab/rtabmap_ros (`rtabmap_examples/launch`) | repository ufficiale | esempi RealSense, emettitore spento, nota su `unite_imu_method` |
| https://github.com/rpng/open_vins (README, `config/`, `docs/gs-calibration.dox`, issue #435, #500, #556) | repository ufficiale | GPL-3.0, config D455, Jazzy non integrato, Pi 4 |
| https://github.com/ethz-mrl/okvis2 e https://github.com/ethz-mrl/OKVIS2-X | repository ufficiali | licenza BSD, config D455, ROS 2 |
| https://github.com/nvidia-isaac/cuVSLAM (README, LICENSE) | repository ufficiale | modalità, requisiti CUDA, licenza limitata a NVIDIA |
| https://github.com/NVIDIA-ISAAC-ROS/isaac_ros_visual_slam | repository ufficiale | wrapper ROS 2, Apache-2.0 |
| https://github.com/zinuok/VINS-Fusion-ROS2 | repository | Foxy, Ubuntu 20.04, GPL-3.0 |
| Metadati `gh api repos/...` di VINS-Fusion, ORB_SLAM3, Kimera-VIO, Kimera-VIO-ROS2, basalt, dm-vio, rpg_svo_pro_open, rovio, AirSLAM, MAC-VO, DPVO, DROID-SLAM, stella_vslam, HybVIO, msckf_vio, MINS | repository | data dell'ultimo push, licenza |
| https://arxiv.org/abs/2611.16472 | paper (abstract) | RTAB-Map e ORB-SLAM3 su Pi 5: tempi per frame |
| https://arxiv.org/pdf/2106.11857 | paper (PDF, tabelle 2 e 3) | EuRoC di più sistemi; 49 ms per frame stereo su Pi 4 |
| https://arxiv.org/abs/2611.35124 | paper (abstract) | Argus: moduli VIO su Raspberry Pi; l'abstract non nomina OpenVINS |
| https://arxiv.org/html/2603.16240 | paper, solo riassunto di ricerca | confronto cuVSLAM / ORB-SLAM3 / RTAB-Map |
| https://comrob.fel.cvut.cz/papers/iros16sptam.pdf | paper IROS 2016 (PDF) | S-PTAM con IMU su esapode; scuotimento e blur |
| https://ieeexplore.ieee.org/document/8870968 | paper ECMR 2019, solo riassunto | esapode con T265 e D435 |
| https://arxiv.org/pdf/2111.15164 , https://arxiv.org/pdf/2107.07243 | paper, solo riassunto | WALK-VIO, VILENS: dipendenza da encoder |
| https://github.com/ori-drs/pronto , https://github.com/UMich-CURLY/drift , https://github.com/RossHartley/invariant-ekf , https://github.com/ShuoYangRobotics/Cerberus | repository | licenze, date, requisiti di propriocezione |
| https://github.com/cra-ros-pkg/robot_localization | repository ufficiale | ramo `jazzy-devel`, BSD |
| https://github.com/ethz-asl/kalibr , https://github.com/yuhang0131/kalibr_ros2 , https://github.com/ori-drs/allan_variance_ros , https://github.com/CruxDevStuff/allan_ros2 | repository | stato di ROS 1 / ROS 2 degli strumenti di calibrazione |
| https://github.com/bnbhat/bno08x_ros2_driver , https://github.com/ctu-mrs/mrs_icm_imu_driver , https://github.com/flynneva/bno055 | repository | driver IMU esterne |
| https://github.com/adityakamath/tof_imager_ros | repository | driver VL53L5CX/L8CX |
| https://www.st.com/resource/en/datasheet/vl53l8cx.pdf | datasheet, solo riassunto | 8x8, 65°, 4 m, 15 Hz |
| https://www.realsenseai.com/products/stereo-depth-camera-module-d421/ | pagina prodotto | FOV e dimensioni della D421 |
| https://www.slamtec.com/en/C1 | pagina prodotto | RPLIDAR C1: 12 m, 5000 campioni/s, zona cieca 0,05 m |
| https://github.com/Myzhar/ldrobot-lidar-ros2 , https://github.com/ldrobotSensorTeam/ldlidar_stl_ros2 , https://github.com/Slamtec/sllidar_ros2 , https://github.com/Livox-SDK/livox_ros_driver2 , https://github.com/unitreerobotics/unilidar_sdk2 , https://github.com/luxonis/depthai-ros , https://github.com/ArduCAM/Arducam_tof_camera , https://github.com/hku-mars/FAST_LIO | repository | manutenzione e licenze dei driver |
| https://unitree.com/L2/ , https://dronexl.co/2026/09/21/livox-mid-360l-lidar-half-point-rate-robots/ , https://waveshare.com/wiki/DTOF_LIDAR_LD19 , https://www.arducam.com/time-of-flight-camera-raspberry-pi/ | produttori, rivenditori, stampa: solo riassunto | prezzi, pesi, consumi [R] |
| https://patents.google.com/patent/US20240053761A1/en , https://arxiv.org/pdf/2606.25765 | brevetto e paper, solo riassunto | punti ciechi in discesa e rimedi |
