# Area D — Locomozione

Legenda: **[V]** verificato sulla fonte primaria; **[R]** riportato da terzi, non confermato;
**[S]** stima o calcolo nostro. "Misura nostra" indica una misura eseguita dal coordinatore sul Pi
del robot, con i limiti dichiarati accanto. Fonti consultate il 25 dicembre 2026.

Questo documento fissa i vincoli degli altri: che cosa il robot può fare con le zampe decide che
cosa ha senso chiedere a percezione, mappa e navigazione.

## Conclusione

**Con i 18 HXT12K e queste zampe una scala domestica (alzata 16-19 cm) è quasi certamente fuori
portata**, per coppia e per geometria [S]. Il riferimento di Berkeley usa servo da 20 kg·cm e scale
con alzata 9,2-14,0 cm [V]; non è stato trovato codice pubblico [V]. Oggi il traguardo realistico è
il piano con asperità di pochi centimetri; per le scale, 12-14 cm con servo seriali da 20-30 kg·cm
[S]. I casi e le cinque misure che chiudono la questione sono in
[Raccomandazione](#raccomandazione).

## Candidati considerati

### Lavori e progetti di riferimento sulle scale (D1)

Reinforcement learning (RL): una rete, la *policy*, impara in simulazione per tentativi a
trasformare le osservazioni in angoli dei giunti. "Classico": traiettorie dei piedi calcolate da
regole e cinematica inversa, come fa oggi `hexapod_gait`.

| Lavoro | Data | Robot, servo, massa | Approccio | Gradino dimostrato su hardware | Codice, licenza |
|---|---|---|---|---|---|
| Qu et al., *Versatile Locomotion Skills for Hexapod Robots*, arXiv 2412.10628 | 14/12/2024, solo v1 | Hiwonder SpiderPi, LX-224HV, circa 2,4 kg | RL teacher-student, depth + VIO, niente giunti | alzata 9,2 / 13,5 / 14,0 cm, pedata 45,7 / 38,1 / 38,1 cm [V] | nessuno [V] |
| Qu, tesi Berkeley EECS-2025-150 | 2025 | stesso | stesso, più camera ad altezza variabile | stesse scale | nessuno [V] |
| Zang e Zakhor, EECS-2023-89 | 2023 | stesso, Pi 4B 4 GB | stesso schema, 25 Hz | travetti, non scale | nessuno |
| chenpeiting/spider (ARIS 2026) | push 29/09/2026 | SpiderPi, LX-224, calcolo su PC esterno via USB | CPG + residuo RL, studente propriocettivo | "stair traversal" in una GIF, senza numeri | sì, **senza licenza**: non riusabile |
| rathore-rl1lmg1/Hexapod | push 09/12/2026 | 18 AX-12A, 2,8 kg | PPO stile HIMLoco, solo propriocezione, ONNX a 50 Hz | solo camminata in piano [V] | sì, Apache-2.0 |
| Z.O.E. Hexapod (Rithwik-Ravi) | push 09/12/2026 | 18 ST3215 12 V, 4,2-5,0 kg | PPO con RSL-RL, 50 Hz | nessuno: "Physical Hardware: NO" [V] | sì, senza file di licenza (il README dice BSD-3) |
| abdulkadrtr/hexapod-drl | push 15/11/2026 | simulato, ruote + zampe, 2,33 kg, 2 N·m | PPO in MuJoCo MJX, height map | nessuno: solo simulazione [V] | sì, MIT |
| KingKongRobotics/jumper e MorningStar0709/jumper-locomotion | push 30/10 e 06/11/2026 | "Jumper", granchio commerciale a 22 DoF | RL con mjlab | scala da **3 cm** [V] | sì, Apache-2.0; scartato: hardware proprietario |
| KCFRC, arXiv 2602.20850 | 02/2026 | ElSpider 4 Air, esapode grande | pianificazione classica degli appoggi + MCTS | alzata 12 cm, pedata 35 cm [R] | non verificato; scartato: attuatori a controllo di coppia |
| CTU Praga (Mrva, Faigl, Čížek) | 2015-2019 | PhantomX Mark II, 18 AX-12A | classico, contatto dall'errore di posizione | terreno irregolare [V]; scale citate da terzi, non verificate | non pubblico |
| RHex (Moore, Buehler) | 2002 | 6 zampe rotanti a 1 DoF | classico a ciclo aperto | scale a misura d'uomo [R] | scartato: zampe rotanti, non confrontabili |
| Chen, Wang, Revzen, arXiv 2603.09147 | 03/2026 | Dynamixel MX-64 (7,3 N·m), solo simulazione | macchine a stati distribuite | 10 gradini in simulazione | non verificato |

### Servo (D2)

| Servo | Coppia di stallo | Velocità a vuoto | Tensione | Feedback | Prezzo unitario indicativo | Note |
|---|---|---|---|---|---|---|
| Hextronik HXT12K (attuale) | 9,4-13,0 kg·cm a 4,8 V [R, non misurato] | 300-353°/s [R] | 5 V | nessuno | — | 40,7 x 19,7 x 42,9 mm; 47,9-55 g [R] |
| Waveshare / Feetech ST3215 12 V | **30 kg·cm a 12 V** [V] | 45 rpm (270°/s) [V] | 6-12,6 V | posizione, carico, velocità, tensione [V]; Feetech aggiunge corrente e temperatura [V] | **16,99-21,99 USD** [V Waveshare]; 31 USD da RobotShop [R] | encoder magnetico a 4096 passi, stallo 2,7 A [V]; 45,2 x 24,7 x 35 mm [V] |
| ST3215 7,4 V | 19,5 kg·cm a 7,4 V [V] | 52 rpm [V] | 4-7,4 V | idem | stessa fascia [V] | stallo 2,5 A [V] |
| Hiwonder LX-224HV | 20 kg·cm (1,96 N·m) [V, dal rapporto Berkeley] | 5,24 rad/s (300°/s) [V, idem] | circa 12 V | posizione, temperatura, tensione [R] | 26-36 USD [R] | pagina ufficiale non letta (HTTP 429) |
| Dynamixel AX-12A | 1,5 N·m (15,3 kg·cm) a 12 V, 1,5 A [V] | 59 rpm [V] | 9-12 V | posizione, temperatura, carico, tensione [V] | circa 50 USD [R] | protocollo 1.0, risoluzione 0,29° [V] |
| Dynamixel XL430-W250-T | circa 1,5 N·m [R] | — | 12 V | completo | 43-70 USD [R] | e-manual non letto |

Nessun sostituto ha l'ingombro dell'HXT12K: staffe e segmenti delle zampe vanno ridisegnati in ogni
caso.

### Framework di addestramento (D3)

Metadati letti con `gh api` il 25/12/2026, [V] salvo dove indicato.

| Framework | Ultima release o push | Licenza | Requisiti dichiarati | Terreni e sensori | Import del robot | Maturità, esito |
|---|---|---|---|---|---|---|
| **mjlab** (mujocolab) | v1.6.2, 22/12/2026 | Apache-2.0 | training: Linux + NVIDIA Turing o più recente, driver 580+ (o 525+ con l'extra `cu126`, senza GPU Blackwell); Python ≥ 3.11; valutazione anche su macOS e WSL | scale a piramide, scale casuali, heightfield; raycast a griglia e pinhole; RGB-D su GPU | **solo MJCF** | giovane (arXiv 2601.22074), molto attivo; **scelta** |
| **Isaac Lab** | v3.1.0, 19/12/2026 | BSD-3 (Isaac Sim, opzionale, è proprietario) | Python 3.12; Ubuntu 24.04 x86_64, Linux aarch64, Windows 11; NVIDIA Turing+; driver 595.58.03; PyTorch 2.11 + CUDA 13; Newton 1.9.0, Warp 1.20.1 | modulo terrains, ray caster anche su Newton, camere Warp/OptiX/RTX | convertitori URDF e MJCF, USD nativo | maturo ma riscritto a ottobre 2026; **riserva** |
| MuJoCo Playground | v1.1.1, 16/12/2026 | Apache-2.0 | Python 3.12-3.15; CPU (64 mondi) o GPU CUDA 12/13 | nessun task di locomozione su terreno nell'albero 1.x; comando `sysid` | MJCF | scartato per le scale: mancano i task |
| Newton (motore) | v1.9.0, 10/12/2026 | Apache-2.0 | Linux x86-64 e aarch64, Windows, macOS solo CPU; NVIDIA Turing+, driver R580+ | heightfield, camera, IMU, contatto | URDF, MJCF, OpenUSD | è un motore, non un framework RL: si usa tramite Isaac Lab |
| MuJoCo Warp (motore) | v4.2.0, 16/12/2026 | Apache-2.0 | GPU NVIDIA; CPU solo per debug | heightfield, batch renderer | MJCF | base comune di mjlab, Playground e Isaac Lab/Newton |
| Genesis (Genesis World) | v1.7.0, 19/12/2026 | Apache-2.0 | Python ≥ 3.12, < 3.15; backend dichiarati CUDA, **AMD ROCm, Apple Metal, Vulkan** | depth camera, lidar, IMU, contatto negli esempi | URDF, MJCF, USD | unico candidato serio **senza NVIDIA**; sim-to-real per la locomozione meno documentato [S]; terza scelta |
| RSL-RL (libreria PPO) | v6.1.0, 07/12/2026 | BSD-3 [R] (l'API GitHub dà NOASSERTION) | PyTorch | — | — | standard di fatto; usata da mjlab, Isaac Lab, Playground |
| skrl | 2.1.2, 15/11/2026 | MIT | PyTorch o JAX | — | — | valida, non necessaria |
| rl_games | v1.6.5, 20/02/2026 | MIT | PyTorch | — | — | mantenuta; nessun motivo per preferirla |
| Brax | v0.14.2, 15/03/2026 | Apache-2.0 | JAX | — | — | scartato: "no longer being maintained" |
| MJX (JAX) | dentro MuJoCo 4.2.0 | Apache-2.0 | JAX | — | MJCF | scartato: superato da MuJoCo Warp secondo Brax e Playground |
| legged_gym | nessuna release, push 29/05/2025 | BSD-3 [R] | Isaac Gym Preview, Python 3.8 | scale, heightfield | URDF | scartato: simulatore non più sviluppato |
| ManiSkill | v3.0.1, 21/04/2026 | Apache-2.0 | GPU | — | URDF, MJCF | scartato: orientato alla manipolazione |
| ksim (K-Scale) | 0.2.10, 18/08/2025 | MIT | JAX/MJX | — | MJCF | scartato: fermo da oltre un anno, su MJX |
| Open_Duck_Playground | push 11/08/2025 | **nessuna licenza** | vecchio Playground JAX/MJX | piano e terreno ruvido | MJCF | scartato come base; solo riferimento di metodo |

### Precedenti per il modello dei servo e per le policy percettive (D4, D5)

| Lavoro | Robot e servo | Cosa insegna | Livello |
|---|---|---|---|
| Qu et al., arXiv 2412.10628 | SpiderPi, 18 giunti, "no real time joint feedback" | teacher con height map e giunti come informazione privilegiata; student con depth e posa; modello del servo e randomizzazioni non descritti | [V] |
| Jabbour et al., *Closing the Sim-to-Real Gap for Ultra-Low-Cost... Quadruped* (2022) | Petoi Bittle, 8 servo senza encoder, Pi Zero 2W, PyBullet | banda morta di 1° in simulazione; comandi smussati; osservazioni ridotte all'IMU | [V] |
| BAM, Rhoban (ICRA 2025, arXiv 2410.08650) | Dynamixel, Feetech STS3215, Waveshare ST3025, MangDang MD-300-150 | l'attrito dei simulatori è troppo semplice per i servo; identificazione su banco a pendolo; integrazione con mjlab 1.6 | [V] |
| Open Duck Mini v2 | Feetech STS3215, Pi Zero 2W | servo identificati con BAM; task `flat_terrain_backlash`; policy ONNX a 50 Hz | [V] |
| *Impact of Static Friction on Sim2Real*, arXiv 2503.01255 | esapode Saturn Lite, 32 kg | l'actuator network **ha fallito** sulle scale; ha funzionato randomizzare l'attrito statico in [0, 1,2]x | [V] |
| SpiderBot (ERC-BPGC), arXiv 2609.26989 | esapode sotto i 400 $, servo seriali Feetech **con feedback**, 2 DoF per zampa | task `Mjlab-Velocity-Rough-Spiderbot`, policy ONNX, sim-to-real riuscito; Apache-2.0 | [V] |
| extreme-parkour (Cheng et al.) | quadrupede; Isaac Gym, Python 3.8; push 28/11/2023 | depth 106x60 ridotta a 87x58, FOV 87°, clip a 2 m, aggiornata ogni 5 passi di policy; distillazione con 192 ambienti; licenza non standard | [V] |
| "Now You See That", arXiv 2602.06382 | quadrupede; provato anche con RealSense D435i; codice **senza licenza** | depth 30x40 ritagliata a 24x32; teacher con height scan 1,6 x 1,0 m a 5 cm (693 punti); student CNN + GRU 256; 50 Hz; ricetta di rumore depth | [V] |
| StairMaster (arXiv 2606.25765), DPL (arXiv 2510.07152) | — | rumore di stereo matching e ai bordi; depth via ray casting | [R], solo riassunti |
| Miki et al. 2022, Hoeller et al. 2024 | ANYmal | campioni di altezza da mappa di elevazione con belief encoder; mappa 3D | [R], a memoria |

### Runtime di inferenza (D6)

Versioni e wheel letti da PyPI il 25/12/2026 [V].

| Runtime | Versione | Licenza | Wheel Linux aarch64 / x86_64 | Esito |
|---|---|---|---|---|
| **ONNX Runtime** | 1.32.0, 13/11/2026 | MIT | sì / sì, cp311-cp314 | **scelta**: API C++ e Python; formato di SpiderBot, Open Duck, Isaac Lab |
| OpenVINO | 2026.5.1, 09/12/2026 | Apache-2.0 | sì / sì | riserva su x86; i requisiti parlano di Atom con SSE4.2 e, per ARM, di Ubuntu 22.04, non 24.04 [V] |
| LiteRT | 2.5.0, 17/12/2026 | Apache-2.0 | sì / sì | già sul Pi per EfficientDet; scartato: conversione da PyTorch in più |
| ncnn | 20261020 | BSD-3 [R] | sì / sì | scartato: conversione in più |
| ExecuTorch | 1.6.0, 04/11/2026 | BSD [R] | sì / sì | scartato: pensato per mobile, nessun vantaggio per un MLP |

### Controllori classici per esapodi (D7)

Metadati da `gh api` [V]; il contenuto oltre il README non è stato letto salvo dove indicato.

| Progetto | Ultimo push | Licenza | Distro | Hardware | Esito |
|---|---|---|---|---|---|
| **`hexapod_gait`** (questo repository) | in sviluppo | MIT | Jazzy | Hexy | **scelta**: esiste, è testato, prende da OpenSHC la tabella delle andature |
| csiro-robotics/syropod_highlevel_controller (OpenSHC) | 17/06/2021 | CSIRO Open Source (variante BSD/MIT) | ROS 1 Melodic, Noetic | generico, in posizione | completo ma fermo; 187 stelle; **nessun branch o fork ROS 2**; fonte di idee |
| KevinOchs/hexapod_ros | 24/12/2018 | BSD | ROS 1 | Dynamixel | scartato: abbandonato |
| chvmp/champ | master 04/07/2024; branch `ros2` 24/02/2023 | BSD-3 | Humble | quadrupedi | scartato: non esapode, fermo |
| qiayuanl/legged_control | 13/02/2025, archiviato | BSD-3 | ROS 1, OCS2 | quadrupedi a coppia | scartato: richiede controllo di coppia |
| Hiwonder/JetHexa | 14/12/2026 | MIT | ROS 1 (15 file catkin, 0 ament) | Jetson Nano, servo bus | scartato: ROS 1, legato al kit |
| Hiwonder/SpiderPi-Pro | 14/12/2026 | MIT | niente ROS, Python | Pi, servo bus | scartato: niente ROS |
| Freenove Big Hexapod | 07/03/2026 | non standard, non letta | niente ROS, Python | Pi, PCA9685, servo PWM | stessa classe hardware di Hexy; solo piano |
| C00kieMonsta/pi-hexapod (Chica) | 20/12/2026 | MIT | niente ROS, Python | Pi 5, Servo2040, FT5330M PWM, 6 interruttori | esempio utile di contatto e arresto su sovracorrente |
| ariegweomamerie/hexapod_ros2 | 01/10/2026 | MIT | Jazzy, Gazebo Sim 8, ros2_control | solo simulazione | scartato: solo tripod, 5 stelle, un autore |
| Kaneki11-re/Hexapod | 19/12/2026 | Apache-2.0 | Jazzy | solo simulazione | non verificato oltre la descrizione |
| MayankSinghx01/Hexapod | 21/11/2026 | **nessuna** | Humble | 18 AX-12 | scartato: senza licenza (CPG di Hopf a 50 Hz) |
| josuebcc/hexapod-ros2 | 22/12/2026 | MIT | non verificata | Dynamixel, ESP32 | tesi di laurea; codice non letto |
| Rithwik-Ravi/Z.O.E.-Hexapod-ROS2-Navigation | 09/12/2026 | BSD-3 | Humble, Jazzy | ST3215 | non verificato su hardware |
| mike-tr/Hexapod | 19/12/2026 | MIT | "ROS2 integration in progress" | Pi 5 | scartato: incompleto |

## Analisi

### D1. Stato dell'arte per esapodi che salgono scale

Per un esapode piccolo le scale sono state affrontate in due modi.

**Controllo classico.** Usa andature quasi-statiche (il robot è in equilibrio in ogni istante, anche
fermo a metà passo), rileva quando il piede tocca e inclina il corpo come la scala. Il caso meglio
documentato a basso costo è il gruppo CTU di Praga: un PhantomX Mark II con 18 Dynamixel AX-12A
abbassa il piede a piccoli passi e ferma la zampa quando la posizione letta dal servo si scosta da
quella attesa oltre una soglia [V]. Funziona perché l'AX-12 ha un regolatore proporzionale morbido,
e dipende dalla latenza di lettura: 16 ms per servo su Linux, portati a 4 ms con hardware dedicato
[V]. Il metodo **richiede la lettura della posizione**, che Hexy non ha. Scale vere con questo
approccio sono dimostrate su robot grandi con attuatori a coppia (ElSpider 4 Air, alzata 12 cm e
pedata 35 cm [R]); su esapodi piccoli non è stato trovato nulla di verificato.

**Reinforcement learning.** Lo schema che ha funzionato è il *teacher-student*: una prima policy, il
teacher, impara in simulazione vedendo tutto (altezze esatte del terreno, giunti, contatti); una
seconda, lo student, impara a imitarla vedendo solo ciò che il robot reale misura. Il lavoro di
Berkeley lo applica a un Hiwonder SpiderPi "da 600 dollari", "with no real time joint feedback" [V].
I fatti che contano per Hexy:

- Servo **LX-224HV** su bus seriale: 1,96 N·m (20 kg·cm), 5,24 rad/s; robot di circa 2,4 kg;
  Raspberry Pi 4B 4 GB [V, dal rapporto del 2023; il paper sulle scale dice solo "Raspberry Pi"].
- "Senza feedback" ha un motivo preciso: un giro di lettura dei 18 servo sulla seriale condivisa
  "can take multiple seconds" [V]. Ogni servo chiude comunque da sé il proprio anello di posizione,
  come un HXT12K. Sotto questo aspetto Hexy è nella stessa classe.
- Sensori: RealSense L515 per la depth e **T265 per la posa** [V], cioè una camera che fa da sé la
  VIO (odometria visuale-inerziale: posizione e assetto stimati da immagini e IMU). Camera inclinata
  di 30° verso il basso sulle scale [V].
- Azione: 18 angoli di giunto diretti, nessuna andatura predefinita [V]. Frequenza della policy: 25
  Hz nel rapporto del 2023 [V]; il paper sulle scale non la dichiara [R].
- Addestramento in Isaac Gym, 10 ore il teacher e 5 lo student su una RTX TITAN; curriculum con
  alzata da 4,5 a 18 cm e pedata da 30 a 18 cm [V].
- **Scale reali**: Cory 13,5 / 38,1 cm, Soda 9,2 / 45,7 cm, Sutardja 14,0 / 38,1 cm (alzata /
  pedata) [V]. Su 10 prove: in media 6,0 gradini su 7, 7,0 su 7 e 7,6 su 8 in salita [V].
- Fallimenti dichiarati: cadute, blocco sull'ultimo gradino quando la camera non vede più scale,
  perdita di controllo in discesa. **Il tasso di fallimento sale quando la batteria scende da 12 a
  circa 10 V** [V]: la coppia è il margine critico anche con 20 kg·cm.
- **Codice**: nessun link nel paper, nella pagina arXiv, nella tesi del 2025; nessun repository di
  quel gruppo trovato su GitHub [V, ricerca non esaustiva].

Il curriculum arriva a 18 cm in simulazione, ma sul robot vero l'alzata massima provata è 14,0 cm.
Tre condizioni del paper non valgono per Hexy: la coppia (20 kg·cm contro 9,4-13,0), il sensore di
posa (la T265 è fuori produzione [R]; l'IMU della D455 sul Pi non è affidabile) e la forma delle
scale. Con pedate da 38-46 cm il robot sta quasi in piano su una pedata e affronta un gradino alla
volta; su una scala domestica no.

**Misura di realismo dai progetti pubblici del 2026.** Con servo seriali da 15-30 kg·cm, cioè
migliori di quelli di Hexy: rathore (AX-12A, 2,8 kg) dichiara su hardware solo la camminata in piano
a circa 0,2 m/s [V]; Z.O.E. (ST3215 da 30 kg·cm, 5 kg) si dà come obiettivo gradini da **4 cm** e
riporta in simulazione la coppia saturata nel 14 % dei passi già in avanti [V]; Jumper, commerciale,
ha il limite misurato a 3 cm di scala e 5 cm di asperità [V]. Non è stato trovato **nessun esapode
piccolo a servo hobbistici PWM** che salga una scala domestica.

Che cosa chiede ciascun approccio all'hardware:

| Requisito | Classico a ciclo aperto | Classico adattivo (contatto + corpo inclinato) | RL cieco propriocettivo | RL percettivo senza giunti (Berkeley) |
|---|---|---|---|---|
| Posizione dei giunti | no | sì, oppure sensori sui piedi | **sì**, 18 posizioni e velocità | no |
| Contatto del piede | no | **sì** | appreso dalla storia dei giunti | no |
| IMU del corpo | utile | sì (assetto) | **sì** (velocità angolare, gravità) | sì, dentro la VIO |
| Depth camera | no | per pianificare gli appoggi | no | **sì** |
| Stima di posa | no | per scale intere | no | **sì** (VIO) |
| Frequenza di comando | 20-50 Hz | 50-100 Hz, lettura veloce | 50 Hz [V: rathore, Z.O.E., hexapod-drl] | 25 Hz [V] |
| Coppia | quanto basta a stare in piedi | idem, con margine per sollevare il corpo | abbondante: la policy satura | abbondante: vedi il calo a 10 V |
| Dimostrato su scala reale | no | sì con robot grandi; piccoli: non verificato | piccoli: non trovato | **sì, alzata fino a 14 cm** |

"Propriocettivo" significa che la policy sente solo il proprio corpo (giunti, IMU) e non vede il
terreno. Nessuna delle quattro colonne è applicabile a Hexy oggi senza modifiche: le due centrali
vogliono un feedback che non c'è, l'ultima vuole coppia e posa che non ci sono, e tutte, tranne
forse la prima, vogliono i 18 servo aggiornati a ogni ciclo, mentre oggi un giro dura 900 ms.

### D2. Requisiti minimi dei servo e livelli di feedback

**Il conto di coppia** [S, aritmetica nostra, riproducibile con `python3 stima-scale/stima_scale.py`
in [scratch/README.md](scratch/README.md)]. La coppia di stallo è quella alla quale il servo smette
di muoversi. Al giunto del femore, in statica: `coppia [kg·cm] = massa [kg] x quota x braccio [cm]`,
dove quota è la frazione del peso sulla zampa peggiore e braccio è la distanza orizzontale tra
giunto e piede. Tra parentesi la percentuale dello stallo pubblicato (9,4 / 13,0 kg·cm a 4,8 V).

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

Un servo hobbistico regge in continuo una frazione dello stallo: la regola pratica è un quarto o un
terzo, fino al 60 % per pochi istanti [S, regola da modellisti, non un dato del costruttore]. Ne
segue [S]:

- **1,5 kg**: piano sì, con andatura wave o ripple e zampe raccolte (braccio 6-8 cm). Gradino: al
  limite.
- **2,5 kg**: piano solo con wave e zampe raccolte; il tripod porta la zampa centrale al 58-80 %
  dello stallo già a 6 cm di braccio. Gradino: oltre lo stallo.
- **3,5 kg**: anche stare in piedi con le zampe aperte è vicino allo stallo. Nessun gradino.

I soli 18 servo pesano 0,86-0,99 kg [R]. Con telaio, Pi, D455 e batteria, 2-3 kg è il caso più
probabile [S]: va pesato. Limiti del conto: lo stallo non è misurato e le due fonti discordano; sono
trascurati il peso delle zampe, la dinamica e l'attrito degli ingranaggi, che in statica aiuta.

**Il conto geometrico** [S]. Ipotesi: femore 80 mm, tibia 117 mm, coxa 29,4 mm (URDF); estensione
utile al 92 % (181 mm); 35 mm tra anca e fondo del corpo e 50 mm di apertura laterale minima,
entrambe non misurate; corsa dei servo sufficiente, **non verificata**.

- Gradino singolo a corpo orizzontale: con le zampe posteriori quasi tese l'anca arriva a 174 mm da
  terra; l'alzata massima teorica è **139 mm, cioè 0,71 x (femore + tibia)**. Con margine di coppia
  e di equilibrio il valore pratico è 0,4-0,5, cioè **8-10 cm**.
- Scala domestica (alzata 175, pedata 280 mm: pendenza 32°, 330 mm tra un gradino e l'altro lungo la
  scala). Un passo per gradino chiede una corsa di 330 mm: con la coxa a ±45° ne sono disponibili
  289 (manca il 13 %), a ±60° 354, ma a quell'angolo le zampe vicine si scontrano. Due passi per
  gradino entrano, con un margine del 9 %: sulla carta è al limite, in pratica non c'è margine per
  errori di posa, flessione e scivolamento.
- Il modello "un passo per pedata" è severo e non vale per le pedate lunghe: su quelle di Berkeley
  (380-460 mm) il robot fa più passi per pedata e il vincolo è l'alzata, non la corsa.

**Confronto con i robot noti.** L'indice coppia / peso è lo stallo diviso la massa, in cm: il
braccio al quale una sola zampa reggerebbe tutto il peso [S]. È grossolano: ignora la lunghezza
delle zampe e la tensione reale.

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
| Hexy con ST3215 12 V, 3,7 kg | 8,1 cm | — |
| Hexy con LX-224HV, 2,7 kg | 7,4 cm | — |

A 2,5 kg Hexy sta sotto il robot che dichiara solo la camminata in piano. Con le ST3215 a 2,7 kg
passerebbe sopra lo SpiderPi.

**Che cosa si può fare, per livello di feedback.**

| Livello | Hardware | Cosa permette | Cosa non permette |
|---|---|---|---|
| 0. Nessuno (oggi) | HXT12K in PWM | camminata in piano a ciclo aperto; policy RL "senza giunti" solo se c'è una posa esterna | sapere se un piede ha toccato, se un servo è in stallo, dove sono i giunti |
| 1. IMU del corpo | un IMU esterno | livellare il corpo, rilevare il ribaltamento, VIO, osservazioni di una policy | contatto |
| 2. Contatto sul piede | 6 interruttori o FSR | andatura adattiva: scendere finché tocca; rilevare il vuoto | carico, stallo |
| 3. Corrente per zampa | 6 shunt, per esempio 2 INA3221 a 3 canali | contatto e sovraccarico per zampa; arresto di sicurezza | quale dei tre giunti |
| 4. Posizione dal potenziometro | un filo sul cursore del potenziometro di ogni servo, 18 canali ADC | posizione reale; errore di posizione come stima di coppia (metodo CTU) | garanzia; rumore; lavoro su 18 servo |
| 5. Servo seriali | sostituzione dei 18 servo | posizione, velocità, carico, tensione, temperatura; RL propriocettivo | — |

**Senza feedback di coppia** si arriva fino al livello 2-3: il contatto si rileva con un
interruttore (è ciò che OpenSHC si aspetta su `/tip_states` [V], ed è ciò che fa un progetto del
2026 con servo PWM, che blocca il robot anche su sovracorrente [V]) oppure dalla corrente della
zampa, che va filtrata per distinguere il picco di accelerazione dal contatto [R]. **Senza feedback
di posizione** restano due vie: il ciclo aperto, che basta per il piano e per asperità più basse
dell'altezza del passo, e la policy "senza giunti" alla Berkeley, che però sposta il requisito su
coppia abbondante e su una posa affidabile. Il livello 4 è documentato solo da hobbisti [R], e su un
servo digitale con banda morta di 4 µs l'errore sotto carico è più piccolo che su un AX-12, quindi
il segnale è peggiore [S]: va provato su un servo solo prima di aprirne diciotto.

**Sostituzione.** I servo seriali da 20-30 kg·cm a 12 V costano nell'ordine di 300-400 dollari per
18 pezzi [S, da prezzi V e R] e danno posizione, carico e tensione. Il costo vero è il resto: staffe
e segmenti da ridisegnare, alimentazione da 5 V a 12 V (3S LiPo), le due PCA9685 fuori dal progetto,
rig, URDF e nodo servo da aggiornare. Le ST3215 arrivano a 1 Mbps [V] e hanno lettura sincrona [R]:
che 18 servo si leggano a 50 Hz va provato con tre pezzi prima di comprarne diciotto, perché
Berkeley, sulla scheda Hiwonder, dichiara secondi per un giro [V].

### D3. Framework di addestramento

Tre fatti correggono la ricerca preliminare. Primo: **Isaac Lab non richiede più una GPU RTX**.
Isaac Lab 3.x (3.0 il 20/10/2026, 3.1.0 il 19/12/2026) installa Newton come motore di default senza
Isaac Sim: "Headless Newton simulation does not require RTX hardware"; basta una NVIDIA Turing o più
recente. Il percorso Isaac Sim/Kit (RTX, 16 GB di VRAM, 32 GB di RAM) è deprecato in 3.1 e in
rimozione in 3.2 [V]. Secondo: **MuJoCo Playground 1.x non è più basato su JAX/MJX/Brax**: è
costruito su `reaf-sim`, MuJoCo Warp e RSL-RL; gli ambienti JAX del 2025 sono in `rss2025/` e non
vanno più su PyPI dopo la 0.2.0; Brax "is no longer being maintained"; e l'albero 1.1 non ha task di
locomozione su terreno [V]. Terzo: **Newton è la base comune**: Newton 1.9.0 è un progetto Linux
Foundation (Disney Research, Google DeepMind, NVIDIA) e MuJoCo Warp è uno dei suoi solver [V]. Isaac
Lab (`physics=newton_mjwarp`), mjlab e Playground girano oggi sulla stessa fisica: si sceglie il
framework, non il motore.

**mjlab 1.6** è il candidato migliore per un robot custom piccolo. Ha ciò che serve a Hexy, letto
nella documentazione [V]: terreni a scale (`BoxPyramidStairsTerrainCfg`, scale invertite, alzate
casuali, "open stairs", heightfield) con curriculum a griglia; `RayCastSensorCfg` a griglia (height
scan) o pinhole ("analogous to a depth camera"), `CameraSensor` RGB-D su GPU,
`TerrainHeightSensorCfg` per i piedi; attuatori `BuiltinPositionActuator`, `DcMotorActuator` (curva
coppia-velocità lineare), `BuiltinDcMotorActuator` (modello elettrico con PID interno, attrito
LuGre, termica), `LearnedMlpActuator`, e un ritardo configurabile su qualunque attuatore;
l'integrazione con BAM ("BAM is compatible with mjlab 1.6"). Tra i progetti elencati c'è
**SpiderBot**, un esapode open-source sotto i 400 $ addestrato in mjlab e portato sul reale, con il
repository Apache-2.0 [V]. Attenzione: SpiderBot ha servo seriali con feedback e 2 DoF per zampa,
non è il caso di Hexy.

Perché mjlab prima di Isaac Lab, a parità di fisica: un solo file MJCF (il formato di descrizione
del robot di MuJoCo) serve a training, a rifare la prova su CPU in MuJoCo, all'identificazione BAM e
alla visualizzazione; le dipendenze sono minime (`uv`, niente Omniverse); esiste un esapode da cui
partire; e la migrazione verso Isaac Lab resta economica perché l'API dei manager è la stessa per
costruzione [S sul costo]. **Isaac Lab 3.1** è la riserva: stessa fisica, stesso RSL-RL, USD nativo,
ma tre backend, una API "MDP2" sperimentale e un percorso in rimozione: chi parte oggi scrive su un
bersaglio mobile.

**Quale GPU.** Nessuna fonte primaria pubblica il consumo di VRAM per numero di ambienti: le
capacità nella tabella sono [S], da confermare con il benchmark sul task di SpiderBot. Unico
indizio: l'issue mjlab #753 parla di "~4GB persistent VRAM overhead" per una randomizzazione [R,
letto solo il titolo].

| Caso | Cosa funziona | Nota |
|---|---|---|
| Nessuna GPU NVIDIA, o Pascal (GTX 10xx) e precedenti | mjlab, Isaac Lab e Newton **non** si addestrano [V: "Turing or newer"]. Restano Genesis su Vulkan/ROCm/Metal (dichiarato, non provato), Playground su CPU con 64 mondi (dimostrativo), i notebook Colab di mjlab e Playground | Colab e cloud chiedono un account e forse un costo: decisione del proprietario |
| GTX 16xx (Turing, 4-6 GB) | rientra nel requisito [S, dedotto, non provato]; policy cieca con 512-1024 ambienti [S] | lento ma sufficiente per iniziare |
| 8 GB (RTX 2060S, 3060 Ti, 4060) | policy cieca e teacher con height scan a 2048-4096 ambienti [S]; student depth a bassa risoluzione con poche centinaia [S] | extreme-parkour distilla la depth con 192 ambienti [V]: il numero basso è normale |
| 12-16 GB (RTX 3060 12 GB, 4070, 4080) | tutto il percorso, depth compresa, con margine [S] | fascia consigliata |
| 24 GB (3090, 4090) | tutto, anche il vecchio percorso Isaac Sim RTX (minimo 16 GB [V]) | non necessario per Hexy |

RTX serve solo al rendering RTX/OptiX; la depth si ottiene anche con il raycast pinhole o con il
renderer Warp [V]. Per il training mjlab vuole Linux; Isaac Lab accetta anche Windows 11 [V]. In
container conta il driver dell'host (580+; 595.58 per Isaac Lab 3.1), non quello dell'immagine [S].

Limiti noti di mjlab: la FAQ avverte di NaN in training e chiama MuJoCo Warp "still in beta" [V]; le
issue 784 (il robot penetra il terreno per overflow del buffer dei contatti a 2048/4096 ambienti) e
782 (memoria con i terreni) sono chiuse [V, solo titoli], ma un esapode su scale ha molti più
contatti di un bipede; la 1.6.2 è uscita solo per limitare `torch<2.16` [V], quindi le versioni
vanno fissate con `uv.lock`. E non è stato trovato **nessun esempio pubblico di RL con servo PWM
hobbistici senza feedback** su questi framework: i due precedenti usano Isaac Gym e PyBullet.

### D4. Modellazione dei servo e domain randomization

Il servo è il punto più debole di tutto il progetto RL. Il *sim-to-real* (far funzionare sul robot
una policy nata in simulazione) riesce solo se il servo simulato sbaglia come quello vero. L'HXT12K
è una scatola chiusa: regolatore interno ignoto, velocità e coppia limitate, banda morta, gioco,
ritardo, e nessuna misura per verificarli dal robot.

| Effetto | Modello in simulazione | Come ottenere il numero |
|---|---|---|
| PD interno ignoto | `<position kp kv>` di MuJoCo, oppure `BamActuatorCfg` o `BuiltinDcMotorActuator` con PID interno | fit sulla risposta al gradino; randomizzare kp ±30 % [S] |
| Limite di velocità (0,17-0,20 s/60°, non misurato) | `DcMotorActuator`, oppure limite di rampa sul target | gradino da 60° a vuoto e sotto carico |
| Limite di coppia (9,4-13 kg·cm, cioè 0,92-1,27 N·m, non misurato) | `effort_limit` / `forcerange` | braccio + bilancia, a 5 V veri sotto carico |
| Quantizzazione e banda morta | arrotondamento dell'azione | passo del PCA9685: 4,88 µs, circa 0,52° [S, calcolo]; banda morta da rampa lenta |
| Gioco (backlash) | task dedicato, come Open Duck [R: il loro MJCF non è stato letto] | encoder esterno, inversione lenta del verso |
| Ritardo | `delay_min_lag`, `delay_max_lag` di mjlab | tempo morto tra comando e primo movimento; il PCA9685 aggiorna a confine di ciclo, fino a 20 ms solo per quello [S] |
| Attrito | `frictionloss`, `damping`, `armature`; meglio i modelli BAM | banco a pendolo |
| Caduta di tensione con 18 servo sotto sforzo | randomizzare verso il basso coppia e velocità massime | tensione sul bus durante la camminata |

Il valore di 0,52° per passo presuppone che la mappa attuale 0-180° su 650-2350 µs sia quella vera.
[doc/servos.md](../../doc/servos.md) riporta però una fonte che dà al servo 90° di corsa su
1100-1900 µs [R]: se è così, cambiano scala, quantizzazione e angoli raggiungibili, e il modello va
rifatto dopo la prova al banco.

**Identificazione** (ricavare i parametri del modello da misure) di un HXT12K. Serve la posizione
vera dell'albero, che il servo non dà. Tre strade, in ordine di rapporto tra costo e informazione
[S]:

1. **Encoder magnetico esterno** (tipo AS5600, 12 bit, I2C) con magnete sull'asse, letto a circa 1
   kHz da un microcontrollore che genera anche il PWM, così comando e misura hanno lo stesso
   orologio. È il banco che BAM richiede: bracci di lunghezze diverse, masse note, supporto rigido,
   oscillazione libera di ±90°, traiettorie da 6 s [V]. Limite: BAM presume nota la legge di
   controllo del firmware e una delle traiettorie richiede di togliere coppia; su un servo chiuso il
   guadagno va trattato come parametro da identificare [S]. Il precedente più vicino è il MangDang
   MD-300-150, "identified in voltage (PWM) position control" [V].
2. **Presa sul potenziometro interno**, letta da un ADC. Costa quasi nulla e, replicata sui 18
   servo, diventa feedback di posizione permanente (livello 4 di D2). Richiede di aprire i servo.
3. **Camera**: telefono a 240 fps, marcatore sulla squadretta, LED acceso dallo stesso segnale del
   comando. Risoluzione di 4,2 ms: basta per tempo morto, velocità massima e sovraelongazione, non
   per l'attrito.

Per tutte: coppia e **corrente di stallo** con bilancia e shunt. Stima del lavoro: 1-2 giorni con un
servo di scorta [S]. I servo hobbistici si scaldano e cambiano comportamento: un'identificazione a
freddo vale poco.

**Osservazioni senza giunti.** Schema che i due precedenti rendono credibile [S, composizione
nostra]: lo student osserva gravità proiettata e velocità angolare dall'IMU, comando di velocità,
**storia delle ultime azioni** (surrogato della posizione dei giunti) e fase dell'andatura; il
teacher, o il solo critic (la rete che in addestramento valuta le azioni, e che può vedere più
dell'attore), vede giunti veri, contatti e height scan. Serve memoria (GRU o storia impilata).
Conseguenza dura: **senza un IMU affidabile non c'è nessuna osservazione propriocettiva**, e quello
della D455 sul Pi non lo è.

**Domain randomization** (variare a caso in simulazione i parametri incerti, perché la policy non si
adatti a un solo valore). Per Hexy [S, lista ricavata dai lavori citati]: guadagno, coppia e
velocità massime del servo; ritardo totale (20-60 ms); banda morta; gioco; attrito statico, ampio
come nel lavoro Saturn Lite; zero di ogni giunto (±2-3°: segni e zeri non sono ancora misurati);
massa e baricentro; attrito piede-terreno; spinte esterne; rumore e bias dell'IMU; tensione di
alimentazione. Va allargata per gradi: un paper del 2026 sostiene che troppa randomizzazione può
impedire l'apprendimento (arXiv 2606.02636) [R, non letto]. L'actuator network (una rete che impara
il servo dai dati) è da escludere: chiede dati di coppia o posizione dal robot intero, e su un
esapode ha comunque fallito sulle scale [V].

Il modello deve contenere l'indice coppia / peso vero di Hexy, altrimenti la policy impara movimenti
che il robot non regge. **Nessuna policy compensa una coppia che manca.**

### D5. Policy percettive

Lo schema consolidato è un teacher con *height scan* privilegiato (una griglia di altezze esatte del
terreno attorno al robot, che solo il simulatore conosce), poi uno student distillato su ciò che la
camera vede davvero. Lo student può ricevere due cose diverse:

| Criterio | Depth grezza | Griglia di altezze (heightmap) |
|---|---|---|
| Dipende dalla localizzazione | no | sì |
| Calcolo a bordo | CNN a 10-30 Hz | costruzione della mappa in un altro nodo + MLP |
| Sim-to-real | difficile: va simulato il rumore stereo | più facile: rumore geometrico semplice |
| Vede sotto e dietro il corpo | no, serve memoria | sì, se la mappa persiste |
| Riuso per pianificazione | no | sì |

Per Hexy la scelta è: prima uno student su **griglia di altezze** costruita fuori dalla policy, poi,
solo se serve, la depth grezza con un encoder CNN piccolo aggiornato a 10 Hz. Due ragioni. La prima:
gli appoggi cadono nella zona cieca della D455 (min-Z di 350 mm a 848x480 secondo l'area B; la nota
di quest'area riportava 0,4-0,5 m [R]), quindi una memoria del terreno serve comunque, e l'area C la
costruisce già come mappa di elevazione robot-centrica. La seconda: la stessa mappa serve a
navigazione e decisione. Il prezzo è la dipendenza dall'odometria, che su questo robot è incerta. La
griglia indicativa è 1,6 x 1,0 m a 5 cm, a 10 Hz o più [V per la griglia del lavoro di riferimento;
S per l'applicazione a Hexy].

Sui numeri di Berkeley le due note non coincidono: il paper dice che lo student prende una depth di
320x240 [V, riletto oggi nell'HTML del paper], la tesi del 2025 che la depth è ridotta a 32x24 [V
secondo la nota, non riletto]. Le due cifre possono descrivere lo stesso segnale prima e dopo la
riduzione; non è stato verificato. In ogni caso il costo di calcolo di quello schema sta nella stima
di posa, non nella rete.

**Rumore di una stereo camera.** La ricetta più completa è in arXiv 2602.06382 [V], provata anche
con una D435i e da adattare alla D455:

- all'inizio dell'episodio: scala degli intrinseci U(0,90-1,10), offset degli estrinseci di ±5 cm e
  ±0,10 rad, ritardo di osservazione di 2-4 frame;
- per frame: coerenza stereo con soglia U(0,05-0,20) che invalida i pixel (i buchi), convoluzione
  casuale 3x3, rumore gaussiano dipendente dalla distanza σ(d) = |c0 + c1·d + c2·d²|, rumore di
  Perlin, pixel morti e saturi con probabilità 0,001, clip a 0,3-2,0 m, ritaglio dei bordi.

In mjlab la depth pulita viene dal raycast pinhole o da `CameraSensor`, e queste trasformazioni si
applicano come rumore dell'osservazione [S]. La camera sul Pi va a 30 Hz misurati: aggiornare la
depth ogni 5 passi di una policy a 50 Hz, come extreme-parkour [V], lascia margine.

Controindicazioni: nessun lavoro trovato usa una D455 su un robot di questa taglia; il precedente
esapode usa due camere, depth e tracking; il codice di riferimento ha licenze assenti o non standard
(Now_You_See_That, Open_Duck_Playground, extreme-parkour), quindi si legge ma non si copia, dato che
un uso commerciale non è escluso.

### D6. Deploy su CPU e frequenza di controllo

**ONNX Runtime 1.32.0, CPU execution provider, un thread.** ONNX è il formato di scambio in cui si
esporta la rete addestrata; il runtime la esegue senza PyTorch. Esiste la wheel cp312 aarch64 per il
container Ubuntu 24.04 [V]. OpenVINO resta una riserva solo su x86: per un MLP la differenza tra
runtime è irrilevante, e usare ONNX Runtime ovunque evita la questione delle istruzioni AVX sui
LattePanda (N4100 e N5105 non le avrebbero [R, non verificato su Intel ARK]; che OpenVINO 2026
richieda AVX2 **non è confermato**: la pagina dei requisiti parla ancora di Atom con SSE4.2 [V]).

**Misura nostra** sul Raspberry Pi 4 Model B Rev 1.4 (8 GB) del robot, 25 dicembre 2026: kernel
6.12.119, governor `ondemand`, Python 3.11.2, `onnxruntime` 1.32.0, `onnx` 1.24.0, `numpy` 2.4.6.
Stack del robot acceso (container `hexapod` con camera, joypad e bridge, circa il 54 % di un core),
carico medio 3,3 all'inizio, temperatura da 58,9 a 63,7 °C, nessun throttling. 20 000 inferenze per
gli MLP e 5 000 per la CNN, dopo 500 di riscaldamento. Comandi e script in
[scratch/README.md](scratch/README.md).

| Modello | Thread | Mediana | 99 % | 99,9 % | Massimo |
|---|---:|---:|---:|---:|---:|
| MLP 60 → 256×3 → 18 | 1 | 0,41 ms | 1,29 ms | 2,43 ms | 8,36 ms |
| MLP 60 → 512×3 → 18 | 1 | 1,21 ms | 3,15 ms | 6,58 ms | 14,46 ms |
| CNN depth 58×87 → 128 | 1 | 2,66 ms | 4,76 ms | 5,42 ms | 10,69 ms |
| MLP 60 → 256×3 → 18 | 2 | 0,41 ms | 1,49 ms | 4,88 ms | 9,95 ms |
| MLP 60 → 512×3 → 18 | 2 | 1,38 ms | 5,61 ms | 10,86 ms | 22,72 ms |
| CNN depth 58×87 → 128 | 2 | 2,60 ms | 6,57 ms | 10,24 ms | 13,18 ms |

Che cosa dice: a 50 Hz il periodo è 20 ms; su un thread, MLP da 256 e CNN insieme stanno sotto i 7
ms al 99 %, quindi **il Pi 4 regge l'inferenza di una policy percettiva piccola a 50 Hz**. Due
thread non aiutano e peggiorano le code. I massimi tra 8 e 23 ms sono il jitter di un kernel non
real-time sotto carico: ogni tanto un ciclo salterebbe, e il ciclo di controllo deve tollerarlo.
Rispetto al criterio proposto prima della misura (99 % dell'MLP sotto 2 ms, della CNN sotto 20 ms
[S]) l'MLP da 256 passa, quello da 512 no (3,15 ms).

Limiti dichiarati: una sola esecuzione; pesi casuali, quindi si misura il tempo e non una policy
vera; Python 3.11 dell'host, non il 3.12 del container; nulla sul costo di preparare l'osservazione
(depth ridotta, mappa di altezze), né su un LattePanda, né con SLAM o mappa di elevazione accesi.

**Frequenza raggiungibile.** 50 Hz è il valore sensato: il servo legge un nuovo target ogni 20 ms,
quindi una policy più veloce non ha effetto [S]; è il valore di Open Duck e di "Now You See That"
[V]. Berkeley usa 25 Hz [V] e, con servo da circa 300°/s, 25 Hz è difendibile: si decide dopo
l'identificazione. **Il collo di bottiglia non è l'inferenza ma lo strato servo.** Oggi scrive un
motore per tick: 900 ms per un giro dei 18 a 50 ms; anche a 5 ms un giro dura 100 ms, misurato
contro schede simulate [V, [doc/servos.md](../../doc/servos.md)]. Va riscritto per aggiornare i 18
canali a ogni ciclo, con una transazione I2C per scheda; la stima per quella scrittura è 2-4 ms a
400 kHz [S], da misurare. È un cambiamento di ciò che l'hardware fa fisicamente (tutti i servo
partono insieme): si decide al banco, dopo aver controllato l'alimentatore. Anche il limite di 30°/s
per giunto è incompatibile con una policy e va ripensato, non rimosso. Per un nodo C++20 non è stato
verificato che il port `onnxruntime` di vcpkg compili per arm64-linux alla baseline fissata.

### D7. Controllore classico su ROS 2 come base e fallback

**Non esiste un controllore classico per esapodi mantenuto su ROS 2 che valga come base** [V,
ricerca per parole chiave]. OpenSHC, il più completo, è fermo al 17/06/2021 su ROS 1; ha solo i
branch `master`, `feature/deadman`, `feature/wheels` e due bugfix; i 40 fork più recenti non
mostrano un port, e le ricerche "openshc ros2" e "syropod ros2" danno zero risultati [V]. Portarlo a
Jazzy sarebbe un lavoro di settimane [S] per ottenere funzioni che senza feedback non si usano: si
aspetta `JointState` di ritorno dai giunti, e la sua modalità per terreno irregolare vuole dati alla
punta della zampa su `/tip_states` (la issue 16, "Touchdown detection and Rough terrain mode", è
aperta dal 2021 senza risposta) [V]. I repository ROS 2 del 2026 sono progetti individuali, quasi
tutti solo in simulazione e solo tripod.

Si tiene quindi **`hexapod_gait`**, che ha già tre andature, garanzie verificate dai test (nessun
piede che striscia o salta, arresto con tutti i piedi a terra) e pubblica `gait/state` a 50 Hz. Oggi
non muove nessun servo: manca il nodo che porta `gait/state` alla cinematica inversa di
`hexapod_model` e poi a `joint_command`. Due fatti dello stato attuale pesano [V,
[doc/gait.md](../../doc/gait.md)]: al 100 % i giunti del rig girano fino a circa 750°/s in avanti e
960°/s di lato, mentre il robot ammette 30°/s; e la velocità a vuoto pubblicata dell'HXT12K a 4,8 V
è 300-353°/s [R]. Quindi, anche con lo strato servo riscritto, l'andatura a piena velocità resta
oltre il servo e va rallentata [S].

Da OpenSHC si riprendono le idee, nell'ordine: stima del piano di cammino dai piedi in appoggio;
compensazione di assetto con IMU; discesa del piede fino al contatto; ammettenza (cedevolezza
virtuale) quando ci sarà una misura di carico. La licenza CSIRO permette redistribuzione e modifica
con nota di copyright [V, letta solo la prima parte]: va riletta per intero prima di copiare codice.

Il ruolo del controllore classico è triplo: validare l'hardware nelle fasi 0-2, essere il
comportamento sicuro al quale tornare quando la policy viene fermata, e generare in simulazione le
andature di riferimento. Passa dallo stesso cancello (`MotionGate`, `MotionHold`) di qualunque altra
sorgente di `joint_command`.

### D8. Percorso incrementale con criteri misurabili

Quattro fasi più una fase zero di banco. Le prime due si fanno con i servo attuali; la terza decide,
con numeri misurati, se i servo vanno sostituiti; la quarta li presuppone quasi certamente
sostituiti. **Le soglie sono proposte [S]**, non vengono da una norma, e vanno confermate dopo la
fase zero.

| Fase | Obiettivo | Prerequisiti hardware | Criterio di passaggio |
|---|---|---|---|
| 0. Banco | conoscere il robot | bilancia, amperometro, alimentatore noto, un servo di scorta | massa misurata; corsa e impulsi dei servo misurati; coppia e corrente di stallo di un servo misurate; segni e zeri dei 18 giunti con errore sotto 2°; 18 servo aggiornati a **50 Hz** con il 99 % degli intervalli entro 25 ms; `gait/state` → IK → `joint_command` collegato |
| 1. Piano | camminare davvero | IMU esterno rigido col corpo | 10 m in linea retta, **10 prove su 10 senza cadute**; wave e ripple a 5 cm/s o più; deriva laterale sotto il 10 % del percorso senza correzione; rollio e beccheggio RMS sotto 3°; dopo 10 minuti nessun servo oltre 60 °C sulla cassa; picco di corrente sotto il 70 % dell'alimentatore |
| 2. Irregolare | adattarsi al terreno | 6 sensori di contatto; meglio anche la corrente per zampa | ostacoli sparsi alti 2, poi 3, poi 4 cm (10-20 % della zampa) e rampa di 10°, poi 15°; **9 traversate su 10** di un percorso di 2 m per ogni livello; contatto rilevato nel 95 % dei passi entro 60 ms; falsi contatti sotto il 2 %; rollio e beccheggio RMS sotto 5° |
| 3. Gradino singolo | salire e scendere | come la 2; corrente per zampa obbligatoria; depth camera per vedere il bordo, oppure ricerca a tatto | altezze 3, 6, 9, 12 cm in sequenza; **9 su 10** in salita e in discesa prima di alzare; nessuna zampa oltre il 70 % della corrente di stallo per più di 1 s; nessun arresto per sovracorrente |
| 4. Scala | più gradini di fila | servo da 20-30 kg·cm con feedback, salvo massa sotto 1,5 kg; stima di posa; mappa di elevazione | prima 3 gradini, poi una rampa di 7 o più, con alzata pari a quella superata in fase 3 e pedata di 28 cm o più; **8 su 10** senza intervento; zero cadute all'indietro; discesa provata a parte; sempre con cavo di sicurezza |

**Cancello tra 3 e 4.** Alla fine della fase 0 il conto di D2 si rifà con massa e coppia misurate.
Se la coppia di salita (quota 0,5, braccio 10 cm) supera il 60 % dello stallo misurato, la fase 3 si
ferma all'altezza che i servo reggono e la fase 4 richiede la sostituzione. Con i dati pubblicati
questo succede a 2,5 e a 3,5 kg con entrambe le cifre di stallo; a 1,5 kg succede con 9,4 kg·cm (80
%) e non con 13,0 (58 %, appena sotto la soglia).

**Dove entra il reinforcement learning.** Le fasi 1 e 2 si fanno con il controllo classico. In
parallelo, senza toccare il robot, procede la simulazione, con un criterio di uscita per passo [S]:

1. MJCF di Hexy con masse misurate; le andature di `hexapod_gait` + IK riprodotte in MuJoCo su CPU.
2. Banco di identificazione su un HXT12K: il modello deve riprodurre gradino e pendolo.
3. Policy cieca in piano, osservazioni senza giunti; verifica in MuJoCo su CPU; poi robot reale
   sospeso.
4. Terreno ruvido e gradini bassi con teacher privilegiato.
5. Student percettivo: griglia di altezze, poi eventualmente depth.

Dalla fase 3 in su una policy addestrata in simulazione è l'unica via dimostrata su un robot di
questa taglia. Le prove su gradini richiedono un arresto su sovracorrente, che oggi non esiste; e
sulle scale non si toglie mai il PWM, perché un robot senza coppia cade all'indietro.

**Obiettivo realistico.** Primo traguardo: scale con alzata di 12-14 cm, come Berkeley. La scala
domestica da 17-19 cm richiede con buona probabilità zampe più lunghe: femore + tibia di almeno 250
mm porterebbe il limite teorico a corpo orizzontale a circa 18 cm [S], alzando la coppia richiesta
in proporzione.

## Raccomandazione

**Tenere `hexapod_gait` come controllore classico e portarlo ai servo; addestrare con mjlab 1.6 +
RSL-RL su un MJCF derivato dall'URDF; modellare i servo con BAM o `DcMotorActuator` dopo
un'identificazione al banco; esportare in ONNX ed eseguire a bordo con ONNX Runtime a 50 Hz su un
thread.** Riserva: Isaac Lab 3.1 con `physics=newton_mjwarp`. Senza GPU NVIDIA Turing o successiva:
Colab per iniziare, oppure Genesis, entrambi non provati. Prima di tutto questo, in ordine:
riscrivere lo strato servo, montare un IMU esterno, sei contatti ai piedi e la misura di corrente
sul microcontrollore previsto per il basso livello. Sono utili in ogni scenario, anche se i servo
cambiano.

### Conclusione per casi

Coppia di salita con metà del peso su una zampa e braccio di 10 cm, e quanta parte dello stallo
impegna [S, stessa formula di D2; le colonne dei servo seriali sono un calcolo nostro sulle coppie
[V] della tabella dei servo].

| Massa in ordine di marcia | Coppia di salita | HXT12K (9,4 / 13,0 kg·cm) | LX-224HV (20 kg·cm) | ST3215 12 V (30 kg·cm) |
|---|---|---|---|---|
| 1,5 kg | 7,5 kg·cm | 80 / 58 % | 38 % | 25 % |
| 2,5 kg | 12,5 kg·cm | 133 / 96 % | 63 % | 42 % |
| 3,5 kg | 17,5 kg·cm | 186 / 135 % | 88 % | 58 % |

Con la soglia del 60 %, la massa massima che regge quella posa è 1,13-1,56 kg con gli HXT12K, 2,4 kg
con 20 kg·cm e 3,6 kg con 30 kg·cm [S]. Il valore di 2,4 kg coincide con la massa dello SpiderPi,
che infatti peggiora appena la batteria scende. La sostituzione cambia anche la massa: il conto va
rifatto con il robot ricostruito.

| Alzata | Servo attuali, 1,5 kg | Servo attuali, 2,5 kg | Servo attuali, 3,5 kg | Servo seriali con feedback, 20-30 kg·cm |
|---|---|---|---|---|
| sotto 10 cm | al limite: da provare come gradino singolo (fase 3), non come scala | fuori portata per coppia | fuori portata; anche il piano è critico | plausibile, non dimostrato: i progetti pubblici con questi servo dichiarano 3-4 cm |
| 10-14 cm | geometria possibile sulla carta (limite teorico 139 mm), coppia senza margine: improbabile | fuori portata | fuori portata | **l'unica fascia dimostrata** (Berkeley, 20 kg·cm, 2,4 kg, pedate 38-46 cm); primo traguardo realistico; con pedate domestiche più corte nessuno l'ha mostrato |
| 16-19 cm (scala domestica) | fuori portata: oltre il limite geometrico a corpo orizzontale, 9 % di margine a corpo inclinato | fuori portata | fuori portata | fuori portata **con queste zampe**: servono femore + tibia di almeno 250 mm, che alzano la coppia in proporzione; nessun esapode piccolo l'ha dimostrato |

Tutte le celle sono [S]. In nessun caso plausibile i servo attuali portano Hexy su una scala; nel
caso più favorevole (1,5 kg, stallo vero a 13,0 kg·cm) si arriva a un gradino basso.

### Che cosa misurare per chiudere la questione

Cinque misure, tutte da fase 0; le prime due richiedono dieci minuti.

1. **Massa in ordine di marcia**, con batteria e camera, su una bilancia da cucina. È il dato che
   sposta di più la tabella.
2. **Alzata e pedata della scala bersaglio**, in millimetri, più materiale del gradino, e lunghezza
   e larghezza del corpo (decidono se il robot sta su una pedata).
3. **Coppia e corrente di stallo di un HXT12K**: braccio di 10 cm sull'albero, servo alimentato a 5
   V veri, comando fisso a 90°, pesi da 0,2 kg in su; annotare il peso al quale il braccio cede di
   5°, con un amperometro in serie. Leggere anche l'etichetta del servo: potrebbero esistere due
   versioni sotto lo stesso nome [R].
4. **Corsa meccanica e campo di impulso** di un servo smontato, secondo la lista di
   [doc/servos.md](../../doc/servos.md). Se la corsa è 90° e non 180°, il conto geometrico qui sopra
   peggiora ancora.
5. **La decisione sui servo**: se sostituirli è accettabile, e con che spesa.

Regola di lettura: `massa x 0,5 x 10 cm` diviso lo stallo misurato. Sotto il 60 % si prosegue con la
fase 3 fino all'altezza che la corrente consente; sopra, la fase 4 passa per la sostituzione. Se
l'alzata misurata supera 14 cm, la scala di casa è un progetto di riprogettazione delle zampe, non
di software.

### Vincoli per le altre aree

- **Strato servo**: 18 giunti a 50 Hz, una transazione I2C per scheda. Prerequisito di tutto.
- **IMU esterno** rigido col corpo, letto a 50 Hz o più: senza, né assetto né policy.
- **Percezione e terreno**: mappa di elevazione robot-centrica di circa 1,6 x 1,0 m a 5 cm, a 10 Hz
  o più, con odometria; oppure depth ridotta a circa 87x58 a 10 Hz o più, clip a 2 m.
- **Formati**: un MJCF di Hexy come artefatto di prima classe, ottenuto dall'URDF, con masse e
  inerzie misurate. Quelle attuali sono segnaposto.
- **Host di training**: Linux, NVIDIA Turing o successiva, driver ≥ 580, Python ≥ 3.11, `torch <
  2.16`.
- **Sicurezza**: arresto su sovracorrente prima di qualunque gradino; la policy pubblica su
  `joint_command` attraverso `MotionGate`; l'inferenza resta a bordo.

## Rischi e incognite

| Rischio o incognita | Perché conta | Come verificarlo |
|---|---|---|
| Coppia di stallo dell'HXT12K non misurata, fonti discordi (9,4 e 12,96 kg·cm) | tutta la conclusione per casi poggia su questo numero | misura 3 qui sopra |
| Massa ignota | sposta il verdetto da "gradino basso possibile" a "nemmeno il piano" | misura 1 |
| Corsa reale forse di 90° su 1100-1900 µs [R] | il conto geometrico assume corsa sufficiente; la quantizzazione di 0,52° assume 180° | misura 4 |
| Le soglie del percorso e la regola "un terzo dello stallo" sono [S] | i criteri di fase possono essere troppo severi o troppo larghi | rivederle alla fine della fase 0 |
| Il risultato di Berkeley non è stato replicato con codice pubblico | si parte da un paper, non da un repository | provare prima il task `Mjlab-Velocity-Rough-Spiderbot` di SpiderBot |
| Nessun esempio pubblico di RL con servo PWM senza feedback sui framework attuali | il sim-to-real è lavoro originale | banco di identificazione; policy cieca sul robot sospeso prima che a terra |
| BAM presume nota la legge di controllo del servo | l'identificazione può non convergere | provarlo sul primo log |
| Stima di posa a bordo: T265 fuori produzione [R], IMU della D455 non affidabile sul Pi | lo schema senza giunti la richiede | IMU esterno; VIO provata su registrazioni (area B) |
| **Conflitto con le scelte comuni**: lo student a griglia di altezze vuole mappa di elevazione e odometria a bordo, ma il Pi 4 non regge SLAM e mappa insieme, e dal remoto non arrivano dati in streaming per il controllo | la policy percettiva può non avere il suo ingresso sul Pi 4 | misurare FastDEM con depth decimata insieme alla policy; in caso contrario depth grezza, oppure un computer di bordo più capace |
| **Conflitto aperto sull'inclinazione della camera**: la salita vuole circa 30° verso il basso (Berkeley), SLAM e riconoscimento la vogliono più orizzontale | una sola D455 non fa bene entrambe le cose | registrare un rosbag di depth davanti a una scala a 0,2-1,5 m, alle due inclinazioni, e contare i pixel invalidi per distanza |
| Incoerenze tra le note su Berkeley: depth 320x240 (paper) contro 32x24 (tesi); robot "alto circa 15 cm senza supporto camera" (rapporto 2023) contro "roughly 37 cm tall" in piedi (paper, riletto oggi) | dimensiona l'encoder e l'altezza della camera | leggere la tesi EECS-2025-150, capitolo sul metodo |
| Frequenza di controllo del lavoro sulle scale non dichiarata | 25 o 50 Hz cambia il progetto dello strato servo | scrivere agli autori; decidere dopo l'identificazione |
| VRAM per numero di ambienti non pubblicata; GTX 16xx non provata; Genesis senza NVIDIA non provato | la fascia di GPU è una stima | `nvidia-smi` durante il training del task di SpiderBot a 512, 1024, 2048, 4096 ambienti; `python -c "import warp as wp; wp.init()"` |
| Contatti di sei piedi su scale a 2048-4096 ambienti (issue mjlab #784, chiusa) | il training può divergere | stessa prova |
| Lettura sincrona di 18 ST3215 a 50 Hz [R] | decide l'acquisto | tre servo al banco prima di comprarne diciotto |
| Jitter del Pi: massimi di 8-23 ms nell'inferenza; misura fatta una sola volta, senza SLAM | un ciclo ogni tanto salta | ripetere la misura con lo stack completo e nel container; `tools/servo_bench/bench.py` dopo la riscrittura |
| Port `onnxruntime` di vcpkg per arm64-linux non verificato | regola "vcpkg first" del repository | build di prova nel dev container |
| Scale di Berkeley in cemento, all'aperto | legno verniciato e marmo hanno meno attrito | provare sul materiale vero, con cavo di sicurezza |
| Ricerca su GitHub per parole chiave | un port ROS 2 di OpenSHC con altro nome può essere sfuggito | ripetere la ricerca prima di investire in `hexapod_gait` |

Per questo documento sono state fatte due verifiche mirate oltre le note: la rilettura dell'HTML del
paper arXiv 2412.10628 (dimensione della depth, altezza del robot, calo a 10 V, assenza di link a
codice) e la riesecuzione dello script `stima_scale.py`.

**Domande del brief rimaste irrisolte.** D2 e D8 nella parte che dipende dalle cinque misure: fino
ad allora ogni verdetto è per casi. D3 per la fascia di GPU, perché il modello dell'host non è noto
e la VRAM non è pubblicata. D6 per il LattePanda e per OpenVINO: nessuna misura. D1 per la frequenza
di controllo di Berkeley sulle scale.

**Dati del proprietario che servono a questo documento**: massa e dimensioni; alzata e pedata dei
gradini; disponibilità a sostituire i servo; batteria e alimentatore; modello della GPU e sistema
dell'host; se Colab o un cloud a pagamento sono accettabili; quale LattePanda, solo se già
posseduto.

## Fonti

| URL | Consultata | Tipo | Cosa ne è stato ricavato |
|---|---|---|---|
| https://arxiv.org/abs/2412.10628 | 25/12/2026 | paper arXiv, senza codice | robot, sensori, curriculum, alzate e pedate reali, risultati, fallimenti |
| https://arxiv.org/html/2412.10628v1 | 25/12/2026 | paper arXiv, versione HTML | riletto per questo documento: depth 320x240, robot alto 37 cm in piedi, calo a 10 V, nessun link a codice |
| https://www2.eecs.berkeley.edu/Pubs/TechRpts/2025/EECS-2025-150.pdf | 25/12/2026 | tesi (rapporto tecnico) | conferma dei dati, depth 32x24, nessun link a codice |
| https://www2.eecs.berkeley.edu/Pubs/TechRpts/2023/EECS-2023-89.pdf | 25/12/2026 | rapporto tecnico | LX-224HV 1,96 N·m, 2,4 kg, Pi 4B 4 GB, 25 Hz, lettura dei giunti in secondi |
| https://github.com/rathore-rl1lmg1/Hexapod | 25/12/2026 | repository, Apache-2.0 | AX-12A, 2,8 kg, 50 Hz, solo piano su hardware |
| https://github.com/abdulkadrtr/hexapod-drl | 25/12/2026 | repository, MIT | solo simulazione, 2,33 kg, 2 N·m, height map |
| https://github.com/chenpeiting/spider | 25/12/2026 | repository senza licenza | CPG + residuo RL su SpiderPi |
| https://github.com/Rithwik-Ravi/Z.O.E.-Hexapod-Isaac-Lab-Reinforced-Learning | 25/12/2026 | repository | ST3215, 5 kg, obiettivo gradini da 4 cm, niente hardware |
| https://github.com/KingKongRobotics/jumper | 25/12/2026 | repository, Apache-2.0 | limiti misurati: scala 3 cm, asperità 5 cm |
| https://github.com/MorningStar0709/jumper-locomotion | 25/12/2026 | repository, Apache-2.0 | RL con mjlab sullo stesso robot |
| https://arxiv.org/abs/2602.20850 | 25/12/2026 | paper arXiv, solo riassunto | ElSpider 4 Air, gradini 12 / 35 cm |
| https://arxiv.org/pdf/2603.09147 | 25/12/2026 | paper arXiv | controllo distribuito, solo simulazione, MX-64 |
| https://comrob.fel.cvut.cz/papers/cacre18hexapod.pdf | 25/12/2026 | paper open access | contatto dall'errore di posizione, latenza di lettura dell'AX-12 |
| https://comrob.fel.cvut.cz/papers/iros18tap.pdf | 25/12/2026 | paper IROS 2018 | rilevamento dell'urto del piede con accelerometri |
| https://emanual.robotis.com/docs/en/dxl/ax/ax-12a/ | 25/12/2026 | documentazione ufficiale | AX-12A: 1,5 N·m a 12 V, 59 rpm, feedback |
| https://www.waveshare.com/st3215-servo.htm | 25/12/2026 | pagina ufficiale del prodotto | ST3215: 30 kg·cm a 12 V, 2,7 A, 16,99-21,99 USD |
| https://www.feetechrc.com/2020-05-13_56655.html | 25/12/2026 | pagina ufficiale del costruttore | STS3215: 19,5 kg·cm a 7,4 V, feedback, dimensioni |
| https://www.robotshop.com/products/feetech-12v-30kgcm-magnetic-encoding-servo-sts3215 | 25/12/2026 | negozio, via ricerca | prezzi indicativi di STS3215, LX-224HV, XL430 |
| https://community.robotshop.com/forum/t/current-sensors-for-ground-contact-sensing | 25/12/2026 | forum, via ricerca | contatto dalla corrente: principio e difficoltà |
| https://github.com/C00kieMonsta/pi-hexapod | 25/12/2026 | repository, MIT | servo PWM con interruttori sui piedi e arresto su sovracorrente |
| https://github.com/csiro-robotics/syropod_highlevel_controller | 25/12/2026 | repository | distro, branch, fork, issue 16, licenza, funzioni |
| https://github.com/KevinOchs/hexapod_ros | 25/12/2026 | repository | ROS 1, abbandonato |
| https://github.com/chvmp/champ | 25/12/2026 | repository, BSD-3 | branch `ros2` fermo al 24/02/2023, quadrupedi |
| https://github.com/qiayuanl/legged_control | 25/12/2026 | repository archiviato | scartato |
| https://github.com/Hiwonder/JetHexa | 25/12/2026 | repository, MIT | ROS 1 |
| https://github.com/Hiwonder/SpiderPi-Pro | 25/12/2026 | repository, MIT | Python senza ROS |
| https://github.com/Freenove/Freenove_Big_Hexapod_Robot_Kit_for_Raspberry_Pi | 25/12/2026 | repository | stessa classe hardware, niente ROS |
| https://github.com/ariegweomamerie/hexapod_ros2 | 25/12/2026 | repository, MIT | Jazzy, solo simulazione, tripod |
| https://github.com/Kaneki11-re/Hexapod | 25/12/2026 | repository, Apache-2.0 | solo metadati |
| https://github.com/MayankSinghx01/Hexapod | 25/12/2026 | repository senza licenza | solo metadati e README |
| https://github.com/josuebcc/hexapod-ros2 | 25/12/2026 | repository, MIT | solo metadati |
| https://github.com/Rithwik-Ravi/Z.O.E.-Hexapod-ROS2-Navigation | 25/12/2026 | repository, BSD-3 | solo metadati |
| https://github.com/mike-tr/Hexapod | 25/12/2026 | repository, MIT | solo metadati |
| https://github.com/isaac-sim/IsaacLab/releases/tag/v3.1.0 | 25/12/2026 | release ufficiale | multi-backend, Newton di default, deprecazione del percorso Kit |
| https://github.com/isaac-sim/IsaacLab/blob/v3.1.0/docs/source/isaaclab/installation.rst | 25/12/2026 | documentazione ufficiale | requisiti di GPU, driver, Python, sistemi |
| https://github.com/isaac-sim/IsaacLab/blob/v3.1.0/docs/source/concepts/actuators.rst | 25/12/2026 | documentazione ufficiale | modelli di attuatore |
| https://github.com/mujocolab/mjlab | 25/12/2026 | repository e documentazione ufficiale | requisiti, terreni, sensori, attuatori, ritardo, progetti, issue #753 #782 #784 |
| https://github.com/mujocolab/mjlab/blob/main/docs/source/installation.rst | 25/12/2026 | documentazione ufficiale | "Turing or newer", driver 580+, Python 3.11+ |
| https://arxiv.org/abs/2601.22074 | 25/12/2026 | paper arXiv con codice | scopo e limiti dichiarati di mjlab; nessun numero di VRAM |
| https://github.com/google-deepmind/mujoco_playground | 25/12/2026 | repository ufficiale | passaggio a reaf-sim + MuJoCo Warp, elenco dei task, `sysid` |
| https://github.com/google-deepmind/mujoco_warp | 25/12/2026 | repository ufficiale | v4.2.0, parte di Newton |
| https://github.com/newton-physics/newton | 25/12/2026 | repository ufficiale | v1.9.0, Linux Foundation, requisiti |
| https://github.com/Genesis-Embodied-AI/Genesis | 25/12/2026 | repository ufficiale | v1.7.0, backend non NVIDIA dichiarati |
| https://github.com/google/brax | 25/12/2026 | repository ufficiale | non più mantenuto; MuJoCo Warp successore |
| https://github.com/leggedrobotics/rsl_rl | 25/12/2026 | repository | v6.1.0 |
| https://github.com/Toni-SM/skrl | 25/12/2026 | repository | versione e data |
| https://github.com/Denys88/rl_games | 25/12/2026 | repository | versione e data |
| https://github.com/leggedrobotics/legged_gym | 25/12/2026 | repository | stato di manutenzione (scartato) |
| https://github.com/haosulab/ManiSkill | 25/12/2026 | repository | stato di manutenzione (scartato) |
| https://github.com/kscalelabs/ksim | 25/12/2026 | repository | stato di manutenzione (scartato) |
| https://github.com/Rhoban/bam | 25/12/2026 | repository e documentazione ufficiale | servo già identificati, banco a pendolo, traiettorie, release v1.2.0 |
| https://github.com/Rhoban/bam/blob/main/docs/usage/mjlab_gpu.rst | 25/12/2026 | documentazione ufficiale | `BamActuatorCfg`, compatibilità con mjlab 1.6 |
| https://github.com/Rhoban/bam/blob/main/docs/identification/setup.rst | 25/12/2026 | documentazione ufficiale | requisiti del banco di identificazione |
| https://github.com/apirrone/Open_Duck_Mini | 25/12/2026 | repository | uso di BAM, BOM, Pi Zero 2W |
| https://github.com/apirrone/Open_Duck_Playground | 25/12/2026 | repository senza licenza | task con backlash |
| https://github.com/apirrone/Open_Duck_Mini_Runtime/blob/main/scripts/v2_rl_walk_mujoco.py | 25/12/2026 | codice | `control_freq` a 50 Hz |
| https://github.com/ERC-BPGC/SpiderBot | 25/12/2026 | repository, Apache-2.0 | esapode in mjlab con sim-to-real, servo Feetech, policy ONNX |
| https://arxiv.org/abs/2609.26989 | 25/12/2026 | paper arXiv | SpiderBot |
| https://sim2real.github.io/assets/papers/2022/jabbour.pdf | 25/12/2026 | paper di workshop | Bittle: servo senza encoder, banda morta di 1° |
| https://arxiv.org/abs/2503.01255 | 25/12/2026 | paper arXiv | attrito statico; fallimento dell'actuator network |
| https://arxiv.org/abs/2602.06382 | 25/12/2026 | paper arXiv | ricetta di rumore depth, teacher-student, 50 Hz |
| https://github.com/Hellod035/Now_You_See_That | 25/12/2026 | repository senza licenza | codice del paper precedente |
| https://github.com/chengxuxin/extreme-parkour | 25/12/2026 | repository | configurazione depth, dipendenza da Isaac Gym |
| https://pypi.org/pypi/onnxruntime/json | 25/12/2026 | indice ufficiale dei pacchetti | versione, data, wheel aarch64 e x86_64; allo stesso modo `openvino`, `ai-edge-litert`, `ncnn`, `executorch` |
| https://docs.openvino.ai/2026/about-openvino/release-notes-openvino/system-requirements.html | 25/12/2026 | documentazione ufficiale | CPU e sistemi supportati; nessun minimo AVX2 dichiarato |
| [scratch/README.md](scratch/README.md) | 25/12/2026 | misura e calcolo nostri | latenza di inferenza sul Pi 4; stima dei gradini |
| [scratch/notes/D1-locomozione-stato-arte.md](scratch/notes/D1-locomozione-stato-arte.md) | 25/12/2026 | note di ricerca | D1, D2, D7, D8 |
| [scratch/notes/D2-addestramento-deploy.md](scratch/notes/D2-addestramento-deploy.md) | 25/12/2026 | note di ricerca | D3, D4, D5, D6 |
| [doc/servos.md](../../doc/servos.md) | 25/12/2026 | documentazione del repository | dati pubblicati dell'HXT12K, strato servo attuale, misure contro schede simulate |
| [doc/gait.md](../../doc/gait.md) | 25/12/2026 | documentazione del repository | andature, garanzie, velocità dei giunti richieste |
