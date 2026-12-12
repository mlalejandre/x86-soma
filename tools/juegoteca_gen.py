#!/usr/bin/env python3
"""SOMA_696_JUEGOTECA: convierte las fichas de la Juegoteca (src/apps/juegoteca/<consola>.txt, texto en UTF-8 facil de escribir y de
revisar) en src/apps/juegoteca_datos.h (C con escapes octales: la CI de macOS no admite UTF-8 en las cadenas). No editar el .h a
mano: se edita el .txt y se vuelve a generar (la prueba test_juegoteca_696 comprueba que estan al dia).

Formato de cada .txt (una consola por archivo; su nombre es la clave: md, sms, gg, nes, snes, a26, ng):
    campo: valor                 la ficha de la consola, hasta el primer @
    @ Titulo del juego           cada juego empieza con @
    campo: valor                 anio, desarrolla, edita, genero, jugadores, tambien (otros nombres, separados por |),
                                 sinopsis, curiosidad, caratula (SOMA_698: su nombre en libretro-thumbnails, el de No-Intro
                                 o MAME sin extension; la consola lleva libretro: la carpeta de su sistema)
Una linea que empieza con espacios sigue el valor anterior. Las lineas con # son comentarios.
    python3 tools/juegoteca_gen.py            (regenera)      --comprobar   (sale 1 si el .h no esta al dia)"""
import os, re, sys
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIR = os.path.join(RAIZ, 'src', 'apps', 'juegoteca')
SALIDA = os.path.join(RAIZ, 'src', 'apps', 'juegoteca_datos.h')
ORDEN = ['md', 'sms', 'gg', 'nes', 'snes', 'a26', 'ng', 'sg', 'cv', 'msx', 'pce', 'gb', 'gbc', 'a78', 'ws', 'wsc', 'gba', '32x', 'lynx', 'ngp', 'ngpc', 'ngcd', 'mcd', 'cpc', 'c64']   # SOMA_703: y las que vienen detras, siempre al final
C_CONSOLA = ['nombre', 'fabricante', 'anio', 'cpu', 'sonido', 'imagen', 'ventas', 'color', 'resumen', 'curiosidad', 'libretro']
C_JUEGO = ['anio', 'desarrolla', 'edita', 'genero', 'jugadores', 'tambien', 'sinopsis', 'curiosidad', 'caratula', 'saga', 'igual']   # SOMA_698: caratula = nombre en libretro-thumbnails; SOMA_730: saga (franquicia)
ALIAS = {'año': 'anio', 'género': 'genero', 'también': 'tambien'}

def lee(ruta):
    consola, juegos, actual, campo = {}, [], None, None
    for n, l in enumerate(open(ruta, encoding='utf-8'), 1):
        l = l.rstrip('\n')
        if not l.strip() or l.lstrip().startswith('#'): continue
        if l.startswith('@'):
            actual = {'titulo': l[1:].strip()}; juegos.append(actual); campo = None; continue
        if l.startswith((' ', '\t')) and campo:
            d = actual if actual is not None else consola
            d[campo] += ' ' + l.strip(); continue
        if ':' not in l: sys.exit('%s:%d: falta "campo:"' % (ruta, n))
        k, v = l.split(':', 1); k = ALIAS.get(k.strip().lower(), k.strip().lower()); v = v.strip()
        validos = C_JUEGO if actual is not None else C_CONSOLA
        if k not in validos: sys.exit('%s:%d: campo desconocido "%s"' % (ruta, n, k))
        (actual if actual is not None else consola)[k] = v; campo = k
    return consola, juegos

# SOMA_714_JUEGOTECA_COMPLETA: el catalogo completo de cada consola (src/apps/juegoteca/catalogo/<consola>.tsv, de
# tools/juegoteca_catalogo.py) va debajo de las fichas escritas a mano: una ficha que es el mismo juego (por su titulo, sus otros
# nombres o su caratula) se queda con lo suyo y toma del catalogo lo que no tenga; los demas juegos del catalogo van sin sinopsis.
C_TSV = ['titulo', 'anio', 'desarrolla', 'edita', 'genero', 'jugadores', 'caratula', 'tambien']

def norma(t):
    """como jt_normaliza de juegoteca.c (lo justo para casar los titulos)"""
    import unicodedata
    t = re.sub(r'[\(\[].*?[\)\]]', ' ', t or '')
    t = ''.join(ch for ch in unicodedata.normalize('NFD', t.lower()) if unicodedata.category(ch) != 'Mn')
    t = t.replace('&', ' y ').replace("'", '')
    pal = re.sub(r'[^a-z0-9]+', ' ', t).split()
    if len(pal) > 1 and pal[0] == 'the': pal = pal[1:]
    if len(pal) > 1 and pal[-1] == 'the': pal = pal[:-1]
    R = {'ii': '2', 'iii': '3', 'iv': '4'}
    return ' '.join(R.get(w, '5' if (w == 'v' and i) else w) for i, w in enumerate(pal))

