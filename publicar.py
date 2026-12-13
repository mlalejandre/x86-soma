#!/usr/bin/env python3
"""publicar.py - sube a GitHub los parches aplicados (SOMA_751_PUBLICAR).

Uso (desde la raiz del repositorio):
    python3 publicar.py              comprueba, pasa make ci-nucleo y hace git push
    python3 publicar.py --imagen     ademas hace la imagen del pendrive y la publica como Release de GitHub
    python3 publicar.py --simular    dice lo que haria, sin pruebas y sin subir nada
    python3 publicar.py --sin-pruebas  sin make ci-nucleo (solo si acabas de pasarlo)
    python3 publicar.py --sin-mac    sin compilar las pruebas del anfitrion en el Mac (SOMA_757_CI_MAC_ENLAZA)

Antes de tocar GitHub comprueba, y para si algo no cuadra:
  1. que no hay un git am, rebase o merge a medias ni parches .patch sin aplicar;
  2. que la copia esta limpia (todo confirmado) y en la rama main;
  3. que tu main solo va por delante de GitHub. Si GitHub tiene commits que tu no (y tu nada nuevo), los trae (--ff-only);
     si los dos teneis commits distintos, para y explica que hacer;
  4. que ningun archivo de lo que se sube pasa de 50 MB ni parece una clave (.env, .pem, id_rsa, .conf de la VPN);
  5. las pruebas: en Linux, make ci-nucleo (lo mismo que comprueba GitHub). En el Mac (SOMA_752_PUBLICAR_MAC) se compila
     dentro de Docker, con el contenedor de ejecutar.py (el x86_64-elf-gcc del Mac no trae las cabeceras de C que piden las
     bibliotecas de video), con -Werror y el limite de tamano, y se arranca SOMA en el QEMU del Mac; las demas pruebas en QEMU
     las pasa GitHub Actions en cada subida. Antes, en el Mac (SOMA_757_CI_MAC_ENLAZA), tools/mac_check.py --nativo compila y
     enlaza las pruebas del anfitrion con el cc del Mac: lo que haria fallar la comprobacion de macOS de GitHub para aqui.
Despues: git push origin main.

La imagen del pendrive no va en git (cada una eran 27 MB mas en el historial para siempre): con --imagen se hace con
construyeimagen.py --carpeta y se sube como Release de GitHub con la herramienta gh (brew install gh; gh auth login, una vez).
La primera vez que se ejecuta, si la imagen esta en git, la saca del indice en un commit (el archivo sigue en tu carpeta).
"""
import os
import platform
import re
import subprocess
import sys
import time
from datetime import datetime
from pathlib import Path

RAIZ = Path(__file__).resolve().parent
ARGS = set(sys.argv[1:])
SIMULAR = "--simular" in ARGS
IMAGEN = "--imagen" in ARGS
SIN_PRUEBAS = "--sin-pruebas" in ARGS or SIMULAR
MAX_MB = float(os.environ.get("PUBLICAR_MAX_MB", "50"))
REMOTO = os.environ.get("PUBLICAR_REMOTO", "origin")
RAMA = "main"
SECRETOS = re.compile(r"(^|/)(\.env(\..*)?|id_rsa[^/]*|id_ed25519[^/]*|.*\.pem|.*\.key|credentials\.json|wg\d*\.conf|.*vpn.*\.conf)$", re.I)


def git(*args, ver=False):
    r = subprocess.run(["git", *args], cwd=RAIZ, capture_output=True, text=True)
    out = (r.stdout + r.stderr).strip()
    if ver and out:
        print(out)
    return r.returncode, out


def para(msg, codigo=2):
    print("\nNO SE HA SUBIDO NADA.\n" + msg)
    sys.exit(codigo)


def comprueba_estado():
    g = RAIZ / ".git"
    if (g / "rebase-apply").exists() or (g / "rebase-merge").exists() or (g / "MERGE_HEAD").exists():
        para("Hay un 'git am', rebase o merge sin acabar. Deshazlo con: git am --abort (o git rebase --abort / git merge --abort)")
    pend = sorted(p.name for p in RAIZ.glob("*.patch"))
    if pend:
        para("Hay parches sin aplicar en la carpeta: " + ", ".join(pend) + "\nPrimero: python3 aplicarparches.py")
    rc, rama = git("rev-parse", "--abbrev-ref", "HEAD")
    if rama != RAMA:
        para(f"Estas en la rama '{rama}', no en '{RAMA}'. Vuelve con: git checkout {RAMA}")
    rc, out = git("status", "--porcelain", "--untracked-files=all")
    if out:
        lineas = out.splitlines()
        para("Hay cambios sin confirmar (solo se sube lo que esta en commits):\n" + "\n".join("    " + l for l in lineas[:15])
             + (f"\n    ... y {len(lineas) - 15} mas" if len(lineas) > 15 else "")
             + "\nSi son tuyos: git add -A && git commit -m \"mis cambios\"   Si no: git stash push -u -m \"apartado\"")


