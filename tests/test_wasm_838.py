#!/usr/bin/env python3
# SOMA_838_WASM_EXCEPCIONES: excepciones de WebAssembly. Prueba de fuente; el interprete contra V8, en tests/test_web_wasm_838.c
# (anfitrion); de punta a punta, 'navegador wasm' en QEMU.
import importlib.util
import os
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


wa = lee("src/apps/web_js_wasm.c")
pre = lee("src/apps/web_js_prelude.h")
br = lee("src/apps/browser.c")
mk = lee("Makefile")
casos = lee("tests/web_wasm_838_casos.h")

ck("case 13: {" in wa and "SOMA_838_WASM_EXCEPCIONES: etiquetas de excepcion" in wa, "seccion de etiquetas (13)")
ck("RANGO[14]" in wa, "la seccion 13 va entre memory y global en el orden de secciones")
for op, n in (("0x06", "try"), ("0x07", "catch"), ("0x19", "catch_all"), ("0x18", "delegate"), ("0x08", "throw"), ("0x09", "rethrow"),
              ("0x0A", "throw_ref"), ("0x1F", "try_table")):
    ck(("case %s" % op) in wa, "orden %s (%s)" % (n, op))
ck("static int atrapa(" in wa and "es_trampa(rt, exc)" in wa, "atrapa() no atrapa las trampas")
ck("x->depth = d_mio;" in wa, "al atrapar, la profundidad de llamadas vuelve a la de la funcion")
ck("k[cc->catu].sig = kn" in wa, "los catch de un try se encadenan (se intercalan con los de try anidados)")
ck("if (x->depth == 0) { x->sp = x->lp = 0;" in wa, "una pila que quedo de un script parado se tira")
ck("x->lab = (struct wlab *)js_alloc(rt," in wa, "las etiquetas guardan punteros (exc): memoria que el GC recorre")
ck("class Tag {" in pre and "class Exception {" in pre and "hide(W, '__xp', Exception.prototype);" in pre, "WebAssembly.Tag y WebAssembly.Exception")
ck("Tag: Tag, Exception: Exception" in pre, "en el objeto WebAssembly")
ck("|105,1003,2004,3006,55,508,4,103,18,12,5" in br, "'navegador wasm' prueba tambien las excepciones")
ck("test_web_wasm_838" in mk, "la prueba de anfitrion en el Makefile")
spec = importlib.util.spec_from_file_location("gen838", os.path.join(RAIZ, "tests", "gen_wasm_838.py"))
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
ck(("var A=new Uint8Array([%s]);" % ",".join(map(str, g.A))) in casos, "web_wasm_838_casos.h al dia con gen_wasm_838.py (modulo A)")
ck(("var B=new Uint8Array([%s]);" % ",".join(map(str, g.B))) in casos, "web_wasm_838_casos.h al dia con gen_wasm_838.py (modulo B)")
ck(casos.count("{ ") == len(g.CASOS_A) + len(g.CASOS_B) + len(g.CASOS_C), "un caso por cada uno del generador")
print("test_wasm_838: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
