# G1 — Dashboard: adottare o estendere uno strumento esistente

Data di consultazione di tutte le fonti: **25 dicembre 2026**. Marcatori: **[V]** verificato sulla
fonte primaria, **[R]** riportato da terzi, **[S]** stima mia.

Ambito: solo strumenti esistenti (Foxglove, Lichtblick, Rerun e i minori). "Scrivere da zero" e le
librerie Rust per ROS 2 sono coperte da un altro ricercatore.

---

## 1. Conclusione provvisoria

- **Da usare subito: Foxglove (app desktop, piano Free) + `foxglove_bridge` 3.7.1 sul robot.** È
  l'unico dei tre che copre *senza scrivere codice di visualizzazione* tutti e tre i requisiti duri:
  overlay 2D e 3D sulla camera con modello di distorsione, URDF con mesh DAE animato da `JointState`,
  18 serie temporali. Il prezzo è la dipendenza da un prodotto chiuso, con account, i cui termini
  permettono a Foxglove di chiudere il piano gratuito senza preavviso.
- **Riserva con licenza libera: Lichtblick** (fork MPL-2.0 di Foxglove Studio, BMW). Stesso
  protocollo, stesse API di estensione di base, attivo, ma sviluppato di fatto da una persona e con
  meno modelli di camera. Va tenuto "caldo" come uscita di sicurezza: tutto ciò che si costruisce per
  Foxglove dal lato robot (bridge, schemi `foxglove.*`, MCAP) resta valido.
- **Rerun** è il più interessante come *base da estendere in Rust* (viewer incorporabile in un'app
  eframe, viste e visualizer custom), ma oggi ha tre ostacoli per questo robot: `Pinhole` **non
  gestisce la distorsione** (issue aperte dal 2023), API dichiaratamente instabili con breaking change
  quasi a ogni release settimanale, e nessun bridge ROS 2 live ufficiale e maturo.
- Non ho trovato **nessun benchmark indipendente** che confronti i tre su latenza video, fps o
  memoria. Ogni affermazione di prestazioni qui sotto è qualitativa o del fornitore: vanno misurate
  (sezione "Benchmark proposti").

---

## 2. Candidati

| Strumento | Ultima attività (verificata) | Licenza | Requisiti | Maturità | Esito |
|---|---|---|---|---|---|
| **Foxglove** (app) | 3.8.x, dicembre 2026; più patch a settimana | Proprietaria, closed source; piano Free | Desktop Linux (deb amd64 e arm64), web; account | Prodotto commerciale maturo | **Raccomandato subito** |
| `foxglove_bridge` (in `foxglove/foxglove-sdk`) | ros-v3.7.1, 15/12/2026 | MIT | ROS 2, C++ | Maturo | Componente lato robot |
| **Lichtblick** | v1.32.1, 17/12/2026; release circa mensili | MPL-2.0 | Desktop Linux/Win/macOS, web, Docker; Node 24 per compilare | Attivo, team minuscolo | **Riserva** |
| **Rerun** | 0.47.0, 16/12/2026; release circa settimanali | MIT / Apache-2.0 | Nativo (wgpu), web WASM; SDK Python/Rust/C++ | "Expect breaking changes" | Candidato per estensione in Rust |
| Rewire (bridge ROS 2 -> Rerun) | v0.18.0, 06/12/2026 | **Nessuna licenza, binario closed source** | Linux x86_64/aarch64, macOS | 9 mesi di vita, 1 autore, 36 stelle | Scartato come dipendenza |
| `rosbag2_storage_rrd` (Rerun) | push 16/11/2026 | Apache-2.0 | rosbag2 | "Experimental", 14 stelle | Da osservare |
| `rerun-io/cpp-example-ros2-bridge` | **archiviato** (ultimo push 24/07/2026) | Apache-2.0 | — | Esempio | Scartato: archiviato |
| RViz2 | push 24/12/2026 | BSD-3-Clause-Clear | ROS 2 + Qt sul PC; niente web | Maturo | Strumento di debug, non dashboard |
| `rviz_2d_overlay_plugins` | 1.4.3, 09/12/2026 | BSD-3-Clause | RViz2 | Mantenuto | Overlay di testo/HUD sulla vista 3D, non proiezione sulla camera |
| PlotJuggler | 4.2.3, 21/12/2026 | MPL-2.0 | Qt, desktop | Maturo | Ottimo complemento per le serie temporali; niente 3D/camera overlay |
| Vizanti | push 20/12/2026 (branch `ros2`) | BSD-3-Clause | rosbridge, browser | Hobbistico, nessuna release | Mission planner 2D per robot outdoor: non pertinente |
| rosboard | push 21/08/2026, nessuna release | NOASSERTION | Python, browser | Poco mantenuto | Scartato: niente overlay né URDF |
| roslibjs + ros3djs (+ rosbridge) | roslibjs 2.1.0 (03/2026); **ros3djs 1.1.0 del 2022** | BSD | Browser | ros3djs fermo | È "scrivere da zero" in web: altra area |
| Webviz (Cruise) | ultimo push 17/12/2022 | Apache-2.0 | — | **Abbandonato** | Scartato |
| `foxglove/studio` (open source) | **archiviato**, v2.9.0 del 18/07/2024 | — | — | Chiuso | Scartato: sostituito da Lichtblick |
| Viser | v1.1.1 (09/2026), push 20/12/2026 | Apache-2.0 | Python, browser | Attivo | Libreria 3D web da Python: per prototipi, non dashboard ROS |
| MeshCat | push 06/2026, release 2021 | MIT | three.js | Stabile, minimale | Solo 3D: scartato |
| Grafana | — | AGPL-3.0 [S, non verificato oggi] | Serve un database di serie temporali | Maturo | Solo telemetria storica; niente video/3D sincroni |
| Dear PyGui e simili | — | — | — | — | È "scrivere da zero": altra area |
| Open-RMF dashboard, Nav2 web UI | — | — | — | — | Gestione flotte / nessuna UI ufficiale Nav2: non pertinenti (non verificato oggi) |
| Formant e altri cloud | — | A pagamento | — | — | Scartati: a pagamento |

