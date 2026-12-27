#!/usr/bin/env python3
"""SOMA_1243_APPLE_1_Y_II: las ROM de prueba del Apple 1 y del Apple II, propias, sin nada de Apple, y el programa de arranque de un disquete de prueba, en tests/ap_rom_1243.dat:
256 bytes del Apple 1 (FF00h), 2 KB del Apple II (F800h) y 256 del disquete (0800h)."""
import os
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OPS = {'CLD': {'': 0xD8}, 'CLI': {'': 0x58}, 'TXS': {'': 0x9A}, 'INX': {'': 0xE8}, 'INY': {'': 0xC8}, 'DEX': {'': 0xCA}, 'DEY': {'': 0x88}, 'NOP': {'': 0xEA}, 'RTS': {'': 0x60}, 'TAY': {'': 0xA8},
       'LDA': {'#': 0xA9, 'z': 0xA5, 'a': 0xAD, 'x': 0xBD, 'y': 0xB9, 'i': 0xB1}, 'LDX': {'#': 0xA2, 'a': 0xAE}, 'LDY': {'#': 0xA0, 'a': 0xAC}, 'STA': {'z': 0x85, 'a': 0x8D, 'x': 0x9D, 'i': 0x91}, 'STX': {'z': 0x86}, 'STY': {'z': 0x84, 'a': 0x8C},
       'BIT': {'a': 0x2C}, 'CMP': {'#': 0xC9}, 'AND': {'#': 0x29, 'z': 0x25}, 'ORA': {'z': 0x05}, 'ROL': {'A': 0x2A}, 'INC': {'z': 0xE6}, 'JMP': {'a': 0x4C}, 'JSR': {'a': 0x20},
       'BEQ': {'r': 0xF0}, 'BNE': {'r': 0xD0}, 'BPL': {'r': 0x10}, 'BMI': {'r': 0x30}, 'BCS': {'r': 0xB0}}


def ensambla(src, org):
    """un ensamblador de 6502 de dos pasadas, para lo justo"""
    et, out = {}, b''
    val = lambda s: int(s[1:], 16) if s[0] == '$' else int(s) if s[0].isdigit() else et.get(s, org) if '-' not in s else et.get(s.split('-')[0], org) - int(s.split('-')[1])
    for vez in range(2):
        out = bytearray()
        for l in src.split('\n'):
            l = l.strip()
            if not l: continue
            if l.endswith(':'): et[l[:-1]] = org + len(out); continue
            m, _, a = l.partition(' '); a = a.strip()
            if m == '.byte': out += bytes(val(x.strip()) for x in a.split(',')); continue
            o = OPS[m]
            if a in ('', 'A'): out.append(o[a]); continue
            if a[0] == '#': out += bytes((o['#'], val(a[1:]) & 255)); continue
            if 'r' in o: d = val(a) - org - len(out) - 2; assert not vez or -128 <= d < 128, l; out += bytes((o['r'], d & 255)); continue
            if a.endswith('),Y'): out += bytes((o['i'], val(a[1:-3]))); continue
            k = 'x' if a.endswith(',X') else 'y' if a.endswith(',Y') else 'z' if a[0] == '$' and len(a) == 3 else 'a'; v = val(a[:-2] if k in 'xy' else a)
            out += bytes((o[k], v)) if k == 'z' else bytes((o[k], v & 255, v >> 8))
    return bytes(out)


UNO = """
inicio:
    CLD
    CLI
    LDY #$7F
    STY $D012
    LDA #$A7
    STA $D011
    STA $D013
    LDX #0
otra:
    LDA texto,X
    BEQ tecla
    JSR echo
    INX
    BNE otra
tecla:
    LDA $D011
    BPL tecla
    LDA $D010
    JSR echo
    CMP #$C2
    BNE tecla
    JMP $E000
echo:
    BIT $D012
    BMI echo
    STA $D012
    RTS
texto:
    .byte $D3, $CF, $CD, $C1, $8D, $BE, 0
"""
DOS = """
reset:
    CLD
    LDX #$FF
    TXS
    BIT $C051
    BIT $C054
    BIT $C056
    LDA #0
    STA $00
    LDA #4
    STA $01
    LDY #0
    LDX #4
    LDA #$A0
borra:
    STA ($00),Y
    INY
    BNE borra
    INC $01
    DEX
    BNE borra
    LDX #3
pon:
    LDA nombre,X
    STA $0400,X
    DEX
    BPL pon
    LDA #$F8
    STA $01
    LDA $C081
    LDA $C081
copia:
    LDA ($00),Y
    STA ($00),Y
    INY
    BNE copia
    INC $01
    BNE copia
    LDA $C083
    LDA $C083
    LDA #$5A
    STA $D000
    LDA $C08B
    LDA $C08B
    LDA #$A5
    STA $D000
    LDX $D000
    LDA $C080
    LDY $D000
    LDA $C082
    STX $10
    STY $11
    LDA $D000
    STA $12
    LDX #0
    LDA $C070
mando:
    LDA $C064
    BPL fin_mando
    INX
    NOP
    BNE mando
fin_mando:
    STX $13
    LDA $C061
    STA $14
    LDX #40
pita:
    LDA $C030
    LDY #97
espera:
    DEY
    BNE espera
    DEX
    BNE pita
    LDA $C601
    CMP #$20
    BNE sin_disco
    JMP $C600
sin_disco:
    LDA $C000
    BPL sin_disco
    BIT $C010
    STA $0480
    JMP sin_disco
nombre:
    .byte $D3, $CF, $CD, $C1
"""
ARRANQUE = """
    .byte 2
    INC $20
    LDA $27
    CMP #$0A
    BEQ ya
ya:
    BIT $C057
    BIT $C052
    BIT $C050
    LDX #$60
    LDA #0
    STA $21
    STA $22
campo:
    LDA $C08C,X
    BPL campo
    CMP #$D5
    BNE campo
dos:
    LDA $C08C,X
    BPL dos
    CMP #$AA
    BNE campo
tres:
    LDA $C08C,X
    BPL tres
    CMP #$96
    BNE campo
    LDY #5
salta:
    LDA $C08C,X
    BPL salta
    DEY
    BNE salta
    ROL A
    STA $23
par:
    LDA $C08C,X
    BPL par
    AND $23
    AND #15
    TAY
    CMP #8
    BCS alto
    LDA bits,Y
    ORA $21
    STA $21
    BNE mira
alto:
    LDA bits-8,Y
    ORA $22
    STA $22
mira:
    LDA $21
    AND $22
    CMP #$FF
    BNE campo
    STA $24
quieto:
    JMP quieto
bits:
    .byte 1, 2, 4, 8, 16, 32, 64, 128
"""


def main():
    cod = ensambla; u = cod(UNO, 0xFF00); assert len(u) <= 250; u = u + bytes(250 - len(u)) + bytes([0, 0xFF, 0, 0xFF, 0, 0xFF])
    d = cod(DOS, 0xFA62); f = bytearray(2048); f[0x262:0x262 + len(d)] = d; assert 0x262 + len(d) < 0x758; f[0x758] = 0x60; f[0x7FA:0x800] = bytes([0xFB, 3, 0x62, 0xFA, 0x40, 0xFA])
    a = cod(ARRANQUE, 0x800); assert len(a) <= 256; a += bytes(256 - len(a))
    open(os.path.join(R, 'tests/ap_rom_1243.dat'), 'wb').write(u + bytes(f) + a); print('ROM de prueba: %d + %d, y %d de arranque' % (len(u), len(d), len(a.rstrip(b'\0'))))


if __name__ == '__main__':
    main()
