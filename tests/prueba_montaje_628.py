#!/usr/bin/env python3
"""SOMA_628_MONTAJE_PRO: lo profesional de Montaje en QEMU.
Un montaje vertical (720x1280) con dos videos 16:9: el primero "llenar" (sin bandas), el segundo automatico (con bandas); un
marcador; calidad alta. Deshacer y rehacer por orden (el ultimo cambio se deshace y vuelve). Exporta y comprueba con ffprobe el
tamano 720x1280 y con ffmpeg las bandas. Luego, en la ventana: la vista previa vertical, B pone un marcador, Ctrl+Z lo quita,
? ensena los atajos, y el autoguardado deja el proyecto en el almacen.
    make ARCH=x86_64 && python3 tests/prueba_montaje_628.py      (deja build/tests/montaje_628_*.png)"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
BIG = [sys.executable, os.path.join(RAIZ, 'tools', 'bigfs.py')]
def ff(*a): subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + list(a), check=True)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    pr = []
    with tempfile.TemporaryDirectory() as d:
        A, B, hdd, raw, mon = (os.path.join(d, n) for n in ('naranja.mp4', 'verde.mp4', 'hdd.img', 'serie.txt', 'mon.sock'))
        ff('-f', 'lavfi', '-i', 'color=c=0xFF8000:size=640x360:rate=25', '-t', '3', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', A)
        ff('-f', 'lavfi', '-i', 'color=c=0x20C040:size=640x360:rate=25', '-t', '3', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', B)
        open(hdd, 'wb').truncate(512 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'mkdir', '/montaje'], check=True, stdout=subprocess.DEVNULL)
        for f in (A, B): subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'put', f, '/montaje/' + os.path.basename(f)], check=True, stdout=subprocess.DEVNULL)
        ords = ['@9000', 'montaje nuevo Vertical', 'montaje anade /montaje/naranja.mp4', 'montaje anade /montaje/verde.mp4',
                'montaje formato vertical 720', 'montaje encaje 1 llenar', 'montaje marca 1500', 'montaje calidad alta',
                'montaje transicion 2 fundido 500', 'montaje deshaz', 'echo TRAS_DESHACER', 'montaje rehaz', 'echo TRAS_REHACER', 'montaje lista',
                '@3000', 'montaje exporta', 'montaje ventana']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-vga', 'none', '-device', 'VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def monitor(o, e=0.6):
            try: s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2); s.send((o + '\n').encode()); time.sleep(e); s.close()
            except OSError: pass
        def captura(n):
            pp = os.path.join(d, n + '.ppm'); monitor('screendump ' + pp, 2.5)
            try:
                from PIL import Image; im = Image.open(pp); im.save(os.path.join(RAIZ, 'build', 'tests', 'montaje_628_%s.png' % n)); return im.convert('RGB')
            except Exception: return None
        for _ in range(900):
            time.sleep(1)
            if '[MONTAJE] exportacion' in leer(): break
        time.sleep(3)
        monitor('sendkey esc', 1)
        c1 = captura('ventana')
        monitor('sendkey home', 1.5); monitor('sendkey shift-right', 0.8); monitor('sendkey shift-right', 0.8); monitor('sendkey b', 2); c2 = captura('marcador')
        monitor('sendkey ctrl-z', 2); c3 = captura('deshecho')
        monitor('sendkey shift-slash', 2); captura('atajos')
        monitor('sendkey esc', 1)
        monitor('sendkey b', 1)                                  # un cambio para el autoguardado
        time.sleep(16)
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        s = leer()
        tras_d = s.split('echo TRAS_DESHACER')[0].split('montaje deshaz')[-1]; tras_r = s.split('echo TRAS_REHACER')[0].split('montaje rehaz')[-1]
        pr.append(('deshacer quita el fundido y rehacer lo vuelve a poner', 'entra: fundido' not in tras_d and 'entra: fundido' in tras_r))
        lista = s.split('[CMD] montaje lista')[-1]
        pr.append(('la lista: 720x1280 y el marcador', '720x1280' in lista and 'marcadores: 0:01,5' in lista))
        m = re.search(r'\[MONTAJE\] exportacion terminada: (\S+(?: \S+)*?\.mp4)', s)
        sal = os.path.join(d, 'out.mp4')
        if m: subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', m.group(1), sal], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        pr.append(('exporta (%s)' % (m.group(0) if m else s[-300:]), bool(m) and os.path.exists(sal)))
        if os.path.exists(sal):
            p = subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'stream=width,height', '-of', 'csv=p=0', sal], capture_output=True, text=True)
            pr.append(('sale vertical (%s)' % p.stdout.strip(), p.stdout.strip() == '720,1280'))
            from PIL import Image
            def fr(t):
                o = os.path.join(d, 'f%.1f.ppm' % t); subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', str(t), '-i', sal, '-frames:v', '1', o], capture_output=True)
                return Image.open(o).convert('RGB')
            a = fr(1.0); b = fr(4.5)
            pr.append(('el clip 1 llena (arriba %s, en medio %s)' % (a.getpixel((360, 40)), a.getpixel((360, 640))), a.getpixel((360, 40))[0] > 200 and a.getpixel((360, 640))[0] > 200))
            pr.append(('el clip 2 lleva bandas (arriba %s, en medio %s)' % (b.getpixel((360, 40)), b.getpixel((360, 640))), sum(b.getpixel((360, 40))) < 40 and b.getpixel((360, 640))[1] > 150))
        if c1 and c2 and c3:
            # el marcador es una banderita ambar en la regla: hay mas ambar con el marcador nuevo y vuelve al deshacer
            def ambar(c): return sum(1 for x in range(40, 1640, 1) for y in range(832, 860, 1) if (lambda p: p[0] > 200 and 120 < p[1] < 200 and p[2] < 80)(c.getpixel((x, y))))
            a1, a2, a3 = ambar(c1), ambar(c2), ambar(c3)
            pr.append(('B pone un marcador y Ctrl+Z lo quita (ambar en la regla: %d, %d, %d)' % (a1, a2, a3), a2 >= a1 + 15 and a3 <= a2 - 15))
            # la vista previa es vertical: la zona negra a los lados del visor
            ancho = sum(1 for x in range(470, 1640) if (lambda p: p[0] > 200 and 100 < p[1] < 150 and p[2] < 40)(c1.getpixel((x, 300))))   # el clip 1 (naranja, llena)
            pr.append(('la vista previa es vertical (%d px de ancho en una fila)' % ancho, 200 < ancho < 400))
        pr.append(('autoguardado (%s)' % ('si' if '[MONTAJE] guardado /montaje/Vertical.montaje' in s else 'no'), '[MONTAJE] guardado /montaje/Vertical.montaje' in s))
    mal = 0
    for t, ok in pr: print(('  bien  ' if ok else '  MAL   ') + t); mal += not ok
    print('[montaje 628] %d de %d bien' % (len(pr) - mal, len(pr)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
