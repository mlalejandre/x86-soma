#!/usr/bin/env python3
"""SOMA_585_CAJA_FUERTE: la caja fuerte en QEMU con un pendrive de SOMA de verdad (tools/soma_disco.py, conectado por USB).

Primer arranque: sin contrasena no se guarda nada en la caja; se pone la contrasena en la pantalla de bloqueo (teclas por el
monitor de QEMU), la caja se crea, se guarda una nota, se lee y se mete un archivo de Documentos. Con el pendrive apagado se mira
desde fuera (el lector exFAT de soma_disco.py): la nota esta en el disco cifrada (SOMALLV1) y sin el texto en claro, y el archivo
metido ya no esta en Documentos. Segundo arranque, sin desbloquear: la caja esta cerrada, no se lee ni se escribe.
    make ARCH=x86_64 && python3 tests/prueba_caja_585.py"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd

CLAVE = 'clave123'
SECRETO = 'hola_secreto_585'

def arranca(img, ordenes, d, nombre, teclas=None):
    raw, mon = os.path.join(d, nombre + '.txt'), os.path.join(d, nombre + '.sock')
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,drive=u',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none',
                          '-monitor', f'unix:{mon},server,nowait', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def monitor(o, e=0.15):
        try:
            s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.1); s.send((o + '\n').encode()); time.sleep(e); s.close()
        except OSError: pass
    if teclas:
        espera, texto = teclas
        for _ in range(120):
            time.sleep(1)
            if espera in leer(): break
        time.sleep(3)
        for _ in range(2):                               # la contrasena nueva y la repeticion
            for c in texto: monitor('sendkey ' + c)
            monitor('sendkey ret', 2)
    for _ in range(150):
        time.sleep(1)
        s = leer()
        if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1]: break
    q.terminate()
    try: q.wait(10)
    except subprocess.TimeoutExpired: q.kill()
    return leer()

def bloque(sal, o, n=1):
    partes = sal.split('[CMD] ' + o + '\n')
    return partes[n].split('[CMD-FIN]')[0] if len(partes) > n else ''

def main():
    if not os.path.exists(ISO):
        print('falta', ISO); return 2
    with tempfile.TemporaryDirectory() as d:
        img = os.path.join(d, 'pendrive.img')
        open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
        with open(img, 'r+b') as f:
            sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
            i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
            u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
            u.escribir('/Documentos/contrato.txt', b'contrato privado 585')
        o1 = ['@9000', 'caja escribe antes sin_clave', 'bloqueo contrasena', '@20000', 'caja', 'caja escribe nota ' + SECRETO,
              'caja lee nota', 'caja mete /usuario/Documentos/contrato.txt', 'caja lee contrato.txt', 'caja', 'uptime']
        s1 = arranca(img, o1, d, 'uno', ('[CMD] bloqueo contrasena', CLAVE))
        with open(img, 'rb') as f:
            i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
            u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
            try: nota = u.leer('/Caja fuerte/nota')
            except sd.ErrorDisco: nota = b''
            try: contrato = u.leer('/Caja fuerte/contrato.txt')
            except sd.ErrorDisco: contrato = b''
            sigue = u.existe('/Documentos/contrato.txt') if hasattr(u, 'existe') else any(n == 'contrato.txt' for n, _, _ in u.listar('/Documentos'))
        o2 = ['@9000', 'caja', 'caja lee nota', 'caja escribe otra intento', 'uptime']
        s2 = arranca(img, o2, d, 'dos')
    pruebas = [
        ('sin contrasena no se guarda nada en la caja', 'No se pudo guardar' in bloque(s1, 'caja escribe antes sin_clave')),
        ('con contrasena la caja esta abierta', 'Abierta' in bloque(s1, 'caja')),
        ('guarda la nota', 'Guardado cifrado' in bloque(s1, 'caja escribe nota ' + SECRETO)),
        ('y la lee en claro', SECRETO in bloque(s1, 'caja lee nota')),
        ('mete un archivo de Documentos', 'Metido en la caja' in bloque(s1, 'caja mete /usuario/Documentos/contrato.txt')),
        ('y lo lee', 'contrato privado 585' in bloque(s1, 'caja lee contrato.txt')),
        ('en el disco, la nota va cifrada (%r...)' % nota[:8], nota.startswith(b'SOMALLV1') and SECRETO.encode() not in nota),
        ('el archivo metido tambien', contrato.startswith(b'SOMALLV1') and b'contrato privado' not in contrato),
        ('y ya no esta en Documentos', not sigue),
        ('al arrancar otra vez, la caja esta cerrada', 'Cerrada' in bloque(s2, 'caja')),
        ('no se lee', 'No se puede leer' in bloque(s2, 'caja lee nota')),
        ('ni se escribe', 'No se pudo guardar' in bloque(s2, 'caja escribe otra intento')),
    ]
    mal = [n for n, ok in pruebas if not ok]
    for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
    if mal: print(s1[-3000:]); print(s2[-1500:])
    print('prueba_caja_585: %d de %d' % (len(pruebas) - len(mal), len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
