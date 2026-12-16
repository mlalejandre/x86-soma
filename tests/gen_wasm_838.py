#!/usr/bin/env python3
# SOMA_838_WASM_EXCEPCIONES: genera los modulos de prueba de las excepciones de WebAssembly (try/catch/delegate/rethrow de la
# propuesta antigua y try_table/throw_ref con exnref) con un ensamblador minimo, los ejecuta en Node (V8) y escribe
# tests/web_wasm_838_casos.h con los bytes y lo que dio V8. test_web_wasm_838.c compara SOMA contra eso.
#   python3 tests/gen_wasm_838.py [ruta de node]
import os, subprocess, sys

def leb(n):
    out = bytearray()
    while True:
        b = n & 0x7F; n >>= 7
        if n: out.append(b | 0x80)
        else: out.append(b); return bytes(out)
def sleb(n):
    out = bytearray()
    while True:
        b = n & 0x7F; n >>= 7
        if (n == 0 and not b & 0x40) or (n == -1 and b & 0x40): out.append(b); return bytes(out)
        out.append(b | 0x80)
def vec(items): return leb(len(items)) + b"".join(items)
def name(s): return leb(len(s)) + s.encode()
def sec(i, body): return bytes([i]) + leb(len(body)) + body

I32, I64, F64, EXN, VOID = 0x7F, 0x7E, 0x7C, 0x69, 0x40
def i32(v): return b"\x41" + sleb(v)
def i64(v): return b"\x42" + sleb(v)
def F64C(v): import struct; return b"\x44" + struct.pack("<d", v)
def lg(i): return b"\x20" + leb(i)
def ls(i): return b"\x21" + leb(i)
def call(i): return b"\x10" + leb(i)
def throw(t): return b"\x08" + leb(t)
def rethrow(d): return b"\x09" + leb(d)
def try_(bt): return b"\x06" + bytes([bt])
def catch(t): return b"\x07" + leb(t)
CATCH_ALL, END, ELSE, DROP, UNREACH, ADD, MUL, RET, THROW_REF = b"\x19", b"\x0b", b"\x05", b"\x1a", b"\x00", b"\x6a", b"\x6c", b"\x0f", b"\x0a"
def delegate(d): return b"\x18" + leb(d)
def block(bt): return b"\x02" + (bytes([bt]) if bt < 0x80 else sleb(bt - 0x100))
def blockt(ti): return b"\x02" + sleb(ti)
def loop(bt): return b"\x03" + bytes([bt])
def if_(bt): return b"\x04" + bytes([bt])
def br(d): return b"\x0c" + leb(d)
def br_if(d): return b"\x0d" + leb(d)
def try_table(bt, clauses):   # clauses: (kind, tag|None, label)
    out = b"\x1f" + bytes([bt]) + leb(len(clauses))
    for k, t, l in clauses: out += bytes([k]) + (leb(t) if k < 2 else b"") + leb(l)
    return out

def module(types, imports, funcs, tags, exports):
    """types: [(params, results)], imports: [(mod, name, kind, x)], funcs: [(type, locals, code)], tags: [type], exports: [(name, kind, idx)]"""
    t = vec([b"\x60" + vec([bytes([p]) for p in ps]) + vec([bytes([r]) for r in rs]) for ps, rs in types])
    im = []
    for mod, nm, kind, x in imports:
        im.append(name(mod) + name(nm) + bytes([kind]) + (leb(x) if kind == 0 else b"\x00" + leb(x)))
    out = b"\x00asm\x01\x00\x00\x00" + sec(1, t)
    if im: out += sec(2, vec(im))
    out += sec(3, vec([leb(f[0]) for f in funcs]))
    if tags: out += sec(13, vec([b"\x00" + leb(x) for x in tags]))
    out += sec(7, vec([name(n) + bytes([k]) + leb(i) for n, k, i in exports]))
    bodies = []
    for _, locs, code in funcs:
        lv = vec([leb(n) + bytes([ty]) for n, ty in locs])
        b = lv + code + END
        bodies.append(leb(len(b)) + b)
    out += sec(10, vec(bodies))
    return out

