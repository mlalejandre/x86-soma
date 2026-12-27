# SOMA_1261_UNIDADES: ensambla tests/asm/pc_s_rom_1261.asm (nasm) y lo deja en src/apps/pc_red_rom.h
import os, subprocess, tempfile
A = os.path.dirname(os.path.abspath(__file__))
with tempfile.TemporaryDirectory() as t:
    s = os.path.join(t, "s.com")
    subprocess.check_call(["nasm", "-f", "bin", "-o", s, os.path.join(A, "pc_s_rom_1261.asm")])
    b = open(s, "rb").read()
o = "/* SOMA_1261_UNIDADES: generado por tests/asm/pc_s_rom_1261.py: D: y S: desde la BIOS, en F000:DA00 */\nstatic const unsigned char PC_SROM[%d] = {\n" % len(b)
for i in range(0, len(b), 20):
    o += "    " + ", ".join("0x%02X" % x for x in b[i:i + 20]) + ",\n"
open(os.path.join(A, "..", "..", "src", "apps", "pc_red_rom.h"), "w").write(o + "};\n")
