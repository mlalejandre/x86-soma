#!/usr/bin/env python3
"""SOMA_1203_PC_VENTANA: SOMA PC en QEMU, entero: la ventana, el proceso aislado y un disquete en un pendrive. Con el disquete de prueba
(tests/pc_prog_1202.h) comprueba lo que escribe la maquina; con PC_DOS=imagen.img, ademas, arranca ese DOS y teclea «ver» y «dir».
    make ARCH=x86_64 && python3 tests/prueba_somapc_1203.py [CARPETA de capturas]"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')


def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None
    dos = os.environ.get('PC_DOS')
    prog = bytes(int(x, 16) for x in re.findall(r'0x([0-9A-F]{2})', open(os.path.join(RAIZ, 'tests', 'pc_prog_1202.h')).read()))
    ordenes = ['@12000', 'abrir somapc', 'abrir somapc disco a /usb/PCDISCOS/prueba.img', 'abrir somapc enciende', 'sleep 5000', 'abrir somapc teclea aB', 'sleep 2000', 'abrir somapc texto', 'echo FOTO1', 'sleep 4000',
               'abrir somapc estado']
    if dos:
        ordenes += ['abrir somapc apaga', 'sleep 1500', 'abrir somapc modelo 486', 'abrir somapc disco a /usb/PCDISCOS/dos.img', 'abrir somapc enciende', 'sleep 15000', 'abrir somapc teclea ver~dir~', 'sleep 6000', 'abrir somapc texto', 'echo FOTO2', 'sleep 4000']
    ordenes += ['abrir somapc apaga', 'sleep 1000', 'abrir somapc estado', 'ps', 'uptime']
    with tempfile.TemporaryDirectory() as d:
        usb, raw, mon = os.path.join(d, 'usb.img'), os.path.join(d, 'serie.txt'), os.path.join(d, 'mon')
        fd = os.path.join(d, 'prueba.img')
        with open(fd, 'wb') as f:
            f.write(prog + bytes(1474560 - len(prog)))
        subprocess.check_call(['mformat', '-C', '-T', '65536', '-h', '64', '-s', '32', '-v', 'PCDISCOS', '-i', usb, '::'])
        subprocess.check_call(['mcopy', '-i', usb, fd, '::prueba.img'])
        if dos:
            subprocess.check_call(['mcopy', '-i', usb, dos, '::dos.img'])
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', os.environ.get('NUCLEOS', '2'), '-cdrom', ISO, '-boot', 'd', '-device', 'qemu-xhci,id=x',
                              '-drive', 'if=none,id=u,format=raw,file=' + usb, '-device', 'usb-storage,drive=u,bus=x.0',
                              '-smbios', 'type=1,serial=soma-auto', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', 'file:' + raw,
                              '-display', 'none', '-monitor', 'unix:%s,server,nowait' % mon], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)

        def leer():
            return re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''

        def foto(n):
            s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2)
            p = os.path.join(d, n + '.ppm'); s.send(('screendump %s\n' % p).encode()); time.sleep(1.5); s.close()
            if cap:
                from PIL import Image
                os.makedirs(cap, exist_ok=True); Image.open(p).save(os.path.join(cap, n + '.png'))
        hechas = set()
        for _ in range(int(os.environ.get('ESPERA', '240'))):
            time.sleep(1); s = leer()
            for n in ('FOTO1', 'FOTO2'):
                if '[CMD] echo ' + n in s and n not in hechas:
                    hechas.add(n); foto(n.lower())
            if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1]:
                break
            if q.poll() is not None:
                break
        q.terminate()
        try:
            q.wait(10)
        except subprocess.TimeoutExpired:
            q.kill()
        s = leer()
    if cap:
        open(os.path.join(cap, 'serie.txt'), 'w').write(s)
    tr = s.split('[CMD] abrir somapc texto\n')
    pan = tr[1].split('[CMD-FIN]')[0] if len(tr) > 1 else ''
    fin = s.split('[CMD] abrir somapc apaga')[-1]
    pruebas = [
        ('el disquete del pendrive arranca y ve la maquina', 'HOLA 0280 0061 4F12 0102 0001' in pan),
        ('las teclas llegan (a y Mayus+B)', 'TECLAS 1E61 3042' in pan),
        ('se apaga y su proceso termina', 'SOMA PC: apagado' in fin and 'somapc' not in fin.split('[CMD] ps')[-1].split('[CMD-FIN]')[0]),
        ('dice a cuanto va el procesador de verdad (SOMA_1279)', re.search(r'procesador de verdad: a \d{2,} MHz, ocupado al \d+ %', s) is not None),
        ('sin fallos del nucleo', 'PANIC' not in s and 'se ha detenido' not in s),
    ]
    if dos:
        pan2 = tr[2].split('[CMD-FIN]')[0] if len(tr) > 2 else ''
        pruebas.append(('DOS arranca y contesta a dir', 'COMMAND' in pan2 and 'bytes free' in pan2))
    mal = 0
    for n, ok in pruebas:
        print('  %s  %s' % ('bien' if ok else 'MAL ', n)); mal += not ok
    print('prueba_somapc_1203:', 'OK' if not mal else 'FALLOS')
    return 1 if mal else 0


if __name__ == '__main__':
    sys.exit(main())
