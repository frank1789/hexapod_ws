# A1 — Computer di bordo, ripartizione del calcolo, sicurezza quando la rete cade

Note di ricerca, area A parte 1. Consultazione delle fonti: **25 dicembre 2026**.
Marcatura: **[V]** verificato oggi sulla fonte primaria, **[R]** riportato da terzi o letto solo in
un riassunto di ricerca, **[S]** stima mia. Middleware, codec, container GPU e scelta della distro
ROS 2 sono di un altro ricercatore e qui non sono approfonditi.

Avvertenza sul metodo: ho superato di poco le 40 chiamate previste. Diverse voci restano [R] o
non verificate e sono elencate in fondo a ogni sezione; non le ho promosse a [V].

---

## A1. Quale computer di bordo

### Conclusione provvisoria

- **Nessuna misura pubblicata** di "driver RealSense + VIO + mappa di elevazione" su Cortex-A72,
  Gemini Lake, Jasper Lake o Amber Lake Y è stata trovata. Le conclusioni sotto poggiano su
  benchmark sintetici, su misure di VIO su Pi 4 con dataset (non con una RealSense) e sulle misure
  già fatte su questo Pi. La domanda si chiude solo con i benchmark proposti in fondo.
- **Pi 4**: regge camera a 30 Hz, andatura, servo e una detection a 5 Hz. Non regge SLAM + mappa
  di elevazione a bordo [S, coerente con `doc/vision.md`]. L'IMU della D455 resta il problema
  aperto, e Ubuntu sul Pi non lo risolve da solo [V, issue 14712].
- **LattePanda Alpha / Delta**: prestazioni da 2,6x (single-thread) a 3-4,7x (multi-thread) il
  Pi 4 su PassMark, cioè classe Pi 5. **Non vale la pena comprarli nel 2026**: l'Alpha m3 risulta
  ritirato dai rivenditori [R], il sostituto i5-8200Y costa 305 USD [V] ed è più lento dell'm3 su
  PassMark [V], il 3 Delta costa 369 USD [V]. **Se il proprietario ne possiede già uno**, il
  guadagno reale è x86: pacchetti librealsense ufficiali, OpenVINO, kernel generico Ubuntu.
- **Se si compra**: a parità di spesa (250-390 USD con i prezzi gonfiati dalla memoria nel 2026) i
  candidati sono un N100/N150 oppure un **Jetson Orin Nano Super** (249 USD [R]), che è l'unico a
  cambiare la risposta: porta a bordo una GPU CUDA e toglie la dipendenza dalla rete per la mappa
  di elevazione. Va confermato con il ricercatore che copre distro e container GPU.

### Candidati

Benchmark: **PassMark CPU Mark**, sintetico e indipendente, letto oggi su cpubenchmark.net. Non è
una misura del carico robotico. I punteggi Geekbench 6 trovati erano incoerenti tra le fonti
(N4100: 816 contro 1034 multi-core) o assenti (BCM2711, m3-8100Y): **non li riporto**.

