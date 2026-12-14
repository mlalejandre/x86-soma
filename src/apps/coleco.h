/* SOMA_704_COLECOVISION: la ColecoVision de Coleco (1982). Comparte con la SG-1000 el Z80 (md_z80.c), el TMS9918A (tms9918.c) y el
 * SN76489AN (sn76489.c); aqui va el resto: la BIOS de 8 KB (la pone el jugador, como la de la Neo Geo), 1 KB de RAM repetido, el
 * cartucho de hasta 32 KB y el MegaCart para los mas grandes (bancos de 16 KB que se cambian leyendo de FFC0-FFFF), los dos mandos
 * con su teclado numerico (modo palanca o modo teclado segun el ultimo puerto escrito), la interrupcion del video que llega como
 * NMI y las partidas guardadas.
 * Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_coleco_704.c). */
#ifndef SOMA_COLECO_H
#define SOMA_COLECO_H
#include <stdint.h>
#include "md_z80.h"
#include "tms9918.h"
#include "sn76489.h"

#define CV_ROM_MAX (1u << 20)
#define CV_BIOS 8192
enum { CV_ARRIBA = 1, CV_ABAJO = 2, CV_IZQ = 4, CV_DCHA = 8, CV_FUEGO_I = 16, CV_FUEGO_D = 32 };
#define CV_SIN_TECLA 15                /* teclas: 0-9, 10 = *, 11 = #, 15 = ninguna */

struct coleco {
    struct z80 z;
    struct tms9918 vdp;
    struct sn76489 psg;
    uint8_t ram[1024];
    uint8_t modo_teclado;              /* 1: el ultimo puerto escrito fue el de 0x80 (teclado) */
    uint8_t botones[2], tecla[2];
    uint32_t banco;                    /* MegaCart: el banco de C000-FFFF */
    int megacart, irq_ant, pal, lineas;
    int32_t ciclo_linea;
    uint64_t cuadros;
    /* lo que no va en las partidas guardadas */
    uint8_t *rom; uint32_t rom_tam, bancos;
    const uint8_t *bios;
    uint32_t pantalla[TMS_ANCHO * TMS_ALTO];
    uint32_t *destino;
    char titulo[40];
    /* SOMA_785_DECO_CV: el Deconstructor ve cada instruccion (antes de hacerla) y lo que se manda al SN76489; fuera de la partida
     * guardada (cv_carga los pone a cero) */
    void (*deco_traza)(void *ctx, uint16_t pc);
    void (*deco_oye)(void *ctx, int puerto, uint8_t v, int64_t ciclo);
    void *deco_ctx;
    int64_t ciclos;
};

/* bios: CV_BIOS bytes. region: 2 = PAL. 0 bien, -1 la ROM no vale, -2 sin BIOS */
int  cv_carga(struct coleco *c, uint8_t *rom, uint32_t tam, const uint8_t *bios, uint32_t bios_tam, int region, const char *ruta);
void cv_reinicia(struct coleco *c);
void cv_cuadro(struct coleco *c);
void cv_pon_salida(struct coleco *c, int frec);
int  cv_saca(struct coleco *c, int16_t *o, int max);
uint32_t cv_rom_dir(const struct coleco *c, uint16_t a);           /* SOMA_785: el sitio en el cartucho de la direccion a (0xFFFFFFFF si no es) */
uint32_t cv_estado_tam(void);
uint32_t cv_estado_guarda(const struct coleco *c, uint8_t *b, uint32_t cap);
int  cv_estado_carga(struct coleco *c, const uint8_t *b, uint32_t n);
int  cv_cabecera(const uint8_t *rom, uint32_t tam);   /* 1 si empieza (o su ultimo banco empieza) por AA 55 o 55 AA */
/* piezas (pruebas) */
uint8_t cv_lee(struct coleco *c, uint16_t a);
void cv_esc(struct coleco *c, uint16_t a, uint8_t v);
uint8_t cv_ent(struct coleco *c, uint8_t p);
void cv_sal(struct coleco *c, uint8_t p, uint8_t v);
#endif
