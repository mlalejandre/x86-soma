#!/usr/bin/env python3
# SOMA_839_WASM_SIMD: genera el modulo de prueba de SIMD (v128): una funcion por orden 0xFD que lee sus operandos de la memoria
# (0..80) y deja el resultado en 32. Lo ejecuta en Node (V8) con 48 entradas por orden (al azar y valores limite de cada tipo de
# carril) y escribe tests/web_wasm_839_casos.h con un resumen (FNV-1a) de lo que dio V8 en cada orden. test_web_wasm_839.c
# ejecuta el mismo JS en SOMA y compara orden por orden. Los NaN que salen de una operacion flotante se comparan como NaN (wasm
# deja libre su carga util; V8 da cosas distintas en x86 y en ARM).
#   python3 tests/gen_wasm_839.py [ruta de node]
import importlib.util
import json
import os
import subprocess
import sys

AQUI = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("gen838", os.path.join(AQUI, "gen_wasm_838.py"))
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
leb, vec, name, sec, i32, END = g.leb, g.vec, g.name, g.sec, g.i32, g.END

def fd(s): return b"\xfd" + leb(s)
def ma(off=0): return b"\x00" + leb(off)          # memarg: alineacion 0, desplazamiento
def vload(addr): return i32(addr) + fd(0) + ma()
def vstore(): return fd(11) + ma()
LD = {"i32": b"\x28", "i64": b"\x29", "f32": b"\x2a", "f64": b"\x2b"}
STO = {"i32": b"\x36", "i64": b"\x37", "f32": b"\x38", "f64": b"\x39"}

# (nombre, sub, clase, extra, carriles del resultado para los NaN: 'f32', 'f64' o '')
OPS = []
def add(subs, clase, flt=""):
    for s in subs: OPS.append(("s%d" % s, s, clase, None, flt))
F32R = set([94, 103, 104, 105, 106, 224, 225, 227] + list(range(228, 236)) + [250, 251])
F64R = set([95, 116, 117, 122, 148, 236, 237, 239] + list(range(240, 248)) + [254, 255])
def flt(s): return "f32" if s in F32R else "f64" if s in F64R else ""
BIN = [14] + list(range(35, 77)) + [78, 79, 80, 81, 101, 102] + list(range(110, 116)) + [118, 119, 120, 121, 123, 130, 133, 134] + \
    list(range(142, 148)) + [149, 150, 151, 152, 153, 155, 156, 157, 158, 159, 174, 177] + list(range(181, 187)) + [188, 189, 190, 191, 206, 209] + \
    list(range(213, 224)) + list(range(228, 236)) + list(range(240, 248))
UN = [77, 94, 95, 96, 97, 98, 103, 104, 105, 106, 116, 117, 122, 124, 125, 126, 127, 128, 129, 135, 136, 137, 138, 148, 160, 161,
      167, 168, 169, 170, 192, 193, 199, 200, 201, 202, 224, 225, 227, 236, 237, 239] + list(range(248, 256))
SHIFT = [107, 108, 109, 139, 140, 141, 171, 172, 173, 203, 204, 205]
TEST = [83, 99, 100, 131, 132, 163, 164, 195, 196]
for s in BIN: OPS.append(("s%d" % s, s, "bin", None, flt(s)))
for s in UN: OPS.append(("s%d" % s, s, "un", None, flt(s)))
for s in SHIFT: OPS.append(("s%d" % s, s, "shift", None, ""))
for s in TEST: OPS.append(("s%d" % s, s, "test", None, ""))
OPS.append(("s82", 82, "tern", None, ""))
for s, ty in ((15, "i32"), (16, "i32"), (17, "i32"), (18, "i64"), (19, "f32"), (20, "f64")): OPS.append(("s%d" % s, s, "splat", ty, ""))
for s, ty, lanes in ((21, "i32", (0, 5, 15)), (22, "i32", (0, 9, 15)), (24, "i32", (0, 3, 7)), (25, "i32", (1, 7)), (27, "i32", (0, 3)),
                     (29, "i64", (0, 1)), (31, "f32", (0, 2)), (33, "f64", (0, 1))):
    for l in lanes: OPS.append(("s%d_%d" % (s, l), s, "extract", (ty, l), ""))
