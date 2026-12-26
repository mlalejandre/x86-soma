/* SOMA_1207_PC_SONIDO: el sonido de SOMA PC. El chip de la AdLib se comparo, muestra a muestra y operador a operador, con un emulador de referencia
 * (docs/PARCHE_1207_PC_SONIDO.md); aqui se guarda el resumen de lo que saca. Y el altavoz, la Sound Blaster, la DMA y sus tiempos. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pc_maq.h"
static struct pc_maq M; static uint8_t RAM[640 * 1024]; static int mal; static int16_t G[2 * 200000]; static uint32_t g_n;
#define OK(c, ...) do { if (!(c)) { mal++; printf("  MAL (%d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int sec(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)x; (void)u; (void)l; (void)n; (void)b; (void)e; return -1; }
static void corre(uint32_t us) { while (us) { uint32_t k = us > 10000 ? 10000 : us; (void)pcm_corre(&M, k); us -= k; if (g_n + M.son.n < 200000) { memcpy(G + g_n * 2, M.son.buf, M.son.n * 4); g_n += M.son.n; } M.son.n = 0; } }
static void o(uint32_t p, uint8_t v) { (void)pcs_out(&M, p, v); }
static uint8_t in(uint32_t p) { return (uint8_t)pcs_in(&M, p); }
static void dsp(uint8_t v) { o(0x22C, v); }
static void fm(uint8_t r, uint8_t v) { o(0x388, r); o(0x389, v); }
static int cruces(uint32_t a, uint32_t b) { int c = 0, arriba = 0; for (uint32_t i = a; i < b; i++) { int v = G[i * 2]; if (v > 300 && !arriba) { arriba = 1; c++; } else if (v < -300) arriba = 0; } return c; }
static void dma(uint32_t dir, uint32_t n, int seguido) { o(0x0A, 5); o(0x0C, 0); o(0x0B, seguido ? 0x59 : 0x49); o(2, (uint8_t)dir); o(2, (uint8_t)(dir >> 8)); o(0x83, (uint8_t)(dir >> 16)); o(3, (uint8_t)(n - 1)); o(3, (uint8_t)((n - 1) >> 8)); o(0x0A, 1); }
static uint32_t irqs(void) { return RAM[0x700]; }
static uint32_t firma(int semilla)
{
    static struct opl f; uint32_t R = (uint32_t)semilla * 2654435761u + 1, h = 2166136261u; opl_reinicia(&f); opl_escribe(&f, 1, 0x20);
    for (int i = 0; i < 40000; i++) {
        if (i % 97 == 0) { R ^= R << 13; R ^= R >> 17; R ^= R << 5; uint8_t r = (uint8_t)(R >> 8); if (r > 4) opl_escribe(&f, r, (uint8_t)(R >> 20)); }
        h = (h ^ (uint32_t)opl_muestra(&f)) * 16777619u;
    }
    return h;
}
int main(int argc, char **av)
{
    static const uint32_t F[4] = {
#include "pc_son_1207.h"
    };
    for (int i = 0; i < 4; i++) { uint32_t h = firma(i + 1); if (argc > 1 && !strcmp(av[1], "genera")) printf("        0x%08X,\n", h); else OK(h == F[i], "AdLib %d: 0x%08X", i, h); }
    if (argc > 1) return 0;
    static struct pc_perfil q; q = PC_PERFILES[0]; q.ipms = 5000; M.sectores = sec; pcm_enciende(&M, &q, RAM, sizeof RAM); corre(2000000);
    /* al encender, un pitido de 90 ms a 896 Hz */
    { uint32_t a = 0, b = 0; for (uint32_t i = 0; i < g_n; i++) if (G[i * 2] > 1000 || G[i * 2] < -1000) { if (!a) a = i; b = i; } int c = cruces(a, b); OK(b - a > 4300 && b - a < 5100 && c > 77 && c < 84, "pitido: %u muestras, %d ciclos", b - a, c); }
    /* la rutina de la IRQ 5: cuenta en 0700h */
    { static const uint8_t c[] = { 0x50, 0x52, 0x1E, 0x31, 0xC0, 0x8E, 0xD8, 0xFE, 0x06, 0x00, 0x07, 0xBA, 0x2E, 0x02, 0xEC, 0xB0, 0x20, 0xE6, 0x20, 0x1F, 0x5A, 0x58, 0xCF }; memcpy(RAM + 0x600, c, sizeof c); RAM[0x34] = 0; RAM[0x35] = 6; RAM[0x36] = RAM[0x37] = 0; M.pic[0].imr &= 0xDF; }
    /* la AdLib: se encuentra como dice su manual, y da la nota */
    fm(4, 0x60); fm(4, 0x80); OK((in(0x388) & 0xE0) == 0, "AdLib en reposo"); fm(2, 0xFF); fm(4, 0x21); corre(60); OK((in(0x388) & 0xE0) == 0, "aun no"); corre(60); OK((in(0x388) & 0xE0) == 0xC0, "temporizador 1"); fm(4, 0x60); fm(4, 0x80);
    { static const uint8_t N[] = { 0x20, 0x21, 0x23, 0x21, 0x40, 0x3F, 0x43, 0, 0x60, 0xF0, 0x63, 0xF0, 0x80, 7, 0x83, 7, 0xC0, 0, 0xA0, 0x44, 0xB0, 0x32 }; g_n = 0; for (uint32_t i = 0; i < sizeof N; i += 2) fm(N[i], N[i + 1]); corre(1000000); int c = cruces(0, g_n); OK(c >= 438 && c <= 442 && g_n > 49600 && g_n < 49800, "AdLib: %d Hz, %u muestras", c, g_n); fm(0xB0, 0x12); corre(500000); g_n = 0; corre(100000); int m = 0; for (uint32_t i = 0; i < g_n; i++) if (abs(G[i * 2]) > m) m = abs(G[i * 2]); OK(m < 20, "se apaga: %d", m); }
    /* la Sound Blaster: reiniciar, version, identificacion */
    o(0x226, 1); o(0x226, 0); OK(in(0x22E) & 0x80, "hay dato"); OK(in(0x22A) == 0xAA && !(in(0x22E) & 0x80), "AAh"); dsp(0xE1); { int a = in(0x22A), b = in(0x22A); OK(a == 2 && b == 1, "version %d.%d", a, b); } dsp(0xE0); dsp(0x35); OK(in(0x22A) == 0xCA, "identificacion");
    /* un bloque: cada byte sale, en su orden, y la IRQ llega cuando toca */
    for (int i = 0; i < 800; i++) RAM[0x1FF00 + i] = (uint8_t)(i * 7 + 3);       /* cruza paginas de 4 KB */
    dsp(0xD1); dsp(0x40); dsp(131); dma(0x1FF00, 256, 0); dma(0x20000, 544, 0); dsp(0x14); dsp(0x1F); dsp(2); g_n = 0; corre(67000); OK(irqs() == 0, "IRQ antes de tiempo"); { int pos = in(3); pos |= in(3) << 8; OK(pos > 0 && pos < 20, "posicion de la DMA: %d", pos); } corre(2000); OK(irqs() == 1, "IRQ: %u", irqs());
    { uint32_t k = 0; int16_t ant = 1; for (uint32_t i = 0; i < g_n && k < 544; i++) { int16_t e = (int16_t)((RAM[0x20000 + k] - 128) * 128); if (G[i * 2] == e && e != ant) { ant = e; k++; } } OK(k == 544, "bytes que salen: %u de 544", k); }
    OK((in(8) & 2) && !(in(8) & 2), "fin de cuenta");
    /* seguido (auto-init), parar y seguir, y acabar tras el bloque */
    dma(0x20000, 800, 1); dsp(0x48); dsp(0x8F); dsp(1); dsp(0x1C); corre(220000); { uint32_t n = irqs(); OK(n == 5, "seguido: %u", n); } dsp(0xD0); corre(100000); OK(irqs() == 5, "parada"); dsp(0xD4); corre(50000); OK(irqs() == 6, "sigue"); dsp(0xDA); corre(200000); OK(irqs() == 7, "acaba: %u", irqs());
    /* ADPCM de 4 bits: la referencia y dos muestras por byte */
    { static const uint8_t A[3] = { 100, 0x1A, 0x7F }; memcpy(RAM + 0x20000, A, 3); dma(0x20000, 3, 0); dsp(0x75); dsp(2); dsp(0); g_n = 0; corre(3000);     /* 100, +1, -2, +7 (el paso se dobla), -14 */
      static const int E[5] = { 100, 101, 99, 106, 92 }; int k = 0; for (uint32_t i = 0; i < g_n && k < 5; i++) if (G[i * 2] == (E[k] - 128) * 128) k++; OK(k == 5, "ADPCM: %d", k); OK(irqs() == 8, "IRQ del ADPCM: %u", irqs()); }
    /* basura: ordenes y puertos al azar, sin salirse (ASan) */
    { uint32_t R = 7; for (int i = 0; i < 60000; i++) { R ^= R << 13; R ^= R >> 17; R ^= R << 5; static const uint16_t P[] = { 0x22C, 0x22C, 0x22C, 0x226, 0x389, 0x388, 2, 3, 0x0A, 0x0B, 0x0C, 0x83, 0x0F }; o(P[R % 13], (uint8_t)(R >> 16)); if (!(R & 0xF00)) (void)in(P[R % 13]); if (i % 50 == 0) corre(700); } }
    if (mal) { printf("test_pc_son_1207: %d MAL\n", mal); return 1; }
    puts("test_pc_son_1207: OK (altavoz, AdLib, Sound Blaster y DMA, con sus tiempos)");
    return 0;
}
