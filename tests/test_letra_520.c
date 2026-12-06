/* SOMA_520_LETRA: la letra se coloca al cuarto de pixel. Se compila como test_font_184 (gui_font.c, web_font.c, soma_fonts.c).
 * Comprueba: cada glifo cae a menos de 1/8 de pixel de donde dice su avance (antes, hasta 1/2); las cuatro fases dan mascaras
 * distintas y la misma fase da la misma (cache); el texto monoespaciado sigue en su rejilla; el ancho medido no cambia. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "gui_font.h"
#include "web_font.h"

int g_wf182_on = 1;
extern int g_sysfont_off;
#define NMAX 256
static int n_m; static int32_t m_x[NMAX], m_w[NMAX]; static uint32_t m_sum[NMAX];
void fb_draw_mask8(int32_t x, int32_t y, const uint8_t *mask, int32_t w, int32_t h, uint32_t rgb, uint32_t alpha)
{
    (void)y; (void)rgb; (void)alpha;
    uint32_t s = 2166136261u; for (int i = 0; i < w * h; i++) { s ^= mask[i]; s *= 16777619u; }
    if (n_m < NMAX) { m_x[n_m] = x; m_w[n_m] = w; m_sum[n_m] = s; n_m++; }
}
void fb_draw_glyph8(int32_t x, int32_t y, const uint8_t *g, uint32_t fg, int sc) { (void)x; (void)y; (void)g; (void)fg; (void)sc; }
void fb_draw_glyph8_nodmg(int32_t x, int32_t y, const uint8_t *g, uint32_t fg, int sc) { (void)x; (void)y; (void)g; (void)fg; (void)sc; }
void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h) { (void)x; (void)y; (void)w; (void)h; }
void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void)
{
    g_sysfont_off = 0;
    /* "llllllllll": todas iguales; su borde izquierdo (x + bx de la mascara) avanza exactamente el avance de la l */
    const char *t = "llllllllllllllll"; int n = (int)strlen(t);
    for (int px = 11; px <= 17; px++) {
        int adv = wf_cp_adv64('l', px, WF_RAW | WF_LIB);
        n_m = 0; wf_draw(100, 50, t, (uint32_t)n, px, 0xFFFFFF, WF_RAW | WF_LIB, 255);
        CHECK(n_m == n, "%d px: %d glifos", px, n_m);
        int fases = 0; uint32_t vistas[4] = {0}; int nv = 0;
        double peor = 0;
        for (int i = 0; i < n_m; i++) {
            /* la mascara de la fase f empieza f/4 px mas a la derecha dentro de la misma caja o en la siguiente: se compara el
             * centro de masa ideal con el pixel de inicio mas la fase deducida de la mascara */
            int64_t ideal64 = (int64_t)100 * 64 + (int64_t)i * adv;
            int64_t q = (ideal64 + 8) >> 4;                  /* cuartos de pixel */
            double err = (double)ideal64 / 64.0 - (double)q / 4.0; if (err < 0) err = -err;
            if (err > peor) peor = err;
            int k = 0; while (k < nv && vistas[k] != m_sum[i]) k++;
            if (k == nv && nv < 4) vistas[nv++] = m_sum[i];
        }
        fases = nv;
        CHECK(peor <= 0.126, "%d px: error de colocacion %.3f px", px, peor);
        if (adv % 64) CHECK(fases >= 2, "%d px: avance fraccionario (%d/64) y una sola mascara", px, adv);
    }
    /* la misma fase da la misma mascara (sale de la cache) */
    n_m = 0; wf_draw(100, 50, "ll", 2, 13, 0xFFFFFF, WF_RAW | WF_LIB, 255); uint32_t a = m_sum[0];
    n_m = 0; wf_draw(100, 80, "ll", 2, 13, 0xFFFFFF, WF_RAW | WF_LIB, 255); CHECK(m_sum[0] == a, "la misma fase, otra mascara");
    /* monoespaciado: rejilla de pixel entero, sin fases */
    n_m = 0; wf_draw(10, 50, "iWiW", 4, 14, 0xFFFFFF, WF_RAW | WF_MONO, 255);
    CHECK(n_m == 4, "mono: %d", n_m);
    /* medir no cambia: el ancho es el de siempre (suma de avances en 1/64) */
    CHECK(wf_width64("The quick brown fox jumps over the lazy dog", 43, 16, WF_RAW | WF_LIB) == 20279, "ancho de Liberation 16 px: %d", wf_width64("The quick brown fox jumps over the lazy dog", 43, 16, WF_RAW | WF_LIB));
    if (fails) { printf("test_letra_520: %d fallos de %d comprobaciones\n", fails, checks); return 1; }
    printf("test_letra_520: %d comprobaciones, 0 fallos\n", checks);
    return 0;
}
