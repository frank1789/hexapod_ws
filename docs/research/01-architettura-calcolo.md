# Area A — Architettura di calcolo

Sintesi delle note `scratch/notes/A1-computer-bordo.md` e
`scratch/notes/A2-rete-container-distro.md`, fonti consultate il 25 dicembre 2026. Legenda: **[V]**
verificato sulla fonte primaria, **[R]** riportato da terzi e non confermato, **[S]** stima. Le
pagine NVIDIA e arXiv sono state lette attraverso uno strumento che riassume: i valori sono [V]
sulla pagina, ma ogni citazione letterale va ricontrollata a mano prima di riusarla.

## Conclusione

Il Raspberry Pi 4 resta a bordo: regge camera, andatura, servo, detection a 5 Hz e una policy a
50 Hz (misura nostra), non SLAM e mappa di elevazione insieme [S]. I LattePanda non vanno comprati;
serve invece un microcontrollore per watchdog, contatti, corrente e IMU. I calcoli pesanti vanno su
una GPU remota via `rmw_zenoh_cpp` in TCP, **ROS 2 Jazzy** ai due capi; dal remoto arrivano piani
con scadenza, e se la rete cade il robot finisce il passo e tiene la posa. Il carico reale su
questi computer e `rmw_zenoh` con immagini su Wi-Fi non hanno misure pubblicate: vanno misurati qui.

## Candidati considerati

### A1. Computer di bordo

Il confronto usa **PassMark CPU Mark**, un benchmark sintetico e indipendente letto su
cpubenchmark.net: non misura il carico robotico. I punteggi Geekbench 6 trovati erano incoerenti
tra le fonti (N4100: 816 contro 1034 multi-core) o assenti, e non sono riportati.

| Scheda | CPU | PassMark single / multi | Stato e prezzo | Alimentazione | Esito |
|---|---|---|---|---|---|
| Raspberry Pi 4 8 GB | BCM2711, 4x Cortex-A72 1,8 GHz | 607 / 852 [V, 7 campioni] | in produzione almeno fino a gennaio 2034 [V]; 115 o 165 USD, fonti discordi [R] | 5 V, minimo 3 A [V] | già a bordo: resta come controllo |
| LattePanda Alpha (m3-8100Y) | 2c/4t, 5 W | 1596 / 2750 [V, 371 campioni] | ritirato da un rivenditore [R]; nessun avviso EOL ufficiale trovato | PD 15 V/3 A, oppure 11-15 V DC, oppure LiPo 2S 7,4-8,2 V [V] | solo se già posseduto |
| LattePanda Alpha (m3-7Y30) | 2c/4t, 4,5 W | 1349 / 2481 [V] | prima serie, fuori catalogo [S] | come sopra [S] | solo se già posseduto |
| LattePanda 2 Alpha (i5-8200Y) | 2c/4t, 5 W | 1309 / 2224 [V, 80 campioni] | in vendita, 305 USD [V] | come sopra [V] | scartato: costa di più e rende meno di un N100 |
| LattePanda Delta v1 (N4100) | 4c/4t, 6 W | 1002 / 2456 [V] | pagina di documentazione rimossa (404) [V]; stato non confermato | non verificato | solo se già posseduto |
| LattePanda 3 Delta (N5105) | 4c/4t, 10 W | 1490 / 3982 [V] | in vendita, 369 USD [V] | 12 V DC (PH2.0 4 pin) o PD 15 V [V] | scartato come acquisto: prezzo |
| Raspberry Pi 5 8/16 GB | BCM2712, 4x Cortex-A76 | 1464 / 3284 [R, snapshot discordi: anche 4389] | 16 GB a 385 USD dopo il rincaro di novembre [R] | 5 V 5 A | riserva economica su ARM; stesso rischio IMU |
| N100 / N150 (LattePanda Mu, Radxa X4, mini PC) | 4c/4t, 6 W | 1879 / 5304 [V, N100] | Radxa X4 a 266 USD [R]; Mu disponibile da Mouser [R] | 12 V tipico | miglior x86 senza GPU |
| LattePanda Sigma | Core i5 serie P | non cercato | non cercato | 12-20 V, decine di W [S] | scartato: consumo e peso eccessivi per questo robot [S] |
| Jetson Orin Nano Super | 6x Cortex-A78AE + GPU CUDA | non cercato | 249 USD [R] | 7-25 W [R] | promosso: unico con GPU a bordo |
| Orange Pi 5 (RK3588) | 4x A76 + 4x A55 | non cercato | non cercato | 5 V 4 A [S] | scartato: kernel del produttore, nessun vantaggio per RealSense [S] |

### A2. Basso livello

| Opzione | Manutenzione | Licenza | Requisiti | Esito |
|---|---|---|---|---|
| PCA9685 via I2C dal computer | nel repository | MIT | nessuno | base attuale; manca il watchdog |
| PCA9685 + pin OE pilotato da un watchdog esterno | n/d | n/d | un MCU qualsiasi o un supervisore hardware | primo passo consigliato [S] |
| MCU con protocollo seriale proprio (Teensy 4.1, Pico, STM32, ESP32) | propria | propria | USB CDC o UART | raccomandato |
| micro-ROS, `micro_ros_setup` | push 15/12/2026, release 6.1.0 dell'11/08/2026 [V] | Apache-2.0 | Humble, Jazzy, Lyrical, Rolling; Kilted EOL [V] | riserva |
| micro-ROS, `micro_ros_arduino` | push 28/01/2026, ramo predefinito `kilted`, nessun ramo `lyrical` [V] | Apache-2.0 | Teensy 4.1/3.x, ESP32, Portenta, Nano RP2040; Teensy 4.0 "not tested" [V] | rischio di abbandono |
| micro-ROS, `micro_ros_espidf_component` | push 09/11/2026 [V] | Apache-2.0 | ESP-IDF | la via più viva per ESP32 |
| micro-ROS, `micro_ros_raspberrypi_pico_sdk` | push 28/01/2026, ramo `kilted` [V] | Apache-2.0 | Pico SDK | fermo come Arduino |
| micro-ROS, `micro_ros_platformio` | push 17/09/2025 [V] | Apache-2.0 | PlatformIO | fermo da 15 mesi |
| ATmega32U4 a bordo del LattePanda | n/d | n/d | 8 bit, non tra le schede micro-ROS [V] | solo watchdog e I/O |
| Secondo SBC per la percezione | n/d | n/d | peso, energia, rete interna | rimandato |
| PREEMPT_RT | `linux-image-rpi-v8-rt` 6.12.119 nel repository di Raspberry Pi OS [V]; `bcm2711_rt_defconfig` in raspberrypi/linux [V] | GPL-2.0 | riavvio con altro kernel | non necessario ora |
| ros2_control | push 25/12/2026 [V] | Apache-2.0 | controller manager | quando la simulazione lo richiede (area D) |

### A3. Riferimenti per il comportamento a rete caduta

Non ci sono prodotti da scegliere: i candidati sono i meccanismi già presenti nel repository e il
modello di Boston Dynamics Spot, entrambi descritti nell'analisi.

### A4. Middleware e trasporti

Il middleware (RMW) è lo strato che porta i messaggi ROS 2 tra processi e macchine; DDS è quello
storico, Zenoh il più recente.

| Candidato | Manutenzione (25/12/2026) | Licenza | Requisiti / discovery | Maturità | Esito |
|---|---|---|---|---|---|
| `rmw_zenoh_cpp` | push 23/12/2026; Jazzy 0.2.13, Lyrical 0.10.10; Zenoh 1.10.1 + fix [V] | Apache-2.0 | router `rmw_zenohd`, TCP 7447, multicast spento di default [V] | Tier 1 in Kilted e Lyrical; in Jazzy binario apt, fuori dalla tabella dei tier [V] | raccomandato |
| `zenoh-bridge-ros2dds` | release 1.10.2 del 28/10/2026 [V] | EPL-2.0 / Apache-2.0 [R] | un bridge per host, DDS resta locale; provato con Cyclone | stabile, binari e immagini Docker amd64/arm64 | riserva |
| Cyclone DDS + peer unicast | release 11.1.1 del 15/12/2026; Jazzy `rmw_cyclonedds_cpp` 2.2.4 [V] | EPL-2.0 [R] | `ROS_STATIC_PEERS` o `CYCLONEDDS_URI` | Tier 1 | scartato per il Wi-Fi: dati su UDP con frammentazione, nessuna misura favorevole con immagini |
| Fast DDS + Discovery Server | release v3.6.3 del 25/11/2026; default di Jazzy e Lyrical [V] | Apache-2.0 | un server di discovery; dati UDP, oppure TCP con `LARGE_DATA` | Tier 1, default | scartato come prima scelta: più configurazione, stessa fragilità sui messaggi grandi |
| `zenoh_bridge_dds` (vecchio) | in rosdistro solo per Humble (0.5.0) [V] | — | — | sostituito da ros2dds | scartato |
| ZeroMQ dedicato (già nel repository per Maya) | — | — | TCP unicast | funziona | resta per Maya; per i sensori reinventerebbe `image_transport` |

