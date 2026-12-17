#!/usr/bin/env python3
"""SOMA_866_VP9_SIMD: el VP9 con las rutinas SSE2, SSSE3 y AVX2 de libvpx (intrinsecos, sin ensamblador) da EXACTAMENTE la misma imagen
que con las de C, y cuanto mas rapido decodifica.

Usa el banco del 252 (tests/vplay_host_252.c: el mismo codigo que va en ring 3, en el anfitrion) con videos VP9 de ffmpeg (libvpx-vp9):
  - vp9_720: 1280x720, dos columnas de teselas
  - vp9_1080: 1920x1080, dos columnas de teselas
Cada uno se reproduce entero (guion "normal", con un solo hilo: SOMA_VP_NUCLEOS=1) con SOMA_VP_SIMD=0 (C: VPX_SIMD_CAPS_MASK=0),
2 (sin AVX2: hasta SSE4.1) y 3 (todas, si la CPU tiene AVX2) y se compara la huella de todos los pixeles de todos los fotogramas. Despues
se dice el tiempo de cada nivel (mejor de dos pasadas sin huella). Las rutinas que trae libvpx sin ensamblador son la transformada
inversa (SSE2, SSSE3, AVX2) y el filtro de bloques (SSE2, AVX2); la interpolacion sigue en C (sus versiones SIMD necesitan nasm).
Sin ffmpeg con libvpx-vp9, o fuera de x86_64, se salta (no falla).
    python3 tests/test_vp9_simd_866.py"""
import os
import platform
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_vplay_252 as banco      # noqa: E402
from test_video_simd_863 import cpu_avx2      # noqa: E402

RECETAS = {
    "vp9_720": ["-f", "lavfi", "-i", "testsrc2=size=1280x720:rate=30:duration=5", "-c:v", "libvpx-vp9", "-b:v", "1800k", "-tile-columns", "1",
                "-deadline", "realtime", "-cpu-used", "8", "-pix_fmt", "yuv420p", "-an"],
    "vp9_1080": ["-f", "lavfi", "-i", "testsrc2=size=1920x1080:rate=30:duration=4", "-c:v", "libvpx-vp9", "-b:v", "3000k", "-tile-columns", "1",
                 "-deadline", "realtime", "-cpu-used", "8", "-pix_fmt", "yuv420p", "-an"],
}


def main():
    if platform.machine().lower() not in ("x86_64", "amd64"):
        print("[vp9_simd_866] solo en x86_64: SE OMITE")
        return 0
    ff = shutil.which("ffmpeg")
    enc = subprocess.run([ff, "-hide_banner", "-encoders"], capture_output=True, text=True).stdout if ff else ""
    if not ff or "libvpx-vp9" not in enc:
        print("[vp9_simd_866] sin ffmpeg con libvpx-vp9: SE OMITE")
        return 0
    exe = banco.compilar()
    if not exe:
        return 1
    videos = {}
    for nombre, r in RECETAS.items():
        p = os.path.join(banco.OUT, nombre + "_866.webm")
        if not os.path.exists(p) and subprocess.run([ff, "-nostdin", "-loglevel", "error", "-y"] + r + [p]).returncode != 0:
            print("[vp9_simd_866] ffmpeg no pudo hacer", nombre); return 1
        videos[nombre] = p
    niveles = [("C", "0"), ("SSE", "2")] + ([("AVX2", "3")] if cpu_avx2() else [])
    fallos = 0
    for nombre, p in videos.items():
        huellas, tiempos = {}, {}
        for etiqueta, nivel in niveles:
            mejor = None
            for k in range(3):                                   # la primera, con huella; las otras dos miden (sin huella)
                env = dict(os.environ, SOMA_VP_SIMD=nivel, SOMA_VP_NUCLEOS="1", **({"SOMA_VP_HUELLA": "1"} if k == 0 else {}))
                env.pop("VPX_SIMD_CAPS", None)
                env.pop("VPX_SIMD_CAPS_MASK", None)
                t0 = time.time()
                r = subprocess.run([exe, p, "normal"], capture_output=True, text=True, env=env, timeout=900)
                dt = time.time() - t0
                if r.returncode != 0:
                    fallos += 1
                    print("  FALLO %s con %s:\n    %s" % (nombre, etiqueta, "\n    ".join(r.stdout.strip().splitlines()[-5:])))
                    break
                if k == 0:
                    m = re.search(r"huella ([0-9a-f]{16}) de (\d+) fotogramas", r.stdout)
                    huellas[etiqueta] = (m.group(1), int(m.group(2))) if m else None
                else:
                    mejor = dt if mejor is None or dt < mejor else mejor
            tiempos[etiqueta] = mejor
        base = huellas.get("C")
        linea = "[vp9_simd_866] %-9s" % nombre
        distintas = 0
        for etiqueta, _ in niveles:
            if tiempos.get(etiqueta) is None:
                continue
            if huellas.get(etiqueta) != base or base is None:
                fallos += 1; distintas += 1
                print("  FALLO %s: con %s la imagen no es la de C (%s frente a %s)" % (nombre, etiqueta, huellas.get(etiqueta), base))
            linea += "  %s %.2f s%s" % (etiqueta, tiempos[etiqueta], "" if etiqueta == "C" else " (x%.1f)" % (tiempos["C"] / max(tiempos[etiqueta], 1e-3)))
        if base:
            linea += "  | %d fotogramas, %s" % (base[1], "imagen identica en todos los niveles" if not distintas else "IMAGEN DISTINTA")
        print(linea)
    print("[vp9_simd_866] %s" % ("OK" if not fallos else "%d fallos" % fallos))
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit(main())
