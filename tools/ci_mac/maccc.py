#!/usr/bin/env python3
"""SOMA_650_CI_MAC: compilador "espia" para make comprueba-mac.

Compila con el compilador de verdad (las pruebas corren como siempre) y, ademas, compila cada .c contra las cabeceras de macOS
para Apple Silicon con zig cc (aarch64-macos). Lo que no compilaria en el Mac se apunta en $SOMA_CI_MAC_LOG.
Como Apple clang: con ASan no hay _FORTIFY_SOURCE (por eso sprintf da "deprecated"). Uso: tools/ci_mac/mac/cc ...
"""
import os, subprocess, sys, tempfile
yo = sys.argv[1]; args = sys.argv[2:]
cxx = yo in ("c++", "g++", "clang++")
real = {"clang": "clang", "clang++": "clang++"}.get(yo, "g++" if cxx else "gcc")
r = subprocess.run(["/usr/bin/" + real] + args)
srcs = [a for a in args if a.endswith((".c", ".cc", ".cpp")) and not a.startswith("-")]
log = os.environ.get("SOMA_CI_MAC_LOG")
if log and srcs and r.returncode == 0 and not {"-E", "-M", "-MM"} & set(args):
    base, skip = [], False
    for a in args:
        if skip: skip = False; continue
        if a == "-o": skip = True; continue
        if a.startswith(("-fsanitize", "-fno-sanitize", "-Wl,", "-l", "-L")) or a in ("-c", "-static", "-m64", "-mno-red-zone", "-march=x86-64"): continue
        if a.endswith((".o", ".a", ".so")) or a in srcs: continue
        base.append(a)
    extra = ["-D_FORTIFY_SOURCE=0"] if any(a.startswith("-fsanitize=") and "address" in a for a in args) else []
    err = ""
    os.makedirs("/tmp/soma_ci_mac", exist_ok=True)
    for s in srcs:
        fd, out = tempfile.mkstemp(suffix=".o", dir="/tmp/soma_ci_mac"); os.close(fd)
        z = subprocess.run([sys.executable, "-m", "ziglang", "c++" if cxx else "cc", "-target", "aarch64-macos", "-c", "-o", out,
                            "-UNDEBUG", "-Wno-unused-command-line-argument"] + extra + base + [s], capture_output=True, text=True)
        os.unlink(out)
        if z.returncode: err += z.stderr
    if err:
        with open(log, "a") as f:
            f.write("=== " + os.getcwd() + "\n$ " + " ".join(args) + "\n" + "\n".join(err.splitlines()[:25]) + "\n\n")
sys.exit(r.returncode)
