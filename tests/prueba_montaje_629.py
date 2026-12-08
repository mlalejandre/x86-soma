#!/usr/bin/env python3
"""SOMA_629_MONTAJE_IA: "SOMA, haz un montaje dinamico con los videos de ayer de 15 segundos con musica" en QEMU, por el agente.
En /montaje del almacen: un video de ayer casi todo negro con 2,5 s buenos en medio (de 4 a 6,5 s), otro de ayer bueno entero, uno
de HOY (no debe entrar), una foto de ayer y una musica con un golpe cada medio segundo (120 ppm). Comprueba: el agente lo entiende
y contesta con lo hecho (y el pulso), el proyecto guardado tiene trozos solo de lo de ayer, del primer video coge lo bueno, los
trozos duran golpes enteros (multiplos de 500 ms), lleva la musica y transiciones de estilo dinamico; y la ventana lo ensena.
    make ARCH=x86_64 && python3 tests/prueba_montaje_629.py      (deja build/tests/montaje_629_*.png)"""
import datetime, os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
BIG = [sys.executable, os.path.join(RAIZ, 'tools', 'bigfs.py')]
def ff(*a): subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + list(a), check=True)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    try:
        from zoneinfo import ZoneInfo; hoy = datetime.datetime.now(ZoneInfo('Europe/Madrid')).date()
    except Exception: hoy = datetime.date.today()
    ayer = hoy - datetime.timedelta(days=1)
    mt = lambda d: int(d.strftime('%Y%m%d') + '120000')
    pr = []
    with tempfile.TemporaryDirectory() as d:
        A, B, C, F, M, hdd, raw, mon = (os.path.join(d, n) for n in ('playa.mp4', 'paseo.mp4', 'hoy.mp4', 'foto.jpg', 'ritmo.mp3', 'hdd.img', 'serie.txt', 'mon.sock'))
        ff('-f', 'lavfi', '-i', 'testsrc2=size=640x360:rate=25:duration=10', '-vf', "drawbox=w=iw:h=ih:color=black:t=fill:enable='not(between(t,4,6.5))'",
           '-c:v', 'libx264', '-pix_fmt', 'yuv420p', A)
        ff('-f', 'lavfi', '-i', 'testsrc=size=640x360:rate=25:duration=5', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', B)
        ff('-f', 'lavfi', '-i', 'smptebars=size=640x360:rate=25:duration=5', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', C)
        ff('-f', 'lavfi', '-i', 'mandelbrot=size=800x600', '-frames:v', '1', F)
        ff('-f', 'lavfi', '-i', "aevalsrc='0.8*sin(2*PI*70*t)*exp(-25*mod(t,0.5))|0.8*sin(2*PI*70*t)*exp(-25*mod(t,0.5))':s=48000:d=24", '-c:a', 'libmp3lame', '-b:a', '128k', M)
        open(hdd, 'wb').truncate(512 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'mkdir', '/montaje'], check=True, stdout=subprocess.DEVNULL)
        for f, dia in ((A, ayer), (B, ayer), (C, hoy), (F, ayer), (M, ayer)):
            subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'put', f, '/montaje/' + os.path.basename(f), '--mtime', str(mt(dia))], check=True, stdout=subprocess.DEVNULL)
        ords = ['@9000', 'soma haz un montaje dinámico con los vídeos de ayer de 15 segundos con música', 'echo FIN_AGENTE', 'montaje lista', 'montaje ventana']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-vga', 'none', '-device', 'VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def monitor(o, e=0.6):
            try: s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2); s.send((o + '\n').encode()); time.sleep(e); s.close()
            except OSError: pass
        for _ in range(1500):                                      # el agente trabaja en su hilo: hasta que diga lo que ha hecho
            time.sleep(1)
            if re.search(r'\[MONTAJE\] automatico: .*\n', leer()) or '[MONTAJE] automatico' in leer() and 'No he' in leer(): break
        time.sleep(10)
        pp = os.path.join(d, 'v.ppm'); monitor('screendump ' + pp, 2.5)
        try:
            from PIL import Image; Image.open(pp).save(os.path.join(RAIZ, 'build', 'tests', 'montaje_629_ventana.png'))
        except Exception: pass
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        s = leer()
        res = re.search(r'\[MONTAJE\] automatico: (.*)', s)
        print('  agente:', res.group(1) if res else s[-1500:])
        pr.append(('el agente lo entiende y lo hace', bool(res) and res.group(1).startswith('He montado')))
        pr.append(('y oye el pulso de la musica (120 ppm)', bool(res) and bool(re.search(r'\((11[89]|12[01]) ppm\)', res.group(1)))))
        sal = os.path.join(d, 'p.montaje')
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', '/montaje/Montaje de ayer.montaje', sal], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        txt = open(sal).read() if os.path.exists(sal) else ''
        print(txt)
        clips = re.findall(r'^clip (v|f) (\d+) (\d+) \d+ (\w+) \d+ \d+ (\S+)', txt, re.M)
        pr.append(('el proyecto tiene trozos (%d)' % len(clips), len(clips) >= 3))
        pr.append(('solo de lo de ayer (nada del video de hoy)', clips and all(not c[4].endswith('hoy.mp4') for c in clips)))
        pr.append(('estan el video malo (por su parte buena), el bueno y la foto', {os.path.basename(c[4]) for c in clips} >= {'playa.mp4', 'paseo.mp4', 'foto.jpg'}))
        playa = [(int(c[1]), int(c[2])) for c in clips if c[4].endswith('playa.mp4')]
        pr.append(('de playa.mp4 coge lo bueno (4-6,5 s): %s' % playa, playa and all(a >= 3700 and b <= 6800 for a, b in playa)))
        durs = [int(c[2]) - int(c[1]) if c[0] == 'v' else int(c[2]) for c in clips]
        pr.append(('los trozos duran golpes enteros: %s' % durs, durs and all(x % 500 == 0 or x < 1000 for x in durs)))
        pr.append(('con la musica', 'musica ' in txt and 'ritmo.mp3' in txt))
        pr.append(('transiciones de estilo dinamico (cortes y deslizar)', clips and all(c[3] in ('corte', 'desliza') for c in clips)))
        pr.append(('titulo "Ayer"', 'titulo centro Ayer' in txt))
    mal = 0
    for t, ok in pr: print(('  bien  ' if ok else '  MAL   ') + t); mal += not ok
    print('[montaje 629] %d de %d bien' % (len(pr) - mal, len(pr)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
