#!/usr/bin/env python3
"""SOMA_584_REPOSO: el reposo con la pantalla apagada en QEMU. `reposo` apaga la pantalla (captura en negro), `reposo estado` lo
dice, una tecla (por el monitor de QEMU) lo termina y el escritorio vuelve a dibujarse.
    make ARCH=x86_64 && python3 tests/prueba_reposo_584.py"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')

def ppm_brillo(ruta):
    d = open(ruta, 'rb').read() if os.path.exists(ruta) else b''
    if not d.startswith(b'P6'): return -1
    cab = d.split(b'\n', 3); w, h = map(int, cab[1].split()); px = cab[3]
    return sum(px[i] for i in range(0, w * h * 3, 997)) / max(1, len(range(0, w * h * 3, 997)))

def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    ordenes = ['@9000', 'echo ANTES', '@3000', 'reposo', '@2500', 'reposo estado']
    with tempfile.TemporaryDirectory() as d:
        hdd, raw, mon = (os.path.join(d, n) for n in ('hdd.img', 'serie.txt', 'mon.sock'))
        open(hdd, 'wb').truncate(64 << 20)
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-cdrom', ISO, '-boot', 'd', '-drive', f'file={hdd},format=raw,if=virtio',
                              '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none',
                              '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def monitor(o, e=0.5):
            try:
                s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2); s.send((o + '\n').encode()); time.sleep(e); s.close()
            except OSError: pass
        for _ in range(120):
            time.sleep(1)
            if '[CMD] echo ANTES' in leer(): break
        time.sleep(1); monitor('screendump ' + os.path.join(d, 'a.ppm'), 2); antes = ppm_brillo(os.path.join(d, 'a.ppm'))
        for _ in range(60):
            time.sleep(1)
            if '[CMD] reposo estado' in leer(): break
        time.sleep(1); monitor('screendump ' + os.path.join(d, 'r.ppm'), 2); negro = ppm_brillo(os.path.join(d, 'r.ppm'))
        monitor('sendkey a', 1)
        for _ in range(10):
            time.sleep(1)
            if '[REPOSO] fin' in leer(): break
        time.sleep(2); monitor('screendump ' + os.path.join(d, 'v.ppm'), 2); vuelta = ppm_brillo(os.path.join(d, 'v.ppm'))
        sal = leer()
        q.terminate()
        try: q.wait(5)
        except subprocess.TimeoutExpired: q.kill()
    est = sal.split('[CMD] reposo estado\n')[-1].split('[CMD-FIN]')[0] if '[CMD] reposo estado' in sal else ''
    pruebas = [
        ('la orden entra en reposo', '[REPOSO] reposo' in sal),
        ('reposo estado lo dice (%s)' % est.strip()[:40], 'activo' in est),
        ('la pantalla, en negro (brillo %.1f)' % negro, 0 <= negro < 3),
        ('una tecla lo termina', '[REPOSO] fin' in sal),
        ('el escritorio vuelve (brillo %.1f; antes %.1f)' % (vuelta, antes), antes > 0 and abs(vuelta - antes) <= max(1.0, antes * 0.15)),
    ]
    mal = [n for n, ok in pruebas if not ok]
    for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
    if mal: print(sal[-2000:])
    print('prueba_reposo_584: %d de %d' % (len(pruebas) - len(mal), len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