def saca_imagen_de_git():
    """SOMA_751: la imagen pasa a las Releases. Si sigue en el indice, se saca en un commit (el archivo se queda en la carpeta)."""
    rc, out = git("ls-files", "imagen")
    grandes = [l for l in out.splitlines() if l.endswith(".img.xz") or l.endswith(".img.xz.sha256")]
    if not grandes:
        return
    print("La imagen del pendrive esta en git; desde ahora va en las Releases de GitHub. La saco del indice:")
    for l in grandes:
        print("    " + l)
    if SIMULAR:
        return
    git("rm", "-q", "--cached", *grandes)
    rc, out = git("commit", "-q", "-m", "La imagen del pendrive pasa a las Releases de GitHub (publicar.py)\n\n"
                  "Los archivos siguen en imagen/ en tu equipo; con 'python3 publicar.py --imagen' se suben como Release.")
    if rc != 0:
        para("No pude hacer el commit que saca la imagen de git:\n" + out)


def relacion():
    if SIMULAR:
        rc, out = git("fetch", "--dry-run", REMOTO)
    else:
        rc, out = git("fetch", "-q", REMOTO)
    if rc != 0:
        para(f"No puedo hablar con GitHub ({REMOTO}). Mira la conexion.\n{out}")
    ref = f"{REMOTO}/{RAMA}"
    if git("rev-parse", "--verify", "-q", ref)[0] != 0:
        return 0, int(git("rev-list", "--count", "HEAD")[1] or 0), ref
    detras = int(git("rev-list", "--count", f"HEAD..{ref}")[1] or 0)
    delante = int(git("rev-list", "--count", f"{ref}..HEAD")[1] or 0)
    return detras, delante, ref


def revisa_lo_que_sube(ref):
    rango = f"{ref}..HEAD" if git("rev-parse", "--verify", "-q", ref)[0] == 0 else "HEAD"
    rc, out = git("log", "--format=", "--name-only", "--diff-filter=AM", rango)
    malos, grandes = set(), []
    for ruta in sorted(set(l for l in out.splitlines() if l.strip())):
        if SECRETOS.search(ruta):
            malos.add(ruta)
        rc2, tam = git("cat-file", "-s", f"HEAD:{ruta}")
        if rc2 == 0 and tam.isdigit() and int(tam) > MAX_MB * 1e6:
            grandes.append((ruta, int(tam)))
    if malos:
        para("Estos archivos parecen claves o configuracion privada y no deben ir a GitHub:\n"
             + "\n".join("    " + m for m in sorted(malos)) + "\nSacalos del commit (git rm --cached <archivo>) y vuelve a probar.")
    if grandes:
        para(f"Estos archivos pasan de {MAX_MB:.0f} MB (GitHub los rechaza o avisa):\n"
             + "\n".join(f"    {r} ({t / 1e6:.1f} MB)" for r, t in grandes))


DOCKER_IMAGE = "soma-toolchain"


def pruebas_docker(log):
    """SOMA_752_PUBLICAR_MAC: compilar como en ejecutar.py (Docker) y arrancar en el QEMU del equipo."""
    if subprocess.run("command -v docker", shell=True, capture_output=True).returncode != 0:
        para("Para comprobar antes de subir hace falta Docker (el mismo con el que compilas). Instala Docker Desktop, o sube\n"
             "sin comprobar con: python3 publicar.py --sin-pruebas (GitHub lo comprobara igualmente).")
    if subprocess.run(["docker", "info"], capture_output=True).returncode != 0:
        para("Docker no esta en marcha: abre Docker Desktop y vuelve a ejecutarme.")
    if subprocess.run(["docker", "image", "inspect", DOCKER_IMAGE], capture_output=True).returncode != 0:
        print(f"Preparando el contenedor {DOCKER_IMAGE} (solo la primera vez, unos minutos) ...", flush=True)
        if subprocess.run(["docker", "build", "--platform", "linux/amd64", "-t", DOCKER_IMAGE, "."], cwd=RAIZ).returncode != 0:
            para("No se pudo preparar el contenedor de Docker.")
    t0 = time.time()
    print(f"Compilando en Docker con -Werror (unos minutos; la salida va a {log.relative_to(RAIZ)}) ...", flush=True)
    orden = ["docker", "run", "--rm", "--platform", "linux/amd64", "-u", f"{os.getuid()}:{os.getgid()}",
             "-v", f"{RAIZ}:/soma", "-w", "/soma", DOCKER_IMAGE, "sh", "-c",
             "make -j4 ARCH=x86_64 WERROR=1 && make ARCH=x86_64 size-check SIZE_FALLAR=90"]
    with log.open("w") as f:
        rc = subprocess.run(orden, cwd=RAIZ, stdout=f, stderr=subprocess.STDOUT).returncode
    if rc != 0:
        cola = log.read_text(errors="replace").splitlines()[-25:]
        para("La compilacion en Docker ha fallado. Lo ultimo de la salida (pasaselo a Claude):\n" + "\n".join("    " + l for l in cola))
    print(f"compilacion: bien ({(time.time() - t0) / 60:.1f} min)")
    if subprocess.run("command -v qemu-system-x86_64", shell=True, capture_output=True).returncode != 0:
        print("(sin qemu-system-x86_64 en este equipo: el arranque lo comprobara GitHub)")
        return
    with log.open("a") as f:
        rc = subprocess.run(["make", "ARCH=x86_64", "boot-smoke", "BOOT_MAX_S=90"], cwd=RAIZ, stdout=f, stderr=subprocess.STDOUT).returncode
    if rc != 0:
        cola = log.read_text(errors="replace").splitlines()[-15:]
        para("SOMA no arranca en QEMU. Lo ultimo de la salida (pasaselo a Claude):\n" + "\n".join("    " + l for l in cola))
    print("arranque en QEMU: bien")


