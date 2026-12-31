/* SOMA_978_ORDEN: que se pinta encima de que. Incluido en web_layout.c.
 * Los contextos de apilamiento de CSS (CSS 2.1, apendice E): cada elemento posicionado, con opacidad, girado... (una "capa") no se pinta con su
 * padre sino cuando le toca en su contexto: los z-index negativos, lo que va en el flujo, los de cero en el orden del documento y los positivos.
 * Las cajas de una capa se sacan de la lista de su contexto; al recorrer el flujo se saltan (b->ci). El clic mira lo mismo al reves.
 * Encima de todo, en el orden en que se abrieron, los popover y los <dialog> modales (d->sup). */
static int en_sup(const struct wdoc *d, const struct wnode *n) { if (n && ((n->f2 & (F2_POP | F2_MODAL)) || (n->f3 & F3_LLENA))) for (int i = 0; i < d->nsup; i++) if (d->sup[i] == n) return i + 1; return 0; }
static int es_contexto(const struct wbox *b)
{
    const struct wstyle *s = b->st; if (s->position == P_FIXED || s->position == P_STICKY || s->opacity < 255 || s->capa || s->tf_hay || s->aisla) return 1;
    return s->z_hay && (s->position != P_STATIC || (b->parent && (b->parent->kind == BK_FLEX || b->parent->kind == BK_GRID)));
}
/* es el contenedor de los fijos y absolutos de dentro */
static int atrapa(const struct wstyle *s) { return s->tf_hay || (s->aisla & AISLA_ATRAPA); }
struct wcapa { struct wbox *b; int32_t pa, z, d; uint8_t ctx, mal; };
static void orden_haz(struct wlay *L)
{
    if (L->ord_ok && L->ord_est == wc_est_gen) return;
    int n = 0, m; L->ord_ok = 1; L->ord_est = wc_est_gen; L->nord = 0;
    for (struct wbox *b = L->todas; b; b = b->sigb) {
        if (b->st && b->st->mezcla && b->node) for (struct wnode *q = b->node->parent; q && !(q->f3 & F3_MEZ); q = q->parent) q->f3 |= F3_MEZ;      /* SOMA_1107: quien tiene dentro algo con mix-blend-mode (paint_ais) */
        b->ci = b->ln = 0; if (b == L->root) { b->ci = ++n; continue; }
        if (!b->st || (b->flags & BF_ANON) || !b->node || b->node->box != b) continue;
        if ((b->flags & (BF_ABS | BF_FIXED)) || b->st->position != P_STATIC || es_contexto(b) || en_sup(L->d, b->node)) b->ci = ++n;
    }
    if (n > L->ordcap) {
        if (L->ord) kfree(L->ord);
        if (L->ordt) kfree(L->ordt);
        m = n + n / 2 + 32; L->ord = (struct wbox **)kmalloc((size_t)m * sizeof(void *)); L->ordt = (struct wcapa *)kmalloc((size_t)m * sizeof(struct wcapa)); L->ordcap = m;
        if (!L->ord || !L->ordt) { L->ordcap = 0; if (L->ord) kfree(L->ord); if (L->ordt) kfree(L->ordt); L->ord = 0; L->ordt = 0; for (struct wbox *b = L->todas; b; b = b->sigb) b->ci = 0; return; }
    }
    struct wcapa *T = L->ordt; int i = 0;
    for (struct wbox *b = L->todas; b; b = b->sigb) {
        if (!b->ci) continue;
        struct wcapa *c = &T[i]; c->b = b; c->mal = 0; c->pa = -1; c->z = 0; c->d = -1; c->ctx = 1; i++; if (b == L->root) continue;
        int k = en_sup(L->d, b->node); c->ctx = (uint8_t)(k || es_contexto(b));
        if (k) { c->z = 0x7FFFFF00 + k; c->pa = 0; continue; }
        const struct wstyle *s = b->st; if (s->z_hay && (s->position != P_STATIC || c->ctx)) c->z = WL_Z_PAGINA(s->z_index);
        if (s->position == P_STATIC && !(b->parent && (b->parent->kind == BK_FLEX || b->parent->kind == BK_GRID))) c->z = 0;
        for (const struct wbox *q = b->parent; q; q = q->parent) if (q->ci) { c->pa = q->ci - 1; break; }
        if (c->pa < 0 || c->pa >= i - 1) c->pa = 0;
    }
    /* posicionado sin z-index: no es un contexto, pero si nada de dentro se sale de su sitio da igual pintarlo como si lo fuera (y es mas barato) */
    for (i = n - 1; i > 0; i--) if (T[i].z < 0x7FFFFF00 && (T[i].z || (!T[i].ctx && T[i].mal))) T[T[i].pa].mal = 1;
    for (i = 1; i < n; i++) { int p = T[i].pa; T[i].d = T[p].ctx || !T[p].mal ? p : T[p].d; T[T[i].d].b->ln++; }
    int k = 0; for (i = 0; i < n; i++) { struct wbox *b = T[i].b; b->lo = k; k += b->ln; b->ln = 0; }
    for (i = 1; i < n; i++) {
        struct wbox *D = T[T[i].d].b; int j = D->ln++; struct wbox **o = L->ord + D->lo; T[i].b->zi = T[i].z;
        for (; j > 0 && o[j - 1]->zi > T[i].z; j--) o[j] = o[j - 1];
        o[j] = T[i].b;
    }
    L->nord = n;
    /* SOMA_1098_ENCAJE: los flotantes van encima de los fondos de todos los bloques (CSS 2.1, apendice E, 5), no solo de los de su padre. Los que se salen de su bloque los
     * lleva el contexto de formato: el boton "Aceptar cookies" de aemet.es quedaba debajo del bloque siguiente y no se podia pulsar */
    for (struct wbox *b = L->todas; b; b = b->sigb) b->fsal = 0;
    for (struct wbox *b = L->todas; b; b = b->sigb) {
        struct wbox *c = b->parent, *r; if (!(b->flags & BF_FLOAT) || (b->flags & BF_ABS) || b->ci || !c || c->kind != BK_BLOCK || (c->flags & BF_BFC) || c->ci || b->y + b->rdy + b->h <= c->h) continue;
        for (r = c->parent; r && r->kind == BK_BLOCK && !(r->flags & BF_BFC) && !r->ci; ) r = r->parent;
        if (r && r->kind == BK_BLOCK && !r->items) { b->fsal |= 2; r->fsal |= 1; }
    }
}
/* los flotantes que lleva r, en orden: cuantos; x, y: donde empieza lo que los contiene, respecto a r. *o se suelta con kfree */
struct wsale { struct wbox *b; int x, y; };
static int flot_sal(struct wbox *r, struct wsale **o)
{
    struct wsale st[64]; int sp = 0, k = 0; struct wsale *a = *o = (struct wsale *)kmalloc(256 * sizeof *a); if (!a) return 0;
    st[sp].b = r; st[sp].x = st[sp].y = 0; sp++;
    while (sp > 0 && k < 256) {
        sp--; struct wbox *q = st[sp].b; int ox = st[sp].x, oy = st[sp].y, sp0 = sp;
        for (int i = 0; i < q->nitems && k < 256; i++) if (q->items[i].type == II_FLOAT && q->items[i].box && (q->items[i].box->fsal & 2)) { a[k].b = q->items[i].box; a[k].x = ox; a[k++].y = oy; }
        for (struct wbox *c = q->first; c; c = c->next) {
            if ((c->flags & BF_ABS) || c->ci) continue;
            if (c->flags & BF_FLOAT) { if ((c->fsal & 2) && k < 256) { a[k].b = c; a[k].x = ox; a[k++].y = oy; } }
            else if (c->kind == BK_BLOCK && !(c->flags & BF_BFC) && (c->first || c->items) && sp < 64) { st[sp].b = c; st[sp].x = ox + c->x + c->rdx; st[sp].y = oy + c->y + c->rdy; sp++; }
        }
        for (int i = sp0, z = sp - 1; i < z; i++, z--) { struct wsale t = st[i]; st[i] = st[z]; st[z] = t; }      /* el primero, el siguiente que se mira */
    }
    return k;
}
static struct wbox *contenedor(struct wlay *L, const struct wbox *b) { return b->flags & BF_ABS ? (b->abs_cb ? b->abs_cb : L->root) : b->parent; }
/* Donde empieza lo que contiene a la capa a. px, py: el principio de la pagina; vx, vy: el de la ventana (para fijos y pegajosos). corte: se
 * recorta con todo lo que la contiene. red: los que recortan con esquinas redondas entre ella y su contexto S. Da 1 = va con la ventana (fija),
 * 2 = dentro de algo pegajoso que ahora esta pegado; -1 = no hay que pintarla */
