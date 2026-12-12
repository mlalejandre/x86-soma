#!/usr/bin/env python3
"""aplicarparches.py - aplica los parches de SOMA (*.patch) que haya en la raiz del repositorio, uno por commit.

Uso (desde cualquier sitio; trabaja en la carpeta donde esta este archivo):
    python3 aplicarparches.py            aplica los que falten y borra los .patch tratados
    python3 aplicarparches.py --simular  solo dice que haria, sin tocar nada

SOMA_751_PUBLICAR: cada parche entra como un commit (git am, con el autor y el mensaje que trae), asi tu copia nunca acumula
cambios sueltos y publicar en GitHub es un git push (python3 publicar.py). Las reglas:
  - Solo empieza con la copia limpia: si hay cambios sin confirmar, dice cuales y no toca nada.
  - Van en orden de numero (los acumulados, como 690-750, antes que los sueltos).
  - Si un parche ya esta en tu historial (su numero en el asunto de un commit, o dentro de unos "parches A a B"), lo cubre un
    acumulado de la carpeta o ya esta en el codigo, se borra sin tocar nada.
  - Un parche de git format-patch (empieza por "From ") entra con git am --3way; un diff suelto (un acumulado), con
    git apply --index y un commit "Parches A a B".
  - Si uno no entra, se deshace ENTERO (git am --abort): la copia queda exactamente como estaba, el .patch se conserva y no se
    sigue con los demas (suelen depender de el). Nunca deja conflictos a medias.
Lo aplicado se apunta tambien en .git/soma_parches_aplicados.txt (no entra en los commits).
"""
import hashlib
import re
import subprocess
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent
REGISTRO = RAIZ / ".git" / "soma_parches_aplicados.txt"
SIMULAR = "--simular" in sys.argv[1:]
WS = "--whitespace=nowarn"


def git(*args):
    r = subprocess.run(["git", *args], cwd=RAIZ, capture_output=True, text=True)
    return r.returncode, (r.stdout + r.stderr).strip()


def rango(nombre):
    """'parche_acumulado_690_750.patch' -> (690, 750); 'parche_751_publicar.patch' -> (751, 751)."""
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
    if not SIMULAR:
        with REGISTRO.open("a") as f:
            f.write(f"{huella(p)} {p.name} {como}\n")


def quita(p):
    if not SIMULAR:
        p.unlink()


def sucio():
    """Cambios sin confirmar, sin contar los .patch de la raiz (son los que se van a aplicar)."""
    rc, out = git("status", "--porcelain", "--untracked-files=all")
    lineas = []
    for l in out.splitlines():
        ruta = l[3:].strip().strip('"')
        if l.startswith("?? ") and "/" not in ruta and ruta.endswith(".patch"):
            continue
        lineas.append(l)
    return lineas


def a_medias():
    """Un git am o un rebase que se quedo sin acabar (de otra vez)."""
    g = RAIZ / ".git"
    return (g / "rebase-apply").exists() or (g / "rebase-merge").exists() or (g / "MERGE_HEAD").exists()


def numeros_en_historial():
    """Los parches que ya estan en tus commits: SOMA_NNN, "Parche NNN" o "parches A a B" en el asunto."""
    rc, out = git("log", "--format=%s")
    hechos = set()
    if rc != 0:
        return hechos
    for s in out.splitlines():
        for m in re.finditer(r"\bSOMA_(\d{3,})\b", s):
            hechos.add(int(m.group(1)))
        for m in re.finditer(r"\b[Pp]arche (\d{3,})\b", s):
            hechos.add(int(m.group(1)))
        for m in re.finditer(r"\b[Pp]arches (\d{3,}) a (\d{3,})\b", s):
            a, b = int(m.group(1)), int(m.group(2))
            if 0 < b - a < 2000:
                hechos.update(range(a, b + 1))
    return hechos


def es_mbox(p):
    cab = p.read_bytes()[:4096].decode("utf-8", "replace")
    return cab.startswith("From ") and "\nSubject:" in cab


