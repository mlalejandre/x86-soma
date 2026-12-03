/* SOMA_465_PROBLEMAS_MAQUETA: graficas y figuras del resolutor de problemas (con los simbolos y resultados del problema) y el
 * documento LaTeX para el Maquetador, que se maqueta con el motor de SOMA (tex.c) sin construcciones desconocidas.
 *   ./build/tests/test_problema_465 [-v] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mate.h"
#include "mate_tex.h"
#include "problema.h"
#include "tex.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
void thread_sleep(uint32_t ms) { (void)ms; }
struct tcb; typedef void (*thread_func_t)(void *);
struct tcb *thread_create(const char *name, thread_func_t f, void *a) { (void)name; f(a); return (struct tcb *)1; }

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static const char *g_plan, *g_resp;
static int falso(const char *sis, const char *pet, char *r, uint32_t cap) { (void)pet; snprintf(r, cap, "%s", sis == PB_SIS_PLAN ? g_plan : g_resp); return 1; }
static struct pb P;
static double d(f64 v) { double x; memcpy(&x, &v, 8); return x; }

/* el motor LaTeX con medidas falsas: 0.5 em por letra */
static int mw(const char *s, int n, int px, int st, void *u) { (void)s; (void)st; (void)u; return n * px / 2; }
static int ma(int px, void *u) { (void)u; return px * 8 / 10; }
static int mdd(int px, void *u) { (void)u; return px / 4; }
static int mi(const char *p, int *w, int *h, void *u) { (void)p; (void)u; *w = 480; *h = 270; return 0; }
static const char *imagen(int i, void *u) { (void)u; static char b[4][40]; snprintf(b[i & 3], sizeof b[0], "fig%d.png", i + 1); return b[i & 3]; }

