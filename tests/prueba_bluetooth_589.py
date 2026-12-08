#!/usr/bin/env python3
"""SOMA_589_BLUETOOTH: el Bluetooth en QEMU con un Intel 8265 de mentira (tests/bt_falso_8265.py) conectado por usbredir.
SOMA lo encuentra en el USB, el proceso aislado btsvc le carga el firmware de verdad (firmware/ibt-12-16.sfi, por fw_cfg; el
adaptador falso comprueba cada byte y el parametro de arranque), lo pone en marcha y busca: salen los auriculares (con nombre del
EIR), el teclado (nombre pedido con Remote Name Request) y el raton LE; un nombre con caracteres de control y UTF-8 roto sale
limpio y un informe LE malformado no rompe nada. Apagar lo deja callado.
    make ARCH=x86_64 && python3 tests/prueba_bluetooth_589.py"""
import os, re, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
from bt_falso_8265 import Falso

def bloque(sal, o, n=1):
    p = sal.split('[CMD] ' + o + '\n')
    return p[n].split('[CMD-FIN]')[0] if len(p) > n else ''

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    sfi_r, ddc_r = os.path.join(RAIZ, 'firmware', 'ibt-12-16.sfi'), os.path.join(RAIZ, 'firmware', 'ibt-12-16.ddc')
    sfi, ddc = open(sfi_r, 'rb').read(), open(ddc_r, 'rb').read()
    f = Falso(sfi, ddc); puerto = f.escucha()
    ordenes = ['@9000', 'bluetooth', 'bluetooth buscar', 'bluetooth enciende', 'bluetooth', 'bluetooth buscar 5', 'bluetooth apaga', 'bluetooth', 'bluetooth diag', 'uptime']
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
    est0, bus0, enc = bloque(s, 'bluetooth'), bloque(s, 'bluetooth buscar'), bloque(s, 'bluetooth enciende')
    est1 = bloque(s, 'bluetooth', 2); bus = bloque(s, 'bluetooth buscar 5'); apa = bloque(s, 'bluetooth apaga'); est2 = bloque(s, 'bluetooth', 3)
    lineas = [l for l in bus.splitlines() if l.startswith('  ')]
    raro = [l for l in lineas if '06:05:04:03:02:01' in l]
    pruebas = [
        ('encuentra el adaptador Intel en el USB', '8087:0A2B (Intel)' in est0 and 'apagado' in est0),
        ('apagado no busca', 'apagado' in bus0),
        ('carga el firmware de verdad, byte a byte (%s)' % (f.mal[:2] or 'sin quejas del adaptador'), not f.mal and f.boot_param == f.bootp and f.estado == 'operativo'),
        ('manda la configuracion DDC', bytes(f.ddc_rec) == ddc),
        ('se enciende', enc.strip() == '' or 'encendido' in enc or 'no se pudo' not in enc),
        ('dice su direccion y el firmware operativo', 'C0:01:23:45:67:89' in est1 and 'variante 23 (operativo)' in est1),
        ('auriculares clasicos con su nombre (EIR)', any('Auriculares Soma' in l and '[auriculares]' in l and 'clasico' in l for l in lineas)),
        ('teclado clasico con el nombre pedido', any('Teclado K380' in l and '[teclado]' in l and '-80 dBm' in l for l in lineas)),
        ('raton LE con su apariencia', any('Raton MX' in l and '[raton]' in l and 'LE' in l for l in lineas)),
        ('un nombre con basura sale limpio (%s)' % (raro[0].strip() if raro else '-'), raro and '\x1b' not in raro[0] and '\x07' not in raro[0] and 'ñ' in raro[0]),
        ('el informe malformado no rompe nada (%d dispositivos)' % len(lineas), len(lineas) == 4),
        ('se apaga', 'apagado' in apa and 'estado: apagado' in est2),
        ('bluetooth diag cuenta lo que paso en el USB', 'Read Version: 37 0C' in bloque(s, 'bluetooth diag') and 'bulk entrada 0x82' in bloque(s, 'bluetooth diag')),
        ('el sistema sigue vivo', '[CMD] uptime' in s and 'PANIC' not in s),
    ]
    mal = [n for n, ok in pruebas if not ok]
    for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
    if mal:
        print(s[-1500:]); print(f.log[-6:]); print(f.mal, len(f.recibido), sum(1 for x in f.log if x[0]=='orden'), f.estado)
    print('prueba_bluetooth_589: %d de %d' % (len(pruebas) - len(mal), len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
