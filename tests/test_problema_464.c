/* SOMA_464_PROBLEMAS: el resolutor de problemas por fases (problema.c) y las formulas en LaTeX (mate_tex.c), en el anfitrion.
 * Aqui "el modelo" lo hace la prueba con planes escritos como los da un LLM (con sus manias): se comprueba que el modelo no calcula
 * nada (si cuela un resultado se le devuelve), que cada cuenta la hace la calculadora exacta, la eleccion de soluciones, las
 * comprobaciones, la respuesta con {simbolo} y el cuaderno en Markdown.   ./build/tests/test_problema_464 [-v] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mate.h"
#include "mate_tex.h"
#include "problema.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
void thread_sleep(uint32_t ms) { (void)ms; }
struct tcb; typedef void (*thread_func_t)(void *);
struct tcb *thread_create(const char *name, thread_func_t f, void *a) { (void)name; f(a); return (struct tcb *)1; }

static int fails, checks, verbose;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---------------------------------------------------------------- el modelo guionizado */
static const char *g_plan[4], *g_resp[4]; static int g_np, g_nr, g_ip, g_ir, g_llam;
static char g_ult_pet[30000];
static int falso(const char *sis, const char *pet, char *r, uint32_t cap)
{
    g_llam++; snprintf(g_ult_pet, sizeof g_ult_pet, "%s", pet);
    if (sis == PB_SIS_PLAN) { if (g_ip >= g_np) { snprintf(r, cap, "error de red"); return 0; } snprintf(r, cap, "%s", g_plan[g_ip++]); return 1; }
    if (g_ir >= g_nr) { snprintf(r, cap, "error de red"); return 0; }
    snprintf(r, cap, "%s", g_resp[g_ir++]); return 1;
}
static void guion(const char *p0, const char *p1, const char *r0, const char *r1)
{
    g_np = g_nr = g_ip = g_ir = g_llam = 0;
    if (p0) g_plan[g_np++] = p0;
    if (p1) g_plan[g_np++] = p1;
    if (r0) g_resp[g_nr++] = r0;
    if (r1) g_resp[g_nr++] = r1;
}
static struct pb P;
static char md[60000];
static const char *paso(const char *sim) { for (int k = 0; k < P.np; k++) if (!strcmp(P.p[k].sim, sim)) return P.p[k].res; return "?"; }

/* ---------------------------------------------------------------- problemas */
static const char *CAIDA = "Se deja caer una piedra desde una altura de 20 m. \302\277Cu\303\241nto tarda en llegar al suelo y con qu\303\251 velocidad llega? (g = 9,8 m/s\302\262)";
static const char *CAIDA_PLAN =
    "Claro, este es el plan:\n\n"
    "TIPO: F\303\255sica - Cinem\303\241tica, ca\303\255da libre\n"
    "OBJETIVO: el tiempo de ca\303\255da y la velocidad al llegar al suelo\n"
    "PLANTEAMIENTO: Es un movimiento uniformemente acelerado que parte del reposo: h = g t^2 / 2 y v = g t.\n"
    "DATO: h | altura desde la que cae | 20 | m\n"
    "DATO: g | aceleraci\303\263n de la gravedad (constante) | 9,8 | m/s^2\n"
    "INCOGNITA: t | tiempo de ca\303\255da | s\n"
    "INCOGNITA: v | velocidad al llegar al suelo | m/s\n"
    "PASO: t | tiempo de ca\303\255da: de h = g t\302\262/2 se despeja t | t = \342\210\232(2\302\267h/g) | s\n"
    "PASO: v | velocidad final: v = g t | g*t | m/s\n"
    "COMPRUEBA: la altura recorrida en ese tiempo es la de partida | g*t^2/2 = h\n"
    "COMPRUEBA: por energ\303\255a, v^2 = 2 g h | v^2 = 2*g*h\n"
    "GRAFICA: 20 - 9.8*x^2/2 | 0 | 2.1 | altura frente al tiempo\n";
