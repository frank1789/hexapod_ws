# B. Portare un Gaussian splat in Godot: trasporto e rendering

28 dicembre 2026. **[V]** letto oggi sulla fonte primaria (pagina, documentazione o sorgente),
**[NV]** riportato da terzi o da un riassunto di ricerca, **[R]** ragionamento o aritmetica mia.
Nulla è stato eseguito né misurato su queste macchine.

## In breve

- L'ultima Godot stabile è la **4.8, del 10 dicembre 2026**; non c'è una 4.8.1, e la 4.9 è a dev1
  del 23 dicembre [V]. La 4.8 non aggiunge nulla per gli splat: porta i decal in Compatibility,
  lo streaming delle mip in Forward+/Mobile (sperimentale) e poco altro sul rendering [V].
- **`gl_compatibility` non esclude gli splat.** GDGS dalla 3.2/3.3 ha un backend «Raster» senza
  compute shader che gira anche in Compatibility [V]. Non serve un secondo renderer.
- **Sul web è aperto.** Nessuno dichiara di aver provato GDGS in un export Web, e nel nostro export
  single-thread il suo ordinamento, scritto in GDScript, girerebbe sul thread principale [V+R].
- Per ora **non serve «fare streaming» di uno splat**: si addestra offline sulla stessa workstation
  dove gira il client, e il file è già lì [R].

## 1. Renderer per Godot 4

