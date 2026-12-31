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
static const struct pantalla_cambio ctl = { "tarjeta Bochs, dos memorias con Y_OFFSET", ctl_prepara, ctl_ensena, 0, ctl_deja };

int pc_bochs_activa(void)
{
    char fx[4];
    if (bootfb_use_firmware() || bootinfo_disabled("cambio")) return 1;
    if (fwcfg_read_file("opt/soma/sin_cambio", fx, sizeof fx)) return 1;   /* lo mismo que soma.cambio=off, para las pruebas en QEMU (como opt/soma/x2apic) */
    if ((pt_lee(0, PB_ID) & 0xFFF0u) != 0xB0C0u) return 1;
    fb_cambio_pon(&ctl);
    return 0;
}
#endif
