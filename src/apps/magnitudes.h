/* SOMA_466_UNIDADES (magnitudes.c; unidades.c es otra cosa: las unidades de disco): analisis dimensional (sin modelo, determinista) para el resolutor de problemas.
 *   Una unidad es un vector de exponentes de las magnitudes basicas del SI (longitud, masa, tiempo, intensidad, temperatura,
 *   cantidad de sustancia, intensidad luminosa) mas el dinero, y un factor a la unidad del SI: km/h = L T^-1 por 1000/3600.
 *   ud_lee entiende lo que escriben los modelos: m/s^2, km/h, N*m, kg*m^2/s^2, J/(kg*K), cm^3, kWh, ºC, %, €, con prefijos (k, M,
 *   G, c, m, u, µ, n, p). ud_expr calcula la unidad de una expresion de la calculadora a partir de la de sus simbolos: avisa si se
 *   suman cosas distintas (m + s), si un seno, logaritmo o exponencial recibe algo con unidades, y da la unidad del resultado.
 *   Los exponentes se guardan por dos (sqrt de m^2 = m; sqrt de m no se puede). */
#ifndef SOMA_MAGNITUDES_H
#define SOMA_MAGNITUDES_H
#include <stdint.h>
#include "web_f64.h"

#define UD_N 8                                  /* L M T I Θ N J y dinero */
struct ud { int16_t e[UD_N]; f64 k; };          /* exponentes por dos; k: cuanto vale en unidades del SI */

int  ud_lee(const char *u, struct ud *r);       /* 0 bien; -1 no se conoce ("" tambien: sin unidad dicha) */
int  ud_igual_dim(const struct ud *a, const struct ud *b);
int  ud_adimensional(const struct ud *a);
void ud_txt(const struct ud *u, char *o, uint32_t cap);   /* en el SI: "m/s^2", "kg*m^2/s^2" (o N, J, W, Pa, Hz, C, V, ohm si cuadra) */

/* la unidad de un simbolo (0 si la tiene; -1 si no se sabe) */
typedef int (*ud_sim_fn)(const char *nombre, struct ud *u, void *ctx);
/* 1: la unidad esta en *r (monomio: producto, cociente y potencias, con fac = el producto de sus numeros);
 * 0: no se puede saber (un simbolo sin unidad, una orden del motor...); -1: error de unidades (motivo en err) */
int  ud_expr(const char *expr, ud_sim_fn sim, void *ctx, struct ud *r, int *monomio, f64 *fac, char *err, uint32_t ecap);
/* un factor que parece de cambio de unidades (3,6, 1000, 60, 3600, 100, 24... o sus inversos) */
int  ud_factor_de_cambio(f64 f);
#endif
