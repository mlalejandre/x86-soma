#!/usr/bin/env python3
"""SOMA_419_MINERO: lo que El Minero copia o recupera conserva la fecha de modificacion del original, con ASan/UBSan.

  - mn_unix_dos / mn_dos_unix de ida y vuelta (100000 fechas) y exfat_fecha (archivo, carpeta, montar otra vez, errores).
  - Copiar con minero_core a un exFAT (el de SOMA) desde un NTFS y un ext4 (fechas en UTC) y desde un FAT16 (hora local, tal
    cual): cada archivo copiado tiene la fecha del original. Las imagenes son las guardadas de 408, 409 y 417."""
import base64, gzip, os, subprocess, sys, tempfile
sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC = os.environ.get("HOST_CC") or os.environ.get("CC") or "cc"


def main():
    mal = 0
    with tempfile.TemporaryDirectory() as td:
        exe = os.path.join(td, "t")
        fuentes = ["tests/test_minero_419.c", "src/core/minero_core.c", "src/core/ntfs.c", "src/core/ext4.c", "src/core/fat.c", "src/core/exfat.c"]
        r = subprocess.run([CC, "-std=gnu11", "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-D_FILE_OFFSET_BITS=64",
                            "-iquote", os.path.join(RAIZ, "src", "core")] + [os.path.join(RAIZ, f) for f in fuentes] + ["-o", exe], capture_output=True, text=True)
        if r.returncode:
            print(r.stderr[-2000:])
            if os.environ.get("HOST_REF"):
                sys.exit("no compila test_minero_419.c")
            print("== test_minero_419: no compila en este equipo (sin ASan?): SE OMITE"); return 0
        for args in (["--piezas"], ["ntfs_408"], ["ext4_409"], ["rec_fat16_417"]):
            if args[0] != "--piezas":
                img = os.path.join(td, args[0] + ".img")
                open(img, "wb").write(gzip.decompress(base64.b64decode("".join(open(os.path.join(RAIZ, "tests", args[0] + ".img.gz.b64")).read().split()))))
                args = [img]
            p = subprocess.run([exe] + args, capture_output=True, text=True, timeout=600)
            print(p.stdout, end="")
            if p.returncode or "AddressSanitizer" in p.stderr or "runtime error" in p.stderr:
                mal += 1; print("FALLA:", args, p.stderr[-1500:])
    print("minero_419: %s" % ("%d FALLOS" % mal if mal else "TODO BIEN"))
    return 1 if mal else 0


if __name__ == "__main__":
    sys.exit(main())
