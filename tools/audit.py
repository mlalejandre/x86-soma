#!/usr/bin/env python3
"""Auditoria estatica ligera de SOMA (solo lectura).

Uso:  python3 tools/audit.py [--root DIR] [--strict] [--top N]

Informa de: funciones C inseguras, marcadores TODO/FIXME, tamano de los
fuentes mas grandes y coherencia de la lista de archivos protegidos entre
ejecutar.py, protected.txt y src/agent/agent_protegidos.h (SOMA_307_SEGURIDAD: con --strict, una diferencia es un fallo).
Con --strict devuelve codigo 1 si hay hallazgos de funciones inseguras.
"""
import argparse
import re
import sys
from pathlib import Path

UNSAFE = ("strcpy", "strcat", "sprintf", "vsprintf", "gets")
SRC_EXT = {".c", ".h", ".s"}


def strip_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def scan_sources(root: Path):
    unsafe, todos, sizes = {}, 0, []
    unsafe_re = re.compile(r"\b(" + "|".join(UNSAFE) + r")\s*\(")
    for p in sorted((root / "src").rglob("*")):
        if p.suffix.lower() not in SRC_EXT or not p.is_file():
            continue
        raw = p.read_text(encoding="utf-8", errors="replace")
        sizes.append((len(raw.splitlines()), p.relative_to(root).as_posix()))
        todos += len(re.findall(r"\b(TODO|FIXME|XXX)\b", raw))
        rel = p.relative_to(root).as_posix()
        # SOMA_299_CI: las libc de los programas de usuario (TinyCC, voz, vplay) DEFINEN estas funciones para los programas que
        # se compilan dentro de SOMA: no son usos inseguros del sistema. Y un nombre dentro de una cadena ("strcpy(") no es una llamada.
        if rel.startswith("src/user/cc/") or rel.endswith("_libc.c"):
            continue
        for i, line in enumerate(strip_comments(raw).splitlines(), 1):
            line = re.sub(r'"(?:[^"\\\n]|\\.)*"', '""', line)
            for m in unsafe_re.finditer(line):
                unsafe.setdefault(p.relative_to(root).as_posix(), []).append((i, m.group(1)))
    return unsafe, todos, sorted(sizes, reverse=True)


# SOMA_650_CI_MAC: lo que rompe la CI de macOS (Apple clang, AArch64) y en Linux pasa sin aviso. Se busca en las pruebas del
# anfitrion (tests/, salvo los programas para el compilador de SOMA) y en src/: asi la CI de Linux lo dice antes que la del Mac.
MAC_TESTS = ("sprintf", "vsprintf", "gets", "tmpnam", "tempnam", "mktemp", "vfork")
# __builtin_setjmp/__builtin_longjmp: clang no los tiene en AArch64. Lo nuevo usa src/core/salto.h; estos ya estaban y sus
# pruebas se omiten en el Mac diciendolo (no compilan alli por otras razones: ensamblador x86, secciones ELF).
SETJMP_PERMITIDOS = {"src/core/salto.h", "src/ui/gui.c", "src/apps/browser.c", "src/apps/web_js_co.c", "src/apps/web_js_api.c",
                     "src/apps/web_js_run.c", "src/apps/web_js_lib4.c", "src/apps/web_js_parse.c", "src/ui/gui_lang.c",
                     "src/apps/web_js_wasm.c"}   # SOMA_833_WASM: se engancha a las excepciones del motor JS (js_throw usa __builtin_longjmp)


