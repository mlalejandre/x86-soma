#!/usr/bin/env python3
"""SOMA_252_VIDEO_NATIVO: el reproductor de video nativo, entero, en el anfitrion.

Compila para el anfitrion el MISMO codigo que va en ring 3 (src/user/vplay + third_party/libavc + third_party/libxaac) y lo
enfrenta a un nucleo simulado (tests/vplay_host_252.c) con videos generados por ffmpeg:
  - yt18:   640x360, H.264 Baseline + AAC estereo, indice al principio  (como el formato 18 de YouTube)
  - alto:   854x480, H.264 High con fotogramas B + AAC mono, indice al FINAL del archivo
  - mudo:   solo video (sin pista de audio)
Guiones: normal (todos los fotogramas, a su hora, hasta el final), lento (red mas lenta que el video), saltos (adelante,
atras, pausa, casi al final) y corte (la descarga falla a la mitad). Ademas compara lo decodificado con ffmpeg.
La primera vez tarda (compila unas 270 fuentes de terceros); despues reutiliza build/tests/vplay252/.
Sin ffmpeg con libx264 y aac la prueba se salta (no falla)."""
import concurrent.futures
import glob
import os
import platform
import shutil
import subprocess
import sys

RAIZ = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
OUT = os.path.join(RAIZ, "build", "tests", "vplay252")
CC = os.environ.get("HOST_CC") or os.environ.get("CC") or "cc"
T = os.path.join(RAIZ, "third_party")
V = os.path.join(RAIZ, "src", "user", "vplay")
AVC_INC = ["-I" + os.path.join(T, "libavc", "common"), "-I" + os.path.join(T, "libavc", "decoder"), "-DX86"]
XA_INC = ["-I" + os.path.join(T, "libxaac", "common"), "-I" + os.path.join(T, "libxaac", "decoder"), "-I" + os.path.join(T, "libxaac", "decoder", "drc_src")]

HILOS = r'''
int ithread_get_handle_size(void){return 8;} int ithread_get_mutex_lock_size(void){return 8;} int ithread_get_cond_struct_size(void){return 8;}
int ithread_create(void*a,void*b,void*c,void*d){(void)a;(void)b;(void)c;(void)d;return -1;} int ithread_join(void*a,void**b){(void)a;(void)b;return 0;}
int ithread_mutex_init(void*a){(void)a;return 0;} int ithread_mutex_destroy(void*a){(void)a;return 0;} int ithread_mutex_lock(void*a){(void)a;return 0;} int ithread_mutex_unlock(void*a){(void)a;return 0;}
int ithread_cond_init(void*a){(void)a;return 0;} int ithread_cond_destroy(void*a){(void)a;return 0;} int ithread_cond_wait(void*a,void*b){(void)a;(void)b;return 0;} int ithread_cond_signal(void*a){(void)a;return 0;}
void ithread_yield(void){} void ithread_usleep(unsigned u){(void)u;} void ithread_set_name(char*n){(void)n;}
int ithread_set_affinity(int c){(void)c;return 0;}
int vp_nucleos_libres(void){return 0;} void vp_toca(void*p,unsigned long n){(void)p;(void)n;} int vp_tocar_monton; int vp_hilo_crea(void*h,void*f,void*a){(void)h;(void)f;(void)a;return -1;}
'''


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, **kw)