Trasporti per le immagini (`image_transport` è il meccanismo ROS che pubblica la stessa immagine
in più codifiche). Versioni apt, amd64 e arm64, per Humble / Jazzy / Lyrical [V]:
`compressed_image_transport` e `compressed_depth_image_transport` 2.5.5 / 4.0.7 / 6.2.6;
`zstd_image_transport` assente / 4.0.7 / 6.2.6; `ffmpeg_image_transport` 3.0.5 / 3.0.6 / 3.0.5;
`foxglove_compressed_video_transport` 3.0.3-3.0.4.

| Trasporto | Cosa porta | Lossless? | Note verificate |
|---|---|---|---|
| `compressed` | colore, IR 8 bit | JPEG no, PNG sì | parametri `format` (jpeg, png, tiff), `jpeg_quality`, `png_level` [V] |
| `compressedDepth` | depth 16UC1 / 32FC1 | sì | `format`: `png` o `rvl`; `png_level`; `depth_max` e `depth_quantization` valgono per 32FC1 [V] |
| `zstd` | qualsiasi immagine | sì | `zstd_level` 0-9 [V]; non in Humble |
| `ffmpeg` | colore, IR | no | H.264/H.265 via libav; encoder `libx264`, `h264_vaapi`, `h264_nvenc`, `hevc_nvenc` citati nel README; `bit_rate` di default 8 242 880 bit/s [V] |
| `foxglove` | colore, IR | no | stesso motore, messaggio `foxglove_msgs/CompressedVideo`, leggibile da Foxglove [V] |
| `point_cloud_transport` | PointCloud2 | draco no, zlib/zstd sì | binari presenti [V] |

### A5. Stack del container GPU

| Stack | Versione e data | Licenza | Requisiti dichiarati | ROS 2 |
|---|---|---|---|---|
| NVIDIA Container Toolkit | v1.20.3, 14/12/2026 [V] | Apache-2.0 | driver NVIDIA sull'host; Docker, containerd, CRI-O o Podman | — |
| Isaac ROS | 5.2.0, 18/12/2026 [V] | Apache-2.0 il codice, binari NVIDIA [R] | x86_64 Ubuntu 24.04, GPU Ampere o superiore con 8 GB, driver 595+ (altrove nella stessa pagina 580+), CUDA 13.2+ (altrove 13.0+), 32 GB di disco; Jetson Orin/Thor con JetPack 7.2.1 [V] | solo Lyrical [V] |
| Isaac Sim | 6.3.0, 18/12/2026 [V] | proprietaria NVIDIA + parti open [R] | minimo RTX 4080 16 GB, 32 GB RAM, 50 GB SSD; driver Linux 595.58.03, Windows 595.97; Ubuntu 24.04/26.04 o Windows 11; GPU senza RT core non supportate [V] | non letto |
| Isaac Lab | 3.1.0, 19/12/2026 [V] | BSD-3 [R] | Python 3.12, torch 2.11.0 + CUDA 13.0, GPU Turing o superiore; Ubuntu 22.04+, Windows 11; gira senza Isaac Sim (Newton) [V] | — |
| MuJoCo + MJX | 4.2.x, 16/12/2026 [V] | Apache-2.0 | Python ≥ 3.11, `jax`/`jaxlib`; extra `warp-lang==1.20.0` [V] | — |
| MuJoCo Warp (MJWarp) | v4.2.0, 16/12/2026 [V] | Apache-2.0 | `warp-lang>=1.20`; GPU NVIDIA per la velocità, CPU per il debug [V] | — |
| NVIDIA Warp | v1.20.1, 12/12/2026 [V] | Apache-2.0 [R] | wheel con CUDA Toolkit 13.4, driver R580+, GPU Turing (`sm_75`)+; wheel `+cu12` a parte [V] | — |
| Newton | v1.9.0, 10/12/2026 [V] | Apache-2.0 | via Warp | — |
| PyTorch | v2.16.0, 17/12/2026 [V, solo versione] | BSD-3 [R] | versioni CUDA dei wheel non rilette | — |
| JAX | 0.12.2, 21/12/2026 [V, solo versione] | Apache-2.0 [R] | — | — |
| `elevation_mapping_cupy` | v2.2.0, 20/07/2026, ramo `ros2` [V] | MIT | CuPy + CUDA; la documentazione d'installazione cita ancora CUDA 10.2-11.6, quindi è vecchia [V] | Jazzy, da sorgente [V] |

Per Newton, PyTorch e JAX le note riportano versione e data ma non l'URL consultato: non compaiono
nella tabella delle fonti.

### A6. Distro ROS 2

| Distro | Rilascio | EOL | Stato in rosdistro | Ubuntu Tier 1 | Esito |
|---|---|---|---|---|---|
| Humble Hawksbill | 23/05/2022 | maggio 2027 | active | 22.04 | scartata: fine vita vicina |
| Jazzy Jalisco | 23/05/2024 | maggio 2029 | active | 24.04 | **scelta oggi** |
| Kilted Kaiju | 23/05/2025 | 30/11/2026 | end-of-life | 24.04 | scartata: EOL |
| Lyrical Luth | 22/05/2026 | maggio 2031 | active | 26.04; 24.04 è Tier 3 (solo da sorgente), fino al 01/06/2029 | prossima tappa: build di prova |
| Rolling Ridley | continuo | — | rolling | 26.04 | scartata: senza Nav2 né grid_map |
| Makoa Mata-mata | maggio 2027 | dicembre 2028 | futura, non LTS | da definire | non valutabile |

Tutte le righe sono [V] (`Releases.rst` di `ros2/ros2_documentation`, `index-v4.yaml` di rosdistro).

## Analisi

### A1. Pi 4 contro LattePanda Alpha contro Delta, con la D455

