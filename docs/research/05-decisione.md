# Area E — Strato decisionale

Legenda: **[V]** verificato sulla fonte primaria; **[R]** riportato da terzi o dichiarato dal
produttore senza riscontro indipendente; **[S]** stima. Tutte le fonti sono state consultate il
25 dicembre 2026. Il documento riporta le note di ricerca in
[scratch/notes/E-decisione.md](scratch/notes/E-decisione.md); nessuna verifica aggiuntiva è stata
fatta in fase di scrittura.

Quattro termini, per chi non viene dalla robotica:

- **Behavior tree (BT)**: albero di nodi valutato ("tick") a frequenza fissa; ogni nodo risponde
  SUCCESS, FAILURE o RUNNING. È un grafo di stati con priorità e fallback espliciti: simile a una
  state machine, ma componibile come un node graph.
- **Nav2**: lo stack di navigazione standard di ROS 2. Il suo orchestratore interno è un behavior
  tree costruito su BehaviorTree.CPP.
- **Decisore**: il componente che sceglie quale missione eseguire, a 1-2 Hz. Non comanda giunti.
- **Output vincolato (constrained decoding)**: il campionatore del modello può emettere solo token
  che rispettano una grammatica o un JSON Schema. L'output è sempre sintatticamente valido; non per
  questo è corretto.

## Conclusione

L'esecutore e garante della missione è un behavior tree locale, BehaviorTree.CPP 4.11, lo stesso
motore che Nav2 porta con sé su Jazzy; il decisore di default sono regole deterministiche a bordo.
Jev di TypeSafe AI esiste ed è documentato, ma è un servizio cloud statunitense in "early access",
senza SLA e senza regione europea: può fare al massimo il consigliere opzionale, mai l'esecutore né
il garante della sicurezza, sia che il cloud a pagamento venga accettato sia che no. Il consigliere
sta dietro un'unica interfaccia ROS 2 (`mission/advise`) con backend intercambiabili: regole,
modello a pesi aperti sulla GPU remota, Jev. I VLM/VLA di navigazione sono dimostrazioni di
ricerca: nessuno è utilizzabile su questo robot oggi.

## Candidati considerati

### E1. Jev (TypeSafe AI)

| Candidato | Manutenzione | Licenza | Requisiti | Maturità |
| --- | --- | --- | --- | --- |
| **Jev** (`POST https://api.typesafe.ai/v1/systemone`) | lanciato il 15/09/2026; versioni `jev-1.13.0`, `jev-1.14.0`, `jev-1.16.0` (16/12/2026) [V] | proprietario, solo API ospitata; nessuna pagina parla di pesi scaricabili [V per assenza] | rete verso un servizio ospitato "primarily" negli USA; account a pagamento; SDK Python ≥ 3.10 e Node ≥ 22, nessun SDK C++ [V] | "early access", nessuno SLA [V]. **Solo consigliere opzionale.** |

### E2. Esecutori: behavior tree, macchine a stati, planner

| Candidato | Manutenzione | Licenza | Requisiti (ROS 2 Jazzy) | Maturità / motivo |
| --- | --- | --- | --- | --- |
| **BehaviorTree.CPP** | release 4.11.0 l'08/11/2026, changelog 4.11.2 del 14/12/2026, push 25/12/2026 [V] | MIT [V] | pacchetto `behaviortree_cpp` 4.11.2-1 [V rosdistro]; C++17 | Maturo, in vcpkg, fuzzing OSS-Fuzz. **Scelto.** |
| **Nav2** `nav2_behavior_tree` / `nav2_bt_navigator` | release 1.5.4 il 12/12/2026; Jazzy 1.3.14-1 [V] | Apache-2.0 per questi pacchetti; il repository è misto (anche LGPL-2.1-or-later e BSD in altri pacchetti) [V] | sì | Nodi BT pronti (`IsBatteryLow`, `IsStuck`, `RateController`, `GoalUpdater`) e 12 alberi XML di esempio [V]. Da riusare, dato che l'area C adotta Nav2. |
| BehaviorTree.ROS2 (wrapper azioni/servizi) | push 25/11/2025, release 0.3.0 (10/2025), solo branch `humble` [V] | Apache-2.0 | non trovato in rosdistro Jazzy [V per assenza] | Da compilare da sorgente; in alternativa i wrapper `BtActionNode` di Nav2. |
| Groot2 (editor e monitor di BT) | 1.10.0 del 09/11/2026; AppImage aarch64 fermo a 1.9.0 [V] | proprietario; editor gratuito, monitor e log limitati a 20 nodi nella versione gratuita, PRO 590 EUR/anno [V] | non pertinente | Comodo, non necessario. Uso commerciale della versione gratuita non verificato. |
| py_trees / py_trees_ros | 2.6.0 in Jazzy [V rosdistro] | BSD [R, non riletta] | sì | Scartato: secondo motore BT accanto a quello di Nav2. |
| **YASMIN** (FSM) | release 6.1.5 il 22/12/2026 [V] | Apache-2.0 [V] | 6.1.5-1 [V] | C++ e Python, editor e viewer grafici, FSM da XML. **Riserva.** |
| SMACC2 (FSM gerarchica C++) | release 3.1.0 il 31/05/2026, commit fino al 25/11/2026 [V] | Apache-2.0 [V] | 3.1.0-2 [V] | Scartato: molto template C++, curva ripida. |
| FlexBE | ultimo commit 20/05/2026 [V] | BSD-3-Clause [V] | 3.0.7-1 [V] | Scartato: orientato alla supervisione umana con UI web, meno attivo. |
| PlanSys2 (PDDL) | push 22/12/2026 [V] | Apache-2.0 [V] | 4.0.0 [V] | Scartato: planner simbolico utile con decine di azioni, non con dieci missioni. |

### E2. Decisori appresi eseguibili in locale

| Candidato | Manutenzione | Licenza | Requisiti | Maturità / nota |
| --- | --- | --- | --- | --- |
| **llama.cpp** (server con `json_schema` / GBNF) | push 25/12/2026 [V] | MIT [V] | CPU, CUDA, Vulkan, Metal | Strumento. Converte un sottoinsieme di JSON Schema in grammatica. |
| **Ollama** (`format` = JSON Schema) | v0.40.26 del 24/12/2026 [V] | MIT [V] | come sopra | Strumento. Funziona anche con modelli di visione [V]. |
| **vLLM** (`structured_outputs`) | v0.36.0 del 25/12/2026 [V] | Apache-2.0 [V] | GPU NVIDIA di fatto | Strumento. Opzione `choice` nativa; API cambiata di recente. |
| Outlines | 1.3.3 del 06/08/2026 [V] | Apache-2.0 [V] | Python | Libreria; utile solo incorporando il modello in un processo Python. |
| **llama_ros** | 6.2.7 del 15/12/2026 [V] | MIT [V] | CI su Humble, Iron, Jazzy, Kilted, Lyrical [V]; non in rosdistro Jazzy [V per assenza] | Porta llama.cpp in ROS 2 (azioni, GBNF). Da sorgente. |
| **Ollaya** (server compatibile con Jev per decision model aperti) | creato il 23/09/2026, v0.18.0 del 25/10/2026, push 18/12/2026 [V] | Apache-2.0 [V] | ONNX Runtime su CPU o CUDA; GGUF via llama.cpp [V README] | **Tre mesi di vita, una persona.** Serve `/v1/systemone` in locale; l'SDK TypeSafe funziona cambiando base URL [R, dichiarazione del progetto]. |
| sys1 (server Rust compatibile) | creato il 22/09/2026, push 08/11/2026 [V] | Apache-2.0 [V] | CPU, CUDA, Metal | Alternativa più piccola (63 stelle). |
| Modello **Laya** (`convaiinnovations/laya`) | modificato 02/12/2026 [V] | Apache-2.0 [V] | 421 M di parametri, ModernBERT-large [V]; gira su CPU [R] | Solo testo. Candidato per girare a bordo [S, da misurare]. |
| Modello **Clef-Flash** (`Cloudflare/clef-flash`) | modificato 10/11/2026 [V] | Apache-2.0 [V] | 9,4 G di parametri, base Qwen3.5-9B [V]; circa 10-20 GB di VRAM secondo la quantizzazione [S] | Testo, immagini e video [R]. |
| Modello **Winnow-E4B** | [R] | non verificata | fine-tune di Gemma 4, classe 4B, GGUF Q8 [R] | "Raccomandato" da Ollaya; cifre solo autodichiarate (vedi Analisi). Identificativo Hugging Face non trovato. |

