#!/usr/bin/env python3
"""SOMA_539_MEDIDA_BASE: prueba (sin QEMU) del analisis de tools/perfil_reposo.py con una salida de la consola serie inventada."""
import sys
sys.dont_write_bytecode = True                     # no deja tools/__pycache__ (revertir el parche deja el arbol identico)
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import perfil_reposo as p  # noqa: E402

PS0 = """TID   NOMBRE          ESTADO     TICKS      RSP
0     kernel_main     READY      1000       0x0188D9B0
1     idle            READY      900        0x8000FFB0
2     netd            SLEEP      100        0x8001FFA0
14    cmds            RUNNING    5          0x800DFFA0
"""
PS1 = """TID   NOMBRE          ESTADO     TICKS      RSP
0     kernel_main     READY      9000       0x0188D9B0
1     idle            READY      8900       0x8000FFB0
2     netd            SLEEP      420        0x8001FFA0
14    cmds            RUNNING    7          0x800DFFA0
21    svc             SLEEP      80         0x8010FB80
"""
RAM_ABIERTA = "--- Delta desde 'ram base' ---\nHuella            : +700 KiB\nHeap en uso       : +612 KiB\n"
RAM_CERRADA = "--- Delta desde 'ram base' ---\nHuella            : +0 KiB\nHeap en uso       : +9 KiB\n"
SERIE = ("arranque...\n[CMD] ram base\nRAM: linea base guardada.\n[CMD-FIN]\n[CMD] paint\n[CMD-FIN]\n"
         "[CMD] echo PERF_MIDE dibujar\nPERF_MIDE dibujar\n[CMD-FIN]\n"
         "[CMD] ps\n" + PS0 + "[CMD-FIN]\n[CMD] ps\n" + PS1 + "[CMD-FIN]\n"
         "[CMD] ram -v\n" + RAM_ABIERTA + "[CMD-FIN]\n[CMD] echo PERF_HECHO dibujar\n[CMD-FIN]\n"
         "[CMD] cerrar todo\n[CMD-FIN]\n[CMD] ram -v\n" + RAM_CERRADA + "[CMD-FIN]\n"
         "[CMD] echo PERF_CERRADO dibujar\n[CMD-FIN]\n"
         "[CMD] heap\nMemoria Usada:      2048000 bytes\nIntegridad:         OK\n[CMD-FIN]\n[CMD] echo PERF_FIN\nPERF_FIN\n[CMD-FIN]\n")


def main():
    fallos = 0

    def ok(c, msg):
        nonlocal fallos
        if not c:
            fallos += 1
            print("FALLO:", msg)

    t = p.ordenes(["vacio", "dibujar"], 8)
    ok("sleep" not in t, "las esperas deben ser @ms, no 'sleep' (retiene el cerrojo de la terminal)")
    ok("@8000" in t and "paint" in t and t.count("echo PERF_MIDE") == 2, "ordenes generadas")

    res, heap, integ = p.analiza_serie(SERIE, ["dibujar"], 8.0)
    r = res.get("dibujar")
    ok(r is not None, "escenario analizado")
    if r:
        # kernel_main 8000 + netd 320 + svc 80 en 8 s = 1050/s; ni idle ni cmds cuentan
        ok(abs(r["despertares_s"] - 1050.0) < 0.01, "despertares/s: %r" % r["despertares_s"])
        ok(r["hilos"][0] == ["kernel_main", 1000.0], "hilo que mas despierta: %r" % r["hilos"])
        ok(r["heap_abierta_kib"] == 612 and r.get("heap_cerrada_kib") == 9, "deltas de memoria: %r" % r)
    ok(heap == 2000 and integ == "OK", "monticulo final: %r %r" % (heap, integ))

    syms = [(0x1000, "a"), (0x2000, "b")]
    hl, top = p.reparto([(0x1500, 0, False), (0x2500, 0, False), (0x2600, 0, False), (0x1, 0, True), (0x9, 3, False)], syms)
    ok(abs(hl - 20.0) < 0.01, "%% en HLT: %r" % hl)
    ok(top[0] == ("b", 40.0) and ("<ring 3>", 20.0) in top, "reparto: %r" % top)

    print("test_perfil_539: %s" % ("OK" if not fallos else "%d FALLOS" % fallos))
    return 1 if fallos else 0


if __name__ == "__main__":
    raise SystemExit(main())
