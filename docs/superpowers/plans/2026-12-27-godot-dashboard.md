# ROS 2 Robot Dashboard (RealSense D455 + URDF/USD) — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Una dashboard per il robot esapode che mostra il video live della Intel RealSense D455 con livelli sovrapponibili (profondità, IR, telemetria, giroscopio), il robot in 3D (URDF) animato dai joint state, le barre di attivazione dei servo e la scena (USD), senza Foxglove né Gazebo.

**Architecture:** Un pacchetto ROS 2 Python (`robot_dashboard`) contiene un nodo bridge che si iscrive ai topic del robot e li inoltra a un "sink". Il sink di produzione scrive su Rerun (viewer nativo o web); la logica pesante (conversioni, Open3D, lettura USD) sta in moduli puri senza dipendenze ROS, testabili con pytest. Il bridge gira in un container Docker sulla workstation (GPU NVIDIA opzionale); sul robot gira solo il driver `realsense2_camera` e lo stack di controllo.

**Tech Stack:** ROS 2 Jazzy (Ubuntu 24.04, Python 3.12) · realsense-ros (`realsense2_camera`) · Rerun SDK + Viewer · Open3D · OpenUSD (`usd-core`) · `urdf-usd-converter` · pytest · Docker Compose

**Spec:** Sezioni 1–3 di questo stesso file (ricerca, decisioni, requisiti). Leggile prima dei task.

---

## 1. Ricerca (dicembre 2026) — cosa esiste già

Versioni e stato rilevati via web il 2026-12-27. **Vanno riverificati nel Task 0**: non fidarti di questi numeri.

### 1.1 Alternative a Foxglove (visualizzazione / dashboard)

| Progetto | Cos'è | Pro | Contro | Verdetto |
|---|---|---|---|---|
| **Rerun** (rerun.io) | SDK di logging (Py/C++/Rust) + viewer nativo e web, open source | Code-first; URDF supportato (`UrdfTree`, loader integrato); legge MCAP ROS 2; `GridMap` per occupancy grid; viste 2D+3D sincronizzate; un `Pinhole` proietta gli oggetti 3D sull'immagine (overlay percorsi gratis) | Nessun bridge ROS 2 live ufficiale: va scritto (è il nostro nodo). Supporto MCAP ancora "experimental". Nessun loader USD noto | **Scelta primaria** |
| **Viser** (viser.studio) | Libreria Python, client 100% web, primitive 3D + GUI (slider, bottoni) | Ideale per pannelli custom con controlli; funziona via SSH | Nessuna timeline/registrazione; tutto da costruire | **Fase 2**, se servono controlli interattivi |
| **Lichtblick** | Fork open source (MPL-2.0) di Foxglove Studio | Gratis, self-hosted via Docker, stessi pannelli | È Foxglove: stessi limiti di UX che non piacciono | Scartato |
| **Rewire** | Bridge ROS 2 → Rerun standalone (URDF, TF, diagnostica) | Zero codice | Closed source, commerciale | Solo come riferimento di feature |
| **RViz2** | Viewer ROS nativo | Sempre disponibile | Desktop-only, non è una dashboard | Fallback di debug |
| **PlotJuggler** | Serie temporali | Ottimo per angoli/servo | Solo plot | Complementare |
| `rerun-io/cpp-example-ros2-bridge` | Esempio C++ di bridge ROS 2 → Rerun (ha un `realsense.launch`) | Riferimento per mapping messaggi | Esempio, tipi limitati | Da leggere, non da adottare |

### 1.2 Alternative a Gazebo (simulazione — fuori scope di questo piano, solo orientamento)

| Simulatore | Quando ha senso per l'esapode |
|---|---|
| **MuJoCo** | Fisica di contatto veloce su CPU, leggero: prima scelta per locomozione a zampe. Formato MJCF (esiste `mujoco-usd-converter`). |
| **NVIDIA Isaac Sim / Isaac Lab** | USD nativo, sensori simulati (depth camera con rumore), bridge ROS 2. Richiede GPU RTX (requisiti minimi dichiarati per la 6.0: 32 GB RAM, RTX con 16 GB VRAM). |
| **Newton** | Motore fisico GPU open source (NVIDIA + Google DeepMind + Disney Research, Linux Foundation); è l'origine di `urdf-usd-converter`. Ancora giovane. |
| **Webots** | Open source, semplice, pacchetto `webots_ros2`. |
| **Genesis / Drake** | Ricerca; non prioritari qui. |

### 1.3 OpenUSD

- Ultima release vista: **v26.05** (`pip install usd-core`: solo librerie core, niente imaging/Hydra; Python 3.9–3.14). AOUSD ha pubblicato la **Core Spec 1.0**.
- **URDF → USD:** `urdf-usd-converter` (repo `newton-physics/urdf-usd-converter`, Apache-2.0, **alpha**, vista 0.1.0a2). CLI `urdf_usd_converter robot.urdf out_dir`; API `urdf_usd_converter.Converter().convert(urdf, out_dir) -> Sdf.AssetPath`. Basato su OpenUSD Exchange SDK (`usdex.core`).
- **USD nel browser (solo riferimento):** `three.js USDLoader` (limitato), `@needle-tools/usd` (OpenUSD 26.05 in WebAssembly + Hydra delegate three.js).
- **Insidia per chi viene da Maya:** stage in **Y-up e centimetri** (`upAxis=Y`, `metersPerUnit=0.01`). ROS è **Z-up, metri** (REP-103). La conversione è un requisito, non un dettaglio.

### 1.4 Open3D

- Ultima release: **0.19.0** (Python 3.8–3.12, NumPy 2, CUDA 12, backend SYCL sperimentale). Wheel `open3d` e `open3d-cpu` (più leggera, senza CUDA).
- librealsense SDK v2 integrato (`o3d.t.io.RealSenseSensor`) — **non lo usiamo**: la camera è posseduta dal nodo ROS, un secondo client sulla stessa USB andrebbe in conflitto.
- Il Web Visualizer WebRTC **non è supportato su Linux ARM** (quindi niente Open3D-viewer sul Raspberry Pi).
- Ruolo qui: **elaborazione**, non visualizzazione — depth → point cloud, voxel downsample, segmentazione piani RANSAC (pavimento, gradini).

### 1.5 RealSense D455 su ROS 2