| Scheda | CPU | PassMark single / multi | Stato e prezzo | Alimentazione | Esito |
|---|---|---|---|---|---|
| **Raspberry Pi 4 8 GB** | BCM2711, 4x Cortex-A72 1,8 GHz | 607 / 852 [V, 7 campioni] | in produzione almeno fino a gennaio 2034 [V]; 115 o 165 USD, fonti discordi [R] | 5 V, minimo 3 A [V] | **già a bordo**: resta come controllo |
| **LattePanda Alpha (m3-8100Y)** | 2c/4t, 5 W | 1596 / 2750 [V, 371 campioni] | ritirato da un rivenditore [R]; nessun avviso EOL ufficiale trovato | PD 15 V/3 A, oppure 11-15 V DC, oppure LiPo 2S 7,4-8,2 V [V] | usare **solo se già posseduto** |
| LattePanda Alpha (m3-7Y30) | 2c/4t, 4,5 W | 1349 / 2481 [V] | prima serie, fuori catalogo [S] | come sopra [S] | come sopra |
| LattePanda 2 Alpha (i5-8200Y) | 2c/4t, 5 W | 1309 / 2224 [V, 80 campioni] | in vendita, 305 USD [V] | come sopra [V] | scartato: costa di più e rende meno di un N100 |
| **LattePanda Delta v1 (N4100)** | 4c/4t, 6 W | 1002 / 2456 [V] | pagina di documentazione rimossa (404) [V]; stato non confermato | non verificato | usare **solo se già posseduto** |
| **LattePanda 3 Delta (N5105)** | 4c/4t, 10 W | 1490 / 3982 [V] | in vendita, 369 USD [V] | 12 V DC (PH2.0 4 pin) o PD 15 V [V] | scartato come acquisto: prezzo |
| Raspberry Pi 5 8/16 GB | BCM2712, 4x Cortex-A76 | 1464 / 3284 [R, snapshot discordi: anche 4389] | 16 GB a 385 USD dopo il rincaro di novembre [R] | 5 V 5 A | riserva economica se si resta su ARM; stesso rischio IMU |
| N100 / N150 (LattePanda Mu, Radxa X4, mini PC) | 4c/4t, 6 W | 1879 / 5304 [V, N100] | Radxa X4 a 266 USD [R]; Mu disponibile da Mouser [R] | 12 V tipico | **miglior x86 senza GPU** |
| LattePanda Sigma | Core i5 serie P | non cercato | non cercato | 12-20 V, decine di W [S] | scartato: consumo e peso eccessivi per un esapode a servo hobbistici [S] |
| **Jetson Orin Nano Super** | 6x Cortex-A78AE + GPU CUDA | non cercato | 249 USD [R] | 7-25 W [R] | **promosso**: unico con GPU a bordo |
| Orange Pi 5 (RK3588) | 4x A76 + 4x A55 | non cercato | non cercato | 5 V 4 A [S] | scartato: kernel del produttore, nessun vantaggio per RealSense [S] |

Altri dati verificati sui siti dei produttori:

- Pi 4: 2 porte USB 3.0 e 2 USB 2.0; 5 V via USB-C o header GPIO [V].
- Alpha: 8 GB LPDDR3, 3 USB 3.0 Type-A + 1 Type-C (PD, DP, USB 3.0), 115 x 78 x 14 mm,
  coprocessore "ATMEL 32U4" (Arduino Leonardo) [V]. All'avvio circa 10 W, a regime circa 5 W
  "con carico limitato"; alimentatore consigliato fino a 36 W [V]. Peso: **non pubblicato**.
- 3 Delta: 8 GB LPDDR4, 1 USB 3.2 gen 2 + 2 USB 3.2 gen 1 Type-A, 125 x 78 x 16 mm, coprocessore
  ATmega32U4-MU, sistemi compatibili "Windows 10, Windows 11, Ubuntu" senza versione [V]. Peso e
  consumo: **non pubblicati**.
- La pagina prodotto "LattePanda Alpha" oggi elenca **solo** i5-8210Y/8200Y [V]: la variante m3
  non compare più sul sito del produttore.

### Analisi dei tre richiesti

**Raspberry Pi 4 (quello a bordo).** Il nodo camera costa già 0,4-0,6 core e una detection a 5 Hz
altri 0,8 (`doc/vision.md`). Restano circa 2,5 core per andatura, IK, servo, bridge e tutto il
resto [S]. Misure di VIO su Pi 4 esistono, ma su dataset: HybVIO dichiara il tempo reale su un
Pi 4 in un solo thread con impostazioni "fast" su EuRoC a 20 FPS [V, paper; i millisecondi della
tabella 3 non li ho estratti]; un altro lavoro riporta S-MSCKF al 72-97 % e VINS-Mono al 116 % di
CPU su Pi 4B [R]. Quindi una VIO leggera da sola ci sta, ma **non insieme** a driver, mappa di
elevazione e pianificazione [S].

L'IMU: il kernel di Raspberry Pi OS 6.12.119 su questo Pi ha `CONFIG_HID_SENSOR_HUB` non
impostato [V, letto da `/proc/config.gz`]. Passare a Ubuntu 24.04 sul Pi non è una soluzione
dimostrata: nell'issue 14712 un utente con Pi 5, Ubuntu 24.04 e Jazzy non vede l'IMU della D435i, e
il supporto RealSense risponde che i Raspberry Pi hanno problemi noti con l'IMU e che la
piattaforma non è supportata ufficialmente [V]. Lo stesso utente dice che in un container su
Raspberry Pi OS con librealsense 2.55 funzionava [R].

