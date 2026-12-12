#!/usr/bin/env python3
"""SOMA_713_NGP: el cartucho de prueba de la Neo Geo Pocket Color. No hay ensamblador de TLCS-900 a mano, asi que el programa se
escribe aqui con unas funciones que dan los bytes de cada instruccion (las que se usan). Pone el fondo rojo, un cuadrado verde
en el plano 1 (arriba a la izquierda) y un sprite azul; cuenta los retrazados (interrupcion en 0x6FCC); multiplica y divide;
llama a la BIOS (SWI 1: prioridades, reloj, fuente); el boton A pone azul el fondo (la casilla 300 y el sprite, fuera de las 256 de la fuente); y prepara el Z80 con un programa que escribe
en el T6W28 un tono de 440 Hz. Resultados en 0x5000.
    python3 tests/ngp_rom_713.py salida.ngc"""
import sys

def w16(v): return [v & 0xFF, (v >> 8) & 0xFF]
def w24(v): return [v & 0xFF, (v >> 8) & 0xFF, (v >> 16) & 0xFF]
def w32(v): return [(v >> (8 * i)) & 0xFF for i in range(4)]
R8 = {'W': 0, 'A': 1, 'B': 2, 'C': 3, 'D': 4, 'E': 5, 'H': 6, 'L': 7}
R16 = {'WA': 0, 'BC': 1, 'DE': 2, 'HL': 3, 'IX': 4, 'IY': 5, 'IZ': 6, 'SP': 7}
R32 = {'XWA': 0, 'XBC': 1, 'XDE': 2, 'XHL': 3, 'XIX': 4, 'XIY': 5, 'XIZ': 6, 'XSP': 7}
def ld8(r, v): return [0x20 + R8[r], v & 0xFF]
def ld16(r, v): return [0x30 + R16[r]] + w16(v)
def ld32(r, v): return [0x40 + R32[r]] + w32(v)
def st8(a, r): return [0xF1] + w16(a) + [0x40 + R8[r]]                 # LD (n16),r
def st16(a, r): return [0xF1] + w16(a) + [0x50 + R16[r]]
def st32(a, r): return [0xF1] + w16(a) + [0x60 + R32[r]]
def stb_i(a, v): return [0xF1] + w16(a) + [0x00, v & 0xFF]             # LD (n16),#8
def stw_i(a, v): return [0xF1] + w16(a) + [0x02] + w16(v)              # LDW (n16),#16
def lda8(r, a): return [0xC1] + w16(a) + [0x20 + R8[r]]                 # LD r,(n16)
def inc_m8(a): return [0xC1] + w16(a) + [0x61]                         # INC 1,(n16)
def ei(n): return [0x06, n]
def reti(): return [0x07]
def swi1(): return [0xF9]
def jr(d): return [0x68, d & 0xFF]                                     # JR T
def jr_z(d): return [0x66, d & 0xFF]
def mul8(r, v): return [0xC8 + R8[r], 0x08, v & 0xFF]                   # MUL rr,#8 (rr: el de 16 bits de r)
def div16(r, v): return [0xD8 + R16[r], 0x0A] + w16(v)                  # DIV xrr,#16
def and8(r, v): return [0xC8 + R8[r], 0xCC, v & 0xFF]
def cp8(r, v): return [0xC8 + R8[r], 0xCF, v & 0xFF]

BASE = 0x200000
INICIO = 0x200040
VBL = 0x200200
p = []
def at(x):
    while len(p) < x: p.append(0)

def rom():
    global p
    p = list(b'COPYRIGHT BY SNK CORPORATION') + w32(INICIO) + w16(0x0713) + [0, 0x10] + list(b'SOMA PRUEBA ')
    at(0x40)
    c = []
    c += ld32('XSP', 0x6C00)
    c += ld32('XWA', VBL) + st32(0x6FCC, 'XWA')                          # la interrupcion del retrazado
    c += stw_i(0x83E0, 0x000F)                                         # fondo rojo
    for i in range(8): c += stw_i(0xA000 + 300 * 16 + 2 * i, 0x5555)     # la casilla 300 (fuera de la fuente): todo color 1
    c += stw_i(0x8282, 0x00F0)                                         # plano 1, paleta 0, color 1: verde
    c += stw_i(0x8202, 0x0F00)                                         # sprite, paleta 0, color 1: azul
    c += stw_i(0x9000, 300)                                            # plano 1: la casilla 300 arriba a la izquierda
    c += stb_i(0x8800, 300 & 0xFF) + stb_i(0x8801, 0x18 | (300 >> 8)) + stb_i(0x8802, 40) + stb_i(0x8803, 40)   # sprite 0: prioridad 3, en (40,40)
    c += ld8('A', 12) + mul8('A', 11) + st16(0x5000, 'WA')               # 12 * 11 = 132
    c += ld32('XWA', 100000) + div16('WA', 7) + st32(0x5004, 'XWA')      # 100000 / 7: cociente 14285, resto 5
    # la BIOS por SWI 1 (W3: la llamada): el reloj a 0x5010 y la fuente del sistema
    c += [0x17, 3]                                                     # LDF 3: banco 3 para los registros de la BIOS
    c += ld16('WA', 0x0200) + ld32('XHL', 0x5010) + [0x17, 0] + swi1()  # W3 = 2 (RTCGET), XHL3 = 0x5010
    c += [0x17, 3] + ld16('WA', 0x0501) + [0x17, 0] + swi1()           # W3 = 5 (SYSFONTSET), A3 = 0x01: la letra del color 1 sobre el 0 (transparente)
    # el Z80: un programa en 0x7000 que escribe en el T6W28 y se para
    z = [0x3E, 0x8A, 0x32, 0x01, 0x40,                                 # LD A,8Ah; LD (4001h),A: tono 0, periodo 0xDA (3072000 / 32 / 218 = 440 Hz)
         0x3E, 0x0D, 0x32, 0x01, 0x40,
         0x3E, 0x90, 0x32, 0x01, 0x40, 0x3E, 0x90, 0x32, 0x00, 0x40,    # volumen maximo, izquierda y derecha
         0x3E, 0x55, 0x32, 0x00, 0x80,                                 # LD (8000h),55h: aviso a la CPU
         0x76]                                                         # HALT
    for i, b in enumerate(z): c += stb_i(0x7000 + i, b)
    c += stb_i(0xB9, 0x55)                                             # arranca el Z80
    c += ei(0)
    bucle = len(c)
    c += lda8('A', 0x6F82) + st8(0x5020, 'A')                          # el mando
    c += and8('A', 0x10) + jr_z(8)
    c += stw_i(0x83E0, 0x0F00) + jr(6)                                 # A: fondo azul
    c += stw_i(0x83E0, 0x000F)
    c += jr(bucle - (len(c) + 2))
    at(INICIO - BASE); p += c
    at(VBL - BASE); p += inc_m8(0x5030) + reti()
    at(0x400)
    return bytes(p)

if __name__ == '__main__':
    open(sys.argv[1], 'wb').write(rom())
