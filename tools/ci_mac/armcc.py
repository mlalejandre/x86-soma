#!/usr/bin/env python3
"""SOMA_650_CI_MAC: compilador para make comprueba-arm. Compila para AArch64 como en un Mac con Apple Silicon (char con signo, sin
__builtin_setjmp como Apple clang) y deja en la salida un lanzador con qemu-aarch64. Sin ASan (no va bajo qemu-user)."""
import os, subprocess, sys
yo = sys.argv[1]; args = sys.argv[2:]
cxx = yo in ("c++", "g++", "clang++")
if {"-shared", "-E", "-M", "-MM"} & set(args):
    sys.exit(subprocess.run(["/usr/bin/" + ("g++" if cxx else "gcc")] + args).returncode)
if any(x.startswith("-Wl,--unresolved-symbols") for x in args):            # el ld de macOS no lo admite: alli no enlaza
    sys.stderr.write("comprueba-arm: el enlazador de macOS no admite --unresolved-symbols\n"); sys.exit(1)
a = []
for x in args:
    if x.startswith("-fsanitize=") and "address" in x:
        resto = ",".join(p for p in x.split("=", 1)[1].split(",") if p != "address")
        if resto: a.append("-fsanitize=" + resto)
        continue
    if x in ("-m64", "-mno-red-zone", "-march=x86-64", "-mfpmath=sse") or x.startswith(("-msse", "-mavx")): continue
    a.append(x)
enlaza = not ({"-c", "-S"} & set(a))
out = a[a.index("-o") + 1] if "-o" in a else ("a.out" if enlaza else None)
if enlaza:
    if "-o" in a: a[a.index("-o") + 1] = out + ".arm"
    else: a += ["-o", out + ".arm"]
aqui = os.path.dirname(os.path.abspath(__file__))
r = subprocess.run(["aarch64-linux-gnu-" + ("g++" if cxx else "gcc"), "-fsigned-char", "-Wno-psabi", "-include", aqui + "/arm/clangsim.h"] + a)
if r.returncode == 0 and enlaza:
    with open(out, "w") as f:
        f.write('#!/bin/sh\nexec qemu-aarch64 -L /usr/aarch64-linux-gnu "%s" "$@"\n' % os.path.abspath(out + ".arm"))
    os.chmod(out, 0o755)
sys.exit(r.returncode)
