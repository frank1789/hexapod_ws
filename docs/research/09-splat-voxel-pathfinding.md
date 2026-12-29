# Splat, voxel, mesh e comandi dal client: sintesi

Legenda: **[V]** letto sulla fonte primaria o nel repository, **[NV]** non verificato, **[S]**
ragionamento o stima, **[M]** misurato da [09f](09f-voxel-streaming.md) con un prototipo, **[P]**
proposta di questa sintesi, non ricercata. Data: 28 dicembre 2026.

**Sull'hardware e sul codice del progetto non è stato provato nulla.** Le uniche misure sono quelle
del prototipo di 09f.

Allegati, con la lettera con cui si citano fra loro: [09a](09a-creazione-splat.md) (A, creazione),
[09b](09b-streaming-godot.md) (B, Godot), [09c](09c-voxelizzazione.md) (C, voxel),
[09d](09d-pathfinding-godot.md) (D, percorsi), [09e](09e-video-voxel.md) (E, il video, con la
[trascrizione](09e-video-transcript-en.txt)), [09f](09f-voxel-streaming.md) (F, voxel a flusso),
[09g](09g-produttore-splat-online.md) (G, il produttore di splat online, 29 dicembre 2026).

## La richiesta

Creare un Gaussian splat dai dati della D455, portarlo in Godot, voxelizzarlo «con un calcolo molto
efficiente sullo streaming dello splat», come nel
[video di riferimento](https://youtu.be/vFnYON7xRqM) ([09e](09e-video-voxel.md)), e ricavarne
**una mesh con cui calcolare collisioni e pathfinding**.

## Decisioni del proprietario (28 dicembre 2026)

1. I voxel si calcolano **come nel video**, sullo streaming dello splat. La sorgente è **lo splat
   calcolato dalla D455, colore e depth**.
2. La voxelizzazione serve a ottenere la mesh per collisioni e pathfinding.
3. Il gateway diventa **lettura, elaborazione e scrittura lato client**; senza client si prova sul
   LattePanda. «Sì, il client può scrivere ora ed elaborare.»
4. La scrittura vive **nello stesso processo** del gateway.
5. Dal client si clicca il punto che il robot deve raggiungere camminando; dalla UI di Godot si
   impostano andatura, velocità dei servo, passo e simili.
6. **Basta che il robot sia armato**; il joypad è solo un altro modo di comandarlo. Nessuna
   conferma per ogni percorso.
7. Va bene come disegnato: se dal client non arrivano dati e non è connesso, i comandi vengono da
   altre sorgenti, come il joypad.
8. Tempi del passaggio client/stazione: da valutare, «per ora preferisco realtime».
9. **Qualunque client della rete locale o di Tailscale può armare. Nessuna autenticazione, per
   ora.**
10. Approvate: scritture accettate solo da indirizzi privati (LAN) e Tailscale; **lo stop vince
    sempre** e per muoversi serve un nuovo arm.
11. Il modello 3D sarà probabilmente riesportato da Maya in glTF, selezionando il selection set
    della skeletal mesh (il file lo fornisce il proprietario).

12. Il calcolo dei voxel va bene in **un programma separato**, sulla macchina del client accanto al
    client Godot e non dentro Godot.
13. **Lo splat cresce mentre il robot si muove.** Quindi serve la voxelizzazione incrementale (a
    flusso) e, a monte, **un produttore di splat incrementale, online**: non ne è stato trovato uno
    pronto per ROS 2 con una RealSense (09a ha rimandato il SLAM a splat online). È la prima ricerca
    da fare per la parte splat, prima del voxelizzatore. *Fatta il 29 dicembre 2026:
    [09g](09g-produttore-splat-online.md).*

**Lettura di questa ricerca, non parole del proprietario**: il client comanda al livello del joypad
(goal, andatura, velocità, passo, arm, stop) e **non scrive angoli dei giunti**; la velocità dei
servo resta limitata da ciò che il nodo servo già impone.

**Istruzione vigente**: i servo del robot reale restano **spenti** finché il proprietario non dice
altro.

## In una frase

**Lo splat diventa voxel, i voxel mesh, la mesh collisioni e percorsi sulla macchina del client, che
scrive comandi e risultati attraverso il gateway; la stazione è il ripiego** [S]. Tre pezzi non
esistono ancora: chi produce lo splat a tessere mentre il robot cammina, il flusso di dati verso il client e chi fa seguire
un percorso all'andatura.

## La via

```mermaid
flowchart LR
    CAM["D455<br/>colore + depth"]
    SP["Workstation<br/>pose e training dello splat"]
    GW["Stazione: hexapod_gateway<br/>lettura e scrittura, stesso processo"]
    CL["Macchina del client<br/>Godot, con voxel_worker come programma separato"]
    FB["Stazione (ripiego)<br/>voxel_worker, percorsi"]
    RB["ROS e robot<br/>andatura, path_guard, MotionGate"]
    JOY["Joypad, Maya"]

    CAM --> SP
    SP -->|"tessere, pose, depth ridotta: da costruire"| GW
    GW <-->|"dati; goal, arm, stop, percorso, mesh"| CL
    GW -.-> FB
    FB -.-> RB
    GW -->|"solo la lista chiusa"| RB
    JOY --> RB
```

Il diagramma è il disegno da costruire. Oggi il gateway porta solo i topic del dashboard [V], non
c'è odometria né SLAM in funzione e nessun nodo trasforma l'andatura in angoli [V].

## Dai dati allo splat ([09a](09a-creazione-splat.md))

Offline sulla workstation: RTAB-Map per pose metriche, un nostro convertitore verso
`transforms.json` e `init.ply`, poi il training.

La decisione «colore **e depth**» pesa sulla scelta del trainer:

- **Brush** usa la depth solo per inizializzare, senza supervisione [V].
- **LichtFeld Studio** ha una loss di depth metrica [V]; è GPL-3.0 (strumento esterno), solo
  NVIDIA, da compilare. Non provato.

Se basti l'inizializzazione è una domanda aperta; proponiamo di confrontarli sulla stessa
registrazione [P].

**«Sullo streaming»**: oggi nessuno produce uno splat a pezzi ([09b](09b-streaming-godot.md),
09f). Un training offline tocca tutte le gaussiane; il SLAM a splat online è rimandato per licenze
e maturità (09a). Lo streaming presuppone un produttore che congeli le tessere lontane, da trovare.
Poiché lo splat deve crescere mentre il robot si muove (decisione 13), **quel produttore è
necessario**: il training offline qui sopra serve alle prime prove, non al risultato chiesto.

**Esperimento offline** (soglie proposte): 3-5 minuti a mano, con scatole di 3, 5 e 10 cm, tre distanze
note, muro bianco e gambe di sedia. Si scarta se il tracking si perde più di una volta o l'anello
non si chiude, PSNR < 22 dB, distanze oltre il 3%, più di 7,5 GB o di 1 ora a 1,5 M di splat.

### Il produttore online ([09g](09g-produttore-splat-online.md), 29 dicembre 2026)

Il 28 dicembre nessun prodotto pronto per ROS 2 era stato trovato. **Ora uno c'è**, RGBD-3DGS-SLAM,
che legge colore e depth da ROS 2 e scrive la mappa mentre cresce [V]; ma non chiude gli anelli, si
ferma a 60.000 gaussiane e dal vivo insegue male la camera [V, misure del suo autore]. Niente è
stato eseguito qui.

- **Via principale** [P]: RTAB-Map sul LattePanda per le pose; i soli keyframe all'MSI attraverso il
  gateway, 2-5 Mbit/s [S]; lì un piccolo mapper nostro su gsplat, a **sottomappe che una volta
  chiuse non cambiano più**. Un anello sposta la loro posa, non il contenuto.
- **Ripiego** [P]: RGBD-3DGS-SLAM così com'è, che richiede Linux o WSL2 sull'MSI.
- Prova di un giorno per ciascuna, con le soglie, in 09g e in `TODO.md`. Prima serve la
  registrazione.
- 09g corregge 09a: 2DGS-SLAM, GS-ICP, RTG-SLAM e GPS-SLAM contengono codice Inria solo non
  commerciale.

## Lo splat in Godot (09b)

Splat da guardare solo su desktop, con **GDGS** Raster in `gl_compatibility`; nel web la questione
è aperta. Le tessere viaggiano come manifesto più file via HTTP GET. **Si scarta** GDGS se non
parte su Godot 4.8, sta sotto 60 fps a 1 M sulla 2080 Super o ordina oltre 100 ms; niente splat nel
browser se il sort supera 33 ms a 300 k o la media è sotto 20 fps.

## Dallo splat alla mesh (09e, 09f, [09c](09c-voxelizzazione.md))

### L'algoritmo di riferimento, come lo fa il codice

`splat-transform` 3.13.1 di PlayCanvas, MIT [V]:

1. **Densità** per voxel: `sigma = Σ opacity · exp(-0,5 d²)` nel punto del voxel più vicino al
   centro di ogni gaussiana, entro 3 sigma; solido se `1 - exp(-sigma) >= 0,1`.
2. **Pulizia**: toglie i voxel isolati e riempie i buchi di un voxel.
3. **Esterno** (allagamento dal bordo) o **suolo** (colonne).
4. **Carve** dal seme: tutto ciò che l'ingombro non raggiunge diventa solido.
5. **Mesh**: marching cubes (`smooth`, default) o rettangoli greedy (`faces`), in GLB.
6. Octree `.voxel.json` + `.voxel.bin`.

**Dove il video semplifica** [V]: la «capsula» è una **scatola**; il carve è un'apertura
morfologica, quindi **chiude ogni buca più stretta del robot**; la pulizia toglie solo voxel
singoli; l'esterno si salta se il seme è raggiungibile da fuori; la mesh a rettangoli non è il
default. La voxelizzazione richiede WebGPU: **non ha un percorso CPU**.

**GDGS dalla 3.1.0 contiene un port GDScript di questa pipeline** [V], con uscita in
`StaticBody3D` e `ConcavePolygonShape3D`. Non è incrementale; ha limiti di 16,78 M di voxel e 2 M di
gaussiane; in `gl_compatibility` l'accumulo ricade sulla CPU; l'uso a runtime è [S].

### Il disegno a flusso (09f, proposta)

- Tessere di 32³ voxel. **Accumulo in interi**, così sottrarre la vecchia revisione è esatto.
- Soglia e pulizia solo dove un bit cambia; bloccato = solido **o ignoto**, dilatato
  dell'ingombro.
- Raggiungibilità globale con componenti per tessera, portali e union-find; mesh, collisione e
  navmesh solo per le tessere cambiate. Il riempimento esterno non serve.
- Libreria C++20 `voxel_core` (senza ROS né Godot) in un processo `voxel_worker`, lo stesso su
  client e stazione; GPU solo se una misura la chiede.

**Misure [M]**: prototipo in Node 22, un thread, N5105 a 2,1-2,3 GHz con altri processi; scena
pubblica `room` (1,59 M di gaussiane, **scala metrica assunta**); modifiche sintetiche. Non è
`splat-transform` né il prodotto.

| A 2 cm | Valore |
|---|---|
| Accumulo, regola dello strumento / ridotta (2,1% di solidi persi) | 36 s / 5,6 s |
| Ridotta, solo la fascia di 64 cm sopra il pavimento | 1,3 s |
| Aggiornare la raggiungibilità dopo una tessera / da zero | 24-210 ms / 0,98-1,34 s |
| Differenze fra incrementale e completo | 0 voxel, 16 prove su 16 |

La regola proposta era di costruire la versione incrementale solo se il ricalcolo completo supera
5 s a 2 cm. **La decisione 13 la supera: la versione incrementale serve**, perché lo splat cresce
mentre il robot si muove. Il ricalcolo completo si misura lo stesso, come riferimento con cui
confrontare ogni aggiornamento.

### Parametri del robot e mesh in Godot

Voxel **2 cm**; raggio 0,24 m; altezza 0,25 m [S]; `agent_max_climb` 2 cm finché non si misura (i
3 cm sono l'alzata del piede, non il gradino superabile). `cell_size` 0,02, `cell_height` 0,01.
Collisioni: un corpo statico concavo per tessera; per «il corpo ci sta?» basta leggere il bit
«bloccato». Navmesh: una region per tessera, bake asincrono [V le API]; nel web senza thread va
assunto che blocchi [NV]. Le facce che il carve inventa sulle buche restano nella collisione ma
**escono dalla navmesh** [P di 09f]. Una stanza a 2 cm: circa 77 k triangoli [S]. Gli appoggi
restano su una mappa di elevazione 2.5D, mai sulla mesh. Le scale da 16 cm non si uniscono da sole:
serve un'azione dedicata.

### Il rischio: lo splat non ha l'«ignoto»

È l'obiezione di 09c, che consigliava la depth. Con la decisione diventa un rischio da mitigare: un
buco nello splat può essere pavimento mancante o un ostacolo che non c'è. Il carve rende bloccato
ciò che non si raggiunge, ma **una zona mai osservata e raggiungibile resta libera**. Mitigazione
(09f): **mai osservato = bloccato**. Servono pose e intrinseci dei fotogrammi, depth ridotta
(160x120, D455 o renderizzata) e revisione, oppure la bitmask già fatta; meglio almeno 3 viste.
**Senza questi dati il metodo non è sicuro per pianificare.** Il gateway oggi non li porta.

### Primo esperimento (un giorno, workstation)

`splat-transform` su una stanza a scala nota, a 5 e 2 cm, poi GLB in Godot 4.8 e prova di GDGS.

| Misura | Si scarta se |
|---|---|
| Strumento sulla 2080 Super | non parte o supera 60 s a 2 cm |
| Ricalcolo completo a 2 cm | si registra il tempo, come riferimento (decisione 13) |
| Pavimento | oltre l'1% delle celle a più di un voxel dalla mediana locale |
| Navmesh | bake oltre 2 s o un percorso su cinque sbagliato |
| Mesh | oltre 100 k triangoli o 10 MB per stanza |

Controllo contro la depth, stessa registrazione (09c): si scarta lo splat se più dello 0,5% delle
celle occupate di riferimento risulta vuoto nella banda del corpo, o le scatole da 5 cm non si
distinguono dal pavimento.

## Percorsi e comandi dal client ([09d](09d-pathfinding-godot.md))

Il client clicca un punto, calcola sulla navmesh e scrive goal e percorso. Ciò che il codice di oggi
non permette [V]:

- **nessuno segue un percorso**: `hexapod_gait` si guida solo da `joypad/state`;
  `GaitSettings` ha andatura e velocità, non direzione;
- **il passo** (`step_length`, `step_height`) sono parametri del nodo, senza messaggio;
- **velocità dei servo**: c'è il topic `write_interval`; il nodo servo non scende sotto
  `min_write_interval_ms` (di fabbrica 0, cioè la rete può solo rallentare) e non supera
  `max_joint_speed_deg_s`.

Esperimento (soglie: bake e stallo da 09d, query [P]): scena da triangoli (gradini, tavolo, porta) e
mesh della stanza, desktop e web. Si scarta se il bake supera 2 s, una query 16 ms (33 nel web) o
un caso resta sbagliato; stallo web > 500 ms: solo desktop o a blocchi. Per il ripiego, Nav2
`SmacPlanner2D` sulla stazione resta un'opzione: si scarta con p95 > 500 ms, > 25% di un core o
> 300 MB.

## Chi calcola che cosa

| Calcolo | Macchina del client (primario) | Stazione (ripiego) | Robot (resta sempre) |
|---|---|---|---|
| Training dello splat | fuori dal client, batch sulla workstation | **impossibile** | no |
| Voxel e mesh | `voxel_worker`, programma separato accanto a Godot | stesso eseguibile, CPU | mappa locale propria |
| Collisioni | Godot | griglia «bloccato» | no |
| Navmesh e percorso | Godot | `recastnavigation`, senza Godot [P di 09f], o Nav2 2D | `path_guard` controlla |
| Comandi | UI di Godot | joypad, Maya | andatura, `MotionGate`, stop |

**La stazione, senza giri di parole.** Con lo splat come sorgente può solo voxelizzare uno splat
**già prodotto**: a workstation spenta non ne arrivano di nuovi. L'N5105 non ha AVX [V]; è stato
visto a 400 MHz su 2900 il 27 dicembre e più tardi a 1,5-2,2 GHz [V]. 09f stima, senza misurarlo,
una stanza intera in 5-11 s di solo accumulo a 400 MHz, e porta già camera, stream e gateway.

## Il canale di scrittura (deciso, da costruire)

Stesso processo del gateway. **Lista chiusa**, con i nomi dei topic fissati nel server:

| Il client scrive | Dove [P] |
|---|---|
| `arm`, `stop` | `~/arm`, `~/stop` del bridge [V che esistono] |
| `gait`, `speed` | `GaitSettings` |
| passo, velocità dei servo | campi nuovi e `write_interval`, entro i limiti |
| `goal`, `path`, `cancel` | `proposal/*` (09d) |
| mappa a voxel, mesh | `offboard/*`, artefatti con dimensione massima e SHA-256 (09c, 09b) |

Mai `joint_command`, `motion_enabled`, nomi di topic scelti dal client.

- **Validazione in C++** (09d): schema chiuso, numeri finiti, dimensioni e frequenze limitate, una
  violazione chiude la connessione. Oggi un frame oltre 1024 byte chiude e l'HTTP accetta solo
  `GET` [V]: l'invio di mesh e mappe va progettato.
- **Sorgente**: solo indirizzi privati e Tailscale; il controllo di `Origin`/`Host` già presente
  resta.
- **Stop** da chiunque e da ogni sorgente vince; poi serve un nuovo arm. Nulla riprende da solo.
- **Robot** (09d): `path_guard` controlla mappa, frame, età, primo punto e percorribilità sui
  propri dati, che oggi non ha. La mappa remota aggiunge ostacoli, non ne cancella (09c).
- **Silenzio del client**: il suo percorso si annulla; comandano le altre sorgenti.
- **Chi calcola**: un client di calcolo alla volta; la stazione subentra appena il silenzio è
  riconosciuto e il client torna appena si ripresenta, «in tempo reale» (nostra lettura). Soglia e
  isteresi **da misurare**: 09d proponeva heartbeat a 1 Hz e 3 s.
- **Da verificare nel codice**: il bridge chiude il cancello se lo stream tace per
  `stream_timeout_ms`; come questo valga per un arm dal client.

**Invariante nuova** da tenere con un test [P]: *nothing a client sends can reach `joint_command`
or move a servo without the motion gate; a stop wins, and movement needs a new arm; nothing is
written from a public address.*

Nella stessa modifica del codice cambiano: `CLAUDE.md`, `SECURITY.md`, `doc/gateway-protocol.md`,
`doc/dashboard.md`, `README.md`, il commento in `compose.yaml` e `test_gateway_node`
(`OffersNothingToTheGraph`). Se sia un'estensione del protocollo v1 o una v2 è non ricercato.

## Rischi accettati

Scelti dal proprietario, contro il parere degli allegati dove indicato:

- **Chiunque sia sulla LAN o su Tailscale può armare e muovere il robot**: niente autenticazione né
  cifratura. 09d chiedeva un token obbligatorio e un tasto fisico, 09b e 09c un token o un processo
  che non muove nulla. «Armato da una persona» vale solo quanto la rete.
- **Scrittura nello stesso processo** della vista: 09b, 09c e 09d volevano processi separati; un
  guasto o un input ostile in C++ può togliere anche la vista.
- **Calcolo lontano dal robot**: copia in ritardo, dipendenza dalla rete, ripiego debole (09d).
- **Sorgente splat** invece della depth (09c): ignoto da ricostruire, rumore del pavimento non
  misurato.

## Contraddizioni

| Che cosa | Stato |
|---|---|
| 09c consiglia la depth; la decisione è lo splat | Deciso; il rischio resta, con la mitigazione di 09f |
| 09a: training offline, SLAM a splat online rimandato; decisione: lo splat cresce mentre il robot si muove | Ricercato in 09g: un mapper nostro a sottomappe, da provare |
| 09c: `-g cpu` forse voxelizza | 09f: **no**, serve WebGPU |
| 09c: 20-60 coppie gaussiana-voxel a 2 cm | 09f: circa dieci volte di più; i tempi desktop erano ottimistici |
| 09b e 09c non dicono che GDGS genera collisioni; greedy meshing «non ricercato» | Superato da 09f |
| 09c: 5 cm bastano; 09d: gradino di 3 cm | 09f: 2 cm, con la riserva sul rumore |
| 09a: PLY, `.spz`, `.sog`; 09b: GDGS non legge SPZ | PLY originale, `.compressed.ply` per il viewer |
| 09b: niente mappe in frame binari; 09c: `VoxelMap` binaria | A tessere cambiate, via manifesto |
| [03](03-terreno-navigazione.md): nvblox escluso su RTX 20xx, licenza ignota | 09c: vale per Isaac ROS; il core è Apache-2.0 |
| 09d: conferma fisica; decisione: basta l'arm | Deciso |
| [01](01-architettura-calcolo.md): un piano validato si finisce senza rete; disegno: si annulla | Deciso come disegnato; diverge da 01 |
| Richiesta «3D», 09d «2.5D» | Navmesh dalla mesh 3D: superfici percorribili, più piani; appoggi e scale a parte |
| [08](08-roadmap.md): Nav2 in fase 3, più piani rinviati | Gli esperimenti si anticipano, l'integrazione no |

## Domande aperte per il proprietario

1. Il gradino da superare senza una manovra dedicata: 2 o 3 cm?
2. Il robot può passare in punti più stretti di 48 cm con le zampe raccolte? Oggi il raggio li
   chiude.
3. Un pavimento mai osservato è vietato, o percorribile con un avviso?
4. La depth serve solo a inizializzare lo splat, o deve anche supervisionarne il training? 09g
   propone entrambe le cose.
5. Dal produttore online (09g, §5): l'MSI può avere WSL2 o Linux con CUDA? Va bene mantenere un
   mapper nostro? Sono accettabili licenze solo non commerciali? Il produttore passa dal gateway o
   può essere un nodo ROS 2? Il robot si ferma mentre la mappa si ricalcola dopo un anello?

## Non verificato

- `splat-transform`, GDGS, RTAB-Map, Brush, LichtFeld, Nav2, bake di navmesh: mai eseguiti qui.
- Scala e rumore del pavimento di uno splat vero; stime C++, a 400 MHz e sulla workstation.
- Sottrazione esatta su GPU; GDGS a runtime e su 4.8; tessere di navmesh a 2 cm; web.
- Il produttore di splat di 09g: velocità, VRAM e qualità sulla RTX 2080 Super, RTAB-Map
  sull'N5105, banda vera dei keyframe.
- Fps e sort degli splat; VRAM e tempo di training; Tailscale su Wi-Fi 5.
- Collisioni del modello 3D del robot contro la mesh: non ricercato.
- Due dati di partenza errati: il Pi 4 ha **8 GB** (`TODO.md`; il brief diceva classe 4 GB) e la
  camera è a **20 cm** da terra (09a parla di pochi centimetri).

## Correzioni proposte ai documenti precedenti

Non applicate: licenza e requisiti di `nvblox` in 03 e [01](01-architettura-calcolo.md); la
pianificazione in remoto di 01 è ora la via decisa; in `STATUS.md` la registrazione avviene dove sta
la camera; i documenti sulla sola lettura, insieme al codice.
