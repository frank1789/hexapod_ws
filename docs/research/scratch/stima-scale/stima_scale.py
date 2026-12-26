#!/usr/bin/env python3
"""Stima [S] geometrica e di coppia per Hexy su gradini. Nessuna misura: solo aritmetica."""
from math import sqrt, atan2, degrees, sin, cos, radians

COXA, FEMUR, TIBIA = 29.4, 80.0, 117.0          # mm, dall'URDF
R_MAX = 0.92 * (FEMUR + TIBIA)                   # 181 mm: si evita la singolarita' a zampa tesa
BELLY = 35.0                                     # mm: anca sopra la linea dei nasi (15 luce + 20 scocca), ipotesi
Y_MIN = 50.0                                     # mm: apertura laterale minima anca->piede, ipotesi

print("== 1. Gradino singolo, corpo orizzontale")
h_max = sqrt(R_MAX**2 - Y_MIN**2) - BELLY
print(f"altezza anca massima con zampe posteriori quasi tese: {sqrt(R_MAX**2 - Y_MIN**2):.0f} mm")
print(f"alzata massima teorica a corpo orizzontale: {h_max:.0f} mm = {h_max/(FEMUR+TIBIA):.2f} x (femore+tibia)")

print("\n== 2. Scala, corpo inclinato come la scala, un passo per pedata")
print("alzata pedata | pendenza | passo lungo la scala p | corsa utile 2a con coxa +-35/45/60 gradi | esito")
for h, d in [(92, 457), (135, 381), (140, 381), (120, 350), (160, 300), (175, 280), (190, 250)]:
    th = atan2(h, d)
    p = sqrt(h * h + d * d)
    q = 25.0 * sin(th)                           # piede 25 mm dentro il naso
    perp = BELLY + q
    rho = sqrt(max(R_MAX**2 - perp**2, 0.0))     # raggio orizzontale (nel piano del corpo) anca->piede
    out = []
    for phi in (35, 45, 60):
        a = (COXA + rho) * sin(radians(phi))
        # il piede deve restare ad almeno Y_MIN di lato
        ok_side = (COXA + rho) * cos(radians(phi)) >= Y_MIN
        out.append(f"{2*a:4.0f}{'' if ok_side else '*'}")
    best = 2 * (COXA + rho) * sin(radians(45))
    print(f"{h:4d} {d:4d}   | {degrees(th):4.1f} deg | {p:4.0f} mm | {' / '.join(out)} mm | "
          f"{'entra' if best >= p else 'NON entra'} a +-45 (margine {100*(best-p)/p:+.0f} %)")

print("\n== 3. Coppia statica al giunto del femore: tau[kg.cm] = massa * quota * braccio[cm]")
print("(quota = frazione del peso sulla zampa peggiore; braccio = distanza orizzontale femore->piede)")
STALL = (9.4, 13.0)
for m in (1.5, 2.5, 3.5):
    for quota, nome in ((1/5, "wave, 5 zampe, carico uniforme"), (1/3, "tripod uniforme / wave peggiore"),
                        (1/2, "zampa centrale del tripod / posteriori in salita")):
        row = []
        for r in (6, 10, 14):
            tau = m * quota * r
            row.append(f"r={r:2d} cm: {tau:4.1f} ({100*tau/STALL[0]:3.0f}%/{100*tau/STALL[1]:3.0f}%)")
        print(f"m={m} kg, quota {quota:.2f} ({nome}): " + " | ".join(row))
print("percentuali: della coppia di stallo pubblicata 9,4 / 13,0 kg.cm a 4,8 V")

print("\n== 4. Indice coppia/peso = stallo / massa  [cm]: braccio al quale UNA zampa regge tutto il peso allo stallo")
for nome, tau, m in (("SpiderPi Berkeley (LX-224HV)", 20.0, 2.4), ("rathore (AX-12A)", 15.3, 2.8),
                     ("Z.O.E. (ST3215 12 V)", 30.0, 5.0), ("hexapod-drl (simulato, 2 N.m)", 20.4, 2.33)):
    print(f"{nome:32s}: {tau/m:4.1f} cm")
for m in (1.5, 2.5, 3.5):
    print(f"Hexy HXT12K m={m} kg            : {STALL[0]/m:4.1f} - {STALL[1]/m:4.1f} cm")
for m in (2.5, 3.5):
    print(f"Hexy con ST3215 12 V m={m+0.2} kg   : {30/(m+0.2):4.1f} cm ; con LX-224HV: {20/(m+0.2):4.1f} cm")
