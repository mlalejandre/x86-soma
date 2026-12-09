#!/usr/bin/env python3
"""SOMA_643_PROGRAMAS_MODULO: prueba en QEMU del modulo de arranque programas.mod.

1. Con la ISO normal: el nucleo encuentra programas.mod, el traductor de ordenes (LCM) carga su modelo desde el modulo, y Python,
   JavaScript y la IA local (programas del modulo) se ejecutan.
2. Con una ISO igual pero SIN programas.mod: el sistema arranca igual, dice que falta el modulo, esos programas no se ejecutan
   (con un mensaje claro) y el resto sigue funcionando.
Necesita qemu-system-x86_64 y grub-mkrescue, y la ISO ya construida (make). Devuelve 0 si todo sale bien; VER=1 muestra la salida.
"""
import os, re, shutil, subprocess, sys, tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
B = os.path.join(RAIZ, 'build', 'x86_64')
ISO = os.path.join(B, 'soma.iso')
ORDENES = ['@3000', 'lcm estado', 'python -c "print(6*7)"', 'js -c "print(6*8)"', 'ia estado', 'uptime', '@500']


def arranca(iso, d):
    raw = os.path.join(d, 'serie.txt')
    a = ['qemu-system-x86_64', '-machine', 'pc', '-m', '1G', '-smp', '2', '-cdrom', iso,
         '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ORDENES), '-smbios', 'type=1,serial=soma-auto',
         '-serial', 'file:' + raw, '-display', 'none', '-no-reboot']
    try:
        subprocess.run(a, timeout=int(os.environ.get('PLAZO', '120')), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    except subprocess.TimeoutExpired:
        pass
    s = open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')
    return re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', s)


CON = [
    ('el nucleo encuentra programas.mod', r'\[PROGMOD\] programas del modulo de arranque: \d+ KiB'),
    ('el LCM carga el modelo del modulo', r'modelo de [1-9]\d{3} KiB'),
    ('Python (programa del modulo) se ejecuta', r'(?m)^42$'),
    ('JavaScript (programa del modulo) se ejecuta', r'(?m)^48\s*$'),
    ('la IA local responde', r'motor de IA local'),
    ('ningun aviso del modulo', None),
]
SIN = [
    ('arranca igual sin el modulo', r'\[SOMA ready\]|uptime|[Ss]in parar'),
    ('dice que falta programas.mod', r'\[PROGMOD\] falta el modulo de arranque programas\.mod'),
    ('Python no se ejecuta y lo explica', r'\[progz\] python: el programa no esta disponible'),
    ('el LCM se desactiva sin romper nada', r'\[LCM\] El modelo del traductor no es valido'),
    ('el resto de ordenes sigue', r'(?i)uptime|encendido|arrancado'),
]


def comprueba(nombre, sal, casos):
    f = 0
    for desc, rx in casos:
        ok = ('[PROGMOD] falta' not in sal and 'no es el de este nucleo' not in sal and 'huella SHA-256 no coincide' not in sal) if rx is None \
            else re.search(rx, sal) is not None
        f += not ok
        print(('  ok   ' if ok else '  FALLO'), nombre + ':', desc)
    if f and os.environ.get('VER'):
        print(sal[-5000:])
    return f


def main():
    if not os.path.exists(ISO) or not shutil.which('qemu-system-x86_64'):
        print('falta', ISO, 'o qemu-system-x86_64 (make)')
        return 2
    mk = shutil.which('grub-mkrescue') or shutil.which('i686-elf-grub-mkrescue')
    fallos = 0
    with tempfile.TemporaryDirectory() as d:
        fallos += comprueba('con modulo', arranca(ISO, d), CON)
        if mk and os.path.isdir(os.path.join(B, 'isodir')):
            iso2 = os.path.join(d, 'sin.iso')
            dd = os.path.join(d, 'isodir')
            shutil.copytree(os.path.join(B, 'isodir'), dd)
            os.remove(os.path.join(dd, 'boot', 'programas.mod'))
            subprocess.run([mk, '-o', iso2, dd], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
            fallos += comprueba('sin modulo', arranca(iso2, d), SIN)
        else:
            print('  (sin grub-mkrescue: no se prueba el arranque sin el modulo)')
    total = len(CON) + len(SIN)
    print(f'prueba_programas_643: {total - fallos}/{total} bien' if fallos else 'prueba_programas_643: todo bien')
    return 1 if fallos else 0


if __name__ == '__main__':
    sys.exit(main())
