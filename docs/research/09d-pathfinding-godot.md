# Area D — Pathfinding 3D in Godot e ritorno del risultato a ROS (28 dicembre 2026)

Legenda: **[V]** letto oggi sulla fonte primaria (o nel repository); **[NV]** non verificato
(riassunto di ricerca, terzi, o non riletto oggi); **[S]** mio ragionamento o stima. Nessun codice è
stato eseguito: nessun tempo in questo documento è misurato sull'hardware del progetto.

## Conclusione

- A un esapode che cammina non serve una ricerca 3D a voxel: serve un grafo di percorribilità 2.5D
  con gradino, pendenza, ingombro e altezza libera. La ricerca 3D ha senso solo per più piani, e lì
  [03-terreno-navigazione.md](03-terreno-navigazione.md) propone già una
  mappa per piano più `nav2_route`. Lo confermo [S].
- **Percorso preferito**: in Godot si clicca il goal, il robot (o la stazione) pianifica con Nav2 e
  il percorso torna al viewer per la sola visualizzazione. Il client invia un goal, non un percorso.
- **Ripiego**: Godot calcola il percorso su una navmesh e lo invia come *proposta*, validata a bordo.
- In entrambi i casi il gateway attuale resta com'è: il canale di ritorno è un altro processo.
- Oggi nulla di questo può muovere il robot: mancano odometria, mappa e il nodo da andatura ad
  angoli dei giunti [V, CLAUDE.md].

## 1. Cosa offre Godot oggi

L'ultima stabile è **4.8, del 10 dicembre 2026**; 4.9-dev1 (23 dicembre) è uno snapshot [V].

### NavigationServer3D (Recast dentro il motore)

- La classe è ancora marcata **experimental** [V].
- Si può cuocere una navmesh a programma avviato, anche da **soli array di triangoli**: parsing
  dello `SceneTree` solo sul thread principale, ma con array puri tutto il bake può stare in un
  thread [V]. Il collo di bottiglia abituale è il parsing delle mesh visive, che stalla il
  rendering [V].
- `bake_from_source_geometry_data_async` usa il `WorkerThreadPool`; se l'impostazione
  `navigation/baking/thread_model/baking_use_multiple_threads` è falsa, ricade sul bake **sincrono**
  [V, sorgente 4.8-stable]. Sull'export web single-thread del progetto va assunto che il bake
  blocchi il frame [NV: la documentazione dei binding godot-rust dice che il thread è disattivato
  automaticamente sul web senza thread; il sorgente letto non lo mostra].
- A blocchi: più region con `border_size` e AABB di bake [V]. `cell_size` troppo piccolo può
  bloccare o far crashare il gioco [V]. Default 0,25 m, da portare a 2-3 cm per noi [V default, S].
- Parametri utili: `agent_radius`, `agent_height`, `agent_max_climb`, `agent_max_slope`,
  `filter_ledge_spans`, `filter_walkable_low_height_spans` [V]. `agent_max_climb` è arrotondato per
  difetto a multipli di `cell_height` [V]: con 1 cm un gradino di 3 cm si esprime.
- **Limiti per un esapode** [S]: l'agente è un cilindro (le zampe distese fanno un raggio grande e
  chiudono i passaggi stretti); niente rugosità né costo per cella (solo per region); "ignoto" e
  "vuoto" coincidono; un gradino ha la stessa soglia in salita e in discesa; la geometria va data
  come triangoli, quindi i voxel vanno prima trasformati in superfici; Godot è Y-up, ROS Z-up.

### AStar3D e AStarGrid2D

- `AStar3D`: grafo generico; `get_point_path()` un thread alla volta; percorsi parziali; filtro dei
  vicini da estensione [V]. Ogni voxel va aggiunto come punto con i suoi archi: per 1,6 milioni di
  punti la costruzione da GDScript e la memoria (centinaia di MB) lo rendono inadatto [S].
- `AStarGrid2D`: griglia 2D con jump point search, che però **ignora i pesi** delle celle [V].
  Senza jumping è la scelta naturale per un costo di percorribilità 2D nel client [S]. Non conosce
  quote: il gradino va codificato come cella solida o peso.

### Renderer: niente compute shader

In `gl_compatibility` (il renderer del progetto, unico sul web) **compute shader e
`RenderingDevice` non esistono** [V]. Un pathfinding su GPU chiede di passare a Forward+/Mobile e
di rinunciare al web [V + S].

