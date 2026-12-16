/* SOMA_839_WASM_SIMD: pruebas en el anfitrion de SIMD de WebAssembly (v128, las 236 ordenes 0xFD de SIMD fijo). Con ASan/UBSan.
 *
 * tests/gen_wasm_839.py hace un modulo con una funcion por orden (y por carril, en las que lo llevan), lo ejecuta en Node (V8)
 * con 48 entradas por orden (al azar y valores limite: NaN, infinitos, -0, desbordes de cada tamano de carril) y guarda un
 * resumen de cada orden. Aqui se ejecuta el mismo JS en SOMA y se compara orden por orden. Ademas: un segundo modulo con v128 en
 * locales, globales, bloques, select, llamadas y excepciones, v128 hacia JS (TypeError) y modulos que no deben compilar
 * (SIMD relajado, carril fuera de rango). */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web_js.h"

void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
static uint64_t g_now = 10000; static int g_corre;
uint64_t web_now_ms(void) { static uint32_t k; if (g_corre && !(++k & 63)) g_now += 1; return g_now; }
void web_yield(void) {}
uint32_t web_stack_left(void) { return 1024u * 1024u; }
int g_jsco_off;
extern int g_ju16_off, g_jbin_off;
static void jlog(void *ud, int level, const char *msg) { (void)ud; (void)level; (void)msg; }
static void dirty(void *ud, int v) { (void)ud; (void)v; }

#include "web_wasm_839_casos.h"

/* modulos SIMD estropeados: compilar, instanciar y llamar a todo tiene que acabar en un resultado o una excepcion, nunca en un fallo
 * de memoria (ASan) */
static int fuzz(void)
{
    const char *html = "<!doctype html><html><body></body></html>";
    struct wjs_host h = {0}; h.log = jlog; h.dirty = dirty; h.url = "https://example.org";
    extern uint32_t g_wa_fuel; int hechos = 0; g_corre = 1; g_wa_fuel = 200000;
    for (int lote = 0; lote < 60; lote++) {
        struct wdoc *d = wd_new(); wd_parse(d, html, (uint32_t)strlen(html));
        struct wjs *j = wjs_new(d, &h); static char out[256]; char src[900];
        (void)wjs_eval_str(j, PRE, out, sizeof out);
        snprintf(src, sizeof src, "var M0=lote%%2?SIMD2:SIMD,s=%d,n=0;function r(){s=(s*1103515245+12345)&0x7fffffff;return s}"
            "for(var k=0;k<5;k++){var b=M0.slice();var c=1+r()%%4;for(var q=0;q<c;q++)b[8+r()%%(b.length-8)]=r()&255;"
            "try{var i=new WebAssembly.Instance(new WebAssembly.Module(b));"
            "for(var x in i.exports){var f=i.exports[x];if(typeof f==='function'){try{f()}catch(e){}}}}catch(e){}n++}n", lote * 7919 + 5);
        char pre[40]; snprintf(pre, sizeof pre, "var lote=%d;", lote); (void)wjs_eval_str(j, pre, out, sizeof out);
        int rc = wjs_eval_str(j, src, out, sizeof out); if (rc == 0 && !strcmp(out, "5")) hechos += 5; else if (getenv("FUZZ_VER")) printf("lote %d: rc=%d [%s]\n", lote, rc, out);
        wjs_free(j); wd_free(d);
    }
    g_corre = 0; g_wa_fuel = 0;
    return hechos;
}
int main(void)
{
    g_ju16_off = 0; g_jbin_off = 0;
    const char *html = "<!doctype html><html><body></body></html>";
    struct wjs_host h = {0}; h.log = jlog; h.dirty = dirty; h.url = "https://example.org";
    struct wdoc *d = wd_new(); wd_parse(d, html, (uint32_t)strlen(html));
    struct wjs *j = wjs_new(d, &h);
    static char out[8192];
    int rc = wjs_eval_str(j, PRE, out, sizeof out);
    if (rc == 0) rc = wjs_eval_str(j, JS, out, sizeof out);
    if (rc != 0) { printf("FAIL: el JS de la prueba no corre: rc=%d [%.500s]\n", rc, out); return 1; }
    int n = (int)(sizeof ESPERADO / sizeof ESPERADO[0]), fail = 0;
    for (int i = 0; i < n; i++) {
        char q[200]; snprintf(q, sizeof q, "%s(RES['%s'])", strcmp(ESPERADO[i][0], "err") ? "String" : "(function(a){return a.join()})", ESPERADO[i][0]);
        rc = wjs_eval_str(j, q, out, sizeof out);
        if (rc != 0 || strcmp(out, ESPERADO[i][1])) { fail++; printf("FAIL %s: esperado [%s] obtenido [%.300s] rc=%d\n", ESPERADO[i][0], ESPERADO[i][1], out, rc); }
    }
    wjs_free(j); wd_free(d);
    int fz = fuzz(); if (fz < 250) { printf("FAIL fuzz: solo %d de 300 modulos estropeados acabaron bien\n", fz); fail++; }
    if (fail) { printf("test_web_wasm_839: %d fallos\n", fail); return 1; }
    printf("test_web_wasm_839: %d ordenes SIMD iguales que V8 (48 entradas cada una) + v128 en locales/globales/bloques/excepciones + errores + %d modulos estropeados sin fallos\n", n - 2, fz);
    return 0;
}
