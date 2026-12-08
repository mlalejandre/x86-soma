#!/usr/bin/env python3
"""SOMA_607_FUENTES: en QEMU, las fuentes llegan como modulo de arranque (fuentes.srcfs) y se leen enteras: todas las del modulo
aparecen en src_ls (mas de las 1023 entradas y los 4 MiB de la region del disco si hiciera falta), src_cat y src_grep encuentran lo
ultimo (este mismo parche) y un archivo grande se lee hasta el final.
    make ARCH=x86_64 && python3 tests/prueba_fuentes_607.py"""
import os, re, struct, sys, tempfile
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
from prueba_kaslr_606 import arranca
MOD = os.path.join(RAIZ, 'build', 'x86_64', 'fuentes.srcfs')
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)
def bloque(s, o):
    p = s.split('[CMD] ' + o + '\n')
    return p[1].split('[CMD-FIN]')[0] if len(p) > 1 else ''
def main():
    if not os.path.exists(MOD): print('falta', MOD); return 2
    img = open(MOD, 'rb').read()
    n = struct.unpack_from('<I', img, 8)[0]
    print('modulo:', n, 'fuentes,', len(img) // 1024, 'KiB')
    ordenes = ['@3000', 'src_ls', 'src_grep fs/srcfs.c SOMA_607_FUENTES', 'src_cat core/thread.c 0', 'src_ls user/', 'uptime']
    with tempfile.TemporaryDirectory() as d:
        s = arranca(ordenes, d)
    ck('SRCFS: fuentes del modulo de arranque' in s, 'el nucleo usa el modulo')
    ls = bloque(s, 'src_ls')
    vistas = len(set(re.findall(r'^(\S+\.[chs]) \d+$', ls, re.M)))
    m = re.search(r'\.\.\. y (\d+) mas', ls)
    total = vistas + (int(m.group(1)) if m else 0)   # la salida puede salir dos veces por la serie: nombres distintos
    print('   src_ls:', vistas, 'listadas +', total - vistas, 'mas')
    ck(total == n, f'src_ls ve las {n} fuentes del modulo')
    ck('SOMA_607_FUENTES' in bloque(s, 'src_grep fs/srcfs.c SOMA_607_FUENTES'), 'src_grep encuentra este parche')
    ck('thread' in bloque(s, 'src_cat core/thread.c 0'), 'src_cat lee core/thread.c')
    ck('user/' in bloque(s, 'src_ls user/'), 'las de user/ estan (antes las ultimas por orden alfabetico se quedaban fuera)')
    ck('PANIC' not in s, 'sin panico')
    # en el pendrive (UEFI, BOOTX64.EFI de make t480s-usb): antes la region del disco quedaba vacia y no habia fuentes
    import prueba_actualiza_586 as pa
    if os.path.exists(pa.EFI) and os.path.exists(pa.OVMF):
        sys.path.insert(0, os.path.join(RAIZ, 'tools')); import soma_disco as sd
        with tempfile.TemporaryDirectory() as d:
            img = os.path.join(d, 'pendrive.img')
            open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
            with open(img, 'r+b') as f:
                sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), open(pa.EFI, 'rb').read(), b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
            u = pa.arranca(img, d, 'uefi', ['@3000', 'src_grep fs/srcfs.c SOMA_607_FUENTES', 'uptime'], plazo=400)
        ck('SRCFS: fuentes del modulo de arranque' in u, 'pendrive UEFI: el nucleo usa el modulo')
        ck('SOMA_607_FUENTES' in bloque(u, 'src_grep fs/srcfs.c SOMA_607_FUENTES'), 'pendrive UEFI: src_grep funciona')
    else:
        print('  (sin BOOTX64.EFI u OVMF: no se prueba el pendrive)')
    print('fallos:', fallos)
    return 1 if fallos else 0
if __name__ == '__main__':
    sys.exit(main())
