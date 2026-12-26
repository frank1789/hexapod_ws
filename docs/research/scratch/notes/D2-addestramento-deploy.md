# D2 — Addestramento RL, modello dei servo, policy percettive, deploy su CPU

Note di ricerca, area D parte 2. Consultazione delle fonti: **25 dicembre 2026**.
Marcatura: **[V]** verificato sulla fonte primaria (link accanto), **[R]** riportato o ricordato, non
riletto oggi sulla fonte primaria, **[S]** stima mia.

Nessun benchmark eseguito, nulla installato. L'unico materiale scaricato è un clone `--depth 1` di
`mujocolab/mjlab` e alcuni README in `/tmp/claude-1000/s/047153950098/scratchpad/D2` (cancellabile).

## Tre fatti che cambiano il quadro rispetto alla ricerca preliminare

1. **"Isaac Lab richiede una GPU RTX" è superato.** Isaac Lab 3.x (3.0 il 20/10/2026, 3.1.0 il
   19/12/2026) è multi-backend e installa **Newton** come motore di default, senza Isaac Sim. La guida
   dice: "Headless Newton simulation does not require RTX hardware"; serve una GPU NVIDIA **Turing o
   più recente** (compute capability 7.5+). Il percorso Isaac Sim/Kit (quello che chiede RTX, 16 GB di
   VRAM, 32 GB di RAM) è **deprecato in 3.1 e in rimozione in 3.2**. [V]
   <https://github.com/isaac-sim/IsaacLab/releases/tag/v3.1.0>,
   <https://github.com/isaac-sim/IsaacLab/blob/v3.1.0/docs/source/isaaclab/installation.rst>
2. **"MuJoCo Playground / MJX" è superato.** MuJoCo Playground 1.x non è più basato su JAX/MJX/Brax:
   è costruito su `reaf-sim` + **MuJoCo Warp** + RSL-RL (PyTorch). Gli ambienti JAX/MJX del 2025 sono
   in una cartella `rss2025/` e "no longer uploaded to PyPI after playground==0.2.0". **Brax "is no
   longer being maintained"** e il suo README indica MuJoCo Warp come "successor to MJX-JAX and brax".
   Inoltre il Playground 1.1 non ha più task di locomozione su terreno nell'albero principale
   (cartelle: `agentic`, `dm_control_suite`, `evaluation`, `manipulation`, `sysid`, `teleop`,
   `whole_body`). [V] <https://github.com/google-deepmind/mujoco_playground>,
   <https://github.com/google/brax>
3. **Newton non è più "emergente": è la base comune.** Newton 1.9.0 (10/12/2026) è un progetto Linux
   Foundation (Disney Research, Google DeepMind, NVIDIA), Apache-2.0; MuJoCo Warp è uno dei suoi
   solver ed è "maintained by Google DeepMind and NVIDIA as part of the Newton project". Quindi
   Isaac Lab (`physics=newton_mjwarp`), mjlab e MuJoCo Playground **girano oggi sulla stessa fisica**
   (MuJoCo Warp). La scelta è tra framework, non tra motori. [V]
   <https://github.com/newton-physics/newton>, <https://github.com/google-deepmind/mujoco_warp>

---

## D3 — Framework di addestramento

### Conclusione provvisoria

Per Hexy il candidato migliore è **mjlab 1.6 (MuJoCo Warp + RSL-RL)**: API manager-based ricalcata su
Isaac Lab, MJCF nativo (lo stesso file gira in MuJoCo CPU sul portatile e sul Pi per il sim-to-sim),
terreni a scale già pronti, raycast e depth camera, ritardo dell'attuatore configurabile, integrazione
documentata con BAM, e un esapode a servo economici già addestrato e portato sul reale (SpiderBot).
**Riserva: Isaac Lab 3.1 con backend Newton/MJWarp**, stessa fisica e stesso RSL-RL, più pesante e in
piena transizione di API. Tutto dipende da un dato che manca: **serve una GPU NVIDIA Turing o più
recente con driver 580+**; senza, vedi "caso non-NVIDIA" più sotto.

### Candidati

Metadati letti con `gh api repos/...` e `releases/latest` il 25/12/2026. [V] salvo dove indicato.

