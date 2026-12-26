/* SOMA_1207_PC_SONIDO: lo que suena en SOMA PC: el altavoz, la AdLib (pc_opl.h), la Sound Blaster 2.0 (A220 I5 D1) y el controlador de DMA (8237)
 * que la alimenta. Todo va al paso de la AdLib, una muestra cada 24 tics del 8253, y con el tiempo de la maquina. */
#ifndef SOMA_PC_SON_H
#define SOMA_PC_SON_H
#include <stdint.h>
#include "pc_opl.h"
#define PCS_HZ 49716u                         /* muestras por segundo */
#define PCS_TICS 24u                          /* tics del 8253 por muestra */
#define PCS_MAX 6144u                         /* pares sin recoger, como mucho (0,12 s) */
struct pc_dma { uint16_t base, cuenta, dir, n; uint8_t modo, pag, masc, tc; };
struct pc_sb {
    uint8_t cmd, faltan, nargs, args[4], sal[16], sal_i, sal_n, altavoz, prueba, rst;
    uint8_t modo, seguido, parar, pausa;      /* modo: 0 nada, 1 PCM, 2 a 4 ADPCM de 4, 2,6 y 2 bits, 5 silencio */
    uint8_t ref, paso, resto, bits;           /* ADPCM */
    uint16_t bloque; uint32_t quedan, hz, ac;
    int16_t dac;
};
struct pc_son {
    struct opl fm; struct pc_sb sb; struct pc_dma dma[8]; uint8_t ff[2];
    uint64_t t, tp, fm_t1, fm_t2; uint32_t alt; int32_t dc;   /* t: hasta donde hay muestras; tp, alt: el altavoz, a medio integrar */
    uint32_t n; int16_t buf[PCS_MAX * 2];
};
struct pc_maq;
void pcs_reinicia(struct pc_maq *m);
void pcs_hasta(struct pc_maq *m, uint64_t t);    /* hace las muestras hasta ese momento (antes de cambiar nada que suene) */
uint64_t pcs_proximo(const struct pc_maq *m);    /* cuando acaba el bloque de la Sound Blaster (0: no hay) */
int  pcs_in(struct pc_maq *m, uint32_t p);       /* -1: ese puerto no es suyo */
int  pcs_out(struct pc_maq *m, uint32_t p, uint8_t v);
#endif