for s, ty, lanes in ((23, "i32", (0, 9)), (26, "i32", (1, 7)), (28, "i32", (2,)), (30, "i64", (1,)), (32, "f32", (3,)), (34, "f64", (0,))):
    for l in lanes: OPS.append(("s%d_%d" % (s, l), s, "replace", (ty, l), ""))
for s in list(range(0, 11)) + [92, 93]: OPS.append(("s%d" % s, s, "load", 3, ""))
OPS.append(("s11", 11, "store", None, ""))
for s, lanes in ((84, (0, 15)), (85, (2, 7)), (86, (1, 3)), (87, (0, 1)), (88, (0, 13)), (89, (6,)), (90, (3,)), (91, (1,))):
    for l in lanes: OPS.append(("s%d_%d" % (s, l), s, "lane", l, ""))
CONST = bytes(range(0xA0, 0xB0))
OPS.append(("s12", 12, "const", None, ""))
for k, pat in enumerate(([0, 17, 2, 19, 4, 21, 6, 23, 8, 25, 10, 27, 12, 29, 14, 31], [31, 30, 29, 28, 0, 0, 0, 0, 16, 1, 17, 2, 18, 3, 5, 15])):
    OPS.append(("s13_%d" % k, 13, "shuffle", bytes(pat), ""))

def cuerpo(op):
    nm, s, clase, ex, _ = op
    if clase == "bin": return i32(32) + vload(0) + vload(16) + fd(s) + vstore()
    if clase == "un": return i32(32) + vload(0) + fd(s) + vstore()
    if clase == "tern": return i32(32) + vload(0) + vload(16) + vload(48) + fd(s) + vstore()
    if clase == "shift": return i32(32) + vload(0) + i32(64) + LD["i32"] + b"\x00\x00" + fd(s) + vstore()
    if clase == "test": return i32(32) + vload(0) + fd(s) + STO["i32"] + b"\x00\x00"
    if clase == "splat": return i32(32) + i32(64) + LD[ex] + b"\x00\x00" + fd(s) + vstore()
    if clase == "extract": return i32(32) + vload(0) + fd(s) + bytes([ex[1]]) + STO[ex[0]] + b"\x00\x00"
    if clase == "replace": return i32(32) + vload(0) + i32(64) + LD[ex[0]] + b"\x00\x00" + fd(s) + bytes([ex[1]]) + vstore()
    if clase == "load": return i32(32) + i32(0) + fd(s) + ma(ex) + vstore()
    if clase == "store": return i32(32) + vload(3) + fd(s) + ma(0)
    if clase == "lane":
        if s < 88: return i32(32) + i32(5) + vload(16) + fd(s) + ma(0) + bytes([ex]) + vstore()
        return i32(32) + vload(0) + fd(s) + ma(1) + bytes([ex])        # deja el carril en 33
    if clase == "const": return i32(32) + fd(12) + CONST + vstore()
    if clase == "shuffle": return i32(32) + vload(0) + vload(16) + fd(13) + ex + vstore()
    raise Exception(clase)

def modulo():
    types = vec([b"\x60\x00\x00"])
    funcs = vec([leb(0) for _ in OPS])
    mem = vec([b"\x00\x01"])
    exps = [name("m") + b"\x02" + leb(0)] + [name(op[0]) + b"\x00" + leb(i) for i, op in enumerate(OPS)]
    bodies = []
    for op in OPS:
        b = vec([]) + cuerpo(op) + END
        bodies.append(leb(len(b)) + b)
    # una global v128 y una funcion que la usa (global.get/set, local v128, select, block con resultado v128)
    return b"\x00asm\x01\x00\x00\x00" + sec(1, types) + sec(3, funcs) + sec(5, mem) + sec(7, vec(exps)) + sec(10, vec(bodies))