| Framework | Ultima release / ultimo push | Licenza | Requisiti dichiarati | Terreni / sensori | Import robot | Maturità e nota |
|---|---|---|---|---|---|---|
| **mjlab** (mujocolab) | v1.6.2, 22/12/2026 | Apache-2.0 | Training: Linux + NVIDIA Turing+, driver 580+ (o 525+ con extra `cu126`, senza Blackwell). Python ≥ 3.11. Valutazione anche su macOS/WSL | Scale a piramide, scale casuali, heightfield; raycast (griglia e pinhole), RGB-D su GPU | **Solo MJCF** (URDF/USD vanno convertiti) | Giovane (paper arXiv 2601.22074), molto attivo; **scelta** |
| **Isaac Lab** | v3.1.0, 19/12/2026 | BSD-3 (Isaac Sim, opzionale, è proprietario) | Python 3.12; Ubuntu 24.04 x86_64, Linux aarch64, Windows 11; NVIDIA Turing+; driver 595.58.03 (Linux x86_64); PyTorch 2.11 + CUDA 13; Newton 1.9.0, Warp 1.20.1 | Modulo terrains, ray caster anche su Newton, camere Warp/OptiX/RTX | Convertitori URDF e MJCF, USD nativo | Maturo ma appena riscritto (3.0 a ottobre 2026); **riserva** |
| **MuJoCo Playground** | v1.1.1, 16/12/2026 | Apache-2.0 | Python 3.12–3.15; CPU (64 mondi) o GPU CUDA 12/13 | Nessun task di locomozione su terreno nell'albero 1.x; ha un comando `sysid` | MJCF | Ottimo per manipolazione e sysid; **scartato per la locomozione su scale** (mancano i task) |
| **Newton** (motore) | v1.9.0, 10/12/2026 | Apache-2.0 | Linux x86-64/aarch64, Windows, macOS solo CPU; NVIDIA Turing+, driver R580+ | Heightfield, sensori camera/IMU/contatto | URDF, MJCF, OpenUSD | È un motore, non un framework RL: si usa tramite Isaac Lab |
| **MuJoCo Warp** (motore) | v4.2.0, 16/12/2026 | Apache-2.0 | GPU NVIDIA; CPU solo per debug | Heightfield, batch renderer ray-traced | MJCF | Base di mjlab, Playground e Isaac Lab/Newton |
| **Genesis (Genesis World)** | v1.7.0, 19/12/2026 | Apache-2.0 | Python ≥ 3.12, < 3.15. Il compilatore Quadrants dichiara backend CUDA, **AMD ROCm, Apple Metal, Vulkan**, x86, ARM64 | Depth camera, lidar, IMU, contatto negli esempi | URDF, MJCF, USD | Unico candidato serio **senza NVIDIA**; ecosistema sim-to-real per locomozione meno documentato [S]. Terza scelta |
| **RSL-RL** (libreria PPO) | v6.1.0, 07/12/2026 | BSD-3 [R] (l'API GitHub dà NOASSERTION) | PyTorch | — | — | Standard di fatto; usata da mjlab, Isaac Lab, Playground |
| **skrl** | 2.1.2, 15/11/2026 | MIT | PyTorch/JAX | — | — | Alternativa valida, non necessaria |
| **rl_games** | v1.6.5, 20/02/2026 | MIT | PyTorch | — | — | Mantenuta; nessun motivo per preferirla |
| **Brax** | v0.14.2, 15/03/2026 | Apache-2.0 | JAX | — | — | **Scartato**: "no longer being maintained" |
| **MJX (JAX)** | dentro MuJoCo 4.2.0 | Apache-2.0 | JAX | — | MJCF | **Scartato**: superato da MuJoCo Warp secondo Brax e Playground |
| **legged_gym** | nessuna release, push 29/05/2025 | BSD-3 [R] | Isaac Gym Preview (Python 3.8) | Scale, heightfield | URDF | **Scartato**: storico, su simulatore non più sviluppato |
| **ManiSkill** | v3.0.1, 21/04/2026 (push 04/08/2026) | Apache-2.0 | GPU | — | URDF/MJCF | **Scartato**: orientato alla manipolazione |
| **ksim** (K-Scale) | 0.2.10, 18/08/2025 (push 29/10/2025) | MIT | JAX/MJX | — | MJCF | **Scartato**: fermo da oltre un anno, basato su MJX |
| **Open_Duck_Playground** | push 11/08/2025 | **nessuna licenza** | vecchio Playground JAX/MJX | Piano e terreno ruvido | MJCF | **Scartato come base**: senza licenza, su stack superato. Utile solo come riferimento di metodo |

### Analisi dei migliori, applicata a Hexy

**mjlab.** Requisiti [V]
<https://github.com/mujocolab/mjlab/blob/main/docs/source/installation.rst>: "Training: Linux + NVIDIA
GPU (Turing or newer) with driver 580+ (or driver 525+ with the cu126 extra, which does not support
Blackwell GPUs)"; Python 3.11+. Cosa offre e che serve a Hexy:

- Terreni [V] `docs/source/terrain.rst`: `BoxPyramidStairsTerrainCfg`, scale invertite, scale con
  alzate casuali, "open stairs", griglie di box, heightfield casuale, con curriculum a griglia.
- Sensori [V] `docs/source/sensors/`: `RayCastSensorCfg` con pattern a griglia (height scan) o
  pinhole ("analogous to a depth camera", anche da matrice intrinseca); `CameraSensor` RGB-D
  ray-traced su GPU; `TerrainHeightSensorCfg` per l'altezza dei piedi. Il task di velocità usa già
  `height_scan` con rumore uniforme ±0,1.
- Attuatori [V] `docs/source/actuators.rst`: `BuiltinPositionActuator`, `DcMotorActuator` (curva
  coppia-velocità lineare), `BuiltinDcMotorActuator` (modello elettrico con PID interno, LuGre,
  termica), `LearnedMlpActuator`, e ritardo su qualunque attuatore (`delay_min_lag`, `delay_max_lag`
  in passi di fisica).
- BAM [V] <https://github.com/Rhoban/bam/blob/main/docs/usage/mjlab_gpu.rst>: `bam.mjlab.BamActuatorCfg`,
  "BAM is compatible with mjlab 1.6".
- Precedenti [V] `docs/source/research.rst`: **SpiderBot** (esapode open-source sotto i 400 $,
  addestrato in mjlab, sim-to-real riuscito; repo Apache-2.0 con task `Mjlab-Velocity-Rough-Spiderbot`,
  policy ONNX, `sim2real/xmls/stairs.xml`, <https://github.com/ERC-BPGC/SpiderBot>, arXiv 2609.26989);
  `pollen-robotics/microduck_rl` (bipede di 25 cm); `unitreerobotics/unitree_rl_mjlab` (ufficiale
  Unitree); `MarcDcls/mjlab_upkie`. Attenzione: SpiderBot usa servo seriali Feetech (cartella
  `scservo_sdk`), **con feedback**, e ha 2 DoF per zampa: non è lo stesso caso di Hexy.

**Isaac Lab 3.1 su Newton.** [V] installazione citata sopra. Punti utili: attuatori
`DelayedPDActuator`, `DCMotor`, `RemotizedPDActuator`, `ActuatorNetMLP/LSTM`
(<https://github.com/isaac-sim/IsaacLab/blob/v3.1.0/docs/source/concepts/actuators.rst>; lo stesso
file nomina anche BAM tra gli attuatori Newton, dettaglio non letto); ray caster che su Newton vede
terreno e corpi dinamici; USD nativo, comodo per chi viene dal DCC. Contro: tre backend, una API
"MDP2" sperimentale, percorso Kit in rimozione. Chi parte oggi scrive codice su un bersaglio mobile.

**Perché mjlab prima di Isaac Lab, a parità di fisica.** (a) Un solo file MJCF serve a training,
sim-to-sim su CPU, identificazione BAM e visualizzazione; (b) dipendenze minime (`uv`, niente
Omniverse); (c) esiste un esapode di riferimento da copiare; (d) la migrazione verso Isaac Lab resta
economica perché l'API dei manager è la stessa per costruzione (mjlab documenta la migrazione in
`docs/source/migration_isaac_lab.rst`) [S sul costo].

### GPU: risposta per fasce

Nessuna delle fonti primarie pubblica il consumo di VRAM per numero di ambienti: le righe sotto sono
**[S]**, da confermare con il benchmark B3. Unico indizio: l'issue mjlab #753 parla di "~4GB
persistent VRAM overhead (2x memory usage)" per una randomizzazione, cioè un ordine di grandezza di
pochi GB per il task G1 di default [R, letto solo il titolo].

| Caso | Cosa funziona | Nota |
|---|---|---|
| Nessuna GPU NVIDIA, o NVIDIA Pascal (GTX 10xx) e precedenti | mjlab, Isaac Lab e Newton **non** si addestrano [V: "Turing or newer"]. Restano: Genesis su Vulkan/ROCm/Metal (dichiarato, non provato); MuJoCo Playground su CPU con 64 mondi (dimostrativo); i notebook Colab di mjlab e Playground | Colab e cloud richiedono un account e forse un costo: **decisione del proprietario** |
| GTX 16xx (Turing, 4–6 GB) | Rientra nel requisito "compute capability 7.5+" [S: dedotto, non provato]; policy cieca con 512–1024 ambienti [S] | Lento ma sufficiente per iniziare |
| 8 GB (RTX 2060S/3060 Ti/4060) | Policy cieca e teacher con height scan a 2048–4096 ambienti [S]; student depth a bassa risoluzione con poche centinaia di ambienti [S] | extreme-parkour distilla la depth con 192 ambienti [V], quindi il numero basso è normale |
| 12–16 GB (RTX 3060 12 GB, 4070, 4080) | Tutto il percorso, depth compresa, con margine [S] | Fascia consigliata |
| 24 GB (3090/4090) | Tutto, incluso il vecchio percorso Isaac Sim RTX (minimo 16 GB VRAM [V]) | Non necessario per Hexy |

RTX serve solo per il rendering RTX/OptiX; la depth si ottiene anche col raycast pinhole o col
renderer Warp, senza RTX [V]. Linux è obbligatorio per il training con mjlab; Isaac Lab accetta anche
Windows 11 [V]. In container conta il **driver dell'host** (580+), non quello dell'immagine [S].

### Controindicazioni e limiti noti

- mjlab è giovane: la FAQ avverte di NaN in training e chiama MuJoCo Warp "still in beta" [V]
  (il README di MuJoCo Warp v4.2.0 non usa più la parola: la FAQ può essere vecchia).
- Issue mjlab #784 "Robot penetrates terrain due to contact buffer overflow in large-batch
  environments (2048/4096)" e #782 sulla memoria con i terreni (entrambe chiuse) [V, solo titoli]. Un
  esapode su scale ha molti più contatti di un bipede: è il punto dove aspettarsi problemi.
- mjlab accetta solo MJCF. Il robot oggi ha un URDF con masse segnaposto: va convertito **e** vanno
  misurate masse e inerzie vere, altrimenti la simulazione non vale nulla.
- La versione di torch è un rischio concreto: mjlab 1.6.2 è uscita solo per limitare `torch<2.16` [V].
  Fissare le versioni con `uv.lock`.
- Nessun esempio pubblico trovato di RL con **servo PWM hobbistici senza feedback** su questi
  framework moderni. I due precedenti (vedi D4) usano Isaac Gym e PyBullet.

### Dipendenze dai dati mancanti

Modello della GPU e sistema dell'host (decide tutto); se il proprietario accetta Colab o cloud a
pagamento; massa e inerzie reali del robot.

### Incognite e come verificarle

- VRAM reale per Hexy: benchmark B3.
- Stabilità dei contatti di 6 piedi su scale a 4096 ambienti: provare `Mjlab-Velocity-Rough-Spiderbot`
  dal repo SpiderBot prima di scrivere il task di Hexy.
- Se una GTX 16xx funziona davvero: `python -c "import warp as wp; wp.init()"` sull'host.

---

## D4 — Modello dei servo in simulazione

### Conclusione provvisoria

Il servo è il punto più debole di tutto il progetto RL. Hexy non misura né posizione né velocità dei
giunti: la policy reale non può osservarli, e in simulazione il servo va modellato come una scatola
chiusa (PD interno ignoto, limite di velocità, coppia limitata, banda morta, gioco, ritardo). Esistono
due precedenti con servo senza feedback, uno dei quali è un esapode a 18 giunti che sale le scale con
un Raspberry Pi. Raccomando: **identificazione economica con encoder esterno su un solo servo, modello
BAM o DC-motor in mjlab, domain randomization larga, osservazioni senza giunti**. E segnalo l'opzione
hardware che elimina il problema: servo seriali con feedback (Feetech STS3215), per i quali BAM ha già
i modelli identificati.

### Precedenti specifici

| Lavoro | Robot e servo | Simulatore | Cosa insegna | Fonte |
|---|---|---|---|---|
| Versatile Locomotion Skills for Hexapod Robots (dic. 2024) | Hiwonder SpiderPi, 600 $, 18 giunti, "no real time joint feedback", Raspberry Pi a bordo, RealSense L515 + T265 | Isaac Gym | Teacher con height map **e joint feedback come informazione privilegiata**; student con sola depth 320x240 e posa. Scale con alzate 4,5–18 cm in curriculum; robot alto circa 37 cm. Codice non pubblicato; modello del servo e randomizzazioni non descritti | [V] <https://arxiv.org/abs/2412.10628> |
| Closing the Sim-to-Real Gap for Ultra-Low-Cost... Quadruped (2022) | Petoi Bittle, 8 servo senza encoder, Pi Zero 2W | PyBullet, PPO | Banda morta di 1° aggiunta in simulazione; comandi smussati perché il servo accetta un nuovo comando solo a fine corsa del precedente; osservazioni ridotte all'IMU | [V] <https://sim2real.github.io/assets/papers/2022/jabbour.pdf> |
| BAM, Extended Friction Models (ICRA 2025) | Dynamixel, Feetech STS3215, Waveshare ST3025, MangDang MD-300-150 | MuJoCo CPU e MuJoCo Warp | Il modello di attrito Coulomb-viscoso dei simulatori è troppo semplice per i servo; pipeline di identificazione su banco a pendolo | [V] <https://github.com/Rhoban/bam>, arXiv 2410.08650 |
| Open Duck Mini v2 | Feetech STS3215, Pi Zero 2W, BOM < 400 $ | vecchio Playground JAX | "We used Rhoban's BAM" per identificare i servo; task vincente `flat_terrain_backlash`; policy ONNX a 50 Hz | [V] <https://github.com/apirrone/Open_Duck_Mini>, <https://github.com/apirrone/Open_Duck_Playground> |
| Impact of Static Friction on Sim2Real (2025) | Esapode Saturn Lite 32 kg, motori di giunto | Isaac/Webots | Su quel robot l'actuator network **ha fallito** sulle scale; ha funzionato la randomizzazione dell'attrito statico in [0, 1,2]x | [V] <https://arxiv.org/abs/2503.01255> |
| MuJoCo Playground `sysid` | SO-101 (servo Feetech), YAM | MuJoCo Warp | Comando `playground sysid` e task `tasks/sysid/so101` | [V] <https://github.com/google-deepmind/mujoco_playground/tree/main/mujoco_playground/tasks/sysid> |
| Virtual Torque Sensor for Low-Cost RC Servo Motors (2018) | Servo RC | — | Identificazione di servo RC "blind" | [R] <https://www.ncbi.nlm.nih.gov/pmc/articles/PMC6263914/> (solo riassunto) |

BDX di Disney, Bolt, Solo e Berkeley Humanoid Lite usano attuatori con encoder e controllo di coppia
o corrente: non aiutano sul problema specifico di Hexy e non li ho approfonditi. Berkeley Humanoid Lite:
repo MIT, v1.1.0 del 07/09/2025, ultimo push 10/03/2026 [V].

### Cosa modellare, e come

Un dato derivato dal repository, non stimato a occhio: con il PCA9685 a 50 Hz il periodo è 20 ms su
4096 passi, cioè 4,88 µs per passo. La mappa 0–180° → 650–2350 µs usa 1700 µs, quindi circa 348 passi:
**la risoluzione di comando è circa 0,52° per passo** [S, calcolo]. È una quantizzazione dell'azione
che va messa in simulazione, e si somma alla banda morta del servo.

| Effetto | Modello in simulazione | Come ottenere il numero |
|---|---|---|
| PD interno ignoto | `<position kp kv>` di MuJoCo, oppure `BamActuatorCfg` / `BuiltinDcMotorActuator` con PID interno | Fit sulla risposta al gradino; randomizzare kp ±30 % [S] |
| Limite di velocità (0,17–0,20 s/60°, cioè 300–350°/s a vuoto, non misurato) | `DcMotorActuator` (coppia che cala con la velocità) o limite di rampa sul target | Gradino da 60° a vuoto e sotto carico |
| Limite di coppia (9,4–13 kg·cm dichiarati, cioè 0,92–1,27 N·m, non misurato) | `effort_limit` / `forcerange` | Braccio + bilancia, a 5 V veri sotto carico |
| Quantizzazione 0,52° e banda morta | Arrotondamento dell'azione nel termine di azione | Calcolo sopra; banda morta da rampa lenta |
| Gioco (backlash) | Come Open Duck: task dedicato con gioco [R: il meccanismo esatto nel loro MJCF non l'ho letto] | Encoder esterno, inversione lenta del verso |
| Ritardo | `delay_min_lag`/`delay_max_lag` di mjlab | Tempo morto tra comando e primo movimento. Il PCA9685 aggiorna a confine di ciclo: fino a 20 ms solo per quello [S] |
| Attrito | `frictionloss`, `damping`, `armature`; meglio i modelli BAM | Banco a pendolo |
| Caduta di tensione con 18 servo sotto sforzo | Randomizzare coppia e velocità massime verso il basso | Misurare la tensione sul bus durante la camminata |

### Identificazione economica di un HXT12K

Serve la posizione vera dell'albero, che il servo non dà. Tre strade, in ordine di rapporto
costo/informazione [S]:

1. **Encoder magnetico esterno** (tipo AS5600, 12 bit, I2C) con magnete diametrale sull'asse, letto a
   circa 1 kHz da un microcontrollore che genera anche il PWM, così comando e misura hanno lo stesso
   orologio. È il banco che BAM richiede: bracci di lunghezze diverse, masse note, supporto rigido,
   oscillazione libera di ±90° [V]
   <https://github.com/Rhoban/bam/blob/main/docs/identification/setup.rst>. Traiettorie BAM da 6 s:
   `sin_time_square`, `lift_and_drop`, `up_and_down`, `sin_sin` [V] `docs/identification/acquisition.rst`.
   Limite: BAM presume di conoscere la legge di controllo del firmware (`kp`, `error_gain`) e
   `lift_and_drop` richiede di togliere coppia; su un servo analogico chiuso il guadagno va trattato
   come parametro da identificare [S]. Il precedente più vicino è il MangDang MD-300-150, "identified
   in voltage (PWM) position control" [V] <https://github.com/Rhoban/bam/releases/tag/v1.2.0>.
2. **Presa sul potenziometro interno**: un filo sul cursore, letto da un ADC. Costa quasi nulla e, se
   replicata sui 18 servo, **diventa feedback di posizione permanente**. Richiede di aprire i servo.
3. **Camera**: telefono a 240 fps, marcatore sulla squadretta, LED acceso dallo stesso segnale del
   comando per sincronizzare. Risoluzione temporale 4,2 ms: basta per tempo morto, velocità massima e
   sovraelongazione, non per l'attrito.

In più, per tutte: coppia di stallo e **corrente di stallo** con bilancia e shunt. La corrente serve
anche a dimensionare la batteria (area A).

### Osservazioni della policy senza feedback dei giunti

Schema che i due precedenti rendono credibile [S, composizione mia]: lo student osserva gravità
proiettata e velocità angolare dall'IMU, comando di velocità, **storia delle ultime azioni** (surrogato
della posizione dei giunti), fase dell'andatura; il teacher (o il critic, in asymmetric actor-critic)
vede giunti veri, contatti, height scan. Serve memoria (GRU o storia impilata).

Conseguenza dura: **serve un IMU affidabile**. L'IMU della D455 sul Pi non lo è (vedi contesto).
Senza IMU non c'è nessuna osservazione propriocettiva.

### Domain randomization

Da randomizzare per Hexy [S, lista ricavata dai lavori citati]: guadagno e coppia massima del servo,
velocità massima, ritardo totale (20–60 ms), banda morta, gioco, attrito statico (ampio, come nel
lavoro Saturn Lite), zero di ogni giunto (±2–3°: segni e zeri non sono ancora misurati), massa e
baricentro del corpo, attrito piede-terreno, spinte esterne, rumore e bias dell'IMU, tensione di
alimentazione. Avvertenza: un paper del 2026 ha per titolo "Too Much of a Good Thing: When sim2real
Efforts Impede Policy Learning" (arXiv 2606.02636) [R, non letto]: randomizzare troppo può impedire
l'apprendimento. Allargare per gradi.

### Controindicazioni

- Con 0,9–1,3 N·m per giunto e massa ignota, non è detto che il robot abbia la coppia per salire un
  gradino. Nessuna policy lo compensa. Va verificato con un conto statico appena nota la massa.
- I servo hobbistici si scaldano e cambiano comportamento; un'identificazione a freddo vale poco.
- L'actuator network richiede dati di coppia o posizione dal robot intero: senza feedback è
  impraticabile, e nel lavoro Saturn Lite ha comunque fallito.

### Dipendenze dai dati mancanti

Massa e dimensioni del robot; batteria e tensione reale ai servo; altezza dei gradini; disponibilità
ad aprire i servo o a sostituirli.

### Incognite e come verificarle

- Tutti i parametri del HXT12K: banco con un servo di scorta, 1–2 giorni [S].
- Se BAM converge con legge di controllo ignota: provarlo sul primo log.
- Se 18 prese sul potenziometro sono praticabili: aprire un servo.

---

## D5 — Policy percettive

### Conclusione provvisoria

Lo schema consolidato è **teacher con height scan privilegiato, poi student distillato su depth
rumorosa** (o su una mappa di elevazione). Per Hexy propongo due stadi: prima uno student che usa una
**griglia di altezze** costruita fuori dalla policy, poi, solo se serve, la depth grezza con un encoder
CNN piccolo aggiornato a 10 Hz. La depth grezza evita di dipendere dalla localizzazione ma porta sul
Pi una CNN e tutto il problema del rumore stereo; la griglia di altezze dipende dall'odometria, che
su questo robot è incerta. Il rischio specifico della D455 è la **distanza minima**: un robot basso
vede il gradino successivo molto da vicino.

### Candidati e lavori di riferimento

| Lavoro / codice | Stato | Licenza | Input percettivo | Nota |
|---|---|---|---|---|
| extreme-parkour (Cheng et al.) | push 28/11/2023, Isaac Gym, Python 3.8 | NOASSERTION (API) | Depth 106x60 ridotta a 87x58, FOV 87°, clip a 2 m, buffer di 2 frame, aggiornata ogni 5 passi di policy; distillazione con 192 ambienti | [V] <https://github.com/chengxuxin/extreme-parkour> (`legged_robot_config.py`). Riferimento di metodo; stack non riutilizzabile |
| ZiwenZhuang/parkour | push 26/10/2025 | MIT | Depth | [V] metadati; non letto |
| "Now You See That" (arXiv 2602.06382) | codice: push 10/05/2026, **senza licenza** | — | Depth 30x40 ritagliata a 24x32; teacher con height scan 1,6 x 1,0 m a 5 cm (693 punti); student CNN (tre conv stride 2 → 128) + GRU 256; policy a 50 Hz; provato anche con RealSense D435i | [V] <https://arxiv.org/abs/2602.06382>, <https://github.com/Hellod035/Now_You_See_That>. È la descrizione più completa del rumore depth |
| DPL (arXiv 2510.07152) | — | — | Depth via ray casting con auto-occlusione | [R] da riassunto di ricerca |
| StairMaster (arXiv 2606.25765) | — | — | Rumore di stereo matching, rumore ai bordi, "Gaussian shift" per le vibrazioni | [R] da riassunto di ricerca |
| Versatile Locomotion Skills for Hexapod Robots (arXiv 2412.10628) | codice non pubblicato | — | Depth 320x240 da L515, posa da T265 | [V]. L'unico esapode economico; usa una camera di tracking separata |
| Learning robust perceptive locomotion (Miki et al., 2022) | — | — | Campioni di altezza da mappa di elevazione, con belief encoder che impara a non fidarsi | [R] a memoria, non riletto |
| ANYmal parkour (Hoeller et al., 2024) | — | — | Mappa 3D | [R] a memoria, non riletto |
| elevation_mapping_cupy | v2.2.0, 20/07/2026; push 27/11/2026 | MIT | Mappa di elevazione su GPU | [V] metadati. Richiede GPU: non gira sul Pi (area C) |

### Depth grezza contro griglia di altezze, per Hexy

| Criterio | Depth grezza | Griglia di altezze / elevation scan |
|---|---|---|
| Dipende dalla localizzazione | No | Sì |
| Calcolo a bordo | CNN a 10–30 Hz | Costruzione della mappa (altro nodo) + MLP |
| Sim-to-real | Difficile: va simulato il rumore stereo | Più facile: rumore geometrico semplice |
| Vede sotto e dietro il corpo | No (serve memoria) | Sì, se la mappa persiste |
| Riuso per pianificazione (aree C, E) | No | Sì |

### Simulare una D455

Ricetta dal lavoro più dettagliato [V] arXiv 2602.06382, da adattare:

- all'avvio dell'episodio: scala degli intrinseci U(0,90–1,10), offset degli estrinseci ±5 cm e
  ±0,10 rad, ritardo di osservazione di 2–4 frame;
- per frame: coerenza stereo con soglia U(0,05–0,20) che invalida i pixel (i **buchi**), convoluzione
  casuale 3x3, rumore gaussiano **dipendente dalla distanza** σ(d) = |c0 + c1·d + c2·d²|, rumore di
  Perlin, pixel morti e saturi con probabilità 0,001, clip a 0,3–2,0 m, ritaglio dei bordi.

In mjlab: raycast pinhole o `CameraSensor` per la depth pulita, poi queste trasformazioni come termine
di rumore dell'osservazione [S]. Per il frame rate: la camera va a 30 Hz misurati sul Pi; aggiornare la
depth ogni 5 passi di una policy a 50 Hz (10 Hz) come extreme-parkour lascia margine [V sul valore 5].

### Controindicazioni specifiche

- **Distanza minima della D455**: dell'ordine di 0,4–0,5 m alle risoluzioni alte [R, datasheet non
  riletto oggi]. Con un corpo alto forse 10–15 cm, il gradino davanti ai piedi è sotto la distanza
  minima: la camera va inclinata in basso e montata in alto, oppure servono memoria o mappa.
