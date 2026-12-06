/* SOMA_530_CSS: min()/max()/clamp() con % (resueltos con el contenedor de verdad), CSS anidado (&, sin &, combinadores, @media dentro,
 * lista de padres) y @supports evaluado (not, and, or, selector(), propiedades desconocidas, display: subgrid). Los valores esperados son
 * los de Chrome (getBoundingClientRect, tools/banco_web/www/css530.html). Se enlaza con tests/layhost/fbhost.c y fbtarget.c. */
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
static void rect(const char *name, struct wlay *L, struct wdoc *d, const char *id, int x, int y, int w, int h)
{
    struct wnode *n = wd_by_id(d->root, id); int a, b, c, e;
    if (!n || !wl_node_rect(L, n, &a, &b, &c, &e)) { checks++; fails++; printf("FALLO %s: #%s sin caja\n", name, id); return; }
    CHECK(a == x && b == y && c == w && e == h, "%s #%s: obtenido %d,%d %dx%d, esperado %d,%d %dx%d", name, id, a, b, c, e, x, y, w, h);
}
static uint32_t col(const char *s) { int ok = 0; uint32_t v = wc_parse_color(s, &ok); return ok ? (v & 0xFFFFFFu) : 0xFFFFFFFFu; }
static int near_col(uint32_t a, uint32_t b, int tol)
{
    for (int i = 0; i < 24; i += 8) { int d = (int)((a >> i) & 255) - (int)((b >> i) & 255); if (d < 0) d = -d; if (d > tol) return 0; }
    return 1;
}

int main(void)
{
    struct wdoc *d; struct wlay *L;
    L = build("<style>body{margin:0}.c>div{height:10px}#a1{width:min(100%,300px)}#a2{width:clamp(100px,50%,250px)}#a3{width:max(50%,120px)}"
              "#a4{width:clamp(100px,50%,250px)}#a5{width:calc(100% - 20px)}#a6{padding-left:max(10px,10%);width:10px}</style>"
              "<div class=c style='width:600px'><div id=a1></div><div id=a2></div><div id=a6></div></div>"
              "<div class=c style='width:200px'><div id=a3></div><div id=a4></div><div id=a5></div></div>"
              "<div class=c style='width:120px'><div id=b1 style='width:min(100%,300px)'></div><div id=b2 style='width:clamp(100px,50%,250px)'></div></div>", 800, 600, &d);
    int x, y, w, h; struct wnode *n;
    n = wd_by_id(d->root, "a1"); CHECK(wl_node_rect(L, n, &x, &y, &w, &h) && w == 300, "min(100%%,300px) en 600: %d", w);
    n = wd_by_id(d->root, "a2"); CHECK(wl_node_rect(L, n, &x, &y, &w, &h) && w == 250, "clamp en 600: %d", w);
    n = wd_by_id(d->root, "a3"); CHECK(wl_node_rect(L, n, &x, &y, &w, &h) && w == 120, "max(50%%,120px) en 200: %d", w);
    n = wd_by_id(d->root, "a4"); CHECK(wl_node_rect(L, n, &x, &y, &w, &h) && w == 100, "clamp en 200: %d", w);
    n = wd_by_id(d->root, "a5"); CHECK(wl_node_rect(L, n, &x, &y, &w, &h) && w == 180, "calc: %d", w);
    n = wd_by_id(d->root, "a6"); CHECK(wl_node_rect(L, n, &x, &y, &w, &h) && w == 70, "padding max(10px,10%%) en 600: %d", w);
    n = wd_by_id(d->root, "b1"); CHECK(wl_node_rect(L, n, &x, &y, &w, &h) && w == 120, "min en 120 (style): %d", w);
    n = wd_by_id(d->root, "b2"); CHECK(wl_node_rect(L, n, &x, &y, &w, &h) && w == 100, "clamp en 120 (style): %d", w);
    wl_free(L);
    L = build("<style>body{margin:0}div{height:2px}"
              ".n{color:red; & .k{width:77px} .m{width:66px} &.z{width:55px} > .d{width:44px} @media (min-width:1px){height:33px} &:hover{width:1px} @media (max-width:10px){height:99px}}"
              ".p1, .p2 { & .q { width: 22px } .r { & .t { width: 9px } } }"
              "@supports (display:grid){.s1{width:11px}} @supports not (display:grid){.s2{width:12px}} @supports (foo:bar){.s3{width:13px}}"
              "@supports (display:flex) and (position:sticky){.s4{width:14px}} @supports (foo:bar) or (color:red){.s5{width:15px}}"
              "@supports selector(:not(a)){.s6{width:16px}} @supports (display:subgrid){.s7{width:17px}} @supports (--x: 1){.s8{width:18px}}</style>"
              "<div class=n id=n0><div class=k id=n1></div><div class=m id=n2></div><div class=d id=n3></div></div><div class='n z' id=n4></div>"
              "<div class=p1><div class=q id=q1></div><div class=r><div class=t id=t1></div></div></div><div class=p2><div class=q id=q2></div></div>"
              "<div class=s1 id=s1></div><div class=s2 id=s2></div><div class=s3 id=s3></div><div class=s4 id=s4></div><div class=s5 id=s5></div>"
              "<div class=s6 id=s6></div><div class=s7 id=s7></div><div class=s8 id=s8></div>", 800, 600, &d);
    static const struct { const char *id; int w; } E[] = { { "n1", 77 }, { "n2", 66 }, { "n3", 44 }, { "n4", 55 }, { "q1", 22 }, { "q2", 22 }, { "t1", 9 },
        { "s1", 11 }, { "s2", 800 }, { "s3", 800 }, { "s4", 14 }, { "s5", 15 }, { "s6", 16 }, { "s7", 800 }, { "s8", 18 } };
    for (unsigned i = 0; i < sizeof E / sizeof E[0]; i++) { n = wd_by_id(d->root, E[i].id); CHECK(n && wl_node_rect(L, n, &x, &y, &w, &h) && w == E[i].w, "#%s: %d (esperado %d)", E[i].id, w, E[i].w); }
    n = wd_by_id(d->root, "n0"); CHECK(wl_node_rect(L, n, &x, &y, &w, &h) && h == 33 && w == 800, "@media dentro de la regla: alto %d ancho %d", h, w);
    wl_free(L);
    struct wcss *c = wc_new(d);
    CHECK(wc_supports(c, "display", 7, "grid", 4) && !wc_supports(c, "display", 7, "foo", 3) && !wc_supports(c, "foo", 3, "1", 1) && wc_supports(c, "--x", 3, "1", 1), "CSS.supports(prop, valor)");
    CHECK(wc_supports(c, "(display: flex)", 15, 0, 0) && !wc_supports(c, "not (display: flex)", 19, 0, 0) && wc_supports(c, "selector(:is(a))", 16, 0, 0), "CSS.supports(condicion)");
    CHECK(wc_supports(c, "(display: flex", 14, 0, 0) && wc_supports(c, "display: flex", 13, 0, 0), "sin cerrar o sin parentesis: como Chrome");
    CHECK(!wc_supports(c, "((((((((((((a:b))))))))))))", 27, 0, 0) && !wc_supports(c, "(display: flex) xor (color: red)", 32, 0, 0) && !wc_supports(c, "", 0, 0, 0), "condiciones mal escritas o demasiado hondas: no");
    printf("%s test_web_css_530: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    return fails ? 1 : 0;
}
