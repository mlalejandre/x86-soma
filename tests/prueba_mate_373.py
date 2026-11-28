#!/usr/bin/env python3
"""SOMA_373_MATEMATICO: el motor matematico dentro de SOMA arrancado en QEMU (sin FPU: todo en coma flotante por software):
la orden `calc` con aritmetica exacta, algebra, calculo, EDO, matrices, la funcion de la hoja PAGO, precision alta y errores; MATE() en
una celda de la hoja; el agente (orden `soma`) respondiendo un calculo con el motor sin modelo; y la ventana de la Calculadora con un
resultado (captura en build/tests/calculadora_373.png). Compara cada resultado con el valor exacto.
    make ARCH=x86_64 && python3 tests/prueba_mate_373.py"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')

CASOS = [
    ('calc 2^100', '= 1267650600228229401496703205376'),
    ('calc 1/3+1/6', '= 1/2 = 0.5'),
    ('calc 100!/98!', '= 9900'),
    ('calc sqrt(8)', '= 2*sqrt(2)'),
    ('calc sin(pi/6) + cos(pi/3)', '= 1'),
    ('calc resuelve(x^2-5x+6=0, x)', '[x = 2, x = 3]'),
    ('calc resuelve([x+y=3, x-y=1], [x, y])', '[x = 2, y = 1]'),
    ('calc deriva(x^3*sin(x), x)', 'x^3*cos(x) + 3*x^2*sin(x)'),
    ('calc integra(x*e^x, x)', 'x*e^x - e^x + C'),
    ('calc integra(1/(1+x^2), x, 0, 1)', 'pi/4'),
    ('calc limite(sin(x)/x, x, 0)', '= 1'),
    ('calc sumatorio(k^2, k, 1, n)', 'n^3/3 + n^2/2 + n/6'),
    ("calc edo(y''+y=0, y(0)=1, y'(0)=0)", 'y = cos(x)'),
    ('calc det([[1,2],[3,4]])', '= -2'),
    ('calc factoriza(600851475143)', '71 * 839 * 1471 * 6857'),
    ('calc PAGO(0.05/12, 360, -100000)', '536.821623012138'),
    ('calc aprox(pi, 30)', '3.14159265358979323846264338328'),
    ('calc a := 7', 'a = 7'),
    ('calc a^2 + 1', '= 50'),
    ('calc 1/0', 'error: division por cero'),
    ('hoja nueva', ''),
    ('hoja pon A1 =MATE("2^10+1")', ''),
    ('hoja ver A1', '1025'),
]
# el agente corre en segundo plano: su respuesta sale despues en la consola
AGENTE = [('soma cuanto es 37 por 48', '37 * 48 = 1776'), ('soma integral de x^2 entre 0 y 3', 'integra(x^2, x, 0, 3) = 9')]

def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    png = os.path.join(RAIZ, 'build', 'tests', 'calculadora_373.png')
    ordenes = ['@5000'] + [c[0] for c in CASOS] + [c[0] for c in AGENTE] + ['calculadora integra(sin(x)^2, x, 0, pi)', '@7000', 'uptime']
    with tempfile.TemporaryDirectory() as d:
        hdd, raw, mon, ppm = (os.path.join(d, n) for n in ('hdd.img', 'serie.txt', 'mon.sock', 'p.ppm'))
        open(hdd, 'wb').truncate(256 << 20)
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-cdrom', ISO, '-boot', 'd',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: open(raw, 'rb').read().decode('utf-8', 'replace') if os.path.exists(raw) else ''
        def captura(ruta):
            try:
                s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.3)
                s.send(('screendump ' + ruta + '\n').encode()); time.sleep(2); s.close()
            except OSError: pass
        sal = ''
        for _ in range(int(os.environ.get('PLAZO', '240'))):
            time.sleep(1); sal = leer()
            if '[CMD] uptime' in sal and '[CMD-FIN]' in sal.split('[CMD] uptime')[-1]: break
        captura(ppm)
        q.terminate()
        try: q.wait(5)
        except subprocess.TimeoutExpired: q.kill()
        datos = open(ppm, 'rb').read() if os.path.exists(ppm) else b''
    sal = re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', sal.replace('\r', ''))
    bloque = lambda o: sal.split('[CMD] ' + o + '\n')[-1].split('[CMD-FIN]')[0] if '[CMD] ' + o + '\n' in sal else ''
    amarillo = 0
    if datos.startswith(b'P6'):
        cab = datos.split(b'\n', 3); w, h = map(int, cab[1].split()); px = cab[3]
        for y in range(0, h, 2):
            for x in range(0, w, 2):
                i = (y * w + x) * 3; r, g, b = px[i], px[i + 1], px[i + 2]
                if r > 120 and g > 90 and b < 40 and r - b > 90: amarillo += 1          # la tecla "=" y las pestanas de la calculadora
        try:
            from PIL import Image
            Image.frombytes('RGB', (w, h), px[:w * h * 3]).save(png); print('captura:', png)
        except ImportError:
            open(png[:-4] + '.ppm', 'wb').write(datos)
    pruebas = [(o, e in bloque(o)) for o, e in CASOS if e]
    pruebas += [(o + '  (agente, sin modelo)', e in sal and 'necesito al modelo' not in sal.split('[CMD] ' + o)[-1].split('[JOB TID')[0]) for o, e in AGENTE]
    pruebas.append(('la calculadora abierta (tecla = amarilla: %d px)' % amarillo, amarillo > 150))
    pruebas.append(('el sistema sigue respondiendo', 'Uptime' in bloque('uptime')))
    mal = [n for n, ok in pruebas if not ok]
    for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n + ('' if ok else '   -> ' + bloque(n).strip()[:300]))
    if mal: print(sal[-4000:])
    print('prueba_mate_373: %d de %d' % (len(pruebas) - len(mal), len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
