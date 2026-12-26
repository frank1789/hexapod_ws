# Area F — Formati e pipeline di conversione

Documento di decisione per Hexy. Fonti consultate il **25 dicembre 2026**; nessun benchmark è stato
eseguito e nulla è stato installato.

Legenda: **[V]** verificato sulla fonte primaria, **[R]** riportato da terzi e non riletto
sull'originale, **[S]** stima o ragionamento nostro. Una marca a fine capoverso vale per tutto il
capoverso.

Il lettore conosce USD meglio di chi scrive: su USD il testo è tecnico e non spiega le basi. I
concetti di robotica sono spiegati in una riga al primo uso.

## Conclusione

La sorgente unica di verità è un **URDF generato da xacro più un file di parametri misurati**; USD,
MJCF e SDF sono derivati, rigenerati a ogni cambio e mai modificati a mano. USD non è la sorgente
perché tutto ciò che gira sul robot legge solo URDF e perché USD→URDF è oggi la conversione più
debole dell'intera matrice; resta il formato di scambio verso Maya, Houdini e i simulatori GPU,
stratificato secondo REP-158. Rig Arise e descrizione robotica non si tengono sincronizzati con un
esportatore, che non esiste, ma con un file di costanti condiviso e un test. Prima di qualunque
conversione l'URDF attuale va ripulito: così com'è non è caricabile in un simulatore.

## Candidati considerati

### Formati per la sorgente (F1)

URDF è il formato XML di ROS: un albero di corpi rigidi (*link*) uniti da *joint*, con masse,
limiti e geometrie di collisione. xacro è il suo preprocessore a macro. MJCF è il formato nativo
del simulatore MuJoCo, SDF quello del simulatore Gazebo.

| Formato | Manutenzione | Licenza | Chi lo legge nativamente | Maturità | Esito |
|---|---|---|---|---|---|
| URDF + xacro | `urdfdom` push 05/11/2026, `xacro` 09/12/2026, `robot_state_publisher` 23/12/2026 [V] | BSD-3 (xacro, rsp) [V] | RViz, `robot_state_publisher`, pinocchio, MuJoCo, Isaac, Newton, Genesis, Rerun, Foxglove, Gazebo | Vecchio, limitato, universale | **Sorgente** |
| USD + UsdPhysics (+ `newton:`, `mjc:`) | OpenUSD 26.11.1 (21/10/2026); newton-usd-schemas 0.9.0 (07/12/2026) [V] | usd-core `LicenseRef-TOST-1.0`; schemi Newton Apache-2.0 [V] | Isaac, Newton, Genesis, MuJoCo (sperimentale), Maya, Houdini | Core stabile; estensioni robotiche v0.x sperimentali | **Derivato principale**; riserva come sorgente |
| MJCF | MuJoCo 4.2.0 (16/12/2026) [V] | Apache-2.0 [V] | MuJoCo, mjlab, Newton, Genesis, Isaac (import), pinocchio | Molto maturo, il più espressivo sulla fisica | Derivato. Scartato come sorgente: MJCF→URDF è la conversione peggiore |
| SDFormat | sdformat push 15/12/2026 [V] | Apache-2.0 [V] | Gazebo; ROS tramite il plugin `sdformat_urdf` | Maturo, confinato a Gazebo | Derivato, solo se si sceglie Gazebo |
| FBX | FBX SDK Autodesk 2020.3.x | Proprietaria, gratuita; termini [R], testo non letto sull'originale | DCC e motori di gioco | Maturo | Scartato come sorgente: non ha limiti, masse né collisioni. Solo foglia (F4) |

### Dal DCC alla descrizione (F2)

| Strumento | Manutenzione | Licenza | Cosa fa davvero | Esito |
|---|---|---|---|---|
| maya-usd 0.38.0 | release 18/11/2026, push 23/12/2026 [V] | non rilevata dall'API GitHub; Apache-2.0 [R] | Esporta gerarchia, mesh, UsdSkel, animazione. Per gli schemi API offre `SchemaApiAdaptor`/`Adaptor` in Python [V]; l'unico uso fisico nel repository è un adattatore di test, `bulletAdaptor.cpp` [V il nome del file; contenuto non letto] | **Usare** per geometria e gerarchia |
| Esportatore Maya→URDF di terzi | ricerca GitHub: solo `rkrawczyk9/DeepWalkerAnims` (2023, 1 stella, senza licenza) [V] | — | Retargeting di animazione, non export del modello | Scartato: non esiste |
| Arise Rig Export | — | commerciale | Esporta FBX con scheletro e geometria; da 1.13.00 azioni di export personalizzate in Python; nessuna traccia di export USD [R] | Gancio per lanciare lo script di dump |
| Houdini Solaris | — | commerciale | Le classi UsdPhysics sono nell'HDK [V, solo il titolo della pagina]. Nessun LOP trovato che crei giunti UsdPhysics da vincoli RBD: non verificato | Authoring via Python LOP o Configure Primitive [S] |
| Phobos (Blender) | release 2.0.2 del 13/05/2025, push 14/07/2026; il README cita già una 2.1.0 [V] | BSD-3 [V] | Modella ed esporta URDF, SDF, SMURF; dalla 2.0 anche pacchetto Python e CLI; chiede Blender ≥ 3.3 [V]. Ha generato l'URDF attuale | Riserva |
| `HoangGiang93/urdf_importer` | push 28/09/2026, 147 stelle [V] | MIT | Importa URDF in Blender | Utile per ispezione |
| `robotology/blender-robotics-utils` | fermo dal 04/12/2024 [V] | — | Utility di export e controllo | Scartato: fermo |
| onshape-to-robot | push 16/12/2026 [V] | MIT | CAD Onshape → URDF/SDF/MuJoCo | Scartato: il modello non è in Onshape |

### Convertitori alternativi o scartati (F3)

Lo strumento scelto per ciascuna coppia è nella matrice in F3; qui gli altri.

| Coppia | Strumento | Licenza | Ultima attività | Esito |
|---|---|---|---|---|
| URDF→MJCF, URDF→USD | `urdf2any` 0.3.0 | Apache-2.0 | 10/10/2026 [V] | Riserva. Unico a scrivere USD e MJCF dalla stessa rappresentazione intermedia, legge DAE via trimesh e aggiunge gli attuatori; ma **1 stella, autore singolo**, solo revolute, continuous, prismatic, fixed, e USD in stile Isaac Lab, non REP-158 [V] |
| URDF→MJCF | `kscalelabs/urdf2mjcf` 0.2.39 | MIT | 26/09/2025 [V] | Scartato: fermo |
| URDF→MJCF | `eric-heiden/URDF2MJCF` | nessuna | 2018 [V] | Scartato: abbandonato |
| URDF→USD | Importer URDF di Isaac Sim 6.3 (ext 1.5.0), script `urdf_import.py` | repo Apache-2.0; il build chiede di accettare la NVIDIA Software License [V] | 18/12/2026 [V] | Riserva matura, ma richiede GPU RTX |
| URDF→USD, MJCF→USD | `isaac-sim/urdf-importer-extension`, `NVIDIA-Omniverse/mjcf-importer-extension` | — | archiviati dal 24/07/2025 [V] | Scartati: gli importer vivono dentro Isaac Sim |
| URDF→FBX | `PiggyGaGa/URDF2FBX` | MIT | 02/2025, 9 stelle [V] | Scartato: marginale |
| MJCF→USD | Plugin *MJCF file format* di MuJoCo 4.2.0 | Apache-2.0 | 16/12/2026 [V] | Sperimentale: apre un `.xml` MJCF come layer in qualsiasi applicazione USD, ma richiede MuJoCo compilato con USD [V] |
| MJCF→USD | `LightwheelAI/mjcf2usd` | Apache-2.0 | 08/08/2025 [V] | Scartato: fermo, estensione di Isaac Sim |
| USD→MJCF | `LightwheelAI/usd2mjcf` | Apache-2.0 | 27/07/2026, nessuna release [V] | Scartato: maturità bassa, Python 3.10 nelle istruzioni |
| USD→URDF | `NTHuyenTran/usd-to-urdf-converter`, `bresilla/urdf2usd` | MIT / nessuna | 09/2026, 04/2026, 0 stelle [V] | Non valutabili |
| USD→URDF | `usd2urdf`, `usd_to_urdf` | — | — | Non esistono: 404 su cinque tentativi [V] |
| FBX→glTF | FBX2glTF (facebookincubator) | BSD-3 [V] | push 27/03/2026 [V] | Scartato: "only version 2019.2 of the FBX SDK is supported"; il fork Godot è fermo dal 11/2024 [V] |
| mesh→MJCF | `obj2mjcf` | MIT | archiviato, 10/2024 [V] | Scartato |

