#!/usr/bin/env python3
"""SOMA_380_SNES: genera una ROM de Super Nintendo de prueba (LoROM de 32 KB con 2 KB de memoria con pila) con un ensamblador
65816 minimo. La ROM:
  - pasa a modo nativo, copia por DMA un patron y borra el mapa, pone el bloque de fondo blanco y un sprite rojo encima;
  - pone una HDMA que cambia el color fijo a mitad de pantalla (con la suma de colores sobre el fondo);
  - multiplica y divide con los registros de la CPU;
  - sube por el protocolo de la ROM de arranque del APU un programa de SPC700 que toca una onda cuadrada de 500 Hz y cuenta
    con el temporizador 0, y lee su cuenta por los puertos;
  - cuenta las NMI y las IRQ de linea, copia el mando de la lectura automatica y escribe en la memoria del cartucho.
tests/test_snes_380.c la juega y lo comprueba todo.

Uso: python3 tests/snes_rom_380.py salida.sfc
"""
import sys

# ---------------------------------------------------------------- 65816
OPS = {
    'ADC': {'imm': 0x69, 'dp': 0x65, 'abs': 0x6D}, 'AND': {'imm': 0x29}, 'ORA': {'imm': 0x09},
    'BIT': {'abs': 0x2C}, 'CMP': {'imm': 0xC9, 'dp': 0xC5, 'abs': 0xCD}, 'CPX': {'imm': 0xE0}, 'CPY': {'imm': 0xC0},
    'LDA': {'imm': 0xA9, 'dp': 0xA5, 'abs': 0xAD, 'long': 0xAF, 'absx': 0xBD, 'absy': 0xB9},
    'LDX': {'imm': 0xA2, 'abs': 0xAE}, 'LDY': {'imm': 0xA0, 'abs': 0xAC},
    'STA': {'dp': 0x85, 'abs': 0x8D, 'long': 0x8F, 'absx': 0x9D, 'longx': 0x9F},
    'STX': {'abs': 0x8E}, 'STY': {'abs': 0x8C}, 'STZ': {'dp': 0x64, 'abs': 0x9C},
    'INC': {'dp': 0xE6, 'abs': 0xEE, 'acc': 0x1A}, 'DEC': {'dp': 0xC6},
    'JMP': {'abs': 0x4C}, 'JSR': {'abs': 0x20},
    'BNE': {'rel': 0xD0}, 'BEQ': {'rel': 0xF0}, 'BPL': {'rel': 0x10}, 'BMI': {'rel': 0x30}, 'BRA': {'rel': 0x80},
    'BCC': {'rel': 0x90}, 'BCS': {'rel': 0xB0},
    'REP': {'imm8': 0xC2}, 'SEP': {'imm8': 0xE2},
    'SEI': {'imp': 0x78}, 'CLI': {'imp': 0x58}, 'CLC': {'imp': 0x18}, 'SEC': {'imp': 0x38}, 'XCE': {'imp': 0xFB},
    'TXS': {'imp': 0x9A}, 'TAX': {'imp': 0xAA}, 'TAY': {'imp': 0xA8}, 'TXA': {'imp': 0x8A}, 'TYA': {'imp': 0x98},
    'INX': {'imp': 0xE8}, 'INY': {'imp': 0xC8}, 'DEX': {'imp': 0xCA}, 'DEY': {'imp': 0x88},
    'PHA': {'imp': 0x48}, 'PLA': {'imp': 0x68}, 'PHP': {'imp': 0x08}, 'PLP': {'imp': 0x28},
    'PHX': {'imp': 0xDA}, 'PLX': {'imp': 0xFA}, 'RTI': {'imp': 0x40}, 'RTS': {'imp': 0x60}, 'NOP': {'imp': 0xEA},
    'WAI': {'imp': 0xCB}, 'XBA': {'imp': 0xEB},
}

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
        STA $2100           ; pantalla apagada
        STZ $4200
        STZ $420C
; ---- paleta: 0 negro, 1 blanco, 129 rojo
        STZ $2121
        STZ $2122
        STZ $2122
        LDA #$FF
        STA $2122
        LDA #$7F
        STA $2122
        LDA #$81
        STA $2121
        LDA #$1F
        STA $2122
        STZ $2122
; ---- VRAM: el patron 1 (4 bpp) por DMA desde la ROM a la palabra $0010
        LDA #$80
        STA $2115
        LDX #$0010
        STX $2116
        LDA #$01            ; DMA 0: 2 registros ($2118/$2119), de A a B
        STA $4300
        LDA #$18
        STA $4301
        LDX #patron
        STX $4302
        STZ $4304
        LDX #32
        STX $4305
        LDA #$01
        STA $420B
; ---- el mapa de BG1 en la palabra $0400: todo 0 (DMA con origen fijo) y el bloque en la fila 15, columna 16
        LDX #$0400
        STX $2116
        LDA #$09            ; origen fijo
        STA $4300
        LDX #cero
        STX $4302
        LDX #$0800
        STX $4305
        LDA #$01
        STA $420B
        LDX #$05F0
        STX $2116
        LDA #$01
        STA $2118
        STZ $2119
