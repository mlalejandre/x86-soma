#!/usr/bin/env python3
"""SOMA_630_MONTAJE_ACABADO: el acabado de Montaje en QEMU. Tres clips (gris 4 s, testsrc2 10 s, azul 6 s), un rotulo en banda en el
primero ("Ana Garcia|Directora"), creditos que suben en el ultimo, una musica de 220 Hz baja, una voz en off (un WAV de 1 kHz) en el
segundo 2 y normalizar al exportar. Comprueba: el archivo del proyecto lo guarda; se intenta grabar la voz con el microfono (si QEMU
da entrada, se anade; si no, avisa); el registro de normalizar; el MP4: la musica baja mientras suena la voz, el volumen eficaz
queda cerca de -16 dBFS, la banda rosa del rotulo esta abajo a la izquierda, los creditos suben; y la ventana (con su tira de
miniaturas) se ve.
    make ARCH=x86_64 && python3 tests/prueba_montaje_630.py      (deja build/tests/montaje_630_*.png)"""
import os, re, socket, subprocess, sys, tempfile, time
import numpy as np
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
BIG = [sys.executable, os.path.join(RAIZ, 'tools', 'bigfs.py')]
def ff(*a): subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + list(a), check=True)

def fotograma(mp4, t, d):
    o = os.path.join(d, 'f%.2f.png' % t)
    ff('-ss', '%.2f' % t, '-i', mp4, '-frames:v', '1', o)
    from PIL import Image
    return np.asarray(Image.open(o).convert('RGB')).astype(int)

