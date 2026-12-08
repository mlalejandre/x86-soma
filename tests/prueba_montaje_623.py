#!/usr/bin/env python3
"""SOMA_623_MONTAJE_PROYECTO: un montaje entero en QEMU, con las ordenes, y lo exportado mirado con ffmpeg.
Mete en el almacen BIGFS (tools/bigfs.py, antes de arrancar) dos videos y una foto: a.mp4 (1280x720, 4 s), b.mp4 (640x480, 4:3,
4 s) y f.jpg (1600x1000). Monta: a cortado en dos (el segundo trozo entra deslizando), b entra con un fundido, la foto (3 s,
Ken Burns) entra desde negro; titulo en el primero y en la foto. Guarda el proyecto, lo vuelve a abrir, lo exporta y saca el MP4.
Comprueba con ffprobe/ffmpeg: tamano, numero de fotogramas y duracion; que el clip 1 es el video a en su instante (PSNR), que b
sale con bandas negras a los lados, el negro de la transicion, la foto, el titulo, y que el propio SOMA vuelve a leer el MP4.
    make ARCH=x86_64 && python3 tests/prueba_montaje_623.py"""
import math, os, re, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
BIG = [sys.executable, os.path.join(RAIZ, 'tools', 'bigfs.py')]

def ff(*a): subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + list(a), check=True)
def cuadro(ruta, t, w=1280, h=720, vf=None):
    a = ['ffmpeg', '-loglevel', 'error', '-ss', '%.3f' % t, '-i', ruta, '-frames:v', '1'] + (['-vf', vf] if vf else []) + ['-f', 'rawvideo', '-pix_fmt', 'rgb24', '-']
    d = subprocess.run(a, stdout=subprocess.PIPE, check=True).stdout
    return d if len(d) == w * h * 3 else None
def psnr(a, b, w, x0, y0, x1, y1):
    se = n = 0
    for y in range(y0, y1, 3):
        for x in range(x0, x1, 3):
            i = (y * w + x) * 3
            for c in range(3): se += (a[i + c] - b[i + c]) ** 2; n += 1
    return 10 * math.log10(255 * 255 / max(se / max(n, 1), 1e-9))
def media(a, w, x0, y0, x1, y1):
    s = n = 0
    for y in range(y0, y1, 4):
        for x in range(x0, x1, 4):
            i = (y * w + x) * 3; s += a[i] + a[i + 1] + a[i + 2]; n += 3
    return s / max(n, 1)