# ---------------------------------------------------------------- A: la propuesta antigua (try/catch/catch_all/delegate/rethrow)
# tipos: 0 (i32)->()  1 ()->i32  2 (i32)->i32  3 ()->()  4 (i32,i64,f64)->()  5 (i32,i32)->i32
# importaciones: func 0 = env.js (i32)->()  ; tag 0 = env.tj (i32)
# etiquetas propias: 1 (i32), 2 (), 3 (i32,i64,f64)
TY = [([I32], []), ([], [I32]), ([I32], [I32]), ([], []), ([I32, I64, F64], []), ([I32, I32], [I32])]
F_LANZA, F_HONDO = 1, 2   # indices (despues de la importada)
A_FUNCS = [
    (0, [], lg(0) + throw(1)),                                                                    # 1 lanza(x): throw t1 x
    (5, [], lg(0) + if_(VOID) + lg(1) + throw(1) + END + lg(0) + i32(1) + b"\x6b" + lg(1) + call(F_HONDO)),   # 2 hondo(n, v): n? hondo(n-1, v) : throw v
    (2, [], try_(I32) + lg(0) + call(F_LANZA) + i32(-1) + catch(1) + i32(100) + ADD + END),            # 3 basico
    (1, [], try_(I32) + throw(2) + i32(0) + CATCH_ALL + i32(7) + END),                                # 4 todo
    (2, [], try_(I32) + try_(I32) + lg(0) + throw(1) + catch(2) + i32(1) + END + catch(1) + i32(1000) + ADD + END),  # 5 anidado
    (2, [], try_(I32) + try_(VOID) + lg(0) + throw(1) + catch(1) + DROP + rethrow(0) + END + i32(0) + catch(1) + i32(2000) + ADD + END),  # 6 relanza
    (2, [], try_(I32) + try_(I32) + lg(0) + throw(1) + delegate(0) + catch(1) + i32(3000) + ADD + END),  # 7 delega
    (2, [], try_(I32) + block(I32) + try_(I32) + lg(0) + throw(1) + delegate(0) + END + catch(1) + i32(4000) + ADD + END),  # 8 delega al bloque
    (2, [], try_(I32) + i32(50) + lg(0) + call(F_HONDO) + catch(1) + END),                  # 9 profundo: hondo(50, x)
    (2, [], try_(I32) + lg(0) + call(0) + i32(0) + CATCH_ALL + i32(55) + END),                         # 10 js: la excepcion de JS
    (1, [], try_(I32) + UNREACH + CATCH_ALL + i32(1) + END),                                          # 11 trampa (no se atrapa)
    (2, [(2, I32)], loop(VOID) + try_(VOID) + lg(1) + throw(1) + catch(1) + lg(2) + ADD + ls(2) + END
         + lg(1) + i32(1) + ADD + ls(1) + lg(1) + lg(0) + b"\x48" + br_if(0) + END + lg(2)),          # 12 bucle: suma 0..n-1 atrapando
    (2, [], lg(0) + throw(1) + i32(0)),                                                             # 13 sale: sin atrapar
    (2, [(1, I64), (1, F64)], try_(I32) + lg(0) + i64(-5) + F64C(2.5) + throw(3) + i32(0)
         + catch(3) + ls(2) + ls(1) + lg(1) + b"\xa7" + ADD + lg(2) + b"\xaa" + ADD + END),                 # 14 varios: x + wrap(-5) + trunc(2.5)
    (2, [], try_(I32) + lg(0) + throw(0) + i32(0) + catch(0) + i32(9) + MUL + END),                   # 15 importada: atrapa la etiqueta de JS
    (0, [], lg(0) + throw(0)),                                                                    # 16 lanzaj: lanza la etiqueta de JS
    (2, [], try_(I32) + try_(I32) + lg(0) + throw(1) + CATCH_ALL + rethrow(0) + END + catch(1) + i32(1) + ADD + END),   # 17 catch_all + rethrow
    (2, [], try_(I32) + lg(0) + throw(1) + catch(1) + try_(I32) + i32(5) + throw(1) + catch(1) + END + ADD + END),       # 18 throw dentro de catch
    (2, [], try_(I32) + lg(0) + throw(1) + i32(0) + catch(2) + try_(VOID) + i32(1) + throw(1) + catch(1) + DROP + END + i32(-1)
         + catch(1) + i32(500) + ADD + END),                                                         # 19 intercalado: los catch de dos try mezclados
]
A = module(TY, [("env", "js", 0, 0), ("env", "tj", 4, 0)], A_FUNCS, [0, 3, 4],
           [("basico", 0, 3), ("todo", 0, 4), ("anidado", 0, 5), ("relanza", 0, 6), ("delega", 0, 7), ("delegab", 0, 8), ("profundo", 0, 9),
            ("js", 0, 10), ("trampa", 0, 11), ("bucle", 0, 12), ("sale", 0, 13), ("varios", 0, 14), ("importada", 0, 15), ("lanzaj", 0, 16),
            ("todor", 0, 17), ("dentro", 0, 18), ("intercalado", 0, 19), ("t1", 4, 1), ("t3", 4, 3)])

