# Roadmap

Legenda: **[V]** verificato sulla fonte primaria, **[R]** riportato da terzi, **[S]** stima. Data:
25 dicembre 2026. Questo documento ordina nel tempo le raccomandazioni dei documenti da 01 a 07 e
non aggiunge fatti. Le soglie delle fasi vengono da [04-locomozione.md](04-locomozione.md), dove
sono già marcate come proposte [S]; quelle aggiunte qui sono segnalate una per una.

Su splat, voxel, percorsi e comandi dal client c'è una ricerca successiva, non incorporata qui:
[09-splat-voxel-pathfinding.md](09-splat-voxel-pathfinding.md).

## Conclusione

Cinque fasi, dal banco alla scala, più una ricostruzione se i servo cambiano. Le fasi 0-2 e parte
della 3 si fanno con gli HXT12K e servono in ogni scenario; la scala (fase 4) richiede quasi
certamente servo seriali con feedback [S]. La fase 0 è il collo di bottiglia: senza massa misurata,
strato servo a 50 Hz e IMU esterna nulla è verificabile. Per una persona sola: 21-35
settimane-persona fino al gradino singolo, 35-59 fino alla scala [S], proposte e non impegni.

## Fasi

Per ogni fase: obiettivo, lavori, hardware, criterio di completamento, sforzo, lavoro in parallelo.
"Simulazione" indica i cinque passi di addestramento di 04 (D8), che procedono senza toccare il
robot. I benchmark citati con una sigla (B1-B5 di 03, benchmark 1-7 di 02) hanno i comandi esatti
nel documento d'origine.

### Fase 0. Misure e fondamenta

**Obiettivo.** Conoscere il robot e avere 18 giunti comandati a 50 Hz, osservabili e registrati.

**Lavori.**

1. Misure da dieci minuti: massa in ordine di marcia; alzata e pedata della scala bersaglio;
   lunghezza, larghezza e altezza del corpo; altezza di montaggio della camera
   ([04](04-locomozione.md), [03](03-terreno-navigazione.md)).
2. Banco su un HXT12K: coppia e corrente di stallo (braccio di 10 cm, 5 V veri, peso al quale cede
   di 5°), corsa meccanica e campo d'impulso, etichetta del servo ([04](04-locomozione.md), D2).
3. Strato servo riscritto: 18 giunti a ogni ciclo, una transazione I2C per scheda. Il limite di
   30°/s va ripensato, non rimosso. Prima si controlla l'alimentatore: tutti i servo partono
   insieme ([01](01-architettura-calcolo.md), A2).
4. Watchdog esterno sul pin OE dei PCA9685, poi microcontrollore con protocollo seriale proprio
   (trama binaria con CRC) e IMU esterna rigida col corpo.
5. Nodo `gait/state` → cinematica inversa → `joint_command`; segni e zeri dei 18 giunti; tabella
   unica dei nomi, compresa la corrispondenza A/B/C ↔ front/mid/back, che oggi non è scritta da
   nessuna parte ([06](06-formati-conversione.md), F5).
6. Pulizia dell'URDF: via i sette giunti `floating`, limiti e velocità reali, `hexy.urdf.xacro` più
   `hexy_params.yaml`, mesh in OBJ e STL, MJCF dal compilatore di MuJoCo, test di cinematica
   diretta tra formati.
7. Foxglove con `foxglove_bridge`, `joint_states` con tutti e 18 i giunti e i nomi dell'URDF,
   registrazione `ros2 bag record -s mcap`, layout tenuti nel repository
   ([07](07-dashboard-rust.md)).
8. librealsense 2.59.2 e realsense-ros 4.59.2, poi di nuovo i 22 avvii per l'IMU della D455
   ([02](02-percezione.md), B3).

**Hardware e acquisti.** Bilancia da cucina, amperometro o INA226, alimentatore noto, un HXT12K di
scorta, un microcontrollore, un'IMU (BNO085/086 o ICM-42688, 10-30 EUR [S]). Prezzo di
microcontrollore, servo di scorta e sensore di corrente: non rilevato nei documenti.

**Criterio di completamento.**

