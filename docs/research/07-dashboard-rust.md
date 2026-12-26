# Area G — Dashboard e Rust

Legenda: **[V]** verificato sulla fonte primaria, **[R]** riportato da terzi e non confermato,
**[S]** stima. Tutte le fonti sono state consultate il 25 dicembre 2026. Nessun benchmark è stato
eseguito: dove manca una misura, il testo lo dice.

## Conclusione

**Adottare, non costruire.** Subito Foxglove desktop (piano Free) con `foxglove_bridge` 3.7.1 sul
robot; Lichtblick (MPL-2.0) tenuto pronto come uscita; nessuna dashboard scritta da zero, in nessun
linguaggio. Riscrivere in Rust da zero **non vale il costo**: 30-45 settimane-persona [S] contro
2-6 [S] per configurare uno strumento esistente, e il vantaggio di Rust qui non è la prestazione.
Se un giorno servirà codice proprio, il linguaggio dipende da un solo requisito: con browser e
tablet obbligatori, Rust **estendendo Rerun**; con il solo desktop, C++/Qt. Nessuna misura
indipendente di prestazioni esiste per nessuna delle sei opzioni: è la lacuna principale di questa
ricerca, e i benchmark per colmarla sono elencati in fondo.

## Candidati considerati

### G1-G3. Strumenti esistenti

Date e licenze lette dai repository il 25/12/2026 [V].

| Strumento | Manutenzione | Licenza | Requisiti | Maturità | Esito |
|---|---|---|---|---|---|
| Foxglove (app) | 3.8.x, dicembre 2026; più patch a settimana | Proprietaria, closed source; piano Free | Desktop Linux (deb amd64 e arm64), web; account | Prodotto commerciale maturo | **Scelto per subito** |
| `foxglove_bridge` (in `foxglove/foxglove-sdk`) | ros-v3.7.1, 15/12/2026 | MIT | ROS 2, C++ | Maturo | Componente lato robot |
| Lichtblick | v1.32.1, 17/12/2026; release circa mensili | MPL-2.0 | Desktop Linux/Win/macOS, web, Docker; Node 24 per compilare | Attivo, team minuscolo | **Riserva** |
| Rerun | 0.47.0, 16/12/2026; release circa settimanali | MIT / Apache-2.0 | Nativo (wgpu), web WASM; SDK Python/Rust/C++ | "Expect breaking changes" | Base da estendere, solo se Rust |
| Rewire (bridge ROS 2 -> Rerun) | v0.18.0, 06/12/2026 | Nessuna licenza, binario closed source | Linux x86_64/aarch64, macOS | 9 mesi di vita, 1 autore, 36 stelle | Scartato: binario senza termini d'uso |
| `rosbag2_storage_rrd` (Rerun) | push 16/11/2026 | Apache-2.0 | rosbag2 | "Experimental", 14 stelle | Da osservare |
| `rerun-io/cpp-example-ros2-bridge` | ultimo push 24/07/2026 | Apache-2.0 | — | Esempio | Scartato: archiviato |
| RViz2 | push 24/12/2026 | BSD-3-Clause-Clear | ROS 2 + Qt sul PC | Maturo | Scartato come dashboard: strumento di debug, niente web |
| `rviz_2d_overlay_plugins` | 1.4.3, 09/12/2026 | BSD-3-Clause | RViz2 | Mantenuto | Scartato: HUD sulla vista 3D, non proiezione sulla camera |
| PlotJuggler | 4.2.3, 21/12/2026 | MPL-2.0 | Qt, desktop | Maturo | Complemento per le serie temporali; niente 3D né overlay |
| Vizanti | push 20/12/2026 (branch `ros2`) | BSD-3-Clause | rosbridge, browser | Hobbistico, nessuna release | Scartato: mission planner 2D per robot outdoor |
| rosboard | push 21/08/2026, nessuna release | NOASSERTION | Python, browser | Poco mantenuto | Scartato: niente overlay né URDF |
| ros3djs | 1.1.0 del 2022 | BSD | Browser | Fermo | Scartato: è scrivere da zero in web |
| Webviz (Cruise) | ultimo push 17/12/2022 | Apache-2.0 | — | Abbandonato | Scartato |
| `foxglove/studio` | v2.9.0 del 18/07/2024 | — | — | Archiviato | Scartato: sostituito da Lichtblick |
| Viser | v1.1.1 (09/2026), push 20/12/2026 | Apache-2.0 | Python, browser | Attivo | Scartato: libreria 3D per prototipi, non dashboard ROS |
| MeshCat | push 06/2026, release 2021 | MIT | three.js | Stabile, minimale | Scartato: solo 3D |
| Grafana | non verificato oggi | AGPL-3.0 [S] | Database di serie temporali | Maturo | Scartato: niente video né 3D sincroni |
| Formant e altri cloud | — | A pagamento | — | — | Scartati: a pagamento |

### G4. Stack Rust per scrivere da zero

Versioni e date da crates.io e dai repository [V]. Download degli ultimi 90 giorni, come indice di
adozione [V]: egui 14,4 M; wgpu 31,3 M; tauri 26,2 M; bevy 2,8 M; slint 1,9 M; dioxus 1,9 M;
iced 1,2 M.

| Stack | Manutenzione | Licenza | Requisiti e funzioni | Maturità | Esito |
|---|---|---|---|---|---|
| egui / eframe | 0.38.1, 15/12/2026 | MIT OR Apache-2.0 | 3D via `egui-wgpu`; `egui_tiles` 0.19.0, `egui_dock` 0.23.0, `egui_plot` 0.39.0; web via WASM (WebGL o WebGPU) | pre-1.0, cinque minor nel 2026 | **Lo stack, se Rust** |
| wgpu | 31.0.1, 05/12/2026 | MIT OR Apache-2.0 | È il renderer; Vulkan o GLES su nativo | major ogni circa 3 mesi | Base di tutto |
| Bevy (+ `bevy_egui` 0.43.2) | 0.20.1, 28/10/2026 | MIT OR Apache-2.0 | Motore completo: glTF, animazione, gizmo; UI comunque egui | pre-1.0, tre release l'anno | Riserva, se il 3D domina |
| Slint | 1.19.1, 24/11/2026 | GPL-3.0 / Royalty-free 2.0 / commerciale | Nessun 3D integrato; texture wgpu dietro `unstable-wgpu-*`; nessun docking | 1.x stabile | Scartato: 3D instabile, docking assente, licenza |
| Tauri | 2.13.1, 12/12/2026 (3.0.0-alpha.7) | Apache-2.0 OR MIT | Guscio di un frontend web; su Linux usa WebKitGTK | 2.x stabile | Scartato come stack: è un guscio dell'opzione 6 |
| Dioxus | 0.7.10, 27/11/2026 (0.8 alpha) | MIT OR Apache-2.0 | UI a DOM, nessun 3D, nessun docking | pre-1.0 | Scartato |
| iced | 0.14.0, 07/12/2025 | MIT | Widget `shader` su wgpu; nessun docking maturo | pre-1.0, una release l'anno | Scartato |
| Makepad | `makepad-widgets` 1.0.0, 13/05/2025 | MIT OR Apache-2.0 | Shader e widget propri | 3 656 download recenti | Scartato: ecosistema minimo |
| GPUI | 0.3.0, 09/12/2026 | Apache-2.0 | Niente 3D, niente web | pre-1.0 | Scartato: nato per un editor |
| Floem | 0.2.0, 14/11/2024 | MIT | Niente 3D | pre-1.0 | Scartato: nessuna release da due anni |
| Xilem | 0.5.0, 03/12/2026 | Apache-2.0 | Niente 3D | Sperimentale | Scartato |
| Leptos | 0.8.23, 31/10/2026 | MIT | È DOM, solo web | pre-1.0 | Scartato: framework web |
| three-d | 0.19.0, 17/04/2026 | MIT | OpenGL/WebGL, non wgpu | Un manutentore | Scartato |
| rend3 | 0.3.0, 2022; ultimo push 08/07/2024 | Apache-2.0 | — | Archiviato | Scartato |
| Fyrox | 1.0.1, 28/03/2026 | MIT | Motore di gioco con editor e UI propria | 1.x | Scartato |
| kiss3d | 0.47.0, 04/10/2026 | BSD-3-Clause | 3D semplice, niente docking | pre-1.0 | Solo prototipi usa e getta |

### G5. Componenti per C++/Qt

