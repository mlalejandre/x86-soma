#!/usr/bin/env python3
"""SOMA_587_HORA_RED: la hora por la red en QEMU, con servidores HTTPS propios en el anfitrion (10.0.2.2 desde el invitado) y una
autoridad de prueba en /etc/tls_confianza.pem. Dos servidores dicen la misma hora (+3 dias) y otro miente (+40 dias):
  - con el que miente y uno bueno, no coinciden: el reloj no se toca;
  - con los tres, ganan los dos que coinciden: el reloj salta 3 dias y desde entonces se comprueba la caducidad de los certificados;
  - "hora red no" lo apaga y se guarda sin perder los servidores propios;
  - un servidor con certificado de una autoridad desconocida no cuenta.
    make ARCH=x86_64 && python3 tests/prueba_hora_red_587.py"""
import os, re, ssl, subprocess, sys, tempfile, threading, time, email.utils
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
DIA = 86400

def certs(d):
    def run(*a): subprocess.run(a, cwd=d, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for ca in ('ca', 'otra'):
        run('openssl', 'ecparam', '-name', 'prime256v1', '-genkey', '-noout', '-out', ca + '.key')
        run('openssl', 'req', '-x509', '-new', '-key', ca + '.key', '-sha256', '-days', '30', '-subj', '/CN=SOMA prueba ' + ca, '-out', ca + '.pem',
            '-addext', 'basicConstraints=critical,CA:TRUE', '-addext', 'keyUsage=critical,keyCertSign')
        run('openssl', 'ecparam', '-name', 'prime256v1', '-genkey', '-noout', '-out', ca + '_srv.key')
        run('openssl', 'req', '-new', '-key', ca + '_srv.key', '-subj', '/CN=10.0.2.2', '-out', ca + '_srv.csr')
        open(os.path.join(d, 'ext.cnf'), 'w').write('subjectAltName=IP:10.0.2.2\nbasicConstraints=CA:FALSE\nextendedKeyUsage=serverAuth\n')
        run('openssl', 'x509', '-req', '-in', ca + '_srv.csr', '-CA', ca + '.pem', '-CAkey', ca + '.key', '-CAcreateserial', '-days', '20', '-sha256',
            '-extfile', 'ext.cnf', '-out', ca + '_srv.pem')

def servidor(d, ca, desfase):
    class H(BaseHTTPRequestHandler):
        def do_GET(self):
            self.send_response(204)
            self.end_headers()
        def date_time_string(self, ts=None): return email.utils.formatdate(time.time() + desfase, usegmt=True)
        def log_message(self, *a): pass
    s = ThreadingHTTPServer(('127.0.0.1', 0), H)
    cx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); cx.load_cert_chain(os.path.join(d, ca + '_srv.pem'), os.path.join(d, ca + '_srv.key'))
    s.socket = cx.wrap_socket(s.socket, server_side=True)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s.server_address[1]

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    with tempfile.TemporaryDirectory() as d:
        certs(d)
        a, b, mal, ajena = servidor(d, 'ca', 3 * DIA), servidor(d, 'ca', 3 * DIA + 1), servidor(d, 'ca', 40 * DIA), servidor(d, 'otra', 3 * DIA)
        pem = open(os.path.join(d, 'ca.pem')).read().strip().replace('\n', '\\n')
        u = lambda p: 'https://10.0.2.2:%d/' % p
        conf = lambda *ps: 'write /etc/hora.conf "zona=UTC\\nreloj=utc\\nfuentes=%s\\n"' % ' '.join(u(p) for p in ps)
        ordenes = ['@9000', 'write /etc/tls_confianza.pem "%s\\n"' % pem, 'hora',
                   conf(a, mal), 'hora red',
                   conf(ajena, a), 'hora red',
                   conf(a, b, mal), 'hora red', 'hora',
                   'hora red no', 'hora', 'cat /etc/hora.conf', 'hora red si', 'uptime']
        hdd, raw = os.path.join(d, 'hdd.img'), os.path.join(d, 'serie.txt')
        open(hdd, 'wb').truncate(64 << 20)
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-cdrom', ISO, '-boot', 'd', '-drive', f'file={hdd},format=raw,if=virtio',
                              '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        for _ in range(400):
            time.sleep(1)
            if '[CMD] uptime' in leer(): break
        time.sleep(2); sal = leer()
        q.terminate()
        try: q.wait(5)
        except subprocess.TimeoutExpired: q.kill()
    bl = [x.split('[CMD-FIN]')[0] for x in sal.split('[CMD] ')[1:]]
    def uno(pref, k=0):
        v = [x for x in bl if x.startswith(pref)]
        return v[k] if len(v) > k else ''
    def fecha(t):
        m = re.search(r'UTC:\s+(\d+)-(\d+)-(\d+) (\d+):(\d+):(\d+)', t)
        return time.mktime(tuple(map(int, m.groups())) + (0, 0, 0)) - time.mktime(time.gmtime(0)) if m else 0
    h0, h1, h2 = fecha(uno('hora\n')), fecha(uno('hora\n', 1)), fecha(uno('hora\n', 2))
    r1, r2, r3 = uno('hora red\n'), uno('hora red\n', 1), uno('hora red\n', 2)
    print('--', r1.strip()[:120]); print('--', r2.strip()[:120]); print('--', r3.strip()[:160])
    pruebas = [
        ('al arrancar, la hora del anfitrion (%+d s)' % (h0 - time.time()), h0 and abs(h0 - time.time()) < 600),
        ('un servidor que miente no basta: no se toca el reloj', 'no coinciden' in r1 and 'no se toca' in r1),
        ('una autoridad desconocida no cuenta', 'solo respondio un servidor' in r2 and 'se corrigio' not in r2),
        ('dos que coinciden ganan al que miente', 'comprobada con 2 servidores' in r3 and 'se corrigio' in r3),
        ('el reloj salta 3 dias (%+.0f s)' % (h1 - time.time()), h1 and abs(h1 - time.time() - 3 * DIA) < 300),
        ('desde entonces se comprueba la caducidad', 'caducidad de certificados: se comprueba' in r3 and 'hora por la red: comprobada' in uno('hora\n', 1)),
        ('hora red no lo apaga', 'desactivada' in uno('hora red no') and 'hora por la red: desactivada' in uno('hora\n', 2)),
        ('se guarda sin perder los servidores', 'red=no' in uno('cat /etc/hora.conf') and 'fuentes=https://10.0.2.2' in uno('cat /etc/hora.conf')),
        ('el reloj sigue en la hora nueva', h2 and abs(h2 - time.time() - 3 * DIA) < 300),
    ]
    mal = [n for n, ok in pruebas if not ok]
    for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
    if mal: print(sal[-3500:])
    print('prueba_hora_red_587: %d de %d' % (len(pruebas) - len(mal), len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
