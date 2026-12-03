/* SOMA_464_PROBLEMAS: resolver problemas de matematicas y fisica con enunciado, paso a paso, como un profesor.
 *
 * El modelo de lenguaje NO calcula nada: solo dirige. La calculadora exacta de SOMA (el motor de mate.c) hace todas las cuentas.
 *   1. Planteamiento  - el modelo dice que tipo de problema es, que se pide y que idea o ley se usa.
 *   2. Datos          - el modelo recoge los datos del enunciado (y las constantes que hagan falta) con su simbolo y su unidad.
 *   3. Plan           - el modelo escribe los pasos de la resolucion como FORMULAS (sin resultados): t = sqrt(2*h/g).
 *   4. Como comprobar - el modelo escribe las comprobaciones como igualdades: g*t^2/2 = h.
 *   SOMA revisa el plan (simbolos que existen, formulas que se leen, ninguna cifra que no salga del enunciado: si el modelo
 *   escribe un resultado "de memoria" se le devuelve) y, si hace falta, se lo devuelve al modelo con los fallos exactos.
 *   5. Calculo        - los datos y luego cada paso, uno a uno, a la calculadora: formula, formula con los datos y resultado exacto
 *                       (y su decimal). Las ecuaciones (resuelve) dan todas sus soluciones y se elige la que tiene sentido.
 *   6. Comprobacion   - la calculadora comprueba cada igualdad con los resultados.
 *   7. Respuesta      - el modelo redacta la respuesta definitiva SIN cifras: escribe {t} y SOMA pone el valor calculado.
 * Todo queda en una struct pb que la Calculadora (modo Problemas) pinta mientras avanza, y se puede pasar a Markdown con formulas
 * LaTeX (pb_cuaderno) para verlo o copiarlo. */
#ifndef SOMA_PROBLEMA_H
#define SOMA_PROBLEMA_H
#include <stdint.h>
#include "web_f64.h"

#define PB_MAXD 16
#define PB_MAXI 8
#define PB_MAXP 20
#define PB_MAXC 8
#define PB_MAXG 3
#define PB_ENUN 2400

struct pb_dato { char sim[24], que[100], val[80], uni[24]; int8_t est, conocido, supuesto; char err[160]; };
struct pb_inc  { char sim[24], que[100], uni[24]; };
struct pb_paso {
    char sim[48];                         /* "t" o, de un sistema, "x, y" */
    char que[200], expr[360], uni[24];
    int8_t est;                           /* 0 pendiente, 2 calculando, 1 bien, -1 error */
    char res[420];                        /* exacto, en la sintaxis del motor ("10*sqrt(2)/7"); de un sistema "x = 6, y = 4" */
    char aprox[80];                       /* decimal (15 cifras) o "" */
    char sols[300];                       /* de una ecuacion: todas las soluciones ("[t = -4, t = 2]") */
    char nota[200];                       /* "se toma la positiva", lo que avise el motor */
    char err[200];
    int8_t uest;                          /* SOMA_466_UNIDADES: 1 las unidades cuadran, -1 no, 0 no se sabe */
    char umsg[200];                       /* "la formula da m/s" o el fallo */
};
struct pb_comp { char que[200], expr[360]; int8_t est; char det[200]; };   /* est: 0 pendiente, 2 en curso, 1 se cumple, -1 no, -2 no se pudo */
/* SOMA_465_PROBLEMAS_MAQUETA: graficas (funciones de x, con los simbolos del problema) y figuras (poligonos, circulos, segmentos y
 * puntos con coordenadas que calcula la calculadora). Se muestrean y se evaluan despues del calculo (pb_figuras). */
#define PB_NS 241
#define PB_MAXF 4
#define PB_FPTS 12
struct pb_graf { char f[200], x0[40], x1[40], tit[100]; int8_t ok; char err[120]; f64 a, b, y0, y1; f64 ys[PB_NS]; };
enum { PB_FIG_POLIGONO = 1, PB_FIG_CIRCULO, PB_FIG_SEGMENTO, PB_FIG_PUNTOS };
struct pb_fig { int8_t tipo, ok; char def[300], tit[100], err[120]; int n; char et[PB_FPTS][8]; f64 x[PB_FPTS], y[PB_FPTS]; f64 r; };

enum { PB_NADA = 0, PB_PLANTEANDO, PB_CORRIGIENDO, PB_DATOS, PB_CALCULANDO, PB_COMPROBANDO, PB_REDACTANDO, PB_HECHO, PB_FALLO };