- Nessun lavoro trovato usa una D455 su un robot di questa taglia.
- Il precedente esapode usa due camere (depth + tracking): con una sola D455 e IMU inaffidabile la
  posa è il punto debole.
- Codice di riferimento con licenze problematiche (assente o non standard): leggere sì, copiare no,
  dato che un uso commerciale non è escluso.

### Dipendenze dai dati mancanti

Altezza dei gradini e del corpo (decidono montaggio e campo visivo); qualità dell'odometria (area B).

### Incognite e come verificarle

- Distanza minima e buchi reali della D455 su una scala vera: registrare un rosbag di depth davanti
  a una scala a 0,2–1,5 m e contare i pixel invalidi per distanza. Serve a tarare il rumore simulato.

---

## D6 — Deploy su CPU

### Conclusione provvisoria

**ONNX Runtime, CPU execution provider, un thread, policy a 50 Hz.** Un MLP da tre strati è un carico
trascurabile per un Pi 4: Open Duck Mini fa girare la sua policy ONNX a 50 Hz su un Pi Zero 2W, che è
più debole. Non ho trovato misure pubblicate di latenza per MLP su Pi 4: il numero va misurato
(benchmark B1). Il vero collo di bottiglia non è l'inferenza: è lo strato servo, che oggi impiega
900 ms per aggiornare 18 giunti.

