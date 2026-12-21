#!/usr/bin/env python3
# SOMA_930_GRABADORA: la Grabadora guarda y abre con el cuadro comun (926), y el cuadro se puede mover por su cabecera.
#  - Guardar abre el cuadro en modo guardar (Audio, con el siguiente "grab_N.wav" libre); micrec_save guarda en la ruta elegida
#    si esta dentro de la zona del usuario (acceso_ruta_ok), y si no, con el nombre automatico de siempre.
#  - Abrir... (boton de la lista, la tecla O o Ctrl+O) abre cualquier .wav.
#  - El cuadro: pulsar en la cabecera y arrastrar lo mueve (selector_arrastra), sin salirse de la ventana.
#  - selector_gen(): las ventanas que solo se repintan cuando cambia su version (gui_fotograma) la mezclan; sin ello el cuadro
#    no se veia al abrirlo en la Grabadora.
import re, sys
from pathlib import Path

R = Path(__file__).resolve().parent.parent
ok = fallos = 0
def ck(cond, msg):
    global ok, fallos
    if cond: ok += 1
    else: fallos += 1; print("FALLO: " + msg)
def lee(r): return (R / r).read_text(encoding="utf-8", errors="replace")

rec = lee("src/apps/recorder.c")
mic = lee("src/core/micrec.c")
sel = lee("src/ui/selector.c")
selh = lee("src/ui/selector.h")
gui = lee("src/ui/gui.c")

# la grabadora
i_inc = rec.find('#include "selector.h"')
i_x86 = rec.find("#ifdef __x86_64__")
ck(0 < i_inc < i_x86, "selector.h fuera de la parte solo x86 (tambien en aarch64)")
ck("static void do_save(void) { sel_abre_rec(1); }" in rec, "Guardar abre el cuadro")
ck('selector_abre(&g_selec, SEL_GUARDAR, "Guardar la grabaci' in rec and 'acceso_libre(dir, "grab_", ".wav"' in rec, "propone Audio y grab_N.wav")
ck('selector_abre(&g_selec, SEL_ABRIR, "Abrir una grabaci' in rec, "Abrir con el cuadro")
ck("c == 'o' || c == 'O' || c == 15" in rec, "la tecla O y Ctrl+O")
ck("inside(mx, my, L.lx + L.lw - 14 - 78, L.ly + 14, 78, 28)) { sel_abre_rec(0);" in rec, "el boton Abrir de la lista")
ck("micrec_save(ruta, used, sizeof used)" in rec, "guarda en la ruta elegida")
ck("if (selector_activo(&g_selec)) selector_dibuja(" in rec, "dibuja el cuadro encima")
m = re.search(r"uint32_t recorder_version\(void\)\n\{(.*?)\n\}", rec, re.S)
ck(m is not None and "selector_gen()" in m.group(1), "la version de la grabadora cuenta el cuadro")
ck("acceso_ruta_ok(path)" in mic, "micrec_save solo acepta rutas del usuario")
ck("recorder_mouse(" in gui and "!recorder_dialogo()" in gui, "el escritorio pasa el raton y Esc no aparta la ventana con el cuadro abierto")

# el cuadro se mueve
ck("int  selector_arrastra(struct selector *s, int32_t mx, int32_t my, int held);" in selh, "selector_arrastra declarado")
ck("uint32_t selector_gen(void);" in selh, "selector_gen declarado")
m = re.search(r"int selector_arrastra\(struct selector \*s, int32_t mx, int32_t my, int held\)\n\{(.*?)\n\}", sel, re.S)
a = m.group(1) if m else ""
ck("if (!held) { s->arr = 0; return 0; }" in a, "al soltar deja de seguir al raton")
ck("s->arr_ox + (mx - s->arr_mx)" in a and "++g_sel_gen" in a, "sigue al raton desde donde se pulso")
ck(sel.count("++g_sel_gen") >= 6, "cada cambio sube el contador")

apps = {"src/apps/doc_gui.c": "g_sel", "src/apps/hoja_gui.c": "g_sel", "src/apps/partitura_gui.c": "g_sel",
        "src/apps/m3d_gui.c": "g_selec", "src/apps/arc_gui.c": "g_selec", "src/apps/vpn_app.c": "g_selec"}
for f, v in apps.items():
    t = lee(f)
    ck("static uint32_t sel_ver930(void) { return selector_activo(&%s) ? selector_gen() * 31u + 1u : 0u; }" % v in t, f + ": el cuadro en la version")
    ck("return sel_ver930() + g_ver" in t, f + ": la version lo usa")
arr = 0
for f in ["src/apps/doc_gui.c", "src/apps/hoja_gui.c", "src/apps/partitura_dibujo.inc", "src/apps/m3d_gui.c",
          "src/apps/arc_gui.c", "src/apps/vpn_app.c", "src/apps/notepad.c", "src/apps/recorder.c"]:
    ok_f = "selector_arrastra(" in lee(f)
    ck(ok_f, f + ": llama a selector_arrastra")
ck("uint32_t selector_gen(void)" in lee("tests/stubs_selector.c") and "selector_arrastra" in lee("tests/stubs_selector.c"), "el doble de las pruebas")
ck("SOMA_930_GRABADORA" in rec and "SOMA_930" in sel, "marca del parche")
print("test_grabadora_930: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