| Componente | Manutenzione | Licenza | Requisiti e note | Maturità | Esito |
|---|---|---|---|---|---|
| Qt 6 | 6.12.1, supporto fino al 30/09/2031; 6.8 LTS (6.8.9) fino all'08/10/2029 [V] | LGPLv3 / GPL / commerciale | Patch LTS subito solo ai clienti commerciali [V] | Alta | Base dell'opzione 5 |
| Qt Quick 3D | in 6.12.1 | Commerciale o GPLv3, niente LGPL [V] | Il modo rapido di avere il 3D | Alta | Utilizzabile solo accettando la GPL |
| Qt Graphs | in 6.12.1 | GPLv3 [V] | Sostituto di Qt Charts | Alta | Come sopra |
| Qt 3D, Qt Charts, Qt Data Visualization | — | — | Tra i "Deprecated Add-Ons" [V] | Deprecati | Scartati |
| Qt Multimedia | 6.12.1 | LGPLv3 o GPLv2 [V] | Backend FFmpeg di default; latenza non documentata | Alta | Da misurare |
| KDDockWidgets | v2.5.1, 23/10/2026 | GPL-2.0 o GPL-3.0, oppure commerciale [V] | Docking | Alta | Scartato per un progetto MIT |
| Qt Advanced Docking System | v5.1.1, 20/08/2026 | LGPL-2.1 [V] | Docking compatibile con codice MIT | Alta | Scelto, se Qt |
| `rviz_rendering` (OGRE) | Jazzy 14.1.25 | BSD-3-Clause-Clear [V] | Qt 5 su Jazzy, Qt 6 su Lyrical e Rolling [V] | Alta | Riuso possibile, lega alla distro |
| OpenUSD C++ | v26.11.1, 21/10/2026 | Tomorrow Open Source Technology License [V] | Hydra/Storm disponibile [R] | Alta | Non necessario alla dashboard |
| QCustomPlot, Qwt | non verificati oggi | GPLv3 e LGPL con eccezioni [R] | — | — | Da verificare prima dell'uso |

### G6. Componenti per il web puro

| Componente | Manutenzione | Licenza | Requisiti e note | Maturità | Esito |
|---|---|---|---|---|---|
| three.js | r188, 21/12/2026 | MIT | `WebGPURenderer` con ripiego automatico su WebGL 2 [V] | Alta | Renderer, se web |
| React Three Fiber | v9.8.2, 15/10/2026 | MIT | Strato React su three.js | Non approfondito | — |
| Babylon.js | 9.40.0, 14/12/2026 | Apache-2.0 | Motore completo | Non approfondito | Alternativa a three.js |
| urdf-loaders | v0.13.1, 08/07/2026 | Apache-2.0 | URDF in three.js, Xacro con `xacro-parser` [V] | Attivo | Caricamento del modello |
| roslibjs | 2.1.0, 03/03/2026 | Nessuna rilevata dall'API [V], BSD [R] | Client di rosbridge | Attivo | Trasporto universale, JSON |
| rosbridge_suite | Jazzy 2.8.0 | BSD-3-Clause | Rilasciato per Humble, Jazzy, Kilted, Lyrical, Rolling [V] | Maturo | Riserva al bridge Foxglove |
| zenoh-ts | 1.10.2, 28/10/2026 | EPL-2.0 OR Apache-2.0 | Richiede `zenoh-plugin-remote-api` su `zenohd`; non funziona in Node.js [V] | Attivo | Ha senso con `rmw_zenoh` |
| uPlot | 1.6.32, 14/03/2025 | MIT | Serie temporali su canvas | Stabile | Grafici |
| MediaMTX | v1.23.0, 21/12/2026 | MIT | Già in uso: RTSP 8554, HLS 8888, WebRTC 8889 [V] | Maturo | Video |
| Electron | v45.8.2, 18/12/2026 | MIT | Porta il proprio Chromium | Maturo | Guscio desktop |
| Tauri 2 | 2.13.1 | Apache-2.0 OR MIT | WebKitGTK su Linux | Stabile | Scartato su Linux per video e 3D |

### G7. ROS 2 da Rust

| Crate | Manutenzione | Licenza | Serve ROS installato? | Maturità | Esito |
|---|---|---|---|---|---|
| rclrs (ros2-rust) | 0.8.0, 23/09/2026 | Apache-2.0 | Sì (rcl) | "no stability guarantees for the moment" [V] | Scartato per la dashboard: lega a una distro |
| `rosidl_generator_rs` | 0.5.0 | Apache-2.0 | — | Rilasciato in Humble, Jazzy, Kilted, Lyrical, Rolling [V] | Generatore di messaggi |
| r2r | 0.9.7, 13/09/2026 | MIT AND Apache-2.0 | Sì (rcl) | Humble, Iron, Jazzy, Lyrical [V] | Come rclrs |
| ros2-client + RustDDS | 0.12.1, 26/10/2026; RustDDS 0.15.1 | Apache-2.0 | No | Generazione `.msg` "experimental" [V] | Candidato (backend `dds` e `zenoh`) |
| Hiroz (ex `ros-z`) | 0.2.1, 24/10/2026 | Apache-2.0 | No | "experimental software" [V] | Candidato per Zenoh diretto |
| roslibrust | 0.26.0, 25/09/2026 | MIT | No | Attivo | Candidato (backend rosbridge, Zenoh, Hiroz) |
| rosrust | 0.9.12, 03/02/2025 | MIT | — | Solo ROS 1, fermo | Scartato |
| zenoh | 1.10.2, 28/10/2026 | EPL-2.0 OR Apache-2.0 | No | Stabile 1.x | Libreria sotto `rmw_zenoh` |
| cdr | 0.2.4, 24/01/2021 | MIT/Apache-2.0 | — | Fermo da quasi sei anni | Scartato |
| cdr-encoding | 0.11.0, 26/06/2026 | Apache-2.0 | — | Mantenuto | Decodifica CDR |
| ros2_message | 0.0.5, 12/07/2024 | MIT | — | 69 download recenti | Scartato: abbandonato di fatto |
| mcap | 0.26.0, 19/10/2026 | MIT | No | Maturo, 3,6 M download recenti [V] | Lettura e scrittura MCAP |
| foxglove (SDK) | 0.34.0, 18/12/2026 | MIT | No | Più release al mese | Lato server; nessun client Rust |

### G8. Formati in Rust

| Crate | Manutenzione | Licenza | Cosa fa | Maturità | Esito |
|---|---|---|---|---|---|
| urdf-rs | 0.10.1, 06/12/2026 | Apache-2.0 | Parser URDF | Mantenuto, 824 k download recenti | Scelto |
| k | 0.32.0, 10/09/2024 (push 06/2026) | Apache-2.0 | Cinematica da URDF | Lento ma vivo | Utilizzabile |
| gltf | 1.4.1, 10/05/2024 (push 05/2026) | MIT OR Apache-2.0 | glTF 2.0 | Stabile, 4,6 M download recenti | Utilizzabile |
| ufbx | 0.11.8, 13/12/2026 | MIT OR Unlicense | Binding della libreria C `ufbx` (FBX) | Mantenuto | Utilizzabile |
| fbxcel | 0.9.0, 29/10/2022 | MIT OR Apache-2.0 | Parser FBX di basso livello | Fermo | Scartato |
| mesh-loader | 0.1.13, 15/10/2024 (push 02/2026) | Apache-2.0 | STL, COLLADA, OBJ | "commonly used in robotics" [V] | Scelto per le mesh |
| collada | 0.17.0, 06/12/2025 | MIT | COLLADA | 1 127 download recenti | Scartato: marginale |
| openusd (mxpv) | 0.9.0, 20/11/2026; commit il 24/12/2026 | MIT (schemi sotto licenza OpenUSD) | USD in puro Rust | Attivo, pre-1.0 | L'unico USD credibile in Rust |
| usd (luke-titley/usd-rs) | 0.0.9, 21/12/2020 | Apache-2.0 | Binding C++ | Morto (push 01/2024) | Scartato |
| pxr (AndrejOrsula/pxr_rs) | 0.2.0, 27/04/2024 | MIT OR Apache-2.0 | Binding su OpenUSD 22.11 | "not ready for production use" [V] | Scartato |
| bbl-usd | push 16/11/2025 | Apache-2.0 | Wrapper C99, OpenUSD 23.08 | Fermo | Scartato |
| LightUSD (ex TinyUSDZ) | v1.0.0, 09/11/2026 | Propria (Apache-2.0 [R]) | C++17: usda, usdc, usdz, USD Physics | Attivo; nessun crate Rust [V] | Segnalato all'area formati |

## Analisi

### Tabella comparativa delle sei opzioni

I costi sono settimane-persona [S], per una persona a tempo pieno con il robot che pubblica già i
dati: "prototipo" è video + overlay di un percorso + angoli dei 18 giunti; "completa" aggiunge
modello 3D animato, depth e infrarossi, point cloud, overlay di appoggi e ostacoli con distorsione
corretta, grafici, layout salvabili, replay MCAP, impacchettamento. Sono intervalli, non impegni.

