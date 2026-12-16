#!/usr/bin/env python3
"""SOMA_848_NUMERO_A_TEXTO: genera tests/numero_848_casos.h con dobles y como los escribe V8 (String(x), node): todas las potencias
de dos (el caso de intervalo asimetrico), mitades exactas y numeros al azar de todos los tamanos.
    python3 tests/gen_numero_848.py [ruta de node]"""
import random, struct, subprocess, sys
NODE = sys.argv[1] if len(sys.argv) > 1 else '/opt/node22/bin/node'
random.seed(848)
def bits(d): return struct.unpack('<Q', struct.pack('<d', d))[0]
v = [bits(2.0 ** e) for e in range(-1074, 1024)]
v += [bits(2.0 ** e * 1.5) for e in range(-1000, 1000, 7)]
for _ in range(500):
    k = random.random()
    if k < 0.5: b = random.getrandbits(64) & ~(1 << 63)
    elif k < 0.75: b = bits(random.uniform(0, 1e6))
    else: b = bits(random.randint(1, 10 ** 6) / random.choice([2, 4, 8, 16, 1024, 10, 100, 1000]))
    if (b >> 52) & 0x7FF != 0x7FF: v.append(b)
js = ("const F=new Float64Array(1),U=new BigUint64Array(F.buffer);const h=process.argv[1].split(',');"
      "console.log(h.map(x=>{U[0]=BigInt('0x'+x);return String(F[0])}).join('\\n'))")
out = subprocess.run([NODE, '-e', js, ','.join('%x' % b for b in v)], capture_output=True, text=True, check=True).stdout.split('\n')
# texto -> numero: cadenas de hasta 45 cifras con punto y exponente (las de mas de 19 cifras daban a veces el doble de al lado)
T = []
for _ in range(1000):
    k = random.randint(15, 45); d = ''.join(random.choice('0123456789') for _ in range(k)).lstrip('0') or '0'
    if random.random() < 0.3 and len(d) > 1: q = random.randint(1, len(d) - 1); d = d[:q] + '.' + d[q:]
    if random.random() < 0.6: d += 'e' + random.choice(['', '-', '+']) + str(random.randint(0, 340))
    T.append(d)
T += ['18446744073709552000', '71316790085821337603', '9007199254740993', '9007199254740993.0000000000000000001', '2.2250738585072011e-308', '4.9406564584124654e-324', '1.7976931348623157e308', '1.7976931348623158e308']
js2 = ("const F=new Float64Array(1),U=new BigUint64Array(F.buffer);console.log(process.argv[1].split(',').map(x=>{F[0]=Number(x);return U[0].toString(16)}).join('\\n'))")
tb = subprocess.run([NODE, '-e', js2, ','.join(T)], capture_output=True, text=True, check=True).stdout.split('\n')
with open('tests/numero_848_casos.h', 'w') as f:
    f.write('/* SOMA_848_NUMERO_A_TEXTO: generado por tests/gen_numero_848.py (String(x) de V8). No editar a mano. */\n')
    f.write('static const struct { uint64_t b; const char *s; } CASOS[] = {\n')
    for b, s in zip(v, out): f.write('{0x%016xULL,"%s"},\n' % (b, s))
    f.write('};\n')
    f.write('static const struct { const char *s; uint64_t b; } TEXTOS[] = {\n')
    for t, b in zip(T, tb): f.write('{"%s",0x%sULL},\n' % (t, b))
    f.write('};\n')
print(len(v), 'numeros,', len(T), 'textos')
