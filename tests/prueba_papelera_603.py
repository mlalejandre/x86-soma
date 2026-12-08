#!/usr/bin/env python3
"""SOMA_603_PAPELERA: en QEMU con un pendrive de SOMA de verdad (Mi unidad, exFAT). Se mandan a la Papelera un archivo, otro con el
mismo nombre (se numera) y una carpeta con cosas dentro; se recuperan dos (vuelven a su sitio, tambien a una carpeta que ya no
existia) y se vacia la papelera. Con el equipo apagado se mira el pendrive desde fuera.
    make ARCH=x86_64 && python3 tests/prueba_papelera_603.py"""
import os, re, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools')); sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import soma_disco as sd
from prueba_compresor_588 import arranca, bloque
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    U = '/usuario'
    ordenes = ['@3000', f'papelera mueve {U}/Docs/carta.txt', f'papelera mueve {U}/Otros/carta.txt', f'papelera mueve {U}/Fotos',
               'papelera', 'papelera recupera carta.txt', 'papelera recupera Fotos', f'papelera mueve {U}/Docs/borrar.txt',
               'papelera', 'papelera vacia', 'papelera', 'uptime']
    with tempfile.TemporaryDirectory() as d:
        img = os.path.join(d, 'pendrive.img')
        open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
        with open(img, 'r+b') as f:
            sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
            i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
            u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
            u.mkdirs('/Docs'); u.mkdirs('/Otros'); u.mkdirs('/Fotos/viaje')
            u.escribir('/Docs/carta.txt', b'carta de Docs\n'); u.escribir('/Otros/carta.txt', b'carta de Otros\n')
            u.escribir('/Docs/borrar.txt', b'esta se va para siempre\n')
            u.escribir('/Fotos/viaje/f1.jpg', b'\xff\xd8' + b'x' * 5000); u.escribir('/Fotos/leeme.txt', b'fotos\n')
        s = arranca(img, ordenes, d)
        with open(img, 'rb') as f:
            i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
            u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
            def lee(r):
                try: return u.leer(r)
                except sd.ErrorDisco: return None
            docs = lee('/Docs/carta.txt'); otros = lee('/Otros/carta.txt')
            fotos = lee('/Fotos/viaje/f1.jpg'); fl = lee('/Fotos/leeme.txt')
            borrar = lee('/Docs/borrar.txt')
            pap = [n for n in (u.listar('/Papelera') if u.existe('/Papelera') else [])]
    b1 = bloque(s, 'papelera')
    ck('carta.txt' in b1 and 'carta (2).txt' in b1 and 'Fotos' in b1 and '/usuario/Otros/carta.txt' in b1,
       'tres cosas en la Papelera, la segunda carta numerada y cada una con su sitio de origen')
    ck('Recuperado en /usuario/Docs/carta.txt' in bloque(s, 'papelera recupera carta.txt'), 'recuperar la carta: vuelve a Docs')
    ck(docs == b'carta de Docs\n', 'la carta esta otra vez en Docs, entera')
    ck(otros is None, 'la otra carta sigue en la Papelera (no en Otros)')
    ck(fotos == b'\xff\xd8' + b'x' * 5000 and fl == b'fotos\n', 'la carpeta Fotos vuelve a su sitio con todo lo que tenia dentro')
    ck('borrados para siempre' in bloque(s, 'papelera vacia') and borrar is None and not pap, 'vaciar la Papelera borra para siempre (%s)' % pap)
    print('prueba_papelera_603:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    if fallos: print(s[s.find('[CMD] papelera'):][:2500])
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