### GDExtension: correzione a una premessa iniziale

- Il web **non** è escluso: l'export ha l'opzione "Extensions Support", e l'estensione va compilata
  anche per il web [V].
- Non va ricompilata a ogni release: un'estensione costruita per una minor precedente "should work
  in later minor versions, but not vice-versa" [V]. È un "should": la regola "sempre l'ultima
  stabile" richiede comunque un test a ogni aggiornamento (`scripts/check-viewer.sh`) [S].
- Costa però toolchain per tre bersagli (Linux, Windows, wasm) nell'immagine: da fare solo se una
  misura mostra che GDScript non basta [S].

### Addon di terzi

| Addon | Ultimo commit | Licenza | Godot | Tipo | Giudizio |
|---|---|---|---|---|---|
| [RevolNoom/godot_flight_navigation_3d](https://github.com/RevolNoom/godot_flight_navigation_3d) (sparse voxel octree + A*) | 2026-08-25 [V] | MIT [V] | provato 4.4.1 e 4.5, Linux x86_64 [V] | probabilmente C++ GDExtension [NV] | Volo libero, nessun aggiornamento incrementale [V]; "troppo lento per il tempo reale" secondo un utente [NV]. Scartato |
| [TheFamousRat/GodotFlowField](https://github.com/TheFamousRat/GodotFlowField) | 2021-04 [V] | non letta | 3.2 [NV] | — | Morto |
| [D2klaas/Godot-4-VectorFieldNavigation](https://github.com/D2klaas/Godot-4-VectorFieldNavigation) | 2024-05 [V] | non letta | 4 [NV] | — | Campo vettoriale per folle: non serve |
| [Interactive Grid GDExtension](https://godotengine.org/asset-library/asset/4372) | non letto | non letta | 4.4-4.6 [NV] | C++ GDExtension [NV] | Griglia per giochi, A* 2D |

Non ho trovato addon mantenuti per JPS 3D o Theta*/lazy Theta* 3D in Godot 4 [NV: due ricerche, non
è una prova di assenza]. Se servisse un any-angle, lazy Theta* su griglia 2D sono poche decine di
righe [S].

## 2. Prestazioni: griglia 10 x 10 x 2 m a 5 cm (200 x 200 x 40 = 1,6 milioni di voxel)

| Misura | Dato | Fonte |
|---|---|---|
| A* 3D in C++ (g++ -O3, Ryzen 7 8845HS, un thread), stanze 10x10x3 m a 5 cm, mediana compresa la griglia | 63 ms; magazzino 12x8x3 m (~2,3 M voxel): 331 ms | [motion-planning-cpp](https://github.com/MohnishM21/motion-planning-cpp) [V]; repository di 3 commit, non riprodotto |
| A* in GDScript, mondo 64x12x64, ~3 100 espansioni, runner CI | ~129 ms a query, circa 40 us a espansione (conto mio) | [NestKeeper #53](https://github.com/Flippeen/NestKeeper/issues/53) [NV: letto solo nel riassunto di ricerca] |

Conseguenze [S]:

- A 40 us a espansione, 100 000-1 000 000 espansioni valgono 4-40 s. Un A* 3D scritto in GDScript
  su quella griglia **non è praticabile**, nemmeno in un thread. È un ordine di grandezza: l'A* di
  quella fonte può essere scritto male.
- In 2D la stessa stanza sono 40 000 celle: `AStarGrid2D` (nativo) basta senza estensioni.
- C++ (nel motore o in un nodo) serve se si vuole davvero il 3D; Rust via GDExtension è possibile ma
  aggiunge una toolchain. La compute shader non è disponibile (vedi sopra).

## 3. Cosa serve davvero a un esapode

| Requisito | Navmesh Godot | Griglia 2.5D (`grid_map`) | Voxel 3D |
|---|---|---|---|
| Gradino massimo | sì, soglia unica | sì, anche orientato | da derivare |
| Pendenza, rugosità | solo pendenza | sì | da derivare |
| Ingombro del corpo | raggio circolare | inflazione o impronta | sì |
| Altezza libera (tavoli, sedie) | `agent_height` | layer "soffitto" da aggiungere | naturale |
| Più piani sovrapposti | sì | no (una mappa per piano) | sì |
| Ignoto distinto da libero | no | sì | sì |
| Appoggi dei piedi | no | sì | scomodo |
| Costo | basso | minimo | alto |

L'altezza libera di una griglia 2.5D si ottiene tenendo, per cella, la quota del suolo e quella del
primo ostacolo sopra: due layer [S].

**Passi.** Il pianificatore produce il percorso del *corpo*. La scelta degli appoggi è un secondo
livello, a orizzonte di uno o due passi, sulla mappa di elevazione locale **a bordo**.
`dashboard/footholds` oggi mostra dove stanno i piedi secondo il ciclo dell'andatura, contati e non
misurati [V]; non è un pianificatore. Il gradino `step_height` configurato è 3 cm [V]: è il limite
naturale per `agent_max_climb` finché non si misura altro [S]. Non ho trovato un footstep planner
ROS 2 mantenuto per esapodi [NV].

## 4. Nodo ROS o client Godot

### Candidati ROS 2

| Candidato | Stato | Note |
|---|---|---|
| Nav2 1.3.14 (Jazzy): `SmacPlanner2D`, `SmacPlannerLattice`, `nav2_route` | binari arm64 [V il 25/12, ricerca 03] | **Scelta**; costmap 2D, nessuna quota: serve il ponte da `grid_map` |
| Planner C++ proprio su `grid_map` | `grid_map` in rosdistro Jazzy [V] | A*/lazy Theta* con gradino orientato e altezza libera; poche centinaia di righe testabili senza hardware [S] |
| Planner 3D su OctoMap/Bonxai | `octomap_mapping` 2.3.1 in Jazzy [V] | Mattoni di mappa, non pianificatori |
| OMPL | 1.7.0 in Jazzy [V] | Campionamento: utile per un braccio o per volo libero, non per terreno [S] |
| [TGS-Planner](https://github.com/GREAT-WHU/TGS-Planner) | BSD-3, Jazzy, ultimo commit 2026-12-21, nessuna release [V] | Multi-livello, provato su Go2, ma vuole LiDAR e odometria [V]. Da osservare |
| [mesh_navigation](https://github.com/naturerobots/mesh_navigation) | BSD-3 [V il 25/12] | Mesh pre-costruita e Move Base Flex |
| PCT_planner | GPL-2.0 [V il 25/12] | Scartato |

Non ho trovato un pianificatore voxel 3D per Jazzy mantenuto e adottabile così com'è [NV].

### Confronto

| | Planning a bordo / in ROS | Planning nel client Godot |
|---|---|---|
| Flusso | click -> goal -> robot: mappa + Nav2 -> `plan` -> gateway -> viewer | mappa -> viewer -> bake -> percorso -> canale di ritorno -> validazione -> inseguimento |
| Mappa usata | la stessa che il robot controlla | una copia, in ritardo, che il protocollo oggi non porta (servirebbe un nuovo flusso) |
| PC spento o in standby | il robot continua a funzionare | niente pianificazione |
| Ripianificazione per un ostacolo | locale | dipende dalla rete |
| Potenza | Pi 4 / N5105: sufficiente per 2D [S] | RTX 2080 Super: sprecata, Recast e A* girano su CPU |
| Test senza hardware | gtest, `nav2_loopback_sim` | test GDScript, export web da provare a parte |

La GPU del workstation non accelera né Recast né A* di Godot [S]. Il suo vantaggio è per splat e
voxelizzazione (altre aree), non per il pathfinding.

**Devono restare sul robot**: `MotionGate`/`MotionHold`, l'arresto per ostacolo vicino (oggi
`dashboard/obstacles` rileva ma nulla agisce [V]: con Nav2 sarà `collision_monitor`), la mappa
locale, la scelta degli appoggi, il watchdog sul percorso.

### Fiducia in una mappa da splat

Uno splat non è una superficie: i "floater" diventano ostacoli e i buchi diventano vuoti; scala e
frame vanno ancorati a `map`. Per il pathfinding la sorgente giusta è la depth (mappa di elevazione
o voxel da depth); lo splat serve a chi guarda e a cliccare il goal [S].

## 5. Canale di ritorno

**Non** si aggiunge nulla a `hexapod_gateway`: `test_gateway_node` continua a pretendere che il
nodo non offra nulla [V].

### Disegno proposto [S]

- **Nuovo pacchetto e processo** `hexapod_goal_inlet` (C++20, uWebSockets), porta 8091, spento di
  default (profilo compose a sé). Se muore, il viewer continua a vedere.
- **Tre messaggi accettati**, JSON a schema chiuso: `goal {id, map_id, x, y, z, yaw}`,
  `path {id, map_id, poses[]}` (solo nel ripiego), `cancel {id}`. Nessun nome di topic dal client.
- **Due soli publisher**: `proposal/goal` (`geometry_msgs/msg/PoseStamped`) e `proposal/path`
  (`nav_msgs/msg/Path`). **Mai `goal_pose`**: `bt_navigator` di Nav2 lo ascolta e partirebbe subito
  [NV: non riletto oggi]. Un test sul grafo ROS fallisce se compare un altro publisher, un service o
  un client.
- **Autenticazione**: token lungo da file `.env`, obbligatorio (senza token il processo non parte).
  Il browser non può impostare header nell'handshake [V, `WebSocketPeer`], quindi sfida e risposta
  HMAC nel primo frame, uguale per web e nativo. La pagina servita da 8090 ha altra porta: il
  controllo di `Origin`/`Host` va replicato ammettendo quell'origine.
- **Cifratura**: HMAC non cifra né protegge i frame successivi da chi può alterare il traffico.
  Ascoltare solo sull'interfaccia Tailscale (o loopback con proxy TLS). Sul web sotto HTTPS serve
  `wss://` con il nome del certificato [V].
- **Limiti in C++**: un solo operatore alla volta; frame <= 64 KiB; `goal` <= 1/s, `path` <= 2/s;
  <= 500 pose; numeri finiti; quaternione normalizzato; violazione = chiusura della connessione.
- **Validazione a bordo** (nodo `path_guard`, separato dall'inlet): `frame_id` e `map_id` attuali;
  età massima; primo punto entro 0,2 m dal robot; passo tra pose limitato; goal in area nota;
  percorribilità **sulla mappa del robot**. `nav2_msgs/srv/IsPathValid` esiste su Jazzy [V], ma
  controlla la costmap, non gradino né altezza libera: quelli vanno aggiunti.
- **Armamento**: la proposta non arma e non sveglia nulla. Il robot la mostra al viewer come
  `pending`; parte solo con un'accettazione **fisica** (un tasto del joypad) a `motion_enabled`
  vero. Un goal arrivato da disarmato viene scartato, non messo in coda ("nothing resumes by
  itself" [V]). La futura catena Nav2 -> andatura -> giunti deve passare lo stesso cancello, che
  oggi vive nel bridge e copre solo lo stream ZeroMQ [V].
- **Disconnessione o ritardo**: heartbeat a 1 Hz; dopo 3 s senza, l'inlet pubblica l'annullamento e
  il robot si ferma su sei piedi. Nessuna ripresa alla riconnessione. Un messaggio con età oltre
  2 s si scarta. Il client mostra `accepted/rejected(reason)` che torna dal gateway in sola lettura.
- **Latenza**: per goal e percorso (pochi kB, meno di 1 Hz) 50-200 ms di coda Wi-Fi [NV, stima
  della ricerca 03] sono irrilevanti; per i riflessi la rete non entra mai. Tailscale può passare da
  un relay: da misurare.
- **Rischi residui**: DDS resta aperto a chi entra nel grafo [V, SECURITY.md]: l'inlet non lo
  peggiora né lo risolve. Un token rubato permette di proporre goal, non di muovere senza il tasto.

### Il click nella vista 3D

`Camera3D.project_ray_origin/normal`, intersezione con il collider del pavimento o della navmesh
(oppure con il piano z=0 finché non c'è mappa), trascinamento per la direzione, conversione da Y-up a
Z-up, marcatore "proposto" distinto da "accettato". Non cliccare direttamente sulle gaussiane: non
hanno superficie di collisione [S]. Nel primo passo basta la vista dall'alto "Walk from above" [S].

## 6. Raccomandazione

**Preferito**: goal dal client, planning in ROS (Nav2 `SmacPlanner2D` su costmap da `grid_map`),
percorso mostrato da gateway. `AStarGrid2D` o navmesh nel client solo come anteprima, se servirà.

*Esperimento (un giorno, Pi 4, senza servo)*: `planner_server` con mappa statica 10 x 10 m a 5 cm
(e 2 cm), 100 goal casuali. Misure: tempo di `ComputePathToPose` al 95° percentile, RSS, CPU a 1 Hz
di ripianificazione. **Soglie di abbandono**: p95 > 500 ms, oppure > 25 % di un core, oppure > 300
MB a 5 cm. In caso: stesso test sulla stazione; poi planner proprio.

**Ripiego**: bake della navmesh nel client e `path` come proposta.

*Esperimento (un giorno, workstation RTX più browser)*: scena sintetica 10 x 10 m da array di
triangoli (gradini di 3 e 8 cm, un tavolo con 10 cm di luce, una porta), `cell_size` 2 cm,
`cell_height` 1 cm, export Linux e Web. Misure: durata del bake, frame più lungo, tempo di
`query_path`, correttezza dei quattro casi. **Soglie di abbandono**: bake > 2 s su desktop, stallo
web > 500 ms (in quel caso: solo desktop o a blocchi), oppure un caso di percorribilità sbagliato
che i parametri non correggono.

## 7. Domande aperte

| Domanda | Come si chiude |
|---|---|
| Il bake async nel web single-thread blocca? | Esperimento del ripiego, profiler |
| Quanto costa A* in GDScript su questa macchina? | Microbenchmark headless a 40 000 e 1,6 M celle |
| Gradino, raggio e luce veri del robot | Misura al banco (dipendono da massa e servo) |
| Quale mappa esiste davvero? | Aree percezione e voxel; senza mappa e odometria il planning è solo dimostrativo |
| Si vuole la conferma fisica per ogni goal? | Decisione del proprietario |
| Tailscale diretto o via relay? | `tailscale ping` e misura di andata e ritorno |

## 8. Proposta per TODO.md

```markdown
3D pathfinding and goals:

- [ ] Measure the step height, footprint radius and clearance the robot really needs
- [ ] Time Nav2 SmacPlanner2D on a static 10 m map on the Pi 4
- [ ] Bridge grid_map traversability (step, slope, overhead) to a costmap
- [ ] Carry the planned path to the viewer through the read-only gateway
- [ ] Try a Godot navmesh bake from triangles, on the desktop and on the web export
- [ ] Design hexapod_goal_inlet: own port, token, goal and cancel only, graph test
- [ ] Add path_guard on the robot: validate, expire, require a joypad accept
- [ ] Set a goal by clicking in the viewer
- [ ] Stop on a near obstacle on the robot, without the network
```

## 9. Riga per STATUS.md

| Area | State | Note |
|---|---|---|
| 3D pathfinding | Researched, not started | Goal from the viewer, planning in ROS; needs a map, odometry and gait to joints |

## 10. Fonti

| Fonte | Stato |
|---|---|
| <https://godotengine.org/download/archive/> | [V] 4.8 stabile |
| <https://docs.godotengine.org/en/stable/tutorials/navigation/navigation_using_navigationmeshes.html> | [V] |
| <https://docs.godotengine.org/en/stable/classes/class_navigationmesh.html> | [V] |
| <https://docs.godotengine.org/en/stable/classes/class_navigationserver3d.html> | [V] |
| <https://raw.githubusercontent.com/godotengine/godot/4.8-stable/modules/navigation_3d/3d/nav_mesh_generator_3d.cpp> | [V] |
| <https://docs.godotengine.org/en/stable/classes/class_astar3d.html>, `class_astargrid2d.html`, `class_websocketpeer.html` | [V] |
| <https://docs.godotengine.org/en/stable/tutorials/rendering/renderers.html> | [V] niente compute in Compatibility |
| <https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_web.html> | [V] thread ed estensioni |
| <https://docs.godotengine.org/en/stable/tutorials/scripting/cpp/about_godot_cpp.html> | [V] compatibilità |
| <https://godot-rust.github.io/docs/gdext/master/godot/classes/navigation_region_3d/struct.SignalsOfNavigationRegion3D.html> | [NV] solo riassunto |
| <https://github.com/godotengine/godot-proposals/discussions/14847> | [NV] solo riassunto |
| <https://raw.githubusercontent.com/ros/rosdistro/master/jazzy/distribution.yaml> | [V] ompl, octomap_mapping, grid_map |
| <https://raw.githubusercontent.com/ros-navigation/navigation2/jazzy/nav2_msgs/srv/IsPathValid.srv> | [V] |
| Repository in tabella | date dei commit dai feed Atom [V] |
| `docs/research/03-terreno-navigazione.md` | [V come lettura; i suoi numeri sono del 25/12] |
| `doc/gateway-protocol.md`, `SECURITY.md`, `src/hexapod_gait` | [V] |
