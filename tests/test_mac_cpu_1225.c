/* SOMA_1225_MAC_030: el 68020/68030 de SOMA MAC (src/apps/mac_cpu.c): las instrucciones que coincidieron con qemu-m68k (tests/mac_cpu_1225.dat, hecho por
 * tools/mac_prueba_cpu.py) y, a mano, lo que QEMU no puede juzgar: las excepciones, los fallos de bus, la MMU del 68030, PACK, CMP2 y el decimal empaquetado. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mac_cpu.h"
#define TAM 0x800000u
static uint8_t *M; static struct mcpu C; static int fallos; static uint32_t g_roto = 0xF0000000u;
#define OK(x) do { if (!(x)) { printf("test_mac_cpu_1225: FALLO linea %d: %s (PC %08X)\n", __LINE__, #x, C.pc); if (++fallos > 20) exit(1); } } while (0)
static uint8_t *pag(void *x, uint32_t f, int q) { (void)x; (void)q; return f < TAM ? M + f : 0; }
static uint32_t io_v; static int io_n;
static int lee(void *x, uint32_t f, int n, uint32_t *v) { (void)x; if (f >> 28 == g_roto >> 28) return -1; *v = f == 0x50000000 ? 0x11223344u >> (32 - 8 * n) : 0; io_n = n; return 0; }
static int esc(void *x, uint32_t f, int n, uint32_t v) { (void)x; if (f >> 28 == g_roto >> 28) return -1; io_v = v; io_n = n; return 0; }
static void p32(uint32_t a, uint32_t v) { for (int i = 0; i < 4; i++) M[a + (uint32_t)i] = (uint8_t)(v >> (24 - 8 * i)); }
static void p16(uint32_t a, uint32_t v) { M[a] = (uint8_t)(v >> 8); M[a + 1] = (uint8_t)v; }
static uint32_t l32(uint32_t a) { return (uint32_t)M[a] << 24 | (uint32_t)M[a + 1] << 16 | (uint32_t)M[a + 2] << 8 | M[a + 3]; }
static uint32_t l16(uint32_t a) { return (uint32_t)M[a] << 8 | M[a + 1]; }
static int g_fin; static int gancho(void *x, uint16_t op) { (void)x; (void)op; g_fin = 1; C.queda = 0; return 1; }
#ifndef MODELO
#define MODELO 30
#endif
static void nueva(void) { memset(&C, 0, sizeof C); C.modelo = MODELO; C.con_fpu = 1; C.pagina = pag; C.lee = lee; C.esc = esc; C.gancho = gancho; }
static uint32_t hash_mem(void) { uint32_t h = 0; for (uint32_t i = 0; i < 4096; i += 4) h = (h << 5 | h >> 27) + l32(0x300000 + i); return h; }
struct caso { uint32_t r[16], ccr, fpcr, fp[24], sem; uint16_t cod[20]; int n; };
struct sal { uint32_t v[43]; };
static int corre(const struct caso *k, struct sal *s)
{
    uint32_t z = k->sem; for (uint32_t i = 0; i < 4096; i += 4) { z = z * 1664525u + 1013904223u; p32(0x300000 + i, z ^ z >> 13); }
    for (uint32_t i = 0; i < 64; i++) p32(0x300000 + 3840 + i * 4, 0x300000 + 512 + i * 32);
    for (int i = 0; i < 20; i++) p16(0x308000 + (uint32_t)i * 2, i < k->n ? k->cod[i] : 0x4E71);
    p16(0x308028, 0x4AFB);
    for (uint32_t i = 0; i < 256; i++) { p32(i * 4, 0x4000 + i * 4); p16(0x4000 + i * 4, 0x4AFB); }
    p32(0, 0x8000); p32(4, 0x308000); mcpu_reinicia(&C); C.usp = k->r[15]; for (int i = 0; i < 15; i++) C.r[i] = k->r[i];
    for (int i = 0; i < 8; i++) { C.fp[i].se = (uint16_t)(k->fp[i * 3] >> 16); C.fp[i].m = (uint64_t)k->fp[i * 3 + 1] << 32 | k->fp[i * 3 + 2]; } C.fpcr = k->fpcr; mcpu_pon_sr(&C, k->ccr);
    g_fin = 0; for (int i = 0; i < 64 && !g_fin; i++) mcpu_corre(&C, 1);
    if (!g_fin || C.pc != 0x30802C) { fprintf(stderr, "excepcion %d\n", ((int)C.pc - 0x4002) / 4); return -1; }
    for (int i = 0; i < 16; i++) s->v[i] = C.r[i];
    s->v[16] = mcpu_sr(&C) & 31; s->v[17] = C.fpsr; for (int i = 0; i < 8; i++) { s->v[18 + i * 3] = (uint32_t)C.fp[i].se << 16; s->v[19 + i * 3] = (uint32_t)(C.fp[i].m >> 32); s->v[20 + i * 3] = (uint32_t)C.fp[i].m; } s->v[42] = hash_mem(); return 0;
}
static uint32_t b32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
#ifdef CORREDOR      /* para tools/mac_prueba_cpu.py: casos por la entrada, resultados por la salida */
int main(void)
{
    M = calloc(1, TAM); nueva(); uint8_t b[212], o[172]; struct caso k; struct sal s; while (fread(b, 1, 212, stdin) == 212) { for (int i = 0; i < 16; i++) k.r[i] = b32(b + i * 4); k.ccr = b32(b + 64); k.fpcr = b32(b + 68); for (int i = 0; i < 24; i++) k.fp[i] = b32(b + 72 + i * 4); for (int i = 0; i < 20; i++) k.cod[i] = (uint16_t)(b[168 + i * 2] << 8 | b[169 + i * 2]); k.n = 20; k.sem = b32(b + 208);
        if (corre(&k, &s)) return 1; for (int i = 0; i < 43; i++) for (int j = 0; j < 4; j++) o[i * 4 + j] = (uint8_t)(s.v[i] >> (24 - 8 * j)); fwrite(o, 1, 172, stdout); }
    return 0;
}
#else
static uint32_t az; static uint32_t azar(void) { az = az * 1664525u + 1013904223u; return az ^ az >> 15; }
static void estado(struct caso *k, uint32_t sem, int bcd)       /* el mismo que en tools/mac_prueba_cpu.py */
{
    static const uint32_t E[11] = { 0, 1, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF }; az = sem;
    for (int i = 0; i < 6; i++) { uint32_t v = azar(), t = azar() >> 29; k->r[i] = bcd ? v % 10 | (v >> 8) % 10 << 4 : t < 3 ? v : t < 5 ? E[v % 11] : t == 5 ? v & 0xFF : t == 6 ? v | 0xFFFFFF00u : v & 0xFFFF; }
    for (int i = 6; i < 8; i++) k->r[i] = azar() % 201 - 100;
    for (int i = 8; i < 16; i++) k->r[i] = 0x300000 + 1500 + azar() % 900;
    k->ccr = azar() & 31; k->fpcr = azar() % 3 << 6; k->fpcr |= (azar() & 3) << 4;
    for (int i = 0; i < 8; i++) { uint32_t e = 16383 + azar() % 41 - 20; e |= (azar() & 1) << 15; uint32_t h = azar() | 0x80000000u, l = azar(), t = azar() & 15; if (t < 4) { h &= 0xFFF00000u; l = 0; } else if (t == 4) { h = l = 0; e &= 0x8000; } k->fp[i * 3] = e << 16; k->fp[i * 3 + 1] = h; k->fp[i * 3 + 2] = l; }
    k->sem = azar();
}
/* un programa a mano: codigo en 1000h, en supervisor; acaba en 4AFB */
static void prog(const uint16_t *p, int n) { memset(M, 0, 0x100000); for (uint32_t i = 0; i < 64; i++) { p32(i * 4, 0x2000 + i * 16); p16(0x2000 + i * 16, 0x7E00 | i); p16(0x2002 + i * 16, 0x4AFB); } p32(0, 0x8000); p32(4, 0x1000); for (int i = 0; i < n; i++) p16(0x1000 + (uint32_t)i * 2, p[i]); nueva(); mcpu_reinicia(&C); }
static void anda(void) { g_fin = 0; for (int i = 0; i < 3000 && !g_fin && !C.doble_fallo; i++) mcpu_corre(&C, 1); OK(g_fin); }
#define P(...) do { static const uint16_t p_[] = { __VA_ARGS__ }; prog(p_, (int)(sizeof p_ / 2)); } while (0)
#if MODELO == 30
static void excepciones(void)
{
    P(0x4E45, 0x4AFB); anda(); OK(C.r[7] == 37 && C.r[15] == 0x8000 - 8 && l32(C.r[15] + 2) == 0x1002 && l16(C.r[15] + 6) == 37 * 4);      /* TRAP #5 */
    P(0x4AFC, 0x4AFB); anda(); OK(C.r[7] == 4 && l32(C.r[15] + 2) == 0x1000);
    P(0xA123, 0x4AFB); anda(); OK(C.r[7] == 10 && l32(C.r[15] + 2) == 0x1000 && l16(C.r[15] + 6) == 0x28);
    P(0x7000, 0x80C0, 0x4AFB); anda(); OK(C.r[7] == 5 && l16(C.r[15] + 6) == 0x2014 && l32(C.r[15] + 2) == 0x1004 && l32(C.r[15] + 8) == 0x1002);      /* DIVU #0: formato 2 */
    P(0x46FC, 0x0000, 0x4E72, 0x2700); anda(); OK(C.r[7] == 8 && !(l16(C.r[15]) & 0x2000));      /* STOP en modo usuario */
    P(0x46FC, 0xA700, 0x4E71, 0x4AFB); anda(); OK(C.r[7] == 9 && l32(C.r[15] + 2) == 0x1006 && l32(C.r[15] + 8) == 0x1004);      /* traza */
    /* interrupcion con la pila maestra: marco normal en MSP y el de usar y tirar en ISP, y la vuelta */
    P(0x46FC, 0x3000, 0x4E71, 0x4E71, 0x7203, 0x4AFB); C.msp = 0x7000; C.isp = 0x8000; p16(0x2000 + 25 * 16 + 2, 0x4E73); mcpu_corre(&C, 1); OK(C.r[15] == 0x7000); C.ipl = 1; mcpu_corre(&C, 1); C.ipl = 0; OK(C.r[7] == 25 && !C.m && C.r[15] == 0x8000 - 8 && l16(0x8000 - 2) == 0x1064 && l16(0x7000 - 2) == 0x0064); anda(); OK(C.r[1] == 3 && C.m && C.r[15] == 0x7000 && C.isp == 0x8000);
    /* fallo de bus: MOVE.L (A0)+,(A1)+ con el destino roto; el que atiende lo arregla y la instruccion se repite entera */
    P(0x207C, 0x0000, 0x3000, 0x227C, 0xF000, 0x0010, 0x22D8, 0x7403, 0x4AFB); p32(0x3000, 0xCAFEBABE); p16(0x2022, 0x4E73); for (int i = 0; i < 2; i++) mcpu_corre(&C, 1); mcpu_corre(&C, 1); OK(C.r[15] == 0x8000 - 92 && l16(C.r[15] + 6) == 0xB008 && l32(C.r[15] + 2) == 0x100C && l32(C.r[15] + 16) == 0xF0000010 && l32(C.r[15] + 24) == 0xCAFEBABE && !(l16(C.r[15] + 10) & 0x40) && C.r[8] == 0x3000);
    C.r[9] = 0x3100; anda(); OK(l32(0x3100) == 0xCAFEBABE && C.r[9] == 0x3104 && C.r[8] == 0x3004 && C.r[2] == 3 && C.r[15] == 0x8000);
    P(0x4EF9, 0x0000, 0x3001); anda(); OK(C.r[7] == 3);          /* salto a una direccion impar */
    P(0x4EF9, 0xF000, 0x3000); anda(); OK(C.r[7] == 2 && l16(C.r[15] + 6) == 0xB008 && l32(C.r[15] + 2) == 0xF0003000);
    P(0x4E73); C.r[15] = 0x7FF8; p16(0x7FFE, 0x5000); anda(); OK(C.r[7] == 14);      /* formato de pila que no existe */
    P(0x4E7A, 0x0801, 0x203C, 0x0000, 0x4000, 0x4E7B, 0x0801, 0x4E41); p32(0x4000 + 33 * 4, 0x2000 + 16); anda(); OK(C.r[7] == 1 && C.vbr == 0x4000);
    P(0x2039, 0x5000, 0x0000, 0x13FC, 0x0077, 0x5000, 0x0003, 0x4AFB); anda(); OK(C.r[0] == 0x11223344 && io_n == 1 && io_v == 0x77);      /* los aparatos */
    P(0xF23C, 0x4000, 0x0000, 0x0005, 0x4AFB); C.con_fpu = 0; anda(); OK(C.r[7] == 11);      /* sin coprocesador */
    P(0x50FA, 0x1234, 0x7001, 0x4AFB); anda(); OK(C.r[7] == 7 && l32(C.r[15] + 2) == 0x1004);      /* TRAPT.W */
}
static void sueltas(void)
{
    P(0x303C, 0x3439, 0x8340, 0x0000, 0x343C, 0x0049, 0x8782, 0x3030, 0x4AFB); anda(); OK((C.r[1] & 0xFF) == 0x49 && (C.r[3] & 0xFFFF) == 0x3439);      /* PACK y UNPK */
    P(0x7005, 0x02F9, 0x0000, 0x0000, 0x3000, 0x40C1, 0x7009, 0x02F9, 0x0000, 0x0000, 0x3000, 0x40C2, 0x7003, 0x02F9, 0x0000, 0x0000, 0x3000, 0x40C3, 0x4AFB); p16(0x3000, 3); p16(0x3002, 8); anda(); OK((C.r[1] & 5) == 0 && (C.r[2] & 5) == 1 && (C.r[3] & 5) == 4);      /* CMP2.W */
    /* -12345,678 a decimal con 6 cifras, y de vuelta */
    P(0xF23C, 0x5400, 0xC0C8, 0x1CD6, 0xC8B4, 0x3958, 0xF239, 0x6C06, 0x0000, 0x3000, 0xF239, 0x4C80, 0x0000, 0x3000, 0xF201, 0x6080, 0x4AFB); anda(); OK(l32(0x3000) == 0x80040001 && l32(0x3004) == 0x23457000 && !l32(0x3008)); OK(C.r[1] == (uint32_t)-12346);
    P(0xF200, 0x5C00, 0xF239, 0x6811, 0x0000, 0x3000, 0x4AFB); anda(); OK(1);
    P(0xF327, 0x4E71, 0xF35F, 0x4AFB); anda(); OK(C.r[15] == 0x8000);      /* FSAVE y FRESTORE */
}
static void mmu(void)
{
    /* dos niveles, paginas de 4 KB: TIA 10, TIB 10; descriptores cortos. 00400000h -> 00100000h, y la pagina siguiente, protegida; la otra, no esta */
    P(0xF039, 0x4C00, 0x0000, 0x5000, 0xF039, 0x4000, 0x0000, 0x5008, 0x2039, 0x0040, 0x0004, 0x23FC, 0x1234, 0x5678, 0x0040, 0x0008, 0x23FC, 0x0000, 0x0001, 0x0040, 0x1000, 0x4AFB);
    p32(0x5000, 0x80000002); p32(0x5004, 0x6000); p32(0x5008, 0x80C0AA00); p32(0x6000, 0x7000 | 2); p32(0x6004, 0x7400 | 2); for (uint32_t i = 0; i < 1024; i++) p32(0x10000 + i * 4, 0);
    p32(0x6000, 0x10000 | 2); p32(0x6004, 0x11000 | 2); for (uint32_t i = 0; i < 1024; i++) p32(0x10000 + i * 4, i << 12 | 1); p32(0x11000, 0x100000 | 1); p32(0x11004, 0x101000 | 5); p32(0x100004, 0xABCD0123);
    anda(); OK(C.r[0] == 0xABCD0123); OK(l32(0x100008) == 0x12345678); OK(C.r[7] == 2 && l32(C.r[15] + 16) == 0x401000 && l32(C.r[15] + 2) == 0x1020); OK(l32(0x11000) == (0x100000 | 0x19) && l32(0x11004) == (0x101000 | 0xD) && (l32(0x6004) & 8));
    /* PTEST: la protegida, la que no esta y la buena */
    static const uint16_t T[] = { 0xF039, 0x9E15, 0x0040, 0x1000, 0xF039, 0x6200, 0x0000, 0x5100, 0xF039, 0x9E15, 0x0040, 0x2000, 0xF039, 0x6200, 0x0000, 0x5102, 0xF039, 0x9F35, 0x0040, 0x0000, 0xF039, 0x6200, 0x0000, 0x5104, 0x4AFB }; for (uint32_t i = 0; i < sizeof T / 2; i++) p16(0x1800 + i * 2, T[i]);
    C.pc = 0x1800; anda(); OK(l16(0x5100) == 0x0802); OK(l16(0x5102) == 0x0402); OK(l16(0x5104) == 0x0202 && C.r[9] == 0x11000);
    /* 24 bits, como los Mac: IS 8, paginas de 32 KB, una sola tabla de 1 MB por entrada con descriptores de pagina anticipados */
    P(0xF039, 0x4C00, 0x0000, 0x5000, 0xF039, 0x4000, 0x0000, 0x5008, 0x2039, 0xAB10, 0x0004, 0x4AFB); p32(0x5000, 0x80000002); p32(0x5004, 0x6000); p32(0x5008, 0x80F84500); for (uint32_t i = 0; i < 16; i++) p32(0x6000 + i * 4, i << 20 | 1);
    p32(0x100004, 0x600DF00D); anda(); OK(C.r[0] == 0x600DF00D);
    P(0xF039, 0x4000, 0x0000, 0x5008, 0x4AFB); p32(0x5008, 0x80F84400); anda(); OK(C.r[7] == 56 && !(C.tc >> 31));      /* la suma no da 32 */
    /* registro transparente: con la MMU puesta, 50xxxxxxh va tal cual */
    P(0xF039, 0x0800, 0x0000, 0x500C, 0xF039, 0x4C00, 0x0000, 0x5000, 0xF039, 0x4000, 0x0000, 0x5008, 0x2039, 0x5000, 0x0000, 0x4AFB); p32(0x500C, 0x500F8143); p32(0x5000, 0x80000002); p32(0x5004, 0x6000); p32(0x5008, 0x80C0AA00); p32(0x6000, 0x10000 | 2); for (uint32_t i = 0; i < 1024; i++) p32(0x10000 + i * 4, i << 12 | 1); anda(); OK(C.r[0] == 0x11223344);
}
#define DAT "tests/mac_cpu_1225.dat"
#define NOMBRE "test_mac_cpu_1225"
#else
/* SOMA_1248_MAC_040: lo del 68040 que no pasa por qemu-m68k. Las tablas, en 5000h (raiz), 5200h (punteros) y 5400h (paginas) */
static void excepciones(void)
{
    P(0x4E45, 0x4AFB); anda(); OK(C.r[7] == 37 && l16(C.r[15] + 6) == 37 * 4);
    P(0x4EF9, 0x0000, 0x3001); anda(); OK(C.r[7] == 3 && l16(C.r[15] + 6) == 0x200C);      /* a una direccion impar: formato 2 */
    P(0xF000, 0x4AFB); anda(); OK(C.r[7] == 11);                 /* las de la MMU del 68030 ya no estan */
    P(0xF498, 0xF4D8, 0xF478, 0xF510, 0xF518, 0x7203, 0x4AFB); anda(); OK(C.r[1] == 3);      /* CINVA, CPUSHL, PFLUSHA */
    P(0x46FC, 0x0000, 0xF4D8, 0x4AFB); anda(); OK(C.r[7] == 8);
    P(0x4E7A, 0x0802, 0x4AFB); anda(); OK(C.r[7] == 4);          /* CAAR no existe */
    P(0x203C, 0xFFFF, 0xFFFF, 0x4E7B, 0x0002, 0x4E7A, 0x1002, 0x4E7B, 0x0806, 0x4E7A, 0x2806, 0x4AFB); anda(); OK(C.r[1] == 0x80008000u && C.r[2] == 0xFFFFFE00u);
    /* fallo de bus al escribir: el marco de 60 bytes, y al volver se repite la instruccion */
    P(0x207C, 0x0000, 0x3000, 0x227C, 0xF000, 0x0010, 0x22D8, 0x7403, 0x4AFB); p32(0x3000, 0xCAFEBABE); p16(0x2022, 0x4E73); for (int i = 0; i < 3; i++) mcpu_corre(&C, 1);
    OK(C.r[15] == 0x8000 - 60 && l16(C.r[15] + 6) == 0x7008 && l32(C.r[15] + 2) == 0x100C && l32(C.r[15] + 20) == 0xF0000010 && l16(C.r[15] + 12) == 0x0005 && !l16(C.r[15] + 14) && C.r[8] == 0x3000); C.r[9] = 0x3100; anda(); OK(l32(0x3100) == 0xCAFEBABE && C.r[9] == 0x3104 && C.r[2] == 3 && C.r[15] == 0x8000);
    P(0x4EF9, 0xF000, 0x3000); anda(); OK(C.r[7] == 2 && l16(C.r[15] + 6) == 0x7008 && l16(C.r[15] + 12) == 0x0146);
}
static void sueltas(void)
{
    /* el 68LC040: FADD.D 4(A0),FP0 no se hace; donde sigue, que dato queria y donde estaba. Y FMOVE.X -(A0): A0 queda como estaba */
    P(0x207C, 0x0000, 0x3000, 0xF228, 0x5422, 0x0004, 0x4AFB); C.con_fpu = 0; anda(); OK(C.r[7] == 11 && l16(C.r[15] + 6) == 0x402C && l32(C.r[15] + 2) == 0x100C && l32(C.r[15] + 8) == 0x3004 && l32(C.r[15] + 12) == 0x1006);
    P(0x207C, 0x0000, 0x3000, 0xF220, 0x4800, 0x4AFB); C.con_fpu = 0; anda(); OK(C.r[7] == 11 && l32(C.r[15] + 2) == 0x100A && l32(C.r[15] + 8) == 0x2FF4 && C.r[8] == 0x3000);
    P(0xF23C, 0x5400, 0, 0, 0, 0, 0x4AFB); C.con_fpu = 0; anda(); OK(l32(C.r[15] + 2) == 0x100C && l32(C.r[15] + 8) == 0x1004);
    /* FSAVE: nulo al encender, y de cuatro bytes, version 41h, tras usarla */
    P(0xF327, 0x2217, 0xF200, 0x0000, 0xF327, 0x2417, 0xF35F, 0xF35F, 0x4AFB); anda(); OK(!C.r[1] && C.r[2] == 0x41000000u && C.r[15] == 0x8000);
    P(0x7001, 0xF200, 0x4040, 0xF23C, 0x4060, 0x0000, 0x0003, 0xF239, 0x6800, 0x0000, 0x3000, 0x4AFB); anda(); OK(l32(0x3000) == 0x3FFD0000 && l32(0x3004) == 0xAAAAAB00 && !l32(0x3008));      /* FSDIV: 1/3 en simple */
}
static void mmu(void)
{
    static const uint16_t K[] = { 0x4E7B, 0x0806, 0x4E7B, 0x0807, 0x4E7B, 0x1003 }; uint16_t c[40]; int n = 0;
#define PON(...) do { static const uint16_t q_[] = { __VA_ARGS__ }; for (unsigned i_ = 0; i_ < sizeof q_ / 2; i_++) c[n++] = q_[i_]; } while (0)
    for (int i = 0; i < 6; i++) c[n++] = K[i];
    PON(0x2039, 0x0204, 0x0004, 0x23FC, 0x1234, 0x5678, 0x0204, 0x0008, 0x2039, 0x0204, 0x1000, 0xF548, 0x4E7A, 0x3805, 0x23FC, 0x0000, 0x0001, 0x0204, 0x1000, 0x4AFB);
    for (int g8 = 0; g8 < 2; g8++) {                             /* 02040000h a 100000h; con paginas de 4 KB, la siguiente va protegida */
        prog(c, n); C.r[0] = 0x5000; C.r[1] = g8 ? 0xC000 : 0x8000; C.r[8] = 0x02040000; C.dfc = 5; for (uint32_t i = 0; i < 64; i++) p32(0x5600 + i * 4, (g8 ? i << 13 : i << 12) | 1);
        p32(0x5000, 0x5200 | 2); p32(0x5004, 0x5A00 | 3); p32(0x5200, 0x5600 | 2); p32(0x5A00 + 4, 0x5400 | 2); p32(0x5400, 0x100000 | 1); p32(0x5404, 0x101000 | 5); p32(0x100004, 0xABCD0123); p32(0x101000, 0x55); C.itt[0] = C.dtt[0] = 0; anda();
        OK(l32(0x100008) == 0x12345678 && C.r[0] == 0x55); OK((l32(0x5000) & 15) == 0xA && (l32(0x5004) & 15) == 0xB && (l32(0x5A04) & 15) == 0xA);
        if (!g8) { OK(C.r[7] == 2 && l32(C.r[15] + 20) == 0x02041000 && l16(C.r[15] + 12) == 0x0405); OK(l32(0x5400) == (0x100000 | 0x19) && l32(0x5404) == (0x101000 | 0xD) && C.r[3] == (0x100000 | 0x19)); }
        else OK(C.r[7] != 2 && l32(0x101000) == 1 && l32(0x5400) == (0x100000 | 0x19));
    }
    /* transparentes: el de datos tapa las tablas; con su bit de proteccion, se lee y no se escribe */
    P(0x203C, 0x500F, 0xC044, 0x4E7B, 0x0006, 0x2239, 0x5000, 0x0000, 0x23C1, 0x5000, 0x0000, 0x4AFB); anda(); OK(C.r[1] == 0x11223344 && C.r[7] == 2 && l16(C.r[15] + 12) == 0x0405);
    P(0x43F9, 0x0000, 0x3005, 0x41F9, 0x0000, 0x3107, 0xF620, 0x9000, 0x4AFB); for (uint32_t i = 0; i < 16; i++) M[0x3100 + i] = (uint8_t)(i + 1); anda(); OK(!memcmp(M + 0x3000, M + 0x3100, 16) && C.r[8] == 0x3117 && C.r[9] == 0x3015);      /* MOVE16 no mira los cuatro bits de abajo */
}
#define DAT "tests/mac_cpu_1248.dat"
#define NOMBRE "test_mac_cpu_1248"
#endif
int main(void)
{
    M = calloc(1, TAM); nueva(); FILE *f = fopen(DAT, "rb"); if (!f) return 2; static uint8_t d[1 << 21]; size_t n = fread(d, 1, sizeof d, f), i = 0; int casos = 0; fclose(f);
    while (i + 6 < n) {
        struct caso k; struct sal s; memset(&k, 0, sizeof k); int c = d[i], con = c >> 7; k.n = c & 31; estado(&k, b32(d + i + 2), d[i + 1]); i += 6; for (int j = 0; j < k.n && j < 20; j++, i += 2) k.cod[j] = (uint16_t)(d[i] << 8 | d[i + 1]);
        uint32_t h = 2166136261u, q = b32(d + i); i += 4; if (corre(&k, &s)) { OK(!"excepcion"); continue; }
        s.v[17] &= 0x0FFF0000u; for (int j = 0; j < 43; j++) if (j < 17 || con || j == 42) h = (h ^ s.v[j]) * 16777619u;
        if (h != q) { printf(NOMBRE ": FALLO caso %d: %04X %04X %04X\n", casos, k.cod[0], k.cod[1], k.cod[2]); if (++fallos > 20) return 1; } casos++;
    }
    excepciones(); sueltas(); mmu(); free(M); if (fallos) return 1;
    printf(NOMBRE ": OK (%d instrucciones como en qemu-m68k; excepciones, fallos de bus y MMU)\n", casos); return 0;
}
#endif
