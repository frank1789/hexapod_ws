# G2 — Dashboard scritta da zero (Rust, C++/Qt, web) ed ecosistema Rust per ROS 2 e formati

Note di ricerca, area G parte 2. Data di consultazione di **tutte** le fonti: **25 dicembre 2026**.
Legenda: **[V]** verificato oggi sulla fonte primaria; **[R]** riportato o ricordato, non riverificato
oggi; **[S]** stima mia. Foxglove, Lichtblick e Rerun come prodotti da adottare sono dell'altro
ricercatore: qui Rerun compare solo come termine di paragone (è scritto in Rust su egui + wgpu).

Nessun benchmark è stato eseguito (regola 4). Nessun file fuori da questa nota è stato modificato.

---

## Risposta breve alla domanda del proprietario

**"Riscrivere in Rust vale il costo?" — No, non da zero. Sì solo in forma ridotta e a condizioni
precise.**

- Il vantaggio di Rust su C++/Qt **non è la prestazione**: per questo carico (due stream 640x480 e
  848x480 a 30 Hz, 18 giunti, una nuvola di al più 407 040 punti) il collo di bottiglia è la GPU e
  la decodifica video, non il linguaggio [S]. Il vantaggio reale è un altro: **un solo codice per
  desktop e browser** (wgpu + WASM) e una classe di errori di memoria e di concorrenza in meno.
- Il costo è alto e certo: stimo **30-45 settimane-persona** per una dashboard completa in Rust
  partendo da zero, contro **20-30** in C++/Qt per uno sviluppatore che Qt lo conosce già [S].
  Rerun, che è il prodotto più vicino a ciò che viene chiesto, conta oggi circa 27 MB di sorgente
  Rust [V] (`gh api repos/rerun-io/rerun/languages`): è l'ordine di grandezza di ciò che si
  riscriverebbe in piccolo.
- Lo stack Rust credibile esiste ed è uno solo: **egui/eframe + wgpu + egui_tiles + egui_plot**. È
  lo stesso di Rerun. Ma è **pre-1.0 e rompe l'API quattro-cinque volte l'anno** (egui) e ogni tre
  mesi circa (wgpu) [V].
- Il punto che il proprietario temeva, **USD in Rust, non è più il punto debole che era**: il crate
  `openusd` (puro Rust, MIT, v0.9.0 del 20/11/2026) legge e scrive usda/usdc/usdz con composizione
  completa e ha gli schemi UsdSkel e UsdPhysics [V]. Resta pre-1.0 e sostanzialmente di una persona.
  **Però alla dashboard USD non serve**: per animare 18 giunti rigidi bastano URDF + mesh.
- Il **vero punto debole di Rust nativo è il video**: egui non ha un widget video [V], e lo stesso
  Rerun decodifica H.264 lanciando un binario `ffmpeg` esterno e dichiara che "decoding on native is
  generally slower than decoding in the browser" [V].

**Condizioni alle quali Rust conviene** (devono valere insieme le prime due):

1. Gli strumenti esistenti (area G parte 1) hanno fallito su un requisito **misurato**, non
   presunto: per esempio l'overlay 3D->2D con la distorsione della D455, o la latenza del video.
2. Il browser/tablet è un requisito vero, non un desiderio: è l'unico terreno su cui Rust batte Qt.
3. Il proprietario accetta 2-4 mesi di apprendimento prima di essere produttivo quanto in C++
   (dati Google più sotto) e la manutenzione continua dovuta ai breaking change.
4. Si parte **estendendo Rerun** (stesso stack, stesse competenze) e non da un `main.rs` vuoto: se
   poi serve davvero staccarsi, il codice di rendering e di UI si riusa in gran parte [S].

**Se le condizioni 1-2 non valgono**: strumento esistente subito; se serve qualcosa su misura e
solo desktop, C++/Qt è la scelta più economica per questo sviluppatore, con il vincolo di licenza
descritto in G5.

---

## G4 — Stack Rust per scrivere da zero

### Conclusione provvisoria

Per una dashboard di robotica con 3D, video, grafici e docking, in Rust c'è un solo stack con un
prodotto reale comparabile alle spalle: **egui/eframe + wgpu**, con `egui_tiles` (layout salvabili),
`egui_plot` (serie temporali) e una paint callback wgpu per il 3D. Bevy è l'alternativa se il 3D
diventa il centro del prodotto. Tutti gli altri mancano di almeno un pezzo essenziale (3D integrato,
docking, o maturità). Nessuno di questi stack ha una decodifica video hardware pronta: va costruita
con `gstreamer-rs`.

### Candidati

Versioni e date da `gh api repos/...` e `https://crates.io/api/v1/crates/<nome>` [V].

| Stack | Versione stabile, data | 1.0? | Licenza | 3D | Docking / plot | Web | Giudizio |
|---|---|---|---|---|---|---|---|
| **egui / eframe** | 0.38.1, 2026-12-15 | no | MIT OR Apache-2.0 | via `egui-wgpu` (callback o render-to-texture) | `egui_tiles` 0.19.0, `egui_dock` 0.23.0, `egui_plot` 0.39.0 | sì (WASM, WebGL o WebGPU) | **scelta se Rust** |
| **wgpu** | 31.0.1, 2026-12-05 | sì, ma major ogni ~3 mesi | MIT OR Apache-2.0 | è il renderer | — | sì | base di tutto |
| **Bevy** (+ `bevy_egui` 0.43.2) | 0.20.1, 2026-10-28 | no | MIT OR Apache-2.0 | motore completo (glTF, animazione, gizmo) | via `bevy_egui` | sì | riserva |
| **Slint** | 1.19.1, 2026-11-24 | sì | GPL-3.0 / Royalty-free 2.0 / commerciale | nessuno integrato; texture wgpu dietro feature `unstable-wgpu-*` | nessun docking | sì | scartato: 3D instabile, licenza |
| **Tauri** | 2.13.1, 2026-12-12 (3.0.0-alpha.7) | sì | Apache-2.0 OR MIT | quello del frontend web | del frontend web | è web | utile solo come guscio di G6 |
| **Dioxus** | 0.7.10, 2026-11-27 (0.8 alpha) | no | MIT OR Apache-2.0 | nessuno | nessuno | sì | scartato: UI a DOM, niente 3D |
| **iced** | 0.14.0, 2025-12-07 | no | MIT | widget `shader` su wgpu | nessun docking maturo | sì | scartato: una release l'anno, niente docking |
| **Makepad** | `makepad-widgets` 1.0.0, 2025-05-13 | sì | MIT OR Apache-2.0 | shader propri | propri | sì | scartato: 3 656 download recenti, ecosistema minimo |
| **GPUI** | 0.3.0, 2026-12-09 | no | Apache-2.0 | no | no | no | scartato: niente web, nato per un editor |
| **Floem** | 0.2.0, 2024-11-14 (repo attivo) | no | MIT | no | no | parziale | scartato: nessuna release da due anni |
| **Xilem** | 0.5.0, 2026-12-03 | no | Apache-2.0 | no | no | sì | scartato: sperimentale |
| **Leptos** | 0.8.23, 2026-10-31 (0.9 rc) | no | MIT | no (è DOM) | no | solo web | scartato: è un framework web |
| **three-d** | 0.19.0, 2026-04-17 | no | MIT | sì (OpenGL/WebGL) | via egui | sì | scartato: un manutentore, non wgpu |
| **rend3** | 0.3.0, 2022 | — | Apache-2.0 | — | — | — | **archiviato** (ultimo push 2024-07-08) |
| **Fyrox** | 1.0.1, 2026-03-28 | sì | MIT | motore di gioco con editor | proprio | sì | scartato: motore di gioco, UI propria |
| **kiss3d** | 0.47.0, 2026-10-04 | no | BSD-3-Clause | semplice | no | sì | solo per prototipi usa e getta |

Download recenti (90 giorni) come indice di adozione [V]: egui 14,4 M; wgpu 31,3 M; tauri 26,2 M;
bevy 2,8 M; slint 1,9 M; dioxus 1,9 M; iced 1,2 M.