**LattePanda Alpha m3-8100Y.** 2,6x il Pi 4 in single-thread e 3,2x in multi-thread [V]. Due core
fisici: quattro processi pesanti (driver, VIO, mappa, pianificazione) si contendono due core
[S]. È un processore da 5 W senza ventola obbligatoria: sotto carico continuo il rendimento
sostenuto è inferiore al punteggio di picco [S, da verificare con `stress-ng` e lettura della
frequenza]. OpenVINO elenca "6th to 14th generation Core processors" e le GPU "HD, UHD" su Ubuntu
24.04 [V]: l'm3-7Y30 (7ª generazione) e l'm3-8100Y (8ª) rientrano [S, i Core m non sono citati
per nome]. Alimentazione comoda per un robot: accetta 11-15 V DC o una LiPo 2S con BMS [V].

**LattePanda Delta.** Il v1 (N4100) ha quattro core veri ma lenti: 1,65x il Pi 4 in single-thread
[V]. È il più debole dei tre x86 sul singolo thread, che è ciò che conta per il front-end di una
VIO [S]. Il 3 Delta (N5105) è 2,5x in single e 4,7x in multi [V], il migliore dei tre richiesti.
OpenVINO **non elenca i Celeron** nei requisiti: cita "Atom with SSE4.2" e alcuni Pentium N [V].
Funziona con buona probabilità [S], ma non è una piattaforma dichiarata.

### Controindicazioni e limiti noti

- Nessuno dei tre richiesti ha una GPU utile per `elevation_mapping_cupy` o per la VIO accelerata.
- L'Alpha e il Delta v1 sono hardware del 2018-2019: nessuna garanzia di ricambi.
- Un lavoro del 2025 su un quadrupede "a risorse limitate" usa comunque un Jetson Orin Nano per VIO
  e mappa di elevazione, più un NUC i7 [R]: indica quale classe di hardware la letteratura
  considera minima.
- Su x86 l'IMU via HID **non è verificata da me**: non sono riuscito a leggere la configurazione
  del kernel generico di Ubuntu 24.04 (403 dal server). I pacchetti ufficiali librealsense
  esistono per Ubuntu 20/22/24/26 su x86 e ARM, con DKMS per kernel 5.15, 5.19 e 6.5 [V]; la
  compilazione dai sorgenti elenca i kernel fino al 6.14 [V].

### Dipendenze dai dati mancanti

- **Quale LattePanda**: se è un Alpha m3 o un 3 Delta, vale la prova. Se è un Delta v1, il guadagno
  sul Pi 4 è piccolo in single-thread.
- **GPU remota e Wi-Fi**: se la rete è buona, Pi 4 + container remoto basta per sviluppare; se il
  robot deve salire le scale senza rete, serve calcolo a bordo e il Pi 4 non basta.
- **Massa del robot**: decide se 100-200 g e 10-25 W in più sono accettabili.

### Incognite e come verificarle

| Incognita | Verifica |
|---|---|
| L'IMU della D455 è guasta o è il Pi? | collegare la camera a un qualsiasi PC x86 con Ubuntu 24.04 e ripetere i 22 avvii |
| Il kernel Ubuntu x86 ha il sensor hub HID? | `grep HID_SENSOR_HUB /boot/config-$(uname -r)` sul LattePanda |
| Rendimento sostenuto dell'm3 | `stress-ng --cpu 4 --timeout 600 --metrics-brief` e `turbostat` |
| Prezzo attuale del Pi 4 8 GB | pagina del rivenditore; le fonti danno 115 e 165 USD |
| Stato di JetPack per Jazzy sul Jetson | chiedere al ricercatore dell'area distro/GPU |

---

## A2. Due computer, o un microcontrollore per il basso livello

### Conclusione provvisoria

- **Un secondo computer oggi no; un microcontrollore sì, ma non per il motivo più citato.** I
  PCA9685 generano l'impulso in hardware: il jitter di Linux non deforma il PWM, sposta solo
  l'istante in cui arriva un nuovo angolo, e su un periodo di 20 ms pochi millisecondi non contano
  [S]. PREEMPT_RT non è quindi necessario per servo hobbistici.
