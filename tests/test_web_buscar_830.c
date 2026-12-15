/* SOMA_830_BUSCAR: buscar en la pagina (web_layout.c, wl_busca y su pintado). Se enlaza como test_web_sel_818. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "web_dom.h"
#include "web_css.h"
#include "web_layout.h"
#include "web_ua.h"
#include "web_util.h"
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) {}
uint32_t web_stack_left(void) { return 1 << 20; }
void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
extern uint32_t *g_fb; extern int g_fbw, g_fbh;
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void collect_styles(struct wcss *c, struct wnode *n)
{
    for (; n; n = n->next) {
        if (n->type == WN_ELEM && n->tag == WT_STYLE) { struct wb b = {0}; wd_text_content(n, &b); if (b.p) wc_add_sheet(c, b.p, b.len, 1); }
        if (n->first) collect_styles(c, n->first);
    }
}
static uint32_t fb[800 * 1200];
static int color(uint32_t c) { int n = 0; for (int i = 0; i < 800 * 1200; i++) if ((fb[i] & 0xFFFFFF) == c) n++; return n; }
int main(void)
{
    static const char pagina[] = "<style>body{margin:0;font:16px/20px sans-serif}</style><p>El le\303\263n y la LEONA.</p><p>Otro leon m\303\241s.</p>"
                                 "<div style='height:900px'></div><p id=lejos>leon al final</p>";
    struct wdoc *d = wd_new(); wd_parse(d, pagina, (uint32_t)strlen(pagina));
    struct wcss *c = wc_new(d); wc_add_sheet(c, web_ua_css, (uint32_t)(sizeof web_ua_css - 1), 0); collect_styles(c, d->root); wc_compute(c, 800, 600);
    struct wlay *L = wl_new(d, c, 0, 0); L->ar.limit = 14u << 20; wl_layout(L, 800, 600);
    int t, a, x, y;
    CHECK(wl_busca(L, "leon", 0, 0, &t, &a, &x, &y) == 4 && t == 4 && a == 1, "'leon': leon, LEONA, leon y el del final (sin tildes ni mayusculas): %d", t);
    CHECK(x >= 0 && y >= 0 && y < 40, "la primera, arriba (%d,%d)", x, y);
    wl_busca(L, "leon", 1, 0, &t, &a, &x, &y); CHECK(a == 2, "siguiente: 2");
    wl_busca(L, "leon", 1, 0, &t, &a, &x, &y); wl_busca(L, "leon", 1, 0, &t, &a, &x, &y);
    CHECK(a == 4 && y > 900, "la cuarta, abajo del todo (y=%d)", y);
    wl_busca(L, "leon", 1, 0, &t, &a, 0, 0); CHECK(a == 1, "despues de la ultima, la primera");
    wl_busca(L, "leon", -1, 0, &t, &a, 0, 0); CHECK(a == 4, "anterior desde la primera: la ultima");
    CHECK(wl_busca(L, "m\303\201s", 0, 0, &t, &a, 0, 0) == 1, "con tilde y mayuscula en lo buscado: 'mAs' casa con 'mas'");
    CHECK(wl_busca(L, "leon", 0, 500, &t, &a, 0, 0) == 4 && a == 4, "nueva busqueda con la vista abajo: empieza por la de abajo (%d)", a);
    CHECK(wl_busca(L, "zzz", 0, 0, &t, &a, &x, &y) == 0 && t == 0 && a == 0, "sin resultados");
    /* pintado: amarillo las demas, naranja la actual */
    wl_busca(L, "leon", 0, 0, &t, &a, 0, 0);
    g_fb = fb; g_fbw = 800; g_fbh = 1200; fb_set_clip(0, 0, 800, 1200); wl_paint(L, 0, 0, 800, 1200, 0, 0);
    int am = color(0xFFE066), na = color(0xFF9632);
    CHECK(na > 50 && am > 3 * na / 2, "naranja la actual (%d px), amarillo las otras (%d px)", na, am);
    wl_busca(L, "", 0, 0, &t, &a, 0, 0);
    wl_paint(L, 0, 0, 800, 1200, 0, 0);
    CHECK(color(0xFFE066) == 0 && color(0xFF9632) == 0, "al borrar, sin color");
    /* el documento se va: nada de punteros colgando */
    wl_busca(L, "leon", 0, 0, &t, &a, 0, 0);
    wl_free(L); wd_free(d);
    struct wdoc *d2 = wd_new(); wd_parse(d2, "<p>nada</p>", 11); struct wcss *c2 = wc_new(d2); wc_add_sheet(c2, web_ua_css, (uint32_t)(sizeof web_ua_css - 1), 0); wc_compute(c2, 800, 600);
    struct wlay *L2 = wl_new(d2, c2, 0, 0); wl_layout(L2, 800, 600);
    CHECK(wl_busca(L2, "leon", 0, 0, &t, &a, 0, 0) == 0, "otra pagina: desde cero (y sin tocar la de antes)");
    printf("test_web_buscar_830: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
