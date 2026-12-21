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


# ---- SOMA_919_OBJETOS: un objeto por fuente, compartido entre pruebas ----
# 52 pruebas compilan las mismas ~55 fuentes de los emuladores con las mismas banderas de ASan; con la cache de ejecutables, tocar un
# nucleo las recompilaba todas enteras en cada prueba. Ahora, si una orden compila varias fuentes .c, cada una va a su objeto
# (build/tests/.cc_cache/obj), con una clave que es el compilador, las banderas SIN los -I y las cabeceras que de verdad usa (rutas
# y contenido): la misma fuente sirve a pruebas con otros -I si al final lee las mismas cabeceras. Luego se enlaza.
SOLO_ENLACE = ('-l', '-L', '-Wl,')
CON_ARG = ('-I', '-iquote', '-isystem', '-include', '-D', '-U', '-x', '-MF', '-MT', '-MQ')


def separa(args):
    """(banderas de compilar, fuentes .c, el resto para enlazar) o None si la orden no es de las que se pueden partir"""
    flags, fuentes, enlace = [], [], []
    i = 0
    while i < len(args):
        x = args[i]
        if x == '-o':
            i += 2
            continue
        if x in ('-x', '-') or x.startswith('-x'):
            return None
        if x in CON_ARG and i + 1 < len(args):
            flags += [x, args[i + 1]]
            i += 2
            continue
        if x.startswith(SOLO_ENLACE) or x in ('-pthread', '-lpthread', '-static', '-shared'):
            enlace.append(x)
            if x == '-pthread':
                flags.append(x)
        elif not x.startswith('-') and x.endswith('.c') and os.path.isfile(x):
            fuentes.append(x)
        elif not x.startswith('-'):
            enlace.append(x)                          # .o, .a, .S...: van al enlace tal cual
            if x.endswith(('.S', '.s', '.cc', '.cpp')):
                return None
        else:
            flags.append(x)
        i += 1
    return (flags, fuentes, enlace) if len(fuentes) >= 2 else None


def sin_includes(flags):
    out, i = [], 0
    while i < len(flags):
        if flags[i] in ('-I', '-iquote', '-isystem'):
            i += 2
            continue
        if flags[i].startswith(('-I', '-iquote', '-isystem')):
            i += 1
            continue
        out.append(flags[i]); i += 1
    return out


def deps_de(real, flags, fuente):
    """las cabeceras que usa esta fuente con estas banderas (con su propia pequena cache: si ninguna cambio, la lista tampoco)"""
    kd = hashlib.sha1(('\0'.join([os.getcwd(), os.path.realpath(real), fuente] + flags)).encode()).hexdigest()
    p = os.path.join(CACHE, 'dep', kd + '.json')
    try:
        with open(p) as f:
            d = json.load(f)
        if all(huella(x) == h for x, h in d.items()):
            return d
    except (OSError, ValueError):
        pass
    try:
        r = subprocess.run([real] + flags + ['-MM', fuente], capture_output=True, timeout=300)
    except (OSError, subprocess.TimeoutExpired):
        return None
    if r.returncode:
        return None
    lista = {fuente}
    for tok in r.stdout.decode('utf-8', 'replace').replace('\\\n', ' ').split():
        if not tok.endswith(':') and tok != '\\':
            lista.add(tok)
    extra = set()                                     # .incbin: -MM no lo ve
    for x in lista:
        try:
            with open(x, 'rb') as f:
                for m in INCBIN.finditer(f.read()):
                    extra.add(m.group(1).decode())
        except OSError:
            pass
    lista |= {e for e in extra if os.path.exists(e)}
    d = {x: huella(x) for x in sorted(lista)}
    if any(h is None for h in d.values()):
        return None
    os.makedirs(os.path.dirname(p), exist_ok=True)
    tmp = p + '.%d' % os.getpid()
    with open(tmp, 'w') as f:
        json.dump(d, f)
    os.replace(tmp, p)
    return d


