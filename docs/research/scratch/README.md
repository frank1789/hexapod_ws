# Prototipi e misure

Cartella di lavoro della ricerca. Nulla qui dentro è codice del prodotto.

| Cartella | Contenuto |
|---|---|
| `notes/` | Note grezze dei ricercatori, una per area, con le fonti lette il 25 dicembre 2026. I documenti in `docs/research/` ne sono la sintesi |
| `policy-bench/` | Latenza di inferenza di una policy con ONNX Runtime sul Pi 4 |
| `stima-scale/` | Conto geometrico e di coppia per i gradini. Solo aritmetica, nessuna misura |

## Latenza di inferenza sul Pi 4

Eseguito il 25 dicembre 2026 sul Raspberry Pi 4 Model B Rev 1.4 (8 GB) del robot, kernel
6.12.119, governor `ondemand`, Python 3.11.2, `onnxruntime` 1.32.0, `onnx` 1.24.0, `numpy` 2.4.6.
Lo stack del robot era acceso (container `hexapod` con camera, joypad e bridge, circa il 54 % di un
core) e il carico medio era 3,3 all'inizio. Temperatura da 58,9 a 63,7 °C, nessun throttling. I pesi
sono casuali: si misura il tempo, non una policy vera.

```sh
python3 -m venv /tmp/venv-policy
/tmp/venv-policy/bin/pip install "onnxruntime==1.32.0" onnx numpy
taskset -c 3 /tmp/venv-policy/bin/python policy-bench/bench.py 1   # un thread, un core
/tmp/venv-policy/bin/python policy-bench/bench.py 2                # due thread
```

| Modello | Thread | Mediana | 99 % | 99,9 % | Massimo |
|---|---:|---:|---:|---:|---:|
| MLP 60 → 256×3 → 18 | 1 | 0,41 ms | 1,29 ms | 2,43 ms | 8,36 ms |
| MLP 60 → 512×3 → 18 | 1 | 1,21 ms | 3,15 ms | 6,58 ms | 14,46 ms |
| CNN depth 58×87 → 128 | 1 | 2,66 ms | 4,76 ms | 5,42 ms | 10,69 ms |
| MLP 60 → 256×3 → 18 | 2 | 0,41 ms | 1,49 ms | 4,88 ms | 9,95 ms |
| MLP 60 → 512×3 → 18 | 2 | 1,38 ms | 5,61 ms | 10,86 ms | 22,72 ms |
| CNN depth 58×87 → 128 | 2 | 2,60 ms | 6,57 ms | 10,24 ms | 13,18 ms |

20 000 inferenze per gli MLP e 5 000 per la CNN, dopo 500 di riscaldamento. Una sola esecuzione.

Cosa dice: a 50 Hz il periodo è 20 ms. Su un thread, MLP da 256 e CNN insieme stanno sotto i 7 ms
al 99 %, quindi il Pi 4 regge l'inferenza di una policy percettiva piccola a 50 Hz. Due thread non
aiutano e peggiorano le code. I massimi tra 8 e 23 ms sono il jitter di un kernel non real-time
sotto carico: un ciclo ogni tanto salterebbe, e il ciclo di controllo deve tollerarlo.

Cosa non dice: nulla sul costo di preparare l'osservazione (depth ridotta, mappa di altezze), né su
un LattePanda, né sulla qualità di una policy.

## Stima dei gradini

```sh
python3 stima-scale/stima_scale.py
```

È una **stima**, con due ipotesi geometriche non misurate (35 mm tra anca e fondo del corpo, 50 mm di
apertura laterale minima) e con la coppia di stallo pubblicata, che nessuno ha misurato. Risultati:

- Gradino singolo a corpo orizzontale: alzata massima teorica 139 mm, cioè 0,71 volte femore più
  tibia.
- Scala con un passo per pedata e coxa a ±45°: la corsa utile è circa 290 mm e non copre nessuna
  delle scale provate; su una scala 175/280 mm manca il 13 %, e a ±60° entrerebbe. Il modello è
  severo: sulle pedate lunghe (380-460 mm, quelle del lavoro di Berkeley) un robot fa più passi per
  pedata, e lì il vincolo è l'alzata, non la corsa.
- Coppia statica al femore, zampa peggiore con metà del peso e braccio di 10 cm: 7,5 kg·cm a 1,5 kg,
  12,5 kg·cm a 2,5 kg, 17,5 kg·cm a 3,5 kg, contro 9,4-13,0 kg·cm di stallo pubblicato.
