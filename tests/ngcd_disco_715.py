#!/usr/bin/env python3
"""SOMA_715_NEOGEO_CD: el disco de prueba de la Neo Geo CD.
    python3 tests/ngcd_disco_715.py carpeta      -> prueba_715.cue, prueba_715.bin (datos MODE1/2352 y una pista de audio) y prueba_715.iso
                                                    y prueba_715.scd (el .iso como el contenedor que le llega al emulador: disco.h)
El disco es ISO 9660 con IPL.TXT (lo que carga la BIOS: el programa, la capa fija, los sprites y el programa del Z80) y DATA.PRG
(lo pide el programa con la lista de archivos). El programa sale de tests/asm/ngcd_715.s (tests/asm/ngcd_715_hace.py)."""
import os, sys
PRG = (
    "0010f3000000012200000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000034a00000356000003560000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000004e454f2d47454f0000000000000000000000000000000000020000000200000002004efa011400004efa0236"
    "00004e75000000004e750000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000123400000000506000000000"
    "00000000deadbeef01234567444154412e505247000000180000000010390010fdae660c5239001000204ef900c0044433fc4f0000401ffe33fc20f0"
    "0040002233fc100f0040004233fc0001003c000433fc7022003c000033fc1001003c000233fc0040003c000033fc0000003c000233fc0200003c0002"
    "33fc8001003c000033fc0fff003c000233fc8201003c000033fce401003c000233fc8401003c000033fc1400003c000270414eb900c00576303c0102"
    "4eb900c0056a13fc00000010feda23fc000002200010fef823fc001001000010fef423fc000000080010fefc4eb900c0054641faff244eb900c00552"
    "13fc00550080000133fcc0de0010004046fc20004eb900c0044a13f90010fd960010001013f90032000000100011223900100000b2b90010000067f8"
    "60d652b9001000004ef900c0043833fc0002003c000c4e7313f90010fdb4001000304e75"
)
# el programa del Z80: activa la NMI y en cada orden responde la orden + 1
Z80 = bytes([0xF3, 0x31, 0xFF, 0xFF, 0xD3, 0x08, 0x18, 0xFE]) + bytes(0x66 - 8) + bytes([0xDB, 0x00, 0x3C, 0xD3, 0x0C, 0xED, 0x45])
FIX = bytes(32) + bytes([0x11]) * 32                       # letra 0 vacia, letra 1 entera del color 1
SPR = bytes([0x00, 0xFF, 0x00, 0x00]) * 32                 # sprite 0 entero del color 1 (el plano 0 va en el segundo byte)
DATA = bytes(range(64))
IPL = b'TEST.PRG,0,0\r\nFIX.FIX,0,0\r\nSPR.SPR,0,0\r\nSOUND.Z80,0,0\r\n\x1a'

def ambos16(v): return v.to_bytes(2, 'little') + v.to_bytes(2, 'big')
def ambos32(v): return v.to_bytes(4, 'little') + v.to_bytes(4, 'big')
def registro(nombre, lba, tam, dirn=False):
    n = nombre.encode()
    r = bytes([0, 0]) + ambos32(lba) + ambos32(tam) + bytes([126, 1, 1, 0, 0, 0, 0]) + bytes([2 if dirn else 0, 0, 0]) + ambos16(1) + bytes([len(n)]) + n
    if len(r) % 2: r += b'\0'
    return bytes([len(r)]) + r[1:]

