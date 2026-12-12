/* SOMA_710_GBA: el sonido de la Game Boy (los cuatro canales: dos cuadrados, el 1 con barrido, el de onda y el de ruido, con la
 * longitud, la envolvente y la secuencia de 512 Hz), sacado de gb.c (SOMA_707_GAMEBOY) para que lo compartan la Game Boy y la
 * Game Boy Advance, que lleva el mismo dentro. Los registros se nombran como en la Game Boy (NR10 = 0x10 ... NR52 = 0x26, la onda
 * en 0x30-0x3F). En la Advance la onda tiene dos bancos (NR30: bit 5, los dos seguidos; bit 6, el que suena) y la CPU ve el otro.
 * Puro: sin memoria dinamica. */
#ifndef SOMA_DMG_SON_H
#define SOMA_DMG_SON_H
#include <stdint.h>

struct dmg_canal {
    uint8_t on, dac, vol, env_vol, env_per, env_cnt, env_sube, duty, paso, largo_on;
    uint16_t largo, freq;
    int32_t cnt;
    uint8_t bar_per, bar_cnt, bar_on, bar_neg, bar_desp, bar_usado; uint16_t bar_sombra;   /* el 1: el barrido */
    uint16_t lfsr;                                                                           /* el 4 */
};
struct dmg_son {
    uint8_t r[0x30];                    /* NR10 (0x10) a NR52 (0x26), en r[reg - 0x10] */
    uint8_t onda[2][16];
    struct dmg_canal ch[4];
    uint8_t secuencia, gba;
};

void dmg_son_reinicia(struct dmg_son *s, int gba);   /* como lo deja la ROM de arranque de la Game Boy */
void dmg_son_esc(struct dmg_son *s, uint8_t reg, uint8_t v);
uint8_t dmg_son_lee(const struct dmg_son *s, uint8_t reg);
void dmg_son_avanza(struct dmg_son *s, int t);       /* t ciclos de 4,19 MHz */
void dmg_son_secuencia(struct dmg_son *s);           /* un paso de los de 512 Hz */
void dmg_son_mezcla(const struct dmg_son *s, int *l, int *r);   /* la salida: -15..15 por canal, por NR51 y por NR50 (1-8) */
void dmg_son_sanea(struct dmg_son *s);               /* tras cargar una partida ajena */
#endif
