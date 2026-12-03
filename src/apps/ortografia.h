/* SOMA_454_ORTOGRAFIA: corrector ortografico (formato Hunspell: el diccionario es_ES de LibreOffice, third_party/ortografia_es).
 * Nucleo puro (sin el sistema ni libc; se prueba en el anfitrion): lee el .aff (prefijos y sufijos con sus condiciones, sufijos
 * dobles, REP, MAP, TRY) y el .dic, dice si una palabra esta bien (quitando prefijos y sufijos, como Hunspell, y con las
 * mayusculas de principio de frase o todo en mayusculas) y propone correcciones. Memoria: hj_alloc / hj_free (hoja_core.h). */
#ifndef SOMA_ORTOGRAFIA_H
#define SOMA_ORTOGRAFIA_H
#include <stdint.h>

#define OR_MAXW  64                           /* letras de una palabra (las mas largas no se revisan) */
#define OR_SUGW  96                           /* bytes de una sugerencia */

struct or_dic;
struct or_dic *or_carga(const char *aff, uint32_t naff, const char *dic, uint32_t ndic);   /* 0 si no se puede */
void or_libera(struct or_dic *d);
uint32_t or_palabras(const struct or_dic *d);  /* raices del diccionario */
/* 1 = bien escrita; 0 = no esta. Una palabra con cifras, todo mayusculas de mas de una letra o mas larga de OR_MAXW: 1 (no se revisa) */
int  or_bien(struct or_dic *d, const char *w, uint32_t n);
/* hasta max correcciones (en UTF-8, terminadas en 0), las mejores primero, con las mayusculas de w. Devuelve cuantas */
int  or_sugiere(struct or_dic *d, const char *w, uint32_t n, char out[][OR_SUGW], int max);
/* las palabras del usuario (diccionario personal) y las que se omiten en esta sesion */
int  or_anade(struct or_dic *d, const char *w, uint32_t n);   /* 1 si la anadio */
int  or_quita(struct or_dic *d, const char *w, uint32_t n);   /* 1 si estaba */
int  or_es_personal(const struct or_dic *d, const char *w, uint32_t n);
uint32_t or_personales(const struct or_dic *d, char *o, uint32_t cap);   /* una por linea */
/* letras de una palabra (para separar el texto): las latinas, con tildes, enie, dieresis... (el apostrofo y el guion separan) */
int  or_es_letra(uint32_t cp);
uint32_t or_utf8(const char *s, uint32_t n, uint32_t *i);    /* el codigo del caracter en s[*i] (avanza *i) */
#endif
