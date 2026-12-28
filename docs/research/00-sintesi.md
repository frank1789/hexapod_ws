# Sintesi

Legenda: **[V]** verificato sulla fonte primaria, **[R]** riportato da terzi, **[S]** stima. Data:
25 dicembre 2026. Il dettaglio e le fonti stanno nei documenti collegati; qui nulla è nuovo.

## In una frase

**Con i 18 HXT12K e queste zampe una scala domestica (alzata 16-19 cm) è quasi certamente fuori
portata**, per coppia e per geometria [S]: il limite teorico a corpo orizzontale è 139 mm, e a
2,5 kg la salita chiede il 96-133 % dello stallo pubblicato. L'unico esapode piccolo che sale scale
vere usa servo da 20 kg·cm su alzate di 9-14 cm, senza codice pubblico [V]. Realistico oggi: il
piano, asperità di 2-4 cm, forse un gradino basso; con servo seriali da 20-30 kg·cm, scale da
12-14 cm. Nessun dato chiesto al proprietario è ancora arrivato: ogni verdetto resta per casi.

## Architettura raccomandata

```mermaid
flowchart LR
    MCU["Microcontrollore<br/>watchdog, 6 contatti,<br/>corrente, IMU esterna"]
    PI["Raspberry Pi 4, ROS 2 Jazzy<br/>servo a 50 Hz, andatura o policy,<br/>odometria, mappa locale,<br/>behavior tree, MotionGate"]
    PWM["2 x PCA9685<br/>18 servo"]
    GPU["Container GPU, Jazzy<br/>SLAM, mappa densa,<br/>consigliere; training a parte"]
    OP["Operatore<br/>Foxglove, Maya, joypad"]
    MCU <-->|"seriale, protocollo proprio"| PI
    PI -->|"I2C, una transazione per scheda"| PWM
    PI -->|"rmw_zenoh: JPEG + depth RVL a 15 Hz"| GPU
    GPU -->|"piani con scadenza, mai setpoint"| PI
    PI -->|"foxglove_bridge, MCAP"| OP
    OP -->|"arma e ferma"| PI
```

- **A bordo, sempre**: driver servo e `MotionHold`, `hexapod_gait` o la policy ONNX a 50 Hz
  (misura nostra: 99 % sotto 7 ms sul Pi 4), odometria visuale RTAB-Map, mappa di elevazione locale
  su depth decimata, Nav2, behavior tree con regole locali, `MotionGate`.
- **Microcontrollore**: watchdog sul flusso PWM, contatti ai piedi, corrente, IMU rigida col corpo.
  L'IMU della D455 sul Pi non è supportata dal produttore [V].
- **Container GPU**: `hexy-perception` (stessa distro del robot, `elevation_mapping_cupy`, SLAM
  completo, consigliere opzionale) e `hexy-train` (mjlab + RSL-RL, senza ROS).
- **Operatore**: Foxglove desktop, Maya sul bridge ZeroMQ esistente. Nessuna logica nel client.
- **Rete caduta**: il robot finisce il passo, mette sei piedi a terra e tiene la posa; il riarmo è
  manuale. Sulle scale non si toglie mai il PWM.

## Le cinque decisioni principali

1. **Misurare prima di costruire, e mettere un cancello sui servo.** Massa, stallo e corsa non sono
   misurati, e decidono tutto il resto. [04-locomozione.md](04-locomozione.md),
   [08-roadmap.md](08-roadmap.md)
2. **Tenere il Pi 4, aggiungere microcontrollore e IMU esterna, riscrivere lo strato servo a
   50 Hz.** Oggi un giro dei 18 servo dura 900 ms; i LattePanda sono classe Pi 5 a prezzo alto.
   [01-architettura-calcolo.md](01-architettura-calcolo.md)
3. **ROS 2 Jazzy ai due capi con `rmw_zenoh_cpp`; dal remoto solo piani con scadenza.** Tutto ciò
   che serve è già su Jazzy; Isaac ROS 5.x chiede Lyrical e resta riserva.
   [01-architettura-calcolo.md](01-architettura-calcolo.md)
4. **`hexapod_gait` come controllore e ripiego; reinforcement learning con mjlab + RSL-RL, deploy
   ONNX Runtime.** Nessun controllore classico mantenuto esiste su ROS 2; dal gradino in su una
   policy è l'unica via dimostrata. [04-locomozione.md](04-locomozione.md)
