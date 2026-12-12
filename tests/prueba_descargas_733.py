#!/usr/bin/env python3
"""SOMA_733_GESTOR_DESCARGAS: SOMA arrancado en QEMU baja un archivo de un servidor del anfitrion (10.0.2.2, con "Range" y
lento a proposito), lo PAUSA a medias, comprueba que no avanza, lo REANUDA y acaba con el archivo identico (suma). Tambien abre
en el navegador un enlace a un .gb (antes: "Contenido no soportado"): pasa al Gestor de descargas y se baja.
    make ARCH=x86_64 && python3 tests/prueba_descargas_733.py      (deja build/tests/descargas_733.png)"""
import http.server, os, re, socket, socketserver, subprocess, sys, tempfile, threading, time, zlib
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
DATOS = bytes((i * 2654435761 >> 13) & 255 for i in range(12 << 20))          # 12 MB: tres trozos de 4 MB
JUEGO = bytes((i * 7 + 3) & 255 for i in range(32768))
PEDIDOS = []

class Rangos(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        d = DATOS if 'grande' in self.path else JUEGO if self.path.endswith('.gb') else None
        if d is None: self.send_response(404); self.end_headers(); return
        r = self.headers.get('Range'); PEDIDOS.append(r or '')
        ctype = 'application/octet-stream'
        if r and r.startswith('bytes='):
            a, b = r[6:].split('-'); a = int(a); b = min(int(b) if b else len(d) - 1, len(d) - 1)
            if a >= len(d): self.send_response(416); self.end_headers(); return
            cuerpo = d[a:b + 1]
            self.send_response(206); self.send_header('Content-Range', 'bytes %d-%d/%d' % (a, b, len(d)))
        else:
            cuerpo = d; self.send_response(200)
        self.send_header('Content-Type', ctype); self.send_header('Content-Length', str(len(cuerpo)))
        if 'grande' in self.path: self.send_header('Content-Disposition', 'attachment; filename="datos de prueba.bin"')
        self.end_headers()
        try:
            for i in range(0, len(cuerpo), 65536):                          # lento: ~2 MB/s, para poder pausar a medias
                self.wfile.write(cuerpo[i:i + 65536]); time.sleep(0.03 if 'grande' in self.path else 0)
        except (BrokenPipeError, ConnectionResetError): pass

class Servidor(socketserver.ThreadingMixIn, http.server.HTTPServer): daemon_threads = True

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    srv = Servidor(('0.0.0.0', 0), Rangos); puerto = srv.server_address[1]
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    base = 'http://10.0.2.2:%d' % puerto
    ordenes = ['@8000', 'descargar gestor %s/grande.bin' % base, '@4000', 'descargar lista', 'descargar pausa todas', '@3000', 'descargar lista',
               '@3000', 'descargar lista', 'descargar sigue todas', '@15000', 'descargar lista',
               'navegador %s/juegos/tobu.gb' % base, '@8000', 'descargar lista', 'suma /tmp/datos de prueba.bin', 'suma /tmp/tobu.gb', 'uptime']
    png = os.path.join(RAIZ, 'build', 'tests', 'descargas_733.png')
    with tempfile.TemporaryDirectory() as d:
        hdd, raw, mon, ppm = (os.path.join(d, n) for n in ('hdd.img', 'serie.txt', 'mon.sock', 'p.ppm'))
        open(hdd, 'wb').truncate(256 << 20)
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: open(raw, 'rb').read().decode('utf-8', 'replace') if os.path.exists(raw) else ''
        sal = ''
        for _ in range(int(os.environ.get('PLAZO', '240'))):
            time.sleep(1); sal = leer()
            if '[CMD] navegador' in sal and '[CMD-FIN]' in sal.split('[CMD] navegador')[-1]: break
        time.sleep(4)
        try:
            s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.3); s.send(('screendump ' + ppm + '\n').encode()); time.sleep(2); s.close()
        except OSError: pass
        for _ in range(90):
            time.sleep(1); sal = leer()
            if '[CMD] uptime' in sal and '[CMD-FIN]' in sal.split('[CMD] uptime')[-1]: break
        q.terminate()
        try: q.wait(5)
        except subprocess.TimeoutExpired: q.kill()
        if os.path.exists(ppm):
            try:
                from PIL import Image
                Image.open(ppm).save(png)
            except Exception: pass
    srv.shutdown()
    sal = re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', sal.replace('\r', ''))
    def bloque(o, n=1):
        partes = sal.split('[CMD] ' + o + '\n')
        return partes[n].split('[CMD-FIN]')[0] if len(partes) > n else ''
    l1, l2, l3, l4, l5 = (bloque('descargar lista', k) for k in range(1, 6))
    num = lambda t: [float(x.replace(',', '.')) * (1 << 20 if u == 'MB' else 1 << 10 if u == 'KB' else 1) for x, u in re.findall(r'([\d,]+) (MB|KB|B) de', t)]
    a2, a3 = num(l2), num(l3)
    crc = '%08x' % (zlib.crc32(DATOS) & 0xffffffff); crc_juego = '%08x' % (zlib.crc32(JUEGO) & 0xffffffff)
    pruebas = [
        ('la descarga empieza (%s)' % bloque('descargar gestor %s/grande.bin' % base).strip()[:70], 'datos de prueba.bin' in l1 or 'grande.bin' in bloque('descargar gestor %s/grande.bin' % base)),
        ('va a trozos con Range (%s)' % [p for p in PEDIDOS if p][:3], any(p.startswith('bytes=0-') for p in PEDIDOS)),
        ('pausada (%s)' % l2.strip()[:90], '[En pausa]' in l2),
        ('en pausa no avanza (%s / %s)' % (a2, a3), a2 and a3 and a2 == a3),
        ('reanudada, sigue desde donde iba (%s)' % [p for p in PEDIDOS if p and not p.startswith('bytes=0-')][:2], any(p and not p.startswith('bytes=0-') for p in PEDIDOS)),
        ('acaba (%s)' % l4.strip()[:90], '[Completada]' in l4 or '[Completada]' in l5),
        ('el archivo, identico (crc32 %s)' % crc, crc in bloque('suma /tmp/datos de prueba.bin')),
        ('el navegador manda el .gb al Gestor (%s)' % l5.strip()[-90:], 'tobu.gb' in l5),
        ('el .gb, identico', crc_juego in bloque('suma /tmp/tobu.gb')),
        ('el sistema sigue respondiendo', 'Uptime' in bloque('uptime')),
    ]
    mal = 0
    for n, ok in pruebas:
        print(('ok    ' if ok else 'FALLO ') + n); mal += not ok
    if mal: print(sal[-int(os.environ.get('COLA', '3000')):])
    print('prueba_descargas_733: %d de %d' % (len(pruebas) - mal, len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
