#!/usr/bin/env python3
"""SOMA_996_PARES: pone la tabla GPOS (solo lo que se acerca cada par de letras) a las cuatro letras de la web (src/apps/web_lib*.ttf), sacada de las
mismas Liberation 2.1 de las que salieron. Uso: python3 tools/kern_996.py [carpeta de Liberation]   (necesita fontTools)"""
import logging, os, sys
from fontTools import subset
from fontTools.ttLib import TTFont, newTable
logging.disable(logging.WARNING)
P = sys.argv[1] if len(sys.argv) > 1 else '/usr/share/fonts/truetype/liberation'
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'apps')
for a, b in (('web_libsans', 'LiberationSans-Regular'), ('web_libsansb', 'LiberationSans-Bold'), ('web_libserif', 'LiberationSerif-Regular'), ('web_libserifb', 'LiberationSerif-Bold')):
    A = TTFont(os.path.join(R, a + '.ttf'), recalcTimestamp=False, recalcBBoxes=False); B = TTFont(os.path.join(P, b + '.ttf'))
    assert A['head'].fontRevision == B['head'].fontRevision
    o = subset.Options(); o.layout_features = ['kern']; o.notdef_outline = True; o.hinting = False
    s = subset.Subsetter(o); s.populate(unicodes=list(A.getBestCmap())); s.subset(B)
    assert len(A.getGlyphOrder()) == len(B.getGlyphOrder())
    ia = {c: A.getGlyphID(g) for c, g in A.getBestCmap().items()}; ib = {c: B.getGlyphID(g) for c, g in B.getBestCmap().items()}
    assert ia == ib                                  # los mismos dibujos con los mismos numeros: la tabla vale tal cual
    t = newTable('GPOS'); d = B['GPOS'].compile(B); t.decompile(d, B); A['GPOS'] = t
    t.compile = lambda f, d=d: d
    A.save(os.path.join(R, a + '.ttf')); print(a, len(d), 'bytes')