### Candidati

Versioni e wheel letti da PyPI il 25/12/2026 [V] `https://pypi.org/pypi/<pacchetto>/json`.

| Runtime | Versione | Licenza | Wheel Linux aarch64 / x86_64 | Nota |
|---|---|---|---|---|
| **ONNX Runtime** | 1.32.0, 13/11/2026 | MIT | sì / sì, cp311–cp314 | API C++ e Python. **Scelta**: è il formato di SpiderBot, Open Duck, Isaac Lab |
| OpenVINO | 2026.5.1, 09/12/2026 | Apache-2.0 | sì / sì | Requisiti [V]: "Intel Atom processor with Intel SSE4.2 support", ARM64 arm64-v8a; tra i sistemi ARM elenca Ubuntu 22.04, non 24.04. Riserva su x86 |
| LiteRT | 2.5.0, 17/12/2026 | Apache-2.0 | sì / sì | Già usato sul Pi per EfficientDet. Richiede conversione da PyTorch: passaggio in più |
| ncnn | 20261020 | BSD-3 [R] | sì / sì | Ottimo su ARM per CNN; conversione in più. Scartato per semplicità |
| ExecuTorch | 1.6.0, 04/11/2026 | BSD [R] | sì / sì | Pensato per mobile; nessun vantaggio per un MLP |

