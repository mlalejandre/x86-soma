#!/usr/bin/env python3
"""SOMA_864_VIDEO_HILOS: el H.265 en varios nucleos da EXACTAMENTE la misma imagen que con uno, y cuanto mas rapido va.
SOMA_865_VP9_HILOS: y el VP9 (por columnas de tiles y con el filtro en paralelo).

Usa el banco del 252 (tests/vplay_host_252.c, el mismo codigo que va en ring 3) de dos maneras:
  - con los hilos vacios de siempre y SOMA_VP_NUCLEOS=3: libhevc no consigue arrancar ningun hilo y el principal hace todo el
    trabajo (lo que pasa en SOMA cuando no queda ningun nucleo libre);
  - con hilos POSIX de verdad (tests/ithread_pthread_864.c) y 2, 3 y 4 nucleos.
Cada caso reproduce entero cada video (H.265 a 720p y 1080p; VP9 a 720p, 1080p y 360p con una sola columna de tiles) y compara la
huella de todos los pixeles con la de un nucleo.
Los tiempos dependen de cuantos nucleos tenga el anfitrion. Sin ffmpeg con libx265, o fuera de x86_64, se salta.
    python3 tests/test_video_hilos_864.py"""
import os
import platform
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_vplay_252 as banco      # noqa: E402

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VIDEOS = {
    "hevc_720": ["-f", "lavfi", "-i", "testsrc2=size=1280x720:rate=30:duration=6", "-c:v", "libx265", "-x265-params", "log-level=error",
                 "-tag:v", "hvc1", "-b:v", "1500k", "-pix_fmt", "yuv420p", "-an", "-movflags", "+faststart"],
    "hevc_1080": ["-f", "lavfi", "-i", "testsrc2=size=1920x1080:rate=30:duration=4", "-c:v", "libx265", "-x265-params", "log-level=error",
                  "-tag:v", "hvc1", "-b:v", "2500k", "-pix_fmt", "yuv420p", "-an", "-movflags", "+faststart"],
    # SOMA_865_VP9_HILOS: VP9 como el de YouTube (4 columnas de tiles a 1080p, 2 a 720p) y uno de una sola columna (hilo de filtro)
    "vp9_720": ["-f", "lavfi", "-i", "testsrc2=size=1280x720:rate=30:duration=5", "-c:v", "libvpx-vp9", "-b:v", "1800k", "-tile-columns", "2",
                "-deadline", "realtime", "-cpu-used", "8", "-pix_fmt", "yuv420p", "-an"],
    "vp9_1080": ["-f", "lavfi", "-i", "testsrc2=size=1920x1080:rate=30:duration=4", "-c:v", "libvpx-vp9", "-b:v", "3000k", "-tile-columns", "2",
                 "-deadline", "realtime", "-cpu-used", "8", "-pix_fmt", "yuv420p", "-an"],
    "vp9_1col": ["-f", "lavfi", "-i", "testsrc2=size=640x360:rate=30:duration=5", "-c:v", "libvpx-vp9", "-b:v", "800k", "-tile-columns", "0",
                 "-deadline", "realtime", "-cpu-used", "8", "-pix_fmt", "yuv420p", "-an"],
}


def corre(exe, video, nucleos, huella):
    env = dict(os.environ, SOMA_VP_NUCLEOS=str(nucleos), **({"SOMA_VP_HUELLA": "1"} if huella else {}))
    t0 = time.time()
    r = subprocess.run([exe, video, "normal"], capture_output=True, text=True, env=env, timeout=900)
    dt = time.time() - t0
    m = re.search(r"huella ([0-9a-f]{16}) de (\d+) fotogramas", r.stdout)
    return r.returncode, (m.group(1), int(m.group(2))) if m else None, dt, r.stdout


def main():
    if platform.machine().lower() not in ("x86_64", "amd64"):
        print("[video_hilos_864] solo en x86_64: SE OMITE"); return 0
    ff = shutil.which("ffmpeg")
    enc = subprocess.run([ff, "-hide_banner", "-encoders"], capture_output=True, text=True).stdout if ff else ""
    if not ff or "libx265" not in enc or "libvpx-vp9" not in enc:
        print("[video_hilos_864] sin ffmpeg con libx265 y libvpx-vp9: SE OMITE"); return 0
    exe = banco.compilar()
    if not exe:
        return 1
    # la variante con hilos de verdad: los mismos objetos, con ithread_pthread_864.c en lugar de los hilos vacios
    objs = sorted(os.path.join(banco.OUT, f) for f in os.listdir(banco.OUT) if f.endswith(".o") and f != "hilos.o")
    exe_pt = os.path.join(banco.OUT, "vplay_host_hilos")
    r = subprocess.run([banco.CC, "-O2", "-g", "-Wall", "-Wextra", "-Werror", os.path.join(RAIZ, "tests", "vplay_host_252.c"),
                        os.path.join(RAIZ, "tests", "ithread_pthread_864.c")] + objs + ["-lm", "-lpthread", "-o", exe_pt],
                       capture_output=True, text=True)
    if r.returncode != 0:
        print("[video_hilos_864] FALLO al enlazar con pthreads:\n" + r.stdout[-1500:] + r.stderr[-1500:]); return 1
    fallos = 0
    for nombre, receta in VIDEOS.items():
        p = os.path.join(banco.OUT, nombre + ("_864.webm" if nombre.startswith("vp9") else "_864.mp4"))
        if not os.path.exists(p) and subprocess.run([ff, "-nostdin", "-loglevel", "error", "-y"] + receta + [p]).returncode != 0:
            print("[video_hilos_864] ffmpeg no pudo hacer", nombre); return 1
        rc, ref, _, txt = corre(exe, p, 1, True)
        if rc != 0 or not ref:
            print("  FALLO %s con un nucleo:\n    %s" % (nombre, "\n    ".join(txt.strip().splitlines()[-4:]))); fallos += 1; continue
        casos = [("sin hilos libres (3 pedidos)", exe, 3)] + [("%d nucleos" % n, exe_pt, n) for n in (2, 3, 4)]
        t1 = min(corre(exe_pt, p, 1, False)[2] for _ in range(2))
        linea = "[video_hilos_864] %-9s 1 nucleo %.2f s" % (nombre, t1)
        for etiqueta, e, n in casos:
            rc, h, _, txt = corre(e, p, n, True)
            if rc != 0 or h != ref:
                fallos += 1
                print("  FALLO %s, %s: imagen %s frente a %s (salida %d)\n    %s" % (nombre, etiqueta, h, ref, rc, "\n    ".join(txt.strip().splitlines()[-3:])))
            if e is exe_pt:
                t = min(corre(e, p, n, False)[2] for _ in range(2))
                linea += " | %d: %.2f s (x%.1f)" % (n, t, t1 / max(t, 1e-3))
        print(linea + " | %d fotogramas" % ref[1])
    print("[video_hilos_864] %s (anfitrion con %d nucleos)" % ("OK" if not fallos else "%d fallos" % fallos, os.cpu_count() or 1))
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit(main())
