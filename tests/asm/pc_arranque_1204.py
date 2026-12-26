# SOMA_1204_PC_DISCO: ensambla tests/asm/pc_arranque_1204.asm (nasm) y deja sus bytes en src/apps/pc_fat_arranque.h
import os, subprocess, tempfile
A = os.path.dirname(os.path.abspath(__file__))
with tempfile.TemporaryDirectory() as t:
    s = os.path.join(t, "a.bin")
    subprocess.check_call(["nasm", "-f", "bin", "-o", s, os.path.join(A, "pc_arranque_1204.asm")])
    b = open(s, "rb").read()
assert len(b) == 1024


def tabla(n, x):
    return "static const unsigned char %s[%d] = {\n" % (n, len(x)) + "".join("    " + ", ".join("0x%02X" % y for y in x[i:i + 20]) + ",\n" for i in range(0, len(x), 20)) + "};\n"


o = "/* SOMA_1204_PC_DISCO: generado por tests/asm/pc_arranque_1204.py: los sectores de arranque de un disco duro nuevo */\n" + tabla("PCF_MBR", b[:446]) + tabla("PCF_VBR", b[512:])
open(os.environ.get("SALIDA") or os.path.join(A, "..", "..", "src", "apps", "pc_fat_arranque.h"), "w").write(o)