- Massa misurata; corsa e impulsi misurati; coppia e corrente di stallo di un servo misurate.
- Segni e zeri dei 18 giunti con errore sotto 2°.
- 18 servo aggiornati a 50 Hz, con il 99 % degli intervalli entro 25 ms.
- `gait/state` → IK → `joint_command` collegato.
- URDF con zero giunti `floating` e 18 giunti attuati, caricabile in MuJoCo e in pinocchio;
  posizione dei sei piedi uguale tra URDF e MJCF entro 1e-6 m su pose casuali [S, da 06].
- Una bag MCAP di 10 minuti con camera, `joint_states` a 50 Hz e `/tf`, riaperta in Foxglove con
  il modello animato (scenario di 07).
- Proposta [S]: watchdog provato staccando il battito, con il robot che tiene la posa entro i
  300 ms già usati da `MotionHold`.

**Sforzo.** 5-8 settimane-persona [S].

**In parallelo.** Le misure, l'URDF e la dashboard non dipendono dallo strato servo. Simulazione,
passo 1: il MJCF con le masse misurate.

### Fase 1. Piano

**Obiettivo.** Camminare davvero in piano, con una stima di posa e una rete misurata.

**Lavori.**

1. Andature wave e ripple portate ai servo, rallentate: al 100 % il rig chiede fino a 750-960°/s,
   il servo ne dà 300-353 a vuoto [R]. Compensazione di assetto con l'IMU.
2. Bag di riferimento nei quattro scenari di 02 (fermo, marcia sul posto, 2 m in linea retta,
   anello), con l'emettitore acceso e spento. Costo dell'odometria RTAB-Map sul Pi 4 (benchmark 2).
3. `robot_localization` che fonde odometria visuale, IMU del corpo e velocità dagli angoli
   comandati; esposizione manuale corta; estrinseci camera-corpo con la procedura a quattro passi.
4. Inclinazione della camera: la stessa bag a due inclinazioni, confrontando tenuta dell'odometria
   e zona cieca (benchmark 7 di 02, B5 di 03). Chiude un conflitto aperto.
5. Rete: `rmw_zenoh_cpp` con il router sul robot, container `hexy-perception` sull'host, prove di
   latenza e perdita con immagini ([01](01-architettura-calcolo.md), tabella delle incognite).
6. Simulazione, passi 1-2: andature di `hexapod_gait` riprodotte in MuJoCo su CPU; banco di
   identificazione di un HXT12K (1-2 giorni [S, da 04]).

**Hardware e acquisti.** IMU esterna già montata in fase 0. Per l'identificazione: un encoder
magnetico tipo AS5600 (prezzo non rilevato). Per l'addestramento: una GPU NVIDIA Turing o
successiva sull'host; senza, Colab o Genesis, non provati.

**Criterio di completamento.**

- 10 m in linea retta, 10 prove su 10 senza cadute; wave e ripple a 5 cm/s o più.
- Deriva laterale sotto il 10 % del percorso senza correzione; rollio e beccheggio RMS sotto 3°.
- Dopo 10 minuti nessun servo oltre 60 °C sulla cassa; picco di corrente sotto il 70 %
  dell'alimentatore.
- Posa in `odom` a 15 Hz o più, stimata a bordo (requisito di 03).
- Proposta [S]: fermo e in marcia sul posto, spostamento stimato sotto 2 cm in 60 s; sui 2 m,
  errore finale sotto 10 cm contro il metro.
