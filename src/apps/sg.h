/* SOMA_703_SG1000: la Sega SG-1000 (y la SG-1000 II y los cartuchos de la SC-3000), la primera consola de Sega (1983). El Z80 es el
 * de la Mega Drive (md_z80.c), el video el TMS9918A (tms9918.c) y el sonido el SN76489AN (sn76489.c); aqui va el resto: la memoria
 * (la ROM hasta 48 KB a la vista, el mapeador de Sega para las mas grandes y los 8 KB de RAM de algunos cartuchos), los puertos,
 * los dos mandos y el boton de pausa (NMI), la norma (NTSC o PAL) y las partidas guardadas.
 * Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_sg_703.c). */
#ifndef SOMA_SG_H
#define SOMA_SG_H
#include <stdint.h>
#include "md_z80.h"
#include "tms9918.h"
#include "sn76489.h"

#define SG_ROM_MAX (1u << 20)
enum { SG_ARRIBA = 1, SG_ABAJO = 2, SG_IZQ = 4, SG_DCHA = 8, SG_B1 = 16, SG_B2 = 32, SG_PAUSA = 64 };

struct sg {
    struct z80 z;
    struct tms9918 vdp;
    struct sn76489 psg;
    uint8_t ram[2048];                 /* la de la consola (C000-FFFF, repetida) */
    uint8_t ram_cart[8192];            /* la de algunos cartuchos (8000-BFFF, si la ROM no llega ahi) */
    uint8_t marco[4]; int mapeador; uint32_t bancos;
    uint8_t botones[2]; int pausa_ant;
    int pal, lineas;
    int32_t ciclo_linea;
    uint64_t cuadros;
    /* lo que no va en las partidas guardadas */
    uint8_t *rom; uint32_t rom_tam;
    uint32_t pantalla[TMS_ANCHO * TMS_ALTO];
    uint32_t *destino;
    char titulo[40];
    /* SOMA_783_DECO_SG: el Deconstructor ve cada instruccion (antes de hacerla) y lo que se manda al SN76489; fuera de la partida
     * guardada (sg_carga los pone a cero) */
    void (*deco_traza)(void *ctx, uint16_t pc);
    void (*deco_oye)(void *ctx, int puerto, uint8_t v, int64_t ciclo);
    void *deco_ctx;
    int64_t ciclos;
};

int  sg_carga(struct sg *s, uint8_t *rom, uint32_t tam, int region, const char *ruta);   /* region: 2 = PAL; 0 bien */
void sg_reinicia(struct sg *s);
void sg_cuadro(struct sg *s);
void sg_pon_salida(struct sg *s, int frec);
int  sg_saca(struct sg *s, int16_t *o, int max);
uint32_t sg_rom_dir(const struct sg *s, uint16_t a);               /* SOMA_783: el sitio en la ROM de la direccion a (0xFFFFFFFF si no es ROM) */
uint32_t sg_estado_tam(void);
uint32_t sg_estado_guarda(const struct sg *s, uint8_t *b, uint32_t cap);
int  sg_estado_carga(struct sg *s, const uint8_t *b, uint32_t n);
/* piezas (pruebas) */
uint8_t sg_lee(struct sg *s, uint16_t a);
void sg_esc(struct sg *s, uint16_t a, uint8_t v);
uint8_t sg_ent(struct sg *s, uint8_t p);
void sg_sal(struct sg *s, uint8_t p, uint8_t v);
#endif
