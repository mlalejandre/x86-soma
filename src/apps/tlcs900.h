/* SOMA_713_NGP: el Toshiba TLCS-900/H (el procesador de la Neo Geo Pocket). Interprete del juego de instrucciones entero: los
 * cuatro bancos de registros (XWA, XBC, XDE, XHL) y XIX, XIY, XIZ, XSP; los codigos de registro de 8 bits (cualquier byte de
 * cualquier banco); todos los modos de direccionamiento (registro, +desplazamiento, absoluto de 8, 16 y 24 bits, registro+registro,
 * predecremento y postincremento); las instrucciones de byte, palabra y largo (LD, PUSH/POP, aritmetica con banderas, MUL/DIV con y
 * sin signo, desplazamientos, operaciones de bit y con el acarreo, bloques LDIR/CPIR, MINC/MDEC, LINK/UNLK, MULA, DAA, BS1F/BS1B,
 * MIRR, saltos y llamadas con condicion, SWI, RETI, el cambio de banco). Las interrupciones y la DMA las pone quien lo usa.
 * Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_ngp_713.c). */
#ifndef SOMA_TLCS900_H
#define SOMA_TLCS900_H
#include <stdint.h>

struct tlcs900 {
    uint32_t banco[4][4];          /* XWA XBC XDE XHL de cada banco */
    uint32_t gpr[4];               /* XIX XIY XIZ XSP */
    uint32_t pc;
    uint16_t sr;                   /* bits 14-12 IFF, 9-8 RFP, 7 S, 6 Z, 4 H, 2 V, 1 N, 0 C */
    uint8_t f2;                    /* las banderas de reserva (EX F,F') */
    uint32_t dmas[4], dmad[4]; uint16_t dmac[4]; uint8_t dmam[4];   /* los registros de control de la micro DMA (LDC) */
    int parado;                    /* HALT */
    int ciclos;                    /* los de la ultima instruccion */
    /* lo que no va en las partidas */
    void *ctx;
    uint8_t (*lee)(void *ctx, uint32_t a);
    void (*esc)(void *ctx, uint32_t a, uint8_t v);
    void (*hle)(void *ctx);        /* la instruccion 0x1F (llamadas a la BIOS propia) */
    void (*swi)(void *ctx, int n); /* SWI 2-7 (las interrupciones por programa) */
    void (*ei)(void *ctx);         /* cambio la mascara (EI, POP SR, RETI, LDF...) */
};
#define TL_ESTADO ((uint32_t)__builtin_offsetof(struct tlcs900, ctx))
void tl_reinicia(struct tlcs900 *c, uint32_t pc);
int  tl_paso(struct tlcs900 *c);
void tl_interrupcion(struct tlcs900 *c, uint32_t vector, int nivel);   /* salta a vector con IFF = nivel + 1 */
uint8_t tl_lee8(struct tlcs900 *c, uint32_t a);
uint16_t tl_lee16(struct tlcs900 *c, uint32_t a);
uint32_t tl_lee32(struct tlcs900 *c, uint32_t a);
void tl_esc8(struct tlcs900 *c, uint32_t a, uint8_t v);
void tl_esc16(struct tlcs900 *c, uint32_t a, uint16_t v);
void tl_esc32(struct tlcs900 *c, uint32_t a, uint32_t v);
uint32_t *tl_regl(struct tlcs900 *c, int r);      /* XWA..XSP del banco actual (0-7) */
extern uint32_t tl_basura;
#define TL_IFF(c) (((c)->sr >> 12) & 7)
#endif
