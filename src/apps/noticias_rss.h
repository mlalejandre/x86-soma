#ifndef SOMA_NOTICIAS_RSS_H
#define SOMA_NOTICIAS_RSS_H
/* SOMA_337_NOTICIAS: lector de canales RSS 2.0 y Atom, y lo que necesita la aplicacion de Noticias sin tocar el nucleo (se prueba
 * en el anfitrion: tests/test_noticias_337.c). En SOMA corre en el servicio aislado leesvc (ring 3): el XML que llega de Internet
 * no se lee en el nucleo.
 *   - <item> (RSS) y <entry> (Atom): titulo, enlace, fecha (RFC 822 y ISO 8601, con su zona), resumen sin HTML y la fuente
 *     (<source> de Google Noticias, <dc:creator>, o el sufijo " - Medio" del titulo de Google Noticias);
 *   - CDATA, entidades (&amp; &#233; &#xE9; &aacute; ...), espacios juntados; todo cortado a su tamano, nunca fuera del bufer;
 *   - categorias con sus canales (Google Noticias en espanol, y lo local por busqueda) y la configuracion (/etc/noticias.conf). */
#include <stdint.h>

#define NT_TIT  200
/* SOMA_432_NOTICIAS_ENLACE: 768 (era 320). Los enlaces de Google Noticias (news.google.com/rss/articles/CBMi...) pasan a menudo de
 * 320 caracteres; cortados, Google no sabe a que noticia van. Los canales propios de la configuracion siguen en NT_FURL. */
#define NT_URL  768
#define NT_FURL 320
#define NT_FTE  64
#define NT_DESC 360
struct nt_item {
    char tit[NT_TIT], url[NT_URL], fuente[NT_FTE], desc[NT_DESC];
    char img[NT_URL];                            /* SOMA_367: imagen del titular si el canal la trae (media:content, enclosure, <img>) */
    int64_t t;                                   /* minutos desde 1970 (UTC); 0 = sin fecha */
};

/* Lee los elementos del canal. fuente_def: nombre del medio si el canal no lo dice (puede ser 0). Devuelve cuantos (<= max). */
int  nt_rss(const char *xml, uint32_t n, struct nt_item *it, int max, const char *fuente_def);
/* Fechas: "Tue, 25 Nov 2026 18:30:00 GMT", "... +0100", "2026-11-25T18:30:00Z", "...+01:00". Minutos UTC; 0 si no se entiende. */
int64_t nt_fecha(const char *s);
/* Asegura que cada cadena esta terminada (lo que llega del servicio aislado) */
void nt_sanea(struct nt_item *it, int n);
/* Quita repetidos (mismo titulo sin mayusculas ni signos, o mismo enlace) y ordena de mas nuevo a mas viejo. Devuelve cuantos quedan. */
int  nt_limpia(struct nt_item *it, int n);
/* "hace 5 min", "hace 3 h", "ayer", "hace 4 dias", "12/11" */
void nt_hace(int64_t ahora_min, int64_t t, char *o, uint32_t cap);

/* ---- categorias y configuracion ---- */
enum { NTC_PORTADA, NTC_ESPANA, NTC_LOCAL, NTC_MUNDO, NTC_ECONOMIA, NTC_TECNO, NTC_CIENCIA, NTC_SALUD, NTC_DEPORTES, NTC_CULTURA, NTC_N };
const char *nt_cat_nombre(int c);                /* "Portada", "Espana", "Local"... */
const char *nt_cat_id(int c);                    /* "portada", "espana", "local"... */
int  nt_cat_busca(const char *s);                /* por id o nombre, sin mayusculas ni tildes; -1 */
/* URL del canal de la categoria (Google Noticias, espanol de Espana). Local: busqueda del lugar. 0 si no hay (Local sin lugar). */
uint32_t nt_cat_url(int c, const char *lugar, char *o, uint32_t cap);

#define NT_EXTRA 8
struct nt_conf {
    uint32_t cats;                               /* bit c = categoria c activada */
    char lugar[64];                              /* para Local: ciudad, provincia o region */
    int nextra; char extra[NT_EXTRA][NT_FURL];   /* canales RSS anadidos por la persona (salen en Portada) */
};
void nt_conf_defecto(struct nt_conf *c);
/* SOMA_367_NOTICIAS_ORBE: 1 si la peticion pide noticias de una categoria (cat) o de un lugar (lugar, con cat = NTC_LOCAL): "noticias locales",
 * "que ha pasado hoy en Espana", "noticias tecnologicas", "noticias de Villafranca del Bierzo". 0 si no habla de noticias o pide otra cosa
 * (investigar, un tema concreto "sobre la vivienda", escribir un informe...): eso sigue por la busqueda en Internet. */
int  nt_intencion(const char *peticion, int *cat, char *lugar, uint32_t lcap);
void nt_conf_lee(struct nt_conf *c, const char *txt);
uint32_t nt_conf_escribe(const struct nt_conf *c, char *o, uint32_t cap);

