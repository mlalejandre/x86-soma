#!/usr/bin/env python3
"""SOMA_1248_MAC_040: la MMU del 68040 de SOMA MAC contra la de qemu-system-m68k: el mismo programa (tests/asm/mac_mmu_1248.c), con tablas y accesos al azar, en los dos.
Hacen falta gcc-m68k-linux-gnu y qemu-system-m68k.     python3 tools/mac_prueba_mmu.py [semilla]"""
import os, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOST = r'''
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mac_cpu.h"
static struct mcpu C; static uint8_t R[8 << 20]; static int fin;
static uint8_t *pag(void *x, uint32_t f, int q) { (void)x; (void)q; return f < sizeof R ? R + f : 0; }
static int lee(void *x, uint32_t f, int n, uint32_t *v) { (void)x; (void)f; (void)n; *v = 0; return 0; }
static int esc(void *x, uint32_t f, int n, uint32_t v) { static int u; (void)x; (void)n; if (f == 0xFF008000u) { putchar((int)v); if (u == 'N' && v == '\n') fin = 1; u = (int)v; } return 0; }
int main(int c, char **a) { FILE *f = fopen(a[1], "rb"); (void)c; fread(R + 0x100000, 1, 0x40000, f); C.modelo = 40; C.con_fpu = 1; C.pagina = pag; C.lee = lee; C.esc = esc; R[1] = 0x18; R[5] = 0x10; mcpu_reinicia(&C); for (int i = 0; i < 40000 && !fin; i++) mcpu_corre(&C, 100000); return 0; }
'''


def main():
    sem = sys.argv[1] if len(sys.argv) > 1 else '1'
    with tempfile.TemporaryDirectory() as d:
        subprocess.check_call(['m68k-linux-gnu-gcc', '-m68040', '-O1', '-ffreestanding', '-fno-builtin', '-fno-pic', '-nostdlib', '-static', '-w', '-DSEM=' + sem, '-Wl,-Ttext=0x100000', '-Wl,--build-id=none', '-o', d + '/p', os.path.join(RAIZ, 'tests/asm/mac_mmu_1248.c')])
        subprocess.check_call(['m68k-linux-gnu-objcopy', '-O', 'binary', d + '/p', d + '/p.bin']); open(d + '/h.c', 'w').write(HOST)
        subprocess.check_call(['gcc', '-O2', '-w', '-fwrapv', '-I' + RAIZ + '/src/apps', '-I' + RAIZ + '/src', d + '/h.c', RAIZ + '/src/apps/mac_cpu.c', RAIZ + '/src/apps/pc_fpu.c', '-o', d + '/h'])
        a = subprocess.run([d + '/h', d + '/p.bin'], capture_output=True).stdout.decode('latin1')
        q = subprocess.Popen(['qemu-system-m68k', '-M', 'virt', '-cpu', 'm68040', '-m', '16', '-kernel', d + '/p', '-display', 'none', '-monitor', 'none', '-serial', 'file:' + d + '/q'], stderr=subprocess.PIPE)
        b = ''
        for _ in range(240):
            time.sleep(0.5); b = open(d + '/q', 'rb').read().decode('latin1') if os.path.exists(d + '/q') else ''
            if 'FIN' in b or q.poll() is not None:
                break
        q.kill()
    A, B = a.replace('\r', '').split('\n'), b.replace('\r', '').split('\n'); mal = 0
    for x, y in zip(A, B):
        if x != y:
            mal += 1
            if mal < 9:
                print('SOMA', x); print('QEMU', y)
    ok = 'FIN' in a and 'FIN' in b and not mal
    print('mac_prueba_mmu: %s (%d casos, %d distintos)' % ('OK' if ok else 'MAL', min(len(A), len(B)) - 2, mal)); return 0 if ok else 1


sys.exit(main())
