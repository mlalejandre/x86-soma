#!/usr/bin/env python3
"""SOMA_374_PRUEBAS_RAPIDAS: `make test` en paralelo y con cache de compilacion.

Lee la receta de `make test` (sin ejecutarla), junta en un mismo grupo las ordenes que comparten algo de build/tests (la que
compila una prueba y la que la ejecuta, o dos que escriben el mismo ejecutable) y reparte los grupos entre los nucleos. Cada grupo
corre en orden y se para en su primer fallo, como make. Las compilaciones pasan por tools/cc_cache.py: una prueba que no ha cambiado
no se recompila. Lo que falla en paralelo se repite despues SOLO, para separar un fallo de verdad de un choque entre pruebas
(puertos, archivos temporales).

    python3 tools/pruebas_rapidas.py [-j N] [--sin-cache] [--filtro texto] [--lista]
    make test-rapido"""
import argparse, os, re, shutil, subprocess, sys, tempfile, threading, time

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REF = re.compile(r'build/tests/([A-Za-z0-9_.\-]+)')


VARS = []                                           # SOMA_377_GITHUB: variables de make (STRICT=1, HOST_CC=clang...)


def receta():
    r = subprocess.run(['make', '-n', 'test', 'MAKE=true'] + VARS, cwd=RAIZ, capture_output=True, text=True)
    if r.returncode:
        sys.exit('no puedo leer la receta de make test:\n' + r.stderr[-2000:])
    lineas = []
    for l in r.stdout.split('\n'):
        if not l.strip() or l.startswith('make['):
            continue
        m = re.match(r'^true\s+([A-Za-z0-9_\-]+)', l)
        if m:                                       # $(MAKE) objetivo: su propio grupo
            lineas.append(' '.join(['make', m.group(1)] + VARS))
            continue
        lineas.append(l)
    return lineas


def agrupa(lineas):
    padre = list(range(len(lineas)))
    def raiz(i):
        while padre[i] != i:
            padre[i] = padre[padre[i]]
            i = padre[i]
        return i
    duenyo = {}
    for i, l in enumerate(lineas):
        if l.startswith('make '):
            continue
        for nombre in set(REF.findall(l)):
            if nombre in ('', '.cc_cache'):
                continue
            if nombre in duenyo:
                padre[raiz(i)] = raiz(duenyo[nombre])
            else:
                duenyo[nombre] = i
    grupos = {}
    for i in range(len(lineas)):
        grupos.setdefault(raiz(i), []).append(i)
    return [[lineas[i] for i in sorted(g)] for g in sorted(grupos.values(), key=lambda g: g[0])]


def nombre_de(g):
    for l in g:
        m = re.search(r'\[prueba\] ([A-Za-z0-9_\-]+)', l) or re.search(r'-o build/tests/([A-Za-z0-9_\-]+)', l) or re.search(r'(tests/[A-Za-z0-9_\-]+\.py)', l)
        if m:
            return m.group(1)
    return g[0].split()[0] if g[0].split() else '?'


def corre(g, entorno, log):
    """las ordenes del grupo en orden; para en la primera que falla"""
    t0 = time.time()
    with open(log, 'w') as f:
        for l in g:
            f.write('$ ' + l + '\n'); f.flush()
            r = subprocess.run(['bash', '-c', 'mkdir -p build/tests; ' + l], cwd=RAIZ, env=entorno, stdout=f, stderr=subprocess.STDOUT)
            if r.returncode:
                f.write('\n== FALLA (codigo %d)\n' % r.returncode)
                return False, time.time() - t0
    return True, time.time() - t0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('-j', type=int, default=os.cpu_count() or 2)
    ap.add_argument('--sin-cache', action='store_true')
    ap.add_argument('--filtro', default='')
    ap.add_argument('--lista', action='store_true')
    ap.add_argument('vars', nargs='*', help='variables de make: STRICT=1 HOST_CC=clang (como en make ci)')
    o = ap.parse_args()
    VARS[:] = [v for v in o.vars if "=" in v]
    grupos = agrupa(receta())
    if o.filtro:
        grupos = [g for g in grupos if any(o.filtro in l for l in g)]
    if o.lista:
        for g in grupos:
            print('%-40s %d ordenes' % (nombre_de(g), len(g)))
        print(len(grupos), 'grupos')
        return 0
    entorno = dict(os.environ)
    envoltorio = tempfile.mkdtemp(prefix='soma_cc_')
    if not o.sin_cache:
        for n in ('cc', 'gcc'):
            p = os.path.join(envoltorio, n)
            with open(p, 'w') as f:
                f.write('#!/bin/sh\nSOMA_CC_NOMBRE=%s exec python3 "%s" "$@"\n' % (n, os.path.join(RAIZ, 'tools', 'cc_cache.py')))
            os.chmod(p, 0o755)
        entorno['PATH'] = envoltorio + os.pathsep + entorno.get('PATH', '')
        entorno['SOMA_CC_ENVOLTORIO'] = envoltorio
    logs = os.path.join(RAIZ, 'build', 'tests', 'rapidas')
    shutil.rmtree(logs, ignore_errors=True)
    os.makedirs(logs, exist_ok=True)
    pendientes = list(enumerate(grupos))
    # los mas largos primero (por numero de ordenes), para repartir mejor
    pendientes.sort(key=lambda x: -len(x[1]))
    res = {}
    cerrojo = threading.Lock()
    t0 = time.time()
    def trabajador():
        while True:
            with cerrojo:
                if not pendientes:
                    return
                i, g = pendientes.pop(0)
            ok, dur = corre(g, entorno, os.path.join(logs, '%03d_%s.log' % (i, re.sub(r'[^A-Za-z0-9_]', '_', nombre_de(g)))))
            with cerrojo:
                res[i] = (ok, dur)
                hechos = len(res)
                if not ok or hechos % 20 == 0:
                    print('[%3d/%d] %s %s (%.0f s)' % (hechos, len(grupos), 'FALLA' if not ok else 'ok   ', nombre_de(g), dur), flush=True)
    hilos = [threading.Thread(target=trabajador) for _ in range(max(1, o.j))]
    for h in hilos:
        h.start()
    for h in hilos:
        h.join()
    t_par = time.time() - t0
    malos = [i for i in res if not res[i][0]]
    reales = []
    for i in sorted(malos):
        g = grupos[i]
        log = os.path.join(logs, '%03d_%s.solo.log' % (i, re.sub(r'[^A-Za-z0-9_]', '_', nombre_de(g))))
        ok, _ = corre(g, entorno, log)
        print('  repetida sola: %s -> %s' % (nombre_de(g), 'bien (era un choque en paralelo)' if ok else 'FALLA TAMBIEN SOLA  (' + log + ')'), flush=True)
        if not ok:
            reales.append(nombre_de(g))
    shutil.rmtree(envoltorio, ignore_errors=True)
    print('pruebas rapidas: %d grupos en %.0f s con %d hilos; %d fallos de verdad%s' %
          (len(grupos), t_par, o.j, len(reales), (': ' + ', '.join(reales)) if reales else ''))
    return 1 if reales else 0


if __name__ == '__main__':
    sys.exit(main())
