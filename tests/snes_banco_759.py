#!/usr/bin/env python3
"""SOMA_759_BANCO_SNES: genera una ROM de Super Nintendo "pesada", parecida en carga a un juego de verdad, para medir lo que cuesta
emular cada cuadro (tests/banco_emu_759.c). El cartucho de la prueba 380 apenas pinta un bloque y un sprite y la CPU duerme con WAI:
no sirve para medir. Este:
  - modo 1 con BG1 y BG2 (4 bpp) y BG3 (2 bpp) llenos de casillas distintas, los tres desplazandose cada cuadro a distinta velocidad;
  - 128 sprites de 16x16 repartidos por toda la pantalla (unos 9 por linea) que se mueven, con la OAM copiada por DMA en cada NMI;
  - suma de colores (BG3 en la pantalla secundaria) y una HDMA que cambia el color fijo cada 8 lineas;
  - la CPU nunca duerme: mueve los sprites y despues espera la NMI leyendo la memoria, como hacen los juegos;
  - el SPC700 toca las 8 voces a la vez con una muestra BRR en bucle, eco con 8 KB de memoria y filtro FIR, y su programa da
    vueltas sin parar cambiando el tono de la voz 0 con el temporizador (como un controlador de musica).
Uso: python3 tests/snes_banco_759.py salida.sfc
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import snes_rom_380 as base                                   # el ensamblador 65816 minimo

base.OPS.update({
    'INC': dict(base.OPS['INC'], absx=0xFE), 'ADC': dict(base.OPS['ADC'], absx=0x7D),
    'LDA': dict(base.OPS['LDA'], absx=0xBD), 'STA': dict(base.OPS['STA'], absx=0x9D),
    'ASL': {'acc': 0x0A}, 'LSR': {'acc': 0x4A},
})

PROG = r"""
.org $8000
reset:  SEI
        CLC
        XCE
        REP #$38
.a16
.i16
        LDX #$1FFF
        TXS
        SEP #$20
.a8
        LDA #$80
        STA $2100
        STZ $4200
        STZ $420C
; ---- paleta entera (512 bytes) por DMA
        STZ $2121
        LDA #$02            ; DMA 0: un registro dos veces ($2122)
        STA $4300
        LDA #$22
        STA $4301
        LDX #paleta
        STX $4302
        STZ $4304
        LDX #512
        STX $4305
        LDA #$01
        STA $420B
; ---- VRAM: casillas de 4 bpp en $1000 (BG1 y BG2), de 2 bpp en $2000 (BG3) y de los sprites en $6000
        LDA #$80
        STA $2115
        LDA #$01
        STA $4300
        LDA #$18
        STA $4301
        LDX #$1000
        STX $2116
        LDX #casillas
        STX $4302
        LDX #1024
        STX $4305
        LDA #$01
        STA $420B
        LDX #$2000
        STX $2116
        LDX #casillas
        STX $4302
        LDX #512
        STX $4305
        LDA #$01
        STA $420B
        LDX #$6000
        STX $2116
        LDX #casillas
        STX $4302
        LDX #1024
        STX $4305
        LDA #$01
        STA $420B
; ---- los tres mapas (32x32, 2 KB cada uno) desde la misma tabla
        LDX #$0400
        STX $2116
        LDX #mapa
        STX $4302
        LDX #2048
        STX $4305
        LDA #$01
        STA $420B
        LDX #$0800
        STX $2116
        LDX #mapa
        STX $4302
        LDX #2048
        STX $4305
        LDA #$01
        STA $420B
        LDX #$0C00
        STX $2116
        LDX #mapa
        STX $4302
        LDX #2048
        STX $4305
        LDA #$01
        STA $420B
; ---- la OAM en la WRAM ($0200, 544 bytes) desde la tabla de la ROM
        LDX #0
copoam: LDA oam,X
        STA $0200,X
        INX
        CPX #544
        BNE copoam
; ---- modo 1, mapas y casillas, sprites de 16x16 en $6000, BG1+BG2+sprites delante, BG3 detras, suma de colores
        LDA #$01
        STA $2105
        LDA #$04
        STA $2107
        LDA #$08
        STA $2108
        LDA #$0C
        STA $2109
        LDA #$11
        STA $210B
        LDA #$02
        STA $210C
        LDA #$03
        STA $2101
        LDA #$13
        STA $212C
        LDA #$04
        STA $212D
        LDA #$02
        STA $2130
        LDA #$03
        STA $2131
; ---- HDMA 1: el color fijo cambia cada 8 lineas ($2132)
        STZ $4310
        LDA #$32
        STA $4311
        LDX #tabla
        STX $4312
        STZ $4314
        LDA #$02
        STA $420C