### Analisi

- Frequenza di policy sensata: **50 Hz**. Il servo legge un nuovo target ogni 20 ms: una policy più
  veloce non ha effetto [S]. 50 Hz è anche il valore di Open Duck (`control_freq: float = 50`) [V]
  <https://github.com/apirrone/Open_Duck_Mini_Runtime/blob/main/scripts/v2_rl_walk_mujoco.py> e di
  "Now You See That" [V]. Con servo da circa 300°/s e banda passante bassa, anche 25 Hz è difendibile:
  da decidere dopo l'identificazione.
- Stima di costo [S]: MLP 3x512 con 60 ingressi, circa 0,6 M di moltiplicazioni: decine o poche
  centinaia di microsecondi su un Cortex-A72. Encoder depth (3 conv su 58x87): sotto i 5 ms. Non sono
  misure.
- LattePanda: m3-8100Y ha AVX2; Celeron N4100 e N5105 **non hanno AVX** [R, non verificato su Intel
  ARK]. Una ricerca riportava che OpenVINO 2026 richiede AVX2 come minimo: **non confermato**, la
  pagina dei requisiti 2026 parla ancora di Atom con SSE4.2 [V]
  <https://docs.openvino.ai/2026/about-openvino/release-notes-openvino/system-requirements.html>.
  ONNX Runtime non dichiara un minimo AVX [R]. Per un MLP la differenza tra runtime è irrilevante:
  scegliere ONNX Runtime ovunque evita il problema.
