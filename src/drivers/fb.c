#include "medidas.h"   /* SOMA_396_RENDIMIENTO */
#ifdef __x86_64__
#include "bootfb.h"   /* SOMA_154_T480S */
#endif
#include "fb.h"
#include "fb_simd.h"
#include "smp.h"                                     /* PARCHE 082 */
#include "clipboard.h"   /* SOMA_PARCHE_PORTAPAPELES */
#include "console.h"
#include "pci.h"
#include "vmm.h"
#include "mem.h"
#include "io.h"
#ifdef __aarch64__
#include "rpi_fb.h"
#define FB_SYNC(p, bytes) soma_dcache_clean((p), (bytes))      /* PARCHE 063: la pantalla lee RAM, no la cache de la CPU */
#else
#define FB_SYNC(p, bytes) ((void)0)
#endif

#define BGA_INDEX_PORT      0x01CE
#define BGA_DATA_PORT       0x01CF

#define BGA_REG_ID          0
#define BGA_REG_XRES        1
#define BGA_REG_YRES        2
#define BGA_REG_BPP         3
#define BGA_REG_ENABLE      4
#define BGA_REG_BANK        5
#define BGA_REG_X_OFFSET    8
#define BGA_REG_Y_OFFSET    9

#define BGA_DISABLED        0x00
#define BGA_ENABLED         0x01
#define BGA_LFB_ENABLED     0x40

#define VGA_MISC_WRITE      0x03C2
#define VGA_SEQ_INDEX       0x03C4
#define VGA_SEQ_DATA        0x03C5
#define VGA_CRTC_INDEX      0x03D4
#define VGA_CRTC_DATA       0x03D5
#define VGA_GC_INDEX        0x03CE
#define VGA_GC_DATA         0x03CF
#define VGA_AC_INDEX        0x03C0
#define VGA_INSTAT_READ     0x03DA

static volatile uint32_t *fb_vram = (volatile uint32_t *)FB_VIRT_ADDR;
/* PARCHE 076: la pantalla de la Pi 5 real es de 16 bits (RGB565) y su pitch puede no ser ancho*4: el backbuffer sigue siendo de 32 bits y al volcarlo
 * se convierte. En x86_64 (VGA/BGA) la pantalla es siempre de 32 bits contiguos. */
/* SOMA_154_T480S: en x86 la pantalla tambien puede ser la del firmware (GOP/VBE de un portatil real), con pitch propio,
 * 24 o 32 bits y rojo/azul en cualquier orden: se usa el mismo volcado general que en la Pi. Con BGA (QEMU) sigue el
 * camino rapido de siempre (32 bits contiguos). */
#if defined(__aarch64__) || defined(__x86_64__)
static uint32_t fb_hw_bpp = 32, fb_hw_pitch = 0;
#ifdef __aarch64__
static inline int fb_swap_rb(void) { return rpi_fb_swap_rb(); }
#else
static int fb_fw_mode;                      /* 1 = framebuffer del firmware (bootfb), 0 = BGA */
static inline int fb_swap_rb(void) { return fb_fw_mode && bootfb_swap_rb(); }
#endif
#define FB_HW_NATIVE() (fb_hw_bpp == 32 && fb_hw_pitch == fb_cur_w * 4u && !fb_swap_rb())
static inline uint32_t fb_hw_c(uint32_t c) { return fb_swap_rb() ? ((c & 0xFF00u) | ((c >> 16) & 0xFFu) | ((c & 0xFFu) << 16)) : c; }
static void fb_hw_put_span(int32_t x, int32_t y, const uint32_t *src, int32_t n)
{
    volatile uint8_t *row = (volatile uint8_t *)fb_vram + (uint64_t)y * fb_hw_pitch + (uint64_t)x * (fb_hw_bpp / 8);
    if (fb_hw_bpp == 16) {
        volatile uint16_t *d = (volatile uint16_t *)row;
        for (int32_t i = 0; i < n; i++) { uint32_t c = fb_hw_c(src[i]); d[i] = (uint16_t)(((c >> 8) & 0xF800u) | ((c >> 5) & 0x07E0u) | ((c >> 3) & 0x001Fu)); }
    } else if (fb_hw_bpp == 24) {
        for (int32_t i = 0; i < n; i++) { uint32_t c = fb_hw_c(src[i]); row[i * 3] = (uint8_t)c; row[i * 3 + 1] = (uint8_t)(c >> 8); row[i * 3 + 2] = (uint8_t)(c >> 16); }
    } else {
        volatile uint32_t *d = (volatile uint32_t *)row;
        for (int32_t i = 0; i < n; i++) d[i] = fb_hw_c(src[i]);
    }
    FB_SYNC(row, (size_t)n * (fb_hw_bpp / 8));
}
#else
#define FB_HW_NATIVE() 1
#endif

static uint32_t *fb_backbuffer = 0;
static size_t fb_bb_bytes = 0;            /* SOMA_PARCHE_021_FPU: tamano reservado del backbuffer */
static volatile int fb_user_owned = 0;    /* un proceso de usuario tiene la pantalla en exclusiva */
/* SOMA_640_GITHUB: el hilo de ese proceso. Mientras la tiene, solo el presenta: otro hilo del nucleo que dibujara y presentara
 * (un aviso, el reloj...) tapaba su imagen con la del escritorio (fault-check: "pantalla con la GUI activa", fallaba desde antes). */
static volatile uint32_t fb_user_tid = 0;
#if !defined(SOMA_WEBSVC)
#include "thread.h"
static int fb_otro_hilo(void) { struct tcb *t; return fb_user_owned && (t = thread_current()) != 0 && t->tid != fb_user_tid; }
#else
static int fb_otro_hilo(void) { return 0; }
#endif
static int fb_prev_active; static uint32_t fb_prev_w, fb_prev_h, fb_prev_lw, fb_prev_lh;   /* modo que habia antes de fb_user_begin */
static uint32_t fb_phys_base = 0;
static int fb_mapped = 0;
static int fb_active = 0;

static uint32_t fb_cur_w = FB_RES_FHD_W;
static uint32_t fb_cur_h = FB_RES_FHD_H;

/* Región de Recorte (Scissor Clipping) */
static int32_t clip_x0 = 0;
static int32_t clip_y0 = 0;
static int32_t clip_x1 = FB_RES_FHD_W;
static int32_t clip_y1 = FB_RES_FHD_H;

/* Lista de rectángulos de daño */
#define FB_MAX_DIRTY_RECTS 48   /* SOMA_209: 16 se llenaban solo con los iconos del escritorio */
struct fb_dirty_rect {
    int32_t x0, y0, x1, y1;
};
static struct fb_dirty_rect dirty_rects[FB_MAX_DIRTY_RECTS];
static int dirty_count = 0;

/* Estado del cursor superpuesto (Overlay) */
static const uint32_t *cursor_overlay_img = 0;
static int32_t cursor_overlay_w = 0;
static int32_t cursor_overlay_h = 0;
static int32_t cursor_pos_x = -1;
static int32_t cursor_pos_y = -1;
static int     cursor_visible = 0;

static int32_t cursor_drawn_x = -1;
static int32_t cursor_drawn_y = -1;
static int     cursor_drawn_visible = 0;
/* SOMA_852_RASTRO_RATON: lo que hay debajo del puntero en la pantalla (lo que se volco), guardado al pintarlo. El puntero de rescate
 * (fb_cursor_rescate, que lo mueve mientras la aplicacion esta ocupada) reponia el sitio viejo con el bufer de atras: si la
 * aplicacion estaba a medio pintar (habia borrado su ventana y esperaba al pendrive para seguir), quedaba un rastro negro hasta el
 * siguiente volcado. Ahora repone esto y, para el sitio nuevo, lee la pantalla. */
#define CUR_BAJO_MAX 64
static uint32_t cur_bajo[CUR_BAJO_MAX * CUR_BAJO_MAX];
static int32_t cur_bajo_x, cur_bajo_y, cur_bajo_w, cur_bajo_h; static int cur_bajo_ok;

/* SOMA_225_AJUSTES: resolucion de trabajo (Ajustes > Pantalla). La interfaz dibuja a una resolucion logica (fb_cur_w x fb_cur_h) y al
 * volcar se escala con filtro bilineal a la de la pantalla (fb_hw_w x fb_hw_h). Funciona igual con la pantalla del firmware (T480s, sin
 * controlador de GPU para cambiar de modo) que en el emulador. El backbuffer sigue siendo el de la resolucion nativa (cabe la logica).
 * Solo x86_64; en la Pi 5 la resolucion se elige al arrancar. */
static int fb_sc_on;
static uint32_t fb_hw_w = FB_RES_FHD_W, fb_hw_h = FB_RES_FHD_H;
static uint32_t *fb_sc_xt __attribute__((unused)), *fb_sc_yt __attribute__((unused));   /* por columna/fila de la pantalla: (origen << 8) | peso 0..255 */
static int32_t cursor_hot_x, cursor_hot_y;           /* PARCHE 085: punto activo del puntero */

uint32_t fb_get_width(void)  { return fb_cur_w; }
uint32_t fb_get_height(void) { return fb_cur_h; }

static inline uint32_t *fb_target(void)
{
    return fb_backbuffer ? fb_backbuffer : (uint32_t *)fb_vram;
}

volatile uint32_t *fb_get_buffer(void)
{
    return (volatile uint32_t *)fb_target();
}

__attribute__((unused)) static void bga_write(uint16_t reg, uint16_t val)
{
#ifdef __x86_64__
    outw(BGA_INDEX_PORT, reg);
    outw(BGA_DATA_PORT, val);
#else
    (void)reg; (void)val;
#endif
}

__attribute__((unused)) static uint16_t bga_read(uint16_t reg)
{
#ifdef __x86_64__
    outw(BGA_INDEX_PORT, reg);
    return inw(BGA_DATA_PORT);
#else
    (void)reg; return 0;
#endif
}

static uint32_t pci_find_vga_lfb(void)
{
#ifdef __x86_64__
    for (uint16_t bus = 0; bus < 256; ++bus) {
        for (uint8_t slot = 0; slot < 32; ++slot) {
            for (uint8_t func = 0; func < 8; ++func) {
                uint16_t v = pci_vendor_id((uint8_t)bus, slot, func);
                uint16_t d = pci_device_id((uint8_t)bus, slot, func);
                if (v == 0x1234 && d == 0x1111) {
                    return pci_bar0((uint8_t)bus, slot, func) & 0xFFFFFFF0;
                }
            }
        }
    }
#endif
    return 0xFD000000;
}

int fb_init(void)
{
    if (fb_mapped) return 0;
#ifdef __aarch64__
    fb_mapped = 1;                                   /* PARCHE 063: la memoria de pantalla la reserva el firmware en fb_set_mode */
    return 0;
#endif
#ifdef __x86_64__
    if (bootfb_use_firmware()) { if (bootfb_map() != 0) return -1; fb_mapped = 1; return 0; }   /* SOMA_154 */
#endif
    fb_phys_base = pci_find_vga_lfb();

    for (uint64_t i = 0; i < FB_BGA_PAGINAS; ++i) {
        uint64_t va = FB_VIRT_ADDR + i * 4096;
        uint64_t pa = (uint64_t)fb_phys_base + i * 4096;
        if (vmm_map_page(va, pa, VMM_FLAG_PRESENT | VMM_FLAG_WRITABLE | VMM_FLAG_NX) != 0) {
            return -1;
        }
    }
    fb_mapped = 1;
    return 0;
}

/* SOMA_519_TAPADAS: limite exterior del recorte. Mientras esta puesto, todo recorte que pida quien dibuje (y el "sin recorte") se
 * queda dentro de el: el escritorio lo pone en la parte visible de una ventana tapada a medias. */
static int clip_lim_on; static int32_t clip_lx0, clip_ly0, clip_lx1, clip_ly1;
/* SOMA_807_RECOMPONER_ZONA: la zona: un limite por fuera del limite. El escritorio recompone solo la parte de la pantalla donde
 * cambio algo con todo el dibujo (fondo, sombras, ventanas, barra) dentro de ella: sale lo mismo que recomponiendo entero. No vale
 * dentro de un bufer propio (fb_target_begin: ahi las coordenadas no son las de la pantalla) */
static int zona_on, zona_fallo; static int32_t zona_x0, zona_y0, zona_x1, zona_y1;
static int tg_on;
/* SOMA_947_VENTANA_RECORTADA: el cuerpo de la ventana que se esta pintando. Mientras esta puesto, nada de lo que dibuje la aplicacion
 * sale de el, tampoco si quita su recorte (fb_reset_clip) o pide uno mas grande que la ventana. Es otro limite, aparte del de las
 * tapadas y de la zona: los tres valen a la vez. Tampoco vale dentro de un bufer propio (fb_target_begin) */
static int ven_on; static int32_t ven_x0, ven_y0, ven_x1, ven_y1;
static int zona_tiene(int32_t x, int32_t y) { return x >= zona_x0 && x < zona_x1 && y >= zona_y0 && y < zona_y1; }
/* SOMA_802_JUEGOTECA_PARCIAL: el recorte que se pidio, antes de meterlo en el limite. Quien guarda el recorte para devolverlo
 * despues (o apunta sus zonas de clic segun lo que se ve) usa este: asi, pintar solo un trozo de una ventana (con el limite en ese
 * trozo) deja sus zonas de clic igual que pintarla entera */
static int32_t clip_rx0, clip_ry0, clip_rx1 = FB_RES_FHD_W, clip_ry1 = FB_RES_FHD_H;
void fb_get_clip_logico(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1)
{
    if (!clip_lim_on && !zona_on && !ven_on) { fb_get_clip(x0, y0, x1, y1); return; }   /* SOMA_807: tambien con zona; SOMA_947: y en una ventana */
    if (x0) *x0 = clip_rx0;
    if (y0) *y0 = clip_ry0;
    if (x1) *x1 = clip_rx1;
    if (y1) *y1 = clip_ry1;
}
void fb_clip_limite(int32_t x, int32_t y, int32_t w, int32_t h)
{
    clip_lim_on = 1; clip_lx0 = x; clip_ly0 = y; clip_lx1 = x + w; clip_ly1 = y + h;
    fb_reset_clip();
}
void fb_clip_sin_limite(void) { clip_lim_on = 0; fb_reset_clip(); }
static void clip_al_limite(void)
{
    clip_rx0 = clip_x0; clip_ry0 = clip_y0; clip_rx1 = clip_x1; clip_ry1 = clip_y1;   /* SOMA_802 */
    if (clip_lim_on) {
        if (clip_x0 < clip_lx0) clip_x0 = clip_lx0;
        if (clip_y0 < clip_ly0) clip_y0 = clip_ly0;
        if (clip_x1 > clip_lx1) clip_x1 = clip_lx1;
        if (clip_y1 > clip_ly1) clip_y1 = clip_ly1;
    }
    if (ven_on && !tg_on) {                                           /* SOMA_947_VENTANA_RECORTADA */
        if (clip_x0 < ven_x0) clip_x0 = ven_x0;
        if (clip_y0 < ven_y0) clip_y0 = ven_y0;
        if (clip_x1 > ven_x1) clip_x1 = ven_x1;
        if (clip_y1 > ven_y1) clip_y1 = ven_y1;
    }
    if (zona_on && !tg_on) {                                          /* SOMA_807 */
        if (clip_x0 < zona_x0) clip_x0 = zona_x0;
        if (clip_y0 < zona_y0) clip_y0 = zona_y0;
        if (clip_x1 > zona_x1) clip_x1 = zona_x1;
        if (clip_y1 > zona_y1) clip_y1 = zona_y1;
    }
    if (clip_x1 < clip_x0) clip_x1 = clip_x0;
    if (clip_y1 < clip_y0) clip_y1 = clip_y0;
}
void fb_clip_ventana(int32_t x, int32_t y, int32_t w, int32_t h) { ven_on = 1; ven_x0 = x; ven_y0 = y; ven_x1 = x + w; ven_y1 = y + h; fb_reset_clip(); }   /* SOMA_947 */
void fb_clip_ventana_quita(void) { ven_on = 0; fb_reset_clip(); }
void fb_zona(int32_t x, int32_t y, int32_t w, int32_t h) { zona_on = 1; zona_fallo = 0; zona_x0 = x; zona_y0 = y; zona_x1 = x + w; zona_y1 = y + h; fb_reset_clip(); }
void fb_zona_quita(void) { zona_on = 0; fb_reset_clip(); }
int  fb_zona_fallo(void) { return zona_fallo; }                       /* 1: algo no se pudo hacer solo en la zona (hay que entera) */
int  fb_zona_rect(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1) { if (!zona_on) return 0; *x0 = zona_x0; *y0 = zona_y0; *x1 = zona_x1; *y1 = zona_y1; return 1; }
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (w <= 0 || h <= 0) {
        clip_x0 = clip_x1 = clip_y0 = clip_y1 = 0;
        clip_rx0 = clip_rx1 = clip_ry0 = clip_ry1 = 0;               /* SOMA_802 */
        return;
    }
    clip_x0 = (x < 0) ? 0 : x;
    clip_y0 = (y < 0) ? 0 : y;
    clip_x1 = (x + w > (int32_t)fb_cur_w) ? (int32_t)fb_cur_w : (x + w);
    clip_y1 = (y + h > (int32_t)fb_cur_h) ? (int32_t)fb_cur_h : (y + h);
    clip_al_limite();
}

void fb_get_clip(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1)
{
    if (x0) *x0 = clip_x0;
    if (y0) *y0 = clip_y0;
    if (x1) *x1 = clip_x1;
    if (y1) *y1 = clip_y1;
}

void fb_reset_clip(void)
{
    clip_x0 = 0;
    clip_y0 = 0;
    clip_x1 = (int32_t)fb_cur_w;
    clip_y1 = (int32_t)fb_cur_h;
    clip_al_limite();
}

static inline int clip_rect(int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    if (*w <= 0 || *h <= 0) return 0;
    int32_t x0 = *x;
    int32_t y0 = *y;
    int32_t x1 = x0 + *w;
    int32_t y1 = y0 + *h;

    if (x0 < clip_x0) x0 = clip_x0;
    if (y0 < clip_y0) y0 = clip_y0;
    if (x1 > clip_x1) x1 = clip_x1;
    if (y1 > clip_y1) y1 = clip_y1;

    if (x0 >= x1 || y0 >= y1) return 0;

    *x = x0;
    *y = y0;
    *w = x1 - x0;
    *h = y1 - y0;
    return 1;
}

/* SOMA_PARCHE_012_RENDER: lo que se dibuja cada fotograma se registra en DOS listas:
 *   dirty_rects : lo que fb_present debe copiar a la VRAM (se vacia al presentar)
 *   drawn_rects : todo lo que ya no es color de fondo en el backbuffer desde el ultimo fb_clear;
 *                 fb_clear_changed() borra solo esto en vez de los 8,3 MB de la pantalla entera. */
static struct fb_dirty_rect drawn_rects[FB_MAX_DIRTY_RECTS];
static int drawn_count = 0;
static int drawn_valid = 0;          /* 1 = el backbuffer es drawn_bg salvo lo listado en drawn_rects */
static uint32_t *capa_px, capa_w, capa_h; static int capa_base;   /* SOMA_1606_CAPA_ARRASTRE: fb_capa_guarda, mas abajo */
static uint32_t drawn_bg = 0;

static void rect_add(struct fb_dirty_rect *list, int *count, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    /* Intentar fusionar con rectángulos existentes que solapen */
    for (int i = 0; i < *count; ++i) {
        if (x0 <= list[i].x1 && x1 >= list[i].x0 &&
            y0 <= list[i].y1 && y1 >= list[i].y0) {
            {   /* SOMA_209: si fundirlos crea un rectangulo mucho mayor que los dos juntos (una ventana y el orbe que apenas se
                 * tocan daban media pantalla), se dejan separados; que se solapen no hace dano. 'Mucho mayor' = el hueco que
                 * sobraria supera 1/8 del rectangulo fundido. */
                int32_t ux0 = x0 < list[i].x0 ? x0 : list[i].x0, uy0 = y0 < list[i].y0 ? y0 : list[i].y0;
                int32_t ux1 = x1 > list[i].x1 ? x1 : list[i].x1, uy1 = y1 > list[i].y1 ? y1 : list[i].y1;
                int32_t ix0 = x0 > list[i].x0 ? x0 : list[i].x0, iy0 = y0 > list[i].y0 ? y0 : list[i].y0;
                int32_t ix1 = x1 < list[i].x1 ? x1 : list[i].x1, iy1 = y1 < list[i].y1 ? y1 : list[i].y1;
                int64_t in = (ix1 > ix0 && iy1 > iy0) ? (int64_t)(ix1 - ix0) * (iy1 - iy0) : 0;
                int64_t un = (int64_t)(ux1 - ux0) * (uy1 - uy0);
                int64_t sm = (int64_t)(x1 - x0) * (y1 - y0) + (int64_t)(list[i].x1 - list[i].x0) * (list[i].y1 - list[i].y0) - in;
                if (un - sm > un / 8 && un - sm > 4096 && *count < FB_MAX_DIRTY_RECTS) continue;   /* sobra demasiado: separados */
            }
            if (x0 < list[i].x0) list[i].x0 = x0;
            if (y0 < list[i].y0) list[i].y0 = y0;
            if (x1 > list[i].x1) list[i].x1 = x1;
            if (y1 > list[i].y1) list[i].y1 = y1;
            return;
        }
    }

    if (*count < FB_MAX_DIRTY_RECTS) {
        list[*count].x0 = x0;
        list[*count].y0 = y0;
        list[*count].x1 = x1;
        list[*count].y1 = y1;
        (*count)++;
    } else {
        /* SOMA_209: lista llena. Se fusiona con el rectangulo que menos crece (antes siempre con el 0, que con los iconos del
         * escritorio a la vista acababa abarcando la pantalla entera y obligaba a borrarla y volcarla en cada fotograma). */
        int best = 0; int64_t bestg = -1;
        for (int i = 0; i < *count; ++i) {
            int32_t ux0 = x0 < list[i].x0 ? x0 : list[i].x0, uy0 = y0 < list[i].y0 ? y0 : list[i].y0;
            int32_t ux1 = x1 > list[i].x1 ? x1 : list[i].x1, uy1 = y1 > list[i].y1 ? y1 : list[i].y1;
            int64_t g = (int64_t)(ux1 - ux0) * (uy1 - uy0) - (int64_t)(list[i].x1 - list[i].x0) * (list[i].y1 - list[i].y0);
            if (bestg < 0 || g < bestg) { bestg = g; best = i; }
        }
        if (x0 < list[best].x0) list[best].x0 = x0;
        if (y0 < list[best].y0) list[best].y0 = y0;
        if (x1 > list[best].x1) list[best].x1 = x1;
        if (y1 > list[best].y1) list[best].y1 = y1;
    }
}

#ifdef SOMA_WEBSVC
/* SOMA_1132_FIRMA (fb.h) */
int fb_firma; static uint64_t *ff_t; static int ff_cols; static int32_t ff_y0; static uint64_t ff_g[13], ff_ult; static int ff_n;      /* ff_g: los grupos abiertos */
#define FF_K1 0x9E3779B97F4A7C15ull
#define FF_K2 0xD6E8FEB86659FD93ull
static inline uint64_t ff_mez(uint64_t h, uint64_t v) { h = (h ^ v) * FF_K1; return h ^ (h >> 32); }
uint64_t fb_firma_de(uint64_t h, const void *d, size_t n)
{
    const uint8_t *p = (const uint8_t *)d; uint64_t a = h ^ FF_K1, b = h + FF_K2, v[2];
    for (; n >= 16; n -= 16, p += 16) { memcpy(v, p, 16); a = (a ^ v[0]) * FF_K1; a ^= a >> 29; b = (b ^ v[1]) * FF_K2; b ^= b >> 31; }
    if (n) { v[0] = v[1] = 0; memcpy(v, p, n); a = (a ^ v[0]) * FF_K1; b = (b ^ v[1]) * FF_K2; }
    return ff_mez(a, b ^ (b >> 32));
}
void fb_firma_pon(uint64_t *t, int cols, int32_t y0) { fb_firma = t != 0; ff_t = t; ff_cols = cols; ff_y0 = y0; ff_n = 0; ff_ult = 0; }
uint64_t fb_firma_grupo(void) { return ff_ult; }
/* [x0, x1) x [y0, y1) en puntos de la tabla t, que empieza en el cuadro (c0, f0) */
static void ff_marca(uint64_t *t, int c0, int f0, int cols, int filas, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint64_t que)
{
    const int k0 = x0 / FF_W > c0 ? x0 / FF_W : c0, k1 = (x1 - 1) / FF_W, k9 = k1 < c0 + cols ? k1 : c0 + cols - 1, g9 = (y1 - 1) / FF_H < f0 + filas ? (y1 - 1) / FF_H : f0 + filas - 1;
    for (int f = y0 / FF_H > f0 ? y0 / FF_H : f0; f <= g9; f++) {
        const int32_t a = y0 > f * FF_H ? y0 - f * FF_H : 0, b = y1 < (f + 1) * FF_H ? y1 - f * FF_H : FF_H; uint64_t *q = t + (size_t)(f - f0) * (size_t)cols;
        for (int c = k0; c <= k9; c++) { const int32_t i = x0 > c * FF_W ? x0 - c * FF_W : 0, d = x1 < (c + 1) * FF_W ? x1 - c * FF_W : FF_W; q[c - c0] = ff_mez(q[c - c0], que + ((uint64_t)a << 24 | (uint64_t)b << 16 | (uint64_t)i << 8 | (uint64_t)d) * FF_K2); }
    }
}
/* SOMA_1306_FIGURAS: el grupo que se abra ahora se apunta ademas en g, por cuadros: el punto (0, 0) del grupo es el (dx, dy) del bufer de fuera. Asi un filtro sabe en que sitio ha
 * cambiado lo de dentro, y no solo que ha cambiado algo. Solo desde fuera de todo grupo: 0 = no se puede. Da en *y0 la fila del documento de la fila 0 del bufer */
static struct { uint64_t *g; int c0, f0, cols, filas; int32_t dx, dy; } ff_rj;
int fb_firma_rejilla(uint64_t *g, int c0, int f0, int cols, int filas, int32_t dx, int32_t dy, int32_t *y0)
{
    if (ff_n) return 0;
    if (y0) *y0 = ff_y0;
    ff_rj.g = g; ff_rj.c0 = c0; ff_rj.f0 = f0; ff_rj.cols = cols; ff_rj.filas = filas; ff_rj.dx = dx; ff_rj.dy = dy + ff_y0; return 1;
}
void fb_firma_op(int32_t x, int32_t y, int32_t w, int32_t h, uint64_t que)
{
    int32_t x0 = x > clip_x0 ? x : clip_x0, y0 = y > clip_y0 ? y : clip_y0, x1 = x + w < clip_x1 ? x + w : clip_x1, y1 = y + h < clip_y1 ? y + h : clip_y1;
    if (x0 >= x1 || y0 >= y1) return;
    if (ff_n == 1 && ff_rj.g) {
        const int32_t X = x + ff_rj.dx, Y = y + ff_rj.dy, X0 = x0 + ff_rj.dx, Y0 = y0 + ff_rj.dy, X1 = x1 + ff_rj.dx, Y1 = y1 + ff_rj.dy;
        if (X1 > 0 && Y1 > 0) ff_marca(ff_rj.g, ff_rj.c0, ff_rj.f0, ff_rj.cols, ff_rj.filas, X0 > 0 ? X0 : 0, Y0 > 0 ? Y0 : 0, X1, Y1, ff_mez(ff_mez(que, (uint64_t)(uint32_t)X << 32 | (uint32_t)Y), (uint64_t)(uint32_t)w << 32 | (uint32_t)h));
    }
    if (ff_n) { uint64_t g = ff_g[ff_n]; g = ff_mez(g, que); g = ff_mez(g, (uint64_t)(uint32_t)x << 32 | (uint32_t)y); g = ff_mez(g, (uint64_t)(uint32_t)w << 32 | (uint32_t)h); g = ff_mez(g, (uint64_t)(uint32_t)x0 << 32 | (uint32_t)y0); ff_g[ff_n] = ff_mez(g, (uint64_t)(uint32_t)x1 << 32 | (uint32_t)y1); return; }
    y += ff_y0; y0 += ff_y0; y1 += ff_y0; que = ff_mez(que, (uint64_t)(uint32_t)x << 32 | (uint32_t)y); que = ff_mez(que, (uint64_t)(uint32_t)w << 32 | (uint32_t)h);
    ff_marca(ff_t, 0, ff_y0 / FF_H, ff_cols, 1 << 20, x0, y0, x1, y1, que);
}
static uint64_t ff_px(uint64_t h, const uint32_t *p, int32_t w, int32_t n, int32_t paso) { if (w == paso) return fb_firma_de(h, p, (size_t)w * (size_t)n * 4u); for (int32_t i = 0; i < n; i++) h = fb_firma_de(h, p + (size_t)i * (size_t)paso, (size_t)w * 4u); return h; }
#define FIRMA(x, y, w, h, que) do { if (__builtin_expect(fb_firma, 0)) { fb_firma_op((int32_t)(x), (int32_t)(y), (int32_t)(w), (int32_t)(h), (que)); return; } } while (0)
#else
#define FIRMA(x, y, w, h, que) do { } while (0)
#endif
/* PARCHE 088: dibujar en un bufer propio con las primitivas de siempre (texto, lineas suavizadas...). Mientras dura, el
 * backbuffer, su tamano y el recorte son los del bufer; los rectangulos sucios se restauran al terminar. Solo hilo de la GUI. */