static const char *COCHE = "Un coche va a 72 km/h durante 5 minutos. \302\277Qu\303\251 distancia recorre en metros?";
static const char *COCHE_PLAN =
    "1. **TIPO:** F\303\255sica \302\267 Movimiento rectil\303\255neo uniforme\n"
    "2. **OBJETIVO:** la distancia recorrida en metros\n"
    "- PLANTEAMIENTO: Con velocidad constante, d = v t; antes hay que pasar todo al Sistema Internacional.\n"
    "- DATO: vkmh | velocidad | 72 km/h |\n"
    "- DATO: tmin | tiempo | 5 | min\n"
    "- INC\303\223GNITA: d | distancia | m\n"
    "- PASO 1: v | velocidad en m/s | vkmh*1000/3600 | m/s\n"
    "- PASO 2: t | tiempo en segundos | tmin*60 | s\n"
    "- PASO 3: d | distancia | v*t | m\n"
    "- COMPROBACI\303\223N: el tiempo es la distancia entre la velocidad | d/v = t\n";
static const char *RECT = "Un rect\303\241ngulo tiene 6 cm\302\262 de \303\241rea y su largo mide 1 cm m\303\241s que su ancho. \302\277Cu\303\241nto mide el ancho?";
static const char *RECT_PLAN =
    "TIPO: Matem\303\241ticas \302\267 ecuaci\303\263n de segundo grado\n"
    "OBJETIVO: el ancho del rect\303\241ngulo\n"
    "PLANTEAMIENTO: Si el ancho es x, el largo es x + 1 y el \303\241rea x (x + 1) = 6.\n"
    "DATO: A | \303\241rea | 6 | cm^2\n"
    "PASO: a | el ancho (la positiva, es una longitud) | resuelve(x*(x + 1) = A, x) | cm\n"
    "PASO: l | el largo | a + 1 | cm\n"
    "COMPRUEBA: el \303\241rea con esas medidas | a*l = A\n";
static const char *SIST = "La suma de dos n\303\272meros es 10 y su diferencia es 2. \302\277Qu\303\251 n\303\272meros son?";
static const char *SIST_PLAN =
    "TIPO: Matem\303\241ticas - sistema de ecuaciones lineales\n"
    "OBJETIVO: los dos n\303\272meros\n"
    "PLANTEAMIENTO: x + y = 10 y x - y = 2.\n"
    "DATO: S | suma | 10 |\n"
    "DATO: D | diferencia | 2 |\n"
    "PASO: x, y | los dos n\303\272meros | resuelve([x + y = S, x - y = D], [x, y]) |\n"
    "COMPRUEBA: la suma | x + y = S\n"
    "COMPRUEBA: la diferencia | x - y = D\n";
static const char *MINIMO = "Halla el valor m\303\255nimo de la funci\303\263n f(x) = x^2 - 4x + 7.";
static const char *MINIMO_PLAN =
    "```\n"
    "TIPO: Matem\303\241ticas - derivadas, optimizaci\303\263n\n"
    "OBJETIVO: el m\303\255nimo de f\n"
    "PLANTEAMIENTO: En el m\303\255nimo la derivada vale cero.\n"
    "PASO: xm | punto cr\303\255tico | resuelve(deriva(x^2 - 4*x + 7, x) = 0, x) |\n"
    "PASO: fm | valor m\303\255nimo | xm^2 - 4*xm + 7 |\n"
    "PASO: f2 | segunda derivada (positiva: es un m\303\255nimo) | deriva(x^2 - 4*x + 7, x, 2) |\n"
    "COMPRUEBA: la derivada se anula en xm | 2*xm - 4 = 0\n"
    "GRAFICA: x^2 - 4*x + 7 | -1 | 5 | la par\303\241bola\n"
    "```\n";