def iso():
    archivos = [('DATA.PRG;1', DATA), ('FIX.FIX;1', FIX), ('IPL.TXT;1', IPL), ('SOUND.Z80;1', Z80), ('SPR.SPR;1', SPR), ('TEST.PRG;1', bytes.fromhex(''.join(PRG)))]
    lba = 21; sit = []
    for n, d in archivos: sit.append(lba); lba += (len(d) + 2047) // 2048
    total = lba
    raiz = registro('\0', 20, 2048, True) + registro('\1', 20, 2048, True)
    for (n, d), l in zip(archivos, sit): raiz += registro(n, l, len(d))
    raiz = raiz.ljust(2048, b'\0')
    pvd = bytearray(2048)
    pvd[0:7] = b'\x01CD001\x01'
    pvd[8:40] = b'SOMA'.ljust(32); pvd[40:72] = b'SOMA_PRUEBA_715'.ljust(32)
    pvd[80:88] = ambos32(total); pvd[120:124] = ambos16(1); pvd[124:128] = ambos16(1); pvd[128:132] = ambos16(2048)
    pt = bytes([1, 0]) + (20).to_bytes(4, 'little') + (1).to_bytes(2, 'little') + b'\0\0'
    pvd[132:140] = ambos32(len(pt)); pvd[140:144] = (18).to_bytes(4, 'little'); pvd[148:152] = (19).to_bytes(4, 'big')
    pvd[156:190] = registro('\0', 20, 2048, True)
    pvd[881] = 1
    term = bytearray(2048); term[0:7] = b'\xffCD001\x01'
    ptm = bytes([1, 0]) + (20).to_bytes(4, 'big') + (1).to_bytes(2, 'big') + b'\0\0'
    s = [bytes(2048)] * 16 + [bytes(pvd), bytes(term), pt.ljust(2048, b'\0'), ptm.ljust(2048, b'\0'), raiz]
    for n, d in archivos:
        k = (len(d) + 2047) // 2048
        s.append(d.ljust(k * 2048, b'\0')[:k * 2048]) if k == 1 else s.extend(d[i:i + 2048].ljust(2048, b'\0') for i in range(0, len(d), 2048))
    return b''.join(s)

def bcd(v): return ((v // 10) << 4) | (v % 10)
def crudo(datos):                                           # MODE1/2352: sincronia, cabecera, datos y el EDC/ECC (a cero)
    out = []
    for i in range(0, len(datos), 2048):
        f = i // 2048 + 150
        out.append(b'\x00' + b'\xff' * 10 + b'\x00' + bytes([bcd(f // 4500), bcd(f // 75 % 60), bcd(f % 75), 1]) + datos[i:i + 2048] + bytes(288))
    return b''.join(out)

def audio(sectores):                                        # una onda cuadrada de 1 kHz en estereo
    m = bytearray()
    for i in range(sectores * 588):
        v = 8000 if (i // 22) % 2 else -8000
        m += v.to_bytes(2, 'little', signed=True) * 2
    return bytes(m)

if __name__ == '__main__':
    d = sys.argv[1]; os.makedirs(d, exist_ok=True)
    img = iso()
    open(os.path.join(d, 'prueba_715.iso'), 'wb').write(img)
    cab = bytearray(4096); cab[0:8] = b'SOMACD01'; cab[8:12] = (1).to_bytes(4, 'little'); cab[12:16] = (len(img) // 2048).to_bytes(4, 'little')
    cab[16:20] = (1).to_bytes(4, 'little'); cab[20:52] = b'SOMA_PRUEBA_715'.ljust(32)
    cab[64:80] = bytes([1, 0, 0x00, 0x08]) + (0).to_bytes(4, 'little') + (4096).to_bytes(4, 'little') + (len(img) // 2048).to_bytes(4, 'little')
    cab[2048:2560] = img[:512]
    open(os.path.join(d, 'prueba_715.scd'), 'wb').write(bytes(cab) + img)
    datos = len(img) // 2048
    pista2 = bytes(150 * 2352) + audio(150)                 # 2 s de pausa y 2 s de audio
    open(os.path.join(d, 'prueba_715.bin'), 'wb').write(crudo(img) + pista2)
    def t(f): return '%02d:%02d:%02d' % (f // 4500, f // 75 % 60, f % 75)
    open(os.path.join(d, 'prueba_715.cue'), 'w').write('FILE "prueba_715.bin" BINARY\r\n  TRACK 01 MODE1/2352\r\n    INDEX 01 00:00:00\r\n'
        '  TRACK 02 AUDIO\r\n    INDEX 00 %s\r\n    INDEX 01 %s\r\n' % (t(datos), t(datos + 150)))
