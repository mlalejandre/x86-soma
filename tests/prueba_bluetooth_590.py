#!/usr/bin/env python3
"""SOMA_590_BLUETOOTH_LE: emparejar y usar un raton de bajo consumo, en QEMU con el Intel 8265 de mentira (tests/bt_falso_8265.py,
con su RatonLE: SMP legacy Just Works de respondedor, GATT con el servicio HID y su Report Map protegido por cifrado). Se busca,
se empareja (cifra con la STK, recibe la LTK), se activan los informes y los movimientos llegan al raton del sistema; el raton se
va y vuelve solo (lista blanca) y se cifra con la LTK guardada; olvidarlo lo quita. Base: la prueba de la 589:
 con un Intel 8265 de mentira (tests/bt_falso_8265.py) conectado por usbredir.
SOMA lo encuentra en el USB, el proceso aislado btsvc le carga el firmware de verdad (firmware/ibt-12-16.sfi, por fw_cfg; el
adaptador falso comprueba cada byte y el parametro de arranque), lo pone en marcha y busca: salen los auriculares (con nombre del
EIR), el teclado (nombre pedido con Remote Name Request) y el raton LE; un nombre con caracteres de control y UTF-8 roto sale
limpio y un informe LE malformado no rompe nada. Apagar lo deja callado.
    make ARCH=x86_64 && python3 tests/prueba_bluetooth_590.py"""
import os, re, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
from bt_falso_8265 import Falso, RatonLE

def bloque(sal, o, n=1):
    p = sal.split('[CMD] ' + o + '\n')
    return p[n].split('[CMD-FIN]')[0] if len(p) > n else ''

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    sfi_r, ddc_r = os.path.join(RAIZ, 'firmware', 'ibt-12-16.sfi'), os.path.join(RAIZ, 'firmware', 'ibt-12-16.ddc')
    sfi, ddc = open(sfi_r, 'rb').read(), open(ddc_r, 'rb').read()
    f = Falso(sfi, ddc); f.raton = RatonLE(f); puerto = f.escucha()
    ordenes = ['@9000', 'bluetooth enciende', 'bluetooth buscar 4', 'bluetooth empareja D0:50:40:30:20:10', '@1600', 'bluetooth', '@9000', 'bluetooth',
               'bluetooth olvida 1', 'bluetooth estado', 'uptime']
    with tempfile.TemporaryDirectory() as d:
        raw = os.path.join(d, 'serie.txt')
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-device', 'qemu-xhci,id=x', '-chardev', f'socket,id=bt,host=127.0.0.1,port={puerto},nodelay=on', '-device', 'usb-redir,chardev=bt,bus=x.0',
                              '-fw_cfg', f'name=opt/soma/ibt-12-16.sfi,file={sfi_r}', '-fw_cfg', f'name=opt/soma/ibt-12-16.ddc,file={ddc_r}',
                              '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        for _ in range(int(os.environ.get('ESPERA', '240'))):
            time.sleep(1)
            s = leer()
            if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1]: break
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        s = leer(); f.vivo = False
    emp = bloque(s, 'bluetooth empareja D0:50:40:30:20:10'); st1 = bloque(s, 'bluetooth', 1); st2 = bloque(s, 'bluetooth', 2)
    olv = bloque(s, 'bluetooth olvida 1'); st3 = bloque(s, 'bluetooth estado')
    def num(t, pat):
        m = re.search(pat, t); return int(m.group(1)) if m else -1
    r = f.raton
    print(emp.strip()); print(st1.strip()); print(st2.strip())
    pruebas = [
        ('empareja el raton LE', 'emparejado y conectado' in emp),
        ('el primer cifrado es con la STK del emparejamiento', r.cifrados[:1] == [(True, True)]),
        ('queda vinculado y conectado como raton', 'Raton MX  [raton]  conectado' in st1),
        ('llegan sus informes (%d)' % num(st1, r'informes (\d+)'), num(st1, r'informes (\d+)') >= 3),
        ('acepta los parametros de conexion que pide y contesta a su GATT', r.param_ok and r.att_err),
        ('se va y vuelve solo (%d sesiones)' % r.sesiones, r.sesiones == 2),
        ('al volver cifra con la clave guardada (LTK, EDIV, Rand)', len(r.cifrados) >= 2 and r.cifrados[1] == (False, True)),
        ('y vuelven los informes (%d)' % num(st2, r'informes (\d+)'), num(st2, r'informes (\d+)') >= 6 and 'conectado' in st2),
        ('los movimientos llegan al raton del sistema (%d)' % num(st2, r'entrada: (\d+) movimientos'), num(st2, r'entrada: (\d+) movimientos') >= 6),
        ('olvidarlo lo quita', 'olvidado' in olv and 'vinculados' not in st3 and 'estado: encendido' in st3),
        ('el adaptador falso no se queja (%s)' % (f.mal[:2] or '-'), not f.mal),
        ('el sistema sigue vivo', '[CMD] uptime' in s and 'PANIC' not in s),
    ]
    mal = [n for n, ok in pruebas if not ok]
    for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
    if mal:
        print(s[-1500:]); print(f.log[-6:]); print(f.mal, len(f.recibido), sum(1 for x in f.log if x[0]=='orden'), f.estado)
    print('prueba_bluetooth_590: %d de %d' % (len(pruebas) - len(mal), len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
