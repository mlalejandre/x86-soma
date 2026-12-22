#!/usr/bin/env python3
# SOMA_822_PESTANAS: pestanas del navegador como en Chrome. Prueba de fuente; de punta a punta, 'navegador pestanas' en QEMU.
import os
import re
import sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ok = fallos = 0


def ck(cond, msg):
    global ok, fallos
    if cond:
        ok += 1
    else:
        fallos += 1
        print("FALLO:", msg)


def lee(r):
    with open(os.path.join(RAIZ, r), encoding="utf-8", errors="replace") as f:
        return f.read()


br = lee("src/apps/browser.c")
sh = lee("src/agent/shell_apps.c")
m = re.search(r"#define MAX_TABS (\d+)", br)
n = int(m.group(1)) if m else 0
ck(n >= 20, "hasta 20 pestanas (eran 6)")
ck(10 + n - 1 < 30 and 30 + n - 1 < 50, "los codigos de resalte de pestanas (10+i, 30+i) no se pisan con el de 'nueva' (50)")
ck("cerr_pon(s_tabs[i])" in br and "#define NC_MAX 10" in lee("src/apps/nav_cerradas.h"), "las cerradas se guardan (10)")   # SOMA_956: en nav_cerradas.h desde el 942
ck("tab_save(); cerr_pon(s_tabs[i]);" in br, "la de delante, con lo ultimo que se veia")
ck("if (k == 20 && keyboard_shift_held()) { q_push(J_REABRE" in br, "Ctrl+Mayus+T")
ck(br.find("q_push(J_REABRE") < br.find("if (k == 20) { q_push(J_NEWTAB"), "antes que Ctrl+T")
m = re.search(r"if \(keyboard_ctrl_held\(\) && s_ntabs > 1\) \{(.*?)\n    \}", br, re.S)
c = m.group(1) if m else ""
ck("k == 9" in c and "k == 29" in c and "k == 28" in c and "k >= '1' && k <= '8'" in c and "k == '9'" in c, "Ctrl+Tab, Ctrl+AvPag/RePag y Ctrl+1..9")
ck("enlace_en(p, dx, dy, u, sizeof u)" in br and "J_FONDO" in br, "Ctrl+clic en un enlace: pestana de fondo")
ck("wn_url_resolve(p->url, h, o, cap)" in br, "con la direccion completa (los enlaces relativos tambien)")
ck("CM_L_TAB" in br and "Abrir enlace en una pesta" in br, "boton derecho: abrir enlace en una pestana nueva")
m = re.search(r"case J_FONDO:(.*?)case J_SESION", br, re.S)
ck(m and "tab_inserta(pos, t)" in m.group(1) and "wp_navigate" not in m.group(1), "la de fondo no se carga hasta ir a ella")
ck("else if (t->url[0]) wp_navigate(s_pg, t->url, 0);" in br, "al ir a ella, se carga")
ck('#define SES_RUTA "/etc/navegador_sesion.txt"' in br and "ses_guarda();" in br and "ses_restaura()" in br, "la sesion se guarda y vuelve")
ck("t < e && t - u0 < 2048" in br, "una linea rota de la sesion se ignora")
ck("now - ses_ms > 2000" in br, "la sesion se guarda en el trabajador, como mucho cada 2 s y solo si cambia (ses_firma)")
ck("int estrecha = tabw < 76;" in br, "con muchas, solo el icono")
ck("browser_pest_prueba" in sh and "navegador pestanas" in sh, "la prueba de punta a punta")
print("test_pestanas_822: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