- Il microcontrollore serve per ciò che manca: un **watchdog indipendente** dal Pi, i **contatti
  dei piedi**, la **corrente** e la tensione di batteria, e un **IMU affidabile** per l'assetto.
- Protocollo: **seriale binario proprio** (trama con CRC) più un nodo ROS 2 sul computer.
  micro-ROS è la riserva: è mantenuto, ma il ramo Arduino è fermo da gennaio 2026.
- L'ATmega32U4 del LattePanda **esiste** [V] ma è troppo piccolo per micro-ROS; basta come
  watchdog e lettore di contatti.

### Candidati

| Opzione | Manutenzione | Licenza | Requisiti | Esito |
|---|---|---|---|---|
| Restare su PCA9685 via I2C dal computer | nel repository | MIT | nessuno | **base attuale**; manca il watchdog |
| PCA9685 + pin OE pilotato da un watchdog esterno | n/d | n/d | un MCU qualsiasi o un supervisore hardware | **primo passo consigliato** [S] |
| MCU con protocollo seriale proprio (Teensy 4.1, Pico, STM32, ESP32) | propria | propria | USB CDC o UART | **raccomandato** |
| micro-ROS, `micro_ros_setup` | push 15/12/2026, release 6.1.0 dell'11/08/2026 [V] | Apache-2.0 | Humble, Jazzy, Lyrical, Rolling supportate; Kilted EOL [V] | riserva |
| micro-ROS, `micro_ros_arduino` | push 28/01/2026, ramo predefinito `kilted`, **nessun ramo `lyrical`** [V] | Apache-2.0 | Teensy 4.1/3.x, ESP32, Portenta, Nano RP2040 supportati; Teensy 4.0 "not tested" [V] | rischio di abbandono |
| micro-ROS, `micro_ros_espidf_component` | push 09/11/2026 [V] | Apache-2.0 | ESP-IDF | la via più viva per ESP32 |
| micro-ROS, `micro_ros_raspberrypi_pico_sdk` | push 28/01/2026, ramo `kilted` [V] | Apache-2.0 | Pico SDK | fermo come Arduino |
| micro-ROS, `micro_ros_platformio` | push 17/09/2025 [V] | Apache-2.0 | PlatformIO | fermo da 15 mesi |
| ATmega32U4 a bordo del LattePanda | n/d | n/d | 8 bit, non tra le schede micro-ROS [V] | solo watchdog e I/O |
| Secondo SBC per la percezione | n/d | n/d | peso, energia, rete interna | rimandato |
| PREEMPT_RT | `linux-image-rpi-v8-rt` 6.12.119 nel repository di Raspberry Pi OS [V, `apt-cache policy` su questo Pi]; `bcm2711_rt_defconfig` in raspberrypi/linux [V] | GPL-2.0 | riavvio con altro kernel | non necessario ora |
| ros2_control | push 25/12/2026 [V] | Apache-2.0 | controller manager | quando la simulazione lo richiede |

I trasporti micro-ROS (seriale, UDP) non li ho riletti oggi sulla documentazione: restano [R].
Per Ubuntu 24.04 il kernel real-time si attiva con Ubuntu Pro, variante `raspi` sui Pi 4/5, base
6.8; Pro è gratuito fino a 5 macchine [R, letto in un riassunto delle pagine Canonical].

### Analisi

**Watchdog.** Oggi, se il Pi si blocca, i PCA9685 continuano a emettere l'ultimo impulso: il robot
resta fermo in posa. Per un esapode è un caso favorevole, ma nessuno può più spegnere i servo né
reagire a un surriscaldamento. Un MCU che riceve un battito dal nodo servo e, se manca, porta il
robot in una posa nota o toglie l'abilitazione, chiude questo buco [S].

**Sensori sul MCU.** I contatti dei piedi sono il primo feedback che questo robot può avere, dato
che i servo non ne danno. Un IMU dedicato (per esempio una BNO085) sul MCU risolve l'assetto del
corpo senza dipendere dall'IMU della D455. Non risolve la VIO, che vuole l'IMU sincronizzato con
la camera [S].

**Perché non micro-ROS per primo.** Diciotto angoli a 50 Hz e una dozzina di letture sono un
pacchetto fisso: un protocollo proprio si prova senza hardware, come chiede il repository, e non
lega il firmware a una distro. micro-ROS porta un agente in più e rami per-distro che su Arduino e
Pico non seguono Lyrical [V per i rami].

