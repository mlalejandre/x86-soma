#!/usr/bin/env python3
"""zim_a_soma.py - SOMA_535_WIKI_PC: prepara la Wikipedia para SOMA en el ordenador (macOS o Linux).

SOMA no usa los archivos .zim de Kiwix directamente ni los convierte por su cuenta (convertir dentro de SOMA dejaba el escritorio
a tirones). Este programa convierte el .zim, una sola vez, a una carpeta NOMBRE.swk: el formato de SOMA, troceado en piezas
pequenas que SOMA lee sin pararse. La aplicacion Wikipedia de SOMA la abre sola al enchufar el pendrive.

Uso (desde la raiz del proyecto):
    python3 zim_a_soma.py ARCHIVO.zim                      deja la Wikipedia en /Volumes/USUARIO/Wikipedia (el pendrive de SOMA)
    python3 zim_a_soma.py ARCHIVO.zim /Volumes/USUARIO     lo mismo, diciendo donde
    python3 zim_a_soma.py ARCHIVO.zim ~/Desktop            en el escritorio (luego se copia la carpeta Wikipedia al pendrive)
    python3 zim_a_soma.py --comprobar /Volumes/USUARIO/Wikipedia/NOMBRE.swk     solo comprueba una conversion
Opciones:
    --sin-imagenes   solo el texto: mucho mas pequena
    --compacto       comprime algo mas (tarda casi el doble y ahorra muy poco)
    --borrar-zim     al acabar bien, borra el .zim (y sus partes .zimaa, .zimab...) para dejar sitio
    --forzar         sigue aunque parezca que no hay sitio suficiente
Un .zim partido (.zimaa, .zimab...) se da por su primera parte. Si el destino no se llama Wikipedia, la carpeta NOMBRE.swk va
dentro de DESTINO/Wikipedia (donde la busca SOMA). Lo convertido se escribe primero en una carpeta temporal y solo al acabar bien
ocupa el sitio de la anterior: un corte a medias no deja una Wikipedia rota.

Necesita un compilador de C (cc; en macOS: xcode-select --install): la primera vez se compila tools/zim_a_soma.c, que es la
misma conversion que tenia SOMA (src/apps/swk_conv.c), en build/host/zim_a_soma. Con la Wikipedia entera en espanol (unos
36 GiB) tarda del orden de una hora y necesita unos 2 GiB de memoria; va mas deprisa si el .zim y el destino estan en el disco
del ordenador y luego se copia la carpeta al pendrive.
"""
import argparse
import os
import random
import shutil
import struct
import subprocess
import sys
import time
import zlib

RAIZ = os.path.dirname(os.path.abspath(__file__))
FUENTES = ["tools/zim_a_soma.c", "src/apps/swk_conv.c", "src/apps/swk.c", "src/apps/zim.c", "src/apps/zstd_dec.c", "src/apps/arc_deflate.c"]
CABECERAS = ["src/apps/swk.h", "src/apps/swk_conv.h", "src/apps/zim.h", "src/apps/zstd_dec.h", "src/apps/arc_deflate.h"]
BINARIO = os.path.join(RAIZ, "build", "host", "zim_a_soma")
ARCHIVOS = ["wiki.swk", "entradas.dat", "nombres.dat", "rutas.pag", "rutas.idx", "titulos.pag", "titulos.idx", "bloques.dat"]
CAB, ENT, BLQ, PAG, IDX = 4096, 24, 16, 4096, 64


def gib(n):
    return "%.1f GiB" % (n / 1073741824.0)