; ---- OAM: todos fuera (Y = 240) y el sprite 0 en (132, 119), patron 1, prioridad 3
        STZ $2102
        STZ $2103
        LDX #0
oam:    STZ $2104
        LDA #$F0
        STA $2104
        STZ $2104
        STZ $2104
        INX
        CPX #128
        BNE oam
        LDX #32
oamh:   STZ $2104
        DEX
        BNE oamh
        STZ $2102
        STZ $2103
        LDA #132
        STA $2104
        LDA #119
        STA $2104
        LDA #$01
        STA $2104
        LDA #$30
        STA $2104
; ---- modo 1, BG1 y sprites, suma del color fijo al fondo
        LDA #$01
        STA $2105
        LDA #$04
        STA $2107           ; mapa de BG1 en $0400
        STZ $210B
        STZ $2101           ; sprites: 8x8 y 16x16, patrones en 0
        LDA #$11
        STA $212C
        STZ $2130
        LDA #$20
        STA $2131           ; suma sobre el fondo
        LDA #$E0
        STA $2132           ; color fijo negro
; ---- HDMA 1: 64 lineas sin color fijo y despues azul ($2132)
        STZ $4310
        LDA #$32
        STA $4311
        LDX #tabla
        STX $4312
        STZ $4314
        LDA #$02
        STA $420C
; ---- multiplicar y dividir
        LDA #13
        STA $4202
        LDA #11
        STA $4203
        NOP
        NOP
        NOP
        NOP
        LDX $4216
        STX $0020
        LDX #1000
        STX $4204
        LDA #7
        STA $4206
        NOP
        NOP
        NOP
        NOP
        NOP
        NOP
        NOP
        NOP
        LDX $4214
        STX $0022
        LDX $4216
        STX $0024
; ---- memoria del cartucho
        LDA #$A5
        STA $700000
        LDA #$5A
        STA $700001
; ---- el APU: esperar $AA $BB, subir el bloque a $0200 y saltar a $0400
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
; ---- encender: NMI, IRQ en la linea 100 y lectura automatica de los mandos
        LDA #100
        STA $4209
        STZ $420A
        STZ $0010
        STZ $0011
        STZ $0030
        LDA #$0F
        STA $2100
        LDA #$A1
        STA $4200
        CLI
bucle:  WAI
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
        LDA $2141
        STA $0040
        LDA $4219
        STA $0013
        LDA $4218
        STA $0012
        REP #$30
.a16
        PLX
        PLA
        RTI
irq:    REP #$20
        PHA
        SEP #$20
.a8
        LDA $4211
        INC $0030
        REP #$20
.a16
        PLA
        RTI
nada:   RTI

patron: .db $FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00
        .db $00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00,$00
