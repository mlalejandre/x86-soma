/* SOMA_353_CACHE_HTTP: cache de subrecursos (CSS, JavaScript, fuentes, imagenes) en memoria del proceso del navegador.
 * Guarda respuestas que web_net.c marca como guardables (wn_resp.cache_s > 0) y las sirve mientras siguen frescas.
 * La clave es la URL pedida y si se pidio como binario. Nada va al disco. */
#ifndef SOMA_WEB_HCACHE_H
#define SOMA_WEB_HCACHE_H
#include <stdint.h>
#include "web_net.h"

int  whc_get(const char *url, int bin, uint32_t max_body, struct wn_resp *rs);   /* 1 = servida de la cache (rs->body es nuevo) */
void whc_put(const char *url, int bin, const struct wn_resp *rs);                 /* guarda una copia si rs->cache_s > 0 */
/* SOMA_1105_CACHE. quien: huella de lo que cambia de una peticion a otra (Origin, Accept...); solo cuenta si la respuesta dice que depende de ello.
 * 0: no esta; 1: rs es una copia y vale; 2: rs es una copia caducada que se puede usar mientras se pregunta (v: con que); 3: caducada: preguntar con v */
int  whc_busca(const char *url, int bin, uint32_t quien, uint32_t max_body, struct wn_resp *rs, struct wn_fresca *v);
void whc_pon(const char *url, int bin, uint32_t quien, const struct wn_resp *rs, const struct wn_fresca *v);
int  whc_renueva(const char *url, int bin, uint32_t quien, uint32_t max_body, const struct wn_fresca *v, struct wn_resp *rs);
int  whc_como_sea(const char *url, int bin, uint32_t quien, uint32_t max_body, struct wn_resp *rs, struct wn_fresca *v);      /* SOMA_1111: la que haya, fresca o no */
void whc_set_budget(uint32_t bytes);                                             /* tope de bytes (0 = el de siempre segun la memoria) */
void whc_clear(void);
uint32_t whc_bytes(void);                                                        /* bytes ocupados ahora */
uint32_t whc_count(void);                                                        /* entradas guardadas */

#endif
