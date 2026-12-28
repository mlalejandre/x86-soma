# SOMA_1289_DISCO_WINDOWS: ensambla tests/asm/pc_hd_1289.asm (nasm) y lo deja en src/apps/pc_hd_rom.h
import os, subprocess, tempfile
A = os.path.dirname(os.path.abspath(__file__))
with tempfile.TemporaryDirectory() as t:
    s = os.path.join(t, "s.com")
    subprocess.check_call(["nasm", "-f", "bin", "-o", s, os.path.join(A, "pc_hd_1289.asm")])
    b = open(s, "rb").read()
o = "/* SOMA_1289_DISCO_WINDOWS: generado por tests/asm/pc_hd_1289.py: la INT 13h por los puertos del disco, en F000:8400 */\nstatic const unsigned char PC_HDROM[%d] = {\n" % len(b)
for i in range(0, len(b), 20):
    o += "    " + ", ".join("0x%02X" % x for x in b[i:i + 20]) + ",\n"
open(os.path.join(A, "..", "..", "src", "apps", "pc_hd_rom.h"), "w").write(o + "};\n")
