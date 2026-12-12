#!/usr/bin/env python3
"""SOMA_744_COMMODORE64: lo que usan las pruebas del Commodore 64 (tests/test_c64_744.c y la de QEMU), hecho aqui:
  kernal_744.rom         un KERNAL de prueba (8 KB): al encender salta al cartucho; la IRQ va por ($0314) como en el de verdad
  kernal_espera_744.rom  el mismo, pero el reset va al bucle de $E5CD, donde el KERNAL espera una tecla (para el tecleo de RUN)
  prueba_744.crt         un cartucho de 8 KB: pantalla, caracteres, un sprite, la IRQ de raster, el SID, el joystick y el teclado
  prueba_744.prg         un programa BASIC de una linea (en $0801)
  prueba_744.d64         un disco con JUEGO (en $0801) y DATOS (en $C000)
Uso: c64_prueba_744.py <carpeta>"""
import os, sys

OPS = {  # (mnemonico, modo) -> codigo
    ('LDA', 'imm'): 0xA9, ('LDA', 'abs'): 0xAD, ('LDA', 'absx'): 0xBD, ('LDA', 'zp'): 0xA5,
    ('LDX', 'imm'): 0xA2, ('STA', 'abs'): 0x8D, ('STA', 'absx'): 0x9D, ('STA', 'zp'): 0x85,
    ('INC', 'abs'): 0xEE, ('ORA', 'abs'): 0x0D,
    ('JMP', 'abs'): 0x4C, ('JMP', 'ind'): 0x6C, ('BNE', 'rel'): 0xD0, ('BEQ', 'rel'): 0xF0,
    ('SEI', ''): 0x78, ('CLI', ''): 0x58, ('CLD', ''): 0xD8, ('TXS', ''): 0x9A, ('DEX', ''): 0xCA,
    ('PHA', ''): 0x48, ('PLA', ''): 0x68, ('TXA', ''): 0x8A, ('TAX', ''): 0xAA, ('TYA', ''): 0x98, ('TAY', ''): 0xA8,
    ('RTI', ''): 0x40, ('CPX', 'imm'): 0xE0,
}

def num(o):
    if isinstance(o, int): return o
    o = o.strip()
    if o.startswith('$'): return int(o[1:], 16)
    return int(o, 0)

def asm(org, prog):
    """prog: lista de (etiqueta|None, mnemonico, operando). Operandos: '#n', n (abs; zp si es int < 256), 'n,X', '(n)' o una etiqueta.
    Dos pasadas: la primera apunta las etiquetas, la segunda las usa"""
    et = {}
    for pasada in (0, 1):
        pc, out = org, bytearray()
        def val(o):
            if isinstance(o, int): return o
            try: return num(o)
            except ValueError: return et.get(o, 0)
        for lab, mn, op in prog:
            if lab: et[lab] = pc
            if mn == '.byte': out += bytes(op); pc += len(op); continue
            if mn == '.word': v = val(op); out += bytes([v & 255, v >> 8]); pc += 2; continue
            if op is None: out.append(OPS[(mn, '')]); pc += 1; continue
            if isinstance(op, str) and op.startswith('#'): out += bytes([OPS[(mn, 'imm')], val(op[1:]) & 255]); pc += 2; continue
            if isinstance(op, str) and op.startswith('('): v = val(op[1:-1]); out += bytes([OPS[(mn, 'ind')], v & 255, v >> 8]); pc += 3; continue
            if mn in ('BNE', 'BEQ'): d = (val(op) - (pc + 2)) & 255 if pasada else 0; out += bytes([OPS[(mn, 'rel')], d]); pc += 2; continue
            if isinstance(op, str) and op.endswith(',X'): v = val(op[:-2]); out += bytes([OPS[(mn, 'absx')], v & 255, v >> 8]); pc += 3; continue
            v = val(op)
            if isinstance(op, int) and v < 256 and (mn, 'zp') in OPS: out += bytes([OPS[(mn, 'zp')], v]); pc += 2; continue
            out += bytes([OPS[(mn, 'abs')], v & 255, v >> 8]); pc += 3
    return bytes(out), et

