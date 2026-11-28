#!/usr/bin/env python3
"""SOMA_374_PRUEBAS_RAPIDAS: cache de compilacion para las pruebas del anfitrion (hace de `cc`/`gcc` en el PATH).

Si la misma orden de compilacion (mismos argumentos, mismo compilador) ya se hizo y ninguno de los archivos de los que depende ha
cambiado (fuentes, cabeceras que incluye, y lo que se incrusta con .incbin), copia el ejecutable guardado en vez de compilar.
Solo cachea los ejecutables que van a build/tests/; todo lo demas pasa directo al compilador de verdad.
Cache en build/tests/.cc_cache (SOMA_SIN_CACHE=1 la desactiva)."""
import hashlib, json, os, re, shutil, subprocess, sys

CACHE = os.path.join(os.getcwd(), 'build', 'tests', '.cc_cache')
YO = os.path.dirname(os.path.abspath(__file__))


def compilador_real(nombre):
    propio = os.path.realpath(os.environ.get('SOMA_CC_ENVOLTORIO', ''))
    for d in os.environ.get('PATH', '').split(os.pathsep):
        p = os.path.join(d, nombre)
        if os.path.isfile(p) and os.access(p, os.X_OK) and os.path.realpath(os.path.dirname(p)) != propio:
            return p
    return '/usr/bin/' + nombre


def huella(ruta):
    try:
        with open(ruta, 'rb') as f:
            return hashlib.sha1(f.read()).hexdigest()
    except OSError:
        return None


INCBIN = re.compile(rb'\.incbin\s+\\?"([^"\\]+)')


def dependencias(real, args):
    """archivos de los que depende la compilacion (con -MM); None si no se puede saber"""
    quita = set()
    a = []
    i = 0
    while i < len(args):
        x = args[i]
        if x == '-o':
            i += 2
            continue
        if x.startswith('-l') or x.startswith('-L') or x.startswith('-Wl,') or x in ('-lpthread', '-pthread', '-shared', '-static'):
            i += 1
            continue
        a.append(x)
        i += 1
    fuentes = [x for x in a if not x.startswith('-') and x.endswith(('.c', '.S', '.s', '.cc', '.cpp')) and os.path.exists(x)]
    if not fuentes:
        return None
    try:
        r = subprocess.run([real] + a + ['-MM'], capture_output=True, timeout=300)
    except (OSError, subprocess.TimeoutExpired):
        return None
    if r.returncode:
        return None
    deps = set()
    for tok in r.stdout.decode('utf-8', 'replace').replace('\\\n', ' ').split():
        if tok.endswith(':'):
            continue
        deps.add(tok)
    deps.update(x for x in a if not x.startswith('-') and os.path.exists(x) and not os.path.isdir(x))
    # -include archivo
    for j, x in enumerate(a):
        if x == '-include' and j + 1 < len(a):
            deps.add(a[j + 1])
    # lo que se incrusta con .incbin (fuentes de letra, imagenes): -MM no lo ve
    extra = set()
    for d in deps:
        if d.endswith(('.h', '.c', '.S', '.s', '.inc')):
            try:
                with open(d, 'rb') as f:
                    for m in INCBIN.finditer(f.read()):
                        extra.add(m.group(1).decode())
            except OSError:
                pass
    deps |= {e for e in extra if os.path.exists(e)}
    return sorted(deps)


def main():
    nombre = os.environ.get('SOMA_CC_NOMBRE', 'cc')
    real = compilador_real(nombre)
    args = sys.argv[1:]
    pasa = lambda: os.execv(real, [real] + args)
    if os.environ.get('SOMA_SIN_CACHE') or '-o' not in args or any(x in args for x in ('-c', '-E', '-S', '-M', '-MM', '-MD', '-MMD')):
        pasa()
    salida = args[args.index('-o') + 1]
    if not os.path.abspath(salida).startswith(os.path.join(os.getcwd(), 'build', 'tests') + os.sep):
        pasa()
    clave = hashlib.sha1(('\0'.join([os.getcwd(), os.path.realpath(real)] + args)).encode()).hexdigest()
    os.makedirs(CACHE, exist_ok=True)
    man_p, bin_p = os.path.join(CACHE, clave + '.json'), os.path.join(CACHE, clave + '.bin')
    try:
        with open(man_p) as f:
            man = json.load(f)
        if os.path.exists(bin_p) and all(huella(d) == h for d, h in man['deps'].items()):
            tmp = salida + '.cache.%d' % os.getpid()
            shutil.copyfile(bin_p, tmp)
            os.chmod(tmp, 0o755)
            os.replace(tmp, salida)
            return 0
    except (OSError, ValueError, KeyError):
        pass
    deps = dependencias(real, args)
    antes = {d: huella(d) for d in deps} if deps else None
    r = subprocess.run([real] + args)
    if r.returncode or not deps or not os.path.exists(salida):
        return r.returncode
    # si algo cambio mientras compilaba, no se guarda
    if any(huella(d) != h for d, h in antes.items()):
        return 0
    tmp = bin_p + '.%d' % os.getpid()
    shutil.copyfile(salida, tmp)
    os.replace(tmp, bin_p)
    tmpm = man_p + '.%d' % os.getpid()
    with open(tmpm, 'w') as f:
        json.dump({'deps': antes, 'orden': args}, f)
    os.replace(tmpm, man_p)
    return 0


if __name__ == '__main__':
    sys.exit(main())
