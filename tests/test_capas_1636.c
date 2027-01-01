/* SOMA_1636_CAPAS_JUSTAS: las dos capas de la ventana translucida, del tamano de la ventana, dan punto por punto lo mismo que cuando eran del de la
 * pantalla (aqui, `vieja`, el algoritmo de antes escrito aparte): con la ventana a medio salir por cualquier borde, al moverla, al estirarla, al
 * cambiar a otra, con menus encima y por zonas. Y gastan lo que dicen. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "../src/drivers/fb.c"            /* con SOMA_WEBSVC no hay pantalla: solo las primitivas sobre un bufer */

/* lo del nucleo que fb.c nombra y aqui no se usa */
volatile uint8_t kheap_owner;
static size_t vivos, pedidos; static int falla;   /* octetos vivos: cada bloque lleva delante su tamano */
void *kmalloc(size_t n) { if (falla) return 0; size_t *p = (size_t *)malloc(n + 16); if (!p) return 0; p[0] = n; vivos += n; pedidos++; return p + 2; }
void kfree(void *p) { if (p) { size_t *q = (size_t *)p - 2; vivos -= q[0]; free(q); } }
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


enum { W = 400, H = 260, N = W * H };
static uint32_t p[N], q[N], de[N], ul[N]; static int vx, vy, vw, vh, vfr;
static uint32_t sem = 7;
static uint32_t az(void) { sem = sem * 1664525u + 1013904223u; return sem >> 8 ^ sem << 9; }
static int entre(int a, int b) { return a + (int)(az() % (uint32_t)(b - a + 1)); }
static void vieja_empieza(int x, int y, int w, int h) { if (!tr_clip(&x, &y, &w, &h)) { vw = 0; return; } vx = x; vy = y; vw = w; vh = h; vfr = 1; for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) de[j * W + i] = q[j * W + i]; }
static void vieja_mezcla(int x0, int y0, int x1, int y1, uint32_t a, int fuerza, const int ex[4])
{
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        if (x < vx || y < vy || x >= vx + vw || y >= vy + vh) continue;
        uint32_t c = q[y * W + x]; if (!vfr && !fuerza && c == ul[y * W + x]) continue;
        if (x >= ex[0] && x < ex[0] + ex[2] && y >= ex[1] && y < ex[1] + ex[3]) { ul[y * W + x] = c; continue; }
        q[y * W + x] = ul[y * W + x] = tr_mix(c, de[y * W + x], a);
    }
}
static void pinta(int x, int y, int w, int h) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) if (i >= 0 && j >= 0 && i < W && j < H) p[j * W + i] = q[j * W + i] = az() & 0xFFFFFFu; }
int main(void)
{
    int mal = 0, grandes = 0; fb_backbuffer = p; fb_cur_w = W; fb_cur_h = H; fb_active = 1;
    for (int simd = -1; simd <= (__builtin_cpu_supports("avx2") ? 1 : 0); simd++) {
        fb_simd = simd < 0 ? 0 : fb_simd_tabla(simd); int w = 120, h = 90, x = 30, y = 20;
        for (int k = 0; k < 900; k++) {
            pinta(0, 0, W, H);
            int q1 = (int)(az() % 4); if (q1 == 0) { w = entre(1, 380); h = entre(1, 250); } else if (q1 == 1) { w += 3; h += 2; }   /* otra ventana; estirarla */
            if (w > 500) w = 60;
            if (h > 300) h = 40;
            x = entre(-w, W); y = entre(-h, H); uint32_t a = (uint32_t)entre(100, 254);
            fb_tr_begin(x, y, w, h, a); vieja_empieza(x, y, w, h);
            if (tr_alpha == 255) { mal += vw != 0; fb_tr_release(); continue; }
            pinta(x, y, w, h); int nada[4] = { 0, 0, 0, 0 };
            tr_process_rect(tr_x, tr_y, tr_x + tr_w, tr_y + tr_h); tr_fresh = 0; vieja_mezcla(0, 0, W, H, a, 0, nada); vfr = 0;
            for (int t = 0; t < 4; t++) {                                /* la aplicacion repinta un trozo; un menu encima; una zona */
                int rx = entre(x - 4, x + w), ry = entre(y - 4, y + h), rw = entre(1, 60), rh = entre(1, 30), ex[4] = { rx + 5, ry + 3, t == 2 ? 20 : 0, 9 };
                pinta(rx, ry, rw, rh); tr_forzar = t == 1; tr_ex_x = ex[0]; tr_ex_y = ex[1]; tr_ex_w = ex[2]; tr_ex_h = ex[3];
                int cx = rx < 0 ? 0 : rx, cy = ry < 0 ? 0 : ry, dx = rx + rw > W ? W : rx + rw, dy = ry + rh > H ? H : ry + rh;
                tr_process_rect(cx, cy, dx, dy); vieja_mezcla(cx, cy, dx, dy, a, t == 1, ex); tr_forzar = 0; tr_ex_w = 0;
            }
            {                                                           /* se recompone solo una zona (807): lo de debajo se copia ahi y se vuelve a mezclar */
                int zx = entre(0, W - 2), zy = entre(0, H - 2); zona_x0 = zx; zona_y0 = zy; zona_x1 = entre(zx + 1, W); zona_y1 = entre(zy + 1, H); pinta(zx, zy, zona_x1 - zx, zona_y1 - zy);
                zona_on = 1; zona_fallo = 0; tr_fzn = 0; tr_fz_lleno = 0; fb_tr_begin(x, y, w, h, a); zona_on = 0; mal += zona_fallo;
                for (int j = vy; j < vy + vh; j++) for (int i = vx; i < vx + vw; i++) if (i >= zona_x0 && i < zona_x1 && j >= zona_y0 && j < zona_y1) de[j * W + i] = q[j * W + i];
                pinta(zx, zy, zona_x1 - zx, zona_y1 - zy); tr_forzar = 1; for (int i = 0; i < tr_fzn; i++) tr_process_rect(tr_fzl[i].x0, tr_fzl[i].y0, tr_fzl[i].x1, tr_fzl[i].y1);
                tr_forzar = 0; tr_fzn = 0; vieja_mezcla(zx, zy, zona_x1, zona_y1, a, 1, nada);
            }
            mal += memcmp(p, q, sizeof p) != 0;
            size_t justo = (size_t)tr_w * (size_t)tr_h * 8; grandes += vivos > justo * 2 + justo / 4 + 600000u;
        }
    }
    CHECK_EQ_INT(mal, 0); CHECK_EQ_INT(grandes, 0);
    /* estirarla punto a punto no pide memoria cada vez; cambiar a una pequena devuelve lo que sobra; sin sitio, opaca y sin fugas */
    fb_simd = 0; fb_tr_release(); CHECK_EQ_INT((int)vivos, 0); pedidos = 0;
    for (int w = 300; w < 340; w++) fb_tr_begin(0, 0, w, 250, 200);
    CHECK(pedidos <= 4); fb_tr_begin(0, 0, 300, 250, 200); size_t antes = vivos; fb_tr_begin(0, 0, 40, 40, 200); CHECK(vivos < antes / 4);
    falla = 1; fb_tr_begin(0, 0, 390, 250, 200); CHECK(!fb_tr_activa() && tr_alpha == 255); CHECK_EQ_INT((int)vivos, 0); falla = 0;
    TEST_MAIN_END("capas_1636");
}
