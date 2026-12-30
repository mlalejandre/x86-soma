#!/usr/bin/env python3
"""SOMA_577_EMULADORES_FUERA: las cinco consolas emulan en su proceso de ring 3 (src/user/emusvc.c). SOMA arrancado en QEMU con dos
nucleos juega la ROM de prueba de cada una (Mega Drive, Master System, NES y Super Nintendo; la Game Gear es el mismo emulador que la
Master System; SOMA_690: y el Atari 2600), guarda y carga partida (el estado viaja por la region compartida), para el juego (el proceso se va) y comprueba que
la ventana muestra la imagen, que se emula en un nucleo secundario y que el sistema sigue respondiendo.
    make ARCH=x86_64 && python3 tests/prueba_consolas_577.py      (deja build/tests/consolas_577_*.png)"""
import shutil, os, re, socket, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')

def rom_md(ruta):
    t = open(os.path.join(RAIZ, 'tests', 'md_rom_prueba.h')).read()
    m = re.search(r'ROM_VDP\[\d+\] = \{(.*?)\};', t, re.S)
    b = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-f]{2})', m.group(1)))
    open(ruta, 'wb').write(b.ljust(0x20000, b'\0'))

def juego_py(ruta):   # SOMA_723_CREADOR_MD: el juego de ejemplo en Python (src/apps/mdpy_ref.c), compilado en el proceso de la consola
    t = open(os.path.join(RAIZ, 'src', 'apps', 'mdpy_ref.c')).read().split('const char MDPY_EJEMPLO[] =', 1)[1].split(';\n', 1)[0]
    txt = ''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', t)).encode().decode('unicode_escape')
    open(ruta, 'w').write(txt)

def rom_gen(script):
    return lambda ruta: subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', script), ruta], check=True)

def rom_md_zip(ruta):   # SOMA_738_ZIP: la ROM de la Mega Drive dentro de un .zip (deflate, en una carpeta)
    import zipfile
    rom_md(ruta + '.md')
    with zipfile.ZipFile(ruta, 'w', zipfile.ZIP_DEFLATED) as z: z.write(ruta + '.md', 'carpeta/Prueba Zip.md')

def cart_1402(ruta):   # SOMA_1402_NEOGEO_BIOS: el cartucho de tests/asm/ng_1402.s, en un .neo
    import struct
    t = open(os.path.join(RAIZ, 'tests', 'ng_cart_1402.h')).read().split('CART[', 1)[1]
    p = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-f]{2})', t)).ljust(0x1000, b'\xff')
    cab = bytearray(4096); cab[:4] = b'NEO\x01'; struct.pack_into('<I', cab, 4, len(p)); cab[44:55] = b'PRUEBA 1402'
    open(ruta, 'wb').write(bytes(cab) + p)

