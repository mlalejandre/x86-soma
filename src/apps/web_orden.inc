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
        const struct wstyle *s = b->st; if (s->z_hay && (s->position != P_STATIC || c->ctx)) c->z = s->z_index;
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
    struct wbox *ch[160]; int n = 0, r = 0, dentro = 1, fuera = 0; w->nred = 0; w->vt = vy; w->vb = vy + (L->vista_h ? L->vista_h : L->vh);
    if (a->flags & BF_FIXED) { w->x = vx; w->y = vy; return 1; }
    for (struct wbox *p = contenedor(L, a); p && p != L->root && n < 160; p = contenedor(L, p)) { ch[n++] = p; fuera |= p == s_tf_raiz; if (p == S) dentro = 0; if (p->flags & BF_FIXED) { r = 1; break; } }
    int x = vx, y = vy; if (!r) { x = px + L->root->x + L->root->rdx; y = py + L->root->y + L->root->rdy; }
    while (n-- > 0) {
        struct wbox *p = ch[n]; const struct wstyle *s = p->st; int anon = (p->flags & BF_ANON) != 0; if (p == s_tf_raiz) fuera = 0;      /* SOMA_1125: dentro de algo girado o movido con matrix(), lo que recorta por fuera ya se ha contado al volcarlo: aqui estaria en otro sitio (los mapas de Google, con trozos en blanco) */
        x += p->x + p->rdx; y += p->y + p->rdy;
        if (s && !anon && s->position == P_STICKY) {
            int raw, room;
            if (L->capa && sticky_lim(L, p, y, vy + L->capa_dv, &raw, &room) && room > 0) { if (raw >= 0 && raw <= room) { if (L->capa == 1) return -1; y += raw; r = 2; } else if (raw > room) y += room; }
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
static int se_cortan(const int32_t *r, int x, int y, int w, int h) { return x < r[0] + r[2] && x + w > r[0] && y < r[1] + r[3] && y + h > r[1]; }
/* capas 1 y 2 (SOMA_525_CAPAS): el fondo sin lo fijo, y donde queda lo fijo. 0 = no se pinta */
static int capa_fija(struct wpt *P, const struct wbox *S, const struct wbox *a, int r, int x, int y)
{
    struct wlay *L = P->L; if (!L->capa) return 1;
    if (L->capa == 1) return r <= 0;
    const struct wstyle *s = a->st; int w = a->w, h = a->h; if (x >= P->cx1 || y >= P->cy1 || x + w <= P->cx0 || y + h <= P->cy0 || w <= 0 || h <= 0) return 1;
    if (s->position == P_STICKY && !r) return 1;                       /* lo apunta paint_box */
    x -= P->vx; y -= P->vy;
    if (a->flags & BF_FIXED) {
        if (a->zi < 0 || S != L->root || L->nfij >= 16 || !capa_opaca(s)) { if (s->bg_color >> 24 || s->fon || s->som || a->first || a->items || a->kind == BK_REPL) L->fij_mal = 1; return 1; }
        int32_t *q = L->fij[L->nfij++]; q[0] = x; q[1] = y; q[2] = w; q[3] = h; return 1;
    }
    int dentro = 0; for (int i = 0; i < L->nfij; i++) { const int32_t *q = L->fij[i]; if (r <= 0) { if (se_cortan(q, x, y, w, h)) L->fij_mal = 1; } else if (x >= q[0] && y >= q[1] && x + w <= q[0] + q[2] && y + h <= q[1] + q[3]) dentro = 1; }
    if (r > 0 && !dentro) L->fij_mal = 1;
    return 1;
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
        struct wpt Q = *P; struct wsitio w; w.corte[0] = P->tx0; w.corte[1] = P->ty0; w.corte[2] = P->tx1; w.corte[3] = P->ty1;
        int r = capa_sitio(L, S, a, P->vx - P->scx, P->vy - P->scy, P->vx, P->vy, &w); if (r < 0) continue;
        Q.cx0 = w.corte[0]; Q.cy0 = w.corte[1]; Q.cx1 = w.corte[2]; Q.cy1 = w.corte[3]; Q.st = w.vt; Q.sb = w.vb; if (Q.cx0 >= Q.cx1 || Q.cy0 >= Q.cy1) continue;
        int x = w.x + a->x + a->rdx, y = w.y + a->y + a->rdy;
        if (a->st->bd_col >> 24 && a->zi >= 0x7FFFFF00 && L->capa != 1 && !s_solo_texto) { clip_apply(&Q); fillr(&Q, P->vx, P->vy, L->vw, wmax(L->vh, P->ty1 - P->ty0), mul_alpha(a->st->bd_col, alpha)); if (L->capa == 2) L->fij_mal = 1; }
        if (!a->ln && !(a->st && a->st->position == P_STICKY) && a->h > 0 && !a->abs_chain && (y > Q.cy1 + 600 || y + a->h < Q.cy0 - 600)) continue;      /* SOMA_1033: un pegajoso se pinta donde esta pegado, no aqui: con la pagina bajada 600 puntos desaparecia */
        if (!capa_fija(&Q, S, a, r, x, y)) continue;
        struct wrec R[6]; int k = 0; clip_apply(&Q);
        for (; k < w.nred; k++) { const struct wbox *p = w.red[k]; R[k].px = 0; if (x < w.rx[k] + p->w && y < w.ry[k] + p->h && x + a->w > w.rx[k] && y + a->h > w.ry[k]) (void)rec_mete(&R[k], p, w.rx[k], w.ry[k]); }
        paint_box(&Q, a, w.x, w.y, alpha, depth + 1);
        clip_apply(&Q); while (k-- > 0) if (R[k].px) rec_saca(&R[k]);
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
