#!/usr/bin/env python3
"""SOMA_371_VPN: SOMA arrancado en QEMU se conecta por WireGuard a un servidor de verdad (wireguard-go en el anfitrion) y usa el tunel:
importar el .conf, conectar, ping al otro lado, HTTP por TCP (un archivo de 165 KB: el MSS del tunel), un nombre que solo resuelve el
DNS del otro lado del tunel, el estado y la clave publica; al desconectar, el tunel deja de usarse.
Hace falta: qemu-system-x86_64, wireguard-go, wg, ip y ser root.

    make ARCH=x86_64 && sudo python3 tests/prueba_vpn_371.py
"""
import os, re, shutil, socket, struct, subprocess, sys, tempfile, threading, http.server, functools, random

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
IF = 'wgq371'


def main():
    if not os.path.exists(ISO):
        print('falta', ISO, '(make ARCH=x86_64)'); return 2
    if os.geteuid() != 0 or not all(shutil.which(x) for x in ('qemu-system-x86_64', 'wireguard-go', 'wg', 'ip')):
        print('hace falta ser root y tener qemu-system-x86_64, wireguard-go, wg e ip: SE OMITE'); return 0
    d = tempfile.mkdtemp(prefix='vpnq371_')
    wg = lambda *a, entrada=None: subprocess.run(['wg'] + list(a), input=entrada, capture_output=True, text=True).stdout.strip()
    sp, cp = wg('genkey'), wg('genkey')
    spub, cpub = wg('pubkey', entrada=sp), wg('pubkey', entrada=cp)
    open(d + '/s.key', 'w').write(sp + '\n')
    puerto = random.randint(40000, 50000)
    subprocess.run(['ip', 'link', 'del', IF], capture_output=True)
    srv = subprocess.Popen(['wireguard-go', '-f', IF], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
    hilos = []
    try:
        for _ in range(50):
            if subprocess.run(['ip', 'link', 'show', IF], capture_output=True).returncode == 0: break
            import time; time.sleep(0.1)
        subprocess.run(['wg', 'set', IF, 'listen-port', str(puerto), 'private-key', d + '/s.key', 'peer', cpub, 'allowed-ips', '10.79.0.2/32'])
        subprocess.run(['ip', 'addr', 'add', '10.79.0.1/24', 'dev', IF]); subprocess.run(['ip', 'link', 'set', IF, 'up'])
        web = d + '/web'; os.makedirs(web)
        open(web + '/hola.txt', 'w').write('tunel-ok desde 10.79.0.1\n')
        open(web + '/grande.txt', 'w').write(''.join('linea %05d de la prueba grande por el tunel wireguard\n' % i for i in range(3000)) + 'FIN-GRANDE\n')
        vistos = []
        class H(http.server.SimpleHTTPRequestHandler):
            def log_message(self, *a): vistos.append(self.client_address[0])
        hs = http.server.ThreadingHTTPServer(('10.79.0.1', 8080), functools.partial(H, directory=web))
        hilos.append(threading.Thread(target=hs.serve_forever, daemon=True))
        dns = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); dns.bind(('10.79.0.1', 53))
        consultas = []
        def dns_bucle():
            while True:
                try: q, a = dns.recvfrom(512)
                except OSError: return
                i = 12; nom = []
                while i < len(q) and q[i]: nom.append(q[i + 1:i + 1 + q[i]].decode(errors='replace')); i += 1 + q[i]
                nombre = '.'.join(nom).lower(); consultas.append(nombre); ok = nombre == 'solo-en-el-tunel.vpn'
                r = q[:2] + struct.pack('>HHHHH', 0x8180 if ok else 0x8183, 1, 1 if ok else 0, 0, 0) + q[12:i + 5]
                if ok: r += b'\xc0\x0c' + struct.pack('>HHIH', 1, 1, 60, 4) + bytes([10, 79, 0, 1])
                dns.sendto(r, a)
        hilos.append(threading.Thread(target=dns_bucle, daemon=True))
        for h in hilos: h.start()
        conf = ('[Interface]\\nPrivateKey = %s\\nAddress = 10.79.0.2/32\\nDNS = 10.79.0.1\\n\\n[Peer]\\nPublicKey = %s\\n'
                'Endpoint = 10.0.2.2:%d\\nAllowedIPs = 0.0.0.0/0\\nPersistentKeepalive = 25\\n') % (cp, spub, puerto)
        ORD = ['@4000', 'write /tmp/wg0.conf "%s"' % conf, 'vpn importa /tmp/wg0.conf casa', 'vpn conecta casa', 'ping 10.79.0.1',
               'curl 10.79.0.1 8080 /hola.txt', 'curl solo-en-el-tunel.vpn 8080 /hola.txt', 'curl 10.79.0.1 8080 /grande.txt', 'vpn', 'vpn clave casa',
               'vpn desconecta', 'curl 10.79.0.1 8080 /hola.txt', 'uptime']
        hdd, raw = d + '/hdd.img', d + '/serie.txt'
        open(hdd, 'wb').truncate(256 << 20)
        a = ['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-cdrom', ISO, '-boot', 'd', '-drive', 'file=%s,format=raw,if=virtio' % hdd,
             '-netdev', 'user,id=n0', '-device', 'virtio-net-pci,netdev=n0',
             '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ORD).replace(',', ',,'), '-serial', 'file:' + raw, '-display', 'none', '-no-reboot']
        try: subprocess.run(a, timeout=int(os.environ.get('PLAZO', '70')), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except subprocess.TimeoutExpired: pass
        sal = re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', ''))
        hs.shutdown(); dns.close()
        traf = wg('show', IF, 'transfer')
    finally:
        srv.terminate()
        try: srv.wait(5)
        except subprocess.TimeoutExpired: srv.kill()
        subprocess.run(['ip', 'link', 'del', IF], capture_output=True)
        shutil.rmtree(d, ignore_errors=True)

    def bloque(orden, n=0):
        p = sal.split('[CMD] ' + orden + '\n')
        return p[n + 1].split('[CMD-FIN]')[0] if len(p) > n + 1 else ''
    env = int(traf.split()[-1]) if traf and traf.split()[-1].isdigit() else 0          # lo que el servidor mando por el tunel
    pruebas = [
        ('importar el .conf', 'Perfil guardado: casa' in bloque('vpn importa /tmp/wg0.conf casa')),
        ('conectar (saludo con wireguard-go)', 'VPN conectada a casa' in bloque('vpn conecta casa') and '10.79.0.2' in bloque('vpn conecta casa')),
        ('ping al otro lado del tunel', 'Reply from 10.79.0.1' in bloque('ping 10.79.0.1')),
        ('HTTP por el tunel (el servidor ve 10.79.0.2)', 'tunel-ok desde 10.79.0.1' in bloque('curl 10.79.0.1 8080 /hola.txt') and '10.79.0.2' in vistos),
        ('un nombre que solo existe en el DNS del tunel', 'tunel-ok' in bloque('curl solo-en-el-tunel.vpn 8080 /hola.txt') and 'solo-en-el-tunel.vpn' in consultas),
        ('165 KB por TCP (MSS del tunel)', 'linea 00040' in bloque('curl 10.79.0.1 8080 /grande.txt') and env > 165000),
        ('el estado con el trafico', 'conectada a casa' in bloque('vpn') and 'recibido' in bloque('vpn')),
        ('la clave publica de SOMA es la del servidor', cpub in bloque('vpn clave casa')),
        ('desconectar', 'VPN apagada' in bloque('vpn desconecta')),
        ('desconectada: lo que sale ya no va por el tunel', vistos.count('10.79.0.2') == 3),
    ]
    mal = [n for n, ok in pruebas if not ok]
    for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
    if mal:
        i = sal.find('[CMD] vpn importa'); print(sal[i:i + 4000] if i >= 0 else sal[-3000:])
    print('prueba_vpn_371: %d de %d' % (len(pruebas) - len(mal), len(pruebas)))
    return 1 if mal else 0


if __name__ == '__main__':
    sys.exit(main())
