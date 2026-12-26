# Decisioni trasversali e conflitti (coordinatore, 25/12/2026)

Scritto dopo aver letto i riassunti delle dieci note. Vale per tutti i documenti finali: nessun
documento deve contraddire queste scelte; se le tue note lo fanno, segnala il conflitto nel tuo
documento, nella sezione dei rischi, invece di nasconderlo.

## Stato dei dati del proprietario

Nessuna risposta ancora. Mancano: massa e dimensioni; alzata e pedata dei gradini; disponibilità a
sostituire i servo; batteria; quale LattePanda; GPU remota e sistema dell'host; tipo di Wi-Fi; cloud a
pagamento; distro preferita. Le domande sono in `TODO.md`. Ogni conclusione che ne dipende va data
**per casi**, e ogni documento elenca in fondo quali di questi dati gli servono.

## Scelte comuni

1. **Distro**: ROS 2 **Jazzy** su robot e container remoto, stessa versione di `rmw_zenoh`. Lyrical
   Luth (LTS, maggio 2026, Ubuntu 26.04) è la prossima tappa: una build di prova, non una migrazione
   ora. Kilted è EOL. **Conflitto aperto**: Isaac ROS 5.x supporta solo Lyrical, mentre robot,
   Nav2 1.3.14, grid_map ed `elevation_mapping_cupy` 2.2.0 sono su Jazzy. Scelta: Isaac ROS (nvblox,
   cuVSLAM) resta fuori dal percorso principale, solo riserva.
2. **Middleware**: `rmw_zenoh_cpp`, router sul robot, host remoto come client TCP unicast.
   Depth sempre lossless (`compressedDepth` rvl o png). Nessun benchmark indipendente con immagini su
   Wi-Fi è stato trovato: va misurato.
3. **Computer di bordo**: il Pi 4 regge camera, andatura, servo, inferenza della policy e detection;
   non SLAM più mappa di elevazione insieme. LattePanda Alpha e Delta non vanno comprati (classe
   Pi 5, prezzi alti, Alpha m3 ritirato): solo se già posseduti. Se si compra: mini PC N100/N150
   oppure Jetson Orin Nano Super. L'IMU della D455 sul Pi è dichiarata non supportata da RealSense:
   serve un **IMU esterno** rigido col corpo, comunque richiesto dalla locomozione.
4. **Basso livello**: un microcontrollore per watchdog, sei contatti ai piedi, corrente, IMU;
   protocollo seriale proprio, micro-ROS come riserva. Lo strato servo va riscritto: 18 giunti a
   50 Hz, una transazione I2C per scheda.
5. **Sicurezza**: a bordo restano policy/andatura a 50 Hz, stima di posa, behavior tree, guardie,
   `MotionGate`. Dal remoto arrivano piani con scadenza, mai setpoint in streaming. Sulle scale non
   si toglie mai il PWM.
6. **Percezione**: base = odometria visuale RTAB-Map (RGB-D), VIO (OpenVINS GPL-3.0, OKVIS2 BSD) da
   provare su registrazioni. Min-Z della D455: 350 mm a 848x480. Gli appoggi cadono nella zona cieca:
   serve una mappa di elevazione robot-centrica con memoria.
   **Conflitto aperto**: la mappa di elevazione e la discesa vogliono la camera inclinata in basso
   (30-45°), SLAM e riconoscimento delle scale la vogliono più orizzontale.
7. **Terreno e navigazione**: mappa 2.5D esterna a Nav2 convertita in costmap con un ponte da
   scrivere; su CPU FastDEM con depth decimata, su GPU remota `elevation_mapping_cupy`; Nav2 con
   `SmacPlanner2D` + MPPI Omni; `nav2_route` per i piani; scale come azione `ClimbStairs` separata.
8. **Locomozione**: tenere `hexapod_gait` come controllore classico (nessuno mantenuto esiste su
   ROS 2). RL con **mjlab + RSL-RL**, riserva Isaac Lab 3.1 con Newton; deploy ONNX Runtime su CPU a
   50 Hz. **Fatto dominante**: con HXT12K e queste zampe una scala domestica è quasi certamente fuori
   portata; il riferimento di Berkeley usa servo da 20 kg·cm e scale con alzata 9-14 cm.
