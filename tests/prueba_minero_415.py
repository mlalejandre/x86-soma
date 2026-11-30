#!/usr/bin/env python3
"""SOMA_415_MINERO: la ventana de El Minero de punta a punta en QEMU (q35), a mano:

    make ARCH=x86_64 && python3 tests/prueba_minero_415.py

Los mismos discos que tests/prueba_minero_414.py. SOMA abre la ventana (`minero ventana`) y se maneja con el teclado desde el
monitor de QEMU, como lo haria una persona:
  1. sda1 (NTFS): elegir Carpeta, comprimido y emoji con Mayus+flecha y copiarlos (Ctrl+C)
  2. el USB: carpeta nueva "fotos" (Ctrl+N), pegar (Ctrl+V)
  3. nvme0 (exFAT): entrar en Proyecto y copiar "informe final.pdf"; pegar en la raiz del USB
Despues, desde el anfitrion: lo copiado esta en el USB y es igual al original, y los discos internos no han cambiado.
Con FOTOS=carpeta guarda capturas de cada paso (PPM).
"""
import hashlib, os, re, shutil, socket, sys, tempfile, time, subprocess, zlib

sys.dont_write_bytecode = True
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import prueba_minero_414 as P  # noqa: E402


class Monitor:
    def __init__(self, ruta):
        self.s = None
        for _ in range(100):
            try:
                self.s = socket.socket(socket.AF_UNIX); self.s.connect(ruta); break
            except OSError:
                self.s = None; time.sleep(0.2)
        if not self.s:
            raise RuntimeError('no hay monitor de QEMU')
        time.sleep(0.3); self.lee()

    def lee(self):
        self.s.setblocking(False)
        try:
            while self.s.recv(65536):
                pass
        except (BlockingIOError, OSError):
            pass
        self.s.setblocking(True)

    def orden(self, t, espera=0.3):
        self.s.sendall((t + '\n').encode()); time.sleep(espera); self.lee()

    def teclas(self, *ks, espera=0.35):
        for k in ks:
            self.orden('sendkey ' + k, espera)


