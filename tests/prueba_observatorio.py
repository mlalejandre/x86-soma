#!/usr/bin/env python3
"""SOMA_1065_OBS_APP: el Observatorio en QEMU, entero: un Intel 8265 de mentira (bt_falso_8265.py, por usbredir) anuncia unos cuantos
aparatos, el proceso aislado btsvc los oye con exploracion pasiva, y salen en la orden «bluetooth observa» y en la ventana. Se
comprueba que mientras tanto SOMA no le pide al adaptador nada que emita.
    make ARCH=x86_64 && python3 tests/prueba_observatorio.py [CARPETA de capturas]"""
import math, os, random, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
from bt_falso_8265 import Falso, Perif

def ad(nombre=None, apar=None, fab=None, extra=b''):
    b = bytes([2, 0x01, 0x06])
    if nombre: n = nombre.encode(); b += bytes([len(n) + 1, 0x09]) + n
    if apar: b += bytes([3, 0x19, apar & 255, apar >> 8])
    if fab is not None: b += bytes([len(extra) + 3, 0xFF, fab & 255, fab >> 8]) + extra
    return b
r = lambda c, a=2: (lambda t: c + random.uniform(-a, a))
ENTORNO = [
    (bytes.fromhex('D127AA000001'), 1, ad('Pulsera Ana', 0xC1, 0x0157), lambda t: -58 + 9 * math.sin(t / 7) + random.uniform(-2, 2)),
    (bytes.fromhex('ACBC32000002'), 0, ad('Cascos', 0x941, 0x012D), r(-63)),
    (bytes.fromhex('E227AA000003'), 1, ad('Llavero', 0x240), r(-51)),
    (bytes.fromhex('5CF370000004'), 0, ad('TV Salon', 0x140, 0x0075), r(-71)),
    (bytes.fromhex('C927AA000005'), 1, ad(None, None, 0x004C, bytes([2, 0x15]) + bytes(20) + bytes([0xC5])), r(-66)),   # iBeacon
    (bytes.fromhex('4127AA000006'), 1, ad(None, None, 0x004C, b'\x10\x05\x01\x18\xaa\xbb\xcc'), r(-74)),
    (bytes.fromhex('5527AA000007'), 1, ad(None, None, 0x0006, b'\x01\x0f'), r(-84)),   # SOMA_1068_OBS_METADATOS: Microsoft dice que es un portatil
    (bytes.fromhex('6627AA000008'), 1, ad(None, None, 0x004C, b'\x10\x05\x01\x1c\xaa\xbb\xcc'), r(-69), ad('iPhone de Prueba')),   # SOMA_1066_OBS_NOMBRES: el nombre, solo si se le pregunta
    # SOMA_1068_OBS_METADATOS: un sensor que publica su medida (BTHome: pila 85 %, 21,43 grados, 48,05 %) y una baliza con enlace (Eddystone)
    (bytes.fromhex('C327AA000009'), 1, bytes([2, 0x01, 0x06, 12, 0x16, 0xD2, 0xFC, 0x40, 0x01, 85, 0x02, 0x5F, 0x08, 0x03, 0xC5, 0x12]), r(-60)),
    (bytes.fromhex('C427AA00000A'), 1, bytes([2, 0x01, 0x06, 3, 0x03, 0xAA, 0xFE, 11, 0x16, 0xAA, 0xFE, 0x10, 0xEE, 0x03]) + b'soma' + bytes([0x07]), r(-65)),
]
NE = len(ENTORNO)

