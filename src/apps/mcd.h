/* SOMA_716_MEGACD: el Mega-CD. Es una Mega Drive (md_core.c, enganchada con struct md_ext como el 32X) y, al lado, otra 68000 a
 * 12,5 MHz con su RAM de programa (512 KB), la Word RAM que comparten las dos (256 KB, en modo 2M de una u otra, o en dos mitades
 * de 1M), el gate array (registros de comunicacion, interrupciones, temporizador, cronometro, letras, el CDC y el procesador de
 * graficos que gira y escala), el sonido PCM RF5C164 (8 canales) y el CD (datos y audio). Los discos llegan como el contenedor de
 * disco.h (un .cue con sus .bin, o un .iso) y empiezan con "SEGADISCSYSTEM".
 *
 * Funciona sin la BIOS de Sega: SOMA pone una propia en las dos CPU, con las entradas donde las tiene la de verdad (la tabla de saltos
 * de la CPU secundaria en $5F00 y la de la principal en $FFFD00). Cada entrada que hace algo es una instruccion ilegal y un RTS: el
 * emulador hace lo que haria la BIOS (cargar el IP y el SP del sector 0, leer sectores del CD y pasarlos por el CDC, tocar pistas de
 * audio, la memoria de partidas...) y sigue. El codigo de seguridad del IP no se ejecuta: se reconoce por su tamano y su CRC.
 * Puro: sin memoria dinamica ni sistema; corre en el proceso de ring 3 de las consolas y se prueba en el anfitrion. */
#ifndef SOMA_MCD_H
#define SOMA_MCD_H
#include <stdint.h>
#include "md_core.h"
#include "disco.h"

#define MCD_ROM_MAX (800u << 20)
#define MCD_CDDA_MAX 800                  /* pares de muestras del CD por cuadro */
#define MCD_PCM_MAX 640                   /* pares de muestras del PCM por cuadro (32 552 Hz) */
#define MCD_FIFO 5                        /* sectores que guarda el CDC */
#define MCD_BRAM 0x2000

/* la BIOS de SOMA: entradas */
enum {
    MB_ARRANQUE = 0x0200, MB_RTE = 0x0210,                    /* CPU principal (en su ROM) */
    MB_TABLA = 0x0280, MB_STUBS = 0x0400,                     /* la tabla de saltos de la BIOS principal ($280 + 4n) y sus entradas */
    SB_ARRANQUE = 0x0200, SB_INT2 = 0x0240, SB_RTE = 0x0280, SB_RTS = 0x0290, SB_CDBIOS = 0x02A0, SB_BURAM = 0x02A8,
    SB_CDBOOT = 0x02B0, SB_VSYNC = 0x02C0, SB_FIN = 0x0600   /* CPU secundaria (en su RAM de programa) */
};

struct mcd_pcm_canal { uint8_t env, pan, st; uint16_t fd, ls; uint32_t dir; };
struct mcd {
    struct md md;                         /* la primera: md_ext recibe la struct md */
    struct m68k sub;
    uint8_t prg[0x80000];
    uint8_t wram[0x40000];                /* en 2M, tal cual; en 1M, las dos mitades entrelazadas por palabras */
    uint8_t pcm_ram[0x10000];
    uint8_t bram[MCD_BRAM]; int bram_sucia;
    /* el gate array */
    uint8_t sres, sbrq, ifl2, wp, bk, modo, dmna, ret, pm;
    uint16_t hint, comflags, comcmd[8], comstat[8];
    uint8_t mascara, pend;                /* interrupciones de la CPU secundaria: bits 1-6 */
    uint8_t temporizador; int tim_cont, tim_ciclos;
    uint16_t cronometro; int crono_ciclos;
    uint8_t led;
    uint16_t cdc_modo, dma_dir;           /* bits 8-10 DD, 14 DSR, 15 EDT */
    uint16_t letra_color, letra_bits;
    uint16_t asic[8];                     /* $FF8058..$FF8066 */
    /* el PCM */
    struct mcd_pcm_canal can[8]; uint8_t pcm_ctrl, pcm_on, pcm_sel;
    int16_t pcm_buf[MCD_PCM_MAX * 2]; int pcm_n; int64_t pcm_acum;
    /* el CD */
    int leyendo; uint32_t lba, quedan;    /* lo que lee el CDC */
    uint32_t fifo[MCD_FIFO]; int fifo_n;  /* sectores listos (su LBA) */
    uint32_t actual; int hay_actual; uint32_t host_pos;   /* el que se transfiere */
    int64_t cd_acum;                      /* reloj maestro hacia el siguiente sector */
    int sonando, bucle, pausa; uint32_t cd_lba, cd_hasta, cd_m, cd_ini; int fader; int64_t cdda_acum;
    int16_t cdda[MCD_CDDA_MAX * 2]; int cdda_n;
    uint8_t pista;
    int arrancado, sub_arrancada; uint32_t fallo; uint32_t sp_usercall[4];
    int64_t sub_t;                        /* milesimas de reloj maestro */
    char titulo[49];
    /* desde aqui, lo que no va en las partidas guardadas */
    struct disco disco;
    int frec;
    uint8_t rom[0x20000];                 /* la BIOS principal de SOMA */
};

int  mcd_carga(struct mcd *c, uint8_t *img, uint32_t tam, int region);   /* 0 bien; -1 no es un disco; -2 no es de Mega-CD */
void mcd_reinicia(struct mcd *c);
void mcd_cuadro(struct mcd *c);
void mcd_salida(struct mcd *c, int frec);
int  mcd_saca(struct mcd *c, int16_t *out, int max);
uint32_t mcd_estado_tam(void);
uint32_t mcd_estado_guarda(const struct mcd *c, uint8_t *b, uint32_t cap);
int  mcd_estado_carga(struct mcd *c, const uint8_t *b, uint32_t len);
/* piezas puras (pruebas) */
uint8_t  mcd_sub_lee8(struct mcd *c, uint32_t a);
uint16_t mcd_sub_lee16(struct mcd *c, uint32_t a);
void mcd_sub_esc8(struct mcd *c, uint32_t a, uint8_t v);
void mcd_sub_esc16(struct mcd *c, uint32_t a, uint16_t v);
void mcd_pcm_muestra(struct mcd *c, int16_t *l, int16_t *r);   /* una muestra del RF5C164 */
void mcd_asic(struct mcd *c);                                   /* el procesador de graficos: una imagen entera */
#endif
