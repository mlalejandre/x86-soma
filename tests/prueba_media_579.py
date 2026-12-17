#!/usr/bin/env python3
"""SOMA_579_MEDIA_COMPLETA: el reproductor en QEMU. Genera con ffmpeg videos y audios de prueba, los mete con fw_cfg
(`media qemu <ext>` los copia a /videos y los reproduce), abre la ventana, pasa a pantalla completa (`media completa`), captura
la pantalla, sale con Esc (por el monitor de QEMU) y mira `media status`.
Comprueba: que reproduce, que la pantalla completa ocupa la pantalla (la imagen llega de un borde al otro, fuera negro), que la
imagen ampliada es suave (bilineal: muchos colores intermedios en un degradado) y que Esc vuelve al escritorio.
    make ARCH=x86_64 && python3 tests/prueba_media_579.py [formatos...]      (deja build/tests/media_579_*.png)
SOMA_863: SOMA_QEMU_CPU=max SOMA_SIMD_ESPERA=SSE4.2 ... prueba las rutinas SIMD del reproductor (sin -cpu, QEMU no tiene SSE4.2: C).
Formatos: avi (MJPEG + PCM, en el nucleo), mp4 (H.264 + AAC a 720p), mp4-1080 y m4a (AAC), mp3, flac y ogg (Vorbis), en el reproductor aislado (SOMA_580, SOMA_581)."""
import os, re, socket, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')

# formato -> (extension, argumentos de ffmpeg para la salida, es video)
FORMATOS = {
    'avi': ('avi', ['-c:v', 'mjpeg', '-q:v', '4', '-pix_fmt', 'yuvj420p', '-c:a', 'pcm_s16le'], '640x360'),
    # SOMA_580_MEDIA_MP4: en el reproductor aislado (vplay), ahora hasta 1080p
    'mp4': ('mp4', ['-c:v', 'libx264', '-profile:v', 'high', '-pix_fmt', 'yuv420p', '-b:v', '2M', '-c:a', 'aac', '-b:a', '128k', '-movflags', '+faststart'], '1280x720'),
    'mp4-360': ('mp4', ['-c:v', 'libx264', '-profile:v', 'baseline', '-pix_fmt', 'yuv420p', '-b:v', '800k', '-c:a', 'aac', '-movflags', '+faststart'], '640x360'),
    'mp4-1080': ('mp4', ['-c:v', 'libx264', '-profile:v', 'main', '-pix_fmt', 'yuv420p', '-b:v', '3M', '-c:a', 'aac', '-movflags', '+faststart'], '1920x1080'),
    # SOMA_582_MEDIA_HEVC: H.265 de 8 bits (hvc1 y hev1)
    'hevc': ('mp4', ['-c:v', 'libx265', '-tag:v', 'hvc1', '-pix_fmt', 'yuv420p', '-x265-params', 'log-level=error', '-b:v', '1M', '-c:a', 'aac', '-movflags', '+faststart'], '1280x720'),
    'hevc-hev1': ('mp4', ['-c:v', 'libx265', '-tag:v', 'hev1', '-pix_fmt', 'yuv420p', '-x265-params', 'log-level=error', '-b:v', '600k', '-c:a', 'aac', '-movflags', '+faststart'], '640x360'),
    # SOMA_583_MEDIA_WEBM: Matroska y WebM
    'webm': ('webm', ['-c:v', 'libvpx-vp9', '-b:v', '600k', '-deadline', 'realtime', '-cpu-used', '8', '-pix_fmt', 'yuv420p', '-c:a', 'libopus', '-b:a', '96k'], '640x360'),
    'mkv': ('mkv', ['-c:v', 'libx264', '-profile:v', 'high', '-pix_fmt', 'yuv420p', '-b:v', '1500k', '-c:a', 'aac', '-b:a', '128k'], '1280x720'),
    'mkv-hevc': ('mkv', ['-c:v', 'libx265', '-pix_fmt', 'yuv420p', '-x265-params', 'log-level=error', '-b:v', '600k', '-c:a', 'libopus'], '640x360'),
    'm4a': ('m4a', ['-c:a', 'aac', '-b:a', '128k'], None),
    # SOMA_581_MEDIA_AUDIO
    'mp3': ('mp3', ['-c:a', 'libmp3lame', '-b:a', '160k'], None),
    'flac': ('flac', ['-c:a', 'flac'], None),
    'ogg': ('ogg', ['-c:a', 'vorbis', '-strict', '-2', '-ac', '2'], None),
}

