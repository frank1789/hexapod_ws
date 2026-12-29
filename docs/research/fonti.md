# Fonti

Tutte le fonti usate nei documenti da `01` a `07`, consultate il 25 dicembre 2026 salvo dove è
scritto altrimenti. Questo file è generato dalle tabelle `## Fonti` di quei documenti: una fonte si
corregge là, non qui. Le fonti di [09g](09g-produttore-splat-online.md), del 29 dicembre 2026, sono
aggiunte a mano; quelle degli altri allegati di `09` stanno solo nei loro testi. La colonna *Doc.*
dice in quali documenti compare; quando una fonte serve a più documenti, ciò che ciascuno ne ha
ricavato è separato da un punto e virgola.

I livelli di affidabilità di ogni singola affermazione ([V] verificato, [R] riportato, [S] stima)
stanno nel testo dei documenti, accanto all'affermazione. Le note grezze dei ricercatori, con le
fonti lette e poi non usate, sono in [scratch/notes/](scratch/notes/).

## Fonti in rete (428)

| URL | Consultata | Tipo | Doc. | Cosa ne è stato ricavato |
|---|---|---|---|---|
| <https://api.typesafe.ai/openapi.json> | 25/12/2026 | specifica ufficiale | 05 | Campi di richiesta e risposta, nessun timeout, formato immagini, header |
| <https://www.arducam.com/time-of-flight-camera-raspberry-pi/> | 25/12/2026 | produttore, via riassunto | 02 | risoluzione, portata, prezzo [R] |
| <https://arxiv.org/abs/2106.00289> | 25/12/2026 | paper, numeri solo da riassunto | 01 | CPU di S-MSCKF e VINS-Mono su Pi 4B |
| <https://arxiv.org/abs/2204.12876> | 2026-12-25 | paper (abstract) | 03 | contesto di `elevation_mapping_cupy`; nessun numero nell'abstract |
| <https://arxiv.org/abs/2309.07496> | 25/12/2026 | paper (arXiv, rivista) | 01 | latenze DDS / Zenoh su Wi-Fi, con i limiti |
| <https://arxiv.org/abs/2403.12550> | 29/12/2026 | paper | 09g | GS-ICP SLAM: fps su RTX 4090 |
| <https://arxiv.org/abs/2404.19706> | 29/12/2026 | paper | 09g | RTG-SLAM: 16 fps con Azure Kinect, RTX 4090 |
| <https://arxiv.org/abs/2407.03091> | 25/12/2026 | paper (arXiv), solo abstract | 01 | confronto su rete mesh |
| <https://arxiv.org/abs/2408.12677> | 29/12/2026 | paper | 09g | GSFusion: fps e memoria su RTX 3060, D455 su drone con pose OKVIS2 |
| <https://arxiv.org/abs/2412.10628> | 25/12/2026 | paper arXiv, senza codice | 04 | robot, sensori, curriculum, alzate e pedate reali, risultati, fallimenti |
| <https://arxiv.org/abs/2503.01255> | 25/12/2026 | paper arXiv | 04 | attrito statico; fallimento dell'actuator network |
| <https://arxiv.org/abs/2505.02734> | 25/12/2026 | paper, solo dal risultato di ricerca | 01 | Fast DDS e messaggi da 4 MB |
| <https://arxiv.org/abs/2505.12537> | 25/12/2026 | paper, solo da riassunto | 01 | Jetson Orin Nano per VIO e mappa di elevazione |
| <https://arxiv.org/abs/2509.11574> | 29/12/2026 | paper | 09g | GPS-SLAM: fps e memoria, anche di RTG-SLAM, GSFusion e GS-ICP |
| <https://arxiv.org/abs/2601.22074> | 25/12/2026 | paper arXiv con codice | 04 | scopo e limiti dichiarati di mjlab; nessun numero di VRAM |
| <https://arxiv.org/abs/2602.06382> | 25/12/2026 | paper arXiv | 04 | ricetta di rumore depth, teacher-student, 50 Hz |
| <https://arxiv.org/abs/2602.20850> | 25/12/2026 | paper arXiv, solo riassunto | 04 | ElSpider 4 Air, gradini 12 / 35 cm |
| <https://arxiv.org/abs/2608.25366> | 2026-12-25 | paper (abstract) | 03 | RAEM: esplorazione multi-piano con quadrupede e LiDAR, nessun codice |
| <https://arxiv.org/abs/2609.07274> | 29/12/2026 | paper | 09g | LightSplat: 5,84 fps e 6,4 GB su RTX 4080 |
| <https://arxiv.org/abs/2609.26989> | 25/12/2026 | paper arXiv | 04 | SpiderBot |
| <https://arxiv.org/abs/2611.16472> | 25/12/2026 | paper, abstract | 02 | RTAB-Map e ORB-SLAM3 su Pi 5: tempi per frame |
| <https://arxiv.org/abs/2611.35124> | 25/12/2026 | paper, abstract | 02 | Argus: VIO su Raspberry Pi; l'abstract non nomina OpenVINS |
| <https://arxiv.org/html/2412.10628v1> | 25/12/2026 | paper arXiv, versione HTML | 04 | riletto per questo documento: depth 320x240, robot alto 37 cm in piedi, calo a 10 V, nessun link a codice |
| <https://arxiv.org/html/2603.16240> | 25/12/2026 | paper, via riassunto | 02 | confronto cuVSLAM, ORB-SLAM3, RTAB-Map [R] |
| <https://arxiv.org/pdf/2106.11857> | 25/12/2026 | paper (WACV 2022) | 01, 02 | HybVIO in tempo reale su Pi 4, un thread; EuRoC di più sistemi; 49 ms per frame stereo su Pi 4 |
| <https://arxiv.org/pdf/2107.07243> | 25/12/2026 | paper, via riassunto | 02 | WALK-VIO o VILENS: dipendenza da encoder [R] |
| <https://arxiv.org/pdf/2111.15164> | 25/12/2026 | paper, via riassunto | 02 | WALK-VIO o VILENS: dipendenza da encoder [R] |
| <https://arxiv.org/pdf/2603.09147> | 25/12/2026 | paper arXiv | 04 | controllo distribuito, solo simulazione, MX-64 |
| <https://arxiv.org/pdf/2606.25765> | 25/12/2026 | paper, via riassunto | 02 | punti ciechi in discesa e rimedi [R] |
| <https://www.behaviortree.dev/groot/> | 25/12/2026 | sito del produttore | 05 | Groot2 1.10.0, gratuito contro PRO, limite di 20 nodi, piattaforme |
| <https://blog.google/security/rust-in-android-move-fast-fix-things/> | 25/12/2026 | Blog aziendale con dati | 07 | Rollback, code review, revisioni |
| <https://blog.rust-lang.org/2026/03/02/2025-State-Of-Rust-Survey-results/> | 25/12/2026 | Blog ufficiale Rust | 07 | Problemi principali segnalati |
| <https://botland.store/withdrawn-products/15709-lattepanda-alpha-864s-8gb-ram-64gb-emmc-intel-dual-core-wifi-bluetooth-6959420914128.html> | 25/12/2026 | rivenditore, solo da riassunto | 01 | Alpha m3 ritirato |
| <https://www.cnx-software.com/2026/04/28/what-a-difference-two-years-make-comparing-sbc-prices-in-2024-and-2026/> | 25/12/2026 | blog tecnico, solo da riassunto | 01 | prezzi 2026 di Pi 5 e Radxa X4 |
| <https://community.robotshop.com/forum/t/current-sensors-for-ground-contact-sensing> | 25/12/2026 | forum, via ricerca | 04 | contatto dalla corrente: principio e difficoltà |
| <https://comrob.fel.cvut.cz/papers/cacre18hexapod.pdf> | 25/12/2026 | paper open access | 04 | contatto dall'errore di posizione, latenza di lettura dell'AX-12 |
| <https://comrob.fel.cvut.cz/papers/iros16sptam.pdf> | 25/12/2026 | paper IROS 2016, PDF | 02 | S-PTAM con IMU su esapode; scuotimento e blur |
| <https://comrob.fel.cvut.cz/papers/iros18tap.pdf> | 25/12/2026 | paper IROS 2018 | 04 | rilevamento dell'urto del piede con accelerometri |
| <https://www.cpubenchmark.net/compare/3447vs3239vs4412vs2864vs5157> | 25/12/2026 | benchmark indipendente | 01 | N5105, m3-7Y30, N100 |
| <https://www.cpubenchmark.net/cpu.php?cpu=BCM2711&id=4297> | 25/12/2026 | benchmark indipendente | 01 | 607 / 852 |
| <https://www.cpubenchmark.net/cpu.php?cpu=BCM2712&id=6054> | 25/12/2026 | benchmark, solo da riassunto | 01 | BCM2712, valori discordi |
| <https://www.cpubenchmark.net/cpu.php?cpu=Intel+Celeron+N4100+%40+1.10GHz> | 25/12/2026 | benchmark indipendente | 01 | 1002 / 2456 |
| <https://www.cpubenchmark.net/cpu.php?cpu=Intel+Core+i5-8200Y+%40+1.30GHz> | 25/12/2026 | benchmark indipendente | 01 | 1309 / 2224 |
| <https://www.cpubenchmark.net/cpu.php?cpu=Intel+Core+m3-8100Y+%40+1.10GHz> | 25/12/2026 | benchmark indipendente | 01 | 1596 / 2750 |
| <https://crates.io/api/v1/crates/> | 25/12/2026 | Registro ufficiale (un'interrogazione per crate) | 07 | Versione, data, licenza, download e feature dei crate citati |
| <https://deepmind.google/models/model-cards/gemini-robotics-on-device-2/> | 25/12/2026 | model card ufficiale | 05 | Solo trusted tester, manipolazione, piattaforme mobili fuori ambito |
| <https://dev.bostondynamics.com/docs/concepts/estop_service> | 25/12/2026 | documentazione | 01 | livelli di arresto di Spot |
| <https://dev.bostondynamics.com/docs/concepts/keepalive_service> | 25/12/2026 | documentazione | 01 | azioni a scalare alla perdita di comunicazione |
| <https://dev.bostondynamics.com/docs/release_notes> | 25/12/2026 | documentazione, letta in parte | 01 | `HaltRobot`, avviso sullo spegnimento immediato |
| <https://dev.realsenseai.com/download/42003/> | 25/12/2026 | datasheet ufficiale D400, doc. 337029 | 02 | Min-Z, FOV, shutter, OV9782, IMU BMI055/BMI085, peso, potenza |
| <https://devtalk.blender.org/t/moving-collada-i-o-to-legacy-status/34621/79> | 25/12/2026 | Forum ufficiale, letto solo in riassunto | 06 | [R] Collada rimosso in Blender 5.0 |
| <https://www.dfrobot.com/product-1729.html> | 25/12/2026 | produttore/negozio | 01 | LattePanda 2 Alpha i5-8200Y a 305 USD |
| <https://www.dfrobot.com/product-2594.html> | 25/12/2026 | produttore/negozio | 01 | 3 Delta a 369 USD |
| <https://discourse.openrobotics.org/t/foxglove-2-0-integrated-ui-new-pricing-and-open-source-changes/36583> | 25/12/2026 | Forum (2024) | 07 | Login al primo avvio, poi offline: riportato, datato |
| <https://discourse.openrobotics.org/t/mini-pupper-4-on-an-obstacle-course-nav2-reports-goal-reached-too-early/61373> | 2026-12-25 | forum ufficiale | 03 | Nav2 dichiara il goal raggiunto con il robot fermo sul gradino |
| <https://discourse.openrobotics.org/t/strataslam-open-source-multi-floor-slam-for-ros-2-stairs-elevators-ramps-identical-floors/59649> | 2026-12-25 | forum ufficiale | 03 | annuncio di StrataSLAM, assenza di risposte critiche |
| <https://doc.qt.io/qt-6/licensing.html> | 25/12/2026 | Documentazione | 07 | Moduli GPLv3 |
| <https://doc.qt.io/qt-6/qt-releases.html> | 25/12/2026 | Documentazione | 07 | 6.12.1, 6.8 LTS, date di supporto |
| <https://doc.qt.io/qt-6/qtmodules.html> | 25/12/2026 | Documentazione | 07 | Moduli deprecati |
| <https://doc.qt.io/qt-6/qtmultimedia-index.html> | 25/12/2026 | Documentazione | 07 | Backend, licenza, limiti |
| <https://doc.qt.io/qt-6/qtquick3d-index.html> | 25/12/2026 | Documentazione | 07 | Qt Quick 3D: commerciale o GPLv3 |
| <https://doc.qt.io/qt-6/wasm.html> | 25/12/2026 | Documentazione | 07 | Stato di Qt for WebAssembly |
| <https://docs.foxglove.dev/changelog> | 25/12/2026 | Changelog | 07 | Versione 3.8.x, cadenza, deb arm64, data anomala della 3.8.3 |
| <https://docs.foxglove.dev/docs/standalone-license> | 25/12/2026 | Documentazione | 07 | Modalità senza account, marcata Enterprise |
| <https://docs.foxglove.dev/docs/visualization/extensions> | 25/12/2026 | Documentazione | 07 | API delle estensioni, developer seat |
| <https://docs.foxglove.dev/docs/visualization/panels/3d> | 25/12/2026 | Documentazione ufficiale | 06, 07 | Sorgenti URDF e formati mesh; URDF, JointState, mesh, griglie |
| <https://docs.foxglove.dev/docs/visualization/panels/image> | 25/12/2026 | Documentazione | 07 | Codec, annotazioni, modelli di distorsione, Rectify |
| <https://docs.gsplat.studio/whl/pt24cu124/gsplat/> | 29/12/2026 | indice ufficiale | 09g | wheel Windows di gsplat 1.5.3 |
| <https://docs.isaacsim.omniverse.nvidia.com/latest/importer_exporter/export_urdf.html> | 25/12/2026 | Documentazione ufficiale | 06 | Limiti dell'exporter USD→URDF |
| <https://docs.isaacsim.omniverse.nvidia.com/latest/importer_exporter/import_urdf.html> | 25/12/2026 | Documentazione ufficiale | 06 | Importer 1.5.0, script `urdf_import.py` |
| <https://docs.isaacsim.omniverse.nvidia.com/latest/installation/requirements.html> | 25/12/2026 | documentazione ufficiale | 01 | requisiti di Isaac Sim 6.3 |
| <https://docs.lattepanda.com/content/3rd_delta_edition/specification/> | 25/12/2026 | documentazione | 01 | N5105, 12 V, ATmega32U4-MU |
| <https://docs.lattepanda.com/content/alpha_edition/powering/> | 25/12/2026 | documentazione | 01 | PD, 11-15 V DC, LiPo 2S, 10 W all'avvio, 5 W a regime |
| <https://docs.lattepanda.com/content/delta_edition/specification/> | 25/12/2026 | documentazione | 01 | 404: pagina del Delta v1 assente |
| <https://docs.nav2.org/rolling/community/roadmaps/> | 2026-12-25 | documentazione ufficiale | 03 | assenza di 3D, più piani, zampe, esplorazione |
| <https://docs.nav2.org/rolling/configuration_and_development/configuration_guide/controller_plugins/mppi_controller/configuring_mppic/> | 2026-12-25 | documentazione ufficiale | 03 | modelli di moto MPPI, prestazione dichiarata |
| <https://docs.nav2.org/rolling/configuration_and_development/navigation_plugins/> | 2026-12-25 | documentazione ufficiale | 03 | drivetrain per planner e controller, elenco dei layer costmap |
| <https://docs.nvidia.com/cuda/wsl-user-guide/index.html> | 25/12/2026, 29/12/2026 | documentazione ufficiale | 01, 09g | requisiti e limiti di CUDA su WSL2; WSL2: Turing supportata, solo `--gpus all`, limiti |
| <https://docs.nvidia.com/datacenter/cloud-native/container-toolkit/latest/cdi-support.html> | 25/12/2026 | documentazione ufficiale | 01 | CDI automatico dalla 1.18.0 |
| <https://docs.nvidia.com/datacenter/cloud-native/container-toolkit/latest/install-guide.html> | 25/12/2026 | documentazione ufficiale | 01 | versione 1.20.3, installazione |
| <https://docs.ollama.com/capabilities/structured-outputs> | 25/12/2026 | documentazione ufficiale | 05 | Campo `format`, raccomandazioni, visione, niente cloud |
| <https://docs.openvino.ai/2026/about-openvino/release-notes-openvino/system-requirements.html> | 25/12/2026 | documentazione ufficiale | 04 | CPU e sistemi supportati; nessun minimo AVX2 dichiarato |
| <https://docs.openvino.ai/system_requirements> | 25/12/2026 | documentazione | 01 | CPU e GPU supportate; Celeron non elencati |
| <https://docs.typesafe.ai/> | 25/12/2026 | documentazione ufficiale | 05 | Cos'è Jev, tipi di domanda |
| <https://docs.typesafe.ai/api/errors.md> | 25/12/2026 | documentazione ufficiale | 05 | Regole di richiesta, codici 429 e 529, backoff |
| <https://docs.typesafe.ai/api/regional-endpoints.md> | 25/12/2026 | documentazione ufficiale | 05 | Solo endpoint automatico e USA; nessuna regione UE |
| <https://docs.typesafe.ai/concepts/how-to-build-with-system-one.md> | 25/12/2026 | documentazione ufficiale | 05 | "Code owns the control flow", soglia 0,7, circa 100 ms |
| <https://docs.typesafe.ai/images.md> | 25/12/2026 | documentazione ufficiale | 05 | Immagini accettate ma non pronte per la produzione, limiti |
| <https://docs.typesafe.ai/introduction/quickstart.md> | 25/12/2026 | documentazione ufficiale | 05 | Endpoint, autenticazione, SDK e versioni minime |
| <https://docs.typesafe.ai/model-jaggedness.md> | 25/12/2026 | documentazione ufficiale | 05 | Limiti noti: numeri, indirezione, ordine delle opzioni, contenuto avversario |
| <https://docs.typesafe.ai/models.md> | 25/12/2026 | documentazione ufficiale | 05 | Versioni, alias, contesto, limiti di utilizzo non numerici, ciclo di vita |
| <https://docs.vllm.ai/en/latest/features/structured_outputs.html> | 25/12/2026 | documentazione ufficiale | 05 | `structured_outputs`, rimozioni |
| <https://dronexl.co/2026/09/21/livox-mid-360l-lidar-half-point-rate-robots/> | 25/12/2026 | stampa, via riassunto | 02 | prezzo, peso, consumo del Mid-360L [R] |
| <https://emanual.robotis.com/docs/en/dxl/ax/ax-12a/> | 25/12/2026 | documentazione ufficiale | 04 | AX-12A: 1,5 N·m a 12 V, 59 rpm, feedback |
| <https://www.feetechrc.com/2020-05-13_56655.html> | 25/12/2026 | pagina ufficiale del costruttore | 04 | STS3215: 19,5 kg·cm a 7,4 V, feedback, dimensioni |
| <https://foxglove.dev/legal/terms> | 25/12/2026 | Termini ufficiali (28/05/2025) | 07 | Licenza, divieti, revocabilità del Free, uso dei dati |
| <https://foxglove.dev/pricing> | 25/12/2026 | Sito ufficiale | 07 | Piani, limiti del Free, seat; alcune celle non leggibili |
| <https://github.com/abdulkadrtr/hexapod-drl> | 25/12/2026 | repository, MIT | 04 | solo simulazione, 2,33 kg, 2 N·m, height map |
| <https://github.com/abulhasnat-abdullah/Nav2-Traversability-Layer> | 2026-12-25 | repository di terzi | 03 | layer costmap per le feature di FastDEM |
| <https://github.com/adityakamath/tof_imager_ros> | 25/12/2026 | repository | 02 | driver VL53L5CX/L8CX |
| <https://github.com/adobe/USD-Fileformat-plugins> | 25/12/2026 | Repository ufficiale | 06 | 2026.12; FBX SDK 2020.3.9; USD 23.08–25.11; `usdcat` FBX↔USD |
| <https://github.com/alepot55/SplatSLAM> | 29/12/2026 | repository | 09g | licenza MIT a monte |
| <https://github.com/alvarobartt/sys1> | 25/12/2026 | repository | 05 | Server Rust compatibile |
| <https://github.com/anderslanglands/bbl-usd> | 25/12/2026 | Repository | 07 | Binding fermo a OpenUSD 23.08 |
| <https://github.com/AndrejOrsula/pxr_rs> | 25/12/2026 | Repository | 07 | Binding fermo a OpenUSD 22.11 |
| <https://github.com/AnjieCheng/NaVILA> | 25/12/2026 | repository | 05 | Apache-2.0 per il codice, nessuna integrazione ROS 2 |
| <https://github.com/ANYbotics/elevation_mapping> | 25/12/2026 | repository | 01, 03 | archiviato dal 4 novembre 2024; archiviata, "no longer actively maintained", branch `ros2` fermo al 2022-02 |
| <https://github.com/ANYbotics/grid_map> | 2026-12-25 | repository | 03 | branch `jazzy` 2.2.2, pacchetti, verso di `grid_map_costmap_2d` |
| <https://github.com/ANYbotics/grid_map/tree/jazzy/grid_map_filters/src> | 2026-12-25 | repository | 03 | elenco dei filtri disponibili in Jazzy |
| <https://github.com/apirrone/Open_Duck_Mini> | 25/12/2026 | repository | 04 | uso di BAM, BOM, Pi Zero 2W |
| <https://github.com/apirrone/Open_Duck_Mini_Runtime/blob/main/scripts/v2_rl_walk_mujoco.py> | 25/12/2026 | codice | 04 | `control_freq` a 50 Hz |
| <https://github.com/apirrone/Open_Duck_Playground> | 25/12/2026 | repository senza licenza | 04 | task con backlash |
| <https://github.com/ArduCAM/Arducam_tof_camera> | 25/12/2026 | repository | 02 | nessuna licenza |
| <https://github.com/ariegweomamerie/hexapod_ros2> | 25/12/2026 | repository, MIT | 04 | Jazzy, solo simulazione, tripod |
| <https://github.com/ArthurBrussee/brush> | 29/12/2026 | repository | 09g | release; nessuna modalità incrementale trovata |
| <https://github.com/assimp/assimp> | 25/12/2026 | Repository | 06 | Data dell'ultimo push |
| <https://github.com/Atostek/ros2-client> | 25/12/2026 | Repository | 07 | Backend DDS e Zenoh |
| <https://github.com/Autodesk/maya-usd> | 25/12/2026 | Repository ufficiale | 06 | 0.38.0; meccanismo Adaptor; nessun export fisico integrato |
| <https://github.com/BehaviorTree/BehaviorTree.CPP> | 25/12/2026 | repository | 05 | MIT, 4.11.0 e 4.11.2, C++17, vcpkg |
| <https://github.com/BehaviorTree/BehaviorTree.ROS2> | 25/12/2026 | repository | 05 | Solo branch `humble`, ultimo push 11/2025 |
| <https://github.com/bevyengine/bevy> | 25/12/2026 | Repository | 07 | Cadenza, funzioni 3D |
| <https://github.com/bluenviron/mediamtx> | 25/12/2026 | repository | 01 | v1.23.0, MIT |
| <https://github.com/bnbhat/bno08x_ros2_driver> | 25/12/2026 | repository | 02 | driver BNO08x |
| <https://github.com/bresilla/urdf2usd> | 25/12/2026 | Repository | 06 | 04/2026, 0 stelle |
| <https://github.com/byangw/PCT_planner> | 2026-12-25 | repository | 03 | GPL-2.0, fermo al 2025-02 |
| <https://github.com/C00kieMonsta/pi-hexapod> | 25/12/2026 | repository, MIT | 04 | servo PWM con interruttori sui piedi e arresto su sovracorrente |
| <https://github.com/caochao39/tare_planner> | 2026-12-25 | repository | 03 | branch ROS 2, licenza assente |
| <https://github.com/catid/Zdepth> | 29/12/2026 | repository | 09g | rapporti di compressione e tempi su Azure Kinect |
| <https://github.com/chengxuxin/extreme-parkour> | 25/12/2026 | repository | 04 | configurazione depth, dipendenza da Isaac Gym |
| <https://github.com/chenpeiting/spider> | 25/12/2026 | repository senza licenza | 04 | CPG + residuo RL su SpiderPi |
| <https://github.com/chenyuting3077/realsense-to-usd> | 29/12/2026 | repository | 09g | confronto di tracker su registrazioni D455 |
| <https://github.com/chvmp/champ> | 25/12/2026 | repository, BSD-3 | 04 | branch `ros2` fermo al 24/02/2023, quadrupedi |
| <https://github.com/cra-ros-pkg/robot_localization> | 25/12/2026 | repository ufficiale | 02 | ramo `jazzy-devel`, BSD, data |
| <https://github.com/CruxDevStuff/allan_ros2> | 25/12/2026 | repository | 02 | ROS 2, BSD-3 |
| <https://github.com/csiro-robotics/syropod_highlevel_controller> | 25/12/2026 | repository | 04 | distro, branch, fork, issue 16, licenza, funzioni |
| <https://github.com/ctu-mrs/mrs_icm_imu_driver> | 25/12/2026 | repository | 02 | driver ICM-42688 |
| <https://github.com/Denys88/rl_games> | 25/12/2026 | repository | 04 | versione e data |
| <https://github.com/dfki-ric/phobos> | 25/12/2026 | Repository ufficiale | 06 | 2.0.2; Blender ≥ 3.3; CLI; avviso di migrazione |
| <https://github.com/dhruba564/live-3d-reconstruction> | 29/12/2026 | repository | 09g | on-the-fly-nvs su un portatile Windows da 4 GB |
| <https://github.com/dottxt-ai/outlines> | 25/12/2026 | repository | 05 | Apache-2.0, 1.3.3 |
| <https://github.com/EasyNavigation/StrataSLAM> | 2026-12-25 | repository | 03 | v1.1.0, Apache-2.0, Jazzy/Lyrical, RGB-D, submap per piano |
| <https://github.com/eclipse-cyclonedds/cyclonedds> | 25/12/2026 | repository | 01 | versione e manutenzione |
| <https://github.com/eclipse-zenoh/zenoh-plugin-ros2dds> | 25/12/2026 | repository | 01 | release 1.10.2, uso del bridge |
| <https://github.com/eclipse-zenoh/zenoh-ts> | 25/12/2026 | Repository | 07 | Dipendenza dal plugin remote-api |
| <https://github.com/emilk/egui> | 25/12/2026 | Repository | 07 | Maturità dichiarata, cadenza, 3D, accessibilità |
| <https://github.com/emilk/egui/issues/5566> | 25/12/2026 | Issue | 07 | Widget video richiesto e non presente |
| <https://github.com/eProsima/Fast-DDS> | 25/12/2026 | repository | 01 | versione e manutenzione |
| <https://github.com/ERC-BPGC/SpiderBot> | 25/12/2026 | repository, Apache-2.0 | 04 | esapode in mjlab con sim-to-real, servo Feetech, policy ONNX |
| <https://github.com/eric-heiden/URDF2MJCF> | 25/12/2026 | Repository | 06 | Fermo dal 2018, senza licenza |
| <https://github.com/ethz-asl/kalibr> | 25/12/2026 | repository | 02 | solo ROS 1, Docker ufficiale |
| <https://github.com/ethz-asl/rovio> | 25/12/2026 | metadati del repository | 02 | data |
| <https://github.com/ethz-asl/voxblox> | 2026-12-25 | repository | 03 | fermo dal 2024, ROS 1 |
| <https://github.com/ethz-asl/wavemap> | 2026-12-25 | repository | 03 | fermo dal 2024, interfaccia ROS 1 |
| <https://github.com/ethz-mrl/GSFusion> | 29/12/2026 | repository | 09g | licenze, ingressi solo da dataset |
| <https://github.com/ethz-mrl/okvis2> | 25/12/2026 | repository ufficiale | 02 | licenza BSD, config D455, ROS 2 |
| <https://github.com/ethz-mrl/OKVIS2-X> | 25/12/2026 | repository ufficiale | 02 | data, licenza, sensori aggiuntivi |
| <https://github.com/facebookincubator/FBX2glTF> | 25/12/2026 | Repository | 06 | Vincolo FBX SDK 2019.2 |
| <https://github.com/facontidavide/Bonxai> | 2026-12-25 | repository | 03 | v0.8.0, MPL-2.0 |
| <https://github.com/FlexBE/flexbe_behavior_engine> | 25/12/2026 | repository | 05 | BSD-3-Clause, ultimo commit 05/2026 |
| <https://github.com/flynneva/bno055> | 25/12/2026 | repository | 02 | driver BNO055 |
| <https://github.com/foxglove/foxglove-sdk> | 25/12/2026 | Repository | 07 | Bridge ROS 2 3.7.1, MIT, capability; SDK 0.34.0 |
| <https://github.com/foxglove/mcap> | 25/12/2026 | Repository ufficiale | 06 | Pacchetti `mcap`, `mcap-ros2-support` |
| <https://github.com/foxglove/ros-foxglove-bridge> | 25/12/2026 | Repository | 07 | Ora solo ROS 1 |
| <https://github.com/foxglove/studio> | 25/12/2026 | Repository | 07 | Archiviato, v2.9.0 del 07/2024 |
| <https://github.com/Freenove/Freenove_Big_Hexapod_Robot_Kit_for_Raspberry_Pi> | 25/12/2026 | repository | 04 | stessa classe hardware, niente ROS |
| <https://github.com/gazebosim/gz-common> | 25/12/2026 | Repository ufficiale | 06 | Loader di mesh |
| <https://github.com/gazebosim/gz-usd> | 25/12/2026 | Repository ufficiale | 06 | `sdf2usd`, `usd2sdf`; solo OpenUSD 24.08; nessuna release |
| <https://github.com/gazebosim/sdformat> | 25/12/2026 | Repository ufficiale | 06 | Parser URDF, push 15/12/2026 |
| <https://github.com/Genesis-Embodied-AI/Genesis> | 25/12/2026 | repository ufficiale | 04, 06 | v1.7.0, backend non NVIDIA dichiarati; Formati letti |
| <https://github.com/gfx-rs/wgpu> | 25/12/2026 | Repository | 07 | Cadenza delle major, issue #1583 e #8740 sul Raspberry Pi |
| <https://github.com/ggml-org/llama.cpp> | 25/12/2026 | repository (`grammars/README.md`) | 05 | Da JSON Schema a GBNF, e i limiti |
| <https://github.com/githubuser0xFFFF/Qt-Advanced-Docking-System> | 25/12/2026 | Repository | 07 | LGPL-2.1, v5.1.1 |
| <https://github.com/gkjohnson/urdf-loaders> | 25/12/2026 | Repository | 07 | URDF in three.js |
| <https://github.com/google-deepmind/mujoco> | 25/12/2026 | repository | 01, 06 | MJX, dipendenze; 4.2.0; USD sperimentale; `mujoco-usd` solo x86_64; mesh STL/OBJ/MSH; default del compilatore sugli URDF; `USDExporter` |
| <https://github.com/google-deepmind/mujoco_playground> | 25/12/2026 | repository ufficiale | 04 | passaggio a reaf-sim + MuJoCo Warp, elenco dei task, `sysid` |
| <https://github.com/google-deepmind/mujoco_warp> | 25/12/2026 | repository | 01, 04 | MJWarp v4.2.0; v4.2.0, parte di Newton |
| <https://github.com/google/brax> | 25/12/2026 | repository ufficiale | 04 | non più mantenuto; MuJoCo Warp successore |
| <https://github.com/gpuweb/gpuweb/wiki/Implementation-Status> | 25/12/2026 | Wiki ufficiale | 07 | Stato di WebGPU per browser e piattaforma |
| <https://github.com/GradientSpaces/LoopSplat> | 29/12/2026 | repository | 09g | attività, file Inria |
| <https://github.com/graphdeco-inria/on-the-fly-nvs> | 29/12/2026 | repository | 09g | Windows 11, solo RGB, niente anello, licenza Inria |
| <https://github.com/haosulab/ManiSkill> | 25/12/2026 | repository | 04 | stato di manutenzione (scartato) |
| <https://github.com/Hellod035/Now_You_See_That> | 25/12/2026 | repository senza licenza | 04 | codice del paper precedente |
| <https://github.com/Hiwonder/JetHexa> | 25/12/2026 | repository, MIT | 04 | ROS 1 |
| <https://github.com/Hiwonder/SpiderPi-Pro> | 25/12/2026 | repository, MIT | 04 | Python senza ROS |
| <https://github.com/hjr37/CG-SLAM> | 29/12/2026 | repository | 09g | licenza e rasterizzatore Inria |
| <https://github.com/hku-mars/FAST_LIO> | 25/12/2026 | repository | 02 | licenza GPL-2.0 |
| <https://github.com/HKUST-Aerial-Robotics/VINS-Fusion> | 25/12/2026 | metadati del repository | 02 | data, licenza |
| <https://github.com/HoangGiang93/urdf_importer> | 25/12/2026 | Repository | 06 | Importer URDF per Blender, 147 stelle |
| <https://github.com/huggingface/lerobot> | 25/12/2026 | repository | 05 | LeRobot v0.7.1, Apache-2.0 |
| <https://github.com/iit-DLSLab/elevation_mapping_gpu_ros2> | 2026-12-25 | repository | 03 | port Humble di terzi, stato |
| <https://github.com/Ikhyeon-Cho/FastDEM> | 2026-12-25 | repository | 03 | README, dipendenze, prestazioni dichiarate, licenza, date |
| <https://github.com/introlab/rtabmap> | 25/12/2026, 29/12/2026 | repository ufficiale | 02, 09g | strategie di odometria, licenza BSD, release 0.24.2; release 0.24.2, binari Windows, frequenza dei nodi |
| <https://github.com/introlab/rtabmap/wiki/Multi-session> | 2026-12-25 | wiki ufficiale | 03 | multi-sessione; nulla su piani e scale |
| <https://github.com/introlab/rtabmap_ros> | 25/12/2026, 29/12/2026 | repository ufficiale | 02, 03, 09g | esempi RealSense, emettitore spento, nota su `unite_imu_method`; 0.23.13, binari Jazzy; pacchetti Jazzy, messaggi `MapGraph` e `MapData` |
| <https://github.com/introlab/rtabmap_ros#recommended-dds> | 25/12/2026 | repository | 01 | misure 17,5 / 26 / 27 Hz, `LARGE_DATA` |
| <https://github.com/iory/mjcf2urdf> | 25/12/2026 | Repository | 06 | Fermo dal 2020 |
| <https://github.com/isaac-sim/IsaacLab> | 25/12/2026 | Repository ufficiale | 06 | 3.1.0 |
| <https://github.com/isaac-sim/IsaacLab/blob/v3.1.0/docs/source/concepts/actuators.rst> | 25/12/2026 | documentazione ufficiale | 04 | modelli di attuatore |
| <https://github.com/isaac-sim/IsaacLab/blob/v3.1.0/docs/source/isaaclab/installation.rst> | 25/12/2026 | documentazione ufficiale | 04 | requisiti di GPU, driver, Python, sistemi |
| <https://github.com/isaac-sim/IsaacLab/releases/tag/v3.1.0> | 25/12/2026 | release ufficiale | 04 | multi-backend, Newton di default, deprecazione del percorso Kit |
| <https://github.com/isaac-sim/IsaacSim> | 25/12/2026 | Repository ufficiale | 06 | 6.3.0, requisiti GPU e sistema, licenza |
| <https://github.com/isaac-sim/urdf-importer-extension> | 25/12/2026 | Repository | 06 | Archiviato dal 24/07/2025 |
| <https://github.com/jagennath-hari/RGBD-3DGS-SLAM> | 29/12/2026 | repository, sorgente | 09g | ingressi ROS 2, istantanee, limite di 60.000, misure dell'autore |
| <https://github.com/jagennath-hari/SplatSLAM> | 29/12/2026 | sorgente (`54174c5`) | 09g | mapper incrementale, eliminazione al limite, commenti su MonoGS |
| <https://github.com/josuebcc/hexapod-ros2> | 25/12/2026 | repository, MIT | 04 | solo metadati |
| <https://github.com/jzhzhang/Uni-NaVid> | 25/12/2026 | repository | 05 | MIT, Vicuna-7B, 5 Hz su A100, solo valutazione offline |
| <https://github.com/Kaneki11-re/Hexapod> | 25/12/2026 | repository, Apache-2.0 | 04 | solo metadati |
| <https://github.com/KDAB/KDDockWidgets> | 25/12/2026 | Repository | 07 | GPL o commerciale |
| <https://github.com/KevinOchs/hexapod_ros> | 25/12/2026 | repository | 04 | ROS 1, abbandonato |
| <https://github.com/khssnv/spot-sdk/blob/master/docs/release_notes.md> | 25/12/2026 | fork, solo da riassunto | 01 | discesa dalla scala prima di sedersi |
| <https://github.com/KingKongRobotics/jumper> | 25/12/2026 | repository, Apache-2.0 | 04 | limiti misurati: scala 3 cm, asperità 5 cm |
| <https://github.com/kscalelabs/ksim> | 25/12/2026 | repository | 04 | stato di manutenzione (scartato) |
| <https://github.com/kscalelabs/urdf2mjcf> | 25/12/2026 | Repository | 06 | Fermo dal 26/09/2025 |
| <https://github.com/KumarRobotics/msckf_vio> | 25/12/2026 | metadati del repository | 02 | data |
| <https://github.com/Lab-of-AI-and-Robotics/GS_ICP_SLAM> | 29/12/2026 | repository | 09g | licenza del rasterizzatore, nessun ingresso dal vivo |
| <https://github.com/ldrobotSensorTeam/ldlidar_stl_ros2> | 25/12/2026 | repository | 02 | driver ufficiale fermo al 01/02/2024 |
| <https://github.com/leggedrobotics/DiskChunGS> | 29/12/2026 | repository | 09g | GPL-3.0 con parti Inria |
| <https://github.com/leggedrobotics/elevation_mapping_cupy> | 25/12/2026 | repository | 01, 03 | ramo `ros2`, v2.2.0 per Jazzy; branch `ros2`, requisiti, `plane_segmentation/COLCON_IGNORE`, issue #139 e #141, `core_param.yaml` |
| <https://github.com/leggedrobotics/elevation_mapping_cupy/releases> | 2026-12-25 | release notes | 03 | contenuto di v2.1.0 e v2.2.0 |
| <https://github.com/leggedrobotics/jetfast> | 29/12/2026 | repository | 09g | codice non ancora pubblicato, LiDAR |
| <https://github.com/leggedrobotics/legged_gym> | 25/12/2026 | repository | 04 | stato di manutenzione (scartato) |
| <https://github.com/leggedrobotics/rsl_rl> | 25/12/2026 | repository | 04 | v6.1.0 |
| <https://github.com/leggedrobotics/wild_visual_navigation> | 2026-12-25 | repository | 03 | ROS 1, integrazione con il branch `main` di cupy |
| <https://github.com/lichtblick-suite/lichtblick> | 25/12/2026 | Repository | 07 | Licenza, release, autori dei commit, issue #1569, ricerca nel codice |
| <https://github.com/lighttransport/tinyusdz> | 25/12/2026 | Repository | 07 | Rinominato LightUSD, v1.0.0 |
| <https://github.com/LightwheelAI/mjcf2usd> | 25/12/2026 | Repository | 06 | Fermo dal 08/08/2025 |
| <https://github.com/LightwheelAI/usd2mjcf> | 25/12/2026 | Repository | 06 | 27/07/2026, nessuna release |
| <https://github.com/Livox-SDK/livox_ros_driver2> | 25/12/2026 | repository | 02 | driver Livox, data |
| <https://github.com/lukasvst/dm-vio> | 25/12/2026 | metadati del repository | 02 | data, licenza |
| <https://github.com/luxonis/depthai-ros> | 25/12/2026 | repository | 02 | MIT, data |
| <https://github.com/MAC-VO/MAC-VO> | 25/12/2026 | metadati del repository | 02 | data, licenza |
| <https://github.com/MayankSinghx01/Hexapod> | 25/12/2026 | repository senza licenza | 04 | solo metadati e README |
| <https://github.com/mertgulerx/frontier_exploration_ros2> | 2026-12-25 | repository | 03 | Apache-2.0, CI Jazzy, creato 2026-04 |
| <https://github.com/mgonzs13/llama_ros> | 25/12/2026 | repository | 05 | MIT, 6.2.7, distro supportate, GBNF |
| <https://github.com/MichaelFYang/far_planner> | 2026-12-25 | repository | 03 | distro testate, licenza assente |
| <https://github.com/micro-ROS/micro-ROS-Agent> | 25/12/2026 | repository | 01 | rami per distro, nessun binario |
| <https://github.com/micro-ROS/micro_ros_arduino> | 25/12/2026 | repository | 01 | schede supportate, ramo fermo a `kilted` |
| <https://github.com/micro-ROS/micro_ros_espidf_component> | 25/12/2026 | repository | 01 | push 09/11/2026 |
| <https://github.com/micro-ROS/micro_ros_platformio> | 25/12/2026 | repository | 01 | push 17/09/2025 |
| <https://github.com/micro-ROS/micro_ros_raspberrypi_pico_sdk> | 25/12/2026 | repository | 01 | push 28/01/2026 |
| <https://github.com/micro-ROS/micro_ros_setup> | 25/12/2026 | repository | 01 | distro supportate, release 6.1.0 |
| <https://github.com/mike-tr/Hexapod> | 25/12/2026 | repository, MIT | 04 | solo metadati |
| <https://github.com/mikedh/trimesh> | 25/12/2026 | Repository | 06 | Versione, licenza |
| <https://github.com/MisEty/GPS-SLAM> | 29/12/2026 | repository | 09g | AGPL-3.0 con file Inria, viewer in linea da fare |
| <https://github.com/MisEty/RTG-SLAM> | 29/12/2026 | repository | 09g | GPL-3.0 con file Inria, attività |
| <https://github.com/MIT-SPARK/Kimera-VIO> | 25/12/2026 | metadati del repository | 02 | data, licenza, stato del wrapper ROS 2 |
| <https://github.com/MorningStar0709/jumper-locomotion> | 25/12/2026 | repository, Apache-2.0 | 04 | RL con mjlab sullo stesso robot |
| <https://github.com/MrChenWang/StairNet-DepthIn> | 2026-12-25 | repository | 03 | nessuna licenza, scartato |
| <https://github.com/MrNeRF/LichtFeld-Studio/releases/tag/v0.5.5> | 29/12/2026 | release | 09g | SLAM nativo da registrazioni |
| <https://github.com/mujocolab/mjlab> | 25/12/2026 | repository e documentazione ufficiale | 04 | requisiti, terreni, sensori, attuatori, ritardo, progetti, issue #753 #782 #784 |
| <https://github.com/mujocolab/mjlab/blob/main/docs/source/installation.rst> | 25/12/2026 | documentazione ufficiale | 04 | "Turing or newer", driver 580+, Python 3.11+ |
| <https://github.com/muskie82/MonoGS> | 29/12/2026 | repository | 09g | licenza non commerciale di Imperial College |
| <https://github.com/mxpv/openusd> | 25/12/2026 | Repository | 07 | Copertura di USD in Rust, conformità, maturità, contributori |
| <https://github.com/Myzhar/ldrobot-lidar-ros2> | 25/12/2026 | repository | 02 | driver LD19, Apache-2.0 |
| <https://github.com/nasa-jpl/rosa> | 25/12/2026 | repository | 05 | Apache-2.0, v1.0.11, assistente per l'operatore |
| <https://github.com/naturerobots/mesh_navigation> | 2026-12-25 | repository | 03 | 3.0.0, Humble/Jazzy/Lyrical, basato su MBF |
| <https://github.com/nerfstudio-project/gsplat> | 29/12/2026 | repository, sorgente | 09g | Apache-2.0, resa di colore e depth, Windows |
| <https://github.com/newton-physics/mujoco-usd-converter> | 25/12/2026 | Repository ufficiale | 06 | 0.11.0, stato alpha, corpi annidati, MjcPhysics, changelog |
| <https://github.com/newton-physics/newton> | 25/12/2026 | repository ufficiale | 04, 06 | v1.9.0, Linux Foundation, requisiti; 1.9.0, Apache-2.0; `add_usd` e resolver di schema |
| <https://github.com/newton-physics/newton-usd-schemas> | 25/12/2026 | Repository ufficiale | 06 | Schemi codeless 0.9.0, stato sperimentale, intento di promozione |
| <https://github.com/newton-physics/urdf-usd-converter> | 25/12/2026 | Repository ufficiale | 06 | 0.4.0, stato alpha, changelog, formati mesh letti |
| <https://github.com/newton-physics/urdf-usd-converter/blob/main/docs/concept_mapping.md> | 25/12/2026 | Documentazione ufficiale | 06 | Mappatura URDF→USD, lacune di UsdPhysics |
| <https://github.com/NHirose/learning-language-navigation> | 25/12/2026 | repository | 05 | MIT, ROS 1, Jetson Orin AGX, fermo a 09/2024 |
| <https://github.com/NTHuyenTran/usd-to-urdf-converter> | 25/12/2026 | Repository | 06 | 09/2026, 0 stelle |
| <https://github.com/ntnu-arl/gbplanner_ros> | 2026-12-25 | repository | 03 | stato, BSD-3, requisiti |
| <https://github.com/NVIDIA-ISAAC-ROS/isaac_ros_nvblox> | 2026-12-25 | repository | 03 | v5.2-0, uscite (costmap 2D, mesh), tempi dichiarati, licenza |
| <https://github.com/NVIDIA-ISAAC-ROS/isaac_ros_visual_slam> | 25/12/2026 | repository ufficiale | 02 | wrapper ROS 2, Apache-2.0 |
| <https://github.com/nvidia-isaac/cuVSLAM> | 25/12/2026, 29/12/2026 | repository ufficiale | 02, 09g | modalità, requisito CUDA, licenza limitata a NVIDIA, consiglio sull'esposizione; licenza, piattaforme, modi RGB-D e inerziale |
| <https://github.com/nvidia-isaac/nvblox> | 2026-12-25 | repository | 03 | libreria solo GPU; licenza non riconosciuta |
| <https://github.com/NVIDIA-Omniverse/mjcf-importer-extension> | 25/12/2026 | Repository | 06 | Archiviato dal 24/07/2025 |
| <https://github.com/NVIDIA/warp> | 25/12/2026 | repository | 01 | v1.20.1, requisiti di driver e GPU |
| <https://github.com/OctoMap/octomap_mapping> | 2026-12-25 | repository | 03 | branch `ros2`, 2.3.1, BSD |
| <https://github.com/ollaya-dev/ollaya> | 25/12/2026 | repository | 05 | Server compatibile `/v1/systemone`, elenco dei modelli, cifre autodichiarate |
| <https://github.com/openrobotics/reps/blob/main/_posts/rep-0158:2006.md> | 25/12/2026 | Specifica ufficiale (REP accettata) | 06 | Profilo USD per ROS: unità, assi, layer, `ros:joint:name`, conversioni lossy |
| <https://github.com/openrr/mesh-loader> | 25/12/2026 | Repository | 07 | STL, COLLADA, OBJ |
| <https://github.com/openvla/openvla> | 25/12/2026 | repository | 05 | Manipolazione, fermo a 03/2025 |
| <https://github.com/ori-drs/allan_variance_ros> | 25/12/2026 | repository | 02 | ROS 1, BSD-3 |
| <https://github.com/ori-drs/pronto> | 25/12/2026 | repository | 02 | LGPL-2.1, Humble, stati dei giunti |
| <https://github.com/pablode/guc> | 25/12/2026 | Repository | 06 | glTF→USD |
| <https://github.com/peter-nebe/stair-step-detector> | 2026-12-25 | repository | 03 | GPL-3.0, sensore L515 |
| <https://github.com/PiggyGaGa/URDF2FBX> | 25/12/2026 | Repository | 06 | Esistenza, MIT, 02/2025, 9 stelle |
| <https://github.com/PlanSys2/ros2_planning_system> | 25/12/2026 | repository | 05 | Apache-2.0, 4.0.0 |
| <https://github.com/Prassi07/staircase_autonomy> | 2026-12-25 | repository | 03 | ROS 2 Humble, BSD-3, ipotesi sulla camera |
| <https://github.com/PRBonn/2DGS-SLAM> | 29/12/2026 | repository, sorgente | 09g | D455 dal vivo, licenze Inria nelle sottocartelle |
| <https://github.com/princeton-vl/DPVO> | 25/12/2026 | metadati del repository | 02 | data, licenza |
| <https://github.com/princeton-vl/DROID-SLAM> | 25/12/2026 | metadati del repository | 02 | data, licenza |
| <https://github.com/qiayuanl/legged_control> | 25/12/2026 | repository archiviato | 04 | scartato |
| <https://github.com/raspberrypi/linux> | 25/12/2026 | repository | 01, 02 | `bcm2711_rt_defconfig` con `CONFIG_PREEMPT_RT=y`; `bcm2711_defconfig` di `rpi-6.12.y` senza voci `HID_SENSOR` |
| <https://github.com/rathore-rl1lmg1/Hexapod> | 25/12/2026 | repository, Apache-2.0 | 04 | AX-12A, 2,8 kg, 50 Hz, solo piano su hardware |
| <https://github.com/realsenseai/librealsense> | 25/12/2026 | repository | 01, 02 | pacchetti per Ubuntu 20-26, kernel con DKMS; release v2.59.2, piattaforme, opzioni dell'emettitore, metadati, `rs-imu-calibration` |
| <https://github.com/realsenseai/librealsense/issues/11089> | 25/12/2026 | issue ufficiale | 02 | D455 su Pi 4B con RSUSB: l'IMU si blocca |
| <https://github.com/realsenseai/librealsense/issues/14712> | 25/12/2026 | issue ufficiale | 01, 02 | IMU assente su Pi 5 con Ubuntu 24.04; Pi non supportato; IMU su Raspberry Pi: problema noto, nessuna correzione |
| <https://github.com/realsenseai/librealsense/issues/16072> | 25/12/2026 | issue ufficiale | 02 | campioni gyro vecchi all'avvio, timestamp nel futuro |
| <https://github.com/realsenseai/librealsense/pull/15976> | 25/12/2026 | PR ufficiale | 02 | sensibilità IMU riscritta a ogni apertura, non in una release |
| <https://github.com/realsenseai/realsense-ros> | 25/12/2026 | repository | 01, 02 | `image_transport` disabilitato con lifecycle node; release 4.59.2, distro, `unite_imu_method`, `emitter_enabled`, correzione IMU |
| <https://github.com/realsenseai/realsense-ros/issues/1657> | 25/12/2026 | issue ufficiale | 02 | emettitore alternato: tutti i frame pubblicati, selezione via metadati |
| <https://github.com/rerun-io/cpp-example-ros2-bridge> | 25/12/2026 | Repository | 07 | Archiviato |
| <https://github.com/rerun-io/rerun> | 25/12/2026 | Documentazione ufficiale (`docs/content/convert/urdf.md`) | 06, 07 | Importer URDF, formati mesh, texture non supportate; Versioni, esempi di estensione, URDF, dimensione del codice, modello di business |
| <https://github.com/rerun-io/rerun/issues/1136> | 25/12/2026 | Issue | 07 | Point cloud da milioni di punti |
| <https://github.com/rerun-io/rerun/issues/12960> | 25/12/2026 | Issue | 07 | Memory leak dell'importer MCAP |
| <https://github.com/rerun-io/rerun/issues/13062> | 25/12/2026 | Issue | 07 | Memory leak aperto il 07/12/2026 |
| <https://github.com/rerun-io/rerun/issues/2315> | 25/12/2026 | Issue | 07 | Fisheye e distorsione, aperta dal 2023 |
| <https://github.com/rerun-io/rerun/issues/2337> | 25/12/2026 | Issue | 07 | Viewer web personalizzato non supportato |
| <https://github.com/rerun-io/rerun/issues/2499> | 25/12/2026 | Issue | 07 | Brown-Conrady, aperta dal 2023 |
| <https://github.com/rerun-io/rerun/issues/7115> | 25/12/2026 | Issue | 07 | Rallentamento con molte entità |
| <https://github.com/rerun-io/rosbag2_storage_rrd> | 25/12/2026 | Repository | 07 | Sperimentale |
| <https://github.com/rewire-run/rewire> | 25/12/2026 | Repository | 07 | Solo binari, "unfree", nessuna licenza |
| <https://github.com/Rhoban/bam> | 25/12/2026 | repository e documentazione ufficiale | 04 | servo già identificati, banco a pendolo, traiettorie, release v1.2.0 |
| <https://github.com/Rhoban/bam/blob/main/docs/identification/setup.rst> | 25/12/2026 | documentazione ufficiale | 04 | requisiti del banco di identificazione |
| <https://github.com/Rhoban/bam/blob/main/docs/usage/mjlab_gpu.rst> | 25/12/2026 | documentazione ufficiale | 04 | `BamActuatorCfg`, compatibilità con mjlab 1.6 |
| <https://github.com/Rithwik-Ravi/Z.O.E.-Hexapod-Isaac-Lab-Reinforced-Learning> | 25/12/2026 | repository | 04 | ST3215, 5 kg, obiettivo gradini da 4 cm, niente hardware |
| <https://github.com/Rithwik-Ravi/Z.O.E.-Hexapod-ROS2-Navigation> | 25/12/2026 | repository, BSD-3 | 04 | solo metadati |
| <https://github.com/robo-friends/m-explore-ros2> | 2026-12-25 | repository | 03 | commit del 21-22/12/2026, BSD nel `package.xml` |
| <https://github.com/robodhruv/visualnav-transformer> | 25/12/2026 | repository | 05 | MIT, ROS 1 Noetic, fermo a 09/2024 |
| <https://github.com/robosoft-ai/SMACC2> | 25/12/2026 | repository | 05 | Apache-2.0, 3.1.0, attivo a 11/2026 |
| <https://github.com/RobotecAI/rai> | 25/12/2026 | repository | 05 | Apache-2.0, 2.12.4, Jazzy, tool Nav2 |
| <https://github.com/robotology/blender-robotics-utils> | 25/12/2026 | Repository | 06 | Fermo dal 04/12/2024 |
| <https://github.com/rootlesswater/DiskChunGS-RealSense> | 29/12/2026 | repository | 09g | RealSense via TCP verso un server con GPU |
| <https://github.com/ros-controls/ros2_control> | 25/12/2026 | repository | 01 | attivo, Apache-2.0 |
| <https://github.com/ros-misc-utilities/ffmpeg_encoder_decoder> | 25/12/2026 | repository | 01 | nessun percorso a 16 bit |
| <https://github.com/ros-misc-utilities/ffmpeg_image_transport> | 25/12/2026 | repository | 01 | encoder supportati, bit rate di default |
| <https://github.com/ros-misc-utilities/foxglove_compressed_video_transport> | 25/12/2026 | repository | 01 | video compresso leggibile da Foxglove |
| <https://github.com/ros-navigation/navigation2> | 2026-12-25 | repository | 03, 05 | pacchetti del branch `jazzy`, `nav2_route/README.md` e uso multi-piano; Licenze per pacchetto, dipendenza da `behaviortree_cpp`, nodi e alberi disponibili |
| <https://github.com/ros-navigation/navigation2/releases> | 2026-12-25 | release notes | 03 | 1.5.4, 1.3.14, 1.4.2 e relative date |
| <https://github.com/ros-perception/image_transport_plugins> | 25/12/2026 | repository | 01 | formati e parametri di `compressed`, `compressedDepth`, `zstd` |
| <https://github.com/ros-simulation/openusd-schemas> | 25/12/2026 | Repository ufficiale | 06 | `ros-usd-check`, `usdRosValidators`; push 09/09/2026; licenza Apache-2.0 |
| <https://github.com/ros/rosdistro> | 25/12/2026 | repository ufficiale | 01, 07 | stato delle distro, versioni rilasciate; `rclrs` assente, `rosidl_rust` presente; versioni di `rmw_zenoh` |
| <https://github.com/ros/sdformat_urdf> | 25/12/2026 | Repository ufficiale | 06 | È un plugin, non un convertitore di file |
| <https://github.com/ros2-rust/ros2_rust> | 25/12/2026 | Repository | 07 | Funzioni di `rclrs`, nessuna garanzia di stabilità |
| <https://github.com/ros2-rust/rosidl_rust> | 25/12/2026 | Repository | 07 | Generatore rilasciato per distro |
| <https://github.com/ros2/rmw_zenoh> | 25/12/2026 | repository e issue | 01 | configurazione multi-host, SHM, versione di Zenoh, issue #569-#1126 |
| <https://github.com/ros2/rmw_zenoh/blob/rolling/docs/design.md> | 25/12/2026 | Documentazione di progetto | 07 | Key expression, CDR, attachment |
| <https://github.com/ros2/ros2_documentation> | 25/12/2026 | documentazione ufficiale (sorgente) | 01 | rilasci ed EOL, tier di Lyrical, RMW di default, variabili di discovery |
| <https://github.com/ros2/rviz> | 25/12/2026 | Codice (`mesh_loader.cpp`) | 06, 07 | RViz carica le mesh con assimp e `.mesh`; `rviz_rendering`: Qt 5 su Jazzy, Qt 6 su Lyrical e Rolling |
| <https://github.com/rosblox/pca9685_ros2_control> | 25/12/2026 | repository | 01 | senza licenza, fermo da maggio 2025 |
| <https://github.com/roslibrust/roslibrust> | 25/12/2026 | Repository | 07 | Backend disponibili; "Kilted-or-newer" |
| <https://github.com/RossHartley/invariant-ekf> | 25/12/2026 | repository | 02 | BSD-3, fermo al 2019 |
| <https://github.com/rpng/MINS> | 25/12/2026 | metadati del repository | 02 | data, licenza |
| <https://github.com/rpng/open_vins> | 25/12/2026 | repository | 01, 02 | GPL-3.0, stato di Jazzy; GPL-3.0, config D455, guida di calibrazione, issue #435, PR #500 e #556 |
| <https://github.com/saguru23/LightSplat> | 29/12/2026 | repository, sorgente | 09g | ingresso ROS 1, file Inria |
| <https://github.com/sair-lab/AirSLAM> | 25/12/2026 | metadati del repository | 02 | data, licenza |
| <https://github.com/Sanidhya-Verma/Gaussian_Splat> | 29/12/2026 | repository | 09g | gaussiane dalla depth D455 senza training |
| <https://github.com/SeanReg/nav2_wavefront_frontier_exploration> | 2026-12-25 | repository | 03 | stato e licenza |
| <https://github.com/search> | 25/12/2026 | Ricerca | 06 | Assenza di esportatori Maya/Houdini→URDF; progetti minori |
| <https://github.com/sequenceplanner/r2r> | 25/12/2026 | Repository | 07 | Funzioni, distro supportate |
| <https://github.com/Shiaoming/stair-perception> | 2026-12-25 | repository | 03 | licenza e data |
| <https://github.com/ShuoYangRobotics/Cerberus> | 25/12/2026 | repository | 02 | GPL-3.0, fermo al 2023 |
| <https://github.com/SirErico/nav2_gridmap_traversability_layer> | 2026-12-25 | repository di terzi | 03 | esempio di layer costmap da grid_map |
| <https://github.com/Slamtec/sllidar_ros2> | 25/12/2026 | repository | 02 | driver RPLIDAR, BSD-2 |
| <https://github.com/slint-ui/slint/blob/master/LICENSE.md> | 25/12/2026 | Repository | 07 | Tripla licenza, embedded escluso dalla Royalty-free |
| <https://github.com/SpectacularAI/HybVIO> | 25/12/2026 | metadati del repository | 02 | data, licenza |
| <https://github.com/stack-of-tasks/pinocchio> | 25/12/2026 | Repository | 06 | Formati letti, licenza |
| <https://github.com/stella-cv/stella_vslam> | 25/12/2026 | metadati del repository | 02 | data |
| <https://github.com/SteveMacenski/spatio_temporal_voxel_layer> | 2026-12-25 | repository | 03 | 2.7.0, LGPL-2.1 |
| <https://github.com/suchetanrs/roadmap-explorer> | 2026-12-25 | repository | 03 | stato e licenza |
| <https://github.com/SuperDiver/ORB2GS> | 29/12/2026 | repository | 09g | pose più gsplat incrementale, anello spento |
| <https://github.com/syundo0730/urdf2any> | 25/12/2026 | Repository | 06 | 0.3.0, funzioni e limiti, 1 stella |
| <https://github.com/szturobotics/Stair-detection-and-modelling-project> | 2026-12-25 | repository | 03 | GPL-3.0, scartato |
| <https://github.com/tauri-apps/tauri> | 25/12/2026 | Repository | 07 | 2.13.1 stabile, 3.0 alpha, runtime CEF |
| <https://github.com/Toni-SM/skrl> | 25/12/2026 | repository | 04 | versione e data |
| <https://github.com/typesafe-ai> | 25/12/2026 | repository | 05 | SDK Python e JS, licenza MIT, date di push |
| <https://github.com/ufbx/ufbx> | 25/12/2026 | Repository | 06 | Licenza, sola lettura |
| <https://github.com/uleroboticsgroup/yasmin> | 25/12/2026 | repository | 05 | Apache-2.0, 6.1.5, C++/Python, editor |
| <https://github.com/UMich-CURLY/drift> | 25/12/2026 | repository | 02 | BSD-3, encoder e contatti |
| <https://github.com/unitreerobotics/unilidar_sdk2> | 25/12/2026 | repository | 02 | BSD-3, fermo al 10/03/2025 |
| <https://github.com/UZ-SLAMLab/ORB_SLAM3> | 25/12/2026 | metadati del repository | 02 | data, licenza |
| <https://github.com/uzh-rpg/rpg_svo_pro_open> | 25/12/2026 | metadati del repository | 02 | data, licenza |
| <https://github.com/VladyslavUsenko/basalt> | 25/12/2026 | metadati del repository | 02 | data, licenza |
| <https://github.com/yuhang0131/kalibr_ros2> | 25/12/2026 | repository | 02 | port a Humble |
| <https://github.com/ZettaScaleLabs/ros-z> | 25/12/2026 | Repository | 07 | Rinominato Hiroz, stato sperimentale |
| <https://github.com/zinuok/VINS-Fusion-ROS2> | 25/12/2026 | repository | 02 | Foxy, Ubuntu 20.04 |
| <https://huggingface.co/a8cheng/navila-llama3-8b-8f> | 25/12/2026 | model hub | 05 | Base Llama 3 8B, checkpoint senza tag di licenza |
| <https://huggingface.co/Cloudflare/clef-flash> | 25/12/2026 | model hub | 05 | Apache-2.0, 9,4 G di parametri, modello base |
| <https://huggingface.co/convaiinnovations/laya> | 25/12/2026 | model hub | 05 | Apache-2.0, 421 M di parametri, modello base |
| <https://huggingface.co/lerobot/smolvla_base> | 25/12/2026 | model hub | 05 | 450 M di parametri |
| <https://ieeexplore.ieee.org/document/8870968> | 25/12/2026 | paper ECMR 2019, via riassunto | 02 | esapode con T265 e D435 [R] |
| <https://www.ipb.uni-bonn.de/wp-content/papercite-data/pdf/zhong2026tro.pdf> | 29/12/2026 | paper | 09g | 2DGS-SLAM: 0,92 fps e 10,8 GB su A6000; LoopSplat |
| <https://isaac-sim.github.io/IsaacLab/main/source/isaaclab/installation.html> | 25/12/2026 | documentazione | 01 | Isaac Lab 3.1.0, Newton, kitless, pin di torch |
| <https://www.lattepanda.com/lattepanda-alpha> | 25/12/2026 | produttore | 01 | oggi solo i5-8210Y/8200Y; coprocessore 32U4 |
| <https://learn.microsoft.com/en-us/windows/wsl/networking> | 29/12/2026 | documentazione | 09g | rete «mirrored» e multicast |
| <https://www.linuxfoundation.org/press/aousd-drives-global-3d-data-interoperability-ai-workflows-with-core-spec-milestones-and-members> | 25/12/2026 | Comunicato, letto solo in riassunto | 06 | [R] Stato del Physics Working Group AOUSD |
| <https://www.microsoft.com/en-us/research/uploads/prod/2018/09/p100-wilson.pdf> | 25/12/2026, 29/12/2026 | paper (RVL), solo dal risultato di ricerca | 01, 09g | argomento contro la depth lossy; RVL: tempo di compressione |
| <https://nvidia-isaac-ros.github.io/concepts/scene_reconstruction/nvblox/index.html> | 2026-12-25 | documentazione ufficiale | 03 | TSDF/ESDF, requisiti sugli imager |
| <https://nvidia-isaac-ros.github.io/getting_started/requirements.html> | 25/12/2026 | documentazione ufficiale | 01, 03 | requisiti di Isaac ROS, solo Lyrical; "latest": ROS 2 Lyrical, GPU Ampere+ 8 GB, driver, CUDA 13 |
| <https://nvidia-isaac-ros.github.io/releases/index.html> | 25/12/2026 | release notes ufficiali | 01 | 5.0 → Lyrical, limiti con la D455 |
| <https://nvidia-isaac-ros.github.io/repositories_and_packages/isaac_ros_nvblox/index.html> | 2026-12-25 | documentazione ufficiale | 03 | ingressi, uscite, esempi RealSense |
| <https://nvidia-isaac-ros.github.io/v/release-4.0/getting_started/index.html> | 2026-12-25 | documentazione ufficiale | 03 | 4.0: ROS 2 Jazzy, Ubuntu 24.04 |
| <https://opensource.googleblog.com/2023/06/rust-fact-vs-fiction-5-insights-from-googles-rust-journey-2022.html> | 25/12/2026 | Blog aziendale con dati | 07 | Curva di apprendimento |
| <https://openusd.org/release/api/usd_physics_page_front.html> | 25/12/2026 | Documentazione ufficiale | 06 | Classi e scopo di UsdPhysics, gradi, `kilogramsPerUnit` |
| <http://packages.ros.org/ros2/ubuntu/dists/noble/main/binary-arm64/Packages.gz> | 2026-12-25 | indice apt | 03 | binari arm64 Jazzy e loro versioni; `nav2-route` in Jazzy |
| <http://packages.ros.org/ros2/ubuntu/dists/{jammy,noble,resolute}/main/binary-{amd64,arm64}/Packages.gz> | 25/12/2026 | indice apt ufficiale | 01 | presenza dei binari per architettura; versioni di `point_cloud_transport` rilette per questa sintesi |
| <https://patents.google.com/patent/US20240053761A1/en> | 25/12/2026 | brevetto, via riassunto | 02 | punti ciechi in discesa e rimedi [R] |
| <https://pypi.org/pypi/<pkg> | 25/12/2026 | Registro ufficiale | 06 | Versioni, date, licenze, piattaforme dei wheel |
| <https://pypi.org/pypi/onnxruntime/json> | 25/12/2026 | indice ufficiale dei pacchetti | 04 | versione, data, wheel aarch64 e x86_64; allo stesso modo `openvino`, `ai-edge-litert`, `ncnn`, `executorch` |
| <https://www.raspberrypi.com/products/raspberry-pi-4-model-b/> | 25/12/2026 | produttore | 01 | CPU, USB, 5 V 3 A, produzione fino a gennaio 2034 |
| <https://raw.githubusercontent.com/ros/rosdistro/master/jazzy/distribution.yaml> | 2026-12-25 | indice ufficiale | 03, 05 | versioni Jazzy di grid_map, navigation2, octomap_mapping, STVL, rtabmap, transport plugin, rmw_zenoh; assenze (mesh_navigation, Bonxai, explore_lite, nvblox, zstd); Versioni rilasciate di BT.CPP, Nav2, SMACC2, YASMIN, FlexBE, PlanSys2, py_trees |
| <https://www.realsenseai.com/products/real-sense-depth-camera-d455/> | 25/12/2026 | pagina prodotto, via riassunto | 02 | depth ravvicinata su Jetson [R] |
| <https://www.realsenseai.com/products/stereo-depth-camera-module-d421/> | 25/12/2026 | pagina prodotto | 02 | FOV e dimensioni della D421 |
| <https://reps.openrobotics.org/rep-2000/> | 25/12/2026 | REP ufficiale | 01 | tier di piattaforme e RMW |
| <https://rerun.com/docs/reference/mcap/message-formats> | 25/12/2026 | Documentazione | 07 | JointState -> Scalars; tipi senza visualizzazione |
| <https://rerun.com/docs/reference/migration> | 25/12/2026 | Documentazione | 07 | "does not have a stable API yet"; breaking change della 0.47 |
| <https://rerun.com/docs/reference/types/archetypes/pinhole> | 25/12/2026 | Documentazione | 07 | Nessuna distorsione |
| <https://rerun.com/docs/reference/types/archetypes/video_stream> | 25/12/2026 | Documentazione | 07 | H.264/H.265, tipo unstable |
| <https://rerun.com/docs/reference/video> | 25/12/2026 | Documentazione | 07 | ffmpeg esterno, WebCodecs, lentezza su nativo |
| <https://rerun.com/docs/visualize/performance> | 25/12/2026 | Documentazione | 07 | Limiti di memoria e rallentamenti noti |
| <https://www.robotshop.com/products/feetech-12v-30kgcm-magnetic-encoding-servo-sts3215> | 25/12/2026 | negozio, via ricerca | 04 | prezzi indicativi di STS3215, LX-224HV, XL430 |
| <https://www.sidefx.com/docs/hdk/class_usd_physics_joint.html> | 25/12/2026 | Documentazione ufficiale, solo titolo | 06 | UsdPhysics presente nell'HDK |
| <https://sim2real.github.io/assets/papers/2022/jabbour.pdf> | 25/12/2026 | paper di workshop | 04 | Bittle: servo senza encoder, banda morta di 1° |
| <https://www.slamtec.com/en/C1> | 25/12/2026 | pagina prodotto | 02 | RPLIDAR C1: 12 m, 5000 campioni/s, zona cieca 0,05 m |
| <https://www.st.com/resource/en/datasheet/vl53l8cx.pdf> | 25/12/2026 | datasheet, via riassunto | 02 | 8x8, 65°, 4 m, 15 Hz [R] |
| <https://support.realsenseai.com/hc/en-us/community/posts/46791367784979> | 25/12/2026 | forum ufficiale, solo da riassunto | 01 | consumo della D455 |
| <https://threejs.org/docs/pages/WebGPURenderer.html> | 25/12/2026 | Documentazione | 07 | Ripiego su WebGL 2 |
| <https://typesafe.ai/blog/introducing-system-one-models-and-jev> | 25/12/2026 | blog del produttore | 05 | Data di lancio, fondatore, latenza 70-500 ms, condizioni delle prove, costo del demo |
| <https://typesafe.ai/blog/series-ai> | 25/12/2026 | blog del produttore | 05 | Finanziamento dichiarato |
| <https://typesafe.ai/legal/acceptable-use-policy> | 25/12/2026 | policy | 05 | Nessuna menzione di robotica; solo armi |
| <https://typesafe.ai/legal/data-processing> | 25/12/2026 | DPA | 05 | Ambito, SCC, rinvio ai subprocessor |
| <https://typesafe.ai/legal/mca> | 25/12/2026 | contratto | 05 | Nessuna clausola safety-critical, responsabilità 100 USD, beta senza garanzia |
| <https://typesafe.ai/legal/privacy-policy> | 25/12/2026 | policy | 05 | Hosting USA, SCC, rappresentante UE, niente training, nessuna conservazione dichiarata |
| <https://typesafe.ai/legal/terms> | 25/12/2026 | termini del sito | 05 | Delaware; riguarda il sito, non l'API |
| <https://typesafe.ai/pricing> | 25/12/2026 | sito del produttore | 05 | Prezzi, promozione, piano Custom |
| <https://ubuntu.com/real-time> | 25/12/2026 | produttore, solo da riassunto | 01 | kernel RT per Pi su 24.04 via Ubuntu Pro |
| <https://unitree.com/L2/> | 25/12/2026 | produttore, via riassunto | 02 | prezzo, peso, consumo [R] |
| <https://unity.com/legal/autodesk-fbx> | 25/12/2026 | Copia di terzi della licenza, letta solo in riassunto | 06 | [R] Termini dell'FBX SDK |
| <https://v2.tauri.app/reference/webview-versions/> | 25/12/2026 | Documentazione | 07 | WebKitGTK su Linux |
| <https://www.waveshare.com/st3215-servo.htm> | 25/12/2026 | pagina ufficiale del prodotto | 04 | ST3215: 30 kg·cm a 12 V, 2,7 A, 16,99-21,99 USD |
| <https://waveshare.com/wiki/DTOF_LIDAR_LD19> | 25/12/2026 | rivenditore, via riassunto | 02 | peso e consumo dell'LD19 [R] |
| <https://www2.eecs.berkeley.edu/Pubs/TechRpts/2023/EECS-2023-89.pdf> | 25/12/2026 | rapporto tecnico | 04 | LX-224HV 1,96 N·m, 2,4 kg, Pi 4B 4 GB, 25 Hz, lettura dei giunti in secondi |
| <https://www2.eecs.berkeley.edu/Pubs/TechRpts/2025/EECS-2025-150.pdf> | 25/12/2026 | tesi (rapporto tecnico) | 04 | conferma dei dati, depth 32x24, nessun link a codice |

