#!/usr/bin/env python3
# SOMA_841_HILOS: genera el modulo de prueba de las atomicas de WebAssembly (0xFE) sobre una memoria compartida: una funcion por
# orden (cargas, guardados, add/sub/and/or/xor/xchg/cmpxchg de 8 a 64 bits, notify sin nadie esperando y fence). Lee la direccion de m[96], el valor de m[104] y el esperado de m[112]; deja el resultado en m[120]. Node (V8) lo
# ejecuta con 64 entradas por orden (direcciones alineadas, desalineadas y fuera de la memoria) y se guarda un resumen por orden
# en tests/web_wasm_841_casos.h. La memoria se ve entera (0..64) tras cada llamada.
#   python3 tests/gen_wasm_841.py [ruta de node]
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

def fe(s): return b"\xfe" + leb(s)
SZ = [4, 8, 1, 2, 1, 2, 4]
AL = {1: 0, 2: 1, 4: 2, 8: 3}
ES64 = [0, 1, 0, 0, 1, 1, 1]
def ma(sz, off=0): return leb(AL[sz]) + leb(off)
DIR = i32(96) + b"\x28\x02\x00"           # i32.load m[96]
V64 = i32(104) + b"\x29\x03\x00"          # i64.load m[104]
E64 = i32(112) + b"\x29\x03\x00"
V32 = i32(104) + b"\x28\x02\x00"
E32 = i32(112) + b"\x28\x02\x00"

OPS = []
for k in range(0x10, 0x4F):
    j = (k - 0x10) % 7; grupo = (k - 0x10) // 7; sz = SZ[j]; es64 = ES64[j]
    V = V64 if es64 else V32; E = E64 if es64 else E32
    if grupo == 0: cuerpo = i32(120) + DIR + fe(k) + ma(sz) + (b"" if es64 else b"\xad") + b"\x37\x03\x00"
    elif grupo == 1: cuerpo = DIR + V + fe(k) + ma(sz)
    elif grupo < 8: cuerpo = i32(120) + DIR + V + fe(k) + ma(sz) + (b"" if es64 else b"\xad") + b"\x37\x03\x00"
    else: cuerpo = i32(120) + DIR + E + V + fe(k) + ma(sz) + (b"" if es64 else b"\xad") + b"\x37\x03\x00"
    OPS.append(("a%x" % k, cuerpo))
OPS.append(("notify", i32(120) + DIR + i32(3) + fe(0) + ma(4) + b"\xad" + b"\x37\x03\x00"))
# wait no va aqui: en la pagina es trampa (como en los navegadores) y Node lo deja; se prueba en un worker (test_web_hilos_841.c)
OPS.append(("fence", i32(120) + b"\x42\x07" + fe(3) + b"\x00" + b"\x37\x03\x00"))

def modulo():
    types = vec([b"\x60\x00\x00"])
    imps = vec([name("env") + name("m") + b"\x02\x03" + leb(1) + leb(2)])   # memoria compartida importada, 1..2 paginas
    funcs = vec([leb(0) for _ in OPS])
    exps = vec([name(o[0]) + b"\x00" + leb(i) for i, o in enumerate(OPS)])
    bodies = []
    for _, c in OPS:
        b = vec([]) + c + END; bodies.append(leb(len(b)) + b)
    return b"\x00asm\x01\x00\x00\x00" + sec(1, types) + sec(2, imps) + sec(3, funcs) + sec(7, exps) + sec(10, vec(bodies))

JS = r"""
var MEM=new WebAssembly.Memory({initial:1,maximum:2,shared:true});
var M=new WebAssembly.Instance(new WebAssembly.Module(ATOM),{env:{m:MEM}}).exports, U8=new Uint8Array(MEM.buffer), U32=new Uint32Array(MEM.buffer);
var s=4242; function r(){s=(Math.imul(s,1103515245)+12345)>>>0; return s>>>8}
var DIRS=[0,4,8,16,24,32,40,56,1,2,3,5,6,7,65532,65528,65535,65536,65537,4294967295,131070];
function hx(b){return (b<16?'0':'')+b.toString(16)}
function fnv(t){var h=0x811c9dc5; for(var i=0;i<t.length;i++){h^=t.charCodeAt(i); h=Math.imul(h,16777619)>>>0} return h}
var RES={};
for(var q=0;q<OPS.length;q++){
  var nm=OPS[q], t=''; s=99+q;
  for(var k=0;k<64;k++){
    for(var i=0;i<16;i++) U32[i]=(r()<<8|r()&255)>>>0;
    U32[24]=DIRS[k%DIRS.length]>>>0; U32[26]=(r()<<8|r()&255)>>>0; U32[27]=k%3?(r()<<8)>>>0:0; U32[28]=k%4==0?U32[(DIRS[k%DIRS.length]&63)>>2]:(r()<<8)>>>0; U32[29]=0;
    U32[30]=0; U32[31]=0;
    try{ M[nm](); for(var z=0;z<64;z++) t+=hx(U8[z]); for(var z=120;z<128;z++) t+=hx(U8[z]); t+=';' }catch(x){ t+='T:'+(x instanceof WebAssembly.RuntimeError)+';' }
  }
  RES[nm]=fnv(t).toString(16)+':'+t.slice(0,24);
}
"""

def main():
    nodebin = sys.argv[1] if len(sys.argv) > 1 else "/opt/node22/bin/node"
    A = modulo()
    pre = "var ATOM=new Uint8Array([%s]);var OPS=%s;" % (",".join(map(str, A)), json.dumps([o[0] for o in OPS]))
    r = subprocess.run([nodebin, "-e", pre + JS + "console.log(JSON.stringify(RES));"], capture_output=True, text=True)
    if r.returncode: sys.exit("node: " + r.stderr[-3000:])
    res = json.loads(r.stdout)
    ver = subprocess.run([nodebin, "--version"], capture_output=True, text=True).stdout.strip()
    def cstr(s): return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
    def trozos(s, n=3000): return " ".join(cstr(s[i:i + n]) for i in range(0, len(s), n))
    out = ["/* SOMA_841_HILOS: generado por tests/gen_wasm_841.py (no tocar a mano); lo esperado es lo que dio Node %s (V8) */" % ver,
           "static const char PRE[] = %s;" % trozos(pre), "static const char JS[] = %s;" % trozos(JS), "static const char *const ESPERADO[][2] = {"]
    for o in OPS: out.append("    { %s, %s }," % (cstr(o[0]), cstr(res[o[0]])))
    out.append("};")
    open(os.path.join(AQUI, "web_wasm_841_casos.h"), "w").write("\n".join(out) + "\n")
    print("%d ordenes atomicas" % len(OPS))

if __name__ == "__main__":
    main()
