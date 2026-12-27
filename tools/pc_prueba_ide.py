#!/usr/bin/env python3
"""SOMA_1220_PC_IDE: los puertos de los discos de SOMA PC (src/apps/pc_ide.c) contra los de QEMU: la misma lista de escrituras y lecturas en los dos, y lo
que contestan, byte a byte. Hacen falta nasm y qemu-system-i386.
    python3 tools/pc_prueba_ide.py [graba]      graba: guarda la lista y lo que dice QEMU en tests/pc_ide_1220.dat, para `make test`"""
import os, struct, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# donde no se hace como QEMU, y por que: el principio del nombre, lo de QEMU y lo de aqui (None: cualquiera)
DISTINTO = [
    (': sector', None, None),            # ATA-2: al acabar de leer, los registros dicen el ultimo sector, no el siguiente
    ('', 0x41, 0x51), ('', 0x50, 0x54),  # con error, la unidad sigue colocada (DSC); y un paquete que no vale es una orden abortada (ABRT)
    ('listo 1', None, None), ('queja', None, None),      # el CD avisa la primera vez de que hay disco nuevo (6/28h); y el error no lleva sector (70h)
    ('indice', None, None), ('sesion', None, None),      # las pistas de datos, 14h; la tabla de sesiones mide 10
    ('leer', 0x20, 0x00), ('leer', 0x20, 0x04),          # el bit de buscar es de otra orden
    ('leer a medias', None, None),                       # tras el ultimo sector de la pista, la otra cara (82077AA, tabla 5-7)
    ('sector 30', None, None),                           # no hay sector 30: no se encuentra
]
L, T = [], []                                              # las ordenes, y a que corresponde cada byte que dicen


def pon(o, p=0, a=0, b=0, n=0, que=''): L.append(struct.pack('<BHBH', o, p, a, b & 0xFFFF)); T.extend([que] * n)
def sale(p, *v): [pon(1, p, x) for x in v]
def entra(p, que): pon(2, p, n=1, que=que)
def espera(p, m, v, que): pon(5, p, m, v, 1, que)
def irq(n, que): pon(6, 0, 0, n, 1, que + ': IRQ %d' % n)


def ide(base, que, orden, dev=0xE0, lba=0, cnt=1, feat=0):
    sale(base + 6, dev | (lba >> 24 & 15)); espera(base + 0x206, 0x80, 0, que + ': libre'); sale(base + 1, feat); sale(base + 2, cnt & 255); sale(base + 3, lba & 255); sale(base + 4, lba >> 8 & 255); sale(base + 5, lba >> 16 & 255); sale(base + 7, orden)
def regs(base, que):
    for i, n in ((7, 'estado'), (1, 'error'), (2, 'cuenta'), (3, 'sector'), (4, 'cil bajo'), (5, 'cil alto'), (6, 'unidad')): entra(base + i, que + ': ' + n)
def lee(base, que, bloques, pal=256, n=14):
    for i in range(bloques): irq(n, que); entra(base + 7, que + ': estado'); pon(3, base, 0, pal, min(16, pal * 2) + 2, que + ': datos %d' % i)
def escribe(base, que, bloques, sem, pal=256, n=14):
    espera(base + 0x206, 0x88, 8, que + ': pide')
    for i in range(bloques): pon(4, base, sem + i, pal); irq(n, que); entra(base + 7, que + ': estado')


