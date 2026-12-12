#!/usr/bin/env python3
"""SOMA_721_DESCARGAS: los juegos LIBRES que la Juegoteca puede descargar de un clic (src/apps/juegoteca/libres.tsv).

Sale de Homebrew Hub, el archivo comunitario de homebrew de gbdev: sus bases de datos son repositorios de git con cada juego en
una carpeta (la ROM, capturas y un game.json con su licencia). Solo entran los JUEGOS cuyo game.json declara una licencia que
permite redistribuirlos (MIT, GPL, Zlib, CC-BY..., MPL, Apache, 0BSD, Unlicense, WTFPL); los que no la declaran, no. Cada ROM se
descarga de raw.githubusercontent.com fijada a un commit concreto (lo descargado es exactamente lo comprobado aqui) y con su
SHA-256, que SOMA verifica antes de guardarla.

    git clone --filter=blob:limit=200k https://github.com/gbdev/database gb
    git clone --filter=blob:limit=200k https://github.com/gbadev-org/games gba
    python3 tools/juegoteca_libres.py gb gba            (reescribe src/apps/juegoteca/libres.tsv)"""
import hashlib, json, glob, os, re, subprocess, sys, urllib.parse
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SALIDA = os.path.join(RAIZ, 'src', 'apps', 'juegoteca', 'libres.tsv')
LIBRE = re.compile(r'^(MIT|GPL|LGPL|Zlib|CC-BY|CC0|WTFPL|Apache|0BSD|Unlicense|MPL|BSD)', re.I)
FUERA = {'gbcspelunky': 'licencia "CC-BY ish", derivado de otro juego', 'piugba': 'simulador con canciones de terceros'}
GENERO = {'Puzzle': 'Puzle', 'Platform': 'Plataformas', 'Action': 'Acción', 'RPG': 'Rol', 'Adventure': 'Aventura', 'Horror': 'Terror',
          'Shooter': 'Disparos', 'Racing': 'Carreras', 'Sports': 'Deportes', 'Strategy': 'Estrategia', 'Simulation': 'Simulación'}

def una(db, rep):
    com = subprocess.check_output(['git', '-C', db, 'rev-parse', 'HEAD']).decode().strip()
    filas = []
    for f in sorted(glob.glob(os.path.join(db, 'entries', '*', 'game.json'))):
        j = json.load(open(f, encoding='utf-8')); lic = (j.get('license') or '').strip()
        if j.get('typetag') != 'game' or not LIBRE.match(lic) or j['slug'] in FUERA: continue
        fs = [x for x in j.get('files', []) if x.get('playable')]
        if not fs: continue
        fn = ([x for x in fs if x.get('default')] or fs)[0]['filename']
        if j['slug'] == 'petris': fn = 'Petris.gbc'                     # la del navegador es Petris_web.gbc
        ruta = 'entries/%s/%s' % (j['slug'], fn)
        rom = subprocess.check_output(['git', '-C', db, 'show', 'HEAD:' + ruta])
        ext = fn.rsplit('.', 1)[-1].lower()
        con = 'gba' if ext == 'gba' else 'gbc' if ext == 'gbc' or (len(rom) > 0x143 and rom[0x143] in (0x80, 0xC0)) else 'gb'
        url = 'https://raw.githubusercontent.com/%s/%s/%s' % (rep, com, urllib.parse.quote(ruta))
        sc = (j.get('screenshots') or [''])[0]
        img = 'https://raw.githubusercontent.com/%s/%s/%s' % (rep, com, urllib.parse.quote('entries/%s/%s' % (j['slug'], sc))) if sc else ''
        gen = ', '.join(dict.fromkeys(GENERO[t] for t in j.get('tags', []) if t in GENERO)) or 'Homebrew'
        nom = os.path.basename(fn)
        filas.append([con, j['title'].strip(), (j.get('developer') or '').strip(), lic, gen, url, hashlib.sha256(rom).hexdigest(), str(len(rom)), img, nom])
    return filas

if __name__ == '__main__':
    if len(sys.argv) < 3: sys.exit(__doc__)
    filas = una(sys.argv[1], 'gbdev/database') + una(sys.argv[2], 'gbadev-org/games')
    with open(SALIDA, 'w', encoding='utf-8') as o:
        o.write('# SOMA_721_DESCARGAS: generado por tools/juegoteca_libres.py (Homebrew Hub, solo licencias libres declaradas). No editar.\n')
        o.write('# consola\ttitulo\tautor\tlicencia\tgenero\turl\tsha256\ttam\timagen\tarchivo\n')
        for f in filas: o.write('\t'.join(x.replace('\t', ' ') for x in f) + '\n')
    print('%s: %d juegos' % (SALIDA, len(filas)))
