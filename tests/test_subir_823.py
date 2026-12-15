#!/usr/bin/env python3
# SOMA_823_SUBIR: subir archivos desde el navegador (<input type=file>). Prueba de fuente; de punta a punta: 'navegador subir' en
# QEMU (pagina local) y tests/prueba_subir_823.py (pagina de la red, con un servidor en el anfitrion que mira lo que llega).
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


pg = lee("src/apps/web_page.c")
r3 = lee("src/arch/x86_64/web_r3.c")
br = lee("src/apps/browser.c")
abi = lee("src/core/web_r3_abi.h")
js = lee("src/apps/web_js_dom.c")
lay = lee("src/apps/web_layout.c")

ck("La seleccion de archivos no esta soportada" not in pg, "ya no dice que no se puede")
ck("p->pide_archivo = a; p->pide_seq++;" in pg, "el clic en el campo lo pide a la interfaz")
ck("wu_streq(tl, \"file\")) add_archivos(q, n, name, multipart, boundary);" in pg, "al enviar, los archivos")
m = re.search(r"static void add_archivos\(.*?\n\}\n", pg, re.S)
c = m.group(0) if m else ""
ck("filename=" in c and "Content-Type: " in c and "wb_addn(q, dat, len)" in c, "multipart: nombre, tipo y el contenido tal cual (binario)")
ck("add_pair(q, name, nom, 0, boundary)" in c, "sin multipart, solo el nombre (Chrome igual)")
ck("sub_olvida(p->doc); wd_free(p->doc);" in pg, "se olvidan con el documento")
ck("W3C_SET_FILES," in abi and abi.find("W3C_SEL_TEXT,") < abi.find("W3C_SET_FILES,"), "orden nueva, al final")
st = abi[abi.find("struct w3_state {"):]
ck(st.find("pide_seq") < st.find("char     url[4096]"), "pide_seq dentro de lo que cuenta state_hash")
ck("if (!is_pem && !g_local_ok && !elegida) return -1;" in r3, "una pagina de la red solo lee lo que la persona eligio")
ck("if (op == W3C_NAVIGATE) g_nelegidas = 0;" in r3, "y se olvida al ir a otra pagina")
ck("web_r3_permite(u);" in br, "la interfaz permite justo lo elegido")
ck("case P_FILES: {" in js and "\"size\"" in js and "\"type\"" in js, "input.files con nombre, tamano y tipo")
ck("Ning\\303\\272n archivo seleccionado" in lay and "Elegir archivo" in lay, "el campo en espanol, con lo elegido")
ck("static int pk_acepta(const char *nom)" in br and "image/*" in br, "el selector respeta accept")
ck("case J_PKDIR: if (j->s) pk_lista(j->s); break;" in br, "la carpeta la lee el hilo trabajador (nunca el escritorio)")
ck("if (pk_click(mx, my, wx, wy, ww, wh)) return 0;" in br, "el selector es modal")
ck("if (!wu_streq(d, s_pk_dir) && !wu_streq(d, \"/\")) pk_va(d);" in br, "no se sube a la raiz del sistema")
ck("MIX(s_pk_open); MIX(s_pk_gen);" in br, "entra en la huella del dibujo")
print("test_subir_823: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