| Progetto | Ultima attività | Licenza | Godot | Renderer, compute, nativo | Web | Note |
|---|---|---|---|---|---|---|
| [GDGS, ReconWorldLab](https://github.com/ReconWorldLab/godot-gaussian-splatting) | v3.3.0 il 30/07/2026, push 25/08/2026 [V] | MIT | 4.3+ [V]; correzione per la 4.7 [V]; 4.8 non dichiarata | **Compute**: solo Forward+. **Raster**: Forward+, Mobile, Compatibility, niente compute (beta). Solo GDScript e shader [V] | non citato [V] | Legge `.ply`, `.compressed.ply`, `.splat`, `.sog` v2, `.glb` KHR, `.usdz` [V] |
| [godotGS, klausi3D](https://github.com/klausi3D/godotGS) | push 28/12/2026 [V] | MIT | **fork del motore 4.5** [V] | renderer interno, HLOD e streaming | no [V] | Alpha, solo nightly. Viola la regola «ultima stabile»: scartato [R] |
| [haztro](https://github.com/haztro/godot-gaussian-splatting) | push 13/03/2026 [V] | MIT | 4.6 [V] | compute, radix sort su GPU | no [R] | Visualizzatore dimostrativo, solo `.ply` |
| [2Retr0](https://github.com/2Retr0/GodotGaussianSplatting) | push 29/08/2024 [V] | MIT | non dichiarata | `RenderingDevice`, tutto compute | no [R] | 108 FPS, `bicycle`, 1080p, RTX 3060 Ti, 3,07 GB [V]. Fermo |
| [entities-godot-3dgs](https://github.com/V-Sekai-fire/entities-godot-3dgs) | non rilevata (repository spostato) | MIT | non dichiarata | importatore glTF KHR | non citato | Sperimentale [V] |
| [ink2godot](https://github.com/CyberAnomalo/ink2godot) | push 22/11/2026 [V] | MIT | 4.7 [NV] | GDGS modificato | no [R] | Demo stilizzata |

L'unico candidato serio è **GDGS**. Tre issue aperte, nessuna su web o 4.8; la
[#32](https://github.com/ReconWorldLab/godot-gaussian-splatting/issues) propone LOD e paging, che
quindi oggi **non ci sono** [V].

### Il backend Raster, letto nel sorgente

[rendering-backends.md](https://github.com/ReconWorldLab/godot-gaussian-splatting/blob/main/docs/rendering-backends.md)
e i file in `addons/gdgs/runtime/render/raster/` [V]:

- quad istanziati (`MultiMesh`, 128 splat per istanza), dati in texture float32 e float16,
  144 B per splat di VRAM contro i 240 B più buffer del Compute (~2,8 GB a 6 M);
- ordinamento: counting sort a 65536 secchi in **GDScript**, tre cicli su tutti gli splat, rifatto
  solo quando la vista ruota oltre circa 1°, su `WorkerThreadPool`; ritardo di 1-3 fotogrammi;
- l'importazione è un plugin dell'editor verso una risorsa. Il caricamento a runtime da rete non è
  documentato: `GaussianResource` è un blocco di 60 float per splat più `xyz`, quindi si può
  riempire da codice nostro, ma va provato [R]. I decoder fanno un ciclo GDScript per splat [V]:
  conviene preparare i byte nel formato finale sul server [R];
- la larghezza delle texture è limitata da una costante (16384), non dal limite della GPU [V]. Con
  un limite di 4096, comune su GPU modeste, ci stanno circa 1,4 M di splat [R];
- **rischio per le mappe a pezzi**: ogni nodo ordina solo i propri splat e ha un AABB enorme
  centrato nell'origine [V]; più nodi trasparenti verrebbero composti in ordine arbitrario. Con il
  Raster, i chunk vanno fusi in un solo nodo prima dell'ordinamento [R, da verificare].

### Web

Godot **non supporta WebGPU**; il Web è WebGL 2 con il solo renderer Compatibility [V,
[documentazione](https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_web.html)],
e Compatibility non ha `RenderingDevice` né compute
([renderers](https://docs.godotengine.org/en/stable/tutorials/rendering/renderers.html)) [V]. Il
fork [ringoz/godot-webgpu](https://github.com/ringoz/godot-webgpu) è fermo alla base 4.7.2 ed è
mantenuto «best effort» [V]: non è un'opzione con la regola sull'ultima stabile.

Quindi sul web resta solo il Raster, con due problemi:

1. senza thread, `WorkerThreadPool` esegue il task subito sul thread chiamante
   ([sorgente 4.8](https://github.com/godotengine/godot/blob/4.8-stable/core/object/worker_thread_pool.cpp)) [V]:
   ogni riordino è uno scatto lungo quanto il sort. La durata non è misurata da nessuno;
2. le vie d'uscita classiche (export con thread, o sorter in GDExtension) chiedono
   cross-origin isolation [V], cioè intestazioni COOP/COEP **e un contesto sicuro**: la pagina
   servita in HTTP semplice da un'altra macchina non lo è. Servirebbe HTTPS, per esempio con
   `tailscale serve` [R].

## 2. Costo dell'ordinamento

| Renderer | Dove ordina |
|---|---|
| GDGS Compute | GPU, radix sort per tile, ogni fotogramma, splat duplicati sulle tile 16x16 coperte [V] |
| GDGS Raster | CPU, GDScript, solo su rotazione [V] |
| haztro, 2Retr0 | GPU, radix sort [V] |
| [Spark](https://worldlabs.ai/blog/spark-2.0) (Three.js, WebGL 2) | distanze su GPU, rilettura, radix sort in un Web Worker [V] |

Tempi di sort misurati nel browser, scena `garden` (5,8 M), RTX 3070
([WebSplatter, arXiv 2602.03207](https://arxiv.org/html/2602.03207v1), Tab. 4) [V]: visualizzatori
WebGL con sort su CPU 55,8 e 72,0 ms; WebGPU 2,3-5,4 ms. Sono JavaScript ottimizzati: per GDScript
in WebAssembly **non ho alcun numero**, e mi aspetto peggio [R].

## 3. Quanti splat, a quale fotogrammi al secondo

**Nessuna misura esiste per la RTX 2080 Super né per l'UHD dell'N5105**, e nessuna di GDGS con
FPS. I riferimenti più vicini, tutti fuori da Godot tranne uno:

| Hardware | Scena | Risultato | Fonte |
|---|---|---|---|
| RTX 2080 (non Super) | `bicycle` 6,13 M | VKGS (rasterizzatore Vulkan) 144 FPS; riferimento CUDA 52 | [arXiv 2503.18682](https://arxiv.org/abs/2503.18682), Tab. 2 [V] |
| RTX 2080 | `truck` 2,54 M | VKGS 170 FPS | idem [V] |
| RTX 3060 Ti, **Godot** | `bicycle` 1080p | 108 FPS | [2Retr0](https://github.com/2Retr0/GodotGaussianSplatting) [V] |
| RTX 3070, browser | `garden` 5,8 M | WebGL 62-89 ms a fotogramma; WebGPU 9,5 ms | WebSplatter [V] |
| Intel NUC, grafica integrata (i9-9980HK) | `garden` 5,8 M | WebGL 342-368 ms; WebGPU 151 ms | WebSplatter [V] |

La 2080 Super dovrebbe quindi reggere qualche milione di splat con un renderer a GPU [R]. Con il
Raster di GDGS il limite sarà probabilmente la CPU del sort, non la GPU [R]. L'N5105 è più debole
della macchina NUC citata: a milioni di splat è fuori discussione; per 100-300 mila non ci sono
dati [R].

## 4. Che cosa comporta il nostro `gl_compatibility`

- **Raster dentro il viewer attuale**, stessa scena, tre export: la via a costo minore.
- **Forward+ solo desktop** per il backend Compute: il renderer vale per tutto il processo, non per
  una scena. Si fa con un override per piattaforma di `renderer/rendering_method` o con
  `--rendering-method` all'avvio [R]. Costa: due configurazioni da provare
  (`scripts/check-viewer.sh` raddoppiato) e un `CompositorEffect` in scena. Da fare solo se il
  popping o il sort del Raster si dimostrano un problema.
- **Web**: ripiego a nuvola di punti colorata, scelto con `OS.has_feature("web")`. Se si vuole lo
  splat nel browser, il gateway può servire una pagina separata con
  [Spark](https://github.com/sparkjsdev/spark) (MIT, push 25/12/2026 [V]): non è Godot, è una
  seconda interfaccia da mantenere [R].

## 5. Trasporto

### Formati

| Formato | Byte per splat | 1 M di splat | Stato, note |
|---|---|---|---|
| `.ply` 3DGS, SH grado 3 | 248 (62 float) [R]; circa 232 [NV] | ~248 MB | formato di addestramento e archivio |
| `.glb` + [KHR_gaussian_splatting](https://github.com/KhronosGroup/glTF/tree/main/extensions/2.0/Khronos/KHR_gaussian_splatting) | simile al PLY [V] | ~240 MB | **ratificata** [V]; data 03/09/2026 [NV]; nessuna estensione di compressione elencata [V] |
| `.splat` | 32, senza SH [NV] | 32 MB | banale da leggere; perde i riflessi |
| `.compressed.ply` | ~16 senza SH [NV] | ~16 MB | GDGS lo legge |
| [SOG](https://developer.playcanvas.com/user-manual/gaussian-splatting/formats/sog/) | ~16 base più SH, poi WebP [V, stima della pagina] | 15-20 volte meno del PLY [V] | GDGS legge la v2 |
| [SPZ v4](https://github.com/nianticlabs/spz) | 20 più SH, prima di ZSTD [V] | circa 10 volte meno del PLY [V] | MIT, C++; **GDGS non lo legge** [V] |

Per noi: PLY come archivio sulla workstation; `.compressed.ply` o `.splat` per il viewer, convertiti
con [splat-transform](https://github.com/playcanvas/splat-transform) [V: esiste; uso nostro non
provato]. SOG e SPZ solo se la banda si rivela il limite.

### LOD e streaming a pezzi

Esistono, ma non in un addon Godot: **RAD** di Spark (albero LOD, blocchi da 64 K splat, offset di
ogni blocco nell'intestazione, budget di 0,5-2,5 M splat a fotogramma) [V]; **Streamed SOG** di
PlayCanvas (`lod-meta.json` più chunk SOG)
([specifica](https://developer.playcanvas.com/user-manual/gaussian-splatting/formats/streamed-sog/))
[NV]; l'HLOD di godotGS, nel fork [V]. In GDGS non c'è nulla: per una stanza non serve [R].

### Aggiornamenti mentre la mappa cresce

Oggi non c'è un produttore di splat incrementali: non abbiamo odometria, e il piano in `TODO.md` è
registrare e addestrare dopo. Il protocollo va quindi pensato per **revisioni di tessere
spaziali**, non per singole gaussiane [R].

La coda «solo l'ultimo» del gateway è sbagliata per i chunk (ne perderebbe). La sostituisce un
modello a **manifesto più richiesta** [R]:

1. un topic di testo `map`, con solo il manifesto: versione e, per tessera, id, revisione, byte,
   numero di elementi, AABB, SHA-256. Il manifesto è uno stato, quindi «solo l'ultimo» va bene;
2. il client chiede le tessere che gli mancano con `GET /map/<id>-<rev>` sulla stessa porta: file
   immutabili, con `ETag`, che il client tiene in cache;
3. il client non manda nulla sul WebSocket: **il gateway resta di sola lettura**.

Che cosa manca nel gateway, letto nel codice [V]: `static_site` carica in memoria i file all'avvio
e non gestisce `Range`; serve un gestore separato che legga una cartella che cresce, rifiuti
percorsi fuori da essa e invii con `tryEnd`/`onWritable` (già usati in `server.cc`). `Range` non
serve con tessere piccole. I download grossi condividono rete e ciclo di eventi con i fotogrammi
in diretta: limitarne il ritmo o usare un processo e una porta separati [R]. Una mappa di casa è un
dato privato e nessuno chiede chi è il client: da scrivere in `SECURITY.md` prima di servirla [R].

Frame binari sul WebSocket sono l'alternativa peggiore: servono code affidabili per client,
ripresa dopo disconnessione e controllo di flusso, tutte cose che HTTP dà già [R].

### Banda

Aritmetica, non misure [R]. Un milione di splat: `.splat` (32 MB) richiede 2,6 s a 100 Mbit/s e
10 s a 25 Mbit/s; PLY (248 MB) 20 s e 79 s. La porta del Pi negozia 100 Mbit/s. La portata di
Tailscale su Wi-Fi 5 sull'N5105 **non è misurata** e la ricerca precedente stima 25-40 Mbit/s
sostenibili vicino all'access point
([01-architettura-calcolo.md](01-architettura-calcolo.md), [S]).

## 6. Le alternative oneste

| | Nuvola colorata a voxel | Mesh TSDF | Splat |
|---|---|---|---|
| Da che cosa | depth, colore e pose | depth e pose | foto e pose, addestramento su GPU |
| Disponibile | subito, in diretta | in diretta; [nvblox](https://nvidia-isaac-ros.github.io/repositories_and_packages/isaac_ros_nvblox/index.html) chiede GPU NVIDIA [NV] | minuti o ore dopo |
| Byte per elemento | 9-15 [R] | vertici più indici | 16-248 |
| Godot, tre export | sì, `ArrayMesh` a punti, nessun addon [R] | sì, idem [R] | desktop sì; web ignoto |
| Utile per navigare | sì (voxel) | sì (superfici) | no, senza un passo di voxelizzazione |
| Resa visiva | povera | media | ottima |

Mai inviare nuvole grezze: 640x480 punti a 15 B sono 4,6 MB a fotogramma, circa 550 Mbit/s a 15 Hz
[R]. A voxel e a tessere, una stanza sta in pochi MB (600 mila punti a 9 B = 5,4 MB) [R]. Tutte e
tre usano lo stesso manifesto. Per grandi nuvole in Godot conta dividere in tessere, per il culling
([godot_rviz2 PR #27](https://github.com/yukkysaito/godot_rviz2/pull/27), [NV]).

## 7. Dove calcolare

- **Pi e station (N5105)**: registrano e servono file. Non addestrano e non disegnano milioni di
  splat.
- **Workstation**: addestra (Brush) e disegna (client Godot). Il viewer può aprire il file locale.
- **Browser**: nuvola o mesh.

Per disegnare **non torna nulla a ROS**. Se in seguito la workstation produce dati che il robot
deve usare (voxel, mappa), proposta [R]: un processo separato dal gateway, per esempio
`map_ingest`, su un'altra porta, spento di default, che accetta solo un artefatto tipizzato con
dimensione massima e SHA-256, lo scrive su disco e annuncia `map/artifact`; nessun publisher di
comandi, niente `joint_command` né `motion_enabled`, con un test sul grafo ROS come
`test_gateway_node`. Rischi: un ingresso di rete senza autenticazione (serve un token), dati
ostili che arrivano a un parser C++, una mappa sbagliata usata un giorno per pianificare passi.

## 8. Raccomandazione

**Via preferita.** Trasporto a manifesto e tessere su HTTP, uguale per tutti i contenuti. In Godot:
nuvola a voxel in tutti e tre gli export; splat solo su desktop con **GDGS Raster dentro
l'attuale `gl_compatibility`**, da file addestrato offline.

*Primo esperimento (un giorno, workstation e station).* Copia usa-e-getta del viewer su Godot 4.8,
GDGS v3.3.0, una scena pubblica ridotta a 100 k, 300 k e 1 M. Misurare: fotogrammi a 1440x900,
tempo di `sort_into` (`Time.get_ticks_usec`), tempo e RAM di caricamento; su Linux nativo (2080
Super), N5105 ed export Web single-thread. Soglie [R, da confermare col proprietario]:
- desktop: **si abbandona GDGS** se non parte su 4.8 o sta sotto 60 FPS a 1 M sulla 2080 Super, o
  se il sort supera 100 ms (popping evidente);
- web: **niente splat nel browser** se il sort supera 33 ms a 300 k o la media sta sotto 20 FPS.

**Ripiego.** Solo nuvola o mesh in Godot; gli splat si guardano fuori, nel visualizzatore di
[Brush](https://github.com/ArthurBrussee/brush) o in una pagina Spark/SuperSplat.

*Primo esperimento.* Da un bag della D455 (o da un `.ply` qualsiasi) produrre tessere a 9 B per
punto, servirle da un server statico e caricarle nel viewer Web sull'N5105. Misurare byte, tempo di
caricamento e FPS a 100 k, 500 k, 1 M. Si abbandona sotto 30 FPS a 500 k.

Rispetto alla ricerca precedente non c'è contraddizione: lo splat resta sul GPU remoto
(01-architettura-calcolo, riga 248). Si aggiunge che per disegnarlo non serve cambiare renderer.

## 9. Domande aperte

| Domanda | Come si verifica |
|---|---|
| GDGS v3.3.0 funziona su 4.8? | esperimento 1; i suoi test headless |
| Il Raster funziona in un export Web? | esperimento 1 |
| Quanto dura il sort in GDScript? | strumentare `sort_into` |
| Si può caricare una risorsa a runtime, a export fatto? | costruirla da byte scaricati |
| Più nodi si compongono nell'ordine giusto? | due splat sovrapposti, confronto con uno fuso |
| Portata reale Tailscale/Wi-Fi 5 verso station e workstation | `iperf3` nei due sensi, con e senza tunnel |
| La workstation usa Linux o Windows per il client? | chiedere; decide driver e programma da provare |

## 10. Proposte per TODO.md e STATUS.md

```markdown
Splats and maps in the viewer:

- [ ] Try GDGS (Raster backend) on Godot 4.8 with a public splat: desktop, N5105, Web export
- [ ] Measure frame rate, sort time, load time and memory at 100k, 300k and 1M splats
- [ ] Decide: splats on desktop only, or in the browser too
- [ ] Define map tiles and their manifest in doc/gateway-protocol.md, with recorded fixtures
- [ ] Serve map tiles read-only from the gateway (GET only, no path escape), with tests
- [ ] Write in SECURITY.md that a map of the home is served to anyone who reaches the port
- [ ] Draw a voxel point cloud in all three viewer exports
- [ ] Measure Tailscale over Wi-Fi 5 with iperf3, both directions
```

Riga per STATUS.md:

| Component | State | Note |
| --- | --- | --- |
| Splats in the viewer | 🔴 | researched on 28 December 2026; nothing built or measured |

## Fonti principali

Tutte lette il 28/12/2026; i collegamenti sono nel testo. **[V]**: README, release e sorgenti di
GDGS; README di godotGS, haztro, 2Retr0, entities-godot-3dgs; date e licenze dall'API di GitHub;
documentazione Godot (export Web, renderer); [archivio download](https://godotengine.org/download/archive/)
e [note della 4.8](https://godotengine.org/releases/4.8/) (pagine lette solo in parte, fino a
100 000 caratteri); `worker_thread_pool.cpp` della 4.8; WebSplatter; il PDF di arXiv 2503.18682;
blog di Spark 2.0; pagine SOG e formati di PlayCanvas; repository SPZ; registro glTF; codice di
`hexapod_gateway`. **[NV]**: byte per splat di `.splat` e `.compressed.ply`, data di ratifica di
KHR, Streamed SOG, nvblox, ink2godot, godot_rviz2 (letti come riassunti di ricerca).

## 10. Esito del primo esperimento (1 gennaio 2027)

Eseguito sulla workstation del proprietario: i9-11980HK, **RTX 3080 Laptop 16 GB** (non la 2080
Super ipotizzata sopra), Windows, Godot 4.8 ufficiale, GDGS v3.3.0, finestra 1440x900, V-sync
spento, 20 s di orbita. Scena: GSPB_11 Courtyard (Zenodo, CC BY 4.0), tagliata a caso a 100 k,
300 k e 1 M. Progetto di prova a sé, non il viewer. Numeri completi in
[09h-gdgs-trial-results.txt](09h-gdgs-trial-results.txt). Tutto misurato [V].

| Splat | Raster `gl_compatibility`: FPS medi / 1 % peggiore | Sort CPU medio / max | Compute Forward+: FPS medi |
|---|---|---|---|
| 100 k | 331 / 35 | 28 / 46 ms | 864 |
| 300 k | 402 / 76 | 79 / 113 ms | 722 |
| 1 M | 441 / 125 | 237 / 342 ms | 372 |

- **Parte su 4.8**: sì, import senza errori, i cinque test headless del plugin passano.
- **60 FPS a 1 M**: sì, con ampio margine.
- **Sort entro 100 ms**: sì a 300 k, **no a 1 M** (237 ms con l'editor; circa 171 ms stimati per
  un export, fattore 0,72 misurato sull'N5105 [R]). Il sort è asincrono: i fotogrammi non
  rallentano, ma l'ordine arriva in ritardo di quel tempo mentre la camera ruota.
- **Compute su Forward+** funziona sulla NVIDIA con la 4.8 e ordina sulla scheda; il viewer oggi
  è `gl_compatibility`, e l'export Web non può usarlo.
- Sull'N5105, senza disegnare: sort medio 67, 164 e 523 ms.
- **Non provato**: export Web, Linux nativo, uno splat vero di una stanza, i tagli non casuali.
  I tagli casuali sono radi: a 100 k e 300 k coprono meno schermo e lusingano gli FPS.

Secondo le soglie scritte, il Raster va abbandonato a 1 M e regge a 300 k. Resta al proprietario
scegliere fra un tetto di circa 300 k, un viewer desktop su Forward+ con Compute, o nessun GDGS.

## 11. Esito nel browser (1 gennaio 2027)

Export Web del progetto di prova, stesse impostazioni del viewer (senza thread, `gl_compatibility`,
WebGL 2), GDGS v3.3.0 Raster con una correzione di poche righe: così com'è pubblicato nel browser
non disegna, perché chiama `get_rendering_device()`. Servito dalla station, aperto dal proprietario
su Opera (Windows, RTX 3080 Laptop, finestra 3750x1870) e su Safari (iPhone, iOS 18.7). Tutto
misurato [V], dai browser stessi.

| Dispositivo | Splat | FPS ruotando (medi) | FPS a camera ferma | Sort medio / max |
|---|---|---|---|---|
| Opera | 100 k | 70 | 101 | 39 / 58 ms |
| Opera | 300 k | 9 | 98 | 108 / 135 ms |
| iPhone | 100 k | 0,4 | 59 | 524 / 533 ms |
| iPhone | 300 k | 0,7 | 60 | 1516 / 1534 ms |

- **Forward+ e Compute nel browser non esistono**: la documentazione della 4.8 dice che l'export
  Web usa solo WebGL 2 e che WebGPU non è supportato [V, letto].
- Senza thread il sort gira sul thread principale e **tiene fermo il fotogramma** per tutta la sua
  durata. Un export con thread richiede HTTPS e intestazioni che il gateway oggi non dà.
- Soglie scritte (sort entro 33 ms a 300 k, almeno 20 FPS medi): **fallite su entrambi**. Sull'iPhone
  il sort è oltre dieci volte più lento che su Opera; la pagina è stata nascosta almeno una volta
  durante la misura, ma il sort da solo dà gli stessi tempi.
- Sull'N5105, in Chromium con disegno software: sort mediano 89, 229-251 e 732-753 ms.

**Niente splat di GDGS nella dashboard online.** Restano, non provati: un visualizzatore in
JavaScript accanto al canvas di Godot (Spark, PlayCanvas, SuperSplat; MIT; ordinano fuori dal
thread principale), oppure solo punti o mesh.

## 12. Nuvola di punti nel browser (2 gennaio 2027)

Dopo la decisione del proprietario (punti o mesh nella dashboard online), una pagina di prova fuori
dal repository: export Web di Godot 4.8, file a 9 byte per punto (tre u16 di posizione nel
riquadro, tre u8 di colore), errore massimo di posizione 0,08 mm, tre modi di disegno (`points`,
`points_once`, `quads`). La nuvola vera viene da una registrazione della D455 con le luci accese
(174.172 punti); 500 k è densità aggiunta sulle stesse superfici, non misura.

| | Opera, RTX 3080, 3750x1870 | iPhone, Safari, 1206x2142 |
| --- | --- | --- |
| 100 k, FPS medi (1 % peggiore) | 54-58 (21-31) | 60 (45-51) |
| nuvola vera | 58-60 (24-31) | non arrivata alla fine |
| 500 k `points` | 60 (36) | 60 (48), una sola corsa |
| 500 k `points_once` | 59 (29) | **non misurato** |
| 500 k `quads` | 59 (31) | **non misurato** |
| decodifica di 500 k | 14 ms | 107 ms |

- Soglia scritta prima: almeno 30 FPS medi a 500 k. **Superata su Opera; sull'iPhone solo con
  `points`**, in una corsa [M, risultati della pagina].
- **Sull'iPhone la pagina è ripartita tre volte perché il proprietario l'ha ricaricata** (detto da
  lui il 2 gennaio 2027): non è un guasto né un limite di memoria. Per questo la prova lì non è
  arrivata in fondo, e resta aperto un punto solo: `points_once` a 500 k, il modo che usa il
  visualizzatore, sull'iPhone non è mai stato misurato.
- Su Opera ogni riga porta «the picture is empty»: la pagina chiede che la nuvola copra almeno il
  5 % della finestra e in quella finestra larga copre il 3,3 % in orbita e il 20 % da dentro,
  uguale nei tre modi. È la soglia del controllo a essere stretta per uno schermo 2:1; che
  l'immagine fosse giusta lì lo può dire solo chi l'ha guardata.
- L'iPhone ha usato l'indirizzo senza `light=1`, quindi colori schiariti 8 volte: non cambia i
  tempi, ma l'aspetto su quel telefono non è giudicabile da questa prova.
