#!/usr/bin/env python3
"""SOMA_571_FUZZ_ARCHIVOS: fuzzing del Compresor (lo llama `make fuzz-archivos`).

Hace muestras validas (ZIP, TAR, TAR.GZ, GZ, XZ, BZ2, 7z si esta py7zr, y los RAR 4 y RAR 5 de tests/arc_462_muestras.py, con y sin
contrasena) y pasa por cada una tests/fuzz_archivos_571.c, que la estropea, la abre, la lista y la extrae con ASan y UBSan.
    python3 tests/fuzz_archivos_571.py [ITERACIONES por muestra, 300] [SEMILLA]
Codigo de salida 0 = todo limpio; 1 = algun fallo (la muestra que lo provoca queda en build/fuzz/archivos/raiz/usuario/fallo.*)."""
import base64, bz2, gzip, io, lzma, os, shutil, subprocess, sys, tarfile, zipfile
ASAN_FUGAS = "detect_leaks=0" if sys.platform == "darwin" else "detect_leaks=1"   # SOMA_861_CI_GITHUB: macOS no tiene LeakSanitizer

RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
sys.path.insert(0, os.path.join(RAIZ, "tests"))
from arc_462_muestras import MUESTRAS                     # noqa: E402
CC = os.environ.get("HOST_CC") or os.environ.get("CC") or "cc"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 300
SEM = int(sys.argv[2]) if len(sys.argv) > 2 else 1
D = os.path.join(RAIZ, "build", "fuzz", "archivos")
U = os.path.join(D, "raiz", "usuario")
shutil.rmtree(D, ignore_errors=True); os.makedirs(U); os.makedirs(os.path.join(D, "m"))

FUENTES = ["tests/fuzz_archivos_571.c", "src/apps/arc.c", "src/apps/arc_motor.c", "src/apps/arc_core.c", "src/apps/arc_ops.c", "src/apps/arc_inflate.c",
           "src/apps/arc_deflate.c", "src/apps/arc_flujos.c", "src/apps/arc_util.c", "src/apps/arc_7z.c", "src/apps/arc_vdec.c",
           "src/apps/arc_lzma.c", "src/apps/arc_bz2.c", "src/apps/zstd_dec.c", "src/apps/arc_rar.c", "src/apps/arc_rardec.c",
           "src/apps/arc_ppmd.c", "src/core/crypto.c", "src/core/tlscrypto.c"]
EXE = os.path.join(D, "fuzz_archivos_571")
inc = ["-I" + p for p in ("tests", "src", "src/core", "src/drivers", "src/fs", "src/net", "src/ui", "src/apps", "src/agent", "src/lang",
                          "src/arch/x86_64", "src/fonts", "src/icons")]
r = subprocess.run([CC, "-std=gnu11", "-O1", "-g", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined",
                    "-DPLATFORM_X86", "-DWEB_HOST_TEST"] + inc + FUENTES + ["-lm", "-lpthread", "-o", EXE], cwd=RAIZ, capture_output=True, text=True)
if r.returncode:
    print(r.stderr[-3000:]); print("fuzz_archivos_571: no compila"); sys.exit(1)

texto = "".join("linea %d: el compresor de SOMA, prueba de fuzzing\n" % i for i in range(400)).encode()
bin_ = bytes((i * 131 + 7) & 0xFF for i in range(9000))
muestras = []                                             # (nombre de archivo, bytes, clave)
b = io.BytesIO()
with zipfile.ZipFile(b, "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr("a.txt", texto); z.writestr("d/b.bin", bin_); z.writestr("d/c/vacio.txt", b"")
muestras.append(("m.zip", b.getvalue(), None))
b = io.BytesIO()
with zipfile.ZipFile(b, "w", zipfile.ZIP_STORED) as z:
    z.writestr("a.txt", texto[:3000]); z.writestr("b.bin", bin_[:2000])
muestras.append(("guardado.zip", b.getvalue(), None))
def tar(modo):
    b = io.BytesIO()
    with tarfile.open(fileobj=b, mode=modo) as t:
        for nm, d in (("a.txt", texto), ("d/b.bin", bin_)):
            i = tarfile.TarInfo(nm); i.size = len(d); i.mtime = 1700000000; t.addfile(i, io.BytesIO(d))
    return b.getvalue()
muestras.append(("m.tar", tar("w"), None))
muestras.append(("m.tar.gz", tar("w:gz"), None))
muestras.append(("m.tar.xz", tar("w:xz"), None))
muestras.append(("a.txt.gz", gzip.compress(texto, mtime=0), None))
muestras.append(("a.txt.xz", lzma.compress(texto), None))
muestras.append(("a.txt.bz2", bz2.compress(texto), None))
try:
    import py7zr
    for nm, filtros in (("lzma2.7z", None), ("bcj.7z", [{"id": py7zr.FILTER_X86}, {"id": py7zr.FILTER_LZMA2}]),
                        ("bzip2.7z", [{"id": py7zr.FILTER_BZIP2}]), ("deflate.7z", [{"id": py7zr.FILTER_DEFLATE}])):
        p = os.path.join(D, "m", nm)
        with py7zr.SevenZipFile(p, "w", filters=filtros) as z:
            z.writestr(texto, "a.txt"); z.writestr(bin_, "d/b.bin")
        muestras.append((nm, open(p, "rb").read(), None))
    p = os.path.join(D, "m", "clave.7z")
    with py7zr.SevenZipFile(p, "w", password="secreto") as z:
        z.writestr(texto, "a.txt")
    muestras.append(("clave.7z", open(p, "rb").read(), "secreto"))
except ImportError:
    print("== sin py7zr: sin muestras 7z")
for nm, (clave, _files, b64) in sorted(MUESTRAS.items()):
    muestras.append((nm + ".rar", base64.b64decode(b64), clave))

fallos = 0; total = 0
for k, (nm, dato, clave) in enumerate(muestras):
    p = os.path.join(D, "m", "x_" + nm); open(p, "wb").write(dato)
    q = subprocess.run([EXE, os.path.join(D, "raiz"), p, str(N), str(SEM * 1000 + k), clave or ""], capture_output=True, text=True,
                       env=dict(os.environ, ASAN_OPTIONS=ASAN_FUGAS + ":fast_unwind_on_malloc=0"))
    total += N
    if q.returncode:
        fallos += 1
        print("FALLO %s:\n%s" % (nm, (q.stderr or q.stdout)[-2500:]))
    else:
        print(q.stdout.strip())
print("fuzz_archivos_571: %d muestras, %d iteraciones, %d con fallos" % (len(muestras), total, fallos))
sys.exit(1 if fallos else 0)
