/* SOMA_374_PRUEBAS_RAPIDAS: el motor matematico no se queda colgado: limite de tiempo (se abandona el calculo y el siguiente va bien),
 * enteros enormes sin agotar la memoria (factorial y combinaciones con arbol de productos, Fibonacci por duplicacion) y, si un
 * entero no cabe en pantalla, cuantas cifras tiene y como empieza. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "mate.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
static int fallos, n;
static struct mate_res r;
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static void caso(const char *orden, const char *esp_txt, const char *esp_err, double max_ms)
{
    double t0 = ms(); mate_evalua(0, orden, &r); double dt = ms() - t0; ++n;
    int bien = 1;
    if (esp_txt && (!r.ok || strcmp(r.txt, esp_txt))) bien = 0;
    if (esp_err && (r.ok || !strstr(r.err, esp_err))) bien = 0;
    if (dt > max_ms) bien = 0;
    if (!bien) { ++fallos; printf("FALLO: %s -> ok=%d '%s' / '%s' (%.0f ms, maximo %.0f)\n", orden, r.ok, r.txt, r.err, dt, max_ms); }
}
int main(void)
{
    /* enteros enormes */
    caso("fib(1000000) mod 1000000007", "918091266", 0, 8000);
    caso("comb(100000, 50000) mod 1000003", "781911", 0, 8000);
    caso("factorial(20000)", 0, "entero de 77338 cifras", 8000);
    { ++n; if (strcmp(r.aprox, "1.819206320230345e+77337")) { ++fallos; printf("FALLO: cabeza de 20000! = %s\n", r.aprox); } }
    caso("-(3^200000)", 0, "entero de 95425 cifras", 8000);
    ++n; if (strcmp(r.aprox, "-1.782148676812318e+95424")) { ++fallos; printf("FALLO: cabeza de -3^200000 = %s\n", r.aprox); }
    caso("factorial(400) / factorial(398)", "159600", 0, 3000);
    caso("fib(300)", "222232244629420445529739893461909967206666939096499764990979600", 0, 3000);
    /* limite de tiempo */
    mate_limite_ms = 40;                                               /* SOMA_1006: eran 300; con las funciones de fdlibm le da tiempo a acabar */
    caso("integra(sin(x^x)*cos(x^3)*e^(sin(x)), x, 0, 60)", 0, "tarda demasiado", 1500);
    caso("sumatorio(sin(k)/k^1.01, k, 1, inf) + integra(x^x^x, x, 0, 3) + resuelve(x^x^x = 7.3)", 0, "tarda demasiado", 2500);
    /* tras abandonar, el motor queda bien */
    caso("2+2", "4", 0, 300);
    caso("integra(x*e^x, x)", "x*e^x - e^x + C", 0, 1000);
    mate_limite_ms = 20000;
    caso("deriva(x^3*sin(x), x)", "x^3*cos(x) + 3*x^2*sin(x)", 0, 2000);
    printf("motor sin colgarse: %d/%d bien\n", n - fallos, n);
    return fallos ? 1 : 0;
}