static uint32_t *tg_bb; static uint32_t tg_w, tg_h; static int32_t tg_c[4]; static int tg_dc, tg_dn, tg_on;
static struct fb_dirty_rect tg_dr[FB_MAX_DIRTY_RECTS], tg_dn_r[FB_MAX_DIRTY_RECTS];
int fb_target_on(void) { return tg_on; }   /* SOMA_526_CANVAS */
void fb_target_begin(uint32_t *buf, uint32_t w, uint32_t h)
{
    if (tg_on || !buf || !w || !h) return;
    tg_on = 1; tg_bb = fb_backbuffer; tg_w = fb_cur_w; tg_h = fb_cur_h;
    tg_c[0] = clip_x0; tg_c[1] = clip_y0; tg_c[2] = clip_x1; tg_c[3] = clip_y1;
    tg_dc = dirty_count; tg_dn = drawn_count; memcpy(tg_dr, dirty_rects, sizeof tg_dr); memcpy(tg_dn_r, drawn_rects, sizeof tg_dn_r);
    fb_backbuffer = buf; fb_cur_w = w; fb_cur_h = h;
    clip_x0 = 0; clip_y0 = 0; clip_x1 = (int32_t)w; clip_y1 = (int32_t)h;
    clip_rx0 = 0; clip_ry0 = 0; clip_rx1 = (int32_t)w; clip_ry1 = (int32_t)h;   /* SOMA_802 */
}
/* SOMA_502_TEMA: tema claro. Con fb_tema_pon(1) los colores de las primitivas (rellenos, bordes, lineas, texto) se pasan a su
 * version clara: se invierte la luminancia percibida conservando el tono (desplazando los tres canales a la vez), de modo que los fondos
 * oscuros pasan a claros, el texto claro a oscuro y los acentos a su tono mas profundo. Las imagenes (fb_blit*) no se tocan, ni
 * lo que se dibuja en un bufer propio (documentos, PDF, la pagina web aislada) ni las sombras oscuras muy translucidas. El
 * escritorio decide cuando esta puesto (gui.c: el escritorio y las aplicaciones que lo admiten; nunca los avisos flotantes). */
static int fb_tema;
void fb_tema_pon(int claro) { fb_tema = claro ? 1 : 0; }
int  fb_tema_puesto(void) { return fb_tema; }
static uint32_t tema_c(uint32_t c, int alfa);
uint32_t fb_tema_color(uint32_t c) { return tema_c(c, 0); }   /* SOMA_927_TEMA_BARRA */
static uint32_t tema_c(uint32_t c, int alfa)
{
    if (!fb_tema || tg_on) return c;
    uint32_t a = c & 0xFF000000u;
    int32_t r = (int32_t)((c >> 16) & 255u), g = (int32_t)((c >> 8) & 255u), b = (int32_t)(c & 255u);
    int32_t L = (r * 77 + g * 150 + b * 29) >> 8;                         /* luminancia percibida (un amarillo cuenta como claro) */
    if (alfa && a && a <= 0x60000000u && L < 48) return c;               /* sombras oscuras muy translucidas: se quedan */
    int32_t d = 16 + (255 - L) * 226 / 255 - L;
    r += d; g += d; b += d;
    if (r < 0) r = 0;
    if (g < 0) g = 0;
    if (b < 0) b = 0;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return a | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}
void fb_target_end(void)
{
    if (!tg_on) return;
    tg_on = 0; fb_backbuffer = tg_bb; fb_cur_w = tg_w; fb_cur_h = tg_h;
    clip_x0 = tg_c[0]; clip_y0 = tg_c[1]; clip_x1 = tg_c[2]; clip_y1 = tg_c[3];
    clip_rx0 = clip_x0; clip_ry0 = clip_y0; clip_rx1 = clip_x1; clip_ry1 = clip_y1;   /* SOMA_802 (dentro de un bufer no hay limite) */
    dirty_count = tg_dc; drawn_count = tg_dn; memcpy(dirty_rects, tg_dr, sizeof tg_dr); memcpy(drawn_rects, tg_dn_r, sizeof tg_dn_r);
}
#ifdef SOMA_WEBSVC
/* SOMA_202: en el proceso del navegador aislado (ring 3) no hay pantalla: las primitivas de dibujo de este archivo se usan solo
 * sobre la superficie que se fija con fb_target_begin(). */
void fb_offscreen_enable(void) { fb_active = 1; }
#endif
/* SOMA_804_CUERPO_AL_DIA: vigilar un rectangulo (el cuerpo de la ventana de arriba): cuenta cada dibujo que cae en el. No cuentan
 * lo que solo pide volver a volcar sin tocar el bufer (el puntero) ni las esquinas redondeadas (fb_cguard: el escritorio guarda
 * las de verdad). Con la cuenta quieta desde que la ventana se pinto, lo que hay en el bufer es lo que pinto */
static int32_t vg_x0, vg_y0, vg_x1, vg_y1; static int vg_on, vg_calla; static uint32_t vg_n;
void fb_vigila(int32_t x, int32_t y, int32_t w, int32_t h) { vg_on = w > 0 && h > 0; vg_x0 = x; vg_y0 = y; vg_x1 = x + w; vg_y1 = y + h; vg_n++; }
uint32_t fb_vigila_cuenta(void) { return vg_n; }
void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (w <= 0 || h <= 0) return;
    if (vg_on && !vg_calla && !tg_on && x < vg_x1 && x + w > vg_x0 && y < vg_y1 && y + h > vg_y0) vg_n++;   /* SOMA_804 */
    if (fb_otro_hilo()) return;                                       /* SOMA_640_GITHUB: lo de otro hilo no se presenta encima */
    int32_t x0 = (x < 0) ? 0 : x;
    int32_t y0 = (y < 0) ? 0 : y;
    int32_t x1 = x + w;
    int32_t y1 = y + h;
    if (x1 > (int32_t)fb_cur_w) x1 = (int32_t)fb_cur_w;
    if (y1 > (int32_t)fb_cur_h) y1 = (int32_t)fb_cur_h;
    if (x0 >= x1 || y0 >= y1) return;

    rect_add(dirty_rects, &dirty_count, x0, y0, x1, y1);
    rect_add(drawn_rects, &drawn_count, x0, y0, x1, y1);
}

/* Transferencias en ráfaga alineadas de 64 bits */
/* SOMA_1635_DIBUJO_SIMD: las mezclas, de 4 en 4 u 8 en 8 puntos si se puede ahora (fb_simd.h dice cuando); 0 = los bucles de aqui */
const struct fb_simd *fb_simd;
static inline const struct fb_simd *simd(void)
{
    const struct fb_simd *s = __atomic_load_n(&fb_simd, __ATOMIC_ACQUIRE);
    return s && s->proceso && *s->proceso ? 0 : s;
}

static inline void fast_fill_span(uint32_t *dst, uint32_t color, int32_t count)
{
    if (count <= 0) return;
    uint64_t c2 = ((uint64_t)color << 32) | (uint64_t)color;

    if (((uintptr_t)dst & 7) != 0) {
        *dst++ = color;
        count--;
    }

    size_t qwords = (size_t)count / 2;
    if (qwords > 0) {
#if defined(__x86_64__)
        __asm__ volatile (
            "cld\n\t"
            "rep stosq"
            : "+D"(dst), "+c"(qwords)
            : "a"(c2)
            : "memory"
        );
#else
        uint64_t *d64 = (uint64_t *)dst;
        while (qwords >= 4) {
            d64[0] = c2; d64[1] = c2; d64[2] = c2; d64[3] = c2;
            d64 += 4; qwords -= 4;
        }
        while (qwords--) *d64++ = c2;
        dst = (uint32_t *)d64;
#endif
    }
    if (count & 1) {
        *dst = color;
    }
}

static inline void fast_copy_span(volatile uint32_t *dst, const uint32_t *src, int32_t count)
{
    if (count <= 0) return;

    if (((uintptr_t)dst & 7) == ((uintptr_t)src & 7)) {
        if (((uintptr_t)dst & 7) != 0) {
            *dst++ = *src++;
            count--;
        }
        size_t qwords = (size_t)count / 2;
        if (qwords > 0) {
#if defined(__x86_64__)
            __asm__ volatile (
                "cld\n\t"
                "rep movsq"
                : "+D"(dst), "+S"(src), "+c"(qwords)
                :
                : "memory"
            );
#else
            volatile uint64_t *d64 = (volatile uint64_t *)dst;
            const uint64_t *s64 = (const uint64_t *)src;
            while (qwords >= 4) {
                d64[0] = s64[0]; d64[1] = s64[1]; d64[2] = s64[2]; d64[3] = s64[3];
                d64 += 4; s64 += 4; qwords -= 4;
            }
            while (qwords--) *d64++ = *s64++;
            dst = (volatile uint32_t *)d64;
            src = (const uint32_t *)s64;
#endif
        }
        if (count & 1) {
            *dst = *src;
        }
    } else {
        while (count--) *dst++ = *src++;
    }
}

static void cg_res_al_dia(void);                 /* SOMA_807 */
static void fb_cguard_present(void);
static void fb_cguard_drop(void);
/* Presentación a VRAM con superposición de cursor */
/* PARCHE 082: volcado de un rectangulo grande repartido por filas entre los nucleos (sobre todo la conversion a 16 bits de la Pi 5) */
struct fb_rows_job { int32_t x0, y0, w, h; };
/* ================================================================== SOMA_601_ACCESIBILIDAD: filtro de color y lupa
 * Se aplican al volcar a la pantalla (el backbuffer no cambia): todo lo que dibuja cualquier aplicacion sale con el filtro.
 * 0 normal, 1 alto contraste, 2 colores invertidos, 3 escala de grises. La lupa amplia (2x..6x) lo que hay alrededor del puntero en
 * un recuadro que le sigue. */
static volatile int fb_acc_filtro, fb_acc_lupa;
static int32_t fb_lupa_x0, fb_lupa_y0, fb_lupa_x1, fb_lupa_y1;   /* donde se pinto la lupa (pantalla) */
static int fb_lupa_pintada;
void fb_acc_pon(int filtro, int lupa)
{
    int f = filtro < 0 || filtro > 3 ? 0 : filtro;
    if (f != fb_acc_filtro) { fb_acc_filtro = f; fb_damage(0, 0, (int32_t)fb_cur_w, (int32_t)fb_cur_h); }   /* toda la pantalla con el filtro nuevo */
    fb_acc_lupa = lupa < 2 ? 0 : lupa > 6 ? 6 : lupa;
}
int fb_acc_filtro_de(void) { return fb_acc_filtro; }
int fb_acc_lupa_de(void) { return fb_acc_lupa; }
static inline uint32_t acc_px(uint32_t c)
{
    uint32_t r = (c >> 16) & 255u, g = (c >> 8) & 255u, b = c & 255u;
    switch (fb_acc_filtro) {
    case 1: {                                                    /* contraste: estira la curva alrededor del gris medio y satura */
        uint32_t l = (r * 77u + g * 150u + b * 29u) >> 8;
        int32_t v[3] = { (int32_t)r, (int32_t)g, (int32_t)b };
        for (int i = 0; i < 3; i++) { int32_t x = ((v[i] - 128) * 5) / 2 + 128 + (((int32_t)l - 128) / 2); v[i] = x < 0 ? 0 : x > 255 ? 255 : x; }
        return (c & 0xFF000000u) | ((uint32_t)v[0] << 16) | ((uint32_t)v[1] << 8) | (uint32_t)v[2];
    }
    case 2: return (c & 0xFF000000u) | (~c & 0xFFFFFFu);
    case 3: { uint32_t l = (r * 77u + g * 150u + b * 29u) >> 8; return (c & 0xFF000000u) | (l << 16) | (l << 8) | l; }
    default: return c;
    }
}
/* una linea logica (sin escalar) a la pantalla, con el filtro */
static void acc_span(int32_t x, int32_t y, const uint32_t *src, int32_t n)
{
    uint32_t t[256];
    while (n > 0) {
        int32_t k = n > 256 ? 256 : n;
        for (int32_t i = 0; i < k; i++) t[i] = acc_px(src[i]);
#if defined(__x86_64__)
        if (!FB_HW_NATIVE()) fb_hw_put_span(x, y, t, k);
        else
#endif
        { uint32_t off = (uint32_t)(y * (int32_t)fb_cur_w + x); fast_copy_span(fb_vram + off, t, k); FB_SYNC(fb_vram + off, (size_t)k * 4); }
        x += k; src += k; n -= k;
    }
}
static void fb_rows_part(int idx, int n, void *arg)
{
    struct fb_rows_job *j = (struct fb_rows_job *)arg;
    int32_t a = (int32_t)((int64_t)j->h * idx / n), b = (int32_t)((int64_t)j->h * (idx + 1) / n);
    for (int32_t r = a; r < b; ++r) {
        uint32_t off = (uint32_t)((j->y0 + r) * fb_cur_w + j->x0);
        if (fb_acc_filtro) { acc_span(j->x0, j->y0 + r, fb_backbuffer + off, j->w); continue; }   /* SOMA_601 */
        if (!FB_HW_NATIVE()) { fb_hw_put_span(j->x0, j->y0 + r, fb_backbuffer + off, j->w); continue; }
        fast_copy_span(fb_vram + off, fb_backbuffer + off, j->w);
        FB_SYNC(fb_vram + off, (size_t)j->w * 4);
    }
}
static uint64_t fb_par_rects;
uint64_t fb_parallel_rects(void) { return fb_par_rects; }

/* ================================================================== PARCHE 085: ventanas translucidas
 * La ventana activa se repinta sola muchas veces (cada app dibuja directamente en el backbuffer). Para mezclarla con lo que tiene debajo
 * sin "desteñir" lo ya mezclado se guardan dos capas del tamano de la ventana (SOMA_1636_CAPAS_JUSTAS; antes, de la pantalla: 16 MiB a 1920x1080): lo que habia debajo (tr_under, capturado justo antes de
 * dibujar la ventana) y el ultimo resultado mezclado (tr_last). En cada fb_present, dentro de la ventana y de los rectangulos sucios, un
 * pixel distinto de tr_last es nuevo (lo acaba de pintar la app): se mezcla con tr_under y se apunta en tr_last; uno igual ya estaba
 * mezclado y se deja. Las zonas excluidas (menus emergentes) quedan opacas. */
static uint32_t *tr_under, *tr_last; static uint32_t tr_cap;
static int32_t tr_x, tr_y, tr_w, tr_h; static uint32_t tr_alpha = 255; static int tr_fresh;
/* SOMA_808_MEZCLA_JUSTA: lo recien pintado de la ventana translucida (lo recompuesto en una zona, SOMA_807; lo que se pinta ella
 * sola): al volcar se mezcla siempre. El resto de lo sucio, solo donde el valor cambio desde la ultima mezcla (lo que no se repinto ya
 * esta mezclado), y ahi un punto recien pintado que coincidiera con lo ya mezclado se quedaba sin mezclar. Sin solapes: cada punto se
 * mezcla una vez. Si no caben, tr_fz_lleno (el escritorio recompone entero en el latido siguiente) */
#define TR_FZ_MAX 24
struct tr_r { int32_t x0, y0, x1, y1; };
static struct tr_r tr_fzl[TR_FZ_MAX]; static int tr_fzn, tr_fz_lleno, tr_forzar;
static void tr_fz_pon(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    if (x0 < tr_x) x0 = tr_x;
    if (y0 < tr_y) y0 = tr_y;
    if (x1 > tr_x + tr_w) x1 = tr_x + tr_w;
    if (y1 > tr_y + tr_h) y1 = tr_y + tr_h;
    if (x0 >= x1 || y0 >= y1 || tr_fz_lleno) return;
    struct tr_r q[TR_FZ_MAX * 4 + 4]; int nq = 1; q[0] = (struct tr_r){ x0, y0, x1, y1 };
    for (int e = 0; e < tr_fzn && nq > 0; ++e) {                      /* menos lo que ya esta */
        struct tr_r t = tr_fzl[e], o[TR_FZ_MAX * 4 + 4]; int m = 0;
        for (int i = 0; i < nq; ++i) {
            struct tr_r r = q[i];
            if (t.x1 <= r.x0 || t.x0 >= r.x1 || t.y1 <= r.y0 || t.y0 >= r.y1) { if (m < TR_FZ_MAX * 4 + 4) o[m++] = r; else { tr_fz_lleno = 1; return; } continue; }
            int32_t my0 = t.y0 > r.y0 ? t.y0 : r.y0, my1 = t.y1 < r.y1 ? t.y1 : r.y1;
            struct tr_r p[4]; int k = 0;
            if (t.y0 > r.y0) p[k++] = (struct tr_r){ r.x0, r.y0, r.x1, t.y0 };
            if (t.y1 < r.y1) p[k++] = (struct tr_r){ r.x0, t.y1, r.x1, r.y1 };
            if (t.x0 > r.x0) p[k++] = (struct tr_r){ r.x0, my0, t.x0, my1 };
            if (t.x1 < r.x1) p[k++] = (struct tr_r){ t.x1, my0, r.x1, my1 };
            for (int j = 0; j < k; ++j) { if (m >= TR_FZ_MAX * 4 + 4) { tr_fz_lleno = 1; return; } o[m++] = p[j]; }
        }
        for (int i = 0; i < m; ++i) q[i] = o[i];
        nq = m;
    }
    if (tr_fzn + nq > TR_FZ_MAX) { tr_fz_lleno = 1; return; }
    for (int i = 0; i < nq; ++i) tr_fzl[tr_fzn++] = q[i];
}
/* 1 si queda apuntado (o no hace falta: opaca); 0 si no cabe (que el escritorio no de la ventana por mezclada bien) */
int fb_tr_fuerza(int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (tr_alpha >= 255 || !tr_under || !fb_backbuffer || w <= 0 || h <= 0) return 1;
    tr_fz_pon(x, y, x + w, y + h);
    return !tr_fz_lleno;
}
int fb_tr_fuerza_ok(void) { return !tr_fz_lleno; }
void fb_tr_no_cabe(void) { if (tr_alpha < 255 && tr_under) tr_fz_lleno = 1; }
static int32_t tr_ex_x, tr_ex_y, tr_ex_w, tr_ex_h;
/* SOMA_1636_CAPAS_JUSTAS: las dos capas, para una ventana de w x h, con un octavo de mas: al estirarla no se piden otra vez en cada fotograma.
 * Si sobra mas de la mitad (la ventana activa es ahora otra mas pequena), se cambian por unas justas */
static int tr_alloc(int32_t w, int32_t h)
{
    uint32_t need = (uint32_t)w * (uint32_t)h;
    if (tr_under && tr_cap >= need && (tr_cap <= 65536u || tr_cap / 2 <= need)) return 1;
    if (tr_under) kfree(tr_under);
    if (tr_last) kfree(tr_last);
    need += need / 8;
    { uint8_t ow = kheap_owner; kheap_owner = 2; tr_under = (uint32_t *)kmalloc((size_t)need * 4); tr_last = (uint32_t *)kmalloc((size_t)need * 4); kheap_owner = ow; }
    if (!tr_under || !tr_last) { if (tr_under) kfree(tr_under); if (tr_last) kfree(tr_last); tr_under = tr_last = 0; tr_cap = 0; return 0; }
    tr_cap = need;
    return 1;
}
static int tr_clip(int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    if (*x < 0) { *w += *x; *x = 0; }
    if (*y < 0) { *h += *y; *y = 0; }
    if (*x + *w > (int32_t)fb_cur_w) *w = (int32_t)fb_cur_w - *x;
    if (*y + *h > (int32_t)fb_cur_h) *h = (int32_t)fb_cur_h - *y;
    return *w > 0 && *h > 0;
}
static inline uint32_t tr_mix(uint32_t top, uint32_t under, uint32_t a)
{
    uint32_t ia = 255 - a;
    uint32_t rb = ((top & 0x00FF00FFu) * a + (under & 0x00FF00FFu) * ia + 0x00800080u) >> 8;
    uint32_t g = ((top & 0x0000FF00u) * a + (under & 0x0000FF00u) * ia + 0x00008000u) >> 8;
    return (rb & 0x00FF00FFu) | (g & 0x0000FF00u);
}
typedef void (*fb_rows_fn)(void *ctx, int32_t y0, int32_t y1);
static void fb_rows_run(fb_rows_fn fn, void *ctx, int32_t y0, int32_t y1, int64_t area);
/* SOMA_164D_T480S: copia de un rectangulo de la pantalla por filas (antes pixel a pixel), repartida si es grande */
struct cp_ctx { uint32_t *dst; uint32_t dst_stride, dst_x0; int32_t x, w, y0; };
static void copy_rows(void *c, int32_t y0, int32_t y1)
{
    struct cp_ctx *k = (struct cp_ctx *)c;
    for (int32_t y = y0; y < y1; y++)
        memcpy(k->dst + (uint32_t)(y - k->y0) * k->dst_stride + k->dst_x0, fb_backbuffer + (uint32_t)y * fb_cur_w + (uint32_t)k->x, (size_t)k->w * 4);
}
void fb_tr_begin(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t alpha)
{
    if (zona_on) {                                                    /* SOMA_807: solo lo de la zona, y se mezcla al volcar */
        uint32_t a = alpha > 255 ? 255 : alpha; int32_t x2 = x, y2 = y, w2 = w, h2 = h;
        if (a >= 255 || !fb_backbuffer || !tr_clip(&x2, &y2, &w2, &h2) || a != tr_alpha || x2 != tr_x || y2 != tr_y || w2 != tr_w || h2 != tr_h || !tr_under) { zona_fallo = 1; return; }
        int32_t zx0 = x2 > zona_x0 ? x2 : zona_x0, zy0 = y2 > zona_y0 ? y2 : zona_y0, zx1 = x2 + w2 < zona_x1 ? x2 + w2 : zona_x1, zy1 = y2 + h2 < zona_y1 ? y2 + h2 : zona_y1;
        if (zx1 <= zx0 || zy1 <= zy0) return;
        struct cp_ctx k = { tr_under + (uint32_t)(zy0 - tr_y) * (uint32_t)tr_w, (uint32_t)tr_w, (uint32_t)(zx0 - tr_x), zx0, zx1 - zx0, zy0 };   /* SOMA_1636 */
        fb_rows_run(copy_rows, &k, zy0, zy1, (int64_t)(zx1 - zx0) * (zy1 - zy0));
        tr_fz_pon(zx0, zy0, zx1, zy1);                                /* SOMA_808: se mezcla siempre al volcar */
        if (tr_fz_lleno) zona_fallo = 1;
        return;
    }
    tr_alpha = alpha > 255 ? 255 : alpha;
    if (tr_alpha >= 255 || !fb_backbuffer || !tr_clip(&x, &y, &w, &h) || !tr_alloc(w, h)) { tr_alpha = 255; return; }
    tr_x = x; tr_y = y; tr_w = w; tr_h = h; tr_fresh = 1;
    struct cp_ctx k = { tr_under, (uint32_t)w, 0, x, w, y };
    fb_rows_run(copy_rows, &k, y, y + h, (int64_t)w * h);
}
void fb_tr_off(void) { if (zona_on) { if (tr_alpha < 255) zona_fallo = 1; return; } tr_alpha = 255; }   /* SOMA_807: en una zona no cambia */
/* SOMA_802_JUEGOTECA_PARCIAL: 1 si la ventana activa es translucida. Su mezcla se hace en el propio bufer (y se recuerda lo ya
 * mezclado), asi que entonces no se pueden mover sus puntos de sitio: hay que pintarlos */
int fb_tr_activa(void) { return tr_alpha < 255 && tr_under && fb_backbuffer; }
/* SOMA_802_JUEGOTECA_PARCIAL: mueve lo pintado en un rectangulo dy filas (dy < 0: hacia arriba). Las filas que quedan sin nada
 * se dejan como estaban: quien lo llama las pinta. Para desplazar una lista sin volver a pintar lo que ya se ve */
void fb_mueve_v(int32_t x, int32_t y, int32_t w, int32_t h, int32_t dy)
{
    if (!fb_backbuffer || !dy) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > (int32_t)fb_cur_w) w = (int32_t)fb_cur_w - x;
    if (y + h > (int32_t)fb_cur_h) h = (int32_t)fb_cur_h - y;
    int32_t n = h - (dy < 0 ? -dy : dy);
    if (w <= 0 || n <= 0) return;
    uint32_t *t = fb_target();
    if (dy < 0) for (int32_t r = 0; r < n; r++) memcpy(t + (uint32_t)(y + r) * fb_cur_w + (uint32_t)x, t + (uint32_t)(y + r - dy) * fb_cur_w + (uint32_t)x, (size_t)w * 4);
    else for (int32_t r = n - 1; r >= 0; r--) memcpy(t + (uint32_t)(y + r + dy) * fb_cur_w + (uint32_t)x, t + (uint32_t)(y + r) * fb_cur_w + (uint32_t)x, (size_t)w * 4);
    fb_damage(x, y, w, h);
}
void fb_tr_release(void) { tr_alpha = 255; if (tr_under) kfree(tr_under); if (tr_last) kfree(tr_last); tr_under = tr_last = 0; tr_cap = 0; }   /* PARCHE 086 */
void fb_tr_exclude(int32_t x, int32_t y, int32_t w, int32_t h) { tr_ex_x = x; tr_ex_y = y; tr_ex_w = w; tr_ex_h = h; }
/* Mezcla inmediata de una ventana que no se volvera a pintar sola (las de detras): under = copia previa del rectangulo */
uint32_t *fb_rect_save(int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (!fb_backbuffer || !tr_clip(&x, &y, &w, &h)) return 0;
    uint32_t *b = (uint32_t *)kmalloc((size_t)w * h * 4); if (!b) return 0;
    struct cp_ctx k = { b, (uint32_t)w, 0, x, w, y };
    fb_rows_run(copy_rows, &k, y, y + h, (int64_t)w * h);
    return b;
}
/* SOMA_909_BARRA_GRUPOS: una miniatura (ow x oh) del rectangulo (x, y, w, h) de lo que hay en pantalla, sin copiarlo entero: cada
 * punto es la media de 2x2 muestras. Para la vista previa de la barra: 220x138 son 30.000 puntos (unas 120.000 lecturas). 0 = no hay
 * pantalla o el rectangulo se sale */
int fb_rect_mini(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t *out, int32_t ow, int32_t oh)
{
    if (!fb_backbuffer || !out || ow <= 0 || oh <= 0 || w < ow || h < oh || x < 0 || y < 0 || x + w > (int32_t)fb_cur_w || y + h > (int32_t)fb_cur_h) return 0;
    for (int32_t j = 0; j < oh; j++) {
        uint32_t y0 = (uint32_t)(y + (int32_t)(((int64_t)j * 2 + 0) * h / (2 * oh))), y1 = (uint32_t)(y + (int32_t)(((int64_t)j * 2 + 1) * h / (2 * oh)));
        const uint32_t *f0 = fb_backbuffer + y0 * fb_cur_w, *f1 = fb_backbuffer + y1 * fb_cur_w;
        for (int32_t i = 0; i < ow; i++) {
            uint32_t x0 = (uint32_t)(x + (int32_t)(((int64_t)i * 2) * w / (2 * ow))), x1 = (uint32_t)(x + (int32_t)(((int64_t)i * 2 + 1) * w / (2 * ow)));
            uint32_t a = f0[x0], b = f0[x1], c = f1[x0], d = f1[x1];
            uint32_t rb = ((a & 0xFF00FFu) + (b & 0xFF00FFu) + (c & 0xFF00FFu) + (d & 0xFF00FFu) + 0x00020002u) >> 2 & 0xFF00FFu;
            uint32_t g = ((a & 0x00FF00u) + (b & 0x00FF00u) + (c & 0x00FF00u) + (d & 0x00FF00u) + 0x00000200u) >> 2 & 0x00FF00u;
            out[j * ow + i] = rb | g;
        }
    }
    return 1;
}
void fb_rect_blend_saved(uint32_t *saved, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t alpha)
{
    if (!saved) return;
    if (fb_backbuffer && alpha < 255 && tr_clip(&x, &y, &w, &h)) {
        const struct fb_simd *v = zona_on ? 0 : simd();                  /* SOMA_1635 */
        for (int32_t r = 0; r < h; r++) {
            if (v) { uint32_t *d = fb_backbuffer + (uint32_t)(y + r) * fb_cur_w + (uint32_t)x; v->mezcla(d, d, saved + r * w, w, alpha); continue; }
            for (int32_t c = 0; c < w; c++) {
                if (zona_on && !zona_tiene(x + c, y + r)) continue;     /* SOMA_807: fuera de la zona ya esta mezclado */
                uint32_t o = (uint32_t)(y + r) * fb_cur_w + (uint32_t)(x + c); fb_backbuffer[o] = tr_mix(fb_backbuffer[o], saved[r * w + c], alpha);
            }
        }
    }
    kfree(saved);
}
/* SOMA_567_PANEL_SUAVE: pinta la mezcla de dos copias del mismo rectangulo (de = alfa 0, a = alfa 255) sin liberarlas: el fundido
 * del final de una animacion. El rectangulo tiene que estar entero dentro de la pantalla (si no, no hace nada). */
void fb_mezcla_rect(int32_t x, int32_t y, int32_t w, int32_t h, const uint32_t *de, const uint32_t *a, uint32_t alfa)
{
    if (!fb_backbuffer || !de || !a || w <= 0 || h <= 0 || x < 0 || y < 0 || (uint32_t)(x + w) > fb_cur_w || (uint32_t)(y + h) > fb_cur_h) return;
    if (alfa > 255) alfa = 255;
    const struct fb_simd *v = simd();                                     /* SOMA_1635 */
    for (int32_t r = 0; r < h; r++) {
        uint32_t *d = fb_backbuffer + (uint32_t)(y + r) * fb_cur_w + (uint32_t)x;
        const uint32_t *pa = a + (uint32_t)r * (uint32_t)w, *pd = de + (uint32_t)r * (uint32_t)w;
        if (v) { v->mezcla(d, pa, pd, w, alfa); continue; }
        for (int32_t c = 0; c < w; c++) d[c] = tr_mix(pa[c], pd[c], alfa);
    }
    fb_damage(x, y, w, h);
}
static void tr_process_rect(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    if (x0 < tr_x) x0 = tr_x;
    if (y0 < tr_y) y0 = tr_y;
    if (x1 > tr_x + tr_w) x1 = tr_x + tr_w;
    if (y1 > tr_y + tr_h) y1 = tr_y + tr_h;
    if (x0 >= x1 || y0 >= y1) return;
    uint32_t a = tr_alpha; const struct fb_simd *v = simd();
    for (int32_t y = y0; y < y1; y++) {
        int ey = tr_ex_w > 0 && y >= tr_ex_y && y < tr_ex_y + tr_ex_h;
        uint32_t o = (uint32_t)y * fb_cur_w, *ul = tr_last + (uint32_t)(y - tr_y) * (uint32_t)tr_w; const uint32_t *de = tr_under + (uint32_t)(y - tr_y) * (uint32_t)tr_w;   /* SOMA_1636: su fila en las capas */
        if (v && !ey) { v->translucida(fb_backbuffer + o + x0, ul + (x0 - tr_x), de + (x0 - tr_x), x1 - x0, a, tr_fresh || tr_forzar); continue; }   /* SOMA_1635 */
        for (int32_t x = x0; x < x1; x++) {
            uint32_t c = fb_backbuffer[o + (uint32_t)x];
            if (!tr_fresh && !tr_forzar && c == ul[x - tr_x]) continue;   /* SOMA_808: lo apuntado, siempre */
            if (ey && x >= tr_ex_x && x < tr_ex_x + tr_ex_w) { ul[x - tr_x] = c; continue; }
            uint32_t m = tr_mix(c, de[x - tr_x], a);
            fb_backbuffer[o + (uint32_t)x] = m; ul[x - tr_x] = m;
        }
    }
}
/* SOMA_164B_T480S: la mezcla de la ventana translucida por franjas de filas entre los nucleos (cada pixel es independiente) */
struct tr_job { int32_t x0, y0, x1, y1; };
static void tr_rows_part(int idx, int n, void *arg)
{
    struct tr_job *j = (struct tr_job *)arg;
    int32_t h = j->y1 - j->y0;
    tr_process_rect(j->x0, j->y0 + (int32_t)((int64_t)h * idx / n), j->x1, j->y0 + (int32_t)((int64_t)h * (idx + 1) / n));
}
static void tr_process_rect_par(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    if ((int64_t)(x1 - x0) * (y1 - y0) >= 32768 && smp_cpus() > 1) { struct tr_job j = { x0, y0, x1, y1 }; smp_parallel(tr_rows_part, &j); }
    else tr_process_rect(x0, y0, x1, y1);
}
static void tr_present(void)
{
    if (tr_alpha >= 255 || !tr_under || !fb_backbuffer) return;
    if (tr_fresh) { tr_process_rect_par(tr_x, tr_y, tr_x + tr_w, tr_y + tr_h); fb_damage(tr_x, tr_y, tr_w, tr_h); tr_fresh = 0; }
    else {
        tr_forzar = 1;                                                /* SOMA_808: primero lo recien pintado (queda con tr_last al dia) */
        for (int i = 0; i < tr_fzn; i++) tr_process_rect_par(tr_fzl[i].x0, tr_fzl[i].y0, tr_fzl[i].x1, tr_fzl[i].y1);
        tr_forzar = 0;
        for (int i = 0; i < dirty_count; i++) tr_process_rect_par(dirty_rects[i].x0, dirty_rects[i].y0, dirty_rects[i].x1, dirty_rects[i].y1);
    }
    tr_ex_w = 0; tr_fzn = 0; tr_fz_lleno = 0;                         /* SOMA_807 / SOMA_808 */
}