def lee_catalogo(clave):
    ruta = os.path.join(DIR, 'catalogo', clave + '.tsv')
    filas = []
    if not os.path.exists(ruta): return filas
    for l in open(ruta, encoding='utf-8'):
        if l.startswith('#') or not l.strip(): continue
        v = l.rstrip('\n').split('\t')
        v += [''] * (len(C_TSV) - len(v))
        f = {k: x for k, x in zip(C_TSV, v) if x}
        for k in ('desarrolla', 'edita'):                                 # SOMA_730: "Sega ???" y "Nintendo R&D?" son dudas de la base
            if '?' in f.get(k, ''):
                x = re.sub(r'\s*\?+$', '', re.sub(r'\s+\?{2,}', '', f[k])).strip()
                x = re.sub(r'\s+R&D$', '', x) if f[k].endswith('R&D?') else x
                if x: f[k] = x
                else: del f[k]
        filas.append(f)
    return filas

def mezcla(juegos, catalogo):
    """las fichas a mano encima del catalogo; devuelve la lista entera (el catalogo en su orden, y detras las que no estan)"""
    idx = {}
    for i, f in enumerate(catalogo):
        for n in [f['titulo']] + f.get('tambien', '').split('|'):
            if n: idx.setdefault(norma(n), i); idx.setdefault('~' + norma(n).replace(' ', ''), i)
        if f.get('caratula'): idx.setdefault('@' + f['caratula'], i)
    usados, sueltos = {}, []
    for j in juegos:
        cands = ['@' + j['caratula']] if j.get('caratula') else []
        cands += [norma(n) for n in [j['titulo']] + j.get('tambien', '').split('|') if n]
        cands += ['~' + x.replace(' ', '') for x in cands if not x.startswith('@')]
        i = next((idx[k] for k in cands if k in idx and idx[k] not in usados), None)
        if i is None: sueltos.append(j); continue
        usados[i] = j
    out = []
    for i, f in enumerate(catalogo):
        j = usados.get(i)
        if not j: out.append(f); continue
        m = dict(f); m.update(j)
        if f.get('caratula'): m['caratula'] = f['caratula']              # la del catalogo esta comprobada contra libretro-thumbnails
        otros = [x for x in (j.get('tambien', '').split('|') + f.get('tambien', '').split('|') + [f['titulo']]) if x and norma(x) != norma(m['titulo'])]
        m['tambien'] = '|'.join(dict.fromkeys(otros))
        out.append(m)
    return out + sueltos

# SOMA_730_SINOPSIS: las sinopsis escritas para juegos del catalogo (src/apps/juegoteca/sinopsis/<consola>.txt, mismo formato que las
# fichas). No crean juegos: cada una tiene que casar con uno que ya este (por su titulo o sus otros nombres) y si no, es un error (asi
# una errata no mete un juego repetido). Rellenan lo que falta (anio, desarrolla, edita, genero, jugadores, saga, curiosidad) y ponen
# la sinopsis si el juego no tiene (si ya tiene una completa, es un error: se mejora en su ficha). Una entrada con "igual: <titulo>"
# es el mismo juego que sale dos veces en el catalogo con nombres de regiones distintas: copia la ficha del otro. Y la franquicia de libretro (sagas.tsv, de tools/juegoteca_sagas.py).
DIR_SINOPSIS = os.path.join(DIR, 'sinopsis')
SINOPSIS_MIN = 140                         # una sinopsis escrita: al menos esto de largo (lo mira tambien la auditoria)

def lee_sagas():
    r = {}
    ruta = os.path.join(DIR, 'sagas.tsv')
    if not os.path.exists(ruta): return r
    for l in open(ruta, encoding='utf-8'):
        if l.startswith('#') or not l.strip(): continue
        v = l.rstrip('\n').split('\t')
        if len(v) == 3: r[(v[0], v[1])] = v[2]
    return r