### E2. VLM/VLA di navigazione e agenti LLM

| Candidato | Manutenzione | Licenza | Requisiti | Giudizio |
| --- | --- | --- | --- | --- |
| NaVILA (RSS 2025) | push 20/08/2025 [V] | codice Apache-2.0; checkpoint `a8cheng/navila-llama3-8b-8f` senza tag di licenza [V] | VLM da 8B (base Llama 3) più una policy di locomozione RL; 16-24 GB di VRAM [S]; nessun ROS 2 nel repository [V], un workspace comunitario per Go2 su Jazzy [R] | **Ricerca.** Presuppone una policy di locomozione addestrata che esegue comandi di velocità: Hexy non l'ha. |
| NaVid / Uni-NaVid (RSS 2024/2025) | push 15/12/2025 [V] | MIT [V]; base Vicuna-7B | "circa 5 Hz su una A100" [V README]; solo codice di valutazione offline [V] | **Ricerca.** |
| GNM / ViNT / NoMaD (`visualnav-transformer`) | push 15/09/2024 [V] | MIT [V] | Jetson Orin Nano, camera fisheye, mappa topologica registrata a mano; ROS 1 Noetic [V] | **Ricerca, fermo da due anni.** |
| LeLaN | push 27/09/2024 [V] | MIT [V] | Jetson Orin AGX; provato anche con D435i; ROS 1 [V] | **Ricerca, fermo.** |
| OpenVLA | push 23/03/2025 [V] | MIT [V] | manipolazione | **Non pertinente** (bracci). |
| SmolVLA (`lerobot/smolvla_base`) | modificato 06/10/2026; LeRobot v0.7.1 del 10/12/2026 [V] | Apache-2.0 [V] | 450 M di parametri [V] | **Non pertinente**: policy di manipolazione da dimostrazioni. |
| Gemini Robotics On-Device 2 | scheda del 30/07/2026 [V] | non pubblica | non dichiarati | **Non disponibile**: solo trusted tester; manipolazione bi-braccio; piattaforme mobili "outside its current scope" [V]. |
| ROSA (NASA JPL) | v1.0.11 del 18/11/2026 [V] | Apache-2.0 [V] | Python ≥ 3.9, LangChain, un LLM a scelta; Humble/Iron/Jazzy [V badge] | **Strumento, ma per l'operatore**: assistente in linguaggio naturale per ispezionare e comandare ROS. Non è un esecutore di missione né un garante. |
| rai (Robotec.AI) | 2.12.4 dell'08/09/2026, push 07/12/2026 [V] | Apache-2.0 [V] | Python 3.12; Jazzy [V badge]; tool per Nav2 [V]; LLM cloud o locali (pagina "vendors" che cita Ollama: verificata l'esistenza del file, non il contenuto) | **Framework utilizzabile**, il più vicino a "agente LLM sopra Nav2". Agentico, a più passi: latenza di secondi, non 1-2 Hz [S]. |

## Analisi

### E1. Jev è adatto a decisioni di missione a 1-2 Hz?

**Risposta.** Tecnicamente sì come consigliere, no come unico decisore. Il budget a 1-2 Hz è di
500-1000 ms per decisione e la latenza dichiarata è 70-500 ms [R]; ma quella cifra non ha una coda
(p99), non è stata misurata dall'Europa, il Pi è in Wi-Fi [V contesto], e la documentazione del
produttore sconsiglia di affidare al modello confronti numerici e ragionamenti a più passi [V].

**Ipotesi preliminari del proprietario.** Le note ne verificano cinque. Quattro reggono, una è
falsa.

| Ipotesi | Esito |
| --- | --- |
| Il prodotto esiste | Confermata [V]: annuncio del 15/09/2026, firmato dal fondatore Diogo Almeida (ex OpenAI secondo il post stesso [R]; due anni in stealth [R]). |
| Endpoint `POST https://api.typesafe.ai/v1/systemone` | Confermata [V]. Autenticazione `Authorization: Bearer <API_KEY>`; esiste anche `GET /v1/models`. |
| Solo API ospitata, pesi non rilasciati | Confermata di fatto [V per assenza]: nessuna pagina parla di pesi scaricabili o self-hosting; "the same weights serve every account". Un confronto di terzi lo descrive "Proprietary, hosted" [R]. |
| Latenza 70-500 ms | Confermata solo come dichiarazione del produttore [R]: "70ms–500ms end-to-end" per query "System One shaped", con prove fatte "dai portatili dei fondatori sulla West Coast"; la documentazione dice "most calls complete in about 100 ms". Nessun benchmark indipendente, nessuna misura dall'Europa. |
| Input solo testo/JSON, nessuna visione | **Falsa** [V]. Lo stato può essere "text, JSON, or images": PNG/JPEG, 280-1568 px per lato, 16 MiB per file. Serve però l'header `TypeSafe-Danger-Zone-Images: true`, e la documentazione avverte: "Images and Box questions aren't yet up to our standards to call ready for production". |

**Modalità di input e di output** [V]. La richiesta contiene `model`, `state` (stringa, oggetto o
array), `questions` (almeno una domanda con nome) e `assets` opzionale per le immagini. Non esiste
alcun campo di timeout, deadline, priorità o streaming: la scadenza va imposta dal client. Le
domande sono di quattro tipi, tutte con risposta tipizzata: `choice` (scelta, probabilità per
opzione, confidenza), `score` (punteggio atteso, probabilità, confidenza), `noul` (sì/no, come
probabilità 0-1) e `box` (solo immagini, da Jev 1.14: riquadro normalizzato e confidenza). Più
domande nella stessa richiesta sono valutate in parallelo; "adding questions barely changes the
response time" è una dichiarazione [R]. La risposta riporta il modello effettivo, le risposte per
nome e i token consumati; non riporta la latenza.

