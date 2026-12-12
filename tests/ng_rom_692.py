#!/usr/bin/env python3
"""SOMA_692_NEOGEO: un juego .neo y una BIOS de prueba propios (SOMA no trae ninguna BIOS de verdad), en codigo maquina del 68000
y del Z80 escrito aqui mismo.
  BIOS ($C00000, 128 KB): vectores de arranque; pone el color de fondo (azul) y dos paletas, escribe una letra de la capa fija
  (columna 5, fila 10), monta el sprite 1 (x = 200, 16 lineas desde la 100 de la pantalla), pasa a la capa fija del cartucho,
  manda la orden $42 al Z80, programa el temporizador de linea para una IRQ2 por cuadro, pasa a los vectores del cartucho y
  salta a $000200. VBL (IRQ1): suma 1 en $100000; temporizador (IRQ2): suma 1 en $100002.
  P ($000000): sus vectores apuntan a los de la BIOS; en $200 escribe $1234 en $100010 y en bucle copia la respuesta del Z80 a
  $100012 y el mando 1 a $100014.
  M (Z80): con la NMI lee la orden del puerto 0 y responde orden + 1 por el puerto $0C; el temporizador A del YM2610 da la INT,
  que suma 1 en $F800; y pone un tono de 1 kHz en el SSG (SOMA_693).
  S: la letra 1, toda del color 1. C: el sprite 2, mitad izquierda color 1 y derecha color 2.
    python3 tests/ng_rom_692.py juego.neo bios.rom"""
import struct, sys

def w(*v): return b''.join(struct.pack('>H', x & 0xFFFF) for x in v)
def l(v): return struct.pack('>I', v)
def movew(imm, adr): return w(0x33FC, imm) + l(adr)          # move.w #imm,adr.l
def moveb(imm, adr): return w(0x13FC, imm & 0xFF) + l(adr)   # move.b #imm,adr.l
def vram(dir_, *datos):
    b = movew(dir_, 0x3C0000)
    for d in datos: b += movew(d, 0x3C0002)
    return b

def bios():
    b = bytearray(b'\xFF' * 0x20000)
    vec = bytearray(0x80)
    vec[0:4] = l(0x0010F300); vec[4:8] = l(0x00C00100)
    for v in range(2, 32): vec[v * 4:v * 4 + 4] = l(0x00C00240)
    vec[0x64:0x68] = l(0x00C00200); vec[0x68:0x6C] = l(0x00C00220); vec[0x6C:0x70] = l(0x00C00240)
    b[0:0x80] = vec
    c = w(0x46FC, 0x2700)                                     # move.w #$2700,sr
    c += movew(1, 0x3C000C)                                   # IRQ3 atendida
    c += movew(0x000F, 0x401FFE)                              # fondo: azul
    c += movew(0x0F00, 0x400022)                              # paleta 1, color 1: rojo
    c += movew(0x00F0, 0x400042) + movew(0x7FFF, 0x400044)    # paleta 2: verde y blanco
    c += movew(1, 0x3C0004)                                   # modulo 1
    c += vram(0x7000 + 5 * 32 + 10, 0x1001)                   # capa fija: columna 5, fila 10, paleta 1, letra 1
    c += vram(64, 0x0002, 0x0200)                             # sprite 1, letra 0 del sprite: el 2, paleta 2
    c += vram(0x8001, 0x0FFF)                                 # sin contraer
    c += vram(0x8201, (396 << 7) | 1)                         # y: 16 lineas desde la 100 de la pantalla
    c += vram(0x8401, 200 << 7)                               # x = 200
    c += moveb(0, 0x3A001B)                                   # capa fija del cartucho
    c += moveb(0x42, 0x320000)                                # orden al Z80
    c += movew(0x00B0, 0x3C0006)                              # temporizador: IRQ2, recarga al escribir y al llegar a cero
    carga = 384 * 264 - 1
    c += movew(carga >> 16, 0x3C0008) + movew(carga & 0xFFFF, 0x3C000A)
    c += moveb(0, 0x3A0013)                                   # vectores del cartucho
    c += w(0x46FC, 0x2000)                                    # interrupciones permitidas
    c += w(0x4EF9) + l(0x000200)                              # jmp $000200
    b[0x100:0x100 + len(c)] = c
    vbl = w(0x5279) + l(0x100000) + movew(4, 0x3C000C) + w(0x4E73)
    tim = w(0x5279) + l(0x100002) + movew(2, 0x3C000C) + w(0x4E73)
    ini = movew(1, 0x3C000C) + w(0x4E73)
    b[0x200:0x200 + len(vbl)] = vbl; b[0x220:0x220 + len(tim)] = tim; b[0x240:0x240 + len(ini)] = ini
    return bytes(b)

