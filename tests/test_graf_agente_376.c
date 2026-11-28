/* SOMA_376_GRAFICAS: "dibuja x^2 - 4" desde el orbe: que frases son una grafica (y cuales no), la orden que se arma para el motor,
 * que la respuesta lleva el analisis exacto y que se abre la Calculadora con esa grafica. Sin modelo. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mate.h"
#include "matematico.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
void *kmalloc(unsigned long n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
void kprint(const char *s) { (void)s; }
int llm_chat_json(const char *prompt, char *reply, uint32_t max, uint32_t ms) { (void)prompt; (void)reply; (void)max; (void)ms; return 0; }
int llm_json_get(const char *json, const char *key, char *out, uint32_t max) { (void)json; (void)key; (void)out; (void)max; return 0; }
static char abierta[2048]; static int aperturas;
static void abre_calc(const char *expr) { snprintf(abierta, sizeof abierta, "%s", expr); aperturas++; }

static int fallos, n;
#define CK(c, ...) do { ++n; if (!(c)) { ++fallos; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)
static const char *const SI[][2] = {
    { "dibuja x^2 - 4", "grafica(x^2 - 4)" },
    { "Dibuja x^2-4", "grafica(x^2-4)" },
    { "dib\xC3\xBAjame la gr\xC3\xA1" "fica de y = x^3 - 3x", "grafica(x^3 - 3x)" },
    { "representa la funci\xC3\xB3n sin(x)/x", "grafica(sin(x)/x)" },
    { "soma, \xC2\xBFme dibujas...", "" },
    { "grafica sin(x) y cos(x)", "grafica([sin(x), cos(x)])" },
    { "dibuja x^3 - 3x entre -3 y 3", "grafica(x^3 - 3x, x, -3, 3)" },
    { "traza 1/x desde -5 hasta 5", "grafica(1/x, x, -5, 5)" },
    { "dibuja x al cuadrado menos 4", "grafica(x^2 - 4)" },
    { "pinta la par\xC3\xA1" "bola y = 2x^2 + 1", "grafica(2x^2 + 1)" },
    { "hazme la gr\xC3\xA1" "fica de e^(-x^2)", "grafica(e^(-x^2))" },
    { "dibuja el seno de x", "" },
    { "dibuja seno de x", "grafica(sin(x))" } };
static const char *const NO[] = { "dibuja un gato", "dibuja una casa con un \xC3\xA1rbol", "pinta el sal\xC3\xB3n de azul", "abre paint", "dibuja 2+2",
    "cu\xC3\xA1nto es 2+2", "deriva x^2", "representa a Espa\xC3\xB1" "a en el mundial", "traza una ruta a Madrid", 0 };
int main(void)
{
    matematico_pon_abre_calculadora(abre_calc);
    for (unsigned i = 0; i < sizeof SI / sizeof SI[0]; ++i) {
        char o[512] = ""; int v = matematico_grafica(SI[i][0], o, sizeof o);
        if (!SI[i][1][0]) { CK(!v, "no deberia ser grafica: %s -> %s", SI[i][0], o); continue; }
        CK(v && !strcmp(o, SI[i][1]), "%s -> %s (esperaba %s)", SI[i][0], v ? o : "nada", SI[i][1]);
    }
    for (int i = 0; NO[i]; ++i) { char o[512] = ""; int v = matematico_grafica(NO[i], o, sizeof o); CK(!v, "no es una grafica: %s -> %s", NO[i], o); }
    /* van al matematico (antes "dibuja" lo excluia: era de Paint) */
    CK(matematico_should_handle("dibuja x^2 - 4"), "dibuja x^2-4 va al matematico");
    CK(!matematico_should_handle("dibuja un gato"), "dibuja un gato no");
    /* la respuesta: el analisis exacto y la Calculadora abierta con la grafica */
    char out[4096];
    CK(matematico_directo("dibuja x^2 - 4", out, sizeof out), "responde sin modelo");
    CK(strstr(out, "corta el eje X en x = -2 y x = 2") && strstr(out, "m\xC3\xADnimo en (0, -4)") && strstr(out, "Calculadora"), "analisis: %s", out);
    CK(aperturas == 1 && !strcmp(abierta, "grafica(x^2 - 4)"), "abre la Calculadora con la grafica: %s", abierta);
    CK(matematico_directo("dibuja x^3 - 3x entre -3 y 3", out, sizeof out) && strstr(out, "m\xC3\xA1ximo en (-1, 2)") && strstr(out, "[-3, 3]"), "con intervalo: %s", out);
    CK(matematico_directo("representa tan(x)", out, sizeof out) && strstr(out, "as\xC3\xADntotas verticales"), "tan: %s", out);
    CK(matematico_directo("dibuja ln(x)", out, sizeof out) && strstr(out, "as\xC3\xADntota vertical en x = 0") && strstr(out, "x > 0"), "ln: %s", out);
    /* el motor: analisis y muestreo */
    { static const char *const M[][2] = {
        { "grafica(1/x)", "as\xC3\xADntota vertical en x = 0; tiende a 0 cuando x \xE2\x86\x92 +\xE2\x88\x9E" },
        { "grafica(sqrt(4 - x^2))", "corta el eje X en x = -2 y x = 2; corta el eje Y en y = 2; m\xC3\xA1ximo en (0, 2); solo est\xC3\xA1 definida entre x = -2 y x = 2" },
        { "grafica(x^4 - 5x^2 + 4)", "m\xC3\xADnimos en (-sqrt(10)/2, -9/4) y (sqrt(10)/2, -9/4)" },
        { "grafica(1/(x^2 - 1))", "as\xC3\xADntotas verticales en x = -1 y x = 1" },
        { "grafica(sin(x), x, -pi, pi)", "y = sin(x) en [-pi, pi]: corta el eje X en x = 0" },
        { "grafica(abs(x))", "corta el eje X en x = 0; corta el eje Y en y = 0; m\xC3\xADnimo en (0, 0)" },
        { "grafica(x*y)", "error: la funcion tiene otra letra ademas de x: y" },
        { "grafica(x^2, x, 3, 1)", "error: el intervalo debe ir de menor a mayor" } };
      for (unsigned i = 0; i < sizeof M / sizeof M[0]; i++) { mate_calcula(M[i][0], out, sizeof out); CK(strstr(out, M[i][1]) != 0, "%s -> %s", M[i][0], out); } }
    { f64 ys[5]; char e[100]; int r = mate_muestrea(0, "x^2 - 4", "x", f64_parse("-2", 0), f64_parse("2", 0), 5, ys, 1, e, sizeof e);
      CK(!r && f64_eq(ys[0], 0) && f64_eq(ys[2], f64_parse("-4", 0)) && f64_eq(ys[3], f64_parse("-3", 0)), "muestreo de x^2 - 4");
      r = mate_muestrea(0, "ln(x)", "x", f64_parse("-1", 0), f64_parse("1", 0), 3, ys, 1, e, sizeof e);
      CK(!r && f64_is_nan(ys[0]) && f64_is_nan(ys[1]) && f64_eq(ys[2], 0), "ln(x): NaN donde no esta definida");
      r = mate_muestrea(0, "x +* 2", "x", 0, f64_parse("1", 0), 3, ys, 1, e, sizeof e); CK(r == -1 && e[0], "error de sintaxis al muestrear"); }
    printf("%s  graficas desde el orbe (376): %d comprobaciones, %d fallos\n", fallos ? "FALLO" : "ok", n, fallos);
    return fallos != 0;
}
