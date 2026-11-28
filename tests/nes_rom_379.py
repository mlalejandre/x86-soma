#!/usr/bin/env python3
"""SOMA_379_NES: genera una ROM de NES de prueba (mapeador 0, 32 KB de PRG, CHR en RAM, con pila) con un
ensamblador 6502 minimo. La ROM pinta un bloque de fondo blanco y un sprite rojo que lo pisa (impacto del
sprite 0), cuenta las NMI, lee el mando, toca un La de 440 Hz con el primer pulso y escribe en la RAM del
cartucho. tests/test_nes_379.c la juega y lo comprueba todo.

Uso: python3 tests/nes_rom_379.py salida.nes
"""
import sys

OPS = {  # mnemonico -> {modo: codigo}
    'LDA': {'imm': 0xA9, 'zp': 0xA5, 'abs': 0xAD, 'absx': 0xBD, 'absy': 0xB9},
    'LDX': {'imm': 0xA2, 'zp': 0xA6, 'abs': 0xAE},
    'LDY': {'imm': 0xA0, 'zp': 0xA4, 'abs': 0xAC},
    'STA': {'zp': 0x85, 'abs': 0x8D, 'absx': 0x9D, 'absy': 0x99},
    'STX': {'zp': 0x86, 'abs': 0x8E}, 'STY': {'zp': 0x84, 'abs': 0x8C},
    'INC': {'zp': 0xE6, 'abs': 0xEE}, 'DEC': {'zp': 0xC6, 'abs': 0xCE},
    'ROL': {'zp': 0x26, 'acc': 0x2A}, 'LSR': {'zp': 0x46, 'acc': 0x4A},
    'AND': {'imm': 0x29, 'zp': 0x25}, 'ORA': {'imm': 0x09, 'zp': 0x05},
    'CMP': {'imm': 0xC9, 'zp': 0xC5}, 'CPX': {'imm': 0xE0}, 'CPY': {'imm': 0xC0},
    'BIT': {'zp': 0x24, 'abs': 0x2C},
    'JMP': {'abs': 0x4C}, 'JSR': {'abs': 0x20},
    'BPL': {'rel': 0x10}, 'BMI': {'rel': 0x30}, 'BNE': {'rel': 0xD0}, 'BEQ': {'rel': 0xF0},
    'BCC': {'rel': 0x90}, 'BCS': {'rel': 0xB0}, 'BVC': {'rel': 0x50}, 'BVS': {'rel': 0x70},
    'SEI': {'imp': 0x78}, 'CLI': {'imp': 0x58}, 'CLD': {'imp': 0xD8}, 'TXS': {'imp': 0x9A}, 'RTI': {'imp': 0x40},
    'RTS': {'imp': 0x60}, 'INX': {'imp': 0xE8}, 'INY': {'imp': 0xC8}, 'DEX': {'imp': 0xCA}, 'DEY': {'imp': 0x88},
    'TXA': {'imp': 0x8A}, 'TAX': {'imp': 0xAA}, 'PHA': {'imp': 0x48}, 'PLA': {'imp': 0x68}, 'NOP': {'imp': 0xEA},
}
TAM = {'imm': 2, 'zp': 2, 'abs': 3, 'absx': 3, 'absy': 3, 'rel': 2, 'imp': 1, 'acc': 1}