def partes_zim(zim):
    """el .zim o, si es partido, todas sus partes (.zimaa, .zimab...)"""
    if zim.lower().endswith(".zimaa"):
        base, r = zim[:-2], []
        for k in range(26 * 26):
            p = base + chr(ord("a") + k // 26) + chr(ord("a") + k % 26)
            if not os.path.isfile(p):
                break
            r.append(p)
        return r
    return [zim] if os.path.isfile(zim) else []


def compila():
    """compila el conversor si no esta o si alguna fuente es mas nueva"""
    fuentes = [os.path.join(RAIZ, f) for f in FUENTES]
    for f in fuentes:
        if not os.path.isfile(f):
            sys.exit("Falta %s: este programa tiene que estar en la raiz del proyecto SOMA." % f)
    if os.path.isfile(BINARIO):
        t = os.path.getmtime(BINARIO)
        if all(os.path.getmtime(f) <= t for f in fuentes + [os.path.join(RAIZ, h) for h in CABECERAS if os.path.isfile(os.path.join(RAIZ, h))]):
            return
    os.makedirs(os.path.dirname(BINARIO), exist_ok=True)
    cc = os.environ.get("CC") or shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
    if not cc:
        sys.exit("No encuentro un compilador de C. En macOS: xcode-select --install (y vuelve a probar).")
    orden = [cc, "-O2", "-I" + os.path.join(RAIZ, "src", "apps"), "-o", BINARIO] + fuentes
    print("Compilo el conversor (solo la primera vez)...")
    r = subprocess.run(orden, cwd=RAIZ)
    if r.returncode != 0 or not os.path.isfile(BINARIO):
        sys.exit("No se pudo compilar el conversor (orden: %s)." % " ".join(orden))


def destino_por_defecto():
    for d in ["/Volumes/USUARIO", "/media/%s/USUARIO" % os.environ.get("USER", ""), "/run/media/%s/USUARIO" % os.environ.get("USER", "")]:
        if os.path.isdir(d):
            return d
    return None


# ---------------------------------------------------------------- comprobar una carpeta .swk (en Python, sin el conversor)
def comprueba(swk, muestras=40, callado=False):
    """lee la carpeta como la lee SOMA y descomprime unos cuantos articulos al azar; devuelve (bien, texto)"""
    def mal(t):
        return False, t
    for f in ARCHIVOS:
        if not os.path.isfile(os.path.join(swk, f)):
            return mal("falta %s" % f)
    with open(os.path.join(swk, "wiki.swk"), "rb") as fh:
        h = fh.read(CAB)
    if len(h) != CAB or h[:8] != b"SOMAWIKI":
        return mal("wiki.swk no es una cabecera de SOMA Wiki")
    ver, ne, principal, nblq, nfich, prut, ptit, ntit = struct.unpack_from("<8I", h, 8)
    if ver != 1:
        return mal("version %d desconocida" % ver)
    nmime = h[41]
    titulo = h[44:140].split(b"\0")[0].decode("utf-8", "replace")
    fecha = h[140:156].split(b"\0")[0].decode("utf-8", "replace")
    mimes = [h[512 + i * 48:512 + i * 48 + 48].split(b"\0")[0].decode("latin-1") for i in range(min(nmime, 32))]
    tam = lambda f: os.path.getsize(os.path.join(swk, f))
    esperado = {"entradas.dat": ne * ENT, "bloques.dat": nblq * BLQ, "rutas.pag": prut * PAG, "rutas.idx": prut * IDX,
                "titulos.pag": ptit * PAG, "titulos.idx": ptit * IDX}
    for f, n in esperado.items():
        if tam(f) != n:
            return mal("%s mide %d bytes y deberia medir %d (copia incompleta?)" % (f, tam(f), n))
    for k in range(nfich):
        if not os.path.isfile(os.path.join(swk, "datos_%03d.dat" % k)):
            return mal("falta datos_%03d.dat" % k)
    nom_tam = tam("nombres.dat")
    fe = open(os.path.join(swk, "entradas.dat"), "rb")
    fb = open(os.path.join(swk, "bloques.dat"), "rb")
    fn = open(os.path.join(swk, "nombres.dat"), "rb")
    datos = {}

    def ficha(i):
        fe.seek(i * ENT)
        return struct.unpack("<5IHBB", fe.read(ENT))

    def contenido(i):
        bloque, desp, n, _dest, _nom, _mime, _ns, tipo = ficha(i)
        if tipo != 0 or bloque >= nblq:
            return None
        fb.seek(bloque * BLQ)
        fich, comp, _p, bdesp, clen, ulen = struct.unpack("<HBBIII", fb.read(BLQ))
        if fich >= nfich:
            return None
        if fich not in datos:
            datos[fich] = open(os.path.join(swk, "datos_%03d.dat" % fich), "rb")
        d = datos[fich]
        d.seek(bdesp)
        c = d.read(clen)
        if len(c) != clen:
            return None
        try:
            u = zlib.decompress(c, -15) if comp == 1 else c
        except zlib.error:
            return None
        if len(u) != ulen or desp + n > ulen:
            return None
        return u[desp:desp + n]

    def nombre(i):
        fn.seek(ficha(i)[4])
        b = fn.read(600).split(b"\0")
        return b[0].decode("utf-8", "replace"), (b[1] if len(b) > 1 else b"").decode("utf-8", "replace")

    try:
        nsart = "C" if h[40] else "A"
        candidatos, rnd, intentos = [], random.Random(535), 0
        while len(candidatos) < muestras and intentos < muestras * 400 and ne:
            intentos += 1
            i = rnd.randrange(ne)
            _b, _d, _n, _de, nom, mime, ns, tipo = ficha(i)
            if nom >= nom_tam or tipo > 2:
                return mal("ficha %d estropeada" % i)
            if tipo == 0 and chr(ns) == nsart and mime < len(mimes) and mimes[mime].startswith("text/html"):
                candidatos.append(i)
        malos = []
        for i in candidatos:
            c = contenido(i)
            if c is None or b"<" not in c[:2000]:
                malos.append(nombre(i)[0])
        if malos:
            return mal("%d de %d articulos de prueba no se leen bien (p. ej. %s)" % (len(malos), len(candidatos), malos[0]))
        if principal != 0xFFFFFFFF:
            dest, tipo = ficha(principal)[3], ficha(principal)[7]
            if tipo == 1 and dest >= ne:
                return mal("la portada apunta fuera")
        with open(os.path.join(swk, "titulos.idx"), "rb") as fi:
            claves = [fi.read(IDX) for _ in range(min(ptit, 2000))]
        ks = [k[1:1 + k[0]] for k in claves]
        if any(ks[j] > ks[j + 1] for j in range(len(ks) - 1)):
            return mal("el indice de titulos no esta ordenado")
        ejemplo = nombre(candidatos[0]) if candidatos else ("", "")
    finally:
        fe.close(); fb.close(); fn.close()
        for d in datos.values():
            d.close()
    total = sum(tam(f) for f in os.listdir(swk) if os.path.isfile(os.path.join(swk, f)))
    return True, "%s (%s): %d entradas, %d titulos, %s en %d archivos de datos; %d articulos de prueba leidos bien (p. ej. \"%s\")" % (
        titulo or "Wikipedia", fecha, ne, ntit, gib(total), nfich, len(candidatos), ejemplo[1] or ejemplo[0])


# ---------------------------------------------------------------- convertir
def convierte(a):
    partes = partes_zim(a.zim)
    if not partes:
        sys.exit("No encuentro %s" % a.zim)
    tam_zim = sum(os.path.getsize(p) for p in partes)
    destino = a.destino or destino_por_defecto()
    if not destino:
        sys.exit("Di donde dejarla (por ejemplo /Volumes/USUARIO, la particion de usuario del pendrive de SOMA, o ~/Desktop).")
    destino = os.path.abspath(os.path.expanduser(destino))
    if not os.path.isdir(destino):
        sys.exit("No existe la carpeta %s" % destino)
    if os.path.basename(destino.rstrip("/")).lower() != "wikipedia":
        destino = os.path.join(destino, "Wikipedia")
    os.makedirs(destino, exist_ok=True)
    base = os.path.basename(partes[0])
    nombre = base[:base.lower().rfind(".zim")] if ".zim" in base.lower() else base
    final = os.path.join(destino, nombre + ".swk")
    temporal = os.path.join(destino, ".zim_a_soma_temporal")
    libre = shutil.disk_usage(destino).free
    viejo = 0
    if os.path.isdir(final):
        viejo = sum(os.path.getsize(os.path.join(final, f)) for f in os.listdir(final) if os.path.isfile(os.path.join(final, f)))
    necesita = int(tam_zim * (0.75 if a.sin_imagenes else 1.25)) + (256 << 20)
    print("ZIM:     %s (%s%s)" % (partes[0], gib(tam_zim), ", %d partes" % len(partes) if len(partes) > 1 else ""))
    print("Destino: %s  (libres %s)" % (final, gib(libre)))
    if libre + viejo < necesita and not a.forzar:
        sys.exit("Puede que no quepa: hacen falta unos %s y hay %s libres. Deja sitio o usa --forzar." % (gib(necesita), gib(libre)))
    compila()
    if os.path.isdir(temporal):
        shutil.rmtree(temporal)
    os.makedirs(temporal)
    env = dict(os.environ)
    env["ZIM_A_SOMA_NIVEL"] = "6" if a.compacto else "4"
    orden = [BINARIO] + (["--sin-imagenes"] if a.sin_imagenes else []) + [partes[0], temporal]
    t0 = time.time()
    try:
        r = subprocess.run(orden, env=env)
    except KeyboardInterrupt:
        shutil.rmtree(temporal, ignore_errors=True)
        sys.exit("\nCancelado (no se ha tocado lo que ya hubiera).")
    hecho = os.path.join(temporal, nombre + ".swk")
    if r.returncode != 0 or not os.path.isdir(hecho):
        shutil.rmtree(temporal, ignore_errors=True)
        sys.exit("La conversion fallo (no se ha tocado lo que ya hubiera).")
    print("Compruebo lo convertido...")
    ok, texto = comprueba(hecho)
    if not ok:
        shutil.rmtree(temporal, ignore_errors=True)
        sys.exit("Lo convertido no esta bien: %s. No se ha tocado lo que ya hubiera." % texto)
    if os.path.isdir(final):
        shutil.rmtree(final)
    os.rename(hecho, final)
    shutil.rmtree(temporal, ignore_errors=True)
    print("Hecho en %d min: %s" % (round((time.time() - t0) / 60), texto))
    print("Carpeta: %s" % final)
    otros = [f for f in os.listdir(destino) if f.lower().endswith(".swk") and os.path.join(destino, f) != final]
    if otros:
        print("Aviso: en %s hay otras Wikipedias convertidas (%s); SOMA abre la mas nueva. Puedes borrar las que sobren." % (destino, ", ".join(otros)))
    if a.borrar_zim:
        for p in partes:
            os.remove(p)
        print("Borrado el .zim (%s liberados)." % gib(tam_zim))
    elif os.path.dirname(os.path.abspath(partes[0])) == destino:
        print("El .zim ya no hace falta: puedes borrarlo (SOMA no lo usa) o volver a ejecutar con --borrar-zim.")
    if not destino.startswith(("/Volumes/USUARIO", "/media/", "/run/media/")):
        print("Copia la carpeta %s a la carpeta Wikipedia de la particion USUARIO del pendrive de SOMA." % os.path.basename(final))
    print("Expulsa el pendrive con cuidado antes de sacarlo. En SOMA, la aplicacion Wikipedia la abre sola.")


def main():
    p = argparse.ArgumentParser(description="Prepara un .zim de Kiwix (Wikipedia) para SOMA.", epilog="Detalle: python3 zim_a_soma.py --ayuda")
    p.add_argument("zim", nargs="?", help="el .zim (o la primera parte .zimaa)")
    p.add_argument("destino", nargs="?", help="donde dejarla (por defecto /Volumes/USUARIO, el pendrive de SOMA)")
    p.add_argument("--sin-imagenes", action="store_true", help="solo el texto (mucho mas pequena)")
    p.add_argument("--compacto", action="store_true", help="comprime algo mas (tarda casi el doble)")
    p.add_argument("--borrar-zim", action="store_true", help="borra el .zim al acabar bien")
    p.add_argument("--forzar", action="store_true", help="sigue aunque parezca que no hay sitio")
    p.add_argument("--comprobar", metavar="CARPETA.swk", help="solo comprueba una carpeta ya convertida")
    p.add_argument("--ayuda", action="store_true", help="explicacion completa")
    a = p.parse_args()
    if a.ayuda:
        print(__doc__)
        return
    if a.comprobar:
        ok, texto = comprueba(os.path.expanduser(a.comprobar))
        print(("Bien: " if ok else "MAL: ") + texto)
        sys.exit(0 if ok else 1)
    if not a.zim:
        p.print_help()
        sys.exit(2)
    convierte(a)


if __name__ == "__main__":
    main()
