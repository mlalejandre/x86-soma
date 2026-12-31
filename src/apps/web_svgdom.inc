/* SOMA_979_SVG: los <svg> escritos en la pagina. Se dibujan desde los propios nodos, con su CSS ya calculado, y solo cuando cambian; el raton y los
 * scripts ven cada figura. Incluido en web_layout.c. El dibujante esta en web_svg.inc y web_svg2.inc (con web_img.c). */
#include "web_svg.h"
/* por si no esta web_img.c con el dibujante: en el nucleo (alli los documentos dibujan sus SVG en otro proceso) y en algunas pruebas */
__attribute__((weak)) struct svg_ganchos svg_g;
__attribute__((weak)) struct svg *svgd_abre(int nodos, int atributos, void *ud) { (void)nodos; (void)atributos; (void)ud; return 0; }
__attribute__((weak)) int svgd_nodo(struct svg *S, int padre, const char *nombre, const void *dom) { (void)S; (void)padre; (void)nombre; (void)dom; return -1; }
__attribute__((weak)) void svgd_atr(struct svg *S, const char *k, const char *v) { (void)S; (void)k; (void)v; }
__attribute__((weak)) void svgd_texto(struct svg *S, int padre, const char *t, uint32_t n, const void *dom) { (void)S; (void)padre; (void)t; (void)n; (void)dom; }
__attribute__((weak)) int svgd_busca(const struct svg *S, const char *id, uint32_t n) { (void)S; (void)id; (void)n; return -1; }
__attribute__((weak)) int svgd_cuantos(const struct svg *S) { (void)S; return 0; }
__attribute__((weak)) const void *svgd_dom(const struct svg *S, int n) { (void)S; (void)n; return 0; }
__attribute__((weak)) void svgd_cierra(struct svg *S) { (void)S; }
__attribute__((weak)) void svgd_vista(struct svg *S, int w, int h, int64_t m[6], int64_t v[2]) { (void)S; (void)w; (void)h; (void)m; (void)v; }
__attribute__((weak)) int svgd_pinta(struct svg *S, uint32_t *px, int W, int H, int ox, int oy, const int64_t m[6], const int64_t v[2], uint32_t color) { (void)S; (void)px; (void)W; (void)H; (void)ox; (void)oy; (void)m; (void)v; (void)color; return 0; }
__attribute__((weak)) int svgd_apunta(struct svg *S, int W, int H, int ox, int oy, const int64_t m[6], const int64_t v[2], uint32_t color, struct svgd_dib **d, int *n) { (void)S; (void)W; (void)H; (void)ox; (void)oy; (void)m; (void)v; (void)color; *d = 0; *n = 0; return 0; }
__attribute__((weak)) int svgd_pinta_zona(struct svg *S, uint32_t *px, int W, int H, int ox, int oy, const int64_t m[6], const int64_t v[2], uint32_t color, const int32_t z[4]) { (void)S; (void)px; (void)W; (void)H; (void)ox; (void)oy; (void)m; (void)v; (void)color; (void)z; return 0; }
__attribute__((weak)) int svgd_toca(struct svg *S, const int64_t m[6], const int64_t v[2], int64_t x, int64_t y) { (void)S; (void)m; (void)v; (void)x; (void)y; return -1; }
__attribute__((weak)) int svgd_mide(struct svg *S, int n, const int64_t v[2], int64_t caja[4]) { (void)S; (void)n; (void)v; (void)caja; return 0; }
__attribute__((weak)) void svgd_matriz(struct svg *S, int n, const int64_t v[2], int64_t m[6]) { (void)S; (void)n; (void)v; (void)m; }
__attribute__((weak)) int64_t svgd_largo(struct svg *S, int n, const int64_t v[2], int64_t en, int64_t p[2]) { (void)S; (void)n; (void)v; (void)en; (void)p; return -1; }
__attribute__((weak)) int svgd_letras(struct svg *S, int n, const int64_t v[2], int desde, int cuantas, int64_t r[6]) { (void)S; (void)n; (void)v; (void)desde; (void)cuantas; (void)r; return 0; }
__attribute__((weak)) int64_t svgd_medida(struct svg *S, int n, const char *nom, int64_t rel, int64_t def) { (void)S; (void)n; (void)nom; (void)rel; return def; }
__attribute__((weak)) int svgd_dentro(struct svg *S, int n, const int64_t v[2], int64_t x, int64_t y, int trazo) { (void)S; (void)n; (void)v; (void)x; (void)y; (void)trazo; return 0; }
/* un <svg> de la pagina: su arbol y lo ya dibujado. espera: faltaba alguna imagen */
static void svg_suelta(struct wlay *L);
struct wsvgc { struct svgd_dib *lis; int nlis, veces, ult;      /* SOMA_1306: lo que se pinto la ultima vez */
    int espera; struct wsvgc *sig; struct wnode *n; struct svg *S; uint32_t g1, g2, g3, h, ph, uso; int w, hh, px0, py0, pw, phh; uint32_t *px; int64_t m[6], v[2]; };