cero:   .db $00,$00
tabla:  .db 64,$E0, 1,$9F, 0
spc:    .spc
spc_fin:
"""

# ---------------------------------------------------------------- SPC700: el bloque que se sube a $0200
def bloque_spc():
    b = bytearray(0x400 - 0x200 + 0x80)
    b[0:4] = bytes((0x00, 0x03, 0x00, 0x03))                 # directorio: muestra 0 en $0300, bucle en $0300
    # BRR en $0300: un bloque con fin y bucle, rango 11: 8 muestras altas y 8 bajas (onda cuadrada de 16 muestras)
    b[0x100:0x109] = bytes((0xB3, 0x77, 0x77, 0x77, 0x77, 0x99, 0x99, 0x99, 0x99))
    p = bytearray()
    def dsp(r, v): p.extend((0x8F, r, 0xF2, 0x8F, v, 0xF3))   # MOV $F2,#r / MOV $F3,#v
    dsp(0x5D, 0x02); dsp(0x00, 0x7F); dsp(0x01, 0x7F); dsp(0x02, 0x00); dsp(0x03, 0x04); dsp(0x04, 0x00)
    dsp(0x05, 0x00); dsp(0x07, 0x7F); dsp(0x0C, 0x7F); dsp(0x1C, 0x7F); dsp(0x6C, 0x20); dsp(0x4C, 0x01)
    p.extend((0x8F, 0x80, 0xFA))                                # MOV $FA,#$80  (temporizador 0: 8 kHz / 128)
    p.extend((0x8F, 0x01, 0xF1))                                # MOV $F1,#$01
    p.extend((0x8F, 0x00, 0x10))                                # MOV $10,#$00
    p.extend((0x8F, 0x5A, 0xF4))                                # MOV $F4,#$5A  (listo)
    bucle = len(p)
    p.extend((0xE4, 0xFD))                                      # MOV A,$FD
    p.extend((0xF0, 0xFC))                                      # BEQ bucle
    p.extend((0x60,))                                           # CLRC
    p.extend((0x84, 0x10))                                      # ADC A,$10
    p.extend((0xC4, 0x10))                                      # MOV $10,A
    p.extend((0xC4, 0xF5))                                      # MOV $F5,A
    off = bucle - (len(p) + 2)
    p.extend((0x2F, off & 0xFF))                                # BRA bucle
    b[0x200:0x200 + len(p)] = p
    return bytes(b[:0x200 + len(p)])


def ensambla(src, spc):
    lineas = []
    for l in src.splitlines():
        l = l.split(';')[0].rstrip()
        if not l.strip():
            continue
        et = None
        if not l[0].isspace() and not l.startswith('.'):
            et, _, l = l.partition(':')
        partes = l.split(None, 1)
        mn = partes[0] if partes else None
        arg = partes[1].strip() if len(partes) > 1 else ''
        lineas.append((et, mn, arg))

    def valor(s, etq):
        s = s.strip()
        if '-' in s[1:]:
            a, b = s.rsplit('-', 1)
            return valor(a, etq) - valor(b, etq)
        if s.startswith('$'):
            return int(s[1:], 16)
        if s[0].isdigit():
            return int(s)
        return etq[s]

    def modo(mn, arg, a8, i8):
        tabla = OPS[mn]
        if not arg:
            return 'imp' if 'imp' in tabla else 'acc'
        if arg == 'A':
            return 'acc'
        if 'rel' in tabla:
            return 'rel'
        if 'imm8' in tabla:
            return 'imm8'
        if arg.startswith('#'):
            return 'imm'
        if arg.endswith(',X'):
            base = arg[:-2]
            return 'longx' if base.startswith('$') and len(base) == 7 else 'absx'
        if arg.endswith(',Y'):
            return 'absy'
        if arg.startswith('$') and len(arg) == 7:
            return 'long'
        if arg.startswith('$') and len(arg) <= 3 and 'dp' in tabla:
            return 'dp'
        return 'abs'

    def tam(mn, m, a8, i8):
        if m == 'imm':
            x = mn in ('LDX', 'LDY', 'CPX', 'CPY')
            return 2 if (i8 if x else a8) else 3
        return {'imm8': 2, 'dp': 2, 'abs': 3, 'absx': 3, 'absy': 3, 'long': 4, 'longx': 4, 'rel': 2, 'imp': 1, 'acc': 1}[m]

    def pasada(etq, emite):
        pc = 0x8000; a8 = i8 = True; out = bytearray()
        for et, mn, arg in lineas:
            if et:
                etq[et] = pc
            if not mn:
                continue
            if mn == '.org':
                pc = valor(arg, etq) if emite else int(arg[1:], 16); continue
            if mn in ('.a8', '.a16'):
                a8 = mn == '.a8'; continue
            if mn in ('.i8', '.i16'):
                i8 = mn == '.i8'; continue
            if mn == '.db':
                vals = [valor(v, etq) if emite else 0 for v in arg.split(',')]
                out += bytes(v & 0xFF for v in vals); pc += len(vals); continue
            if mn == '.spc':
                out += spc; pc += len(spc); continue
            m = modo(mn, arg, a8, i8); n = tam(mn, m, a8, i8)
            if emite:
                out.append(OPS[mn][m] if m not in ('imm8',) else OPS[mn]['imm8'])
                if m == 'rel':
                    d = valor(arg, etq) - (pc + 2); assert -128 <= d <= 127, (arg, d); out.append(d & 0xFF)
                elif n > 1:
                    v = valor(arg.lstrip('#').replace(',X', '').replace(',Y', ''), etq)
                    for k in range(n - 1):
                        out.append((v >> (8 * k)) & 0xFF)
            pc += n
        return out

    etq = {}
    pasada(etq, False)
    return pasada(etq, True), etq


def main():
    spc = bloque_spc()
    codigo, etq = ensambla(PROG, spc)
    rom = bytearray(b'\xFF' * 0x8000)
    rom[:len(codigo)] = codigo
    assert len(codigo) < 0x7FB0, len(codigo)
    h = 0x7FC0
    rom[h:h + 21] = b'SOMA PRUEBA SNES     '
    rom[h + 0x15] = 0x20; rom[h + 0x16] = 0x02; rom[h + 0x17] = 0x08; rom[h + 0x18] = 0x01; rom[h + 0x19] = 0x01
    rom[h + 0x1A] = 0x33; rom[h + 0x1B] = 0x00
    def vec(off, et): rom[off] = etq[et] & 0xFF; rom[off + 1] = etq[et] >> 8
    for off in (0x7FE4, 0x7FE6, 0x7FE8, 0x7FF4, 0x7FF8, 0x7FFE): vec(off, 'nada')
    vec(0x7FEA, 'nmi'); vec(0x7FEE, 'irq'); vec(0x7FFC, 'reset'); vec(0x7FFA, 'nada')
    rom[h + 0x1C:h + 0x20] = bytes((0xFF, 0xFF, 0x00, 0x00))
    suma = sum(rom) & 0xFFFF
    rom[h + 0x1C] = (suma ^ 0xFFFF) & 0xFF; rom[h + 0x1D] = (suma ^ 0xFFFF) >> 8
    rom[h + 0x1E] = suma & 0xFF; rom[h + 0x1F] = suma >> 8
    with open(sys.argv[1], 'wb') as f:
        f.write(rom)


if __name__ == '__main__':
    main()