# ---------------------------------------------------------------- B: try_table / throw_ref (exnref)
# tipos: 0 (i32)->i32  1 ()->i32  2 (i32)->()
TB = [([I32], [I32]), ([], [I32]), ([I32], [])]
B_FUNCS = [
    (2, [], lg(0) + i32(5) + b"\x4a" + if_(VOID) + lg(0) + i32(2) + MUL + throw(0) + END),           # 0 quizas(x): x>5 -> throw t0 2x
    (0, [], block(I32) + try_table(I32, [(0, 0, 0)]) + lg(0) + call(0) + lg(0) + END + i32(100) + ADD + END),   # 1 tt
    (1, [], block(VOID) + try_table(VOID, [(2, None, 0)]) + i32(3) + throw(0) + END + i32(1) + RET + END + i32(2)),   # 2 todo
    (0, [(1, EXN)], block(EXN) + try_table(VOID, [(3, None, 0)]) + lg(0) + throw(0) + END + b"\xd0\x69" + END + ls(1)
         + block(I32) + try_table(VOID, [(0, 0, 0)]) + lg(1) + THROW_REF + END + i32(-1) + END + i32(7) + ADD),   # 3 ref: catch_all_ref y throw_ref
    (1, [(1, I32)], loop(VOID) + lg(0) + i32(1) + ADD + ls(0) + lg(0) + i32(5) + b"\x48" + if_(VOID)
         + try_table(VOID, [(2, None, 1)]) + i32(0) + throw(0) + END + END + END + lg(0)),             # 4 bucle: catch_all al loop
    (0, [], try_table(VOID, [(0, 0, 0)]) + lg(0) + call(0) + END + i32(-7)),                        # 5 funcion: catch al bloque de la funcion
    (0, [], block(I32) + try_table(VOID, [(0, 1, 0)]) + lg(0) + call(0) + END + i32(-1) + END),          # 6 otra: t1 no casa, sale
    (1, [], block(VOID) + try_table(VOID, [(2, None, 0)]) + UNREACH + END + i32(1) + RET + END + i32(2)),   # 7 trampa
]
B = module(TB, [], B_FUNCS, [2, 2], [("tt", 0, 1), ("todo", 0, 2), ("ref", 0, 3), ("bucle", 0, 4), ("funcion", 0, 5), ("otra", 0, 6), ("trampa", 0, 7), ("t0", 4, 0)])

# ---------------------------------------------------------------- C: errores de compilacion
C_MALOS = {
    "catch_sin_try": module([([], [])], [], [(0, [], catch(0) + END)], [0], []),
    "etiqueta_con_resultado": module([([], [I32])], [], [(0, [], i32(1))], [0], []),
    "delegate_sin_try": module([([], [])], [], [(0, [], block(VOID) + delegate(0))], [0], []),
}

JS_A = ("var logs=[]; var TJ=new WebAssembly.Tag({parameters:['i32']});"
        "var IMP={env:{js:function(x){throw new Error('desde js '+x)},tj:TJ}};"
        "var e=new WebAssembly.Instance(new WebAssembly.Module(A),IMP).exports;")
