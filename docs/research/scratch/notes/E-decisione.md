# Area E — Strato decisionale (note di ricerca)

Data di consultazione di tutte le fonti: **25 dicembre 2026**. Marcatura: **[V]** verificato sulla fonte
primaria, **[R]** riportato da terzi o dichiarato dal produttore senza riscontro indipendente,
**[S]** stima mia.

Termini in una riga, per chi non viene dalla robotica:

- **Behavior tree (BT)**: albero di nodi valutato ("tick") a frequenza fissa; ogni nodo risponde
  SUCCESS, FAILURE o RUNNING. È l'equivalente robotico di un grafo di stati con priorità e fallback
  espliciti: simile a una state machine, ma componibile come un node graph.
- **Nav2**: lo stack di navigazione standard di ROS 2. Il suo orchestratore interno *è* un behavior
  tree (BehaviorTree.CPP).
- **Decisore**: il componente che sceglie *quale missione* eseguire (1-2 Hz). Non comanda giunti.
- **Output vincolato (constrained decoding)**: il campionatore del modello può emettere solo token
  che rispettano una grammatica/JSON Schema; l'output è sempre sintatticamente valido, non per
  questo corretto.

---

## Sintesi in testa

1. **Jev esiste ed è un prodotto reale**, lanciato il 15/09/2026, solo API ospitata, proprietario.
   Tre delle ipotesi preliminari sono confermate (endpoint, hosted-only di fatto, latenza dichiarata
   70-500 ms); **una è falsa**: accetta anche immagini, ma in modalità dichiarata non pronta per la
   produzione.
2. **Jev non deve essere né l'esecutore né il garante della sicurezza**, in nessuno dei due casi
   (cloud a pagamento accettato o no). Può essere al massimo un *consigliere* opzionale.
3. **Scoperta non prevista dall'incarico**: da settembre 2026 esiste un ecosistema di "decision
   model" a pesi aperti che parlano lo stesso wire format di Jev (`POST /v1/systemone`) e girano in
   locale. Questo rende la scelta cloud/locale una variabile di configurazione, non di architettura.
4. **Raccomandazione**: BehaviorTree.CPP 4.11 (quello già usato da Nav2 su Jazzy) come esecutore e
   garante; decisore deterministico locale come default; consigliere appreso opzionale e
   sostituibile dietro un'unica interfaccia ROS 2.
5. I VLM/VLA di navigazione (NaVILA, Uni-NaVid, ViNT/NoMaD, LeLaN) sono **dimostrazioni di ricerca**,
   nessuno è uno strumento utilizzabile su questo robot oggi.

---

## E1. Jev di TypeSafe AI

### Conclusione provvisoria

Jev è reale, documentato, economico e veloce sulla carta, ma è un servizio cloud statunitense in
"early access", senza SLA, senza regione europea, con responsabilità limitata a 100 USD e nessuna
clausola pensata per sistemi fisici. Per decisioni di missione a 1-2 Hz è **tecnicamente adatto come
consigliere** (budget di 500-1000 ms per decisione, latenza dichiarata 70-500 ms), **non adatto come
unico decisore**: la latenza dall'Europa non è misurata, la rete del robot è Wi-Fi, e la sua stessa
documentazione sconsiglia di affidargli confronti numerici e ragionamenti a più passi.

- **Se il proprietario accetta servizi cloud a pagamento**: usabile come consigliere opzionale per i
  giudizi "semantici" (quale frontiera esplorare, questa scala è plausibile), sempre dietro il BT
  locale e sempre con un fallback. Costo trascurabile (stima sotto).
- **Se non li accetta**: nessuna perdita. Lo stesso contratto di interfaccia è servito in locale da
  modelli a pesi aperti sulla GPU remota (vedi E2), oppure il consigliere si omette del tutto.

### Verifica delle ipotesi preliminari

| Ipotesi | Esito | Fonte |
| --- | --- | --- |
| Il prodotto esiste | **Confermata** [V]. Annuncio datato 15/09/2026, autore e fondatore Diogo Almeida (ex OpenAI secondo il post stesso [R]); due anni in stealth [R]. | https://typesafe.ai/blog/introducing-system-one-models-and-jev |
| Endpoint `POST https://api.typesafe.ai/v1/systemone` | **Confermata** [V]. Auth `Authorization: Bearer <API_KEY>`. Esiste anche `GET /v1/models`. | https://docs.typesafe.ai/introduction/quickstart.md , https://api.typesafe.ai/openapi.json |
| Solo API ospitata, pesi non rilasciati | **Confermata di fatto** [V per assenza]: nessuna pagina (docs, modelli, blog, pricing) parla di pesi scaricabili o self-hosting; la pagina modelli dice che "the same weights serve every account". Un confronto di terzi lo descrive "Proprietary, hosted" [R]. | https://docs.typesafe.ai/models.md , https://github.com/ollaya-dev/ollaya |
| Latenza 70-500 ms | **Confermata come dichiarazione del produttore** [R]: "70ms–500ms end-to-end" per query "System One shaped"; le prove pubblicate sono state fatte "dai portatili dei fondatori sulla West Coast". La documentazione dice "most calls complete in about 100 ms". **Nessun benchmark indipendente trovato, nessuna misura dall'Europa.** | blog di lancio; https://docs.typesafe.ai/concepts/how-to-build-with-system-one.md |
| Input solo testo/JSON, nessuna visione | **Falsa** [V]. Lo stato può essere "text, JSON, or images"; PNG/JPEG, 280-1568 px per lato, 16 MiB per file. Però: header obbligatorio `TypeSafe-Danger-Zone-Images: true` e la frase "Images and Box questions aren't yet up to our standards to call ready for production". | https://docs.typesafe.ai/images.md |

### Fatti verificati

