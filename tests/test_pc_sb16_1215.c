/* SOMA_1215_PC_SB16: la Sound Blaster Pro del 386 y la 16 del 486 y el Pentium: version, mezclador, estereo, 16 bits, seguido, y sus interrupciones. */
#include <stdio.h>
#include <string.h>
#include "../src/apps/pc_maq.h"
static struct pc_maq M; static uint8_t RAM[(16384 + 2048) * 1024]; static int mal; static int16_t G[2 * 100000]; static uint32_t g_n;
#define OK(c, ...) do { if (!(c)) { mal++; printf("  MAL (%d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int sec(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)x; (void)u; (void)l; (void)n; (void)b; (void)e; return -1; }
static void corre(uint32_t us) { while (us) { uint32_t k = us > 10000 ? 10000 : us; (void)pcm_corre(&M, k); us -= k; if (g_n + M.son.n < 100000) { memcpy(G + g_n * 2, M.son.buf, M.son.n * 4); g_n += M.son.n; } M.son.n = 0; } }
static void o(uint32_t p, uint8_t v) { (void)pcs_out(&M, p, v); }
static uint8_t in(uint32_t p) { return (uint8_t)pcs_in(&M, p); }
static void dsp(uint8_t v) { o(0x22C, v); }
static void mez(uint8_t r, uint8_t v) { o(0x224, r); o(0x225, v); }
static uint8_t lee(uint8_t r) { o(0x224, r); return in(0x225); }
static void dma8(uint32_t a, uint32_t n, int seguido) { o(0x0A, 5); o(0x0C, 0); o(0x0B, seguido ? 0x59 : 0x49); o(2, (uint8_t)a); o(2, (uint8_t)(a >> 8)); o(0x83, (uint8_t)(a >> 16)); o(3, (uint8_t)(n - 1)); o(3, (uint8_t)((n - 1) >> 8)); o(0x0A, 1); }
static void dma16(uint32_t a, uint32_t n, int seguido) { o(0xD4, 5); o(0xD8, 0); o(0xD6, seguido ? 0x59 : 0x49); o(0xC4, (uint8_t)(a >> 1)); o(0xC4, (uint8_t)(a >> 9)); o(0x8B, (uint8_t)(a >> 16)); o(0xC6, (uint8_t)(n - 1)); o(0xC6, (uint8_t)((n - 1) >> 8)); o(0xD4, 1); }
/* cuantas parejas (izquierda, derecha) de las n de T salen, en su orden */
static uint32_t salen(const int16_t *T, uint32_t n) { uint32_t k = 0; for (uint32_t i = 0; i < g_n && k < n; i++) if (G[i * 2] == T[k * 2] && G[i * 2 + 1] == T[k * 2 + 1]) k++; return k; }
static void enciende(int p)
{
    /* la IRQ: cuenta en 0700h (la 5) o 0701h (la 7) y no lee nada de la tarjeta */
    static const uint8_t c[] = { 0x50, 0x1E, 0x31, 0xC0, 0x8E, 0xD8, 0xFE, 0x06, 0x00, 0x07, 0xB0, 0x20, 0xE6, 0x20, 0x1F, 0x58, 0xCF };
    static struct pc_perfil q; memset(&M, 0, sizeof M); q = PC_PERFILES[p]; q.ipms = 5000; M.sectores = sec; pcm_enciende(&M, &q, RAM, sizeof RAM); corre(2500000);
    memcpy(RAM + 0x600, c, sizeof c); memcpy(RAM + 0x620, c, sizeof c); RAM[0x628] = 1; memset(RAM + 0x700, 0, 2);
    RAM[0x34] = 0; RAM[0x35] = 6; RAM[0x36] = RAM[0x37] = 0; RAM[0x3C] = 0x20; RAM[0x3D] = 6; RAM[0x3E] = RAM[0x3F] = 0; M.c.sal(&M, 0x21, 0x18, 1);
    RAM[0x500] = 0xFB; RAM[0x501] = 0xF4; RAM[0x502] = 0xEB; RAM[0x503] = 0xFC; M.c.parado = 0; pcc_salta_a(&M.c, 0, 0x500); g_n = 0;
}
/* el OPL3 se comparo, operador a operador y mezcla a mezcla, con un emulador de referencia (docs/PARCHE_1215_PC_SB16.md): aqui, el resumen de lo que saca */
static uint32_t firma(int s)
{
    static struct opl f; uint32_t R = (uint32_t)s * 2654435761u + 1, h = 2166136261u; int32_t v[2]; f.tres = 1; opl_reinicia(&f); opl_escribe(&f, 0x105, 1); opl_escribe(&f, 0x104, (uint8_t)(s * 21));
    for (int i = 0; i < 40000; i++) {
        if (i % 61 == 0) { R ^= R << 13; R ^= R >> 17; R ^= R << 5; uint16_t r = (uint16_t)(R >> 8 & 0x1FF); if ((r & 0xFF) > 5) opl_escribe(&f, r, (uint8_t)(R >> 20)); }
        opl_par(&f, v); h = (h ^ (uint32_t)v[0]) * 16777619u; h = (h ^ (uint32_t)v[1]) * 16777619u;
    }
    return h;
}
int main(void)
{
    static const uint32_t F[4] = { 0xEFED7D00, 0xD165C7AF, 0x66EEB391, 0x849255E0 }; for (int i = 0; i < 4; i++) { uint32_t h = firma(i + 1); OK(h == F[i], "OPL3 %d: 0x%08X", i, h); }
    static int16_t T[2048];
    /* ---- Pro */
    enciende(PCP_VGA); o(0x226, 1); o(0x226, 0); OK(in(0x22A) == 0xAA, "AAh"); dsp(0xE1); { int a = in(0x22A), b = in(0x22A); OK(a == 3 && b == 2, "version %d.%02d", a, b); }
    mez(0, 0); OK(lee(0x22) == 0xFF, "volumen de fabrica: %02X", lee(0x22)); mez(0x04, 0xB0); OK(lee(0x04) == 0xB1, "voz: %02X", lee(0x04)); OK(M.son.sb.gv[0] > M.son.sb.gv[1], "izquierda y derecha"); mez(0, 0);
    for (int i = 0; i < 512; i++) { RAM[0x30000 + i] = (uint8_t)(i * 5 + (i & 1 ? 9 : 60)); T[i] = (int16_t)((RAM[0x30000 + i] - 128) * 128); }
    mez(0x0E, 2); dsp(0xD1); dsp(0x40); dsp(256 - 1000000 / 22222); dma8(0x30000, 512, 0); dsp(0x14); dsp(0xFF); dsp(1); corre(22000); OK(RAM[0x700] == 0, "antes de tiempo"); corre(2500); OK(RAM[0x700] == 1, "IRQ: %d", RAM[0x700]); OK(salen(T, 256) == 256, "estereo de 8 bits: %u", salen(T, 256));
    OK((in(0x388) & 6) == 0, "es un OPL3"); o(0x222, 5); o(0x223, 1); OK(M.son.fm.reg[0x105] == 1, "segundo banco");
    /* ---- 16 */
    enciende(PCP_GOLD); o(0x226, 1); o(0x226, 0); OK(in(0x22A) == 0xAA, "AAh"); dsp(0xE1); { int a = in(0x22A), b = in(0x22A); OK(a == 4 && b == 5, "version %d.%02d", a, b); }
    OK(lee(0x80) == 2 && lee(0x81) == 0x22, "lineas: %02X %02X", lee(0x80), lee(0x81)); mez(0x30, 0x80); OK(lee(0x22) == 0x8F, "30h y 22h: %02X", lee(0x22)); mez(0, 0); OK(lee(0x80) == 2, "las lineas no se pierden");
    /* 16 bits, con signo, estereo, seguido, a 22050 */
    for (int i = 0; i < 2048; i++) { int v = (i * 7919) % 65536 - 32768; RAM[0x41000 + i * 2] = (uint8_t)v; RAM[0x41001 + i * 2] = (uint8_t)(v >> 8); T[i] = (int16_t)((int16_t)v / 2); }
    dsp(0x41); dsp(22050 >> 8); dsp(22050 & 255); dma16(0x41000, 2048, 1); g_n = 0; dsp(0xB6); dsp(0x30); dsp(0xFF); dsp(3);        /* bloques de 1024 (512 parejas): 23,2 ms */
    corre(23000); OK(RAM[0x700] == 0, "antes de tiempo"); corre(1000); OK(RAM[0x700] == 1 && lee(0x82) == 0x22, "IRQ de 16 bits: %d %02X", RAM[0x700], lee(0x82)); (void)in(0x22F); OK(lee(0x82) == 0x20, "atendida"); corre(24000); OK(RAM[0x700] == 2, "seguido");
    OK(salen(T, 1000) == 1000, "estereo de 16 bits: %u", salen(T, 1000)); dsp(0xD9); corre(60000); OK(RAM[0x700] == 3 && !M.son.sb.modo, "D9h acaba tras el bloque: %d", RAM[0x700]);
    dma16(0x41000, 2048, 1); dsp(0xB6); dsp(0x30); dsp(0xFF); dsp(3); corre(10000); dsp(0xD5); corre(60000); OK(RAM[0x700] == 3, "D5h para"); dsp(0xD6); corre(15000); OK(RAM[0x700] == 4, "D6h sigue: %d", RAM[0x700]); (void)in(0x22F); dsp(0xD9); dsp(0x47); corre(30000); OK(RAM[0x700] == 5 && M.son.sb.modo, "47h, tras D9h, sigue: %d", RAM[0x700]); RAM[0x700] = 4; o(0x226, 1); o(0x226, 0); (void)in(0x22A);
    /* 8 bits sin signo, un canal, por la IRQ 7 y la DMA 3 */
    mez(0x80, 4); mez(0x81, 0x28); OK(M.son.sb.irq == 7 && M.son.sb.d8 == 3, "otras lineas"); mez(0x81, 0x22); for (int i = 0; i < 300; i++) { RAM[0x30000 + i] = (uint8_t)(i * 3 + 1); T[i * 2] = T[i * 2 + 1] = (int16_t)((RAM[0x30000 + i] - 128) * 128); }
    dsp(0x41); dsp(11025 >> 8); dsp(11025 & 255); dma8(0x30000, 300, 0); g_n = 0; dsp(0xC0); dsp(0); dsp(0x2B); dsp(1); corre(30000); OK(RAM[0x701] == 1 && RAM[0x700] == 4, "IRQ 7: %d", RAM[0x701]); OK(salen(T, 300) == 300, "8 bits: %u", salen(T, 300)); (void)in(0x22E); OK(!(lee(0x82) & 3), "atendida");
    /* grabar: silencio en la memoria */
    memset(RAM + 0x30000, 7, 100); dma8(0x30000, 50, 0); o(0x0B, 0x45); dsp(0xC8); dsp(0); dsp(49); dsp(0); corre(10000); OK(RAM[0x30000] == 0x80 && RAM[0x30031] == 0x80 && RAM[0x30032] == 7, "grabar");
    { uint32_t R = 7; for (int i = 0; i < 60000; i++) { R ^= R << 13; R ^= R >> 17; R ^= R << 5; static const uint16_t P[] = { 0x22C, 0x22C, 0x22C, 0x226, 0x224, 0x225, 2, 3, 0x0A, 0x0B, 0x83, 0x0F, 0xC4, 0xC6, 0xD4, 0xD6, 0xDE, 0x8B }; o(P[R % 18], (uint8_t)(R >> 9)); (void)in(P[(R >> 5) % 18]); if (!(i % 50)) corre(500); } }
    /* SOMA_1280_COMO_USUARIO: al acabar, la ultima muestra vuelve a cero: ni un nivel fijo ni un chasquido */
    enciende(PCP_GOLD); M.son.sb.dac = 20000; M.son.sb.dacd = -20000; corre(20000); OK(M.son.sb.dac < 9000 && M.son.sb.dac > 0 && M.son.sb.dacd > -9000, "vuelve poco a poco: %d %d", M.son.sb.dac, M.son.sb.dacd); corre(80000); OK(!M.son.sb.dac && !M.son.sb.dacd, "y se queda en cero: %d %d", M.son.sb.dac, M.son.sb.dacd);
    if (mal) { printf("test_pc_sb16_1215: %d MAL\n", mal); return 1; }
    puts("test_pc_sb16_1215: OK (Sound Blaster Pro y 16: version, mezclador, estereo, 16 bits, bloques seguidos, lineas y grabacion en silencio, y OPL3)");
    return 0;
}
