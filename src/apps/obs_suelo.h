/* SOMA_1080_OBS_ARREGLOS: fuera de su canal, la segunda antena de la tarjeta (Intel 8265) no mide: da siempre el mismo numero debil
 * (-79 en 5 GHz, -83 en 2,4), su suelo de ruido. Como el nucleo se queda con la antena que mas oye, las senales mas flojas que ese
 * suelo quedaban clavadas en el. Se da por suelo un valor de B que se repite exacto muchas balizas seguidas, siendo debil, mientras
 * la antena A si cambia; desde entonces ese valor de B no cuenta en ese canal. Si B vuelve a dar otra cosa, esa si cuenta. */
#ifndef OBS_SUELO_H
#define OBS_SUELO_H
#include <stdint.h>
#define OBS_SUELO_SEGUIDAS 12                  /* balizas seguidas con B identica */
#define OBS_SUELO_DB       (-75)               /* de aqui para arriba no es ruido */
#define OBS_SUELO_CAMBIO   4                   /* lo que tiene que haber cambiado A entre tanto */
struct obs_suelo { struct { int8_t b, amin, amax, suelo; uint8_t n; } c[256]; };
/* 1 = esa medida de B es el suelo y no cuenta. canal 1..255; a y b en dBm, -128 = no hay. Todo a cero = sin saber nada */
static inline int obs_suelo_mira(struct obs_suelo *s, uint8_t canal, int a, int b)
{
    if (b <= -128) return 0;
    if (s->c[canal].n == 0 || s->c[canal].b != b) { s->c[canal].b = (int8_t)b; s->c[canal].n = 1; s->c[canal].amin = s->c[canal].amax = (int8_t)a; }
    else {
        if (s->c[canal].n < 255) s->c[canal].n++;
        if (a < s->c[canal].amin) s->c[canal].amin = (int8_t)a;
        if (a > s->c[canal].amax) s->c[canal].amax = (int8_t)a;
    }
    if (b <= OBS_SUELO_DB && s->c[canal].n >= OBS_SUELO_SEGUIDAS && s->c[canal].amax - s->c[canal].amin >= OBS_SUELO_CAMBIO) s->c[canal].suelo = (int8_t)b;
    return s->c[canal].suelo && b == s->c[canal].suelo && a > -128;
}
#endif
