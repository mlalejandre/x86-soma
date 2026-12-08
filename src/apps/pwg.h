#ifndef SOMA_PWG_H
#define SOMA_PWG_H
/* SOMA_600_IMPRESION: PWG Raster (PWG 5102.4), el formato que toda impresora IPP Everywhere acepta. "RaS2", y por pagina una cabecera
 * de 1796 bytes y las lineas comprimidas (repeticion de lineas y de pixeles, como PackBits). Pura: se prueba en el anfitrion. */
#include <stdint.h>

enum { PWG_SRGB8 = 19, PWG_SGRAY8 = 18 };      /* cupsColorSpace */
struct pwg {
    uint8_t *b; uint32_t n, cap; int err;      /* el archivo que se va escribiendo (crece con pwg_crece) */
    void *(*crece)(void *viejo, uint32_t n_viejo, uint32_t n_nuevo);   /* realloc; 0 = bufer fijo */
};
void pwg_empieza(struct pwg *w, uint8_t *buf, uint32_t cap, void *(*crece)(void *, uint32_t, uint32_t));
/* una pagina: pixeles ARGB (0xAARRGGBB, alfa ignorado) de ancho x alto a 'ppp' puntos por pulgada; espacio PWG_SRGB8 o PWG_SGRAY8;
 * total = paginas del trabajo (0 si no se sabe). 0 bien, -1 sin sitio */
int pwg_pagina(struct pwg *w, const uint32_t *px, uint32_t ancho, uint32_t alto, uint32_t ppp, int espacio, uint32_t total,
               const char *papel);
/* lo mismo, de una banda de lineas cada vez (para no tener la pagina entera en memoria) */
int pwg_pagina_empieza(struct pwg *w, uint32_t ancho, uint32_t alto, uint32_t ppp, int espacio, uint32_t total, const char *papel);
int pwg_lineas(struct pwg *w, const uint32_t *px, uint32_t ancho, uint32_t nlineas, int espacio);

#endif
