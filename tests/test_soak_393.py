#!/usr/bin/env python3
"""SOMA_393_PRUEBA_LARGA: la decision de tools/soak_check.py (analiza) con salidas de la serie fabricadas."""
import sys
sys.dont_write_bytecode = True                     # no deja tools/__pycache__ (revertir el parche deja el arbol identico)
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import soak_check as sc

ok = fallos = 0


def check(c, m):
    global ok, fallos
    ok += 1
    if not c:
        fallos += 1
        print("  FALLO: " + m)


def serie(usados, bloques, integ=None, extra=""):
    t = "[SOMA ready]\n"
    for r, (u, b) in enumerate(zip(usados, bloques)):
        t += f"[CMD] echo SOAK_RONDA {r}\nSOAK_RONDA {r}\n[CMD-FIN]\n[CMD] heap\nMemoria Usada:      {u} bytes\n"
        t += f"Bloques vivos:      {b} | Pico de uso: 1 KiB\nIntegridad:         {(integ or {}).get(r, 'OK')}\n[CMD-FIN]\n"
    return t + extra + "[CMD] echo SOAK_FIN\nSOAK_FIN\n"


K = 1024
plano = serie([30000 * K, 31000 * K] + [31500 * K] * 10, [1500, 1510] + [1520] * 10)
rc, inf = sc.analiza(plano, 12, 96, 24); check(rc == 0 and "SOAK: OK" in inf, "sin crecimiento en la segunda mitad: bien")
calienta = serie([30000 * K + i * 400 * K for i in range(6)] + [32400 * K] * 6, [1500 + 5 * i for i in range(6)] + [1530] * 6)
rc, inf = sc.analiza(calienta, 12, 96, 24); check(rc == 0, "lo que crece al principio (caches) no es fuga")
fuga = serie([30000 * K + i * 300 * K for i in range(12)], [1500] * 12)
rc, inf = sc.analiza(fuga, 12, 96, 24); check(rc == 1 and "fuga" in inf, "300 KiB por ronda: fuga")
fuga_b = serie([30000 * K] * 12, [1500 + 40 * i for i in range(12)])
rc, inf = sc.analiza(fuga_b, 12, 96, 24); check(rc == 1, "40 bloques por ronda: fuga")
rota = serie([30000 * K] * 12, [1500] * 12, integ={9: "FALLO"})
rc, inf = sc.analiza(rota, 12, 96, 24); check(rc == 1 and "integro" in inf, "integridad MAL en una ronda")
corr = serie([30000 * K] * 12, [1500] * 12, extra="KHEAP: CORRUPCION: cabecera invalida (bloque 0x1)\n")
rc, inf = sc.analiza(corr, 12, 96, 24); check(rc == 1, "KHEAP: CORRUPCION en la serie")
panico = plano.replace("SOAK_RONDA 7\n", "SOAK_RONDA 7\n!!! KERNEL PANIC: EXCEPCION CPU DETECTADA !!!\n")
rc, inf = sc.analiza(panico, 12, 96, 24); check(rc == 1 and "panico" in inf, "un panico es un fallo")
corta = serie([30000 * K] * 5, [1500] * 5)
rc, inf = sc.analiza(corta, 12, 96, 24); check(rc == 1 and "ronda 5" in inf, "si faltan rondas (colgado), fallo")
# SOMA_542_PRUEBA_DUENOS: una cache que va y viene entre rondas (el navegador, 4,4 MiB) no es fuga, aunque caiga en la ultima
va_y_viene = serie([22000 * K] * 4 + [22195 * K, 22195 * K, 26601 * K, 22195 * K, 22195 * K, 26601 * K, 22195 * K, 26601 * K],
                   [1590] * 12)
rc, inf = sc.analiza(va_y_viene, 12, 96, 24); check(rc == 0, "una cache que va y viene no es fuga")
fuga_osc = serie([30000 * K + (r * 300 + (4400 if r % 2 else 0)) * K for r in range(12)], [1500] * 12)
rc, inf = sc.analiza(fuga_osc, 12, 96, 24); check(rc == 1 and "fuga" in inf, "una fuga se ve aunque haya una cache que va y viene")
# SOMA_641_NUCLEO_96: la cache que se queda varias rondas seguidas (vista en la CI: baja dos rondas al principio de la segunda
# mitad y sube cuatro al final) tampoco es fuga con las 20 rondas de la CI; una fuga de 120 KiB por ronda si
larga = serie([20000 * K] * 10 + [22000 * K, 22000 * K, 26400 * K, 26400 * K, 22000 * K, 22000 * K, 26400 * K, 26400 * K, 26400 * K, 26400 * K], [1600] * 20)
rc, inf = sc.analiza(larga, 20, 96, 24); check(rc == 0, "una cache que se queda cuatro rondas al final no es fuga")
# SOMA_1017: medidas de verdad (23-12-2026): la cache se queda las siete ultimas rondas; y las mismas con una fuga encima
real = [59809, 55450, 59822, 55450, 59822, 61257, 56496, 60868, 60868, 60868, 60868, 60868, 56496] + [60868] * 7
rc, inf = sc.analiza(serie([v * K for v in real], [1623] * 20), 20, 96, 24); check(rc == 0, "una cache que se queda hasta el final no es fuga")
rc, inf = sc.analiza(serie([(v + 120 * i) * K for i, v in enumerate(real)], [1623] * 20), 20, 96, 24); check(rc == 1 and "fuga" in inf, "la misma con una fuga de 120 KiB por ronda: fuga")
fuga20 = serie([20000 * K + r * 120 * K for r in range(20)], [1600] * 20)
rc, inf = sc.analiza(fuga20, 20, 96, 24); check(rc == 1 and "fuga" in inf, "120 KiB por ronda en 20 rondas: fuga")
def con_marca(ronda):
    t = plano.replace("SOAK_RONDA %d\n[CMD-FIN]" % ronda, "SOAK_RONDA %d\n[CMD-FIN]\n  Imagenes: 2/2 ciclos | abierta +12 KiB | al final +81920 B  <- NO VUELVE" % ronda)
    return t.replace("[CMD] echo SOAK_RONDA %d\n" % (ronda + 1), "  Imagenes: 2/2 ciclos | abierta +12 KiB | al final +81920 B  <- NO VUELVE\n[CMD] echo SOAK_RONDA %d\n" % (ronda + 1))
rc, inf = sc.analiza(con_marca(8), 12, 96, 24); check(rc == 1 and "Imagenes (NO VUELVE)" in inf, "una marca de la prueba de ventanas en la segunda mitad es un fallo")
rc, inf = sc.analiza(con_marca(1), 12, 96, 24); check(rc == 0, "en la primera mitad (calentamiento) no cuenta")
check(sc.lee_heap("Memoria Usada:  12 bytes\nBloques vivos: 3 |\nIntegridad: OK") == (12, 3, "OK"), "lee_heap")
check(sc.lee_heap("nada") is None, "lee_heap sin datos")
print(f"test_soak_393: {ok} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
