#!/usr/bin/env python3
"""SOMA_832_VIDEO_EN_PAGINA: el video dentro de la pagina, de punta a punta. ffmpeg genera un MP4 como el formato 18 de YouTube
(640x360, H.264 Baseline + AAC, indice al principio); un servidor en el anfitrion lo sirve con Range; en QEMU,
'navegador video <url>' abre una pagina con ese <video>, hace clic y comprueba que se ve dentro, pausa, salta y se para al irse.
Sin ffmpeg con libx264 y aac la prueba se salta (no falla).

    make ARCH=x86_64 && python3 tests/prueba_video_832.py
"""
import http.server, os, re, socketserver, subprocess, sys, tempfile, threading

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
PUERTO = 18832
DATOS = b''


class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        d = DATOS; rg = self.headers.get('Range'); a, b = 0, len(d) - 1
        if rg and rg.startswith('bytes='):
            x, _, y = rg[6:].partition('-'); a = int(x); b = int(y) if y else len(d) - 1; b = min(b, len(d) - 1)
            if a >= len(d):
                self.send_response(416); self.send_header('Content-Range', f'bytes */{len(d)}'); self.end_headers(); return
            self.send_response(206); self.send_header('Content-Range', f'bytes {a}-{b}/{len(d)}')
        else:
            self.send_response(200)
        self.send_header('Content-Type', 'video/mp4'); self.send_header('Accept-Ranges', 'bytes')
        self.send_header('Content-Length', str(b - a + 1)); self.end_headers()
        try:
            self.wfile.write(d[a:b + 1])
        except (BrokenPipeError, ConnectionResetError):
            pass


def main():
    global DATOS
    if not os.path.exists(ISO):
        print('falta', ISO, '(make ARCH=x86_64)')
        return 2
    with tempfile.TemporaryDirectory() as d:
        mp4 = os.path.join(d, 'v.mp4')
        r = subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'lavfi', '-i', 'testsrc=size=640x360:rate=25', '-f', 'lavfi',
                            '-i', 'sine=frequency=440:sample_rate=44100', '-t', '20', '-c:v', 'libx264', '-profile:v', 'baseline',
                            '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-ac', '2', '-movflags', '+faststart', mp4],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if r.returncode != 0 or not os.path.exists(mp4):
            print('prueba_video_832: sin ffmpeg con libx264 y aac: SE OMITE')
            return 0
        DATOS = open(mp4, 'rb').read()
        socketserver.TCPServer.allow_reuse_address = True
        srv = socketserver.ThreadingTCPServer(('0.0.0.0', PUERTO), H)
        threading.Thread(target=srv.serve_forever, daemon=True).start()
        serie = os.path.join(d, 'serie.txt')
        a = ['qemu-system-x86_64', '-machine', 'pc', '-m', '2G', '-smp', '2', '-cdrom', ISO,
             '-netdev', 'user,id=n0', '-device', 'virtio-net-pci,netdev=n0',
             '-fw_cfg', f'name=opt/soma/cmds,string=@8000;navegador video http://10.0.2.2:{PUERTO}/v832.mp4',
             '-serial', f'file:{serie}', '-display', 'none', '-no-reboot']
        p = subprocess.Popen(a, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        t = ''
        try:
            for _ in range(300):
                try:
                    p.wait(timeout=1)
                except subprocess.TimeoutExpired:
                    pass
                t = open(serie, errors='replace').read() if os.path.exists(serie) else ''
                if 'navegador video:' in t:
                    break
        finally:
            p.kill()
        srv.shutdown()
    linea = re.search(r'navegador video: (.*)', t)
    print('QEMU:', linea.group(1) if linea else '(sin resultado)')
    for l in re.findall(r'\[832\][^\n]*', t):
        print(' ', l)
    ok = bool(linea and linea.group(1).startswith('BIEN'))
    print('prueba_video_832:', 'BIEN' if ok else 'MAL')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