struct wsitio { int x, y, vt, vb, vl, vr, corte[4], nred; struct wbox *red[6]; int rx[6], ry[6]; };
static int capa_sitio(struct wlay *L, const struct wbox *S, struct wbox *a, int px, int py, int vx, int vy, struct wsitio *w)
{
    struct wbox *ch[160]; int n = 0, r = 0, dentro = 1, fuera = 0; w->nred = 0; vent_pega(L, vy, &w->vt, &w->vb);
    int fx = vx, fy = vy; if (L->fijo_on) { vent_col(L, &fx, &fy); fx += px; fy += py; }      /* SOMA_1335_FIJOS: lo fijo, en la ventana de colocar */
    if (a->flags & BF_FIXED) { w->x = fx; w->y = fy; return 1; }
    for (struct wbox *p = contenedor(L, a); p && p != L->root && n < 160; p = contenedor(L, p)) { ch[n++] = p; fuera |= p == s_tf_raiz; if (p == S) dentro = 0; if (p->flags & BF_FIXED) { r = 1; break; } }
    int x = fx, y = fy; if (!r) { x = px + L->root->x + L->root->rdx; y = py + L->root->y + L->root->rdy; }
    while (n-- > 0) {
        struct wbox *p = ch[n]; const struct wstyle *s = p->st; int anon = (p->flags & BF_ANON) != 0; if (p == s_tf_raiz) fuera = 0;      /* SOMA_1125: dentro de algo girado o movido con matrix(), lo que recorta por fuera ya se ha contado al volcarlo: aqui estaria en otro sitio (los mapas de Google, con trozos en blanco) */
        x += p->x + p->rdx; y += p->y + p->rdy;
        if (s && !anon && s->position == P_STICKY) {
            int dy, lo, hi;
            if (L->capa && w->vt == vy) { if (sticky_est(L, p, y, vy + L->capa_dv, vy + L->capa_dv + L->capa_vh, &dy, &lo, &hi)) { if (L->capa == 1) return -1; r = 2; } y += dy; }
            else y += sticky_dy(L, p, y, w->vt, w->vb);
            x += sticky_dx(p, x, w->vl, w->vr);
        }
        if (s && !anon && !fuera && (s->overflow_x || s->overflow_y)) {
            int c[4] = { x + p->bl, y + p->bt, x + p->w - p->br, y + p->h - p->bb };
            if (w->corte[0] < c[0]) w->corte[0] = c[0];
            if (w->corte[1] < c[1]) w->corte[1] = c[1];
            if (w->corte[2] > c[2]) w->corte[2] = c[2];
            if (w->corte[3] > c[3]) w->corte[3] = c[3];
            if (dentro && s->radius > 0 && !s->visibility && w->nred < 6) { w->red[w->nred] = p; w->rx[w->nred] = x; w->ry[w->nred++] = y; }
            if (box_scroll_max(p)) { w->vt = c[1]; w->vb = c[3]; }
            if (box_scrollx_max(p)) { w->vl = c[0]; w->vr = c[2]; }
        }
        y -= box_scroll(p); x -= box_scrollx(p); if (p == S) dentro = 1;
    }
    w->x = x; w->y = y; return r;
}
/* ---- la capa de los fijos (capa 2 de SOMA_525_CAPAS), en SOMA_1305_SCROLL ----
 * Antes solo valia si cada fijo tapaba del todo su rectangulo (fondo opaco, sin esquinas redondas, sin sombra) y no habia nada raro: en 14 webs de verdad no valia en
 * ninguna, y cada cuadro del desplazamiento repintaba la vista entera. Ahora la capa lleva solo los fijos y los pegajosos pegados, con su transparencia (wp_fijos, en
 * web_vivos.inc, la saca pintandolos sobre negro y sobre blanco), y se mezcla con la pagina corrida */