### Strumenti di supporto (F3, F4, F5)

| Strumento | Versione, data | Licenza | Ruolo | Note |
|---|---|---|---|---|
| `usdcat`, `usdchecker`, `usdzip` | OpenUSD 26.11.1, 21/10/2026 [V] | `LicenseRef-TOST-1.0` su PyPI [V]; uso commerciale consentito [R] | Ispezione e validazione USD | `usd-core` ha wheel aarch64, Python 3.11–3.14 [V] |
| `ros-usd-check`, `usdRosValidators` | push 09/09/2026, 7 stelle [V] | Apache-2.0 [V, verifica aggiuntiva] | Conformità a REP-158 | OpenUSD ≥ 26.05; nome del pacchetto pip da confermare |
| assimp (`assimp export`) | push 22/12/2026 [V] | BSD-3 modificata [R] | DAE→OBJ/STL/glTF | `assimp-py` 1.2.0 con wheel aarch64 [V] |
| trimesh | 5.2.6, 21/12/2026 [V] | MIT | Mesh in Python, inerzie da volume | Puro Python |
| pycollada | 0.9.3, 01/2026 [V] | BSD | Lettura DAE | Usato da `urdf-usd-converter` |
| Blender headless / `bpy` | 5.3.1, 08/12/2026 [V] | GPL-3 | DAE/FBX/glTF/USD | Wheel `bpy` Linux **solo x86_64**, Python 3.13 esatto [V]. Collada rimosso dalla 5.0 [R] |
| FBX SDK Autodesk | 2020.3.x | Proprietaria, gratuita | Lettura e scrittura FBX | Uso commerciale consentito per software che vi si collega; ridistribuire l'SDK richiede consenso scritto [R]. Testo non letto sull'originale Autodesk |
| ufbx | push 23/12/2026 [V] | MIT oppure dominio pubblico [V] | Lettura FBX senza SDK | Sola lettura. Binding Python `ufbx` 0.0.5 con wheel aarch64 [V] |
| guc | push 25/05/2026 [V] | Apache-2.0 | glTF→USD con MaterialX | — |
| COLLADA2GLTF (Khronos) | push 18/09/2026 [V] | non rilevata | DAE→glTF | — |
| yourdfpy | 0.0.60, 01/2026 [V] | MIT | Parser URDF, FK, visualizzazione | — |
| urchin (erede di urdfpy) | 0.0.31, 06/11/2026 [V] | MIT | Parser URDF, FK | — |
| pinocchio (`pin`) | 4.1.0, 08/07/2026 [V] | BSD-2 (repo), BSD-3 (wheel) [V] | Dinamica, FK, masse; legge URDF, SDF, MJCF | Wheel aarch64 [V] |
| `robot_descriptions.py` | push 15/12/2026 [V] | Apache-2.0 | Accesso a 220+ descrizioni | Non converte: corpus di esempi e di test |

### Ritorno dei dati nei DCC (F6)

MCAP è il formato di registrazione dei topic ROS 2 scelto per tutto il progetto.

| Strada | Strumento | Versione, licenza | Esito |
|---|---|---|---|
| MCAP → keyframe Maya | `mcap` 1.7.0 + `mcap-ros2-support` 0.7.0 | 02/12/2026, MIT (repo), Python ≥ 3.7, wheel puro [V] | **Raccomandata** |
| MCAP → keyframe Maya | `rosbags` 0.11.11 | 27/11/2026, Apache-2.0, Python ≥ 3.10, puro [V] | Alternativa equivalente; legge anche i bag sqlite3 [R] |
| MCAP → USD time sample | `pxr` | — | **Raccomandata** per Houdini e archivio |
| MCAP → CSV | qualsiasi | — | Solo debug |
| MCAP → Alembic | — | — | Scartato: sono solo trasformazioni rigide, nessun vantaggio su USD |
| MCAP → FBX | via Maya | — | Solo per motori di gioco |
| Simulazione → USD | `USDExporter` di MuJoCo (Python puro, `usd-core` + `pillow`) o `mujoco.usd.layer_sink` | 4.2.0 [V] | Utile per portare in Houdini le corse simulate |
| Live | bridge ZeroMQ esistente | — | Già in uso in una direzione |

## Analisi

### F1. Quale formato come sorgente unica di verità

**Perché non USD, detto senza giri.** Il motivo non è che URDF sia un formato migliore: è più
povero, è XML, non compone. I motivi sono quattro, tutti di contesto.

1. **Il robot legge solo URDF.** `robot_state_publisher` e RViz2 lo leggono nativamente e non
   leggono USD; pinocchio (la libreria di cinematica e dinamica) legge URDF, SDF e MJCF ma non USD;
   Rerun e Foxglove importano URDF e non menzionano USD. [V] Con USD come sorgente, ogni processo a
   bordo dipenderebbe da una conversione USD→URDF.
2. **USD→URDF è la direzione più debole della matrice.** L'unico strumento serio è l'estensione
   *USD to URDF Exporter* di Isaac Sim: richiede una GPU RTX, è documentata solo dalla GUI, e
   avverte che "some body names might be overridden". [V] I progetti indipendenti hanno 0 stelle o
   non esistono. [V]
3. **UsdPhysics core non basta per un robot, e ciò che lo completa è instabile.** La pagina
   ufficiale lo definisce "a baseline initial extension [...] the minimum set of common concepts
   required to represent rigid body physics". [V] Limite di velocità, smorzamento, attrito del
   giunto e attuatori finiscono negli schemi `newton:` e `mjc:`, dichiarati "currently in a v0.x
   development phase. The schemas are considered experimental and could change". [V] Tra due
   release di `mujoco-usd-converter` è sparito `mjc:solmix` (con MuJoCo 4.1). [V] Un USD derivato
   si rigenera; un USD sorgente andrebbe migrato a mano a ogni rottura.
4. **Sul Pi manca metà degli strumenti.** `usd-core` 26.11 e `usd-exchange` 3.1.0 hanno wheel
   aarch64, ma `mujoco-usd`, il decoder USD precompilato di MuJoCo, esiste solo per Linux x86_64,
   Windows x86_64 e macOS arm64, Python 3.11–3.13. [V] Una sorgente USD non si potrebbe validare
   per intero sulla macchina su cui gira il robot.

**Cosa esprime UsdPhysics.** `PhysicsScene`, `RigidBodyAPI`, `MassAPI`, `CollisionAPI` e
`MeshCollisionAPI`, `MaterialAPI`, `CollisionGroup` e `FilteredPairsAPI`, i giunti (`Joint`
generico tipo D6, `FixedJoint`, `RevoluteJoint`, `PrismaticJoint`, `SphericalJoint`,
`DistanceJoint`), `LimitAPI` e `DriveAPI` multi-apply per grado di libertà, `ArticulationRootAPI`.
[V]