/* PARCHE 089: datos para el Monitor del sistema */
static uint64_t fb_presents;
#ifndef SOMA_WEBSVC
__attribute__((unused)) static const char *sal_nombre(void);                                 /* SOMA_1603_VIRTIO_GPU: el controlador con salida propia, si es el que lleva la pantalla */
#endif
void fb_get_info(struct fb_info *o)
{
    memset(o, 0, sizeof *o);
    o->w = fb_cur_w; o->h = fb_cur_h;
    o->bpp = fb_hw_bpp ? fb_hw_bpp : 32; o->pitch = fb_hw_pitch ? fb_hw_pitch : fb_cur_w * 4;
    o->phys = (uint64_t)(uintptr_t)fb_vram; o->backbuffer_bytes = fb_bb_bytes; o->presents = fb_presents; o->active = fb_active;
    o->tr_bytes = (uint64_t)tr_cap * 8u;
#ifdef __aarch64__
    o->driver = "VideoCore (buzon de la Pi)";
#else
#ifndef SOMA_WEBSVC
    if (sal_nombre()) { o->driver = sal_nombre(); return; }           /* SOMA_1603_VIRTIO_GPU */
#endif
    if (fb_fw_mode) { o->driver = bootinfo_efi() ? "Firmware UEFI GOP (framebuffer lineal)" : "Firmware VBE (framebuffer lineal)"; o->phys = bootfb_get()->addr; }
    else { uint16_t id = bga_read(BGA_REG_ID); o->driver = (id & 0xFFF0) == 0xB0C0 ? "Bochs VBE (BGA)" : "VGA"; o->hw_id = id; o->phys = fb_phys_base; }
#endif
}

uint64_t fb_dirty_px; uint32_t fb_dirty_n;
#if defined(__x86_64__)
/* ---- SOMA_225_AJUSTES: volcado escalado ---- */
static inline uint32_t sc_lerp(uint32_t a, uint32_t b, uint32_t w)       /* w 0..256 */
{
    uint32_t iw = 256u - w;
    uint32_t rb = (((a & 0xFF00FFu) * iw + (b & 0xFF00FFu) * w) >> 8) & 0xFF00FFu;
    uint32_t g  = (((a & 0x00FF00u) * iw + (b & 0x00FF00u) * w) >> 8) & 0x00FF00u;
    return rb | g;
}
static inline uint32_t sc_px(int32_t hx, int32_t hy)
{
    uint32_t xt = fb_sc_xt[hx], yt = fb_sc_yt[hy];
    uint32_t sx = xt >> 8, wx = xt & 255u, sy = yt >> 8, wy = yt & 255u;
    uint32_t sx1 = sx + 1 < fb_cur_w ? sx + 1 : sx, sy1 = sy + 1 < fb_cur_h ? sy + 1 : sy;
    const uint32_t *r0 = fb_backbuffer + sy * fb_cur_w, *r1 = fb_backbuffer + sy1 * fb_cur_w;
    uint32_t top = wx ? sc_lerp(r0[sx], r0[sx1], wx) : r0[sx];
    if (!wy) return top;
    uint32_t bot = wx ? sc_lerp(r1[sx], r1[sx1], wx) : r1[sx];
    return sc_lerp(top, bot, wy);
}
static void sc_row(int32_t hy, int32_t hx0, int32_t hx1)
{
    uint32_t buf[256];
    int native = fb_hw_bpp == 32 && !fb_swap_rb();
    for (int32_t x = hx0; x < hx1; ) {
        int32_t n = hx1 - x; if (n > 256) n = 256;
        for (int32_t i = 0; i < n; i++) buf[i] = sc_px(x + i, hy);
        if (fb_acc_filtro) for (int32_t i = 0; i < n; i++) buf[i] = acc_px(buf[i]);   /* SOMA_601 */
        if (native) {
            volatile uint32_t *d = (volatile uint32_t *)((volatile uint8_t *)fb_vram + (uint64_t)hy * fb_hw_pitch) + x;
            fast_copy_span(d, buf, n);
        } else fb_hw_put_span(x, hy, buf, n);
        x += n;
    }
}
struct sc_job { int32_t x0, y0, x1, y1; };
static void sc_rows_part(int idx, int n, void *arg)
{
    struct sc_job *j = (struct sc_job *)arg;
    int32_t h = j->y1 - j->y0, a = j->y0 + (int32_t)((int64_t)h * idx / n), b = j->y0 + (int32_t)((int64_t)h * (idx + 1) / n);
    for (int32_t y = a; y < b; y++) sc_row(y, j->x0, j->x1);
}
static void sc_rect(int32_t x0, int32_t y0, int32_t x1, int32_t y1)   /* rectangulo logico -> pantalla */
{
    int32_t hx0 = (int32_t)((int64_t)x0 * fb_hw_w / fb_cur_w) - 1, hy0 = (int32_t)((int64_t)y0 * fb_hw_h / fb_cur_h) - 1;
    int32_t hx1 = (int32_t)(((int64_t)x1 * fb_hw_w + fb_cur_w - 1) / fb_cur_w) + 1, hy1 = (int32_t)(((int64_t)y1 * fb_hw_h + fb_cur_h - 1) / fb_cur_h) + 1;
    if (hx0 < 0) hx0 = 0;
    if (hy0 < 0) hy0 = 0;
    if (hx1 > (int32_t)fb_hw_w) hx1 = (int32_t)fb_hw_w;
    if (hy1 > (int32_t)fb_hw_h) hy1 = (int32_t)fb_hw_h;
    if (hx1 <= hx0 || hy1 <= hy0) return;
    fb_dirty_px += (uint64_t)((int64_t)(hx1 - hx0) * (hy1 - hy0));
    if ((int64_t)(hx1 - hx0) * (hy1 - hy0) >= 32768 && smp_cpus() > 1) {
        struct sc_job j = { hx0, hy0, hx1, hy1 };
        smp_parallel(sc_rows_part, &j);
        fb_par_rects++;
        return;
    }
    for (int32_t y = hy0; y < hy1; y++) sc_row(y, hx0, hx1);
}
static int32_t sc_cur_hx, sc_cur_hy;
static void lupa_pinta(int escalado, int32_t cx, int32_t cy);   /* SOMA_601 */
static void fb_barrido_antes(void);   /* SOMA_885_SIN_DESGARRO */
static void fb_barrido_despues(void); /* SOMA_903_MEDIR_VOLCADO */
static void fb_present_scaled(void)
{
    int32_t hx = (int32_t)((int64_t)(cursor_pos_x + cursor_hot_x) * fb_hw_w / fb_cur_w) - cursor_hot_x;
    int32_t hy = (int32_t)((int64_t)(cursor_pos_y + cursor_hot_y) * fb_hw_h / fb_cur_h) - cursor_hot_y;
    if (cursor_drawn_visible && (cursor_drawn_x != hx || cursor_drawn_y != hy || !cursor_visible)) {
        int32_t lx = (int32_t)((int64_t)cursor_drawn_x * fb_cur_w / fb_hw_w) - 2, ly = (int32_t)((int64_t)cursor_drawn_y * fb_cur_h / fb_hw_h) - 2;
        vg_calla++; fb_damage(lx, ly, cursor_overlay_w * (int32_t)fb_cur_w / (int32_t)fb_hw_w + 5, cursor_overlay_h * (int32_t)fb_cur_h / (int32_t)fb_hw_h + 5); vg_calla--;   /* SOMA_804: el puntero no toca el bufer */
    }
    if (dirty_count > 0) {
        fb_dirty_n++;
        fb_barrido_antes();                                   /* SOMA_885_SIN_DESGARRO */
        for (int i = 0; i < dirty_count; ++i) sc_rect(dirty_rects[i].x0, dirty_rects[i].y0, dirty_rects[i].x1, dirty_rects[i].y1);
        fb_barrido_despues();                                 /* SOMA_903_MEDIR_VOLCADO */
        dirty_count = 0;
    }
    if (fb_acc_lupa) lupa_pinta(1, hx + cursor_hot_x, hy + cursor_hot_y);   /* SOMA_601: la lupa, debajo del puntero */
    if (cursor_visible && cursor_overlay_img && cursor_overlay_w > 0 && cursor_overlay_h > 0) {
        int native = fb_hw_bpp == 32 && !fb_swap_rb();
        for (int32_t r = 0; r < cursor_overlay_h; ++r) {
            int32_t vy = hy + r;
            if (vy < 0 || vy >= (int32_t)fb_hw_h) continue;
            for (int32_t c = 0; c < cursor_overlay_w; ++c) {
                int32_t vx = hx + c;
                if (vx < 0 || vx >= (int32_t)fb_hw_w) continue;
                uint32_t fg = cursor_overlay_img[r * cursor_overlay_w + c];
                if ((fg >> 24) == 0) continue;
                uint32_t px = acc_px(fb_blend_color(sc_px(vx, vy), fg));   /* SOMA_601: acc_px */
                if (native) ((volatile uint32_t *)((volatile uint8_t *)fb_vram + (uint64_t)vy * fb_hw_pitch))[vx] = px;
                else fb_hw_put_span(vx, vy, &px, 1);
            }
        }
        cursor_drawn_x = hx; cursor_drawn_y = hy; cursor_drawn_visible = 1;
    } else cursor_drawn_visible = 0;
    (void)sc_cur_hx; (void)sc_cur_hy;
}
#endif
uint32_t fb_hw_width(void)  { return fb_sc_on ? fb_hw_w : fb_cur_w; }
uint32_t fb_hw_height(void) { return fb_sc_on ? fb_hw_h : fb_cur_h; }
int fb_scaled(void) { return fb_sc_on; }
/* SOMA_225_AJUSTES: resolucion logica; 0 o la nativa = sin escalar. Devuelve 0 si se aplico. */
int fb_set_logical(uint32_t lw, uint32_t lh)
{
#if defined(__x86_64__)
    if (!fb_mapped || !fb_backbuffer || fb_user_owned) return -1;
    uint32_t hw = fb_sc_on ? fb_hw_w : fb_cur_w, hh = fb_sc_on ? fb_hw_h : fb_cur_h;
    if (!lw || !lh || lw >= hw || lh >= hh) { lw = hw; lh = hh; }
    if (lw < 640u) lw = 640u;
    if (lh < 400u) lh = 400u;
    if (lw == hw && lh == hh) {
        if (!fb_sc_on) return 0;
        fb_sc_on = 0; fb_cur_w = hw; fb_cur_h = hh;
    } else {
        uint32_t *xt = (uint32_t *)kmalloc((size_t)(hw + hh) * 4u);
        if (!xt) return -2;
        for (uint32_t x = 0; x < hw; x++) {
            int32_t f = (int32_t)(((int64_t)(2 * x + 1) * lw * 256) / (2 * (int64_t)hw)) - 128; if (f < 0) f = 0;
            uint32_t sx = (uint32_t)f >> 8, w = (uint32_t)f & 255u; if (sx >= lw - 1) { sx = lw - 1; w = 0; }
            xt[x] = (sx << 8) | w;
        }
        uint32_t *yt = xt + hw;
        for (uint32_t y = 0; y < hh; y++) {
            int32_t f = (int32_t)(((int64_t)(2 * y + 1) * lh * 256) / (2 * (int64_t)hh)) - 128; if (f < 0) f = 0;
            uint32_t sy = (uint32_t)f >> 8, w = (uint32_t)f & 255u; if (sy >= lh - 1) { sy = lh - 1; w = 0; }
            yt[y] = (sy << 8) | w;
        }
        uint32_t *old = fb_sc_xt;
        fb_sc_on = 0;                                   /* sin volcados a medias mientras cambian las tablas */
        fb_sc_xt = xt; fb_sc_yt = yt;
        if (old) kfree(old);
        fb_hw_w = hw; fb_hw_h = hh; fb_cur_w = lw; fb_cur_h = lh;
        fb_sc_on = 1;
    }
    fb_reset_clip();
    dirty_count = 0; cursor_drawn_visible = 0;
    fb_clear(COLOR_DEEP_NAVY);
    fb_present_full();
    return 0;
#else
    (void)lw; (void)lh; return -1;
#endif
}


/* SOMA_452_BORDE_VIVO: destellos que recorren el borde de las ventanas cuyo programa esta trabajando (cargando una web,
 * ejecutando una orden, tocando una partitura...). Como el puntero, se pintan en la pantalla al volcar y NUNCA en el bufer de
 * dibujo: cada volcado repone desde el bufer la franja del borde del volcado anterior y pinta el destello en su nueva posicion,
 * asi que no hace falta repintar la ventana para animarlo. */
#define FB_HALOS 6
#define FB_HALO_FUERA 8                                  /* px de brillo hacia fuera del borde */
#define FB_HALO_DENTRO 3                                 /* y hacia dentro */
struct fb_halo { int on; int32_t x, y, w, h, r; uint32_t rgb, fase; int nex; int32_t ex[8][4]; };
static struct fb_halo fb_halos[FB_HALOS];
static struct { int on; int32_t x, y, w, h; } fb_halo_ant[FB_HALOS];
static uint32_t halo_isqrt(uint32_t v) { uint32_t r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
void fb_halo(int i, int on, int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t rgb, uint32_t fase16, const int32_t (*ex)[4], int nex)
{
    if (i < 0 || i >= FB_HALOS) return;
    struct fb_halo *H = &fb_halos[i];
    H->on = on && w > 2 * r + 4 && h > 2 * r + 4; if (!H->on) return;
    H->x = x; H->y = y; H->w = w; H->h = h; H->r = r < 0 ? 0 : r; H->rgb = rgb & 0xFFFFFFu; H->fase = fase16 & 0xFFFFu;
    H->nex = 0; for (int k = 0; k < nex && k < 8; k++) { for (int q = 0; q < 4; q++) H->ex[k][q] = ex[k][q]; H->nex++; }
}
int fb_halo_activos(void) { int n = 0; for (int i = 0; i < FB_HALOS; i++) n += fb_halos[i].on || fb_halo_ant[i].on; return n; }
static void halo_repone(void)                            /* la franja del destello anterior vuelve a copiarse del bufer */
{
    for (int i = 0; i < FB_HALOS; i++) {
        if (!fb_halo_ant[i].on) continue;
        int32_t x = fb_halo_ant[i].x - FB_HALO_FUERA - 2, y = fb_halo_ant[i].y - FB_HALO_FUERA - 2, w = fb_halo_ant[i].w + 2 * FB_HALO_FUERA + 4, h = fb_halo_ant[i].h + 2 * FB_HALO_FUERA + 4, b = FB_HALO_FUERA + FB_HALO_DENTRO + 4;
        fb_damage(x, y, w, b); fb_damage(x, y + h - b, w, b); fb_damage(x, y + b, b, h - 2 * b); fb_damage(x + w - b, y + b, b, h - 2 * b);
        fb_halo_ant[i].on = 0;
    }
}
/* posicion a lo largo del borde (0..P, en el sentido de las agujas del reloj desde la esquina de arriba a la izquierda) y distancia
 * con signo al borde (positiva fuera), en la geometria (x, y, w, h, r) dada */
static int halo_sitio(int32_t px, int32_t py, int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int32_t *s, int32_t *d)
{
    int32_t a = w - 2 * r, b = h - 2 * r, q = r * 1571 / 1000;   /* cuarto de circunferencia */
    int32_t cx, cy, base, giro;                         /* esquina: centro, inicio en el recorrido */
    if (px >= x + r && px < x + w - r) {
        if (py < y + h / 2) { *s = px - (x + r); *d = y - py; return 1; }
        *s = a + q + b + q + (x + w - r - 1 - px); *d = py - (y + h - 1); return 1;
    }
    if (py >= y + r && py < y + h - r) {
        if (px >= x + w / 2) { *s = a + q + (py - (y + r)); *d = px - (x + w - 1); return 1; }
        *s = 2 * a + 3 * q + b + (y + h - r - 1 - py); *d = x - px; return 1;
    }
    if (px >= x + w - r && py < y + r) { cx = x + w - r; cy = y + r; base = a; giro = 0; }
    else if (px >= x + w - r) { cx = x + w - r; cy = y + h - r; base = a + q + b; giro = 1; }
    else if (py >= y + h - r) { cx = x + r; cy = y + h - r; base = 2 * a + 2 * q + b; giro = 2; }
    else { cx = x + r; cy = y + r; base = 2 * a + 3 * q + 2 * b; giro = 3; }
    int32_t dx = px - cx, dy = py - cy, adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    if (adx + ady == 0) { *s = base; *d = -r; return 1; }
    int32_t t = (giro == 0 || giro == 2) ? adx * 1000 / (adx + ady) : ady * 1000 / (adx + ady);   /* angulo aproximado (rombo) */
    *s = base + q * t / 1000;
    *d = (int32_t)halo_isqrt((uint32_t)(dx * dx + dy * dy)) - r;
    return 1;
}
static uint32_t halo_mezcla(uint32_t bg, uint32_t c, uint32_t a)
{
    uint32_t r = (((c >> 16) & 255u) * a + ((bg >> 16) & 255u) * (255u - a)) / 255u, g = (((c >> 8) & 255u) * a + ((bg >> 8) & 255u) * (255u - a)) / 255u, b = ((c & 255u) * a + (bg & 255u) * (255u - a)) / 255u;
    return (bg & 0xFF000000u) | r << 16 | g << 8 | b;
}
/* pinta un destello; (sx, sy) en 1/256: de coordenadas de pantalla a las del bufer (escalado) */
static void halo_pinta(const struct fb_halo *H, int escalado)
{
    int32_t x = H->x, y = H->y, w = H->w, h = H->h, r = H->r, sw = (int32_t)fb_cur_w, sh = (int32_t)fb_cur_h;
#if defined(__x86_64__)
    if (escalado) { x = (int32_t)((int64_t)x * fb_hw_w / fb_cur_w); y = (int32_t)((int64_t)y * fb_hw_h / fb_cur_h); w = (int32_t)((int64_t)w * fb_hw_w / fb_cur_w); h = (int32_t)((int64_t)h * fb_hw_h / fb_cur_h); r = (int32_t)((int64_t)r * fb_hw_w / fb_cur_w); sw = (int32_t)fb_hw_w; sh = (int32_t)fb_hw_h; }
#else
    (void)escalado;
#endif
    int32_t P = 2 * (w - 2 * r) + 2 * (h - 2 * r) + 4 * (r * 1571 / 1000); if (P < 64) return;
    int32_t cabeza = (int32_t)((int64_t)H->fase * P >> 16), cola = P / 3 > 900 ? 900 : P / 3 < 160 ? 160 : P / 3;
    int32_t F = FB_HALO_FUERA, D = FB_HALO_DENTRO;
    for (int lado = 0; lado < 4; lado++) {                /* las cuatro franjas: arriba, abajo, izquierda, derecha */
        int32_t x0, y0, x1, y1;
        if (lado == 0) { x0 = x - F; x1 = x + w + F; y0 = y - F; y1 = y + D + (r > D ? r : D); }
        else if (lado == 1) { x0 = x - F; x1 = x + w + F; y0 = y + h - D - (r > D ? r : D); y1 = y + h + F; }
        else if (lado == 2) { x0 = x - F; x1 = x + D + 1; y0 = y + (r > D ? r : D) + D; y1 = y + h - (r > D ? r : D) - D; }
        else { x0 = x + w - D - 1; x1 = x + w + F; y0 = y + (r > D ? r : D) + D; y1 = y + h - (r > D ? r : D) - D; }
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > sw) x1 = sw;
        if (y1 > sh) y1 = sh;
        for (int32_t py = y0; py < y1; py++) for (int32_t px = x0; px < x1; px++) {
            int32_t s, d; if (!halo_sitio(px, py, x, y, w, h, r, &s, &d)) continue;
            if (d > F || d < -D) continue;
            int fuera = 0;
            for (int k = 0; k < H->nex && !fuera; k++) {        /* tapado por una ventana de delante */
                int32_t ex0 = H->ex[k][0], ey0 = H->ex[k][1], ex1 = ex0 + H->ex[k][2], ey1 = ey0 + H->ex[k][3];
#if defined(__x86_64__)
                if (escalado) { ex0 = (int32_t)((int64_t)ex0 * fb_hw_w / fb_cur_w); ex1 = (int32_t)((int64_t)ex1 * fb_hw_w / fb_cur_w); ey0 = (int32_t)((int64_t)ey0 * fb_hw_h / fb_cur_h); ey1 = (int32_t)((int64_t)ey1 * fb_hw_h / fb_cur_h); }
#endif
                if (px >= ex0 && px < ex1 && py >= ey0 && py < ey1) fuera = 1;
            }
            if (fuera) continue;
            int32_t atras = cabeza - s; while (atras < 0) atras += P;
            int32_t I = 40;                                 /* un brillo tenue por todo el borde */
            if (atras < cola) { int32_t t = (cola - atras) * 255 / cola; t = t * t / 255; if (t > I) I = t; }
            else if (P - atras < 10) I = 255 - (P - atras) * 20;   /* la punta, suave por delante */
            int32_t f = d >= -1 && d <= 1 ? 255 : d > 1 ? (F - d) * 255 / (F - 1) : (D + d) * 255 / (D - 1);
            if (d > 1) f = f * f / 255;
            if (f <= 0) continue;
            uint32_t al = (uint32_t)(I * f / 255); if (!al) continue;
            uint32_t col = H->rgb;
            if (atras < 40 || P - atras < 6) { uint32_t bl = atras < 40 ? (uint32_t)(40 - atras) * 170u / 40u : 170u; col = halo_mezcla(col, 0xFFFFFFu, bl); }
            uint32_t bg, px2;
#if defined(__x86_64__)
            if (escalado) {
                bg = sc_px(px, py); px2 = halo_mezcla(bg, col, al);
                if (fb_hw_bpp == 32 && !fb_swap_rb()) ((volatile uint32_t *)((volatile uint8_t *)fb_vram + (uint64_t)py * fb_hw_pitch))[px] = px2;
                else fb_hw_put_span(px, py, &px2, 1);
                continue;
            }
#endif
            uint32_t off = (uint32_t)(py * (int32_t)fb_cur_w + px);
            bg = fb_backbuffer[off]; px2 = halo_mezcla(bg, col, al);
            if (!FB_HW_NATIVE()) { fb_hw_put_span(px, py, &px2, 1); continue; }
            fb_vram[off] = px2;
            FB_SYNC(&fb_vram[off], 4);
        }
    }
}
static void halo_pinta_todos(int escalado)
{
    for (int i = 0; i < FB_HALOS; i++) {
        if (!fb_halos[i].on) continue;
        halo_pinta(&fb_halos[i], escalado);
        fb_halo_ant[i].on = 1; fb_halo_ant[i].x = fb_halos[i].x; fb_halo_ant[i].y = fb_halos[i].y; fb_halo_ant[i].w = fb_halos[i].w; fb_halo_ant[i].h = fb_halos[i].h;
    }
}
#ifndef SOMA_WEBSVC
void voz_ptt_overlay_draw(void) __attribute__((weak));   /* SOMA_245_PTT: pastilla del dictado (src/ui/gui_voz.c) */
#endif
/* SOMA_579_MEDIA_COMPLETA: con una imagen a pantalla completa no se pinta encima nada del escritorio (esquinas y bordes de la
 * ventana activa, transparencias, avisos, la pastilla del dictado), como con la pantalla en exclusiva de un programa */
static int fb_sola;
void fb_pantalla_sola(int on) { fb_sola = on ? 1 : 0; }
static int fb_sin_capas(void) { return fb_sola || fb_user_exclusive(); }
/* SOMA_601_ACCESIBILIDAD: la lupa. (cx, cy) el punto que senala el puntero, en pixeles de pantalla. */
static void lupa_fila(int32_t x, int32_t y, const uint32_t *b, int32_t n)
{
#if defined(__x86_64__)
    if (fb_hw_bpp == 32 && !fb_swap_rb()) { volatile uint32_t *d = (volatile uint32_t *)((volatile uint8_t *)fb_vram + (uint64_t)y * fb_hw_pitch) + x; fast_copy_span(d, b, n); }
    else fb_hw_put_span(x, y, b, n);
#else
    fast_copy_span(fb_vram + (uint32_t)y * fb_cur_w + (uint32_t)x, b, n); FB_SYNC(fb_vram + (uint32_t)y * fb_cur_w + (uint32_t)x, (size_t)n * 4);
#endif
}
static void lupa_pinta(int escalado, int32_t cx, int32_t cy)
{
    if (!fb_backbuffer) return;
    int32_t W = (int32_t)fb_cur_w, H = (int32_t)fb_cur_h;
#if defined(__x86_64__)
    if (escalado) { W = (int32_t)fb_hw_w; H = (int32_t)fb_hw_h; }
#else
    (void)escalado;
#endif
    int32_t z = fb_acc_lupa, LW = W / 3 < 520 ? W / 3 : 520, LH = H / 3 < 320 ? H / 3 : 320;
    if (z < 2 || LW < 40 || LH < 40) return;
    int32_t lx = cx + 28, ly = cy + 28;
    if (lx + LW > W) lx = cx - 28 - LW;
    if (ly + LH > H) ly = cy - 28 - LH;
    if (lx < 0) lx = 0;
    if (ly < 0) ly = 0;
    int32_t sx0 = cx - LW / (2 * z), sy0 = cy - LH / (2 * z);
    uint32_t fila[520];
    for (int32_t r = 0; r < LH; r++) {
        int32_t sy = sy0 + r / z; if (sy < 0) sy = 0; if (sy >= H) sy = H - 1;
        for (int32_t c = 0; c < LW; c++) {
            uint32_t px;
            if (r < 2 || r >= LH - 2 || c < 2 || c >= LW - 2) px = 0xFF7DD3FCu;     /* borde */
            else {
                int32_t sx = sx0 + c / z; if (sx < 0) sx = 0; if (sx >= W) sx = W - 1;
#if defined(__x86_64__)
                px = escalado ? sc_px(sx, sy) : fb_backbuffer[(uint32_t)sy * fb_cur_w + (uint32_t)sx];
#else
                px = fb_backbuffer[(uint32_t)sy * fb_cur_w + (uint32_t)sx];
#endif
                px = acc_px(px);
            }
            fila[c] = px;
        }
        lupa_fila(lx, ly + r, fila, LW);
    }
    fb_lupa_x0 = lx; fb_lupa_y0 = ly; fb_lupa_x1 = lx + LW; fb_lupa_y1 = ly + LH; fb_lupa_pintada = 1;
}
/* SOMA_800_ESCRITORIO_MEDIR: lo que cuestan los volcados (escritorio medir), en ciclos del contador del procesador */
uint64_t fb_vol_ciclos, fb_vol_max; uint32_t fb_vol_n;
static inline uint64_t fb_ciclos(void)
{
#ifdef __x86_64__
    uint32_t lo, hi; __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi)); return (uint64_t)hi << 32 | lo;
#else
    uint64_t v; __asm__ volatile ("isb; mrs %0, cntvct_el0" : "=r"(v)); return v;
#endif
}
static void fb_present_real(void);
/* SOMA_816_RATON_PRIMERO: la llave de la pantalla. El volcado la toma (esperando, es corto); el puntero de rescate solo la prueba
 * (fb_cursor_rescate): si el volcado esta en marcha, no hace falta, ya pinta el puntero el */
static volatile int fb_vram_llave;
static void vram_toma(void)
{
    for (uint32_t n = 1; __atomic_exchange_n(&fb_vram_llave, 1, __ATOMIC_ACQUIRE); n++) {
        __asm__ volatile ("" ::: "memory");
#ifndef SOMA_WEBSVC
        if (!(n & 255u)) thread_yield();                              /* SOMA_1621_TRES_MEMORIAS: la puede tener otro hilo de este nucleo que ha cedido esperando al panel: sin ceder, los dos parados para siempre */
#endif
    }
}
static void vram_suelta(void) { __atomic_store_n(&fb_vram_llave, 0, __ATOMIC_RELEASE); }
uint32_t fb_rescates;
/* SOMA_885_SIN_DESGARRO */
uint32_t (*fb_barrido_espera)(int32_t y0, int32_t y1);
static volatile int fb_sincro_n;
int (*fb_barrido_reintenta)(void);                                    /* SOMA_904_LEER_BARRIDO */
static int fb_barrido_intentos;
void fb_sincro(int on)
{
    if (on) {
        /* SOMA_904_LEER_BARRIDO: sin barrido al arrancar, se vuelve a probar al empezar a jugar (tres veces como mucho: cada una
         * mira unos 60 ms) */
        if (!fb_barrido_espera && fb_barrido_reintenta && fb_barrido_intentos < 3) { fb_barrido_intentos++; (void)fb_barrido_reintenta(); }
        __atomic_add_fetch(&fb_sincro_n, 1, __ATOMIC_RELAXED);
    } else if (__atomic_sub_fetch(&fb_sincro_n, 1, __ATOMIC_RELAXED) < 0) fb_sincro_n = 0;
}
int fb_sincro_activa(void) { return fb_sincro_n > 0 && fb_barrido_espera; }
int fb_juego_activo(void) { return fb_sincro_n > 0; }                 /* SOMA_886_GRABAR_60: hay una partida en marcha */
uint64_t fb_volcados(void) { return fb_presents; }                    /* SOMA_886_GRABAR_60: cuantos volcados van */
uint32_t fb_hw_alto(void) { return fb_hw_h; }
/* las lineas de la pantalla que toca este volcado (las de los rectangulos sucios, en pixeles de la pantalla) y espera a que el
 * barrido no este dentro */
