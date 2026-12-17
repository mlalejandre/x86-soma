#!/usr/bin/env python3
"""SOMA_863_VIDEO_SIMD: el reproductor con las rutinas SSE4.2/AVX2 de libavc y libhevc da EXACTAMENTE la misma imagen que con las
de C, y cuanto mas rapido decodifica.

Usa el banco del 252 (tests/vplay_host_252.c: el mismo codigo que va en ring 3, en el anfitrion) con videos de ffmpeg:
  - h264_720: 1280x720, H.264 High con fotogramas B (libx264)
  - h264_base: 640x360, H.264 Baseline
  - hevc_720: 1280x720, H.265 Main (libx265), en MP4 'hvc1'
Cada uno se reproduce entero (guion "normal") con SOMA_VP_SIMD=0 (C), 2 (SSE4.2) y 3 (AVX2, si la CPU lo tiene) y se compara la
huella de todos los pixeles de todos los fotogramas. Despues se dice el tiempo de cada nivel (mejor de dos pasadas sin huella).
Con AVX2 cambia la conversion a XRGB (las rutinas AVX2 de libavc no se usan: no daban la imagen exacta; libhevc no las tiene).
Sin ffmpeg con libx264/libx265, o fuera de x86_64, se salta (no falla).
    python3 tests/test_video_simd_863.py"""
import os
import platform
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_vplay_252 as banco      # noqa: E402

RECETAS = {
    "h264_720": ["-f", "lavfi", "-i", "testsrc2=size=1280x720:rate=30:duration=6", "-c:v", "libx264", "-profile:v", "high", "-bf", "2",
                 "-g", "60", "-b:v", "2500k", "-pix_fmt", "yuv420p", "-an", "-movflags", "+faststart"],
    "h264_base": ["-f", "lavfi", "-i", "testsrc2=size=640x360:rate=30:duration=6", "-c:v", "libx264", "-profile:v", "baseline", "-g", "60",
                  "-b:v", "800k", "-pix_fmt", "yuv420p", "-an", "-movflags", "+faststart"],
    "hevc_720": ["-f", "lavfi", "-i", "testsrc2=size=1280x720:rate=30:duration=6", "-c:v", "libx265", "-x265-params", "log-level=error",
                 "-tag:v", "hvc1", "-b:v", "1500k", "-pix_fmt", "yuv420p", "-an", "-movflags", "+faststart"],
}


def cpu_avx2():
    try:
        return " avx2 " in " " + open("/proc/cpuinfo").read().replace("\n", " ") + " "
    except OSError:
        return False


def main():
    if platform.machine().lower() not in ("x86_64", "amd64"):
        print("[video_simd_863] solo en x86_64: SE OMITE")
        return 0
    ff = shutil.which("ffmpeg")
    enc = subprocess.run([ff, "-hide_banner", "-encoders"], capture_output=True, text=True).stdout if ff else ""
    if not ff or "libx264" not in enc or "libx265" not in enc:
        print("[video_simd_863] sin ffmpeg con libx264 y libx265: SE OMITE")
        return 0
    exe = banco.compilar()
    if not exe:
        return 1
    videos = {}
    for nombre, r in RECETAS.items():
        p = os.path.join(banco.OUT, nombre + "_863.mp4")
        if not os.path.exists(p) and subprocess.run([ff, "-nostdin", "-loglevel", "error", "-y"] + r + [p]).returncode != 0:
            print("[video_simd_863] ffmpeg no pudo hacer", nombre); return 1
        videos[nombre] = p
    niveles = [("C", "0"), ("SSE4.2", "2")] + ([("AVX2", "3")] if cpu_avx2() else [])
    fallos = 0
    for nombre, p in videos.items():
        huellas, tiempos = {}, {}
        for etiqueta, nivel in niveles:
            mejor = None
            for k in range(3):                                   # la primera, con huella; las otras dos miden (sin huella)
                env = dict(os.environ, SOMA_VP_SIMD=nivel, **({"SOMA_VP_HUELLA": "1"} if k == 0 else {}))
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
        linea = "[video_simd_863] %-9s" % nombre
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
    print("[video_simd_863] %s" % ("OK" if not fallos else "%d fallos" % fallos))
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit(main())
