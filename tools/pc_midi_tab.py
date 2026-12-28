#!/usr/bin/env python3
"""SOMA_1268_MIDI: las tablas de src/apps/pc_midi.inc (seno, notas, volumenes) en src/apps/pc_midi_tab.h. GM_GAN, lo que hay que subir o bajar cada instrumento para que todos
suenen igual de fuerte, lo mide test_pc_midi_1268 con GANANCIAS=1."""
import math, os, re
HZ = 49716.0
A = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "apps", "pc_midi_tab.h")
gan = [64] * 72
if os.path.exists(A):
    m = re.search(r"GM_GAN\[72\] = \{([^}]*)\}", open(A).read())
    if m:
        gan = [int(x) for x in m.group(1).split(",") if x.strip()]
if os.environ.get("GAN"):
    gan = [int(x) for x in os.environ["GAN"].split()]
def t(tipo, n, v):
    return "static const %s %s[%d] = {\n" % (tipo, n, len(v)) + "".join("    " + ", ".join(str(x) for x in v[i:i + 24]) + ",\n" for i in range(0, len(v), 24)) + "};\n"
o = "/* SOMA_1268_MIDI: tablas de pc_midi.inc, hechas por tools/pc_midi_tab.py */\n"
o += "#define GM_NOTA0 %du\n#define GM_VIB %du\n" % (round(440 * 2 ** (-69 / 12) * 2 ** 40 / HZ), round(5.4 * 2 ** 32 / HZ))
o += t("int16_t", "GM_SEN", [round(32767 * math.sin(2 * math.pi * i / 1024)) for i in range(1024)])
o += t("uint32_t", "GM_POT", [round(65536 * 2 ** (i / 192)) for i in range(193)])
o += t("uint16_t", "GM_RAIZ", [round(256 * math.sqrt(i / 127)) for i in range(128)])
o += t("uint16_t", "GM_LARGO", [round(256 * 2 ** ((60 - i) / 22)) for i in range(128)])
o += t("uint16_t", "GM_AGUDO", [round(256 * (2 ** ((60 - i) / 18) if i > 60 else 1 + (60 - i) / 120)) for i in range(128)])
o += t("uint16_t", "GM_GAN", gan)
open(A, "w").write(o)
