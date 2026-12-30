/* SOMA_969_EDITAR: del DOM a la pantalla y al reves. Se incluye en web_layout.c.
 *
 * Para el script (y para la norma) una posicion es (nodo, desplazamiento en unidades UTF-16 o numero de hijo); la maquetacion trabaja con
 * el texto ya limpio de blancos y en bytes. Aqui se pasa de una a otra, y se responde a: donde cae esta posicion, que rectangulos ocupa
 * este trozo, que posicion hay bajo este punto. La seleccion de la pagina se guarda como posiciones del DOM en doc->rsel (web_dom.h) y de ahi
 * salen lo que se pinta en azul y el cursor de lo que se edita. */
static uint32_t cp_bytes(const char *s, uint32_t n) { uint8_t c = (uint8_t)s[0]; uint32_t k = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1; return k > n ? n : k; }
static uint32_t u16_a_byte(const char *s, uint32_t n, uint32_t u) { uint32_t i = 0; while (i < n && u > 0) { uint32_t k = cp_bytes(s + i, n - i), w = k == 4 ? 2 : 1; if (w > u) break; u -= w; i += k; } return i; }
static uint32_t byte_a_u16(const char *s, uint32_t n, uint32_t b) { uint32_t i = 0, u = 0; while (i < n && i < b) { uint32_t k = cp_bytes(s + i, n - i); u += k == 4 ? 2 : 1; i += k; } return u; }
#define IT_T(i) ((i)->todo ? (i)->todo : (i)->txt)                      /* SOMA_1319: el texto entero, aunque vaya en trozos */
#define IT_N(i) ((i)->todo ? (i)->ntodo : (i)->len)
static int blanco_c(char c) { return c == ' ' || c == '\n' || c == '\t' || c == '\r' || c == '\f'; }
static int guarda_blancos(const struct wstyle *s) { return s && (s->white_space == WS_PRE || s->white_space == WS_PRE_WRAP); }
/* posicion en el texto del nodo <-> posicion en el texto maquetado. Se recorren a la vez: una tanda de blancos es un espacio o nada */
static uint32_t crudo_a_puesto(const char *r, uint32_t rn, const char *t, uint32_t tn, uint32_t pos, int pre)
{
    uint32_t i = 0, k = 0;
    while (i < pos && i < rn) {
        if (!pre && blanco_c(r[i])) { uint32_t j = i; while (j < rn && blanco_c(r[j])) j++; int hay = k < tn && t[k] == ' '; k += (uint32_t)hay; if (pos <= j) return k; i = j; continue; }
        i += cp_bytes(r + i, rn - i); if (k < tn) k += cp_bytes(t + k, tn - k);
    }
    return k;
}
static uint32_t puesto_a_crudo(const char *r, uint32_t rn, const char *t, uint32_t tn, uint32_t pos, int pre)
{
    uint32_t i = 0, k = 0;
    while (i < rn) {
        if (!pre && blanco_c(r[i])) { uint32_t j = i; while (j < rn && blanco_c(r[j])) j++; int hay = k < tn && t[k] == ' '; if (hay && k >= pos) return i; if (!hay && k >= pos && k) return i; k += (uint32_t)hay; i = j; if (hay && k >= pos) return i; continue; }
        if (k >= pos) return i;
        i += cp_bytes(r + i, rn - i); if (k < tn) k += cp_bytes(t + k, tn - k);
    }
    return i;
}
static int frag_x(const struct wfrag *f, uint32_t off)              /* px desde el principio del fragmento */
{
    if (off > f->len) off = f->len;
    int x = off ? off == f->len ? f->w : textw(f->st, f->txt, off) : 0;
    if (f->jsp && off && off < f->len) { int c = 0; for (uint32_t i = 0; i < off; i++) c += f->txt[i] == ' '; x += (int)(((int64_t)c * (f->jsp - (f->st->word_sp >> 4))) >> 6); }
    return x;
}
static int es_br(const struct wfrag *f) { return f->node && f->node->type == WN_ELEM && f->node->tag == WT_BR; }

