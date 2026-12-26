# D1 — Locomozione su scale: stato dell'arte, requisiti hardware, controllori classici

Note di ricerca, area D parte 1. Consultazione delle fonti: **25 dicembre 2026**.
Marcatori: **[V]** verificato sulla fonte primaria, **[R]** riportato da terzi, **[S]** stima mia.

Non coperto qui (altro ricercatore): framework di addestramento, modello dei servo in simulazione,
deploy delle policy.

## Sintesi in dieci righe

1. Il riferimento più vicino a Hexy esiste ed è reale: l'esapode SpiderPi di Berkeley sale scale con
   policy addestrate solo in simulazione e **senza leggere i giunti**. Ma le scale provate sono
   **da esterno, basse e profonde: alzata 9,2-14,0 cm, pedata 38-46 cm** [V], non scale domestiche da
   16-19 cm. E i suoi servo hanno 20 kg·cm a 12 V su un robot di 2,4 kg [V], circa il doppio di Hexy.
2. **Nessun codice pubblico** per quel lavoro: né il paper né la tesi del 2025 indicano un repository
   [V]. Non si parte da lì copiando.
3. Non ho trovato **nessun esapode piccolo a servo hobbistici PWM** che salga una scala domestica.
   I progetti pubblici del 2026 con servo seriali da 15-30 kg·cm dichiarano su hardware la camminata
   in piano, o gradini da 3-4 cm [V].
4. Con gli HXT12K a 5 V la scala domestica è **fuori portata per coppia** a qualsiasi massa
   plausibile sopra 1,5 kg, e **al limite per geometria** con una zampa da 197 mm (femore + tibia) [S].
5. Senza alcun feedback si può camminare in piano e su piccole asperità. Per terreno irregolare e
   gradini serve almeno **sapere quando il piede tocca**: sei interruttori sui piedi sono la via più
   economica e più diretta.
6. Non esiste un controllore classico per esapodi **mantenuto su ROS 2**. OpenSHC è fermo al 2021 su
   ROS 1 [V]. Conviene continuare con `hexapod_gait` e riprendere le idee di OpenSHC, non il codice.

---

## D1. Stato dell'arte: controllo classico contro reinforcement learning

### Conclusione provvisoria

Per un esapode piccolo le scale sono state dimostrate in due modi. Il controllo classico usa andature
quasi-statiche (il robot è sempre in equilibrio, anche fermo a metà passo) con rilevamento del
contatto e corpo inclinato; richiede feedback dai giunti o dai piedi. Il reinforcement learning con
schema teacher-student ha dimostrato che si può fare a meno del feedback dei giunti, a patto di avere
una depth camera, una stima di posa (VIO, cioè odometria visuale-inerziale) e servo con coppia
abbondante. Per Hexy **nessuno dei due è applicabile oggi senza modifiche hardware**: il primo vuole
feedback che non c'è, il secondo vuole coppia che non c'è e una stima di posa che l'IMU della D455 sul
Pi non garantisce.

### Candidati (lavori e progetti)

| Lavoro | Data | Robot, servo, massa | Approccio | Gradino dimostrato su hardware | Codice, licenza |
|---|---|---|---|---|---|
| Qu et al., *Versatile Locomotion Skills for Hexapod Robots*, arXiv 2412.10628 | 14/12/2024, solo v1 | Hiwonder SpiderPi, LX-224HV, circa 2,4 kg | RL teacher-student, depth + VIO, niente giunti | alzata 9,2 / 13,5 / 14,0 cm, pedata 45,7 / 38,1 / 38,1 cm | nessuno |
| Qu, tesi Berkeley EECS-2025-150 | 2025 | stesso | stesso, più camera ad altezza variabile | stesse scale | nessuno |
| Zang e Zakhor, EECS-2023-89 (joist) | 2023 | stesso, Pi 4B 4 GB | stesso schema, 25 Hz | travetti, non scale | nessuno |
| chenpeiting/spider (ARIS 2026) | push 29/09/2026 | SpiderPi, LX-224, calcolo su PC esterno via USB | CPG + residuo RL, studente propriocettivo | "stair traversal" in una GIF, senza numeri | sì, **senza licenza** |
| rathore-rl1lmg1/Hexapod | push 09/12/2026 | 18 AX-12A, 2,8 kg | PPO stile HIMLoco, solo propriocezione, ONNX a 50 Hz | solo camminata in piano | sì, Apache-2.0 |
| Z.O.E. Hexapod (Rithwik-Ravi) | push 09/12/2026 | 18 ST3215 12 V, 4,2-5,0 kg | PPO RSL-RL, 50 Hz | nessuno: "Physical Hardware: NO" | sì, senza licenza (README dice BSD-3) |
| abdulkadrtr/hexapod-drl | push 15/11/2026 | simulato, ruote + zampe, 2,33 kg, 2 N·m | PPO in MuJoCo MJX, height map | nessuno: solo simulazione | sì, MIT |
| KingKongRobotics/jumper + MorningStar0709/jumper-locomotion | push 30/10 e 06/11/2026 | "Jumper", granchio 22 DoF commerciale | RL con mjlab | scala da **3 cm** | sì, Apache-2.0 |
| KCFRC, arXiv 2602.20850 | 02/2026 | ElSpider 4 Air (esapode grande) | pianificazione classica degli appoggi + MCTS | 12 cm alzata, 35 cm pedata [R] | non verificato |
| CTU Praga (Mrva, Faigl, Čížek), 2015-2019 | 2015-2019 | PhantomX Mark II, 18 AX-12A | classico, contatto dall'errore di posizione | terreno irregolare; scale citate da terzi, non verificate | non pubblico |
| RHex (Moore, Buehler, 2002) | 2002 | 6 zampe rotanti a 1 DoF, zampa 16 cm | classico a ciclo aperto, onda metacronale | scale a misura d'uomo [R] | non applicabile |
| Chen, Wang, Revzen, arXiv 2603.09147 | 03/2026 | Dynamixel MX-64 (7,3 N·m), solo simulazione MuJoCo | macchine a stati distribuite | 10 gradini in simulazione | non verificato |

