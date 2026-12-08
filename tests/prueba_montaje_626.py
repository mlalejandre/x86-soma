#!/usr/bin/env python3
"""SOMA_626_MONTAJE_SONIDO: el sonido de Montaje en QEMU (con tarjeta HDA que graba lo que suena en un WAV).
Mete en BIGFS (/montaje) dos videos con tonos (440 Hz y 880 Hz, AAC), uno sin sonido y una musica MP3 (220 Hz). Monta
A (0-5 s) + B con fundido (4-8 s) + C sin sonido (8-11 s), con la musica en bucle desde el principio, exporta y comprueba con
ffmpeg: hay pista AAC estereo a 48 kHz, el tono de A al principio, el de B despues, la musica baja bajo los clips con sonido y sube
sobre el video sin sonido, y el sonido dura lo que la imagen. Luego abre la ventana (forma de onda y pista de musica en la captura)
y reproduce con Espacio: lo que sale por la tarjeta lleva el tono de A.
    make ARCH=x86_64 && python3 tests/prueba_montaje_626.py      (deja build/tests/montaje_626_*.png)"""
import math, os, re, socket, struct, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
BIG = [sys.executable, os.path.join(RAIZ, 'tools', 'bigfs.py')]

def ff(*a): subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + list(a), check=True)
def goertzel(sm, fr, rate=48000):
    w = 2 * math.pi * fr / rate; c = 2 * math.cos(w); s1 = s2 = 0.0
    for v in sm: s0 = v + c * s1 - s2; s2 = s1; s1 = s0
    return math.sqrt(max(s1 * s1 + s2 * s2 - c * s1 * s2, 0)) / max(len(sm), 1) * 2
