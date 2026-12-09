#!/usr/bin/env python3
"""aplicarparches.py - aplica los parches de SOMA (*.patch) que haya en la raiz del repositorio.

Uso (desde cualquier sitio; trabaja en la carpeta donde esta este archivo):
    python3 aplicarparches.py            aplica los que falten y borra los .patch tratados
    python3 aplicarparches.py --simular  solo dice que haria, sin tocar nada

Para cada .patch, en orden de numero (los acumulados, como 646-649, antes que los sueltos):
  - si ya esta aplicado, o lo cubre otro acumulado de la carpeta, se borra sin tocar nada;
  - si aplica limpio, se aplica y se borra;
  - si no, se prueba con --3way (mezcla como un merge); si quedan conflictos se avisa y el .patch se conserva.
Lo aplicado se apunta en .git/soma_parches_aplicados.txt (no entra en los commits).
"""
import hashlib
import re
import subprocess
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent
REGISTRO = RAIZ / ".git" / "soma_parches_aplicados.txt"
SIMULAR = "--simular" in sys.argv[1:]


def git(*args):
    r = subprocess.run(["git", *args], cwd=RAIZ, capture_output=True, text=True)
    return r.returncode, (r.stdout + r.stderr).strip()


def rango(nombre):
    """'soma_646-649.patch' -> (646, 649); 'parche_650_historial.patch' -> (650, 650)."""
    m = re.search(r"(\d{3,})(?:[-_](\d{3,}))?", nombre)
    if not m:
        return (10**9, 10**9)
    a = int(m.group(1))
    b = int(m.group(2)) if m.group(2) and int(m.group(2)) > a else a
    return (a, b)


def huella(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def registrados():
    if not REGISTRO.exists():
        return set()
    return {l.split()[0] for l in REGISTRO.read_text().splitlines() if l.strip()}


def apunta(p, como):
    if SIMULAR:
        return
    with REGISTRO.open("a") as f:
        f.write(f"{huella(p)} {p.name} {como}\n")


def quita(p):
    if not SIMULAR:
        p.unlink()


def main():
    if git("rev-parse", "--is-inside-work-tree")[0] != 0:
        sys.exit(f"{RAIZ} no es un repositorio git: pon aplicarparches.py en la raiz de x86-soma.")
    parches = sorted(RAIZ.glob("*.patch"), key=lambda p: (rango(p.name)[0], -rango(p.name)[1], p.name))
    if not parches:
        print("No hay parches (.patch) en la raiz del repositorio.")
        return 0
    hechos = registrados()
    rangos = {p: rango(p.name) for p in parches}
    aplicados, saltados, fallidos = [], [], []
    ws = "--whitespace=nowarn"

    for p in parches:
        a, b = rangos[p]
        nombre = p.name
        # 1. ya apuntado como aplicado
        if huella(p) in hechos:
            print(f"= {nombre}: ya estaba aplicado (registro). Lo borro.")
            quita(p); saltados.append(nombre); continue
        # 2. lo cubre un acumulado mayor de la misma carpeta (p. ej. 649 dentro de 646-649)
        mayor = next((q for q in parches if q is not p and rangos[q][0] <= a and b <= rangos[q][1]
                      and rangos[q] != (a, b)), None)
        if mayor is not None:
            print(f"= {nombre}: va incluido en {mayor.name}. Lo borro.")
            quita(p); saltados.append(nombre); continue
        # 3. ya esta en el codigo (se puede deshacer limpio)
        if git("apply", "--check", "-R", ws, nombre)[0] == 0:
            print(f"= {nombre}: ya estaba aplicado. Lo borro.")
            apunta(p, "ya-estaba"); quita(p); saltados.append(nombre); continue
        # 4. aplica limpio
        if git("apply", "--check", ws, nombre)[0] == 0:
            if SIMULAR:
                print(f"+ {nombre}: se aplicaria limpio.")
            else:
                rc, out = git("apply", ws, nombre)
                if rc != 0:
                    print(f"! {nombre}: fallo al aplicarlo:\n{out}"); fallidos.append(nombre); continue
                print(f"+ {nombre}: aplicado.")
                apunta(p, "aplicado"); quita(p)
            aplicados.append(p); continue
        # 5. mezcla de tres vias (cuando has tocado los mismos archivos)
        if SIMULAR:
            print(f"? {nombre}: no aplica limpio; se probaria con --3way.")
            fallidos.append(nombre); continue
        rc, out = git("apply", "--3way", ws, nombre)
        if rc == 0:
            print(f"+ {nombre}: aplicado mezclando (--3way).")
            apunta(p, "3way"); quita(p); aplicados.append(p); continue
        print(f"! {nombre}: no se ha podido aplicar del todo. Lo conservo.\n{out}")
        print("  Revisa los conflictos con 'git status' (marcas <<<<<<< en los archivos) y vuelve a ejecutarme.")
        fallidos.append(nombre)
        break  # los siguientes suelen depender de este

    print()
    print(f"Aplicados: {len(aplicados)}   ya estaban o incluidos: {len(saltados)}   con problemas: {len(fallidos)}"
          + ("   (simulacion: no se ha tocado nada)" if SIMULAR else ""))
    if aplicados and not SIMULAR:
        print("Siguiente paso: 'make test' (pruebas de host) o compila como sueles.")
    return 1 if fallidos else 0


if __name__ == "__main__":
    sys.exit(main())
