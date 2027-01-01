/* SOMA_1635_DIBUJO_SIMD: las mezclas con SSE2 y AVX2 (src/arch/x86_64/fb_simd.c) dan, punto por punto, lo mismo que los bucles de fb.c, que es el de
 * verdad: todos los alfas con todos los valores, todos los anchos de 1 a 40 desde cualquier columna, y sin tocar ni un punto de fuera. Con
 * "banco", lo que tarda cada una. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "soma_test.h"
#include "../src/drivers/fb.c"            /* con SOMA_WEBSVC no hay pantalla: solo las primitivas sobre un bufer */

/* lo del nucleo que fb.c nombra y aqui no se usa */
volatile uint8_t kheap_owner;
void *kmalloc(size_t n) { return malloc(n); }
void kfree(void *p) { free(p); }
uint64_t timer_get_uptime_ms(void) { return 0; }
int smp_cpus(void) { return 1; }
void smp_parallel(smp_fn f, void *a) { f(0, 1, a); }
const struct bootfb_info *bootfb_get(void) { static struct bootfb_info b; return &b; }
int bootfb_map(void) { return -1; }
void bootfb_console_stop(void) { }
int bootfb_splash_puesto(void) { return 0; }
int bootfb_splash_a_bufer(uint32_t *d, uint32_t w, uint32_t h) { (void)d; (void)w; (void)h; return -1; }

void bootfb_console_resume(void) { }
int bootfb_swap_rb(void) { return 0; }
int bootfb_use_firmware(void) { return 0; }
int bootinfo_efi(void) { return 0; }
void clip_overlay_draw(void) { }
void console_clear(void) { }
const uint8_t *font_get_glyph(char c) { (void)c; return 0; }
uint32_t pci_bar0(uint8_t b, uint8_t s, uint8_t f) { (void)b; (void)s; (void)f; return 0; }
uint16_t pci_device_id(uint8_t b, uint8_t s, uint8_t f) { (void)b; (void)s; (void)f; return 0; }
uint16_t pci_vendor_id(uint8_t b, uint8_t s, uint8_t f) { (void)b; (void)s; (void)f; return 0; }
int vmm_map_page(uint64_t virt_addr, uint64_t phys_addr, uint64_t flags) { (void)virt_addr; (void)phys_addr; (void)flags; return 0; }