- Integrazione: il container usa Ubuntu 24.04 (Python 3.12), per cui esiste la wheel cp312 aarch64
  [V]. Per un nodo C++20 la regola del repository è "vcpkg first": **non ho verificato** che il port
  `onnxruntime` di vcpkg compili per arm64-linux alla baseline fissata.

### Controindicazioni

- Lo strato servo va riscritto (18 canali in una transazione I2C per scheda, a ogni tick): finché
  scrive un motore ogni 50 ms nessuna policy a 50 Hz ha senso. Cambia ciò che l'hardware fa
  fisicamente: è una decisione da banco, come prescrive `doc/servos.md`.
- Jitter: Python + ROS 2 + camera sullo stesso Pi. Conta il p99, non la media.
- La policy deve passare dallo stesso cancello (`MotionGate`/`MotionHold`) e pubblicare su
  `joint_command`; i limiti di velocità attuali (30°/s) sono incompatibili con una policy e vanno
  ripensati, non rimossi.

### Dipendenze dai dati mancanti

Quale LattePanda; carico reale del Pi con SLAM e camera attivi (aree A, B).

---

## Raccomandazione netta

**Framework: mjlab (MuJoCo Warp) + RSL-RL, attuatori modellati con BAM o `DcMotorActuator` dopo
un'identificazione su banco, export ONNX, ONNX Runtime a 50 Hz sul computer di bordo.**
**Riserva: Isaac Lab 3.1 con `physics=newton_mjwarp`**, stessa fisica e stessa libreria RL.
Se l'host non ha una GPU NVIDIA Turing o successiva: Colab per iniziare, oppure Genesis.

Percorso incrementale suggerito, ognuno con un criterio di uscita [S]:

1. MJCF di Hexy con masse misurate; riprodurre in MuJoCo CPU le andature di `hexapod_gait` + IK.
2. Banco di identificazione su un HXT12K; il modello deve riprodurre gradino e pendolo.
3. Policy cieca su piano, osservazioni senza giunti; sim-to-sim in MuJoCo CPU; poi robot reale sospeso.
4. Terreno ruvido e gradini bassi con teacher privilegiato.
5. Student percettivo (griglia di altezze, poi eventualmente depth).

Decisione hardware che la ricerca suggerisce di mettere sul tavolo: **18 servo seriali con feedback
(per esempio Feetech STS3215)** eliminerebbero banco, osservazioni cieche e strato PCA9685, e hanno
modelli BAM pronti [V per i modelli; S per la valutazione]. Prezzo e coppia non verificati oggi.

## Benchmark proposti (non eseguiti)

**B1 — Latenza di inferenza sul Pi 4 (e sul LattePanda).** In un ambiente isolato, fuori dal
workspace. Lo script costruisce i due modelli con `onnx.helper`, senza PyTorch. Non l'ho eseguito.