def compilar():
    os.makedirs(OUT, exist_ok=True)
    trabajos = []
    for f in sorted(glob.glob(os.path.join(T, "libavc", "common", "*.c")) + glob.glob(os.path.join(T, "libavc", "decoder", "*.c"))):
        trabajos.append((f, os.path.join(OUT, "avc_" + os.path.basename(f)[:-2] + ".o"), ["-O2", "-w"] + AVC_INC))
    for d in ("common", "decoder", os.path.join("decoder", "drc_src"), os.path.join("decoder", "generic")):
        for f in sorted(glob.glob(os.path.join(T, "libxaac", d, "*.c"))):
            trabajos.append((f, os.path.join(OUT, "xa_" + os.path.basename(f)[:-2] + ".o"), ["-O2", "-w", "-Wno-incompatible-pointer-types"] + XA_INC))   # SOMA_300_CI: gcc 14 y clang lo dan como error
    HEVC_INC = ["-I" + os.path.join(T, "libhevc", "common"), "-I" + os.path.join(T, "libhevc", "decoder"), "-DX86", "-DENABLE_MAIN_REXT_PROFILE", "-DDISABLE_AVX2", "-DDISABLE_SEI"]   # SOMA_582_MEDIA_HEVC
    for f in sorted(glob.glob(os.path.join(T, "libhevc", "common", "*.c")) + glob.glob(os.path.join(T, "libhevc", "decoder", "*.c"))):
        trabajos.append((f, os.path.join(OUT, "hevc_" + os.path.basename(f)[:-2] + ".o"), ["-O2", "-w"] + HEVC_INC))
    # SOMA_863_VIDEO_SIMD: las rutinas x86 de las dos bibliotecas, con las mismas banderas que en ring 3 (Makefile, VP_*_X86_*)
    if platform.machine().lower() in ("x86_64", "amd64"):
        for lib, inc, pre in (("libavc", AVC_INC, "avcx_"), ("libhevc", HEVC_INC, "hevcx_")):
            for f in sorted(glob.glob(os.path.join(T, lib, "x86", "*.c"))):
                b = os.path.basename(f)
                isa = [] if "function_selector" in b else ["-mavx2"] if "avx2" in b else ["-msse4.2"] if ("sse42" in b or "ssse3" in b) else []
                trabajos.append((f, os.path.join(OUT, pre + b[:-2] + ".o"), ["-O2", "-w"] + isa + inc))
    # SOMA_583_MEDIA_WEBM; SOMA_866_VP9_SIMD: en un x86_64, la configuracion de ring 3 (config/x86_64, con sus rutinas SSE2, SSSE3 y AVX2
    # y las mismas banderas que el Makefile, VP_VPX_*); en otro procesador (un Mac con ARM), la generica sin las carpetas x86
    VX = os.path.join(T, "libvpx")
    x86 = platform.machine().lower() in ("x86_64", "amd64")
    VPX_INC = ["-I" + VX, "-I" + os.path.join(VX, "config", "x86_64" if x86 else "")]
    O = os.path.join(T, "opus")
    OPUS_INC = ["-I" + os.path.join(O, d) for d in ("include", "celt", "silk", os.path.join("silk", "float"), "src")] + ["-DOPUS_BUILD", "-DUSE_ALLOCA"]
    for raiz, inc, pre in ((VX, VPX_INC, "vpx_"), (O, OPUS_INC, "opus_")):
        for d, _, fs in os.walk(raiz):
            for f in sorted(fs):
                if not f.endswith(".c"):
                    continue
                isa = []
                if raiz == VX:
                    rel = os.path.relpath(os.path.join(d, f), VX).replace(os.sep, "/")
                    if x86 and rel == "config/vpx_config.c":
                        continue
                    if not x86 and (rel.startswith("config/x86_64/") or "/x86/" in rel or rel == "vpx_ports/emms_mmx.c"):
                        continue
                    isa = ["-mssse3"] if f.endswith("_ssse3.c") else ["-mavx2"] if f.endswith("_avx2.c") else []
                trabajos.append((os.path.join(d, f), os.path.join(OUT, pre + f[:-2] + ".o"), ["-O2", "-w"] + isa + inc))
    estricto = ["-O2", "-g", "-Wall", "-Wextra", "-Werror"]
    trabajos.append((os.path.join(V, "vp_vdec.c"), os.path.join(OUT, "vp_vdec.o"), estricto + AVC_INC))
    trabajos.append((os.path.join(V, "vp_adec.c"), os.path.join(OUT, "vp_adec.o"), estricto + XA_INC))
    trabajos.append((os.path.join(V, "vp_core.c"), os.path.join(OUT, "vp_core.o"), estricto))
    trabajos.append((os.path.join(V, "vp_hdec.c"), os.path.join(OUT, "vp_hdec.o"), estricto + HEVC_INC))
    trabajos.append((os.path.join(V, "vp_vp9.c"), os.path.join(OUT, "vp_vp9.o"), estricto + VPX_INC))
    trabajos.append((os.path.join(V, "vp_opus.c"), os.path.join(OUT, "vp_opus.o"), estricto + OPUS_INC))
    CORE = os.path.join(RAIZ, "src", "core")                 # SOMA_640_GITHUB: el codificador del 631 (vp_core.c llama a vp_codifica)
    trabajos.append((os.path.join(V, "vp_cod.c"), os.path.join(OUT, "vp_cod.o"), estricto + ["-I" + CORE]))
    trabajos.append((os.path.join(CORE, "h264_enc.c"), os.path.join(OUT, "enc_h264.o"), estricto + ["-I" + CORE]))
    trabajos.append((os.path.join(CORE, "aac_enc.c"), os.path.join(OUT, "enc_aac.o"), estricto + ["-I" + CORE]))
    for f in ("vp_aud.c", "vp_ogg.c"):                     # SOMA_581_MEDIA_AUDIO: MP3, FLAC y Ogg Vorbis
        trabajos.append((os.path.join(V, f), os.path.join(OUT, f[:-2] + ".o"), ["-O2", "-g", "-w", "-I" + os.path.join(T, "audio")]))
    hilos = os.path.join(OUT, "hilos.c")
    if not os.path.exists(hilos) or open(hilos).read() != HILOS:   # SOMA_582: cambia con libhevc
        with open(hilos, "w") as fh:
            fh.write(HILOS)
    trabajos.append((hilos, os.path.join(OUT, "hilos.o"), ["-O2"]))
    cab = max(os.path.getmtime(p) for p in glob.glob(os.path.join(V, "*.h")))
    cfg = max(os.path.getmtime(p) for p in glob.glob(os.path.join(VPX_INC[1][2:], "*")) if os.path.isfile(p))   # SOMA_866: si cambia la configuracion, se recompila libvpx

    def uno(t):
        src, obj, fl = t
        if os.path.exists(obj) and os.path.getmtime(obj) >= max(os.path.getmtime(src), cab if src.startswith(V) else 0, cfg if src.startswith(VX) else 0):
            return None
        tmp = obj + ".%d.tmp" % os.getpid()               # SOMA_912_PRUEBAS_QUIETAS: un .o a medias (prueba cortada) nunca parece hecho
        r = run([CC] + fl + ["-c", src, "-o", tmp])
        if r.returncode == 0:
            os.replace(tmp, obj)
            return None
        if os.path.exists(tmp):
            os.remove(tmp)
        return "%s:\n%s" % (src, r.stdout.decode("utf-8", "replace")[-1500:])
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as ex:
        errores = [e for e in ex.map(uno, trabajos) if e]
    if errores:
        print("[vplay_252] FALLO al compilar:\n" + "\n".join(errores[:3]))
        return None
    exe = os.path.join(OUT, "vplay_host")
    r = run([CC, "-O2", "-g", "-Wall", "-Wextra", "-Werror", os.path.join(RAIZ, "tests", "vplay_host_252.c")] + [t[1] for t in trabajos] + ["-lm", "-o", exe + ".tmp"])
    if r.returncode == 0:
        os.replace(exe + ".tmp", exe)                     # SOMA_912_PRUEBAS_QUIETAS
    if r.returncode != 0:
        print("[vplay_252] FALLO al enlazar:\n" + r.stdout.decode("utf-8", "replace")[-2500:])
        return None
    return exe


