#!/usr/bin/env python3
"""SOMA_631_MONTAJE_RING3: exportar con el codificador en ring 3 (vplay, modo codificar), en QEMU.
Un montaje a 1080p (el tamano mas grande: el trabajo apenas cabe en el bufer compartido) con dos videos con sonido. Se exporta, se
cancela a medias (el proceso vpcodifica tiene que desaparecer y el archivo a medias borrarse), se vuelve a exportar entero y se
comprueba con ffprobe/ffmpeg: 1920x1080 H.264 + AAC estereo a 48 kHz, misma duracion, se decodifica sin errores, la imagen se
parece al original (PSNR) y suena el tono de cada clip. El registro dice cuanto ha codificado ring 3.
    make ARCH=x86_64 && python3 tests/prueba_montaje_631.py"""
import os, re, socket, subprocess, sys, tempfile, time
import numpy as np
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
BIG = [sys.executable, os.path.join(RAIZ, 'tools', 'bigfs.py')]
def ff(*a): subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + list(a), check=True)
def banda(x, hz, f0, ancho=30):
    X = np.abs(np.fft.rfft(x * np.hanning(len(x)))); fr = np.fft.rfftfreq(len(x), 1 / hz)
    return float(np.sqrt(np.sum(X[(fr > f0 - ancho) & (fr < f0 + ancho)] ** 2))) / len(x)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    pr = []
    with tempfile.TemporaryDirectory() as d:
        A, B, hdd, raw, mon = (os.path.join(d, n) for n in ('uno.mp4', 'dos.mp4', 'hdd.img', 'serie.txt', 'mon.sock'))
        ff('-f', 'lavfi', '-i', 'testsrc2=size=1280x720:rate=30:duration=4', '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=48000:duration=4',
           '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-shortest', A)
        ff('-f', 'lavfi', '-i', 'smptehdbars=size=1280x720:rate=30:duration=3', '-f', 'lavfi', '-i', 'sine=frequency=880:sample_rate=48000:duration=3',
           '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-shortest', B)
        open(hdd, 'wb').truncate(512 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'mkdir', '/montaje'], check=True, stdout=subprocess.DEVNULL)
        for f in (A, B): subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'put', f, '/montaje/' + os.path.basename(f)], check=True, stdout=subprocess.DEVNULL)
        ords = ['@9000', 'montaje nuevo Grande', 'montaje anade /montaje/uno.mp4', 'montaje anade /montaje/dos.mp4', 'montaje formato horizontal 1080',
                '@6000', 'montaje exporta /montaje/medias.mp4', '@12000', 'montaje cancela', '@5000', 'echo PS_TRAS_CANCELAR', 'ps', 'echo FIN_PS',
                'montaje exporta /montaje/entera.mp4']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-vga', 'none', '-device', 'VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        for _ in range(1500):
            time.sleep(1)
            if 'exportacion terminada' in leer() or 'exportacion fallida' in leer(): break
        time.sleep(2)
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        s = leer()
        open(os.path.join(RAIZ, 'build', 'tests', 'montaje_631_serie.txt'), 'w').write(s)
        # SOMA_872_VIDEO_NUCLEO: se cancela a los 12 s (eran 25): desde el 870 la exportacion entera ya tarda unos 27 s con 2 nucleos y 20 con 4
        pr.append(('cancelar a medias', '[MONTAJE] exportacion cancelada' in s))
        ps = s.split('PS_TRAS_CANCELAR')[-1].split('FIN_PS')[0] if 'FIN_PS' in s else ''
        pr.append(('tras cancelar no queda el proceso codificador', bool(ps) and 'vpcodifica' not in ps))
        med = os.path.join(d, 'medias.mp4')
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', '/montaje/medias.mp4', med], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        pr.append(('y el archivo a medias se borra', not os.path.exists(med)))
        r3 = re.search(r'\[MONTAJE\] ring 3: codificando (\d+) ms, esperando (\d+) ms; el n(?:u|\u00fa)cleo espera (\d+) ms', s)
        m = re.search(r'\[MONTAJE\] exportacion terminada: (\S+) \((\d+) fotogramas con sonido en (\d+) ms\)', s)
        print('  ', r3.group(0) if r3 else '-', '|', m.group(0) if m else s[-600:])
        pr.append(('codifica ring 3 (lo dice el registro)', bool(r3) and int(r3.group(1)) > 0))
        sal = os.path.join(d, 'entera.mp4')
        if m: subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', m.group(1), sal], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        pr.append(('exporta entera (%s fotogramas, unos 210)' % (m and m.group(2)), bool(m) and os.path.exists(sal) and abs(int(m.group(2)) - 210) <= 3))
        if os.path.exists(sal):
            p = subprocess.run(['ffprobe', '-v', 'error', '-show_entries', 'stream=codec_name,width,height,channels,sample_rate,duration', '-of', 'compact', sal], capture_output=True, text=True)
            print('  ', p.stdout.strip().replace('\n', ' | '))
            pr.append(('1920x1080 H.264', 'codec_name=h264|width=1920|height=1080' in p.stdout))
            pr.append(('AAC estereo 48 kHz', 'codec_name=aac' in p.stdout and 'channels=2' in p.stdout and 'sample_rate=48000' in p.stdout))
            vd = re.search(r'codec_name=h264\|[^\n]*duration=([0-9.]+)', p.stdout); ad = re.search(r'codec_name=aac\|[^\n]*duration=([0-9.]+)', p.stdout)
            pr.append(('misma duracion (%s / %s)' % (vd and vd.group(1), ad and ad.group(1)), bool(vd and ad) and abs(float(vd.group(1)) - 7.0) < 0.1 and abs(float(ad.group(1)) - float(vd.group(1))) < 0.1))
            e = subprocess.run(['ffmpeg', '-v', 'error', '-i', sal, '-f', 'null', '-'], capture_output=True, text=True)
            pr.append(('se decodifica sin errores', not e.stderr.strip()))
            ps_ = subprocess.run(['ffmpeg', '-v', 'info', '-i', sal, '-i', B, '-filter_complex', '[0:v]trim=4.3:6.7,setpts=PTS-STARTPTS[a];[1:v]scale=1920:1080,trim=0.3:2.7,setpts=PTS-STARTPTS[b];[a][b]psnr', '-f', 'null', '-'], capture_output=True, text=True)
            pm = re.search(r'PSNR .*average:([0-9.inf]+)', ps_.stderr)
            pr.append(('la imagen (barras fijas) se parece al original (PSNR %s dB)' % (pm and pm.group(1)), bool(pm) and (pm.group(1) == 'inf' or float(pm.group(1)) > 28)))
            au = subprocess.run(['ffmpeg', '-v', 'error', '-i', sal, '-map', '0:a', '-f', 's16le', '-ac', '1', '-ar', '48000', '-'], capture_output=True).stdout
            x = np.frombuffer(au, dtype='<i2').astype(float)
            a1, a2 = x[48000:3 * 48000], x[5 * 48000:6 * 48000]
            ok = len(a2) > 1000 and banda(a1, 48000, 440) > 5 * banda(a1, 48000, 880) and banda(a2, 48000, 880) > 5 * banda(a2, 48000, 440)
            pr.append(('suena 440 Hz y luego 880 Hz', ok))
    mal = 0
    for t, ok in pr: print(('  bien  ' if ok else '  MAL   ') + t); mal += not ok
    print('[montaje 631] %d de %d bien' % (len(pr) - mal, len(pr)))
    return 1 if mal else 0

if __name__ == '__main__': sys.exit(main())