```sh
python3 -m venv /tmp/policy-bench && . /tmp/policy-bench/bin/activate
pip install "onnxruntime==1.32.0" onnx numpy
cat > /tmp/policy-bench/bench.py <<'EOF'
import sys, time
import numpy as np
import onnxruntime as ort
from onnx import TensorProto as T, helper as h, numpy_helper as nh

rng = np.random.default_rng(0)


def w(name, *shape):
    return nh.from_array((rng.standard_normal(shape) * 0.05).astype(np.float32), name)


def finish(nodes, inits, out, n_out, in_shape, name):
    g = h.make_graph(nodes, name, [h.make_tensor_value_info("x", T.FLOAT, in_shape)],
                     [h.make_tensor_value_info(out, T.FLOAT, [1, n_out])], inits)
    m = h.make_model(g, opset_imports=[h.make_opsetid("", 17)])
    m.ir_version = 9
    return m


def mlp(n_in, hidden, n_out):
    nodes, inits, prev, d = [], [], "x", n_in
    dims = list(hidden) + [n_out]
    for i, o in enumerate(dims):
        inits += [w(f"W{i}", o, d), w(f"b{i}", o)]
        nodes.append(h.make_node("Gemm", [prev, f"W{i}", f"b{i}"], [f"g{i}"], transB=1))
        prev = f"g{i}"
        if i < len(dims) - 1:
            nodes.append(h.make_node("Elu", [prev], [f"a{i}"]))
            prev = f"a{i}"
        d = o
    return finish(nodes, inits, prev, n_out, [1, n_in], "mlp")


def cnn():  # 1x58x87 depth -> 3 conv stride 2 -> 128
    nodes, inits, prev, c = [], [], "x", 1
    for i, o in enumerate((16, 32, 64)):
        inits += [w(f"K{i}", o, c, 3, 3), w(f"c{i}", o)]
        nodes.append(h.make_node("Conv", [prev, f"K{i}", f"c{i}"], [f"v{i}"],
                                 kernel_shape=[3, 3], strides=[2, 2], pads=[1, 1, 1, 1]))
        nodes.append(h.make_node("Relu", [f"v{i}"], [f"r{i}"]))
        prev, c = f"r{i}", o
    nodes.append(h.make_node("Flatten", [prev], ["f"]))
    inits += [w("Wf", 128, 64 * 8 * 11), w("bf", 128)]
    nodes.append(h.make_node("Gemm", ["f", "Wf", "bf"], ["y"], transB=1))
    return finish(nodes, inits, "y", 128, [1, 1, 58, 87], "cnn")


def bench(label, model, shape, n, threads):
    open(f"/tmp/policy-bench/{label}.onnx", "wb").write(model.SerializeToString())
    so = ort.SessionOptions()
    so.intra_op_num_threads, so.inter_op_num_threads = threads, 1
    s = ort.InferenceSession(model.SerializeToString(), so, providers=["CPUExecutionProvider"])
    x, name = np.zeros(shape, np.float32), s.get_inputs()[0].name
    for _ in range(500):
        s.run(None, {name: x})
    t = np.empty(n)
    for i in range(n):
        t0 = time.perf_counter_ns()
        s.run(None, {name: x})
        t[i] = (time.perf_counter_ns() - t0) / 1e3
    p = np.percentile(t, [50, 99, 99.9])
    print(f"{label:10s} thr={threads} p50={p[0]:8.1f} us p99={p[1]:8.1f} us "
          f"p99.9={p[2]:8.1f} us max={t.max():8.1f} us")


threads = int(sys.argv[1]) if len(sys.argv) > 1 else 1
bench("mlp256", mlp(60, (256, 256, 256), 18), (1, 60), 20000, threads)
bench("mlp512", mlp(60, (512, 512, 512), 18), (1, 60), 20000, threads)
bench("cnn_depth", cnn(), (1, 1, 58, 87), 5000, threads)
EOF
cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor   # annotare il governor
taskset -c 3 python /tmp/policy-bench/bench.py 1            # un core, un thread
python /tmp/policy-bench/bench.py 2                         # due thread
```

Ripetere **con lo stack acceso** (nodo camera, ROS 2), perché il dato utile è il p99 sotto carico.
Criterio: p99 dell'MLP sotto 2 ms e della CNN sotto 20 ms lasciano il 90 % del periodo di 20 ms [S].

**B2 — OpenVINO sugli stessi modelli (solo x86, LattePanda).**

```sh
pip install "openvino==2026.5.1"
grep -o -w -E 'avx2?|sse4_2' /proc/cpuinfo | sort -u        # cosa supporta la CPU
benchmark_app -m /tmp/policy-bench/mlp512.onnx -d CPU -hint latency -niter 20000
benchmark_app -m /tmp/policy-bench/cnn_depth.onnx -d CPU -hint latency -niter 5000
```

`benchmark_app` è distribuito con la wheel [R]: verificare con `benchmark_app -h`.

**B3 — VRAM e throughput sull'host GPU.**

```sh
nvidia-smi --query-gpu=name,memory.total,driver_version --format=csv
git clone https://github.com/ERC-BPGC/SpiderBot.git && cd SpiderBot
for n in 512 1024 2048 4096; do
  uv run train Mjlab-Velocity-Rough-Spiderbot --env.scene.num-envs $n &   # fermare dopo ~3 min
  sleep 180; nvidia-smi --query-gpu=memory.used --format=csv,noheader; kill %1; wait
done
```

Annotare VRAM e passi al secondo dal log di RSL-RL. I nomi dei task sono dal README di SpiderBot [V];
il ciclo non è stato provato.

**B4 — Latenza comando → movimento del servo** (banco di D4): tempo tra il fronte del nuovo impulso
PWM e il primo scostamento dell'encoder, 100 ripetizioni, a vuoto e sotto carico.

## Vincoli per le altre aree

- **Host di training**: Linux, GPU NVIDIA Turing o successiva, driver ≥ 580 (≥ 595.58 per Isaac Lab
  3.1), container con NVIDIA Container Toolkit. Python ≥ 3.11 (mjlab) o 3.12 (Isaac Lab). Fissare
  `torch < 2.16` con mjlab 1.6.2.
- **Area F (formati)**: la raccomandazione richiede un **MJCF** di Hexy come artefatto di prima
  classe. Possibile attrito con una pipeline che mette USD al centro: Isaac Lab/Newton leggono USD,
  mjlab no. Da segnalare nella sintesi come conflitto potenziale. Masse e inerzie reali sono un
  prerequisito, non un dettaglio.
- **Area A (calcolo) e hardware**: serve un **IMU affidabile** letto a ≥ 50 Hz (quello della D455 sul
  Pi non lo è); lo strato servo va riscritto per aggiornare 18 giunti a 50 Hz; la risoluzione di
  comando del PCA9685 è circa 0,52° per passo. L'inferenza resta a bordo: nessun bisogno della GPU
  remota a runtime per la locomozione.