def genera(fmt, ruta):
    ext, args, video = FORMATOS[fmt]
    ent = ['-f', 'lavfi', '-i', 'testsrc2=size=%s:rate=25' % video] if video else []
    ent += ['-f', 'lavfi', '-i', 'sine=frequency=440:sample_rate=44100']
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + ent + ['-t', '8'] + args + [ruta], check=True)

def frecuencia(ruta):
    """la frecuencia del tono que ha sonado (cruces por cero del canal izquierdo en la parte con sonido); 0 si no hay"""
    import struct, wave
    try:
        w = wave.open(ruta, 'rb')
        n, ch, r = w.getnframes(), w.getnchannels(), w.getframerate()
        d = w.readframes(n)
    except Exception:
        return 0
    m = struct.unpack('<%dh' % (len(d) // 2), d[:len(d) // 2 * 2])[::ch]
    vivos = [i for i in range(0, len(m), 256) if max(abs(x) for x in m[i:i + 256]) > 2000]
    if len(vivos) < 8: return 0
    a, b = vivos[len(vivos) // 4], vivos[len(vivos) * 3 // 4]
    cruces = sum(1 for i in range(a + 1, b) if (m[i - 1] < 0) != (m[i] < 0))
    return cruces / 2 / ((b - a) / r) if b > a else 0

def ppm(ruta):
    d = open(ruta, 'rb').read() if os.path.exists(ruta) else b''
    if not d.startswith(b'P6'): return None
    cab = d.split(b'\n', 3); w, h = map(int, cab[1].split()); return w, h, cab[3]

def una(fmt):
    ext, _, video = FORMATOS[fmt]
    ordenes = ['@9000', 'big format yes', 'media gui', '@1500', 'media qemu ' + ext, '@5000', 'media status', 'media seek 1', '@1200', 'media status']
    if video: ordenes += ['media completa', '@3000', 'media status']
    ordenes += ['@4000', 'media status', 'uptime']
    with tempfile.TemporaryDirectory() as d:
        hdd, raw, mon, med, wav = (os.path.join(d, n) for n in ('hdd.img', 'serie.txt', 'mon.sock', 'm.' + ext, 'salida.wav'))
        open(hdd, 'wb').truncate(256 << 20); genera(fmt, med)
        cpu = ['-cpu', os.environ['SOMA_QEMU_CPU']] if os.environ.get('SOMA_QEMU_CPU') else []   # SOMA_863_VIDEO_SIMD: p. ej. max (SSE4.2 y AVX2)
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-smp', '2', *cpu, '-cdrom', ISO, '-boot', 'd',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes).replace(',', ',,'),
                              '-fw_cfg', f'name=opt/soma/media,file={med}', '-audiodev', f'wav,id=a0,path={wav}', '-device', 'intel-hda', '-device', 'hda-duplex,audiodev=a0',
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def monitor(orden, espera=0.5):
            try:
                s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2)
                s.send((orden + '\n').encode()); time.sleep(espera); s.close()
            except OSError: pass
        caps = {}
        def espera_texto(t, plazo):
            for _ in range(plazo):
                time.sleep(1)
                if t in leer(): return True
            return False
        sal = ''
        if video and espera_texto('[MEDIA] pantalla completa', 200):
            time.sleep(1.5); p = os.path.join(d, 'c.ppm'); monitor('screendump ' + p, 2); caps['completa'] = ppm(p)
            monitor('sendkey esc', 1)
            espera_texto('[MEDIA] fin de la pantalla completa', 10)
            time.sleep(1.5); p = os.path.join(d, 'v.ppm'); monitor('screendump ' + p, 2); caps['ventana'] = ppm(p)
        for _ in range(90):
            time.sleep(1); sal = leer()
            if '[CMD] uptime' in sal and '[CMD-FIN]' in sal.split('[CMD] uptime')[-1]: break
        q.terminate()
        try: q.wait(5)
        except subprocess.TimeoutExpired: q.kill()
        tono = frecuencia(wav)
    estados = [b.split('[CMD-FIN]')[0] for b in sal.split('[CMD] media status\n')[1:]]
    pruebas = [('%s: se reproduce (%s)' % (fmt, estados[0].strip().split('\n')[0][:70] if estados else '-'),
                bool(estados) and ('reproduciendo' in estados[0] or 'terminado' in estados[0]))]
    # el tiempo avanza y la duracion es la del archivo (8 s)
    pos = [tuple(map(int, m)) for m in (re.findall(r'pos (\d+) ms de (\d+) ms', e)[:1] for e in estados) if m for m in m]
    avanza = len(pos) >= 2 and (pos[-1][0] > pos[0][0] or 'terminado' in estados[-1])
    dura = bool(pos) and 7500 <= pos[-1][1] <= 8600
    pruebas.append(('%s: el tiempo avanza y dura 8 s (%s)' % (fmt, pos), avanza and dura))
    salta = len(pos) >= 2 and pos[1][0] < pos[0][0] and pos[1][0] <= 3500   # 'media seek 1' y 1,2 s despues (el video vuelve a la clave anterior: puede ser la del 0)
    pruebas.append(('%s: salta hacia atras (de %s a %s ms)' % (fmt, pos[0][0] if pos else '-', pos[1][0] if len(pos) > 1 else '-'), salta))
    if fmt != 'mp4-1080':                # en QEMU sin KVM el 1080p no se decodifica en tiempo real con varias maquinas a la vez
        pruebas.append(('%s: suena el tono de 440 Hz (%.0f Hz)' % (fmt, tono), 420 <= tono <= 460))
    if video:
        c = caps.get('completa')
        borde = suave = 0
        if c:
            w, h, px = c
            fila = h // 2
            no_negro = [x for x in range(w) if sum(px[(fila * w + x) * 3:(fila * w + x) * 3 + 3]) > 30]
            borde = (min(no_negro), max(no_negro)) if no_negro else (w, 0)
            # los colores distintos en la imagen (un degradado ampliado a bloques da pocos; bilineal, muchos)
            vistos = set(px[(y * w + x) * 3:(y * w + x) * 3 + 3] for y in range(h // 4, h * 3 // 4, 2) for x in range(w // 4, w * 3 // 4, 2))
            suave = len(vistos)
            try:
                from PIL import Image
                Image.frombytes('RGB', (w, h), px[:w * h * 3]).save(os.path.join(RAIZ, 'build', 'tests', 'media_579_%s_completa.png' % fmt))
            except ImportError: pass
        pruebas += [
            ('%s: pantalla completa pedida y atendida' % fmt, '[MEDIA] pantalla completa' in sal),
            ('%s: la imagen llega de borde a borde (%s)' % (fmt, borde), bool(c) and borde[0] <= c[0] * 3 // 100 and borde[1] >= c[0] * 97 // 100),
            ('%s: ampliada con suavidad (%d colores)' % (fmt, suave), suave >= 2000),
            ('%s: Esc vuelve al escritorio' % fmt, '[MEDIA] fin de la pantalla completa' in sal and caps.get('ventana') is not None),
        ]
    if video and os.environ.get('SOMA_SIMD_ESPERA') and fmt not in ('avi',):   # SOMA_863_VIDEO_SIMD: las rutinas que dice usar el reproductor
        m = re.search(r'rutinas de video: ([^\n]+)', '\n'.join(estados))
        pruebas.append(('%s: rutinas de video %s (se esperaba %s)' % (fmt, m.group(1) if m else '-', os.environ['SOMA_SIMD_ESPERA']),
                        bool(m) and m.group(1).startswith(os.environ['SOMA_SIMD_ESPERA'])))
    pruebas.append(('%s: el sistema sigue respondiendo' % fmt, 'Uptime' in sal.split('[CMD] uptime')[-1]))
    return pruebas, sal

def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    fmts = sys.argv[1:] or list(FORMATOS)
    with ThreadPoolExecutor(max_workers=int(os.environ.get('HILOS', '3'))) as ex:
        res = list(ex.map(una, fmts))
    total = mal = 0
    for pruebas, sal in res:
        malas = [n for n, ok in pruebas if not ok]
        for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
        if malas: print(sal[-int(os.environ.get('COLA', '2500')):])
        total += len(pruebas); mal += len(malas)
    print('prueba_media_579: %d de %d' % (total - mal, total))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