def completa(clave, js, sagas):
    for j in js:
        if not j.get('saga') and (clave, j['titulo']) in sagas: j['saga'] = sagas[(clave, j['titulo'])]
    ruta = os.path.join(DIR_SINOPSIS, clave + '.txt')
    if not os.path.exists(ruta): _HECHAS[clave] = js; return js
    _, extra = lee(ruta)
    idx = {}
    for i, j in enumerate(js):
        for n in [j['titulo']] + j.get('tambien', '').split('|'):
            if n: idx.setdefault(norma(n), i); idx.setdefault('~' + norma(n).replace(' ', ''), i)
    por_titulo = {}                                                       # solo por su titulo (para "igual:", que busca al gemelo)
    for i, j in enumerate(js): por_titulo.setdefault(norma(j['titulo']), i)
    vistos, iguales = set(), []
    for e in extra:
        if 'igual' in e:
            i = por_titulo.get(norma(e['titulo']))
            if i is None: sys.exit('%s: "%s" no esta en el catalogo de %s' % (ruta, e['titulo'], clave))
            iguales.append((e, i)); continue
        if len(e) < 2: sys.exit('%s: "%s" no trae nada' % (ruta, e['titulo']))   # vale sin sinopsis: solo datos (anio, genero...)
        i = idx.get(norma(e['titulo']), idx.get('~' + norma(e['titulo']).replace(' ', '')))
        if i is None: sys.exit('%s: "%s" no esta en el catalogo de %s (mira el titulo exacto en catalogo/%s.tsv)' % (ruta, e['titulo'], clave, clave))
        if i in vistos: sys.exit('%s: "%s" esta dos veces' % (ruta, e['titulo']))
        vistos.add(i)
        j = js[i]
        for k, v in e.items():
            if k in ('titulo', 'tambien', 'caratula'): continue
            if k == 'sinopsis':
                if len(v) < SINOPSIS_MIN: sys.exit('%s: la sinopsis de "%s" es corta (%d < %d)' % (ruta, e['titulo'], len(v), SINOPSIS_MIN))
                if len(j.get('sinopsis', '')) >= SINOPSIS_MIN: sys.exit('%s: "%s" ya tiene sinopsis (en %s.txt)' % (ruta, e['titulo'], clave))
                j['sinopsis'] = v
            elif not j.get(k): j[k] = v
    for e, i in iguales:                                                  # "igual: Sonic CD": la ficha de su gemelo del catalogo
        otra, t = clave, e['igual']                                       # "igual: ng:Fatal Fury 2": de otra consola ya hecha
        if ':' in t and t.split(':', 1)[0] in _HECHAS: otra, t = t.split(':', 1)[0], t.split(':', 1)[1].strip()
        lista = js if otra == clave else _HECHAS[otra]
        ix = idx if otra == clave else {}
        if otra != clave:
            for n, j in enumerate(lista):
                for x in [j['titulo']] + j.get('tambien', '').split('|'):
                    if x: ix.setdefault(norma(x), n); ix.setdefault('~' + norma(x).replace(' ', ''), n)
        o = ix.get(norma(t), ix.get('~' + norma(t).replace(' ', '')))
        if o is None or (otra == clave and o == i): sys.exit('%s: "%s" es igual a "%s", que no esta' % (ruta, e['titulo'], e['igual']))
        src = lista[o]
        if not any(src.get(k) for k in ('sinopsis', 'genero', 'anio')): sys.exit('%s: "%s" no tiene nada que copiar' % (ruta, e['igual']))
        for k in ('sinopsis', 'curiosidad', 'anio', 'desarrolla', 'edita', 'genero', 'jugadores', 'saga'):
            if k == 'anio' and otra != clave: continue                    # la version de otra consola salio otro anio
            if src.get(k) and (k == 'sinopsis' or not js[i].get(k)): js[i][k] = src[k]
    _HECHAS[clave] = js
    return js
_HECHAS = {}                                                              # las consolas ya completadas (para "igual: ng:...")

# SOMA_721_DESCARGAS: los juegos libres (src/apps/juegoteca/libres.tsv, de tools/juegoteca_libres.py) entran en el catalogo de
# su consola como un juego mas, con su licencia y de donde se descargan (JT_LIBRES).
C_LIBRE = ['consola', 'titulo', 'autor', 'licencia', 'genero', 'url', 'sha256', 'tam', 'imagen', 'archivo']
def lee_libres():
    ruta = os.path.join(DIR, 'libres.tsv')
    if not os.path.exists(ruta): return []
    filas = []
    for l in open(ruta, encoding='utf-8'):
        if l.startswith('#') or not l.strip(): continue
        v = l.rstrip('\n').split('\t')
        if len(v) != len(C_LIBRE): sys.exit('libres.tsv: %d campos en "%s"' % (len(v), l[:60]))
        filas.append(dict(zip(C_LIBRE, v)))
    return filas