| Criterio | 1. Foxglove + estensioni TypeScript | 2. Lichtblick (adottare o forkare) | 3. Estendere Rerun | 4. Rust da zero (egui + wgpu) | 5. C++/Qt | 6. Web puro (TypeScript + WebGPU/three.js) |
|---|---|---|---|---|---|---|
| Prestazioni misurate | **Nessuna misura indipendente.** Electron/WebGL [S]; griglie 2000x2000 possono far perdere frame [V] | **Nessuna misura indipendente.** Stessa base, senza i miglioramenti del 3.x; issue #1569 aperta [V] | **Nessuna misura indipendente.** Limiti dichiarati: molte entità (#7115), nuvole da milioni di punti (#1136) [V] | **Nessuna misura.** Equivalente a Qt [S]; il video nativo va costruito | **Nessuna misura.** Equivalente a Rust [S]; latenza di Qt Multimedia ignota | **Nessuna misura.** WebRTC e WebCodecs con decodifica hardware del browser; GC e main thread unico [R] |
| Stabilità | App aggiornata dal fornitore, più patch a settimana; API delle estensioni senza garanzie scritte [V] | Release mensili, semver 1.x; un solo sviluppatore attivo [V] | Breaking change quasi a ogni release settimanale, per dichiarazione [V] | Bassa: cinque minor di egui nel 2026, major di wgpu ogni circa 3 mesi [V] | **Alta** | Media |
| Personalizzazione | Pannelli custom in TypeScript (`.foxe`); non si disegna dentro i pannelli Image e 3D esistenti [S] | Stessa API di base, più il codice sorgente | Viste e visualizer in Rust, ricompilando il viewer; solo nativo [V] | Totale | Totale | Totale |
| Integrazione ROS 2 | `foxglove_bridge` da apt [V] | Stesso bridge; compatibilità con il 3.x non verificata | Nessun bridge live ufficiale maturo: nodo proprio con l'SDK [V] | Via bridge o Zenoh; nessuna libreria con API stabile [V] | **`rclcpp` diretto** | Via bridge (rosbridge, WebSocket di Foxglove, zenoh-ts) |
| Formati | URDF; mesh glTF, STL, COLLADA, OBJ; MCAP nativo; H.264, H.265, VP9, AV1; USD no [V] | Come Foxglove; H.264 e H.265 presenti nel codice [V] | URDF e MJCF; mesh stl, obj, glb/gltf, dae; MCAP solo lettura; H.264/H.265 "unstable"; USD no [V] | `urdf-rs`, `mesh-loader`, `gltf`, `ufbx`, `mcap`; USD con `openusd` 0.9 [V] | Tutto, con **OpenUSD nativo** [V] | `urdf-loaders`; USD con LightUSD in WASM [R] |
| Costo per una persona [S] | 0,5-1 prototipo; 2-6 completa | Come l'opzione 1, più le prove di compatibilità; un fork vero non è stimato | 1-2 prototipo; 10-18 completa | 5-8 prototipo; **30-45** completa | 2-3 prototipo; 16-24 (via GPL) o 20-30 (via LGPL) | 2-4 prototipo; 20-30 completa |
| Desktop Linux | Sì (deb amd64 e arm64) [V] | Sì [V] | Sì [V] | Sì, nativo | Sì | Sì, con Electron |
| Browser e tablet | Web sì [V]; tablet via browser [S] | Web sì, anche servito dal robot [V]; tablet via browser [S] | Web sì (WASM, massimo 4 GiB) [V], **senza** le estensioni Rust; tablet non verificato | Sì via WASM, con ripiego WebGL obbligatorio | Di fatto no | **Sì, nativo** |
| Licenza | Proprietaria, con account, **revocabile** | MPL-2.0 | MIT / Apache-2.0 | MIT / Apache-2.0 | LGPL, con moduli GPLv3 | MIT / Apache-2.0 |
| Competenza già presente | No (TypeScript) | No (TypeScript) | No (Rust) | No (Rust) | **Sì** | No (TypeScript, frontend) |

### G1. Opzione 1: Foxglove con estensioni TypeScript

Foxglove è l'unico dei tre strumenti maggiori che copre senza scrivere codice di visualizzazione i
tre requisiti duri: overlay sulla camera, URDF animato dai giunti, 18 serie temporali.

- **Camera e overlay** [V]: il pannello Image accetta immagini raw e compresse e video H.264,
  H.265, VP9, AV1; disegna annotazioni 2D (`foxglove.ImageAnnotations`, in pixel, senza
  calibrazione) ed entità 3D proiettate sull'immagine quando c'è un topic di calibrazione. Modelli
  di distorsione: `plumb_bob`, `rational_polynomial`, `kannala_brandt`, `fisheye62`. Il 3D richiede
  "Rectify" attivo: si guarda l'immagine raddrizzata, non quella originale. Gli overlay devono
  avere stesso `frame_id` e stesse dimensioni dell'immagine; la sincronizzazione bufferizza al più
  250 timestamp. Avvertenza ufficiale sul video: "it may be impossible to guarantee that a video
  stream can be decoded with zero latency on all platforms".
- **Modello 3D** [V]: URDF da `/robot_description`, da topic, URL o file; animazione da TF oppure
  da `JointState` (il messaggio ROS con nome e angolo di ogni giunto), con un vincolo: "Each joint
  states message must list every joint in the URDF". Mesh: glTF (preferito), STL, COLLADA, OBJ.
  La decisione trasversale 10 fissa **OBJ per il visuale e STL per le collisioni**: entrambi sono
  letti dal pannello 3D e serviti al client dal bridge (capability `assets`, che risolve
  `package://` sul robot), quindi sul PC non va installato nulla.
- **Bridge** [V]: il bridge ROS 2 vive ora in `foxglove/foxglove-sdk` (il vecchio
  `ros-foxglove-bridge` è solo ROS 1). Versione 3.7.1, MIT, installabile con
  `sudo apt install ros-$ROS_DISTRO-foxglove-bridge`; whitelist dei topic, QoS best-effort per
  topic, coda di 1024 messaggi per client con scarto dei più vecchi. Sulla LAN ci si collega a
  `ws://<robot>:8765`. Le immagini Docker ufficiali sono solo `linux/amd64`. Il README non nomina
  `rmw_zenoh`: il bridge è un nodo `rclcpp` e dovrebbe usare il middleware configurato [S].
- **Estensioni** [V]: TypeScript, pacchetto `.foxe`; pannelli custom, message converter, topic
  alias, data loader in WASM. Nessuna dichiarazione di stabilità dell'API.

**I limiti, senza attenuarli.**

1. **È chiuso.** Il codice dell'app è chiuso dal 2024 e `foxglove/studio` è archiviato [V]. Non
   esiste un tracker pubblico: un difetto dell'app non si può né diagnosticare né correggere.
2. **Il piano gratuito può essere chiuso.** I termini (aggiornati al 28/05/2025) [V] dicono che i
   servizi gratuiti sono "AS-IS" e che Foxglove può terminarli "in its sole discretion and for any
   or no reason", anche senza preavviso (2.5); i termini modificati valgono subito per i servizi
   gratuiti (12.5). La FAQ dei prezzi dice "Will remain free forever" [V]: è una frase di
   marketing, e i termini la contraddicono nel solo punto che conta.
3. **Altri vincoli dei termini** [V]: licenza non esclusiva e non trasferibile; vietati il reverse
   engineering (3.3) e l'uso per costruire un prodotto concorrente (3.4(j)); Foxglove può usare i
   dati del cliente per "improve, train, and develop" i propri prodotti (6.2). L'uso commerciale
   sul piano Free non è vietato in modo esplicito.
4. **Limiti del piano Free** [V]: 3 utenti (developer seat), 5 dispositivi, 10 GB di storage,
   1 progetto, 10 layout di organizzazione; **nessun layout personale**, nessun accesso remoto,
   nessun viewer incorporabile, niente comparison mode, niente cronologia dei layout. Il piano Pro
   costa 20 $/mese più consumo; l'accesso remoto è solo a pagamento; il piano Academic richiede
   un'email `.edu` o `.ac`.
5. **Account.** La modalità senza account esiste ma la pagina è marcata Enterprise [V]. Che l'app
   chieda il login al primo avvio e poi funzioni offline è riportato da un utente nel 2024 [R,
   datato]. Quanto a lungo resti utilizzabile senza rete non è documentato.
6. **Non verificato**: le celle "Desktop app", "Local extension development" e "User scripts"
   della colonna Free non erano leggibili. La documentazione dice che le estensioni locali
   richiedono un developer seat [V]; il Free ne include tre, quindi dovrebbero funzionare [S].
7. **Prestazioni non dimostrabili.** L'app è Electron/Chromium, con rendering WebGL [S]: se non
   basta, non si può intervenire.

### G2. Opzione 2: Lichtblick

Fork MPL-2.0 di Foxglove Studio, con copyright BMW AG; l'organizzazione esiste dal 31/01/2024 [V].
La MPL-2.0 è copyleft a livello di file: l'uso commerciale è permesso, le modifiche ai file MPL
vanno ripubblicate. Dodici release nel 2026, 1307 stelle, 105 issue aperte [V]. Nessun account,
telemetria spenta di default, immagine Docker servibile dal robot o dalla LAN [V].