**ATmega32U4.** Presente su Alpha e 3 Delta [V]. Ha 2,5 kB di RAM e la libreria Servo di Arduino
vi gestisce al più 12 servo [S, a memoria: da controllare]. Non può generare da solo 18 PWM, ma
può pilotare i due PCA9685 come master I2C, leggere sei contatti e fare da watchdog [S].

**ros2_control.** Dà controller standard, hardware finto per i test e gli stessi controller in
simulazione. Con servo senza feedback l'interfaccia di stato deve ripetere il comando [S, prassi
comune]. Esiste `rosblox/pca9685_ros2_control`, 26 stelle, ultimo push maggio 2025, **senza
licenza** [V]: si può leggere, non copiare. Costo: MotionHold, MotionLimiter e WriteInterval vanno
portati dentro il componente hardware. La decisione appartiene all'area D.

**Due computer.** Ha senso solo come percorso di migrazione: il Pi 4 resta cablato ai PCA9685 e
diventa il computer di controllo, un x86 o un Jetson si aggiunge per la percezione [S].

### Controindicazioni

- Un MCU aggiunge un firmware da mantenere e un secondo punto di guasto sul percorso dei servo.
- In Docker conta il kernel dell'host: un kernel RT va installato su Raspberry Pi OS, non
  nell'immagine.
- Prima di ogni discorso sul jitter va riscritto lo strato che oggi scrive un motore per tick
  (900 ms per giro): è quello il collo di bottiglia, non Linux.

### Incognite e verifica

- Jitter reale del ciclo a 50 Hz in container: `cyclictest` (comando in fondo).
- Durata di una transazione I2C che scrive 9 canali su una scheda: misurare con un analizzatore
  logico o con i tempi del nodo.
- Numero massimo di servo della libreria Servo sul 32U4: leggere `Servo.h` del core AVR.

---

## A3. Cosa resta a bordo, cosa va in remoto, cosa succede se la rete cade

### Conclusione provvisoria

- **A bordo, sempre**: driver dei servo e MotionHold, andatura e IK, supervisore di sicurezza,
  assetto, contatti, driver della camera. **In remoto**: SLAM, mappa di elevazione su GPU,
  pianificazione globale, detection pesante, splat.
- Regola: dal remoto arrivano **piani con scadenza**, mai setpoint dei giunti in streaming. Un
  piano già validato si può finire senza rete; un flusso di setpoint no.
- Un esapode è **staticamente stabile**: fermarsi in posa con i servo alimentati è uno stato
  sicuro, a patto di avere almeno tre piedi a terra. **Togliere il PWM non lo è**: i servo cedono
  e sulle scale il robot cade. Quindi: finire il passo, mettere sei piedi a terra, tenere.
- Sulle scale non ci si siede e non si spegne. Il limite della tenuta è termico e non è misurato.

### Ciò che esiste già nel repository [V]

| Meccanismo | Valore | Effetto |
|---|---|---|
| `motion_enabled` dal bridge | ripetuto ogni 100 ms | consenso al movimento |
| MotionHold nel nodo servo | 300 ms di silenzio | il robot tiene la posa |
| `stream_timeout_ms` del bridge | 500 ms | MotionGate si chiude |
| `joypad_timeout_ms` dell'andatura | 500 ms | i piedi scendono a terra |
| Riarmo | manuale | niente riparte da solo |

### Riferimenti trovati

- Boston Dynamics Spot, servizio E-Stop: tre livelli, tra cui `SETTLE_THEN_CUT`, "the robot
  attempts to come to a stop, sit down, and then cut actuator power", e `CUT`, taglio immediato
  [V].
- Spot, servizio Keepalive: azioni a scalare con tempi diversi; l'esempio della documentazione
  registra un evento a 10 s, avvia il ritorno automatico a 15 s, toglie potenza ai motori a 25 s e
  spegne a 60 s [V]. La 5.2.0 aggiunge `HaltRobot`, che ferma e mantiene la posizione, e avverte
  che lo spegnimento immediato "May cause damage if the robot is not already sitting" [V].
