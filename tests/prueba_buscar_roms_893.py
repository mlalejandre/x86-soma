#!/usr/bin/env python3
"""SOMA_893_EXFAT_INDICE: medir una busqueda de ROM de verdad ("Buscar ROM" de la Juegoteca, por 'megadrive roms buscar').
Prepara un pendrive de SOMA con N ROM de Mega Drive (por defecto 3000, cabecera valida, nombres de largo normal) en
MODELOS/roms/megadrive y una caratula .png al lado de una de cada diez. Arranca SOMA en QEMU con el pendrive en un xHCI (como en el
portatil), pone las cuentas a cero, busca (la orden espera hasta 30 s y se repite hasta que la lista deja de crecer) y mira:
  - que la lista tiene las N ROM;
  - cuanto tardo (desde la primera orden hasta que la lista llega a N), con un limite;
  - lo que dice 'planificador usb cuentas': ordenes USB y lo que esperaron los hilos interactivos (con un limite).
Deja la salida en build/tests/prueba_buscar_roms_893.log.
    make ARCH=x86_64 && python3 tests/prueba_buscar_roms_893.py [imagen.iso] [ROM] [limite_s]"""
import os, re, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
NROM = int(sys.argv[2]) if len(sys.argv) > 2 else 3000
LIMITE_S = float(sys.argv[3]) if len(sys.argv) > 3 else 240.0
ESPERA_INTER_MAX_MS = 100.0
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd     # noqa: E402


def rom(i):
    b = bytearray(0x800)
    b[0x100:0x110] = b'SEGA MEGA DRIVE '
    b[0x120:0x130] = ('JUEGO %05d' % i).ljust(16).encode()
    b[0x150:0x160] = ('JUEGO %05d' % i).ljust(16).encode()
    b[0x180:0x18E] = b'GM %08d-00' % i
    return bytes(b)


def prepara(img):
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        dev = sd.Disco(f, sd.IMAGEN_SECT)
        sd.grabar(dev, b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        _, ps = sd.leer_mbr(dev)
        ex = sd.ExFat(dev, ps[2].lba, ps[2].n)
        ex.mkdirs('/roms/megadrive')
        png = b'\x89PNG\r\n\x1a\n' + bytes(64)
        for i in range(NROM):
            base = '/roms/megadrive/Juego de prueba numero %05d (Europe) (En,Fr,De)' % i
            ex.escribir(base + '.md', rom(i))
            if i % 10 == 0: ex.escribir(base + '.png', png)
        ex.cierra()


def main():
    if not os.path.exists(ISO):
        print('prueba_buscar_roms_893: falta', ISO); return 2
    d = tempfile.mkdtemp(prefix='soma_893_')
    raw, img = os.path.join(d, 's.txt'), os.path.join(d, 'pendrive.img')
    t0 = time.time(); prepara(img)
    print('  pendrive con %d ROM en MODELOS/roms/megadrive (%.0f s)' % (NROM, time.time() - t0))
    ordenes = ['@12000', 'planificador usb cuentas cero', 'echo B893_INI'] + ['megadrive roms buscar'] * 40 + \
              ['echo B893_B', 'planificador usb cuentas', 'escritorio latencia', 'echo B893_FIN']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,drive=u',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}',
                          '-display', 'none', '-no-reboot'], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: open(raw, 'rb').read().decode('utf-8', 'replace') if os.path.exists(raw) else ''
    texto = ''; t_ini = t_fin = None
    try:
        fin = time.time() + 2400
        while time.time() < fin and q.poll() is None:
            time.sleep(0.5)
            texto = leer()
            if t_ini is None and 'B893_INI\n' in texto.split('echo B893_INI')[-1]: t_ini = time.time()
            if t_ini is not None and t_fin is None:
                ns = [int(x) for x in re.findall(r'(\d+) juegos? en tu lista', texto)]
                if ns and ns[-1] >= NROM: t_fin = time.time()
            if 'B893_FIN\n' in texto.split('echo B893_FIN')[-1]:
                time.sleep(1); texto = leer(); break
    finally:
        q.kill(); q.wait()
        try: os.remove(img)
        except OSError: pass
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    open(os.path.join(RAIZ, 'build', 'tests', 'prueba_buscar_roms_893.log'), 'w').write(texto)
    fallos = []
    ns = [int(x) for x in re.findall(r'(\d+) juegos? en tu lista', texto)]
    i = texto.find('[CMD] planificador usb cuentas\n', texto.find('B893_B'))
    if i >= 0: print('\n'.join('  | ' + l for l in texto[i:texto.find('B893_FIN', i)].splitlines()[1:] if l.strip() and 'CMD' not in l))
    if not ns or ns[-1] != NROM: fallos.append('la lista tiene %s juegos (deberian ser %d)' % (ns[-1] if ns else 'ningun', NROM))
    if t_ini is None or t_fin is None: fallos.append('la busqueda no acabo')
    else:
        s = t_fin - t_ini
        print('  buscar %d ROM: %.1f s (%.1f ms por ROM)' % (NROM, s, 1000.0 * s / NROM))
        if s > LIMITE_S: fallos.append('la busqueda tardo %.0f s (limite %.0f s)' % (s, LIMITE_S))
    m = re.search(r'de hilos interactivos: \d+ \(([\d.]+) ms\), la mas larga ([\d.]+) ms', texto[i:] if i >= 0 else '')
    if not m: fallos.append('sin las cuentas del cerrojo de las unidades')
    elif float(m.group(2)) > ESPERA_INTER_MAX_MS: fallos.append('un hilo interactivo espero %s ms el cerrojo de las unidades (limite %.0f)' % (m.group(2), ESPERA_INTER_MAX_MS))
    if 'B893_FIN' not in texto: fallos.append('el sistema no termina las ordenes')
    for f in fallos: print('  FALLO', f)
    print('prueba_buscar_roms_893:', 'bien' if not fallos else 'MAL')
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
