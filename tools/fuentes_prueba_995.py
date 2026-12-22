#!/usr/bin/env python3
"""SOMA_995_LETRAS: hace las letras de tests/web/995 (dibujos propios, nada de terceros): una variable, una con contornos PostScript y un trozo griego.
Uso: python3 tools/fuentes_prueba_995.py   (necesita fontTools)"""
import os
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.pens.t2CharStringPen import T2CharStringPen
from fontTools.ttLib.tables.TupleVariation import TupleVariation
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tests', 'web', '995')
os.makedirs(D, exist_ok=True)
def caja(p, x0, y0, x1, y1):
    p.moveTo((x0, y0)); p.lineTo((x0, y1)); p.lineTo((x1, y1)); p.lineTo((x1, y0)); p.closePath()
def base(fb, orden, cmap, anchos, nombre):
    fb.setupGlyphOrder(orden); fb.setupCharacterMap(cmap); return anchos
def fin(fb, m, nombre, f):
    fb.setupHorizontalMetrics(m); fb.setupHorizontalHeader(ascent=800, descent=-200); fb.setupNameTable({'familyName': nombre, 'styleName': 'Regular'}); fb.setupOS2(sTypoAscender=800, usWinAscent=800, usWinDescent=200); fb.setupPost()
    if f: fb.save(os.path.join(D, f))
# variable: H (dos postes y un puente), O (compuesta: dos cajas), grosor 300-400-800, tamano 10-10-40, RELL 0-0-1
fb = FontBuilder(1000, isTTF=True); o = ['.notdef', 'space', 'H', 'palo', 'O']; fb.setupGlyphOrder(o); fb.setupCharacterMap({32: 'space', 72: 'H', 73: 'palo', 79: 'O'})
g = {}
for n in o:
    p = TTGlyphPen(g)
    if n == 'H': caja(p, 50, 0, 150, 700); caja(p, 350, 0, 450, 700); caja(p, 150, 300, 350, 400)
    if n == 'palo': caja(p, 50, 0, 150, 700)
    if n == 'O': p.addComponent('palo', (1, 0, 0, 1, 0, 0)); p.addComponent('palo', (1, 0, 0, 1, 300, 0))
    g[n] = p.glyph()
fb.setupGlyf(g); m = {'.notdef': (500, 0), 'space': (250, 0), 'H': (500, 50), 'palo': (200, 50), 'O': (500, 50)}
fin(fb, m, 'Soma Prueba', None)
fb.setupFvar([('wght', 300, 400, 800, 'Weight'), ('opsz', 10, 10, 40, 'Optical'), ('RELL', 0, 0, 1, 'Relleno')], [])
fb.setupAvar({'wght': [(-1, -1), (0, 0), (.5, .4), (1, 1)]}) if False else None
MAS, MEN, OP, RE = {'wght': (0, 1, 1)}, {'wght': (-1, -1, 0)}, {'opsz': (0, 1, 1)}, {'RELL': (0, 1, 1)}
def poste(d): return [(0, 0), (0, 0), (d, 0), (d, 0)]
H = lambda d: poste(d) + [(d, 0), (d, 0), (2 * d, 0), (2 * d, 0)] + [None] * 4 + [(0, 0), (2 * d, 0), (0, 0), (0, 0)]
fb.setupGvar({
    'H': [TupleVariation(MAS, H(100)), TupleVariation(MEN, H(-50)), TupleVariation(OP, [None] * 12 + [(0, 0), (-100, 0), (0, 0), (0, 0)]), TupleVariation(RE, [None] * 8 + [(0, -300), (0, 300), (0, 300), (0, -300)] + [None] * 4)],
    'palo': [TupleVariation(MAS, poste(100) + [(0, 0), (100, 0), (0, 0), (0, 0)]), TupleVariation(MEN, poste(-50) + [(0, 0), (-50, 0), (0, 0), (0, 0)])],
    'O': [TupleVariation(MAS, [(0, 0), (100, 0), (0, 0), (200, 0), (0, 0), (0, 0)]), TupleVariation(MEN, [(0, 0), (-50, 0), (0, 0), (-100, 0), (0, 0), (0, 0)])]})
fb.font.flavor = 'woff'; fb.save(os.path.join(D, 'variable.woff'))
# PostScript: una D con curvas cubicas, y una caja con subrutina de ancho propio
fb = FontBuilder(1000, isTTF=False); fb.setupGlyphOrder(['.notdef', 'space', 'D', 'I']); fb.setupCharacterMap({32: 'space', 68: 'D', 73: 'I'}); cs = {}
for n, w in (('.notdef', 500), ('space', 250), ('D', 700), ('I', 300)):
    p = T2CharStringPen(w, None)
    if n == 'D': p.moveTo((50, 0)); p.lineTo((50, 700)); p.curveTo((350, 700), (600, 600), (600, 350)); p.curveTo((600, 100), (350, 0), (50, 0)); p.closePath()
    if n == 'I': caja(p, 50, 0, 250, 700)
    cs[n] = p.getCharString()
fb.setupCFF('SomaPS', {}, cs, {}); fin(fb, {'.notdef': (500, 0), 'space': (250, 0), 'D': (700, 50), 'I': (300, 50)}, 'Soma PS', 'postscript.otf')
# un trozo con letras griegas
fb = FontBuilder(1000, isTTF=True); fb.setupGlyphOrder(['.notdef', 'Omega']); fb.setupCharacterMap({0x3A9: 'Omega'}); p = TTGlyphPen(None); caja(p, 50, 0, 850, 700); q = TTGlyphPen(None); fb.setupGlyf({'.notdef': q.glyph(), 'Omega': p.glyph()}); fin(fb, {'.notdef': (500, 0), 'Omega': (900, 50)}, 'Soma Griega', 'griega.ttf')
