/* SOMA_372_MEGADRIVE: el Motorola 68000 (el procesador principal de la Mega Drive). Interprete completo: todas las instrucciones y
 * modos de direccionamiento, excepciones (TRAP, CHK, division por cero, privilegio, ilegal, linea A/F, error de direccion),
 * interrupciones con autovector y los ciclos de cada instruccion (los de la documentacion; la division, con el algoritmo exacto).
 * Puro: se prueba con las pruebas de SingleStepTests (tests/test_m68k_372.py). */
#ifndef SOMA_MD_M68K_H
#define SOMA_MD_M68K_H
#include <stdint.h>

struct m68k {
    uint32_t d[8], a[8];          /* a[7] = la pila activa */
    uint32_t osp;                 /* la otra pila (USP en supervisor, SSP en usuario) */
    uint32_t pc;
    uint16_t sr, ir;
    int parado;                   /* STOP */
    int ipl;                      /* nivel de interrupcion pedido (0 = ninguno) */
    int ciclos;                   /* los de la ultima instruccion */
    int doble_fallo;              /* error de direccion dentro de otro: el procesador se para */
    int error_dir;                /* la ultima instruccion provoco un error de direccion */
    void *ctx;
    uint8_t  (*lee8)(void *ctx, uint32_t dir);
    uint16_t (*lee16)(void *ctx, uint32_t dir);
    void     (*esc8)(void *ctx, uint32_t dir, uint8_t v);
    void     (*esc16)(void *ctx, uint32_t dir, uint16_t v);
    void     (*ack)(void *ctx, int nivel);           /* se acepto la interrupcion (puede ser 0) */
    void     (*reset_ext)(void *ctx);                /* instruccion RESET (puede ser 0) */
    /* SOMA_896_DECO_ORIGEN: el rastreo de origen del Deconstructor (0 al jugar: no cuesta nada). Cada byte de los registros lleva de
     * donde vino (una direccion de la ROM + 1, o 0 si no se sabe): ti[r * 4 + j], r = 0..7 los D y 8..15 los A, j = 0 el byte menos
     * significativo. Lo que lee una instruccion por su modo de direccionamiento queda en ti_lee (en el orden de la memoria) y lo que
     * escribe se lleva esas etiquetas: una copia las conserva; una cuenta (descomprimir) se queda con las de lo ultimo leido. */
    uint32_t *ti;
    uint32_t ti_lee[4];
    uint32_t (*ti_mem)(void *ctx, uint32_t dir);                          /* la etiqueta de un byte de la memoria */
    void     (*ti_esc)(void *ctx, uint32_t dir, int n, const uint32_t *t); /* se van a escribir n bytes con esas etiquetas */
};
void m68k_reinicia(struct m68k *c);        /* lee SSP y PC de los vectores 0 y 1 */
int  m68k_paso(struct m68k *c);            /* una instruccion (o la interrupcion pendiente); devuelve los ciclos */
void m68k_pon_sr(struct m68k *c, uint16_t sr);
/* SOMA_1251_LISA: los fallos de bus, solo para quien los pide (uno). Fuera de la estructura, que las partidas guardadas de la Mega Drive la llevan entera */
void m68k_con_bus(struct m68k *c);         /* este procesador los tiene */
void m68k_fallo_bus(int si);               /* desde lee8, lee16, esc8 o esc16: con esa direccion no se puede; la instruccion se abandona */
#endif
