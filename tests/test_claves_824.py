#!/usr/bin/env python3
# SOMA_824_CLAVES: contrasenas guardadas del navegador. Prueba de fuente; la logica en tests/test_web_claves_824.c; de punta a
# punta, tests/prueba_claves_824.py (con un sitio de la red en el anfitrion).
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
fs = lee("src/fs/fs.c")
ck('#define CL_RUTA "/etc/secreto/navegador_claves.txt"' in br, "en /etc/secreto: cifrado con el llavero y fuera del alcance de los agentes")
ck("/etc/secreto/" in fs, "(el VFS protege /etc/secreto)")
ck("if (!s_cl_ok) { clip_toast(" in br, "con el llavero cerrado no se escribe (se perderia lo guardado)")
ck("if (form) claves_captura(p, form);" in pg, "se captura al enviar (tambien form.submit() desde JavaScript)")
ck('if (!clave || !wu_starts(p->url, "http")) return;' in pg, "solo paginas de la red")
ck("wc_que_ofrecer" in br and "s_cl_of = q;" in br, "solo se ofrece si es nueva o distinta, y no en un sitio 'nunca'")
ck("memset(s_cl_of_k, 0, sizeof s_cl_of_k);" in br, "la copia de la contrasena se borra al responder")
ck("for (uint32_t i = 0; i < n; i++) b[i] = 0;" in br, "y el buffer del archivo tambien")
ck("cl_autollena(p);" in br and "W3C_AUTOLLENA" in br, "se rellena al cargar un sitio con cuenta guardada")
m = re.search(r"int wp_autollena\(.*?\n\}\n", pg, re.S)
ck(m and "if (!v || !v[0]) pw = n;" in m.group(0), "solo campos vacios (no pisa lo que escribio la persona)")
ck('"claves_web.html?quitar="' in br and "wc_quita_i" in br, "quitar desde su pagina")
ck("if (s_cl_of && (uint8_t)c == 27) { cl_responde(0); return; }" in br, "Esc: ahora no")
print("test_claves_824: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
