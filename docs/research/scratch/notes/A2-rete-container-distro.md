# A2 — Middleware e rete, codec, container GPU, distro ROS 2

Note di ricerca, area A parte 2. Consultazione: **25 dicembre 2026**. Marcatura: **[V]** verificato
sulla fonte primaria oggi, **[R]** riportato da terzi o ricordato e non riverificato, **[S]** stima mia.

Metodo, per chi rilegge: i dati sui repository vengono da `gh api`; la matrice dei pacchetti viene
dai file `distribution.yaml` di `ros/rosdistro` e dagli indici apt
`packages.ros.org/ros2/ubuntu/dists/{jammy,noble,resolute}/main/binary-{amd64,arm64}/Packages.gz`,
scaricati e interrogati localmente (copie in `/tmp/claude-1000/s/047153950098/scratchpad/A2`).
`docs.ros.org` ha rifiutato le richieste automatiche (pagina Anubis "Access Denied"): le stesse pagine
sono state lette dal sorgente, `ros2/ros2_documentation` su GitHub. Le pagine NVIDIA e arXiv sono state
lette attraverso uno strumento che riassume: i valori riportati sono [V] sulla pagina, ma una
citazione letterale andrebbe ricontrollata a mano prima di finire in un documento finale.

## Ipotesi dell'incarico risultate superate o false

- "La prossima LTS, se è già uscita": **è uscita**. ROS 2 **Lyrical Luth**, 22 maggio 2026, EOL maggio
  2031, Tier 1 su Ubuntu 26.04 "Resolute" [V]. **Kilted è EOL dal 30 novembre 2026** [V].
- **Isaac ROS non è più su Jazzy**: dalla 5.0.0 (18 settembre 2026) l'unica distro supportata è
  Lyrical; la versione corrente è 5.2.0 (18 dicembre 2026) [V].
- **Isaac Lab non richiede più Isaac Sim**: la 3.1.0 installa Newton come backend predefinito e ha
  un'immagine Docker "kitless" [V]. Cambia molto i requisiti minimi della GPU per l'addestramento.
- `elevation_mapping_cupy`: il ramo `main` è **ancora ROS 1 (catkin)**, ultimo commit maggio 2025; il
  supporto ROS 2 sta nel ramo `ros2`, release v2.2.0 del 20 luglio 2026, dichiarata per Jazzy [V].
- `foxglove_bridge` non vive più in `foxglove/ros-foxglove-bridge` (ultimo push ottobre 2025) ma in
  `foxglove/foxglove-sdk` [V].
- `rmw_zenoh` **non è interoperabile** con `zenoh-bridge-ros2dds`: sono due strade alternative, non
  combinabili [V].

---

## A4 — Middleware, rete, codec

### Conclusione provvisoria

Per il collegamento robot ↔ container GPU su Wi-Fi la scelta più solida è **`rmw_zenoh_cpp` su
entrambi i lati, stessa distro, router Zenoh sul robot e host remoto connesso in TCP unicast**: non
usa multicast, funziona invariato attraverso Tailscale e attraverso il NAT di WSL2, ed è Tier 1 in
Lyrical. Non ho però trovato **nessun benchmark indipendente di `rmw_zenoh` con immagini su Wi-Fi**: i
numeri vanno misurati qui (vedi "Benchmark proposti"), e ci sono issue aperte proprio sui messaggi
grandi verso un client remoto. Riserva: restare su DDS dentro il robot (oggi `ROS_LOCALHOST_ONLY=1`) e
attraversare la rete con `zenoh-bridge-ros2dds`. Sul filo va **solo roba compressa**: colore in
JPEG o H.264, depth **solo lossless** (RVL o PNG), mai depth dentro un codec video. Il video per la
dashboard resta su MediaMTX/WebRTC, fuori dal grafo ROS.

### Candidati

| Candidato | Manutenzione (25/12/2026) | Licenza | Requisiti / discovery | Maturità | Esito |
|---|---|---|---|---|---|
| `rmw_zenoh_cpp` | push 23/12/2026; Jazzy 0.2.13, Lyrical 0.10.10; Zenoh 1.10.1 + fix | Apache-2.0 | router `rmw_zenohd`, TCP 7447, multicast spento di default | Tier 1 in Kilted e Lyrical; in Jazzy binario apt ma fuori dalla tabella dei tier | **raccomandato** |
| `zenoh-bridge-ros2dds` | release 1.10.2 del 28/10/2026 | EPL-2.0 / Apache-2.0 [R] | un bridge per host, DDS resta locale; provato con Cyclone | stabile, binari e immagini Docker amd64/arm64 | **riserva** |
| Cyclone DDS + peer unicast | release 11.1.1 del 15/12/2026; Jazzy `rmw_cyclonedds_cpp` 2.2.4 | EPL-2.0 [R] | `ROS_STATIC_PEERS` o `CYCLONEDDS_URI` | Tier 1 | scartato per il Wi-Fi: dati su UDP con frammentazione, nessuna misura favorevole con immagini |
| Fast DDS + Discovery Server | release v3.6.3 del 25/11/2026; default di Jazzy e Lyrical | Apache-2.0 | un server di discovery; dati UDP, oppure TCP con `LARGE_DATA` | Tier 1, default | scartato come prima scelta: più configurazione, stessa fragilità sui messaggi grandi |
| `zenoh_bridge_dds` (vecchio) | in rosdistro solo per Humble (0.5.0) | — | — | sostituito da ros2dds | scartato |
| ZeroMQ dedicato (già nel repo per Maya) | — | — | TCP unicast | funziona | resta per Maya, non per i sensori: reinventerebbe image_transport |

Fonti: repository [V], `distribution.yaml` e indici apt [V]; licenze Zenoh e Cyclone non rilette
(GitHub restituisce `NOASSERTION` perché doppia licenza).

### Analisi

