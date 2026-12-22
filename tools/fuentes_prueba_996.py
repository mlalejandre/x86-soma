#!/usr/bin/env python3
"""SOMA_996_PARES: la letra de tests/web/996 (dibujos propios): pares que se acercan, ligaduras, rasgos con nombre, contextos y signos de los planos altos.
Uso: python3 tools/fuentes_prueba_996.py   (necesita fontTools)"""
import os
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tests', 'web', '996')
os.makedirs(D, exist_ok=True)
W = {'.notdef': 500, 'space': 250, 'A': 600, 'V': 600, 'f': 300, 'i': 200, 'f_i': 450, 'one': 300, 'one.t': 500, 'c': 500, 'a': 500, 's': 500, 'casa': 1000, 'x': 400, 'x.fin': 700, 'alto': 800, 'Aacute': 600}
C = {32: 'space', 65: 'A', 86: 'V', 102: 'f', 105: 'i', 49: 'one', 99: 'c', 97: 'a', 115: 's', 120: 'x', 0xC1: 'Aacute', 0xF0001: 'alto'}
fb = FontBuilder(1000, isTTF=True); fb.setupGlyphOrder(list(W)); fb.setupCharacterMap(C); g = {}
for n, w in W.items():
    p = TTGlyphPen(None)
    if n != 'space': p.moveTo((50, 0)); p.lineTo((50, 700)); p.lineTo((w - 50, 700)); p.lineTo((w - 50, 0)); p.closePath()
    g[n] = p.glyph()
fb.setupGlyf(g); fb.setupHorizontalMetrics({n: (w, 0 if n == 'space' else 50) for n, w in W.items()}); fb.setupHorizontalHeader(ascent=800, descent=-200)
fb.setupNameTable({'familyName': 'Soma Formas', 'styleName': 'Regular'}); fb.setupOS2(sTypoAscender=800, usWinAscent=800, usWinDescent=200); fb.setupPost()
fb.addOpenTypeFeatures('''languagesystem DFLT dflt; languagesystem latn dflt; @AA = [A Aacute];
feature liga { sub f i by f_i; sub c a s a by casa; } liga;
feature tnum { sub one by one.t; } tnum;
feature calt { sub i x' by x.fin; } calt;
feature kern { pos A V -100; pos V A -80; enum pos @AA f -50; pos @AA @AA -30; } kern;''')
fb.save(os.path.join(D, 'formas.ttf'))