CASOS_A = [
    "e.basico(5)", "e.todo()", "e.anidado(3)", "e.relanza(4)", "e.delega(6)", "e.delegab(8)", "e.profundo(77)+','+e.profundo(78)",
    "e.js(1)", "var r_='-';try{e.trampa()}catch(x){r_=x instanceof WebAssembly.RuntimeError}r_", "e.bucle(10)",
    "var r_='-';try{e.sale(9)}catch(x){r_=(x instanceof WebAssembly.Exception)+','+x.is(e.t1)+','+x.is(e.t3)+','+x.getArg(e.t1,0)}r_",
    "e.varios(40)", "e.importada(6)",
    "var r_='-';try{e.lanzaj(11)}catch(x){r_=x.is(TJ)+','+x.getArg(TJ,0)}r_",
    "e.todor(20)", "e.dentro(1)", "e.intercalado(8)",
    "WebAssembly.Module.exports(new WebAssembly.Module(A)).filter(function(x){return x.kind==='tag'}).map(function(x){return x.name}).join()",
    "WebAssembly.Module.imports(new WebAssembly.Module(A)).map(function(x){return x.name+':'+x.kind}).join()",
    "var x=new WebAssembly.Exception(TJ,[3]); (x instanceof WebAssembly.Exception)+','+x.getArg(TJ,0)+','+x.is(TJ)+','+x.is(e.t1)",
    "var r_='-';try{new WebAssembly.Instance(new WebAssembly.Module(A),{env:{js:function(){},tj:new WebAssembly.Tag({parameters:['i64']})}})}catch(x){r_=x.name}r_",
    "var r_='-';try{new WebAssembly.Instance(new WebAssembly.Module(A),{env:{js:function(){},tj:5}})}catch(x){r_=x.name}r_",
    "var I2=new WebAssembly.Instance(new WebAssembly.Module(A),{env:{js:function(x){throw new WebAssembly.Exception(TJ,[x*3])},tj:TJ}}).exports;"
    "I2.js(4)+','+I2.basico(1)",
    "var I3=new WebAssembly.Instance(new WebAssembly.Module(A),{env:{js:function(x){throw new WebAssembly.Exception(TJ,[x*3])},tj:TJ}}).exports;"
    "var r_='-';try{I3.lanzaj(4)}catch(x){r_=x.getArg(TJ,0)}r_+','+I3.importada(2)",
    "for(var k=0,s=0;k<200;k++)s+=e.profundo(k);s+','+e.basico(2)",
    "var r_='-';try{e.sale(1)}catch(x){r_=1}e.relanza(2)+','+e.bucle(3)",
    "var r_='-';try{new WebAssembly.Exception(TJ,[1,2])}catch(x){r_=x.name}r_",
    "var r_='-';try{new WebAssembly.Exception(TJ,[1]).getArg(e.t1,0)}catch(x){r_=x.name}r_",
    "JSON.stringify(e.t3.type ? e.t3.type() : {parameters:['i32','i64','f64']})",
]
JS_B = "var e=new WebAssembly.Instance(new WebAssembly.Module(B)).exports;"
CASOS_B = [
    "e.tt(3)+','+e.tt(9)", "e.todo()", "e.ref(5)", "e.bucle()", "e.funcion(2)+','+e.funcion(8)",
    "var r_='-';try{e.otra(9)}catch(x){r_=x.is(e.t0)+':'+x.getArg(e.t0,0)}r_+','+e.otra(1)",
    "var r_='-';try{e.trampa()}catch(x){r_=x.name}r_",
]
CASOS_C = ["var r_='';" + "".join("try{new WebAssembly.Module(new Uint8Array([%s]));r_+='ok,'}catch(x){r_+=x.name+','}" % ",".join(map(str, m)) for m in C_MALOS.values()) + "r_",
           "WebAssembly.validate(new Uint8Array([%s]))" % ",".join(map(str, A))]

def node_eval(pre, casos, nodebin):
    prog = pre + "var __o=[];" + "".join("try{__o.push(String(eval(%s)))}catch(__x){__o.push('EXC '+__x)}" % repr(c).replace("\\'", "\\u0027") for c in casos) + "console.log(JSON.stringify(__o));"
    r = subprocess.run([nodebin, "--experimental-wasm-exnref", "-e", prog], capture_output=True, text=True)
    if r.returncode: sys.exit("node: " + r.stderr)
    import json
    return json.loads(r.stdout)

def cstr(s): return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'
def main():
    nodebin = sys.argv[1] if len(sys.argv) > 1 else "/opt/node22/bin/node"
    da = "var A=new Uint8Array([%s]);" % ",".join(map(str, A))
    db = "var B=new Uint8Array([%s]);" % ",".join(map(str, B))
    ra = node_eval(da + JS_A, CASOS_A, nodebin); rb = node_eval(db + JS_B, CASOS_B, nodebin); rc = node_eval(da, CASOS_C, nodebin)
    out = ["/* SOMA_838_WASM_EXCEPCIONES: generado por tests/gen_wasm_838.py (no tocar a mano); lo esperado es lo que dio Node %s (V8) */"
           % subprocess.run([nodebin, "--version"], capture_output=True, text=True).stdout.strip()]
    out.append("static const char MOD_A[] = %s;" % cstr(da)); out.append("static const char MOD_B[] = %s;" % cstr(db))
    out.append("#define PRE_A %s" % cstr(JS_A)); out.append("#define PRE_B %s" % cstr(JS_B))
    for nm, pre, casos, res in (("CASOS_A", "PRE_A ", CASOS_A, ra), ("CASOS_B", "PRE_B ", CASOS_B, rb), ("CASOS_C", "", CASOS_C, rc)):
        out.append("static const struct tc %s[] = {" % nm)
        for c, r in zip(casos, res): out.append("    { %s%s, 0, %s }," % (pre, cstr(c), cstr(r)))
        out.append("};")
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), "web_wasm_838_casos.h")
    open(p, "w").write("\n".join(out) + "\n")
    for c, r in zip(CASOS_A + CASOS_B + CASOS_C, ra + rb + rc): print("%-60.60s -> %s" % (c, r))

if __name__ == "__main__":
    main()
