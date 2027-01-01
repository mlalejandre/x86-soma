/* SOMA_1602_CAMBIO_BUFER: el controlador de la tarjeta Bochs (la "VGA estandar" de QEMU, -vga std, que es con la que se prueba SOMA).
 *
 * Su memoria (16 MB en QEMU) da para dos pantallas de 1920x1080 una debajo de otra, y el registro Y_OFFSET dice a partir de que linea
 * se ensena: escribir 0 o el alto es cambiar de bufer. Con eso fb.c (pantalla_ctl.h) vuelca cada cuadro en la que no se ve y pide
 * ensenarla cuando esta entero. Es el mismo mecanismo que se usara despues en la grafica Intel del portatil; aqui se prueba en la
 * maquina virtual, donde todo se puede comprobar punto a punto (docs/GRAFICA_PLAN.md, fases B y D).
 *
 * No se cambia de modo ni se toca nada mas de la tarjeta: solo se lee como esta y se escribe Y_OFFSET (y VIRT_HEIGHT si la tarjeta lo
 * deja a una sola altura; QEMU lo calcula el solo con toda su memoria). Si algo no cuadra, se dice que no y todo sigue como antes.
 * Interruptor: soma.cambio=off en el arranque (en QEMU tambien -fw_cfg name=opt/soma/sin_cambio,string=1), y `pantalla cambio off` en marcha. */
#include "pc_bochs.h"

int pb_prepara(const struct pb_puertos *p, uint32_t ancho, uint32_t alto, uint64_t proyectado)
{
    if (!p || !p->lee || !p->escribe) return -6;
    if ((p->lee(p->ctx, PB_ID) & 0xFFF0u) != 0xB0C0u) return -1;
    if (!ancho || !alto || p->lee(p->ctx, PB_XRES) != ancho || p->lee(p->ctx, PB_YRES) != alto || p->lee(p->ctx, PB_BPP) != 32u
        || !(p->lee(p->ctx, PB_ENABLE) & 0x01u) || p->lee(p->ctx, PB_X_OFF) != 0u || p->lee(p->ctx, PB_VIRT_W) != ancho) return -2;
    const uint64_t hace_falta = 2ull * ancho * alto * 4ull;
    if ((uint64_t)p->lee(p->ctx, PB_MEM_64K) * 65536ull < hace_falta) return -3;
    if (proyectado < hace_falta) return -4;
    if (2u * alto > 0xFFFFu) return -5;
    if (p->lee(p->ctx, PB_VIRT_H) < 2u * alto) {
        p->escribe(p->ctx, PB_VIRT_H, (uint16_t)(2u * alto));
        if (p->lee(p->ctx, PB_VIRT_H) < 2u * alto) return -5;
    }
    if (p->lee(p->ctx, PB_Y_OFF) != 0u) p->escribe(p->ctx, PB_Y_OFF, 0);
    return 0;
}
void pb_ensena(const struct pb_puertos *p, uint32_t alto, int cual)
{
    if (p && p->escribe) p->escribe(p->ctx, PB_Y_OFF, (uint16_t)(cual ? alto : 0u));
}

#ifndef PC_BOCHS_PRUEBA
#include "io.h"
#include "fb.h"
#include "bootfb.h"
#include "pantalla_ctl.h"
#include "fwcfg.h"
extern int bootinfo_disabled(const char *name);

static uint16_t pt_lee(void *c, uint16_t reg) { (void)c; outw(0x01CE, reg); return inw(0x01CF); }
static void pt_escribe(void *c, uint16_t reg, uint16_t v) { (void)c; outw(0x01CE, reg); outw(0x01CF, v); }
static const struct pb_puertos pt = { pt_lee, pt_escribe, 0 };
static uint32_t pb_alto;                                              /* 0 = sin preparar */

