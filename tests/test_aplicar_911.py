#!/usr/bin/env python3
"""SOMA_911_APLICAR_CONTENIDO: aplicarparches.py decide por el CONTENIDO del parche (git patch-id), no solo por su numero.

Lo que paso con el 896: se entrego una correccion con el mismo numero que un parche ya aplicado; aplicarparches la dio por
aplicada porque el numero ya salia en un commit, la borro, y la CI fallo. Ahora:
  1. el mismo parche otra vez (aunque cambie el asunto o el nombre del archivo): se reconoce por su contenido y no se toca nada;
  2. mismo numero, contenido distinto: lo avisa claro y lo aplica como un commit mas;
  3. si esa correccion no entra, se queda en la carpeta y la copia como estaba;
  4. nada se borra: lo tratado se guarda en .git/soma_parches/ (dos con el mismo nombre no se pisan);
  5. un acumulado ya publicado se sigue reconociendo por sus numeros.
Repositorios de prueba en /tmp, sin red."""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
N = F = 0
ENV = dict(os.environ, GIT_AUTHOR_NAME="Prueba", GIT_AUTHOR_EMAIL="p@p", GIT_COMMITTER_NAME="Prueba", GIT_COMMITTER_EMAIL="p@p",
           GIT_CONFIG_GLOBAL="/dev/null", GIT_CONFIG_SYSTEM="/dev/null", LC_ALL="C")


def ck(c, m):
    global N, F
    N += 1
    print(("  ok    " if c else "  FALLO ") + m.splitlines()[0])
    if not c:
        F += 1
        print("\n".join("        " + l for l in m.splitlines()[1:]))


def sh(cwd, *cmd):
    r = subprocess.run(list(cmd), cwd=cwd, capture_output=True, text=True, env=ENV)
    return r.returncode, r.stdout + r.stderr


def g(cwd, *a):
    return sh(cwd, "git", *a)


def escribe(p, texto):
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(texto)


def commit(cwd, msg):
    g(cwd, "add", "-A"); return g(cwd, "commit", "-q", "-m", msg)


def head(cwd):
    return g(cwd, "rev-parse", "HEAD")[1].strip()


