#!/usr/bin/env python3
# SOMA_839_WASM_SIMD: SIMD de WebAssembly. Prueba de fuente; las 236 ordenes contra V8, en tests/test_web_wasm_839.c (anfitrion);
# de punta a punta, 'navegador wasm' en QEMU.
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
br = lee("src/apps/browser.c")
mk = lee("Makefile")
casos = lee("tests/web_wasm_839_casos.h")

ck("static void simd(struct wex *x" in wa and "case 0xFD: { uint32_t sub = ru32(&r); simd(" in wa, "el interprete ejecuta 0xFD")
ck("static int simd_imm(uint32_t s)" in wa, "los inmediatos de cada orden SIMD se comprueban al compilar")
ck("i8x16.shuffle con un carril no valido" in wa and "carril SIMD no valido" in wa, "carriles fuera de rango: CompileError")
ck("SIMD relajado (relaxed-simd) no disponible" in wa, "SIMD relajado: CompileError")
ck("uint64_t *st, *hi;" in wa and "#define PUSH2(" in wa and "#define MUEVE(" in wa, "la mitad alta de los v128 (x->hi) viaja con cada valor")
ck(wa.count("MUEVE(") >= 5, "los resultados de bloques y saltos mueven tambien la mitad alta")
ck("PUSH2(x->st[base + i], x->hi[base + i])" in wa, "local.get copia el v128 entero")
ck("PUSH2(in->g[i]->v, in->g[i]->vh)" in wa, "global.get copia el v128 entero")
ck("x->hi[x->sp] = 0; x->st[x->sp++] = v_;" in wa, "un escalar deja la mitad alta a cero")
ck("un v128 no puede pasar a JavaScript" in wa and "un v128 no puede venir de JavaScript" in wa, "v128 hacia o desde JS: TypeError")
ck("case 0xFD: {                                                    /* SOMA_839: v128.const */" in wa, "v128.const en el valor inicial de una global")
ck("|S:161,5\")" in br, "'navegador wasm' prueba tambien SIMD")
ck("test_web_wasm_839" in mk and "tests/test_wasm_839.py" in mk, "las pruebas en el Makefile")
spec = importlib.util.spec_from_file_location("gen839", os.path.join(RAIZ, "tests", "gen_wasm_839.py"))
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
ck(("var SIMD=new Uint8Array([%s]);" % ",".join(map(str, g.modulo())))[:2000] in casos.replace('" "', ''), "web_wasm_839_casos.h al dia con gen_wasm_839.py")
subs = set(op[1] for op in g.OPS)
falta = [s for s in range(256) if g.__dict__.get("OPS") and s not in subs and s not in (154, 162, 165, 166, 175, 176, 178, 179, 180, 187, 194, 197, 198, 207, 208, 210, 211, 212, 226, 238)]
ck(not falta, "el generador prueba las 236 ordenes (faltan: %s)" % falta)
print("test_wasm_839: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
