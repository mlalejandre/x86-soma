/* SOMA_1207_PC_SONIDO: lo que suena en SOMA PC: el altavoz, la AdLib (pc_opl.h), la Sound Blaster (2.0 en el 8086, Pro en el 386 y 16 en el
 * 486 y el Pentium; A220 I5 D1 H5) y el controlador de DMA (8237)
 * que la alimenta. Todo va al paso de la AdLib, una muestra cada 24 tics del 8253, y con el tiempo de la maquina. */
#ifndef SOMA_PC_SON_H
#define SOMA_PC_SON_H
#include <stdint.h>
#include "pc_opl.h"
#include "pc_midi.h"
#define PCS_HZ 49716u                         /* muestras por segundo */
#define PCS_TICS 24u                          /* tics del 8253 por muestra */
#define PCS_MAX 6144u                         /* pares sin recoger, como mucho (0,12 s) */
struct pc_dma { uint16_t base, cuenta, dir, n; uint8_t modo, pag, masc, tc, pulso; };
struct pc_sb {
    uint8_t cmd, faltan, nargs, args[4], sal[64], sal_i, sal_n, altavoz, prueba, rst;
    uint8_t modo, seguido, parar, pausa;      /* modo: 0 nada, 1 PCM, 2 a 4 ADPCM de 4, 2,6 y 2 bits, 5 silencio */
    uint8_t ref, paso, resto, bits;           /* ADPCM */
    uint16_t bloque; uint32_t quedan, hz, ac;
    int16_t dac, dacd;                        /* izquierda (o los dos) y derecha */
    /* SOMA_1215_PC_SB16 */
    uint8_t tipo;                             /* 0: SB 2.0; 1: SB Pro 2; 2: SB 16 */
    uint8_t mez[256], mi;                     /* el mezclador (los volumenes, siempre en 30h a 35h) */
    uint8_t aviso, irq, d8, d16;              /* que interrupciones hay sin atender (1: 8 bits, 2: 16) y las lineas */
    uint8_t canales, signo, b16, graba, tc;   /* del PCM en marcha; tc: la frecuencia se dio con 40h, que cuenta los dos canales */
    uint8_t ida, idx;                         /* SOMA_1245_PC_CIRRUS: la cuenta de la orden E2h */
    uint8_t mpu, mpu_uart, mpu_hay;           /* el MPU-401: lo que tiene por leer y como esta */
    uint8_t uart;                             /* SOMA_1268_MIDI: ordenes 34h a 37h: hasta el reinicio, todo lo que llega es MIDI */
    uint32_t largo; int32_t gv[2], gf[2], gc[2];     /* ganancias de la voz, de la AdLib y del CD, sobre 256 */
};
struct pc_son {
    struct opl fm; struct pc_midi gm; struct pc_sb sb; struct pc_dma dma[8]; uint8_t ff[2];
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
