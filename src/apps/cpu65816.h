/* SOMA_380_SNES: la CPU de la Super Nintendo, el 65C816 (dentro del 5A22 de Ricoh). Interprete con el orden de los accesos
 * al bus y los ciclos internos de cada instruccion (la consola cobra cada acceso segun la zona: 6, 8 o 12 ciclos de reloj
 * maestro, y 6 cada ciclo interno), los modos nativo y de emulacion, el modo decimal en 8 y 16 bits y las interrupciones.
 * Puro: se prueba en el anfitrion con SingleStepTests/65816 (tests/test_snes_380.c y tools/sst65816.py). */
#ifndef SOMA_CPU65816_H
#define SOMA_CPU65816_H
#include <stdint.h>

enum { W_C = 1, W_Z = 2, W_I = 4, W_D = 8, W_X = 0x10, W_M = 0x20, W_V = 0x40, W_N = 0x80 };

struct c65816 {
    uint16_t a, x, y, s, d, pc;
    uint8_t db, pb, p, e;
    uint8_t parada;                    /* STP: solo sale con un reinicio */
    uint8_t espera;                    /* WAI: hasta la proxima interrupcion */
    uint8_t nmi;                       /* flanco pendiente */
    uint8_t irq;                       /* linea (nivel) */
    uint64_t ciclos;                   /* accesos y ciclos internos */
    void *ctx;
    uint8_t (*lee)(void *ctx, uint32_t a);
    void (*esc)(void *ctx, uint32_t a, uint8_t v);
    void (*io)(void *ctx);             /* un ciclo interno */
};

void c65816_reinicia(struct c65816 *c);   /* lee el vector $FFFC en modo de emulacion */
void c65816_paso(struct c65816 *c);       /* una instruccion (o una interrupcion) */
#endif
