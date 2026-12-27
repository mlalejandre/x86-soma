#!/usr/bin/env python3
"""SOMA_1219_PC_CD: el CD de prueba del lector de SOMA PC.
    python3 tests/pc_cd_1219.py carpeta   -> cd.iso (solo datos), cd.cue + cd.bin (los mismos datos en 2352 y dos pistas de musica) y cd2.cue (+ .iso y .wav)
La musica es una rampa que se reconoce: la muestra k (contada desde el principio de la pista) vale k & 32767 a la izquierda y su negativo a la derecha."""
import os, struct, sys
b16 = lambda v: v.to_bytes(2, 'little') + v.to_bytes(2, 'big')
b32 = lambda v: v.to_bytes(4, 'little') + v.to_bytes(4, 'big')
grande = bytes((i * 7 + (i >> 8) * 13 + (i >> 16)) & 255 for i in range(200123))
ARBOL = {'LEEME.TXT;1': b'hola desde el CD\r\n', 'VACIO.;1': b'', 'DATOS': {'GRANDE.DAT;1': grande, 'MAS': {'FONDO.TXT;1': b'en el fondo\r\n'}},
         'MUCHOS': {'F%03d.DAT;1' % i: b'%d' % i for i in range(120)}, 'NOMBRE_MUY_LARGO.TEXTO;1': b'largo'}

def reg(n, lba, tam, d):
    r = bytes([0]) + b32(lba) + b32(tam) + bytes([93, 12, 24, 18, 30, 10, 0, 2 if d else 0, 0, 0]) + b16(1) + bytes([len(n)]) + n
    if len(r) % 2 == 0: r += b'\0'
    return bytes([len(r) + 1]) + r
def carpeta(ent):                                          # ningun registro cruza un sector
    o = b''
    for r in ent:
        if len(o) % 2048 + len(r) > 2048: o += bytes(-len(o) % 2048)
        o += r
    return o + bytes(-len(o) % 2048)
def iso():
    sit = {}; lba = [20]; datos = {}
    def reparte(d, ruta):
        sit[ruta] = (lba[0], len(carpeta([reg(b'\0', 0, 0, 1)] * 2 + [reg(k.encode(), 0, 0, 0) for k in d]))); lba[0] += sit[ruta][1] // 2048
        for k, v in sorted(d.items()):
            if isinstance(v, dict): reparte(v, ruta + '/' + k)
            else: sit[ruta + '/' + k] = (lba[0], len(v)); lba[0] += (len(v) + 2047) // 2048; datos[sit[ruta + '/' + k][0]] = v
    reparte(ARBOL, '')
    def escribe(d, ruta, padre):
        datos[sit[ruta][0]] = carpeta([reg(b'\0', *sit[ruta], 1), reg(b'\1', *sit[padre], 1)] + [reg(k.encode(), *sit[ruta + '/' + k], isinstance(v, dict)) for k, v in sorted(d.items())])
        for k, v in d.items():
            if isinstance(v, dict): escribe(v, ruta + '/' + k, ruta)
    escribe(ARBOL, '', '')
    p = bytearray(2048); p[0:7] = b'\x01CD001\x01'; p[8:40] = b'SOMA'.ljust(32); p[40:72] = b'SOMACD1219'.ljust(32); p[80:88] = b32(lba[0]); p[120:124] = p[124:128] = b16(1); p[128:132] = b16(2048)
    p[156:190] = reg(b'\0', *sit[''], 1); p[702:739] = b'LEEME.TXT'.ljust(37); p[881] = 1
    im = bytearray(lba[0] * 2048); im[16 * 2048:17 * 2048] = p; im[17 * 2048:17 * 2048 + 7] = b'\xffCD001\x01'
    for l, v in datos.items(): im[l * 2048:l * 2048 + len(v)] = v
    return bytes(im)
bcd = lambda v: v // 10 << 4 | v % 10
def crudo(im):
    o = []
    for i in range(0, len(im), 2048): f = i // 2048 + 150; o.append(b'\0' + b'\xff' * 10 + b'\0' + bytes([bcd(f // 4500), bcd(f // 75 % 60), bcd(f % 75), 1]) + im[i:i + 2048] + bytes(288))
    return b''.join(o)
musica = lambda s: b''.join(struct.pack('<hh', k & 32767, -(k & 32767)) for k in range(s * 588))

if __name__ == '__main__':
    d = sys.argv[1]; os.makedirs(d, exist_ok=True); im = iso(); w = lambda n, b: open(os.path.join(d, n), 'wb').write(b); n = len(im) // 2048
    msf = lambda s: '%02d:%02d:%02d' % (s // 4500, s // 75 % 60, s % 75)
    w('cd.iso', im); w('cd.bin', crudo(im) + bytes(150 * 2352) + musica(300) + musica(150))
    w('cd.cue', ('FILE "C:\\Mis discos\\cd.bin" BINARY\r\n  TRACK 01 MODE1/2352\r\n    INDEX 01 00:00:00\r\n  TRACK 02 AUDIO\r\n    INDEX 00 %s\r\n    INDEX 01 %s\r\n  TRACK 03 AUDIO\r\n    INDEX 01 %s\r\n' % (msf(n), msf(n + 150), msf(n + 450))).encode())
    m = musica(150); w('pista2.wav', b'RIFF' + struct.pack('<I', 36 + len(m)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, 2, 44100, 176400, 4, 16) + b'data' + struct.pack('<I', len(m)) + m)
    w('cd2.cue', b'FILE "cd.iso" BINARY\n  TRACK 01 MODE1/2048\n    INDEX 01 00:00:00\nFILE "pista2.wav" WAVE\n  TRACK 02 AUDIO\n    INDEX 01 00:00:00\n')
