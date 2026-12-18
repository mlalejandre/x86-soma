#!/usr/bin/env python3
"""SOMA_890_MEDIR_LECTURA: medir lo que cuesta LEER una carpeta grande del pendrive (la de las ROM), como "Buscar ROM".
Prepara un pendrive de SOMA con N ROM pequenas en MODELOS/roms (por defecto 3000, con nombres de largo normal), arranca SOMA en
QEMU con ese pendrive en un xHCI (como en el portatil) y ejecuta 'planificador lectura /modelos/roms 60' y despues
'planificador usb cuentas'. No pone limites de tiempo (es la medida de partida): comprueba que la medida sale entera y que sus
cuentas cuadran (la carpeta tiene N archivos, se miraron los de la muestra, listar lee al menos los sectores de la carpeta, cada
archivo cuesta lecturas USB). Deja la salida en build/tests/prueba_lectura_usb_890.log.
    make ARCH=x86_64 && python3 tests/prueba_lectura_usb_890.py [imagen.iso] [ROM]"""
import os, re, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
NROM = int(sys.argv[2]) if len(sys.argv) > 2 else 3000
MUESTRA = 60
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd     # noqa: E402


def prepara(img):
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        dev = sd.Disco(f, sd.IMAGEN_SECT)
        sd.grabar(dev, b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        _, ps = sd.leer_mbr(dev)
        mod = ps[2]                                   # MODELOS (exFAT): /modelos en SOMA
        ex = sd.ExFat(dev, mod.lba, mod.n)
        ex.mkdirs('/roms')
        cab = bytes(range(256)) * 4                   # 1 KiB: la medida solo lee la cabecera
        for i in range(NROM):
            ex.escribir('/roms/Juego de prueba numero %05d (Europe).md' % i, cab)
        ex.cierra()


def main():
    if not os.path.exists(ISO):
        print('prueba_lectura_usb_890: falta', ISO); return 2
    d = tempfile.mkdtemp(prefix='soma_890_')
    raw, img = os.path.join(d, 's.txt'), os.path.join(d, 'pendrive.img')
    t0 = time.time(); prepara(img)
    print('  pendrive con %d ROM en MODELOS/roms (%.0f s)' % (NROM, time.time() - t0))
    ordenes = ['@12000', 'echo L890_A', 'planificador lectura /modelos/roms %d' % MUESTRA, 'echo L890_B',
               'planificador usb cuentas', 'echo L890_FIN']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,drive=u',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}',
                          '-display', 'none', '-no-reboot'], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: open(raw, 'rb').read().decode('utf-8', 'replace') if os.path.exists(raw) else ''
    texto = ''
    try:
        fin = time.time() + 900
        while time.time() < fin and q.poll() is None:
            time.sleep(2)
            texto = leer()
            if 'L890_FIN' in texto:
                time.sleep(1); texto = leer(); break
    finally:
        q.kill(); q.wait()
        try: os.remove(img)
        except OSError: pass
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    open(os.path.join(RAIZ, 'build', 'tests', 'prueba_lectura_usb_890.log'), 'w').write(texto)
    fallos = []
    i = texto.find('Leer del pendrive la carpeta')
    j = texto.find('L890_FIN')
    if i >= 0:
        print('\n'.join('  | ' + l for l in texto[i:j if j > i else None].splitlines() if l.strip() and 'L890' not in l))
    m = re.search(r'Leer del pendrive la carpeta /modelos/roms \(archivos: (\d+), carpetas: (\d+)\)', texto)
    if not m: fallos.append('sin resultado de planificador lectura')
    else:
        if int(m.group(1)) != NROM: fallos.append('la carpeta tiene %s archivos (deberian ser %d)' % (m.group(1), NROM))
        ml = re.search(r'listarla \(contar y leer, como la Juegoteca\): ([\d.]+) ms, (\d+) lecturas USB \((\d+) sectores\)', texto)
        # cada ROM ocupa 4 entradas de 32 bytes (nombre de 39 letras): la carpeta, al menos NROM*128/512 sectores, leida dos veces
        if not ml: fallos.append('sin la linea de listar')
        elif int(ml.group(3)) < NROM * 128 // 512 * 2: fallos.append('listar lee %s sectores: menos que la carpeta dos veces' % ml.group(3))
        mp = re.search(r'por archivo, como Buscar ROM \(tamano, cabecera y 5 caratulas a su lado\): (\d+) de (\d+) \(1 de cada (\d+)', texto)
        if not mp or int(mp.group(1)) < MUESTRA // 2: fallos.append('no se midio la muestra de archivos')
        ma = re.search(r'media ([\d.]+) ms \(la ROM ([\d.]+) ms, las caratulas ([\d.]+) ms\), maxima ([\d.]+) ms; por archivo (\d+) lecturas USB', texto)
        if not ma: fallos.append('sin la media por archivo')
        elif int(ma.group(5)) == 0: fallos.append('cada archivo no cuesta ninguna lectura USB')
        if not re.search(r'un hilo interactivo que toca Mi unidad cada 100 ms: media [\d.]+ ms, maxima [\d.]+ ms \((\d+) veces\)', texto):
            fallos.append('sin la medida del hilo que toca Mi unidad')
        if not re.search(r'retraso al despertar de un hilo interactivo mientras tanto: media \d+\.\d ms, maxima \d+ ms', texto):
            fallos.append('sin el retraso al despertar')
        if texto.count('cerrojo de las unidades: tomado') < 2: fallos.append('faltan las cuentas de los cerrojos')
    if 'El pendrive desde el arranque' not in texto: fallos.append('sin planificador usb cuentas')
    if 'L890_FIN' not in texto: fallos.append('el sistema no termina las ordenes')
    for f in fallos: print('  FALLO', f)
    print('prueba_lectura_usb_890:', 'bien' if not fallos else 'MAL')
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