def disco():
    b = 0x1F0; sale(b + 6, 0xA0)
    sale(0x3F6, 4); pon(9, b=5); sale(0x3F6, 0); espera(0x3F6, 0xC0, 0x40, 'reset'); regs(b, 'firma')
    ide(b, 'INIT', 0x91, 0xAF, 0, 63); irq(14, 'INIT'); regs(b, 'INIT')
    ide(b, 'leer LBA', 0x20, lba=100, cnt=1); lee(b, 'leer LBA', 1); espera(0x3F6, 0x88, 0, 'leer LBA'); regs(b, 'leer LBA')
    ide(b, 'leer 5', 0x20, lba=2000, cnt=5); lee(b, 'leer 5', 5); espera(0x3F6, 0x88, 0, 'leer 5'); regs(b, 'leer 5')
    ide(b, 'leer CHS', 0x20, 0xA3, 0x000511, 3); lee(b, 'leer CHS', 3); espera(0x3F6, 0x88, 0, 'leer CHS'); regs(b, 'leer CHS')
    ide(b, 'multi 8', 0xC6, cnt=8); irq(14, 'multi 8'); entra(b + 7, 'multi 8'); ide(b, 'leer multi', 0xC4, lba=555, cnt=20); lee(b, 'leer multi', 2, 2048); lee(b, 'leer multi', 1, 1024); espera(0x3F6, 0x88, 0, 'leer multi'); regs(b, 'leer multi')
    ide(b, 'leer 256', 0x20, lba=4000, cnt=0); lee(b, 'leer 256', 256); espera(0x3F6, 0x88, 0, 'leer 256'); regs(b, 'leer 256')
    ide(b, 'grabar', 0x30, lba=3000, cnt=3); escribe(b, 'grabar', 3, 7); espera(0x3F6, 0x88, 0, 'grabar'); regs(b, 'grabar')
    ide(b, 'grabar multi', 0xC5, lba=3100, cnt=17); espera(0x3F6, 0x88, 8, 'multi pide')
    for i, p in enumerate((2048, 2048, 256)): pon(4, b, 40 + i, p); irq(14, 'grabar multi'); entra(b + 7, 'grabar multi')
    ide(b, 'releer', 0x20, lba=2999, cnt=5); lee(b, 'releer', 5); ide(b, 'releer multi', 0xC4, lba=3096, cnt=24); lee(b, 'releer multi', 3, 2048)
    ide(b, 'verificar', 0x40, lba=10, cnt=20); irq(14, 'verificar'); entra(b + 7, 'verificar'); entra(b + 1, 'verificar')
    ide(b, 'buscar', 0x70, lba=10); irq(14, 'buscar'); entra(b + 7, 'buscar'); ide(b, 'al principio', 0x10); irq(14, 'al principio'); entra(b + 7, 'al principio')
    ide(b, 'rara', 0xFC); irq(14, 'rara'); entra(b + 7, 'rara'); entra(b + 1, 'rara')
    ide(b, 'multi mal', 0xC6, cnt=3); irq(14, 'multi mal'); entra(b + 7, 'multi mal'); entra(b + 1, 'multi mal')
    ide(b, 'diagnostico', 0x90); irq(14, 'diagnostico'); regs(b, 'diagnostico')
    ide(b, 'paquete', 0xA1); irq(14, 'paquete'); entra(b + 7, 'paquete'); entra(b + 1, 'paquete')
    sale(0x3F6, 2); ide(b, 'sin IRQ', 0x20, lba=100); espera(0x3F6, 0x88, 8, 'sin IRQ'); pon(9, b=2); irq(14, 'sin IRQ'); pon(3, b, 0, 256, 18, 'sin IRQ: datos'); sale(0x3F6, 0)
    sale(b + 6, 0xB0); entra(b + 7, 'la otra unidad'); sale(b + 6, 0xA0); entra(b + 7, 'y esta')