const struct barrido_med_ops *fb_barrido_med;                         /* SOMA_903_MEDIR_VOLCADO */
const char *fb_barrido_why;
static volatile int fb_cuadro_pend;                                   /* la aplicacion pinto un cuadro nuevo del juego y aun no se volco */
static int fb_zona_ok;                                                /* fb_barrido_antes dejo una copia en marcha */
void fb_juego_cuadro(void) { fb_cuadro_pend = 1; }
int32_t fb_linea_fisica(int32_t y)                                   /* SOMA_905_ATAR_RETRAZADO: la linea del panel de una y del escritorio */
{
#if defined(__x86_64__)
    if (fb_sc_on && fb_cur_h) return (int32_t)((int64_t)y * fb_hw_h / fb_cur_h);
#endif
    return y;
}
void fb_medida_cero(void) { if (fb_barrido_med) fb_barrido_med->cero(); }
int fb_medida_lee(struct barrido_medida *o)
{
    uint8_t *b = (uint8_t *)o;
    for (uint32_t i = 0; i < sizeof *o; i++) b[i] = 0;
    o->why = fb_barrido_why ? fb_barrido_why : "esta plataforma no lee el barrido";
    if (!fb_barrido_med) return 0;
    fb_barrido_med->lee(o);
    return o->hay != 0;
}
/* la copia de la zona acabo: se mide y, si era un cuadro nuevo del juego, se cuenta */
static int fb_cb_cuadro;                                              /* SOMA_1614_INTEL_CAMBIO: este cuadro va a una memoria que no se ve */
static void fb_barrido_despues(void)
{
    if (fb_cb_cuadro) {                                               /* no se cruza con el barrido: se apunta cuando ha quedado listo (la copia no se mide) */
        if (fb_sincro_n > 0 && fb_barrido_med && fb_cuadro_pend) { fb_cuadro_pend = 0; fb_barrido_med->ini(0, 1); fb_barrido_med->fin(); fb_barrido_med->cuadro(); }
        return;
    }
    if (!fb_zona_ok) return;
    fb_zona_ok = 0;
    if (!fb_barrido_med) return;
    fb_barrido_med->fin();
    if (fb_cuadro_pend) { fb_cuadro_pend = 0; fb_barrido_med->cuadro(); }
}
static void fb_barrido_antes(void)
{
    fb_zona_ok = 0;
    if (fb_sincro_n <= 0 || !fb_barrido_espera || dirty_count <= 0 || fb_cb_cuadro) return;   /* SOMA_1614: con cambio de bufer no hay nada que esperar */
    int32_t y0 = 0x7FFFFFFF, y1 = -1;
    for (int i = 0; i < dirty_count; ++i) { if (dirty_rects[i].y0 < y0) y0 = dirty_rects[i].y0; if (dirty_rects[i].y1 > y1) y1 = dirty_rects[i].y1; }
    if (y1 <= y0) return;
#if defined(__x86_64__)
    if (fb_sc_on) { y0 = (int32_t)((int64_t)y0 * fb_hw_h / fb_cur_h) - 1; y1 = (int32_t)(((int64_t)y1 * fb_hw_h + fb_cur_h - 1) / fb_cur_h) + 1; }
#endif
    (void)fb_barrido_espera(y0, y1);
    if (fb_barrido_med) { fb_barrido_med->ini(y0, y1); fb_zona_ok = 1; }   /* SOMA_903_MEDIR_VOLCADO: desde aqui se copia */
}

/* SOMA_1610_ARRASTRE_LISO: mientras se arrastra o se estira una ventana (lo dice el escritorio), cada fotograma se copia cuando el
 * barrido del panel no esta pasando por ella: sin escalones. Espera antes de tomar la llave de la pantalla, asi que el puntero de
 * rescate sigue libre. Jugando ya espera fb_barrido_antes (885); con cambio de bufer no hace falta. `escritorio liso on|off` */
#include "fb_liso.h"
uint64_t timer_get_uptime_ms(void);
int fb_liso_on = 1; static int fb_liso_activo; uint32_t fb_liso_stat[3];   /* fotogramas que miraron el barrido, los que esperaron, ms esperados */
void fb_liso(int on) { fb_liso_activo = on; }
#ifndef SOMA_WEBSVC
static int fb_liso_sobra(void);                                       /* 1 = hay cambio de bufer en marcha */
#else
static int fb_liso_sobra(void) { return 1; }
#endif
static void fb_liso_espera(void)
{
    if (!fb_liso_activo || !fb_liso_on || !fb_barrido_espera || fb_sincro_n > 0 || dirty_count <= 0 || fb_user_owned || fb_liso_sobra()) return;
    int32_t r[FB_MAX_DIRTY_RECTS][4], z0, z1; int n = dirty_count;
    for (int i = 0; i < n; i++) { r[i][0] = dirty_rects[i].x0; r[i][1] = fb_linea_fisica(dirty_rects[i].y0); r[i][2] = dirty_rects[i].x1; r[i][3] = fb_linea_fisica(dirty_rects[i].y1); }
    if (!liso_zona(&r[0][0], n, (int32_t)fb_hw_h, &z0, &z1)) return;
    const uint64_t t0 = timer_get_uptime_ms();
    fb_liso_stat[0]++;
    if (fb_barrido_espera(z0, z1) > 20u) fb_liso_stat[1]++;           /* us */
    fb_liso_stat[2] += (uint32_t)(timer_get_uptime_ms() - t0);
}
/* SOMA_929_TRANSICION: del logo de arranque al escritorio sin saltos. Cuando el escritorio toma la pantalla con el logo puesto
 * (bootfb), no se vuelca nada (el logo sigue a la vista) hasta que el escritorio dice que ya ha pintado lo que toca (la bienvenida,
 * el escritorio o la contrasena: fb_arranque_transicion); entonces, una sola vez, se funde el logo con eso en ~0,7 s y se sueltan
 * los bufers. Si el escritorio no llega en 4 s, se suelta sin fundido (nunca se queda colgado en el logo). */
uint64_t timer_get_uptime_ms(void);
static volatile int fb_tr_espera; static uint64_t fb_tr_t0;
static void fb_present_real(void);
int fb_arranque_pendiente(void) { return fb_tr_espera; }
void fb_arranque_transicion(void);
/* desde cualquier bucle que espere (el escritorio, la bienvenida, la contrasena): ya hay un fotograma entero en el bufer de
 * atras; si el logo lleva 0,7 s retenido, el fundido. Los tres bucles empiezan antes de 0,7 s: el fundido llega a lo que toca */
void fb_arranque_tick(void) { if (fb_tr_espera && timer_get_uptime_ms() - fb_tr_t0 >= 700u) fb_arranque_transicion(); }
static int fb_tr_retiene(void)
{
    if (!fb_tr_espera) return 0;
    if (timer_get_uptime_ms() - fb_tr_t0 > 4000u) { fb_tr_espera = 0; fb_damage(0, 0, (int32_t)fb_cur_w, (int32_t)fb_cur_h); return 0; }
    return 1;
}
static inline uint32_t fb_tr_mezcla(uint32_t a, uint32_t b, uint32_t t)    /* t 0..256 */
{
    uint32_t u = 256u - t;
    uint32_t rb = (((a & 0x00FF00FFu) * u + (b & 0x00FF00FFu) * t) >> 8) & 0x00FF00FFu;
    uint32_t g = (((a & 0x0000FF00u) * u + (b & 0x0000FF00u) * t) >> 8) & 0x0000FF00u;
    return rb | g;
}
void fb_arranque_transicion(void)
{
    if (!fb_tr_espera) return;
    uint32_t *dst = 0, *spl = 0;
#if defined(__x86_64__)
    uint32_t W = fb_cur_w, H = fb_cur_h; uint64_t n = (uint64_t)W * H;
    if (fb_backbuffer && W && H) { dst = (uint32_t *)kmalloc((size_t)n * 4u); spl = (uint32_t *)kmalloc((size_t)n * 4u); }
    if (dst && spl && bootfb_splash_a_bufer(spl, W, H) == 0) {
        for (uint64_t i = 0; i < n; ++i) dst[i] = fb_backbuffer[i] & 0x00FFFFFFu;
        const uint32_t DUR = 700u;
        uint64_t t0 = timer_get_uptime_ms();
        for (;;) {
            uint32_t ms = (uint32_t)(timer_get_uptime_ms() - t0);
            if (ms >= DUR) break;
            uint32_t x = ms * 256u / DUR;                           /* suave al empezar y al acabar (3x^2 - 2x^3) */
            uint32_t t = (3u * x * x * 256u - 2u * x * x * x) >> 16;
            for (uint64_t i = 0; i < n; ++i) fb_backbuffer[i] = fb_tr_mezcla(spl[i], dst[i], t);
            fb_tr_espera = 0; fb_present_full(); fb_tr_espera = 1;
        }
        for (uint64_t i = 0; i < n; ++i) fb_backbuffer[i] = dst[i];
    }
#endif
    if (dst) kfree(dst);
    if (spl) kfree(spl);
    fb_tr_espera = 0;
    fb_present_full();
}
void fb_present(void)
{
    if (!fb_mapped) return;
    if (fb_otro_hilo()) return;                                       /* SOMA_640_GITHUB */
    if (fb_tr_retiene()) return;                                      /* SOMA_929_TRANSICION: el logo sigue a la vista */
    fb_liso_espera();                                                 /* SOMA_1610: fuera de la cuenta de lo que cuesta volcar */
    uint64_t t0 = fb_ciclos();
    vram_toma();                                                      /* SOMA_816_RATON_PRIMERO */
    fb_present_real();
    vram_suelta();
    uint64_t d = fb_ciclos() - t0;
    fb_vol_ciclos += d; fb_vol_n++; if (d > fb_vol_max) fb_vol_max = d;
}
#ifndef SOMA_WEBSVC
/* ---------------------------------------------------------------- SOMA_1602_CAMBIO_BUFER
 * Cambio de bufer: si el controlador de la pantalla lo ofrece (pantalla_ctl.h; hoy la tarjeta Bochs de QEMU, pc_bochs.c), cada cuadro
 * se copia a la memoria de ATRAS y, cuando esta entero, se pide ensenarla. Nunca se ve un cuadro a medias, sin esperar al barrido.
 * El volcado es el de siempre con fb_vram apuntando a la de atras mientras dura; fb_cambio.h dice que mas hay que copiarle (lo del
 * cuadro anterior y lo que tenia pintado encima). Entre cuadros fb_vram es la que SE VE: el rescate del puntero (816) y las
 * comprobaciones que leen la pantalla siguen valiendo. Los cuadros que no pasan por el volcado normal (escala de Ajustes, filtros y
 * lupa de accesibilidad, un programa con la pantalla en exclusiva, el logo del arranque, pantallas que no son de 32 bits) van
 * directamente a la que se ve, como antes, y la otra se rehace entera cuando vuelva a hacer falta. */
#include "fb_cambio.h"
#include "pantalla_ctl.h"
static const struct pantalla_cambio *cb_ctl;
static int cb_quiere = 1, cb_modo, cb_motivo;                         /* cb_modo: 0 sin probar con esta resolucion, 1 en uso, -1 no se pudo (cb_motivo) */
static volatile uint32_t *cb_mem[CB_MEMS]; static int cb_fin; static uint64_t cb_hasta;   /* SOMA_1614: cb_fin = volver a la primera y dejarlo; cb_hasta = la prueba acaba sola (ms) */
static struct cb_estado cb_e;
static int cb_ipunt[CB_MEMS] = { -1, -1, -1 };                                  /* donde esta el puntero en lo pintado encima de cada memoria */
static uint32_t cb_cambios, cb_directos, cb_esperas, cb_iguales;
void fb_cambio_pon(const struct pantalla_cambio *c) { cb_ctl = c; cb_modo = 0; }
void fb_cambio_apagado(void) { cb_quiere = 0; }                       /* SOMA_1614: ofrecido, pero hasta que se pida (pantalla cambio prueba | on) no se usa */
static int fb_liso_sobra(void) { return cb_modo > 0 && cb_quiere; }   /* SOMA_1610 */
/* SOMA_1603_VIRTIO_GPU: salida propia (pantalla_ctl.h). sal_on = el modo puesto es el suyo: fb_vram es su memoria y tras cada volcado
 * se le dice que zonas han cambiado (las del cuadro y lo que se pinta encima). */
static const struct pantalla_salida *sal_ctl; static int sal_on; static uint32_t sal_envios;
static struct pc_zona sal_z[FB_MAX_DIRTY_RECTS + 2 + 4 * FB_HALOS]; static int sal_n;
void fb_salida_pon(const struct pantalla_salida *s) { if (!sal_on) sal_ctl = s; }
static const char *sal_nombre(void) { return sal_on && sal_ctl ? (sal_ctl->nombre ? sal_ctl->nombre : "?") : 0; }
/* SOMA_1617_INTEL_PLANO: el plano de video y juegos (pantalla_ctl.h) */
static const struct pantalla_plano *pla_ctl; static int pla_quiere, pla_on; static uint32_t pla_cuadros, pla_malas;
void fb_plano_pon(const struct pantalla_plano *c, int encendido) { pla_ctl = c; pla_quiere = encendido; }
static uint64_t pla_cede;
/* una captura de pantalla lee el dibujo de SOMA, y ahi no esta lo que ensena el plano: durante ms lo pinta SOMA. 1 = estaba puesto */
int fb_plano_cede(uint32_t ms) { pla_cede = timer_get_uptime_ms() + ms; return pla_on; }
void fb_plano_quita(void) { if (pla_on && pla_ctl) pla_ctl->quita(); pla_on = 0; }
int fb_plano_orden(int on) { if (on == 0 || on == 1) { pla_quiere = on; if (!on) fb_plano_quita(); } return pla_ctl && pla_quiere; }
/* SOMA_1618_SIN_GIRAR: si cada cuadro lo ensena la grafica, la partida no tiene que clavar el retrazado (barrido.c) */
static void fb_holgado(int si) { static int hay = -1; if (fb_barrido_med && fb_barrido_med->holgado && hay != si) { hay = si; fb_barrido_med->holgado(si); } }
static int fil_quiere; static uint32_t fil_cuadros, fil_malas;             /* SOMA_1624_FILTRO_GRAFICA */
int fb_filtro_orden(int on) { if (on == 0 || on == 1) fil_quiere = on; return fil_quiere && pla_quiere && pla_ctl && pla_ctl->filtro; }
enum { PLP_ESTIRA = -1, PLP_VIDEO = -2 };                              /* SOMA_1625_VIDEO_GRAFICA: con PLP_VIDEO, px es YUV 4:2:0 */
static int plano_pon(int modo, const uint32_t *px, int32_t w, int32_t h, int32_t paso, int32_t x, int32_t y, int32_t dw, int32_t dh)   /* modo < 0: solo estirar */
{
    if (!pla_ctl || !pla_quiere || timer_get_uptime_ms() < pla_cede || !px || fb_sc_on || fb_user_owned || fb_acc_filtro || fb_acc_lupa || !FB_HW_NATIVE() || w <= 0 || h <= 0 || paso < w) return 0;
    if (modo == PLP_VIDEO) { if (!fb_filtro_orden(-1) || !pla_ctl->video || pla_ctl->video((const uint8_t *)px, w, h, x, y, dw, dh) != 0) { fil_malas++; return 0; } fil_cuadros++; }
    else if (modo >= 0) { if (!fb_filtro_orden(-1) || pla_ctl->filtro(modo, px, w, h, paso, x, y, dw, dh) != 0) { fil_malas++; return 0; } fil_cuadros++; }
    else if (pla_ctl->imagen(px, w, h, paso, x, y, dw, dh) != 0) { pla_malas++; return 0; }
    pla_on = 1; pla_cuadros++; fb_holgado(1);
    if (fb_cuadro_pend && fb_sincro_n > 0 && fb_barrido_med) { fb_cuadro_pend = 0; fb_barrido_med->ini(0, 1); fb_barrido_med->fin(); fb_barrido_med->cuadro(); }   /* para megadrive medir (903) */
    return 1;
}
int fb_plano_imagen(const uint32_t *px, int32_t w, int32_t h, int32_t paso, int32_t x, int32_t y, int32_t dw, int32_t dh) { return plano_pon(PLP_ESTIRA, px, w, h, paso, x, y, dw, dh); }
int fb_plano_video(const uint8_t *yuv, int32_t w, int32_t h, int32_t x, int32_t y, int32_t dw, int32_t dh) { return plano_pon(PLP_VIDEO, (const uint32_t *)(const void *)yuv, w, h, w, x, y, dw, dh); }
int fb_plano_filtro(int modo, const uint32_t *px, int32_t w, int32_t h, int32_t paso, int32_t x, int32_t y, int32_t dw, int32_t dh) { return modo < 0 ? 0 : plano_pon(modo, px, w, h, paso, x, y, dw, dh); }
/* SOMA_1604_PUNTERO: puntero por hardware (pantalla_ctl.h). pun_on = ahora mismo el puntero lo pinta el controlador y SOMA no lo
 * pinta en la memoria de la pantalla. Con la escala de Ajustes, los filtros o la lupa de accesibilidad (que tambien cambian el puntero)
 * y con el logo del arranque, lo pinta SOMA como siempre. */
static const struct pantalla_puntero *pun_ctl; static int pun_quiere = 1, pun_on, pun_forma_ok;
static const uint32_t *pun_img; static int32_t pun_w, pun_h, pun_hx, pun_hy; static uint32_t pun_suma;
static uint32_t pun_mov, pun_formas, pun_soma;
void fb_puntero_pon(const struct pantalla_puntero *c) { pun_ctl = c; pun_img = 0; }
static void pun_fuera(void) { if (pun_on) { (void)pun_ctl->mueve(0, 0, 0); pun_on = 0; } }
/* 1 = el puntero de este cuadro, con su esquina en (x, y), lo pone el controlador */
static int pun_lleva(int32_t x, int32_t y)
{
    if (!pun_ctl || !pun_quiere || !fb_backbuffer || !cursor_visible || !cursor_overlay_img || cursor_overlay_w <= 0 || cursor_overlay_h <= 0 ||
        cursor_overlay_w > 256 || cursor_overlay_h > 256 || fb_sc_on || fb_acc_filtro || fb_acc_lupa || fb_tr_espera) { pun_fuera(); return 0; }
    uint32_t suma = 0;                                                /* la forma puede cambiar sin cambiar de sitio en memoria */
    for (int32_t i = 0, n = cursor_overlay_w * cursor_overlay_h; i < n; i++) suma = suma * 31u + cursor_overlay_img[i];
    if (pun_img != cursor_overlay_img || pun_w != cursor_overlay_w || pun_h != cursor_overlay_h || pun_hx != cursor_hot_x || pun_hy != cursor_hot_y || pun_suma != suma) {
        pun_img = cursor_overlay_img; pun_w = cursor_overlay_w; pun_h = cursor_overlay_h; pun_hx = cursor_hot_x; pun_hy = cursor_hot_y; pun_suma = suma;
        pun_forma_ok = pun_ctl->forma(pun_img, pun_w, pun_h, pun_hx, pun_hy) == 0; pun_formas++;
    }
    if (!pun_forma_ok || pun_ctl->mueve(x, y, 1) != 0) { pun_soma++; pun_fuera(); return 0; }
    pun_on = 1; pun_mov++;
    return 1;
}
/* pantalla puntero [on|off]: 0 o 1 lo apaga o lo enciende; otro valor solo consulta. Devuelve 1 si ahora lo lleva el controlador */
void fb_puntero_apagado(void) { pun_quiere = 0; }                       /* SOMA_1616: ofrecido, pero hasta que se pida no se usa */
int fb_puntero_orden(int on) { if (on == 0 || on == 1) pun_quiere = on; return pun_on; }
static void sal_mas(int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (w <= 0 || h <= 0 || sal_n >= (int)(sizeof sal_z / sizeof sal_z[0])) return;
    sal_z[sal_n].x0 = x; sal_z[sal_n].y0 = y; sal_z[sal_n].x1 = x + w; sal_z[sal_n].y1 = y + h; sal_n++;
}
/* SOMA_1621_TRES_MEMORIAS: lo que le falta a esa memoria se VUELCA, pero no se ha dibujado: no va a drawn_rects. Antes iba, y el cuadro
 * siguiente lo recomponia, lo apuntaba como suyo y se lo sumaba a las otras memorias: en unos pocos cuadros se copiaba la pantalla entera
 * (en el T480s, arrastrando, cinco veces mas puntos y 2,2 W de mas) */
static void cb_dano(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h)
{
    (void)ctx;
    const int32_t x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > (int32_t)fb_cur_w ? (int32_t)fb_cur_w : x + w, y1 = y + h > (int32_t)fb_cur_h ? (int32_t)fb_cur_h : y + h;
    if (x0 < x1 && y0 < y1) rect_add(dirty_rects, &dirty_count, x0, y0, x1, y1);
}
/* este cuadro puede ir a la memoria de atras */
static int cb_puede(void)
{
    if (!cb_ctl || sal_on || !cb_quiere || cb_modo < 0 || !fb_backbuffer || fb_sc_on || fb_user_owned || fb_acc_filtro || fb_acc_lupa || fb_tr_espera || !FB_HW_NATIVE()) return 0;
    if (!cb_modo) {
        volatile uint32_t *a = 0, *b = 0;
        int r = cb_ctl->prepara ? cb_ctl->prepara(fb_cur_w, fb_cur_h, &a, &b) : -1;
        if (r == 0 && (a != fb_vram || !b || !cb_ctl->ensena)) { if (cb_ctl->deja) cb_ctl->deja(); r = -90; }
        if (r != 0) { cb_modo = -1; cb_motivo = r; return 0; }
        cb_mem[0] = a; cb_mem[1] = b; cb_mem[2] = cb_ctl->tercera && cb_ctl->visible ? cb_ctl->tercera() : 0;
        if (cb_ctl->prueba) {                                         /* SOMA_1614: la misma imagen en todas, y que el panel las ensene una a una */
            for (int k = 1; k < CB_MEMS; k++) if (cb_mem[k]) for (uint32_t y = 0; y < fb_cur_h; y++) fast_copy_span(cb_mem[k] + y * fb_cur_w, fb_backbuffer + y * fb_cur_w, (int32_t)fb_cur_w);
            r = cb_ctl->prueba();
            if (r != 0) { if (cb_ctl->deja) cb_ctl->deja(); cb_modo = -1; cb_motivo = r; cb_hasta = 0; return 0; }
        }
        cb_inicia_n(&cb_e, cb_mem[2] ? 3 : 2); for (int k = 0; k < CB_MEMS; k++) cb_ipunt[k] = -1;
        cb_modo = 1;
    }
    return 1;
}
/* antes de cambiar de resolucion o de dejar la pantalla: se vuelve a la primera memoria */
static void cb_suelta(void)
{
    if (cb_modo > 0) { if (cb_ctl && cb_ctl->deja) cb_ctl->deja(); fb_vram = cb_mem[0]; }
    cb_modo = 0; cb_fin = 0;
}
/* SOMA_1614_INTEL_CAMBIO: a que memoria va este cuadro. Con dos, a la otra. Con tres, a una que ni se ve ni esta pedida. Para dejarlo, a la
 * primera (esperando, como mucho dos cuadros, a que el panel la suelte) */
static int cb_elige(void)
{
    if (cb_e.n == 2) return 1 - cb_e.frente;
    if (cb_fin) {
        const uint64_t t0 = timer_get_uptime_ms();
        while (cb_ctl->visible() == 0 && timer_get_uptime_ms() - t0 < 40u) { cb_esperas++; thread_yield(); }
        return 0;
    }
    return cb_libre(&cb_e, cb_ctl->visible());
}
/* dejarlo sin pasar por un cuadro normal: se vuelve a la primera y se repinta entera. Con la llave de la pantalla puesta */
static void cb_corta(void)
{
    if (cb_modo > 0) { if (cb_ctl && cb_ctl->deja) cb_ctl->deja(); fb_vram = cb_mem[0]; cursor_drawn_visible = 0; vg_calla++; fb_damage(0, 0, (int32_t)fb_cur_w, (int32_t)fb_cur_h); vg_calla--; }
    cb_modo = 0; cb_quiere = 0; cb_fin = 0; cb_hasta = 0;
}
/* al empezar cada volcado: si se ha acabado la prueba o se ha pedido dejarlo. Lo normal es que el cuadro siguiente vaya a la primera
 * (cb_elige); si ya esta en ella, o si ahora mismo no se vuelca asi (la escala de Ajustes, la lupa...), se corta aqui */
static void cb_plazo(void)
{
    if (cb_hasta && timer_get_uptime_ms() >= cb_hasta) { cb_hasta = 0; if (cb_modo > 0) cb_fin = 1; else cb_quiere = 0; }
    if (cb_modo > 0 && cb_fin && (cb_e.frente == 0 || !cb_puede())) cb_corta();
}
/* el hilo de la prueba, si el escritorio ha dejado de volcar */
void fb_cambio_corta(void) { vram_toma(); cb_corta(); vram_suelta(); }
/* pantalla cambio prueba: encendido solo durante ms; despues se apaga y se vuelve a la primera memoria. pantalla cambio on lo deja puesto */
int fb_cambio_probando(void) { return cb_hasta != 0; }
void fb_cambio_prueba(uint32_t ms) { if (cb_modo < 0) cb_modo = 0; cb_quiere = 1; cb_fin = 0; cb_hasta = timer_get_uptime_ms() + ms; }
/* pantalla cambio [on|off]: 0 o 1 lo apaga o lo enciende; otro valor solo consulta. Devuelve 1 si esta en uso */
int fb_cambio_orden(int on)
{
    if (on == 0 || on == 1) cb_hasta = 0;
    if (on == 0 && cb_quiere && cb_modo > 0 && cb_e.n == 3) { cb_fin = 1; fb_present_full(); }   /* SOMA_1614: el ultimo cuadro, a la primera memoria */
    if (on == 0 || on == 1) { cb_quiere = on; if (on && cb_modo < 0) cb_modo = 0; }
    return cb_quiere && cb_modo > 0;
}
/* pantalla cambio comprueba: vuelca lo pendiente y cuenta los puntos en los que la memoria QUE SE VE no es el bufer de dibujo, sin
 * contar lo que se pinta encima (el puntero y los destellos). Tiene que dar 0 con el cambio de bufer y sin el. Leer la pantalla es lento */