def pruebas_mac():
    """SOMA_757_CI_MAC_ENLAZA: en un Mac, compilar y enlazar las pruebas del anfitrion con el cc del propio Mac (el mismo tipo
    de maquina que la comprobacion de macOS de GitHub), sin ejecutarlas. La primera vez tarda unos minutos; luego, segundos."""
    if platform.system() != "Darwin" or "--sin-mac" in ARGS or os.environ.get("PUBLICAR_SO"):
        return
    if subprocess.run("command -v cc && command -v make", shell=True, capture_output=True).returncode != 0:
        print("(sin comprobar las pruebas en este Mac: no hay cc; se instala con: xcode-select --install)")
        return
    log = RAIZ / "build" / "publicar_mac.log"
    log.parent.mkdir(exist_ok=True)
    print(f"Pruebas del anfitrion compiladas en este Mac (la primera vez, unos minutos; la salida va a {log.relative_to(RAIZ)}) ...", flush=True)
    try:
        with log.open("w") as f:
            rc = subprocess.run([sys.executable, "tools/mac_check.py", "--nativo"], cwd=RAIZ, stdout=f, stderr=subprocess.STDOUT).returncode
    except OSError as e:
        print(f"(no pude comprobar las pruebas en este Mac: {e}; sigo)")
        return
    if rc == 1:
        t = log.read_text(errors="replace")
        cola = t[t.find("HARIAN FALLAR"):].splitlines()[:40] if "HARIAN FALLAR" in t else t.splitlines()[-25:]
        para("Hay pruebas que no compilan en este Mac: la comprobacion de macOS de GitHub fallaria. Pasale esto a Claude:\n"
             + "\n".join("    " + l for l in cola)
             + "\n(Para subir de todos modos: python3 publicar.py --sin-mac)")
    if rc != 0:
        print("(no pude comprobar las pruebas en este Mac; sigo. Detalle en " + str(log.relative_to(RAIZ)) + ")")
        return
    print("pruebas del anfitrion en este Mac: bien")


def pruebas():
    if SIN_PRUEBAS:
        print("(sin make ci-nucleo)")
        return
    pruebas_mac()
    log = RAIZ / "build" / "publicar_ci.log"
    if os.environ.get("PUBLICAR_SO", platform.system()) != "Linux" and os.environ.get("PUBLICAR_PRUEBAS") != "make":
        log.parent.mkdir(exist_ok=True)
        return pruebas_docker(log)
    log.parent.mkdir(exist_ok=True)
    print(f"make ci-nucleo (unos 10 minutos; la salida va a {log.relative_to(RAIZ)}) ...", flush=True)
    t0 = time.time()
    with log.open("w") as f:
        rc = subprocess.run(["make", "ci-nucleo"], cwd=RAIZ, stdout=f, stderr=subprocess.STDOUT).returncode
    if rc != 0:
        cola = log.read_text(errors="replace").splitlines()[-25:]
        para("make ci-nucleo ha fallado. Lo ultimo de la salida (pasaselo a Claude):\n" + "\n".join("    " + l for l in cola))
    print(f"make ci-nucleo: bien ({(time.time() - t0) / 60:.1f} min)")


