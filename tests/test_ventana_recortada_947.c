/* SOMA_947_VENTANA_RECORTADA: lo que pinta una aplicacion no sale de su ventana, haga lo que haga con el recorte (src/drivers/fb.c de
 * verdad, sobre un bufer). Los tres limites (la ventana, lo visible de una tapada, la zona que se recompone) valen a la vez, y dentro
 * de un bufer propio (fb_target_begin, coordenadas suyas) no cuenta el de la ventana. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "../src/drivers/fb.c"            /* de verdad; con SOMA_WEBSVC no hay pantalla: solo las primitivas sobre un bufer */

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

#define W 400
#define H 300
static uint32_t px[W * H];
static void limpia(void) { for (int i = 0; i < W * H; i++) px[i] = 0; }
/* puntos pintados fuera / dentro de (x0,y0)-(x1,y1) */
static void cuenta(int x0, int y0, int x1, int y1, int *fuera, int *dentro)
{
    *fuera = *dentro = 0;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (px[y * W + x]) { if (x >= x0 && x < x1 && y >= y0 && y < y1) ++*dentro; else ++*fuera; }
}

int main(void)
{
    fb_active = 1; fb_backbuffer = px; fb_cur_w = W; fb_cur_h = H; fb_reset_clip();
    int f, d;
    /* 1. la aplicacion quita su recorte y pinta la pantalla entera: solo queda lo suyo */
    fb_clip_ventana(50, 40, 200, 120);
    fb_reset_clip(); fb_fill_rect(0, 0, W, H, 0x00FF0000u);
    cuenta(50, 40, 250, 160, &f, &d); CHECK_EQ_INT(f, 0); CHECK_EQ_INT(d, 200 * 120);
    /* 2. pide un recorte que se sale por la derecha (la linea de tiempo de Montaje con el zoom puesto) */
    limpia(); fb_set_clip(200, 60, 900, 30); fb_fill_rect(0, 0, W, H, 0x0000FF00u);
    cuenta(200, 60, 250, 90, &f, &d); CHECK_EQ_INT(f, 0); CHECK_EQ_INT(d, 50 * 30);
    /* 3. uno entero fuera de la ventana: nada */
    limpia(); fb_set_clip(300, 200, 50, 50); fb_fill_rect(0, 0, W, H, 0x0000FF00u);
    cuenta(0, 0, 0, 0, &f, &d); CHECK_EQ_INT(f, 0);
    /* 4. con la ventana tapada a medias: los dos limites; al quitar el de tapadas sigue el de la ventana */
    limpia(); fb_clip_limite(0, 0, 100, H); fb_fill_rect(0, 0, W, H, 0x000000FFu);
    cuenta(50, 40, 100, 160, &f, &d); CHECK_EQ_INT(f, 0); CHECK_EQ_INT(d, 50 * 120);
    limpia(); fb_clip_sin_limite(); fb_fill_rect(0, 0, W, H, 0x000000FFu);
    cuenta(50, 40, 250, 160, &f, &d); CHECK_EQ_INT(f, 0); CHECK_EQ_INT(d, 200 * 120);
    /* 5. recomponiendo una zona: los dos limites */
    limpia(); fb_zona(200, 0, 100, H); fb_fill_rect(0, 0, W, H, 0x000000FFu);
    cuenta(200, 40, 250, 160, &f, &d); CHECK_EQ_INT(f, 0); CHECK_EQ_INT(d, 50 * 120);
    fb_zona_quita();
    /* 6. un bufer propio tiene sus coordenadas: se pinta entero, y al volver sigue el limite de la ventana */
    static uint32_t b[30 * 20]; memset(b, 0, sizeof b);
    fb_target_begin(b, 30, 20); fb_set_clip(0, 0, 30, 20); fb_fill_rect(0, 0, 30, 20, 0x00FFFFFFu); fb_target_end();
    int n = 0; for (int i = 0; i < 600; i++) n += b[i] != 0;
    CHECK_EQ_INT(n, 600);
    limpia(); fb_reset_clip(); fb_fill_rect(0, 0, W, H, 0x000000FFu);
    cuenta(50, 40, 250, 160, &f, &d); CHECK_EQ_INT(f, 0); CHECK_EQ_INT(d, 200 * 120);
    /* 7. el recorte que se pidio (para apuntar las zonas de clic) no cambia por el limite */
    int32_t x0, y0, x1, y1; fb_set_clip(10, 10, 380, 280); fb_get_clip_logico(&x0, &y0, &x1, &y1);
    CHECK(x0 == 10 && y0 == 10 && x1 == 390 && y1 == 290);
    /* 8. acabada la ventana, la pantalla entera otra vez */
    fb_clip_ventana_quita(); limpia(); fb_fill_rect(0, 0, W, H, 0x000000FFu);
    cuenta(0, 0, W, H, &f, &d); CHECK_EQ_INT(d, W * H);
    TEST_MAIN_END("ventana_recortada_947");
}