uint32_t fb_cambio_comprueba(void)
{
    if (!fb_mapped || !fb_backbuffer || !FB_HW_NATIVE() || fb_sc_on || fb_acc_filtro || fb_acc_lupa) return 0;
    fb_present();
    uint32_t mal = 0;
    struct cb_rect ex[1 + 4 * FB_HALOS]; int nex = 0;
    vram_toma();
    if (cursor_drawn_visible) { ex[nex].x0 = cursor_drawn_x; ex[nex].y0 = cursor_drawn_y; ex[nex].x1 = cursor_drawn_x + cursor_overlay_w; ex[nex].y1 = cursor_drawn_y + cursor_overlay_h; nex++; }
    for (int i = 0; i < FB_HALOS; i++) {
        if (!fb_halo_ant[i].on) continue;
        const int32_t x = fb_halo_ant[i].x - FB_HALO_FUERA - 2, y = fb_halo_ant[i].y - FB_HALO_FUERA - 2, w = fb_halo_ant[i].w + 2 * FB_HALO_FUERA + 4, h = fb_halo_ant[i].h + 2 * FB_HALO_FUERA + 4, b = FB_HALO_FUERA + FB_HALO_DENTRO + 4;
        ex[nex].x0 = x; ex[nex].y0 = y; ex[nex].x1 = x + w; ex[nex].y1 = y + b; nex++;
        ex[nex].x0 = x; ex[nex].y0 = y + h - b; ex[nex].x1 = x + w; ex[nex].y1 = y + h; nex++;
        ex[nex].x0 = x; ex[nex].y0 = y + b; ex[nex].x1 = x + b; ex[nex].y1 = y + h - b; nex++;
        ex[nex].x0 = x + w - b; ex[nex].y0 = y + b; ex[nex].x1 = x + w; ex[nex].y1 = y + h - b; nex++;
    }
    for (int32_t y = 0; y < (int32_t)fb_cur_h; y++) {
        const volatile uint32_t *v = fb_vram + (uint32_t)y * fb_cur_w; const uint32_t *d = fb_backbuffer + (uint32_t)y * fb_cur_w;
        for (int32_t x = 0; x < (int32_t)fb_cur_w; x++) {
            if (!((v[x] ^ d[x]) & 0x00FFFFFFu)) continue;
            int fuera = 1;
            for (int k = 0; k < nex && fuera; k++) if (x >= ex[k].x0 && x < ex[k].x1 && y >= ex[k].y0 && y < ex[k].y1) fuera = 0;
            mal += (uint32_t)fuera;
        }
    }
    vram_suelta();
    return mal;
}
static void ct_s(char *o, uint32_t cap, uint32_t *p, const char *t) { while (*t && *p + 1u < cap) o[(*p)++] = *t++; }
static void ct_n(char *o, uint32_t cap, uint32_t *p, int64_t v)
{
    char t[24]; int n = 0; uint64_t u = v < 0 ? (uint64_t)-v : (uint64_t)v;
    if (v < 0) ct_s(o, cap, p, "-");
    do { t[n++] = (char)('0' + u % 10u); u /= 10u; } while (u && n < 23);
    while (n && *p + 1u < cap) o[(*p)++] = t[--n];
}
/* pantalla controlador: que controlador lleva la pantalla y que sabe hacer de lo que usa el plan (docs/GRAFICA_PLAN.md) */
uint32_t fb_ctl_texto(char *o, uint32_t cap)
{
    static const char *const nom[PC_N] = { "volcar zonas por CPU", "esperar al barrido", "cambio de bufer", "puntero por hardware", "aviso de retrazado",
                                           "planos con escala", "escala de salida", "ahorro con la pantalla quieta", "componer superficies", "salida propia con envio por zonas" };
    uint32_t p = 0, caps = PC_VOLCAR | (fb_barrido_espera ? PC_RETRAZADO : 0u) | (cb_ctl && !sal_on ? PC_CAMBIO : 0u) | (sal_on ? PC_ENVIO : 0u) | (pun_ctl ? PC_PUNTERO : 0u) | (pla_ctl ? PC_PLANOS : 0u);
    struct fb_info fi; fb_get_info(&fi);
    if (!cap) return 0;
    ct_s(o, cap, &p, "pantalla controlador: "); ct_s(o, cap, &p, fi.driver ? fi.driver : "?"); ct_s(o, cap, &p, ", "); ct_n(o, cap, &p, fi.w); ct_s(o, cap, &p, "x"); ct_n(o, cap, &p, fi.h); ct_s(o, cap, &p, "\n");
    for (int i = 0; i < PC_N; i++) {
        ct_s(o, cap, &p, "  "); ct_s(o, cap, &p, nom[i]); ct_s(o, cap, &p, caps & (1u << i) ? ": si" : ": no");
        if ((1u << i) == PC_PUNTERO && pun_ctl) {
            ct_s(o, cap, &p, " ("); ct_s(o, cap, &p, pun_ctl->nombre ? pun_ctl->nombre : "?"); ct_s(o, cap, &p, !pun_quiere ? "): apagado (pantalla puntero on); " : pun_on ? "): en uso; " : "): ahora lo pinta SOMA; ");
            ct_n(o, cap, &p, pun_mov); ct_s(o, cap, &p, " movimientos, "); ct_n(o, cap, &p, pun_formas); ct_s(o, cap, &p, " formas, "); ct_n(o, cap, &p, pun_soma); ct_s(o, cap, &p, " veces no pudo");
        }
        if ((1u << i) == PC_PLANOS && pla_ctl) {                      /* SOMA_1617_INTEL_PLANO */
            ct_s(o, cap, &p, " ("); ct_s(o, cap, &p, pla_ctl->nombre ? pla_ctl->nombre : "?"); ct_s(o, cap, &p, !pla_quiere ? "): apagado (pantalla plano on); " : pla_on ? "): en uso; " : "): para el video y los juegos a pantalla completa; ");
            ct_n(o, cap, &p, pla_cuadros); ct_s(o, cap, &p, " cuadros, "); ct_n(o, cap, &p, pla_malas); ct_s(o, cap, &p, " veces no pudo; SOMA ha volcado "); ct_n(o, cap, &p, fb_presents); ct_s(o, cap, &p, " cuadros");
            if (pla_ctl->filtro) { ct_s(o, cap, &p, fil_quiere ? "; filtros de Consolas y colores del video por la grafica: encendidos, " : "; filtros de Consolas y colores del video por la grafica: apagados (pantalla filtro on), "); ct_n(o, cap, &p, fil_cuadros); ct_s(o, cap, &p, " cuadros, "); ct_n(o, cap, &p, fil_malas); ct_s(o, cap, &p, " veces no pudo"); }
        }
        if ((1u << i) == PC_ENVIO && sal_on) { ct_s(o, cap, &p, " ("); ct_s(o, cap, &p, sal_ctl->nombre ? sal_ctl->nombre : "?"); ct_s(o, cap, &p, "): "); ct_n(o, cap, &p, sal_envios); ct_s(o, cap, &p, " envios"); }
        if ((1u << i) == PC_CAMBIO && cb_ctl && !sal_on) {
            ct_s(o, cap, &p, " ("); ct_s(o, cap, &p, cb_ctl->nombre ? cb_ctl->nombre : "?"); ct_s(o, cap, &p, "): ");
            if (!cb_quiere) ct_s(o, cap, &p, "apagado (pantalla cambio on)");
            else if (cb_modo > 0) ct_s(o, cap, &p, fb_sc_on ? "en espera (con la escala de Ajustes se vuelca en la que se ve)" : cb_e.n == 3 ? "en uso, con tres memorias" : "en uso");
            else if (cb_modo < 0) { ct_s(o, cap, &p, "no se pudo con esta resolucion (motivo "); ct_n(o, cap, &p, cb_motivo); ct_s(o, cap, &p, ")"); }
            else ct_s(o, cap, &p, "aun sin usar");
            ct_s(o, cap, &p, "; "); ct_n(o, cap, &p, cb_cambios); ct_s(o, cap, &p, " cuadros cambiados, "); ct_n(o, cap, &p, cb_directos); ct_s(o, cap, &p, " directos a la que se ve, ");
            ct_n(o, cap, &p, cb_esperas); ct_s(o, cap, &p, " esperas, "); ct_n(o, cap, &p, cb_iguales); ct_s(o, cap, &p, " sin nada que copiar");
        }
        ct_s(o, cap, &p, "\n");
    }
    o[p < cap ? p : cap - 1u] = 0;
    return p;
}
#endif
static void fb_present_real(void)
{
    fb_presents++;
#ifndef SOMA_WEBSVC
    cb_plazo();                                                       /* SOMA_1614_INTEL_CAMBIO */
#endif
#ifndef SOMA_WEBSVC
    med_presente();                                  /* SOMA_396_RENDIMIENTO (no en el proceso del navegador) */
#endif
    /* SOMA_807_RECOMPONER_ZONA: translucida, primero las esquinas (sobre lo que pinto la aplicacion, como al recomponer) y despues
     * la mezcla; lo mezclado queda apuntado como hecho. Antes, al reves: las esquinas se rehacian sobre lo ya mezclado y salian
     * distintas segun la ventana se hubiera pintado sola o al recomponer. Opaca, como siempre */
    if (!fb_sin_capas() && tr_alpha < 255 && tr_under) { fb_cguard_present(); tr_present(); cg_res_al_dia(); }
    else {
    if (!fb_sin_capas()) tr_present();          /* PARCHE 085: antes que las esquinas y los avisos (esos van opacos) */
    if (!fb_sin_capas()) fb_cguard_present();   /* SOMA_PARCHE_028_UI: esquinas redondeadas de la ventana activa */
    }
    int tema_ant = fb_tema; fb_tema = 0;              /* SOMA_502_TEMA: los avisos flotantes, siempre igual (oscuros) */
    if (!fb_sin_capas()) clip_overlay_draw();   /* SOMA_PARCHE_PORTAPAPELES: avisos y panel del portapapeles */
#ifndef SOMA_WEBSVC
    if (!fb_sin_capas() && voz_ptt_overlay_draw) voz_ptt_overlay_draw();   /* SOMA_245_PTT */
#endif
    fb_tema = tema_ant;

    if (fb_lupa_pintada && fb_backbuffer) {                      /* SOMA_601: lo que tapaba la lupa se repone (luego se pinta otra vez) */
        fb_lupa_pintada = 0;
        int32_t a0 = fb_lupa_x0, b0 = fb_lupa_y0, a1 = fb_lupa_x1, b1 = fb_lupa_y1;
#if defined(__x86_64__)
        if (fb_sc_on) { a0 = (int32_t)((int64_t)a0 * fb_cur_w / fb_hw_w) - 2; b0 = (int32_t)((int64_t)b0 * fb_cur_h / fb_hw_h) - 2;
                        a1 = (int32_t)((int64_t)a1 * fb_cur_w / fb_hw_w) + 3; b1 = (int32_t)((int64_t)b1 * fb_cur_h / fb_hw_h) + 3; }
#endif
        fb_damage(a0, b0, a1 - a0, b1 - b0);
    }
    int halos = !fb_sin_capas() && fb_backbuffer;   /* SOMA_452_BORDE_VIVO */
    if (halos) halo_repone();
#if defined(__x86_64__)
#ifndef SOMA_WEBSVC
    if (!fb_backbuffer || fb_sc_on) pun_fuera();                      /* SOMA_1604_PUNTERO: aqui el puntero lo pinta SOMA */
    if (fb_backbuffer && fb_sc_on && cb_modo > 0) { cb_directo(&cb_e); cb_directos++; }   /* SOMA_1602_CAMBIO_BUFER: la escala va a la que se ve */
    if (fb_backbuffer && fb_sc_on && sal_on) { fb_present_scaled(); if (halos) halo_pinta_todos(1); sal_envios++; sal_ctl->envia(0, 0); return; }   /* SOMA_1603: con escala, entera */
#endif
    if (fb_backbuffer && fb_sc_on) { fb_present_scaled(); if (halos) halo_pinta_todos(1); return; }   /* SOMA_225_AJUSTES */
#endif
    if (fb_backbuffer) {
#ifndef SOMA_WEBSVC
        const int pun = pun_lleva(cursor_pos_x, cursor_pos_y);       /* SOMA_1604_PUNTERO: 1 = este cuadro el puntero lo pone el controlador */
#else
        const int pun = 0;
#endif
        /* Si el cursor cambió de posición o visibilidad, restaurar el fondo viejo en VRAM */
        if (cursor_drawn_visible && (cursor_drawn_x != cursor_pos_x || cursor_drawn_y != cursor_pos_y || !cursor_visible || pun)) {
            vg_calla++; fb_damage(cursor_drawn_x, cursor_drawn_y, cursor_overlay_w, cursor_overlay_h); vg_calla--;   /* SOMA_804 */
        }
#ifndef SOMA_WEBSVC
        int cb_atras = -1;                                            /* SOMA_1602_CAMBIO_BUFER: este cuadro, a la memoria de atras */
        /* SOMA_1621_TRES_MEMORIAS: solo se ha movido el puntero y lo lleva la grafica: lo que se ve ya es el dibujo. Ponerse al dia con otra
         * memoria y cambiar costaria una ventana entera para ensenar lo mismo */
        if (pun && !dirty_count && cb_modo > 0 && !cb_fin && cb_e.al_dia[cb_e.frente] && !cb_e.lleno[cb_e.frente] && !cb_e.nsobre[cb_e.frente] && !fb_halo_activos() && cb_puede()) {
            cursor_drawn_x = cursor_pos_x; cursor_drawn_y = cursor_pos_y; cursor_drawn_visible = 0; cur_bajo_ok = 0;
            cb_iguales++;
            return;
        }
        if (cb_puede()) {
            if (cb_ctl->listo) for (int i = 0; i < 4000 && !cb_ctl->listo(); i++) { cb_esperas++; thread_yield(); }   /* la de atras aun se esta viendo */
            cb_atras = cb_elige();                                   /* SOMA_1614 */
            struct cb_rect suyos[FB_MAX_DIRTY_RECTS];                /* SOMA_1621: despues de cb_elige, que puede ceder: lo que otro hilo pinte entretanto tambien cuenta */
            for (int i = 0; i < dirty_count; i++) { suyos[i].x0 = dirty_rects[i].x0; suyos[i].y0 = dirty_rects[i].y0; suyos[i].x1 = dirty_rects[i].x1; suyos[i].y1 = dirty_rects[i].y1; }
            cb_empieza_en(&cb_e, cb_atras, suyos, dirty_count, (int32_t)fb_cur_w, (int32_t)fb_cur_h, cb_dano, 0);
            cb_ipunt[cb_atras] = -1;
            fb_vram = cb_mem[cb_atras];
        } else if (cb_modo > 0) { cb_directo(&cb_e); cb_directos++; }
        fb_cb_cuadro = cb_atras >= 0;
        fb_holgado((cb_atras >= 0 && cb_e.n == 3) || pla_on);         /* SOMA_1618: con dos memorias o directo, hay que clavarlo */
        sal_n = 0;                                                    /* SOMA_1603_VIRTIO_GPU: las zonas que se van a copiar */
        if (sal_on) for (int i = 0; i < dirty_count; i++) sal_mas(dirty_rects[i].x0, dirty_rects[i].y0, dirty_rects[i].x1 - dirty_rects[i].x0, dirty_rects[i].y1 - dirty_rects[i].y0);
#endif

        /* 1. Volcar sólo los rectángulos sucios */
        if (dirty_count > 0) {
            fb_dirty_n++;
            fb_barrido_antes();                               /* SOMA_885_SIN_DESGARRO */
            for (int i = 0; i < dirty_count; ++i) {
                int32_t x0 = dirty_rects[i].x0;
                int32_t y0 = dirty_rects[i].y0;
                int32_t w  = dirty_rects[i].x1 - x0;
                int32_t h  = dirty_rects[i].y1 - y0;
                fb_dirty_px += (uint64_t)((int64_t)w * h);       /* SOMA_209: para 'orbe' (parte de la pantalla que se vuelca) */
                if ((int64_t)w * h >= 32768 && smp_cpus() > 1) {
                    struct fb_rows_job j = { x0, y0, w, h };
                    smp_parallel(fb_rows_part, &j);
                    fb_par_rects++;
                    continue;
                }

                for (int32_t r = 0; r < h; ++r) {
                    uint32_t off = (uint32_t)((y0 + r) * fb_cur_w + x0);
                    if (fb_acc_filtro) { acc_span(x0, y0 + r, fb_backbuffer + off, w); continue; }   /* SOMA_601 */
                    if (!FB_HW_NATIVE()) { fb_hw_put_span(x0, y0 + r, fb_backbuffer + off, w); continue; }
                    fast_copy_span(fb_vram + off, fb_backbuffer + off, w);
                    FB_SYNC(fb_vram + off, (size_t)w * 4);
                }
            }
            fb_barrido_despues();                             /* SOMA_903_MEDIR_VOLCADO */
            dirty_count = 0;
        }

        if (halos) halo_pinta_todos(0);                   /* SOMA_452_BORDE_VIVO: debajo del puntero */
        if (fb_acc_lupa && !fb_sin_capas()) lupa_pinta(0, cursor_pos_x + cursor_hot_x, cursor_pos_y + cursor_hot_y);   /* SOMA_601 */
        /* 2. Superponer el cursor en VRAM sin tocar el backbuffer */
        if (pun) { cursor_drawn_x = cursor_pos_x; cursor_drawn_y = cursor_pos_y; cursor_drawn_visible = 0; cur_bajo_ok = 0; }   /* SOMA_1604: no se pinta */
        else if (cursor_visible && cursor_overlay_img && cursor_overlay_w > 0 && cursor_overlay_h > 0) {
            int guarda = cursor_overlay_w <= CUR_BAJO_MAX && cursor_overlay_h <= CUR_BAJO_MAX;   /* SOMA_852 */
            cur_bajo_ok = 0;
            if (guarda) {
                for (int32_t r = 0; r < cursor_overlay_h; ++r) for (int32_t c = 0; c < cursor_overlay_w; ++c) {
                    int32_t vx = cursor_pos_x + c, vy = cursor_pos_y + r;
                    cur_bajo[r * cursor_overlay_w + c] = vx >= 0 && vy >= 0 && vx < (int32_t)fb_cur_w && vy < (int32_t)fb_cur_h ? fb_backbuffer[(uint32_t)(vy * (int32_t)fb_cur_w + vx)] : 0;
                }
                cur_bajo_x = cursor_pos_x; cur_bajo_y = cursor_pos_y; cur_bajo_w = cursor_overlay_w; cur_bajo_h = cursor_overlay_h; cur_bajo_ok = 1;
            }
            for (int32_t r = 0; r < cursor_overlay_h; ++r) {
                int32_t vy = cursor_pos_y + r;
                if (vy < 0 || vy >= (int32_t)fb_cur_h) continue;

                for (int32_t c = 0; c < cursor_overlay_w; ++c) {
                    int32_t vx = cursor_pos_x + c;
                    if (vx < 0 || vx >= (int32_t)fb_cur_w) continue;

                    uint32_t fg = cursor_overlay_img[r * cursor_overlay_w + c];
                    if ((fg >> 24) != 0) {
                        uint32_t off = (uint32_t)(vy * fb_cur_w + vx);
                        uint32_t bg = fb_backbuffer[off];
                        if (!FB_HW_NATIVE()) { uint32_t px = acc_px(fb_blend_color(bg, fg)); fb_hw_put_span(vx, vy, &px, 1); continue; }
                        fb_vram[off] = acc_px(fb_blend_color(bg, fg));   /* SOMA_601: acc_px */
                        FB_SYNC(&fb_vram[off], 4);
                    }
                }
            }
            cursor_drawn_x = cursor_pos_x;
            cursor_drawn_y = cursor_pos_y;
            cursor_drawn_visible = 1;
        } else {
            cursor_drawn_visible = 0;
        }
#ifndef SOMA_WEBSVC
        if (cb_atras >= 0) {                                          /* SOMA_1602_CAMBIO_BUFER: lo pintado encima queda apuntado, y se pide ensenar el cuadro */
            for (int i = 0; i < FB_HALOS; i++) {                      /* las cuatro tiras de cada destello (las de halo_repone) */
                if (!fb_halo_ant[i].on) continue;
                int32_t x = fb_halo_ant[i].x - FB_HALO_FUERA - 2, y = fb_halo_ant[i].y - FB_HALO_FUERA - 2, w = fb_halo_ant[i].w + 2 * FB_HALO_FUERA + 4, h = fb_halo_ant[i].h + 2 * FB_HALO_FUERA + 4, b = FB_HALO_FUERA + FB_HALO_DENTRO + 4;
                cb_sobre(&cb_e, cb_atras, x, y, w, b); cb_sobre(&cb_e, cb_atras, x, y + h - b, w, b); cb_sobre(&cb_e, cb_atras, x, y + b, b, h - 2 * b); cb_sobre(&cb_e, cb_atras, x + w - b, y + b, b, h - 2 * b);
            }
            if (cursor_drawn_visible) {
                const int n = cb_e.nsobre[cb_atras];
                cb_sobre(&cb_e, cb_atras, cursor_drawn_x, cursor_drawn_y, cursor_overlay_w, cursor_overlay_h);
                cb_ipunt[cb_atras] = cb_e.nsobre[cb_atras] > n ? n : -1;   /* para que el rescate lo mueva en vez de apuntar otro */
            }
            cb_ctl->ensena(cb_atras);
            cb_acaba(&cb_e, cb_atras);
            cb_cambios++; fb_cb_cuadro = 0;
            if (cb_fin && cb_atras == 0) { cb_modo = 0; cb_quiere = 0; cb_fin = 0; }   /* SOMA_1614: ya esta todo en la primera: como si nunca se hubiera usado */
        }
        if (sal_on) {                                                 /* SOMA_1603_VIRTIO_GPU: lo copiado y lo pintado encima, al controlador */
            for (int i = 0; i < FB_HALOS; i++) {
                if (!fb_halo_ant[i].on) continue;
                int32_t x = fb_halo_ant[i].x - FB_HALO_FUERA - 2, y = fb_halo_ant[i].y - FB_HALO_FUERA - 2, w = fb_halo_ant[i].w + 2 * FB_HALO_FUERA + 4, h = fb_halo_ant[i].h + 2 * FB_HALO_FUERA + 4, b = FB_HALO_FUERA + FB_HALO_DENTRO + 4;
                sal_mas(x, y, w, b); sal_mas(x, y + h - b, w, b); sal_mas(x, y + b, b, h - 2 * b); sal_mas(x + w - b, y + b, b, h - 2 * b);
            }
            if (cursor_drawn_visible) sal_mas(cursor_drawn_x, cursor_drawn_y, cursor_overlay_w, cursor_overlay_h);
            sal_envios++;
            if (fb_acc_lupa) sal_ctl->envia(0, 0);                    /* la lupa se pinta aparte: entera */
            else if (sal_n) sal_ctl->envia(sal_z, sal_n);
        }
#endif
    }
}

#if defined(__x86_64__) && !defined(SOMA_WEBSVC)
#include "arch.h"                                                     /* SOMA_796_CAMINO: el contador del procesador */
#include "sysinfo.h"
static int fb_vs_estado;                                              /* SOMA_725: 0 sin probar, 1 el bit vale, -1 no */
int fb_espera_retrazo(void)
{
    if (fb_vs_estado < 0) return 0;
    if (!fb_vs_estado) {                                              /* sin VGA (o con su decodificacion apagada) se lee FF siempre */
        int v0 = 0, v1 = 0, subidas = 0; uint8_t ant = inb(0x3DA) & 8;
        for (int i = 0; i < 60000 && subidas < 3; i++) { uint8_t b = inb(0x3DA) & 8; if (b) v1++; else v0++; if (b && !ant) subidas++; ant = b; }
        fb_vs_estado = subidas >= 3 && v0 > 0 && v1 > 0 ? 1 : -1;
        if (fb_vs_estado < 0) return 0;
    }
    if (inb(0x3DA) & 8) return 1;                                     /* ya en el retrazado: a copiar */
    /* SOMA_796_CAMINO: el escritorio es cooperativo en el nucleo 0 y esto lo tenia ocupado hasta 40.000 lecturas del puerto (en un
     * equipo real, mas de 30 ms): mientras, el hilo de la partida no podia pedir el cuadro siguiente. Ahora cede el turno cada pocas
     * lecturas y no espera mas de 20 ms por el contador del procesador */
    uint64_t t0 = arch_cycle_counter(), tope = tsc_ticks_per_ms ? tsc_ticks_per_ms * 20u : 0;
    for (int i = 0; i < 40000; i++) {
        if (inb(0x3DA) & 8) return 1;
        if ((i & 31) == 31) { thread_yield(); if (tope && arch_cycle_counter() - t0 > tope) return 0; }
    }
    return 0;
}
#else
int fb_espera_retrazo(void) { return 0; }
#endif
void fb_present_full(void)
{
    fb_damage(0, 0, (int32_t)fb_cur_w, (int32_t)fb_cur_h);
    fb_present();
}

void fb_cursor_set_image(const uint32_t *argb, int32_t w, int32_t h)
{
    cursor_overlay_img = argb;
    cursor_overlay_w = w;
    cursor_overlay_h = h;
}

void fb_cursor_set_hotspot(int32_t hx, int32_t hy) { cursor_hot_x = hx; cursor_hot_y = hy; }
void fb_cursor_show(int32_t x, int32_t y)
{
    cursor_pos_x = x - cursor_hot_x;
    cursor_pos_y = y - cursor_hot_y;
    cursor_visible = 1;
}

void fb_cursor_hide(void)
{
    cursor_visible = 0;
}

/* SOMA_816_RATON_PRIMERO: mover el puntero ya dibujado sin esperar al escritorio. Lo de debajo de donde estaba se repone del
 * bufer de atras (que es lo que se volco) y se pinta en el sitio nuevo, solo en la pantalla. No en los modos que transforman lo
 * volcado (escala, filtros y lupa de accesibilidad) ni con la pantalla de un programa a pantalla completa. 1 = movido */
int fb_cursor_rescate(int32_t x, int32_t y)
{
    if (!fb_mapped || !fb_backbuffer || !cursor_overlay_img || !cursor_visible || cursor_overlay_w <= 0 || cursor_overlay_h <= 0) return 0;
    if (fb_user_owned || fb_acc_filtro || fb_acc_lupa) return 0;
    if (fb_tr_espera) return 0;                                       /* SOMA_929_TRANSICION: con el logo, sin cursor */
#if defined(__x86_64__)
    if (fb_sc_on) return 0;
#endif
    if (__atomic_exchange_n(&fb_vram_llave, 1, __ATOMIC_ACQUIRE)) return 0;   /* volcando: lo pinta el volcado */
    int32_t nx = x - cursor_hot_x, ny = y - cursor_hot_y;
    if (cursor_drawn_visible && nx == cursor_drawn_x && ny == cursor_drawn_y) { vram_suelta(); return 1; }
#ifndef SOMA_WEBSVC
    const int32_t sal_vx = cursor_drawn_x, sal_vy = cursor_drawn_y; const int sal_visto = cursor_drawn_visible;   /* SOMA_1603: donde estaba */
#endif
#ifndef SOMA_WEBSVC
    if (pun_on) {                                                     /* SOMA_1604_PUNTERO: lo lleva el controlador: moverlo es una orden */
        if (pun_ctl->mueve(nx, ny, 1) == 0) { cursor_pos_x = cursor_drawn_x = nx; cursor_pos_y = cursor_drawn_y = ny; pun_mov++; goto pun_fin; }
        pun_soma++; pun_fuera();                                      /* ahi no puede: se pinta como siempre, aqui abajo */
    }
#endif
    /* SOMA_852_RASTRO_RATON: con la copia de lo que habia debajo (y la pantalla con formato propio), nada sale del bufer de atras */
    int bajo = FB_HW_NATIVE() && cur_bajo_ok && cursor_drawn_visible && cur_bajo_x == cursor_drawn_x && cur_bajo_y == cursor_drawn_y &&
               cur_bajo_w == cursor_overlay_w && cur_bajo_h == cursor_overlay_h;
    if (bajo) {
        for (int32_t r = 0; r < cur_bajo_h; ++r) {
            int32_t vy = cur_bajo_y + r; if (vy < 0 || vy >= (int32_t)fb_cur_h) continue;
            for (int32_t c = 0; c < cur_bajo_w; ++c) {
                int32_t vx = cur_bajo_x + c; if (vx < 0 || vx >= (int32_t)fb_cur_w) continue;
                uint32_t off = (uint32_t)(vy * (int32_t)fb_cur_w + vx); fb_vram[off] = cur_bajo[r * cur_bajo_w + c];
            }
            int32_t a = cur_bajo_x < 0 ? 0 : cur_bajo_x, b = cur_bajo_x + cur_bajo_w > (int32_t)fb_cur_w ? (int32_t)fb_cur_w : cur_bajo_x + cur_bajo_w;
            if (b > a) FB_SYNC(&fb_vram[(uint32_t)(vy * (int32_t)fb_cur_w + a)], (size_t)(b - a) * 4);
        }
        for (int32_t r = 0; r < cursor_overlay_h; ++r) for (int32_t c = 0; c < cursor_overlay_w; ++c) {   /* lo que hay en el sitio nuevo */
            int32_t vx = nx + c, vy = ny + r;
            cur_bajo[r * cursor_overlay_w + c] = vx >= 0 && vy >= 0 && vx < (int32_t)fb_cur_w && vy < (int32_t)fb_cur_h ? fb_vram[(uint32_t)(vy * (int32_t)fb_cur_w + vx)] : 0;
        }
        cur_bajo_x = nx; cur_bajo_y = ny;
    } else if (cursor_drawn_visible) {                                /* lo que tapaba, como estaba */
        cur_bajo_ok = 0;
        int32_t x0 = cursor_drawn_x < 0 ? 0 : cursor_drawn_x, y0 = cursor_drawn_y < 0 ? 0 : cursor_drawn_y;
        int32_t x1 = cursor_drawn_x + cursor_overlay_w, y1 = cursor_drawn_y + cursor_overlay_h;
        if (x1 > (int32_t)fb_cur_w) x1 = (int32_t)fb_cur_w;
        if (y1 > (int32_t)fb_cur_h) y1 = (int32_t)fb_cur_h;
        for (int32_t r = y0; r < y1 && x1 > x0; ++r) {
            uint32_t off = (uint32_t)(r * (int32_t)fb_cur_w + x0);
            if (!FB_HW_NATIVE()) { fb_hw_put_span(x0, r, fb_backbuffer + off, x1 - x0); continue; }
            for (int32_t c = 0; c < x1 - x0; ++c) fb_vram[off + (uint32_t)c] = fb_backbuffer[off + (uint32_t)c];
            FB_SYNC(&fb_vram[off], (size_t)(x1 - x0) * 4);
        }
    }
    for (int32_t r = 0; r < cursor_overlay_h; ++r) {                  /* el puntero, en el sitio nuevo (como en el volcado) */
        int32_t vy = ny + r;
        if (vy < 0 || vy >= (int32_t)fb_cur_h) continue;
        for (int32_t c = 0; c < cursor_overlay_w; ++c) {
            int32_t vx = nx + c;
            if (vx < 0 || vx >= (int32_t)fb_cur_w) continue;
            uint32_t fg = cursor_overlay_img[r * cursor_overlay_w + c];
            if ((fg >> 24) == 0) continue;
            uint32_t off = (uint32_t)(vy * (int32_t)fb_cur_w + vx);
            uint32_t px = acc_px(fb_blend_color(bajo ? cur_bajo[r * cursor_overlay_w + c] : fb_backbuffer[off], fg));   /* SOMA_852 */
            if (!FB_HW_NATIVE()) { fb_hw_put_span(vx, vy, &px, 1); continue; }
            fb_vram[off] = px;
            FB_SYNC(&fb_vram[off], 4);
        }
    }
    cursor_pos_x = cursor_drawn_x = nx; cursor_pos_y = cursor_drawn_y = ny; cursor_drawn_visible = 1;
#ifndef SOMA_WEBSVC
    if (sal_on) {                                                     /* SOMA_1603_VIRTIO_GPU: que se vea donde estaba y donde esta */
        struct pc_zona z[2] = { { sal_vx, sal_vy, sal_vx + cursor_overlay_w, sal_vy + cursor_overlay_h }, { nx, ny, nx + cursor_overlay_w, ny + cursor_overlay_h } };
        sal_envios++; if (sal_visto) sal_ctl->envia(z, 2); else sal_ctl->envia(z + 1, 1);
    }
    if (cb_modo > 0) {                                                /* SOMA_1602_CAMBIO_BUFER: el puntero de la que se ve ha cambiado de sitio */
        const int f = cb_e.frente, i = cb_ipunt[f];
        if (i >= 0 && i < cb_e.nsobre[f]) { cb_e.sobre[f][i].x0 = nx; cb_e.sobre[f][i].y0 = ny; cb_e.sobre[f][i].x1 = nx + cursor_overlay_w; cb_e.sobre[f][i].y1 = ny + cursor_overlay_h; }
        else { const int n = cb_e.nsobre[f]; cb_sobre(&cb_e, f, nx, ny, cursor_overlay_w, cursor_overlay_h); cb_ipunt[f] = cb_e.nsobre[f] > n ? n : -1; }
    }
#endif
#ifndef SOMA_WEBSVC
pun_fin:
#endif
    fb_rescates++;
    vram_suelta();
    return 1;
}
/* SOMA_852_RASTRO_RATON: "pantalla rastro": se vuelca un cuadro de color con el puntero encima, se borra el cuadro en el bufer de
 * atras sin volcarlo (la aplicacion a medio pintar) y se mueve el puntero con el rescate: donde estaba tiene que quedar el color,
 * no el negro. Al acabar se repone todo y se vuelca. */
