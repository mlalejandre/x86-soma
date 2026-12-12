#!/usr/bin/env python3
"""SOMA_736_AMSTRAD_CPC: el catalogo del Amstrad CPC para la Juegoteca. El CPC no esta en No-Intro (tools/juegoteca_catalogo.py):
su lista es la de clean-cpc-db que trae libretro-database (dat/Amstrad - CPC.dat: "Titulo (Editora) (Pais)", con el anio en el
nombre de cada .dsk) y las caratulas, las de libretro-thumbnails/Amstrad_-_CPC (Named_Boxarts).
Escribe src/apps/juegoteca/catalogo/cpc.tsv (el mismo formato que el resto). Se ejecuta a mano (hace falta red para las listas):
    python3 tools/juegoteca_cpc.py --dat "/ruta/libretro-database/dat/Amstrad - CPC.dat" --miniaturas cpc_boxarts.txt
cpc_boxarts.txt: los nombres de Named_Boxarts sin .png (git ls-tree del repositorio de libretro-thumbnails)."""
import argparse, os, re

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAIS = re.compile(r'^(France|Spain|Germany|Italy|Netherlands|Sweden|Denmark|Portugal|Russia|Poland|UK|Greece)$')
FUERA = re.compile(r'\b(Demo|Preview|Utility|Utilities|Magazine|Disc Mag|Diskmag|Cracked|Hack|Trainer|Compilation)\b', re.I)

def main():
    a = argparse.ArgumentParser(); a.add_argument('--dat', required=True); a.add_argument('--miniaturas', required=True)
    o = a.parse_args()
    cajas = set(l.strip() for l in open(o.miniaturas, encoding='utf-8') if l.strip())
    por_titulo = {}                                                   # "Titulo (1987)(Ocean)": por el titulo, la primera
    for c in sorted(cajas): por_titulo.setdefault(re.sub(r'\s*\(.*$', '', c).strip().lower(), c)
    juegos = {}
    nombre = None; anio = ''
    for l in open(o.dat, encoding='utf-8', errors='replace'):
        l = l.strip()
        m = re.match(r'name "(.*)"$', l)
        if m and nombre is None and not l.startswith('rom'): nombre = m.group(1); anio = ''; continue
        if l.startswith('rom (') and nombre:
            y = re.search(r'\((19[789]\d|20[0-2]\d)\)', l)
            if y and not anio: anio = y.group(1)
            continue
        if l == ')' and nombre:
            partes = re.findall(r'\(([^)]*)\)', nombre)
            titulo = re.sub(r'\s*\(.*$', '', nombre).strip()
            edita = partes[0] if partes and not PAIS.match(partes[0]) and not re.match(r'^\d{4}$', partes[0]) else ''
            pais = next((p for p in partes if PAIS.match(p)), '')
            if titulo and not FUERA.search(nombre):
                caja = nombre if nombre in cajas else '%s (%s)' % (titulo, edita) if '%s (%s)' % (titulo, edita) in cajas else titulo if titulo in cajas else por_titulo.get(titulo.lower(), '')
                j = juegos.get(titulo)
                if j is None or (j['pais'] and not pais) or (not j['caja'] and caja):   # la version sin pais (la inglesa) y con caratula
                    juegos[titulo] = {'anio': anio, 'edita': edita, 'caja': caja, 'pais': pais}
            nombre = None
    out = ['# SOMA_736_AMSTRAD_CPC: generado por tools/juegoteca_cpc.py con libretro-database (clean-cpc-db) y libretro-thumbnails (Amstrad - CPC)',
           '# titulo\tanio\tdesarrolla\tedita\tgenero\tjugadores\tcaratula\totros']
    for t in sorted(juegos, key=lambda s: s.lower()):
        j = juegos[t]
        out.append('\t'.join([t, j['anio'], '', j['edita'], '', '', j['caja'], '']))
    open(os.path.join(RAIZ, 'src', 'apps', 'juegoteca', 'catalogo', 'cpc.tsv'), 'w', encoding='utf-8').write('\n'.join(out) + '\n')
    print(len(juegos), 'juegos;', sum(1 for j in juegos.values() if j['caja']), 'con caratula')

if __name__ == '__main__':
    main()
