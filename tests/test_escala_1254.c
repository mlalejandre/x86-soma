/* SOMA_1254_NITIDEZ: fb_blit_scale_nitida (src/drivers/fb.c de verdad). Con una escala entera, bloques limpios; con cualquier otra, cada punto de la pantalla es lo que
 * pisa de cada punto del origen (se compara con la cuenta hecha con decimales); recortada, los mismos puntos. */
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

static double seg(void) { struct timespec q; clock_gettime(CLOCK_MONOTONIC, &q); return (double)q.tv_sec + (double)q.tv_nsec / 1e9; }
static uint32_t p[1920 * 1080], q[1920 * 1080], im[1024 * 768];
/* cuanto del punto s + 1 hay en el punto d; k: cuanto se agranda */
static double parte(int d, int s, double k) { double a = (s + 1) * k, v = d + 1 - a; return v < 0 ? 0 : v > 1 ? 1 : v; }
int main(void)
{
    static const int T[][4] = { { 640, 480, 1280, 960 }, { 640, 400, 1440, 1080 }, { 320, 200, 1440, 1080 }, { 720, 400, 1440, 1080 }, { 640, 480, 984, 738 }, { 800, 600, 984, 738 }, { 1024, 768, 1440, 1080 }, { 512, 342, 1100, 734 }, { 37, 21, 700, 500 } };
    uint32_t mal = 0, s = 7;
    for (uint32_t t = 0; t < sizeof T / sizeof *T; t++) {
        int sw = T[t][0], sh = T[t][1], dw = T[t][2], dh = T[t][3]; for (int i = 0; i < sw * sh; i++) { s = s * 1103515245u + 12345u; im[i] = (s >> 16 & 3) ? s >> 8 & 0xFFFFFF : (s >> 18 & 1) ? 0xFFFFFF : 0; }
        memset(p, 0, sizeof p); fb_target_begin(p, 1920, 1080); fb_active = 1; double a = seg(); for (int v = 0; v < 10; v++) fb_blit_scale_nitida(5, 0, dw, dh, im, sw, sh, sw); double b = seg(); for (int v = 0; v < 10; v++) fb_blit_scale_suave(5, 0, dw, dh, im, sw, sh, sw); double c = seg(); fb_blit_scale_nitida(5, 0, dw, dh, im, sw, sh, sw); fb_target_end();
        double kx = (double)dw / sw, ky = (double)dh / sh; uint32_t peor = 0;
        for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) {
            int x0 = (int)(x / kx), y0 = (int)(y / ky); double fx = parte(x, x0, kx), fy = parte(y, y0, ky); int x1 = x0 + 1 < sw ? x0 + 1 : x0, y1 = y0 + 1 < sh ? y0 + 1 : y0;
            for (int ch = 0; ch < 24; ch += 8) { double e = ((im[y0 * sw + x0] >> ch & 255) * (1 - fx) + (im[y0 * sw + x1] >> ch & 255) * fx) * (1 - fy) + ((im[y1 * sw + x0] >> ch & 255) * (1 - fx) + (im[y1 * sw + x1] >> ch & 255) * fx) * fy;
                double dif = (double)(p[y * 1920 + x + 5] >> ch & 255) - e; if (dif < 0) dif = -dif; if (dif > peor) peor = (uint32_t)dif; }
        }
        int entera = dw % sw == 0 && dh % sh == 0; if (peor > (entera ? 0u : (uint32_t)(6 + 3 * (kx > ky ? kx : ky)))) { mal++; printf("  %dx%d a %dx%d: se aparta %u\n", sw, sh, dw, dh, peor); }
        printf("  %4dx%-4d a %4dx%-4d  nitida %5.2f ms  suave %5.2f ms  (se aparta %u)\n", sw, sh, dw, dh, (b - a) * 100, (c - b) * 100, peor);
        memset(q, 0, sizeof q); fb_target_begin(q, 1920, 1080); fb_active = 1; fb_set_clip(105, 33, 200, 91); fb_blit_scale_nitida(5, 0, dw, dh, im, sw, sh, sw); fb_reset_clip(); fb_target_end();
        for (int y = 0; y < 1080; y++) for (int x = 0; x < 1920; x++) if (q[y * 1920 + x] != (x >= 105 && x < 305 && y >= 33 && y < 124 && x < dw + 5 && y < dh ? p[y * 1920 + x] : 0)) { mal++; y = 1080; break; }
    }
    CHECK_EQ_INT(mal, 0);
    TEST_MAIN_END("escala_1254");
}
