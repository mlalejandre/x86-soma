/* SOMA_844_IMAGENES_RAPIDAS: banco de velocidad de lo que no es JavaScript en el navegador: analizar el HTML, la cascada CSS, maquetar y pintar, en el
 * anfitrion (-O2). Paginas del banco (tools/banco_web/www, con prepara.sh): un diario largo con Bootstrap, el mismo con Bulma (hoja
 * de 677 KB) y paginas generadas con tablas y listas. Imprime ms por fase y una huella (cajas de la maquetacion + pixeles del
 * pintado): un cambio que acelere pero cambie lo que se ve cambia la huella.
 *   make banco-pagina [BANCO_PAG_ARGS="--guarda antes.txt" | "--compara antes.txt"] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include "web_dom.h"
#include "web_css.h"
#include "web_layout.h"
#include "web_ua.h"
#include "web_util.h"

static uint64_t ahora_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u; }
uint64_t web_now_ms(void) { return ahora_us() / 1000u; }
void web_yield(void) {}
uint32_t web_stack_left(void) { return 1 << 20; }
void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
extern uint32_t *g_fb; extern int g_fbw, g_fbh;

static char *lee(const char *ruta, uint32_t *n)
{
    FILE *f = fopen(ruta, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long l = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = (char *)malloc((size_t)l + 1); if (fread(b, 1, (size_t)l, f) != (size_t)l) { fclose(f); free(b); return 0; }
    fclose(f); b[l] = 0; *n = (uint32_t)l; return b;
}
static const char *DIR = "tools/banco_web/www/";
static void hojas(struct wcss *c, struct wnode *n, const char *sustituye)
{
    for (; n; n = n->next) {
        if (n->type == WN_ELEM && n->tag == WT_STYLE) { struct wb b = {0}; wd_text_content(n, &b); if (b.p) wc_add_sheet(c, b.p, b.len, 1); wb_free(&b); }
        if (n->type == WN_ELEM && n->name && !strcmp(n->name, "link") && wd_attr(n, "href")) {
            char r[300]; snprintf(r, sizeof r, "%s%s", DIR, sustituye ? sustituye : wd_attr(n, "href")); uint32_t l; char *s = lee(r, &l);
            if (s) { wc_add_sheet(c, s, l, 1); free(s); }
        }
        if (n->first) hojas(c, n->first, sustituye);
    }
}
static uint64_t fnv(uint64_t h, const void *p, size_t n) { const uint8_t *b = (const uint8_t *)p; for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ull; } return h; }
static uint64_t huella_cajas(struct wlay *L, struct wnode *n, uint64_t h)
{
    for (; n; n = n->next) {
        int x, y, w, hh;
        if (n->type == WN_ELEM && wl_node_rect(L, n, &x, &y, &w, &hh)) { int v[4] = { x, y, w, hh }; h = fnv(h, v, sizeof v); }
        if (n->first) h = huella_cajas(L, n->first, h);
    }
    return h;
}
struct pag { const char *nombre, *html, *css; int vw, vh; };
static const struct pag P[] = {
    { "diario_bootstrap", "pesado.html", 0, 1280, 800 },
    { "diario_bulma", "pesado.html", "lib/bulma.css", 1280, 800 },
    { "largo", "largo.html", 0, 1280, 800 },
    { "tablas", "@tablas", 0, 1280, 800 },
    { "lista_profunda", "@arbol", 0, 1280, 800 },
};
static char *genera(const char *q, uint32_t *n)
{
    size_t cap = 4u << 20; char *b = (char *)malloc(cap); size_t k = 0;
    k += (size_t)snprintf(b + k, cap - k, "<!doctype html><html><head><style>table{border-collapse:collapse}td,th{border:1px solid #ccc;padding:4px 8px}tr:nth-child(odd) td{background:#f6f6f6}.c3 b{color:#a00}li>span:first-child{font-weight:bold}ul ul li{margin-left:12px}</style></head><body>");
    if (!strcmp(q, "@tablas")) {
        for (int t = 0; t < 30; t++) {
            k += (size_t)snprintf(b + k, cap - k, "<h3>Tabla %d</h3><table><tr><th>N</th><th>Nombre</th><th>Valor</th><th>Nota</th></tr>", t);
            for (int r = 0; r < 40; r++) k += (size_t)snprintf(b + k, cap - k, "<tr class=\"c%d\"><td>%d</td><td><b>fila %d</b></td><td>%d,%02d</td><td><a href=\"#%d\">ver</a> texto de relleno</td></tr>", r % 5, r, r, r * 37 % 1000, r % 100, r);
            k += (size_t)snprintf(b + k, cap - k, "</table>");
        }
    } else {
        for (int a = 0; a < 40; a++) {
            k += (size_t)snprintf(b + k, cap - k, "<ul>");
            for (int i = 0; i < 12; i++) { k += (size_t)snprintf(b + k, cap - k, "<li><span>%d.%d</span> elemento <em>con</em> texto<ul>", a, i); for (int j = 0; j < 6; j++) k += (size_t)snprintf(b + k, cap - k, "<li><span>x</span> hoja %d <a href=\"#\">enlace</a></li>", j); k += (size_t)snprintf(b + k, cap - k, "</ul></li>"); }
            k += (size_t)snprintf(b + k, cap - k, "</ul>");
        }
    }
    k += (size_t)snprintf(b + k, cap - k, "</body></html>");
    *n = (uint32_t)k; return b;
}
int main(int argc, char **argv)
{
    int rep = 3; const char *guarda = 0, *compara = 0, *solo = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--rep") && i + 1 < argc) rep = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--guarda") && i + 1 < argc) guarda = argv[++i];
        else if (!strcmp(argv[i], "--compara") && i + 1 < argc) compara = argv[++i];
        else if (!strcmp(argv[i], "--solo") && i + 1 < argc) solo = argv[++i];
    }
    static const char *FASE[4] = { "html", "css", "maqueta", "pinta" };
    char nom[64][48]; double ms[64]; char huellas[16][80]; int nn = 0, nh = 0;
    for (unsigned k = 0; k < sizeof P / sizeof P[0]; k++) {
        if (solo && !strstr(P[k].nombre, solo)) continue;
        uint32_t n; char *src; char r[300];
        if (P[k].html[0] == '@') src = genera(P[k].html, &n); else { snprintf(r, sizeof r, "%s%s", DIR, P[k].html); src = lee(r, &n); }
        if (!src) { fprintf(stderr, "falta %s (sh tools/banco_web/prepara.sh)\n", r); return 1; }
        uint64_t mejor[4] = { ~0ull, ~0ull, ~0ull, ~0ull }; uint64_t hc = 0, hp = 0;
        for (int it = 0; it < rep; it++) {
            uint64_t t0 = ahora_us();
            struct wdoc *d = wd_new(); wd_parse(d, src, n);
            uint64_t t1 = ahora_us();
            struct wcss *c = wc_new(d); wc_add_sheet(c, web_ua_css, (uint32_t)(sizeof web_ua_css - 1), 0); hojas(c, d->root, P[k].css); d->sheets = c;
            wc_compute(c, P[k].vw, P[k].vh);
            uint64_t t2 = ahora_us();
            struct wlay *L = wl_new(d, c, 0, 0); L->ar.limit = 64u << 20; wl_layout(L, P[k].vw, P[k].vh);
            uint64_t t3 = ahora_us();
            g_fbw = P[k].vw; g_fbh = P[k].vh; if (!g_fb) g_fb = (uint32_t *)malloc((size_t)1920 * 1200 * 4);
            for (int i = 0; i < P[k].vw * P[k].vh; i++) g_fb[i] = 0xFFFFFFFFu;
            uint64_t hpix = 1469598103934665603ull, tp = 0;
            for (int sy = 0; sy < 6; sy++) { uint64_t a = ahora_us(); wl_paint(L, 0, 0, P[k].vw, P[k].vh, 0, sy * 700); tp += ahora_us() - a; hpix = fnv(hpix, g_fb, (size_t)P[k].vw * P[k].vh * 4); }
            uint64_t d4[4] = { t1 - t0, t2 - t1, t3 - t2, tp };
            for (int f = 0; f < 4; f++) if (d4[f] < mejor[f]) mejor[f] = d4[f];
            hc = huella_cajas(L, d->root, 1469598103934665603ull) ^ ((uint64_t)L->doc_h << 32); hp = hpix;
            wl_free(L); wc_free(c); wd_free(d);
        }
        free(src);
        for (int f = 0; f < 4; f++) { snprintf(nom[nn], 48, "%s.%s", P[k].nombre, FASE[f]); ms[nn++] = mejor[f] / 1000.0; }
        snprintf(huellas[nh++], 80, "%s %016llx %016llx", P[k].nombre, (unsigned long long)hc, (unsigned long long)hp);
    }
    double antes[64]; int hay[64]; memset(hay, 0, sizeof hay); char hantes[16][80]; int nha = 0;
    if (compara) { FILE *f = fopen(compara, "r"); char a[64], b2[40], c2[40]; double v;
        if (f) { char lin[200]; while (fgets(lin, sizeof lin, f)) {
            if (sscanf(lin, "H %63s %39s %39s", a, b2, c2) == 3) { snprintf(hantes[nha++], 80, "%s %s %s", a, b2, c2); continue; }
            if (sscanf(lin, "%63s %lf", a, &v) == 2) for (int i = 0; i < nn; i++) if (!strcmp(a, nom[i])) { antes[i] = v; hay[i] = 1; } } fclose(f); } }
    double tot = 0, ta = 0; int todos = 1;
    for (int i = 0; i < nn; i++) { tot += ms[i];
        if (hay[i]) { ta += antes[i]; printf("%-28s %8.1f ms   antes %8.1f   x%.2f\n", nom[i], ms[i], antes[i], antes[i] / (ms[i] > 0.01 ? ms[i] : 0.01)); }
        else { todos = 0; printf("%-28s %8.1f ms\n", nom[i], ms[i]); } }
    if (compara && todos) printf("TOTAL                        %8.1f ms   antes %8.1f   x%.2f\n", tot, ta, ta / tot); else printf("TOTAL                        %8.1f ms\n", tot);
    int distintas = 0;
    for (int i = 0; i < nh; i++) { printf("huella %s\n", huellas[i]); for (int j = 0; j < nha; j++) if (!strncmp(hantes[j], huellas[i], strcspn(huellas[i], " ") + 1) && strcmp(hantes[j], huellas[i])) { printf("  DISTINTA de antes: %s\n", hantes[j]); distintas++; } }
    if (guarda) { FILE *f = fopen(guarda, "w"); if (f) { for (int i = 0; i < nn; i++) fprintf(f, "%s %.3f\n", nom[i], ms[i]); for (int i = 0; i < nh; i++) fprintf(f, "H %s\n", huellas[i]); fclose(f); } }
    if (distintas) { printf("banco_pagina_844: %d paginas se ven distinto que antes\n", distintas); return 1; }
    return 0;
}