**Stato di `rmw_zenoh` oggi.**
- Rami: `humble`, `jazzy`, `kilted`, `lyrical`, `rolling` [V]
  (https://github.com/ros2/rmw_zenoh). Versioni rilasciate: Humble 0.1.11, Jazzy 0.2.13, Kilted
  0.6.10, Lyrical 0.10.10 (apt: 0.10.9), Rolling 0.14.3 [V] (rosdistro, indici apt).
- Binari apt `ros-<distro>-rmw-zenoh-cpp` presenti per **amd64 e arm64** su Humble, Jazzy, Kilted,
  Lyrical [V].
- Tier: Tier 1 in Kilted (REP 2000) e in Lyrical ("rmw_zenoh_cpp — Tier 1 — All Architectures") [V].
  La tabella di REP 2000 per **Jazzy non elenca Zenoh** tra gli RMW: su Jazzy è un binario
  mantenuto, non un RMW con tier dichiarato [V] (https://reps.openrobotics.org/rep-2000/).
- **Il middleware predefinito di Lyrical resta Fast DDS** [V] (`supported-platforms.rst`).
- Zenoh vendorizzato: i rami `jazzy` e `lyrical` puntano allo **stesso commit di Zenoh**
  (`9fcd9cb5…`, "zenoh-c 1.10.1 plus few fixes") [V] (`zenoh_cpp_vendor/CMakeLists.txt`). La tabella
  di Lyrical riporta 1.8.0 perché fotografa il giorno del rilascio.
- Nessuna 1.0 di `rmw_zenoh`: la issue #845 che lo chiede è aperta senza risposta [V].
- Discovery: le sessioni cercano un router; **lo scouting multicast è disabilitato di default** e la
  discovery passa dal gossip del router [V] (README). `ROS_AUTOMATIC_DISCOVERY_RANGE` e
  `ROS_STATIC_PEERS` **non sono supportate** da `rmw_zenoh` [V] (`Improved-Dynamic-Discovery.rst`).
- Più host: o i due router si connettono tra loro (`connect.endpoints` nel file del router), oppure
  il nodo remoto va in modalità client verso il router del robot:
  `ZENOH_CONFIG_OVERRIDE='mode="client";connect/endpoints=["tcp/<robot>:7447"]'` [V] (README). La
  seconda forma fa partire la connessione **dall'host GPU verso il robot**: è quella che attraversa
  senza configurazione il NAT di WSL2 e di Docker [S].
- Shared memory Zenoh: opzionale, 48 MiB per nodo, richiede `/dev/shm` capiente o `--ipc=host` [V].
  Il container del robot ha oggi `shm_size: 256m` [V] (`doc/docker.md`): con più di 5 processi con
  SHM attiva non basta [S].

**Issue aperte che toccano proprio questo caso** [V] (titoli e testo letti oggi):
- #672 — `PointCloud2` non ricevuti da un client remoto nonostante la discovery; un commento di
  aprile 2026 conferma il problema **su Wi-Fi** con nuvole da 20-30 Mbit/s, risolto solo cambiando
  la configurazione del trasporto.
- #977 — con la shared memory attiva e configurazione di default, un PC remoto riceve solo i topic
  piccoli.
- #1126 (10/12/2026) — il router smette di inoltrare sotto carico (camera, point cloud, Nav2) su
  Jazzy 0.2.13; rimanda a `eclipse-zenoh/zenoh#1876`, correzione a monte non ancora vendorizzata.
- #1120 (02/12/2026) — messaggi persi in silenzio con più publisher dello stesso topic in un processo.
- #912 — latenze intermittenti oltre 1 s (Humble, Jetson); #764 — CPU del subscriber più alta di
  Cyclone sullo stesso host con immagini 640x480.
- #1075/#1076 — nelle versioni nuove i publisher "buffer-aware" non consegnano a subscriber che non
  annunciano il campo `backends`: è un rischio concreto di **incompatibilità tra versioni diverse di
  `rmw_zenoh`**, quindi tra distro diverse.

**`zenoh-bridge-ros2dds` come riserva.** I nodi restano su DDS confinato all'host (com'è oggi), e un
bridge per macchina porta su Zenoh solo ciò che serve. Provato dagli autori con
`rmw_cyclonedds_cpp`; "some specific" differenze con altri DDS sono segnalate nel README [V]. Ha
namespace per robot e filtri; limitazione di frequenza per topic [R, non riletta]. Costa un processo
in più e una ri-serializzazione; in cambio isola il robot dai problemi del router `rmw_zenohd` e non
obbliga a cambiare RMW ai nodi esistenti.

**DDS puro.** Fast DDS Discovery Server elimina il multicast della discovery [V] (pagina presente
nella documentazione ROS 2) ma i dati restano UDP. Il README di `rtabmap_ros` documenta il problema
tipico: con Fast DDS in best effort, RGB-D odometry su D435i a 30 Hz scende a 17,5 Hz; con `qos:=1`
sale a 26 Hz, con `FASTDDS_BUILTIN_TRANSPORTS=LARGE_DATA` a 27 Hz; `LARGE_DATA` **tra computer usa
TCP** e va messo su tutti gli host o su nessuno [V]
(https://github.com/introlab/rtabmap_ros#recommended-dds). È una misura sullo stesso host, non su
Wi-Fi, ma dice che il DDS di default non è adatto alle immagini senza taratura.

**Tailscale / WireGuard.** Sul Pi è installato Tailscale 1.106.6 [V] (`tailscale version`, sola
lettura). Tailscale non trasporta multicast né broadcast [R, non riverificato sulla documentazione
Tailscale]: la discovery DDS standard attraverso il tunnel non funziona, Zenoh su TCP sì [S]. Sulla
stessa LAN conviene puntare all'indirizzo LAN per i dati pesanti e tenere Tailscale per l'accesso
remoto e la dashboard: il tunnel cifra in user space e sul Pi 4 a 30-40 Mbit/s costa CPU [S, da
misurare]; se la connessione cade su un relay DERP la banda crolla [R].

**Benchmark indipendenti trovati.**
- Zhang et al., *Comparison of DDS, MQTT, and Zenoh in Edge-to-Edge/Cloud Communication with ROS 2*,
  arXiv 2309.07496 v4 (J. Intell. Robot. Syst.) [V, via riassunto]. Wi-Fi, 10 Hz, QoS reliable.
  Latenza media a 1 kB: Cyclone 51,4 ms, Zenoh 12,6-14,8 ms. A 256 kB: Cyclone 1574 ms, Zenoh
  2324-3022 ms. Limiti: Ubuntu 20.04, **bridge DDS↔Zenoh, non `rmw_zenoh`**, standard Wi-Fi non
  dichiarato, nessuna immagine, nessuna prova a perdita di pacchetti. Lettura mia: Zenoh vince sui
  messaggi piccoli, e **a 256 kB x 10 Hz (20 Mbit/s) tutti superano il secondo** [S]: quella rete
  era satura, e la conclusione "Zenoh è meglio su Wi-Fi" non si estende alle immagini.
- Chovet et al., arXiv 2407.03091, rete mesh a topologia dinamica: Zenoh con ritardo e CPU minori di
  Fast DDS e Cyclone [V, solo abstract]. Non è detto se fosse `rmw_zenoh` o il bridge.
- arXiv 2505.02734 (automotive, cablato): Fast DDS con configurazione di default non consegna
  messaggi camera/lidar da 4 MB [R, solo dal risultato di ricerca].
- **Non trovato**: `rmw_zenoh` 2026 contro DDS, Wi-Fi, immagini, perdita di pacchetti, roaming.
  Irrisolto per mancanza di fonti, non per mancanza di ricerca: va misurato.

### Codec e trasporti per RGB + depth + infrarossi

Stato dei pacchetti [V] (indici apt, amd64 e arm64, Humble / Jazzy / Lyrical):
`compressed_image_transport` e `compressed_depth_image_transport` 2.5.5 / 4.0.7 / 6.2.6;
`zstd_image_transport` assente in Humble, 4.0.7 / 6.2.6; `ffmpeg_image_transport` 3.0.5-3.0.6;
`foxglove_compressed_video_transport` 3.0.3-3.0.4; `point_cloud_transport` con plugin `draco`,
`zlib`, `zstd` 1.0.14 / 4.0.4 / 6.2.0.

| Trasporto | Cosa porta | Lossless? | Note verificate |
|---|---|---|---|
| `compressed` | colore, IR 8 bit | JPEG no, PNG sì | parametri `format` (jpeg, png, tiff), `jpeg_quality`, `png_level` [V] |
| `compressedDepth` | depth 16UC1 / 32FC1 | sì | `format`: **`png` o `rvl`**; `png_level`, `depth_max`, `depth_quantization` (questi due valgono per 32FC1) [V] |
| `zstd` | qualsiasi immagine | sì | `zstd_level` 0-9 [V]; non in Humble |
| `ffmpeg` | colore, IR | no | H.264/H.265 via libav; encoder `libx264`, `h264_vaapi`, `h264_nvenc`, `hevc_nvenc` citati nel README; `bit_rate` di default 8 242 880 bit/s [V] |
| `foxglove` | colore, IR | no | stesso motore, messaggio `foxglove_msgs/CompressedVideo`, leggibile dalla dashboard Foxglove [V] |
| `point_cloud_transport` | PointCloud2 | draco no, zlib/zstd sì | binari presenti [V] |

**Depth a 16 bit dentro H.264/H.265: no.** Il README di `ffmpeg_encoder_decoder` descrive un solo
caso speciale per immagini a canale singolo, a 8 bit (`mono8`, Bayer), e avverte che "only very few
combinations" di encoder e formati sono provate; nessun percorso documentato per `16UC1`, e nessuna
issue che ne parli [V]. Il repository stesso lo dice già: "The heatmap is not depth" [V]
(`doc/camera-streaming.md`). La letteratura concorda sul motivo: i codec video sbavano le
discontinuità di profondità, e un bordo sbavato diventa una superficie inesistente nella mappa
(Wilson, RVL, Microsoft Research 2017 [R, dal risultato di ricerca]; Nenci et al., IROS 2014,
trovano l'errore tollerabile per il dense mapping solo con uno schema apposito [R]). Per la SLAM e
soprattutto per la mappa di elevazione usata per appoggiare le zampe: **depth solo lossless**.

**Attenzione a `realsense2_camera`**: compilato con `USE_LIFECYCLE_NODE=ON` disabilita
`image_transport`, quindi niente topic compressi [V] (README di realsense-ros). Controllare come è
compilato il nodo del robot prima di contare sui topic `/compressed`.

**Stima della banda** — tutto [S], aritmetica sui formati per il raw, ordini di grandezza per i
compressi; i rapporti di compressione dipendono dalla scena e vanno misurati.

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

Due misure reali del repository danno la scala: 4 s di colore H.264 = 141 kB (0,28 Mbit/s), 4 s di
heatmap della depth = 1,6 MB (3,2 Mbit/s) [V] (`doc/camera-streaming.md`).

Conseguenza [S]: SLAM remota con colore JPEG + depth RVL a 15 Hz chiede **25-40 Mbit/s sostenuti**.
Su 5 GHz 802.11ac vicino all'access point è fattibile; su 2,4 GHz 802.11n è al limite e ogni
ritrasmissione diventa latenza. La coppia di infrarossi per una SLAM stereo costa meno della depth
(6-12 Mbit/s a 15 Hz in JPEG) ma il JPEG degrada i feature: da valutare con l'area B.

**Costo CPU** — misure del repository sul Pi 4 [V] (`doc/camera-streaming.md`): un flusso 640x480
costa `libx264` 37 % di un core più 20 % per il nodo Python che lo alimenta; `h264_v4l2m2m` circa un
quarto di `libx264`. L'encoder hardware del Pi 4 è **uno solo**, due flussi si contendono, e un
processo ucciso a metà può lasciarlo bloccato fino al ricaricamento del modulo `bcm2835_codec` [V].
Il Pi 5 non ha encoder H.264 hardware [V, stesso documento]. Stime per il resto [S]: JPEG 640x480
3-6 ms per frame su un core del Pi 4 (10-18 % a 30 Hz); PNG livello 1 su depth 848x480 15-30 ms
(fino a quasi un core a 30 Hz); RVL 1-3 ms. Per questo sul Pi **RVL è preferibile a PNG** anche se
comprime meno [S; il paper RVL dichiara velocità superiore, R].

**LattePanda.** Intel Quick Sync via VAAPI (`h264_vaapi`, `hevc_vaapi`): il README di
`ffmpeg_image_transport` cita `h264_vaapi` come encoder utilizzabile [V]. Quali codec espone la GPU
integrata dipende dal modello (Alpha: Core m3; Delta: Celeron N4100 o N5105), che il proprietario non
ha precisato: **non verificato**. Si verifica in un minuto con `vainfo` sulla scheda. Nel container
servono `/dev/dri` e il driver `intel-media-va-driver` [S].

**Video per la dashboard.** MediaMTX è mantenuto (v1.23.0 del 21/12/2026, MIT) [V]. Tenerlo come
canale separato è corretto: WebRTC ha il proprio controllo di congestione e non disturba il grafo
ROS. Limiti già documentati nel repository: manca la porta 8189/UDP nel compose, l'infrarosso non è
servito [V]. Per avere il video *dentro* la dashboard sincronizzato con la telemetria,
`foxglove_compressed_video_transport` è l'alternativa; scelta dell'area G.

### Raccomandazione

1. `RMW_IMPLEMENTATION=rmw_zenoh_cpp` su robot e container remoto, **stessa distro**. Router sul
   robot; host remoto in `mode="client"` verso `tcp/<robot>:7447`.
2. Sensori pubblicati con QoS best effort (`SensorDataQoS`), comandi e stato reliable: su una rete
   che perde, un flusso reliable su TCP accumula ritardo invece di scartare [S].
3. Sul Wi-Fi solo `compressed` (JPEG) per colore e IR, `compressedDepth` formato `rvl` per la depth,
   a 15 Hz, sottoscritti con `image_transport` in modo che il raw non lasci mai il robot.
4. Dashboard: WebRTC da MediaMTX per guardare, topic ROS per misurare.
5. Riserva, se i benchmark mostrano il router instabile (#1126): DDS locale + `zenoh-bridge-ros2dds`.

### Controindicazioni e limiti noti

- `rmw_zenoh` su Jazzy non ha tier dichiarato; le issue #672, #977, #1126 descrivono esattamente
  "immagini o nuvole verso un host remoto".
- Cambiare RMW tocca tutto: `ros2 daemon`, healthcheck del compose (`ros2 topic list`), il
  dev container. `ROS_LOCALHOST_ONLY=1` è un concetto DDS: con Zenoh l'isolamento si fa nel file di
  configurazione del router.
- Un processo in più (`rmw_zenohd`) che, se muore, ferma la discovery di nuovi nodi: va messo sotto
  supervisione. La sicurezza a rete caduta è dell'altro ricercatore, ma il vincolo è: **nessun
  anello di controllo dei servo deve attraversare il Wi-Fi**.

### Dipendenze dai dati mancanti

- **Tipo di Wi-Fi**: 5 GHz 802.11ac o superiore → la SLAM remota a 15 Hz è plausibile; 2,4 GHz
  802.11n → solo colore H.264 e telemetria, percezione a bordo. Ethernet (libera sul Pi) toglie il
  problema quando il robot è al banco.
- **Scheda di bordo**: Pi 4 → un solo encoder hardware, CPU scarsa, RVL e JPEG; LattePanda → VAAPI,
  più margine.
- **Sistema dell'host GPU**: vedi A5; con WSL2 la forma "client che esce" diventa obbligatoria.

### Incognite e come verificarle

- Latenza e perdita reali di `rmw_zenoh` contro Cyclone con immagini su questo Wi-Fi: benchmark 1-3.
- Se Jazzy 0.2.13 soffre del blocco del router (#1126) sul Pi: benchmark 4, lasciato girare ore.
- Rapporti di compressione reali di RVL/PNG sulla depth della D455: benchmark 2.
- Tailscale e multicast: leggere la documentazione Tailscale, o `ros2 multicast receive/send`
  attraverso il tunnel.

---

## A5 — Container GPU remoto

### Conclusione provvisoria

Servono **immagini separate, non una sola**: (1) percezione a runtime con ROS 2, (2) addestramento
(Isaac Lab "kitless" con Newton/MJWarp, oppure MuJoCo Playground), (3) opzionale, Isaac Sim. Un solo
driver sull'host le serve tutte, perché ogni immagine porta il proprio CUDA in user space; oggi il
driver da installare è la serie **595** (minimo 580). La soglia che decide tutto è l'architettura
della GPU: **CUDA 13 esclude tutto ciò che precede Turing** (GTX 10xx e più vecchie), Isaac ROS chiede
Ampere (RTX 30xx) con 8 GB, Isaac Sim chiede una RTX 4080 da 16 GB. Host Linux nativo è l'unico caso
pienamente supportato; WSL2 regge PyTorch, Warp e MJWarp ma non è menzionato né da Isaac ROS né da
Isaac Sim.

### Candidati (stack software, stato verificato)

| Stack | Versione e data | Licenza | Requisiti dichiarati | ROS 2 | Fonte |
|---|---|---|---|---|---|
| NVIDIA Container Toolkit | v1.20.3, 14/12/2026 | Apache-2.0 | driver NVIDIA sull'host; Docker, containerd, CRI-O o Podman | — | [V] |
| Isaac ROS | 5.2.0, 18/12/2026 | Apache-2.0 il codice, binari NVIDIA [R] | x86_64 Ubuntu 24.04, GPU **Ampere o superiore, 8 GB**, driver 595+ (altrove nella stessa pagina: 580+), CUDA 13.2+ (altrove: 13.0+), 32 GB di disco; Jetson Orin/Thor con JetPack 7.2.1 | **solo Lyrical** | [V] |
| Isaac Sim | 6.3.0, 18/12/2026 | proprietaria NVIDIA + parti open [R] | minimo RTX 4080 16 GB, 32 GB RAM, 50 GB SSD; driver Linux 595.58.03, Windows 595.97; Ubuntu 24.04/26.04 o Windows 11; GPU senza RT core non supportate | non letto | [V] |
| Isaac Lab | 3.1.0, 19/12/2026 | BSD-3 [R] | Python 3.12, torch 2.11.0 + CUDA 13.0, GPU Turing o superiore; Ubuntu 22.04+, Windows 11; **gira senza Isaac Sim** (Newton) | — | [V] |
| MuJoCo + MJX | 4.2.x, 16/12/2026 | Apache-2.0 | Python ≥ 3.11, `jax`/`jaxlib`; extra `warp-lang==1.20.0` | — | [V] |
| MuJoCo Warp (MJWarp) | v4.2.0, 16/12/2026 | Apache-2.0 | `warp-lang>=1.20`; GPU NVIDIA per andare veloce, CPU per debug | — | [V] |
| NVIDIA Warp | v1.20.1, 12/12/2026 | Apache-2.0 [R] | wheel con CUDA Toolkit 13.4, **driver R580+, GPU Turing (`sm_75`)+**; wheel `+cu12` a parte | — | [V] |
| Newton | v1.9.0, 10/12/2026 | Apache-2.0 | via Warp | — | [V] |
| PyTorch | v2.16.0, 17/12/2026 | BSD-3 [R] | versioni CUDA dei wheel non rilette | — | [V] solo versione |
| JAX | 0.12.2, 21/12/2026 | Apache-2.0 [R] | — | — | [V] solo versione |
| `elevation_mapping_cupy` | v2.2.0, 20/07/2026, ramo `ros2` | MIT | CuPy + CUDA; la documentazione d'installazione cita ancora CUDA 10.2-11.6, quindi è vecchia | Jazzy (sorgente) | [V] |

### Analisi

**Compatibilità nello stesso container: no, e non conviene provarci.**
- Isaac Lab fissa `torch 2.11.0`; PyTorch corrente è 2.16.0 [V]. MJX fissa `warp-lang==1.20.0`,
  Isaac Lab documenta Warp 1.17 [V]. Pin diversi sulla stessa libreria: ambienti separati.
- Isaac ROS porta una distro ROS completa (Lyrical su Ubuntu 24.04, da un proprio repository apt
  "Isaac ROS Buildfarm" [V]); l'immagine di Isaac Sim 6.3 è basata su Ubuntu 26.04 [V]; l'immagine
  kitless di Isaac Lab è Ubuntu 24.04 + Python 3.12 senza ROS [V].
- L'addestramento è un lavoro a lotti che occupa tutta la GPU; la percezione a runtime è un servizio
  che deve rispondere. Sulla stessa GPU si disturbano: immagini separate permettono almeno di
  fermare l'una quando gira l'altra [S].
- Ciò che **è** condiviso: driver dell'host e toolkit. Un driver 595 soddisfa tutte le righe della
  tabella [S, dall'incrocio dei minimi dichiarati].

**Isaac ROS su x86 con GPU discreta non-Jetson: sì**, è una piattaforma elencata ("x86_64 … Ampere
or higher NVIDIA GPU Architecture with 8 GB RAM or higher") [V]
(https://nvidia-isaac-ros.github.io/getting_started/requirements.html). Tre modi d'isolamento:
Docker (raccomandato), virtual environment, bare metal [V]. Due avvertenze dalle release notes [V]:
la 5.0 dichiara che l'esempio RealSense di nvblox **non integra i frame della D455** (mappe vuote),
e la 5.1/5.2 ripetono un limite "D455 … `Invalid topic name`" con `rmw_fastrtps_cpp` 9.4.9. Sono
proprio la nostra camera: da rileggere per intero prima di puntare su nvblox. `isaac_ros_visual_slam`
è stato rinominato `isaac_ros_cuvslam` nella 5.0 [V]. Quale distro usasse la serie 4.x non l'ho
letto in modo esplicito (la 4.0.0 dichiara "JetPack 7.0 / Ubuntu 24.04 on CUDA 13.0" [V]; che fosse
Jazzy è [R]).

**NVIDIA Container Toolkit.** Installazione da repository apt NVIDIA, pacchetti
`nvidia-container-toolkit`, `nvidia-container-toolkit-base`, `libnvidia-container-tools`,
`libnvidia-container1` fissati a 1.20.3-1; poi `sudo nvidia-ctk runtime configure --runtime=docker`
e `sudo systemctl restart docker` [V]. **CDI** (Container Device Interface, il modo standard di
dichiarare i device a un runtime): generazione supportata dalla 1.12.0, **automatica dalla 1.18.0**
con il servizio `nvidia-cdi-refresh` che scrive `/var/run/cdi/nvidia.yaml` a ogni installazione o
aggiornamento di toolkit e driver e a ogni riavvio; manuale con
`sudo nvidia-ctk cdi generate --output=/var/run/cdi/nvidia.yaml` [V]. La pagina mostra la sintassi
`--device nvidia.com/gpu=all` per Podman e, per Docker,
`--runtime=nvidia -e NVIDIA_VISIBLE_DEVICES=nvidia.com/gpu=all` [V]; `--gpus all` resta la forma
classica [R]. Problema noto: con cgroup driver systemd i container possono perdere la GPU dopo un
`systemctl daemon-reload` [V].

**Linux contro Windows + WSL2.**
- *Linux nativo (Ubuntu 24.04)*: è la piattaforma di riferimento di Isaac ROS, Isaac Sim e Isaac Lab
  [V]. Nessuna riserva.
- *Windows 11 + WSL2*: CUDA su WSL2 è supportato per GeForce/RTX in modalità WDDM; il driver si
  installa **solo su Windows**, mai dentro WSL; Docker funziona "with the latest NVIDIA Container
  Toolkit, using Docker CLI or Docker Desktop" [V]
  (https://docs.nvidia.com/cuda/wsl-user-guide/index.html). Limiti dichiarati [V]: memoria pinned
  limitata ("some deep learning training workloads can exceed this limit"), NVML incompleto,
  niente interoperabilità OpenGL-CUDA, in Docker multi-GPU solo `--gpus all`. Isaac Sim: il
  container è "only supported on Linux" e la pagina dei requisiti non nomina WSL2 [V]; Isaac ROS non
  nomina WSL2 [V]. Quindi su WSL2: PyTorch, Warp, MJWarp, `elevation_mapping_cupy` plausibili [S];
  Isaac ROS e Isaac Sim **non supportati finché non provati**. Isaac Sim e Isaac Lab girano invece
  su Windows 11 nativo [V], ma senza ROS 2 comodo.
- Rete sotto WSL2: di default è dietro NAT, quindi il robot non raggiunge il container [R]; con
  Zenoh basta che sia il container a connettersi al robot (A4). Il multicast DDS attraverso quel NAT
  non passa [R].

### Requisiti minimi per fascia di GPU

Il modello non è noto, quindi per casi. Le soglie sono [V] (minimi dichiarati); l'attribuzione delle
famiglie commerciali alle architetture è [R].

| Fascia | Cosa gira | Cosa no |
|---|---|---|
| Precedente a Turing (GTX 10xx, serie 900) | solo stack vecchi con CUDA 12 (wheel Warp `+cu12`, PyTorch più vecchi); tutto da verificare | CUDA 13, Isaac Lab 3.1 di default, Isaac ROS, Isaac Sim |
| Turing (RTX 20xx, GTX 16xx), 6-8 GB | PyTorch, Warp, MJWarp, Newton, Isaac Lab kitless headless, `elevation_mapping_cupy` | Isaac ROS (chiede Ampere), Isaac Sim |
| Ampere o superiore (RTX 30xx+), ≥ 8 GB | tutto il precedente + **Isaac ROS** (cuVSLAM, nvblox) | Isaac Sim sotto i 16 GB |
| RTX 4080 16 GB o superiore, 32 GB RAM | tutto, incluso **Isaac Sim 6.3** | — |

Quanti ambienti paralleli di addestramento stanno in 8 GB per un esapode a 18 giunti non è
dichiarato da nessuna fonte ("needs depend on the task" [V]): è dell'area D e va misurato.

### Raccomandazione

- Host: Ubuntu 24.04 nativo, driver serie 595, Docker Engine ≥ 26 (versione provata da Isaac Lab
  [V]), NVIDIA Container Toolkit 1.20.3 con CDI automatico.
- Immagine `hexy-perception`: stessa distro ROS del robot + `rmw_zenoh_cpp` + i nodi GPU.
  Se la GPU è Ampere+ e si sceglie Isaac ROS, la base è l'immagine di Isaac ROS e **la distro è
  Lyrical** (vedi A6).
- Immagine `hexy-train`: Isaac Lab kitless oppure MuJoCo Playground; nessun ROS dentro.
- Isaac Sim solo se la GPU è da 16 GB e serve davvero il rendering fotorealistico.
- Riserva per host Windows: WSL2 con le sole immagini PyTorch/Warp, oppure dual boot.

### Controindicazioni

- Le pagine di Isaac ROS sono incoerenti tra loro su driver (595+ e 580+), CUDA (13.2+ e 13.0+) e
  JetPack (7.2.1 e 7.1) [V]: segno di documentazione aggiornata a metà.
- Isaac Sim chiede accesso a internet verso un bucket S3 per gli asset [V] e l'accettazione della
  licenza NVIDIA (`ACCEPT_EULA=Y` nel file `.env.base` di Isaac Lab [V]): da valutare se un uso
  commerciale è in vista.
- Una sola GPU per addestramento e percezione: non contemporaneamente.

### Dipendenze dai dati mancanti

Modello della GPU (tabella sopra), sistema dell'host (Linux o Windows), accettazione di licenze
proprietarie NVIDIA, RAM dell'host (32 GB minimo per Isaac Sim).

### Incognite e come verificarle

- GPU e driver: `nvidia-smi --query-gpu=name,memory.total,driver_version --format=csv` sull'host.
- Toolkit: `docker run --rm --gpus all ubuntu:24.04 nvidia-smi`.
- Isaac ROS sotto WSL2: non documentato; unica verifica è provarlo.
- Versioni CUDA dei wheel di PyTorch 2.16: non rilette (pytorch.org).

---

## A6 — Quale distro ROS 2

### Conclusione provvisoria

Le candidate reali sono due: **Jazzy** (dov'è il robot, EOL maggio 2029) e **Lyrical** (LTS corrente,
EOL maggio 2031). Kilted è EOL, Humble muore a maggio 2027, Rolling non ha Nav2 né grid_map. Tutti i
pacchetti dell'elenco con un rilascio binario lo hanno **su entrambe, amd64 e arm64**; quelli che
mancano (micro-ROS agent, OpenVINS, elevation_mapping) mancano ovunque. L'unico pacchetto che
discrimina è **Isaac ROS, oggi solo Lyrical**. Raccomandazione: **restare su Jazzy adesso**, perché
funziona ed è misurato, e fare subito una prova di build a tempo limitato su Lyrical; **passare a
Lyrical in un colpo solo, robot e container insieme**, prima di integrare Nav2 e SLAM, se la GPU è
Ampere+ e Isaac ROS entra nel piano. **Non mescolare distro** ai due capi del Wi-Fi.

### Calendario [V]

Fonte: `source/Releases.rst` di `ros2/ros2_documentation` e `ros/rosdistro/index-v4.yaml`.

| Distro | Rilascio | EOL | Stato in rosdistro | Ubuntu Tier 1 |
|---|---|---|---|---|
| Humble Hawksbill | 23/05/2022 | maggio 2027 | active | 22.04 |
| Jazzy Jalisco | 23/05/2024 | maggio 2029 | active | 24.04 |
| Kilted Kaiju | 23/05/2025 | **30/11/2026** | **end-of-life** | 24.04 |
| Lyrical Luth | 22/05/2026 | maggio 2031 | active | **26.04**; 24.04 è Tier 3 (solo da sorgente), supportata fino al 01/06/2029 |
| Rolling Ridley | continuo | — | rolling | 26.04 |
| Makoa Mata-mata | maggio 2027 | dicembre 2028 | futura, non LTS | da definire |

Lyrical: C++20 minimo, Python 3.12-3.14, su Ubuntu 26.04 CMake 4.2.3, Python 3.14.3, Qt 6.10,
OpenCV 4.10, PCL 1.15.1 [V] (`Releases/lyrical/supported-platforms.rst`).

### Matrice pacchetto x distro

Legenda: **apt** = binario presente oggi sia su amd64 sia su arm64 nell'indice di
`packages.ros.org`, con la versione [V]; **src** = solo da sorgente; **—** = non disponibile. In
Rolling gli indici `resolute` non contengono pacchetti `ros-rolling-*` (0 risultati [V]): la colonna
Rolling riporta quindi solo la presenza in `rolling/distribution.yaml`.

| Pacchetto | Humble (22.04) | Jazzy (24.04) | Kilted (EOL) | Lyrical (26.04) | Rolling |
|---|---|---|---|---|---|
| `realsense2_camera` / `librealsense2` | apt 4.59.2 / 2.59.2 | apt 4.59.2 / 2.59.2 | apt 4.59.2 | apt 4.59.2 / 2.59.2 | in rosdistro |
| `rtabmap_ros` | apt 0.23.13 | apt 0.23.13 | apt 0.23.13 | apt 0.23.13 | in rosdistro |
| Nav2 (`navigation2`) | apt 1.1.20 | apt 1.3.14 | apt 1.4.2 | apt 1.5.4 | **assente** |
| `grid_map` | apt 2.0.1 | apt 2.2.2 | apt 2.4.0 | apt 2.5.1 | **assente** |
| `elevation_mapping` (CPU, ANYbotics) | — | — | — | — | — |
| `elevation_mapping_cupy` | src (fork IIT) | **src**, ramo `ros2`, v2.2.0 | src, non dichiarato | src, non dichiarato | — |
| `robot_localization` | apt 3.5.5 | apt 3.8.4 | apt 3.9.5 | apt 3.11.0 | in rosdistro 4.0.0 |
| `rmw_zenoh_cpp` | apt 0.1.11 | apt 0.2.13 (senza tier) | apt 0.6.10 (Tier 1) | apt 0.10.9 (Tier 1) | in rosdistro 0.14.3 |
| Isaac ROS | — (serie 3.2, chiusa a dicembre 2025 [R]) | — nella serie corrente (4.x: non verificato) | — | **apt NVIDIA per Ubuntu 24.04**, 5.2.0 | — |
| OpenVINS | src | src, **non supportato a monte** | src | src, non dichiarato | — |
| micro-ROS agent | src (ramo `humble`) | src (ramo `jazzy`) | src (ramo `kilted`) | src (ramo `lyrical`) | src |
| `micro_ros_msgs` | apt 1.0.0 | apt 1.0.0 | apt 1.0.0 | apt 1.0.0 | in rosdistro |
| `ros2_control` | apt 2.54.4 | apt 4.50.0 | apt 5.21.0 | apt 6.14.0 | in rosdistro 6.14.0 |
| `foxglove_bridge` | apt 3.6.3 | apt 3.7.1 | apt 3.6.3 | apt 3.7.0 | in rosdistro |
| BehaviorTree.CPP (`behaviortree_cpp`) | apt 4.11.1 | apt 4.11.2 | apt 4.11.1 | apt 4.11.2 | in rosdistro |
| image_transport compressed / compressedDepth | apt 2.5.5 | apt 4.0.7 | apt 5.1.3 | apt 6.2.6 | in rosdistro |
| `zstd_image_transport` | — | apt 4.0.7 | apt 5.1.3 | apt 6.2.6 | in rosdistro |
| `ffmpeg_image_transport` | apt 3.0.5 | apt 3.0.6 | apt 3.0.5 | apt 3.0.5 | in rosdistro |
| `point_cloud_transport` + plugin | apt 1.0.24 | apt 4.0.10 | apt 5.1.9 | apt 5.4.4 | in rosdistro |

Note alla matrice:
- `elevation_mapping` di ANYbotics è **archiviato** dal 4 novembre 2024 [V]; non ha mai avuto un
  rilascio in rosdistro per ROS 2 [V, assente da tutti i `distribution.yaml`].
- `elevation_mapping_cupy`: il `package.xml` sul ramo `main` dipende da `catkin`, `roscpp`, `rospy`
  [V]. La release v2.2.0 punta al ramo `ros2` ed è intitolata "ROS 2 Jazzy GPU correctness and
  throughput" [V]. Esiste un fork IIT per Humble (`iit-DLSLab/elevation_mapping_gpu_ros2`, push
  27/11/2026) e un progetto CPU alternativo, `Ikhyeon-Cho/FastDEM` (C++17, 213 stelle, push
  04/09/2026) [V, solo metadati]: da valutare nell'area C.
- OpenVINS: ultimo push 30/11/2025, ultima release v2.7 del 2023, issue "Ros2 jazzy compatibility"
  (#556) aperta il 25/09/2026 e "Added support for ROS2 Jazzy and Ubuntu 24.04" (#500) ancora aperta
  [V]. **Licenza GPL-3.0** [V]: con un uso commerciale non escluso, è un vincolo serio per l'area B.
- micro-ROS agent: nessun pacchetto `ros-*-micro-ros-agent` in nessun indice [V]; rami per ogni
  distro, il default è `lyrical` [V].
- Isaac ROS non è in rosdistro: ha un repository apt proprio [V].
- Le versioni apt di Kilted non riceveranno più aggiornamenti.

### Analisi: Jazzy contro Lyrical per questo robot

**Jazzy.** Tutto ciò che il robot usa è già costruito e misurato lì (Ubuntu 24.04 in container,
`realsense2_camera` 4.59.1, vcpkg con CMake di Kitware) [V] (`CLAUDE.md`, contesto). Ha ancora due
anni e cinque mesi di supporto. `elevation_mapping_cupy` v2.2.0 la dichiara. Contro: `rmw_zenoh`
senza tier e fermo alla serie 0.2; **Isaac ROS corrente escluso**.

**Lyrical.** LTS fino al 2031, `rmw_zenoh` Tier 1, Isaac ROS 5.x. Contro, tutti da verificare con
una build: il workspace passa a Ubuntu 26.04 con CMake 4.2 e Python 3.14 [V, versioni]; la regola
del repository "CMake di Kitware + `VCPKG_FORCE_SYSTEM_BINARIES=1`" nasce da CMake 3.28 troppo
vecchio e su 26.04 va ripensata [S]; librealsense con backend RSUSB va ricompilato; il baseline di
vcpkg fissato potrebbe non costruire con CMake 4 [S]. `doc/docker.md` dichiara che il cambio è un
argomento di build (`ROS_DISTRO=… docker compose build`) [V]; che funzioni davvero con Lyrical non è
stato provato da nessuno.

**Robot e container remoto su distro diverse: sconsigliato.**
- La posizione dei manutentori: "In ROS 2, we don't guarantee communication between different
  distributions. While some middleware might still support it, `rmw_zenoh` does not" [V] (issue #569,
  commento del 22/03/2025). Tra Humble e le successive è **rotto di sicuro**: da Iron i type hash
  entrano nelle key expression e i messaggi vengono scartati in silenzio [V] (README, "Known
  Issues").
- Tra Jazzy e Lyrical entrambe hanno i type hash e lo stesso commit di Zenoh [V], quindi *potrebbe*
  funzionare per i messaggi la cui definizione non è cambiata [S]; ma `rmw_zenoh` è 0.2 da un lato e
  0.10 dall'altro, e le issue #1075/#1076 mostrano che le versioni nuove hanno cambiato i token di
  discovery in modo incompatibile con i subscriber "legacy" [V]. Fallimento tipico: i topic si
  vedono, i dati non arrivano, nessun errore.
- Se proprio servisse (robot Jazzy, Isaac ROS Lyrical): la strada meno rischiosa è
  `zenoh-bridge-ros2dds` ai due capi, che ragiona per nome di tipo DDS [R], limitando i topic
  condivisi a messaggi standard (`sensor_msgs`, `nav_msgs`, `tf2_msgs`). Da provare, non da
  assumere.

### Raccomandazione

1. **Oggi: restare su Jazzy.** Nessun pacchetto dell'elenco manca su Jazzy e non su Lyrical, tranne
   Isaac ROS.
2. **Subito, a costo basso:** benchmark 5 (build di prova su Lyrical). Se passa, migrare prima di
   costruire sopra Nav2/SLAM: una migrazione dopo costa di più.
3. **Regola:** robot e container remoto sempre sulla stessa distro e sulla stessa versione di
   `rmw_zenoh`; l'immagine remota si costruisce dallo stesso `ROS_DISTRO` del robot.
4. Riserva: Jazzy ovunque, percezione GPU senza Isaac ROS (`elevation_mapping_cupy` v2.2.0,
   RTAB-Map, PyTorch), rivalutazione a metà 2027.

**Conflitto da riportare nella sintesi:** Isaac ROS (solo Lyrical) contro robot (Jazzy) contro
`elevation_mapping_cupy` (dichiarato solo Jazzy). Non esiste oggi una distro in cui tutti e tre sono
dichiarati supportati dai rispettivi autori.

### Dipendenze dai dati mancanti

- GPU inferiore ad Ampere o sotto gli 8 GB → Isaac ROS è fuori comunque → nessuna ragione forte per
  lasciare Jazzy.
- GPU Ampere+ → Isaac ROS è un'opzione → Lyrical diventa la scelta coerente.
- Quale LattePanda: irrilevante per la distro (amd64 e arm64 hanno gli stessi binari [V]).

### Incognite e come verificarle

- Il workspace compila su Lyrical / Ubuntu 26.04? Benchmark 5.
- Jazzy ↔ Lyrical via `rmw_zenoh` funziona per `sensor_msgs/Image`? Benchmark 6.
- Che distro usava Isaac ROS 4.x: rileggere le release notes 4.0.0 per intero.
- `elevation_mapping_cupy` su Lyrical: nessuna dichiarazione; va costruito.

---

## Benchmark proposti (non eseguiti: più ricercatori condividono questo Pi)

Tutti da lanciare in container di prova, non in `hexapod` né `hexapod-dev`, con la camera libera.

1. **Latenza e perdita, Zenoh contro Cyclone, immagini sul Wi-Fi.** Sul robot, poi sull'host:
   ```sh
   # robot
   export RMW_IMPLEMENTATION=rmw_zenoh_cpp   # poi ripetere con rmw_cyclonedds_cpp
   ros2 run rmw_zenoh_cpp rmw_zenohd &
   ros2 launch realsense2_camera rs_launch.py camera_namespace:=/ camera_name:=d455
   # host remoto
   export RMW_IMPLEMENTATION=rmw_zenoh_cpp
   export ZENOH_CONFIG_OVERRIDE='mode="client";connect/endpoints=["tcp/<IP_ROBOT>:7447"]'
   ros2 topic hz  /d455/color/image_raw/compressed --window 300
   ros2 topic bw  /d455/color/image_raw/compressed
   ros2 topic delay /d455/color/image_raw/compressed --window 300   # richiede orologi allineati (chrony)
   ```
   Ripetere a 1 m e a 10 m dall'access point, e con `ROS_STATIC_PEERS=<IP>` per Cyclone.
2. **Banda e CPU reali dei codec della depth.**
   ```sh
   ros2 param set /d455 depth.image_rect_raw.compressedDepth.format rvl   # poi png, png_level 1
   ros2 topic bw /d455/depth/image_rect_raw/compressedDepth
   pidstat -u -p "$(pgrep -f realsense2_camera_node)" 1 30
   ```
   (Il nome esatto del parametro va letto con `ros2 param list /d455 | grep compressedDepth`.)
3. **Perdita di pacchetti controllata**, sull'interfaccia dell'host remoto:
   ```sh
   sudo tc qdisc add dev <IF> root netem loss 2% delay 20ms 10ms
   # ripetere il benchmark 1, poi
   sudo tc qdisc del dev <IF> root
   ```
4. **Tenuta del router** (issue #1126): lasciare il benchmark 1 in funzione 4 ore con
   `ros2 topic hz` in registrazione; esito negativo se la frequenza va a zero senza che il nodo
   camera sia morto.
5. **Build di prova su Lyrical**, in una copia del repository fuori dal workspace:
   ```sh
   docker buildx build --platform linux/arm64 --build-arg ROS_DISTRO=lyrical \
     -f docker/Dockerfile -t hexapod:lyrical-test .
   ```
   Registrare il primo errore: è la misura del costo della migrazione.
6. **Jazzy ↔ Lyrical**: `ros2 run demo_nodes_cpp talker` in un container `ros:jazzy`,
   `listener` in un container `ros:lyrical`, entrambi con `rmw_zenoh_cpp` e un router; poi lo stesso
   con `image_tools cam2image` / `showimage`.
7. **Costo di Tailscale**: `iperf3 -c <IP_LAN_ROBOT> -t 30` contro `iperf3 -c <IP_TAILSCALE_ROBOT>
   -t 30`, con `pidstat -u -C tailscaled 1 30` sul Pi.
8. **Encoder del LattePanda**, quando il modello sarà noto: `vainfo | grep -E "H264|HEVC"`.
9. **GPU dell'host**: `nvidia-smi --query-gpu=name,memory.total,driver_version --format=csv` e
   `docker run --rm --gpus all ubuntu:24.04 nvidia-smi`.

## Vincoli per le altre aree

- **Distro**: Jazzy oggi; possibile passaggio a Lyrical (Ubuntu 26.04) tutto insieme. Nessuna area
  deve dipendere da Kilted, Humble o Rolling. Nessuna area deve assumere distro diverse su robot e
  container.
- **RMW**: `rmw_zenoh_cpp` come ipotesi di lavoro; `ROS_STATIC_PEERS` e
  `ROS_AUTOMATIC_DISCOVERY_RANGE` non valgono più. Chi scrive launch file non deve dare per scontato
  Fast DDS.
- **Area B (percezione)**: sul Wi-Fi passano 25-40 Mbit/s [S] per colore + depth a 15 Hz; depth solo
  lossless (RVL); niente depth in H.264/H.265. OpenVINS è GPL-3.0 e non supporta Jazzy a monte.
  Isaac ROS 5.x: solo Lyrical, GPU Ampere+ 8 GB, limiti dichiarati con la D455 in nvblox.
- **Area C (terreno)**: `elevation_mapping` CPU è archiviato e solo ROS 1; `elevation_mapping_cupy`
  esiste per ROS 2 solo sul ramo `ros2` (v2.2.0, Jazzy) e solo da sorgente; `grid_map` e Nav2 hanno
  binari su Jazzy e Lyrical, non su Rolling.
- **Area D (locomozione/addestramento)**: Isaac Lab 3.1 gira senza Isaac Sim (Newton, MJWarp) su GPU
  Turing+; Isaac Sim chiede RTX 4080 16 GB. Immagine di addestramento separata da quella ROS.
- **Area G (dashboard)**: `foxglove_bridge` 3.7.x ha binari su Jazzy e Lyrical;
  `foxglove_compressed_video_transport` mette H.264 nel grafo ROS; MediaMTX v1.23.0 resta il canale
  WebRTC. Encoder hardware del Pi 4: uno solo.
- **Sicurezza (altro ricercatore)**: nessun anello di controllo attraverso il Wi-Fi; il router
  Zenoh è un nuovo processo critico sul robot.

## Non verificato (elenco esplicito)

- Comportamento di Tailscale con il multicast: [R].
- Licenze di Zenoh, Cyclone DDS, Isaac ROS, Isaac Sim, Isaac Lab, Warp, PyTorch, JAX: non rilette.
- Distro ROS della serie Isaac ROS 4.x; distro ROS supportate dal bridge di Isaac Sim 6.3.
- Codec Quick Sync dei LattePanda; chip e prestazioni Wi-Fi del Pi 4 (`iw` non disponibile nella
  sessione).
- Rapporti di compressione e costi CPU di JPEG/PNG/RVL: tutte stime.
- Limitazione di frequenza per topic in `zenoh-bridge-ros2dds`.
- Varianti CUDA dei wheel di PyTorch 2.16.
- Roaming tra access point: nessuna fonte trovata per nessun middleware.

## Fonti

Tutte consultate il 25/12/2026.

| URL | Tipo | Cosa ne ho ricavato |
|---|---|---|
| https://github.com/ros/rosdistro (`index-v4.yaml`, `{humble,jazzy,kilted,lyrical,rolling}/distribution.yaml`) | repository ufficiale | stato delle distro, versioni rilasciate di ogni pacchetto |
| http://packages.ros.org/ros2/ubuntu/dists/{jammy,noble,resolute}/main/binary-{amd64,arm64}/Packages.gz | indice apt ufficiale | presenza reale dei binari per architettura |
| https://github.com/ros2/ros2_documentation (`source/Releases.rst`, `Releases/lyrical/supported-platforms.rst`, `Developer-Tools/Launch/Improved-Dynamic-Discovery.rst`, `…/Working-with-Zenoh.rst`) | documentazione ufficiale (sorgente) | date di rilascio ed EOL, tier di Lyrical, RMW di default, variabili di discovery non supportate da Zenoh |
| https://reps.openrobotics.org/rep-2000/ | REP ufficiale | tier di piattaforme e RMW per Humble, Jazzy, Kilted |
| https://github.com/ros2/rmw_zenoh (README, `zenoh_cpp_vendor/CMakeLists.txt` rami `jazzy` e `lyrical`, issue #569, #672, #764, #845, #912, #977, #1075, #1076, #1120, #1126) | repository e issue | configurazione multi-host, SHM, versione di Zenoh, incompatibilità tra distro, limiti noti |
| https://github.com/eclipse-zenoh/zenoh, https://github.com/eclipse-zenoh/zenoh-plugin-ros2dds | repository | release 1.10.2, uso del bridge, requisito Cyclone |
| https://github.com/eclipse-cyclonedds/cyclonedds, https://github.com/eProsima/Fast-DDS | repository | versioni e stato di manutenzione |
| https://github.com/introlab/rtabmap_ros (README, "Recommended DDS") | repository | misure 17,5 / 26 / 27 Hz, `LARGE_DATA`, distro supportate |
| https://github.com/ros-perception/image_transport_plugins (ramo `jazzy`, sorgenti dei publisher) | repository | formati e parametri di `compressed`, `compressedDepth` (png, rvl), `zstd` |
| https://github.com/ros-misc-utilities/ffmpeg_image_transport, …/ffmpeg_encoder_decoder, …/foxglove_compressed_video_transport | repository | encoder supportati, assenza di un percorso a 16 bit |
| https://github.com/ros-perception/point_cloud_transport, …/point_cloud_transport_plugins | repository | stato di manutenzione |
| https://github.com/realsenseai/realsense-ros | repository | release 4.59.2, `image_transport` disabilitato con lifecycle node |
| https://arxiv.org/abs/2309.07496 | paper (arXiv, rivista) | benchmark indipendente DDS / Zenoh / MQTT su Wi-Fi e 4G, con i suoi limiti |
| https://arxiv.org/abs/2407.03091 | paper (arXiv) | confronto su rete mesh, solo abstract |
| https://arxiv.org/abs/2505.02734 | paper (arXiv) | solo citato dal motore di ricerca |
| https://www.microsoft.com/en-us/research/uploads/prod/2018/09/p100-wilson.pdf | paper (RVL) | solo dal risultato di ricerca: argomento contro la depth lossy |
| https://docs.nvidia.com/datacenter/cloud-native/container-toolkit/latest/install-guide.html | documentazione ufficiale | versione 1.20.3, installazione, configurazione di Docker |
| https://docs.nvidia.com/datacenter/cloud-native/container-toolkit/latest/cdi-support.html | documentazione ufficiale | CDI automatico dalla 1.18.0, comandi |
| https://docs.nvidia.com/cuda/wsl-user-guide/index.html | documentazione ufficiale | requisiti e limiti di CUDA su WSL2 |
| https://nvidia-isaac-ros.github.io/getting_started/requirements.html | documentazione ufficiale | requisiti di Isaac ROS, distro Lyrical |
| https://nvidia-isaac-ros.github.io/releases/index.html | release notes ufficiali | 5.0 → Lyrical, limiti con la D455, cronologia |
| https://docs.isaacsim.omniverse.nvidia.com/latest/installation/requirements.html | documentazione ufficiale | requisiti di Isaac Sim 6.3 |
| https://isaac-sim.github.io/IsaacLab/main/source/isaaclab/installation.html, https://github.com/isaac-sim/IsaacLab | documentazione e repository | Isaac Lab 3.1.0, Newton, kitless, pin di torch |
| https://github.com/google-deepmind/mujoco (`mjx/pyproject.toml`), https://github.com/google-deepmind/mujoco_warp, https://github.com/NVIDIA/warp | repository | versioni, dipendenze, requisiti di driver e GPU |
| https://github.com/leggedrobotics/elevation_mapping_cupy, https://github.com/ANYbotics/elevation_mapping | repository | ramo `ros2` e v2.2.0; archiviazione del pacchetto CPU |
| https://github.com/rpng/open_vins | repository | GPL-3.0, stato di Jazzy |
| https://github.com/micro-ROS/micro-ROS-Agent, …/micro_ros_setup | repository | rami per distro, nessun binario |
| https://github.com/foxglove/foxglove-sdk, https://github.com/bluenviron/mediamtx | repository | nuova sede di `foxglove_bridge`, versione di MediaMTX |
| `doc/camera-streaming.md`, `doc/docker.md`, `CLAUDE.md` (questo repository) | documentazione locale | misure sul Pi 4, encoder hardware, configurazione dei container |
