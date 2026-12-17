#!/usr/bin/env python3
"""SOMA_616_GRABACION_HD: el codificador H.264 contra ffmpeg. Para varios tamanos (con recorte: 1080, impares de macrobloque),
calidades y distancias entre tramas clave, lo que decodifica ffmpeg tiene que ser exactamente lo que el codificador guarda como
referencia; y la calidad (PSNR) tiene que ser buena. Sin ffmpeg: SE OMITE.
    python3 tests/test_h264_616.py [cc]"""
import os, re, shutil, subprocess, sys, tempfile
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def main():
    cc = sys.argv[1] if len(sys.argv) > 1 else 'cc'
    if not shutil.which('ffmpeg'):
        print('test_h264_616: sin ffmpeg: SE OMITE'); return 0
    d = tempfile.mkdtemp(); exe = os.path.join(d, 't')
    r = subprocess.run([cc, '-O2', '-Wall', '-Wextra', '-Werror', '-o', exe, os.path.join(RAIZ, 'tests/test_h264_616.c'),
                        os.path.join(RAIZ, 'src/core/h264_enc.c'), os.path.join(RAIZ, 'src/core/mp4_wr.c'), '-lm'], capture_output=True, text=True)
    if r.returncode: print(r.stderr); print('test_h264_616: no compila'); return 1
    fallos = 0
    # SOMA_869_GRABAR_NUCLEOS: tambien en varios cortes (slices), como al grabar con varios nucleos
    for w, h, qp, n, cl, cortes in [(176, 144, 22, 12, 5, 1), (320, 184, 16, 8, 100, 1), (640, 360, 28, 10, 4, 1), (1920, 1080, 22, 6, 3, 1), (208, 120, 40, 6, 2, 1),
                                    (176, 144, 22, 12, 5, 4), (640, 360, 28, 10, 4, 3), (1920, 1080, 22, 6, 3, 4), (1920, 1080, 22, 6, 3, 8), (208, 120, 40, 6, 2, 8)]:
        base = os.path.join(d, f'v{w}x{h}c{cortes}')
        r = subprocess.run([exe, base, str(w), str(h), str(qp), str(n), str(cl)], capture_output=True, text=True, env=dict(os.environ, SOMA_H264_CORTES=str(cortes)))
        info = r.stdout.strip()
        dec = base + '.dec'
        f = subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'h264', '-i', base + '.h264', '-f', 'rawvideo', '-pix_fmt', 'yuv420p', dec], capture_output=True, text=True)
        a = open(base + '.yuv', 'rb').read() if os.path.exists(base + '.yuv') else b''
        b = open(dec, 'rb').read() if os.path.exists(dec) else b''
        igual = r.returncode == 0 and a and a == b and not f.stderr.strip()
        m = re.search(r'PSNR luma ([0-9.]+)', info); ps = float(m.group(1)) if m else 0
        minps = 46 if qp <= 16 else 40 if qp <= 22 else 34 if qp <= 28 else 24
        ok = igual and ps >= minps
        if not igual and a and b:
            fr = w * h * 3 // 2; k = next((i for i in range(min(len(a), len(b))) if a[i] != b[i]), -1)
            info += f' | distinto desde el byte {k} (trama {k // fr if k >= 0 else "?"}), {len(a)} vs {len(b)} bytes'
        fallos += not ok
        print(('  ok   ' if ok else '  FALLO'), f'{w}x{h} qp {qp}, clave cada {cl}, {cortes} corte{"s" if cortes > 1 else ""}: {info}', f.stderr.strip()[:300])
    # el MP4 (sin audio) y el MOV (con audio): ffprobe los entiende, las tramas son las mismas y el audio es el que se metio
    for con_audio in (0, 1):
        base = os.path.join(d, 'c%d' % con_audio)
        arg = [exe, base, '320', '184', '22', '9', '4'] + (['audio'] if con_audio else [])
        subprocess.run(arg, capture_output=True)
        f = base + ('.mov' if con_audio else '.mp4')
        pr = subprocess.run(['ffprobe', '-v', 'error', '-show_entries', 'stream=codec_name,width,height,nb_frames,duration,sample_rate', '-of', 'compact', f], capture_output=True, text=True)
        a = subprocess.run(['ffmpeg', '-v', 'error', '-i', f, '-map', '0:v', '-f', 'rawvideo', '-pix_fmt', 'yuv420p', '-'], capture_output=True).stdout
        b = open(base + '.yuv', 'rb').read()
        ok = 'codec_name=h264' in pr.stdout and 'width=320' in pr.stdout and 'nb_frames=9' in pr.stdout and a == b and not pr.stderr.strip()
        if con_audio:
            au = subprocess.run(['ffmpeg', '-v', 'error', '-i', f, '-map', '0:a', '-f', 's16le', '-'], capture_output=True).stdout
            ok = ok and 'codec_name=pcm_s16le' in pr.stdout and len(au) == 9 * 2400 * 2
        dur = re.findall(r'duration=([0-9.]+)', pr.stdout)
        fallos += not ok
        print(('  ok   ' if ok else '  FALLO'), ('MOV con audio' if con_audio else 'MP4'), pr.stdout.strip().replace('\n', ' | '), pr.stderr.strip()[:300])
    print('test_h264_616:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0
if __name__ == '__main__':
    sys.exit(main())
