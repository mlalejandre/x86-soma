/* SOMA_1410_NEOGEO_MOTOR: el sonido de un proyecto de Neo Geo, a datos para el programa del Z80 (motor/sonido.asm). Lee sonido/instrumentos.txt,
 * sonido/efectos.txt y las canciones de proyecto.txt (sonido/<nombre>.txt), convierte los WAV al formato de las voces de la consola (ADPCM-A) y
 * escribe salida/sonido.asm. Los formatos se explican en docs/NEOGEO_JUEGO.md. Puro */
#ifndef SOMA_NEO_SON_H
#define SOMA_NEO_SON_H
#include "deco_int.h"
#define NSON_MAX 96                       /* efectos, voces o instrumentos de cada clase */
struct nson_nom { char n[32]; };
struct nson_res { struct tx err; int nerr; struct nson_nom ef[NSON_MAX], mu[NSON_MAX]; int nef, nmu; };
/* 0 bien; DECO_E_ENSAMBLA, DECO_E_MEMORIA o DECO_E_ESCRIBE. En ef y mu, los nombres, en el orden de sus numeros ($20... y $80...) */
int  nson_hace(const struct deco_es *es, const uint8_t *pt, uint32_t pn, int prueba, struct nson_res *r);   /* prueba: como en ndat_hace */
void nson_libera(struct nson_res *r);
/* piezas. Un WAV (PCM de 8 o 16 bits) a ADPCM-A: paginas de 256 bytes en *o (de deco_alloc). Las paginas, o <0 y el motivo en *err */
int  nson_wav(const uint8_t *w, uint32_t n, uint8_t **o, const char **err);
/* SOMA_1441_NEOGEO_GRABA: una grabacion larga, a ADPCM-B y a hz muestras por segundo. Lee el WAV a trozos, si es->trozo puede. Lo mismo devuelve */
int  nson_graba(const struct deco_es *es, const char *ruta, int hz, uint8_t **o, const char **err);
#endif