def cd():
    b = 0x170; sale(b + 6, 0xA0)
    sale(0x376, 4); pon(9, b=5); sale(0x376, 0); pon(9, b=5); sale(b + 6, 0xA0); regs(b, 'firma CD')
    ide(b, 'EC en el CD', 0xEC, 0xA0); irq(15, 'EC en el CD'); regs(b, 'EC en el CD')
    def pide(que, pkt, n=(), tope=0xFFFE, error=0):                       # n: palabras de cada trozo
        sale(b + 6, 0xA0); espera(0x376, 0x88, 0, que); sale(b + 1, 0); sale(b + 4, tope & 255); sale(b + 5, tope >> 8); sale(b + 7, 0xA0); espera(0x376, 0x88, 8, que + ': pide'); entra(b + 2, que + ': motivo')
        pkt = bytes(pkt).ljust(12, b'\0')
        for i in range(0, 12, 2): pon(10, b, 0, pkt[i] | pkt[i + 1] << 8)
        for i in n: irq(15, que); entra(b + 7, que + ': estado'); entra(b + 2, que + ': motivo'); entra(b + 4, que + ': bytes'); entra(b + 5, que + ': bytes'); pon(3, b, 0, i, min(16, i * 2) + 2, que + ': datos')
        irq(15, que); entra(b + 7, que + ': fin'); entra(b + 2, que + ': motivo'); entra(b + 1, que + ': error')
    pide('listo 1', [0]); pide('queja', [3, 0, 0, 0, 18], [9]); pide('listo 2', [0]); pide('listo 3', [0]); pide('queja', [3, 0, 0, 0, 18], [9])
    pide('capacidad', [0x25], [4]); pide('leer', [0x28, 0, 0, 0, 0, 16, 0, 0, 1], [1024]); pide('leer 3', [0x28, 0, 0, 0, 0, 30, 0, 0, 3], [1024] * 3, 2048); pide('leer A8', [0xA8, 0, 0, 0, 0, 21, 0, 0, 0, 2], [1024] * 2, 2048)
    pide('indice', [0x43, 2, 0, 0, 0, 0, 0, 0, 100], [10]); pide('indice LBA', [0x43, 0, 0, 0, 0, 0, 0, 0, 100], [10]); pide('indice corto', [0x43, 0, 0, 0, 0, 0, 0, 0, 4], [2]); pide('sesion', [0x43, 0, 1, 0, 0, 0, 0, 0, 12], [6])
    pide('mas alla', [0x28, 0, 0, 1, 0, 0, 0, 0, 1]); pide('queja', [3, 0, 0, 0, 18], [9]); pide('rara', [0xF7]); pide('queja', [3, 0, 0, 0, 18], [9]); pide('sin nada', [0x28, 0, 0, 0, 0, 16, 0, 0, 0]); pide('no abrir', [0x1E])


def fdc():
    M, F = 0x3F4, 0x3F5
    def orden(*v):
        for x in v: espera(M, 0xC0, 0x80, 'FDC: escucha'); sale(F, x)
    def res(que, n):
        for i in range(n): espera(M, 0xC0, 0xC0, que + ': contesta'); entra(F, que + ': resultado %d' % i)
        espera(M, 0xD0, 0x80, que + ': libre')
    def aviso(que): irq(6, que); orden(8); res(que + ': aviso', 2)
    sale(0x3F2, 0); pon(9, b=2); sale(0x3F2, 0x1C); irq(6, 'FDC: reset')
    for i in range(4): orden(8); res('reset %d' % i, 2)
    orden(3, 0xDF, 2); sale(0x3F7, 0); orden(0x10); res('version', 1); pon(9, b=20); orden(7, 0); aviso('a la pista 0'); orden(4, 0); res('unidad', 1)
    orden(0x0F, 0, 5); aviso('buscar 5'); orden(4, 4); res('unidad', 1)
    def pasa(que, o, modo, n, c, h, r, eot, esc=0, d=0):
        pon(7, 0x33, modo, n); orden(o, h << 2 | d, c, h, r, 2, eot, 0x1B, 0xFF); irq(6, que); res(que, 7)
        if not esc: pon(8, b=n, n=18, que=que + ': datos')
    pasa('leer 1', 0xE6, 0x46, 512, 5, 0, 3, 18); pasa('leer pista', 0xE6, 0x46, 18 * 512, 5, 1, 1, 18); pasa('leer dos caras', 0xE6, 0x46, 18432, 5, 0, 1, 18); pasa('leer a medias', 0xE6, 0x46, 1000, 5, 0, 17, 18)
    pasa('grabar 2', 0xC5, 0x4A, 1024, 5, 1, 4, 18, 1); pasa('releer 2', 0xE6, 0x46, 2048, 5, 1, 3, 18); pasa('sector 30', 0xE6, 0x46, 512, 5, 0, 30, 40)
    orden(0x0F, 0, 6); aviso('buscar 6'); pon(7, 0, 0x4A, 72); orden(7, 0); aviso('a la 0')