- Repo migrato: `IntelRealSense/realsense-ros` → **`realsenseai/realsense-ros`** (branch `ros2-master`); badge di build per rolling, kilted, jazzy, iron. Pacchetti apt `ros-$ROS_DISTRO-realsense2-camera`, `ros-$ROS_DISTRO-realsense2-description` (contiene l'URDF della D455).
- librealsense: ultima vista v2.58.3 (beta).
- Topic di default attesi (da confermare con `ros2 topic list`): `/camera/camera/color/image_raw`, `/camera/camera/color/camera_info`, `/camera/camera/aligned_depth_to_color/image_raw` (richiede `align_depth.enable:=true`), `/camera/camera/infra1/image_rect_raw` (richiede `enable_infra1:=true`, `mono8`), `/camera/camera/imu` (richiede `enable_gyro:=true enable_accel:=true unite_imu_method:=2`).
- La D455 ha un'IMU (giroscopio + accelerometro) ma il driver **non pubblica l'orientamento**: roll e pitch vanno stimati (filtro complementare, Task 5).
- L'IR sinistro (`infra1`) è il punto di vista nativo della depth e **non coincide** con quello della camera colore: per sovrapporlo al video va riproiettato usando la depth allineata (Task 5). Con l'emettitore acceso l'IR mostra il pattern di punti.

### 1.6 Fonti

- https://rerun.io/docs/howto/urdf · https://rerun.io/docs/reference/mcap · https://rerun.io/changelog
- https://github.com/rerun-io/cpp-example-ros2-bridge
- https://viser.studio · https://arxiv.org/abs/2507.22885
- https://github.com/lichtblick-suite/lichtblick
- https://aousd.org/blog/announcing-openusd-v26-05-key-features-and-improvements/
- https://pypi.org/project/urdf-usd-converter/ · https://github.com/newton-physics/urdf-usd-converter
- https://www.open3d.org/docs/latest/tutorial/sensor/realsense.html · https://www.open3d.org/docs/latest/tutorial/visualization/web_visualizer.html
- https://github.com/realsenseai/realsense-ros · https://github.com/realsenseai/librealsense/releases
- https://huggingface.co/blog/nvidia/state-of-simulation-for-physical-ai

### 1.7 Mockup della UI (riferimento visivo vincolante)

- **Mockup aggiornato:** https://claude.ai/artifact/5UN77DkFfEkmZNzBtRx6Pg — canvas "Hexy dashboard — mockup UI", interattivo (i pulsanti dei livelli funzionano, dati finti).
- **Origine:** estende il mockup della sezione "Dashboard" della pagina "Hexy, le scelte da fare" (https://claude.ai/artifact/Nkj5PrDXeX5ARHNtMgpd1i, 25 dic 2026), di cui mantiene palette scura, font IBM Plex, vista camera con livelli, robot dall'alto, barre dei 18 giunti e riquadri di telemetria.
- **Struttura da rispettare** (in Rerun con la blueprint, in Godot alla lettera):
  1. Barra in alto: nome, tempo ROS, stato di `camera`, `IR`, `IMU`, avviso "servo: nessun feedback".
  2. **Video** (sinistra, area più grande): colore come base; pulsanti di livello `Profondità`, `IR`, `Telemetria`, `Giroscopio`, `Percorso`, `Appoggi`, `Ostacoli`; HUD di testo in alto a sinistra; orizzonte giallo al centro.
  3. **Robot 3D** (destra in alto) e **Giroscopio** (destra sotto: roll, pitch, gyro z + grafico x/y/z).
  4. **Attivazione servo** (in basso a sinistra): 6 gruppi per zampa × 3 barre verticali (coxa, femur, tibia), arancio oltre l'85 %.
  5. **Telemetria** (in basso a destra): stato, rete, batteria, ciclo servo, fps camera, CPU di bordo, grafico batteria.
- I livelli `Appoggi` e `Ostacoli` sono nel mockup ma **fuori da questo piano** (servono pianificatore degli appoggi e rilevamento ostacoli): lascia i pulsanti disattivati con etichetta "non disponibile".

### 1.8 Dati di progetto già decisi (dalla sessione del 25–26 dic 2026)

Recuperati dalle scelte salvate nella pagina "Hexy, le scelte da fare". Valgono come default; in caso di conflitto con il repository, vince il repository e lo si annota nel preflight report.

- **Servo:** 18 servo PWM pilotati da 2 × PCA9685, **senza feedback** di posizione, carico o corrente. `/joint_states` contiene quindi gli angoli **comandati**.
- **Nomi dei giunti attesi:** `{L,R}_{front,mid,back}_{coxa,femur,tibia}` (da verificare sull'URDF).
- **A bordo:** Raspberry Pi 4 con ROS 2 Jazzy; disponibile anche un LattePanda 3 Delta. **Calcolo pesante:** host Linux con RTX 2080 Super.
- **Rete:** robot e host comunicano **attraverso Tailscale**, Wi-Fi 5. Il discovery multicast del DDS non attraversa Tailscale.
- **Batteria:** LiPo 2S 7,4 V 8000 mAh. **Sorgente della geometria:** Maya. **Descrizione del robot:** URDF da xacro, USD derivato.
- **Repository:** esiste già (pacchetto `hexapod_gait`, documenti in `docs/research/` sul branch `docs/autonomy-research`). In quella sessione la dashboard scelta era Foxglove: questo piano la sostituisce.

---

## 2. Decisioni di progetto

1. **Viewer = Rerun.** Bridge ROS 2 → Rerun scritto da noi in Python (`rclpy`).
2. **Niente PointCloud2 in rete.** Dal robot arrivano solo color + depth allineata + camera_info. La nuvola 3D la genera Rerun (`DepthImage` + `Pinhole`) e, per l'analisi, Open3D sulla workstation.
3. **URDF = sorgente di verità del robot**, letto da `/robot_description`. **USD = scena/ambiente** (e copia USD del robot generata da URDF con `urdf-usd-converter`).
4. **Rerun non legge USD:** `usd_scene.py` attraversa lo stage con `pxr` e produce mesh triangolate in metri/Z-up, che il sink logga come `Mesh3D` statiche. (Assunzione da verificare nel Task 0; se Rerun nel frattempo ha un loader USD, usalo e riduci il Task 3 al solo wrapper.)
5. **ROS 2 Jazzy** (LTS fino a maggio 2029, Python 3.12 = ultima versione coperta dalle wheel Open3D 0.19). Non usare distro con Python > 3.12 finché Open3D non pubblica wheel compatibili.
6. **Docker sulla workstation** (l'host è Fedora: niente apt ROS nativo). `network_mode: host`, stesso `ROS_DOMAIN_ID` del robot. **Middleware `rmw_zenoh_cpp`** ai due capi, router Zenoh sul robot, endpoint TCP sull'IP Tailscale del robot (il DDS con discovery multicast non funziona attraverso Tailscale).
11. **Immagini compresse in rete, raw solo in locale.** Il robot pubblica colore JPEG (`image_transport` `compressed`) e depth senza perdita (`compressedDepth`, PNG o RVL). Sulla workstation due nodi `image_transport republish` le decomprimono in topic raw locali, che sono quelli letti dal bridge. L'IR viaggia come `compressed` JPEG.
7. **Fuori scope:** simulazione, FBX, controlli/teleop dalla dashboard, navigazione autonoma. Il nodo espone solo la visualizzazione di un `nav_msgs/Path` già pubblicato da altri.
8. **Overlay = livelli Rerun, non pixel fusi.** Il video colore è il livello base di un'unica vista 2D "Video"; depth, IR, HUD telemetria, orizzonte del giroscopio e percorso sono entità separate nello stesso spazio immagine, ciascuna accendibile/spegnibile e con opacità regolabile dal viewer. Niente compositing con OpenCV.
9. **Attivazione servo = valore normalizzato 0..1 per giunto.** I servo attuali non hanno feedback (sezione 1.8), quindi oggi la barra è la **posizione comandata normalizzata** tra i limiti `lower`/`upper` dell'URDF, e la UI lo dichiara ("angolo comandato"). Il codice usa `|effort| / effort_limit` solo se un giorno `/joint_states` pubblicherà `effort` (servo seriali o sensori di corrente).
10. **Telemetria = `sensor_msgs/BatteryState` + `diagnostic_msgs/DiagnosticArray`**, più le grandezze calcolate dal bridge (fps camera, roll/pitch). I topic reali dello stack del robot si rilevano nel Task 0.

## 3. Requisiti

- R1. Vista 2D di color e depth della D455, con timestamp ROS come timeline.
- R2. Vista 3D con: nuvola dalla depth, robot URDF animato da `/joint_states`, albero TF, scena USD.
- R3. Piani rilevati (pavimento/gradini) evidenziati in 3D.
- R4. `nav_msgs/Path` mostrato in 3D e proiettato sull'immagine color.
- R5. Grafici temporali degli angoli di ogni giunto (18 giunti: 6 zampe × 3 DOF).
- R6. Conversione automatica URDF → USD all'avvio se il file USD del robot manca o è più vecchio dell'URDF.
- R7. Fruibile da browser in LAN (web viewer) e da viewer nativo; registrabile su file `.rrd`.
- R8. Sviluppabile e testabile senza hardware (publisher finto).
- R9. Vista "Video": stream colore live come livello base, con livelli sovrapponibili singolarmente: depth (colormap, semitrasparente), IR riproiettato, HUD telemetria (testo), orizzonte artificiale dal giroscopio, percorso pianificato.
- R10. Giroscopio/accelerometro della D455: orizzonte sul video, grafici di velocità angolare (x, y, z) e di roll/pitch stimati.
- R11. Telemetria: tensione batteria, fps camera, roll/pitch e chiavi di diagnostica scelte da parametro, come testo sul video e come serie temporali.
- R12. Barre di attivazione dei servo: un grafico a barre con 18 valori 0..1, aggiornato a ogni `JointState`.
- R13. Ogni livello mancante (IR o IMU non abilitati, nessuna telemetria) lascia funzionare il resto e viene segnalato in `status/`.

---

## Ordine di esecuzione (Godot è il front-end principale)

Decisione dell'utente del 27 dic 2026: la dashboard è **Godot**, fedele al mockup della sezione 1.7. Rerun resta uno strumento facoltativo di debug e registrazione. Esegui i task in quest'ordine, non in quello in cui compaiono nel file:

1. **Task 0** — controlli preliminari.
2. **Task G0** — gate di fattibilità Godot. Va fatto subito perché è il rischio maggiore: se fallisce, fermati e chiedi all'utente prima di scrivere altro.
3. **Task 1, 2, 3, 4, 5** — moduli puri (conversioni, Open3D, USD, URDF, livelli video).
4. **Task G1** — esportazioni per Godot.
5. **Task 7** — nodo bridge, robot finto, launch. Scrivilo contro il protocollo `Sink` e testalo con il `RecordingSink` finto, come previsto; `main()` costruisce i sink dal parametro `sinks` e importa `rerun_sink` solo se `"rerun"` è richiesto.
6. **Task G2** — `RosRepublishSink` e `MultiSink`.
7. **Task G3, G4, G5** — progetto Godot.
8. **Task 8** — verifica con la D455 reale, guardando la finestra Godot.
9. **Task 6** — sink Rerun: **facoltativo**, solo se l'utente lo chiede o se serve registrare e rivedere sessioni (`.rrd`).

Conseguenze sui default: parametro `sinks` = `["ros"]`; argomento di launch `frontend` = `godot`; `rerun-sdk` esce da `requirements.txt` finché il Task 6 non viene fatto; gli Step "end-to-end" dei Task 7 e 8 che citano il web viewer di Rerun si eseguono sulla finestra Godot (Step 5 del Task G5). Il requisito R7 diventa: finestra Godot sulla workstation; la registrazione delle sessioni si fa con `ros2 bag record` (MCAP).

---

## Global Constraints

- ROS 2 **Jazzy**, Ubuntu **24.04**, Python **3.12**. Unità **metri**, assi **Z-up, X avanti** (REP-103); frame radice `base_link`.
- Versioni Python da **pinnare esatte** in `requirements.txt` con i valori trovati nel Task 0 (minimi attesi: `rerun-sdk>=0.32`, `open3d>=0.19`, `usd-core>=26.5`, `urdf-usd-converter` ultima alpha).
- Nessuna dipendenza da Foxglove, `foxglove_bridge`, Gazebo, `cv_bridge`.
- I moduli `conversions`, `cloud_processing`, `usd_scene`, `urdf_utils`, `urdf_convert`, `overlays`, `imu_fusion`, `hud` **non importano `rclpy` né `rerun`**.
- IMU: log limitato a `max_imu_hz`, default **50.0** (il filtro usa comunque tutti i campioni). HUD aggiornato a **5 Hz**.
- Vettori IMU sempre espressi in `base_link` (X avanti, Y sinistra, Z su) prima di filtro e log; angoli in radianti internamente, in gradi solo nel testo dell'HUD.
- Solo `rerun_sink.py` importa `rerun`. Solo `bridge_node.py` importa `rclpy`.
- Sottoscrizioni immagini con QoS `qos_profile_sensor_data`; `/robot_description` e `/tf_static` con durability `TRANSIENT_LOCAL`.
- Frequenza massima di log camera: parametro `max_camera_hz`, default **15.0**. Elaborazione Open3D: parametro `planes_hz`, default **2.0**.
- Portata depth usata: `min_depth=0.4`, `max_depth=6.0` metri (parametri).
- Il bridge **non deve mai terminare** per un messaggio malformato: logga un warning ROS (throttle 5 s) e continua.
- Tutti i comandi di test girano dentro il container: `docker compose run --rm dashboard <cmd>`.
- Commit piccoli, uno per task, messaggi in inglese all'imperativo.

## Review Focus

1. **Camera scollegata o nessun frame da > 2 s** → la dashboard mostra `status/camera = "NO DATA"`; il nodo resta vivo. (Test nel Task 7)
2. **Depth con encoding inatteso o frame tutto a zero** → nessun punto, nessuna eccezione propagata. (Test nei Task 1 e 2)
3. **USD esportato da Maya in Y-up/centimetri** → scena in scala e orientamento corretti. (Test nel Task 3)
4. **Mesh URDF `package://...` non risolvibili nel container** → errore esplicito con elenco dei file mancanti, non un robot vuoto. (Test nel Task 4)
5. **`JointState` con nomi non presenti nell'URDF, o `position` più corto di `name`** → i giunti validi vengono aggiornati, gli altri ignorati. (Test nel Task 7)
6. **IR o IMU non pubblicati** (stream non abilitati nel driver) → video, depth e robot 3D funzionano; `status/ir` e `status/imu` = `"NO DATA"`. (Test nel Task 7)
7. **Pixel senza depth valida nella riproiezione IR, e pausa lunga tra due campioni IMU** → pixel IR a 0 senza artefatti; il filtro si riallinea all'accelerometro invece di integrare un `dt` enorme. (Test nel Task 5)

---

## File Structure

```
ros2_ws/
├── docker/
│   ├── Dockerfile                 # ros:jazzy + venv /opt/venv (--system-site-packages)
│   └── requirements.txt           # versioni pinnate dal Task 0
├── compose.yaml                   # servizio "dashboard", network_mode: host
├── scripts/
│   ├── preflight.sh               # controlli ambiente → docs/preflight-report.md
│   └── fake_robot.py              # publisher sintetico (R8)
├── docs/preflight-report.md
└── src/robot_dashboard/
    ├── package.xml · setup.py · setup.cfg · resource/robot_dashboard
    ├── config/dashboard.yaml      # topic e parametri
    ├── launch/dashboard.launch.py
    ├── robot_dashboard/
    │   ├── types.py               # CameraIntrinsics, MeshData, Plane, Sink (Protocol)
    │   ├── conversions.py         # bytes ROS → numpy
    │   ├── cloud_processing.py    # Open3D
    │   ├── usd_scene.py           # pxr → MeshData
    │   ├── urdf_convert.py        # URDF → USD
    │   ├── urdf_utils.py          # nomi giunti, limiti, mesh mancanti
    │   ├── overlays.py            # riproiezione IR → colore, attivazione servo
    │   ├── imu_fusion.py          # filtro complementare roll/pitch
    │   ├── hud.py                 # orizzonte e righe di testo telemetria
    │   ├── rerun_sink.py          # unica dipendenza da rerun
    │   └── bridge_node.py         # unica dipendenza da rclpy
    └── test/
        ├── test_conversions.py · test_cloud_processing.py · test_usd_scene.py
        ├── test_urdf_convert.py · test_urdf_utils.py · test_overlays.py
        ├── test_imu_fusion.py · test_hud.py · test_rerun_sink.py
        └── test_bridge_node.py
```

Se il repository esiste già con un'altra struttura, **adattati a quella** e riporta la mappatura nel preflight report.

---

### Task 0: Controlli preliminari (gate — niente codice applicativo prima di questo)

**Files:**
- Create: `scripts/preflight.sh`, `docs/preflight-report.md`

**Interfaces:**
- Produces: `docs/preflight-report.md` con le versioni esatte da pinnare e l'elenco topic reali, usati dai Task 1 e 7.

- [ ] **Step 1: Chiedi all'utente** (una sola volta, poi procedi con i default indicati):
  - Conferma dei dati della sezione 1.8 (servo senza feedback, Tailscale, quale scheda è a bordo oggi) ed esistenza di un topic per la tensione della batteria (default: i dati di 1.8 sono validi; nessun topic batteria → il riquadro mostra "n/d").
  - Se oltre a Godot vuole anche il sink Rerun per debug e registrazione (default: no, solo Godot; vedi "Ordine di esecuzione").
  - Percorso dell'URDF dell'esapode, o se va creato (default: non esiste → usa un URDF minimale di test in `test/data/` e segnala il blocco per R2).
  - Percorso della scena USD (default: nessuna → la vista scena resta vuota).
  - Dove gira il driver camera: Raspberry Pi 4, LattePanda o workstation (default: workstation, camera via USB).
  - `ROS_DOMAIN_ID` (default: 0).

- [ ] **Step 2: Scrivi `scripts/preflight.sh`** che stampa una riga `PASS|WARN|FAIL <controllo>: <valore>` per ciascuno di:
  - OS e kernel host; `docker --version`, `docker compose version`
  - `nvidia-smi` (WARN se assente: si userà `open3d-cpu`)
  - Camera: `lsusb | grep -i 8086` e `lsusb -t` → la D455 deve essere su bus **5000M** (USB 3); FAIL se 480M
  - Nel container: `echo $ROS_DISTRO` = `jazzy`; `python3 --version` = 3.12.x
  - Nel container: `rs-enumerate-devices -s` (modello, seriale, firmware)
  - `pip index versions` per `rerun-sdk`, `open3d`, `usd-core`, `urdf-usd-converter` → ultima versione disponibile per cp312
  - `python3 -c "import numpy; print(numpy.__version__)"` di sistema ROS (per decidere il pin di NumPy nel venv)
  - Con il driver avviato: `ros2 topic list` e `ros2 topic hz` sui topic camera (color, depth allineata, camera_info, infra1, imu); WARN se infra1 o imu mancano
  - `ros2 topic echo --once /camera/camera/imu` → annota `frame_id` e verifica che esista la TF statica verso `base_link` o `camera_link`
  - `ros2 topic list -t | grep -Ei "battery|diagnostics|servo|joint"` → elenco dei topic di telemetria reali

- [ ] **Step 3: Verifica sulla documentazione corrente** (web) e annota nel report:
  - Nome esatto delle API Rerun per: avvio server gRPC + web viewer, logging URDF (`log_file_from_path`, `rr.urdf.UrdfTree`), `Pinhole`, `DepthImage` (parametro `meter`), `Mesh3D`, `LineStrips3D`, `Transform3D`, scalari per serie temporali, timeline con timestamp, `BarChart`, `Points2D`/`LineStrips2D` con etichette di testo, opacità e colormap delle immagini, e come la blueprint imposta visibilità e opacità di default per entità in una vista 2D.
  - Se Rerun ha un loader USD nativo (vedi Decisione 4).
  - Se `urdf-usd-converter` installa una propria copia di `pxr` in conflitto con `usd-core` (in tal caso tieni solo quella portata dal converter).
  - Argomenti di launch correnti di `realsense2_camera` (`align_depth.enable`, profili `depth_module.depth_profile`, `rgb_camera.color_profile`).

- [ ] **Step 4: Esegui e salva il report**

Run: `bash scripts/preflight.sh | tee docs/preflight-report.md`
Expected: nessuna riga `FAIL`. Con un `FAIL`, fermati e riferisci all'utente la riga e la correzione proposta.

- [ ] **Step 5: Commit** — `git commit -m "add preflight checks and report"`

---

### Task 1: Scaffold, container, tipi e conversioni

**Files:**
- Create: `docker/Dockerfile`, `docker/requirements.txt`, `compose.yaml`, scheletro pacchetto `ament_python`, `robot_dashboard/types.py`, `robot_dashboard/conversions.py`
- Test: `test/test_conversions.py`

**Interfaces:**
- Consumes: versioni dal preflight report.
- Produces (`types.py`):
  - `@dataclass(frozen=True) CameraIntrinsics(fx: float, fy: float, cx: float, cy: float, width: int, height: int)`
  - `@dataclass MeshData(path: str, vertices: np.ndarray, triangles: np.ndarray, color: tuple[int, int, int] | None)` — `vertices` float32 (N,3) metri Z-up in world; `triangles` int32 (M,3)
  - `@dataclass Plane(normal: np.ndarray, d: float, points: np.ndarray)` — piano `normal·p + d = 0`, `normal` unitario (3,), `points` float32 (K,3)
  - `class Sink(Protocol)` con i metodi:
    - `log_robot_description(urdf_xml: str) -> None`
    - `log_joint_states(names: Sequence[str], positions: Sequence[float], stamp_ns: int) -> None`
    - `log_transform(parent: str, child: str, translation: Sequence[float], quat_xyzw: Sequence[float], stamp_ns: int, static: bool) -> None`
    - `log_camera(frame_id: str, intr: CameraIntrinsics, color_rgb: np.ndarray | None, depth_m: np.ndarray | None, stamp_ns: int) -> None`
    - `log_scene(meshes: Sequence[MeshData]) -> None`
    - `log_planes(frame_id: str, planes: Sequence[Plane], stamp_ns: int) -> None`
    - `log_path(frame_id: str, points_xyz: np.ndarray, stamp_ns: int) -> None`
    - `log_status(key: str, text: str) -> None`
    - `log_ir(ir_in_color: np.ndarray, stamp_ns: int) -> None` — uint8 (H,W) già riproiettato alla risoluzione colore
    - `log_imu(gyro_xyz: Sequence[float], roll: float, pitch: float, stamp_ns: int) -> None`
    - `log_hud(lines: Sequence[str], horizon: tuple[tuple[float, float], tuple[float, float]] | None, stamp_ns: int) -> None`
    - `log_servo_activation(names: Sequence[str], values: Sequence[float], stamp_ns: int) -> None` — `values` in [0, 1]
    - `log_scalar(key: str, value: float, stamp_ns: int) -> None` — telemetria generica, es. `"battery/voltage"`
  - `@dataclass(frozen=True) JointLimit(lower: float, upper: float, effort: float)`
- Produces (`conversions.py`):
  - `image_to_gray(data: bytes, width: int, height: int, encoding: str, step: int) -> np.ndarray` — uint8 (H,W); accetta `"mono8"` e `"mono16"` (scalato a 8 bit dividendo per 256); altri → `ValueError`
  - `depth_to_meters(data: bytes, width: int, height: int, encoding: str) -> np.ndarray` — float32 (H,W); `"16UC1"` = millimetri, `"32FC1"` = metri; altri encoding → `ValueError`; NaN/inf → 0.0
  - `image_to_rgb(data: bytes, width: int, height: int, encoding: str, step: int) -> np.ndarray` — uint8 (H,W,3); accetta `"rgb8"`, `"bgr8"`; rispetta `step` (padding di riga); altri → `ValueError`
  - `intrinsics_from_camera_info(k: Sequence[float], width: int, height: int) -> CameraIntrinsics` — `k` è la matrice 3×3 row-major di `CameraInfo`

- [ ] **Step 1: Dockerfile e compose.** Base `ros:jazzy`; apt `ros-jazzy-realsense2-camera ros-jazzy-realsense2-description ros-jazzy-robot-state-publisher python3-venv`; venv `/opt/venv` con `--system-site-packages`, `pip install -r requirements.txt`; entrypoint che fa source di ROS, del venv e di `install/setup.bash` se esiste. Compose: `network_mode: host`, `ipc: host`, volume del workspace, `ROS_DOMAIN_ID` da env, device `/dev/bus/usb` e regole udev solo se dal Task 0 il driver gira sulla workstation.

- [ ] **Step 2: Scrivi i test (falliscono)**

```python
def test_depth_16uc1_is_millimetres():
    data = np.array([[1000, 0], [2500, 65535]], dtype=np.uint16).tobytes()
    out = depth_to_meters(data, 2, 2, "16UC1")
    assert out.dtype == np.float32 and out.shape == (2, 2)
    np.testing.assert_allclose(out, [[1.0, 0.0], [2.5, 65.535]], rtol=1e-6)

def test_depth_32fc1_nan_becomes_zero():
    data = np.array([[np.nan, 1.5]], dtype=np.float32).tobytes()
    np.testing.assert_array_equal(depth_to_meters(data, 2, 1, "32FC1"), [[0.0, 1.5]])

def test_depth_unknown_encoding_raises():
    with pytest.raises(ValueError):
        depth_to_meters(b"\x00" * 4, 2, 2, "mono8")

def test_bgr8_is_swapped_and_row_padding_ignored():
    row = bytes([10, 20, 30, 40, 50, 60]) + b"\xff\xff"   # 2 px + 2 byte padding
    out = image_to_rgb(row, 2, 1, "bgr8", step=8)
    np.testing.assert_array_equal(out, [[[30, 20, 10], [60, 50, 40]]])

def test_intrinsics_from_k():
    intr = intrinsics_from_camera_info([600, 0, 320, 0, 610, 240, 0, 0, 1], 640, 480)
    assert intr == CameraIntrinsics(600, 610, 320, 240, 640, 480)

def test_mono16_is_scaled_to_8_bit():
    data = np.array([[0, 256, 65535]], dtype=np.uint16).tobytes()
    np.testing.assert_array_equal(image_to_gray(data, 3, 1, "mono16", step=6), [[0, 1, 255]])

def test_gray_rejects_colour_encoding():
    with pytest.raises(ValueError):
        image_to_gray(b"\x00" * 3, 1, 1, "rgb8", step=3)
```

- [ ] **Step 3: Verifica che falliscano** — `docker compose run --rm dashboard python3 -m pytest src/robot_dashboard/test/test_conversions.py -v` → FAIL (ImportError)
- [ ] **Step 4: Implementa `types.py` e `conversions.py`** (solo NumPy, `np.frombuffer` + reshape).
- [ ] **Step 5: Verifica che passino** — stesso comando → 7 passed
- [ ] **Step 6: Commit** — `git commit -m "scaffold robot_dashboard with types and conversions"`

---

### Task 2: Elaborazione point cloud con Open3D

**Files:**
- Create: `robot_dashboard/cloud_processing.py`
- Test: `test/test_cloud_processing.py`

**Interfaces:**
- Consumes: `CameraIntrinsics`, `Plane`.
- Produces:
  - `depth_to_cloud(depth_m: np.ndarray, intr: CameraIntrinsics, voxel_size: float = 0.02, min_depth: float = 0.4, max_depth: float = 6.0) -> np.ndarray` — float32 (N,3) nel frame ottico camera (Z avanti); scarta depth fuori da `[min_depth, max_depth]`; applica voxel downsample; frame vuoto → array (0,3)
  - `segment_planes(points: np.ndarray, max_planes: int = 4, distance_threshold: float = 0.02, min_inliers: int = 500) -> list[Plane]` — RANSAC iterativo (`segment_plane`, rimuovi inlier, ripeti); ordinati per numero di inlier decrescente; meno di `min_inliers` punti → `[]`

- [ ] **Step 1: Scrivi i test (falliscono)**

```python
INTR = CameraIntrinsics(600.0, 600.0, 320.0, 240.0, 640, 480)

def test_flat_wall_at_two_metres():
    pts = depth_to_cloud(np.full((480, 640), 2.0, np.float32), INTR)
    assert pts.shape[1] == 3 and len(pts) > 1000
    np.testing.assert_allclose(pts[:, 2], 2.0, atol=1e-3)

def test_all_zero_depth_gives_empty_cloud():
    assert depth_to_cloud(np.zeros((480, 640), np.float32), INTR).shape == (0, 3)

def test_out_of_range_depth_is_dropped():
    d = np.full((480, 640), 9.0, np.float32)
    assert len(depth_to_cloud(d, INTR, max_depth=6.0)) == 0

def test_two_steps_are_two_planes():
    rng = np.random.default_rng(0)
    floor = np.c_[rng.uniform(0, 1, 4000), rng.uniform(0, 1, 4000), np.zeros(4000)]
    step = np.c_[rng.uniform(1, 2, 3000), rng.uniform(0, 1, 3000), np.full(3000, 0.15)]
    planes = segment_planes(np.vstack([floor, step]).astype(np.float32))
    assert len(planes) == 2
    for p in planes:
        assert abs(abs(p.normal[2]) - 1.0) < 0.02
    heights = sorted(abs(p.d) for p in planes)
    assert abs(heights[1] - heights[0] - 0.15) < 0.02

def test_too_few_points_gives_no_planes():
    assert segment_planes(np.zeros((10, 3), np.float32)) == []
```

- [ ] **Step 2: Verifica che falliscano** — `... pytest src/robot_dashboard/test/test_cloud_processing.py -v` → FAIL
- [ ] **Step 3: Implementa** con `o3d.geometry.PointCloud` (API legacy, CPU). Back-projection vettorizzata in NumPy, poi `voxel_down_sample`. Fissa il seed RANSAC (`o3d.utility.random.seed(0)`) per test deterministici.
- [ ] **Step 4: Verifica che passino** → 5 passed
- [ ] **Step 5: Commit** — `git commit -m "add open3d depth-to-cloud and plane segmentation"`

---

### Task 3: Scena USD e conversione URDF → USD

**Files:**
- Create: `robot_dashboard/usd_scene.py`, `robot_dashboard/urdf_convert.py`, `test/data/two_link.urdf` (due link con `<box>`, un giunto `revolute`)
- Test: `test/test_usd_scene.py`, `test/test_urdf_convert.py`

**Interfaces:**
- Consumes: `MeshData`.
- Produces:
  - `load_usd_meshes(usd_path: str | Path, time_code: float | None = None) -> list[MeshData]` — attraversa lo stage composto (`Usd.PrimRange` con istanze), per ogni `UsdGeom.Mesh` visibile: punti × trasformazione world (`UsdGeom.XformCache`), × `metersPerUnit`, rotazione Y-up → Z-up se `upAxis == "Y"` (`(x, y, z) → (x, −z, y)`), triangolazione a ventaglio dei poligoni, `displayColor` costante → `color`. File inesistente → `FileNotFoundError`. Stage senza mesh → `[]`.
  - `urdf_to_usd(urdf_path: Path, out_dir: Path) -> Path` — chiama `urdf_usd_converter.Converter().convert(str(urdf_path), str(out_dir))`, ritorna il percorso del file USD radice.
  - `ensure_robot_usd(urdf_path: Path, out_dir: Path) -> Path` — riconverte solo se l'USD manca o ha mtime precedente all'URDF (R6).

- [ ] **Step 1: Scrivi i test (falliscono)**

```python
def _maya_like_stage(path):                      # Y-up, centimetri
    stage = Usd.Stage.CreateNew(str(path))
    UsdGeom.SetStageUpAxis(stage, UsdGeom.Tokens.y)
    UsdGeom.SetStageMetersPerUnit(stage, 0.01)
    xf = UsdGeom.Xform.Define(stage, "/World/Geo")
    xf.AddTranslateOp().Set(Gf.Vec3d(0, 100, 0))  # 1 m verso l'alto (Y)
    m = UsdGeom.Mesh.Define(stage, "/World/Geo/Quad")
    m.CreatePointsAttr([(-50, 0, -50), (50, 0, -50), (50, 0, 50), (-50, 0, 50)])
    m.CreateFaceVertexCountsAttr([4])
    m.CreateFaceVertexIndicesAttr([0, 1, 2, 3])
    stage.Save()

def test_y_up_centimetres_becomes_z_up_metres(tmp_path):
    _maya_like_stage(tmp_path / "s.usda")
    (mesh,) = load_usd_meshes(tmp_path / "s.usda")
    assert mesh.path == "/World/Geo/Quad"
    assert mesh.vertices.dtype == np.float32 and mesh.triangles.shape == (2, 3)
    np.testing.assert_allclose(mesh.vertices.mean(axis=0), [0, 0, 1.0], atol=1e-5)
    np.testing.assert_allclose(np.ptp(mesh.vertices, axis=0), [1.0, 1.0, 0.0], atol=1e-5)

def test_missing_file_raises(tmp_path):
    with pytest.raises(FileNotFoundError):
        load_usd_meshes(tmp_path / "nope.usd")

def test_stage_without_meshes_is_empty(tmp_path):
    Usd.Stage.CreateNew(str(tmp_path / "e.usda")).Save()
    assert load_usd_meshes(tmp_path / "e.usda") == []

def test_urdf_converts_and_loads(tmp_path):
    usd = urdf_to_usd(DATA / "two_link.urdf", tmp_path)
    assert usd.exists() and Usd.Stage.Open(str(usd)).GetDefaultPrim().IsValid()
    assert len(load_usd_meshes(usd)) >= 2

def test_ensure_robot_usd_skips_when_fresh(tmp_path):
    first = ensure_robot_usd(DATA / "two_link.urdf", tmp_path)
    mtime = first.stat().st_mtime_ns
    assert ensure_robot_usd(DATA / "two_link.urdf", tmp_path).stat().st_mtime_ns == mtime
```

- [ ] **Step 2: Verifica che falliscano** → FAIL
- [ ] **Step 3: Implementa i due moduli.** Nota: il converter può emettere primitive (`UsdGeom.Cube`) al posto di mesh per i `<box>`: in quel caso estendi `load_usd_meshes` a `Cube` generando gli 8 vertici/12 triangoli, e aggiungi un test dedicato.
- [ ] **Step 4: Verifica che passino** → tutti passed
- [ ] **Step 5: Commit** — `git commit -m "add usd scene loader and urdf-to-usd conversion"`

---

### Task 4: Utilità URDF

**Files:**
- Create: `robot_dashboard/urdf_utils.py`
- Test: `test/test_urdf_utils.py`

**Interfaces:**
- Produces:
  - `movable_joint_names(urdf_xml: str) -> set[str]` — tutti i `<joint>` con `type != "fixed"`; XML non valido → `ValueError`
  - `unresolved_mesh_paths(urdf_xml: str, resolve: Callable[[str], Path | None]) -> list[str]` — elenco dei `filename` di `<mesh>` per cui `resolve` ritorna `None` o un percorso inesistente; `resolve` di produzione risolve `package://` con `ament_index_python` e `file://`
  - `class MissingMeshesError(RuntimeError)` con attributo `paths: list[str]`
  - `joint_limits(urdf_xml: str) -> dict[str, JointLimit]` — per ogni giunto non `fixed` con `<limit>`; attributi mancanti → 0.0; giunti senza `<limit>` (es. `continuous`) non compaiono

- [ ] **Step 1: Scrivi i test (falliscono)**

```python
URDF = """<robot name="r">
  <link name="a"><visual><geometry><mesh filename="package://hexy/meshes/a.stl"/></geometry></visual></link>
  <link name="b"/><link name="c"/>
  <joint name="coxa_1" type="revolute"><parent link="a"/><child link="b"/></joint>
  <joint name="mount" type="fixed"><parent link="b"/><child link="c"/></joint>
</robot>"""

def test_movable_joint_names_excludes_fixed():
    assert movable_joint_names(URDF) == {"coxa_1"}

def test_invalid_xml_raises():
    with pytest.raises(ValueError):
        movable_joint_names("<robot")

def test_unresolved_mesh_paths_lists_missing():
    assert unresolved_mesh_paths(URDF, lambda uri: None) == ["package://hexy/meshes/a.stl"]

def test_resolved_mesh_is_not_listed(tmp_path):
    f = tmp_path / "a.stl"; f.write_bytes(b"x")
    assert unresolved_mesh_paths(URDF, lambda uri: f) == []

def test_joint_limits_reads_limit_tag():
    xml = URDF.replace('<joint name="coxa_1" type="revolute">',
                       '<joint name="coxa_1" type="revolute"><limit lower="-1.0" upper="1.0" effort="2.5"/>')
    assert joint_limits(xml) == {"coxa_1": JointLimit(-1.0, 1.0, 2.5)}

def test_joint_without_limit_is_absent():
    assert joint_limits(URDF) == {}
```

- [ ] **Step 2: Verifica che falliscano** → FAIL
- [ ] **Step 3: Implementa** con `xml.etree.ElementTree`.
- [ ] **Step 4: Verifica che passino** → 6 passed
- [ ] **Step 5: Commit** — `git commit -m "add urdf joint and mesh path utilities"`

---

### Task 5: Livelli video — IR, IMU, HUD, attivazione servo

**Files:**
- Create: `robot_dashboard/overlays.py`, `robot_dashboard/imu_fusion.py`, `robot_dashboard/hud.py`
- Test: `test/test_overlays.py`, `test/test_imu_fusion.py`, `test/test_hud.py`

**Interfaces:**
- Consumes: `CameraIntrinsics`, `JointLimit`.
- Produces (`overlays.py`):
  - `warp_ir_to_color(ir: np.ndarray, depth_color_m: np.ndarray, intr_color: CameraIntrinsics, intr_ir: CameraIntrinsics, t_ir_from_color: np.ndarray) -> np.ndarray` — uint8 alla risoluzione colore. Per ogni pixel colore con depth > 0: back-projection nel frame colore, trasformazione 4×4 nel frame IR, proiezione, campionamento nearest. Pixel senza depth o fuori dall'immagine IR → 0.
  - `servo_activation(names: Sequence[str], positions: Sequence[float], efforts: Sequence[float], limits: Mapping[str, JointLimit]) -> list[float]` — un valore in [0, 1] per nome, secondo la Decisione 9; `efforts` può essere vuoto; giunto senza limiti → 0.0
- Produces (`imu_fusion.py`):
  - `class ComplementaryFilter` con `__init__(self, alpha: float = 0.98, max_dt: float = 0.5)` e `update(self, gyro_xyz: Sequence[float], accel_xyz: Sequence[float], dt: float) -> tuple[float, float]` → `(roll, pitch)` in radianti, vettori in `base_link`. Al primo campione, o se `dt <= 0` o `dt > max_dt`, ritorna la sola stima da accelerometro: `roll = atan2(ay, az)`, `pitch = atan2(-ax, hypot(ay, az))`. Accelerazione di norma < 1e-6 → mantiene l'ultima stima.
- Produces (`hud.py`):
  - `horizon_line(roll: float, pitch: float, intr: CameraIntrinsics) -> tuple[tuple[float, float], tuple[float, float]]` — segmento in pixel passante per `(cx, cy + fy·tan(pitch))`, inclinato di `-roll`, lungo quanto `width`
  - `format_lines(fps: float, roll: float, pitch: float, battery_v: float | None, extra: Mapping[str, str]) -> list[str]` — righe fisse nell'ordine: `"FPS 15.0"`, `"ROLL +3.0°  PITCH -1.5°"`, `"BATT 7.4 V"` (omessa se `None`), poi `"<KEY> <value>"` per ogni voce di `extra` in ordine alfabetico

- [ ] **Step 1: Scrivi i test (falliscono)**

```python
INTR = CameraIntrinsics(600.0, 600.0, 320.0, 240.0, 640, 480)

def test_warp_identity_copies_ir_where_depth_is_valid():
    ir = np.arange(480 * 640, dtype=np.uint32).reshape(480, 640).astype(np.uint8)
    depth = np.full((480, 640), 2.0, np.float32); depth[:, :100] = 0.0
    out = warp_ir_to_color(ir, depth, INTR, INTR, np.eye(4))
    assert out.dtype == np.uint8 and out.shape == (480, 640)
    np.testing.assert_array_equal(out[:, 100:], ir[:, 100:])
    assert not out[:, :100].any()

def test_warp_shifted_camera_moves_pixels():
    ir = np.zeros((480, 640), np.uint8); ir[240, 380] = 255
    t = np.eye(4); t[0, 3] = 0.2                       # punto a 2 m: 0.2 m → 60 px
    out = warp_ir_to_color(ir, np.full((480, 640), 2.0, np.float32), INTR, INTR, t)
    assert out[240, 320] == 255

def test_activation_prefers_effort_over_position():
    lim = {"a": JointLimit(-1.0, 1.0, 2.0)}
    assert servo_activation(["a"], [0.0], [-1.0], lim) == [0.5]

def test_activation_falls_back_to_normalised_position():
    lim = {"a": JointLimit(-1.0, 1.0, 0.0)}
    assert servo_activation(["a"], [0.5], [], lim) == [0.75]

def test_activation_is_clipped_and_unknown_joint_is_zero():
    lim = {"a": JointLimit(-1.0, 1.0, 2.0)}
    assert servo_activation(["a", "ghost"], [0.0, 0.0], [9.0, 9.0], lim) == [1.0, 0.0]

def test_filter_level_robot_is_zero():
    assert ComplementaryFilter().update([0, 0, 0], [0, 0, 9.81], 0.01) == pytest.approx((0.0, 0.0))

def test_filter_converges_to_accelerometer_tilt():
    f, a = ComplementaryFilter(), [0.0, 9.81 * math.sin(math.radians(30)), 9.81 * math.cos(math.radians(30))]
    for _ in range(500):
        roll, pitch = f.update([0, 0, 0], a, 0.01)
    assert math.degrees(roll) == pytest.approx(30.0, abs=0.5) and pitch == pytest.approx(0.0, abs=1e-3)

def test_filter_integrates_gyro_between_samples():
    f = ComplementaryFilter(alpha=1.0)
    f.update([0, 0, 0], [0, 0, 9.81], 0.01)
    roll, _ = f.update([1.0, 0, 0], [0, 0, 9.81], 0.1)
    assert roll == pytest.approx(0.1)

def test_filter_resets_after_long_gap():
    f = ComplementaryFilter(alpha=1.0)
    f.update([0, 0, 0], [0, 0, 9.81], 0.01)
    assert f.update([5.0, 0, 0], [0, 0, 9.81], 30.0) == pytest.approx((0.0, 0.0))

def test_horizon_is_centred_when_level():
    assert horizon_line(0.0, 0.0, INTR) == pytest.approx(((0.0, 240.0), (640.0, 240.0)))

def test_horizon_moves_down_when_pitching_up():
    (_, y0), (_, y1) = horizon_line(0.0, math.radians(10), INTR)
    assert y0 == y1 == pytest.approx(240.0 + 600.0 * math.tan(math.radians(10)))

def test_hud_lines_order_and_format():
    assert format_lines(15.0, math.radians(3), math.radians(-1.5), 7.4, {"temp": "41C", "cpu": "35%"}) == [
        "FPS 15.0", "ROLL +3.0°  PITCH -1.5°", "BATT 7.4 V", "CPU 35%", "TEMP 41C"]

def test_hud_omits_battery_when_unknown():
    assert format_lines(15.0, 0.0, 0.0, None, {}) == ["FPS 15.0", "ROLL +0.0°  PITCH +0.0°"]
```

- [ ] **Step 2: Verifica che falliscano** — `... pytest src/robot_dashboard/test/test_overlays.py src/robot_dashboard/test/test_imu_fusion.py src/robot_dashboard/test/test_hud.py -v` → FAIL
- [ ] **Step 3: Implementa i tre moduli** (solo NumPy e `math`). `warp_ir_to_color` completamente vettorizzato, senza cicli Python sui pixel.
- [ ] **Step 4: Verifica che passino** → 13 passed
- [ ] **Step 5: Commit** — `git commit -m "add ir reprojection, imu filter, hud and servo activation"`

---

### Task 6: Sink Rerun

**Files:**
- Create: `robot_dashboard/rerun_sink.py`
- Test: `test/test_rerun_sink.py`

**Interfaces:**
- Consumes: `Sink`, `CameraIntrinsics`, `MeshData`, `Plane`; nomi API Rerun dal preflight report.
- Produces:
  - `class RerunSink` (implementa `Sink`) con `__init__(self, app_id: str = "robot_dashboard", serve: bool = True, grpc_port: int = 9876, web_port: int = 9090, save_path: Path | None = None)`. `serve=True` → server gRPC + web viewer; `save_path` → scrive anche su `.rrd`.
  - Entity path (costanti di modulo, usate anche dalla blueprint):
    - `ROBOT = "world/robot"` · `SCENE = "world/scene"` · `TF = "world/tf"`
    - `CAMERA = "world/camera"` → immagine `world/camera/color`, depth `world/camera/depth`, IR `world/camera/ir`, HUD `world/camera/hud/text` e `world/camera/hud/horizon`
    - `PLANES = "world/planes"` (`/0`, `/1`, …) · `PATH = "world/path"`
    - `JOINTS = "telemetry/joints"` (`/<nome_giunto>`) · `STATUS = "status"` (`/<key>`)
    - `SERVOS = "telemetry/servos/activation"` (BarChart) · `IMU = "telemetry/imu"` (`/gyro/x|y|z`, `/roll`, `/pitch`) · `SCALARS = "telemetry/values"` (`/<key>`)
  - `RerunSink.servo_bar_order(self, names: Sequence[str]) -> list[str]` — ordine delle barre (alfabetico), usato da `log_servo_activation`
  - Timeline: una sola, nome `"ros_time"`, valorizzata da `stamp_ns`. `log_scene`, `log_robot_description` e le trasformazioni `static=True` sono log statici.
  - `default_blueprint()` — layout a due colonne. Sinistra: vista 2D **"Video"** con origine `world/camera` (livelli: `color` visibile; `depth` colormap turbo, opacità 0.5, nascosto di default; `ir` opacità 0.6, nascosto di default; `hud/text`, `hud/horizon` e `world/path` visibili) sopra la vista grafico a barre **"Servo"** (`telemetry/servos/activation`). Destra: vista 3D **"Robot"** (`world`) sopra una riga con serie temporali `telemetry/imu`, serie temporali `telemetry/joints` + `telemetry/values`, testo `status`.

Comportamento vincolante:
- `log_camera` logga il `Pinhole` su `world/camera` e le immagini come figli: così il viewer back-proietta la depth in 3D e proietta `world/path` sul color (R4). `DepthImage` in metri (`meter=1.0`).
- `log_joint_states` aggiorna le trasformazioni dei giunti dell'URDF caricato (via `UrdfTree`) **e** logga uno scalare in radianti per giunto (R5).
- `log_planes` logga ogni piano come nuvola di punti con colore fisso per indice (0 verde, 1 arancio, 2 azzurro, 3 magenta) e svuota gli indici non più presenti.
- `log_hud`: una riga di testo per etichetta, ancorata in alto a sinistra a partire da (12, 20) px con passo verticale 22 px; `horizon` come segmento 2D giallo, rimosso se `None`.
- `log_servo_activation`: l'ordine delle barre è l'ordine alfabetico dei nomi, fisso tra un frame e l'altro; logga anche l'elenco dei nomi una sola volta come testo statico su `status/servo_order`, perché il grafico a barre può non mostrare etichette per barra.
- `log_ir`: immagine a un canale sullo stesso spazio pixel del colore (stessa risoluzione).

- [ ] **Step 1: Scrivi i test (falliscono)** — sink con `serve=False, save_path=tmp_path / "out.rrd"`:

```python
def test_sink_records_all_streams(tmp_path, two_link_urdf_xml):
    sink = RerunSink(serve=False, save_path=tmp_path / "out.rrd")
    intr = CameraIntrinsics(600, 600, 320, 240, 640, 480)
    sink.log_robot_description(two_link_urdf_xml)
    sink.log_joint_states(["joint_1"], [0.5], 1_000_000_000)
    sink.log_transform("base_link", "camera_link", [0, 0, 0.1], [0, 0, 0, 1], 0, static=True)
    sink.log_camera("camera_color_optical_frame", intr,
                    np.zeros((480, 640, 3), np.uint8), np.ones((480, 640), np.float32), 1_000_000_000)
    sink.log_scene([MeshData("/W/q", np.zeros((3, 3), np.float32), np.array([[0, 1, 2]], np.int32), None)])
    sink.log_planes("camera_color_optical_frame", [Plane(np.array([0, 0, 1.0]), 0.0, np.zeros((5, 3), np.float32))], 1_000_000_000)
    sink.log_path("base_link", np.array([[0, 0, 0], [1, 0, 0]], np.float32), 1_000_000_000)
    sink.log_status("camera", "OK")
    sink.log_ir(np.zeros((480, 640), np.uint8), 1_000_000_000)
    sink.log_imu([0.0, 0.1, 0.0], 0.05, -0.02, 1_000_000_000)
    sink.log_hud(["FPS 15.0"], ((0.0, 240.0), (640.0, 240.0)), 1_000_000_000)
    sink.log_hud(["FPS 15.0"], None, 1_100_000_000)
    sink.log_servo_activation(["b", "a"], [0.2, 0.9], 1_000_000_000)
    sink.log_scalar("battery/voltage", 7.4, 1_000_000_000)
    sink.close()
    assert (tmp_path / "out.rrd").stat().st_size > 0

def test_servo_bars_are_sorted_by_name(tmp_path):
    sink = RerunSink(serve=False, save_path=tmp_path / "o.rrd")
    assert sink.servo_bar_order(["femur_2", "coxa_1", "tibia_1"]) == ["coxa_1", "femur_2", "tibia_1"]
    sink.close()

def test_empty_inputs_do_not_raise(tmp_path):
    sink = RerunSink(serve=False, save_path=tmp_path / "o.rrd")
    sink.log_scene([]); sink.log_planes("f", [], 0); sink.log_path("f", np.zeros((0, 3), np.float32), 0)
    sink.log_joint_states([], [], 0)
    sink.close()
```

- [ ] **Step 2: Verifica che falliscano** → FAIL
- [ ] **Step 3: Implementa `RerunSink`** (aggiungi `close()` che fa flush). Usa un `RecordingStream` esplicito, non lo stato globale, così i test sono isolati.
- [ ] **Step 4: Verifica che passino** → 3 passed. In più, controllo dei contenuti: `rerun rrd print /tmp/.../out.rrd` (o il comando equivalente della versione pinnata) deve elencare tutti gli entity path del blocco Interfaces.
- [ ] **Step 5: Commit** — `git commit -m "add rerun sink with dashboard blueprint"`

---

### Task 7: Nodo bridge, robot finto, launch

**Files:**
- Create: `robot_dashboard/bridge_node.py`, `scripts/fake_robot.py`, `launch/dashboard.launch.py`, `config/dashboard.yaml`
- Modify: `setup.py` (entry point `dashboard_bridge = robot_dashboard.bridge_node:main`, install di `launch/` e `config/`)
- Test: `test/test_bridge_node.py`

**Interfaces:**
- Consumes: tutto ciò che è prodotto dai Task 1–6.
- Produces:
  - `class DashboardBridge(rclpy.node.Node)` con `__init__(self, sink: Sink, parameter_overrides: list[Parameter] | None = None)`
  - `main()` — costruisce `RerunSink` dai parametri e fa spin
  - Parametri (default in `config/dashboard.yaml`):

| Parametro | Default |
|---|---|
| `color_topic` | `/camera/camera/color/image_raw` |
| `depth_topic` | `/camera/camera/aligned_depth_to_color/image_raw` |
| `camera_info_topic` | `/camera/camera/color/camera_info` |
| `ir_topic` | `/camera/camera/infra1/image_rect_raw` |
| `ir_camera_info_topic` | `/camera/camera/infra1/camera_info` |
| `imu_topic` | `/camera/camera/imu` |
| `battery_topic` | `/battery_state` |
| `diagnostics_topic` | `/diagnostics` |
| `hud_diagnostic_keys` | `[]` (chiavi di `DiagnosticArray` da mostrare) |
| `max_imu_hz` | `50.0` |
| `joint_states_topic` | `/joint_states` |
| `path_topic` | `/plan` |
| `scene_usd` | `""` (vuoto = nessuna scena) |
| `robot_usd_dir` | `""` (vuoto = non convertire) |
| `max_camera_hz` | `15.0` |
| `planes_hz` | `2.0` |
| `min_depth` / `max_depth` | `0.4` / `6.0` |
| `stale_after_s` | `2.0` |
| `serve` / `grpc_port` / `web_port` | `true` / `9876` / `9090` |
| `save_path` | `""` |

Comportamento vincolante:
- `/robot_description` (`std_msgs/String`, TRANSIENT_LOCAL): alla ricezione calcola `unresolved_mesh_paths`; se non vuoto → `sink.log_status("robot", "MISSING MESHES: ...")` e log ROS di errore con l'elenco; altrimenti `sink.log_robot_description`. Se `robot_usd_dir` non è vuoto, chiama `ensure_robot_usd`.
- `/joint_states`: tronca a `min(len(name), len(position))`, scarta i nomi non in `movable_joint_names`, poi `sink.log_joint_states` e `sink.log_servo_activation` (valori da `servo_activation` con i `joint_limits` dell'URDF; `effort` usato solo se lungo quanto `name`).
- IR: richiede ultimo `CameraInfo` IR, ultimo depth allineato, intrinseci colore e la TF statica `color_optical_frame → infra1_optical_frame` (lookup con `tf2_ros.Buffer`); poi `warp_ir_to_color` → `sink.log_ir`, limitato a `max_camera_hz`. Finché manca un ingrediente, scarta il frame.
- IMU: ruota `angular_velocity` e `linear_acceleration` in `base_link` (TF statica dal `frame_id` del messaggio; se `base_link` non esiste usa `camera_link`), aggiorna `ComplementaryFilter` a ogni campione con `dt` dai timestamp del messaggio, chiama `sink.log_imu` al massimo a `max_imu_hz`.
- Telemetria: `BatteryState.voltage` → `sink.log_scalar("battery/voltage", ...)`; da `DiagnosticArray` solo le chiavi in `hud_diagnostic_keys` (valori numerici anche come `log_scalar("diag/<key>", ...)`).
- Timer a 5 Hz: `sink.log_hud(format_lines(...), horizon_line(...) se l'IMU è fresca altrimenti None, ...)`. Gli fps sono i frame colore ricevuti nell'ultimo secondo.
- Il timer di stato a 1 Hz copre anche `status/ir` e `status/imu` con la stessa regola di `status/camera`.
- `/tf` e `/tf_static`: ogni trasformazione → `sink.log_transform`.
- Color e depth: gestiti in modo indipendente, ciascuno limitato a `max_camera_hz`; serve l'ultimo `CameraInfo` (finché manca, scarta i frame). Errori di conversione → warning throttle 5 s, nessuna eccezione.
- Timer a `planes_hz`: ultimo depth → `depth_to_cloud` → `segment_planes` → `sink.log_planes`. L'elaborazione gira in un `MutuallyExclusiveCallbackGroup` separato con `MultiThreadedExecutor`, per non bloccare le callback camera.
- Timer a 1 Hz: `sink.log_status("camera", "OK")` se l'ultimo frame ha meno di `stale_after_s`, altrimenti `"NO DATA"`.
- `scene_usd` non vuoto → all'avvio `load_usd_meshes` → `sink.log_scene`; file mancante → `log_status("scene", "FILE NOT FOUND: <path>")`, il nodo parte comunque.
- `fake_robot.py`: pubblica a 15 Hz color 640×480 `rgb8` (gradiente), depth `16UC1` di un pavimento inclinato più un gradino, `CameraInfo` (fx=fy=600, cx=320, cy=240), `/joint_states` con 18 giunti sinusoidali (con `effort` sinusoidale sfasato), `/robot_description` dall'URDF passato come argomento, un `/plan` rettilineo di 2 m, IR `mono8` a scacchiera con relativo `CameraInfo`, `/tf_static` con le TF ottiche (IR a 0.059 m dal colore lungo X) e `camera_link → base_link`, IMU a 200 Hz con rollio oscillante di ±10°, `BatteryState` a 7.4 V che scende lentamente. Argomenti `--no-ir` e `--no-imu` per simulare stream disabilitati.

- [ ] **Step 1: Scrivi i test (falliscono)** — `RecordingSink` finto che accoda `(metodo, args)`; helper `spin_until(node, pred, timeout=3.0)`; publisher creati su un secondo nodo nello stesso processo.

```python
def test_joint_states_unknown_names_are_dropped(bridge, sink, pub):
    pub.robot_description(URDF_WITH_JOINT_coxa_1)
    pub.joint_states(names=["coxa_1", "ghost"], positions=[0.3, 9.9])
    call = wait_for(sink, "log_joint_states")
    assert list(call.names) == ["coxa_1"] and list(call.positions) == [0.3]

def test_joint_states_short_positions_are_truncated(bridge, sink, pub):
    pub.robot_description(URDF_WITH_JOINT_coxa_1)
    pub.joint_states(names=["coxa_1", "coxa_2"], positions=[0.3])
    assert list(wait_for(sink, "log_joint_states").names) == ["coxa_1"]

def test_camera_frames_reach_sink_in_metres(bridge, sink, pub):
    pub.camera_info(fx=600, fy=600, cx=320, cy=240, w=640, h=480)
    pub.depth_16uc1(np.full((480, 640), 1500, np.uint16))
    call = wait_for(sink, "log_camera")
    assert call.intr.fx == 600 and float(call.depth_m[0, 0]) == pytest.approx(1.5)

def test_bad_depth_encoding_does_not_kill_node(bridge, sink, pub):
    pub.camera_info(fx=600, fy=600, cx=320, cy=240, w=640, h=480)
    pub.depth_raw(encoding="mono8", data=b"\x00" * 640 * 480)
    pub.depth_16uc1(np.full((480, 640), 1000, np.uint16))
    assert wait_for(sink, "log_camera") is not None

def test_status_is_no_data_without_frames(bridge, sink):
    assert wait_for_status(sink, "camera", timeout=4.0) == "NO DATA"

def test_missing_meshes_reported_not_logged(bridge, sink, pub):
    pub.robot_description(URDF_WITH_UNRESOLVABLE_MESH)
    assert wait_for_status(sink, "robot").startswith("MISSING MESHES")
    assert not sink.called("log_robot_description")

def test_missing_scene_file_reported(sink):
    make_bridge(sink, scene_usd="/nope/scene.usd")
    assert wait_for_status(sink, "scene").startswith("FILE NOT FOUND")

def test_servo_activation_uses_effort(bridge, sink, pub):
    pub.robot_description(URDF_coxa_1_LIMIT_effort_2)
    pub.joint_states(names=["coxa_1"], positions=[0.0], efforts=[1.0])
    call = wait_for(sink, "log_servo_activation")
    assert list(call.names) == ["coxa_1"] and list(call.values) == [0.5]

def test_ir_is_warped_to_colour_resolution(bridge, sink, pub):
    pub.static_tf_identity("camera_color_optical_frame", "camera_infra1_optical_frame")
    pub.camera_info(fx=600, fy=600, cx=320, cy=240, w=640, h=480)
    pub.ir_camera_info(fx=600, fy=600, cx=320, cy=240, w=640, h=480)
    pub.depth_16uc1(np.full((480, 640), 2000, np.uint16))
    pub.ir_mono8(np.full((480, 640), 77, np.uint8))
    call = wait_for(sink, "log_ir")
    assert call.ir_in_color.shape == (480, 640) and int(call.ir_in_color[240, 320]) == 77

def test_imu_roll_reaches_sink_and_hud(bridge, sink, pub):
    pub.static_tf_identity("base_link", "camera_imu_optical_frame")
    tilt = [0.0, 9.81 * math.sin(math.radians(20)), 9.81 * math.cos(math.radians(20))]
    for i in range(50):
        pub.imu(gyro=[0, 0, 0], accel=tilt, frame="camera_imu_optical_frame", stamp_s=i * 0.01)
    assert math.degrees(wait_for(sink, "log_imu").roll) == pytest.approx(20.0, abs=1.0)
    hud = wait_for(sink, "log_hud", where=lambda c: c.horizon is not None)
    assert any(line.startswith("ROLL +20") for line in hud.lines)

def test_missing_ir_and_imu_are_reported_not_fatal(bridge, sink, pub):
    pub.camera_info(fx=600, fy=600, cx=320, cy=240, w=640, h=480)
    pub.depth_16uc1(np.full((480, 640), 1000, np.uint16))
    assert wait_for(sink, "log_camera") is not None
    assert wait_for_status(sink, "ir", timeout=4.0) == "NO DATA"
    assert wait_for_status(sink, "imu", timeout=4.0) == "NO DATA"
    assert wait_for(sink, "log_hud").horizon is None

def test_battery_voltage_is_logged(bridge, sink, pub):
    pub.battery(voltage=7.4)
    call = wait_for(sink, "log_scalar")
    assert call.key == "battery/voltage" and call.value == pytest.approx(7.4)
```

- [ ] **Step 2: Verifica che falliscano** — `... pytest src/robot_dashboard/test/test_bridge_node.py -v` → FAIL
- [ ] **Step 3: Implementa `bridge_node.py`, `fake_robot.py`, launch e config.** Il launch include `config/dashboard.yaml`, avvia `dashboard_bridge` e, con `use_fake:=true`, anche `fake_robot.py`. Con `use_compressed:=true` (default quando `use_fake` è falso) avvia anche i nodi `image_transport republish` della Decisione 11 e rimappa i topic del bridge sulle uscite raw locali.
- [ ] **Step 4: Verifica che passino** → 12 passed; poi suite completa: `docker compose run --rm dashboard bash -lc "colcon build --symlink-install && colcon test --packages-select robot_dashboard && colcon test-result --verbose"` → 0 failures
- [ ] **Step 5: Verifica end-to-end senza hardware**

Run: `docker compose run --rm --service-ports dashboard ros2 launch robot_dashboard dashboard.launch.py use_fake:=true`
Expected: aprendo `http://<ip-workstation>:9090` il web viewer mostra:
  - vista **Video**: gradiente colore live, HUD di testo in alto a sinistra, linea d'orizzonte che oscilla di ±10°, percorso sovrapposto; attivando dal pannello entità i livelli `depth` e `ir` questi compaiono semitrasparenti sopra il video e si possono spegnere di nuovo;
  - vista **Servo**: 18 barre tra 0 e 1 che si muovono;
  - vista **Robot**: robot che muove le zampe, nuvola del pavimento con gradino, due piani colorati, percorso in 3D;
  - grafici di giroscopio, roll/pitch, giunti e tensione batteria; `status/camera`, `status/ir`, `status/imu` = `OK`.

  Ripeti con `fake_args:="--no-ir --no-imu"`: video e robot restano attivi, `status/ir` e `status/imu` = `NO DATA`, nessuna linea d'orizzonte. Fai uno screenshot dei due casi e allegali al report. Se la blueprint non riesce a impostare visibilità/opacità di default dei livelli nella versione pinnata, lascia i livelli visibili con opacità 0.5 e annotalo nel README.

- [ ] **Step 6: Commit** — `git commit -m "add dashboard bridge node, fake robot and launch"`

---

### Task 8: Verifica con la D455 reale e documentazione

**Files:**
- Create: `README.md`
- Modify: `config/dashboard.yaml` (solo se i topic reali differiscono dai default), `docs/preflight-report.md` (sezione "Risultati hardware")

**Interfaces:**
- Consumes: l'intero sistema.

- [ ] **Step 1: Avvia il driver** (sulla macchina decisa nel Task 0):

Run: `ros2 launch realsense2_camera rs_launch.py align_depth.enable:=true enable_infra1:=true enable_gyro:=true enable_accel:=true unite_imu_method:=2 depth_module.depth_profile:=640x480x15 depth_module.infra_profile:=640x480x15 rgb_camera.color_profile:=640x480x15`
Expected: `ros2 topic hz /camera/camera/aligned_depth_to_color/image_raw` ≈ 15 Hz; `/camera/camera/infra1/image_rect_raw` ≈ 15 Hz; `/camera/camera/imu` ≥ 100 Hz. Se gli argomenti differiscono da quelli annotati nel Task 0, usa quelli annotati.

- [ ] **Step 2: Avvia la dashboard** — `ros2 launch robot_dashboard dashboard.launch.py` → nel viewer: color e depth live, nuvola 3D coerente con la stanza, `status/camera = OK`.
- [ ] **Step 2b: Verifica dei livelli sul reale** — annota l'esito di ciascuno nel report:
  - IR sovrapposto: i bordi degli oggetti nell'IR coincidono con quelli del video entro pochi pixel (se sono sfalsati in modo sistematico, la TF ottica è usata nel verso sbagliato: inverti `t_ir_from_color` e aggiungi un test che fissi il verso).
  - Orizzonte: inclinando il robot di lato a mano, la linea ruota nel verso opposto e resta parallela all'orizzonte reale; a robot fermo in piano è orizzontale e centrata entro ±2°. Se roll e pitch risultano scambiati o di segno opposto, il problema è la rotazione IMU → `base_link`: correggila lì, non nel filtro.
  - Barre servo: muovendo una zampa, si muovono solo le sue tre barre.
- [ ] **Step 3: Test di scollegamento** — stacca il cavo USB: entro 3 s `status/camera = "NO DATA"`, il nodo resta vivo; ricollegando torna `OK` senza riavvii.
- [ ] **Step 4: Misure** — annota nel report: Hz effettivi color/depth al bridge, uso CPU del bridge, banda di rete (`ros2 topic bw`). Se il driver gira sul Raspberry Pi 4 via Wi-Fi e la banda supera ~30 Mbit/s (color + depth + IR non compressi a 640x480x15 sono circa 60 Mbit/s), riduci a 424x240x15 e annota la scelta.
- [ ] **Step 5: Scrivi `README.md`**: prerequisiti, avvio con fake, avvio con camera, tabella parametri, come caricare una scena USD (nota Y-up/cm), come registrare (`save_path`) e riaprire un `.rrd`, limiti noti.
- [ ] **Step 6: Commit** — `git commit -m "document dashboard and record hardware verification"`

---

## Parte B — Variante con front-end Godot

**Quando farla:** è il front-end principale; i suoi task si intrecciano con quelli della Parte A secondo la sezione "Ordine di esecuzione". Rerun è facoltativo.

**Architettura:** il bridge Python resta l'unico posto dove si elabora. Un secondo sink, `RosRepublishSink`, ripubblica i risultati come topic ROS sotto `/dashboard/*`, in formati che Godot consuma senza elaborazione (JPEG, glTF, JSON). Il progetto Godot è un pacchetto ROS 2 (`build_type: rclgd`) che si iscrive a quei topic e ai topic originali del robot.

**Tech stack aggiuntivo:** Godot 4 nella versione pinnata da `rclgd` · `rclgd` (client ROS 2 nativo per Godot, branch `jazzy`) · `trimesh` (mesh → glTF) · `Pillow` (JPEG) · GUT (test GDScript).

**Vincoli aggiuntivi:**
- Godot **non legge USD né URDF né STL/DAE a runtime**: riceve solo `.glb` e un manifest JSON generati dal bridge.
- Nessuna logica di elaborazione in GDScript oltre a disegno e interpolazione: proiezioni, filtri e conversioni restano in Python, dove sono testati.
- Callback di topic e timer di `rclgd` girano sul main thread di Godot; callback di servizi e goal no: non toccare lo scene tree da lì.
- Colori, font e layout: quelli del mockup (fondo `#14171a`, pannelli `#1d2126`, bordo `#2c3238`, accento `#338ced`, percorso `#2fd6b0`, orizzonte `#ffd84a`, IBM Plex Sans/Mono).

**Topic pubblicati da `RosRepublishSink`:**

| Topic | Tipo | Contenuto |
|---|---|---|
| `/dashboard/depth_color/compressed` | `sensor_msgs/CompressedImage` | depth colorata (colormap turbo), JPEG, risoluzione colore |
| `/dashboard/ir_in_color/compressed` | `sensor_msgs/CompressedImage` | IR riproiettato, JPEG |
| `/dashboard/attitude` | `geometry_msgs/Vector3Stamped` | `x` = roll, `y` = pitch (rad), `z` = gyro z (rad/s) |
| `/dashboard/gyro` | `geometry_msgs/Vector3Stamped` | velocità angolare in `base_link` |
| `/dashboard/servo_activation` | `sensor_msgs/JointState` | `name` + `position` = attivazione 0..1 |
| `/dashboard/hud` | `std_msgs/String` | righe dell'HUD separate da `\n` |
| `/dashboard/path_px` | `std_msgs/Float32MultiArray` | percorso proiettato sull'immagine colore: `[u0, v0, u1, v1, …]` |
| `/dashboard/planes` | `visualization_msgs/MarkerArray` | un marker `POINTS` per piano, `id` = indice |
| `/dashboard/scalars` | `std_msgs/String` | JSON `{"key", "value", "stamp_ns"}` |
| `/dashboard/status` | `std_msgs/String` | JSON `{"key", "text"}` |
| `/dashboard/robot_manifest` | `std_msgs/String` (TRANSIENT_LOCAL) | JSON del robot, vedi Task G1 |
| `/dashboard/scene_glb` | `std_msgs/String` (TRANSIENT_LOCAL) | percorso assoluto del `.glb` della scena |

### Task G0: Controlli preliminari Godot (gate)

**Files:**
- Modify: `scripts/preflight.sh`, `docs/preflight-report.md` (sezione "Godot")

- [ ] **Step 1: Verifica sulla documentazione corrente di `rclgd`** (https://rclgd.readthedocs.io, https://index.ros.org/p/rclgd/) e annota: versione, versione di Godot pinnata, comandi `ros2 rclgd create|editor`, API per subscriber, QoS TRANSIENT_LOCAL e sensor data, `RosTfListener`, come arriva in GDScript il campo `data` di `CompressedImage` (deve essere un `PackedByteArray` senza copia elemento per elemento).
- [ ] **Step 2: Prova di fattibilità grafica.** Godot con `rclgd` deve girare nell'ambiente ROS, quindi nel container. Aggiungi a `compose.yaml` un servizio `godot` con socket Wayland (o X11), `/dev/dri` e runtime NVIDIA. Run: `docker compose run --rm godot ros2 rclgd editor --help` e avvio dell'editor su un progetto vuoto. Expected: finestra visibile sull'host Fedora, renderer Vulkan (Forward+ o Mobile) attivo.
- [ ] **Step 3: Prova video.** Progetto di prova che si iscrive a un `CompressedImage` JPEG 640×480 a 15 Hz pubblicato da `fake_robot.py` e lo mostra in un `TextureRect` con `Image.load_jpg_from_buffer`. Expected: ≥ 15 fps a schermo, tempo di frame del main thread < 8 ms (monitor di Godot).
- [ ] **Step 4: Decisione.** Se lo Step 2 o 3 fallisce, fermati e riferisci. Ripiego da proporre all'utente: Godot nativo sull'host + `rosbridge_suite` via WebSocket (più lento sulle immagini, stessa UI).
- [ ] **Step 5: Commit** — `git commit -m "add godot preflight checks"`

### Task G1: Esportazioni per Godot (Python puro)

**Files:**
- Create: `robot_dashboard/export.py`
- Test: `test/test_export.py`

**Interfaces:**
- Consumes: `MeshData`, `CameraIntrinsics`.
- Produces:
  - `colorize_depth(depth_m: np.ndarray, min_depth: float = 0.4, max_depth: float = 6.0) -> np.ndarray` — uint8 (H,W,3) con colormap turbo (LUT a 256 voci nel modulo); pixel con depth 0 o fuori intervallo → nero
  - `encode_jpeg(image: np.ndarray, quality: int = 80) -> bytes` — accetta (H,W,3) uint8 o (H,W) uint8
  - `project_points(points_cam: np.ndarray, intr: CameraIntrinsics) -> np.ndarray` — (N,3) nel frame ottico → (M,2) float32 in pixel; scarta i punti con `z <= 0.05`; non taglia ai bordi dell'immagine
  - `export_glb(meshes: Sequence[MeshData], out_path: Path) -> Path` — converte da ROS (Z-up, X avanti) a glTF (Y-up, −Z avanti): `(x, y, z) → (−y, z, −x)`; lista vuota → `ValueError`
  - `build_robot_manifest(urdf_xml: str, resolve: Callable[[str], Path | None], out_dir: Path) -> dict` — converte in `.glb` il visual di ogni link (`<mesh>` via `trimesh`, `<box>`/`<cylinder>`/`<sphere>` generati) e ritorna `{"root": str, "links": {name: {"glb": str | None, "origin_xyz": [..], "origin_rpy": [..]}}, "joints": [{"name", "type", "parent", "child", "origin_xyz", "origin_rpy", "axis", "lower", "upper"}]}`; mesh non risolvibili → `MissingMeshesError`

- [ ] **Step 1: Scrivi i test (falliscono)**

```python
def test_colorize_depth_near_is_warm_far_is_cold_invalid_is_black():
    d = np.array([[0.0, 0.5, 5.9]], np.float32)
    out = colorize_depth(d)
    assert out.shape == (1, 3, 3) and out.dtype == np.uint8
    assert not out[0, 0].any()
    assert out[0, 1, 0] > out[0, 1, 2] and out[0, 2, 2] > out[0, 2, 0]

def test_jpeg_roundtrip_keeps_size():
    img = np.zeros((48, 64, 3), np.uint8)
    assert PIL.Image.open(io.BytesIO(encode_jpeg(img))).size == (64, 48)

def test_project_points_centre_and_offset():
    intr = CameraIntrinsics(600.0, 600.0, 320.0, 240.0, 640, 480)
    px = project_points(np.array([[0, 0, 2.0], [0.2, 0, 2.0], [0, 0, -1.0]], np.float32), intr)
    np.testing.assert_allclose(px, [[320, 240], [380, 240]], atol=1e-4)

def test_export_glb_converts_axes(tmp_path):
    m = MeshData("/q", np.array([[1, 0, 0], [0, 1, 0], [0, 0, 1]], np.float32), np.array([[0, 1, 2]], np.int32), None)
    scene = trimesh.load(export_glb([m], tmp_path / "s.glb"))
    verts = np.vstack([g.vertices for g in scene.geometry.values()])
    np.testing.assert_allclose(sorted(map(tuple, verts)), sorted([(0, 0, -1), (-1, 0, 0), (0, 1, 0)]), atol=1e-6)

def test_export_glb_empty_raises(tmp_path):
    with pytest.raises(ValueError):
        export_glb([], tmp_path / "e.glb")

def test_manifest_from_two_link_urdf(tmp_path):
    man = build_robot_manifest((DATA / "two_link.urdf").read_text(), lambda uri: None, tmp_path)
    assert man["root"] in man["links"] and len(man["links"]) == 2
    (joint,) = man["joints"]
    assert joint["type"] == "revolute" and len(joint["axis"]) == 3
    assert all(Path(l["glb"]).exists() for l in man["links"].values() if l["glb"])

def test_manifest_missing_mesh_raises(tmp_path):
    with pytest.raises(MissingMeshesError):
        build_robot_manifest(URDF_WITH_UNRESOLVABLE_MESH, lambda uri: None, tmp_path)
```

- [ ] **Step 2: Verifica che falliscano** → FAIL
- [ ] **Step 3: Implementa `export.py`** (NumPy, Pillow, trimesh; nessun import ROS).
- [ ] **Step 4: Verifica che passino** → 7 passed
- [ ] **Step 5: Commit** — `git commit -m "add godot-oriented exports: jpeg, glb, robot manifest"`

### Task G2: `RosRepublishSink` e selezione dei sink

**Files:**
- Create: `robot_dashboard/ros_sink.py`
- Modify: `robot_dashboard/types.py`, `robot_dashboard/rerun_sink.py`, `robot_dashboard/bridge_node.py`, `config/dashboard.yaml`
- Test: `test/test_ros_sink.py`, `test/test_bridge_node.py`

**Interfaces:**
- Consumes: `Sink`, funzioni di `export.py`.
- Produces:
  - Nuovo metodo del protocollo `Sink`: `log_path_px(pixels: np.ndarray, stamp_ns: int) -> None`. `RerunSink.log_path_px` non fa nulla (Rerun proietta da sé).
  - `class RosRepublishSink` (implementa `Sink`) con `__init__(self, node: rclpy.node.Node, cache_dir: Path, jpeg_quality: int = 80)`. `log_joint_states` e `log_transform` non fanno nulla (i dati sono già su ROS). `log_robot_description` → `build_robot_manifest` in `cache_dir/robot/` e pubblica il JSON. `log_scene` → `export_glb` in `cache_dir/scene.glb` e pubblica il percorso.
  - `class MultiSink` (implementa `Sink`) con `__init__(self, sinks: Sequence[Sink])`: inoltra ogni chiamata a tutti; l'eccezione di un sink non blocca gli altri.
  - Nuovi parametri del bridge: `sinks` (default `["ros"]`, valori ammessi `"rerun"`, `"ros"`), `cache_dir` (default `/tmp/robot_dashboard`).
  - Il bridge, a ogni `nav_msgs/Path`, trasforma i punti nel frame ottico colore con TF, chiama `project_points` e poi `sink.log_path_px`.

- [ ] **Step 1: Scrivi i test (falliscono)**

```python
def test_depth_is_republished_as_jpeg(ros_sink, sub):
    ros_sink.log_camera("f", INTR, None, np.full((480, 640), 2.0, np.float32), 1_000_000_000)
    msg = sub.wait("/dashboard/depth_color/compressed", CompressedImage)
    assert msg.format == "jpeg" and bytes(msg.data[:2]) == b"\xff\xd8"
    assert msg.header.stamp.sec == 1

def test_servo_activation_is_joint_state(ros_sink, sub):
    ros_sink.log_servo_activation(["a", "b"], [0.25, 1.0], 0)
    msg = sub.wait("/dashboard/servo_activation", JointState)
    assert list(msg.name) == ["a", "b"] and list(msg.position) == [0.25, 1.0]

def test_attitude_carries_roll_pitch_gyro_z(ros_sink, sub):
    ros_sink.log_imu([0.0, 0.1, 0.3], 0.05, -0.02, 0)
    v = sub.wait("/dashboard/attitude", Vector3Stamped).vector
    assert (v.x, v.y, v.z) == pytest.approx((0.05, -0.02, 0.3))

def test_manifest_is_latched(ros_sink, late_sub, two_link_urdf_xml):
    ros_sink.log_robot_description(two_link_urdf_xml)
    man = json.loads(late_sub.wait("/dashboard/robot_manifest", String, transient_local=True).data)
    assert len(man["links"]) == 2

def test_multisink_survives_a_failing_sink():
    good, bad = RecordingSink(), RaisingSink()
    MultiSink([bad, good]).log_status("camera", "OK")
    assert good.called("log_status")

def test_bridge_projects_path_to_pixels(bridge, sink, pub):
    pub.static_tf_identity("camera_color_optical_frame", "base_link")
    pub.camera_info(fx=600, fy=600, cx=320, cy=240, w=640, h=480)
    pub.path(frame="base_link", points=[[0, 0, 2.0], [0.2, 0, 2.0]])
    px = wait_for(sink, "log_path_px").pixels
    np.testing.assert_allclose(px, [[320, 240], [380, 240]], atol=0.5)
```

- [ ] **Step 2: Verifica che falliscano** → FAIL
- [ ] **Step 3: Implementa** `ros_sink.py`, `MultiSink` (in `types.py`), il metodo vuoto in `RerunSink`, la proiezione e la scelta dei sink in `bridge_node.py`.
- [ ] **Step 4: Verifica che passino** → 6 passed; suite completa → 0 failures
- [ ] **Step 5: Commit** — `git commit -m "add ros republish sink and sink selection"`

### Task G3: Progetto Godot — struttura, client ROS, pannello Video

**Files:**
- Create: `src/hexy_dashboard_godot/` con `ros2 rclgd create` (`package.xml` con `build_type: rclgd`, `project.godot`)
- Create: `src/hexy_dashboard_godot/scripts/ros_client.gd` (autoload `Ros`), `scripts/video_panel.gd`, `scripts/horizon_math.gd`, `scenes/main.tscn`, `scenes/video_panel.tscn`, `theme/hexy_theme.tres`
- Test: `src/hexy_dashboard_godot/test/test_horizon_math.gd`, `test/test_ros_client.gd` (GUT)

**Interfaces:**
- Consumes: topic della tabella della Parte B; `/camera/camera/color/image_raw/compressed`; `/camera/camera/color/camera_info`.
- Produces:
  - Autoload `Ros` con i segnali: `color_frame(image: Image)`, `depth_frame(image: Image)`, `ir_frame(image: Image)`, `attitude(roll: float, pitch: float, gyro_z: float)`, `gyro(v: Vector3)`, `servo_activation(names: PackedStringArray, values: PackedFloat32Array)`, `hud(lines: PackedStringArray)`, `path_px(points: PackedVector2Array)`, `scalar(key: String, value: float)`, `status(key: String, text: String)`, `robot_manifest(manifest: Dictionary)`, `scene_glb(path: String)`, `joint_states(names: PackedStringArray, positions: PackedFloat32Array)`, `camera_info(fx: float, fy: float, cx: float, cy: float, width: int, height: int)`
  - `HorizonMath.endpoints(roll: float, pitch: float, fy: float, cx: float, cy: float, width: float) -> PackedVector2Array` — stessa formula di `hud.horizon_line` (Task 5)
  - `VideoPanel`: pila di `TextureRect` (colore, depth, IR) con la stessa `stretch_mode` (mantieni proporzioni, centrato), più un `Control` di overlay che disegna percorso e orizzonte in coordinate immagine scalate al rettangolo effettivo del video; `Label` dell'HUD; 7 `Button` a commutazione nell'ordine del mockup. Opacità iniziali: depth 0,62, IR 0,60. Livelli iniziali: depth e IR spenti, gli altri accesi.

- [ ] **Step 1: Scrivi i test GUT (falliscono)**

```gdscript
func test_horizon_level_is_centred():
    var p := HorizonMath.endpoints(0.0, 0.0, 600.0, 320.0, 240.0, 640.0)
    assert_almost_eq(p[0], Vector2(0, 240), Vector2(0.01, 0.01))
    assert_almost_eq(p[1], Vector2(640, 240), Vector2(0.01, 0.01))

func test_horizon_moves_down_when_pitching_up():
    var p := HorizonMath.endpoints(0.0, deg_to_rad(10.0), 600.0, 320.0, 240.0, 640.0)
    assert_almost_eq(p[0].y, 240.0 + 600.0 * tan(deg_to_rad(10.0)), 0.01)

func test_status_json_is_parsed_into_signal():
    watch_signals(Ros)
    Ros._on_status_msg('{"key": "camera", "text": "NO DATA"}')
    assert_signal_emitted_with_parameters(Ros, "status", ["camera", "NO DATA"])

func test_malformed_json_is_ignored():
    watch_signals(Ros)
    Ros._on_status_msg("{not json")
    assert_signal_not_emitted(Ros, "status")
```

- [ ] **Step 2: Verifica che falliscano** — `docker compose run --rm godot ros2 run hexy_dashboard_godot hexy_dashboard_godot --headless -s addons/gut/gut_cmdln.gd -gdir=res://test -gexit` → FAIL
- [ ] **Step 3: Implementa** autoload, pannello Video e tema. La decodifica JPEG avviene nella callback del topic; le texture si aggiornano con `ImageTexture.update()` quando la dimensione non cambia.
- [ ] **Step 4: Verifica che passino** → 4/4; poi avvio con `fake_robot.py` e bridge con `sinks:="[ros]"`: il video scorre, i pulsanti dei livelli accendono e spengono depth, IR, HUD, orizzonte e percorso.
- [ ] **Step 5: Commit** — `git commit -m "add godot dashboard project with video panel"`

### Task G4: Robot 3D e scena in Godot

**Files:**
- Create: `scripts/robot_builder.gd`, `scripts/robot_view.gd`, `scenes/robot_panel.tscn`
- Test: `test/test_robot_builder.gd`

**Interfaces:**
- Consumes: segnali `robot_manifest`, `joint_states`, `scene_glb` di `Ros`.
- Produces:
  - `RobotBuilder.build(manifest: Dictionary) -> Node3D` — un `Node3D` per link, annidati secondo i giunti; per ogni giunto un nodo intermedio con l'origine fissa e un nodo figlio che ruota; mesh caricate da `.glb` con `GLTFDocument.append_from_file`; ritorna anche `joint_nodes: Dictionary` (nome → `Node3D`) come metadato `"joint_nodes"`. Conversione ROS → Godot coerente con `export_glb`: posizione `(x, y, z) → (−y, z, −x)`.
  - `RobotBuilder.apply_joint(node: Node3D, axis_ros: Vector3, angle: float) -> void` — rotazione attorno all'asse del giunto convertito in assi Godot
  - `RobotView`: `SubViewportContainer` con camera orbitale (trascina = ruota, rotella = zoom), griglia a terra, luce; carica la scena `.glb` come figlio di `World`.

- [ ] **Step 1: Scrivi i test GUT (falliscono)**

```gdscript
const MAN := {"root": "a", "links": {"a": {"glb": null, "origin_xyz": [0,0,0], "origin_rpy": [0,0,0]},
                                     "b": {"glb": null, "origin_xyz": [0,0,0], "origin_rpy": [0,0,0]}},
  "joints": [{"name": "j", "type": "revolute", "parent": "a", "child": "b",
              "origin_xyz": [1, 0, 0], "origin_rpy": [0, 0, 0], "axis": [0, 0, 1], "lower": -1.0, "upper": 1.0}]}

func test_tree_follows_joints_and_converts_axes():
    var root := RobotBuilder.build(MAN)
    add_child_autofree(root)
    var b := root.find_child("b", true, false) as Node3D
    assert_not_null(b)
    assert_almost_eq(b.global_position, Vector3(0, 0, -1), Vector3(1e-4, 1e-4, 1e-4))

func test_ros_z_axis_joint_rotates_about_godot_y():
    var root := RobotBuilder.build(MAN)
    add_child_autofree(root)
    var j := root.get_meta("joint_nodes")["j"] as Node3D
    RobotBuilder.apply_joint(j, Vector3(0, 0, 1), PI / 2)
    assert_almost_eq(j.rotation.y, PI / 2, 1e-4)

func test_unknown_joint_names_are_ignored():
    var view := RobotView.new()
    add_child_autofree(view)
    view.set_manifest(MAN)
    view.on_joint_states(PackedStringArray(["ghost"]), PackedFloat32Array([1.0]))
    assert_true(true)  # nessun errore
```

- [ ] **Step 2: Verifica che falliscano** → FAIL
- [ ] **Step 3: Implementa** builder e vista.
- [ ] **Step 4: Verifica che passino** → 3/3; con `fake_robot.py` il robot muove le zampe nel pannello 3D e la scena USD (convertita in `.glb`) compare in scala corretta.
- [ ] **Step 5: Commit** — `git commit -m "add godot 3d robot and scene view"`

### Task G5: Pannelli dati, layout del mockup, verifica finale

**Files:**
- Create: `scripts/servo_bars.gd`, `scripts/gyro_panel.gd`, `scripts/telemetry_panel.gd`, `scripts/status_bar.gd`, `scripts/ring_buffer.gd`, scene corrispondenti
- Modify: `scenes/main.tscn`, `launch/dashboard.launch.py` (argomento `frontend:=rerun|godot|both`), `README.md`
- Test: `test/test_ring_buffer.gd`, `test/test_servo_bars.gd`

**Interfaces:**
- Produces:
  - `RingBuffer.new(capacity: int)`, `push(t: float, v: float)`, `window(seconds: float) -> PackedVector2Array`
  - `ServoBars.group_by_leg(names: PackedStringArray) -> Dictionary` — chiave = prefisso fino all'ultimo `_` (`"L_front_coxa"` → `"L_front"`), valore = indici ordinati coxa, femur, tibia; nomi che non seguono lo schema finiscono nel gruppo `"altri"`
  - Barra arancione (`#ff9a62`) sopra 0,85, blu (`#338ced`) altrimenti.
  - `GyroPanel`: tre valori (roll, pitch, gyro z) e grafico x/y/z degli ultimi 10 s disegnato in `_draw()`.
  - `TelemetryPanel`: riquadri stato, rete, batteria, ciclo servo, fps camera, CPU; un riquadro senza dati da più di 5 s mostra `n/d`.
  - `StatusBar`: indicatori camera, IR, IMU da `/dashboard/status`; avviso fisso "servo: nessun feedback" se `/joint_states` non ha `effort`.
  - `main.tscn`: le cinque zone della sezione 1.7, con contenitori che si riadattano (finestra minima 1100×700; sotto i 1100 px di larghezza la colonna destra scende sotto il video).

- [ ] **Step 1: Scrivi i test GUT (falliscono)**

```gdscript
func test_ring_buffer_drops_oldest_and_windows_by_time():
    var rb := RingBuffer.new(3)
    for i in 5: rb.push(float(i), float(i) * 10.0)
    assert_eq(rb.window(100.0).size(), 3)
    assert_eq(rb.window(1.5).size(), 2)   # t = 3 e t = 4

func test_legs_are_grouped_and_ordered():
    var g := ServoBars.group_by_leg(PackedStringArray(["L_front_tibia", "L_front_coxa", "L_front_femur", "tail"]))
    assert_eq(g["L_front"], [1, 2, 0])
    assert_eq(g["altri"], [3])
```

- [ ] **Step 2: Verifica che falliscano** → FAIL
- [ ] **Step 3: Implementa** pannelli e layout.
- [ ] **Step 4: Verifica che passino** → 2/2; suite GUT completa → 0 failures.
- [ ] **Step 5: Verifica finale con il robot finto**

Run: `ros2 launch robot_dashboard dashboard.launch.py use_fake:=true frontend:=godot`
Expected: la finestra corrisponde zona per zona al mockup della sezione 1.7. Controlla uno per uno: 7 pulsanti dei livelli (`Appoggi` e `Ostacoli` disattivati), HUD, orizzonte che oscilla di ±10°, robot 3D che cammina, 6 gruppi × 3 barre in movimento, grafico del giroscopio, riquadri di telemetria. Ripeti con `fake_args:="--no-ir --no-imu"`: indicatori IR e IMU su `NO DATA`, pulsanti `IR` e `Giroscopio` disattivati, il resto funziona. Misura: ≥ 30 fps a schermo con video a 15 Hz. Salva due screenshot accanto a quello del mockup nel report.

- [ ] **Step 6: Verifica con la D455 reale** — ripeti lo Step 2b del Task 8 guardando la finestra Godot.
- [ ] **Step 7: Commit** — `git commit -m "add godot data panels and mockup layout"`

**Review Focus della Parte B:**
1. **Bridge non ancora avviato o riavviato** → Godot parte comunque, mostra `NO DATA` e si riaggancia da solo quando i topic compaiono; manifest e scena arrivano grazie a TRANSIENT_LOCAL. (Verifica nello Step 5 del Task G5: avvia Godot prima del bridge.)
2. **Cambio di risoluzione del video a caldo** → le texture vengono ricreate, nessun crash, overlay ancora allineati. (Aggiungi un test in `test_ros_client.gd` che emette due frame di dimensioni diverse.)
3. **Finestra ridimensionata o proporzioni diverse dal video** → percorso e orizzonte restano agganciati all'immagine, non al pannello. (Aggiungi un test su una funzione `VideoPanel.image_to_panel(p: Vector2, panel_size: Vector2, image_size: Vector2) -> Vector2`.)
4. **`.glb` non raggiungibile da Godot** (percorso del container diverso) → messaggio in barra di stato, vista 3D vuota ma viva.
5. **JSON malformato su `/dashboard/*`** → ignorato. (Test nel Task G3.)

---

## Fase 2 (non in questo piano)

- Pannello di controllo interattivo con Viser (slider giunti, pulsanti).
- Simulazione: MuJoCo come primo candidato, Isaac Sim se è disponibile una GPU RTX adeguata.
- Import FBX → USD.
- Occupancy grid (`GridMap` di Rerun).
- Orientamento completo (yaw) con fusione IMU + odometria visiva.