int main(int argc, char **argv)
{
    int verbose = argc > 1;
    pb_modelo = falso;
    /* --- caida libre con la grafica de la altura frente al tiempo (hasta t, que calcula la calculadora) --- */
    g_plan = "TIPO: F\303\255sica\nDATO: h | altura | 20 | m\nDATO: g | gravedad (constante) | 9.8 | m/s^2\nPASO: t | tiempo | sqrt(2*h/g) | s\n"
             "COMPRUEBA: altura | g*t^2/2 = h\nGRAFICA: y = h - g*x^2/2 | 0 | t | altura de la piedra (m) frente al tiempo (s)\nGRAFICA: 1/x | -1 | 1 | con una asintota\n"
             "GRAFICA: sqrt(x) | -5 | -1 | sin valores\n";
    g_resp = "Tarda {t}.";
    CK(pb_resuelve(&P, "Se deja caer una piedra desde una altura de 20 m. \302\277Cu\303\241nto tarda?") == 0 && P.ng == 3, "resuelto, %d graficas (%s)", P.ng, P.err);
    CK(P.g[0].ok && !strcmp(P.g[0].f, "h - g*x^2/2") && d(P.g[0].a) == 0 && d(P.g[0].b) > 2.02 && d(P.g[0].b) < 2.03, "la grafica usa h, g y t: [%g, %g]", d(P.g[0].a), d(P.g[0].b));
    CK(d(P.g[0].ys[0]) == 20 && d(P.g[0].ys[PB_NS - 1]) > -1e-9 && d(P.g[0].ys[PB_NS - 1]) < 1e-9, "empieza en 20 y acaba en 0 (%g, %g)", d(P.g[0].ys[0]), d(P.g[0].ys[PB_NS - 1]));
    CK(d(P.g[0].y0) < 0 && d(P.g[0].y1) > 20, "rango con margen [%g, %g]", d(P.g[0].y0), d(P.g[0].y1));
    CK(P.g[1].ok, "1/x tiene un hueco en 0 pero se dibuja");
    CK(!P.g[2].ok && strstr(P.g[2].err, "no esta definida"), "sqrt(x) con x < 0: no: %s", P.g[2].err);
    static char md[60000];
    pb_cuaderno(&P, md, sizeof md);
    CK(strstr(md, "](pbfig:g0)") && strstr(md, "](pbfig:g1)") && !strstr(md, "pbfig:g2") && strstr(md, "*$y = h - \\frac{g\\,x^{2}}{2}$"), "el cuaderno con sus graficas:\n%.400s", strstr(md, "La calculadora lo dibuja") ? strstr(md, "La calculadora lo dibuja") : md);
    pb_cuaderno_ex(&P, md, sizeof md, 0);
    CK(!strstr(md, "pbfig"), "sin imagenes para copiar");

    /* --- geometria: el triangulo con sus lados calculados, un circulo y un segmento --- */
    g_plan = "TIPO: Geometr\303\255a\nDATO: a | un cateto | 3 | cm\nDATO: b | el otro cateto | 4 | cm\nDATO: r | radio | 2 | cm\n"
             "PASO: c | hipotenusa (Pit\303\241goras) | sqrt(a^2 + b^2) | cm\nPASO: S | \303\241rea | a*b/2 | cm^2\nCOMPRUEBA: Pit\303\241goras | c^2 = a^2 + b^2\n"
             "FIGURA: pol\303\255gono | A(0, 0), B(a, 0), C(0, b) | el tri\303\241ngulo rect\303\241ngulo\nFIGURA: c\303\255rculo | O(0, 0), r | circunferencia de radio r\n"
             "FIGURA: segmento | P(0, 0), Q(c, 0) | la hipotenusa tumbada\nFIGURA: pol\303\255gono | A(0, 0), B(w, 0) | mal\n";
    g_resp = "La hipotenusa mide {c} y el \303\241rea es {S}.";
    CK(pb_resuelve(&P, "Un tri\303\241ngulo rect\303\241ngulo tiene catetos de 3 y 4 cm, y hay un c\303\255rculo de 2 cm de radio. Calcula la hipotenusa y el \303\241rea.") == 0 && P.nfg == 4, "geometria: %d figuras (%s)", P.nfg, P.err);
    CK(P.fg[0].ok && P.fg[0].tipo == PB_FIG_POLIGONO && P.fg[0].n == 3 && d(P.fg[0].x[1]) == 3 && d(P.fg[0].y[2]) == 4 && !strcmp(P.fg[0].et[2], "C"), "triangulo (%d puntos, B.x %g, C.y %g)", P.fg[0].n, d(P.fg[0].x[1]), d(P.fg[0].y[2]));
    CK(P.fg[1].ok && P.fg[1].tipo == PB_FIG_CIRCULO && d(P.fg[1].r) == 2 && !strcmp(P.fg[1].et[0], "O"), "circulo de radio %g", d(P.fg[1].r));
    CK(P.fg[2].ok && P.fg[2].tipo == PB_FIG_SEGMENTO && d(P.fg[2].x[1]) == 5, "segmento hasta c = %g", d(P.fg[2].x[1]));
    CK(!P.fg[3].ok && P.fg[3].err[0], "w no existe: %s", P.fg[3].err);
    CK(strstr(P.resp, "**5 cm**") && strstr(P.resp, "**6 cm\302\262**"), "respuesta: %s", P.resp);

    /* --- el documento LaTeX: con sus imagenes y maquetable por el motor de SOMA --- */
    static char tx[96 * 1024];
    uint32_t n = pb_latex(&P, tx, sizeof tx, imagen, 0);
    CK(n > 1000 && strstr(tx, "\\documentclass{article}") && strstr(tx, "\\end{document}"), "documento (%u bytes)", n);
    CK(strstr(tx, "\\section*{2. Datos del enunciado}") && strstr(tx, "\\begin{tabular}{|c|l|r|}") && strstr(tx, "$a$ & un cateto & $3\\ \\mathrm{cm}$ \\\\"), "tabla de datos");
    CK(strstr(tx, "\\[ c = \\sqrt{a^{2} + b^{2}} = \\sqrt{3^{2} + 4^{2}} = 5\\ \\mathrm{cm} \\]"), "el paso con la sustitucion:\n%s", tx);
    CK(strstr(tx, "\\includegraphics[width=0.8\\textwidth]{fig1.png}") && strstr(tx, "\\caption{el tri\303\241ngulo rect\303\241ngulo}"), "las figuras");
    CK(strstr(tx, "\\textbf{se cumple}") && strstr(tx, "\\begin{quote}\nLa hipotenusa mide \\textbf{5 cm}"), "comprobacion y respuesta con negrita");
    {
        static struct tex_op ops[20000]; static char pool[400000];
        struct tex_metrics m = { mw, ma, mdd, mi, 0 };
        struct tex_out o; memset(&o, 0, sizeof o); o.ops = ops; o.cap = 20000; o.pool = pool; o.poolcap = sizeof pool;
        int r = tex_typeset(tx, n, 800, 15, &m, &o);
        int imgs = 0; for (int i = 0; i < o.nops; i++) if (ops[i].type == TOP_IMAGE) imgs++;
        CK(r == 0 && o.errors == 0 && o.height > 1500 && imgs == 3 && !strstr(tx, "fig4.png") && !strcmp(o.title, "Problema resuelto paso a paso"), "tex.c lo maqueta: r %d, %d errores, alto %d, %d imagenes, titulo '%s'", r, o.errors, o.height, imgs, o.title);
        if (o.errors || verbose) printf("%s\n", tx);
    }
    /* la caida libre tambien (con decimales aproximados y valor exacto) */
    g_plan = "TIPO: F\303\255sica\nDATO: h | altura | 20 | m\nDATO: g | gravedad (constante) | 9.8 | m/s^2\nPASO: t | tiempo | sqrt(2*h/g) | s\nPASO: v | velocidad | g*t | m/s\nCOMPRUEBA: altura | g*t^2/2 = h\n";
    g_resp = "Tarda {t} y llega a {v} (exacto: {v:exacto}).";
    CK(pb_resuelve(&P, "Se deja caer una piedra desde una altura de 20 m.") == 0 && strstr(P.resp, "$14\\sqrt{2} \\approx 19{,}8\\ \\mathrm{m/s}$"), "{v:exacto}: %s", P.resp);
    n = pb_latex(&P, tx, sizeof tx, 0, 0);
    CK(strstr(tx, "\\approx 19{,}8\\ \\mathrm{m/s} \\]\n(Valor exacto: $14\\sqrt{2}$.)") && !strstr(tx, "includegraphics"), "aproximado y exacto:\n%s", tx);
    {
        static struct tex_op ops[20000]; static char pool[400000];
        struct tex_metrics m = { mw, ma, mdd, mi, 0 };
        struct tex_out o; memset(&o, 0, sizeof o); o.ops = ops; o.cap = 20000; o.pool = pool; o.poolcap = sizeof pool;
        CK(tex_typeset(tx, n, 800, 15, &m, &o) == 0 && o.errors == 0, "sin errores (%d)", o.errors);
    }
    { static char t[64]; CK(pb_latex(&P, t, sizeof t, 0, 0) == 0, "no cabe: 0"); }
    printf("test_problema_465: %d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
