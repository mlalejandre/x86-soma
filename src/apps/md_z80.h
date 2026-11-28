/* SOMA_372_MEGADRIVE: el Zilog Z80 (en la Mega Drive mueve el sonido). Interprete completo: todas las instrucciones con los prefijos
 * CB, ED, DD, FD y DDCB/FDCB (tambien las no documentadas), los indicadores X e Y, MEMPTR, R, IM 0/1/2, NMI y los ciclos.
 * Puro: se prueba con las pruebas de SingleStepTests (tests/test_z80_372.py). */
#ifndef SOMA_MD_Z80_H
#define SOMA_MD_Z80_H
#include <stdint.h>

struct z80 {
    uint8_t a, f, b, c, d, e, h, l;
    uint16_t af2, bc2, de2, hl2;
    uint16_t ix, iy, sp, pc, wz;
    uint8_t i, r, im, iff1, iff2, q, halt, ei;   /* ei: EI en la instruccion anterior (no se atiende todavia) */
    int irq;                                     /* linea INT activa */
    uint8_t bus_irq;                             /* lo que hay en el bus al atender (IM 0/2) */
    void *ctx;
    uint8_t (*lee)(void *ctx, uint16_t dir);
    void    (*esc)(void *ctx, uint16_t dir, uint8_t v);
    uint8_t (*ent)(void *ctx, uint16_t puerto);
    void    (*sal)(void *ctx, uint16_t puerto, uint8_t v);
};
void z80_reinicia(struct z80 *z);
int  z80_paso(struct z80 *z);         /* una instruccion (o la interrupcion); devuelve los ciclos T */
int  z80_nmi(struct z80 *z);
#endif