# mod2: locales, globales, bloques, select, call con v128 y una excepcion con v128
def modulo2():
    V = 0x7B
    types = vec([b"\x60\x00\x00", b"\x60\x01\x7b\x01\x7b", b"\x60\x01\x7b\x00"])
    glob = vec([bytes([V, 1]) + fd(12) + bytes(range(16)) + END])
    tagsec = sec(13, vec([b"\x00" + leb(2)]))
    f_doble = g.lg(0) + g.lg(0) + fd(110)                                       # 0 doble(v) = v + v (i8x16.add)
    f_prueba = (i32(32) + b"\x23\x00" + i32(1) + b"\x1a" + b"\x02" + bytes([V]) + vload(0) + b"\x10\x00" + END     # block v128: doble(m[0])
                + b"\x22\x00" + b"\x20\x00" + i32(0) + b"\x1b" + b"\x24\x00" + b"\x23\x00" + fd(81) + vstore()   # select, global.set/get, xor
                + i32(48) + b"\x06\x7b" + vload(16) + b"\x08\x00" + b"\x07\x00" + END + vstore())               # try v128: throw t0(v), catch
    funcs = vec([leb(1), leb(0)])
    bodies = []
    for locs, code in ((vec([]), f_doble), (vec([leb(1) + bytes([V])]), f_prueba)):
        b = locs + code + END; bodies.append(leb(len(b)) + b)
    exps = vec([name("m") + b"\x02" + leb(0), name("prueba") + b"\x00" + leb(1), name("doble") + b"\x00" + leb(0), name("g") + b"\x03" + leb(0)])
    return (b"\x00asm\x01\x00\x00\x00" + sec(1, types) + sec(3, funcs) + sec(5, vec([b"\x00\x01"])) + tagsec + sec(6, glob) + sec(7, exps)
            + sec(10, vec(bodies)))

JS = r"""
var M=new WebAssembly.Instance(new WebAssembly.Module(SIMD)).exports, U8=new Uint8Array(M.m.buffer), U32=new Uint32Array(M.m.buffer);
var F32E=[0,0x80000000,0x3f800000,0xbf800000,0x3f000000,0x3fc00000,0x40200000,0xc0200000,0x4f32d05e,0xcf32d05e,0x4f000000,0x4f800000,
 0x7fc00000,0xffc00001,0x7f800000,0xff800000,0x000116c2,0x7f7fffff,0x4effffff,0x4b800001,0xcf000000,0x3effffff,0x00000001,0x80000001];
var F64E=[[0,0],[0,0x80000000],[0,0x3ff00000],[0,0xbff00000],[0,0x3fe00000],[0,0x3ff80000],[0,0x40040000],[0,0xc0040000],[0,0x41e00000],
 [0x00200000,0xc1e00000],[0,0x41f00000],[0,0x7ff80000],[1,0xfff80000],[0,0x7ff00000],[0,0xfff00000],[1,0],[0xffffffff,0x7fefffff],
 [0xffffffff,0x3fdfffff],[1,0x43300000],[0,0x43e00000],[0,0xc3e00000],[0xffc00000,0x41dfffff]];
var I8E=[0,1,0x7f,0x80,0xff,0xfe,0x81,0x40], I16E=[0,1,0x7fff,0x8000,0xffff,0x8001,0x4000,0xc000], I32E=[0,1,0x7fffffff,0x80000000,0xffffffff,0x80000001,0x40000000,3];
var s=12345; function r(){s=(Math.imul(s,1103515245)+12345)>>>0; return s>>>8}
function llena(k){
  var modo=k%6, i;
  for(i=0;i<96;i++) U8[i]=r()&255;
  if(modo==1) for(i=0;i<20;i++) U32[i]=F32E[r()%F32E.length]>>>0;
  else if(modo==2) for(i=0;i<10;i++){var e=F64E[r()%F64E.length]; U32[2*i]=e[0]>>>0; U32[2*i+1]=e[1]>>>0}
  else if(modo==3) for(i=0;i<80;i++) U8[i]=I8E[r()%8];
  else if(modo==4) for(i=0;i<40;i++){var h=I16E[r()%8]; U8[2*i]=h&255; U8[2*i+1]=h>>8}
  else if(modo==5) for(i=0;i<20;i++) U32[i]=I32E[r()%8]>>>0;
  if(k%7==3){U32[16]=r()%3==0?(r()%300):U32[16]}
}
function hx(b){return (b<16?'0':'')+b.toString(16)}
function sale(flt){
  var o='', i;
  if(flt=='f32'){for(i=8;i<12;i++){var w=U32[i]>>>0; o+=((w&0x7f800000)==0x7f800000&&(w&0x7fffff))?'NNNNNNNN':('00000000'+w.toString(16)).slice(-8)}}
  else if(flt=='f64'){for(i=4;i<6;i++){var lo=U32[2*i]>>>0, hi=U32[2*i+1]>>>0; o+=((hi&0x7ff00000)==0x7ff00000&&((hi&0xfffff)||lo))?'NNNNNNNNNNNNNNNN':('00000000'+hi.toString(16)).slice(-8)+('00000000'+lo.toString(16)).slice(-8)}}
  else for(i=32;i<48;i++) o+=hx(U8[i]);
  return o
}
function fnv(t){var h=0x811c9dc5; for(var i=0;i<t.length;i++){h^=t.charCodeAt(i); h=Math.imul(h,16777619)>>>0} return h}
var RES={};
for(var q=0;q<OPS.length;q++){
  var nm=OPS[q][0], fl=OPS[q][1], t=''; s=777+q;
  for(var k=0;k<48;k++){ llena(k); for(var z=32;z<48;z++) U8[z]=0; try{ M[nm](); t+=sale(fl)+';' }catch(x){ t+='T;' } }
  RES[nm]=fnv(t).toString(16)+':'+t.slice(0,40);
}
var M2=new WebAssembly.Instance(new WebAssembly.Module(SIMD2)).exports, V8=new Uint8Array(M2.m.buffer);
for(var i=0;i<32;i++) V8[i]=i*7+1;
M2.prueba(); var t2=''; for(var i=32;i<64;i++) t2+=hx(V8[i]);
var e1; try{M2.doble()}catch(x){e1=x.name} var e2; try{M2.g.value}catch(x){e2=x.name}
RES.mod2=t2+','+e1+','+e2;
RES.err=[];
"""