struct pb {
    char enun[PB_ENUN];
    char tipo[100], obj[300], plan[900];
    struct pb_dato d[PB_MAXD]; int nd;
    struct pb_inc in[PB_MAXI]; int ni;
    struct pb_paso p[PB_MAXP]; int np;
    struct pb_comp c[PB_MAXC]; int nc;
    struct pb_graf g[PB_MAXG]; int ng;
    struct pb_fig fg[PB_MAXF]; int nfg;                                  /* SOMA_465 */
    char resp[2400];                      /* la respuesta definitiva, con los valores ya puestos (Markdown con $...$) */
    int fase, actual, rondas, llamadas;
    int ud_bien, ud_mal;                  /* SOMA_466_UNIDADES: pasos (y comprobaciones) con unidades que cuadran / que no */
    char aviso[300];                      /* lo que conviene saber (datos supuestos, comprobaciones que fallan...) */
    char err[300];                        /* si fase == PB_FALLO */
    uint32_t ms_total;
    uint32_t ver;
};

/* el modelo de lenguaje (en el nucleo, el de Ajustes; las pruebas ponen uno falso). 1 = contesta, 0 = fallo (motivo en resp) */
typedef int (*pb_modelo_fn)(const char *sistema, const char *peticion, char *resp, uint32_t cap);
extern pb_modelo_fn pb_modelo;
extern const char *const PB_SIS_PLAN;
extern const char *const PB_SIS_RESP;
extern uint32_t pb_pausa_ms;              /* pausa entre paso y paso para que se vea avanzar (0 en las pruebas) */

/* las piezas (se prueban sueltas) */
int  pb_lee_plan(struct pb *P, const char *txt);                        /* lee el plan del modelo; devuelve los pasos */
int  pb_valida(struct pb *P, char *fallos, uint32_t cap);               /* 0 bien; si no, cuantos fallos (texto para el modelo) */
int  pb_calcula(struct pb *P);                                          /* datos y pasos en la calculadora; -1 bien o el paso que falla */
void pb_comprueba(struct pb *P);
/* SOMA_466_UNIDADES: analisis dimensional del plan con las unidades de los datos (sin modelo); los fallos, en texto para el modelo */
int  pb_unidades(struct pb *P, char *fallos, uint32_t cap);
int  pb_pon_respuesta(struct pb *P, const char *plantilla, char *fallos, uint32_t cap);   /* 0 bien; si no, cifras inventadas */
void pb_respuesta_basica(struct pb *P);                                 /* sin modelo: la lista de resultados */
/* todo, de principio a fin (con el modelo). 0 resuelto, -1 no */
int  pb_resuelve(struct pb *P, const char *enunciado);
/* el cuaderno en Markdown con formulas LaTeX ($...$, $$...$$); vivo: lo que aun no hay se marca pendiente */
uint32_t pb_cuaderno(const struct pb *P, char *o, uint32_t cap);
/* SOMA_465_PROBLEMAS_MAQUETA */
uint32_t pb_cuaderno_ex(const struct pb *P, char *o, uint32_t cap, int imagenes);   /* imagenes: ![titulo](pbfig:g0) / (pbfig:f0) */
void pb_figuras(struct pb *P);                                          /* muestrea las graficas y calcula las figuras (tras pb_calcula) */
/* el problema resuelto como documento LaTeX para el Maquetador (y de ahi a PDF). imagen(i): nombre del PNG de la grafica i
 * (i < ng) o de la figura i - ng, o 0 si no hay; titulo: el del documento. Devuelve los bytes o 0 si no cabe. */
uint32_t pb_latex(const struct pb *P, char *o, uint32_t cap, const char *(*imagen)(int i, void *u), void *u);
/* un resultado listo para leer: "2,02 s", "\frac{10\sqrt{2}}{7} \approx 2{,}02" (tex=1: en LaTeX) */
void pb_valor(const struct pb *P, int paso, int tex, char *o, uint32_t cap);

/* ---------------------------------------------------------------- uno a la vez, en un hilo (Calculadora y orbe) */
int  problema_pide(const char *enunciado);                              /* 0 lanzado; -1 ya hay uno o sin memoria */
int  problema_ocupado(void);
int  problema_resuelve_aqui(const char *enunciado);                    /* en el hilo que llama (el orbe); 0 resuelto */
/* copia del estado para pintarlo (0 si no ha cambiado desde ver_visto); con el texto del modelo mientras llega */
int  problema_vista(struct pb *copia, uint32_t ver_visto);
uint32_t problema_segundos(void);
const char *problema_pensando(void);                                    /* lo ultimo que razona el modelo ("" si nada) */
void problema_cancela(void);
extern char pb_vivo_txt[8192];                                         /* lo que va escribiendo el modelo (streaming) */
extern volatile uint32_t pb_vivo_n;
#endif