/* ---- los textos de un trozo del DOM, en orden ---- */
struct gtx { struct wnode *n; uint32_t a, b, i; };                      /* a..b en bytes del texto del nodo; i: orden */
struct glis { struct gtx *v; int n, cap; };
static struct wnode *tras(struct wnode *n) { while (n && !n->next) n = n->parent; return n ? n->next : 0; }
static struct wnode *hijo_n(const struct wnode *n, uint32_t i) { struct wnode *c = n->first; while (c && i--) c = c->next; return c; }
static void glis_mete(struct glis *l, struct wnode *n, uint32_t a, uint32_t b)
{
    if (l->n >= 20000 || !grow((void **)&l->v, &l->cap, l->n, sizeof *l->v)) return;
    struct gtx *q = &l->v[l->n]; q->n = n; q->a = a; q->b = b; q->i = (uint32_t)l->n++;
}
static void glis_junta(struct glis *l, struct wnode *sn, uint32_t so, struct wnode *en, uint32_t eo)
{
    struct wnode *n, *fin;
    if (sn->type != WN_ELEM && sn->type != WN_DOC) n = sn; else { n = hijo_n(sn, so); if (!n) n = tras(sn->last && so ? sn->last : sn); if (!sn->first) n = tras(sn); }
    if (en->type != WN_ELEM && en->type != WN_DOC) fin = tras(en); else { fin = hijo_n(en, eo); if (!fin) fin = tras(en); }
    for (int g = 0; n && n != fin && g < 2000000; g++) {
        if (n->type == WN_TEXT) glis_mete(l, n, n == sn ? u16_a_byte(n->name, n->tlen, so) : 0, n == en ? u16_a_byte(n->name, n->tlen, eo) : n->tlen);
        else if (n->type == WN_ELEM && n->tag == WT_BR) glis_mete(l, n, 0, 0);
        n = n->first ? n->first : tras(n);
    }
}
static int glis_cmp(const struct gtx *a, const struct gtx *b) { return a->n < b->n ? -1 : a->n > b->n; }
static void glis_ordena(struct glis *l)                                 /* por nodo, para buscar */
{
    for (int g = l->n / 2; g > 0; g /= 2) for (int i = g; i < l->n; i++) { struct gtx t = l->v[i]; int j = i; while (j >= g && glis_cmp(&l->v[j - g], &t) > 0) { l->v[j] = l->v[j - g]; j -= g; } l->v[j] = t; }
}
static struct gtx *glis_busca(const struct glis *l, const struct wnode *n) { int a = 0, b = l->n; while (a < b) { int m = (a + b) / 2; if (l->v[m].n == n) return &l->v[m]; if (l->v[m].n < n) a = m + 1; else b = m; } return 0; }
static void glis_norma(struct gtx *g, const struct wii *it)              /* a..b pasan a ser del texto maquetado (una vez) */
{
    if (g->i & 0x80000000u) return;
    int pre = guarda_blancos(it->st); g->a = crudo_a_puesto(g->n->name, g->n->tlen, IT_T(it), IT_N(it), g->a, pre); g->b = crudo_a_puesto(g->n->name, g->n->tlen, IT_T(it), IT_N(it), g->b, pre); g->i |= 0x80000000u;
}

/* ---- rectangulos ---- */
struct grec { struct glis *l; int *o, n, max; };
static int grec_fn(void *ud, const struct sw_frag *q)
{
    struct grec *R = (struct grec *)ud; const struct wfrag *f = q->f; struct gtx *g = glis_busca(R->l, f->node); if (!g || !q->it) return 0;
    glis_norma(g, q->it); uint32_t a = g->a > q->fo ? g->a - q->fo : 0, b = g->b > q->fo ? g->b - q->fo : 0; if (b > f->len) b = f->len;
    const int izq = f->delante && q->fo && g->a < q->fo && g->b >= q->fo, der = f->cola && g->a <= q->fo + f->len && g->b > q->fo + f->len, es = izq || der ? (spacew64(f->st) + f->jsp - (f->st->word_sp >> 4) + 32) >> 6 : 0;      /* SOMA_1134: el blanco de los extremos tambien cuenta */
    if ((a >= b && !izq && !der) || R->n >= R->max) return 0;
    int x0 = izq ? -es : a >= b ? f->w : frag_x(f, a), x1 = der ? f->w + es : a >= b ? 0 : frag_x(f, b), *o = R->o + R->n * 4; o[0] = q->x + x0; o[1] = q->y - f->asc; o[2] = x1 - x0; o[3] = f->asc + f->dsc; R->n++;
    return 0;
}
int wl_rects(struct wlay *L, struct wnode *sn, uint32_t so, struct wnode *en, uint32_t eo, int *out, int max)
{
    if (!L || !L->root || !sn || !en) return 0;
    struct glis l = { 0, 0, 0 }; glis_junta(&l, sn, so, en, eo); glis_ordena(&l);
    struct grec R = { &l, out, 0, max }; if (l.n) sw_walk(L, grec_fn, &R);
    if (l.v) kfree(l.v);
    return R.n;
}

