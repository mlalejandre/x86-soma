#!/usr/bin/env python3
"""SOMA_624_MONTAJE_APP: la ventana de Montaje en QEMU.
Mete en BIGFS (/montaje) dos videos y una foto, arranca, prepara un montaje con las ordenes (3 clips, transiciones, un titulo) y
abre la ventana (`montaje ventana`). Captura la pantalla y comprueba: que la ventana esta (la barra, la biblioteca con miniaturas,
el visor con la imagen del montaje y la linea de tiempo con tres bloques), que el teclado llega a la aplicacion (S corta el clip en
el cabezal: pasan a ser 4; Supr lo quita: vuelven a 3; Espacio reproduce y el cabezal avanza) y que Ctrl+E + Intro exporta.
    make ARCH=x86_64 && python3 tests/prueba_montaje_624.py      (deja build/tests/montaje_624_*.png)"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
BIG = [sys.executable, os.path.join(RAIZ, 'tools', 'bigfs.py')]

def ff(*a): subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + list(a), check=True)
def ppm(ruta):
    d = open(ruta, 'rb').read() if os.path.exists(ruta) else b''
    if not d.startswith(b'P6'): return None
    cab = d.split(b'\n', 3); w, h = map(int, cab[1].split()); return w, h, cab[3]
def guarda(c, nombre):
    try:
        from PIL import Image
        Image.frombytes('RGB', (c[0], c[1]), c[2][:c[0] * c[1] * 3]).save(os.path.join(RAIZ, 'build', 'tests', 'montaje_624_%s.png' % nombre))
    except Exception: pass
def colores(c, x0, y0, x1, y1):
    w, h, px = c
    return len(set(px[(y * w + x) * 3:(y * w + x) * 3 + 3] for y in range(y0, y1, 3) for x in range(x0, x1, 3)))
def rosa(c, x0, y0, x1, y1):      # el color de Montaje (F472B6) en la zona
    w, h, px = c; n = 0
    for y in range(y0, y1, 2):
        for x in range(x0, x1, 2):
            r, g, b = px[(y * w + x) * 3:(y * w + x) * 3 + 3]
            if r > 200 and 90 < g < 140 and b > 150: n += 1
    return n

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    pruebas = []
    with tempfile.TemporaryDirectory() as d:
        A, B, F, hdd, raw, mon = (os.path.join(d, n) for n in ('playa.mp4', 'barras.mp4', 'atardecer.jpg', 'hdd.img', 'serie.txt', 'mon.sock'))
        ff('-f', 'lavfi', '-i', 'testsrc2=size=1280x720:rate=25', '-t', '5', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-b:v', '2M', '-an', A)
        ff('-f', 'lavfi', '-i', 'smptehdbars=size=1280x720:rate=30', '-t', '4', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-b:v', '1M', '-an', B)
        ff('-f', 'lavfi', '-i', 'gradients=size=1600x1000:c0=0x1d4ed8:c1=0xf59e0b:nb_colors=2:seed=7', '-frames:v', '1', '-q:v', '3', F)
        open(hdd, 'wb').truncate(512 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'mkdir', '/montaje'], check=True, stdout=subprocess.DEVNULL)
        for f in (A, B, F):
            subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'put', f, '/montaje/' + os.path.basename(f)], check=True, stdout=subprocess.DEVNULL)
        ords = ['@9000', 'montaje nuevo Vacaciones', 'montaje anade /montaje/playa.mp4', 'montaje anade /montaje/barras.mp4', 'montaje anade /montaje/atardecer.jpg',
                'montaje transicion 2 fundido 800', 'montaje transicion 3 negro 600', 'montaje titulo 1 Verano en SOMA', 'montaje ventana', '@2000', 'montaje lista']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-vga', 'none', '-device', 'VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def monitor(orden, espera=0.6):
            try:
                s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2)
                s.send((orden + '\n').encode()); time.sleep(espera); s.close()
            except OSError: pass
        def captura(nombre):
            p = os.path.join(d, nombre + '.ppm'); monitor('screendump ' + p, 2.5); c = ppm(p)
            if c: guarda(c, nombre)
            return c
        def espera_texto(t, plazo):
            for _ in range(plazo):
                time.sleep(1)
                if t in leer(): return True
            return False
        abierta = espera_texto('montaje: ventana abierta', 400)
        espera_texto('[CMD] montaje lista', 60)
        time.sleep(14)                                # miniaturas y la primera vista previa (QEMU sin KVM)
        c1 = captura('ventana')
        # S en el cabezal (0: dentro del clip 1, pero a menos de 0,2 s: primero adelantar 2 s con Mayus+derecha)
        for _ in range(2): monitor('sendkey shift-right', 0.8)
        monitor('sendkey s', 1.5)
        c2 = captura('cortado')
        monitor('sendkey delete', 1.5)
        c3 = captura('quitado')
        monitor('sendkey spc', 5)
        c4 = captura('reproduciendo')
        time.sleep(6)                                 # que acabe de reproducir (Ctrl+E con la ventana ocupada podria llegar sin Ctrl)
        monitor('sendkey ctrl-e', 1.5)
        c5 = captura('exportar')
        monitor('sendkey ret', 1)
        fin = espera_texto('[MONTAJE] exportacion', 600)
        time.sleep(3)
        c6 = captura('exportado')
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        sal = leer()
    pruebas.append(('la orden abre la ventana', abierta))
    pruebas.append(('captura de la ventana (%s)' % (str(c1[:2]) if c1 else '-'), bool(c1)))
    if c1:
        w, h, _ = c1
        pruebas.append(('el color de Montaje en la barra (%d pixeles)' % rosa(c1, 0, 0, w, h // 5), rosa(c1, 0, 0, w, h // 5) > 30))
        pruebas.append(('la biblioteca tiene miniaturas (%d colores a la izquierda)' % colores(c1, 0, h // 6, w * 3 // 10, h * 3 // 5), colores(c1, 0, h // 6, w * 3 // 10, h * 3 // 5) > 300))
        pruebas.append(('el visor muestra el montaje (%d colores)' % colores(c1, w * 4 // 10, h // 6, w * 9 // 10, h // 2), colores(c1, w * 4 // 10, h // 6, w * 9 // 10, h // 2) > 500))
        pruebas.append(('la linea de tiempo tiene imagenes (%d colores abajo)' % colores(c1, w // 10, h * 3 // 4, w * 9 // 10, h * 19 // 20), colores(c1, w // 10, h * 3 // 4, w * 9 // 10, h * 19 // 20) > 200))
    m = re.findall(r'Montaje "Vacaciones": (\d+) clips', sal.split('[CMD] montaje lista')[-1])
    pruebas.append(('la orden ve el proyecto de la ventana (%s clips)' % (m[0] if m else '-'), bool(m) and m[0] == '3'))
    pruebas.append(('S y Supr cambian la imagen', bool(c2 and c3) and c2[2] != c1[2] and c3[2] != c2[2]))
    pruebas.append(('Espacio reproduce (la imagen cambia)', bool(c4 and c3) and c4[2] != c3[2]))
    em = re.search(r'\[MONTAJE\] exportacion (\S+)[^\n]*\((\d+) fotogramas', sal)
    pruebas.append(('Ctrl+E e Intro exportan (%s)' % (em.group(0) if em else '-'), bool(em) and em.group(1) == 'terminada:'))
    if em:
        # S corta playa en 2 s y Supr quita el segundo trozo: 2 s + barras 4 s (fundido 0,8) + foto 4 s = 9,2 s a 30 fps = 276
        pruebas.append(('la duracion exportada es la del montaje editado (%s fotogramas, esperaba 276)' % em.group(2), em.group(2) == '276'))
        pruebas.append(('al terminar, la ventana ofrece ver el video', bool(c6) and rosa(c6, 0, 0, c6[0], c6[1]) > rosa(c5, 0, 0, c5[0], c5[1]) // 2))
    mal = 0
    for t, ok in pruebas:
        print(('  bien  ' if ok else '  MAL   ') + t); mal += not ok
    if mal: print(sal[-3000:])
    print('[montaje 624] %d de %d bien' % (len(pruebas) - mal, len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
