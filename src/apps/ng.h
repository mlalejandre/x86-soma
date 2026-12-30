/* SOMA_692_NEOGEO: la Neo Geo (AES y MVS). El 68000 y el Z80 son los de la Mega Drive (md_m68k.c, md_z80.c); aqui va el resto:
 * el mapa de memoria (ROM P con su banco, RAM, BIOS, memoria de partidas del MVS y tarjeta de memoria del AES), los registros del
 * sistema (vectores de la BIOS o del cartucho, capa fija de la placa o del cartucho, banco de paletas, bloqueo de la SRAM), el
 * LSPC (VRAM con su modulo, 381 sprites de 16 pixeles de ancho con encadenado, contraccion horizontal y vertical, autoanimacion y
 * volteos, la capa fija de 40x32 letras de 8x8, 2 bancos de 256 paletas de 16 colores, el contador de linea, el temporizador de
 * linea (IRQ2) y la VBL (IRQ1)), el Z80 con sus cuatro bancos y el pestillo de ordenes y respuestas con el 68000, y los mandos.
 * El sonido (YM2610) esta en ng_son.c.
 * Las ROM llegan como un archivo .neo (cabecera de 4 KB y detras P, S, M, V1, V2 y C) y la BIOS aparte (la pone el usuario:
 * SOMA no trae ninguna).
 * Puro: sin memoria dinamica ni sistema; corre en el proceso de ring 3 de las consolas y se prueba en el anfitrion
 * (tests/test_ng_692.c). */
#ifndef SOMA_NG_H
#define SOMA_NG_H
#include <stdint.h>
#include <stddef.h>
#include "md_m68k.h"
#include "md_z80.h"
#include "ng_son.h"
#include "ng_medida.h"

#define NG_ANCHO 320
#define NG_ALTO  224
#define NG_ROM_MAX (174u << 20)           /* SOMA_1400_NEOGEO_VIDEO: el cartucho mas grande que admite la maquina (AES y MVS): C 128 MiB (20 bits de
                                           * casilla), V 16 + 16 (ADPCM-A y B, 24 bits cada una), P 9 (1 fijo y 8 bancos), M 4 (bancos de 8
                                           * bits de 16 KB) y S 512 KB: 173,5 MiB (eran 96) */
#define NG_BIOS_TAM 0x20000u

/* mandos: los de los dos jugadores; A B C D, Start y Select (en el MVS, Select mete una moneda) */
enum { NG_ARRIBA = 1, NG_ABAJO = 2, NG_IZQ = 4, NG_DCHA = 8, NG_A = 16, NG_B = 32, NG_C = 64, NG_D = 128, NG_START = 256, NG_SELECT = 512 };
/* piezas que vienen aparte del juego (la BIOS de la placa) */
enum { NGP_BIOS = 0, NGP_SFIX, NGP_SM1, NGP_LO, NGP_N };

struct ng_neo {                           /* la cabecera de un .neo, ya leida */
    uint32_t p, s, m, v1, v2, c;
    uint32_t anio, genero, ngh;
    char nombre[34], fabricante[18];
};

/* SOMA_1406_NEOGEO_CHIPS: lo que recuerda el chip del cartucho (va en las partidas, detras de lo demas: ng_chip.inc) */
struct ng_chip_est {
    uint32_t base;                        /* SMA y PVC: donde empieza el banco en la ROM P */
    uint32_t cuenta, ct0;                 /* Metal Slug X: el bit por el que va; Fatal Fury 2: el PRO-CT0 */
    uint16_t azar, orden, tapa, resto;    /* SMA: el generador; Metal Slug X: la orden; KOF 98: que se ve en $100 */
    uint16_t ram[0x1000];                 /* PVC y Jockey GP */
};
struct ng_sma;