**Cosa non esprime, e dove finisce oggi** [V, `docs/concept_mapping.md` di `urdf-usd-converter`]:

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
loop chiusi. È un caso facile. [S]

**Quattro trappole per chi viene dal mondo DCC.**

- **Gli angoli sono in gradi**: "This physics extension therefore adopts degrees as the standard
  angular unit". URDF e MJCF compilato sono in radianti. [V] Un confronto ingenuo dei limiti tra
  formati sbaglia di un fattore 57,3.
- **L'inerzia è decomposta**: `physics:diagonalInertia` più `physics:principalAxes` (quaternione),
  non la matrice simmetrica a sei valori di URDF. Si confronta dopo aver ricomposto il tensore.
  [V, REP-158 §1.3]
- **Massa 0 non vuol dire statico**: UsdPhysics legge 0 come "non specificato" e ricalcola dalla
  densità di default 1000 kg/m³. [V, REP-158 §1.3 e changelog di `mujoco-usd-converter` 0.10.0]
- **I giunti non sono gerarchia**: un `PhysicsJoint` lega `body0` e `body1` per relazione;
  l'albero cinematico si ricostruisce da lì, non dal namespace. [V, REP-158 §1.3]

**Stato della standardizzazione.**

- **REP-158** ("OpenUSD Conventions for Simulation Asset Interoperability in Open Source Robotics",
  autori Robotec.ai, NVIDIA, Ekumen) è *Accepted*, risoluzione del 29/09/2026. [V] Fissa
  `metersPerUnit = 1.0`, `kilogramsPerUnit = 1.0`, `upAxis = "Z"` e vieta le rotazioni sul nodo
  radice per raddrizzare la geometria (§1.1); impone la stratificazione `geometries.usdc`,
  `materials.usda`, `base.usda` (solo gerarchia di Xform), `physics.usda` (solo UsdPhysics puro),
  `ros.usda`, più un layer per motore (`mujoco.usda`, `isaac.usda`) per ciò che non è ratificato
  (§1.2.1, §1.4); usa `ros:joint:name` come unica fonte dell'identità ROS del giunto (§2.10). [V]
  La stessa REP ammette che verso URDF, SDF e MJCF "conversions are inherently lossy" (§3.8) e che
  "only the core standard specification has been ratified so far, leaving many key features for
  robotics uncovered". [V]
- Gli strumenti di validazione della REP (`ros-simulation/openusd-schemas`: `ros-usd-check` e il
  plugin `usdRosValidators` per `usdchecker`, OpenUSD ≥ 26.05) sono giovani: ultimo push
  09/09/2026, 7 stelle, e il *sanitizer* è ancora al futuro nel testo della REP. [V]
- **Newton** è un progetto Linux Foundation, v1.9.0 del 10/12/2026, Apache-2.0. I suoi schemi sono
  *codeless* e si propongono come "a proving and staging ground for physics parameters that should
  eventually be eligible for promotion into the UsdPhysics standard". [V]
- **MjcPhysics** è lo schema di Google DeepMind; il documento di mappatura MJCF↔USD è "a
  collaboration between Google DeepMind and NVIDIA" e "will be made public once the project moves
  out of the alpha phase". [V]
- **AOUSD**: il Physics Working Group lavora a deformabili e a uno schema fisico normativo; non
  risulta una specifica ratificata per attuatori o articolazioni. [R] Le pagine dei gruppi di
  lavoro non sono state aperte.
- MuJoCo è alla 4.2.0 e il suo supporto USD è ancora marcato *experimental and subject to frequent
  change*. [V]

**In che ruolo resta USD.** Come derivato principale, in tre usi: asset per i simulatori GPU
(Newton, Isaac Lab, Genesis); "robot vero" riferito in Maya e in Solaris accanto al rig; contenitore
dell'animazione di ritorno (F6). La stratificazione di REP-158 è il modello mentale di una pipeline
VFX (geo / look / rig / fx), ed è il motivo per adottarla anche se USD non è la sorgente. [S]

**Chi legge cosa.**

| Strumento (versione) | URDF | MJCF | SDF | USD | Mesh accettate | Requisiti |
|---|---|---|---|---|---|---|
| `robot_state_publisher`, RViz2 (Jazzy) | nativo | no | via plugin `sdformat_urdf` [V] | no | assimp + `.mesh` di OGRE [V]; in pratica STL, DAE, OBJ | CPU, ARM64 |
| Gazebo Harmonic e successivi | via parser URDF di sdformat [V] | no | nativo | solo con `gz-usd`, compilato contro **OpenUSD v24.08, unica versione supportata** [V] | Collada, OBJ, STL, più assimp (glTF, FBX) [V] | CPU; rendering con GPU |
| MuJoCo 4.2.0 | nativo (sottoinsieme) | nativo | no | sperimentale, plugin `usd_decoder` [V] | **solo STL binario, OBJ, MSH: niente DAE** [V] | CPU, ARM64 (`mujoco-core` ha wheel aarch64 [V]) |
| Isaac Sim 6.3 / Isaac Lab 3.1.0 | importer 1.5.0 → USD | importer → USD | no | nativo | converte tutto in USD | **GPU RTX**, Ubuntu 24.04/26.04 o Windows 11 [V] |
| Newton 1.9.0 | `add_urdf` [R] | `add_mjcf` [R] | no | `add_usd`, con resolver per `newton:`, `mjc:`, PhysX [V] | da USD | Warp; GPU consigliata [R] |
| Genesis 1.7.0 | sì | sì | no | sì [V] | OBJ, GLB, ... | GPU consigliata [R] |
| pinocchio 4.1.0 | sì | sì | sì [V] | no | — | CPU, wheel `pin` aarch64 [V] |
| Rerun 0.47.0 | importer integrato [V] | non menzionato | no | non menzionato | STL, OBJ, GLB/glTF, DAE; **texture dei materiali non supportate** [V] | CPU/GPU |
| Foxglove | da parametro, topic, URL, file [V] | non menzionato | no | non menzionato | GLB (preferito), STL, DAE, OBJ [V] | — |

**Limite della scelta.** URDF non descrive attuatori né contatti: il modello del servo (guadagno,
coppia massima, velocità massima, ritardo) vive comunque fuori, in un frammento MJCF o in un layer
USD. La "sorgente unica" è in realtà **URDF + parametri**, e il file di parametri è la parte che
conta. [S] Il costo per il proprietario è lavorare in XML invece che nel formato che conosce; lo
attenua il fatto che xacro è una macro per zampa istanziata sei volte, cioè lo stesso concetto del
nodo `Hexapod_Leg` di Arise. [S]

### F2. Dal rig Maya alla descrizione del robot