### Analisi dei migliori

**egui / eframe + wgpu.**

- Maturità dichiarata dal README [V] (<https://github.com/emilk/egui>): "egui is in active
  development. It works well for what it does, but it lacks many features and the interfaces are
  still in flux. New releases will have breaking changes." Subito dopo: "egui can be used to create
  professional looking applications, like the Rerun Viewer". Lo sviluppo è sponsorizzato da Rerun [V].
- Frequenza dei breaking change [V] (`CHANGELOG.md`): 0.31.0 il 2025-02-04, 0.32.0 il 2025-07-10,
  0.33.0 il 2025-10-09, 0.34.0 il 2026-03-26, 0.35.0 il 2026-06-25, 0.36.0 il 2026-08-05, poi 0.37.0
  e 0.38.0 (dicembre 2026). **Cinque minor nel 2026**, ognuna con modifiche incompatibili. wgpu
  [V]: v27 2025-10-01, v28 2025-12-18, v29 2026-03-19, v30 2026-07-01, v31 2026-12-04. Chi usa
  entrambi deve aggiornarli insieme, e i crate satelliti (`egui_tiles`, `egui_plot`, `egui_dock`)
  seguono con le proprie versioni.
- 3D [V] (README, sezione "How do I render 3D stuff in an egui area?"): due vie, una paint callback
  che disegna dentro il pannello, oppure render su texture mostrata con `ui.image(...)`. Tra gli
  esempi ufficiali oggi c'è `custom_3d_glow`; non ho verificato se esiste ancora un esempio wgpu
  ufficiale nel repository (l'elenco di `examples/` non lo mostra).
- Layout salvabili: `egui_tiles` 0.19.0 (Rerun, MIT OR Apache-2.0, 848 k download recenti) e
  `egui_dock` 0.23.0 (MIT, 371 k) [V]. Entrambi serializzabili con serde [R].
- Grafici: `egui_plot` 0.39.0 del 2026-12-01 [V]. Prestazioni con serie lunghe: non verificate;
  è immediate mode, quindi ridisegna tutto a ogni frame e la decimazione è a carico di chi scrive [R].
- Accessibilità [V] (README): AccessKit "currently implements the native accessibility APIs on
  Windows and macOS"; sulle altre piattaforme, web incluso, c'è solo uno screen reader interno
  sperimentale. **Su Linux, la piattaforma obbligatoria, l'accessibilità non è coperta** secondo
  questo testo.
- Video [V]: nessun widget. Issue #5566 "Add video player widget /example/" aperta, ultimo
  aggiornamento 2026-01-30. Il crate di terzi `egui_video` è fermo alla 0.9.0 del 2024-10-28 con 383
  download recenti: da non usare.
- Web: la demo ufficiale gira "in any browser with Wasm and WebGL support" [V]: eframe ha quindi un
  percorso WebGL, che su Linux è necessario (vedi "WebGPU" sotto).

**Bevy.** Tre release l'anno con guida di migrazione: 0.18 il 2026-01-13, 0.19 il 2026-06-18, 0.20
l'2026-10-08 [V]. Offre gratis ciò che in egui va scritto: scena, glTF, animazione scheletrica,
gizmo, picking (tutte cartelle presenti in `examples/` [V]). In cambio impone l'ECS a tutta
l'applicazione e la UI resta comunque egui tramite `bevy_egui`. `bevy_urdf` è fermo alla 0.4.3 del
2025-09-02, 65 download recenti [V]: il caricamento URDF sarebbe da scrivere. Conviene solo se il
modello 3D e la scena diventano la parte dominante [S].

**Slint.** È l'unico toolkit Rust dichiarativo con una 1.x stabile e release regolari (1.17 luglio,
1.18 settembre, 1.19 novembre 2026) [V]. Licenza [V] (`LICENSE.md`): tripla. La Royalty-free 2.0
"permits use in proprietary desktop, mobile, and web applications at no cost. **Use in embedded
systems is excluded**", e richiede di dichiarare l'uso di Slint. La GPLv3 copre tutto ma impone la
GPL all'insieme. Per una dashboard su PC la Royalty-free basta; **se un giorno la UI girasse su uno
schermo montato sul robot sarebbe "embedded" e servirebbe la licenza commerciale**. Il 3D non è
integrato: esiste un esempio `wgpu_texture` e le feature si chiamano `unstable-wgpu-29` e
`unstable-wgpu-30` [V] (crates.io, slint 1.19.1), cioè API dichiarata instabile e una major di wgpu
indietro. Ci sono esempi `gstreamer-player` e `ffmpeg` [V]. Nessun docking. Scartato per 3D e docking.

### Video, point cloud e decodifica

- Dimensione reale del problema (dal repository, `doc/camera-streaming.md`) [V]: colore 640x480 e
  depth 848x480, H.264 a 2 e 4 Mb/s, serviti da MediaMTX in RTSP, WebRTC e HLS. A queste risoluzioni
  la decodifica H.264 **software** costa una frazione di core su un PC desktop [S]: la decodifica
  hardware è un'ottimizzazione, non un requisito. La nuvola completa è 848x480 = 407 040 punti a 30
  Hz: un singolo draw call instanziato, banale per qualunque GPU desktop [S].
- Crate disponibili [V]: `gstreamer` 0.25.4 (2026-09-21, binding ufficiali, repository su
  gitlab.freedesktop.org), `ffmpeg-next` 9.1.0 (2026-11-11, licenza WTFPL per il binding),
  `openh264` 0.9.10 (2026-11-10, BSD-2, decoder software di Cisco), `cros-codecs` 0.0.6 (2025-06-18,
  VAAPI/V4L2 di ChromeOS, API 0.0.x). Per VAAPI la via pratica è GStreamer (`vah264dec`) con un
  `appsink` [R]; il passaggio a una texture wgpu è una copia CPU->GPU, perché l'import zero-copy di
  un dmabuf in wgpu non è un percorso standard [S, da verificare].
- Rerun come termine di paragone [V] (<https://rerun.com/docs/reference/video>): AV1 con decoder
  software integrato; H.264/H.265 "via a separately installed FFmpeg binary" (minimo 5.1), non
  incluso "to avoid licensing issues"; sul web usa WebCodecs, cioè il decoder hardware del browser;
  "Decoding on native is generally slower than decoding in the browser right now"; B-frame non
  supportati negli stream. **Nel browser H.265 fallisce su Chrome e Firefox per Linux**: restare su
  H.264.
- Nota sui brevetti [V] (doc Qt Multimedia, vale per chiunque): H.264 "may be covered by patents and
  can incur royalty fees". Rilevante solo per un uso commerciale.

### WebGPU nei browser a dicembre 2026

Fonte: wiki ufficiale gpuweb, ultima modifica 2 ottobre 2026 [V]
(<https://github.com/gpuweb/gpuweb/wiki/Implementation-Status>).

| Browser | Stato |
|---|---|
| Chrome/Edge su Windows x64, macOS, ChromeOS | attivo dalla 113 |
| Chrome su **Linux** | attivo **solo** su Intel Gen12+ (dalla 144) e NVIDIA con driver 535.183.01+ su Wayland (dalla 147); altrove dietro `--enable-unsafe-webgpu` e altri flag |
| Chrome su Android | attivo dalla 121 su Android 12+ con GPU ARM/Qualcomm/Intel; Imagination da Android 16 (139); Samsung Xclipse e altre: da definire |
| Firefox su Windows | attivo dalla 141 |
| Firefox su macOS Apple Silicon | attivo dalla 145 (macOS 26) e dalla 147 (tutte) |
| Firefox su **Linux** e Android | solo Nightly / dietro flag |
| Safari su macOS, iOS, **iPadOS**, visionOS | attivo dalla versione 26 |

Conseguenza: **sul desktop Linux, la piattaforma obbligatoria, WebGPU nel browser non è garantito**.
Un LattePanda Alpha o Delta ha una GPU Intel ben più vecchia della Gen12 [R], quindi lì Chrome non lo
attiva. Qualunque dashboard web deve avere un percorso WebGL 2. Un'applicazione **nativa** wgpu non
ha questo problema: usa Vulkan o GLES direttamente. Sul Pi 4 wgpu ha una storia di problemi (issue
#1583 aperta, #8740 aperta sul Pi 5) [V]: la dashboard non va fatta girare sul robot.

### Controindicazioni e limiti noti

- Immediate mode [V] (README egui, "Disadvantages of immediate mode"): layout più difficile e
  ridisegno continuo. Per una dashboard che si aggiorna comunque a 30 Hz il secondo punto pesa poco.
- Tempi di compilazione: è il problema numero uno segnalato dagli sviluppatori Rust, sia nel
  sondaggio Google [V] sia nello State of Rust 2025 [V] (vedi G9). Un albero egui + wgpu + tokio +
  zenoh è di diverse centinaia di crate [S]. **Non compilare sul Pi**: 8 GB e quattro core A72 non
  bastano per un ciclo di sviluppo decente [S]; serve cross-compilazione o sviluppo sul desktop.
- Benchmark indipendenti che confrontino questi toolkit su video + point cloud: **non ne ho
  trovati**, e non li ho cercati oltre le fonti primarie. Ogni affermazione di prestazione qui sopra
  è [S] salvo dove indicato.

### Dipendenze dai dati mancanti

- **Su quale macchina gira la dashboard** (non è tra i dati forniti): se è un PC con GPU discreta o
  Intel recente, tutto quanto sopra regge; se è il LattePanda o il Pi, il 3D va ridimensionato.
- **Tipo di Wi-Fi**: decide se la depth metrica (16 bit) può viaggiare o se resta la heatmap H.264.

### Incognite

- Costo reale della decodifica e latenza glass-to-glass: benchmark B2 e B3.
- Se `egui_plot` regge 18 serie x 10 minuti a 50 Hz (540 000 campioni) senza decimazione: B5.

---

## G5 — Scrivere in C++/Qt

### Conclusione provvisoria

È la via **più economica per questo sviluppatore se basta il desktop**: conosce il toolkit, `rclcpp`
si collega direttamente, OpenUSD C++ è nativo. Due vincoli la ridimensionano: i moduli comodi (Qt
Quick 3D, Qt Graphs) sono **GPLv3 o commerciali**, e il browser/tablet resta di fatto fuori (Qt for
WebAssembly ha Multimedia in technology preview e nessun accesso a ROS se non via WebSocket). Su
Jazzy c'è inoltre un attrito: RViz è ancora Qt 5.

### Candidati

| Componente | Versione, data | Licenza | Nota |
|---|---|---|---|
| Qt 6 | 6.12.1, supporto standard fino al 2031-09-30; 6.8 LTS (6.8.9) fino al 2029-10-08; 6.11 non LTS [V] | LGPLv3 / GPL / commerciale | "immediate access to LTS releases is limited to commercial customers" [V] |
| Qt Quick 3D | in 6.12.1 | **commerciale o GPLv3, niente LGPL** [V] | il modo rapido di avere il 3D |
| Qt Graphs | in 6.12.1 | **GPLv3** [V] | sostituto di Qt Charts |
| Qt Quick Timeline, Virtual Keyboard, HTTP Server | — | **GPLv3** [V] | — |
| Qt 3D, Qt Charts, Qt Data Visualization | — | — | elencati tra i "Deprecated Add-Ons" [V] |
| Qt Multimedia | 6.12.1 | LGPLv3 o GPLv2 [V] | backend FFmpeg di default; GStreamer "only recommended for embedded" [V] |
| KDDockWidgets | v2.5.1, 2026-10-23 | **GPL-2.0 o GPL-3.0, oppure commerciale** [V] | — |
| Qt Advanced Docking System | v5.1.1, 2026-08-20 | LGPL-2.1 [V] | l'opzione di docking compatibile con codice MIT |
| rviz_rendering (OGRE) | Jazzy 14.1.25 | BSD-3-Clause-Clear [V] | **Qt 5 su Jazzy**, Qt 6 su Lyrical e Rolling [V] |
| OpenUSD C++ | v26.11.1, 2026-10-21 | licenza propria (Tomorrow Open Source Technology License) [V] | Hydra/Storm disponibile [R] |
| PlotJuggler (riferimento) | 4.2.3, 2026-12-21 | MPL-2.0 [V] | prova che Qt regge serie temporali pesanti |
| QCustomPlot, Qwt | non verificati oggi | GPLv3 e LGPL con eccezioni [R] | da verificare prima dell'uso |

Fonti: <https://doc.qt.io/qt-6/licensing.html>, <https://doc.qt.io/qt-6/qtquick3d-index.html>,
<https://doc.qt.io/qt-6/qt-releases.html>, <https://doc.qt.io/qt-6/qtmodules.html>,
<https://doc.qt.io/qt-6/qtmultimedia-index.html>, <https://doc.qt.io/qt-6/wasm.html>.

### Analisi

- **Licenza, il punto che decide.** Il repository è MIT e un uso commerciale non è escluso. Con Qt
  Quick 3D, Qt Graphs o KDDockWidgets in versione open source l'applicazione distribuita diventa
  un'opera GPLv3 nel suo insieme. Tre vie d'uscita: (a) tenere la dashboard come progetto GPL
  separato dal codice del robot, che resta MIT, cosa legittima perché comunicano via rete; (b)
  restare sui moduli LGPL (Widgets o Quick, Multimedia, Qt-ADS) e scrivere il 3D a mano con
  OpenGL o riusando OGRE; (c) licenza commerciale Qt. La (b) aggiunge alcune settimane [S].
- **Qt 6 dentro il container attuale.** Ubuntu 24.04 distribuisce Qt 6.4.x [R, non riverificato],
  non una LTS recente: per 6.8 o 6.12 serve l'installer Qt o una compilazione, e i rilasci di patch
  LTS sono riservati ai clienti commerciali nell'immediato [V].
- **Riuso di rviz_rendering.** Possibile, ma su Jazzy `rviz_rendering` dipende da `qtbase5-dev` [V]:
  chi lo riusa resta su Qt 5.15 finché il robot è su Jazzy. Su Lyrical la dipendenza è `qt-base-dev`
  (chiave rosdep indipendente dalla versione) e su Rolling `qt6-base-dev` [V]. È un vincolo
  incrociato con la scelta della distro: da segnalare nella sintesi.
- **Qt Multimedia.** FFmpeg è il backend di default su Linux desktop [V]. La pagina non documenta
  VAAPI né un percorso zero-copy, e avverte: "FFmpeg encounters specific issues with hardware
  acceleration on Linux targets with ARM architectures" [V]. RTSP a bassa latenza non è menzionato:
  **incognita**, benchmark B3. Su Linux/X11 le librerie FFmpeg non vengono distribuite
  automaticamente dagli strumenti Qt [V].
- **Qt for WebAssembly** [V]: Emscripten 5.0.5 per la 6.12.1; moduli provati includono Quick,
  Quick 3D, Graphs, WebSockets; **Qt Multimedia è Technology Preview**; solo WebGL (WebGPU non è
  citato); il render loop threaded di Qt Quick non è supportato; `QOpenGLWidget` non è supportato;
  eseguibile di 2,8-8,6 MB compressi; "Qt Creator cannot debug Wasm directly". Dal browser `rclcpp`
  non esiste: servirebbe comunque un bridge WebSocket, cioè la stessa architettura di G6.
- **USD.** Qui C++ ha il vantaggio netto e incontestabile: OpenUSD v26.11.1 [V] con tutti i plugin,
  gli schemi custom e Hydra. Ma vedi G8: per la dashboard non serve.

### Costo e prestazioni rispetto a Rust per questo sviluppatore

Prestazioni: equivalenti [S]. Entrambi compilano a codice nativo e delegano alla GPU; la differenza
tra i due sarà dominata dalla qualità del renderer scritto, non dal linguaggio. Costo: Qt vince di
10-15 settimane sul prodotto completo perché non c'è una lingua da imparare e docking, video e
grafici esistono già [S]. Rust recupera solo se il browser è un requisito.

### Incognite

- Latenza di `QMediaPlayer` su RTSP/WebRTC di MediaMTX: benchmark B3.
- Licenze esatte di QCustomPlot e Qwt nelle versioni correnti: leggere i rispettivi file `LICENSE`.
- Se `QRhi` è API pubblica e stabile in 6.12 e sotto quale licenza [non verificato].

---

## G6 — Web puro

### Conclusione provvisoria

Tecnicamente è la via che copre meglio "desktop + browser + tablet", e il video è il suo punto di
forza: il browser ha già WebRTC e WebCodecs con decodifica hardware, e **MediaMTX con WebRTC è già
nel repository**. Ma scrivere una dashboard web da zero significa riscrivere Lichtblick: ha senso
solo come pannelli o estensioni di uno strumento esistente. In più TypeScript e l'ecosistema
frontend sono una terza lingua per questo sviluppatore.

### Candidati

| Componente | Versione, data | Licenza | Nota |
|---|---|---|---|
| three.js | r188, 2026-12-21 | MIT | `WebGPURenderer` con ripiego automatico su WebGL 2 [V] |
| React Three Fiber | v9.8.2, 2026-10-15 | MIT | strato React su three.js |
| Babylon.js | 9.40.0, 2026-12-14 | Apache-2.0 | motore completo, alternativa a three.js |
| urdf-loaders | v0.13.1, 2026-07-08 | Apache-2.0 | URDF in three.js, callback per le mesh, Xacro con `xacro-parser` [V] |
| roslibjs | 2.1.0, 2026-03-03 | nessuna licenza rilevata dall'API GitHub [V], BSD [R] | client di rosbridge |
| rosbridge_suite | Jazzy 2.8.0 | BSD-3-Clause | rilasciato in Humble, Jazzy, Kilted, Lyrical, Rolling [V] |
| foxglove_bridge | 3.7.1 su Jazzy | MIT | **ora vive in `foxglove/foxglove-sdk`**; il vecchio `ros-foxglove-bridge` è fermo alla 0.8.2 (push 2025-10-08) [V] |
| zenoh-ts | 1.10.2, 2026-10-28 | EPL-2.0 OR Apache-2.0 | **richiede** `zenoh-plugin-remote-api` su `zenohd` via WebSocket; non funziona in Node.js [V] |
| uPlot | 1.6.32, 2025-03-14 (repo attivo) | MIT | serie temporali su canvas |
| MediaMTX | v1.23.0, 2026-12-21 | MIT | già in uso: RTSP 8554, HLS 8888, WebRTC 8889 [V] |
| Electron | v45.8.2, 2026-12-18 | MIT | guscio desktop con Chromium incluso |
| Tauri | 2.13.1 | Apache-2.0 OR MIT | guscio desktop con il webview di sistema |

### Analisi

- **Trasporto.** rosbridge (JSON, lento sui dati binari [R]) è il più universale; il protocollo
  WebSocket di Foxglove trasporta CDR binario ed è già impacchettato per Jazzy come `foxglove_bridge`
  3.7.1 [V]; zenoh-ts obbliga ad avere un router Zenoh con il plugin remote-api [V], quindi ha senso
  solo se il robot passa a `rmw_zenoh`.
- **Video.** WebRTC da MediaMTX è il percorso a latenza più bassa e non richiede codice [V] (doc del
  repository). Attenzione a due fatti scritti in `doc/camera-streaming.md` [V]: la porta 8189/UDP
  per ICE non è pubblicata in `compose.yaml`, quindi **WebRTC oggi non parte da fuori dal
  container** ("this has not been tested here"); e lo stream depth è una **heatmap JET**, non depth
  metrica.
- **three.js WebGPURenderer** [V] (<https://threejs.org/docs/pages/WebGPURenderer.html>): "If not,
  WebGPURenderer falls backs to a WebGL 2 backend"; inizializzazione asincrona; MSAA limitato a 4
  campioni. La pagina non lo dichiara né sperimentale né stabile; ci sono 52 issue aperte con
  "WebGPURenderer" nel titolo, tra cui la #26673 "Increase performance" [V]. Per un modello di 18
  giunti il backend WebGL 2 basta [S].
- **Tauri come guscio su Linux.** Tauri 2 usa WebKitGTK su Linux [V]
  (<https://v2.tauri.app/reference/webview-versions/>), non Chromium: il supporto a WebGPU, WebCodecs
  e WebRTC dipende dalla versione di WebKitGTK della distribuzione, e la pagina stessa dice che "it
  is very hard to compile accurate information about WebKitGTK on the various distros". **Per una
  dashboard con video e 3D su Linux Tauri 2 è un rischio; Electron no** (porta il suo Chromium).
  Tauri 3 è in alpha (3.0.0-alpha.7, 2026-12-13) e ha un runtime CEF in lavorazione: 133 issue e PR
  con "CEF" nel titolo, diverse aperte su Linux [V]. Non è pronto.

### Limiti

Garbage collector e main thread unico: con messaggi grandi (point cloud) servono Web Worker e
buffer trasferibili [R]. Memoria per tab limitata. Su Linux niente WebGPU garantito (tabella in G4).

---

## G7 — Integrazione ROS 2 da Rust

### Conclusione provvisoria

Lo stato a dicembre 2026 è buono ma non stabile. `rclrs` 0.8.0 ha ormai azioni, parametri e servizi
async, ma **non è un pacchetto della distribuzione ROS**: nel `rosdistro` c'è solo il generatore di
messaggi. Per una dashboard la scelta più robusta è **non linkare ROS affatto**: parlare un
protocollo di bridge (WebSocket di Foxglove) oppure Zenoh, così lo stesso codice gira su un PC senza
ROS e, con qualche adattamento, nel browser.

### Candidati

| Crate | Versione, data | Licenza | Dipende da ROS installato? | Nota |
|---|---|---|---|---|
| **rclrs** (ros2-rust) | 0.8.0, 2026-09-23 | Apache-2.0 | sì (rcl) | pub/sub, servizi e client async, **azioni**, **parametri**, timer, messaggi dinamici, loaned messages [V]. "there are no stability guarantees for the moment" [V] |
| rosidl_generator_rs (`rosidl_rust`) | 0.5.0 | Apache-2.0 | — | **rilasciato** in Humble, Jazzy, Kilted, Lyrical, Rolling [V] |
| **r2r** | 0.9.7, 2026-09-13 | MIT AND Apache-2.0 | sì (rcl) | `cargo build` basta, async; elenca Humble, Iron, Jazzy, Lyrical (Kilted non citato) [V] |
| **ros2-client** + RustDDS | 0.12.1, 2026-10-26; RustDDS 0.15.1 | Apache-2.0 | **no** | puro Rust; backend `dds` e **`zenoh`** selezionabili; Jazzy è il default; azioni e parametri sì; generazione `.msg` "experimental" [V] |
| **Hiroz** (ex `ros-z`) | 0.2.1, 2026-10-24 | Apache-2.0 | **no** | di ZettaScale; "experimental software"; provato con Humble, Jazzy, Kilted, Lyrical; pub/sub, servizi, azioni, parametri, lifecycle [V] |
| roslibrust | 0.26.0, 2026-09-25 | MIT | **no** | un'API a trait con backend rosbridge, ROS 1, Zenoh e Hiroz; generazione da `.msg` a compile time [V] |
| rosrust | 0.9.12, 2025-02-03 | MIT | — | solo ROS 1, fermo: irrilevante |
| zenoh | 1.10.2, 2026-10-28 | EPL-2.0 OR Apache-2.0 | no | la libreria su cui è scritto `rmw_zenoh` |
| cdr | 0.2.4, **2021-01-24** | MIT/Apache-2.0 | — | fermo da quasi sei anni ma ancora 457 k download recenti |
| cdr-encoding | 0.11.0, 2026-06-26 | Apache-2.0 | — | l'alternativa mantenuta (autori di RustDDS) |
| ros2_message | 0.0.5, 2024-07-12 | MIT | — | 69 download recenti: abbandonato di fatto |
| **mcap** | 0.26.0, 2026-10-19 | MIT | no | lettura e scrittura; feature `zstd`, `lz4` (default) e `tokio` [V]; 3,6 M download recenti |
| **foxglove** (SDK) | 0.34.0, 2026-12-18 | MIT | no | il nucleo dell'SDK è scritto in Rust; server WebSocket e scrittura MCAP [V] |

Ipotesi dell'incarico risultate **superate**: `ros-z` si chiama ora **Hiroz** (crate `hiroz`; `ros-z`
su crates.io non esiste) [V]; `roslibrust` non è più sotto RobotWebTools ma in
`roslibrust/roslibrust` [V]; `ros-foxglove-bridge` è stato assorbito da `foxglove-sdk` [V].

### Analisi

- **rclrs è "entrato nella distribuzione ufficiale"?** Risposta precisa: **no per `rclrs`, sì per il
  generatore**. In `ros/rosdistro`, per `humble`, `jazzy`, `kilted`, `lyrical` e `rolling`, non c'è
  alcuna voce `ros2_rust` né `rclrs`; c'è `rosidl_rust` 0.5.0 con il pacchetto `rosidl_generator_rs`
  [V]. `rclrs` si prende da crates.io (`rclrs = "0.8"`) e si compila con `colcon-cargo` e
  `colcon-ros-cargo` installati via pip [V]. Kilted risulta `end-of-life` e Lyrical `active`
  nell'indice [V].
- **Zenoh diretto.** Il formato delle key expression di `rmw_zenoh` è documentato [V]
  (<https://github.com/ros2/rmw_zenoh/blob/rolling/docs/design.md>):
  `<domain_id>/<fully_qualified_name>/<type_name>/<type_hash>`, per esempio
  `0/chatter/std_msgs::msg::dds_::String_/RIHS01_df66...`. Il payload è CDR; ogni messaggio porta un
  attachment con numero di sequenza, timestamp sorgente e GID; la scoperta usa liveliness token sotto
  `@ros2_lv/...`. Scriverselo a mano è fattibile ma inutile: Hiroz e `ros2-client` (feature `zenoh`)
  lo implementano già. Su Jazzy `rmw_zenoh` è alla 0.2.13 [V], su Rolling alla 0.14.3: **la
  compatibilità di filo tra un client Rust recente e il `rmw_zenoh` di Jazzy va provata**, non
  presunta (benchmark B6). Il README di `roslibrust` parla per il backend Hiroz di "ROS 2
  Kilted-or-newer" [V], mentre Hiroz dichiara Jazzy come default [V]: incoerenza da chiarire.
- **Senza Zenoh.** Se il robot resta sul middleware di default, le vie senza ROS installato sono
  `ros2-client` su RustDDS oppure un bridge. **Non ho trovato su crates.io un client Rust del
  protocollo WebSocket di Foxglove** (provati `foxglove-ws-client` e `foxglove_client`: inesistenti)
  [V]; il crate `foxglove` è il lato server. Andrebbe scritto (il protocollo è pubblico) o si usa
  `roslibrust_rosbridge` 0.26.0 [V].
- **MCAP.** Maturo: stesso repository del formato, 13,4 M download totali [V].

### Controindicazioni

- Nessuna di queste librerie promette stabilità di API. `rclrs` lo scrive esplicitamente [V].
- `rclrs` e `r2r` richiedono `libclang` e un ambiente ROS sorgente al momento della build [V]:
  legano la dashboard a una distro. Per un'applicazione da distribuire è un peso.

---

## G8 — Formati in Rust

### Conclusione provvisoria

URDF, glTF, STL/OBJ/DAE e FBX sono coperti. **USD in Rust non è più assente**: `openusd` è reale e
attivo. L'aspettativa del proprietario ("sarà il punto debole") è quindi **smentita per la lettura e
la composizione, confermata per l'ecosistema** (un manutentore dominante, pre-1.0, niente Hydra
completo, nessun plugin di terzi). Per la sola dashboard il tema è secondario: il modello del robot
si carica da URDF + mesh.

### Candidati

| Crate | Versione, data | Licenza | Cosa fa | Stato |
|---|---|---|---|---|
| urdf-rs | 0.10.1, 2026-12-06 | Apache-2.0 | parser URDF | mantenuto (openrr), 824 k download recenti |
| k | 0.32.0, 2024-09-10 (push 2026-06) | Apache-2.0 | cinematica diretta/inversa da URDF | lento ma vivo |
| gltf | 1.4.1, 2024-05-10 (push 2026-05) | MIT OR Apache-2.0 | glTF 2.0 | stabile, 4,6 M download recenti |
| ufbx | 0.11.8, 2026-12-13 | MIT OR Unlicense | binding della libreria C `ufbx` (FBX) | mantenuto |
| fbxcel | 0.9.0, 2022-10-29 | MIT OR Apache-2.0 | parser FBX di basso livello | fermo |
| mesh-loader | 0.1.13, 2024-10-15 (push 2026-02) | Apache-2.0 | STL, **COLLADA**, OBJ | "commonly used in robotics" [V] |
| collada | 0.17.0, 2025-12-06 | MIT | COLLADA | 1 127 download recenti: marginale |
| **openusd** (mxpv) | **0.9.0, 2026-11-20**; commit il 2026-12-24 | MIT (schemi sotto licenza OpenUSD) | USD in puro Rust | **attivo**, pre-1.0 |
| usd (luke-titley/usd-rs) | 0.0.9, 2020-12-21 | Apache-2.0 | binding C++ | morto (push 2024-01) |
| pxr (AndrejOrsula/pxr_rs) | 0.2.0, 2024-04-27 | MIT OR Apache-2.0 | binding autocxx su OpenUSD 22.11 | fermo; "not ready for production use" [V] |
| vfx-rs/usd-bind | — | nessuna | binding | morto (push 2022-05) |
| bbl-usd | — (push 2025-11-16) | Apache-2.0 | wrapper C99 generato, OpenUSD 23.08 | fermo |
| LightUSD (ex **TinyUSDZ**) | v1.0.0, 2026-11-09; v1.1.0 in RC | licenza propria (Apache-2.0 [R]) | C++17: usda, usdc, usdz, MaterialX, **USD Physics** | attivo; **nessun crate Rust** (`tinyusdz` non esiste su crates.io) [V] |

Correzioni alle ipotesi dell'incarico: il crate `pxr` **non è di vfx-rs** ma di AndrejOrsula [V];
TinyUSDZ è stato **rinominato LightUSD** e ha raggiunto la 1.0 [V].

### Analisi di `openusd`

Fonti: <https://github.com/mxpv/openusd> (README, `COMPLIANCE.md`,
`crates/openusd-schemas/Cargo.toml`) [V].

- Cosa dichiara: "a Rust implementation of Pixar's Universal Scene Description (USD), with no C++
  dependencies. Read and write USD files, compose layers into scenes, and query or edit them through
  a typed Rust API."
- Formati: `.usd` / `.usda` / `.usdc` / `.usdz` in lettura e scrittura, pacchetti annidati inclusi.
- Composizione: sublayer, reference, payload con load rules, inherit, specialize, variant, relocate,
  ordinamento LIVERPS, instancing, population mask, session layer; risoluzione dei valori con time
  sample, interpolazione, layer offset e value clip. La tabella di conformità segna queste righe come
  supportate rispetto alla **AOUSD Core Specification v1.0.1**, e la suite di test usa il materiale
  supplementare della specifica.
- Schemi (`openusd-schemas`): feature `geom`, `shade`, `lux`, **`skel`**, **`physics`**, `render`,
  `vol`, `media`, `proc`, `semantics`, `ui`. Sono "typed views for reading and authoring": leggono e
  scrivono gli attributi. **Non ho verificato** se il crate calcola lo skinning di UsdSkel o si limita
  a esporre i dati; per un robot a corpi rigidi non serve.
- `openusd-imaging` (indici di scena in stile Hydra 2.0): "In progress: Hydra's core so far". Non c'è
  un renderer: il disegno resta a carico dell'applicazione.
- Maturità: "These crates are under active development. APIs may change before version 1.0."
  Repository creato il 2024-01-02; 175 stelle; contributi: mxpv 1 393 commit, il secondo 141, il
  terzo 62. **Bus factor di fatto uno.** 82 815 download negli ultimi 90 giorni su 104 662 totali:
  l'adozione è recente e in crescita.
- Cosa manca rispetto a OpenUSD C++: i plugin di formato e di schema di terzi, Hydra/Storm, gli
  strumenti (`usdview`), il binding Python. Per la **conversione** tra formati (area F) lo strumento
  resta OpenUSD di Pixar in Python o C++.

Segnalazione per l'area F: LightUSD dichiara supporto a USD Physics e una demo che converte tra
**MJCF e USD** [V] (README, note della v1.1.0 RC). Non l'ho approfondito.

### Incognite

- Se `openusd` apre senza errori un USD esportato da Maya con il rig di Hexy: benchmark B7.
- Se `mesh-loader` legge le mesh DAE esportate da Blender presenti in `hexapod_description`: B7.

---

## G9 — Costo di sviluppo e curva di apprendimento

### Dati trovati

- **Google, sondaggio interno 2022** [V]
  (<https://opensource.googleblog.com/2023/06/rust-fact-vs-fiction-5-insights-from-googles-rust-journey-2022.html>),
  oltre 1 000 sviluppatori provenienti da C/C++, Python, Java, Go, Dart. Tempo per sentirsi in grado
  di contribuire: 2-3 settimane 27 %, 1-2 mesi 39,8 %, 3-4 mesi 15,6 %, oltre 4 mesi 9 %. "A third of
  respondents become as productive using Rust as other languages in two months or less"; entro
  quattro mesi oltre il 50 %. La velocità di compilazione è la prima difficoltà segnalata: solo poco
  più del 40 % la trova accettabile.
- **Google, Android, 13 novembre 2025** [V]
  (<https://blog.google/security/rust-in-android-move-fast-fix-things/>): le modifiche in Rust hanno
  un tasso di rollback circa 4 volte inferiore a quelle in C++, passano il 25 % di tempo in meno in
  code review e richiedono circa il 20 % di revisioni in meno; densità di vulnerabilità di memoria
  stimata 0,2 per milione di righe contro circa 1 000 per C/C++. **Sono dati di un'organizzazione
  grande con revisione obbligatoria**: dicono che il codice Rust regge meglio una volta scritto, non
  che una persona sola lo scrive più in fretta.
- **State of Rust 2025** [V]
  (<https://blog.rust-lang.org/2026/03/02/2025-State-Of-Rust-Survey-results/>), 7 156 risposte
  complete: tempi di compilazione e spazio su disco restano il primo problema; il debugging è sceso
  dal secondo al quarto posto. Il post non riporta percentuali di produttività né dati sulle GUI.
- **Esperienze pubblicate di team di robotica**: non ne ho cercate per mancanza di chiamate.
  **Non verificato.**

### Lettura per questo caso

Chi viene da C++ moderno e conosce ownership e RAII parte avvantaggiato; l'attrito specifico di una
GUI in Rust è lo stato condiviso tra thread di rete e thread UI, che il borrow checker obbliga a
rendere esplicito (canali, `Arc<Mutex<_>>`) [S]. Realisticamente: 3-4 settimane per scrivere codice
che compila senza combattere, 2-4 mesi per la parità con C++ [S, coerente con i dati Google].

### Stima in settimane-persona [S]

Ipotesi: una persona a tempo pieno, il robot pubblica già i dati, nessun aiuto esterno. "Prototipo"
= video + overlay di un percorso + angoli dei 18 giunti. "Completa" = più modello 3D animato, depth
e infrarossi, point cloud, overlay di appoggi e ostacoli con distorsione corretta, grafici, layout
salvabili, registrazione e replay MCAP, impacchettamento. Sono intervalli, non impegni.

| Approccio | Prototipo | Completa | Cosa domina il costo |
|---|---|---|---|
| Rust da zero, egui + wgpu | 5-8 | 30-45 | imparare Rust (3-4 incluse), renderer 3D, video, replay |
| Rust estendendo Rerun | 1-2 | 10-18 | il prototipo è solo logging con l'SDK; il resto è API del viewer, instabili |
| C++/Qt, via GPL (Quick 3D) | 2-3 | 16-24 | overlay e sincronizzazione temporale |
| C++/Qt, via LGPL (3D a mano) | 2-3 | 20-30 | il renderer 3D |
| Web puro (TS + three.js) | 2-4 | 20-30 | imparare l'ecosistema frontend, replay, stato |
| Strumento esistente (altra ricerca) | 0,5-1 | 2-6 | solo configurazione e qualche pannello |

Su Rerun (senza approfondire): nel repository esistono gli esempi Rust `custom_view`,
`custom_visualizer`, `extend_viewer_ui`, `custom_callback`, `viewer_callbacks`, `animated_urdf` [V]
(`gh api repos/rerun-io/rerun/contents/examples/rust`). L'estendibilità in Rust esiste; la stabilità
di quelle API non l'ho verificata.

---

## Tabella comparativa degli stack

| Criterio | Rust egui + wgpu | Rust su Rerun | C++/Qt 6 | Web (TS + three.js) |
|---|---|---|---|---|
| Desktop Linux | sì, nativo | sì | sì | sì, con Electron |
| Browser / tablet | sì via WASM, con ripiego WebGL | sì (viewer web) | di fatto no | **sì, nativo** |
| Video a bassa latenza | **da costruire** (GStreamer) | ffmpeg esterno su nativo, WebCodecs sul web | Qt Multimedia, latenza da misurare | **WebRTC pronto** |
| 3D | da scrivere su wgpu | pronto | Quick 3D (GPL) o a mano | three.js pronto |
| Overlay 3D->2D | da scrivere | parziale, da verificare | da scrivere | da scrivere |
| Docking, layout salvabili | `egui_tiles` | blueprint | Qt-ADS (LGPL) | librerie JS |
| Grafici | `egui_plot` | pronti | Qt Graphs (GPL), QCustomPlot | uPlot |
| ROS 2 | via bridge o Zenoh | SDK | **`rclcpp` diretto** | via bridge |
| USD | `openusd` 0.9 (pre-1.0) | — | **OpenUSD nativo** | LightUSD in WASM [R] |
| Stabilità delle API | bassa (5 minor l'anno) | bassa | **alta** | media |
| Licenza | MIT/Apache | MIT/Apache | LGPL, con moduli GPL | MIT/Apache |
| Costo completo [S] | 30-45 sett. | 10-18 sett. | 16-30 sett. | 20-30 sett. |
| Competenza già presente | no | no | **sì** | no |

---

## Architettura proposta, se si scegliesse Rust

Da adottare solo se valgono le condizioni in testa alla nota.

**Crate (workspace Cargo).**

- `hexy-dash-core`: modello dei dati senza I/O né GUI. Buffer ad anello per le serie temporali,
  albero delle trasformate con interpolazione nel tempo, modello della camera (intrinseci,
  distorsione), proiezione 3D->2D. È la parte da coprire con test, e l'unica che non cambia se cambia
  il toolkit.
- `hexy-dash-transport`: un trait `Source` con tre implementazioni: live (bridge WebSocket oppure
  Zenoh con `hiroz` o `ros2-client`), replay da file con `mcap` 0.26, sorgente sintetica per i test.
  Decodifica CDR con `cdr-encoding`.
- `hexy-dash-video`: GStreamer (`gstreamer` 0.25) con `appsink` su nativo; WebCodecs tramite
  `web-sys` su WASM. Espone frame con il loro timestamp.
- `hexy-dash-render`: wgpu. Mesh del robot (`urdf-rs` + `mesh-loader` o `gltf`), cinematica diretta
  con `k` o scritta a mano (18 giunti), nuvola di punti instanziata, linee e marker.
- `hexy-dash-app`: `eframe` con backend wgpu, `egui_tiles` per i pannelli, `egui_plot` per i grafici,
  layout serializzato su file.

**Flusso dei dati.** Rete -> decodifica -> canale -> stato -> disegno. Per immagini e nuvole il canale
tiene **solo l'ultimo elemento**, la stessa politica che il repository applica già con
`ZMQ_CONFLATE` sul bridge: un collegamento lento non deve far vedere dati vecchi. Per la telemetria
il canale è limitato e accoda.

**Threading.** Un runtime `tokio` su thread propri per la rete; un thread per la decodifica video; il
thread principale per UI e wgpu. I worker chiamano `request_repaint()` quando arriva un dato, così la
UI non gira a vuoto. Su WASM non ci sono thread senza `SharedArrayBuffer`: lì il trasporto è async
sul main thread e la decodifica è del browser.

**Rendering.** La vista 3D disegna in una texture offscreen mostrata come immagine egui, oppure in
una paint callback di `egui-wgpu`. L'overlay sulla camera si disegna con il painter 2D di egui sopra
la texture del video, dopo aver proiettato i punti in `hexy-dash-core` con il modello di distorsione
pubblicato in `CameraInfo`.

**Vincolo progettuale che vale per ogni stack: il tempo.** Un overlay è corretto solo se la posa
usata per proiettare è quella dell'istante del frame. **Un flusso H.264 via RTSP/WebRTC non porta con
sé il timestamp ROS dell'immagine.** O le immagini compresse viaggiano come messaggi con header
(`CompressedImage`, o lo schema video di Foxglove), o il timestamp va inserito nel flusso (SEI) e
riletto. Va deciso prima di scrivere una riga di overlay.

---

## Rischi tecnici principali

1. **Video.** Nessun componente pronto in Rust nativo; latenza e sincronizzazione da costruire e
   misurare. È il rischio più grande.
2. **Timestamp del video** (sopra): senza, l'overlay "galleggia" quando il robot si muove.
3. **Breaking change**: cinque minor di egui e quattro major di wgpu all'anno; stimare un paio di
   giorni di manutenzione a ogni giro [S].
4. **WebGPU su Linux** non garantito nel browser: il build WASM deve funzionare in WebGL 2.
5. **Compatibilità Zenoh** tra client Rust recente e `rmw_zenoh` 0.2.13 di Jazzy: non provata.
6. **Tempi di compilazione** e impossibilità pratica di sviluppare sul Pi.
7. **Accessibilità su Linux** non coperta da AccessKit secondo il README di egui.
8. **Persona sola**: l'intero stack (egui, `openusd`, Hiroz) è pre-1.0; `openusd` dipende da un autore.
9. **I servo non hanno feedback**: la dashboard può mostrare solo gli angoli **comandati**, non quelli
   reali. Va etichettato così in qualunque stack, altrimenti il modello 3D mente.
10. **Nomi e convenzioni dei giunti**: l'URDF usa `<L|R>_<front|mid|back>_<coxa|femur|tibia>_jnt` e
    radianti centrati su 0, i motori `<L|R>_<coxa|femur|tibia><A|B|C>` e gradi 0-180, e la
    corrispondenza A/B/C non è registrata nel repository (dal `CLAUDE.md`). Nessuna dashboard può
    animare il modello finché questo non è risolto.

---

## Benchmark proposti (NON eseguiti)

Da eseguire sul **PC dell'operatore**, non sul Pi, salvo dove indicato. I comandi contrassegnati con
(*) usano nomi di pacchetto o di esempio che non ho verificato uno per uno: controllare prima.

**B1 — Costo di build dello stack egui + wgpu.**

```sh
git clone --depth 1 --branch 0.38.1 https://github.com/emilk/egui /tmp/egui
cd /tmp/egui
cargo build --release -p egui_demo_app --timings        # (*) a freddo: tempo e report HTML
touch crates/egui_demo_app/src/main.rs
time cargo build --release -p egui_demo_app             # incrementale
du -sh target
```

**B2 — Decodifica H.264 software contro VAAPI, sugli stream che esistono già.**

```sh
gst-launch-1.0 -v rtspsrc location=rtsp://<pi>:8554/color latency=0 ! rtph264depay ! h264parse \
  ! avdec_h264 ! fpsdisplaysink text-overlay=false video-sink=fakesink sync=false
gst-launch-1.0 -v rtspsrc location=rtsp://<pi>:8554/color latency=0 ! rtph264depay ! h264parse \
  ! vah264dec ! fpsdisplaysink text-overlay=false video-sink=fakesink sync=false
pidstat -u -p "$(pgrep -n gst-launch-1.0)" 1 30         # CPU del decoder in ciascun caso
vainfo                                                  # profili VAAPI disponibili
```

**B3 — Latenza glass-to-glass.** Puntare la D455 su un cronometro al millisecondo, affiancare la
finestra del player, fotografare entrambi e sottrarre. Ripetere per ciascun percorso:

```sh
ffplay -fflags nobuffer -flags low_delay -rtsp_transport udp rtsp://<pi>:8554/color
xdg-open http://<pi>:8889/color/          # WebRTC; prima pubblicare 8189/udp in compose.yaml
xdg-open http://<pi>:8888/color/index.m3u8  # HLS, atteso di vari secondi
```

**B4 — WebGPU sulla macchina dell'operatore.** Aprire `chrome://gpu` e <https://webgpureport.org>;
annotare browser, versione, GPU, driver, X11 o Wayland. Ripetere sul tablet.

**B5 — Carico di rete e frequenze reali, sul Pi, a camera già accesa da chi la sta usando.**

```sh
ros2 topic hz /d455/color/image_raw
ros2 topic bw /d455/color/image_raw
ros2 topic bw /d455/depth/image_rect_raw
ros2 topic delay /d455/color/image_raw
```

**B6 — Interoperabilità di un client Rust senza ROS con il robot.** Sul robot, in un terminale di
prova e non nei container in esecuzione:

```sh
export RMW_IMPLEMENTATION=rmw_zenoh_cpp
ros2 run rmw_zenoh_cpp rmw_zenohd &
ros2 run demo_nodes_cpp talker
```

Sul PC, in un progetto nuovo:

```sh
cargo new zenoh_probe && cd zenoh_probe
cargo add hiroz@0.2.1 tokio --features tokio/full       # (*) verificare nome delle feature
cargo run --release     # sottoscrivere /chatter e misurare ricezione e latenza
```

Ripetere con `ros2-client` 0.12.1 e `--features zenoh`, e con il backend `dds` senza `rmw_zenoh`.

**B7 — Lettura dei formati reali di Hexy.**

```sh
git clone --depth 1 --branch v0.9.0 https://github.com/mxpv/openusd /tmp/openusd && cd /tmp/openusd
cargo run --release -p openusd --example usdtree -- /percorso/hexy.usd
cargo run --release -p openusd --example usdcat  -- /percorso/hexy.usdc
usdtree /percorso/hexy.usd       # riferimento Pixar: confrontare l'albero dei prim
```

Per le mesh: un programma di dieci righe con `mesh_loader::Loader::default().load(path)` su ogni DAE
di `src/hexapod_description`, contando vertici e facce.

**B8 — Grafici.** 18 serie x 30 000 punti in `egui_plot` 0.39 e in uPlot, misurando il tempo di
frame con e senza decimazione. Richiede di scrivere il programma: è il primo passo del prototipo.

**B9 — Il confronto che conta davvero.** Lo stesso prototipo minimo (video + percorso proiettato +
18 angoli) con Rerun via SDK e con un `QQuickItem` in Qt, cronometrando le ore spese. È l'unico modo
di sostituire le stime [S] di G9 con un dato.

---

## Vincoli per le altre aree

- **Distro ROS 2**: nulla qui obbliga a lasciare **Jazzy**. `foxglove_bridge` 3.7.1, `rosbridge_suite`
  2.8.0 e `rmw_zenoh` 0.2.13 sono rilasciati per Jazzy [V]. Kilted è end-of-life, Lyrical è attiva
  [V]: se un'altra area propone Kilted, è da respingere.
- **Qt**: RViz su Jazzy è Qt 5, su Lyrical e Rolling Qt 6 [V]. Una dashboard Qt 6 che riusi
  `rviz_rendering` richiede Lyrical. **Conflitto potenziale da riportare nella sintesi.**
- **Middleware**: un client Rust senza ROS installato richiede sul robot `rmw_zenoh_cpp`, oppure un
  bridge WebSocket. Se l'area A sceglie Zenoh per il collegamento con la macchina remota, la
  dashboard ne beneficia senza costi aggiuntivi.
- **Percezione (area B)**: pubblicare immagini **con timestamp** utilizzabile dall'overlay, e una
  depth **metrica** compressa senza perdita se la dashboard deve mostrare la nuvola; la heatmap JET
  attuale non lo permette. Pubblicare `CameraInfo` e la trasformata camera -> base.
- **Locomozione (area D)**: pubblicare appoggi pianificati e percorso in un frame noto, e
  `JointState` con i nomi dell'URDF; dichiarare che sono valori comandati.
- **Formati (area F)**: la dashboard carica URDF + mesh; USD resta nella pipeline di conversione, con
  OpenUSD di Pixar. `openusd` (Rust) e LightUSD (ex TinyUSDZ, con conversione MJCF <-> USD
  dichiarata) sono candidati che l'area F dovrebbe valutare.
- **Rete**: per WebRTC va pubblicata la porta 8189/UDP e impostato `webrtcAdditionalHosts` (già
  annotato come non provato in `doc/camera-streaming.md`).

---

## Cosa non sono riuscito a verificare

- Benchmark indipendenti tra toolkit GUI su video e point cloud: nessuno trovato.
- Esperienze pubblicate di team di robotica passati a Rust: non cercate.
- Licenze correnti di QCustomPlot e Qwt; versione di Qt in Ubuntu 24.04; stato e licenza di `QRhi`.
- Se `WebGPURenderer` di three.js è dichiarato pronto per la produzione (la pagina non lo dice).
- Matrice di supporto di WebCodecs per browser, oltre a quanto riporta la documentazione di Rerun.
- Stabilità delle API di estensione del viewer di Rerun (compete all'altro ricercatore).
- Compatibilità di filo tra Zenoh 1.10 e il `rmw_zenoh` 0.2.13 di Jazzy.
- Dettagli di Babylon.js e React Three Fiber oltre versione e licenza.
- Date esatte di egui 0.37.0 e 0.38.0 (il changelog non le riporta nel titolo).
- Se `rosidl_generator_rs` è attivo di default nella generazione dei messaggi o va richiesto.

---

## Fonti

Tutte consultate il 2026-12-25.

| URL | Tipo | Cosa ne ho ricavato |
|---|---|---|
| `gh api repos/<owner>/<repo>` e `/releases/latest` per 60 repository | API GitHub | data dell'ultimo push, archiviazione, licenza, ultima release di ogni candidato |
| `https://crates.io/api/v1/crates/<nome>` per circa 65 crate | registro ufficiale | versione stabile, data, licenza, download, feature (`mcap`, `foxglove`, `slint`) |
| <https://github.com/emilk/egui> (README, CHANGELOG, `examples/`) | repository | maturità dichiarata, cadenza delle release, 3D, accessibilità, assenza di video |
| <https://github.com/emilk/egui/issues/5566> | issue | widget video richiesto e non presente |
| <https://github.com/gfx-rs/wgpu> (release, issue #1583, #8740) | repository | cadenza delle major, problemi su Raspberry Pi |
| <https://github.com/bevyengine/bevy> (release, `examples/`) | repository | cadenza, funzioni 3D |
| <https://github.com/slint-ui/slint/blob/master/LICENSE.md> | repository | tripla licenza, esclusione dell'embedded dalla Royalty-free |
| <https://github.com/gpuweb/gpuweb/wiki/Implementation-Status> | wiki ufficiale W3C | stato di WebGPU per browser e piattaforma |
| <https://rerun.com/docs/reference/video> | documentazione | come Rerun decodifica il video, limiti |
| `gh api repos/rerun-io/rerun/languages` e `contents/examples/rust` | API GitHub | dimensione del codice, esempi di estensione |
| <https://doc.qt.io/qt-6/licensing.html> | documentazione | moduli GPLv3 |
| <https://doc.qt.io/qt-6/qtquick3d-index.html> | documentazione | Qt Quick 3D: commerciale o GPLv3 |
| <https://doc.qt.io/qt-6/qt-releases.html> | documentazione | 6.12.1, 6.8 LTS, date di supporto |
| <https://doc.qt.io/qt-6/qtmodules.html> | documentazione | moduli deprecati |
| <https://doc.qt.io/qt-6/qtmultimedia-index.html> | documentazione | backend, licenza, limiti su ARM |
| <https://doc.qt.io/qt-6/wasm.html> | documentazione | stato di Qt for WebAssembly |
| <https://github.com/KDAB/KDDockWidgets> (README) | repository | GPL-2.0/3.0 o commerciale |
| <https://github.com/githubuser0xFFFF/Qt-Advanced-Docking-System> | repository | LGPL-2.1, v5.1.1 |
| `gh api repos/ros2/rviz/contents/rviz_rendering/package.xml?ref=<distro>` | repository | Qt 5 su Jazzy, Qt 6 su Lyrical e Rolling |
| <https://threejs.org/docs/pages/WebGPURenderer.html> | documentazione | ripiego su WebGL 2, limiti |
| <https://v2.tauri.app/reference/webview-versions/> | documentazione | WebKitGTK su Linux |
| <https://github.com/tauri-apps/tauri> (release, issue CEF) | repository | 2.13.1 stabile, 3.0 alpha, runtime CEF |
| <https://github.com/eclipse-zenoh/zenoh-ts> (README) | repository | dipendenza dal plugin remote-api |
| <https://github.com/ros2-rust/ros2_rust> (README) | repository | funzioni di `rclrs`, assenza di garanzie di stabilità |
| <https://github.com/ros2-rust/rosidl_rust> (README) | repository | pacchetti per distro |
| `gh api repos/ros/rosdistro/contents/<distro>/distribution.yaml` e `index-v4.yaml` | indice ufficiale ROS | cosa è rilasciato in ogni distro, stato delle distro |
| <https://github.com/sequenceplanner/r2r> (README) | repository | funzioni, distro, changelog |
| <https://github.com/Atostek/ros2-client> (README) | repository | backend DDS e Zenoh, compatibilità |
| <https://github.com/ZettaScaleLabs/ros-z> (README, `docs/`) | repository | rinominato Hiroz, stato sperimentale, distro |
| <https://github.com/roslibrust/roslibrust> (README) | repository | backend disponibili |
| <https://github.com/ros2/rmw_zenoh/blob/rolling/docs/design.md> | documentazione di progetto | formato delle key expression, CDR, attachment |
| <https://github.com/foxglove/foxglove-sdk> (README) | repository | SDK in Rust, bridge ROS incluso |
| <https://github.com/mxpv/openusd> (README, `COMPLIANCE.md`, `Cargo.toml`, commit, contributori) | repository | copertura di USD in Rust, maturità |
| <https://github.com/AndrejOrsula/pxr_rs>, <https://github.com/anderslanglands/bbl-usd> | repository | binding fermi a OpenUSD 22.11 e 23.08 |
| <https://github.com/lighttransport/tinyusdz> (README) | repository | rinominato LightUSD, v1.0.0, USD Physics |
| <https://github.com/openrr/mesh-loader> (README) | repository | STL, COLLADA, OBJ |
| <https://github.com/gkjohnson/urdf-loaders> (README) | repository | URDF in three.js |
| <https://opensource.googleblog.com/2023/06/rust-fact-vs-fiction-5-insights-from-googles-rust-journey-2022.html> | blog aziendale con dati | curva di apprendimento |
| <https://blog.google/security/rust-in-android-move-fast-fix-things/> | blog aziendale con dati | rollback, code review, revisioni |
| <https://blog.rust-lang.org/2026/03/02/2025-State-Of-Rust-Survey-results/> | blog ufficiale Rust | problemi principali segnalati |
| `/home/pi/workspace/hexapod_ws/doc/camera-streaming.md` | repository del progetto | catena video esistente, porte, heatmap depth |
