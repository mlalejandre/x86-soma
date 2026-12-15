/* SOMA_819_CAMPOS: lo seleccionado dentro de un campo de texto se pinta con el fondo azul (web_layout.c, CTL_TEXT y CTL_TEXTAREA),
 * tambien en una contrasena (por puntos) y linea a linea en un area de texto. La edicion (web_page.c) se prueba de punta a
 * punta con 'navegador campos' en QEMU. Se enlaza con tests/layhost/fbhost.c y fbtarget.c. */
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
static uint32_t fb[800 * 400];
static int azules(int x0, int y0, int x1, int y1, int *minx, int *maxx)
{
    int n = 0; *minx = 1 << 30; *maxx = -1;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) if ((fb[y * 800 + x] & 0xFFFFFF) == 0xACCEF7) { n++; if (x < *minx) *minx = x; if (x > *maxx) *maxx = x; }
    return n;
}
int main(void)
{
    static const char pagina[] = "<style>body{margin:0}input,textarea{display:block;margin:0;border:0;padding:0 5px;width:400px;font:20px monospace}input{height:30px}textarea{height:90px;padding:0}</style>"
        "<input id=c value='uno dos tres'><input id=k type=password value=secreta><textarea id=t>linea uno\nlinea dos\nlinea tres</textarea>";
    struct wdoc *d = wd_new(); wd_parse(d, pagina, (uint32_t)strlen(pagina));
    struct wcss *c = wc_new(d); wc_add_sheet(c, web_ua_css, (uint32_t)(sizeof web_ua_css - 1), 0); collect_styles(c, d->root); wc_compute(c, 800, 400);
    struct wlay *L = wl_new(d, c, 0, 0); L->ar.limit = 14u << 20; wl_layout(L, 800, 400);
    g_fb = fb; g_fbw = 800; g_fbh = 400;
    struct wnode *in = wd_by_id(d->root, "c"), *pw = wd_by_id(d->root, "k"), *ta = wd_by_id(d->root, "t");
    int x, y, w, h, mn, mx;

    /* sin foco no se pinta aunque haya ancla */
    in->sel = 7; in->sel_anc = 4 + 1;
    fb_set_clip(0, 0, 800, 400); wl_paint(L, 0, 0, 800, 400, 0, 0);
    wl_node_rect(L, in, &x, &y, &w, &h);
    CHECK(azules(x, y, x + w, y + h, &mn, &mx) == 0, "sin el foco, sin azul");

    /* con el foco: 'dos' (caracteres 4 a 7) */
    L->focus = in;
    wl_paint(L, 0, 0, 800, 400, 0, 0);
    int n = azules(x, y, x + w, y + h, &mn, &mx);
    int cw = (mx - mn + 1) / 3;
    CHECK(n > 0, "con el foco, el azul de la seleccion");
    CHECK(mn > x + 5 + 3 * cw && mn < x + 5 + 5 * cw, "empieza en la 'd' (x=%d, caracter de %d px)", mn - x, cw);
    CHECK(cw >= 9 && cw <= 14, "tres caracteres de monoespaciada de 20 px (%d px cada uno)", cw);
    /* al reves (ancla detras del cursor): lo mismo */
    in->sel = 4; in->sel_anc = 7 + 1;
    wl_paint(L, 0, 0, 800, 400, 0, 0);
    int mn2, mx2; azules(x, y, x + w, y + h, &mn2, &mx2);
    CHECK(mn2 == mn && mx2 == mx, "ancla y cursor al reves, el mismo trozo");
    in->sel_anc = 0;
    wl_paint(L, 0, 0, 800, 400, 0, 0);
    CHECK(azules(x, y, x + w, y + h, &mn, &mx) == 0, "sin ancla, sin azul");

    /* contrasena: por puntos. 'secreta' entera = 7 puntos */
    L->focus = pw; pw->sel_anc = 1; pw->sel = 7;
    wl_paint(L, 0, 0, 800, 400, 0, 0);
    wl_node_rect(L, pw, &x, &y, &w, &h);
    n = azules(x, y, x + w, y + h, &mn, &mx);
    CHECK(n > 0 && mx - mn + 1 > 5 * 9 && mx - mn + 1 < 7 * 16, "contrasena: los 7 puntos (%d px)", mx - mn + 1);

    /* area de texto: de 'uno' (linea 1) a 'linea' (linea 2): dos franjas */
    L->focus = ta; ta->sel_anc = 6 + 1; ta->sel = 15;
    wl_paint(L, 0, 0, 800, 400, 0, 0);
    wl_node_rect(L, ta, &x, &y, &w, &h);
    int l1 = 0, l2 = 0, l3 = 0, lh = 0;
    for (int yy = y; yy < y + h; yy++) { int any = 0; for (int xx = x; xx < x + w; xx++) if ((fb[yy * 800 + xx] & 0xFFFFFF) == 0xACCEF7) any = 1; if (any) { if (!l1) l1 = yy; l3 = yy; } }
    lh = l3 - l1 + 1;
    for (int yy = y; yy < y + h; yy++) if ((fb[yy * 800 + x + 2] & 0xFFFFFF) == 0xACCEF7) l2++;
    CHECK(l1 > 0 && lh > 30 && lh < 60, "dos lineas con azul (%d px de alto)", lh);
    CHECK(l2 > 10 && l2 < 30, "la segunda empieza a la izquierda, la primera no (%d px en la columna 2)", l2);
    printf("test_web_campos_819: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
