/* SOMA_466_UNIDADES: el analisis dimensional (magnitudes.c) y su uso en el resolutor de problemas: unidades como las escriben los
 * modelos, la unidad de cada formula, sumas de cosas distintas, funciones con unidades, angulos en grados, cambios de unidades que
 * faltan, y el resolutor devolviendo al modelo el paso que no cuadra (una vez; si sigue mal, avisa sin bloquear).
 *   ./build/tests/test_unidades_466 [-v] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mate.h"
#include "magnitudes.h"
#include "problema.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
void thread_sleep(uint32_t ms) { (void)ms; }
struct tcb; typedef void (*thread_func_t)(void *);
struct tcb *thread_create(const char *name, thread_func_t f, void *a) { (void)name; f(a); return (struct tcb *)1; }

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static double D(f64 v) { double x; memcpy(&x, &v, 8); return x; }
static int cerca(double a, double b) { double d = a - b; if (d < 0) d = -d; double m = b < 0 ? -b : b; return d <= 1e-9 * (m > 1 ? m : 1); }

static const char *UN[][2] = { { "h", "m" }, { "g", "m/s^2" }, { "t", "s" }, { "vkmh", "km/h" }, { "tmin", "min" }, { "v", "m/s" }, { "m", "kg" },
    { "alpha", "\302\272" }, { "R", "\316\251" }, { "V", "V" }, { "I", "A" }, { "x", "" }, { "dkm", "km" }, { "d", "m" }, { "theta", "rad" }, { "C0", "\342\202\254" },
    { "r", "%" }, { "F", "N" }, { "A", "m^2" }, { 0, 0 } };
static int sim(const char *n, struct ud *u, void *c) { (void)c; for (int i = 0; UN[i][0]; i++) if (!strcmp(UN[i][0], n)) return ud_lee(UN[i][1], u); return -1; }
static int ex(const char *e, char *t, uint32_t cap, int *mono, double *fac, char *err)
{
    struct ud u; f64 f = 0; int r = ud_expr(e, sim, 0, &u, mono, &f, err, 200);
    t[0] = 0; if (r == 1) ud_txt(&u, t, cap);
    *fac = D(f); return r;
}
static const char *g_plan[3], *g_resp; static int g_ip, g_np, g_llam; static char g_pet[30000];
static int falso(const char *sis, const char *pet, char *r, uint32_t cap)
{
    g_llam++; size_t k = strlen(g_pet); if (k + strlen(pet) + 2 < sizeof g_pet) { memcpy(g_pet + k, pet, strlen(pet) + 1); }
    if (sis == PB_SIS_PLAN) { if (g_ip >= g_np) return 0; snprintf(r, cap, "%s", g_plan[g_ip++]); return 1; }
    snprintf(r, cap, "%s", g_resp); return 1;
}
static void guion(const char *a, const char *b, const char *resp) { g_ip = g_np = g_llam = 0; g_pet[0] = 0; if (a) g_plan[g_np++] = a; if (b) g_plan[g_np++] = b; g_resp = resp; }
static struct pb P;

int main(int argc, char **argv)
{
    int verbose = argc > 1;
    /* --- leer unidades --- */
    static const struct { const char *u, *si; const char *k; } L[] = {
        { "m/s^2", "m/s^2", "1" }, { "km/h", "m/s", "0.277777777777778" }, { "N*m", "J", "1" }, { "kg*m^2/s^2", "J", "1" }, { "J/(kg*K)", "m^2/(s^2*K)", "1" },
        { "cm^3", "m^3", "1e-6" }, { "kWh", "J", "3600000" }, { "\302\272C", "K", "1" }, { "%", "sin unidades", "0.01" }, { "\342\202\254", "\342\202\254", "1" },
        { "m/s2", "m/s^2", "1" }, { "kN", "N", "1000" }, { "mm", "m", "0.001" }, { "ms", "s", "0.001" }, { "\302\265s", "s", "1e-6" }, { "N m", "J", "1" },
        { "kg\302\267m/s\302\262", "N", "1" }, { "s\342\201\273\302\271", "1/s", "1" }, { "metros", "m", "1" }, { "hPa", "Pa", "100" }, { "1/s", "1/s", "1" },
        { "g/cm^3", "kg/m^3", "1000" }, { "L", "m^3", "0.001" }, { "mL", "m^3", "1e-6" }, { "min", "s", "60" }, { "h", "s", "3600" }, { "V/m", "kg*m/(s^3*A)", "1" },
        { "\316\251", "\316\251", "1" }, { "kohm", "\316\251", "1000" }, { "W", "W", "1" }, { "eV", "J", "1.602176634e-19" }, { "atm", "Pa", "101325" }, { 0, 0, 0 } };
    for (int i = 0; L[i].u; i++) {
        struct ud u; int r = ud_lee(L[i].u, &u); char t[80]; ud_txt(&u, t, sizeof t);
        CK(r == 0 && !strcmp(t, L[i].si) && cerca(D(u.k), D(f64_parse(L[i].k, 0))), "unidad '%s' -> %d '%s' k=%g (esperaba '%s' k=%s)", L[i].u, r, t, D(u.k), L[i].si, L[i].k);
    }
    static const char *const NO[] = { "", "personas", "m^x", "kg*(m", "m^", 0 };
    for (int i = 0; NO[i]; i++) { struct ud u; CK(ud_lee(NO[i], &u) == -1, "'%s' no es una unidad", NO[i]); }
    CK(ud_factor_de_cambio(f64_parse("3.6", 0)) && ud_factor_de_cambio(f64_div(F64_ONE, f64_parse("3.6", 0))) && ud_factor_de_cambio(f64_parse("0.001", 0)) && !ud_factor_de_cambio(f64_parse("2", 0)) && !ud_factor_de_cambio(f64_parse("0.5", 0)) && !ud_factor_de_cambio(F64_ONE), "factores de cambio");

    /* --- la unidad de una formula --- */
    static const struct { const char *e; int r; const char *u; const char *err; } E[] = {
        { "sqrt(2*h/g)", 1, "s", 0 }, { "g*t", 1, "m/s", 0 }, { "h/g", 1, "s^2", 0 }, { "1/2*m*v^2", 1, "J", 0 }, { "m*g*h", 1, "J", 0 }, { "V/R", 1, "A", 0 },
        { "V*I", 1, "W", 0 }, { "v^2/(2*g)", 1, "m", 0 }, { "F/A", 1, "Pa", 0 }, { "4/3*pi*h^3", 1, "m^3", 0 }, { "vkmh*1000/3600", 1, "m/s", 0 }, { "C0*(1 + r)^10", 1, "\342\202\254", 0 },
        { "h + t", -1, 0, "suma m y s" }, { "dkm + d", -1, 0, "unidades distintas" }, { "dkm*1000 + d", 1, "m", 0 }, { "sin(t)", -1, 0, "aplica sin a una cantidad con unidades (s)" },
        { "sin(alpha)", -1, 0, "grados" }, { "sin(alpha*pi/180)", 1, "sin unidades", 0 }, { "cos(2*alpha*pi/180)", 1, "sin unidades", 0 }, { "sin(theta)", 1, "sin unidades", 0 },
        { "ln(h/d)", 1, "sin unidades", 0 }, { "exp(h)", -1, 0, "aplica exp" }, { "h^t", -1, 0, "exponente tiene unidades" }, { "sqrt(h)", 1, "m^(1/2)", 0 },
        { "x*h", 0, 0, 0 }, { "t + 1", 0, 0, 0 }, { "resuelve(x^2 = h, x)", 0, 0, 0 }, { "max(h, d)", 1, "m", 0 }, { "max(h, t)", -1, 0, "compara m con s" },
        { "abs(v - g*t)", 1, "m/s", 0 }, { "(h + d)/t", 1, "m/s", 0 }, { "5!", 1, "sin unidades", 0 }, { "h!", -1, 0, "factorial" }, { 0, 0, 0, 0 } };
    for (int i = 0; E[i].e; i++) {
        char t[80], err[200]; int mono; double fac;
        int r = ex(E[i].e, t, sizeof t, &mono, &fac, err);
        CK(r == E[i].r && (!E[i].u || !strcmp(t, E[i].u)) && (!E[i].err || strstr(err, E[i].err)), "'%s' -> %d '%s' (%s); esperaba %d '%s' (%s)", E[i].e, r, t, err, E[i].r, E[i].u ? E[i].u : "", E[i].err ? E[i].err : "");
    }
    { char t[80], err[200]; int mono; double fac; ex("vkmh*t", t, sizeof t, &mono, &fac, err); CK(mono && cerca(fac, 1), "vkmh*t: monomio con factor 1"); ex("1/2*m*v^2", t, sizeof t, &mono, &fac, err); CK(mono && cerca(fac, 0.5), "1/2 m v^2: factor 0.5 (%g)", fac); }

    /* --- en el resolutor: la formula que no da la unidad del paso se le devuelve al modelo --- */
    pb_modelo = falso;
    const char *CAIDA = "Se deja caer una piedra desde una altura de 20 m. \302\277Con qu\303\251 velocidad llega al suelo? (g = 9,8 m/s\302\262)";
    const char *mal_dim = "TIPO: F\303\255sica\nDATO: h | altura | 20 | m\nDATO: g | gravedad (constante) | 9.8 | m/s^2\nPASO: t | tiempo | sqrt(2*h/g) | s\nPASO: v | velocidad | h/t^2 | m/s\nCOMPRUEBA: altura | g*t^2/2 = h\n";
    const char *bien = "TIPO: F\303\255sica\nDATO: h | altura | 20 | m\nDATO: g | gravedad (constante) | 9.8 | m/s^2\nPASO: t | tiempo | sqrt(2*h/g) | s\nPASO: v | velocidad | g*t | m/s\nCOMPRUEBA: altura | g*t^2/2 = h\nCOMPRUEBA: energ\303\255a | v^2 = 2*g*h\n";
    guion(mal_dim, bien, "Llega a {v}.");
    CK(pb_resuelve(&P, CAIDA) == 0 && P.rondas == 1 && g_llam == 3 && P.p[1].uest == 1 && P.ud_mal == 0 && P.ud_bien == 4, "dimension mal: se corrige (%d rondas, %d llamadas, uest %d, bien %d, mal %d)", P.rondas, g_llam, P.p[1].uest, P.ud_bien, P.ud_mal);
    guion(mal_dim, bien, "Llega a {v}.");
    { struct pb Q; memset(&Q, 0, sizeof Q); snprintf(Q.enun, sizeof Q.enun, "%s", CAIDA); pb_lee_plan(&Q, mal_dim); char f[2000]; int n = pb_unidades(&Q, f, sizeof f);
      CK(n == 1 && strstr(f, "el PASO 2 (v): con las unidades de los datos la formula da m/s^2, pero el paso dice m/s") && Q.p[1].uest == -1 && Q.p[0].uest == 1, "el fallo dicho al modelo (%d):\n%s", n, f); }
    /* --- el cambio de unidades que falta --- */
    const char *COCHE = "Un coche va a 72 km/h durante 5 minutos. \302\277Qu\303\251 distancia recorre en metros?";
    const char *sin_cambio = "TIPO: F\303\255sica\nDATO: vkmh | velocidad | 72 | km/h\nDATO: tmin | tiempo | 5 | min\nPASO: t | tiempo en s | tmin*60 | s\nPASO: d | distancia | vkmh*t | m\nCOMPRUEBA: x | d/t = vkmh\n";
    const char *con_cambio = "TIPO: F\303\255sica\nDATO: vkmh | velocidad | 72 | km/h\nDATO: tmin | tiempo | 5 | min\nPASO: v | velocidad en m/s | vkmh*1000/3600 | m/s\nPASO: t | tiempo en s | tmin*60 | s\nPASO: d | distancia | v*t | m\nCOMPRUEBA: x | d/v = t\n";
    { struct pb Q; memset(&Q, 0, sizeof Q); snprintf(Q.enun, sizeof Q.enun, "%s", COCHE); pb_lee_plan(&Q, sin_cambio); char f[2000]; int n = pb_unidades(&Q, f, sizeof f);
      CK(n >= 1 && strstr(f, "el PASO 2 (d): un dato esta en otras unidades que las del paso (m): falta el cambio de unidades") && Q.p[0].uest == 1, "falta el cambio (%d):\n%s", n, f); }
    guion(sin_cambio, con_cambio, "Recorre {d}.");
    CK(pb_resuelve(&P, COCHE) == 0 && P.rondas == 1 && !strcmp(P.p[2].res, "6000") && P.ud_mal == 0, "corregido: d = %s (%d rondas, mal %d)", P.p[2].res, P.rondas, P.ud_mal);
    /* --- si despues de decirselo sigue mal: se calcula igual y se avisa --- */
    guion(sin_cambio, sin_cambio, "Recorre {d}.");
    CK(pb_resuelve(&P, COCHE) == 0 && P.fase == PB_HECHO && P.rondas == 1 && P.p[1].uest == -1 && strstr(P.aviso, "Las unidades no cuadran en"), "sigue mal: se avisa sin bloquear (%d, %d, %s)", P.fase, P.p[1].uest, P.aviso);
    static char md[60000]; pb_cuaderno(&P, md, sizeof md);
    CK(strstr(md, "**Unidades:** \303\227 falta pasar a las unidades del paso (m)") && strstr(md, "**no cuadran en"), "el cuaderno lo dice");
    if (verbose) printf("%s\n", md);
    /* --- angulos en grados --- */
    {
        const char *rampa = "TIPO: F\303\255sica - plano inclinado\nDATO: m | masa | 2 | kg\nDATO: g | gravedad (constante) | 9.8 | m/s^2\nDATO: alpha | inclinaci\303\263n | 30 | \302\272\n"
                            "PASO: F | fuerza a lo largo del plano | m*g*sin(alpha) | N\n";
        const char *rampa2 = "TIPO: F\303\255sica - plano inclinado\nDATO: m | masa | 2 | kg\nDATO: g | gravedad (constante) | 9.8 | m/s^2\nDATO: alpha | inclinaci\303\263n | 30 | \302\272\n"
                             "PASO: F | fuerza a lo largo del plano | m*g*sin(alpha*pi/180) | N\nCOMPRUEBA: la mitad del peso | F = m*g/2\n";
        guion(rampa, rampa2, "La fuerza es {F}.");
        CK(pb_resuelve(&P, "Un bloque de 2 kg est\303\241 en un plano inclinado 30\302\272. \302\277Qu\303\251 fuerza lo empuja hacia abajo? (g = 9,8 m/s\302\262)") == 0 && P.rondas == 1 && !strcmp(P.p[0].res, "49/5") && strstr(g_pet, "radianes"),
           "grados: se corrige (F = %s, %d rondas)", P.p[0].res, P.rondas);
    }
    /* --- problemas sin unidades (matematicas): nada que comprobar, nada que avisar --- */
    guion("TIPO: Matem\303\241ticas\nDATO: S | suma | 10 |\nDATO: D | diferencia | 2 |\nPASO: x, y | los n\303\272meros | resuelve([x + y = S, x - y = D], [x, y]) |\nCOMPRUEBA: suma | x + y = S\n", 0, "Son {x} y {y}.");
    CK(pb_resuelve(&P, "La suma de dos n\303\272meros es 10 y su diferencia es 2.") == 0 && P.rondas == 0 && P.ud_mal == 0 && !strstr(P.aviso, "unidades"), "sin unidades: nada");
    printf("test_unidades_466: %d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