CONSOLAS = [('md', 'md', rom_md), ('mdzip', 'zip', rom_md_zip), ('md718', 'md', rom_gen('md_rom_718.py')),   # SOMA_718_MD_FLUIDEZ: 80 sprites y DMA en cada cuadro
            ('sms', 'sms', rom_gen('sms_rom_378.py')), ('nes', 'nes', rom_gen('nes_rom_379.py')),
            ('snes', 'sfc', rom_gen('snes_rom_380.py')), ('a26', 'a26', rom_gen('a26_rom_690.py')),   # SOMA_690_ATARI2600
            ('snesbanco', 'sfc', rom_gen('snes_banco_759.py')),   # SOMA_759_BANCO_SNES: la ROM pesada y megadrive medir
            ('sg', 'sg', rom_gen('sg_rom_703.py')),   # SOMA_703_SG1000
            ('coleco', 'col', lambda ruta: (subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', 'cv_rom_704.py'), ruta], check=True), subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', 'cv_bios_704.py'), ruta + '.bios'], check=True))),   # SOMA_704_COLECOVISION: con su BIOS de prueba
            ('msx', 'rom', lambda ruta: (subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', 'msx_rom_705.py'), ruta], check=True), subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', 'msx_bios_705.py'), ruta + '.bios'], check=True))),   # SOMA_705_MSX
            ('msxcb', 'rom', rom_gen('msx_rom_705.py')),   # SOMA_741_CBIOS: sin BIOS: la C-BIOS que trae SOMA
            ('cpc', 'sna', lambda ruta: (subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', 'cpc_prueba_736.py'), ruta + '.d'], check=True),
                                         shutil.copy(ruta + '.d/prueba_736.sna', ruta), shutil.copy(ruta + '.d/sistema_736.rom', ruta + '.bios'))),   # SOMA_736_AMSTRAD_CPC: una instantanea y la ROM del sistema de prueba
            ('c64', 'crt', lambda ruta: (subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', 'c64_prueba_744.py'), ruta + '.d'], check=True),
                                         shutil.copy(ruta + '.d/prueba_744.crt', ruta), shutil.copy(ruta + '.d/kernal_744.rom', ruta + '.bios'))),   # SOMA_744_COMMODORE64: el cartucho y el KERNAL de prueba
            ('pce', 'pce', rom_gen('pce_rom_706.py')),   # SOMA_706_PCENGINE
            ('gb', 'gb', rom_gen('gb_rom_707.py')), ('gbc', 'gbc', rom_gen('gb_rom_707.py')),   # SOMA_707_GAMEBOY: el mismo cartucho en las dos
            ('a78', 'a78', rom_gen('a78_rom_708.py')),   # SOMA_708_ATARI7800
            ('ws', 'ws', rom_gen('ws_rom_709.py')), ('wsc', 'wsc', rom_gen('ws_rom_709.py')),   # SOMA_709_WONDERSWAN
            ('gba', 'gba', rom_gen('gba_rom_710.py')),   # SOMA_710_GBA: con la BIOS de SOMA
            ('32x', '32x', rom_gen('s32x_rom_711.py')),   # SOMA_711_32X: con las BIOS de SOMA
            ('lynx', 'lnx', rom_gen('lynx_rom_712.py')),   # SOMA_712_LYNX: con la ROM de arranque de SOMA
            ('ngpc', 'ngc', rom_gen('ngp_rom_713.py')),   # SOMA_713_NGP: con la BIOS de SOMA
            ('ngcd', 'iso', lambda ruta: (subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', 'ngcd_disco_715.py'), ruta + '.d'], check=True),
                                          shutil.copyfile(os.path.join(ruta + '.d', 'prueba_715.iso'), ruta))),   # SOMA_715_NEOGEO_CD: un .iso, con la BIOS de SOMA
            ('megacd', 'iso', lambda ruta: (subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', 'mcd_disco_716.py'), ruta + '.d'], check=True),
                                            shutil.copyfile(os.path.join(ruta + '.d', 'prueba_716.iso'), ruta))),   # SOMA_716_MEGACD: un .iso, con la BIOS de SOMA
            ('mdpy', 'py', juego_py),   # SOMA_723_CREADOR_MD: un juego en Python
            ('neogeo', 'neo', lambda ruta: subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', 'ng_rom_692.py'), ruta, ruta + '.bios'], check=True)),   # SOMA_692_NEOGEO: y su BIOS de prueba
            ('neosoma', 'neo', cart_1402),   # SOMA_1402_NEOGEO_BIOS: sin BIOS: la de SOMA
            ('neozip', 'zip', lambda ruta: (subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', 'ng_rom_692.py'), ruta + '.neo', ruta + '.bios'], check=True),
                                            subprocess.run([sys.executable, os.path.join(RAIZ, 'tests', 'ng_zip_694.py'), ruta + '.neo', ruta + '.bios', ruta, ruta + '.bz'], check=True)))]   # SOMA_694: el .zip de MAME