Tutte le date vengono da `gh api repos/...` eseguito oggi. [V]

---

## 3. Opzione 1 — Foxglove con estensioni TypeScript

### Piani e condizioni

- **Free, 0 $**: 3 utenti (developer seat), 5 dispositivi, 10 GB di storage, 1 progetto, 10 layout di
  organizzazione; **nessun layout personale**, nessun accesso remoto, nessun viewer incorporabile,
  niente comparison mode né cronologia dei layout. "Will remain free forever" nella FAQ. [V]
  <https://foxglove.dev/pricing>
- **Pro**: 20 $/mese più consumo; 3 developer seat inclusi poi 42 $/utente/mese; dispositivi oltre il
  quinto 20 $/mese; accesso remoto 300 min/dispositivo poi 0,05 $/min. **Academic** gratuito solo con
  email `.edu`/`.ac`. [V] stessa pagina.
- **Non verificato**: le celle "Desktop app", "Local extension development", "Community extensions",
  "User scripts" della colonna Free non sono leggibili dall'estrazione della pagina. La documentazione
  dice solo: "Installing local extensions requires a developer seat" [V]
  <https://docs.foxglove.dev/docs/visualization/extensions>; il piano Free include 3 developer seat,
  quindi le estensioni locali *dovrebbero* funzionare [S]. Da confermare aprendo la pagina in un
  browser.
- **Account e offline**: la modalità senza account ("standalone license") esiste ma la pagina è
  marcata Enterprise [V] <https://docs.foxglove.dev/docs/standalone-license>. Per l'app normale: un
  utente su ROS Discourse riferiva nel 2024 che l'app chiede il login al primo avvio e poi funziona
  offline [R, datato] <https://discourse.openrobotics.org/t/foxglove-2-0-integrated-ui-new-pricing-and-open-source-changes/36583>.
  La FAQ dei prezzi cita "the ability to use local files with no internet connectivity" [V]. Quanto a
  lungo l'app resti utilizzabile senza rete **non è documentato**.
- **Termini d'uso** (aggiornati al 28/05/2025) [V] <https://foxglove.dev/legal/terms>: licenza non
  esclusiva e non trasferibile; vietato il reverse engineering (3.3) e l'uso per costruire un prodotto
  concorrente (3.4(j)); i servizi gratuiti sono "AS-IS" e Foxglove può terminarli "in its sole
  discretion and for any or no reason", anche senza preavviso (2.5); i termini aggiornati valgono
  subito per i servizi gratuiti (12.5); Foxglove può usare i dati del cliente per "improve, train, and
  develop" i propri prodotti (6.2). L'uso commerciale sul piano Free non è vietato in modo esplicito.
- Il codice dell'app è chiuso dal 2024: `foxglove/studio` è archiviato. [V]

### Funzioni rispetto ai requisiti

- **Pannello Image** [V] <https://docs.foxglove.dev/docs/visualization/panels/image>:
  - immagini raw e compresse (webp, jpeg, png, avif) e video `foxglove.CompressedVideo` con **H.264,
    H.265, VP9, AV1**; anche `sensor_msgs/CompressedImage` con formato h264/h265/vp9/av1. Avvertenza
    ufficiale: il supporto dipende dall'hardware e dai brevetti, e "it may be impossible to guarantee
    that a video stream can be decoded with zero latency on all platforms". La decodifica hardware
    NVIDIA è disattivata di default.
  - **annotazioni 2D** `foxglove.ImageAnnotations` / `visualization_msgs/ImageMarker` in coordinate
    pixel, senza calibrazione;
  - **entità 3D sovrapposte all'immagine** quando è configurato un topic di calibrazione. Modelli di
    distorsione: `plumb_bob`, `rational_polynomial`, `kannala_brandt`, `fisheye62`; `equidistant` solo
    da `CameraInfo` ROS. **I topic 3D richiedono "Rectify" attivo**: l'immagine viene raddrizzata e il
    3D proiettato con il modello pinhole. Corretto geometricamente, ma si guarda l'immagine
    rettificata, non quella originale;
  - limiti dichiarati: gli overlay devono avere stesso `frame_id` e stesse dimensioni dell'immagine;
    la sincronizzazione bufferizza al massimo 250 timestamp.