- Rete: quattro ore di flusso senza che la frequenza vada a zero (#1126); 95° percentile della
  latenza andata e ritorno sotto 250 ms (B3 di 03).
- Simulazione: il modello del servo riproduce gradino e pendolo.

**Sforzo.** 4-7 settimane-persona [S].

**In parallelo.** Percezione su bag, rete e simulazione sono tre filoni indipendenti dal lavoro
sull'andatura, una volta registrate le bag.

### Fase 2. Terreno irregolare e navigazione in piano

**Obiettivo.** Adattarsi al terreno e andare da un punto all'altro da solo, su un piano.

**Lavori.**

1. Sei contatti ai piedi e, meglio, la corrente per zampa, letti dal microcontrollore. Discesa del
   piede fino al contatto e stima del piano di cammino, riprendendo le idee di OpenSHC.
2. Mappa di elevazione locale: FastDEM compilato su Jazzy (B1), poi il carico sul Pi 4 con depth
   decimata (B2). Riserva: mappa propria su `grid_map_core`.
3. Percorribilità geometrica e ponte verso la costmap; Nav2 con `SmacPlanner2D`, MPPI `Omni`
   ridotto o DWB, `Rotation Shim` (B4).
4. Pacchetto `hexapod_mission`: behavior tree con le sole regole locali, guardie, `hold`, `sit`,
   `go_to`, `explore`; registro delle decisioni in MCAP ([05](05-decisione.md)).
5. `explore_lite` con rotazione sul posto a ogni frontiera. `elevation_mapping_cupy` sul container
   remoto come confronto.
6. Simulazione, passi 3-4: policy cieca in piano, verificata in MuJoCo e poi sul robot sospeso;
   terreno ruvido e gradini bassi con il teacher.

**Punto di decisione sul computer di bordo.** Se B2 e B4 falliscono insieme all'odometria, il Pi 4
non regge l'architettura di 03. Uscite: mappa e Nav2 in remoto come tappa intermedia, oppure un
N100/N150 (Radxa X4 a 266 USD [R]) o un Jetson Orin Nano Super (249 USD [R]; valore su Jazzy non
verificato).

**Hardware e acquisti.** Sei interruttori o FSR (pochi euro [S]); sensori di corrente per zampa,
per esempio due INA3221 (prezzo non rilevato).

**Criterio di completamento.**

- Ostacoli sparsi alti 2, poi 3, poi 4 cm e rampa di 10°, poi 15°: 9 traversate su 10 di un
  percorso di 2 m per ogni livello.
- Contatto rilevato nel 95 % dei passi entro 60 ms; falsi contatti sotto il 2 %; rollio e
  beccheggio RMS sotto 5°.
- FastDEM sotto il 50 % di un core a 10 Hz; controller di Nav2 sotto il 60 % di un core senza
  superare il periodo di controllo.
- Behavior tree a 10 Hz per 10 minuti insieme al resto dello stack (incognita di 05).
- Proposta [S]: una scatola alta 5 cm ricostruita nella mappa con errore sotto 1 cm a 0,5 m;
  `go_to` a 3 m con un ostacolo, 9 volte su 10.

**Sforzo.** 6-10 settimane-persona [S].

**In parallelo.** Contatti e andatura adattiva; mappa e Nav2 su bag e con `nav2_loopback_sim`;
behavior tree con `with_servos:=false`; simulazione. Quattro filoni che si incontrano solo alla
prova finale.

### Fase 3. Gradino singolo

**Obiettivo.** Salire e scendere un gradino, alzandolo finché i servo reggono.

**Lavori.**

1. Arresto su sovracorrente: oggi non esiste, ed è il prerequisito di ogni prova su gradino.
2. Manovra del gradino: prima a tatto con il controllore classico, poi con la policy. Dalla fase 3
   in su una policy addestrata è l'unica via dimostrata su un robot di questa taglia.
3. Rilevatore di scale proprio (RANSAC di piani, modello "almeno N gradini"), provato con B5.
4. Per la discesa: un ToF multizona VL53L8CX rivolto in basso sul fronte.
5. Simulazione, passo 5: student su griglia di altezze di 1,6 x 1,0 m a 5 cm; deploy ONNX Runtime
   a 50 Hz su un thread, attraverso `MotionGate`.

**Hardware e acquisti.** Corrente per zampa obbligatoria. VL53L8CX: 10-25 EUR [S]. Riserva: una
D405 (259 USD al lancio [R]). Un gradino di prova regolabile e un cavo di sicurezza.

**Criterio di completamento.**

- Altezze 3, 6, 9, 12 cm in sequenza; 9 su 10 in salita e in discesa prima di alzare.
- Nessuna zampa oltre il 70 % della corrente di stallo per più di 1 s; nessun arresto per
  sovracorrente.
- Rilevatore: errore sotto 1 cm sull'alzata; scala confermata con almeno tre gradini coerenti
  entro il 15 %.
- Policy: 99 % delle inferenze dell'MLP sotto 2 ms sul Pi 4 con lo stack acceso (criterio di 04;
  l'MLP da 256 lo passa già, misura nostra).

La fase si chiude all'altezza che i servo reggono: può essere 3 cm.

**Sforzo.** 6-10 settimane-persona [S].

**In parallelo.** Rilevatore di scale su bag; addestramento; elettronica della corrente.

### Cancello decisionale sui servo

**Regola** (04, D8): `massa x 0,5 x 10 cm` diviso lo stallo misurato. Sotto il 60 % si prosegue con
gli HXT12K; sopra, la fase 3 si ferma all'altezza che i servo reggono e la fase 4 richiede la
sostituzione. La soglia è una proposta [S].

**Quando si legge.** Una prima volta alla fine della fase 0, con massa e stallo misurati; in via
definitiva alla fine della fase 3, con le correnti vere.

**Cosa dicono i dati pubblicati** [S]: a 2,5 e a 3,5 kg il cancello si chiude con entrambe le cifre
di stallo; a 1,5 kg si chiude con 9,4 kg·cm (80 %) e resta aperto di poco con 13,0 (58 %). Con gli
HXT12K la massa massima per quella posa è 1,13-1,56 kg.

**Fin dove si arriva con gli HXT12K.** Fasi 0, 1 e 2 per intero. Fase 3 fino a un gradino basso
nel caso più favorevole. Fase 4 no, in nessun caso plausibile.

**Da quale fase servono servo seriali con feedback.** Dalla fase 4, salvo massa sotto 1,5 kg.
Conseguenze:

- alimentazione da 5 V a 12 V (LiPo 3S), con regolatore nuovo;
- le due PCA9685 escono dal progetto: nodo servo e strato a 50 Hz si riscrivono per il bus
  seriale;
- nessun sostituto ha l'ingombro dell'HXT12K: staffe e segmenti delle zampe si ridisegnano;
- URDF, MJCF, rig Maya e tabella dei nomi si rifanno; la massa cambia e il conto si ripete;
- prima di comprarne diciotto, tre servo al banco: la lettura di 18 ST3215 a 50 Hz è solo [R].

Se anche l'alzata misurata supera 14 cm, la scala di casa chiede zampe più lunghe (femore più
tibia di almeno 250 mm [S]): è riprogettazione meccanica, non software.

