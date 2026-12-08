#!/usr/bin/env python3
"""SOMA_627_MONTAJE_FILTROS: filtros y velocidad de Montaje en QEMU.
Dos videos de colores con tono de 440 Hz: el primero con el filtro B/N, el segundo a 2x con el filtro calido y una vineta. Exporta
y comprueba con ffmpeg: el primero sale en grises; el segundo dura la mitad (4 s -> 2 s), su tono suena a 880 Hz, es mas rojo que el
original y las esquinas mas oscuras que el centro. Abre la ventana y el dialogo de Ajustes (tecla A) para la captura.
    make ARCH=x86_64 && python3 tests/prueba_montaje_627.py      (deja build/tests/montaje_627_*.png)"""
import math, os, re, socket, struct, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
BIG = [sys.executable, os.path.join(RAIZ, 'tools', 'bigfs.py')]
def ff(*a): subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + list(a), check=True)
def goertzel(sm, fr, rate=48000):
    w = 2 * math.pi * fr / rate; c = 2 * math.cos(w); s1 = s2 = 0.0
    for v in sm: s0 = v + c * s1 - s2; s2 = s1; s1 = s0
    return math.sqrt(max(s1 * s1 + s2 * s2 - c * s1 * s2, 0)) / max(len(sm), 1) * 2
def fotograma(f, t, d):
    o = os.path.join(d, 'f%.2f.ppm' % t)
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', str(t), '-i', f, '-frames:v', '1', o], capture_output=True)
    from PIL import Image
    return Image.open(o).convert('RGB')

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    pr = []
    with tempfile.TemporaryDirectory() as d:
        A, B, hdd, raw, mon = (os.path.join(d, n) for n in ('colores.mp4', 'gris.mp4', 'hdd.img', 'serie.txt', 'mon.sock'))
        ff('-f', 'lavfi', '-i', 'smptebars=size=640x360:rate=25', '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=48000', '-t', '3', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-shortest', A)
        ff('-f', 'lavfi', '-i', 'color=c=0x808080:size=640x360:rate=25', '-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=48000', '-t', '4', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-shortest', B)
        open(hdd, 'wb').truncate(512 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'mkdir', '/montaje'], check=True, stdout=subprocess.DEVNULL)
        for f in (A, B): subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'put', f, '/montaje/' + os.path.basename(f)], check=True, stdout=subprocess.DEVNULL)
        ords = ['@9000', 'montaje nuevo Filtros', 'montaje anade /montaje/colores.mp4', 'montaje anade /montaje/gris.mp4',
                'montaje filtro 1 bn', 'montaje filtro 2 calido', 'montaje color 2 vineta 100', 'montaje velocidad 2 200', 'montaje lista', '@6000',
                'montaje exporta', 'montaje ventana']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-vga', 'none', '-device', 'VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def monitor(o, e=0.6):
            try: s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2); s.send((o + '\n').encode()); time.sleep(e); s.close()
            except OSError: pass
        for _ in range(900):
            time.sleep(1)
            if '[MONTAJE] exportacion' in leer(): break
        time.sleep(3)
        monitor('sendkey esc', 1); monitor('sendkey end', 2); monitor('sendkey a', 3)
        pp = os.path.join(d, 'aj.ppm'); monitor('screendump ' + pp, 2.5)
        try:
            from PIL import Image; Image.open(pp).save(os.path.join(RAIZ, 'build', 'tests', 'montaje_627_ajustes.png'))
        except Exception: pass
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        s = leer()
        m = re.search(r'\[MONTAJE\] exportacion terminada: (\S+(?: \S+)*?\.mp4)', s)
        sal = os.path.join(d, 'out.mp4')
        if m: subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', m.group(1), sal], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        pr.append(('exporta (%s)' % (m.group(0) if m else s[-300:]), bool(m) and os.path.exists(sal)))
        lista = s.split('[CMD] montaje lista')[-1]
        pr.append(('la lista dice el filtro y la velocidad', 'filtro bn' in lista and 'filtro calido con ajustes' in lista and 'velocidad 200 %' in lista))
        if os.path.exists(sal):
            p = subprocess.run(['ffprobe', '-v', 'error', '-show_entries', 'format=duration', '-of', 'csv=p=0', sal], capture_output=True, text=True)
            dur = float(p.stdout.strip() or 0)
            pr.append(('dura 3 s + 4 s a 2x = 5 s (%.2f)' % dur, abs(dur - 5.0) < 0.15))
            a = fotograma(sal, 1.5, d); px = [a.getpixel((x, 180)) for x in range(20, 620, 40)]
            dif = max(max(c) - min(c) for c in px)
            pr.append(('el clip 1 sale en grises (diferencia entre canales %d)' % dif, dif <= 12))
            o = fotograma(A, 1.5, d).getpixel((250, 100))
            pr.append(('(el original tiene color: %s)' % (o,), max(o) - min(o) > 80))
            b = fotograma(sal, 4.0, d); cen = b.getpixel((320, 180)); esq = b.getpixel((8, 8))
            pr.append(('el clip 2 sale calido (centro %s, el original es gris 128)' % (cen,), cen[0] > cen[2] + 25))
            pr.append(('y con vineta (esquina %s mas oscura que el centro)' % (esq,), sum(esq) < sum(cen) * 0.6))
            au = subprocess.run(['ffmpeg', '-v', 'error', '-i', sal, '-map', '0:a', '-f', 's16le', '-ac', '1', '-ar', '48000', '-'], capture_output=True).stdout
            x = struct.unpack('<%dh' % (len(au) // 2), au) if au else ()
            if x:
                t1 = x[int(0.5 * 48000):int(2.5 * 48000)]; t2 = x[int(3.3 * 48000):int(4.7 * 48000)]
                g1, g2, g3 = goertzel(t1, 440), goertzel(t2, 880), goertzel(t2, 440)
                print('  clip 1: 440 Hz %.0f; clip 2: 880 Hz %.0f, 440 Hz %.0f' % (g1, g2, g3))
                pr.append(('el clip 1 suena a 440 Hz y el 2, a doble velocidad, a 880 Hz', g1 > 1500 and g2 > 1500 and g3 < g2 / 10))
    mal = 0
    for t, ok in pr: print(('  bien  ' if ok else '  MAL   ') + t); mal += not ok
    print('[montaje 627] %d de %d bien' % (len(pr) - mal, len(pr)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
