# SOMA_1290_VENTANA_DOS: ensambla tests/asm/pc_ventana_1290.asm (nasm) y lo deja en src/apps/pc_ventana_rom.h
import os, subprocess, tempfile
A = os.path.dirname(os.path.abspath(__file__))
with tempfile.TemporaryDirectory() as t:
    s = os.path.join(t, "s.com")
    subprocess.check_call(["nasm", "-f", "bin", "-o", s, os.path.join(A, "pc_ventana_1290.asm")])
    b = open(s, "rb").read()
o = "/* SOMA_1290_VENTANA_DOS: generado por tests/asm/pc_ventana_1290.py: la INT 10h con la grafica vigilada, en F000:8600 */\nstatic const unsigned char PC_VENROM[%d] = {\n" % len(b)
for i in range(0, len(b), 20):
    o += "    " + ", ".join("0x%02X" % x for x in b[i:i + 20]) + ",\n"
open(os.path.join(A, "..", "..", "src", "apps", "pc_ventana_rom.h"), "w").write(o + "};\n")