**Non esiste una misura pubblicata** di "driver RealSense + VIO + mappa di elevazione" su
Cortex-A72, Gemini Lake, Jasper Lake o Amber Lake Y. (VIO, odometria visuale-inerziale: stima il
moto da camera e IMU. Mappa di elevazione: griglia 2.5D con l'altezza del terreno in ogni cella.)
Quello che segue poggia su benchmark sintetici, su misure di VIO fatte su dataset e non su una
RealSense, e sulle misure già fatte su questo Pi.

**Raspberry Pi 4.** Misurato qui: colore 640x480 a 30 Hz, depth 848x480 a 29,8 Hz, nodo camera al
39-61 % di un core; una detection a 5 Hz ne costa altri 0,8 (`doc/vision.md`). Restano circa 2,5
core per andatura, IK, servo e bridge [S]. HybVIO dichiara il tempo reale su un Pi 4 in un solo
thread con impostazioni "fast" su EuRoC a 20 FPS [V, paper; i millisecondi non sono stati
estratti]; un altro lavoro riporta S-MSCKF al 72-97 % e VINS-Mono al 116 % di CPU su Pi 4B [R].
Una VIO leggera da sola ci sta, ma non insieme a driver, mappa di elevazione e pianificazione [S].

L'inferenza della policy (la rete neurale che decide gli angoli dei giunti a ogni ciclo) non è il
problema. **Misura nostra** del 25/12/2026 sul Pi 4 del robot, ONNX Runtime 1.32.0, stack acceso
(circa 54 % di un core occupato), pesi casuali, una sola esecuzione:

| Modello | Thread | Mediana | 99 % | 99,9 % | Massimo |
|---|---:|---:|---:|---:|---:|
| MLP 60 → 256×3 → 18 | 1 | 0,41 ms | 1,29 ms | 2,43 ms | 8,36 ms |
| MLP 60 → 512×3 → 18 | 1 | 1,21 ms | 3,15 ms | 6,58 ms | 14,46 ms |
| CNN depth 58×87 → 128 | 1 | 2,66 ms | 4,76 ms | 5,42 ms | 10,69 ms |
| MLP 60 → 256×3 → 18 | 2 | 0,41 ms | 1,49 ms | 4,88 ms | 9,95 ms |
| MLP 60 → 512×3 → 18 | 2 | 1,38 ms | 5,61 ms | 10,86 ms | 22,72 ms |
| CNN depth 58×87 → 128 | 2 | 2,60 ms | 6,57 ms | 10,24 ms | 13,18 ms |

A 50 Hz il periodo è 20 ms: su un thread, MLP da 256 e CNN insieme stanno sotto i 7 ms al 99 %.
Due thread peggiorano le code. I massimi tra 8 e 23 ms sono il jitter di un kernel non real-time:
ogni tanto un ciclo salta, e il controllo deve tollerarlo. La misura non dice nulla sul costo di
preparare l'osservazione né su un LattePanda. Dettaglio e comandi in
[scratch/README.md](scratch/README.md).

**L'IMU della D455 sul Pi.** Il kernel di Raspberry Pi OS 6.12.119 su questo Pi non ha
`CONFIG_HID_SENSOR_HUB` [V, `/proc/config.gz`]. Con il backend RSUSB l'IMU arriva a 200 Hz ma in
22 avvii ha dato accelerometro a valore doppio 3 volte e pause di 2 s 4 volte, causa ignota.
Passare a Ubuntu 24.04 sul Pi non è una soluzione dimostrata: nell'issue 14712 un utente con Pi 5,
Ubuntu 24.04 e Jazzy non vede l'IMU della D435i, e il supporto RealSense risponde che la
piattaforma non è supportata ufficialmente [V].

**LattePanda Alpha m3-8100Y.** 2,6 volte il Pi 4 in single-thread e 3,2 in multi-thread [V]. Ha
due core fisici: driver, VIO, mappa e pianificazione se li contendono [S]. È un processore da 5 W
e sotto carico continuo rende meno del picco [S, da verificare]. OpenVINO elenca i Core dalla 6ª
alla 14ª generazione e le GPU "HD, UHD" su Ubuntu 24.04 [V]; i Core m non sono citati per nome,
quindi che rientrino è [S]. Accetta 11-15 V DC o una LiPo 2S [V]. All'avvio circa 10 W, a regime
circa 5 W "con carico limitato" [V]. Peso non pubblicato. La pagina prodotto oggi elenca solo
i5-8210Y/8200Y [V]: la variante m3 non compare più.

**LattePanda Delta.** Il v1 (N4100) ha quattro core veri ma lenti: 1,65 volte il Pi 4 in
single-thread [V], il più debole dei tre x86 dove conta per il front-end di una VIO [S]. Il 3
Delta (N5105) è 2,5 volte in single e 4,7 in multi [V], il migliore dei tre richiesti. OpenVINO
non elenca i Celeron: cita "Atom with SSE4.2" e alcuni Pentium N [V]. Peso e consumo del 3 Delta
non sono pubblicati.

**Cosa cambia davvero.** I tre richiesti sono classe Pi 5 e nessuno ha una GPU utile per la mappa
di elevazione su GPU o per una VIO accelerata. Il guadagno reale di un LattePanda già posseduto è
l'architettura x86: pacchetti librealsense ufficiali (Ubuntu 20/22/24/26, DKMS per kernel 5.15,
5.19 e 6.5 [V]), OpenVINO, kernel generico Ubuntu. Che su x86 l'IMU via HID funzioni **non è
verificato**: la configurazione del kernel generico non è stata letta (403 dal server). Un lavoro
del 2025 su un quadrupede "a risorse limitate" usa comunque un Jetson Orin Nano più un NUC i7 per
VIO e mappa di elevazione [R]: è la classe che la letteratura considera minima.

### A2. Due computer, o un microcontrollore

I PCA9685 generano l'impulso in hardware: il jitter di Linux non deforma il PWM, sposta solo
l'istante in cui arriva un angolo nuovo, e su un periodo di 20 ms pochi millisecondi non contano
[S]. PREEMPT_RT (il kernel Linux con latenze garantite) non serve quindi per servo hobbistici. Il
collo di bottiglia è lo strato che oggi scrive un motore per tick, 900 ms per un giro dei 18: va
riscritto come una transazione I2C per scheda a 50 Hz prima di ogni discorso sul jitter.

Il microcontrollore serve per ciò che manca. **Watchdog**: oggi, se il Pi si blocca, i PCA9685
ripetono l'ultimo impulso e il robot resta in posa; è un caso favorevole, ma nessuno può più
spegnere i servo né reagire a un surriscaldamento. Un MCU che riceve un battito dal nodo servo e,
se manca, porta il robot in una posa nota o toglie l'abilitazione chiude il buco [S]. **Contatti
dei piedi**: sono il primo feedback possibile, dato che i servo non ne danno. **Corrente e
tensione** di batteria. **IMU dedicato** (per esempio una BNO085) per l'assetto del corpo; non
risolve la VIO, che vuole l'IMU sincronizzato con la camera [S].

**Protocollo proprio prima di micro-ROS.** Diciotto angoli a 50 Hz e una dozzina di letture sono
un pacchetto fisso: una trama binaria con CRC si prova senza hardware, come chiede il repository,
e non lega il firmware a una distro. micro-ROS (ROS 2 ridotto per microcontrollori) aggiunge un
agente e rami per distro che su Arduino e Pico non seguono Lyrical [V]. I trasporti micro-ROS
(seriale, UDP) non sono stati riletti: [R].

**ATmega32U4 del LattePanda.** Presente su Alpha e 3 Delta [V]. Ha 2,5 kB di RAM e la libreria
Servo di Arduino vi gestisce al più 12 servo [S, a memoria]. Non genera 18 PWM, ma può pilotare i
due PCA9685 come master I2C, leggere sei contatti e fare da watchdog [S].

**Due computer.** Ha senso solo come percorso di migrazione: il Pi 4 resta cablato ai PCA9685 come
computer di controllo, un x86 o un Jetson si aggiunge per la percezione [S]. **ros2_control**
darebbe controller standard e gli stessi controller in simulazione; senza feedback l'interfaccia
di stato ripete il comando [S]. `rosblox/pca9685_ros2_control` esiste ma è senza licenza e fermo
da maggio 2025 [V]: si legge, non si copia. La decisione è dell'area D
([04-locomozione.md](04-locomozione.md)).

### Budget energetico

Tutto [S] e parametrico: **la corrente dei servo non è misurata**. I valori per servo sono ipotesi
per analogia con servo di taglia standard a ingranaggi metallici, non dati dell'HXT12K.

| Voce | Formula o fonte | Basso | Alto |
|---|---|---|---|
| Computer: Pi 4 | alimentatore ufficiale 15 W [V] | 4 W [S] | 8 W [S] |
| Computer: LattePanda Alpha | 5 W a regime, 10 W all'avvio [V] | 5 W | 15 W [S] |
| Computer: 3 Delta | TDP 10 W [V] | 6 W [S] | 15 W [S] |
| Computer: Jetson Orin Nano Super | 7-25 W [R] | 7 W | 25 W |
| D455 | 5 V, massimo 700 mA [R] | 1,5 W [S] | 3,5 W |
| 18 servo fermi in piedi | 18 x 5 V x (0,15-0,4 A) | 13,5 W | 36 W |
| 18 servo in cammino | 18 x 5 V x (0,3-0,7 A) | 27 W | 63 W |
| Picco, 9 servo in stallo | 9 x (1,5-2,5 A) | 13,5 A | 22,5 A |

Con il Pi 4 il totale in cammino sta tra circa 33 e 75 W. Ne seguono: un BEC (il regolatore che
abbassa la tensione di batteria) per i servo da almeno 20 A continui a 5-6 V, con margine fino a
40 A di picco, separato da quello del computer; una linea propria per il computer, 5 V 5 A per un
Pi o 12 V 3 A regolati per un LattePanda. L'Alpha accetta 11-15 V [V], ma una LiPo 3S scarica
scende sotto 11 V e una 4S carica supera 15 V: serve comunque un regolatore. Una 3S da 5000 mAh
sono circa 55 Wh; a 50 W medi e con l'80 % utilizzabile danno circa 50 minuti.

### A3. Cosa resta a bordo, e cosa succede quando la rete cade

**A bordo, sempre**: driver dei servo e `MotionHold`, andatura e IK, policy a 50 Hz, supervisore
di sicurezza, assetto, contatti, driver della camera, `MotionGate`. **In remoto**: SLAM, mappa di
elevazione su GPU, pianificazione globale, detection pesante, splat. La regola che separa i due
lati: dal remoto arrivano **piani con scadenza**, mai setpoint dei giunti in streaming. Un piano
già validato si può finire senza rete; un flusso di setpoint no. Nessun anello di controllo dei
servo attraversa il Wi-Fi.

