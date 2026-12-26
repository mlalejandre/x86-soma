/* SOMA_1212_PC_X87: las instrucciones D8-DF de SOMA PC contra las de este equipo (solo x86-64): se pone el mismo estado al azar (registros, vacios, control),
 * se hace la misma instruccion en los dos y se compara todo el estado y la memoria. En las trascendentes vale una unidad del ultimo bit.
 *   gcc -O2 -fwrapv tools/pc_prueba_x87i.c src/apps/pc_cpu.c src/apps/pc_fpu.c -o /tmp/x87i && /tmp/x87i [millones] */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "../src/apps/pc_cpu.h"
static uint64_t R = 88172645463325252ull; static uint64_t rn(void) { R ^= R << 13; R ^= R >> 7; R ^= R << 17; return R; }
static uint8_t RAM[0x20000];
static uint8_t *pag(void *x, uint32_t f, int e) { (void)x; (void)e; return RAM + (f & 0x1F000); }
static uint32_t ent(void *x, uint16_t p, int n) { (void)x; (void)p; (void)n; return 0; }
static void sal(void *x, uint16_t p, uint32_t v, int n) { (void)x; (void)p; (void)v; (void)n; }
static uint32_t mle(void *x, uint32_t f, int n) { (void)x; (void)f; (void)n; return 0; }
static void mes(void *x, uint32_t f, uint32_t v, int n) { (void)x; (void)f; (void)v; (void)n; }
static int ace(void *x) { (void)x; return -1; }
static int ser(void *x, int n) { (void)x; (void)n; return 0; }
static struct f80 azar(void)
{
    static const struct f80 E[] = { { 0, 0 }, { 0, 0x8000 }, { 1ull << 63, 0x7FFF }, { 1ull << 63, 0xFFFF }, { 3ull << 62, 0xFFFF }, { 1ull << 63, 16383 }, { 1ull << 63, 16383 | 0x8000 }, { 1ull << 63, 16384 }, { 1ull << 63, 16382 }, { ~0ull, 0x7FFE }, { 1, 0 }, { 1ull << 63, 1 }, { ~0ull >> 1, 0 }, { 0xA000000000000001ull, 0x7FFF }, { 1ull << 63, 0 }, { 5, 100 } };
    struct f80 a; uint64_t k = rn(); if (k % 9 == 0) return E[(k >> 8) % 16];
    a.m = rn() | 1ull << 63; if (k % 7 == 1) a.m = (a.m & ~0ull << (k >> 8 & 63)) | 1ull << 63;
    int e = k % 5 == 0 ? (int)(rn() % 32767) : k % 5 == 1 ? 16383 + (int)(rn() % 21) - 10 : k % 5 == 2 ? 16383 + (int)(rn() % 141) - 70 : 16383 + (int)(rn() % 5) - 2;
    a.se = (uint16_t)((rn() & 1) << 15 | (uint32_t)e); return a;
}
struct est { uint32_t e[7]; uint8_t r[80]; } __attribute__((packed));
static long casos, malos; static int dichos[256];
int main(int argc, char **av)
{
    long n = (argc > 1 ? atol(av[1]) : 4) * 1000000; static struct pcc c; struct est A, B;
    uint8_t *j = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    c.pagina = pag; c.lee = mle; c.esc = mes; c.ent = ent; c.sal = sal; c.acepta = ace; c.servicio = ser; pcc_reinicia(&c, PCN_386); c.a20 = 0xFFFFFFFFu;
    for (long i = 0; i < n; i++) {
        uint32_t op = 0xD8 + rn() % 8, m = rn() & 255, g = m >> 3 & 7; int mem = m < 0xC0;
        if (mem) { m = 0x05 | g << 3; if ((op == 0xDD || op == 0xDB || op == 0xDF) && g == 1) continue; if (op == 0xD9 && (g == 1 || g == 4)) continue; if (op == 0xDB && (g == 4 || g == 6)) continue; if (op == 0xDD && (g == 4 || g == 5)) continue; }
        else { if (op == 0xDA && m != 0xE9) continue; if (op == 0xDB && m != 0xE2 && m != 0xE3) continue; if (op == 0xDF && m > 0xE0) continue; if (op == 0xDD && m >= 0xF0) continue; if (op == 0xDE && g == 3 && m != 0xD9) continue;
            if (op == 0xD9 && ((m > 0xD0 && m < 0xD8) || m == 0xE2 || m == 0xE3 || m == 0xE6 || m == 0xE7 || m == 0xEF)) continue; }
        int trasc = op == 0xD9 && (m == 0xF0 || m == 0xF1 || m == 0xF2 || m == 0xF3 || m == 0xF9 || m == 0xFB || m == 0xFE || m == 0xFF);
        /* el estado */
        uint16_t cw = (uint16_t)((rn() % 4 ? 0x3F : rn() & 0x3F) | (rn() % 3 ? 0x300 : (rn() & 1) << 9) | (rn() & 3) << 10 | 0x40); if (trasc) cw |= 0x33F;
        uint32_t top = rn() & 7, tag = 0; for (int k = 0; k < 8; k++) { int v = k < 2 ? rn() % 12 == 0 : k == 7 ? rn() % 12 != 0 : rn() % 3 == 0; if (v) tag |= 3u << (2 * ((top + (uint32_t)k) & 7)); }
        uint16_t sw = (uint16_t)((rn() & 0x477F & (rn() & 1 ? 0xFFFF : 0x4700) & ~(~cw & 0x3F)) | top << 11);
        memset(&A, 0, sizeof A); A.e[0] = cw; A.e[1] = sw; A.e[2] = tag; for (int k = 0; k < 8; k++) { struct f80 v = azar();
            if (trasc && k == 0) { if (m == 0xF0 && (v.se & 0x7FFF) > 16383) v.se = (uint16_t)((v.se & 0x8000) | 16382); if (m == 0xF9 && (v.se & 0x7FFF) > 16381) v.se = (uint16_t)((v.se & 0x8000) | 16381); if ((m == 0xF2 || m >= 0xFB) && (v.se & 0x7FFF) > 16400 && (v.se & 0x7FFF) < 16383 + 62) v.se = 16390; if (m == 0xF2 || m == 0xFB) if (!(v.se & 0x7FFF) || (v.se & 0x7FFF) >= 16383 + 63) v.se = 16383, v.m |= 1ull << 63; }
            if (trasc && k == 0 && m == 0xF9 && (v.se & 0x7FFF) == 16381 && v.m > 0x9000000000000000ull) v.m = 1ull << 63;
            memcpy(A.r + 10 * k, &v.m, 8); memcpy(A.r + 10 * k + 8, &v.se, 2); }
        uint8_t M0[128], M1[128]; for (int k = 0; k < 128; k++) M0[k] = (uint8_t)rn();
        { struct f80 v = azar(); if (rn() & 1) { memcpy(M0, &v.m, 8); memcpy(M0 + 8, &v.se, 2); } else { float f; double d; struct { uint64_t m; uint16_t s; } __attribute__((packed)) t = { v.m, v.se }; if (rn() & 1) { __asm__("fldt %1; fstps %0" : "=m"(f) : "m"(t) : "st"); memcpy(M0, &f, 4); } else { __asm__("fldt %1; fstpl %0" : "=m"(d) : "m"(t) : "st"); memcpy(M0, &d, 8); } } }
        if (op == 0xDF && g == 4 && mem) { for (int k = 0; k < 9; k++) M0[k] = (uint8_t)(rn() % 10 << 4 | rn() % 10); M0[9] &= 0x80; }
        if (op == 0xD9 && g == 5 && mem) { M0[1] &= 0x0F; M0[0] |= 0x40; uint16_t s = sw & 0x3F; M0[0] |= (uint8_t)s; }
        memcpy(M1, M0, 128);
        /* el de aqui */
        uint8_t *q = j; *q++ = (uint8_t)op; if (mem) { *q++ = (uint8_t)((m & 0x38) | 0x06); } else *q++ = (uint8_t)m; *q++ = 0xC3;     /* [rsi] */
        uint64_t ax = 0; void (*f)(void) = (void (*)(void))(uintptr_t)j;
        __asm__ volatile ("frstor %[A]; call *%[f]; fnsave %[B]; fninit" : [B] "=m"(B), "+a"(ax) : [A] "m"(A), [f] "r"(f), "S"(M0) : "memory", "cc");
        /* el nuestro: 16 bits, [0x3000] con prefijos: 67 da [disp32] */
        uint32_t o = 0; RAM[0x2000 + o++] = 0x66; RAM[0x2000 + o++] = 0x67; RAM[0x2000 + o++] = (uint8_t)op; RAM[0x2000 + o++] = (uint8_t)m; if (mem) { RAM[0x2000 + o++] = 0; RAM[0x2000 + o++] = 0x30; RAM[0x2000 + o++] = 0; RAM[0x2000 + o++] = 0; }
        memcpy(RAM + 0x3000, M1, 128); struct pcc_fpu *F = &c.fpu; memset(F, 0, sizeof *F); F->cw = cw; F->sw = sw & (uint16_t)~0x3800; F->top = (uint8_t)top; for (int k = 0; k < 8; k++) if ((tag >> (2 * k) & 3) != 3) F->hay |= (uint8_t)(1 << k);
        for (int k = 0; k < 8; k++) { memcpy(&F->r[(top + (uint32_t)k) & 7].m, A.r + 10 * k, 8); memcpy(&F->r[(top + (uint32_t)k) & 7].se, A.r + 10 * k + 8, 2); }
        c.r[PC_AX].d = 0; c.ferr = 0; c.pide_salir = 0; pcc_salta_a(&c, 0, 0x2000); (void)pcc_corre(&c, 1); casos++;
        /* comparar */
        char q1[400]; q1[0] = 0; int mal = 0; uint16_t sB = (uint16_t)B.e[1], sN = (uint16_t)((F->sw & ~0x3800) | F->top << 11); uint32_t mas = 0xFFFF;
        if (trasc) mas &= ~(uint32_t)(FX_C1 | 0x3A);
        if (op == 0xD9 && m == 0xF4 && (sB & FX_SF)) mas &= ~(uint32_t)FX_C1;     /* FXTRACT con la pila llena: los de ahora no tocan C1; el manual dice que 1 */
        if (pcc_eip(&c) != 0x2000 + o) { mal = 1; sprintf(q1 + strlen(q1), " eip %X", pcc_eip(&c)); }
        if ((sB & mas) != (sN & mas)) { mal = 1; sprintf(q1 + strlen(q1), " sw x87 %04X yo %04X", sB, sN); }
        if ((B.e[0] & 0xFFFF & ~0x40u) != (F->cw & ~0x40u)) { mal = 1; sprintf(q1 + strlen(q1), " cw %04X %04X", B.e[0] & 0xFFFF, F->cw); }
        if (!(mem && op == 0xDD && g == 6)) for (uint32_t k = 0; k < 8; k++) {
            uint32_t p = (F->top + k) & 7; struct f80 x; memcpy(&x.m, B.r + 10 * k, 8); memcpy(&x.se, B.r + 10 * k + 8, 2); int vb = (B.e[2] >> (2 * p) & 3) == 3, vn = !(F->hay >> p & 1);
            uint64_t d = x.m > F->r[p].m ? x.m - F->r[p].m : F->r[p].m - x.m; int ig = x.se == F->r[p].se && (d == 0 || (trasc && d <= 1)); if (trasc && abs(x.se - F->r[p].se) == 1 && (x.m == 1ull << 63 || F->r[p].m == 1ull << 63)) ig = 1;
            if (vb != vn || (!vb && !ig)) { mal = 1; sprintf(q1 + strlen(q1), " st%u x87 %d %04X:%016lX yo %d %04X:%016lX", k, vb, x.se, x.m, vn, F->r[p].se, F->r[p].m); break; } }
        if (op == 0xDF && m == 0xE0 && (uint16_t)ax != c.r[PC_AX].w) { mal = 1; strcat(q1, " ax"); }
        if (mem && ((op == 0xD9 && g == 6) || (op == 0xDD && g == 6))) { for (int k = 0; k < 3; k++) if (memcmp(M0 + 4 * k, RAM + 0x3000 + 4 * k, 2)) { mal = 1; sprintf(q1 + strlen(q1), " ent%d %02X%02X %02X%02X", k, M0[4 * k + 1], M0[4 * k], RAM[0x3001 + 4 * k], RAM[0x3000 + 4 * k]); } if (g == 6 && op == 0xDD && memcmp(M0 + 28, RAM + 0x3000 + 28, 80)) { mal = 1; strcat(q1, " regs"); } }
        else if (mem && memcmp(M0, RAM + 0x3000, 128)) { mal = 1; strcat(q1, " mem"); for (int k = 9; k >= 0; k--) sprintf(q1 + strlen(q1), "%02X", M0[k]); strcat(q1, " "); for (int k = 9; k >= 0; k--) sprintf(q1 + strlen(q1), "%02X", RAM[0x3000 + k]); }
        if (mal) { malos++; int id = (int)((op & 7) << 5 | (mem ? g : 8 + (m & 63) / 3)) & 255; if (dichos[id]++ < 2) { struct f80 a, b; memcpy(&a.m, A.r, 8); memcpy(&a.se, A.r + 8, 2); memcpy(&b.m, A.r + 10, 8); memcpy(&b.se, A.r + 18, 2); printf("%02X %02X cw %04X sw %04X tag %04X st0 %04X:%016lX st1 %04X:%016lX ->%s\n", op, m, cw, sw, tag, a.se, a.m, b.se, b.m, q1); } }
    }
    printf("pc_prueba_x87i: %ld instrucciones, %ld distintas\n", casos, malos); return malos != 0;
}
