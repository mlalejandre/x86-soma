/* SOMA_824_CLAVES: las contrasenas guardadas del navegador. Puro (sin archivos ni pantalla): browser.c las guarda en
 * /etc/secreto/navegador_claves.txt (cifrado con el llavero si hay contrasena de sesion; los agentes no lo leen nunca), las ofrece
 * y rellena. Se prueba en el anfitrion (tests/test_web_claves_824.c). */
#ifndef SOMA_WEB_CLAVES_H
#define SOMA_WEB_CLAVES_H
#include <stdint.h>

#define WC_MAX 100
#define WC_LEN 128
struct wc_ent { char origen[WC_LEN], usuario[WC_LEN], clave[WC_LEN]; uint8_t nunca; };   /* nunca: "no guardar en este sitio" */
struct wc { struct wc_ent e[WC_MAX]; int n; uint32_t gen; };

int  wc_busca(const struct wc *c, const char *origen, const char *usuario);   /* esa cuenta en ese sitio, o -1 */
int  wc_primera(const struct wc *c, const char *origen);                      /* la primera cuenta (no "nunca") del sitio, o -1 */
int  wc_nunca(const struct wc *c, const char *origen);                        /* 1 si se dijo "nunca" en ese sitio */
/* que hacer con una contrasena enviada: 0 nada (ya esta igual, o "nunca"), 1 ofrecer guardarla, 2 ofrecer actualizarla */
int  wc_que_ofrecer(const struct wc *c, const char *origen, const char *usuario, const char *clave);
int  wc_guarda_cuenta(struct wc *c, const char *origen, const char *usuario, const char *clave);   /* nueva o actualizada; 1 = bien */
int  wc_pon_nunca(struct wc *c, const char *origen);
int  wc_quita_i(struct wc *c, int i);
uint32_t wc_texto(const struct wc *c, char *o, uint32_t cap);                 /* archivo: origen TAB usuario TAB clave TAB nunca */
void wc_carga(struct wc *c, const char *s, uint32_t n);
/* la pagina: sitios y usuarios, sin las contrasenas, cada uno con "Quitar" (base?quitar=N) */
uint32_t wc_pagina(const struct wc *c, int claro, int cifrado, const char *base, char *o, uint32_t cap);
#endif
