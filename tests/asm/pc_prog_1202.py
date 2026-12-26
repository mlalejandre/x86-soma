# SOMA_1202_PC_MAQUINA: ensambla tests/asm/pc_prog_1202.asm (nasm) y deja sus bytes en tests/pc_prog_1202.h
import os, subprocess, tempfile
A = os.path.dirname(os.path.abspath(__file__))
with tempfile.TemporaryDirectory() as t:
    s = os.path.join(t, "p.bin")
    subprocess.check_call(["nasm", "-f", "bin", "-o", s, os.path.join(A, "pc_prog_1202.asm")])
    b = open(s, "rb").read()
o = "/* SOMA_1202_PC_MAQUINA: generado por tests/asm/pc_prog_1202.py: el disquete de prueba de SOMA PC */\nstatic const unsigned char PC_PROG[%d] = {\n" % len(b)
for i in range(0, len(b), 20):
    o += "    " + ", ".join("0x%02X" % x for x in b[i:i + 20]) + ",\n"
open(os.path.join(A, "..", "pc_prog_1202.h"), "w").write(o + "};\n")
