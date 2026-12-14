/* SOMA_744_COMMODORE64: el Commodore 64 (PAL, 1982). La CPU es el 6502 de la NES (cpu6502.c, con el modo decimal y las
 * instrucciones no oficiales: el 6510 es eso mas el puerto de $00/$01); aqui va el resto:
 *   - la memoria: 64 KB de RAM, BASIC, KERNAL, la ROM de caracteres y la E/S segun el puerto $01 (y los cartuchos .crt de 8 y
 *     16 KB, Ocean y Magic Desk);
 *   - el VIC-II linea a linea (c64_vic.c): texto, multicolor, mapa de bits, color extendido, los 8 sprites con sus choques y
 *     prioridades, el scroll fino, las lineas malas que paran a la CPU, el borde (y abrirlo arriba y abajo) y la IRQ de raster;
 *   - el SID (c64_sid.c): 3 voces (triangulo, sierra, pulso y ruido, sincro y anillo), ADSR y el filtro;
 *   - las dos CIA 6526: temporizadores, reloj del dia, el teclado (8 x 8) y los joysticks, el banco del VIC y la NMI;
 *   - cargar: .prg y .t64 (se teclea RUN), .d64 (se teclea LOAD"*",8,1 y RUN; la orden LOAD del KERNAL se atiende aqui, sin
 *     1541: los juegos que traen su propio cargador rapido no van) y .crt.
 * Las ROM (KERNAL, BASIC y caracteres) las pone el jugador en roms/bios, como las del CPC. Puro: sin memoria dinamica ni sistema;
 * se prueba en el anfitrion (tests/test_c64_744.c). */
#ifndef SOMA_C64_H
#define SOMA_C64_H
#include <stdint.h>
#include "cpu6502.h"

#define C64_ANCHO   384                 /* 32 puntos de borde a cada lado de los 320 */
#define C64_ALTO    272                 /* las lineas 16 a 287 */
#define C64_ROM_MAX (1u << 20)          /* un .d64 de 40 pistas o un .crt grande caben */
#define C64_LINEAS  312
#define C64_CICLOS  63                  /* por linea (PAL) */
#define C64_RELOJ   985248u
enum { C64_ARRIBA = 1, C64_ABAJO = 2, C64_IZQ = 4, C64_DCHA = 8, C64_FUEGO = 16 };
enum { C64_PRG = 1, C64_T64, C64_D64, C64_CRT };

struct c64_cia {
    uint8_t pra, prb, ddra, ddrb;
    uint16_t ta, tb, ta_l, tb_l;        /* contador y valor de recarga */
    uint8_t cra, crb, icr_masc, icr;    /* icr: lo que ha pasado (bit 7 = se pide la interrupcion) */
    uint8_t tod[4], tod_lat[4], alarma[4], tod_parado, tod_latch;
    uint32_t tod_div;                   /* ciclos hasta la proxima decima */
    uint8_t sdr;
};

struct c64_voz {
    uint32_t acc;                       /* el acumulador de 24 bits */
    uint16_t frec, pw;
    uint8_t ctrl, ad, sr;
    uint32_t ruido;                     /* el registro de 23 bits */
    uint8_t env, est;                   /* el nivel (0-255) y el estado: 0 ataque, 1 caida/sostenido, 2 relajacion */
    uint32_t env_cnt, exp_cnt;
    int msb_ant;                        /* para la sincro */
};
struct c64_sid {
    uint8_t reg[32];
    struct c64_voz v[3];
    int32_t bp, lp;                     /* el filtro de variable de estado (Q16) */
    uint32_t frac;                      /* ciclos de CPU por muestra (Q16) */
};

