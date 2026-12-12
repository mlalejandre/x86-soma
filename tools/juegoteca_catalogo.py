#!/usr/bin/env python3
"""SOMA_714_JUEGOTECA_COMPLETA: el catalogo completo de cada consola de la Juegoteca.

Las fichas escritas a mano (src/apps/juegoteca/<consola>.txt) tienen sinopsis y curiosidades, pero son unas pocas por consola. El
catalogo completo -todos los juegos que salieron para cada sistema, con su anio, desarrolladora, editora, genero, jugadores y el
nombre exacto de su caratula- sale de las bases publicas de libretro, que siguen las listas de No-Intro (y la de MAME para la Neo
Geo):
  - libretro-database (https://github.com/libretro/libretro-database): metadat/no-intro (los juegos y sus CRC) y metadat/developer,
    publisher, releaseyear, genre y maxusers (sus datos, por CRC); dat/SNK - Neo Geo.dat para la Neo Geo;
  - libretro-thumbnails (https://github.com/libretro-thumbnails/<sistema>): los nombres de las caratulas que hay (Named_Boxarts).
Se queda con lo que salio a la venta: fuera prototipos, betas, demos, piratas, sin licencia, homebrew, hacks y reediciones (Virtual
Console, recopilatorios...). Las versiones de cada region con el mismo titulo son un solo juego; la caratula es la de la mejor region
que tenga una (World, USA y Europa, USA, Europa, Japon...).

Escribe src/apps/juegoteca/catalogo/<consola>.tsv (una linea por juego: titulo, anio, desarrolla, edita, genero, jugadores, caratula,
otros nombres separados por |). Lo lee tools/juegoteca_gen.py, que le pone encima las fichas escritas a mano. Se ejecuta a mano
cuando se quiere poner al dia (no en la compilacion: hace falta red para bajar las listas):
    python3 tools/juegoteca_catalogo.py --db /ruta/libretro-database --miniaturas /ruta/con/<sistema>.lista
<sistema>.lista: los nombres de Named_Boxarts sin .png, uno por linea (git ls-tree del repositorio de libretro-thumbnails)."""
import argparse, os, re, sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIR = os.path.join(RAIZ, 'src', 'apps', 'juegoteca')

FUERA = re.compile(r'\((?:[^)]*\b(?:Unl|Aftermarket|Pirate|Proto|Beta|Demo|Sample|Program|Test|Kiosk|Debug|Hack|Homebrew|Competition|'
                   r'Promo|Possible Proto|Sega Channel|e-Reader)\b[^)]*)\)', re.I)
# reediciones (consola virtual, recopilatorios...): el juego cuenta, pero su caratula es la ultima opcion
REEDICION = re.compile(r'\((?:[^)]*\b(?:Virtual Console|Switch Online|Collection|Classic|Mega Drive 4|Retro-Bit|Digital|Evercade|'
                       r'Piko Interactive|Game no Kanzume|Sega Game Toshokan|Steam|Arcade Archives|Wii|GameCube|Nintendo Power|'
                       r'Capcom Town|Namco Museum|Anthology|Mini|NES Classic|SNES Classic|Limited Run|Columbus Circle)\b[^)]*)\)', re.I)
GENEROS = {'Platform': 'Plataformas', 'Action': 'Acción', 'Sports': 'Deportes', 'Role-playing (RPG)': 'Rol', 'Racing': 'Carreras',
           'Strategy': 'Estrategia', 'Adventure': 'Aventura', 'Puzzle': 'Puzle', "Shoot'em Up": 'Matamarcianos', 'Shooter': 'Disparos',
           'Board': 'Tablero', "Beat'em Up": 'Beat \'em up', "Beat 'em up": 'Beat \'em up', 'Fighting': 'Lucha', 'Simulation': 'Simulación',
           'Compilation': 'Recopilatorio', 'Gambling': 'Casino', 'Educational': 'Educativo', 'Pinball': 'Pinball', 'Card': 'Cartas',
           'Quiz': 'Preguntas', 'Sports with Animals': 'Deportes', 'Hunting and Fishing': 'Caza y pesca', 'Various': 'Varios',
           'Casual Game': 'Varios', 'Music / Dancing': 'Música', 'Lightgun Shooter': 'Pistola', 'Adult': 'Adultos', 'Thinking': 'Puzle'}
