#!/usr/bin/env python3
"""SOMA_730_SINOPSIS: la auditoria de la Juegoteca: que juegos no tienen sinopsis, cuales la tienen incompleta y que datos faltan.

Lee lo mismo que tools/juegoteca_gen.py (las fichas, el catalogo, sagas.tsv y sinopsis/<consola>.txt) y cuenta, por consola:
  - sin sinopsis escrita (esos muestran el resumen del catalogo, jt_resumen);
  - con la sinopsis incompleta: menos de SINOPSIS_MIN caracteres o sin el punto final (una sola frase larga vale);
  - sin anio, desarrolladora, editora, genero, jugadores, caratula, franquicia o curiosidad.
    python3 tools/juegoteca_auditoria.py                 la tabla
    python3 tools/juegoteca_auditoria.py --lista md      los juegos de una consola a los que les falta la sinopsis (con su saga)
    python3 tools/juegoteca_auditoria.py --incompletas   las sinopsis escritas que se quedan cortas
    python3 tools/juegoteca_auditoria.py --comprobar     sale 1 si hay sinopsis incompletas o si alguna consola baja de MINIMO
                                                         (lo usa make test)"""
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import juegoteca_gen as gen

CAMPOS = ['anio', 'desarrolla', 'edita', 'genero', 'jugadores', 'caratula', 'saga', 'curiosidad']
# sinopsis escritas que tiene que tener cada consola como poco (las que hay en el parche 730; solo pueden subir)
MINIMO = {'md': 151, 'sms': 74, 'gg': 66, 'nes': 112, 'snes': 127, 'a26': 54, 'ng': 74, 'sg': 27, 'cv': 33, 'msx': 66, 'pce': 54, 'gb': 94, 'gbc': 65, 'a78': 31, 'ws': 18, 'wsc': 16, 'gba': 118, '32x': 26, 'lynx': 39, 'ngp': 5, 'ngpc': 29, 'ngcd': 56, 'mcd': 66, 'cpc': 22, 'c64': 22}

def frases(s):
    return len([x for x in re.split(r'(?<=[.!?»])\s+', s.strip()) if x])

def incompleta(s):
    s = (s or '').strip()
    return bool(s) and (len(s) < gen.SINOPSIS_MIN or not s.endswith(('.', '!', '?', '»', ')')))

def juegos():
    sagas, libres = gen.lee_sagas(), gen.lee_libres()
    for k in gen.ORDEN:
        _, js = gen.lee(os.path.join(gen.DIR, k + '.txt'))
        js = gen.completa(k, gen.mezcla(js, gen.lee_catalogo(k)), sagas)
        yield k, js, [f for f in libres if f['consola'] == k]

def main():
    a = sys.argv[1:]
    if '--lista' in a:
        k = a[a.index('--lista') + 1]
        for c, js, _ in juegos():
            if c != k: continue
            for j in js:
                if not j.get('sinopsis'): print('%s\t%s\t%s\t%s' % (j['titulo'], j.get('anio', ''), j.get('edita', ''), j.get('saga', '')))
        return 0
    tot = {'n': 0, 'sin': 0, 'inc': 0}
    malos, bajos = [], []
    if '--incompletas' not in a:
        print('%-5s %6s %6s %5s %5s  ' % ('', 'juegos', 'escrit', '%', 'incom') + ' '.join('%7s' % c[:7] for c in CAMPOS))
    for k, js, lb in juegos():
        n = len(js) + len(lb)
        esc = [j for j in js if j.get('sinopsis')]
        inc = [j for j in esc if incompleta(j['sinopsis'])]
        malos += [(k, j['titulo'], j['sinopsis']) for j in inc]
        if len(esc) < MINIMO.get(k, 0): bajos.append((k, len(esc), MINIMO[k]))
        tot['n'] += n; tot['sin'] += n - len(esc) - len(lb); tot['inc'] += len(inc)
        if '--incompletas' not in a:
            print('%-5s %6d %6d %4.1f%% %5d  ' % (k, n, len(esc) + len(lb), 100.0 * (len(esc) + len(lb)) / max(n, 1), len(inc))
                  + ' '.join('%7d' % sum(1 for j in js if not j.get(c)) for c in CAMPOS))
    if '--incompletas' in a:
        for k, t, s in malos: print('%s\t%s\t%s' % (k, t, s))
        return 0
    print('total %d juegos: %d sin sinopsis escrita (llevan el resumen del catalogo), %d con la sinopsis incompleta' % (tot['n'], tot['sin'], tot['inc']))
    if '--comprobar' in a:
        for k, t, s in malos[:20]: print('INCOMPLETA %s: %s' % (k, t))
        for k, e, m in bajos: print('POCAS %s: %d sinopsis escritas (minimo %d)' % (k, e, m))
        print('auditoria de la juegoteca: ' + ('bien' if not malos and not bajos else 'MAL'))
        return 1 if malos or bajos else 0
    return 0

if __name__ == '__main__':
    sys.exit(main())
