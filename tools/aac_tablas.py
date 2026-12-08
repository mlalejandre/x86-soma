#!/usr/bin/env python3
"""SOMA_625_AAC: genera src/core/aac_tab.h (tablas de Huffman de AAC) y src/core/aac_num.h (tablas numericas) a partir de
encoder/ixheaace_rom.c de libxaac (Apache 2.0; el mismo commit que third_party/libxaac). Uso: python3 tools/aac_tablas.py ixheaace_rom.c src/core/aac_tab.h"""
import re, sys
src = open(sys.argv[1]).read()
i0 = src.index('const ixheaace_huffman_tables ixheaace_enc_huff_tab')
body = src[i0:src.index('};', i0)]
partes = re.split(r'/\*(huff_\w+)\*/', body)
T = {}
for k in range(1, len(partes), 2):
    nums = [int(x, 16) for x in re.findall(r'0x[0-9a-fA-F]+', partes[k + 1])]
    T[partes[k]] = nums
def sub(name, rows, cols, rcap):
    v = T[name]; assert len(v) >= rows * rcap, (name, len(v))
    return [v[r * rcap + c] for r in range(rows) for c in range(cols)]
# largos
L = {}
l12 = T['huff_ltab1_2'][:81]; L[1] = [x >> 8 for x in l12]; L[2] = [x & 255 for x in l12]
l34 = T['huff_ltab3_4'][:81]; L[3] = [x >> 8 for x in l34]; L[4] = [x & 255 for x in l34]
l56 = sub('huff_ltab5_6', 9, 9, 27 if len(T['huff_ltab5_6']) >= 9 * 27 else 9); L[5] = [x >> 8 for x in l56]; L[6] = [x & 255 for x in l56]
l78 = sub('huff_ltab7_8', 8, 8, 27 if len(T['huff_ltab7_8']) >= 8 * 27 else 8); L[7] = [x >> 8 for x in l78]; L[8] = [x & 255 for x in l78]
l910 = sub('huff_ltab9_10', 13, 13, 27 if len(T['huff_ltab9_10']) >= 13 * 27 else 13); L[9] = [x >> 8 for x in l910]; L[10] = [x & 255 for x in l910]
L[11] = sub('huff_ltab11', 17, 17, 27 if len(T['huff_ltab11']) >= 17 * 27 else 17)
C = {i: T['huff_ctab%d' % i][:len(L[i])] for i in range(1, 12)}
LS = T['huff_ltabscf'][:121]; CS = T['huff_ctabscf'][:121]
# comprobacion: cada libro es un codigo prefijo
for i in list(range(1, 12)) + ['scf']:
    l = L[i] if i != 'scf' else LS; c = C[i] if i != 'scf' else CS
    assert all(0 < x <= 19 for x in l), i
    ws = sorted(format(cc, '0%db' % ll) for cc, ll in zip(c, l))
    for a, b in zip(ws, ws[1:]): assert not b.startswith(a), (i, a, b)
    assert abs(sum(2.0 ** -x for x in l) - 1.0) < 1e-9, (i, sum(2.0 ** -x for x in l))
o = ['/* SOMA_625_AAC: tablas de Huffman de AAC (ISO/IEC 14496-3, tablas 4.A.2 a 4.A.13), generadas con tools/aac_tablas.py a partir',
     ' * de libxaac (encoder/ixheaace_rom.c, Apache 2.0, ver third_party/libxaac/LICENSE). Indices: los del estandar. */',
     '#ifndef SOMA_AAC_TAB_H', '#define SOMA_AAC_TAB_H', '#include <stdint.h>']
def arr(t, n, v, por=16):
    s = ['static const %s %s[%d] = {' % (t, n, len(v))]
    for k in range(0, len(v), por): s.append('    ' + ', '.join(str(x) for x in v[k:k + por]) + ',')
    s.append('};'); return s
for i in range(1, 12):
    o += arr('uint16_t', 'aac_hc%d' % i, C[i]); o += arr('uint8_t', 'aac_hl%d' % i, L[i], 32)
o += arr('uint32_t', 'aac_hcsf', CS, 12); o += arr('uint8_t', 'aac_hlsf', LS, 32)
o += ['static const uint16_t *const aac_hc[12] = { 0, ' + ', '.join('aac_hc%d' % i for i in range(1, 12)) + ' };',
      'static const uint8_t *const aac_hl[12] = { 0, ' + ', '.join('aac_hl%d' % i for i in range(1, 12)) + ' };', '#endif', '']
open(sys.argv[2], 'w').write('\n'.join(o))
print('bien', {i: len(L[i]) for i in L})
# ---- tablas numericas (el nucleo no tiene coma flotante): ventana, giros de la MDCT y de la FFT, y los umbrales de cuantizacion
import math
M = 1024; N2 = 512
def tabla(t, n, v, por=12):
    s = ['static const %s %s[%d] = {' % (t, n, len(v))]
    for k in range(0, len(v), por): s.append('    ' + ', '.join(str(x) for x in v[k:k + por]) + ',')
    s.append('};'); return s
q = ['/* SOMA_625_AAC: tablas numericas del codificador AAC, generadas con tools/aac_tablas.py */', '#ifndef SOMA_AAC_NUM_H', '#define SOMA_AAC_NUM_H', '#include <stdint.h>']
q += tabla('int16_t', 'aac_ventana', [min(32767, round(math.sin(math.pi / 2048 * (n + 0.5)) * 32768)) for n in range(1024)])   # la otra mitad es simetrica
q += tabla('int32_t', 'aac_pre_c', [round(math.cos(math.pi * (n + 0.25) / M) * (1 << 30)) for n in range(N2)])
q += tabla('int32_t', 'aac_pre_s', [round(math.sin(math.pi * (n + 0.25) / M) * (1 << 30)) for n in range(N2)])
q += tabla('int32_t', 'aac_pos_c', [round(math.cos(math.pi * n / M) * (1 << 30)) for n in range(N2)])
q += tabla('int32_t', 'aac_pos_s', [round(math.sin(math.pi * n / M) * (1 << 30)) for n in range(N2)])
q += tabla('int32_t', 'aac_fft_c', [round(math.cos(2 * math.pi * n / N2) * (1 << 30)) for n in range(N2 // 2)])
q += tabla('int32_t', 'aac_fft_s', [round(math.sin(2 * math.pi * n / N2) * (1 << 30)) for n in range(N2 // 2)])
# umbral j (1..8191): el valor (sin escala) a partir del cual se cuantiza a j: (j - 0,4054)^(4/3), en Q8
q += tabla('uint32_t', 'aac_umbral', [0] + [round((j - 0.4054) ** (4.0 / 3.0) * 256) for j in range(1, 8192)], 10)
q += ['#endif', '']
open(sys.argv[2].replace('aac_tab.h', 'aac_num.h'), 'w').write('\n'.join(q))
print('bien: aac_num.h')
