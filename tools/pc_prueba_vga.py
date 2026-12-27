#!/usr/bin/env python3
# SOMA_1206_PC_VGA: la VGA de SOMA PC contra la de QEMU: las mismas escenas (tests/asm/pc_vga_1206.asm), y las dos pantallas punto por punto. Hacen
# falta nasm, qemu-system-i386 y Pillow.   python3 tools/pc_prueba_vga.py [CARPETA de capturas] [escena...]
import os, socket, subprocess, sys, tempfile, time
from PIL import Image, ImageChops
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NOMBRES = ['13h: paleta de fabrica', '0Dh: 320x200x16', '0Eh: 640x200x16', '10h: 640x350x16', '12h: 640x480x16', '04h: CGA de 4 colores', '06h: CGA de 640x200', 'Mode X de 320x240', 'Mode X: pagina, division',
           '0Dh: otra pagina', '13h: paleta propia', '12h: paleta y desplazamiento', 'texto de 50 lineas', 'texto de 40 columnas', '', 'texto con letras del programa']
# lo que se dibuja con letras no puede salir igual (la letra es otra): ahi solo se compara lo demas
LETRAS = {0: 24, 1: 32, 2: 32, 3: 42, 4: 48, 5: 32, 6: 32, 11: 480}
TEXTO = (12, 13)
# SOMA_1214_PC_SVGA: `svga` en la linea de ordenes: los modos VESA (tests/asm/pc_svga_1214.asm), en el Pentium
SVGA = ['640x480x8', '800x600x8', '1024x768x8', '1280x1024x8', '800x600x4', '1024x768x4', '320x200x15', '320x200x16', '640x480x15', '640x480x16', '640x480x24', '800x600x16', '1024x768x16', '640x480x32', '640x400x8',
        '640x480x8, linea de 1024 y paleta', '800x600x16, linea de 1024']


def qemu(img, sal, d):
    mon = os.path.join(d, 'm%s' % os.path.basename(sal))
    q = subprocess.Popen(['qemu-system-i386', '-m', '16', '-drive', 'if=floppy,format=raw,file=' + img, '-vga', 'std', '-display', 'none', '-monitor', 'unix:%s,server,nowait' % mon], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(float(os.environ.get('ESPERA', '5')))
    s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2); s.send(('screendump %s\n' % sal).encode()); time.sleep(1); s.close(); q.kill(); q.wait()


def distintos(D, tope):                              # cuantos puntos difieren en mas de tope en algun color
    r, g, b = D.split(); return sum(ImageChops.lighter(ImageChops.lighter(r, g), b).histogram()[tope + 1:])


def svga(cap, cuales):
    mal = 0
    with tempfile.TemporaryDirectory() as d:
        b = os.path.join(d, 'v.bin'); subprocess.check_call(['nasm', '-f', 'bin', '-o', b, os.path.join(RAIZ, 'tests/asm/pc_svga_1214.asm')]); prog = compila(d); base = open(b, 'rb').read()
        for i in cuales or [k for k in range(len(SVGA)) if k not in (4, 5)]:      # los de 16 colores, QEMU 8.2 los ensena en negro: se miran en tests/test_pc_svga_1214.c
            img = os.path.join(d, 'f.img'); open(img, 'wb').write((base[:3] + bytes([i]) + base[4:]).ljust(1474560, b'\0'))
            a, c = os.path.join(d, 'a%d.ppm' % i), os.path.join(d, 'q%d.ppm' % i); subprocess.check_call([prog, img, a, '3']); qemu(img, c, d)
            A, Q = Image.open(a).convert('RGB'), Image.open(c).convert('RGB')
            if cap:
                os.makedirs(cap, exist_ok=True); A.save(os.path.join(cap, 's%02d_soma.png' % i)); Q.save(os.path.join(cap, 's%02d_qemu.png' % i))
            n = -1 if A.size != Q.size else distintos(ImageChops.difference(A, Q), 7 if 'x15' in SVGA[i] or 'x16' in SVGA[i] else 3)     # QEMU no reparte los bits que faltan
            mal += n != 0; print('  %s %-36s %s %s: %s' % ('MAL  ' if n else 'bien ', SVGA[i], A.size, Q.size, 'otro tamano' if n < 0 else '%d puntos distintos' % n))
    print('pc_prueba_vga svga:', 'OK' if not mal else '%d modos distintos' % mal)
    return mal != 0


def compila(d):
    prog = os.path.join(d, 'v'); S = [os.path.join(RAIZ, 'src/apps', x) for x in ('pc_cpu.c', 'pc_fpu.c', 'pc_maq.c', 'pc_bios.c', 'pc_vga.c', 'pc_svga.c', 'pc_cirrus.c', 'pc_cd.c', 'pc_ide.c', 'pc_vudu.c', 'pc_raton.c', 'pc_son.c', 'pc_opl.c')]
    subprocess.check_call([os.environ.get('CC', 'cc'), '-O2', '-fwrapv', '-w', os.path.join(RAIZ, 'tests/pc_vga_1206.c')] + S + ['-o', prog])
    return prog


def main():
    if 'svga' in sys.argv:
        sys.argv.remove('svga'); return svga(next((a for a in sys.argv[1:] if not a.isdigit()), None), [int(a) for a in sys.argv[1:] if a.isdigit()])
    cap = next((a for a in sys.argv[1:] if not a.isdigit()), None); cuales = [int(a) for a in sys.argv[1:] if a.isdigit()] or range(len(NOMBRES)); mal = 0
    with tempfile.TemporaryDirectory() as d:
        b = os.path.join(d, 'v.bin'); subprocess.check_call(['nasm', '-f', 'bin', '-o', b, os.path.join(RAIZ, 'tests/asm/pc_vga_1206.asm')])
        prog = compila(d)
        base = open(b, 'rb').read()
        for i in cuales:
            if not NOMBRES[i]:                                # la 14 es la del raton
                continue
            img = os.path.join(d, 'f.img'); open(img, 'wb').write((base[:3] + bytes([i]) + base[4:]).ljust(1474560, b'\0'))
            a, c = os.path.join(d, 'a%d.ppm' % i), os.path.join(d, 'q%d.ppm' % i); subprocess.check_call([prog, img, a]); qemu(img, c, d)
            A, Q = Image.open(a).convert('RGB'), Image.open(c).convert('RGB')
            if cap:
                os.makedirs(cap, exist_ok=True); A.save(os.path.join(cap, 'e%02d_soma.png' % i)); Q.save(os.path.join(cap, 'e%02d_qemu.png' % i))
            if A.size != Q.size:
                Q2 = Q.resize(A.size, Image.NEAREST)
            else:
                Q2 = Q
            y0 = LETRAS.get(i, 0) * A.size[1] // 480 if i != 11 else 0
            if i in TEXTO:                                    # del texto, el color de fondo: la primera columna de cada letra
                print('  mirar %-32s %s %s' % (NOMBRES[i], A.size, Q.size)); continue
            D = ImageChops.difference(A, Q2).crop((0, y0, A.size[0], A.size[1])); n = distintos(D, 6)
            ok = n <= (A.size[0] * 30 if i == 11 else 0); mal += not ok
            print('  %s %-32s %s %s: %d puntos distintos' % ('bien ' if ok else 'MAL  ', NOMBRES[i], A.size, Q.size, n))
    print('pc_prueba_vga:', 'OK' if not mal else '%d escenas distintas' % mal)
    return mal != 0


if __name__ == '__main__':
    sys.exit(main())