**Non esiste un esportatore mantenuto Maya→URDF né Houdini→URDF, e maya-usd non scrive giunti
UsdPhysics da solo.** [V per Maya, dalla ricerca su GitHub e dal codice di maya-usd; non verificato
per Houdini, dove è stato letto solo il titolo di una pagina dell'HDK]

Scrivere un esportatore proprio è possibile (`SchemaApiAdaptor` in maya-usd, Python LOP in Solaris),
ma non conviene: il rig cambia solo quando cambia l'hardware, e un controllo che fallisce costa meno
di un esportatore da mantenere. [S] La sincronizzazione realistica è quindi un **test**, non
un'esportazione:

```
config/hexy_params.yaml   lunghezze, pivot, assi, masse, limiti, dati servo, tabella dei nomi
        │
        ├─► xacro ─► hexy.urdf ─► (MJCF, USD, SDF)                   [automatico]
        │
        └─► letto dal nodo Arise Hexapod_Leg per piazzare le guide   [piccola modifica al rig]

Maya ── script mayapy ──► confronto posa di riposo rig ↔ FK dell'URDF   [test, non export]
USD derivato ──► riferito in Maya (maya-usd) e in Solaris come "robot vero" accanto al rig
```

La direzione Maya→descrizione si riduce a **un dump dei pivot delle guide** (posizione e asse di
ogni giunto, convertiti da cm Y-up a m Z-up) dentro `hexy_params.yaml`: uno script di poche decine
di righe, da lanciare quando cambia la geometria. [S] Le azioni di export personalizzate di Arise
(da 1.13.00) sono il gancio naturale per lanciarlo. [R]

**Quanto è realistico.** La parte geometrica (lunghezze, pivot, assi) si sincronizza bene con il
file condiviso e il test. Tutto il resto non viene dal rig e resta manuale, senza sconti:

- **Masse e inerzie**: i pezzi vanno pesati. Le inerzie si derivano poi da mesh e massa con
  `trimesh` o con il compilatore di MuJoCo (`inertiafromgeom`), ma la massa va misurata.
- **Limiti reali dei giunti**: oggi ±90° di default; la corsa meccanica non è misurata.
- **Collisioni**: primitive scelte a mano. I box esistenti sono un buon punto di partenza.
- **Modello dell'attuatore**: coppia, velocità, guadagno. Senza feedback dai servo è una stima da
  banco.
- **Attrito del piede** e parametri di contatto.
- **Tabella dei nomi e dei segni**: quale tra A/B/C sia la zampa anteriore e il segno di ogni
  giunto si scoprono solo muovendo un motore alla volta. `calibrate_mapping.py` esiste già per
  questo. [V]

**Phobos come riserva.** È lo strumento che ha generato l'URDF attuale (Phobos 1.0.1, da
`meshes/Hexy_final.blend`, 11 MB; le mesh DAE dichiarano Blender 2.79.0, `Z_UP`, unità `meter`).
[V] Riaprire quella catena con Phobos 2.x richiede di migrare il modello ("make sure to have a
backup", dal README). [V] La compatibilità di Phobos con Blender 4.x o 5.x non è stata verificata.
Blender 5.0 ha rimosso Collada e la 4.5 LTS è l'ultima a importarlo ed esportarlo. [R]

**Due master geometrici garantiscono una deriva.** Oggi la geometria esiste nel `.blend` del 2018 e
nella scena Maya. Va deciso quale è il master; se esiste un CAD, il master è quello, e rig e URDF
derivano da lì. [S]

### F3. Matrice di conversione

Le conversioni affidabili partono tutte **da URDF**. Quelle **verso** URDF sono deboli o legate a
Isaac Sim. FBX non porta semantica fisica: entra ed esce solo come geometria, scheletro e
animazione. Venti coppie ordinate, una riga ciascuna.

| # | Da → a | Strumento migliore | Cosa si perde | Maturità |
|---|---|---|---|---|
| 1 | URDF → MJCF | Compilatore MuJoCo 4.2.0 (`MjSpec.from_file`, poi salvataggio XML); Apache-2.0, 16/12/2026 [V] | Per default sugli URDF `discardvisual=true` e `fusestatic=true`: mesh visuali scartate e corpi statici fusi se non lo si disattiva; nessun attuatore; mesh DAE non lette [V] | Alta |
| 2 | URDF → SDF | `gz sdf -p file.urdf` (sdformat); Apache-2.0, 15/12/2026 [V] | Fonde i link uniti da giunti fixed salvo istruzioni contrarie [R]. Comando non rieseguito oggi | Alta [R] |
| 3 | URDF → USD | `urdf-usd-converter` 0.4.0 (Newton); Apache-2.0, release 05/11/2026, push 18/12/2026 [V] | Trasmissioni, `<gazebo>`, sensori: N/A. `effort` → attributo custom. `floating` → nessun giunto. Legge OBJ, DAE, STL [V] | **Alpha dichiarata** |
| 4 | URDF → FBX | **Nessuno strumento diretto degno di nota.** Catena URDF→USD→FBX (righe 3 e 16), oppure Blender | Tutta la fisica | Bassa |
| 5 | MJCF → URDF | `iory/mjcf2urdf`; MIT, fermo dal **2020** [V]. **Di fatto nessuno strumento mantenuto**; repository del 2026 con 0–1 stelle non valutati | Attuatori, tendini, vincoli, default, contatti | Abbandonato |
| 6 | MJCF → SDF | **Nessuno strumento trovato** (non cercato a fondo). L'unica via nota passa da URDF, cioè dalla riga 5 | Come riga 5, più le perdite della riga 2 | Nessuna |
| 7 | MJCF → USD | `mujoco-usd-converter` 0.11.0 (Newton); Apache-2.0, 03/12/2026 [V] | Usa corpi rigidi annidati (USD ≥ 25.11): "some existing applications may not support this style of nesting" [V] | **Alpha dichiarata** |
| 8 | MJCF → FBX | **Nessuno diretto.** Catena MJCF→USD→FBX (righe 7 e 16) | Tutta la fisica | Bassa |
| 9 | SDF → URDF | **Nessun convertitore di file.** `ros/sdformat_urdf` (push 18/12/2026) è un plugin che fa leggere SDF agli strumenti ROS come strutture URDF, non scrive un file [V] | Ciò che URDF non esprime; solo modelli riducibili a un albero [S] | Parziale |
| 10 | SDF → MJCF | `gazebosim/gz-mujoco` [R]; **non verificato oggi** | Non valutato | Non valutabile |
| 11 | SDF → USD | `gz-usd` (`sdf2usd`); Apache-2.0, push 20/11/2026, **nessuna release** [V] | Vincolato a OpenUSD v24.08; va compilato da sorgente con sdformat [V] | Media |
| 12 | SDF → FBX | **Nessuno** | — | Nessuna |
| 13 | USD → URDF | *USD to URDF Exporter* di Isaac Sim 6.3 [V] | Solo giunti prismatic, revolute, fixed; solo strutture ad albero; link di tipo Xform; mesh riscritte in **OBJ**; "some body names might be overridden". Documentato solo il flusso da GUI; richiede GPU RTX [V] | Media |
| 14 | USD → MJCF | Decoder USD di MuJoCo 4.2.0; Apache-2.0 [V] | Solo x86_64 con i wheel precompilati [V]; perdite non documentate finché la mappatura MJCF↔USD non è pubblica [S] | Sperimentale |
| 15 | USD → SDF | `gz-usd` (`usd2sdf`); come riga 11 [V] | Come riga 11 | Media |
| 16 | USD → FBX | Adobe `USD-Fileformat-plugins` 2026.12 (`usdcat in.usd -o out.fbx`), 18/12/2026 [V]; in alternativa `mayapy` + maya-usd, già disponibile | La fisica. Richiede **FBX SDK 2020.3.9** e dichiara OpenUSD **23.08–25.11** [V]: contro OpenUSD 26.x va provato | Alta |
| 17 | FBX → URDF | **Nessuno sensato.** Si estraggono le mesh e l'URDF le riferisce | FBX non ha limiti, masse, collisioni: non c'è nulla da convertire | Nessuna |
| 18 | FBX → MJCF | **Nessuno sensato**, come riga 17 | Come riga 17 | Nessuna |
| 19 | FBX → SDF | **Nessuno sensato**, come riga 17 | Come riga 17 | Nessuna |
| 20 | FBX → USD | Adobe `USD-Fileformat-plugins` 2026.12 (`usdcat in.fbx -o out.usd`) [V]; in alternativa `mayapy` + maya-usd, o Blender headless 5.3.1 (GPL-3) | Nessuna fisica in ingresso; convenzioni di assi e scala da fissare | Alta |

Tre osservazioni sulla matrice.

- **Le versioni di OpenUSD non coincidono tra gli strumenti.** `gz-usd` supporta solo la 24.08, i
  plugin Adobe dichiarano 23.08–25.11, `mujoco-usd-converter` usa corpi annidati che chiedono
  USD ≥ 25.11, `ros-usd-check` chiede ≥ 26.05, e la versione corrente è 26.11.1. [V] Non esiste un
  unico ambiente che li faccia girare tutti: servono ambienti separati per strumento. [S]
- **I due convertitori Newton cambiano in modo incompatibile**: la 0.4.0 di `urdf-usd-converter`
  ha rinominato gli input dei materiali, e la versione non ancora rilasciata toglie Python 3.10.
  [V] Le versioni vanno fissate.
- Con URDF come sorgente bastano **tre strumenti**: il compilatore di MuJoCo, `urdf-usd-converter`,
  e `gz sdf` se si usa Gazebo. Le righe 5, 6, 9, 13 e 17–19 non vengono mai percorse.

### F4. FBX: come trattarlo, strumenti batch, formato delle mesh

**FBX è una foglia, mai una sorgente.** Cosa ha senso trasportare:

- **Solo mesh**: inutile, OBJ o USD fanno meglio.
- **Mesh + scheletro + animazione cotta**: l'unico caso d'uso sensato, per consegnare a Unreal o
  Unity una camminata registrata dal robot.
- Il rig Arise (controlli, IK) non sopravvive a FBX: passa solo lo scheletro. [R]

**Strumenti batch senza GUI.**

| Strumento | Affidabilità | Vincolo |
|---|---|---|
| `mayapy` con plugin FBX e maya-usd | Alta: è il riferimento del formato | Licenza Maya sulla macchina di build |
| Houdini (`hython`) | Alta | Licenza |
| Adobe `usdfbx` tramite `usdcat` | Alta [R] | FBX SDK 2020.3.9 da installare a parte; OpenUSD 23.08–25.11 [V] |
| Blender `-b -P script.py` | Buona, con attenzione ad assi e scala | Via wheel `bpy` solo x86_64; GPL solo per lo strumento |
| FBX SDK + binding Python | Alta | Licenza proprietaria; binding da generare dall'SDK installato [R] |
| ufbx | Buona in lettura | Non scrive |

La strada è `mayapy`: c'è già, e non aggiunge dipendenze. [S]

**Formato delle mesh.** Le 15 mesh attuali sono DAE, fino a 1,8 MB l'una (coxa), più quattro
varianti di tibia per lato da circa 830 KB. [V] Vanno migrate: MuJoCo non legge DAE [V] e Blender
dalla 5.0 non lo importa né lo esporta più [R].

| Consumatore | STL | OBJ | DAE | glTF/GLB | USD | Marca |
|---|---|---|---|---|---|---|
| MuJoCo 4.2 | sì (binario) | sì | **no** | no | sperimentale | [V] |
| `urdf-usd-converter` | sì | sì | sì | no | — | [V] |
| Gazebo (gz-common) | sì | sì | sì | sì, via assimp | via gz-usd | [V] |
| RViz2 | sì | sì [R] | sì | dipende da assimp [R] | no | [V] usa assimp |
| Rerun | sì | sì | sì | sì | non menzionato | [V] |
| Foxglove | sì | sì | sì | sì (preferito) | non menzionato | [V] |
| Isaac Sim | converte in USD | converte in USD; l'exporter URDF scrive OBJ | converte in USD | converte in USD | nativo | [V] |

**OBJ e STL sono l'unica coppia letta da tutti.** [V] La scelta è quindi **OBJ per il visuale, STL
binario o primitive per le collisioni**, generati da un master (USD o `.blend`, vedi F2). STL non
porta UV né materiali, quindi va bene solo per le collisioni. [V] GLB sarebbe migliore per le
dashboard, ma MuJoCo non lo legge [V]: non vale una terza copia delle mesh. [S]

Due avvertenze. Le mesh attuali sono pesanti per quello che sono, e RViz sul Pi gira in software:
conviene decimare il visuale. [S] Convertire le mesh cambia percorsi e hash: va fatto in un solo
cambio, con il test `test_every_mesh_exists` che già protegge i riferimenti. [V]

### F5. Design della conversione automatica

Una catena `sorgente → build → validazione → golden`. Nessun codice di prodotto qui: solo stadi,
controlli e punti di attivazione.

**Stadi.**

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

**Watcher o CI.** Il repository non ha CI, quindi l'ordine è questo:

- **Test colcon/pytest** nel pacchetto `hexapod_description`: è il cancello principale. Gira sul
  laptop e sul Pi e non apre `/dev/i2c-*`, coerente con le regole del repository.
- **Hook pre-commit locale** sui file sorgente della descrizione, che rigenera e confronta.
- **Watcher** (`watchfiles` o `entr`) solo durante una sessione di lavoro in Maya o Houdini: è una
  comodità, non un cancello.
- **CI**, quando esisterà: runner x86_64, perché `mujoco-usd` e `bpy` non hanno wheel aarch64. [V]

**Dove gira cosa.** Sul Pi (aarch64): xacro, conversione in MJCF e in USD, validazione con MuJoCo,
pinocchio e USD core. Sull'host x86_64: decoder USD di MuJoCo, Blender, Newton; Isaac solo con GPU
RTX. [V per la disponibilità dei wheel]

**Validazione degli output.**

| Controllo | Strumento concreto |
|---|---|
| L'URDF è valido | `check_urdf` (urdfdom), più i test esistenti in `test_urdf.py` |
| Nessun giunto `floating`, nessun link orfano | pytest su ElementTree, estensione di `test_urdf.py` |
| L'USD è ben formato | `usdchecker` |
| L'USD rispetta REP-158 | `ros-usd-check` |
| Gli schemi Newton sono coerenti | validazione di `newton-usd-schemas` (extra `validation`) [V] |
| Caricamento headless | `mujoco.MjModel.from_xml_path`; `pinocchio.buildModelFromUrdf` e `buildModelFromMJCF`; `Usd.Stage.Open`; sull'host: `newton.ModelBuilder.add_usd`, `urdf_import.py --test` di Isaac |
| Giunti attuati = 18, stessi nomi | confronto di insiemi attraverso la tabella dei nomi |
| Massa totale | `pinocchio.computeTotalMass` ↔ somma di `mjModel.body_mass` ↔ somma di `physics:mass` |
| Inerzie | tensore USD ricomposto da `diagonalInertia` e `principalAxes`, confrontato con URDF e MuJoCo, tolleranza relativa |
| Limiti dei giunti | URDF (rad) ↔ `jnt_range` di MuJoCo (rad) ↔ `physics:lowerLimit` (**gradi**) |
| Cinematica diretta | N pose casuali entro i limiti: posizione dei sei piedi con pinocchio (URDF) ↔ `mj_kinematics` (MJCF) ↔ USD caricato in MuJoCo o Newton sull'host; tolleranza dell'ordine di 1e-6 m [S] |
| Coerenza con il codice del robot | le stesse pose passate alla cinematica di `hexapod_model` (C++) |
| Coerenza con il rig | script `mayapy`: posa di riposo del rig ↔ FK dell'URDF a zero |
| Unità e assi dell'USD | `UsdGeom.GetStageMetersPerUnit == 1`, `GetStageUpAxis == Z`, `kilogramsPerUnit == 1` |

Il controllo che conta è la **cinematica diretta confrontata tra formati su pose casuali**: è
quello che scopre assi invertiti e unità sbagliate. [S]

**Test di regressione.** Un dump canonico in JSON (nomi, genitori, assi, limiti, masse, FK di
riferimento), versionato; il test fallisce su una differenza non dichiarata. Va tenuto sulla
semantica (cinematica, masse, limiti), non sul testo dell'USD: un golden troppo dettagliato si rompe
a ogni aggiornamento dei convertitori alpha. [S]

**Unità e assi.**

- Il robot è **Z-up, metri, radianti** (REP 103, richiamata da REP-158). L'asset USD è Z-up, metri,
  kg, **gradi**. Maya è Y-up, centimetri. La conversione si fa **all'import in Maya**, mai ruotando
  la radice dell'asset: REP-158 §1.1 lo vieta esplicitamente. [V]
- Le rotazioni nell'USD conforme sono `translate` + `orient`, non Euler né matrici 4×4. [V, §1.1]

**Nomi.** Oggi esistono tre vocabolari non collegati: motori (`L_coxaA`), URDF
(`L_front_coxa_jnt`), controlli Arise; `tools/maya/rig_mapping.json` dovrebbe contenere segni e
offset per giunto ma è vuoto. [V] Il design prevede una sola tabella in `hexy_params.yaml` con
quattro colonne (motore, giunto URDF, controllo del rig, segno e offset), da cui si generano
`ros:joint:name`, la mappa del bridge e `rig_mapping.json`. I nomi URDF restano l'identità ROS, e
nulla va rinominato finché la corrispondenza A/B/C ↔ front/mid/back non è misurata.

**Ambiente.** Gli strumenti Python (USD, MuJoCo, pinocchio) sono dipendenze di build e di test e non
entrano nell'immagine del robot. La politica "vcpkg prima" del repository riguarda il C++; qui serve
un ambiente Python separato e dichiarato, con Python ≥ 3.11 (Ubuntu 24.04 ha il 3.12).

### F6. Riportare in Maya e Houdini i dati registrati dal robot

**Il limite fisico prima del formato.** I servo non danno feedback: sul robot esistono
`joint_command` (`sensor_msgs/JointState`, radianti, nomi dei motori) e `gait/state`, ma non un
`/joint_states` misurato. [V] Finché non ci sono encoder o una stima da visione, ciò che si riporta
nel rig è la posa *comandata*, e il file va etichettato così.

**Maya: da MCAP a curve, direttamente in `mayapy`.** Le librerie `mcap` e `mcap-ros2-support` sono
Python puro [V] e non richiedono ROS installato: girano dentro `mayapy` e `hython`. Lo script legge
`joint_command`, applica la mappa di segni e offset già usata dal pannello Maya e scrive keyframe
sui controlli FK. `mayapy` ha un Python proprio: le librerie vanno installate lì, come già si fa
per `pyzmq`. [V]

**Houdini e archivio: un layer USD di soli time sample.** Il robot è un insieme di corpi rigidi:
l'animazione naturale è una rotazione campionata sull'Xform di ogni link, in un layer `anim.usda`
che fa `over` sull'asset derivato. **Xform animati, non UsdSkel**: UsdSkel serve solo se si vuole
una mesh skinnata o un passaggio pulito verso FBX. [S] Alembic è scartato per la stessa ragione.

**Tempo.** I messaggi arrivano a frequenza irregolare. Si può scrivere ogni campione al suo tempo
reale (`timeCodesPerSecond` uguale alla frequenza nominale) o ricampionare a 24/25 fps: per il
confronto con il rig conviene ricampionare, per l'analisi conviene il tempo reale. [S]

**Simulazione.** Le corse simulate arrivano in Houdini con l'`USDExporter` di MuJoCo (Python puro,
`usd-core` + `pillow`) o con `mujoco.usd.layer_sink`. [V]

