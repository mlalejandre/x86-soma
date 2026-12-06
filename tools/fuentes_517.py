#!/usr/bin/env python3
"""SOMA_517_FUENTES: genera los subconjuntos TrueType de src/fonts/extra/ (los que van dentro del sistema).

Uso (en un equipo con fontTools y las fuentes instaladas, p. ej. Debian/Ubuntu con fonts-* ):
    python3 tools/fuentes_517.py [--origen DIR...]
Solo familias SIN nombre reservado (Reserved Font Name de la OFL): un subconjunto es una version modificada y no podria llevar ese
nombre. Por eso no estan Lora, Source Sans, Carlito, Bitter ni Anonymous Pro. Liberation Serif no se genera aqui: es la del navegador.
Cada cara se reduce a latin (ASCII, Latin-1, Latin Extended-A), puntuacion tipografica, euro y flechas; sin hinting ni tablas de
maquetacion (SOMA no las usa); las fuentes variables se fijan en peso 400 (regular) y 700 (negrita). Todas son libres (SIL OFL 1.1,
Apache 2.0 o la licencia de DejaVu/Bitstream Vera): ver docs/FUENTES_517_LICENCIAS.md.
"""
import argparse, os, sys, io
from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEST = os.path.join(RAIZ, 'src', 'fonts', 'extra')
ORIGEN = ['/usr/share/fonts/truetype', '/usr/share/fonts/truetype/google-fonts/ofl']

UNICODES = (list(range(0x20, 0x7F)) + list(range(0xA0, 0x180)) + list(range(0x2010, 0x2028)) + list(range(0x2030, 0x203B)) +
            [0x20AC, 0x2122, 0x2190, 0x2191, 0x2192, 0x2193, 0x2212, 0x2026, 0x00B7, 0x0131, 0x02C6, 0x02DC, 0xFB01, 0xFB02])

# clave, archivo regular, archivo negrita (o None), ejes de la variable {eje: valor} para regular y negrita
FAMILIAS = [
    ('roboto',      'roboto/Roboto[wdth,wght].ttf',            None, {'wght': 400, 'wdth': 100}, {'wght': 700, 'wdth': 100}),
    ('opensans',    'opensans/OpenSans[wdth,wght].ttf',        None, {'wght': 400, 'wdth': 100}, {'wght': 700, 'wdth': 100}),
    ('firasans',    'firasans/FiraSans-Regular.ttf',           'firasans/FiraSans-Bold.ttf', None, None),
    ('montserrat',  'montserrat/Montserrat[wght].ttf',         None, {'wght': 400}, {'wght': 700}),
    ('dmsans',      'dmsans/DMSans[opsz,wght].ttf',            None, {'wght': 400, 'opsz': 14}, {'wght': 700, 'opsz': 14}),
    ('comicrelief', 'comicrelief/ComicRelief-Regular.ttf',     'comicrelief/ComicRelief-Bold.ttf', None, None),
    ('anton',       'anton/Anton-Regular.ttf',                 None, None, None),
    ('archivoblack','archivoblack/ArchivoBlack-Regular.ttf',   None, None, None),
    ('dejavuserif', 'dejavu/DejaVuSerif.ttf',                  'dejavu/DejaVuSerif-Bold.ttf', None, None),
    ('caladea',     'crosextra/Caladea-Regular.ttf',           'crosextra/Caladea-Bold.ttf', None, None),
    ('crimson',     'crimsontext/CrimsonText-Regular.ttf',     'crimsontext/CrimsonText-Bold.ttf', None, None),
    ('gelasio',     'gelasio/Gelasio[wght].ttf',               None, {'wght': 400}, {'wght': 700}),
    ('cardo',       'cardo/Cardo-Regular.ttf',                 'cardo/Cardo-Bold.ttf', None, None),
]

def busca(rel, origenes):
    for o in origenes:
        p = os.path.join(o, rel)
        if os.path.exists(p): return p
    sys.exit('no encuentro ' + rel)

def reduce(ruta, ejes, salida):
    f = TTFont(ruta)
    if 'fvar' in f:
        ejes_f = {a.axisTag for a in f['fvar'].axes}
        lim = {k: v for k, v in (ejes or {}).items() if k in ejes_f}
        for a in f['fvar'].axes:
            lim.setdefault(a.axisTag, a.defaultValue)
        f = instancer.instantiateVariableFont(f, lim, updateFontNames=False)
    opt = subset.Options()
    opt.hinting = False; opt.layout_features = []; opt.name_IDs = [0, 1, 2, 3, 4, 5, 6, 13, 14]; opt.notdef_outline = True
    opt.drop_tables += ['DSIG', 'GSUB', 'GPOS', 'GDEF', 'kern', 'STAT', 'MVAR', 'HVAR', 'VVAR', 'avar', 'fvar', 'gvar', 'cvar', 'meta', 'FFTM']
    s = subset.Subsetter(opt); s.populate(unicodes=UNICODES); s.subset(f)
    if 'glyf' not in f: sys.exit(ruta + ': no es TrueType con glyf')
    b = io.BytesIO(); f.save(b); open(salida, 'wb').write(b.getvalue())
    return len(b.getvalue())

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--origen', action='append', default=[]); a = ap.parse_args()
    org = a.origen + ORIGEN
    os.makedirs(DEST, exist_ok=True)
    total = 0
    for clave, reg, neg, er, en in FAMILIAS:
        total += reduce(busca(reg, org), er, os.path.join(DEST, clave + '.ttf'))
        if neg or en: total += reduce(busca(neg or reg, org), en, os.path.join(DEST, clave + '-b.ttf'))
    print('fuentes: %d familias, %d KB' % (len(FAMILIAS), total // 1024))

if __name__ == '__main__':
    main()
