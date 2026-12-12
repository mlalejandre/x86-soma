/* SOMA_373_MATEMATICO: expresiones (arboles), lector, impresion, simplificacion exacta, evaluacion numerica, derivadas, polinomios. */
#ifndef SOMA_MATE_EXPR_H
#define SOMA_MATE_EXPR_H
#include "mate_int.h"

enum { E_NUM = 1, E_REAL, E_CONST, E_VAR, E_FUN, E_POT, E_PROD, E_SUMA, E_IGUAL, E_LISTA, E_TXT, E_INF };
enum { C_PI = 1, C_E, C_I };
/* funciones (las primeras son matematicas; desde F_ORDENES, ordenes del motor) */
enum {
    F_NADA = 0, F_SIN, F_COS, F_TAN, F_ASIN, F_ACOS, F_ATAN, F_SINH, F_COSH, F_TANH, F_ASINH, F_ACOSH, F_ATANH, F_SEC, F_CSC, F_COT,
    F_EXP, F_LN, F_LOG, F_LOG10, F_LOG2, F_ABS, F_SIGNO, F_SUELO, F_TECHO, F_REDONDEA, F_TRUNC, F_FACT, F_MCD, F_MCM, F_MOD, F_COMB, F_PERM,
    F_FIB, F_MAX, F_MIN, F_ATAN2, F_GAMMA, F_ERF, F_HIP,
    F_ORDENES,
    F_DERIVA = F_ORDENES, F_INTEGRA, F_RESUELVE, F_SIMPLIFICA, F_EXPANDE, F_FACTORIZA, F_LIMITE, F_SUMATORIO, F_PRODUCTORIO, F_EDO, F_DET,
    F_INVERSA, F_TRASPUESTA, F_RANGO, F_AUTOVAL, F_APROX, F_PRIMO, F_FACTORES, F_DIVISORES, F_MODPOT, F_SUSTITUYE, F_TAYLOR, F_EXCEL,
    F_RAICES, F_ESPRIMO, F_SIGPRIMO, F_EVALUA, F_TABLA, F_GRADOS, F_RADIANES, F_NUMERADOR, F_DENOMINADOR, F_FRACCION, F_COCIENTE,
    F_PRODVECT, F_PRODESC, F_NORMA, F_IDENTIDAD, F_GRAFICA, F_N_
};
typedef struct mt_e mt_e;
struct mt_e { uint8_t t, f; uint16_t n; uint8_t hecho; mt_rac q; f64 r; const char *s; mt_e **a; };   /* hecho: ya simplificado */

/* construir */
mt_e *e_num(mt_rac q);
mt_e *e_int(int64_t v);
mt_e *e_frac(int64_t n, int64_t d);
mt_e *e_real(f64 r);
mt_e *e_const(int c);
mt_e *e_var(const char *s);
mt_e *e_txt(const char *s);
mt_e *e_inf(int signo);
mt_e *e_fun(int f, int n, mt_e *a0, mt_e *a1);
mt_e *e_nary(int t, int n);                       /* a[] sin rellenar */
mt_e *e_suma(mt_e *a, mt_e *b);
mt_e *e_resta(mt_e *a, mt_e *b);
mt_e *e_prod(mt_e *a, mt_e *b);
mt_e *e_div(mt_e *a, mt_e *b);
mt_e *e_pot(mt_e *a, mt_e *b);
mt_e *e_neg(mt_e *a);
mt_e *e_igual(mt_e *a, mt_e *b);
mt_e *e_lista(int n);
mt_e *e_copia(const mt_e *e);

/* mirar */
int  e_es_num(const mt_e *e);                     /* exacto */
int  e_es_int(const mt_e *e, int64_t *v);
int  e_es(const mt_e *e, int64_t v);
int  e_es_cte(const mt_e *e);                     /* sin variables (puede tener pi, e) */
int  e_tiene(const mt_e *e, const char *x);       /* contiene la variable x */
int  e_eq(const mt_e *a, const mt_e *b);
int  e_cmp(const mt_e *a, const mt_e *b);
int  e_es_matriz(const mt_e *e, int *f, int *c);
void e_vars(const mt_e *e, const char **v, int *n, int max);

/* leer e imprimir */
extern int mt_grados;                             /* trigonometria en grados (calculadora) */
mt_e *mt_lee(const char *s, char *err, uint32_t ecap);
void mt_reinicia_lector(void);
void mt_reinicia(void);
uint32_t mt_imprime(const mt_e *e, char *o, uint32_t cap);
extern int mt_txt_largo;                          /* el ultimo mt_imprime no cabia */
int  mt_func_id(const char *nombre, int n);       /* F_* o 0 */
const char *mt_func_nombre(int f);

/* transformar */
mt_e *simp(mt_e *e);                              /* forma canonica exacta (evalua las ordenes) */
mt_e *expande(mt_e *e);
mt_e *sust(const mt_e *e, const char *x, const mt_e *v);
mt_e *deriva(const mt_e *e, const char *x);
mt_e *aprox(const mt_e *e);                       /* todo lo numerico a f64 */
f64  ev(const mt_e *e, const char *x, f64 vx);    /* valor con x = vx (NaN si no se puede) */
f64  ev2(const mt_e *e, const char **xs, const f64 *vs, int n);
/* polinomio en x: coeficientes c[0..*g] (arboles sin x). 0 si lo es */
int  e_poli(const mt_e *e, const char *x, mt_e **c, int *g, int max);
mt_e *e_de_poli(mt_e **c, int g, const char *x);

