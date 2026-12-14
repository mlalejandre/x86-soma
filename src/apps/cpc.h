/* SOMA_736_AMSTRAD_CPC: el Amstrad CPC 6128 (1985; tambien juega lo del 464 y el 664). El Z80 es el de la Mega Drive (md_z80.c) y el
 * sonido el AY-3-8910 del MSX (ay8910.c, aqui el 8912 a 1 MHz); aqui va el resto:
 *   - la Gate Array: los 27 colores (32 codigos), los modos 0, 1 y 2, las ROM de abajo y de arriba, la interrupcion cada 52 lineas
 *     (y su ajuste con el VSYNC) y la RAM de 128 KB en sus 8 configuraciones;
 *   - el CRTC 6845 por lineas: el ancho, el alto, el comienzo de la pantalla, el VSYNC y el desplazamiento horizontal (con eso se
 *     ven tambien las pantallas grandes y los scroll por hardware);
 *   - el PPI 8255: el AY por su puerto A, el teclado (10 filas) por el puerto C y el VSYNC por el B;
 *   - la disquetera: el uPD765 (cpc_fdc.c) con los .dsk normales y extendidos (con sus sectores raros);
 *   - las instantaneas .sna (v1, v2 y v3, 64 o 128 KB);
 *   - el teclado del PC en la matriz del CPC, los dos joysticks y el tecleo solo al arrancar un disco (RUN"juego o |CPM).
 * La ROM del sistema (la del CPC 6128 o del 464, y AMSDOS para los discos) la pone el jugador en roms/bios; Amstrad permite
 * repartirlas para emuladores. Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_cpc_736.c). */
#ifndef SOMA_CPC_H
#define SOMA_CPC_H
#include <stdint.h>
#include "md_z80.h"
#include "ay8910.h"

#define CPC_ANCHO   384                 /* 48 caracteres del CRTC de 8 puntos (modo 1); el modo 2 mezcla cada dos puntos */
#define CPC_ALTO    272
#define CPC_ROM_MAX (2u << 20)          /* un .dsk de 2 caras y 84 pistas extendido cabe de sobra */
#define CPC_PISTAS  84
enum { CPC_ARRIBA = 1, CPC_ABAJO = 2, CPC_IZQ = 4, CPC_DCHA = 8, CPC_F2 = 16, CPC_F1 = 32 };   /* los bits de la fila 9 */
enum { CPC_DSK = 1, CPC_SNA = 2 };

/* el uPD765 */
struct cpc_fdc {
    uint8_t cmd[9]; int ncmd, largo;    /* la orden que se esta recibiendo y su largo */
    uint8_t res[7]; int nres, largo_res;
    int fase;                           /* 0 orden, 1 datos al Z80, 2 datos del Z80, 3 resultado */
    uint8_t pista[2], motor;            /* la pista fisica de cada unidad */
    uint8_t c, h, r, n, eot;            /* el sector en curso */
    int unidad, cara, orden, ultimo;    /* ultimo: el sector visto por READ ID (gira) */
    uint32_t pos, largo_sec, off_sec;   /* dentro del sector en curso: posicion, bytes y donde esta en el .dsk */
    uint8_t st1_sec, st2_sec;           /* los del sector (del .dsk extendido) */
    int hay_int; uint8_t st0_int;       /* el resultado de SEEK/RECALIBRATE para SENSE INTERRUPT */
    int formatea;                       /* FORMAT: bytes que faltan */
};

