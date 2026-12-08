#!/usr/bin/env python3
"""SOMA_613_SMB: carpetas compartidas en QEMU contra un servidor SMB de verdad (impacket, en este equipo; SOMA llega por 10.0.2.2) y
con un pendrive de SOMA (Mi unidad). Se lista la carpeta, se baja un archivo de 20 MiB (dos trozos de 16 MiB, dos procesos aislados)
a Mi unidad y se comprueba desde fuera; se sube un archivo de Mi unidad y llega igual; con la contrasena mala, error; se guardan
las credenciales y ya no hace falta escribirlas; un .conf no se sube. Sin impacket: SE OMITE.
    make ARCH=x86_64 && python3 tests/prueba_smb_613.py"""
import os, random, re, socket, subprocess, sys, tempfile, threading, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)
def bloque(s, o, n=1):
    p = s.split('[CMD] ' + o + '\n')
    return p[n].split('[CMD-FIN]')[0] if len(p) > n else ''
def main():
    try:
        from impacket import smbserver
        from impacket.ntlm import compute_lmhash, compute_nthash
    except ImportError:
        print('sin impacket: SE OMITE'); return 0
    d = tempfile.mkdtemp(); comp = os.path.join(d, 'comp'); os.makedirs(os.path.join(comp, 'Fotos'))
    grande = random.randbytes(20 * 1024 * 1024)
    open(os.path.join(comp, 'grande.bin'), 'wb').write(grande)
    open(os.path.join(comp, 'léeme.txt'), 'w').write('hola desde el NAS\n')
    s = socket.socket(); s.bind(('127.0.0.1', 0)); puerto = s.getsockname()[1]; s.close()
    srv = smbserver.SimpleSMBServer(listenAddress='127.0.0.1', listenPort=puerto)
    srv.addShare('NAS', comp, 'prueba'); srv.setSMB2Support(True)
    srv.addCredential('ana', 0, compute_lmhash('secreta'), compute_nthash('secreta')); srv.setLogFile(os.path.join(d, 'smb.log'))
    threading.Thread(target=srv.start, daemon=True).start(); time.sleep(1.5)
    img = os.path.join(d, 'pendrive.img'); open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    sube = random.randbytes(300 * 1024)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        u.escribir('/subir.bin', sube); u.escribir('/ajustes.conf', b'clave=1234\n'); u.cierra()
    N = f'//10.0.2.2:{puerto}/NAS'
    ordenes = ['@12000', f'smb lista {N} ana secreta', f'smb lista {N} ana mala', f'smb baja {N}/grande.bin /usuario/bajado.bin ana secreta',
               f'smb guarda //10.0.2.2 ana secreta', f'smb sube /usuario/subir.bin {N}/Fotos/subido.bin', f'smb sube /usuario/ajustes.conf {N}/x.conf',
               f'smb lista {N}/Fotos', 'uptime']
    raw = d + '/s.txt'
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd', '-nic', 'user,model=e1000',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,drive=u',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none', '-no-reboot'],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    for _ in range(900):
        time.sleep(1); t = leer()
        if '[CMD] uptime' in t and '[CMD-FIN]' in t.split('[CMD] uptime')[-1]: break
    q.terminate()
    try: q.wait(10)
    except subprocess.TimeoutExpired: q.kill()
    t = leer()
    l1 = bloque(t, f'smb lista {N} ana secreta'); print(l1.strip())
    ck('[carpeta] Fotos' in l1 and 'léeme.txt  (18 B)' in l1 and 'grande.bin  (20 MiB)' in l1, 'lista la carpeta compartida (con tildes)')
    ck('incorrectos' in bloque(t, f'smb lista {N} ana mala'), 'contrasena mala: lo dice')
    print(bloque(t, f'smb baja {N}/grande.bin /usuario/bajado.bin ana secreta').strip())
    ck('bajado /usuario/bajado.bin (20 MiB)' in bloque(t, f'smb baja {N}/grande.bin /usuario/bajado.bin ana secreta'), 'baja 20 MiB en dos trozos')
    ck('guardadas' in bloque(t, 'smb guarda //10.0.2.2 ana secreta'), 'guarda las credenciales')
    ck('subido' in bloque(t, f'smb sube /usuario/subir.bin {N}/Fotos/subido.bin'), 'sube con las credenciales guardadas')
    ck('no se suben' in bloque(t, f'smb sube /usuario/ajustes.conf {N}/x.conf') and not os.path.exists(os.path.join(comp, 'x.conf')), 'un .conf no se sube')
    ck('subido.bin' in bloque(t, f'smb lista {N}/Fotos'), 'y se ve en la carpeta')
    with open(img, 'rb') as f:
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        try: b = u.leer('/bajado.bin')
        except sd.ErrorDisco: b = b''
    ck(b == grande, 'lo bajado es igual que el original (%d bytes)' % len(b))
    ok_sube = os.path.exists(os.path.join(comp, 'Fotos', 'subido.bin')) and open(os.path.join(comp, 'Fotos', 'subido.bin'), 'rb').read() == sube
    ck(ok_sube, 'lo subido llega igual al servidor')
    ck('PANIC' not in t and '[CMD] uptime' in t, 'el sistema sigue vivo')
    print('prueba_smb_613:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0
if __name__ == '__main__':
    sys.exit(main())