def bloque(sal, o):
    p = sal.split('[CMD] ' + o + '\n'); return p[1].split('[CMD-FIN]')[0] if len(p) > 1 else ''

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None
    sr, dr = os.path.join(RAIZ, 'firmware', 'ibt-12-16.sfi'), os.path.join(RAIZ, 'firmware', 'ibt-12-16.ddc')
    f = Falso(open(sr, 'rb').read(), open(dr, 'rb').read()); f.entorno = ENTORNO; puerto = f.escucha()
    reloj = Perif(f, addr=bytes(reversed(bytes.fromhex('D127AA000001'))), nombre=b'Pulsera Ana'); reloj.anuncia = False   # SOMA_1067_OBS_PREGUNTA: la pulsera deja que se le pregunte
    ordenes = ['@9000', 'bluetooth enciende', 'bluetooth observa 8', 'bluetooth observa 6 nombres', 'bluetooth pregunta D1:27:AA:00:00:01 aleatoria', 'bluetooth pregunta 01:02:03:04:05:06', 'bluetooth observa 4', 'bluetooth observa 24', 'red observatorio', '@20000', 'echo FOTO1', '@4000', 'red observatorio demo', '@30000', 'echo FOTO2', '@4000', 'red observatorio posicion', 'red observatorio carga', 'red observatorio comprueba', '@66000', 'red observatorio informe', 'uptime']
    with tempfile.TemporaryDirectory() as d:
        raw, mon = os.path.join(d, 'serie.txt'), os.path.join(d, 'mon')
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd', '-device', 'qemu-xhci,id=x',
                              '-chardev', f'socket,id=bt,host=127.0.0.1,port={puerto},nodelay=on', '-device', 'usb-redir,chardev=bt,bus=x.0',
                              '-fw_cfg', f'name=opt/soma/ibt-12-16.sfi,file={sr}', '-fw_cfg', f'name=opt/soma/ibt-12-16.ddc,file={dr}', '-fw_cfg', 'name=opt/soma/sin_asistente,string=1',
                              '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def foto(n):
            s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2); p = os.path.join(d, n + '.ppm'); s.send(f'screendump {p}\n'.encode()); time.sleep(1.5); s.close()
            if cap:
                from PIL import Image
                Image.open(p).save(os.path.join(cap, n + '.png'))
        hechas = set()
        for _ in range(int(os.environ.get('ESPERA', '300'))):
            time.sleep(1); s = leer()
            for n in ('FOTO1', 'FOTO2'):
                if '[CMD] echo ' + n in s and n not in hechas: hechas.add(n); foto(n.lower())
            if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1]: break
            if q.poll() is not None: break
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        s = leer(); f.vivo = False
    emis = lambda o: [l for l in bloque(s, o).splitlines() if re.match(r'  [0-9A-F]{2}:', l)]      # una linea por emisor; debajo, con mas sangria, lo que dice de si mismo
    def dice(o, addr):                                                                             # la linea de metadatos de ese emisor ('' si no tiene)
        ls = bloque(s, o).splitlines()
        for i, l in enumerate(ls):
            if addr in l and i + 1 < len(ls) and ls[i + 1].startswith('      '): return ls[i + 1]
        return ''
    obs = bloque(s, 'bluetooth observa 8'); L = emis('bluetooth observa 8')
    L2 = emis('bluetooth observa 6 nombres'); O1, O3 = 'bluetooth observa 8', 'bluetooth observa 24'
    ritmos = [int(x) for x in re.findall(r'cada (\d+) ms', bloque(s, O3))]
    for l in bloque(s, 'red observatorio informe').strip().split('\n'): print('      | ' + l)
    for l in bloque(s, 'red observatorio carga').strip().split('\n'): print('      ' + l)      # SOMA_1075_OBS_HILOS: lo que gasta el servicio, a la vista
    pruebas = [
        ('oye a todos (%d)' % len(L), len(L) == NE),
        ('la pulsera, con su nombre y direccion fija al azar', any('D1:27:AA:00:00:01 aleatoria' in l and 'Pulsera Ana' in l for l in L)),
        ('los cascos, de direccion publica', any('AC:BC:32:00:00:02 fija' in l and 'Cascos' in l for l in L)),
        ('la baliza', any('C9:27:AA:00:00:05' in l and '[baliza]' in l for l in L)),
        ('varias medidas de cada uno', L and all(int(re.search(r'medidas (\d+)', l).group(1)) >= 6 for l in L)),
        ('mientras escucha no pide nada que emita (%s)' % (f.preguntas or 'nada'), not f.preguntas),
        ('sin preguntar, el que calla su nombre sale sin el', any('66:27:AA:00:00:08' in l and '(sin nombre)' in l for l in L)),
        ('preguntando (solo si se pide), lo dice', any('66:27:AA:00:00:08' in l and 'iPhone de Prueba' in l for l in L2)),
        ('preguntada, la pulsera dice quien es', all(x in bloque(s, 'bluetooth pregunta D1:27:AA:00:00:01 aleatoria') for x in ('nombre: Pulsera Ana', 'fabricante: Fabricante de Prueba', 'modelo: Modelo X1')) and reloj.sesiones == 1 and not reloj.con and not reloj.vinculado and sorted(reloj.leidos) == [0x2A00, 0x2A24, 0x2A29]),
        ('uno que no esta no contesta, y se dice', 'no contesta' in bloque(s, 'bluetooth pregunta 01:02:03:04:05:06')),
        ('y despues se sigue escuchando', len(emis('bluetooth observa 4')) == NE),
        ('el sensor publica su medida y se lee (%s)' % dice(O1, 'C3:27:AA:00:00:09').strip(), all(x in dice(O1, 'C3:27:AA:00:00:09') for x in ('21,4', '48 %', 'pila 85 %', 'Sensor BTHome', 'solo LE'))),
        ('la baliza dice su enlace', 'https://soma.com' in dice(O1, 'C4:27:AA:00:00:0A') and any('C4:27:AA:00:00:0A' in l and '[baliza]' in l for l in L)),
        ('los que callan su nombre dicen que clase de aparato son', 'iPhone, iPad o Mac' in dice(O1, '41:27:AA:00:00:06') and 'Ordenador' in dice(O1, '55:27:AA:00:00:07')),
        ('del estado de uso de un movil no sale nada', 'iPhone, iPad o Mac; solo LE' == dice(O1, '41:27:AA:00:00:06').strip()),
        ('cada cuanto se anuncia cada uno (%s)' % ritmos[:4], len(ritmos) >= NE - 2 and all(120 <= x <= 400 for x in ritmos)),
        ('el Observatorio se abre y saca las dos fotos', len(hechas) == 2),
        ('la comprobacion del equipo, sola, deja su informe (SOMA_1076_OBS_GRABADORA)', all(x in bloque(s, 'red observatorio informe') for x in ('comprobacion del equipo', 'medidas por segundo, sin foco', 'prioridad de fondo', 'Grabacion'))),
        ('el servicio corre de fondo, sobre copias, y dice lo que gasta (SOMA_1075_OBS_HILOS)', all(x in bloque(s, 'red observatorio carga') for x in ('prioridad de fondo', 'procesador en el ultimo segundo', 'sobre una copia', 'fuera del cerrojo'))),
        ('los calculos de la posicion, en texto (sin recorrido aun no hay anclas, y se dice)', all(x in bloque(s, 'red observatorio posicion') for x in ('posicion: no hay anclas', 'modelo: P = P0 - 10 n log10(d)', 's = 5 dB'))),
        ('el sistema sigue vivo', '[CMD] uptime' in s and 'PANIC' not in s and 'WATCHDOG' not in s and 'DANADA' not in s),
    ]
    mal = [n for n, ok in pruebas if not ok]
    for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
    if mal: print(obs); print(s[-2500:])
    print('prueba_observatorio: %d de %d' % (len(pruebas) - len(mal), len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__': sys.exit(main())