5. **Odometria visuale RTAB-Map e mappa 2.5D esterna a Nav2; le scale sono un'azione
   `ClimbStairs`.** Nav2 non ha un layer di elevazione [V] e gli appoggi cadono nella zona cieca
   della camera. [02-percezione.md](02-percezione.md),
   [03-terreno-navigazione.md](03-terreno-navigazione.md)

Già decise, senza alternative aperte: BehaviorTree.CPP 4.11 con regole locali e consigliere
opzionale ([05-decisione.md](05-decisione.md)); URDF da xacro più parametri misurati come sorgente,
mesh OBJ e STL ([06-formati-conversione.md](06-formati-conversione.md)); Foxglove subito, nessuna
dashboard in Rust da zero ([07-dashboard-rust.md](07-dashboard-rust.md)).

## I cinque rischi principali

1. **La coppia non basta.** Verifica: pesare il robot; braccio di 10 cm su un HXT12K a 5 V veri.
   Se `massa x 0,5 x 10 cm` supera il 60 % dello stallo misurato, la scala passa per la
   sostituzione dei servo [S].
2. **Nessun feedback dai servo.** Il sim-to-real con servo PWM chiusi non ha precedenti sui
   framework attuali [V]. Verifica: banco di identificazione, poi policy cieca sul robot sospeso.
3. **Il Pi 4 non regge tutto.** Mappa locale, odometria, Nav2 e policy insieme non sono misurati.
   Verifica: FastDEM sotto il 50 % di un core a 10 Hz, controller Nav2 sotto il 60 %.
4. **L'odometria visuale non regge il passo a scatti.** Nessun lavoro copre un esapode senza
   propriocezione. Verifica: quattro bag di riferimento (fermo, marcia sul posto, 2 m, anello).