def main():
    td = Path(tempfile.mkdtemp(prefix="aplicar911_"))
    try:
        gh = td / "github.git"; autor = td / "autor"; claude = td / "claude"
        g(td, "init", "-q", "--bare", "-b", "main", str(gh))
        g(td, "clone", "-q", str(gh), str(autor))
        g(autor, "checkout", "-q", "-b", "main")
        shutil.copy(RAIZ / "aplicarparches.py", autor / "aplicarparches.py")
        escribe(autor / ".gitignore", "*.patch\n")
        escribe(autor / "src" / "deco.c", "int a;\nint b;\nint c;\nint d;\nint e;\n")
        commit(autor, "SOMA v0.3.0-prebeta: actualizacion (parches 690 a 750)")
        g(autor, "push", "-q", "origin", "main")
        g(td, "clone", "-q", str(gh), str(claude))
        guardados = autor / ".git" / "soma_parches"

        def parche(nombre, texto, asunto, prefijo=None):
            escribe(claude / "src" / "deco.c", texto); commit(claude, asunto)
            extra = [f"--subject-prefix={prefijo}"] if prefijo else []
            (autor / nombre).write_text(g(claude, "format-patch", "-1", "--stdout", *extra)[1])

        def aplica():
            return sh(autor, sys.executable, "aplicarparches.py")

        # el 896 se aplica
        parche("parche_896_deco.patch", "int a;\nint b = 1;\nint c;\nint d;\nint e;\n", "SOMA_896: deco")
        rc, out = aplica()
        h1 = head(autor)
        ck(rc == 0 and "SOMA_896: deco" in g(autor, "log", "-1", "--format=%s")[1], "el 896 entra como un commit\n" + out)
        ck(not list(autor.glob("*.patch")) and (guardados / "parche_896_deco.patch").exists(), "el .patch no se borra: va a .git/soma_parches/")

        # 1. el mismo parche otra vez, con otro asunto y otro nombre de archivo: mismo contenido, no se toca nada
        (autor / "parche_896_deco_otra_vez.patch").write_text(g(claude, "format-patch", "-1", "--stdout", "--subject-prefix=OTRA")[1])
        rc, out = aplica()
        ck(rc == 0 and head(autor) == h1 and "mismo contenido" in out, "el mismo parche otra vez se reconoce por su contenido\n" + out)
        ck((guardados / "parche_896_deco_otra_vez.patch").exists(), "y se guarda, no se borra")

        # 2. la correccion del 896, con el mismo numero y otro contenido: se avisa y se aplica
        parche("parche_896_deco_corregido.patch", "int a;\nint b = 1;\nint c;\nint d = 2;\nint e;\n", "SOMA_896: deco (correccion)")
        rc, out = aplica()
        ck(rc == 0 and "MISMO NUMERO (896)" in out and "CONTENIDO DISTINTO" in out, "mismo numero y contenido distinto: lo dice claro\n" + out)
        ck(head(autor) != h1 and "int d = 2;" in (autor / "src" / "deco.c").read_text(), "y la correccion SE APLICA (antes se borraba sin aplicar)")
        ck(g(autor, "status", "--porcelain")[1].strip() == "", "la copia queda limpia")

        # 3. una correccion con el mismo numero que no entra: se queda en la carpeta y no se toca nada
        escribe(autor / "src" / "deco.c", "int a;\nint b = 9;\nint c;\nint d = 2;\nint e;\n"); commit(autor, "cambio mio")
        h3 = head(autor)
        g(claude, "reset", "-q", "--hard", "HEAD~1")
        parche("parche_896_deco_choca.patch", "int a;\nint b = 5;\nint c;\nint d;\nint e;\n", "SOMA_896: deco (otra)")
        rc, out = aplica()
        ck(rc == 1 and "no entra" in out and head(autor) == h3, "si la correccion no entra, lo dice y no toca nada\n" + out)
        ck((autor / "parche_896_deco_choca.patch").exists() and not (autor / ".git" / "rebase-apply").exists(), "el parche se queda en la carpeta, sin git am a medias")
        (autor / "parche_896_deco_choca.patch").unlink()

        # 4. dos .patch tratados con el mismo nombre no se pisan
        sha896 = g(claude, "log", "--all", "--format=%H", "--grep=^SOMA_896: deco$")[1].split()[0]
        (autor / "parche_896_deco.patch").write_text(g(claude, "format-patch", "-1", "--stdout", "--subject-prefix=TERCERA", sha896)[1])   # el nombre de uno ya guardado
        rc, out = aplica()
        ck("mismo contenido" in out and not (autor / "parche_896_deco.patch").exists(), "el 896 con otro asunto y el nombre de uno ya guardado: saltado\n" + out)
        ck((guardados / "parche_896_deco.patch").exists() and (guardados / "parche_896_deco.2.patch").exists(),
           "dos con el mismo nombre se guardan los dos\n" + "\n".join(p.name for p in guardados.iterdir()))

        # 5. un acumulado ya publicado se sigue reconociendo por sus numeros
        escribe(autor / "parche_acumulado_690_750.patch", "diff --git a/x b/x\n")
        rc, out = aplica()
        ck(rc == 0 and "ya esta en tu historial" in out and (guardados / "parche_acumulado_690_750.patch").exists(),
           "el acumulado 690-750 ya publicado se reconoce y se guarda\n" + out)
    finally:
        shutil.rmtree(td, ignore_errors=True)
    print(f"test_aplicar_911: {N} comprobaciones, {F} fallos")
    return 1 if F else 0


if __name__ == "__main__":
    sys.exit(main())