def aplica(p, a, b):
    """Aplica un parche como un commit. Devuelve (bien, texto). Si falla, deja la copia como estaba."""
    nombre = p.name
    if es_mbox(p):
        rc, out = git("am", "--3way", WS, nombre)
        if rc == 0:
            return True, "commit con git am"
        git("am", "--abort")                                # SOMA_751: nunca a medias
        return False, out
    rc, out = git("apply", "--check", WS, nombre)
    if rc != 0:
        return False, out
    rc, out = git("apply", "--index", WS, nombre)
    if rc != 0:
        git("reset", "--hard", "-q", "HEAD")
        return False, out
    msg = f"Parches {a} a {b} (acumulado)" if b > a else f"Parche {a}"
    rc, out = git("commit", "-q", "-m", msg + f"\n\nAplicado por aplicarparches.py desde {nombre}.")
    if rc != 0:
        git("reset", "--hard", "-q", "HEAD")
        return False, out
    return True, f"commit \"{msg}\""


def main():
    if git("rev-parse", "--is-inside-work-tree")[0] != 0:
        sys.exit(f"{RAIZ} no es un repositorio git: pon aplicarparches.py en la raiz de x86-soma.")
    if a_medias():
        print("Hay un 'git am', un rebase o un merge sin acabar de otra vez. Primero deshazlo:")
        print("    git am --abort      (o git rebase --abort, o git merge --abort)")
        return 2
    parches = sorted(RAIZ.glob("*.patch"), key=lambda p: (rango(p.name)[0], -rango(p.name)[1], p.name))
    if not parches:
        print("No hay parches (.patch) en la raiz del repositorio.")
        return 0
    cambios = sucio()
    if cambios:
        print("Tu copia tiene cambios sin confirmar. Para que ningun parche quede a medias, no toco nada:")
        for l in cambios[:15]:
            print("    " + l)
        if len(cambios) > 15:
            print(f"    ... y {len(cambios) - 15} mas")
        print("Si son tuyos y quieres conservarlos:   git add -A && git commit -m \"mis cambios\"")
        print("Si no los quieres (se pueden recuperar): git stash push -m \"apartado\"   (y git stash pop para volver)")
        return 2
    hechos = registrados()
    en_log = numeros_en_historial()
    rangos = {p: rango(p.name) for p in parches}
    aplicados, saltados, fallidos = [], [], []

    for p in parches:
        a, b = rangos[p]
        nombre = p.name
        if huella(p) in hechos:
            print(f"= {nombre}: ya estaba aplicado (registro). Lo borro.")
            quita(p); saltados.append(nombre); continue
        mayor = next((q for q in parches if q is not p and rangos[q][0] <= a and b <= rangos[q][1]
                      and rangos[q] != (a, b) and q.exists()), None)
        if mayor is not None:
            print(f"= {nombre}: va incluido en {mayor.name}. Lo borro.")
            quita(p); saltados.append(nombre); continue
        if a < 10**9 and all(n in en_log for n in range(a, b + 1)):
            print(f"= {nombre}: ya esta en tu historial (commit del parche {a if a == b else f'{a} a {b}'}). Lo borro.")
            apunta(p, "en-historial"); quita(p); saltados.append(nombre); continue
        if git("apply", "--check", "-R", WS, nombre)[0] == 0:
            print(f"= {nombre}: ya estaba en el codigo. Lo borro.")
            apunta(p, "ya-estaba"); quita(p); saltados.append(nombre); continue
        if SIMULAR:
            ok = git("apply", "--check", WS, nombre)[0] == 0
            print(f"{'+' if ok else '?'} {nombre}: " + ("se aplicaria como un commit." if ok else
                  "no aplica limpio; se probaria con git am --3way y, si no, se dejaria todo como esta."))
            (aplicados if ok else fallidos).append(nombre)
            continue
        bien, texto = aplica(p, a, b)
        if bien:
            print(f"+ {nombre}: aplicado ({texto}).")
            apunta(p, "aplicado"); quita(p); aplicados.append(nombre); continue
        print(f"! {nombre}: no entra. No he tocado nada: tu copia esta como antes y el parche se queda en la carpeta.")
        print("  Pasale a Claude este mensaje:")
        for l in texto.splitlines()[:25]:
            print("    " + l)
        fallidos.append(nombre)
        break                                               # los siguientes suelen depender de este

    print()
    print(f"Aplicados: {len(aplicados)}   ya estaban o incluidos: {len(saltados)}   con problemas: {len(fallidos)}"
          + ("   (simulacion: no se ha tocado nada)" if SIMULAR else ""))
    if aplicados and not SIMULAR:
        print("Cada parche es ya un commit. Compila como sueles y, para subirlo a GitHub: python3 publicar.py")
    return 1 if fallidos else 0


if __name__ == "__main__":
    sys.exit(main())
