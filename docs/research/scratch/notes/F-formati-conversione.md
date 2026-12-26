# Area F — Formati di descrizione del robot e pipeline di conversione

Note di ricerca. Data di consultazione di tutte le fonti: **25 dicembre 2026**.
Marcatura: **[V]** verificato oggi sulla fonte primaria, **[R]** riportato da terzi o da un
riassunto di ricerca non riletto sull'originale, **[S]** stima o ragionamento mio.

Nessun benchmark è stato eseguito e nulla è stato installato. Le versioni e le date vengono da
`gh api` e da `pypi.org/pypi/<pkg>/json` interrogati oggi.

---

## 0. Da dove si parte: cosa c'è davvero nel repository

Questi fatti condizionano tutte le risposte, quindi vanno prima.

- `src/hexapod_description/urdf/Hexapod.urdf` è stato **generato da Phobos 1.0.1** (commento in
  testa al file) a partire da `meshes/Hexy_final.blend` (11 MB). Le mesh DAE dichiarano
  `Blender 2.79.0` (2018), `Z_UP`, unità `meter`. [V]
- Il file contiene **26 link e 25 giunti: 18 `revolute` e 7 `floating`**. I sette floating sono
  `body_jnt` (da `root_jnt` al corpo) e sei `*_foot_jnt`, che **pendono da `root_jnt` e non dalla
  tibia**: sembrano i target IK del rig di Blender esportati come link, non pezzi della catena. [V]
  Conseguenza: ogni convertitore che non gestisce `floating` li scarta o fallisce, e un simulatore
  che li gestisce si ritrova sei corpi liberi da 1 g che cadono. [S]
- Limiti di tutti i 18 giunti: `lower=-1.5708 upper=1.5708 effort=1.274 velocity=3e-05`. [V]
  `effort` 1,274 N·m corrisponde a 13 kg·cm, il valore alto dei dati pubblicati del servo. [S, conto]
  `velocity` 3e-05 rad/s è un **segnaposto**: 0,17–0,20 s/60° danno 5,2–6,2 rad/s. [S, conto]
  Un simulatore che rispetta quel limite tiene il robot fermo.
- Masse e inerzie sono segnaposto (già segnalato nel contesto). [V]
- Ci sono **19 elementi `<collision>`**, tutti box. [V] `doc/simulation.md` afferma invece che "the
  URDF carries no collision geometry": la frase è superata o sbagliata, da correggere a parte.
- 15 mesh DAE, fino a 1,8 MB l'una (coxa), più quattro varianti di tibia per lato da circa 830 KB.
  Se le quattro varianti siano geometricamente identiche non l'ho verificato.
- **Tre vocabolari di nomi non collegati**: motori (`L_coxaA`), URDF (`L_front_coxa_jnt`), rig Maya
  (controlli Arise). `tools/maya/rig_mapping.json` dovrebbe contenere segni e offset per giunto ma è
  vuoto; quale tra A/B/C sia la zampa anteriore non è scritto da nessuna parte. [V, `doc/simulation.md`,
  `tools/maya/README.md`, `CLAUDE.md`]

