/* SOMA_1201_PC_CPU: compara el procesador de SOMA PC con las capturas de un 386EX de verdad (SingleStepTests/80386, formato MOO, de
 * Daniel Balsom, licencia MIT). Lo usa tools/pc_prueba_cpu.py, que baja las capturas; no va en make test (son 1,2 GB): alli va una
 * muestra (tests/pc_cpu_386_1201.dat), que escribe este mismo programa.
 *   pc_moo_1201 ARCHIVO(descomprimido) MASCARA_DE_BANDERAS [CUANTOS_FALLOS_ENSENA] [MUESTRA CUANTAS] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pc_cpu.h"
#define TOP (16u << 20)
static uint8_t *ram; static struct pcc C;
static uint8_t *pag(void *x, uint32_t f, int e) { (void)x; (void)e; return f < TOP ? ram + f : 0; }
static uint8_t le(void *x, uint32_t f) { (void)x; (void)f; return 0xFF; }
static void es(void *x, uint32_t f, uint8_t v) { (void)x; (void)f; (void)v; }
static uint32_t en(void *x, uint16_t p, int n) { (void)x; (void)p; return n == 1 ? 0xFF : n == 2 ? 0xFFFF : 0xFFFFFFFFu; }
static void sa(void *x, uint16_t p, uint32_t v, int n) { (void)x; (void)p; (void)v; (void)n; }
static int ac(void *x) { (void)x; return -1; }
static uint32_t u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static const char *const RN[20] = { "cr0", "cr3", "eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp", "cs", "ds", "es", "fs", "gs", "ss", "eip", "efl", "dr6", "dr7" };
static const int RM[8] = { PC_AX, PC_BX, PC_CX, PC_DX, PC_SI, PC_DI, PC_BP, PC_SP }, SM[6] = { PC_CS, PC_DS, PC_ES, PC_FS, PC_GS, PC_SS };
static void regs(const uint8_t *p, uint32_t *r) { uint32_t m = u32(p); p += 4; for (int i = 0; i < 20; i++) if (m >> i & 1) { r[i] = u32(p); p += 4; } }
static void p32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }

int main(int argc, char **av)
{
    if (argc < 3) return 2;
    uint32_t mask = (uint32_t)strtoul(av[2], 0, 16) & 0xFFFF; int ver = argc > 3 ? atoi(av[3]) : 1, quiere = argc > 5 ? atoi(av[5]) : 0;
    FILE *g = fopen(av[1], "rb"), *mu = quiere ? fopen(av[4], "ab") : 0; if (!g) return 2;
    fseek(g, 0, SEEK_END); long n = ftell(g); rewind(g);
    uint8_t *b = (uint8_t *)malloc((size_t)n); ram = (uint8_t *)calloc(1, TOP + 16);
    if (!b || !ram || fread(b, 1, (size_t)n, g) != (size_t)n) return 2;
    fclose(g);
    C.pagina = pag; C.lee = le; C.esc = es; C.ent = en; C.sal = sa; C.acepta = ac;
    int ok = 0, mal = 0, exc = 0, mn = 0, me = 0; uint32_t o = 8 + u32(b + 4);
    while (o + 8 <= (uint32_t)n) {
        uint32_t l = u32(b + o + 4); const uint8_t *p = b + o + 8, *f = p + l; int es_t = !memcmp(b + o, "TEST", 4);
        o += 8 + l; if (!es_t) continue;
        p += 4;
        uint32_t ri[20] = { 0 }, rf[20] = { 0 }, nmi = 0, nmf = 0, ex = ~0u, exa = 0, nby = 0; const uint8_t *mi = 0, *mf = 0; char nom[100] = ""; uint8_t by[20] = { 0 };
        while (p + 8 <= f) {
            uint32_t k = u32(p + 4); const uint8_t *q = p + 8;
            if (!memcmp(p, "NAME", 4)) { uint32_t z = u32(q); if (z > 99) z = 99; memcpy(nom, q + 4, z); nom[z] = 0; }
            if (!memcmp(p, "BYTS", 4)) { nby = u32(q); if (nby > 20) nby = 20; memcpy(by, q + 4, nby); }
            if (!memcmp(p, "EXCP", 4)) { ex = q[0]; exa = u32(q + 1); }
            if (!memcmp(p, "INIT", 4) || !memcmp(p, "FINA", 4)) {
                int fi = p[0] == 'F'; const uint8_t *s = q, *se = q + k; if (fi) memcpy(rf, ri, sizeof rf);
                while (s + 8 <= se) {
                    uint32_t j = u32(s + 4);
                    if (!memcmp(s, "RG32", 4)) regs(s + 8, fi ? rf : ri);
                    if (!memcmp(s, "RAM ", 4)) { if (fi) { mf = s + 12; nmf = u32(s + 8); } else { mi = s + 12; nmi = u32(s + 8); } }
                    s += 8 + j;
                }
            }
            p = q + k;
        }
        pcc_reinicia(&C, PCN_386);
        for (uint32_t i = 0; i < nmi; i++) ram[u32(mi + 5 * i) & (TOP - 1)] = mi[5 * i + 4];
        for (int i = 0; i < 8; i++) C.r[RM[i]].d = ri[2 + i];
        for (int i = 0; i < 6; i++) { C.s[SM[i]].sel = (uint16_t)ri[10 + i]; C.s[SM[i]].base = (ri[10 + i] & 0xFFFF) << 4; }
        C.cr0 = ri[0]; C.a20 = 0xFFFFFF; pcc_salta_a(&C, (uint16_t)ri[10], ri[16]); pcc_flags_pon(&C, ri[17]); pcc_tlb_vacia(&C);
        int v = 0;                                    /* una instruccion (los REP, hasta que acaben) */
        do pcc_corre(&C, 1); while (!C.parado && !C.muerto && !C.excep && pcc_eip(&C) == ri[16] && C.s[PC_CS].sel == (uint16_t)ri[10] && ++v < 70000);
        if (C.excep) pcc_corre(&C, 0);
        uint32_t r[20], e = 0, em = 0; memcpy(r, rf, sizeof r);
        for (int i = 0; i < 8; i++) r[2 + i] = C.r[RM[i]].d;
        for (int i = 0; i < 6; i++) r[10 + i] = C.s[SM[i]].sel;
        r[16] = pcc_eip(&C) + (C.parado ? 0 : 1); r[17] = pcc_flags(&C);
        if (by[0] == 0xF4) r[16] = rf[16];
        for (int i = 2; i < 18; i++) if ((r[i] ^ rf[i]) & (i == 17 ? mask : ~0u)) e |= 1u << i;
        for (uint32_t i = 0; i < nmf; i++) {
            uint32_t d = u32(mf + 5 * i); uint8_t mk = 0xFF;
            if (ex != ~0u && d == exa) mk = (uint8_t)mask;
            if (ex != ~0u && d == exa + 1) mk = (uint8_t)(mask >> 8);
            if ((mf[5 * i + 4] ^ ram[d & (TOP - 1)]) & mk) { e |= 1u << 30; em = d; }
        }
        if (ex != ~0u) exc++;
        if (e) {
            if (mal++ < ver) {
                printf("  %s [", nom); for (uint32_t i = 0; i < nby; i++) printf("%02x", by[i]); printf("] falta=%d", (int)ex);
                for (int i = 0; i < 18; i++) if (e >> i & 1) printf(" %s:%x/%x(%x)", RN[i], r[i], rf[i], ri[i]);
                if (e >> 30) printf(" mem %x", em);
                printf("\n");
            }
        } else {
            ok++;
            if (mu && by[0] != 0xF4 && nmi < 256 && nmf < 256 && (ex != ~0u ? me < 1 : mn < quiere)) {   /* a la muestra: algunas normales y una con falta */
                if (ex != ~0u) me++; else mn++;
                uint8_t h[2] = { (uint8_t)nmi, (uint8_t)nmf }; fwrite(h, 2, 1, mu); p32(mu, mask); p32(mu, ex != ~0u ? exa : ~0u); fwrite(ri + 2, 4, 16, mu);
                uint32_t bm = 0; for (int i = 2; i < 18; i++) if (rf[i] != ri[i]) bm |= 1u << (i - 2);
                p32(mu, bm); for (int i = 2; i < 18; i++) if (rf[i] != ri[i]) p32(mu, rf[i]);
                for (uint32_t i = 0; i < nmi; i++) p32(mu, (u32(mi + 5 * i) & 0xFFFFFF) | (uint32_t)mi[5 * i + 4] << 24);
                for (uint32_t i = 0; i < nmf; i++) p32(mu, (u32(mf + 5 * i) & 0xFFFFFF) | (uint32_t)mf[5 * i + 4] << 24);
            }
        }
        for (uint32_t i = 0; i < nmi; i++) ram[u32(mi + 5 * i) & (TOP - 1)] = 0;
        for (uint32_t i = 0; i < nmf; i++) ram[u32(mf + 5 * i) & (TOP - 1)] = 0;
    }
    if (mu) fclose(mu);
    printf("ok=%d mal=%d faltas=%d\n", ok, mal, exc);
    return mal != 0;
}
