/* SOMA_378_MASTER_SYSTEM: la Sega Master System y la Game Gear. El Z80 es el de la Mega Drive (md_z80.c); aqui va el resto:
 * el VDP en modo 4 (fondo con desplazamiento y sus bloqueos, 64 sprites con zoom, 8 por linea, colision y desbordamiento,
 * interrupcion de cuadro y de linea, contadores V y H, 192/224/240 lineas), la paleta de 6 bits (12 bits en la Game Gear y su
 * ventana de 160x144), el SN76489 (estereo en la Game Gear), los mapeadores Sega (con la RAM del cartucho) y Codemasters, los
 * mandos, el boton de pausa (NMI), la region (Japon o exportacion, NTSC o PAL) y las partidas guardadas.
 * Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_sms_378.c). */
#ifndef SOMA_SMS_H
#define SOMA_SMS_H
#include <stdint.h>
#include "md_z80.h"

#define SMS_ANCHO 256
#define SMS_ALTO  240
#define SMS_ROM_MAX (4u << 20)

/* mandos (como en la consola: 1 y 2; la pausa de la Master System o el Start de la Game Gear) */
enum { SMS_ARRIBA = 1, SMS_ABAJO = 2, SMS_IZQ = 4, SMS_DCHA = 8, SMS_B1 = 16, SMS_B2 = 32, SMS_PAUSA = 64, SMS_RESET = 128 };

struct sms_vdp {
    uint8_t vram[16384];
    uint8_t cram[64];
    uint8_t reg[16];
    uint16_t dir; uint8_t codigo, latch, primero, buffer;
    uint8_t estado;                    /* bit 7 cuadro, 6 desbordamiento, 5 colision */
    int linea_pend;                    /* interrupcion de linea pendiente */
    int contador;                      /* contador de lineas */
    int linea;                         /* la linea que se esta dibujando */
    int vscroll_cuadro;                /* el desplazamiento vertical se toma al empezar el cuadro */
    int gg;                            /* Game Gear: CRAM de 12 bits */
    uint8_t cram_latch;
};

struct sms {
    struct z80 z;
    struct sms_vdp vdp;
    /* SN76489 */
    int psg_per[4], psg_vol[4], psg_cnt[4], psg_sal[4], psg_ult, psg_ruido; uint16_t psg_lfsr; uint8_t psg_pan;
    int32_t psg_resto;
    int frec_salida; uint32_t paso_rs, pos_rs; int16_t prev_l, prev_r, cur_l, cur_r;
    int16_t buf[8192]; int n;
    /* el cartucho */
    uint8_t *rom; uint32_t rom_tam, bancos;    /* bancos de 16 KB (potencia de dos) */
    uint8_t ram[8192];
    uint8_t sram[32768]; int sram_usada, sram_sucia;
    uint8_t marco[4];                  /* registros del mapeador Sega (FFFC-FFFF) */
    int codemasters; uint8_t cm[3];
    uint8_t mem_ctrl, io_ctrl;
    /* la consola */
    int gg, pal, japon;
    uint8_t botones[2];
    int pausa_ant;
    int lineas;                        /* 262 (NTSC) o 313 (PAL) */
    int64_t ciclos;                    /* ciclos del Z80 desde el arranque */
    int32_t ciclo_linea;               /* ciclos ya hechos en la linea actual */
    uint64_t cuadros;
    uint32_t pantalla[SMS_ANCHO * SMS_ALTO];
    uint32_t *destino;                 /* donde se dibuja (0 = no se dibuja este cuadro) */
    char titulo[40];
    /* SOMA_778_DECO_SMS: el Deconstructor ve cada instruccion (antes de hacerla) y lo que se manda al sonido (puerto: 0 el SN76489,
     * 1 el estereo de la Game Gear). Fuera de la partida guardada; sms_carga los pone a 0 */
    void (*deco_traza)(void *ctx, uint16_t pc);
    void (*deco_oye)(void *ctx, int puerto, uint8_t v, int64_t ciclo);
    void *deco_ctx;
};

/* rom: buffer de SMS_ROM_MAX bytes. gg: -1 por la cabecera/extension, 0 Master System, 1 Game Gear.
 * region: -1 auto, 0 Japon, 1 America, 2 Europa (PAL). Devuelve 0 si se puede jugar. */
int  sms_carga(struct sms *s, uint8_t *rom, uint32_t tam, int gg, int region);
void sms_reinicia(struct sms *s);
void sms_cuadro(struct sms *s);
int  sms_ancho(const struct sms *s);
int  sms_alto(const struct sms *s);
const uint32_t *sms_imagen(const struct sms *s, int *stride);     /* el principio de lo visible (la ventana de la Game Gear) */
void sms_pon_salida(struct sms *s, int frec);
int  sms_saca(struct sms *s, int16_t *out, int max_marcos);
uint32_t sms_estado_tam(void);
uint32_t sms_estado_guarda(const struct sms *s, uint8_t *b, uint32_t cap);
int  sms_estado_carga(struct sms *s, const uint8_t *b, uint32_t n);
/* piezas puras (pruebas) */
int  sms_cabecera(const uint8_t *rom, uint32_t tam, int *region_cod);   /* 1 si tiene "TMR SEGA"; region_cod = el nibble de region */
uint8_t sms_lee(struct sms *s, uint16_t a);
void sms_esc(struct sms *s, uint16_t a, uint8_t v);
uint8_t sms_ent(struct sms *s, uint8_t p);
void sms_sal(struct sms *s, uint8_t p, uint8_t v);
void sms_linea(struct sms *s, int y);                              /* dibuja una linea (pruebas) */
uint32_t sms_rom_dir(const struct sms *s, uint16_t a);             /* SOMA_778: el sitio en la ROM de la direccion a (0xFFFFFFFF si no es ROM) */
uint32_t sms_color(const struct sms *s, int i);                    /* SOMA_778: el color i de la CRAM (0-31), RGB */
#endif
