/* SOMA_850_SCRIPTS_ENORMES: declarar muchas variables en una funcion era cuadratico (add_var copiaba la lista entera por cada una):
 * el modulo base de YouTube declara mas de 65 535 nombres en una funcion. Se analiza una funcion con 70 000 var distintas (y
 * repetidas): la lista tiene que quedar con todos, una vez cada uno y en el orden en que aparecen, y el analisis tiene que gastar
 * poca memoria (antes: unos 19 GiB solo en copias de la lista). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web_js_i.h"
#include "web_css.h"
#include "web_ua.h"
void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) {}
uint32_t web_stack_left(void) { return 1024u * 1024u; }
int g_jsco_off;
static void jlog(void *ud, int level, const char *msg) { (void)ud; (void)level; (void)msg; }
static void dirty(void *ud, int v) { (void)ud; (void)v; }
int main(void)
{
    static struct wjs_host h; h.log = jlog; h.dirty = dirty; h.url = "https://example.org/";
    struct wdoc *d = wd_new(); wd_parse(d, "<p>", 3);
    struct wjs *j = wjs_new(d, &h); struct jrt *rt = wjs_rt(j); rt->heap_cap = 1024u << 20;
    enum { N = 70000 };
    size_t cap = (size_t)N * 24 + 64; char *src = (char *)malloc(cap); size_t k = 0;
    k += (size_t)snprintf(src + k, cap - k, "function f(){");
    for (int i = 0; i < N; i++) k += (size_t)snprintf(src + k, cap - k, "var v%d=%d;", i, i);
    for (int i = 0; i < N; i += 7) k += (size_t)snprintf(src + k, cap - k, "var v%d;", i);   /* repetidas: no cuentan otra vez */
    k += (size_t)snprintf(src + k, cap - k, "return v%d}", N - 1);
    uint32_t a0 = js_heap_total(rt); int line = 0; char msg[160] = "";
    struct jn *p = js_parse(rt, src, (uint32_t)k, &line, msg, sizeof msg);
    uint32_t usado = js_heap_total(rt) - a0; int mal = 0;
    if (!p) { printf("FAIL: no analiza (%s)\n", msg); return 1; }
    struct jn *fn = p->b; struct jfi *fi = fn && fn->p ? (struct jfi *)fn->p : 0;
    if (fi && fi->pz) js_analiza(rt, p->b);                             /* SOMA_973: el cuerpo se analiza al llamar */
    if (!fi || fi->nvn != N) { printf("FAIL: %d variables (deberian ser %d)\n", fi ? fi->nvn : -1, N); mal++; }
    else for (int i = 0; i < N; i += 997) { char nm[16]; snprintf(nm, sizeof nm, "v%d", i); if (strcmp(fi->vn[i]->d, nm)) { printf("FAIL: la variable %d es %s\n", i, fi->vn[i]->d); mal++; break; } }
    if (usado > (96u << 20)) { printf("FAIL: el analisis gasto %u MiB\n", usado >> 20); mal++; }
    printf("test_scripts_enormes_850: %zu KiB de fuente, %d variables, %u MiB de monton%s\n", k >> 10, fi ? fi->nvn : 0, usado >> 20, mal ? " FALLA" : "");
    free(src); return mal ? 1 : 0;
}
