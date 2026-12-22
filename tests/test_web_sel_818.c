/* SOMA_818_SELECCION: seleccionar texto en el navegador (web_layout.c, wl_sel / wl_sel_text / el resalte al pintar).
 * Se enlaza con tests/layhost/fbhost.c y fbtarget.c, como test_web_cols_534. */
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
static void centro(struct wlay *L, struct wdoc *d, const char *id, int *x, int *y)
{
    struct wnode *n = wd_by_id(d->root, id); int a = 0, b = 0, c = 0, e = 0;
    if (!n || !wl_node_rect(L, n, &a, &b, &c, &e)) { printf("FALLO: #%s sin caja\n", id); fails++; }
    *x = a + c / 2; *y = b + e / 2;
}
static void izq(struct wlay *L, struct wdoc *d, const char *id, int *x, int *y)
{
    struct wnode *n = wd_by_id(d->root, id); int a = 0, b = 0, c = 0, e = 0;
    if (!n || !wl_node_rect(L, n, &a, &b, &c, &e)) { printf("FALLO: #%s sin caja\n", id); fails++; }
    *x = a + 1; *y = b + e / 2;
}
static void der(struct wlay *L, struct wdoc *d, const char *id, int *x, int *y)
{
    struct wnode *n = wd_by_id(d->root, id); int a = 0, b = 0, c = 0, e = 0;
    if (!n || !wl_node_rect(L, n, &a, &b, &c, &e)) { printf("FALLO: #%s sin caja\n", id); fails++; }
    *x = a + c - 1; *y = b + e / 2;
}
static char txt[8192];
static const char *texto(struct wlay *L)
{
    struct wb b = {0}; int n = wl_sel_text(L, &b, sizeof txt - 1);
    memcpy(txt, b.p ? b.p : "", (size_t)n); txt[n] = 0; wb_free(&b); return txt;
}
static int azules(int x0, int y0, int x1, int y1)
{
    int n = 0;
    for (int y = y0; y < y1 && y < g_fbh; y++) for (int x = x0; x < x1 && x < g_fbw; x++) if ((g_fb[y * g_fbw + x] & 0xFFFFFF) == 0xACCEF7) n++;
    return n;
}

