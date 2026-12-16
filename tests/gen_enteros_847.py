#!/usr/bin/env python3
"""SOMA_847_ENTEROS_53: genera tests/enteros_847_casos.h: valores (enteros pequenos y grandes hasta y pasado 2^53, negativos,
ceros con signo, fracciones, infinitos, NaN) y, por cada uno de los 19 operadores binarios de numeros, la huella FNV-1a de los
bits de los resultados de V8 (node; los bits y no el texto, para no medir como se escribe el numero; los NaN cuentan como uno solo) para todos los pares. test_enteros_847.c hace lo mismo con el motor de SOMA y compara.
    python3 tests/gen_enteros_847.py [ruta de node]"""
import random, subprocess, sys
NODE = sys.argv[1] if len(sys.argv) > 1 else '/opt/node22/bin/node'
random.seed(847)
V = ['0', '-0', '1', '-1', '2', '3', '-7', '7', '10', '1e3', '0.5', '-2.5', '1/3', 'Infinity', '-Infinity', 'NaN']
for b in (29, 30, 31, 32, 33, 40, 48, 51, 52, 53, 54, 60):
    for d in (-1, 0, 1):
        V.append(str(2 ** b + d)); V.append(str(-(2 ** b) + d))
for _ in range(40):
    b = random.randint(20, 53); V.append(str(random.randint(-(2 ** b), 2 ** b)))
for _ in range(8):
    V.append(repr(random.uniform(-1e16, 1e16)))
V += ['1700000000000', '1734567890123', '86400000', '4294967296', '4294967295', '2147483648', '-2147483649', '9007199254740991', '-9007199254740991', '9007199254740992', '1e21', '123456789012345678']
OPS = ['+', '-', '*', '/', '%', '<', '>', '<=', '>=', '==', '===', '!=', '!==', '&', '|', '^', '<<', '>>', '>>>']
JS = ("var V=[" + ",".join(V) + "];var OPS=" + repr(OPS).replace("'", '"') + ";"
      "var F=new Float64Array(1),U=new Uint32Array(F.buffer);function fmt(r){if(typeof r==='boolean')return r?'t':'f';if(r!==r)return 'NaN';F[0]=r;return U[1].toString(16)+':'+U[0].toString(16)}"
      "function R(k){var o=[],op=OPS[k],f=new Function('a','b','return a'+op+'b');for(var i=0;i<V.length;i++)for(var j=0;j<V.length;j++)o.push(fmt(f(V[i],V[j])));return o.join(',')}")
out = subprocess.run([NODE, '-e', JS + "for(var k=0;k<OPS.length;k++)console.log(R(k))"], capture_output=True, text=True, check=True).stdout.split('\n')
def fnv(s):
    h = 1469598103934665603
    for c in s.encode():
        h ^= c; h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h
with open('tests/enteros_847_casos.h', 'w') as f:
    f.write('/* SOMA_847_ENTEROS_53: generado por tests/gen_enteros_847.py (resultados de V8). No editar a mano. */\n')
    f.write('static const char JS[] = "' + JS.replace('\\', '\\\\').replace('"', '\\"') + '";\n')
    f.write('#define NOPS %d\n#define NVALS %d\n' % (len(OPS), len(V)))
    f.write('static const uint64_t ESP[NOPS] = { ' + ', '.join('0x%016xULL' % fnv(out[k]) for k in range(len(OPS))) + ' };\n')
    f.write('static const char *const OPN[NOPS] = { ' + ', '.join('"%s"' % o for o in OPS) + ' };\n')
print(len(V), 'valores,', len(OPS), 'operadores')
