#!/usr/bin/env python3
# SOMA_1245_PC_CIRRUS: la Cirrus Logic de SOMA PC contra la de QEMU: el mismo programa (tests/asm/pc_cirrus_1245.asm), 400 operaciones al azar por escena, y las dos pantallas punto por
# punto. Hacen falta nasm, qemu-system-i386 y Pillow.   python3 tools/pc_prueba_cirrus.py [CARPETA de capturas] [escena...]
import os, socket, subprocess, sys, tempfile, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pc_prueba_vga as v
from PIL import Image, ImageChops


def qemu(img, sal, d):
    mon = os.path.join(d, 'm%s' % os.path.basename(sal))
    q = subprocess.Popen(['qemu-system-i386', '-m', '16', '-drive', 'if=floppy,format=raw,file=' + img, '-vga', 'cirrus', '-display', 'none', '-monitor', 'unix:%s,server,nowait' % mon], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(float(os.environ.get('ESPERA', '6'))); s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2); s.send(('screendump %s\n' % sal).encode()); time.sleep(1); s.close(); q.kill(); q.wait()


def main():
    cap = next((a for a in sys.argv[1:] if not a.isdigit()), None); mal = 0
    with tempfile.TemporaryDirectory() as d:
        b = os.path.join(d, 'v.bin'); subprocess.check_call(['nasm', '-f', 'bin', '-o', b, os.path.join(v.RAIZ, 'tests/asm/pc_cirrus_1245.asm')]); prog = v.compila(d); base = open(b, 'rb').read()
        for i in [int(a) for a in sys.argv[1:] if a.isdigit()] or [k for k in range(24) if k & 3 != 3]:
            img = os.path.join(d, 'f.img'); open(img, 'wb').write((base[:3] + bytes([i]) + base[4:]).ljust(1474560, b'\0'))
            a, c = os.path.join(d, 'a%d.ppm' % i), os.path.join(d, 'q%d.ppm' % i); subprocess.check_call([prog, img, a, '3']); qemu(img, c, d)
            A, Q = Image.open(a).convert('RGB'), Image.open(c).convert('RGB')
            if cap:
                os.makedirs(cap, exist_ok=True); A.save(os.path.join(cap, 'c%02d_soma.png' % i)); Q.save(os.path.join(cap, 'c%02d_qemu.png' % i))
            n = -1 if A.size != Q.size else v.distintos(ImageChops.difference(A, Q), 7 if i & 3 == 1 else 3)
            mal += n != 0; print('  %s escena %2d, %d bits: %s' % ('MAL ' if n else 'bien', i, (8, 16, 24)[i & 3], 'otro tamano %s %s' % (A.size, Q.size) if n < 0 else '%d puntos distintos' % n))
    print('pc_prueba_cirrus:', 'OK' if not mal else '%d escenas distintas' % mal)
    return mal != 0


if __name__ == '__main__':
    sys.exit(main())