def tramo(x, a, b, rate=48000): return x[int(a * rate):int(b * rate)]

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    pr = []
    with tempfile.TemporaryDirectory() as d:
        A, B, C, M, hdd, raw, mon, wav = (os.path.join(d, n) for n in ('a440.mp4', 'b880.mp4', 'mudo.mp4', 'musica.mp3', 'hdd.img', 'serie.txt', 'mon.sock', 'sale.wav'))
        ff('-f', 'lavfi', '-i', 'testsrc2=size=640x360:rate=25', '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=48000', '-t', '5', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-b:a', '128k', '-ac', '2', '-shortest', A)
        ff('-f', 'lavfi', '-i', 'smptehdbars=size=640x360:rate=30', '-f', 'lavfi', '-i', 'sine=frequency=880:sample_rate=44100', '-t', '4', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-b:a', '96k', '-ac', '1', '-shortest', B)
        ff('-f', 'lavfi', '-i', 'testsrc=size=640x360:rate=25', '-t', '3', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-an', C)
        ff('-f', 'lavfi', '-i', 'sine=frequency=220:sample_rate=44100', '-t', '6', '-c:a', 'libmp3lame', '-b:a', '128k', '-ac', '2', M)
        open(hdd, 'wb').truncate(512 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'mkdir', '/montaje'], check=True, stdout=subprocess.DEVNULL)
        for f in (A, B, C, M): subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'put', f, '/montaje/' + os.path.basename(f)], check=True, stdout=subprocess.DEVNULL)
        ords = ['@9000', 'montaje nuevo Sonido', 'montaje anade /montaje/a440.mp4', 'montaje anade /montaje/b880.mp4', 'montaje anade /montaje/mudo.mp4',
                'montaje transicion 2 fundido 1000', 'montaje musica anade 0 /montaje/musica.mp3', 'montaje musica bucle 1', 'montaje musica fundidos 1 1500 400', '@8000',
                'montaje sonido', 'montaje lista', 'montaje exporta', 'echo EXPORTANDO', 'montaje ventana']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-vga', 'none', '-device', 'VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16',
                              '-audiodev', f'wav,id=a0,path={wav}', '-device', 'intel-hda', '-device', 'hda-duplex,audiodev=a0',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def monitor(o, e=0.6):
            try: s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2); s.send((o + '\n').encode()); time.sleep(e); s.close()
            except OSError: pass
        def espera(t, n):
            for _ in range(n):
                time.sleep(1)
                if t in leer(): return True
            return False
        fin = espera('[MONTAJE] exportacion', 900)
        time.sleep(4)
        def captura(nombre):
            pp = os.path.join(d, nombre + '.ppm'); monitor('screendump ' + pp, 2.5)
            try:
                from PIL import Image
                Image.open(pp).save(os.path.join(RAIZ, 'build', 'tests', 'montaje_626_%s.png' % nombre)); return True
            except Exception: return False
        monitor('sendkey esc', 1.0)                                  # cierra el dialogo de "Listo"
        captura('ventana')
        w0 = os.path.getsize(wav) if os.path.exists(wav) else 0
        monitor('sendkey spc', 6.0)
        captura('reproduciendo')
        monitor('sendkey spc', 1.0)
        monitor('sendkey v', 2.0)
        captura('dialogo_sonido')
        monitor('sendkey esc', 1.0)
        time.sleep(1)
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        s = leer()
        if os.path.exists(wav):                                      # lo que salio por la tarjeta al reproducir
            dw = open(wav, 'rb').read(); hz = struct.unpack('<I', dw[24:28])[0] if len(dw) > 44 else 48000   # QEMU graba a su frecuencia (44,1 kHz)
            dw = dw[max(44, w0):]
            n = len(dw) // 4; xs = struct.unpack('<%dh' % (n * 2), dw[:n * 4])[0::2] if n else ()
            g440 = g880 = g220 = 0.0
            for i in range(0, max(len(xs) - 24000, 0), 12000):         # la mejor media ventana de 0,5 s
                seg = xs[i:i + 24000]; a4, a8, a2 = goertzel(seg, 440, hz), goertzel(seg, 880, hz), goertzel(seg, 220, hz)
                if a4 > g440: g440, g880, g220 = a4, a8, a2
            try: import shutil; shutil.copy(wav, os.path.join(RAIZ, 'build', 'tests', 'montaje_626_tarjeta.wav'))
            except Exception: pass
            print('  tarjeta: %d muestras, 440 Hz %.0f, 880 Hz %.0f, 220 Hz %.0f' % (len(xs), g440, g880, g220))
            pr.append(('la vista previa suena: el tono de A sale por la tarjeta', g440 > 1000 and g440 > 10 * g880))
        sal = os.path.join(d, 'out.mp4')
        m = re.search(r'\[MONTAJE\] exportacion terminada: (\S+(?: \S+)*?\.mp4)', s)
        if m: subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', m.group(1), sal], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        pr.append(('exporta (%s)' % (m.group(0) if m else s[-400:]), bool(m) and os.path.exists(sal)))
        pr.append(('dice con sonido', bool(re.search(r'fotogramas con sonido', s))))
        pr.append(('el video sin sonido se reconoce', 'mudo.mp4  (sin sonido)' in s or '(sin sonido)' in s.split('[CMD] montaje lista')[-1]))
        if os.path.exists(sal):
            p = subprocess.run(['ffprobe', '-v', 'error', '-show_entries', 'stream=codec_name,channels,sample_rate,duration', '-of', 'compact', sal], capture_output=True, text=True)
            print(p.stdout.strip())
            vd = re.search(r'codec_name=h264\|[^\n]*duration=([0-9.]+)', p.stdout); ad = re.search(r'codec_name=aac\|[^\n]*duration=([0-9.]+)', p.stdout)
            pr.append(('pista AAC estereo a 48 kHz', 'codec_name=aac' in p.stdout and 'channels=2' in p.stdout and 'sample_rate=48000' in p.stdout and not p.stderr.strip()))
            pr.append(('el sonido dura lo que la imagen (%s / %s s)' % (ad and ad.group(1), vd and vd.group(1)), bool(ad and vd) and abs(float(ad.group(1)) - float(vd.group(1))) < 0.1))
            au = subprocess.run(['ffmpeg', '-v', 'error', '-i', sal, '-map', '0:a', '-f', 's16le', '-ac', '1', '-ar', '48000', '-'], capture_output=True).stdout
            x = struct.unpack('<%dh' % (len(au) // 2), au) if au else ()
            if x:
                a440 = goertzel(tramo(x, 0.5, 3.5), 440); a880 = goertzel(tramo(x, 0.5, 3.5), 880)
                b880 = goertzel(tramo(x, 5.0, 7.5), 880); b440 = goertzel(tramo(x, 5.0, 7.5), 440)
                m_bajo = goertzel(tramo(x, 1.0, 3.5), 220); m_alto = goertzel(tramo(x, 8.6, 10.2), 220)
                print('  440 en A %.0f, 880 en A %.0f, 880 en B %.0f, 440 en B %.0f, musica bajo clips %.0f, sobre el mudo %.0f' % (a440, a880, b880, b440, m_bajo, m_alto))
                pr.append(('el tono de A al principio', a440 > 2000 and a440 > 20 * a880))   # A es estereo hecho de mono por ffmpeg: -3 dB
                pr.append(('el tono de B despues', b880 > 3000 and b880 > 20 * b440))
                pr.append(('la musica suena (en bucle) al 80 %% sobre el video sin sonido (%.0f, esperaba ~2300)' % m_alto, 2000 < m_alto < 2600))
                pr.append(('y baja bajo los clips con sonido (%.2f, esperaba ~2,9)' % (m_alto / max(m_bajo, 1)), 2.3 < m_alto / max(m_bajo, 1) < 3.5))
    mal = 0
    for t, ok in pr: print(('  bien  ' if ok else '  MAL   ') + t); mal += not ok
    print('[montaje 626] %d de %d bien' % (len(pr) - mal, len(pr)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
