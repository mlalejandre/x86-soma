/* SOMA_1114_SOMBRAS: la mezcla de dos colores (fb_blend_color, src/drivers/fb.c de verdad) hace rojo y azul en la misma cuenta: tiene que dar lo de antes en todos los casos
 * (los 16,7 millones de alfa, frente y fondo), y un velo sobre filas con puntos repetidos, lo mismo que punto a punto. */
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

static uint32_t uno(uint32_t f, uint32_t b, uint32_t a) { uint32_t v = f * a + b * (255 - a) + 1; return (v + (v >> 8)) >> 8; }
int main(void)
{
    uint32_t mal = 0;
    for (uint32_t a = 0; a < 256; a++) for (uint32_t f = 0; f < 256; f++) for (uint32_t b = 0; b < 256; b++) {
        uint32_t f2 = 255 - f, b2 = (b * 7 + 13) & 255, r = fb_blend_color(0x11000000u | b << 16 | b2 << 8 | (255 - b), a << 24 | f << 16 | f << 8 | f2);
        uint32_t q = a == 0 ? 0x11000000u | b << 16 | b2 << 8 | (255 - b) : a == 255 ? 0xFF000000u | f << 16 | f << 8 | f2 : 0xFF000000u | uno(f, b, a) << 16 | uno(f, b2, a) << 8 | uno(f2, 255 - b, a);
        mal += r != q;
    }
    CHECK_EQ_INT(mal, 0);
    enum { W = 257, H = 9 }; static uint32_t p[W * H], q[W * H]; uint32_t s = 5;
    for (int v = 0; v < 40; v++) {
        for (int i = 0; i < W * H; i++) { s = s * 1103515245u + 12345u; if (!i || s >> 28 < 5) p[i] = s ^ s << 9; else p[i] = p[i - 1]; q[i] = p[i]; }
        uint32_t c = s * 2654435761u; fb_target_begin(p, W, H); fb_active = 1; fb_fill_rect_alpha(3, 1, 250, 7, c); fb_target_end();
        for (int y = 1; y < 8; y++) for (int x = 3; x < 253; x++) q[y * W + x] = fb_blend_color(q[y * W + x], c);
        if (memcmp(p, q, sizeof p)) mal++;
    }
    CHECK_EQ_INT(mal, 0);
    TEST_MAIN_END("mezcla_1114");
}
