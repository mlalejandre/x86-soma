#!/usr/bin/env python3
"""SOMA_1204_PC_DISCO: el disco C: de SOMA PC, en QEMU con un pendrive de SOMA de verdad (Mi unidad, exFAT): se crea, la Terminal copia
archivos en /usb/SOMA_PC, DOS los lee y escribe otro, que se ve desde SOMA con la maquina encendida (entonces SOMA no puede escribir) y al
apagarla; tras reiniciar SOMA, el disco sigue a la vista sin abrir la ventana. Al final se mira la imagen desde fuera.
Hace falta un disquete con DOS (docs/SOMA_PC.md dice como hacer uno):
    PC_DOS=dos.img python3 tests/prueba_somapc_disco_1204.py [CARPETA de capturas]"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
fallos = 0
CARTA = 'Hola desde SOMA, linea 1.\r\nLinea 2.\r\n'.encode()


def ck(ok, d):
    global fallos
    fallos += not ok
    print(('  bien  ' if ok else '  MAL   ') + d)


def arranca(d, img, ordenes, nombre, cap):
    raw, mon = os.path.join(d, nombre + '.txt'), os.path.join(d, nombre + '.sock')
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', os.environ.get('NUCLEOS', '2'), '-cdrom', ISO, '-boot', 'd', '-device', 'qemu-xhci,id=x',
                          '-drive', 'if=none,id=u,format=raw,file=' + img, '-device', 'usb-storage,bus=x.0,drive=u', '-smbios', 'type=1,serial=soma-auto',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', 'file:' + raw, '-display', 'none',
                          '-monitor', 'unix:%s,server,nowait' % mon, '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    hechas = set()

    def leer():
        return re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    for _ in range(int(os.environ.get('ESPERA', '400'))):
        time.sleep(1); s = leer()
        for n in re.findall(r'\[CMD\] echo (FOTO\w+)', s):
            if n not in hechas:
                hechas.add(n); k = socket.socket(socket.AF_UNIX); k.connect(mon); p = os.path.join(d, n + '.ppm'); k.send(('screendump %s\n' % p).encode()); time.sleep(1.5); k.close()
                if cap:
                    from PIL import Image
                    os.makedirs(cap, exist_ok=True); Image.open(p).save(os.path.join(cap, n.lower() + '.png'))
        if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1]:
            break
        if q.poll() is not None:
            break
    time.sleep(2); q.terminate()
    try:
        q.wait(10)
    except subprocess.TimeoutExpired:
        q.kill()
    s = leer()
    if cap:
        os.makedirs(cap, exist_ok=True); open(os.path.join(cap, nombre + '.txt'), 'w').write(s)
    return s


def sale(s, orden, n=0):
    p = s.split('[CMD] ' + orden + '\n')
    return p[n + 1].split('[CMD-FIN]')[0] if len(p) > n + 1 else ''


def main():
    dos = os.environ.get('PC_DOS')
    if not dos or not os.path.exists(ISO):
        print('prueba_somapc_disco_1204: hacen falta PC_DOS=disquete.img y build/x86_64/soma.iso'); return 2
    cap = sys.argv[1] if len(sys.argv) > 1 else None
    d = tempfile.mkdtemp(); img = os.path.join(d, 'pen.img')
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/DOS'); u.escribir('/DOS/dos.img', open(dos, 'rb').read()); u.escribir('/carta de Ana.txt', CARTA)
    C = '/usb/SOMA_PC'
    teclas = 'c:~cd cartas~dir~copy *.txt de_dos.txt~a:~copy command.com c:\\~'
    s = arranca(d, img, ['@15000', 'abrir somapc', 'abrir somapc crea 32', '@20000', 'abrir somapc estado', 'ls /usb', 'mkdir %s/CARTAS' % C, 'cp "/usuario/carta de Ana.txt" "%s/CARTAS/carta de Ana.txt"' % C,
                         'ls %s/CARTAS' % C, 'abrir somapc velocidad 6', 'abrir somapc disco a /usuario/DOS/dos.img', 'abrir somapc enciende', 'sleep 14000', 'abrir somapc teclea ' + teclas, 'sleep 12000',
                         'abrir somapc texto', 'echo FOTODOS', 'sleep 3000', 'ls %s' % C, 'cat %s/CARTAS/DE_DOS.TXT' % C, 'cp "/usuario/carta de Ana.txt" %s/NO.TXT' % C, 'abrir somapc apaga', 'sleep 2000',
                         'cp "/usuario/carta de Ana.txt" %s/SI.TXT' % C, 'ls %s' % C, 'archivos ' + C, 'sleep 4000', 'echo FOTOARCH', 'sleep 4000', 'sync', 'uptime'], 'uno', cap)
    ck('Disco 8086.img' in sale(s, 'abrir somapc estado'), 'el disco C: se crea en Mi unidad y queda puesto')
    ck('SOMA_PC' in sale(s, 'ls /usb'), 'sale en /usb')
    ck('carta de Ana.txt' in sale(s, 'ls %s/CARTAS' % C), 'la Terminal hace una carpeta en C: y copia un archivo con nombre largo')
    ck('CARTAD~1' in sale(s, 'abrir somapc texto').upper(), 'DOS lo ve, con su nombre corto')
    ck('COMMAND.COM' in sale(s, 'ls ' + C), 'encendida, SOMA ve lo que acaba de escribir DOS')
    ck('Hola desde SOMA' in sale(s, 'cat %s/CARTAS/DE_DOS.TXT' % C), 'y lo lee')
    ck('NO.TXT' not in sale(s, 'ls ' + C, 1) and 'SI.TXT' in sale(s, 'ls ' + C, 1), 'encendida no se escribe desde SOMA; apagada, si')
    s2 = arranca(d, img, ['@25000', 'ls /usb', 'ls ' + C, 'uptime'], 'dos', cap)
    ck('SOMA_PC' in sale(s2, 'ls /usb') and 'COMMAND.COM' in sale(s2, 'ls ' + C), 'tras reiniciar SOMA, C: esta a la vista sin abrir la ventana')
    ck('PANIC' not in s + s2, 'sin fallos del nucleo')
    with open(img, 'rb') as f:
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n); b = u.leer('/SOMA PC/Disco 8086.img')
    hd = os.path.join(d, 'c.img'); open(hd, 'wb').write(b)
    r = subprocess.run(['mtype', '-i', hd + '@@32256', '::/CARTAS/DE_DOS.TXT'], capture_output=True)
    ck(r.stdout.replace(b'\r', b'') == CARTA.replace(b'\r', b''), 'desde fuera, el archivo que escribio DOS esta entero')
    try:
        p = os.path.join(d, 'p.img'); open(p, 'wb').write(b[32256:])
        r = subprocess.run(['fsck.fat', '-n', p], capture_output=True, text=True); ck(r.returncode == 0, 'fsck.fat: sin errores')
        if r.returncode:
            print(r.stdout)
    except FileNotFoundError:
        print('  (sin fsck.fat: no se comprueba)')
    print('prueba_somapc_disco_1204:', 'OK' if not fallos else 'FALLOS')
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
