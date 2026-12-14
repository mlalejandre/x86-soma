/* SOMA_713_NGP: la Neo Geo Pocket y la Neo Geo Pocket Color. El TLCS-900/H (tlcs900.c) con los registros de dentro del chip
 * (los cuatro temporizadores de 8 bits encadenados, las prioridades de las interrupciones, la micro DMA que arrancan las
 * interrupciones), el Z80 del sonido (md_z80.c) con su memoria compartida y la interrupcion del temporizador 3, el T6W28 (tres
 * cuadradas y un ruido con volumen izquierdo y derecho) y los dos DAC, el K2GE (160 x 152: dos planos de 32 x 32 casillas con
 * desplazamiento, 64 sprites encadenables con tres prioridades, la ventana, el color de fondo, el negativo; 4096 colores en la Color,
 * 8 grises en el modo de la Pocket), las partidas en la flash del cartucho y el reloj.
 * Sin la BIOS de SNK: la propia (ngp.c) tiene la tabla de llamadas en su sitio y las hace en C (fuente del sistema, prioridades,
 * reloj, flash, cable), y deja la memoria de la BIOS como la dejaria la de verdad al arrancar el cartucho.
 * Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_ngp_713.c). */
#ifndef SOMA_NGP_H
#define SOMA_NGP_H
#include <stdint.h>
#include "tlcs900.h"
#include "md_z80.h"

#define NGP_ANCHO 160
#define NGP_ALTO 152
#define NGP_ROM_MAX (4u << 20)
enum { NP_ARRIBA = 1, NP_ABAJO = 2, NP_IZQ = 4, NP_DCHA = 8, NP_A = 16, NP_B = 32, NP_OPCION = 64 };

struct t6w28_osc { uint16_t periodo; int vol_l, vol_r; int fase; int cnt; };
struct ngp {
    struct tlcs900 cpu;
    struct z80 z;
    uint8_t ram[0x4000];           /* 0x4000-0x7FFF (0x7000-0x7FFF tambien es del Z80) */
    uint8_t io[0x100];             /* 0x00-0xFF */
    /* K2GE */
    uint8_t vreg[0x200];           /* 0x8000-0x81FF */
    uint8_t pal[0x200];            /* 0x8200-0x83FF */
    uint8_t spr[0x100], sprc[0x40], scr[0x1000], chr[0x2000];
    uint8_t k2ge_modo;             /* 0x87E2 */
    int linea; int blnk, c_ovr; uint32_t t_linea;
    /* lo que se toma al principio de cada linea */
    uint8_t wx, wy, ww, wh, s1x, s1y, s2x, s2y, spx, spy, cambia, bgc, oowc, neg;
    /* temporizadores e interrupciones */
    uint8_t tcont[4], tumbral[4]; uint32_t treloj[4]; int t0, t2, hint;
    uint8_t ipend[24]; uint8_t hdma[4];
    /* Z80 y sonido */
    int z80_on, son_on; uint8_t com; int64_t z80_t;
    struct t6w28_osc sq[3]; int ruido_sel, ruido_toma; uint16_t ruido_extra, ruido_lfsr; int ruido_cnt, ruido_l, ruido_r, ruido_sal;
    uint8_t latch_l, latch_r, dac_l, dac_r;
    uint32_t son_frac;
    /* flash, reloj, mandos */
    int flash_cmd, flash_estado; int sram_sucia;
    uint64_t cuadros;
    uint8_t mandos;
    /* lo que no va en las partidas */
    uint8_t *rom; uint32_t rom_tam;
    uint8_t bios[0x10000];
    int color;
    int frec; int16_t buf[8192]; int n;
    uint32_t pantalla[NGP_ANCHO * NGP_ALTO];
    uint32_t *destino;
    char titulo[13];
    /* SOMA_793_DECO_NGP: el Deconstructor mira cada instruccion del TLCS-900/H (0 = nadie); no va en las partidas */
    void (*deco_traza)(void *ctx, uint32_t pc);
    void *deco_ctx;
};
int  ngp_carga(struct ngp *g, uint8_t *rom, uint32_t tam, const char *ruta);
void ngp_reinicia(struct ngp *g);
void ngp_cuadro(struct ngp *g);
void ngp_pon_salida(struct ngp *g, int frec);
int  ngp_saca(struct ngp *g, int16_t *o, int max);
uint32_t ngp_estado_tam(void);
uint32_t ngp_estado_guarda(const struct ngp *g, uint8_t *b, uint32_t cap);
int  ngp_estado_carga(struct ngp *g, const uint8_t *b, uint32_t n);
uint8_t *ngp_sram(struct ngp *g, uint32_t *tam);     /* el bloque de la flash donde guardan los juegos */
uint8_t ngp_lee(struct ngp *g, uint32_t a);
void ngp_esc(struct ngp *g, uint32_t a, uint8_t v);
#endif