**Live.** Il bridge manda già a Maya il joypad (5557) e l'andatura (5558), e riceve le pose (5556) e
le impostazioni (5559). [V] Manca un canale che rimandi a Maya i 18 angoli effettivamente inoltrati
ai servo: sarebbe un quarto socket `PUB` con lo stesso formato JSON in gradi. È un'aggiunta, non una
riscrittura, da concordare con l'area dashboard, che ha lo stesso bisogno. [S]

## Raccomandazione

1. **Ripulire l'URDF prima di tutto** (dettaglio nei rischi): togliere i sei link piede floating o
   riattaccarli alla tibia con giunti `fixed`, come frame del punto d'appoggio; sostituire
   velocità, coppia, masse e inerzie con valori misurati; fissare la tabella dei nomi.
2. **Sorgente**: `hexy.urdf.xacro` + `hexy_params.yaml`. È coerente con la decisione trasversale 10.
3. **Derivati**: MJCF dal compilatore di MuJoCo più `hexy_actuators.xml` scritto a mano (è il file
   che serve a mjlab, vedi [04-locomozione.md](04-locomozione.md)); USD da `urdf-usd-converter`
   0.4.0 a versione fissata, stratificato secondo REP-158; SDF con `gz sdf -p` solo se si adotta
   Gazebo.
