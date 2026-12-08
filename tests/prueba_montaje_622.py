#!/usr/bin/env python3
"""SOMA_622_MONTAJE_DECOD: el modo fotogramas del decodificador aislado, en QEMU, con la orden "montaje fotogramas".
Genera con ffmpeg un MP4 (H.264 a 1280x720, 25 fps), un WebM (VP9) y un M4A (solo sonido), los mete con fw_cfg
(`montaje qemu`) y pide fotogramas: desde el principio reducidos a 320 de ancho, desde 3 s a tamano real, y del M4A (que no
tiene video: tiene que decirlo, no colgarse). Tambien un archivo que no existe.
    make ARCH=x86_64 && python3 tests/prueba_montaje_622.py"""
import os, re, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')

RECETAS = {
    'mp4': ['-f', 'lavfi', '-i', 'testsrc2=size=1280x720:rate=25', '-f', 'lavfi', '-i', 'sine=frequency=440', '-t', '6',
            '-c:v', 'libx264', '-profile:v', 'high', '-bf', '2', '-pix_fmt', 'yuv420p', '-b:v', '1500k', '-c:a', 'aac', '-movflags', '+faststart'],
    'webm': ['-f', 'lavfi', '-i', 'testsrc2=size=640x360:rate=25', '-t', '6', '-c:v', 'libvpx-vp9', '-b:v', '500k', '-deadline', 'realtime',
             '-cpu-used', '8', '-pix_fmt', 'yuv420p', '-an'],
    'm4a': ['-f', 'lavfi', '-i', 'sine=frequency=440', '-t', '4', '-c:a', 'aac'],
}

def arranca(ext, ordenes):
    with tempfile.TemporaryDirectory() as d:
        hdd, raw, med = (os.path.join(d, n) for n in ('hdd.img', 'serie.txt', 'v.' + ext))
        open(hdd, 'wb').truncate(256 << 20)
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + RECETAS[ext] + [med], check=True)
        ords = ['@8000', 'big format yes', 'montaje qemu v.' + ext] + ordenes + ['echo FIN_MONTAJE']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-fw_cfg', f'name=opt/soma/montaje,file={med}', '-serial', f'file:{raw}', '-display', 'none', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        sal = ''
        for _ in range(400):
            time.sleep(1)
            sal = re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
            if '\nFIN_MONTAJE' in sal: break
        q.terminate()
        try: q.wait(5)
        except subprocess.TimeoutExpired: q.kill()
    return sal

def bloques(sal):
    """la salida de cada 'montaje fotogramas'"""
    return [b.split('[CMD-FIN]')[0] for b in sal.split('[CMD] montaje fotogramas')[1:]]

def fotos(b):
    return [(int(p), int(w), int(h)) for p, w, h in re.findall(r'\[MONTAJE\] fotograma (\d+) ms (\d+)x(\d+)', b)]

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 1
    pruebas = []
    s = arranca('mp4', ['montaje fotogramas /montaje/v.mp4 0 30 320', 'montaje fotogramas /montaje/v.mp4 3000 8', 'montaje fotogramas /montaje/no_existe.mp4 0 3'])
    b = bloques(s)
    pruebas.append(('mp4 copiado con montaje qemu', 'montaje: copiado /montaje/v.mp4' in s))
    f = fotos(b[0]) if b else []
    pruebas.append(('mp4 desde 0 a 320 de ancho: 30 fotogramas de 320x180, en orden, cada 40 ms (%s ...)' % f[:3],
                    bool(b) and '[MONTAJE] 30 fotogramas' in b[0] and ', en orden' in b[0] and f and all(w == 320 and h == 180 for _, w, h in f)
                    and f[0][0] == 0 and all(f[i + 1][0] - f[i][0] == 40 for i in range(min(len(f), 12) - 1)) and f[-1][0] == 29 * 40))   # se escriben los 12 primeros y el ultimo
    f = fotos(b[1]) if len(b) > 1 else []
    pruebas.append(('mp4 desde 3 s a tamano real: el primero es el de 3000 ms, 1280x720 (%s ...)' % f[:2],
                    bool(f) and f[0][0] == 3000 and all(w == 1280 and h == 720 for _, w, h in f) and '[MONTAJE] 8 fotogramas' in b[1]))
    pruebas.append(('mp4 duracion 6 s', len(b) > 1 and re.search(r'duracion 60\d\d ms|duracion 59\d\d ms', b[1]) is not None))
    pruebas.append(('archivo que no existe: lo dice', len(b) > 2 and 'No se encuentra el archivo' in b[2]))
    s = arranca('webm', ['montaje fotogramas /montaje/v.webm 2000 6 0'])
    b = bloques(s); f = fotos(b[0]) if b else []
    pruebas.append(('webm (VP9) desde 2 s: 6 fotogramas de 640x360 desde 2000 ms (%s ...)' % f[:2],
                    bool(f) and f[0][0] == 2000 and len(f) == 6 and all(w == 640 and h == 360 for _, w, h in f)))
    s = arranca('m4a', ['montaje fotogramas /montaje/v.m4a 0 3', 'uptime'])
    b = bloques(s)
    pruebas.append(('m4a (sin video): error, no se cuelga (%s)' % (b[0].strip().splitlines()[-1][:90] if b and b[0].strip() else '-'),
                    bool(b) and 'error' in b[0] and '[CMD] uptime' in s))
    mal = 0
    for t, ok in pruebas:
        print(('  bien  ' if ok else '  MAL   ') + t)
        mal += not ok
    print('[montaje 622] %d de %d bien' % (len(pruebas) - mal, len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
