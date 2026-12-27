#!/usr/bin/env python3
"""SOMA_1229_MAQ_HILOS: SOMA PC y SOMA MAC junto a lo demas, en QEMU: al encenderlos con el teclado el escritorio sigue vivo; con el teclado y la Terminal a la vez sale un solo
proceso; encender y apagar muchas veces, cambiando de disco en marcha, no deja nada colgado; y apagados devuelven la memoria.
Con NUCLEOS=4 (SOMA_1240_MAQ_NUCLEO), cada maquina corre en un nucleo para ella sola: lo mismo, y que se lo dan y lo devuelve.
    make ARCH=x86_64 && [NUCLEOS=4] python3 tests/prueba_hilos_1229.py [CARPETA]"""
import os, re, socket, subprocess, sys, tempfile, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prueba_somapc_disco_1204 as p4
from prueba_somapc_disco_1204 import ck, sd, ISO, RAIZ

L = 'escritorio latencia'
NU = os.environ.get('NUCLEOS', '2')


def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    d = tempfile.mkdtemp(); img, raw, mon, oc = (os.path.join(d, n) for n in ('pen.img', 's.txt', 's.sock', 'o.txt')); rom = open(os.path.join(RAIZ, 'tests', 'mac_rom_1226.dat'), 'rb').read()
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/SOMA MAC/ROM'); u.escribir('/SOMA MAC/ROM/iicx.rom', rom + bytes(262144 - len(rom))); [u.escribir('/%s.img' % n, bytes(1474560)) for n in 'ab']
    O = ['@15000', 'sleep 2000', 'abrir somapc', 'sleep 2500', 'abrir somapc modelo mmx', 'abrir somapc disco a /usuario/a.img', 'sleep 500', 'heap', L, 'echo TECLA1', 'sleep 5000', L, 'abrir somapc estado', 'abrir somapc apaga', 'sleep 2500', 'heap',
         'echo TECLA2', 'abrir somapc enciende', 'sleep 5000', 'procs', 'abrir somapc apaga', 'sleep 2500', 'procs', 'abrir somamac', 'sleep 2500', 'abrir somamac modelo iicx', 'sleep 500', L, 'echo TECLA3', 'sleep 4000', L, 'abrir somamac estado', 'abrir somamac apaga', 'sleep 2000']
    for k in range(6):                            # encender, cambiar de disco en marcha y apagar, sin esperar a que acabe lo anterior
        O += ['abrir somapc enciende', 'abrir somamac enciende', 'sleep %d' % (300 * k), 'abrir somapc disco a /usuario/%s.img' % 'ab'[k & 1], 'abrir somamac disquete 1 /usuario/%s.img' % 'ba'[k & 1], 'abrir somapc reinicia', 'sleep 200', 'abrir somapc apaga', 'abrir somamac apaga', 'sleep 1500']
    O += ['sleep 3000', 'abrir somapc estado', 'abrir somamac estado', 'procs', 'mutex', 'heap', 'uptime']; open(oc, 'w').write('\n'.join(O) + '\n')
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', NU, '-cdrom', ISO, '-boot', 'd', '-device', 'qemu-xhci,id=x', '-drive', 'if=none,id=u,format=raw,file=' + img, '-device', 'usb-storage,bus=x.0,drive=u', '-smbios', 'type=1,serial=soma-auto',
                          '-fw_cfg', 'name=opt/soma/cmds,file=' + oc, '-serial', 'file:' + raw, '-display', 'none', '-monitor', 'unix:%s,server,nowait' % mon, '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    hechas, s = set(), ''
    for _ in range(int(os.environ.get('ESPERA', '400')) * 2):
        time.sleep(.5); s = re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        for n in re.findall(r'\[CMD\] echo (TECLA\d)', s):
            if n not in hechas:
                hechas.add(n); k = socket.socket(socket.AF_UNIX); k.connect(mon); k.send(b'sendkey ret\n'); time.sleep(.3); k.close()
        if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1] or q.poll() is not None:
            break
    q.kill()
    if len(sys.argv) > 1:
        os.makedirs(sys.argv[1], exist_ok=True); open(os.path.join(sys.argv[1], 'hilos.txt'), 'w').write(s)
    sale = lambda o: [p.split('[CMD-FIN]')[0] for p in s.split('[CMD] ' + o + '\n')[1:]]
    v = [int((re.findall(r'vuelta mas larga (\d+)', x) or ['9999'])[0]) for x in sale(L)] + [9999] * 4; e = sale('abrir somapc estado') + ['']; m = sale('abrir somamac estado') + ['']; h = [int(x) // 1024 for x in re.findall(r'Memoria Usada:\s+(\d+)', s)] + [0] * 3; pr = sale('procs') + [''] * 3
    vivos = lambda t, n: len(re.findall(n + r'\s+vivo', 'PROCESOS'.join(t.split('PROCESOS')[:2])))      # la tabla sale dos veces
    ck('encendido' in e[0] and v[1] < 220, 'SOMA PC se enciende con el teclado y el escritorio no se para (%d ms)' % v[1]); ck('encendido' in m[0] and v[3] < 220, 'y SOMA MAC tambien (%d ms)' % v[3])
    ck(h[1] - h[0] < 1500, 'apagado, devuelve la memoria (%d -> %d KB)' % (h[0], h[1])); ck(vivos(pr[0], 'somapc') == 1, 'encendido por dos hilos a la vez, un solo proceso (%d)' % vivos(pr[0], 'somapc')); ck(vivos(pr[1], 'somapc') == 0, 'y al apagar, ninguno')
    ck('apagado' in e[-2] and 'apagado' in m[-2] and vivos(pr[2], 'soma(?:pc|mac)') == 0, 'tras encender, cambiar de disco y apagar seis veces, los dos quedan apagados y sin procesos')
    ck('PANIC' not in s and 'se ha detenido' not in s and '[MUTEX]' not in s and '[STACK]' not in s, 'sin fallos del nucleo ni de cerrojos')
    if int(NU) >= 4:
        ck('somapc: nucleo propio' in s and 'somamac: nucleo propio' in s, 'cada maquina, en un nucleo para ella sola (%d veces)' % s.count(': nucleo propio')); ck(s.count('somapc: nucleo propio') >= 7, 'y al apagarla lo devuelve: la siguiente vuelve a tenerlo')
    print('prueba_hilos_1229:', 'OK' if not p4.fallos else 'FALLOS')
    return 1 if p4.fallos else 0


if __name__ == '__main__':
    sys.exit(main())
