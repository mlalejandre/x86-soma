#!/usr/bin/env python3
# SOMA_826_PDF: Guardar como PDF en el navegador. Prueba de fuente; de punta a punta: 'navegador pdf' en QEMU.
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
pg = lee("src/apps/web_page.c")
ws = lee("src/user/websvc.c")
r3 = lee("src/arch/x86_64/web_r3.c")
m = re.search(r"int wp_imprime\(.*?\n\}\n", pg, re.S)
c = m.group(0) if m else ""
ck("wp_set_viewport(p, vw0, vh0); p->sy = sy0;" in c, "al acabar, la pagina vuelve a su ancho y a donde estaba")
ck("wl_paint(p->lay, 0, 0, ancho, alto, 0, i * alto);" in c, "cada hoja, su trozo de la pagina")
ck("w <= 2400 && h <= 3400" in ws, "el motor no acepta medidas sin sentido")
ck("g_blob_len != (uint32_t)ancho * (uint32_t)alto * 4u" in r3, "el nucleo comprueba que los pixeles cuadran con las medidas")
ck("#define PDF_W 794" in br and "#define PDF_H 1123" in br and "595, 842" in br, "A4: 794 x 1123 px a 96 ppp, 595 x 842 puntos")
ck("for (int i = 0; i < 60 && ok; i++)" in br, "como mucho 60 hojas")
ck("if (vfs_size(o) < 0) return;" in br, "sin pisar otro archivo (Nombre (2).pdf)")
ck("case J_IMPRIME: s_job_busy = 1; pdf_guarda(p);" in br, "lo hace el hilo trabajador")
ck("(k == 16 || k == 'p' || k == 'P') && keyboard_ctrl_held() && !s_url_focus" in br, "Ctrl+P")
ck("CM_PDF" in br and "Guardar como PDF" in br, "y en el menu del boton derecho")
print("test_pdf_826: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