; ---- el APU: subir el programa a $0200 y saltar a $0400 (protocolo de la ROM de arranque)
        REP #$20
.a16
espaa:  LDA $2140
        CMP #$BBAA
        BNE espaa
        LDA #$0200
        STA $2142
        SEP #$20
.a8
        LDA #$01
        STA $2141
        LDA #$CC
        STA $2140
espcc:  CMP $2140
        BNE espcc
        LDX #0
subir:  LDA spc,X
        STA $2141
        TXA
        STA $2140
espx:   CMP $2140
        BNE espx
        INX
        CPX #spc_fin-spc
        BNE subir
        REP #$20
.a16
        LDA #$0400
        STA $2142
        SEP #$20
.a8
        STZ $2141
        TXA
        INC A
        INC A
        STA $2140
espj:   CMP $2140
        BNE espj
esp5a:  LDA $2140
        CMP #$5A
        BNE esp5a
; ---- encender: NMI y lectura automatica de los mandos
        STZ $0010
        STZ $0011
        LDA #$0F
        STA $2100
        LDA #$81
        STA $4200
        CLI
; ---- el bucle del juego: mover los 128 sprites y esperar la NMI sin dormir
bucle:  LDX #0
mueve:  INC $0200,X
        LDA $0201,X
        CLC
        ADC #1
        STA $0201,X
        INX
        INX
        INX
        INX
        CPX #512
        BNE mueve
        LDA $0010
espnmi: CMP $0010
        BEQ espnmi
        JMP bucle

nmi:    REP #$30
.a16
.i16
        PHA
        PHX
        SEP #$20
.a8
        LDA $4210
        INC $0010
; ---- la OAM por DMA desde la WRAM
        STZ $2102
        STZ $2103
        STZ $4300
        LDA #$04
        STA $4301
        LDX #$0200
        STX $4302
        STZ $4304
        LDX #544
        STX $4305
        LDA #$01
        STA $420B
; ---- desplazar los tres planos a distinta velocidad
        LDA $0010
        STA $210D
        STZ $210D
        STA $210E
        STZ $210E
        ASL A
        STA $210F
        STZ $210F
        LSR A
        LSR A
        STA $2111
        STZ $2111
        STA $2112
        STZ $2112
        REP #$30
.a16
        PLX
        PLA
        RTI
nada:   RTI

tabla:  .db 8,$E0, 8,$E2, 8,$E4, 8,$E6, 8,$E8, 8,$EA, 8,$EC, 8,$EE, 8,$F0, 8,$F2, 8,$F4, 8,$F6, 8,$F8, 8,$FA
        .db 8,$FC, 8,$FE, 8,$FC, 8,$FA, 8,$F8, 8,$F6, 8,$F4, 8,$F2, 8,$F0, 8,$EE, 8,$EC, 8,$EA, 8,$E8, 8,$E6, 0
