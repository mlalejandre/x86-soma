#!/usr/bin/env python3
"""SOMA_374_PRUEBAS_RAPIDAS: `make test` en paralelo y con cache de compilacion.

Lee la receta de `make test` (sin ejecutarla), junta en un mismo grupo las ordenes que comparten algo de build/tests (la que
compila una prueba y la que la ejecuta, o dos que escriben el mismo ejecutable) y reparte los grupos entre los nucleos. Cada grupo
corre en orden y se para en su primer fallo, como make. Las compilaciones pasan por tools/cc_cache.py: una prueba que no ha cambiado
no se recompila. Lo que falla en paralelo se repite despues SOLO, para separar un fallo de verdad de un choque entre pruebas
(puertos, archivos temporales).

    python3 tools/pruebas_rapidas.py [-j N] [--sin-cache] [--filtro texto] [--cambios [REF]] [--lista]
    make test-rapido
    make comprueba        (SOMA_946_COMPRUEBA_CAMBIOS: compila y pasa solo las pruebas que el cambio puede romper)

SOMA_939_CI_RAPIDA: es tambien lo que pasa GitHub (make ci-rapido, con STRICT=1). De cada fallo de verdad imprime el final de su
registro y, en GitHub Actions, una anotacion «::error» con la prueba y su primera linea de error: el resumen de la ejecucion (que
se ve sin iniciar sesion) dice que fallo. Si la propia herramienta no puede ir (no lee la receta, una excepcion), sale con 3 y la
CI repite en serie con make ci."""
import argparse, json, os, re, shutil, subprocess, sys, tempfile, threading, time

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REF = re.compile(r'build/tests/([A-Za-z0-9_.\-]+)')


VARS = []                                           # SOMA_377_GITHUB: variables de make (STRICT=1, HOST_CC=clang...)


def orden_make(l):
    """SOMA_958_CI_MAKE: la linea `true [opciones] objetivo [VAR=valor...]` de la receta (MAKE=true), como orden de make con las variables
    pedidas. Antes se cogia la primera palabra como objetivo y se tiraba lo demas: de `$(MAKE) --no-print-directory fuzz-archivos FUZZ_...`
    quedaba `make --no-print-directory`, sin objetivo: compilaba el nucleo y la ISO en mitad de las pruebas (y no pasaba el fuzz)."""
    resto = l.split('#')[0].split()[1:]
    if not any(not p.startswith('-') and '=' not in p for p in resto):
        print('pruebas_rapidas: un $(MAKE) sin objetivo en la receta de make test: ' + l); sys.exit(3)
    return ' '.join(['make'] + resto + VARS)


def receta():
    r = subprocess.run(['make', '-n', 'test', 'MAKE=true'] + VARS, cwd=RAIZ, capture_output=True, text=True)
    if r.returncode:
        print('no puedo leer la receta de make test:\n' + r.stderr[-2000:]); sys.exit(3)   # SOMA_939_CI_RAPIDA: la herramienta, no una prueba
    lineas = []
    for l in r.stdout.split('\n'):
        if not l.strip() or l.startswith('make['):
            continue
        if re.match(r'^true\s', l):                 # $(MAKE) objetivo: su propio grupo
            lineas.append(orden_make(l))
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


# SOMA_1116_ESPERAS: lo que tardo cada grupo la ultima vez en esta maquina, [segundos, segundos de procesador]: se empieza por los largos, y los que casi solo esperan van
# por su propia fila, sin ocupar el sitio de uno que calcula. Sin datos (maquina nueva) valen estos, medidos en dos nucleos el 25/12/2026.
def TIEMPOS(): return os.path.join(RAIZ, 'build', 'tests', 'rapidas_tiempos.json')
SABIDO = {'tests/test_motor_web_959.py': [160, 75], 'test_deco_887': [195, 195], 'test_ext4_409': [179, 150], 'test_exfat_indice_893': [166, 166], 'test_mdapp_372': [120, 118],
          'test_ntfs_408': [91, 91], 'fuzz_js_541': [74, 74], 'test_video_hilos_864': [63, 63], 'test_noticias_433': [58, 58], 'tests/test_srcfs_pack.py': [57, 57]}


def tiempos():
    t = dict(SABIDO)
    try:
        with open(TIEMPOS()) as f: t.update({k: v for k, v in json.load(f).items() if len(v) == 2})
    except (OSError, ValueError, AttributeError, TypeError): pass
    return t


def espera(t): return t[0] > 10 and t[1] < 0.6 * t[0]


def clave(g):
    n = nombre_de(g); return ' '.join(g[0].split()[:4]) if n == 'make' else n       # de los `make objetivo` hay varios


