#!/usr/bin/env python3
"""SOMA_380_SNES: convierte las pruebas de SingleStepTests (github.com/SingleStepTests/65816 y /spc700, en JSON) al formato
binario que lee tests/test_snes_380.c (mucho mas rapido de leer desde C).

Uso: python3 tools/sst_convierte.py 65816 carpeta_v1_json carpeta_salida
     python3 tools/sst_convierte.py spc700 carpeta_v1_json carpeta_salida
Despues: build/tests/test_snes_380 build/tests/snes_prueba_380.sfc --sst65 carpeta --sstspc carpeta
"""
import json, os, struct, sys


def r65(r):
    return struct.pack('<10H', r['pc'], r['s'], r['p'], r['a'], r['x'], r['y'], r['dbr'], r['d'], r['pbr'], r['e'])


def rspc(r):
    return struct.pack('<10H', r['pc'], r['sp'], r['psw'], r['a'], r['x'], r['y'], 0, 0, 0, 0)


def convierte(tipo, src, dst):
    d = json.load(open(src))
    R = r65 if tipo == '65816' else rspc
    with open(dst, 'wb') as o:
        o.write(struct.pack('<I', len(d)))
        for t in d:
            for k in ('initial', 'final'):
                o.write(R(t[k])); o.write(struct.pack('<I', len(t[k]['ram'])))
                for a, v in t[k]['ram']:
                    o.write(struct.pack('<IB', a, v))
            o.write(struct.pack('<I', len(t['cycles'])))
            for c in t['cycles']:     # direccion (o FFFFFFFF) y tipo: 0 lee, 1 escribe, 2 otro
                a = c[0]; ty = c[2]
                k = 2
                if tipo == 'spc700':
                    k = {'read': 0, 'write': 1}.get(ty, 2)
                elif isinstance(ty, str) and len(ty) > 3:
                    k = 0 if ty[3] == 'r' else 1 if ty[3] == 'w' else 2
                o.write(struct.pack('<IB', 0xFFFFFFFF if a is None else a, k))


def main():
    tipo, ent, sal = sys.argv[1], sys.argv[2], sys.argv[3]
    os.makedirs(sal, exist_ok=True)
    for f in sorted(os.listdir(ent)):
        if f.endswith('.json'):
            convierte(tipo, os.path.join(ent, f), os.path.join(sal, f[:-5] + '.bin'))
            print(f, end=' ', flush=True)
    print()


if __name__ == '__main__':
    main()
