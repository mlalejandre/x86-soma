#!/usr/bin/env python3
"""SOMA_730_SINOPSIS: la franquicia de cada juego de la Juegoteca (Sonic, Mega Man, Pokemon...), de la base publica de libretro.

libretro-database (https://github.com/libretro/libretro-database) trae en metadat/franchise/<sistema>.dat la franquicia de cada ROM
de No-Intro (por su CRC, con su nombre en "comment"). Aqui se pasa ese nombre al titulo del catalogo (como lo hace
tools/juegoteca_catalogo.py: sin regiones, con "The" delante) y se escribe src/apps/juegoteca/sagas.tsv (consola, titulo, franquicia).
Lo lee tools/juegoteca_gen.py: la franquicia sale en la ficha y en el resumen de los juegos que todavia no tienen sinopsis escrita.
Una ficha escrita a mano (src/apps/juegoteca/<consola>.txt o sinopsis/<consola>.txt) puede poner la suya con "saga:".
Se ejecuta a mano cuando se quiere poner al dia (hace falta red para bajar la base):
    git clone --depth 1 --filter=blob:none --sparse https://github.com/libretro/libretro-database db
    (cd db && git sparse-checkout set --no-cone /metadat/franchise/)
    python3 tools/juegoteca_sagas.py --db db"""
import argparse, collections, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import juegoteca_catalogo as cat
import juegoteca_gen as gen

NO_ES_SAGA = {'Compilation', 'Unlicensed', 'Various', 'N/A', 'None', 'Homebrew', 'Demo'}
UNIFICA = {'Pokemon': 'Pokémon', 'Super Mario Bros': 'Super Mario', 'Super Mario Bros.': 'Super Mario', 'Mario': 'Super Mario'}

def franquicias(ruta):
    """{titulo visible normalizado: Counter(franquicia)}"""
    r = collections.defaultdict(collections.Counter)
    if not os.path.exists(ruta): return r
    t = open(ruta, encoding='utf-8', errors='replace').read()
    for b in re.finditer(r'game \((.*?)\n\)', t, re.S):
        bl = b.group(1)
        n = re.search(r'\bcomment "([^"]*)"', bl); f = re.search(r'\bfranchise "([^"]*)"', bl)
        if not n or not f: continue
        fr = UNIFICA.get(f.group(1).strip(), f.group(1).strip())
        if not fr or fr in NO_ES_SAGA: continue
        for nombre in cat.base(n.group(1)).split(' ~ '):
            r[gen.norma(cat.visible(nombre.strip()))][fr] += 1
    return r

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--db', required=True); a = ap.parse_args()
    filas = []
    for clave in gen.ORDEN:
        ruta = os.path.join(gen.DIR, clave + '.txt')
        sistema = next((l.split(':', 1)[1].strip() for l in open(ruta, encoding='utf-8') if l.startswith('libretro:')), '')
        fr = franquicias(os.path.join(a.db, 'metadat', 'franchise', sistema + '.dat'))
        n = 0
        for f in gen.lee_catalogo(clave):
            nombres = [f['titulo']] + [x for x in f.get('tambien', '').split('|') if x]
            c = collections.Counter()
            for x in nombres: c.update(fr.get(gen.norma(x), {}))
            if c: filas.append((clave, f['titulo'], c.most_common(1)[0][0])); n += 1
        print('%-5s %-45s %5d con franquicia' % (clave, sistema, n))
    with open(os.path.join(gen.DIR, 'sagas.tsv'), 'w', encoding='utf-8') as o:
        o.write('# SOMA_730_SINOPSIS: generado por tools/juegoteca_sagas.py con libretro-database (metadat/franchise). No editar.\n')
        o.write('# consola\ttitulo\tfranquicia\n')
        for r in filas: o.write('\t'.join(x.replace('\t', ' ') for x in r) + '\n')
    print('sagas.tsv: %d juegos' % len(filas))

if __name__ == '__main__':
    main()