- Spot sulle scale: alla perdita di comunicazione scende dalla rampa prima di sedersi [R: letto in
  un fork delle note di rilascio, **non ritrovato** nella parte della pagina ufficiale che ho
  letto].
- I tempi citati da terzi per Spot (3 s, 9 s) sono discordi e non li uso [R].

Le QoS `deadline` e `liveliness` di ROS 2 sono il meccanismo nativo per i battiti: non le ho
rilette oggi, spettano al ricercatore del middleware [R].

### Comportamento proposto [S: tutti i tempi sono da tarare al banco]

| Stato | Condizione | Azione |
|---|---|---|
| NOMINALE | battito remoto più recente di 300 ms | esegue i piani |
| DEGRADATO | battito tra 300 ms e 1 s, o latenza oltre soglia | velocità ridotta; finisce il tratto già validato; non inizia una rampa né una manovra nuova |
| RETE PERSA | oltre 1 s | finisce il passo in corso fino a sei piedi a terra, poi tiene la posa |
| ATTESA in piano | 30 s in RETE PERSA | abbassa il corpo a terra; dopo 120 s toglie il PWM |
| ATTESA su scala | 30 s in RETE PERSA | **non** toglie il PWM; se il piano locale fino al pianerottolo è ancora valido e i sensori di bordo sono sani lo completa, altrimenti tiene la posa più larga e segnala |
| GUASTO | servo non pronto, batteria critica, MCU muto | tiene la posa; in piano si abbassa |
| Rientro | rete tornata | resta fermo finché una persona riarma |

Quattro strati, ciascuno indipendente da quello sopra: watchdog hardware sul flusso PWM, MotionHold
nel nodo servo, supervisore di bordo, battito remoto. Il battito porta un numero di sequenza e
viene misurato come andata e ritorno, così non dipende dagli orologi sincronizzati [S].

### Controindicazioni

- "Finire il passo" presuppone che l'andatura garantisca la stabilità statica a ogni istante,
  anche sul gradino. Oggi non è dimostrato.
- "Sapere di essere su una scala" richiede percezione di bordo o un'etichetta nel piano.
- La tenuta su un gradino carica i servo in modo continuo. La corrente di stallo dell'HXT12K è
  sconosciuta: il tempo massimo di tenuta **non è stimabile** senza misura.

### Dipendenze dai dati mancanti

Altezza dei gradini, massa, batteria e qualità del Wi-Fi cambiano i tempi della tabella, non la
struttura.

---

## Budget energetico [S, parametrico]

**La corrente dei servo non è misurata.** I valori per servo sono ipotesi per analogia con servo
analoghi di taglia standard a ingranaggi metallici, non dati dell'HXT12K.

| Voce | Formula o fonte | Basso | Alto |
|---|---|---|---|
| Computer: Pi 4 | alimentatore ufficiale 15 W [V] | 4 W [S] | 8 W [S] |
| Computer: LattePanda Alpha | 5 W a regime, 10 W all'avvio [V] | 5 W | 15 W [S] |
| Computer: 3 Delta | TDP 10 W [V] | 6 W [S] | 15 W [S] |
| Computer: Jetson Orin Nano Super | 7-25 W [R] | 7 W | 25 W |
| D455 | 5 V, massimo 700 mA [R, lettura di terzi del datasheet] | 1,5 W [S] | 3,5 W |
| 18 servo fermi in piedi | 18 x 5 V x (0,15-0,4 A) | 13,5 W | 36 W |
| 18 servo in cammino | 18 x 5 V x (0,3-0,7 A) | 27 W | 63 W |
| Picco, 9 servo in stallo | 9 x (1,5-2,5 A) | 13,5 A | 22,5 A |

Con il Pi 4 il totale in cammino sta tra circa 33 e 75 W. Conseguenze:

- **BEC dei servo**: almeno 20 A continui a 5-6 V, con margine fino a 40 A di picco, separato da
  quello del computer.
- **Computer**: linea propria, 5 V 5 A per un Pi, 12 V 3 A regolati per un LattePanda. L'Alpha
  accetta 11-15 V [V]: una LiPo 3S scarica scende sotto 11 V e una 4S carica supera 15 V, quindi
  serve comunque un regolatore.
- **Batteria**: una 3S da 5000 mAh sono circa 55 Wh; a 50 W medi e con l'80 % utilizzabile danno
  circa 50 minuti.

