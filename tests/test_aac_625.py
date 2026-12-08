#!/usr/bin/env python3
"""SOMA_625_AAC: el codificador AAC contra ffmpeg. Codifica senales de prueba (tonos, acorde, ruido rosa, silencio, ruido blanco
a tope, onda cuadrada saturada, mono), las decodifica con ffmpeg sin errores y exige: la duracion, el retraso de 1024 muestras,
la relacion senal/ruido segun la senal y la tasa media. Despues un MP4 con video H.264 y el audio AAC: ffprobe ve las dos pistas,
la lista de edicion quita el arranque (el audio decodificado empieza en su sitio) y la duracion cuadra. Sin ffmpeg: SE OMITE.
    python3 tests/test_aac_625.py [cc]"""
import math, os, shutil, struct, subprocess, sys, tempfile
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
R = 48000

def raw(muestras, ch):
    return b''.join(struct.pack('<%dh' % len(m), *m) for m in muestras) if False else struct.pack('<%dh' % (len(muestras) * ch), *[max(-32768, min(32767, int(round(v)))) for fr in muestras for v in (fr if ch == 2 else (fr,))])

def senales():
    import random
    rnd = random.Random(7)
    n = R * 3
    s = {}
    s['tono440'] = ([(8000 * math.sin(2 * math.pi * 440 * i / R),) * 2 for i in range(n)], 2, 128, 40)
    s['acorde'] = ([(sum(3000 * math.sin(2 * math.pi * f * i / R) for f in (262, 330, 392, 523)), sum(2500 * math.sin(2 * math.pi * f * i / R + 1) for f in (196, 294, 440))) for i in range(n)], 2, 160, 25)
    b = [0.0] * 7; rosa = []
    for i in range(n):                                       # ruido rosa (Paul Kellet) un poco filtrado
        w = rnd.uniform(-1, 1)
        b[0] = 0.99886 * b[0] + w * 0.0555179; b[1] = 0.99332 * b[1] + w * 0.0750759; b[2] = 0.96900 * b[2] + w * 0.1538520
        b[3] = 0.86650 * b[3] + w * 0.3104856; b[4] = 0.55000 * b[4] + w * 0.5329522; b[5] = -0.7616 * b[5] - w * 0.0168980
        v = (b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362) * 1800; b[6] = w * 0.115926
        rosa.append((v, -v * 0.7))
    s['rosa'] = (rosa, 2, 160, 7)
    s['silencio'] = ([(0, 0)] * n, 2, 160, None)
    s['blanco_a_tope'] = ([(rnd.randint(-32768, 32767), rnd.randint(-32768, 32767)) for _ in range(n)], 2, 320, None)
    s['cuadrada'] = ([((32767 if (i // 240) % 2 else -32768),) * 2 for i in range(n)], 2, 128, None)
    s['mono'] = ([6000 * math.sin(2 * math.pi * 1000 * i / R) + 3000 * math.sin(2 * math.pi * 3150 * i / R) for i in range(n)], 1, 96, 35)
    return s

def lee(f, ch):
    d = open(f, 'rb').read(); v = struct.unpack('<%dh' % (len(d) // 2), d)
    return [v[i::ch] for i in range(ch)]

def snr(a, b, lag):
    num = den = 0.0
    for i in range(4096, len(a) - 4096):
        if i + lag >= len(b): break
        num += a[i] * a[i]; e = a[i] - b[i + lag]; den += e * e
    return 99.0 if den == 0 else 10 * math.log10(max(num, 1e-9) / den)

def main():
    cc = sys.argv[1] if len(sys.argv) > 1 else 'cc'
    if not shutil.which('ffmpeg'):
        print('test_aac_625: sin ffmpeg: SE OMITE'); return 0
    d = tempfile.mkdtemp(); exe = os.path.join(d, 't')
    r = subprocess.run([cc, '-O2', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-fno-sanitize=shift', '-o', exe, os.path.join(RAIZ, 'tests/test_aac_625.c'),
                        os.path.join(RAIZ, 'src/core/aac_enc.c'), os.path.join(RAIZ, 'src/core/h264_enc.c'), os.path.join(RAIZ, 'src/core/mp4_wr.c'), '-lm'], capture_output=True, text=True)
    if r.returncode: print(r.stderr); print('test_aac_625: no compila'); return 1
    fallos = 0
    for nom, (m, ch, kbps, minsnr) in senales().items():
        fi, fa, fo = (os.path.join(d, nom + x) for x in ('.raw', '.aac', '.dec'))
        open(fi, 'wb').write(raw(m, ch))
        e = subprocess.run([exe, 'adts', fi, fa, str(ch), str(kbps)], capture_output=True, text=True)
        f = subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', fa, '-f', 's16le', '-ac', str(ch), fo], capture_output=True, text=True)
        ok = e.returncode == 0 and f.returncode == 0 and not f.stderr.strip()
        info = e.stdout.strip() + ' ' + e.stderr.strip()[:200] + ' ' + f.stderr.strip()[:200]
        if ok:
            a = lee(fi, ch); b = lee(fo, ch)
            ok = len(b[0]) >= len(a[0]) + 1024                      # todo, mas la trama de arranque
            kb = float(info.split('tramas')[1].split(',')[1].split()[0]) if 'kbps' in info else 0
            ok = ok and kb <= kbps * 1.03
            if minsnr is not None:
                vals = [snr(a[c], b[c], 1024) for c in range(ch)]
                info += ' | SNR ' + ', '.join('%.1f dB' % v for v in vals) + ' (minimo %d)' % minsnr
                ok = ok and min(vals) >= minsnr
            elif nom == 'silencio':
                pico = max(abs(x) for c in b for x in c); info += ' | pico %d' % pico; ok = ok and pico <= 2
        fallos += not ok
        print(('  ok   ' if ok else '  FALLO'), '%-14s %d canal(es) %d kbps: %s' % (nom, ch, kbps, info.strip()))
    # MP4 con video y audio
    fi = os.path.join(d, 'acorde.raw'); fm = os.path.join(d, 'av.mp4'); fo = os.path.join(d, 'av.dec')
    e = subprocess.run([exe, 'mp4', fi, fm, '160', '3'], capture_output=True, text=True)
    pr = subprocess.run(['ffprobe', '-v', 'error', '-show_entries', 'stream=codec_name,channels,sample_rate,duration,nb_frames', '-of', 'compact', fm], capture_output=True, text=True)
    f = subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', fm, '-map', '0:a', '-f', 's16le', '-ac', '2', fo], capture_output=True, text=True)
    ok = e.returncode == 0 and 'codec_name=h264' in pr.stdout and 'codec_name=aac' in pr.stdout and 'channels=2' in pr.stdout and not pr.stderr.strip() and not f.stderr.strip()
    info = pr.stdout.replace('\n', ' ; ') + e.stderr.strip()[:200] + f.stderr.strip()[:200]
    if ok:
        a = lee(fi, 2); b = lee(fo, 2)
        s0 = snr(a[0], b[0], 0)                                     # con la lista de edicion, sin retraso
        info += ' | %d muestras (esperaba ~%d), SNR sin retraso %.1f dB' % (len(b[0]), len(a[0]), s0)
        ok = abs(len(b[0]) - len(a[0])) <= 1024 + 64 and s0 >= 25
    fallos += not ok
    print(('  ok   ' if ok else '  FALLO'), 'MP4 H.264 + AAC:', info)
    shutil.rmtree(d, ignore_errors=True)
    print('test_aac_625: %s' % ('bien' if not fallos else '%d FALLOS' % fallos))
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