def comprueba_gh():
    if subprocess.run("command -v gh", shell=True, capture_output=True).returncode != 0:
        para("Para publicar la imagen hace falta la herramienta gh de GitHub (una sola vez):\n"
             "    brew install gh\n    gh auth login\nO publica sin --imagen.")
    if subprocess.run(["gh", "auth", "status"], cwd=RAIZ, capture_output=True).returncode != 0:
        para("gh no tiene la sesion abierta. Una sola vez: gh auth login")


def publica_imagen():
    try:
        return _publica_imagen()
    finally:
        # SOMA_755_LEEME_IMAGEN: construyeimagen.py reescribe imagen/LEEME.md con la fecha y el tamano de esta imagen; el de git es
        # el general (la imagen esta en las Releases). Se deja como estaba para que la copia siga limpia.
        git("checkout", "-q", "--", "imagen/LEEME.md")


def _publica_imagen():
    print("\nHaciendo la imagen del pendrive (construyeimagen.py --carpeta) ...", flush=True)
    if subprocess.run([sys.executable, "construyeimagen.py", "--carpeta"], cwd=RAIZ).returncode != 0:
        print("La imagen no se pudo hacer; el codigo ya esta subido.")
        return 1
    archivos = sorted(str(p) for p in (RAIZ / "imagen").glob("*.img.xz*"))
    if not archivos:
        print("No encuentro la imagen en imagen/; el codigo ya esta subido.")
        return 1
    rc, sha = git("rev-parse", "HEAD")
    base = "imagen-" + datetime.now().strftime("%Y-%m-%d")
    tag, n = base, 2
    while subprocess.run(["gh", "release", "view", tag], cwd=RAIZ, capture_output=True).returncode == 0:
        tag = f"{base}-{n}"; n += 1
    rc, ult = git("log", "-15", "--format=- %s")
    notas = ("Imagen de SOMA lista para grabar en un pendrive con balenaEtcher o Rufus. Instrucciones: imagen/LEEME.md del "
             "repositorio.\n\nLo ultimo:\n" + ult)
    r = subprocess.run(["gh", "release", "create", tag, *archivos, "--target", sha, "--latest",
                        "--title", f"SOMA 0.3 pre-beta ({datetime.now().strftime('%d/%m/%Y')})", "--notes", notas], cwd=RAIZ)
    if r.returncode != 0:
        print("gh no pudo crear la Release; el codigo ya esta subido. Puedes repetir con: python3 publicar.py --imagen")
        return 1
    print(f"Release {tag} publicada: la imagen esta en la pagina Releases de GitHub.")
    return 0


def main():
    if git("rev-parse", "--is-inside-work-tree")[0] != 0:
        sys.exit(f"{RAIZ} no es un repositorio git: pon publicar.py en la raiz de x86-soma.")
    if IMAGEN and not SIMULAR:
        comprueba_gh()                                      # antes de nada: que no falle al final
    comprueba_estado()
    detras, delante, ref = relacion()
    if detras and delante:
        para(f"GitHub tiene {detras} commit(s) que tu no, y tu {delante} que GitHub no: las dos historias se han separado\n"
             "(¿se cambio algo desde la web de GitHub o desde otro equipo?). No lo mezclo solo. Pasale a Claude:\n"
             f"    git log --oneline -5 {ref}\n    git log --oneline -5")
    if detras:
        print(f"GitHub tiene {detras} commit(s) que tu no y tu nada nuevo: los traigo (git merge --ff-only).")
        if not SIMULAR and git("merge", "--ff-only", "-q", ref, ver=True)[0] != 0:
            para("No pude traerlos sin mezclar.")
    saca_imagen_de_git()
    detras, delante, ref = relacion() if not SIMULAR else (0, delante, ref)
    if not delante:
        print("Nada que subir: GitHub ya tiene todos tus commits.")
        return publica_imagen() if IMAGEN and not SIMULAR else 0
    rc, lista = git("log", "--format=%h %s", f"{ref}..HEAD" if git("rev-parse", "--verify", "-q", ref)[0] == 0 else "HEAD")
    print(f"Se subiran {delante} commit(s):\n" + "\n".join("  " + l for l in lista.splitlines()))
    revisa_lo_que_sube(ref)
    pruebas()
    if SIMULAR:
        print("\n(simulacion: no se ha subido nada)")
        return 0
    rc, out = git("push", REMOTO, f"HEAD:{RAMA}", ver=True)
    if rc != 0:
        para("git push ha fallado (mira el mensaje de arriba). Tu copia no ha cambiado.")
    print(f"\nSubido a GitHub. En la pestaña Actions veras las comprobaciones de estos {delante} commit(s).")
    if IMAGEN:
        return publica_imagen()
    return 0


if __name__ == "__main__":
    sys.exit(main())