**Limiti** [V]. Contesto di 64k token per richiesta e 32k per domanda (262k con header "Danger
Zone"); corpo massimo 32 MiB; 64 livelli di annidamento; solo numeri finiti; nessun limite separato
sul numero di domande. I limiti di utilizzo sono in token al secondo e richieste al secondo, per
organizzazione, e si leggono solo nella console: non esistono numeri pubblici, e non sono stati
verificati perché richiedono un account. Gli errori documentati sono 400, 401, 413, 415, 422, 429
(rate limit) e 529 (sovraccarico), con backoff esponenziale. Gli SDK ritentano da soli [V]: su un
robot il retry va disattivato o limitato, altrimenti la risposta arriva dopo la scadenza [S].

**Versioni** [V]. `jev-1.13.0`, `jev-1.14.0`, `jev-1.16.0`. Quest'ultima è del 16/12/2026, è
marcata "LTSafe", ha una vita di 24 mesi (almeno fino al 16/12/2028) e 12 mesi di preavviso prima
del ritiro. Gli alias puntano altrove: `jev-latest` a 1.14.0, `jev-preview` a 1.16.0. La pagina
avverte che i valori in uscita possono cambiare tra release: si fissa la versione esatta, mai un
alias.

**Prezzi** [V]. 0,042 USD per milione di token in ingresso (42 USD per miliardo); token in uscita
gratuiti; immagini allo stesso prezzo per token. Promozione del 50 % su `jev-1.16.0` fino al
31/12/2026. L'endpoint solo-USA costa 1,1 volte. Nessun piano gratuito descritto. Il piano "Custom"
(contatto commerciale) aggiunge limiti più alti, zero data retention, BAA e SSO. Per Hexy le note
stimano 1.500-2.500 token per richiesta a 1-2 Hz, cioè 5-18 milioni di token all'ora e
**0,2-0,8 USD per ora di funzionamento** [S]; l'ordine di grandezza è coerente con il demo del
produttore, circa 10 richieste al secondo per circa 7 USD/ora [R]. Con le immagini il costo sale, e
la guida alla stima dei token per immagine è annunciata come "coming" [V].

**Europa e dati** [V]. `api.typesafe.ai` "automatically selects a processing region based on your
location and current service load", senza garanzia che richieste successive restino nella stessa
regione; `api.us.typesafe.ai` elabora solo negli USA. **Non esiste un endpoint europeo.** La privacy
policy (17/12/2026) indica come titolare TypeSafe AI, Inc., San Francisco, con servizi "primarily
hosted in the United States", trasferimenti su decisioni di adeguatezza o Standard Contractual
Clauses, un rappresentante UE (EDPO, Bruxelles) e uno UK, e l'impegno "We will not include Inputs or
Outputs in a dataset used to modify the model weights". Non dichiara alcun periodo di conservazione
per input e output fuori dal piano con zero data retention. Il DPA si applica "if Customer is an
entity", usa le SCC 2021/914 e l'addendum UK, non cita il Data Privacy Framework; l'elenco dei
subprocessor non è stato letto. Conseguenza [S]: uno stato JSON senza dati personali (posa,
batteria, frontiere) pone pochi problemi; i fotogrammi della camera di casa sono dati personali se
riprendono persone, e mandarli a un servizio senza regione UE e senza conservazione dichiarata è una
scelta che il proprietario deve fare consapevolmente. Con un uso commerciale diventa un obbligo
formale.

**Termini d'uso** [V]. Il Master Customer Agreement (17/12/2026) non ha clausole per uso
safety-critical, robotica o sistemi fisici. Vieta di "take any action that risks harm to others"
(3.3(i)) e alcuni usi finali soggetti a controllo export (18.13). Dichiara "THE SERVICES MAY PRODUCE
INACCURATE OR ERRONEOUS OUTPUT" e "CUSTOMER IS RESPONSIBLE FOR INDEPENDENTLY EVALUATING THE OUTPUT"
(10.3). Non garantisce un servizio ininterrotto; la sospensione immediata è possibile (7). La
responsabilità è limitata al maggiore tra 12 mesi di importi pagati e **100 USD** (13.2), e per
trial e beta vale "NO WARRANTY, INDEMNITY, OR SUPPORT" (17). L'Acceptable Use Policy (17/12/2026)
tocca il tema solo per le armi: l'uso in robotica non è vietato né previsto. I Terms of Use del sito
(19/09/2026, legge del Delaware) riguardano il sito, non l'API. Nessuno SLA in nessun documento.

**Limiti dichiarati dal produttore** [V], dalla pagina "Model jaggedness", con la conseguenza per
Hexy:

- *Numeri e conteggi*: "Jev is not a calculator"; non giudica in modo affidabile se due valori sono
  vicini e i livelli di `score` sono "weak in numerical calibration". Soglie di batteria, alzata
  contro altezza massima del passo, distanze: in codice, mai al modello. Allo stato si passano
  etichette già calcolate (`battery: "low"`).
- *Indirezione e ragionamento a più passi*: accuratezza ridotta. Una domanda atomica per decisione.
- *Stato grande o irrilevante*: l'accuratezza cala. Stato compatto e filtrato (E3).
- *Contenuto avversario*: lo stato non è trattato come ostile; istruzioni iniettate cambiano le
  risposte. Mai testo libero non filtrato nello stato, per esempio testo letto da cartelli via OCR.
- *Ordine delle opzioni*: "leans toward the option that comes first". L'opzione sicura (`hold`) va
  per prima, e la stabilità si verifica riordinando.
- *Lettura letterale* delle istruzioni.

**Conclusione per i due casi.**

- *Cloud a pagamento accettato*: Jev è usabile come consigliere opzionale per i giudizi semantici
  (quale frontiera esplorare, questa scala è plausibile), sempre dietro il BT locale e sempre con un
  fallback; versione fissata `jev-1.16.0`, stato solo testuale, niente immagini. Il costo è
  trascurabile.
- *Cloud a pagamento non accettato*: nessuna perdita. Lo stesso contratto di interfaccia è servito
  in locale da modelli a pesi aperti sulla GPU remota (E2), oppure il consigliere si omette.

### E2. Alternative: strumenti e dimostrazioni di ricerca

**Strumenti utilizzabili oggi.** Sono tre gruppi.

Il primo è l'esecutore. BehaviorTree.CPP 4.11 è MIT, C++17 come minimo, mantenuto attivamente [V].
Nav2 su Jazzy dipende da `behaviortree_cpp` [V, `package.xml` del branch `jazzy`], quindi la
libreria è già nel grafo delle dipendenze. Gli alberi sono XML caricati a runtime: si modificano
senza ricompilare, come gli script Lua dei motori. Il carico sul Pi 4 è stimato trascurabile a
10-20 Hz con poche decine di nodi [S]. Un'attenzione [S]: il README consiglia vcpkg, ma nel
container il pacchetto ROS `ros-jazzy-behaviortree-cpp` e una copia vcpkg darebbero due risposte
diverse alla stessa `find_package`, proprio il caso che `CLAUDE.md` vieta. Si usa **una sola fonte,
quella ROS**, perché Nav2 è linkato contro quella. Le state machine (YASMIN, SMACC2) funzionano, ma
duplicano un motore che Nav2 porta comunque; PlanSys2 è sovradimensionato per una decina di azioni.

Il secondo è il decisore a regole. Per le missioni previste (esplora, vai a, sali la scala,
fermati, torna indietro) **un modello appreso non è necessario**: bastano condizioni BT sullo stato.
Il modello aggiunge valore solo dove il giudizio è semantico e non si riduce a soglie: scegliere tra
frontiere equivalenti, valutare se ciò che è stato rilevato è davvero una scala percorribile,
interpretare una richiesta in linguaggio naturale dalla dashboard. La documentazione di Jev
raccomanda la stessa divisione: "Code handles deterministic work and owns the control flow" [V].

Il terzo sono i modelli locali con output vincolato, sulla GPU remota. Le strade verificate:

- *llama.cpp*: `json_schema` nel corpo, o `response_format` su `/chat/completions`. Limiti
  documentati [V]: lo schema non viene inserito nel prompt e va descritto a parte;
  `minimum`/`maximum` valgono solo per `integer`, non per `number`; le funzioni non supportate sono
  "skipped silently"; mancano `not`, `if/then/else`, `uniqueItems`, `patternProperties`. Lo schema
  delle decisioni deve quindi usare solo `enum`, interi con limiti e oggetti chiusi, e va comunque
  rivalidato in C++.
- *Ollama*: campo `format` con JSON Schema; consiglia temperatura 0 e schema ripetuto nel prompt;
  funziona con modelli di visione; non è supportato su Ollama cloud [V].
- *vLLM*: `structured_outputs` con opzione `choice`. I vecchi parametri `guided_*` sono stati
  rimossi nella v0.12.0 e il backend `lm-format-enforcer` nella v0.35.0 [V]: gli esempi in
  rete anteriori al 2026 non funzionano più.

Con un LLM generalista si ottiene una scelta valida ma non una probabilità calibrata: la
"confidenza" scritta dal modello nel JSON è testo, non una misura.

**Decision model a pesi aperti: da trattare con cautela.** È la scoperta non prevista dal brief. Da
settembre 2026 esistono modelli aperti (Laya, Clef-Flash, Winnow-E4B) e server (Ollaya, sys1) che
parlano lo stesso wire format di Jev, `POST /v1/systemone`, in locale. Restituiscono probabilità per
opzione in un solo forward pass [R]. Se reggono, la scelta tra cloud e locale diventa una variabile
di configurazione: lo stesso client punta a Jev oppure alla GPU remota cambiando URL e nome del
modello. Le riserve sono tre e vanno tenute insieme:

- l'ecosistema ha **tre mesi**; Ollaya è mantenuto da una persona [V README];
- tutte le cifre sono **autodichiarate** dal progetto Ollaya e non hanno riscontro indipendente [R]:
  accuratezza 0,724 per Winnow-E4B contro 0,738 dichiarata per Jev, 113 ms per cinque domande su una
  RTX 5090, 516 ms su CPU;
- la compatibilità con l'SDK TypeSafe è una dichiarazione del progetto [R]; il rischio di abbandono
  o di divergenza dal formato di TypeSafe è concreto. La licenza di Winnow-E4B non è verificata.

Di verificato sui modelli c'è questo: Laya è Apache-2.0 con 421 M di parametri; Clef-Flash è
Apache-2.0 con 9,4 G di parametri su base Qwen3.5-9B [V].

**Dimostrazioni di ricerca, non strumenti.** NaVILA, NaVid/Uni-NaVid, ViNT/NoMaD e LeLaN. I motivi
sono nella tabella dei candidati: repository fermi (ViNT/NoMaD e LeLaN da settembre 2024, su ROS 1),
solo codice di valutazione offline (Uni-NaVid), checkpoint senza licenza (NaVILA). C'è poi un
motivo che vale per tutti: questi modelli emettono un comando di velocità e presuppongono una
locomozione robusta che lo esegua. Hexy oggi non ha feedback dai servo né un nodo che trasformi
`gait/state` in angoli [V contesto]: mancano due strati sotto (vedi
[04-locomozione.md](04-locomozione.md)). OpenVLA e SmolVLA riguardano la manipolazione; Gemini
Robotics On-Device 2 non è disponibile.

**Agenti LLM.** ROSA e rai sono strumenti reali, ma agentici: tool calling a più passi, latenza di
secondi [S]. Hanno senso come interfaccia in linguaggio naturale per l'operatore, nella dashboard,
fuori dal percorso di sicurezza.

### E3. Stato da passare al decisore e insieme di azioni

Quanto segue è design, non codice di prodotto.

**Principi.** Lo stato è piccolo, già digerito e versionato: etichette calcolate in codice, non
numeri grezzi da confrontare. Le azioni sono una lista chiusa di dieci voci, ognuna con parametri
limitati, precondizioni verificate dal BT e timeout. Il decisore esterno non riceve la lista
completa: riceve solo le azioni che il BT considera **ammissibili in questo istante**, quindi non
può scegliere un'azione vietata nemmeno sbagliando. Il suo risultato arriva sulla blackboard del BT
(la memoria condivisa tra i nodi dell'albero) come suggerimento.

**Chi fa cosa.**

```
sensori, SLAM, Nav2, batteria, rete
        │
        ▼
 mission_state_node  ── MissionState (2 Hz, tipizzato, con seq e stamp) ──┐
        │                                                                │
        ▼                                                                ▼
 mission_bt (BehaviorTree.CPP, 10 Hz)                          decision_advisor_node
   1. guardie di sicurezza (sempre, locali)                      backend selezionabile:
   2. calcola le azioni ammissibili                               - rules   (locale, default)
   3. chiede un suggerimento  ── Advise.srv (deadline) ─────────▶ - local   (/v1/systemone su GPU)
   4. valida il suggerimento  ◀── Advice (azione, p, seq) ──────  - cloud   (Jev)
   5. esegue l'azione scelta (Nav2, andature, scala)
        │
        ▼
 joint_command, attraverso MotionGate e MotionHold già esistenti
```

Il nodo consigliere non pubblica su `joint_command`, non chiama Nav2, non arma il robot: produce
solo un `Advice`. `MotionGate` resta l'unico punto di armamento; nessuna azione del decisore
equivale a `start`.

**Schema dello stato (JSON Schema, versione 1).** Usa solo i costrutti che llama.cpp converte
davvero in grammatica (`enum`, interi con limiti, oggetti chiusi), così vale per tutti i backend.

```json
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "$id": "hexy/mission_state/1",
  "type": "object",
  "additionalProperties": false,
  "required": ["schema", "seq", "stamp_ms", "pose", "battery", "map", "frontiers",
               "stairs", "health", "network", "last_action", "mission"],
  "properties": {
    "schema": { "const": 1 },
    "seq": { "type": "integer", "minimum": 0 },
    "stamp_ms": { "type": "integer", "minimum": 0 },
    "pose": {
      "type": "object", "additionalProperties": false,
      "required": ["frame", "x_cm", "y_cm", "yaw_deg", "floor", "localisation"],
      "properties": {
        "frame": { "const": "map" },
        "x_cm": { "type": "integer" }, "y_cm": { "type": "integer" },
        "yaw_deg": { "type": "integer", "minimum": -180, "maximum": 180 },
        "floor": { "type": "integer" },
        "localisation": { "enum": ["good", "degraded", "lost"] }
      }
    },
    "battery": {
      "type": "object", "additionalProperties": false,
      "required": ["level", "percent", "minutes_left", "enough_to_return"],
      "properties": {
        "level": { "enum": ["ok", "low", "critical", "unknown"] },
        "percent": { "type": "integer", "minimum": 0, "maximum": 100 },
        "minutes_left": { "type": "integer", "minimum": 0 },
        "enough_to_return": { "enum": ["yes", "no", "unknown"] }
      }
    },
    "map": {
      "type": "object", "additionalProperties": false,
      "required": ["status", "explored_percent", "age_s"],
      "properties": {
        "status": { "enum": ["none", "building", "usable", "stale"] },
        "explored_percent": { "type": "integer", "minimum": 0, "maximum": 100 },
        "age_s": { "type": "integer", "minimum": 0 }
      }
    },
    "frontiers": {
      "type": "array", "maxItems": 5,
      "items": {
        "type": "object", "additionalProperties": false,
        "required": ["id", "distance_cm", "size", "reachable", "terrain"],
        "properties": {
          "id": { "type": "integer", "minimum": 0 },
          "distance_cm": { "type": "integer", "minimum": 0 },
          "size": { "enum": ["small", "medium", "large"] },
          "reachable": { "enum": ["yes", "no", "unknown"] },
          "terrain": { "enum": ["flat", "rough", "stairs", "unknown"] }
        }
      }
    },
    "stairs": {
      "type": "array", "maxItems": 3,
      "items": {
        "type": "object", "additionalProperties": false,
        "required": ["id", "direction", "steps", "riser_mm", "tread_mm", "width_mm",
                     "detection", "within_limits", "distance_cm"],
        "properties": {
          "id": { "type": "integer", "minimum": 0 },
          "direction": { "enum": ["up", "down"] },
          "steps": { "type": "integer", "minimum": 1 },
          "riser_mm": { "type": "integer", "minimum": 0 },
          "tread_mm": { "type": "integer", "minimum": 0 },
          "width_mm": { "type": "integer", "minimum": 0 },
          "detection": { "enum": ["tentative", "confirmed"] },
          "within_limits": { "enum": ["yes", "no", "unknown"] },
          "distance_cm": { "type": "integer", "minimum": 0 }
        }
      }
    },
    "health": {
      "type": "object", "additionalProperties": false,
      "required": ["camera", "depth", "imu", "servo_node", "slam", "cpu_temp"],
      "properties": {
        "camera": { "enum": ["ok", "degraded", "down"] },
        "depth": { "enum": ["ok", "degraded", "down"] },
        "imu": { "enum": ["ok", "degraded", "down"] },
        "servo_node": { "enum": ["ok", "degraded", "down"] },
        "slam": { "enum": ["ok", "degraded", "down"] },
        "cpu_temp": { "enum": ["ok", "hot", "throttled"] }
      }
    },
    "network": {
      "type": "object", "additionalProperties": false,
      "required": ["link", "rtt_ms", "gpu_host"],
      "properties": {
        "link": { "enum": ["ok", "degraded", "down"] },
        "rtt_ms": { "type": "integer", "minimum": 0 },
        "gpu_host": { "enum": ["ok", "slow", "down"] }
      }
    },
    "last_action": {
      "type": "object", "additionalProperties": false,
      "required": ["name", "outcome", "error", "duration_s", "repeats"],
      "properties": {
        "name": { "enum": ["hold", "sit", "explore", "go_to", "approach_stairs", "climb_stairs",
                           "descend_stairs", "return_home", "rotate_scan", "recover", "none"] },
        "outcome": { "enum": ["succeeded", "failed", "aborted", "timed_out", "running", "none"] },
        "error": { "enum": ["none", "no_path", "stuck", "slip", "localisation_lost",
                            "precondition", "timeout", "sensor", "network", "other"] },
        "duration_s": { "type": "integer", "minimum": 0 },
        "repeats": { "type": "integer", "minimum": 0 }
      }
    },
    "mission": {
      "type": "object", "additionalProperties": false,
      "required": ["goal", "elapsed_s"],
      "properties": {
        "goal": { "enum": ["idle", "explore_floor", "reach_pose", "reach_floor", "return_home"] },
        "elapsed_s": { "type": "integer", "minimum": 0 }
      }
    }
  }
}
```

Scelte di progetto dietro lo schema:

- Interi in centimetri, millimetri e gradi: evitano i limiti di llama.cpp sui `number` e la
  debolezza dei modelli sui decimali.
- `within_limits` e `enough_to_return` sono calcolati in codice: alzata e pedata contro i limiti del
  robot, batteria contro la distanza da casa.
- `seq` e `stamp_ms` permettono di scartare un consiglio riferito a uno stato vecchio.
- Dimensione attesa: 600-900 token [S].
- `health.imu` è un campo dedicato perché l'IMU della D455 sul Pi è inaffidabile [V contesto]: con
  `imu` diverso da `ok` le azioni su scala non sono ammissibili.
- I nomi usano l'inglese britannico (`localisation`), come il resto del repository.

**Insieme delle azioni.**

| Azione | Parametri | Precondizioni verificate dal BT (tutte locali) | Timeout | Reversibile |
| --- | --- | --- | --- | --- |
| `hold` | nessuno | nessuna: sempre ammissibile | nessuno | sì |
| `sit` | nessuno | robot fermo, non su scala | 10 s | sì |
| `rotate_scan` | `angle_deg` ∈ {90, 180, 360} | `servo_node` ok, non su scala | 30 s | sì |
| `explore` | `frontier_id` tra quelli nello stato | mappa `building` o `usable`; localizzazione non `lost`; frontiera `reachable` ≠ `no`; batteria non `critical`; camera e depth ok | 120 s per frontiera | sì |
| `go_to` | `x_cm`, `y_cm` dentro i limiti della mappa, oppure `waypoint_id` | mappa `usable`; localizzazione `good`; piano valido da Nav2 | proporzionale alla lunghezza del percorso, massimo 300 s | sì |
| `approach_stairs` | `stairs_id` | scala `confirmed`; localizzazione `good`; batteria `ok` | 60 s | sì |
| `climb_stairs` | `stairs_id` | robot allineato (uscita di `approach_stairs` riuscita); `within_limits` = `yes`; `direction` = `up`; IMU, depth, servo ok; batteria `ok` e sufficiente per salire **e** ridiscendere; nessun altro tentativo fallito sulla stessa scala | per gradino × `steps`, più margine | **no** a metà rampa |
| `descend_stairs` | `stairs_id` | come sopra con `direction` = `down` | come sopra | **no** |
| `return_home` | nessuno | mappa `usable`; casa nota | 300 s | sì |
| `recover` | `strategy` ∈ {`back_up`, `re_localise`, `clear_costmap`} | ultima azione `failed` o `timed_out`; `repeats` < 3 | 30 s | sì |

In ROS 2 ogni azione eseguibile è un action server: `nav2_msgs/action/NavigateToPose` per `go_to` e
`return_home`, azioni nuove in `hexapod_msgs` per scala e scansione. `hexapod_msgs` oggi ha sei
messaggi a campi primitivi e nessuna azione [V `CLAUDE.md`]: andranno aggiunti `action/` e `srv/`, e
ogni consumatore va ricompilato.

**Interfacce proposte.** Un messaggio `MissionState` pubblicato a 2 Hz su `mission/state` e un
servizio `Advise` su `mission/advise`.

| Interfaccia | Campo | Tipo | Significato |
| --- | --- | --- | --- |
| `MissionState` | `seq` | `uint32` | numero d'ordine dello stato |
| `MissionState` | `stamp` | `builtin_interfaces/Time` | istante dello stato |
| `MissionState` | `json` | `string` | documento conforme a `hexy/mission_state/1`, validato alla sorgente |
| `MissionState` | `admissible` | `string[]` | azioni ammissibili ora; `hold` sempre presente |
| `Advise`, richiesta | `state_seq` | `uint32` | stato a cui la richiesta si riferisce |
| `Advise`, richiesta | `deadline_ms` | `uint16` | oltre questa scadenza la risposta viene scartata |
| `Advise`, risposta | `action` | `string` | una delle voci di `admissible` |
| `Advise`, risposta | `params_json` | `string` | parametri conformi allo schema dell'azione |
| `Advise`, risposta | `probability` | `float32` | 0..1; 0 se il backend non la fornisce |
| `Advise`, risposta | `probabilities` | `float32[]` | probabilità per opzione |
| `Advise`, risposta | `backend` | `string` | `rules`, `local:<modello>` oppure `cloud:jev-1.16.0` |
| `Advise`, risposta | `state_seq` | `uint32` | eco: deve coincidere con la richiesta |
| `Advise`, risposta | `latency_ms` | `uint16` | latenza misurata dal consigliere |
| `Advise`, risposta | `status` | `uint8` | 0 ok, 1 timeout, 2 backend_down, 3 invalid_output, 4 low_confidence |

Il JSON viaggia come stringa perché deve arrivare identico al backend HTTP; la tipizzazione forte
resta nello schema e nei controlli del nodo che lo produce. L'alternativa è modellare lo stato con
sotto-messaggi ROS tipizzati e serializzare a JSON solo nel consigliere: più pulito per la
dashboard, più lavoro. La scelta è da confermare con l'area G.

**Traduzione in domande** per un backend `/v1/systemone`. Tre domande in una richiesta, valutate in
parallelo:

- `next_action`: `choice` tra le sole azioni ammissibili, con `hold` per prima, così il bias verso
  la prima opzione [V] spinge verso l'azione sicura;
- `frontier`: `choice` tra gli `id` delle frontiere raggiungibili, chiesta solo se `explore` è
  ammissibile;
- `stairs_plausible`: `noul`, "la scala descritta è plausibile e percorribile"; con immagini solo se
  il proprietario accetta la modalità sperimentale.

Per un LLM generalista le stesse tre voci diventano un oggetto JSON con tre `enum`.

**Struttura dell'albero.** Le note contengono un abbozzo in XML; qui ne resta l'ordine dei rami,
dal più prioritario:

1. Guardia di sicurezza, rivalutata a ogni tick e capace di interrompere tutto il resto: se la
   sicurezza non è a posto (gate disarmato, nodo servo giù, CPU in throttling) si va in `hold`.
2. Guardia di batteria: se è critica, `sit`.
3. Scelta ed esecuzione: calcolo delle azioni ammissibili; richiesta del consiglio con scadenza di
   400 ms e validità di 2 s; validazione con probabilità minima 0,7; se uno di questi passi
   fallisce, scelta a regole; permanenza minima di 5 s sulla missione scelta; esecuzione del
   sottoalbero dell'azione.

La richiesta del consiglio è un nodo asincrono (`StatefulActionNode`): risponde RUNNING mentre
aspetta, non blocca il tick e fallisce alla scadenza. La scelta a regole è lo stesso decisore
deterministico del backend `rules`: se il consigliere manca, l'albero prende la stessa strada senza
passare dalla rete.

### E4. Fallback locale quando l'API non risponde

**Principio.** L'ultima parola è sempre del behavior tree locale, che gira a bordo e non dipende
dalla rete. Il consigliere è trattato come un sensore inaffidabile: ha una scadenza, un tempo di
validità, un controllo di plausibilità e un interruttore automatico. Le soglie numeriche sono punti
di partenza [S], da tarare sul registro delle decisioni.

**Le regole.**

1. **Scadenza per richiesta**: 400 ms a 2 Hz, 800 ms a 1 Hz. Oltre, la risposta è scartata, lo
   `status` è timeout e si usa la scelta a regole. Nessun retry automatico dentro la scadenza.
2. **Validità del consiglio (TTL)**: 2 s, e `state_seq` coincidente. Un consiglio tardivo o riferito
   a uno stato superato non viene mai applicato.
3. **Lista bianca**: il consiglio deve essere una delle azioni in `admissible`, con parametri che
   passano lo schema dell'azione (identificativi esistenti nello stato, coordinate dentro la mappa).
   Qualunque altra cosa è `invalid_output` e viene registrata.
4. **Precondizioni ricontrollate all'esecuzione**: `admissible` è calcolato prima della richiesta;
   il sottoalbero dell'azione ricontrolla le proprie precondizioni al primo tick e a ogni tick
   mentre gira.
5. **Soglie di confidenza proporzionate al rischio**. La documentazione di Jev suggerisce 0,7 come
   punto di partenza e soglie legate al rischio dell'azione [V]. Azioni reversibili: probabilità
   ≥ 0,7. `climb_stairs` e `descend_stairs`: probabilità ≥ 0,9, accordo con la regola locale e
   stessa scelta in tre decisioni consecutive; in una prima fase anche conferma umana dalla
   dashboard o dal joypad. Un LLM generalista non dà probabilità calibrate: con quel backend le
   azioni non reversibili seguono solo la regola locale.
6. **Il consigliere può solo restringere, mai allargare**: sceglie tra azioni ammissibili e può
   proporre `hold`; non può rendere ammissibile ciò che il BT esclude, non può armare, non può
   cambiare limiti di velocità o parametri di sicurezza.
7. **Isteresi**: permanenza minima di 5 s su una missione, salvo guardie di sicurezza. Impedisce a
   un decisore instabile di far oscillare il robot tra due obiettivi.
8. **Interruttore automatico (circuit breaker)**: 3 fallimenti consecutivi, o più del 30 % di
   timeout in 30 s, escludono il backend per 30 s; poi una richiesta di prova. Lo stato
   dell'interruttore va in telemetria.
9. **Perdita di rete** (`network.link` = `down` per più di 2 s):
   - azione reversibile in corso: prosegue fino al proprio timeout solo se tutto ciò che le serve
     gira a bordo; altrimenti `hold`;
   - `climb_stairs` o `descend_stairs` in corso: completare il gradino corrente fino a un appoggio
     stabile, poi `hold`. Non si inizia una rampa se la percezione necessaria sta sulla GPU remota e
     il collegamento è `degraded`;
   - dopo 30 s senza rete: `return_home` se localizzazione e pianificazione sono a bordo, altrimenti
     `sit`.
10. **Arresto**: `playstation`, `~/stop`, lo scadere di `stream_timeout_ms` e un nodo servo non
    pronto chiudono già `MotionGate` [V `CLAUDE.md`]. Lo strato decisionale non aggiunge e non
    scavalca nulla: sta a monte del gate.
11. **Registro delle decisioni**: ogni `Advice` (stato, opzioni, scelta, probabilità, backend,
    latenza, esito della validazione) in un rosbag. È il set di dati per misurare l'accuratezza dei
    backend e poi per calibrarli.
12. **Modalità ombra**: prima di dare peso a un backend appreso lo si fa girare senza effetto,
    confrontando le sue scelte con quelle della regola locale per alcune ore di funzionamento.

A queste si aggiunge una regola sui dati mancanti: `battery.level` = `unknown` va trattato come
`low` per le azioni non reversibili.

## Raccomandazione

**Esecutore e garante**: BehaviorTree.CPP 4.11, dal pacchetto ROS `behaviortree_cpp` di Jazzy, in un
nuovo pacchetto C++20 (per esempio `hexapod_mission`) che riusa i nodi di `nav2_behavior_tree`.
**Decisore di default**: regole deterministiche locali. **Consigliere appreso**: opzionale, dietro
il servizio `mission/advise`, con backend intercambiabili. È la scelta 9 delle decisioni
trasversali.

Percorso incrementale:

1. BT con le sole regole locali e le guardie di sicurezza, nessun modello. Basta per esplorare,
   andare a un punto, tornare a casa.
2. Registro delle decisioni e modalità ombra.
3. Backend `local`: un decision model a pesi aperti servito da Ollaya o sys1 sulla GPU remota con il
   wire format `/v1/systemone`, cominciando da Laya (Apache-2.0, 421 M di parametri). Se
   quell'ecosistema non convince, un LLM di classe 2-4B dietro llama.cpp o Ollama con JSON Schema.
4. Backend `cloud`, Jev con versione fissata `jev-1.16.0`: solo se il proprietario accetta servizi
   cloud a pagamento, e solo per stato testuale senza immagini. Stesso client, altro URL.

Per casi, secondo i dati che il proprietario non ha ancora fornito:

- *Cloud a pagamento*: se accettato, il passo 4 è disponibile; se no, ci si ferma al 3 senza perdere
  nulla.
- *GPU remota* [S]: con 8 GB di VRAM o meno restano Laya e modelli di classe 2-4B; con 12-16 GB un
  modello di classe 9B quantizzato; con 24 GB o più Clef-Flash in fp16 e i VLM di classe 8B. Cambia
  il modello caricato, non la raccomandazione.
- *Computer di bordo*: irrilevante per l'esecutore; su x86 diventa più plausibile far girare Laya a
  bordo [S].

**Alternativa di riserva.** Per l'esecutore, se il behavior tree risultasse eccessivo nelle prime
fasi: YASMIN 6.1 (FSM, Apache-2.0, C++/Python, in Jazzy, release del 22/12/2026), con la stessa
interfaccia `mission/advise`. Per il consigliere la riserva è nessun consigliere: il robot deve
funzionare completamente con le regole locali.

**Da non fare.** Affidare la scelta della missione a un VLM/VLA di navigazione, o a un agente LLM a
tool calling (ROSA, rai) dentro il ciclo di controllo.

**Cosa questa area chiede alle altre.** Il BT, il decisore a regole, le guardie e almeno `hold` e
`sit` girano a bordo. La percezione produce per ogni scala `riser_mm`, `tread_mm`, `width_mm`,
`steps`, direzione e uno stato `tentative`/`confirmed`, più la salute di camera, depth e IMU. La
navigazione espone al massimo cinque frontiere con raggiungibilità e tipo di terreno, lo stato della
mappa e la qualità della localizzazione, e offre le proprie azioni come action server con esito
tipizzato. La locomozione ([04-locomozione.md](04-locomozione.md)) espone `climb_stairs` e
`descend_stairs` come azioni interrompibili al gradino e dichiara alzata massima e pedata minima
come parametri leggibili dal BT. La dashboard mostra `mission/state`, gli `Advice` e lo stato del
circuit breaker.

## Rischi e incognite

### Conflitti con le decisioni trasversali

- **Perdita di rete e computer di bordo.** La regola 9 promette `return_home` senza rete solo se
  localizzazione e pianificazione sono a bordo. La decisione trasversale 3 dice che il Pi 4 non
  regge SLAM e mappa di elevazione insieme. Finché il computer di bordo è il Pi 4, e se SLAM e Nav2
  vanno sulla GPU remota, alla perdita di rete restano a bordo solo `hold` e `sit`.
- **Kilted.** Le note dichiarano che un passaggio a Kilted non rompe questa area. Le decisioni
  trasversali dichiarano Kilted EOL e indicano Lyrical come prossima tappa. Le note non hanno
  verificato la presenza di `behaviortree_cpp`, Nav2 e YASMIN per Lyrical: va controllato su
  rosdistro prima della build di prova.
- **`sit` e scale.** La decisione 5 vieta di togliere il PWM sulle scale. Lo schema è coerente
  (`sit` non è ammissibile su scala), ma la regola 9 chiude con "altrimenti `sit`": su una rampa
  quell'esito va letto come `hold`.

### Incoerenze nelle note

- La sintesi parla di tre ipotesi confermate e una falsa; la tabella ne verifica cinque, quattro
  confermate e una falsa. Questo documento segue la tabella.
- La stima di costo usa 1.500-2.500 token per richiesta, la dimensione attesa dello stato è
  600-900 token. Le note non spiegano la differenza (istruzioni e domande, presumibilmente). Con
  600-900 token il costo scenderebbe a circa 0,09-0,27 USD per ora [S, calcolo di questo documento
  sullo stesso prezzo].
- La cifra "516 ms su CPU" di Ollaya compare solo nell'elenco delle cose non verificate, senza dire
  a quale modello si riferisce.
- La fonte "Model jaggedness" è descritta come "nove limiti noti"; le note ne riportano sei.

### Rischi

- **Dati che lo schema presuppone e che oggi non esistono**: rilevamento delle scale con alzata e
  pedata, stima della batteria, frontiere. Con servo senza feedback, `slip` e `stuck` si deducono
  solo da odometria visiva e IMU, i sensori meno affidabili su questo Pi.
- **"Posa stabile" su una scala** senza feedback dei servo e con IMU inaffidabile non è garantita
  dal software: è un rischio fisico che nessuno strato decisionale elimina.
- **Scale fuori portata.** Secondo le decisioni trasversali, con gli HXT12K una scala domestica è
  quasi certamente fuori portata: `climb_stairs` può restare non ammissibile a lungo. Lo strato
  decisionale lo gestisce da sé, tramite `within_limits`.
- **Jev**: prodotto di tre mesi, tre versioni in tre mesi, formato delle immagini che "may change
  between releases" [V]; immagini non pronte per la produzione [V], proprio il caso più interessante
  per un robot. Il finanziamento dichiarato (Series A da 870 milioni di USD, blog del 09/10/2026) è
  una dichiarazione dell'azienda [R].
- **Decision model aperti**: abbandono o divergenza dal formato di TypeSafe.
- **Campo `json` come stringa**: rinuncia al controllo di tipo di ROS. Serve un test che validi ogni
  messaggio prodotto contro lo schema; gira su un portatile, senza hardware.
- **Groot2**: proprietario, versione ARM64 indietro di una release. Si usa su un portatile x86
  collegato via ZeroMQ al publisher del BT [S], non sul Pi.

### Incognite e come verificarle

I comandi esatti dei benchmark proposti sono nelle note; nessuno è stato eseguito.

| Incognita | Come verificarla |
| --- | --- |
| Latenza reale p50/p95/p99 di Jev dall'Italia, via Wi-Fi | Richiede un account. Prima, senza account: tempo di connessione TCP e TLS verso `api.typesafe.ai`, 20 ripetizioni. |
| Limiti di rate del piano self-serve di Jev | Console, dopo la creazione dell'account. |
| Periodo di conservazione degli input e regione effettiva di elaborazione dall'Europa | Chiedere al fornitore; leggere https://trust.typesafe.ai . |
| Latenza e perdita del Wi-Fi tra Pi e host GPU | `ping` (200 pacchetti) e `iperf3` (30 s); contano p95, p99 e perdite, non la media. |
| Accuratezza e calibrazione dei backend sulle decisioni di Hexy | 200-500 stati reali etichettati a mano, stesso set per tutti; accordo con l'etichetta, matrice di confusione sulle azioni non reversibili, ECE dove il backend dà probabilità. |
| Latenza di un decision model locale sulla GPU remota | 100 richieste a `/v1/systemone` servito da Ollaya; p50, p95, p99. Porta di default non verificata. |
| Laya gira a bordo entro 500 ms? | Stesso ciclo su CPU; criterio p95 < 500 ms per tre domande. Se passa, il consigliere può vivere a bordo e la regola 9 si semplifica. |
| Un LLM con JSON Schema produce output sempre valido? | `llama-server` sulla GPU remota; tempo totale e quota di risposte che superano la validazione C++. |
| Il BT a 10 Hz regge sul Pi insieme al resto | Albero con backend `rules`, `with_servos:=false`, 10 minuti; CPU e memoria con `pidstat`. |
| Quante volte il consigliere contraddice la regola locale, e chi ha ragione | Modalità ombra e revisione manuale del registro. |
| Licenza di Winnow-E4B e dei pesi NaVILA; licenza di py_trees | Model card su Hugging Face; file di licenza del repository. |
| Uso commerciale di Groot2 gratuito | FAQ su https://www.behaviortree.dev/groot/ o richiesta al venditore. |
| BehaviorTree.ROS2 compila su Jazzy | Compilarlo prima di dipenderne; in alternativa i wrapper di Nav2. |

### Dati che servono dal proprietario

- **Cloud a pagamento accettato?** Decide solo se Jev entra tra i backend del consigliere.
- **Modello della GPU remota**: decide quale modello locale si può caricare.
- **Tipo di Wi-Fi**: decide la coda di latenza reale, verso l'host GPU come verso Jev.
- **Altezza massima del passo e alzata e pedata dei gradini di casa**: decidono `within_limits`;
  senza, `climb_stairs` non è mai ammissibile.
- **Batteria**: senza misura di tensione o corrente, `battery.level` resta `unknown`.
- **Uso commerciale futuro**: rende rilevanti DPA, conservazione dei dati e assenza di regione UE.
- **Immagini della casa verso un servizio esterno**: sì o no.

### Domande del brief rimaste irrisolte

- E1, latenza: se Jev rispetta davvero 1-2 Hz dall'Italia non è misurato. Servirebbe un account,
  vietato in fase di ricerca.
- E1, limiti di utilizzo: nessun numero pubblico.
- E2: accuratezza e latenza dei decision model aperti hanno solo cifre autodichiarate.
- E3: stato come JSON in stringa o come messaggi tipizzati, da decidere con l'area G.

## Fonti

| URL | Consultata | Tipo | Cosa ne è stato ricavato |
| --- | --- | --- | --- |
| https://docs.typesafe.ai/ | 25/12/2026 | documentazione ufficiale | Cos'è Jev, tipi di domanda |
| https://docs.typesafe.ai/introduction/quickstart.md | 25/12/2026 | documentazione ufficiale | Endpoint, autenticazione, SDK e versioni minime |
| https://api.typesafe.ai/openapi.json | 25/12/2026 | specifica ufficiale | Campi di richiesta e risposta, nessun timeout, formato immagini, header |
| https://docs.typesafe.ai/models.md | 25/12/2026 | documentazione ufficiale | Versioni, alias, contesto, limiti di utilizzo non numerici, ciclo di vita |
| https://docs.typesafe.ai/images.md | 25/12/2026 | documentazione ufficiale | Immagini accettate ma non pronte per la produzione, limiti |
| https://docs.typesafe.ai/api/errors.md | 25/12/2026 | documentazione ufficiale | Regole di richiesta, codici 429 e 529, backoff |
| https://docs.typesafe.ai/api/regional-endpoints.md | 25/12/2026 | documentazione ufficiale | Solo endpoint automatico e USA; nessuna regione UE |
| https://docs.typesafe.ai/model-jaggedness.md | 25/12/2026 | documentazione ufficiale | Limiti noti: numeri, indirezione, ordine delle opzioni, contenuto avversario |
| https://docs.typesafe.ai/concepts/how-to-build-with-system-one.md | 25/12/2026 | documentazione ufficiale | "Code owns the control flow", soglia 0,7, circa 100 ms |
| https://typesafe.ai/pricing | 25/12/2026 | sito del produttore | Prezzi, promozione, piano Custom |
| https://typesafe.ai/blog/introducing-system-one-models-and-jev | 25/12/2026 | blog del produttore | Data di lancio, fondatore, latenza 70-500 ms, condizioni delle prove, costo del demo |
| https://typesafe.ai/blog/series-ai | 25/12/2026 | blog del produttore | Finanziamento dichiarato |
| https://typesafe.ai/legal/mca | 25/12/2026 | contratto | Nessuna clausola safety-critical, responsabilità 100 USD, beta senza garanzia |
| https://typesafe.ai/legal/acceptable-use-policy | 25/12/2026 | policy | Nessuna menzione di robotica; solo armi |
| https://typesafe.ai/legal/terms | 25/12/2026 | termini del sito | Delaware; riguarda il sito, non l'API |
| https://typesafe.ai/legal/privacy-policy | 25/12/2026 | policy | Hosting USA, SCC, rappresentante UE, niente training, nessuna conservazione dichiarata |
| https://typesafe.ai/legal/data-processing | 25/12/2026 | DPA | Ambito, SCC, rinvio ai subprocessor |
| https://github.com/typesafe-ai | 25/12/2026 | repository | SDK Python e JS, licenza MIT, date di push |
| https://github.com/BehaviorTree/BehaviorTree.CPP | 25/12/2026 | repository | MIT, 4.11.0 e 4.11.2, C++17, vcpkg |
| https://www.behaviortree.dev/groot/ | 25/12/2026 | sito del produttore | Groot2 1.10.0, gratuito contro PRO, limite di 20 nodi, piattaforme |
| https://github.com/ros-navigation/navigation2 | 25/12/2026 | repository (branch `jazzy`) | Licenze per pacchetto, dipendenza da `behaviortree_cpp`, nodi e alberi disponibili |
| https://github.com/BehaviorTree/BehaviorTree.ROS2 | 25/12/2026 | repository | Solo branch `humble`, ultimo push 11/2025 |
| https://raw.githubusercontent.com/ros/rosdistro/master/jazzy/distribution.yaml | 25/12/2026 | indice ufficiale ROS | Versioni rilasciate di BT.CPP, Nav2, SMACC2, YASMIN, FlexBE, PlanSys2, py_trees |
| https://github.com/robosoft-ai/SMACC2 | 25/12/2026 | repository | Apache-2.0, 3.1.0, attivo a 11/2026 |
| https://github.com/uleroboticsgroup/yasmin | 25/12/2026 | repository | Apache-2.0, 6.1.5, C++/Python, editor |
| https://github.com/FlexBE/flexbe_behavior_engine | 25/12/2026 | repository | BSD-3-Clause, ultimo commit 05/2026 |
| https://github.com/PlanSys2/ros2_planning_system | 25/12/2026 | repository | Apache-2.0, 4.0.0 |
| https://github.com/ggml-org/llama.cpp | 25/12/2026 | repository (`grammars/README.md`) | Da JSON Schema a GBNF, e i limiti |
| https://docs.ollama.com/capabilities/structured-outputs | 25/12/2026 | documentazione ufficiale | Campo `format`, raccomandazioni, visione, niente cloud |
| https://docs.vllm.ai/en/latest/features/structured_outputs.html | 25/12/2026 | documentazione ufficiale | `structured_outputs`, rimozioni |
| https://github.com/dottxt-ai/outlines | 25/12/2026 | repository | Apache-2.0, 1.3.3 |
| https://github.com/mgonzs13/llama_ros | 25/12/2026 | repository | MIT, 6.2.7, distro supportate, GBNF |
| https://github.com/ollaya-dev/ollaya | 25/12/2026 | repository | Server compatibile `/v1/systemone`, elenco dei modelli, cifre autodichiarate |
| https://github.com/alvarobartt/sys1 | 25/12/2026 | repository | Server Rust compatibile |
| https://huggingface.co/convaiinnovations/laya | 25/12/2026 | model hub | Apache-2.0, 421 M di parametri, modello base |
| https://huggingface.co/Cloudflare/clef-flash | 25/12/2026 | model hub | Apache-2.0, 9,4 G di parametri, modello base |
| https://github.com/AnjieCheng/NaVILA | 25/12/2026 | repository | Apache-2.0 per il codice, nessuna integrazione ROS 2 |
| https://huggingface.co/a8cheng/navila-llama3-8b-8f | 25/12/2026 | model hub | Base Llama 3 8B, checkpoint senza tag di licenza |
| https://github.com/jzhzhang/Uni-NaVid | 25/12/2026 | repository | MIT, Vicuna-7B, 5 Hz su A100, solo valutazione offline |
| https://github.com/robodhruv/visualnav-transformer | 25/12/2026 | repository | MIT, ROS 1 Noetic, fermo a 09/2024 |
| https://github.com/NHirose/learning-language-navigation | 25/12/2026 | repository | MIT, ROS 1, Jetson Orin AGX, fermo a 09/2024 |
| https://github.com/openvla/openvla | 25/12/2026 | repository | Manipolazione, fermo a 03/2025 |
| https://github.com/huggingface/lerobot | 25/12/2026 | repository | LeRobot v0.7.1, Apache-2.0 |
| https://huggingface.co/lerobot/smolvla_base | 25/12/2026 | model hub | 450 M di parametri |
| https://deepmind.google/models/model-cards/gemini-robotics-on-device-2/ | 25/12/2026 | model card ufficiale | Solo trusted tester, manipolazione, piattaforme mobili fuori ambito |
| https://github.com/nasa-jpl/rosa | 25/12/2026 | repository | Apache-2.0, v1.0.11, assistente per l'operatore |
| https://github.com/RobotecAI/rai | 25/12/2026 | repository | Apache-2.0, 2.12.4, Jazzy, tool Nav2 |