- **Pannello 3D** [V] <https://docs.foxglove.dev/docs/visualization/panels/3d>: URDF caricato dal
  parametro `/robot_description`, da topic, URL (`package://`, `file://`, `http(s)://`) o file (solo
  desktop). Animazione tramite TF **oppure `JointState`**, con un vincolo: "Each joint states message
  must list every joint in the URDF"; i messaggi parziali non vengono fusi. Mesh: glTF (preferito),
  STL, **COLLADA**, OBJ. Depth image -> point cloud nel pannello (16UC1, 32FC1; compresso solo PNG a
  16 bit). `OccupancyGrid`, `GridMap`, `foxglove.Grid`, `PointCloud2`, point cloud compresse Draco.
  **USD: non menzionato.** Nota di prestazioni: ogni aggiornamento di una griglia ricostruisce la
  texture, circa 13 ns per cella; griglie 2000x2000 possono far perdere frame.
- **Estensioni** [V] <https://docs.foxglove.dev/docs/visualization/extensions>: TypeScript/JavaScript,
  pacchetto `.foxe`, scaffolding `npm init foxglove-extension@latest`. Possono registrare pannelli
  custom (sottoscrivono, pubblicano), message converter (di schema e di topic, questi ultimi con
  stato), topic alias, data loader in WASM, utilità per gli user script. L'installazione dal registry
  è solo desktop. Nessuna dichiarazione di stabilità dell'API nella pagina; nel changelog 3.8.0 le
  novità dell'API sono marcate "experimental" e non ho trovato rimozioni [V]
  <https://docs.foxglove.dev/changelog>.