struct cpc {
    struct z80 z;
    struct ay8910 psg;
    struct cpc_fdc fdc;
    uint8_t ram[131072];
    /* la Gate Array */
    uint8_t pluma, paleta[17];          /* 0-15 y el borde (16): el codigo de color (0-31) */
    uint8_t modo, rmr, ram_cfg, rom_arriba;
    uint8_t cuenta_int; int tras_vs;    /* lineas desde el VSYNC (para el ajuste de la interrupcion) */
    /* el CRTC */
    uint8_t crtc_sel, crtc[18];
    int vcc, rc, ajuste, en_ajuste, vs_lineas;
    uint16_t ma_fila;
    /* el PPI */
    uint8_t ppi_a, ppi_c, ppi_ctrl, psg_lee;
    /* entradas */
    uint8_t teclado[10];                /* la matriz: un bit a 1 = pulsada (lo del PC) */
    uint8_t joy[2];
    /* el monitor */
    int y_mon, lineas_sin_vs;
    int32_t us;                         /* microsegundos (ciclos de 4 T) que sobran de la linea anterior */
    int64_t lineas;
    uint64_t cuadros;
    /* el tecleo del arranque */
    char teclea[48]; int teclea_pos; uint32_t teclea_t;
    int tipo;                           /* CPC_DSK o CPC_SNA */
    /* lo que no va en las partidas guardadas */
    uint8_t *dsk; uint32_t dsk_tam; int dsk_ext, caras, pistas;
    uint32_t pista_off[CPC_PISTAS * 2];  /* donde empieza cada "Track-Info" (0 = sin formatear) */
    const uint8_t *os, *basic, *amsdos;
    uint8_t sis_junto[32768];           /* el sistema y el BASIC si llegan en dos archivos de 16 KB */
    uint32_t pantalla[CPC_ANCHO * CPC_ALTO];
    uint32_t *destino;
    char titulo[40];
    /* SOMA_792_DECO_CPC: el Deconstructor mira cada instruccion (0 = nadie); no va en las partidas */
    void (*deco_traza)(void *ctx, uint16_t pc);
    void *deco_ctx;
};

/* rom: el .dsk o el .sna; sis: 32 KB (sistema y BASIC, del 6128 o del 464); amsdos: 16 KB o 0 (sin el, los discos no van).
 * 0 bien, -1 el archivo no vale, -2 sin la ROM del sistema, -3 un disco sin AMSDOS */
int  cpc_carga(struct cpc *c, uint8_t *rom, uint32_t tam, const uint8_t *sis, uint32_t sis_tam, const uint8_t *amsdos, uint32_t amsdos_tam, const char *ruta);
void cpc_reinicia(struct cpc *c);
void cpc_cuadro(struct cpc *c);
void cpc_pon_salida(struct cpc *c, int frec);
int  cpc_saca(struct cpc *c, int16_t *o, int max);
void cpc_teclas_pc(struct cpc *c, const uint8_t *pulsadas);   /* las 256 teclas del PC (32 bytes, un bit cada una) */
uint32_t cpc_estado_tam(void);
uint32_t cpc_estado_guarda(const struct cpc *c, uint8_t *b, uint32_t cap);
int  cpc_estado_carga(struct cpc *c, const uint8_t *b, uint32_t n);
int  cpc_es_dsk(const uint8_t *d, uint32_t n);
int  cpc_es_sna(const uint8_t *d, uint32_t n);
/* lo que se teclea para arrancar el disco ("RUN\"DISC" o "|CPM"); 0 si no hay nada que arrancar */
int  cpc_arranque(const struct cpc *c, char *o, uint32_t cap);
/* piezas (pruebas y el Deconstructor) */
uint8_t cpc_lee(struct cpc *c, uint16_t a);
int  cpc_vista(const struct cpc *c, uint16_t a);   /* SOMA_792: lo que ve la CPU en a: el byte de la RAM o -2 si es la ROM */
void cpc_esc(struct cpc *c, uint16_t a, uint8_t v);
uint8_t cpc_ent(struct cpc *c, uint16_t p);
void cpc_sal(struct cpc *c, uint16_t p, uint8_t v);
uint32_t cpc_color(int codigo);         /* el RGB de un codigo de color de la Gate Array */
/* la disquetera (cpc_fdc.c) */
int  cpc_dsk_prepara(struct cpc *c);    /* lee la tabla de pistas; 0 bien */
uint8_t cpc_fdc_estado(struct cpc *c);
uint8_t cpc_fdc_lee(struct cpc *c);
void cpc_fdc_escribe(struct cpc *c, uint8_t v);
/* un sector del disco (unidad 0): sus datos en el .dsk y su largo; 0 si no esta */
uint8_t *cpc_sector(struct cpc *c, int pista, int cara, uint8_t r, uint32_t *largo);
uint8_t cpc_primer_sector(struct cpc *c, int pista, int cara);   /* el R del primer sector de la pista (0 si no hay) */
#endif