Un esapode è staticamente stabile: fermo in posa con i servo alimentati e almeno tre piedi a
terra non cade. **Togliere il PWM non è uno stato sicuro**: i servo cedono, e sulle scale il robot
cade. Quindi: finire il passo, mettere sei piedi a terra, tenere.

Meccanismi già nel repository [V]:

| Meccanismo | Valore | Effetto |
|---|---|---|
| `motion_enabled` dal bridge | ripetuto ogni 100 ms | consenso al movimento |
| `MotionHold` nel nodo servo | 300 ms di silenzio | il robot tiene la posa |
| `stream_timeout_ms` del bridge | 500 ms | `MotionGate` si chiude |
| `joypad_timeout_ms` dell'andatura | 500 ms | i piedi scendono a terra |
| Riarmo | manuale | niente riparte da solo |

Riferimento esterno, Boston Dynamics Spot: il servizio E-Stop ha tre livelli, tra cui
`SETTLE_THEN_CUT` (fermarsi, sedersi, poi togliere potenza) e `CUT` (taglio immediato) [V]. Il
servizio Keepalive scala le azioni nel tempo: nell'esempio della documentazione un evento a 10 s,
ritorno automatico a 15 s, motori senza potenza a 25 s, spegnimento a 60 s [V]. La 5.2.0 aggiunge
`HaltRobot`, che ferma e mantiene la posizione, e avverte che lo spegnimento immediato può
danneggiare il robot se non è già seduto [V]. Che Spot sulle scale scenda dalla rampa prima di
sedersi è [R]: letto in un fork delle note di rilascio, non ritrovato nella pagina ufficiale. I
tempi di 3 s e 9 s citati da terzi sono discordi e non sono usati.

**Comportamento proposto.** Tutto [S]: stati e struttura sono la proposta, i tempi vanno tarati al
banco.

| Stato | Condizione | Azione |
|---|---|---|
| NOMINALE | battito remoto più recente di 300 ms | esegue i piani |
| DEGRADATO | battito tra 300 ms e 1 s, o latenza oltre soglia | velocità ridotta; finisce il tratto già validato; non inizia una rampa né una manovra nuova |
| RETE PERSA | oltre 1 s | finisce il passo in corso fino a sei piedi a terra, poi tiene la posa |
| ATTESA in piano | 30 s in RETE PERSA | abbassa il corpo a terra; dopo 120 s toglie il PWM |
| ATTESA su scala | 30 s in RETE PERSA | **non** toglie il PWM; se il piano locale fino al pianerottolo è ancora valido e i sensori di bordo sono sani lo completa, altrimenti tiene la posa più larga e segnala |
| GUASTO | servo non pronto, batteria critica, MCU muto | tiene la posa; in piano si abbassa |
| Rientro | rete tornata | resta fermo finché una persona riarma |

Gli strati sono quattro, ciascuno indipendente da quello sopra: watchdog hardware sul flusso PWM,
`MotionHold` nel nodo servo, supervisore di bordo, battito remoto. Il battito porta un numero di
sequenza ed è misurato come andata e ritorno, così non dipende da orologi sincronizzati [S]. Le
QoS `deadline` e `liveliness` di ROS 2 (scadenze dichiarate su un topic) sono il meccanismo nativo
per i battiti, ma non sono state rilette: [R].

Tre presupposti non dimostrati. "Finire il passo" richiede che l'andatura garantisca la stabilità
statica a ogni istante, anche sul gradino. "Sapere di essere su una scala" richiede percezione di
bordo o un'etichetta nel piano. La tenuta su un gradino carica i servo in modo continuo: la
corrente di stallo dell'HXT12K è sconosciuta, quindi il tempo massimo di tenuta **non è
stimabile** senza misura.

### A4. `rmw_zenoh` contro DDS su Wi-Fi; codec per RGB + depth

**Stato di `rmw_zenoh`.** Versioni rilasciate: Humble 0.1.11, Jazzy 0.2.13, Kilted 0.6.10, Lyrical
0.10.10 (apt: 0.10.9), Rolling 0.14.3; binari apt per amd64 e arm64 [V]. È Tier 1 in Kilted e
Lyrical; la tabella di REP 2000 per Jazzy non elenca Zenoh, quindi su Jazzy è un binario
mantenuto senza tier dichiarato [V]. Il default di Lyrical resta Fast DDS [V]. I rami `jazzy` e
`lyrical` vendorizzano lo stesso commit di Zenoh ("zenoh-c 1.10.1 plus few fixes") [V]. Non esiste
una 1.0: la issue #845 che la chiede è aperta senza risposta [V].

Il motivo della scelta è la discovery (come i nodi si trovano). Con Zenoh le sessioni cercano un
router, lo scouting multicast è spento di default [V], e il nodo remoto si collega come client:
`ZENOH_CONFIG_OVERRIDE='mode="client";connect/endpoints=["tcp/<robot>:7447"]'` [V]. La connessione
parte dall'host GPU verso il robot: è la forma che attraversa senza configurazione il NAT di WSL2
e di Docker [S]. `ROS_AUTOMATIC_DISCOVERY_RANGE` e `ROS_STATIC_PEERS` non sono supportate [V], e
`rmw_zenoh` non è interoperabile con `zenoh-bridge-ros2dds`: sono strade alternative [V]. La
shared memory è opzionale, 48 MiB per nodo [V]; il container del robot ha `shm_size: 256m` [V],
insufficiente oltre 5 processi con SHM attiva [S].

**Controindicazioni, lette nelle issue aperte** [V]: #672, `PointCloud2` non ricevuti da un client
remoto, confermato su Wi-Fi ad aprile 2026 con nuvole da 20-30 Mbit/s e risolto solo cambiando la
configurazione del trasporto; #977, con la shared memory attiva un PC remoto riceve solo i topic
piccoli; #1126 (10/12/2026), il router smette di inoltrare sotto carico su Jazzy 0.2.13, con
correzione a monte (`eclipse-zenoh/zenoh#1876`) non ancora vendorizzata; #1120 (02/12/2026),
messaggi persi in silenzio con più publisher dello stesso topic in un processo; #912, latenze
intermittenti oltre 1 s; #764, CPU del subscriber più alta di Cyclone con immagini 640x480;
#1075/#1076, incompatibilità tra versioni diverse di `rmw_zenoh`.

**DDS.** Il README di `rtabmap_ros` misura, sullo stesso host e non su Wi-Fi: con Fast DDS in best
effort la RGB-D odometry su D435i a 30 Hz scende a 17,5 Hz; con `qos:=1` sale a 26 Hz, con
`FASTDDS_BUILTIN_TRANSPORTS=LARGE_DATA` a 27 Hz, e `LARGE_DATA` tra computer usa TCP e va messo su
tutti gli host o su nessuno [V]. Il DDS di default non è adatto alle immagini senza taratura.

**Benchmark indipendenti.** Zhang et al. (arXiv 2309.07496 v4), Wi-Fi, 10 Hz, QoS reliable:
latenza media a 1 kB Cyclone 51,4 ms contro Zenoh 12,6-14,8 ms; a 256 kB Cyclone 1574 ms contro
Zenoh 2324-3022 ms [V, via riassunto]. Limiti: Ubuntu 20.04, bridge DDS↔Zenoh e non `rmw_zenoh`,
standard Wi-Fi non dichiarato, nessuna immagine, nessuna prova con perdita di pacchetti. A 256 kB
x 10 Hz tutti superano il secondo: quella rete era satura, e "Zenoh è meglio su Wi-Fi" non si
estende alle immagini [S]. Chovet et al. (arXiv 2407.03091), rete mesh: Zenoh con ritardo e CPU
minori di Fast DDS e Cyclone [V, solo abstract]. arXiv 2505.02734: Fast DDS di default non
consegna messaggi da 4 MB [R]. **Non trovato**: `rmw_zenoh` 2026 contro DDS con immagini, perdita
di pacchetti e roaming su Wi-Fi. La domanda resta irrisolta per mancanza di fonti.

**Codec.** Depth a 16 bit dentro H.264/H.265: no. Il README di `ffmpeg_encoder_decoder` documenta
un solo caso a canale singolo, a 8 bit, e nessun percorso per `16UC1` [V]. I codec video sbavano
le discontinuità di profondità, e un bordo sbavato diventa una superficie inesistente nella mappa
[R]. Per la mappa su cui si appoggiano le zampe: depth solo lossless. Attenzione:
`realsense2_camera` compilato con `USE_LIFECYCLE_NODE=ON` disabilita `image_transport` [V]; va
controllato come è compilato il nodo del robot.

Banda, tutto [S]: aritmetica per il raw, ordini di grandezza per i compressi.