def main():
    nodebin = sys.argv[1] if len(sys.argv) > 1 else "/opt/node22/bin/node"
    A = modulo(); B = modulo2()
    ops_js = "var OPS=%s;" % json.dumps([[op[0], op[4]] for op in OPS])
    pre = "var SIMD=new Uint8Array([%s]);var SIMD2=new Uint8Array([%s]);" % (",".join(map(str, A)), ",".join(map(str, B)))
    malos = [("relajado", b"\x00asm\x01\x00\x00\x00" + sec(1, vec([b"\x60\x00\x00"])) + sec(3, vec([leb(0)])) + sec(10, vec([leb(len(vec([]) + i32(0) + b"\x1a" + vload(0) + fd(0x100) + b"\x1a" + END)) + vec([]) + i32(0) + b"\x1a" + vload(0) + fd(0x100) + b"\x1a" + END]))),
             ("carril", b"\x00asm\x01\x00\x00\x00" + sec(1, vec([b"\x60\x00\x00"])) + sec(3, vec([leb(0)])) + sec(5, vec([b"\x00\x01"])) + sec(10, vec([leb(len(vec([]) + vload(0) + fd(21) + b"\x10" + b"\x1a" + END)) + vec([]) + vload(0) + fd(21) + b"\x10" + b"\x1a" + END])))]
    js_err = "".join("try{new WebAssembly.Module(new Uint8Array([%s]));RES.err.push('%s:ok')}catch(x){RES.err.push('%s:'+x.name)}" % (",".join(map(str, m)), n, n) for n, m in malos)
    prog = pre + ops_js + JS + js_err + "console.log(JSON.stringify(RES));"
    r = subprocess.run([nodebin, "-e", prog], capture_output=True, text=True)
    if r.returncode: sys.exit("node: " + r.stderr[-3000:])
    res = json.loads(r.stdout)
    ver = subprocess.run([nodebin, "--version"], capture_output=True, text=True).stdout.strip()
    def cstr(s): return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
    out = ["/* SOMA_839_WASM_SIMD: generado por tests/gen_wasm_839.py (no tocar a mano); lo esperado es lo que dio Node %s (V8) */" % ver]
    def trozos(s, n=3000): return " ".join(cstr(s[i:i + n]) for i in range(0, len(s), n))
    out.append("static const char PRE[] = %s;" % trozos(pre + ops_js))
    out.append("static const char JS[] = %s;" % trozos(JS + js_err))
    out.append("static const char *const ESPERADO[][2] = {")
    for k in [op[0] for op in OPS] + ["mod2"]: out.append("    { %s, %s }," % (cstr(k), cstr(res[k])))
    out.append("    { \"err\", %s }," % cstr(",".join(res["err"])))
    out.append("};")
    open(os.path.join(AQUI, "web_wasm_839_casos.h"), "w").write("\n".join(out) + "\n")
    print("%d ordenes; mod2=%s; err=%s" % (len(OPS), res["mod2"], res["err"]))

if __name__ == "__main__":
    main()
