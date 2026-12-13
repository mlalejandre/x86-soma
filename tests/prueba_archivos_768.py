#!/usr/bin/env python3
"""SOMA_768_ARCHIVOS_AUDITORIA: en QEMU con un pendrive de SOMA de verdad y otro USB exFAT (KINGSTON). En Archivos:
los archivos ocultos no se ven y Ctrl+H los ensena; una carpeta se anade a favoritos con el menu (se guarda en
/usuario/.archivos/favoritos.txt); "Abrir con..." de un .txt ofrece el Bloc de notas primero; y el USB se expulsa con el menu
(el sistema lo dice por la consola serie). Deja las capturas en la carpeta que se le pase.
    make ARCH=x86_64 && python3 tests/prueba_archivos_768.py [carpeta_capturas]"""
import os, re, socket, struct, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)

def usb_exfat(path, etiqueta, mib=64):
    n = mib * 2048
    with open(path, 'wb') as f:
        f.truncate((n + 2048) * 512)
        m = bytearray(512); struct.pack_into('<B3sB3sII', m, 446, 0, b'\0\0\0', 0x07, b'\0\0\0', 2048, n); m[510:512] = b'\x55\xAA'
        f.write(bytes(m))
    with open(path, 'r+b') as f:
        sd.exfat_formatear(sd.Disco(f, n + 2048), 2048, n, etiqueta)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    fotos = sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp()
    os.makedirs(fotos, exist_ok=True)
    d = tempfile.mkdtemp(); raw = os.path.join(d, 's.txt'); mon = os.path.join(d, 'm.sock'); img = os.path.join(d, 'pen.img'); usb = os.path.join(d, 'usb.img')
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
        u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.mkdirs('/Docs/Proyecto'); u.escribir('/Docs/carta.txt', b'hola\n'); u.escribir('/Docs/.secreto.txt', b'x')
    usb_exfat(usb, 'KINGSTON')
    ordenes = ['@9000', 'echo LISTO', 'archivos /usuario/Docs', '@90000', 'archivos /usb/KINGSTON', 'echo DOS', '@40000', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,port=1,drive=u',
                          '-drive', f'if=none,id=c,file={usb},format=raw', '-device', 'usb-storage,bus=x.0,port=2,drive=c',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none',
                          '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def m(o, e=0.5):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
    def espera(t, n=600):
        for _ in range(n):
            if t in leer(): return True
            time.sleep(0.5)
        return False
    def foto(n): m(f'screendump {fotos}/{n}.ppm', 1.0)
    def ir(x, y):
        for _ in range(14): m('mouse_move -200 -200', 0.03)
        while x or y:
            dx = min(100, x); dy = min(100, y); m('mouse_move %d %d' % (dx, dy), 0.03); x -= dx; y -= dy
    def clic(x, y, boton=1, e=1.0): ir(x, y); m('mouse_button %d' % boton, 0.15); m('mouse_button 0', e)
    # el menu de Archivos (fm_draw_menu): filas de 26 px desde y + 6 y separadores de 9; alto 12 + 26 filas + 9 separadores; se abre
    # bajo el clic y, si no cabe, encima, sin salirse de la ventana (cliente desde la ventana + 31). El boton derecho de QEMU es el 2.
    def menu_y(clic_y, filas, seps, ventana_y, alto_ventana=480):
        h = 12 + filas * 26 + seps * 9; cy, cb = ventana_y + 31, ventana_y + alto_ventana
        y = clic_y + 1
        if y + h > cb - 4: y = clic_y - h
        return max(y, cy + 4)
    def fila(y_menu, antes_filas, antes_seps): return y_menu + 6 + antes_filas * 26 + antes_seps * 9 + 13
    s = ''
    try:
        ck(espera('LISTO'), 'arranca'); time.sleep(8)
        foto('1_sin_ocultos')
        m('sendkey ctrl-h', 1.0); foto('2_con_ocultos'); m('sendkey ctrl-h', 1.0)
        # Proyecto es la primera fila (y = 162): clic derecho y "Anadir a favoritos" (8 filas y 3 separadores antes)
        clic(1500, 162, 2, 1.0); foto('3_menu')
        clic(1660, fila(menu_y(162, 13, 4, 40), 8, 3), 1, 1.5); foto('4_favorito')
        # carta.txt (y = 192): "Abrir con..." (segunda fila)
        clic(1500, 192, 2, 1.0); clic(1660, fila(menu_y(192, 13, 4, 40), 1, 0), 1, 1.5); foto('5_abrir_con')
        m('sendkey esc', 1.0)                             # (cancelar: no se abre nada y las ventanas no se mueven)
        ck(espera('[CMD] echo DOS'), 'la ventana del USB'); time.sleep(5)
        # en la ventana del USB (encima, en 1253, 64): clic derecho en el hueco y "Expulsar este USB" (la ultima de 9 filas y 3 separadores)
        clic(1600, 300, 2, 1.0); foto('7_menu_usb')
        clic(1700, fila(menu_y(300, 9, 3, 64), 8, 3), 1, 2.0); foto('8_expulsado')
        espera('[CMD] uptime', 200); time.sleep(2)
        s = leer()
    finally:
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
    with open(img, 'rb') as f:
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
        u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        try: fav = u.leer('/.archivos/favoritos.txt')
        except sd.ErrorDisco: fav = None
    ck(fav == b'/usuario/Docs/Proyecto\n', 'la carpeta, en favoritos (%r)' % fav)
    ck('expulsado /usb/KINGSTON' in s, 'el USB expulsado')
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    print('capturas en', fotos)
    print('prueba_archivos_768:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