/* para las ordenes (mate_alg.c) */
mt_e *orden(mt_e *e);                             /* aplica una orden F_ORDENES.. */
extern char mt_nota[400];                         /* aclaraciones del ultimo calculo ("solo raices reales en ...") */
void mt_anota(const char *s);
int  mt_error(const char *s);                     /* pone el error (devuelve -1) */
extern char mt_err[300];
extern long mt_pasos;                             /* trabajo del calculo (simplificaciones) */
#define MT_PASOS_MAX 3000000L
/* proteccion de la pila: los hilos del kernel tienen 60 KiB; el motor no pasa de MT_PILA_MAX */
extern char *mt_pila_base;
/* el tiempo: cada 1024 llamadas se mira el reloj; si se pasa del limite, se abandona el calculo (mate.c) */
#ifndef MT_PILA_MAX
#if defined(__has_feature)                                               /* SOMA_750_GITHUB: clang lo dice asi */
#if __has_feature(address_sanitizer) && !defined(__SANITIZE_ADDRESS__)
#define __SANITIZE_ADDRESS__ 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__)
#define MT_PILA_MAX 400000          /* con ASan los marcos son mucho mayores */
#else
#define MT_PILA_MAX 26000
#endif
#endif
static inline int mt_pila_llena(void) { char *c = (char *)__builtin_frame_address(0); return mt_pila_base && (mt_pila_base - c) > MT_PILA_MAX; }

/* sesion y puentes (mate.c) */
const char *mt_var_usuario(const char *nombre);                    /* texto del valor o 0 */
const char *mt_fun_usuario(const char *nombre, const char **param); /* cuerpo, y parametros "x,y" */
int   mt_excel_num(const char *nombre, const f64 *args, int n, f64 *r);  /* 0 si va bien */
mt_e *mt_excel_expr(mt_e *e);                                       /* F_EXCEL con argumentos constantes; 0 si no */
extern int mt_en_hoja;                                              /* >0 si el calculo viene de la hoja (no se vuelve a ella) */

/* algebra (mate_alg.c) */
mt_e *mt_matmul(mt_e *a, mt_e *b);
mt_e *mt_matinv(mt_e *m);
mt_e *mt_det(mt_e *m);
const char *var_principal(const mt_e *e, const char *pref);           /* la variable de la expresion (o pref, o "x") */
mt_e *resuelve_una(mt_e *ec, const char *x);                        /* lista de soluciones (valores) o 0 */
int   sistema_lineal(mt_e **ec, int ne, const char **v, int nv, mt_e **sol, int *libres);  /* 0 unica, 1 infinitas, -1 ninguna, -2 no lineal */
mt_e *raices_poli(mt_e **c, int g, int *aprox);                      /* coeficientes simplificados; lista de raices distintas */
int   es_finito_num(const mt_e *e);                                 /* numero (exacto o no) finito */
int   num_valor(const mt_e *e, f64 *v);                             /* valor real de una constante; 0 si no */
mt_e *mt_junta(mt_e *f, const char *x, mt_e **den);                 /* f = num/den con num y den sin denominadores en x */

/* piezas compartidas entre algebra y calculo */
typedef struct { f64 re, im; } cx;
#define PG 80
typedef struct { mt_rac c[PG + 1]; int g; } pq;
int   dk(const f64 *a, int g, cx *z);                                /* raices complejas (Durand-Kerner) */
pq   *pq_nuevo(void);
int   pq_de(mt_e **c, int g, pq *p);
mt_e *pq_a_e(const pq *p, const char *x);
void  pq_divmod(const pq *a, const pq *b, pq *q, pq *r);
int   pq_raices_rac(pq *p, mt_rac *rz, int max);
mt_rac pq_val(const pq *p, mt_rac x);
void  pq_divlin(pq *p, mt_rac r);
mt_e *sust_sub(mt_e *e, const mt_e *sub, mt_e *v);
mt_e *intenta(mt_e *e, int *ok);
mt_e *mt_simplifica(mt_e *e);                                    /* simp sin dejar error; ok = 0 si fallo */

/* calculo (mate_cal.c) */
mt_e *primitiva(mt_e *f, const char *x);                             /* 0 si no la encuentra (verificada) */
mt_e *integral_def(mt_e *f, const char *x, mt_e *a, mt_e *b);
mt_e *limite(mt_e *f, const char *x, mt_e *a, int lado);             /* lado: 0, 1 derecha, -1 izquierda */
mt_e *sumatorio(mt_e *f, const char *k, mt_e *a, mt_e *b, int prod);
mt_e *edo(mt_e *e);                                                  /* la orden completa */
/* SOMA_376_GRAFICAS: grafica(f, x, a, b) / grafica([f, g], ...): analiza la funcion (cortes, extremos, asintotas) y deja lo que hay que
 * dibujar en mt_graf_* (la Calculadora lo pinta; el resultado de texto es el analisis) */
mt_e *mt_grafica(mt_e *e);
extern char mt_graf_fun[600], mt_graf_var[16];   /* "x^2 - 4; sin(x)" (ya simplificadas) y la variable */
extern f64 mt_graf_x0, mt_graf_x1;
int mt_graf_muestras(const mt_e *f, const char *x, f64 x0, f64 x1, int n, f64 *ys);   /* n valores (NaN donde no esta definida) */
mt_e *taylor(mt_e *f, const char *x, mt_e *a, int n);
f64   integra_num(const mt_e *f, const char *x, f64 a, f64 b, f64 *err);
int   mt_pasos_agotados(void);                                       /* presupuesto de trabajo */
#endif