4. **Mesh**: OBJ per il visuale, STL binario o primitive per le collisioni. Vale anche per la
   dashboard: Foxglove preferisce GLB ma legge OBJ e STL. [V]
5. **Rig**: nessun esportatore. File di costanti condiviso, dump dei pivot delle guide, test in
   `mayapy` sulla posa di riposo.
6. **FBX**: solo foglia, via `mayapy`, per mesh + scheletro + animazione cotta.
7. **Automazione**: test colcon nel pacchetto `hexapod_description`, hook locale, watcher solo in
   sessione; golden semantico in JSON.
8. **Ritorno dei dati**: MCAP → curve in `mayapy`; MCAP → `anim.usda` per Houdini e archivio;
   sempre etichettato "comandato".

**Riserva.** USD come sorgente con un piccolo esportatore USD→URDF scritto in casa con `pxr`:
praticabile proprio perché Hexy è un albero di 18 giunti rotoidali, ma da mantenere. [S] Va
rivalutata tra 12–18 mesi [S], quando gli schemi `newton:` e `mjc:` saranno usciti dalla fase v0.x
o promossi in UsdPhysics. Per la sola conversione URDF→USD, la riserva all'alpha di Newton è
l'importer di Isaac Sim 6.3, se l'host ha una GPU RTX.

**Per casi, sui dati che mancano.**

- *Host remoto x86_64 con RTX*: tutta la validazione è possibile, Isaac compreso. *x86_64 senza
  RTX*: Isaac Sim esce dal quadro, restano MuJoCo e Newton. *Host non x86_64*: niente decoder USD
  di MuJoCo né `bpy` da wheel; la FK dell'USD va calcolata in altro modo (vedi rischi).
- *LattePanda al posto del Pi*: su x86_64 si sbloccano `mujoco-usd` e `bpy` a bordo; la
  raccomandazione non cambia, cambia solo dove può girare la validazione completa.
- *Uso commerciale*: le licenze della strada raccomandata sono permissive, con due riserve da
  chiudere leggendo i testi: `usd-core` è `LicenseRef-TOST-1.0` (uso commerciale consentito solo
  [R]) e l'FBX SDK è proprietario.

## Rischi e incognite

### Stato dell'URDF attuale

`src/hexapod_description/urdf/Hexapod.urdf` **non è caricabile in un simulatore senza pulizia**.

- Contiene **26 link e 25 giunti: 18 `revolute` e 7 `floating`**. I sette floating sono `body_jnt`
  (da `root_jnt` al corpo) e sei `*_foot_jnt`, che pendono da `root_jnt` e non dalla tibia. [V]
  Sembrano i target IK del rig di Blender esportati come link, non pezzi della catena. [S] Ogni
  convertitore che non gestisce `floating` li scarta o fallisce, e un simulatore che li gestisce si
  ritrova sei corpi liberi da 1 g che cadono. [S]
