#!/usr/bin/env python3
"""SOMA_894_BUSQUEDA_UNA: una coleccion como la del autor. Prepara un pendrive de SOMA con N ROM de Mega Drive (por defecto 15000,
cabecera valida) repartidas en 25 carpetas de MODELOS/roms y una caratula .png al lado de una de cada diez. Arranca SOMA en QEMU con
el pendrive en un xHCI, ABRE la ventana de Consolas (su tick tambien recoge la busqueda: antes de este parche, la ventana y la
Terminal publicaban la misma lista a la vez y el sistema caia) y busca con 'megadrive roms buscar'. Mira:
  - que el sistema no cae y la lista tiene las N ROM;
  - cuanto tarda la busqueda (limite LIMITE_S);
  - 'escritorio latencia' durante la busqueda: la vuelta mas larga (limite VUELTA_MAX_MS, en QEMU) ;
  - que ningun hilo interactivo espera el cerrojo de las unidades mas de 100 ms;
  - SOMA_895: que la lista guardada (que se escribe en otro hilo) esta entera.
Deja la salida en build/tests/prueba_buscar_roms_894.log. Unos 6 minutos (3 preparando el pendrive).
    make ARCH=x86_64 && python3 tests/prueba_buscar_roms_894.py [imagen.iso] [ROM]"""
import os, re, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
NROM = int(sys.argv[2]) if len(sys.argv) > 2 else 15000
NCARP = 25
LIMITE_S = 120.0
VUELTA_MAX_MS = 1000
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
        for c in range(NCARP): ex.mkdirs('/roms/coleccion%02d' % c)
        png = b'\x89PNG\r\n\x1a\n' + bytes(64)
        for i in range(NROM):
            base = '/roms/coleccion%02d/Juego de prueba numero %05d (Europe) (En,Fr,De)' % (i % NCARP, i)
            ex.escribir(base + '.md', rom(i))
            if i % 10 == 0: ex.escribir(base + '.png', png)
        ex.cierra()


def main():
    if not os.path.exists(ISO):
        print('prueba_buscar_roms_894: falta', ISO); return 2
    d = tempfile.mkdtemp(prefix='soma_894_')
    raw, img = os.path.join(d, 's.txt'), os.path.join(d, 'pendrive.img')
    t0 = time.time(); prepara(img)
    print('  pendrive con %d ROM en %d carpetas (%.0f s)' % (NROM, NCARP, time.time() - t0))
    ordenes = ['@12000', 'megadrive ventana', '@4000', 'escritorio latencia', 'planificador usb cuentas cero', 'echo B894_INI',
               'megadrive roms buscar', 'echo B894_B', 'planificador usb cuentas', 'escritorio latencia', '@3000',
               'stat /etc/juegoteca_roms.txt', 'echo B894_FIN']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,drive=u',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}',
                          '-display', 'none', '-no-reboot'], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: open(raw, 'rb').read().decode('utf-8', 'replace') if os.path.exists(raw) else ''
    texto = ''; t_ini = t_fin = None
    try:
        fin = time.time() + 1500
        while time.time() < fin and q.poll() is None:
            time.sleep(0.5)
            texto = leer()
            if 'KERNEL PANIC' in texto: break
            if t_ini is None and 'B894_INI\n' in texto.split('echo B894_INI')[-1]: t_ini = time.time()
            ns = [int(x) for x in re.findall(r'(-?\d+) juegos? en tu lista', texto)]
            if t_ini is not None and t_fin is None and ns and ns[-1] >= NROM: t_fin = time.time()
            if 'B894_FIN\n' in texto.split('echo B894_FIN')[-1]:
                time.sleep(1); texto = leer(); break
    finally:
        q.kill(); q.wait()
        try: os.remove(img)
        except OSError: pass
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    open(os.path.join(RAIZ, 'build', 'tests', 'prueba_buscar_roms_894.log'), 'w').write(texto)
    fallos = []
    if 'KERNEL PANIC' in texto: fallos.append('el sistema cayo (KERNEL PANIC): ver build/tests/prueba_buscar_roms_894.log')
    ns = [int(x) for x in re.findall(r'(-?\d+) juegos? en tu lista', texto)]
    if not ns or ns[-1] != NROM: fallos.append('la lista tiene %s juegos (deberian ser %d)' % (ns[-1] if ns else 'ningun', NROM))
    if t_ini is None or t_fin is None: fallos.append('la busqueda no acabo')
    else:
        s = t_fin - t_ini
        print('  buscar %d ROM con Consolas abierta: %.1f s' % (NROM, s))
        if s > LIMITE_S: fallos.append('la busqueda tardo %.0f s (limite %.0f s)' % (s, LIMITE_S))
    i = texto.find('B894_B')
    m = re.search(r'escritorio: vuelta mas larga (\d+) ms; de 100 ms o mas: (\d+) de (\d+)', texto[i:] if i >= 0 else '')
    if not m: fallos.append('sin escritorio latencia')
    else:
        print('  escritorio mientras buscaba: vuelta mas larga %s ms; de 100 ms o mas: %s de %s' % m.groups())
        if int(m.group(1)) > VUELTA_MAX_MS: fallos.append('el escritorio se paro %s ms (limite %d en QEMU)' % (m.group(1), VUELTA_MAX_MS))
    m = re.search(r'de hilos interactivos: \d+ \(([\d.]+) ms\), la mas larga ([\d.]+) ms', texto[i:] if i >= 0 else '')
    if m and float(m.group(2)) > 100: fallos.append('un hilo interactivo espero %s ms el cerrojo de las unidades' % m.group(2))
    j = texto.find('[CMD] stat /etc/juegoteca_roms.txt')                # SOMA_895: la lista se escribe en otro hilo: tiene que estar
    nums = [int(x) for x in re.findall(r'\b(\d{5,})\b', texto[j:texto.find('B894_FIN', j)] if j >= 0 else '')]
    if not nums or max(nums) < NROM * 60: fallos.append('la lista guardada (/etc/juegoteca_roms.txt) no tiene las %d ROM' % NROM)
    else: print('  lista guardada: %d bytes' % max(nums))
    for f in fallos: print('  FALLO', f)
    print('prueba_buscar_roms_894:', 'bien' if not fallos else 'MAL')
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
