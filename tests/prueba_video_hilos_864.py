#!/usr/bin/env python3
"""SOMA_864_VIDEO_HILOS: el H.265 con hilos de calculo de verdad, en SOMA (QEMU), en los nucleos secundarios.
Arranca SOMA con 4 nucleos, reproduce un H.265 de 1280x720 con sonido (media qemu), salta atras, y comprueba:
  - que se reproduce hasta el final sin fotogramas malos (en QEMU sin aceleracion se salta muchos para seguir al sonido);
  - que los nucleos secundarios han hecho trabajos durante el video (cpus: los hilos del decodificador);
  - que ningun hilo cae ("hilo terminado por excepcion") ni el reproductor dice "Fallo al decodificar con varios nucleos";
  - que el sistema sigue respondiendo.
Con SOMA_QEMU_CPU=max, ademas con las rutinas SSE4.2 + AVX2 del 863. Con el argumento vp9 (SOMA_865), un WebM VP9 de 1280x720 con
dos columnas de tiles y sonido Opus en lugar del H.265.
    make ARCH=x86_64 && python3 tests/prueba_video_hilos_864.py [vp9]"""
import os, re, subprocess, sys, tempfile, time

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')


def trabajos(txt):
    """{nucleo: ms ocupado} de la salida de 'cpus' (los hilos del video cuentan ahi; el pintado repartido, muy poco)"""
    return {int(a): int(b) for a, b in re.findall(r'nucleo +(\d+) +calculo +APIC \d+ +trabajos \d+ +ocupado (\d+) ms', txt)}


def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    vp9 = len(sys.argv) > 1 and sys.argv[1] == 'vp9'            # SOMA_865_VP9_HILOS: un WebM VP9 con 2 columnas de tiles, como YouTube
    ordenes = ['@9000', 'big format yes', 'echo V864_A', 'cpus', 'media gui', '@1500', 'media qemu ' + ('webm' if vp9 else 'mp4'), '@9000', 'media status', 'echo V864_B', 'cpus',
               'media seek 1', '@3000', 'media status', '@7000', 'media status', 'echo V864_C', 'cpus', 'uptime', 'echo V864_FIN']
    with tempfile.TemporaryDirectory(prefix='soma_864_') as d:
        hdd, log, med = (os.path.join(d, n) for n in ('hdd.img', 'serie.txt', 'v.webm' if vp9 else 'v.mp4'))
        open(hdd, 'wb').truncate(256 << 20)
        fuente = ['-f', 'lavfi', '-i', 'testsrc2=size=1280x720:rate=30:duration=8', '-f', 'lavfi', '-i', 'sine=frequency=440:duration=8']
        if vp9:
            cod = ['-c:v', 'libvpx-vp9', '-b:v', '1800k', '-tile-columns', '2', '-deadline', 'realtime', '-cpu-used', '8', '-pix_fmt', 'yuv420p',
                   '-c:a', 'libopus']
        else:
            cod = ['-c:v', 'libx265', '-x265-params', 'log-level=error', '-tag:v', 'hvc1', '-b:v', '1500k', '-pix_fmt', 'yuv420p', '-c:a', 'aac',
                   '-movflags', '+faststart']
        subprocess.run(['ffmpeg', '-nostdin', '-loglevel', 'error', '-y'] + fuente + cod + [med], check=True)
        cpu = ['-cpu', os.environ['SOMA_QEMU_CPU']] if os.environ.get('SOMA_QEMU_CPU') else []
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-smp', '4', *cpu, '-cdrom', ISO, '-boot', 'd',
                              '-smbios', 'type=1,serial=soma-auto', '-drive', f'file={hdd},format=raw,if=virtio',
                              '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes).replace(',', ',,'),
                              '-fw_cfg', f'name=opt/soma/media,file={med}', '-audiodev', 'none,id=a0', '-device', 'intel-hda',
                              '-device', 'hda-duplex,audiodev=a0', '-serial', f'file:{log}', '-display', 'none', '-no-reboot'],
                             stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        txt = ''
        try:
            fin = time.time() + 420
            while time.time() < fin and q.poll() is None:
                time.sleep(2)
                txt = open(log, errors='replace').read() if os.path.exists(log) else ''
                if 'V864_FIN' in txt.split('[CMD] echo V864_FIN')[-1]:
                    break
        finally:
            q.kill(); q.wait()
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    open(os.path.join(RAIZ, 'build', 'tests', 'prueba_video_hilos_864.log'), 'w').write(txt)
    tramo = lambda a, b: txt[txt.find(a):txt.find(b, txt.find(a) + 1)] if a in txt and b in txt else ''
    a, b, c = trabajos(tramo('V864_A', 'V864_B')), trabajos(tramo('V864_B', 'V864_C')), trabajos(tramo('V864_C', 'V864_FIN'))
    estados = [e.split('[CMD-FIN]')[0] for e in txt.split('[CMD] media status')[1:]]
    sec = sum(c.get(k, 0) - a.get(k, 0) for k in c if k > 0)
    pruebas = [
        ('se reproduce', bool(estados) and ('reproduciendo' in estados[0] or 'terminado' in estados[0])),
        ('llega al final sin fotogramas malos (%s)' % (re.findall(r'pos \d+ ms de \d+ ms', estados[-1])[:1] if estados else '-'),
         bool(estados) and (re.search(r'pos (\d+) ms de \1 ms', estados[-1]) is not None or 'terminado' in estados[-1]) and ', malos 0,' in estados[-1]),
        ('los nucleos secundarios trabajan durante el video (%d ms)' % sec, sec > 1000),
        ('ningun hilo cae', 'hilo terminado por excepcion' not in txt and 'varios nucleos' not in txt),
        ('el sistema sigue respondiendo', 'Uptime' in txt.split('[CMD] uptime')[-1]),
    ]
    m = re.search(r'rutinas de video: ([^\n]+)', '\n'.join(estados))
    print('  rutinas de video:', m.group(1) if m else '-', '| ms ocupados por nucleo: antes', a, 'despues', c)
    for n, ok in pruebas:
        print(('ok    ' if ok else 'FALLO ') + n)
    mal = sum(1 for _, ok in pruebas if not ok)
    print('prueba_video_hilos_864:', 'bien' if not mal else '%d fallos' % mal)
    return 1 if mal else 0


if __name__ == '__main__':
    sys.exit(main())