/* ---- donde esta el cursor ---- */
struct gcur { struct wnode *n; uint32_t off; int norma, hay, fin; struct wbox *b; int x, y, h, bx, by; const struct wstyle *st; };
static int gcur_fn(void *ud, const struct sw_frag *q)
{
    struct gcur *c = (struct gcur *)ud; const struct wfrag *f = q->f; if (f->node != c->n) return 0;
    int x = 0;
    if (q->it) {
        if (!c->norma) { c->off = crudo_a_puesto(c->n->name, c->n->tlen, IT_T(q->it), IT_N(q->it), c->fin ? c->n->tlen : u16_a_byte(c->n->name, c->n->tlen, c->off), guarda_blancos(q->it->st)); c->norma = 1; }
        if (c->hay && c->off < q->fo) return 1;
        x = frag_x(f, c->off > q->fo ? c->off - q->fo : 0);
    }
    c->hay = 1; c->b = q->b; c->x = q->x + x; c->y = q->y - f->asc; c->h = f->asc + f->dsc; c->bx = q->x - f->x; c->by = q->y - f->y; c->st = f->st;
    return q->it ? c->off < q->fo + f->len : 1;
}
static int gcur_hoja(struct wlay *L, struct wnode *n, int fin, struct gcur *c)   /* al principio (o al final) de lo que hay dentro de n */
{
    for (int g = 0; n && g < 4000; g++) {
        while (n->type == WN_ELEM && (fin ? n->last : n->first)) n = fin ? n->last : n->first;
        if (n->type == WN_TEXT || (n->type == WN_ELEM && n->tag == WT_BR)) { memset(c, 0, sizeof *c); c->n = n; c->fin = fin; s_sw_br = 1; sw_walk(L, gcur_fn, c); s_sw_br = 0; if (c->hay) return 1; }
        else if (n->type == WN_ELEM && n->box) { int x, y, w, h; if (wl_node_rect(L, n, &x, &y, &w, &h)) { memset(c, 0, sizeof *c); c->hay = 1; c->b = n->box->parent; c->x = fin ? x + w : x; c->y = y; c->h = h; c->st = n->st; struct wbox *pb = c->b; if (pb && pb->node && wl_node_rect(L, pb->node, &x, &y, &w, &h)) { c->bx = x; c->by = y; } else c->b = 0; return 1; } }
        return 0;
    }
    return 0;
}
static int gcursor(struct wlay *L, struct wnode *n, uint32_t off, struct gcur *c)
{
    if (!L || !L->root || !n || !(n->flags & WNF_INDOC)) return 0;
    memset(c, 0, sizeof *c);
    if (n->type == WN_TEXT) {
        c->n = n; c->off = off; sw_walk(L, gcur_fn, c); if (c->hay) return 1;
        uint32_t i = 0; for (struct wnode *k = n->prev; k; k = k->prev) i++;
        off = i; n = n->parent; if (!n) return 0;                       /* un texto que no se ve: su sitio entre sus hermanos */
    }
    struct wnode *k = hijo_n(n, off), *p = off ? (k ? k->prev : n->last) : 0;
    for (struct wnode *q = k; q; q = q->next) if (gcur_hoja(L, q, 0, c)) return 1; else if (q->type == WN_ELEM && q->box) break;
    for (struct wnode *q = p; q; q = q->prev) if (gcur_hoja(L, q, 1, c)) return 1;
    int x, y, w, h; struct wnode *e = n; while (e && !e->box) e = e->parent;     /* vacio: el principio de su caja */
    if (!e || !wl_node_rect(L, e, &x, &y, &w, &h)) return 0;
    struct wbox *b = e->box; int a, d; txt_metrics(b->st, &a, &d); int fa = asc_de(b->st), fd = dsc_de(b->st);
    c->hay = 1; c->b = b; c->bx = x; c->by = y; c->x = x + b->bl + b->pl; c->y = y + b->bt + b->pt + a - fa; c->h = fa + fd; c->st = b->st; return 1;
}
int wl_cursor(struct wlay *L, struct wnode *n, uint32_t off, int *out)
{
    struct gcur c; if (!gcursor(L, n, off, &c)) return 0;
    out[0] = c.x; out[1] = c.y; out[2] = 0; out[3] = c.h; return 1;
}