enum { W = 512, H = 130, N = W * H };
static uint32_t b0[N], p[N], q[N], s0[N], under[N], l0[N], lp[N], lq[N]; static uint8_t mk[N];
static uint64_t sem = 88172645463325252ull;
static uint32_t az(void) { sem ^= sem << 13; sem ^= sem >> 7; sem ^= sem << 17; return (uint32_t)(sem >> 16); }
static void sembrar(void)
{
    for (int i = 0; i < N; i++) {
        b0[i] = az(); under[i] = az(); s0[i] = az(); uint32_t k = az() % 8;
        if (k == 0) s0[i] &= 0xFFFFFFu; else if (k == 1) s0[i] |= 0xFF000000u;
        if ((i >> 4) % 5 == 0) s0[i] &= 0xFFFFFFu;                       /* tramos del todo transparentes */
        mk[i] = (uint8_t)(k < 2 ? 0 : k == 2 ? 255 : az()); if ((i >> 4) % 3 == 0) mk[i] = 0;
        l0[i] = k < 4 ? b0[i] : az(); if ((i >> 5) % 4 == 0) l0[i] = b0[i];
    }
}
static const struct fb_simd *tab;
/* una operacion, con o sin SIMD, sobre d (y l) */
static void opera(int op, uint32_t *d, uint32_t *l, int x, int y, int w, int h, uint32_t a, uint32_t c, int fuerza)
{
    if (op == 0) {                                                       /* la ventana translucida */
        fb_backbuffer = d; tr_last = l; tr_under = under; fb_cur_w = W; fb_cur_h = H; tr_x = 0; tr_y = 0; tr_w = W; tr_h = H; tr_alpha = a; tr_fresh = fuerza & 1; tr_forzar = fuerza >> 1 & 1;
        if (fuerza & 4) { tr_ex_x = x + 2; tr_ex_y = y + h / 2; tr_ex_w = 5; tr_ex_h = 3; } else tr_ex_w = 0;
        tr_process_rect(x, y, x + w, y + h); fb_backbuffer = 0; tr_last = tr_under = 0; tr_fresh = tr_forzar = 0; tr_ex_w = 0; tr_alpha = 255; return;
    }
    fb_target_begin(d, W, H); fb_active = 1;
    if (op == 1) fb_mezcla_rect(x, y, w, h, under, s0, a);
    else if (op == 2) for (int r = 0; r < h; r++) ui_span(x, x + w, y + r, c, a);
    else if (op == 3) fb_fill_rect_alpha(x, y, w, h, a << 24 | (c & 0xFFFFFFu));
    else if (op == 4) fb_blit_alpha(x, y, s0 + 7, w, h, W);
    else if (op == 5) fb_draw_mask8(x, y, mk + 3, w, h, c, a & 1 ? a : 255);
    else if (op == 6) fb_draw_shadow(x, y, w, h, 9, 12, 4, a << 24 | (c & 0xFFFFFFu));
    else if (op == 7) { uint32_t *g = (uint32_t *)malloc((size_t)w * (size_t)h * 4); if (g) { memcpy(g, s0, (size_t)w * (size_t)h * 4); fb_rect_blend_saved(g, x, y, w, h, a); } }
    else fb_fill_rrect_aa(x, y, w, h, 6, a << 24 | (c & 0xFFFFFFu));
    fb_target_end();
}
static int iguales(int op, int x, int y, int w, int h, uint32_t a, uint32_t c, int fuerza)
{
    memcpy(p, b0, sizeof p); memcpy(q, b0, sizeof q); memcpy(lp, l0, sizeof lp); memcpy(lq, l0, sizeof lq);
    fb_simd = 0; opera(op, p, lp, x, y, w, h, a, c, fuerza);
    fb_simd = tab; opera(op, q, lq, x, y, w, h, a, c, fuerza); fb_simd = 0;
    return !memcmp(p, q, sizeof p) && !memcmp(lp, lq, sizeof lp);
}
/* las cuentas: cada alfa con cada color y cada fondo, los 16,7 millones, contra las funciones de un punto de fb.c */
static uint32_t cuentas(void)
{
    uint32_t mal = 0; static uint32_t f[256], d[256], r[256], u[256], z[256]; static uint8_t m[256];
    for (uint32_t a = 0; a < 256; a++) {
        memset(m, (int)a, sizeof m);
        for (uint32_t c = 0; c < 256; c++) {
            uint32_t rgb = c << 16 | (255 - c) << 8 | ((c * 7 + 3) & 255);
            for (uint32_t b = 0; b < 256; b++) { d[b] = 0x5A000000u | b << 16 | b << 8 | b; f[b] = a << 24 | rgb; }
            tab->mezcla(r, f, d, 256, a); for (int b = 0; b < 256; b++) mal += r[b] != tr_mix(f[b], d[b], a);
            memcpy(r, f, sizeof r); memset(u, 0xEE, sizeof u); tab->translucida(r, u, d, 256, a, 1); for (int b = 0; b < 256; b++) mal += r[b] != tr_mix(f[b], d[b], a) || u[b] != r[b];
            memcpy(r, d, sizeof r); tab->imagen(r, f, 256); for (int b = 0; b < 256; b++) mal += r[b] != fb_blend_color(d[b], f[b]);
            if (a && a < 255) { memcpy(r, d, sizeof r); tab->velo(r, a << 24 | rgb, 256); for (int b = 0; b < 256; b++) mal += r[b] != fb_blend_color(d[b], a << 24 | rgb); }
            if (a) { memcpy(r, d, sizeof r); memcpy(z, d, sizeof z); tab->tramo(r, rgb, 256, a); for (int b = 0; b < 256; b++) { ui_mix(z + b, rgb, a); mal += r[b] != z[b]; } }
            memcpy(r, d, sizeof r); tab->mascara(r, m, rgb, 256);
            for (uint32_t b = 0; b < 256; b++) {
                uint32_t q3 = 0, e; for (int k = 0; k < 3; k++) q3 |= (((rgb >> (8 * k)) & 255u) * a + b * (255u - a) + 127u) / 255u << (8 * k);
                e = a ? q3 : d[b]; mal += r[b] != e;
            }
        }
    }
    return mal;
}
static double ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }
int main(int argc, char **argv)
{
    static const char *const nom[] = { "ventana translucida", "fundido", "tramo", "velo", "imagen con alfa", "mascara (texto)", "sombra", "grupo", "caja redondeada" };
    int hay2 = __builtin_cpu_supports("avx2") != 0;
    if (!hay2) printf("  (sin AVX2 aqui: solo SSE2)\n");
    sembrar();
    for (int v = 0; v <= hay2; v++) {
        tab = fb_simd_tabla(v);
        CHECK_EQ_INT(cuentas(), 0);
        for (int op = 0; op < 9; op++) {
            int mal = 0;
            for (int w = 1; w <= 40; w++) for (int k = 0; k < 9; k++) mal += !iguales(op, 20 + k, 21 + k % 3, w, 1 + k * 3, k == 0 ? 255 : k == 1 ? 128 : az() & 255, az() & 0xFFFFFFu, (int)(az() & 7));
            for (int k = 0; k < 60; k++) mal += !iguales(op, 16 + (int)(az() % 90), 16 + (int)(az() % 20), 41 + (int)(az() % 300), 1 + (int)(az() % 60), az() & 255, az() & 0xFFFFFFu, (int)(az() & 7));
            if (mal) printf("  %s, %s: %d distintas\n", tab->nombre, nom[op], mal);
            CHECK_EQ_INT(mal, 0);
        }
    }
    /* con un proceso dentro, los bucles de siempre: sus registros no se tocan */
    void *yo = &tab; static struct fb_simd con; con = *tab; con.proceso = (void *const volatile *)&yo; fb_simd = &con;
    CHECK(simd() == 0); yo = 0; CHECK(simd() == &con); fb_simd = 0; CHECK(simd() == 0);
    fb_simd_pon(hay2, 0); CHECK(simd() == fb_simd_tabla(hay2)); fb_simd = 0;
    if (argc > 1 && !strcmp(argv[1], "banco")) for (int op = 0; op < 9; op++) {
        double t[3] = { 0 };
        for (int v = -1; v <= hay2; v++) { fb_simd = v < 0 ? 0 : fb_simd_tabla(v); memcpy(p, b0, sizeof p); double t0 = ahora(); for (int k = 0; k < 400; k++) opera(op, p, lp, 20, 10, 470, 110, 200, 0x3366CC, 2); t[v + 1] = ahora() - t0; }
        printf("  %-20s puntos sueltos %7.1f ms   SSE2 %6.1f (x%.1f)   AVX2 %6.1f (x%.1f)\n", nom[op], t[0], t[1], t[0] / t[1], t[2], t[2] > 0 ? t[0] / t[2] : 0);
    }
    TEST_MAIN_END("fb_simd_1635");
}
