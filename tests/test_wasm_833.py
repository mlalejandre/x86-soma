#!/usr/bin/env python3
# SOMA_833_WASM: WebAssembly en el navegador. Prueba de fuente; el interprete y la API, en tests/test_web_wasm_833.c (anfitrion); de
# punta a punta, 'navegador wasm' en QEMU.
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


wa = lee("src/apps/web_js_wasm.c")
pre = lee("src/apps/web_js_prelude.h")
lib = lee("src/apps/web_js_lib.c")
mk = lee("Makefile")

ck("js_wasm_init(rt);" in lib, "el motor registra __wasm")
ck('bootinfo_disabled("wasm")' in wa, "soma.wasm=off lo quita (y WebAssembly queda undefined)")
ck("g.WebAssembly = WA;" in pre and "if (!W) { g.WebAssembly = undefined; return; }" in pre, "el prelude define WebAssembly encima de __wasm")
for n in ("instantiateStreaming", "compileStreaming", "CompileError", "LinkError", "RuntimeError", "class Memory", "class Table", "class Global"):
    ck(n in pre, "API: " + n)
ck('if (ea + (sz) > ms) TRAP(rt, "WebAssembly: acceso fuera de la memoria")' in wa, "cada acceso a memoria se comprueba")
ck("JS_STEP(rt)" in wa and wa.count("JS_STEP(rt)") >= 3, "los bucles y las llamadas cuentan como pasos del script (se cortan como JS)")
ck("js_check_stack(rt);" in wa and "#define WA_DEPTH 400" in wa, "recursion con tope y pila vigilada")
ck("WA_MAX_PAGES 1024u" in wa, "memoria lineal como mucho 64 MiB")
ck("SIMD relajado (relaxed-simd) no disponible" in wa, "un modulo con SIMD relajado es CompileError (la pagina puede caer a JS); el SIMD fijo, desde el 839")   # SOMA_839_WASM_SIMD
ck("$(BUILD)/web_js_wasm.o" in mk, "en el nucleo (motor sin aislar y aarch64)")
ck(re.search(r"volatile uint32_t sp0 = x->sp", wa) is not None, "una excepcion deja la pila de wasm como estaba")
print("test_wasm_833: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
