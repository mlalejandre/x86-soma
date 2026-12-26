# SOMA_1205_PC_COMPARTIDA: ensambla tests/asm/pc_s_1205.asm (nasm) y deja S.COM en src/apps/pc_red_scom.h
import os, subprocess, tempfile
A = os.path.dirname(os.path.abspath(__file__))
with tempfile.TemporaryDirectory() as t:
    s = os.path.join(t, "s.com")
    subprocess.check_call(["nasm", "-f", "bin", "-o", s, os.path.join(A, "pc_s_1205.asm")])
    b = open(s, "rb").read()
o = "/* SOMA_1205_PC_COMPARTIDA: generado por tests/asm/pc_s_1205.py: S.COM, el residente de la unidad S: */\nstatic const unsigned char PC_SCOM[%d] = {\n" % len(b)
for i in range(0, len(b), 20):
    o += "    " + ", ".join("0x%02X" % x for x in b[i:i + 20]) + ",\n"
open(os.path.join(A, "..", "..", "src", "apps", "pc_red_scom.h"), "w").write(o + "};\n")
