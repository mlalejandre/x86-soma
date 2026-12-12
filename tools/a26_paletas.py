#!/usr/bin/env python3
"""Genera src/apps/a26_paleta.h: las paletas NTSC, PAL y SECAM del Atari 2600 (128 colores: COLUxx >> 1).
Modelo YIQ/YUV: 8 luminancias y 15 tonos que giran en el circulo de color (NTSC) o pares de tonos (PAL)."""
import math, sys

def a_rgb(y, i, q):
    r = y + 0.956 * i + 0.621 * q
    g = y - 0.272 * i - 0.647 * q
    b = y - 1.106 * i + 1.703 * q
    f = lambda v: max(0, min(255, int(round(v * 255))))
    return (f(r) << 16) | (f(g) << 8) | f(b)

def lum(l):
    return 0.0 + l * (0.92 / 7) + (0.04 if l else 0.0)

def ntsc():
    p = []
    for h in range(16):
        for l in range(8):
            y = lum(l)
            if h == 0:
                p.append(a_rgb(y, 0, 0)); continue
            ang = math.radians(-35 + 25.7 * (h - 1))        # tono 1 dorado, 4 rojo, 7-8 azul, 12 verde
            s = 0.20 if 0 < l < 7 else 0.12
            p.append(a_rgb(y, s * math.cos(ang), s * math.sin(ang)))
    return p

def pal():
    # tonos 0, 1, 14 y 15 grises; los pares van de dorado a azul por un lado y los impares por el otro
    p = []
    for h in range(16):
        for l in range(8):
            y = lum(l)
            if h in (0, 1, 14, 15):
                p.append(a_rgb(y, 0, 0)); continue
            k = (h - 2) // 2
            ang = math.radians(-35 + 35 * k) if h % 2 == 0 else math.radians(-70 - 33 * k)
            s = 0.20 if 0 < l < 7 else 0.12
            p.append(a_rgb(y, s * math.cos(ang), s * math.sin(ang)))
    return p

def secam():
    c = [0x000000, 0x2121FF, 0xF03C79, 0xFF50FF, 0x7FFF00, 0x7FFFFF, 0xFFFF3F, 0xFFFFFF]
    return [c[l] for h in range(16) for l in range(8)]

def emite(nombre, p, o):
    o.write('static const uint32_t %s[128] = {\n' % nombre)
    for i in range(0, 128, 8):
        o.write('    ' + ', '.join('0x%06X' % v for v in p[i:i + 8]) + ',\n')
    o.write('};\n')

if __name__ == '__main__':
    o = open(sys.argv[1], 'w')
    o.write('/* SOMA_690_ATARI2600: paletas del Atari 2600 (128 colores; el indice es COLUxx >> 1). Generadas por\n'
            ' * tools/a26_paletas.py (modelo YIQ: el nucleo no usa coma flotante). No editar a mano. */\n'
            '#ifndef SOMA_A26_PALETA_H\n#define SOMA_A26_PALETA_H\n#include <stdint.h>\n')
    emite('A26_PAL_NTSC', ntsc(), o); emite('A26_PAL_PAL', pal(), o); emite('A26_PAL_SECAM', secam(), o)
    o.write('#endif\n')
