#!/usr/bin/env python3
"""SOMA_650_CI_MAC: compilador "espia" para make comprueba-mac y para tools/mac_check.py --guiones.

Compila con el compilador de verdad (las pruebas corren como siempre) y, ademas, compila la misma orden para macOS en Apple
Silicon con zig cc (aarch64-macos). Lo que no valdria en el Mac se apunta en $SOMA_CI_MAC_LOG.
SOMA_757_CI_MAC_ENLAZA: si la orden enlaza, tambien se enlaza para macOS (tools/ci_mac/zigmac.py): antes solo se compilaba y los
fallos del enlazador del Mac (simbolos debiles sin definir) no se veian. Uso: tools/ci_mac/mac/cc ...
"""
import os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import zigmac
yo = sys.argv[1]; args = sys.argv[2:]
cxx = yo in ("c++", "g++", "clang++")
real = {"clang": "clang", "clang++": "clang++"}.get(yo, "g++" if cxx else "gcc")
r = subprocess.run(["/usr/bin/" + real] + args)
log = os.environ.get("SOMA_CI_MAC_LOG")
if log and r.returncode == 0:
    estado, texto = zigmac.prueba(args, cxx)
    if estado == "falla":
        with open(log, "a") as f:
            f.write("=== " + os.getcwd() + "\n$ " + " ".join(args) + "\n" + "\n".join(texto.splitlines()[:25]) + "\n\n")
sys.exit(r.returncode)
