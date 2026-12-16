/* SOMA_838_WASM_EXCEPCIONES: pruebas en el anfitrion de las excepciones de WebAssembly (web_js_wasm.c y el prelude). Con ASan/UBSan.
 *
 * Los modulos y lo esperado salen de tests/gen_wasm_838.py, que los ensambla y los ejecuta en Node (V8):
 *   A: try/catch/catch_all/delegate/rethrow (la propuesta antigua, la que emiten hoy clang y Emscripten), excepciones entre
 *      funciones y a 50 llamadas de profundidad, la de JS atrapada con catch_all, una trampa que no se atrapa, etiquetas
 *      importadas de JS, WebAssembly.Tag y WebAssembly.Exception (getArg, is, instanceof), LinkError por etiqueta distinta.
 *   B: try_table con catch, catch_all, catch_all_ref y throw_ref (exnref), saltos a un loop y al bloque de la funcion.
 *   C: modulos mal formados (CompileError) y validate.
 * Ademas: lo mismo 300 veces en la misma instancia (la pila de etiquetas y de valores tiene que quedar igual) y un fuzz con
 * los bytes de A estropeados. */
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

struct tc { const char *src, *post, *exp; };
#include "web_wasm_838_casos.h"

static int run(const struct tc *t, int n, const char *name)
{
    const char *html = "<!doctype html><html><body></body></html>";
    struct wjs_host h = {0}; h.log = jlog; h.dirty = dirty; h.url = "https://example.org";
    int fail = 0;
    for (int i = 0; i < n; i++) {
        struct wdoc *d = wd_new(); wd_parse(d, html, (uint32_t)strlen(html));
        struct wjs *j = wjs_new(d, &h); char out[4096] = "";
        (void)wjs_eval_str(j, MOD_A, out, sizeof out); (void)wjs_eval_str(j, MOD_B, out, sizeof out);
        int rc = wjs_eval_str(j, t[i].src, out, sizeof out);
        if (rc != 0 || strcmp(out, t[i].exp)) { fail++; printf("FAIL %s #%d: %.200s\n   esperado [%s] obtenido [%.600s] rc=%d\n", name, i, t[i].src + (strlen(t[i].src) > 400 ? strlen(t[i].src) - 200 : 0), t[i].exp, out, rc); }
        wjs_free(j); wd_free(d);
    }
    return fail;
}
static const struct tc MUCHAS[] = {
    { PRE_A "var ok=0;for(var k=0;k<300;k++){var v=e.basico(k)+e.anidado(k)+e.relanza(k)+e.delega(k)+e.delegab(k)+e.profundo(k%60)+e.todor(k)+e.dentro(k);"
      "try{e.sale(k)}catch(x){} try{e.trampa()}catch(x){} if(v===(k+100)+(k+1000)+(k+2000)+(k+3000)+(k+4000)+(k%60)+(k+1)+(k+5))ok++}ok", 0, "300" },
    { PRE_B "var ok=0;for(var k=0;k<300;k++){var v=e.tt(k%12)+e.ref(k)+e.bucle()+e.funcion(k%12); try{e.otra(9)}catch(x){} try{e.trampa()}catch(x){}"
      "if(v===(k%12>5?2*(k%12):k%12+100)+(k+7)+5+(k%12>5?2*(k%12):-7))ok++}ok", 0, "300" },
};
static int fuzz(void)
{
    const char *html = "<!doctype html><html><body></body></html>";
    struct wjs_host h = {0}; h.log = jlog; h.dirty = dirty; h.url = "https://example.org";
    extern uint32_t g_wa_fuel; int hechos = 0; g_corre = 1; g_wa_fuel = 200000;
    for (int lote = 0; lote < 80; lote++) {
        struct wdoc *d = wd_new(); wd_parse(d, html, (uint32_t)strlen(html));
        struct wjs *j = wjs_new(d, &h); char out[256] = "", src[1000];
        (void)wjs_eval_str(j, lote & 1 ? MOD_B : MOD_A, out, sizeof out);
        snprintf(src, sizeof src, "var M=typeof A!=='undefined'?A:B,s=%d,n=0;function r(){s=(s*1103515245+12345)&0x7fffffff;return s}"
            "var TJ=new WebAssembly.Tag({parameters:['i32']});"
            "for(var k=0;k<5;k++){var b=M.slice();var c=1+r()%%4;for(var q=0;q<c;q++)b[8+r()%%(b.length-8)]=r()&255;"
            "try{var m=new WebAssembly.Module(b);var i=new WebAssembly.Instance(m,{env:{js:function(x){if(x&1)throw new WebAssembly.Exception(TJ,[x]);throw 1},tj:TJ}});"
            "for(var x in i.exports){var f=i.exports[x];if(typeof f==='function'){try{f(r()%%50,r()%%50)}catch(e){}}}}catch(e){}n++}n", lote * 7919 + 3);
        int rc = wjs_eval_str(j, src, out, sizeof out); if (rc == 0 && !strcmp(out, "5")) hechos += 5; else if (getenv("FUZZ_VER")) printf("lote %d: rc=%d [%s]\n", lote, rc, out);
        wjs_free(j); wd_free(d);
    }
    g_corre = 0; g_wa_fuel = 0;
    return hechos;
}
int main(void)
{
    int fail = 0, n = 0;
    g_ju16_off = 0; g_jbin_off = 0;
#define CORRE(T, nm) do { fail += run(T, (int)(sizeof T / sizeof T[0]), nm); n += (int)(sizeof T / sizeof T[0]); } while (0)
    CORRE(CASOS_A, "try/catch"); CORRE(CASOS_B, "try_table"); CORRE(CASOS_C, "compilar"); CORRE(MUCHAS, "repetido");
    int fz = fuzz(); if (fz < 350) { printf("FAIL fuzz: solo %d de 400 modulos estropeados acabaron bien\n", fz); fail++; }
    if (fail) { printf("test_web_wasm_838: %d fallos\n", fail); return 1; }
    printf("test_web_wasm_838: %d casos iguales que V8 + %d modulos estropeados sin fallos\n", n, fz);
    return 0;
}
