#!/usr/bin/env python3
# SOMA_1201_PC_CPU: el procesador de SOMA PC (src/apps/pc_cpu.c) contra lo que hizo un 386 de verdad, instruccion a instruccion:
# 1.758.700 casos en 941 archivos (SingleStepTests/80386, licencia MIT; 1,2 GB, se bajan una vez a ~/.cache/soma-sst386).
#   python3 tools/pc_prueba_cpu.py [patron] [--fallos N] [--muestra]   (--muestra rehace tests/pc_cpu_386_1201.dat)
import csv, glob, gzip, os, re, subprocess, sys, tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIR = os.environ.get("SST386", os.path.expanduser("~/.cache/soma-sst386"))
URL = "https://github.com/SingleStepTests/80386"
# lo que se sabe y se acepta (docs/PARCHE_1201_PC_CPU.md): lecturas de un bus sin nada, la errata de IDIV de 8 bits y restos de una falta a medias
CONOCIDOS = 150


def main():
    arg = [a for a in sys.argv[1:] if not a.startswith("--")]
    muestra = "--muestra" in sys.argv
    fallos = sys.argv[sys.argv.index("--fallos") + 1] if "--fallos" in sys.argv else "1"
    if "--fallos" in sys.argv:
        arg = [a for a in arg if a != fallos]
    if not os.path.isdir(os.path.join(DIR, "v1_ex_real_mode")):
        print("bajando las capturas del 386 a", DIR)
        subprocess.check_call(["git", "clone", "-q", "--depth", "1", URL, DIR])
    masc = {}
    with open(os.path.join(DIR, "80386.csv")) as f:
        for x in csv.DictReader(f):
            masc[x["op"] + ("." + x["ex"] if x["ex"] else "")] = x["f_umask"] or "0xFFFF"
    with tempfile.TemporaryDirectory() as t:
        prog, tmp, sal = os.path.join(t, "moo"), os.path.join(t, "a.moo"), os.path.join(t, "muestra.bin")
        subprocess.check_call([os.environ.get("CC", "cc"), "-std=gnu11", "-O2", "-fwrapv", "-w", os.path.join(RAIZ, "tests/pc_moo_1201.c"),
                               os.path.join(RAIZ, "src/apps/pc_cpu.c"), os.path.join(RAIZ, "src/apps/pc_fpu.c"), "-o", prog])
        bien = mal = 0
        for p in sorted(glob.glob(os.path.join(DIR, "v1_ex_real_mode", "*.MOO.gz"))):
            b = os.path.basename(p)[:-7]
            if arg and not re.search(arg[0], b):
                continue
            k = re.sub("^(6766|67|66)(?=.)", "", b)
            with gzip.open(p) as f, open(tmp, "wb") as g:
                g.write(f.read())
            orden = [prog, tmp, masc.get(k, "0xFFFF"), fallos]
            if muestra and k not in ("E4", "E5", "EC", "ED", "6C", "6D"):
                orden += [sal, "1"]
            r = subprocess.run(orden, capture_output=True, text=True)
            m = re.search(r"ok=(\d+) mal=(\d+)", r.stdout)
            if not m:
                print(b, "NO ACABA", r.returncode)
                mal += 1000000
                continue
            bien += int(m[1]); mal += int(m[2])
            if int(m[2]):
                print(b, r.stdout, end="")
        if muestra:
            with open(sal, "rb") as f, open(os.path.join(RAIZ, "tests/pc_cpu_386_1201.dat"), "wb") as g:
                g.write(f.read())
    print("pc_prueba_cpu: %d casos iguales que en el 386, %d distintos: %s" % (bien, mal, "BIEN" if mal <= CONOCIDOS else "MAL"))
    return 0 if mal <= CONOCIDOS else 1


if __name__ == "__main__":
    sys.exit(main())