int main(void)
{
    struct wdoc *d; struct wlay *L; int x, y, x2, y2;
    static const char pagina[] = "<style>body{margin:8px;font:16px/20px sans-serif}p{margin:12px 0}td{padding:2px 8px}</style>"
        "<h1 id=t>Sistema SOMA</h1>"
        "<p id=p1>El <b id=rapido>navegador</b> de SOMA dibuja <span id=pal>p\303\241ginas</span> web enteras.</p>"
        "<p id=p2>Segundo <a href=/x id=enl>p\303\241rrafo</a> con un enlace.</p>"
        "<div id=d1>uno</div><div id=d2>dos</div>"
        "<table><tr><td id=c1>celda1</td><td id=c2>celda2</td></tr></table>"
        "<p>Campo: <input id=in value=escrito></p>";
    L = build(pagina, 800, 600, &d);
    CHECK(!wl_sel_has(L), "sin seleccion al principio");

    /* doble clic: la palabra (con tilde) */
    centro(L, d, "pal", &x, &y);
    CHECK(wl_sel(L, WSEL_WORD, x, y) == 1, "doble clic en una palabra");
    CHECK(wl_sel_has(L) && strcmp(texto(L), "p\303\241ginas") == 0, "la palabra con tilde entera: '%s'", txt);
    centro(L, d, "rapido", &x, &y);
    wl_sel(L, WSEL_WORD, x, y);
    CHECK(strcmp(texto(L), "navegador") == 0, "una palabra en negrita: '%s'", txt);

    /* triple clic: el parrafo entero, aunque tenga negritas y otros elementos */
    wl_sel(L, WSEL_PARA, x, y);
    CHECK(strcmp(texto(L), "El navegador de SOMA dibuja p\303\241ginas web enteras.") == 0, "triple clic: el parrafo: '%s'", txt);

    /* arrastrar: de la palabra 'navegador' a la de 'parrafo' (otro parrafo): linea en blanco entre parrafos */
    izq(L, d, "rapido", &x, &y); der(L, d, "enl", &x2, &y2);
    wl_sel(L, WSEL_START, x, y);
    CHECK(!wl_sel_has(L), "pulsar solo pone el ancla");
    CHECK(wl_sel(L, WSEL_EXTEND, x2, y2) == 1, "arrastrar selecciona");
    CHECK(strcmp(texto(L), "navegador de SOMA dibuja p\303\241ginas web enteras.\n\nSegundo p\303\241rrafo") == 0, "dos parrafos: '%s'", txt);
    CHECK(wl_sel(L, WSEL_EXTEND, x2, y2) == 0, "el mismo punto otra vez: nada que repintar");
    /* hacia atras: del final de 'parrafo' al principio de 'navegador' da lo mismo */
    wl_sel(L, WSEL_START, x2, y2); wl_sel(L, WSEL_EXTEND, x, y);
    CHECK(strcmp(texto(L), "navegador de SOMA dibuja p\303\241ginas web enteras.\n\nSegundo p\303\241rrafo") == 0, "al reves, lo mismo: '%s'", txt);

    /* bloques sin margen: un salto; celdas: tabulador */
    izq(L, d, "d1", &x, &y); der(L, d, "d2", &x2, &y2);
    wl_sel(L, WSEL_START, x, y); wl_sel(L, WSEL_EXTEND, x2, y2);
    CHECK(strcmp(texto(L), "uno\ndos") == 0, "dos div seguidos: '%s'", txt);
    izq(L, d, "c1", &x, &y); der(L, d, "c2", &x2, &y2);
    wl_sel(L, WSEL_START, x, y); wl_sel(L, WSEL_EXTEND, x2, y2);
    CHECK(strcmp(texto(L), "celda1\tcelda2") == 0, "dos celdas: '%s'", txt);

    /* arrastrar mas alla del final de la linea: hasta el final; por debajo de todo: hasta el final del documento */
    izq(L, d, "p2", &x, &y);
    wl_sel(L, WSEL_START, x, y); wl_sel(L, WSEL_EXTEND, 790, y);
    CHECK(strcmp(texto(L), "Segundo p\303\241rrafo con un enlace.") == 0, "a la derecha de la linea: '%s'", txt);

    /* Ctrl+A: todo; el campo de texto no entra (su texto es del control) */
    CHECK(wl_sel(L, WSEL_ALL, 0, 0) == 1, "seleccionar todo");
    texto(L);
    CHECK(strncmp(txt, "Sistema SOMA\n\nEl navegador", 26) == 0, "todo empieza por el titulo: '%.40s'", txt);
    CHECK(strstr(txt, "celda1\tcelda2") && !strstr(txt, "escrito"), "todo: con la tabla y sin el valor del campo");
    { size_t n = strlen(txt); CHECK(n > 6 && strcmp(txt + n - 6, "Campo:") == 0, "acaba en 'Campo:' (sin blanco al final): '%s'", txt + (n > 10 ? n - 10 : 0)); }

    /* pintar: el fondo azul solo donde hay seleccion */
    centro(L, d, "pal", &x, &y);
    wl_sel(L, WSEL_WORD, x, y);
    struct wnode *pn = wd_by_id(d->root, "pal"); int px, py, pw, ph; wl_node_rect(L, pn, &px, &py, &pw, &ph);
    uint32_t gen0 = wl_inner_gen(L);
    static uint32_t fb[800 * 600]; g_fb = fb; g_fbw = 800; g_fbh = 600;
    fb_set_clip(0, 0, 800, 600); wl_paint(L, 0, 0, 800, 600, 0, 0);
    py -= 4; ph += 8;   /* SOMA_967: la seleccion cubre la linea entera, algo mas alta que la caja del texto */
    int dentro = azules(px, py, px + pw, py + ph), fuera = azules(0, 0, 800, 600) - dentro;
    CHECK(dentro > pw * ph / 3, "la palabra se pinta con el fondo de la seleccion (%d px de %d)", dentro, pw * ph);
    CHECK(fuera == 0, "y nada mas (%d px fuera)", fuera);
    wl_sel(L, WSEL_CLEAR, 0, 0);
    CHECK(!wl_sel_has(L) && wl_inner_gen(L) != gen0, "borrar la seleccion pide repintar");
    wl_paint(L, 0, 0, 800, 600, 0, 0);
    CHECK(azules(0, 0, 800, 600) == 0, "sin seleccion, sin azul");
    CHECK(wl_sel(L, WSEL_CLEAR, 0, 0) == 0, "borrar sin nada: no cambia");

    /* doble clic fuera del texto (margen): nada */
    CHECK(wl_sel(L, WSEL_WORD, 2, 590) == 0 && !wl_sel_has(L), "doble clic en el vacio: nada");
    /* sobre un blanco: solo el blanco */
    printf("test_web_sel_818: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
