/* horizonte_orbe.h: SOMA_469_HZ_ORBE: geometria pura del orbe minimo (sin estado, sin dibujo, sin coma flotante).
 *
 * El orbe minimo es un disco negro con un aro claro, un halo suave y tres orbitas elipticas finas con un satelite. Cada orbita
 * es de un "actor": cian la persona, violeta SOMA, gris el equipo. Aqui solo esta la geometria: tamanos segun la pantalla,
 * puntos de cada elipse (en 1/16 px, para fb_line_aa) y si un punto queda delante o detras del disco. La prueba del anfitrion
 * (tests/test_hz_orbe_469.c) comprueba que todo cae dentro de la caja del orbe a cualquier resolucion.
 * Angulos en 1/1024 de vuelta, como her_sn/her_cs del escritorio. */
#ifndef HORIZONTE_ORBE_H
#define HORIZONTE_ORBE_H
#include <stdint.h>

static const int16_t hz_sin_q[257] = {
    0, 6, 13, 19, 25, 31, 38, 44, 50, 57, 63, 69, 75, 82, 88, 94,
    100, 107, 113, 119, 125, 132, 138, 144, 150, 156, 163, 169, 175, 181, 187, 194,
    200, 206, 212, 218, 224, 230, 237, 243, 249, 255, 261, 267, 273, 279, 285, 291,
    297, 303, 309, 315, 321, 327, 333, 339, 345, 351, 357, 363, 369, 374, 380, 386,
    392, 398, 403, 409, 415, 421, 426, 432, 438, 443, 449, 455, 460, 466, 472, 477,
    483, 488, 494, 499, 505, 510, 516, 521, 526, 532, 537, 543, 548, 553, 558, 564,
    569, 574, 579, 584, 590, 595, 600, 605, 610, 615, 620, 625, 630, 635, 640, 645,
    650, 654, 659, 664, 669, 674, 678, 683, 688, 692, 697, 702, 706, 711, 715, 720,
    724, 729, 733, 737, 742, 746, 750, 755, 759, 763, 767, 771, 775, 779, 784, 788,
    792, 796, 799, 803, 807, 811, 815, 819, 822, 826, 830, 834, 837, 841, 844, 848,
    851, 855, 858, 862, 865, 868, 872, 875, 878, 882, 885, 888, 891, 894, 897, 900,
    903, 906, 909, 912, 915, 917, 920, 923, 926, 928, 931, 934, 936, 939, 941, 944,
    946, 948, 951, 953, 955, 958, 960, 962, 964, 966, 968, 970, 972, 974, 976, 978,
    980, 982, 983, 985, 987, 989, 990, 992, 993, 995, 996, 998, 999, 1000, 1002, 1003,
    1004, 1006, 1007, 1008, 1009, 1010, 1011, 1012, 1013, 1014, 1015, 1016, 1016, 1017, 1018, 1018,
    1019, 1020, 1020, 1021, 1021, 1022, 1022, 1022, 1023, 1023, 1023, 1024, 1024, 1024, 1024, 1024,
    1024,
};

static inline int32_t hz_sin(uint32_t a)                     /* a en 1/1024 de vuelta -> -1024..1024 */
{
    a &= 1023u;
    if (a < 256u) return hz_sin_q[a];
    if (a < 512u) return hz_sin_q[512u - a];
    if (a < 768u) return -hz_sin_q[a - 512u];
    return -hz_sin_q[1024u - a];
}
static inline int32_t hz_cos(uint32_t a) { return hz_sin(a + 256u); }

#define HZ_ORB_N      3          /* orbitas: 0 cian (la persona), 1 violeta (SOMA), 2 gris (el equipo) */
#define HZ_ORB_SEG    40         /* tramos por elipse */

struct hz_orbe_g {
    int32_t rc;                  /* radio del disco negro (px) */
    int32_t a[HZ_ORB_N], b[HZ_ORB_N];   /* semiejes de cada orbita (px) */
    int32_t halo;                /* radio del halo (px) */
    int32_t ext;                 /* semilado de la caja que contiene todo (px) */
};

/* Tamanos segun el alto de la pantalla: el disco ocupa ~3 % del alto (30 px a 1080), las orbitas ~4 veces el disco. */
static inline void hz_orbe_geom(uint32_t alto, struct hz_orbe_g *g)
{
    int32_t rc = (int32_t)(alto * 30u / 1080u);
    if (rc < 18) rc = 18;
    if (rc > 44) rc = 44;
    g->rc = rc;
    g->a[0] = rc * 42 / 10; g->b[0] = rc * 10 / 10;          /* cian: ancha; roza el disco (pasa por delante y por detras) */
    g->a[1] = rc * 40 / 10; g->b[1] = rc * 8 / 10;           /* violeta: la mas estrecha; cruza el disco */
    g->a[2] = rc * 36 / 10; g->b[2] = rc * 12 / 10;          /* gris: la mas redonda */
    g->halo = rc * 33 / 10;
    int32_t e = g->halo;
    for (int i = 0; i < HZ_ORB_N; ++i) if (g->a[i] > e) e = g->a[i];
    g->ext = e + 8;                                          /* margen: grosor de linea, satelite y suavizado */
}

/* Punto de la elipse i en el parametro t (1/1024 de vuelta), girada `incl`, en 1/16 px respecto al centro.
 * *delante = 1 si el punto queda por delante del disco (la mitad inferior de la orbita, vista algo desde arriba). */
static inline void hz_orbe_punto(int32_t a, int32_t b, uint32_t incl, uint32_t t, int32_t *x16, int32_t *y16, int *delante)
{
    int32_t ex = a * hz_cos(t);                               /* px * 1024 */
    int32_t ey = b * hz_sin(t);
    int32_t ci = hz_cos(incl), si = hz_sin(incl);
    int64_t rx = ((int64_t)ex * ci - (int64_t)ey * si) / 1024;   /* px * 1024 */
    int64_t ry = ((int64_t)ex * si + (int64_t)ey * ci) / 1024;
    *x16 = (int32_t)(rx / 64);                                /* 1024 -> 16 */
    *y16 = (int32_t)(ry / 64);
    if (delante) *delante = hz_sin(t) >= 0;
}

/* Inclinacion de cada orbita: base mas una precesion lenta. `ms` es el tiempo, `rapida` acelera la de SOMA (pensando). */
static inline uint32_t hz_orbe_incl(int i, uint64_t ms, int rapida)
{
    static const int32_t base[HZ_ORB_N] = { -80, 190, 24 };
    static const uint32_t vuelta_ms[HZ_ORB_N] = { 150000u, 120000u, 200000u };   /* una vuelta de precesion */
    uint32_t v = vuelta_ms[i];
    if (rapida && i == 1) v = 14000u;
    uint32_t fase = (uint32_t)((ms % v) * 1024u / v);
    if (i == 1) fase = 1024u - fase;                          /* la de SOMA gira al reves que las otras */
    return (uint32_t)(base[i] + (int32_t)fase) & 1023u;
}
#endif
