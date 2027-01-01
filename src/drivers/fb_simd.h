#ifndef SOMA_FB_SIMD_H
#define SOMA_FB_SIMD_H
/* SOMA_1635_DIBUJO_SIMD: las mezclas de fb.c de 4 en 4 puntos (SSE2) o de 8 en 8 (AVX2), con las MISMAS cuentas: ni un bit distinto
 * (tests/test_fb_simd_1635.c lo compara con las de siempre). fb.c las usa si fb_simd apunta a una tabla y el hilo puede; si no, sus bucles.
 *
 * Por que se puede en el nucleo, que se compila sin SIMD (-mgeneral-regs-only): los registros XMM/YMM solo los guarda quien tiene algo en
 * ellos, los procesos (usermode.c, al cambiar de hilo). Un hilo del nucleo que no es de un proceso los encuentra libres, nadie le quita la
 * CPU a medias (el nucleo es cooperativo) y las interrupciones se compilan sin SIMD y no dibujan. Dentro de una llamada al sistema, en
 * cambio, son del proceso: ahi `proceso` no es 0 y se usan los bucles de siempre. Los secundarios calculan trozos de un hilo del nucleo 0. */
#include <stdint.h>

struct fb_simd {
    /* ventana translucida: bb = mezcla(bb, debajo, a) donde bb != ultimo (o en todos, si todo); ultimo = bb */
    void (*translucida)(uint32_t *bb, uint32_t *ultimo, const uint32_t *debajo, int32_t n, uint32_t a, int todo);
    /* d = mezcla(arriba, debajo, a), a de 0 a 255 (tr_mix) */
    void (*mezcla)(uint32_t *d, const uint32_t *arriba, const uint32_t *debajo, int32_t n, uint32_t a);
    /* un color sobre d, con a de 1 a 255 de 256 (ui_mix) */
    void (*tramo)(uint32_t *d, uint32_t rgb, int32_t n, uint32_t a);
    /* un color 0xAARRGGBB sobre d, con AA de 1 a 254 (fb_blend_color) */
    void (*velo)(uint32_t *d, uint32_t argb, int32_t n);
    /* puntos 0xAARRGGBB sobre d (fb_blend_color punto a punto) */
    void (*imagen)(uint32_t *d, const uint32_t *s, int32_t n);
    /* un color con una cobertura por punto, 0 a 255 (fb_draw_mask8 con alpha = 255) */
    void (*mascara)(uint32_t *d, const uint8_t *m, uint32_t rgb, int32_t n);
    void *const volatile *proceso;             /* si no es 0 y *proceso no es 0, el hilo no puede (registros de un proceso) */
    const char *nombre;
};
extern const struct fb_simd *fb_simd;          /* fb.c; 0 = sin SIMD */
/* fb_simd.c: la tabla para esta CPU (avx2 = 1: tiene AVX2 y el sistema guarda los YMM) */
void fb_simd_pon(int avx2, void *const volatile *proceso);
const struct fb_simd *fb_simd_tabla(int avx2);
#endif
