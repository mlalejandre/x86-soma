#!/usr/bin/env python3
"""SOMA_946_COMPRUEBA_CAMBIOS: que pruebas de `make test` puede romper un cambio. La usan `tools/pruebas_rapidas.py --cambios` y
`make comprueba` (para cada vuelta mientras se hace un parche; antes de entregarlo, tools/github_check.py como siempre).

Un grupo de la receta (la prueba y lo que la compila) esta afectado si alguno de los archivos cambiados:
  - sale en sus ordenes (o lo cubre un comodin de ellas);
  - lo incluye, directamente o a traves de otros, alguna fuente que compila (#include, por nombre);
  - sale por su nombre en el texto de la prueba o de una herramienta que lanza (las pruebas de Python que leen fuentes);
Las que recorren todo el arbol (rglob, os.walk, git ls-files: empaquetar las fuentes, montar discos enteros) no dependen de un
archivo concreto y son las lentas: no se eligen, y se dice cuantas son. Del Makefile cuentan solo las lineas cambiadas.

Es una eleccion para ir deprisa, no una garantia: GitHub (y make test-rapido) siguen pasandolas todas.

    python3 tools/prueba_cambios.py [REF]     dice los archivos cambiados desde REF (por defecto HEAD) y las pruebas elegidas"""
import fnmatch, os, re, subprocess, sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RUTA = re.compile(r'(?:src|tests|tools|docs|rootfs|user|boot|\.github)/[A-Za-z0-9_./*?\[\]\-]+|\bMakefile\b|[A-Za-z0-9_]+\.ld\b')
INCLUYE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', re.M)
RECORRE = re.compile(r'(\brglob\(|os\.walk\(|ls-files|\*\*/)')
ARBOL = 'recorre el arbol'
_texto, _inc, _nombres = {}, {}, None


def git(*a):
    return subprocess.run(['git'] + list(a), cwd=RAIZ, capture_output=True, text=True).stdout


def cambiados(ref='HEAD'):
    """rutas cambiadas desde ref: en commits, en el indice, en el arbol y nuevas"""
    l = git('diff', '--name-only', ref).split('\n') + git('ls-files', '-o', '--exclude-standard').split('\n')
    return sorted({x.strip() for x in l if x.strip()})


def lee(r):
    if r not in _texto:
        try:
            with open(os.path.join(RAIZ, r), encoding='utf-8', errors='replace') as f: _texto[r] = f.read()
        except OSError:
            _texto[r] = ''
    return _texto[r]


def por_nombre(n):
    """rutas del arbol con ese nombre de archivo"""
    global _nombres
    if _nombres is None:
        _nombres = {}
        for r in git('ls-files', '-co', '--exclude-standard').split('\n'):
            if r: _nombres.setdefault(os.path.basename(r), []).append(r)
    return _nombres.get(n, [])


def cierre(r):
    """nombres de archivo que r incluye, directamente o no (por nombre: de mas, nunca de menos)"""
    if r in _inc: return _inc[r]
    vistos, cola = set(), [r]
    while cola:
        x = cola.pop()
        for inc in INCLUYE.findall(lee(x)):
            n = os.path.basename(inc)
            if n in vistos: continue
            vistos.add(n); cola += por_nombre(n)
    _inc[r] = vistos
    return vistos


def lineas_makefile(ref):
    """las lineas nuevas o cambiadas del Makefile, sin el tabulador"""
    return [l[1:].strip() for l in git('diff', '-U0', ref, '--', 'Makefile').split('\n') if l.startswith('+') and not l.startswith('+++') and l[1:].strip()]


SUELTO = 'Makefile (fuera de las recetas de pruebas)'               # SOMA_956_PRUEBAS_AL_DIA


_metas = {}


def dentro(orden):
    """SOMA_1020: lo que ejecutan los `make objetivo` de una orden: pruebas-js y fuzz-js no nombran en la receta ningun archivo del
    navegador, y por eso no se elegian al cambiarlo"""
    r = []
    for l in re.findall(r'\bmake\b([^;&|\n]*)', orden):
        for m in re.findall(r'(?<![\w=/.-])[a-z][a-z0-9]*(?:-[a-z0-9]+)+(?![\w=/.])', l):
            if m not in _metas: _metas[m] = subprocess.run(['make', '-n', '--no-print-directory', m], cwd=RAIZ, capture_output=True, text=True).stdout
            r.append(_metas[m])
    return '\n'.join(r)


def motivo(grupo, archivos, mk=()):
    """por que hay que pasar este grupo (None: no le afecta)"""
    orden = '\n'.join(grupo); orden += '\n' + dentro(orden)
    rutas = set(RUTA.findall(orden))
    nombres = {os.path.basename(a): a for a in archivos if a != 'Makefile' and '/' in a and a != 'docs/INDICE.md'}   # README.md... : solo por su ruta
    for r in rutas:
        for a in archivos:
            if a == r or (any(c in r for c in '*?[') and fnmatch.fnmatch(a, r)): return a
    if any(n and n in orden for n in mk): return 'Makefile'
    for r in rutas:
        if r.endswith(('.c', '.h', '.inc', '.s', '.S')):
            for n in cierre(r) & set(nombres): return nombres[n]
        if r.startswith(('tests/', 'tools/')) and r != 'tools/cc_cache.py':
            t = lee(r)
            if SUELTO in mk and r.endswith('.py') and re.search(r'''["']Makefile["']''', t): return 'Makefile'
            for n, a in nombres.items():
                if n in t: return a
            if r.endswith('.py') and any(RECORRE.search(l) and re.search(r'src|RAIZ|ROOT|ls-files', l) for l in t.split('\n')): return ARBOL
    return None


def elige(grupos, archivos, ref='HEAD', recorren=False):
    """[(grupo, motivo)] de los afectados; recorren: tambien las que recorren el arbol"""
    mk = []
    if 'Makefile' in archivos:
        for l in lineas_makefile(ref):
            de = re.findall(r'tests/test_[A-Za-z0-9_]+|tests/[A-Za-z0-9_]+\.py', l)
            # una variable, un objetivo... : las pruebas que leen el Makefile (la 933 se quedo atras con el 946 por no mirarlas)
            mk += de or ([] if l.startswith('#') else [SUELTO])
    r = []
    for g in grupos:
        m = motivo(g, archivos, mk)
        if m and (recorren or m != ARBOL): r.append((g, m))
    return r


def main():
    ref = sys.argv[1] if len(sys.argv) > 1 else 'HEAD'
    sys.path.insert(0, os.path.join(RAIZ, 'tools'))
    import pruebas_rapidas as pr
    archivos, grupos = cambiados(ref), pr.agrupa(pr.receta())
    print('cambiados desde %s: %d' % (ref, len(archivos)))
    for a in archivos: print('  ' + a)
    e = elige(grupos, archivos, ref)
    for g, m in e: print('%-40s %s' % (pr.nombre_de(g), m))
    n = len(elige(grupos, archivos, ref, True)) - len(e)
    print('%d de %d grupos (y %d que recorren el arbol: con make test-rapido)' % (len(e), len(grupos), n))
    return 0


if __name__ == '__main__':
    sys.exit(main())
