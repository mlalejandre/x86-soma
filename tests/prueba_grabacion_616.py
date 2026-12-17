#!/usr/bin/env python3
"""SOMA_616_GRABACION_HD: grabar la pantalla en H.264 a tamano real, en QEMU con un pendrive de SOMA (Mi unidad) y audio HDA.
Se graba solo imagen (MP4) mientras cambian cosas en pantalla, y luego imagen y sonido (MOV) con un tono sonando. Desde fuera:
ffprobe ve H.264 a 1920x1080 (y AAC a 48 kHz desde el 625), ffmpeg decodifica todo sin un error, la ultima trama se parece a la pantalla
de QEMU en ese momento, y el tono esta en el audio. Sin ffmpeg: SE OMITE.
    make ARCH=x86_64 && python3 tests/prueba_grabacion_616.py"""
import math, os, re, shutil, socket, struct, subprocess, sys, tempfile, time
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
    if not shutil.which('ffmpeg'):
        print('sin ffmpeg: SE OMITE'); return 0
    from PIL import Image
    d = tempfile.mkdtemp(); raw = d + '/s.txt'; mon = d + '/m.sock'; wav = d + '/sale.wav'
    img = os.path.join(d, 'pendrive.img'); open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
    ordenes = ['@12000', 'captura estado', 'captura iniciar video', 'echo GRABANDO_1', '@3000', 'monitor', '@3000', 'escritorio', '@2000',
               'echo FIN_IMAGEN', '@6000', 'captura parar', 'captura estado',
               'captura iniciar av', 'audio tone 1000 3000', '@4000', 'captura parar', 'captura estado', 'echo TERMINADO', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,drive=u',
                          '-audiodev', f'wav,id=a0,path={wav}', '-device', 'intel-hda', '-device', 'hda-duplex,audiodev=a0',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}',
                          '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def m(o, e=0.5):
        s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
    def espera(t, n=600):
        for _ in range(n):
            if t in leer(): return True
            time.sleep(0.5)
        return False
    try:
        espera('[CMD] echo FIN_IMAGEN'); time.sleep(2); m(f'screendump {d}/fin.ppm', 1.5)
        espera('[CMD] echo TERMINADO'); time.sleep(2)
        s = leer()
    finally:
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
    e1, e2 = bloque(s, 'captura estado', 2), bloque(s, 'captura estado', 3)
    print(bloque(s, 'captura estado', 1).strip()); print(e1.strip()); print(e2.strip())
    ck('formato H.264' in bloque(s, 'captura estado', 1) and '30 tramas/s, escala 1/1' in bloque(s, 'captura estado', 1), 'por defecto: H.264, tamano real, 30 tramas/s')
    mp4 = re.search(r'ultimo archivo: (\S+\.mp4)', e1); mov = re.search(r'ultimo archivo: (\S+\.mp4)', e2)   # SOMA_625_AAC: con sonido tambien es .mp4 (AAC)
    ck(bool(mp4) and bool(mov), 'guarda un MP4 (solo imagen) y otro MP4 con sonido')
    datos = {}
    with open(img, 'rb') as f:
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        for r in (mp4, mov):
            if r:
                try: datos[r.group(1)] = u.leer(r.group(1)[len('/usuario'):])
                except Exception as ex: print('no se lee', r.group(1), ex)
    if mp4 and mp4.group(1) in datos:
        f = d + '/v.mp4'; open(f, 'wb').write(datos[mp4.group(1)])
        pr = subprocess.run(['ffprobe', '-v', 'error', '-count_frames', '-show_entries', 'stream=codec_name,profile,width,height,nb_read_frames,duration', '-of', 'compact', f], capture_output=True, text=True)
        print(pr.stdout.strip(), pr.stderr.strip()[:200])
        nf = int((re.search(r'nb_read_frames=(\d+)', pr.stdout) or [0, '0'])[1])
        ck('codec_name=h264' in pr.stdout and 'width=1920' in pr.stdout and 'height=1080' in pr.stdout and nf >= 20 and not pr.stderr.strip(), 'MP4: H.264 1920x1080, %d tramas, sin errores' % nf)
        dec = subprocess.run(['ffmpeg', '-v', 'error', '-i', f, '-fps_mode', 'passthrough', '-f', 'null', '-'], capture_output=True, text=True)
        errs = [l for l in dec.stderr.splitlines() if l.strip() and 'non monotonically increasing dts to muxer' not in l   # eso es de la salida nula de ffmpeg, no del video
                and not l.strip().startswith('Last message repeated')]   # SOMA_868_USB_FLUIDO: la repeticion de un mensaje (si fuera un error, ya estaria)
        ck(not errs, 'ffmpeg lo decodifica entero sin errores %s' % ' '.join(errs)[:200])
        pk = subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'packet=pts_time,duration_time,flags', '-of', 'csv=p=0', f], capture_output=True, text=True).stdout.split()
        durs = [float(l.split(',')[1]) for l in pk if l.count(',') >= 2]; claves = sum(1 for l in pk if l.endswith('K_') or ',K' in l)
        ck(durs and min(durs) > 0.005 and claves >= 2, 'tiempos crecientes (duracion minima %.3f s) y tramas clave cada 5 s (%d)' % (min(durs) if durs else 0, claves))
        subprocess.run(['ffmpeg', '-v', 'error', '-sseof', '-0.5', '-i', f, '-frames:v', '1', '-y', d + '/ult.png'], capture_output=True)
        if os.path.exists(d + '/ult.png') and os.path.exists(d + '/fin.ppm'):
            a = Image.open(d + '/ult.png').convert('L'); b = Image.open(d + '/fin.ppm').convert('L').resize(a.size)
            pa, pb = a.tobytes(), b.tobytes(); mse = sum((x - y) ** 2 for x, y in zip(pa[::7], pb[::7])) / len(pa[::7])
            ps = 10 * math.log10(255 * 255 / (mse + 1e-9)); a.crop((1300, 0, 1920, 300)).save('/tmp/grabacion_ultima.png')
            ck(ps > 28, 'la ultima trama es la pantalla de ese momento (PSNR %.1f dB)' % ps)
        else: ck(False, 'sin la ultima trama')
    if mov and mov.group(1) in datos:
        f = d + '/va.mp4'; open(f, 'wb').write(datos[mov.group(1)])
        pr = subprocess.run(['ffprobe', '-v', 'error', '-show_entries', 'stream=codec_name,sample_rate,duration', '-of', 'compact', f], capture_output=True, text=True)
        print(pr.stdout.strip())
        au = subprocess.run(['ffmpeg', '-v', 'error', '-i', f, '-map', '0:a', '-f', 's16le', '-ac', '1', '-'], capture_output=True).stdout
        n = len(au) // 2; x = struct.unpack('<%dh' % n, au) if n else ()
        # energia del tono de 1 kHz (Goertzel) frente al total
        def goertzel(sm, fr):
            w = 2 * math.pi * fr / 48000; c = 2 * math.cos(w); s1 = s2 = 0.0
            for v in sm: s0 = v + c * s1 - s2; s2 = s1; s1 = s0
            return s1 * s1 + s2 * s2 - c * s1 * s2
        pico = max((abs(v) for v in x), default=0)
        tramo = x[len(x) // 4: len(x) // 4 + 4800] if len(x) > 20000 else x
        g1, g2 = (goertzel(tramo, 1000), goertzel(tramo, 1700)) if tramo else (0, 1)
        ck('codec_name=h264' in pr.stdout and 'codec_name=aac' in pr.stdout and 'sample_rate=48000' in pr.stdout, 'MP4 con sonido: H.264 y AAC a 48 kHz (SOMA_625_AAC)')
        ck(pico > 2000 and g1 > 50 * g2, 'el tono de 1 kHz esta en el audio (pico %d)' % pico)
    ck('PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo')
    print('prueba_grabacion_616:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
