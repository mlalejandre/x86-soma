/* SOMA_1401_NEOGEO_INSPECTOR: lo que un juego de Neo Geo gasta de la maquina, medido al jugar: sprites por linea y en pantalla, tiempo del
 * 68000, paletas y perro guardian. Lo cuenta ng.c (solo si se le pide: sin medir no cuesta nada), viaja por la region compartida del
 * proceso de las consolas y ng_informe (emu_medida.c) lo escribe. Es la base del inspector de la suite para crear juegos. Puro. */
#ifndef SOMA_NG_MEDIDA_H
#define SOMA_NG_MEDIDA_H
#include <stdint.h>

#define NGM_LINEAS   224
#define NGM_TOPE     96                    /* sprites que el LSPC saca por linea */
#define NGM_CUADRO   202752u               /* ciclos del 68000 en un cuadro: 264 lineas de 768 */
#define NGM_PERRO    8                     /* cuadros que aguanta el perro guardian sin que se le toque (unos 135 ms) */
struct ng_medida {
    uint32_t cuadros;                      /* medidos enteros (de una VBL a la siguiente) */
    uint32_t cuadros_mal;                  /* con alguna linea de mas de 96 sprites */
    uint32_t cuadros_llenos;               /* en los que al 68000 no le sobro ni un 1 % */
    uint32_t peor_n, peor_linea, peor_cuadro;   /* la linea con mas sprites */
    uint32_t sprites_max;                  /* sprites con algo en la pantalla, en el cuadro que mas */
    uint32_t paletas_max;                  /* paletas distintas que usan los sprites y la capa fija, en el cuadro que mas */
    uint32_t cpu_ult, cpu_max;             /* ciclos con trabajo: el ultimo cuadro y el que mas */
    uint64_t cpu_suma;
    uint32_t perro_max;                    /* cuadros seguidos sin tocar $300001, como mucho */
    uint16_t lineas[NGM_LINEAS];           /* lo mas que pidio cada linea (pasa de 96 si se piden mas) */
};
/* el informe, en castellano (UTF-8); vale con cualquier contenido de m. Devuelve los bytes escritos */
uint32_t ng_informe(const struct ng_medida *m, char *o, uint32_t cap);
#endif
