#!/usr/bin/env python3
# SOMA_841_HILOS: SharedArrayBuffer, Atomics y memoria compartida de WebAssembly. Prueba de fuente; el comportamiento, en
# tests/test_web_hilos_841.c (anfitrion, con las atomicas de wasm contra V8); de punta a punta, 'navegador hilos' en QEMU.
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


at = lee("src/apps/web_js_atomics.c")
bi = lee("src/apps/web_js_bin.c")
wk = lee("src/apps/web_js_worker.c")
wa = lee("src/apps/web_js_wasm.c")
api = lee("src/apps/web_js_api.c")
pre = lee("src/apps/web_js_prelude.h")
br = lee("src/apps/browser.c")
mk = lee("Makefile")
casos = lee("tests/web_wasm_841_casos.h")

ck("$(BUILD)/web_js_atomics.o" in mk, "web_js_atomics.o en el nucleo")
ck("test_web_hilos_841" in mk and "tests/test_hilos_841.py" in mk, "las pruebas en el Makefile")
ck("struct wshared *js_sab_nuevo(" in bi and "if (shared) {" in bi, "SharedArrayBuffer en un bloque fuera del arena")
ck("for (uint32_t i = 0; i < rt->nsab; i++) if (rt->sab[i] == s) return;" in bi, "una referencia por motor")
ck("js_atomics_olvida(rt); js_sab_suelta_todo(rt);" in api, "wjs_free suelta sus esperas y sus bloques")
ck("if (rt->nsab) js_atomics_pump(rt);" in api, "los waitAsync se resuelven al bombear")
ck("Atomics.wait no se puede usar en el hilo principal" in at, "Atomics.wait en la pagina: TypeError")
ck("js_wk_sched(rt);" in at and "WAIT_TOPE_MS" in at, "una espera mueve a los demas y tiene tope")
ck("if (!hr->in_task)" in wk and "if (rt->wk_bombeo == 1)" in wk, "el bombeo nunca entra en un motor a mitad de tarea")
ck("now - rt->task_start < 3" in wk or "now < rt->task_start + 3" in wk,   # SOMA_858: sin desbordar si task_start va por delante
   "la ayuda a la espera activa solo desde una tarea larga")
ck("m->sh[i] = jb->blk; jb->blk->refs++;" in wk, "postMessage comparte el SharedArrayBuffer, no lo copia")
ck("static void atomica(" in wa and "case 0xFE: { uint32_t sub = ru32(&r); atomica(" in wa, "el interprete ejecuta 0xFE")
ck("acceso atomico desalineado" in wa and "wait sobre una memoria que no es compartida" in wa, "trampas de las atomicas")
ck("static struct wmem *mem_new_comp(" in wa and "mem_al_dia(rt, w);" in wa, "memoria compartida que crece en su sitio")
ck("if (f == 2) CERR(r->rt, \"WebAssembly: una memoria compartida necesita maximo\");" in wa, "shared sin maximo: CompileError")
ck("(!!w->blk != !!im->shared)" in wa, "importar una memoria compartida o no tiene que casar")
ck("'H', id" in pre and "'Y', id" in pre, "el clonado lleva SharedArrayBuffer y WebAssembly.Memory compartida")
ck("hide(g.Atomics, 'waitAsync'" in pre, "Atomics.waitAsync")
ck("g.crossOriginIsolated = false" in pre, "crossOriginIsolated como una pagina sin COOP/COEP")
ck("__blobTexto" in pre, "un Worker de un Blob arranca sin esperar a una promesa")
ck("W841:ok:77,function,1000" in br, "'navegador hilos' en QEMU")
spec = importlib.util.spec_from_file_location("gen841", os.path.join(RAIZ, "tests", "gen_wasm_841.py"))
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
ck(("var ATOM=new Uint8Array([%s]);" % ",".join(map(str, g.modulo())))[:1500] in casos.replace('" "', ''), "web_wasm_841_casos.h al dia con gen_wasm_841.py")
ck(len([o for o in g.OPS if o[0].startswith("a")]) == 63, "las 63 ordenes atomicas de memoria (0x10-0x4E)")
print("test_hilos_841: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
