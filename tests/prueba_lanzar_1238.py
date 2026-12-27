#!/usr/bin/env python3
"""SOMA_1238_LANZAR_RAPIDO: lanzar programas de ring 3 (Python, js, cc, los de prueba) no para el escritorio, y funcionan igual: cada uno se carga en un sitio al azar, asi que
se lanzan muchas veces.   prueba_lanzar_1238.py [carpeta]   (con LIMITE=ms, la vuelta mas larga que se admite; sin el, 250)"""
import os, re, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from prueba_somapc_disco_1204 import arranca, sd


def main():
    d = tempfile.mkdtemp(); img = os.path.join(d, 'pen.img'); open(img, 'wb').truncate(sd.IMAGEN_SECT * 512); mal = []
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
    L = 'escritorio latencia'; N = 6; o = ['@15000', 'sleep 2000', L]
    for i in range(N):
        o += ['python -c "print(sum(range(%d)))"' % (1000 + i)]
    o += ['echo FASE python', L, 'js -c "console.log(6*7)"', 'js -c "console.log(6*8)"', 'echo FASE js', L, 'sbx test', 'usfuzz', 'uptime']
    s = arranca(d, img, o, 'uno', sys.argv[1] if len(sys.argv) > 1 else None)

    def ck(b, t):
        print(('  bien: ' if b else '  MAL: ') + t)
        if not b:
            mal.append(t)
    ck(all(str(sum(range(1000 + i))) in s for i in range(N)), 'Python, %d veces, cada una en otro sitio' % N)
    ck('\n42' in s and '\n48' in s, 'js'); ck('PANIC' not in s and 'fallo de proteccion' not in s, 'sin fallos')
    ck(re.search(r'sbx[^\n]*(TODO OK|OK)', s) is not None, 'las pruebas de los procesos aislados')
    v = {}
    for p in s.split('[CMD] echo FASE ')[1:]:
        m = re.search(r'vuelta m[aá]s larga[^\n]*?(\d+) ms', p.split('[CMD] ' + L, 1)[-1]); v[p.split('\n')[0].strip()] = int(m.group(1)) if m else -1
    print('  la vuelta mas larga del escritorio, en ms:', v); lim = int(os.environ.get('LIMITE', '250'))
    ck(len(v) == 2 and all(0 <= x <= lim for x in v.values()), 'el escritorio no se para mas de %d ms' % lim)
    open(os.path.join(d, 's.txt'), 'w').write(s); print('  (la salida, en %s)' % os.path.join(d, 's.txt'))
    print('prueba_lanzar_1238:', 'OK' if not mal else 'FALLOS'); return 1 if mal else 0


if __name__ == '__main__':
    sys.exit(main())