static int ctl_prepara(uint32_t ancho, uint32_t alto, volatile uint32_t **a, volatile uint32_t **b)
{
    int r = pb_prepara(&pt, ancho, alto, (uint64_t)FB_BGA_PAGINAS * 4096ull);
    if (r != 0) { pb_alto = 0; return r; }
    pb_alto = alto;
    *a = (volatile uint32_t *)(uintptr_t)FB_VIRT_ADDR;
    *b = *a + (uint64_t)ancho * alto;
    return 0;
}
static void ctl_ensena(int cual) { if (pb_alto) pb_ensena(&pt, pb_alto, cual); }
static void ctl_deja(void) { if (pb_alto) pb_ensena(&pt, pb_alto, 0); pb_alto = 0; }
/* sin `listo`: en esta tarjeta lo pedido se ve en cuanto se escribe el registro (no hay retrazado que esperar en la maquina virtual) */
static const struct pantalla_cambio ctl = { "tarjeta Bochs, dos memorias con Y_OFFSET", ctl_prepara, ctl_ensena, 0, ctl_deja, 0, 0, 0 };

/* SOMA_1614_INTEL_CAMBIO: para probar en QEMU las tres memorias de la Intel (-fw_cfg name=opt/soma/cambio_tres,string=1; hace falta una
 * tarjeta con 32 MB: -vga none -device VGA,vgamem_mb=32). `visible` contesta como un panel de 60 Hz: lo pedido no se ve hasta el retrazado */
#include "sysinfo.h"
#include "vmm.h"
static int t3_antes, t3_pedida; static uint64_t t3_cuadro;
static uint64_t t3_ahora(void) { return __builtin_ia32_rdtsc() / ((tsc_freq_mhz ? tsc_freq_mhz : 2000u) * 16670ull); }
static int t3_visible(void) { if (t3_ahora() != t3_cuadro) t3_antes = t3_pedida; return t3_antes; }
static void t3_ensena(int cual)
{
    const int v = t3_visible();
    t3_antes = v; t3_pedida = cual; t3_cuadro = t3_ahora();
    if (pb_alto) pt_escribe(0, PB_Y_OFF, (uint16_t)((uint32_t)cual * pb_alto));
}
static volatile uint32_t *t3_tercera(void)
{
    const uint64_t una = (uint64_t)pt_lee(0, PB_XRES) * pb_alto * 4u;
    if (3u * una > 32ull * 1048576u || 3u * una > (uint64_t)pt_lee(0, PB_MEM_64K) * 65536ull) return 0;
    struct fb_info fi; fb_get_info(&fi);
    for (uint64_t i = FB_BGA_PAGINAS; i * 4096u < 3u * una; i++)      /* lo que fb_init no proyecta, con la misma cache */
        if (vmm_map_page(FB_VIRT_ADDR + i * 4096u, fi.phys + i * 4096u, VMM_FLAG_PRESENT | VMM_FLAG_WRITABLE | VMM_FLAG_NX | (1ull << 3)) != 0) return 0;
    return (volatile uint32_t *)(uintptr_t)(FB_VIRT_ADDR + 2u * una);
}
static int t3_prueba(void) { t3_antes = t3_pedida = 0; t3_cuadro = 0; return 0; }
static const struct pantalla_cambio ctl3 = { "tarjeta Bochs, tres memorias que cambian en el retrazado (de prueba)", ctl_prepara, t3_ensena, 0, ctl_deja, t3_tercera, t3_visible, t3_prueba };

/* SOMA_1617_INTEL_PLANO: un plano de mentira para probar en QEMU el camino del video y los juegos (-fw_cfg name=opt/soma/plano_prueba,string=1
 * y sin_cambio): estira la imagen al vecino mas proximo sobre la memoria de la pantalla, sin tocar el dibujo, y al quitarlo se vuelca el dibujo */
