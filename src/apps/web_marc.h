/* SOMA_821_MARCADORES: los marcadores del navegador. Puro (sin archivos ni pantalla): browser.c los guarda, los dibuja en la barra
 * de marcadores y en su pagina, y los sugiere en la barra de direcciones. Se prueba en el anfitrion (tests/test_web_marc_821.c). */
#ifndef SOMA_WEB_MARC_H
#define SOMA_WEB_MARC_H
#include <stdint.h>
#include "web_hist.h"

#define WM_MAX 200
struct wm_ent { char url[WH_URL]; char tit[WH_TIT]; };
struct wm { struct wm_ent e[WM_MAX]; int n; uint32_t gen; };      /* en el orden de la barra: el primero, a la izquierda */

int  wm_busca(const struct wm *m, const char *url);               /* indice o -1 */
int  wm_pon(struct wm *m, const char *url, const char *tit);      /* al final; 1 = nuevo, 0 = ya estaba o no se puede */
int  wm_quita(struct wm *m, const char *url);
int  wm_quita_i(struct wm *m, int i);
int  wm_mueve(struct wm *m, int de, int a);                       /* reordenar (arrastrar en la barra) */
int  wm_renombra(struct wm *m, int i, const char *tit);
uint32_t wm_guarda(const struct wm *m, char *o, uint32_t cap);    /* "url<TAB>titulo" por linea */
void wm_carga(struct wm *m, const char *s, uint32_t n);
int  wm_sugiere(const struct wm *m, const char *q, int *idx, int max);   /* como wh_sugiere */
/* la pagina de los marcadores: cada uno con su enlace para quitarlo (base?quitar=N) */
uint32_t wm_pagina(const struct wm *m, int claro, const char *base, char *o, uint32_t cap);
/* la etiqueta corta de la barra: el titulo (o el sitio) en como mucho max caracteres, con ... si se corta */
void wm_etiqueta(const struct wm_ent *e, char *o, uint32_t cap, int max);
#endif
