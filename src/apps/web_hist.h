/* SOMA_820_HISTORIAL: el historial del navegador (las paginas visitadas, de todas las pestanas y entre reinicios), las sugerencias
 * de la barra de direcciones y la pagina del historial. Puro: sin archivos ni pantalla (browser.c lo guarda y lo dibuja), para
 * probarlo en el anfitrion (tests/test_web_hist_820.c). */
#ifndef SOMA_WEB_HIST_H
#define SOMA_WEB_HIST_H
#include <stdint.h>

#define WH_MAX     300                 /* entradas: la mas antigua sale al llegar la 301 */
#define WH_URL     600                 /* una direccion mas larga no se apunta (estaria cortada) */
#define WH_TIT     96
#define WH_SUG     6                   /* sugerencias de la barra */

struct wh_ent { char url[WH_URL]; char tit[WH_TIT]; int64_t t; uint32_t n; };   /* t: segundos UTC desde 1970 (0 = sin hora) */
struct wh { struct wh_ent e[WH_MAX]; int n; uint32_t gen; };                    /* e[0], la ultima visitada */

int  wh_apuntable(const char *url);                                   /* 0: vacia, about:, data:, javascript:, las paginas de SOMA */
int  wh_add(struct wh *h, const char *url, const char *tit, int64_t t);   /* 1 = cambio algo */
int  wh_titulo(struct wh *h, const char *url, const char *tit);       /* el titulo llego despues */
void wh_borra(struct wh *h);
int  wh_quita(struct wh *h, const char *url);
/* texto: una linea por entrada, "t<TAB>n<TAB>url<TAB>titulo"; devuelve los bytes escritos (sin el 0 final) */
uint32_t wh_guarda(const struct wh *h, char *o, uint32_t cap);
void wh_carga(struct wh *h, const char *s, uint32_t n);
/* las entradas que casan con lo escrito, de mejor a peor: todas las palabras en la direccion o en el titulo; primero la que empieza
 * por lo escrito (sin http:// ni www.), luego las mas visitadas y recientes. Devuelve cuantas (como mucho max) */
int  wh_sugiere(const struct wh *h, const char *q, int *idx, int max);
int  wh_casa(const char *url, const char *tit, const char *q);        /* SOMA_821: si casa (puntos) o -1; sin visitas ni fecha */
/* lo que se completa en la barra al escribir el principio de una direccion visitada ("wik" -> "wikipedia.org/"); 0 = nada */
int  wh_completa(const struct wh *h, const char *q, char *o, uint32_t cap);
/* la pagina del historial: por dias (Hoy, Ayer, 14 de diciembre de 2026), con la hora y un enlace para borrarlo.
 * ahora: segundos UTC; desfase(t): minutos que suma la zona horaria en ese instante */
uint32_t wh_pagina(const struct wh *h, int64_t ahora, int (*desfase)(int64_t min_utc), int claro, char *o, uint32_t cap);
#endif
