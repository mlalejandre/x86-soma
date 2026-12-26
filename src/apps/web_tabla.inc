/* SOMA_1126_TABLAS: lo que en una tabla no es de una celda. Lo incluye web_layout.c.
 * - bordes juntos (border-collapse: collapse, CSS 2 17.6.2): cada raya de la rejilla la ganan la celda, la fila, el grupo de filas, la columna, el grupo de columnas o la tabla:
 *   la mas ancha; a igual ancho, la del estilo que mas se ve; a igual estilo, la de dentro. Antes solo contaban los bordes de las celdas, y un "tr { border-bottom }" no se veia
 * - <col> y <colgroup>: el ancho, el fondo y los bordes de sus columnas
 * - el fondo de las filas y de sus grupos se pinta en sus celdas (en el hueco entre ellas se ve el de la tabla), y puede ser una imagen o un degradado */
struct wraya { struct wnode *n; int16_t w; uint8_t lado, fijo; };       /* de quien es (el estilo se mira al pintar), cuanto mide; fijo: por aqui no pasa (dentro de una celda, o hidden) */
struct wcolu { struct wnode *col, *grupo; };
struct wtj {
    const uint32_t *pasada; uint32_t vez;                               /* con que pasada de la maquetacion se hizo */
    int nr, nc, ncu, lado[4];                                           /* filas, columnas, las que tienen <col>, y lo que le toca a la tabla de cada lado */
    int cabe; struct wraya *h, *v;                                      /* h: (nr + 1) x nc; v: nr x (nc + 1) */
    int32_t *x, *y;                                                     /* donde ha quedado cada raya, respecto a la tabla */
    struct wcolu cu[MAXCOLS];
};
static int estilo_de_borde(const struct wstyle *s, int i) { return s->border_style[i] && s->border_style[i] != BE_OCULTO ? s->border_w[i] : 0; }
static int tj_rango(int est) { static const uint8_t R[] = { 0, 7, 6, 5, 7, 7, 8, 1, 4, 2, 3 }; return est < (int)sizeof R ? R[est] : 0; }
static void tj_pon(struct wraya *e, struct wnode *n, const struct wstyle *s, int lado)
{
    if (e->fijo) return;
    int est = s->border_style[lado], w = estilo_de_borde(s, lado); if (est == BE_OCULTO) { e->fijo = 1; e->w = 0; e->n = 0; return; }
    if (!w || w < e->w || (w == e->w && e->n && e->n->st && tj_rango(est) <= tj_rango(e->n->st->border_style[e->lado]))) return;
    e->n = n; e->w = (int16_t)w; e->lado = (uint8_t)lado;
}
/* las cuatro rayas de un trozo de la rejilla: filas r0..r1-1, columnas c0..c1-1 */
static void tj_marco(struct wtj *t, int r0, int r1, int c0, int c1, struct wnode *n, const struct wstyle *s)
{
    int hay = 0; for (int i = 0; i < 4; i++) hay |= s->border_style[i]; if (!hay || !n || r1 <= r0 || c1 <= c0) return;
    for (int c = c0; c < c1; c++) { tj_pon(&t->h[r0 * t->nc + c], n, s, 0); tj_pon(&t->h[r1 * t->nc + c], n, s, 2); }
    for (int r = r0; r < r1; r++) { tj_pon(&t->v[r * (t->nc + 1) + c0], n, s, 3); tj_pon(&t->v[r * (t->nc + 1) + c1], n, s, 1); }
}
static void tj_col(struct wtj *t, struct wnode *col, struct wnode *g)
{
    const char *v = wd_attr(col ? col : g, "span"); int k = v ? wclamp(wu_atoi(v), 1, MAXCOLS) : 1;
    while (k-- > 0 && t->ncu < MAXCOLS) { t->cu[t->ncu].col = col; t->cu[t->ncu++].grupo = g; }
}
static void tj_columnas(struct wtj *t, const struct wnode *n)
{
    t->ncu = 0; if (!n) return;
    for (struct wnode *c = n->first; c; c = c->next) {
        if (c->type != WN_ELEM) continue;
        if (c->tag == WT_COL) tj_col(t, c, 0);
        else if (c->tag == WT_COLGROUP) { int hay = 0; for (struct wnode *k = c->first; k; k = k->next) if (k->type == WN_ELEM && k->tag == WT_COL) { hay = 1; tj_col(t, k, c); } if (!hay) tj_col(t, 0, c); }
        else if (c->tag == WT_TR || c->tag == WT_TBODY || c->tag == WT_THEAD || c->tag == WT_TFOOT) break;
    }
}
/* en que columna y en que fila cae cada celda; devuelve cuantas columnas hay */
static int tabla_sitios(struct wbox *t)
{
    int occ[MAXCOLS]; memset(occ, 0, sizeof occ); int ncols = 0, rowi = 0;
    for (struct wbox *r = t->first; r; r = r->next) {
        if (r->kind != BK_TROW) continue;
        int col = 0;
        for (struct wbox *c = r->first; c; c = c->next) {
            while (col < MAXCOLS && occ[col] > 0) col++;
            if (col >= MAXCOLS) { c->col = MAXCOLS; c->row = rowi; continue; }
            c->col = col; c->row = rowi;
            for (int k = 0; k < c->colspan && col + k < MAXCOLS; k++) occ[col + k] = c->rowspan;
            col += c->colspan; if (col > ncols) ncols = col;
        }
        for (int i = 0; i < MAXCOLS; i++) if (occ[i] > 0) occ[i]--;
        rowi++;
    }
    return wmin(ncols, MAXCOLS);
}
static struct wnode *grupo_de_fila(const struct wbox *r) { struct wnode *p = r->node && !(r->flags & BF_ANON) ? r->node->parent : 0; return p && p->st && p->st->display == D_TABLE_GROUP ? p : 0; }
/* al hacer las cajas de la tabla: sitio para la rejilla */
static void tj_nueva(struct wlay *L, struct wbox *b)
{
    b->tj = 0; int junta = b->st && b->st->border_collapse, nr = 0; struct wnode *n = b->node && !(b->flags & BF_ANON) ? b->node : 0, *k = n ? n->first : 0;
    while (k && (k->type != WN_ELEM || k->tag == WT_CAPTION)) k = k->next;
    if (!junta && !(k && (k->tag == WT_COL || k->tag == WT_COLGROUP))) return;
    struct wtj *t = (struct wtj *)wa_zalloc(&L->ar, sizeof *t); if (!t) return;
    tj_columnas(t, n); t->nc = tabla_sitios(b); for (struct wbox *r = b->first; r; r = r->next) if (r->kind == BK_TROW) nr++;
    t->nr = nr; t->pasada = &L->pasada; b->tj = t; t->cabe = junta && t->nc > 0 && nr > 0 && (int64_t)nr * t->nc < 400000;
    t->x = (int32_t *)wa_zalloc(&L->ar, sizeof(int32_t) * (size_t)(t->nc + nr + 2)); if (!t->x) { t->cabe = 0; b->tj = 0; return; }
    t->y = t->x + t->nc + 1;
    if (t->cabe) { size_t nh = (size_t)(nr + 1) * t->nc, nv = (size_t)nr * (t->nc + 1); t->h = (struct wraya *)wa_alloc(&L->ar, sizeof(struct wraya) * (nh + nv)); if (!t->h) t->cabe = 0; else t->v = t->h + nh; }
}
/* quien gana cada raya */
static struct wtj *tj_de(struct wbox *b)
{
    struct wtj *t = b->tj; if (!t || !t->cabe) return 0;
    if (t->vez == *t->pasada) return t;
    t->vez = *t->pasada; memset(t->h, 0, sizeof(struct wraya) * ((size_t)(t->nr + 1) * t->nc + (size_t)t->nr * (t->nc + 1)));
    int r = 0, nc = t->nc, nr = t->nr;
    for (struct wbox *f = b->first; f; f = f->next) if (f->kind == BK_TROW) {
        for (struct wbox *c = f->first; c; c = c->next) {
            if (c->col >= nc) continue;
            int r1 = wmin(nr, r + c->rowspan), c1 = wmin(nc, c->col + c->colspan);
            for (int i = r + 1; i < r1; i++) for (int k = c->col; k < c1; k++) t->h[i * nc + k].fijo = 1;
            for (int i = r; i < r1; i++) for (int k = c->col + 1; k < c1; k++) t->v[i * (nc + 1) + k].fijo = 1;
            if (!(c->flags & BF_ANON) && c->st) tj_marco(t, r, r1, c->col, c1, c->node, c->st);
        }
        r++;
    }
    r = 0; for (struct wbox *f = b->first; f; f = f->next) if (f->kind == BK_TROW) { if (!(f->flags & BF_ANON) && f->st) tj_marco(t, r, r + 1, 0, nc, f->node, f->st); r++; }
    struct wnode *g = 0; int g0 = 0; r = 0;
    for (struct wbox *f = b->first; f; f = f->next) if (f->kind == BK_TROW) { struct wnode *q = grupo_de_fila(f); if (q != g) { if (g) tj_marco(t, g0, r, 0, nc, g, g->st); g = q; g0 = r; } r++; }
    if (g) tj_marco(t, g0, r, 0, nc, g, g->st);
    for (int i = 0; i < t->ncu && i < nc; i++) if (t->cu[i].col && t->cu[i].col->st) tj_marco(t, 0, nr, i, i + 1, t->cu[i].col, t->cu[i].col->st);
    for (int i = 0, j; i < t->ncu && i < nc; i = j) { for (j = i + 1; j < t->ncu && j < nc && t->cu[j].grupo == t->cu[i].grupo; j++) { } if (t->cu[i].grupo && t->cu[i].grupo->st) tj_marco(t, 0, nr, i, j, t->cu[i].grupo, t->cu[i].grupo->st); }
    tj_marco(t, 0, nr, 0, nc, b->node, b->st);
    int m[4] = { 0, 0, 0, 0 }; for (int c = 0; c < nc; c++) { m[0] = wmax(m[0], t->h[c].w); m[2] = wmax(m[2], t->h[nr * nc + c].w); }
    for (int i = 0; i < nr; i++) { m[3] = wmax(m[3], t->v[i * (nc + 1)].w); m[1] = wmax(m[1], t->v[i * (nc + 1) + nc].w); }
    t->lado[0] = m[0] / 2; t->lado[3] = m[3] / 2; t->lado[1] = (m[1] + 1) / 2; t->lado[2] = (m[2] + 1) / 2;      /* una raya impar cae medio punto mas a la derecha y mas abajo */
    return t;
}
/* lo que le toca de sus cuatro rayas a la celda c de la tabla b */
static void tj_celda(struct wtj *t, struct wbox *c)
{
    int nc = t->nc, r1 = wmin(t->nr, c->row + c->rowspan), c1 = wmin(nc, c->col + c->colspan); c->bt = c->br = c->bb = c->bl = 0; if (c->col >= nc || c->row >= t->nr) return;
    for (int k = c->col; k < c1; k++) { c->bt = wmax(c->bt, (t->h[c->row * nc + k].w + 1) / 2); c->bb = wmax(c->bb, t->h[r1 * nc + k].w / 2); }
    for (int r = c->row; r < r1; r++) { c->bl = wmax(c->bl, (t->v[r * (nc + 1) + c->col].w + 1) / 2); c->br = wmax(c->br, t->v[r * (nc + 1) + c1].w / 2); }
}
/* el ancho que dice <col> (o su <colgroup>) para la columna i; 0 = ninguno */
static const struct wlen *tj_ancho(const struct wtj *t, int i)
{
    if (i >= t->ncu) return 0;
    const struct wnode *q[2] = { t->cu[i].col, t->cu[i].grupo }; for (int k = 0; k < 2; k++) if (q[k] && q[k]->st && q[k]->st->width.kind == LK_VAL && (q[k]->st->width.px > 0 || q[k]->st->width.pct > 0)) return &q[k]->st->width;
    return 0;
}
