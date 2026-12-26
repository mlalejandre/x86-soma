/* SOMA_1213_PC_PENTIUM: las instrucciones del 486 y del Pentium en SOMA PC (CMPXCHG, XADD, BSWAP, CMPXCHG8B) contra las de este equipo (solo x86-64), con sus
 * banderas.   gcc -O2 -fwrapv tools/pc_prueba_486.c src/apps/pc_cpu.c src/apps/pc_fpu.c -o /tmp/p486 && /tmp/p486 */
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
int main(void)
{
    static struct pcc c; long malos = 0, n = 10000000; uint8_t *j = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    c.pagina = pag; c.lee = le; c.esc = es; c.ent = ent; c.sal = sal; c.acepta = ace; pcc_reinicia(&c, PCN_586);
    for (long i = 0; i < n; i++) {
        static const uint8_t OP[] = { 0xB0, 0xB1, 0xC0, 0xC1, 0xC7, 0xC8 }; uint32_t op = OP[rn() % 6], w = rn() & 1 && op != 0xC7 && op != 0xC8, m, mem = 0, r[4]; uint64_t q[2]; for (int k = 0; k < 4; k++) r[k] = (uint32_t)(rn() >> (rn() & 31)); q[0] = rn(); q[1] = 0;
        if (rn() & 1) r[0] = (uint32_t)q[0]; if (rn() & 1) r[2] = (uint32_t)(q[0] >> 32); if (rn() % 3 == 0) r[rn() & 3] = r[0];
        if (op == 0xC7) { m = 0x0E; mem = 1; } else if (op == 0xC8) { op += (uint32_t)(rn() & 3); m = 0; } else { m = (uint32_t)(rn() & 0xDB) | 0xC0; if (rn() & 1) { m = (m & 0x38) | 6; mem = 1; } }       /* con AX CX DX BX, y [esi] */
        int hay = op < 0xC8; uint8_t *p = j; if (w) *p++ = 0x66; *p++ = 0x0F; *p++ = (uint8_t)op; if (hay) *p++ = (uint8_t)m; *p++ = 0xC3;
        uint64_t a = r[0], cc = r[1], d = r[2], b = r[3], f = (rn() & 0x8D5) | 0x202, f0 = f; uint64_t H[2] = { q[0], 0 };
        __asm__ volatile ("push %[f]; popfq; call *%[j]; pushfq; pop %[f]" : "+a"(a), "+c"(cc), "+d"(d), "+b"(b), [f] "+r"(f) : [j] "r"(j), "S"(H) : "memory", "cc");
        uint32_t o = 0; if (!w) RAM[0x2000 + o++] = 0x66; RAM[0x2000 + o++] = 0x67; RAM[0x2000 + o++] = 0x0F; RAM[0x2000 + o++] = (uint8_t)op; if (hay) RAM[0x2000 + o++] = (uint8_t)m;
        memcpy(RAM + 0x3000, q, 16); c.r[PC_AX].d = r[0]; c.r[PC_CX].d = r[1]; c.r[PC_DX].d = r[2]; c.r[PC_BX].d = r[3]; c.r[PC_SI].d = 0x3000; pcc_flags_pon(&c, (uint32_t)f0); c.quedan = 0; pcc_salta_a(&c, 0, 0x2000); (void)pcc_corre(&c, 1);
        if ((uint32_t)a != c.r[PC_AX].d || (uint32_t)cc != c.r[PC_CX].d || (uint32_t)d != c.r[PC_DX].d || (uint32_t)b != c.r[PC_BX].d || memcmp(H, RAM + 0x3000, 16) || ((f ^ pcc_flags(&c)) & 0x8D5) || pcc_eip(&c) != 0x2000 + o)
            if (++malos < 12) printf("0F %02X %02X w%d mem%d: aqui %08X %08X %08X %08X fl %03X  yo %08X %08X %08X %08X fl %03X eip %X\n", op, m, w, mem, (uint32_t)a, (uint32_t)cc, (uint32_t)d, (uint32_t)b, (uint32_t)f & 0x8D5, c.r[0].d, c.r[1].d, c.r[2].d, c.r[3].d, pcc_flags(&c) & 0x8D5, pcc_eip(&c));
    }
    printf("pc_prueba_486: %ld instrucciones, %ld distintas\n", n, malos); return malos != 0;
}
