/* SOMA_534_COLUMNAS: maquetacion en columnas (columns, column-count, column-width, column-gap, column-fill:auto, break-inside:avoid,
 * margenes al principio de columna, column-rule y texto repartido en columnas). Los valores esperados son los de Chrome
 * (getBoundingClientRect, tools/banco_web/www/cols534.html). Se enlaza con tests/layhost/fbhost.c y fbtarget.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "web_dom.h"
#include "web_css.h"
#include "web_layout.h"
#include "web_ua.h"
#include "web_util.h"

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
static struct wlay *build(const char *html, int vw, int vh, struct wdoc **dout)
{
    struct wdoc *d = wd_new(); wd_parse(d, html, (uint32_t)strlen(html));
    struct wcss *c = wc_new(d);
    wc_add_sheet(c, web_ua_css, (uint32_t)(sizeof web_ua_css - 1), 0);
    collect_styles(c, d->root);
    wc_compute(c, vw, vh);
    struct wlay *L = wl_new(d, c, 0, 0);
    L->ar.limit = 14u << 20;
    wl_layout(L, vw, vh);
    *dout = d; return L;
}
static void rect(struct wlay *L, struct wdoc *d, const char *id, int x, int y, int w, int h)
{
    struct wnode *n = wd_by_id(d->root, id); int a, b, c, e;
    if (!n || !wl_node_rect(L, n, &a, &b, &c, &e)) { checks++; fails++; printf("FALLO #%s sin caja\n", id); return; }
    CHECK(a == x && b == y && c == w && e == h, "#%s: obtenido %d,%d %dx%d, esperado (Chrome) %d,%d %dx%d", id, a, b, c, e, x, y, w, h);
}

int main(void)
{
    struct wdoc *d; struct wlay *L; int x, y, w, h;
    static const char pagina[] = "<style>body{margin:0;font:16px/20px sans-serif}.k>div{background:#cde;break-inside:avoid}#m1{columns:3;column-gap:20px;width:640px}#m1>div{height:50px}#m2{column-count:3;column-gap:20px;width:640px}#m3{column-width:150px;column-gap:16px;width:632px}#m3>div{height:40px}#m4{column-count:2;column-gap:0;width:400px}#m5{column-count:2;column-gap:40px;width:440px}#m5>div{height:30px;margin:10px 0}#m6{column-count:3;column-gap:20px;width:640px;height:100px;column-fill:auto}#m6>div{height:40px}#m7{column-count:3;column-gap:20px;width:640px;column-rule:4px solid rgb(255,0,0)}#m7>div{height:30px}</style><div id=m1 class=k><div id=a1></div><div id=a2></div><div id=a3></div><div id=a4></div><div id=a5></div><div id=a6></div></div><div id=m2 class=k><div id=b1 style=\"height:30px\"></div><div id=b2 style=\"height:80px\"></div><div id=b3 style=\"height:40px\"></div><div id=b4 style=\"height:60px\"></div><div id=b5 style=\"height:20px\"></div><div id=b6 style=\"height:50px\"></div></div><div id=m3 class=k><div id=c1></div><div id=c2></div><div id=c3></div><div id=c4></div><div id=c5></div></div><div id=m4><div id=d1 style=\"height:50px;background:#eee\"></div><div id=d2 style=\"height:100px;break-inside:avoid;background:#ddd\"></div><div id=d3 style=\"height:50px;background:#ccc\"></div></div><div id=m5 class=k><div id=e1></div><div id=e2></div><div id=e3></div><div id=e4></div></div><div id=m6 class=k><div id=f1></div><div id=f2></div><div id=f3></div><div id=f4></div><div id=f5></div></div><div id=m7 class=k><div id=g1></div><div id=g2></div><div id=g3></div></div><div id=m8 style=\"column-count:2;column-gap:20px;width:420px\"><p id=p1 style=\"margin:0\">Uno dos tres cuatro cinco seis siete ocho nueve diez once doce trece catorce quince dieciseis diecisiete dieciocho diecinueve veinte veintiuno veintidos veintitres veinticuatro veinticinco veintiseis veintisiete veintiocho veintinueve treinta <span id=fin>fin</span></p></div>";
    L = build(pagina, 800, 600, &d);
    rect(L, d, "m1", 0, 0, 640, 100);
    rect(L, d, "a1", 0, 0, 200, 50);
    rect(L, d, "a2", 0, 50, 200, 50);
    rect(L, d, "a3", 220, 0, 200, 50);
    rect(L, d, "a4", 220, 50, 200, 50);
    rect(L, d, "a5", 440, 0, 200, 50);
    rect(L, d, "a6", 440, 50, 200, 50);
    rect(L, d, "m2", 0, 100, 640, 110);
    rect(L, d, "b1", 0, 100, 200, 30);
    rect(L, d, "b2", 0, 130, 200, 80);
    rect(L, d, "b3", 220, 100, 200, 40);
    rect(L, d, "b4", 220, 140, 200, 60);
    rect(L, d, "b5", 440, 100, 200, 20);
    rect(L, d, "b6", 440, 120, 200, 50);
    rect(L, d, "m3", 0, 210, 632, 80);
    rect(L, d, "c1", 0, 210, 200, 40);
    rect(L, d, "c2", 0, 250, 200, 40);
    rect(L, d, "c3", 216, 210, 200, 40);
    rect(L, d, "c4", 216, 250, 200, 40);
    rect(L, d, "c5", 432, 210, 200, 40);
    rect(L, d, "m4", 0, 290, 400, 150);
    rect(L, d, "d1", 0, 290, 200, 50);
    rect(L, d, "d2", 0, 340, 200, 100);
    rect(L, d, "d3", 200, 290, 200, 50);
    rect(L, d, "m5", 0, 440, 440, 85);
    rect(L, d, "e1", 0, 450, 200, 30);
    rect(L, d, "e2", 0, 490, 200, 30);
    rect(L, d, "e3", 240, 440, 200, 30);
    rect(L, d, "e4", 240, 480, 200, 30);
    rect(L, d, "m6", 0, 525, 640, 100);
    rect(L, d, "f1", 0, 525, 200, 40);
    rect(L, d, "f2", 0, 565, 200, 40);
    rect(L, d, "f3", 220, 525, 200, 40);
    rect(L, d, "f4", 220, 565, 200, 40);
    rect(L, d, "f5", 440, 525, 200, 40);
    rect(L, d, "m7", 0, 625, 640, 30);
    rect(L, d, "g1", 0, 625, 200, 30);
    rect(L, d, "g2", 220, 625, 200, 30);
    rect(L, d, "g3", 440, 625, 200, 30);
    /* texto: un parrafo en dos columnas de 200 px; la ultima palabra cae en la segunda y el alto es el de las columnas equilibradas */
    {
        struct wnode *f = wd_by_id(d->root, "fin"), *m = wd_by_id(d->root, "m8");
        int fx = 0, fy = 0, fw = 0, fh = 0, mx = 0, my = 0, mw = 0, mh = 0;
        CHECK(f && wl_node_rect(L, f, &fx, &fy, &fw, &fh), "#fin sin caja");
        CHECK(m && wl_node_rect(L, m, &mx, &my, &mw, &mh), "#m8 sin caja");
        CHECK(fx >= 220 && fx < 420 && fy >= my && fy + fh <= my + mh, "#fin en la segunda columna: %d,%d (columnas en %d,%d %dx%d)", fx, fy, mx, my, mw, mh);
        CHECK(mh >= 60 && mh <= 140 && my == 655, "#m8: alto %d (Chrome 100), y %d (Chrome 655)", mh, my);
        struct wnode *p = wd_by_id(d->root, "p1"); int px = 0, py = 0, pw = 0, ph = 0;
        CHECK(p && wl_node_rect(L, p, &px, &py, &pw, &ph) && px == 0 && py == 655 && pw > 300 && pw <= 420 && ph == mh, "#p1 abarca las dos columnas: %d,%d %dx%d", px, py, pw, ph);
        struct wnode *hit = wl_hit(L, fx + 2, fy + fh / 2, 0, 0);
        CHECK(hit == f, "el clic en la palabra de la segunda columna da con ella");
    }
    /* column-rule: 4 px rojos en medio de cada separacion de 20 px (x = 208..211 y 428..431) */
    {
        static uint32_t fb[800 * 700]; g_fb = fb; g_fbw = 800; g_fbh = 700;
        for (int i = 0; i < 800 * 700; i++) fb[i] = 0xFFFFFF;
        wl_paint(L, 0, 0, 800, 700, 0, 0);
        uint32_t r1 = fb[640 * 800 + 209] & 0xFFFFFF, r2 = fb[640 * 800 + 430] & 0xFFFFFF, fuera = fb[640 * 800 + 214] & 0xFFFFFF, m6 = fb[560 * 800 + 210] & 0xFFFFFF;
        CHECK(r1 == 0xFF0000 && r2 == 0xFF0000, "linea entre columnas: %06x %06x", r1, r2);
        CHECK(fuera == 0xFFFFFF, "fuera de la linea: %06x", fuera);
        CHECK(m6 != 0xFF0000, "sin column-rule no hay linea: %06x", m6);
        g_fb = 0;
    }
    wl_free(L);
    /* lo de siempre sigue igual: sin columnas, un bloque normal */
    L = build("<style>body{margin:0}</style><div id=z style='width:300px'><div id=z1 style='height:20px'></div><div id=z2 style='height:20px'></div></div>", 800, 600, &d);
    rect(L, d, "z2", 0, 20, 300, 20);
    wl_free(L);
    /* columns:1 y column-width mayor que el ancho: una sola columna */
    L = build("<style>body{margin:0}</style><div id=y style='columns:1;width:300px'><div id=y1 style='height:20px'></div><div id=y2 style='height:20px'></div></div>"
              "<div id=v style='column-width:500px;width:300px'><div id=v1 style='height:20px'></div><div id=v2 style='height:20px'></div></div>", 800, 600, &d);
    rect(L, d, "y2", 0, 20, 300, 20);
    rect(L, d, "v2", 0, 60, 300, 20);
    wl_free(L);
    (void)x; (void)y; (void)w; (void)h;
    printf("%s test_web_cols_534: %d comprobaciones, %d fallos\n", fails ? "MAL" : "OK", checks, fails);
    return fails ? 1 : 0;
}