I limiti: degli ultimi 100 commit (11-24 dicembre 2026) 44 sono di dependabot, 22 di bot, 33 di un
solo sviluppatore e 1 di un secondo [V]: il **bus factor è di fatto uno**. Nel codice mancano
`kannala_brandt` e `fisheye62`; ci sono `rational_polynomial`, `CompressedVideo`, `h265`,
`registerMessageConverter`, `registerTopicAliases` e `registerCameraModel` [V, con il limite
dell'indice di ricerca di GitHub]. Due compatibilità decisive **non sono verificate**: che un
`.foxe` scritto oggi per Foxglove 3.x si carichi in Lichtblick, e che Lichtblick parli con
`foxglove_bridge` 3.x, riscritto sull'SDK. Finché non sono provate, Lichtblick è una riserva
dichiarata, non una riserva collaudata.

"Forkare" Lichtblick significa mantenere un'applicazione Electron in TypeScript: l'opzione 6 con
un punto di partenza migliore, non un'opzione più economica. Va considerata solo se Lichtblick
viene abbandonato.

### G3. Opzione 3: estendere Rerun

Rerun è il prodotto più vicino a ciò che il proprietario scriverebbe in Rust: viewer su egui +
wgpu, MIT/Apache-2.0, 12 054 stelle, incorporabile in una propria applicazione `eframe` (esempi
`extend_viewer_ui`, `custom_view`, `custom_visualizer`) [V]. Per questo robot ha oggi quattro
ostacoli.

1. **Nessuna distorsione.** L'archetype `Pinhole` non ha coefficienti di distorsione; le issue
   #2315 e #2499 sono aperte dal 2023 [V]. Con una camera distorta l'immagine va rettificata prima
   di inviarla. Quanto pesi dipende dai coefficienti reali del colore della D455, non misurati.
2. **`JointState` non anima l'URDF.** Nella lettura di MCAP diventa `Scalars`: buono per i
   grafici, inutile per il modello. I giunti si animano inviando `Transform3D`, da calcolare in un
   nodo proprio (c'è l'helper `UrdfTree`). `Marker`, `Path` e `ImageAnnotations` non hanno una
   visualizzazione [V].
3. **API instabili per dichiarazione**: "most releases have breaking changes"; la 0.47 ne elenca
   undici, due specifici per i viewer Rust custom [V]. Non esiste un sistema di plugin: estendere
   significa compilare un proprio binario contro crate che cambiano ogni settimana [S].
4. **Le estensioni Rust valgono solo sul viewer nativo**: costruire un viewer web personalizzato
   "is currently not supported outside of the Rerun repository" (#2337, aperta dal 2023) [V]. Il
   vantaggio di Rust sul browser, quindi, estendendo Rerun oggi non si incassa.

In più: nessun bridge ROS 2 live ufficiale e maturo (quello di esempio è archiviato, il plugin
`rosbag2_storage_rrd` è sperimentale) [V]; due memory leak aperti a dicembre 2026 (#13062, #12960)
[V]; Rerun legge MCAP ma non lo scrive. Rewire, il bridge di terzi, è un binario senza licenza [V]
e non è adottabile.

### G4. Opzione 4: scrivere da zero in Rust

**Confronto degli stack.** In Rust c'è un solo stack con un prodotto reale comparabile alle spalle:
egui/eframe + wgpu, lo stesso di Rerun.

- **egui/eframe + wgpu.** Il README [V]: "the interfaces are still in flux. New releases will have
  breaking changes", e subito dopo "egui can be used to create professional looking applications,
  like the Rerun Viewer". Cinque minor nel 2026 (0.34.0 il 26/03, 0.35.0 il 25/06, 0.36.0 il
  05/08, poi 0.37.0 e 0.38.0), ognuna incompatibile; wgpu v29 il 19/03/2026, v30 l'01/07, v31 il
  04/12 [V]. Vanno aggiornati insieme, e i crate satelliti seguono con versioni proprie. Il 3D si
  fa con una paint callback o con render su texture [V]. Layout salvabili con `egui_tiles` o
  `egui_dock` (serializzabili con serde [R]); grafici con `egui_plot`, senza decimazione
  automatica [R]. **Nessun widget video** (issue #5566 aperta) [V]. Accessibilità: AccessKit copre
  Windows e macOS; su Linux, la piattaforma obbligatoria, no [V].
- **Bevy.** Dà gratis scena, glTF, animazione scheletrica, gizmo e picking [V]; impone l'ECS a
  tutta l'applicazione e la UI resta egui. `bevy_urdf` è fermo alla 0.4.3 (02/09/2025) [V].
  Conviene solo se la scena 3D diventa la parte dominante [S].
- **Slint.** L'unico toolkit Rust dichiarativo con una 1.x stabile [V]. Licenza tripla: la
  Royalty-free 2.0 copre desktop, mobile e web ma "Use in embedded systems is excluded" [V]; una
  UI su uno schermo montato sul robot richiederebbe la licenza commerciale. Il 3D sta dietro le
  feature `unstable-wgpu-29` e `unstable-wgpu-30`, una major di wgpu indietro [V]. Nessun docking.
- **Dioxus.** UI a DOM, senza 3D né docking: scartato.
- **Tauri.** Non è un toolkit ma un guscio per un frontend web. La versione 2 usa WebKitGTK su
  Linux, e il supporto a WebGPU, WebCodecs e WebRTC dipende dalla distribuzione [V]: per video e
  3D su Linux è un rischio. La 3 è in alpha, con il runtime CEF in lavorazione [V].
- **iced.** Una release l'anno (0.14.0 del 07/12/2025), nessun docking maturo [V]: scartato.

**Il punto debole vero è il video, non USD.** La decodifica va costruita con `gstreamer` 0.25.4
(binding ufficiali) e un `appsink`; `openh264` 0.9.10 è l'alternativa software; il crate di terzi
`egui_video` è fermo dal 2024 [V]. Rerun stesso decodifica H.264 lanciando un binario `ffmpeg`
esterno e dichiara: "Decoding on native is generally slower than decoding in the browser right
now" [V]. Alle risoluzioni di Hexy (colore 640x480, depth 848x480, H.264 a 2 e 4 Mb/s [V]) la
decodifica software costa una frazione di core [S]: quella hardware è un'ottimizzazione.

**WebGPU non è garantito sul desktop Linux** [V, wiki gpuweb del 2 ottobre 2026]: Chrome lo attiva
solo su Intel Gen12+ (dalla 144) e su NVIDIA con driver 535.183.01+ su Wayland (dalla 147);
Firefox su Linux solo in Nightly; Safari su iPadOS dalla versione 26. Un build WASM deve quindi
funzionare in WebGL 2. Un'applicazione nativa wgpu non ha il problema. Sul Pi wgpu ha issue
aperte (#1583, #8740 sul Pi 5) [V]: la dashboard non gira sul robot.

**Compilazione.** I tempi di build sono il primo problema segnalato dagli sviluppatori Rust [V].
Non si compila sul Pi: 8 GB e quattro core A72 non bastano [S].

### G5. Opzione 5: scrivere in C++/Qt

È la via più economica per questo sviluppatore **se basta il desktop**: conosce il toolkit,
`rclcpp` si collega direttamente, OpenUSD C++ è nativo. Tre fatti la ridimensionano.

- **Licenza.** Qt Quick 3D è commerciale o GPLv3, Qt Graphs è GPLv3, KDDockWidgets è GPL o
  commerciale [V]. Il repository è MIT e un uso commerciale non è escluso. Tre uscite: (a) tenere
  la dashboard come progetto GPL separato dal codice del robot, legittimo perché comunicano via
  rete; (b) restare sui moduli LGPL (Widgets o Quick, Multimedia, Qt-ADS) e scrivere il 3D a mano
  o riusare OGRE, al costo di alcune settimane [S]; (c) licenza commerciale.
- **Browser e tablet restano fuori.** In Qt for WebAssembly, Qt Multimedia è Technology Preview,
  `QOpenGLWidget` non è supportato, c'è solo WebGL e `rclcpp` nel browser non esiste [V]:
  servirebbe comunque un bridge WebSocket.
- **Qt 5 su Jazzy.** `rviz_rendering` dipende da `qtbase5-dev` su Jazzy e da Qt 6 su Lyrical e
  Rolling [V]. Ubuntu 24.04 distribuisce Qt 6.4.x [R]: per 6.8 o 6.12 serve l'installer Qt.

Qt Multimedia usa FFmpeg di default su Linux; la documentazione non descrive VAAPI né un percorso
zero-copy, e non parla di RTSP a bassa latenza [V]: incognita.

### G6. Opzione 6: web puro

Copre meglio di tutte "desktop + browser + tablet", e il video è il suo punto di forza: il browser
ha WebRTC e WebCodecs con decodifica hardware, e MediaMTX con WebRTC è già nel repository [V].
Due fatti dal repository stesso [V]: la porta 8189/UDP per ICE non è pubblicata in `compose.yaml`,
quindi WebRTC oggi non parte da fuori dal container; e lo stream depth è una heatmap JET, non depth
metrica. Il `WebGPURenderer` di three.js ripiega da solo su WebGL 2 [V]; per un modello di 18
giunti WebGL 2 basta [S]. Su Linux il guscio desktop è Electron, non Tauri 2.

Il limite è di sostanza: scrivere una dashboard web da zero significa riscrivere Lichtblick. Ha
senso solo come pannelli o estensioni di uno strumento esistente, e TypeScript con l'ecosistema
frontend è una terza lingua per questo sviluppatore.

### G7. ROS 2 da Rust e MCAP

- **`rclrs`** 0.8.0 ha pub/sub, servizi e client async, azioni, parametri, timer e messaggi
  dinamici [V]. È "entrato nella distribuzione ufficiale"? **No per `rclrs`, sì per il
  generatore**: in `ros/rosdistro` non c'è alcuna voce `ros2_rust` né `rclrs` per humble, jazzy,
  kilted, lyrical, rolling; c'è `rosidl_rust` 0.5.0 [V]. `rclrs` si prende da crates.io e si
  compila con `colcon-cargo`. Dichiara: "there are no stability guarantees for the moment" [V].
- **`r2r`** 0.9.7: basta `cargo build`, è async, elenca Humble, Iron, Jazzy, Lyrical [V].
- Entrambi richiedono `libclang` e un ambiente ROS sorgente alla build [V]: legano la dashboard a
  una distro. Per un'applicazione che gira su un PC senza ROS è un peso.
- **Zenoh diretto.** Il formato di `rmw_zenoh` è documentato [V]: key expression
  `<domain_id>/<fully_qualified_name>/<type_name>/<type_hash>`, payload CDR, un attachment con
  numero di sequenza, timestamp e GID, scoperta tramite liveliness token sotto `@ros2_lv/...`.
  Scriverlo a mano è inutile: Hiroz 0.2.1 e `ros2-client` 0.12.1 (feature `zenoh`) lo implementano
  [V]. La decisione trasversale 2 adotta `rmw_zenoh_cpp`, quindi questa via è aperta. Ma su Jazzy
  `rmw_zenoh` è alla 0.2.13 e su Rolling alla 0.14.3 [V]: **la compatibilità di filo tra un client
  Rust recente e il `rmw_zenoh` di Jazzy non è provata**.
- **Bridge.** Non esiste su crates.io un client Rust del protocollo WebSocket di Foxglove [V]: il
  crate `foxglove` è il lato server. Andrebbe scritto (il protocollo è pubblico) oppure si usa
  `roslibrust` con il backend rosbridge.
- **MCAP.** Il crate `mcap` 0.26.0 legge e scrive, con `zstd` e `lz4`; sta nel repository del
  formato; 13,4 M di download totali [V]. È il pezzo più maturo dell'intero elenco.

Per una dashboard la scelta più robusta è non linkare ROS affatto: bridge o Zenoh, così lo stesso
codice gira su un PC senza ROS e, con adattamenti, nel browser.

### G8. Formati in Rust: URDF, USD, FBX, glTF

URDF (`urdf-rs`), glTF (`gltf`), FBX (`ufbx`, binding di una libreria C) e le mesh STL, OBJ e
COLLADA (`mesh-loader`) sono coperti [V]. Con la decisione trasversale 10 la dashboard carica URDF
più mesh **OBJ e STL**: `mesh-loader` le legge entrambe, e il supporto a DAE non è più
necessario.

**USD: l'aspettativa del proprietario è smentita a metà.** Si aspettava che fosse il punto debole.
Il crate `openusd` (puro Rust, MIT, 0.9.0 del 20/11/2026, commit il 24/12/2026) [V]:

- legge e scrive `.usd`, `.usda`, `.usdc`, `.usdz`, pacchetti annidati inclusi;
- compone sublayer, reference, payload, inherit, specialize, variant, relocate, con ordinamento
  LIVERPS, instancing e value clip; la tabella di conformità è riferita alla AOUSD Core
  Specification v1.0.1;
- ha gli schemi `geom`, `shade`, `lux`, `skel`, `physics`, `render` e altri, come viste tipizzate
  per leggere e scrivere attributi. Se calcoli lo skinning di UsdSkel non è stato verificato.

Smentita, quindi, per lettura, scrittura e composizione. **Confermata per l'ecosistema**: è
pre-1.0 ("APIs may change before version 1.0"); un autore ha 1 393 commit contro 141 del secondo
[V], bus factor di fatto uno; `openusd-imaging` è "In progress" e non c'è un renderer; mancano i
plugin di terzi, `usdview` e il binding Python. I binding verso OpenUSD C++ (`usd`, `pxr`,
`bbl-usd`) sono fermi o morti [V]. Per chi vive in USD, C++ resta l'unico ambiente completo.

Per la dashboard il tema è secondario: per animare 18 giunti rigidi bastano URDF e mesh, e nessuno
dei tre strumenti esistenti legge USD. USD resta nella pipeline di conversione dell'area formati.

### G9. Costo di sviluppo e curva di apprendimento

- Google, sondaggio interno 2022, oltre 1 000 sviluppatori [V]: per sentirsi in grado di
  contribuire, 2-3 settimane il 27 %, 1-2 mesi il 39,8 %, 3-4 mesi il 15,6 %, oltre 4 mesi il 9 %.
  Un terzo raggiunge la produttività delle altre lingue in due mesi o meno; oltre il 50 % entro
  quattro. Solo poco più del 40 % trova accettabile la velocità di compilazione.
- Google, Android, 13 novembre 2025 [V]: le modifiche in Rust hanno un tasso di rollback circa
  4 volte inferiore a quelle in C++, il 25 % di tempo in meno in code review e circa il 20 % di
  revisioni in meno. Sono dati di un'organizzazione grande con revisione obbligatoria: dicono che
  il codice Rust regge meglio una volta scritto, non che una persona sola lo scrive più in fretta.
- State of Rust 2025, 7 156 risposte [V]: tempi di compilazione e spazio su disco restano il
  primo problema.

Per questo sviluppatore: 3-4 settimane per scrivere codice che compila senza combattere, 2-4 mesi
per la parità con C++ [S]. Qt vince di 10-15 settimane sul prodotto completo [S]; Rust recupera
solo se il browser è un requisito. Esperienze pubblicate di team di robotica passati a Rust non
sono state cercate.

## Raccomandazione

### Decisione

**Adottare Foxglove desktop sul piano Free con `foxglove_bridge` 3.7.1, da subito, e non scrivere
alcuna dashboard.** Linguaggio: nessuno nuovo oggi. Il ragionamento, in quattro passi.

1. Il lavoro che conta è sul robot, non sulla dashboard. Strato servo, segni e zeri dei giunti,
   IMU esterno, mappa di elevazione: sono tutti aperti. Una dashboard su misura costa da 10 a 45
   settimane [S] che una persona sola toglie a quel lavoro.
2. Foxglove copre i tre requisiti duri con zero codice di interfaccia: un pacchetto apt, un
   `joint_states` completo, gli overlay come topic.
3. Nessuna alternativa ha una prestazione dimostrata migliore. Chi sceglie Rust "perché è più
   veloce" sceglie su un'ipotesi: per questo carico il collo di bottiglia è la GPU e la decodifica
   video, non il linguaggio [S].
4. Il difetto di Foxglove, chiuso e revocabile, è reale ma **contenibile con una regola**, quella
   del percorso ibrido più sotto. Rispettata la regola, la chiusura del piano Free costa giorni.

Questo coincide con la decisione trasversale 11.

### Alternativa di riserva

- **Se Foxglove diventa inutilizzabile** (piano Free chiuso, termini inaccettabili, uso commerciale
  concreto): Lichtblick. Stesso protocollo, stessi schemi, stesso MCAP. Va provato adesso contro
  il bridge 3.7.1, non il giorno in cui serve.
- **Se serve codice proprio e il browser è un requisito vero**: Rust estendendo Rerun (10-18
  settimane [S]), accettando di rettificare le immagini a monte e di inseguire le release.
- **Se serve codice proprio e basta il desktop**: C++/Qt sui moduli LGPL con Qt-ADS (20-30
  settimane [S]), oppure via GPL come progetto separato (16-24 [S]).

### Riscrivere in Rust vale il costo?

**No.** Non da zero, e non adesso.

- Il costo è alto e certo: 30-45 settimane-persona [S] per la dashboard completa, di cui 3-4 per
  imparare il linguaggio, contro 20-30 in C++/Qt [S] e 2-6 con uno strumento esistente [S]. Rerun
  conta circa 27 MB di sorgente Rust [V]: è l'ordine di grandezza di ciò che si riscriverebbe in
  piccolo.
- Il beneficio non è la prestazione. È un solo codice per desktop e browser (wgpu + WASM) e una
  classe di errori di memoria e di concorrenza in meno.
- Il pezzo più difficile, il video nativo, in Rust non esiste pronto.
- L'intero stack è pre-1.0 e rompe l'API più volte l'anno: per una persona sola è manutenzione
  ricorrente senza valore per il robot.

**La risposta diventa sì, in forma ridotta, se valgono insieme le prime due condizioni:**

1. Gli strumenti esistenti hanno fallito su un requisito **misurato**, non presunto: per esempio
   l'overlay 3D->2D con la distorsione reale della D455, o la latenza del video.
2. Browser e tablet sono un requisito vero, non un desiderio: è l'unico terreno su cui Rust batte
   Qt.
3. Il proprietario accetta 2-4 mesi di apprendimento [S] e la manutenzione dovuta ai breaking
   change.
4. Si parte estendendo Rerun, non da un `main.rs` vuoto: se poi serve staccarsi, il codice di
   rendering e di UI si riusa in gran parte [S].

Una riserva sulla condizione 2: finché l'issue #2337 di Rerun resta aperta, le estensioni Rust non
arrivano nel viewer web. Chi sceglie Rerun per il browser deve usare le "custom web views"
sperimentali della 0.47 o costruire da sé il viewer web, cosa non supportata [V].

### Percorso ibrido

Usare Foxglove ora e sostituirlo più tardi costa poco a una condizione, che va trattata come una
regola del repository.

**Nessuna logica nel client. Tutto ciò che si vede nasce da un topic pubblicato dal robot, e tutto
finisce in MCAP.**

In concreto:

- niente user script né estensioni **indispensabili**: un pannello custom è ammesso solo se,
  tolto, non si perde alcuna informazione;
- appoggi e percorso sono pubblicati dal robot, come marker 3D in un frame TF noto oppure già
  proiettati come `foxglove.ImageAnnotations`; la proiezione, se serve, sta in un nodo ROS con i
  suoi test, non in TypeScript;
- `sensor_msgs/JointState` con **tutti e 18 i giunti in ogni messaggio**, con i nomi dell'URDF;
- `CameraInfo` coerente con l'immagine per `frame_id` e dimensioni;
- registrazione con `ros2 bag record -s mcap`: MCAP è letto da Foxglove, Lichtblick e Rerun, e in
  Rust dal crate `mcap`;
- i layout di Foxglove vanno esportati e tenuti nel repository: il piano Free non ha layout
  personali e ne concede 10 di organizzazione.

Così il client è una vista sostituibile. Passare a Lichtblick è cambiare applicazione; passare a
Rerun è scrivere il nodo che traduce `JointState` in `Transform3D`; una dashboard propria legge gli
stessi topic o le stesse bag. Lo scenario di prova è una bag, non il robot acceso.

### Architettura proposta nel caso Rust (piano condizionato)

Vale solo se le condizioni sopra sono soddisfatte. È design: nessun codice è stato scritto.

**Crate (workspace Cargo).**

- `hexy-dash-core`: modello dei dati senza I/O né GUI. Buffer ad anello per le serie temporali,
  albero delle trasformate con interpolazione nel tempo, modello della camera (intrinseci,
  distorsione), proiezione 3D->2D. È la parte da coprire con test e l'unica che non cambia se
  cambia il toolkit.
- `hexy-dash-transport`: un trait `Source` con tre implementazioni: live (bridge WebSocket oppure
  Zenoh con `hiroz` o `ros2-client`), replay da file con `mcap` 0.26, sorgente sintetica per i
  test. Decodifica CDR con `cdr-encoding`.
- `hexy-dash-video`: GStreamer (`gstreamer` 0.25) con `appsink` su nativo; WebCodecs tramite
  `web-sys` su WASM. Espone frame con il loro timestamp.
- `hexy-dash-render`: wgpu. Mesh del robot (`urdf-rs` + `mesh-loader`, OBJ e STL), cinematica
  diretta con `k` o scritta a mano, nuvola di punti instanziata, linee e marker.
- `hexy-dash-app`: `eframe` con backend wgpu, `egui_tiles` per i pannelli, `egui_plot` per i
  grafici, layout serializzato su file.

Partendo da Rerun, `render` e `app` sono il viewer di Rerun con viste e visualizer propri; `core`
e `transport` restano nostri.

**Flusso dei dati.** Rete -> decodifica -> canale -> stato -> disegno. Per immagini e nuvole il
canale tiene solo l'ultimo elemento, la stessa politica che il repository applica già con
`ZMQ_CONFLATE`: un collegamento lento non deve far vedere dati vecchi. Per la telemetria il canale
è limitato e accoda.

**Threading.** Un runtime `tokio` su thread propri per la rete; un thread per la decodifica video;
il thread principale per UI e wgpu. I worker chiamano `request_repaint()` all'arrivo di un dato,
così la UI non gira a vuoto. Su WASM non ci sono thread senza `SharedArrayBuffer`: il trasporto è
async sul main thread e la decodifica è del browser.

**Rendering.** La vista 3D disegna in una texture offscreen mostrata come immagine egui, oppure in
una paint callback di `egui-wgpu`. L'overlay si disegna con il painter 2D di egui sopra la texture
del video, dopo aver proiettato i punti in `hexy-dash-core` con il modello di `CameraInfo`. La
nuvola completa è 848x480 = 407 040 punti a 30 Hz: un draw call instanziato [S].

**Il vincolo che vale per ogni stack: il tempo.** Un overlay è corretto solo se la posa usata per
proiettare è quella dell'istante del frame. Un flusso H.264 via RTSP o WebRTC non porta con sé il
timestamp ROS dell'immagine. O le immagini compresse viaggiano come messaggi con header
(`CompressedImage`, o lo schema video di Foxglove), o il timestamp va inserito nel flusso (SEI) e
riletto. Va deciso prima di scrivere una riga di overlay.

### Piano a milestone

Le durate vengono dalle stime [S] della tabella dei costi; dove le note non danno una stima per
la singola tappa, non ne è stata inventata una.

- **M0. Prerequisiti sul robot, indipendenti dal linguaggio.** `joint_states` con i nomi
  dell'URDF, immagini con timestamp utilizzabile, `CameraInfo`, trasformata camera -> base, una
  bag MCAP di riferimento. Coincide con il lavoro del percorso ibrido.
- **M1. Prototipo minimo: video + overlay di un percorso + angoli dei 18 giunti.** Con l'SDK di
  Rerun 1-2 settimane [S]; da zero con egui + wgpu 5-8 [S]. Va cronometrato e confrontato con lo
  stesso prototipo in Qt (benchmark B9): è il punto di decisione, e dopo M1 ci si può fermare.
- **M2. Modello 3D animato.** URDF con mesh OBJ, nodo che traduce `JointState` in trasformate,
  etichetta "angoli comandati".
- **M3. Overlay di appoggi e ostacoli con distorsione corretta,** depth e infrarossi, point cloud.
- **M4. Grafici, layout salvabili, replay MCAP.**
- **M5. Impacchettamento,** ed eventualmente il build web con ripiego WebGL 2.

M2-M5 insieme: 10-18 settimane estendendo Rerun, 30-45 da zero [S], prototipo incluso.

## Rischi e incognite

### Rischi tecnici principali

1. **Foxglove chiude o cambia il piano Free.** Mitigazione: percorso ibrido; verifica: provare
   Lichtblick ora.
2. **Video in Rust nativo.** Nessun componente pronto; latenza e sincronizzazione da costruire e
   misurare (B2, B3). È il rischio più grande dell'opzione 4.
3. **Timestamp del video.** Senza, l'overlay "galleggia" quando il robot si muove. Vale per tutte
   le opzioni che ricevono il video da MediaMTX.
4. **Breaking change.** Un paio di giorni di manutenzione a ogni giro di egui e wgpu [S]; quasi
   ogni settimana se si estende Rerun.
5. **WebGPU su Linux** non garantito nel browser: verificare con B4.
6. **Compatibilità Zenoh** tra client Rust e `rmw_zenoh` 0.2.13 di Jazzy: non provata (B6).
7. **Tempi di compilazione** e impossibilità pratica di sviluppare sul Pi (B1).
8. **Accessibilità su Linux** non coperta da AccessKit secondo il README di egui.
9. **Persona sola su uno stack pre-1.0**: egui, `openusd`, Hiroz; `openusd` e Lichtblick dipendono
   ciascuno da un autore.
10. **I servo non hanno feedback.** Qualunque dashboard mostra gli angoli **comandati**, non quelli
    reali: va scritto nell'interfaccia, altrimenti il modello 3D mente.
11. **Nomi e convenzioni dei giunti.** L'URDF usa `<L|R>_<front|mid|back>_<coxa|femur|tibia>_jnt`
    e radianti centrati su 0; i motori `<L|R>_<coxa|femur|tibia><A|B|C>` e gradi 0-180; la
    corrispondenza A/B/C non è registrata nel repository [V]. Nessuna dashboard può animare il
    modello finché non è risolto.

### Conflitti e incoerenze da non nascondere

- **Mesh.** Le note della dashboard parlavano di "DAE o glTF"; la decisione trasversale 10 fissa
  OBJ + STL. Non è un conflitto: Foxglove, Rerun e `mesh-loader` leggono entrambi i formati, e il
  bridge li serve. Questo documento è allineato alla decisione.
- **Nomi dei topic della camera.** Una nota usava `/camera/camera/...`, l'altra `/d455/...`. Una
  verifica nel repository (una ricerca nei file, fatta per questo documento) trova `/d455/...`
  nella documentazione e nei launch: i comandi qui sotto usano quello [V].
- **Qt e distro.** Una dashboard Qt 6 che riusi `rviz_rendering` richiede Lyrical; la decisione
  trasversale 1 tiene il robot su Jazzy. Chi sceglie l'opzione 5 su Jazzy scrive il 3D senza RViz
  oppure resta su Qt 5.15.
- **Zenoh.** Una nota considerava `zenoh-ts` e i client Zenoh utili "solo se il robot passa a
  `rmw_zenoh`"; la decisione trasversale 2 lo adotta. Diventa obbligatorio provare
  `foxglove_bridge` con `RMW_IMPLEMENTATION=rmw_zenoh_cpp`, che il README non nomina.
- **Hiroz.** Il README di `roslibrust` parla per il backend Hiroz di "ROS 2 Kilted-or-newer",
  mentre Hiroz dichiara Jazzy come default [V]: da chiarire con B6.
- **wgpu.** Una nota conta "quattro major all'anno"; le date verificate ne mostrano tre nel 2026
  (v29, v30, v31), una ogni tre-cinque mesi.
- **Changelog di Foxglove.** Riporta la 3.8.3 con data 26/12/2026, il giorno dopo la
  consultazione: fuso orario o errore della pagina.
- **Rerun e distorsione.** Una nota marcava l'overlay 3D->2D di Rerun "parziale, da verificare";
  l'altra ha verificato che `Pinhole` non ha distorsione. Vale la seconda.

### Lacuna dichiarata: nessuna misura indipendente

Il brief chiedeva prestazioni misurate. **Non è stato trovato alcun benchmark indipendente** che
confronti Foxglove, Lichtblick e Rerun su latenza video, fps o memoria, né che confronti i toolkit
GUI su video e point cloud. Esistono solo confronti dei fornitori e limiti dichiarati. Ogni
giudizio di prestazione in questo documento è qualitativo o [S]. Non sono stati eseguiti benchmark
durante la ricerca, per non falsare le misure degli altri lavori sul Pi.

### Benchmark da fare

Da eseguire in serie, non in parallelo ad altri lavori. Scenario fisso: una bag MCAP di 10 minuti
con colore 640x480 a 30 Hz, depth 848x480 a 30 Hz, `joint_states` a 50 Hz, `/tf`, una
`PointCloud2`. I comandi marcati (*) usano nomi di pacchetto, di processo o di esempio non
verificati uno per uno.

**D1. Costo del bridge sul Pi (CPU e RAM), con replay della bag.**

```sh
ros2 launch foxglove_bridge foxglove_bridge_launch.xml port:=8765 \
  topic_whitelist:='["/d455/.*","/joint_states","/tf","/tf_static","/robot_description"]' &
ros2 bag play scenario.mcap --loop &
pidstat -u -r -p "$(pgrep -f foxglove_bridge)" 5 60
ros2 topic bw /d455/color/image_raw/compressed      # banda sul Wi-Fi durante la prova
```

Ripetere con `RMW_IMPLEMENTATION=rmw_zenoh_cpp`. Prima, nel container:
`apt-cache policy ros-jazzy-foxglove-bridge`, per confermare il pacchetto arm64.

**D2. Memoria e CPU del client in sessione lunga (2 ore, PC di visualizzazione).**

```sh
while sleep 60; do
  ps -o rss=,pcpu= -C foxglove-studio \
    | awk '{r+=$1;c+=$2} END{print systime(),r/1024" MiB",c"%"}'     # (*) nome del processo
done
```

Stesso ciclo con `-C lichtblick` e `-C rerun`; per Rerun anche con `--memory-limit 2GiB`.

**D3. Fps del client.** In Foxglove e Lichtblick il contatore di Chromium (Ctrl+Shift+I,
Rendering > Frame Rendering Stats); in Rerun il pannello delle prestazioni.

**D4. Compatibilità della riserva.** Lichtblick collegato a `foxglove_bridge` 3.7.1, e un `.foxe`
generato oggi con `npm init foxglove-extension@latest` caricato in Lichtblick.

**D5. Distorsione reale della D455,** a camera libera:

```sh
ros2 topic echo /d455/color/camera_info --once
```

Se `d` è nullo o trascurabile, il limite di Rerun sulla distorsione pesa molto meno.

**B1. Costo di build dello stack egui + wgpu** (sul PC, non sul Pi).

```sh
git clone --depth 1 --branch 0.38.1 https://github.com/emilk/egui /tmp/egui
cd /tmp/egui
cargo build --release -p egui_demo_app --timings        # (*) a freddo: tempo e report HTML
touch crates/egui_demo_app/src/main.rs
time cargo build --release -p egui_demo_app             # incrementale
du -sh target
```

**B2. Decodifica H.264 software contro VAAPI, sugli stream che esistono già.**

```sh
gst-launch-1.0 -v rtspsrc location=rtsp://<pi>:8554/color latency=0 ! rtph264depay ! h264parse \
  ! avdec_h264 ! fpsdisplaysink text-overlay=false video-sink=fakesink sync=false
gst-launch-1.0 -v rtspsrc location=rtsp://<pi>:8554/color latency=0 ! rtph264depay ! h264parse \
  ! vah264dec ! fpsdisplaysink text-overlay=false video-sink=fakesink sync=false
pidstat -u -p "$(pgrep -n gst-launch-1.0)" 1 30         # CPU del decoder in ciascun caso
vainfo                                                  # profili VAAPI disponibili
```

**B3. Latenza glass-to-glass.** Puntare la D455 su un cronometro al millisecondo, affiancare la
finestra del player, fotografare entrambi e sottrarre. Ripetere per ogni percorso, e per il
pannello Image di Foxglove con immagini raw, `compressed` (jpeg) e H.264.

```sh
ffplay -fflags nobuffer -flags low_delay -rtsp_transport udp rtsp://<pi>:8554/color
xdg-open http://<pi>:8889/color/            # WebRTC; prima pubblicare 8189/udp in compose.yaml
xdg-open http://<pi>:8888/color/index.m3u8  # HLS, atteso di vari secondi
```

**B4. WebGPU sulla macchina dell'operatore.** Aprire `chrome://gpu` e <https://webgpureport.org>;
annotare browser, versione, GPU, driver, X11 o Wayland. Ripetere sul tablet.

**B5. Carico di rete e frequenze reali,** sul Pi, a camera già accesa.

```sh
ros2 topic hz /d455/color/image_raw
ros2 topic bw /d455/color/image_raw
ros2 topic bw /d455/depth/image_rect_raw
ros2 topic delay /d455/color/image_raw
```

**B6. Client Rust senza ROS contro il robot.** Sul robot, in un terminale di prova e non nei
container in esecuzione:

```sh
export RMW_IMPLEMENTATION=rmw_zenoh_cpp
ros2 run rmw_zenoh_cpp rmw_zenohd &
ros2 run demo_nodes_cpp talker
```

Sul PC:

```sh
cargo new zenoh_probe && cd zenoh_probe
cargo add hiroz@0.2.1 tokio --features tokio/full       # (*) verificare nome delle feature
cargo run --release     # sottoscrivere /chatter e misurare ricezione e latenza
```

Ripetere con `ros2-client` 0.12.1 e `--features zenoh`.

**B7. Lettura dei formati reali di Hexy.**

```sh
git clone --depth 1 --branch v0.9.0 https://github.com/mxpv/openusd /tmp/openusd && cd /tmp/openusd
cargo run --release -p openusd --example usdtree -- /percorso/hexy.usd     # (*)
cargo run --release -p openusd --example usdcat  -- /percorso/hexy.usdc    # (*)
usdtree /percorso/hexy.usd       # riferimento Pixar: confrontare l'albero dei prim
```

Per le mesh: un programma di dieci righe con `mesh_loader::Loader::default().load(path)` su ogni
OBJ e STL prodotto per `hexapod_description`, contando vertici e facce.

**B8. Grafici.** 18 serie x 30 000 punti (10 minuti a 50 Hz, 540 000 campioni) in `egui_plot` 0.39
e in uPlot, misurando il tempo di frame con e senza decimazione.

**B9. Il confronto che conta.** Lo stesso prototipo minimo con Rerun via SDK e con un `QQuickItem`
in Qt, cronometrando le ore spese. È l'unico modo di sostituire le stime [S] dei costi con un dato.

### Altre incognite e come verificarle

- Celle del piano Free (app desktop, estensioni locali, user script): aprire la pagina dei prezzi
  in un browser e leggere la tabella.
- Durata dell'uso offline di Foxglove: installare, fare login, staccare la rete, riaprire dopo
  qualche giorno.
- Foxglove web su tablet: una pagina https che apre `ws://` non cifrato può essere bloccata dal
  browser [S]; prova diretta.
- Licenze correnti di QCustomPlot e Qwt, stato e licenza di `QRhi`, versione di Qt in Ubuntu
  24.04: leggere i file `LICENSE` e `apt-cache policy qt6-base-dev`.

### Dati del proprietario che servono a questo documento

- **Browser e tablet sono un requisito o un desiderio?** Decide tra Rust e C++/Qt nel caso si
  scriva codice proprio.
- **Su quale macchina gira la dashboard,** con quale GPU e quale sistema: con GPU discreta o Intel
  recente tutto regge; senza GPU i tre strumenti rendono via software.
- **Servizi a pagamento accettati o no:** se no, fuori dalla LAN serve una VPN propria.
- **Uso commerciale concreto o ipotetico:** se concreto, Lichtblick o Rerun diventano la scelta
  prudente al posto di Foxglove.
- **Tipo di Wi-Fi:** decide tra immagini raw, compresse o video, e se la depth metrica a 16 bit
  può viaggiare.

## Fonti

| URL | Consultata | Tipo | Cosa ne è stato ricavato |
|---|---|---|---|
| <https://foxglove.dev/pricing> | 25/12/2026 | Sito ufficiale | Piani, limiti del Free, seat; alcune celle non leggibili |
| <https://foxglove.dev/legal/terms> | 25/12/2026 | Termini ufficiali (28/05/2025) | Licenza, divieti, revocabilità del Free, uso dei dati |
| <https://docs.foxglove.dev/docs/visualization/panels/image> | 25/12/2026 | Documentazione | Codec, annotazioni, modelli di distorsione, Rectify |
| <https://docs.foxglove.dev/docs/visualization/panels/3d> | 25/12/2026 | Documentazione | URDF, JointState, mesh, griglie |
| <https://docs.foxglove.dev/docs/visualization/extensions> | 25/12/2026 | Documentazione | API delle estensioni, developer seat |
| <https://docs.foxglove.dev/docs/standalone-license> | 25/12/2026 | Documentazione | Modalità senza account, marcata Enterprise |
| <https://docs.foxglove.dev/changelog> | 25/12/2026 | Changelog | Versione 3.8.x, cadenza, deb arm64, data anomala della 3.8.3 |
| <https://github.com/foxglove/foxglove-sdk> | 25/12/2026 | Repository | Bridge ROS 2 3.7.1, MIT, capability; SDK 0.34.0 |
| <https://github.com/foxglove/ros-foxglove-bridge> | 25/12/2026 | Repository | Ora solo ROS 1 |
| <https://github.com/foxglove/studio> | 25/12/2026 | Repository | Archiviato, v2.9.0 del 07/2024 |
| <https://discourse.openrobotics.org/t/foxglove-2-0-integrated-ui-new-pricing-and-open-source-changes/36583> | 25/12/2026 | Forum (2024) | Login al primo avvio, poi offline: riportato, datato |
| <https://github.com/lichtblick-suite/lichtblick> | 25/12/2026 | Repository | Licenza, release, autori dei commit, issue #1569, ricerca nel codice |
| <https://github.com/rerun-io/rerun> | 25/12/2026 | Repository | Versioni, esempi di estensione, URDF, dimensione del codice, modello di business |
| <https://rerun.com/docs/reference/migration> | 25/12/2026 | Documentazione | "does not have a stable API yet"; breaking change della 0.47 |
| <https://rerun.com/docs/reference/types/archetypes/pinhole> | 25/12/2026 | Documentazione | Nessuna distorsione |
| <https://github.com/rerun-io/rerun/issues/2315> | 25/12/2026 | Issue | Fisheye e distorsione, aperta dal 2023 |
| <https://github.com/rerun-io/rerun/issues/2499> | 25/12/2026 | Issue | Brown-Conrady, aperta dal 2023 |
| <https://github.com/rerun-io/rerun/issues/2337> | 25/12/2026 | Issue | Viewer web personalizzato non supportato |
| <https://github.com/rerun-io/rerun/issues/7115> | 25/12/2026 | Issue | Rallentamento con molte entità |
| <https://github.com/rerun-io/rerun/issues/1136> | 25/12/2026 | Issue | Point cloud da milioni di punti |
| <https://github.com/rerun-io/rerun/issues/13062> | 25/12/2026 | Issue | Memory leak aperto il 07/12/2026 |
| <https://github.com/rerun-io/rerun/issues/12960> | 25/12/2026 | Issue | Memory leak dell'importer MCAP |
| <https://rerun.com/docs/reference/types/archetypes/video_stream> | 25/12/2026 | Documentazione | H.264/H.265, tipo unstable |
| <https://rerun.com/docs/reference/video> | 25/12/2026 | Documentazione | ffmpeg esterno, WebCodecs, lentezza su nativo |
| <https://rerun.com/docs/reference/mcap/message-formats> | 25/12/2026 | Documentazione | JointState -> Scalars; tipi senza visualizzazione |
| <https://rerun.com/docs/visualize/performance> | 25/12/2026 | Documentazione | Limiti di memoria e rallentamenti noti |
| <https://github.com/rerun-io/rosbag2_storage_rrd> | 25/12/2026 | Repository | Sperimentale |
| <https://github.com/rerun-io/cpp-example-ros2-bridge> | 25/12/2026 | Repository | Archiviato |
| <https://github.com/rewire-run/rewire> | 25/12/2026 | Repository | Solo binari, "unfree", nessuna licenza |
| <https://crates.io/api/v1/crates/> | 25/12/2026 | Registro ufficiale (un'interrogazione per crate) | Versione, data, licenza, download e feature dei crate citati |
| <https://github.com/emilk/egui> | 25/12/2026 | Repository | Maturità dichiarata, cadenza, 3D, accessibilità |
| <https://github.com/emilk/egui/issues/5566> | 25/12/2026 | Issue | Widget video richiesto e non presente |
| <https://github.com/gfx-rs/wgpu> | 25/12/2026 | Repository | Cadenza delle major, issue #1583 e #8740 sul Raspberry Pi |
| <https://github.com/bevyengine/bevy> | 25/12/2026 | Repository | Cadenza, funzioni 3D |
| <https://github.com/slint-ui/slint/blob/master/LICENSE.md> | 25/12/2026 | Repository | Tripla licenza, embedded escluso dalla Royalty-free |
| <https://github.com/gpuweb/gpuweb/wiki/Implementation-Status> | 25/12/2026 | Wiki ufficiale | Stato di WebGPU per browser e piattaforma |
| <https://doc.qt.io/qt-6/licensing.html> | 25/12/2026 | Documentazione | Moduli GPLv3 |
| <https://doc.qt.io/qt-6/qtquick3d-index.html> | 25/12/2026 | Documentazione | Qt Quick 3D: commerciale o GPLv3 |
| <https://doc.qt.io/qt-6/qt-releases.html> | 25/12/2026 | Documentazione | 6.12.1, 6.8 LTS, date di supporto |
| <https://doc.qt.io/qt-6/qtmodules.html> | 25/12/2026 | Documentazione | Moduli deprecati |
| <https://doc.qt.io/qt-6/qtmultimedia-index.html> | 25/12/2026 | Documentazione | Backend, licenza, limiti |
| <https://doc.qt.io/qt-6/wasm.html> | 25/12/2026 | Documentazione | Stato di Qt for WebAssembly |
| <https://github.com/KDAB/KDDockWidgets> | 25/12/2026 | Repository | GPL o commerciale |
| <https://github.com/githubuser0xFFFF/Qt-Advanced-Docking-System> | 25/12/2026 | Repository | LGPL-2.1, v5.1.1 |
| <https://github.com/ros2/rviz> | 25/12/2026 | Repository | `rviz_rendering`: Qt 5 su Jazzy, Qt 6 su Lyrical e Rolling |
| <https://threejs.org/docs/pages/WebGPURenderer.html> | 25/12/2026 | Documentazione | Ripiego su WebGL 2 |
| <https://v2.tauri.app/reference/webview-versions/> | 25/12/2026 | Documentazione | WebKitGTK su Linux |
| <https://github.com/tauri-apps/tauri> | 25/12/2026 | Repository | 2.13.1 stabile, 3.0 alpha, runtime CEF |
| <https://github.com/eclipse-zenoh/zenoh-ts> | 25/12/2026 | Repository | Dipendenza dal plugin remote-api |
| <https://github.com/gkjohnson/urdf-loaders> | 25/12/2026 | Repository | URDF in three.js |
| <https://github.com/ros2-rust/ros2_rust> | 25/12/2026 | Repository | Funzioni di `rclrs`, nessuna garanzia di stabilità |
| <https://github.com/ros2-rust/rosidl_rust> | 25/12/2026 | Repository | Generatore rilasciato per distro |
| <https://github.com/ros/rosdistro> | 25/12/2026 | Indice ufficiale ROS | `rclrs` assente, `rosidl_rust` presente; versioni di `rmw_zenoh` |
| <https://github.com/sequenceplanner/r2r> | 25/12/2026 | Repository | Funzioni, distro supportate |
| <https://github.com/Atostek/ros2-client> | 25/12/2026 | Repository | Backend DDS e Zenoh |
| <https://github.com/ZettaScaleLabs/ros-z> | 25/12/2026 | Repository | Rinominato Hiroz, stato sperimentale |
| <https://github.com/roslibrust/roslibrust> | 25/12/2026 | Repository | Backend disponibili; "Kilted-or-newer" |
| <https://github.com/ros2/rmw_zenoh/blob/rolling/docs/design.md> | 25/12/2026 | Documentazione di progetto | Key expression, CDR, attachment |
| <https://github.com/mxpv/openusd> | 25/12/2026 | Repository | Copertura di USD in Rust, conformità, maturità, contributori |
| <https://github.com/AndrejOrsula/pxr_rs> | 25/12/2026 | Repository | Binding fermo a OpenUSD 22.11 |
| <https://github.com/anderslanglands/bbl-usd> | 25/12/2026 | Repository | Binding fermo a OpenUSD 23.08 |
| <https://github.com/lighttransport/tinyusdz> | 25/12/2026 | Repository | Rinominato LightUSD, v1.0.0 |
| <https://github.com/openrr/mesh-loader> | 25/12/2026 | Repository | STL, COLLADA, OBJ |
| <https://opensource.googleblog.com/2023/06/rust-fact-vs-fiction-5-insights-from-googles-rust-journey-2022.html> | 25/12/2026 | Blog aziendale con dati | Curva di apprendimento |
| <https://blog.google/security/rust-in-android-move-fast-fix-things/> | 25/12/2026 | Blog aziendale con dati | Rollback, code review, revisioni |
| <https://blog.rust-lang.org/2026/03/02/2025-State-Of-Rust-Survey-results/> | 25/12/2026 | Blog ufficiale Rust | Problemi principali segnalati |
| `doc/camera-streaming.md` (repository del progetto) | 25/12/2026 | Repository del progetto | Catena video, porte, heatmap depth, nomi dei topic `/d455/...` |
