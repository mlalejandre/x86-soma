#!/usr/bin/env python3
"""SOMA_643_PROGRAMAS_MODULO: tools/programas_mod.py en el anfitrion: formato de programas.mod (cabecera, tabla, datos alineados a
4096), la cabecera de C con las huellas SHA-256, la lectura de un arreglo .inc, que no reescribe lo que no cambia y que rechaza
nombres largos y arreglos mal formados."""
import hashlib, os, re, struct, subprocess, sys, tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.join(RAIZ, "tools", "programas_mod.py")
fallos = 0


def ck(c, d):
    global fallos
    if not c:
        fallos += 1
        print("  FALLO", d)


def corre(*a):
    return subprocess.run([sys.executable, TOOL, *a], capture_output=True, text=True)


with tempfile.TemporaryDirectory() as d:
    a = os.path.join(d, "a.elf.z"); open(a, "wb").write(b"A" * 5000)
    b = os.path.join(d, "b.elf.z"); open(b, "wb").write(bytes(range(256)) * 3)
    inc = os.path.join(d, "m.inc")
    datos_inc = bytes([7, 0, 255, 128, 1])
    open(inc, "w").write("static const uint8_t lcm_ordenes_blob[5] = {\n  7, 0, 255,\n  128, 1\n};\n")
    mod, h = os.path.join(d, "p.mod"), os.path.join(d, "h.h")
    r = corre(mod, h, "ia=" + a, "cc=" + b, "lcm=" + inc)
    ck(r.returncode == 0, "construye el modulo: " + r.stderr)
    m = open(mod, "rb").read()
    ck(m[:8] == b"SOMAPRG1", "firma")
    n, total = struct.unpack_from("<II", m, 8)
    ck(n == 3 and total == len(m) and total % 4096 == 0, "cuenta y tamano total")
    esperado = {"ia": b"A" * 5000, "cc": bytes(range(256)) * 3, "lcm": datos_inc}
    for i in range(n):
        nom = m[16 + i * 32:16 + i * 32 + 24].rstrip(b"\0").decode()
        off, ln = struct.unpack_from("<II", m, 16 + i * 32 + 24)
        ck(off % 4096 == 0 and off >= 16 + n * 32, nom + ": datos alineados y tras la tabla")
        ck(m[off:off + ln] == esperado.get(nom), nom + ": contenido exacto")
    t = open(h).read()
    ck("#define PROGMOD_N 3" in t and "#define PROGMOD_TOTAL %du" % total in t, "cabecera: cuenta y total")
    for nom, dat in esperado.items():
        hx = ", ".join("0x%02x" % x for x in hashlib.sha256(dat).digest())
        ck(re.search(r'\{ "%s", %du, \{ %s \} \}' % (nom, len(dat), re.escape(hx)), t) is not None, nom + ": huella SHA-256 en la cabecera")
    t0 = os.stat(mod).st_mtime_ns, os.stat(h).st_mtime_ns
    os.utime(mod, ns=(1, 1)); os.utime(h, ns=(1, 1))
    corre(mod, h, "ia=" + a, "cc=" + b, "lcm=" + inc)
    ck(os.stat(mod).st_mtime_ns == 1 and os.stat(h).st_mtime_ns == 1, "si nada cambia no reescribe (el nucleo no se recompila)")
    open(b, "ab").write(b"x")
    corre(mod, h, "ia=" + a, "cc=" + b, "lcm=" + inc)
    ck(os.stat(mod).st_mtime_ns != 1 and os.stat(h).st_mtime_ns != 1, "si cambia un programa reescribe los dos")
    ck(corre(mod, h, "x" * 24 + "=" + a).returncode != 0, "rechaza un nombre de 24 caracteres o mas")
    open(inc, "w").write("static const uint8_t lcm_ordenes_blob[9] = { 1, 2 };\n")
    ck(corre(mod, h, "lcm=" + inc).returncode != 0, "rechaza un arreglo .inc con menos bytes de los que dice")

print("test_programas_mod_643: " + ("todo bien" if not fallos else "%d fallos" % fallos))
sys.exit(1 if fallos else 0)
