#!/usr/bin/env python3
# SOMA_1025_MODOS: los modos asistido y autonomo del navegador, en la ventana. Prueba de fuente: lo que no se puede perder al tocarlo.
# De punta a punta: 'navegador modos' en QEMU (15 comprobaciones con un guion en lugar del modelo).
import re, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent; ok = mal = 0


def ck(c, m):
    global ok, mal
    if c: ok += 1
    else: mal += 1; print("FALLO:", m)


br = (R / "src/apps/browser.c").read_text(encoding="utf-8"); mo = (R / "src/apps/browser_modos.inc").read_text(encoding="utf-8"); sh = (R / "src/agent/shell_apps.c").read_text(encoding="utf-8")
f = lambda s, n: s[s.index(n):s.index("\n}\n", s.index(n))]
ck("{ ag_persona(type, c); return q_mete(type, a, b, c, s); }" in br, "todo lo que hace la persona pasa por ag_persona")
ck("q_push(" not in re.sub(r"/\*.*?\*/", "", mo, flags=re.S), "lo del agente entra por q_mete: no se para a si mismo")
ck(all(x in f(mo, "static void ag_persona(") for x in ("J_RATON", "J_KEY", "J_LOAD", "J_SWITCH", "J_CLOSE", "J_BACK")), "pulsar, escribir, ir a otra pagina y cambiar de pestana lo paran")
h = f(mo, "int browser_haz(")
ck("ag_contesta" not in h and "ag_contesta" not in sh and "ag_contesta" not in f(mo, "int browser_haz_soma("), "ninguna orden da un permiso: una orden la puede escribir un modelo")
ck(set(re.findall(r"(\w+)\([^;{}]*\)[^;{}]*\{[^}]*ag_contesta\(", mo)) <= {"ag_escrito", "ag_tarjeta_clic"} or "ag_contesta(r[k])" in f(mo, "static int ag_tarjeta_clic("), "el permiso lo da un clic en la tarjeta")
c = f(mo, "static int ag_sigue_ahi("); q = f(mo, "static int ag_pulsa_cosa("); n = mo[mo.index("case AGO_NUEVA_DE:"):]; n = n[:n.index("\n    }")]   # SOMA_1090_NAVEGA: la misma cuenta para pulsar y para abrir en otra pestana
ck(c.index("ag_mira(") < c.index("na_busca(") < c.index("na_riesgo(") < c.index("return 1;") and "return -1;" in c, "la cuenta: mirar otra vez, encontrar la misma cosa y volver a calcular el riesgo")
ck(q.index("ag_sigue_ahi(") < q.index("if (r != 1) return r;") < q.index("ag_pulsa(") and n.index("ag_sigue_ahi(") < n.index("if (r != 1) return r;") < n.index("ag_nueva("), "antes de pulsar o de abrir en otra pestana se hace esa cuenta")
ck("mouse_inject" not in mo and "fb_cursor" not in mo and "mouse_set_cursor" not in mo, "el puntero de SOMA no toca el del sistema")
ck("ag_parar();" in f(br, "void browser_close(void)") if "\n}\n" in br[br.index("void browser_close(void)"):] else False, "cerrar el navegador lo para")
ck("clip_aviso_urgente(" in f(mo, "static int ag_espera("), "si hace falta la persona, se avisa y queda en la campana")
print("test_modos_1025: %d bien, %d fallos" % (ok, mal)); sys.exit(1 if mal else 0)
