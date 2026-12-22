#!/usr/bin/env python3
"""SOMA_976_EMOJI: genera src/fonts/respaldo/simbolos.woff2: los simbolos y escrituras que no tienen las letras del navegador (flechas, formas, dingbats,
matematicas, braille, arabe, armenio, georgiano...). Sale de DejaVu Sans 2.37 y, para lo que falta, de Noto Sans Symbols 2.
Uso: python3 tools/letras_976.py DejaVuSans.ttf NotoSansSymbols2.woff2   (necesita fontTools y brotli)"""
import sys
from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.ttLib.scaleUpem import scale_upem
from pathlib import Path
R = Path(__file__).resolve().parent.parent
hay = set(TTFont(R / "src/apps/web_dejavu_mat.ttf").getBestCmap())
def corta(src, cps, out):
    o = subset.Options(); o.hinting = False; o.layout_features = []; o.notdef_outline = True; o.name_IDs = [0, 1, 2, 13]
    o.drop_tables += ["GSUB", "GPOS", "GDEF", "FFTM", "kern", "DSIG", "MATH", "gasp", "meta", "STAT", "HVAR", "MVAR", "avar", "fvar", "gvar"]
    f = subset.load_font(src, o); s = subset.Subsetter(o); s.populate(unicodes=cps); s.subset(f)
    if f["head"].unitsPerEm != 2048: scale_upem(f, 2048)
    f.flavor = None; f.save(out); return set(f.getBestCmap())
dj, n2 = sys.argv[1], sys.argv[2]
m = TTFont(dj).getBestCmap(); a = [c for c in m if c not in hay and not 0xE000 <= c < 0xF900 and c < 0x1F000]
k = corta(dj, a, "/tmp/_s1.ttf")
b = [c for c in TTFont(n2).getBestCmap() if c not in hay and c not in k and 0x2000 <= c < 0x3000]
corta(n2, b, "/tmp/_s2.ttf")
# los signos de la segunda se copian a la primera, uno a uno
f, g = TTFont("/tmp/_s1.ttf"), TTFont("/tmp/_s2.ttf"); gl, hm, gs = f["glyf"], f["hmtx"].metrics, g.getGlyphSet(); orden = f.getGlyphOrder(); nuevos = {}
from fontTools.pens.ttGlyphPen import TTGlyphPen
for c, n in g.getBestCmap().items():
    p = TTGlyphPen(None)
    from fontTools.pens.recordingPen import DecomposingRecordingPen
    r = DecomposingRecordingPen(gs); gs[n].draw(r); r.replay(p); q = "s2_%04X" % c; nuevos[c] = q; orden.append(q); gl.glyphs[q] = p.glyph(); hm[q] = (g["hmtx"].metrics[n][0], 0)
f.setGlyphOrder(orden); gl.glyphOrder = orden
for q in nuevos.values(): gl[q].recalcBounds(gl); hm[q] = (hm[q][0], getattr(gl[q], "xMin", 0) or 0)
for t in f["cmap"].tables:
    if t.isUnicode(): t.cmap.update({c: q for c, q in nuevos.items() if c < 0x10000 or t.format == 12})
f["post"].formatType = 3
f.flavor = "woff2"; d = R / "src/fonts/respaldo/simbolos.woff2"; f.save(d); print(d, d.stat().st_size, "bytes,", len(f.getBestCmap()), "signos")