def una(c):
    nombre, ext, hace = c
    png = os.path.join(RAIZ, 'build', 'tests', 'consolas_577_%s.png' % nombre)
    abre = 'megadrive qemu' + ('' if ext == 'md' else ' ' + ext)
    ordenes = ['@9000', abre, '@8000', 'megadrive', 'megadrive guarda 2', 'megadrive carga 2']
    if nombre == 'snes':                 # SOMA_695_FILTROS: la imagen CRT, hecha en el proceso de la consola
        ordenes += ['megadrive imagen crt', '@2500', 'megadrive imagen', 'megadrive imagen nitida']
    if nombre == 'snesbanco':            # SOMA_759_BANCO_SNES: medir mientras se juega, con la imagen CRT
        ordenes += ['megadrive medir', 'megadrive imagen crt', '@8000', 'megadrive medir', 'megadrive imagen nitida']
    if nombre == 'a26':                  # SOMA_691_ATARI_MANDOS: los interruptores de la consola
        ordenes += ['megadrive consola dif1', 'megadrive consola color', '@400', 'megadrive juegos', 'megadrive consola reset']
        ordenes += ['megadrive ficha', 'megadrive ficha Metal Slug']   # SOMA_696_JUEGOTECA
        ordenes += ['megadrive juegoteca a26', 'megadrive juegoteca tengo', 'megadrive nota pitfall 8', 'megadrive busca nazca', 'megadrive caratulas']   # SOMA_701
    if nombre == 'mdpy':                 # SOMA_723: comprobar el juego (se compila en un proceso de ring 3; en QEMU no hay /usuario para megadrive crea)
        ordenes += ['megadrive comprueba /tmp/qemu.py']
    if nombre == 'gb':                   # SOMA_731_DECONSTRUCTOR: desmontar el cartucho (en el proceso decosvc, ring 3) y volver a montarlo
        ordenes += ['megadrive deconstruye /tmp/qemu.gb', '@30000', 'megadrive deconstructor', 'megadrive reconstruye', '@3000', 'megadrive deconstructor']
    if nombre == 'md':                   # SOMA_734_DECONSTRUCTOR_MD: el Deconstructor de la Mega Drive, tambien en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.md', '@60000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre == 'sms':                  # SOMA_778_DECO_SMS: el Deconstructor de la Master System, en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.sms', '@90000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre == 'nes':                  # SOMA_777_DECO_NES: el Deconstructor de la NES, en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.nes', '@150000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre == 'snes':                 # SOMA_779_DECO_SNES: el Deconstructor de la Super Nintendo, en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.sfc', '@120000', 'megadrive deconstructor', 'megadrive reconstruye', '@8000', 'megadrive deconstructor']
    if nombre == 'pce':                  # SOMA_780_DECO_PCE: el Deconstructor de la PC Engine, en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.pce', '@120000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre == 'gba':                  # SOMA_781_DECO_GBA: el Deconstructor de la Game Boy Advance, en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.gba', '@150000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre == 'a26':                  # SOMA_782_DECO_A26: el Deconstructor de la Atari 2600, en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.a26', '@90000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre == 'sg':                   # SOMA_783_DECO_SG: el Deconstructor de la SG-1000, en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.sg', '@90000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre == 'msxcb':                # SOMA_784_DECO_MSX: el Deconstructor del MSX (con C-BIOS), en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.rom', '@90000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre == 'coleco':               # SOMA_785_DECO_CV: el Deconstructor de la ColecoVision (con la BIOS de prueba), en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.col', '@90000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre == 'a78':                  # SOMA_786_DECO_A78: el Deconstructor del Atari 7800, en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.a78', '@90000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre in ('neogeo', 'neozip', 'neosoma'):   # SOMA_1401_NEOGEO_INSPECTOR: medir lo que gasta el juego (antes del Deconstructor, que lo deja en pausa)
        ordenes += ['megadrive inspector', '@6000', 'megadrive inspector']
    if nombre == 'neogeo':               # SOMA_787_DECO_NG: el Deconstructor de la Neo Geo (con la BIOS de prueba), en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.neo', '@150000', 'megadrive deconstructor', 'megadrive reconstruye', '@15000', 'megadrive deconstructor']
    if nombre == 'ngpc':                 # SOMA_793_DECO_NGP: el Deconstructor de la Neo Geo Pocket, en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.ngc', '@90000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre == 'cpc':                  # SOMA_792_DECO_CPC: el Deconstructor del CPC (con la ROM del sistema de prueba), en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.sna', '@90000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre == 'c64':                  # SOMA_791_DECO_C64: el Deconstructor del C64 (con el KERNAL de prueba), en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.crt', '@90000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre == '32x':                  # SOMA_790_DECO_32X: el Deconstructor del 32X, en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.32x', '@150000', 'megadrive deconstructor', 'megadrive reconstruye', '@8000', 'megadrive deconstructor']
    if nombre == 'lynx':                 # SOMA_789_DECO_LYNX: el Deconstructor del Lynx, en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.lnx', '@90000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    if nombre in ('ws', 'wsc'):          # SOMA_788_DECO_WS: el Deconstructor de la WonderSwan (y de la Color), en el proceso decosvc
        ordenes += ['megadrive deconstruye /tmp/qemu.%s' % nombre, '@90000', 'megadrive deconstructor', 'megadrive reconstruye', '@6000', 'megadrive deconstructor']
    ordenes += ['@500', 'megadrive para', '@1500', 'megadrive']
    if nombre == 'md':                   # SOMA_726_JUGADOR: el agente que lanza juegos, por la orden soma (el mismo camino que el orbe)
        ordenes += ['soma pon el ultimo juego', '@6000', 'megadrive', 'megadrive pide pausa el juego', 'megadrive', 'megadrive pide quita la pausa',
                    'megadrive pide que juegos tengo de mega drive', 'megadrive pide quiero jugar al tetris de game boy', 'megadrive pide quiero jugar a qemu de mega drive',
                    '@3000', 'megadrive pide quiero jugar a qemu de mega drive en pantalla completa', '@1500', 'escritorio ventanas',   # SOMA_729
                    'megadrive pide cierra el juego', '@1500', 'megadrive',
                    'megadrive pide de que va chrono trigger', 'megadrive ficha bass masters classic']   # SOMA_730_SINOPSIS
    if nombre == 'md':                   # el emulador "se rompe" (se para su proceso): aviso, el juego se para y se puede volver a jugar
        ordenes += [abre, '@4000', 'megadrive mata', '@1000', 'megadrive', abre, '@4000', 'megadrive']
    ordenes += ['uptime']
    with tempfile.TemporaryDirectory() as d:
        hdd, raw, mon, ppm, r = (os.path.join(d, n) for n in ('hdd.img', 'serie.txt', 'mon.sock', 'p.ppm', 'rom.bin'))
        open(hdd, 'wb').truncate(256 << 20); hace(r)
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes).replace(',', ',,'),
                              '-fw_cfg', f'name=opt/soma/rom,file={r}',
                              *(['-fw_cfg', f'name=opt/soma/bios,file={r}.bios'] if ext in ('neo', 'zip', 'col', 'rom', 'sna', 'crt') and os.path.exists(r + '.bios') else []),   # SOMA_738: un .zip sin BIOS (no es de Neo Geo)
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: open(raw, 'rb').read().decode('utf-8', 'replace') if os.path.exists(raw) else ''
        def captura(ruta):
            try:
                s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.3)
                s.send(('screendump ' + ruta + '\n').encode()); time.sleep(2); s.close()
            except OSError: pass
        sal = ''
        for _ in range(int(os.environ.get('PLAZO', '200'))):
            time.sleep(1); sal = leer()
            if '[CMD] megadrive guarda 2' in sal: break
        captura(ppm)
        for _ in range(240):   # SOMA_731: el Deconstructor tarda (en QEMU sin aceleracion; SOMA_777: la NES, mas)
            time.sleep(1); sal = leer()
            if '[CMD] uptime' in sal and '[CMD-FIN]' in sal.split('[CMD] uptime')[-1]: break
        q.terminate()
        try: q.wait(5)
        except subprocess.TimeoutExpired: q.kill()
        datos = open(ppm, 'rb').read() if os.path.exists(ppm) else b''
    sal = re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', sal.replace('\r', ''))
    def bloque(o, n=1):
        partes = sal.split('[CMD] ' + o + '\n')
        return partes[n].split('[CMD-FIN]')[0] if len(partes) > n else ''
    colores = 0
    if datos.startswith(b'P6'):
        cab = datos.split(b'\n', 3); w, h = map(int, cab[1].split()); px = cab[3]
        vistos = set()
        for y in range(h // 4, h * 3 // 4, 3):
            for x in range(w // 4, w * 3 // 4, 3):
                i = (y * w + x) * 3; vistos.add(px[i:i + 3])
        colores = len(vistos)
        try:
            from PIL import Image
            Image.frombytes('RGB', (w, h), px[:w * h * 3]).save(png)
        except ImportError:
            pass
    estado = bloque('megadrive')
    pruebas = [
        ('%s: la ROM se abre' % nombre, 'jugando' in bloque('megadrive qemu' + ('' if ext == 'md' else ' ' + ext))),
        ('%s: se juega en un nucleo secundario (%s)' % (nombre, estado.split('\n')[0].strip()), 'Jugando:' in estado and 'núcleo 1' in estado),
        ('%s: guarda partida' % nombre, 'guardada en la ranura 2' in bloque('megadrive guarda 2')),
        ('%s: carga partida' % nombre, 'cargada de la ranura 2' in bloque('megadrive carga 2')),
        ('%s: parar el juego' % nombre, 'Jugando:' not in bloque('megadrive', 2) and 'Juego parado' in bloque('megadrive para')),
        ('%s: la ventana muestra el juego (%d colores)' % (nombre, colores), colores >= 3),
        ('%s: sin fallos de la consola' % nombre, nombre == 'md' or ('La consola se ha detenido' not in sal and 'dejado de responder' not in sal)),
        ('%s: el sistema sigue respondiendo' % nombre, 'Uptime' in bloque('uptime')),
    ]
    if nombre == 'mdpy':
        pruebas += [('mdpy: megadrive comprueba, en ring 3 (%s)' % bloque('megadrive comprueba /tmp/qemu.py').strip(), 'compila' in bloque('megadrive comprueba /tmp/qemu.py'))]
    if nombre == 'md':                   # SOMA_726_JUGADOR
        pruebas += [('md: el jugador: soma pon el ultimo juego (%s)' % bloque('megadrive', 3).strip()[:40], bloque('megadrive', 3).startswith('Jugando')),
                    ('md: el jugador: pausa (%s)' % bloque('megadrive pide pausa el juego').strip(), 'en pausa' in bloque('megadrive', 4)),
                    ('md: el jugador: que juegos tengo (%s)' % bloque('megadrive pide que juegos tengo de mega drive').strip(), 'qemu' in bloque('megadrive pide que juegos tengo de mega drive')),
                    ('md: el jugador: Tetris de Game Boy (%s)' % bloque('megadrive pide quiero jugar al tetris de game boy').strip()[:70], 'no tienes su ROM' in bloque('megadrive pide quiero jugar al tetris de game boy')),
                    ('md: el jugador: qemu de Mega Drive (%s)' % bloque('megadrive pide quiero jugar a qemu de mega drive').strip(), 'Abro' in bloque('megadrive pide quiero jugar a qemu de mega drive')),
                    ('md: el jugador: en pantalla completa (%s)' % [l.strip() for l in bloque('escritorio ventanas').splitlines() if 'Consolas' in l][:1], any('Consolas' in l and 'maximizada' in l for l in bloque('escritorio ventanas').splitlines())),
                    ('md: el jugador: cierra el juego (%s)' % bloque('megadrive pide cierra el juego').strip()[:40], 'Paro' in bloque('megadrive pide cierra el juego') and not bloque('megadrive', 5).startswith('Jugando')),
                    ('md: el jugador: de que va (%s)' % bloque('megadrive pide de que va chrono trigger').strip()[:60], 'Crono' in bloque('megadrive pide de que va chrono trigger')),   # SOMA_730
                    ('md: ficha con el resumen del catalogo', 'resumen del cat' in bloque('megadrive ficha bass masters classic'))]
    if nombre == 'gb':                   # SOMA_731
        d1, d2 = bloque('megadrive deconstructor'), bloque('megadrive deconstructor', 2)
        pruebas += [('gb: deconstruido en ring 3 (%s)' % d1.strip()[:90], 'deconstruido en' in d1 and 'ida y vuelta comprobada' in d1),
                    ('gb: reconstruida identica (%s)' % d2.strip()[-60:], 'reconstruida: id\u00e9ntica a la original' in d2)]
    if nombre in ('md', 'nes', 'sms', 'snes', 'pce', 'gba', 'a26', 'sg', 'msxcb', 'coleco', 'a78', 'neogeo', 'ws', 'wsc', 'lynx', '32x', 'c64', 'cpc', 'ngpc'):   # SOMA_734, SOMA_777, SOMA_778, SOMA_779, SOMA_780, SOMA_781, SOMA_782, SOMA_783, SOMA_784, SOMA_785, SOMA_786, SOMA_787, SOMA_788, SOMA_789, SOMA_790, SOMA_791, SOMA_792, SOMA_793
        d1, d2 = bloque('megadrive deconstructor'), bloque('megadrive deconstructor', 2)
        pruebas += [('%s: deconstruido en ring 3 (%s)' % (nombre, d1.strip()[:90]), 'deconstruido en' in d1 and 'ida y vuelta comprobada' in d1),
                    ('%s: reconstruida identica (%s)' % (nombre, d2.strip()[-60:]), 'reconstruida: id\u00e9ntica a la original' in d2)]
    if nombre in ('neogeo', 'neozip'):   # SOMA_1401
        i1, i2 = bloque('megadrive inspector'), bloque('megadrive inspector', 2)
        pruebas += [('%s: el inspector (%s)' % (nombre, ' / '.join(l.strip() for l in i2.strip().splitlines()[:2])),
                     'Midiendo' in i1 and '1 de 96 en la l\u00ednea' in i2 and 'Procesador: ' in i2 and 'Perro guardi\u00e1n: ATENCI\u00d3N' in i2)]   # la ROM de prueba tiene un sprite y nunca toca $300001
    if nombre == 'neosoma':              # SOMA_1402
        i2 = bloque('megadrive inspector', 2)
        pruebas += [('neosoma: juega con la BIOS de SOMA (%s)' % ' / '.join(l.strip() for l in i2.strip().splitlines()[-3:]), 'Procesador: ' in i2 and 'guardi\u00e1n: bien' in i2)]
    if nombre == 'snes':
        pruebas += [('snes: imagen CRT filtrada en ring 3 (%s)' % bloque('megadrive imagen').strip(), 'CRT (' in bloque('megadrive imagen') and 'filtrada en el proceso' in bloque('megadrive imagen'))]
    if nombre == 'snesbanco':            # SOMA_759_BANCO_SNES
        m = bloque('megadrive medir', 2)
        pruebas += [('snesbanco: megadrive medir empieza', 'Midiendo' in bloque('megadrive medir')),
                    ('snesbanco: el informe (%s)' % ' / '.join(l.strip() for l in m.strip().splitlines()[:3]),
                     'SOMA BANCO SNES (Super Nintendo)' in m and 'CRT a ' in m and re.search(r'emular un cuadro: media \d+,\d\d ms', m) is not None
                     and re.search(r'modo de imagen: media \d+,\d\d ms', m) is not None and re.search(r'[1-9]\d* dibujados', m) is not None
                     and 'entre cuadros que llegan a la ventana' in m)]
    if nombre == 'a26':
        pruebas += [
            ('a26: interruptores (%s)' % bloque('megadrive juegos').split('\n')[1].strip(),
             'dificultad 1 A, dificultad 2 B, blanco y negro, palanca' in bloque('megadrive juegos')),
            ('a26: Reset de la consola', 'Reset de la consola' in bloque('megadrive consola reset')),
            ('a26: en tu coleccion (%s)' % bloque('megadrive ficha').strip().split('\n')[-1], 'Tu colecci\u00f3n: Jugando' in bloque('megadrive ficha')),
            ('a26: la enciclopedia (Metal Slug)', 'Nazca' in bloque('megadrive ficha Metal Slug') and 'Neo Geo, 1996' in bloque('megadrive ficha Metal Slug')),
            ('a26: la Juegoteca del Atari (%d juegos)' % bloque('megadrive juegoteca a26').count('(Atari 2600'), bloque('megadrive juegoteca a26').count('(Atari 2600') >= 80 and 'qemu (Atari 2600)' in bloque('megadrive juegoteca tengo')),   # SOMA_714: el catalogo entero
            ('a26: tu nota', '8/10' in bloque('megadrive nota pitfall 8')),
            ('a26: buscar en la enciclopedia', 'Neo Turf Masters (Neo Geo, 1996)' in bloque('megadrive busca nazca')),
            ('a26: car\u00e1tulas', 'en tus carpetas' in bloque('megadrive caratulas')),
        ]
    if nombre == 'md718':                # SOMA_718_MD_FLUIDEZ: el contador dice los cuadros que se ven (en QEMU sin aceleracion, pocos)
        f = re.search(r'(\d+) fps', estado)
        pruebas += [('md718: cuadros que se ven por segundo (%s)' % (f.group(1) if f else '?'), f is not None and int(f.group(1)) > 0)]
    if nombre == 'md':
        pruebas += [
            ('md: si el emulador se rompe, se avisa', 'La consola se ha detenido' in bloque('megadrive mata')),
            ('md: y el juego se para', 'Jugando:' not in bloque('megadrive', 6)),          # SOMA_726: las 3 primeras, del jugador
            ('md: y se puede volver a jugar', 'Jugando:' in bloque('megadrive', 7)),
        ]
    return pruebas, sal

def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    with ThreadPoolExecutor(max_workers=int(os.environ.get('HILOS', '4'))) as ex:
        solo = os.environ.get('SOLO', '').split(',') if os.environ.get('SOLO') else None   # SOMA_734: SOLO=md,gb para probar unas pocas
        res = list(ex.map(una, [c for c in CONSOLAS if not solo or c[0] in solo]))
    total = mal = 0
    for pruebas, sal in res:
        malas = [n for n, ok in pruebas if not ok]
        for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
        if malas: print(sal[-int(os.environ.get("COLA", "2500")):])
        total += len(pruebas); mal += len(malas)
    print('prueba_consolas_577: %d de %d' % (total - mal, total))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