/* ---- que hay bajo un punto ---- */
struct gpun { int64_t mejor; struct sw_hit h; struct wnode *dentro; const struct wfrag *f; struct wnode *n; };
static int gpun_fn(void *ud, const struct sw_frag *q)
{
    struct gpun *g = (struct gpun *)ud; const struct wfrag *f = q->f;
    if (g->dentro && !wd_is_ancestor(g->dentro, f->node)) return 0;
    int top = q->y - f->asc, bot = q->y + f->dsc, x0 = q->x, x1 = q->x + f->w, py = g->h.py, px = g->h.px;
    int dy = py < top ? top - py : py >= bot ? py - bot + 1 : 0, dx = px < x0 ? x0 - px : px >= x1 ? px - x1 + 1 : 0; int64_t d = (int64_t)dy * 0x1000000 + dx;
    if (d >= g->mejor) return 0;
    g->mejor = d; g->n = f->node; g->h.it = q->it; g->h.off = q->it ? q->fo + sw_char_at(f, px - q->x) : 0; return 0;
}
static struct wnode *anfitrion(struct wnode *n)                          /* el elemento editable mas de fuera, o 0 */
{
    struct wnode *h = 0;
    for (; n; n = n->parent) if (n->type == WN_ELEM) { const char *v = wd_attr(n, "contenteditable"); if (!v) continue; if (wu_strieq(v, "false")) return h; h = n; }
    return h;
}
struct wnode *wl_editable(struct wnode *n) { return anfitrion(n); }
/* x, y en px del documento. dentro: solo ahi (0 = donde caiga). Devuelve el nodo y su desplazamiento */
struct wnode *wl_punto(struct wlay *L, int x, int y, struct wnode *dentro, uint32_t *off)
{
    if (!L || !L->root) return 0;
    struct wnode *hit = wl_hit(L, x, y, 0, 0); if (!dentro) dentro = anfitrion(hit);
    struct gpun g; 
    for (int v = 0; v < 2; v++) {
        memset(&g, 0, sizeof g); g.h.px = x; g.h.py = y; g.mejor = INT64_MAX; g.dentro = v ? dentro : hit && hit->type == WN_ELEM && hit != dentro && (!dentro || wd_is_ancestor(dentro, hit)) ? hit : dentro;
        s_sw_br = 1; sw_walk(L, gpun_fn, &g); s_sw_br = 0;
        if (g.n || g.dentro == dentro) break;
    }
    if (!g.n) { *off = 0; return dentro ? dentro : hit; }
    if (!g.h.it) { uint32_t i = 0; for (struct wnode *k = g.n->prev; k; k = k->prev) i++; *off = i; return g.n->parent; }
    *off = byte_a_u16(g.n->name, g.n->tlen, puesto_a_crudo(g.n->name, g.n->tlen, g.h.it->txt, g.h.it->len, g.h.off, guarda_blancos(g.h.it->st)));
    return g.n;
}