struct ng {
    struct m68k cpu;
    struct z80 z;
    struct ng_son son;
    uint8_t ram[0x10000];                 /* RAM de trabajo (bytes en el orden del 68000) */
    uint16_t vram[0x10000];               /* VRAM lenta $0000-$7FFF y rapida $8000-$87FF */
    uint16_t pal[2][4096];
    uint8_t zram[2048];
    uint8_t sram[0x10000]; int sram_sucia, sram_bloq;
    uint8_t tarjeta[2048]; int tarjeta_sucia;
    /* LSPC */
    uint16_t vram_dir, vram_mod, lspc_ctrl;
    int anim_cont, anim_cuadro;
    int64_t tim_carga, tim_cont;
    int irq_vbl, irq_tim, irq_ini;
    /* sistema */
    int vec_cart, fix_cart, pal_banco, sombra;
    uint32_t p_banco;
    uint8_t cmd, resp; int nmi_on, nmi_pend;
    uint8_t zb[4];                        /* bancos del Z80: $F000 (2K), $E000 (4K), $C000 (8K), $8000 (16K) */
    /* entradas */
    uint16_t mandos[2];
    int mvs;                              /* 1: recreativa (monedas, memoria de partidas); 0: consola AES (tarjeta de memoria) */
    /* tiempo */
    int linea; int64_t ciclos68, ciclosz;
    uint64_t cuadros; int rtc_cont;
    char titulo[40];
    /* desde aqui, lo que no va en las partidas guardadas */
    const uint8_t *p, *s, *m, *c, *bios, *sfix, *sm1, *lo;
    uint32_t p_tam, s_tam, m_tam, c_tam;
    int p_swap, bios_swap;                /* ROM con los bytes de cada palabra cambiados (como las da MAME) */
    int chip, fija_tipo;                  /* SOMA_1406: el chip del cartucho y como cambia de banco la capa fija (0: no cambia) */
    const struct ng_sma *sma;
    struct ng_chip_est ce;
    int c_cd;                             /* SOMA_715_NEOGEO_CD: los sprites en el orden de la RAM del CD (y la capa fija, la de RAM) */
    struct ng_neo neo;
    struct ng_rom_v v;                    /* SOMA_693: la ROM de las muestras ADPCM */
    struct ng_rtc {                       /* SOMA_724_BARRAS_NEOGEO: el reloj calendario uPD4990 de la placa MVS (serie: DATA, CLK, STB) */
        uint64_t reg;                     /* 48 bits de fecha (seg, min, hora, dia en BCD; dia de la semana, mes; anio BCD) + 4 de orden */
        uint8_t  t[6];                    /* la hora que lleva: seg, min, hora, dia, (mes << 4 | dia de la semana), anio (BCD) */
        int orden, din, clk, stb, dout, modo;   /* modo: 0 retiene, 1 desplaza (DATA OUT = el bit 0) */
        int tp_hz, tp_per;                /* la senal TP: hz (64...4096) o un pulso cada tp_per segundos */
        uint32_t us;                      /* microsegundos del segundo en curso */
    } rtc;
    /* SOMA_787_DECO_NG: el Deconstructor ve cada instruccion del 68000 y del Z80 (antes de hacerla); ng_carga los pone a cero */
    void (*deco_traza)(void *ctx, uint32_t pc);
    void (*deco_ztraza)(void *ctx, uint16_t pc);
    void *deco_ctx, *deco_ctx2;           /* SOMA_1419: el segundo, del depurador (ng_depura.h) */
    void (*deco_cuadro)(void *ctx);       /* SOMA_1426_NEOGEO_PASOS: al empezar cada cuadro, antes de nada */
    /* SOMA_1401_NEOGEO_INSPECTOR: las medidas (ng_mide las empieza y las para; ng_carga las deja paradas) */
    int med_on;
    struct ng_medida med;
    struct {
        uint32_t cuadro_n;                /* sprites de la peor linea del cuadro en curso */
        uint8_t spr[48], pals[32];        /* que sprites y que paletas se han visto en el cuadro en curso */
        int empezado;                     /* ya paso la primera VBL: lo que se cuenta es un cuadro entero */
        uint32_t perro;                   /* cuadros desde que se toco $300001 */
        uint32_t cic, ocio, vuelta;       /* ciclos del cuadro; de ellos, esperando; y los de la vuelta de bucle en curso */
        uint32_t escr, a_escr, a_pc, a_r[16]; uint16_t a_sr;   /* escrituras del 68000, y como estaba todo al empezar la vuelta */
    } medt;
    uint32_t *destino;
    uint32_t rgb[2][4096];                /* las paletas ya en XRGB (se rehacen al escribirlas y al cargar un estado) */
    uint32_t pantalla[NG_ANCHO * NG_ALTO];
};

/* lee la cabecera de un .neo: 0 bien */
int  ng_neo_cabecera(const uint8_t *r, uint32_t tam, struct ng_neo *h);
/* rom: el .neo entero; piezas[NGP_*] y su tam: la BIOS (las que falten, 0). 0 si se puede jugar; -1 no es un .neo;
 * -2 falta la BIOS. */