REGION = re.compile(r'\(((?:World|USA|Europe|Japan|Brazil|Korea|Asia|Australia|France|Germany|Spain|Italy|Netherlands|Sweden|Canada|'
                    r'UK|Taiwan|China|Russia|Hong Kong|Scandinavia|Portugal|Greece|Unknown|Argentina|Denmark|Finland|Norway|Mexico)'
                    r'(?:, (?:World|USA|Europe|Japan|Brazil|Korea|Asia|Australia|France|Germany|Spain|Italy|Netherlands|Sweden|Canada|UK|'
                    r'Taiwan|China|Russia|Hong Kong|Scandinavia|Portugal|Greece|Unknown|Argentina|Denmark|Finland|Norway|Mexico))*)\)')
SOLO_PIRATAS = {'Taiwan', 'China', 'Russia', 'Hong Kong', 'Unknown'}     # casi todo lo de alli es sin licencia
PRIORIDAD = ['(World)', '(USA, Europe', '(USA)', '(Europe)', '(USA,', '(Europe,', '(Japan, USA', '(Japan, Europe', '(Japan)', '(Japan,']

def libretro(n):
    return ''.join('_' if ch in '&*/:`<>?\\|"' else ch for ch in n)

def lee_dat(ruta, campo):
    """{crc: valor} de un metadat de libretro"""
    r = {}
    if not os.path.exists(ruta): return r
    t = open(ruta, encoding='utf-8', errors='replace').read()
    for b in re.finditer(r'game \((.*?)\n\)', t, re.S):
        bl = b.group(1)
        m = re.search(r'\b' + campo + r' (?:"([^"]*)"|(\S+))', bl); c = re.search(r'crc ([0-9A-Fa-f]{8})', bl)
        if m and c: r[c.group(1).upper()] = (m.group(1) if m.group(1) is not None else m.group(2)).strip()
    return r

def juegos_nointro(ruta):
    t = open(ruta, encoding='utf-8', errors='replace').read()
    for b in re.finditer(r'game \((.*?)\n\)', t, re.S):
        bl = b.group(1)
        n = re.search(r'\bname "([^"]*)"', bl); c = re.search(r'crc ([0-9A-Fa-f]{8})', bl); r = re.search(r'rom \( name "([^"]*)"', bl)
        if n: yield n.group(1), (c.group(1).upper() if c else ''), (r.group(1) if r else '')

def base(n):
    i = n.find(' (')
    return (n[:i] if i >= 0 else n).strip()

def visible(t):
    """"Addams Family, The - Pugsley's Scavenger Hunt" -> "The Addams Family - Pugsley's Scavenger Hunt" """
    partes = t.split(' - ')
    m = re.match(r'^(.*), (The|A|An|Les|Le|La|Die|Der|Das|El|Los|Las|Il)$', partes[0])
    if m: partes[0] = m.group(2) + ' ' + m.group(1)
    return ' - '.join(partes)

def prioridad(n):
    if REEDICION.search(n): return 5000
    for i, p in enumerate(PRIORIDAD):
        if p in n: return i * 10 + (5 if re.search(r'\((Rev|v\d)', n) else 0)
    return 999

def catalogo_nointro(db, sistema, miniaturas):
    ruta = os.path.join(db, 'metadat', 'no-intro', sistema + '.dat')
    if not os.path.exists(ruta): ruta = os.path.join(db, 'metadat', 'redump', sistema + '.dat')   # SOMA_715: los de CD
    if not os.path.exists(ruta): ruta = os.path.join(db, 'dat', sistema + '.dat')
    if not os.path.exists(ruta): sys.exit('no encuentro el dat de ' + sistema)
    datos = {k: lee_dat(os.path.join(db, 'metadat', k, sistema + '.dat'), campo) for k, campo in
             (('developer', 'developer'), ('publisher', 'publisher'), ('releaseyear', 'releaseyear'), ('genre', 'genre'), ('maxusers', 'users'))}
    grupos = {}
    for n, crc, rn in juegos_nointro(ruta):
        if n.startswith('[BIOS]') or FUERA.search(n) or FUERA.search(rn) or 'BIOS' in n: continue
        m = REGION.search(n)                                             # sin region de No-Intro: homebrew que libretro anade
        if not m or not (set(x.strip() for x in m.group(1).split(',')) - SOLO_PIRATAS): continue
        grupos.setdefault(base(n), []).append((n, crc))
    hay = set(miniaturas)
    por_base = {}
    for m in miniaturas: por_base.setdefault(base(m), []).append(m)
    out = []
    for b, vs in grupos.items():
        vs.sort(key=lambda x: (prioridad(x[0]), x[0]))
        car = next((libretro(n) for n, _ in vs if libretro(n) in hay), '')
        if not car:
            cand = sorted((m for m in por_base.get(libretro(b), []) if not FUERA.search(m)), key=lambda m: (prioridad(m), m))
            car = cand[0] if cand else ''
        def dato(k):
            for _, crc in vs:
                v = datos[k].get(crc)
                if v: return v
            return ''
        anio = dato('releaseyear'); anio = anio if re.fullmatch(r'(19[7-9]\d|20[0-2]\d)', anio or '') else ''
        gen = dato('genre'); gen = GENEROS.get(gen, '') if gen not in ('N/A', 'Demo') else ''
        us = dato('maxusers'); jug = '' if not us.isdigit() else ('1' if us == '1' else '1-' + us)
        nombres = [x.strip() for x in b.split(' ~ ')]                     # Redump: "ASO II - The Last Guardian ~ Alpha Mission II"
        out.append([visible(nombres[0]), anio, dato('developer'), dato('publisher'), gen, jug, car, '|'.join(nombres[1:])])
    return out

