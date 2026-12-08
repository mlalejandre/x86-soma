#!/usr/bin/env python3
"""SOMA_637_TACTIL_REAL: la pantalla tactil como es de verdad, en QEMU (con tests/tactil_falso.py por usbredir).
  1. Con el Contact ID declarado constante (el firmware de la Melfas/LG de los ThinkPad): un toque en la campana abre el centro de
     avisos y «tactil» lo explica.
  2. Una pantalla que no acepta el modo multitactil y sigue en modo raton: los toques llegan por su raton de emulacion y abren el
     mismo cajon; «tactil» dice que no lo acepto y cuenta los informes de modo raton.
  3. «tactil descriptor» saca el descriptor de informe en hexadecimal (para mandarlo si una pantalla no va).
    make ARCH=x86_64 && python3 tests/prueba_tactil_637.py"""
import os, re, socket, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
from tactil_falso import Tactil
from prueba_tactil_617 import arranca, campana, bloque
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)

def una(**op):
    from PIL import Image
    leer = lambda raw: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    d = tempfile.mkdtemp(); f = Tactil(1920, 1080, **op); puerto = f.escucha()
    q, raw, mon = arranca(['-chardev', f'socket,id=ts,host=127.0.0.1,port={puerto}', '-device', 'usb-redir,chardev=ts,bus=x.0'], d,
                          ['@9000', 'echo LISTO', '@40000', 'tactil descriptor', 'uptime'])
    def m(o, e=0.5):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
    cambio = 0; s = ''
    try:
        for _ in range(400):
            if '[CMD] echo LISTO' in leer(raw): break
            time.sleep(0.5)
        time.sleep(4)
        m(f'screendump {d}/a.ppm', 1.5); a = Image.open(f'{d}/a.ppm').convert('RGB')
        cx, cy = campana(a)
        f.toque(cx, cy); time.sleep(2)
        m(f'screendump {d}/b.ppm', 1.5); b = Image.open(f'{d}/b.ppm').convert('RGB')
        W = a.size[0]
        cambio = sum(1 for yy in range(60, 300, 2) for xx in range(max(0, cx - 220), min(W, cx + 220), 2) if a.getpixel((xx, yy)) != b.getpixel((xx, yy)))
        for _ in range(300):
            if '[CMD] uptime' in leer(raw): break
            time.sleep(0.5)
        time.sleep(1); s = leer(raw)
    finally:
        q.terminate()
    return s, cambio, f

def main():
    s, cambio, f = una(cid_cte=True)
    t = bloque(s, 'tactil descriptor'); print(t.strip()[:900])
    ck(cambio > 3000, 'Contact ID constante: un toque en la campana abre el centro de avisos (%d)' % cambio)
    ck('Contact ID declarado constante' in t and 'puesto (la pantalla lo acepto)' in t and f.modo == 2, 'tactil lo explica (y el modo multitactil esta puesto)')
    mi = re.search(r'Informes recibidos: (\d+) \(de dedos (\d+), de modo raton (\d+)', t)
    ck(bool(mi) and int(mi.group(2)) >= 3 and int(mi.group(3)) == 0, 'cuenta los informes de dedos (%s)' % (str(mi.groups()) if mi else '-'))
    hx = re.findall(r'^\s+((?:[0-9a-f]{2} ?)+)$', t.split('Descriptor de informe')[-1], re.M)
    desc = bytes.fromhex(''.join(hx).replace(' ', ''))
    ck(desc == f.desc, 'el descriptor sale entero e igual (%d de %d bytes)' % (len(desc), len(f.desc)))
    # la ELAN 04f3:2398 del T480s de verdad: informes de 116 bytes en paquetes de 64
    s, cambio, f = una(elan=True)
    t = bloque(s, 'tactil descriptor'); print(t.strip()[:400])
    ck('04f3:2398, multitactil, 10 dedos por informe' in t and 'X 0..3408 Y 0..1872' in t, 'la ELAN del T480s: 10 dedos, X 0..3408, Y 0..1872')
    mi = re.search(r'Informes recibidos: (\d+) \(de dedos (\d+), de modo raton (\d+), de otros informes (\d+), cortos (\d+)', t)
    ck(bool(mi) and int(mi.group(2)) >= 3 and int(mi.group(4)) == 0 and int(mi.group(5)) == 0, 'llegan enteros: ni partidos ni cortos (%s)' % (str(mi.groups()) if mi else '-'))
    ck(cambio > 3000, 'la ELAN: un toque en la campana abre el centro de avisos (%d)' % cambio)
    ck(re.search(r'toques [1-9]', t) is not None, 'cuenta el toque')
    s, cambio, f = una(rechaza_modo=True)
    t = bloque(s, 'tactil descriptor'); print(t.strip()[:500])
    ck(cambio > 3000, 'en modo raton: un toque en la campana abre el centro de avisos (%d)' % cambio)
    mi = re.search(r'de modo raton (\d+)', t)
    ck('NO LO ACEPTO' in t and bool(mi) and int(mi.group(1)) >= 3, 'tactil dice que no acepto el modo y cuenta los informes de raton')
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    print('prueba_tactil_637:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__': sys.exit(main())
