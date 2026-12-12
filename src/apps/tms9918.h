/* SOMA_703_SG1000: el Texas Instruments TMS9918A, el chip de video de la SG-1000, la ColecoVision y el MSX (y el abuelo del VDP de
 * la Master System). Los cuatro modos (grafico I, grafico II, texto y multicolor), los 32 sprites de 8x8 o 16x16 (ampliados o no)
 * con el limite de 4 por linea (el quinto se apunta en el estado), la colision, el bit EC (32 pixeles a la izquierda), el registro
 * de estado y su interrupcion de cuadro, el bufer de lectura anticipada y la paleta fija de 15 colores.
 * Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_sg_703.c). */
#ifndef SOMA_TMS9918_H
#define SOMA_TMS9918_H
#include <stdint.h>

#define TMS_ANCHO 256
#define TMS_ALTO  192

struct tms9918 {
    uint8_t vram[16384];
    uint8_t reg[8];
    uint8_t estado;                    /* bit 7 cuadro, 6 quinto sprite, 5 colision, 0-4 numero del quinto */
    uint8_t latch, primero, buffer, escribe;
    uint16_t dir;
    int irq;                           /* linea de interrupcion (estado bit 7 y R1 bit 5) */
};

void tms_reinicia(struct tms9918 *t);
void tms_ctrl(struct tms9918 *t, uint8_t v);       /* puerto de control */
void tms_dato(struct tms9918 *t, uint8_t v);       /* puerto de datos (escribir) */
uint8_t tms_lee(struct tms9918 *t);                /* puerto de datos (leer) */
uint8_t tms_estado(struct tms9918 *t);             /* puerto de control (leer): borra el estado y la interrupcion */
void tms_fin_cuadro(struct tms9918 *t);            /* al acabar la linea 191: el bit de cuadro */
/* una linea (0-191) en o[256], en 0xRRGGBB. Los sprites se miran aunque no se dibuje (estado de colision y quinto sprite) */
void tms_linea(struct tms9918 *t, int y, uint32_t *o);
uint32_t tms_color(int i);
#endif
