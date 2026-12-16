/* SOMA_847_ENTEROS_53: las operaciones con enteros grandes (hasta 2^53) por el camino rapido tienen que dar lo mismo que V8.
 * 148 valores (alrededor de 2^29..2^60, negativos, ceros con signo, fracciones, infinitos, NaN, marcas de tiempo) combinados de
 * dos en dos con los 19 operadores binarios de numeros: 416 176 resultados, comparados por su huella con los de node
 * (tests/gen_enteros_847.py). Con -v dice que operador falla. */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web_js.h"

void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 1000; }
void web_yield(void) {}
uint32_t web_stack_left(void) { return 1024u * 1024u; }
int g_jsco_off;
static void jlog(void *ud, int level, const char *msg) { (void)ud; if (level >= 2) printf("  [js] %s\n", msg); }
static void dirty(void *ud, int v) { (void)ud; (void)v; }
#include "enteros_847_casos.h"

int main(void)
{
    const char *html = "<!doctype html><html><body></body></html>";
    struct wjs_host h = {0}; h.log = jlog; h.dirty = dirty; h.url = "https://example.org";
    struct wdoc *d = wd_new(); wd_parse(d, html, (uint32_t)strlen(html));
    struct wjs *j = wjs_new(d, &h);
    static char out[1 << 20];
    if (wjs_eval_str(j, JS, out, sizeof out)) { printf("FAIL: no corre\n"); return 1; }
    int mal = 0;
    for (int k = 0; k < NOPS; k++) {
        char q[32]; snprintf(q, sizeof q, "R(%d)", k);
        out[0] = 0; wjs_eval_str(j, q, out, sizeof out);
        uint64_t hh = 1469598103934665603ull; for (const char *c = out; *c; c++) { hh ^= (uint8_t)*c; hh *= 1099511628211ull; }
        if (hh != ESP[k]) { mal++; printf("FAIL: operador %s distinto de V8\n", OPN[k]); }
    }
    printf("test_enteros_847: %d operadores x %d x %d valores, %d distintos de V8\n", NOPS, NVALS, NVALS, mal);
    wjs_free(j); wd_free(d);
    return mal ? 1 : 0;
}