def catalogo_neogeo(db, miniaturas):
    t = open(os.path.join(db, 'dat', 'SNK - Neo Geo.dat'), encoding='utf-8', errors='replace').read()
    MALO = re.compile(r'prototype|bootleg|hack|homebrew|korean|development|NCI release|set \d+, |unofficial|decrypted|alternate', re.I)
    grupos = {}
    for b in re.finditer(r'game \((.*?)\n\)', t, re.S):
        bl = b.group(1)
        n = re.search(r'\bname "([^"]*)"', bl).group(1); p = re.search(r'publisher "([^"]*)"', bl)
        if MALO.search(n) or '[' in n: continue
        nombres = [x.strip() for x in re.split(r' [_/] ', base(n))]
        grupos.setdefault(nombres[0], []).append((n, p.group(1) if p else '', nombres[1:]))
    hay = set(miniaturas)
    out = []
    for b, vs in grupos.items():
        vs.sort(key=lambda x: (bool(re.search(r'\(set [2-9]|1st release|censored', x[0])), len(x[0]), x[0]))
        car = next((n for n, _, _ in vs if libretro(n) in hay), '')
        otros = list(dict.fromkeys(o for _, _, os_ in vs for o in os_))
        edita = vs[0][1].split(' / ')
        out.append([visible(b), '', edita[-1] if len(edita) > 1 else edita[0], edita[0], '', '', libretro(car) if car else '', '|'.join(otros)])
    return out

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--db', required=True); ap.add_argument('--miniaturas', required=True)
    a = ap.parse_args()
    os.makedirs(os.path.join(DIR, 'catalogo'), exist_ok=True)
    for f in sorted(os.listdir(DIR)):
        if not f.endswith('.txt'): continue
        clave = f[:-4]
        sistema = next((l.split(':', 1)[1].strip() for l in open(os.path.join(DIR, f), encoding='utf-8') if l.startswith('libretro:')), '')
        lista = os.path.join(a.miniaturas, sistema + '.lista')
        mini = [l.rstrip('\n') for l in open(lista, encoding='utf-8')] if os.path.exists(lista) else []
        filas = catalogo_neogeo(a.db, mini) if sistema == 'SNK - Neo Geo' else catalogo_nointro(a.db, sistema, mini)
        juntas = {}                                                       # el mismo titulo (por los "~" de Redump y No-Intro): uno solo
        for r in filas:
            o = juntas.get(r[0])
            if not o: juntas[r[0]] = r; continue
            for i in range(1, 7):
                if not o[i]: o[i] = r[i]
            o[7] = '|'.join(dict.fromkeys(x for x in (o[7] + '|' + r[7]).split('|') if x))
        filas = sorted(juntas.values(), key=lambda r: r[0].lower())
        with open(os.path.join(DIR, 'catalogo', clave + '.tsv'), 'w', encoding='utf-8') as o:
            o.write('# SOMA_714_JUEGOTECA_COMPLETA: generado por tools/juegoteca_catalogo.py con libretro-database y libretro-thumbnails (' + sistema + ')\n')
            o.write('# titulo\tanio\tdesarrolla\tedita\tgenero\tjugadores\tcaratula\totros\n')
            for r in filas: o.write('\t'.join(x.replace('\t', ' ').replace('\n', ' ') for x in r) + '\n')
        print('%-6s %-45s %5d juegos, %5d con caratula' % (clave, sistema, len(filas), sum(1 for r in filas if r[6])))

if __name__ == '__main__':
    main()