- **Aree B, C (percezione, terreno)**: se la policy usa una griglia di altezze, serve una mappa di
  elevazione locale centrata sul robot (indicativamente 1,6 x 1,0 m a 5 cm) a ≥ 10 Hz, con odometria.
  Se usa depth grezza, serve la depth ridotta a circa 87x58 a ≥ 10 Hz e clip a 2 m.
- **ROS 2**: nessun vincolo nuovo; Jazzy su Ubuntu 24.04 va bene (wheel cp312 aarch64 disponibili).
- **Licenze**: mjlab, MuJoCo, MuJoCo Warp, Newton, BAM, SpiderBot sono Apache-2.0; RSL-RL BSD-3 [R];
  ONNX Runtime MIT. Compatibili con MIT e uso commerciale. Evitare di copiare da Open_Duck_Playground
  e Now_You_See_That (nessuna licenza) e da extreme-parkour (licenza non standard).

## Non verificato

- Consumo di VRAM per numero di ambienti, per qualunque framework.
- Che GTX 16xx funzioni davvero; che Genesis su Vulkan/ROCm regga un training di locomozione.
- Latenza di inferenza su Pi 4 e LattePanda (nessuna misura pubblicata trovata per MLP).
- Assenza di AVX su N4100/N5105 e l'eventuale minimo AVX2 di OpenVINO.
- Distanza minima e rumore reali della D455; parametri del HXT12K (tutti).
- Port vcpkg di ONNX Runtime per arm64-linux.
- Lavori citati solo a memoria o da riassunto: Miki 2022, Hoeller 2024, DPL, StairMaster,
  arXiv 2606.02636, PMC6263914, The Open Ant (arXiv 2607.18488, letto solo l'abstract).
- Come Open Duck modella esattamente il gioco nel MJCF.

## Fonti

Tutte consultate il 25/12/2026.

| URL | Tipo | Cosa ne ho ricavato |
|---|---|---|
| <https://github.com/isaac-sim/IsaacLab> (README, release v3.1.0, `docs/source/isaaclab/installation.rst`, `docs/source/concepts/actuators.rst`, `.../sensors/ray_caster.rst`) | Repository e doc ufficiale | Multi-backend, Newton di default, requisiti GPU/driver/Python, deprecazione del percorso Kit, attuatori, ray caster |
| <https://github.com/mujocolab/mjlab> (README, `docs/source/*`, issue #753 #782 #784 #949) | Repository e doc ufficiale | Requisiti, terreni, sensori, attuatori, ritardo, progetti, limiti |
| <https://arxiv.org/abs/2601.22074> | Paper arXiv con codice | Scopo e limiti dichiarati di mjlab; nessun numero di throughput o VRAM |
| <https://github.com/google-deepmind/mujoco_playground> | Repository ufficiale | Passaggio a reaf-sim + MuJoCo Warp, elenco task, comando `sysid`, training su CPU |
| <https://github.com/google-deepmind/mujoco_warp> | Repository ufficiale | v4.2.0, parte di Newton, heightfield, batch renderer |
| <https://github.com/google-deepmind/mujoco> | Repository ufficiale | MuJoCo 4.2.0, MJX ancora presente |
| <https://github.com/newton-physics/newton> | Repository ufficiale | v1.9.0, Linux Foundation, solver, requisiti, import URDF/MJCF/USD |
| <https://github.com/Genesis-Embodied-AI/Genesis> | Repository ufficiale | v1.7.0, backend non NVIDIA dichiarati, Python, sensori |
| <https://github.com/google/brax> | Repository ufficiale | Non più mantenuto; MuJoCo Warp successore |
| <https://github.com/leggedrobotics/rsl_rl>, <https://github.com/Toni-SM/skrl>, <https://github.com/Denys88/rl_games> | Repository | Versioni e date |
| <https://github.com/leggedrobotics/legged_gym>, <https://github.com/haosulab/ManiSkill>, <https://github.com/kscalelabs/ksim> | Repository | Stato di manutenzione (scartati) |
| <https://github.com/Rhoban/bam> (README, release v1.2.0, `docs/identification/*`, `docs/usage/mjlab_gpu.rst`) | Repository e doc ufficiale | Servo già identificati, banco a pendolo, traiettorie, integrazione mjlab |
| <https://github.com/apirrone/Open_Duck_Mini>, <https://github.com/apirrone/Open_Duck_Playground>, <https://github.com/apirrone/Open_Duck_Mini_Runtime> | Repository | Uso di BAM, task con backlash, 50 Hz su Pi Zero 2W, assenza di licenza del Playground |
| <https://github.com/ERC-BPGC/SpiderBot>, <https://arxiv.org/abs/2609.26989> | Repository e paper | Esapode in mjlab con sim-to-real, servo Feetech, policy ONNX |
| <https://arxiv.org/abs/2412.10628> | Paper arXiv | Esapode a 18 giunti senza feedback che sale le scale con depth |
| <https://sim2real.github.io/assets/papers/2022/jabbour.pdf> | Paper di workshop | Bittle: servo senza encoder, banda morta di 1°, PyBullet |
| <https://arxiv.org/abs/2503.01255> | Paper arXiv | Attrito statico; fallimento dell'actuator network su un esapode |
| <https://arxiv.org/abs/2602.06382>, <https://github.com/Hellod035/Now_You_See_That> | Paper e repository | Pipeline di rumore depth, teacher-student, 50 Hz |
| <https://github.com/chengxuxin/extreme-parkour> | Repository | Configurazione depth, dipendenza da Isaac Gym e Python 3.8 |
| <https://github.com/ZiwenZhuang/parkour>, <https://github.com/leggedrobotics/elevation_mapping_cupy>, <https://github.com/HybridRobotics/Berkeley-Humanoid-Lite> | Repository | Solo metadati |
| <https://pypi.org/pypi/onnxruntime/json> (e `openvino`, `ai-edge-litert`, `ncnn`, `executorch`) | Indice ufficiale dei pacchetti | Versioni, date, wheel aarch64 e x86_64 |
| <https://docs.openvino.ai/2026/about-openvino/release-notes-openvino/system-requirements.html> | Doc ufficiale | CPU e sistemi supportati; nessun minimo AVX2 dichiarato |
| <https://docs.openvino.ai/2026/about-openvino/release-notes-openvino.html> | Doc ufficiale | Letta in parte (primi 200 000 caratteri): nessuna conferma del minimo AVX2 |
| Ricerche web su DPL, StairMaster, arXiv 2606.02636, PMC6263914, arXiv 2607.18488 | Riassunti di ricerca | Solo indicazioni, marcate [R] |
