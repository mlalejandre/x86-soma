/* SOMA_706_PCENGINE: la PC Engine de NEC y Hudson (1987; TurboGrafx-16 en America), con sus HuCards. El procesador es el HuC6280
 * (huc6280.c); aqui va el resto:
 *   - el HuC6270 (VDC): 64 KB de VRAM, el fondo de casillas de 8x8 a 4 bits con su mapa de 32 a 128 x 32 o 64, 64 sprites de 16 a
 *     32 x 16 a 64 (16 por linea, con el desbordamiento y la colision del 0), la interrupcion de linea (RCR) y la de cuadro, las dos
 *     DMA (VRAM a VRAM y la de la tabla de sprites, con su repeticion) y el desplazamiento por linea;
 *   - el HuC6260 (VCE): 512 colores de 9 bits;
 *   - el sonido del HuC6280: 6 canales de onda de 32 muestras de 5 bits, el modo DDA, el ruido de los canales 5 y 6, el volumen por
 *     canal, el balance y el general en pasos de 1,5 y 3 dB;
 *   - el temporizador, el controlador de interrupciones, el mando (2 botones, Select y Run), la region (PC Engine o TurboGrafx: los
 *     volcados de America con los bits al reves se reconocen y se enderezan), los HuCards de 3 Mbit y el mapeador de Street
 *     Fighter II;
 *   - partidas guardadas.
 * Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_pce_706.c). */
#ifndef SOMA_PCE_H
#define SOMA_PCE_H
#include <stdint.h>
#include "huc6280.h"

#define PCE_ROM_MAX (0x280000u + 512u)
#define PCE_ANCHO 512
#define PCE_ALTO  240
enum { PCE_ARRIBA = 1, PCE_ABAJO = 2, PCE_IZQ = 4, PCE_DCHA = 8, PCE_I = 16, PCE_II = 32, PCE_SELECT = 64, PCE_RUN = 128 };

struct pce_canal {
    uint16_t freq; uint8_t ctrl, bal, onda[32], idx, pos, ruido, dda;
    uint32_t cnt, ncnt, lfsr;
};
struct pce {
    struct huc6280 cpu;
    uint8_t ram[8192];
    /* VDC */
    uint16_t vram[32768], reg[32], satb[256];
    uint8_t ar, estado, satb_pend, dato_lo;
    uint16_t lectura;
    int yoff, byr_escrito, linea, raster;
    /* VCE */
    uint16_t cram[512], cdir; uint8_t vce_ctrl;
    /* sonido */
    struct pce_canal ch[6];
    uint8_t psg_sel, psg_ppal;
    /* temporizador, mando */
    uint8_t t_recarga, t_cnt, t_on;
    int32_t t_ciclos;
    uint8_t joy_sel, joy_clr, botones[2];
    int region_us, lineas;
    int32_t ciclo_linea;
    uint32_t sf2;                      /* el banco del mapeador de Street Fighter II */
    uint8_t tap;                       /* el mando que toca leer (con el multitap: hasta 5) */
    uint64_t cuadros;
    /* lo que no va en las partidas guardadas */
    uint8_t *rom; uint32_t rom_tam;
    int frec_salida; uint32_t frac;
    int16_t buf[4096]; int n;
    /* SOMA_780_DECO_PCE: el Deconstructor ve cada instruccion (antes de hacerla) y lo que va al sonido; pce_carga los pone a 0 */
    void (*deco_traza)(void *ctx, uint16_t pc);
    void (*deco_oye)(void *ctx, uint8_t reg, uint8_t v, uint64_t ciclo);
    void *deco_ctx;
    uint64_t deco_ciclos;              /* a 7,16 MHz, desde que se cargo */
    uint32_t pal32[512];               /* la paleta ya en RGB */
    uint32_t mapa[128];                /* de cada banco de la tarjeta (00-7F), su sitio en la ROM */
    int ancho;                         /* el de la imagen de este cuadro */
    uint32_t pantalla[PCE_ANCHO * PCE_ALTO];
    uint32_t *destino;
    char titulo[40];
};

/* region: -1 auto, 0 Japon (PC Engine), 1 America (TurboGrafx-16). 0 bien */
int  pce_carga(struct pce *p, uint8_t *rom, uint32_t tam, int region, const char *ruta);
void pce_reinicia(struct pce *p);
void pce_cuadro(struct pce *p);
void pce_pon_salida(struct pce *p, int frec);
int  pce_saca(struct pce *p, int16_t *o, int max);
uint32_t pce_estado_tam(void);
uint32_t pce_estado_guarda(const struct pce *p, uint8_t *b, uint32_t cap);
int  pce_estado_carga(struct pce *p, const uint8_t *b, uint32_t n);
int  pce_al_reves(const uint8_t *rom, uint32_t tam);   /* 1 si parece un volcado de America con los bits al reves */
/* piezas (pruebas) */
uint8_t pce_lee(struct pce *p, uint32_t fisica);
void pce_esc(struct pce *p, uint32_t fisica, uint8_t v);
void pce_linea(struct pce *p, int y, uint32_t *o);    /* una linea de la zona activa (y desde 0) */
uint32_t pce_rgb(uint16_t c);
uint32_t pce_rom_dir(const struct pce *p, uint16_t logica);   /* SOMA_780: el sitio en la ROM de una direccion (0xFFFFFFFF si no es ROM) */
#endif
