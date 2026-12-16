#!/usr/bin/env python3
# SOMA_840_WEB_WORKERS: Web Workers y clonado estructurado. Prueba de fuente; el comportamiento, en tests/test_web_worker_840.c
# (anfitrion); de punta a punta, 'navegador worker' en QEMU.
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


wk = lee("src/apps/web_js_worker.c")
api = lee("src/apps/web_js_api.c")
dom = lee("src/apps/web_js_dom.c")
pre = lee("src/apps/web_js_prelude.h")
br = lee("src/apps/browser.c")
sh = lee("src/agent/shell_apps.c")
mk = lee("Makefile")

ck("$(BUILD)/web_js_worker.o" in mk, "web_js_worker.o en el nucleo")
ck("test_web_worker_840" in mk and "tests/test_worker_840.py" in mk, "las pruebas en el Makefile")
ck("js_worker_pump(&js->rt, now_ms, p.next, &p.ran)" in api, "wjs_pump bombea los workers fuera de la tarea de la pagina")
ck("js_worker_free_all(rt);" in api, "wjs_free libera sus workers")
ck("js->rt.wk_list != 0" in api, "wjs_has_timers cuenta los workers (jsrun sigue bombeando)")
ck("js_worker_init(rt);" in dom, "__wk antes del prelude")
ck("#define WK_MAX 8" in wk and "#define WK_COLA_MAX" in wk, "limites: workers vivos y bytes en cola")
ck("hr->task_ms = WK_TASK_MS;" in wk, "las tareas de un worker pueden durar mas")
ck("w->host.storage = wh_storage;" in wk and "w->host.get_cookie = wh_get_cookie;" in wk, "el worker no ve localStorage ni cookies")
ck("'window', 'document'" in wk, "en el worker no hay window ni document")
ck("g.importScripts = function" in wk, "importScripts")
ck("if (level == 2 && msg[0] == 'U' && wu_starts(msg, \"Uncaught\")" in wk, "un error sin atrapar del worker es un evento error en la pagina")
ck("Worker no esta soportado" not in pre, "Worker ya no es un stub que lanza")
for t in ("'M', id", "'S', id", "'D', id", "'R', id", "'B', id", "'T', id", "'V', id", "'E', id", "'L', id", "'W', id", "['r', seen.get(v)]"):
    ck(t in pre, "el clonado cubre " + t)
ck("hide(g, 'structuredClone'" in pre, "structuredClone usa el clonado de verdad")
ck("function separa(m)" in pre and ".transfer()" in pre, "lo transferido queda separado en el origen")
ck("function bytes(b) { if (b instanceof g.ArrayBuffer" in pre, "arreglo: new WebAssembly.Module(arrayBuffer)")
ck("W840:55,110,v,undefined,0" in br and "browser_worker_prueba" in sh, "'navegador worker' en QEMU")
print("test_worker_840: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