def videos():
    ff = shutil.which("ffmpeg")
    if not ff:
        return None
    enc = run([ff, "-hide_banner", "-encoders"]).stdout.decode("utf-8", "replace")
    if "libx264" not in enc or " aac " not in enc:
        return None
    base = [ff, "-nostdin", "-loglevel", "error", "-y"]
    out = {}
    recetas = {
        "yt18": ["-f", "lavfi", "-i", "testsrc2=size=640x360:rate=30:duration=14", "-f", "lavfi", "-i", "sine=frequency=330:duration=14:sample_rate=44100",
                 "-c:v", "libx264", "-profile:v", "baseline", "-g", "60", "-b:v", "500k", "-pix_fmt", "yuv420p", "-c:a", "aac", "-ac", "2", "-b:a", "96k", "-movflags", "+faststart"],
        "alto": ["-f", "lavfi", "-i", "testsrc2=size=854x480:rate=30:duration=12", "-f", "lavfi", "-i", "sine=frequency=440:duration=12:sample_rate=44100",
                 "-c:v", "libx264", "-profile:v", "high", "-bf", "2", "-g", "90", "-b:v", "900k", "-pix_fmt", "yuv420p", "-c:a", "aac", "-ac", "1", "-b:a", "64k"],
        "mudo": ["-f", "lavfi", "-i", "testsrc2=size=320x180:rate=25:duration=8", "-c:v", "libx264", "-profile:v", "main", "-g", "50", "-pix_fmt", "yuv420p", "-an", "-movflags", "+faststart"],
    }
    for n, son in (('vivo', 1), ('vivomudo', 0)):               # SOMA_1032_VIDEO: un flujo como el que hace el navegador con lo que le da la pagina (MediaSource)
        recetas[n] = ["-f", "lavfi", "-i", "testsrc2=size=320x180:rate=25:duration=8"] + (["-f", "lavfi", "-i", "sine=frequency=440:duration=8:sample_rate=44100", "-c:a", "aac", "-ac", "2"] if son else []) + [
                      "-c:v", "libx264", "-profile:v", "main", "-g", "50", "-pix_fmt", "yuv420p", "-live", "1", "-f", "matroska"]
    # SOMA_1118_SALTOS: el flujo que hace el navegador tras saltar: no empieza en cero sino en la clave de antes del salto
    recetas["vivo20"] = recetas["vivo"][:-2] + ["-output_ts_offset", "20"] + recetas["vivo"][-2:]
    # SOMA_897_VIDEO_ENTERO: una grabacion de 24 s a 4 Mb/s (12 MB, mas que el anillo de 8 MiB) con el sonido mal intercalado
    recetas["grab897"] = ["-f", "lavfi", "-i", "testsrc2=size=640x360:rate=30:duration=24", "-f", "lavfi", "-i", "sine=frequency=330:duration=24:sample_rate=48000",
                          "-c:v", "libx264", "-preset", "ultrafast", "-g", "60", "-b:v", "4000k", "-pix_fmt", "yuv420p", "-c:a", "aac", "-ac", "1", "-b:a", "96k"]
    for nombre, r in recetas.items():
        p = os.path.join(OUT, nombre + ".mp4")
        if not os.path.exists(p):
            if run(base + r + [p + ".tmp.mp4"]).returncode != 0:   # SOMA_912_PRUEBAS_QUIETAS: un video a medias nunca parece hecho
                return None
            os.replace(p + ".tmp.mp4", p)
        out[nombre] = p
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import mp4_intercala_897
    for nombre, ret in (("audiofinal", None), ("audiotarde", 12.0)):
        p = os.path.join(OUT, nombre + "_897.mp4")
        if not os.path.exists(p):
            mp4_intercala_897.reordena(out["grab897"], p + ".tmp.mp4", ret)
            os.replace(p + ".tmp.mp4", p)                 # SOMA_912_PRUEBAS_QUIETAS
        out[nombre] = p
    return out