- **Bridge** [V] <https://github.com/foxglove/foxglove-sdk/tree/main/ros/src/foxglove_bridge>: il
  bridge ROS 2 **si è spostato in `foxglove/foxglove-sdk`** (il vecchio repository
  `ros-foxglove-bridge` ora è solo ROS 1, in manutenzione: l'ipotesi "foxglove_bridge sta in
  ros-foxglove-bridge" è superata). Versione 3.7.1, MIT, C++, installabile con
  `sudo apt install ros-$ROS_DISTRO-foxglove-bridge`. Capability: `clientPublish`, `parameters`,
  `parametersSubscribe`, `services`, `connectionGraph`, **`assets`** (serve `package://...dae` al
  client, quindi le mesh dell'URDF arrivano senza installare nulla sul PC). Whitelist dei topic,
  QoS best-effort forzabile per topic, TLS, coda di 1024 messaggi per client con scarto dei più
  vecchi. Le immagini Docker ufficiali sono solo `linux/amd64`.
- **Foxglove SDK** (C++/Python/Rust, MIT, sdk/v0.34.0 del 18/12/2026, più release al mese) [V]:
  alternativa al bridge per pubblicare schemi `foxglove.*` e scrivere MCAP senza ROS.
- **Remote access / teleop**: gateway integrato nel bridge (`remote_access`, `device_token`,
  transcodifica video, compressione Draco delle point cloud) [V], ma **a pagamento** (Pro) [V].
  Sulla LAN non serve: ci si collega a `ws://<robot>:8765`.
- **rmw_zenoh**: il README del bridge non lo nomina [V]. Il bridge è un nodo `rclcpp`, quindi usa
  l'RMW configurato [S]; da provare.
- **MCAP**: formato di Foxglove (repository `foxglove/mcap`, MIT, attivo) [V]; replay nativo
  nell'app. La registrazione resta `ros2 bag record -s mcap`.

### Stabilità e prestazioni

- Cadenza: 3.8.0 il 15/12/2026 e tre patch entro dieci giorni; il changelog riporta la 3.8.3 con data
  26/12/2026, cioè domani rispetto a oggi: fuso orario o errore della pagina, lo segnalo. Dalla
  3.8.1 **non esistono più pacchetti Snap**; c'è un `.deb` arm64 per Linux. [V]
- Issue di memoria note lato SDK: una sola, chiusa (#1097, crescita di memoria in nodi `rclpy` con le
  capability dei parametri) [V]. L'app è chiusa: non esiste un tracker pubblico da interrogare.
- Limite strutturale: l'app è Electron/Chromium, quindi rendering WebGL e decodifica affidata al
  browser [S]. Nessun numero indipendente trovato.

---

## 4. Opzione 2 — Lichtblick

- **Chi lo mantiene**: copyright "BMW AG" (2024) e "Foxglove Technologies Inc." (2021-2024) nel file
  LICENSE; organizzazione `lichtblick-suite`, creata il 31/01/2024. [V]
  <https://github.com/lichtblick-suite/lichtblick>
- **Licenza**: MPL-2.0 (GitHub la riporta come NOASSERTION perché il file ha un'intestazione propria)
  [V]. Copyleft a livello di file: l'uso commerciale è permesso, le modifiche ai file MPL vanno
  ripubblicate.
- **Attività reale**: 1307 stelle, 780 fork, 105 issue aperte; 12 release nel 2026, circa una al mese
  [V]. Degli ultimi 100 commit (11-24 dicembre 2026): 44 dependabot, 22 bot, **33 di un solo
  sviluppatore** (`ctw-joao-luis`), 1 di un secondo [V]. I contributori storici in cima alla lista
  sono ex Foxglove. **Bus factor di fatto pari a uno**, e legato a un contratto esterno (prefisso
  `ctw`, verosimilmente Critical TechWorks, joint venture BMW [S]).
- **Divergenza da Foxglove**: parte dalla base di Studio 1.x del 2024. Per ricerca nel codice [V, con
  il limite dell'indice di GitHub]: presenti `CompressedVideo` e `h265`, `registerMessageConverter`,
  `registerTopicAliases`, `registerCameraModel` (modelli di camera custom via estensione),
  `rational_polynomial`; **assenti `kannala_brandt` e `fisheye62`**. Mancano per costruzione le
  funzioni cloud di Foxglove (accesso remoto, data platform) e quanto Foxglove ha aggiunto dopo il
  2024 (data loader WASM, miglioramenti di prestazioni del 3.x): non verificato voce per voce.
- **Compatibilità delle estensioni**: stessa origine dell'API e stessi punti di registrazione [V];
  che un `.foxe` scritto oggi per Foxglove 3.x si carichi in Lichtblick **non è verificato** e non è
  dichiarato nella documentazione.
- **Compatibilità con `foxglove_bridge` 3.x** (riscritto sull'SDK): **non verificata**.
- **Issue di prestazioni** [V]: #1569 aperta il 15/12/2026, "State Transitions panel keeps all live
  messages, memory and CPU grow without limit"; #514/#535 (2025) blocchi con file oltre 1 GB; il
  README avverte di problemi GPU su Ubuntu e suggerisce `LIBGL_ALWAYS_SOFTWARE=1`.
- **Fruibilità**: desktop, web, immagine Docker `ghcr.io/lichtblick-suite/lichtblick` servibile dal
  robot o dalla LAN; nessun account; telemetria spenta di default. [V]
- **Rischi del fork**: dipendenza dalle priorità di BMW (veicoli, non robot a zampe); resta indietro
  rispetto a Foxglove; chi mantiene può cambiare.

---

## 5. Opzione 3 — Rerun

- **Versione e cadenza**: 0.47.0 del 16/12/2026; da 0.39 (12/10) a 0.47 in nove settimane, cioè circa
  una minor a settimana [V]. 12 054 stelle.
- **Stabilità dichiarata**: README "Expect breaking changes!"; guida alla migrazione: "Rerun does not
  have a stable API yet, so most releases have breaking changes" [V]
  <https://rerun.com/docs/reference/migration>. La 0.47 elenca **undici** breaking change, fra cui il
  rinominare `serve_grpc()` in `serve_relay()`, del crate `re_grpc_client` in `re_relay_client` e due
  cambi specifici per i viewer Rust custom [V]. Compatibilità di `.rrd` tra versioni: la pagina non
  la dichiara; esiste `rerun rrd migrate` [V]. Il dominio è passato da rerun.io a rerun.com (redirect
  301) [V].
- **Estendibilità del viewer** (esempi in `examples/rust`) [V]:
  - `extend_viewer_ui`: il viewer incapsulato in una propria app `eframe`, con GUI `egui` propria;
  - `custom_view`: classi di vista nuove;
  - `custom_visualizer`: archetype custom + `VisualizerSystem` + renderer wgpu/WGSL, registrato nella
    vista 3D esistente;
  - `custom_callback`, `viewer_callbacks`: pannello di controllo che comanda un'app esterna;
  - limite: "in order to spawn a web viewer with these customizations applied, you have to build the
    web viewer of the version yourself. This is currently not supported outside of the Rerun
    repository" (issue #2337, aperta dal 2023). **Le estensioni Rust valgono quindi solo per il
    viewer nativo.**
  - novità 0.47, sperimentale: "custom web views", pagine HTML accanto alla registrazione che leggono
    i dati e comandano il viewer tramite `WebViewerClient`.
  - Non esiste un sistema di plugin caricabili: estendere significa compilare un proprio binario
    contro crate che cambiano ogni settimana. [S, dedotto dagli esempi]
- **Embedding web**: pacchetti npm `@rerun-io/web-viewer` e `@rerun-io/web-viewer-react` [V]. Memoria
  del viewer web: circa 2,3 GiB di default, massimo 4 GiB [V]. Uso su tablet: non verificato.
- **Blueprint**: layout definibili da codice (`rrb`) e salvabili; corrispondono al file `.rviz`. [V]
- **URDF** [V] `docs/content/convert/urdf.md`: importer integrato; mesh `.stl`, `.obj`, `.glb/.gltf`,
  **`.dae`**; `package://` risolto da `ROS_PACKAGE_PATH`/`AMENT_PREFIX_PATH` sulla macchina che
  carica; texture dei materiali non supportate, colori sì. **I giunti si animano inviando
  `Transform3D` con `parent_frame`/`child_frame`**: c'è l'helper `UrdfTree` (Python e Rust) per
  calcolarli dagli angoli. Esiste anche un importer MJCF.
- **Proiezione 3D->2D**: `Pinhole` ha `image_from_camera`, `resolution`, frame; **nessun coefficiente
  di distorsione** [V] <https://rerun.com/docs/reference/types/archetypes/pinhole>. Issue aperte:
  #2315 "Support fisheye projection and distortion" (2023, aggiornata 09/2026) e #2499 "Add support
  for Brown-Conrady Lens distortion" (2023, aggiornata 07/2026) [V]. Con una camera distorta bisogna
  rettificare l'immagine prima di inviarla, sul robot o sull'host.
- **Video**: `VideoStream` con H.264 e H.265; **tipo marcato unstable**, B-frame non supportati [V].
  AV1 in streaming: non verificato.
- **MCAP e ROS 2** [V] <https://rerun.com/docs/reference/mcap/message-formats>: lettura diretta di
  MCAP ROS 2 (non `.db3`, non ROS 1). Conversioni automatiche: `Image`, `CompressedImage`,
  `CameraInfo` -> `Pinhole`, `PointCloud2`, `TFMessage`, `PoseStamped`, `OccupancyGrid`, `Imu`,
  `BatteryState`, `Joy`... **`JointState` diventa `Scalars`**: va bene per i grafici, ma **non anima
  l'URDF**. `Marker`, `Path`, `ImageAnnotations`, `SceneUpdate` **non sono in tabella**: finiscono
  nella decodifica per reflection, senza visualizzazione. Rerun non scrive MCAP (non menzionato).
- **ROS 2 dal vivo**: la via ufficiale è scrivere un nodo proprio con l'SDK [V]
  `docs/content/integrations/ros2-nav-turtlebot.md`; in alternativa `rosbag2_storage_rrd`, che
  registra in `.rrd` e trasmette al viewer, ma è "Experimental... Expect breaking changes" [V]. Il
  bridge di esempio in C++ è archiviato [V].
- **Memoria e latenza** [V] <https://rerun.com/docs/visualize/performance>: limite di default 75 %
  della RAM (nativo); raggiunto il limite scarta i dati più vecchi; i dati `static` non vengono mai
  scartati. L'ingestione usa fino a circa 10 ms per frame. Limiti noti: molte entità (#7115, aperta),
  point cloud da milioni di punti (#1136, aperta). Issue di memory leak [V]: **#13062 aperta il
  07/12/2026** (chunk statici non referenziati), #12960 aperta (importer MCAP), #12772 e #12623
  chiuse nel 2026.
- **Open source contro commerciale**: SDK, Viewer, Rerun DB Local e formato RRD sono MIT/Apache-2.0;
  "Everything in this repository will stay open source and free". Il prodotto commerciale è Rerun DB
  (catalogo cloud multiutente), oggi per pochi design partner. [V] README.

### Rewire

Esiste [V] <https://github.com/rewire-run/rewire>: bridge ROS 2 -> Rerun in Rust, osservatore passivo
che parla DDS e Zenoh senza runtime ROS 2; 74 mappature di tipi; Linux x86_64 e aarch64. Ma: il
repository contiene solo packaging Nix e nessun file di licenza; il README dice "rewire is unfree" e
"Binaries come from this repository's releases; nothing is built from source" [V]. L'autore su ROS
Discourse (15/03/2026): "for now it'll remain closed-source" [V]
<https://discourse.openrobotics.org/t/rewire-stream-ros-2-topics-to-rerun-with-zero-ros-2-build-dependencies/53233>.
Un autore, 36 stelle, nove mesi di vita, nessun dato di prestazioni pubblicato. **Non adottabile come
dipendenza** di un progetto MIT con possibile uso commerciale: binario senza termini d'uso.

---

## 6. Confronto delle tre opzioni principali

| Criterio | Foxglove (Free) | Lichtblick | Rerun |
|---|---|---|---|
| Prestazioni misurate | Nessun dato indipendente | Nessun dato indipendente | Nessun dato indipendente; limiti noti dichiarati |
| Stabilità delle versioni | App: patch settimanali, aggiornamento spinto dal fornitore; API estensioni senza garanzie scritte | Release mensili, semver 1.x | Breaking change quasi a ogni release settimanale, per dichiarazione |
| Layout salvabili | Sì; sul Free solo 10 di organizzazione, nessuno personale | Sì, file locali | Sì (blueprint, anche da codice) |
| Pannelli custom | TypeScript, `.foxe` | TypeScript, stessa API di base | Rust, ricompilando il viewer; solo nativo |
| Overlay 2D sulla camera | `ImageAnnotations`, nativo | Idem | Entità 2D sullo stesso spazio immagine |
| 3D proiettato sulla camera con distorsione | **Sì** (4 modelli, su immagine rettificata) | Sì, meno modelli (plumb_bob, rational_polynomial) | **No**: solo pinhole ideale |
| URDF + mesh DAE | Sì, mesh servite dal bridge | Sì (da verificare con bridge 3.x) | Sì, importer integrato |
| Animazione dai 18 `JointState` | **Nativa** (tutti i giunti in ogni messaggio) | Nativa [S] | Solo via `Transform3D` calcolati da un nodo proprio |
| ROS 2 dal vivo | `foxglove_bridge` da apt | Stesso bridge (da verificare) | Nodo proprio, o plugin sperimentale |
| MCAP | Nativo | Nativo | Solo lettura |
| Video H.264/H.265/AV1 | Sì, tutti e tre + VP9 | H.264/H.265 presenti nel codice | H.264/H.265, tipo unstable |
| USD | No | No | No (URDF e MJCF) |
| Desktop Linux / web / tablet | Sì / sì / via browser [S] | Sì / sì (anche self-hosted) / via browser [S] | Sì / sì (WASM, 4 GiB max) / non verificato |
| Licenza | Proprietaria, account, revocabile | MPL-2.0 | MIT / Apache-2.0 |

### Limiti duri rispetto ai requisiti

- **Foxglove**: (1) chiuso, con account, piano gratuito revocabile; (2) "molto performante" non
  dimostrabile e non correggibile da noi, è Electron; (3) personalizzazione confinata a ciò che l'API
  delle estensioni espone: un pannello custom è un `<div>` proprio, non può disegnare *dentro* il
  pannello Image o 3D esistenti [S]; (4) il 3D sull'immagine obbliga alla vista rettificata;
  (5) ogni `JointState` deve contenere tutti i giunti dell'URDF.
- **Lichtblick**: (1) un solo sviluppatore attivo; (2) niente fisheye; (3) compatibilità con il
  bridge e con le estensioni attuali di Foxglove da provare; (4) stesse prestazioni di base
  Electron/WebGL, senza i miglioramenti del 3.x.
- **Rerun**: (1) nessuna distorsione; (2) `JointState` non anima l'URDF e `Marker`/`Path` non si
  vedono: serve un nodo di traduzione scritto da noi, che è lavoro ricorrente a ogni breaking change;
  (3) estensioni solo in Rust e solo nel viewer nativo, mentre lo sviluppatore non conosce Rust;
  (4) memory leak aperti a dicembre 2026.

Nota sul robot, valida per tutti e tre: i servo HXT12K non hanno feedback, quindi il modello 3D e i
grafici mostreranno gli angoli **comandati**, non quelli reali. E oggi i nomi dei giunti dell'URDF non
coincidono con quelli dei motori: serve comunque un nodo che pubblichi `joint_states` con i nomi
dell'URDF.

### Quale usare subito

Foxglove Free + `foxglove_bridge`. Lavoro richiesto sul robot: installare un pacchetto apt, pubblicare
`joint_states` completi, e per gli overlay pubblicare `foxglove.ImageAnnotations` (appoggi e percorso
già proiettati) oppure marker 3D nel frame giusto e lasciare la proiezione al pannello. Zero codice di
interfaccia. Regola di igiene per non restare intrappolati: **nessuna logica nel client** (niente user
script o estensioni indispensabili); tutto ciò che si disegna nasce da topic pubblicati dal robot e
finisce in MCAP. Così il passaggio a Lichtblick, o a una dashboard propria che parli lo stesso
protocollo WebSocket, costa poco.

Rerun va rivalutato se l'area "scrivere da zero" conclude per Rust: in quel caso il suo viewer è una
base seria, a patto di accettare di rettificare le immagini a monte e di inseguire le release.

---

## 7. Dipendenze dai dati mancanti

- **Servizi a pagamento accettati o no**: se no, niente accesso remoto Foxglove fuori dalla LAN;
  servirebbe una VPN propria. Sulla LAN la raccomandazione non cambia.
- **Uso commerciale futuro**: con Foxglove il piano Free non lo vieta in modo esplicito ma è
  revocabile; se l'uso commerciale diventa concreto, Lichtblick (MPL-2.0) o Rerun (MIT/Apache)
  diventano la scelta prudente.
- **Wi-Fi e scheda di bordo**: decidono se inviare immagini raw, compresse o video. Su Pi 4 in Wi-Fi
  conviene `compressed`/H.264 e una whitelist di topic; la codifica video sul Pi 4 costa CPU che oggi
  non è stata misurata.
- **GPU del PC che visualizza**: non nota. Senza GPU (come il dev container con llvmpipe) i tre
  strumenti rendono via software: Foxglove dichiara che l'accelerazione hardware migliora
  "significantly" le prestazioni [V].

## 8. Incognite e come verificarle

1. Celle del piano Free (desktop app, estensioni locali, user script): aprire
   <https://foxglove.dev/pricing> in un browser e leggere la tabella.
2. L'app desktop Foxglove funziona senza rete dopo il primo login, e per quanto: installarla, fare
   login, staccare la rete, riaprire dopo qualche giorno.
3. Coefficienti di distorsione reali della D455: `ros2 topic echo /camera/camera/color/camera_info --once`
   (quando la camera è libera). Se `d` è nullo o trascurabile, il limite di Rerun sulla distorsione
   pesa molto meno. [S: sulle D400 i flussi depth/IR sono già rettificati]
4. Esistenza del pacchetto arm64: nel container, `apt-cache policy ros-jazzy-foxglove-bridge`.
5. Lichtblick con `foxglove_bridge` 3.7.1 e con un `.foxe` generato oggi: provare entrambi.
6. `foxglove_bridge` con `rmw_zenoh_cpp`: avviarlo con `RMW_IMPLEMENTATION=rmw_zenoh_cpp`.
7. Viewer web di Rerun e app web di Foxglove su tablet: prova diretta. Per Foxglove web una pagina
   https che apre `ws://` non cifrato può essere bloccata dal browser [S].

---

## Benchmark proposti (da eseguire dopo, non in parallelo ad altri lavori)

Scenario fisso: una bag MCAP di 10 minuti con colore 640x480 a 30 Hz, depth 848x480 a 30 Hz,
`joint_states` a 50 Hz, `/tf`, una `PointCloud2`.

```sh
# 1. Costo del bridge sul Pi (CPU e RAM), con replay della bag
ros2 launch foxglove_bridge foxglove_bridge_launch.xml port:=8765 \
  topic_whitelist:='["/camera/.*","/joint_states","/tf","/tf_static","/robot_description"]' &
ros2 bag play scenario.mcap --loop &
pidstat -u -r -p "$(pgrep -f foxglove_bridge)" 5 60

# 2. Latenza video end-to-end: riprendere un cronometro a millisecondi con la camera
#    e fotografare insieme cronometro reale e pannello Image; differenza = latenza.
#    Ripetere per raw, compressed (jpeg) e H.264.

# 3. Memoria del client in sessione lunga (2 ore, PC di visualizzazione)
while sleep 60; do ps -o rss=,pcpu= -C foxglove-studio | awk '{r+=$1;c+=$2} END{print systime(),r/1024" MiB",c"%"}'; done
#    stesso ciclo con -C lichtblick e -C rerun; per Rerun provare anche --memory-limit 2GiB

# 4. Fps del client: in Foxglove/Lichtblick il contatore di Chromium
#    (Ctrl+Shift+I, Rendering > Frame Rendering Stats); in Rerun il pannello delle prestazioni.

# 5. Banda sul Wi-Fi durante la prova 1
ros2 topic bw /camera/camera/color/image_raw/compressed
```

Il nome del processo dell'app Foxglove va controllato con `ps` prima di usare il punto 3.

## Vincoli per le altre aree

- ROS 2 **Jazzy** confermato: `foxglove_bridge` 3.7.1 è distribuito via apt per le distro supportate
  (verificare arm64, incognita 4).
- **Area formati**: tenere l'URDF con mesh DAE o glTF; i tre strumenti non leggono USD. Foxglove
  preferisce glTF. Il bridge serve di default solo `package://` con estensioni note (dae, fbx, glb,
  gltf, obj, stl, urdf, xacro, immagini).
- **Area locomozione/controllo**: pubblicare `sensor_msgs/JointState` con **tutti e 18 i giunti in
  ogni messaggio**, con i nomi dell'URDF.
- **Area percezione**: pubblicare `CameraInfo` corretto e coerente (`frame_id`, dimensioni) con
  l'immagine; gli overlay devono condividere `frame_id` e risoluzione dell'immagine di base.
- **Area navigazione/terreno**: percorsi e appoggi come marker/`SceneUpdate` 3D in un frame TF noto,
  oppure già proiettati come `foxglove.ImageAnnotations`. Griglie grandi (2000x2000) aggiornate
  spesso fanno perdere frame in Foxglove.
- **Registrazione**: MCAP (`ros2 bag record -s mcap`) è leggibile da tutti e tre.
- **Area calcolo**: sul Pi 4 limitare i topic esposti dal bridge e preferire immagini compresse; in
  alternativa far girare il bridge sull'host remoto, se i topic ci arrivano già.

## Fonti

| URL | Data | Tipo | Cosa ne ho ricavato |
|---|---|---|---|
| <https://foxglove.dev/pricing> | 25/12/2026 | Sito ufficiale | Piani, limiti del Free, seat; alcune celle non leggibili |
| <https://foxglove.dev/legal/terms> | 25/12/2026 | Termini ufficiali (28/05/2025) | Licenza, divieti, revocabilità del Free, uso dei dati |
| <https://docs.foxglove.dev/docs/visualization/panels/image> | 25/12/2026 | Documentazione | Codec, annotazioni, modelli di distorsione, Rectify |
| <https://docs.foxglove.dev/docs/visualization/panels/3d> | 25/12/2026 | Documentazione | URDF, JointState, mesh, depth, griglie |
| <https://docs.foxglove.dev/docs/visualization/extensions> | 25/12/2026 | Documentazione | API delle estensioni, developer seat |
| <https://docs.foxglove.dev/docs/standalone-license> | 25/12/2026 | Documentazione | Modalità senza account, marcata Enterprise |
| <https://docs.foxglove.dev/changelog> | 25/12/2026 | Changelog | Versione 3.8.x, cadenza, fine degli Snap, deb arm64 |
| <https://github.com/foxglove/foxglove-sdk> (`ros/src/foxglove_bridge/README.md`, `package.xml`) | 25/12/2026 | Repository | Bridge ROS 2 3.7.1, MIT, parametri, capability, remote access |
| <https://github.com/foxglove/ros-foxglove-bridge> | 25/12/2026 | Repository | Ora solo ROS 1, in manutenzione |
| <https://github.com/foxglove/studio> | 25/12/2026 | Repository | Archiviato, v2.9.0 del 07/2024 |
| <https://github.com/lichtblick-suite/lichtblick> | 25/12/2026 | Repository | Licenza, release, autori dei commit, issue, ricerca nel codice |
| <https://lichtblick-suite.github.io/docs/> | 25/12/2026 | Documentazione | Generica; nulla su compatibilità con Foxglove |
| <https://github.com/rerun-io/rerun> (README, release, `examples/rust/*`, `docs/content/*`) | 25/12/2026 | Repository | Versioni, stato, modello di business, estendibilità, URDF, ROS |
| <https://rerun.com/docs/reference/migration> | 25/12/2026 | Documentazione | "does not have a stable API yet" |
| <https://rerun.com/docs/reference/types/archetypes/pinhole> | 25/12/2026 | Documentazione | Nessuna distorsione |
| <https://github.com/rerun-io/rerun/issues/2315>, `/2499`, `/2337`, `/7115`, `/1136`, `/13062`, `/12960` | 25/12/2026 | Issue | Distorsione, web viewer custom, prestazioni, memory leak |
| <https://rerun.com/docs/reference/types/archetypes/video_stream> | 25/12/2026 | Documentazione | H.264/H.265, unstable, niente B-frame |
| <https://rerun.com/docs/reference/mcap/message-formats> | 25/12/2026 | Documentazione | Tabella dei tipi ROS 2 convertiti; JointState -> Scalars |
| <https://rerun.com/docs/convert/working-with-mcap> | 25/12/2026 | Documentazione | Lettura MCAP, limiti, plugin rosbag2 |
| <https://rerun.com/docs/visualize/performance> | 25/12/2026 | Documentazione | Limiti di memoria, latenza, rallentamenti noti |
| <https://github.com/rerun-io/rosbag2_storage_rrd> | 25/12/2026 | Repository | Sperimentale, streaming live |
| <https://github.com/rerun-io/cpp-example-ros2-bridge> | 25/12/2026 | Repository | Archiviato |
| <https://github.com/rewire-run/rewire>, <https://rewire.run> | 25/12/2026 | Repository, sito | Solo binari, "unfree", nessuna licenza |
| <https://discourse.openrobotics.org/t/rewire-stream-ros-2-topics-to-rerun-with-zero-ros-2-build-dependencies/53233> | 25/12/2026 | Forum ufficiale ROS | Closed source per dichiarazione dell'autore |
| <https://discourse.openrobotics.org/t/foxglove-2-0-integrated-ui-new-pricing-and-open-source-changes/36583> | 25/12/2026 | Forum (2024), via ricerca | Login al primo avvio, poi offline: riportato, datato |
| `gh api repos/...` per RViz, PlotJuggler, Vizanti, rosboard, roslibjs, ros3djs, rosbridge_suite, Viser, MeshCat, Webviz, mcap, rviz_2d_overlay_plugins | 25/12/2026 | Metadati GitHub | Date, licenze, stato di archiviazione |
| Ricerca web "Foxglove vs Rerun vs RViz benchmark" | 25/12/2026 | Ricerca | Nessun benchmark indipendente; solo confronti dei fornitori |