def kernal(reset_al_bucle=False):
    code, et = asm(0xE000, [
        ('reset', 'SEI', None), (None, 'LDX', '#$FF'), (None, 'TXS', None), (None, 'CLD', None),
        (None, 'LDA', '#$37'), (None, 'STA', 0x01), (None, 'LDA', '#$2F'), (None, 'STA', 0x00),   # primero el puerto (si no, se esconde el KERNAL)
        (None, 'JMP', '($8000)'),                                                             # al cartucho
        ('irq', 'PHA', None), (None, 'TXA', None), (None, 'PHA', None), (None, 'TYA', None), (None, 'PHA', None), (None, 'JMP', '($0314)'),
        ('nmi', 'RTI', None),
        ('espera', 'SEI', None), (None, 'LDX', '#$FF'), (None, 'TXS', None), (None, 'LDA', '#0'), (None, 'STA', 0xC6), (None, 'JMP', '$E5CD')])
    k = bytearray(b'\xEA' * 8192)
    k[0:len(code)] = code
    # $E5CD: el bucle en el que el KERNAL espera una tecla; cuando llega algo, sale a $E5D6 y se queda alli
    bucle, _ = asm(0xE5CD, [('b', 'LDA', 0xC6), (None, 'STA', 0xCC), (None, 'STA', 0x0292), (None, 'BEQ', 'b'), ('f', 'JMP', 'f')])
    k[0x5CD:0x5CD + len(bucle)] = bucle
    for v, a in ((0xFFFA, et['nmi']), (0xFFFC, et['espera'] if reset_al_bucle else et['reset']), (0xFFFE, et['irq'])):
        k[v - 0xE000] = a & 255; k[v - 0xE000 + 1] = a >> 8
    return bytes(k)

def cartucho():
    p = [(None, '.word', 'inicio'), (None, '.word', 'nmi'), (None, '.byte', [0xC3, 0xC2, 0xCD, 0x38, 0x30]),
         ('inicio', 'SEI', None), (None, 'LDX', '#$FF'), (None, 'TXS', None),
         (None, 'LDA', '#2'), (None, 'STA', 0xD020), (None, 'LDA', '#6'), (None, 'STA', 0xD021),
         # el caracter 1, lleno, en $3008 (el juego de caracteres en $3000)
         (None, 'LDX', '#7'), (None, 'LDA', '#$FF'), ('c1', 'STA', '$3008,X'), (None, 'DEX', None), (None, 'CPX', '#$FF'), (None, 'BNE', 'c1'),
         # la primera fila de la pantalla: el caracter 1, en blanco
         (None, 'LDX', '#39'), ('f1', 'LDA', '#1'), (None, 'STA', '$0400,X'), (None, 'STA', '$D800,X'), (None, 'DEX', None), (None, 'CPX', '#$FF'), (None, 'BNE', 'f1'),
         # el caracter 0, vacio, en 256 posiciones desde $0500 (las filas 6 a 12)
         (None, 'LDX', '#7'), (None, 'LDA', '#0'), ('c0', 'STA', '$3000,X'), (None, 'DEX', None), (None, 'CPX', '#$FF'), (None, 'BNE', 'c0'),
         (None, 'LDX', '#0'), (None, 'LDA', '#0'), ('v0', 'STA', '$0500,X'), (None, 'DEX', None), (None, 'BNE', 'v0'),
         (None, 'LDA', '#$1C'), (None, 'STA', 0xD018),                                          # pantalla en $0400, letras en $3000
         # el sprite 0: lleno, en $2000 (puntero $80), en x = 24, y = 51 (encima de la fila de caracteres), amarillo
         (None, 'LDX', '#62'), (None, 'LDA', '#$FF'), ('s1', 'STA', '$2000,X'), (None, 'DEX', None), (None, 'CPX', '#$FF'), (None, 'BNE', 's1'),
         (None, 'LDA', '#$80'), (None, 'STA', 0x07F8), (None, 'LDA', '#24'), (None, 'STA', 0xD000), (None, 'LDA', '#51'), (None, 'STA', 0xD001),
         (None, 'LDA', '#7'), (None, 'STA', 0xD027), (None, 'LDA', '#1'), (None, 'STA', 0xD015),
         # el vector de la IRQ, la CIA 1 sin interrupciones y la IRQ de raster en la linea 100
         (None, 'LDA', '#IRQLO'), (None, 'STA', 0x0314), (None, 'LDA', '#IRQHI'), (None, 'STA', 0x0315),
         (None, 'LDA', '#$7F'), (None, 'STA', 0xDC0D), (None, 'LDA', 0xDC0D),
         (None, 'LDA', '#100'), (None, 'STA', 0xD012), (None, 'LDA', '#$1B'), (None, 'STA', 0xD011), (None, 'LDA', '#1'), (None, 'STA', 0xD01A),
         # el SID: la voz 1 en triangulo, sostenida al maximo
         (None, 'LDA', '#0'), (None, 'STA', 0xD400), (None, 'LDA', '#$20'), (None, 'STA', 0xD401), (None, 'LDA', '#0'), (None, 'STA', 0xD405),
         (None, 'LDA', '#$F0'), (None, 'STA', 0xD406), (None, 'LDA', '#$11'), (None, 'STA', 0xD404), (None, 'LDA', '#15'), (None, 'STA', 0xD418),
         (None, 'CLI', None),
         ('bucle', 'LDA', 0xDC00), (None, 'STA', 0xC001),                                      # el joystick del puerto 2
         (None, 'LDA', '#$FE'), (None, 'STA', 0xDC00), (None, 'LDA', 0xDC01), (None, 'STA', 0xC002),   # la columna 0 del teclado
         (None, 'LDA', '#$FF'), (None, 'STA', 0xDC00),
         (None, 'LDA', 0xD01F), (None, 'ORA', 0xC003), (None, 'STA', 0xC003),                  # choques del sprite con el fondo
         (None, 'INC', 0xC004), (None, 'JMP', 'bucle'),
         ('irq', 'INC', 0xC000), (None, 'LDA', '#1'), (None, 'STA', 0xD019),
         (None, 'PLA', None), (None, 'TAY', None), (None, 'PLA', None), (None, 'TAX', None), (None, 'PLA', None), ('nmi', 'RTI', None)]
    irq = 0
    for _ in range(2):                                                                         # la primera vez, para saber donde cae 'irq'
        q = [(l, m, '#%d' % (irq & 255) if o == '#IRQLO' else '#%d' % (irq >> 8) if o == '#IRQHI' else o) for l, m, o in p]
        code, et = asm(0x8000, q)
        irq = et['irq']
    return code

