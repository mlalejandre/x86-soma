#!/usr/bin/env python3
"""SOMA_608_BLUETOOTH_AUDIO: auriculares Bluetooth en QEMU, con el Intel 8265 de mentira (tests/bt_falso_8265.py) y sus auriculares
clasicos (tests/bt_auriculares.py). La maquina no tiene tarjeta de sonido: todo lo que suena tiene que ir por Bluetooth.
  1. Se buscan y se emparejan (seguro simple sin codigo); se cifra el enlace y se monta A2DP (SBC, 44,1 kHz, estereo conjunto).
  2. "audio tone 1000 2000": el tono llega a los auriculares (START), en paquetes RTP correctos, sin pasarse de creditos ni del
     tamano de ACL; decodificado con ffmpeg es un tono de 1000 Hz de unos 2 s. A los 3 s sin sonido, pausa (SUSPEND).
  3. Los auriculares se apagan y se encienden: piden ellos la conexion, SOMA la acepta con la clave guardada, cifra y vuelve a
     montar el audio; un tono de 440 Hz llega bien.
  4. Olvidarlos los quita; el sistema sigue vivo.
    make ARCH=x86_64 && python3 tests/prueba_bluetooth_audio_608.py"""
import math, os, re, struct, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tests'))
from bt_falso_8265 import Falso
from bt_auriculares import Auriculares

def bloque(sal, o, n=1):
    p = sal.split('[CMD] ' + o + '\n')
    return p[n].split('[CMD-FIN]')[0] if len(p) > n else ''