int  ng_carga(struct ng *n, const uint8_t *rom, uint32_t tam, const uint8_t *const *piezas, const uint32_t *ptam, int mvs);
/* SOMA_1406: hay dos NEO-SMA distintos de Garou y de Metal Slug 3 con el mismo numero de juego: v = 0 (el corriente) o 1. Tras ng_carga */
void ng_cartucho(struct ng *n, int v);
int  ng_cartucho_dos(const struct ng *n);   /* 1 si este juego tiene los dos */
void ng_reinicia(struct ng *n);
/* SOMA_724: pone el reloj de la placa (segundos desde 1970 en hora local; 0 = 1/1/2026) */
void ng_rtc_pon(struct ng *n, int64_t seg);
void ng_cuadro(struct ng *n);
uint32_t ng_estado_tam(void);
uint32_t ng_estado_guarda(const struct ng *n, uint8_t *b, uint32_t cap);
int  ng_estado_carga(struct ng *n, const uint8_t *b, uint32_t len);
/* SOMA_1414_NEOGEO_MUSICA: en un estado guardado, el procesador del sonido recien encendido: el cartucho que viene lleva otro sonido y
 * lo que tuviera a medias ya no esta donde estaba */
static inline void ng_estado_z80_nuevo(uint8_t *b, uint32_t len)
{
    static const uint8_t ZB[4] = { 0x1E, 0x0E, 0x06, 0x02 };
    if (len < 8 + offsetof(struct ng, zb) + 4 || len < 8 + offsetof(struct ng, z) + sizeof(struct z80) || len < 8 + offsetof(struct ng, zram) + 2048) return;
    for (int i = 0; i < 2048; i++) b[8 + offsetof(struct ng, zram) + i] = 0;
    for (int i = 0; i < 4; i++) b[8 + offsetof(struct ng, zb) + i] = ZB[i];
    b[8 + offsetof(struct ng, cmd)] = 0; b[8 + offsetof(struct ng, resp)] = 0;
    for (unsigned i = 0; i < sizeof(int); i++) b[8 + offsetof(struct ng, nmi_on) + i] = b[8 + offsetof(struct ng, nmi_pend) + i] = 0;
    uint8_t *z = b + 8 + offsetof(struct ng, z);
    z[offsetof(struct z80, pc)] = z[offsetof(struct z80, pc) + 1] = 0; z[offsetof(struct z80, sp)] = z[offsetof(struct z80, sp) + 1] = 0xFF;
    z[offsetof(struct z80, im)] = z[offsetof(struct z80, iff1)] = z[offsetof(struct z80, iff2)] = z[offsetof(struct z80, halt)] = z[offsetof(struct z80, ei)] = 0;
}
/* SOMA_1402_NEOGEO_BIOS: la BIOS de SOMA (ng_bios.s; NG_BIOS_TAM bytes) y su capa fija (letra de 8x8 en la pagina 437; 128 KB, o 0 si no
 * se quiere), para jugar y crear sin la de la consola. El modo, AES o MVS, lo mira ella en la placa (struct ng.mvs) */
void ng_bios_soma(uint8_t *bios, uint8_t *sfix);
#define NG_SFIX_TAM 0x20000u
/* SOMA_1401: empieza (1) o para (0) las medidas de n->med */
void ng_mide(struct ng *n, int si);
/* SOMA_1400: que casilla (0..31) y que linea de ella (0..15) salen en la linea sl de un sprite contraido a zy y de `alto` casillas;
 * lo: la tabla de la placa (0 = se calcula) */
void ng_encoge(const uint8_t *lo, int sl, int zy, int alto, int *tile, int *ly);
/* piezas puras (pruebas) */
uint16_t ng_lee16(struct ng *n, uint32_t a);
uint8_t  ng_lee8(struct ng *n, uint32_t a);
void ng_esc16(struct ng *n, uint32_t a, uint16_t v);
void ng_esc8(struct ng *n, uint32_t a, uint8_t v);
uint32_t ng_color(uint16_t c);            /* color de la paleta (16 bits de la Neo Geo) a XRGB */
void ng_linea(struct ng *n, int y);       /* dibuja la linea y (0..223) de la pantalla */
int  ng_pieza_valida(int id, const uint8_t *d, uint32_t tam);   /* la BIOS, la capa fija, el Z80 y la tabla de contraccion */
void ng_enlaza(struct ng *n);             /* SOMA_715: los enganches del 68000 y del Z80 (la Neo Geo CD cambia luego los suyos) */
#endif
