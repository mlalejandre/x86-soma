#!/usr/bin/env python3
"""SOMA_605_COPIAS: en QEMU con un pendrive de SOMA de verdad (Mi unidad) y una memoria USB exFAT "COPIAS" de destino.
  1. copia de Mi unidad; 2. se cambia un archivo y se hace otra (incremental: solo ese); 3. se borra un archivo para siempre y se
  recupera de la copia en su sitio; 4. se restaura todo en una carpeta aparte; 5. con una contrasena mala, nada.
Desde fuera, con el equipo apagado: el contenido de los archivos no aparece en claro en el USB y lo restaurado es identico.
    make ARCH=x86_64 && python3 tests/prueba_copias_605.py"""
import os, random, re, struct, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools')); sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import soma_disco as sd
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)

def usb_copias(path, mib=96):
    n = mib * 2048
    with open(path, 'wb') as f:
        f.truncate((n + 2048) * 512)
        m = bytearray(512); struct.pack_into('<B3sB3sII', m, 446, 0, b'\0\0\0', 0x07, b'\0\0\0', 2048, n); m[510:512] = b'\x55\xAA'
        f.write(bytes(m))
    with open(path, 'r+b') as f:
        sd.exfat_formatear(sd.Disco(f, n + 2048), 2048, n, 'COPIAS')
    return n

def arranca(img, usb, ordenes, d):
    raw = os.path.join(d, 'serie.txt')
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,port=1,drive=u',
                          '-drive', f'if=none,id=c,file={usb},format=raw', '-device', 'usb-storage,bus=x.0,port=2,drive=c',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none', '-no-reboot'],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    for _ in range(int(os.environ.get("ESPERA", "600"))):
        time.sleep(1)
        s = leer()
        if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1]: break
    q.terminate()
    try: q.wait(10)
    except subprocess.TimeoutExpired: q.kill()
    return leer()

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    r = random.Random(605)
    grande = bytes(r.randrange(256) for _ in range(300000))
    U, D = '/usuario', '/usb/COPIAS'
    K = 'clave secreto605'
    espera = '@20000'
    ordenes = ['@4000', f'copia hacer {D} {K}', espera, 'copia estado',
               'python -c "__import__(\'soma\').escribir(\'/usuario/Docs/a.txt\',, \'contenido CAMBIADO de a\')"',
               f'copia hacer {D} {K}', espera, 'copia estado', f'copia lista {D}',
               f'papelera mueve {U}/Docs/grande.bin', 'papelera vacia',
               f'copia restaura {D} {U}/Docs/grande.bin en-su-sitio {K}', espera, 'copia estado',
               f'copia restaura {D} todo {K}', espera, 'copia estado',
               f'copia restaura {D} todo clave equivocada', '@8000', 'copia estado', 'uptime']
    with tempfile.TemporaryDirectory() as d:
        img = os.path.join(d, 'pendrive.img'); usb = os.path.join(d, 'copias.img')
        open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
        with open(img, 'r+b') as f:
            sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
            i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
            u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
            u.mkdirs('/Docs'); u.mkdirs('/Fotos/viaje')
            u.escribir('/Docs/a.txt', b'contenido secreto de a'); u.escribir('/Docs/grande.bin', grande)
            u.escribir('/Fotos/viaje/f.jpg', b'\xff\xd8 contenido secreto de la foto' * 50)
        nc = usb_copias(usb)
        s = arranca(img, usb, ordenes, d)
        with open(img, 'rb') as f:
            i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
            u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
            def lee(p):
                try: return u.leer(p)
                except sd.ErrorDisco: return None
            g = lee('/Docs/grande.bin'); ra = lee('/Restaurado ' + '%s/Docs/a.txt');
            rest = [p for p, es_dir, _ in u.recorrer('/') if p.startswith('/Restaurado ') and not es_dir]
            ra = next((lee(p) for p in rest if p.endswith('/Docs/a.txt')), None)
            rf = next((lee(p) for p in rest if p.endswith('/Fotos/viaje/f.jpg')), None)
        crudo = open(usb, 'rb').read()
        with open(usb, 'rb') as f:
            c = sd.ExFat(sd.Disco(f, nc + 2048), 2048, nc)
            conj = sorted(n for n, es_dir, _ in c.listar('/SOMA-copias') if es_dir and n[0].isdigit()) if c.existe('/SOMA-copias') else []
            dats = [sorted(x for x, _, _ in c.listar('/SOMA-copias/' + k) if x.endswith('.dat')) for k in conj]
    estados = re.findall(r'\[copias\] (.*)', s)
    print('   ', '\n    '.join(estados))
    ck(len(conj) == 2, 'dos copias en el USB (%s)' % conj)
    ck(len(dats) == 2 and len(dats[0]) == 3 and len(dats[1]) == 1, 'la segunda solo guarda lo cambiado (%s)' % [len(x) for x in dats])
    ck(b'contenido secreto' not in crudo and b'grande.bin' not in crudo and b'Docs/a.txt' not in crudo, 'nada en claro en el USB: ni el contenido ni los nombres')
    ck(g == grande, 'el archivo borrado para siempre vuelve, identico, a su sitio')
    ck(ra == b'contenido CAMBIADO de a' and rf == b'\xff\xd8 contenido secreto de la foto' * 50, 'restaurar todo: la ultima version de cada archivo, en una carpeta aparte')
    ck(any('Contrasena incorrecta' in e for e in estados), 'con una contrasena mala no se restaura nada')
    print('prueba_copias_605:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    if fallos: print(s[s.find('[CMD] copia'):][:4000])
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