def audio_253(exe, vs):
    """SOMA_253: modo solo audio: PCM 16 kHz mono; se compara con el que saca ffmpeg del mismo MP4 (mejor desfase, relacion senal/error)."""
    ff = shutil.which("ffmpeg")
    fallos = 0
    for nombre in ("yt18", "alto"):
        pcm = os.path.join(OUT, nombre + ".pcm")
        for guion, kib in (("audio", None), ("audio", "30"), ("audio5", None)):
            r = run([exe, vs[nombre], guion] + ([kib] if kib else ["0"]) + [pcm], timeout=600)
            txt = r.stdout.decode("utf-8", "replace").strip().splitlines()
            if r.returncode != 0:
                fallos += 1
                print("  FALLO %s/%s%s:\n    %s" % (nombre, guion, " " + kib if kib else "", "\n    ".join(txt[-6:])))
        r = run([exe, vs[nombre], "audio", "0", pcm], timeout=600)
        ref = os.path.join(OUT, nombre + "_ref.pcm")
        if ff and run([ff, "-nostdin", "-loglevel", "error", "-y", "-i", vs[nombre], "-vn", "-ac", "1", "-ar", "16000", "-f", "s16le", ref]).returncode == 0:
            import array
            a = array.array("h"); b = array.array("h")
            a.frombytes(open(pcm, "rb").read()); b.frombytes(open(ref, "rb").read())
            n = min(len(a), len(b)) - 4000
            mejor = None
            for lag in range(-1200, 1200, 4):                      # ffmpeg descarta el relleno inicial del codec: hay un desfase fijo
                num = 0; den = 0
                for i in range(2000, 2000 + 6000, 3):
                    x = a[i + lag] if 0 <= i + lag < len(a) else 0; y = b[i]
                    num += (x - y) * (x - y); den += y * y
                if mejor is None or num < mejor[0]: mejor = (num, den, lag)
            snr = 10 * __import__("math").log10(max(mejor[1], 1) / max(mejor[0], 1))
            print("[vplay_253] %s: %d muestras (ffmpeg %d), desfase %d, relacion senal/error %.1f dB" % (nombre, len(a), len(b), mejor[2], snr))
            if snr < 20 or abs(len(a) - len(b)) > 2400:
                fallos += 1
                print("  FALLO: el audio no coincide con el de ffmpeg")
    return fallos


