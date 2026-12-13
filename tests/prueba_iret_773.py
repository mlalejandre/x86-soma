#!/usr/bin/env python3
"""SOMA_773_IRET: reproduce en QEMU el fallo de la issue #1 (#GP con codigo 0x18 en el iretq de isr_common_stub al volver a un
proceso de ring 3) y comprueba que ahora se termina ese proceso y el sistema sigue. Con el depurador de QEMU (gdb): se para en
isr_vuelta_iretq cuando el marco vuelve a ring 3 (CS = 0x23), se cambia su SS por 0x18 (el selector con RPL 0: la CPU da #GP 0x18,
lo mismo que en el equipo real) y se sigue.
    make ARCH=x86_64 && python3 tests/prueba_iret_773.py"""
import os, re, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
ELF = os.path.join(RAIZ, 'build', 'x86_64', 'soma.elf')
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    nm = subprocess.run(['nm', ELF], capture_output=True, text=True).stdout
    m = re.search(r'^([0-9a-f]+) T isr_vuelta_iretq$', nm, re.M)
    if not m: print('falta isr_vuelta_iretq en', ELF); return 2
    dir_iret = int(m.group(1), 16)
    d = tempfile.mkdtemp(); raw = os.path.join(d, 's.txt')
    with socket.socket() as s: s.bind(('127.0.0.1', 0)); puerto = s.getsockname()[1]
    ordenes = ['@9000', 'echo LISTO', '@8000', 'exec /bin/sysfuzz.elf "1 4000000" 60000', 'echo DESPUES', 'uptime']
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none',
                          '-gdb', f'tcp:127.0.0.1:{puerto}', '-no-reboot'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def espera(t, n=600):
        for _ in range(n):
            if t in leer(): return True
            time.sleep(0.5)
        return False
    s = ''
    try:
        ck(espera('LISTO'), 'arranca')
        guion = os.path.join(d, 'g.gdb')
        with open(guion, 'w') as f:
            f.write('set pagination off\nset confirm off\nset architecture i386:x86-64\n')
            f.write(f'target remote 127.0.0.1:{puerto}\n')
            f.write(f'break *0x{dir_iret:x} if *(unsigned long *)($rsp + 8) == 0x23\n')
            f.write('continue\n')
            f.write('printf "SS antes: 0x%lx\\n", *(unsigned long *)($rsp + 32)\n')
            f.write('set var *(unsigned long *)($rsp + 32) = 0x18\n')
            f.write('delete\ndetach\nquit\n')
        g = subprocess.run(['gdb', '-batch', '-x', guion], capture_output=True, text=True, timeout=240)
        print('  gdb:', ' | '.join(l for l in g.stdout.splitlines() if 'SS antes' in l or 'Breakpoint' in l)[:300])
        ck('SS antes: 0x1b' in g.stdout, 'gdb paro en la vuelta a ring 3 y cambio el SS por 0x18')
        espera('[CMD] uptime', 300); time.sleep(2)
        s = leer()
    finally:
        q.terminate()
        try: q.wait(10)
        except subprocess.TimeoutExpired: q.kill()
    lineas = [l for l in s.splitlines() if '[IRET]' in l or 'proceso terminado' in l]
    for l in lineas[:4]: print('  serie:', l.strip()[:200])
    ck(any('[IRET]' in l and 'vector 13' in l and 'SS 0x00000018' in l for l in lineas), 'se cuenta el marco que fallo')
    ck(any('proceso terminado por excepcion de CPU: vector 13' in l for l in lineas), 'se termina el proceso')
    ck('KERNEL PANIC' not in s and '[CMD] uptime' in s, 'el sistema sigue vivo (sin panico)')
    print('prueba_iret_773:', 'TODO BIEN' if not fallos else f'{fallos} fallos')
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