5. **`rmw_zenoh` con immagini su Wi-Fi non ha misure indipendenti**, e su Jazzy 0.2.13 il router
   può bloccarsi (#1126) [V]. Verifica: quattro ore di flusso, poi `netem` con perdita del 2 %.

## Conflitti e incoerenze

Tra i documenti, non risolti dalla ricerca:

- **Distro.** Robot, Nav2 1.3.14, `grid_map`, `elevation_mapping_cupy` su Jazzy; Isaac ROS 5.x solo
  su Lyrical. Il Jetson Orin Nano Super è proposto come acquisto in 01, ma il suo valore su Jazzy,
  senza Isaac ROS, non è verificato.
- **Inclinazione della camera.** 02: 30-45° in basso; 03: 20-30°, compromesso 15-20°; 04: circa
  30° (Berkeley). SLAM e riconoscimento delle scale la vogliono orizzontale. Nessun valore è
  misurato.
- **Min-Z della D455.** 350 mm a 848x480 dal datasheet (02) [V]; le note della locomozione usavano
  0,4-0,5 m [R]. Vale il datasheet. In 02 due righe della tabella geometrica non tornano con la
  formula che le accompagna.
- **Cosa regge il Pi 4.** 03 mette a bordo mappa di elevazione, Nav2 e posa a 15 Hz; 01 dice che
  SLAM e mappa insieme non ci stanno. Regge solo se a bordo resta la sola odometria. Lo student a
  griglia di altezze di 04 dipende da questo, e vuole la mappa a 10 Hz o più contro i 5-10 di 03.
- **Rete caduta.** 05, regola 9, chiude con "altrimenti `sit`"; 01 vieta di togliere il PWM sulle
  scale: su una rampa va letto come `hold`. Le soglie differiscono: 1 s in 01, 2 s in 05.
- **Berkeley.** Depth 320x240 e robot alto 37 cm secondo il paper riletto [V]; 32x24 secondo la
  tesi, 15 cm secondo il rapporto 2023. 04 segue il paper; che 32x24 sia lo stesso segnale ridotto
  non è verificato.
- **Quantizzazione.** 0,52° per passo assume 180° di corsa; `doc/servos.md` riporta una fonte con
  90° su 1100-1900 µs [R].
- **Qt.** Una dashboard Qt 6 che riusi `rviz_rendering` chiede Lyrical; su Jazzy è Qt 5.
- **Mesh.** OBJ per il visuale e STL per le collisioni ovunque: MuJoCo non legge DAE. Foxglove
  preferirebbe GLB.
- **`zstd_image_transport` su Jazzy.** Presente a 4.0.7 per 01 [V], assente dal rosdistro per 03
  [V]. Non pesa: la scelta è RVL.
- **Isaac ROS 4.x su Jazzy.** Verificato per la 4.0 in 03, "non verificato" in 01.
- **Isaac Lab e RTX.** La tabella "chi legge cosa" di 06 lo accomuna a Isaac Sim con "GPU RTX"; per
  01 e 04 Isaac Lab 3.1 gira senza RTX, su Newton.
- **Nomi dei topic.** I benchmark di 03 usano `/camera/camera/...`; il repository usa `/d455/...`
  (verificato in 07).
- **Parametri chiesti da 03 a 04.** Velocità di crociera e ingombro dei piedi non sono dichiarati
  in 04, che dà solo soglie di fase.

## Domande ancora aperte

**Dati del proprietario**, in ordine di peso sulla fattibilità (elenco in `TODO.md`):

1. Massa in ordine di marcia: sposta il verdetto da "gradino basso" a "nemmeno il piano".
2. Alzata e pedata dei gradini, con le dimensioni del corpo: oltre 14 cm servono zampe nuove.
3. Se i servo si possono sostituire, e con che spesa.
4. Altezza e inclinazione di montaggio della camera (non in `TODO.md`).
5. Batteria e alimentatore; GPU remota e sistema dell'host; tipo di Wi-Fi; quale LattePanda, se
   già posseduto; cloud a pagamento; distro.
6. Chiesti dai documenti e non ancora in `TODO.md`: uso commerciale concreto o ipotetico; browser
   e tablet come requisito; dove vive la geometria vera (`.blend`, Maya, CAD); un PC x86 per
   provare l'IMU.

**Domande del brief dichiarate irrisolte:**

- `rmw_zenoh` contro DDS con immagini su Wi-Fi: nessuna fonte (01, A4).
- Carico reale di driver, odometria e mappa su queste schede: nessuna misura pubblicata (01, A1).
- Robustezza di una VIO alle vibrazioni di un esapode: nessun benchmark; causa del difetto dell'IMU
  ignota (02, B1-B3).
- Requisiti dei servo e soglie del percorso: dipendono dalle misure di banco; fascia di GPU e VRAM
  non pubblicate; frequenza di controllo di Berkeley non dichiarata (04, D1-D3, D6, D8).
- Latenza di Jev dall'Italia e limiti di utilizzo: serve un account; accuratezza dei decision
  model aperti solo autodichiarata (05, E1-E2).
- Giunti UsdPhysics da Houdini; MJCF e SDF tra loro (06, F2-F3).
- Prestazioni misurate delle dashboard: nessun benchmark indipendente (07).

## Indice dei documenti

- [01-architettura-calcolo.md](01-architettura-calcolo.md): computer di bordo, microcontrollore,
  rete caduta, middleware e codec, container GPU, distro.
- [02-percezione.md](02-percezione.md): odometria, IMU, calibrazione, punti ciechi.
- [03-terreno-navigazione.md](03-terreno-navigazione.md): mappa di elevazione, Nav2, più piani,
  rilevamento delle scale, esplorazione.
- [04-locomozione.md](04-locomozione.md): stato dell'arte, conti di coppia e geometria, servo,
  addestramento, deploy, percorso per fasi.
- [05-decisione.md](05-decisione.md): Jev, behavior tree, schema dello stato, regole di ripiego.
- [06-formati-conversione.md](06-formati-conversione.md): sorgente unica, matrice di conversione,
  stato dell'URDF, ritorno dei dati in Maya e Houdini.
- [07-dashboard-rust.md](07-dashboard-rust.md): sei opzioni a confronto, Rust sì o no.
- [08-roadmap.md](08-roadmap.md): fasi, criteri misurabili, cancello sui servo, sforzo.
- [09-splat-voxel-pathfinding.md](09-splat-voxel-pathfinding.md): splat dalla D455, voxel, mesh,
  percorsi e comandi dal client (28 dicembre 2026, con gli allegati da 09a a 09f).
- [fonti.md](fonti.md): tutte le fonti dei documenti 01-07 in un'unica tabella.
- [scratch/](scratch/README.md): le due misure eseguite, gli script, le note grezze per area.
