/* SOMA_373_MATEMATICO: la hoja y el motor matematico comparten calculo: MATE() en las celdas y las funciones de la hoja
 * (PAGO, VNA...) desde el motor. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hoja_core.h"
#include "mate.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
static int fallos = 0, n = 0;
#define CK(c, m) do { ++n; if (!(c)) { ++fallos; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static struct hj_libro L;
static char b[4096];
static const char *ver(const char *dir) { uint32_t f, c; hj_lee_dir(dir, &f, &c); hj_texto_ver(&L, 0, f, c, b, sizeof b); return b; }
static void esc(const char *dir, const char *t) { uint32_t f, c; hj_lee_dir(dir, &f, &c); int e; hj_escribe(&L, 0, f, c, t, &e); }
#define VER(d, esp) do { const char *_v = ver(d); ++n; if (strcmp(_v, esp)) { ++fallos; printf("FALLO %d: %s = '%s' (esperaba '%s')\n", __LINE__, d, _v, esp); } } while (0)
static void calc(const char *orden, const char *esp)
{
    char o[4096]; mate_calcula(orden, o, sizeof o); ++n;
    if (strcmp(o, esp)) { ++fallos; printf("FALLO: %s = '%s' (esperaba '%s')\n", orden, o, esp); }
}

int main(void)
{
    CK(hj_libro_nuevo(&L) == 0, "libro");
    CK(hj_funcion_existe("MATE"), "MATE es una funcion de la hoja");
    esc("A1", "3"); esc("A2", "0,5");
    esc("B1", "=MATE(\"2+2\")");
    esc("B2", "=MATE(\"x^2+1\"; A1)");
    esc("B3", "=MATE(\"deriva(x^3*sin(x))\")");
    esc("B4", "=MATE(\"integra(x^2; x; 0; 3)\")");
    esc("B5", "=MATE(\"resuelve(x^2-5x+6=0)\")");
    esc("B6", "=MATE(\"1/3+1/6\")");
    esc("B7", "=MATE(\"x*y\"; A1; A2)");
    esc("B8", "=MATE(\"sqrt(2)\")*MATE(\"sqrt(2)\")");
    esc("B9", "=MATE(\"1/0\")");
    esc("B10", "=MATE(\"factoriza(360)\")");
    esc("B11", "=MATE(\"det([[1;2];[3;4]])\")");
    esc("B12", "=SUMA(B1:B2)+MATE(\"30!/29!\")");
    esc("B13", "=MATE(\"limite(sin(x)/x; x; 0)\")");
    esc("B14", "=MATE(\"PAGO(0.05/12; 360; -100000)\")");
    hj_recalcula(&L);
    VER("B1", "4");
    VER("B2", "10");
    VER("B3", "x^3*cos(x) + 3*x^2*sin(x)");
    VER("B4", "9");
    VER("B5", "[x = 2, x = 3]");
    VER("B6", "0,5");
    VER("B7", "1,5");
    VER("B8", "2");
    VER("B9", "#\xC2\xA1VALOR!");
    VER("B10", "2^3 * 3^2 * 5");
    VER("B11", "-2");
    VER("B12", "44");
    VER("B13", "1");
    VER("B14", "#\xC2\xA1VALOR!");           /* desde la hoja no se vuelve a entrar en la hoja */
    /* al reves: el motor usa las funciones de la hoja (las mismas cuentas que Excel) */
    calc("PAGO(0.05/12, 360, -100000)", "536.82162301214");      /* SOMA_1006: 1 + 0.05/12 ya va redondeado; la potencia, exacta (era ...138) */
    calc("redondea(PAGO(0.05/12, 360, -100000), 2)", "536.82");
    calc("VNA(0.1, 100, 200, 300)", "481.592787377911");
    calc("excel(\"SUMA(1;2;3)*2\")", "12");
    calc("excel(\"MAYUSC(\"\"hola\"\")\")", "HOLA");
    calc("excel(\"1/0\")", "error: la hoja devuelve #DIV/0!");
    calc("TIR([-100, 30, 40, 50])", "0.0889633946933446");
    calc("DESVEST(2, 4, 4, 4, 5, 5, 7, 9)", "2.1380899352994");
    calc("PROMEDIO([1, 2, 3, 4])", "2.5");
    calc("SUMAPRODUCTO([1, 2, 3], [4, 5, 6])", "32");
    calc("MEDIANA([[3, 1], [2, 8]])", "2.5");
    hj_libro_libera(&L);
    printf("hoja + motor matematico: %d/%d bien\n", n - fallos, n);
    return fallos ? 1 : 0;
}