def area(px, sw, sh, dw, dh):
    """reduccion por promedio de area exacto de una imagen bgr0 (bytes) de sw x sh a dw x dh; devuelve bytes bgr0"""
    def pesos(n_in, n_out):
        e = n_in / n_out; t = []
        for o in range(n_out):
            a, b = o * e, (o + 1) * e; l = []
            for i in range(int(a), min(n_in, int(b) + 1)):
                wgt = min(b, i + 1) - max(a, i)
                if wgt > 1e-9: l.append((i, wgt))
            t.append((l, b - a))
        return t
    ph, pv = pesos(sw, dw), pesos(sh, dh)
    tmp = []
    for y in range(sh):
        fila = px[y * sw * 4:(y + 1) * sw * 4]; o = []
        for l, tot in ph:
            o.append([sum(fila[i * 4 + c] * wgt for i, wgt in l) / tot for c in range(3)])
        tmp.append(o)
    out = bytearray(dw * dh * 4)
    for y, (l, tot) in enumerate(pv):
        for x in range(dw):
            for c in range(3):
                out[(y * dw + x) * 4 + c] = int(sum(tmp[i][x][c] * wgt for i, wgt in l) / tot + 0.5)
    return bytes(out)


def fotogramas_622(exe, vs):
    """SOMA_622_MONTAJE_DECOD: el modo fotogramas del editor de video. El guion del arnes (saltos, orden, tamano); y el primer
    fotograma tras saltar a 3 s se compara con el que saca ffmpeg en ese instante (a tamano real y reducido a 320 de ancho)."""
    import array, math
    ff = shutil.which("ffmpeg")
    fallos = 0
    for nombre in ("yt18", "alto", "mudo"):
        for ancho in (0, 320):
            vol = os.path.join(OUT, "%s_fr%d.raw" % (nombre, ancho))
            r = run([exe, vs[nombre], "fotogramas", str(ancho), vol], timeout=600)
            txt = r.stdout.decode("utf-8", "replace").strip().splitlines()
            if r.returncode != 0:
                fallos += 1
                print("  FALLO %s/fotogramas %d:\n    %s" % (nombre, ancho, "\n    ".join(txt[-6:])))
                continue
            if not ff or not os.path.exists(vol):
                continue
            d = open(vol, "rb").read(); w, h = array.array("I", d[:8])
            ref = os.path.join(OUT, "%s_fr%d_ref.raw" % (nombre, ancho))
            if run([ff, "-nostdin", "-loglevel", "error", "-y", "-ss", "3", "-i", vs[nombre], "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "bgr0", ref]).returncode != 0:
                continue
            a = d[8:]; b = open(ref, "rb").read()
            if ancho:      # el de ffmpeg a tamano real, reducido aqui con el promedio de area exacto (con decimales)
                sw_ = {"yt18": 640, "alto": 854, "mudo": 320}[nombre]; sh_ = len(b) // 4 // sw_
                b = area(b, sw_, sh_, w, h)
            if len(a) != len(b):
                fallos += 1; print("  FALLO %s/fotogramas %d: %d bytes, ffmpeg %d" % (nombre, ancho, len(a), len(b))); continue
            se = sum((a[i] - b[i]) ** 2 for i in range(0, len(a), 7) if i % 4 != 3)
            n = len(range(0, len(a), 7)) * 3 // 4
            psnr = 10 * math.log10(255 * 255 / max(se / max(n, 1), 1e-9))
            print("[vplay_622] %s a %s: %dx%d, PSNR frente a ffmpeg %.1f dB" % (nombre, "tamano real" if not ancho else "%d de ancho" % ancho, w, h, psnr))
            if psnr < 30:
                fallos += 1; print("  FALLO: el fotograma no se parece al de ffmpeg")
    return fallos


def rebobina_948(exe, vs):
    """SOMA_948_VIDEO_REBOBINA: saltos adelante y atras con el mismo decodificador en un video mayor que el anillo de entrada (12 MB frente
    a 8 MiB). Al volver atras se leia lo ya sobrescrito: errores e imagen de otro sitio. El primer fotograma de cada salto, contra ffmpeg."""
    import math
    ff = shutil.which("ffmpeg"); fallos = 0; vol = os.path.join(OUT, "rebobina"); ms = [0, 1000, 23000, 12000, 3000, 500, 22000, 8000, 200]
    r = run([exe, vs["grab897"], "fotogramas", "0", vol, ",".join(map(str, ms))], timeout=600)
    txt = r.stdout.decode("utf-8", "replace").strip().splitlines()
    if r.returncode != 0 or not any("errores 0," in l for l in txt):
        fallos += 1; print("  FALLO rebobinar:\n    " + "\n    ".join(txt[-8:]))
    peor = 99.0
    for i, t in enumerate(ms):
        d = open("%s.%d" % (vol, i), "rb").read(); w, h = (int.from_bytes(d[k:k + 4], "little") for k in (0, 4))
        ref = run([ff, "-nostdin", "-loglevel", "error", "-ss", "%.3f" % (t / 1000), "-i", vs["grab897"], "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "bgr0", "-"]).stdout
        a = d[8:]; q = [k for k in range(0, min(len(a), len(ref)), 7) if k % 4 != 3]
        se = sum((a[k] - ref[k]) ** 2 for k in q); peor = min(peor, 10 * math.log10(255 * 255 / max(se / max(len(q), 1), 1e-9)))
    print("[vplay_948] %d saltos en un video de %d MB: el que menos se parece a ffmpeg, %.1f dB" % (len(ms), os.path.getsize(vs["grab897"]) >> 20, peor))
    if peor < 35: fallos += 1; print("  FALLO: tras un salto sale la imagen de otro sitio")
    return fallos


def main():
    # SOMA_912_PRUEBAS_QUIETAS: dos pasadas a la vez (make test-rapido y github_check, o dos make) compilaban y generaban los videos
    # en la misma carpeta y una leia los .o o los .mp4 a medias de la otra. Una pasada cada vez: la segunda espera a la primera.
    os.makedirs(OUT, exist_ok=True)
    cerrojo = open(os.path.join(OUT, ".cerrojo"), "w")
    try:
        import fcntl
        fcntl.flock(cerrojo, fcntl.LOCK_EX)
    except ImportError:
        pass
    exe = compilar()
    if not exe:
        return 1
    vs = videos()
    if not vs:
        print("[vplay_252] compilado; sin ffmpeg (con libx264 y aac) no se generan videos: reproduccion NO probada")
        return 0
    fallos = 0
    casos = [("yt18", "normal", None), ("yt18", "saltos", None), ("yt18", "corte", None), ("yt18", "lento", "40"),
             ("alto", "normal", None), ("alto", "saltos", None), ("alto", "corte", None), ("alto", "lento", "70"),
             ("mudo", "normal", None), ("mudo", "saltos", None), ("vivo", "vivo", None), ("vivo", "vivo", "300"), ("vivomudo", "vivo", None),   # SOMA_1032
             ("audiofinal", "normal", None), ("audiofinal", "saltos", None), ("audiotarde", "normal", None), ("audiotarde", "lento", "600")]   # SOMA_897
    sumas = {}
    for nombre, guion, kib in casos:
        try:                                                     # SOMA_897: un reproductor colgado es un fallo, no una espera eterna
            r = run([exe, vs[nombre], guion] + ([kib] if kib else []), timeout=180 if nombre.startswith("audio") else 600)
        except subprocess.TimeoutExpired:
            fallos += 1
            print("  FALLO %s/%s: el reproductor se queda colgado (no termina)" % (nombre, guion))
            continue
        txt = r.stdout.decode("utf-8", "replace").strip().splitlines()
        if r.returncode != 0:
            fallos += 1
            print("  FALLO %s/%s:\n    %s" % (nombre, guion, "\n    ".join(txt[-6:])))
        elif guion == "normal":
            sumas[nombre] = txt[-1]
    r = run([exe, vs["vivo"], "flujos", vs["vivo20"], vs["vivomudo"]], timeout=120)      # SOMA_1118_SALTOS
    if r.returncode != 0:
        fallos += 1
        print("  FALLO flujos (saltos en un video de MediaSource):\n    " + r.stdout.decode("utf-8", "replace").strip().replace("\n", "\n    ")[-900:])
    fallos += rebobina_948(exe, vs)
    fallos += audio_253(exe, vs)
    fallos += fotogramas_622(exe, vs)
    # determinismo: dos pasadas iguales dan exactamente la misma imagen
    r2 = run([exe, vs["yt18"], "normal"], timeout=600).stdout.decode("utf-8", "replace").strip().splitlines()
    if not r2 or r2[-1] != sumas.get("yt18"):
        fallos += 1
        print("  FALLO: dos reproducciones del mismo video no dan la misma imagen")
    if sumas.get("audiofinal") != sumas.get("audiotarde"):           # SOMA_897: donde vaya el sonido no cambia la imagen
        fallos += 1
        print("  FALLO: la misma grabacion con el sonido en otro sitio da otra imagen")
    print("[vplay_252] %s (%d casos)" % ("OK" if not fallos else "%d fallos" % fallos, len(casos) + 1))
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit(main())