static struct wnode *svg_raiz(struct wnode *n) { struct wnode *r = 0; for (; n && n->type == WN_ELEM; n = n->parent) if (n->tag == WT_SVG && !(n->parent && n->parent->st && n->parent->st->en_svg)) { r = n; break; } return r; }
struct wnode *wl_svg_raiz(struct wnode *n) { return svg_raiz(n); }
__attribute__((weak)) const char *wl_smil(const struct wnode *n, int i, const char **nom) { (void)n; (void)i; (void)nom; return 0; }
static const char *smil_de(const struct wnode *n, const char *k) { const char *m = 0, *v, *r = 0; for (int i = 0; (v = wl_smil(n, i, &m)) != 0; i++) if (wu_streq(m, k)) r = v; return r; }   /* SOMA_987: lo que pone una <animate>; vale la ultima */
static int es_fuera(const struct wnode *n) { return n->type == WN_ELEM && n->name && wu_strieq(n->name, "foreignobject"); }
/* ---------------- lo que pregunta el dibujante ---------------- */
static int gs_ancho(const char *t, uint32_t n, int px, int fl) { return wf_width64(t, n, px, fl | WF_WEB); }
static void gs_medidas(int px, int fl, int *a, int *d) { int g; wf_medidas(px, fl | WF_WEB, a, d, &g); }
static void gs_masc(uint8_t *m, int w, int h, int x, int base, const char *t, uint32_t n, int px, int fl)
{
    uint32_t *q = (uint32_t *)kmalloc((size_t)w * (size_t)h * 4u); if (!q) return;
    if (fb_capa_mete(q, (uint32_t)w, (uint32_t)h)) {
        for (size_t i = 0; i < (size_t)w * (size_t)h; i++) q[i] = fl & SVG_OSCURO ? 0xFFFFFFFFu : 0xFF000000u;
        int os = fl & SVG_OSCURO; wf_draw(x, base, t, n, px, os ? 0 : 0xFFFFFF, (fl & ~SVG_OSCURO) | WF_WEB, 255); fb_capa_saca();
        for (size_t i = 0; i < (size_t)w * (size_t)h; i++) { uint8_t c = (uint8_t)(os ? ~q[i] >> 8 : q[i] >> 8); if (c > m[i]) m[i] = c; }
    }
    kfree(q);
}
static int gs_imagen(void *ud, const char *url, const uint32_t **px, int *w, int *h, int *alfa)
{
    struct wlay *L = (struct wlay *)ud; struct wimginfo ii; if (!L) return 0;
    if (!img_info(L, url, &ii)) { if (ii.state != 3) L->svg_img = 1; return 0; }
    if (ii.state == 2 && !ii.px) { memset(&ii, 0, sizeof ii); ii.painting = 1; (void)L->img_cb(L->img_ud, url, &ii); L->svg_img = 1; return 0; }      /* SOMA_1325: guardada como vino: que se descodifique */
    *w = ii.w; *h = ii.h; *px = ii.state == 2 ? ii.px : 0; *alfa = ii.has_alpha; if (ii.pw > 0 && ii.ph > 0 && *px) { *w = ii.pw; *h = ii.ph; } return ii.state == 2 && ii.w > 0;
}
static void gs_letra(const void *dom, int *fs, int *fl, int *ls, int *pre)
{
    const struct wstyle *s = ((const struct wnode *)dom)->st; if (!s) { *fs = 16 << 16; *fl = *ls = *pre = 0; return; }
    *fs = s->font_px << 16; *fl = fontfl(s); *ls = s->letter_sp << 6; const char *x = wd_attr((const struct wnode *)dom, "xml:space"); *pre = s->white_space == WS_PRE || s->white_space == WS_PRE_WRAP || (x && wu_streq(x, "preserve"));
}
static const char *num_txt(char *t, int64_t milesimas) { struct wb b = {0}; if (milesimas < 0) { wb_addc(&b, '-'); milesimas = -milesimas; } wb_addint(&b, (int)(milesimas / 1000)); int f = (int)(milesimas % 1000); if (f) { wb_addc(&b, '.'); wb_addc(&b, (char)('0' + f / 100)); wb_addc(&b, (char)('0' + f / 10 % 10)); wb_addc(&b, (char)('0' + f % 10)); } wu_copy(t, b.p ? b.p : "0", 32); wb_free(&b); return t; }
static const char *hex_txt(char *t, uint32_t c) { static const char hx[] = "0123456789abcdef"; t[0] = '#'; for (int i = 0; i < 6; i++) t[1 + i] = hx[c >> (20 - 4 * i) & 15]; t[7] = 0; if (c >> 24 < 255) { t[7] = hx[c >> 28]; t[8] = hx[c >> 24 & 15]; t[9] = 0; } return t; }
static int gs_prop0(const void *dom, const char *nom, const char **v, int *vl, int *es_color);
/* los colores que el dibujante no entiende (hsl, oklch, color-mix, nombres raros...) se le dan ya en rgba */
static int gs_prop(const void *dom, const char *nom, const char **v, int *vl)
{
    static char B[4][48]; static int bi; int col = 0, r = gs_prop0(dom, nom, v, vl, &col); if (!col || !r) return r;
    const char *a = r > 0 ? *v : wd_attr((const struct wnode *)dom, nom); if (!a || a[0] == '#' || !wu_find(a, "(") || wu_startsi(a, "url(") || wu_startsi(a, "rgb")) return r;
    int ok = 0; uint32_t c = wc_parse_color(a, &ok); if (!ok) return r;
    char *t = B[bi++ & 3]; struct wb b = {0}; wb_add(&b, "rgba("); for (int k = 16; k >= 0; k -= 8) { wb_addint(&b, (int)(c >> k & 255)); wb_addc(&b, ','); }
    int m = (int)((c >> 24) * 1000 / 255); wb_add(&b, m >= 1000 ? "1" : "0."); if (m < 1000) { wb_addc(&b, (char)('0' + m / 100)); wb_addc(&b, (char)('0' + m / 10 % 10)); wb_addc(&b, (char)('0' + m % 10)); }
    wb_addc(&b, ')'); wu_copy(t, b.p ? b.p : "none", 48); wb_free(&b); *v = t; *vl = (int)wu_strlen(t); return 1;
}
static int gs_prop0(const void *dom, const char *nom, const char **v, int *vl, int *es_color)
{
    static const char *const N[] = {
#define X(a, b) b,
        SVPLIST(X)
#undef X
        "display", "visibility", "color", "opacity", "width", "height", 0 };
    static struct { const char *p; int k; } H[64]; static char B[4][32]; static int bi;   /* los nombres llegan siempre como las mismas constantes */
    const struct wnode *n = (const struct wnode *)dom; const struct wstyle *s = n->st; if (!s || !s->en_svg) return -1;
    unsigned h = (unsigned)((uintptr_t)nom >> 1) & 63; int k;
    if (H[h].p == nom) k = H[h].k; else { for (k = 0; N[k] && !wu_streq(N[k], nom); k++) { } if (!N[k]) k = -1; H[h].p = nom; H[h].k = k; }
    if (k < 0) return -1;
    { const char *z = smil_de(n, nom); if (z) { *es_color = k == SVP_FILL || k == SVP_STROKE || k == SVP_STOPC || k == SVP_N + 2; *v = z; *vl = (int)wu_strlen(z); return 1; } }
    *es_color = k == SVP_FILL || k == SVP_STROKE || k == SVP_STOPC; char *t = B[bi++ & 3];
    if (k < SVP_N) {
        int raiz = n->tag == WT_SVG && !(n->parent && n->parent->st && n->parent->st->en_svg);
        uint32_t c = k == SVP_FILL ? s->svg_fill : k == SVP_STROKE ? s->svg_stroke : 0;
        if (s->svp_hay >> k & 1) {
            *v = s->svp->v[k];
            *vl = (int)wu_strlen(*v); return 1;
        }
        if (raiz) {                                                        /* lo que hereda de fuera del dibujo */
            if (c) { *v = c == 1 ? "none" : c == 2 ? "currentColor" : hex_txt(t, c); *vl = (int)wu_strlen(*v); return 1; }
            if (k == SVP_STROKE_WIDTH && s->svg_sw) { *v = num_txt(t, s->svg_sw * 10); *vl = (int)wu_strlen(*v); return 1; }
        }
        const char *a = wd_attr(n, N[k]); if (a && wu_find(a, "var(")) { static char q[4][256]; char *z = q[bi & 3]; if (wc_subst_vars(s->vars, a, z, 256)) { *v = z; *vl = (int)wu_strlen(z); return 1; } }
        return -1;
    }
    switch (k - SVP_N) {
    case 0: if (s->display != D_NONE) return 0; *v = "none"; break;
    case 1: *v = s->visibility ? "hidden" : "visible"; break;
    case 2: *v = hex_txt(t, s->color); break;
    case 3: if (s->opacity >= 255) return 0; *v = num_txt(t, s->opacity * 1000 / 255); break;
    default: { const struct wlen *l = k - SVP_N == 4 ? &s->width : &s->height; if (!(k - SVP_N == 4 ? s->w_hay : s->h_hay) || l->kind != LK_VAL || l->ex) return -1; if (l->pct) { (void)num_txt(t, (int64_t)l->pct * 10); uint32_t q = wu_strlen(t); t[q] = '%'; t[q + 1] = 0; } else (void)num_txt(t, (int64_t)l->px * 1000); *v = t; break; }
    }
    *vl = (int)wu_strlen(*v); return 1;
}
static int gs_gira(const void *dom, const int64_t c[4], int64_t m[6])
{
    const struct wnode *n = (const struct wnode *)dom; const struct wstyle *s = n->st; if (!s || !s->tf_hay) return 0;
    const char *tb = s->svp_hay >> SVP_TBOX & 1 ? s->svp->v[SVP_TBOX] : 0; int propia = tb && (wu_streq(tb, "fill-box") || wu_streq(tb, "content-box") || wu_streq(tb, "stroke-box") || wu_streq(tb, "border-box"));
    static const void *pide; if (propia && pide != dom) { pide = dom; return 2; }
    pide = 0; struct wstyle z = *s; if (!propia) { if (z.to_x.kind != LK_VAL) { memset(&z.to_x, 0, sizeof z.to_x); z.to_x.kind = LK_VAL; } if (z.to_y.kind != LK_VAL) { memset(&z.to_y, 0, sizeof z.to_y); z.to_y.kind = LK_VAL; } }
    int w = (int)((c[2] + 32768) >> 16), h = (int)((c[3] + 32768) >> 16); struct wmat o; (void)wc_tf_matriz(&z, w, h, 1, &o);
    int64_t x = propia ? c[0] : 0, y = propia ? c[1] : 0;                   /* el origen cuenta desde la esquina de esa caja */
    m[0] = o.a; m[1] = o.b; m[2] = o.c; m[3] = o.d; m[4] = o.e + x - ((o.a * x + o.c * y) >> 16); m[5] = o.f + y - ((o.b * x + o.d * y) >> 16); return 1;
}
static void svg_ganchos_pon(void) { svg_g.ancho = gs_ancho; svg_g.masc = gs_masc; svg_g.medidas = gs_medidas; svg_g.prop = gs_prop; svg_g.letra = gs_letra; svg_g.gira = gs_gira; svg_g.imagen = gs_imagen; }
/* ---------------- el arbol ---------------- */
/* SOMA_1119: <use href="iconos.svg#campana">: el nodo, si su archivo ya esta (web_dibujos.inc) */
__attribute__((weak)) const struct wnode *wl_svg_fuera(void *ud, const char *href) { (void)ud; (void)href; return 0; }
static int es_use_fuera(const struct wnode *n, const struct wattr *a) { return a->val && a->val[0] != '#' && n->name && wu_streq(n->name, "use") && (wu_streq(a->name, "href") || wu_streq(a->name, "xlink:href")) && wu_strchr(a->val, '#'); }
static int svg_mete(struct svg *S, int pa, const struct wnode *n, int prof)
{
    int id = svgd_nodo(S, pa, n->name ? n->name : "", n); if (id < 0 || prof > 60) return id;
    const char *sn = 0, *sv; int hs = wl_smil(n, 0, &sn) != 0; for (int i = 0; hs && (sv = wl_smil(n, i, &sn)) != 0; i++) if (smil_de(n, sn) == sv) svgd_atr(S, sn, sv);
    for (const struct wattr *a = n->attrs; a; a = a->next) if (!hs || !smil_de(n, a->name)) svgd_atr(S, a->name, es_use_fuera(n, a) ? wu_strchr(a->val, '#') : a->val);
    if (es_fuera(n)) return id;
    const char *nm = n->name; int txt = nm && (wu_streq(nm, "text") || wu_streq(nm, "tspan") || wu_strieq(nm, "textpath") || wu_streq(nm, "a"));
    for (const struct wnode *c = n->first; c; c = c->next) { if (c->type == WN_ELEM) (void)svg_mete(S, id, c, prof + 1); else if (txt && c->type == WN_TEXT) svgd_texto(S, id, c->name, c->tlen, c); }
    return id;
}
static void svg_ref(struct wlay *L, struct svg *S, int *defs, const char *v, const struct wnode *de)
{
    const char *p = v ? wu_find(v, "#") : 0; if (!p || !(p == v || wu_find(v, "url("))) return;
    p++; uint32_t k = 0; while (p[k] && p[k] != ')' && p[k] != '"' && p[k] != '\'') k++;
    char id[128]; if (!k || k >= sizeof id || svgd_busca(S, p, k) >= 0) return;
    memcpy(id, p, k); id[k] = 0; const struct wnode *z = de; while (z && z->parent) z = z->parent;      /* SOMA_1119: lo de un archivo de iconos se busca en el */
    struct wnode *t = wd_by_id(z && z->type == WN_DOC && !de->st ? (struct wnode *)(uintptr_t)z : L->d->root, id); if (!t || (de->st && !(t->st && t->st->en_svg))) return;
    if (*defs < 0) *defs = svgd_nodo(S, 0, "defs", 0);
    (void)svg_mete(S, *defs, t, 0);
}
static struct svg *svg_arbol(struct wlay *L, struct wnode *n)
{
    int nn = 1, na = 0; for (const struct wnode *c = n; c;) { nn++; for (const struct wattr *a = c->attrs; a; a = a->next) na++; const char *sn; for (int i = 0; wl_smil(c, i, &sn); i++) na++; if (c->first && !es_fuera(c)) { c = c->first; continue; } while (c && c != n && !c->next) c = c->parent; if (!c || c == n) break; c = c->next; }
    struct svg *S = svgd_abre(nn, na, L); if (!S) return 0;
    if (svg_mete(S, -1, n, 0) < 0) { svgd_cierra(S); return 0; }
    /* <use>, degradados y recortes que estan en otro <svg> de la pagina (hojas de iconos) */
    int defs = -1; for (int i = 0; i < svgd_cuantos(S) && i < 100000; i++) {
        const struct wnode *c = (const struct wnode *)svgd_dom(S, i); if (!c || c->type != WN_ELEM) continue;
        for (const struct wattr *a = c->attrs; a; a = a->next) if (a->val && (a->val[0] == '#' || (a->val[0] == 'u' && a->val[1] == 'r')) && !wu_streq(a->name, "id") && !wu_streq(a->name, "fill" + 4)) svg_ref(L, S, &defs, a->val, c);
            else if (es_use_fuera(c, a)) { const struct wnode *t = wl_svg_fuera(L->img_ud, a->val); const char *h = wu_strchr(a->val, '#') + 1; if (t && svgd_busca(S, h, wu_strlen(h)) < 0) { if (defs < 0) defs = svgd_nodo(S, 0, "defs", 0); (void)svg_mete(S, defs, t, 0); } }
        if (c->st && c->st->svp_hay) for (int k = 0; k < SVP_N; k++) if (c->st->svp_hay >> k & 1) svg_ref(L, S, &defs, c->st->svp->v[k], c);
    }
    return S;
}
/* si cambia, hay que dibujarlo otra vez */
static uint32_t svg_huella(const struct svg *S)
{
    uint64_t h = 1469598103934665603ull;
#define ME(x) (h = (h ^ (uint64_t)(x)) * 1099511628211ull, h ^= h >> 29)
    for (int i = 0, k = svgd_cuantos(S); i < k; i++) {
        const struct wnode *n = (const struct wnode *)svgd_dom(S, i); ME((uintptr_t)n); if (!n) continue;
        if (n->type != WN_ELEM) { ME((uintptr_t)n->name); ME(n->tlen); for (uint32_t j = 0; j < n->tlen && j < 200; j++) ME((uint8_t)n->name[j]); continue; }
        for (const struct wattr *a = n->attrs; a; a = a->next) { ME((uintptr_t)a->name); const char *q = a->val; uint32_t l = q ? wu_strlen(q) : 0, j = 0; ME(l); for (; j + 8 <= l; j += 8) { uint64_t v; memcpy(&v, q + j, 8); ME(v); } for (; j < l; j++) ME((uint8_t)q[j]); }   /* SOMA_980: el contenido: la memoria se reutiliza */
        const char *sn, *sv; for (int j = 0; (sv = wl_smil(n, j, &sn)) != 0; j++) for (ME((uintptr_t)sn); *sv; sv++) ME((uint8_t)*sv);
        const struct wstyle *s = n->st; if (!s) continue;
        ME(s->color); ME(s->svg_fill); ME(s->svg_stroke); ME((uint32_t)s->svg_sw << 16 | s->opacity << 8 | s->visibility << 1 | (s->display == D_NONE)); ME((uint64_t)(uint32_t)s->font_px << 32 | (uint32_t)fontfl(s)); ME(s->letter_sp);
        ME((uint64_t)(uint32_t)s->width.px << 32 | (uint32_t)s->height.px);
        for (uint64_t q = s->svp_hay; q; q &= q - 1) { const char *x = s->svp->v[__builtin_ctzll(q)]; if (n->mov) for (; *x; x++) ME((uint8_t)*x); else ME((uintptr_t)x); }   /* SOMA_987: lo que se mueve se reescribe en el mismo sitio */
        if (s->tf_hay) { struct wmat m; (void)wc_tf_matriz(s, 100, 100, 1, &m); ME(m.a); ME(m.b); ME(m.c); ME(m.d); ME(m.e); ME(m.f); }
    }
#undef ME
    return (uint32_t)(h ^ h >> 32) | 1;
}
int web_svg_mira; uint32_t web_svg_viejo;      /* SOMA_1340: para el banco: dibujos que se dieron por buenos y no lo eran */
/* el <svg> n, al dia. w, h: el tamano de su contenido */
static struct wsvgc *svg_de(struct wlay *L, struct wnode *n, int w, int h)
{
    static uint32_t reloj; struct wsvgc *c = L->svgs; int k = 0; while (c && c->n != n) { c = c->sig; k++; }
    if (!c) {
        if (k > 800) svg_suelta(L);                                       /* demasiados: se empieza de nuevo */
        c = (struct wsvgc *)kmalloc(sizeof *c); if (!c) return 0;
        memset(c, 0, sizeof *c); c->n = n; c->sig = L->svgs; L->svgs = c;
    }
    c->uso = ++reloj;
    if (!c->S || c->g1 != wd_gen || c->g2 != wc_svg_gen || (c->n->st && c->n->st->en_svg && c->S == 0)) { svgd_cierra(c->S); c->S = svg_arbol(L, n); c->g1 = wd_gen; c->g2 = wc_svg_gen; if (!c->S) return 0; c->h = svg_huella(c->S); c->w = -1; }
    else if (web_svg_mira && c->g3 != wc_est_gen) web_svg_viejo += svg_huella(c->S) != c->h;      /* cambio algo de la pagina que se dio por ajeno al dibujo: no puede notarse en el */
    c->g3 = wc_est_gen;
    if (c->w != w || c->hh != h) { c->w = w; c->hh = h; svgd_vista(c->S, w, h, c->m, c->v); }
    return c;
}
static void svg_suelta(struct wlay *L) { struct wsvgc *c = L->svgs, *s; L->svgs = 0; for (; c; c = s) { s = c->sig; svgd_cierra(c->S); if (c->px) kfree(c->px); if (c->lis) kfree(c->lis); kfree(c); } }
static void svg_poda(struct wlay *L)                                    /* que lo dibujado no pase de 24 MB: fuera lo que lleva mas sin verse */
{
    size_t t = 0; for (struct wsvgc *c = L->svgs; c; c = c->sig) if (c->px) t += (size_t)c->pw * (size_t)c->phh * 4;
    while (t > (24u << 20)) { struct wsvgc *v = 0; for (struct wsvgc *c = L->svgs; c; c = c->sig) if (c->px && (!v || c->uso < v->uso)) v = c; if (!v) return; t -= (size_t)v->pw * (size_t)v->phh * 4; kfree(v->px); v->px = 0; v->pw = v->phh = 0; if (v->uso + 1 > L->svgs->uso + 1000000) return; }
}
uint32_t web_svg_mal, web_svg_partes, web_svg_enteros;      /* para el banco: BANCO_SVG=1 compara lo dibujado a trozos con lo entero */
/* SOMA_1306_FIGURAS: c->px es lo de antes: se dibuja solo donde cambia algo. 0 = hay que dibujarlo entero */
#define SVG_ZONAS 8
static int64_t svg_area(const int32_t r[4]) { return (int64_t)(r[2] - r[0]) * (r[3] - r[1]); }
static void svg_junta(int32_t r[4], const int32_t q[4]) { r[0] = wmin(r[0], q[0]); r[1] = wmin(r[1], q[1]); r[2] = wmax(r[2], q[2]); r[3] = wmax(r[3], q[3]); }
/* mete r en las zonas: se junta con la que toca, o con la que menos crece si no caben mas. Nunca quedan dos que se pisen */
static void svg_zona(int32_t z[SVG_ZONAS][4], int *nz, const int32_t q[4])
{
    int32_t r[4]; memcpy(r, q, sizeof r);
    for (;;) {
        int cual = -1; int64_t menos = (int64_t)1 << 60;
        for (int j = 0; j < *nz; j++) {
            int32_t u[4]; memcpy(u, r, sizeof u); svg_junta(u, z[j]); const int64_t cre = svg_area(u) - svg_area(z[j]) - svg_area(r);
            const int pisa = r[0] < z[j][2] && z[j][0] < r[2] && r[1] < z[j][3] && z[j][1] < r[3];
            if ((pisa || cre <= 0 || *nz == SVG_ZONAS) && cre < menos) { menos = cre; cual = j; }
        }
        if (cual < 0) { memcpy(z[(*nz)++], r, sizeof r); return; }
        svg_junta(r, z[cual]); --*nz; if (cual != *nz) memcpy(z[cual], z[*nz], sizeof r);
    }
}
static int svg_cambia(struct wsvgc *c, int pw, int ph, int x0, int y0, uint32_t color)
{
    struct svgd_dib *d, *va = c->lis; int n; const int nva = c->nlis;
    if (!svgd_apunta(c->S, pw, ph, x0, y0, c->m, c->v, color, &d, &n)) { if (va) kfree(va); c->lis = 0; c->nlis = 0; c->veces = -40; return 0; }      /* no se puede: no se vuelve a mirar en un rato */
    c->lis = d; c->nlis = n; int32_t z[SVG_ZONAS][4]; int nz = 0; const int vale = va && nva == n;
    for (int i = 0; vale && i < n; i++) {
        if (va[i].h == d[i].h && va[i].x0 == d[i].x0 && va[i].y0 == d[i].y0) continue;
        for (int k = 0; k < 2; k++) {
            const struct svgd_dib *q = k ? &d[i] : &va[i]; const int32_t r[4] = { wmax(q->x0, 0), wmax(q->y0, 0), wmin(q->x1, pw), wmin(q->y1, ph) };
            if (r[0] < r[2] && r[1] < r[3]) svg_zona(z, &nz, r);
        }
    }
    if (va) kfree(va);
    if (!vale) return 0;
    int64_t a = 0; for (int j = 0; j < nz; j++) a += svg_area(z[j]);
    if (a * 4 > (int64_t)pw * ph * 3) { c->veces = -10; return 0; }      /* cambia casi todo: comparar no compensa; se vuelve a probar luego */
    for (int j = 0; j < nz; j++) {
        for (int y = z[j][1]; y < z[j][3]; y++) memset(c->px + (size_t)y * (size_t)pw + z[j][0], 0, (size_t)(z[j][2] - z[j][0]) * 4);
        (void)svgd_pinta_zona(c->S, c->px, pw, ph, x0, y0, c->m, c->v, color, z[j]);
    }
    web_svg_partes++;
    if (web_svg_mira) { uint32_t *t = (uint32_t *)kmalloc((size_t)pw * (size_t)ph * 4); if (t) { memset(t, 0, (size_t)pw * (size_t)ph * 4); (void)svgd_pinta(c->S, t, pw, ph, x0, y0, c->m, c->v, color); web_svg_mal += memcmp(t, c->px, (size_t)pw * (size_t)ph * 4) != 0; kfree(t); } }
    return 1;
}
static void svg_pinta(struct wpt *P, struct wnode *n, int x, int y, int w, int h, int alpha)
{
    if (w <= 0 || h <= 0) return;
    struct wsvgc *c = svg_de(P->L, n, w, h); if (!c) return;
    const struct wstyle *s = n->st; int x0 = 0, y0 = 0, x1 = w, y1 = h;
    if (s && !s->overflow_x && !s->overflow_y) {                            /* overflow: visible: tambien lo que se sale */
        int64_t q[4], a[2]; if (svgd_mide(c->S, 0, c->v, q)) for (int i = 0; i < 4; i++) {
            int64_t X = q[i & 1 ? 2 : 0], Y = q[i & 2 ? 3 : 1]; a[0] = (int64_t)(((__int128)c->m[0] * X + (__int128)c->m[2] * Y) >> 16) + c->m[4]; a[1] = (int64_t)(((__int128)c->m[1] * X + (__int128)c->m[3] * Y) >> 16) + c->m[5];
            int ax = (int)(a[0] >> 16), ay = (int)(a[1] >> 16), e = 24; if (ax - e < x0) x0 = ax - e; if (ax + e > x1) x1 = ax + e; if (ay - e < y0) y0 = ay - e; if (ay + e > y1) y1 = ay + e; }
    }
    int cx0 = P->cx0 - x, cy0 = P->cy0 - y, cx1 = P->cx1 - x, cy1 = P->cy1 - y; if ((int64_t)(x1 - x0) * (y1 - y0) > 2500000 || x1 - x0 > 8000 || y1 - y0 > 8000) {      /* enorme: solo lo que se ve, con margen */
        x0 = wmax(x0, (cx0 - 128) & ~127); y0 = wmax(y0, (cy0 - 128) & ~127); x1 = wmin(x1, (cx1 + 255) & ~127); y1 = wmin(y1, (cy1 + 255) & ~127); }
    if (cx0 >= x1 || cy0 >= y1 || cx1 <= x0 || cy1 <= y0 || x0 >= x1 || y0 >= y1) return;
    int pw = x1 - x0, ph = y1 - y0; uint32_t hh = c->h ^ (uint32_t)w * 2654435761u ^ (uint32_t)h * 40503u; if (!hh) hh = 1;
    if (!c->px || c->ph != hh || c->pw != pw || c->phh != ph || c->px0 != x0 || c->py0 != y0 || c->espera) {
        const uint32_t color = s ? s->color & 0xFFFFFF : 0; const int mismo = c->px && c->pw == pw && c->phh == ph && c->px0 == x0 && c->py0 == y0 && !c->espera && c->ph;
        if (!mismo && c->lis) { kfree(c->lis); c->lis = 0; c->nlis = 0; }
        if (mismo && ++c->veces > 1 && svg_cambia(c, pw, ph, x0, y0, color)) { c->ph = hh; goto hecho; }      /* SOMA_1306: a partir de la segunda vez que cambia */
        web_svg_enteros++;
        if (c->pw != pw || c->phh != ph || !c->px) { if (c->px) kfree(c->px); c->px = (uint32_t *)kmalloc((size_t)pw * (size_t)ph * 4); c->pw = pw; c->phh = ph; if (!c->px) return; }
        memset(c->px, 0, (size_t)pw * (size_t)ph * 4); c->px0 = x0; c->py0 = y0; c->ph = hh; P->L->svg_img = 0; (void)svgd_pinta(c->S, c->px, pw, ph, x0, y0, c->m, c->v, color); c->espera = P->L->svg_img; svg_poda(P->L); if (!c->px) return;
    }
hecho:;
    int f0 = wmax(y0, cy0), f1 = wmin(y1, cy1); for (int j = f0; j < f1; j++) fb_mezcla_pre(x + x0, y + j, c->px + (size_t)(j - y0) * (size_t)pw, pw, (uint32_t)alpha);
}
/* la figura que hay en un punto del contenido del <svg>, o el propio <svg> */
static struct wnode *svg_toca(struct wlay *L, struct wnode *n, int w, int h, int x, int y)
{
    struct wsvgc *c = w > 0 && h > 0 ? svg_de(L, n, w, h) : 0; if (!c) return n;
    int k = svgd_toca(c->S, c->m, c->v, ((int64_t)x << 16) + 32768, ((int64_t)y << 16) + 32768); const struct wnode *r = k >= 0 ? (const struct wnode *)svgd_dom(c->S, k) : 0;
    while (r && r->type != WN_ELEM) r = r->parent;
    return r ? (struct wnode *)(uintptr_t)r : n;
}
/* SOMA_1340: suele preguntarse por todos seguidos: se empieza por donde se quedo */
static int svg_indice(const struct svg *S, const struct wnode *n, int *ult) { const int k = svgd_cuantos(S), d = *ult < k ? *ult : 0; for (int j = 0; j < k; j++) { int i = d + j; if (i >= k) i -= k; if (svgd_dom(S, i) == n) return *ult = i; } return -1; }
static void svg_caja(const struct wbox *b, int *w, int *h) { *w = b->w - b->bl - b->br - b->pl - b->pr; *h = b->cont_h; if (*w < 1) *w = 1; if (*h < 1) *h = 1; }
#define MU(p, q) ((int64_t)(((__int128)(p) * (q)) >> 16))
/* de las unidades de un nodo a pixeles del contenido del <svg> */
static int wl_svg_ctm(struct wsvgc *c, int k, int64_t *r)
{
    int64_t m[6]; const int64_t *v = c->m; svgd_matriz(c->S, k, c->v, m);
    r[0] = MU(v[0], m[0]) + MU(v[2], m[1]); r[1] = MU(v[1], m[0]) + MU(v[3], m[1]); r[2] = MU(v[0], m[2]) + MU(v[2], m[3]); r[3] = MU(v[1], m[2]) + MU(v[3], m[3]); r[4] = MU(v[0], m[4]) + MU(v[2], m[5]) + v[4]; r[5] = MU(v[1], m[4]) + MU(v[3], m[5]) + v[5]; return 6;
}
/* lo que preguntan los scripts (web_js_svg.js). r: enteros 16.16. Da cuantos hay */
int wl_svg(struct wlay *L, struct wnode *n, int que, int64_t a, int64_t b, int64_t *r)
{
    struct wnode *z = svg_raiz(n); if (!z) return 0;
    int w = 300, h = 150; if (L && L->root && (z->flags & WNF_INDOC) && z->box) svg_caja(z->box, &w, &h);
    struct wsvgc *c = svg_de(L, z, w, h); if (!c) return 0;
    int k = svg_indice(c->S, n, &c->ult); if (k < 0) return 0;
    switch (que) {
    case 0: return svgd_mide(c->S, k, c->v, r) ? 4 : 0;                       /* getBBox */
    case 1: case 2: {                                                       /* getCTM; getScreenCTM (sin el sitio del <svg> en la ventana) */
        (void)wl_svg_ctm(c, k, r);
        if (que == 2 && z->box) { r[4] += (int64_t)(z->box->bl + z->box->pl) << 16; r[5] += (int64_t)(z->box->bt + z->box->pt) << 16; }
        return 6; }
    case 3: r[0] = svgd_largo(c->S, k, c->v, 0, 0); return r[0] >= 0;          /* getTotalLength */
    case 4: return svgd_largo(c->S, k, c->v, a, r) >= 0 ? 2 : 0;               /* getPointAtLength */
    case 5: { int64_t t[6]; int q = svgd_letras(c->S, k, c->v, (int)a, (int)b, t); r[0] = (int64_t)q << 16; for (int i = 0; i < 6; i++) r[1 + i] = t[i]; return 7; }   /* letras */
    case 6: case 7: r[0] = svgd_dentro(c->S, k, c->v, a, b, que == 7); return 1;
    case 8: r[0] = c->v[0]; r[1] = c->v[1]; r[2] = (int64_t)w << 16; r[3] = (int64_t)h << 16; return 4;
    }
    return 0;
}
/* el rectangulo de una figura respecto al contenido de su <svg>. 0 = no es de un dibujo; -1 = no ocupa nada */
static int svg_rect(struct wlay *L, struct wnode *n, struct wnode *z, int *x, int *y, int *w, int *h)
{
    int64_t q[4], m[6]; if (wl_svg(L, n, 0, 0, 0, q) != 4 || wl_svg(L, n, 2, 0, 0, m) != 6) return -1;
    (void)z; int64_t x0 = INT64_MAX, y0 = x0, x1 = INT64_MIN, y1 = x1; for (int i = 0; i < 4; i++) { int64_t X = q[i & 1 ? 2 : 0], Y = q[i & 2 ? 3 : 1], a = MU(m[0], X) + MU(m[2], Y) + m[4], b = MU(m[1], X) + MU(m[3], Y) + m[5]; if (a < x0) x0 = a; if (a > x1) x1 = a; if (b < y0) y0 = b; if (b > y1) y1 = b; }
#undef MU
    *x = (int)((x0 + 32768) >> 16); *y = (int)((y0 + 32768) >> 16); *w = (int)((x1 + 32768) >> 16) - *x; *h = (int)((y1 + 32768) >> 16) - *y; return 1;
}
/* ---------------- foreignObject: HTML dentro de un dibujo ---------------- */
static void svg_fuera_haz(struct wbld *B, struct wbox *b, struct wnode *n, int prof)
{
    if (prof > 60) return;
    for (struct wnode *c = n->first; c; c = c->next) {
        if (c->type != WN_ELEM || !c->st || c->st->display == D_NONE || !c->st->en_svg) continue;
        if (!es_fuera(c)) { svg_fuera_haz(B, b, c, prof + 1); continue; }
        if (B->L->inc) clear_boxes(c);                                   /* SOMA_1036: esto, siempre de nuevas */
        struct wbox *f = mkbox(B, c, c->st, BK_BLOCK); if (!f) return;
        f->flags |= BF_BFC | BF_ABS; f->parent = b; f->abs_cb = b; f->abs_next = b->abs_chain; b->abs_chain = f;
        struct wbox *cb = B->cb, *cf = B->cbf; B->cb = B->cbf = f; B->todo++; build_content(B, f, c, 0); B->todo--; B->cb = cb; B->cbf = cf;
    }
}
static void svg_fuera_pon(struct wlay *L)                               /* al final: ya se sabe lo que mide cada <svg> */
{
    for (struct wbox *b = L->todas; b; b = b->sigb) {
        if (!b->abs_chain || b->kind != BK_REPL || !b->node || b->node->tag != WT_SVG) continue;
        int w, h; svg_caja(b, &w, &h); struct wsvgc *c = svg_de(L, b->node, w, h); if (!c) continue;
        for (struct wbox *a = b->abs_chain; a; a = a->abs_next) {
            int k = svg_indice(c->S, a->node, &c->ult); int64_t m[6]; if (k < 0 || wl_svg_ctm(c, k, m) != 6) continue;
            int64_t x = svgd_medida(c->S, k, "x", c->v[0], 0), y = svgd_medida(c->S, k, "y", c->v[1], 0), W = svgd_medida(c->S, k, "width", c->v[0], 0), H = svgd_medida(c->S, k, "height", c->v[1], 0); int aw = (int)((W + 32768) >> 16), ah = (int)((H + 32768) >> 16);
            struct wstyle *s = (struct wstyle *)wa_alloc(&L->ar, sizeof *s); struct wtf *t = (struct wtf *)wa_zalloc(&L->ar, sizeof *t); if (!s || !t) return;
            *s = *a->st; s->display = D_BLOCK; s->tf = 0; s->tfi[0] = s->tfi[1] = s->tfi[2] = 0; s->tf_hay = s->tf_cx = 0; s->tr_x.kind = s->tr_y.kind = LK_AUTO; s->opacity = a->st->opacity;
            int64_t X = (int64_t)(((__int128)m[0] * x + (__int128)m[2] * y) >> 16) + m[4], Y = (int64_t)(((__int128)m[1] * x + (__int128)m[3] * y) >> 16) + m[5];
            if (m[0] > 65600 || m[0] < 65470 || m[3] > 65600 || m[3] < 65470 || m[1] > 60 || m[1] < -60 || m[2] > 60 || m[2] < -60) { t->n = 1; t->op[0].op = TF_MATRIZ; for (int i = 0; i < 4; i++) t->op[0].v[i] = (int32_t)m[i]; s->tf = t; s->tf_hay = s->tf_cx = 1; memset(&s->to_x, 0, sizeof s->to_x); s->to_x.kind = LK_VAL; s->to_y = s->to_x; }
            a->st = s; edges(a, aw); intrinsic(L, a); a->w = aw; coloca(L, a, ah, ah); a->x = b->bl + b->pl + (int)((X + 32768) >> 16); a->y = b->bt + b->pt + (int)((Y + 32768) >> 16); a->rdx = a->rdy = 0;
        }
    }
}
