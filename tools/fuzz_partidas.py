#!/usr/bin/env python3
"""SOMA_917_PARTIDAS_SEGURAS: barrido de las partidas guardadas de todas las consolas (make fuzz-partidas).

Para cada consola se juega su ROM de prueba, se guarda una partida y, en cada 4 bytes de la partida, se escriben valores extremos
(0, -1, 0x80000000, 0x7FFFFFFF, 0x00010000 y el byte 0xFF); se carga con la ROM buena y se juegan 2 cuadros
(tests/fuzz_consolas_571.c, modo «barrido»), con ASan y UBSan y -fwrapv como emusvc. Encuentra el campo que la carga se cree:
un banco, un indice, un reloj (bucles sin fin) o un puntero.

Las partidas grandes no se barren enteras: los primeros y los ultimos 16 KB (registros, bancos, relojes) cada 4 bytes; lo de en
medio (memorias), cada 64 bytes (cada 512 en las de mas de 2 MB). Va en trozos de 2 KB en paralelo; un fallo para solo su trozo
y queda en build/fuzz/partidas_fallos.txt con la traza de ASan.

    python3 tools/fuzz_partidas.py --prepara        genera las ROM de prueba
    python3 tools/fuzz_partidas.py [consolas...]    barre (todas si no se dice ninguna)
"""
import multiprocessing as mp
import os
import subprocess
import sys

RAIZ = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
BIN = os.path.join(RAIZ, "build", "fuzz", "fuzz_partidas_917")
FALLOS = os.path.join(RAIZ, "build", "fuzz", "partidas_fallos.txt")
T = "build/tests/"
CONSOLAS = {   # consola: archivos (ROM y BIOS de prueba)
    "md": [], "nes": [T + "nes_prueba_379.nes"], "sms": [T + "sms_prueba_378.sms"], "snes": [T + "snes_prueba_380.sfc"],
    "a26": [T + "a26_prueba_690.a26"], "sg": [T + "sg_prueba_703.sg"], "cv": [T + "cv_prueba_704.col", T + "cv_bios_704.rom"],
    "msx": [T + "msx_prueba_705.rom", T + "msx_bios_705.rom"], "pce": [T + "pce_prueba_706.pce"], "gb": [T + "gb_prueba_707.gb"],
    "a78": [T + "a78_prueba_708.a78"], "ws": [T + "ws_prueba_709.ws"], "gba": [T + "gba_prueba_710.gba"], "32x": [T + "s32x_prueba_711.32x"],
    "lynx": [T + "lynx_prueba_712.lnx"], "ngp": [T + "ngp_prueba_713.ngc"], "ng": [T + "ng_prueba_692.neo", T + "ng_bios_692.rom"],
    "cpc": [T + "cpc_736/prueba_736.sna", T + "cpc_736/sistema_736.rom"], "c64": [T + "c64_744/prueba_744.prg", T + "c64_744/kernal_744.rom"],
    "mcd": [T + "mcd_716/prueba_716.scd"], "ngcd": [T + "ngcd_715/prueba_715.scd"],
}
PREPARA = [
    ("a26_rom_690.py", [T + "a26_prueba_690.a26"]), ("a78_rom_708.py", [T + "a78_prueba_708.a78"]), ("c64_prueba_744.py", [T + "c64_744"]),
    ("cpc_prueba_736.py", [T + "cpc_736"]), ("cv_bios_704.py", [T + "cv_bios_704.rom"]), ("cv_rom_704.py", [T + "cv_prueba_704.col"]),
    ("gb_rom_707.py", [T + "gb_prueba_707.gb"]), ("gba_rom_710.py", [T + "gba_prueba_710.gba"]), ("lynx_rom_712.py", [T + "lynx_prueba_712.lnx"]),
    ("mcd_disco_716.py", [T + "mcd_716"]), ("msx_bios_705.py", [T + "msx_bios_705.rom"]), ("msx_rom_705.py", [T + "msx_prueba_705.rom"]),
    ("nes_rom_379.py", [T + "nes_prueba_379.nes"]), ("ng_rom_692.py", [T + "ng_prueba_692.neo", T + "ng_bios_692.rom"]),
    ("ngcd_disco_715.py", [T + "ngcd_715"]), ("ngp_rom_713.py", [T + "ngp_prueba_713.ngc"]), ("pce_rom_706.py", [T + "pce_prueba_706.pce"]),
    ("s32x_rom_711.py", [T + "s32x_prueba_711.32x"]), ("sg_rom_703.py", [T + "sg_prueba_703.sg"]), ("sms_rom_378.py", [T + "sms_prueba_378.sms"]),
    ("snes_rom_380.py", [T + "snes_prueba_380.sfc"]), ("ws_rom_709.py", [T + "ws_prueba_709.ws"]),
]
ENV = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")