/* ---- SOMA_432_NOTICIAS_ENLACE: la direccion de la noticia en el medio, no la de Google Noticias ----
 * Los canales de Google Noticias enlazan a news.google.com/rss/articles/<id>. Abierto en el Navegador, Google pide aceptar cookies
 * o iniciar sesion y no deja pasar. La direccion real se saca asi:
 *   - ids antiguos: van dentro del id (base64) y nt_rss ya pone la direccion del medio al leer el canal;
 *   - ids nuevos ("AU_yqL..."): la pagina del articulo trae una firma (data-n-a-sg) y una hora (data-n-a-ts); con ellas Google
 *     devuelve la direccion por su servicio batchexecute ("garturlreq" -> "garturlres"). Lo que responde Google se lee en leesvc. */
#define NT_GN_ID  700                            /* id de Google Noticias, con su NUL */
#define NT_GN_SG  512                            /* firma, con su NUL */
#define NT_GN_TS  24                             /* hora (numero), con su NUL */
int  nt_gn_id(const char *url, char *id, uint32_t cap);              /* 1 si es un enlace de Google Noticias (id: solo A-Z a-z 0-9 - _) */
int  nt_gn_directo(const char *id, char *o, uint32_t cap);           /* 1 si el id lleva dentro la direccion (ids antiguos) */
uint32_t nt_gn_pagina(const char *id, char *o, uint32_t cap);        /* https://news.google.com/rss/articles/<id>?hl=es&gl=ES&ceid=ES:es */
int  nt_gn_firma(const char *html, uint32_t n, char *sg, uint32_t sgcap, char *ts, uint32_t tscap);   /* 1 si estan las dos */
uint32_t nt_gn_peticion(const char *id, const char *ts, const char *sg, char *o, uint32_t cap);      /* cuerpo f.req=...; 0 si no vale */
int  nt_gn_respuesta(const char *txt, uint32_t n, char *o, uint32_t cap);   /* 1 si trae la direccion (http/https, fuera de Google) */
int  nt_url_medio(const char *u);                                     /* 1 si se puede abrir: http/https, sin espacios ni control */

/* ---- SOMA_433_NOTICIAS_IA: buscar con IA las noticias de lo que se pida ("las ultimas noticias sobre Apple") ----
 * El modelo convierte la peticion en un plan (tema, cuantos dias atras y varias busquedas en espanol y en ingles); cada busqueda
 * va a Google Noticias y lo que llega se junta, sin repetidos y de lo mas nuevo a lo mas viejo. Sin modelo, el plan sale de la
 * propia frase (nt_busca_heur). */
#define NT_PLAN_MAX 8
#define NT_PLAN_Q   100
#define NT_PLAN_TEMA 120
struct nt_plan {
    char tema[NT_PLAN_TEMA]; int dias;           /* dias: de 1 a 90 */
    int n; char q[NT_PLAN_MAX][NT_PLAN_Q]; uint8_t en[NT_PLAN_MAX];   /* en = 1: edicion en ingles de Google Noticias */
};
/* Lee la respuesta del modelo: lineas "TEMA: ...", "DIAS: 7", "ES: ...", "EN: ..." (con guiones, asteriscos o minusculas). Busquedas
 * saneadas (sin comillas ni signos raros) y sin repetir. Devuelve cuantas busquedas (0 = no sirve). */
int  nt_busca_plan(const char *txt, struct nt_plan *p);
/* Plan sin modelo: el tema es lo que va detras de "sobre", "noticias de"... (o la frase sin las palabras de pedir) y los dias salen
 * de "hoy", "esta semana", "este mes"... (7 si no lo dice). Una busqueda en espanol y otra en ingles con el tema. */
void nt_busca_heur(const char *peticion, struct nt_plan *p);
/* Pone el tema como primera busqueda si no estaba (y cabe). */
void nt_busca_completa(struct nt_plan *p);
/* https://news.google.com/rss/search?q=<q>+when%3A<dias>d&hl=es&gl=ES&ceid=ES:es (o la edicion de EE. UU. en ingles). 0 si no cabe. */
uint32_t nt_busca_url(const char *q, int en, int dias, char *o, uint32_t cap);

/* ---- SOMA_493_NOTICIAS_DDG: DuckDuckGo primero; Google Noticias queda para completar (daba muchos fallos) ----
 * https://lite.duckduckgo.com/lite/?kl=es-es&q=<q>+noticias&df=d|w|m|y (el periodo, segun los dias). 0 si no cabe. */
uint32_t nt_ddg_url(const char *q, int en, int dias, char *o, uint32_t cap);
/* Convierte los resultados ya leidos en el servicio aislado (bw_ddg_aislado: "- Titulo: resumen (url)" por linea) en titulares:
 * sin fecha (t = 0), con el medio sacado de la direccion. Devuelve cuantos (<= max). */
int  nt_ddg_items(const char *txt, struct nt_item *it, int max);
/* Canales RSS de medios (El Pais, 20minutos, Europa Press, BBC Mundo, Xataka, Marca) para la categoria c: el i-esimo o 0. */
const char *nt_cat_alt(int c, int i);
#endif