def c(s):
    """cadena de C con escapes octales para todo lo que no es ASCII imprimible, en trozos de unos 100 caracteres (sin partir
    nunca un escape)"""
    fichas = []
    for b in (s or '').encode('utf-8'):
        if b == 0x22: fichas.append('\\"')
        elif b == 0x5C: fichas.append('\\\\')
        elif 32 <= b < 127: fichas.append(chr(b))
        else: fichas.append('\\%03o' % b)
    trozos, buf = [], ''
    for f in fichas:
        if len(buf) + len(f) > 100: trozos.append(buf); buf = ''
        buf += f
    trozos.append(buf)
    return '"' + '"\n        "'.join(trozos) + '"'

def genera():
    lineas = ['/* SOMA_696_JUEGOTECA: generado por tools/juegoteca_gen.py a partir de src/apps/juegoteca/<consola>.txt. No editar a mano. */',
              '#ifndef SOMA_JUEGOTECA_DATOS_H', '#define SOMA_JUEGOTECA_DATOS_H', '']
    cons, todos = [], []
    libres = lee_libres()                                                # SOMA_721
    sagas = lee_sagas()                                                  # SOMA_730
    for i, k in enumerate(ORDEN):
        ruta = os.path.join(DIR, k + '.txt')
        if not os.path.exists(ruta): sys.exit('falta ' + ruta)
        cn, js = lee(ruta)
        js = mezcla(js, lee_catalogo(k))                                  # SOMA_714
        js = completa(k, js, sagas)                                       # SOMA_730_SINOPSIS
        for n, f in enumerate(libres):                                    # SOMA_721: detras, los libres de esta consola
            if f['consola'] != k: continue
            js.append({'titulo': f['titulo'], 'desarrolla': f['autor'], 'genero': f['genero'], 'jugadores': '',
                       'sinopsis': 'Juego homebrew de %s, de libre distribuci\u00f3n (licencia %s). Se descarga gratis desde Homebrew Hub, '
                                   'el archivo de homebrew de la comunidad gbdev, y se guarda en tu carpeta de ROM.' % (f['autor'] or 'autor desconocido', f['licencia']),
                       'libre': n})
        cons.append((k, cn))
        for j in js: todos.append((i, j))
    lineas.append('static const struct jt_ficha_consola JT_CONSOLAS[JT_N] = {')
    for k, cn in cons:
        col = int(cn.get('color', '808080'), 16)
        lineas.append('    { %s, %s, %s, %d, %s, %s, %s, %s, 0x%06X, %s, %s, %s },' % (
            c(k), c(cn.get('nombre')), c(cn.get('fabricante')), int(cn.get('anio', '0') or 0), c(cn.get('cpu')), c(cn.get('sonido')),
            c(cn.get('imagen')), c(cn.get('ventas')), col, c(cn.get('resumen')), c(cn.get('curiosidad')), c(cn.get('libretro'))))
    lineas.append('};')
    lineas.append('static const struct jt_libre JT_LIBRES[] = {')                # SOMA_721
    for f in libres:
        lineas.append('    { %s, %s, %s, %s, %s, %s, %su },' % (c(f['licencia']), c(f['autor']), c(f['url']), c(f['imagen']), c(f['archivo']), c(f['sha256']), int(f['tam'])))
    if not libres: lineas.append('    { "", "", "", "", "", "", 0u },')
    lineas.append('};')
    lineas.append('#define JT_N_LIBRES %d' % len(libres))
    lineas.append('static const struct jt_juego JT_JUEGOS[] = {')
    for i, j in todos:
        lineas.append('    { %d, %d, %s, %s, %s, %s, %s, %s, %s, %s, %s, %d, %s },' % (
            i, int(j.get('anio', '0') or 0), c(j['titulo']), c(j.get('tambien')), c(j.get('desarrolla')), c(j.get('edita')),
            c(j.get('genero')), c(j.get('jugadores')), c(j.get('sinopsis')), c(j.get('curiosidad')), c(j.get('caratula')), j.get('libre', -1),
            c(j.get('saga'))))
    lineas.append('};')
    lineas.append('#define JT_N_JUEGOS %d' % len(todos))
    lineas.append('#define JT_N_OTROS %d' % sum(len([x for x in j.get('tambien', '').split('|') if x]) for _, j in todos))   # SOMA_714
    lineas += ['#endif', '']
    return '\n'.join(lineas)

if __name__ == '__main__':
    t = genera()
    if '--comprobar' in sys.argv:
        ok = os.path.exists(SALIDA) and open(SALIDA).read() == t
        print('juegoteca_datos.h ' + ('al dia' if ok else 'NO esta al dia: python3 tools/juegoteca_gen.py'))
        sys.exit(0 if ok else 1)
    open(SALIDA, 'w').write(t)
    print('juegoteca_datos.h: generado')
