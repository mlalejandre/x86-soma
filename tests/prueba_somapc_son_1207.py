#!/usr/bin/env python3
"""SOMA_1207_PC_SONIDO: el sonido de SOMA PC en SOMA entero con QEMU: SUENA.COM (tests/asm/pc_suena_1207.asm) encuentra la AdLib y la Sound
Blaster y toca el altavoz (440 Hz), la AdLib (440 Hz) y la Sound Blaster (1000 Hz); QEMU graba lo que sale por la tarjeta y aqui se miran las
notas, lo que duran y si hay cortes. Hacen falta nasm, mtools, numpy y un disquete con DOS (docs/SOMA_PC.md):
    PC_DOS=dos.img python3 tests/prueba_somapc_son_1207.py [CARPETA de capturas]"""
import os, re, shutil, subprocess, sys, tempfile, time, wave
import numpy as np
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd
fallos = 0


def ck(ok, d):
    global fallos
    fallos += not ok
    print(('  bien  ' if ok else '  MAL   ') + d)


def main():
    dos = os.environ.get('PC_DOS')
    if not dos or not os.path.exists(ISO):
        print('prueba_somapc_son_1207: hacen falta PC_DOS=disquete.img y build/x86_64/soma.iso'); return 2
    d = tempfile.mkdtemp(); img, di, com, wav, raw = (os.path.join(d, n) for n in ('pen.img', 'dos.img', 'SUENA.COM', 's.wav', 's.txt'))
    shutil.copy(dos, di); subprocess.check_call(['nasm', '-f', 'bin', '-o', com, os.path.join(RAIZ, 'tests/asm/pc_suena_1207.asm')]); subprocess.check_call(['mcopy', '-o', '-i', di, com, '::'])
    open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT)); u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n); u.mkdirs('/DOS'); u.escribir('/DOS/dos.img', open(di, 'rb').read())
    ordenes = ['@15000', 'audio vol 100', 'abrir somapc', 'abrir somapc velocidad 6', 'abrir somapc disco a /usuario/DOS/dos.img', 'abrir somapc enciende', 'sleep 14000', 'audio info', 'abrir somapc teclea suena~', 'sleep 7000',
               'abrir somapc texto', 'audio info', 'sleep 7000', 'audio info', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', os.environ.get('NUCLEOS', '2'), '-cdrom', ISO, '-boot', 'd', '-device', 'qemu-xhci,id=x', '-drive', 'if=none,id=u,format=raw,file=' + img,
                          '-device', 'usb-storage,bus=x.0,drive=u', '-smbios', 'type=1,serial=soma-auto', '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', 'file:' + raw, '-display', 'none',
                          '-audiodev', 'wav,id=a0,path=' + wav, '-device', 'intel-hda', '-device', 'hda-duplex,audiodev=a0', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def leer():
        return re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    for _ in range(int(os.environ.get('ESPERA', '300'))):
        time.sleep(1); s = leer()
        if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1]:
            break
    time.sleep(2); q.terminate(); q.wait(10); s = leer()
    if len(sys.argv) > 1:
        os.makedirs(sys.argv[1], exist_ok=True); shutil.copy(wav, sys.argv[1]); open(os.path.join(sys.argv[1], 'son.txt'), 'w').write(s)
    t = s.split('[CMD] abrir somapc texto')[-1]
    ck('AdLib: si' in t, 'DOS encuentra la AdLib'); ck('DSP 2.01' in t, 'y la Sound Blaster'); ck('IRQ y DMA: bien' in t, 'por DMA y con su IRQ'); ck('PANIC' not in s, 'sin fallos del nucleo')
    b = open(wav, 'rb').read(); r = int.from_bytes(b[24:28], 'little'); a = np.frombuffer(b[44:44 + (len(b) - 44) // 4 * 4], '<i2').reshape(-1, 2)[:, 0].astype(float)
    p = r // 20; tramos = []                                    # de 50 en 50 ms: que nota suena
    for i in range(0, len(a) - p, p):
        x = a[i:i + p]; e = np.sqrt((x ** 2).mean())
        f = 0 if e < 400 else (np.abs(np.fft.rfft(x * np.hanning(p), r))[60:].argmax() + 60)
        if tramos and abs(tramos[-1][0] - f) < 15:
            tramos[-1][1] += 1; tramos[-1][2].append(f)
        else:
            tramos.append([f, 1, [f]])
    largos = [(int(np.median(v)), n * 50) for f, n, v in tramos if f and n >= 8]; print('  notas (Hz, ms):', largos)
    n = [x for x in largos]; ck(len(n) == 3 and all(abs(x[0] - y) < 8 for x, y in zip(n, (440, 440, 1000))), 'tres notas: 440, 440 y 1000 Hz, sin cortes')
    ck(len(n) == 3 and all(700 <= x[1] <= 1250 for x in n), 'de un segundo, mas o menos, cada una (QEMU a veces se para)')
    print('prueba_somapc_son_1207:', 'OK' if not fallos else 'FALLOS')
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