Proposta [S]: se alla fine della fase 0 il cancello è chiuso con margine e la sostituzione è
accettata, conviene anticipare la ricostruzione a dopo la fase 1, per non tarare le fasi 2 e 3 su
due hardware.

### Fase R. Ricostruzione con servo seriali (solo ramo "servo sostituiti")

**Obiettivo.** Lo stesso robot, con feedback, di nuovo ai criteri delle fasi 0 e 1.

**Lavori.** Tre servo al banco con lettura a 50 Hz; staffe e segmenti; alimentazione a 12 V; nodo
servo sul bus seriale, sempre dietro `MotionGate` e `MotionHold`; `hexy_params.yaml` e derivati;
modello del servo in simulazione (gli STS3215 sono già identificati in BAM [V]); `joint_states`
finalmente misurati, e non più comandati, in dashboard e in Maya.

**Hardware e acquisti.** 18 ST3215 a 12 V: 16,99-21,99 USD l'uno [V], 300-400 USD in tutto [S].
Batteria 3S, regolatori, scheda di interfaccia per il bus, staffe: prezzo non rilevato.

**Criterio di completamento.** I criteri delle fasi 0 e 1, rimisurati; 18 posizioni lette a 50 Hz;
il cancello ricalcolato con la massa nuova sotto il 60 %.

**Sforzo.** 6-10 settimane-persona [S].

### Fase 4. Scala

**Obiettivo.** Più gradini di fila, in salita e in discesa, come azione di missione.

**Lavori.**

1. Azione `ClimbStairs` e `descend_stairs`, interrompibili al gradino, separate da `cmd_vel`.
2. Grafo `nav2_route` scritto a mano dopo una mappatura telecomandata; cambio mappa con `LoadMap`;
   StrataSLAM solo provato su una registrazione.
3. Nel behavior tree: `climb_stairs` ammissibile solo con `within_limits`, IMU, depth e servo
   sani; probabilità 0,9 o più e, in una prima fase, conferma umana.
4. Stati di rete di 01 applicati alla scala: mai togliere il PWM; a rete persa completare il
   gradino e tenere la posa.
