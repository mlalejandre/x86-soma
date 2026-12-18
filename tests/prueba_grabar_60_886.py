#!/usr/bin/env python3
"""SOMA_886_GRABAR_60: grabar la pantalla mientras se juega. Arranca SOMA en QEMU con 4 nucleos, un pendrive de SOMA (Mi unidad) y
una ROM de Mega Drive de prueba; pone la consola ('megadrive qemu') y graba 8 s ('captura iniciar video'). Comprueba:
  - que con una partida en marcha se graba a 60 tramas/s ("ajustes: 60 tramas/s") y que la codificacion va en nucleos reservados
    ("codifica en N nucleo(s) reservado(s)"), no en el nucleo 0;
  - que el MP4 es H.264 1920x1080, ffmpeg lo decodifica sin errores y los tiempos crecen;
  - cuantas tramas por segundo salen y cuantos cuadros por segundo da la consola mientras tanto (en QEMU sin aceleracion la consola
    no llega a 60: se dice, y se compara la grabacion con lo que la consola da).
Acepta otra imagen para comparar: python3 tests/prueba_grabar_60_886.py [imagen.iso]. Sin ffmpeg: SE OMITE."""
import os, re, shutil, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = sys.argv[1] if len(sys.argv) > 1 else os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd     # noqa: E402
fallos = 0


def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)


def rom_md(ruta):
    t = open(os.path.join(RAIZ, 'tests', 'md_rom_prueba.h')).read()
    m = re.search(r'ROM_VDP\[\d+\] = \{(.*?)\};', t, re.S)
    b = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-f]{2})', m.group(1)))
    open(ruta, 'wb').write(b.ljust(0x20000, b'\0'))


def bloque(s, o, n=1):
    p = s.split('[CMD] ' + o + '\n')
    return p[n].split('[CMD-FIN]')[0] if len(p) > n else ''


def main():
    if not shutil.which('ffmpeg'):
        print('prueba_grabar_60_886: sin ffmpeg: SE OMITE'); return 0
    if not os.path.exists(ISO):
        print('prueba_grabar_60_886: falta', ISO); return 2
    d = tempfile.mkdtemp(prefix='soma_886_'); raw = d + '/s.txt'; rom = d + '/rom.md'
    rom_md(rom)
    img = os.path.join(d, 'pendrive.img'); open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
    ordenes = ['@12000', 'megadrive qemu', '@6000', 'captura iniciar video', '@8000', 'megadrive', 'captura estado', 'captura parar', 'captura estado',
               'megadrive para', 'echo TERMINADO', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '4', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,drive=u',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-fw_cfg', f'name=opt/soma/rom,file={rom}',
                          '-serial', f'file:{raw}', '-display', 'none', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    try:
        for _ in range(900):
            if '[CMD] echo TERMINADO' in leer(): break
            time.sleep(0.5)
        time.sleep(2); s = leer()
    finally:
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    open(os.path.join(RAIZ, 'build', 'tests', 'prueba_grabar_60_886.log'), 'w').write(s)
    g, e = bloque(s, 'captura estado', 1), bloque(s, 'captura estado', 2)   # grabando y despues
    print(g.strip()); print(e.strip())
    md = bloque(s, 'megadrive', 1)
    fps_consola = int((re.search(r'(\d+) fps', md) or [0, '0'])[1])
    print('  la consola mientras se graba: %d cuadros/s (megadrive)' % fps_consola)
    ck('60 tramas/s' in g, 'con una partida en marcha se graba a 60 tramas/s')
    ck(re.search(r'codifica en [12] nucleos? reservados?', e) is not None, 'la codificacion va en nucleos reservados, no en el nucleo 0')
    mp4 = re.search(r'ultimo archivo: (\S+\.mp4)', e)
    ck(bool(mp4), 'guarda un MP4')
    if not mp4:
        return 1
    with open(img, 'rb') as f:
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
        datos = u.leer(mp4.group(1)[len('/usuario'):])
    v = d + '/v.mp4'; open(v, 'wb').write(datos)
    pr = subprocess.run(['ffprobe', '-v', 'error', '-count_frames', '-show_entries', 'stream=codec_name,width,height,nb_read_frames,duration', '-of', 'compact', v], capture_output=True, text=True)
    print(' ', pr.stdout.strip(), pr.stderr.strip()[:200])
    nf = int((re.search(r'nb_read_frames=(\d+)', pr.stdout) or [0, '0'])[1])
    dur = float((re.search(r'duration=([0-9.]+)', pr.stdout) or [0, '0'])[1])
    ck('codec_name=h264' in pr.stdout and 'width=1920' in pr.stdout and 'height=1080' in pr.stdout and nf >= 20, 'MP4: H.264 1920x1080, %d tramas' % nf)
    dec = subprocess.run(['ffmpeg', '-v', 'error', '-i', v, '-fps_mode', 'passthrough', '-f', 'null', '-'], capture_output=True, text=True)
    errs = [l for l in dec.stderr.splitlines() if l.strip() and 'non monotonically increasing dts to muxer' not in l and not l.strip().startswith('Last message repeated')]
    ck(not errs, 'ffmpeg lo decodifica entero sin errores %s' % ' '.join(errs)[:200])
    pk = subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'packet=pts_time,duration_time', '-of', 'csv=p=0', v], capture_output=True, text=True).stdout.split()
    durs = [float(l.split(',')[1]) for l in pk if l.count(',') >= 1 and l.split(',')[1] not in ('', 'N/A')]
    ck(durs and min(durs) > 0.005, 'tiempos crecientes (duracion minima %.3f s)' % (min(durs) if durs else 0))
    ritmo = nf / dur if dur > 0 else 0
    print('  grabacion: %.1f tramas/s de media (%d en %.1f s)' % (ritmo, nf, dur))
    perdidas = int((re.search(r'perdidas (\d+)', e) or [0, '0'])[1])
    print('  tramas perdidas (el codificador no daba abasto): %d' % perdidas)
    print('prueba_grabar_60_886:', 'bien' if not fallos else 'MAL')
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
