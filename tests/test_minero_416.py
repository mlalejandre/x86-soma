#!/usr/bin/env python3
"""SOMA_416_MINERO: la imagen de disco de El Minero (src/core/minero_img.c) y exfat_pwrite, en el anfitrion y con ASan/UBSan.

  - test_minero_416.c en memoria: imagen limpia, con sectores malos e intermitentes, cortada y seguida en cada fase (40 discos),
    imagen que va por delante o por detras del mapa, mapa de otro disco, sin sitio, destino que falla, 3000 mapas estropeados y
    exfat_pwrite en archivos seguidos y troceados.
  - De archivo a archivo: un disco de 24 MiB al azar. La imagen tiene que ser igual byte a byte (como dd) y su SHA-256 el de
    hashlib (como sha256sum); con sectores malos, esos a ceros y el resto igual; cortada a medias y seguida, igual."""
import hashlib, os, random, subprocess, sys, tempfile
sys.dont_write_bytecode = True

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC = os.environ.get("HOST_CC") or os.environ.get("CC") or "cc"
mal = []


def ck(c, m):
    if not c:
        mal.append(m); print("FALLA:", m)


def compila(td):
    exe = os.path.join(td, "t")
    fuentes = ["tests/test_minero_416.c", "src/core/minero_img.c", "src/core/exfat.c", "src/core/tlscrypto.c", "src/core/crypto.c"]
    r = subprocess.run([CC, "-std=gnu11", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined",
                        "-D_FILE_OFFSET_BITS=64", "-iquote", os.path.join(RAIZ, "src", "core")] + [os.path.join(RAIZ, f) for f in fuentes] + ["-o", exe],
                       capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[-2000:])
        if os.environ.get("HOST_REF"):
            sys.exit("no compila test_minero_416.c")
        print("== test_minero_416: no compila en este equipo (sin ASan?); solo se exige en Linux x86_64: SE OMITE"); sys.exit(0)
    return exe


def corre(exe, *a):
    r = subprocess.run([exe] + [str(x) for x in a], capture_output=True, timeout=900)
    err = r.stderr.decode("utf-8", "replace")
    if r.returncode not in (0, 1) or "AddressSanitizer" in err or "runtime error" in err:
        ck(False, "%s: %s" % (" ".join(map(str, a[:3])), err[-1500:]))
    return r.returncode, r.stdout.decode("utf-8", "replace")


def campos(o):
    d = {}
    for l in o.splitlines():
        p = l.split()
        if p:
            d[p[0]] = p[1:]
    return d


def main():
    with tempfile.TemporaryDirectory() as td:
        exe = compila(td)
        rc, o = corre(exe)
        print(o, end="")
        ck(rc == 0 and "TODO BIEN" in o, "pruebas en memoria")
        rnd = random.Random(416)
        disco = os.path.join(td, "disco.raw")
        datos = bytearray(rnd.randbytes(24 << 20))
        open(disco, "wb").write(datos)
        # limpia: como dd y sha256sum
        img = os.path.join(td, "a.img")
        rc, o = corre(exe, "img", disco, img)
        c = campos(o)
        ck(c.get("R", ["?"])[0] == "1", "termina: " + o)
        ck(open(img, "rb").read() == bytes(datos), "imagen igual al disco (dd)")
        ck(c.get("SHA", ["", ""])[0] == hashlib.sha256(datos).hexdigest() and c["SHA"][1] == "1", "SHA-256 como sha256sum y comparado")
        ck(os.path.exists(img + ".mapa") and "fase 4" in open(img + ".mapa").read(), "mapa terminado")
        print("  de archivo a archivo: 24 MiB iguales (dd) y el mismo SHA-256 (sha256sum)")
        # con sectores malos
        malos = [(1000, 1003), (20000, 20000), (40961, 41100)]
        img = os.path.join(td, "b.img")
        rc, o = corre(exe, "img", disco, img, "malos", ",".join("%d-%d" % m for m in malos))
        c = campos(o)
        esp = bytearray(datos)
        n = 0
        for a, b in malos:
            esp[a * 512:(b + 1) * 512] = bytes((b + 1 - a) * 512); n += b + 1 - a
        ck(c.get("R", ["?"])[0] == "1" and open(img, "rb").read() == bytes(esp), "con malos: esos a ceros, lo demas igual")
        ck(c.get("ILEGIBLES", ["?"])[0] == str(n), "ilegibles %s (esperados %d)" % (c.get("ILEGIBLES"), n))
        ck(c["SHA"][0] == hashlib.sha256(esp).hexdigest() and c["SHA"][1] == "-1", "SHA-256 de la imagen; sin comparar (hubo malos)")
        mapa = open(img + ".mapa").read()
        ck("r 40961 140 ilegible" in mapa and "r 1000 4 ilegible" in mapa, "el mapa lista los ilegibles:\n" + mapa)
        print("  con %d sectores malos: a ceros y apuntados en el mapa" % n)
        # cortada y seguida
        img = os.path.join(td, "c.img")
        vueltas = 0
        while True:
            rc, o = corre(exe, "img", disco, img, "malos", "5000-5010", rnd.randrange(1, 8))
            vueltas += 1
            r = campos(o).get("R", ["?"])[0]
            if r != "-7" or vueltas > 60:
                break
        esp = bytearray(datos); esp[5000 * 512:5011 * 512] = bytes(11 * 512)
        ck(r == "1" and open(img, "rb").read() == bytes(esp), "cortada %d veces y seguida: igual (%s)" % (vueltas - 1, o))
        print("  cortada %d veces y seguida: igual" % (vueltas - 1))
    if mal:
        print("minero_416: %d FALLOS" % len(mal)); return 1
    print("minero_416: TODO BIEN")
    return 0


if __name__ == "__main__":
    sys.exit(main())