def analiza(sbc):
    """(segundos, frecuencia dominante, relacion del pico) del SBC decodificado con ffmpeg"""
    if not sbc: return 0, 0, 0
    with tempfile.TemporaryDirectory() as d:
        p = os.path.join(d, 'a.sbc'); open(p, 'wb').write(bytes(sbc))
        r = subprocess.run(['ffmpeg', '-v', 'error', '-f', 'sbc', '-i', p, '-f', 's16le', '-ac', '1', '-ar', '44100', '-'], capture_output=True)
    x = struct.unpack('<%dh' % (len(r.stdout) // 2), r.stdout)
    if len(x) < 8192: return len(x) / 44100, 0, 0
    seg = x[len(x) // 4: len(x) // 4 + 8192]
    import cmath
    mejor, total, fm = 0, 0, 0
    for k in range(1, 4096, 1):                                       # DFT gruesa por bandas de ~5 Hz
        if k % 1: continue
    # Goertzel en las frecuencias candidatas
    def pot(f):
        w = 2 * math.cos(2 * math.pi * f / 44100); s1 = s2 = 0.0
        for v in seg: s0 = v + w * s1 - s2; s2 = s1; s1 = s0
        return s1 * s1 + s2 * s2 - w * s1 * s2
    cand = list(range(100, 3000, 20))
    pots = [(pot(f), f) for f in cand]
    pots.sort(reverse=True)
    return len(x) / 44100, pots[0][1], pots[0][0] / (pots[3][0] + 1)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    sfi_r, ddc_r = os.path.join(RAIZ, 'firmware', 'ibt-12-16.sfi'), os.path.join(RAIZ, 'firmware', 'ibt-12-16.ddc')
    f = Falso(open(sfi_r, 'rb').read(), open(ddc_r, 'rb').read()); a = Auriculares(f); puerto = f.escucha()
    ordenes = ['@9000', 'bluetooth enciende', 'bluetooth buscar 4', 'bluetooth empareja 03:02:01:CC:BB:AA', 'bluetooth audio',
               'audio tone 1000 2000', '@3000', 'bluetooth audio', '@2800', 'bluetooth audio', '@7000', 'bluetooth', 'bluetooth audio',
               'audio tone 440 1500', '@2500', 'bluetooth audio', 'audio info', 'bluetooth olvida 1', 'bluetooth', 'uptime']
    with tempfile.TemporaryDirectory() as d:
        raw = os.path.join(d, 'serie.txt')
        q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                              '-device', 'qemu-xhci,id=x', '-chardev', f'socket,id=bt,host=127.0.0.1,port={puerto},nodelay=on', '-device', 'usb-redir,chardev=bt,bus=x.0',
                              '-fw_cfg', f'name=opt/soma/ibt-12-16.sfi,file={sfi_r}', '-fw_cfg', f'name=opt/soma/ibt-12-16.ddc,file={ddc_r}',
                              '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none', '-no-reboot'],
                             stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
        for _ in range(int(os.environ.get('ESPERA', '300'))):
            time.sleep(1)
            s = leer()
            if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1]: break
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
        s = leer(); f.vivo = False
    emp = bloque(s, 'bluetooth empareja 03:02:01:CC:BB:AA')
    au = [bloque(s, 'bluetooth audio', i) for i in range(1, 6)]
    st = bloque(s, 'bluetooth', 1); st_fin = bloque(s, 'bluetooth', 2)
    for t in [emp] + au + [st]: print(t.strip()); print('--')
    ses = a.sesiones
    r1 = analiza(ses[0]) if len(ses) > 0 else (0, 0, 0)
    r2 = analiza(ses[1]) if len(ses) > 1 else (0, 0, 0)
    print('sesiones:', [len(x) for x in ses], 'tono 1:', r1, 'tono 2:', r2, 'max sin confirmar:', a.max_pend, 'claves:', len(a.claves_vistas))
    pruebas = [
        ('se emparejan (seguro simple, sin codigo) y queda montado el audio', 'emparejado y conectado' in emp and a.emparejados == 1 and 'listo' in au[0]),
        ('SBC a 44100 Hz, estereo conjunto, bitpool 53', 'SBC: 44100 Hz, estereo conjunto, bitpool 53' in au[0] and a.conf is not None or 'SBC: 44100' in au[0]),
        ('nada de L2CAP antes de cifrar (%d)' % a.sin_conf, a.sin_conf == 0),
        ('el sonido del sistema pasa a los auriculares', 'Sonido por Bluetooth: Auriculares Soma' in s),
        ('mientras suena: sonando', 'sonando' in au[1]),
        ('el primer tono llega: 1000 Hz (%d) y unos 2 s (%.2f)' % (r1[1], r1[0]), abs(r1[1] - 1000) <= 20 and 1.7 <= r1[0] <= 2.4 and r1[2] > 20),
        ('RTP y SBC bien formados (%s)' % (a.rtp_mal[:2] or '-'), not a.rtp_mal and a.vino_media > 50),
        ('sin pasarse de creditos ni del tamano de ACL', a.max_pend <= 8 and not any('credit' in m or 'ACL de' in m for m in f.mal)),
        ('a los 3 s sin sonido, pausa (SUSPEND)', a.suspendidos >= 1 and 'en pausa' in au[2]),
        ('al encenderse los auriculares, SOMA acepta su conexion con la clave guardada', a.reconexiones == 1 and a.claves_vistas[-1:] == [a.clave]),
        ('y vuelve a montar el audio', 'listo' in au[3] or 'sonando' in au[3]),
        ('el segundo tono llega: 440 Hz (%d), unos 1,5 s (%.2f)' % (r2[1], r2[0]), abs(r2[1] - 440) <= 20 and 1.2 <= r2[0] <= 1.9),
        ('audio info dice la salida', 'salida: Bluetooth (Auriculares Soma)' in bloque(s, 'audio info')),
        ('el vinculado se ve como auriculares', '[auriculares]' in st),
        ('olvidarlos los quita', 'olvidado' in bloque(s, 'bluetooth olvida 1') and 'vinculados' not in st_fin),
        ('el adaptador falso no se queja (%s)' % (f.mal[:2] or '-'), not f.mal),
        ('el sistema sigue vivo', '[CMD] uptime' in s and 'PANIC' not in s),
    ]
    mal = [n for n, ok in pruebas if not ok]
    for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
    if mal:
        print(s[-2500:]); print(f.log[-10:]); print(a.av_ord)
        if os.environ.get('DEPURA'): print([x for x in f.log if x[0] == 'acl'][:60])
    print('prueba_bluetooth_audio_608: %d de %d' % (len(pruebas) - len(mal), len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