def crt(rom8k):
    cab = bytearray(b'C64 CARTRIDGE   ') + (64).to_bytes(4, 'big') + (0x0100).to_bytes(2, 'big') + (0).to_bytes(2, 'big') + bytes([0, 1]) + bytes(6)
    cab += b'SOMA PRUEBA 744'.ljust(32, b'\0')
    chip = b'CHIP' + (16 + 8192).to_bytes(4, 'big') + (0).to_bytes(2, 'big') + (0).to_bytes(2, 'big') + (0x8000).to_bytes(2, 'big') + (8192).to_bytes(2, 'big')
    return bytes(cab) + chip + rom8k.ljust(8192, b'\xFF')

def basic_prg():
    body = [0x99] + list(b' "SOMA 744"')                                                       # 10 PRINT "SOMA 744"
    nxt = 0x0801 + 4 + len(body) + 1
    return bytes([0x01, 0x08, nxt & 255, nxt >> 8, 10, 0] + body + [0, 0, 0])

def d64(archivos):
    SPT = [0] + [21] * 17 + [19] * 7 + [18] * 6 + [17] * 5
    def off(t, s): return (sum(SPT[1:t]) + s) * 256
    img = bytearray(174848)
    bam = bytearray(256); bam[0] = 18; bam[1] = 1; bam[2] = 0x41
    bam[0x90:0xA0] = b'SOMA PRUEBA'.ljust(16, b'\xA0'); bam[0xA2:0xA4] = b'44'; bam[0xA5:0xA7] = b'2A'
    for t in range(1, 36): bam[4 * t] = SPT[t] if t != 18 else 0
    direc = bytearray(256); direc[0] = 0; direc[1] = 0xFF
    t, s = 1, 0
    for i, (nombre, datos) in enumerate(archivos):
        e = 32 * i
        direc[e + 2] = 0x82; direc[e + 3] = t; direc[e + 4] = s
        direc[e + 5:e + 21] = nombre.ljust(16, b'\xA0')
        trozos = [datos[k:k + 254] for k in range(0, len(datos), 254)] or [b'']
        direc[e + 30] = len(trozos)
        for j, tr in enumerate(trozos):
            o = off(t, s)
            if j + 1 < len(trozos): img[o] = t; img[o + 1] = s + 1
            else: img[o] = 0; img[o + 1] = len(tr) + 1
            img[o + 2:o + 2 + len(tr)] = tr
            s += 1
        s += 1
    img[off(18, 0):off(18, 0) + 256] = bam
    img[off(18, 1):off(18, 1) + 256] = direc
    return bytes(img)

if __name__ == '__main__':
    d = sys.argv[1]; os.makedirs(d, exist_ok=True)
    open(os.path.join(d, 'kernal_744.rom'), 'wb').write(kernal())
    open(os.path.join(d, 'kernal_espera_744.rom'), 'wb').write(kernal(reset_al_bucle=True))
    open(os.path.join(d, 'prueba_744.crt'), 'wb').write(crt(cartucho()))
    open(os.path.join(d, 'prueba_744.prg'), 'wb').write(basic_prg())
    datos = bytes([0x00, 0xC0]) + bytes(range(256)) * 2 + b'FIN'
    open(os.path.join(d, 'prueba_744.d64'), 'wb').write(d64([(b'JUEGO', basic_prg()), (b'DATOS', datos)]))
