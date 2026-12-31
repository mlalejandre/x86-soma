/* SOMA_PARCHE_NAVEGADOR: motor de maquetacion (cajas, texto en linea, flotantes, flex, grid, tablas) y pintado. */
#include "web_layout.h"
#include "web_raster_150.h" /* SOMA_150_WEB_RASTER */
#include "web_font.h"
#include "fb.h"
#include "web_px.h"
/* PARCHE 085: el contenido de las paginas no usa los ajustes de fuente de la interfaz */
#define wf_draw(x, y, s, n, px, c, fl, a) wf_draw((x), (y), (s), (n), (px), (c), (fl) | WF_RAW | WF_WEB, (a))
#define wf_width64(s, n, px, fl) wf_width64((s), (n), (px), (fl) | WF_RAW | WF_WEB)
#define wf_cp_adv64(cp, px, fl) wf_cp_adv64((cp), (px), (fl) | WF_WEB)   /* SOMA_182 */

#define MAXD 100
static inline int wl181_off(void) { return g_wl181_off; }
#define BIG 0x3fffffff
enum { BK_BLOCK = 1, BK_FLEX, BK_GRID, BK_TABLE, BK_TROW, BK_REPL };
enum { TS_CAPTION = 1, TS_CELL = 2 };

static inline int wmax(int a, int b) { return a > b ? a : b; }
static inline int wmin(int a, int b) { return a < b ? a : b; }
static inline int wclamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline int ceil64(int v) { return g_wl181_off ? ((v + 63) >> 6) : ((v + 32) >> 6); }   /* SOMA_181: redondeo al entero mas cercano (antes por exceso: cada palabra sumaba ~0,5 px y las lineas ajustadas se partian de mas) */

static int64_t lpct128(const struct wlen *l) { return (int64_t)l->pct * 128 + (l->pct < 0 ? -(int)l->pf : l->pf); }
static int lenv(const struct wlen *l, int base, int def)
{
    if (l->kind == LK_VAL) return l->ex ? wc_expr_eval(l->ex, base) : l->px + (int)(lpct128(l) * base / 1280000);   /* SOMA_530_CSS */
    return def;
}
static int lenv64(const struct wlen *l, int base) { return l->ex ? wc_expr_eval(l->ex, base) * 64 : l->px * 64 + (int)(lpct128(l) * base / 20000); }
static int fontfl(const struct wstyle *s) { return (s->bold ? WF_BOLD : 0) | (s->italic ? WF_ITALIC : 0) | (s->mono ? WF_MONO : 0) | (s->serif ? WF_SERIF : 0) | WF_FACE(s->wface) | WF_RAS(s->fras); }   /* SOMA_348: cara de @font-face */
/* SOMA_967_MAQUETA: lo que la letra sube y baja, de las medidas de su propia fuente y redondeado como en Chrome */
static int asc_de(const struct wstyle *s) { int a, d, g; wf_medidas(s->font_px, fontfl(s) | WF_WEB, &a, &d, &g); return a; }
static int dsc_de(const struct wstyle *s) { int a, d, g; wf_medidas(s->font_px, fontfl(s) | WF_WEB, &a, &d, &g); return d; }
static int lh_normal(const struct wstyle *s) { int a, d, g; wf_medidas(s->font_px, fontfl(s) | WF_WEB, &a, &d, &g); return a + d + g; }
#define SEL_FONDO_CAMPO 0xFFACCEF7u                               /* SOMA_819_CAMPOS: el mismo azul que la seleccion de la pagina */
static int blancos(const char *t, uint32_t n) { int c = 0; for (uint32_t i = 0; i < n; i++) c += t[i] == ' '; return c; }
static int textw64(const struct wstyle *s, const char *t, uint32_t n)     /* en 1/64 */
{
    int w = wf_width64(t, n, s->font_px, fontfl(s));
    if (s->letter_sp && n) { int cnt = 0; uint32_t i = 0, adv; while (i < n) { cnt += !wf_nulo(t + i); wu_utf8_next(t + i, &adv); i += adv; } w += (int)(((int64_t)cnt * s->letter_sp) >> 4); }
    if (s->word_sp) w += (int)(((int64_t)blancos(t, n) * s->word_sp) >> 4);   /* SOMA_1319 */
    return w;
}
static int textw(const struct wstyle *s, const char *t, uint32_t n) { return ceil64(textw64(s, t, n)); }
static int spacew(const struct wstyle *s) { return (wf_cp_adv64(' ', s->font_px, fontfl(s)) + ((s->letter_sp + s->word_sp) >> 4) + 32) >> 6; }
/* SOMA_182: con Liberation Sans el espacio mide fracciones de pixel (16 px: 4,44); redondear cada espacio acumula un error del 1 % por linea.
 * SOMA_1134_DECIMALES: las palabras tambien: se sumaba cada una redondeada hacia arriba, y un renglon de doce palabras media hasta seis puntos de mas y se partia antes
 * de tiempo. Ahora el renglon (wil.lx y wil.lxq) y la anchura intrinseca (intr_items) van en 1/64 y se redondea al colocar. */
static int spacew64(const struct wstyle *s) { return wf_cp_adv64(' ', s->font_px, fontfl(s)) + ((s->letter_sp + s->word_sp) >> 4); }

/* ----------------------------- contexto de flotantes ----------------------------- */
struct wflr { int x0, y0, x1, y1, q; };      /* q: SOMA_1008: lo que le falta al borde derecho de uno a la izquierda, en 1/64 */
struct wfl { struct wflr *r; int n, cap, maxb, lasty; };
struct wctx { struct wfl *fl; int ox, oy; };

static void fl_push(struct wlay *L, struct wfl *f, int x0, int y0, int x1, int y1, int fq)
{
    if (f->n == f->cap) {
        int nc = f->cap ? f->cap * 2 : 16; struct wflr *np = (struct wflr *)wa_alloc(&L->ar, nc * sizeof(*np));
        if (!np) return;
        if (f->r) memcpy(np, f->r, f->n * sizeof(*np));
        f->r = np; f->cap = nc;
    }
    f->r[f->n].x0 = x0; f->r[f->n].y0 = y0; f->r[f->n].x1 = x1; f->r[f->n].y1 = y1; f->r[f->n].q = fq; f->n++;
    if (y1 > f->maxb) f->maxb = y1;
}
/* borde izquierdo ocupado / derecho ocupado en la franja [y, y+h) */
static void fl_band(const struct wfl *f, int y, int h, int *l, int *r)
{
    *l = -BIG; *r = BIG;
    for (int i = 0; i < f->n; i++) {
        const struct wflr *q = &f->r[i];
        if (q->y1 <= y || q->y0 >= y + (h > 0 ? h : 1)) continue;
        if (q->x0 < 0 && q->x1 < 0) continue;
        if (q->x0 == -BIG) { if (q->x1 > *l) *l = q->x1; } else if (q->x1 == BIG) { if (q->x0 < *r) *r = q->x0; }
    }
}
static int fl_resto(const struct wfl *f, int y, int l) { for (int i = f->n - 1; i >= 0; i--) { const struct wflr *q = &f->r[i]; if (q->x0 == -BIG && q->x1 == l && q->y0 <= y && q->y1 > y) return q->q; } return 0; }
static int fl_clear_y(const struct wfl *f, int side /* 1 izq, 2 der, 3 ambos */)
{
    int y = -BIG;
    for (int i = 0; i < f->n; i++) { int left = f->r[i].x0 == -BIG; if (((side & 1) && left) || ((side & 2) && !left)) if (f->r[i].y1 > y) y = f->r[i].y1; }
    return y;
}
static int fl_next_bottom(const struct wfl *f, int y)
{
    int best = BIG; for (int i = 0; i < f->n; i++) if (f->r[i].y1 > y && f->r[i].y1 < best) best = f->r[i].y1; return best;
}

/* ----------------------------- construccion de cajas ----------------------------- */
struct iarr { struct wii *p; int n, cap; };
static int ia_push(struct iarr *a, const struct wii *it)
{
    if (a->n == a->cap) {
        int nc = a->cap ? a->cap * 2 : 16; struct wii *np = (struct wii *)kmalloc(nc * sizeof(*np)); if (!np) return 0;
        if (a->p) { memcpy(np, a->p, a->n * sizeof(*np)); kfree(a->p); } a->p = np; a->cap = nc;
    }
    a->p[a->n++] = *it; return 1;
}
static int en_sup(const struct wdoc *d, const struct wnode *n);
static int atrapa(const struct wstyle *s);
struct wsvgc; static void svg_suelta(struct wlay *L); static void svg_ganchos_pon(void); struct wbld; static void svg_fuera_haz(struct wbld *B, struct wbox *b, struct wnode *n, int prof); static void svg_fuera_pon(struct wlay *L);
struct wbld { struct wlay *L; struct wbox *cb, *cbf; int depth; int nboxes, todo; struct wnode *ini, *ini_de; const char *ini_t; uint32_t ini_b, ini_n; };      /* ini: SOMA_1319: el ::first-letter que espera su letra; ini_de e ini_b: de que texto es y donde empieza */
   /* cbf: SOMA_978: lo que contiene a los fijos (0 = la ventana) */

static struct wbox *mkbox(struct wbld *B, struct wnode *n, const struct wstyle *st, uint8_t kind)
{
    wu_tick();
    struct wbox *b = (struct wbox *)wa_zalloc(&B->L->ar, sizeof(*b)); if (!b) return 0;
    b->pas = B->L->pasada; b->node = n; b->st = st; b->kind = kind; b->zi = st ? WL_Z_PAGINA(st->z_index) : 0; b->def_h = b->qh = -1; b->mw = b->lw = -1; B->nboxes++;
    if (B->L->ultima) B->L->ultima->sigb = b; else B->L->todas = b;
    B->L->ultima = b;
    if (n && n->type == WN_ELEM && !n->box) n->box = b;
    return b;
}
static void addchild(struct wbox *p, struct wbox *c)
{
    c->parent = p; c->next = 0;
    if (p->last) p->last->next = c; else p->first = c;
    p->last = c;
}
static int is_float(const struct wstyle *s) { return s->floating && s->position != P_ABSOLUTE && s->position != P_FIXED; }
static int is_abs(const struct wstyle *s) { return s->position == P_ABSOLUTE || s->position == P_FIXED; }
static int edisp(const struct wnode *n)
{
    const struct wstyle *s = n->st; if (!s) return D_NONE;
    int d = s->display; if (d == D_INLINE && n->tag == WT_BUTTON) d = D_INLINE_BLOCK;      /* SOMA_1323: un <button> en linea sigue siendo una caja (all: unset) */
    if (is_float(s) || is_abs(s)) { if (d == D_INLINE || d == D_INLINE_BLOCK) d = D_BLOCK; else if (d == D_INLINE_FLEX) d = D_FLEX; else if (d == D_INLINE_TABLE) d = D_TABLE; else if (d == D_INLINE_GRID) d = D_GRID; }
    return d;
}
/* SOMA_972 (web_campo.inc) */
static void txt_metrics(const struct wstyle *st, int *a, int *d); struct wpt; static void parte_pinta(struct wpt *P, const struct wstyle *s, int x, int y, int w, int h, int alpha);
struct cmp_lin; static const struct cmp_lin *campo_lineas(const struct wnode *n, const char *t, int cw); static int campo_filas(const struct wnode *n, const char *t, int cw);
static int campo_alto(const struct wbox *b); static int lista_alto(const struct wbox *b); static void lista_mide(struct wnode *n, const struct wstyle *s, int *w, int *h); static int fecha_ancho(int tipo, const struct wstyle *s);
/* SOMA_1126: <object data="logo.svg"> y <embed src="foto.png"> son una imagen. 0: no lo es; en object, si tampoco es un documento, se ve lo que lleva dentro (para eso esta) */
static const char *objeto_img(const struct wnode *n)
{
    const char *u = wd_attr(n, n->tag == WT_OBJECT ? "data" : "src"), *t = wd_attr(n, "type"); if (!u || !*u) return 0;
    if (t && *t) return wu_startsi(t, "image/") ? u : 0;
    if (wu_startsi(u, "data:image/")) return u;
    uint32_t k = 0, p = 0; while (u[k] && u[k] != '?' && u[k] != '#') { if (u[k] == '.') p = k + 1; else if (u[k] == '/') p = 0; k++; }
    static const char *const E[] = { "svg", "png", "jpg", "jpeg", "gif", "webp", "bmp", "ico" };
    for (int i = 0; p && i < 8; i++) if (k - p == wu_strlen(E[i]) && wu_strnieq(u + p, E[i], k - p)) return u;
    return 0;
}
static int objeto_doc(const struct wnode *n)
{
    const char *u = wd_attr(n, "data"), *t = wd_attr(n, "type"); if (!u || !*u) return 0;
    return t && *t ? wu_startsi(t, "text/") || wu_startsi(t, "application/pdf") || wu_startsi(t, "application/xhtml") : 1;
}
static int is_replaced(const struct wnode *n)
{
    if (n->st && n->st->cont_u && n->type == WN_ELEM) return 1;       /* SOMA_1100_PAGINA: content: url(...) */
    switch (n->tag) {
    case WT_IMG: case WT_SELECT: case WT_TEXTAREA: case WT_IFRAME: case WT_EMBED: case WT_VIDEO: case WT_AUDIO: case WT_CANVAS: case WT_SVG: case WT_PROGRESS: case WT_METER: return 1;
    case WT_OBJECT: return objeto_img(n) || objeto_doc(n);
    case WT_INPUT: { const char *t = wd_attr(n, "type"); return !(t && wu_strieq(t, "hidden")); }
    default: return 0;
    }
}
static int blocklevel(int d) { return d == D_BLOCK || d == D_LIST_ITEM || d == D_FLEX || d == D_GRID || d == D_TABLE || d == D_TABLE_ROW || d == D_TABLE_CELL || d == D_TABLE_GROUP || d == D_TABLE_CAPTION; }
static struct wnode *slot_host(const struct wnode *n);
static int slot_takes(const struct wnode *c, const char *slotname);
static int has_block_desc(const struct wnode *n, int depth);
static int bloque_sale(const struct wnode *c, int depth)                 /* c, puesto en su sitio, da un bloque? */
{
    if (c->type != WN_ELEM || !c->st) return 0;
    int d = edisp(c); if (d == D_CONTENTS) return has_block_desc(c, depth + 1);      /* SOMA_1036: antes que lo demas: sin caja, ni flota ni se coloca */
    if (d == D_NONE || is_float(c->st) || is_abs(c->st)) return 0;
    if (is_replaced(c)) return blocklevel(d) && !wl181_off();   /* SOMA_993: tambien dentro de un enlace: <a><img style="display:block"></a> salia a 0x0 */   /* SOMA_526_CANVAS: img/canvas con display:block junto a texto (aunque sea un espacio) quedaban a 0x0 */
    return blocklevel(d) || (d == D_INLINE && has_block_desc(c, depth + 1));
}
/* SOMA_986: por dentro de los arboles sombra y con lo que toma cada <slot> */
static int has_block_desc(const struct wnode *n, int depth)
{
    if (depth > 40) return 0;      /* SOMA_1036: eran 9: un bloque dentro de diez elementos de linea salia a 0x0 */
    if (n->shadow && !wl181_off()) { for (const struct wnode *c = n->shadow->first; c; c = c->next) if (bloque_sale(c, depth)) return 1; return 0; }
    const struct wnode *h = slot_host(n);
    if (h) { const char *nm = wd_attr(n, "name"); int hay = 0; for (const struct wnode *c = h->first; c; c = c->next) if (slot_takes(c, nm)) { hay = 1; if (bloque_sale(c, depth)) return 1; } if (hay) return 0; }
    for (const struct wnode *c = n->first; c; c = c->next) if (bloque_sale(c, depth)) return 1;
    return 0;
}
/* tratamiento de espacios y mayusculas */
static uint32_t case_cp(uint32_t cp, int mode)   /* mode 1 mayus, 2 minus */
{
    if (mode == 1) { if (cp >= 'a' && cp <= 'z') return cp - 32; if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) return cp - 32; if (cp >= 0x430 && cp <= 0x44F) return cp - 32; if (cp >= 0x450 && cp <= 0x45F) return cp - 80; if (cp >= 0x3B1 && cp <= 0x3C9 && cp != 0x3C2) return cp - 32; }
    else { if (cp >= 'A' && cp <= 'Z') return cp + 32; if (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) return cp + 32; if (cp >= 0x410 && cp <= 0x42F) return cp + 32; if (cp >= 0x400 && cp <= 0x40F) return cp + 80; if (cp >= 0x391 && cp <= 0x3A9) return cp + 32; }
    return cp;
}
/* SOMA_1122: text-transform en lo que escribe un boton o un desplegable (metromadrid.es: <input value="Ir"> es IR) */
static const char *ctl_mayus(const struct wstyle *st, const char *s, char *o, uint32_t cap)
{
    if (!st || !st->text_transform || !s) return s;
    uint32_t k = 0; int cap_ya = 1; while (*s && k + 5 < cap) { uint32_t adv, cp = wu_utf8_next(s, &adv); if (!adv) adv = 1; uint32_t nc = st->text_transform == 2 ? case_cp(cp, 2) : st->text_transform == 1 || cap_ya ? case_cp(cp, 1) : cp; cap_ya = cp == ' '; k += (uint32_t)wu_utf8_put(nc, o + k); s += adv; }
    o[k] = 0; return o;
}
static const char *norm_text(struct wlay *L, const char *s, uint32_t n, const struct wstyle *st, uint32_t *outlen)
{
    int ws = st->white_space; int preserve = (ws == WS_PRE || ws == WS_PRE_WRAP);
    uint32_t tabs = 0; if (preserve) for (uint32_t i = 0; i < n; i++) if (s[i] == '\t') tabs++;
    char *o = (char *)wa_alloc(&L->ar, n + tabs * st->tab_n + 4); uint32_t col = 0;      /* col: SOMA_1319: tab-size: hasta la parada siguiente */ if (!o) { *outlen = 0; return ""; }
    uint32_t k = 0; int prev_sp = 0, cap_next = 1;
    for (uint32_t i = 0; i < n; ) {
        unsigned char c = (unsigned char)s[i];
        if (c == '\r') { i++; continue; }
        int isws = (c == ' ' || c == '\t' || c == '\n' || c == '\f');
        if (preserve) {
            if (c == '\t') { if (st->tab_n) do o[k++] = ' '; while (++col % st->tab_n); i++; continue; }
            if (c == '\n') col = 0; else if ((c & 0xC0) != 0x80) col++;
        } else if (ws == WS_PRE_LINE) {
            if (c == '\n') { while (k && o[k - 1] == ' ') k--; o[k++] = '\n'; prev_sp = 1; i++; continue; }
            if (isws) { if (!prev_sp) o[k++] = ' '; prev_sp = 1; i++; continue; }
        } else if (isws) { if (!prev_sp) o[k++] = ' '; prev_sp = 1; i++; continue; }
        prev_sp = 0;
        if (st->text_transform && c >= 0x20) {
            uint32_t adv; uint32_t cp = wu_utf8_next(s + i, &adv); uint32_t nc = cp;
            if (st->text_transform == 1) nc = case_cp(cp, 1); else if (st->text_transform == 2) nc = case_cp(cp, 2);
            else if (st->text_transform == 3) { if (cap_next) nc = case_cp(cp, 1); }
            cap_next = (c == ' ' || c == '\n' || c == '(' || c == '"');
            char tmp[4]; int tl = wu_utf8_put(nc, tmp);
            if ((uint32_t)tl == adv) { for (int t = 0; t < tl; t++) o[k++] = tmp[t]; } else { for (uint32_t t = 0; t < adv; t++) o[k++] = s[i + t]; }
            i += adv; continue;
        }
        o[k++] = (char)c; i++;
    }
    o[k] = 0; *outlen = k; return o;
}

/* ---- enlace con el cargador: lectura de imagen ---- */
/* SOMA_1336_ZOOM_ENTERO: lo que mide una imagen por si misma (w, h) tambien va con el zoom, como todas las medidas de la pagina: una foto sin tamano puesto, o un fondo, se quedaban
 * como eran mientras lo de alrededor crecia (y los iconos recortados de una lamina salian vacios). Los puntos que tiene de verdad siguen en pw, ph */
static int zpx(int v) { const int z = g_wc_zoom != 100 && (!g_wc_zoom_owner || g_wc_zoom_owner()) ? g_wc_zoom : 100; return z == 100 ? v : (int)((int64_t)v * z / 100); }      /* una medida fija de la pagina, con el zoom */
static int img_zoom(struct wimginfo *o, int r)
{
    if (o->w <= 0 || o->h <= 0) return r;
    if (o->px && (o->pw <= 0 || o->ph <= 0)) { o->pw = o->w; o->ph = o->h; }
    o->w = wmax(1, zpx(o->w)); o->h = wmax(1, zpx(o->h));
    return r;
}
static int img_info_need(struct wlay *L, const char *url, struct wimginfo *o, int need, int fw, int fh)
{
    memset(o, 0, sizeof(*o)); o->need_size = need; o->fixed_w = fw > 0 ? fw : -1; o->fixed_h = fh > 0 ? fh : -1; if (!L->img_cb || !url || !*url) return 0;
    return img_zoom(o, L->img_cb(L->img_ud, url, o));
}
static int img_info(struct wlay *L, const char *url, struct wimginfo *o)
{
    memset(o, 0, sizeof(*o)); if (!L->img_cb || !url || !*url) return 0;
    o->painting = L->painting;
    return img_zoom(o, L->img_cb(L->img_ud, url, o));
}

struct wcont { const struct wnode *hueco;
    struct wbld *B; struct wbox *b; struct wnode *host;
    struct iarr run; int need_blocks, flexlike, lcount, lstart, is_list;
    int tmp_depth; struct wtab *tab;               /* tab: la tabla anonima que hay abierta (SOMA_1039) */
};
static void build_content(struct wbld *B, struct wbox *b, struct wnode *n, int flexlike);
static struct wbox *build_elem(struct wbld *B, struct wnode *n, struct wbox *parent, int forced_block);
static void emit_node(struct wcont *C, struct wnode *c, struct wnode *link); static void flush_run(struct wcont *C);

static void clear_boxes(struct wnode *n); static struct wbox *reusa(struct wbld *B, struct wnode *n, struct wbox *parent); static void registra(struct wbld *B, struct wbox *b, struct wnode *n, const struct wstyle *s, struct wbox *savecb, int suelto);   /* web_recoloca.inc */
static void limpia_caja(struct wlay *L, struct wnode *n) { if (L->inc && (n->box || n->lm)) { if (n->lm || n->first || n->shadow) clear_boxes(n); n->box = 0; n->lm = 0; } }      /* se queda sin caja */
static void suelta_caja(struct wlay *L, struct wnode *n) { if (L->inc && n->box && n->box->pas != L->pasada) n->box = 0; }       /* la que tenia era de la pasada anterior */
static struct wnode *pse_of(const struct wnode *n, int k)
{
    if (!n || n->type != WN_ELEM || !n->st) return 0;
    struct wnode *p = n->st->pse[k];
    return p && p->st && p->st->display != D_NONE ? p : 0;
}
/* Lo que toma una caja anonima: lo que se hereda (letra, color, alineacion) y nada del tamano, el sitio ni el reparto de quien la lleva */
static const struct wstyle *est_anon(struct wlay *L, const struct wstyle *de)
{
    struct wstyle *ns = (struct wstyle *)wa_alloc(&L->ar, sizeof *ns); if (!ns) return de;
    *ns = *de;
    ns->width.kind = ns->height.kind = LK_AUTO; ns->min_w.kind = ns->min_h.kind = LK_VAL; ns->min_w.px = ns->min_h.px = 0; ns->min_w.pct = ns->min_h.pct = 0;
    ns->max_w.kind = ns->max_h.kind = LK_NONE; ns->flex_grow = 0; ns->flex_shrink = 100; ns->flex_basis.kind = LK_AUTO; ns->order = 0;
    ns->align_self = AI_AUTO; ns->justify_self = 0; ns->ar_w = ns->ar_h = 0; ns->garea = 0; ns->gx = 0;
    for (int k = 0; k < 2; k++) { ns->gs[k] = ns->ge[k] = ns->gsp[k] = 0; }
    ns->tr_x.kind = ns->tr_y.kind = LK_AUTO; ns->tf = 0; memset(ns->tfi, 0, sizeof ns->tfi); ns->tf_hay = ns->tf_cx = 0; ns->z_index = 0;
    ns->tabla_fija = 0; ns->vertical_align = VA_BASELINE; ns->position = P_STATIC;
    return ns;
}
/* SOMA_1039: tablas sin todas sus piezas (CSS 2.1, 17.2.1). Lo suelto que va seguido dentro de una tabla o de una fila (texto, imagenes, bloques)
 * va a UNA celda anonima; las celdas sin fila, a una fila anonima, y lo que es de tabla y no tiene tabla, a una tabla anonima. Lo colocado con
 * position no hace celda. Antes: el texto suelto de un display:table desaparecia y cada hijo hacia su columna. */
struct wtab { struct wbld *B; struct wbox *tb, *fila, *cb0, *cbf0; struct wnode *host; struct wcont C; int abierta, dentro; };
static int solo_blancos(const struct wnode *c)
{
    if (c->type != WN_TEXT) return 0;
    for (uint32_t i = 0; i < c->tlen; i++) if (!wu_isspace(c->name[i])) return 0;
    return 1;
}
static void tabla_cierra(struct wtab *T)
{
    if (!T->abierta) return;
    T->abierta = 0; flush_run(&T->C); if (T->C.run.p) kfree(T->C.run.p);
    memset(&T->C, 0, sizeof T->C); T->B->todo--;
}
static struct wbox *tabla_fila(struct wtab *T)
{
    if (!T->fila) { struct wbox *r = mkbox(T->B, 0, est_anon(T->B->L, T->tb->st), BK_TROW); if (!r) return 0; r->flags |= BF_ANON; addchild(T->tb, r); T->fila = r; }
    return T->fila;
}
static struct wbox *tabla_celda(struct wtab *T, struct wnode *k, const struct wstyle *st)
{
    struct wbox *f = tabla_fila(T); if (!f) return 0;
    struct wbox *c = mkbox(T->B, k, st, BK_BLOCK); if (!c) return 0;
    c->tab_sub = TS_CELL; c->flags |= BF_BFC; c->colspan = c->rowspan = 1; addchild(f, c); return c;
}
#define MAXCOLS 64
#include "web_tabla.inc"   /* SOMA_1126_TABLAS */
static int de_tabla(int d) { return d == D_TABLE_ROW || d == D_TABLE_CELL || d == D_TABLE_GROUP || d == D_TABLE_CAPTION; }
/* una celda, una fila o un titulo con position (o girados) mandan sobre los absolutos de dentro, como cualquier caja */
static void tabla_cb(struct wbld *B, struct wbox *b, const struct wstyle *s)
{
    if (s->position == P_RELATIVE || s->position == P_STICKY) { B->cb = b; b->flags |= BF_REL; }
    if (atrapa(s)) B->cb = B->cbf = b;
}
static void tabla_hijos(struct wtab *T, struct wnode *n);
static void tabla_pon(struct wtab *T, struct wnode *k)
{
    struct wbld *B = T->B; struct wlay *L = B->L;
    if (k->type == WN_TEXT) { if (!T->abierta && solo_blancos(k)) return; }
    else if (k->type != WN_ELEM || !k->st) return;
    else {
        int d = edisp(k);
        if (d == D_NONE) { limpia_caja(L, k); return; }
        if (k->tag == WT_INPUT) { const char *t = wd_attr(k, "type"); if (t && wu_strieq(t, "hidden")) { limpia_caja(L, k); return; } }
        int nue = L->inc && (k->lm & LM_SUB), yo = L->inc && (k->lm & LM_YO);
        if (is_abs(k->st)) {
            if (T->abierta) { emit_node(&T->C, k, 0); return; }
            struct wbox *x = build_elem(B, k, T->tb, 1); if (!x) return;
            x->flags |= k->st->position == P_FIXED && !x->abs_cb ? (BF_ABS | BF_FIXED) : BF_ABS; addchild(T->tb, x); return;
        }
        if (d == D_CONTENTS || (d == D_TABLE_GROUP && !T->dentro)) {
            if (nue) clear_boxes(k);
            suelta_caja(L, k); B->todo += nue + yo;
            if (d == D_TABLE_GROUP) { tabla_cierra(T); T->fila = 0; }
            tabla_hijos(T, k);
            if (d == D_TABLE_GROUP) { tabla_cierra(T); T->fila = 0; }
            k->lm = 0; B->todo -= nue + yo; return;
        }
        if (d == D_TABLE_CAPTION && !T->dentro) {
            tabla_cierra(T); T->fila = 0; if (nue) clear_boxes(k);
            suelta_caja(L, k); B->todo += nue;
            struct wbox *cap = mkbox(B, k, k->st, BK_BLOCK);
            if (cap) { cap->tab_sub = TS_CAPTION; cap->flags |= BF_BFC; addchild(T->tb, cap); tabla_cb(B, cap, k->st); build_content(B, cap, k, 0); B->cb = T->cb0; B->cbf = T->cbf0; }
            k->lm = 0; B->todo -= nue; return;
        }
        if (d == D_TABLE_ROW && !T->dentro) {
            tabla_cierra(T); if (nue) clear_boxes(k);
            suelta_caja(L, k); struct wbox *r = mkbox(B, k, k->st, BK_TROW); if (!r) return;
            B->todo += nue + yo; addchild(T->tb, r); T->fila = r; T->dentro = 1;
            struct wbox *cb = T->cb0, *cbf = T->cbf0; tabla_cb(B, r, k->st); T->cb0 = B->cb; T->cbf0 = B->cbf;
            struct wnode *h = T->host; T->host = k; tabla_hijos(T, k); tabla_cierra(T); T->host = h;
            T->fila = 0; T->dentro = 0; B->cb = T->cb0 = cb; B->cbf = T->cbf0 = cbf;
            k->lm = 0; B->todo -= nue + yo; return;
        }
        if (d == D_TABLE_CELL) {
            tabla_cierra(T);
            struct wbox *f = tabla_fila(T); if (!f) return;
            struct wbox *c = L->inc && !(T->tb->node && (T->tb->node->lm & LM_YO)) ? reusa(B, k, f) : 0; if (c) { addchild(f, c); return; }
            if (nue) clear_boxes(k);
            suelta_caja(L, k); c = tabla_celda(T, k, k->st); if (!c) return;
            B->todo += nue; const char *cs = wd_attr(k, "colspan"), *rs = wd_attr(k, "rowspan");
            if (cs) c->colspan = wclamp(wu_atoi(cs), 1, 64);
            if (rs) c->rowspan = wclamp(wu_atoi(rs), 1, 64);
            tabla_cb(B, c, k->st); build_content(B, c, k, 0); B->cb = T->cb0; B->cbf = T->cbf0;
            c->fin = L->ultima; k->lm = 0; B->todo -= nue; return;
        }
    }
    if (!T->abierta) {                                              /* lo demas, a la celda anonima que haya abierta */
        struct wbox *c = tabla_celda(T, 0, est_anon(L, T->tb->st)); if (!c) return;
        c->flags |= BF_ANON; T->C.B = B; T->C.b = c; T->C.host = T->host; T->C.need_blocks = 1; T->C.lcount = 1; T->abierta = 1; B->todo++;
    }
    emit_node(&T->C, k, 0);
}
static void tabla_hijos(struct wtab *T, struct wnode *n)
{
    struct wbld *B = T->B; if (B->depth > MAXD || web_stack_left() < 6000) return;
    B->depth++;
    struct wnode *pb = pse_of(n, 0), *pa = pse_of(n, 1), *h = slot_host(n);
    if (pb) tabla_pon(T, pb);
    if (n->shadow && !wl181_off()) { for (struct wnode *c = n->shadow->first; c; c = c->next) tabla_pon(T, c); }
    else if (h) {
        const char *nm = wd_attr(n, "name"); int hay = 0; for (struct wnode *c = h->first; c; c = c->next) if (slot_takes(c, nm)) { tabla_pon(T, c); hay = 1; }
        if (!hay) for (struct wnode *c = n->first; c; c = c->next) tabla_pon(T, c);
    } else for (struct wnode *c = n->first; c; c = c->next) tabla_pon(T, c);
    if (pa) tabla_pon(T, pa);
    B->depth--;
}
static struct wtab *tabla_abre(struct wbld *B, struct wbox *tb, struct wnode *host)
{
    struct wtab *T = (struct wtab *)wa_zalloc(&B->L->ar, sizeof *T); if (!T) return 0;
    T->B = B; T->tb = tb; T->host = host; T->cb0 = B->cb; T->cbf0 = B->cbf; return T;
}
static void suelta_tabla(struct wcont *C) { struct wtab *T = C->tab; if (T) { C->tab = 0; tabla_cierra(T); C->B->todo--; } }      /* se acabo la tabla anonima */
static void flush_run(struct wcont *C)
{
    struct wbld *B = C->B; struct wlay *L = B->L; suelta_tabla(C);
    if (!C->run.n) return;
    struct wii *src = C->run.p; int cnt = C->run.n;
    if (C->need_blocks) {
        int only_ws = 1;
        for (int i = 0; i < cnt; i++) {
            if (src[i].type == II_TEXT) { for (uint32_t k = 0; k < src[i].len; k++) if (src[i].txt[k] != ' ' && src[i].txt[k] != '\n') { only_ws = 0; break; } }
            else if (src[i].type == II_FLOAT || src[i].type == II_ABS) only_ws = 0;
            else if (src[i].type != II_OPEN && src[i].type != II_CLOSE) only_ws = 0;
        }
        if (only_ws) {
            C->run.n = 0; return;
        }
        struct wbox *a = mkbox(B, C->host, C->b->st, BK_BLOCK); if (!a) { C->run.n = 0; return; }
        a->flags |= BF_ANON;
        /* SOMA_347_NAVEGADOR_FLEXANON: el elemento flex/grid anonimo (texto suelto dentro del contenedor) compartia el estilo del
         * contenedor y tomaba su height, flex, order, align-self, min/max y colocacion en rejilla. Con height:30px el texto quedaba
         * arriba aunque el contenedor pidiera align-items:center (boton "Anadenos en Google"). CSS: el anonimo tiene los valores
         * iniciales de esas propiedades; hereda solo las heredables (texto, color, alineacion). */
        if (C->flexlike && a->st && !wl181_off()) a->st = est_anon(L, a->st);
        a->items = (struct wii *)wa_alloc(&L->ar, cnt * sizeof(*a->items)); if (!a->items) { C->run.n = 0; return; }
        memcpy(a->items, src, cnt * sizeof(*a->items)); a->nitems = cnt;
        addchild(C->b, a);
        /* los flotantes/absolutos de la tanda pasan a ser hijos de la caja anonima */
        for (int i = 0; i < cnt; i++) if (a->items[i].box && (a->items[i].type == II_FLOAT || a->items[i].type == II_ABS || a->items[i].type == II_ATOM)) a->items[i].box->parent = a;
    } else {
        C->b->items = (struct wii *)wa_alloc(&L->ar, cnt * sizeof(*C->b->items)); if (!C->b->items) { C->run.n = 0; return; }
        memcpy(C->b->items, src, cnt * sizeof(*C->b->items)); C->b->nitems = cnt;
    }
    C->run.n = 0;
}

static void emit_node(struct wcont *C, struct wnode *c, struct wnode *link);

/* SOMA_188: <slot> dentro de un arbol sombra: su anfitrion (o NULL) y que hijos del anfitrion le tocan */
static struct wnode *slot_host(const struct wnode *n)
{
    if (!n || n->type != WN_ELEM || !n->name || !wu_streq(n->name, "slot")) return 0;
    const struct wnode *a = n->parent; while (a && !wd_is_shadow_root(a)) a = a->parent;
    if (!a) return 0;
    const char *nm = wd_attr(n, "name"); if (nm && !*nm) nm = 0;         /* SOMA_986: si hay dos <slot> con el mismo nombre, el primero se lo queda todo */
    for (const struct wnode *q = a->first; q && q != n;) {
        if (q->type == WN_ELEM && q->name && wu_streq(q->name, "slot")) { const char *m = wd_attr(q, "name"); if (m && !*m) m = 0; if (m == nm || (m && nm && wu_streq(m, nm))) return 0; }
        if (q->first) { q = q->first; continue; }
        while (q && q != a && !q->next) q = q->parent;
        if (!q || q == a) break;
        q = q->next;
    }
    return a->parent;
}
static int slot_takes(const struct wnode *c, const char *slotname)
{
    if (c->type == WN_TEXT) return !slotname || !*slotname;
    if (c->type != WN_ELEM) return 0;
    const char *s = wd_attr(c, "slot");
    if (!slotname || !*slotname) return !s || !*s;
    return s && wu_streq(s, slotname);
}
/* SOMA_188: ::before / ::after activos de un elemento */
/* SOMA_972: la marca de una lista por dentro (list-style-position: inside, y el triangulo de <summary>) es texto de la primera linea */
static void roman_str(int n, char *o, int upper);
static uint32_t marca_num(const struct wstyle *s, int n, char *t)
{
    if (s->list_style == LS_ALPHA || s->list_style == LS_UALPHA) { char q[12]; int k = 0; uint32_t o = 0; for (int v = n > 0 ? n : 1; v > 0 && k < 10; v = (v - 1) / 26) q[k++] = (char)((s->list_style == LS_ALPHA ? 'a' : 'A') + (v - 1) % 26); while (k > 0) t[o++] = q[--k]; t[o] = 0; return o; }
    if (s->list_style == LS_ROMAN || s->list_style == LS_UROMAN) { roman_str(n, t, s->list_style == LS_UROMAN); return wu_strlen(t); }
    uint32_t o = 0; if (s->list_style == LS_DZ && n >= 0 && n < 10) t[o++] = '0';
    o += (uint32_t)wu_itoa(n, t + o); t[o] = 0; return o;
}
static void marca_dentro(struct wcont *C, struct wnode *n)
{
    const struct wstyle *s = n->st; char t[48]; if (s->list_style == LS_NONE) return;
    const char *f = s->list_style == LS_DISC ? "\342\200\242 " : s->list_style == LS_CIRCLE ? "\342\227\246 " : s->list_style == LS_SQUARE ? "\342\226\252 " : s->list_style == LS_CIERRA ? "\342\226\270 " : s->list_style == LS_ABRE ? "\342\226\276 " : 0;
    if (!f) { int k = 1; const char *v = wd_attr(n, "value"); if (v) k = wu_atoi(v); else { for (const struct wnode *q = n->prev; q; q = q->prev) if (q->type == WN_ELEM && q->tag == WT_LI) k++; const char *z = n->parent ? wd_attr(n->parent, "start") : 0; if (z) k += wu_atoi(z) - 1; } uint32_t l = marca_num(s, k, t); t[l++] = '.'; t[l++] = ' '; t[l] = 0; f = t; }
    struct wii it; memset(&it, 0, sizeof it); it.type = II_TEXT; it.st = s; it.txt = wa_strndup(&C->B->L->ar, f, wu_strlen(f)); it.len = wu_strlen(f); if (it.txt) ia_push(&C->run, &it);
}
static void emit_children(struct wcont *C, struct wnode *n, struct wnode *link)
{
    struct wbld *B = C->B;
    if (B->depth > MAXD || web_stack_left() < 6000) return;
    B->depth++;
    struct wnode *pb = pse_of(n, 0), *pa = pse_of(n, 1);
    if (n->type == WN_ELEM && n->st && n->st->list_inside && n == C->host && edisp(n) == D_LIST_ITEM && !C->run.n && !C->b->first) marca_dentro(C, n);
    if (pb) emit_node(C, pb, link);
    if (n->type == WN_ELEM && n->shadow && !wl181_off()) {   /* SOMA_188: shadow DOM: se dibuja el arbol sombra */
        for (struct wnode *c = n->shadow->first; c; c = c->next) emit_node(C, c, link);
    } else if (slot_host(n)) {   /* <slot>: nodos asignados del anfitrion o, si no hay, su contenido por defecto */
        struct wnode *h = slot_host(n); const char *nm = wd_attr(n, "name"); int any = 0;
        for (struct wnode *c = h->first; c; c = c->next) if (slot_takes(c, nm)) { C->hueco = c->type == WN_TEXT ? n : 0; emit_node(C, c, link); C->hueco = 0; any = 1; }
        if (!any) for (struct wnode *c = n->first; c; c = c->next) emit_node(C, c, link);
    } else
    { int cerr = n->tag == WT_DETAILS && !wd_attr(n, "open");             /* SOMA_972: un <details> cerrado solo ensena su <summary> */
      for (struct wnode *c = n->first; c; c = c->next) { if (cerr && !(c->type == WN_ELEM && c->tag == WT_SUMMARY)) { if (B->L->inc && c->type == WN_ELEM) clear_boxes(c); continue; } emit_node(C, c, link); if (cerr) { if (B->L->inc) while ((c = c->next)) if (c->type == WN_ELEM) clear_boxes(c); break; } } }
    if (pa) emit_node(C, pa, link);
    B->depth--;
}

/* SOMA_1319: ::first-letter: la primera letra, con los signos que lleve pegados, sale del texto y va en su propia caja. El resto sigue como texto */
static uint32_t signo_n(const char *t, uint32_t n)                       /* lo que ocupa el signo de puntuacion que hay en t, o 0 */
{
    uint32_t adv; if (!n) return 0;
    uint32_t cp = wu_utf8_next(t, &adv); if (adv > n) return 0;
    return (cp > 0x20 && cp < 0x30 && cp != '$' && cp != '+') || cp == ':' || cp == ';' || cp == '?' || cp == '@' || (cp >= '[' && cp <= ']') || cp == '_' || cp == '{' || cp == '}' || cp == 0xA1 || cp == 0xAB || cp == 0xBB || cp == 0xBF || (cp >= 0x2010 && cp <= 0x2027) || (cp >= 0x2030 && cp <= 0x205E) || (cp >= 0x3001 && cp <= 0x3003) || (cp >= 0x3008 && cp <= 0x3011) ? adv : 0;
}
static void letra_inicial(struct wcont *C, struct wii *it, struct wnode *link)
{
    struct wbld *B = C->B; uint32_t a = 0, z, q, adv; while (a < it->len && (it->txt[a] == ' ' || it->txt[a] == '\n')) a++;
    if (a >= it->len) return;
    for (z = a; (q = signo_n(it->txt + z, it->len - z)) != 0;) z += q;
    if (z >= it->len || it->txt[z] == ' ') { B->ini = 0; return; }      /* solo signos */
    (void)wu_utf8_next(it->txt + z, &adv); z += adv; if (z > it->len) z = it->len;
    while ((q = signo_n(it->txt + z, it->len - z)) != 0) z += q;
    struct wnode *ps = B->ini, *t = (struct wnode *)wa_zalloc(&B->L->ar, sizeof *t); B->ini = 0; if (!t) return;
    t->type = WN_TEXT; t->flags = WNF_PSEUDO | WNF_INDOC; t->parent = ps; t->name = it->txt + a; t->tlen = z - a; ps->first = ps->last = t; ps->box = 0;
    it->todo = B->ini_t = it->txt; it->ntodo = B->ini_n = it->len;
    if (a) { struct wii b = *it; b.len = a; ia_push(&C->run, &b); }
    B->ini_de = it->node; B->ini_b = a; emit_node(C, ps, link); B->ini_de = 0; ps->first = ps->last = 0;
    it->txt += z; it->len -= z; it->base = z;
}
/* hijo "lista de elementos" contable para <ol start> */
static void emit_node(struct wcont *C, struct wnode *c, struct wnode *link)
{
    struct wbld *B = C->B; struct wlay *L = B->L; struct wii it;
    memset(&it, 0, sizeof it);
    if (c->type == WN_TEXT) {
        const struct wnode *p = C->hueco ? C->hueco : c->parent; const struct wstyle *ps = p && p->st ? p->st : C->b->st;   /* SOMA_986: el texto metido en un <slot> es del slot */
        if (!ps || !c->tlen) return;
        if (C->tab) { if (solo_blancos(c)) return; suelta_tabla(C); }
        uint32_t nl; const char *t = norm_text(L, c->name, c->tlen, ps, &nl);
        if (!nl) return;
        it.type = II_TEXT; it.st = ps; it.node = c; it.link = link; it.txt = t; it.len = nl;
        if (B->ini_de) { it.node = B->ini_de; it.base = B->ini_b; it.todo = B->ini_t; it.ntodo = B->ini_n; }
        else if (B->ini && !C->flexlike) letra_inicial(C, &it, link);
        ia_push(&C->run, &it); return;
    }
    if (c->type != WN_ELEM || !c->st) return;
    int d = edisp(c);
    if (d == D_NONE) { limpia_caja(L, c); return; }
    if (c->tag == WT_INPUT) { const char *t = wd_attr(c, "type"); if (t && wu_strieq(t, "hidden")) { limpia_caja(L, c); return; } }
    int nue = L->inc && (c->lm & LM_SUB);      /* SOMA_1036: de nuevas lo de dentro */
    if (d == D_CONTENTS) { if (nue) { clear_boxes(c); B->todo++; } suelta_caja(L, c); emit_children(C, c, c->tag == WT_A && wd_attr(c, "href") ? c : link); c->lm = 0; B->todo -= nue; return; }
    const struct wstyle *s = c->st;
    if (de_tabla(d) && !C->flexlike && !is_float(s) && !is_abs(s) && !is_replaced(c) && !wl181_off()) {
        if (!C->tab) {
            flush_run(C); struct wbox *t = mkbox(B, 0, est_anon(L, C->b->st), BK_TABLE); if (!t) return;
            t->flags |= BF_ANON | BF_BFC; addchild(C->b, t); C->tab = tabla_abre(B, t, C->host); if (!C->tab) return; B->todo++;
        }
        tabla_pon(C->tab, c); return;
    }
    suelta_tabla(C);
    if (!is_float(s) && !is_abs(s) && (c->tag == WT_BR || (!blocklevel(d) && (d != D_INLINE || is_replaced(c))))) B->ini = 0;      /* SOMA_1319: lo primero de la linea no es una letra */
    if (c->tag == WT_BR) { it.type = II_BR; it.st = s; it.node = c; ia_push(&C->run, &it); return; }
    if (c->tag == WT_WBR) return;
    struct wnode *nlink = (c->tag == WT_A && wd_attr(c, "href")) ? c : link;
    int fl = is_float(s) && !C->flexlike, ab = is_abs(s);      /* SOMA_1098_ENCAJE: float no cuenta en un hijo de un flex: con un espacio delante se quedaba en una linea aparte y no crecia */
    int blockish = blocklevel(d) || C->flexlike;
    if (!fl && !ab && d == D_INLINE && !is_replaced(c) && has_block_desc(c, 0)) blockish = 1;
    if (ab || fl) {
        struct wbox *x = build_elem(B, c, C->b, 1); if (!x) return;
        x->flags |= ab ? (s->position == P_FIXED && !x->abs_cb ? (BF_ABS | BF_FIXED) : BF_ABS) : BF_FLOAT;
        if (C->flexlike && ab) flush_run(C);                                     /* SOMA_1019: hijo directo aunque haya un espacio antes: si no, su sitio era el de ese espacio */
        if (C->need_blocks && !C->run.n) { addchild(C->b, x); }
        else { it.type = ab ? II_ABS : II_FLOAT; it.box = x; it.st = s; it.node = c; ia_push(&C->run, &it); }
        return;
    }
    if (blockish) {
        flush_run(C);
        struct wbox *x = build_elem(B, c, C->b, 1); if (!x) return;
        if (d == D_LIST_ITEM) { x->list_n = C->lcount; }
        if (c->tag == WT_LI) { const char *v = wd_attr(c, "value"); if (v) { C->lcount = wu_atoi(v); x->list_n = C->lcount; } C->lcount++; }
        else if (d == D_LIST_ITEM) C->lcount++;
        x->tab_sub = 0; addchild(C->b, x); return;
    }
    if (d == D_INLINE && !is_replaced(c)) {
        if (nue) { clear_boxes(c); B->todo++; }
        suelta_caja(L, c); it.type = II_OPEN; it.st = s; it.node = c; it.link = nlink; ia_push(&C->run, &it); if (s->opacity < 255) C->B->L->op_linea = 1;
        emit_children(C, c, nlink);
        memset(&it, 0, sizeof it); it.type = II_CLOSE; it.st = s; it.node = c; it.link = nlink; ia_push(&C->run, &it); c->lm = 0; B->todo -= nue;
        return;
    }
    /* atomo en linea: inline-block, inline-flex, inline-table, reemplazado */
    struct wbox *x = build_elem(B, c, C->b, 0); if (!x) return;
    it.type = II_ATOM; it.box = x; it.st = s; it.node = c; it.link = nlink; ia_push(&C->run, &it);
}

static void build_table(struct wbld *B, struct wbox *tb, struct wnode *n);

static void build_content(struct wbld *B, struct wbox *b, struct wnode *n, int flexlike)
{
    if (B->depth > MAXD || web_stack_left() < 6000) return;
    struct wcont C; memset(&C, 0, sizeof C); C.B = B; C.b = b; C.host = n; C.flexlike = flexlike; C.lcount = 1;
    if (n->tag == WT_OL) { const char *s = wd_attr(n, "start"); if (s) C.lcount = wu_atoi(s); }
    /* decide si hay hijos de nivel bloque */
    C.need_blocks = flexlike;
    if (!C.need_blocks) {
        if (has_block_desc(n, -1)) C.need_blocks = 1;
        for (int k = 0; k < 2 && !C.need_blocks; k++) { struct wnode *ps = pse_of(n, k); if (ps && !is_float(ps->st) && !is_abs(ps->st) && blocklevel(edisp(ps))) C.need_blocks = 1; }   /* SOMA_188 */
    }
    struct wnode *const ini0 = B->ini, *const mia = pse_of(n, 2); const int aparte = flexlike || (n->st && (is_float(n->st) || is_abs(n->st) || (n->st->display != D_BLOCK && n->st->display != D_LIST_ITEM)));      /* SOMA_1319 */
    if (mia) B->ini = mia; else if (aparte) B->ini = 0;
    emit_children(&C, n, n->tag == WT_A && wd_attr(n, "href") ? n : 0);
    B->ini = aparte || (mia && B->ini == mia) ? ini0 : 0;      /* solo se mira en el primer bloque de dentro, como en Chrome */
    flush_run(&C);
    if (C.run.p) kfree(C.run.p);
    (void)B;
}

static void build_table(struct wbld *B, struct wbox *tb, struct wnode *n)
{
    struct wtab *T = tabla_abre(B, tb, n); if (T) { tabla_hijos(T, n); tabla_cierra(T); }
    tj_nueva(B->L, tb);                                                  /* SOMA_1126 */
}

static struct wbox *build_elem(struct wbld *B, struct wnode *n, struct wbox *parent, int forced_block)
{
    const struct wstyle *s = n->st; int d = edisp(n); (void)forced_block;
    struct wbox *b = B->L->inc ? reusa(B, n, parent) : 0, *hecha = b; int nue = 0;                /* SOMA_1036 */
    if (b && !is_float(s) && !is_abs(s)) B->ini = 0;                    /* lo que tenga ya va con su letra */
    if (B->L->inc && !b) { if (n->lm & LM_SUB) { nue = 1; clear_boxes(n); B->todo++; } suelta_caja(B->L, n); }
    if (b) { }
    else
    if (is_replaced(n)) {
        b = mkbox(B, n, s, BK_REPL); if (!b) return 0;
        b->flags |= BF_BFC;
        switch (n->tag) {
        case WT_IMG: b->ctl = CTL_IMG; break;
        case WT_SVG: b->ctl = CTL_IMG; b->parent = parent; if (s->en_svg) svg_fuera_haz(B, b, n, 0); break;       /* SOMA_PARCHE_028_UI: <svg> en linea, rasterizado por la pasarela */
        case WT_CANVAS: b->ctl = CTL_CANVAS; break;  /* SOMA_526_CANVAS */
        case WT_SELECT: b->ctl = wl_es_lista(n) ? CTL_LISTA : CTL_SELECT; break;
        case WT_PROGRESS: case WT_METER: b->ctl = CTL_BARRA; break;
        case WT_TEXTAREA: b->ctl = CTL_TEXTAREA; break;
        case WT_INPUT: {
            const char *t = wd_attr(n, "type"); b->ctl = CTL_TEXT;
            if (t) {
                if (wu_strieq(t, "password")) b->ctl = CTL_PASSWORD; else if (wu_strieq(t, "checkbox")) b->ctl = CTL_CHECK; else if (wu_strieq(t, "radio")) b->ctl = CTL_RADIO;
                else if (wu_strieq(t, "submit") || wu_strieq(t, "button") || wu_strieq(t, "reset")) b->ctl = CTL_BTN_INPUT;
                else if (wu_strieq(t, "image")) b->ctl = CTL_IMG; else if (wu_strieq(t, "range")) b->ctl = CTL_RANGE;
                else if (wu_strieq(t, "color")) b->ctl = CTL_COLOR; else if (wu_strieq(t, "file")) b->ctl = CTL_FILE;
                else if (wl_tipo_fecha(n)) b->ctl = CTL_FECHA;
            }
            break; }
        case WT_OBJECT: case WT_EMBED: b->ctl = s->cont_u || objeto_img(n) ? CTL_IMG : CTL_PLACEHOLDER; break;      /* SOMA_1126 */
        default: b->ctl = s->cont_u ? CTL_IMG : CTL_PLACEHOLDER; break;
        }
    } else if (d == D_TABLE || d == D_INLINE_TABLE) {
        b = mkbox(B, n, s, BK_TABLE); if (!b) return 0; b->flags |= BF_BFC;
    } else if (d == D_FLEX || d == D_INLINE_FLEX) {
        b = mkbox(B, n, s, BK_FLEX); if (!b) return 0; b->flags |= BF_BFC;
    } else if (d == D_GRID || d == D_INLINE_GRID) {
        b = mkbox(B, n, s, BK_GRID); if (!b) return 0; b->flags |= BF_BFC;
    } else {
        b = mkbox(B, n, s, BK_BLOCK); if (!b) return 0;
        if (d == D_INLINE_BLOCK || d == D_TABLE_CELL || s->overflow_x || s->overflow_y || is_float(s) || is_abs(s) || s->bfc) b->flags |= BF_BFC;
        if ((s->col_n > 1 || s->col_w > 0) && !wl181_off()) b->flags |= BF_BFC;   /* SOMA_534_COLUMNAS: un multicolumna es un contexto de bloque propio */
    }
    if (b->kind == BK_BLOCK && s->ac_hay && s->align_content != JC_START) b->flags |= BF_BFC;      /* SOMA_1036: con align-content es un contexto propio; se le ponia al colocarlo y a la segunda vez salia de otro ancho */
    b->parent = parent; if (n->tag == WT_SVG && b->abs_chain) { b->esc = 1; for (struct wbox *p = parent; p; p = p->parent) p->esc = 1; }
    if (is_float(s)) b->flags |= BF_FLOAT;
    if (d == D_INLINE || d == D_INLINE_BLOCK || d == D_INLINE_FLEX || d == D_INLINE_TABLE || d == D_INLINE_GRID) b->flags |= BF_INLINE;
    struct wbox *savecb = B->cb, *guarda = savecb;
    struct wbox *savecbf = B->cbf; int suelto = s->position == P_ABSOLUTE || (s->position == P_FIXED && B->cbf && !en_sup(B->L->d, n));   /* SOMA_978: un fijo dentro de algo girado o con filtro se queda dentro */
    if (suelto && s->position == P_FIXED) savecb = B->cbf;
    if (en_sup(B->L->d, n)) savecb = B->L->root;
    if (hecha) { registra(B, b, n, s, savecb, suelto); B->cb = guarda; B->cbf = savecbf; return b; }
    if (s->position == P_RELATIVE || s->position == P_ABSOLUTE || s->position == P_FIXED || s->position == P_STICKY) { if (s->position != P_FIXED) B->cb = b; else B->cb = b; }
    if (atrapa(s)) B->cb = B->cbf = b;
    if (s->position == P_RELATIVE || s->position == P_STICKY) b->flags |= BF_REL;
    registra(B, b, n, s, savecb, suelto);                          /* se registra en el contenedor posicionado */
    int cols = b->kind == BK_BLOCK && (s->col_n > 1 || s->col_w > 0);      /* SOMA_1036: al repartir en columnas se mueve lo de dentro: siempre de nuevas */
    if (cols) { B->todo++; b->esc = 1; for (struct wbox *p = parent; p; p = p->parent) p->esc = 1; }
    if (b->kind == BK_TABLE) build_table(B, b, n);
    else if (b->kind == BK_FLEX || b->kind == BK_GRID) build_content(B, b, n, 1);
    else if (b->kind == BK_BLOCK) build_content(B, b, n, 0);
    B->cb = guarda; B->cbf = savecbf; b->fin = B->L->ultima; n->lm = 0; B->todo -= nue + cols;
    return b;
}

/* ----------------------------- controles de formulario ----------------------------- */
const char *wl_img_src(const struct wnode *n)
{
    if (n->tag == WT_SVG) return wd_attr(n, "data-soma-svg");
    if (n->st && n->st->cont_u) return n->st->cont_u;                    /* SOMA_1100_PAGINA */
    if (n->tag == WT_OBJECT || n->tag == WT_EMBED) return objeto_img(n);
    const char *s = n->isrc ? n->isrc : wd_attr(n, "src");
    if (n->tag == WT_INPUT) return s;
    const char *ds = wd_attr(n, "data-src"); if (!ds) ds = wd_attr(n, "data-original"); if (!ds) ds = wd_attr(n, "data-lazy-src");
    if (ds && *ds && (!s || !*s || wu_starts(s, "data:image/gif") || wu_starts(s, "data:image/svg"))) return ds;
    return s;
}
static void opt_collect(struct wnode *n, struct wnode **out, int *cnt, int max)
{
    for (struct wnode *c = n->first; c; c = c->next) {
        if (c->type != WN_ELEM) continue;
        if (c->tag == WT_OPTION) { if (*cnt < max) out[(*cnt)++] = c; }
        else if (c->tag == WT_OPTGROUP) opt_collect(c, out, cnt, max);
    }
}
int wl_select_count(struct wnode *n) { struct wnode *o[1024]; int c = 0; opt_collect(n, o, &c, 1024); return c; }
struct wnode *wl_select_option(struct wnode *n, int i) { struct wnode *o[1024]; int c = 0; opt_collect(n, o, &c, 1024); return (i >= 0 && i < c) ? o[i] : 0; }
static const char *opt_label(struct wnode *o)
{
    const char *l = wd_attr(o, "label"); if (l && *l) return l;
    for (struct wnode *t = o->first; t; t = t->next) if (t->type == WN_TEXT && t->tlen) {       /* SOMA_1323: sin los blancos de los extremos y con los de en medio en uno: "\n     Espanol\n" salia corrido a la derecha, o no salia */
        const char *q = t->name; int raro = wu_isspace(*q) != 0; for (; *q && !raro; q++) if (wu_isspace(*q) && (*q != ' ' || !q[1] || wu_isspace(q[1]))) raro = 1;
        if (!raro) return t->name;
        static char B[16][400]; static int k; char *b = B[k = (k + 1) & 15]; uint32_t m = 0;
        for (q = t->name; *q && m < sizeof B[0] - 1; q++) if (!wu_isspace(*q)) b[m++] = *q; else if (m && b[m - 1] != ' ') b[m++] = ' ';
        while (m && b[m - 1] == ' ') m--;
        while (m == sizeof B[0] - 1 && m && ((uint8_t)b[m - 1] & 0xC0) == 0x80) m--;
        b[m] = 0; return b;
    }
    l = wd_attr(o, "value"); return l ? l : "";
}
const char *wl_ctl_text(struct wnode *n)
{
    if (n->tag == WT_TEXTAREA) {
        if (n->value) return n->value;
        for (struct wnode *t = n->first; t; t = t->next) if (t->type == WN_TEXT) return t->name;
        return "";
    }
    if (n->tag == WT_SELECT) { struct wnode *o = wl_select_option(n, wl_select_index(n)); return o ? opt_label(o) : ""; }
    if (n->value) return n->value;
    const char *v = wd_attr(n, "value");
    if (n->tag == WT_INPUT) {
        const char *t = wd_attr(n, "type");
        if ((!v || !*v) && t && wu_strieq(t, "submit")) return "Submit";
        if ((!v || !*v) && t && wu_strieq(t, "reset")) return "Reset";
    }
    return v ? v : "";
}
static int attr_px(const struct wnode *n, const char *name, int base, int *is_pct)
{
    const char *v = wd_attr(n, name); *is_pct = 0; if (!v) return -1;
    while (wu_isspace(*v)) v++;
    if (!wu_isdigit(*v)) return -1;
    int x = wu_atoi(v); const char *q = v; while (wu_isdigit(*q) || *q == '.') q++;
    if (*q == '%') { *is_pct = 1; return base >= 0 ? x * base / 100 : -1; }
    return g_wc_zoom != 100 && (!g_wc_zoom_owner || g_wc_zoom_owner()) ? x * g_wc_zoom / 100 : x;   /* SOMA_248_DOC */
}

/* ----------------------------- bordes, margenes y tamanos ----------------------------- */
static int collapse(int a, int b) { if (a >= 0 && b >= 0) return wmax(a, b); if (a < 0 && b < 0) return wmin(a, b); return a + b; }

static void edges(struct wbox *b, int cbw)
{
    const struct wstyle *s = b->st;
    b->pl = b->pr = b->pt = b->pb = b->bl = b->br = b->bt = b->bb = b->ml = b->mr = b->mt = b->mb = 0; b->mauto = 0;
    if (!s || (b->flags & BF_ANON)) { b->mt_eff = 0; b->mb_eff = 0; return; }
    b->pt = wmax(0, lenv(&s->padding[0], cbw, 0)); b->pr = wmax(0, lenv(&s->padding[1], cbw, 0));
    b->pb = wmax(0, lenv(&s->padding[2], cbw, 0)); b->pl = wmax(0, lenv(&s->padding[3], cbw, 0));
    b->bt = s->border_style[0] ? s->border_w[0] : 0; b->br = s->border_style[1] ? s->border_w[1] : 0;
    b->bb = s->border_style[2] ? s->border_w[2] : 0; b->bl = s->border_style[3] ? s->border_w[3] : 0;
    struct wtj *tj; if (b->tab_sub == TS_CELL && b->parent && b->parent->parent && (tj = tj_de(b->parent->parent))) tj_celda(tj, b);      /* SOMA_1126: su parte de las rayas */
    if (b->kind == BK_TABLE && (tj = tj_de(b))) { b->bt = tj->lado[0]; b->br = tj->lado[1]; b->bb = tj->lado[2]; b->bl = tj->lado[3]; b->pt = b->pr = b->pb = b->pl = 0; }
    if (b->tab_sub == TS_CELL) { b->mt = b->mb = b->ml = b->mr = 0; }
    else {
        b->mt = lenv(&s->margin[0], cbw, 0); b->mr = lenv(&s->margin[1], cbw, 0); b->mb = lenv(&s->margin[2], cbw, 0); b->ml = lenv(&s->margin[3], cbw, 0);
        if (s->margin[3].kind == LK_AUTO) b->mauto |= 1;
        if (s->margin[1].kind == LK_AUTO) b->mauto |= 2;
        if (s->margin[0].kind == LK_AUTO) b->mauto |= 4;
        if (s->margin[2].kind == LK_AUTO) b->mauto |= 8;
    }
    b->mt_eff = b->mt; b->mb_eff = b->mb;
}
static int hextra(const struct wbox *b)   /* relleno + borde horizontal (sin margenes) */
{
    const struct wstyle *s = b->st; if (!s || (b->flags & BF_ANON)) return 0;
    const struct wtj *tj = b->kind == BK_TABLE ? tj_de((struct wbox *)b) : 0; if (tj) return tj->lado[1] + tj->lado[3];      /* SOMA_1126 */
    int pl = wmax(0, lenv(&s->padding[3], 0, 0)), pr = wmax(0, lenv(&s->padding[1], 0, 0));
    return pl + pr + (s->border_style[3] ? s->border_w[3] : 0) + (s->border_style[1] ? s->border_w[1] : 0);
}
static int hmargin(const struct wbox *b)
{
    const struct wstyle *s = b->st; if (!s || (b->flags & BF_ANON) || b->tab_sub == TS_CELL) return 0;
    return lenv(&s->margin[3], 0, 0) + lenv(&s->margin[1], 0, 0);
}

/* SOMA_1016_PILA: aparte y sin integrar: su lista de 8 KiB contaba en la pila de cada imagen que se media, aunque no fuese una lista */
static __attribute__((noinline)) int ancho_opciones(struct wnode *n, const struct wstyle *s)
{
    struct wnode *o[1024]; int c = 0, mx = 0; opt_collect(n, o, &c, 1024);
    for (int i = 0; i < c; i++) { const char *l = opt_label(o[i]); int t = (textw64(s, l, wu_strlen(l)) + 63) >> 6; if (t > mx) mx = t; }
    return mx;
}
static void repl_size(struct wlay *L, struct wbox *b, int cbw, int cbh, int *pw, int *ph)
{
    const struct wstyle *s = b->st; struct wnode *n = b->node; int intr = cbw < 0;
    int w = -1, h = -1, nw = 0, nh = 0, aspect = 0, ip;
    if (s->width.kind == LK_VAL && !(intr && s->width.pct)) w = lenv(&s->width, intr ? 0 : cbw, 0);
    else if (s->width.kind != LK_VAL && !s->w_hay && b->ctl != CTL_CANVAS) { int x = attr_px(n, "width", intr ? -1 : cbw, &ip); if (x >= 0) w = x; }
    if (s->height.kind == LK_VAL && !(s->height.pct && cbh < 0)) h = lenv(&s->height, cbh < 0 ? 0 : cbh, 0);
    else if (s->height.kind != LK_VAL && !s->h_hay && b->ctl != CTL_CANVAS) { int x = attr_px(n, "height", cbh, &ip); if (x >= 0) h = x; }
    /* SOMA_PARCHE_028_UI: con el ancho puesto por CSS y el alto automatico, los atributos width/height solo dan la proporcion
     * (como en los navegadores actuales): evita fotos estiradas con img{width:100%;height:auto} */
    int ar_w = 0, ar_h = 0;
    if (b->ctl == CTL_IMG || b->ctl == CTL_CANVAS || n->tag == WT_VIDEO) {                  /* SOMA_967: los atributos dan la proporcion mientras no se sepa la de verdad */
        int aw = attr_px(n, "width", -1, &ip), ah = attr_px(n, "height", -1, &ip); if (aw > 0 && ah > 0) { ar_w = aw; ar_h = ah; }
        if (n->tag == WT_SVG && (aw <= 0 || ah <= 0)) {
            const char *vb = wd_attr(n, "viewBox"); if (!vb) vb = wd_attr(n, "viewbox"); int64_t v[4] = { 0, 0, 0, 0 }; int k = 0; for (; vb && *vb && k < 4; k++) { while (*vb && (wu_isspace(*vb) || *vb == ',')) vb++; int32_t q; if (!wc_numero(&vb, &q)) break; v[k] = q; }
            if (k == 4 && v[2] > 0 && v[3] > 0) { ar_w = (int)(v[2] > 1000000 ? v[2] / 1000 : v[2]); ar_h = (int)(v[2] > 1000000 ? v[3] / 1000 : v[3]); if (ar_h < 1) ar_h = 1; if (w < 0 && h < 0) { const char *wa; if (aw > 0) w = aw; else if (intr) w = (s->width.kind == LK_VAL && s->width.pct) || (s->width.kind != LK_VAL && !s->w_hay && (wa = wd_attr(n, "width")) && wu_strchr(wa, '%')) ? zpx(300) : 0; else w = wmax(0, cbw - hextra(b) - hmargin(b)); if (s->box_sizing) w += hextra(b); } }
        }
    }
    if (s->box_sizing && w >= 0) w = wmax(0, w - hextra(b));
    if (s->box_sizing && h >= 0 && !wl181_off()) h = wmax(0, h - (b->pt + b->pb + b->bt + b->bb));   /* SOMA_188: border-box tambien en el alto */
    int px = s->font_px, lh = wc_line_px(s);
    switch (b->ctl) {
    case CTL_IMG: {
        struct wimginfo ii; const char *src = wl_img_src(n);
        /* SOMA_152B: si el CSS/atributos ya fijan ancho y alto, el tamano natural no cambia la maquetacion */
        if (src && img_info_need(L, src, &ii, w < 0 || h < 0, w, h) && ii.state == 2 && ii.w > 0 && ii.h > 0) { nw = ii.w; nh = ii.h; aspect = 1; if (n->idens > 0) { nw = wmax(1, (int)((int64_t)nw * 1000 / n->idens)); nh = wmax(1, (int)((int64_t)nh * 1000 / n->idens)); }
            if (ii.ratio_only && w < 0 && h < 0 && !wl181_off()) w = intr ? 0 : wmax(0, cbw - hextra(b));   /* SOMA_188: SVG solo con proporcion: ancho disponible; SOMA_1126: lo que se ajusta a su contenido no cuenta con el (antes, 300: los iconos salian enormes) */
        }
        else if (src && ii.state == 3 && n->tag != WT_SVG) { const char *alt = wd_attr(n, "alt"); nw = alt ? textw(s, alt, wu_strlen(alt)) + 4 : 0; nh = alt && *alt ? lh + 2 : 0; if (w < 0 && h < 0 && !alt) { nw = zpx(16); nh = zpx(16); } }
        else if (w < 0 && h < 0) { nw = 0; nh = 0; }
        if (n->tag == WT_SVG && !(ar_w > 0)) { nw = zpx(300); nh = zpx(150); aspect = 0; }      /* SOMA_1126: sin viewBox ni medidas, 300 x 150 */
        if (!aspect && ar_w > 0 && ar_h > 0) { nw = ar_w; nh = ar_h; aspect = 1; if (src && w < 0 && h < 0 && n->tag != WT_SVG) { nw = nh = 0; } }
        break; }
    /* SOMA_1299_IMAGENES: en un <canvas>, width y height dicen cuantos puntos tiene, no lo que ocupa: si el CSS pone un lado, el otro sale de la proporcion (antes, con
     * "width: 100%" se quedaba con el alto del atributo y todo lo dibujado salia estirado) */
    case CTL_CANVAS: { const char *a = wd_attr(n, "width"), *c = wd_attr(n, "height"); nw = zpx(a && wu_isdigit(*a) ? wclamp(wu_atoi(a), 0, 32767) : 300); nh = zpx(c && wu_isdigit(*c) ? wclamp(wu_atoi(c), 0, 32767) : 150); aspect = nw > 0 && nh > 0; break; }      /* SOMA_1336: lo que ocupa va con el zoom; sus puntos, no */
    case CTL_TEXT: case CTL_PASSWORD: {
        const char *sz = wd_attr(n, "size"); int c = sz ? wclamp(wu_atoi(sz), 1, 200) : 20;
        if (wl181_off()) { nw = c * ((wf_cp_adv64('0', px, fontfl(s)) * 87 / 100 + 32) >> 6); nh = lh; break; }
        /* SOMA_188: como Chrome (LayoutTextControlSingleLine): size x ancho medio + (ancho maximo - ancho medio), medido con Liberation Sans */
        if (s->mono) nw = ((c - 1) * px * 602 + px * 1700 + 500) / 1000; else nw = ((c - 1) * px * 574 + px * 2190 + 500) / 1000;
        nh = lh; break; }
    case CTL_CHECK: case CTL_RADIO: nw = nh = s->sin_ap ? 0 : zpx(13); break;
    case CTL_LISTA: lista_mide(n, s, &nw, &nh); break;
    case CTL_FECHA: nw = fecha_ancho(wl_tipo_fecha(n), s); nh = lh + 2; break;
    case CTL_BARRA: nw = n->tag == WT_PROGRESS ? px * 10 : px * 5; nh = px; break;
    case CTL_BTN_INPUT: { char tt[400]; const char *t = ctl_mayus(s, wl_ctl_text(n), tt, sizeof tt); nw = textw(s, t, wu_strlen(t)); nh = lh; break; }
    case CTL_RANGE: nw = zpx(129); nh = zpx(16); break;
    case CTL_COLOR: nw = zpx(38); nh = zpx(15); break;
    case CTL_FILE: { const struct wstyle *k = wc_parte(L->css, s, PT_ARCHIVO); nw = zpx(260); nh = lh; if (k) { int a, d; txt_metrics(k, &a, &d); int q = a + d + lenv(&k->padding[0], 0, 0) + lenv(&k->padding[2], 0, 0) + k->border_w[0] + k->border_w[2] + lenv(&k->margin[0], 0, 0) + lenv(&k->margin[2], 0, 0); if (q > nh) nh = q; nw = textw(k, wd_attr(n, "multiple") ? "Elegir archivos" : "Elegir archivo", wd_attr(n, "multiple") ? 15 : 14) + lenv(&k->padding[1], 0, 0) + lenv(&k->padding[3], 0, 0) + k->border_w[1] + k->border_w[3] + lenv(&k->margin[1], 0, 0) + lenv(&k->margin[3], 0, 0) + textw(s, "Ning\303\272n archivo seleccionado", 28) + 2; } break; }                       /* SOMA_823_SUBIR: los textos en espanol son mas largos */
    case CTL_SELECT: {
        int mx = ancho_opciones(n, s);
        if (wl181_off()) { nw = (mx ? mx : 40) + 22; nh = lh; break; }
        { const int a = asc_de(s), d = dsc_de(s); if (s->sin_ap) { nw = mx ? mx : zpx(40); nh = a + d; break; }      /* SOMA_1303: el alto es el de la letra, diga lo que diga line-height; 4 delante, y detras la flecha */
        nw = (mx ? mx : zpx(40)) + zpx(20); nh = a + d + zpx(2); break; } }   /* SOMA_188: sin relleno de UA (como Chrome): hueco de la flecha y margen interno */
    case CTL_TEXTAREA: {
        const char *cs = wd_attr(n, "cols"), *rs = wd_attr(n, "rows"); int cols = cs ? wclamp(wu_atoi(cs), 1, 300) : 20, rows = rs ? wclamp(wu_atoi(rs), 1, 100) : 2;
        if (wl181_off()) { nw = cols * ((wf_cp_adv64('0', px, fontfl(s)) * 87 / 100 + 32) >> 6); nh = rows * lh; break; }
        nw = cols * (s->mono ? (px * 602 + 500) / 1000 : (px * 574 + 500) / 1000) + zpx(15); nh = rows * lh;
        if (s->campo_auto) { const char *t = wl_ctl_text(n); if (!*t && wd_attr(n, "placeholder")) t = wd_attr(n, "placeholder"); int k = campo_filas(n, t, wmax(8, w >= 0 ? w : cbw > 0 ? cbw - b->pl - b->pr - b->bl - b->br : nw)); nh = wmax(1, rs ? wmax(rows, k) : k) * lh; }
        break; }   /* SOMA_188: cols x ancho medio (entero) + barra de 15px (como Chrome) */
    default:
        nw = zpx(300); nh = zpx(n->tag == WT_AUDIO ? 54 : 150);
        if (n->tag == WT_VIDEO) {                                         /* SOMA_1032_VIDEO: lo que mide el video, o su portada mientras no se haya visto nada de el */
            struct wimginfo ii; const char *po = n->f2 & F2_V_YA ? 0 : wd_attr(n, "poster");
            if (po && *po && img_info_need(L, po, &ii, w < 0 || h < 0, w, h) && ii.state == 2 && ii.w > 0 && ii.h > 0) { nw = ii.w; nh = ii.h; aspect = 1; }
            else if (n->idens) { nw = zpx(n->idens >> 16); nh = zpx(n->idens & 0xFFFF); aspect = 1; }
            else if (ar_w > 0 && ar_h > 0) { nw = ar_w; nh = ar_h; aspect = 1; }
        }
        if (n->tag == WT_EMBED || n->tag == WT_OBJECT) { nw = 0; nh = 0; }
        break;
    }
    if (s->ar_w && s->ar_h && !wl181_off() && (b->ctl == CTL_IMG || b->ctl == CTL_CANVAS || n->tag == WT_VIDEO || n->tag == WT_IFRAME || n->tag == WT_OBJECT || n->tag == WT_EMBED)) {   /* SOMA_181: aspect-ratio explicito sobre la proporcion natural */
        if (w >= 0 && h < 0) { h = (int)((int64_t)w * s->ar_h / s->ar_w); }
        else if (h >= 0 && w < 0) { w = (int)((int64_t)h * s->ar_w / s->ar_h); }
        else if (w < 0 && h < 0 && nw > 0) { w = nw; h = (int)((int64_t)nw * s->ar_h / s->ar_w); }
    }
    const int alto_at = h >= 0 && s->height.kind != LK_VAL && !s->h_hay;      /* el alto lo pone el atributo: no se ajusta a la proporcion */
    if (w < 0 && h < 0) { w = nw; h = nh; }
    else if (w < 0) { w = (aspect && nh > 0) ? (int)((int64_t)h * nw / nh) : nw; }
    else if (h < 0) { h = (aspect && nw > 0) ? (int)(((int64_t)w * nh + (b->ctl == CTL_CANVAS ? nw / 2 : 0)) / nw) : (ar_w > 0 ? (int)((int64_t)w * ar_h / ar_w) : nh); }
    const int qw = s->box_sizing ? hextra(b) : 0, qh = s->box_sizing ? b->pt + b->pb + b->bt + b->bb : 0;      /* SOMA_1124: con border-box, min y max cuentan relleno y borde: <input> y <img> salian mas anchos */
    int minw = s->min_w.kind == LK_VAL ? wmax(0, lenv(&s->min_w, intr ? 0 : cbw, 0) - qw) : 0;
    if (s->max_w.kind == LK_VAL && !(intr && s->max_w.pct)) {
        int mw = wmax(0, lenv(&s->max_w, intr ? 0 : cbw, 0) - qw);
        if (w > mw) { if (aspect && s->height.kind != LK_VAL && !alto_at && w > 0) h = (int)((int64_t)h * mw / w); w = mw; }
    }
    const int nula = aspect && nw > 0 && nh > 0 && w <= 0 && h <= 0 && s->width.kind != LK_VAL && s->height.kind != LK_VAL;      /* SOMA_1126: a cero y con proporcion: min-width y min-height ponen el otro lado */
    if (w < minw) { if (nula) h = (int)((int64_t)minw * nh / nw); else if (aspect && w > 0 && s->height.kind != LK_VAL && !alto_at) h = (int)((int64_t)h * minw / w); w = minw; }
    if (s->max_h.kind == LK_VAL && !(s->max_h.pct && cbh < 0)) { int mh = wmax(0, lenv(&s->max_h, cbh < 0 ? 0 : cbh, 0) - qh); if (h > mh) { if (aspect && s->width.kind != LK_VAL && h > 0) w = (int)((int64_t)w * mh / h); h = mh; } }      /* SOMA_1098_ENCAJE: tambien en %: img { max-height: 100% }, la de todos los catalogos */
    if (s->min_h.kind == LK_VAL && !(s->min_h.pct && cbh < 0) && !(intr && s->min_h.pct)) { int mh = wmax(0, lenv(&s->min_h, cbh < 0 ? 0 : cbh, 0) - qh); if (h < mh) { if (nula && !h) w = wmax(w, (int)((int64_t)mh * nw / nh)); else if (aspect && s->width.kind != LK_VAL && h > 0) w = (int)((int64_t)w * mh / h); h = mh; } }
    *pw = wmax(0, w); *ph = wmax(0, h);
}

static void intrinsic(struct wlay *L, struct wbox *b);
static int repl_encoge(const struct wbox *b) { return b->ctl == CTL_IMG || b->ctl == CTL_CANVAS || (b->node && (b->node->tag == WT_VIDEO || b->node->tag == WT_IFRAME)); }      /* SOMA_1032: el ancho en % los encoge con su contenedor: tambien los videos */

static int hextra_half(const struct wstyle *s, int right)   /* margen+relleno+borde de un elemento en linea, lado izq(0)/der(1) */
{
    int i = right ? 1 : 3;
    return lenv(&s->margin[i], 0, 0) + wmax(0, lenv(&s->padding[i], 0, 0)) + (s->border_style[i] ? s->border_w[i] : 0);
}

static void outer_mm(const struct wbox *c, int *omin, int *omax);
/* SOMA_976_EMOJI: donde se puede cortar una linea, igual al medir y al colocar (comprobado signo a signo con Chrome). Devuelve donde acaba el trozo que
 * empieza en pos (que no es un blanco); *suelto = 1 si se puede cortar tambien antes y despues: ideogramas y emoji */
static int ideo(uint32_t c) { return (c >= 0x2E80 && c < 0xA000) || (c >= 0xAC00 && c < 0xD7B0) || (c >= 0xF900 && c < 0xFB00) || (c >= 0xFF00 && c < 0xFFF0) || (c >= 0x1F000 && c < 0x20000) || (c >= 0x20000 && c < 0x40000) || c == 0x2705 || c == 0x274C || c == 0x2B50 || c == 0x2728 || c == 0x26A1; }
static int no_empieza(uint32_t c) { return c == '!' || c == '?' || c == ',' || c == '.' || c == ':' || c == ';' || c == ')' || c == ']' || c == '}' || c == 0xBB || c == 0x201D || c == 0x2019 || c == 0x2026 || c == 0x3001 || c == 0x3002 || c == 0x300D || c == 0x300F || c == 0x3011 || c == 0x3015 || c == 0x300B || c == 0x3009 || c == 0xFF01 || c == 0xFF09 || c == 0xFF0C || c == 0xFF0E || c == 0xFF1A || c == 0xFF1B || c == 0xFF1F || c == 0x30FB || c == 0x30FC || c == 0x3063 || c == 0x3083 || c == 0x3085 || c == 0x3087; }
static int no_acaba(uint32_t c) { return c == 0x3008 || c == 0x300A || c == 0x300C || c == 0x300E || c == 0x3010 || c == 0x3014 || c == 0xFF08; }
static uint32_t pieza(const char *t, uint32_t len, uint32_t pos, int todo, int *suelto)
{
    uint32_t adv, cp = wu_utf8_next(t + pos, &adv), s0 = pos; *suelto = 0;
    if (todo) return pos + (adv ? adv : 1);
    if (cp == 0x2014) { *suelto = 1; return pos + adv; }
    if (ideo(cp)) {
        *suelto = 1; pos += wf_grupo(t + pos, len - pos);
        while (pos < len && t[pos] != ' ' && t[pos] != '\n') { uint32_t c2 = wu_utf8_next(t + pos, &adv); if (no_acaba(cp) || no_empieza(c2)) { pos += no_acaba(cp) ? wf_grupo(t + pos, len - pos) : adv; cp = c2; } else break; }
        return pos;
    }
    while (pos < len && t[pos] != ' ' && t[pos] != '\n') {
        cp = wu_utf8_next(t + pos, &adv); if (pos > s0 && (ideo(cp) || cp == 0x2014)) break;
        pos += adv ? adv : 1; if (pos >= len || (uint8_t)t[pos] <= ' ') continue;
        if (cp == '-') { if (pos > s0 + 1 && (wu_isalnum((uint8_t)t[pos]) || (uint8_t)t[pos] >= 0xC3)) break; }
        else if (cp == '?') { if (wu_isalnum((uint8_t)t[pos])) break; }
        else if (cp == 0xAD || cp == 0x200B || cp == 0x2013 || cp == 0x2026) { if (!no_empieza(wu_utf8_next(t + pos, &adv))) break; }
    }
    return pos;
}
static void intr_items(struct wlay *L, struct wbox *b)
{
    int cur = 0, mx = 0, mn = 0; int sp_pend = 0;                         /* en 1/64 */
    int flsum = 0;   /* SOMA_346: flotantes de la linea (en max-content van uno al lado de otro, junto al texto) */
    /* SOMA_349: min-content = el tramo mas ancho entre dos oportunidades de corte (run0 = donde empieza el tramo actual). Antes un
     * texto nowrap tomaba el ancho de TODA la linea desde el principio: el icono a[target=_blank]:after{white-space:nowrap} de PyPI
     * hacia el parrafo entero inquebrantable (865 px de minimo en vez de 122) y la tabla del pie se desbordaba. */
    int run0 = 0, brk = 0;
    for (int i = 0; i < b->nitems; i++) {
        struct wii *it = &b->items[i];
        switch (it->type) {
        case II_TEXT: {
            const struct wstyle *st = it->st; int pre = st->white_space == WS_PRE || st->white_space == WS_PRE_WRAP, nw = st->white_space == WS_NOWRAP || st->white_space == WS_PRE;
            uint32_t pos = 0; struct { uint32_t s, n; int kind; } k; int wsw = spacew64(st);
            while (pos < it->len) {
                uint32_t s0 = pos; k.kind = 0; int cjk = 0, corte = 0;
                if (it->txt[pos] == '\n') { k.kind = 2; pos++; }
                else if (it->txt[pos] == ' ') { while (pos < it->len && it->txt[pos] == ' ' && (pre || pos == s0)) pos++; k.kind = 1; }
                else {
                    pos = pieza(it->txt, it->len, pos, 0, &cjk);
                    if (!cjk && pos < it->len && it->txt[pos] != ' ' && it->txt[pos] != '\n') corte = 1;
                }
                k.s = s0; k.n = pos - s0;
                if (k.kind == 2) { mx = wmax(mx, cur + flsum); cur = 0; sp_pend = 0; run0 = 0; brk = 0; continue; }
                if (k.kind == 1) {
                    if (pre) { cur += (int)k.n * wsw; if (!nw) { run0 = cur; brk = 0; } else mn = wmax(mn, cur - run0); }
                    else { if (cur > 0) sp_pend = wsw; if (!nw) brk = 1; }
                    continue;
                }
                int w = textw64(st, it->txt + k.s, k.n);
                if (sp_pend && cur > 0) { cur += sp_pend; } sp_pend = 0;
                if (brk || (cjk && !nw)) { run0 = cur; brk = 0; }
                cur += w;
                if (!nw && (st->word_break == 1 || st->word_break == 3)) { mn = wmax(mn, wmin(w, st->font_px * 64)); run0 = cur; } else mn = wmax(mn, cur - run0);
                if ((cjk || corte) && !nw) brk = 1;
            }
            break; }
        case II_OPEN: { cur += hextra_half(it->st, 0) * 64; break; }
        case II_CLOSE: { cur += hextra_half(it->st, 1) * 64; break; }
        case II_BR: mx = wmax(mx, cur + flsum); if (it->st && it->st->clear) flsum = 0; cur = 0; sp_pend = 0; run0 = 0; brk = 0; break;
        case II_ATOM: case II_FLOAT: {
            struct wbox *x = it->box; if (!x) break; intrinsic(L, x);
            /* SOMA_346_NAVEGADOR_RENDER: con su ancho fijo si lo tiene (antes solo el del contenido: un <li style="width:100px"> vacio
             * media 0), y los flotantes se suman en max-content (antes el mayor). Un menu de <li> flotantes dentro de un elemento flex
             * (El Bierzo Digital) media lo que el mas ancho y los puntos del menu caian uno debajo de otro. */
            int xi, xo; outer_mm(x, &xi, &xo); xi *= 64; xo *= 64;
            if (it->type == II_FLOAT) { if (x->st && x->st->clear) { mx = wmax(mx, cur + flsum); flsum = 0; } flsum += xo; mn = wmax(mn, xi); }
            else { if (sp_pend && cur > 0) cur += sp_pend; sp_pend = 0; run0 = cur; cur += xo; mn = wmax(mn, xi); run0 = cur; brk = 0; }   /* se puede cortar antes y despues */
            break; }
        default: break;
        }
    }
    mx = wmax(mx, cur + flsum); b->imax = ceil64(mx); b->imin = ceil64(mn); if (b->imin > b->imax) b->imax = b->imin;
}

static int alto_css(const struct wbox *c, int cbh);   /* web_flex.inc */
/* ----------------------------- tablas: columnas ----------------------------- */
struct wtcol { int mn, mx, fixed, pct; };
static int tbl_spacing(const struct wbox *t) { return t->st->border_collapse ? 0 : t->st->spacing_h; }

/* d de mas entre las span columnas de una celda: para el minimo, primero hasta lo que cada una querria; el resto, en proporcion a lo que quiere (las de
 * ancho dicho, solo si no hay otras) */
static void reparte_col(struct wtcol *c, int span, int d, int maximo)
{
    int fijas = 0; for (int i = 0; i < span; i++) fijas += c[i].fixed > 0; if (fijas == span) fijas = 0;
#define VALE(i) (!fijas || !c[i].fixed)
    if (!maximo) {
        int64_t h = 0; for (int i = 0; i < span; i++) if (VALE(i) && c[i].mx > c[i].mn) h += c[i].mx - c[i].mn;
        if (h > 0) { int k = d < h ? d : (int)h, dado = 0; int64_t ac = 0, ad = 0; for (int i = 0; i < span; i++) if (VALE(i) && c[i].mx > c[i].mn) { ac += c[i].mx - c[i].mn; int64_t t = ac * k / h; c[i].mn += (int)(t - ad); dado += (int)(t - ad); ad = t; } d -= dado; }
    }
    if (d <= 0) return;
    int64_t w = 0, ac = 0, ad = 0; int n = 0; for (int i = 0; i < span; i++) if (VALE(i)) { w += c[i].mx; n++; }
    for (int i = 0; i < span; i++) if (VALE(i)) { ac += w ? c[i].mx : 1; int64_t t = ac * d / (w ? w : n); if (maximo) c[i].mx += (int)(t - ad); else c[i].mn += (int)(t - ad); ad = t; }
#undef VALE
}
static int table_cols(struct wlay *L, struct wbox *t, int cw, struct wtcol *cols)
{
    memset(cols, 0, sizeof(struct wtcol) * MAXCOLS);
    int ncols = tabla_sitios(t);
    /* SOMA_1013: primero las celdas de una columna y luego las que cogen mas, de menos a mas; lo que les falta se reparte segun lo que pide cada columna */
    int sp = tbl_spacing(t), sig = 1;
    for (int span0 = 1; span0; span0 = sig) {
        sig = 0;
        for (struct wbox *r = t->first; r; r = r->next) {
            if (r->kind != BK_TROW) continue;
            for (struct wbox *c = r->first; c; c = c->next) {
                if (c->colspan != span0) { if (c->colspan > span0 && (!sig || c->colspan < sig)) sig = c->colspan; continue; }
                if (c->col >= MAXCOLS) continue;
                edges(c, cw); intrinsic(L, c);
                int ex = c->pl + c->pr + c->bl + c->br; int mn = c->imin + ex, mx = c->imax + ex;
                const struct wstyle *s = c->st; int fixedw = -1, pct = 0;
                if (s->width.kind == LK_VAL) { if (s->width.pct && !s->width.px) pct = s->width.pct; else fixedw = s->width.px + (s->box_sizing ? 0 : ex); }
                /* SOMA_988: min-width y max-width de las celdas */
                int lo = s->min_w.kind == LK_VAL && !s->min_w.pct ? s->min_w.px + (s->box_sizing ? 0 : ex) : 0, hi = s->max_w.kind == LK_VAL && !s->max_w.pct ? s->max_w.px + (s->box_sizing ? 0 : ex) : BIG;
                if (mx > hi) mx = hi;
                if (mn > hi) mn = hi;
                if (mn < lo) mn = lo;
                if (mx < mn) mx = mn;
                if (fixedw >= 0) { if (fixedw < mn) fixedw = mn; mx = fixedw; }
                if (c->colspan == 1) {
                    struct wtcol *k = &cols[c->col];
                    if (mn > k->mn) k->mn = mn;
                    if (mx > k->mx) k->mx = mx;
                    if (fixedw >= 0 && fixedw > k->fixed) k->fixed = fixedw;
                    if (pct > k->pct) k->pct = pct;
                } else {
                    int span = wmin(c->colspan, ncols - c->col); if (span < 1) continue;
                    int smn = 0, smx = 0; for (int k = 0; k < span; k++) { const struct wtcol *q = &cols[c->col + k]; smn += wmax(q->mn, q->fixed); smx += wmax(q->mx, q->fixed); }
                    smn += sp * (span - 1); smx += sp * (span - 1);
                    if (mx > smx) reparte_col(cols + c->col, span, mx - smx, 1);
                    if (mn > smn) reparte_col(cols + c->col, span, mn - smn, 0);
                    if (pct && span) for (int k = 0; k < span; k++) if (!cols[c->col + k].pct) cols[c->col + k].pct = pct / span;
                }
            }
        }
    }
    if (t->tj) for (int i = 0; i < ncols && i < t->tj->ncu; i++) {      /* SOMA_1126: el ancho de <col> cuenta como el de una celda mas */
        const struct wlen *w = tj_ancho(t->tj, i); if (!w) continue;
        if (w->pct && !w->px) cols[i].pct = wmax(cols[i].pct, w->pct); else if (w->px > 0) { cols[i].fixed = wmax(cols[i].fixed, w->px); cols[i].mx = wmax(cols[i].mx, w->px); }
    }
    for (int i = 0; i < ncols; i++) { if (cols[i].mx < cols[i].mn) cols[i].mx = cols[i].mn; if (cols[i].fixed && cols[i].fixed < cols[i].mn) cols[i].fixed = cols[i].mn; }
    return ncols;
}

/* ----------------------------- tamanos intrinsecos ----------------------------- */
static int64_t wmin64(int64_t a, int64_t b) { return a < b ? a : b; }
/* SOMA_1008: min-content, fit-content (en lo que haya) y max-content */
static int ancho_pal(const struct wlen *l, const struct wbox *c, int hay) { return l->kind == LK_MINC ? c->imin : l->px ? c->imax : wmin(wmax(c->imin, hay), c->imax); }
/* SOMA_1098_ENCAJE: lo mismo un campo, una lista o un deslizador con el ancho en %: al ancho minimo de lo que lo lleva no aporta nada (los dos campos de origen y destino de
 * Google Vuelos pedian 584 puntos y a las fechas les quedaban 57) */
static int ctl_encoge(const struct wbox *c)
{
    const struct wnode *n = c->node; const struct wstyle *s = c->st;
    return n && s && !(c->flags & BF_ANON) && c->kind == BK_REPL && (n->tag == WT_INPUT || n->tag == WT_TEXTAREA || n->tag == WT_SELECT) && s->width.kind == LK_VAL && s->width.pct && !wl181_off();
}
static void outer_mm(const struct wbox *c, int *omin, int *omax)
{
    const struct wstyle *s = c->st; int ex = hextra(c) + hmargin(c);
    *omin = c->imin + ex; *omax = c->imax + ex;
    if (s && !(c->flags & BF_ANON) && s->width.kind == LK_VAL && !s->width.pct) {
        int fw = s->width.px - (s->box_sizing ? hextra(c) : 0); if (fw < 0) fw = 0;
        *omin = *omax = fw + ex;
    }
    if (s && !(c->flags & BF_ANON)) {
        if (s->width.kind == LK_MINC || s->max_w.kind == LK_MINC) *omax = *omin;
        if (s->width.kind == LK_FIT ? s->width.px : s->min_w.kind == LK_FIT && s->min_w.px) *omin = *omax;
    }
    if (c->kind == BK_TABLE && *omin < c->imin + ex && !(s && s->tabla_fija && s->width.kind == LK_VAL)) { *omin = c->imin + ex; if (*omax < *omin) *omax = *omin; }
    if (s && !(c->flags & BF_ANON) && s->max_w.kind == LK_VAL && !s->max_w.pct) { int mw = s->max_w.px - (s->box_sizing ? hextra(c) : 0) + ex; if (*omax > mw) *omax = mw; if (*omin > mw) *omin = mw; }
    if (s && !(c->flags & BF_ANON) && s->min_w.kind == LK_VAL && !s->min_w.pct && s->min_w.px) { int mw = s->min_w.px - (s->box_sizing ? hextra(c) : 0) + ex; if (*omax < mw) *omax = mw; if (*omin < mw) *omin = mw; }   /* SOMA_967 */
    /* SOMA_349: un reemplazado (imagen) con max-width o width en porcentaje es "comprimible" (CSS Sizing 3, 5.2.2): aporta 0 al ancho
     * minimo aunque tenga width fijo. img{width:220px;max-width:100%} en una celda de tabla (PyPI) se quedaba sus 220 px y la columna
     * de texto se estrechaba. */
    if (s && c->kind == BK_REPL && repl_encoge(c) && !wl181_off() && ((s->max_w.kind == LK_VAL && s->max_w.pct) || (s->width.kind == LK_VAL && s->width.pct))) *omin = ex;
    if (ctl_encoge(c)) { int mw = s->min_w.kind == LK_VAL && !s->min_w.pct ? s->min_w.px - (s->box_sizing ? hextra(c) : 0) : 0; *omin = ex + wmax(0, mw); }
}

static void rej_intr(struct wlay *L, struct wbox *b, int *mn, int *mx);
/* el alto que se sabe de una caja antes de maquetarla: el que dice su estilo; -1 = no se sabe */
static int alto_sabido(const struct wbox *p, int prof)
{
    while (p && (p->flags & BF_ANON)) p = p->parent;
    if (!p || !p->st || prof > 8 || p->st->height.kind != LK_VAL) return -1;
    return alto_css(p, p->st->height.pct ? alto_sabido(p->parent, prof + 1) : -1);
}
/* SOMA_1098_ENCAJE: lo que pide un texto en columnas: con column-count, tantas veces lo de dentro y los huecos (los menus de elmundo.es salian a la mitad) */
static void col_pide(const struct wbox *b, int *mn, int *mx)
{
    const struct wstyle *s = b->st; if (!s || (b->flags & BF_ANON) || b->kind != BK_BLOCK || (s->col_n < 2 && s->col_w <= 0) || wl181_off()) return;
    int n = wclamp(s->col_n, 1, 32), g = (n - 1) * wmax(0, s->gap_hay & 2 ? lenv(&s->gap_c, 0, 0) : s->font_px);
    if (s->col_w > 0) { *mn = wmin(*mn, s->col_w); *mx = wmax(*mx, s->col_w); } else *mn = *mn * n + g;
    *mx = *mx * n + g;
}
static void intrinsic(struct wlay *L, struct wbox *b)
{
    if (b->iok) return;
    b->iok = 1;
    if (web_stack_left() < 5000) return;
    const struct wstyle *s = b->st; int mx = 0, mn = 0;
    if (s && s->cont_t && !(b->flags & BF_ANON) && b->kind != BK_REPL && b->kind != BK_TABLE) { b->imin = b->imax = 0; return; }      /* SOMA_1098_ENCAJE: container-type: inline-size: lo de dentro no cuenta para su ancho */
    switch (b->kind) {
    case BK_REPL: { int w, h, cbh = -1; if (s && ((s->height.kind == LK_VAL && s->height.pct) || (s->max_h.kind == LK_VAL && s->max_h.pct) || (s->min_h.kind == LK_VAL && s->min_h.pct))) cbh = alto_sabido(b->parent, 0);   /* SOMA_1013: un icono con height: 100% mide segun su caja (booking.com) */
        repl_size(L, b, -1, cbh, &w, &h); b->imin = b->imax = w;
        /* SOMA_PARCHE_028_UI: una imagen con ancho o tope en porcentaje (width:100%, max-width:100%) se encoge con su contenedor */
        if (repl_encoge(b) && s && ((s->width.kind == LK_VAL && s->width.pct) || (s->max_w.kind == LK_VAL && s->max_w.pct))) b->imin = 0;
        if (ctl_encoge(b)) b->imin = 0;
        return; }
    case BK_TABLE: {
        struct wtcol cols[MAXCOLS]; int n = table_cols(L, b, 0, cols); int sp = tbl_spacing(b);
        for (int i = 0; i < n; i++) { mx += cols[i].mx; mn += cols[i].mn; }
        mx += sp * (n + 1); mn += sp * (n + 1);
        for (struct wbox *c = b->first; c; c = c->next) if (c->tab_sub == TS_CAPTION) { int a, z; intrinsic(L, c); outer_mm(c, &a, &z); mn = wmax(mn, a - hextra(b)); }      /* SOMA_1126: el titulo parte sus renglones: no ensancha la tabla mas que por su palabra mas larga */
        /* SOMA_1098_ENCAJE: una columna del 10 % que pide 30 puntos pide una tabla de 300; una fija del 100 % pide todo lo que haya. Dentro de un flex, un grid o una celda, Chrome no lo cuenta */
        { const struct wbox *q = b->parent; while (q && q->kind != BK_FLEX && q->kind != BK_GRID && q->tab_sub != TS_CELL) q = q->parent;
          int ps = 0, r = 0, m = 0; for (int i = 0; !q && i < n; i++) if (cols[i].pct > 0 && ps < 10000) { int pc = wmin(cols[i].pct, 10000 - ps); ps += pc; m = wmax(m, (int)wmin64((int64_t)cols[i].mx * 10000 / pc, 16000)); } else r += wmax(cols[i].mx, cols[i].fixed);
          if (ps && r) m = wmax(m, ps < 10000 ? (int)wmin64((int64_t)r * 10000 / (10000 - ps), 16000) : 16000);
          if (m) mx = wmax(mx, m + sp * (n + 1)); }
        if (s && s->tabla_fija && s->width.kind == LK_VAL && s->width.pct) mx = wmax(mx, 16000);
        b->imin = mn; b->imax = wmax(mx, mn); return; }
    case BK_BLOCK: {
        if (b->items) { intr_items(L, b); col_pide(b, &b->imin, &b->imax); return; }
        int flsum = 0;   /* SOMA_346: flotantes seguidos van en la misma fila (max-content) */
        for (struct wbox *c = b->first; c; c = c->next) {
            if (c->flags & BF_ABS) continue;
            intrinsic(L, c); int a, z; outer_mm(c, &a, &z); mn = wmax(mn, a);
            if (c->flags & BF_FLOAT) { if (c->st && c->st->clear) { mx = wmax(mx, flsum); flsum = 0; } flsum += z; mx = wmax(mx, flsum); }
            else { flsum = 0; mx = wmax(mx, z); }
        }
        break; }
    case BK_FLEX: {                                                /* SOMA_967: cuenta flex-basis, y los que no crecen o no encogen */
        int row = s->flex_dir < 2, gap = lenv(&s->gap_c, 0, 0), cnt = 0, sm = 0, sx = 0;
        for (struct wbox *c = b->first; c; c = c->next) {
            if ((c->flags & BF_ABS) || c->kind == BK_TROW) continue;
            intrinsic(L, c); int a, z; outer_mm(c, &a, &z); cnt++; const struct wstyle *cs = c->flags & BF_ANON ? 0 : c->st;
            if (row && cs && cs->flex_basis.kind == LK_VAL && !cs->flex_basis.pct && cs->flex_basis.px) { int f = cs->flex_basis.px + (cs->box_sizing ? 0 : hextra(c)) + hmargin(c); if (!cs->flex_grow && z > f) z = wmax(f, a); if (!cs->flex_shrink) { z = wmax(z, f); a = wmax(a, f); } }
            sm += a; sx += z; mn = wmax(mn, a); mx = wmax(mx, z);
        }
        if (row) { mx = sx + gap * (cnt > 0 ? cnt - 1 : 0); if (!s->flex_wrap) mn = sm + gap * (cnt > 0 ? cnt - 1 : 0); }
        break; }
    case BK_GRID: rej_intr(L, b, &mn, &mx); break;
    default: break;
    }
    col_pide(b, &mn, &mx);
    b->imin = mn; b->imax = wmax(mx, mn);
}

/* SOMA_1122: los margenes de b se juntan a traves de el: no tiene alto, ni borde, ni relleno, ni nada que se vea en linea (CSS 2, 8.3.1). Un <p></p> entre dos parrafos
 * separaba el doble, y WordPress los pone a menudo */
static int atraviesa(const struct wbox *b, int d)
{
    if (b->kind != BK_BLOCK || (b->flags & BF_BFC) || b->tab_sub || b->pt || b->pb || b->bt || b->bb || d > 20) return 0;
    if (!(b->flags & BF_ANON) && b->st) { const struct wstyle *s = b->st; if (s->clear || s->display == D_LIST_ITEM || (s->height.kind != LK_AUTO && !(s->height.kind == LK_VAL && !s->height.pct && !s->height.px)) || (s->min_h.kind == LK_VAL && (s->min_h.pct || s->min_h.px)) || s->ar_w) return 0; }
    for (int i = 0; i < b->nitems; i++) { const struct wii *t = &b->items[i]; if (t->type == II_ABS || t->type == II_FLOAT) continue; if (t->type != II_TEXT || t->st->white_space) return 0; for (uint32_t k = 0; k < t->len; k++) if (!wu_isspace(t->txt[k])) return 0; }
    for (const struct wbox *c = b->first; c; c = c->next) if (!(c->flags & (BF_ABS | BF_FLOAT)) && !atraviesa(c, d + 1)) return 0;
    return 1;
}
static void first_margin(struct wbox *b, int cw, int depth)
{
    b->top_abs = 0; b->mt_eff = b->mt;
    if (b->kind != BK_BLOCK || b->items || (b->flags & BF_BFC) || b->pt || b->bt || depth > 20 || b->tab_sub) return;
    for (struct wbox *c = b->first; c; c = c->next) {
        if (c->flags & (BF_ABS | BF_FLOAT)) continue;
        if (c->st && c->st->clear) return;
        int ml = c->ml, mr = c->mr; edges(c, cw); c->ml = ml; c->mr = mr;      /* SOMA_1036: si no se vuelve a colocar, se queda con los suyos (margin: auto) */
        first_margin(c, cw, depth + 1);
        b->mt_eff = collapse(b->mt_eff, c->mt_eff); b->top_abs = 1; if (!atraviesa(c, 0)) return;
        b->mt_eff = collapse(b->mt_eff, c->mb);
    }
}

static int ancho_prop(const struct wbox *c, int h); static void lim_v(const struct wbox *c, int cbh, int *mn, int *mx); static void rel_pon(struct wbox *b, int cbw, int cbh); static void desplaza(struct wbox *b);   /* web_flex.inc */
/* SOMA_1098_ENCAJE: un elemento en linea que lleva bloques dentro hace de caja, pero sigue sin tener ancho ni alto: <li style="display:inline;width:max-content"><a style="display:block"> */
static int en_linea_con_bloques(const struct wbox *b) { return b->kind == BK_BLOCK && b->st && b->st->display == D_INLINE && !(b->node && b->node->tag == WT_BUTTON) && !(b->flags & (BF_ANON | BF_ABS | BF_FLOAT)) && b->node && !(b->node->flags & WNF_PSEUDO); }
/* SOMA_1134_DECIMALES: otro ancho exacto con los mismos puntos: lo ya colocado dentro no vale */
static void cq_pon(struct wbox *b, int q) { if (q != b->cq) { b->cq = (int8_t)q; b->mw = b->lw = -1; b->memo.ok = 0; } }
static void size_block_w(struct wlay *L, struct wbox *b, int cbw, int cbh, int fit)
{
    const struct wstyle *s = b->st; const int elb = en_linea_con_bloques(b);
    edges(b, cbw); b->wq = 0;
    int ex = b->pl + b->pr + b->bl + b->br, content;
    int unconstrained = 0, cq = 0, cc = -1;                              /* cq: vale si content acaba siendo cc */
    if (b->kind == BK_REPL) {
        int w, h; repl_size(L, b, cbw, cbh, &w, &h); content = w; b->cont_h = h; unconstrained = 0;
    } else {
        const int topes = !(b->flags & BF_ANON) && !elb;      /* SOMA_1098_ENCAJE: una caja anonima lleva la hoja de la de fuera: con max-width: 20 %, el texto suelto entre dos <div> se quedaba en el 20 % del 20 % */
        if (topes && (s->min_w.kind >= LK_FIT || s->max_w.kind >= LK_FIT)) intrinsic(L, b);
        int minw = topes && s->min_w.kind == LK_VAL ? lenv(&s->min_w, cbw, 0) : 0, maxw = topes && s->max_w.kind == LK_VAL ? lenv(&s->max_w, cbw, BIG) : BIG;
        if (s->box_sizing) { minw = wmax(0, minw - ex); if (maxw != BIG) maxw = wmax(0, maxw - ex); }
        int ap = -1; if (s->ar_w && s->ar_h && !(b->flags & BF_ANON) && s->width.kind != LK_VAL && alto_css(b, cbh) >= 0) ap = ancho_prop(b, alto_css(b, cbh));   /* SOMA_967: ancho a partir del alto */
        if (ap >= 0) { content = ap; unconstrained = 1; }
        else if (s->width.kind == LK_VAL && topes) {
            content = lenv(&s->width, cbw, 0); int c64 = s->width.pct ? lenv64(&s->width, cbw) : 0, q = c64 & 63; if (s->box_sizing) content = wmax(0, content - ex);
            if (c64 > 0 && q && content > minw && content < maxw) { if (fit) b->wq = (uint8_t)q; else if (q >= 32) content++; cq = !fit && q >= 32 ? q - 64 : q; cc = content; }
        }
        else if (fit || b->kind == BK_TABLE || (b->node && b->node->tag == WT_BUTTON && !(b->flags & BF_ANON)) || ((s->width.kind == LK_FIT || s->width.kind == LK_MINC) && topes)) {
            intrinsic(L, b); int avail = wmax(0, cbw - b->ml - b->mr - ex);
            content = s->width.kind >= LK_FIT && topes ? ancho_pal(&s->width, b, avail) : wmin(wmax(b->imin, avail), b->imax); unconstrained = 1;
        } else { content = wmax(0, cbw - b->ml - b->mr - ex); unconstrained = 2; if (b->parent) { cq = b->parent->cq; cc = content; } }
        if (topes && s->max_w.kind >= LK_FIT) maxw = ancho_pal(&s->max_w, b, cbw - b->ml - b->mr - ex);
        if (topes && s->min_w.kind >= LK_FIT) minw = ancho_pal(&s->min_w, b, cbw - b->ml - b->mr - ex);
        if (content > maxw) content = maxw;
        if (content < minw) content = minw;
        if (b->kind == BK_TABLE && !(s->tabla_fija && s->width.kind == LK_VAL)) { intrinsic(L, b); if (content < b->imin) content = b->imin; }      /* SOMA_1013: una tabla nunca es mas estrecha que lo que lleva, diga lo que diga width */
    }
    b->w = content + ex; cq_pon(b, content == cc ? cq : 0);
    if (fit != 2 && unconstrained != 2 && b->tab_sub != TS_CELL) {      /* fit 2: SOMA_1119: en la linea o flotando, los margenes auto son cero (el icono de aemet.es) */
        int free_ = cbw - b->w - b->ml - b->mr;
        if (free_ > 0) {
            if ((b->mauto & 3) == 3) { b->ml = free_ / 2; b->mr = free_ - b->ml; }
            else if (b->mauto & 1) b->ml = free_; else if (b->mauto & 2) b->mr = free_;
            else if (b->parent && b->parent->st && b->parent->st->ta_kw >= 7 && !(b->flags & (BF_ABS | BF_FLOAT | BF_ANON))) { b->ml += b->parent->st->ta_kw == 7 ? free_ / 2 : free_; b->mr = cbw - b->w - b->ml; }   /* SOMA_993: <center> y align= centran tambien las cajas */
        }
    } else if (fit != 2 && unconstrained == 2 && cbw - b->w - b->ml - b->mr > 0 && (b->mauto & 3) && s->max_w.kind == LK_VAL) {
        int free_ = cbw - b->w - b->ml - b->mr;
        if ((b->mauto & 3) == 3) { b->ml = free_ / 2; b->mr = free_ - b->ml; } else if (b->mauto & 1) b->ml = free_; else b->mr = free_;
    }
    b->def_h = -1; b->cbh = cbh;
    if (b->kind != BK_REPL && s->height.kind == LK_VAL && !(s->height.pct && cbh < 0) && !(b->flags & BF_ANON) && !elb) {
        int hv = lenv(&s->height, cbh < 0 ? 0 : cbh, 0); if (s->box_sizing) hv -= b->pt + b->pb + b->bt + b->bb;
        b->def_h = wmax(0, hv);
    }
    if (b->def_h >= 0 && b->kind != BK_REPL && !(b->flags & BF_ANON)) { int mn, mx; lim_v(b, cbh, &mn, &mx); b->def_h = wclamp(b->def_h, mn, mx); }   /* SOMA_967 */
    if (b->kind != BK_REPL && b->def_h < 0 && s->ar_w && s->ar_h && s->height.kind != LK_VAL && !(b->flags & BF_ANON) && !wl181_off()) {   /* SOMA_181: aspect-ratio */
        int64_t hh = s->box_sizing ? (int64_t)b->w * s->ar_h / s->ar_w - (b->pt + b->pb + b->bt + b->bb) : (int64_t)(b->w - ex) * s->ar_h / s->ar_w;
        b->def_h = (int)wmax(0, (int)(hh > 100000 ? 100000 : hh));
    }
    b->qh = -1;
    if (L->d->raro && b->def_h < 0 && cbh >= 0 && b->kind != BK_REPL && b->tab_sub != TS_CELL && (b->flags & BF_ANON || (s->height.kind != LK_VAL && s->position != P_ABSOLUTE && s->position != P_FIXED)))      /* SOMA_1119: un % de alto dentro de cajas sin alto cuenta desde la primera que lo tenga, hasta la ventana */
        b->qh = b->node && !(b->flags & BF_ANON) && (b->node->tag == WT_BODY || b->node->tag == WT_HTML) ? wmax(0, cbh - b->mt - b->mb - b->pt - b->pb - b->bt - b->bb) : cbh;
    rel_pon(b, cbw, cbh);
    first_margin(b, wmax(0, b->w - ex), 0);
}

/* ----------------------------- maquetacion en linea ----------------------------- */
static void lay_content(struct wlay *L, struct wbox *b, struct wctx *cx);
static void reparte(int jc, int libre, int n, int *off, int *extra);
static void pon_bfc(struct wbox *b) { if (!(b->flags & BF_BFC)) { b->flags |= BF_BFC; b->bfcp = 1; } }      /* SOMA_1036: bfcp: puesto al colocar, no al construir */
static void lay_bfc(struct wlay *L, struct wbox *b)
{
    pon_bfc(b);
    if (b->top_abs) { b->top_abs = 0; b->mt_eff = b->mt; }
    struct wfl f; memset(&f, 0, sizeof f); struct wctx cx = { &f, 0, 0 };
    lay_content(L, b, &cx);
}
static void lay_child(struct wlay *L, struct wbox *c, struct wctx *cx)
{
    wu_tick();
    if (c->flags & BF_BFC) lay_bfc(L, c);
    else { struct wctx n = { cx->fl, cx->ox + c->x, cx->oy + c->y }; lay_content(L, c, &n); }
}

static void place_float(struct wctx *cx, struct wlay *L, struct wbox *x, int y_local, int left0, int right0)
{
    struct wfl *f = cx->fl; int wo = x->ml + x->w + x->mr, ho = x->mt + x->h + x->mb, isleft = x->st->floating == FL_LEFT;
    int y = cx->oy + y_local; if (y < f->lasty) y = f->lasty;
    if (x->st->clear) { int side = x->st->clear; int cl = fl_clear_y(f, side == 3 ? 3 : (side == 1 ? 1 : (side == 2 ? 2 : 3))); if (cl != -BIG && cl > y) y = cl; }
    int cl = cx->ox + left0, cr = cx->ox + right0, l = cl, r = cr, fq = 0;
    for (int guard = 0; guard < 400; guard++) {
        fl_band(f, y, ho, &l, &r);
        if (l < cl) l = cl;
        if (r > cr) r = cr;
        fq = isleft && l != cl ? fl_resto(f, y, l) : 0;
        if (r - l >= wo + (fq + x->wq > 63) || (l == cl && r == cr)) break;
        int nb = fl_next_bottom(f, y); if (nb == BIG) break; y = nb;
    }
    int fx = isleft ? l : r - wo;
    x->x = fx + x->ml - cx->ox; x->y = y + x->mt - cx->oy;
    int fs = fq + x->wq; if (isleft && fs) { int a = fq >= 32, z = fs / 64 + (fs % 64 >= 32); x->x += a; x->w += z - a; }      /* los bordes, al pixel mas cercano: sin huecos entre columnas de 33,33 % */
    if (ho > 0) fl_push(L, f, isleft ? -BIG : fx, y, isleft ? fx + wo + fs / 64 : BIG, y + ho, isleft ? fs % 64 : 0);
    f->lasty = y;
}

struct wlat { struct wbox *bx; int asc, dsc, va, sh, esp; };
struct went { const struct wstyle *st; struct wnode *node; int x0, first, visual, rx, ry, sh; };   /* SOMA_967: rx, ry: position: relative acumulado; sh: lo que sube su linea base */
struct wldeco { int rx, ry, sh; int x0, x1, depth, jx0, jx1; const struct wstyle *st; struct wnode *node; uint8_t first, last; };
struct wil {
    struct wlay *L; struct wbox *b; struct wctx *cx;
    int cw, left0, right0, ly, lleft, lright, lx, lstart_x, lhas, pend_sp, first_line, lxq, rq, rq0, sp_ya, sp_hay;   /* SOMA_1134: lx y lxq: por donde va, en puntos y 1/64; pend_sp: 1/64; rq: lo que le falta a lright (rq0, a right0), en 1/64 */   /* sp_hay: SOMA_1124: se ve algun espacio en el renglon. sp_ya: SOMA_990: el espacio de antes de abrir un elemento con margen ya se puso: el que venga detras se junta con el */
    int asc, dsc, tbh, tbb, last_base, indent;
    struct wfrag *fr; int nfr, capfr, fs;
    const struct wii *pend_it; int delante;      /* el texto donde estaba el blanco pendiente; era del trozo que empieza */
    int esp;                                     /* SOMA_1134: blancos ya puestos que esperan al siguiente trozo */
    int ending;                                  /* SOMA_248_DOC: cerrando el bloque (ultima linea: no se justifica) */
    struct wlat *la; int nla, capla;
    struct wldeco *ld; int nld, capld;
    struct wdeco *dc; int ndc, capdc;
    struct went stk[32]; int sp;
    struct wbox *pf[24]; int npf;
    struct wbox *ia[16]; int iax[16], nia;       /* SOMA_1122: absolutos en linea de la linea en curso: se van con ella al centrarla. iax: donde acababa la linea al llegar a el */
    struct wbox *pa[8]; int npa;                  /* SOMA_967: absolutos de bloque: van debajo de la linea en curso */
    int seg_open; uint32_t seg_s, seg_e; int seg_w, seg_x, seg_q;      /* seg_q: lo mismo que seg_w, exacto y en 1/64 */  const struct wii *seg_it;
    int recorte;                                /* SOMA_1000: lo que se le quita al ancho para repartir las lineas (text-wrap: balance) */
    int ix, pega, pegado;                       /* SOMA_998: elemento en curso; lo que ocupa lo que va pegado detras; 1: lo ultimo acaba en una letra (no se corta ahi), 2: en una imagen (solo ante , . ) ) */
};
static int grow(void **p, int *cap, int n, size_t sz)
{
    if (n < *cap) return 1;
    int nc = *cap ? *cap * 2 : 32; void *np = kmalloc((size_t)nc * sz); if (!np) return 0;
    if (*p) { memcpy(np, *p, (size_t)n * sz); kfree(*p); }
    *p = np; *cap = nc; return 1;
}
static void txt_metrics(const struct wstyle *st, int *a, int *d)
{
    int px = st->font_px, fa = asc_de(st), fd = dsc_de(st), lh = wc_line_px(st); (void)px;
    int lead = lh - (fa + fd); *a = fa + (lead >> 1); *d = lh - *a;
}
static int s_va_px;
static int va_shift(int va, const struct wstyle *vs, int asc, int dsc)
{
    switch (va) {
    case VA_SUB: return -(vs->font_px / 5 + 1);                       /* SOMA_967: vs es el de fuera, como en Chrome */
    case VA_SUPER: return vs->font_px / 3 + 1;
    case VA_LARGO: return s_va_px;                                       /* SOMA_990: vertical-align: -3px */
    case VA_MIDDLE: { int xh = vs->font_px * 5 / 9; return xh / 2 - (asc - dsc) / 2; }
    case VA_TEXT_BOTTOM: return dsc - dsc_de(vs);                        /* SOMA_1098_ENCAJE: con la letra del de fuera, no con el renglon: los iconos bajaban 4 px */
    case VA_TEXT_TOP: return asc_de(vs) - asc;
    default: return 0;
    }
}
static void eff_va(struct wil *S, int *va, const struct wstyle **vs)
{
    for (int i = S->sp - 1; i >= 0; i--) if (S->stk[i].st->vertical_align) { s_va_px = S->stk[i].st->va_px; *va = S->stk[i].st->vertical_align; *vs = i ? S->stk[i - 1].st : S->b->st; return; }
    *va = 0; *vs = S->b->st;
}
static int va_is_tb(int va) { return va == VA_TOP || va == VA_BOTTOM; }
static void il_account(struct wil *S, int asc, int dsc, int va, int sh)
{
    if (va_is_tb(va)) { int *t = va == VA_TOP ? &S->tbh : &S->tbb; if (asc + dsc > *t) *t = asc + dsc; }
    else { if (asc + sh > S->asc) S->asc = asc + sh; if (dsc - sh > S->dsc) S->dsc = dsc - sh; }
}
static void il_av(struct wil *S, int q) { q += S->lxq; S->lx += q >> 6; S->lxq = q & 63; }      /* avanza q / 64 */
static int il_x(const struct wil *S, int q) { return S->lx + ((S->lxq + q + 32) >> 6); }          /* el punto mas cercano a q / 64 mas alla */
/* caben q / 64 mas? Si el ancho salio de lo que pide el propio texto (imax, redondeado al punto), los decimales que le falten no parten el renglon */
static int il_cabe(const struct wil *S, int q)
{
    int64_t n = (int64_t)(S->lright - S->recorte - S->lx) * 64 + S->rq - S->lxq - q;
    return n >= 0 || (n >= -32 && S->b->iok && S->b->imax <= S->cw && S->lright == S->right0 && !S->recorte);
}
/* el blanco pendiente se ve: lo cuenta quien venga detras (justificar), y es del texto donde estaba (los rectangulos de un trozo) */
static void il_blanco(struct wil *S, const struct wii *it)
{
    S->esp++; if (!S->pend_it) return;
    if (S->pend_it == it) S->delante = 1;
    else if (S->nfr > S->fs && S->fr[S->nfr - 1].node == S->pend_it->node) S->fr[S->nfr - 1].cola = 1;
}
static void il_start_line(struct wil *S)
{
    int l, r; fl_band(S->cx->fl, S->cx->oy + S->ly, 1, &l, &r);
    S->lleft = S->left0; S->lright = S->right0;
    if (l != -BIG) S->lleft = wmax(S->lleft, l - S->cx->ox);
    if (r != BIG) S->lright = wmin(S->lright, r - S->cx->ox);
    if (S->lright < S->lleft) S->lright = S->lleft;
    S->rq = S->lright == S->right0 ? S->rq0 : 0;
    if (S->first_line) S->lleft += S->indent;
    S->lx = S->lleft; S->lstart_x = S->lx; S->lhas = 0; S->pend_sp = S->sp_ya = S->sp_hay = S->esp = S->delante = 0; S->lxq = 0; S->asc = S->dsc = S->tbh = S->tbb = 0;
    S->fs = S->nfr; S->nla = 0; S->nld = 0;
    for (int i = 0; i < S->sp; i++) { S->stk[i].x0 = S->lx; }
}
static void il_place_pending(struct wil *S)
{
    for (int i = 0; i < S->npf; i++) place_float(S->cx, S->L, S->pf[i], S->ly, S->left0, S->right0);
    S->npf = 0;
}
static int deco_depth_cmp(const struct wldeco *a, const struct wldeco *b) { return a->depth - b->depth; }

static int abs_en_linea(const struct wbox *x) { return x->st && (x->st->dis0 == D_INLINE || x->st->dis0 == D_INLINE_BLOCK || x->st->dis0 == D_INLINE_FLEX || x->st->dis0 == D_INLINE_GRID); }
static void il_finish_line(struct wil *S, int forced, const struct wstyle *st_forced)
{
    struct wbox *b = S->b;
    if (!S->lhas && !forced) {                                             /* SOMA_1122: sin nada mas en la linea, un absoluto va al centro (o al final) de ella: el video de apple.com */
        const int hueco = wmax(0, S->lright - S->lstart_x), o = b->st->text_align == TA_CENTER ? hueco / 2 : b->st->text_align == TA_RIGHT ? hueco : 0;
        for (int i = 0; i < S->nia; i++) S->ia[i]->sx += o;
        S->nia = 0; return;
    }
    /* tramos de elementos en linea aun abiertos */
    for (int i = 0; i < S->sp; i++) {
        struct went *e = &S->stk[i];
        if (e->visual && il_x(S, 0) > e->x0 && grow((void **)&S->ld, &S->capld, S->nld, sizeof(*S->ld))) {
            struct wldeco *d = &S->ld[S->nld++]; d->jx0 = d->jx1 = 0; d->x0 = e->x0; d->x1 = il_x(S, 0); d->depth = i; d->rx = e->rx; d->ry = e->ry; d->sh = e->sh; d->st = e->st; d->node = e->node; d->first = (uint8_t)e->first; d->last = 0;
        }
        e->first = 0;
    }
    const struct wstyle *ss = st_forced ? st_forced : b->st; int sa, sd; txt_metrics(b->st, &sa, &sd);
    if (st_forced && st_forced->font_px) { int fa, fd; txt_metrics(st_forced, &fa, &fd); if (fa > sa) sa = fa; if (fd > sd) sd = fd; }
    (void)ss;
    int solo = S->L->d->renglon && S->nla && !S->sp_hay && !(S->first_line && b->st->display == D_LIST_ITEM && b->st->list_style != LS_NONE); for (int i = S->fs; solo && i < S->nfr; i++) solo = !S->fr[i].len;
    if (!solo) { if (sa > S->asc) S->asc = sa; if (sd > S->dsc) S->dsc = sd; }      /* SOMA_1124 */
    int lh = S->asc + S->dsc;
    if (S->tbh > lh) { S->dsc += S->tbh - lh; lh = S->tbh; }
    if (S->tbb > lh) { S->asc += S->tbb - lh; lh = S->tbb; }      /* SOMA_1098_ENCAJE: lo alineado abajo hace crecer el renglon hacia arriba */
    int base = S->ly + S->asc;
    for (int i = S->fs; i < S->nfr; i++) {
        struct wfrag *f = &S->fr[i];
        if (f->va == VA_TOP) f->y = S->ly + f->asc;
        else if (f->va == VA_BOTTOM) f->y = S->ly + lh - f->dsc;
        else f->y = base - f->sh;
    }
    for (int i = 0; i < S->nla; i++) {
        struct wlat *a = &S->la[i]; struct wbox *x = a->bx; int yb;
        if (a->va == VA_TOP) yb = S->ly + a->asc;
        else if (a->va == VA_BOTTOM) yb = S->ly + lh - a->dsc;
        else yb = base - a->sh;
        x->y = yb - a->asc + x->mt;
    }
    int off = 0, ta = b->st->text_align; if (b->st->ult_al && (forced || S->ending)) ta = b->st->ult_al - 1;      /* SOMA_1319: text-align-last */
    const int avail = S->lright - S->lstart_x, sobra = (S->lright - S->lx) * 64 + S->rq - S->lxq;      /* sobra: en 1/64 */
    if (ta == TA_CENTER) off = (sobra / 2 + 32) >> 6; else if (ta == TA_RIGHT) off = (sobra + 32) >> 6;
    else if (ta == TA_JUSTIFY && ((!forced && !S->ending) || b->st->ult_al == 1 + TA_JUSTIFY) && sobra > 0) {
        /* SOMA_248_DOC: justificado: el hueco se reparte entre los blancos de la linea (no en la ultima linea del parrafo) */
        int nsp = 0, last = S->nfr - 1; uint32_t lastlen = last >= S->fs ? S->fr[last].len : 0;
        while (last >= S->fs && lastlen && S->fr[last].txt[lastlen - 1] == ' ') lastlen--;
        for (int i = S->fs; i < S->nfr; i++) nsp += S->fr[i].esp + blancos(S->fr[i].txt, i == last ? lastlen : S->fr[i].len);
        for (int i = 0; i < S->nla; i++) nsp += S->la[i].esp;
        if (nsp > 0 && (sobra / 16 < avail || b->st->ult_al)) {                 /* huecos enormes (lineas casi vacias): sin justificar */
            /* SOMA_1134: cuentan tambien los blancos de entre un trozo y otro (<b>a</b> b), y se corren las cajas y los fondos de la linea */
            const int64_t per = (int64_t)sobra / nsp; int64_t acc = 0; int k = 0, y = 0, de = -1000000;
            for (int i = S->fs; i < S->nfr || k < S->nla; ) {
                const int caja = k < S->nla && (i >= S->nfr || S->la[k].bx->x < S->fr[i].x), x0 = caja ? S->la[k].bx->x : S->fr[i].x; int64_t antes = acc;
                acc += per * (caja ? S->la[k].esp : S->fr[i].esp);
                for (int j = 0; j < S->nld; j++) {               /* los fondos: empiezan detras del blanco si lo tenian delante */
                    struct wldeco *d = &S->ld[j]; if (d->x0 > de && d->x0 <= x0) d->jx0 = (int32_t)(((d->x0 > y ? acc : antes) + 32) >> 6);
                    if (d->x1 > de && d->x1 <= x0) d->jx1 = (int32_t)((antes + 32) >> 6);
                }
                de = x0;
                if (caja) { struct wbox *x = S->la[k++].bx; y = x->x + x->w; x->x += (int32_t)((acc + 32) >> 6); continue; }
                struct wfrag *f = &S->fr[i]; const int c = blancos(f->txt, i == last ? lastlen : f->len); i++; y = f->x + f->w;
                f->x += (int32_t)((acc + 32) >> 6); f->jsp += (int32_t)per; acc += per * c; f->w += (int32_t)((per * c + 32) >> 6);
            }
            for (int j = 0; j < S->nld; j++) { struct wldeco *d = &S->ld[j]; if (d->x0 > de) d->jx0 = (int32_t)((acc + 32) >> 6); if (d->x1 > de) d->jx1 = (int32_t)((acc + 32) >> 6); d->x0 += d->jx0; d->x1 += d->jx1; }
        }
    }
    if (off < 0) off = 0;
    for (int i = 0; i < S->nia; i++) { if (S->iax[i] == S->lx && S->lhas) S->ia[i]->sx = S->lx; S->ia[i]->sx += off; }      /* detras de el no habia nada: el blanco de antes no cuenta */
    S->nia = 0;
    if (off) {
        for (int i = S->fs; i < S->nfr; i++) S->fr[i].x += off;
        for (int i = 0; i < S->nla; i++) S->la[i].bx->x += off;
        for (int i = 0; i < S->nld; i++) { S->ld[i].x0 += off; S->ld[i].x1 += off; }
    }
    /* decoraciones: del exterior al interior */
    for (int i = 1; i < S->nld; i++) { struct wldeco t = S->ld[i]; int j = i - 1; while (j >= 0 && deco_depth_cmp(&S->ld[j], &t) > 0) { S->ld[j + 1] = S->ld[j]; j--; } S->ld[j + 1] = t; }
    for (int i = 0; i < S->nld; i++) {
        struct wldeco *d = &S->ld[i]; if (!grow((void **)&S->dc, &S->capdc, S->ndc, sizeof(*S->dc))) break;
        struct wdeco *o = &S->dc[S->ndc++]; const int bd = base - d->sh + d->ry; o->x0 = d->x0 + d->rx; o->x1 = d->x1 + d->rx; o->y0 = bd - asc_de(d->st) - wmax(0, lenv(&d->st->padding[0], 0, 0)) - (d->st->border_style[0] ? d->st->border_w[0] : 0);
        o->y1 = bd + dsc_de(d->st) + wmax(0, lenv(&d->st->padding[2], 0, 0)) + (d->st->border_style[2] ? d->st->border_w[2] : 0);
        o->st = d->st; o->node = d->node; o->link = 0; o->first = d->first; o->last = d->last;
    }
    for (int i = S->fs; i < S->nfr; i++) { S->fr[i].x += S->fr[i].rx; S->fr[i].y += S->fr[i].ry; }
    S->last_base = base;
    S->ly += lh; S->first_line = 0;
    for (int i = 0; i < S->npa; i++) { S->pa[i]->sx = S->left0; S->pa[i]->sy = S->ly; }
    S->npa = 0;
    il_place_pending(S);
    il_start_line(S);
    S->first_line = 0;
}

static void il_emit_frag(struct wil *S, const struct wii *it, uint32_t s, uint32_t e, int w, int x)
{
    if (e <= s || !grow((void **)&S->fr, &S->capfr, S->nfr, sizeof(*S->fr))) return;
    struct wfrag *f = &S->fr[S->nfr++]; memset(f, 0, sizeof *f);
    f->x = x; f->w = w; f->txt = it->txt + s; f->len = (uint16_t)wmin((int)(e - s), 65535); f->st = it->st; f->jsp = it->st->word_sp >> 4; f->node = it->node; f->link = it->link; f->esp = (uint8_t)S->esp; f->delante = (uint8_t)S->delante; S->esp = S->delante = 0;
    int a, d; txt_metrics(it->st, &a, &d); f->asc = (int16_t)a; f->dsc = (int16_t)d;
    if (S->sp) { f->rx = (int16_t)S->stk[S->sp - 1].rx; f->ry = (int16_t)S->stk[S->sp - 1].ry; }
    int va; const struct wstyle *vs; eff_va(S, &va, &vs);
    f->va = (uint8_t)va; f->sh = (int16_t)(va_is_tb(va) ? 0 : va_shift(va, vs, a, d));
    il_account(S, a, d, va, f->sh);
    if (!it->st->lh_mode && wf_chino(f->txt, f->len, fontfl(it->st) | WF_WEB)) { int px = it->st->font_px; il_account(S, (px * 116 + 50) / 100, (px * 288 + 500) / 1000, va, f->sh); }      /* SOMA_1133: con line-height: normal, el renglon crece a lo que pide esa letra, como en Chrome */
}
static void il_flush_seg(struct wil *S)
{
    if (!S->seg_open) return;
    S->seg_open = 0;
    il_emit_frag(S, S->seg_it, S->seg_s, S->seg_e, S->seg_w, S->seg_x);
}
static int il_nowrap(struct wil *S) { int ws = (S->sp ? S->stk[S->sp - 1].st : S->b->st)->white_space; return ws == WS_NOWRAP || ws == WS_PRE; }
static int il_avoid_floats(struct wil *S)
{
    if (S->lleft == S->left0 + (S->first_line ? S->indent : 0) && S->lright == S->right0) return 0;
    int nb = fl_next_bottom(S->cx->fl, S->cx->oy + S->ly); if (nb == BIG) return 0;
    S->ly = nb - S->cx->oy; il_start_line(S); return 1;
}

static void il_break_word(struct wil *S, const struct wii *it, uint32_t s, uint32_t n)
{
    const struct wstyle *st = it->st; uint32_t p = s, e = s + n, seg0 = s; int acc = 0, fl = fontfl(st);
    while (p < e) {
        uint32_t adv; int cwid = wf_sig(it->txt + p, it->len - p, st->font_px, fl | WF_WEB, &adv) + (wf_nulo(it->txt + p) ? 0 : (st->letter_sp + (it->txt[p] == ' ' ? st->word_sp : 0)) >> 4);   /* SOMA_976 */
        if (acc > 0 && !il_cabe(S, acc + cwid + S->recorte * 64)) {
            il_emit_frag(S, it, seg0, p, ceil64(acc), il_x(S, 0)); il_av(S, acc); S->lhas = 1; il_finish_line(S, 0, st); seg0 = p; acc = 0;
        }
        acc += cwid; p += adv;
    }
    if (acc > 0) { il_emit_frag(S, it, seg0, e, ceil64(acc), il_x(S, 0)); il_av(S, acc); S->lhas = 1; }
    S->pend_sp = 0;
}

/* SOMA_998: lo que ocupa lo que va pegado detras del elemento i, hasta donde se pueda cortar: "hardware,<sup>[2]</sup>" pasa entero a la otra linea */
static int parte_tras(const char *t, uint32_t e) { uint8_t c = (uint8_t)t[e - 1]; if (c == '-') return 1; if (c < 0x80) return 0; uint32_t p = e - 1, a; while (p && ((uint8_t)t[p] & 0xC0) == 0x80) p--; uint32_t cp = wu_utf8_next(t + p, &a); return ideo(cp) || cp == 0x2014 || cp == 0x200B || cp == 0xAD || cp == 0x2013; }
static int il_pega(const struct wil *S, int i, int foto)
{
    int w = 0; for (int j = i + 1; j < S->b->nitems && j < i + 40; j++) {
        const struct wii *q = &S->b->items[j]; if (q->type == II_OPEN || q->type == II_CLOSE) { w += hextra_half(q->st, q->type == II_CLOSE); continue; }
        if (q->type == II_FLOAT || q->type == II_ABS || (q->type == II_TEXT && !q->len)) continue;
        if (q->type != II_TEXT || q->txt[0] == ' ' || q->txt[0] == '\n') break;
        uint32_t a, cp = wu_utf8_next(q->txt, &a); int su; if (foto && !no_empieza(cp)) break;
        if (ideo(cp) || cp == 0x2014 || q->st->word_break == 1) break;
        uint32_t e = pieza(q->txt, q->len, 0, 0, &su); w += textw(q->st, q->txt, e); if (e < q->len || parte_tras(q->txt, e)) break;
        foto = 0;
    }
    return w > 0 ? w : 0;
}
static void il_word(struct wil *S, const struct wii *it, uint32_t s, uint32_t n, int w)      /* w: en 1/64 */
{
    int nowrap = il_nowrap(S), pega = S->pega * 64; const int todo = (S->right0 - S->left0) * 64 + S->rq0; S->pega = 0; if (w + pega > todo) pega = 0;
    if (S->pegado && S->lhas && !S->pend_sp && !(it->st->word_break && !il_cabe(S, w + S->recorte * 64))) { uint32_t a, cp = wu_utf8_next(it->txt + s, &a); if (S->pegado == 2 ? no_empieza(cp) : !ideo(cp) && cp != 0x2014) nowrap = 1; }
    for (int guard = 0; guard < 2000; guard++) {
        int sp = S->lhas ? S->pend_sp : 0;
        if (nowrap || il_cabe(S, sp + w + pega)) {
            il_av(S, sp); if (!S->seg_open) { if (sp) il_blanco(S, it); S->seg_open = 1; S->seg_s = s; S->seg_x = il_x(S, 0); S->seg_q = 0; S->seg_it = it; } else S->seg_q += sp;
            S->seg_e = s + n; S->seg_q += w; S->seg_w = ceil64(S->seg_q); il_av(S, w); S->lhas = 1; S->pend_sp = S->sp_ya = 0; return;
        }
        if (S->lhas) { il_flush_seg(S); il_finish_line(S, 0, it->st); continue; }
        if (il_avoid_floats(S)) continue;
        if (w > todo + 32 && it->st->word_break) {                       /* SOMA_1323: los anchos se redondean a puntos: por medio no se parte una palabra ("informacio-n", en el SEPE) */
            il_break_word(S, it, s, n); return; }
        S->seg_open = 1; S->seg_s = s; S->seg_x = il_x(S, 0); S->seg_it = it; S->seg_e = s + n; S->seg_q = w; S->seg_w = ceil64(w); il_av(S, w); S->lhas = 1; S->pend_sp = S->sp_ya = 0; return;
    }
}

static void il_text(struct wil *S, const struct wii *it)
{
    const struct wstyle *st = it->st; int ws = st->white_space, pre = (ws == WS_PRE || ws == WS_PRE_WRAP), keepnl = (pre || ws == WS_PRE_LINE), breakall = st->word_break == 1;
    int sw = spacew64(st); uint32_t pos = 0;
    S->seg_open = 0;
    while (pos < it->len) {
        uint32_t s0 = pos; int kind = 0; char ch = it->txt[pos];
        if (ch == '\n') { kind = 2; pos++; }
        else if (ch == ' ') { while (pos < it->len && it->txt[pos] == ' ' && (pre || pos == s0)) pos++; kind = 1; }
        else {
            int su; pos = pieza(it->txt, it->len, pos, breakall, &su);
            if (breakall) {                                              /* SOMA_1125: con break-all, entera si cabe; si no, letra a letra, pero midiendo desde que empieza el renglon: sumar letras redondeadas daba un punto de mas, y "Hoteles.com" salia "Hoteles.c..." */
                uint32_t p2 = pieza(it->txt, it->len, s0, 0, &su); int w = textw64(st, it->txt + s0, p2 - s0), sp = S->lhas ? S->pend_sp : 0;
                if (p2 >= pos && (il_nowrap(S) || il_cabe(S, sp + w))) { pos = p2; il_word(S, it, s0, pos - s0, w); S->pegado = 0; continue; }
                w = S->seg_open && S->seg_it == it && S->seg_e <= s0 ? textw64(st, it->txt + S->seg_s, pos - S->seg_s) - S->seg_q - sp : textw64(st, it->txt + s0, pos - s0);
                il_word(S, it, s0, pos - s0, wmax(0, w)); S->pegado = 0; continue;
            }
        }
        uint32_t n = pos - s0;
        if (kind == 2) { if (keepnl) { il_flush_seg(S); il_finish_line(S, 1, st); } else if (S->lhas && !S->sp_ya) { if (!S->pend_sp) S->pend_it = it; S->pend_sp = sw; } S->pegado = 0; continue; }
        if (kind == 1) {
            S->pegado = 0; if (pre) { il_word(S, it, s0, n, (int)n * sw); }
            else if (S->lhas && !S->sp_ya) { if (!S->pend_sp) S->pend_it = it; S->pend_sp = sw; }
            continue;
        }
        int fin = pos >= it->len && !breakall && !parte_tras(it->txt, pos); if (fin) S->pega = il_pega(S, S->ix, 0);      /* SOMA_998 */
        il_word(S, it, s0, n, textw64(st, it->txt + s0, n)); S->pegado = fin;
    }
    il_flush_seg(S);
}

static int alto_hijos(const struct wbox *b) { return b->def_h >= 0 ? b->def_h : b->qh; }
static void il_atom(struct wil *S, const struct wii *it)
{
    struct wbox *x = it->box; struct wlay *L = S->L; if (!x) return;
    const int cbh = S->b->flags & BF_ANON ? S->b->cbh : alto_hijos(S->b);      /* SOMA_967: height: 100% de una foto */
    size_block_w(L, x, S->cw, cbh, 2); x->cbh = cbh;
    if (x->kind == BK_REPL) {
        x->h = x->cont_h + x->pt + x->pb + x->bt + x->bb;
        if (x->ctl == CTL_TEXT || x->ctl == CTL_PASSWORD || x->ctl == CTL_BTN_INPUT || x->ctl == CTL_SELECT || x->ctl == CTL_FILE) {
            int a, d; txt_metrics(x->st, &a, &d); x->baseline = x->bt + x->pt + a + (x->cont_h - (a + d)) / 2;
        } else x->baseline = x->ctl == CTL_CHECK || x->ctl == CTL_RADIO || x->ctl == CTL_RANGE ? x->h : x->h + x->mb;
        desplaza(x);                                               /* SOMA_1036: transform: translate en una foto o un dibujo que va en la linea */
    } else { lay_bfc(L, x); if (x->kind == BK_BLOCK && x->st->dis0 == D_INLINE_BLOCK && x->st->overflow_y && !x->st->ov_clip && x->node && x->node->tag != WT_BUTTON) x->baseline = -1; if (x->baseline < 0 && x->kind == BK_BLOCK && x->node && x->node->tag == WT_BUTTON) x->baseline = x->h - x->bb - x->pb; }      /* SOMA_1039: si recorta lo suyo, se apoya en su borde de abajo */
    int outer = x->ml + x->w + x->mr, nowrap = il_nowrap(S), pega = il_pega(S, S->ix, 1); if (outer + pega > S->right0 - S->left0) pega = 0;
    for (int guard = 0; guard < 2000; guard++) {
        int sp = S->lhas ? S->pend_sp : 0;
        if (nowrap || il_cabe(S, sp + (outer + pega) * 64 + x->wq)) break;
        if (S->lhas) { il_finish_line(S, 0, it->st); continue; }
        if (il_avoid_floats(S)) continue;
        break;
    }
    int sp = S->lhas ? S->pend_sp : 0; if (sp) S->sp_hay = 1;
    if (sp) il_blanco(S, 0);
    il_av(S, sp); { int q = S->lxq + x->wq, a = S->lxq >= 32, z = q / 64 + (q % 64 >= 32); x->x = S->lx + x->ml + a; if (x->wq) x->w += z - a; il_av(S, outer * 64 + x->wq); } S->lhas = 1; S->pend_sp = S->sp_ya = 0; S->pegado = 2;
    int bl = x->baseline >= 0 ? x->baseline : x->h + x->mb;              /* SOMA_1039: sin linea base, el borde de abajo con su margen */
    int va; const struct wstyle *vs; eff_va(S, &va, &vs);
    if (x->st->vertical_align) { s_va_px = x->st->va_px; va = x->st->vertical_align; vs = S->sp ? S->stk[S->sp - 1].st : S->b->st; }
    int asc = bl + x->mt, dsc = x->h - bl + x->mb, sh = va_is_tb(va) ? 0 : va_shift(va, vs, asc, dsc);
    if (grow((void **)&S->la, &S->capla, S->nla, sizeof(*S->la))) { struct wlat *a = &S->la[S->nla++]; a->bx = x; a->asc = asc; a->dsc = dsc; a->va = va; a->sh = sh; a->esp = S->esp; S->esp = 0; }
    il_account(S, asc, dsc, va, sh);
}

static void il_float(struct wil *S, const struct wii *it)
{
    struct wbox *x = it->box; if (!x) return;
    const int cbh = S->b->flags & BF_ANON ? S->b->cbh : alto_hijos(S->b);      /* SOMA_1098_ENCAJE: height: 100% tambien en un flotante entre texto */
    size_block_w(S->L, x, S->cw, cbh, 2); x->cbh = cbh;
    if (x->kind == BK_REPL) { x->h = x->cont_h + x->pt + x->pb + x->bt + x->bb; desplaza(x); } else lay_bfc(S->L, x);
    int ancho = x->ml + x->w + x->mr;
    if (S->lhas && !S->npf && ancho > 0 && il_cabe(S, (ancho + S->recorte) * 64) && !(x->st && x->st->clear)) {   /* SOMA_989: si cabe, va en esta misma linea; lo ya puesto le hace sitio */
        place_float(S->cx, S->L, x, S->ly, S->left0, S->right0); if (x->y - x->mt != S->ly) return;
        if (x->st->floating != FL_LEFT) { S->lright = wmin(S->lright, x->x - x->ml); return; }
        for (int i = S->fs; i < S->nfr; i++) S->fr[i].x += ancho;
        for (int i = 0; i < S->nla; i++) S->la[i].bx->x += ancho;
        for (int i = 0; i < S->nld; i++) { S->ld[i].x0 += ancho; S->ld[i].x1 += ancho; }
        for (int i = 0; i < S->sp; i++) S->stk[i].x0 += ancho;
        S->lx += ancho; S->lleft += ancho; S->lstart_x += ancho; return;
    }
    if (S->lhas && S->npf < 24) { S->pf[S->npf++] = x; return; }
    place_float(S->cx, S->L, x, S->ly, S->left0, S->right0);
    if (!S->lhas) il_start_line(S);
}

static int has_visual(const struct wstyle *s)
{
    if (s->bg_color || s->has_grad || s->bg_image) return 1;
    for (int i = 0; i < 4; i++) if (s->border_style[i] && s->border_w[i]) return 1;
    return 0;
}

/* SOMA_1000_REPARTO: text-wrap: balance. El menor ancho con el que el texto ocupa las mismas lineas (hasta 6): asi quedan parecidas. Los trozos que no se
 * pueden partir se miden una vez y luego se tantea. Devuelve lo que sobra del ancho; 0 si hay algo que no es texto corrido */
#define RE_N 400
static int re_lineas(const int *w, const int *sp, int n, int an) { int l = 1, x = 0; for (int i = 0; i < n; i++) { if (x && x + sp[i] + w[i] > an) { l++; x = w[i]; } else x += (x ? sp[i] : 0) + w[i]; } return l; }
static int reparto(struct wlay *L, struct wbox *b, int cw)
{
    intrinsic(L, b); if (b->imax <= cw) return 0;      /* SOMA_1098_ENCAJE: cabe en una linea: la suma de las palabras, cada una redondeada, decia que no (los titulos de ikea.com) */
    static int w[RE_N], sp[RE_N]; int n = 0, hueco = 0, corte = 1, tot = 0, mayor = 0;
    for (int i = 0; i < b->nitems; i++) {
        const struct wii *q = &b->items[i]; if (q->type == II_ABS) continue;
        if (q->type == II_OPEN || q->type == II_CLOSE) { int h = hextra_half(q->st, q->type == II_CLOSE); if (h) { if (q->type == II_OPEN && corte) { if (n >= RE_N) return 0; w[n] = h; sp[n++] = hueco; hueco = corte = 0; } else if (n) w[n - 1] += h; } continue; }
        if (q->type != II_TEXT) return 0;
        const struct wstyle *s = q->st; if (s->white_space != WS_NORMAL) return 0;
        for (uint32_t p = 0; p < q->len;) {
            if (q->txt[p] == ' ' || q->txt[p] == '\n') { p++; hueco = spacew(s); corte = 1; continue; }
            int su; uint32_t p0 = p; p = pieza(q->txt, q->len, p, 0, &su); int a = textw(s, q->txt + p0, p - p0);
            if (corte || !n) { if (n >= RE_N) return 0; w[n] = a; sp[n++] = hueco; } else w[n - 1] += a;
            hueco = 0; corte = p < q->len ? q->txt[p] != ' ' && q->txt[p] != '\n' : parte_tras(q->txt, p);
        }
    }
    for (int i = 0; i < n; i++) { if (w[i] > mayor) mayor = w[i]; tot += w[i] + sp[i]; }
    if (n < 2 || tot <= cw || mayor >= cw || cw <= 0) return 0;
    int l = re_lineas(w, sp, n, cw); if (l < 2 || l > 6) return 0;
    int a = mayor, z = cw; while (a < z) { int m = (a + z) / 2; if (re_lineas(w, sp, n, m) <= l) z = m; else a = m + 1; }
    return cw - z;
}
static int lay_inline(struct wlay *L, struct wbox *b, struct wctx *cx, int cw)
{
    struct wil *S = (struct wil *)kmalloc(sizeof(*S)); if (!S) return 0;
    memset(S, 0, sizeof *S); S->L = L; S->b = b; S->cx = cx; S->cw = cw;
    S->left0 = b->pl + b->bl; S->right0 = S->left0 + cw; S->ly = b->pt + b->bt; S->first_line = 1; S->rq0 = cw == b->w - b->pl - b->pr - b->bl - b->br ? b->cq : 0;
    S->indent = lenv(&b->st->text_indent, cw, 0); if (b->st->reparto == 1 && !S->indent) S->recorte = reparto(L, b, cw);
    il_start_line(S);
    for (int i = 0; i < b->nitems; i++) {
        const struct wii *it = &b->items[i];
        if (web_stack_left() < 3000) break;
        S->ix = i;
        switch (it->type) {
        case II_TEXT: il_text(S, it); break;
        case II_OPEN: {
            const struct wstyle *s = it->st; int ml = lenv(&s->margin[3], cw, 0), pl = wmax(0, lenv(&s->padding[3], cw, 0)), bl = s->border_style[3] ? s->border_w[3] : 0;
            if (S->sp < 32) {
                if ((ml + pl + bl) > 0 && S->lhas && S->pend_sp && !il_nowrap(S)) { int g = il_pega(S, i - 1, 0); if (g <= S->right0 - S->left0 && !il_cabe(S, S->pend_sp + g * 64)) { il_flush_seg(S); il_finish_line(S, 0, s); } }   /* SOMA_998: con su relleno y lo pegado, a la otra linea */
                if (pl + bl > 0) S->sp_hay = 1;
                if ((ml + pl + bl) > 0 && S->lhas) { if (S->pend_sp) { S->sp_ya = S->sp_hay = 1; il_blanco(S, 0); } il_av(S, S->pend_sp); S->pend_sp = 0; }
                struct went *e = &S->stk[S->sp++]; e->st = s; e->node = it->node; e->x0 = il_x(S, S->lhas ? S->pend_sp : 0) + ml; e->first = 1; e->visual = 1;   /* SOMA_967: todos dejan su caja: getBoundingClientRect la necesita */
                const struct went *pa = S->sp > 1 ? e - 1 : 0; e->rx = pa ? pa->rx : 0; e->ry = pa ? pa->ry : 0;
                if (s->position == P_RELATIVE) { e->rx += s->left.kind == LK_VAL ? lenv(&s->left, cw, 0) : s->right.kind == LK_VAL ? -lenv(&s->right, cw, 0) : 0; e->ry += s->top.kind == LK_VAL && !s->top.pct ? s->top.px : s->bottom.kind == LK_VAL && !s->bottom.pct ? -s->bottom.px : 0; }
                { int va; const struct wstyle *vs; int fa = asc_de(s), fd = dsc_de(s); eff_va(S, &va, &vs); e->sh = va_is_tb(va) ? 0 : va_shift(va, vs, fa, fd); }
                S->lx += ml + pl + bl;
            }
            break; }
        case II_CLOSE: {
            if (S->sp <= 0) break;
            struct went *e = &S->stk[--S->sp]; const struct wstyle *s = e->st;
            int pr = wmax(0, lenv(&s->padding[1], cw, 0)), br = s->border_style[1] ? s->border_w[1] : 0, mr = lenv(&s->margin[1], cw, 0);
            S->lx += pr + br;
            if (e->visual && il_x(S, 0) > e->x0 && grow((void **)&S->ld, &S->capld, S->nld, sizeof(*S->ld))) {
                struct wldeco *d = &S->ld[S->nld++]; d->jx0 = d->jx1 = 0; d->x0 = e->x0; d->x1 = il_x(S, 0); d->depth = S->sp; d->rx = e->rx; d->ry = e->ry; d->sh = e->sh; d->st = s; d->node = e->node; d->first = (uint8_t)e->first; d->last = 1;
            }
            S->lx += mr; break; }
        case II_BR:
            il_flush_seg(S);
            if (it->st && grow((void **)&S->fr, &S->capfr, S->nfr, sizeof(*S->fr))) {   /* SOMA_969: un fragmento vacio: donde se pone el cursor en una linea en blanco */
                struct wfrag *f = &S->fr[S->nfr++]; memset(f, 0, sizeof *f); f->x = il_x(S, S->pend_sp); f->asc = (int16_t)asc_de(it->st); f->dsc = (int16_t)dsc_de(it->st); f->txt = ""; f->st = it->st; f->node = it->node;
            }
            il_finish_line(S, 1, it->st);
            if (it->st && it->st->clear) { int cl = fl_clear_y(cx->fl, it->st->clear); if (cl != -BIG && cl - cx->oy > S->ly) { S->ly = cl - cx->oy; il_start_line(S); } }      /* SOMA_1126: <br clear="all"> y br { clear: both } */
            break;
        case II_ATOM: il_atom(S, it); break;
        case II_FLOAT: il_float(S, it); break;
        case II_ABS: if (it->box && !abs_en_linea(it->box)) { it->box->sx = S->left0; it->box->sy = S->ly; if ((S->lhas || S->seg_open) && S->npa < 8) S->pa[S->npa++] = it->box; } else if (it->box) { it->box->sx = il_x(S, S->lhas ? S->pend_sp : 0); it->box->sy = S->ly; if (S->nia < 16) { S->iax[S->nia] = S->lx; S->ia[S->nia++] = it->box; } } break;
        default: break;
        }
    }
    il_flush_seg(S);
    S->ending = 1; if (S->lhas || S->nia) il_finish_line(S, 0, b->st); S->ending = 0;
    il_place_pending(S);
    int ch = S->ly - (b->pt + b->bt);
    b->baseline = S->last_base ? S->last_base : -1;
    if (S->nfr) { b->frags = (struct wfrag *)wa_alloc(&L->ar, S->nfr * sizeof(*b->frags)); if (b->frags) { memcpy(b->frags, S->fr, S->nfr * sizeof(*b->frags)); b->nfrags = S->nfr; } }
    if (S->ndc) { b->decos = (struct wdeco *)wa_alloc(&L->ar, S->ndc * sizeof(*b->decos)); if (b->decos) { memcpy(b->decos, S->dc, S->ndc * sizeof(*b->decos)); b->ndecos = S->ndc; } }
    if (S->fr) kfree(S->fr);
    if (S->la) kfree(S->la);
    if (S->ld) kfree(S->ld);
    if (S->dc) kfree(S->dc);
    kfree(S);
    return ch;
}

/* ----------------------------- bloques ----------------------------- */
/* SOMA_989: el <legend> de un <fieldset>: se ajusta a su texto y va encima del borde de arriba */
static struct wbox *leyenda(const struct wbox *b)
{
    if (!b->node || b->node->tag != WT_FIELDSET || (b->flags & BF_ANON) || b->kind != BK_BLOCK) return 0;
    for (struct wbox *c = b->first; c; c = c->next) if (!(c->flags & (BF_ABS | BF_FLOAT))) return c->node && c->node->tag == WT_LEGEND && !(c->flags & BF_ANON) ? c : 0;
    return 0;
}
static int lay_blocks(struct wlay *L, struct wbox *b, struct wctx *cx, int cw)
{
    int left = b->pl + b->bl, top = b->pt + b->bt, y = top, pend = 0, first = 1;
    int cbh = alto_hijos(b);
    for (struct wbox *c = b->first; c; c = c->next) {
        if (web_stack_left() < 3000) break;
        if (c->flags & BF_ABS) { c->sx = left + (abs_en_linea(c) ? b->st->text_align == TA_CENTER ? cw / 2 : b->st->text_align == TA_RIGHT ? cw : 0 : 0); c->sy = y + (pend > 0 ? pend : 0); continue; }      /* SOMA_1122: en linea y sin nada mas en su linea */
        if (c->flags & BF_FLOAT) {
            size_block_w(L, c, cw, cbh, 2); lay_bfc(L, c);
            place_float(cx, L, c, y + (pend > 0 ? pend : 0), left, left + cw); continue;
        }
        if (c->kind == BK_TROW) continue;
        size_block_w(L, c, cw, cbh, c == leyenda(b));
        int mt = (first && b->top_abs) ? 0 : c->mt_eff;
        int cy = y + collapse(pend, mt);
        if (c->st && c->st->clear) { int cl = fl_clear_y(cx->fl, c->st->clear); if (cl != -BIG && cl - cx->oy > cy) cy = cl - cx->oy; }
        c->x = left + c->ml;
        if (c->st && !(c->flags & BF_ANON) && !(c->mauto & 3)) {                /* SOMA_1098_ENCAJE: justify-self tambien coloca un bloque (CSS Align 3; Chrome lo hace): el buscador de renfe.com, centrado */
            int js = c->st->justify_self ? c->st->justify_self : b->st && !(b->flags & BF_ANON) ? b->st->justify_items : 0, f;
            if (js) { if (c->st->width.kind == LK_AUTO && c->kind != BK_TABLE && c->kind != BK_REPL) size_block_w(L, c, cw, cbh, 1); f = cw - c->w - c->ml - c->mr; if (f > 0) c->x = left + c->ml + (js == 3 ? f / 2 : js == 2 ? f : 0); }
        }
        if ((c->flags & BF_BFC) && cx->fl->n) {
            /* SOMA_1098_ENCAJE: como dicen CSS 2 (9.5) y Chrome: su margen se mete debajo del flotante, su ancho es el que dice (el % es del bloque, no del hueco) y, si
             * no cabe al lado, baja hasta donde quepa. Antes se estrechaba: la primera semana del calendario de Google Vuelos salia encima de la segunda */
            int fijo = c->st->width.kind == LK_VAL && !(c->flags & BF_ANON), movido = 0;
            for (int it = 0; it < 200; it++) {
                int l, r; fl_band(cx->fl, cx->oy + cy, 1, &l, &r);
                int lcl = l == -BIG ? left : wmax(left, l - cx->ox), rcl = r == BIG ? left + cw : wmin(left + cw, r - cx->ox);
                if (lcl <= left && rcl >= left + cw) { if (movido) size_block_w(L, c, cw, cbh, c == leyenda(b)); c->x = left + c->ml; break; }
                if (fijo && (c->mauto & 3)) { if (c->w <= rcl - lcl) { int f = rcl - lcl - c->w; c->x = lcl + ((c->mauto & 3) == 3 ? f / 2 : (c->mauto & 1) ? wmax(0, f - c->mr) : wmin(c->ml, f)); break; } }
                else if (fijo) { int x0 = wmax(left + c->ml, lcl); if (x0 + c->w <= rcl) { c->x = x0; break; } }
                else {
                    int x0 = wmax(left + c->ml, lcl), x1 = wmin(left + cw - c->mr, rcl), ml = c->ml, mr = c->mr;
                    size_block_w(L, c, wmax(0, x1 - x0) + ml + mr, cbh, 0); movido = 1;
                    if (x1 > x0 && c->w <= x1 - x0) { c->x = c->mauto & 3 ? x0 + c->ml : x0; break; }
                }
                int nb = fl_next_bottom(cx->fl, cx->oy + cy); if (nb == BIG) break;
                cy = nb - cx->oy;
            }
        }
        c->y = cy;
        lay_child(L, c, cx);
        if (!c->h && atraviesa(c, 0)) { if (!first || !b->top_abs) pend = collapse(pend, collapse(mt, c->mb_eff)); } else { y = cy + c->h; pend = c->mb_eff; first = 0; }
        if (c->baseline >= 0) b->baseline = c->y + (c->kind == BK_BLOCK && !(c->flags & BF_ANON) && c->st && c->st->overflow_y && !c->st->ov_clip ? c->h : c->baseline);      /* SOMA_1098_ENCAJE: lo que recorta se apoya en su borde de abajo; lo que no tiene letra no quita la linea base de lo de antes */
    }
    int can_pass = !(b->flags & BF_BFC) && !b->pb && !b->bb && b->def_h < 0 && b->parent && !(b->tab_sub);
    if (can_pass && b->st && b->st->height.kind != LK_VAL) { b->mb_eff = collapse(b->mb, pend); }
    else { y += pend; }
    return y - top;
}

/* desplaza el contenido de una caja (para alineacion vertical en celdas, etc.) */
static void shift_content(struct wbox *b, int dy)
{
    if (!dy) return;
    b->desp += dy;                                                 /* SOMA_1036 */
    for (struct wbox *c = b->first; c; c = c->next) c->y += dy;
    for (int i = 0; i < b->nfrags; i++) b->frags[i].y += dy;
    for (int i = 0; i < b->ndecos; i++) { b->decos[i].y0 += dy; b->decos[i].y1 += dy; }
    for (int i = 0; i < b->nitems; i++) { struct wbox *x = b->items[i].box; if (x && (b->items[i].type == II_ATOM || b->items[i].type == II_FLOAT)) x->y += dy; }
    if (b->baseline >= 0) b->baseline += dy;
}

/* ----------------------------- columnas ----------------------------- */
/* SOMA_534_COLUMNAS: column-count / column-width / columns. El contenido se maqueta una vez al ancho de una columna y luego se
 * reparte: se trocea en unidades (lineas de texto, o cajas enteras cuando no se pueden partir: con fondo o borde, break-inside:avoid,
 * flex, tablas, imagenes...), se busca el alto de columna mas bajo con el que todo cabe en N columnas (equilibradas, como Chrome) y
 * cada unidad se corre a su columna. Las cajas partidas entre columnas (sin nada que pintar propio) se ensanchan para abarcar lo suyo. */
struct mcu { int32_t y0, y1, ly0, ly1, oa, ob; int16_t col; uint8_t done; struct wbox *box; };   /* oa..ob: lineas del mismo bloque (ob = 0 en una caja) */
struct mcr { struct wbox *box; int32_t u0, u1; uint8_t whole; };
struct mco { struct wbox *own; int32_t u0, u1; };
struct mcv { struct mcu *u; int nu, capu; struct mcr *r; int nr, capr; struct mco *o; int no, capo; int fail; };
struct mci { int32_t y0, y1; };

static int mc_add(struct mcv *V, int32_t y0, int32_t y1, struct wbox *box, int32_t ly0, int32_t ly1)
{
    if (V->nu >= 20000 || !grow((void **)&V->u, &V->capu, V->nu, sizeof *V->u)) { V->fail = 1; return 0; }
    struct mcu *u = &V->u[V->nu++]; u->y0 = y0; u->y1 = y1 < y0 ? y0 : y1; u->ly0 = ly0; u->ly1 = ly1; u->col = 0; u->done = 0; u->box = box; u->oa = u->ob = 0; return 1;
}
static int mc_split_ok(const struct wbox *c)
{
    if (c->kind != BK_BLOCK || (c->flags & (BF_BFC | BF_FLOAT | BF_ABS)) || c->h <= 0 || c->abs_chain) return 0;
    if (!c->first && !c->nfrags) return 0;
    if (c->flags & BF_ANON) return 1;
    const struct wstyle *s = c->st; if (!s) return 0;
    if (has_visual(s) || s->brk_avoid || s->display == D_LIST_ITEM || s->shadow_color || s->ish_color || s->position == P_STICKY || s->opacity < 255 || s->capa) return 0;
    return c->rdx == 0 && c->rdy == 0;
}
/* lineas de una caja con contenido en linea: intervalos de los fragmentos y atomos, ordenados y fundidos */
static void mc_lines(struct mcv *V, struct wbox *o, int32_t base)
{
    int n = o->nfrags; for (int i = 0; i < o->nitems; i++) if (o->items[i].box && (o->items[i].type == II_ATOM || o->items[i].type == II_FLOAT)) n++;
    if (!n) return;
    struct mci *iv = (struct mci *)kmalloc((size_t)n * sizeof *iv); if (!iv) { V->fail = 1; return; }
    int k = 0;
    for (int i = 0; i < o->nfrags; i++) { iv[k].y0 = o->frags[i].y - o->frags[i].asc; iv[k].y1 = o->frags[i].y + o->frags[i].dsc; k++; }
    for (int i = 0; i < o->nitems; i++) { struct wbox *x = o->items[i].box; if (x && (o->items[i].type == II_ATOM || o->items[i].type == II_FLOAT)) { iv[k].y0 = x->y; iv[k].y1 = x->y + x->h; k++; } }
    for (int gap = k / 2; gap > 0; gap /= 2)                      /* Shell: los fragmentos ya vienen casi en orden */
        for (int i = gap; i < k; i++) { struct mci t = iv[i]; int j = i; while (j >= gap && iv[j - gap].y0 > t.y0) { iv[j] = iv[j - gap]; j -= gap; } iv[j] = t; }
    int m = 0;                                                    /* fundir los que se solapan: una linea */
    for (int i = 0; i < k; i++) { if (m && iv[i].y0 < iv[m - 1].y1) { if (iv[i].y1 > iv[m - 1].y1) iv[m - 1].y1 = iv[i].y1; } else iv[m++] = iv[i]; }
    int u0 = V->nu;
    for (int i = 0; i < m; i++) {
        /* los huecos entre lineas (interlineado) se reparten a medias: la linea i va de su frontera de arriba a la de abajo */
        int32_t top = i ? (iv[i - 1].y1 + iv[i].y0) / 2 : iv[0].y0 - (m > 1 ? (iv[1].y0 - iv[0].y1) / 2 : 0);
        int32_t bot = i + 1 < m ? (iv[i].y1 + iv[i + 1].y0) / 2 : iv[i].y1 + (m > 1 ? (iv[i].y0 - iv[i - 1].y1) / 2 : 0);
        if (!mc_add(V, base + top, base + bot, 0, i ? top : -BIG, i + 1 < m ? bot : BIG)) break;
    }
    kfree(iv);
    for (int i = u0; i < V->nu; i++) { V->u[i].oa = u0; V->u[i].ob = V->nu; }
    if (V->nu > u0 && grow((void **)&V->o, &V->capo, V->no, sizeof *V->o)) { struct mco *w = &V->o[V->no++]; w->own = o; w->u0 = u0; w->u1 = V->nu; }
    else if (V->nu > u0) V->fail = 1;
}
static void mc_collect(struct mcv *V, struct wbox *o, int32_t base, int depth)
{
    if (V->fail || web_stack_left() < 4000) { V->fail = 1; return; }
    if (o->items) { mc_lines(V, o, base); return; }
    for (struct wbox *c = o->first; c && !V->fail; c = c->next) {
        if (c->flags & (BF_ABS | BF_FLOAT)) continue;
        int32_t cy = base + c->y;
        if (depth < 12 && mc_split_ok(c)) {
            if (!grow((void **)&V->r, &V->capr, V->nr, sizeof *V->r)) { V->fail = 1; return; }
            int ri = V->nr++; V->r[ri].box = c; V->r[ri].u0 = V->nu; V->r[ri].whole = 0;
            mc_collect(V, c, cy, depth + 1);
            V->r[ri].u1 = V->nu;
        } else mc_add(V, cy, cy + c->h, c, 0, 0);
    }
}
/* reparte con columnas de alto H; 0 si hacen falta mas de n (con over, las que sobren se anaden a la derecha) */
static int mc_fill(struct mcv *V, int32_t H, int n, int32_t top, int over, int apply)
{
    int col = 0, first = 1, c0 = 0; int32_t start = top;
    for (int i = 0; i < V->nu; i++) {
        struct mcu *u = &V->u[i];
        if (!first && u->y1 - start > H) {
            if (col + 1 >= n && !over) return 0;
            if (u->ob) {   /* viudas y huerfanas (2 y 2 por defecto, como Chrome): ni una linea sola arriba ni abajo del corte */
                int j = i; if (u->ob - j < 2) j = u->ob - 2;
                if (j - u->oa < 2) j = u->oa;
                if (j > c0 && j < i) { i = j; u = &V->u[i]; }
            }
            col++; start = u->y0; c0 = i;
        }
        if (u->y1 - start > H && !over) return 0;   /* una unidad que no se parte y no cabe sola: hace falta mas alto */
        first = 0; if (apply) u->col = (int16_t)(col > 255 ? 255 : col);
    }
    return 1;
}
static void mc_norm(struct wbox *c)
{
    int32_t t0 = 0, b1 = c->pt + c->bt, r1 = c->w;
    for (struct wbox *k = c->first; k; k = k->next) { if (k->flags & BF_ABS) continue; if (k->y < t0) t0 = k->y; if (k->y + k->h > b1) b1 = k->y + k->h; if (k->x + k->w > r1) r1 = k->x + k->w; }
    for (int i = 0; i < c->nfrags; i++) { const struct wfrag *f = &c->frags[i]; if (f->y - f->asc < t0) t0 = f->y - f->asc; if (f->y + f->dsc > b1) b1 = f->y + f->dsc; if (f->x + f->w > r1) r1 = f->x + f->w; }
    for (int i = 0; i < c->nitems; i++) { struct wbox *x = c->items[i].box; if (x && (c->items[i].type == II_ATOM || c->items[i].type == II_FLOAT)) { if (x->y < t0) t0 = x->y; if (x->y + x->h > b1) b1 = x->y + x->h; if (x->x + x->w > r1) r1 = x->x + x->w; } }
    if (t0 < 0) { c->y += t0; shift_content(c, -t0); b1 -= t0; }
    c->h = b1 + c->pb + c->bb; c->w = r1;   /* el alto, el de lo que le queda (antes era el de todo su contenido en una columna) */
}
static int lay_multicol(struct wlay *L, struct wbox *b, struct wctx *cx, int cw)
{
    const struct wstyle *s = b->st;
    int gap = s->gap_hay & 2 ? lenv(&s->gap_c, cw, 0) : s->font_px; if (gap < 0) gap = 0;      /* SOMA_1098_ENCAJE: sin decir nada, 1em */
    int n = s->col_n;
    if (s->col_w > 0) { int nw = (cw + gap) / (s->col_w + gap); if (nw < 1) nw = 1; n = n > 0 && n < nw ? n : nw; }
    if (n < 1) n = 1;
    if (n > 32) n = 32;
    int colw = n > 1 ? (cw - (n - 1) * gap) / n : cw;
    if (colw < 8) { n = 1; colw = cw; }
    b->mc_n = 0;
    int ch = b->items ? lay_inline(L, b, cx, colw) : lay_blocks(L, b, cx, colw);
    if (n < 2) return ch;
    int32_t top = b->pt + b->bt;
    struct mcv V; memset(&V, 0, sizeof V);
    mc_collect(&V, b, 0, 0);
    if (V.fail || !V.nu) goto fin;
    int32_t maxy = top; for (int i = 0; i < V.nu; i++) if (V.u[i].y1 > maxy) maxy = V.u[i].y1;
    int32_t total = maxy - top; if (ch > total) total = ch;   /* con el margen inferior del ultimo, como Chrome */
    if (total <= 0) goto fin;
    int32_t lo = (total + n - 1) / n, hi = total;
    while (lo < hi) { int32_t mid = lo + (hi - lo) / 2; if (mc_fill(&V, mid, n, top, 0, 0)) hi = mid; else lo = mid + 1; }
    int32_t H = lo; int over = 0;
    if (b->def_h >= 0 && (s->col_fill || H > b->def_h)) { H = b->def_h > 0 ? b->def_h : 1; over = 1; }   /* alto fijo: se llenan en orden y lo que sobre va a columnas de mas */
    mc_fill(&V, H, n, top, over, 1);
    int ncol = 1; for (int i = 0; i < V.nu; i++) if (V.u[i].col + 1 > ncol) ncol = V.u[i].col + 1;
    int32_t cs[256], dx[256], dy[256], hmax = 0;
    for (int k = 0; k < ncol; k++) cs[k] = -1;
    cs[0] = top; for (int i = 0; i < V.nu; i++) { int k = V.u[i].col; if (k && cs[k] < 0) cs[k] = V.u[i].y0; }
    for (int k = 0; k < ncol; k++) { if (cs[k] < 0) cs[k] = top; dx[k] = k * (colw + gap); dy[k] = top - cs[k]; }
    for (int i = 0; i < V.nu; i++) { int k = V.u[i].col; int32_t h = V.u[i].y1 - cs[k]; if (h > hmax) hmax = h; }
    if (hmax < H) hmax = H;
    /* 1) cajas partidas que al final caen enteras en una columna: se mueven ellas (de fuera a dentro) */
    for (int r = 0; r < V.nr; r++) {
        struct mcr *R = &V.r[r]; if (R->u0 >= R->u1) continue;
        int k = V.u[R->u0].col, same = 1;
        for (int i = R->u0; i < R->u1; i++) if (V.u[i].done || V.u[i].col != k) { same = 0; break; }
        if (!same) continue;
        R->box->x += dx[k]; R->box->y += dy[k]; R->whole = 1;
        for (int i = R->u0; i < R->u1; i++) V.u[i].done = 1;
    }
    /* 2) cajas enteras */
    for (int i = 0; i < V.nu; i++) { struct mcu *u = &V.u[i]; if (u->done || !u->box) continue; u->box->x += dx[u->col]; u->box->y += dy[u->col]; u->done = 1; }
    /* 3) lineas: cada fragmento, decoracion o atomo va con la linea en la que esta */
    for (int w = 0; w < V.no; w++) {
        struct mco *O = &V.o[w]; struct wbox *o = O->own;
        if (V.u[O->u0].done) continue;   /* la caja entera ya se movio (todas sus lineas quedan marcadas a la vez) */
        for (int i = 0; i < o->nfrags; i++) {
            struct wfrag *f = &o->frags[i]; int lo2 = O->u0, hi2 = O->u1 - 1;
            while (lo2 < hi2) { int mid = (lo2 + hi2 + 1) / 2; if (V.u[mid].ly0 <= f->y) lo2 = mid; else hi2 = mid - 1; }
            f->x += dx[V.u[lo2].col]; f->y += dy[V.u[lo2].col];
        }
        for (int i = 0; i < o->ndecos; i++) {
            struct wdeco *d = &o->decos[i]; int32_t m = (d->y0 + d->y1) / 2; int lo2 = O->u0, hi2 = O->u1 - 1;
            while (lo2 < hi2) { int mid = (lo2 + hi2 + 1) / 2; if (V.u[mid].ly0 <= m) lo2 = mid; else hi2 = mid - 1; }
            d->x0 += dx[V.u[lo2].col]; d->x1 += dx[V.u[lo2].col]; d->y0 += dy[V.u[lo2].col]; d->y1 += dy[V.u[lo2].col];
        }
        for (int i = 0; i < o->nitems; i++) {
            struct wbox *x = o->items[i].box; if (!x || (o->items[i].type != II_ATOM && o->items[i].type != II_FLOAT)) continue;
            int32_t m = x->y + x->h / 2; int lo2 = O->u0, hi2 = O->u1 - 1;
            while (lo2 < hi2) { int mid = (lo2 + hi2 + 1) / 2; if (V.u[mid].ly0 <= m) lo2 = mid; else hi2 = mid - 1; }
            x->x += dx[V.u[lo2].col]; x->y += dy[V.u[lo2].col];
        }
        for (int i = O->u0; i < O->u1; i++) V.u[i].done = 1;
    }
    /* 4) las cajas partidas abarcan lo suyo (de dentro a fuera) */
    for (int r = V.nr - 1; r >= 0; r--) if (!V.r[r].whole) mc_norm(V.r[r].box);
    b->mc_n = ncol; b->mc_cw = colw; b->mc_gap = gap; b->mc_h = hmax;
    ch = over ? H : hmax;   /* el alto de las columnas (equilibrado o el fijado) */
fin:
    if (V.u) kfree(V.u);
    if (V.r) kfree(V.r);
    if (V.o) kfree(V.o);
    return ch;
}

/* ----------------------------- grid ----------------------------- */
/* SOMA_181: nombres de area de grid-template-areas -> rectangulo (fila0, col0, fila1, col1; fin exclusivo) */
struct garea { const char *name; int nl, r0, c0, r1, c1; };
static int grid_areas_parse(const char *t, struct garea *out, int max, int *nrows_out, int *ncols_out)
{
    int na = 0, row = 0, maxc = 0;
    while (t && *t) {
        while (*t && *t != '"' && *t != '\'') t++;
        if (!*t) break;
        char q = *t++; int col = 0;
        while (*t && *t != q) {
            while (*t == ' ' || *t == '\t' || *t == '\n') t++;
            if (!*t || *t == q) break;
            const char *w = t; if (*t == '.') while (*t == '.') t++; else while (*t && *t != q && *t != '.' && *t != ' ' && *t != '\t' && *t != '\n') t++;      /* SOMA_1340: el CSS comprimido junta los puntos con los nombres: ". .main. ." son cinco casillas (lichess.org) */
            int wl = (int)(t - w);
            if (*w != '.') {
                int k; for (k = 0; k < na; k++) if (out[k].nl == wl && !memcmp(out[k].name, w, (size_t)wl)) break;
                if (k == na && na < max) { out[na].name = w; out[na].nl = wl; out[na].r0 = row; out[na].c0 = col; out[na].r1 = row + 1; out[na].c1 = col + 1; na++; }
                else if (k < na) { if (col + 1 > out[k].c1) out[k].c1 = col + 1; if (row + 1 > out[k].r1) out[k].r1 = row + 1; if (col < out[k].c0) out[k].c0 = col; }
            }
            col++;
        }
        if (col > maxc) maxc = col;
        if (*t) t++;
        row++;
    }
    *nrows_out = row; *ncols_out = maxc; return na;
}
#define GRID_LAY_TRACKS 32   /* SOMA_347: pistas de columna al maquetar (repeat(auto-fill) expandido) */
/* SOMA_347_NAVEGADOR_GRID: numero de linea (1..) de un nombre en el eje dado (0 columnas, 1 filas) o 0 si no existe. Busca en los
 * nombres de grid-template-columns/rows (con el indice ajustado al repeat(auto-fill) expandido) y, si no, en las areas con nombre
 * (nombre-start / nombre-end, o el nombre a secas: su inicio o su fin segun is_end). */
static int grid_line_named(const struct wstyle *s, const char *name, int axis, int is_end, const struct garea *areas, int na, int rep_at, int rep_n, int rep_k)
{
    if (!name || !*name) return 0;
    int van = 0; if (*name == '-' || wu_isdigit(*name)) { van = wu_atoi(name); while (*name && *name != ' ') name++; if (*name) name++; }   /* SOMA_992: "3 col": la tercera linea que se llama asi; "-1 col", la ultima */
    const char *nm = s->gx ? (axis ? s->gx->rnames : s->gx->cnames) : 0; uint32_t L = (uint32_t)wu_strlen(name), ult = 0; int tot = 0; int vistas[128];
    for (const char *p = nm; p && *p; ) {
        int idx = wu_atoi(p); while (*p && *p != ':') p++; if (*p) p++;
        const char *q = p; while (*q && *q != ';') q++;
        if ((uint32_t)(q - p) == L && !memcmp(p, name, L)) {
            if (rep_at >= 0 && idx >= rep_at + rep_n) idx += (rep_k - 1) * rep_n;
            if (!van || van == 1) return idx + 1;
            ult = idx + 1; if (van < 0) { if (tot < 128) vistas[tot] = ult; tot++; } else van--;
        }
        p = *q ? q + 1 : q;
    }
    if (van < 0) { if (tot > 128) tot = 128; return tot + van >= 0 && tot ? vistas[tot + van] : 0; }
    if (van > 1) return ult ? ult + van - 1 : 0;                         /* no hay tantas: siguen fuera de lo escrito */
    uint32_t bl = L; int want_end = is_end;
    if (L > 6 && !memcmp(name + L - 6, "-start", 6)) { bl = L - 6; want_end = 0; }
    else if (L > 4 && !memcmp(name + L - 4, "-end", 4)) { bl = L - 4; want_end = 1; }
    for (int a = 0; a < na; a++) if ((uint32_t)areas[a].nl == bl && !memcmp(areas[a].name, name, bl))
        return axis ? (want_end ? areas[a].r1 + 1 : areas[a].r0 + 1) : (want_end ? areas[a].c1 + 1 : areas[a].c0 + 1);
    if (bl == L) {   /* nombre a secas sin area: las lineas nombre-start / nombre-end */
        char b[96]; if (L + 7 < sizeof b) { memcpy(b, name, L); memcpy(b + L, is_end ? "-end" : "-start", is_end ? 5 : 7); return grid_line_named(s, b, axis, is_end, areas, na, rep_at, rep_n, rep_k); }
    }
    return 0;
}
static void lay_abs(struct wlay *L, struct wbox *cb, struct wbox *a);
#include "web_flex.inc"   /* SOMA_967_MAQUETA */
/* ----------------------------- tablas ----------------------------- */
static int first_baseline(const struct wbox *b, int depth);
/* SOMA_1126: los titulos (caption y display: table-caption) van fuera del borde de la tabla, encima o debajo (caption-side). titulos: lo que ocupan los de un lado */
static int titulos(const struct wbox *b, int abajo)
{
    int h = 0; for (const struct wbox *c = b->first; c; c = c->next) if (c->tab_sub == TS_CAPTION && (c->st->titulo_abajo != 0) == abajo) h += c->mt + c->h + c->mb;
    return h;
}
static void titulos_pon(struct wbox *b, int abajo, int y)
{
    for (struct wbox *c = b->first; c; c = c->next) if (c->tab_sub == TS_CAPTION && (c->st->titulo_abajo != 0) == abajo) { c->x = c->ml; c->y = y + c->mt; y += c->mt + c->h + c->mb; }
}
static int lay_table(struct wlay *L, struct wbox *b, int cw)
{
    struct wtcol cols[MAXCOLS]; int ncols = table_cols(L, b, cw, cols), sp = tbl_spacing(b);
    int left = b->pl + b->bl, top = titulos(b, 0) + b->pt + b->bt, y = top;
    int mn[MAXCOLS], mx[MAXCOLS], fx[MAXCOLS], widths[MAXCOLS], sum_mn = 0, sum_mx = 0;
    for (int i = 0; i < ncols; i++) {
        int f = cols[i].fixed;
        if (cols[i].pct) { int pw = (int)((int64_t)(cw - sp * (ncols + 1)) * cols[i].pct / 10000); if (pw > f) f = pw; if (f < cols[i].mn) f = cols[i].mn; }
        fx[i] = f > 0; mn[i] = f > 0 ? f : cols[i].mn; mx[i] = f > 0 ? f : cols[i].mx;
        if (mx[i] < mn[i]) mx[i] = mn[i];
        sum_mn += mn[i]; sum_mx += mx[i];
    }
    int avail = cw - sp * (ncols + 1);
    if (b->st->tabla_fija && b->st->width.kind == LK_VAL) {            /* SOMA_967: table-layout: fixed: manda la primera fila */
        int usado = 0, libres = 0; for (int i = 0; i < ncols; i++) { widths[i] = -1; const struct wlen *w = b->tj ? tj_ancho(b->tj, i) : 0; if (w) widths[i] = lenv(w, avail, 0); }
        for (struct wbox *q = b->first; q; q = q->next) if (q->kind == BK_TROW) { for (struct wbox *c = q->first; c; c = c->next) if (c->col < ncols && c->st->width.kind == LK_VAL) { int wv = lenv(&c->st->width, avail, 0) + (c->st->box_sizing || c->st->width.pct ? 0 : c->pl + c->pr + c->bl + c->br); for (int k = 0; k < c->colspan && c->col + k < ncols; k++) widths[c->col + k] = wv / c->colspan; } break; }
        for (int i = 0; i < ncols; i++) if (widths[i] < 0) libres++; else usado += widths[i];
        int resto = wmax(0, avail - usado), k = 0; int64_t ac = 0, dado = 0; for (int i = 0; i < ncols; i++) if (widths[i] < 0) { widths[i] = resto / libres + (k++ < resto % libres); } else if (!libres && usado > 0) { ac += widths[i]; int64_t t = ac * avail / usado; widths[i] = (int)(t - dado); dado = t; }
    } else
    if (avail <= sum_mn) { for (int i = 0; i < ncols; i++) widths[i] = mn[i]; }
    else if (avail >= sum_mx) {
        int extra = avail - sum_mx, flex = 0; for (int i = 0; i < ncols; i++) if (!fx[i]) flex += mx[i] > 0 ? mx[i] : 1;
        int allf = flex == 0; if (allf) for (int i = 0; i < ncols; i++) flex += mx[i] > 0 ? mx[i] : 1;
        int given = 0, lastf = -1;
        for (int i = 0; i < ncols; i++) {
            widths[i] = mx[i];
            if (allf || !fx[i]) { int add = (int)((int64_t)extra * (mx[i] > 0 ? mx[i] : 1) / (flex ? flex : 1)); widths[i] += add; given += add; lastf = i; }
        }
        if (lastf >= 0) widths[lastf] += extra - given;
    } else {
        int64_t den = sum_mx - sum_mn, num = avail - sum_mn;
        for (int i = 0; i < ncols; i++) widths[i] = mn[i] + (int)((int64_t)(mx[i] - mn[i]) * num / (den ? den : 1));
    }
    int nr = 0; for (struct wbox *r = b->first; r; r = r->next) if (r->kind == BK_TROW) nr++;
    int *rh = (int *)kmalloc(sizeof(int) * (size_t)(nr + 1) * 3); if (!rh) return 0;
    int *rowy = rh + nr + 1, *rowb = rowy + nr + 1; struct wbox **rows = (struct wbox **)kmalloc(sizeof(*rows) * (size_t)(nr + 1)); if (!rows) { kfree(rh); return 0; }
    int ri = 0; for (struct wbox *r = b->first; r; r = r->next) if (r->kind == BK_TROW) rows[ri++] = r;
    int colx[MAXCOLS + 1]; colx[0] = sp; for (int i = 0; i < ncols; i++) colx[i + 1] = colx[i] + widths[i] + sp;
    int totw = colx[ncols];
    for (int r = 0; r < nr; r++) {
        int h = 0, lb = 0;
        for (struct wbox *c = rows[r]->first; c; c = c->next) {
            if (c->col >= ncols) continue;
            int span = wmin(c->colspan, ncols - c->col); c->w = colx[c->col + span] - sp - colx[c->col];
            c->def_h = -1; c->cbh = -1; lay_bfc(L, c);
            int mh = (c->st->height.kind == LK_VAL && !c->st->height.pct) ? c->st->height.px + (c->st->box_sizing ? 0 : c->pt + c->pb + c->bt + c->bb) : 0;
            c->est_h = c->h; c->est_w = c->st->vertical_align == VA_TOP || c->st->vertical_align == VA_MIDDLE || c->st->vertical_align == VA_BOTTOM ? -1 : first_baseline(c, 0);      /* SOMA_1039: su alto de verdad y su linea base: las celdas "baseline" (las de siempre en display: table-cell) se ponen por ella, no en medio */
            if (c->h < mh) { c->cont_h = c->h; c->h = mh; }
            if (c->rowspan == 1 && c->h > h) h = c->h;
            if (c->est_w > lb) lb = c->est_w;
        }
        for (struct wbox *c = rows[r]->first; c; c = c->next) if (c->col < ncols && c->rowspan == 1 && c->est_w >= 0 && lb - c->est_w + c->est_h > h) h = lb - c->est_w + c->est_h;
        rowb[r] = lb;
        const struct wlen *rl = rows[r]->flags & BF_ANON || !rows[r]->st ? 0 : &rows[r]->st->height;                 /* SOMA_993: la altura de la fila */
        if (rl && rl->kind == LK_VAL && (!rl->pct || b->def_h > 0)) h = wmax(h, lenv(rl, wmax(0, b->def_h), 0));
        rh[r] = h;
    }
    for (int r = 0; r < nr; r++) for (struct wbox *c = rows[r]->first; c; c = c->next) {
        if (c->rowspan <= 1 || c->col >= ncols) continue;
        int span = wmin(c->rowspan, nr - r), tot = sp * (span - 1); for (int k = 0; k < span; k++) tot += rh[r + k];
        if (c->h > tot) rh[r + span - 1] += c->h - tot;
    }
    int ycur = y + sp;
    if (nr && b->def_h > 0) {                                           /* SOMA_993: una tabla con altura reparte lo que sobra entre sus filas (primero, las que no dicen la suya) */
        int tot = ycur - top + sp * nr, base = 0, solo = 0; for (int r = 0; r < nr; r++) tot += rh[r];
        for (int r = 0; r < nr; r++) if (rh[r] && (rows[r]->flags & BF_ANON || !rows[r]->st || rows[r]->st->height.kind != LK_VAL)) { solo = 1; base += rh[r]; }
        if (!solo) for (int r = 0; r < nr; r++) base += rh[r];
        int sobra = b->def_h - tot, falta = sobra, bs = base; if (sobra > 0 && base > 0) for (int r = 0; r < nr && bs > 0; r++) if (!solo || (rh[r] && (rows[r]->flags & BF_ANON || !rows[r]->st || rows[r]->st->height.kind != LK_VAL))) { int q = (int)((int64_t)falta * rh[r] / bs); bs -= rh[r]; falta -= q; rh[r] += q; }
    }
    for (int r = 0; r < nr; r++) { rowy[r] = ycur; ycur += rh[r] + sp; }
    if (b->tj && b->tj->nc == ncols && b->tj->nr == nr) { for (int i = 0; i <= ncols; i++) b->tj->x[i] = left + colx[i]; for (int r = 0; r < nr; r++) b->tj->y[r] = rowy[r]; b->tj->y[nr] = ycur; }      /* SOMA_1126 */
    for (int r = 0; r < nr; r++) {
        struct wbox *row = rows[r]; row->x = left + sp; row->y = rowy[r]; row->w = wmax(0, totw - 2 * sp); row->h = rh[r]; row->kind = BK_TROW; if (!(row->flags & BF_ANON) && row->st && row->st->position == P_RELATIVE) { row->flags |= BF_REL; rel_pon(row, totw, -1); desplaza(row); }
        for (struct wbox *c = row->first; c; c = c->next) {
            if (c->col >= ncols) continue;
            int span = wmin(c->rowspan, nr - r), full = sp * (span - 1); for (int k = 0; k < span; k++) full += rh[r + k];
            int nat = c->est_h, extra = full - nat; int va = c->st->vertical_align;
            c->x = colx[c->col] - sp; c->y = 0;
            if (extra > 0) shift_content(c, va == VA_BOTTOM ? extra : va == VA_MIDDLE ? extra / 2 : c->est_w >= 0 ? wmin(extra, rowb[r] - c->est_w) : 0);
            c->h = wmax(full, c->h); if ((c->flags | row->flags) & BF_REL) { rel_pon(c, totw, -1); desplaza(c); }      /* SOMA_1098_ENCAJE: position: relative en una celda */
            for (struct wbox *a = c->abs_chain; a; a = a->abs_next) lay_abs(L, c, a);         /* SOMA_1039: con su alto de verdad, el de la fila */
        }
        for (struct wbox *a = row->abs_chain; a; a = a->abs_next) lay_abs(L, row, a);
    }
    for (struct wbox *c = b->first; c; c = c->next) if (c->flags & BF_ABS) { c->sx = left; c->sy = y; }
    b->baseline = nr ? rowy[0] + (rowb[0] > 0 ? rowb[0] : rh[0]) : -1;     /* SOMA_1126: la de su primera fila; sin celdas "baseline", su borde de abajo */
    kfree(rows); kfree(rh);
    return ycur - top;
}

/* ----------------------------- posicionamiento absoluto ----------------------------- */
/* SOMA_1098_ENCAJE: un absoluto dentro de un elemento en linea posicionado (<a style="position:relative">...::before) se mide respecto a lo que ocupan los renglones de
 * ese elemento, que no tiene caja propia. Antes se media respecto a la caja de mas afuera: el ::before invisible de un enlace del pie tapaba Google Vuelos entero */
static int node_within(const struct wnode *a, const struct wnode *n, const struct wnode *stop);
static int cb_en_linea(const struct wbox *cb, const struct wbox *a, int *x, int *y, int *w, int *h)
{
    const struct wnode *fin = cb ? cb->node : 0, *e = a->node ? a->node->parent : 0;
    for (; e && e != fin; e = e->parent) if (e->type == WN_ELEM && !e->box && e->st && e->st->display == D_INLINE && (e->st->position == P_RELATIVE || e->st->position == P_STICKY)) break;
    if (!e || e == fin) return 0;
    int x0 = INT32_MAX, y0 = INT32_MAX, x1 = INT32_MIN, y1 = INT32_MIN, ox = 0, oy = 0, suyas = 0;
    for (const struct wbox *p = a->parent; p; p = p->parent) {              /* de su bloque hacia fuera, con el origen de p respecto a cb */
        ox = oy = 0; for (const struct wbox *q = p; q && q != cb; q = q->parent) { ox += q->x; oy += q->y; }
        for (int i = 0; i < p->ndecos; i++) if (p->decos[i].node == e) { suyas = 1; x0 = wmin(x0, ox + p->decos[i].x0); y0 = wmin(y0, oy + p->decos[i].y0); x1 = wmax(x1, ox + p->decos[i].x1); y1 = wmax(y1, oy + p->decos[i].y1); }
        for (int i = 0; i < p->nfrags && !suyas; i++) { const struct wfrag *f = &p->frags[i]; if (!f->node || !node_within(f->node, e, p->node)) continue; x0 = wmin(x0, ox + f->x); y0 = wmin(y0, oy + f->y - asc_de(f->st)); x1 = wmax(x1, ox + f->x + f->w); y1 = wmax(y1, oy + f->y + dsc_de(f->st)); }
        for (int i = 0; i < p->nitems && !suyas; i++) { const struct wbox *k = p->items[i].type == II_ATOM ? p->items[i].box : 0; if (!k || !k->node || !node_within(k->node, e, p->node)) continue; x0 = wmin(x0, ox + k->x); y0 = wmin(y0, oy + k->y); x1 = wmax(x1, ox + k->x + k->w); y1 = wmax(y1, oy + k->y + k->h); }
        if (x1 >= x0 || p == cb) break;
    }
    if (x1 < x0) return 0;
    *x = x0; *y = y0; *w = x1 - x0; *h = y1 - y0; return 1;
}
static void lay_abs(struct wlay *L, struct wbox *cb, struct wbox *a)    /* SOMA_967: rehecho segun CSS Position */
{
    const struct wstyle *s = a->st; int fixed = (a->flags & BF_FIXED) != 0, c0x, c0y, cwid, chei;
    if (fixed || cb == L->root || !cb) { c0x = 0; c0y = 0; cwid = L->vw; chei = L->vh; }
    else { c0x = cb->bl; c0y = cb->bt; cwid = cb->w - cb->bl - cb->br; chei = cb->h - cb->bt - cb->bb; }
    if (!fixed) (void)cb_en_linea(cb ? cb : L->root, a, &c0x, &c0y, &cwid, &chei);
    int hl = s->left.kind == LK_VAL, hr = s->right.kind == LK_VAL, ht = s->top.kind == LK_VAL, hb = s->bottom.kind == LK_VAL;
    int lv = hl ? lenv(&s->left, cwid, 0) : 0, rv = hr ? lenv(&s->right, cwid, 0) : 0, tv = ht ? lenv(&s->top, chei, 0) : 0, bv = hb ? lenv(&s->bottom, chei, 0) : 0;
    int ax = a->sx, ay = a->sy; for (struct wbox *p = a->parent; p && p != cb; p = p->parent) { ax += p->x; ay += p->y; }
    edges(a, cwid); intrinsic(L, a); a->relx = a->rely = 0; pon_bfc(a);
    int ex = relh(a), mn, mx, w, hueco = wmax(0, cwid - lv - rv - a->ml - a->mr - ex), altof = alto_css(a, chei), rw = 0, rh = 0; lim_h(a, cwid, &mn, &mx);
    if (!hl && !hr && !a->est_x && ax > c0x && ax < c0x + cwid) hueco = wmax(0, c0x + cwid - ax - a->ml - a->mr - ex);
    if (altof < 0 && ht && hb && s->height.kind != LK_FIT && a->kind != BK_TABLE) { altof = wmax(0, chei - tv - bv - a->mt - a->mb - relv(a)); if (a->kind == BK_REPL) altof = -1; }
    if (a->kind == BK_REPL) { repl_size(L, a, cwid, chei, &rw, &rh); w = rw; }
    else if (s->width.kind == LK_VAL) w = wmax(0, lenv(&s->width, cwid, 0) - (s->box_sizing ? ex : 0)); else if (s->width.kind == LK_MINC) w = a->imin;
    else if (hl && hr && s->width.kind != LK_FIT && a->kind != BK_TABLE) w = hueco; else if (s->ar_w && altof >= 0) w = ancho_prop(a, altof); else w = s->width.kind == LK_MINC ? a->imin : s->width.kind == LK_FIT && s->width.px ? a->imax : wmin(wmax(a->imin, hueco), a->imax);
    a->w = wclamp(w, mn, mx) + ex; if (a->kind == BK_TABLE && !(s->tabla_fija && s->width.kind == LK_VAL) && a->w < a->imin + ex) a->w = a->imin + ex;
    if (a->kind == BK_REPL) repl_alto(L, a, cwid, chei);
    else { int m0, m1; lim_v(a, chei, &m0, &m1); if (altof < 0) altof = alto_prop(a, a->w - ex); if (altof >= 0) coloca(L, a, wclamp(altof, m0, m1) + relv(a), chei); else (void)mide(L, a, cwid, chei); }
    if (hl && hr) { int f = cwid - lv - rv - a->w - a->ml - a->mr; if (f > 0) { if ((a->mauto & 3) == 3) { a->ml += f / 2; a->mr += f - f / 2; } else if (a->mauto & 1) a->ml += f; else if (a->mauto & 2) a->mr += f; } }
    if (ht && hb) { int f = chei - tv - bv - a->h - a->mt - a->mb; if (f > 0) { if ((a->mauto & 12) == 12) { a->mt += f / 2; a->mb += f - f / 2; } else if (a->mauto & 4) a->mt += f; else if (a->mauto & 8) a->mb += f; } }
    if (a->est_x == 1) ax += (a->est_w - a->w - a->ml - a->mr) / 2; else if (a->est_x == 2) ax += a->est_w - a->w - a->ml - a->mr;
    if (a->est_y == 1) ay += (a->est_h - a->h - a->mt - a->mb) / 2; else if (a->est_y == 2) ay += a->est_h - a->h - a->mt - a->mb;
    if (hl) a->x = c0x + lv + a->ml; else if (hr) a->x = c0x + cwid - rv - a->w - a->mr; else a->x = ax + a->ml;
    if (ht) a->y = c0y + tv + a->mt; else if (hb) a->y = c0y + chei - bv - a->h - a->mb; else a->y = ay + a->mt;
    desplaza(a);
}

/* ----------------------------- contenido ----------------------------- */
/* el alto que tendra por dentro un <button>: el suyo o, desde SOMA_1013, el minimo; -1 = el de lo que lleva */
static int alto_boton(const struct wbox *b) { int mn, mx; if (b->def_h >= 0) return b->def_h; lim_v(b, b->cbh, &mn, &mx); return mn > 0 ? mn : -1; }
static uint32_t s_maq_n;                                               /* SOMA_1317: sube cada vez que se coloca algo */
#include "web_recoloca.inc"   /* SOMA_1036_RECOLOCA */
/* SOMA_1039: las primeras *q lineas de b y de los bloques de dentro. 1 si hay mas: *y1 es donde acaba la ultima que se ve (desde el borde del que recorta) y
 * la caja que la lleva se queda con cuantas ensena (rec). u: la ultima con lineas; oy: donde empieza b */
static int recorta_lineas(struct wbox *b, int *q, struct wbox **u, int oy, int *y1, int depth)
{
    b->rec = 0; if (depth > 60) return 0;
    if (b->nfrags) {
        const struct wstyle *s = b->st; for (struct wbox *p = b; !s && p; p = p->parent) s = p->st;
        int lh = s ? wmax(1, wc_line_px(s)) : 1, n = wmax(1, (b->cont_h + lh / 2) / lh);
        if (*q <= 0) { if (*u) (*u)->rec = (*u)->rec0; return 1; }
        b->rec0 = (uint8_t)wmin(n, 255);
        if (n > *q) { b->rec = (uint8_t)*q; *y1 = oy + b->bt + b->pt + lh * *q; b->h = b->bt + b->pt + lh * *q + b->pb + b->bb; *q = 0; return 1; }
        *q -= n; *u = b; *y1 = oy + b->h - b->bb - b->pb; return 0;
    }
    for (struct wbox *c = b->first; c; c = c->next) {
        if (c->flags & (BF_ABS | BF_FLOAT)) continue;
        if (c->kind != BK_BLOCK || (c->flags & BF_BFC)) { if (*q > 0 || c->h <= 0) continue; if (*u) (*u)->rec = (*u)->rec0; return 1; }
        if (recorta_lineas(c, q, u, oy + c->y, y1, depth + 1)) { if (depth) b->h = wmin(b->h, *y1 - oy + b->pb + b->bb); return 1; }
    }
    return 0;
}
static int tiene_alto_pct(const struct wbox *b) { for (const struct wbox *c = b->first; c; c = c->next) if (!(c->flags & BF_ANON) ? c->st && c->st->height.kind == LK_VAL && c->st->height.pct : tiene_alto_pct(c)) return 1; for (int i = 0; i < b->nitems; i++) { const struct wbox *c = b->items[i].box; if (c && c->st && b->items[i].type == II_ATOM && c->st->height.kind == LK_VAL && c->st->height.pct) return 1; } return 0; }
static void lay_content_x(struct wlay *L, struct wbox *b, struct wctx *cx)
{
    wu_tick();
    if (b->node && b->node->tag == WT_BUTTON && b->kind == BK_BLOCK && !b->pad0 && !(b->flags & BF_ANON) && !wl181_off() && alto_boton(b) >= 0) {
        /* SOMA_181: el contenido de un <button> con alto fijo se centra en vertical (como en los navegadores) */
        b->pad0 = 1; int sdh = b->def_h, spt = b->pt, spb = b->pb, hay = alto_boton(b);
        if (sdh >= 0 && !(b->abs_chain) && tiene_alto_pct(b)) {               /* SOMA_1098_ENCAJE: <button style="height:36px"><span style="height:100%">: el % es del alto del boton; lo que sobre, repartido */
            lay_bfc(L, b); int sobra = hay - b->sch; if (sobra > 1) { shift_content(b, sobra / 2); b->desp = 0; }
            b->pad0 = 0; return;
        }
        b->def_h = -1; lay_bfc(L, b);
        int ch0 = sdh < 0 ? b->sch : wmin(b->sch, b->cont_h), h0 = b->h, c0 = b->cont_h; b->def_h = sdh;
        if (ch0 < hay) { int off = (hay - ch0) / 2; b->pt = spt + off; b->pb = spb + (hay - ch0 - off); b->def_h = sdh < 0 ? -1 : ch0; }
        else if (sdh < 0) { b->pad0 = 0; return; }
        lay_bfc(L, b); if (sdh < 0) { b->h = h0; b->cont_h = c0; }
        b->def_h = sdh; b->pt = spt; b->pb = spb; b->pad0 = 0;
        return;
    }
    if (b->kind == BK_BLOCK && b->st && b->st->ac_hay && b->st->align_content != JC_START && !(b->flags & BF_ANON) && !b->pad0) {
        /* SOMA_1008: align-content tambien vale en un bloque: su contenido, centrado o abajo si le sobra alto */
        b->pad0 = 1; lay_bfc(L, b); int sobra = b->cont_h - b->sch, off = 0, ex = 0; if (sobra > 0) reparte(b->st->align_content, sobra, 1, &off, &ex);
        if (off > 0) { int sdh = b->def_h, spt = b->pt, h = b->cont_h; b->pt = spt + off; b->def_h = h - off; lay_bfc(L, b); b->def_h = sdh; b->pt = spt; b->cont_h = h; }
        b->pad0 = 0; return;
    }
    int ex_v = b->pt + b->pb + b->bt + b->bb, top = b->pt + b->bt;
    int cw = wmax(0, b->w - b->pl - b->pr - b->bl - b->br);
    if (web_stack_left() < 5000 || L->depth > 180) { b->h = ex_v; return; }
    L->depth++;
    int ch = 0, tit0 = 0, tit1 = 0, dh0 = b->def_h; b->baseline = -1;
    switch (b->kind) {
    case BK_REPL: ch = b->cont_h; break;
    case BK_BLOCK:
        b->mc_n = 0;
        if (b->st && !(b->flags & BF_ANON) && (b->st->col_n > 1 || b->st->col_w > 0) && !wl181_off()) { L->sinmemo++; ch = lay_multicol(L, b, cx, cw); L->sinmemo--; memo_quita(b); }   /* SOMA_534_COLUMNAS */
        else ch = b->items ? lay_inline(L, b, cx, cw) : lay_blocks(L, b, cx, cw);
        break;
    case BK_FLEX: ch = lay_flex(L, b, cw); break;
    case BK_GRID: ch = lay_grid(L, b, cw); break;
    case BK_TABLE:
        for (struct wbox *c = b->first; c; c = c->next) if (c->tab_sub == TS_CAPTION) { size_block_w(L, c, b->w, -1, 0); lay_bfc(L, c); }
        tit0 = titulos(b, 0); tit1 = titulos(b, 1); titulos_pon(b, 0, 0);
        if (tit0 + tit1 && dh0 >= 0 && b->st->height.kind != LK_VAL) b->def_h = wmax(0, dh0 - tit0 - tit1);      /* estirada (flex, rejilla): el alto es el de todo; con height, el de la tabla sin sus titulos */
        ch = lay_table(L, b, cw); break;
    default: break;
    }
    if (b->kind != BK_REPL) {
        if (b->flags & BF_BFC) { int bt2 = cx->fl->maxb - top; if (bt2 > ch) ch = bt2; }
        else if (b->st && b->st->clearfix && !(b->flags & BF_ANON)) {
            int bm = -BIG; for (int i = 0; i < cx->fl->n; i++) if (cx->fl->r[i].y0 >= cx->oy + top && cx->fl->r[i].y1 > bm) bm = cx->fl->r[i].y1;
            if (bm != -BIG && bm - cx->oy - top > ch) ch = bm - cx->oy - top;
        }
        struct wbox *le = leyenda(b); b->ley = 0;
        if (le && !wl181_off()) {
            int sube = wmin(b->bt, le->h), lh = le->h; for (struct wbox *c = b->first; c; c = c->next) if (c != le && !(c->flags & BF_ABS)) c->y -= sube;
            le->y = 0; ch -= sube; if (ch < 0) ch = 0;
            if (lh > b->bt) b->ley = (lh - b->bt) / 2;
        }
        b->sch = ch;   /* SOMA_181 */
        if (b->def_h >= 0) ch = b->def_h;
        else if (b->st && !(b->flags & BF_ANON)) {
            const struct wstyle *s = b->st;
            if (s->min_h.kind == LK_VAL) { int mh = lenv(&s->min_h, b->cbh < 0 ? 0 : b->cbh, 0); if (s->box_sizing) mh -= ex_v; if (ch < mh) ch = mh; }
        }
        if (b->st && !(b->flags & BF_ANON) && b->st->max_h.kind == LK_VAL && !(b->st->max_h.pct && b->cbh < 0)) { int mn, mx; lim_v(b, b->cbh, &mn, &mx); if (ch > mx) ch = mx; }      /* SOMA_1098_ENCAJE: tambien en %: el aviso de cookies de ikea.com (max-height: calc(100% - 48px)) se salia por arriba */
        b->cont_h = ch;
    }
    if (b->kind != BK_REPL && b->st && !(b->flags & BF_ANON) && b->st->rec_l && !wl181_off()) {   /* SOMA_181: -webkit-line-clamp */
        int q = b->st->rec_l, y1 = 0; struct wbox *u = 0; if (recorta_lineas(b, &q, &u, 0, &y1, 0) && y1 - top < ch) { ch = y1 - top; b->cont_h = ch; if (b->st->overflow_y) b->baseline = -1; }
    }
    b->h = ch + top + b->pb + b->bb;
    if (tit0 + tit1) { b->h += tit0; titulos_pon(b, 1, b->h); b->h += tit1; }
    b->def_h = dh0;
    desplaza(b);
    for (struct wbox *a = b->abs_chain; a; a = a->abs_next) lay_abs(L, b, a);
    L->depth--;
}

/* ----------------------------- API ----------------------------- */
/* SOMA_526_CANVAS: lo que el canvas 2D necesita de la maquetacion: texto con las fuentes del navegador e imagenes de la pagina */
#define CV526_NL 16
static struct wlay *g_cv526_lay[CV526_NL];
static const void *cv_filtro(struct wdoc *d, const char *t); static int cv_junta(uint32_t *dst, uint32_t *s, int W, int H, const int *z, const uint8_t *mk, int op, const void *fil, uint32_t scol, int sig);   /* web_lienzo.inc */
static int cv995_cara(struct wdoc *d, const char *fam, int peso, int it, int px) { return d && d->css_de ? wc_cara((struct wcss *)d->css_de, fam, peso, it, px) : 0; }
static void cv526_text(uint8_t *mask, int mw, int mh, int x, int base, const char *s, uint32_t n, int px, int fl)
{
    if (fb_target_on()) return;                               /* ya hay un bufer propio en curso: fb_target_begin no se anida */
    uint32_t *tmp = (uint32_t *)kmalloc((size_t)mw * (size_t)mh * 4u); if (!tmp) return;
    fb_target_begin(tmp, (uint32_t)mw, (uint32_t)mh);
    fb_fill_rect(0, 0, (uint32_t)mw, (uint32_t)mh, 0xFF000000u);
    wf_draw(x, base, s, n, px, 0xFFFFFF, fl, 255);
    fb_target_end();
    for (size_t i = 0; i < (size_t)mw * (size_t)mh; i++) { uint32_t p = tmp[i]; mask[i] = (uint8_t)((((p >> 16) & 255) + ((p >> 8) & 255) + (p & 255)) / 3); }
    kfree(tmp);
}
static int cv526_text_w(const char *s, uint32_t n, int px, int fl, int *asc, int *dsc)
{
    *asc = wf_web_ascent(px); *dsc = wf_web_descent(px); return wf_width64(s, n, px, fl);   /* en 1/64 px; la macro de arriba le pone WF_WEB, como al dibujar */
}
static int cv526_page_img(struct wdoc *d, struct wnode *img, const uint32_t **px, int *w, int *h, int *alpha, int *nw, int *nh)
{
    for (int i = 0; i < CV526_NL; i++) {
        struct wlay *L = g_cv526_lay[i]; if (!L || L->d != d) continue;
        struct wimginfo ii; const char *src = wl_img_src(img);
        if (!src || !L->img_cb) return 0;
        memset(&ii, 0, sizeof ii); ii.ahora = 1; if (!L->img_cb(L->img_ud, src, &ii) || ii.state != 2 || !ii.px) return 0;
        *px = ii.px; *w = ii.pw > 0 ? ii.pw : ii.w; *h = ii.ph > 0 ? ii.ph : ii.h; *alpha = ii.has_alpha; *nw = ii.w > 0 ? ii.w : *w; *nh = ii.h > 0 ? ii.h : *h; return *w > 0 && *h > 0;
    }
    return 0;
}
struct wlay *wl_new(struct wdoc *d, struct wcss *css, wl_img_cb cb, void *ud)
{
    wc_lh_normal = lh_normal; svg_ganchos_pon();
    struct wlay *L = (struct wlay *)kmalloc(sizeof(*L)); if (!L) return 0;
    memset(L, 0, sizeof *L); L->d = d; L->css = css; L->img_cb = cb; L->img_ud = ud; L->ar.limit = 48u << 20; L->zoom = 100;
    for (int i = 0; i < CV526_NL; i++) if (!g_cv526_lay[i]) { g_cv526_lay[i] = L; break; }
    wd_canvas.cara = cv995_cara; wd_canvas.text = cv526_text; wd_canvas.text_w = cv526_text_w; wd_canvas.page_img = cv526_page_img; wd_canvas.filtro = cv_filtro; wd_canvas.junta = cv_junta;
    return L;
}
void wl_free(struct wlay *L)
{
    if (!L) return;
    for (int i = 0; i < CV526_NL; i++) if (g_cv526_lay[i] == L) g_cv526_lay[i] = 0;
    wa_free_all(&L->ar); if (L->deferred) kfree(L->deferred);
    if (L->ord) kfree(L->ord);
    if (L->ordt) kfree(L->ordt);
    svg_suelta(L); kfree(L);
}
static void clear_boxes(struct wnode *n)
{
    /* SOMA_188: arbol compuesto (los arboles sombra tambien) y nodos de ::before/::after: si no, quedaban punteros a cajas
       de la maquetacion anterior (ya liberada) en los nodos sombra -> uso tras liberar al hacer clic en un <input> sombra */
    for (struct wnode *c = n; c; c = wd_walk_next(c, n)) {
        c->box = 0; c->lm = 0;
        if (c->type == WN_ELEM && c->st) for (int k = 0; k < 3; k++) { struct wnode *ps = c->st->pse[k]; if (ps) { ps->box = 0; for (struct wnode *t = ps->first; t; t = t->next) t->box = 0; } }
        if (c->type == WN_ELEM && c->shadow) c->shadow->box = 0;
    }
}
static void extent(struct wlay *L, struct wbox *b, int ox, int oy, int depth)
{
    if (depth > 80 || web_stack_left() < 3000) return;
    int x = ox + b->x + b->rdx, y = oy + b->y + b->rdy;
    if (x + b->w > L->doc_w) L->doc_w = x + b->w;
    if (y + b->h > L->doc_h) L->doc_h = y + b->h;
    if (b->st && !(b->flags & BF_ANON) && (b->st->overflow_x || b->st->overflow_y) && depth > 0) return;   /* SOMA_1098_ENCAJE: tampoco lo colocado respecto a ella: la recorta igual (instant-gaming.com decia medir 1293 de ancho) */
    for (struct wbox *c = b->first; c; c = c->next) if (!(c->flags & BF_ABS)) extent(L, c, x, y, depth + 1);
    for (int i = 0; i < b->nitems; i++) { struct wbox *c = b->items[i].box; if (c && (b->items[i].type == II_ATOM || b->items[i].type == II_FLOAT)) extent(L, c, x, y, depth + 1); }
    for (struct wbox *a = b->abs_chain; a; a = a->abs_next) if (!(a->flags & BF_FIXED)) extent(L, a, x, y, depth + 1);
}
static void mide_desplaza(struct wlay *L, int otra);
/* lo que se sabe cuando todo esta en su sitio: hasta donde llega la pagina y su fondo. otra: 1 = otra vez, 2 = solo el fondo */
static void remata(struct wlay *L, struct wbox *root, int otra)
{
    struct wnode *h = L->d->html; if (otra < 2) {
    if (otra) { L->doc_w = L->vw; L->doc_h = 0; }
    mide_desplaza(L, otra);                                           /* SOMA_988 */
    extent(L, root, 0, 0, 0);
    if (root->y + root->h + root->mb > L->doc_h) L->doc_h = root->y + root->h + root->mb;
    }
    L->canvas_bg = 0; L->canvas_nodes[0] = L->canvas_nodes[1] = 0;
    /* fondo del lienzo: el del html o, si no tiene, el del body */
    struct wnode *body = L->d->body;
#define TIENE_FONDO(s) ((s)->bg_color || (s)->fon || (s)->bg_image)   /* SOMA_965 */
    if (TIENE_FONDO(h->st)) { L->canvas_bg = h->st->bg_color; L->canvas_nodes[0] = h; }
    else if (body && body->st && TIENE_FONDO(body->st)) { L->canvas_bg = body->st->bg_color; L->canvas_nodes[0] = body; }
    if (!L->canvas_bg && h->st->esquema == 2) L->canvas_bg = 0xFF121212u;      /* SOMA_1319: color-scheme: dark: el fondo que pone Chrome */
}
static void coloca_todo(struct wlay *L, int vw, int vh)          /* SOMA_1036: con L->inc, aprovechando las cajas que hay */
{
    L->doc_w = vw; L->doc_h = 0; L->depth = 0; L->root = 0; L->canvas_bg = 0; L->canvas_nodes[0] = L->canvas_nodes[1] = 0; L->pasada++;
    if (L->deferred) { kfree(L->deferred); L->deferred = 0; L->ndef = L->capdef = 0; }
    L->todas = L->ultima = 0; L->ord_ok = L->nord = 0;
    struct wnode *h = L->d->html; if (!h || !h->st) return;
    struct wbld B; memset(&B, 0, sizeof B); B.L = L; suelta_caja(L, h);
    struct wbox *root = mkbox(&B, h, h->st, BK_BLOCK); if (!root) return;
    root->flags |= BF_BFC; L->root = root; B.cb = root; h->box = root;
    build_content(&B, root, h, 0); root->fin = L->ultima; h->lm = 0;
    if (L->inc) for (struct wbox *b = L->todas; b; b = b->sigb) { if (b->bfcp) { b->flags &= (uint8_t)~BF_BFC; b->bfcp = 0; } if (b->pas != L->pasada) b->sch = b->sch0; }      /* como salieron de colocarse */
    size_block_w(L, root, vw, vh, 0);
    root->w = vw - root->ml - root->mr; root->x = root->ml; root->y = root->mt;
    root->mt_eff = root->mt; root->top_abs = 0;
    lay_bfc(L, root);
    svg_fuera_pon(L);                                                 /* SOMA_979 */
    remata(L, root, 0);
    for (struct wbox *b = L->todas; b; b = b->sigb) if (b->kind == BK_REPL) b->huella = repl_huella(L, b);
}
void wl_layout(struct wlay *L, int vw, int vh)
{
    s_maq_n++;
    if (!L || !L->d) return;
    if (vw < 16) vw = 16;
    if (vh < 16) vh = 16;
    L->vw = vw; L->vh = vh; L->inc = 0; wa_free_all(&L->ar); clear_boxes(L->d->root);
    coloca_todo(L, vw, vh); L->ar_base = L->ar.total;
}
void wl_retocada(struct wlay *L, int movido)
{
    if (!L->root) return;
    remata(L, L->root, movido ? 1 : 2);
}

/* ============================== pintado ============================== */
struct wpt { struct wlay *L; int cx0, cy0, cx1, cy1; int tx0, ty0, tx1, ty1, st, sb, sl, sr; /* SOMA_978: el trozo entero que se pinta; la vista de los pegajosos */ int scx, scy; uint32_t bg; int vx, vy; /* SOMA_181: origen del visor en pantalla */ };

static uint32_t mul_alpha(uint32_t c, int alpha)
{
    uint32_t a = c >> 24; a = a * (uint32_t)alpha / 255u; return (a << 24) | (c & 0xFFFFFF);
}
static void clip_apply(struct wpt *P) { fb_set_clip(P->cx0, P->cy0, P->cx1 - P->cx0, P->cy1 - P->cy0); }
static void clip_isect(struct wpt *P, int x, int y, int w, int h)
{
    if (x > P->cx0) P->cx0 = x;
    if (y > P->cy0) P->cy0 = y;
    if (x + w < P->cx1) P->cx1 = x + w;
    if (y + h < P->cy1) P->cy1 = y + h;
    if (P->cx1 < P->cx0) P->cx1 = P->cx0;
    if (P->cy1 < P->cy0) P->cy1 = P->cy0;
    clip_apply(P);
}
static void fillr(struct wpt *P, int x, int y, int w, int h, uint32_t argb)
{
    uint32_t a = argb >> 24; if (!a || w <= 0 || h <= 0) return;
    int x1 = x + w, y1 = y + h; if (x < P->cx0) x = P->cx0; if (y < P->cy0) y = P->cy0; if (x1 > P->cx1) x1 = P->cx1; if (y1 > P->cy1) y1 = P->cy1;
    if (x1 <= x || y1 <= y) return;
    if (a >= 255) fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)(x1 - x), (uint32_t)(y1 - y), argb & 0xFFFFFF);
    else fb_fill_rect_alpha(x, y, x1 - x, y1 - y, argb);
}
/* SOMA_1112_SUBRAYADO: las rayas del texto, con su color, su grosor, su estilo y su separacion, donde las pone Chrome (medido con letra de 10 a 64). y: arriba de la raya */
static void raya(struct wpt *P, const struct wstyle *s, int x, int y, int w, int g, uint32_t c)
{
    if (!(c >> 24)) return;
    int i0 = x < P->cx0 ? P->cx0 - x : 0;
    if (s->dec_st == 1) { fillr(P, x, y, w, g, c); fillr(P, x, y + g + 1, w, g, c); }
    else if (s->dec_st == 2 || s->dec_st == 3) { int t = s->dec_st == 2 ? g : g >= 3 ? 2 * g : 3 * g, h = s->dec_st == 2 || g >= 3 ? g : 2 * g; for (int i = i0 / (t + h) * (t + h); i < w && x + i < P->cx1; i += t + h) fillr(P, x + i, y, wmin(t, w - i), g, c); }
    else if (s->dec_st == 4) {                                           /* una onda de 4g + 3 de largo; los bordes, a medias */
        static const int8_t Y[16] = { 0, 24, 45, 59, 64, 59, 45, 24, 0, -24, -45, -59, -64, -59, -45, -24 }; int lar = 4 * g + 3, am = (3 * g * 2 + 3) * 9;      /* am: 0,29 (3g + 1,5) en 1/64 */
        for (int i = i0; i < w && x + i < P->cx1; i++) { int f = i % lar * 256 / lar, k = f >> 4, v = Y[k] + (Y[(k + 1) & 15] - Y[k]) * (f & 15) / 16, q = am + v * am / 64, r = q & 63;
            fillr(P, x + i, y + (q >> 6), 1, 1, mul_alpha(c, (64 - r) * 255 / 64)); fillr(P, x + i, y + (q >> 6) + 1, 1, g - 1, c); fillr(P, x + i, y + (q >> 6) + g, 1, 1, mul_alpha(c, r * 255 / 64)); } }
    else fillr(P, x, y, w, g, c);
}
static void rayas(struct wpt *P, const struct wstyle *s, int x, int by, int w, int asc, uint32_t tc, int alpha)
{
    int suyo = s->dec_hay & 2, g = suyo ? s->dec_g : wmax(1, s->font_px / 10), t20 = suyo ? g * 20 : wmax(20, s->font_px * 2); uint32_t c = mul_alpha(s->dec_hay & 1 ? s->dec_c : tc, alpha);
    if (s->text_decor & 1) raya(P, s, x, by + (s->dec_hay & 4 ? s->dec_off : (t20 + 39) / 40), w, g, c);
    if (s->text_decor & 2) raya(P, s, x, by - (40 * asc + 3 * t20 + 59) / 120, w, g, c);
    if (s->text_decor & 4) raya(P, s, x, by - asc - g, w, g, c);
}
static int isqrt_i(int v) { if (v <= 0) return 0; int r = 0; while ((r + 1) * (r + 1) <= v) r++; return r; }
static int corner_inset(int r, int row)   /* row 0..r-1 desde el borde superior (centros de pixel) */
{
    int t = 2 * r - 2 * row - 1; int v = 4 * r * r - t * t; int xs = isqrt_i(v);
    int in = r - (xs + 1) / 2; return in < 0 ? 0 : in;
}
static void rrect(struct wpt *P, int x, int y, int w, int h, int r, uint32_t argb)
{
    if (r <= 0 || w <= 0 || h <= 0) { fillr(P, x, y, w, h, argb); return; }
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r <= 0) { fillr(P, x, y, w, h, argb); return; }
    if (argb >> 24) { fb_fill_rrect_aa(x, y, w, h, r, argb); return; }      /* SOMA_PARCHE_028_UI: esquinas con antialias (respeta el recorte activo) */
    for (int i = 0; i < r; i++) {
        int in = corner_inset(r, i);
        fillr(P, x + in, y + i, w - 2 * in, 1, argb);
        fillr(P, x + in, y + h - 1 - i, w - 2 * in, 1, argb);
    }
    fillr(P, x, y + r, w, h - 2 * r, argb);
}
/* SOMA_152_WEB_FLUIDO: cache de imagenes ya escaladas (y recortadas al radio). Antes cada repintado completo de la vista
 * (al terminar una maquetacion, un reloj en JS, una imagen nueva...) volvia a escalar pixel a pixel todas las fotos
 * visibles: en una pagina de tarjetas era la mayor parte de los ~25 ms de pintado en QEMU. Ahora se escala una vez y se
 * copia. Clave: serial del mapa de bits (unico por decodificacion: nunca se confunde aunque se reutilice la direccion),
 * tamano mostrado, radio y opacidad. Mismo algoritmo y mismos pixeles que el camino sin cache. Solo hilo de la GUI. */
#ifndef SOMA_WEB_IMG_CACHE_KB
#define SOMA_WEB_IMG_CACHE_KB 12288
#endif
struct ic152 { uint32_t serial; int w, h, radius, alpha, cerca, opaque_mid; uint32_t *px; uint32_t bytes; uint64_t used; };
static struct ic152 s_ic152[32];
static uint32_t s_ic152_bytes; static uint64_t s_ic152_tick;
#include "web_escala.inc"   /* SOMA_1320_FOTOS */
/* devuelve 1 si todas las filas fuera de las esquinas quedaron opacas (alfa 255): se pueden copiar sin mezclar */
static int scale_rows152(const struct wimginfo *ii, int w, int h, int radius, int alpha, int cerca, uint32_t *out)
{
    struct esc S; int opaque_mid = 1; if (!esc_haz(&S, ii, w, h, radius, alpha, cerca, 0, w, 0, h)) return -1;
    for (int py = 0; py < h; py++) if (!esc_fila(&S, py, py, 0, out + (size_t)py * (size_t)w) && py >= S.radio && py < h - S.radio) opaque_mid = 0;
    esc_fuera(&S); return opaque_mid;
}
static int s_cerca;                                                      /* image-rendering: pixelated de lo que se pinta */
static const struct ic152 *icache_get152(const struct wimginfo *ii, int w, int h, int radius, int alpha)
{
    if (!ii->serial || w <= 0 || h <= 0) return 0;
    uint64_t bytes64 = (uint64_t)w * (uint64_t)h * 4u;
    if (bytes64 > (uint64_t)SOMA_WEB_IMG_CACHE_KB * 1024u / 3u) return 0;   /* imagenes enormes: camino normal (recortado) */
    uint32_t bytes = (uint32_t)bytes64;
    s_ic152_tick++;
    for (int i = 0; i < 32; i++) {
        struct ic152 *e = &s_ic152[i];
        if (e->px && e->serial == ii->serial && e->w == w && e->h == h && e->radius == radius && e->alpha == alpha && e->cerca == s_cerca) { e->used = s_ic152_tick; return e; }
    }
    /* hueco: la entrada menos usada, liberando hasta caber en el presupuesto */
    for (;;) {
        int victim = -1, empty = -1; uint64_t old = ~0ull;
        for (int i = 0; i < 32; i++) { if (!s_ic152[i].px) { if (empty < 0) empty = i; continue; } if (s_ic152[i].used < old) { old = s_ic152[i].used; victim = i; } }
        if (empty >= 0 && s_ic152_bytes + bytes <= (uint32_t)SOMA_WEB_IMG_CACHE_KB * 1024u) {
            struct ic152 *e = &s_ic152[empty];
            uint32_t *px = (uint32_t *)kmalloc(bytes); if (!px) return 0;
            e->opaque_mid = scale_rows152(ii, w, h, radius, alpha, s_cerca, px); if (e->opaque_mid < 0) { kfree(px); return 0; }
            e->serial = ii->serial; e->w = w; e->h = h; e->radius = radius; e->alpha = alpha; e->cerca = s_cerca; e->px = px; e->bytes = bytes; e->used = s_ic152_tick;
            s_ic152_bytes += bytes;
            return e;
        }
        if (victim < 0) return 0;
        kfree(s_ic152[victim].px); s_ic152_bytes -= s_ic152[victim].bytes; memset(&s_ic152[victim], 0, sizeof s_ic152[victim]);
    }
}

/* imagen escalada con promedio de muestras; radio opcional */
static void draw_image(struct wpt *P, int x, int y, int w, int h, const struct wimginfo *ii, int radius, int alpha)
{
    if (w <= 0 || h <= 0 || !ii->px || ii->w <= 0 || ii->h <= 0) return;
    int x0 = wmax(x, P->cx0), y0 = wmax(y, P->cy0), x1 = wmin(x + w, P->cx1), y1 = wmin(y + h, P->cy1);
    if (x1 <= x0 || y1 <= y0) return;
    if (fb_firma && ii->serial) { int q[7] = { radius, alpha, ii->pw, ii->ph, ii->w, ii->h, ii->has_alpha }; fb_firma_op(x, y, w, h, fb_firma_de((uint64_t)ii->serial << 8 | 15, q, sizeof q)); return; }      /* SOMA_1132 */
    int vw = x1 - x0, vh = y1 - y0;
    int iw = ii->pw > 0 ? ii->pw : ii->w, ih = ii->ph > 0 ? ii->ph : ii->h;
    if (!soma150_direct_image(w, h, iw, ih, radius, alpha)) {                    /* SOMA_152: cache de la imagen escalada */
        const struct ic152 *c = icache_get152(ii, w, h, radius, alpha);
        if (c) {
            const uint32_t *src = c->px + (size_t)(y0 - y) * (size_t)w + (size_t)(x0 - x);
            int r = radius > w / 2 ? w / 2 : radius; if (r > h / 2) r = h / 2;
            if (c->opaque_mid) {
                /* foto opaca: solo las filas de las esquinas redondeadas necesitan mezcla */
                int top = r - (y0 - y), bot = (y + h - r) - y0;            /* filas [0,top) y [bot,vh) llevan esquina */
                if (top < 0) top = 0;
                if (top > vh) top = vh;
                if (bot < top) bot = top;
                if (bot > vh) bot = vh;
                if (top > 0) fb_blit_alpha(x0, y0, src, vw, top, w);
                if (bot > top) fb_blit(x0, y0 + top, src + (size_t)top * (size_t)w, vw, bot - top, w);
                if (vh > bot) fb_blit_alpha(x0, y0 + bot, src + (size_t)bot * (size_t)w, vw, vh - bot, w);
            } else fb_blit_alpha(x0, y0, src, vw, vh, w);
            return;
        }
    }
#if SOMA_WEB_IMAGE_FASTPATH
    /* Sin escalado ni mascara: usar el bitmap original, sin copiar ni reservar
     * un temporal de la altura completa. fb_blit_alpha conserva la transparencia. */
    if (soma150_direct_image(w, h, iw, ih, radius, alpha)) {
        fb_blit_alpha(x0, y0, ii->px + (size_t)(y0 - y) * (size_t)iw + (size_t)(x0 - x), vw, vh, iw);
        return;
    }
#endif
    int tile_rows = vh;
#if SOMA_WEB_IMAGE_FASTPATH
    tile_rows = soma150_tile_rows(vw, vh);
#endif
    if (tile_rows <= 0) return;
    uint32_t *tmp = (uint32_t *)kmalloc((size_t)vw * (size_t)tile_rows * 4u);
#if SOMA_WEB_IMAGE_FASTPATH
    while (!tmp && tile_rows > 1) { tile_rows = (tile_rows + 1) / 2; if (tile_rows == 1) break;
        tmp = (uint32_t *)kmalloc((size_t)vw * (size_t)tile_rows * 4u); }
    if (!tmp && tile_rows == 1) tmp = (uint32_t *)kmalloc((size_t)vw * 4u);
#endif
    if (!tmp) return;
    struct esc S; if (!esc_haz(&S, ii, w, h, radius, alpha, s_cerca, x0 - x, vw, y0 - y, vh)) { kfree(tmp); return; }
    for (int row0 = 0; row0 < vh; row0 += tile_rows) {
        int nr = vh - row0 < tile_rows ? vh - row0 : tile_rows, opaca = 1;
        for (int j = row0; j < row0 + nr; j++) opaca &= esc_fila(&S, j, y0 + j - y, x0 - x, tmp + (size_t)(j - row0) * (size_t)vw);
        if (opaca) fb_blit(x0, y0 + row0, tmp, vw, nr, vw); else
        fb_blit_alpha(x0, y0 + row0, tmp, vw, nr, vw);
    }
    esc_fuera(&S);
    kfree(tmp);
}
static void paint_box(struct wpt *P, struct wbox *b, int ox, int oy, int alpha, int depth);
static void cursor_pinta(struct wpt *P, const struct wbox *b, int x, int y);   /* SOMA_969: web_sel.inc */
static uint32_t *capa_buf(int k, size_t n); static struct wbox *s_sin_tf, *s_tf_raiz; static int s_capa_prof;   /* web_capas.inc */
/* SOMA_1113_TROZOS: la caja que pide imagenes ahora mismo. Solo la pone quien pinta algo que no se sale de ella */
static struct { int ok, r[4]; } s_viv;
static void viv_pon(const struct wpt *P, int x, int y, int w, int h) { s_viv.ok = 1; s_viv.r[0] = wmax(x, P->cx0); s_viv.r[1] = wmax(y, P->cy0); s_viv.r[2] = wmin(x + w, P->cx1); s_viv.r[3] = wmin(y + h, P->cy1); }
int wl_vivo(int r[4]) { if (!s_viv.ok || s_capa_prof) return 0; memcpy(r, s_viv.r, sizeof s_viv.r); return 1; }
#include "web_fondo.inc"   /* SOMA_965_PINTURA */
#include "web_bpinta.inc"   /* SOMA_998_REMATES */
#include "web_tabla_pinta.inc"   /* SOMA_1126_TABLAS */
static void draw_border(struct wpt *P, int x, int y, int w, int h, const struct wbox *b, int alpha)   /* SOMA_965: ver anillo() */
{
    const struct wstyle *s = b->st; int g[4] = { b->bt, b->br, b->bb, b->bl }; uint32_t c[4]; uint8_t est[4]; struct wesq e; esq_pon(&e, s, w, h);
    if (!(g[0] | g[1] | g[2] | g[3]) || w <= 0 || h <= 0) return;
    if (s->bim && borde_img(P, b, x, y, w, h, g, alpha)) return;          /* SOMA_998 */
    int campo = 1, recto = !e.hay, igual = 1, dos = 0; for (int i = 0; i < 4; i++) { if (s->border_style[i] < 4 || s->border_style[i] > 5) campo = 0; if (s->border_style[i] >= BE_DOBLE && g[i]) dos = 1; est[i] = s->border_style[i] >= 4 ? 1 : s->border_style[i]; c[i] = mul_alpha(s->border_color[i] == 1 ? s->color : s->border_color[i], alpha); if (g[i] && c[i] != c[0]) igual = 0; }
    if (campo) {   /* SOMA_188: borde de control como el tema de Chrome: linea de 1px gris redondeada; el resto del grosor es relleno */
        if (!(c[0] & 0xFFFFFF)) c[0] = mul_alpha(0xFF767676u, alpha);
        for (int i = 0; i < 4; i++) { g[i] = 1; c[i] = c[0]; est[i] = 1; if (!s->radius) e.rx[i] = e.ry[i] = 512; }
        e.hay = 1; anillo(P, x, y, &e, g, c, est); return;
    }
    if (dos) { const int tb = b->node && (b->node->tag == WT_TABLE || b->node->tag == WT_TD || b->node->tag == WT_TH);
        for (int i = 0; i < 4 && !tb; i++) if (s->border_color[i] == 1 && s->border_style[i] >= BE_SURCO) c[i] = mul_alpha(0xFFEEEEEEu, alpha);      /* como Chrome: esos cuatro estilos sin color dicho no cogen el del texto (salvo border=1 en una tabla) */
        borde_doble(P, x, y, &e, g, c, est, s->border_style); return; }
    if (recto && (igual || !((g[0] || g[2]) && (g[1] || g[3])))) {
        for (int i = 0; i < 4; i++) { if (!g[i] || !est[i]) continue; int rx = i == 1 ? x + w - g[1] : x, ry = i == 2 ? y + h - g[2] : i & 1 ? y + g[0] : y, rw = i & 1 ? g[i] : w, rh = i & 1 ? h - g[0] - g[2] : g[i]; if (est[i] == 1) fillr(P, rx, ry, rw, rh, c[i]); else { if (i & 1) { ry = y; rh = h; } borde_recto(P, rx, ry, rw, rh, i & 1, est[i], c[i]); } }
        return;
    }
    anillo(P, x, y, &e, g, c, est);
}
static void draw_bgimage(struct wpt *P, const struct wbox *b, int x, int y, int w, int h, int alpha)
{
    const struct wstyle *s = b->st; struct wimginfo ii;
    if (!s->bg_image || !img_info(P->L, s->bg_image, &ii) || ii.state != 2 || !ii.px || ii.w <= 0 || ii.h <= 0) return;
    int px = x + b->bl, py = y + b->bt, pw = w - b->bl - b->br, ph = h - b->bt - b->bb;
    int dw = ii.w, dh = ii.h;
    int mode = s->bg_size_mode;
    /* SOMA_347_NAVEGADOR_ICONOS: un SVG con viewBox y sin width/height no tiene tamano propio: con background-size auto se
     * encaja como contain (CSS Images 3, "default sizing"). Antes se pintaba a 512x512 en una caja de 13 px: solo se veia
     * una esquina transparente (iconos de reloj y autor de 20minutos). */
    if (ii.ratio_only && (mode == 0 || (mode == 3 && s->bg_w.kind != LK_VAL && s->bg_h.kind != LK_VAL)) && pw > 0 && ph > 0) mode = 2;
    switch (mode) {
    case 1: { int64_t sx = (int64_t)pw * 1048576 / ii.w, sy = (int64_t)ph * 1048576 / ii.h, sc = sx > sy ? sx : sy; dw = (int)((ii.w * sc + 524288) >> 20); dh = (int)((ii.h * sc + 524288) >> 20); break; }
    case 2: { int64_t sx = (int64_t)pw * 1048576 / ii.w, sy = (int64_t)ph * 1048576 / ii.h, sc = sx < sy ? sx : sy; dw = (int)((ii.w * sc + 524288) >> 20); dh = (int)((ii.h * sc + 524288) >> 20); break; }
    case 3: { if (s->bg_w.kind == LK_VAL) dw = lenv(&s->bg_w, pw, ii.w); if (s->bg_h.kind == LK_VAL) { dh = lenv(&s->bg_h, ph, ii.h); if (s->bg_w.kind != LK_VAL) dw = (int)(((int64_t)ii.w * dh + ii.h / 2) / ii.h); } else if (s->bg_w.kind == LK_VAL) dh = (int)((int64_t)ii.h * dw / ii.w); break; }      /* SOMA_1119: "auto 13px" (boe.es): el ancho, en proporcion */
    default: break;
    }
    if (dw <= 0 || dh <= 0) return;
    if (P->L->img_cb && (dw > ii.pw || dh > ii.ph)) { struct wimginfo q; memset(&q, 0, sizeof q); q.painting = P->L->painting; q.ve_w = dw; q.ve_h = dh; (void)P->L->img_cb(P->L->img_ud, s->bg_image, &q); }
    int ox = px + (int)((int64_t)(pw - dw) * s->bg_pos_x / 100) + s->bg_off_x, oy = py + (int)((int64_t)(ph - dh) * s->bg_pos_y / 100) + s->bg_off_y;
    struct wpt Q = *P; clip_isect(&Q, px, py, pw, ph);
    int rep = s->bg_repeat;     /* SOMA_181: 0 repetir, 1 repeat-x, 2 repeat-y, 3 no-repeat (el pintado tenia 1=no-repeat, 2=x, 3=y: no-repeat se repetia en vertical) */
    int repx = wl181_off() ? (rep == 0 || rep == 2) : (rep == 0 || rep == 1), repy = wl181_off() ? (rep == 0 || rep == 3) : (rep == 0 || rep == 2);
    int tx0 = ox, ty0 = oy, tx1 = ox + dw, ty1 = oy + dh;
    if (repx) { while (tx0 > px) tx0 -= dw; tx1 = px + pw; }
    if (repy) { while (ty0 > py) ty0 -= dh; ty1 = py + ph; }
    int count = 0;
    for (int ty = ty0; ty < ty1 && count < 400; ty += dh) for (int tx = tx0; tx < tx1 && count < 400; tx += dw) { s_cerca = s->pixelado; draw_image(&Q, tx, ty, dw, dh, &ii, 0, alpha); count++; }
    P->cx0 = Q.cx0 * 0 + P->cx0; clip_apply(P);
}

static void paint_box(struct wpt *P, struct wbox *b, int ox, int oy, int alpha, int depth);

static int first_baseline(const struct wbox *b, int depth)
{
    if (depth > 20) return -1;
    if (b->nfrags) return b->frags[0].y;
    for (const struct wbox *c = b->first; c; c = c->next) { if ((c->flags & BF_ABS) || c->tab_sub == TS_CAPTION) continue; int f = first_baseline(c, depth + 1); if (f >= 0) return c->y + f; }
    return -1;
}
static void roman_str(int n, char *o, int upper)
{
    static const int v[] = { 1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1 };
    static const char *r[] = { "m", "cm", "d", "cd", "c", "xc", "l", "xl", "x", "ix", "v", "iv", "i" };
    int k = 0; if (n <= 0 || n > 3999) { o[0] = 0; return; }
    for (int i = 0; i < 13; i++) while (n >= v[i]) { for (const char *p = r[i]; *p; p++) o[k++] = upper ? (char)(*p - 32) : *p; n -= v[i]; }
    o[k] = 0;
}
static void paint_marker(struct wpt *P, struct wbox *b, int x, int y, int alpha)
{
    const struct wstyle *s = b->st; if (s->list_style == LS_NONE || s->list_inside) return;
    int px = s->font_px, fb = first_baseline(b, 0); if (fb < 0) fb = b->pt + b->bt + asc_de(s);
    const struct wstyle *k = wc_parte(P->L->css, s, PT_MARCA); const char *mt = wc_parte_txt(P->L->css, s, PT_MARCA);   /* SOMA_990: ::marker */
    if (k && k->font_px != s->font_px) px = k->font_px;
    int base = y + fb; uint32_t mc = k ? k->color : s->color, col = mul_alpha(mc, alpha);
    if (mt) { int w = textw(k, mt, wu_strlen(mt)); wf_draw(x - w, base, mt, wu_strlen(mt), px, mc & 0xFFFFFF, fontfl(k), (int)(col >> 24)); return; }
    int right = x - px / 3 - 2; if (s->list_inside) right = x + b->bl + b->pl - 2;
    if (s->list_style == LS_DISC || s->list_style == LS_CIRCLE || s->list_style == LS_SQUARE) {
        int d = wmax(5, px * 3 / 8), cx_ = right - d - px / 8, cy_ = base - px * 3 / 10 - d / 2 - 1;
        if (s->list_style == LS_SQUARE) fillr(P, cx_, cy_, d, d, col);
        else if (s->list_style == LS_DISC) rrect(P, cx_, cy_, d, d, d / 2, col);
        else { rrect(P, cx_, cy_, d, d, d / 2, col); rrect(P, cx_ + 1, cy_ + 1, d - 2, d - 2, wmax(0, d / 2 - 1), 0xFF000000u | P->bg); }
        return;
    }
    char t[40]; int n = b->list_n;
    if (s->list_style == LS_CIERRA || s->list_style == LS_ABRE) {        /* SOMA_975: el triangulo se dibuja: no todas las letras lo tienen */
        int a = s->list_style == LS_ABRE, t2 = wmax(4, px * 9 / 16), m = t2 / 2 + 1, cy = base - px * 5 / 14; right -= px / 8;
        for (int k = 0; k < m; k++) { int l = t2 - 2 * k; if (l < 1) l = 1; if (a) fillr(P, right - t2 + k, cy - m / 2 + k, l, 1, col); else fillr(P, right - m + k, cy - t2 / 2 + k, 1, l, col); }
        return;
    }
    (void)marca_num(s, n, t);
    int len = wu_strlen(t); t[len++] = '.'; t[len] = 0;
    const struct wstyle *ms = k ? k : s; int w = textw(ms, t, len); wf_draw(right - w, base, t, len, px, mc & 0xFFFFFF, fontfl(ms), (int)(col >> 24));
}

#include "web_svgdom.inc"   /* SOMA_979_SVG */
static uint32_t parse_hex_attr(const char *v)
{
    if (!v) return 0xFF000000u;
    int ok; uint32_t c = wc_parse_color(v, &ok); return ok ? (c | 0xFF000000u) : 0xFF000000u;
}
static void line_h(struct wpt *P, int x0, int x1, int y, uint32_t c) { fillr(P, x0, y, x1 - x0, 1, c); }

#include "web_campo.inc"   /* SOMA_972_CONTROLES */
__attribute__((weak)) const char *wl_medio_sub(const struct wnode *n, int *arriba) { (void)n; (void)arriba; return 0; }
/* SOMA_1039: los subtitulos, sobre la imagen: blanco en una caja oscura por linea, partido a lo ancho */
static void pinta_sub(struct wpt *P, const char *s, int x, int y, int w, int h, int arriba, int mandos)
{
    int px = wclamp(h * 5 / 100, 13, 44), lh = px * 13 / 10, tope = w * 9 / 10 - px; struct { uint32_t a, n; int w; } l[8]; int k = 0; uint32_t i = 0, n = wu_strlen(s);
    if (tope < px * 4) return;
    wf_ls = 0;
    while (i < n && k < 8) {
        uint32_t a = i, corte = 0, j = i; while (j < n && s[j] != '\n') { uint32_t q = j; while (q < n && s[q] != ' ' && s[q] != '\n') q++; if (corte && ceil64(wf_width64(s + a, q - a, px, 0)) > tope) break; corte = q; j = q; if (q < n && s[q] == ' ') j = q + 1; }
        l[k].a = a; l[k].n = corte - a; l[k].w = corte > a ? ceil64(wf_width64(s + a, corte - a, px, 0)) : 0; if (l[k].n) k++;
        i = corte ? corte : a; if (i < n && (s[i] == ' ' || s[i] == '\n')) i++; else if (i == a) i++;
    }
    int y0 = arriba ? y + h / 20 : y + h - h / 20 - (mandos ? 44 : 0) - k * lh;
    for (int q = 0; q < k; q++) { int bx = x + (w - l[q].w) / 2, by = y0 + q * lh; fillr(P, bx - px / 3, by, l[q].w + px * 2 / 3, lh, 0xC0080808u); wf_draw(bx, by + lh * 3 / 4, s + l[q].a, l[q].n, px, 0xFFFFFF, 0, 255); }
}
__attribute__((weak)) int wl_medio_hueco(const struct wnode *n) { (void)n; return 0; }   /* SOMA_1032_VIDEO (web_medios.inc) */
__attribute__((weak)) int wl_marco_pinta(const struct wnode *n, int x, int y, int w, int h) { (void)n; (void)x; (void)y; (void)w; (void)h; return 0; }   /* web_marcos.inc */
/* object-fit: de la caja (*w, *h) a lo que ocupa una foto de iw x ih */
static void img_encaja(const struct wstyle *s, int iw, int ih, int *w, int *h)
{
    int64_t sx = (int64_t)*w * 1048576 / iw, sy = (int64_t)*h * 1048576 / ih, sc = 1048576;
    switch (s->obj_fit) { case 1: sc = sx < sy ? sx : sy; break; case 2: sc = sx > sy ? sx : sy; break; case 4: sc = (sx < sy ? sx : sy); if (sc > 1048576) sc = 1048576; break; default: sc = 1048576; break; }
    *w = (int)((iw * sc + 524288) >> 20); *h = (int)((ih * sc + 524288) >> 20); if (*w < 1) *w = 1; if (*h < 1) *h = 1;
}
/* SOMA_1342: a que tamano se pinta de verdad la imagen de n (sin borde ni relleno, y con object-fit). 0 = no se sabe */
int wl_img_pinta(const struct wnode *n, int iw, int ih, int *w, int *h)
{
    const struct wbox *b = n->box; if (!b || !n->st) return 0;
    *w = b->w - b->bl - b->br - b->pl - b->pr; *h = b->h - b->bt - b->bb - b->pt - b->pb; if (*w < 1 || *h < 1) return 0;
    if (n->st->obj_fit && iw > 0 && ih > 0) img_encaja(n->st, iw, ih, w, h);
    return 1;
}
static void paint_ctl0(struct wpt *P, struct wbox *b, int x, int y, int alpha)
{
    const struct wstyle *s = b->st; struct wnode *n = b->node; struct wlay *L = P->L;
    int cx_ = x + b->bl + b->pl, cy_ = y + b->bt + b->pt, cw = b->w - b->bl - b->br - b->pl - b->pr, ch = b->cont_h;
    int px = s->font_px, fl = fontfl(s); uint32_t col = mul_alpha(s->color, alpha);
    int asc, dsc; txt_metrics(s, &asc, &dsc); (void)dsc;
    int disabled = (n->flags & WNF_DISABLED) != 0 || wd_attr(n, "disabled") != 0;
    switch (b->ctl) {
    case CTL_IMG: { s_cerca = s->pixelado;
        if (n->tag == WT_SVG && s->en_svg && !wd_attr(n, "data-soma-svg")) { svg_pinta(P, n, cx_, cy_, cw, ch, alpha); break; }   /* SOMA_979 */
        struct wimginfo ii; const char *src = wl_img_src(n);
        if (src && img_info(L, src, &ii) && ii.state == 2) {
            if (s->obj_fit && !wl181_off() && ii.w > 0 && ii.h > 0 && cw > 0 && ch > 0) {   /* SOMA_181: object-fit / object-position */
                int dw = cw, dh = ch; img_encaja(s, ii.w, ii.h, &dw, &dh);
                int ox = cx_ + (int)((int64_t)(cw - dw) * s->obj_pos_x / 100), oy = cy_ + (int)((int64_t)(ch - dh) * s->obj_pos_y / 100);
                struct wpt Q = *P; clip_isect(&Q, cx_, cy_, cw, ch); draw_image(&Q, ox, oy, dw, dh, &ii, 0, alpha); clip_apply(P);
            } else draw_image(P, cx_, cy_, cw, ch, &ii, 0, alpha);
        }
        else {
            if (n->tag == WT_SVG) { /* sin pasarela no hay dibujo: se deja el hueco */ }
            else if (!src || !*src) { }
            else if (ii.state == 3) {
                fillr(P, cx_, cy_, cw, ch, mul_alpha(0xFFF2F2F2u, alpha));
                const char *alt = wd_attr(n, "alt");
                if (alt && *alt) { struct wpt Q = *P; clip_isect(&Q, cx_, cy_, cw, ch); wf_draw(cx_ + 2, cy_ + asc, alt, wu_strlen(alt), px, 0x666666, 0, alpha); clip_apply(P); }
                fillr(P, cx_, cy_, cw, 1, mul_alpha(0xFFBBBBBBu, alpha)); fillr(P, cx_, cy_ + ch - 1, cw, 1, mul_alpha(0xFFBBBBBBu, alpha));
                fillr(P, cx_, cy_, 1, ch, mul_alpha(0xFFBBBBBBu, alpha)); fillr(P, cx_ + cw - 1, cy_, 1, ch, mul_alpha(0xFFBBBBBBu, alpha));
            } else if (cw > 24 && ch > 24) fillr(P, cx_, cy_, cw, ch, mul_alpha(0x18808080u, alpha));
        }
        break; }
    case CTL_CANVAS: {                              /* SOMA_526_CANVAS: el mapa de pixeles del canvas, escalado a su caja */
        int iw = 0, ih = 0; const uint32_t *ipx = 0;
        if (wd_canvas.img && wd_canvas.img(n, &iw, &ih, &ipx)) {
            struct wimginfo ii; memset(&ii, 0, sizeof ii); ii.w = iw; ii.h = ih; ii.px = ipx; ii.state = 2; ii.has_alpha = 1; s_cerca = s->pixelado;
            /* SOMA_1301_LIENZO: cada cuadro del lienzo se apunta donde cae en la pagina (con un punto de margen, por el redondeo), y solo se repinta lo que ha cambiado */
            int tx = 0, ty = 0; const uint64_t *T = fb_firma && wd_canvas.teselas && cw > 0 && ch > 0 ? wd_canvas.teselas(n, &tx, &ty) : 0;
            if (T) {
                const uint64_t base = fb_firma_de(16, (int[3]){ iw, ih, alpha }, sizeof(int) * 3);
                for (int j = 0; j < ty; j++) {
                    const int a = wmax(0, (int)((int64_t)j * 64 * ch / ih) - 1 - ch / ih), d = wmin(ch, (int)((int64_t)wmin((j + 1) * 64, ih) * ch / ih) + 2 + ch / ih);      /* al agrandar, un punto llega hasta sus vecinos */
                    for (int i = 0; i < tx; i++) { const int e = wmax(0, (int)((int64_t)i * 64 * cw / iw) - 1 - cw / iw), f = wmin(cw, (int)((int64_t)wmin((i + 1) * 64, iw) * cw / iw) + 2 + cw / iw); fb_firma_op(cx_ + e, cy_ + a, f - e, d - a, base ^ T[j * tx + i]); }
                }
                break;
            }
            if (fb_firma && wd_canvas.suyo) { int q[5] = { iw, ih, cw, ch, alpha }; fb_firma_op(cx_, cy_, cw, ch, fb_firma_de((uint64_t)wd_canvas.suyo << 8 | 16, q, sizeof q)); break; }      /* SOMA_1300: para saber si ha cambiado basta su numero: se escalaba entero dos veces por cuadro */
            draw_image(P, cx_, cy_, cw, ch, &ii, 0, alpha);
        }
        break; }
    case CTL_TEXT: case CTL_PASSWORD: case CTL_TEXTAREA: {
        const char *t = wl_ctl_text(n); uint32_t tl = wu_strlen(t); int showph = 0;
        char *pw = 0;
        if (!tl) { const char *ph = wd_attr(n, "placeholder"); if (ph && *ph) { t = ph; tl = wu_strlen(ph); showph = 1; } }
        if (b->ctl == CTL_PASSWORD && !showph && tl) {
            uint32_t cnt = 0, i = 0, adv; while (i < tl) { wu_utf8_next(t + i, &adv); i += adv; cnt++; }
            pw = (char *)kmalloc(cnt * 3 + 1); if (pw) { for (uint32_t k = 0; k < cnt; k++) { pw[k * 3] = (char)0xE2; pw[k * 3 + 1] = (char)0x80; pw[k * 3 + 2] = (char)0xA2; } pw[cnt * 3] = 0; t = pw; tl = cnt * 3; }
        }
        struct wpt Q = *P; clip_isect(&Q, cx_, cy_, cw, wmax(ch, 1));
        uint32_t tc = col; int tal = alpha;
        if (showph) {   /* SOMA_188: ::placeholder (color con alfa, cursiva, negrita); por defecto el gris de Chrome */
            uint32_t pc = s->ph_color ? s->ph_color : 0xFF757575u; if (pc == 0x00000001u) pc = 0;
            tc = pc; tal = (int)((uint32_t)alpha * (pc >> 24) / 255u);
            if (s->ph_italic >= 0) fl = (fl & ~WF_ITALIC) | (s->ph_italic ? WF_ITALIC : 0);
            if (s->ph_bold >= 0) fl = (fl & ~WF_BOLD) | (s->ph_bold ? WF_BOLD : 0);
        }
        int is_focus = (L->focus == n);
        /* SOMA_819_CAMPOS: lo seleccionado dentro del campo, en bytes de t (en una contrasena, t son puntos de 3 bytes) */
        int fs_a = 0, fs_b = 0, fs_on = 0;
        if (is_focus && !showph && n->sel_anc > 0 && n->sel_anc - 1 != n->sel) {
            const char *v = wl_ctl_text(n); int vl = (int)wu_strlen(v), x0 = n->sel_anc - 1, x1 = n->sel;
            if (x0 > vl) x0 = vl;
            if (x1 < 0) x1 = 0;
            if (x1 > vl) x1 = vl;
            fs_a = x0 < x1 ? x0 : x1; fs_b = x0 < x1 ? x1 : x0; fs_on = fs_b > fs_a;
            if (fs_on && pw) {                                   /* de bytes del valor a puntos */
                int ca = 0, cb = 0; for (int i = 0; i < fs_b; ) { uint32_t adv; wu_utf8_next(v + i, &adv); i += adv ? (int)adv : 1; if (i <= fs_a) ca++; cb++; }
                fs_a = ca * 3; fs_b = cb * 3;
            }
        }
        if (b->ctl == CTL_TEXTAREA) {
            pinta_area(P, b, cx_, cy_, cw, ch, t, tl, fs_on ? fs_a : 0, fs_on ? fs_b : 0, showph, tc, fl, tal, col);
        } else {
            int cur = n->sel < 0 ? 0 : (n->sel > (int)tl ? (int)tl : n->sel); if (showph) cur = 0;
            int carx = textw(s, t, cur), sg = lenv(&s->text_indent, cw, 0), off = (showph ? 0 : n->scy) - sg; if (is_focus && !showph && (carx - off > cw || (carx < off && sg >= 0))) off = wmax(0, carx - cw + 3);      /* sg: SOMA_1119 */
            int ty = cy_ + (ch - (asc + dsc)) / 2 + asc;
            if (fs_on) {                                         /* SOMA_819_CAMPOS */
                int xa = textw(s, t, (uint32_t)fs_a), xb = textw(s, t, (uint32_t)fs_b);
                fillr(&Q, cx_ + xa - off, ty - asc, xb - xa, asc + dsc, SEL_FONDO_CAMPO);
            }
            wf_draw(cx_ - off, ty, t, tl, px, tc & 0xFFFFFF, fl, tal);
            if (is_focus && L->caret_on) fillr(&Q, cx_ + carx - off, cy_ + 1, 1, ch - 2, s->caret_hay ? mul_alpha(s->caret_c, alpha) : col);      /* SOMA_1112 */
        }
        if (pw) kfree(pw);
        clip_apply(P);
        break; }
    case CTL_CHECK: case CTL_RADIO: if (!s->sin_ap) pinta_casilla(P, b, cx_, cy_, cw, ch, b->ctl == CTL_RADIO, disabled, alpha); break;   /* SOMA_972 (web_campo.inc) */
    case CTL_LISTA: pinta_lista(P, b, cx_, cy_, cw, ch, alpha); break;
    case CTL_FECHA: pinta_fecha(P, b, cx_, cy_, cw, ch, wl_tipo_fecha(n), col, alpha); break;
    case CTL_BARRA: pinta_barra(P, b, x, y, alpha); break;
    case CTL_BTN_INPUT: {
        char tt[400]; const char *t = ctl_mayus(s, wl_ctl_text(n), tt, sizeof tt); int tl = wu_strlen(t), tw_ = textw(s, t, tl), sg = lenv(&s->text_indent, cw, 0), qx = (cw - tw_ - sg) / 2 + sg;
        /* SOMA_1119: text-indent (la lupa de bing.com esconde asi su "Buscar") y, como en Chrome, lo que no cabe en el boton se recorta */
        struct wpt Q = *P; clip_isect(&Q, x + b->bl, y + b->bt, b->w - b->bl - b->br, b->h - b->bt - b->bb);
        wf_draw(cx_ + qx, cy_ + (ch - (asc + dsc)) / 2 + asc, t, tl, px, col & 0xFFFFFF, fl, alpha); clip_apply(P); break; }
    case CTL_SELECT: {
        char tt[400]; const char *t = ctl_mayus(s, wl_ctl_text(n), tt, sizeof tt); int tl = wu_strlen(t);
        /* SOMA_1303: como en Chrome: 4 puntos por delante y 16 por detras, ademas del relleno, y ahi se coloca segun text-align; la flecha va a 5 del borde, este donde este el relleno */
        int de = s->sin_ap ? 0 : 4, w_ = wmax(0, cw - (s->sin_ap ? 0 : 20)), tw_ = s->text_align == TA_CENTER || s->text_align == TA_RIGHT ? textw(s, t, tl) : 0, so = wmax(0, w_ - tw_);
        int sx0 = de + (s->text_align == TA_CENTER ? so / 2 : s->text_align == TA_RIGHT ? so : 0);
        struct wpt Q = *P; clip_isect(&Q, cx_ + de, cy_, w_, ch);
        wf_draw(cx_ + sx0, cy_ + (ch - (asc + dsc)) / 2 + asc, t, tl, px, col & 0xFFFFFF, fl, alpha);
        clip_apply(P);
        if (!s->sin_ap) {                                                 /* un angulo de dos puntos de grueso, con los bordes suaves; la otra mitad es igual */
            static const uint8_t F[7][5] = { { 0, 112, 24, 0, 0 }, { 104, 255, 219, 24, 0 }, { 24, 220, 255, 219, 24 }, { 0, 28, 220, 255, 222 }, { 0, 0, 28, 221, 255 }, { 0, 0, 0, 28, 224 }, { 0, 0, 0, 0, 30 } };
            const int ax = x + b->w - b->br - 13, ay = cy_ + ch / 2 - 3; for (int j = 0; j < 7; j++) for (int i = 0; i < 5; i++) if (F[j][i]) { const uint32_t c = mul_alpha(col, F[j][i]); fillr(P, ax + i, ay + j, 1, 1, c); fillr(P, ax + 9 - i, ay + j, 1, 1, c); }
        }
        break; }
    case CTL_RANGE: pinta_rango(P, b, cx_, cy_, cw, ch, disabled, alpha); break;
    case CTL_COLOR: { const char *v = n->value ? n->value : wd_attr(n, "value"); rrect(P, cx_, cy_, cw, ch, 2, mul_alpha(parse_hex_attr(v), alpha)); break; }
    case CTL_FILE: {
        /* SOMA_823_SUBIR: en espanol, como Chrome en espanol, y con lo elegido. SOMA_990: el boton, con ::file-selector-button */
        const char *bt = wd_attr(n, "multiple") ? "Elegir archivos" : "Elegir archivo", *el = n->value && n->value[0] ? n->value : "Ning\303\272n archivo seleccionado";
        const struct wstyle *k = wc_parte(L->css, s, PT_ARCHIVO); if (!k) k = s;
        int tw_ = textw(k, bt, wu_strlen(bt)), pl = lenv(&k->padding[3], cw, 0) + k->border_w[3], bw = tw_ + pl + lenv(&k->padding[1], cw, 0) + k->border_w[1], ka, kd; txt_metrics(k, &ka, &kd); int bh = ka + kd + lenv(&k->padding[0], cw, 0) + lenv(&k->padding[2], cw, 0) + k->border_w[0] + k->border_w[2];
        int bx = cx_ + lenv(&k->margin[3], cw, 0), by = cy_ + wmax(0, ch - bh) / 2 + (k->margin[0].kind == LK_VAL && k->margin[0].px < 0 ? k->margin[0].px : 0), ta = by + k->border_w[0] + lenv(&k->padding[0], cw, 0) + ka;
        if (k != s) parte_pinta(P, k, bx, by, bw, bh, alpha);
        uint32_t kc = mul_alpha(k->color, alpha); wf_draw(bx + pl, ta, bt, wu_strlen(bt), k->font_px, kc & 0xFFFFFF, fontfl(k), (int)(kc >> 24));
        struct wpt Q = *P; clip_isect(&Q, cx_, cy_, cw, wmax(ch, 1));
        wf_draw(bx + bw + lenv(&k->margin[1], cw, 0), wmax(cy_ + (ch - (asc + dsc)) / 2 + asc, 0), el, wu_strlen(el), px, col & 0xFFFFFF, fl, (int)(col >> 24));
        clip_apply(P); break; }
    default:
        if (n->tag == WT_IFRAME) { (void)wl_marco_pinta(n, cx_, cy_, cw, ch); clip_apply(P); break; }   /* SOMA_991 */
        if (n->tag == WT_VIDEO && wl_medio_hueco(n)) { fillr(P, cx_, cy_, cw, ch, 0xFF000000u); struct wpt Q = *P; clip_isect(&Q, cx_, cy_, cw, ch); if (Q.cx1 > Q.cx0 && Q.cy1 > Q.cy0) fb_fill_rect((uint32_t)Q.cx0, (uint32_t)Q.cy0, (uint32_t)(Q.cx1 - Q.cx0), (uint32_t)(Q.cy1 - Q.cy0), 0x5A000001u); int ar; const char *sb = wl_medio_sub(n, &ar); if (sb) pinta_sub(P, sb, cx_, cy_, cw, ch, ar, wd_attr(n, "controls") != 0); clip_apply(P); break; }   /* SOMA_1032_VIDEO: W3_HUECO */
        if (n->tag == WT_VIDEO || n->tag == WT_AUDIO) {
            int mandos = n->tag == WT_AUDIO || wd_attr(n, "controls");      /* SOMA_992: sin controles es de adorno: no se ve nada (o su portada) hasta que hay imagen */
            if (mandos) fillr(P, cx_, cy_, cw, ch, mul_alpha(0xFF111111u, alpha));
            /* SOMA_349: <video poster>: la imagen de portada encajada (como object-fit: contain), como Chrome antes de reproducir.
             * Antes solo un rectangulo negro con el triangulo. */
            const char *poster = n->tag == WT_VIDEO && !(n->f2 & F2_V_YA) ? wd_attr(n, "poster") : 0; struct wimginfo pi;
            if (poster && *poster && cw > 0 && ch > 0 && img_info(P->L, poster, &pi) && pi.state == 2 && pi.w > 0 && pi.h > 0) {
                int64_t sx = (int64_t)cw * 1048576 / pi.w, sy = (int64_t)ch * 1048576 / pi.h, sc = sx < sy ? sx : sy;
                int dw = (int)((pi.w * sc + 524288) >> 20), dh = (int)((pi.h * sc + 524288) >> 20);
                s_cerca = 0; if (dw > 0 && dh > 0) draw_image(P, cx_ + (cw - dw) / 2, cy_ + (ch - dh) / 2, dw, dh, &pi, 0, alpha);
            }
            if (n->tag != WT_AUDIO && mandos && cw > 40 && ch > 30) {      /* SOMA_1032_VIDEO: el boton de reproducir: un circulo y su triangulo, de borde suave */
                int r = wmin(wmin(cw, ch) / 4, 30), cxm = cx_ + cw / 2, cym = cy_ + ch / 2, a = r * 9 / 10; rrect(P, cxm - r, cym - r, 2 * r, 2 * r, r, mul_alpha(0xB0000000u, alpha));
                for (int i = 0; i < a; i++) { int k = 2 * (i < a - 1 - i ? i : a - 1 - i) + 1, w8 = k * 222, e = w8 >> 8, f = w8 & 255; fillr(P, cxm - a / 3, cym - a / 2 + i, e, 1, mul_alpha(0xFFFFFFFFu, alpha)); fillr(P, cxm - a / 3 + e, cym - a / 2 + i, 1, 1, mul_alpha((uint32_t)f << 24 | 0xFFFFFFu, alpha)); }
            }
        }
        break;
    }
}

/* SOMA_989: las fotos y los lienzos se recortan a la curva de su borde (con object-fit salian cuadrados) */
static void paint_ctl(struct wpt *P, struct wbox *b, int x, int y, int alpha)
{
    struct wrec r; r.px = 0; if ((b->ctl == CTL_IMG || b->ctl == CTL_CANVAS || b->node->tag == WT_IFRAME) && b->st && b->node->tag != WT_SVG) (void)rec_mete2(&r, b, x, y, 0);
    wf_ls = b->st ? b->st->letter_sp : 0; paint_ctl0(P, b, x, y, alpha); wf_ls = 0; if (r.px) { clip_apply(P); rec_saca(&r); }
}

static int s_sel_x0, s_sel_x1; static uint32_t s_sel_c;             /* SOMA_990: lo seleccionado del trozo que se pinta y su color de letra (0: el suyo) */
static void sel_pinta(struct wpt *P, const struct wbox *b, const struct wfrag *f, int x, int by);   /* SOMA_818_SELECCION */
static void bus_pinta(struct wpt *P, const struct wbox *b, const struct wfrag *f, int x, int by);   /* SOMA_830_BUSCAR */
static void sombra_texto(struct wpt *P, const struct wstyle *s, const struct wfrag *f, int x, int by, int alpha);   /* web_efecto.inc */
static void paint_text_lines(struct wpt *P, struct wbox *b, int x, int y, int alpha)
{
    for (int i = 0; i < b->ndecos && !s_solo_texto; i++) {
        const struct wdeco *d = &b->decos[i]; const struct wstyle *s = d->st;
        int dx = x + d->x0, dy = y + d->y0, dw = d->x1 - d->x0, dh = d->y1 - d->y0;
        if (dy > P->cy1 || dy + dh < P->cy0) continue;
        struct wbox tb; memset(&tb, 0, sizeof tb); tb.st = s; tb.w = dw; tb.h = dh;      /* SOMA_965: como cualquier caja */
        tb.bt = s->border_style[0] ? s->border_w[0] : 0; tb.bb = s->border_style[2] ? s->border_w[2] : 0;
        tb.bl = d->first && s->border_style[3] ? s->border_w[3] : 0; tb.br = d->last && s->border_style[1] ? s->border_w[1] : 0;
        const int gb[4] = { tb.bt, tb.br, tb.bb, tb.bl };
        if (s->som) pinta_sombras(P, s, dx, dy, dw, dh, gb, 0, alpha);
        pinta_fondo(P, &tb, dx, dy, dw, dh, alpha);
        if (s->fon && s->fon->c[s->fon->n - 1].clip == 3) fondo_texto(P, &tb, dx, dy, dw, dh, alpha, b, x, y, 1);
        if (s->som) pinta_sombras(P, s, dx, dy, dw, dh, gb, 1, alpha);
        draw_border(P, dx, dy, dw, dh, &tb, alpha);
        if (s->ol_s) pinta_contorno(P, s, dx, dy, dw, dh, alpha);
    }
    /* SOMA_188: text-overflow: ellipsis (una linea) y -webkit-line-clamp (ultima linea visible) terminan en ... */
    const struct wstyle *bs = (b->st && !(b->flags & BF_ANON)) ? b->st : 0;
    for (struct wbox *q = b; !bs && q; q = q->parent) if (q->st && !(q->flags & BF_ANON)) bs = q->st;
    int ell = bs && bs->text_overflow && bs->overflow_x && !wl181_off(), limit = b->w - b->br - b->pr;
    int clamp_y = INT32_MIN, done_y = INT32_MIN;
    if (b->rec && bs) { int fy = b->bt + b->pt + b->desp + wmax(1, wc_line_px(bs)) * b->rec; for (int i = 0; i < b->nfrags && b->frags[i].y < fy; i++) clamp_y = b->frags[i].y; }      /* SOMA_1039 */
    const int alfa0 = alpha;
    for (int i = 0; i < b->nfrags; i++) {
        const struct wfrag *f = &b->frags[i]; const struct wstyle *s = f->st; int by = y + f->y; const uint32_t tc = tcol(s);
        if (f->y == done_y) continue;
        if (P->L->op_linea) { alpha = alfa0; for (const struct wnode *n = f->node; n && n != b->node; n = n->parent) if (n->type == WN_ELEM && n->st && n->st->opacity < 255) { if (n->st->display != D_INLINE) break; alpha = alpha * n->st->opacity / 255; } if (alpha <= 0) continue; }   /* SOMA_976: opacity en un elemento de linea */
        const int hol = f->asc / 2 + (s->tsom ? 100 : 0);                /* SOMA_1132: una cursiva y una sombra se salen de su palabra */
        if (by - f->asc - hol > P->cy1 || by + f->dsc + hol < P->cy0 || x + f->x - hol > P->cx1 || x + f->x + f->w + hol < P->cx0) continue;
        if (s->visibility || s->fs_zero) continue;   /* SOMA_188: font-size: 0 no se dibuja */
        if (f->node && !s_solo_texto && (f->node->flags & WNF_BUSCA)) bus_pinta(P, b, f, x + f->x, by);   /* SOMA_830_BUSCAR: antes que la seleccion */
        s_sel_c = 0;
        if (f->node && !s_solo_texto && (f->node->flags & WNF_SEL) && P->L->d && P->L->d->sel_on) sel_pinta(P, b, f, x + f->x, by);   /* SOMA_818_SELECCION */
        int last_on_line = i + 1 >= b->nfrags || b->frags[i + 1].y != f->y;
        if ((ell && f->x + f->w > limit) || (f->y == clamp_y && last_on_line)) {
            wf_ls = s->letter_sp; static const char E3[] = "\xE2\x80\xA6"; int fl2 = fontfl(s), ew = textw(s, E3, 3);
            int room = (ell ? limit : limit) - f->x - ew; uint32_t n2 = 0;
            if (f->y == clamp_y && !(ell && f->x + f->w > limit) && f->x + f->w + ew <= limit) n2 = f->len;
            else while (n2 < f->len) { uint32_t nx = n2 + 1; while (nx < f->len && ((unsigned char)f->txt[nx] & 0xC0) == 0x80) nx++; if (textw(s, f->txt, nx) > room) break; n2 = nx; }
            while (n2 > 0 && f->txt[n2 - 1] == ' ') n2--;
            int a8 = (int)(((tc >> 24) * (uint32_t)alpha) / 255);
            if (n2) wf_draw(x + f->x, by, f->txt, n2, s->font_px, tc & 0xFFFFFF, fl2, a8);
            int tw2 = n2 ? textw(s, f->txt, n2) : 0;
            wf_draw(x + f->x + tw2, by, E3, 3, s->font_px, tc & 0xFFFFFF, fl2, a8);
            if (s->text_decor) rayas(P, s, x + f->x, by, tw2 + ew, asc_de(s), tc, alpha);
            done_y = f->y; wf_ls = 0; continue;
        }
        wf_ls = s->letter_sp;                                        /* SOMA_992: se media, pero no se pintaba */
        if (s->tsom && !s_solo_texto) sombra_texto(P, s, f, x + f->x, by, alpha);   /* SOMA_981 */
        if (f->jsp) {                                            /* SOMA_248_DOC: justificado: palabra a palabra */
            int64_t pen = (int64_t)(x + f->x) * 64; uint32_t a = 0; int fl2 = fontfl(s), a8 = (int)(((tc >> 24) * (uint32_t)alpha) / 255);
            while (a < f->len) {
                uint32_t e = a; while (e < f->len && f->txt[e] != ' ') e++;
                if (e > a) wf_draw((int32_t)(pen >> 6), by, f->txt + a, e - a, s->font_px, tc & 0xFFFFFF, fl2, a8);
                uint32_t e2 = e < f->len ? e + 1 : e;
                pen += (int64_t)wf_width64(f->txt + a, e2 - a, s->font_px, fl2 | WF_RAW | WF_WEB) + (e < f->len ? f->jsp : 0);
                if (wf_ls) { int cn = 0; for (uint32_t q = a; q < e2; q++) cn += ((unsigned char)f->txt[q] & 0xC0) != 0x80; pen += ((int64_t)cn * wf_ls) >> 4; }
                a = e2;
            }
        } else
        wf_draw(x + f->x, by, f->txt, f->len, s->font_px, tc & 0xFFFFFF, fontfl(s), (int)(((tc >> 24) * (uint32_t)alpha) / 255));
        if (s_sel_c) { struct wpt Q = *P; clip_isect(&Q, s_sel_x0, by - f->asc, s_sel_x1 - s_sel_x0, f->asc + f->dsc); if (Q.cx0 < Q.cx1 && Q.cy0 < Q.cy1) wf_draw(x + f->x, by, f->txt, f->len, s->font_px, s_sel_c & 0xFFFFFF, fontfl(s), (int)(s_sel_c >> 24)); clip_apply(P); }
        wf_ls = 0;
        if (s->text_decor) rayas(P, s, x + f->x, by, f->w, asc_de(s), tc, alpha);
    }
}

/* SOMA_181: desplazamiento interno de cajas con overflow */
int wl_engancha(struct wlay *L, struct wnode *n, int eje, int v, int dir);
static int box_scroll_max(const struct wbox *b)
{
    const struct wstyle *s = b->st;
    if (s && b->kind == BK_REPL && b->node && !wl181_off()) { int m = b->ctl == CTL_TEXTAREA ? campo_alto(b) - b->cont_h : b->ctl == CTL_LISTA ? lista_alto(b) - b->cont_h : 0; return m > 0 ? m : 0; }   /* SOMA_972 */
    if (!s || (b->flags & BF_ANON) || b->kind == BK_REPL || s->overflow_y == 0 || b->node == 0 || wl181_off()) return 0;
    int m = b->sch - b->cont_h; return m > 0 ? m : 0;
}
static int box_scrollx(const struct wbox *b); static int box_scrollx_max(const struct wbox *b); static int sticky_dx(const struct wbox *b, int x, int xi, int xf); static void barras_pinta(struct wpt *P, const struct wbox *b, int x, int y);   /* SOMA_988 (web_desplaza.inc) */
static int box_scroll(const struct wbox *b)
{
    int m = box_scroll_max(b); if (m <= 0 || !b->node) return 0;
    int v = b->node->scy; return v < 0 ? 0 : v > m ? m : v;
}
/* SOMA_181: position: sticky (solo con top en px/%): el cuadro se queda pegado al borde superior del visor sin salir de su padre.
 * y_cur: y actual del cuadro en el sistema de coordenadas de y_view (borde superior del visor en ese mismo sistema). */
/* SOMA_525_CAPAS: lo que falta hasta pegarse (raw) y el sitio que deja el padre (room; 1<<29 si no hay padre) */
/* hasta donde llega lo de dentro: en una caja que se desplaza, todo su contenido */
static int fin_dentro(const struct wbox *p) { int m = box_scroll_max(p); return p->h - p->pb - p->bb + (m > 0 ? m : 0); }
static int sticky_lim(const struct wlay *L, const struct wbox *b, int y_cur, int y_view, int *raw, int *room)
{
    const struct wstyle *s = b->st;
    if (!s || s->position != P_STICKY || s->top.kind != LK_VAL || (b->flags & BF_ANON) || wl181_off()) return 0;
    *raw = y_view + lenv(&s->top, L->vh, 0) - y_cur; *room = 1 << 29;
    const struct wbox *par = b->parent;
    if (par) { int oy = y_cur - b->y - b->rdy; *room = oy + fin_dentro(par) - b->mb - (y_cur + b->h); }
    return 1;
}
/* y_view, y_fin: lo que se ve de lo que se desplaza (la ventana o una caja) */
/* SOMA_1335_FIJOS: donde empieza la ventana de colocar, en la pagina (y la pone al dia con el desplazamiento de ahora). Sin ampliar con los dedos es la que se ve */
static void vent_col(struct wlay *L, int *x, int *y)
{
    if (!L->fijo_on) { *x = L->scroll_x; *y = L->scroll_y; return; }
    int a = L->scroll_x + L->vis_w - L->vw, m = L->doc_w - L->vw;
    if (L->lvx < a) L->lvx = a;
    if (L->lvx > L->scroll_x) L->lvx = L->scroll_x;
    if (L->lvx > m) L->lvx = m;
    if (L->lvx < 0) L->lvx = 0;
    a = L->scroll_y + L->vis_h - L->vh; m = L->doc_h - L->vh;
    if (L->lvy < a) L->lvy = a;
    if (L->lvy > L->scroll_y) L->lvy = L->scroll_y;
    if (L->lvy > m) L->lvy = m;
    if (L->lvy < 0) L->lvy = 0;
    *x = L->lvx; *y = L->lvy;
}
void wl_vent_col(struct wlay *L, int *x, int *y) { vent_col(L, x, y); }
/* entre que alturas se pega lo pegajoso de la pagina: las de la ventana de colocar. t: el borde de arriba de la ventana que se ve, en las coordenadas de quien llama */
static void vent_pega(struct wlay *L, int t, int *vt, int *vb)
{
    if (!L->fijo_on) { *vt = t; *vb = t + (L->vista_h ? L->vista_h : L->vh); return; }
    int lx, ly; vent_col(L, &lx, &ly); *vt = t + ly - L->scroll_y; *vb = *vt + L->vh;
}
static int sticky_dy(const struct wlay *L, const struct wbox *b, int y_cur, int y_view, int y_fin)
{
    const struct wstyle *s = b->st; int dy = 0, arr = s && s->top.kind == LK_VAL, ab = s && s->bottom.kind == LK_VAL;
    if (!s || s->position != P_STICKY || (!arr && !ab) || (b->flags & BF_ANON) || wl181_off()) return 0;
    if (ab) { dy = y_fin - lenv(&s->bottom, L->vh, 0) - (y_cur + b->h); if (dy > 0) dy = 0; }
    if (arr) { int d = y_view + lenv(&s->top, L->vh, 0) - y_cur; if (d > 0) dy = d; }
    const struct wbox *par = b->parent;
    if (par && dy) {
        int oy = y_cur - b->y - b->rdy;                                  /* origen (borde superior) del padre */
        int room = oy + fin_dentro(par) - b->mb - (y_cur + b->h), sube = oy + par->bt + par->pt + b->mt - y_cur;
        if (dy > 0 && room < dy) dy = room > 0 ? room : 0;
        if (dy < 0 && sube > dy) dy = sube < 0 ? sube : 0;
    }
    return dy;
}
/* SOMA_1305_SCROLL: como sticky_dy, y ademas si esta pegado (1) o va con la pagina (0), y cuanto se puede mover la vista (lo..hi) sin que eso cambie. vt, vb: la ventana de verdad */
static int sticky_est(const struct wlay *L, const struct wbox *b, int y, int vt, int vb, int *dy, int *lo, int *hi)
{
    const struct wstyle *s = b->st; int raw, room, e = 0; *dy = 0; *lo = -(1 << 29); *hi = 1 << 29; if (!s || s->position != P_STICKY || (b->flags & BF_ANON) || wl181_off()) return 0;
    if (sticky_lim(L, b, y, vt, &raw, &room) && room > 0) {
        if (raw < 0) *hi = -raw; else if (raw > room) { *dy = room; *lo = room - raw; } else { *dy = raw; e = 1; *lo = -raw; *hi = room - raw; }
    }
    if (s->bottom.kind == LK_VAL) {                                       /* pegado abajo: al bajar, el hueco (q) crece */
        const struct wbox *par = b->parent; const int q = vb - lenv(&s->bottom, L->vh, 0) - (y + b->h), sube = par ? y - b->y - b->rdy + par->bt + par->pt + b->mt - y : -(1 << 28);
        if (sube < 0) {
            if (q >= 0) *lo = wmax(*lo, -q); else if (q >= sube) { if (!*dy) { *dy = q; e = 1; } *lo = wmax(*lo, sube - q); *hi = wmin(*hi, -q); } else { if (!*dy) *dy = sube; *hi = wmin(*hi, sube - q); }
        }
    }
    return e;
}

#define SOM_MAX(s) ((s)->som || (s)->ol_s ? 260 : 0)   /* SOMA_965: lo que una sombra o un contorno puede salirse */
struct wzona { int x0, y0, x1, y1; };
#include "web_orden.inc"   /* SOMA_978_ORDEN */
#include "web_capas.inc"   /* SOMA_963_TRANSFORMA */
#include "web_efecto.inc"   /* SOMA_981_EFECTOS */
#include "web_lienzo.inc"   /* SOMA_1011_LIENZO */
static void paint_box(struct wpt *P, struct wbox *b, int ox, int oy, int alpha, int depth)
{
    if (depth > 90 || web_stack_left() < 4000) return;
    const struct wstyle *s = b->st; struct wlay *L = P->L;
    int x = ox + b->x + b->rdx, y = oy + b->y + b->rdy;
    int anon = (b->flags & BF_ANON) != 0;
    if (s && !anon && s->display == D_NONE) return;
    if (b == s_sin_ais) s_sin_ais = 0;
    else if (s && !anon && b->node && (b->node->f3 & F3_MEZ) && b != L->root && b != s_sin_tf && b != s_sin_ef && !s_solo_texto && es_contexto(b)) { paint_ais(P, b, ox, oy, alpha, depth); return; }      /* SOMA_1107 */
    if (s && s->position == P_STICKY) {
        if (L->capa && !anon && P->st == P->vy) {                          /* SOMA_525_CAPAS: segun la vista real. Pegado: va en la capa de arriba; si no, en el fondo, mientras siga igual */
            int dy, lo, hi, e = sticky_est(L, b, y, P->vy + L->capa_dv, P->vy + L->capa_dv + L->capa_vh, &dy, &lo, &hi); L->fij_lo = wmax(L->fij_lo, lo); L->fij_hi = wmin(L->fij_hi, hi);
            if (e && L->capa == 1) return;
            y += dy;
        } else y += sticky_dy(L, b, y, P->st, P->sb);
        x += sticky_dx(b, x, P->sl, P->sr);
    }
    int a2 = (s && !anon && s->opacity < 255) ? alpha * s->opacity / 255 : alpha;
    if (a2 <= 0) return;
    if (b->h > 0 && b->abs_chain == 0 && !b->ln && (y > P->cy1 + 600 || y + b->h < P->cy0 - 600)) return;
    if (s && !anon && !wl181_off() && b != s_sin_tf) {                /* SOMA_963_TRANSFORMA */
        if (s->tf_cx) { clip_apply(P); paint_tf(P, b, ox, oy, x, y, a2, depth); clip_apply(P); return; }
        if (s->no_dorso && s->tf_hay) { struct wmat m; (void)wc_tf_matriz(s, b->w, b->h, 0, &m); if (m.dorso) return; }
        if (b != s_sin_ef && !s_solo_texto && b != L->root && hay_efecto(s)) { paint_efecto(P, b, ox, oy, x, y, alpha, a2, depth); return; }   /* SOMA_981 */
        if (s->opacity < 255 && (b->first || b->items || b->abs_chain || b->ln) && b != L->root && paint_grupo(P, b, ox, oy, x, y, a2, depth)) return;
    }
    if (s && !anon && b == s_sin_tf && b != s_sin_ef && !s_solo_texto && hay_efecto(s)) { paint_efecto(P, b, ox, oy, x, y, alpha, alpha, depth); return; }
    if (b == s_sin_ef) s_sin_ef = 0;
    if (b == s_sin_tf) { a2 = alpha; s_sin_tf = 0; }                    /* su opacidad y su transformacion las pone quien llamo */
    struct wpt save = *P; uint32_t save_bg = P->bg;
    int vis = !(s && !anon && s->visibility);
    /* SOMA_PARCHE_028_UI: overflow:hidden con border-radius -> el contenido (p. ej. la foto de una tarjeta) se recorta al arco */
    struct wrec rec; rec.px = 0;
    if (s && !anon && vis && b->kind != BK_TROW && !(s->sin_vacias && b->tab_sub == TS_CELL && !s->border_collapse && !b->first && !b->nitems && !b->abs_chain)) {      /* SOMA_1126: empty-cells: hide */
        int skipbg = (b->node && (b->node == L->canvas_nodes[0]));
        const int mas = SOM_MAX(s) + (s->bim ? 400 : 0) + (s->display == D_LIST_ITEM ? 400 : 0);      /* SOMA_1132: lo que se sale de la caja: border-image-outset, la vineta */
        int onscreen = !s_solo_texto && !(y - mas > P->cy1 || y + b->h + mas < P->cy0 || x - mas > P->cx1 || x + b->w + mas < P->cx0);
        if (onscreen) {
            int propio = b->kind == BK_REPL && (b->ctl == CTL_CHECK || b->ctl == CTL_RADIO || b->ctl == CTL_RANGE) && !s->sin_ap;   /* SOMA_975: con su aspecto propio, ni fondo ni borde de la pagina */
            int ta = b->kind == BK_TABLE ? titulos(b, 0) : 0, by = y + b->ley + ta, bh = b->h - b->ley - ta - (b->kind == BK_TABLE ? titulos(b, 1) : 0);      /* SOMA_1126: el borde y el fondo de una tabla no cogen sus titulos */                       /* SOMA_989: <fieldset>: el borde empieza a media altura del <legend> */
            if (!skipbg && !propio) {
                const int gb[4] = { b->bt, b->br, b->bb, b->bl };           /* SOMA_965_PINTURA */
                if (s->som) pinta_sombras(P, s, x, b->kind == BK_TABLE ? by : y, b->w, b->kind == BK_TABLE ? bh : b->h, gb, 0, a2);
                viv_pon(P, x, by, b->w, bh); pinta_fondo(P, b, x, by, b->w, bh, a2); if (s_nais && a2 >= 255 && s->bg_color >> 24 == 255) ais_tapa(P, x, by, b->w, bh);
                if (s->fon && s->fon->c[s->fon->n - 1].clip == 3) fondo_texto(P, b, x, y, b->w, b->h, a2, b, ox, oy, 0);
                if (s->som) pinta_sombras(P, s, x, b->kind == BK_TABLE ? by : y, b->w, b->kind == BK_TABLE ? bh : b->h, gb, 1, a2);
            }
            s_viv.ok = 0;                                                /* el marco con imagen y la vineta pueden salirse */
            if (s->bg_color && (s->bg_color >> 24) == 255) P->bg = s->bg_color & 0xFFFFFF;
            if (b->ley) {
                const struct wbox *le = leyenda(b); int lx = le ? x + le->x : x, lw = le ? le->w : 0, y1 = by + b->bt; const int Z[3][4] = { { x - 1, by - 1, lx - x + 1, y1 - by + 1 }, { lx + lw, by - 1, x + b->w + 1 - lx - lw, y1 - by + 1 }, { x - 1, y1, b->w + 2, bh + 2 } };
                for (int k = 0; k < 3; k++) { struct wpt Q = *P; clip_isect(&Q, Z[k][0], Z[k][1], Z[k][2], Z[k][3]); if (Q.cx0 < Q.cx1 && Q.cy0 < Q.cy1) draw_border(&Q, x, by, b->w, bh, b, a2); }
                clip_apply(P);
            } else if (!propio && !(b->kind == BK_TABLE && b->tj && b->tj->cabe) && !(b->tab_sub == TS_CELL && b->parent->parent->tj && b->parent->parent->tj->cabe)) draw_border(P, x, by, b->w, bh, b, a2);      /* SOMA_1126: las de una tabla de bordes juntos, al final */
            /* SOMA_347: un <li> elemento de un contenedor flex o grid no lleva vineta (Chrome y Safari: ul{display:flex} quita los puntos) */
            if (s->display == D_LIST_ITEM && !(b->parent && (b->parent->kind == BK_FLEX || b->parent->kind == BK_GRID) && !wl181_off())) paint_marker(P, b, x, y, a2);
            if (b->mc_n > 1 && s->crule_s && s->crule_w) {   /* SOMA_534_COLUMNAS: column-rule, en medio de cada separacion */
                uint32_t rc = mul_alpha(s->crule_c ? s->crule_c : s->color, a2); int rw = s->crule_w, ry = y + b->bt + b->pt;
                for (int k = 1; k < b->mc_n; k++) {
                    int rx = x + b->bl + b->pl + k * (b->mc_cw + b->mc_gap) - (b->mc_gap + rw) / 2;
                    if (s->crule_s == 1) fillr(P, rx, ry, rw, b->mc_h, rc);
                    else { int on = s->crule_s == 2 ? 3 * rw : rw, step = 2 * on; for (int yy = 0; yy < b->mc_h; yy += step) fillr(P, rx, ry + yy, rw, wmin(on, b->mc_h - yy), rc); }
                }
            }
        }
    } else if (b->kind == BK_TROW && s && !anon && vis && !s_solo_texto) {
        tabla_fondos(P, b, x, y, a2);                                   /* SOMA_1126 */
    }
    if (s && !anon && (s->overflow_x || s->overflow_y) && b != L->root) {
        clip_isect(P, x + b->bl, y + b->bt, b->w - b->bl - b->br, b->h - b->bt - b->bb);
        if (s->radius > 0 && vis && b->kind != BK_REPL && (b->first || b->items || b->abs_chain) && P->cx0 < P->cx1 && P->cy0 < P->cy1) (void)rec_mete(&rec, b, x, y);
    }
    if (b->ln) pinta_capas(P, b, 1, a2, depth);                          /* SOMA_978: las de z-index negativo, entre su fondo y su contenido */
    if (s && !anon && b != L->root && box_scroll_max(b)) { P->st = y + b->bt; P->sb = y + b->h - b->bb; }
    if (s && !anon && b != L->root && box_scrollx_max(b)) { P->sl = x + b->bl; P->sr = x + b->w - b->br; }
    int bsc = box_scroll(b); int y0 = y, x0 = x; y -= bsc; x -= box_scrollx(b);   /* SOMA_181: el contenido sube al desplazar */
    if (b->kind == BK_REPL) { if (vis && !s_solo_texto) { viv_pon(P, x, y, b->w, b->h); paint_ctl(P, b, x, y, a2); s_viv.ok = 0; } }
    else {
        for (struct wbox *c = b->first; c; c = c->next) if (!(c->flags & (BF_ABS | BF_FLOAT)) && !c->ci) paint_box(P, c, x, y, a2, depth + 1);
        if (b->kind == BK_TABLE && b->tj && vis && !s_solo_texto) tj_pinta(P, b, x, y, a2);
        for (struct wbox *c = b->first; c; c = c->next) if ((c->flags & BF_FLOAT) && !(c->flags & BF_ABS) && !c->ci && !(c->fsal & 2)) paint_box(P, c, x, y, a2, depth + 1);
        if (b->fsal & 1) { struct wsale *f; int n = flot_sal(b, &f); for (int i = 0; i < n; i++) paint_box(P, f[i].b, x + f[i].x, y + f[i].y, a2, depth + 1); if (f) kfree(f); }
        if (b->items) {
            for (int i = 0; i < b->nitems; i++) if (b->items[i].type == II_FLOAT && b->items[i].box && !b->items[i].box->ci && !(b->items[i].box->fsal & 2)) paint_box(P, b->items[i].box, x, y, a2, depth + 1);
            if (vis || b->nfrags) paint_text_lines(P, b, x, y, a2);
            for (int i = 0; i < b->nitems; i++) if (b->items[i].type == II_ATOM && b->items[i].box && !b->items[i].box->ci) paint_box(P, b->items[i].box, x, y, a2, depth + 1);
        }
    }
    if (L->cur_b == b && !s_solo_texto) cursor_pinta(P, b, x, y);       /* SOMA_969 */
    if (b->ln) pinta_capas(P, b, 0, a2, depth);
    y = y0; x = x0;
    if (s && !anon && vis && !s_solo_texto && b != L->root && b->kind != BK_REPL && (s->overflow_x == 2 || s->overflow_y == 2)) barras_pinta(P, b, x, y);
    *P = save; P->bg = save_bg; clip_apply(P);
    if (rec.px) rec_saca(&rec);
    if (s && !anon && vis && s->ol_s && !s_solo_texto && b->kind != BK_TROW) pinta_contorno(P, s, x, y, b->w, b->h, a2);
}

void wl_guarda_pasa(void) { s_gmn = 0; }
void wl_paint(struct wlay *L, int sx, int sy, int sw, int sh, int scroll_x, int scroll_y)
{
    if (!L || !L->root || sw <= 0 || sh <= 0) return;
    L->scroll_x = scroll_x; L->scroll_y = scroll_y;
    struct wpt P; memset(&P, 0, sizeof P); P.L = L; P.cx0 = sx; P.cy0 = sy; P.cx1 = sx + sw; P.cy1 = sy + sh; P.vx = sx; P.vy = sy; P.scx = scroll_x; P.scy = scroll_y; P.bg = 0xFFFFFF;
    int32_t ocx0, ocy0, ocx1, ocy1; fb_get_clip(&ocx0, &ocy0, &ocx1, &ocy1);
    int cx0 = wmax(P.cx0, ocx0), cy0 = wmax(P.cy0, ocy0), cx1 = wmin(P.cx1, ocx1), cy1 = wmin(P.cy1, ocy1);
    P.cx0 = cx0; P.cy0 = cy0; P.cx1 = cx1; P.cy1 = cy1; P.tx0 = cx0; P.ty0 = cy0; P.tx1 = cx1; P.ty1 = cy1; P.st = sy; L->vista_h = sh; P.sb = sy + (L->capa ? L->capa_vh : sh); if (L->fijo_on) vent_pega(L, sy, &P.st, &P.sb);   /* SOMA_1335_FIJOS */ if (P.cx1 <= P.cx0 || P.cy1 <= P.cy0) return;
    orden_haz(L); clip_apply(&P); s_viv.ok = 0;
    if (L->capa == 2) {                                                 /* SOMA_1305_SCROLL: solo los fijos, sobre lo que haya */
        P.bg = (L->canvas_bg ? L->canvas_bg : 0xFFFFFFu) & 0xFFFFFF; L->en_fija = 0; s_en_grupo = 0; L->painting = 1; pinta_capas(&P, L->root, 1, 255, 0); pinta_capas(&P, L->root, 0, 255, 0); L->painting = 0; fb_set_clip(ocx0, ocy0, ocx1 - ocx0, ocy1 - ocy0); return;
    }
    uint32_t cbg = L->canvas_bg ? L->canvas_bg : 0xFFFFFFFFu;
    if (!L->marco || L->canvas_bg) fillr(&P, sx, sy, sw, sh, 0xFF000000u | cbg);   /* SOMA_991: un marco sin fondo deja ver lo de detras */
    P.bg = cbg & 0xFFFFFF;
    L->painting = 1;                                                    /* SOMA_1126: tambien para el fondo de la pagina: su imagen no se pedia nunca */
    {   /* SOMA_965: degradado o imagen del fondo de la pagina (de <html> o, si no tiene, de <body>) */
        const struct wnode *q = L->canvas_nodes[0]; const struct wbox *hb = L->d && L->d->html && L->d->html->box ? L->d->html->box : L->root;
        if (q && q->st && (q->st->fon || q->st->bg_image) && !wl181_off()) {
            static struct wbox B; static struct wstyle S; memset(&B, 0, sizeof B); S = *q->st; S.radius = 0; S.bg_color = 0; B.st = &S; B.w = hb->w > 0 ? hb->w : sw; B.h = hb->h > 0 ? hb->h : sh;
            s_lienzo.hay = 1; s_lienzo.x0 = sx; s_lienzo.y0 = sy; s_lienzo.x1 = sx + sw; s_lienzo.y1 = sy + sh;
            if (S.fon) { for (int i = (int)S.fon->n - 1; i >= 0; i--) if (S.fon->c[i].tipo > WF_URL) fondo_capa(&P, &B, &S.fon->c[i], sx - scroll_x, sy - scroll_y, B.w, B.h, 255); else if (S.fon->c[i].tipo == WF_URL) fondo_capa(&P, &B, &S.fon->c[i], sx - scroll_x, sy - scroll_y, B.w, wmax(B.h, sh + scroll_y), 255); }
            else draw_bgimage(&P, &B, sx - scroll_x, sy - scroll_y, B.w, wmax(B.h, sh + scroll_y), 255);
            s_lienzo.hay = 0; clip_apply(&P);
        }
    }
    paint_box(&P, L->root, sx - scroll_x, sy - scroll_y, 255, 0); L->painting = 0;   /* SOMA_188 */
    fb_set_clip(ocx0, ocy0, ocx1 - ocx0, ocy1 - ocy0);
}

/* ============================== busqueda ============================== */
/* SOMA_188: un nodo con pointer-events:none (o texto dentro de uno) no es destino de clics */
static int ptr_ok(const struct wnode *n)
{
    const struct wnode *e = n && n->type == WN_TEXT ? n->parent : n;
    return !(e && e->type == WN_ELEM && e->st && (e->st->no_ptr || e->st->inerte || e->st->visibility));   /* SOMA_1098_ENCAJE: el texto de un menu escondido con visibility tapaba lo que hubiera debajo */
}
static struct wnode *hit_box(struct wlay *L, struct wbox *b, int px, int py, int ox, int oy, struct wbox **bo, int depth)
{
    if (depth > 90 || web_stack_left() < 4000) return 0;
    const struct wstyle *s = b->st; int anon = (b->flags & BF_ANON) != 0;
    if (s && !anon && s->display == D_NONE) return 0;
    int x = ox + b->x + b->rdx, y = oy + b->y + b->rdy;
    if (s && !anon && s->position == P_STICKY) { y += sticky_dy(L, b, y, L->hit_vt, L->hit_vb); x += sticky_dx(b, x, L->hit_vl, L->hit_vr); }
    if (s && !anon && s->tf_cx && !wl181_off()) {                      /* SOMA_963: el punto, visto desde dentro de la caja girada */
        struct wmat m, v; if (wc_tf_matriz(s, b->w, b->h, 1, &m)) { if (!wc_mat_inv(&m, &v) || (s->no_dorso && m.dorso)) return 0; int64_t qx = px - x, qy = py - y; px = x + (int)((v.a * qx + v.c * qy + v.e) >> 16); py = y + (int)((v.b * qx + v.d * qy + v.f) >> 16); }
    }
    if (s && !anon && s->rec && b != L->root && !cl_dentro(s->rec, b, px - x, py - y)) return 0;   /* SOMA_981: fuera del recorte */
    int clip = s && !anon && (s->overflow_x || s->overflow_y) && b != L->root;
    int inside = px >= x && px < x + b->w && py >= y && py < y + b->h;
    if (clip && !inside) return 0;
    if (s && !anon && b != L->root && box_scrollx_max(b)) { L->hit_vl = x + b->bl; L->hit_vr = x + b->w - b->br; }
    y -= box_scroll(b); x -= box_scrollx(b);   /* SOMA_181: los hijos de una caja desplazada */
    if (s && !anon && s->visibility && !b->first && !b->items && !b->ln) return 0;
    struct wnode *r; if (b->ln && (r = mira_capas(L, b, 0, px, py, bo, depth))) return r;   /* SOMA_978: al reves de como se pinta */
    if (s && !anon && b != L->root && box_scroll_max(b)) { L->hit_vt = y + box_scroll(b) + b->bt; L->hit_vb = L->hit_vt + b->h - b->bt - b->bb; }
    if (b->kind == BK_REPL) { if (inside && ptr_ok(b->node) && !(s && s->visibility)) { if (bo) *bo = b; if (b->node->tag == WT_SVG && s->en_svg) { int sw, sh; svg_caja(b, &sw, &sh); return svg_toca(L, b->node, sw, sh, px - x - b->bl - b->pl, py - y - b->bt - b->pt); } return b->node; } return 0; }
    if (b->items) {
        for (int i = b->nitems - 1; i >= 0; i--) { struct wii *it = &b->items[i]; if ((it->type == II_ATOM || it->type == II_FLOAT) && it->box && !it->box->ci && !(it->box->fsal & 2) && (r = hit_box(L, it->box, px, py, x, y, bo, depth + 1))) return r; }
        for (int i = b->nfrags - 1; i >= 0; i--) {
            const struct wfrag *f = &b->frags[i];
            if (px >= x + f->x && px < x + f->x + f->w && py >= y + f->y - f->asc && py < y + f->y + f->dsc && ptr_ok(f->node)) { if (bo) *bo = b; return f->node && f->node->type == WN_TEXT ? wc_padre(f->node) : f->node; }   /* SOMA_1022_RANURAS: el texto de una ranura es de la ranura */
        }
    }
    {   /* los del flujo, del ultimo al primero: primero los flotantes */
        struct wbox *loc[48], **kids = loc; int nk = 0; for (struct wbox *c = b->first; c; c = c->next) if (!(c->flags & BF_ABS) && !c->ci) nk++;
        if (nk > 48 && !(kids = (struct wbox **)kmalloc((size_t)nk * sizeof(void *)))) return 0;
        nk = 0; for (struct wbox *c = b->first; c; c = c->next) if (!(c->flags & BF_ABS) && !c->ci) kids[nk++] = c;
        r = 0; if (b->fsal & 1) { struct wsale *f; int n = flot_sal(b, &f); while (n-- > 0 && !r) r = hit_box(L, f[n].b, px, py, x + f[n].x, y + f[n].y, bo, depth + 1); if (f) kfree(f); }
        for (int i = nk - 1; i >= 0 && !r; i--) if (kids[i]->flags & BF_FLOAT && !(kids[i]->fsal & 2)) r = hit_box(L, kids[i], px, py, x, y, bo, depth + 1);
        for (int i = nk - 1; i >= 0 && !r; i--) if (!(kids[i]->flags & BF_FLOAT)) r = hit_box(L, kids[i], px, py, x, y, bo, depth + 1);
        if (kids != loc) kfree(kids);
        if (r) return r;
    }
    if (b->ln && (r = mira_capas(L, b, 1, px, py, bo, depth))) return r;
    if (inside && s && !anon && b->node && (b != L->root) && !s->no_ptr && !s->inerte && !s->visibility) { if (bo) *bo = b; return b->node; }   /* SOMA_967: tambien los flex, rejillas y tablas sin fondo */
    if (inside && b == L->root) { if (bo) *bo = b; return b->node; }
    return 0;
}
/* SOMA_988: d hacia abajo, o a la derecha con eje = 1. Las cajas con scroll-snap se paran en el siguiente punto */
int wl_inner_scroll2(struct wlay *L, int px, int py, int d, int eje)
{
    if (!L || !L->root || wl181_off() || !d) return 0;
    struct wbox *bx = 0; struct wnode *n = wl_hit(L, px, py, 0, &bx); (void)n;
    struct wbox *b = bx; if (!b && n && (n->flags & WNF_INDOC)) { struct wnode *e = n; while (e && !e->box) e = e->parent; b = e ? e->box : 0; }   /* SOMA_188: solo nodos del documento */
    for (int guard = 0; b && guard < 200; guard++) {
        int m = eje ? box_scrollx_max(b) : box_scroll_max(b);
        if (m > 0 && ((eje ? b->st->overflow_x : b->st->overflow_y) == 2 || b->kind == BK_REPL) && b->node) {
            int cur = eje ? box_scrollx(b) : box_scroll(b), nv = cur + d; if (nv < 0) nv = 0; if (nv > m) nv = m;
            if (b->st->snap_t & 4) { int q = wl_engancha(L, b->node, eje, cur + (d > 0 ? 1 : -1), d > 0 ? 1 : -1); if (q != cur) nv = q; }
            if (nv != cur) { if (eje) b->node->scx = nv; else b->node->scy = nv; L->inner_gen++; wd_rodo(L->d, b->node); return 1; }
        }
        b = (b->flags & BF_ABS) && b->abs_cb ? b->abs_cb : b->parent;
    }
    return 0;
}
int wl_rueda_de(struct wlay *L, const struct wnode *n, int eje, int *pos)      /* SOMA_1090_NAVEGA: cuanto se puede desplazar por dentro (0 = nada) y por donde va */
{
    const struct wbox *b = n ? n->box : 0; (void)L; if (!b || !b->st || b->kind == BK_REPL || (eje ? b->st->overflow_x : b->st->overflow_y) != 2) return 0;   /* SOMA_1091_MENUS: eje 1, a lo ancho */
    int m = eje ? box_scrollx_max(b) : box_scroll_max(b); *pos = m > 0 ? (eje ? box_scrollx(b) : box_scroll(b)) : 0; return m > 0 ? m : 0;
}
int wl_inner_scroll(struct wlay *L, int px, int py, int dy) { return wl_inner_scroll2(L, px, py, dy, 0); }
uint32_t wl_inner_gen(const struct wlay *L) { return L ? L->inner_gen + wd_canvas.serial + (L->d ? L->d->sel_gen : 0) : 0; }   /* SOMA_818_SELECCION: y la seleccion */   /* SOMA_526_CANVAS: un dibujo en un canvas pide repintar */
/* SOMA_203: lo que el navegador aislado necesita saber de la pagina para desplazarla sin repintar: bit 0 = hay elementos fijos o
 * pegajosos (un fotograma corrido los moveria de sitio); bit 1 = hay cajas con desplazamiento propio (la rueda puede ser suya). */
/* SOMA_1317_DOM: se pregunta en cada fotograma y recorria la pagina entera (rtve.es: la cuarta parte del tiempo). La respuesta solo puede cambiar si se coloca algo, se rehace algun estilo
 * o se escribe en un campo */
int wl_scan_flags(struct wlay *L)
{
    extern uint32_t g_inc_n; static struct { const struct wlay *L; uint32_t maq, est, val; int f; } M;
    int f = 0;
    if (!L || !L->d || !L->d->root) return 0;
    if (M.L == L && M.maq == s_maq_n && M.est == g_inc_n && M.val == wd_valor_n) return M.f;
    for (struct wnode *n = L->d->root; n && f != 3;) {
        if (n->st && (n->st->position == P_FIXED || n->st->position == P_STICKY || n->st->bdf || n->st->mezcla || (n->st->fo[FO_ATT] && wu_find(n->st->fo[FO_ATT], "fixed")))) f |= 1;      /* SOMA_1033: y los fondos fijos, que no se pueden correr con la pagina */
        if ((n->flags & WNF_INDOC) && n->box && n->st && ((n->st->overflow_y == 2 || n->tag == WT_TEXTAREA || n->tag == WT_SELECT) ? box_scroll_max(n->box) > 0 || (n->st->overflow_x == 2 && box_scrollx_max(n->box) > 0) : 0)) f |= 2;
        if (n->first) { n = n->first; continue; }
        while (n && !n->next) n = n->parent;
        if (n) n = n->next;
    }
    M.L = L; M.maq = s_maq_n; M.est = g_inc_n; M.val = wd_valor_n; M.f = f; return f;
}
int wl_node_scroll_max(struct wlay *L, struct wnode *n) { (void)L; return n && (n->flags & WNF_INDOC) && n->box ? box_scroll_max(n->box) : 0; }

struct wnode *wl_hit(struct wlay *L, int px, int py, struct wnode **link, struct wbox **boxout)
{
    if (link) *link = 0;
    if (boxout) *boxout = 0;
    if (!L || !L->root) return 0;
    orden_haz(L); vent_pega(L, L->scroll_y, &L->hit_vt, &L->hit_vb);
    struct wnode *n = hit_box(L, L->root, px, py, 0, 0, boxout, 0);
    while (n && (n->flags & WNF_PSEUDO)) n = n->parent;   /* SOMA_188: clic en ::before/::after = clic en el elemento */
    if (n && link) { for (struct wnode *p = n; p; p = wc_padre(p)) if (p->type == WN_ELEM && p->tag == WT_A && wd_attr(p, "href")) { *link = p; break; } }
    return n;
}
static int node_within(const struct wnode *a, const struct wnode *n, const struct wnode *stop)
{
    for (; a && a != stop; a = a->parent) if (a == n) return 1;
    return a == n;
}
void wl_mueve(struct wlay *L, struct wnode *n, const struct wstyle *a, const struct wstyle *b)
{
    struct wbox *q = n->box; (void)L; if (!q || (q->flags & BF_ANON) || q->st != b || wl181_off() || q->kind == BK_TROW) return;
    q->rdx += lenv(&b->tr_x, q->w, 0) - lenv(&a->tr_x, q->w, 0); q->rdy += lenv(&b->tr_y, q->h, 0) - lenv(&a->tr_y, q->h, 0);
}
/* SOMA_1034_REPINTA: las cajas miran el estilo del elemento, que ya es el nuevo; lo que hay que poner al dia es lo que se sumo al colocarlo (translate) y la copia que
 * lleva el texto suelto dentro de un flex o una rejilla */
void wl_retoca(struct wnode *n, const struct wstyle *a, const struct wstyle *b)
{
    struct wbox *q = n->box; if (!q || (q->flags & BF_ANON) || q->st != b || q->node != n) return;
    wl_mueve(0, n, a, b); q->zi = WL_Z_PAGINA(b->z_index);
    for (struct wbox *c = q->first; c; c = c->next) if ((c->flags & BF_ANON) && c->st && c->st != b) { struct wstyle *s = (struct wstyle *)(uintptr_t)c->st; s->color = b->color; s->tfill = b->tfill; s->tfill_hay = b->tfill_hay; s->visibility = b->visibility; s->text_decor = b->text_decor; s->tsom = b->tsom; s->no_ptr = b->no_ptr; s->no_sel = b->no_sel; s->opacity = b->opacity; }
}
int wl_node_rect(struct wlay *L, struct wnode *n, int *x, int *y, int *w, int *h)
{
    if (!L || !L->root || !n) return 0;
    if (!(n->flags & WNF_INDOC) && !(n->flags & WNF_PSEUDO)) return 0;   /* SOMA_188: nodo fuera del documento: su caja puede ser de una maquetacion liberada */
    struct wnode *e = n; while (e && !e->box) e = e->parent;
    if (!e) return 0;
    if (e != n && e->tag == WT_SVG && n->type == WN_ELEM && n->st && n->st->en_svg) {      /* SOMA_979: una figura de un dibujo */
        int ex, ey, ew, eh, qx, qy, qw, qh; if (!wl_node_rect(L, e, &ex, &ey, &ew, &eh)) return 0;
        if (svg_rect(L, n, e, &qx, &qy, &qw, &qh) < 0) { qx = qy = qw = qh = 0; }
        if (x) *x = ex + qx;
        if (y) *y = ey + qy;
        if (w) *w = qw;
        if (h) *h = qh;
        return 1;
    }
    struct wbox *b = e->box; int ax = 0, ay = 0;
    for (struct wbox *p = b; p; ) {
        ax += p->x + p->rdx; ay += p->y + p->rdy;
        if (p->flags & BF_FIXED) break;
        if (p->flags & BF_ABS) p = p->abs_cb ? p->abs_cb : L->root; else p = p->parent;
        if (p == L->root) { ax += p->x; ay += p->y; break; }
    }
    int rx = ax, ry = ay, rw = b->w, rh = b->h;
    if (e != n && !wl181_off()) {
        /* SOMA_188: elemento en linea (o texto) sin caja propia: union de sus fragmentos, adornos y cajas atomicas dentro
         * del bloque que lo contiene (antes se devolvia el bloque entero: getBoundingClientRect de un <span> = ancho de linea) */
        struct { struct wbox *b; int ox, oy; } st[256]; int sp = 0; int x0 = INT32_MAX, y0 = INT32_MAX, x1 = INT32_MIN, y1 = INT32_MIN;
        int suyas = 0, bx0 = INT32_MAX, by0 = INT32_MAX, bx1 = INT32_MIN, by1 = INT32_MIN; st[sp].b = b; st[sp].ox = ax - b->x - b->rdx; st[sp].oy = ay - b->y - b->rdy; sp++;
        while (sp > 0) {
            sp--; struct wbox *q = st[sp].b; int qx = st[sp].ox + q->x + q->rdx, qy = st[sp].oy + q->y + q->rdy;
            if (q != b && q->node && !(q->flags & BF_ANON) && q->node != e && node_within(q->node, n, e)) {
                if (q->parent && q->kind != BK_REPL && !(q->flags & (BF_FLOAT | BF_INLINE)) && q->st) { bx0 = wmin(bx0, qx); by0 = wmin(by0, qy); bx1 = wmax(bx1, qx + q->w); by1 = wmax(by1, qy + q->h); }      /* SOMA_1098_ENCAJE: un bloque dentro de un elemento en linea cuenta en la caja de este (<li style="display:inline"><a style="display:block">) */
                if (suyas) continue;
                x0 = wmin(x0, qx); y0 = wmin(y0, qy); x1 = wmax(x1, qx + q->w); y1 = wmax(y1, qy + q->h); continue;
            }
            for (int i = 0; i < q->ndecos; i++) { const struct wdeco *d = &q->decos[i]; if (d->node != n) continue;
                if (!suyas) { suyas = 1; x0 = y0 = INT32_MAX; x1 = y1 = INT32_MIN; }   /* SOMA_967: un elemento en linea mide sus propias cajas, no lo de dentro */
                x0 = wmin(x0, qx + d->x0); y0 = wmin(y0, qy + d->y0); x1 = wmax(x1, qx + d->x1); y1 = wmax(y1, qy + d->y1); }
            for (int i = 0; i < q->nfrags; i++) { const struct wfrag *f = &q->frags[i]; if (suyas || !f->node || !node_within(f->node, n, e)) continue;
                int fx = qx + f->x, fy = qy + f->y - asc_de(f->st); x0 = wmin(x0, fx); y0 = wmin(y0, fy); x1 = wmax(x1, fx + f->w); y1 = wmax(y1, qy + f->y + dsc_de(f->st)); }
            for (int i = 0; i < q->nitems && sp < 254; i++) if (q->items[i].type == II_ATOM && q->items[i].box) { st[sp].b = q->items[i].box; st[sp].ox = qx; st[sp].oy = qy; sp++; }
            for (struct wbox *c = q->first; c && sp < 254; c = c->next) if (!(c->flags & BF_ABS)) { st[sp].b = c; st[sp].ox = qx; st[sp].oy = qy; sp++; }
        }
        if (suyas && bx1 > bx0) { x0 = wmin(x0, bx0); y0 = wmin(y0, by0); x1 = wmax(x1, bx1); y1 = wmax(y1, by1); }
        if (x1 > x0) { rx = x0; ry = y0; rw = x1 - x0; rh = y1 - y0; }
        else if (suyas) { rx = x0; ry = y0; rw = 0; rh = y1 - y0; } else { rw = 0; rh = 0; }
    }
    if (x) *x = rx;
    if (y) *y = ry;
    if (w) *w = rw;
    if (h) *h = rh;
    return 1;
}

/* ============================== SOMA_818_SELECCION ==============================
 * Seleccionar texto con el raton, como en Chrome: arrastrar, doble clic (palabra), triple clic (parrafo), Ctrl+A (todo) y el
 * texto para Ctrl+C. Los extremos son (nodo de texto, posicion en el texto normalizado de su elemento en linea: el mismo que
 * apuntan los fragmentos). El orden es el del recorrido de la maquetacion (el de pintado y lectura), no el del DOM: asi lo
 * seleccionado es justo lo que se ve entre los dos extremos. */
struct sw_frag { struct wbox *b; const struct wfrag *f; const struct wii *it; int x, y; uint32_t fo; };
typedef int (*sw_fn)(void *ud, const struct sw_frag *q);   /* 1 = parar */
static int s_sw_br;   /* SOMA_969: tambien los <br> (it = 0) */
/* SOMA_1098_ENCAJE: para quien lee la pagina en texto (el modelo): lo absoluto, donde esta escrito y no al final (los rotulos de las filas de aemet.es salian todos juntos debajo de
 * la tabla), y los dibujos pequenos con su alt ("Despejado") */
static int s_sw_dom; static sw_fn s_sw_alt; static void caja_pos(struct wlay *L, struct wbox *b, int sy, int *x, int *y, int *fijo, int prof);
static int sw_box(struct wlay *L, struct wbox *b, int ox, int oy, int depth, sw_fn fn, void *ud);
static int sw_abs(struct wlay *L, struct wbox *a, int depth, sw_fn fn, void *ud)
{
    int x, y, fijo = 0; caja_pos(L, a, L->scroll_y, &x, &y, &fijo, 0); if (fijo) { x += L->scroll_x; y += L->scroll_y; }
    return sw_box(L, a, x - a->x - a->rdx, y - a->y - a->rdy, depth + 1, fn, ud);
}
static int sw_dibujo(struct wbox *b, int x, int y, void *ud)
{
    static struct wfrag f; const char *v = b->node && b->ctl == CTL_IMG ? wd_attr(b->node, "alt") : 0; if (!v || !*v || ((b->w || b->h) && (b->w < 8 || b->h < 8)) || b->w > 130 || b->h > 130 || !b->st || b->st->visibility) return 0;
    uint32_t n = wu_strlen(v); if (n < 3 || n > 60) return 0;
    int g = 0; for (const struct wnode *p = b->node->parent; p && g < 4; p = p->parent, g++) if (p->type == WN_ELEM && (p->tag == WT_A || p->tag == WT_BUTTON)) return 0;      /* esos ya salen con su nombre */
    memset(&f, 0, sizeof f); f.node = b->node; f.st = b->st; f.txt = v; f.len = n; f.w = b->w; f.asc = b->h; struct sw_frag q = { b, &f, 0, x, y + b->h, 0 };
    return s_sw_alt(ud, &q);
}
static int sw_text_ok(const struct wfrag *f)
{
    if (!f->node || f->node->type != WN_TEXT || !f->len || !f->st || f->st->visibility || f->st->fs_zero) return 0;
    if (f->node->parent && (f->node->parent->flags & WNF_PSEUDO)) return 0;   /* ::before / ::after no se seleccionan (Chrome igual) */
    return 1;
}
static int sw_box(struct wlay *L, struct wbox *b, int ox, int oy, int depth, sw_fn fn, void *ud);
static int sw_items(struct wlay *L, struct wbox *b, int x, int y, int depth, sw_fn fn, void *ud)
{
    int k = 0;
    for (int i = 0; i < b->nfrags; i++) {
        const struct wfrag *f = &b->frags[i]; const struct wii *it = 0;
        if (!f->len) { if (s_sw_br && f->node && f->node->type == WN_ELEM) { struct sw_frag q = { b, f, 0, x + f->x, y + f->y, 0 }; if (fn(ud, &q)) return 1; } continue; }
        for (int k2 = k; k2 < b->nitems; k2++) {                  /* el elemento en linea del fragmento (van en orden) */
            const struct wii *c = &b->items[k2];
            if (c->type == II_TEXT && c->node == f->node && f->txt >= c->txt && f->txt + f->len <= c->txt + c->len) {
                for (; k < k2; k++) { const struct wii *a = &b->items[k]; if ((a->type == II_ATOM || a->type == II_FLOAT) && a->box && sw_box(L, a->box, x, y, depth + 1, fn, ud)) return 1; if (s_sw_dom && a->type == II_ABS && a->box && sw_abs(L, a->box, depth, fn, ud)) return 1; }
                it = c; break;
            }
        }
        if (!it || !sw_text_ok(f)) continue;
        struct sw_frag q = { b, f, it, x + f->x, y + f->y, (uint32_t)(f->txt - it->txt) + it->base };
        if (fn(ud, &q)) return 1;
    }
    for (; k < b->nitems; k++) { const struct wii *a = &b->items[k]; if ((a->type == II_ATOM || a->type == II_FLOAT) && a->box && sw_box(L, a->box, x, y, depth + 1, fn, ud)) return 1; if (s_sw_dom && a->type == II_ABS && a->box && sw_abs(L, a->box, depth, fn, ud)) return 1; }
    return 0;
}
static int sw_box(struct wlay *L, struct wbox *b, int ox, int oy, int depth, sw_fn fn, void *ud)
{
    if (depth > 90 || web_stack_left() < 4000) return 0;
    const struct wstyle *s = b->st; int anon = (b->flags & BF_ANON) != 0;
    if (s && !anon && s->display == D_NONE) return 0;
    int x = ox + b->x + b->rdx, y = oy + b->y + b->rdy;
    if (s && !anon && s->position == P_STICKY) { int vt, vb; vent_pega(L, L->scroll_y, &vt, &vb); y += sticky_dy(L, b, y, vt, vb); }
    y -= box_scroll(b); x -= box_scrollx(b);
    if (s_sw_dom && b->kind == BK_REPL && b->ctl == CTL_IMG) return sw_dibujo(b, x, y, ud);
    if (b->kind == BK_REPL || b->ctl) return 0;                 /* imagenes y controles de formulario: lo suyo lo llevan ellos */
    if (b->items && sw_items(L, b, x, y, depth, fn, ud)) return 1;
    for (struct wbox *c = b->first; c; c = c->next) if (c->flags & BF_ABS ? s_sw_dom && sw_abs(L, c, depth, fn, ud) : sw_box(L, c, x, y, depth + 1, fn, ud)) return 1;
    if (s_sw_dom) return 0;
    {   /* absolutos de este bloque (la cadena esta al reves) */
        struct wbox *loc[32], **arr = loc; int n = 0, r = 0; for (struct wbox *a = b->abs_chain; a; a = a->abs_next) n++;
        if (n > 32 && !(arr = (struct wbox **)kmalloc((size_t)n * sizeof(void *)))) return 0;
        n = 0; for (struct wbox *a = b->abs_chain; a; a = a->abs_next) arr[n++] = a;
        int lx, ly; vent_col(L, &lx, &ly);                                /* SOMA_1335_FIJOS */
        for (int i = n - 1; i >= 0 && !r; i--) { int fx = (arr[i]->flags & BF_FIXED) != 0; r = sw_box(L, arr[i], fx ? lx : x, fx ? ly : y, depth + 1, fn, ud); }
        if (arr != loc) kfree(arr);
        if (r) return 1;
    }
    return 0;
}
static void sw_walk(struct wlay *L, sw_fn fn, void *ud) { if (L && L->root) (void)sw_box(L, L->root, 0, 0, 0, fn, ud); }
static int sw_hay(void *ud, const struct sw_frag *q) { (void)ud; return q->f != 0; }
int wl_hay_texto(struct wlay *L) { return L && L->root && sw_box(L, L->root, 0, 0, 0, sw_hay, 0); }   /* SOMA_1001 */

/* posicion (en bytes del fragmento) mas cercana a la x dada, por caracteres UTF-8 */
static uint32_t sw_char_at(const struct wfrag *f, int rel)
{
    if (rel <= 0) return 0;
    uint32_t a = 0; int prev = 0;
    while (a < f->len) {
        uint32_t nx = a + 1; while (nx < f->len && ((unsigned char)f->txt[nx] & 0xC0) == 0x80) nx++;
        int w = textw(f->st, f->txt, nx);
        if (rel < (prev + w) / 2 + (w - prev) % 2) return a;     /* antes de la mitad del caracter */
        prev = w; a = nx;
    }
    return f->len;
}
struct sw_hit { int px, py; int best, exact; struct wnode *n; uint32_t off; const struct wii *it; struct wbox *b; const struct wfrag *f; };
static int sw_hit_fn(void *ud, const struct sw_frag *q)
{
    struct sw_hit *h = (struct sw_hit *)ud; const struct wfrag *f = q->f;
    int top = q->y - f->asc, bot = q->y + f->dsc, x0 = q->x, x1 = q->x + f->w;
    int dy = h->py < top ? top - h->py : h->py >= bot ? h->py - bot + 1 : 0;
    int dx = h->px < x0 ? x0 - h->px : h->px >= x1 ? h->px - x1 + 1 : 0;
    int d = dy * 64 + (dx > 4000 ? 4000 : dx);                  /* primero la linea, luego lo cerca que esta en ella */
    if (d < h->best) {
        h->best = d; h->exact = dx == 0 && dy == 0; h->n = f->node; h->it = q->it; h->b = q->b; h->f = f;
        h->off = q->fo + sw_char_at(f, h->px - q->x);
    }
    return 0;
}
static int sw_point(struct wlay *L, int px, int py, struct sw_hit *h)
{
    memset(h, 0, sizeof *h); h->px = px; h->py = py; h->best = 0x7FFFFFFF;
    sw_walk(L, sw_hit_fn, h);
    return h->n != 0;
}
/* orden del recorrido: -1, 0, 1 */
struct sw_ord { struct wnode *a, *b; int fa, fb, i; };
static int sw_ord_fn(void *ud, const struct sw_frag *q)
{
    struct sw_ord *o = (struct sw_ord *)ud; o->i++;
    if (!o->fa && q->f->node == o->a) o->fa = o->i;
    if (!o->fb && q->f->node == o->b) o->fb = o->i;
    return o->fa && o->fb;
}
static int sw_cmp(struct wlay *L, struct wnode *a, uint32_t ao, struct wnode *b, uint32_t bo)
{
    if (a == b) return ao < bo ? -1 : ao > bo;
    struct sw_ord o = { a, b, 0, 0, 0 }; sw_walk(L, sw_ord_fn, &o);
    if (!o.fa) return 1;
    if (!o.fb) return -1;
    return o.fa < o.fb ? -1 : 1;
}
/* marca WNF_SEL en los textos entre el principio y el final (y la quita en los demas) */
struct sw_mark { struct wnode *s, *e; int in, n; };
static int sw_mark_fn(void *ud, const struct sw_frag *q)
{
    struct sw_mark *m = (struct sw_mark *)ud; struct wnode *n = q->f->node;
    if (m->in == 2 && n != m->e) m->in = 0;                       /* pasado el ultimo texto */
    if (n && n == m->s) m->in = 1;
    if (m->in) { if (!(n->flags & WNF_SEL)) m->n++; n->flags |= WNF_SEL; } else n->flags &= (uint16_t)~WNF_SEL;
    if (n == m->e && m->in == 1) m->in = 2;                       /* el resto de fragmentos del ultimo texto siguen marcados */
    return 0;
}
static int sw_word_ch(const char *t, uint32_t i)
{
    unsigned char c = (unsigned char)t[i];
    if (c >= 0x80) {                                               /* letras con tilde, n, etc. Comillas y rayas tipograficas, no */
        if (c == 0xE2 || c == 0xC2) return 0;
        if ((c & 0xC0) == 0x80) { uint32_t k = i; while (k > 0 && ((unsigned char)t[k] & 0xC0) == 0x80) k--; return sw_word_ch(t, k); }
        return 1;
    }
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
static void sw_word(const struct wii *it, uint32_t off, uint32_t *a, uint32_t *b)
{
    const char *t = it->txt; uint32_t n = it->len;
    if (off > n) off = n;
    uint32_t s = off, e = off;
    int en_palabra = (off < n && sw_word_ch(t, off)) || (off > 0 && sw_word_ch(t, off - 1));
    if (en_palabra) {
        if (!(off < n && sw_word_ch(t, off))) s = e = off - 1;
        while (s > 0 && sw_word_ch(t, s - 1)) s--;
        while (e < n && sw_word_ch(t, e)) e++;
    } else if (off < n) {                                          /* un blanco o un signo: solo ese caracter (Chrome) */
        e = off + 1; while (e < n && ((unsigned char)t[e] & 0xC0) == 0x80) e++;
    }
    *a = s; *b = e;
}
struct sw_para { struct wbox *b; struct wnode *fn, *ln; uint32_t fo, lo; };
static int sw_para_fn(void *ud, const struct sw_frag *q)
{
    struct sw_para *p = (struct sw_para *)ud;
    if (p->b && q->b != p->b) return 0;                           /* p->b = 0: todo el documento (Ctrl+A) */
    if (!p->fn) { p->fn = q->f->node; p->fo = q->fo; }
    p->ln = q->f->node; p->lo = q->fo + q->f->len;
    return 0;
}
static void sw_apply(struct wlay *L)
{
    struct wdoc *d = L->d;
    struct sw_mark m = { d->sel_on ? d->sel_sn : 0, d->sel_on ? d->sel_en : 0, 0, 0 };
    sw_walk(L, sw_mark_fn, &m);
    d->sel_gen++;
}
static void sw_set(struct wlay *L, struct wnode *sn, uint32_t so, struct wnode *en, uint32_t eo)
{
    struct wdoc *d = L->d;
    if (sw_cmp(L, sn, so, en, eo) > 0) { struct wnode *t = sn; sn = en; en = t; uint32_t u = so; so = eo; eo = u; }
    d->sel_sn = sn; d->sel_so = so; d->sel_en = en; d->sel_eo = eo;
    d->sel_on = !(sn == en && so == eo);
}
int wl_sel_has(const struct wlay *L) { return L && L->d && L->d->sel_on; }
int wl_sel(struct wlay *L, int kind, int px, int py)
{
    if (!L || !L->root || !L->d) return 0;
    struct wdoc *d = L->d; struct sw_hit h; uint32_t g0 = d->sel_gen; int was = d->sel_on;
    switch (kind) {
    case WSEL_CLEAR:
        if (!d->sel_on && !d->sel_an) return 0;
        d->sel_on = 0; d->sel_an = d->sel_bn = 0; sw_apply(L); return was;
    case WSEL_START: {                                             /* el ancla; la seleccion empieza al arrastrar */
        struct wbox *bx = 0; (void)wl_hit(L, px, py, 0, &bx);
        if (bx && bx->ctl) { d->sel_an = d->sel_bn = 0; if (d->sel_on) { d->sel_on = 0; sw_apply(L); } return was; }   /* en un campo: lo suyo */
        if (!sw_point(L, px, py, &h)) return 0;
        d->sel_an = d->sel_bn = h.n; d->sel_ao = d->sel_bo = h.off; d->sel_gran = 0;
        if (d->sel_on) { d->sel_on = 0; sw_apply(L); }
        return was;
    }
    case WSEL_EXTEND: {
        if (!d->sel_an || !sw_point(L, px, py, &h)) return 0;
        uint32_t a = h.off, b = h.off;
        struct wnode *an = h.n, *bn = h.n;                        /* lo que abarca el punto, segun se empezo (letra, palabra, parrafo) */
        if (d->sel_gran == 1) sw_word(h.it, h.off, &a, &b);
        if (d->sel_gran == 2) { struct sw_para pp = { h.b, 0, 0, 0, 0 }; sw_walk(L, sw_para_fn, &pp); if (pp.fn) { an = pp.fn; a = pp.fo; bn = pp.ln; b = pp.lo; } }
        struct wnode *osn = d->sel_sn, *oen = d->sel_en; uint32_t oso = d->sel_so, oeo = d->sel_eo; int oon = d->sel_on;
        if (sw_cmp(L, an, a, d->sel_an, d->sel_ao) < 0) sw_set(L, an, a, d->sel_bn, d->sel_bo);
        else sw_set(L, d->sel_an, d->sel_ao, bn, b);
        if (oon == d->sel_on && osn == d->sel_sn && oen == d->sel_en && oso == d->sel_so && oeo == d->sel_eo) return 0;   /* nada nuevo: no se repinta */
        sw_apply(L); return d->sel_gen != g0;
    }
    case WSEL_WORD: {
        if (!sw_point(L, px, py, &h) || !h.exact) return 0;
        uint32_t a, b; sw_word(h.it, h.off, &a, &b);
        d->sel_an = d->sel_bn = h.n; d->sel_ao = a; d->sel_bo = b; d->sel_gran = 1;
        sw_set(L, h.n, a, h.n, b); sw_apply(L); return 1;
    }
    case WSEL_PARA: {
        if (!sw_point(L, px, py, &h) || !h.exact) return 0;
        struct sw_para pp = { h.b, 0, 0, 0, 0 }; sw_walk(L, sw_para_fn, &pp);
        if (!pp.fn) return 0;
        d->sel_an = pp.fn; d->sel_ao = pp.fo; d->sel_bn = pp.ln; d->sel_bo = pp.lo; d->sel_gran = 2;
        sw_set(L, pp.fn, pp.fo, pp.ln, pp.lo); sw_apply(L); return 1;
    }
    case WSEL_ALL: {
        struct sw_para all = { 0, 0, 0, 0, 0 }; sw_walk(L, sw_para_fn, &all);
        if (!all.fn) return 0;
        d->sel_an = all.fn; d->sel_ao = all.fo; d->sel_bn = all.ln; d->sel_bo = all.lo; d->sel_gran = 0;
        sw_set(L, all.fn, all.fo, all.ln, all.lo); sw_apply(L); return 1;
    }
    }
    return 0;
}

#include "web_sel.inc"   /* SOMA_969_EDITAR */
/* el texto de un fragmento que cae dentro de la seleccion: [*lo, *hi) en bytes del fragmento; 0 = nada */
static int sw_frag_sel(const struct wdoc *d, const struct wfrag *f, uint32_t fo, uint32_t *lo, uint32_t *hi)
{
    if (!d->sel_on || !f->node || !(f->node->flags & WNF_SEL) || (f->st->no_sel && !wl_editable(f->node))) return 0;
    uint32_t a = 0, b = f->len;
    if (f->node == d->sel_sn) { if (d->sel_so >= fo + f->len) return 0; if (d->sel_so > fo) a = d->sel_so - fo; }
    if (f->node == d->sel_en) { if (d->sel_eo <= fo) return 0; if (d->sel_eo < fo + f->len) b = d->sel_eo - fo; }
    if (b <= a) return 0;
    *lo = a; *hi = b; return 1;
}
#define SEL_FONDO 0xFFACCEF7u                                      /* el azul claro de la seleccion de Chrome */
static void sel_pinta(struct wpt *P, const struct wbox *b, const struct wfrag *f, int x, int by)
{
    uint32_t fo = 0; int ok = 0;
    for (int k = 0; k < b->nitems; k++) { const struct wii *c = &b->items[k];
        if (c->type == II_TEXT && c->node == f->node && f->txt >= c->txt && f->txt + f->len <= c->txt + c->len) { fo = (uint32_t)(f->txt - c->txt) + c->base; ok = 1; break; } }
    uint32_t lo, hi;
    if (!ok || !sw_frag_sel(P->L->d, f, fo, &lo, &hi)) return;
    int x0 = lo ? textw(f->st, f->txt, lo) : 0, x1 = hi >= f->len ? f->w : textw(f->st, f->txt, hi);
    if (hi >= f->len && f + 1 < b->frags + b->nfrags && f[1].y == f->y && f[1].node && (f[1].node->flags & WNF_SEL) && f[1].x > f->x + f->w && f[1].x - f->x - f->w < f->st->font_px) x1 = f[1].x - f->x;   /* SOMA_969: el blanco entre dos trozos */
    if (x1 > x0) { const struct wstyle *k = wc_parte(P->L->css, f->st, PT_SELEC); fillr(P, x + x0, by - f->asc, x1 - x0, f->asc + f->dsc, k && k->bg_color >> 24 ? k->bg_color : SEL_FONDO); s_sel_x0 = x + x0; s_sel_x1 = x + x1; s_sel_c = k && k->color != 1 ? k->color : 0; }   /* SOMA_990: ::selection */
}
/* el texto seleccionado, como lo copia Chrome: saltos de linea entre lineas, una linea en blanco entre parrafos separados */
static const struct wnode *s_txt_cap[4]; static int s_txt_ncap, s_txt_modo; static struct wcss *s_txt_css;      /* SOMA_1098_ENCAJE: modo 1: solo lo de esas capas; 2: todo menos eso */
struct sw_txt { struct wdoc *d; struct wb *o; uint32_t max; int have; const struct wbox *lb; int ly, lx1, lbot, lpx, ltop; int todo; struct wnode *dentro; int lectura; int y0, y1; };   /* todo: SOMA_828, toda la pagina; dentro/lectura: SOMA_829 */
/* SOMA_829_LECTURA: lo que no es el articulo: menus, cabeceras, pies, laterales, formularios y botones */
static int sw_fuera_lectura(const struct wnode *n, const struct wnode *dentro)
{
    int en = dentro == 0;
    for (const struct wnode *a = n ? n->parent : 0; a; a = a->parent) {
        if (a == dentro) en = 1;
        if (a->type != WN_ELEM) continue;
        if (a->tag == WT_NAV || a->tag == WT_HEADER || a->tag == WT_FOOTER || a->tag == WT_ASIDE || a->tag == WT_FORM || a->tag == WT_BUTTON) return 1;
        const char *r = wd_attr(a, "role"); if (r && (wu_strieq(r, "navigation") || wu_strieq(r, "banner") || wu_strieq(r, "contentinfo") || wu_strieq(r, "complementary"))) return 1;
    }
    return !en;
}
static void sw_trim(struct wb *o) { while (o->len && o->p[o->len - 1] == ' ') o->p[--o->len] = 0; }
static int n_moneda(const char *s, uint32_t n) { return (n >= 3 && (uint8_t)s[0] == 0xE2 && (uint8_t)s[1] == 0x82 && (uint8_t)s[2] == 0xAC) || (n >= 1 && s[0] == '%'); }
static int sw_txt_fn(void *ud, const struct sw_frag *q)
{
    struct sw_txt *t = (struct sw_txt *)ud; const struct wfrag *f = q->f; uint32_t lo = 0, hi = f->len;
    if (!t->todo && !sw_frag_sel(t->d, f, q->fo, &lo, &hi)) return 0;
    if (t->y1 > t->y0 && (q->y + f->dsc < t->y0 || q->y - f->asc > t->y1)) return 0;   /* SOMA_1024_AGENTE: solo un tramo de la pagina */
    if (t->y1 > t->y0 && f->w > 0 && q->x + f->w <= 0) return 0;           /* SOMA_1098_ENCAJE: lo aparcado fuera, a la izquierda (left: -9999px) */
    if (t->y1 > t->y0 && s_txt_css && f->len < 60 && wc_letra_dibujo(s_txt_css, f->st)) return 0;
    if (s_txt_modo) { int en = 0, g = 0; for (const struct wnode *a = f->node; a && !en && g < 400; a = wc_padre(a), g++) for (int i = 0; i < s_txt_ncap; i++) en |= a == s_txt_cap[i]; if (en != (s_txt_modo == 1)) return 0; }
    if (t->lectura && sw_fuera_lectura(f->node, t->dentro)) return 0;   /* SOMA_829_LECTURA */
    if (t->o->len >= t->max) return 1;
    int tr = t->y1 > t->y0, tach = tr && (f->st->text_decor & 2);
    if (t->have) {
        /* SOMA_1090_NAVEGA: para el modelo, "20<sup>90</sup> EUR" es un renglon: "20,90 EUR", no tres ni "2090" */
        if (tr && q->y != t->ly && q->x >= t->lx1 - 1 && q->x <= t->lx1 + 3 * t->lpx && q->y - f->asc < t->lbot - t->lpx / 3 && q->y + f->dsc > t->ltop + t->lpx / 3) {
            char u = t->o->len ? t->o->p[t->o->len - 1] : 0, s = f->txt[lo];
            if (u >= '0' && u <= '9' && s >= '0' && s <= '9') wb_addc(t->o, ','); else if (q->x > t->lx1 + 1 && u != ' ' && s != ' ') wb_addc(t->o, ' ');
        } else if (q->y != t->ly && tr && t->o->len && wu_isdigit(t->o->p[t->o->len - 1]) && n_moneda(f->txt + lo, hi - lo)) wb_addc(t->o, ' ');      /* SOMA_1098_ENCAJE: "40,40" y debajo "EUR" */
        else if (q->y != t->ly) {
            sw_trim(t->o);
            int gap = (q->y - f->asc) - t->lbot;
            wb_add(t->o, q->b != t->lb && gap > t->lpx / 3 ? "\n\n" : "\n");
        } else if (q->b != t->lb && q->x > t->lx1 + t->lpx) wb_addc(t->o, '\t');   /* otra celda en la misma linea */
        else if (q->x > t->lx1 + 1 && t->o->len && t->o->p[t->o->len - 1] != ' ' && f->txt[lo] != ' ') wb_addc(t->o, ' ');
    }
    uint32_t n = hi - lo; if (t->o->len + n > t->max) n = t->max - t->o->len;
    if (tach) wb_add(t->o, "(antes ");                                  /* SOMA_1090_NAVEGA: lo tachado no es el precio de ahora */
    wb_addn(t->o, f->txt + lo, n);
    if (tach) wb_add(t->o, ") ");
    t->ltop = q->y - f->asc; t->have = 1; t->lb = q->b; t->ly = q->y; t->lx1 = q->x + f->w; t->lbot = q->y + f->dsc; t->lpx = f->st->font_px > 0 ? f->st->font_px : 16;
    return 0;
}
int wl_sel_text(struct wlay *L, struct wb *out, uint32_t max)
{
    if (!wl_sel_has(L) || !out) return 0;
    uint32_t l0 = out->len;
    struct sw_txt t; memset(&t, 0, sizeof t); t.d = L->d; t.o = out; t.max = l0 + max;
    sw_walk(L, sw_txt_fn, &t);
    sw_trim(out);
    while (out->len > l0 && out->p[l0] == ' ') { memmove(out->p + l0, out->p + l0 + 1, out->len - l0); out->len--; }
    if (out->len >= l0 + max) {                                    /* no partir un caracter UTF-8 */
        while (out->len > l0 && ((unsigned char)out->p[out->len - 1] & 0xC0) == 0x80) out->len--;
        if (out->len > l0 && ((unsigned char)out->p[out->len - 1]) >= 0xC0) out->len--;
        if (out->p) out->p[out->len] = 0;
    }
    return (int)(out->len - l0);
}

/* SOMA_828_IA: todo el texto que se ve de la pagina, en el orden de lectura (lo mismo que Ctrl+A y copiar, sin tocar la seleccion) */
static int s_txt_y0, s_txt_y1;
/* SOMA_1098_ENCAJE: lo que tapa la pagina ahora mismo: una ventana fija (o un dialogo) que recibe casi todos los puntos de la pantalla. Da cuantas capas hay en c */
static int tapan(struct wlay *L, const struct wnode *c[4])
{
    int n = 0, k = 0, h = L->vista_h ? L->vista_h : L->vh;
    for (int i = 0; i < 25; i++) {
        const struct wnode *q = wl_hit(L, L->scroll_x + L->vw * (1 + 2 * (i % 5)) / 10, L->scroll_y + h * (1 + 2 * (i / 5)) / 10, 0, 0), *f = 0;
        for (int g = 0; q && g < 400; q = wc_padre(q), g++) if (q->type == WN_ELEM && q->st && q->st->position == P_FIXED) f = q;
        if (!f) continue;
        k++; int j = 0; while (j < n && c[j] != f) j++;
        if (j == n && n < 4) c[n++] = f;
    }
    return k >= 22 ? n : 0;
}
int wl_texto_tramo(struct wlay *L, struct wb *out, uint32_t max, int y0, int y1)
{
    uint32_t l0 = out ? out->len : 0; if (!L || !L->root || !out) return 0;
    s_txt_css = L->css; s_txt_y0 = y0; s_txt_y1 = y1; s_sw_dom = 1; s_sw_alt = sw_txt_fn; s_txt_modo = 0; s_txt_ncap = tapan(L, s_txt_cap); int n = 0;
    if (s_txt_ncap) { s_txt_modo = 1; n = wl_texto_vis(L, out, max, 0); s_txt_modo = 2; if (n > 0 && out->len - l0 + 200 < max) wb_add(out, "\n\n(Lo de arriba tapa la pagina. Debajo, sin poder pulsarlo, pone:)\n"); else if (n > 0) s_txt_modo = 0; }
    if (!s_txt_ncap || s_txt_modo) n = wl_texto_vis(L, out, max - (out->len - l0), 0);
    s_txt_y0 = s_txt_y1 = 0; s_sw_dom = 0; s_txt_modo = s_txt_ncap = 0; return (int)(out->len - l0);
}   /* SOMA_1024_AGENTE */
int wl_texto_vis(struct wlay *L, struct wb *out, uint32_t max, int lectura)
{
    if (!L || !L->root || !out) return 0;
    uint32_t l0 = out->len;
    struct sw_txt t; memset(&t, 0, sizeof t); t.d = L->d; t.o = out; t.max = l0 + max; t.todo = 1; t.lectura = lectura; t.y0 = s_txt_y0; t.y1 = s_txt_y1;
    if (lectura && L->d && L->d->root) {                               /* SOMA_829: con <article> o <main>, solo lo de dentro */
        struct wnode *art = 0, *mai = 0;
        for (struct wnode *n = L->d->root; n && !art; ) {
            if (n->type == WN_ELEM && n->tag == WT_ARTICLE) art = n; else if (!mai && n->type == WN_ELEM && n->tag == WT_MAIN) mai = n;
            if (n->first) { n = n->first; continue; }
            while (n && !n->next) n = n->parent;
            if (n) n = n->next;
        }
        t.dentro = art ? art : mai;
    }
    sw_walk(L, sw_txt_fn, &t);
    sw_trim(out);
    return (int)(out->len - l0);
}

/* ============================== SOMA_830_BUSCAR ==============================
 * Buscar en la pagina como Chrome: todas las coincidencias en amarillo, la actual en naranja, "3 de 12", siguiente y anterior.
 * Cada coincidencia: (texto, posicion en su texto normalizado, largo). Sin distinguir mayusculas (ASCII) ni tildes (a/a, e/e...,
 * n/n). Solo dentro de un mismo texto (como mucho 500). Un documento cada vez (el que se busca). */
#define BUS_MAX 500
static struct { struct wnode *n; uint32_t off, len; } g_bus[BUS_MAX];
static int g_nbus, g_bus_cur = -1; static const struct wdoc *g_bus_doc; static char g_bus_q[128];
static int bus_base(const unsigned char *s, uint32_t *adv)         /* la letra sin tilde y en minuscula; adv: bytes que ocupa */
{
    unsigned char c = s[0];
    if (c < 0x80) { *adv = 1; return c >= 'A' && c <= 'Z' ? c + 32 : c; }
    if (c == 0xC3 && s[1]) {
        *adv = 2; unsigned char d = s[1];
        if (d == 0xA1 || d == 0x81 || d == 0xA0 || d == 0x80 || d == 0xA4 || d == 0x84 || d == 0xA2 || d == 0x82) return 'a';
        if (d == 0xA9 || d == 0x89 || d == 0xA8 || d == 0x88 || d == 0xAB || d == 0x8B || d == 0xAA || d == 0x8A) return 'e';
        if (d == 0xAD || d == 0x8D || d == 0xAC || d == 0x8C || d == 0xAF || d == 0x8F || d == 0xAE || d == 0x8E) return 'i';
        if (d == 0xB3 || d == 0x93 || d == 0xB2 || d == 0x92 || d == 0xB6 || d == 0x96 || d == 0xB4 || d == 0x94) return 'o';
        if (d == 0xBA || d == 0x9A || d == 0xB9 || d == 0x99 || d == 0xBC || d == 0x9C || d == 0xBB || d == 0x9B) return 'u';
        if (d == 0xB1 || d == 0x91) return 'n';
        if (d == 0xA7 || d == 0x87) return 'c';
        return 0x100 + d;
    }
    uint32_t k = 1; while (s[k] && (s[k] & 0xC0) == 0x80) k++;
    *adv = k; return 0x200 + c;
}
static int bus_casa(const char *t, uint32_t n, uint32_t i, const char *q, uint32_t *largo)   /* lo buscado empieza en t[i]? */
{
    uint32_t a = i, b = 0, qn = 0; while (q[qn]) qn++;
    while (b < qn) {
        if (a >= n) return 0;
        uint32_t aa, bb; int x = bus_base((const unsigned char *)t + a, &aa), y = bus_base((const unsigned char *)q + b, &bb);
        if (x != y) return 0;
        a += aa; b += bb;
    }
    *largo = a - i; return 1;
}
struct bus_rec { const char *q; struct wnode *last; int vista, primera; int vy; };
static int bus_fn(void *ud, const struct sw_frag *q)
{
    struct bus_rec *r = (struct bus_rec *)ud; const struct wfrag *f = q->f;
    if (f->node == r->last) return 0;                              /* cada texto una vez: su texto entero (el del elemento en linea) */
    r->last = f->node;
    const char *t = q->it->txt; uint32_t n = q->it->len;
    for (uint32_t i = 0; i < n && g_nbus < BUS_MAX; ) {
        uint32_t l;
        if (bus_casa(t, n, i, r->q, &l)) {
            g_bus[g_nbus].n = f->node; g_bus[g_nbus].off = i; g_bus[g_nbus].len = l;
            if (r->primera < 0 && q->y >= r->vy) r->primera = g_nbus;   /* la primera desde lo que se ve (Chrome igual) */
            g_nbus++; f->node->flags |= WNF_BUSCA; i += l ? l : 1;
        } else { i++; while (i < n && ((unsigned char)t[i] & 0xC0) == 0x80) i++; }
    }
    return g_nbus >= BUS_MAX;
}
struct bus_sitio { struct wnode *n; uint32_t off; int x, y, h, hallado; };
static int bus_sitio_fn(void *ud, const struct sw_frag *q)
{
    struct bus_sitio *s = (struct bus_sitio *)ud; const struct wfrag *f = q->f;
    if (f->node != s->n || s->off < q->fo || s->off >= q->fo + f->len) return 0;
    s->x = q->x + textw(f->st, f->txt, s->off - q->fo); s->y = q->y - f->asc; s->h = f->asc + f->dsc; s->hallado = 1;
    return 1;
}
static void bus_limpia_marcas(struct wlay *L)
{
    for (int i = 0; i < g_nbus; i++) if (g_bus[i].n) g_bus[i].n->flags &= (uint16_t)~WNF_BUSCA;
    g_nbus = 0; g_bus_cur = -1; g_bus_q[0] = 0;
    if (L) L->inner_gen++;
}
static void bus_olvida(struct wdoc *d) { if (d == g_bus_doc) { g_nbus = 0; g_bus_cur = -1; g_bus_doc = 0; g_bus_q[0] = 0; } }
int wl_busca(struct wlay *L, const char *q, int dir, int vista_y, int *total, int *actual, int *mx, int *my)
{
    wd_al_liberar = bus_olvida;
    if (total) *total = 0;
    if (actual) *actual = 0;
    if (!L || !L->root || !L->d) return 0;
    if (!q || !q[0]) { if (g_bus_doc == L->d) bus_limpia_marcas(L); g_bus_doc = L->d; return 0; }
    int igual = g_bus_doc == L->d && g_nbus >= 0;
    for (uint32_t i = 0; igual && (q[i] || g_bus_q[i]); i++) if (q[i] != g_bus_q[i]) igual = 0;
    if (!igual) {                                                  /* otra busqueda (u otra pagina): desde cero */
        if (g_bus_doc == L->d) bus_limpia_marcas(L); else { g_nbus = 0; g_bus_cur = -1; }
        g_bus_doc = L->d;
        uint32_t k = 0; while (q[k] && k + 1 < sizeof g_bus_q) { g_bus_q[k] = q[k]; k++; } g_bus_q[k] = 0;
        struct bus_rec r = { g_bus_q, 0, 0, -1, vista_y };
        sw_walk(L, bus_fn, &r);
        g_bus_cur = g_nbus ? (r.primera >= 0 ? r.primera : 0) : -1;
        L->inner_gen++;
    } else if (g_nbus && dir) { g_bus_cur = (g_bus_cur + (dir > 0 ? 1 : g_nbus - 1)) % g_nbus; L->inner_gen++; }
    if (total) *total = g_nbus;
    if (actual) *actual = g_bus_cur + 1;
    if (g_bus_cur >= 0 && (mx || my)) {
        struct bus_sitio st = { g_bus[g_bus_cur].n, g_bus[g_bus_cur].off, 0, 0, 0, 0 };
        sw_walk(L, bus_sitio_fn, &st);
        if (mx) *mx = st.hallado ? st.x : -1;
        if (my) *my = st.hallado ? st.y : -1;
    }
    return g_nbus;
}
static void bus_pinta(struct wpt *P, const struct wbox *b, const struct wfrag *f, int x, int by)
{
    if (P->L->d != g_bus_doc || !g_nbus) return;
    uint32_t fo = 0; int ok = 0;
    for (int k = 0; k < b->nitems; k++) { const struct wii *c = &b->items[k];
        if (c->type == II_TEXT && c->node == f->node && f->txt >= c->txt && f->txt + f->len <= c->txt + c->len) { fo = (uint32_t)(f->txt - c->txt) + c->base; ok = 1; break; } }
    if (!ok) return;
    for (int i = 0; i < g_nbus; i++) {
        if (g_bus[i].n != f->node) continue;
        uint32_t a = g_bus[i].off, e = a + g_bus[i].len;
        if (e <= fo || a >= fo + f->len) continue;
        uint32_t lo = a > fo ? a - fo : 0, hi = e - fo < f->len ? e - fo : f->len;
        int x0 = lo ? textw(f->st, f->txt, lo) : 0, x1 = hi >= f->len ? f->w : textw(f->st, f->txt, hi);
        if (x1 > x0) fillr(P, x + x0, by - f->asc, x1 - x0, f->asc + f->dsc, i == g_bus_cur ? 0xFFFF9632u : 0xFFFFE066u);
    }
}

/* SOMA_962_VISTA. Donde esta el borde de b, en coordenadas de pagina (o de ventana si algo de arriba es fijo: *fijo) */
static void caja_pos(struct wlay *L, struct wbox *b, int sy, int *x, int *y, int *fijo, int prof)
{
    if (!b || b == L->root || prof > 600) { *x = b ? b->x : 0; *y = b ? b->y : 0; return; }
    if (b->flags & BF_FIXED) { int lx, ly; vent_col(L, &lx, &ly); *x = b->x + b->rdx + lx - L->scroll_x; *y = b->y + b->rdy + ly - L->scroll_y; *fijo = 1; return; }      /* SOMA_1335_FIJOS: en la ventana que se ve */
    struct wbox *p = (b->flags & BF_ABS) ? (b->abs_cb ? b->abs_cb : L->root) : b->parent;
    if (!p) { *x = b->x; *y = b->y; return; }
    caja_pos(L, p, sy, x, y, fijo, prof + 1);
    *x += b->x + b->rdx - (p == L->root ? 0 : box_scrollx(p)); *y += b->y + b->rdy - (p == L->root ? 0 : box_scroll(p));
    if (b->st && b->st->position == P_STICKY && !(b->flags & BF_ANON)) {
        struct wbox *s = p; int vy = *fijo ? 0 : sy; while (s && s != L->root && !box_scroll_max(s)) s = (s->flags & BF_ABS) ? s->abs_cb : s->parent;
        int vb; vent_pega(L, vy, &vy, &vb); if (s && s != L->root) { int ax, ay, f2 = 0; caja_pos(L, s, sy, &ax, &ay, &f2, prof + 1); vy = ay + s->bt; vb = ay + s->h - s->bb; }
        *y += sticky_dy(L, b, *y, vy, vb);
        for (s = p; s && s != L->root && !box_scrollx_max(s);) s = (s->flags & BF_ABS) ? s->abs_cb : s->parent;
        if (s && s != L->root) { int ax, ay, f2 = 0; caja_pos(L, s, sy, &ax, &ay, &f2, prof + 1); *x += sticky_dx(b, *x, ax + s->bl, ax + s->w - s->br); }
    }
}
int wl_es_fijo(struct wlay *L, struct wnode *n) { int x, y, f = 0; if (!L || !n || !n->box) return 0; caja_pos(L, n->box, L->scroll_y, &x, &y, &f, 0); return f; }
int wl_caja(struct wlay *L, struct wnode *n, int sx, int sy, struct wlcaja *c)
{
    if (L && L->fijo_on) { L->scroll_x = sx; L->scroll_y = sy; }      /* SOMA_1335_FIJOS: lo fijo, segun el desplazamiento de ahora (un script acaba de moverlo) */
    memset(c, 0, sizeof *c);
    int x, y, w, h; if (!wl_node_rect(L, n, &x, &y, &w, &h)) return 0;
    struct wnode *e = n; while (e && !e->box) { if (e->st && e->st->display == D_NONE) return 0; e = e->parent; }   /* SOMA_1000: ni lo que cuelga de algo escondido */
    if (!e || (n->st && n->st->display == D_NONE)) return 0;
    struct wbox *b = e->box; int bx, by, fijo = 0; caja_pos(L, b, sy, &bx, &by, &fijo, 0);
    /* wl_node_rect no cuenta desplazamientos: la diferencia entre su origen y el de aqui vale para lo que haya dentro */
    int ox, oy, ow, oh; (void)wl_node_rect(L, e, &ox, &oy, &ow, &oh); int dy = by - oy, dx = bx - ox;
    if (e != n) { dy -= box_scroll(b); dx -= box_scrollx(b); }
    c->x = x + dx - (fijo ? 0 : sx); c->y = y + dy - (fijo ? 0 : sy); c->w = w; c->h = h; c->propia = e == n;
    if (e == n) {
        c->bl = b->bl; c->bt = b->bt; c->br = b->br; c->bb = b->bb; c->pl = b->pl; c->pt = b->pt; c->pr = b->pr; c->pb = b->pb;
        c->cw = w - b->bl - b->br; c->ch = h - b->bt - b->bb; if (c->cw < 0) c->cw = 0; if (c->ch < 0) c->ch = 0;
        int nat = b->sch + b->pt + b->pb; if (b->kind == BK_REPL && b->ctl == CTL_TEXTAREA) { nat = campo_alto(b) + b->pt + b->pb; c->sh = nat > c->ch ? nat : c->ch; c->sw = c->cw; } else { c->sw = b->scw > c->cw ? b->scw : c->cw; c->sh = nat > c->ch && b->sch > b->cont_h ? nat : c->ch; }
    }
    int lx = c->x, ly = c->y;                                          /* offsetLeft y offsetTop no cuentan las transformaciones */
    /* SOMA_963_TRANSFORMA: el propio elemento y sus antepasados girados o escalados */
    { struct wbox *q = b; int g = 0; if (e != n) { q = b; }
      while (q && q != L->root && g++ < 600) {
          if (q->st && !(q->flags & BF_ANON) && q->st->tf_cx) {
              struct wmat m; if (wc_tf_matriz(q->st, q->w, q->h, 1, &m)) { int qx, qy, f2 = 0; caja_pos(L, q, sy, &qx, &qy, &f2, 0); if (!f2) { qx -= sx; qy -= sy; }
                  struct wzona z = { c->x, c->y, c->x + c->w, c->y + c->h }; z = zona_mat(&z, &m, qx, qy, 0); c->x = z.x0; c->y = z.y0; c->w = z.x1 - z.x0 - 1; c->h = z.y1 - z.y0 - 1; }
          }
          if (q->flags & BF_FIXED) break;
          q = (q->flags & BF_ABS) ? q->abs_cb : q->parent;
      } }
    /* lo que se ve de el: se recorta con cada antepasado que esconde o desplaza lo que sobra */
    c->cx = c->x; c->cy = c->y; c->cx1 = c->x + c->w; c->cy1 = c->y + c->h;
    struct wbox *q = b; int g = 0;
    while (q && q != L->root && g++ < 600) {
        if (q->flags & BF_FIXED) break;
        q = (q->flags & BF_ABS) ? q->abs_cb : q->parent;
        if (!q || q == L->root || !q->st || (q->flags & BF_ANON) || (!q->st->overflow_x && !q->st->overflow_y)) continue;
        if (q->node && (q->node->tag == WT_HTML || q->node->tag == WT_BODY)) continue;
        int qx, qy, f2 = 0; caja_pos(L, q, sy, &qx, &qy, &f2, 0); if (!f2) { qx -= sx; qy -= sy; }
        if (q->st->overflow_x) { if (c->cx < qx + q->bl) c->cx = qx + q->bl; if (c->cx1 > qx + q->w - q->br) c->cx1 = qx + q->w - q->br; }
        if (q->st->overflow_y) { if (c->cy < qy + q->bt) c->cy = qy + q->bt; if (c->cy1 > qy + q->h - q->bb) c->cy1 = qy + q->h - q->bb; }
    }
    /* offsetParent: el antepasado posicionado mas cercano (o td, th, table), y si no, body */
    if (!(b->flags & BF_FIXED)) for (struct wnode *a = n->parent; a && a->type == WN_ELEM; a = a->parent) {
        if (a->tag == WT_BODY || (a->st && a->st->position != P_STATIC) || ((!n->st || n->st->position == P_STATIC) && (a->tag == WT_TD || a->tag == WT_TH || a->tag == WT_TABLE))) {
            c->padre = a; int ax = 0, ay = 0, f2 = 0; if (a->box) caja_pos(L, a->box, sy, &ax, &ay, &f2, 0);
            if (a->tag == WT_BODY && (!a->st || a->st->position == P_STATIC)) { ax = ay = 0; f2 = 0; }
            else if (a->box) { ax += a->box->bl - box_scrollx(a->box); ay += a->box->bt - box_scroll(a->box); }
            if (!f2) { ax -= sx; ay -= sy; }
            c->px = lx - ax; c->py = ly - ay; return 1;
        }
    }
    c->px = lx + (fijo ? 0 : sx); c->py = ly + (fijo ? 0 : sy); return 1;
}
#include "web_desplaza.inc"   /* SOMA_988_DESPLAZA */
void wl_protege(struct wlay *L) { if (L && L->d == g_bus_doc) for (int i = 0; i < g_nbus; i++) wd_protege(L->d, g_bus[i].n); }   /* SOMA_980 */