---

## Domande per il proprietario

1. Possiedi già un LattePanda? Quale, esattamente (Alpha m3-7Y30, m3-8100Y, i5; Delta N4100; 3
   Delta N5105)?
2. Massa del robot e carico utile ammesso per computer e batteria.
3. Batteria prevista: celle, capacità, BEC attuale.
4. Il robot deve poter salire una scala **senza rete**, o la rete si può dare per presente?
5. È disponibile un PC x86 con Ubuntu per provare l'IMU della D455 fuori dal Pi?

---

## Benchmark proposti (non eseguiti)

```sh
# 1. Carico reale per processo con la camera accesa, 60 s
docker exec hexapod bash -c 'pidstat -u -r -p ALL 5 12'

# 2. Jitter di un ciclo a 50 Hz, kernel attuale e poi linux-image-rpi-v8-rt
sudo cyclictest --mlockall --priority=80 --interval=20000 --duration=300 --histogram=2000

# 3. Rendimento sostenuto e throttling (Pi e LattePanda)
stress-ng --cpu 4 --timeout 600 --metrics-brief
vcgencmd get_throttled            # Pi
sudo turbostat --interval 10      # x86

# 4. IMU della D455 su x86: sensor hub presente e 22 avvii come su Pi
grep HID_SENSOR_HUB /boot/config-$(uname -r)
ros2 topic hz /d455/imu

# 5. SLAM su registrazione, stessa bag su ogni macchina candidata
ros2 bag play <bag> --rate 1.0 &
pidstat -u -p $(pgrep -d, -f rtabmap) 5

# 6. Corrente dei servo: pinza amperometrica o INA226 sulla linea a 5 V,
#    robot in piedi, in cammino tripod, e un servo solo portato allo stallo
```

---

## Vincoli per le altre aree

- **Distro**: micro-ROS oggi supporta Humble, Jazzy, Lyrical, Rolling; Kilted è EOL [V]. Jazzy
  resta compatibile con tutto ciò che è raccomandato qui.
- **Percezione (B)**: non contare sull'IMU della D455 sul Pi. Sul Pi 4 non c'è spazio per SLAM e
  mappa di elevazione insieme.
- **Terreno (C)**: `elevation_mapping_cupy` richiede una GPU, quindi il container remoto o un
  Jetson. Nessuno dei tre computer richiesti la offre.
- **Locomozione (D)**: l'andatura deve garantire la stabilità statica a ogni istante, altrimenti
  "tieni la posa" non è uno stato sicuro. La politica di controllo a 50 Hz resta a bordo.
  ros2_control è una decisione di quell'area.
- **Middleware**: servono un battito remoto con numero di sequenza e piani con scadenza.
- **Hardware**: prevedere un MCU con watchdog, contatti dei piedi, misura di corrente e IMU.

---

## Fonti

Tutte consultate il 25/12/2026.

