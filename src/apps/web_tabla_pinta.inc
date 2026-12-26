/* SOMA_1126_TABLAS: pintar los bordes de dos tonos o dos rayas, los bordes juntos y los fondos de las filas y columnas de una tabla. Lo incluye web_layout.c. */
/* el tono de sombra de groove, ridge, inset y outset, y el de luz, como los de Chrome: el mayor de los tres colores, un 33 % menos o mas; uno casi negro se aclara antes, y
 * uno muy claro no se aclara mas */
static uint32_t borde_mueve(uint32_t c, int mas)
{
    int v[3] = { (int)(c >> 16 & 255), (int)(c >> 8 & 255), (int)(c & 255) }, mx = wmax(v[0], wmax(v[1], v[2])); if (!mx) return mas ? (c & 0xFF000000u) | 0x545454u : c;
    int q = wclamp(mx * 100 + (mas ? 33 : -33) * 255, 0, 25500); for (int i = 0; i < 3; i++) v[i] = wmin(255, (v[i] * q + mx * 50) / (mx * 100));
    return (c & 0xFF000000u) | (uint32_t)v[0] << 16 | (uint32_t)v[1] << 8 | (uint32_t)v[2];
}
static uint32_t tono_borde(uint32_t c, int oscuro)
{
    int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255); int64_t luz = (2126LL * r * r + 7152LL * g * g + 722LL * b * b) / 65025;      /* de 0 a 10000 */
    if (luz < 140) return oscuro ? borde_mueve(c, 1) : borde_mueve(borde_mueve(c, 1), 1);
    return oscuro ? (c & 0xFFFFFF) == 0xFFFFFF ? (c & 0xFF000000u) | 0xABABABu : borde_mueve(c, 0) : luz > 5500 ? c : borde_mueve(c, 1);
}
/* double: dos rayas de un tercio; groove y ridge: dos mitades de tonos cambiados; inset y outset: un tono por lado. Dos anillos, uno dentro del otro */
static void borde_doble(struct wpt *P, int x, int y, const struct wesq *e, const int g[4], const uint32_t c[4], const uint8_t est[4], const uint8_t estilo[4])
{
    int g1[4], g2[4], me[4], hay = 0; uint32_t c1[4], c2[4];
    for (int i = 0; i < 4; i++) {
        int b = estilo[i], ari = i == 0 || i == 3; g1[i] = g[i]; g2[i] = 0; c1[i] = c2[i] = c[i];
        if (b == BE_DOBLE && g[i] >= 3) g1[i] = g2[i] = (g[i] + 1) / 3;
        else if (b == BE_HUNDIDO || b == BE_SALIDO) c1[i] = tono_borde(c[i], ari == (b == BE_HUNDIDO));
        else if ((b == BE_SURCO || b == BE_CRESTA) && g[i] > 1) { c1[i] = tono_borde(c[i], ari == (b == BE_SURCO)); c2[i] = tono_borde(c[i], ari != (b == BE_SURCO)); g2[i] = g[i] / 2; g1[i] = g[i] - g2[i]; }
        me[i] = g[i] - g2[i]; hay |= g2[i];
    }
    anillo(P, x, y, e, g1, c1, est); if (!hay) return;
    struct wesq d = *e; esq_mete(&d, me[0], me[1], me[2], me[3]); if (d.w > 0 && d.h > 0) anillo(P, x + me[3], y + me[0], &d, g2, c2, est);
}
/* ---------------- los bordes juntos */
static void tj_raya(struct wpt *P, int x, int y, int w, int h, int vert, const struct wraya *e, int alpha)
{
    const struct wstyle *s = e->n ? e->n->st : 0; if (!s || w <= 0 || h <= 0) return;
    int est = s->border_style[e->lado], g = vert ? w : h; uint32_t c = mul_alpha(s->border_color[e->lado] == 1 ? s->color : s->border_color[e->lado], alpha);
    if (x >= P->cx1 || y >= P->cy1 || x + w <= P->cx0 || y + h <= P->cy0) return;
    if (est == 2 || est == 3) borde_recto(P, x, y, w, h, vert, est, c);
    else if (est == BE_DOBLE && g >= 3) { int t = (g + 1) / 3; fillr(P, x, y, vert ? t : w, vert ? h : t, c); if (vert) fillr(P, x + w - t, y, t, h, c); else fillr(P, x, y + h - t, w, t, c); }
    else if (est >= BE_SURCO && est <= BE_SALIDO && g > 1) {                      /* juntos, inset es como ridge y outset como groove */
        int cresta = est == BE_CRESTA || est == BE_HUNDIDO, a = (g + 1) / 2; uint32_t c1 = tono_borde(c, !cresta), c2 = tono_borde(c, cresta);
        fillr(P, x, y, vert ? a : w, vert ? h : a, c1); fillr(P, vert ? x + a : x, vert ? y : y + a, vert ? w - a : w, vert ? h : h - a, c2);
    } else fillr(P, x, y, w, h, c);
}
static int tj_misma(const struct wraya *a, const struct wraya *b)
{
    if (a->w != b->w || !a->n || !b->n) return 0;
    if (a->n == b->n && a->lado == b->lado) return 1;
    const struct wstyle *s = a->n->st, *t = b->n->st; return s && t && s->border_style[a->lado] == t->border_style[b->lado] && (s->border_color[a->lado] == 1 ? s->color : s->border_color[a->lado]) == (t->border_color[b->lado] == 1 ? t->color : t->border_color[b->lado]);
}
/* en el cruce de la fila r y la columna c, lo mas ancho de las rayas verticales (o de las horizontales) */
static int tj_cruce(const struct wtj *t, int r, int c, int vert)
{
    int m = 0;
    if (vert) { if (r > 0) m = t->v[(r - 1) * (t->nc + 1) + c].w; if (r < t->nr) m = wmax(m, t->v[r * (t->nc + 1) + c].w); }
    else { if (c > 0) m = t->h[r * t->nc + c - 1].w; if (c < t->nc) m = wmax(m, t->h[r * t->nc + c].w); }
    return m;
}
/* cada raya va centrada en la suya de la rejilla; en un cruce sigue la mas ancha y las otras se quedan en su orilla. Las seguidas e iguales, de una vez */
static void tj_pinta(struct wpt *P, struct wbox *b, int x, int y, int alpha)
{
    const struct wtj *t = b->tj; if (!t->cabe || t->vez != *t->pasada) return;
    int nc = t->nc, nr = t->nr;
    for (int c = 0; c <= nc; c++) for (int r = 0, k; r < nr; r = k) {
        const struct wraya *e = &t->v[r * (nc + 1) + c]; k = r + 1; if (!e->w) continue;
        while (k < nr && tj_misma(e, &t->v[k * (nc + 1) + c]) && tj_cruce(t, k, c, 0) < e->w) k++;
        int a = tj_cruce(t, r, c, 0), z = tj_cruce(t, k, c, 0), y0 = t->y[r] + (a < e->w ? -(a / 2) : (a + 1) / 2), y1 = t->y[k] + (z < e->w ? (z + 1) / 2 : -(z / 2));
        tj_raya(P, x + t->x[c] - e->w / 2, y + y0, e->w, y1 - y0, 1, e, alpha);
    }
    for (int r = 0; r <= nr; r++) for (int c = 0, k; c < nc; c = k) {
        const struct wraya *e = &t->h[r * nc + c]; k = c + 1; if (!e->w) continue;
        while (k < nc && tj_misma(e, &t->h[r * nc + k]) && tj_cruce(t, r, k, 1) <= e->w) k++;
        int a = tj_cruce(t, r, c, 1), z = tj_cruce(t, r, k, 1), x0 = t->x[c] + (a <= e->w ? -(a / 2) : (a + 1) / 2), x1 = t->x[k] + (z <= e->w ? (z + 1) / 2 : -(z / 2));
        tj_raya(P, x + x0, y + t->y[r] - e->w / 2, x1 - x0, e->w, 0, e, alpha);
    }
}
/* ---------------- los fondos de columnas, grupos y filas, detras de cada celda */
static void tabla_fondo(struct wpt *P, const struct wstyle *s, struct wnode *n, int x, int y, int w, int h, const int z[4], int alpha)      /* s sobre x, y, w, h; se ve en la celda z */
{
    if (!s->fon && !s->bg_image) { if (s->bg_color >> 24) fillr(P, z[0], z[1], z[2], z[3], mul_alpha(s->bg_color, alpha)); return; }
    static struct wbox f; memset(&f, 0, sizeof f); f.st = s; f.node = n; f.w = w; f.h = h; f.kind = BK_BLOCK;
    struct wpt Q = *P; clip_isect(&Q, z[0], z[1], z[2], z[3]); if (Q.cx0 < Q.cx1 && Q.cy0 < Q.cy1) { clip_apply(&Q); pinta_fondo(&Q, &f, x, y, w, h, alpha); } clip_apply(P);
}
#define TF_HAY(s) ((s) && ((s)->bg_color >> 24 || (s)->fon || (s)->bg_image))
static void tabla_fondos(struct wpt *P, struct wbox *f, int x, int y, int alpha)
{
    const struct wbox *b = f->parent; const struct wtj *t = b ? b->tj : 0; struct wnode *g = grupo_de_fila(f); const struct wstyle *gs = g ? g->st : 0, *s = f->st; int cols = 0;
    if (t) for (int i = 0; i < t->ncu; i++) if ((t->cu[i].col && TF_HAY(t->cu[i].col->st)) || (t->cu[i].grupo && TF_HAY(t->cu[i].grupo->st))) cols = 1;
    if (!cols && !TF_HAY(gs) && !TF_HAY(s)) return;
    int gy = y, gh = f->h; if (TF_HAY(gs) && (gs->fon || gs->bg_image)) { int y0 = f->y, y1 = f->y + f->h; for (const struct wbox *q = b->first; q; q = q->next) if (q->kind == BK_TROW && grupo_de_fila(q) == g) { y0 = wmin(y0, q->y); y1 = wmax(y1, q->y + q->h); } gy = y + y0 - f->y; gh = y1 - y0; }
    for (struct wbox *c = f->first; c; c = c->next) {
        if ((c->flags & BF_ABS) || c->tab_sub != TS_CELL) continue;
        const int z[4] = { x + c->x, y + c->y, c->w, c->h };
        if (z[1] >= P->cy1 || z[1] + z[3] <= P->cy0) continue;
        if (cols && c->col < t->ncu && c->col < t->nc) {
            int tx = x - f->x, ty = y - f->y, i = c->col, sp = tbl_spacing(b), alto = t->y[t->nr] - t->y[0] - sp, a = i, k = i; const struct wcolu *q = &t->cu[i];
            if (q->grupo && TF_HAY(q->grupo->st)) { while (a > 0 && t->cu[a - 1].grupo == q->grupo) a--; while (k + 1 < t->ncu && k + 1 < t->nc && t->cu[k + 1].grupo == q->grupo) k++; tabla_fondo(P, q->grupo->st, q->grupo, tx + t->x[a], ty + t->y[0], t->x[k + 1] - t->x[a] - sp, alto, z, alpha); }
            if (q->col && TF_HAY(q->col->st)) tabla_fondo(P, q->col->st, q->col, tx + t->x[i], ty + t->y[0], t->x[i + 1] - t->x[i] - sp, alto, z, alpha);
        }
        if (TF_HAY(gs)) tabla_fondo(P, gs, g, x, gy, f->w, gh, z, alpha);
        if (TF_HAY(s)) tabla_fondo(P, s, f->node, x, y, f->w, wmax(f->h, c->h), z, alpha);
    }
}