Prima di qualunque conversione serve quindi **una pulizia dell'URDF**: togliere i sei link piede
floating (o riattaccarli alla tibia con giunti `fixed`, come frame del punto d'appoggio), sostituire
velocità, coppia, masse e inerzie con valori misurati, e fissare la tabella dei nomi.

### Ipotesi della ricerca preliminare risultate false o superate

| Ipotesi | Stato oggi |
|---|---|
| "MuJoCo 3.x con supporto USD" | MuJoCo è alla **4.2.0** (16/12/2026). Il supporto USD è ancora marcato *experimental and subject to frequent change*. [V] |
| Convertitori Newton in fase alpha | **Confermato**: entrambi i README dicono "currently an Alpha product". `urdf-usd-converter` 0.4.0 (05/11/2026), `mujoco-usd-converter` 0.11.0 (03/12/2026). [V] |
| Importer URDF/MJCF di Isaac come repository separati | I repository `urdf-importer-extension` e `mjcf-importer-extension` sono **archiviati** dal 24/07/2025. Gli importer vivono dentro Isaac Sim 6.3. [V] |
| `usd2urdf` / `usd_to_urdf` come progetti | Non ho trovato repository con questi nomi (404 su cinque tentativi). L'unico USD→URDF serio è l'estensione *USD to URDF Exporter* di Isaac Sim. [V] |
| `urdf2mjcf` di kscalelabs | Non archiviato ma **fermo dal 26/09/2025**. [V] |
| Schemi robotici AOUSD | Non ho trovato schemi AOUSD ratificati per attuatori o mimic. Ho trovato invece **REP-158** di Open Robotics, *accettata il 29/09/2026*, che standardizza il profilo USD per ROS. [V] |

---

## F1. Quale formato come sorgente unica di verità

### Conclusione provvisoria

**URDF generato da xacro, più un file di parametri misurati, come sorgente. USD, MJCF e SDF sono
derivati e non si modificano a mano.** USD è il formato di scambio verso Maya, Houdini e i
simulatori GPU, strutturato secondo REP-158. Lo dico a un esperto di USD sapendo che è
controintuitivo: il motivo non è che URDF sia migliore, è che **tutto ciò che gira sul robot legge
solo URDF**, e che la direzione USD→URDF è oggi la più debole dell'intera matrice. Alternativa di
riserva, praticabile proprio perché Hexy è un albero di 18 giunti rotoidali: USD come sorgente e un
piccolo esportatore USD→URDF scritto in casa. La rivaluterei tra 12–18 mesi.

### Candidati

| Formato | Manutenzione | Licenza | Chi lo legge nativamente | Maturità | Esito |
|---|---|---|---|---|---|
| URDF + xacro | `urdfdom` push 05/11/2026, `xacro` 09/12/2026, `robot_state_publisher` 23/12/2026 [V] | BSD-3 (xacro, rsp) [V] | RViz, rsp, pinocchio, MuJoCo, Isaac, Newton, Genesis, Rerun, Foxglove, Gazebo | Vecchio, limitato, universale | **Sorgente** |
| USD + UsdPhysics (+ `newton:`, `mjc:`) | OpenUSD 26.11.1 (21/10/2026); newton-usd-schemas 0.9.0 (07/12/2026) [V] | usd-core `LicenseRef-TOST-1.0`; schemi Newton Apache-2.0 [V] | Isaac, Newton, Genesis, MuJoCo (sperimentale), Maya, Houdini | Core stabile; estensioni robotiche v0.x sperimentali | **Derivato principale**; riserva come sorgente |
| MJCF | MuJoCo 4.2.0 (16/12/2026) [V] | Apache-2.0 [V] | MuJoCo, mjlab, Newton, Genesis, Isaac (import), pinocchio | Molto maturo, il più espressivo sulla fisica | Derivato. Scartato come sorgente: MJCF→URDF è la conversione peggiore |
| SDFormat | sdformat push 15/12/2026 [V] | Apache-2.0 [V] | Gazebo; ROS tramite plugin `sdformat_urdf` | Maturo, confinato a Gazebo | Derivato, solo se l'area simulazione sceglie Gazebo |

### Cosa esprime UsdPhysics e cosa no

Esprime [V, https://openusd.org/release/api/usd_physics_page_front.html]: `PhysicsScene`
(gravità), `RigidBodyAPI`, `MassAPI`, `CollisionAPI` e `MeshCollisionAPI`, `MaterialAPI` (attrito,
restituzione, densità), `CollisionGroup` e `FilteredPairsAPI`, i giunti (`Joint` generico tipo D6,
`FixedJoint`, `RevoluteJoint`, `PrismaticJoint`, `SphericalJoint`, `DistanceJoint`), `LimitAPI` e
`DriveAPI` multi-apply per grado di libertà, `ArticulationRootAPI`. La pagina lo definisce "a
baseline initial extension [...] the minimum set of common concepts required to represent rigid
body physics".

Tre trappole per chi viene dal mondo DCC:

- **Gli angoli sono in gradi**, URDF e MJCF compilato in radianti. "This physics extension
  therefore adopts degrees as the standard angular unit". [V] Un confronto ingenuo dei limiti tra
  formati sbaglia di un fattore 57,3.
- **L'inerzia è decomposta**: `physics:diagonalInertia` più `physics:principalAxes` (quaternione),
  non la matrice simmetrica a sei valori di URDF. Va confrontata dopo aver ricomposto il tensore.
  [V, REP-158 §1.3]
- **Massa 0 non vuol dire statico**: UsdPhysics legge 0 come "non specificato" e ricalcola dalla
  densità di default 1000 kg/m³. [V, REP-158 §1.3 e changelog di `mujoco-usd-converter` 0.10.0]
- I giunti non sono gerarchia: un `PhysicsJoint` lega `body0` e `body1` per relazione, e l'albero
  cinematico va ricostruito da lì, non dal namespace. [V, REP-158 §1.3]

Non esprime, con la soluzione che ciascuno ha adottato [V,
https://github.com/newton-physics/urdf-usd-converter/blob/main/docs/concept_mapping.md]:

| Concetto | In UsdPhysics core | Dove finisce oggi |
|---|---|---|
| Limite di velocità del giunto | no | `newton:velocityLimit` (NewtonJointAPI), in gradi/s |
| Limite di sforzo del giunto | solo `maxForce` sul drive | attributo custom `urdf:limit:effort` |
| Smorzamento e attrito passivi | no | `newton:damping`, `newton:friction` |
| Mimic joint | no ("In USD there is no equivalent concept") | `NewtonMimicAPI` oppure `mjc:` |
| Attuatori | solo `DriveAPI` (PD con forza massima) | `MjcActuator` di MjcPhysics |
| Trasmissioni | no | N/A: "not well specified in URDF and therefore cannot map to USD" |
| Sensori | no | N/A nel convertitore; registro di schemi previsto da REP-158 §4.2.4 |
| Giunto `floating` | non è un giunto | corpo rigido non vincolato |
| Tendini, keyframe, siti | no | `MjcTendon`, `MjcKeyframe`, `MjcSiteAPI` |
| Interfacce ROS (topic, TF, nomi) | no | `RosContextAPI`, `RosTopicAPI`, `RosFrameAPI`, `ros:joint:name` di REP-158 |

Per Hexy contano solo le prime tre righe e gli attuatori: niente mimic, niente trasmissioni, niente
loop chiusi. È un caso facile.

### Stato del lavoro AOUSD / Newton / Open Robotics

- **Newton** è un progetto Linux Foundation, v1.9.0 del 10/12/2026, Apache-2.0. [V] I suoi schemi
  USD sono dichiarati così: "currently in a v0.x development phase. The schemas are considered
  experimental and could change", e si propongono come "a proving and staging ground for physics
  parameters that should eventually be eligible for promotion into the UsdPhysics standard". [V,
  https://github.com/newton-physics/newton-usd-schemas] Sono *codeless*: si registrano con un
  `import` e non richiedono di ricompilare USD.
- **MjcPhysics** è lo schema di Google DeepMind per ciò che UsdPhysics non copre. Il documento di
  mappatura MJCF↔USD è "a collaboration between Google DeepMind and NVIDIA" e "will be made public
  once the project moves out of the alpha phase". [V, README di `mujoco-usd-converter`]
- **REP-158** ("OpenUSD Conventions for Simulation Asset Interoperability in Open Source
  Robotics"), autori Robotec.ai, NVIDIA, Ekumen; *Accepted*, risoluzione del 29/09/2026. [V,
  https://github.com/openrobotics/reps/blob/main/_posts/rep-0158:2006.md] Punti che ci riguardano:
  - `metersPerUnit = 1.0`, `kilogramsPerUnit = 1.0`, `upAxis = "Z"`, obbligatori; niente rotazioni
    sul nodo radice per raddrizzare la geometria (§1.1).
  - Stratificazione obbligatoria: `geometries.usdc`, `materials.usda`, `base.usda` (solo gerarchia
    di Xform), `physics.usda` (solo UsdPhysics puro), `ros.usda`, più un layer per motore
    (`mujoco.usda`, `isaac.usda`) per ciò che non è ratificato (§1.2.1, §1.4).
  - `ros:joint:name` come unica fonte dell'identità ROS del giunto (§2.10).
  - "conversions are inherently lossy" verso URDF, SDF, MJCF, perché mancano schemi per
    `<transmission>` e `<actuator>` (§3.8).
  - "only the core standard specification has been ratified so far, leaving many key features for
    robotics uncovered" (Motivation).
  - Strumenti: `ros-simulation/openusd-schemas` con `ros-usd-check` (CLI Python) e il plugin
    `usdRosValidators` per `usdchecker`, OpenUSD ≥ 26.05. Ultimo push **09/09/2026**, 7 stelle: è
    giovane, e il *sanitizer* è ancora al futuro nel testo della REP. [V]
- **AOUSD**: [R] da un comunicato Linux Foundation del 21/07/2026 e dal blog NVIDIA, il Physics
  Working Group lavora a deformabili e a uno schema fisico normativo; non ho trovato una specifica
  ratificata per attuatori o articolazioni. Non ho aperto le pagine dei gruppi di lavoro AOUSD:
  **non verificato sulla fonte primaria**.

Questa stratificazione è esattamente il modello mentale di una pipeline VFX (geo / look / rig /
fx), ed è il motivo per cui conviene adottarla anche se USD non è la sorgente.

### Chi legge cosa

| Strumento (versione) | URDF | MJCF | SDF | USD | Mesh accettate | Requisiti |
|---|---|---|---|---|---|---|
| `robot_state_publisher`, RViz2 (Jazzy) | nativo | no | via plugin `sdformat_urdf` [V repo] | no | assimp + `.mesh` di OGRE [V sorgente `mesh_loader.cpp`]; in pratica STL, DAE, OBJ | CPU, ARM64 |
| Gazebo Harmonic e successivi | via parser URDF di sdformat (urdfdom) [V README] | no | nativo | solo con `gz-usd`, da compilare contro **OpenUSD v24.08, unica versione supportata** [V] | Collada, OBJ, STL, più assimp (glTF, FBX) [V elenco dei loader in gz-common] | CPU; rendering con GPU |
| MuJoCo 4.2.0 | nativo (sottoinsieme) | nativo | no | sperimentale, plugin `usd_decoder` [V] | **solo STL binario, OBJ, MSH: niente DAE** [V XMLreference] | CPU, ARM64 (`mujoco-core` ha wheel aarch64 [V]) |
| Isaac Sim 6.3 / Isaac Lab 3.1.0 | importer 1.5.0 → USD | importer → USD | no | nativo | converte tutto in USD | **GPU RTX**, Ubuntu 24.04/26.04 o Windows 11 [V README] |
| Newton 1.9.0 | [R] `add_urdf` | [R] `add_mjcf` | no | `add_usd`, con resolver per `newton:`, `mjc:`, PhysX [V docs] | da USD | Warp; GPU consigliata [R] |
| Genesis 1.7.0 | sì | sì | no | sì [V README: "URDF, MJCF, OBJ, GLB, USD"] | OBJ, GLB, ... | GPU consigliata [R] |
| pinocchio 4.1.0 | sì | sì | sì [V README] | no | — | CPU, wheel `pin` aarch64 [V] |
| Rerun 0.47.0 | importer integrato [V] | non menzionato | no | non menzionato | STL, OBJ, GLB/glTF, DAE; **texture dei materiali non supportate** [V] | CPU/GPU |
| Foxglove | da parametro, topic, URL, file [V] | non menzionato | no | non menzionato | GLB (preferito), STL, DAE, OBJ [V] | — |

`mujoco-usd` (il decoder USD precompilato) esiste solo per **Linux x86_64, Windows x86_64, macOS
arm64, Python 3.11–3.13**. [V, PyPI e `doc/OpenUSD/building.rst`] Sul Pi non c'è. `usd-core` 26.11
e `usd-exchange` 3.1.0 hanno invece wheel aarch64. [V]

### Controindicazioni e limiti

- URDF non descrive attuatori né contatti: il modello del servo (guadagno, coppia massima, velocità
  massima, ritardo) vive comunque fuori, in un frammento MJCF o in un layer USD. La "sorgente unica"
  è in realtà **URDF + parametri**, e il file di parametri è la parte che conta.
- Gli schemi `newton:` e `mjc:` cambiano spesso: tra una release e l'altra di
  `mujoco-usd-converter` sono spariti attributi (`mjc:solmix` con MuJoCo 4.1). [V changelog] Un USD
  derivato si rigenera; un USD sorgente andrebbe migrato a mano.
- Fissare la sorgente su URDF vuol dire che l'utente lavora in XML e non nel formato che conosce.
  Mitigazione: xacro è una macro per zampa istanziata sei volte, cioè lo stesso concetto del nodo
  `Hexapod_Leg` di Arise.

### Dipendenze dai dati mancanti

- **Host con GPU**: se non è x86_64 con RTX, Isaac Sim esce dal quadro e restano MuJoCo e Newton.
- **LattePanda al posto del Pi**: su x86_64 si sbloccano `mujoco-usd` e `bpy`; la raccomandazione
  non cambia, cambia solo dove può girare la validazione completa.
- **Uso commerciale**: tutte le licenze della strada raccomandata sono permissive.

### Incognite e come verificarle

- `urdf-usd-converter` produce un asset conforme a REP-158? Eseguire `ros-usd-check` sull'output.
- MuJoCo 4.2 carica quell'USD sul nostro host? Serve la macchina x86_64.
- Newton legge `add_urdf` direttamente? Non verificato oggi; leggere
  `newton.ModelBuilder` nella documentazione.

---

## F2. Dal rig Maya alla descrizione del robot

### Conclusione provvisoria

**Non esiste un esportatore mantenuto Maya→URDF né Houdini→URDF, e maya-usd non scrive giunti
UsdPhysics da solo.** La sincronizzazione realistica non è un'esportazione ma un **test**: rig e
descrizione condividono un file di costanti (lunghezze dei segmenti, pivot, assi) e uno script in
`mayapy` verifica che la posa di riposo del rig coincida con la cinematica diretta dell'URDF. Il rig
cambia solo quando cambia l'hardware, quindi un controllo che fallisce costa meno di un
esportatore da mantenere.

### Candidati

| Strumento | Manutenzione | Licenza | Cosa fa davvero | Esito |
|---|---|---|---|---|
| maya-usd 0.38.0 | release 18/11/2026, push 23/12/2026 [V] | API GitHub: non rilevata; Apache-2.0 [R] | Esporta gerarchia, mesh, UsdSkel, animazione. Per gli schemi API offre il meccanismo `SchemaApiAdaptor`/`Adaptor` in Python [V doc `SchemaAPI_Import_Export_in_Python.md`]; nel repository l'unico uso fisico è un adattatore di test (`test/lib/usd/plugin/bulletAdaptor.cpp`) [V nome del file, contenuto non letto] | **Usare** per geometria e gerarchia |
| Esportatore Maya→URDF di terzi | ricerca GitHub "maya urdf", "urdf maya plugin", "maya urdf exporter": solo `rkrawczyk9/DeepWalkerAnims` (2023, 1 stella, senza licenza) [V] | — | Retargeting di animazione, non export del modello | Scartato: non esiste |
| Arise Rig Export | — | commerciale | [R] dalla documentazione Arise: esporta FBX con scheletro e geometria; da 1.13.00 azioni di export personalizzate in Python. Nessuna traccia di export USD | Utile come gancio per lanciare lo script di dump |
| Houdini Solaris | — | commerciale | Le classi UsdPhysics sono nell'HDK [V titolo della pagina HDK]. **Non ho trovato un LOP che crei giunti UsdPhysics da vincoli RBD**: non verificato | Autoring via Python LOP o Configure Primitive [S] |
| Phobos (Blender) | release 2.0.2 del 13/05/2025, push 14/07/2026; il README cita già una 2.1.0 [V] | BSD-3 [V] | Modella e esporta URDF, SDF, SMURF; da 2.0 anche pacchetto Python e CLI. `bl_info` chiede Blender ≥ 3.3 [V]. È lo strumento che ha generato l'URDF attuale | Riserva, vedi sotto |
| `HoangGiang93/urdf_importer` | push 28/09/2026, 147 stelle [V] | MIT | Importa URDF in Blender | Utile per ispezione |
| `robotology/blender-robotics-utils` | fermo dal 04/12/2024 [V] | — | Utility di export/controllo | Scartato: fermo |
| onshape-to-robot | push 16/12/2026 [V] | MIT | CAD Onshape → URDF/SDF/MuJoCo | Scartato: il modello non è in Onshape |

### Flusso proposto

```
config/hexy_params.yaml   lunghezze, pivot, assi, masse, limiti, dati servo, tabella dei nomi
        │
        ├─► xacro ─► hexy.urdf ─► (MJCF, USD, SDF)          [automatico]
        │
        └─► letto dal nodo Arise Hexapod_Leg per piazzare le guide   [piccola modifica al rig]

Maya ── script mayapy ──► confronto posa di riposo rig ↔ FK dell'URDF   [test, non export]
USD derivato ──► riferito in Maya (maya-usd) e in Solaris come "robot vero" accanto al rig
```

La direzione Maya→descrizione si riduce a **un dump dei pivot delle guide** (posizione e asse di
ogni giunto, convertiti da cm Y-up a m Z-up) dentro `hexy_params.yaml`. È uno script di poche
decine di righe, da lanciare quando si cambia la geometria.

### Cosa resta manuale, senza sconti

- **Masse e inerzie**: pesare i pezzi. Le inerzie si possono poi derivare da mesh e massa con
  `trimesh` o con il compilatore di MuJoCo (`inertiafromgeom`), ma la massa va misurata.
- **Limiti reali dei giunti**: oggi sono ±90° di default, la corsa meccanica non è misurata.
- **Collisioni**: primitive scelte a mano. I box esistenti sono un buon punto di partenza.
- **Modello dell'attuatore**: coppia, velocità, guadagno. Senza feedback dai servo è una stima da
  banco.
- **Attrito del piede** e parametri di contatto.
- **La tabella dei nomi e dei segni**: A/B/C ↔ front/mid/back e il segno di ogni giunto si scoprono
  solo muovendo un motore alla volta. `calibrate_mapping.py` esiste già per questo. [V]

### Controindicazioni

- Phobos 1.0.1 su Blender 2.79 è la catena che ha prodotto l'URDF attuale. Riaprirla con Phobos 2.x
  richiede di migrare il modello ("make sure to have a backup", dal README). [V] Non ho verificato la
  compatibilità di Phobos con Blender 4.x o 5.x.
- **Blender 5.0 ha rimosso Collada**; la 4.5 LTS è l'ultima a importarlo ed esportarlo. [R, post di
  uno sviluppatore Blender su devtalk citato dalla ricerca; non ho aperto le note di rilascio] Le
  mesh attuali sono tutte DAE.
- Tenere due sorgenti geometriche (`.blend` e scena Maya) garantisce una deriva. Va deciso quale
  delle due è il master della geometria.

### Dipendenze dai dati mancanti

Dove vive oggi la geometria "vera": nel `.blend` del 2018, nella scena Maya, o in un CAD? Se esiste
un CAD, è quello il master e sia il rig sia l'URDF derivano da lì.

### Incognite

- maya-usd importa correttamente un asset stratificato REP-158 con payload? Provare con l'output
  del convertitore.
- Houdini ha nodi dedicati a UsdPhysics nella versione in uso? Cercare nella documentazione della
  propria versione.

---

## F3. Matrice di conversione

### Conclusione provvisoria

Le conversioni affidabili partono tutte **da URDF**. Quelle **verso** URDF sono deboli o legate a
Isaac Sim. FBX non porta semantica fisica: entra ed esce solo come geometria, scheletro e
animazione. Con URDF come sorgente servono tre strumenti: il compilatore di MuJoCo,
`urdf-usd-converter`, e `gz sdf` se si usa Gazebo.

### Matrice (riga = da, colonna = a)

| da \ a | URDF | MJCF | SDF | USD | FBX |
|---|---|---|---|---|---|
| **URDF** | — | **Compilatore MuJoCo** | **`gz sdf -p`** | **`urdf-usd-converter`** | via USD o Blender |
| **MJCF** | debole | — | via URDF | `mujoco-usd-converter` | via USD |
| **SDF** | parziale | [R] `gz-mujoco` | — | `gz-usd` | nessuno |
| **USD** | exporter Isaac Sim | decoder MuJoCo | `gz-usd` | — | Adobe `usdfbx`, Maya, Blender |
| **FBX** | solo mesh | solo mesh | solo mesh | Adobe `usdfbx`, Maya, Blender | — |

### Dettaglio per coppia

| Coppia | Strumento migliore | Licenza | Ultima attività | Maturità | Cosa si perde |
|---|---|---|---|---|---|
| URDF→MJCF | Compilatore MuJoCo (`MjSpec.from_file`, salvataggio XML) | Apache-2.0 | 4.2.0, 16/12/2026 [V] | Alta | Per default sugli URDF `discardvisual=true` e `fusestatic=true` [V]; nessun attuatore; mesh DAE non lette |
| | `urdf2any` 0.3.0 | Apache-2.0 | 10/10/2026 [V] | Bassa: **1 stella, autore singolo**, ma CI contro Isaac Lab e MuJoCo | Solo revolute, continuous, prismatic, fixed; niente mimic né sensori [V]. Legge DAE via trimesh e aggiunge gli attuatori |
| | `kscalelabs/urdf2mjcf` 0.2.39 | MIT | 26/09/2025 [V] | Fermo | — |
| | `eric-heiden/URDF2MJCF` | nessuna | 2018 [V] | Abbandonato | — |
| URDF→USD | `urdf-usd-converter` 0.4.0 (Newton) | Apache-2.0 | release 05/11/2026, push 18/12/2026 [V] | **Alpha dichiarata** | Trasmissioni, `<gazebo>`, sensori: N/A. `effort` → attributo custom. `floating` → nessun giunto. Legge OBJ, DAE, STL [V] |
| | Importer URDF di Isaac Sim 6.3 (ext 1.5.0) | repo Apache-2.0; il build chiede di accettare la NVIDIA Software License [V] | 18/12/2026 [V] | Alta | Richiede GPU RTX. Script `urdf_import.py` da riga di comando [V] |
| | `urdf2any` | vedi sopra | | | USD in stile Isaac Lab, non REP-158 |
| URDF→SDF | `gz sdf -p file.urdf` (sdformat) | Apache-2.0 | 15/12/2026 [V] | Alta [R] | [R] Fonde i link uniti da giunti fixed salvo istruzioni contrarie. Comando non rieseguito oggi |
| URDF→FBX | Nessuno diretto degno di nota. `PiggyGaGa/URDF2FBX` (MIT, 02/2025, 9 stelle) [V]; oppure URDF→USD→FBX | — | — | Bassa | Tutta la fisica |
| MJCF→URDF | `iory/mjcf2urdf` | MIT | **2020** [V] | Abbandonato | Attuatori, tendini, vincoli, default, contatti. Repository del 2026 con 0–1 stelle non valutati |
| MJCF→USD | `mujoco-usd-converter` 0.11.0 (Newton) | Apache-2.0 | 03/12/2026 [V] | **Alpha dichiarata** | Usa corpi rigidi annidati (USD ≥ 25.11): "some existing applications may not support this style of nesting" [V] |
| | Plugin *MJCF file format* di MuJoCo | Apache-2.0 | 4.2.0 | Sperimentale | Apre un `.xml` MJCF come layer USD in qualsiasi applicazione USD [V]; richiede MuJoCo compilato con USD |
| | `LightwheelAI/mjcf2usd` | Apache-2.0 | 08/08/2025 [V] | Fermo | Estensione di Isaac Sim |
| MJCF→SDF | Non cercato a fondo. Passare da URDF | — | — | — | — |
| SDF→URDF | `ros/sdformat_urdf` | API GitHub: non rilevata | 18/12/2026 [V] | — | **Non è un convertitore di file**: è un plugin che fa leggere SDF agli strumenti ROS come strutture URDF [V descrizione] |
| SDF→MJCF | [R] `gazebosim/gz-mujoco` | — | **non verificato oggi** | — | — |
| SDF→USD, USD→SDF | `gz-usd` (`sdf2usd`, `usd2sdf`) | Apache-2.0 | push 20/11/2026, **nessuna release** [V] | Media | Solo OpenUSD v24.08; va compilato da sorgente con sdformat [V] |
| USD→URDF | *USD to URDF Exporter* di Isaac Sim | vedi Isaac | 6.3 | Media | Solo giunti prismatic, revolute, fixed; struttura ad albero; link di tipo Xform; mesh scritte in **OBJ**; "some body names might be overridden". Documentato solo il flusso da GUI [V] |
| | Script proprio con `pxr` | — | — | — | Per 18 giunti rotoidali ad albero è un lavoro piccolo [S]; da mantenere |
| | `NTHuyenTran/usd-to-urdf-converter`, `bresilla/urdf2usd` | MIT / nessuna | 09/2026, 04/2026, 0 stelle [V] | Non valutabile | — |
| USD→MJCF | Decoder USD di MuJoCo | Apache-2.0 | 4.2.0 | Sperimentale | Solo x86_64 con i wheel precompilati [V] |
| | `LightwheelAI/usd2mjcf` | Apache-2.0 | 27/07/2026, nessuna release [V] | Bassa | Python 3.10 nelle istruzioni [V] |
| USD→FBX, FBX→USD | Adobe `USD-Fileformat-plugins` 2026.12 (`usdcat in.fbx -o out.usd` e viceversa) | API GitHub: non rilevata; Apache-2.0 [R] | 18/12/2026 [V] | Alta | La fisica. Richiede **FBX SDK 2020.3.9** e dichiara OpenUSD **23.08–25.11** [V]: contro OpenUSD 26.x la compatibilità va provata |
| | `mayapy` + maya-usd | — | — | Alta | La fisica. È la strada già disponibile |
| | Blender headless | GPL-3 | 5.3.1 [V wheel `bpy`] | Alta | La fisica; convenzioni di assi e scala da fissare |
| FBX→URDF/MJCF/SDF | Nessuno sensato. Estrarre le mesh e riferirle | — | — | — | FBX non ha limiti, masse, collisioni |

### Strumenti di supporto

| Strumento | Versione, data | Licenza | Ruolo | Note |
|---|---|---|---|---|
| `usdcat`, `usdchecker`, `usdzip` | OpenUSD 26.11.1, 21/10/2026 [V] | `LicenseRef-TOST-1.0` su PyPI [V]; uso commerciale consentito [R] | Ispezione e validazione USD | `usd-core` ha wheel aarch64, Python 3.11–3.14 [V] |
| assimp (`assimp export`) | push 22/12/2026 [V] | BSD-3 modificata [R] | DAE→OBJ/STL/glTF | `assimp-py` 1.2.0 con wheel aarch64 [V] |
| trimesh | 5.2.6, 21/12/2026 [V] | MIT | Mesh in Python, inerzie da volume | Puro Python |
| pycollada | 0.9.3, 01/2026 [V] | BSD | Lettura DAE | Usato da `urdf-usd-converter` |
| Blender headless / `bpy` | 5.3.1, 08/12/2026 [V] | GPL-3 | Coltellino svizzero DAE/FBX/glTF/USD | Wheel `bpy` Linux **solo x86_64**, Python 3.13 esatto [V]. Collada rimosso dalla 5.0 [R] |
| FBX SDK Autodesk | 2020.3.x | Proprietaria, gratuita | Lettura e scrittura FBX | [R] Uso commerciale consentito per software che vi si collega; ridistribuire l'SDK stesso richiede consenso scritto. **Testo di licenza non letto sull'originale Autodesk** |
| ufbx | push 23/12/2026 [V] | MIT oppure dominio pubblico [V] | Lettura FBX senza SDK | Sola lettura. Binding Python `ufbx` 0.0.5 con wheel aarch64 [V] |
| FBX2glTF (facebookincubator) | push 27/03/2026 [V] | BSD-3 [V] | FBX→glTF | "only version 2019.2 of the FBX SDK is supported" [V]. Il fork Godot è fermo dal 11/2024 [V] |
| guc | push 25/05/2026 [V] | Apache-2.0 | glTF→USD con MaterialX | — |
| COLLADA2GLTF (Khronos) | push 18/09/2026 [V] | non rilevata | DAE→glTF | — |
| `obj2mjcf` | **archiviato**, 10/2024 [V] | MIT | — | Scartato |
| yourdfpy | 0.0.60, 01/2026 [V] | MIT | Parser URDF, FK, visualizzazione | — |
| urchin (erede di urdfpy) | 0.0.31, 06/11/2026 [V] | MIT | Parser URDF, FK | — |
| pinocchio (`pin`) | 4.1.0, 08/07/2026 [V] | BSD-2 (repo), BSD-3 (wheel) [V] | Dinamica, FK, masse; legge URDF, SDF, MJCF | Wheel aarch64 [V] |
| `robot_descriptions.py` | push 15/12/2026 [V] | Apache-2.0 | Accesso a 220+ descrizioni | Non converte: è un corpus di esempi e di test. https://robotdescriptions.com/ non aperto oggi |

### Controindicazioni

- I due convertitori Newton sono alpha e cambiano in modo incompatibile: 0.4.0 ha rinominato input
  dei materiali, la versione non rilasciata toglie Python 3.10. [V changelog] **Fissare le versioni.**
- `urdf2any` è l'unico che scrive USD e MJCF dalla stessa rappresentazione intermedia, ed è per
  questo attraente; ma dipende da una persona sola.
- Il compilatore di MuJoCo, sugli URDF, butta le mesh visuali e fonde i corpi statici se non gli si
  dice di non farlo, e non legge DAE.

### Incognite

- Licenze di maya-usd, Adobe plugins, sdformat_urdf, assimp: l'API GitHub non le classifica. Aprire
  i file `LICENSE` prima di un uso commerciale.
- `gz-mujoco` e `robotdescriptions.com`: non verificati oggi.

---

## F4. FBX e formato delle mesh

### Conclusione provvisoria

**FBX è una foglia, mai una sorgente**: mesh, scheletro e animazione cotta, per chi non legge USD
(motori di gioco, altri reparti). La conversione batch passa da `mayapy`, che c'è già. **Le mesh
DAE vanno migrate**: MuJoCo non le legge e Blender non le esporta più. Proposta: **OBJ per il
visuale, STL binario o primitive per le collisioni**, generati da un master USD o dal `.blend`.

### Formati mesh per consumatore

| Consumatore | STL | OBJ | DAE | glTF/GLB | USD | Fonte |
|---|---|---|---|---|---|---|
| MuJoCo 4.2 | sì (binario) | sì | **no** | no | sperimentale | [V] XMLreference |
| `urdf-usd-converter` | sì | sì | sì | no | — | [V] README |
| Gazebo (gz-common) | sì | sì | sì | sì, via assimp | via gz-usd | [V] loader nel sorgente |
| RViz2 | sì | sì [R] | sì | dipende da assimp [R] | no | [V] usa assimp |
| Rerun | sì | sì | sì | sì | non menzionato | [V] |
| Foxglove | sì | sì | sì | sì (preferito) | non menzionato | [V] |
| Isaac Sim | converte in USD; l'exporter URDF scrive OBJ | | | | nativo | [V] |

OBJ e STL sono l'unica coppia letta da tutti. GLB è migliore per le dashboard ma MuJoCo non lo
legge. STL non porta UV né materiali, quindi va bene solo per le collisioni. [V, concept mapping]

### FBX: cosa trasportare

- **Solo mesh**: inutile, OBJ o USD fanno meglio.
- **Mesh + scheletro + animazione cotta**: l'unico caso d'uso sensato, per consegnare a Unreal o
  Unity una camminata registrata dal robot.
- Il rig Arise (controlli, IK) non sopravvive a FBX: passa solo lo scheletro. [R, documentazione
  Arise]

### Strumenti batch senza GUI

| Strumento | Affidabilità | Vincolo |
|---|---|---|
| `mayapy` con plugin FBX e maya-usd | Alta: è il riferimento del formato | Licenza Maya sulla macchina di build |
| Houdini (`hython`) | Alta | Licenza |
| Adobe `usdfbx` tramite `usdcat` | Alta [R] | FBX SDK da installare a parte; versione di USD da allineare |
| Blender `-b -P script.py` | Buona, con attenzione ad assi e scala | Solo x86_64 se via wheel; GPL solo per lo strumento |
| FBX SDK + binding Python | Alta | Licenza proprietaria; binding da generare dall'SDK installato [R] |
| ufbx | Buona in lettura | Non scrive |

### Controindicazioni

- Le mesh attuali sono pesanti per quello che sono (coxa 1,8 MB di XML). RViz sul Pi gira in
  software: vale la pena decimare il visuale.
- Convertire le mesh cambia gli hash e i percorsi: va fatto in un solo cambio, con il test
  `test_every_mesh_exists` che già protegge i riferimenti. [V]

### Incognite

- Le quattro varianti di tibia per lato sono istanze della stessa geometria? Confrontare i vertici
  con trimesh.
- I DAE hanno materiali o texture incorporati che l'URDF usa? L'URDF dichiara materiali propri
  (`coxa_mat`, ...) [V]; il contenuto dei DAE non l'ho controllato.

---

## F5. Design della conversione automatica

### Conclusione provvisoria

Una catena `sorgente → build → validazione → golden`, eseguita come **test `colcon`/pytest** nel
pacchetto `hexapod_description` e come hook locale, perché il repository non ha CI. Sul Pi gira la
parte leggera (xacro, MuJoCo, pinocchio, USD core); la parte che richiede x86_64 o GPU (decoder USD
di MuJoCo, Blender, Isaac, Newton) gira sull'host remoto. Il controllo che conta è la **cinematica
diretta confrontata tra formati su pose casuali**: è quello che scopre assi invertiti e unità
sbagliate.

### Stadi

| Stadio | Ingresso | Uscita | Strumento |
|---|---|---|---|
| 0. Sorgente | `hexy.urdf.xacro`, `hexy_params.yaml`, mesh master | — | a mano |
| 1. Espansione | xacro + parametri | `hexy.urdf` | `xacro` (Jazzy) |
| 2. Mesh | master | OBJ visuale, STL collisione | trimesh o `assimp export`; Blender 4.5 LTS solo se serve Collada |
| 3. MJCF | `hexy.urdf` + `hexy_actuators.xml` scritto a mano | `hexy.xml` | compilatore MuJoCo |
| 4. USD | `hexy.urdf` | asset stratificato | `urdf_usd_converter --strict`, poi uno script `pxr` che aggiunge `ros:joint:name` e il layer `mujoco.usda` |
| 5. SDF (opzionale) | `hexy.urdf` | `hexy.sdf` | `gz sdf -p` |
| 6. FBX (opzionale) | USD + animazione | `.fbx` | `mayapy` |

Gli attuatori stanno in un file a parte incluso dal MJCF, perché URDF non li può contenere e perché
rigenerare il MJCF non deve cancellarli.

### Controlli, con lo strumento per ciascuno

| Controllo | Strumento concreto |
|---|---|
| L'URDF è valido | `check_urdf` (urdfdom), più i test esistenti in `test_urdf.py` |
| Nessun giunto `floating`, nessun link orfano | pytest su ElementTree, estensione di `test_urdf.py` |
| L'USD è ben formato | `usdchecker` |
| L'USD rispetta REP-158 | `ros-usd-check` |
| Gli schemi Newton sono coerenti | validazione di `newton-usd-schemas` (extra `validation`) [V README] |
| Caricamento headless | `mujoco.MjModel.from_xml_path`; `pinocchio.buildModelFromUrdf` e `buildModelFromMJCF`; `Usd.Stage.Open`; sull'host: `newton.ModelBuilder.add_usd`, `urdf_import.py --test` di Isaac |
| Numero di giunti attuati = 18, stessi nomi | confronto di insiemi attraverso la tabella dei nomi |
| Massa totale | `pinocchio.computeTotalMass` ↔ somma di `mjModel.body_mass` ↔ somma di `physics:mass` |
| Inerzie | ricomporre il tensore USD da `diagonalInertia` e `principalAxes` e confrontarlo con URDF e MuJoCo, tolleranza relativa |
| Limiti dei giunti | URDF (rad) ↔ `jnt_range` di MuJoCo (rad) ↔ `physics:lowerLimit` (**gradi**) |
| Cinematica diretta | N pose casuali entro i limiti: posizione dei sei piedi con pinocchio (URDF) ↔ `mj_kinematics` (MJCF) ↔ USD caricato in MuJoCo o Newton sull'host; tolleranza dell'ordine di 1e-6 m [S] |
| Coerenza con il codice del robot | le stesse pose passate alla cinematica di `hexapod_model` (C++) |
| Coerenza con il rig | script `mayapy`: posa di riposo del rig ↔ FK dell'URDF a zero |
| Unità e assi dell'USD | `UsdGeom.GetStageMetersPerUnit == 1`, `GetStageUpAxis == Z`, `kilogramsPerUnit == 1` |
| Regressione | dump canonico in JSON (nomi, genitori, assi, limiti, masse, FK di riferimento) versionato; il test fallisce su una differenza non dichiarata |

### Unità, assi, nomi

- **Il robot è Z-up, metri, radianti** (REP 103, richiamata da REP-158). L'asset USD è Z-up, metri,
  kg, **gradi**. Maya è Y-up, centimetri. La conversione si fa **all'import in Maya**, mai
  ruotando la radice dell'asset: REP-158 §1.1 lo vieta esplicitamente. [V]
- Le rotazioni nell'USD conforme sono `translate` + `orient`, non Euler né matrici 4×4. [V §1.1]
- **Nomi**: una sola tabella in `hexy_params.yaml` con quattro colonne: motore, giunto URDF,
  controllo del rig, segno e offset. Da lì si generano `ros:joint:name`, la mappa del bridge e
  `rig_mapping.json`. Oggi queste informazioni sono in tre posti e in parte mancano.

### Attivazione

- **Test colcon** nel pacchetto: gira sul laptop e sul Pi, non apre `/dev/i2c-*`, coerente con le
  regole del repository.
- **Hook pre-commit locale** sui file sorgente della descrizione, che rigenera e confronta.
- **Watcher** (`watchfiles` o `entr`) solo durante una sessione di lavoro in Maya o Houdini.
- **CI** quando esisterà: runner x86_64, perché `mujoco-usd` e `bpy` non hanno wheel aarch64. [V]

### Controindicazioni

- Gli strumenti Python (USD, MuJoCo, pinocchio) non devono entrare nell'immagine del robot: sono
  dipendenze di build e di test. La politica "vcpkg prima" del repository riguarda il C++; qui serve
  un ambiente Python separato e dichiarato.
- Un golden file troppo dettagliato si rompe a ogni aggiornamento dei convertitori alpha. Tenerlo
  sulla semantica (cinematica, masse, limiti), non sul testo dell'USD.

### Incognite

- USD non ha un valutatore di cinematica proprio: per la FK dell'USD serve caricarlo in un motore.
  Sul Pi non si può con MuJoCo; resta da provare un calcolo diretto dai frame dei giunti con `pxr`.

---

## F6. Riportare i dati del robot in Maya e Houdini

### Conclusione provvisoria

**Da MCAP a curve di animazione direttamente in `mayapy`, con le librerie Python pure `mcap` e
`mcap-ros2-support`**, riusando la mappa di segni e offset del pannello Maya esistente. Per Houdini
e per l'archivio: un **layer USD di soli time sample** sopra l'asset del robot. Attenzione al limite
fisico: **i servo non danno feedback**, quindi ciò che si registra è la posa *comandata*, non quella
reale.

### Candidati

| Strada | Strumento | Versione, licenza | Esito |
|---|---|---|---|
| MCAP → keyframe Maya | `mcap` 1.7.0 + `mcap-ros2-support` 0.7.0 | 02/12/2026, MIT (repo), Python ≥ 3.7, wheel puro [V] | **Raccomandata** |
| | `rosbags` 0.11.11 | 27/11/2026, Apache-2.0, Python ≥ 3.10, puro [V] | Alternativa equivalente; legge anche i bag sqlite3 [R] |
| MCAP → USD time sample | `pxr` | — | **Raccomandata** per Houdini e archivio |
| MCAP → CSV | qualsiasi | — | Solo debug |
| MCAP → Alembic | — | — | Scartato: il robot è rigido, sono solo trasformazioni; nessun vantaggio su USD |
| MCAP → FBX | via Maya | — | Solo per motori di gioco |
| Simulazione → USD | `USDExporter` di MuJoCo (Python puro, `usd-core` + `pillow`) o `mujoco.usd.layer_sink` | 4.2.0 [V] | Utile per portare in Houdini le corse simulate |
| Live | bridge ZeroMQ esistente | — | Già in uso in una direzione |

Nessuna delle due librerie richiede ROS installato: girano dentro `mayapy` e `hython`. [R per
`rosbags`; `mcap-ros2-support` è un pacchetto separato nel repository `foxglove/mcap` [V]]

### Analisi

**Cosa c'è da leggere.** Sul robot oggi esistono `joint_command` (`sensor_msgs/JointState`, radianti,
nomi dei motori) e `gait/state`. [V CLAUDE.md] Non esiste un `/joint_states` misurato. Finché non ci
sono encoder o una stima da visione, l'animazione riportata nel rig è "quello che abbiamo chiesto",
ed è onesto etichettarla così nel file.

**Xform animati, non UsdSkel.** Il robot è un insieme di corpi rigidi: l'animazione naturale è una
rotazione campionata nel tempo sull'Xform di ogni link, in un layer `anim.usda` che fa `over`
sull'asset. UsdSkel serve solo se si vuole una mesh skinnata o un passaggio pulito verso FBX.

**Tempo.** I messaggi arrivano a frequenza irregolare. Scegliere se scrivere i campioni al loro
tempo reale (`timeCodesPerSecond` uguale alla frequenza nominale) o ricampionare a 24/25 fps. Per
confrontare con il rig conviene ricampionare; per l'analisi conviene il tempo reale.

**Live.** Il bridge manda già a Maya il joypad (5557) e l'andatura (5558), e riceve le pose (5556) e
le impostazioni (5559). [V] Manca un canale che rimandi a Maya i 18 angoli effettivamente inoltrati
ai servo: sarebbe un quarto socket `PUB` con lo stesso formato JSON in gradi. È un'aggiunta, non una
riscrittura; il design è da concordare con l'area dashboard, che ha lo stesso bisogno.

### Controindicazioni

- La mappa segni/offset (`rig_mapping.json`) è vuota: senza la calibrazione dei 18 giunti il
  ritorno in Maya non si può fare correttamente, in nessun formato.
- `mayapy` di Maya 2025/2026 ha un Python proprio: le librerie vanno installate lì, come già si fa
  per `pyzmq`. [V README del pannello]

### Dipendenze dai dati mancanti

Nessuna dal lato formati. Dipende dall'area percezione/locomozione se e quando esisterà uno stato
misurato dei giunti.

### Incognite

- maya-usd converte in curve Maya un layer di soli `over` con time sample su un asset riferito?
  Provare con un file di dieci campioni.

---

## Benchmark e prove proposte

Nessuna è stata eseguita. Le prove 1–5 girano sul Pi dentro un ambiente Python isolato; la 6 e la 7
richiedono l'host x86_64.

```sh
# 1. L'URDF attuale passa il parser? Quanti floating restano?
check_urdf src/hexapod_description/urdf/Hexapod.urdf
grep -c 'type="floating"' src/hexapod_description/urdf/Hexapod.urdf

# 2. Ambiente isolato (non nell'immagine del robot)
python3 -m venv /tmp/hexy-fmt && . /tmp/hexy-fmt/bin/activate
pip install 'urdf-usd-converter==0.4.0' 'mujoco==4.2.0' 'pin==4.1.0' 'usd-core==26.11' trimesh pycollada

# 3. DAE -> OBJ/STL, con tempi e dimensioni
time python -c "import trimesh,sys; m=trimesh.load(sys.argv[1],force='mesh'); m.export(sys.argv[2])" \
  src/hexapod_description/meshes/dae/L_coxa_shape.dae /tmp/L_coxa.obj

# 4. URDF -> USD, modalità severa, poi validazione
time urdf_usd_converter hexy.urdf /tmp/hexy_usd --strict \
  --package hexapod_description=src/hexapod_description
usdchecker /tmp/hexy_usd/*.usda
pip install ros-usd-check && ros-usd-check /tmp/hexy_usd/*.usda   # nome del pacchetto da confermare

# 5. URDF -> MJCF e confronto di massa totale con pinocchio
python - <<'PY'
import mujoco, pinocchio as pin
spec = mujoco.MjSpec.from_file("hexy.urdf"); m = spec.compile()
print("mujoco", m.body_mass.sum(), m.njnt)
p = pin.buildModelFromUrdf("hexy.urdf"); print("pinocchio", pin.computeTotalMass(p), p.njoints)
PY

# 6. (host x86_64) MuJoCo legge l'USD generato?
pip install 'mujoco[usd]==4.2.0'
python -c "import mujoco; print(mujoco.MjModel.from_xml_string('<mujoco><asset><model file=\"hexy.usda\" name=\"h\" content_type=\"text/usd\"/></asset></mujoco>'))"

# 7. (host x86_64) lettura di un bag in mayapy
mayapy -m pip install mcap mcap-ros2-support
```

Nota sulla 6: la sintassi di `<model content_type="text/usd">` viene da
`doc/OpenUSD/importing.rst` [V]; l'esempio completo va ripreso da lì.

---

## Vincoli per le altre aree

- **Distro e sistema**: nessun conflitto con ROS 2 Jazzy su Ubuntu 24.04. Gli strumenti di
  conversione chiedono Python ≥ 3.11 (`urdf-usd-converter` sta togliendo il 3.10); Ubuntu 24.04 ha
  il 3.12.
- **Sorgente**: URDF/xacro. Chi sceglie il simulatore (area locomozione) parte da lì.
  **L'URDF attuale non è caricabile in un simulatore senza pulizia**: sette giunti floating, limite
  di velocità a 3e-05 rad/s, masse segnaposto.
- **Mesh**: OBJ + STL. MuJoCo non legge DAE.
- **Hardware**: il Pi (aarch64) può espandere, convertire in USD e MJCF e validare con MuJoCo e
  pinocchio. Non può usare il decoder USD di MuJoCo né `bpy`. Isaac Sim richiede GPU RTX.
- **Nomi dei giunti**: non rinominare nulla finché la tabella A/B/C ↔ front/mid/back non è misurata.
  I nomi URDF `<L|R>_<front|mid|back>_<coxa|femur|tibia>_jnt` restano l'identità ROS.
- **Dashboard (area G)**: Rerun e Foxglove leggono URDF, non USD né MJCF. Rerun non mostra le
  texture dei materiali URDF. Entrambi leggono OBJ, STL, GLB.
- **Simulazione USD**: se un'altra area raccomanda Newton o Isaac Lab, l'asset passa da
  `urdf-usd-converter` (alpha): fissare la versione e tenere il test di regressione.
- **Stato dei giunti**: l'area che introdurrà una stima o una misura della posa reale deve
  pubblicarla con i nomi della tabella unica, altrimenti il ritorno in Maya (F6) resta sul comandato.

---

## Fonti

| URL | Tipo | Cosa ne ho ricavato |
|---|---|---|
| `src/hexapod_description/urdf/Hexapod.urdf`, `meshes/dae/*.dae`, `test/test_urdf.py` (repository) | Codice | Struttura dell'URDF, floating, limiti, collisioni, origine Phobos e Blender 2.79 |
| `doc/simulation.md`, `tools/maya/README.md`, `CLAUDE.md` (repository) | Documentazione | Divario dei nomi, bridge ZeroMQ, mappa di calibrazione vuota |
| https://github.com/openrobotics/reps/blob/main/_posts/rep-0158:2006.md | Specifica ufficiale (REP accettata) | Profilo USD per ROS: unità, assi, layer, `ros:joint:name`, conversioni lossy |
| https://github.com/ros-simulation/openusd-schemas | Repository ufficiale | `ros-usd-check`, `usdRosValidators`; ultimo push 09/09/2026 |
| https://openusd.org/release/api/usd_physics_page_front.html | Documentazione ufficiale | Classi e scopo di UsdPhysics, gradi, `kilogramsPerUnit` |
| https://github.com/newton-physics/urdf-usd-converter (README, CHANGELOG, `docs/concept_mapping.md`) | Repository ufficiale | Stato alpha, mappatura URDF→USD, lacune di UsdPhysics |
| https://github.com/newton-physics/mujoco-usd-converter (README, CHANGELOG) | Repository ufficiale | Stato alpha, corpi annidati, dipendenza da MjcPhysics |
| https://github.com/newton-physics/newton-usd-schemas | Repository ufficiale | Schemi codeless, v0.9.0, stato sperimentale, intento di promozione in UsdPhysics |
| https://github.com/newton-physics/newton (`docs/concepts/usd_parsing.rst`) | Documentazione ufficiale | Resolver di schema, unità angolari, direzione dei giunti |
| https://github.com/google-deepmind/mujoco (`doc/OpenUSD/*.rst`, `doc/XMLreference.rst`, `doc/changelog.rst`) | Documentazione ufficiale | 4.2.0; USD sperimentale; `mujoco-usd` solo x86_64; mesh STL/OBJ/MSH; default del compilatore per URDF |
| https://docs.isaacsim.omniverse.nvidia.com/latest/importer_exporter/import_urdf.html | Documentazione ufficiale | Importer 1.5.0, script `urdf_import.py`, esistenza dell'exporter |
| https://docs.isaacsim.omniverse.nvidia.com/latest/importer_exporter/export_urdf.html | Documentazione ufficiale | Limiti dell'exporter USD→URDF |
| https://github.com/isaac-sim/IsaacSim, https://github.com/isaac-sim/IsaacLab | Repository ufficiali | 6.3.0 e 3.1.0; requisiti GPU; convertitori di Isaac Lab che avvolgono quelli di Isaac Sim |
| https://github.com/isaac-sim/urdf-importer-extension, https://github.com/NVIDIA-Omniverse/mjcf-importer-extension | Repository | Archiviati dal 24/07/2025 |
| https://github.com/syundo0730/urdf2any | Repository | 0.3.0, funzioni e limiti, 1 stella |
| https://github.com/kscalelabs/urdf2mjcf, https://github.com/eric-heiden/URDF2MJCF, https://github.com/iory/mjcf2urdf | Repository | Fermi rispettivamente da 09/2025, 2018, 2020 |
| https://github.com/LightwheelAI/usd2mjcf, https://github.com/LightwheelAI/mjcf2usd | Repository | Esistenza, date, nessuna release |
| https://github.com/gazebosim/gz-usd, https://github.com/gazebosim/sdformat, https://github.com/gazebosim/gz-common, https://github.com/ros/sdformat_urdf | Repository ufficiali | Solo OpenUSD 24.08; parser URDF; loader di mesh; natura di plugin |
| https://github.com/ros2/rviz (`rviz_rendering/src/rviz_rendering/mesh_loader.cpp`) | Codice | RViz carica le mesh con assimp e `.mesh` |
| https://github.com/Autodesk/maya-usd (`lib/mayaUsd/fileio/doc/SchemaAPI_Import_Export_in_Python.md`, ricerca nel codice) | Repository ufficiale | 0.38.0; meccanismo Adaptor; nessun export fisico integrato |
| https://github.com/adobe/USD-Fileformat-plugins | Repository ufficiale | 2026.12; FBX SDK 2020.3.9; USD 23.08–25.11; `usdcat` FBX↔USD |
| https://github.com/dfki-ric/phobos | Repository ufficiale | 2.0.2; Blender ≥ 3.3; CLI |
| https://github.com/rerun-io/rerun (`docs/content/convert/urdf.md`) | Documentazione ufficiale | Importer URDF, formati mesh, texture non supportate |
| https://docs.foxglove.dev/docs/visualization/panels/3d | Documentazione ufficiale | Sorgenti URDF e formati mesh |
| https://github.com/stack-of-tasks/pinocchio, https://github.com/Genesis-Embodied-AI/Genesis | Repository | Formati letti |
| https://github.com/ufbx/ufbx, https://github.com/facebookincubator/FBX2glTF, https://github.com/pablode/guc, https://github.com/assimp/assimp, https://github.com/mikedh/trimesh | Repository | Licenze, date, vincolo FBX SDK 2019.2 |
| https://github.com/foxglove/mcap (cartella `python/`) | Repository ufficiale | Pacchetti `mcap`, `mcap-ros2-support` |
| `https://pypi.org/pypi/<pkg>/json` per mcap, mcap-ros2-support, rosbags, usd-core, usd-exchange, urdf-usd-converter, mujoco-usd-converter, mujoco, mujoco-core, mujoco-usd, urdf2any, yourdfpy, urchin, pin, trimesh, newton, newton-usd-schemas, pycollada, bpy, assimp-py, ufbx, warp-lang | Registro ufficiale | Versioni, date, licenze, piattaforme dei wheel (aarch64 sì/no) |
| Ricerca GitHub: "maya urdf", "urdf maya plugin", "houdini urdf", "usd to urdf", "mjcf2urdf", "fbx urdf" | Ricerca | Assenza di esportatori Maya/Houdini→URDF; progetti minori |
| https://www.linuxfoundation.org/press/aousd-drives-global-3d-data-interoperability-ai-workflows-with-core-spec-milestones-and-members | Comunicato, letto solo nel riassunto della ricerca | [R] Stato del Physics Working Group AOUSD |
| https://devtalk.blender.org/t/moving-collada-i-o-to-legacy-status/34621/79, https://developer.blender.org/docs/release_notes/4.5/pipeline_assets_io/ | Forum e note ufficiali, lette solo nel riassunto della ricerca | [R] Collada rimosso in Blender 5.0; importer FBX basato su ufbx dalla 4.5 |
| https://unity.com/legal/autodesk-fbx, forum Autodesk FBX | Copia di terzi della licenza, letta solo nel riassunto | [R] Termini dell'FBX SDK |
| Help Arise (Freshdesk, "Rig Export") | Documentazione del prodotto, letta solo nel riassunto | [R] Export FBX e azioni personalizzate |
| https://www.sidefx.com/docs/hdk/class_usd_physics_joint.html | Documentazione ufficiale, solo titolo | UsdPhysics presente nell'HDK; nessun LOP dedicato trovato |