| URL | Tipo | Cosa ne ho ricavato |
|---|---|---|
| https://www.raspberrypi.com/products/raspberry-pi-4-model-b/ | produttore | CPU, USB, 5 V 3 A, produzione fino a gennaio 2034 |
| https://www.raspberrypi.com/news/more-memory-driven-price-rises/ | produttore | rincari del 2/2/2026 per taglio di memoria |
| https://www.lattepanda.com/lattepanda-alpha | produttore | oggi solo i5-8210Y/8200Y, USB, dimensioni, 32U4 |
| https://www.dfrobot.com/product-1729.html | produttore/negozio | LattePanda 2 Alpha i5-8200Y, 305 USD |
| https://docs.lattepanda.com/content/alpha_edition/powering/ | documentazione | PD 45 W, 11-15 V DC, LiPo 2S, 10 W avvio, 5 W regime |
| https://docs.lattepanda.com/content/3rd_delta_edition/specification/ | documentazione | N5105, USB, 12 V, ATmega32U4-MU |
| https://www.dfrobot.com/product-2594.html | produttore/negozio | 3 Delta a 369 USD |
| https://docs.lattepanda.com/content/delta_edition/specification/ | documentazione | 404: pagina del Delta v1 assente |
| https://www.cpubenchmark.net/cpu.php?cpu=BCM2711&id=4297 | benchmark indipendente | 607 / 852 |
| https://www.cpubenchmark.net/cpu.php?cpu=Intel+Core+m3-8100Y+%40+1.10GHz | benchmark indipendente | 1596 / 2750 |
| https://www.cpubenchmark.net/cpu.php?cpu=Intel+Celeron+N4100+%40+1.10GHz | benchmark indipendente | 1002 / 2456 |
| https://www.cpubenchmark.net/cpu.php?cpu=Intel+Core+i5-8200Y+%40+1.30GHz | benchmark indipendente | 1309 / 2224 |
| https://www.cpubenchmark.net/compare/3447vs3239vs4412vs2864vs5157 | benchmark indipendente | N5105, m3-7Y30, N100 |
| https://www.cpubenchmark.net/cpu.php?cpu=BCM2712&id=6054 | benchmark, solo da riassunto | BCM2712, valori discordi |
| https://botland.store/withdrawn-products/15709-lattepanda-alpha-864s-8gb-ram-64gb-emmc-intel-dual-core-wifi-bluetooth-6959420914128.html | rivenditore, solo da riassunto | Alpha m3 ritirato |
| https://github.com/realsenseai/librealsense/issues/14712 | issue ufficiale | IMU assente su Pi 5 con Ubuntu 24.04; Pi non supportato |
| https://github.com/realsenseai/librealsense (doc/distribution_linux.md, doc/installation.md) | repository | pacchetti per Ubuntu 20-26, kernel supportati; release v2.59.2 del 15/11/2026 |
| https://docs.openvino.ai/system_requirements | documentazione | CPU e GPU supportate, Ubuntu 24.04; Celeron non elencati |
| https://github.com/micro-ROS/micro_ros_setup | repository | distro supportate, piattaforme, date |
| https://github.com/micro-ROS/micro_ros_arduino | repository | schede supportate, ramo fermo a kilted |
| https://github.com/micro-ROS/micro_ros_espidf_component | repository | push 09/11/2026 |
| https://github.com/micro-ROS/micro_ros_raspberrypi_pico_sdk | repository | push 28/01/2026 |
| https://github.com/micro-ROS/micro_ros_platformio | repository | push 17/09/2025 |
| https://github.com/ros-controls/ros2_control | repository | attivo, Apache-2.0 |
| https://github.com/rosblox/pca9685_ros2_control | repository | senza licenza, fermo da maggio 2025 |
| https://github.com/raspberrypi/linux (arch/arm64/configs, rpi-6.12.y) | repository | `bcm2711_rt_defconfig` con `CONFIG_PREEMPT_RT=y` |
| `/proc/config.gz` e `apt-cache policy` su questo Pi | misura locale, sola lettura | niente HID sensor hub; pacchetto kernel RT disponibile |
| https://ubuntu.com/real-time | produttore, solo da riassunto | kernel RT per Pi su 24.04 via Ubuntu Pro |
| https://dev.bostondynamics.com/docs/concepts/estop_service | documentazione | livelli di arresto |
| https://dev.bostondynamics.com/docs/concepts/keepalive_service | documentazione | azioni a scalare alla perdita di comunicazione |
| https://dev.bostondynamics.com/docs/release_notes | documentazione, letta in parte | HaltRobot, avviso sullo spegnimento immediato |
| https://github.com/khssnv/spot-sdk/blob/master/docs/release_notes.md | fork, solo da riassunto | discesa dalla scala prima di sedersi |
| https://arxiv.org/pdf/2106.11857 | paper (WACV 2022) | HybVIO in tempo reale su Pi 4, un thread |
| https://arxiv.org/abs/2106.00289 | paper, numeri solo da riassunto | CPU di S-MSCKF e VINS-Mono su Pi 4B |
| https://arxiv.org/abs/2505.12537 | paper, solo da riassunto | Jetson Orin Nano per VIO e mappa di elevazione |
| https://www.cnx-software.com/2026/04/28/what-a-difference-two-years-make-comparing-sbc-prices-in-2024-and-2026/ | blog tecnico, solo da riassunto | prezzi 2026 di Pi 5, Radxa X4 |
| https://support.realsenseai.com/hc/en-us/community/posts/46791367784979 | forum ufficiale, solo da riassunto | rinvio al datasheet D400 per i consumi |