int fb_rastro_prueba(char *o, uint32_t cap)
{
    const char *r = 0;
    if (!fb_mapped || !fb_backbuffer || !cursor_overlay_img || cursor_overlay_w <= 0 || !FB_HW_NATIVE() || fb_user_owned || fb_acc_filtro || fb_acc_lupa) r = "SE OMITE (sin pantalla propia)";
#if defined(__x86_64__)
    if (fb_sc_on) r = "SE OMITE (pantalla escalada)";
#endif
    if (!r && (fb_cur_w < 400 || fb_cur_h < 300)) r = "SE OMITE (pantalla pequena)";
    if (r) { uint32_t k = 0; while (r[k] && k + 1 < cap) { o[k] = r[k]; k++; } if (cap) o[k] = 0; return 1; }
    enum { X0 = 120, Y0 = 120, LADO = 160 };
    static uint32_t guarda[LADO * LADO];
    const uint32_t COL = 0x00336699u;
    int vis = cursor_visible; int32_t px = cursor_pos_x, py = cursor_pos_y;
    for (int y = 0; y < LADO; y++) for (int x = 0; x < LADO; x++) { uint32_t off = (uint32_t)((Y0 + y) * (int32_t)fb_cur_w + X0 + x); guarda[y * LADO + x] = fb_backbuffer[off]; fb_backbuffer[off] = COL; }
    fb_cursor_show(X0 + 20 + cursor_hot_x, Y0 + 20 + cursor_hot_y); fb_damage(X0, Y0, LADO, LADO); fb_present();
    int32_t vx = cursor_drawn_x, vy = cursor_drawn_y;
    for (int y = 0; y < LADO; y++) for (int x = 0; x < LADO; x++) fb_backbuffer[(uint32_t)((Y0 + y) * (int32_t)fb_cur_w + X0 + x)] = 0;   /* a medio pintar */
    int movido = fb_cursor_rescate(X0 + 100 + cursor_hot_x, Y0 + 100 + cursor_hot_y);
    int malos = 0, total = 0;
    for (int y = 0; y < cursor_overlay_h; y++) for (int x = 0; x < cursor_overlay_w; x++) {
        int32_t ax = vx + x, ay = vy + y; if (ax < X0 || ay < Y0 || ax >= X0 + LADO || ay >= Y0 + LADO) continue;
        total++; if ((fb_vram[(uint32_t)(ay * (int32_t)fb_cur_w + ax)] & 0x00FFFFFFu) != COL) malos++;
    }
    for (int y = 0; y < LADO; y++) for (int x = 0; x < LADO; x++) fb_backbuffer[(uint32_t)((Y0 + y) * (int32_t)fb_cur_w + X0 + x)] = guarda[y * LADO + x];
    cursor_pos_x = px; cursor_pos_y = py; cursor_visible = vis; fb_damage(X0, Y0, LADO, LADO); fb_present();
    const char *t = !movido ? "SE OMITE (el escritorio volcaba)" : malos ? "MAL: rastro negro donde estaba el puntero" : "BIEN: sin rastro";
    uint32_t k = 0; while (t[k] && k + 1 < cap) { o[k] = t[k]; k++; }
    if (movido && malos && k + 24 < cap) { o[k++] = ' '; o[k++] = '('; uint32_t v = (uint32_t)malos; char d[12]; int n = 0; do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) o[k++] = d[--n];
        const char *de = " de "; while (*de) o[k++] = *de++; v = (uint32_t)total; n = 0; do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) o[k++] = d[--n]; o[k++] = ')'; }
    if (cap) o[k] = 0;
    return movido && !malos;
}
void fb_cursor_pintado(int32_t *x, int32_t *y) { *x = cursor_drawn_x + cursor_hot_x; *y = cursor_drawn_y + cursor_hot_y; }   /* SOMA_816 */

int fb_set_mode(uint32_t width, uint32_t height)
{
#ifndef SOMA_WEBSVC
    cb_suelta();                                                      /* SOMA_1602_CAMBIO_BUFER: se vuelve a probar con la resolucion nueva */
#endif
#if defined(__x86_64__) || defined(__aarch64__)
#ifdef __aarch64__
    {                                                /* PARCHE 063: framebuffer del VideoCore (puede dar menos de lo pedido) */
        volatile uint32_t *v = 0; uint32_t gw = 0, gh = 0;
        uint32_t gb = 32, gp = 0;
        if (rpi_fb_set_mode(width, height, &v, &gw, &gh, &gb, &gp) != 0) return -1;
        fb_vram = v; width = gw; height = gh; fb_hw_bpp = gb; fb_hw_pitch = gp;
        fb_mapped = 1;
    }
#else
    int sal_puesto = 0;
#ifndef SOMA_WEBSVC
    if (sal_ctl) {                                   /* SOMA_1603_VIRTIO_GPU: un controlador con salida propia pone el modo y la memoria */
        volatile uint32_t *v = 0; uint32_t paso = 0;
        if (sal_ctl->modo && sal_ctl->envia && sal_ctl->modo(width, height, &v, &paso) == 0 && v && paso == width * 4u) {
            fb_vram = v; fb_hw_bpp = 32; fb_hw_pitch = paso; fb_mapped = 1; sal_on = 1; sal_puesto = 1;
        } else sal_on = 0;
    }
#endif
    if (sal_puesto) { }
    else if (bootfb_use_firmware()) {
        /* SOMA_154_T480S: pantalla del firmware. No se puede cambiar de resolucion sin un controlador de la GPU (Intel UHD
         * 620): se usa la nativa que dejo el firmware/GRUB y la GUI se adapta (lee fb_get_width/height). */
        const struct bootfb_info *bf = bootfb_get();
        if (bootfb_map() != 0) return -2;
        fb_mapped = 1; fb_fw_mode = 1;
        fb_vram = (volatile uint32_t *)(uintptr_t)(FB_VIRT_ADDR + (bf->addr & 0xFFFull));
        width = bf->width; height = bf->height; fb_hw_bpp = bf->bpp; fb_hw_pitch = bf->pitch;
        if (bootfb_splash_puesto() && !fb_tr_espera) { fb_tr_espera = 1; fb_tr_t0 = timer_get_uptime_ms(); }   /* SOMA_929_TRANSICION */
        bootfb_console_stop();                               /* la GUI toma la pantalla */
    } else {
    uint16_t id = bga_read(BGA_REG_ID);
    if ((id & 0xFFF0) != 0xB0C0) return -1;
    if (!fb_mapped) { if (fb_init() != 0) return -2; }

    bga_write(BGA_REG_ENABLE, BGA_DISABLED);
    bga_write(BGA_REG_XRES, (uint16_t)width);
    bga_write(BGA_REG_YRES, (uint16_t)height);
    bga_write(BGA_REG_BPP, 32);
    bga_write(BGA_REG_BANK, 0);
    bga_write(BGA_REG_X_OFFSET, 0);
    bga_write(BGA_REG_Y_OFFSET, 0);
    bga_write(BGA_REG_ENABLE, BGA_ENABLED | BGA_LFB_ENABLED);
    fb_hw_bpp = 32; fb_hw_pitch = width * 4;
    }
#endif

    fb_sc_on = 0;                                    /* SOMA_225_AJUSTES: un modo nuevo vuelve a la resolucion nativa */
    fb_hw_w = width; fb_hw_h = height;
    fb_cur_w = width;
    fb_cur_h = height;
    fb_reset_clip();

    size_t bytes = (size_t)width * height * sizeof(uint32_t);
    /* FALLO CORREGIDO (parche 021): antes se reutilizaba el backbuffer del primer modo aunque el nuevo fuera MAYOR
     * (p. ej. 800x600 y despues 1920x1080): los dibujos desbordaban la memoria. */
    if (fb_backbuffer && bytes > fb_bb_bytes) {
        kfree(fb_backbuffer);
        fb_backbuffer = 0;
    }
    if (!fb_backbuffer) {
        { uint8_t ow = kheap_owner; kheap_owner = 2; fb_backbuffer = (uint32_t *)kmalloc(bytes); kheap_owner = ow; }   /* PARCHE 089: ACCT_SCREEN */
        fb_bb_bytes = fb_backbuffer ? bytes : 0;
    }
    if (fb_backbuffer) {
        memset((void *)fb_backbuffer, 0, bytes);
    }

    fb_active = 1;
    dirty_count = 0;
    cursor_drawn_visible = 0;
    fb_clear(COLOR_DEEP_NAVY);
    fb_present_full();
    return 0;
#else
    (void)width; (void)height; return -1;
#endif
}

/* ---- SOMA_PARCHE_021_FPU: pantalla en exclusiva para programas de usuario (video, juegos) ---- */
int fb_user_begin(uint32_t w, uint32_t h)
{
    if (fb_user_owned) return -16;
    if (w < 160 || h < 120 || (w & 7) || (uint64_t)w * h > 1920ULL * 1080ULL) return -22;
#ifdef __x86_64__
    if (bootfb_use_firmware() && (w != bootfb_get()->width || h != bootfb_get()->height)) return -19;   /* SOMA_154: sin cambio de modo */
#endif
    fb_prev_active = fb_active; fb_prev_w = fb_sc_on ? fb_hw_w : fb_cur_w; fb_prev_h = fb_sc_on ? fb_hw_h : fb_cur_h;
    fb_prev_lw = fb_sc_on ? fb_cur_w : 0; fb_prev_lh = fb_sc_on ? fb_cur_h : 0;   /* SOMA_225_AJUSTES */
    if (fb_set_mode(w, h) != 0) return -19;
    fb_clear(0);
    fb_present_full();
#if !defined(SOMA_WEBSVC)
    { struct tcb *t = thread_current(); fb_user_tid = t ? t->tid : 0; }   /* SOMA_640_GITHUB */
#endif
    fb_user_owned = 1;
    return 0;
}
void fb_user_end(void)
{
    if (!fb_user_owned) return;
    fb_user_owned = 0;
    if (fb_prev_active) { fb_set_mode(fb_prev_w, fb_prev_h); if (fb_prev_lw) fb_set_logical(fb_prev_lw, fb_prev_lh); }   /* la GUI sigue creyendo que esta resolucion es la suya */
    else fb_restore_text_mode();                                 /* sin GUI: se vuelve a la consola de texto */
}
int fb_user_exclusive(void) { return fb_user_owned; }

#ifdef __x86_64__
static const uint8_t vga_mode3_seq[5] = { 0x03, 0x00, 0x03, 0x00, 0x02 };
static const uint8_t vga_mode3_crtc[25] = {
    0x5F, 0x4F, 0x50, 0x82, 0x55, 0x81, 0xBF, 0x1F,
    0x00, 0x4F, 0x0D, 0x0E, 0x00, 0x00, 0x00, 0x00,
    0x9C, 0x8E, 0x8F, 0x28, 0x1F, 0x96, 0xB9, 0xA3, 0xFF
};
static const uint8_t vga_mode3_gc[9] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x0E, 0x00, 0xFF };
static const uint8_t vga_mode3_ac[21] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x14, 0x07,
    0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F,
    0x0C, 0x00, 0x0F, 0x08, 0x00
};

static void vga_hardware_restore_mode3(void)
{
    outb(VGA_MISC_WRITE, 0x67);
    outb(VGA_SEQ_INDEX, 0x00); outb(VGA_SEQ_DATA, 0x01);
    for (uint8_t i = 1; i < 5; ++i) {
        outb(VGA_SEQ_INDEX, i); outb(VGA_SEQ_DATA, vga_mode3_seq[i]);
    }
    outb(VGA_SEQ_INDEX, 0x00); outb(VGA_SEQ_DATA, 0x03);

    outb(VGA_CRTC_INDEX, 0x11);
    uint8_t crtc11 = inb(VGA_CRTC_DATA);
    outb(VGA_CRTC_DATA, crtc11 & 0x7F);

    for (uint8_t i = 0; i < 25; ++i) {
        outb(VGA_CRTC_INDEX, i); outb(VGA_CRTC_DATA, vga_mode3_crtc[i]);
    }
    for (uint8_t i = 0; i < 9; ++i) {
        outb(VGA_GC_INDEX, i); outb(VGA_GC_DATA, vga_mode3_gc[i]);
    }
    inb(VGA_INSTAT_READ);
    for (uint8_t i = 0; i < 21; ++i) {
        outb(VGA_AC_INDEX, i); outb(VGA_AC_INDEX, vga_mode3_ac[i]);
    }
    outb(VGA_AC_INDEX, 0x20);

    outb(VGA_SEQ_INDEX, 0x02); outb(VGA_SEQ_DATA, 0x04);
    outb(VGA_SEQ_INDEX, 0x04); outb(VGA_SEQ_DATA, 0x06);
    outb(VGA_GC_INDEX, 0x04); outb(VGA_GC_DATA, 0x02);
    outb(VGA_GC_INDEX, 0x05); outb(VGA_GC_DATA, 0x00);
    outb(VGA_GC_INDEX, 0x06); outb(VGA_GC_DATA, 0x04);

    volatile uint8_t *font_dest = (volatile uint8_t *)0xA0000;
    for (int ch = 0; ch < 96; ++ch) {
        const uint8_t *glyph = font_get_glyph(ch + 32);
        for (int row = 0; row < 16; ++row) {
            font_dest[(ch + 32) * 32 + row] = glyph[row / 2];
        }
    }

    outb(VGA_SEQ_INDEX, 0x02); outb(VGA_SEQ_DATA, 0x03);
    outb(VGA_SEQ_INDEX, 0x04); outb(VGA_SEQ_DATA, 0x02);
    outb(VGA_GC_INDEX, 0x04); outb(VGA_GC_DATA, 0x00);
    outb(VGA_GC_INDEX, 0x05); outb(VGA_GC_DATA, 0x10);
    outb(VGA_GC_INDEX, 0x06); outb(VGA_GC_DATA, 0x0E);
}
#endif

void fb_restore_text_mode(void)
{
#ifdef __x86_64__
#ifndef SOMA_WEBSVC
    cb_suelta();                                                      /* SOMA_1602_CAMBIO_BUFER */
#endif
    if (fb_fw_mode) { fb_active = 0; bootfb_console_resume(); return; }   /* SOMA_154: no hay modo texto VGA en UEFI */
    bga_write(BGA_REG_ENABLE, BGA_DISABLED);
    vga_hardware_restore_mode3();
    fb_active = 0;
    console_clear();
#endif
}

int fb_is_active(void) { return fb_active; }

/* ====================================================================
 * PRIMITIVAS 2D DE ALTO RENDIMIENTO
 * ==================================================================== */

struct fb_clear_job { uint32_t *p; uint32_t color, n; };
static void fb_clear_part(int idx, int n, void *arg)
{
    struct fb_clear_job *j = (struct fb_clear_job *)arg;
    uint32_t a = (uint32_t)((uint64_t)j->n * (uint32_t)idx / (uint32_t)n) & ~15u, b = idx == n - 1 ? j->n : (uint32_t)((uint64_t)j->n * (uint32_t)(idx + 1) / (uint32_t)n) & ~15u;
    if (b > a) fast_fill_span(j->p + a, j->color, (int32_t)(b - a));
}
static void fb_clear_c(uint32_t color);
static int fb_clear_zona(uint32_t color, int imagen);
void fb_clear(uint32_t color) { fb_clear_c(tema_c(color, 0)); }   /* SOMA_502_TEMA */
static void fb_clear_c(uint32_t color)
{
    if (!fb_active) return;
    capa_base = 0;                                                    /* SOMA_1606 */
    if (fb_clear_zona(color, 0)) return;                              /* SOMA_807 */
    fb_cguard_drop();                /* SOMA_PARCHE_028_UI: el fondo guardado ya no vale */
    uint32_t *target = fb_target();
    uint32_t total = fb_cur_w * fb_cur_h;
    if (total >= 1024u * 1024u && smp_cpus() > 1) {               /* SOMA_164B_T480S: pantalla entera repartida entre los nucleos */
        struct fb_clear_job j = { target, color, total };
        smp_parallel(fb_clear_part, &j);
    } else fast_fill_span(target, color, (int32_t)total);
    fb_damage(0, 0, (int32_t)fb_cur_w, (int32_t)fb_cur_h);
    drawn_count = 0;                 /* todo es fondo ahora */
    drawn_valid = 1;
    drawn_bg = color;
}

/* SOMA_501_FONDO: el fondo del escritorio puede ser una imagen del tamano de la pantalla (gui_fondo.c). fb_clear_fondo y
 * fb_clear_changed_fondo hacen lo mismo que fb_clear y fb_clear_changed pero reponiendo la imagen; sin imagen (o de otro tamano,
 * p. ej. dibujando en un bufer propio), son las de siempre con el color dado. */
#define FB_BG_IMAGEN 0xFE0B1A2Bu
static const uint32_t *fb_fondo_px; static uint32_t fb_fondo_w, fb_fondo_h;
void fb_fondo_pon(const uint32_t *px, uint32_t w, uint32_t h) { fb_fondo_px = px; fb_fondo_w = w; fb_fondo_h = h; drawn_valid = 0; }
static int fb_fondo_vale(void) { return fb_fondo_px && fb_fondo_w == fb_cur_w && fb_fondo_h == fb_cur_h; }
/* SOMA_807_RECOMPONER_ZONA: con una zona puesta, borrar es poner el fondo (la imagen o el color) solo en la zona. Lo dibujado fuera
 * sigue como estaba (y en la lista de lo dibujado: el proximo borrado entero lo borra) */
static int fb_clear_zona(uint32_t color, int imagen)
{
    if (!zona_on || tg_on) return 0;
    int32_t x0 = zona_x0 < 0 ? 0 : zona_x0, y0 = zona_y0 < 0 ? 0 : zona_y0, x1 = zona_x1 > (int32_t)fb_cur_w ? (int32_t)fb_cur_w : zona_x1, y1 = zona_y1 > (int32_t)fb_cur_h ? (int32_t)fb_cur_h : zona_y1;
    if (x1 <= x0 || y1 <= y0) return 1;
    uint32_t *target = fb_target();
    for (int32_t y = y0; y < y1; ++y) {
        uint32_t *d = target + (uint32_t)y * fb_cur_w + (uint32_t)x0;
        if (imagen) memcpy(d, fb_fondo_px + (uint32_t)y * fb_cur_w + (uint32_t)x0, (size_t)(x1 - x0) * 4u);
        else fast_fill_span(d, color, x1 - x0);
    }
    fb_damage(x0, y0, x1 - x0, y1 - y0);
    return 1;
}
/* SOMA_921_BARRA_FLOTANTE: el fondo del escritorio (la imagen o el color) en un rectangulo, dentro del recorte de ahora: lo que se
 * ve entre las piezas de la barra, que ya no es una franja */
void fb_fondo_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color)
{
    if (!fb_active || w <= 0 || h <= 0) return;
    int32_t c0, c1, c2, c3; fb_get_clip(&c0, &c1, &c2, &c3);
    int32_t x0 = x < c0 ? c0 : x, y0 = y < c1 ? c1 : y, x1 = x + w > c2 ? c2 : x + w, y1 = y + h > c3 ? c3 : y + h;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > (int32_t)fb_cur_w) x1 = (int32_t)fb_cur_w;
    if (y1 > (int32_t)fb_cur_h) y1 = (int32_t)fb_cur_h;
    if (x1 <= x0 || y1 <= y0) return;
    uint32_t *target = fb_target();
    int imagen = fb_fondo_vale();
    color = tema_c(color, 0);                                          /* SOMA_927_TEMA_BARRA: sin imagen, el color del escritorio (como fb_clear) */
    for (int32_t yy = y0; yy < y1; ++yy) {
        uint32_t *d = target + (uint32_t)yy * fb_cur_w + (uint32_t)x0;
        if (imagen) memcpy(d, fb_fondo_px + (uint32_t)yy * fb_cur_w + (uint32_t)x0, (size_t)(x1 - x0) * 4u);
        else fast_fill_span(d, color, x1 - x0);
    }
    fb_damage(x0, y0, x1 - x0, y1 - y0);
}
void fb_clear_fondo(uint32_t color)
{
    if (!fb_active) return;
    if (!fb_fondo_vale()) { fb_clear(color); return; }
    capa_base = 0;                                                    /* SOMA_1606 */
    if (fb_clear_zona(color, 1)) return;                              /* SOMA_807 */
    fb_cguard_drop();
    uint32_t *target = fb_target();
    uint32_t total = fb_cur_w * fb_cur_h;
    for (uint32_t i = 0; i < total; ++i) target[i] = fb_fondo_px[i];
    fb_damage(0, 0, (int32_t)fb_cur_w, (int32_t)fb_cur_h);
    drawn_count = 0; drawn_valid = 1; drawn_bg = FB_BG_IMAGEN;
}
void fb_clear_changed_fondo(uint32_t color)
{
    if (!fb_active) return;
    if (!fb_fondo_vale()) { fb_clear_changed(color); return; }
    capa_base = 0;                                                    /* SOMA_1606 */
    if (fb_clear_zona(color, 1)) return;                              /* SOMA_807 */
    if (!drawn_valid || drawn_bg != FB_BG_IMAGEN) { fb_clear_fondo(color); return; }
    fb_cguard_drop();
    uint32_t *target = fb_target();
    struct fb_dirty_rect snap[FB_MAX_DIRTY_RECTS];
    int n = drawn_count;
    for (int i = 0; i < n; ++i) snap[i] = drawn_rects[i];
    drawn_count = 0;
    for (int i = 0; i < n; ++i) {
        int32_t w = snap[i].x1 - snap[i].x0;
        for (int32_t y = snap[i].y0; y < snap[i].y1; ++y) {
            uint32_t *d = target + y * fb_cur_w + snap[i].x0; const uint32_t *s = fb_fondo_px + y * fb_cur_w + snap[i].x0;
            for (int32_t x = 0; x < w; ++x) d[x] = s[x];
        }
        rect_add(dirty_rects, &dirty_count, snap[i].x0, snap[i].y0, snap[i].x1, snap[i].y1);
    }
}

/* Borra solo lo dibujado desde el ultimo borrado (y lo marca para presentar). Si no hay garantia
 * de que el resto sea fondo, hace un borrado completo. El llamador debe dibujar TODO su contenido
 * mediante primitivas que avisen del dano (o fb_damage) para que esto sea correcto. */
void fb_clear_changed(uint32_t color)
{
    if (!fb_active) return;
    color = tema_c(color, 0);                                            /* SOMA_502_TEMA */
    capa_base = 0;                                                    /* SOMA_1606 */
    if (fb_clear_zona(color, 0)) return;                              /* SOMA_807 */
    if (!drawn_valid || color != drawn_bg) { fb_clear_c(color); return; }
    fb_cguard_drop();

    uint32_t *target = fb_target();
    struct fb_dirty_rect snap[FB_MAX_DIRTY_RECTS];
    int n = drawn_count;

    for (int i = 0; i < n; ++i) snap[i] = drawn_rects[i];
    drawn_count = 0;
    for (int i = 0; i < n; ++i) {
        int32_t w = snap[i].x1 - snap[i].x0;
        for (int32_t y = snap[i].y0; y < snap[i].y1; ++y)
            fast_fill_span(target + y * fb_cur_w + snap[i].x0, color, w);
        /* hay que presentarlo (ahora es fondo), pero no cuenta como "dibujado" */
        rect_add(dirty_rects, &dirty_count, snap[i].x0, snap[i].y0, snap[i].x1, snap[i].y1);
    }
}

/* SOMA_1606_CAPA_ARRASTRE: una copia del bufer de dibujo a la que se vuelve reponiendo solo lo dibujado desde entonces. Es lo mismo que
 * fb_clear_changed, pero en vez de un color o la imagen del fondo pone la capa. capa_base = 1: el bufer es la capa salvo lo apuntado en
 * drawn_rects; cualquier otro borrado la pone a 0 y la siguiente reposicion es entera. Mientras hay capa, la lista de lo dibujado no
 * vale para los borrados de siempre (drawn_valid = 0): el primero que llegue sera entero. */
struct capa_ctx { const uint32_t *src; int32_t x, w; };
static void capa_rows(void *c, int32_t y0, int32_t y1)
{
    const struct capa_ctx *k = (const struct capa_ctx *)c;
    for (int32_t y = y0; y < y1; y++) memcpy(fb_backbuffer + (size_t)y * fb_cur_w + (size_t)k->x, k->src + (size_t)y * fb_cur_w + (size_t)k->x, (size_t)k->w * 4u);
}
int fb_capa_guarda(void)
{
    if (!fb_active || !fb_backbuffer || tg_on || zona_on || fb_otro_hilo()) return 0;
    if (capa_px && (capa_w != fb_cur_w || capa_h != fb_cur_h)) fb_capa_suelta();
    if (!capa_px) { capa_px = (uint32_t *)kmalloc((size_t)fb_cur_w * fb_cur_h * 4u); if (!capa_px) return 0; capa_w = fb_cur_w; capa_h = fb_cur_h; }
    struct cp_ctx k = { capa_px, fb_cur_w, 0, 0, (int32_t)fb_cur_w, 0 };
    fb_rows_run(copy_rows, &k, 0, (int32_t)fb_cur_h, (int64_t)fb_cur_w * fb_cur_h);
    drawn_count = 0; drawn_valid = 0; capa_base = 1;
    return 1;
}
int fb_capa_repone(void)
{
    if (!fb_active || !fb_backbuffer || !capa_px || capa_w != fb_cur_w || capa_h != fb_cur_h || tg_on || zona_on || fb_otro_hilo()) return 0;
    fb_cguard_drop();
    struct fb_dirty_rect snap[FB_MAX_DIRTY_RECTS]; int n = drawn_count;
    if (!capa_base) { n = 1; snap[0].x0 = 0; snap[0].y0 = 0; snap[0].x1 = (int32_t)fb_cur_w; snap[0].y1 = (int32_t)fb_cur_h; }
    else for (int i = 0; i < n; ++i) snap[i] = drawn_rects[i];
    for (int i = 0; i < n; ++i) {
        struct capa_ctx k = { capa_px, snap[i].x0, snap[i].x1 - snap[i].x0 };
        fb_rows_run(capa_rows, &k, snap[i].y0, snap[i].y1, (int64_t)k.w * (snap[i].y1 - snap[i].y0));
        rect_add(dirty_rects, &dirty_count, snap[i].x0, snap[i].y0, snap[i].x1, snap[i].y1);
    }
    drawn_count = 0; drawn_valid = 0; capa_base = 1;
    return 1;
}
void fb_capa_suelta(void) { if (capa_px) kfree(capa_px); capa_px = 0; capa_w = capa_h = 0; capa_base = 0; }
/* para comprobarla: se aparta el bufer con la cuenta de lo dibujado, se pinta otra cosa encima y se vuelve exactamente a donde estaba */
static uint32_t *capa_ap; static struct fb_dirty_rect capa_ap_r[FB_MAX_DIRTY_RECTS]; static int capa_ap_n, capa_ap_v, capa_ap_b;
int fb_capa_aparta(void)
{
    if (!fb_backbuffer || !capa_px || tg_on || zona_on || capa_ap) return 0;
    capa_ap = (uint32_t *)kmalloc((size_t)fb_cur_w * fb_cur_h * 4u);
    if (!capa_ap) return 0;
    memcpy(capa_ap, fb_backbuffer, (size_t)fb_cur_w * fb_cur_h * 4u);
    memcpy(capa_ap_r, drawn_rects, sizeof capa_ap_r); capa_ap_n = drawn_count; capa_ap_v = drawn_valid; capa_ap_b = capa_base;
    return 1;
}
void fb_capa_vuelve(void)
{
    if (!capa_ap) return;
    memcpy(fb_backbuffer, capa_ap, (size_t)fb_cur_w * fb_cur_h * 4u);
    kfree(capa_ap); capa_ap = 0;
    fb_damage(0, 0, (int32_t)fb_cur_w, (int32_t)fb_cur_h);
    memcpy(drawn_rects, capa_ap_r, sizeof capa_ap_r); drawn_count = capa_ap_n; drawn_valid = capa_ap_v; capa_base = capa_ap_b;
}
size_t fb_capa_bytes(void) { return capa_px ? (size_t)capa_w * capa_h * 4u : 0; }

/* ---- Verificador (depuracion): pixeles distintos del fondo FUERA de lo marcado como sucio ---- */
volatile int fb_verify_enabled = 0;
static uint32_t verify_frames, verify_bad_total, verify_bad_worst;

int32_t fb_verify_box[4] = { 1 << 30, 1 << 30, -1, -1 };   /* SOMA_209: caja de los pixeles sueltos vistos */
uint32_t fb_debug_verify(uint32_t bg)
{
    if (!fb_active || !fb_backbuffer) return 0;
    uint32_t bad = 0;
    for (uint32_t y = 0; y < fb_cur_h; ++y) {
        for (uint32_t x = 0; x < fb_cur_w; ++x) {
            if (((fb_backbuffer[y * fb_cur_w + x] ^ bg) & 0x00FFFFFFu) == 0) continue;
            int inside = 0;
            for (int i = 0; i < dirty_count; ++i) {
                if ((int32_t)x >= dirty_rects[i].x0 && (int32_t)x < dirty_rects[i].x1 &&
                    (int32_t)y >= dirty_rects[i].y0 && (int32_t)y < dirty_rects[i].y1) { inside = 1; break; }
            }
            if (!inside) { bad++; if ((int32_t)x < fb_verify_box[0]) fb_verify_box[0] = (int32_t)x; if ((int32_t)y < fb_verify_box[1]) fb_verify_box[1] = (int32_t)y; if ((int32_t)x > fb_verify_box[2]) fb_verify_box[2] = (int32_t)x; if ((int32_t)y > fb_verify_box[3]) fb_verify_box[3] = (int32_t)y; }
        }
    }
    verify_frames++;
    verify_bad_total += bad;
    if (bad > verify_bad_worst) verify_bad_worst = bad;
    return bad;
}

/* SOMA_209: pixeles en los que la pantalla real no coincide con el backbuffer tras un volcado (sin contar el puntero). Solo para
 * comprobar el volcado por zonas; leer la VRAM es lento. */