def mac_check(root: Path):
    """Devuelve [(archivo, linea, motivo)]."""
    out = []
    fn_re = re.compile(r"\b(" + "|".join(MAC_TESTS) + r")\s*\(")
    sj_re = re.compile(r"\b__builtin_(setjmp|longjmp)\s*\(")
    lit_re = re.compile(r'"(?:[^"\\\n]|\\.)*"')

    def mas_lit(line):
        """"texto" + 2 (sin conversion delante): clang -Wstring-plus-int, error con -Werror"""
        sin_car = re.sub(r"'(?:[^'\\\n]|\\.)'", "' '", line)
        for m in lit_re.finditer(sin_car):
            if re.match(r"\s*\+\s*[\w(]", sin_car[m.end():]) and not sin_car[:m.start()].rstrip().endswith(")"):
                return True
        return False
    files = [p for p in (root / "tests").rglob("*.c") if "cc_265" not in p.parts] if (root / "tests").is_dir() else []
    files += [p for p in (root / "src").rglob("*") if p.suffix in (".c", ".h")]
    for p in sorted(files):
        rel = p.relative_to(root).as_posix()
        if rel.startswith("src/user/"):
            continue                                    # programas de SOMA: no se compilan con el compilador del anfitrion
        raw = p.read_text(encoding="utf-8", errors="replace")
        if "sprintf" not in raw and "__builtin_" not in raw and '"' not in raw:
            continue
        for i, line in enumerate(strip_comments(raw).splitlines(), 1):
            if rel.startswith("tests/") and "asm" not in line and mas_lit(line):
                out.append((rel, i, "cadena + numero (clang -Wstring-plus-int): usa &\"texto\"[n]"))
            sin = re.sub(r'"(?:[^"\\\n]|\\.)*"', '""', line)
            if rel.startswith("tests/"):
                for m in fn_re.finditer(sin):
                    out.append((rel, i, m.group(1) + ": obsoleta en macOS (error con -Werror); usa snprintf/mkstemp"))
            if rel not in SETJMP_PERMITIDOS:
                for m in sj_re.finditer(sin):
                    out.append((rel, i, "__builtin_" + m.group(1) + ": clang no lo tiene en AArch64; usa salto.h"))
    out += mac_debiles(root)                            # SOMA_1102_RED_MAC
    out += mac_secciones_elf(root)                      # SOMA_756_CI_MAC_GESTOR
    out += mac_fugas(root)                              # SOMA_861_CI_GITHUB
    return out


# SOMA_1102_RED_MAC: una referencia debil a algo que puede no estar ("extern int f(void) __attribute__((weak));" y "if (f)") enlaza en Linux y en macOS no: alli un
# nombre sin definir es un error aunque sea debil. Se pone una definicion debil con lo que haya que hacer cuando falta el bueno.
DEBILES_DE_ANTES = {"src/core/ssp.c": 1, "src/net/ip.c": 3, "src/net/tcp.c": 3}
def mac_debiles(root):
    out = []
    for d in ("src/net", "src/core"):
        for p in sorted((root / d).glob("*.c")):
            rel = p.relative_to(root).as_posix(); lineas = strip_comments(p.read_text(encoding="utf-8", errors="replace")).splitlines()
            hay = [i for i, l in enumerate(lineas, 1) if re.search(r"^\s*#pragma weak \w+\s*$|__attribute__\(\(weak\)\)\s*;", l)]
            if len(hay) > DEBILES_DE_ANTES.get(rel, 0):
                out.append((rel, hay[-1], "referencia debil sin definir: en macOS no enlaza; usa una definicion debil"))
    return out


# SOMA_756_CI_MAC_GESTOR: las fuentes incrustadas con ensamblador ELF (".section .rodata" ... ".previous", p. ej. web_font.c) no
# ensamblan en macOS (Mach-O). Una prueba del Makefile que compile uno de esos archivos tiene que ir en "if ...; else ... SE OMITE".
ELF_ASM_RE = re.compile(r'\.section \.rodata|#include\s+"(?:web_fontdata|web_fuentes_extra)\.h"')


def mac_secciones_elf(root: Path):
    mk = root / "Makefile"
    if not mk.is_file():
        return []
    con_elf = set()
    for base in ("src", "tests"):
        d = root / base
        if not d.is_dir():
            continue
        for p in d.rglob("*.c"):
            if ELF_ASM_RE.search(p.read_text(encoding="utf-8", errors="replace")):
                con_elf.add(p.relative_to(root).as_posix())
    out = []
    lineas = mk.read_text(encoding="utf-8", errors="replace").splitlines()
    i = 0
    while i < len(lineas):
        n, linea = i + 1, lineas[i]
        while linea.endswith("\\") and i + 1 < len(lineas):
            i += 1
            linea = linea[:-1] + " " + lineas[i]
        i += 1
        if "[prueba]" not in linea or "SE OMITE" in linea:
            continue
        for f in sorted(con_elf):
            if re.search(r"(?<![\w/])" + re.escape(f) + r"(?!\w)", linea):
                m = re.search(r"\[prueba\] ([\w.-]+)", linea)
                out.append(("Makefile", n, f"{m.group(1) if m else 'prueba'}: compila {f} (secciones ELF, no ensambla en macOS);"
                            " ponla en if ...; else ... SE OMITE"))
                break
    return out