## Fonti locali: repository, macchina del robot, misure nostre (18)

| Fonte | Consultata | Tipo | Doc. | Cosa ne è stato ricavato |
|---|---|---|---|---|
| `doc/camera-streaming.md`, `doc/docker.md`, `doc/vision.md` (questo repository) | 25/12/2026 | documentazione locale | 01 | misure sul Pi 4, encoder hardware, `shm_size` |
| `/proc/config.gz`, `apt-cache policy`, `tailscale version` su questo Pi | 25/12/2026 | misura locale, sola lettura | 01 | niente HID sensor hub; kernel RT disponibile; Tailscale 1.106.6 |
| `docs/research/scratch/README.md` | 25/12/2026 | misura nostra | 01 | latenza di inferenza ONNX Runtime sul Pi 4 |
| `doc/vision.md` (repository) | 25/12/2026 | misure del repository, del 24/12/2026 | 02 | frequenze, carico del nodo camera, difetti dell'IMU in 22 avvii, versioni installate, corse con tracking su Pi 5 |
| `/boot/config-6.12.119+rpt-rpi-v8` (file locale) | 25/12/2026 | file locale | 02 | configurazione del kernel in esecuzione |
| scratch/README.md | 25/12/2026 | misura e calcolo nostri | 04 | latenza di inferenza sul Pi 4; stima dei gradini |
| scratch/notes/D1-locomozione-stato-arte.md | 25/12/2026 | note di ricerca | 04 | D1, D2, D7, D8 |
| scratch/notes/D2-addestramento-deploy.md | 25/12/2026 | note di ricerca | 04 | D3, D4, D5, D6 |
| doc/servos.md | 25/12/2026 | documentazione del repository | 04 | dati pubblicati dell'HXT12K, strato servo attuale, misure contro schede simulate |
| doc/gait.md | 25/12/2026 | documentazione del repository | 04 | andature, garanzie, velocità dei giunti richieste |
| `src/hexapod_description/urdf/Hexapod.urdf` (repository) | 25/12/2026 | Codice | 06 | 26 link, 25 giunti, 7 floating, limiti, 19 collisioni, origine Phobos 1.0.1 |
| `src/hexapod_description/meshes/dae/*.dae` (repository) | 25/12/2026 | Dati | 06 | 15 mesh, dimensioni, Blender 2.79.0, `Z_UP`, metri |
| `src/hexapod_description/test/test_urdf.py` (repository) | 25/12/2026 | Codice | 06 | Test esistenti, `test_every_mesh_exists` |
| `doc/simulation.md` (repository) | 25/12/2026 | Documentazione | 06 | Divario dei nomi; frase sulle collisioni in contrasto con l'URDF |
| `tools/maya/README.md` (repository) | 25/12/2026 | Documentazione | 06 | Bridge ZeroMQ, porte, `rig_mapping.json` vuoto, `pyzmq` in `mayapy` |
| `CLAUDE.md` (repository) | 25/12/2026 | Documentazione | 06 | Topic esistenti, nomi dei motori, A/B/C non registrato |
| Help di Arise Rigging System, pagina "Rig Export" (Freshdesk; URL non registrato nelle note) | 25/12/2026 | Documentazione del prodotto, letta solo in riassunto | 06 | [R] Export FBX e azioni personalizzate da 1.13.00 |
| `doc/camera-streaming.md` (repository del progetto) | 25/12/2026 | Repository del progetto | 07 | Catena video, porte, heatmap depth, nomi dei topic `/d455/...` |
