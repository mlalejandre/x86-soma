/* SOMA_1036_RECOLOCA (incluido en web_layout.c): recolocar solo lo que cambia. Las cajas llevan su sitio respecto a la que las contiene, asi que la de un elemento
 * en el que no ha cambiado nada sirve tal cual aunque se mueva entera. Al recolocar se rehacen las cajas del camino que va del <html> a cada elemento cambiado
 * (n->lm, que ponen los cambios del arbol y los del estilo) y las demas se enganchan como estaban (reusa); al colocar, una caja que ya se coloco con ese mismo
 * ancho y alto se queda como quedo (memo_vale). Ante la duda se rehace: con wl_layout y con esto tiene que salir lo mismo, y BANCO_REPINTA=1 lo comprueba.
 *
 *   LM_YO    ha cambiado el: su caja y las de sus hijos (lo de mas adentro se aprovecha)
 *   LM_SUB   el y todo lo de dentro, de nuevas (acaba de entrar, o es de los que mezclan dos arboles: un anfitrion de <slot>)
 *   LM_PASO  ha cambiado algo de dentro: su caja se rehace y sus hijos se aprovechan */
void wl_marca(struct wnode *n, int todo)
{
    if (!n) return;
    int de = n->type != WN_ELEM; if (de) n = n->parent; else n->lm |= todo ? LM_SUB : LM_YO;
    for (struct wnode *p = n; p; p = p->parent) { if (p->shadow && (p != n || todo || de)) p->lm |= LM_SUB; p->lm |= LM_PASO; }
}
/* no se aprovechan: las que llevan dentro algo colocado respecto a otra de mas afuera (se apunta en ella al construirla) */
static void sale_marca(struct wbox *b, const struct wbox *cb) { for (struct wbox *p = b->parent; p && p != cb; p = p->parent) p->esc = 1; }
static void registra(struct wbld *B, struct wbox *b, struct wnode *n, const struct wstyle *s, struct wbox *savecb, int suelto)
{
    (void)n;
    if (suelto) { b->abs_cb = savecb; if (savecb) { b->abs_next = savecb->abs_chain; savecb->abs_chain = b; } else b->abs_next = B->L->root ? B->L->root->abs_chain : 0; sale_marca(b, savecb); }
    else if (s->position == P_FIXED) { b->abs_cb = 0; if (B->L->root) { b->abs_next = B->L->root->abs_chain; B->L->root->abs_chain = b; } sale_marca(b, 0); }
}
static struct wbox *reusa(struct wbld *B, struct wnode *n, struct wbox *parent)
{
    struct wbox *b = n->box; const struct wstyle *s = n->st;
    if (!b || B->todo || (n->lm & (LM_YO | LM_SUB | LM_PASO)) || b->node != n || b->st != s || (b->flags & BF_ANON) || b->esc || !b->fin || s->list_inside || s->height.pct || s->min_h.pct || s->max_h.pct) return 0;
    if ((parent && parent->node && (parent->node->lm & LM_YO)) || (n->parent && (n->parent->lm & LM_YO))) return 0;      /* n->parent: uno con display: contents */
    struct wlay *L = B->L; b->parent = parent; b->next = 0; b->abs_next = 0; if (b->kind == BK_REPL) b->baseline = 0;
    if (L->ultima) L->ultima->sigb = b; else L->todas = b;
    L->ultima = b->fin; L->ultima->sigb = 0; L->nreu++; return b;
}
/* ---------------- al colocar */
static int fl_libre(const struct wfl *f, int y) { for (int i = f->n - 1; i >= 0; i--) if (f->r[i].y1 > y) return 0; return 1; }
static int memo_igual(const struct wbox *b)
{
    const struct wmemo *m = &b->memo;
    return m->w == b->w && m->dh == b->def_h && m->cbh == b->cbh && m->p[0] == b->pt && m->p[1] == b->pr && m->p[2] == b->pb && m->p[3] == b->pl && m->b[0] == b->bt && m->b[1] == b->br && m->b[2] == b->bb && m->b[3] == b->bl && m->bfc == ((b->flags & BF_BFC) != 0) && m->ta == b->top_abs;
}
static void memo_pon(struct wbox *b, int bfc)
{
    struct wmemo *m = &b->memo; m->w = b->w; m->dh = b->def_h; m->cbh = b->cbh; m->p[0] = b->pt; m->p[1] = b->pr; m->p[2] = b->pb; m->p[3] = b->pl; m->b[0] = b->bt; m->b[1] = b->br; m->b[2] = b->bb; m->b[3] = b->bl;
    m->bfc = (uint8_t)bfc; m->bfcp = b->bfcp; m->ta = b->top_abs; m->h = b->h; m->ch = b->cont_h; m->sch = b->sch; m->base = b->baseline; m->mbe = b->mb_eff; m->ley = b->ley; m->ok = 1;
}
static void memo_quita(struct wbox *b)                             /* lo de dentro de b lo ha movido otro (columnas) */
{
    for (struct wbox *q = b->sigb; q && b->fin && q != b->fin->sigb; q = q->sigb) { q->memo.ok = 0; q->mw = q->lw = -1; }
}
static void shift_content(struct wbox *b, int dy);
static void lay_content_x(struct wlay *L, struct wbox *b, struct wctx *cx);
static void lay_content(struct wlay *L, struct wbox *b, struct wctx *cx)
{
    int bfc = (b->flags & BF_BFC) != 0, vale = !b->pad0 && b->kind != BK_REPL && !L->sinmemo && !(b->kind == BK_BLOCK && b->st && !(b->flags & BF_ANON) && (b->st->col_n > 1 || b->st->col_w > 0)) && (bfc || fl_libre(cx->fl, cx->oy)), n0 = cx->fl->n;
    if (L->inc && vale && b->memo.ok && memo_igual(b)) {
        const struct wmemo *m = &b->memo; if (b->desp) shift_content(b, -b->desp);
        if (!b->st || (b->flags & BF_ANON) || !b->st->rec_l) b->rec = 0;       /* SOMA_1039: lo vuelve a poner quien recorta */
        b->h = m->h; b->cont_h = m->ch; b->sch = m->sch; b->baseline = m->base; b->ley = m->ley; if (!bfc) b->mb_eff = m->mbe;
        if (m->bfcp) { b->flags |= BF_BFC; b->bfcp = 1; }
        desplaza(b); L->nmemo++; return;
    }
    if (web_stack_left() < 7000 || L->depth > 178) vale = 0;
    if (!b->pad0) { b->memo.ok = 0; b->desp = 0; }
    lay_content_x(L, b, cx);
    if (vale && (bfc || cx->fl->n == n0)) memo_pon(b, bfc);
}
/* ---------------- la entrada */
static uint32_t repl_huella(struct wlay *L, const struct wbox *b)  /* de que depende lo que mide una foto, ademas del estilo */
{
    if (b->ctl != CTL_IMG || !b->node) return 0;
    struct wimginfo i; const char *u = wl_img_src(b->node); if (b->node->tag == WT_SVG) return (uint32_t)((uintptr_t)u >> 3);
    (void)img_info(L, u, &i); uint32_t h = (uint32_t)((uintptr_t)u >> 3); h = h * 16777619u ^ (uint32_t)i.w; h = h * 16777619u ^ (uint32_t)i.h; h = h * 16777619u ^ (uint32_t)i.state; return (h * 16777619u ^ (uint32_t)i.ratio_only) * 16777619u ^ (uint32_t)b->node->idens;
}
static void coloca_todo(struct wlay *L, int vw, int vh);
int wl_recoloca(struct wlay *L)                                    /* 1 = hecho; 0 = no se puede: hay que hacer wl_layout en una maquetacion nueva */
{
    s_maq_n++;
    struct wnode *h = L->d ? L->d->html : 0; if (!h || !h->st || !L->root || L->ar.fail || !L->hecha || h->lm & LM_SUB) return 0;
    if (L->ar.total > L->ar_base * 2 + (2u << 20)) return 0;       /* las cajas rehechas dejan hueco: de vez en cuando, de nuevas */
    for (struct wbox *b = L->todas; b; b = b->sigb) if (b->kind == BK_REPL && b->ctl == CTL_IMG && b->node && b->node->box == b && b->huella != repl_huella(L, b)) wl_marca(b->node, 0);
    L->nreu = L->nmemo = 0; L->inc = 1; coloca_todo(L, L->vw, L->vh); L->inc = 0; return !L->ar.fail;
}
#ifdef WEB_HOST_TEST
void wl_reclama(struct wlay *L) { clear_boxes(L->d->root); for (struct wbox *b = L->todas; b; b = b->sigb) if (b->node && b->node->type == WN_ELEM && !b->node->box) b->node->box = b; }   /* el banco ha hecho otra maquetacion al lado */
#endif