def prom():
    p = bytearray(0x100000)
    p[0:4] = l(0x0010F300); p[4:8] = l(0x00C00100)
    for v in range(2, 32): p[v * 4:v * 4 + 4] = l(0x00C00240)
    p[0x64:0x68] = l(0x00C00200); p[0x68:0x6C] = l(0x00C00220); p[0x6C:0x70] = l(0x00C00240)
    p[0x100:0x107] = b'NEO-GEO'
    c = movew(0x1234, 0x100010)
    bucle = w(0x1039) + l(0x320000) + w(0x13C0) + l(0x100012) + w(0x1039) + l(0x300000) + w(0x13C0) + l(0x100014)
    c += bucle + w(0x6000 | ((-(len(bucle) + 2)) & 0xFF))      # bra.s al principio del bucle
    p[0x200:0x200 + len(c)] = c
    return bytes(p)

def mrom():
    m = bytearray(0x10000)
    ini = bytes([0xF3, 0x31, 0xFF, 0xFF, 0xED, 0x56, 0xD3, 0x08,                    # di; ld sp,$FFFF; im 1; out ($08),a (NMI si)
                 0x3E, 0x24, 0xD3, 0x04, 0x3E, 0x00, 0xD3, 0x05,                     # YM: TA = 0
                 0x3E, 0x25, 0xD3, 0x04, 0x3E, 0x00, 0xD3, 0x05,
                 0x3E, 0x27, 0xD3, 0x04, 0x3E, 0x05, 0xD3, 0x05,                     # $27 = carga A y su indicador
                 0x3E, 0x00, 0xD3, 0x04, 0x3E, 0x7D, 0xD3, 0x05,                     # SOMA_693: SSG, tono A de periodo 125 (1 kHz)
                 0x3E, 0x01, 0xD3, 0x04, 0x3E, 0x00, 0xD3, 0x05,
                 0x3E, 0x07, 0xD3, 0x04, 0x3E, 0x3E, 0xD3, 0x05,                     # solo el tono A
                 0x3E, 0x08, 0xD3, 0x04, 0x3E, 0x0C, 0xD3, 0x05,                     # volumen 12
                 0xFB, 0x18, 0xFE])                                                  # ei; jr $
    m[0:3] = bytes([0xC3, 0x00, 0x01])                                               # jp $0100 (la INT esta en $38 y la NMI en $66)
    m[0x100:0x100 + len(ini)] = ini
    irq = bytes([0xF5, 0x3A, 0x00, 0xF8, 0x3C, 0x32, 0x00, 0xF8,                     # push af; ($F800)++
                 0x3E, 0x27, 0xD3, 0x04, 0x3E, 0x15, 0xD3, 0x05,                     # borra el indicador A
                 0xF1, 0xFB, 0xED, 0x4D])                                            # pop af; ei; reti
    m[0x38:0x38 + len(irq)] = irq
    nmi = bytes([0xF5, 0xDB, 0x00, 0x3C, 0xD3, 0x0C, 0xF1, 0xED, 0x45])              # in a,($00); inc a; out ($0C),a; retn
    m[0x66:0x66 + len(nmi)] = nmi
    return bytes(m)

def srom():
    s = bytearray(0x20000)
    s[0x20:0x40] = b'\x11' * 32                                                      # letra 1: color 1
    return bytes(s)

def crom():
    c = bytearray(0x1000)
    t = 2 * 128
    for y in range(16):
        c[t + y * 4 + 2] = 0xFF                                                      # derecha (desde $00): plano 1 = color 2
        c[t + 0x40 + y * 4 + 0] = 0xFF                                               # izquierda (desde $40): plano 0 = color 1
    return bytes(c)

def neo():
    P, S, M, C = prom(), srom(), mrom(), crom()
    cab = bytearray(4096)
    cab[0:4] = b'NEO\x01'
    struct.pack_into('<IIIIII', cab, 4, len(P), len(S), len(M), 0, 0, len(C))
    struct.pack_into('<I', cab, 28, 2026); struct.pack_into('<I', cab, 40, 0x0692)
    cab[44:44 + 17] = b'PRUEBA NEO GEO   '
    cab[77:77 + 4] = b'SOMA'
    return bytes(cab) + P + S + M + C

if __name__ == '__main__':
    open(sys.argv[1], 'wb').write(neo())
    if len(sys.argv) > 2: open(sys.argv[2], 'wb').write(bios())