- Tutti i 18 giunti hanno `lower=-1.5708 upper=1.5708 effort=1.274 velocity=3e-05`. [V]
  `velocity=3e-05` rad/s è un segnaposto: i dati pubblicati del servo (0,17–0,20 s/60°) danno
  5,2–6,2 rad/s. [S, conto] Un simulatore che rispetta quel limite tiene il robot fermo. [S]
  `effort` 1,274 N·m corrisponde a 13 kg·cm, il valore alto dei dati pubblicati, non misurato.
  [S, conto]
- **Masse e inerzie sono segnaposto** (0,1/0,1/0,2 kg per segmento): non vanno usate come dati. [V]
- I limiti ±90° sono un default: la corsa meccanica reale non è misurata.

### Discrepanza in `doc/simulation.md`

`doc/simulation.md` (riga 128) afferma che "the URDF carries no collision geometry". L'URDF
contiene invece **19 elementi `<collision>`**, tutti box. [V, ricontato per questo documento] La
frase è superata o sbagliata. Qui è solo segnalata: va corretta in un cambio a parte.

### Altri rischi

- **Convertitori alpha.** `urdf-usd-converter` e `mujoco-usd-converter` dichiarano entrambi
  "currently an Alpha product". [V] Mitigazione: versioni fissate e golden semantico.
- **Calibrazione mancante.** `rig_mapping.json` è vuoto e la corrispondenza A/B/C ↔ front/mid/back
  non è scritta da nessuna parte. [V] Senza la calibrazione dei 18 giunti il ritorno in Maya non si
  può fare correttamente, in nessun formato.
- **Collada in via di estinzione.** Tutte le mesh sono DAE e la catena Blender che le ha prodotte è
  del 2018. [V] Se serve riaprire il `.blend` con Collada, la finestra è Blender 4.5 LTS. [R]
- **Versioni di OpenUSD divergenti** tra gz-usd, plugin Adobe, convertitori Newton e validatore
  REP-158 (vedi F3).
- **`urdf2any`**, l'unica riserva a rappresentazione intermedia comune, dipende da una persona
  sola. [V]

### Incoerenze nelle note di ricerca

- Le note raccomandano `usd-core`, che su PyPI è `LicenseRef-TOST-1.0`, e insieme affermano che
  tutte le licenze della strada raccomandata sono permissive: l'uso commerciale di TOST è solo [R].
- Le note indicano OBJ e STL come scelta e riportano che Foxglove preferisce GLB: non è un
  conflitto con la decisione trasversale 10, ma la dashboard non avrà il suo formato preferito.
- Nella matrice riassuntiva delle note SDF→URDF è "parziale", mentre il dettaglio precisa che
  `sdformat_urdf` non è un convertitore di file: qui vale il dettaglio.

### Incognite, con il modo di verificarle

| Incognita | Come verificarla |
|---|---|
| `urdf-usd-converter` produce un asset conforme a REP-158? | Eseguire `ros-usd-check` sull'output; il nome del pacchetto pip è da confermare |
| MuJoCo 4.2 carica quell'USD? | Sull'host x86_64, con `mujoco[usd]==4.2.0` e la sintassi `<model content_type="text/usd">` di `doc/OpenUSD/importing.rst` |
| Newton legge URDF direttamente con `add_urdf`? | Leggere `newton.ModelBuilder` nella documentazione |
| FK dell'USD sul Pi, dove nessun motore lo carica | Provare un calcolo diretto dai frame dei giunti con `pxr` |
| maya-usd importa un asset stratificato REP-158 con payload? | Provare con l'output del convertitore |
| maya-usd converte in curve un layer di soli `over` con time sample su un asset riferito? | Provare con un file di dieci campioni |
| Houdini ha nodi dedicati a UsdPhysics? | Cercare nella documentazione della versione in uso |
| I plugin Adobe funzionano contro OpenUSD 26.x? | Compilarli sull'host; altrimenti restare su `mayapy` |
| Phobos 2.x funziona con Blender 4.x o 5.x? | Leggere `bl_info` e le issue del repository |
| Le quattro varianti di tibia per lato sono la stessa geometria? | Confrontare i vertici con trimesh |
| I DAE contengono materiali o texture usati? | L'URDF dichiara materiali propri (`coxa_mat`, ...) [V]; aprire i DAE |
| Licenze di maya-usd, plugin Adobe, `sdformat_urdf`, assimp | L'API GitHub non le classifica: aprire i file `LICENSE` |
| Termini dell'FBX SDK | Leggere la licenza sul sito Autodesk |
| `gz-mujoco` (SDF→MJCF) | Non verificato oggi: aprire il repository |
| Stato dei lavori AOUSD su attuatori e articolazioni | Aprire le pagine del Physics Working Group |

### Domande del brief rimaste irrisolte

- **F2**, lato Houdini: non è verificato se esista un LOP che scriva giunti UsdPhysics.
- **F3**: per MJCF→SDF e SDF→MJCF non c'è uno strumento verificato; per SDF→FBX non è stato
  trovato nulla.
- **F1**: lo stato dei lavori AOUSD è solo [R].

### Dati del proprietario che servono a questo documento

- Host remoto: architettura, GPU (RTX o no), sistema operativo.
- Se il LattePanda sostituisce il Pi.
- Se è previsto un uso commerciale.
- Dove vive la geometria "vera": `.blend` del 2018, scena Maya, o un CAD.
- Versioni di Maya e di Houdini in uso.
- Masse dei pezzi e corsa meccanica dei giunti, da misurare.

## Fonti

