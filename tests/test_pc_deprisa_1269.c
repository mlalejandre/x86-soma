/* SOMA_1269_MAS_DEPRISA: el bucle rapido del procesador (pc_cpu_rap.inc) hace exactamente lo mismo que el de siempre. Se compila pc_cpu.c otra vez sin el, y los dos corren lo mismo:
 * codigo al azar, cargado de instrucciones de las que van deprisa, en modo real, protegido de 16 y de 32 bits, con y sin paginas, con segmentos cortos y en el borde de las paginas. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_cpu.h"
#ifndef PCC_SIN_PRISA
#define PCC_SIN_PRISA
#endif
#define pcc_reinicia g_reinicia
#define pcc_corre g_corre
#define pcc_tlb_vacia g_tlb_vacia
#define pcc_eip g_eip
#define pcc_salta_a g_salta_a
#define pcc_flags g_flags
#define pcc_flags_pon g_flags_pon
#define pcc_l8 g_l8
#define pcc_l16 g_l16
#define pcc_e8 g_e8
#define pcc_e16 g_e16
#define pcc_vedado g_vedado
void g_reinicia(struct pcc *c, int nivel); int g_corre(struct pcc *c, int n); void g_tlb_vacia(struct pcc *c); uint32_t g_eip(const struct pcc *c); void g_salta_a(struct pcc *c, uint16_t cs, uint32_t eip); uint32_t g_flags(const struct pcc *c); void g_flags_pon(struct pcc *c, uint32_t f);
uint8_t g_l8(struct pcc *c, uint32_t lin); uint16_t g_l16(struct pcc *c, uint32_t lin); void g_e8(struct pcc *c, uint32_t lin, uint8_t v); void g_e16(struct pcc *c, uint32_t lin, uint16_t v); int g_vedado(struct pcc *c, uint32_t p);
#include "pc_cpu.c"
#undef PCC_SIN_PRISA
#undef pcc_vedado
#undef pcc_reinicia
#undef pcc_corre
#undef pcc_eip
#undef pcc_flags
#undef pcc_flags_pon
#undef pcc_salta_a
void pcc_reinicia(struct pcc *c, int nivel); int pcc_corre(struct pcc *c, int n); uint32_t pcc_eip(const struct pcc *c); uint32_t pcc_flags(const struct pcc *c); void pcc_flags_pon(struct pcc *c, uint32_t f); void pcc_salta_a(struct pcc *c, uint16_t cs, uint32_t eip);
#define MEM (256u * 1024)
static uint8_t MA[MEM], MB[MEM], MI[MEM]; static struct pcc A, B; static uint32_t x = 2463534242u; static uint64_t veces[2];
static uint32_t az(void) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
static uint8_t *pag(void *q, uint32_t f, int e) { (void)e; return f + 4096 <= MEM ? (uint8_t *)q + f : 0; }
static uint8_t le(void *q, uint32_t f) { (void)q; return (uint8_t)(f * 7); }
static void es(void *q, uint32_t f, uint8_t v) { (void)q; (void)f; (void)v; }
static uint32_t en_p(void *q, uint16_t p, int n) { (void)q; return p * 0x01010101u >> (32 - 8 * n); }
static void sa_p(void *q, uint16_t p, uint32_t v, int n) { (void)q; (void)p; (void)v; (void)n; }
static int ac(void *q) { (void)q; return 0x20; }
static void w32(uint32_t a, uint32_t v) { memcpy(MI + a, &v, 4); }
static void desc(uint32_t i, uint32_t base, uint32_t lim, uint32_t attr) { w32(0x800 + i * 8, (lim & 0xFFFF) | base << 16); w32(0x804 + i * 8, (base >> 16 & 255) | attr << 8 | (lim & 0xF0000) | (base & 0xFF000000u)); }
static const uint8_t F[] = { 0x01, 0x03, 0x29, 0x2B, 0x31, 0x33, 0x39, 0x3B, 0x85, 0x89, 0x8B, 0x88, 0x8A, 0x8D, 0x83, 0x81, 0x80, 0xC1, 0xD1, 0x50, 0x58, 0x74, 0x75, 0x7C, 0xEB, 0xE8, 0xC3, 0x0F, 0xB8, 0xC7, 0xC6, 0x40, 0x48, 0xF7, 0xFF, 0x66, 0x26, 0x64, 0x67, 0xA1, 0xA3, 0x68, 0x6A, 0xC9, 0xD3, 0xF6, 0xFE, 0x99, 0xE9, 0xC2 };
static void monta(struct pcc *c, uint8_t *m, int g, int modo, const uint32_t *r)
{
    static const int NIV[] = { PCN_286, PCN_386, PCN_486, PCN_586M }; memset(c, 0, sizeof *c); c->ctx = m; c->pagina = pag; c->lee = le; c->esc = es; c->ent = en_p; c->sal = sa_p; c->acepta = ac;
    int niv = NIV[modo ? 1 + r[15] % 3 : r[15] % 4]; (g ? g_reinicia : pcc_reinicia)(c, niv); if (g) g_flags_pon(c, (r[14] & 0xCD5) | 2); else pcc_flags_pon(c, (r[14] & 0xCD5) | 2);
    for (int i = 0; i < 8; i++) c->r[i].d = r[i];
    c->idt.base = 0; c->idt.lim = 0x3FF; uint32_t ip = r[8];
    if (!modo) { (g ? g_salta_a : pcc_salta_a)(c, 0x1000, ip & 0xFFFF); static const uint16_t S[6] = { 0x2000, 0x1000, 0x3000, 0x2800, 0x2000, 0x1800 }; for (int i = 0; i < 6; i++) if (i != PC_CS) carga_real(c, i, S[i]); return; }
    c->gdt.base = 0x800; c->gdt.lim = 0x7F; c->idt.base = 0x900; c->idt.lim = 0xFF; if (c->nivel < PCN_386) return;
    uint32_t cr = c->cr0 | 1; if (modo & 4) { c->cr3 = 0x1000; cr |= 0x80000000u; } c->cr0 = cr; c->ext = 0;
    static const uint16_t S[6] = { 0x18, 0, 0x20, 0x18, 0x28, 0x30 }; for (int i = 0; i < 6; i++) if (i != PC_CS) carga_seg(c, i, S[i]);
    pon_seg(c, PC_CS, d_seg(c, modo & 1 ? 0x08 : 0x10, d_lee(c, modo & 1 ? 0x08 : 0x10, PCX_GP))); sin_codigo(c, ip & 0xFFFF);
}
static int igual(int k, int n)
{
    int mal = 0; for (int i = 0; i < 8; i++) mal |= A.r[i].d != B.r[i].d; for (int i = 0; i < 6; i++) mal |= A.s[i].sel != B.s[i].sel || A.s[i].base != B.s[i].base || A.s[i].attr != B.s[i].attr;
    mal |= pcc_eip(&A) != g_eip(&B) || pcc_flags(&A) != g_flags(&B) || A.parado != B.parado || A.muerto != B.muerto || A.sombra != B.sombra || A.cr2 != B.cr2 || A.hechas != B.hechas || memcmp(MA, MB, MEM) != 0; if (!mal) return 1;
    printf("test_pc_deprisa_1269: FALLO caso %d, a las %d instrucciones: EIP %X y %X, banderas %X y %X, hechas %u y %u\n", k, n, pcc_eip(&A), g_eip(&B), pcc_flags(&A), g_flags(&B), (unsigned)A.hechas, (unsigned)B.hechas);
    for (int i = 0; i < 8; i++) if (A.r[i].d != B.r[i].d) printf("  r%d %08X %08X\n", i, A.r[i].d, B.r[i].d);
    printf("  codigo:"); uint32_t e = B.eip0 + B.s[PC_CS].base; for (int i = 0; i < 12 && e + 12 < MEM; i++) printf(" %02X", MI[e + (uint32_t)i]); printf("\n"); return 0;
}
int main(int ac_, char **av)
{
    int vueltas = ac_ > 1 ? atoi(av[1]) : 60000, desde = ac_ > 2 ? atoi(av[2]) : 0;
    for (int k = 0; k < vueltas; k++) {
        x = 2463534242u ^ (uint32_t)k * 2654435761u; if (!x) x = 1; for (int i = 0; i < 8; i++) az();
        int modo = k & 7; if (!(modo & 3) && modo) modo = 0;                /* 0 real; bit 0: 32 bits; bit 1: protegido de 16; bit 2: con paginas */
        for (uint32_t i = 0; i < MEM; i += 4) { uint32_t v = az(); memcpy(MI + i, &v, 4); }
        for (uint32_t i = 0; i < 0x4000; i++) if (az() % 5 < 3) MI[0x10000 + i] = F[az() % sizeof F];
        for (uint32_t i = 0; i < 256; i++) w32(i * 4, 0x00700000u);         /* interrupciones: a 0070:0000, un HLT */
        MI[0x700] = 0xF4;
        if (modo) {
            memset(MI + 0x800, 0, 0x200); uint32_t cor = az() & 1 ? 0xFFFFF : 0x3FFF;
            desc(1, 0x10000, 0xFFFF, 0x409B); desc(2, 0x10000, 0xFFFF, 0x9B); desc(3, 0x20000, cor, modo & 1 ? 0x4093 : 0x93); desc(4, 0x28000, 0xFFFF, modo & 1 ? 0x4093 : 0x93); desc(5, 0x30000, az() & 0xFFFF, 0x4091); desc(6, 0x18000, 0x7FFF, 0x4097); desc(7, 0, 0xFFFF, 0x409B);
            for (uint32_t i = 0; i < 32; i++) { w32(0x900 + i * 8, 0x00380000u | 0x700); w32(0x904 + i * 8, 0x8E00); }
            for (uint32_t i = 0; i < 64; i++) w32(0x2000 + i * 4, (i ^ (i >= 40 ? 1 : 0)) << 12 | (az() % 9 ? 7 : i >= 32 ? az() & 6 : 7));
            w32(0x1000, 0x2007);
        }
        uint32_t r[16]; for (int i = 0; i < 16; i++) r[i] = az(); for (int i = 0; i < 8; i++) if (az() & 3) r[i] &= 0x7FFF; r[PC_SP] = 0x4000 + (r[PC_SP] & 0x3FFE); r[8] = az() % 3 ? az() & 0x3FFF : (az() & 0x3000) + 0xFF0 + (az() & 15);
        if (k < desde) continue;
        memcpy(MA, MI, MEM); memcpy(MB, MI, MEM); monta(&A, MA, 0, modo, r); monta(&B, MB, 1, modo, r);
        int n = 0; for (int t = 0; t < 12; t++) { int q = 1 + (int)(az() % 9); if (az() % 40 == 0) A.intr = B.intr = 1; int a = pcc_corre(&A, q), b = g_corre(&B, q); n += a; veces[modo != 0] += (uint64_t)a; if (a != b || !igual(k, n)) { if (a != b) printf("test_pc_deprisa_1269: FALLO caso %d: %d y %d instrucciones\n", k, a, b); return 1; } if (A.parado || A.muerto) break; }
    }
    printf("test_pc_deprisa_1269: OK (%llu instrucciones en modo real y %llu en protegido, iguales por los dos caminos)\n", (unsigned long long)veces[0], (unsigned long long)veces[1]); return 0;
}
