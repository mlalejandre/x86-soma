#!/usr/bin/env python3
"""SOMA_757_CI_MAC_ENLAZA: compilar Y ENLAZAR una orden de cc como en el Mac de la CI (Apple Silicon), desde Linux, con zig cc
(-target aarch64-macos: cabeceras de macOS y enlazador Mach-O). Lo usan tools/mac_check.py y tools/ci_mac/maccc.py.

Hasta el 756 solo se compilaba (-c): los fallos del enlazador del Mac (simbolos debiles sin definir, opciones de GNU ld) no se
veian hasta que fallaba GitHub. En un Mac de verdad (--nativo en mac_check) se usa el cc del equipo con la orden tal cual."""
import os, re, subprocess, sys, tempfile

SOLO_GNU_LD = ("-Wl,--unresolved-symbols", "-Wl,--wrap", "-Wl,--gc-sections", "-Wl,-z,", "-Wl,--build-id", "-Wl,-T",
               "-Wl,--no-as-needed", "-Wl,--as-needed", "-Wl,-Map", "-Wl,--start-group", "-Wl,--end-group")
QUITAR = {"-static", "-m64", "-mno-red-zone", "-march=x86-64", "-mfpmath=sse", "-pthread", "-no-pie", "-fno-pie", "-rdynamic"}
# simbolos de los sanitizadores: aqui se enlaza sin ellos (zig no trae su biblioteca para macOS); en el Mac si estan
SANITIZADOR = re.compile(r"^_?_?_(asan|sanitizer|ubsan|lsan|msan)_")


def hay_zig():
    return subprocess.run([sys.executable, "-c", "import ziglang"], capture_output=True).returncode == 0


def fuentes(args):
    return [a for a in args if a.endswith((".c", ".cc", ".cpp", ".S", ".s")) and not a.startswith("-")]


def orden_zig(args, salida, deps=None, cxx=False):
    """La orden de zig equivalente a 'cc args' en el Mac, o (None, motivo) si esa orden no puede valer alli."""
    for a in args:
        if a.startswith(SOLO_GNU_LD):
            return None, "el enlazador de macOS no admite " + a
    base, salta = [], False
    asan = any(a.startswith("-fsanitize=") and "address" in a for a in args)
    for a in args:
        if salta:
            salta = False; continue
        if a in ("-o", "-MF", "-MT", "-MQ"):
            salta = True; continue
        if a.startswith(("-fsanitize", "-fno-sanitize", "-L", "-MD", "-MMD", "-MP")) or a in QUITAR:
            continue
        if a.endswith((".o", ".a", ".so")) and not a.startswith("-"):
            return None, None                            # enlaza objetos ya compilados para este equipo: no se puede mirar
        base.append(a)
    z = [sys.executable, "-m", "ziglang", "c++" if cxx else "cc", "-target", "aarch64-macos", "-o", salida, "-UNDEBUG",
         "-fno-sanitize=undefined", "-Wno-unused-command-line-argument"]
    if "-c" not in args:
        z.append("-Wl,--no-gc-sections")                  # SOMA_1103_MAC_ENLAZA: zig tira lo que nadie usa y no miraba los nombres que le faltaban; el ld del Mac los exige todos
    if asan:
        z.append("-D_FORTIFY_SOURCE=0")                   # como Apple clang con ASan (por eso sprintf da "deprecated")
    if deps:
        z += ["-MD", "-MF", deps]
    return z + base, None


def limpia_errores(texto):
    """Quita de la salida de zig lo que en el Mac no seria un error (simbolos de los sanitizadores). Devuelve las lineas de error."""
    lineas, fuera, quitando = texto.splitlines(), [], False
    for l in lineas:
        m = re.match(r"\s*error: undefined symbol: (\S+)", l)
        if m:
            quitando = bool(SANITIZADOR.match(m.group(1)))
        elif not l.startswith((" ", "\t")):
            quitando = False
        if not quitando:
            fuera.append(l)
    return [l for l in fuera if l.strip()]


def prueba(args, cxx=False, deps=None, cwd=None):
    """Compila (y enlaza, si la orden no lleva -c) para macOS. Devuelve (estado, texto): 'bien', 'falla' o 'nose'."""
    if not fuentes(args) or {"-E", "-M", "-MM"} & set(args):
        return "nose", ""
    import shutil
    d = tempfile.mkdtemp(prefix="soma_mac_check_")           # SOMA_758_MAC_NATIVO: una carpeta propia, nunca una fija
    out = os.path.join(d, "salida.o" if "-c" in args else "salida")
    try:
        z, motivo = orden_zig(args, out, deps, cxx)
        if z is None:
            return ("falla", motivo) if motivo else ("nose", "")
        r = subprocess.run(z, capture_output=True, text=True, cwd=cwd)
        if r.returncode == 0:
            return "bien", ""
        err = limpia_errores(r.stderr)
        if not any("error" in l for l in err):
            return "bien", ""
        return "falla", "\n".join(err[:40])
    finally:
        shutil.rmtree(d, ignore_errors=True)
