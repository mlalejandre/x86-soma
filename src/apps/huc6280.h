/* SOMA_706_PCENGINE: el Hudson HuC6280, el procesador de la PC Engine: un 65C02 (con las instrucciones de Rockwell: BBR, BBS, RMB,
 * SMB) mas las propias de Hudson: la MMU de 8 registros (TAM, TMA) que lleva las 8 paginas de 8 KB a un espacio de 2 MB, las
 * transferencias de bloque (TII, TDD, TIN, TIA, TAI), ST0/ST1/ST2 (escribir en el video), SAX, SAY, SXY, CLA, CLX, CLY, BSR, TST,
 * SET (la siguiente operacion trabaja sobre la memoria en vez del acumulador) y las dos velocidades (CSL: 1,79 MHz; CSH: 7,16 MHz).
 * La pagina cero esta en 2000 y la pila en 2100. Tres interrupciones (IRQ2, IRQ1 del video y la del temporizador) con su mascara.
 * Puro: se prueba en el anfitrion (tests/test_pce_706.c). */
#ifndef SOMA_HUC6280_H
#define SOMA_HUC6280_H
#include <stdint.h>

enum { HUC_C = 1, HUC_Z = 2, HUC_I = 4, HUC_D = 8, HUC_B = 16, HUC_T = 32, HUC_V = 64, HUC_N = 128 };
enum { HUC_IRQ2 = 1, HUC_IRQ1 = 2, HUC_TIRQ = 4 };

struct huc6280 {
    uint8_t a, x, y, s, p;
    uint16_t pc;
    uint8_t mpr[8];
    uint8_t veloz;                     /* 1: 7,16 MHz (CSH); 0: 1,79 MHz (CSL) */
    uint8_t irq;                       /* lineas activas (HUC_IRQ2...) */
    uint8_t mascara;                   /* las desactivadas (registro 1402) */
    void *ctx;
    uint8_t (*lee)(void *ctx, uint32_t fisica);            /* 21 bits */
    void    (*esc)(void *ctx, uint32_t fisica, uint8_t v);
};
void huc_reinicia(struct huc6280 *c);
int  huc_paso(struct huc6280 *c);      /* una instruccion (o una interrupcion): ciclos a 7,16 MHz (x4 si va a la velocidad baja) */
uint8_t huc_lee(struct huc6280 *c, uint16_t logica);
void huc_esc(struct huc6280 *c, uint16_t logica, uint8_t v);
#endif