int main(int argc, char **argv)
{
    verbose = argc > 1 && !strcmp(argv[1], "-v");
    pb_modelo = falso;
    char o[4000];

    /* --- formulas en LaTeX --- */
    static const char *const TX[][2] = {
        { "sqrt(2*h/g)", "\\sqrt{\\frac{2h}{g}}" }, { "v0 + 9.8*t", "v_{0} + 9{,}8\\,t" }, { "integra(x^2, x, 0, 3)", "\\int_{0}^{3} x^{2}\\,dx" },
        { "g*t^2/2 = h", "\\frac{g\\,t^{2}}{2} = h" }, { "2*x^2 - 5x + 6 = 0", "2x^{2} - 5x + 6 = 0" }, { "limite(sin(x)/x, x, 0)", "\\lim_{x\\to 0} \\frac{\\sin x}{x}" },
        { "6.67e-11*M*m/r^2", "\\frac{6{,}67\\cdot 10^{-11}\\,M\\,m}{r^{2}}" }, { "v_max", "v_{\\mathrm{max}}" }, { "theta1", "\\theta_{1}" }, { "Ep", "E_{p}" },
        { "(a+b)^2", "\\left(a + b\\right)^{2}" }, { "abs(x - 3)", "\\left|x - 3\\right|" }, { "[[1, 2], [3, 4]]", "\\begin{pmatrix}1 & 2 \\\\ 3 & 4\\end{pmatrix}" },
        { "x^(1/2)", "\\sqrt{x}" }, { "2*(x+1)", "2\\left(x + 1\\right)" }, { "a*(-3)", "a \\cdot \\left(-3\\right)" }, { "12345.678", "12\\,345{,}678" },
        { "sumatorio(k^2, k, 1, n)", "\\sum_{k=1}^{n} k^{2}" }, { "deriva(x^3, x)", "\\frac{d}{dx}\\left(x^{3}\\right)" }, { "log(8, 2)", "\\log_{2}\\left(8\\right)" },
        { "x <= 3", "x \\leq 3" }, { "5!", "5!" }, { "1.6e-19", "1{,}6\\cdot 10^{-19}" }, { "masa*vel", "\\mathrm{masa}\\,\\mathrm{vel}" }, { 0, 0 } };
    for (int i = 0; TX[i][0]; i++) { int r = mt_tex(TX[i][0], o, sizeof o, 0, 0); CK(r == 0 && !strcmp(o, TX[i][1]), "tex %s -> %s (esperaba %s)", TX[i][0], o, TX[i][1]); }
    CK(mt_tex("2 +* 3", o, sizeof o, 0, 0) == -1 && strstr(o, "\\texttt{"), "lo que no se entiende sale tal cual: %s", o);
    CK(mt_tex("((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((((x))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))", o, sizeof o, 0, 0) == -1, "demasiado anidado");
    { char t[16]; CK(mt_tex("sqrt(2*h/g) + sqrt(2*h/g)", t, sizeof t, 0, 0) == -1, "no cabe"); }

    /* --- leer un plan con las manias de los modelos --- */
    memset(&P, 0, sizeof P); snprintf(P.enun, sizeof P.enun, "%s", COCHE);
    CK(pb_lee_plan(&P, COCHE_PLAN) == 3 && P.nd == 2 && P.ni == 1 && P.nc == 1, "plan del coche: %d pasos, %d datos, %d inc, %d comp", P.np, P.nd, P.ni, P.nc);
    CK(!strcmp(P.d[0].val, "72") && !strcmp(P.d[0].uni, "km/h"), "72 km/h se separa: '%s' '%s'", P.d[0].val, P.d[0].uni);
    CK(strstr(P.tipo, "rectil") && strstr(P.obj, "distancia") && strstr(P.plan, "constante"), "tipo/objetivo/planteamiento con vinetas y negritas");
    memset(&P, 0, sizeof P); snprintf(P.enun, sizeof P.enun, "%s", CAIDA);
    CK(pb_lee_plan(&P, CAIDA_PLAN) == 2 && !strcmp(P.p[0].expr, "sqrt(2*h/g)") && !strcmp(P.d[1].val, "9.8") && P.d[1].conocido, "\342\210\232(2\302\267h/g) -> sqrt(2*h/g), 9,8 -> 9.8 (%s, %s)", P.p[0].expr, P.d[1].val);
    CK(P.ng == 1 && !strcmp(P.g[0].x1, "2.1"), "grafica");
    CK(pb_valida(&P, o, sizeof o) == 0, "plan de la caida valido: %s", o);

    /* --- revisar: el modelo cuela un resultado, un simbolo que no existe, nombres reservados --- */
    {
        const char *malo = "DATO: h | altura | 20 | m\nDATO: e | carga | 1.6e-19 | C\nPASO: t | tiempo | sqrt(2*h/g) | s\nPASO: v | velocidad | 19.8 | m/s\nPASO: w | otro | t*k |\nCOMPRUEBA: algo | t + v\n";
        memset(&P, 0, sizeof P); snprintf(P.enun, sizeof P.enun, "%s", CAIDA);
        pb_lee_plan(&P, malo);
        int n = pb_valida(&P, o, sizeof o);
        CK(n >= 5 && strstr(o, "la cifra 19.8") && strstr(o, "\302\253g\302\273") && strstr(o, "\302\253k\302\273") && strstr(o, "DATO e: ese nombre es de la calculadora") && strstr(o, "debe ser una igualdad"), "fallos (%d):\n%s", n, o);
        CK(P.d[1].supuesto, "1.6e-19 no esta en el enunciado: dato supuesto");
        const char *res = "DATO: t | tiempo | 3 | s\nPASO: x | algo | resuelve(t^2 = 4, t) |\n";
        memset(&P, 0, sizeof P); pb_lee_plan(&P, res);
        CK(pb_valida(&P, o, sizeof o) && strstr(o, "la incognita de resuelve (t)"), "la incognita de resuelve ya es un dato: %s", o);
    }

    /* --- 1. caida libre, de principio a fin --- */
    guion(CAIDA_PLAN, 0, "La piedra tarda {t} en llegar al suelo y llega con una velocidad de {v}. Como no hay rozamiento, el resultado no depende de la masa.", 0);
    CK(pb_resuelve(&P, CAIDA) == 0 && P.fase == PB_HECHO && g_llam == 2, "caida: fase %d, %d llamadas, err %s", P.fase, g_llam, P.err);
    CK(!strcmp(paso("t"), "10*sqrt(2)/7") && !strcmp(paso("v"), "14*sqrt(2)"), "t = %s, v = %s", paso("t"), paso("v"));
    CK(P.c[0].est == 1 && P.c[1].est == 1, "las dos comprobaciones se cumplen");
    CK(strstr(P.resp, "**\342\211\210 2,02 s**") && strstr(P.resp, "**\342\211\210 19,8 m/s**") && strstr(P.resp, "no depende de la masa"), "respuesta: %s", P.resp);
    CK(strstr(g_ult_pet, "{t} = ") && strstr(g_ult_pet, "\342\211\210 2,02 s") && strstr(g_ult_pet, "(se cumple)"), "a la IA le llegan los resultados:\n%s", g_ult_pet);
    pb_cuaderno(&P, md, sizeof md);
    CK(strstr(md, "t = \\sqrt{\\frac{2h}{g}} = \\sqrt{\\frac{2 \\cdot 20}{9{,}8}} = \\frac{10\\sqrt{2}}{7} \\approx 2{,}02\\ \\mathrm{s}"), "el paso del tiempo, como en un libro:\n%s", md);
    CK(strstr(md, "v = g\\,t \\approx 9{,}8 \\cdot 2{,}02 \\approx 19{,}8\\ \\mathrm{m/s}\\qquad \\text{(exacto: }14\\sqrt{2}\\text{)}"), "la velocidad (sustituye t por su decimal: \\approx)");
    CK(strstr(md, "| $g$ | aceleraci\303\263n de la gravedad (constante) | $9{,}8\\ \\mathrm{m/s}^{2}$ \342\234\223 |"), "tabla de datos");
    CK(strstr(md, "\342\234\223 la altura recorrida") && strstr(md, "**se cumple**") && strstr(md, "### 7 \302\267 Respuesta\n\n> La piedra"), "comprobacion y respuesta en el cuaderno");
    if (verbose) printf("%s\n", md);

    /* --- 2. el coche: cambios de unidades --- */
    guion(COCHE_PLAN, 0, "El coche recorre {d}.", 0);
    CK(pb_resuelve(&P, COCHE) == 0 && !strcmp(paso("v"), "20") && !strcmp(paso("t"), "300") && !strcmp(paso("d"), "6000") && strstr(P.resp, "**6000 m**"), "coche: v %s t %s d %s (%s)", paso("v"), paso("t"), paso("d"), P.resp);

    /* --- 3. rectangulo: ecuacion de segundo grado, se elige la positiva --- */
    guion(RECT_PLAN, 0, "El ancho mide {a} y el largo {l}.", 0);
    CK(pb_resuelve(&P, RECT) == 0 && !strcmp(paso("a"), "2") && !strcmp(paso("l"), "3") && strstr(P.p[0].sols, "x = -3") && strstr(P.p[0].nota, "positiva"), "rectangulo: a %s, l %s, sols %s, nota %s", paso("a"), paso("l"), P.p[0].sols, P.p[0].nota);
    CK(strstr(P.resp, "**2 cm**") && strstr(P.resp, "**3 cm**") && P.c[0].est == 1, "respuesta: %s", P.resp);

    /* --- 4. sistema --- */
    guion(SIST_PLAN, 0, "Los n\303\272meros son {x} y {y}.", 0);
    CK(pb_resuelve(&P, SIST) == 0 && !strcmp(paso("x, y"), "x = 6, y = 4") && P.c[0].est == 1 && P.c[1].est == 1, "sistema: %s (%s)", paso("x, y"), P.err);

    /* --- 5. minimo con derivadas (y la valla de codigo) --- */
    guion(MINIMO_PLAN, 0, "El m\303\255nimo de f est\303\241 en x = {xm} y vale {fm}; la segunda derivada es {f2}, positiva, as\303\255 que es un m\303\255nimo.", 0);
    CK(pb_resuelve(&P, MINIMO) == 0 && !strcmp(paso("xm"), "2") && !strcmp(paso("fm"), "3") && !strcmp(paso("f2"), "2") && P.c[0].est == 1, "minimo: xm %s fm %s f2 %s (%s)", paso("xm"), paso("fm"), paso("f2"), P.err);

    /* --- 6. el modelo cuela un resultado: se le devuelve y lo corrige --- */
    {
        const char *trampa = "TIPO: F\303\255sica\nOBJETIVO: tiempo y velocidad\nDATO: h | altura | 20 | m\nDATO: g | gravedad (constante) | 9.8 | m/s^2\nPASO: t | tiempo | 2.02 | s\nPASO: v | velocidad | g*t | m/s\nCOMPRUEBA: altura | g*t^2/2 = h\n";
        guion(trampa, CAIDA_PLAN, "Tarda {t} y llega a {v}.", 0);
        CK(pb_resuelve(&P, CAIDA) == 0 && P.rondas == 1 && g_llam == 3 && !strcmp(paso("t"), "10*sqrt(2)/7"), "trampa corregida: %d rondas, %d llamadas, t %s", P.rondas, g_llam, paso("t"));
    }
    /* --- 7. un paso que la calculadora no entiende: tambien se le devuelve --- */
    {
        const char *mal = "TIPO: F\303\255sica\nDATO: h | altura | 20 | m\nDATO: g | gravedad (constante) | 9.8 | m/s^2\nPASO: t | tiempo | raizcuadrada(2*h/g) | s\nCOMPRUEBA: altura | g*t^2/2 = h\n";
        guion(mal, CAIDA_PLAN, "Tarda {t}.", 0);
        int r = pb_resuelve(&P, CAIDA);
        CK(r == 0 && P.rondas == 1 && !strcmp(paso("t"), "10*sqrt(2)/7"), "funcion desconocida corregida (%d, %d rondas, %s)", r, P.rondas, P.err);
        guion(mal, mal, "x", 0); g_plan[g_np++] = mal;
        CK(pb_resuelve(&P, CAIDA) == -1 && P.fase == PB_FALLO && P.rondas == 2 && strstr(P.err, "no se puede calcular"), "sin arreglo tras dos rondas: %s", P.err);
        pb_cuaderno(&P, md, sizeof md);
        CK(strstr(md, "No se ha podido resolver") && strstr(md, "La calculadora no ha podido"), "el cuaderno lo dice:\n%s", md);
    }
    /* --- 8. la respuesta con cifras inventadas: se repite y, si no, la basica --- */
    guion(CAIDA_PLAN, 0, "Tarda 2.02 s y llega a 19.8 m/s.", "Tarda {t} y llega a {v}.");
    CK(pb_resuelve(&P, CAIDA) == 0 && g_llam == 3 && strstr(g_ult_pet, "estas cifras no las ha calculado la calculadora: 2.02, 19.8") && strstr(P.resp, "\342\211\210 2,02 s"), "respuesta corregida: %s", P.resp);
    guion(CAIDA_PLAN, 0, "Tarda 2.02 s.", "Tarda 2.0203 s.");
    CK(pb_resuelve(&P, CAIDA) == 0 && strstr(P.resp, "tiempo de ca\303\255da: **\342\211\210 2,02 s**") && strstr(P.resp, "velocidad al llegar al suelo: **\342\211\210 19,8 m/s**"), "respuesta basica: %s", P.resp);
    /* --- 9. sin modelo, no es un problema, comprobacion que falla --- */
    guion(0, 0, 0, 0);
    CK(pb_resuelve(&P, CAIDA) == -1 && strstr(P.err, "no ha contestado"), "sin modelo: %s", P.err);
    guion("TIPO: no es un problema\n", 0, 0, 0);
    CK(pb_resuelve(&P, "\302\277Qu\303\251 tiempo hace hoy?") == -1 && strstr(P.err, "no es un problema"), "no es un problema: %s", P.err);
    {
        const char *mala = "TIPO: F\303\255sica\nDATO: h | altura | 20 | m\nDATO: g | gravedad (constante) | 9.8 | m/s^2\nPASO: t | tiempo | sqrt(2*h/g) | s\nCOMPRUEBA: mal planteada | g*t^2 = h\n";
        guion(mala, 0, "Tarda {t}.", 0);
        CK(pb_resuelve(&P, CAIDA) == 0 && P.c[0].est == -1 && strstr(P.c[0].det, "izquierda = 40") && strstr(P.aviso, "1 comprobaci\303\263n no se cumple"), "comprobacion que falla: %s / %s", P.c[0].det, P.aviso);
    }
    /* --- 10. la ley de Ohm con simbolos raros (Ω, ·) --- */
    {
        const char *ohm = "TIPO: F\303\255sica - electricidad\nDATO: V | tensi\303\263n | 12 V |\nDATO: R | resistencia | 4 \316\251 | \316\251\nPASO: I | intensidad (ley de Ohm) | V/R | A\nPASO: P | potencia | V\302\267I | W\nCOMPRUEBA: P = I^2 R | P = I^2*R\n";
        guion(ohm, 0, "Circulan {I} y se disipan {P}.", 0);
        CK(pb_resuelve(&P, "Una resistencia de 4 \316\251 se conecta a 12 V. \302\277Qu\303\251 intensidad circula y qu\303\251 potencia disipa?") == 0 && !strcmp(paso("I"), "3") && !strcmp(paso("P"), "36") && strstr(P.resp, "**3 A**") && strstr(P.resp, "**36 W**"), "ohm: %s %s %s (%s)", paso("I"), paso("P"), P.resp, P.err);
        CK(!strcmp(P.d[0].uni, "V") && !strcmp(P.d[1].uni, "\316\251"), "unidades: %s %s", P.d[0].uni, P.d[1].uni);
    }
    /* --- 11. el hilo y la vista (lo que pinta la Calculadora) --- */
    guion(CAIDA_PLAN, 0, "Tarda {t}.", 0);
    CK(problema_pide(CAIDA) == 0, "pide");
    { static struct pb V; CK(problema_vista(&V, 0) && V.fase == PB_HECHO && V.np == 2 && !strcmp(V.p[0].res, "10*sqrt(2)/7") && !problema_ocupado(), "vista: fase %d", V.fase); }
    guion(0, 0, 0, 0); CK(problema_resuelve_aqui(COCHE) == -1, "sin modelo, aqui");
    /* lo que llega del modelo mientras escribe: se ve antes de acabar */
    {
        static struct pb V;
        guion(CAIDA_PLAN, 0, "Tarda {t}.", 0);
        CK(problema_resuelve_aqui(CAIDA) == 0, "aqui");
        snprintf(pb_vivo_txt, sizeof pb_vivo_txt, "TIPO: F\303\255sica\nDATO: h | altura | 20 | m\nPASO: t | tiempo | sqrt(2*h/g) | s\nCOMPR");
        pb_vivo_n = (uint32_t)strlen(pb_vivo_txt);
        extern struct pb *pb_prueba_pub(void);
        struct pb *pub = pb_prueba_pub(); pub->fase = PB_PLANTEANDO; pub->np = 0;
        CK(problema_vista(&V, 0) && V.np == 1 && V.nd == 1 && !strcmp(V.tipo, "F\303\255sica"), "lo que va llegando: %d pasos, %d datos", V.np, V.nd);
        pb_cuaderno(&V, md, sizeof md);
        CK(strstr(md, "t = \\sqrt{\\frac{2h}{g}}") && strstr(md, "*Cuando el plan est\303\251 listo"), "cuaderno a medias:\n%s", md);
        pb_vivo_n = 0;
    }

    /* --- 12. a lo bruto: planes mutados (ASan) --- */
    {
        static char b[4096]; uint32_t sem = 464; size_t L = strlen(CAIDA_PLAN); int vivos = 0;
        for (int it = 0; it < 3000; it++) {
            memcpy(b, CAIDA_PLAN, L + 1);
            for (int c = 0; c < 1 + it % 9; c++) { sem = sem * 1103515245u + 12345u; size_t p = (sem >> 8) % L; sem = sem * 1103515245u + 12345u; static const char AB[] = "|:=()*/^+-.,0123456789 xyzthgv\n[]{}PASODATCOMPRUEBA\303\241\342"; b[p] = AB[(sem >> 8) % (sizeof AB - 1)]; }
            if (it % 4 == 0) b[(sem >> 3) % L] = 0;
            memset(&P, 0, sizeof P); snprintf(P.enun, sizeof P.enun, "%s", CAIDA);
            pb_lee_plan(&P, b);
            if (!pb_valida(&P, o, sizeof o)) { vivos++; if (pb_calcula(&P) == -1) pb_comprueba(&P); }
            pb_cuaderno(&P, md, sizeof md);
        }
        CK(vivos > 300, "planes mutados que se calculan (%d)", vivos);
    }
    printf("test_problema_464: %d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