PROG = r"""
reset:  SEI
        CLD
        LDX #$FF
        TXS
        LDA #$00
        STA $2000
        STA $2001
        STA $4010
        LDA #$40
        STA $4017
v1:     BIT $2002
        BPL v1
v2:     BIT $2002
        BPL v2
; paleta: fondo negro, color 1 blanco; sprites color 1 rojo
        LDA #$3F
        STA $2006
        LDA #$00
        STA $2006
        LDA #$0F
        STA $2007
        LDA #$30
        STA $2007
        LDA #$3F
        STA $2006
        LDA #$11
        STA $2006
        LDA #$16
        STA $2007
; patron 1 (CHR en RAM, $0010): plano 0 lleno, plano 1 vacio
        LDA #$00
        STA $2006
        LDA #$10
        STA $2006
        LDX #8
        LDA #$FF
p0:     STA $2007
        DEX
        BNE p0
        LDX #8
        LDA #$00
p1:     STA $2007
        DEX
        BNE p1
; tabla de nombres $2000: todo 0 (4 x 256)
        LDA #$20
        STA $2006
        LDA #$00
        STA $2006
        LDY #4
        LDX #0
n0:     STA $2007
        INX
        BNE n0
        DEY
        BNE n0
; el bloque: fila 15, columna 16 -> $2000 + 15*32 + 16 = $21F0
        LDA #$21
        STA $2006
        LDA #$F0
        STA $2006
        LDA #$01
        STA $2007
; OAM en $0200: todo fuera ($FF) y el sprite 0 en (132, 120)
        LDX #0
        LDA #$FF
o0:     STA $0200,X
        INX
        BNE o0
        LDA #119
        STA $0200
        LDA #$01
        STA $0201
        LDA #$00
        STA $0202
        LDA #132
        STA $0203
; sonido: pulso 1, ciclo 50 %, volumen fijo 15, periodo 253 -> 1789773 / (16 * 254) = 440,4 Hz
        LDA #$01
        STA $4015
        LDA #$BF
        STA $4000
        LDA #$08
        STA $4001
        LDA #$FD
        STA $4002
        LDA #$00
        STA $4003
; RAM del cartucho (con pila)
        LDA #$A5
        STA $6000
        LDA #$5A
        STA $6001
; variables
        LDA #$00
        STA $10
        STA $11
        STA $12
; desplazamiento 0 y encender
        LDA #$00
        STA $2005
        STA $2005
        LDA #$80
        STA $2000
        LDA #$1E
        STA $2001
bucle:  LDA $10
esp:    CMP $10
        BEQ esp
; el mando 1: A queda en el bit 7, B en el 6... la derecha en el 0
        LDA #$01
        STA $4016
        LDA #$00
        STA $4016
        LDX #8
m0:     LDA $4016
        LSR A
        ROL $11
        DEX
        BNE m0
        LDA $11
        STA $6002
; impacto del sprite 0: primero esperar a que se borre (fin de vblank) y luego a que llegue
h0:     BIT $2002
        BVS h0
        LDX #0
        LDY #12
h1:     BIT $2002
        BVS si
        INX
        BNE h1
        DEY
        BNE h1
        JMP bucle
si:     INC $12
        LDA $12
        STA $6003
        JMP bucle
nmi:    PHA
        LDA #$00
        STA $2003
        LDA #$02
        STA $4014
        INC $10
        PLA
        RTI
irq:    RTI
"""


def ensambla(src, org):
    lineas = []
    for l in src.splitlines():
        l = l.split(';')[0].rstrip()
        if not l.strip():
            continue
        et = None
        if not l[0].isspace():
            et, _, l = l.partition(':')
        partes = l.split(None, 1)
        mn = partes[0].upper() if partes else None
        arg = partes[1].strip() if len(partes) > 1 else ''
        lineas.append((et, mn, arg))

    def modo(mn, arg):
        if not arg:
            return 'imp' if 'imp' in OPS[mn] else 'acc'
        if arg == 'A':
            return 'acc'
        if 'rel' in OPS[mn]:
            return 'rel'
        if arg.startswith('#'):
            return 'imm'
        if arg.endswith(',X'):
            return 'absx'
        if arg.endswith(',Y'):
            return 'absy'
        if mn in ('JMP', 'JSR'):
            return 'abs'
        if arg.startswith('$') and len(arg) <= 3 and 'zp' in OPS[mn]:
            return 'zp'
        return 'abs'

    def num(s, et):
        s = s.lstrip('#').replace(',X', '').replace(',Y', '')
        if s.startswith('$'):
            return int(s[1:], 16)
        if s[0].isdigit():
            return int(s)
        return et[s]

    etq, pc = {}, org
    for et, mn, arg in lineas:          # primera pasada: direcciones
        if et:
            etq[et] = pc
        if mn:
            pc += TAM[modo(mn, arg)]
    out, pc = bytearray(), org
    for et, mn, arg in lineas:          # segunda: codigo
        if not mn:
            continue
        m = modo(mn, arg)
        assert m in OPS[mn], (mn, arg, m)
        out.append(OPS[mn][m])
        if m == 'rel':
            d = etq[arg] - (pc + 2)
            assert -128 <= d <= 127, (arg, d)
            out.append(d & 0xFF)
        elif TAM[m] == 2:
            out.append(num(arg, etq) & 0xFF)
        elif TAM[m] == 3:
            v = num(arg, etq)
            out += bytes((v & 0xFF, v >> 8))
        pc += TAM[m]
    return out, etq


def main():
    codigo, etq = ensambla(PROG, 0x8000)
    prg = bytearray(b'\xEA' * 0x8000)
    prg[:len(codigo)] = codigo
    for i, nom in ((0x7FFA, 'nmi'), (0x7FFC, 'reset'), (0x7FFE, 'irq')):
        prg[i] = etq[nom] & 0xFF
        prg[i + 1] = etq[nom] >> 8
    cab = bytes(b'NES\x1a' + bytes((2, 0, 0x02 | 0x01, 0)) + bytes(8))   # 2 x 16 KB, sin CHR (RAM), pila, espejo vertical
    with open(sys.argv[1], 'wb') as f:
        f.write(cab + prg)


if __name__ == '__main__':
    main()
