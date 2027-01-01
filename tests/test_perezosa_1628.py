#!/usr/bin/env python3
"""SOMA_1628_BSS_PEREZOSO: lo que tiene que cuadrar entre el Makefile, el enlazador y el nucleo para que los arrays grandes de las
aplicaciones vivan sin memoria hasta que se usan. Lee el codigo; si hay un nucleo compilado, mira tambien su ELF."""
import re
import struct
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
n = fallos = 0


def check(c, m):
    global n, fallos
    n += 1
    if not c:
        fallos += 1
        print("FALLO:", m)


def lee(p):
    return (RAIZ / p).read_text(encoding="utf-8", errors="replace")


ld, mk, pz = lee("linker_x86_64.ld"), lee("Makefile"), lee("src/arch/x86_64/perezosa.h")
va = int(re.search(r"#define PZ_VA\s+(0x[0-9A-Fa-f]+)", pz).group(1), 16)
m = re.search(r"\.perezoso (0x[0-9A-Fa-f]+) \(NOLOAD\)", ld)
check(m and int(m.group(1), 16) == va, "la misma direccion en el enlazador y en perezosa.h")
check(re.search(r"perezoso\s+PT_NULL;", ld) and "} :perezoso" in ld, "no es un segmento que GRUB intente cargar")
for s in (".lrodata", ".ldata", ".lbss"):
    check("*(%s*)" % s in ld, "el enlazador recoge %s" % s)
check("-mcmodel=medium" in mk and "-mlarge-data-threshold=" in mk, "opciones de gcc")
# la consola escribe antes de que la zona exista y durante un panico; los drivers hacen DMA; el nucleo la usa desde interrupciones
for d in ("arch/$(ARCH)", "core", "drivers", "fs"):
    regla = re.search(r"\$\(BUILD\)/%%\.o: src/%s/%%\.c[^\n]*\n\t([^\n]*)" % re.escape(d), mk)
    check(regla and "GRANDES" not in regla.group(1), "src/%s se compila sin GRANDES" % d)
check("$(filter %/console.c,$<),,$(GRANDES)" in mk, "console.c, sin GRANDES")
idt = lee("src/arch/x86_64/idt.c")
check(0 < idt.index("pz_fallo(") < idt.index("__start_uacc_fix[], __stop_uacc_fix[];\n        for"), "se atiende antes que las copias con red")
k = lee("src/core/kernel.c")
check(k.index("vmm_apply_protections();") < k.index("pz_inicia();") < k.index("kpti_iniciar();"), "se prepara antes de usarla y antes de KPTI")

elf = RAIZ / "build/x86_64/soma.elf"
if elf.is_file() and elf.stat().st_mtime >= (RAIZ / "linker_x86_64.ld").stat().st_mtime:
    with open(elf, "rb") as f:
        cab = f.read(64)
        phoff, = struct.unpack_from("<Q", cab, 0x20)
        phent, phnum = struct.unpack_from("<HH", cab, 0x36)
        f.seek(phoff)
        ph = f.read(phent * phnum)
    for i in range(phnum):
        tipo, _f, _o, v, _p, fich, mem, _a = struct.unpack_from("<IIQQQQQQ", ph, i * phent)
        check(tipo != 1 or v + mem < 1 << 32, "un segmento que se carga esta por encima de 4 GiB")
        check(v != va or (fich == 0 and mem > 0), "la zona no ocupa sitio en el archivo")
print("[perezosa_1628] %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