# SOMA_861_CI_GITHUB: macOS no tiene LeakSanitizer y ASAN_OPTIONS=detect_leaks=1 aborta el programa al empezar. En el Makefile
# se usa $(ASAN_FUGAS) y en los guiones de Python ASAN_FUGAS (detect_leaks=0 en darwin); aqui se rechaza el valor escrito a mano
# fuera de esas definiciones.
FUGAS_RE = re.compile(r"detect_leaks=1")


def mac_fugas(root: Path):
    out = []
    files = [root / "Makefile"] if (root / "Makefile").is_file() else []
    if (root / "tests").is_dir():
        files += sorted(p for p in (root / "tests").rglob("*") if p.suffix in (".py", ".sh", ".c"))
    for p in files:
        rel = p.relative_to(root).as_posix()
        for i, line in enumerate(p.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            if not FUGAS_RE.search(line) or line.lstrip().startswith("#"):
                continue
            if re.match(r"\s*ASAN_FUGAS\s*:?=", line):
                continue                                # la definicion (Makefile o Python)
            out.append((rel, i, "detect_leaks=1 aborta en macOS (no hay LeakSanitizer): usa $(ASAN_FUGAS) / ASAN_FUGAS"))
    return out


def protected_sets(root: Path):
    py = set()
    ej = root / "ejecutar.py"
    if ej.is_file():
        m = re.search(r"PROTECTED_FILES\s*=\s*\{(.*?)\}", ej.read_text(encoding="utf-8"), re.S)
        if m:
            py = set(re.findall(r"'([^']+)'", m.group(1)))
    txt = set()
    pt = root / "protected.txt"
    if pt.is_file():
        for line in pt.read_text(encoding="utf-8").splitlines():
            line = line.split("#", 1)[0].strip()   # SOMA_305_LIMPIEZA: como ejecutar.py, sin el comentario del final
            if line:
                txt.add(Path(line).name)
    c = set()
    sh = root / "src/agent/agent_protegidos.h"   # SOMA_307_SEGURIDAD: la lista del SO (antes, protected_list de agent.c)
    if sh.is_file():
        m = re.search(r"agent_protegidos\[\]\s*=\s*\{(.*?)\};", sh.read_text(encoding="utf-8"), re.S)
        if m:
            c = set(re.findall(r'"([^"]+)"', m.group(1)))
    return py, txt, c


def srcfs_check(root: Path) -> int:
    """El formato SRCFS lo comparten el kernel, disk_layout.h y ejecutar.py: deben coincidir."""
    def num(path, pattern):
        p = root / path
        m = re.search(pattern, p.read_text(encoding="utf-8"), re.M) if p.is_file() else None
        return int(m.group(1)) if m else None

    vals = {
        "srcfs.c    SRCFS_INDEX_SECTORS": num("src/fs/srcfs.c", r"#define\s+SRCFS_INDEX_SECTORS\s+(\d+)"),
        "ejecutar   SRCFS_INDEX_SECTORS": num("ejecutar.py", r"^SRCFS_INDEX_SECTORS\s*=\s*(\d+)"),
        "srcfs.c    SRCFS_LBA": num("src/fs/srcfs.c", r"#define\s+SRCFS_LBA\s+(\d+)"),
        "ejecutar   SRCFS_LBA": num("ejecutar.py", r"^SRCFS_LBA\s*=\s*(\d+)"),
        "layout     SRCFS_INDEX": num("src/fs/disk_layout.h", r"#define\s+SOMA_LBA_SRCFS_INDEX\s+(\d+)"),
        "layout     SRCFS_DATA": num("src/fs/disk_layout.h", r"#define\s+SOMA_LBA_SRCFS_DATA\s+(\d+)"),
    }
    print("== Formato SRCFS (kernel / disk_layout.h / ejecutar.py)")
    bad = 0
    if any(v is None for v in vals.values()):
        for k, v in vals.items():
            if v is None:
                print(f"   no se pudo leer: {k}")
        return 1
    sec_k, sec_e = vals["srcfs.c    SRCFS_INDEX_SECTORS"], vals["ejecutar   SRCFS_INDEX_SECTORS"]
    if sec_k != sec_e:
        print(f"   INCOHERENTE: sectores de indice: kernel={sec_k} ejecutar.py={sec_e}"); bad += 1
    if vals["srcfs.c    SRCFS_LBA"] != vals["ejecutar   SRCFS_LBA"] or vals["srcfs.c    SRCFS_LBA"] != vals["layout     SRCFS_INDEX"]:
        print("   INCOHERENTE: el LBA del indice no coincide entre kernel, ejecutar.py y disk_layout.h"); bad += 1
    if vals["layout     SRCFS_DATA"] - vals["layout     SRCFS_INDEX"] != sec_k:
        print(f"   INCOHERENTE: disk_layout.h deja {vals['layout     SRCFS_DATA'] - vals['layout     SRCFS_INDEX']} sectores de indice, el kernel usa {sec_k}"); bad += 1
    if not bad:
        print(f"   coherente: indice de {sec_k} sectores ({sec_k * 512 // 64 - 1} entradas) en LBA {vals['srcfs.c    SRCFS_LBA']}")
    return bad


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", type=Path, default=Path.cwd())
    ap.add_argument("--strict", action="store_true")
    ap.add_argument("--top", type=int, default=8)
    a = ap.parse_args()
    root = a.root.resolve()
    if not (root / "src").is_dir():
        print("ERROR: no hay src/ en", root, file=sys.stderr)
        return 2

    unsafe, todos, sizes = scan_sources(root)
    total = sum(len(v) for v in unsafe.values())
    print(f"== Funciones inseguras ({', '.join(UNSAFE)}): {total} en {len(unsafe)} archivos")
    for f, hits in sorted(unsafe.items(), key=lambda kv: -len(kv[1])):
        print(f"   {len(hits):3d}  {f}  (lineas {', '.join(str(h[0]) for h in hits[:6])}{'...' if len(hits) > 6 else ''})")
    print(f"== Marcadores TODO/FIXME/XXX: {todos}")
    print(f"== Fuentes mas grandes (lineas):")
    for n, f in sizes[:a.top]:
        print(f"   {n:6d}  {f}")

    py, txt, c = protected_sets(root)
    host = py | txt  # ejecutar.py aplica ambas listas (por nombre de archivo)
    existing = {p.name for p in (root / "src").rglob("*") if p.is_file()}
    print("== Archivos protegidos (por nombre de archivo)")
    print(f"   host (ejecutar.py + protected.txt): {len(host)} | dentro del SO (agent_protegidos.h): {len(c)}")
    problemas = 0
    for name in sorted(host | c):
        notas = []
        if name not in existing:
            notas.append("no existe en src/")
        if name not in host:
            notas.append("falta en el host")
        if name not in c:
            notas.append("falta en el SO (agent_protegidos.h)")
        if notas:
            problemas += 1
            print(f"   {name}: {', '.join(notas)}")
    if not problemas:
        print("   coherente")
    srcfs_bad = srcfs_check(root)
    mac = mac_check(root)                                            # SOMA_650_CI_MAC
    print(f"== Compatibilidad con la CI de macOS: {len(mac)} problemas")
    for f, i, motivo in mac[:40]:
        print(f"   {f}:{i}: {motivo}")
    if not mac:
        print("   bien")
    # SOMA_307_SEGURIDAD: con --strict (make ci) tambien falla si el SO y el anfitrion no protegen lo mismo
    return 1 if (a.strict and (total or srcfs_bad or problemas or mac)) else 0


if __name__ == "__main__":
    raise SystemExit(main())