static int s_en_grupo;                                                  /* dentro de algo con opacidad, girado o con filtros: un fijo de ahi no se puede sacar a otra capa */
static void caja_zona(struct wlay *L, struct wbox *b, int x, int y, struct wzona *z, int prof);
static void zona_capas(struct wlay *L, struct wbox *S, int x, int y, int vx, int vy, struct wzona *z);
static int fil_margen(const struct wfilt *f); static int hay_efecto(const struct wstyle *s);
/* una pieza que se pinta encima de los fijos ya apuntados y va con la pagina: si anda cerca de uno (a menos de 48 puntos), ese va de remiendo; si no, se apunta hasta donde vale */
static void pz_encima(struct wlay *L, int x0, int y0, int x1, int y1, const int *c)
{
    x0 = wmax(x0, c[0]); y0 = wmax(y0, c[1]); x1 = wmin(x1, c[2]); y1 = wmin(y1, c[3]); if (x0 >= x1 || y0 >= y1) return;
    for (int i = 0; i < L->nfij; i++) {
        int32_t *q = L->fij[i]; if (q[4] || x0 >= q[0] + q[2] || x1 <= q[0]) continue;
        const int d0 = y0 - q[1] - q[3], d1 = y1 - q[1], m = 48;      /* se tocan con la vista movida entre d0 y d1 */
        if (d0 > m) L->toc_hi = wmin(L->toc_hi, d0 - m); else if (d1 < -m) L->toc_lo = wmax(L->toc_lo, d1 + m); else q[4] = 1;
    }
}
/* las piezas de la caja b (en x, y de la vista), menos lo de dentro que es otra capa: esas llegan solas */
static void pz_mira(struct wlay *L, const struct wbox *b, int x, int y, const int *corte, int prof)
{
    const struct wstyle *s = b->st; const int anon = (b->flags & BF_ANON) != 0; int c[4] = { corte[0], corte[1], corte[2], corte[3] }; if (prof > 80 || web_stack_left() < 4000) return;
    if (s && !anon) {
        if (s->display == D_NONE || !s->opacity) return;
        if (s->tf_cx || s->fil) { struct wzona z = { x, y, x + b->w, y + b->h }; const int m = fil_margen(s->fil); caja_zona(L, (struct wbox *)(uintptr_t)b, x, y, &z, 1); pz_encima(L, z.x0 - m, z.y0 - m, z.x1 + m, z.y1 + m, c); return; }
        if (!s->visibility && (s->bg_color >> 24 || s->fon || s->bg_image || s->som || s->bdf || b->kind == BK_REPL || (b->bt | b->br | b->bb | b->bl) || s->ol_s)) {
            struct wzona z = { x, y, x + b->w, y + b->h }; if (s->som || s->ol_s) { const int m = s->som ? 60 : 24; z.x0 -= m; z.y0 -= m; z.x1 += m; z.y1 += m; } pz_encima(L, z.x0, z.y0, z.x1, z.y1, c);
        }
        if (s->overflow_x || s->overflow_y) { c[0] = wmax(c[0], x); c[1] = wmax(c[1], y); c[2] = wmin(c[2], x + b->w); c[3] = wmin(c[3], y + b->h); if (c[0] >= c[2] || c[1] >= c[3]) return; }
    }
    if (!(s && s->visibility)) for (int i = 0; i < b->nfrags; i++) { const struct wfrag *f = &b->frags[i]; pz_encima(L, x + f->x - 2, y + f->y - f->asc - 2, x + f->x + f->w + 4, y + f->y + f->dsc + 2, c); }
    x -= box_scrollx(b); y -= box_scroll(b);
    for (const struct wbox *h = b->first; h; h = h->next) if (!h->ci) pz_mira(L, h, x + h->x + h->rdx, y + h->y + h->rdy, c, prof + 1);
    for (int i = 0; i < b->nitems; i++) { const struct wbox *h = b->items[i].box; if (h && !h->ci && (b->items[i].type == II_ATOM || b->items[i].type == II_FLOAT)) pz_mira(L, h, x + h->x + h->rdx, y + h->y + h->rdy, c, prof + 1); }
}
/* lleva dentro algo que mira lo de debajo (backdrop-filter, mix-blend-mode)? */
static int mira_debajo(const struct wbox *b, int *mg, int prof)
{
    const struct wstyle *s = b->st; int r = 0; if (prof > 80 || (s && !(b->flags & BF_ANON) && s->display == D_NONE)) return 0;
    if (s && !(b->flags & BF_ANON) && (s->bdf || s->mezcla)) { r = 1; *mg = wmax(*mg, fil_margen(s->bdf) * 2 + 16); }
    for (const struct wbox *c = b->first; c; c = c->next) r |= !(c->flags & BF_ABS) && mira_debajo(c, mg, prof + 1);
    for (int i = 0; i < b->nitems; i++) if ((b->items[i].type == II_ATOM || b->items[i].type == II_FLOAT) && b->items[i].box) r |= mira_debajo(b->items[i].box, mg, prof + 1);
    for (const struct wbox *c = b->abs_chain; c; c = c->abs_next) r |= mira_debajo(c, mg, prof + 1);
    return r;
}
static void fija_mete(struct wlay *L, struct wzona z, int rem)            /* las que se tocan van juntas: nunca hay dos que se pisen (se mezclarian dos veces) */
{
    for (int i = 0; i < L->nfij; i++) {
        const int32_t *q = L->fij[i]; if (!(z.x0 < q[0] + q[2] && z.x1 > q[0] && z.y0 < q[1] + q[3] && z.y1 > q[1]) && L->nfij < 16) continue;
        z.x0 = wmin(z.x0, q[0]); z.y0 = wmin(z.y0, q[1]); z.x1 = wmax(z.x1, q[0] + q[2]); z.y1 = wmax(z.y1, q[1] + q[3]); rem |= q[4]; L->nfij--; if (i != L->nfij) memcpy(L->fij[i], L->fij[L->nfij], sizeof L->fij[0]);
        i = -1;
    }
    int32_t *q = L->fij[L->nfij++]; q[0] = z.x0; q[1] = z.y0; q[2] = z.x1 - z.x0; q[3] = z.y1 - z.y0; q[4] = rem;
}
/* la capa a del contexto S va en la de los fijos? 1 = si, y queda apuntada; -1 = si, pero ahora no se ve; 0 = va con la pagina */
static int capa_fija(const struct wpt *P, struct wbox *a, int r, int x, int y, const struct wsitio *w)
{
    struct wlay *L = P->L; int dy = 0, lo, hi; const struct wstyle *s = a->st;
    if (s->position == P_STICKY && w->vt == P->vy) { if (sticky_est(L, a, y, P->vy + L->capa_dv, P->vy + L->capa_dv + L->capa_vh, &dy, &lo, &hi)) r = 2; y += dy; }
    if (r <= 0) {
        if (a->zi >= 0x7FFFFF00 && s->bd_col >> 24) L->fij_mal = 1;       /* un <dialog> modal que se mueve con la pagina, y su fondo no */
        if (L->nfij) { const int c[4] = { w->corte[0] - P->vx, w->corte[1] - P->vy, w->corte[2] - P->vx, w->corte[3] - P->vy }; pz_mira(L, a, x - P->vx, y - P->vy, c, 0); }
        return 0;
    }
    struct wzona z = { x, y, x + a->w, y + a->h }; int mg = 0, rem = s_en_grupo || a->zi < 0; caja_zona(L, a, x, y, &z, 0);
    if (a->ln) zona_capas(L, a, x, y, P->vx, P->vy, &z);
    if (s->ol_s || s->fil) { const int m = (s->ol_s ? 24 : 0) + fil_margen(s->fil); z.x0 -= m; z.y0 -= m; z.x1 += m; z.y1 += m; }
    if (a->zi >= 0x7FFFFF00 && s->bd_col >> 24) { z.x0 = P->vx; z.y0 = P->vy; z.x1 = P->vx + L->vw; z.y1 = P->vy + L->capa_vh; }      /* el fondo de un <dialog> modal */
    z.x0 = wmax(z.x0, P->tx0) - P->vx; z.y0 = wmax(z.y0, P->ty0) - P->vy; z.x1 = wmin(z.x1, P->tx1) - P->vx; z.y1 = wmin(z.y1, P->ty1) - P->vy; if (z.x0 >= z.x1 || z.y0 >= z.y1) return -1;
    if (mira_debajo(a, &mg, 0)) { rem = 1; L->fij_mg = wmax(L->fij_mg, mg); }
    fija_mete(L, z, rem); return 1;
}
static void paint_box(struct wpt *P, struct wbox *b, int ox, int oy, int alpha, int depth);
/* las capas del contexto S: neg = las de z-index negativo (van antes que su contenido) o las demas */
static void pinta_capas(struct wpt *P, struct wbox *S, int neg, int alpha, int depth)
{
    struct wlay *L = P->L; struct wbox **o = L->ord + S->lo; int n = S->ln, i = 0; if (!L->ord) return;
    if (!neg) while (i < n && o[i]->zi < 0) i++;
    for (; i < n; i++) {
        struct wbox *a = o[i]; if (neg && a->zi >= 0) break;
        if (a->st->display == D_NONE) continue;
        struct wpt Q = *P; struct wsitio w; w.corte[0] = w.corte[1] = -(1 << 28); w.corte[2] = w.corte[3] = 1 << 28;
        int r = capa_sitio(L, S, a, P->vx - P->scx, P->vy - P->scy, P->vx, P->vy, &w); if (r < 0) continue;
        Q.cx0 = wmax(w.corte[0], P->tx0); Q.cy0 = wmax(w.corte[1], P->ty0); Q.cx1 = wmin(w.corte[2], P->tx1); Q.cy1 = wmin(w.corte[3], P->ty1); Q.st = w.vt; Q.sb = w.vb;
        const int nada = Q.cx0 >= Q.cx1 || Q.cy0 >= Q.cy1, sola = L->capa == 2 && !L->en_fija; if (nada && !sola) continue;      /* sola: lo que ahora no se ve puede pasar luego por encima de un fijo */
        int x = w.x + a->x + a->rdx, y = w.y + a->y + a->rdy;
        if (L->capa == 1 && r > 0) continue;
        int fija = 0;
        if (sola) {                                                       /* SOMA_1305_SCROLL */
            const int f = capa_fija(P, a, r, x, y, &w); if (f < 0) continue;
            if (!f) { if (a->ln) { const int g = s_en_grupo; s_en_grupo |= a->st->opacity < 255 || a->st->tf_hay || hay_efecto(a->st); pinta_capas(P, a, 1, alpha, depth + 1); pinta_capas(P, a, 0, alpha, depth + 1); s_en_grupo = g; } continue; }
            if (nada) continue;
            fija = L->en_fija = 1;
        }
        if (a->st->bd_col >> 24 && a->zi >= 0x7FFFFF00 && L->capa != 1 && !s_solo_texto) { clip_apply(&Q); fillr(&Q, P->vx, P->vy, L->vw, wmax(L->vh, P->ty1 - P->ty0), mul_alpha(a->st->bd_col, alpha)); }
        if (!a->ln && !(a->st && a->st->position == P_STICKY) && a->h > 0 && !a->abs_chain && (y > Q.cy1 + 600 || y + a->h < Q.cy0 - 600)) { if (fija) L->en_fija = 0; continue; }      /* SOMA_1033: un pegajoso se pinta donde esta pegado, no aqui: con la pagina bajada 600 puntos desaparecia */
        struct wrec R[6]; int k = 0; clip_apply(&Q);
        for (; k < w.nred; k++) { const struct wbox *p = w.red[k]; R[k].px = 0; if (x < w.rx[k] + p->w && y < w.ry[k] + p->h && x + a->w > w.rx[k] && y + a->h > w.ry[k]) (void)rec_mete(&R[k], p, w.rx[k], w.ry[k]); }
        paint_box(&Q, a, w.x, w.y, alpha, depth + 1);
        clip_apply(&Q); while (k-- > 0) if (R[k].px) rec_saca(&R[k]);
        if (fija) L->en_fija = 0;
    }
    clip_apply(P);
}
/* lo que ocupan las capas de S que no cuelgan de su caja (S no las contiene: un absoluto dentro de algo con opacidad) */
static void caja_zona(struct wlay *L, struct wbox *b, int x, int y, struct wzona *z, int prof);
static void zona_capas(struct wlay *L, struct wbox *S, int x, int y, int vx, int vy, struct wzona *z)
{
    if (!L->ord) return;
    int hay = 0, sx = 0, sy = 0;
    for (int i = 0; i < S->ln; i++) {
        struct wbox *a = L->ord[S->lo + i], *p = a; if (a->flags & BF_FIXED) p = 0; else while (p && p != S && p != L->root) p = p->flags & BF_FIXED ? 0 : contenedor(L, p);
        if (p == S) continue;
        struct wsitio w; w.corte[0] = w.corte[1] = -(1 << 29); w.corte[2] = w.corte[3] = 1 << 29;
        if (!hay) { hay = 1; (void)capa_sitio(L, 0, S, 0, 0, L->scroll_x, L->scroll_y, &w); sx = x - (w.x + S->x + S->rdx); sy = y - (w.y + S->y + S->rdy); if (S->st->position == P_STICKY) sy += sticky_dy(L, S, w.y + S->y + S->rdy, w.vt, w.vb); }
        (void)vx; (void)vy; (void)capa_sitio(L, S, a, 0, 0, L->scroll_x, L->scroll_y, &w); caja_zona(L, a, w.x + a->x + a->rdx + sx, w.y + a->y + a->rdy + sy, z, 1);
    }
}
static struct wnode *hit_box(struct wlay *L, struct wbox *b, int px, int py, int ox, int oy, struct wbox **bo, int depth);
static struct wnode *mira_capas(struct wlay *L, struct wbox *S, int neg, int px, int py, struct wbox **bo, int depth)
{
    if (!L->ord) return 0;
    for (int i = S->ln - 1; i >= 0; i--) {
        struct wbox *a = L->ord[S->lo + i]; if (neg ? a->zi >= 0 : a->zi < 0) { if (neg) continue; break; }
        if (a->st->display == D_NONE || (a->zi >= 0x7FFFFF00 && wl_inerte(L->d, a->node))) continue;
        struct wsitio w; w.corte[0] = w.corte[1] = -(1 << 29); w.corte[2] = w.corte[3] = 1 << 29;
        (void)capa_sitio(L, S, a, 0, 0, L->scroll_x, L->scroll_y, &w); struct wnode *r = 0;
        if (px >= w.corte[0] && py >= w.corte[1] && px < w.corte[2] && py < w.corte[3]) { int vt = L->hit_vt, vb = L->hit_vb, vl = L->hit_vl, vr = L->hit_vr; L->hit_vt = w.vt; L->hit_vb = w.vb; L->hit_vl = w.vl; L->hit_vr = w.vr; r = hit_box(L, a, px, py, w.x, w.y, bo, depth + 1); L->hit_vt = vt; L->hit_vb = vb; L->hit_vl = vl; L->hit_vr = vr; }
        if (r) return r;
        if (a->zi >= 0x7FFFFF00 && (a->node->f2 & F2_MODAL)) { if (bo) *bo = a; return a->node; }   /* el fondo de un <dialog> modal: el clic es suyo */
    }
    return 0;
}