uint32_t fb_debug_vram_diff(void)
{
    if (!fb_mapped || !fb_backbuffer || !FB_HW_NATIVE() || fb_sc_on) return 0;
    uint32_t bad = 0;
    for (uint32_t y = 0; y < fb_cur_h; ++y) for (uint32_t x = 0; x < fb_cur_w; ++x) {
        if (cursor_drawn_visible && (int32_t)x >= cursor_drawn_x && (int32_t)x < cursor_drawn_x + cursor_overlay_w &&
            (int32_t)y >= cursor_drawn_y && (int32_t)y < cursor_drawn_y + cursor_overlay_h) continue;
        if ((fb_vram[y * fb_cur_w + x] ^ fb_backbuffer[y * fb_cur_w + x]) & 0x00FFFFFFu) bad++;
    }
    return bad;
}

void fb_debug_stats(uint32_t *frames, uint32_t *bad_total, uint32_t *bad_worst)
{
    if (frames) *frames = verify_frames;
    if (bad_total) *bad_total = verify_bad_total;
    if (bad_worst) *bad_worst = verify_bad_worst;
}

void fb_draw_pixel(uint32_t x, uint32_t y, uint32_t color)
{
    color = tema_c(color, 0);                       /* SOMA_502_TEMA */
    if (!fb_active) return;
    if ((int32_t)x < clip_x0 || (int32_t)x >= clip_x1 ||
        (int32_t)y < clip_y0 || (int32_t)y >= clip_y1) return;

    fb_target()[y * fb_cur_w + x] = color;
    fb_damage((int32_t)x, (int32_t)y, 1, 1);
}

/* SOMA_164D_T480S: rellenos, cajas redondeadas y sombras grandes por franjas de filas entre los nucleos (cada fila es
 * independiente; mismo resultado). Solo para areas grandes: en las pequenas no compensa despertar a los demas. */
static int64_t fb_par_min = 65536;                                       /* SOMA_1642_AHORRO_A_PRUEBA: desde cuantos puntos se reparte un dibujo entre los nucleos (ahorro reparto N) */
int64_t fb_reparto(int64_t n) { if (n > 0) fb_par_min = n; return fb_par_min; }
#define FB_PAR_MIN_PX fb_par_min
struct fb_rows_par { fb_rows_fn fn; void *ctx; int32_t y0, y1; };
static void fb_rows_par_part(int idx, int n, void *arg)
{
    struct fb_rows_par *j = (struct fb_rows_par *)arg;
    int32_t h = j->y1 - j->y0;
    j->fn(j->ctx, j->y0 + (int32_t)((int64_t)h * idx / n), j->y0 + (int32_t)((int64_t)h * (idx + 1) / n));
}
static void fb_rows_run_min(fb_rows_fn fn, void *ctx, int32_t y0, int32_t y1, int64_t area, int64_t min)
{
    if (area >= min && y1 - y0 >= 16 && smp_cpus() > 1) { struct fb_rows_par j = { fn, ctx, y0, y1 }; smp_parallel(fb_rows_par_part, &j); }
    else fn(ctx, y0, y1);
}
static void fb_rows_run(fb_rows_fn fn, void *ctx, int32_t y0, int32_t y1, int64_t area) { fb_rows_run_min(fn, ctx, y0, y1, area, FB_PAR_MIN_PX); }
struct fr_ctx { uint32_t *t; int32_t cx, cw; uint32_t color; };
static void fill_rows(void *c, int32_t y0, int32_t y1)
{
    struct fr_ctx *f = (struct fr_ctx *)c;
    for (int32_t y = y0; y < y1; ++y) fast_fill_span(f->t + (uint32_t)y * fb_cur_w + (uint32_t)f->cx, f->color, f->cw);
}
void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color)
{
    color = tema_c(color, 0);                       /* SOMA_502_TEMA */
    if (!fb_active) return;
    FIRMA(x, y, w, h, 1ull << 32 | color);
    int32_t cx = (int32_t)x, cy = (int32_t)y, cw = (int32_t)w, ch = (int32_t)h;
    if (!clip_rect(&cx, &cy, &cw, &ch)) return;

    fb_damage(cx, cy, cw, ch);
    struct fr_ctx f = { fb_target(), cx, cw, color };
    fb_rows_run_min(fill_rows, &f, cy, cy + ch, (int64_t)cw * ch, 4 * FB_PAR_MIN_PX);   /* relleno simple: solo si es muy grande */
}

void fb_draw_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color)
{
    if (!fb_active || w == 0 || h == 0) return;
    fb_fill_rect(x, y, w, 2, color);
    fb_fill_rect(x, y + h - 2, w, 2, color);
    fb_fill_rect(x, y, 2, h, color);
    fb_fill_rect(x + w - 2, y, 2, h, color);
}

/* ====================================================================
 * COMPOSICIÓN ALFA
 * ==================================================================== */

uint32_t fb_blend_color(uint32_t bg, uint32_t fg)
{
    uint32_t a = (fg >> 24) & 0xFF;
    if (a == 0) return bg;
    if (a == 255) return fg | 0xFF000000;

    /* (v + 1 + (v >> 8)) >> 8, la division exacta por 255. SOMA_1114: rojo y azul en la misma cuenta (no se tocan: cada uno cabe en 16 bits) */
    uint32_t inv_a = 255 - a;
    uint32_t rb = (fg & 0xFF00FFu) * a + (bg & 0xFF00FFu) * inv_a + 0x10001u, g = ((fg >> 8) & 0xFFu) * a + ((bg >> 8) & 0xFFu) * inv_a + 1u;
    rb = ((rb + ((rb >> 8) & 0xFF00FFu)) >> 8) & 0xFF00FFu; g = (g + (g >> 8)) & 0xFF00u;
    return 0xFF000000u | rb | g;
}

static void alpha_rows(void *c, int32_t y0, int32_t y1)
{
    struct fr_ctx *f = (struct fr_ctx *)c;
    uint32_t fa = f->color >> 24; const struct fb_simd *s = fa && fa < 255 ? simd() : 0;   /* SOMA_1635 */
    for (int32_t y = y0; y < y1; ++y) {
        uint32_t *row = f->t + (uint32_t)y * fb_cur_w + (uint32_t)f->cx;
        if (s) { s->velo(row, f->color, f->cw); continue; }
        uint32_t v = ~row[0], r = 0;                                          /* SOMA_1114: bajo un velo casi todo es liso: si el punto es como el anterior, sale lo mismo */
        for (int32_t i = 0; i < f->cw; ++i) { if (row[i] != v) { v = row[i]; r = fb_blend_color(v, f->color); } row[i] = r; }
    }
}
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color)
{
    color = tema_c(color, 1);                       /* SOMA_502_TEMA */
    if (!fb_active) return;
    FIRMA(x, y, w, h, 2ull << 32 | color);
    int32_t cx = x, cy = y, cw = w, ch = h;
    if (!clip_rect(&cx, &cy, &cw, &ch)) return;

    fb_damage(cx, cy, cw, ch);
    struct fr_ctx f = { fb_target(), cx, cw, color };
    fb_rows_run(alpha_rows, &f, cy, cy + ch, (int64_t)cw * ch);   /* SOMA_168B: velo de pantalla completa repartido */
}

/* ====================================================================
 * GEOMETRÍA: BORDES REDONDEADOS, CÍRCULOS Y DEGRADADOS
 * ==================================================================== */

/* ====================================================================
 * SOMA_PARCHE_028_UI: geometria suavizada (antialias), sombras difusas y esquinas redondeadas de ventana.
 * Solo enteros. Todas respetan el recorte (scissor) y registran el area sucia.
 * ==================================================================== */
static uint32_t ui_isqrt64(uint64_t v)
{
    uint64_t r = 0, bit = 1ULL << 62;
    while (bit > v) bit >>= 2;
    while (bit) { if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1; bit >>= 2; }
    return (uint32_t)r;
}
/* distancia*256 del centro del pixel (i,j) de la esquina al centro del arco de radio r */
static inline int32_t ui_corner_d256(int32_t r, int32_t i, int32_t j)
{
    int32_t a = 2 * (r - i) - 1, b = 2 * (r - j) - 1;
    return (int32_t)ui_isqrt64(((uint64_t)((int64_t)a * a + (int64_t)b * b)) << 14);
}
static inline uint32_t ui_cov(int32_t r256, int32_t d256)       /* cobertura 0..256 de un disco de radio r256/256 */
{
    int32_t c = r256 + 128 - d256;
    return c <= 0 ? 0u : (c >= 256 ? 256u : (uint32_t)c);
}
static inline void ui_mix(uint32_t *p, uint32_t rgb, uint32_t a)   /* a: 0..256 */
{
    if (a >= 256u) { *p = rgb & 0x00FFFFFFu; return; }
    if (!a) return;
    uint32_t d = *p, ia = 256u - a;
    uint32_t rb = (((rgb & 0x00FF00FFu) * a + (d & 0x00FF00FFu) * ia) >> 8) & 0x00FF00FFu;
    uint32_t g  = (((rgb & 0x0000FF00u) * a + (d & 0x0000FF00u) * ia) >> 8) & 0x0000FF00u;
    *p = rb | g;
}
static inline void ui_px(int32_t x, int32_t y, uint32_t rgb, uint32_t a)
{
    if (x < clip_x0 || x >= clip_x1 || y < clip_y0 || y >= clip_y1) return;
    ui_mix(fb_target() + (uint32_t)y * fb_cur_w + (uint32_t)x, rgb, a);
}
static void ui_span(int32_t x0, int32_t x1, int32_t y, uint32_t rgb, uint32_t a)   /* [x0,x1) */
{
    if (y < clip_y0 || y >= clip_y1) return;
    if (x0 < clip_x0) x0 = clip_x0;
    if (x1 > clip_x1) x1 = clip_x1;
    if (x1 <= x0 || !a) return;
    uint32_t *row = fb_target() + (uint32_t)y * fb_cur_w;
    if (a >= 256u) { fast_fill_span(row + x0, rgb & 0x00FFFFFFu, x1 - x0); return; }
    const struct fb_simd *s = x1 - x0 >= 8 ? simd() : 0; if (s) { s->tramo(row + x0, rgb, x1 - x0, a); return; }   /* SOMA_1635 */
    for (int32_t x = x0; x < x1; ++x) ui_mix(row + x, rgb, a);
}
/* SOMA_190: primer i (0..r) de la fila j de la esquina con cobertura > 0 (busqueda binaria: la distancia decrece con i) */
static inline int32_t ui_corner_first(int32_t r, int32_t j)
{
    int32_t lo = 0, hi = r;
    while (lo < hi) {
        int32_t m = (lo + hi) >> 1;
        if (ui_cov(r * 256, ui_corner_d256(r, m, j)) > 0u) hi = m; else lo = m + 1;
    }
    return lo;
}
/* relleno redondeado con antialias; alpha 0..256 */
struct rrf_ctx { int32_t x, y, w, h, r; uint32_t rgb, alpha; };
static void rr_fill_rows(void *ctx, int32_t y0, int32_t y1)
{
    struct rrf_ctx *c = (struct rrf_ctx *)ctx;
    int32_t x = c->x, y = c->y, w = c->w, h = c->h, r = c->r; uint32_t rgb = c->rgb, alpha = c->alpha;
    for (int32_t py = y0; py < y1; ++py) {
        int32_t row = py - y;
        int32_t j = row < r ? row : (row >= h - r ? h - 1 - row : -1);
        if (j < 0) { ui_span(x, x + w, py, rgb, alpha); continue; }
        int32_t i = ui_corner_first(r, j);
        for (; i < r; ++i) {
            uint32_t cv = ui_cov(r * 256, ui_corner_d256(r, i, j));
            if (cv >= 256u) break;
            if (cv) { uint32_t a = (cv * alpha) >> 8; ui_px(x + i, py, rgb, a); ui_px(x + w - 1 - i, py, rgb, a); }
        }
        ui_span(x + i, x + w - i, py, rgb, alpha);
    }
}
static void ui_rr_fill(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t rgb, uint32_t alpha)
{
    if (!fb_active || w <= 0 || h <= 0 || !alpha) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r < 0) r = 0;
    int32_t cx = x, cy = y, cw = w, ch = h;
    if (!clip_rect(&cx, &cy, &cw, &ch)) return;
    fb_damage(cx, cy, cw, ch);
    struct rrf_ctx c = { x, y, w, h, r, rgb, alpha };
    fb_rows_run(rr_fill_rows, &c, cy, cy + ch, (int64_t)cw * ch);
}
/* contorno redondeado de 1 px con antialias; alpha 0..256 */
static void ui_rr_stroke(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t rgb, uint32_t alpha)
{
    if (!fb_active || w <= 1 || h <= 1 || !alpha) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r < 0) r = 0;
    int32_t cx = x, cy = y, cw = w, ch = h;
    if (!clip_rect(&cx, &cy, &cw, &ch)) return;
    fb_damage(cx, cy, cw, ch);
    ui_span(x + r, x + w - r, y, rgb, alpha);
    ui_span(x + r, x + w - r, y + h - 1, rgb, alpha);
    for (int32_t py = (y + r > cy ? y + r : cy); py < y + h - r && py < cy + ch; ++py) { ui_px(x, py, rgb, alpha); ui_px(x + w - 1, py, rgb, alpha); }
    for (int32_t j = 0; j < r; ++j) {
        int32_t yt = y + j, yb = y + h - 1 - j;
        if ((yt < clip_y0 || yt >= clip_y1) && (yb < clip_y0 || yb >= clip_y1)) continue;
        /* SOMA_190: la distancia al centro de la esquina baja al aumentar i: solo el anillo de 1 px tiene cobertura distinta (antes se recorrian
         * los r*r pixeles de la esquina con una raiz cuadrada cada uno: cajas grandes con radio enorme tardaban segundos en maquinas lentas) */
        for (int32_t i = ui_corner_first(r, j); i < r; ++i) {
            int32_t d = ui_corner_d256(r, i, j);
            uint32_t co = ui_cov(r * 256, d), ci = ui_cov((r - 1) * 256, d);
            if (ci >= 256u) break;
            if (co <= ci) continue;
            uint32_t a = ((co - ci) * alpha) >> 8;
            ui_px(x + i, yt, rgb, a); ui_px(x + w - 1 - i, yt, rgb, a);
            ui_px(x + i, yb, rgb, a); ui_px(x + w - 1 - i, yb, rgb, a);
        }
    }
}

void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t color)
{
    if (!fb_active || w <= 0 || h <= 0) return;
    if (r <= 0) { fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, color); return; }
    FIRMA(x, y, w, h, 3ull << 48 | (uint64_t)(uint32_t)r << 32 | color);
    ui_rr_fill(x, y, w, h, r, tema_c(color, 0), 256u);      /* SOMA_504_APARIENCIA: tambien con el tema claro (era la franja oscura del titulo) */
}

void fb_draw_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t color)
{
    if (!fb_active || w <= 0 || h <= 0) return;
    if (r <= 0) { fb_draw_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, color); return; }
    ui_rr_stroke(x, y, w, h, r, tema_c(color, 0), 256u);    /* SOMA_504_APARIENCIA */
}

/* variantes con alfa: argb = 0xAARRGGBB (AA 0 se toma como opaco, igual que el resto de primitivas) */
static inline uint32_t ui_alpha_of(uint32_t argb) { uint32_t a = argb >> 24; return a ? (a * 256u + 127u) / 255u : 256u; }
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb)
{
    argb = tema_c(argb, 1);                       /* SOMA_502_TEMA */
    FIRMA(x, y, w, h, 4ull << 48 | (uint64_t)(uint32_t)r << 32 | argb);
    ui_rr_fill(x, y, w, h, r, argb & 0x00FFFFFFu, ui_alpha_of(argb));
}
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb)
{
    argb = tema_c(argb, 1);                       /* SOMA_502_TEMA */
    FIRMA(x, y, w, h, 5ull << 48 | (uint64_t)(uint32_t)r << 32 | argb);
    ui_rr_stroke(x, y, w, h, r, argb & 0x00FFFFFFu, ui_alpha_of(argb));
}

/* Sombra difusa de una caja redondeada (x,y,w,h,r), como box-shadow de CSS: desplazada (dx,dy), agrandada `spread` px y
 * desenfocada `blur` px. No pinta debajo de la propia caja (su fondo la tapa), asi que el coste es solo el del halo. */
/* SOMA_PARCHE_028_UI: la forma de una sombra solo depende de su geometria, no de donde se dibuje. Se calcula una vez como
 * mascara de alfa (8 bits) y se reutiliza: las ventanas y las tarjetas de las paginas se repintan en cada fotograma con el
 * mismo tamano, asi que el coste por fotograma queda en una mezcla por pixel del halo (sin raices ni divisiones). */
/* SOMA_518_SOMBRAS: la mascara ya no depende del tamano de la caja. Una sombra de caja redondeada son cuatro esquinas iguales y
 * bordes rectos con el mismo perfil, asi que basta con la de una caja minima ((2K+1) x (2K+1), K = desenfoque + radio): la columna
 * y la fila del centro son el perfil del borde. Al pintar, cada pixel se lleva a esa mascara (esquina, borde o centro). Antes la
 * mascara era del tamano de la ventana (un millon de bytes que recalcular) y, con mas ventanas que huecos en la cache (6), se
 * recalculaban todas en cada fotograma: con 10 ventanas abiertas, 50 ms de cada fotograma de 100 eran sombras. */
#define SHC_N 8
struct shc { int32_t rr, blur; uint32_t a; int32_t k, bw; uint8_t *m; uint32_t cap; uint32_t use; };
static struct shc shc_tab[SHC_N]; static uint32_t shc_clock;
static struct shc *shadow_mask(int32_t rr, int32_t blur, uint32_t amax)
{
    struct shc *slot = 0;
    for (int i = 0; i < SHC_N; ++i) {
        struct shc *s = &shc_tab[i];
        if (s->m && s->rr == rr && s->blur == blur && s->a == amax) { s->use = ++shc_clock; return s; }
        if (!slot || (slot->m && (!s->m || s->use < slot->use))) slot = s;
    }
    int32_t k = blur + rr, bw = 2 * k + 1;
    uint32_t need = (uint32_t)bw * (uint32_t)bw;
    if (slot->cap < need) { if (slot->m) kfree(slot->m); slot->m = (uint8_t *)kmalloc(need); slot->cap = slot->m ? need : 0; if (!slot->m) return 0; }
    slot->rr = rr; slot->blur = blur; slot->a = amax; slot->k = k; slot->bw = bw; slot->use = ++shc_clock;
    int32_t ix0 = k, ix1 = k + 1, lim16 = k * 16;                 /* caja canonica: ancho 2*rr+1, una sola columna recta */
    uint8_t lut[96 * 16 + 1];
    for (int32_t o = 0; o <= blur * 16; ++o) { uint32_t t = (uint32_t)(blur * 16 - o); uint32_t v = (uint32_t)(((uint64_t)amax * t * t) / ((uint64_t)blur * blur * 256u)); lut[o] = (uint8_t)(v > 255u ? 255u : v); }
    for (int32_t py = 0; py < bw; ++py) {
        int32_t ddy = py < ix0 ? ix0 - py : (py >= ix1 ? py - ix1 + 1 : 0);
        uint8_t *row = slot->m + (uint32_t)py * (uint32_t)bw;
        for (int32_t px = 0; px < bw; ++px) {
            int32_t ddx = px < ix0 ? ix0 - px : (px >= ix1 ? px - ix1 + 1 : 0), d16;
            if (!ddx) d16 = ddy * 16; else if (!ddy) d16 = ddx * 16; else d16 = (int32_t)ui_isqrt64(((uint64_t)(ddx * ddx + ddy * ddy)) << 8);
            int32_t o16 = d16 - rr * 16; uint32_t al;
            if (d16 >= lim16) al = 0; else if (o16 <= 0) al = amax > 255u ? 255u : amax; else al = o16 >= blur * 16 ? 0u : lut[o16];
            row[px] = (uint8_t)al;
        }
    }
    return slot;
}
/* bx,by,sbw,sbh: la caja de la sombra en pantalla (caja + spread + desenfoque) */
struct shd_ctx { struct shc *m; uint32_t *target; int32_t x, y, w, h, r, bx, by, sbw, sbh, cx, cw; uint32_t rgb; };
/* pixel u de una sombra de n px (n >= 2k) -> columna de la mascara: esquina, centro (perfil del borde) o la otra esquina */
static inline int32_t shd_map(int32_t u, int32_t n, int32_t k) { return u < k ? u : (u >= n - k ? u - (n - (2 * k + 1)) : k); }
static void shadow_rows(void *ctx, int32_t y0, int32_t y1)
{
    struct shd_ctx *c = (struct shd_ctx *)ctx;
    int32_t k = c->m->k, mbw = c->m->bw;
    const struct fb_simd *v = simd(); int32_t m0 = c->bx + k, m1 = c->bx + c->sbw - k, fin = c->cx + c->cw;   /* SOMA_1635: entre m0 y m1, toda la fila con la misma cobertura */
    for (int32_t py = y0; py < y1; ++py) {
        /* tramo tapado por la propia caja en esta fila (no se pinta: su fondo la cubre) */
        int32_t hx0 = 0, hx1 = 0;
        if (py >= c->y && py < c->y + c->h) { int32_t row = py - c->y, ins = (row < c->r || row >= c->h - c->r) ? c->r : 0; hx0 = c->x + ins; hx1 = c->x + c->w - ins; }
        const uint8_t *mr = c->m->m + (uint32_t)shd_map(py - c->by, c->sbh, k) * (uint32_t)mbw;
        uint32_t *row = c->target + (uint32_t)py * fb_cur_w;
        for (int32_t px = c->cx; px < c->cx + c->cw; ++px) {
            if (px >= hx0 && px < hx1) { px = hx1 - 1; continue; }
            if (v && px >= m0 && px < m1) {
                int32_t e = m1 < fin ? m1 : fin; if (px < hx0 && e > hx0) e = hx0;
                uint32_t a = mr[k];
                if (a) v->tramo(row + px, c->rgb, e - px, a);
                px = e - 1; continue;
            }
            uint32_t al = mr[shd_map(px - c->bx, c->sbw, k)];
            if (al) ui_mix(row + px, c->rgb, al);
        }
    }
}
void fb_draw_box_shadow(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int32_t dx, int32_t dy, int32_t spread, int32_t blur, uint32_t argb)
{
    if (!fb_active || w <= 0 || h <= 0) return;
    if (blur < 1) blur = 1;
    if (blur > 96) blur = 96;
    uint32_t amax = ui_alpha_of(argb), rgb = argb & 0x00FFFFFFu;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r < 0) r = 0;
    int32_t sw = w + 2 * spread, sh = h + 2 * spread;
    if (sw <= 0 || sh <= 0) return;
    int32_t rr = r + spread;
    if (rr > sw / 2) rr = sw / 2;
    if (rr > sh / 2) rr = sh / 2;
    if (rr < 1) rr = 1;
    { int32_t q[6] = { w, h, r, spread, blur, rr }; (void)q; FIRMA(x + dx - spread - blur, y + dy - spread - blur, sw + 2 * blur, sh + 2 * blur, fb_firma_de(argb + 6ull * ((uint64_t)(uint32_t)dx << 32 | (uint32_t)dy), q, sizeof q)); }
    struct shc *m = shadow_mask(rr, blur, amax);
    if (!m) return;
    int32_t bx = x + dx - spread - blur, by = y + dy - spread - blur, sbw = sw + 2 * blur, sbh = sh + 2 * blur;
    int32_t cx = bx, cy = by, cw = sbw, ch = sbh;
    if (!clip_rect(&cx, &cy, &cw, &ch)) return;
    fb_damage(cx, cy, cw, ch);
    struct shd_ctx c = { m, fb_target(), x, y, w, h, r, bx, by, sbw, sbh, cx, cw, rgb };
    fb_rows_run(shadow_rows, &c, cy, cy + ch, (int64_t)cw * ch);
}
void fb_draw_shadow(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int32_t blur, int32_t off_y, uint32_t argb)
{
    if (blur <= 0) return;
    fb_draw_box_shadow(x, y, w, h, r, 0, off_y, 0, blur, argb);
}

/* Linea gruesa suavizada (capsula). Coordenadas y grosor en 1/16 de pixel. Con los dos extremos iguales dibuja un disco. */
void fb_line_aa(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t width16, uint32_t argb)
{
    argb = tema_c(argb, 1);                       /* SOMA_502_TEMA */
    if (!fb_active || width16 <= 0) return;
    uint32_t amax = ui_alpha_of(argb), rgb = argb & 0x00FFFFFFu;
    int32_t hw = width16 / 2;
    int32_t minx = (x0 < x1 ? x0 : x1) - hw - 16, maxx = (x0 > x1 ? x0 : x1) + hw + 16;
    int32_t miny = (y0 < y1 ? y0 : y1) - hw - 16, maxy = (y0 > y1 ? y0 : y1) + hw + 16;
    int32_t bx = minx >> 4, by = miny >> 4, bw = (maxx >> 4) - bx + 1, bh = (maxy >> 4) - by + 1;
    int32_t cx = bx, cy = by, cw = bw, ch = bh;
    if (!clip_rect(&cx, &cy, &cw, &ch)) return;
    fb_damage(cx, cy, cw, ch);
    uint32_t *target = fb_target();
    int64_t vx = x1 - x0, vy = y1 - y0, len2 = vx * vx + vy * vy;
    int64_t ll = (int64_t)hw * 16 + 128;                              /* SOMA_798: la cobertura es ll - d (d en 1/256 px) */
    if (ll <= 0) return;
    uint64_t ll2 = (uint64_t)(ll * ll); int64_t lk = (ll * ll + 255) / 256, lf2 = ll > 255 ? (ll - 255) * (ll - 255) : -1;
    for (int32_t py = cy; py < cy + ch; ++py) {
        uint32_t *row = target + (uint32_t)py * fb_cur_w;
        int64_t qy = (int64_t)py * 16 + 8 - y0;
        for (int32_t px = cx; px < cx + cw; ++px) {
            int64_t qx = (int64_t)px * 16 + 8 - x0, d2;
            if (len2 == 0) d2 = qx * qx + qy * qy;
            else {
                int64_t t = qx * vx + qy * vy;
                if (t <= 0) d2 = qx * qx + qy * qy;
                else if (t >= len2) { int64_t ex = qx - vx, ey = qy - vy; d2 = ex * ex + ey * ey; }
                else { int64_t cr = qx * vy - qy * vx, c2 = cr * cr; if (c2 >= lk * len2) continue; d2 = c2 / len2; }   /* SOMA_798: lejos, sin dividir */
            }
            /* SOMA_798_JUEGOTECA_FLUIDA: la raiz cuadrada (32 vueltas) se hacia en todos los puntos de la caja de la linea, tambien en
             * los que quedan lejos (en una diagonal, casi todos) y en los del centro. Ahora solo en el borde: d = raiz(v) entera,
             * asi que la cobertura c = L - d es <= 0 si v >= L*L, y >= 256 si v < (L-255)^2. Sale exactamente lo mismo */
            uint64_t v = (uint64_t)d2 << 8;
            if (v >= ll2) continue;
            uint32_t a;
            if ((int64_t)v < lf2) a = amax;
            else {
                int32_t d = (int32_t)ui_isqrt64(v);                 /* 1/256 px */
                int32_t c = (hw * 16 + 128 - d);                    /* cobertura *256 */
                if (c <= 0) continue;
                a = c >= 256 ? amax : ((uint32_t)c * amax) >> 8;
            }
            ui_mix(row + px, rgb, a);
        }
    }
}

/* ---- Esquinas redondeadas de ventana -------------------------------------------------------------
 * Las aplicaciones pintan su cuerpo como un rectangulo. Para que la ventana conserve las esquinas inferiores
 * redondeadas, el gestor guarda el fondo de esas esquinas ANTES de dibujar la ventana (fb_cguard_capture) y lo
 * recompone por fuera del arco DESPUES (fb_cguard_apply), trazando ademas el borde. fb_cguard_keep deja la guarda
 * de la ventana activa registrada: fb_present la reaplica si la aplicacion repinta su cuerpo entre dos fotogramas. */