@DATOS@
spc:    .spc
spc_fin:
"""


def db(etiqueta, datos):
    """lineas .db de 16 bytes con una etiqueta delante"""
    out = []
    for i in range(0, len(datos), 16):
        out.append(('%-8s' % (etiqueta + ':' if i == 0 else '')) + '.db ' + ','.join('$%02X' % b for b in datos[i:i + 16]))
    return '\n'.join(out)


def datos():
    paleta = bytearray()
    for i in range(256):                                          # 15 bits BGR, colores muy distintos entre si
        r, g, b = (i * 7) & 31, (i * 13 + 5) & 31, (i * 3 + 11) & 31
        c = r | g << 5 | b << 10
        paleta += bytes((c & 0xFF, c >> 8))
    casillas = bytearray()
    for t in range(32):                                           # 32 casillas de 4 bpp, cada una con su dibujo
        for y in range(8):
            for plano in range(2):
                casillas.append(((0x55 << (y & 1)) ^ (t * 37 + y * 11 + plano * 91)) & 0xFF)
        for y in range(8):
            for plano in range(2):
                casillas.append((t * 53 + y * 29 + plano * 17) & 0xFF)
    mapa = bytearray()
    for i in range(32 * 32):                                      # casilla 1..15, paleta 0..7, a veces volteada
        t = (i * 7 + i // 32) % 15 + 1
        mapa += bytes((t, ((i % 8) << 2) | (0x40 if i % 5 == 0 else 0)))
    oam = bytearray()
    for i in range(128):                                          # x, y, casilla, atributos (prioridad 2, paleta i % 8)
        oam += bytes(((i * 29) & 0xFF, (i * 7) % 224, (i * 2) & 0x1E, 0x20 | ((i % 8) << 1)))
    oam += bytes((0xAA,) * 32)                                    # todos grandes (16x16), x < 256
    return '\n'.join((db('paleta', paleta), db('casillas', casillas), db('mapa', mapa), db('oam', oam)))


def bloque_spc():
    """se sube a $0200: directorio en $0200, muestra BRR en $0300, programa en $0400; el eco va en $8000-$9FFF"""
    b = bytearray(0x200 + 0x100)
    b[0:4] = bytes((0x00, 0x03, 0x00, 0x03))
    brr = bytearray()
    for k in range(8):                                            # 8 bloques: un diente de sierra con algo de ruido, en bucle
        fin = 0x03 if k == 7 else 0x00
        brr.append(0xB0 | fin)                                    # rango 11, filtro 0
        for j in range(8):
            a = (k * 16 + j * 2) % 16 - 8
            c = (k * 16 + j * 2 + 1) % 16 - 8
            brr.append(((a & 15) << 4) | (c & 15))
    b[0x100:0x100 + len(brr)] = brr
    p = bytearray()
    def dsp(r, v): p.extend((0x8F, r, 0xF2, 0x8F, v, 0xF3))
    dsp(0x6C, 0x20)                                               # FLG: mudo apagado, eco sin escribir mientras se prepara
    dsp(0x5D, 0x02)                                               # DIR
    for v in range(8):
        tono = 0x0400 + v * 0x0180
        dsp(v << 4 | 0, 0x30); dsp(v << 4 | 1, 0x30)
        dsp(v << 4 | 2, tono & 0xFF); dsp(v << 4 | 3, tono >> 8)
        dsp(v << 4 | 4, 0x00); dsp(v << 4 | 5, 0xFF); dsp(v << 4 | 6, 0xE0)
    dsp(0x0C, 0x7F); dsp(0x1C, 0x7F); dsp(0x2C, 0x40); dsp(0x3C, 0x40)
    dsp(0x6D, 0x80); dsp(0x7D, 0x04); dsp(0x0D, 0x40); dsp(0x4D, 0xFF)
    for k, c in enumerate((0x7F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00)):
        dsp(k << 4 | 0x0F, c)
    dsp(0x6C, 0x00)                                               # eco escribiendo
    dsp(0x4C, 0xFF)                                               # las 8 voces a la vez
    p.extend((0x8F, 0x40, 0xFA))                                  # temporizador 0: 8 kHz / 64
    p.extend((0x8F, 0x01, 0xF1))
    p.extend((0x8F, 0x00, 0x10))
    p.extend((0x8F, 0x5A, 0xF4))                                  # listo
    bucle = len(p)
    p.extend((0xE4, 0xFD))                                        # MOV A,$FD
    p.extend((0xF0, 0xFC))                                        # BEQ bucle
    p.extend((0x60, 0x84, 0x10, 0xC4, 0x10))                      # CLRC / ADC A,$10 / MOV $10,A
    p.extend((0x8F, 0x02, 0xF2, 0xC4, 0xF3))                      # MOV $F2,#$02 / MOV $F3,A (el tono de la voz 0)
    p.extend((0xC4, 0xF5))                                        # MOV $F5,A
    off = bucle - (len(p) + 2)
    p.extend((0x2F, off & 0xFF))
    b[0x200:0x200 + len(p)] = p
    return bytes(b[:0x200 + len(p)])


def main():
    codigo, etq = base.ensambla(PROG.replace('@DATOS@', datos()), bloque_spc())
    rom = bytearray(b'\xFF' * 0x8000)
    assert len(codigo) < 0x7FB0, len(codigo)
    rom[:len(codigo)] = codigo
    h = 0x7FC0
    rom[h:h + 21] = b'SOMA BANCO SNES      '
    rom[h + 0x15] = 0x20; rom[h + 0x16] = 0x00; rom[h + 0x17] = 0x08; rom[h + 0x18] = 0x00; rom[h + 0x19] = 0x01
    rom[h + 0x1A] = 0x33; rom[h + 0x1B] = 0x00
    def vec(off, et): rom[off] = etq[et] & 0xFF; rom[off + 1] = etq[et] >> 8
    for off in (0x7FE4, 0x7FE6, 0x7FE8, 0x7FEE, 0x7FF4, 0x7FF8, 0x7FFA, 0x7FFE): vec(off, 'nada')
    vec(0x7FEA, 'nmi'); vec(0x7FFC, 'reset')
    rom[h + 0x1C:h + 0x20] = bytes((0xFF, 0xFF, 0x00, 0x00))
    suma = sum(rom) & 0xFFFF
    rom[h + 0x1C] = (suma ^ 0xFFFF) & 0xFF; rom[h + 0x1D] = (suma ^ 0xFFFF) >> 8
    rom[h + 0x1E] = suma & 0xFF; rom[h + 0x1F] = suma >> 8
    with open(sys.argv[1], 'wb') as f:
        f.write(rom)


if __name__ == '__main__':
    main()
