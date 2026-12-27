/* SOMA_1217_PC_286_MMX: las instrucciones MMX de SOMA PC contra las de este equipo (solo x86-64), con registros y memoria al azar y valores de los extremos.
 *   gcc -O2 -fwrapv tools/pc_prueba_mmx.c src/apps/pc_cpu.c src/apps/pc_fpu.c -o /tmp/pmmx && /tmp/pmmx */
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "../src/apps/pc_cpu.h"
static uint64_t R = 88172645463325252ull; static uint64_t rn(void) { R ^= R << 13; R ^= R >> 7; R ^= R << 17; return R; }
static uint8_t RAM[0x20000];
static uint8_t *pag(void *x, uint32_t f, int e) { (void)x; (void)e; return RAM + (f & 0x1F000); }
static uint32_t ent(void *x, uint16_t p, int n) { (void)x; (void)p; (void)n; return 0; }
static void sal(void *x, uint16_t p, uint32_t v, int n) { (void)x; (void)p; (void)v; (void)n; }
static uint8_t le(void *x, uint32_t f) { (void)x; (void)f; return 0; }
static void es(void *x, uint32_t f, uint8_t v) { (void)x; (void)f; (void)v; }
static int ace(void *x) { (void)x; return -1; }
static uint64_t azar(void) { static const uint16_t E[8] = { 0, 1, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF }; uint64_t v = rn(), k = rn(); if (k % 4 == 0) for (int i = 0; i < 4; i++) v = v << 16 | E[k >> (4 + 3 * i) & 7]; if (k % 4 == 1) v = k >> 8 & 0x4F; return v; }
int main(void)
{
    static const uint8_t OP[] = { 0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x6B, 0x6E, 0x6F, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x7E, 0x7F, 0xD1, 0xD2, 0xD3, 0xD5, 0xD8, 0xD9, 0xDB, 0xDC, 0xDD, 0xDF, 0xE1, 0xE2, 0xE5, 0xE8, 0xE9, 0xEB, 0xEC, 0xED, 0xEF, 0xF1, 0xF2, 0xF3, 0xF5, 0xF8, 0xF9, 0xFA, 0xFC, 0xFD, 0xFE };
    static struct pcc c; long malos = 0, n = 20000000; uint8_t *j = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    c.pagina = pag; c.lee = le; c.esc = es; c.ent = ent; c.sal = sal; c.acepta = ace; pcc_reinicia(&c, PCN_586M);
    for (long i = 0; i < n; i++) {
        uint32_t op = OP[rn() % sizeof OP], m = (uint32_t)(rn() & 0x3F) | 0xC0, imm = 0; if (op >= 0x71 && op <= 0x73) { static const uint8_t G[3] = { 2, 4, 6 }; uint32_t g = G[rn() % 3]; if (op == 0x73 && g == 4) g = 2; m = 0xC0 | g << 3 | (m & 7); imm = 1; }
        else if (rn() & 1) m = (m & 0x38) | 6;
        if ((op == 0x6E || op == 0x7E) && m >= 0xC0) m &= 0xFB;                    /* AX a BX */
        uint64_t M[8], N[8], Q[2] = { azar(), azar() }, H[2]; for (int k = 0; k < 8; k++) M[k] = azar();
        uint32_t im = (uint32_t)rn() & 0x7F; memcpy(H, Q, 16); uint8_t *p = j; *p++ = 0x0F; *p++ = (uint8_t)op; *p++ = (uint8_t)m; if (imm) *p++ = (uint8_t)im; *p++ = 0xC3;
        uint64_t a = rn(), cc = rn(), d = rn(), b = rn(); c.r[0].d = (uint32_t)a; c.r[1].d = (uint32_t)cc; c.r[2].d = (uint32_t)d; c.r[3].d = (uint32_t)b;
        __asm__ volatile ("movq (%[M]),%%mm0; movq 8(%[M]),%%mm1; movq 16(%[M]),%%mm2; movq 24(%[M]),%%mm3; movq 32(%[M]),%%mm4; movq 40(%[M]),%%mm5; movq 48(%[M]),%%mm6; movq 56(%[M]),%%mm7; call *%[j];"
            "movq %%mm0,(%[N]); movq %%mm1,8(%[N]); movq %%mm2,16(%[N]); movq %%mm3,24(%[N]); movq %%mm4,32(%[N]); movq %%mm5,40(%[N]); movq %%mm6,48(%[N]); movq %%mm7,56(%[N]); emms"
            : "+a"(a), "+c"(cc), "+d"(d), "+b"(b) : [M] "r"(M), [N] "r"(N), [j] "r"(j), "S"(H) : "memory", "cc");
        uint32_t o = 0; RAM[0x2000 + o++] = 0x67; RAM[0x2000 + o++] = 0x0F; RAM[0x2000 + o++] = (uint8_t)op; RAM[0x2000 + o++] = (uint8_t)m; if (imm) RAM[0x2000 + o++] = (uint8_t)im;
        memcpy(RAM + 0x3000, Q, 16); for (int k = 0; k < 8; k++) { c.fpu.r[k].m = M[k]; c.fpu.r[k].se = 0; } c.fpu.hay = 0; c.fpu.top = 5; c.r[PC_SI].d = 0x3000; pcc_salta_a(&c, 0, 0x2000); (void)pcc_corre(&c, 1);
        int mal = memcmp(H, RAM + 0x3000, 16) || (uint32_t)a != c.r[0].d || (uint32_t)cc != c.r[1].d || (uint32_t)d != c.r[2].d || (uint32_t)b != c.r[3].d || pcc_eip(&c) != 0x2000 + o || c.fpu.hay != 0xFF || c.fpu.top; for (int k = 0; k < 8; k++) mal |= N[k] != c.fpu.r[k].m;
        if (mal && ++malos < 12) { printf("0F %02X %02X im %02X eip %X\n", op, m, im, pcc_eip(&c)); for (int k = 0; k < 8; k++) if (N[k] != c.fpu.r[k].m) printf("  mm%d era %016lX aqui %016lX yo %016lX (memoria %016lX)\n", k, M[k], N[k], c.fpu.r[k].m, Q[0]); }
    }
    printf("pc_prueba_mmx: %ld instrucciones, %ld distintas\n", n, malos); return malos != 0;
}