/* ---- la seleccion de la pagina ---- */
struct gsel { struct glis *l; struct gtx *p, *u; };
static int gsel_fn(void *ud, const struct sw_frag *q)
{
    struct gsel *s = (struct gsel *)ud; struct gtx *g = q->it ? glis_busca(s->l, q->f->node) : 0; if (!g) return 0;
    glis_norma(g, q->it); if (!s->p || (g->i & 0x7FFFFFFFu) < (s->p->i & 0x7FFFFFFFu)) s->p = g;
    if (!s->u || (g->i & 0x7FFFFFFFu) > (s->u->i & 0x7FFFFFFFu)) s->u = g;
    return 0;
}
/* doc->rsel -> lo que se pinta (sel_sn..sel_eo) y el cursor. Tras cada maquetacion y cada cambio de la seleccion */
void wl_sel_del_dom(struct wlay *L)
{
    struct wdoc *d = L ? L->d : 0; if (!d || !L->root) return;
    int habia = d->sel_on; struct wnode *sn = d->sel_sn, *en = d->sel_en; uint32_t so = d->sel_so, eo = d->sel_eo; L->cur_b = 0;
    if (!d->rsel_hay) { if (habia) { d->sel_on = 0; sw_apply(L); } return; }
    struct wnode *a = d->rsel.n[0], *b = d->rsel.n[1]; uint32_t ao = d->rsel.o[0], bo = d->rsel.o[1];
    if (a == b && ao == bo) {
        if (habia) { d->sel_on = 0; sw_apply(L); }
        struct gcur c; if (!anfitrion(a) || !gcursor(L, a, ao, &c) || !c.b) return;
        L->cur_b = c.b; L->cur_x = c.x - c.bx; L->cur_y = c.y - c.by; L->cur_h = c.h; L->cur_st = c.st; d->sel_gen++; return;
    }
    struct glis l = { 0, 0, 0 }; glis_junta(&l, a, ao, b, bo); glis_ordena(&l);
    struct gsel s = { &l, 0, 0 }; if (l.n) sw_walk(L, gsel_fn, &s);
    if (s.p) { d->sel_sn = s.p->n; d->sel_so = s.p->a; d->sel_en = s.u->n; d->sel_eo = s.u->b; d->sel_on = !(s.p == s.u && s.p->a >= s.p->b); } else d->sel_on = 0;
    if (l.v) kfree(l.v);
    if (d->sel_on != habia || (habia && (sn != d->sel_sn || en != d->sel_en || so != d->sel_so || eo != d->sel_eo)) || (d->sel_on && !(d->sel_sn->flags & WNF_SEL))) sw_apply(L);
}
/* el raton ha cambiado la seleccion (wl_sel): se apunta como posiciones del DOM. 1 si es otra */
struct gcru { struct wnode *n; uint32_t off, r; int hay; };
static int gcru_fn(void *ud, const struct sw_frag *q) { struct gcru *c = (struct gcru *)ud; if (q->f->node != c->n || !q->it) return 0; c->r = byte_a_u16(c->n->name, c->n->tlen, puesto_a_crudo(c->n->name, c->n->tlen, IT_T(q->it), IT_N(q->it), c->off, guarda_blancos(q->it->st))); c->hay = 1; return 1; }
static uint32_t cruda(struct wlay *L, struct wnode *n, uint32_t off) { struct gcru c = { n, off, 0, 0 }; sw_walk(L, gcru_fn, &c); return c.r; }
int wl_sel_al_dom(struct wlay *L)
{
    struct wdoc *d = L ? L->d : 0; if (!d) return 0;
    struct wrango v = d->rsel; int hay = d->rsel_hay, atras = d->rsel_atras;
    if (!d->sel_an) d->rsel_hay = 0;
    else if (!d->sel_on) { d->rsel.n[0] = d->rsel.n[1] = d->sel_an; d->rsel.o[0] = d->rsel.o[1] = cruda(L, d->sel_an, d->sel_ao); d->rsel_hay = 1; d->rsel_atras = 0; }
    else {
        d->rsel.n[0] = d->sel_sn; d->rsel.o[0] = cruda(L, d->sel_sn, d->sel_so); d->rsel.n[1] = d->sel_en; d->rsel.o[1] = cruda(L, d->sel_en, d->sel_eo); d->rsel_hay = 1;
        d->rsel_atras = !(d->sel_sn == d->sel_an && d->sel_so == d->sel_ao);
    }
    wd_rsel_viva(d);
    return hay != d->rsel_hay || atras != d->rsel_atras || (hay && memcmp(v.n, d->rsel.n, sizeof v.n)) || (hay && memcmp(v.o, d->rsel.o, sizeof v.o));
}
static void cursor_pinta(struct wpt *P, const struct wbox *b, int x, int y)
{
    struct wlay *L = P->L; if (L->cur_b != b || !L->caret_on || !L->focus || !L->d->rsel_hay) return;
    uint32_t c = L->cur_st && L->cur_st->color ? L->cur_st->color : 0xFF000000u;
    if (L->cur_st && L->cur_st->caret_hay) { if (!(L->cur_st->caret_c >> 24)) return; c = L->cur_st->caret_c; }      /* SOMA_1112 */
    fillr(P, x + L->cur_x, y + L->cur_y, 1, L->cur_h, c | 0xFF000000u);
}
