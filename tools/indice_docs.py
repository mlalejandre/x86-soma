#!/usr/bin/env python3
"""tools/indice_docs.py (SOMA_467_GITHUB) - rehace docs/INDICE.md: un indice de los documentos de cada parche.

    python3 tools/indice_docs.py             escribe docs/INDICE.md
    python3 tools/indice_docs.py --comprobar dice si esta al dia (sale con 1 si no)

Cada parche deja su explicacion en docs/PARCHE_NNN_NOMBRE.md; el indice pone el numero, el titulo (la primera linea # del
documento) y el enlace, de los mas nuevos a los mas viejos. Solo usa Python 3."""
import os
import re
import sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(RAIZ, "docs")
SALIDA = os.path.join(DOCS, "INDICE.md")
NOMBRE = re.compile(r"^PARCHE_(\d+)([A-Z]?)_.*\.md$")


def titulo(ruta):
    try:
        with open(ruta, encoding="utf-8", errors="replace") as f:
            for lin in f:
                lin = lin.strip()
                if lin.startswith("#"):
                    t = lin.lstrip("#").strip()
                    t = re.sub(r"^Parche\s+\d+[A-Z]?\s*[:·\-—]\s*", "", t, flags=re.I)
                    return t.replace("|", "/")
    except OSError:
        pass
    return "(sin titulo)"


def genera():
    filas = []
    for n in os.listdir(DOCS):
        m = NOMBRE.match(n)
        if m:
            filas.append((int(m.group(1)), m.group(2), n, titulo(os.path.join(DOCS, n))))
    filas.sort(key=lambda f: (f[0], f[1], f[2]), reverse=True)
    out = ["# Índice de los parches", "",
           "Un documento por parche, de los más nuevos a los más viejos (lo genera `python3 tools/indice_docs.py`). El historial",
           "resumido está en [CHANGELOG.md](../CHANGELOG.md) y la guía para trabajar en el proyecto en [CLAUDE.md](../CLAUDE.md).", "",
           f"{len(filas)} documentos.", "", "| Parche | Qué trae |", "|---:|---|"]
    for num, letra, nombre, t in filas:
        out.append(f"| {num}{letra} | [{t}]({nombre}) |")
    return "\n".join(out) + "\n"


def main():
    txt = genera()
    if "--comprobar" in sys.argv:
        try:
            with open(SALIDA, encoding="utf-8") as f:
                actual = f.read()
        except OSError:
            actual = ""
        if actual == txt:
            print("docs/INDICE.md: al dia")
            return 0
        print("docs/INDICE.md: no esta al dia (python3 tools/indice_docs.py)")
        return 1
    with open(SALIDA, "w", encoding="utf-8") as f:
        f.write(txt)
    print(f"docs/INDICE.md: {txt.count(chr(10)) - 8} parches")
    return 0


if __name__ == "__main__":
    sys.exit(main())