def blancos(a, w, x0, y0, x1, y1):
    return sum(1 for y in range(y0, y1, 2) for x in range(x0, x1, 2) if min(a[(y * w + x) * 3:(y * w + x) * 3 + 3]) > 235)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 1
    pruebas = []
    with tempfile.TemporaryDirectory() as d:
        A, B, F, hdd, raw, out = (os.path.join(d, n) for n in ('a.mp4', 'b.mp4', 'f.jpg', 'hdd.img', 'serie.txt', 'salida.mp4'))
        ff('-f', 'lavfi', '-i', 'testsrc2=size=1280x720:rate=25', '-t', '4', '-c:v', 'libx264', '-profile:v', 'high', '-pix_fmt', 'yuv420p', '-b:v', '2M', '-an', A)
        ff('-f', 'lavfi', '-i', 'smptehdbars=size=640x480:rate=30', '-f', 'lavfi', '-i', 'testsrc2=size=320x240:rate=30', '-filter_complex', '[0][1]overlay=160:120', '-t', '4',
           '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-b:v', '1M', '-an', B)
        ff('-f', 'lavfi', '-i', 'gradients=size=1600x1000:c0=0x1d4ed8:c1=0xf59e0b:nb_colors=2:seed=7', '-frames:v', '1', '-q:v', '3', F)
        open(hdd, 'wb').truncate(512 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'mkdir', '/montaje'], check=True, stdout=subprocess.DEVNULL)
        for f, n in ((A, 'a.mp4'), (B, 'b.mp4'), (F, 'f.jpg')):
            subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'put', f, '/montaje/' + n], check=True, stdout=subprocess.DEVNULL)
        ords = ['@8000', 'montaje nuevo Prueba', 'montaje anade /montaje/a.mp4', 'montaje anade /montaje/b.mp4', 'montaje anade /montaje/f.jpg',
                'montaje corta 1 2000', 'montaje transicion 2 desliza 500', 'montaje transicion 3 fundido 800', 'montaje transicion 4 negro 600',
                'montaje titulo 1 Hola SOMA', 'montaje titulo 4 centro Fin', 'montaje recorta 4 0 3000', 'montaje guarda',
                'montaje nuevo Otro', 'montaje abre /montaje/Prueba.montaje', 'montaje exporta /montaje/salida.mp4', '@1000', 'montaje estado']
        ords += ['montaje estado', '@4000'] * 0
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        sal = ''
        for _ in range(1500):
            time.sleep(1); sal = leer()
            if '[MONTAJE] exportacion' in sal: break
        time.sleep(3)
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        sal = leer()
        lst = [b.split('[CMD-FIN]')[0] for b in sal.split('[CMD] montaje abre /montaje/Prueba.montaje')[1:]]
        pruebas.append(('anade dos videos y una foto', 'anadido /montaje/f.jpg' in sal))
        pruebas.append(('guarda el proyecto', 'montaje: guardado /montaje/Prueba.montaje' in sal))
        l = lst[0] if lst else ''
        pruebas.append(('abre el proyecto: 4 clips y 0:09,7 (%s)' % (l.strip().splitlines()[0] if l.strip() else '-'),
                        'Montaje "Prueba": 4 clips, 0:09,7' in l and 'entra: desliza 500 ms' in l and 'entra: fundido 800 ms' in l and 'entra: negro 600 ms' in l
                        and 'titulo: "Hola SOMA"' in l and 'titulo: "Fin"' in l))
        m = re.search(r'\[MONTAJE\] exportacion (\S+)[^\n]*\((\d+) fotogramas en (\d+) ms\)', sal)
        pruebas.append(('exporta (%s)' % (m.group(0) if m else '-'), bool(m) and m.group(1) == 'terminada:'))
        if not m or m.group(1) != 'terminada:':
            print(sal[-3000:])
        else:
            subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', '/montaje/salida.mp4', out], check=True, stdout=subprocess.DEVNULL)
            pr = subprocess.run(['ffprobe', '-v', 'error', '-count_frames', '-select_streams', 'v:0', '-show_entries', 'stream=width,height,nb_read_frames,codec_name:format=duration',
                                 '-of', 'default=nw=1', out], stdout=subprocess.PIPE).stdout.decode()
            info = dict(x.split('=') for x in pr.split())
            pruebas.append(('MP4 H.264 1280x720, 291 fotogramas, 9,7 s (%s)' % info,
                            info.get('codec_name') == 'h264' and info.get('width') == '1280' and info.get('height') == '720' and info.get('nb_read_frames') == '291'
                            and abs(float(info.get('duration', 0)) - 9.7) < 0.1))
            e1 = cuadro(out, 1.0); r1 = cuadro(A, 1.0)
            pruebas.append(('a 1 s se ve el video a en su instante 1 s (PSNR %.1f dB, mitad de arriba)' % psnr(e1, r1, 1280, 0, 0, 1280, 360), psnr(e1, r1, 1280, 0, 0, 1280, 360) > 30))
            tit = blancos(e1, 1280, 380, 560, 900, 690); base = blancos(r1, 1280, 380, 560, 900, 690)
            pruebas.append(('el titulo «Hola SOMA» abajo (%d pixeles blancos; el video solo %d)' % (tit, base), tit > base + 300))
            e5 = cuadro(out, 5.0)       # b, en su 2,3 s: 4:3 en 16:9, bandas de 160 a cada lado
            pruebas.append(('b con bandas negras a los lados (media izq %.1f, centro %.1f, der %.1f)' % (media(e5, 1280, 0, 0, 150, 720), media(e5, 1280, 300, 0, 980, 720), media(e5, 1280, 1130, 0, 1280, 720)),
                            media(e5, 1280, 0, 0, 150, 720) < 6 and media(e5, 1280, 1130, 0, 1280, 720) < 6 and media(e5, 1280, 300, 0, 980, 720) > 40))
            rb = cuadro(B, 2.3, 960, 720, 'scale=960:720')
            emb = bytearray(960 * 720 * 3)
            for y in range(720): emb[y * 2880:(y + 1) * 2880] = e5[(y * 1280 + 160) * 3:(y * 1280 + 1120) * 3]
            pruebas.append(('y el centro es b en su instante 2,3 s (PSNR %.1f dB)' % psnr(bytes(emb), rb, 960, 0, 0, 960, 720), psnr(bytes(emb), rb, 960, 0, 0, 960, 720) > 26))
            en = cuadro(out, 6.7)
            pruebas.append(('en el paso a negro la imagen es negra (media %.1f)' % media(en, 1280, 0, 0, 1280, 720), media(en, 1280, 0, 0, 1280, 720) < 8))
            ef = cuadro(out, 8.3)
            pruebas.append(('la foto llena la imagen y es un degradado (esquinas %.0f / %.0f)' % (media(ef, 1280, 0, 0, 200, 150), media(ef, 1280, 1080, 570, 1280, 720)),
                            media(ef, 1280, 0, 0, 1280, 720) > 40 and abs(media(ef, 1280, 0, 0, 200, 150) - media(ef, 1280, 1080, 570, 1280, 720)) > 20))
            pruebas.append(('el titulo «Fin» en el centro (%d pixeles blancos)' % blancos(ef, 1280, 500, 280, 780, 440), blancos(ef, 1280, 500, 280, 780, 440) > 150))
            ex = cuadro(out, 3.1)
            pruebas.append(('en el fundido se ven los dos (no es negro: media %.1f)' % media(ex, 1280, 0, 0, 1280, 720), media(ex, 1280, 0, 0, 1280, 720) > 30))
            vel = int(m.group(2)) * 1000 / max(int(m.group(3)), 1)
            print('  (exportado a %.1f fotogramas/s en QEMU sin KVM; %d bytes)' % (vel, os.path.getsize(out)))
    mal = 0
    for t, ok in pruebas:
        print(('  bien  ' if ok else '  MAL   ') + t); mal += not ok
    print('[montaje 623] %d de %d bien' % (len(pruebas) - mal, len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
