/* SOMA_988_DESPLAZA (incluido en web_layout.c): lo que se sale de cada caja, y desplazarla tambien a lo ancho (bloques de codigo, tablas, filas de tarjetas). */
static void sale_de(struct wlay *L, const struct wbox *c, int ox, int oy, int prof, int *mx, int *my)   /* hasta donde llega c, puesto en (ox, oy) */
{
    if (prof > 80 || web_stack_left() < 4000 || (c->flags & BF_FIXED)) return;
    const struct wstyle *s = c->st; int anon = (c->flags & BF_ANON) != 0; if (s && !anon && s->display == D_NONE) return;
    int x = ox + c->x + c->rdx, y = oy + c->y + c->rdy, w = c->w, h = c->h;
    if (s && !anon && s->tf_hay && !wl181_off()) { struct wmat m; if (wc_tf_matriz(s, w, h, 1, &m)) { struct wzona z = { x, y, x + w, y + h }; z = zona_mat(&z, &m, x, y, 0); if (z.x1 - 1 > *mx && w) *mx = z.x1 - 1; if (z.y1 - 1 > *my && h) *my = z.y1 - 1; return; } }
    if (w > 0 && h > 0) { if (x + w > *mx) *mx = x + w; if (y + h > *my) *my = y + h; }
    if (s && !anon && s->overflow_x && s->overflow_y) return;
    int ax = *mx, ay = *my;
    for (const struct wbox *q = c->first; q; q = q->next) if (!(q->flags & BF_ABS)) sale_de(L, q, x, y, prof + 1, mx, my);
    if (c->items) {
        for (int i = 0; i < c->nitems; i++) if ((c->items[i].type == II_ATOM || c->items[i].type == II_FLOAT) && c->items[i].box) sale_de(L, c->items[i].box, x, y, prof + 1, mx, my);
        for (int i = 0; i < c->nfrags; i++) { const struct wfrag *f = &c->frags[i]; if (f->len && x + f->x + f->w > *mx) *mx = x + f->x + f->w; if (f->len && y + f->y + f->dsc > *my) *my = y + f->y + f->dsc; }
    }
    for (const struct wbox *q = c->abs_chain; q; q = q->abs_next) sale_de(L, q, x, y, prof + 1, mx, my);
    if (s && !anon) { if (s->overflow_x) *mx = ax; if (s->overflow_y) *my = ay; }
}
/* tras maquetar: scw y sch de las cajas que recortan */
static void mide_desplaza(struct wlay *L, int otra)                      /* otra: ya se habia medido (SOMA_1034) */
{
    for (struct wbox *b = L->todas; b; b = b->sigb) {
        const struct wstyle *s = b->st; b->scw = 0; if (otra) b->sch = b->sch0; else b->sch0 = b->sch;
        if (!s || (b->flags & BF_ANON) || b->kind == BK_REPL || (!s->overflow_x && !s->overflow_y) || !b->node || b == L->root) continue;
        int x0 = b->bl + b->pl, y0 = b->bt + b->pt, mx = x0, my = y0;
        /* lo de dentro, con el relleno del final detras; lo que se sale de los hijos y lo absoluto, sin el */
        for (const struct wbox *q = b->first; q; q = q->next) if (!(q->flags & BF_ABS)) { int k = q->x + q->w + wmax(0, q->mr), v = q->y + q->h; if (q->w > 0 && k > mx) mx = k; if (q->h > 0 && v > my) my = v; }
        if (b->items) {
            for (int i = 0; i < b->nitems; i++) { const struct wbox *q = b->items[i].type == II_ATOM || b->items[i].type == II_FLOAT ? b->items[i].box : 0; if (q) { if (q->x + q->w + wmax(0, q->mr) > mx) mx = q->x + q->w + wmax(0, q->mr); } }
            for (int i = 0; i < b->nfrags; i++) if (b->frags[i].len && b->frags[i].x + b->frags[i].w > mx) mx = b->frags[i].x + b->frags[i].w;
        }
        mx += b->pr; if (my > y0 + b->sch) b->sch = my - y0;
        my = y0 + b->sch + b->pb;
        for (const struct wbox *q = b->first; q; q = q->next) if (!(q->flags & BF_ABS)) sale_de(L, q, 0, 0, 0, &mx, &my);
        if (b->items) for (int i = 0; i < b->nitems; i++) if ((b->items[i].type == II_ATOM || b->items[i].type == II_FLOAT) && b->items[i].box) sale_de(L, b->items[i].box, 0, 0, 0, &mx, &my);
        for (const struct wbox *q = b->abs_chain; q; q = q->abs_next) sale_de(L, q, 0, 0, 0, &mx, &my);
        b->scw = mx - b->bl; if (my - b->bt > b->sch + b->pt + b->pb) b->sch = my - b->bt - b->pt - b->pb;
    }
}
static int box_scrollx_max(const struct wbox *b)
{
    const struct wstyle *s = b->st; if (!s || (b->flags & BF_ANON) || b->kind == BK_REPL || !s->overflow_x || !b->node || wl181_off()) return 0;
    int m = b->scw - (b->w - b->bl - b->br); return m > 0 ? m : 0;
}
static int box_scrollx(const struct wbox *b) { int m = box_scrollx_max(b); if (m <= 0) return 0; int v = b->node->scx; return v < 0 ? 0 : v > m ? m : v; }
/* pegajosos a lo ancho (la primera columna de una tabla): solo dentro de una caja que se desplaza; xi, xf: lo que se ve de ella */
static int sticky_dx(const struct wbox *b, int x, int xi, int xf)
{
    const struct wstyle *s = b->st; if (!s || s->position != P_STICKY || (b->flags & BF_ANON) || xf <= xi || wl181_off()) return 0;
    int d = 0, a = xf - xi; if (s->right.kind == LK_VAL) { d = xf - lenv(&s->right, a, 0) - (x + b->w); if (d > 0) d = 0; }
    if (s->left.kind == LK_VAL) { int q = xi + lenv(&s->left, a, 0) - x; if (q > 0) d = q; }
    const struct wbox *p = b->parent; if (!p || !d) return d;
    if (p->kind == BK_TROW) { return d; }                                  /* una celda: la fila mide lo que la tabla */
    int ox = x - b->x - b->rdx, m = box_scrollx_max(p), hay = ox + p->w - p->pr - p->br + m - b->mr - (x + b->w), ini = ox + p->bl + p->pl + b->ml - x;
    if (d > 0 && hay < d) d = hay > 0 ? hay : 0;
    if (d < 0 && ini > d) d = ini < 0 ? ini : 0;
    return d;
}
static const struct wcss *s_bcss;                                       /* SOMA_990: para ::-webkit-scrollbar */
static int barra_se_ve(const struct wbox *b, int eje) { const struct wstyle *s = b->st, *k = wc_parte(s_bcss, s, PT_BARRA); if (k && (k->display == D_NONE || ((eje ? k->height : k->width).kind == LK_VAL && !(eje ? k->height : k->width).px && !(eje ? k->height : k->width).pct))) return 0; return !s->sin_barra && (eje ? box_scrollx_max(b) > 0 && s->overflow_x == 2 : box_scroll_max(b) > 0 && s->overflow_y == 2); }
/* la barra de b: el sitio del boton en su eje (0: a lo alto), contado desde el borde de dentro */
static void barra_mide(const struct wbox *b, int eje, int *largo, int *boton, int *en)
{
    int m = eje ? box_scrollx_max(b) : box_scroll_max(b), v = eje ? box_scrollx(b) : box_scroll(b), l = eje ? b->w - b->bl - b->br : b->h - b->bt - b->bb;
    if (barra_se_ve(b, !eje)) l -= 7;                                        /* la esquina */
    int q = wmax(18, (int)((int64_t)l * l / wmax(1, l + m))); if (q > l) q = l;
    *largo = l; *boton = q; *en = m > 0 ? (int)((int64_t)(l - q) * v / m) : 0;
}
static void barras_pinta(struct wpt *P, const struct wbox *b, int x, int y)
{
    s_bcss = P->L->css; const struct wstyle *k = wc_parte(s_bcss, b->st, PT_BARRA_B); int l, q, e, c = b->st->barra_c ? (int)b->st->barra_c : k && k->bg_color >> 24 ? (int)k->bg_color : 0x66808080;
    for (int eje = 0; eje < 2; eje++) if (barra_se_ve(b, eje)) {
        barra_mide(b, eje, &l, &q, &e); int g = b->st->barra_fina ? 3 : 5;
        if (eje) rrect(P, x + b->bl + e + 1, y + b->h - b->bb - g - 2, q - 2, g, g / 2, (uint32_t)c); else rrect(P, x + b->w - b->br - g - 2, y + b->bt + e + 1, g, q - 2, g / 2, (uint32_t)c);
    }
}
/* hay una barra bajo el punto (de la pagina)? Da su caja; *eje, y *toma: por donde se coge el boton (-1: fuera del boton) */
struct wnode *wl_barra_en(struct wlay *L, int px, int py, int *eje, int *toma)
{
    s_bcss = L->css; struct wbox *b = 0; struct wnode *n = wl_hit(L, px, py, 0, &b); while (n && (n->type != WN_ELEM || !n->box)) n = n->parent;
    if (!b && n) b = n->box;
    for (int g = 0; b && b != L->root && g < 100; g++, b = (b->flags & BF_ABS) && b->abs_cb ? b->abs_cb : b->parent) for (int k = 0; k < 2; k++) if (b->st && !(b->flags & BF_ANON) && b->node && barra_se_ve(b, k)) {
        int x, y, fijo = 0, l, q, e; caja_pos(L, b, L->scroll_y, &x, &y, &fijo, 0); if (fijo) { x += L->scroll_x; y += L->scroll_y; }
        int d = k ? y + b->h - b->bb - 1 - py : x + b->w - b->br - 1 - px, v = k ? px - x - b->bl : py - y - b->bt; if (d < 0 || d > 9) continue;
        barra_mide(b, k, &l, &q, &e); if (v < 0 || v >= l) continue;
        *eje = k; *toma = v >= e && v < e + q ? v - e : -1; return b->node;
    }
    return 0;
}
/* el boton cogido por toma llega al punto. 1 = se ha movido */
int wl_barra_lleva(struct wlay *L, struct wnode *n, int eje, int toma, int px, int py)
{
    struct wbox *b = n && (n->flags & WNF_INDOC) ? n->box : 0; if (!b) return 0;
    int x, y, fijo = 0, l, q, e; caja_pos(L, b, L->scroll_y, &x, &y, &fijo, 0); if (fijo) { x += L->scroll_x; y += L->scroll_y; }
    barra_mide(b, eje, &l, &q, &e); if (toma < 0) toma = q / 2;
    int m = eje ? box_scrollx_max(b) : box_scroll_max(b), v = (eje ? px - x - b->bl : py - y - b->bt) - toma, nv = l > q ? (int)((int64_t)v * m / (l - q)) : 0; nv = wclamp(nv, 0, m);
    int32_t *t = eje ? &n->scx : &n->scy; if (*t == nv) return 0;
    *t = nv; if (b->st->snap_t & 3) wl_rodando(n, eje, nv); L->inner_gen++; wd_rodo(L->d, n); return 1;
}
/* donde se para una caja con scroll-snap: el punto de enganche mas cercano a v hacia donde se iba (dir) */
/* SOMA_1124: quien: el elemento que se queda enganchado; busca: el de antes, y en cuanto esta ahora. Se compara el puntero, no se mira dentro */
struct enga { const struct wnode *quien, *busca; int en; };
static void engancha(struct wlay *L, const struct wbox *b, const struct wbox *c, int ox, int oy, int eje, int prof, int v, int dir, int m, int *mejor, struct enga *E)
{
    for (; c; c = c->next) {
        if ((c->flags & BF_ABS) || prof > 12) continue;
        const struct wstyle *s = c->st; int x = ox + c->x + c->rdx, y = oy + c->y + c->rdy, al = s && !(c->flags & BF_ANON) ? s->snap_al >> (eje ? 0 : 2) & 3 : 0;
        if (al) {
            int vis = eje ? b->w - b->bl - b->br : b->h - b->bt - b->bb, p = eje ? x - b->bl : y - b->bt, t = eje ? c->w : c->h, a0 = lenv(eje ? &b->st->snap_pl : &b->st->snap_pt, vis, 0), k = al == 1 ? p - a0 : al == 2 ? p + t / 2 - vis / 2 : p + t - vis; k = wclamp(k, 0, m); if (E->busca && c->node == E->busca) E->en = k;
            int d = k > v ? k - v : v - k, w = *mejor > v ? *mejor - v : v - *mejor; if (*mejor < 0 || (dir && (dir > 0) != (*mejor > v) && *mejor != v && (dir > 0) == (k >= v)) || (d < w && !(dir && k != v && (dir > 0) != (k > v) && (dir > 0) == (*mejor >= v)))) { *mejor = k; E->quien = c->node; }
        }
        if (!(s && !(c->flags & BF_ANON) && (s->overflow_x == 2 || s->overflow_y == 2))) engancha(L, b, c->first, x, y, eje, prof + 1, v, dir, m, mejor, E);
    }
}
static struct { const struct wnode *n, *q; int v, eje; } s_enga[64]; static uint32_t s_enga_k;      /* donde se paro cada una */
static void enga_apunta(const struct wnode *n, int eje, int v, const struct wnode *q)
{
    int i = 0; while (i < 64 && !(s_enga[i].n == n && s_enga[i].eje == eje)) i++;
    if (i == 64) i = (int)(s_enga_k++ & 63);
    s_enga[i].n = n; s_enga[i].eje = eje; s_enga[i].v = v; s_enga[i].q = q;
}
static const struct wnode *enga_de(const struct wnode *n, int eje, int v) { for (int i = 0; i < 64; i++) if (s_enga[i].n == n && s_enga[i].eje == eje && s_enga[i].v == v) return s_enga[i].q; return 0; }
#define ENGA_ANDA ((const struct wnode *)1)                              /* va de camino (una animacion, la barra cogida): no se toca */
void wl_rodando(struct wnode *n, int eje, int v) { enga_apunta(n, eje, v, ENGA_ANDA); }
int wl_engancha(struct wlay *L, struct wnode *n, int eje, int v, int dir)
{
    struct wbox *b = n && (n->flags & WNF_INDOC) ? n->box : 0; if (!b || !b->st || !(b->st->snap_t & (eje ? 1 : 2))) return v;
    int m = eje ? box_scrollx_max(b) : box_scroll_max(b), mejor = -1; struct enga E = { 0, 0, -1 }; engancha(L, b, b->first, 0, 0, eje, 0, v, dir, m, &mejor, &E); if (mejor < 0) return v;
    if (!(b->st->snap_t & 4)) { int vis = eje ? b->w : b->h, d = mejor > v ? mejor - v : v - mejor; if (d > vis / 3) return v; }   /* proximity */
    enga_apunta(n, eje, mejor, E.quien); return mejor;
}
/* SOMA_1124: despues de maquetar, cada caja con scroll-snap sigue parada en lo mismo: en su elemento, que ha podido moverse, o en el mas cercano. ine.es coloca su
 * carrusel antes de que tenga su ancho y se quedaba a medio camino */
int wl_reengancha(struct wlay *L, struct wnode *n)
{
    struct wbox *b = n->box; int hay = 0; if (!b || !b->st) return 0;
    for (int eje = 0; eje < 2; eje++) if ((b->st->snap_t & (eje ? 1 : 2)) && (eje ? b->st->overflow_x : b->st->overflow_y)) {
        int m = eje ? box_scrollx_max(b) : box_scroll_max(b), v = eje ? box_scrollx(b) : box_scroll(b), nv, mejor = -1; struct enga E = { 0, enga_de(n, eje, v), -1 };
        if (E.busca == ENGA_ANDA) continue;
        if (E.busca) engancha(L, b, b->first, 0, 0, eje, 0, v, 0, m, &mejor, &E);
        if (E.en >= 0) { nv = E.en; enga_apunta(n, eje, nv, E.busca); } else nv = wl_engancha(L, n, eje, v, 0);
        if (nv != v) { if (eje) n->scx = nv; else n->scy = nv; L->inner_gen++; wd_rodo(L->d, n); hay = 1; }
    }
    return hay;
}