def corre(g, entorno, log, gasto=None):
    """las ordenes del grupo en orden; para en la primera que falla. gasto[0]: los segundos de procesador (los suyos y los de lo que lanza)"""
    t0 = time.time()
    with open(log, 'w') as f:
        for l in g:
            f.write('$ ' + l + '\n'); f.flush()
            p = subprocess.Popen(['bash', '-c', 'mkdir -p build/tests; ' + l], cwd=RAIZ, env=entorno, stdout=f, stderr=subprocess.STDOUT)
            _, est, ru = os.wait4(p.pid, 0); p.returncode = os.waitstatus_to_exitcode(est)
            if gasto is not None: gasto[0] += ru.ru_utime + ru.ru_stime
            if p.returncode:
                f.write('\n== FALLA (codigo %d)\n' % p.returncode)
                return False, time.time() - t0
    return True, time.time() - t0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('-j', type=int, default=os.cpu_count() or 2)
    ap.add_argument('--sin-cache', action='store_true')
    ap.add_argument('--filtro', default='')
    ap.add_argument('--lista', action='store_true')
    ap.add_argument('--cambios', nargs='?', const='HEAD', default='', metavar='REF', help='solo las que puede romper lo cambiado desde REF (HEAD)')   # SOMA_946_COMPRUEBA_CAMBIOS
    ap.add_argument('vars', nargs='*', help='variables de make: STRICT=1 HOST_CC=clang (como en make ci)')
    o = ap.parse_args()
    VARS[:] = [v for v in o.vars if "=" in v]
    grupos = agrupa(receta())
    if o.filtro:
        grupos = [g for g in grupos if any(o.filtro in l for l in g)]
    if o.cambios:                                            # SOMA_946_COMPRUEBA_CAMBIOS
        sys.path.insert(0, os.path.join(RAIZ, 'tools'))
        import prueba_cambios
        archivos, todos = prueba_cambios.cambiados(o.cambios), len(grupos)
        grupos = [g for g, _ in prueba_cambios.elige(grupos, archivos, o.cambios)]
        print('cambios desde %s: %d archivos; %d de %d grupos de pruebas afectados (los que recorren todo el arbol, con make test-rapido)' %
              (o.cambios, len(archivos), len(grupos), todos), flush=True)
        if not grupos: return 0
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
    # los mas largos primero (por lo que tardaron; si no se sabe, por numero de ordenes), para repartir mejor
    sabe = tiempos(); nuevos = {}
    pendientes.sort(key=lambda x: (-sabe.get(clave(x[1]), [0, 0])[1], -len(x[1])))
    aparte = [x for x in pendientes if espera(sabe.get(clave(x[1]), [0, 0]))] if o.j > 1 else []
    pendientes = [x for x in pendientes if x not in aparte]
    res = {}
    cerrojo = threading.Lock()
    t0 = time.time()
    def trabajador(cola):
        while True:
            with cerrojo:
                if not cola:
                    return
                i, g = cola.pop(0)
            gasto = [0.0]
            ok, dur = corre(g, entorno, os.path.join(logs, '%03d_%s.log' % (i, re.sub(r'[^A-Za-z0-9_]', '_', nombre_de(g)))), gasto)
            with cerrojo:
                if ok: nuevos[clave(g)] = [round(dur, 1), round(gasto[0], 1)]
                res[i] = (ok, dur)
                hechos = len(res)
                if not ok or hechos % 20 == 0:
                    print('[%3d/%d] %s %s (%.0f s)' % (hechos, len(grupos), 'FALLA' if not ok else 'ok   ', nombre_de(g), dur), flush=True)
    hilos = [threading.Thread(target=trabajador, args=(pendientes,)) for _ in range(max(1, o.j))] + ([threading.Thread(target=trabajador, args=(aparte,))] if aparte else [])
    for h in hilos:
        h.start()
    for h in hilos:
        h.join()
    t_par = time.time() - t0
    try:
        with open(TIEMPOS() + '.tmp', 'w') as f: json.dump({**tiempos(), **nuevos}, f)
        os.replace(TIEMPOS() + '.tmp', TIEMPOS())
    except OSError: pass
    malos = [i for i in res if not res[i][0]]
    reales = []; reales_log = []
    for i in sorted(malos):
        g = grupos[i]
        log = os.path.join(logs, '%03d_%s.solo.log' % (i, re.sub(r'[^A-Za-z0-9_]', '_', nombre_de(g))))
        ok, _ = corre(g, entorno, log)
        print('  repetida sola: %s -> %s' % (nombre_de(g), 'bien (era un choque en paralelo)' if ok else 'FALLA TAMBIEN SOLA  (' + log + ')'), flush=True)
        if not ok:
            reales.append(nombre_de(g)); reales_log.append((nombre_de(g), log))
    shutil.rmtree(envoltorio, ignore_errors=True)
    print('pruebas rapidas: %d grupos en %.0f s con %d hilos; %d fallos de verdad%s' %
          (len(grupos), t_par, o.j, len(reales), (': ' + ', '.join(reales)) if reales else ''))
    for nombre, log in reales_log:                           # SOMA_939_CI_RAPIDA: lo que dijo cada una (en la CI no hay otra forma de verlo)
        print('\n==== %s: final de su registro (%s) ====' % (nombre, log))
        lineas = open(log, errors='replace').read().splitlines()
        print('\n'.join(lineas[-80:]))
        if os.environ.get('GITHUB_ACTIONS'):
            motivo = primera_linea_mala(lineas)
            print('::error title=prueba %s::%s' % (nombre, motivo.replace('%', '%25').replace('\r', '').replace('\n', ' ')[:300]))
    return 1 if reales else 0


MALA = re.compile(r'(FALLO|FALLA|error:|Error \d|AddressSanitizer|runtime error|Traceback|Assertion|undefined reference|ERROR)')


def primera_linea_mala(lineas):
    """SOMA_939_CI_RAPIDA: la primera linea que dice que algo fue mal (sin las ordenes del compilador, que llevan -Werror)"""
    for l in lineas:
        if l.startswith('$ ') or re.match(r'^\s*(\S*/)?(cc|gcc|clang)\s', l):
            continue
        if MALA.search(l):
            return l.strip()
    return lineas[-1].strip() if lineas else 'sin salida'


def principal():
    try:
        return main()
    except SystemExit:
        raise
    except Exception as e:                                   # SOMA_939_CI_RAPIDA: la herramienta, no una prueba: que la CI repita en serie
        import traceback
        traceback.print_exc()
        print('pruebas rapidas: la herramienta ha fallado (%s): no es una prueba; sale con 3' % e)
        return 3


if __name__ == '__main__':
    sys.exit(principal())