| Flusso | Byte per frame | 15 Hz | 30 Hz |
|---|---|---|---|
| Colore 640x480 `rgb8` raw | 921 600 | 111 Mbit/s | 221 Mbit/s |
| Colore 848x480 `rgb8` raw | 1 221 120 | 147 Mbit/s | 293 Mbit/s |
| Depth 848x480 `16UC1` raw | 814 080 | 98 Mbit/s | 195 Mbit/s |
| Depth 640x480 `16UC1` raw | 614 400 | 74 Mbit/s | 147 Mbit/s |
| Un infrarosso 848x480 `mono8` raw | 407 040 | 49 Mbit/s | 98 Mbit/s |
| Colore 640x480 JPEG q80 | 40-80 kB | 5-10 Mbit/s | 10-19 Mbit/s |
| Colore 848x480 JPEG q80 | 55-105 kB | 7-13 Mbit/s | 13-25 Mbit/s |
| Depth 848x480 PNG livello 1 | 100-200 kB | 12-24 Mbit/s | 24-48 Mbit/s |
| Depth 848x480 RVL | 150-250 kB | 18-30 Mbit/s | 36-60 Mbit/s |
| Un infrarosso 848x480 JPEG q80 | 25-50 kB | 3-6 Mbit/s | 6-12 Mbit/s |
| Colore 640x480 H.264 | — | 1-2 Mbit/s | 2 Mbit/s (valore già configurato [V]) |

Due misure reali del repository danno la scala: 4 s di colore H.264 sono 141 kB (0,28 Mbit/s), 4 s
di heatmap della depth 1,6 MB (3,2 Mbit/s) [V]. Una SLAM remota con colore JPEG e depth RVL a
15 Hz chiede 25-40 Mbit/s sostenuti [S]: fattibile su 5 GHz 802.11ac vicino all'access point, al
limite su 2,4 GHz 802.11n.

Costo CPU sul Pi 4, misure del repository [V]: un flusso 640x480 costa `libx264` 37 % di un core
più 20 % per il nodo Python che lo alimenta; `h264_v4l2m2m` circa un quarto. L'encoder hardware è
uno solo, e un processo ucciso a metà può lasciarlo bloccato fino al ricaricamento di
`bcm2835_codec` [V]. Stime [S]: JPEG 640x480 3-6 ms per frame, PNG livello 1 sulla depth 15-30 ms,
RVL 1-3 ms. Per questo sul Pi RVL è preferibile a PNG anche se comprime meno [S]. Su un LattePanda
c'è Quick Sync via VAAPI (`h264_vaapi` è citato dal README [V]); quali codec esponga il modello
specifico non è verificato.

**Tailscale.** Sul Pi è installato Tailscale 1.106.6 [V]. Non trasporta multicast [R], quindi la
discovery DDS standard nel tunnel non funziona e Zenoh su TCP sì [S]. Sulla stessa LAN conviene
l'indirizzo LAN per i dati pesanti: il tunnel cifra in user space [S], e su un relay DERP la banda
crolla [R].

### A5. Il container GPU