static void cg_copy(uint32_t *dst, int32_t x, int32_t y, int32_t r)
{
    uint32_t *target = fb_target();
    for (int32_t j = 0; j < r; ++j) for (int32_t i = 0; i < r; ++i) {
        int32_t px = x + i, py = y + j;
        dst[j * FB_CGUARD_R + i] = (px >= 0 && py >= 0 && px < (int32_t)fb_cur_w && py < (int32_t)fb_cur_h) ? target[(uint32_t)py * fb_cur_w + (uint32_t)px] : 0u;
    }
}
void fb_cguard_capture(struct fb_cguard *g, int32_t x, int32_t y, int32_t w, int32_t h, int32_t r)
{
    if (!g) return;
    g->valid = 0;
    if (!fb_active || r <= 0 || w < 2 * r || h < 2 * r) return;
    if (r > FB_CGUARD_R) r = FB_CGUARD_R;
    g->x = x; g->y = y; g->w = w; g->h = h; g->r = r; g->border = 0; g->applied = 0;
    cg_copy(g->save[0], x, y + h - r, r);
    cg_copy(g->save[1], x + w - r, y + h - r, r);
    g->valid = 1;
}
static void cg_apply(struct fb_cguard *g, int force)
{
    if (!g || !g->valid || !fb_active) return;
    uint32_t *target = fb_target();
    int32_t r = g->r; uint32_t brgb = g->border & 0x00FFFFFFu, ba = (g->border >> 24) ? ui_alpha_of(g->border) : 0u;
    int touched = 0;
    for (int side = 0; side < 2; ++side) {
        int32_t ox = side ? g->x + g->w - r : g->x, oy = g->y + g->h - r;
        for (int32_t j = 0; j < r; ++j) for (int32_t i = 0; i < r; ++i) {
            int32_t px = ox + i, py = oy + j;
            if (px < 0 || py < 0 || px >= (int32_t)fb_cur_w || py >= (int32_t)fb_cur_h) continue;
            if (zona_on && !zona_tiene(px, py)) continue;                    /* SOMA_807: fuera de la zona ya esta hecho */
            int32_t ci = side ? r - 1 - i : i, cj = r - 1 - j;                /* indices desde el vertice exterior */
            int32_t d = ui_corner_d256(r, ci, cj);
            uint32_t co = ui_cov(r * 256, d);
            uint32_t *p = target + (uint32_t)py * fb_cur_w + (uint32_t)px, *res = &g->res[side][j * FB_CGUARD_R + i];
            if (co >= 256u && !ba) continue;
            uint32_t cur = *p & 0x00FFFFFFu;
            if (!force && g->applied && cur == *res) continue;                /* ya recompuesto: no acumular */
            uint32_t v = cur;
            if (ba) { uint32_t cin = ui_cov((r - 1) * 256, d); if (co > cin) { uint32_t t = v; ui_mix(&t, brgb, ((co - cin) * ba) >> 8); v = t; } }
            if (co < 256u) { uint32_t t = g->save[side][j * FB_CGUARD_R + i] & 0x00FFFFFFu; ui_mix(&t, v, co); v = t; }
            if (co >= 256u && v == cur) { *res = v; continue; }
            *p = v; *res = v; touched = 1;
        }
    }
    g->applied = 1;
    if (touched) { vg_calla++; fb_damage(g->x, g->y + g->h - r, r, r); fb_damage(g->x + g->w - r, g->y + g->h - r, r, r); vg_calla--; }   /* SOMA_804: las esquinas, aparte */
}
void fb_cguard_apply(struct fb_cguard *g, uint32_t border_argb)
{
    border_argb = tema_c(border_argb, 1);                       /* SOMA_502_TEMA */
    if (!g || !g->valid) return;
    g->border = border_argb;
    cg_apply(g, 1);
}
static struct fb_cguard cg_kept;
void fb_cguard_keep(const struct fb_cguard *g)
{
    if (zona_on) {                                                    /* SOMA_807: de la zona, lo nuevo; fuera, lo guardado */
        if (!g || !g->valid || !cg_kept.valid || g->x != cg_kept.x || g->y != cg_kept.y || g->w != cg_kept.w || g->h != cg_kept.h || g->r != cg_kept.r) { zona_fallo = 1; return; }
        int32_t r = g->r;
        for (int side = 0; side < 2; ++side) {
            int32_t ox = side ? g->x + g->w - r : g->x, oy = g->y + g->h - r;
            for (int32_t j = 0; j < r; ++j) for (int32_t i = 0; i < r; ++i) if (zona_tiene(ox + i, oy + j)) {
                cg_kept.save[side][j * FB_CGUARD_R + i] = g->save[side][j * FB_CGUARD_R + i];
                cg_kept.res[side][j * FB_CGUARD_R + i] = g->res[side][j * FB_CGUARD_R + i];
            }
        }
        cg_kept.border = g->border;
        return;
    }
    if (!g || !g->valid) { cg_kept.valid = 0; return; }
    memcpy(&cg_kept, g, sizeof cg_kept);
}
static void fb_cguard_present(void) { if (cg_kept.valid) cg_apply(&cg_kept, 0); }
/* SOMA_807: tras mezclar la ventana translucida, lo que queda en sus esquinas es lo hecho (no hay que rehacerlo en el proximo volcado) */
static void cg_res_al_dia(void)
{
    if (!cg_kept.valid || !fb_backbuffer) return;
    int32_t r = cg_kept.r;
    for (int side = 0; side < 2; ++side) {
        int32_t ox = side ? cg_kept.x + cg_kept.w - r : cg_kept.x, oy = cg_kept.y + cg_kept.h - r;
        for (int32_t j = 0; j < r; ++j) for (int32_t i = 0; i < r; ++i) {
            int32_t px = ox + i, py = oy + j;
            if (px < 0 || py < 0 || px >= (int32_t)fb_cur_w || py >= (int32_t)fb_cur_h) continue;
            cg_kept.res[side][j * FB_CGUARD_R + i] = fb_backbuffer[(uint32_t)py * fb_cur_w + (uint32_t)px] & 0x00FFFFFFu;
        }
    }
}
static void fb_cguard_drop(void) { cg_kept.valid = 0; }
/* Recorte redondeado para contenido (overflow:hidden + border-radius en la web): se guardan las 4 esquinas de la caja
 * antes de pintarla (buf: 4*r*r pixeles) y, pintado el contenido, se repone lo que queda fuera del arco. */
static void cs_corner(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int k, int32_t *ox, int32_t *oy)
{
    *ox = (k & 1) ? x + w - r : x; *oy = (k & 2) ? y + h - r : y;
}
int fb_corners_save(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t *buf)
{
    if (!fb_active || !buf || r <= 0 || w < 2 * r || h < 2 * r) return 0;
    uint32_t *target = fb_target();
    for (int k = 0; k < 4; ++k) {
        int32_t ox, oy; cs_corner(x, y, w, h, r, k, &ox, &oy);
        uint32_t *dst = buf + (size_t)k * (size_t)r * (size_t)r;
        for (int32_t j = 0; j < r; ++j) for (int32_t i = 0; i < r; ++i) {
            int32_t px = ox + i, py = oy + j;
            dst[j * r + i] = (px >= 0 && py >= 0 && px < (int32_t)fb_cur_w && py < (int32_t)fb_cur_h) ? target[(uint32_t)py * fb_cur_w + (uint32_t)px] : 0u;
        }
    }
    return 1;
}
void fb_corners_restore(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, const uint32_t *buf)
{
    if (!fb_active || !buf || r <= 0 || w < 2 * r || h < 2 * r) return;
    uint32_t *target = fb_target();
    for (int k = 0; k < 4; ++k) {
        int32_t ox, oy; cs_corner(x, y, w, h, r, k, &ox, &oy);
        const uint32_t *src = buf + (size_t)k * (size_t)r * (size_t)r;
        int touched = 0;
        for (int32_t j = 0; j < r; ++j) {
            int32_t py = oy + j; if (py < clip_y0 || py >= clip_y1) continue;
            int32_t cj = (k & 2) ? r - 1 - j : j;
            for (int32_t i = 0; i < r; ++i) {
                int32_t px = ox + i; if (px < clip_x0 || px >= clip_x1) continue;
                int32_t ci = (k & 1) ? r - 1 - i : i;
                uint32_t co = ui_cov(r * 256, ui_corner_d256(r, ci, cj));
                if (co >= 256u) continue;
                uint32_t *p = target + (uint32_t)py * fb_cur_w + (uint32_t)px;
                uint32_t t = src[j * r + i] & 0x00FFFFFFu; ui_mix(&t, *p & 0x00FFFFFFu, co);
                *p = t; touched = 1;
            }
        }
        if (touched) fb_damage(ox, oy, r, r);
    }
}
/* copia un rectangulo del backbuffer (para instantaneas de menus); devuelve 1 si lo hizo */
int fb_read_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t *out)
{
    if (!fb_active || !out || w <= 0 || h <= 0 || x < 0 || y < 0 || x + w > (int32_t)fb_cur_w || y + h > (int32_t)fb_cur_h) return 0;
#ifdef SOMA_WEBSVC
    if (fb_firma) return 1;                              /* SOMA_1132: no hay nada pintado que leer: quien lo use para algo mas que devolverlo a su sitio, que lo diga con fb_firma_op */
#endif
    uint32_t *target = fb_target();
    for (int32_t j = 0; j < h; ++j) memcpy(out + (size_t)j * (size_t)w, target + (uint32_t)(y + j) * fb_cur_w + (uint32_t)x, (size_t)w * 4u);
    return 1;
}

void fb_draw_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t color)
{
    if (!fb_active) return;
    int32_t dx = (x1 >= x0) ? (x1 - x0) : (x0 - x1);
    int32_t dy = (y1 >= y0) ? (y1 - y0) : (y0 - y1);
    int32_t sx = (x0 < x1) ? 1 : -1;
    int32_t sy = (y0 < y1) ? 1 : -1;
    int32_t err = dx - dy;

    while (1) {
        fb_draw_pixel((uint32_t)x0, (uint32_t)y0, color);
        if (x0 == x1 && y0 == y1) break;
        int32_t e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

void fb_fill_circle(int32_t cx, int32_t cy, int32_t r, uint32_t color)
{
    color = tema_c(color, 0);                       /* SOMA_502_TEMA */
    if (!fb_active || r <= 0) return;
    /* SOMA_209: el circulo pinta las filas cy-r..cy+r y las columnas cx-r-1..cx+r; antes se declaraba una caja de 2r x 2r y el
     * borde derecho/inferior quedaba sin declarar (con borrado por zonas podia quedar un resto hasta el siguiente borrado completo). */
    int32_t min_x = cx - r - 1, min_y = cy - r, max_w = r * 2 + 2, max_h = r * 2 + 1;
    if (!clip_rect(&min_x, &min_y, &max_w, &max_h)) return;

    fb_damage(min_x, min_y, max_w, max_h);
    uint32_t *target = fb_target();
    int32_t r2 = r * r;

    for (int32_t dy = -r; dy <= r; ++dy) {
        int32_t py = cy + dy;
        if (py < clip_y0 || py >= clip_y1) continue;

        int32_t span = 0;
        while (span * span + dy * dy <= r2) span++;
        if (span > 0) {
            int32_t lx = cx - span, lw = span * 2;
            int32_t dummy_y = py, dummy_h = 1;
            if (clip_rect(&lx, &dummy_y, &lw, &dummy_h)) {
                fast_fill_span(target + py * fb_cur_w + lx, color, lw);
            }
        }
    }
}

void fb_gradient_v(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c_top, uint32_t c_bottom)
{
    c_top = tema_c(c_top, 0); c_bottom = tema_c(c_bottom, 0);   /* SOMA_502_TEMA */
    if (!fb_active || w <= 0 || h <= 0) return;
    int32_t cx = x, cy = y, cw = w, ch = h;
    if (!clip_rect(&cx, &cy, &cw, &ch)) return;

    fb_damage(cx, cy, cw, ch);
    uint32_t *target = fb_target();

    int32_t r0 = (int32_t)((c_top >> 16) & 0xFF);
    int32_t g0 = (int32_t)((c_top >> 8) & 0xFF);
    int32_t b0 = (int32_t)(c_top & 0xFF);

    int32_t r1 = (int32_t)((c_bottom >> 16) & 0xFF);
    int32_t g1 = (int32_t)((c_bottom >> 8) & 0xFF);
    int32_t b1 = (int32_t)(c_bottom & 0xFF);

    int32_t denom = (h > 1) ? (h - 1) : 1;

    for (int32_t row = 0; row < ch; ++row) {
        int32_t orig_y = (cy - y) + row;
        uint32_t r = (uint32_t)(r0 + ((r1 - r0) * orig_y) / denom);
        uint32_t g = (uint32_t)(g0 + ((g1 - g0) * orig_y) / denom);
        uint32_t b = (uint32_t)(b0 + ((b1 - b0) * orig_y) / denom);
        uint32_t col = (r << 16) | (g << 8) | b | 0xFF000000;

        uint32_t *dst_row = target + (cy + row) * fb_cur_w + cx;
        fast_fill_span(dst_row, col, cw);
    }
}

/* ====================================================================
 * MAPAS DE BITS, FOTOGRAFÍAS Y VÍDEO
 * ==================================================================== */

struct bl_ctx { uint32_t *t; const uint32_t *src; int32_t stride, cx, cw, cy, off_x, off_y; };
static void blit_rows(void *c, int32_t y0, int32_t y1)
{
    struct bl_ctx *k = (struct bl_ctx *)c;
    for (int32_t y = y0; y < y1; ++y)
        fast_copy_span(k->t + (uint32_t)y * fb_cur_w + (uint32_t)k->cx, k->src + (int64_t)(k->off_y + y - k->cy) * k->stride + k->off_x, k->cw);
}
void fb_blit(int32_t dx, int32_t dy, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride)
{
    if (!fb_active || !src || sw <= 0 || sh <= 0) return;
    FIRMA(dx, dy, sw, sh, ff_px(7, src, sw, sh, stride));
    int32_t cx = dx, cy = dy, cw = sw, ch = sh;
    if (!clip_rect(&cx, &cy, &cw, &ch)) return;

    int32_t off_x = cx - dx;
    int32_t off_y = cy - dy;

    fb_damage(cx, cy, cw, ch);
    struct bl_ctx k = { fb_target(), src, stride, cx, cw, cy, off_x, off_y };
    fb_rows_run(blit_rows, &k, cy, cy + ch, (int64_t)cw * ch);     /* SOMA_168B: copias grandes repartidas */
}

void fb_blit_alpha(int32_t dx, int32_t dy, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride)
{
    if (!fb_active || !src || sw <= 0 || sh <= 0) return;
    FIRMA(dx, dy, sw, sh, ff_px(7, src, sw, sh, stride));
    int32_t cx = dx, cy = dy, cw = sw, ch = sh;
    if (!clip_rect(&cx, &cy, &cw, &ch)) return;

    int32_t off_x = cx - dx;
    int32_t off_y = cy - dy;

    fb_damage(cx, cy, cw, ch);
    uint32_t *target = fb_target(); const struct fb_simd *s = simd();      /* SOMA_1635 */

    for (int32_t r = 0; r < ch; ++r) {
        uint32_t *dst_row = target + (cy + r) * fb_cur_w + cx;
        const uint32_t *src_row = src + (off_y + r) * stride + off_x;
        if (s) { s->imagen(dst_row, src_row, cw); continue; }
        for (int32_t c = 0; c < cw; ++c) {
            dst_row[c] = fb_blend_color(dst_row[c], src_row[c]);
        }
    }
}

/* SOMA_963_TRANSFORMA: capas. Dibujar un trozo aparte y ponerlo despues girado, escalado o medio transparente. A diferencia de
 * fb_target_begin, se anidan (hasta 12) y valen dentro de el. */
static struct { uint32_t *bb; uint32_t w, h; int32_t c[8]; int dc, dn, on; } cp_pila[12]; static int cp_n;
int fb_capa_mete(uint32_t *buf, uint32_t w, uint32_t h)
{
    if (cp_n >= 12 || !buf || !w || !h) return 0;
    cp_pila[cp_n].bb = fb_backbuffer; cp_pila[cp_n].w = fb_cur_w; cp_pila[cp_n].h = fb_cur_h; cp_pila[cp_n].dc = dirty_count; cp_pila[cp_n].dn = drawn_count; cp_pila[cp_n].on = tg_on;
    int32_t c[8] = { clip_x0, clip_y0, clip_x1, clip_y1, clip_rx0, clip_ry0, clip_rx1, clip_ry1 }; memcpy(cp_pila[cp_n].c, c, sizeof c); cp_n++;
#ifdef SOMA_WEBSVC
    if (fb_firma) ff_g[++ff_n] = 0x51ull;
#endif
    tg_on = 1; fb_backbuffer = buf; fb_cur_w = w; fb_cur_h = h;
    clip_x0 = clip_y0 = clip_rx0 = clip_ry0 = 0; clip_x1 = clip_rx1 = (int32_t)w; clip_y1 = clip_ry1 = (int32_t)h;
    return 1;
}
void fb_capa_saca(void)
{
    if (!cp_n) return;
#ifdef SOMA_WEBSVC
    if (fb_firma && ff_n) { ff_ult = ff_g[ff_n--]; if (!ff_n) ff_rj.g = 0; }
#endif
    cp_n--; int32_t *c = cp_pila[cp_n].c; fb_backbuffer = cp_pila[cp_n].bb; fb_cur_w = cp_pila[cp_n].w; fb_cur_h = cp_pila[cp_n].h; tg_on = cp_pila[cp_n].on;
    dirty_count = cp_pila[cp_n].dc; drawn_count = cp_pila[cp_n].dn;
    clip_x0 = c[0]; clip_y0 = c[1]; clip_x1 = c[2]; clip_y1 = c[3]; clip_rx0 = c[4]; clip_ry0 = c[5]; clip_rx1 = c[6]; clip_ry1 = c[7];
}
/* una fila de color ya multiplicado por su alfa (0xAARRGGBB), con la opacidad `op` (0..255) */
void fb_mezcla_pre(int32_t x, int32_t y, const uint32_t *src, int32_t w, uint32_t op)
{
    int32_t cx = x, cy = y, cw = w, ch = 1;
    if (!fb_active || !src || !clip_rect(&cx, &cy, &cw, &ch)) return;
#ifdef SOMA_WEBSVC
    if (fb_firma) {                                                      /* SOMA_1306_FIGURAS: por cuadros: una fila de un <svg> que cambia por un lado no cambia por el otro. Lo del todo transparente no pinta */
        src += cx - x;
        for (int32_t i = 0; i < cw;) {
            int32_t n = FF_W - ((cx + i) & (FF_W - 1)); if (n > cw - i) n = cw - i;
            uint32_t hay = 0; for (int32_t k = 0; k < n; k++) hay |= src[i + k];
            if (hay) fb_firma_op(cx + i, y, n, 1, fb_firma_de(op + 8, src + i, (size_t)n * 4u));
            i += n;
        }
        return;
    }
#endif
    fb_damage(cx, cy, cw, 1);
    uint32_t *d = fb_target() + (uint32_t)cy * fb_cur_w + (uint32_t)cx; src += cx - x; op += op >> 7;
    for (int32_t i = 0; i < cw; i++) {
        uint32_t s = src[i]; if (!(s >> 24)) continue;
        uint32_t rb = (((s & 0xFF00FFu) * op) >> 8) & 0xFF00FFu, ag = (((s >> 8) & 0xFF00FFu) * op) & 0xFF00FF00u, a = ag >> 24, na = 256 - a - (a >> 7), v = d[i];
        d[i] = 0xFF000000u | ((rb + ((((v & 0xFF00FFu) * na) >> 8) & 0xFF00FFu)) & 0xFF00FFu) | ((ag + ((((v >> 8) & 0xFF00FFu) * na) & 0xFF00FF00u)) & 0xFF00u);
    }
}
/* lo que hay ahora se queda en `op` y lo de antes (guardado con fb_read_rect en el mismo sitio) en 255 - op: un grupo medio transparente */
void fb_funde(int32_t x, int32_t y, int32_t w, int32_t h, const uint32_t *antes, uint32_t op)
{
    int32_t cx = x, cy = y, cw = w, ch = h;
    if (!fb_active || !antes || !clip_rect(&cx, &cy, &cw, &ch)) return;
    FIRMA(x, y, w, h, 9ull << 32 | op);
    op += op >> 7; uint32_t no = 256 - op;
    for (int32_t r = 0; r < ch; r++) {
        uint32_t *d = fb_target() + (uint32_t)(cy + r) * fb_cur_w + (uint32_t)cx; const uint32_t *a = antes + (size_t)(cy + r - y) * (size_t)w + (cx - x);
        for (int32_t i = 0; i < cw; i++) if (d[i] != a[i]) d[i] = 0xFF000000u | ((((d[i] & 0xFF00FFu) * op + (a[i] & 0xFF00FFu) * no) >> 8) & 0xFF00FFu) | (((((d[i] >> 8) & 0xFFu) * op + ((a[i] >> 8) & 0xFFu) * no)) & 0xFF00u);
    }
}

void fb_blit_scale(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride)
{
    if (!fb_active || !src || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;
    int32_t cx = dx, cy = dy, cw = dw, ch = dh;
    if (!clip_rect(&cx, &cy, &cw, &ch)) return;

    fb_damage(cx, cy, cw, ch);
    uint32_t *target = fb_target();

    if (sw == dw && sh == dh) {                                         /* SOMA_796_CAMINO: 1:1 (la imagen ya filtrada a su tamano): */
        for (int32_t r = 0; r < ch; ++r)                                /* fila a fila, sin la cuenta de cada punto */
            memcpy(target + (uint32_t)(cy + r) * fb_cur_w + (uint32_t)cx, src + (uint32_t)(cy - dy + r) * (uint32_t)stride + (uint32_t)(cx - dx), (size_t)cw * 4u);
        return;
    }
    uint32_t step_x = ((uint32_t)sw << 16) / (uint32_t)dw;
    uint32_t step_y = ((uint32_t)sh << 16) / (uint32_t)dh;

    uint32_t start_src_y = (uint32_t)(cy - dy) * step_y;
    uint32_t start_src_x = (uint32_t)(cx - dx) * step_x;

    for (int32_t r = 0; r < ch; ++r) {
        uint32_t sy = (start_src_y + (uint32_t)r * step_y) >> 16;
        if (sy >= (uint32_t)sh) sy = (uint32_t)(sh - 1);

        const uint32_t *src_row = src + sy * stride;
        uint32_t *dst_row = target + (cy + r) * fb_cur_w + cx;

        uint32_t curr_x = start_src_x;
        for (int32_t c = 0; c < cw; ++c) {
            uint32_t sx = curr_x >> 16;
            if (sx >= (uint32_t)sw) sx = (uint32_t)(sw - 1);
            dst_row[c] = src_row[sx];
            curr_x += step_x;
        }
    }
}

/* SOMA_579_MEDIA_COMPLETA: como fb_blit_scale, con interpolacion bilineal (el video ampliado se ve suave, no a bloques). Solo enteros:
 * los canales rojo y azul se mezclan a la vez en una palabra (0x00FF00FF) y el verde aparte. Cada fila de la fuente se interpola en
 * horizontal una sola vez (dos filas en cache) y cada fila de destino mezcla las dos que le tocan. A tamano 1:1, copia directa. */
#define FBS_MAX 4096
static uint32_t fbs_x0[FBS_MAX], fbs_fx[FBS_MAX], fbs_ra[FBS_MAX], fbs_rb[FBS_MAX];
static inline uint32_t fbs_mix(uint32_t a, uint32_t b, uint32_t f)
{
    uint32_t g = 256u - f;
    uint32_t rb = (((a & 0x00FF00FFu) * g + (b & 0x00FF00FFu) * f) >> 8) & 0x00FF00FFu;
    uint32_t gg = (((a & 0x0000FF00u) * g + (b & 0x0000FF00u) * f) >> 8) & 0x0000FF00u;
    return rb | gg;
}
static void fbs_fila(uint32_t *out, const uint32_t *row, int32_t n)
{
    for (int32_t c = 0; c < n; ++c) { uint32_t x0 = fbs_x0[c]; out[c] = fbs_mix(row[x0], row[x0 + 1], fbs_fx[c]); }
}
/* SOMA_1254_NITIDEZ: con nit, cada punto del origen es un bloque de un solo color y solo se mezcla el punto de la pantalla que cae entre dos bloques, en lo que
 * pisa a cada uno. Con una escala entera sale igual que sin suavizar. f: la fraccion entre un centro y el siguiente, en 1/256; d y s: cuanto se agranda */
static inline uint32_t fbs_nit(uint32_t f, int32_t d, int32_t s) { int32_t v = (int32_t)(((int64_t)((int32_t)f - 128) * d + (f < 128 ? -(s / 2) : s / 2)) / s) + 128; return v < 0 ? 0u : v > 256 ? 256u : (uint32_t)v; }
static void fbs_blit(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride, int nit)
{
    if (!fb_active || !src || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;
    if (sw < 2 || sh < 2 || dw > FBS_MAX) { fb_blit_scale(dx, dy, dw, dh, src, sw, sh, stride); return; }
    int32_t cx = dx, cy = dy, cw = dw, ch = dh;
    if (!clip_rect(&cx, &cy, &cw, &ch)) return;
    fb_damage(cx, cy, cw, ch);
    uint32_t *target = fb_target();
    if (dw == sw && dh == sh) {                                       /* 1:1 */
        for (int32_t r = 0; r < ch; ++r) {
            const uint32_t *s0 = src + (int64_t)(cy - dy + r) * stride + (cx - dx);
            uint32_t *d = target + (int64_t)(cy + r) * fb_cur_w + cx;
            for (int32_t c = 0; c < cw; ++c) d[c] = s0[c];
        }
        return;
    }
    /* posiciones en 1/256 de pixel, con los centros alineados: s = (d + 0,5) * sw / dw - 0,5 */
    for (int32_t c = 0; c < cw; ++c) {
        int64_t sx = (((int64_t)(cx - dx + c) * 2 + 1) * sw * 128) / dw - 128;
        if (sx < 0) sx = 0;
        if (sx > (int64_t)(sw - 1) * 256) sx = (int64_t)(sw - 1) * 256;
        uint32_t x0 = (uint32_t)(sx >> 8), f = (uint32_t)(sx & 255);
        if (x0 >= (uint32_t)sw - 1) { x0 = (uint32_t)sw - 2; f = 256; }
        if (nit && dw > sw) f = fbs_nit(f, dw, sw);
        fbs_x0[c] = x0; fbs_fx[c] = f;
    }
    int32_t ya = -1, yb = -1, igual = -1;                             /* que fila de la fuente tiene cada cache; igual: la que se pinto entera en la fila anterior */
    for (int32_t r = 0; r < ch; ++r) {
        int64_t sy = (((int64_t)(cy - dy + r) * 2 + 1) * sh * 128) / dh - 128;
        if (sy < 0) sy = 0;
        if (sy > (int64_t)(sh - 1) * 256) sy = (int64_t)(sh - 1) * 256;
        int32_t y0 = (int32_t)(sy >> 8); uint32_t fy = (uint32_t)(sy & 255);
        if (y0 >= sh - 1) { y0 = sh - 2; fy = 256; }
        if (nit && dh > sh) fy = fbs_nit(fy, dh, sh);
        int32_t y1 = y0 + 1, sola = fy == 0 ? y0 : fy == 256 ? y1 : -1;
        if (sola >= 0 && sola == igual) { uint32_t *d = target + (int64_t)(cy + r) * fb_cur_w + cx; __builtin_memcpy(d, d - fb_cur_w, (size_t)cw * 4u); continue; }      /* SOMA_1254: la misma que la de encima */
        igual = sola;
        uint32_t *A, *B;
        if (ya == y0) A = fbs_ra; else if (yb == y0) A = fbs_rb; else A = 0;
        if (!A) {                                                     /* la fila y0 en la cache que no tiene y1 */
            if (yb == y1) { fbs_fila(fbs_ra, src + (int64_t)y0 * stride, cw); ya = y0; A = fbs_ra; }
            else { fbs_fila(fbs_rb, src + (int64_t)y0 * stride, cw); yb = y0; A = fbs_rb; }
        }
        if (A == fbs_ra) { if (yb != y1) { fbs_fila(fbs_rb, src + (int64_t)y1 * stride, cw); yb = y1; } B = fbs_rb; }
        else { if (ya != y1) { fbs_fila(fbs_ra, src + (int64_t)y1 * stride, cw); ya = y1; } B = fbs_ra; }
        uint32_t *d = target + (int64_t)(cy + r) * fb_cur_w + cx;
        if (fy == 0) for (int32_t c = 0; c < cw; ++c) d[c] = A[c];
        else if (fy == 256) for (int32_t c = 0; c < cw; ++c) d[c] = B[c];
        else for (int32_t c = 0; c < cw; ++c) d[c] = fbs_mix(A[c], B[c], fy);
    }
}
void fb_blit_scale_suave(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride) { fbs_blit(dx, dy, dw, dh, src, sw, sh, stride, 0); }
void fb_blit_scale_nitida(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride) { fbs_blit(dx, dy, dw, dh, src, sw, sh, stride, 1); }

/* ====================================================================
 * RENDERIZADO DE GLIFOS
 * ==================================================================== */

void fb_draw_glyph8_nodmg(int32_t x, int32_t y, const uint8_t *glyph, uint32_t fg, int scale)
{
    fg = tema_c(fg, 0);                       /* SOMA_502_TEMA */
    if (!fb_active || !glyph || scale <= 0) return;
    uint32_t *target = fb_target();

    for (int r = 0; r < 8; ++r) {
        uint8_t row_bits = glyph[r];
        if (!row_bits) continue;
        for (int col = 0; col < 8; ++col) {
            if (row_bits & (1 << (7 - col))) {
                int32_t px = x + col * scale;
                int32_t py = y + r * scale;
                if (scale == 1) {
                    if (px >= clip_x0 && px < clip_x1 && py >= clip_y0 && py < clip_y1) {
                        target[py * fb_cur_w + px] = fg;
                    }
                } else {
                    int32_t cx = px, cy = py, cw = scale, ch = scale;
                    if (clip_rect(&cx, &cy, &cw, &ch)) {
                        for (int32_t sr = 0; sr < ch; ++sr) {
                            uint32_t *drow = target + (cy + sr) * fb_cur_w + cx;
                            fast_fill_span(drow, fg, cw);
                        }
                    }
                }
            }
        }
    }
}

void fb_draw_glyph8(int32_t x, int32_t y, const uint8_t *glyph, uint32_t fg, int scale)
{
    if (!fb_active || !glyph || scale <= 0) return;
    fb_damage(x, y, 8 * scale, 8 * scale);
    fb_draw_glyph8_nodmg(x, y, glyph, fg, scale);
}


/* ==== SOMA_VECTOR_FONTS_PATCH: mascara alfa de 8 bits (texto/iconos vectoriales) ====
 * Mezcla 'rgb' sobre el backbuffer usando 'mask' (w*h bytes de cobertura) y un
 * alfa global 0..255. Respeta el recorte (scissor) y registra el area sucia. */
void fb_draw_mask8(int32_t x, int32_t y, const uint8_t *mask, int32_t w, int32_t h,
                   uint32_t rgb, uint32_t alpha)
{
    rgb = tema_c(rgb, 0);                       /* SOMA_502_TEMA */
    if (!fb_active || !mask || w <= 0 || h <= 0) return;
    if (alpha > 255u) alpha = 255u;

    int32_t cx = x, cy = y, cw = w, ch = h;
    if (!clip_rect(&cx, &cy, &cw, &ch)) return;
    FIRMA(x, y, w, h, fb_firma_de((uint64_t)alpha << 32 | rgb, mask, (size_t)w * (size_t)h));
    fb_damage(cx, cy, cw, ch);

    uint32_t *target = fb_target();
    uint32_t sr = (rgb >> 16) & 0xFFu;
    uint32_t sg = (rgb >> 8) & 0xFFu;
    uint32_t sb = rgb & 0xFFu;
    const struct fb_simd *s = alpha == 255u && cw >= 8 ? simd() : 0;       /* SOMA_1635 */

    for (int32_t r = 0; r < ch; ++r) {
        const uint8_t *mrow = mask + (int32_t)(cy + r - y) * w + (cx - x);
        uint32_t *drow = target + (uint32_t)(cy + r) * fb_cur_w + (uint32_t)cx;
        if (s) { s->mascara(drow, mrow, rgb, cw); continue; }
        for (int32_t c = 0; c < cw; ++c) {
            uint32_t a = mrow[c];
            if (!a) continue;
            if (alpha != 255u) a = (a * alpha + 127u) / 255u;
            if (!a) continue;
            if (a >= 255u) { drow[c] = rgb & 0x00FFFFFFu; continue; }
            uint32_t bg = drow[c];
            uint32_t ia = 255u - a;
            uint32_t rr = (sr * a + ((bg >> 16) & 0xFFu) * ia + 127u) / 255u;
            uint32_t gg = (sg * a + ((bg >> 8) & 0xFFu) * ia + 127u) / 255u;
            uint32_t bb = (sb * a + (bg & 0xFFu) * ia + 127u) / 255u;
            drow[c] = (rr << 16) | (gg << 8) | bb;
        }
    }
}
