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
};
void m68k_reinicia(struct m68k *c);        /* lee SSP y PC de los vectores 0 y 1 */
int  m68k_paso(struct m68k *c);            /* una instruccion (o la interrupcion pendiente); devuelve los ciclos */
void m68k_pon_sr(struct m68k *c, uint16_t sr);
#endif