def tam(c):
    """el tamano de la partida: un barrido con un paso enorme solo toca el byte 8 y dice cuantos bytes tiene"""
    r = subprocess.run([BIN, c, "barrido:999999999", "1"] + CONSOLAS[c], cwd=RAIZ, capture_output=True, text=True, env=ENV, timeout=600)
    for l in r.stdout.splitlines():
        if " barrido: " in l and " bytes de partida" in l:
            return 8 + int(l.split(" en ")[1].split()[0])
    raise SystemExit("%s: no se pudo guardar la partida de prueba:\n%s" % (c, (r.stdout + r.stderr)[-1500:]))


def trozos(c):
    t = tam(c)
    out = []

    def pon(a, b, paso):
        for d in range(a, b, 2048):
            out.append((c, paso, d, min(b, d + 2048)))
    if t <= 100000:
        pon(8, t, 4)
    else:
        pon(8, 16384, 4); pon(16384, t - 16384, 64 if t < 2000000 else 512); pon(t - 16384, t, 4)
    return out


def uno(tr):
    c, paso, d, h = tr
    r = subprocess.run([BIN, c, "barrido:%d:%d:%d" % (paso, d, h), "1"] + CONSOLAS[c], cwd=RAIZ, capture_output=True, text=True,
                       env=ENV, timeout=7200)
    return None if r.returncode == 0 else (c, d, h, paso, r.returncode, (r.stdout + r.stderr)[-3000:])


def main():
    if "--prepara" in sys.argv[1:]:
        for py, args in PREPARA:
            subprocess.run([sys.executable, os.path.join(RAIZ, "tests", py)] + args, cwd=RAIZ, check=True, stdout=subprocess.DEVNULL)
        return 0
    if not os.path.exists(BIN):
        print("falta %s: make fuzz-partidas" % BIN)
        return 2
    cs = [c for c in sys.argv[1:] if c in CONSOLAS] or list(CONSOLAS)
    tareas = [t for c in cs for t in trozos(c)]
    if os.path.exists(FALLOS):
        os.remove(FALLOS)
    print("fuzz_partidas: %d consolas, %d trozos" % (len(cs), len(tareas)), flush=True)
    fallos = 0
    with mp.Pool(os.cpu_count() or 2) as p:
        for i, res in enumerate(p.imap_unordered(uno, tareas)):
            if res:
                fallos += 1
                c, d, h, paso, rc, txt = res
                with open(FALLOS, "a") as f:
                    f.write("=== %s bytes %d-%d cada %d (salida %d)\n%s\n" % (c, d, h, paso, rc, txt))
                print("  FALLO %s bytes %d-%d (%s)" % (c, d, h, "bucle sin fin" if rc == 3 else "ASan/UBSan"), flush=True)
            if (i + 1) % 200 == 0:
                print("  %d de %d" % (i + 1, len(tareas)), flush=True)
    print("fuzz_partidas: %s" % ("TODO BIEN" if not fallos else "%d trozos con fallos: %s" % (fallos, FALLOS)))
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit(main())
