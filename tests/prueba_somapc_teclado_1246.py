#!/usr/bin/env python3
"""SOMA_1246_PC_TECLADO: el teclado de verdad, no la orden «teclea»: con DOS en cada ordenador de SOMA PC, QEMU aprieta las teclas (PS/2 y USB) con la ventana delante, y
lo escrito tiene que salir en la pantalla. Con varios nucleos, como en un portatil. Antes de teclear se mueve el raton y se pulsa en la pantalla del PC; en el 486, ademas, a
pantalla completa, y en el 386 tras pasar por otra ventana.
    PC_DOS=dos.img [NUCLEOS=4] [USB=1] python3 tests/prueba_somapc_teclado_1246.py [CARPETA de capturas] [modelos]"""
import os, re, shutil, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
TECLAS = ['v', 'e', 'r', 'ret'] + list('echo') + ['spc'] + list('hola') + ['1', '2', '3', 'ret']


def main():
    dos = os.environ.get('PC_DOS')
    if not dos or not os.path.exists(ISO):
        print('prueba_somapc_teclado_1246: hacen falta PC_DOS=disquete.img y build/x86_64/soma.iso'); return 2
    mods = [a for a in sys.argv[1:] if '/' not in a] or ['classic', '286', '386', '486', 'pentium', 'mmx']; cap = next((a for a in sys.argv[1:] if '/' in a), None); mal = 0
    with tempfile.TemporaryDirectory() as d:
        usb, raw, mon = (os.path.join(d, n) for n in ('usb.img', 's.txt', 'm'))
        subprocess.check_call(['mformat', '-C', '-T', '65536', '-h', '64', '-s', '32', '-v', 'PCDISCOS', '-i', usb, '::']); subprocess.check_call(['mcopy', '-i', usb, dos, '::dos.img'])
        o = ['@12000', 'abrir somapc', 'abrir somapc disco a /usb/PCDISCOS/dos.img']
        for x in mods:
            o += ['abrir somapc modelo ' + x, 'abrir somapc enciende', 'sleep 15000'] + (['abrir somapc completa', 'sleep 5000'] if x == '486' else ['abrir archivos', 'sleep 3000', 'abrir somapc', 'sleep 3000'] if x == '386' else []) + [ 'echo YA_' + x, 'sleep 12000', 'abrir somapc texto', 'abrir somapc informe', 'echo FIN_' + x, 'abrir somapc apaga', 'sleep 1500']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', os.environ.get('NUCLEOS', '4'), '-cdrom', ISO, '-boot', 'd', '-device', 'qemu-xhci,id=x', '-drive', 'if=none,id=u,format=raw,file=' + usb, '-device', 'usb-storage,drive=u,bus=x.0']
                             + (['-device', 'usb-kbd,bus=x.0'] if os.environ.get('USB') else []) + ['-smbios', 'type=1,serial=soma-auto', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(o), '-serial', 'file:' + raw, '-display', 'none', '-monitor', 'unix:%s,server,nowait' % mon, '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        def lee():
            return re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''

        def espera(t, s):
            for _ in range(s * 4):
                if t in lee():
                    return True
                time.sleep(0.25)
            return False
        try:
            k = None
            for x in mods:
                if not espera('[CMD] echo YA_' + x, 400):
                    print('  MAL  %s: no llega' % x); mal += 1; break
                if not k:
                    k = socket.socket(socket.AF_UNIX); k.connect(mon)
                for g in ['mouse_move -200 -200'] * 14 + ['mouse_move 50 38'] * 11 + ['mouse_button 1', 'mouse_button 0', 'mouse_move 9 5', 'mouse_move -6 3']:
                    k.send((g + '\n').encode()); time.sleep(0.06)
                for t in TECLAS:
                    k.send(('sendkey %s 120\n' % t).encode()); time.sleep(0.3)
                if cap:
                    os.makedirs(cap, exist_ok=True); k.send(('screendump %s/tec_%s.ppm\n' % (cap, x)).encode())
                ok = espera('[CMD] echo FIN_' + x, 120); t = lee().split('[CMD] echo YA_' + x)[-1]; ok = ok and re.search(r'echo hola123\s+hola123', t) is not None; mal += not ok
                print('  %s %s' % ('bien' if ok else 'MAL ', x))
                if not ok:
                    print(t[-2500:])
        finally:
            q.kill(); q.wait()
    print('prueba_somapc_teclado_1246: %s' % ('OK' if not mal else '%d fallos' % mal)); return 1 if mal else 0


if __name__ == '__main__':
    sys.exit(main())