5. Se la scala va salita senza rete, un computer di bordo più capace (vedi fase 2).

**Hardware e acquisti.** Servo da 20-30 kg·cm con feedback, salvo massa sotto 1,5 kg; stima di posa
e mappa di elevazione funzionanti; cavo di sicurezza, sempre.

**Criterio di completamento.**

- Prima 3 gradini, poi una rampa di 7 o più, con alzata pari a quella superata in fase 3 e pedata
  di 28 cm o più.
- 8 prove su 10 senza intervento; zero cadute all'indietro; discesa provata a parte.
- Primo traguardo realistico: alzata di 12-14 cm, la sola fascia dimostrata [V, Berkeley].

**Sforzo.** 8-14 settimane-persona [S].

**In parallelo.** Navigazione su più piani e azione di salita si sviluppano separate finché la
salita non è ripetibile.

## Dipendenze tra fasi

```mermaid
flowchart TD
    F0["Fase 0<br/>misure e fondamenta"]
    F1["Fase 1<br/>piano"]
    F2["Fase 2<br/>irregolare e navigazione"]
    F3["Fase 3<br/>gradino singolo"]
    G{"Cancello servo<br/>coppia di salita<br/>oltre il 60 % dello stallo?"}
    FR["Fase R<br/>servo seriali, 12 V,<br/>zampe, URDF e rig"]
    F4["Fase 4<br/>scala"]
    STOP["Fine con gli HXT12K:<br/>piano, asperità, gradino basso"]
    SIM["Simulazione<br/>MJCF, identificazione,<br/>policy cieca, teacher, student"]
    F0 --> F1 --> F2 --> F3 --> G
    F0 -.->|"prima lettura del cancello"| G
    G -->|"no"| F4
    G -->|"sì, sostituzione accettata"| FR --> F4
    G -->|"sì, sostituzione rifiutata"| STOP
    F0 -->|"masse misurate, URDF pulito"| SIM
    SIM -->|"policy cieca"| F2
    SIM -->|"student percettivo"| F3
```

La catena sul robot è strettamente sequenziale: ogni fase usa l'hardware montato nella precedente.
La simulazione è l'unico filone lungo che parte dalla fase 0 e non blocca nulla fino alla fase 3,
dove la policy diventa necessaria.

## Sforzo complessivo

Stime per **una persona sola** a tempo pieno, tutte [S] e tutte proposte di questo documento. I
sette documenti stimano solo tre voci: la dashboard con uno strumento esistente (0,5-1 settimana
il prototipo, 2-6 la versione completa), l'identificazione di un servo (1-2 giorni) e la messa in
opera di `elevation_mapping_cupy` (mezza giornata). Il resto è valutazione per analogia, da
rivedere alla fine della fase 0. I costi sono quelli presenti nei documenti.

| Fase | Sforzo [S] | Materiali, dai documenti |
|---|---|---|
| 0. Misure e fondamenta | 5-8 | IMU 10-30 EUR [S]; microcontrollore, servo di scorta, sensore di corrente: non rilevato |
| 1. Piano | 4-7 | encoder per il banco: non rilevato; GPU dell'host: già posseduta o non rilevato |
| 2. Irregolare e navigazione | 6-10 | contatti: pochi euro [S]; INA3221: non rilevato; eventuale computer di bordo 249-266 USD [R] |
| 3. Gradino singolo | 6-10 | VL53L8CX 10-25 EUR [S]; riserva D405 259 USD [R] |
| R. Ricostruzione | 6-10 | 18 servo 300-400 USD [S]; batteria 3S, regolatori, staffe: non rilevato |
| 4. Scala | 8-14 | nessun acquisto nuovo rilevato |

| Ramo | Fasi | Sforzo totale [S] | Materiali rilevati |
|---|---|---|---|
| Servo attuali | 0, 1, 2, 3 | 21-35 settimane-persona | 20-55 EUR più le voci non rilevate |
| Servo sostituiti | 0, 1, 2, 3, R, 4 | 35-59 settimane-persona | come sopra, più 300-400 USD di servo e le voci non rilevate |