struct c64 {
    struct c6502 cpu;
    uint8_t ram[65536];
    uint8_t color[1024];                /* la RAM de color (4 bits) */
    uint8_t puerto, ddr;                /* el puerto del 6510 ($01) y su direccion ($00) */
    struct c64_cia cia[2];
    struct c64_sid sid;
    /* el VIC-II */
    uint8_t vic[64];
    int raster, ciclo;                  /* la linea en curso y el ciclo dentro de ella */
    uint16_t vc, vcbase; uint8_t rc; int muestra;   /* contadores de la matriz; muestra: estado de pantalla (no de reposo) */
    int linea_mala_ok;                  /* DEN se ha visto en la linea $30 */
    int borde_v;                        /* el biestable del borde de arriba y abajo */
    uint8_t mat[40], col[40];           /* lo leido en la ultima linea mala */
    uint8_t spr_act[8], spr_fila[8], spr_exp[8];   /* sprites: en pantalla, fila (0-20) y el turno de la expansion */
    int irq_vic;
    /* entradas */
    uint8_t teclado[8];                 /* por columna (bit de PA): las filas pulsadas (bit de PB) */
    uint8_t joy[2];                     /* [0] puerto 2, [1] puerto 1: C64_* */
    uint8_t pad[2];                     /* los mandos de SOMA: el 1 va al puerto que lea el juego (casi siempre el 2) */
    int lee_dc00, lee_dc01, prefiere_p1, ult_dc00, ult_dc01; /* cuantas veces lee cada puerto ($DC00 y $DC01) en el cuadro */
    int restore, restore_ant;
    /* el tecleo de la carga */
    char teclea[64]; int teclea_pos, teclea_n, listo;   /* listo: cuadros con el BASIC esperando una tecla */
    int tipo, run_tras_load;
    /* sonido */
    int frec_salida; int16_t buf[4096]; int n;
    int32_t hp_x, hp_y;
    uint64_t cuadros, ciclos_tot;
    int32_t credito;                    /* ciclos de CPU que faltan (o sobran) de la ultima tanda */
    /* el cartucho */
    int crt_tipo, crt_banco, exrom, game;
    /* lo que no va en las partidas guardadas */
    const uint8_t *kernal, *basic, *chargen;
    const uint8_t *img; uint32_t img_tam;                 /* el .d64 (o el .prg o .t64) */
    const uint8_t *crt_l[64], *crt_h[64];                 /* los bancos del cartucho (ROML y ROMH) */
    uint32_t pantalla[C64_ANCHO * C64_ALTO];
    uint32_t *destino;
    char titulo[40];
    /* SOMA_791_DECO_C64: el Deconstructor mira cada instruccion (0 = nadie); no va en las partidas */
    void (*deco_traza)(void *ctx, uint16_t pc);
    void *deco_ctx;
};

/* rom: el .prg, .t64, .d64 o .crt; kernal, basic (8 KB) y chargen (4 KB). 0 bien, -1 el archivo no vale, -2 faltan las ROM */
int  c64_carga(struct c64 *m, uint8_t *rom, uint32_t tam, const uint8_t *kernal, const uint8_t *basic, const uint8_t *chargen, const char *ruta);
void c64_reinicia(struct c64 *m);
void c64_cuadro(struct c64 *m);
void c64_pon_salida(struct c64 *m, int frec);
int  c64_saca(struct c64 *m, int16_t *o, int max);
void c64_teclas_pc(struct c64 *m, const uint8_t *pulsadas);   /* 256 bits: los codigos de teclado_pulsada */
int  c64_tipo_de(const uint8_t *d, uint32_t n, const char *ruta);   /* C64_* o 0 */
uint32_t c64_estado_tam(void);
uint32_t c64_estado_guarda(const struct c64 *m, uint8_t *b, uint32_t cap);
int  c64_estado_carga(struct c64 *m, const uint8_t *b, uint32_t n);
/* piezas (pruebas y c64_vic.c / c64_sid.c) */
uint8_t c64_lee(struct c64 *m, uint16_t a);
int  c64_vista(const struct c64 *m, uint16_t a);   /* SOMA_791: lo que ve la CPU en a, sin tocar nada: el byte, -1 la E/S o -2 una ROM del C64 */
void c64_esc(struct c64 *m, uint16_t a, uint8_t v);
uint8_t c64_vic_lee_mem(const struct c64 *m, uint16_t a);   /* lo que ve el VIC (14 bits dentro de su banco) */
void c64_vic_linea(struct c64 *m);                          /* pinta la linea m->raster */
int  c64_vic_robo(const struct c64 *m);                     /* ciclos que el VIC le quita a la CPU en esta linea */
void c64_vic_fin_linea(struct c64 *m);
uint8_t c64_vic_lee(struct c64 *m, uint8_t r);
void c64_vic_esc(struct c64 *m, uint8_t r, uint8_t v);
uint32_t c64_color(int c);
void c64_sid_reinicia(struct c64_sid *s);
void c64_sid_esc(struct c64_sid *s, uint8_t r, uint8_t v);
uint8_t c64_sid_lee(struct c64_sid *s, uint8_t r);
int16_t c64_sid_muestra(struct c64_sid *s, uint32_t ciclos);  /* avanza los ciclos y da una muestra */
/* el disco: el archivo con ese nombre PETSCII (con * y ?) o el primero; 0 si no esta */
const uint8_t *c64_d64_busca(const uint8_t *d64, uint32_t tam, const uint8_t *nombre, int largo, uint8_t *dest, uint32_t cap, uint32_t *n);
#endif
