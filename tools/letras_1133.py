#!/usr/bin/env python3
"""SOMA_1133_CHINO: la letra de respaldo para chino, japones y coreano (src/fonts/respaldo/chino.woff2), a partir de Noto Sans SC, TC, JP y KR (SIL OFL 1.1).
Entran los caracteres de las normas de cada idioma: GB 2312, Big5 (nivel 1), JIS X 0208 y KS X 1001. De cada uno, un solo dibujo: el chino simplificado si lo tiene.

  npm pack @expo-google-fonts/noto-sans-sc (y -tc, -jp, -kr): dentro, 400Regular/NotoSansSC_400Regular.ttf...
  python3 tools/letras_1133.py CARPETA_CON_LOS_CUATRO_TTF          (necesita fontTools y brotli)"""
import io, sys
from pathlib import Path
from fontTools import subset
from fontTools.merge import Merger
from fontTools.ttLib import TTFont
R = Path(__file__).resolve().parent.parent; D = Path(sys.argv[1])
def norma(c, f0, f1, extra=()):                       # los caracteres de una codificacion de dos bytes, filas f0..f1
    s = set()
    for a in range(f0, f1 + 1):
        for b in range(0x40, 0xFF):
            try: t = bytes([a, b]).decode(c)
            except UnicodeDecodeError: continue
            if len(t) == 1: s.add(ord(t))
    return s
GB, B5, JP, KR = norma("gb2312", 0xA1, 0xF7), norma("big5", 0xA1, 0xC6), norma("euc_jp", 0xA1, 0xF4), norma("euc_kr", 0xA1, 0xFD)
comun = set(range(0x3000, 0x3130)) | set(range(0x3130, 0x3190)) | set(range(0x31F0, 0x3200)) | set(range(0x3200, 0x3400)) | set(range(0xFF00, 0xFFF0)) | set(range(0xFE30, 0xFE50))
def han(s): return {c for c in s if c >= 0x2E80}
quedan = han(GB | B5 | JP | KR | comun); partes = []
for f, quiere in (("SC", GB | comun), ("JP", JP | comun), ("TC", B5 | comun), ("KR", KR | comun), ("SC", quedan), ("TC", quedan), ("JP", quedan)):
    t = TTFont(str(D / ("NotoSans%s_400Regular.ttf" % f))); hay = set(t.getBestCmap()) & quedan & han(quiere)
    if not hay: continue
    o = subset.Options(); o.layout_features = []; o.hinting = False; o.notdef_outline = False; o.name_IDs = []; o.glyph_names = False; o.drop_tables += ["GSUB", "GPOS", "GDEF", "BASE", "vhea", "vmtx", "VORG", "STAT", "DSIG", "gasp", "prep", "fpgm", "cvt "]
    s = subset.Subsetter(o); s.populate(unicodes=hay); s.subset(t); quedan -= hay; p = "/tmp/letras_1133_%d.ttf" % len(partes); t.save(p); partes.append(p); print(f, len(hay))
t = Merger().merge(partes); t["name"].names = []; t["name"].setName("SOMA CJK (Noto Sans SC, TC, JP, KR; SIL OFL 1.1)", 1, 3, 1, 0x409); t["post"].formatType = 3.0
b = io.BytesIO(); t.save(b); print("ttf", len(b.getvalue()), "caracteres", len(t.getBestCmap()), "sin dibujo", len(quedan))
t.flavor = "woff2"; t.save(str(R / "src/fonts/respaldo/chino.woff2")); print("woff2", (R / "src/fonts/respaldo/chino.woff2").stat().st_size)
