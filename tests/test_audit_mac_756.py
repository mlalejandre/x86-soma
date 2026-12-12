#!/usr/bin/env python3
"""SOMA_756_CI_MAC_GESTOR: tools/audit.py (mac_secciones_elf) avisa de una prueba del Makefile que compila un archivo con
secciones ELF en ensamblador (las fuentes de web_font.c) sin protegerla con "SE OMITE": en el Mac no ensambla y la CI se para.
Se prueba con un repositorio de mentira y, al final, con el de verdad (que tiene que estar limpio)."""
import os, sys, tempfile
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(RAIZ / "tools"))
import audit

fallos = n = 0
def ck(c, d):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("  FALLO", d)

with tempfile.TemporaryDirectory() as t:
    r = Path(t)
    (r / "src/apps").mkdir(parents=True); (r / "tests").mkdir()
    (r / "src/apps/web_font.c").write_text('#include "web_fontdata.h"\n')
    (r / "src/apps/otro.c").write_text('int x;\n')
    (r / "src/apps/rod.c").write_text('__asm__(".section .rodata\\n.previous");\n')
    (r / "tests/t_font.c").write_text('#include "web_fuentes_extra.h"\n')
    mk = "\n".join([
        'test:',
        '\t@echo "[prueba] mala"; $(HOST_CC) tests/a.c src/apps/web_font.c -o build/tests/mala && ./build/tests/mala',
        '\t@echo "[prueba] buena"; if $(HOST_CC) tests/a.c src/apps/web_font.c -o b; then ./b; else echo "== buena: SE OMITE"; fi',
        '\t@echo "[prueba] limpia"; $(HOST_CC) tests/a.c src/apps/otro.c -o b && ./b',
        '\t@echo "[prueba] partida"; $(HOST_CC) tests/a.c \\',
        '\t\tsrc/apps/rod.c -o b && ./b',
        '\t@echo "[prueba] t_font"; $(HOST_CC) tests/t_font.c -o b && ./b',
        '\t@echo "[prueba] parecido"; $(HOST_CC) tests/a.c src/apps/web_font.cc -o b && ./b',
        'fuzz:',
        '\t$(HOST_CC) src/apps/web_font.c -o f',
        ''])
    (r / "Makefile").write_text(mk)
    res = audit.mac_secciones_elf(r)
    nombres = sorted(m.split(":", 1)[0] for _, _, m in res)
    ck(nombres == ["mala", "partida", "t_font"], "avisa de mala, partida y t_font y de nada mas: %s" % nombres)
    lineas = {m.split(":", 1)[0]: i for _, i, m in res}
    ck(lineas.get("mala") == 2 and lineas.get("partida") == 5, "dice la linea donde empieza la prueba: %s" % lineas)
    ck(all(f == "Makefile" and "SE OMITE" in m for f, _, m in res), "el aviso dice que hacer")
    ck(any(x[2].startswith("mala") for x in audit.mac_check(r)), "mac_check (audit --strict) incluye el aviso")
    (r / "Makefile").unlink()
    ck(audit.mac_secciones_elf(r) == [], "sin Makefile no hay nada que mirar")

ck(audit.mac_secciones_elf(RAIZ) == [], "el Makefile de SOMA no tiene pruebas con secciones ELF sin proteger")

print("test_audit_mac_756: %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
