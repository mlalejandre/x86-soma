#!/usr/bin/env python3
"""SOMA_601_ACCESIBILIDAD: en QEMU con el escritorio de verdad.
  - el lector dice la ventana que pasa a ser la activa y, con Control+Alt+L (teclas de verdad por el monitor de QEMU), lee el texto
    de la ventana activa (Ajustes > Accesibilidad) en orden;
  - colores invertidos: la pantalla sale invertida (se compara con la normal);
  - lupa: aparece el recuadro ampliado junto al puntero.
    make && python3 tests/prueba_accesibilidad_601.py"""
import os, socket, subprocess, sys, tempfile, time
from PIL import Image

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(R, "build", "x86_64", "soma.iso")
fallos = 0


def ck(ok, desc):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), desc)


def main():
    d = tempfile.mkdtemp(); raw = d + '/s.txt'; mon = d + '/m.sock'
    cmds = "@9000;accesibilidad lector on;ajustes accesibilidad;echo LISTO;@7000;accesibilidad invertir on;echo INVERTIDO;@6000;" \
           "accesibilidad normal;accesibilidad lupa 3;echo LUPA;@6000;accesibilidad lupa off;accesibilidad lector off;echo FIN"
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + cmds, '-serial', f'file:{raw}', '-display', 'none',
                          '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: open(raw, 'rb').read().decode('utf-8', 'replace') if os.path.exists(raw) else ''

    def m(o, e=0.3):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()

    def espera(t, s=120):
        for _ in range(s * 2):
            if t in leer():
                return True
            time.sleep(0.5)
        return False
    try:
        ck(espera('LISTO'), "arranca el escritorio con Ajustes > Accesibilidad")
        time.sleep(3)
        for _ in range(8): m('mouse_move -200 -200', 0.03)
        for _ in range(3): m('mouse_move 150 120', 0.03)
        time.sleep(1); m('screendump /tmp/acc0.ppm', 1.5)
        m('sendkey ctrl-alt-l', 3)
        s = leer()
        i = max(s.rfind('[lector] ' + x) for x in ('A', 'L', 'S', 'C', 'V'))
        texto = ''
        if i >= 0:
            for l in s[i + 9:].split('\n'):
                if l.startswith('[') or l.startswith('DNS') or l.startswith('[CMD'): break
                texto += l + '\n'
        ck('[lector] ventana: Ajustes' in s, "al abrir Ajustes, el lector dice el nombre de la ventana")
        ck('Accesibilidad' in texto and 'Lupa' in texto and 'Teclas pegajosas' in texto, "Control+Alt+L lee la ventana activa")
        try:
            ok_orden = texto.index('Colores de la pantalla') < texto.index('Lupa (sigue') < texto.index('Teclas pegajosas') < texto.index('Lector de pantalla')
        except ValueError:
            ok_orden = False
        ck(ok_orden, "en el orden de la pantalla (de arriba abajo)")
        try:
            ok_col = texto.index('Fecha y hora') < texto.index('Colores de la pantalla')
        except ValueError:
            ok_col = False
        ck(ok_col, "por columnas: la barra lateral entera y luego la pagina")
        print(texto[:900])
        ck(espera('INVERTIDO', 30), "orden accesibilidad invertir on")
        time.sleep(2.5); m('screendump /tmp/acc1.ppm', 1.5)
        a = Image.open('/tmp/acc0.ppm').convert('RGB'); b = Image.open('/tmp/acc1.ppm').convert('RGB')
        W, H = a.size; pa, pb = a.load(), b.load(); n = inv = 0
        for y in range(40, H - 40, 7):
            for x in range(0, W, 7):
                n += 1; c0, c1 = pa[x, y], pb[x, y]
                if all(abs(255 - c0[k] - c1[k]) <= 12 for k in range(3)): inv += 1
        ck(inv > n * 0.85, "la pantalla sale con los colores invertidos (%d de %d puntos)" % (inv, n))
        ck(espera('LUPA', 30), "orden accesibilidad lupa 3")
        m('mouse_move 3 3', 0.2); m('mouse_move -3 -3', 0.2); time.sleep(2); m('screendump /tmp/acc2.ppm', 1.5)
        c = Image.open('/tmp/acc2.ppm').convert('RGB'); pc = c.load(); borde = 0
        for y in range(0, H, 2):
            for x in range(0, W, 2):
                r, g, bb = pc[x, y]
                if abs(r - 0x7D) < 6 and abs(g - 0xD3) < 6 and abs(bb - 0xFC) < 6: borde += 1
        ck(borde > 300, "aparece la lupa junto al puntero (%d puntos de su borde)" % borde)
        ck(espera('FIN', 30), "se quita todo")
    finally:
        q.terminate()
    print("prueba_accesibilidad_601:", "TODO BIEN" if not fallos else f"{fallos} fallos")
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit(main())
