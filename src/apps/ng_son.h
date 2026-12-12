/* SOMA_692_NEOGEO: el YM2610 (OPNB) de la Neo Geo, visto desde el Z80: dos pares de puertos (direccion y dato de cada mitad), el
 * estado y los dos temporizadores que mueven los programas de sonido (su IRQ va a la linea INT del Z80). Se cuenta en ciclos del
 * Z80: una muestra del chip (8 MHz / 144) son 72 ciclos del Z80 a 4 MHz.
 * SOMA_693_NEOGEO_SONIDO: y el sonido: los 4 canales FM (los del YM2612 de md_son.c, muestra a muestra), el SSG (3 tonos, ruido
 * y envolvente, como un AY-3-8910 a 2 MHz), los 6 canales ADPCM-A (12 bits a 18,5 kHz desde la ROM V) y el canal ADPCM-B
 * (delta-T a la velocidad que se le pida), mezclados a 55 555 Hz y pasados a la frecuencia de salida.
 * Solo enteros; sin memoria dinamica. La ROM V no vive aqui (no va en las partidas guardadas): se pasa en cada llamada. */
#ifndef SOMA_NG_SON_H
#define SOMA_NG_SON_H
#include <stdint.h>
#include "md_son.h"

struct ng_rom_v { const uint8_t *a, *b; uint32_t a_tam, b_tam; };   /* ADPCM-A y ADPCM-B (la misma si no hay V2) */

struct ng_adpcma { uint32_t pos, fin; int on, nib, acc, paso, nivel, izq, dcha; };
struct ng_son {
    uint8_t dir[2];                       /* la direccion elegida en cada mitad */
    uint8_t reg[2][256];
    int ta, tb, tctrl;                    /* temporizadores: valores y el registro $27 */
    int ta_cont, tb_cont;                 /* en ciclos del Z80 hasta el siguiente desbordamiento */
    int estado;                           /* bit 0: A desbordado; bit 1: B */
    int resto;                            /* ciclos del Z80 que faltan para la siguiente muestra */
    uint32_t muestras;                    /* muestras del chip desde el principio */
    /* SOMA_693_NEOGEO_SONIDO */
    struct md_son fm;
    int ssg_cont[3], ssg_sal[3], ssg_rcont, ssg_lfsr, ssg_ecnt, ssg_epaso, ssg_efijo, ssg_ehold, ssg_ealt;
    struct ng_adpcma a[6];
    int a_tl, a_tic, a_l, a_r;
    uint32_t b_pos, b_fin, b_frac; int b_on, b_nib, b_acc, b_paso, b_bucle;
    int fin_flags;                        /* ADPCM terminados: bits 0-5 los A, bit 7 el B */
    int frec_salida; uint32_t paso_rs, pos_rs; int16_t prev_l, prev_r, cur_l, cur_r;
    int32_t hp_xl, hp_yl, hp_xr, hp_yr;     /* sin la componente continua (el SSG y el ADPCM no la quitan) */
    int16_t buf[4096]; int n;
};
void ng_son_reinicia(struct ng_son *s);
void ng_son_esc(struct ng_son *s, int puerto, uint8_t v);       /* puerto 0..3 = $04..$07 del Z80 */
uint8_t ng_son_lee(struct ng_son *s, int puerto);
void ng_son_avanza(struct ng_son *s, int ciclos_z80, const struct ng_rom_v *v);
int  ng_son_irq(const struct ng_son *s);
void ng_son_sanea(struct ng_son *s);
void ng_son_pon_salida(struct ng_son *s, int frec);             /* 0 = sin sonido (solo temporizadores) */
int  ng_son_saca(struct ng_son *s, int16_t *out, int max_pares);
#endif
