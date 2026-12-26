/* SOMA_1207_PC_SONIDO: el YM3812 (OPL2) de la AdLib y la Sound Blaster de SOMA PC. Puro y solo con enteros; una muestra por cada 72 ciclos de su
 * reloj de 3,58 MHz, que son justo 24 tics del 8253 (49716 por segundo). */
#ifndef SOMA_PC_OPL_H
#define SOMA_PC_OPL_H
#include <stdint.h>
struct opl_op {
    uint8_t am, vib, sost, ksr, mult, ksl, tl, ar, dr, sl, rr, onda;
    uint8_t est, tecla;                       /* est: 0 ataque, 1 caida, 2 sostenido, 3 fin */
    uint16_t env;                             /* atenuacion, 0 a 511 (0,1875 dB) */
    uint32_t fase;                            /* 10 bits de vuelta y 9 de fraccion */
    int16_t sal, ant;
};
struct opl {
    uint8_t reg[256], ind;
    struct opl_op o[18];                      /* en el orden del chip: el canal c usa el modulador (c / 3) * 6 + c % 3 y el portador, 3 mas alla */
    uint32_t n, env_n, env_v, azar; uint8_t env_par, trem, trem_n, vib_n;
    uint8_t suena;                            /* algo ha sonado desde el ultimo silencio */
};
void opl_reinicia(struct opl *p);
void opl_escribe(struct opl *p, uint8_t r, uint8_t v);
int32_t opl_muestra(struct opl *p);           /* la suma de los nueve canales: cada uno, +-4085 (la percusion, el doble) */
#endif
