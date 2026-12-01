#ifndef SOMA_WIKI_MD_H
#define SOMA_WIKI_MD_H
/* SOMA_438_WIKIPEDIA: HTML de un articulo de Wikipedia (ZIM) -> Markdown (ver wiki_md.c). Funcion pura (se prueba en el anfitrion). */
#include <stdint.h>
#define WMD_IMG_RUTA 200
/* devuelve los bytes escritos; img[0..*nimg) = el src de cada imagen (en el texto: ![pie](zimg:N)); titulo = el de <title> */
uint32_t wmd_convierte(const char *html, uint32_t n, char *out, uint32_t cap, char (*img)[WMD_IMG_RUTA], int *nimg, int maxi, char *titulo, uint32_t tcap);
/* lo que ofrece Kiwix para la Wikipedia en espanol: la ultima version de cada variante (0 mini, 1 sin imagenes, 2 con imagenes) */
struct wmd_var { char nombre[64], fecha[8], tam[16]; int variante; };
int wmd_kiwix(const char *html, uint32_t n, struct wmd_var *v, int max);     /* v[0..2] por variante; devuelve cuantas hay */
#endif
