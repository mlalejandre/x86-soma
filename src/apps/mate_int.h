/* SOMA_373_MATEMATICO: piezas internas del motor matematico (mate.h es lo publico). */
#ifndef SOMA_MATE_INT_H
#define SOMA_MATE_INT_H
#include <stdint.h>
#include "web_f64.h"

/* ---------------------------------------------------------------- memoria: un monton por calculo (se suelta todo al final) */
void *mt_mem(uint32_t n);                 /* 0 si se acaba (el calculo da "demasiado grande") */
extern int mt_sin_memoria;

/* ---------------------------------------------------------------- enteros de cualquier tamano (base 2^32) */
typedef struct { uint32_t *d; int n, neg; } mt_ent;      /* n cifras usadas (0 = cero) */
mt_ent ent_de(int64_t v);
int    ent_es_cero(mt_ent a);
int    ent_cmp(mt_ent a, mt_ent b);                       /* -1 0 1 con signo */
int    ent_cmp_abs(mt_ent a, mt_ent b);
mt_ent ent_suma(mt_ent a, mt_ent b);
mt_ent ent_resta(mt_ent a, mt_ent b);
mt_ent ent_mul(mt_ent a, mt_ent b);
mt_ent ent_neg(mt_ent a);
mt_ent ent_abs(mt_ent a);
int    ent_divmod(mt_ent a, mt_ent b, mt_ent *q, mt_ent *r);   /* truncada (como C); -1 si b = 0 */
mt_ent ent_mcd(mt_ent a, mt_ent b);
mt_ent ent_pot(mt_ent a, uint32_t e);
int    ent_a_i64(mt_ent a, int64_t *v);                   /* 1 si cabe */
int    ent_bits(mt_ent a);
f64    ent_a_f64(mt_ent a);
int    ent_lee(const char *s, int n, mt_ent *out);        /* cifras decimales */
uint32_t ent_txt(mt_ent a, char *o, uint32_t cap);        /* decimal; si no cabe, termina en "..." */
int    ent_par(mt_ent a);
uint32_t ent_mod_u32(mt_ent a, uint32_t m);
mt_ent ent_div_u32(mt_ent a, uint32_t m);
uint32_t ent_cabeza(mt_ent a, char *cab, uint32_t ncab);   /* numero de cifras de |a| y las primeras ncab */
mt_ent ent_prod_rango(int64_t a, int64_t b);   /* a * (a+1) * ... * b (arbol de productos: poca memoria) */
void   ent_fib(int64_t n, mt_ent *f, mt_ent *f1); /* F(n) y F(n+1) por duplicacion */
mt_ent ent_shl(mt_ent a, int k);
mt_ent ent_shr(mt_ent a, int k);       /* magnitud desplazada (signo igual) */
mt_ent ent_raiz_ent(mt_ent a, uint32_t k, int *exacta);   /* parte entera de la raiz k-esima de |a| */

/* ---------------------------------------------------------------- fracciones (siempre reducidas, denominador > 0) */
typedef struct { mt_ent n, d; } mt_rac;
mt_rac rac_de(int64_t n, int64_t d);
mt_rac rac_ent(mt_ent n);
mt_rac rac_red(mt_ent n, mt_ent d);
int    rac_es_cero(mt_rac a);
int    rac_es_ent(mt_rac a);
int    rac_signo(mt_rac a);
int    rac_cmp(mt_rac a, mt_rac b);
int    rac_eq_i(mt_rac a, int64_t v);
mt_rac rac_suma(mt_rac a, mt_rac b);
mt_rac rac_resta(mt_rac a, mt_rac b);
mt_rac rac_mul(mt_rac a, mt_rac b);
int    rac_div(mt_rac a, mt_rac b, mt_rac *r);            /* -1 si b = 0 */
mt_rac rac_neg(mt_rac a);
int    rac_pot(mt_rac a, int64_t e, mt_rac *r);           /* -1 si 0^negativo o demasiado grande */
f64    rac_a_f64(mt_rac a);
int    rac_de_f64(f64 x, mt_rac *r);                      /* exacta (los f64 son fracciones de potencia de 2) */
int    rac_lee_dec(const char *s, int n, mt_rac *r);      /* "12.5e-3" exacto */
uint32_t rac_txt(mt_rac a, char *o, uint32_t cap);        /* "3", "-1/2" */
uint32_t rac_dec(mt_rac a, int cifras, char *o, uint32_t cap, int *exacto);   /* decimal con hasta `cifras` decimales */
mt_rac rac_suelo(mt_rac a);

/* ---------------------------------------------------------------- utilidades */
f64 F(int64_t v);
uint32_t mt_slen(const char *s);
void mt_cpy(char *d, const char *s, uint32_t cap);
void mt_cat(char *d, const char *s, uint32_t cap);
uint32_t mt_f64_txt(f64 v, char *o, uint32_t cap);        /* 15 cifras significativas como mucho, sin ceros de mas */
/* SOMA_374_PRUEBAS_RAPIDAS: el tiempo: cada 1024 llamadas se mira el reloj; si se pasa del limite se abandona el calculo (mate.c) */
void mt_vigila(void);
static inline void mt_tic(void) { static unsigned c; if (!(++c & 1023u)) mt_vigila(); }
#endif
