#!/usr/bin/env python3
"""SOMA_690_ATARI2600: ROM de prueba del Atari 2600 (8 KB, cartucho F8), ensamblada aqui mismo.
Cuadro NTSC de 262 lineas: 3 de VSYNC, 37 de VBLANK medidas con el temporizador de la RIOT (TIM64T/INTIM), 192 visibles y 30
de overscan. Fondo azul ($84), campo de juego con PF0 = $10 (x 0-3 y 80-83, color $C6), jugador 0 de 8 pixeles ($1E) colocado
con RESP0 en mitad de una linea, la bola encima del campo de juego (colision CXBLPF) y un tono en el canal 0 (AUDC0 = 4).
Al empezar salta al banco 0 por el punto caliente $1FF8, escribe $42 en $80 y vuelve por $1FF9. Cada cuadro guarda en la RAM:
$81 = CXBLPF, $82 = INPT4 (boton del jugador 1), $83 = SWCHA (palancas), $84 = cuadros (INC).
    python3 tests/a26_rom_690.py salida.a26"""
import sys

class Asm:
    def __init__(self, org):
        self.org, self.b, self.et, self.pend = org, bytearray(), {}, []
    def pc(self): return self.org + len(self.b)
    def eti(self, n): self.et[n] = self.pc()
    def by(self, *v): self.b += bytes(v)
    def w(self, op, v): self.by(op, v & 0xFF, v >> 8)
    def rel(self, op, n): self.by(op, 0); self.pend.append((len(self.b) - 1, n))
    def jmp(self, n): self.by(0x4C, 0, 0); self.pend.append((len(self.b) - 2, n, 'abs'))
    def fin(self):
        for p in self.pend:
            d = self.et[p[1]]
            if len(p) == 3: self.b[p[0]] = d & 0xFF; self.b[p[0] + 1] = d >> 8
            else:
                o = d - (self.org + p[0] + 1)
                assert -128 <= o < 128, p
                self.b[p[0]] = o & 0xFF
        return self.b

VSYNC, VBLANK, WSYNC, COLUP0, COLUPF, COLUBK, PF0 = 0x00, 0x01, 0x02, 0x06, 0x08, 0x09, 0x0D
RESP0, RESBL, AUDC0, AUDF0, AUDV0, GRP0, ENABL, CXCLR = 0x10, 0x14, 0x15, 0x17, 0x19, 0x1B, 0x1F, 0x2C
CXBLPF, INPT4 = 0x06, 0x0C

def banco1():
    a = Asm(0xF000)
    lda = lambda v: a.by(0xA9, v)
    sta = lambda z: a.by(0x85, z)
    a.by(0x78, 0xD8, 0xA2, 0xFF, 0x9A)                 # SEI CLD LDX #$FF TXS
    a.by(0xA9, 0x00, 0xAA)                             # LDA #0  TAX
    a.eti('lim'); a.by(0x95, 0x00, 0xE8); a.rel(0xD0, 'lim')   # STA $00,X  INX  BNE: TIA y RAM a cero
    a.w(0x4C, 0xFFE0)                                  # JMP al trampolin del banco 0
    a.eti('inicio')
    lda(0x84); sta(COLUBK); lda(0x1E); sta(COLUP0); lda(0xC6); sta(COLUPF)
    lda(0x10); sta(PF0); lda(0xFF); sta(GRP0); lda(0x02); sta(ENABL)
    lda(4); sta(AUDC0); lda(10); sta(AUDF0); lda(8); sta(AUDV0)
    a.eti('cuadro')
    lda(2); sta(WSYNC); sta(VSYNC); sta(WSYNC); sta(WSYNC); sta(WSYNC); lda(0); sta(VSYNC)
    lda(2); sta(VBLANK)
    lda(44); a.w(0x8D, 0x0296)                         # STA TIM64T: 44 x 64 ciclos (pasa por cero en la linea 39)
    sta(WSYNC); sta(RESBL)                             # la bola, en el borrado horizontal (x = 2)
    a.by(0xA2, 4); a.eti('esp'); a.by(0xCA); a.rel(0xD0, 'esp')   # LDX #4 / DEX BNE: 19 ciclos
    sta(RESP0)                                         # escrita al final del ciclo 27: x = 18
    a.by(0xA5, CXBLPF, 0x85, 0x81)                     # LDA CXBLPF  STA $81
    a.by(0xA5, INPT4, 0x85, 0x82)                      # LDA INPT4   STA $82
    a.w(0xAD, 0x0280); a.by(0x85, 0x83)                # LDA SWCHA   STA $83
    a.by(0xE6, 0x84)                                   # INC $84
    sta(CXCLR)
    a.eti('tim'); a.w(0xAD, 0x0284); a.rel(0xD0, 'tim')   # LDA INTIM / BNE
    sta(WSYNC); lda(0); sta(VBLANK)
    a.by(0xA0, 192); a.eti('vis'); sta(WSYNC); a.by(0x88); a.rel(0xD0, 'vis')
    lda(2); sta(VBLANK)
    a.by(0xA2, 29); a.eti('ov'); sta(WSYNC); a.by(0xCA); a.rel(0xD0, 'ov')
    a.jmp('cuadro')
    b = a.fin()
    rom = bytearray(b'\xEA' * 4096); rom[:len(b)] = b
    rom[0xFE0:0xFE3] = bytes([0xAD, 0xF8, 0x1F])        # LDA $1FF8: al banco 0
    i = a.et['inicio']; rom[0xFEA:0xFED] = bytes([0x4C, i & 0xFF, i >> 8])   # (vuelve aqui) JMP inicio
    rom[0xFF3:0xFF6] = bytes([0x4C, 0x00, 0xF0])
    rom[0xFFC:0xFFE] = bytes([0x00, 0xF0])
    return rom

def banco0():
    rom = bytearray(4096)
    rom[0xFE3:0xFEA] = bytes([0xA9, 0x42, 0x85, 0x80, 0xAD, 0xF9, 0x1F])   # LDA #$42  STA $80  LDA $1FF9 (al banco 1)
    rom[0xFF0:0xFF3] = bytes([0xAD, 0xF9, 0x1F])                           # si se arranca aqui, al banco 1
    rom[0xFFC:0xFFE] = bytes([0xF0, 0xFF])
    return rom

if __name__ == '__main__':
    open(sys.argv[1], 'wb').write(bytes(banco0() + banco1()))