def corre_qemu(d, disp, hd, iso):
    img = os.path.join(d, 'a.img'); sal = os.path.join(d, 'q.txt'); open(img, 'wb').write(disp); h = os.path.join(d, 'h.img'); open(h, 'wb').write(hd); c = os.path.join(d, 'c.iso'); open(c, 'wb').write(iso)
    q = subprocess.Popen(['qemu-system-i386', '-m', '16', '-drive', 'if=floppy,format=raw,file=' + img, '-drive', 'if=ide,index=0,format=raw,file=' + h, '-drive', 'if=ide,index=2,media=cdrom,format=raw,file=' + c, '-boot', 'a', '-display', 'none', '-net', 'none',
                          '-debugcon', 'file:' + sal, '-global', 'isa-debugcon.iobase=0xe9'])
    ant = -1
    for i in range(240):
        time.sleep(1); n = os.path.getsize(sal) if os.path.exists(sal) else 0
        if n and n == ant and i > 12: break
        ant = n
    q.kill(); q.wait(); return open(sal, 'rb').read()


def main():
    disco(); cd(); fdc(); pon(0); lista = b''.join(L); n = len(T)
    sys.path.insert(0, os.path.join(RAIZ, 'tests')); import pc_cd_1219
    with tempfile.TemporaryDirectory() as d:
        b = os.path.join(d, 'i.bin'); subprocess.check_call(['nasm', '-f', 'bin', '-o', b, os.path.join(RAIZ, 'tests/asm/pc_ide_1220.asm')]); p = open(b, 'rb').read()
        assert len(p) + len(lista) <= 36 * 512, len(lista)
        datos = lambda t, s: bytes((i * 7 + (i >> 9) * s + (i >> 17)) & 255 for i in range(t))
        disp = (p + lista).ljust(36 * 512, b'\0'); disp += datos(1474560, 11)[len(disp):]
        q = corre_qemu(d, disp, datos(16 * 63 * 20 * 512, 5), pc_cd_1219.iso())
    print('QEMU: %d bytes de %d' % (len(q), n + 1))
    if q[-1:] != b'Z' or len(q) != n + 1: print('se quedo en:', T[min(len(q), n - 1)]); open('/tmp/q.bin', 'wb').write(q); return 1
    dest = os.path.join(RAIZ, 'tests/pc_ide_1220.dat') if 'graba' in sys.argv else os.path.join(RAIZ, 'build/tests/pc_ide_1220.dat')
    sal = os.path.join(RAIZ, 'build/tests/pc_ide_qemu.dat'); open(sal, 'wb').write(struct.pack('<II', len(lista) // 6, n) + lista + q[:n]); open(os.path.join(RAIZ, 'build/tests/pc_ide_1220.txt'), 'w').write('\n'.join(T))
    s = subprocess.run([os.path.join(RAIZ, 'build/tests/test_pc_ide_1220'), sal, os.path.join(RAIZ, 'build/tests/pc_ide_1220.txt'), sal + '.soma'], stdout=subprocess.DEVNULL).returncode
    s = open(sal + '.soma', 'rb').read(); mal = sabido = 0; q = q[:n]
    if len(s) != n: print('SOMA PC: %d bytes de %d' % (len(s), n)); return 1
    for i in range(n):
        if s[i] == q[i]: continue
        if any(x in T[i] and a in (None, q[i]) and b in (None, s[i]) for x, a, b in DISTINTO): sabido += 1
        else: mal += 1; print('%5d  QEMU %02x  SOMA PC %02x  %s' % (i, q[i], s[i], T[i]))
    print('%d respuestas: %d iguales, %d distintas a sabiendas, %d mal' % (n, n - mal - sabido, sabido, mal))
    if not mal: open(dest, 'wb').write(struct.pack('<II', len(lista) // 6, n) + lista + s)
    return 1 if mal else 0


if __name__ == '__main__':
    sys.exit(main())