Il ramo "servo attuali" finisce al gradino che gli HXT12K reggono, non alla scala. Con il computer
di bordo nuovo entrambi i rami salgono di 249-266 USD [R]. Software e servizi raccomandati sono
gratuiti; restano fuori i costi opzionali: Foxglove Pro a 20 USD al mese, Groot2 PRO a 590 EUR
l'anno, Jev a 0,2-0,8 USD per ora di funzionamento [S].

## Cosa non fare ora

- **Dashboard in Rust da zero**: 30-45 settimane [S] tolte al robot, senza una prestazione
  dimostrata migliore.
- **Comprare un LattePanda**: classe Pi 5, prezzo alto, nessuna GPU utile.
- **Migrare a Lyrical**: solo una build di prova a tempo limitato; nessuno ha provato il workspace
  su Ubuntu 26.04.
- **Isaac ROS (nvblox, cuVSLAM) e Isaac Sim**: chiedono Lyrical o una RTX da 16 GB; restano
  riserva.
- **Kernel real-time, secondo computer, micro-ROS, `ros2_control`**: il collo di bottiglia è lo
  strato servo, non il jitter.
- **Portare OpenSHC a ROS 2**: settimane di lavoro per funzioni che senza feedback non si usano.
- **Comprare 18 servo seriali prima di averne provati tre**, o aprire 18 servo per il
  potenziometro prima di averlo provato su uno.
- **Navigazione su più piani, StrataSLAM, esplorazione delle scale** prima che un gradino si salga.
- **VLM/VLA di navigazione e agenti LLM nel ciclo di controllo**: dimostrazioni di ricerca.
- **Jev o un modello appreso come decisore**: prima le regole locali, poi la modalità ombra.
- **USD come sorgente, o un esportatore Maya→URDF**: USD→URDF è la conversione più debole;
  rivalutare tra 12-18 mesi [S].
- **Actuator network** per modellare i servo: chiede dati che il robot non dà, e ha fallito sulle
  scale [V].
- **Depth dentro H.264/H.265**: i bordi sbavati diventano superfici finte nella mappa.
- **LiDAR 3D** prima di aver pesato il robot.
- **L'IMU della D455 sul Pi** per SLAM o equilibrio, finché i due difetti non spariscono.
- **Correggere `doc/simulation.md`** (collisioni) dentro un altro cambio: va in un cambio a parte.

## Rischi e incognite

- **Le stime di sforzo non hanno una base misurata.** Verifica: cronometrare la fase 0 e riscalare
  le altre.
- **Tutte le soglie sono proposte [S]**, comprese la regola del 60 % e quella di "un terzo dello
  stallo". Verifica: rivederle alla fine della fase 0, con massa e stallo veri.
- **La fase 0 può chiudere il progetto delle scale in dieci minuti.** Una massa di 2,5 kg o
  un'alzata oltre 14 cm bastano. Meglio saperlo prima di ogni acquisto.
- **Corsa dei servo forse di 90° e non di 180°** [R]: cambia cinematica, quantizzazione e conto
  geometrico. Verifica: misura 4 di 04.
- **Il Pi 4 può non reggere la fase 2.** Verifica: B2 e B4 di 03, con l'odometria accesa.
- **La policy percettiva può restare senza ingresso**: lo student a griglia di altezze vuole mappa
  e odometria a bordo. Verifica: FastDEM insieme alla policy; altrimenti depth grezza.
- **Il sim-to-real con servo PWM senza feedback è lavoro originale.** Verifica: il passo 2 della
  simulazione (gradino e pendolo riprodotti) prima di addestrare qualunque cosa.
- **Tempo di tenuta su un gradino non stimabile**: la corrente di stallo è ignota. Verifica:
  banco della fase 0, poi temperatura della cassa in posa caricata.
- **Il ramo "servo sostituiti" rifà parte del lavoro**: andatura, identificazione, URDF e rig.
  La fase R lo conta una volta; anticiparla lo riduce.
- **Dati del proprietario mancanti**: massa, gradini, servo, batteria, GPU, Wi-Fi. Finché mancano,
  fasi 3, R e 4 restano per casi.
- **Una persona sola.** Dashboard, formati e decisione sono i filoni da tenere al minimo fino
  alla fase 2: Foxglove senza codice proprio, URDF pulito con il solo MJCF, regole locali senza
  modello.
