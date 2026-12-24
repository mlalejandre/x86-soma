#ifndef SOMA_OBS_RADAR_H
#define SOMA_OBS_RADAR_H
/* SOMA_1065_OBS_APP: el lienzo del radar: un disco con sus anillos de distancia, el barrido que gira y la zona de incertidumbre del
 * emisor elegido, calculado punto a punto en un bufer propio (con la distancia y el angulo de cada punto ya sabidos). Logica pura. */
#include <stdint.h>
struct obs_radar {
    int lado, r;                                /* pixeles del cuadrado y radio del disco */
    uint32_t *px, *fondo; uint16_t *dis, *ang;  /* dis: distancia al centro en 1/8 de pixel; ang: 0..4095, desde arriba, como las agujas */
    uint32_t max_mm;                            /* distancia del borde */
};
struct obs_banda { int hay; uint32_t lo_mm, hi_mm; int rumbo, abre; uint32_t rgb; };   /* rumbo -1: el anillo entero; abre: grados a cada lado */
int  obs_radar_tam(struct obs_radar *R, int lado);          /* 0 bien (reserva si cambia el tamano) */
void obs_radar_libera(struct obs_radar *R);
void obs_radar_alcance(struct obs_radar *R, uint32_t max_mm);
int  obs_radar_px(const struct obs_radar *R, uint32_t mm);  /* distancia al centro, en pixeles (escala logaritmica: lo de cerca se ve grande) */
void obs_radar_pinta(struct obs_radar *R, int barrido, const struct obs_banda *b);   /* barrido: 0..4095, o -1 sin el */
int  obs_radar_escala(uint32_t mm, uint32_t max_mm, int r0, int r);   /* SOMA_1070_OBS_ESFERA: la misma escala logaritmica, para un radio cualquiera */
int  obs_radar_anillos(uint32_t max_mm, uint32_t *mm, int max);   /* los anillos que se dibujan */
uint32_t obs_radar_ajusta(uint32_t lejos_mm);               /* el alcance redondo que abarca esa distancia */
#endif