def poda(maximo=4000):
    """que la cache de objetos no crezca sin fin: pasado el maximo, fuera la mitad que lleva mas sin usarse"""
    d = os.path.join(CACHE, 'obj')
    try:
        nombres = [x for x in os.listdir(d) if x.endswith('.o')]
        if len(nombres) <= maximo:
            return
        por_fecha = sorted(nombres, key=lambda x: os.path.getmtime(os.path.join(d, x)))
        for x in por_fecha[:len(nombres) - maximo // 2]:
            os.remove(os.path.join(d, x))
    except OSError:
        pass


def por_objetos(real, args, salida):
    """compila cada fuente a su objeto (de la cache si ya estaba) y enlaza. None si no se puede (se compila como siempre)"""
    s = separa(args)
    if not s:
        return None
    flags, fuentes, enlace = s
    objs, temporales = {}, []
    for fu in fuentes:
        d = deps_de(real, flags, fu)
        if d is None:
            return None
        clave = hashlib.sha1(json.dumps([os.getcwd(), os.path.realpath(real), sin_includes(flags), fu, sorted(d.items())]).encode()).hexdigest()
        o = os.path.join(CACHE, 'obj', clave + '.o')
        if not os.path.exists(o):
            os.makedirs(os.path.dirname(o), exist_ok=True)
            tmp = o + '.%d.o' % os.getpid()
            r = subprocess.run([real] + flags + ['-c', fu, '-o', tmp])
            if r.returncode:
                if os.path.exists(tmp):
                    os.remove(tmp)
                return r.returncode                   # el error ya salio por la pantalla, como siempre
            if any(huella(x) != h for x, h in d.items()):
                objs[fu] = tmp                        # algo cambio mientras compilaba: se usa, pero no se guarda
                temporales.append(tmp)
                continue
            os.replace(tmp, o)
            poda()
        else:
            try:
                os.utime(o)                           # usado ahora: el ultimo en irse al podar
            except OSError:
                pass
        objs[fu] = o
    enlazar = []
    for x in args:
        enlazar.append(objs.get(x, x) if not x.startswith('-') else x)
    r = subprocess.run([real] + enlazar)
    for v in temporales:
        if os.path.exists(v):
            os.remove(v)
    return r.returncode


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
        if os.path.exists(bin_p) and os.path.getsize(bin_p) > 0 and all(huella(d) == h for d, h in man['deps'].items()):   # SOMA_936: uno vacio no vale
            tmp = salida + '.cache.%d' % os.getpid()
            shutil.copyfile(bin_p, tmp)
            os.chmod(tmp, 0o755)
            os.replace(tmp, salida)
            return 0
    except (OSError, ValueError, KeyError):
        pass
    deps = dependencias(real, args)
    antes = {d: huella(d) for d in deps} if deps else None
    # SOMA_936_CACHE_ATOMICA: se compila a una salida propia y se pone en su sitio de una vez. Varias pruebas en paralelo hacen el
    # mismo ejecutable (las cuatro de video, build/tests/vplay252/vplay_host): escribiendo las dos en la misma ruta, una copiaba a la
    # cache el archivo que la otra acababa de vaciar, y ese ejecutable vacio se servia desde entonces en cada ejecucion.
    propia = salida + '.cc.%d' % os.getpid()
    args2 = list(args)
    args2[args2.index('-o') + 1] = propia
    rc = por_objetos(real, args2, propia) if not os.environ.get('SOMA_SIN_OBJETOS') else None   # SOMA_919_OBJETOS
    if rc is None:
        rc = subprocess.run([real] + args2).returncode
    if os.path.exists(propia):
        if rc or os.path.getsize(propia) == 0:
            os.remove(propia)
        else:
            os.replace(propia, salida)
    if rc or not deps or not os.path.exists(salida) or os.path.getsize(salida) == 0:
        return rc
    # si algo cambio mientras compilaba, no se guarda
    if any(huella(d) != h for d, h in antes.items()):
        return 0
    tmp = bin_p + '.%d' % os.getpid()
    shutil.copyfile(salida, tmp)
    if os.path.getsize(tmp) == 0:                     # SOMA_936: nunca se guarda uno vacio
        os.remove(tmp)
        return 0
    os.replace(tmp, bin_p)
    tmpm = man_p + '.%d' % os.getpid()
    with open(tmpm, 'w') as f:
        json.dump({'deps': antes, 'orden': args}, f)
    os.replace(tmpm, man_p)
    return 0


if __name__ == '__main__':
    sys.exit(main())
