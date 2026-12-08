#!/usr/bin/env python3
"""SOMA_606_KASLR: en QEMU, dos arranques. El monton del nucleo queda en sitios distintos (y dentro de la ventana), las pilas de
arranque e IST tienen su pagina de guarda, los dos nucleos arrancan y el sistema sigue funcionando (heap, ps, un programa).
    make ARCH=x86_64 && python3 tests/prueba_kaslr_606.py"""
import os, re, subprocess, sys, tempfile
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)

def arranca(ordenes, d):
    import time
    raw = os.path.join(d, 'serie.txt')
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none',
                          '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    for _ in range(int(os.environ.get("ESPERA", "600"))):
        time.sleep(1)
        s = leer()
        if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1]: break
    q.terminate()
    try: q.wait(10)
    except subprocess.TimeoutExpired: q.kill()
    return leer()

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    ordenes = ['@3000', 'heap', 'ps', 'python -c "print(6*7)"', 'uptime']
    bases = []
    for n in range(2):
        with tempfile.TemporaryDirectory() as d:
            s = arranca(ordenes, d)
        m = re.search(r'KHEAP: Inicializado en 0x([0-9A-Fa-f]+)', s)
        base = int(m.group(1), 16) if m else None
        bases.append(base)
        print(f'arranque {n + 1}: monton en', hex(base) if base is not None else '?')
        ck(base is not None and 0x4000000000 <= base < 0x4000000000 + (4 << 30) and base % (2 << 20) == 0,
           'base del monton en la ventana de 256 GiB + 4 GiB y alineada a 2 MiB')
        ck('PILAS: 4 paginas de guarda' in s, 'guardas en las pilas de arranque e IST1/2/3')
        ck('Base Virtual:' in s and '[CMD] heap' in s, 'la orden heap funciona')
        ck('42' in s.split('[CMD] python')[-1].split('[CMD-FIN]')[0] if '[CMD] python' in s else False, 'un programa de usuario corre')
        ck('SMP: 2 nucleos en marcha' in s, 'arrancan los dos nucleos (pila con guarda en el segundo)')
        ck('PANIC' not in s and 'DESBORDAMIENTO' not in s, 'sin panico')
    ck(None not in bases and bases[0] != bases[1], 'la base cambia de un arranque a otro')
    print('fallos:', fallos)
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