def banda(x, hz, f0, ancho=30):
    X = np.abs(np.fft.rfft(x * np.hanning(len(x)))); fr = np.fft.rfftfreq(len(x), 1 / hz)
    return float(np.sqrt(np.sum(X[(fr > f0 - ancho) & (fr < f0 + ancho)] ** 2)))

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    os.makedirs(os.path.join(RAIZ, 'build', 'tests'), exist_ok=True)
    pr = []
    with tempfile.TemporaryDirectory() as d:
        A, C, B, M, V, hdd, raw, mon, wav = (os.path.join(d, n) for n in ('gris.mp4', 'prueba.mp4', 'azul.mp4', 'musica.mp3', 'voz.wav', 'hdd.img', 'serie.txt', 'mon.sock', 'tarjeta.wav'))
        ff('-f', 'lavfi', '-i', 'color=c=0x506070:size=640x360:rate=25:duration=4', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', A)
        ff('-f', 'lavfi', '-i', 'testsrc2=size=640x360:rate=25:duration=10', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', C)
        ff('-f', 'lavfi', '-i', 'color=c=0x102040:size=640x360:rate=25:duration=6', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', B)
        ff('-f', 'lavfi', '-i', 'sine=frequency=220:sample_rate=48000', '-t', '24', '-c:a', 'libmp3lame', '-b:a', '128k', '-ac', '2', M)
        ff('-f', 'lavfi', '-i', 'sine=frequency=1000:sample_rate=48000', '-af', 'volume=2.4', '-t', '3', '-ac', '1', '-c:a', 'pcm_s16le', V)
        open(hdd, 'wb').truncate(512 << 20)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'format'], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'mkdir', '/montaje'], check=True, stdout=subprocess.DEVNULL)
        for f in (A, C, B, M, V): subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'put', f, '/montaje/' + os.path.basename(f)], check=True, stdout=subprocess.DEVNULL)
        ords = ['@9000', 'montaje nuevo Acabado', 'montaje anade /montaje/gris.mp4', 'montaje anade /montaje/prueba.mp4', 'montaje anade /montaje/azul.mp4',
                'montaje titulo 1 banda Ana Garcia // Directora', 'montaje titulo 3 creditos Fin // Gracias por ver', 'montaje musica anade 0 /montaje/musica.mp3',
                'montaje voz 2 /montaje/voz.wav', 'montaje normaliza si', 'montaje voz graba 8', '@2500', 'montaje voz para', 'montaje lista', 'montaje guarda /montaje/acabado.montaje',
                '@6000', 'montaje exporta', 'echo EXPORTANDO', 'montaje ventana']
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-vga', 'none', '-device', 'VGA,edid=on,xres=1920,yres=1080,vgamem_mb=16',
                              '-audiodev', f'wav,id=a0,path={wav}', '-device', 'intel-hda', '-device', 'hda-duplex,audiodev=a0',
                              '-drive', f'file={hdd},format=raw,if=virtio', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ords).replace(',', ',,'),
                              '-serial', f'file:{raw}', '-display', 'none', '-monitor', f'unix:{mon},server,nowait', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        def monitor(o, e=0.6):
            try: s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2); s.send((o + '\n').encode()); time.sleep(e); s.close()
            except OSError: pass
        for _ in range(900):
            time.sleep(1)
            if '[MONTAJE] exportacion ' in leer(): break
        time.sleep(12)                                              # la ventana y su tira de miniaturas
        pp = os.path.join(d, 'v.ppm'); monitor('screendump ' + pp, 2.5)
        try:
            from PIL import Image; Image.open(pp).save(os.path.join(RAIZ, 'build', 'tests', 'montaje_630_ventana.png'))
        except Exception: pass
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        s = leer()
        open(os.path.join(RAIZ, 'build', 'tests', 'montaje_630_serie.txt'), 'w').write(s)
        # el microfono: o graba (y se anade una voz mas) o lo dice
        mic = re.search(r'\[MONTAJE\] voz en off: (\S+) \((\d+) ms\)', s)
        nomic = re.search(r'montaje: (no hay micr\S+|el micr\S+ est\S+ ocupado|no se pudo empezar a grabar|voz en off demasiado corta.*)', s)
        print('  microfono:', mic.group(0) if mic else nomic.group(0) if nomic else '?')
        pr.append(('grabar la voz con el microfono: graba o dice por que no', bool(mic) or bool(nomic)))
        proy = os.path.join(d, 'p.montaje')
        subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', '/montaje/acabado.montaje', proy], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        txt = open(proy).read() if os.path.exists(proy) else ''
        print(txt)
        pr.append(('el proyecto guarda los estilos de titulo', 'titulo banda Ana Garcia|Directora' in txt and 'titulo creditos Fin|Gracias por ver' in txt))
        pr.append(('la voz en off va marcada', bool(re.search(r'voz\.wav\nvoz\n', txt))))
        pr.append(('y normalizar', '\nnormaliza\n' in txt))
        if mic: pr.append(('la voz grabada entra en el proyecto (%s ms)' % mic.group(2), mic.group(1) in txt and int(mic.group(2)) >= 1500))
        nm = re.search(r'\[MONTAJE\] normalizar: ganancia (\d+) %, pico (\d+)', s)
        print('  ', nm.group(0) if nm else s[-800:])
        pr.append(('mide el volumen y sube la mezcla (ganancia %s %%)' % (nm and nm.group(1)), bool(nm) and int(nm.group(1)) > 105))
        sal = os.path.join(d, 'out.mp4')
        m = re.search(r'\[MONTAJE\] exportacion terminada: (\S+(?: \S+)*?\.mp4)', s)
        if m: subprocess.run(BIG + [hdd, '--offset-lba', '16384', 'get', m.group(1), sal], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        pr.append(('exporta', bool(m) and os.path.exists(sal)))
        if os.path.exists(sal):
            au = subprocess.run(['ffmpeg', '-v', 'error', '-i', sal, '-map', '0:a', '-f', 's16le', '-ac', '1', '-ar', '48000', '-'], capture_output=True).stdout
            x = np.frombuffer(au, dtype='<i2').astype(float) if au else np.zeros(1)
            hz = 48000
            seg = lambda a, b: x[int(a * hz):int(b * hz)]
            m_antes, m_voz, v_voz = banda(seg(0.5, 1.7), hz, 220), banda(seg(2.6, 4.6), hz, 220), banda(seg(2.6, 4.6), hz, 1000)
            m_antes /= len(seg(0.5, 1.7)); m_voz /= len(seg(2.6, 4.6)); v_voz /= len(seg(2.6, 4.6))
            print('  musica antes %.1f, durante la voz %.1f (voz %.1f)' % (m_antes, m_voz, v_voz))
            pr.append(('suena la voz en off (1 kHz) en su sitio', v_voz > m_voz))
            pr.append(('la musica baja bajo la voz (%.2f veces)' % (m_antes / max(m_voz, 1e-9)), m_antes > 2.0 * m_voz))
            rms = float(np.sqrt(np.mean(x[: int(mic and 7.5 * hz or len(x))] ** 2))) if len(x) > 1 else 0
            rms = float(np.sqrt(np.mean(x ** 2)))
            db = 20 * np.log10(max(rms, 1) / 32768)
            pr.append(('volumen eficaz cerca de -16 dBFS (%.1f)' % db, -19 < db < -13))
            pr.append(('sin pasar del pico (%d)' % int(np.max(np.abs(x))), np.max(np.abs(x)) < 32700))
            f1 = fotograma(sal, 1.5, d); H, W = f1.shape[:2]
            import shutil
            for t in ('1.50',): shutil.copy(os.path.join(d, 'f%s.png' % t), os.path.join(RAIZ, 'build', 'tests', 'montaje_630_banda.png'))
            rosa = (np.abs(f1[:, :, 0] - 0xF4) < 40) & (np.abs(f1[:, :, 1] - 0x72) < 40) & (np.abs(f1[:, :, 2] - 0xB6) < 40)
            ys, xs = np.nonzero(rosa)
            print('  banda: %d px rosas, x %s, y %s (de %dx%d)' % (len(xs), xs.min() if len(xs) else '-', ys.mean() if len(ys) else '-', W, H))
            pr.append(('el rotulo en banda: raya rosa abajo a la izquierda', len(xs) > 200 and xs.max() < W // 4 and ys.mean() > H * 0.6))
            blanco = lambda f: np.nonzero((f[:, :, 0] > 200) & (f[:, :, 1] > 200) & (f[:, :, 2] > 200))[0]
            t3 = 14.0
            y1, y2 = blanco(fotograma(sal, t3 + 1.0, d)), blanco(fotograma(sal, t3 + 4.5, d))
            shutil.copy(os.path.join(d, 'f%.2f.png' % (t3 + 2.5 if False else t3 + 4.5)), os.path.join(RAIZ, 'build', 'tests', 'montaje_630_creditos.png'))
            print('  creditos: y media %.0f -> %.0f (%d / %d px)' % (y1.mean() if len(y1) else -1, y2.mean() if len(y2) else -1, len(y1), len(y2)))
            pr.append(('los creditos suben', len(y1) > 100 and len(y2) > 100 and y2.mean() < y1.mean() - H * 0.3))
        pr.append(('la ventana se ve', os.path.exists(os.path.join(RAIZ, 'build', 'tests', 'montaje_630_ventana.png'))))
    mal = 0
    for t, ok in pr: print(('  bien  ' if ok else '  MAL   ') + t); mal += not ok
    print('[montaje 630] %d de %d bien' % (len(pr) - mal, len(pr)))
    return 1 if mal else 0

if __name__ == '__main__': sys.exit(main())
