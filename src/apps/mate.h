/* SOMA_373_MATEMATICO: el motor matematico del sistema (exacto y determinista).
 *   Lo usan la hoja de calculo (funcion MATE), la calculadora, la orden "calc" del shell y el agente "el matematico".
 *   Numeros exactos (enteros sin limite y fracciones), simbolico (simplificar, derivar, integrar, resolver, limites,
 *   series, ecuaciones diferenciales, matrices, teoria de numeros) y numerico en coma flotante por software cuando hace falta.
 *
 *   Sintaxis: 2+2, 3/4+1/6, 2^100, 30!, sqrt(2), raiz(27;3), sin(pi/6), ln(e^3), log(1000), log(8, 2), 5 mod 3, 20%,
 *     deriva(x^3*sin(x), x), integra(x*e^x, x), integra(1/(1+x^2), x, 0, 1), resuelve(x^2-5x+6=0, x), resuelve([x+y=3, x-y=1], [x, y]),
 *     limite(sin(x)/x, x, 0), sumatorio(k^2, k, 1, n), edo(y''+y=0, y(0)=1, y'(0)=0), det([[1,2],[3,4]]), factoriza(x^2-1), aprox(pi, 50),
 *     a := 3 (variables de la sesion), f(x) := x^2+1, ans (ultimo resultado), excel("PAGO(0,05/12;360;-100000)").
 *   Separadores de argumentos ',' o ';'. Decimales con punto (la calculadora y el agente convierten la coma cuando no hay duda). */
#ifndef SOMA_MATE_H
#define SOMA_MATE_H
#include <stdint.h>
#include "web_f64.h"

#define MATE_TXT 3072
struct mate_res {
    int ok;                  /* 1 si se ha calculado */
    int es_num;              /* el resultado es un numero real */
    int exacto;              /* el resultado no lleva redondeos */
    int aprox_exacta;        /* aprox es el mismo valor en decimal (fraccion decimal finita): se escribe con '=' */
    f64 valor;               /* si es_num */
    char txt[MATE_TXT];      /* el resultado (exacto si se puede) */
    char aprox[640];         /* aproximacion decimal ("" si no aporta nada) */
    char nota[400];          /* aclaraciones ("solucion numerica", "+ 2k pi"...) */
    char err[300];           /* si !ok */
    char tipo[16];           /* numero, expresion, soluciones, lista, matriz, texto, asignacion, logico, grafica */
    char graf[600];          /* SOMA_376_GRAFICAS: si tipo es "grafica", las funciones a dibujar ("x^2 - 4; sin(x)") */
    char gvar[16];           /* ... su variable */
    f64 gx0, gx1;            /* ... y el intervalo */
};
#define MATE_VARS 40
struct mate_sesion {
    int nv;
    struct { char nom[24], param[40]; char val[480]; } v[MATE_VARS];
    char ans[480];
    int grados;              /* trigonometria en grados (calculadora) */
};

int  mate_evalua(struct mate_sesion *s, const char *orden, struct mate_res *r);   /* s puede ser 0; 0 bien, -1 error */
uint32_t mate_formatea(const struct mate_res *r, char *o, uint32_t cap);          /* "resultado ≈ aprox  (nota)" o "error: ..." */
int  mate_calcula(const char *orden, char *out, uint32_t cap);                   /* sin sesion: 0 bien */
extern uint32_t mate_limite_ms;                                                   /* tiempo maximo de un calculo (20 s; 0 = sin limite) */
void mate_sesion_limpia(struct mate_sesion *s);
uint32_t mate_sesion_lista(const struct mate_sesion *s, char *o, uint32_t cap);   /* "a = 3; f(x) = x^2" */
/* para la hoja (MATE("x^2+1"; A1) sustituye x, y, z por los valores): 0 numero en *num, 1 texto en txt, -1 error en txt */
int  mate_para_hoja(const char *expr, const f64 *vals, int nvals, f64 *num, char *txt, uint32_t cap);
const char *mate_ayuda(void);
/* SOMA_376_GRAFICAS: n valores de expr (en la variable var, con las variables y funciones de la sesion) entre x0 y x1, NaN donde no esta
 * definida. 0 bien, -1 error (en err), 1 el motor esta ocupado (solo si !espera: la ventana no se para esperando a otro calculo) */
int  mate_muestrea(struct mate_sesion *s, const char *expr, const char *var, f64 x0, f64 x1, int n, f64 *ys, int espera, char *err, uint32_t ecap);                                                       /* chuleta de la sintaxis */
/* convierte la coma decimal (3,5) a punto cuando no puede ser un separador: "3,5+1" -> "3.5+1" */
void mate_coma_decimal(const char *in, char *out, uint32_t cap);
#endif
