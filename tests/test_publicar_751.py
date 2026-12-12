#!/usr/bin/env python3
"""SOMA_751_PUBLICAR: aplicarparches.py (un commit por parche, nunca a medias) y publicar.py (comprueba y hace git push).

Todo en repositorios de prueba en /tmp: un "GitHub" (repositorio desnudo), la copia del autor y la de Claude, que hace los parches
con git format-patch. Sin red."""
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
    if not c:
        F += 1
        print("  FALLO: " + m)


def sh(cwd, *cmd, env=None):
    r = subprocess.run(list(cmd), cwd=cwd, capture_output=True, text=True, env=env or ENV)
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
    td = Path(tempfile.mkdtemp(prefix="publicar751_"))
    try:
        gh = td / "github.git"; autor = td / "autor"; claude = td / "claude"
        g(td, "init", "-q", "--bare", "-b", "main", str(gh))
        g(td, "clone", "-q", str(gh), str(autor))
        g(autor, "checkout", "-q", "-b", "main")
        for f in ("aplicarparches.py", "publicar.py"):
            shutil.copy(RAIZ / f, autor / f)
        escribe(autor / "Makefile", "ci-nucleo:\n\t@echo ci bien\n")
        escribe(autor / ".gitignore", "build/\n*.patch\n")
        escribe(autor / "src" / "a.c", "int a(void) { return 1; }\n")
        escribe(autor / "README.md", "SOMA\n")
        commit(autor, "SOMA v0.3.0-prebeta: actualizacion (parches 690 a 750)")
        g(autor, "push", "-q", "origin", "main")
        g(td, "clone", "-q", str(gh), str(claude))

        def parche(nombre, archivo, texto, asunto):
            escribe(claude / archivo, texto); commit(claude, asunto)
            rc, out = g(claude, "format-patch", "-1", "--stdout")
            (autor / nombre).write_text(out)

        def aplica(*extra):
            return sh(autor, sys.executable, "aplicarparches.py", *extra)

        def publica(*extra, env=None):
            return sh(autor, sys.executable, "publicar.py", *extra, env=env)

        # 1. dos parches normales: un commit cada uno, con su autor y su mensaje; los .patch se borran
        parche("parche_751_uno.patch", "src/a.c", "int a(void) { return 2; }\n", "SOMA_751: uno")
        parche("parche_752_dos.patch", "src/b.c", "int b(void) { return 3; }\n", "SOMA_752: dos")
        h0 = head(autor)
        rc, out = aplica()
        ck(rc == 0, "aplica los dos parches:\n" + out)
        rc, log = g(autor, "log", "--format=%s", f"{h0}..HEAD")
        ck(log.split() and log.splitlines() == ["SOMA_752: dos", "SOMA_751: uno"], "un commit por parche, en orden: " + log)
        ck(not list(autor.glob("*.patch")), "los .patch aplicados se borran")
        ck(g(autor, "status", "--porcelain")[1].strip() == "", "la copia queda limpia")

        # 2. el mismo parche otra vez: ya esta en el historial, no se toca nada
        rc, out = g(claude, "format-patch", "-2", "--stdout")
        (autor / "parche_751_uno.patch").write_text(g(claude, "format-patch", "-1", "--stdout", "--subject-prefix=OTRA", "HEAD~1")[1])   # otro archivo: no esta en el registro
        h1 = head(autor)
        rc, out = aplica()
        ck(rc == 0 and head(autor) == h1 and "ya esta en tu historial" in out, "un parche ya aplicado se reconoce por su numero:\n" + out)
        ck(not list(autor.glob("*.patch")), "y se borra")

        # 3. el acumulado ya publicado (parches 690 a 750) se reconoce
        escribe(autor / "parche_acumulado_690_750.patch", "diff --git a/x b/x\n")
        rc, out = aplica()
        ck(rc == 0 and "ya esta en tu historial" in out and head(autor) == h1, "el acumulado 690-750 ya publicado se reconoce:\n" + out)

        # 4. con cambios sin confirmar no toca nada
        parche("parche_753_tres.patch", "src/c.c", "int c(void) { return 4; }\n", "SOMA_753: tres")
        escribe(autor / "src" / "a.c", "int a(void) { return 99; }\n")
        rc, out = aplica()
        ck(rc == 2 and "sin confirmar" in out and head(autor) == h1 and (autor / "parche_753_tres.patch").exists(),
           "con cambios sin confirmar, no aplica nada:\n" + out)
        g(autor, "checkout", "-q", "--", "src/a.c")

        # 5. un parche que no entra: se deshace entero, sin conflictos a medias, y no sigue con los demas
        escribe(autor / "src" / "a.c", "int a(void) { return 7; }\n"); commit(autor, "cambio mio en a.c")
        h2 = head(autor)
        g(claude, "reset", "-q", "--hard", "HEAD~1")         # el 753 fuera: se rehace sobre a.c
        parche("parche_753_tres.patch", "src/a.c", "int a(void) { return 5; } /* 753 */\n", "SOMA_753: tres")
        parche("parche_754_cuatro.patch", "src/d.c", "int d;\n", "SOMA_754: cuatro")
        rc, out = aplica()
        ck(rc == 1 and "no entra" in out, "un parche que choca lo dice:\n" + out)
        ck(head(autor) == h2 and g(autor, "status", "--porcelain")[1].strip() == "", "la copia queda exactamente como estaba")
        ck(not (autor / ".git" / "rebase-apply").exists(), "sin git am a medias")
        ck((autor / "parche_753_tres.patch").exists() and (autor / "parche_754_cuatro.patch").exists(), "los parches se conservan")
        for p in autor.glob("*.patch"):
            p.unlink()
        g(autor, "reset", "-q", "--hard", h1)

        # 6. un diff suelto (acumulado de git diff): entra como un commit "Parches A a B"
        g(claude, "reset", "-q", "--hard", "HEAD~2")
        base = head(claude)
        escribe(claude / "src" / "e.c", "int e;\n"); commit(claude, "SOMA_755: e")
        escribe(claude / "src" / "f.c", "int f;\n"); commit(claude, "SOMA_756: f")
        (autor / "parche_acumulado_755_756.patch").write_text(g(claude, "diff", base, "HEAD")[1])
        rc, out = aplica()
        ck(rc == 0 and g(autor, "log", "-1", "--format=%s")[1].strip() == "Parches 755 a 756 (acumulado)" and (autor / "src" / "f.c").exists(),
           "un acumulado de git diff entra como un commit:\n" + out)

        # 7. publicar: sube lo nuevo despues de make ci-nucleo
        rc, out = publica()
        ck(rc == 0 and "ci-nucleo: bien" in out and "Subido a GitHub" in out, "publicar sube:\n" + out)
        ck(g(gh, "rev-parse", "main")[1].strip() == head(autor), "GitHub tiene lo mismo que la copia del autor")
        rc, out = publica()
        ck(rc == 0 and "Nada que subir" in out, "sin nada nuevo, lo dice:\n" + out)

        # 8. con un parche sin aplicar en la carpeta, o cambios sin confirmar, no sube
        escribe(autor / "parche_757_x.patch", "x")
        rc, out = publica()
        ck(rc == 2 and "sin aplicar" in out, "con parches sin aplicar no sube:\n" + out)
        (autor / "parche_757_x.patch").unlink()
        escribe(autor / "suelto.txt", "x")
        rc, out = publica()
        ck(rc == 2 and "sin confirmar" in out, "con cambios sin confirmar no sube:\n" + out)
        (autor / "suelto.txt").unlink()

        # 9. si make ci-nucleo falla, no sube
        escribe(autor / "src" / "g.c", "int g;\n"); commit(autor, "SOMA_758: g")
        escribe(autor / "Makefile", "ci-nucleo:\n\t@echo roto; exit 1\n"); commit(autor, "SOMA_759: makefile roto")
        antes = g(gh, "rev-parse", "main")[1].strip()
        rc, out = publica()
        ck(rc == 2 and "ha fallado" in out and g(gh, "rev-parse", "main")[1].strip() == antes, "si las pruebas fallan, no sube:\n" + out)
        escribe(autor / "Makefile", "ci-nucleo:\n\t@echo ci bien\n"); commit(autor, "SOMA_760: makefile bien")

        # 10. historias separadas (alguien cambio GitHub desde la web): no mezcla nada
        escribe(claude / "web.txt", "desde la web\n"); g(claude, "pull", "-q", "--rebase")
        commit(claude, "cambio en la web"); g(claude, "push", "-q", "origin", "HEAD:main")
        rc, out = publica()
        ck(rc == 2 and "se han separado" in out, "con historias separadas no sube:\n" + out)
        # y si solo GitHub tiene cosas nuevas, las trae
        g(autor, "reset", "-q", "--hard", "origin/main"); g(autor, "fetch", "-q")
        g(autor, "reset", "-q", "--hard", "HEAD~1")
        rc, out = publica()
        ck(rc == 0 and "los traigo" in out and head(autor) == g(gh, "rev-parse", "main")[1].strip(), "trae lo de GitHub si solo hay eso:\n" + out)

        # 11. la imagen del pendrive en git sale del indice (el archivo se queda) y se sube el resto
        escribe(autor / "imagen" / "soma-usb.img.xz", "imagen"); escribe(autor / "imagen" / "LEEME.md", "leeme")
        commit(autor, "imagen en git (como antes)")
        rc, out = publica()
        ck(rc == 0 and "Releases" in out, "la imagen pasa a las Releases:\n" + out)
        ls = g(autor, "ls-files", "imagen")[1]
        ck("LEEME.md" in ls and "img.xz" not in ls and (autor / "imagen" / "soma-usb.img.xz").exists(), "fuera de git, pero en la carpeta: " + ls)

        # 12. archivos de mas de 50 MB o que parecen claves: no sube
        escribe(autor / ".gitignore", "build/\n*.patch\nimagen/*.img.xz\n"); commit(autor, "gitignore")
        (autor / "grande.bin").write_bytes(b"\0" * 2_000_000); commit(autor, "grande")
        rc, out = publica(env=dict(ENV, PUBLICAR_MAX_MB="1"))
        ck(rc == 2 and "grande.bin" in out, "un archivo demasiado grande no se sube:\n" + out)
        g(autor, "reset", "-q", "--hard", "HEAD~1")
        escribe(autor / "conf" / "wg0.conf", "[Interface]\nPrivateKey=x\n"); commit(autor, "vpn")
        rc, out = publica()
        ck(rc == 2 and "wg0.conf" in out, "una configuracion con claves no se sube:\n" + out)
        g(autor, "reset", "-q", "--hard", "HEAD~1")

        # 13. --imagen sin gh: lo dice antes de hacer nada
        sinbin = td / "bin"; sinbin.mkdir()                  # un PATH con git y make, pero sin gh
        for h in ("git", "make", "sh"):
            if shutil.which(h):
                os.symlink(shutil.which(h), sinbin / h)
        rc, out = publica("--imagen", env=dict(ENV, PATH=str(sinbin)))
        ck(rc == 2 and "gh" in out, "sin gh, --imagen explica como instalarlo:\n" + out)

        # 15 (SOMA_752_PUBLICAR_MAC). en el Mac compila dentro de Docker (un docker de mentira apunta lo que se le pide)
        falso = td / "binmac"; falso.mkdir()
        (falso / "docker").write_text("#!/bin/sh\necho \"$@\" >> " + str(td / "docker.txt") + "\nexit 0\n"); (falso / "docker").chmod(0o755)
        escribe(autor / "Makefile", "ci-nucleo:\n\t@exit 1\nboot-smoke:\n\t@echo arranca\n"); commit(autor, "SOMA_762: makefile del mac")
        rc, out = publica(env=dict(ENV, PUBLICAR_SO="Darwin", PATH=str(falso) + ":" + os.environ["PATH"]))
        hecho = (td / "docker.txt").read_text() if (td / "docker.txt").exists() else ""
        ck(rc == 0 and "compilacion: bien" in out and "make -j4 ARCH=x86_64 WERROR=1" in hecho and "soma-toolchain" in hecho,
           "en el Mac compila en Docker (y no usa make ci-nucleo):\n" + out + hecho)
        sindock = td / "binsd"; sindock.mkdir()
        for h in ("git", "make", "sh"):
            if shutil.which(h):
                os.symlink(shutil.which(h), sindock / h)
        escribe(autor / "src" / "i.c", "int i;\n"); commit(autor, "SOMA_763: i")
        rc, out = publica(env=dict(ENV, PUBLICAR_SO="Darwin", PATH=str(sindock)))
        ck(rc == 2 and "Docker" in out, "en el Mac sin Docker lo dice y no sube:\n" + out)

        # 16 (SOMA_755_LEEME_IMAGEN). tras --imagen, imagen/LEEME.md queda como en git (construyeimagen lo reescribe)
        escribe(autor / "imagen" / "LEEME.md", "leeme"); commit(autor, "leeme de la imagen")
        escribe(autor / "construyeimagen.py", "import pathlib; pathlib.Path('imagen/LEEME.md').write_text('reescrito'); "
                "pathlib.Path('imagen/x.img.xz').write_text('x')\n"); commit(autor, "construyeimagen de mentira")
        falsogh = td / "bingh"; falsogh.mkdir()
        (falsogh / "gh").write_text("#!/bin/sh\n[ \"$1 $2\" = \"release view\" ] && exit 1\nexit 0\n"); (falsogh / "gh").chmod(0o755)
        rc, out = publica("--imagen", "--sin-pruebas", env=dict(ENV, PATH=str(falsogh) + ":" + os.environ["PATH"]))
        ck(rc == 0 and "Release" in out and (autor / "imagen" / "LEEME.md").read_text() == "leeme"
           and g(autor, "status", "--porcelain")[1].strip() == "", "tras --imagen la copia sigue limpia:\n" + out)

        # 14. --simular no toca nada
        escribe(autor / "src" / "h.c", "int h;\n"); commit(autor, "SOMA_761: h")
        antes = g(gh, "rev-parse", "main")[1].strip()
        rc, out = publica("--simular")
        ck(rc == 0 and "simulacion" in out and g(gh, "rev-parse", "main")[1].strip() == antes, "--simular no sube:\n" + out)
    finally:
        shutil.rmtree(td, ignore_errors=True)
    print(f"test_publicar_751: {N} comprobaciones, {F} fallos")
    return 1 if F else 0


if __name__ == "__main__":
    sys.exit(main())
