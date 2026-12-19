/* SOMA_711_32X: el Hitachi SH-2 (SH7604), los dos procesadores del 32X. Interprete completo del juego de instrucciones (con las
 * ranuras de retardo, MAC con saturacion, DIV0/DIV1, las excepciones y las interrupciones) y lo que lleva dentro el chip: el
 * controlador de interrupciones (IPRA/IPRB y los vectores), la division (DIVU), el temporizador libre (FRT), el perro guardian
 * como temporizador (WDT), los dos canales de DMA (por peticion propia o por DREQ), el puerto serie (SCI, enlazado con el otro
 * SH-2), el control del bus (BCR1 dice si es el maestro o el esclavo) y la memoria de la cache usada como RAM (0xC0000000).
 * La cache no se emula: todo es coherente. Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_32x_711.c). */
#ifndef SOMA_SH2_H
#define SOMA_SH2_H
#include <stdint.h>

#define SH2_ZONAS 4
struct sh2_zona { uint32_t ini, mascara; uint8_t *p; int escribible; };   /* memoria que se lee (y se escribe) sin pasar por el bus */

struct sh2 {
    uint32_t r[16], pc, pr, gbr, vbr, mach, macl, sr;
    int64_t t;                     /* ciclos hechos */
    int64_t meta;                  /* hasta donde corre sh2_corre */
    int dormido;                   /* SLEEP */
    int esclavo;
    int irl;                       /* nivel de la interrupcion externa (0 = ninguna) */
    /* lo de dentro del chip */
    uint8_t oc[512];               /* 0xFFFFFE00-0xFFFFFFFF tal como se leen */
    uint32_t dvsr, dvdnt, dvcr, vcrdiv, dvdnth, dvdntl;
    uint32_t sar[2], dar[2], tcr[2], chcr[2], vcrdma[2], dmaor;
    uint16_t frc, ocra, ocrb, icr; uint8_t frc_tmp; int64_t frt_t;
    uint8_t wtcnt, wtcsr; int64_t wdt_t;
    uint8_t scr, ssr, tdr, rdr;
    int64_t t_evento;              /* el siguiente desbordamiento o comparacion de los temporizadores */
    int oc_nivel, oc_vec;          /* la interrupcion de dentro del chip que esta pidiendo (nivel 0 = ninguna) */
    uint8_t cache[4096];           /* la memoria de la cache (como RAM) */
    /* deteccion de esperas: el mismo bucle corto, sin escribir nada y con los mismos registros, se salta hasta la meta */
    uint32_t bucle_pc, bucle_firma; int escrito;
    int64_t saltado;               /* ciclos ahorrados (estadistica) */
    /* lo que no va en las partidas guardadas */
    void *ctx;
    uint8_t  (*lee8)(void *ctx, uint32_t a);
    uint16_t (*lee16)(void *ctx, uint32_t a);
    uint32_t (*lee32)(void *ctx, uint32_t a);
    void (*esc8)(void *ctx, uint32_t a, uint8_t v);
    void (*esc16)(void *ctx, uint32_t a, uint16_t v);
    void (*esc32)(void *ctx, uint32_t a, uint32_t v);
    int (*espera)(void *ctx, uint32_t a);      /* ciclos de espera de una lectura de datos en el bus (puede ser 0) */
    struct sh2 *otro;              /* el otro SH-2 (el puerto serie) */
    struct sh2_zona zona[SH2_ZONAS];
    /* SOMA_790_DECO_32X: el Deconstructor mira cada instruccion (0 = nadie); no va en las partidas */
    void (*deco_traza)(void *ctx, uint32_t pc);
    void *deco_ctx;
    uint32_t ilegales, pc_ilegal;  /* SOMA_906_32X_JUEGOS: instrucciones ilegales (y la ultima); no va en las partidas */
};
#define SH2_ESTADO ((uint32_t)__builtin_offsetof(struct sh2, ctx))

void sh2_reinicia(struct sh2 *c);                  /* lee PC y R15 de los vectores 0 y 1 del bus */
int  sh2_paso(struct sh2 *c);                      /* una instruccion (con su ranura de retardo) o la interrupcion; ciclos */
void sh2_corre(struct sh2 *c, int64_t hasta);      /* corre hasta que t llegue a hasta */
void sh2_pon_irl(struct sh2 *c, int nivel);
int  sh2_dreq(struct sh2 *c, int canal);           /* una peticion de DMA desde fuera; 1 si hizo una transferencia */
int  sh2_dma_activo(const struct sh2 *c, int canal);
void sh2_sanea(struct sh2 *c);                     /* despues de cargar una partida */
/* para las pruebas */
uint32_t sh2_lee32(struct sh2 *c, uint32_t a);
void sh2_esc32(struct sh2 *c, uint32_t a, uint32_t v);
#endif