**Modalità di input e schema di output** [V] (https://docs.typesafe.ai , openapi.json)

- Richiesta: `model`, `state` (stringa, oggetto o array), `questions` (oggetto con almeno una domanda
  con nome), `assets` opzionale per le immagini. **Nessun campo di timeout, deadline, priorità o
  streaming**: il timeout va imposto dal client.
- Quattro tipi di domanda, tutti con risposta tipizzata:
  - `choice` → `choice`, `probabilities`, `confidence`;
  - `score` → `score` (atteso), `probabilities`, `confidence`, legenda;
  - `noul` (sì/no) → probabilità 0-1;
  - `box` (solo immagini, da Jev 1.14) → `top/bottom/left/right` normalizzati, `confidence`.
- Più domande nella stessa richiesta sono valutate in parallelo; "adding questions barely changes the
  response time" [R, dichiarazione].
- Risposta: `model` effettivo, `answers` per nome, `usage.input_tokens/output_tokens`. Nessun campo di
  latenza.
- Limiti: contesto 64k token per richiesta e 32k per domanda (262k con header "Danger Zone");
  corpo massimo 32 MiB; 64 livelli di annidamento; numeri solo finiti. Nessun limite separato sul
  numero di domande. (https://docs.typesafe.ai/models.md , https://docs.typesafe.ai/api/errors.md)
- Errori: 400, 401, 413, 415, 422, **429** (rate limit), **529** (sovraccarico), con indicazione di
  backoff esponenziale. Gli SDK ritentano da soli: **per un robot il retry automatico va
  disattivato o limitato**, altrimenti una risposta arriva dopo la scadenza [S].

**Versioni** [V] (https://docs.typesafe.ai/models.md): `jev-1.13.0`, `jev-1.14.0`, `jev-1.16.0`
(lanciato il 16/12/2026, "LTSafe", vita di 24 mesi fino almeno al 16/12/2028, 12 mesi di preavviso
prima del ritiro). Alias: `jev-latest` → 1.14.0, `jev-preview` → 1.16.0. La pagina avverte che i
valori in uscita possono cambiare tra release: **fissare sempre la versione esatta, mai un alias**.

**Prezzi** [V] (https://typesafe.ai/pricing): 0,042 USD per milione di token in ingresso (42 USD per
miliardo), token in uscita gratuiti, immagini allo stesso prezzo per token. Promozione -50 % su
`jev-1.16.0` fino al 31/12/2026. Endpoint solo-USA a 1,1×. Nessun piano gratuito descritto. Piano
"Custom" (contatto commerciale): limiti più alti, zero data retention, BAA, SSO.

Stima di costo per Hexy [S]: stato di 1.500-2.500 token a 1-2 Hz = 5-18 milioni di token all'ora =
**0,2-0,8 USD per ora di funzionamento**. Coerente con l'ordine di grandezza del demo del
produttore (circa 10 richieste al secondo per circa 7 USD/ora [R]). Con immagini il costo sale; la
guida alla stima dei token per immagine è "coming" [V].

**Limiti di utilizzo** [V]: misurati in token al secondo e richieste al secondo, **per
organizzazione, visibili solo nella console** (richiede un account: non verificato per divieto).
Nessun numero pubblico.

**Europa e dati** [V]

- Endpoint: `api.typesafe.ai` "automatically selects a processing region based on your location and
  current service load" senza garanzia che richieste successive restino nella stessa regione;
  `api.us.typesafe.ai` elabora solo negli USA. **Non esiste un endpoint europeo.**
  (https://docs.typesafe.ai/api/regional-endpoints.md)
- Privacy policy (ultimo aggiornamento 17/12/2026): titolare TypeSafe AI, Inc., San Francisco;
  servizi "primarily hosted in the United States"; trasferimenti su decisioni di adeguatezza o
  Standard Contractual Clauses; rappresentante UE EDPO (Bruxelles) e UK; "We will not include Inputs
  or Outputs in a dataset used to modify the model weights". **Nessun periodo di conservazione
  dichiarato** per input e output senza ZDR. (https://typesafe.ai/legal/privacy-policy)
- DPA: si applica al cliente "if Customer is an entity"; SCC 2021/914 e addendum UK; nessuna menzione
  del Data Privacy Framework; subprocessor su https://trust.typesafe.ai/subprocessors (non letto).
  (https://typesafe.ai/legal/data-processing)
- Conseguenza pratica [S]: uno stato JSON senza dati personali (posa, batteria, frontiere) pone
  pochi problemi. **I fotogrammi della camera di casa sono dati personali** se riprendono persone:
  inviarli a un servizio senza regione UE e senza conservazione dichiarata è una scelta che il
  proprietario deve fare consapevolmente, e diventa un obbligo formale in caso di uso commerciale.

**Termini d'uso** [V]

- Master Customer Agreement (17/12/2026, https://typesafe.ai/legal/mca): nessuna clausola dedicata a
  uso safety-critical, robotica o sistemi fisici. Vieta di "take any action that risks harm to
  others" (3.3(i)) e alcuni usi finali soggetti a controllo export (18.13). "THE SERVICES MAY PRODUCE
  INACCURATE OR ERRONEOUS OUTPUT" e "CUSTOMER IS RESPONSIBLE FOR INDEPENDENTLY EVALUATING THE
  OUTPUT" (10.3). Nessuna garanzia di servizio ininterrotto. Responsabilità limitata al maggiore tra
  12 mesi di importi pagati e **100 USD** (13.2). "NO WARRANTY, INDEMNITY, OR SUPPORT FOR TRIALS AND
  BETAS" (17). Sospensione immediata possibile (7).
- Acceptable Use Policy (17/12/2026, https://typesafe.ai/legal/acceptable-use-policy): l'unica
  clausola vicina al tema riguarda le armi. **L'uso in robotica non è vietato né previsto.**
- Terms of Use del sito (19/09/2026, https://typesafe.ai/legal/terms): legge del Delaware; "The Site
  is intended for visitors located within the United States"; riguarda il sito, non l'API.
- Nessuno SLA in nessun documento.

**Azienda** [V dove indicato]: TypeSafe AI, Inc., 255 California St, San Francisco. Il blog aziendale
del 09/10/2026 dichiara un Series A da 870 milioni di USD guidato da Andreessen Horowitz con Sequoia
e DCVC [R: dichiarazione dell'azienda, non incrociata con una fonte indipendente]. Stato del
prodotto sul sito: "early access". Copertura di terzi abbondante (The Register, The New Stack,
Educative) [R, non letta nel dettaglio].

**SDK** [V]: Python `typesafe-sdk` (Python ≥ 3.10) e JavaScript `@typesafe-ai/sdk` (Node ≥ 22),
entrambi MIT su GitHub (`typesafe-ai/typesafe-sdk-python`, push 25/11/2026;
`typesafe-ai/typesafe-sdk-js`, push 09/12/2026). Nessun SDK C++: dal nodo ROS 2 C++20 servirebbe una
chiamata HTTP diretta oppure un nodo Python separato. Integrazioni documentate: LangChain,
Pydantic AI, DSPy, n8n.

### Controindicazioni e limiti noti

Dalla pagina "Model jaggedness" del produttore stesso [V]
(https://docs.typesafe.ai/model-jaggedness.md), con la conseguenza per Hexy:

- **Numeri e conteggi**: "Jev is not a calculator"; non giudica in modo affidabile se due valori
  numerici sono vicini; i livelli di `score` sono "weak in numerical calibration". → Soglie di
  batteria, alzata del gradino contro altezza massima del passo, distanze: **in codice**, mai al
  modello. Allo stato si passano etichette già calcolate (`battery: "low"`), non numeri da
  confrontare.
- **Indirezione e ragionamento a più passi**: accuratezza ridotta. → Una domanda atomica per
  decisione.
- **Stato grande o irrilevante**: l'accuratezza cala. → Stato compatto e filtrato (E3).
- **Contenuto avversario**: lo stato non è trattato come ostile; istruzioni iniettate possono
  cambiare le risposte. → Mai testo libero non filtrato nello stato (per esempio testo letto da
  cartelli via OCR).
- **Ordine delle opzioni**: "leans toward the option that comes first". → Mettere per prima
  l'opzione sicura (`hold`), e verificare la stabilità riordinando.
- **Lettura letterale** delle istruzioni.

Altre controindicazioni:

- Latenza dichiarata senza coda (p99) e misurata dagli USA; il Pi è in Wi-Fi [V contesto].
- Immagini non pronte per la produzione [V]: proprio il caso d'uso più interessante per un robot.
- Prodotto di tre mesi; tre versioni in tre mesi; formato immagini "may change between releases" [V].
- Discrepanze minori nei documenti legali (CAP 94117 nei Terms, 94111 in privacy e DPA; metadati
  delle pagine datati 24/12/2026 con firme di settembre-ottobre) [V]: non sostanziali, ma indicano
  documenti rigenerati di recente.

### Dipendenze dai dati mancanti

- **Cloud a pagamento accettato?** Decide solo se Jev entra nella lista dei backend del consigliere.
- **Tipo di Wi-Fi e qualità del collegamento**: determina la coda di latenza reale.
- **Uso commerciale futuro**: rende rilevanti DPA, conservazione dei dati e assenza di regione UE.

### Incognite e come verificarle

| Incognita | Come verificarla |
| --- | --- |
| Latenza reale p50/p95/p99 dall'Italia, via Wi-Fi | Richiede un account (decisione del proprietario). Prima, senza account: tempo di connessione TLS verso l'host (vedi Benchmark proposti). |
| Limiti di rate del piano self-serve | Console, dopo la creazione dell'account. |
| Accuratezza sulle decisioni di Hexy | Registrare 200-500 stati reali con la decisione "giusta" etichettata a mano e confrontare (stesso set per i modelli aperti). |
| Periodo di conservazione degli input | Chiedere al fornitore; leggere https://trust.typesafe.ai . |
| Regione effettiva di elaborazione dall'Europa | Non documentata; chiedere al fornitore. |

---

## E2. Alternative

### Conclusione provvisoria

L'esecutore deve essere un **behavior tree con BehaviorTree.CPP 4.11**, perché è già dentro Nav2 su
Jazzy, è MIT, è C++ (stesso linguaggio e stesso stile del workspace), è in vcpkg ed è mantenuto
attivamente. Le state machine (YASMIN, SMACC2) sono alternative valide ma duplicherebbero un motore
che Nav2 porta comunque con sé. PlanSys2 è sovradimensionato per una decina di azioni. Tra i modelli
appresi, gli unici **strumenti** oggi sono: un LLM piccolo con output vincolato (llama.cpp, Ollama,
vLLM) e i decision model aperti compatibili con il wire format di Jev. Tutti i VLM/VLA di
navigazione sono dimostrazioni di ricerca.

### Candidati: esecutori (BT, FSM, planner)

| Candidato | Manutenzione | Licenza | ROS 2 Jazzy | Maturità / nota |
| --- | --- | --- | --- | --- |
| **BehaviorTree.CPP** | release 4.11.0 l'08/11/2026, changelog 4.11.2 del 14/12/2026, push 25/12/2026 [V] | MIT [V] | pacchetto `behaviortree_cpp` 4.11.2-1 [V rosdistro] | Maturo, C++17, in vcpkg, fuzzing OSS-Fuzz. **Scelto.** |
| **Nav2 `nav2_behavior_tree` / `nav2_bt_navigator`** | release 1.5.4 il 12/12/2026; Jazzy 1.3.14-1 [V] | Apache-2.0 per questi pacchetti; il repository è misto (anche LGPL-2.1-or-later e BSD in altri pacchetti) [V] | sì | Fornisce nodi BT pronti (`IsBatteryLow`, `IsStuck`, `RateController`, `GoalUpdater`...) e 12 alberi XML di esempio [V]. Da usare se l'area C adotta Nav2. |
| BehaviorTree.ROS2 (wrapper azioni/servizi) | push 25/11/2025, release 0.3.0 (10/2025), solo branch `humble` [V] | Apache-2.0 | **non trovato in rosdistro Jazzy** [V per assenza] | Da compilare da sorgente; in alternativa usare i wrapper `BtActionNode` di Nav2. |
| Groot2 (editor e monitor di BT) | 1.10.0 del 09/11/2026; AppImage aarch64 fermo a 1.9.0 [V] | **Proprietario**. Editor gratuito; monitor/log limitati a 20 nodi nella versione gratuita; PRO 590 EUR/anno [V] | n/a | Comodo, non necessario. Uso commerciale della versione gratuita: **non verificato** (FAQ non leggibile). |
| py_trees / py_trees_ros | 2.6.0 in Jazzy [V rosdistro] | BSD [R, non riletta] | sì | BT in Python. Scartato: secondo motore BT accanto a quello di Nav2. |
| **YASMIN** (FSM) | release 6.1.5 il 22/12/2026 [V] | Apache-2.0 [V] | 6.1.5-1 [V]; anche Kilted | C++ e Python, editor e viewer grafici, FSM da XML. **Riserva.** |
| SMACC2 (FSM gerarchica C++) | release 3.1.0 il 31/05/2026, commit fino al 25/11/2026, branch di default `jazzy` [V] | Apache-2.0 [V] | 3.1.0-2 [V]; **non in Kilted** [V] | Molto template C++, curva ripida. Scartato per complessità. |
| FlexBE | ultimo commit 20/05/2026 [V] | BSD-3-Clause [V] | 3.0.7-1 [V]; Kilted 4.1.4 | Python, pensato per supervisione umana con UI web. Scartato: orientato all'operatore, meno attivo. |
| PlanSys2 (PDDL) | push 22/12/2026, 4.0.0 in Jazzy [V] | Apache-2.0 [V] | sì | Planner simbolico che genera BT. Scartato: utile con decine di azioni e obiettivi combinatori, non con dieci missioni. |

### Candidati: decisori appresi eseguibili in locale

| Candidato | Manutenzione | Licenza | Requisiti | Maturità / nota |
| --- | --- | --- | --- | --- |
| **llama.cpp** (server con `json_schema` / GBNF) | push 25/12/2026 [V] | MIT [V] | CPU, CUDA, Vulkan, Metal | Strumento. Converte un sottoinsieme di JSON Schema in grammatica. Limiti verificati sotto. |
| **Ollama** (`format` = JSON Schema) | v0.40.26 del 24/12/2026 [V] | MIT [V] | come sopra | Strumento. Funziona anche con modelli di visione [V]. |
| **vLLM** (`structured_outputs`) | v0.36.0 del 25/12/2026 [V] | Apache-2.0 [V] | GPU NVIDIA di fatto | Strumento. Opzione `choice` nativa. API cambiata di recente (sotto). |
| Outlines | 1.3.3 del 06/08/2026 [V] | Apache-2.0 [V] | Python | Libreria; utile solo se si incorpora il modello in un processo Python. |
| **llama_ros** | 6.2.7 del 15/12/2026 [V] | MIT [V] | CI su Humble, Iron, Jazzy, Kilted, Lyrical [V] | Porta llama.cpp in ROS 2 (azioni, GBNF). Non in rosdistro Jazzy [V per assenza]: da sorgente. |
| **Ollaya** (server "Jev-compatible" per decision model aperti) | creato il 23/09/2026, v0.18.0 del 25/10/2026, push 18/12/2026 [V] | Apache-2.0 [V] | ONNX Runtime su CPU o CUDA; GGUF via llama.cpp [V README] | **Tre mesi di vita.** Serve `/v1/systemone` in locale; l'SDK TypeSafe funziona cambiando base URL [R, dichiarazione del progetto]. |
| sys1 (server Rust compatibile) | creato il 22/09/2026, push 08/11/2026 [V] | Apache-2.0 [V] | CPU, CUDA, Metal | Alternativa più piccola (63 stelle). |
| Modello **Laya** (`convaiinnovations/laya`) | modificato 02/12/2026 [V] | Apache-2.0 [V] | 421 M di parametri (ModernBERT-large) [V]; gira su CPU [R] | Solo testo. Candidato per girare perfino a bordo [S, da misurare]. |
| Modello **Clef-Flash** (`Cloudflare/clef-flash`) | modificato 10/11/2026 [V] | Apache-2.0 [V] | 9,4 G di parametri, base Qwen3.5-9B [V]; circa 10-20 GB di VRAM secondo la quantizzazione [S] | Testo, immagini e video [R]. |
| Modello **Winnow-E4B** | [R] | non verificata | fine-tune di Gemma 4, classe 4B, GGUF Q8 [R] | Indicato come "raccomandato" da Ollaya: accuratezza 0,724 contro 0,738 dichiarata per Jev, 113 ms per cinque domande su RTX 5090 [R, numeri del progetto, non indipendenti]. Identificativo Hugging Face non trovato al primo tentativo. |

### Candidati: VLM/VLA e agenti LLM per robot

| Candidato | Manutenzione | Licenza | Requisiti | ROS 2 | Giudizio |
| --- | --- | --- | --- | --- | --- |
| NaVILA (RSS 2025) | push 20/08/2025 [V] | codice Apache-2.0; checkpoint `a8cheng/navila-llama3-8b-8f` **senza tag di licenza** [V] | VLM da 8B (base Llama 3) più una policy di locomozione RL; 16-24 GB di VRAM [S] | no nel repository [V]; un workspace comunitario per Go2 su Jazzy [R] | **Ricerca.** Presuppone una policy di locomozione addestrata che esegue comandi di velocità: Hexy non l'ha. |
| NaVid / Uni-NaVid (RSS 2024/2025) | push 15/12/2025 [V] | MIT [V]; base Vicuna-7B | "circa 5 Hz su una A100" [V README] | no; solo codice di valutazione offline [V] | **Ricerca.** |
| GNM / ViNT / NoMaD (`visualnav-transformer`) | push **15/09/2024** [V] | MIT [V] | Jetson Orin Nano; camera fisheye; mappa topologica registrata a mano [V] | **ROS 1 Noetic** [V] | **Ricerca, fermo da due anni.** |
| LeLaN | push 27/09/2024 [V] | MIT [V] | Jetson Orin AGX; provato anche con D435i [V] | ROS 1 [V] | **Ricerca, fermo.** |
| OpenVLA | push 23/03/2025 [V] | MIT [V] | manipolazione | no | **Non pertinente** (bracci), confermato. |
| SmolVLA (`lerobot/smolvla_base`) | modificato 06/10/2026; LeRobot v0.7.1 del 10/12/2026 [V] | Apache-2.0 [V] | 450 M di parametri [V] | tramite LeRobot | **Non pertinente**: policy di manipolazione da dimostrazioni. |
| Gemini Robotics On-Device 2 | scheda del 30/07/2026 [V] | non pubblica | non dichiarati | n/a | **Non disponibile**: solo trusted tester; manipolazione bi-braccio; piattaforme mobili "outside its current scope" [V]. |
| ROSA (NASA JPL) | v1.0.11 del 18/11/2026 [V] | Apache-2.0 [V] | Python ≥ 3.9, LangChain, un LLM a scelta | Humble/Iron/Jazzy [V badge] | **Strumento, ma per l'operatore**: assistente in linguaggio naturale per ispezionare e comandare ROS. Non è un esecutore di missione né un garante. Utile semmai nella dashboard. |
| rai (Robotec.AI) | 2.12.4 dell'08/09/2026, push 07/12/2026 [V] | Apache-2.0 [V] | Python 3.12; LLM cloud o locali (la documentazione ha una pagina "vendors" che cita Ollama [V esistenza del file, contenuto non letto]) | Jazzy [V badge]; ha tool per Nav2 (`tools/ros2/navigation/nav2.py`) [V] | **Framework utilizzabile**, il più vicino a "agente LLM sopra Nav2". Agentico (tool calling a più passi): latenza di secondi, non 1-2 Hz [S]. |

### Analisi dei migliori, applicata a Hexy

**1. BehaviorTree.CPP 4.11 come esecutore.** Nav2 su Jazzy dipende da `behaviortree_cpp` [V
`package.xml` del branch `jazzy`], quindi la libreria è già nel grafo delle dipendenze se l'area C
sceglie Nav2. Il README dichiara C++17 come minimo e l'installazione via vcpkg [V], coerente con la
regola del repository "vcpkg prima". Attenzione [S]: dentro il container il pacchetto ROS
`ros-jazzy-behaviortree-cpp` e un'eventuale copia vcpkg sarebbero due risposte diverse alla stessa
`find_package`, esattamente il problema che il `CLAUDE.md` del workspace vieta: **usare una sola
fonte, quella ROS**, perché Nav2 è linkato contro quella. Gli alberi sono XML caricati a runtime: si
modificano senza ricompilare, come gli script Lua dei motori. Carico sul Pi 4: trascurabile a 10-20
Hz con poche decine di nodi [S].

**2. Decisore deterministico più consigliere opzionale.** Per le missioni elencate (esplora, vai a,
sali la scala, fermati, torna indietro) **un modello appreso non è necessario**: bastano condizioni
BT sullo stato. Il modello aggiunge valore solo dove il giudizio è semantico e non riducibile a
soglie: scegliere tra frontiere equivalenti, valutare se ciò che è stato rilevato è davvero una
scala percorribile, interpretare una richiesta in linguaggio naturale dalla dashboard. La stessa
documentazione di Jev raccomanda questa divisione: "Code handles deterministic work and owns the
control flow" [V].

**3. Output vincolato con modelli aperti.** Tre strade verificate:

- llama.cpp: `json_schema` nel corpo o `response_format` su `/chat/completions`. Limiti documentati
  [V, `grammars/README.md`]: lo schema **non viene inserito nel prompt** (va descritto a parte);
  `minimum`/`maximum` solo per `integer`, non per `number`; le funzioni non supportate sono
  "skipped silently"; niente `not`, `if/then/else`, `uniqueItems`, `patternProperties`. Conseguenza:
  lo schema delle decisioni deve usare solo `enum`, interi con limiti e oggetti chiusi, e **va
  comunque rivalidato in C++**.
- Ollama: campo `format` con JSON Schema; consiglia temperatura 0 e schema ripetuto nel prompt;
  funziona con modelli di visione; **non supportato su Ollama cloud** [V].
- vLLM: `{"structured_outputs": {"choice": [...]}}` in `extra_body`. I vecchi parametri `guided_*`
  sono stati rimossi nella v0.12.0 e il backend `lm-format-enforcer` nella v0.35.0 [V]: gli esempi
  in rete anteriori al 2026 non funzionano più.

Con un LLM generalista si ottiene una scelta valida ma **non una probabilità calibrata**: la
"confidenza" scritta dal modello nel JSON è testo, non una misura. I decision model aperti (Laya,
Clef, Winnow) restituiscono invece probabilità per opzione in un solo forward pass [R]. Per questo,
se si vuole un consigliere appreso, il wire format `/v1/systemone` è l'interfaccia più utile: lo
stesso client punta a Jev (cloud) oppure a Ollaya o sys1 (GPU remota), cambiando URL e nome del
modello.

### Controindicazioni e limiti noti

- L'ecosistema dei decision model aperti ha **tre mesi**. Ollaya è mantenuto da una persona [V
  README]; le sue cifre di accuratezza e latenza sono autodichiarate. Rischio concreto di abbandono
  o di divergenza dal formato di TypeSafe.
- Tutti i modelli stanno sulla GPU remota: se cade la rete, cade il consigliere. È il motivo per cui
  il default deve essere locale e deterministico (E4).
- Groot2 è proprietario e la versione ARM64 è indietro di una release: dal Pi non conviene; si usa
  su un portatile x86 collegato via ZeroMQ al publisher del BT [S].
- BehaviorTree.ROS2 non ha un branch per Jazzy [V]: verificare che compili prima di dipenderne.
- VLM di navigazione: richiedono un comando di velocità eseguito da una locomozione robusta. Hexy
  oggi non ha feedback dai servo né un nodo che trasformi `gait/state` in angoli [V contesto]:
  mancano due strati sotto.

### Dipendenze dai dati mancanti

- **Modello della GPU remota**: con 8 GB di VRAM o meno restano Laya (CPU/GPU) e modelli di classe
  2-4B; con 12-16 GB un modello di classe 9B quantizzato; con 24 GB o più Clef-Flash in fp16 e i VLM
  di classe 8B [S]. La raccomandazione non cambia, cambia il modello caricato.
- **LattePanda o Pi**: irrilevante per l'esecutore; su x86 Laya a bordo diventa più plausibile [S].

### Incognite e come verificarle

| Incognita | Come verificarla |
| --- | --- |
| Accuratezza e calibrazione dei modelli aperti sulle decisioni di Hexy | Set etichettato di stati reali; `ollaya calibrate MODEL examples.jsonl --eval test.jsonl` riporta NLL ed ECE [R, comando dal README]. |
| Laya gira sul Pi 4 entro 500 ms? | Benchmark proposto in coda. |
| Licenza di Winnow-E4B e dei pesi NaVILA | Leggere le model card su Hugging Face. |
| Uso commerciale di Groot2 gratuito | FAQ su https://www.behaviortree.dev/groot/ o richiesta al venditore. |
| `behaviortree_cpp` 4.11.2 e Nav2 1.3.14 in Jazzy sono compatibili a livello ABI | Già garantito dal buildfarm ROS se entrambi vengono da apt; da verificare solo se uno dei due è compilato da sorgente. |

---

## E3. Stato, azioni e collegamento decisore → behavior tree

### Conclusione provvisoria

Lo stato passato al decisore deve essere **piccolo, già digerito e versionato**: etichette calcolate
in codice, non numeri grezzi da confrontare. Le azioni sono una **lista chiusa** di una decina di
voci, ognuna con parametri limitati, precondizioni verificate dal BT e timeout. Il decisore esterno
non riceve mai la lista completa: riceve solo le azioni che il BT considera **ammissibili in questo
istante**, quindi non può scegliere un'azione vietata nemmeno sbagliando. Il collegamento è un
servizio/azione ROS 2 con scadenza, il cui risultato finisce sulla blackboard del BT come
*suggerimento*.

### Chi fa cosa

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

Il nodo consigliere non pubblica su `joint_command`, non chiama Nav2, non arma il robot. La sola
cosa che produce è un `Advice`. **`MotionGate` resta l'unico punto di armamento**: nessuna azione
del decisore equivale a `start`.

### Schema dello stato (JSON Schema, versione 1)

Solo costrutti che llama.cpp converte davvero in grammatica (`enum`, interi con limiti, oggetti
chiusi), così lo stesso schema vale per tutti i backend.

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

Note di progetto:

- **Interi in centimetri, millimetri, gradi**: evitano i limiti di llama.cpp sui `number` e la
  debolezza dei modelli sui decimali. `within_limits` e `enough_to_return` sono **calcolati in
  codice** confrontando alzata e pedata con i limiti del robot (dato mancante: altezza massima del
  passo) e la batteria con la distanza da casa.
- **`seq` e `stamp_ms`** permettono di scartare un consiglio riferito a uno stato vecchio.
- Dimensione attesa: 600-900 token [S], ben sotto i limiti di ogni backend.
- **Salute dell'IMU**: campo dedicato perché l'IMU della D455 sul Pi è inaffidabile [V contesto]; con
  `imu` diverso da `ok` le azioni su scala non sono ammissibili.
- I nomi usano l'inglese britannico (`localisation`) come il resto del repository.

### Insieme delle azioni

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

In ROS 2 ogni azione eseguibile è un action server (`nav2_msgs/action/NavigateToPose` per `go_to` e
`return_home`; azioni nuove in `hexapod_msgs` per scala e scansione). Convenzione del repository:
messaggi a campi primitivi; `hexapod_msgs` oggi ha sei messaggi e nessuna azione [V `CLAUDE.md`],
quindi il generatore `rosidl` dovrà aggiungere `action/` e `srv/`.

### Interfacce ROS 2 proposte

```
# hexapod_msgs/msg/MissionState.msg  — pubblicato a 2 Hz su mission/state
uint32 seq
builtin_interfaces/Time stamp
string json            # documento conforme a hexy/mission_state/1 (validato alla sorgente)
string[] admissible    # azioni che il BT considera ammissibili ORA, "hold" sempre presente

# hexapod_msgs/srv/Advise.srv  — mission/advise
uint32 state_seq
uint16 deadline_ms     # oltre questa scadenza la risposta viene scartata
---
string action          # una delle voci di admissible
string params_json     # parametri, conformi allo schema dell'azione
float32 probability    # 0..1; 0 se il backend non la fornisce
float32[] probabilities
string backend         # "rules" | "local:<modello>" | "cloud:jev-1.16.0"
uint32 state_seq       # eco: deve coincidere con la richiesta
uint16 latency_ms
uint8 status           # 0 ok, 1 timeout, 2 backend_down, 3 invalid_output, 4 low_confidence
```

Il JSON viaggia come stringa perché deve arrivare identico al backend HTTP; la tipizzazione forte
resta nello schema e nei controlli del nodo che lo produce. In alternativa si può modellare lo stato
con sotto-messaggi ROS tipizzati e serializzare a JSON solo nel consigliere: più pulito per la
dashboard, più lavoro. **Scelta da confermare con l'area G (dashboard).**

### Traduzione in domande tipizzate (backend `/v1/systemone`)

- `next_action`: `choice` tra le sole azioni ammissibili, **`hold` per prima** (il modello tende alla
  prima opzione [V]: il bias va verso l'azione sicura).
- `frontier`: `choice` tra gli `id` delle frontiere raggiungibili, chiesta solo se `explore` è
  ammissibile.
- `stairs_plausible`: `noul`, "la scala descritta è plausibile e percorribile"; con immagini solo se
  il proprietario accetta la modalità sperimentale.

Tre domande in una richiesta, valutate in parallelo. Per un LLM generalista le stesse tre voci
diventano un oggetto JSON con tre `enum`.

### Collegamento al behavior tree

Abbozzo dell'albero (BT.CPP 4, XML):

```xml
<root BTCPP_format="4">
  <BehaviorTree ID="Mission">
    <ReactiveFallback>
      <!-- 1. Guardie: valutate a ogni tick, interrompono tutto il resto -->
      <ReactiveSequence>
        <Inverter><SafetyOk/></Inverter>          <!-- gate disarmato, servo node giù, cpu throttled... -->
        <Hold/>
      </ReactiveSequence>
      <ReactiveSequence>
        <BatteryCritical/>
        <Sit/>
      </ReactiveSequence>

      <!-- 2. Scelta e esecuzione -->
      <Sequence>
        <ComputeAdmissible admissible="{admissible}"/>
        <Fallback>
          <Sequence>
            <RequestAdvice admissible="{admissible}" deadline_ms="400"
                           advice="{advice}" ttl_ms="2000"/>
            <ValidateAdvice advice="{advice}" admissible="{admissible}"
                            min_probability="0.7" selected="{selected}"/>
          </Sequence>
          <RuleBasedChoice admissible="{admissible}" selected="{selected}"/>
        </Fallback>
        <Dwell selected="{selected}" min_s="5"/>   <!-- isteresi: niente cambi di missione a raffica -->
        <ExecuteSelected selected="{selected}"/>   <!-- Switch sui sottoalberi delle azioni -->
      </Sequence>
    </ReactiveFallback>
  </BehaviorTree>
</root>
```

`RequestAdvice` è un nodo asincrono (`StatefulActionNode`): restituisce RUNNING mentre aspetta, non
blocca il tick, e fallisce alla scadenza. `RuleBasedChoice` è lo stesso decisore deterministico
usato dal backend `rules`: se il consigliere manca, l'albero prende la stessa strada senza passare
dalla rete.

### Controindicazioni e limiti noti

- Lo schema presuppone dati che oggi non esistono: rilevamento scale con alzata e pedata (area B/C),
  stima della batteria (hardware sconosciuto), frontiere (area C). **Con servo senza feedback, `slip`
  e `stuck` si possono dedurre solo da odometria visiva e IMU**, cioè dai sensori meno affidabili su
  questo Pi.
- Il campo `json` come stringa rinuncia al controllo di tipo di ROS: serve un test che validi ogni
  messaggio prodotto contro lo schema (gira su un portatile, niente hardware).

### Dipendenze dai dati mancanti

- Altezza massima del passo e altezza dei gradini di casa: decidono `within_limits`; senza, `climb_stairs`
  non è mai ammissibile.
- Batteria: senza misura di tensione o corrente il campo `battery.level` resta `unknown` e, per
  regola, `unknown` va trattato come `low` per le azioni non reversibili.

---

## E4. Fallback, timeout e chi ha l'ultima parola

### Conclusione provvisoria

**L'ultima parola è sempre del behavior tree locale**, che gira sul computer di bordo e non dipende
dalla rete. Il consigliere è trattato come un sensore inaffidabile: ha una scadenza, un tempo di
validità, un controllo di plausibilità e un interruttore automatico. Quando tace, il robot continua
con le regole locali; quando la rete cade del tutto, conclude o interrompe l'azione in corso secondo
la sua reversibilità e poi si ferma in una posa stabile.

### Regole proposte

1. **Scadenza per richiesta**: 400 ms a 2 Hz (800 ms a 1 Hz). Oltre: risposta scartata, `status` =
   timeout, si usa `RuleBasedChoice`. Niente retry automatico dentro la scadenza (gli SDK TypeSafe
   ritentano di default [V]: da disattivare).
2. **Validità del consiglio (TTL)**: 2 s e `state_seq` coincidente. Un consiglio che arriva tardi o
   riferito a uno stato superato non viene mai applicato.
3. **Lista bianca**: il consiglio deve essere una delle azioni in `admissible`, con parametri che
   passano lo schema dell'azione (identificativi esistenti nello stato, coordinate dentro la mappa).
   Qualunque altra cosa è `invalid_output` e viene registrata.
4. **Precondizioni ricontrollate all'esecuzione**: `admissible` è calcolato prima della richiesta; il
   sottoalbero dell'azione ricontrolla le proprie precondizioni al primo tick e a ogni tick mentre
   gira (nodi reattivi).
5. **Soglie di confidenza proporzionate al rischio** (la documentazione di Jev suggerisce 0,7 come
   punto di partenza e soglie legate al rischio dell'azione [V]):
   - azioni reversibili: probabilità ≥ 0,7;
   - `climb_stairs` e `descend_stairs`: probabilità ≥ 0,9 **e** accordo con la regola locale **e**
     stessa scelta in tre decisioni consecutive; in una prima fase, anche conferma umana dalla
     dashboard o dal joypad.
   Un LLM generalista non dà probabilità calibrate: per quel backend le azioni non reversibili
   seguono solo la regola locale.
6. **Il consigliere può solo restringere, mai allargare**: può scegliere tra azioni ammissibili,
   può proporre `hold`; non può rendere ammissibile ciò che il BT esclude, non può armare, non può
   cambiare limiti di velocità o parametri di sicurezza.
7. **Isteresi**: permanenza minima di 5 s su una missione, salvo guardie di sicurezza; impedisce a un
   decisore instabile di far oscillare il robot tra due obiettivi.
8. **Interruttore automatico (circuit breaker)**: 3 fallimenti consecutivi o più del 30 % di timeout
   in 30 s → backend escluso per 30 s, poi una richiesta di prova. Lo stato dell'interruttore va in
   telemetria.
9. **Perdita di rete** (`network.link` = `down` per più di 2 s):
   - azione reversibile in corso: prosegue fino al proprio timeout **solo se** tutto ciò che le
     serve gira a bordo; altrimenti `hold`;
   - `climb_stairs`/`descend_stairs` in corso: completare il gradino corrente fino a un appoggio
     stabile, poi `hold`. Non si inizia una rampa se la percezione necessaria sta sulla GPU remota e
     il collegamento è `degraded`;
   - dopo 30 s senza rete: `return_home` se localizzazione e pianificazione sono a bordo, altrimenti
     `sit`.
10. **Arresto**: `playstation`, `~/stop`, lo scadere di `stream_timeout_ms` e un nodo servo non
    pronto chiudono già `MotionGate` [V `CLAUDE.md`]. Lo strato decisionale non aggiunge e non
    scavalca nulla: sta a monte del gate.
11. **Registro delle decisioni**: ogni `Advice` (stato, opzioni, scelta, probabilità, backend,
    latenza, esito della validazione) in un rosbag. È il set di dati per misurare l'accuratezza dei
    backend e, in seguito, per calibrarli.
12. **Modalità ombra**: prima di dare peso a un backend appreso, lo si fa girare senza effetto
    confrontando le sue scelte con quelle della regola locale per alcune ore di funzionamento.

### Controindicazioni e limiti noti

- La regola 9 dipende dall'area A: **se SLAM e Nav2 girano sulla GPU remota, la perdita di rete
  lascia a bordo solo `hold` e `sit`**. È un vincolo che questa area impone alle altre (sotto).
- "Posa stabile" su una scala senza feedback dei servo e con IMU inaffidabile non è garantita dal
  software: è un rischio fisico che nessuno strato decisionale elimina.
- Le soglie (0,7, 0,9, 400 ms, 5 s) sono punti di partenza [S], da tarare sul registro delle
  decisioni.

### Incognite e come verificarle

| Incognita | Come verificarla |
| --- | --- |
| Latenza e perdita reali del Wi-Fi tra Pi e host GPU | Benchmark proposto 1. |
| Quante volte il consigliere contraddice la regola locale, e chi ha ragione | Modalità ombra più revisione manuale del registro. |
| Il BT a 10 Hz con nodi asincroni regge sul Pi insieme al resto | Misurare con `top` e con il logger di BT.CPP in un'esecuzione a vuoto (`with_servos:=false`). |

---

## Raccomandazione netta

**Esecutore e garante: BehaviorTree.CPP 4.11 (pacchetto ROS `behaviortree_cpp` di Jazzy), in un
nuovo pacchetto C++20 (per esempio `hexapod_mission`), che riusa i nodi di `nav2_behavior_tree` se
l'area C adotta Nav2. Decisore di default: regole deterministiche locali. Consigliere appreso:
opzionale, dietro il servizio `mission/advise`, con backend intercambiabili.**

Percorso incrementale:

1. BT con le sole regole locali e le guardie di sicurezza. Nessun modello. È sufficiente per
   esplorare, andare a un punto, tornare a casa.
2. Registro delle decisioni e modalità ombra.
3. Backend `local`: un decision model a pesi aperti (Laya per cominciare, Apache-2.0, 421 M di
   parametri) servito da Ollaya o sys1 sulla GPU remota con il wire format `/v1/systemone`; oppure,
   se quell'ecosistema non convince, un LLM di classe 2-4B dietro llama.cpp/Ollama con JSON Schema.
4. Backend `cloud` (Jev, versione fissata `jev-1.16.0`) **solo se** il proprietario accetta servizi
   cloud a pagamento e solo per stato testuale senza immagini; stesso client, altro URL.

**Alternativa di riserva**: se il behavior tree risultasse eccessivo per le prime fasi, **YASMIN
6.1** (FSM, Apache-2.0, C++/Python, in Jazzy, release del 22/12/2026) come esecutore, mantenendo
identica l'interfaccia `mission/advise`. Per il consigliere, la riserva è **nessun consigliere**: il
robot deve funzionare completamente con le regole locali.

**Da non fare**: affidare la scelta della missione a un VLM/VLA di navigazione o a un agente LLM a
tool calling (ROSA, rai) nel ciclo di controllo. ROSA e rai hanno senso, semmai, come interfaccia in
linguaggio naturale per l'operatore nella dashboard, fuori dal percorso di sicurezza.

---

## Benchmark proposti (non eseguiti)

Nessuno richiede hardware del robot in movimento. Da eseguire quando nessun altro processo pesante
gira sul Pi.

1. **Collegamento Pi → host GPU** (sostituire `GPU_HOST`):
   ```sh
   ping -c 200 -i 0.2 GPU_HOST | tail -3
   iperf3 -c GPU_HOST -t 30            # richiede `iperf3 -s` sull'host
   ```
   Interessano p95/p99 e le perdite, non la media.
2. **Percorso di rete verso l'API di Jev, senza account** (misura solo TCP e TLS, non il modello):
   ```sh
   for i in $(seq 20); do
     curl -o /dev/null -s -w '%{time_connect} %{time_appconnect} %{time_total}\n' \
       https://api.typesafe.ai/openapi.json
   done
   ```
3. **Decision model locale sulla GPU remota** (dopo approvazione dell'installazione; comandi dal
   README di Ollaya [R], da ricontrollare al momento):
   ```sh
   ollaya serve &
   for i in $(seq 100); do
     curl -s -o /dev/null -w '%{time_total}\n' http://GPU_HOST:PORT/v1/systemone \
       -H 'Content-Type: application/json' -d @stato_e_domande.json
   done | sort -n | awk '{a[NR]=$1} END {print a[int(NR*.5)], a[int(NR*.95)], a[int(NR*.99)]}'
   ```
   La porta di default non è stata verificata. Ripetere con `laya`, `winnow:e4b`, `clef` secondo la
   VRAM disponibile.
4. **Laya sulla CPU di bordo** (Pi 4 o LattePanda): stesso ciclo con `LAYA_DEVICE=cpu`; criterio di
   accettazione p95 < 500 ms per tre domande. Se passa, il consigliere può vivere a bordo e la
   regola 9 si semplifica.
5. **LLM con JSON Schema** sulla GPU remota:
   ```sh
   llama-server -m MODEL.gguf --port 8080 -ngl 99
   curl -s http://GPU_HOST:8080/v1/chat/completions -H 'Content-Type: application/json' \
     -d '{"messages":[{"role":"user","content":"<stato + istruzioni + schema>"}],
          "temperature":0,
          "response_format":{"type":"json_schema","json_schema":{"schema":{...}}}}'
   ```
   Misurare tempo totale e percentuale di risposte che superano la validazione C++.
6. **Accuratezza**: 200-500 stati etichettati a mano; per ogni backend accordo con l'etichetta,
   matrice di confusione sulle azioni non reversibili, ed errore di calibrazione (ECE) dove il
   backend dà probabilità.
7. **Costo del BT sul Pi**: albero a 10 Hz con backend `rules`, `with_servos:=false`, 10 minuti;
   `pidstat -p <pid> 1` per CPU e memoria.

---

## Vincoli per le altre aree

- **Distro**: ROS 2 **Jazzy** (confermata: `behaviortree_cpp` 4.11.2-1, `navigation2` 1.3.14-1,
  `yasmin` 6.1.5-1 sono tutti rilasciati per Jazzy [V rosdistro]). Un passaggio a Kilted non rompe
  questa area (BT.CPP 4.11.1, Nav2 1.4.2, YASMIN 6.1.4 presenti [V]); SMACC2 invece non c'è in
  Kilted.
- **BehaviorTree.CPP da una sola fonte**: il pacchetto apt di ROS, non vcpkg, perché Nav2 è linkato
  contro quello. Va scritto esplicitamente quando si aggiorna `vcpkg.json`.
- **Area A (calcolo)**: il BT, il decisore a regole, le guardie e almeno `hold`/`sit` **devono girare
  a bordo**. Per avere `return_home` senza rete servono a bordo anche localizzazione e
  pianificazione; se l'area A le sposta sulla GPU remota, lo dichiari: cambia il comportamento in
  caso di perdita di rete.
- **Area B (percezione)**: deve produrre per ogni scala `riser_mm`, `tread_mm`, `width_mm`, `steps`,
  direzione e uno stato `tentative`/`confirmed`; e uno stato di salute per camera, depth, IMU.
- **Area C (terreno e navigazione)**: deve esporre frontiere (al massimo cinque, con raggiungibilità
  e tipo di terreno), stato della mappa e qualità della localizzazione; le azioni di navigazione come
  action server ROS 2 con feedback ed esito tipizzato.
- **Area D (locomozione)**: deve esporre `climb_stairs`/`descend_stairs` come azioni interrompibili
  al gradino, e dichiarare i limiti (alzata massima, pedata minima) come parametri leggibili dal BT.
- **Area G (dashboard)**: `mission/state`, gli `Advice` e lo stato del circuit breaker sono
  telemetria da mostrare; il publisher di BT.CPP verso Groot2 usa ZeroMQ, già dipendenza del
  workspace. Decidere insieme se lo stato viaggia come JSON in stringa o come messaggi tipizzati.
- **`hexapod_msgs`**: serviranno `srv/` e `action/` oltre ai messaggi; ogni consumatore va
  ricompilato.
- **Nessun nuovo punto di armamento**: tutto passa da `MotionGate`/`MotionHold`.

---

## Cosa non è stato verificato

- Qualunque misura di latenza, accuratezza o calibrazione: nessun account creato, nessuna API
  chiamata, nessun benchmark eseguito (divieti dell'incarico).
- Limiti di rate di Jev (solo in console), periodo di conservazione degli input, regione effettiva
  di elaborazione dall'Europa, lista dei subprocessor.
- Il finanziamento e l'adozione dichiarati da TypeSafe (fonte: solo il blog dell'azienda).
- Licenza dei pesi di Winnow-E4B e di NaVILA; uso commerciale di Groot2 gratuito; licenza di
  py_trees.
- Le cifre di Ollaya (0,724 contro 0,738; 113 ms su RTX 5090; 516 ms su CPU): autodichiarate.
- Il contenuto della documentazione di rai sui modelli locali (verificata solo l'esistenza dei
  file) e l'integrazione comunitaria NaVILA + Nav2 per Go2 (solo da ricerca web).
- I requisiti di VRAM indicati come [S].

---

## Fonti

Tutte consultate il 25/12/2026.

| URL | Tipo | Cosa ne ho ricavato |
| --- | --- | --- |
| https://docs.typesafe.ai/ e https://docs.typesafe.ai/llms.txt | documentazione ufficiale | Cos'è Jev, tipi di domanda, indice delle pagine |
| https://docs.typesafe.ai/introduction/quickstart.md | documentazione ufficiale | Endpoint, auth, esempio, SDK e versioni minime |
| https://api.typesafe.ai/openapi.json | specifica ufficiale | Campi di richiesta e risposta, nessun timeout, formato immagini, header |
| https://docs.typesafe.ai/models.md | documentazione ufficiale | Versioni, alias, contesto, rate limit non numerici, ciclo di vita |
| https://docs.typesafe.ai/images.md | documentazione ufficiale | Immagini accettate ma non pronte per la produzione, limiti |
| https://docs.typesafe.ai/api/errors.md | documentazione ufficiale | Regole di richiesta, codici 429/529, backoff |
| https://docs.typesafe.ai/api/regional-endpoints.md | documentazione ufficiale | Solo endpoint automatico e USA; nessuna regione UE |
| https://docs.typesafe.ai/model-jaggedness.md | documentazione ufficiale | Nove limiti noti (numeri, indirezione, ordine delle opzioni...) |
| https://docs.typesafe.ai/concepts/how-to-build-with-system-one.md | documentazione ufficiale | "Code owns the control flow", soglie 0,7/0,3, circa 100 ms |
| https://docs.typesafe.ai/legal.md | documentazione ufficiale | Elenco dei documenti legali, ZDR per enterprise |
| https://typesafe.ai/ e https://typesafe.ai/pricing | sito del produttore | Prezzi, promozione, "early access", nessun training sugli input |
| https://typesafe.ai/blog/introducing-system-one-models-and-jev | blog del produttore | Data di lancio, fondatore, latenza 70-500 ms, condizioni delle prove |
| https://typesafe.ai/blog/series-ai | blog del produttore | Finanziamento dichiarato |
| https://typesafe.ai/legal/mca | contratto | Nessuna clausola safety-critical, responsabilità 100 USD, beta senza garanzia |
| https://typesafe.ai/legal/acceptable-use-policy | policy | Nessuna menzione di robotica; solo armi |
| https://typesafe.ai/legal/terms | termini del sito | Delaware, sito rivolto a visitatori USA |
| https://typesafe.ai/legal/privacy-policy | policy | Hosting USA, SCC, rappresentante UE, niente training, nessuna retention dichiarata |
| https://typesafe.ai/legal/data-processing | DPA | Ambito, SCC, link ai subprocessor |
| https://github.com/typesafe-ai (API GitHub) | repository | SDK Python e JS MIT, date di push |
| https://github.com/BehaviorTree/BehaviorTree.CPP | repository | MIT, 4.11.0/4.11.2, C++17, vcpkg |
| https://www.behaviortree.dev/groot/ | sito del produttore | Groot2 1.10.0, gratuito contro PRO, limite 20 nodi, piattaforme |
| https://github.com/ros-navigation/navigation2 (branch `jazzy`) | repository | Licenze per pacchetto, dipendenza da `behaviortree_cpp`, nodi e alberi disponibili |
| https://github.com/BehaviorTree/BehaviorTree.ROS2 | repository | Solo branch `humble`, ultimo push 11/2025 |
| https://raw.githubusercontent.com/ros/rosdistro/master/jazzy/distribution.yaml (e `kilted`) | indice ufficiale ROS | Versioni rilasciate di BT.CPP, Nav2, SMACC2, YASMIN, FlexBE, PlanSys2, py_trees |
| https://github.com/robosoft-ai/SMACC2 | repository | Apache-2.0, 3.1.0, attivo a 11/2026 |
| https://github.com/uleroboticsgroup/yasmin | repository | Apache-2.0, 6.1.5, C++/Python, editor, CI Jazzy/Kilted |
| https://github.com/FlexBE/flexbe_behavior_engine | repository | BSD-3, ultimo commit 05/2026 |
| https://github.com/PlanSys2/ros2_planning_system | repository | Apache-2.0, branch `jazzy-devel`, 4.0.0 |
| https://github.com/ggml-org/llama.cpp (`grammars/README.md`) | repository | JSON Schema → GBNF e limiti |
| https://docs.ollama.com/capabilities/structured-outputs | documentazione ufficiale | Campo `format`, raccomandazioni, visione, niente cloud |
| https://docs.vllm.ai/en/latest/features/structured_outputs.html | documentazione ufficiale | `structured_outputs`, backend, rimozioni |
| https://github.com/dottxt-ai/outlines | repository | Apache-2.0, 1.3.3 |
| https://github.com/mgonzs13/llama_ros | repository | MIT, 6.2.7, distro supportate, GBNF, decision model |
| https://github.com/ollaya-dev/ollaya | repository | Server compatibile `/v1/systemone`, elenco dei modelli, cifre autodichiarate |
| https://github.com/alvarobartt/sys1 | repository | Server Rust compatibile, modelli supportati |
| https://huggingface.co/convaiinnovations/laya , https://huggingface.co/Cloudflare/clef-flash , https://huggingface.co/Cloudflare/clef (API) | model hub | Licenza Apache-2.0, numero di parametri, modello base |
| https://github.com/AnjieCheng/NaVILA e https://huggingface.co/a8cheng/navila-llama3-8b-8f | repository, model hub | Apache-2.0 per il codice, base Llama 3 8B, nessuna integrazione ROS 2, checkpoint senza tag di licenza |
| https://github.com/jzhzhang/Uni-NaVid , https://github.com/jzhzhang/NaVid-VLN-CE | repository | MIT, Vicuna-7B, 5 Hz su A100, solo valutazione offline |
| https://github.com/robodhruv/visualnav-transformer | repository | MIT, ROS 1 Noetic, fermo a 09/2024 |
| https://github.com/NHirose/learning-language-navigation | repository | MIT, ROS 1, Jetson Orin AGX, fermo a 09/2024 |
| https://github.com/openvla/openvla | repository | Manipolazione, fermo a 03/2025 |
| https://github.com/huggingface/lerobot e https://huggingface.co/lerobot/smolvla_base (API) | repository, model hub | Apache-2.0, 450 M di parametri |
| https://deepmind.google/models/model-cards/gemini-robotics-on-device-2/ | model card ufficiale | Solo trusted tester, manipolazione, mobile fuori ambito |
| https://github.com/nasa-jpl/rosa | repository | Apache-2.0, v1.0.11, LangChain, assistente per l'operatore |
| https://github.com/RobotecAI/rai | repository | Apache-2.0, 2.12.4, Jazzy, tool Nav2 |
| Ricerca web "TypeSafe AI Jev System One" (The Register, The New Stack, Educative, C# Corner) | articoli di terzi | Solo conferma dell'esistenza e della data di lancio; nessuna decisione basata su queste |
