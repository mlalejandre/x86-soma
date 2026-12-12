/* SOMA_715_NEOGEO_CD: la Neo Geo CD. Por dentro es una Neo Geo AES (ng.c: el 68000, el Z80, el LSPC, el YM2610) con RAM donde la
 * consola de cartucho tiene ROM: 2 MB de programa, 4 MB de sprites, 128 KB de capa fija, 1 MB de muestras y 64 KB del Z80, que se
 * llenan con los archivos del disco. Aqui va lo que la hace distinta: ese mapa de memoria, la ventana de $E00000 por la que el
 * 68000 llega a las RAM de video y sonido, la DMA, los registros de $FF0000, la memoria de partidas de 8 KB, las interrupciones del
 * CD (la VBL en el nivel 1 y la de linea en el 3) y el CD de audio.
 *
 * Funciona sin la BIOS de SNK: SOMA pone una propia de 512 KB en $C00000 con las entradas en las direcciones de la de verdad
 * (los juegos las llaman por su direccion y leen las variables de la BIOS en $10F300-$10FFFF). Cada entrada es una instruccion
 * ilegal y un RTS o RTE: al llegar a ella, el emulador hace lo que haria la BIOS (cargar los archivos de IPL.TXT, pasar el
 * control al juego, leer los mandos, poner una pista de audio, copiar a las RAM de video y sonido...) y sigue por el RTS.
 * Puro: sin memoria dinamica ni sistema; corre en el proceso de ring 3 de las consolas y se prueba en el anfitrion. */
#ifndef SOMA_NGCD_H
#define SOMA_NGCD_H
#include <stdint.h>
#include "ng.h"
#include "disco.h"

#define NGCD_ROM_MAX (800u << 20)         /* un disco con sus pistas de audio */
#define NGCD_BIOS 0xC00000u
#define NGCD_BIOS_TAM 0x80000u
#define NGCD_CDDA_MAX 800                 /* pares de muestras del CD por cuadro (44100 / 59,6) */

/* las entradas de la BIOS (las de la BIOS de verdad: los juegos las llaman por su direccion) */
enum {
    NB_ARRANQUE = 0xC00100, NB_VBL = 0xC00120, NB_NADA = 0xC00140, NB_VUELTA = 0xC00160, NB_PARADA = 0xC00180, NB_ESPERA = 0xC001A0,
    NB_EXC = 0xC00402,                     /* 8 entradas de 6 en 6: arranque, errores de bus y de direccion, ilegal... */
    NB_INT1 = 0xC00438, NB_INT2 = 0xC0043E, NB_RETORNO = 0xC00444, NB_ES = 0xC0044A, NB_CUADRO = 0xC00450, NB_CREDITO = 0xC00456,
    NB_LEE_RELOJ = 0xC0045C, NB_PON_RELOJ = 0xC00462, NB_TARJETA = 0xC00468, NB_TARJETA_ERR = 0xC0046E, NB_COMO = 0xC00474,
    NB_SUMA = 0xC0047A, NB_BORRA_TEXTO = 0xC004C2, NB_BORRA_SPR = 0xC004C8, NB_CD_Q2 = 0xC004CE,
    NB_CD_IRQ60 = 0xC004E0, NB_CD_IRQ5C = 0xC004E6, NB_CD_IRQ58 = 0xC004EC, NB_CD_IRQ54 = 0xC004F2,
    NB_TRAP = 0xC00522, NB_SUBE = 0xC00546, NB_LEE_ARCH = 0xC00552, NB_LEE_ARCH2 = 0xC00564, NB_PISTA = 0xC0056A, NB_CD_Q1 = 0xC00570,
    NB_SONIDO = 0xC00576, NB_SENO = 0xC04000, NB_AZAR = 0xC04200
};

/* mandos: los de la Neo Geo (NG_*) */
struct ngcd {
    struct ng ng;                         /* la parte que va en las partidas: hasta ng.p */
    uint8_t prg[0x200000];
    uint8_t spr[0x400000];
    uint8_t fix[0x20000];
    uint8_t pcm[0x100000];
    uint8_t zram[0x10000];
    uint8_t copia[0x2000]; int copia_sucia;   /* la memoria de partidas */
    /* registros de $FF0000 */
    uint8_t area, bus, spr_banco, pcm_banco;
    int z80_on, vid_on, spr_off, fix_off;
    uint16_t mask1, mask2;
    uint32_t dma_fte, dma_dst, dma_largo; uint16_t dma_patron, dma_conf[9];
    int pais;                             /* 0 Japon, 1 EE. UU., 2 Europa */
    /* la BIOS de SOMA */
    int arrancado, espera, ocupado, latido; uint8_t peticion, inicio, ult[3];
    uint8_t rep_t[2];
    uint32_t raiz_lba, raiz_tam;
    uint32_t fallo;                       /* la ultima entrada de la BIOS que no existe (para el aviso y las pruebas) */
    /* el CD de audio */
    int sonando, bucle; uint32_t cd_lba, cd_hasta, cd_m; uint64_t cd_acum;
    int16_t cdda[NGCD_CDDA_MAX * 2]; int cdda_n;
    char titulo[40];
    /* desde aqui, lo que no va en las partidas guardadas */
    struct disco disco;
    int frec;
    uint8_t bios[NGCD_BIOS_TAM];
};

int  ngcd_carga(struct ngcd *c, const uint8_t *img, uint32_t tam, int pais);   /* 0 bien; -1 no es un disco; -2 no tiene IPL.TXT */
void ngcd_reinicia(struct ngcd *c);
void ngcd_cuadro(struct ngcd *c);
void ngcd_salida(struct ngcd *c, int frec);
int  ngcd_saca(struct ngcd *c, int16_t *out, int max);
uint32_t ngcd_estado_tam(void);
uint32_t ngcd_estado_guarda(const struct ngcd *c, uint8_t *b, uint32_t cap);
int  ngcd_estado_carga(struct ngcd *c, const uint8_t *b, uint32_t len);
/* piezas puras (pruebas) */
uint8_t  ngcd_lee8(struct ngcd *c, uint32_t a);
uint16_t ngcd_lee16(struct ngcd *c, uint32_t a);
void ngcd_esc8(struct ngcd *c, uint32_t a, uint8_t v);
void ngcd_esc16(struct ngcd *c, uint32_t a, uint16_t v);
int  ngcd_carga_archivo(struct ngcd *c, const char *nombre, uint32_t banco, uint32_t off);   /* como lo pide IPL.TXT: 0 bien */
#endif