def main():
    if not os.path.exists(P.ISO):
        print('falta', P.ISO, '(make ARCH=x86_64)')
        return 2
    if not shutil.which('qemu-system-x86_64'):
        print('falta qemu-system-x86_64')
        return 2
    fotos = os.environ.get('FOTOS')
    fallos = 0
    with tempfile.TemporaryDirectory() as d:
        im = P.prepara(d)
        antes = [hashlib.sha256(open(x, 'rb').read()).hexdigest() for x in (im['sata'], im['nvme'])]
        mon, raw = os.path.join(d, 'mon.sock'), os.path.join(d, 'serie.txt')
        a = ['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-cdrom', P.ISO, '-boot', 'd',
             '-drive', 'file=%s,format=raw,if=virtio' % im['hdd'],
             '-drive', 'file=%s,format=raw,if=none,id=s0' % im['sata'], '-device', 'ide-hd,drive=s0,bus=ide.0',
             '-drive', 'file=%s,format=raw,if=none,id=n0' % im['nvme'], '-device', 'nvme,drive=n0,serial=minero',
             '-device', 'qemu-xhci,id=xhci', '-drive', 'file=%s,format=raw,if=none,id=u0' % im['usb'],
             '-device', 'usb-storage,bus=xhci.0,port=1,drive=u0',
             '-fw_cfg', 'name=opt/soma/cmds,string=@15000;minero ventana',
             '-serial', 'file:' + raw, '-display', 'none', '-no-reboot', '-monitor', 'unix:%s,server,nowait' % mon]
        q = subprocess.Popen(a, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            m = Monitor(mon)
            t0 = time.time()
            while time.time() - t0 < 120 and b'[SOMA ready]' not in (open(raw, 'rb').read() if os.path.exists(raw) else b''):
                time.sleep(0.5)
            time.sleep(int(os.environ.get('ESPERA', '30')))         # las ordenes empiezan 15 s despues; la ventana busca los discos
            n_foto = [0]

            def foto(nombre):
                if fotos:
                    os.makedirs(fotos, exist_ok=True); n_foto[0] += 1
                    m.orden('screendump %s/%02d_%s.ppm' % (fotos, n_foto[0], nombre), 1.5)
            foto('abierta')
            # 1. sda1: la primera de la columna (el teclado empieza en ella)
            m.teclas('ret'); time.sleep(3)
            m.teclas('down', 'shift-down', 'shift-down', 'ctrl-c')
            foto('copiado')
            # 2. el USB: el ultimo de la columna (subir uno desde el primero da la vuelta)
            m.teclas('tab', 'up', 'ret'); time.sleep(3)
            m.teclas('ctrl-n', 'f', 'o', 't', 'o', 's', 'ret'); time.sleep(3)
            m.teclas('ctrl-v'); time.sleep(10)
            foto('pegado')
            # 3. nvme0: en la columna, dos por encima del USB (antes esta usb0p1, el mismo USB visto como disco)
            m.teclas('tab', 'up', 'up', 'ret'); time.sleep(3)
            m.teclas('down', 'ret'); time.sleep(3)                   # Proyecto
            m.teclas('i', 'ctrl-c')                                   # "informe final.pdf" (por la letra)
            foto('copiado2')
            m.teclas('tab', 'down', 'down', 'ret'); time.sleep(3)
            m.teclas('ctrl-v'); time.sleep(10)
            foto('pegado2')
        finally:
            try:
                m.orden('quit', 1)
            except Exception:
                pass
            try:
                q.wait(timeout=10)
            except subprocess.TimeoutExpired:
                q.kill()
        usbf = P.usb_lista(im)
        ref = P.lista_ref('ntfs_408')
        for carpeta in ('Carpeta', 'comprimido', 'emoji'):
            esp = {k: v for k, v in ref.items() if k.startswith('/' + carpeta + '/')}
            mal = [k for k in esp if usbf.get('/fotos' + k) != esp[k]]
            ok = len(esp) > 0 and not mal
            print(('OK   ' if ok else 'MAL  ') + 'NTFS /%s -> USB /fotos/%s: %d archivos, distintos %s' % (carpeta, carpeta, len(esp), mal or 'ninguno'))
            fallos += not ok
        crc = '%08x' % zlib.crc32(open(os.path.join(im['src'], 'Proyecto', 'informe final.pdf'), 'rb').read())
        ok = usbf.get('/informe final.pdf') == crc
        print(('OK   ' if ok else 'MAL  ') + 'exFAT "informe final.pdf" -> raiz del USB')
        fallos += not ok
        ok = '/fotos/INFORME_MINERO.txt' in usbf and '/INFORME_MINERO.txt' in usbf
        print(('OK   ' if ok else 'MAL  ') + 'los dos informes')
        fallos += not ok
        ok = not any(k.startswith('/fotos/') and k.count('/') == 2 and not k.endswith('INFORME_MINERO.txt') for k in usbf)
        print(('OK   ' if ok else 'MAL  ') + 'en /fotos solo lo elegido (las tres carpetas y el informe)')
        fallos += not ok
        despues = [hashlib.sha256(open(x, 'rb').read()).hexdigest() for x in (im['sata'], im['nvme'])]
        ok = antes == despues
        print(('OK   ' if ok else 'MAL  ') + 'los discos internos no han cambiado ni un byte')
        fallos += not ok
        sal = open(raw, 'rb').read().decode('utf-8', 'replace')
        ok = 'WATCHDOG' not in sal and 'PANIC' not in sal.upper().replace('SIN PANIC', '')
        print(('OK   ' if ok else 'MAL  ') + 'sin avisos del vigilante ni fallos del nucleo')
        fallos += not ok
        if fallos:
            print('     en el USB:', sorted(usbf)[:30])
    print('fallos:', fallos)
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