| URL | Consultata | Tipo | Cosa ne è stato ricavato |
|---|---|---|---|
| `src/hexapod_description/urdf/Hexapod.urdf` (repository) | 25/12/2026 | Codice | 26 link, 25 giunti, 7 floating, limiti, 19 collisioni, origine Phobos 1.0.1 |
| `src/hexapod_description/meshes/dae/*.dae` (repository) | 25/12/2026 | Dati | 15 mesh, dimensioni, Blender 2.79.0, `Z_UP`, metri |
| `src/hexapod_description/test/test_urdf.py` (repository) | 25/12/2026 | Codice | Test esistenti, `test_every_mesh_exists` |
| `doc/simulation.md` (repository) | 25/12/2026 | Documentazione | Divario dei nomi; frase sulle collisioni in contrasto con l'URDF |
| `tools/maya/README.md` (repository) | 25/12/2026 | Documentazione | Bridge ZeroMQ, porte, `rig_mapping.json` vuoto, `pyzmq` in `mayapy` |
| `CLAUDE.md` (repository) | 25/12/2026 | Documentazione | Topic esistenti, nomi dei motori, A/B/C non registrato |
| https://github.com/openrobotics/reps/blob/main/_posts/rep-0158:2006.md | 25/12/2026 | Specifica ufficiale (REP accettata) | Profilo USD per ROS: unità, assi, layer, `ros:joint:name`, conversioni lossy |
| https://github.com/ros-simulation/openusd-schemas | 25/12/2026 | Repository ufficiale | `ros-usd-check`, `usdRosValidators`; push 09/09/2026; licenza Apache-2.0 |
| https://openusd.org/release/api/usd_physics_page_front.html | 25/12/2026 | Documentazione ufficiale | Classi e scopo di UsdPhysics, gradi, `kilogramsPerUnit` |
| https://github.com/newton-physics/urdf-usd-converter | 25/12/2026 | Repository ufficiale | 0.4.0, stato alpha, changelog, formati mesh letti |
| https://github.com/newton-physics/urdf-usd-converter/blob/main/docs/concept_mapping.md | 25/12/2026 | Documentazione ufficiale | Mappatura URDF→USD, lacune di UsdPhysics |
| https://github.com/newton-physics/mujoco-usd-converter | 25/12/2026 | Repository ufficiale | 0.11.0, stato alpha, corpi annidati, MjcPhysics, changelog |
| https://github.com/newton-physics/newton-usd-schemas | 25/12/2026 | Repository ufficiale | Schemi codeless 0.9.0, stato sperimentale, intento di promozione |
| https://github.com/newton-physics/newton | 25/12/2026 | Repository e documentazione ufficiale | 1.9.0, Apache-2.0; `add_usd` e resolver di schema |
| https://github.com/google-deepmind/mujoco | 25/12/2026 | Repository e documentazione ufficiale | 4.2.0; USD sperimentale; `mujoco-usd` solo x86_64; mesh STL/OBJ/MSH; default del compilatore sugli URDF; `USDExporter` |
| https://docs.isaacsim.omniverse.nvidia.com/latest/importer_exporter/import_urdf.html | 25/12/2026 | Documentazione ufficiale | Importer 1.5.0, script `urdf_import.py` |
| https://docs.isaacsim.omniverse.nvidia.com/latest/importer_exporter/export_urdf.html | 25/12/2026 | Documentazione ufficiale | Limiti dell'exporter USD→URDF |
| https://github.com/isaac-sim/IsaacSim | 25/12/2026 | Repository ufficiale | 6.3.0, requisiti GPU e sistema, licenza |
| https://github.com/isaac-sim/IsaacLab | 25/12/2026 | Repository ufficiale | 3.1.0 |
| https://github.com/isaac-sim/urdf-importer-extension | 25/12/2026 | Repository | Archiviato dal 24/07/2025 |
| https://github.com/NVIDIA-Omniverse/mjcf-importer-extension | 25/12/2026 | Repository | Archiviato dal 24/07/2025 |
| https://github.com/syundo0730/urdf2any | 25/12/2026 | Repository | 0.3.0, funzioni e limiti, 1 stella |
| https://github.com/kscalelabs/urdf2mjcf | 25/12/2026 | Repository | Fermo dal 26/09/2025 |
| https://github.com/eric-heiden/URDF2MJCF | 25/12/2026 | Repository | Fermo dal 2018, senza licenza |
| https://github.com/iory/mjcf2urdf | 25/12/2026 | Repository | Fermo dal 2020 |
| https://github.com/PiggyGaGa/URDF2FBX | 25/12/2026 | Repository | Esistenza, MIT, 02/2025, 9 stelle |
| https://github.com/LightwheelAI/usd2mjcf | 25/12/2026 | Repository | 27/07/2026, nessuna release |
| https://github.com/LightwheelAI/mjcf2usd | 25/12/2026 | Repository | Fermo dal 08/08/2025 |
| https://github.com/NTHuyenTran/usd-to-urdf-converter | 25/12/2026 | Repository | 09/2026, 0 stelle |
| https://github.com/bresilla/urdf2usd | 25/12/2026 | Repository | 04/2026, 0 stelle |
| https://github.com/gazebosim/gz-usd | 25/12/2026 | Repository ufficiale | `sdf2usd`, `usd2sdf`; solo OpenUSD 24.08; nessuna release |
| https://github.com/gazebosim/sdformat | 25/12/2026 | Repository ufficiale | Parser URDF, push 15/12/2026 |
| https://github.com/gazebosim/gz-common | 25/12/2026 | Repository ufficiale | Loader di mesh |
| https://github.com/ros/sdformat_urdf | 25/12/2026 | Repository ufficiale | È un plugin, non un convertitore di file |
| https://github.com/ros2/rviz | 25/12/2026 | Codice (`mesh_loader.cpp`) | RViz carica le mesh con assimp e `.mesh` |
| https://github.com/Autodesk/maya-usd | 25/12/2026 | Repository ufficiale | 0.38.0; meccanismo Adaptor; nessun export fisico integrato |
| https://github.com/adobe/USD-Fileformat-plugins | 25/12/2026 | Repository ufficiale | 2026.12; FBX SDK 2020.3.9; USD 23.08–25.11; `usdcat` FBX↔USD |
| https://github.com/dfki-ric/phobos | 25/12/2026 | Repository ufficiale | 2.0.2; Blender ≥ 3.3; CLI; avviso di migrazione |
| https://github.com/HoangGiang93/urdf_importer | 25/12/2026 | Repository | Importer URDF per Blender, 147 stelle |
| https://github.com/robotology/blender-robotics-utils | 25/12/2026 | Repository | Fermo dal 04/12/2024 |
| https://github.com/rerun-io/rerun | 25/12/2026 | Documentazione ufficiale (`docs/content/convert/urdf.md`) | Importer URDF, formati mesh, texture non supportate |
| https://docs.foxglove.dev/docs/visualization/panels/3d | 25/12/2026 | Documentazione ufficiale | Sorgenti URDF e formati mesh |
| https://github.com/stack-of-tasks/pinocchio | 25/12/2026 | Repository | Formati letti, licenza |
| https://github.com/Genesis-Embodied-AI/Genesis | 25/12/2026 | Repository | Formati letti |
| https://github.com/ufbx/ufbx | 25/12/2026 | Repository | Licenza, sola lettura |
| https://github.com/facebookincubator/FBX2glTF | 25/12/2026 | Repository | Vincolo FBX SDK 2019.2 |
| https://github.com/pablode/guc | 25/12/2026 | Repository | glTF→USD |
| https://github.com/assimp/assimp | 25/12/2026 | Repository | Data dell'ultimo push |
| https://github.com/mikedh/trimesh | 25/12/2026 | Repository | Versione, licenza |
| https://github.com/foxglove/mcap | 25/12/2026 | Repository ufficiale | Pacchetti `mcap`, `mcap-ros2-support` |
| `https://pypi.org/pypi/<pkg>/json` (mcap, mcap-ros2-support, rosbags, usd-core, usd-exchange, urdf-usd-converter, mujoco-usd-converter, mujoco, mujoco-core, mujoco-usd, urdf2any, yourdfpy, urchin, pin, trimesh, newton, newton-usd-schemas, pycollada, bpy, assimp-py, ufbx) | 25/12/2026 | Registro ufficiale | Versioni, date, licenze, piattaforme dei wheel |
| https://github.com/search (query "maya urdf", "urdf maya plugin", "maya urdf exporter", "houdini urdf", "usd to urdf", "mjcf2urdf", "fbx urdf") | 25/12/2026 | Ricerca | Assenza di esportatori Maya/Houdini→URDF; progetti minori |
| https://www.linuxfoundation.org/press/aousd-drives-global-3d-data-interoperability-ai-workflows-with-core-spec-milestones-and-members | 25/12/2026 | Comunicato, letto solo in riassunto | [R] Stato del Physics Working Group AOUSD |
| https://devtalk.blender.org/t/moving-collada-i-o-to-legacy-status/34621/79 | 25/12/2026 | Forum ufficiale, letto solo in riassunto | [R] Collada rimosso in Blender 5.0 |
| https://unity.com/legal/autodesk-fbx | 25/12/2026 | Copia di terzi della licenza, letta solo in riassunto | [R] Termini dell'FBX SDK |
| Help di Arise Rigging System, pagina "Rig Export" (Freshdesk; URL non registrato nelle note) | 25/12/2026 | Documentazione del prodotto, letta solo in riassunto | [R] Export FBX e azioni personalizzate da 1.13.00 |
| https://www.sidefx.com/docs/hdk/class_usd_physics_joint.html | 25/12/2026 | Documentazione ufficiale, solo titolo | UsdPhysics presente nell'HDK |