static int plp_imagen(const uint32_t *px, int32_t w, int32_t h, int32_t paso, int32_t x, int32_t y, int32_t dw, int32_t dh)
{
    const uint32_t W = fb_get_width(), H = fb_get_height();
    if (x < 0 || y < 0 || dw < w || dh < h || (uint32_t)(x + dw) > W || (uint32_t)(y + dh) > H) return -1;
    for (int32_t j = 0; j < dh; j++) { volatile uint32_t *d = (volatile uint32_t *)(uintptr_t)FB_VIRT_ADDR + (uint32_t)(y + j) * W + (uint32_t)x; const uint32_t *s = px + (int32_t)((int64_t)j * h / dh) * paso;
                                     for (int32_t i = 0; i < dw; i++) d[i] = s[(int64_t)i * w / dw]; }
    return 0;
}
static void plp_quita(void) { fb_present_full(); }
/* SOMA_1624_FILTRO_GRAFICA: y los modos de imagen de Consolas, con las cuentas de referencia de los programas de la grafica (pc_intel_calculo.c) */
#include "pc_intel_calculo.h"
#include "mem.h"
static int plp_filtro(int modo, const uint32_t *px, int32_t w, int32_t h, int32_t paso, int32_t x, int32_t y, int32_t dw, int32_t dh)
{
    static int32_t *t; const uint32_t W = fb_get_width(), H = fb_get_height();
    if (x < 0 || y < 0 || (uint32_t)(x + dw) > W || (uint32_t)(y + dh) > H || (!t && !(t = (int32_t *)kmalloc(PF_TABLA_N * 16u))) || pf_prepara(t, modo, w, h, paso, dw, dh, dw) != 0) return -1;
    for (int32_t j = 0; j < dh; j++) { volatile uint32_t *d = (volatile uint32_t *)(uintptr_t)FB_VIRT_ADDR + (uint32_t)(y + j) * W + (uint32_t)x; for (int32_t i = 0; i < dw; i++) d[i] = pf_punto(t, px, i, j); }
    return 0;
}
static int plp_video(const uint8_t *yuv, int32_t w, int32_t h, int32_t x, int32_t y, int32_t dw, int32_t dh)   /* SOMA_1625_VIDEO_GRAFICA */
{
    const uint32_t W = fb_get_width(), H = fb_get_height();
    if (x < 0 || y < 0 || dw < w || dh < h || (uint32_t)(x + dw) > W || (uint32_t)(y + dh) > H) return -1;
    for (int32_t j = 0; j < dh; j++) { volatile uint32_t *d = (volatile uint32_t *)(uintptr_t)FB_VIRT_ADDR + (uint32_t)(y + j) * W + (uint32_t)x;
                                     for (int32_t i = 0; i < dw; i++) d[i] = pv_punto(yuv, w, h, (int32_t)((int64_t)i * w / dw), (int32_t)((int64_t)j * h / dh)); }
    return 0;
}
static const struct pantalla_plano plp = { "plano de mentira, para las pruebas", plp_imagen, plp_quita, plp_filtro, plp_video };

/* SOMA_1621_TRES_MEMORIAS: un puntero de mentira (no se ve), para probar en QEMU lo que hace el volcado cuando el puntero lo lleva la grafica y
 * hay cambio de bufer, que es lo del portatil (-fw_cfg name=opt/soma/puntero_prueba,string=1) */
static int pup_forma(const uint32_t *argb, int32_t w, int32_t h, int32_t px, int32_t py) { (void)argb; (void)px; (void)py; return w > 0 && h > 0 ? 0 : -1; }
static int pup_mueve(int32_t x, int32_t y, int visible) { (void)x; (void)y; (void)visible; return 0; }
static const struct pantalla_puntero pup = { "puntero de mentira, para las pruebas", pup_forma, pup_mueve };

int pc_bochs_activa(void)
{
    char fx[4];
    if (!bootfb_use_firmware() && fwcfg_read_file("opt/soma/puntero_prueba", fx, sizeof fx)) { fb_puntero_pon(&pup); fb_puntero_apagado(); }
    if (!bootfb_use_firmware() && fwcfg_read_file("opt/soma/plano_prueba", fx, sizeof fx)) fb_plano_pon(&plp, 0);
    if (bootfb_use_firmware() || bootinfo_disabled("cambio")) return 1;
    if (fwcfg_read_file("opt/soma/sin_cambio", fx, sizeof fx)) return 1;   /* lo mismo que soma.cambio=off, para las pruebas en QEMU (como opt/soma/x2apic) */
    if ((pt_lee(0, PB_ID) & 0xFFF0u) != 0xB0C0u) return 1;
    fb_cambio_pon(fwcfg_read_file("opt/soma/cambio_tres", fx, sizeof fx) ? &ctl3 : &ctl);
    return 0;
}
#endif
