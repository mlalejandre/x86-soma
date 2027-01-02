#!/usr/bin/env python3
# SOMA_1644_BANCO_DICTADO: que el banco de pruebas del dictado cuente bien: normalizar, numeros en letra y los tres tipos de error.
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools"))
import banco_dictado as b

n = f = 0
def es(a, c, que):
    global n, f
    n += 1
    if a != c:
        f += 1; print(f"FALLO {que}: {a!r}, se esperaba {c!r}")

for v, t in ((0, "cero"), (16, "dieciseis"), (21, "veintiuno"), (42, "cuarenta y dos"), (100, "cien"), (115, "ciento quince"), (1000, "mil"), (2023, "dos mil veintitres"),
             (12500, "doce mil quinientos"), (1000000, "un millon"), (1605, "mil seiscientos cinco")):
    es(b.numero(v), t, f"numero {v}")
ig = lambda x, y, q: es(b.normaliza(x), b.normaliza(y), q)
ig("Apunta 42 euros.", "apunta cuarenta y dos euros", "cifras y letras")
ig("un 8% m\u00e1s, 12.500 \u20ac", "un ocho por ciento m\u00e1s, doce mil quinientos euros", "tanto por ciento y miles")
ig("a las 11:30", "a las once y media", "horas"); ig("a las 7:15", "a las siete y cuarto", "cuartos")
ig("doscientas cinco unidades y 200 m\u00e1s", "205 unidades y doscientos m\u00e1s", "genero de las centenas")
es(b.normaliza("\u00bfEl ni\u00f1o, aqu\u00ed?"), ["el", "ni\u00f1o", "aqui"], "signos, acentos y enie")
e = b.error("uno dos tres cuatro cinco", "uno dos cuatro cinco seis")
es((e["pal"], e["camb"] + e["omit"] + e["inv"]), (5, 2), "una omitida y una de mas"); es((e["omit"], e["inv"]), (1, 1), "repartidas")
e = b.error("hola que tal", ""); es((e["camb"], e["omit"], e["inv"]), (0, 3, 0), "todo omitido")
e = b.error("", "subtitulos de la comunidad"); es((e["pal"], e["inv"]), (0, 4), "todo inventado")
c = b.lee_corpus(); es(len(c) >= 60, True, "al menos 60 textos"); es(len({x[0] for x in c}), len(c), "claves sin repetir")
es({x[1] for x in c}, set(b.GRUPOS), "los cuatro grupos"); es(all(t in {x[0] for x in c} for t in b.TEXTOS_VARIANTES), True, "los textos con variantes existen")
print(f"[banco del dictado 1644] {n} comprobaciones, {f} fallos")
sys.exit(1 if f else 0)