**Una sola immagine non conviene.** Isaac Lab fissa `torch 2.11.0` mentre PyTorch corrente è
2.16.0; MJX fissa `warp-lang==1.20.0` mentre Isaac Lab documenta Warp 1.17 [V]. Isaac ROS porta
una distro ROS completa da un proprio repository apt, l'immagine di Isaac Sim 6.3 è basata su
Ubuntu 26.04, quella "kitless" di Isaac Lab è Ubuntu 24.04 + Python 3.12 senza ROS [V].
Addestramento e percezione sulla stessa GPU si disturbano [S]. Ciò che è condiviso è il driver
dell'host e il toolkit: ogni immagine porta il proprio CUDA in user space, e un driver serie 595
soddisfa tutti i minimi dichiarati [S, dall'incrocio delle righe].

**NVIDIA Container Toolkit 1.20.3** [V]: pacchetti `nvidia-container-toolkit`,
`nvidia-container-toolkit-base`, `libnvidia-container-tools`, `libnvidia-container1` a 1.20.3-1,
poi `sudo nvidia-ctk runtime configure --runtime=docker` e `sudo systemctl restart docker`. CDI
(Container Device Interface, il modo standard di dichiarare i device a un runtime) è generato in
automatico dalla 1.18.0 dal servizio `nvidia-cdi-refresh`, che scrive `/var/run/cdi/nvidia.yaml`
[V]. Sintassi per Docker: `--runtime=nvidia -e NVIDIA_VISIBLE_DEVICES=nvidia.com/gpu=all` [V];
`--gpus all` resta la forma classica [R]. Problema noto: con cgroup driver systemd i container
possono perdere la GPU dopo un `systemctl daemon-reload` [V].

**La soglia è l'architettura della GPU.** Le soglie sono [V], l'attribuzione delle famiglie
commerciali alle architetture è [R].

| Fascia | Cosa gira | Cosa no |
|---|---|---|
| Precedente a Turing (GTX 10xx, serie 900) | solo stack vecchi con CUDA 12 (wheel Warp `+cu12`, PyTorch più vecchi); tutto da verificare | CUDA 13, Isaac Lab 3.1 di default, Isaac ROS, Isaac Sim |
| Turing (RTX 20xx, GTX 16xx), 6-8 GB | PyTorch, Warp, MJWarp, Newton, Isaac Lab kitless headless, `elevation_mapping_cupy` | Isaac ROS (chiede Ampere), Isaac Sim |
| Ampere o superiore (RTX 30xx+), ≥ 8 GB | tutto il precedente + Isaac ROS (cuVSLAM, nvblox) | Isaac Sim sotto i 16 GB |
| RTX 4080 16 GB o superiore, 32 GB RAM | tutto, incluso Isaac Sim 6.3 | — |

**Isaac ROS.** Gira su x86 con GPU discreta non-Jetson [V], ma dalla 5.0.0 (18/09/2026) supporta
solo Lyrical [V]. Due avvertenze dalle release notes riguardano proprio questa camera: la 5.0
dichiara che l'esempio RealSense di nvblox non integra i frame della D455, e la 5.1/5.2 ripetono
un limite "D455 … `Invalid topic name`" con `rmw_fastrtps_cpp` 9.4.9 [V]. `isaac_ros_visual_slam`
è diventato `isaac_ros_cuvslam` nella 5.0 [V]. Le pagine sono incoerenti tra loro su driver (595+
e 580+), CUDA (13.2+ e 13.0+) e JetPack (7.2.1 e 7.1) [V].

**Linux contro Windows + WSL2.** Ubuntu 24.04 nativo è la piattaforma di riferimento di Isaac ROS,
Isaac Sim e Isaac Lab [V]. Su WSL2 CUDA è supportato per GeForce/RTX, il driver si installa solo
su Windows e Docker funziona con il toolkit [V]; limiti dichiarati: memoria pinned limitata, NVML
incompleto, niente interoperabilità OpenGL-CUDA [V]. Né Isaac ROS né Isaac Sim nominano WSL2, e
il container di Isaac Sim è "only supported on Linux" [V]. Quindi su WSL2 PyTorch, Warp, MJWarp ed
`elevation_mapping_cupy` sono plausibili [S]; Isaac ROS e Isaac Sim non supportati finché non
provati. Sotto WSL2 il container è dietro NAT [R]: è il caso in cui il client Zenoh che esce
diventa obbligatorio.

Quanti ambienti paralleli di addestramento stiano in 8 GB per un esapode a 18 giunti non è
dichiarato da nessuna fonte: è dell'area D e va misurato.

### A6. Quale distro, con la matrice pacchetto x distro

**apt** = binario presente sia su amd64 sia su arm64 nell'indice di `packages.ros.org`, con la
versione [V]; **src** = solo da sorgente; **—** = non disponibile. Gli indici non contengono
pacchetti `ros-rolling-*` [V]: la colonna Rolling riporta solo la presenza in rosdistro.

| Pacchetto | Humble (22.04) | Jazzy (24.04) | Kilted (EOL) | Lyrical (26.04) | Rolling |
|---|---|---|---|---|---|
| `realsense2_camera` / `librealsense2` | apt 4.59.2 / 2.59.2 | apt 4.59.2 / 2.59.2 | apt 4.59.2 | apt 4.59.2 / 2.59.2 | in rosdistro |
| `rtabmap_ros` | apt 0.23.13 | apt 0.23.13 | apt 0.23.13 | apt 0.23.13 | in rosdistro |
| Nav2 (`navigation2`) | apt 1.1.20 | apt 1.3.14 | apt 1.4.2 | apt 1.5.4 | assente |
| `grid_map` | apt 2.0.1 | apt 2.2.2 | apt 2.4.0 | apt 2.5.1 | assente |
| `elevation_mapping` (CPU, ANYbotics) | — | — | — | — | — |
| `elevation_mapping_cupy` | src (fork IIT) | src, ramo `ros2`, v2.2.0 | src, non dichiarato | src, non dichiarato | — |
| `robot_localization` | apt 3.5.5 | apt 3.8.4 | apt 3.9.5 | apt 3.11.0 | in rosdistro 4.0.0 |
| `rmw_zenoh_cpp` | apt 0.1.11 | apt 0.2.13 (senza tier) | apt 0.6.10 (Tier 1) | apt 0.10.9 (Tier 1) | in rosdistro 0.14.3 |
| Isaac ROS | — (serie 3.2, chiusa a dicembre 2025 [R]) | — nella serie corrente (4.x: non verificato) | — | apt NVIDIA per Ubuntu 24.04, 5.2.0 | — |
| OpenVINS | src | src, non supportato a monte | src | src, non dichiarato | — |
| micro-ROS agent | src (ramo `humble`) | src (ramo `jazzy`) | src (ramo `kilted`) | src (ramo `lyrical`) | src |
| `micro_ros_msgs` | apt 1.0.0 | apt 1.0.0 | apt 1.0.0 | apt 1.0.0 | in rosdistro |
| `ros2_control` | apt 2.54.4 | apt 4.50.0 | apt 5.21.0 | apt 6.14.0 | in rosdistro 6.14.0 |
| `foxglove_bridge` | apt 3.6.3 | apt 3.7.1 | apt 3.6.3 | apt 3.7.0 | in rosdistro |
| BehaviorTree.CPP (`behaviortree_cpp`) | apt 4.11.1 | apt 4.11.2 | apt 4.11.1 | apt 4.11.2 | in rosdistro |
| image_transport compressed / compressedDepth | apt 2.5.5 | apt 4.0.7 | apt 5.1.3 | apt 6.2.6 | in rosdistro |
| `zstd_image_transport` | — | apt 4.0.7 | apt 5.1.3 | apt 6.2.6 | in rosdistro |
| `ffmpeg_image_transport` | apt 3.0.5 | apt 3.0.6 | apt 3.0.5 | apt 3.0.5 | in rosdistro |
| `point_cloud_transport` | apt 1.0.24 | apt 4.0.10 | apt 5.1.9 | apt 5.4.4 | in rosdistro |
| plugin di `point_cloud_transport` (draco, zlib, zstd) | apt 1.0.14 | apt 4.0.4 | apt 5.0.5 | apt 6.2.0 | in rosdistro |

Le ultime due righe sono separate perché le note davano due serie di versioni diverse sotto lo
stesso nome; riletti gli indici apt arm64 già scaricati, la prima serie è il pacchetto base, la
seconda i plugin. È l'unica verifica aggiunta in questa sintesi.

Note alla matrice. `elevation_mapping` di ANYbotics è archiviato dal 4 novembre 2024 e non ha mai
avuto un rilascio ROS 2 [V]. Il ramo `main` di `elevation_mapping_cupy` è ancora ROS 1; la v2.2.0
punta al ramo `ros2` ed è intitolata "ROS 2 Jazzy GPU correctness and throughput" [V]. OpenVINS:
ultima release v2.7 del 2023, issue #556 e #500 sul supporto a Jazzy ancora aperte, licenza
GPL-3.0 [V]. Il micro-ROS agent non ha binari in nessun indice [V]. Isaac ROS non è in rosdistro:
ha un repository apt proprio [V].

**Jazzy.** Tutto ciò che il robot usa è già costruito e misurato lì, e il supporto dura fino a
maggio 2029. `elevation_mapping_cupy` v2.2.0 la dichiara. Contro: `rmw_zenoh` senza tier e fermo
alla serie 0.2; Isaac ROS corrente escluso.

**Lyrical.** LTS fino al 2031, `rmw_zenoh` Tier 1, Isaac ROS 5.x. Il workspace passerebbe a Ubuntu
26.04 con CMake 4.2.3 e Python 3.14.3 [V]. La regola del repository "CMake di Kitware +
`VCPKG_FORCE_SYSTEM_BINARIES=1`" nasce da CMake 3.28 e su 26.04 va ripensata [S]; il baseline di
vcpkg fissato potrebbe non costruire con CMake 4 [S]; librealsense con RSUSB va ricompilato.
Nessuno ha provato la build.

**Distro diverse ai due capi: no.** I manutentori dichiarano che la comunicazione tra distro
diverse non è garantita e che `rmw_zenoh` non la supporta (issue #569) [V]. Tra Jazzy e Lyrical
potrebbe funzionare per i messaggi la cui definizione non è cambiata [S], ma `rmw_zenoh` è 0.2 da
un lato e 0.10 dall'altro, e le issue #1075/#1076 mostrano token di discovery incompatibili [V].
Il fallimento tipico è silenzioso: i topic si vedono, i dati non arrivano.

## Raccomandazione

### A1. Computer di bordo

Tenere il Pi 4 e non comprare un LattePanda. Per caso:

- **LattePanda già posseduto, Alpha m3 o 3 Delta**: vale la prova, soprattutto per l'IMU della
  D455 su x86. Con un Delta v1 il guadagno single-thread è piccolo.
- **Rete buona e GPU remota**: Pi 4 + container remoto basta per sviluppare.
- **Scale senza rete**: serve calcolo a bordo, e il Pi 4 non basta. Acquisto: N100/N150 se basta
  la CPU, Jetson Orin Nano Super se si vuole la mappa di elevazione su GPU a bordo.

In ogni caso un **IMU esterno** rigido col corpo: lo chiede comunque la locomozione.

### A2. Basso livello

Nell'ordine: riscrivere lo strato servo (18 giunti a 50 Hz, una transazione I2C per scheda); un
watchdog esterno sul pin OE dei PCA9685; un MCU con protocollo seriale proprio per watchdog, sei
contatti, corrente e IMU. Riserva: micro-ROS, preferendo `micro_ros_espidf_component`. Nessun
secondo computer per ora, nessun kernel real-time. Ogni passo cambia ciò che l'hardware fa
fisicamente e va provato al banco.

### A3. Sicurezza e rete

Adottare la tabella degli stati dell'analisi, con piani a scadenza, battito con numero di sequenza
e riarmo sempre manuale. Sulle scale non si toglie mai il PWM. I tempi (300 ms, 1 s, 30 s, 120 s)
sono punti di partenza da tarare.

### A4. Middleware e codec

1. `RMW_IMPLEMENTATION=rmw_zenoh_cpp` su robot e container remoto, stessa distro e stessa versione;
   router sul robot, host remoto in `mode="client"` verso `tcp/<robot>:7447`.
2. Sensori in best effort (`SensorDataQoS`), comandi e stato reliable: su una rete che perde, un
   flusso reliable su TCP accumula ritardo invece di scartare [S].
3. Sul Wi-Fi solo `compressed` (JPEG) per colore e IR e `compressedDepth` formato `rvl` per la
   depth, a 15 Hz; il raw non lascia mai il robot.
4. Video per la dashboard su MediaMTX/WebRTC (v1.23.0 del 21/12/2026, MIT [V]), fuori dal grafo
   ROS.
5. Riserva, se il router si mostra instabile (#1126): DDS locale + `zenoh-bridge-ros2dds`.

### A5. Container GPU

Host Ubuntu 24.04 nativo, driver serie 595, Docker Engine ≥ 26 (versione provata da Isaac Lab
[V]), NVIDIA Container Toolkit 1.20.3 con CDI automatico. Due immagini: `hexy-perception`, stessa
distro ROS del robot + `rmw_zenoh_cpp` + i nodi GPU (`elevation_mapping_cupy`, RTAB-Map, PyTorch);
`hexy-train`, Isaac Lab kitless oppure MuJoCo, senza ROS. Isaac Sim solo con una GPU da 16 GB e un
bisogno reale di rendering fotorealistico. Isaac ROS resta riserva. Riserva per host Windows: WSL2
con le sole immagini PyTorch/Warp, oppure dual boot.

### A6. Distro

Restare su **Jazzy** su robot e container. Fare subito, a tempo limitato, una build di prova su
Lyrical per misurare il costo della migrazione; se un giorno si migra, robot e container insieme.
Riserva: Jazzy ovunque senza Isaac ROS, rivalutazione a metà 2027.

## Rischi e incognite

**Conflitti con le decisioni trasversali, dichiarati.**

- Le note di A6 consigliano di passare a Lyrical "se la GPU è Ampere+ e Isaac ROS entra nel
  piano", e quelle di A5 di basare `hexy-perception` sull'immagine di Isaac ROS in quel caso. La
  decisione comune è Jazzy, con Isaac ROS fuori dal percorso principale: questo documento la
  segue. Non esiste oggi una distro in cui Isaac ROS (solo Lyrical), il robot (Jazzy) ed
  `elevation_mapping_cupy` (dichiarato solo Jazzy) siano tutti supportati dai rispettivi autori.
- Il Jetson Orin Nano Super è "promosso" nelle note di A1, ma Isaac ROS su Jetson chiede JetPack
  7.2.1 e Lyrical [V]. Che il suo valore regga su Jazzy, con `elevation_mapping_cupy` e senza
  Isaac ROS, non è verificato: lo stato di JetPack per Jazzy è una domanda rimasta aperta.
- Isaac ROS 5.2.0 distribuisce Lyrical per Ubuntu 24.04, dove Lyrical è Tier 3; un robot su
  Lyrical starebbe su 26.04, Tier 1. Stessa distro, Ubuntu diversi ai due capi: effetto non
  indagato [S].

**Incognite e verifica.** I benchmark non sono stati eseguiti: più ricercatori condividevano il
Pi. Vanno lanciati in container di prova, non in `hexapod` né `hexapod-dev`.

| Incognita | Come verificarla |
|---|---|
| Carico reale per processo con la camera accesa | `docker exec hexapod bash -c 'pidstat -u -r -p ALL 5 12'` |
| SLAM su ogni macchina candidata | `ros2 bag play <bag> --rate 1.0` con `pidstat -u -p $(pgrep -d, -f rtabmap) 5` |
| L'IMU della D455 è guasta o è il Pi? | camera su un PC x86 con Ubuntu 24.04, `grep HID_SENSOR_HUB /boot/config-$(uname -r)`, `ros2 topic hz /d455/imu`, 22 avvii |
| Rendimento sostenuto di m3 e Celeron | `stress-ng --cpu 4 --timeout 600 --metrics-brief`, `sudo turbostat --interval 10`; sul Pi `vcgencmd get_throttled` |
| Jitter del ciclo a 50 Hz in container | `sudo cyclictest --mlockall --priority=80 --interval=20000 --duration=300 --histogram=2000` |
| Durata di una transazione I2C da 9 canali | analizzatore logico, o i tempi del nodo |
| Corrente dei servo, tempo di tenuta su un gradino | pinza amperometrica o INA226 sulla linea a 5 V: in piedi, in cammino tripod, un servo allo stallo |
| Servo gestibili dalla libreria Servo sul 32U4 | leggere `Servo.h` del core AVR |
| Latenza e perdita di `rmw_zenoh` contro Cyclone con immagini su questo Wi-Fi | `ros2 topic hz`, `bw` e `delay` su `/d455/color/image_raw/compressed` dall'host remoto, a 1 m e a 10 m dall'access point, per entrambi gli RMW |
| Comportamento con perdita di pacchetti | `sudo tc qdisc add dev <IF> root netem loss 2% delay 20ms 10ms`, ripetere, poi `tc qdisc del` |
| Blocco del router su Jazzy 0.2.13 (#1126) | la prova precedente per 4 ore; negativo se la frequenza va a zero con il nodo camera vivo |
| Banda e CPU reali di RVL e PNG sulla depth | `ros2 topic bw /d455/depth/image_rect_raw/compressedDepth` e `pidstat -u -p "$(pgrep -f realsense2_camera_node)" 1 30` |
| Il nodo camera pubblica i topic compressi? | controllare `USE_LIFECYCLE_NODE` nella build; `ros2 param list /d455 \| grep compressedDepth` |
| Costo di Tailscale sul Pi | `iperf3 -c <IP_LAN_ROBOT> -t 30` contro `iperf3 -c <IP_TAILSCALE_ROBOT> -t 30`, con `pidstat -u -C tailscaled 1 30` |
| Codec Quick Sync del LattePanda | `vainfo \| grep -E "H264\|HEVC"` |
| GPU, driver e toolkit dell'host | `nvidia-smi --query-gpu=name,memory.total,driver_version --format=csv`; `docker run --rm --gpus all ubuntu:24.04 nvidia-smi` |
| Il workspace compila su Lyrical? | `docker buildx build --platform linux/arm64 --build-arg ROS_DISTRO=lyrical -f docker/Dockerfile -t hexapod:lyrical-test .` in una copia del repository; registrare il primo errore |
| Jazzy ↔ Lyrical via `rmw_zenoh` | `talker` in `ros:jazzy`, `listener` in `ros:lyrical`, poi `cam2image` / `showimage` |

**Non verificato, in chiaro.** Comportamento di Tailscale con il multicast. Licenze di Zenoh,
Cyclone DDS, Isaac ROS, Isaac Sim, Isaac Lab, Warp, PyTorch, JAX. Distro della serie Isaac ROS 4.x
(che fosse Jazzy è [R]). Varianti CUDA dei wheel di PyTorch 2.16. Isaac ROS sotto WSL2. Chip e
prestazioni Wi-Fi del Pi 4. Roaming tra access point: nessuna fonte per nessun middleware. Kernel
real-time per Ubuntu 24.04 sul Pi via Ubuntu Pro: [R]. Prezzo attuale del Pi 4 8 GB.

**Dati che servono dal proprietario** (domande in `TODO.md`): quale LattePanda, se ce n'è uno;
massa del robot e carico ammesso per computer e batteria; batteria e BEC attuali; se il robot deve
salire una scala senza rete; tipo di Wi-Fi; modello della GPU, RAM e sistema dell'host; se accetta
licenze proprietarie NVIDIA; se è disponibile un PC x86 con Ubuntu per provare l'IMU della D455.

## Fonti

| URL | Consultata | Tipo | Cosa ne è stato ricavato |
|---|---|---|---|
| https://www.raspberrypi.com/products/raspberry-pi-4-model-b/ | 25/12/2026 | produttore | CPU, USB, 5 V 3 A, produzione fino a gennaio 2034 |
| https://www.lattepanda.com/lattepanda-alpha | 25/12/2026 | produttore | oggi solo i5-8210Y/8200Y; coprocessore 32U4 |
| https://www.dfrobot.com/product-1729.html | 25/12/2026 | produttore/negozio | LattePanda 2 Alpha i5-8200Y a 305 USD |
| https://docs.lattepanda.com/content/alpha_edition/powering/ | 25/12/2026 | documentazione | PD, 11-15 V DC, LiPo 2S, 10 W all'avvio, 5 W a regime |
| https://docs.lattepanda.com/content/3rd_delta_edition/specification/ | 25/12/2026 | documentazione | N5105, 12 V, ATmega32U4-MU |
| https://www.dfrobot.com/product-2594.html | 25/12/2026 | produttore/negozio | 3 Delta a 369 USD |
| https://docs.lattepanda.com/content/delta_edition/specification/ | 25/12/2026 | documentazione | 404: pagina del Delta v1 assente |
| https://www.cpubenchmark.net/cpu.php?cpu=BCM2711&id=4297 | 25/12/2026 | benchmark indipendente | 607 / 852 |
| https://www.cpubenchmark.net/cpu.php?cpu=Intel+Core+m3-8100Y+%40+1.10GHz | 25/12/2026 | benchmark indipendente | 1596 / 2750 |
| https://www.cpubenchmark.net/cpu.php?cpu=Intel+Celeron+N4100+%40+1.10GHz | 25/12/2026 | benchmark indipendente | 1002 / 2456 |
| https://www.cpubenchmark.net/cpu.php?cpu=Intel+Core+i5-8200Y+%40+1.30GHz | 25/12/2026 | benchmark indipendente | 1309 / 2224 |
| https://www.cpubenchmark.net/compare/3447vs3239vs4412vs2864vs5157 | 25/12/2026 | benchmark indipendente | N5105, m3-7Y30, N100 |
| https://www.cpubenchmark.net/cpu.php?cpu=BCM2712&id=6054 | 25/12/2026 | benchmark, solo da riassunto | BCM2712, valori discordi |
| https://botland.store/withdrawn-products/15709-lattepanda-alpha-864s-8gb-ram-64gb-emmc-intel-dual-core-wifi-bluetooth-6959420914128.html | 25/12/2026 | rivenditore, solo da riassunto | Alpha m3 ritirato |
| https://www.cnx-software.com/2026/04/28/what-a-difference-two-years-make-comparing-sbc-prices-in-2024-and-2026/ | 25/12/2026 | blog tecnico, solo da riassunto | prezzi 2026 di Pi 5 e Radxa X4 |
| https://github.com/realsenseai/librealsense/issues/14712 | 25/12/2026 | issue ufficiale | IMU assente su Pi 5 con Ubuntu 24.04; Pi non supportato |
| https://github.com/realsenseai/librealsense | 25/12/2026 | repository | pacchetti per Ubuntu 20-26, kernel con DKMS |
| https://docs.openvino.ai/system_requirements | 25/12/2026 | documentazione | CPU e GPU supportate; Celeron non elencati |
| https://arxiv.org/pdf/2106.11857 | 25/12/2026 | paper (WACV 2022) | HybVIO in tempo reale su Pi 4, un thread |
| https://arxiv.org/abs/2106.00289 | 25/12/2026 | paper, numeri solo da riassunto | CPU di S-MSCKF e VINS-Mono su Pi 4B |
| https://arxiv.org/abs/2505.12537 | 25/12/2026 | paper, solo da riassunto | Jetson Orin Nano per VIO e mappa di elevazione |
| https://support.realsenseai.com/hc/en-us/community/posts/46791367784979 | 25/12/2026 | forum ufficiale, solo da riassunto | consumo della D455 |
| https://github.com/micro-ROS/micro_ros_setup | 25/12/2026 | repository | distro supportate, release 6.1.0 |
| https://github.com/micro-ROS/micro_ros_arduino | 25/12/2026 | repository | schede supportate, ramo fermo a `kilted` |
| https://github.com/micro-ROS/micro_ros_espidf_component | 25/12/2026 | repository | push 09/11/2026 |
| https://github.com/micro-ROS/micro_ros_raspberrypi_pico_sdk | 25/12/2026 | repository | push 28/01/2026 |
| https://github.com/micro-ROS/micro_ros_platformio | 25/12/2026 | repository | push 17/09/2025 |
| https://github.com/micro-ROS/micro-ROS-Agent | 25/12/2026 | repository | rami per distro, nessun binario |
| https://github.com/ros-controls/ros2_control | 25/12/2026 | repository | attivo, Apache-2.0 |
| https://github.com/rosblox/pca9685_ros2_control | 25/12/2026 | repository | senza licenza, fermo da maggio 2025 |
| https://github.com/raspberrypi/linux | 25/12/2026 | repository | `bcm2711_rt_defconfig` con `CONFIG_PREEMPT_RT=y` |
| https://ubuntu.com/real-time | 25/12/2026 | produttore, solo da riassunto | kernel RT per Pi su 24.04 via Ubuntu Pro |
| https://dev.bostondynamics.com/docs/concepts/estop_service | 25/12/2026 | documentazione | livelli di arresto di Spot |
| https://dev.bostondynamics.com/docs/concepts/keepalive_service | 25/12/2026 | documentazione | azioni a scalare alla perdita di comunicazione |
| https://dev.bostondynamics.com/docs/release_notes | 25/12/2026 | documentazione, letta in parte | `HaltRobot`, avviso sullo spegnimento immediato |
| https://github.com/khssnv/spot-sdk/blob/master/docs/release_notes.md | 25/12/2026 | fork, solo da riassunto | discesa dalla scala prima di sedersi |
| https://github.com/ros/rosdistro | 25/12/2026 | repository ufficiale | stato delle distro, versioni rilasciate |
| http://packages.ros.org/ros2/ubuntu/dists/{jammy,noble,resolute}/main/binary-{amd64,arm64}/Packages.gz | 25/12/2026 | indice apt ufficiale | presenza dei binari per architettura; versioni di `point_cloud_transport` rilette per questa sintesi |
| https://github.com/ros2/ros2_documentation | 25/12/2026 | documentazione ufficiale (sorgente) | rilasci ed EOL, tier di Lyrical, RMW di default, variabili di discovery |
| https://reps.openrobotics.org/rep-2000/ | 25/12/2026 | REP ufficiale | tier di piattaforme e RMW |
| https://github.com/ros2/rmw_zenoh | 25/12/2026 | repository e issue | configurazione multi-host, SHM, versione di Zenoh, issue #569-#1126 |
| https://github.com/eclipse-zenoh/zenoh-plugin-ros2dds | 25/12/2026 | repository | release 1.10.2, uso del bridge |
| https://github.com/eclipse-cyclonedds/cyclonedds | 25/12/2026 | repository | versione e manutenzione |
| https://github.com/eProsima/Fast-DDS | 25/12/2026 | repository | versione e manutenzione |
| https://github.com/introlab/rtabmap_ros#recommended-dds | 25/12/2026 | repository | misure 17,5 / 26 / 27 Hz, `LARGE_DATA` |
| https://github.com/ros-perception/image_transport_plugins | 25/12/2026 | repository | formati e parametri di `compressed`, `compressedDepth`, `zstd` |
| https://github.com/ros-misc-utilities/ffmpeg_image_transport | 25/12/2026 | repository | encoder supportati, bit rate di default |
| https://github.com/ros-misc-utilities/ffmpeg_encoder_decoder | 25/12/2026 | repository | nessun percorso a 16 bit |
| https://github.com/ros-misc-utilities/foxglove_compressed_video_transport | 25/12/2026 | repository | video compresso leggibile da Foxglove |
| https://github.com/realsenseai/realsense-ros | 25/12/2026 | repository | `image_transport` disabilitato con lifecycle node |
| https://arxiv.org/abs/2309.07496 | 25/12/2026 | paper (arXiv, rivista) | latenze DDS / Zenoh su Wi-Fi, con i limiti |
| https://arxiv.org/abs/2407.03091 | 25/12/2026 | paper (arXiv), solo abstract | confronto su rete mesh |
| https://arxiv.org/abs/2505.02734 | 25/12/2026 | paper, solo dal risultato di ricerca | Fast DDS e messaggi da 4 MB |
| https://www.microsoft.com/en-us/research/uploads/prod/2018/09/p100-wilson.pdf | 25/12/2026 | paper (RVL), solo dal risultato di ricerca | argomento contro la depth lossy |
| https://github.com/bluenviron/mediamtx | 25/12/2026 | repository | v1.23.0, MIT |
| https://docs.nvidia.com/datacenter/cloud-native/container-toolkit/latest/install-guide.html | 25/12/2026 | documentazione ufficiale | versione 1.20.3, installazione |
| https://docs.nvidia.com/datacenter/cloud-native/container-toolkit/latest/cdi-support.html | 25/12/2026 | documentazione ufficiale | CDI automatico dalla 1.18.0 |
| https://docs.nvidia.com/cuda/wsl-user-guide/index.html | 25/12/2026 | documentazione ufficiale | requisiti e limiti di CUDA su WSL2 |
| https://nvidia-isaac-ros.github.io/getting_started/requirements.html | 25/12/2026 | documentazione ufficiale | requisiti di Isaac ROS, solo Lyrical |
| https://nvidia-isaac-ros.github.io/releases/index.html | 25/12/2026 | release notes ufficiali | 5.0 → Lyrical, limiti con la D455 |
| https://docs.isaacsim.omniverse.nvidia.com/latest/installation/requirements.html | 25/12/2026 | documentazione ufficiale | requisiti di Isaac Sim 6.3 |
| https://isaac-sim.github.io/IsaacLab/main/source/isaaclab/installation.html | 25/12/2026 | documentazione | Isaac Lab 3.1.0, Newton, kitless, pin di torch |
| https://github.com/google-deepmind/mujoco | 25/12/2026 | repository | MJX, dipendenze |
| https://github.com/google-deepmind/mujoco_warp | 25/12/2026 | repository | MJWarp v4.2.0 |
| https://github.com/NVIDIA/warp | 25/12/2026 | repository | v1.20.1, requisiti di driver e GPU |
| https://github.com/leggedrobotics/elevation_mapping_cupy | 25/12/2026 | repository | ramo `ros2`, v2.2.0 per Jazzy |
| https://github.com/ANYbotics/elevation_mapping | 25/12/2026 | repository | archiviato dal 4 novembre 2024 |
| https://github.com/rpng/open_vins | 25/12/2026 | repository | GPL-3.0, stato di Jazzy |
| `doc/camera-streaming.md`, `doc/docker.md`, `doc/vision.md` (questo repository) | 25/12/2026 | documentazione locale | misure sul Pi 4, encoder hardware, `shm_size` |
| `/proc/config.gz`, `apt-cache policy`, `tailscale version` su questo Pi | 25/12/2026 | misura locale, sola lettura | niente HID sensor hub; kernel RT disponibile; Tailscale 1.106.6 |
| `docs/research/scratch/README.md` | 25/12/2026 | misura nostra | latenza di inferenza ONNX Runtime sul Pi 4 |