Scartati in una riga: RHex e simili hanno zampe rotanti, non confrontabili con zampe a 3 DoF;
ElSpider e ANYmal-like hanno attuatori a controllo di coppia; Jumper è hardware proprietario.

### Analisi dei tre più utili

**1. Berkeley SpiderPi (il riferimento).** Fatti letti nel paper e nei due rapporti tecnici:

- Robot Hiwonder SpiderPi "da 600 dollari", "no real time joint feedback" [V]
  (https://arxiv.org/html/2412.10628v1).
- Servo **LX-224HV**, bus seriale, ±120°, **1,96 N·m (20 kg·cm), 5,24 rad/s**; robot di circa
  **2,4 kg**, alto circa 15 cm senza il supporto camera; computer **Raspberry Pi 4B 4 GB** [V]
  (EECS-2023-89, sezione 2.1). Il paper sulle scale dice solo "Raspberry Pi" e non ripete massa e
  servo: è lo stesso robot, ma il dato viene dal rapporto del 2023.
- "Senza feedback" ha un motivo preciso: i servo si leggono su una seriale condivisa e un giro di
  lettura dei 18 "can take multiple seconds" [V]. Il servo però chiude comunque il proprio anello di
  posizione, come fa un HXT12K. Da questo punto di vista Hexy è nella stessa classe.
- Sensori: **RealSense L515** (depth) e **T265** (posa) [V]. Camera inclinata di 30° verso il basso
  per le scale. Lo studente riceve la depth ridotta a 32x24 e la posa.
- Azione: 18 angoli di giunto diretti, nessun CPG, nessuna andatura predefinita [V]. Frequenza della
  policy: **25 Hz** in simulazione, passo fisico 5 ms [V, rapporto 2023]; il paper sulle scale non la
  dichiara [R per le scale].
- Addestramento: Isaac Gym, 10 ore l'insegnante e 5 lo studente su una RTX TITAN [V]. Curriculum:
  alzata da 4,5 a 18 cm, pedata da 30 a 18 cm [V].
- **Scale reali**: Cory 13,5 / 38,1 cm, Soda 9,2 / 45,7 cm, Sutardja 14,0 / 38,1 cm (alzata /
  pedata), letti nella figura 6 [V]. Risultati su 10 prove: 6,0/7, 7,0/7, 7,6/8 gradini in salita [V].
- Fallimenti dichiarati: cadute, blocco sull'ultimo gradino perché la camera non vede più scale,
  perdita di controllo in discesa. **Il tasso di fallimento sale quando la batteria scende da 12 a
  circa 10 V** [V]: è un indizio diretto che la coppia è il margine critico anche con 20 kg·cm.
- Il modello dei servo in simulazione è dichiarato "unknown dynamics" con un PD generico [V].
- **Codice**: nessun link nel paper, nella pagina arXiv, nella tesi 2025 [V]. La ricerca su GitHub per
  "spiderpi" e "hexapod isaac" non ha trovato un repository di quel gruppo [V, ricerca non esaustiva].

Cosa ne segue per Hexy. Lo schema si adatta al vincolo "nessuna lettura dei giunti". Ma tre condizioni
del paper non valgono qui: coppia (20 kg·cm contro 9-13), sensore di posa (la T265 è fuori produzione
[R]; l'IMU della D455 sul Pi è inaffidabile), e geometria delle scale (pedate da 38-46 cm permettono
al robot di affrontare un gradino alla volta stando quasi in piano; una scala domestica no).

**2. CTU Praga: terreno irregolare con il solo errore di posizione.** PhantomX Mark II con 18
Dynamixel AX-12A e un Odroid [V] (https://comrob.fel.cvut.cz/papers/cacre18hexapod.pdf). Il piede
scende a piccoli passi; quando la posizione letta si discosta da quella attesa oltre una soglia, il
contatto è rilevato e la zampa si ferma [V]. L'errore di posizione dell'AX-12 è circa proporzionale
alla coppia perché il suo regolatore è di tipo P [V]. La latenza di lettura conta: 16 ms per servo
su Linux, e gli autori la portano a 4 ms con hardware dedicato [V]. Una variante usa un accelerometro
per zampa per rilevare l'urto del piede [V] (https://comrob.fel.cvut.cz/papers/iros18tap.pdf).
È l'approccio classico a minor costo documentato, ma **richiede la lettura della posizione**.

**3. Progetti pubblici 2026 con servo seriali.** Servono come misura di realismo:
rathore (AX-12A, 2,8 kg) dichiara su hardware solo la camminata in piano a circa 0,2 m/s [V].
Z.O.E. (ST3215 da 30 kg·cm, 5 kg) si dà come obiettivo di deploy **gradini da 4 cm** e riporta in
simulazione la coppia saturata nel 14 % dei passi già in camminata in avanti [V]. Jumper, robot
commerciale, ha il limite misurato a 3 cm di scala e 5 cm di asperità [V].

### Requisiti hardware per approccio

| Requisito | Classico a ciclo aperto | Classico adattivo (contatto + corpo inclinato) | RL cieco propriocettivo | RL percettivo senza giunti (Berkeley) |
|---|---|---|---|---|
| Feedback di posizione dei giunti | no | sì, oppure sensori sui piedi | **sì**, 18 posizioni e velocità | no |
| Contatto del piede | no | **sì** | appreso dalla storia dei giunti | no |
| IMU del corpo | utile | sì (assetto) | **sì** (velocità angolare, gravità) | sì, dentro la VIO |
| Depth camera | no | per pianificare gli appoggi | no | **sì** |
| Stima di posa | no | per scale intere | no | **sì** (VIO) |
| Frequenza di comando | 20-50 Hz | 50-100 Hz, lettura veloce | 50 Hz [V rathore, Z.O.E., hexapod-drl] | 25 Hz [V] |
| Coppia | quella che serve a stare in piedi | idem, con margine per sollevare il corpo | abbondante: la policy satura | abbondante, vedi calo a 10 V |
| Su scala reale? | no | sì con robot grandi; piccoli: non verificato | piccoli: non trovato | **sì, alzata fino a 14 cm** |

### Controindicazioni

- Il risultato di Berkeley non è stato replicato da altri con codice pubblico, per quanto ho trovato.
- Una policy che comanda angoli a 25-50 Hz presuppone che i 18 servo vengano aggiornati tutti a ogni
  ciclo. Oggi Hexy impiega 900 ms per un giro: va riscritto lo strato servo prima di tutto.
- Le scale di Berkeley sono in cemento, all'aperto, con buon attrito. Legno verniciato o marmo no.

### Dipendenze dai dati mancanti

Massa del robot (decide tutto in D2), altezza reale dei gradini di casa, corsa meccanica dei servo.

### Incognite e come verificarle

- Frequenza di controllo del lavoro sulle scale: scrivere agli autori, o leggere il video.
- Se chenpeiting/spider sale davvero una scala e di che alzata: il paper ARIS 2026 non l'ho letto.

---

## D2. Requisiti minimi dei servo, feedback a basso costo, conto di coppia

### Conclusione provvisoria

Con gli HXT12K così come sono si può arrivare alla camminata in piano e a piccole asperità, purché la
massa resti bassa. **Sollevare il corpo su un gradino da 16-19 cm non è realistico**: a 2,5 kg la
coppia statica richiesta supera lo stallo pubblicato in ogni configurazione di salita [S], e la zampa
è geometricamente al limite [S]. La modifica con il miglior rapporto tra costo e utilità è aggiungere
sei interruttori di contatto sui piedi e un IMU esterno. La modifica che rende le scale plausibili è
sostituire i servo con servo seriali da 20-30 kg·cm a 12 V (ordine di 300-400 dollari per 18 pezzi
[S da prezzi V/R]), che danno anche posizione, carico e tensione.

### Cosa si può fare, per livello di feedback

| Livello | Hardware | Cosa permette | Cosa non permette |
|---|---|---|---|
| 0. Nessuno (oggi) | HXT12K in PWM | camminata in piano a ciclo aperto; policy RL "senza giunti" se c'è posa esterna | sapere se un piede ha toccato, se un servo è in stallo, dove sono i giunti |
| 1. IMU del corpo | un IMU I2C esterno | livellare il corpo, rilevare il ribaltamento, VIO | contatto |
| 2. Contatto sul piede | 6 interruttori o FSR su 6 GPIO | andatura adattiva: scendere finché tocca; rilevare il vuoto | carico, stallo |
| 3. Corrente per zampa | 6 shunt, per esempio 2 INA3221 a 3 canali | contatto e sovraccarico per zampa; arresto di sicurezza | quale dei tre giunti |
| 4. Posizione dal potenziometro | filo sul cursore del potenziometro di ogni servo, 18 canali ADC | posizione reale, errore di posizione come stima di coppia (metodo CTU) | garanzia; rumore; lavoro su 18 servo |
| 5. Servo seriali | sostituzione dei 18 servo | posizione, velocità, carico, tensione, temperatura; RL propriocettivo | — |

Note sui livelli:

- **Livello 2.** È ciò che OpenSHC si aspetta sul topic `/tip_states` (forza o distanza alla punta)
  [V]. Un progetto 2026 su MakeYourPet Chica con servo PWM usa proprio sei interruttori sui piedi e
  blocca il robot su sovracorrente o servo in stallo [V] (C00kieMonsta/pi-hexapod).
- **Livello 3.** Un forum e un paper riportano il rilevamento del terreno dalla corrente di
  alimentazione dei tre servo di una zampa attraverso uno shunt [R]; non ho letto il paper. Va
  distinto il picco di accelerazione dal contatto: serve filtrare.
- **Livello 4.** Documentato da hobbisti [R]. Il metodo CTU funziona perché l'AX-12 ha un regolatore
  proporzionale morbido; un servo digitale con banda morta di 4 µs tiene la posizione più rigidamente,
  quindi l'errore sotto carico è più piccolo e il segnale peggiore [S]. Da provare su un solo servo
  prima di aprirne diciotto.
- **Livello 0 e RL.** L'approccio Berkeley dimostra che si può, ma con servo che hanno il doppio della
  coppia e un sensore di posa dedicato.

### Servo sostitutivi

| Servo | Coppia di stallo | Velocità a vuoto | Tensione | Feedback | Prezzo unitario indicativo | Note |
|---|---|---|---|---|---|---|
| Hextronik HXT12K (attuale) | 9,4-13,0 kg·cm a 4,8 V [R, non misurato] | 300-353°/s [R] | 5 V | nessuno | — | 40,7 x 19,7 x 42,9 mm |
| Waveshare / Feetech ST3215 12 V | **30 kg·cm a 12 V** [V Waveshare] | 45 rpm (270°/s) [V] | 6-12,6 V | posizione, carico, velocità, tensione [V]; Feetech aggiunge corrente e temperatura [V] | **16,99-21,99 USD** [V Waveshare]; 31 USD da RobotShop [R] | encoder magnetico 4096 passi, stallo 2,7 A [V]; 45,2 x 24,7 x 35 mm [V Feetech] |
| ST3215 7,4 V | 19,5 kg·cm a 7,4 V [V] | 52 rpm [V] | 4-7,4 V | idem | stessa fascia [V] | stallo 2,5 A [V] |
| Hiwonder LX-224HV | 20 kg·cm (1,96 N·m) [V dal rapporto Berkeley] | 5,24 rad/s (300°/s) [V idem] | circa 12 V | posizione, temperatura, tensione [R] | 26-36 USD [R, rivenditori] | pagina ufficiale non letta (HTTP 429) |
| Dynamixel AX-12A | 1,5 N·m (15,3 kg·cm) a 12 V, 1,5 A [V] | 59 rpm [V] | 9-12 V | posizione, temperatura, carico, tensione [V] | circa 50 USD [R, non verificato oggi] | protocollo 1.0, risoluzione 0,29° [V] |
| Dynamixel XL430-W250-T | circa 1,5 N·m [R, e-manual non letto] | — | 12 V | completo | 43-70 USD [R, rivenditori] | protocollo 2.0 |

Controindicazione comune: nessuno ha l'ingombro dell'HXT12K, quindi staffe e segmenti delle zampe
vanno ridisegnati. L'alimentazione passa da 5 V a 12 V (3S LiPo), le due PCA9685 escono dal progetto e
il rig, l'URDF e il nodo servo cambiano. I servo seriali a basso costo hanno letture lente se
interrogati uno a uno: Berkeley dichiara secondi per un giro sulla scheda Hiwonder [V]; le ST3215
arrivano a 1 Mbps [V] e hanno lettura sincrona [R], che va verificata a 50 Hz prima dell'acquisto.

### Il conto geometrico e di coppia — tutto [S]

Ipotesi: femore 80 mm, tibia 117 mm, coxa 29,4 mm (URDF). Estensione utile al 92 % (181 mm) per stare
lontani dalla zampa tesa. Anca 35 mm sopra il filo dei gradini. Apertura laterale minima 50 mm. Corsa
dei servo sufficiente: **non verificato**, una fonte dà solo 90° totali per l'HXT12K.

**Geometria, gradino singolo a corpo orizzontale.** Con le zampe posteriori quasi tese l'anca arriva
a 174 mm da terra; tolti 35 mm di scocca e luce, l'alzata massima teorica è **139 mm, cioè 0,71 x
(femore + tibia)**. In pratica, con margine di coppia e di equilibrio, direi 0,4-0,5, cioè **8-10 cm**.
Coincide con l'esperienza: lo SpiderPi non supera i 14 cm.

**Geometria, scala domestica (alzata 175, pedata 280: pendenza 32°, 330 mm tra un gradino e l'altro
lungo la scala).** Il corpo deve inclinarsi come la scala. Un passo per gradino richiede una corsa di
330 mm: con la coxa a ±45° ne sono disponibili 289 (−13 %), a ±60° 354. Non entra, salvo angoli di
coxa che fanno scontrare le zampe vicine. Due passi per gradino (165 mm ciascuno) entrano, ma il
secondo appoggio cade in fondo alla pedata, con l'anca a circa 152 mm dal piede su 181 disponibili:
resta un raggio orizzontale di circa 98 mm e una corsa di circa 180 mm, margine del 9 %. **Sulla carta
è al limite; in pratica non c'è margine** per errori di posa, flessione e scivolamento.
Per le scale di Berkeley (pedata 38-46 cm) il conto è diverso: il robot sta su una pedata sola e
affronta un gradino alla volta.

**Coppia statica al giunto del femore.** `coppia [kg·cm] = massa [kg] x quota x braccio [cm]`, dove
quota è la frazione del peso sulla zampa peggiore e braccio è la distanza orizzontale tra giunto del
femore e piede. Tra parentesi la percentuale dello stallo pubblicato (9,4 / 13,0 kg·cm a 4,8 V).

| Massa | Situazione | Braccio 6 cm | Braccio 10 cm | Braccio 14 cm |
|---|---|---|---|---|
| 1,5 kg | wave, 5 zampe, quota 0,20 | 1,8 (19 / 14 %) | 3,0 (32 / 23 %) | 4,2 (45 / 32 %) |
| 1,5 kg | tripod o wave peggiore, quota 0,33 | 3,0 (32 / 23 %) | 5,0 (53 / 38 %) | 7,0 (74 / 54 %) |
| 1,5 kg | salita, zampe posteriori, quota 0,50 | 4,5 (48 / 35 %) | 7,5 (80 / 58 %) | 10,5 (112 / 81 %) |
| 2,5 kg | quota 0,20 | 3,0 (32 / 23 %) | 5,0 (53 / 38 %) | 7,0 (74 / 54 %) |
| 2,5 kg | quota 0,33 | 5,0 (53 / 38 %) | 8,3 (89 / 64 %) | 11,7 (124 / 90 %) |
| 2,5 kg | quota 0,50 | 7,5 (80 / 58 %) | 12,5 (133 / 96 %) | 17,5 (186 / 135 %) |
| 3,5 kg | quota 0,20 | 4,2 (45 / 32 %) | 7,0 (74 / 54 %) | 9,8 (104 / 75 %) |
| 3,5 kg | quota 0,33 | 7,0 (74 / 54 %) | 11,7 (124 / 90 %) | 16,3 (174 / 126 %) |
| 3,5 kg | quota 0,50 | 10,5 (112 / 81 %) | 17,5 (186 / 135 %) | 24,5 (261 / 188 %) |

Come leggerla. Un servo hobbistico regge in continuo una frazione dello stallo; la regola pratica è
un quarto o un terzo, e fino al 60 % per pochi istanti [S, regola empirica, non un dato del
costruttore]. Lo stallo stesso non è misurato. Quindi:

- **1,5 kg**: piano sì con andatura wave o ripple e zampe raccolte (braccio 6-8 cm). Gradino: al limite.
- **2,5 kg**: piano solo con wave e zampe raccolte; il tripod porta la zampa centrale al 58-80 % dello
  stallo già a 6 cm di braccio. Gradino: oltre lo stallo.
- **3,5 kg**: anche stare in piedi con le zampe aperte è vicino allo stallo. Nessun gradino.

Solo i 18 servo pesano 0,86-0,99 kg (47,9-55 g l'uno [R]). Con telaio, Pi, D455 e batteria una massa
di 2-3 kg mi pare il caso più probabile [S]: **va pesato**.

**Confronto con i robot noti: indice coppia / peso** = stallo diviso massa, in cm. È il braccio al
quale una sola zampa reggerebbe tutto il peso allo stallo.

| Robot | Indice | Cosa fa su hardware |
|---|---|---|
| SpiderPi Berkeley, LX-224HV, 2,4 kg | 8,3 cm | scale con alzata fino a 14 cm; peggiora a batteria bassa |
| hexapod-drl, simulato, 2 N·m, 2,33 kg | 8,8 cm | scale solo in simulazione |
| Z.O.E., ST3215, 5,0 kg | 6,0 cm | niente hardware; obiettivo 4 cm |
| rathore, AX-12A, 2,8 kg | 5,5 cm | camminata in piano |
| **Hexy, HXT12K, 1,5 kg** | 6,3-8,7 cm | — |
| **Hexy, HXT12K, 2,5 kg** | 3,8-5,2 cm | — |
| **Hexy, HXT12K, 3,5 kg** | 2,7-3,7 cm | — |
| Hexy con ST3215 12 V, 2,7 kg | 11,1 cm | — |
| Hexy con LX-224HV, 2,7 kg | 7,4 cm | — |

A 2,5 kg Hexy sta sotto il robot che dichiara solo la camminata in piano. Con le ST3215 passerebbe
sopra lo SpiderPi. Il confronto è grossolano: ignora la lunghezza delle zampe e la tensione reale.

Il calcolo si riproduce con lo script in fondo a questo file.

### Controindicazioni

- Tutta la tabella poggia su una coppia di stallo **non misurata** e discordante tra le fonti.
- La regola "un terzo dello stallo" è prudenza da modellisti, non una specifica.
- Ho trascurato il peso delle zampe, la dinamica e l'attrito degli ingranaggi, che in statica aiuta.

### Dipendenze dai dati mancanti

Massa; corrente di stallo e alimentatore; corsa meccanica e campo di impulso; lunghezza e larghezza
del corpo (decide se il robot sta su una pedata); alzata e pedata della scala di casa.

### Incognite e come verificarle

- Coppia reale di un HXT12K a 5 V: braccio da 10 cm e pesi crescenti, annotare peso di cedimento.
- Corsa: è già nella checklist di `doc/servos.md`.
- Lettura sincrona delle ST3215 a 50 Hz su 18 servo: provare con 3 servo prima di comprarne 18.

---

## D7. Controllori classici per esapodi su ROS 2

### Conclusione provvisoria

**Non esiste un controllore classico per esapodi mantenuto su ROS 2 che valga come base.** Il più
completo, OpenSHC, è fermo a giugno 2021 su ROS 1 e non ha port. I repository ROS 2 del 2026 sono
progetti individuali, quasi tutti solo in simulazione e solo con andatura tripod. Raccomando di tenere
`hexapod_gait`, che già prende da OpenSHC la tabella delle andature, e di aggiungere le funzioni
mancanti una alla volta riprendendone le idee. La licenza di OpenSHC consente anche di copiarne parti.

### Candidati

| Progetto | Ultimo push | Licenza | Distro | Hardware | Maturità, motivo dell'esito |
|---|---|---|---|---|---|
| csiro-robotics/syropod_highlevel_controller (OpenSHC) | 17/06/2021 | CSIRO Open Source (variante BSD/MIT) | ROS 1 Melodic, Noetic | generico, posizione | completo ma fermo; 187 stelle; **nessun branch o fork ROS 2** |
| KevinOchs/hexapod_ros | 24/12/2018 | BSD (testo nel file) | ROS 1 (branch indigo-devel) | Dynamixel | abbandonato |
| chvmp/champ | master 04/07/2024; branch `ros2` 24/02/2023 | BSD-3 | Humble sul branch ros2 | **quadrupedi** | scartato: non esapode, fermo |
| qiayuanl/legged_control | 13/02/2025, **archiviato** | BSD-3 | ROS 1, OCS2 | quadrupedi a coppia | scartato: richiede controllo di coppia |
| qiayuanl/legged_control2_doc | 06/03/2026 | nessuna | — | — | solo documentazione, non valutabile |
| Hiwonder/JetHexa | 14/12/2026 | MIT | **ROS 1** (15 file catkin, 0 ament) | Jetson Nano, servo bus | scartato: ROS 1, legato al kit |
| Hiwonder/SpiderPi-Pro | 14/12/2026 | MIT | niente ROS, Python | Pi, servo bus | scartato: niente ROS |
| Freenove Big Hexapod | 07/03/2026 | non standard, non letta | niente ROS, Python | Pi, PCA9685, servo PWM | stessa classe hardware di Hexy; solo piano |
| C00kieMonsta/pi-hexapod (Chica) | 20/12/2026 | MIT | niente ROS, Python | Pi 5, Servo2040, FT5330M PWM, 6 interruttori | utile come esempio di sicurezza e contatto |
| ariegweomamerie/hexapod_ros2 | 01/10/2026 | MIT | **Jazzy**, Gazebo Sim 8, ros2_control | solo simulazione | tripod soltanto; 5 stelle; un autore |
| Kaneki11-re/Hexapod | 19/12/2026 | Apache-2.0 | Jazzy | solo simulazione | digital twin, non verificato oltre la descrizione |
| MayankSinghx01/Hexapod | 21/11/2026 | **nessuna** | Humble | 18 AX-12 | CPG di Hopf a 50 Hz; senza licenza non riusabile |
| josuebcc/hexapod-ros2 | 22/12/2026 | MIT | non verificata | Dynamixel, ESP32 | tesi di laurea; non letto il codice |
| Rithwik-Ravi/Z.O.E.-Hexapod-ROS2-Navigation | 09/12/2026 | BSD-3 | Humble, Jazzy | ST3215 | non verificato su hardware |
| mike-tr/Hexapod | 19/12/2026 | MIT | "ROS2 integration in progress" | Pi 5 | incompleto |
| Stoch (IISc) | — | — | — | quadrupede | nessun repository ROS 2 trovato |
| makeyourpet/chica | — | — | — | — | repository non trovato con quel nome |

Tutte le righe: metadati da `gh api` [V]; contenuto oltre il README non letto salvo dove indicato.

### Analisi

**OpenSHC.** README: Ubuntu 18.04 + Melodic oppure 20.04 + Noetic [V]. Branch: `master`,
`feature/deadman`, `feature/wheels` e due bugfix; nessuno per ROS 2 [V]. I 40 fork più recenti non
mostrano un port (il più attivo è fermo al 2024) e la ricerca "openshc ros2" e "syropod ros2" dà zero
risultati [V]. Funzioni dichiarate: andature quasi-statiche, controllore di impedenza opzionale "to
ensure leg contact with ground and offer a degree of rough terrain walking ability", compensazione del
corpo con IMU, manipolazione di singole zampe [V]. La modalità per terreno irregolare vuole dati alla
punta della zampa su `/tip_states`; la issue 16 "Touchdown detection and Rough terrain mode" è aperta
dal 2021 senza risposta [V]. Licenza: redistribuzione e modifica permesse con nota di copyright e
divieto di usare il nome CSIRO [V, letta la prima parte del file]; compatibile con un uso commerciale,
da rileggere per intero prima di copiare codice.

**Perché non portarlo.** È legato a ROS 1 (dynamic_reconfigure, parametri, tf), si aspetta
`JointState` di ritorno dai giunti e Hexy non li ha. Un port a Jazzy è un lavoro di settimane [S] per
ottenere funzioni che senza feedback non si possono usare.

**Cosa riprendere, in ordine**: stima del piano di cammino dai piedi in appoggio; compensazione di
assetto con IMU; discesa del piede fino al contatto; ammettenza (cedevolezza virtuale) quando ci sarà
una misura di carico.

### Controindicazioni

La ricerca su GitHub è per parole chiave: un port privato o con un altro nome può essermi sfuggito.
I repository del 2026 con zero o poche stelle non hanno storia: possono sparire.

### Dipendenze dai dati mancanti

Nessuna diretta. La scelta dipende dal livello di feedback deciso in D2.

### Incognite e come verificarle

Se uno dei progetti Jazzy (ariegweomamerie, Kaneki11-re) ha codice di qualità: clonare con
`git clone --depth 1` nella cartella temporanea e leggere il nodo dell'andatura.

---

## D8. Percorso incrementale con criteri misurabili

### Conclusione provvisoria

Quattro fasi più una fase zero di banco. Le prime due si fanno con i servo attuali; la terza decide,
con numeri misurati, se i servo vanno sostituiti; la quarta li presuppone quasi certamente sostituiti.
Le soglie sono proposte [S]: vanno confermate dopo la fase zero.

| Fase | Obiettivo | Prerequisiti hardware | Criterio di passaggio |
|---|---|---|---|
| 0. Banco | conoscere il robot | bilancia, amperometro, alimentatore noto | massa misurata; corsa e impulsi dei servo misurati; coppia di un servo misurata; corrente di stallo misurata; segni e zeri dei 18 giunti con errore sotto 2°; 18 servo aggiornati a **50 Hz** con il 99 % degli intervalli entro 25 ms; `gait/state` → IK → `joint_command` collegato |
| 1. Piano | camminare davvero | IMU esterno sul corpo | 10 m in linea retta, **10 prove su 10 senza cadute**; wave e ripple a 5 cm/s o più; deriva laterale sotto il 10 % del percorso senza correzione; rollio e beccheggio RMS sotto 3°; dopo 10 minuti nessun servo oltre 60 °C sulla cassa; picco di corrente sotto il 70 % dell'alimentatore |
| 2. Irregolare | adattarsi al terreno | 6 sensori di contatto; meglio anche corrente per zampa | ostacoli sparsi alti 2, poi 3, poi 4 cm (10-20 % della zampa) e rampa di 10°, poi 15°; **9 traversate su 10** di un percorso di 2 m per ogni livello; contatto rilevato nel 95 % dei passi entro 60 ms; falsi contatti sotto il 2 %; rollio e beccheggio RMS sotto 5° |
| 3. Gradino singolo | salire e scendere | come 2; corrente per zampa obbligatoria; depth camera per vedere il bordo, oppure ricerca a tatto | altezze 3, 6, 9, 12 cm in sequenza; **9 su 10** in salita e in discesa prima di alzare; nessuna zampa oltre il 70 % della corrente di stallo per più di 1 s; nessun arresto per sovracorrente |
| 4. Scala | più gradini di fila | servo da 20-30 kg·cm con feedback, salvo massa sotto 1,5 kg; stima di posa; mappa di elevazione | prima 3 gradini, poi una rampa di 7 o più, con alzata pari a quella superata in fase 3 e pedata di 28 cm o più; **8 su 10** senza intervento; zero cadute all'indietro; discesa provata a parte; sempre con cavo di sicurezza |

**Cancello tra 3 e 4.** Alla fine della fase 0 il conto di D2 si rifà con massa e coppia misurate. Se
la coppia di salita (quota 0,5, braccio 10 cm) supera il 60 % dello stallo misurato, la fase 3 si ferma
all'altezza che i servo reggono e la fase 4 richiede la sostituzione. Con i dati pubblicati questo
succede per ogni massa da 1,5 kg in su.

**Obiettivo realistico.** Primo traguardo: scale con alzata di 12-14 cm, come Berkeley. La scala
domestica da 17-19 cm richiede con buona probabilità anche zampe più lunghe: femore + tibia di almeno
250 mm porterebbe il limite teorico a corpo orizzontale a circa 18 cm [S]. Zampe più lunghe alzano la
coppia richiesta in proporzione.

**Dove entra il reinforcement learning.** Fasi 1 e 2 con controllo classico: è il fallback e serve a
validare l'hardware. Dalla fase 3 una policy addestrata in simulazione è l'unica via dimostrata su un
robot di questa taglia. La scelta spetta all'altra parte dell'area D.

### Controindicazioni

Le soglie non vengono da una norma. La fase 2 senza sensori di contatto si riduce a "cammina su
asperità più basse dell'altezza del passo", che non insegna nulla sulle scale.

### Dipendenze dai dati mancanti

Massa, batteria, alzata della scala di casa, disponibilità a sostituire i 18 servo.

---

## Ipotesi preliminari: esito della verifica

| Ipotesi | Esito |
|---|---|
| Berkeley: esapode economico che sale scale, solo simulazione, teacher-student, senza feedback dei giunti | **Vera**, con tre precisazioni: scale con alzata massima di 14 cm e pedata di 38 cm o più; servo da 20 kg·cm; posa da T265, oggi fuori produzione [R] |
| Esiste codice pubblico di Berkeley | **Non trovato** |
| rathore-rl1lmg1/Hexapod: CAD → URDF → Isaac Lab → PPO → hardware, ONNX a 50 Hz su AX-12A | **Vera** [V]. Su hardware solo piano; la policy legge 18 posizioni e velocità, quindi non si applica a Hexy com'è. Zero stelle, un autore |
| abdulkadrtr/hexapod-drl: ruote-zampe in MJX che sale scale | **Vera ma solo in simulazione** [V]; nessun robot fisico |
| OpenSHC solo ROS 1 | **Vera** [V] |

## Benchmark proposti (da non eseguire ora)

Nessuno tocca la camera o i container in esecuzione. Tutti richiedono il robot fermo e sollevato.

1. **Tempo di una scrittura completa delle PCA9685** (16 canali in una transazione, per scheda):

   ```sh
   # nel dev container, con le schede collegate e i servo NON alimentati
   i2cdetect -y 1
   python3 - <<'EOF'
   import time, smbus2
   bus = smbus2.SMBus(1)
   payload = [0, 0, 0x33, 0x01] * 8          # 8 canali per blocco da 32 byte, 1500 us circa
   t = []
   for _ in range(500):
       a = time.perf_counter()
       for addr in (0x40, 0x41):
           bus.write_i2c_block_data(addr, 0x06, payload)
           bus.write_i2c_block_data(addr, 0x26, payload)
       t.append(time.perf_counter() - a)
   t.sort(); print("mediana ms", 1e3*t[250], "p99 ms", 1e3*t[495])
   EOF
   ```

   Atteso [S]: 2-4 ms a 400 kHz. Obiettivo: p99 sotto 5 ms. Richiede il bit di auto-incremento in MODE1.

2. **Jitter del ciclo a 50 Hz dei due nodi reali contro schede simulate**, già predisposto:

   ```sh
   python3 tools/servo_bench/bench.py        # opzioni non verificate da me: leggere il file
   ```

   Da ripetere dopo la riscrittura dello strato servo; criterio della fase 0.

3. **Coppia di un servo**: braccio di 10 cm sull'albero, servo a 5 V, pesi da 0,2 kg in su, comando
   fisso a 90°; annotare il peso al quale il braccio cede di 5°. Con amperometro in serie.

4. **Conto di coppia e geometria** (solo aritmetica, nessun hardware):

   ```sh
   python3 /tmp/claude-1000/s/047153950098/scratchpad/D1/stima_scale.py
   ```

   La cartella temporanea non sopravvive a un riavvio. Il nucleo del calcolo, da ricopiare in
   `docs/research/scratch/` se serve:

   ```python
   from math import sqrt, atan2, sin, radians
   COXA, FEMUR, TIBIA = 29.4, 80.0, 117.0
   R_MAX, BELLY, Y_MIN = 0.92 * (FEMUR + TIBIA), 35.0, 50.0
   print("alzata max a corpo orizzontale", sqrt(R_MAX**2 - Y_MIN**2) - BELLY)
   for h, d in [(135, 381), (175, 280), (190, 250)]:
       th, p = atan2(h, d), sqrt(h*h + d*d)
       rho = sqrt(R_MAX**2 - (BELLY + 25*sin(th))**2)
       print(h, d, "passo", p, "corsa a +-45", 2*(COXA + rho)*sin(radians(45)))
   for m in (1.5, 2.5, 3.5):
       for quota in (0.2, 1/3, 0.5):
           print(m, quota, [round(m*quota*r, 1) for r in (6, 10, 14)], "kg.cm")
   ```

## Vincoli per le altre aree

- **Distro**: nessun candidato impone una distro diversa da **ROS 2 Jazzy**. I pochi controllori
  ROS 2 trovati sono per Humble o Jazzy; OpenSHC resta ROS 1 e non entra.
- **Strato servo (area A)**: serve un aggiornamento di tutti i 18 giunti a **50 Hz** con jitter
  basso. È il prerequisito sia del controllo classico sia di qualsiasi policy.
- **Percezione (area B)**: l'approccio senza feedback dei giunti richiede una **stima di posa
  affidabile a bordo** e la depth inclinata di circa 30° verso il basso. La depth usata dalla policy
  di Berkeley è 32x24: il costo di calcolo è nella VIO, non nella rete. Serve un **IMU esterno**.
- **Hardware**: prevedere 6 GPIO per i contatti dei piedi e un bus I2C per i sensori di corrente.
  Se si passa a servo seriali: 12 V, niente PCA9685, URDF e rig da aggiornare (area F).
- **Simulazione e addestramento (area D parte 2)**: il curriculum di riferimento usa alzate di
  4,5-18 cm e pedate di 30-18 cm; l'indice coppia / peso di Hexy va messo nel modello del servo,
  altrimenti la policy impara movimenti che il robot non regge.
- **Sicurezza**: le prove su gradini richiedono un arresto su sovracorrente, che oggi non esiste.

## Cosa non sono riuscito a verificare

- Frequenza di controllo e modello dei servo del lavoro di Berkeley **sulle scale** (dichiarati solo
  nel rapporto 2023 sui travetti).
- Pagina ufficiale Hiwonder dell'LX-224HV (HTTP 429) ed e-manual dell'XL430; prezzi di AX-12A.
- Il paper RoMoCo 2015 di Mrva e Faigl e l'articolo RAS 2019: letti solo i lavori collegati.
- I paper su RHex e KCFRC: solo riassunti di ricerca.
- Licenze di Freenove e testo completo della licenza CSIRO.
- Che la T265 sia fuori produzione: non riletto oggi sulla fonte Intel.

## Fonti

Tutte consultate il 25/12/2026.

| URL | Tipo | Cosa ne ho ricavato |
|---|---|---|
| https://arxiv.org/abs/2412.10628 e https://arxiv.org/pdf/2412.10628 | paper arXiv, senza codice | robot, sensori, curriculum, alzate e pedate reali (fig. 6), risultati, fallimenti, calo a 10 V |
| https://www2.eecs.berkeley.edu/Pubs/TechRpts/2025/EECS-2025-150.pdf | tesi (rapporto tecnico) | conferma dei dati, depth 32x24, nessun link a codice |
| https://www2.eecs.berkeley.edu/Pubs/TechRpts/2023/EECS-2023-89.pdf | rapporto tecnico | LX-224HV 1,96 N·m, 2,4 kg, Pi 4B 4 GB, 25 Hz, lettura dei giunti in secondi |
| https://github.com/rathore-rl1lmg1/Hexapod | repository, Apache-2.0, push 09/12/2026 | AX-12A, 2,8 kg, 50 Hz, osservazioni, solo piano su hardware |
| https://github.com/abdulkadrtr/hexapod-drl | repository, MIT, push 15/11/2026 | solo simulazione, 2,33 kg, 2 N·m, height map |
| https://github.com/chenpeiting/spider | repository senza licenza, push 29/09/2026 | CPG + residuo RL su SpiderPi, studente propriocettivo |
| https://github.com/Rithwik-Ravi/Z.O.E.-Hexapod-Isaac-Lab-Reinforced-Learning | repository, push 09/12/2026 | ST3215 2,94 N·m, 5 kg, obiettivo gradini 4 cm, niente hardware |
| https://github.com/KingKongRobotics/jumper e https://github.com/MorningStar0709/jumper-locomotion | repository, Apache-2.0 | limiti misurati: scala 3 cm, asperità 5 cm |
| https://github.com/csiro-robotics/syropod_highlevel_controller | repository, push 17/06/2021 | distro, branch, fork, issue, licenza, funzioni |
| https://github.com/KevinOchs/hexapod_ros | repository, push 24/12/2018 | ROS 1, abbandonato |
| https://github.com/chvmp/champ | repository, BSD-3 | branch ros2 fermo al 24/02/2023, Humble, quadrupedi |
| https://github.com/qiayuanl/legged_control | repository archiviato | scartato |
| https://github.com/Hiwonder/JetHexa e https://github.com/Hiwonder/SpiderPi-Pro | repository, MIT, push 14/12/2026 | ROS 1 il primo, Python senza ROS il secondo |
| https://github.com/C00kieMonsta/pi-hexapod | repository, MIT, push 20/12/2026 | servo PWM con interruttori sui piedi e arresto su sovracorrente |
| https://github.com/ariegweomamerie/hexapod_ros2 | repository, MIT, push 01/10/2026 | Jazzy, solo simulazione, tripod |
| https://github.com/MayankSinghx01/Hexapod, https://github.com/Kaneki11-re/Hexapod, https://github.com/josuebcc/hexapod-ros2, https://github.com/mike-tr/Hexapod | repository | candidati ROS 2 minori |
| https://github.com/Freenove/Freenove_Big_Hexapod_Robot_Kit_for_Raspberry_Pi | repository, push 07/03/2026 | stessa classe hardware, niente ROS |
| https://comrob.fel.cvut.cz/papers/cacre18hexapod.pdf | paper open access (IOP, 2018) | contatto dall'errore di posizione, latenza di lettura AX-12 |
| https://comrob.fel.cvut.cz/papers/icra16road.pdf | paper | PhantomX Mark II, AX-12A, soglia sull'errore di posizione |
| https://comrob.fel.cvut.cz/papers/iros18tap.pdf | paper IROS 2018 | rilevamento dell'urto del piede con accelerometri |
| https://arxiv.org/pdf/2603.09147 | paper arXiv, 03/2026 | controllo distribuito, solo simulazione, MX-64 |
| https://arxiv.org/abs/2602.20850 | paper arXiv, letto solo il riassunto | ElSpider 4 Air, gradini 12 / 35 cm |
| https://emanual.robotis.com/docs/en/dxl/ax/ax-12a/ | documentazione ufficiale | AX-12A: 1,5 N·m a 12 V, 59 rpm, feedback |
| https://www.waveshare.com/st3215-servo.htm | pagina ufficiale del prodotto | ST3215: 30 kg·cm a 12 V, 2,7 A, 16,99-21,99 USD |
| https://www.feetechrc.com/2020-05-13_56655.html | pagina ufficiale del costruttore | STS3215: 19,5 kg·cm a 7,4 V, feedback, dimensioni |
| https://www.robotshop.com/products/feetech-12v-30kgcm-magnetic-encoding-servo-sts3215 e altri rivenditori | negozi, via ricerca | prezzi indicativi di STS3215, LX-224HV, XL430 |
| https://community.robotshop.com/forum/t/current-sensors-for-ground-contact-sensing | forum, via ricerca | contatto dalla corrente: principio e difficoltà |
| `doc/servos.md`, `doc/gait.md`, `00-contesto.md` | repository locale | stato attuale di servo e andature |
