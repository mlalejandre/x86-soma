/* SOMA_843_REGEX_RAPIDO: 4000 expresiones regulares al azar contra lo que da V8 (tests/gen_regex_843.py): exec con lastIndex, el
 * recorrido con /g, replace y test. Con ASan/UBSan. Sirve para que acelerar la busqueda (anclas, primer caracter) no cambie ni
 * un resultado. */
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
extern int g_ju16_off, g_jbin_off;
static void jlog(void *ud, int level, const char *msg) { (void)ud; if (level >= 2) printf("  [js] %s\n", msg); }
static void dirty(void *ud, int v) { (void)ud; (void)v; }
#include "regex_843_casos.h"

int main(int argc, char **argv)
{
    g_ju16_off = 0; g_jbin_off = 0;
    int ver = argc > 1;
    const char *html = "<!doctype html><html><body></body></html>";
    struct wjs_host h = {0}; h.log = jlog; h.dirty = dirty; h.url = "https://example.org";
    struct wdoc *d = wd_new(); wd_parse(d, html, (uint32_t)strlen(html));
    struct wjs *j = wjs_new(d, &h);
    static char out[1 << 16];
    if (wjs_eval_str(j, PRE, out, sizeof out) || wjs_eval_str(j, JS, out, sizeof out)) { printf("FAIL: no corre\n"); return 1; }
    size_t n = strlen(ESP) + 64; char *src = (char *)malloc(n); snprintf(src, n, "var ESP=%s;", ESP);
    if (wjs_eval_str(j, src, out, sizeof out)) { printf("FAIL: ESP\n"); return 1; }
    free(src);
    wjs_eval_str(j, "var mal=[];for(var i=0;i<R.length;i++)if(ESP[i]!=='E'&&R[i]!==ESP[i])mal.push(i);mal.length+''", out, sizeof out);
    int nmal = atoi(out);
    if (nmal && ver) { wjs_eval_str(j, "mal.slice(0,15).map(function(i){return i+' '+JSON.stringify(C[i])+'\\n   SOMA '+R[i]+'\\n   V8   '+ESP[i]}).join('\\n')", out, sizeof out); printf("%s\n", out); }
    wjs_eval_str(j, "R.length+''", out, sizeof out);
    printf("test_regex_843: %s casos, %d distintos de V8 (sin contar los que V8 no acepta como patron)\n", out, nmal);
    wjs_free(j); wd_free(d);
    return nmal ? 1 : 0;
}
