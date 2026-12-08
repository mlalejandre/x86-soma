#!/usr/bin/env python3
"""SOMA_613_SMB: el cliente SMB2 de SOMA (src/net/smb2_proto.c, con NTLMv2 y src/net/smb_md.c) contra un servidor SMB de verdad
(el de impacket, en este equipo): MD4/MD5/HMAC-MD5 y NTLMv2 con sus vectores oficiales; sesion con usuario y contrasena, listar la
carpeta y una subcarpeta (con tildes), bajar un archivo de 300 KiB (varias lecturas) y comprobarlo, subir otro y comprobarlo en
el disco del servidor; contrasena mala y recurso que no existe dan su error. Sin impacket: SE OMITE.
    python3 tests/test_smb_613.py [compilador]"""
import hashlib, os, random, socket, subprocess, sys, tempfile, threading, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)
def main():
    cc = sys.argv[1] if len(sys.argv) > 1 else 'cc'
    exe = os.path.join(RAIZ, 'build', 'tests', 'smb_cli_613'); os.makedirs(os.path.dirname(exe), exist_ok=True)
    subprocess.run([cc, '-O1', '-g', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined', '-I' + os.path.join(RAIZ, 'src', 'net'), '-I' + os.path.join(RAIZ, 'src'),
                    os.path.join(RAIZ, 'tests', 'smb_cli_613.c'), os.path.join(RAIZ, 'src', 'net', 'smb2_proto.c'), os.path.join(RAIZ, 'src', 'net', 'smb_md.c'),
                    os.path.join(RAIZ, 'src', 'core', 'tlscrypto.c'), os.path.join(RAIZ, 'src', 'core', 'crypto.c'), '-I' + os.path.join(RAIZ, 'src', 'core'), '-o', exe], check=True)
    md = subprocess.run([exe, 'md'], capture_output=True, text=True).stdout.split()
    ref = ['31d6cfe0d16ae931b73c59d7e0c089c0', 'a448017aaf21d8525fc10ae87aa6729d', 'e33b4ddc9c38f2199c3e7b164fcc0536',
           'd41d8cd98f00b204e9800998ecf8427e', '900150983cd24fb0d6963f7d28e17f72', '57edf4a22be3c955ac49da2e2107b67a',
           '750c783e6ab0b503eaa86e310a5db738', '0c868a403bfd7a93a3001ef22ef02e3f']
    ck(md == ref, 'MD4, MD5, HMAC-MD5 y NTOWFv2 con sus vectores (RFC 1320/1321/2104, MS-NLMP)')
    try:
        from impacket import smbserver
    except ImportError:
        print('sin impacket (pip install impacket): SE OMITE la parte del servidor'); return 1 if fallos else 0
    d = tempfile.mkdtemp(); comp = os.path.join(d, 'comp'); os.makedirs(os.path.join(comp, 'Música'))
    datos = bytes(random.getrandbits(8) for _ in range(300 * 1024))
    open(os.path.join(comp, 'grande.bin'), 'wb').write(datos)
    open(os.path.join(comp, 'Música', 'canción.txt'), 'w').write('la la la\n')
    s = socket.socket(); s.bind(('127.0.0.1', 0)); puerto = s.getsockname()[1]; s.close()
    srv = smbserver.SimpleSMBServer(listenAddress='127.0.0.1', listenPort=puerto)
    srv.addShare('COMP', comp, 'compartida de prueba'); srv.setSMB2Support(True)
    try:
        from impacket.ntlm import compute_lmhash, compute_nthash
        srv.addCredential('ana', 0, compute_lmhash('secreta'), compute_nthash('secreta'))
    except Exception as e:
        print('impacket sin credenciales:', e)
    srv.setLogFile(os.path.join(d, 'smb.log'))
    threading.Thread(target=srv.start, daemon=True).start(); time.sleep(1.5)
    def cli(*a):
        r = subprocess.run([exe, str(puerto)] + list(a), capture_output=True, text=True, timeout=60)
        return r.stdout + r.stderr
    l = cli('ana', 'secreta', 'COMP', 'lista'); print(l.strip())
    ck('sesion: dialecto 0210' in l or 'sesion: dialecto 0202' in l, 'sesion SMB2 con NTLMv2')
    ck('F grande.bin 307200' in l and 'D Música' in l, 'lista la carpeta (con tildes)')
    l2 = cli('ana', 'secreta', 'COMP', 'lista', 'Música')
    ck('F canción.txt 9' in l2, 'lista una subcarpeta')
    out = os.path.join(d, 'bajado.bin')
    l3 = cli('ana', 'secreta', 'COMP', 'lee', 'grande.bin', out)
    ck('leidos 307200' in l3 and open(out, 'rb').read() == datos, 'baja 300 KiB en varias lecturas, iguales')
    sub = os.path.join(d, 'subir.bin'); sd_ = bytes(random.getrandbits(8) for _ in range(150 * 1024)); open(sub, 'wb').write(sd_)
    l4 = cli('ana', 'secreta', 'COMP', 'escribe', 'Música/subido.bin', sub)
    ck('escritos 153600' in l4 and open(os.path.join(comp, 'Música', 'subido.bin'), 'rb').read() == sd_, 'sube 150 KiB y llegan iguales')
    l5 = cli('ana', 'mala', 'COMP', 'lista')
    ck('ERROR sesion' in l5, 'contrasena mala: error (%s)' % l5.strip()[:80])
    l6 = cli('ana', 'secreta', 'NOEXISTE', 'lista')
    ck('ERROR arbol' in l6, 'recurso que no existe: error')
    l7 = cli('ana', 'secreta', 'COMP', 'lee', 'no_esta.txt', out)
    ck('ERROR abre' in l7, 'archivo que no existe: error')
    print('test_smb_613:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0
if __name__ == '__main__':
    sys.exit(main())