9. **Decisione**: BehaviorTree.CPP 4.11 con regole deterministiche locali; consigliere appreso
   opzionale dietro un'interfaccia `mission/advise` (prima locale, Jev solo se il cloud è accettato).
10. **Formati**: sorgente unica = **URDF da xacro** + file di parametri misurati; MJCF, USD, SDF
    derivati. Il MJCF per mjlab si ottiene dal compilatore di MuJoCo. Mesh: **OBJ per il visuale e
    STL per le collisioni** — MuJoCo non legge DAE, e Foxglove serve obj e stl, quindi questa scelta
    vale anche per la dashboard (le note della dashboard dicono "DAE o glTF": non è un conflitto,
    ma allinea il testo). L'URDF attuale non è caricabile in un simulatore senza pulizia.
11. **Dashboard**: Foxglove desktop + `foxglove_bridge` subito; riserva Lichtblick; Rust da zero no;
    se Rust, estendendo Rerun. Regola: nessuna logica nel client, tutto nasce da topic, registrazione
    in MCAP. Senza feedback dei servo si mostrano angoli comandati, non reali.

## Misure fatte dal coordinatore (dopo la ricerca, in serie)

Dettaglio e comandi in `docs/research/scratch/README.md`. Vanno citate come **misura nostra**.

- ONNX Runtime 1.32.0 sul Pi 4, stack acceso, un thread: MLP 256x3 mediana 0,41 ms, 99 % 1,29 ms;
  MLP 512x3 mediana 1,21 ms, 99 % 3,15 ms; CNN depth 58x87 mediana 2,66 ms, 99 % 4,76 ms. Massimi
  8-14 ms. Due thread peggiorano le code. Quindi 50 Hz sul Pi 4 è raggiungibile per l'inferenza.
- Stima dei gradini (aritmetica, non misura): alzata massima teorica a corpo orizzontale 139 mm;
  coppia statica al femore con metà del peso su una zampa e braccio 10 cm: 7,5 / 12,5 / 17,5 kg·cm a
  1,5 / 2,5 / 3,5 kg contro 9,4-13 kg·cm di stallo pubblicato. Il modello "un passo per pedata" è
  severo e non vale per le pedate lunghe.

## Regole di scrittura dei documenti finali

- Italiano, termini tecnici in inglese dove sono lo standard. Prosa chiara; tabelle solo per i
  confronti. Righe a capo entro 100 colonne. Niente righe con spazi finali; il file termina con una
  riga vuota sola.
- Lettore: TD/rigger esperto di Maya, Houdini, USD, C++/Qt, Python; non di robotica. Spiega in una
  riga i concetti di robotica al primo uso.
- Struttura obbligatoria, con questi titoli di secondo livello e in quest'ordine:
  `## Conclusione` (3-5 righe), `## Candidati considerati` (tabella: manutenzione, licenza,
  requisiti, maturità; gli scartati con il motivo in una riga), `## Analisi` (i 2-3 migliori,
  applicati a questo hardware), `## Raccomandazione` (e alternativa di riserva),
  `## Rischi e incognite` (con il modo di verificarle), `## Fonti`.
  Dentro le sezioni usa sottotitoli di terzo livello, uno per domanda del brief (per esempio
  `### A1. ...`), in modo che ogni domanda abbia una risposta trovabile, oppure sia dichiarata
  irrisolta con il motivo.
- Ogni affermazione di fatto porta **[V]** verificato sulla fonte primaria, **[R]** riportato da
  terzi, **[S]** stima. Spiega la legenda in una riga in testa. Mai una stima presentata come dato.
  Non alzare il livello di ciò che le note marcano [R] o [S].
- Non aggiungere fatti che non sono nelle note. Se una nota è incoerente o un dato importante manca,
  puoi fare poche verifiche mirate sulla fonte primaria (al più 8 chiamate), e lo dichiari.
- `## Fonti`: una tabella con esattamente queste colonne:
  `| URL | Consultata | Tipo | Cosa ne è stato ricavato |`. Una riga per URL, URL in chiaro.
  Solo le fonti davvero usate nel documento.
- Riferimenti ad altri documenti con link relativi (`04-locomozione.md`).
- Niente emoji, niente frasi promozionali, niente riassunto finale che ripete il documento.
- Non toccare altri file. Nessun commit.
