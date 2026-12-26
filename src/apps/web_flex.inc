/* SOMA_967_MAQUETA (incluido en web_layout.c): flex y rejilla segun la norma. Antes el flex no repartia bien con minimos y maximos, no sabia
 * de align-content ni de margenes automaticos en vertical, y los porcentajes de alto dentro de algo estirado no contaban; la rejilla solo
 * conocia px, fr y auto.
 * Cada elemento se mide (alto natural para un ancho) y luego se coloca (ancho y alto definitivos). Las dos cosas se recuerdan en la caja
 * (mw/mh y lw/lh): sin eso, unos flex dentro de otros se maquetarian el doble de veces en cada nivel. */
static int relv(const struct wbox *c) { return c->pt + c->pb + c->bt + c->bb; }
static int relh(const struct wbox *c) { return c->pl + c->pr + c->bl + c->br; }
static int recorta(const struct wbox *c) { return c->st && !(c->flags & BF_ANON) && (c->st->overflow_x || c->st->overflow_y); }
static const struct wstyle *estilo(const struct wbox *c) { return c->flags & BF_ANON ? 0 : c->st; }
/* SOMA_975_RETOQUES: los campos de formulario se estiran como una caja normal; las imagenes y el selector de color no */
static int prop_suya(const struct wbox *c) { return c->ctl == CTL_IMG || c->ctl == CTL_CANVAS || (c->node && c->node->tag == WT_VIDEO && (c->node->idens || (!(c->node->f2 & F2_V_YA) && wd_attr(c->node, "poster")))); }      /* SOMA_1032: tiene proporcion */
static int estirable(const struct wbox *c)
{
    if (c->kind != BK_REPL) return 1;
    const struct wnode *n = c->node; return n && (n->tag == WT_INPUT || n->tag == WT_SELECT || n->tag == WT_TEXTAREA) && c->ctl != CTL_COLOR && c->ctl != CTL_IMG;
}
/* SOMA_1032_VIDEO: en un flex (no en una rejilla) las imagenes y los videos tambien se estiran si no tienen puesto ese lado, y si es el ancho el que se
 * sabe, el alto va detras con su proporcion; comprobado con Chrome. alto: el lado que se mira es el alto (fila) o el ancho (columna) */
static int estira_flex(const struct wbox *c, int alto)
{
    if (c->kind != BK_REPL || estirable(c)) return 1;
    const struct wnode *n = c->node; const struct wstyle *s = c->st; if (!n || !s || n->tag == WT_INPUT || n->tag == WT_PROGRESS || n->tag == WT_METER) return 0;
    if (n->tag == WT_CANVAS) return 1;                                   /* sus atributos son lo que mide por dentro, no lo que ocupa */
    return alto ? s->h_hay || !wd_attr(n, "height") : s->w_hay || !wd_attr(n, "width");
}
/* SOMA_1119: lo que mediria un campo o una foto sin su width: hasta ahi puede encoger en una fila (4.5: el menor de los dos). Con "width: 100%" y relleno, el campo no
 * cedia nada y tapaba al boton de al lado (archive.org) */
static int ancho_propio(struct wlay *L, struct wbox *c, int cw, int cbh)
{
    static struct wstyle t; const struct wstyle *st = c->st; int w = 0, h = 0; t = *st; t.width.kind = LK_AUTO; t.w_hay = 0; c->st = &t; repl_size(L, c, cw, cbh, &w, &h); c->st = st; return w;
}
/* SOMA_1019: justify-content ya visto desde el eje de la caja: con *-reverse, start y end quedan al reves que flex-start y flex-end */
static int reparto_de(const struct wstyle *s, int rejilla)
{
    int inv = !rejilla && (s->flex_dir & 1); return s->justify == JC_INI ? (inv ? JC_END : JC_START) : s->justify == JC_FIN ? (inv ? JC_START : JC_END) : s->justify;
}
static int alinea(const struct wstyle *s, const struct wbox *c) { return (c->flags & BF_ANON) || c->st->align_self == AI_AUTO ? s->align_items : c->st->align_self; }
/* minimo y maximo del contenido en alto (cbh < 0: los % no cuentan) y en ancho */
static void lim_v(const struct wbox *c, int cbh, int *mn, int *mx)
{
    const struct wstyle *s = estilo(c); *mn = 0; *mx = BIG; if (!s) return; int q = s->box_sizing ? relv(c) : 0;
    if (s->min_h.kind == LK_VAL && !(s->min_h.pct && cbh < 0)) *mn = wmax(0, lenv(&s->min_h, cbh < 0 ? 0 : cbh, 0) - q);
    if (s->max_h.kind == LK_VAL && !(s->max_h.pct && cbh < 0)) *mx = wmax(0, lenv(&s->max_h, cbh < 0 ? 0 : cbh, BIG) - q);
    if (*mx < *mn) *mx = *mn;
}
static void lim_h(const struct wbox *c, int cbw, int *mn, int *mx)
{
    const struct wstyle *s = estilo(c); *mn = 0; *mx = BIG; if (!s) return; int q = s->box_sizing ? relh(c) : 0;
    if (s->min_w.kind == LK_VAL) *mn = wmax(0, lenv(&s->min_w, cbw, 0) - q); else if (s->min_w.kind >= LK_FIT) *mn = ancho_pal(&s->min_w, c, cbw - relh(c) - hmargin(c));
    if (s->max_w.kind == LK_VAL) *mx = wmax(0, lenv(&s->max_w, cbw, BIG) - q); else if (s->max_w.kind >= LK_FIT) *mx = ancho_pal(&s->max_w, c, cbw - relh(c) - hmargin(c));
    if (*mx < *mn) *mx = *mn;
}
static void rel_pon(struct wbox *b, int cbw, int cbh)                  /* position: relative */
{
    const struct wstyle *s = b->st; b->relx = b->rely = 0; if (!(b->flags & BF_REL) || s->position != P_RELATIVE) return;
    if (s->left.kind == LK_VAL) b->relx = lenv(&s->left, cbw, 0); else if (s->right.kind == LK_VAL) b->relx = -lenv(&s->right, cbw, 0);
    if (s->top.kind == LK_VAL && !(s->top.pct && cbh < 0)) b->rely = lenv(&s->top, wmax(0, cbh), 0); else if (s->bottom.kind == LK_VAL && !(s->bottom.pct && cbh < 0)) b->rely = -lenv(&s->bottom, wmax(0, cbh), 0);
}
/* position: relative y los desplazamientos de transform: cada vez que cambia el tamano */
static void desplaza(struct wbox *b)
{
    b->rdx = b->relx; b->rdy = b->rely; if (!b->st || (b->flags & BF_ANON) || wl181_off()) return;
    if (b->st->tr_x.kind == LK_VAL) b->rdx += lenv(&b->st->tr_x, b->w, 0);
    if (b->st->tr_y.kind == LK_VAL) b->rdy += lenv(&b->st->tr_y, b->h, 0);
}
/* alto fijado por la hoja, en contenido; -1 = automatico */
static int alto_css(const struct wbox *c, int cbh)
{
    const struct wstyle *s = estilo(c); if (!s || s->height.kind != LK_VAL || (s->height.pct && cbh < 0)) return -1;
    return wmax(0, lenv(&s->height, cbh < 0 ? 0 : cbh, 0) - (s->box_sizing ? relv(c) : 0));
}
static int alto_prop(const struct wbox *c, int w)                      /* aspect-ratio: alto (contenido) para un ancho de contenido */
{
    const struct wstyle *s = estilo(c); if (!s || !s->ar_w || !s->ar_h) return -1;
    int64_t h = s->box_sizing ? (int64_t)(w + relh(c)) * s->ar_h / s->ar_w - relv(c) : (int64_t)w * s->ar_h / s->ar_w; return h < 0 ? 0 : h > 100000 ? 100000 : (int)h;
}
static int ancho_prop(const struct wbox *c, int h) { const struct wstyle *s = estilo(c); if (!s || !s->ar_w || !s->ar_h) return -1; int64_t w = s->box_sizing ? (int64_t)(h + relv(c)) * s->ar_w / s->ar_h - relh(c) : (int64_t)h * s->ar_w / s->ar_h; return w < 0 ? 0 : w > 100000 ? 100000 : (int)w; }
static int depende_alto(const struct wbox *c, int prof)                /* si lo de dentro cambia al saber el alto */
{
    if (c->kind == BK_TABLE) return 1;                                  /* SOMA_1126: sus filas se reparten lo que se estira */
    if (c->kind == BK_REPL || prof > 12) return 0;
    if (c->node && c->node->tag == WT_BUTTON) return 1;
    if (c->kind == BK_FLEX || c->kind == BK_GRID) return 1;
    for (const struct wbox *k = c->first; k; k = k->next) { const struct wstyle *s = estilo(k); if (s && !(k->flags & BF_ABS) && ((s->height.kind == LK_VAL && s->height.pct) || (s->min_h.kind == LK_VAL && s->min_h.pct) || (s->max_h.kind == LK_VAL && s->max_h.pct))) return 1; }
    if (c->items) for (int i = 0; i < c->nitems; i++) { const struct wbox *k = c->items[i].box; const struct wstyle *s = k ? estilo(k) : 0; if (s && (c->items[i].type == II_ATOM || c->items[i].type == II_FLOAT) && s->height.kind == LK_VAL && s->height.pct) return 1; }
    return 0;
}
static void repl_alto(struct wlay *L, struct wbox *c, int cw, int cbh)  /* un elemento reemplazado con su ancho (c->w) ya decidido */
{
    int w, h, cont = c->w - relh(c); repl_size(L, c, cw, cbh, &w, &h); int fijo = alto_css(c, cbh); const struct wstyle *s = c->st;
    if (fijo < 0 && s->ar_w && s->ar_h) h = alto_prop(c, cont); else if (fijo < 0 && cont != w && w > 0 && prop_suya(c) && (s->h_hay || c->ctl == CTL_CANVAS || !wd_attr(c->node, "height") || wd_attr(c->node, "width"))) h = (int)((int64_t)h * cont / w);
    int mn, mx; lim_v(c, cbh, &mn, &mx); c->cont_h = wclamp(h, mn, mx); c->h = c->cont_h + relv(c); c->baseline = -1;
}
/* alto (borde a borde) de c con c->w ya puesto y sin alto impuesto */
static int mide(struct wlay *L, struct wbox *c, int cw, int cbh)
{
    if (c->kind == BK_REPL) { repl_alto(L, c, cw, cbh); desplaza(c); return c->h; }
    int fijo = alto_css(c, cbh), mn, mx; lim_v(c, cbh, &mn, &mx); if (fijo < 0) fijo = alto_prop(c, c->w - relh(c));
    if (c->mw == c->w && c->mcb == cbh) { c->h = c->mh; c->baseline = c->mbase; return c->h; }
    c->cbh = cbh; c->def_h = fijo >= 0 ? wclamp(fijo, mn, mx) : -1; lay_bfc(L, c);
    c->mw = c->lw = c->w; c->mcb = cbh; c->mh = c->h; c->mbase = c->lbase = c->baseline; c->ldh = c->def_h; return c->h;
}
static void coloca2(struct wlay *L, struct wbox *c, int h, int cbh)
{
    int d = wmax(0, h - relv(c)); if (c->kind == BK_REPL) { c->cont_h = d; c->h = h; return; }
    if (c->lw == c->w && (c->ldh == d || (c->ldh < 0 && c->h == h && !depende_alto(c, 0)))) { c->h = h; c->cont_h = d; c->baseline = c->lbase; return; }      /* SOMA_1036: lbase: la de como esta colocado; la de mide() puede ser de otro alto */
    if (c->lw == c->w && !depende_alto(c, 0) && c->mw == c->w) { c->h = h; c->cont_h = d; c->ldh = d; if (c->abs_chain) c->memo.ok = 0; for (struct wbox *a = c->abs_chain; a; a = a->abs_next) lay_abs(L, c, a); return; }   /* solo crece o mengua */
    c->cbh = cbh; c->def_h = d; lay_bfc(L, c); c->lw = c->w; c->ldh = d; c->h = h; c->cont_h = d; c->lbase = c->baseline;
}
static void coloca(struct wlay *L, struct wbox *c, int h, int cbh) { coloca2(L, c, h, cbh); desplaza(c); }   /* el alto definitivo (borde a borde) */
/* SOMA_1122: lo que no se estira se queda con el alto que ha salido de su contenido, y ese no vale para los % de dentro (CSS Flexbox, 9.8): un "height: 100%" ahi es auto. El boton de
 * los avisos de theguardian.com se quedaba en la mitad */
static void asienta(struct wlay *L, struct wbox *c, int h, int cbh) { if (c->kind != BK_REPL && c->lw == c->w && c->ldh < 0 && c->h == h) { c->cont_h = wmax(0, h - relv(c)); c->baseline = c->lbase; desplaza(c); } else coloca(L, c, h, cbh); }
static void reparte(int jc, int libre, int n, int *off, int *extra)    /* justify-content / align-content */
{
    *off = *extra = 0; if (n < 1) return;
    switch (jc) {
    case JC_END: *off = libre; break; case JC_CENTER: *off = libre / 2; break;
    case JC_BETWEEN: if (libre > 0 && n > 1) *extra = libre * 256 / (n - 1); break;
    case JC_AROUND: if (libre > 0) { *extra = libre * 256 / n; *off = libre / n / 2; } else *off = 0; break;
    case JC_EVENLY: if (libre > 0) { *extra = libre * 256 / (n + 1); *off = libre / (n + 1); } break;
    default: break;
    }
}
/* ------------------------------------------------------------ flex */
struct wfx { struct wbox *b; int base, hyp, mn, mx, ex, main, cross, q; int grow, shrink; uint8_t fijo, autos; };
static void flex_reparte(struct wfx *it, int n, int cabe)              /* 9.7: tamanos flexibles; cabe: sitio sin los huecos */
{
    int64_t suma = 0; for (int i = 0; i < n; i++) { it[i].main = it[i].hyp; it[i].q = 0; suma += it[i].hyp + it[i].ex; it[i].fijo = 0; }
    int crece = suma < cabe; if (suma == cabe) return;
    for (int i = 0; i < n; i++) if ((crece ? it[i].grow : it[i].shrink) == 0 || (crece ? it[i].base > it[i].hyp : it[i].base < it[i].hyp)) it[i].fijo = 1;
    int64_t libre0 = cabe; for (int i = 0; i < n; i++) libre0 -= (it[i].fijo ? it[i].main : it[i].base) + it[i].ex;
    for (int v = 0; v <= n; v++) {
        int64_t libre = cabe, sf = 0, sp = 0; int quedan = 0;
        for (int i = 0; i < n; i++) { libre -= (it[i].fijo ? it[i].main : it[i].base) + it[i].ex; if (!it[i].fijo) { quedan++; sf += crece ? it[i].grow : it[i].shrink; sp += (int64_t)it[i].shrink * it[i].base; } }
        if (!quedan) return;
        if (sf < 100) { int64_t q = libre0 * sf / 100; if ((q < 0 ? -q : q) < (libre < 0 ? -libre : libre)) libre = q; }
        int64_t viol = 0, ac = 0, ant = 0;
        for (int i = 0; i < n; i++) {
            if (it[i].fijo) continue;
            int64_t p = crece ? (sf ? libre * it[i].grow : 0) : (sp ? libre * it[i].shrink * it[i].base : 0), d = crece ? sf : sp; if (d < 1) d = 1;
            ac += p; int64_t hasta = ac >= 0 ? (ac + d / 2) / d : -((-ac + d / 2) / d);          /* el redondeo no se acumula */
            int t = it[i].base + (int)(hasta - ant); ant = hasta; int c = wclamp(t, it[i].mn, it[i].mx); it[i].main = c; { int64_t e = p * 64 / d + (int64_t)(it[i].base - c) * 64; it[i].q = c == t && e > -64 && e < 64 ? (int)e : 0; } viol += c - t; it[i].cross = c - t;
        }
        if (!viol) { int alguna = 0; for (int i = 0; i < n; i++) if (!it[i].fijo && it[i].cross) alguna = 1; if (!alguna) return; }
        for (int i = 0; i < n; i++) if (!it[i].fijo && (!viol || (viol > 0 ? it[i].cross > 0 : it[i].cross < 0))) it[i].fijo = 1;
    }
}
static void flex_abs(struct wbox *b, int cw, int ch)                   /* los absolutos sin inset: como si fueran el unico elemento */
{
    const struct wstyle *s = b->st;
    for (struct wbox *c = b->first; c; c = c->next) if (c->flags & BF_ABS) {
        int fila = b->kind == BK_GRID || s->flex_dir < 2, jc = reparto_de(s, b->kind == BK_GRID), al = alinea(s, c), j = jc == JC_CENTER || jc == JC_AROUND || jc == JC_EVENLY ? 1 : jc == JC_END ? 2 : 0, a = al == AI_CENTER ? 1 : al == AI_END ? 2 : 0;
        if (b->kind == BK_GRID) j = (c->st->justify_self ? c->st->justify_self : s->justify_items) == 3 ? 1 : (c->st->justify_self ? c->st->justify_self : s->justify_items) == 2 ? 2 : 0; else if (s->flex_dir & 1) j = 2 - j;
        if (b->kind != BK_GRID && s->flex_wrap == 2) a = 2 - a;                 /* SOMA_1019: las lineas, de abajo arriba */
        c->sx = b->pl + b->bl; c->sy = b->pt + b->bt; c->est_w = cw; c->est_h = ch; c->est_x = (uint8_t)(fila ? j : a); c->est_y = (uint8_t)(fila ? a : j);
    }
}
static int lay_flex(struct wlay *L, struct wbox *b, int cw)
{
    const struct wstyle *s = b->st; int fila = s->flex_dir < 2, inv = s->flex_dir & 1, left = b->pl + b->bl, top = b->pt + b->bt, cbh = b->def_h, minh, maxh; lim_v(b, b->cbh, &minh, &maxh);
    int hueco = fila ? lenv(&s->gap_c, cw, 0) : lenv(&s->gap_r, cbh < 0 ? 0 : cbh, 0), entre = fila ? lenv(&s->gap_r, cbh < 0 ? 0 : cbh, 0) : lenv(&s->gap_c, cw, 0);
    int n = 0; for (struct wbox *c = b->first; c; c = c->next) if (!(c->flags & BF_ABS) && c->kind != BK_TROW) n++;
    if (!n) { flex_abs(b, cw, wmax(cbh, minh)); return 0; }
    struct wfx *it = (struct wfx *)kmalloc(sizeof *it * (size_t)n); if (!it) return 0;
    memset(it, 0, sizeof *it * (size_t)n); int k = 0; for (struct wbox *c = b->first; c; c = c->next) if (!(c->flags & BF_ABS) && c->kind != BK_TROW) { it[k++].b = c; c->flags &= (uint8_t)~BF_FLOAT; }
    for (int i = 1; i < n; i++) { struct wfx t = it[i]; int j = i - 1; while (j >= 0 && it[j].b->st->order > t.b->st->order) { it[j + 1] = it[j]; j--; } it[j + 1] = t; }
    int total = 0;
    for (int i = 0; i < n; i++) { struct wbox *c = it[i].b; edges(c, cw); intrinsic(L, c); rel_pon(c, cw, cbh); const struct wstyle *cs = estilo(c); it[i].grow = cs ? cs->flex_grow : 0; it[i].shrink = cs ? cs->flex_shrink : 100; it[i].autos = (uint8_t)(fila ? c->mauto & 3 : c->mauto >> 2 & 3); }
    if (fila) {
        for (int i = 0; i < n; i++) {
            struct wbox *c = it[i].b; const struct wstyle *cs = estilo(c); int ex = relh(c), q = cs && cs->box_sizing ? ex : 0, esp = -1, rw = 0, rh = 0, altof = alto_css(c, cbh);
            if (cs && cs->width.kind == LK_VAL) esp = wmax(0, lenv(&cs->width, cw, 0) - q); else if (cs && cs->width.kind == LK_MINC) esp = c->imin;
            if (c->kind == BK_REPL) {
                repl_size(L, c, cw, cbh, &rw, &rh); int H = cbh >= 0 && !s->flex_wrap && alinea(s, c) == AI_STRETCH && !(c->mauto & 12) && cs->height.kind == LK_AUTO && estira_flex(c, 1) && (cs->w_hay ? cs->width.kind == LK_AUTO : c->ctl == CTL_CANVAS || !wd_attr(c->node, "width")) && prop_suya(c) && rw > 0 && rh > 0 ? wmax(0, cbh - c->mt - c->mb - relv(c)) : -1;
                if (H >= 0) { int mn, mx; lim_v(c, cbh, &mn, &mx); esp = (int)((int64_t)rw * wclamp(H, mn, mx) / rh); } else if (esp < 0 || cs->max_w.kind == LK_VAL) esp = rw;      /* SOMA_1032: el alto se sabe: el ancho, con su proporcion */
            }
            else if (esp < 0 && altof >= 0 && cs && cs->ar_w) esp = ancho_prop(c, altof);
            else if (esp < 0 && cs && cs->ar_w && cbh >= 0 && !s->flex_wrap && alinea(s, c) == AI_STRETCH && !(c->mauto & 12)) esp = ancho_prop(c, wmax(0, cbh - c->mt - c->mb - relv(c)));
            it[i].base = cs && cs->flex_basis.kind == LK_VAL ? wmax(0, lenv(&cs->flex_basis, cw, 0) - q) : cs && (cs->flex_basis.kind == LK_FIT || cs->flex_basis.kind == LK_MINC) ? (cs->flex_basis.kind == LK_FIT ? c->imax : c->imin) : esp >= 0 ? esp : c->imax;
            lim_h(c, cw, &it[i].mn, &it[i].mx);
            if (!recorta(c) && !(cs && cs->min_w.kind == LK_VAL && (cs->min_w.px || cs->min_w.pct || cs->min_w_hay))) { int m = c->kind != BK_REPL || esp < 0 ? c->imin : cs->width.kind != LK_VAL ? esp : estirable(c) && cs->width.pct ? 0 : wmin(esp, ancho_propio(L, c, cw, cbh)); if (esp >= 0 && esp < m) m = esp; if (m > it[i].mx) m = it[i].mx; if (m > it[i].mn) it[i].mn = m; }
            it[i].hyp = wclamp(it[i].base, it[i].mn, it[i].mx); it[i].ex = ex + c->ml + c->mr;
        }
        int lin[128][3], nl = 0, i0 = 0;                                   /* desde, cuantos, alto */
        while (i0 < n) {
            int i1 = i0; int64_t suma = 0; while (i1 < n) { int m = it[i1].hyp + it[i1].ex + (i1 > i0 ? hueco : 0); if (s->flex_wrap && nl < 127 && i1 > i0 && suma + m > cw) break; suma += m; i1++; }
            flex_reparte(it + i0, i1 - i0, cw - hueco * (i1 - i0 - 1)); int asc = 0, desc = 0, alto = 0;
            for (int i = i0; i < i1; i++) {
                struct wbox *c = it[i].b; c->w = it[i].main + relh(c); cq_pon(c, c->kind == BK_REPL ? 0 : it[i].q); if (c->tab_sub != TS_CELL) { pon_bfc(c); }
                int h = mide(L, c, cw, cbh); it[i].cross = h + c->mt + c->mb;
                if (alinea(s, c) == AI_BASELINE && !(c->mauto & 12)) { int bl = c->mt + (c->baseline >= 0 ? c->baseline : h); if (bl > asc) asc = bl; if (it[i].cross - bl > desc) desc = it[i].cross - bl; } else if (it[i].cross > alto) alto = it[i].cross;
            }
            if (asc + desc > alto) alto = asc + desc;
            lin[nl][0] = i0; lin[nl][1] = i1 - i0; lin[nl][2] = alto; nl++; i0 = i1;
        }
        int natural = entre * (nl - 1); for (int l = 0; l < nl; l++) natural += lin[l][2];
        int ch = cbh >= 0 ? cbh : wclamp(natural, minh, maxh), y = top, ex2 = 0; if (!s->flex_wrap) lin[0][2] = ch;
        else {
            int libre = ch - natural, off; if (!s->ac_hay && libre > 0) { for (int l = 0; l < nl; l++) lin[l][2] += libre / nl + (l < libre % nl); }
            else if (s->ac_hay) { reparte(s->align_content, libre, nl, &off, &ex2); y += off; }
        }
        for (int q = 0; q < nl; q++) {
            int l = s->flex_wrap == 2 ? nl - 1 - q : q, a0 = lin[l][0], m = lin[l][1], alto = lin[l][2], usado = hueco * (m - 1), na = 0, asc = 0, off, extra, yl = y + (ex2 * q + 128) / 256;
            for (int i = a0; i < a0 + m; i++) { usado += it[i].main + it[i].ex; na += (it[i].autos & 1) + (it[i].autos >> 1); struct wbox *c = it[i].b; if (alinea(s, c) == AI_BASELINE && !(c->mauto & 12)) { int bl = c->mt + (c->baseline >= 0 ? c->baseline : c->h); if (bl > asc) asc = bl; } }
            int libre = cw - usado, jc = reparto_de(s, 0), ra = libre > 0 && na ? libre * 256 / na : 0; reparte(libre > 0 && na ? JC_START : jc, libre, m, &off, &extra);
            int64_t x = (int64_t)off * 256; int acm = 0;
            for (int i = a0; i < a0 + m; i++) {
                struct wbox *c = it[i].b; if (ra) { if (it[i].autos & 1) { int v = (acm + ra + 128) / 256 - (acm + 128) / 256; c->ml += v; acm += ra; } if (it[i].autos & 2) { int v = (acm + ra + 128) / 256 - (acm + 128) / 256; c->mr += v; acm += ra; } }
                int px = (int)((x + 128) >> 8); c->x = left + (inv ? cw - px - c->w - c->mr : px + c->ml); x += (int64_t)(c->ml + c->w + c->mr + hueco) * 256 + extra;
                int al = alinea(s, c), h = c->h, fuera = alto - h - c->mt - c->mb; const struct wstyle *cs = estilo(c);
                if (c->mauto & 12) { if (fuera > 0) { if ((c->mauto & 12) == 12) { c->mt += fuera / 2; c->mb += fuera - fuera / 2; } else if (c->mauto & 4) c->mt += fuera; else c->mb += fuera; } c->y = yl + c->mt; asienta(L, c, h, cbh); continue; }
                int est = 0; if (al == AI_STRETCH && !(cs && (cs->height.kind == LK_FIT || cs->height.kind == LK_VAL)) && estira_flex(c, 1) && !(cs && cs->ar_w && cs->width.kind == LK_VAL)) { int mn, mx; lim_v(c, cbh, &mn, &mx); est = 1; h = wclamp(wmax(0, alto - c->mt - c->mb - relv(c)), mn, mx) + relv(c); }
                c->y = yl + c->mt + (al == AI_END ? alto - h - c->mt - c->mb : al == AI_CENTER ? (alto - h - c->mt - c->mb) / 2 : al == AI_BASELINE ? asc - c->mt - (c->baseline >= 0 ? c->baseline : c->h) : 0);
                if (est) coloca(L, c, h, cbh); else asienta(L, c, h, cbh);
            }
            y += alto + entre;
        }
        b->baseline = -1; { const struct wbox *c = it[0].b; if (c->baseline >= 0) b->baseline = c->y + c->baseline; }
        total = ch;
    } else {
        for (int i = 0; i < n; i++) {
            struct wbox *c = it[i].b; const struct wstyle *cs = estilo(c); int al = alinea(s, c), mn, mx, w; lim_h(c, cw, &mn, &mx); int rw = 0, rh = 0, hueco_w = wmax(0, cw - c->ml - c->mr - relh(c)), altof = alto_css(c, cbh);
            if (c->kind == BK_REPL) { repl_size(L, c, cw, cbh, &rw, &rh); w = cs->width.kind != LK_VAL && al == AI_STRETCH && !(c->mauto & 3) && estira_flex(c, 0) && cs->width.kind != LK_FIT && cs->width.kind != LK_MINC ? hueco_w : rw; }
            else if (cs && cs->width.kind == LK_VAL) w = wmax(0, lenv(&cs->width, cw, 0) - (cs->box_sizing ? relh(c) : 0));
            else if (cs && cs->width.kind == LK_MINC) w = c->imin; else if (altof >= 0 && cs && cs->ar_w) w = ancho_prop(c, altof);
            else if (al == AI_STRETCH && !(c->mauto & 3) && !(cs && cs->width.kind == LK_FIT)) w = hueco_w; else w = cs && cs->width.kind == LK_FIT && cs->width.px ? c->imax : wmin(wmax(c->imin, hueco_w), c->imax);
            c->w = wclamp(w, mn, mx) + relh(c); pon_bfc(c);
            int nat = -1, esp = altof, q = cs && cs->box_sizing ? relv(c) : 0; if (esp < 0 && c->kind != BK_REPL) esp = alto_prop(c, c->w - relh(c));
            int bas = cs && cs->flex_basis.kind == LK_VAL && !(cbh < 0 && (cs->flex_basis.pct || !cs->flex_basis.px)) ? wmax(0, lenv(&cs->flex_basis, wmax(0, cbh), 0) - q) : -1;
            lim_v(c, cbh, &it[i].mn, &it[i].mx); int automin = !recorta(c) && !(cs && cs->min_h.kind == LK_VAL && (cs->min_h.px || cs->min_h.pct || cs->min_h_hay));
            if (bas < 0 && esp >= 0 && cs && cs->flex_basis.kind == LK_VAL && c->kind != BK_REPL) {      /* SOMA_1122: flex: 1 en una columna sin alto: la base es el contenido, no el height que diga */
                c->cbh = cbh; c->def_h = -1; lay_bfc(L, c); c->lw = c->w; c->ldh = -1; c->lbase = c->baseline; bas = nat = c->h - relv(c); }
            if (bas < 0 && esp >= 0) bas = esp;
            if (nat < 0 && (bas < 0 || (automin && !(esp >= 0 && esp == 0)))) { nat = mide(L, c, cw, cbh) - relv(c); if (bas < 0) bas = nat; }
            if (automin && esp > bas && nat > bas && c->kind != BK_REPL && c->ldh >= 0) {      /* SOMA_1122: y lo minimo, tambien el contenido, sin contar su height */
                c->cbh = cbh; c->def_h = -1; lay_bfc(L, c); c->lw = c->w; c->ldh = -1; c->lbase = c->baseline; nat = c->h - relv(c); }
            if (automin) { int m = nat >= 0 ? nat : 0; if (esp >= 0) m = wmin(esp, m); if (m > it[i].mx) m = it[i].mx; if (m > it[i].mn) it[i].mn = m; }
            it[i].base = bas; it[i].hyp = wclamp(bas, it[i].mn, it[i].mx); it[i].ex = relv(c) + c->mt + c->mb;
        }
        int natural = hueco * (n - 1), na = 0, off, extra; for (int i = 0; i < n; i++) { natural += it[i].hyp + it[i].ex; na += (it[i].autos & 1) + (it[i].autos >> 1); }
        int ch = cbh >= 0 ? cbh : wclamp(natural, minh, maxh);
        /* SOMA_1098_ENCAJE: si hay que encoger, lo minimo de un item con height es lo que ocupa su contenido, no ese height (4.5: "height: 100%" al lado de una foto: las tarjetas de renfe.com) */
        if (natural > ch) for (int i = 0; i < n; i++) {
            struct wbox *c = it[i].b; const struct wstyle *cs = estilo(c); int esp = alto_css(c, cbh), mn, mx;
            if (!cs || c->kind == BK_REPL || esp <= 0 || !it[i].shrink || recorta(c) || it[i].mn < esp || (cs->min_h.kind == LK_VAL && (cs->min_h.px || cs->min_h.pct || cs->min_h_hay))) continue;
            lim_v(c, cbh, &mn, &mx); c->cbh = cbh; c->def_h = -1; lay_bfc(L, c); c->lw = c->w; c->ldh = -1; c->lbase = c->baseline;
            it[i].mn = wclamp(wmin(esp, wmax(0, c->h - relv(c))), mn, mx);
        }
        flex_reparte(it, n, ch - hueco * (n - 1));
        int usado = hueco * (n - 1); for (int i = 0; i < n; i++) usado += it[i].main + it[i].ex;
        int libre = ch - usado, ra = libre > 0 && na ? libre * 256 / na : 0, acm = 0; reparte(libre > 0 && na ? JC_START : reparto_de(s, 0), libre, n, &off, &extra); int64_t y = (int64_t)off * 256;
        for (int i = 0; i < n; i++) {
            struct wbox *c = it[i].b; int h = it[i].main + relv(c), al = alinea(s, c), fuera;
            if (cbh < 0 && ch == natural && c->lw == c->w && c->ldh < 0 && c->h == h) { } else coloca(L, c, h, ch);
            if (ra) { if (it[i].autos & 1) { int v = (acm + ra + 128) / 256 - (acm + 128) / 256; c->mt += v; acm += ra; } if (it[i].autos & 2) { int v = (acm + ra + 128) / 256 - (acm + 128) / 256; c->mb += v; acm += ra; } }
            int py = (int)((y + 128) >> 8); c->y = top + (inv ? ch - py - c->h - c->mb : py + c->mt); y += (int64_t)(c->mt + c->h + c->mb + hueco) * 256 + extra;
            fuera = cw - c->w - c->ml - c->mr; if ((c->mauto & 3) && fuera > 0) { if ((c->mauto & 3) == 3) { c->ml += fuera / 2; c->mr += fuera - fuera / 2; } else if (c->mauto & 1) c->ml += fuera; else c->mr += fuera; fuera = 0; }
            c->x = left + c->ml + (c->mauto & 3 ? 0 : al == AI_END ? fuera : al == AI_CENTER ? fuera / 2 : 0);
        }
        b->baseline = it[0].b->baseline >= 0 ? it[0].b->y + it[0].b->baseline : -1; total = ch;
    }
    kfree(it); flex_abs(b, cw, total); return total;
}

/* ------------------------------------------------------------ rejilla */
#define RJ_COL 64
#define RJ_FIL 1024
struct wpis { struct wlen mn, mx; int base, lim; uint8_t inf; };        /* base y lim en Q6 */
struct writ { struct wbox *b; int c0, cs, r0, rs; int a[2], z[2]; };     /* a: contribucion minima (la que cuenta con min: auto y la de min-content); z: max-content; Q6 */
#define Q6(x) ((x) * 64)
static int pis_fijo(const struct wlen *l, int cabe) { return l->kind == LK_VAL && !(l->pct && cabe < 0); }
/* 12.3 a 12.8: tamano de las pistas de un eje. cabe < 0: sin limite. que: para items, 0 columnas, 1 filas. estira: las auto se reparten lo que sobra */
static void pistas(struct wpis *t, int nt, struct writ *it, int n, int eje, int cabe, int hueco, int estira, int solo_min)
{
    for (int i = 0; i < nt; i++) { t[i].base = pis_fijo(&t[i].mn, cabe) ? Q6(lenv(&t[i].mn, wmax(cabe, 0), 0)) : 0; t[i].inf = 0; if (t[i].mx.kind == LK_FR) t[i].lim = t[i].base; else if (pis_fijo(&t[i].mx, cabe)) t[i].lim = Q6(lenv(&t[i].mx, wmax(cabe, 0), 0)); else { t[i].lim = t[i].base; t[i].inf = 1; } if (t[i].lim < t[i].base) t[i].lim = t[i].base; }
    for (int tramo = 1; tramo <= nt; tramo++) {
        int hay = 0;
        for (int fl = 0; fl < 2; fl++) for (int q = 0; q < n; q++) {
            int c0 = eje ? it[q].r0 : it[q].c0, cs = eje ? it[q].rs : it[q].cs; if (cs > tramo) hay = 1;
            if (cs != tramo || c0 + cs > nt) continue;
            int nfr = 0; for (int i = c0; i < c0 + cs; i++) nfr += t[i].mx.kind == LK_FR;
            if ((nfr > 0) != (fl == 1)) continue;
            int64_t sb = 0, sl = 0; int ni = 0, nmax = 0, nx = 0; const int hs = Q6(hueco * (cs - 1));
            for (int i = c0; i < c0 + cs; i++) { sb += t[i].base; sl += t[i].lim; int in = !pis_fijo(&t[i].mn, cabe) && (!nfr || t[i].mx.kind == LK_FR); ni += in; if (in && t[i].mn.kind == LK_MAXC) nmax++; if (!pis_fijo(&t[i].mx, cabe) && t[i].mx.kind != LK_FR) nx++; }
            if (ni) {                                                          /* bases */
                int a = it[q].a[0]; for (int i = c0; i < c0 + cs; i++) if (t[i].mn.kind == LK_MINC && it[q].a[1] > a) a = it[q].a[1];
                if (cs == 1 && t[c0].mn.kind == LK_AUTO && t[c0].mx.kind != LK_FR && !t[c0].inf && a > t[c0].lim) a = t[c0].lim;   /* minmax(auto, 200px) */
                int64_t f = a - sb - hs; if (f > 0) { int k = 0; for (int i = c0; i < c0 + cs; i++) if (!pis_fijo(&t[i].mn, cabe) && (!nfr || t[i].mx.kind == LK_FR)) { int v = (int)(f / ni + (k++ < f % ni)); t[i].base += v; } }
                if (nmax) { sb = 0; for (int i = c0; i < c0 + cs; i++) sb += t[i].base; f = it[q].z[0] - sb - hs; if (f > 0) for (int i = c0; i < c0 + cs; i++) if (t[i].mn.kind == LK_MAXC) t[i].base += (int)(f / nmax); }
                for (int i = c0; i < c0 + cs; i++) if (t[i].lim < t[i].base) t[i].lim = t[i].base;
            }
            if (nx && !nfr) {                                                  /* topes. SOMA_1009: si cruza una fr, lo que falte es cosa de la fr */
                sl = 0; for (int i = c0; i < c0 + cs; i++) sl += t[i].lim;
                int todo_min = 1; for (int i = c0; i < c0 + cs; i++) if (t[i].inf && t[i].mx.kind != LK_MINC) todo_min = 0;
                int64_t f = (todo_min ? it[q].a[1] : it[q].z[0]) - sl - hs; if (f > 0) for (int i = c0; i < c0 + cs; i++) if (!pis_fijo(&t[i].mx, cabe) && t[i].mx.kind != LK_FR && (todo_min || t[i].mx.kind != LK_MINC)) { int nn = 0; for (int j = c0; j < c0 + cs; j++) nn += !pis_fijo(&t[j].mx, cabe) && t[j].mx.kind != LK_FR && (todo_min || t[j].mx.kind != LK_MINC); int v = t[i].lim + (int)(f / nn); if (t[i].mx.kind == LK_FITC && !(t[i].mx.pct && cabe < 0)) { int m = Q6(lenv(&(struct wlen){ .px = t[i].mx.px, .pct = t[i].mx.pct, .pf = t[i].mx.pf, .kind = LK_VAL }, wmax(cabe, 0), 0)); if (v > m) v = wmax(t[i].base, m); } t[i].lim = v; }
            }
        }
        if (!hay) break;
    }
    int64_t suma = Q6(hueco * (nt - 1)); int nfr = 0; for (int i = 0; i < nt; i++) { suma += t[i].base; nfr += t[i].mx.kind == LK_FR; }
    if (solo_min) return;
    if (cabe < 0) { for (int i = 0; i < nt; i++) if (t[i].mx.kind != LK_FR) t[i].base = t[i].lim; }       /* todo lo que pidan */
    else { int64_t f = Q6(cabe) - suma; for (int v = 0; v < 40 && f > 0; v++) { int m = 0; for (int i = 0; i < nt; i++) m += t[i].mx.kind != LK_FR && t[i].base < t[i].lim; if (!m) break; int64_t g = f / m; if (g < 1) g = 1; for (int i = 0; i < nt && f > 0; i++) if (t[i].mx.kind != LK_FR && t[i].base < t[i].lim) { int64_t d = wmin((int)(g > 2000000000 ? 2000000000 : g), t[i].lim - t[i].base); if (d > f) d = f; t[i].base += (int)d; f -= d; } } }
    if (nfr) {
        int64_t uno = 0;                                                       /* lo que vale 1fr, Q6 por centesima en Q8 */
        if (cabe >= 0) {
            uint8_t fuera[RJ_FIL]; memset(fuera, 0, (size_t)nt);
            for (int v = 0; v <= nt; v++) { int64_t f = Q6(cabe) - Q6(hueco * (nt - 1)), s = 0; for (int i = 0; i < nt; i++) if (t[i].mx.kind == LK_FR && !fuera[i]) s += t[i].mx.px; else f -= t[i].base; if (f < 0) f = 0; if (s < 100) s = 100; uno = f * 256 / s; int otra = 0; for (int i = 0; i < nt; i++) if (t[i].mx.kind == LK_FR && !fuera[i] && uno * t[i].mx.px / 256 < t[i].base) { fuera[i] = 1; otra = 1; } if (!otra) break; }
        } else {
            for (int i = 0; i < nt; i++) if (t[i].mx.kind == LK_FR) { int64_t u = (int64_t)t[i].base * 256 / wmax(100, t[i].mx.px); if (u > uno) uno = u; }
            for (int q = 0; q < n; q++) { int c0 = eje ? it[q].r0 : it[q].c0, cs = eje ? it[q].rs : it[q].cs; int64_t s = 0, f = it[q].z[0] - Q6(hueco * (cs - 1)); if (c0 + cs > nt) continue; for (int i = c0; i < c0 + cs; i++) if (t[i].mx.kind == LK_FR) s += t[i].mx.px; else f -= t[i].base; if (!s || f <= 0) continue; int64_t u = f * 256 / wmax((int)s, 100); if (u > uno) uno = u; }
        }
        for (int i = 0; i < nt; i++) if (t[i].mx.kind == LK_FR) { int64_t v = uno * t[i].mx.px / 256; if (v > t[i].base) t[i].base = (int)(v > 2000000000 ? 2000000000 : v); }
    }
    if (cabe >= 0 && estira) { suma = Q6(hueco * (nt - 1)); int m = 0; for (int i = 0; i < nt; i++) { suma += t[i].base; m += t[i].mx.kind == LK_AUTO; } int64_t f = Q6(cabe) - suma; if (m && f > 0) for (int i = 0; i < nt; i++) if (t[i].mx.kind == LK_AUTO) t[i].base += (int)(f / m); }
}
static void pis_auto(struct wpis *t) { memset(t, 0, sizeof *t); t->mn.kind = t->mx.kind = LK_AUTO; }
static void pis_de(struct wpis *t, const struct wpista *p) { memset(t, 0, sizeof *t); t->mn = p->mn; t->mx = p->mx; if (t->mn.kind == LK_FR) t->mn.kind = LK_AUTO; }
/* las pistas escritas, con repeat(auto-fill) ya repetido segun el sitio. Devuelve cuantas */
static int pis_plantilla(const struct wpistas *g, struct wpis *t, int max, int cabe, int hueco, int *rep_k)
{
    int n = 0; *rep_k = 1; if (!g) return 0;
    if (g->rep_n) {
        int fijo = 0, una = 0; for (int i = 0; i < g->n; i++) { const struct wlen *l = pis_fijo(&g->p[i].mx, cabe) ? &g->p[i].mx : &g->p[i].mn; int v = pis_fijo(l, cabe) ? lenv(l, wmax(cabe, 0), 0) : 0; if (pis_fijo(&g->p[i].mn, cabe)) v = wmax(v, lenv(&g->p[i].mn, wmax(cabe, 0), 0)); if (i >= g->rep_at && i < g->rep_at + g->rep_n) una += wmax(v, 1) + hueco; else fijo += v + hueco; }
        int k = cabe >= 0 ? (cabe + hueco - fijo) / wmax(1, una) : 1; if (k < 1) k = 1; while (k > 1 && g->n - g->rep_n + k * g->rep_n > max) k--;
        *rep_k = k;
    }
    for (int i = 0; i < g->n && n < max; i++) { if (g->rep_n && i == g->rep_at) { for (int k = 0; k < *rep_k; k++) for (int j = 0; j < g->rep_n && n < max; j++) pis_de(&t[n++], &g->p[g->rep_at + j]); i += g->rep_n - 1; continue; } pis_de(&t[n++], &g->p[i]); }
    return n;
}
static int linea_de(const struct wstyle *s, int eje, const char *nom, int fin, const struct garea *ar, int na, const struct wpistas *g, int rep_k)   /* linea (desde 1) con ese nombre; 0 = no hay */
{
    struct wstyle t; struct wgx x; memset(&x, 0, sizeof x); x.areas = s->gx ? s->gx->areas : 0; if (eje) x.rnames = g ? g->nom : 0; else x.cnames = g ? g->nom : 0; t.gx = &x;
    return grid_line_named(&t, nom, eje, fin, ar, na, g && g->rep_n ? g->rep_at : -1, g ? g->rep_n : 0, rep_k);
}
/* 6.6: el minimo automatico de lo que cruza varias pistas es cero si alguna es fr (SOMA_1009) */
static int cruza_fr(const struct wpis *t, int c0, int cs, int nt) { if (cs < 2) return 0; for (int i = c0; i < c0 + cs && i < nt; i++) if (t[i].mx.kind == LK_FR) return 1; return 0; }
static uint64_t mas_c(int c0, int cs) { return (cs >= 64 ? ~0ull : (1ull << cs) - 1) << c0; }
struct wrej { struct wpis *col, *fil; int nc, nf; struct writ *it; int n, nv; };      /* nv: tras los n de verdad, los de dentro de cada subgrid: cuentan para las columnas de esta */
/* SOMA_1098_ENCAJE: grid-template-columns/rows: subgrid (idealo.es, las fichas de muchas tiendas): c usa en ese eje las pistas de la rejilla de fuera */
static int es_sub(const struct wbox *c, int e) { return c->kind == BK_GRID && !(c->flags & (BF_ANON | BF_ABS)) && c->st->gt[e] && c->st->gt[e]->sub && c->parent && c->parent->kind == BK_GRID; }
static int hueco_de(const struct wbox *b, int e, int cabe) { int v = lenv(e ? &b->st->gap_r : &b->st->gap_c, wmax(0, cabe), 0); return !(b->st->gap_hay & (e ? 1 : 2)) && b->subn[e] ? b->subg[e] : v; }
/* a c, sus pistas: t son las de fuera que ocupa */
static void sub_pon(struct wlay *L, struct wbox *c, int e, const struct wpis *t, int n, int hueco)
{
    if (c->subc[e] < n) { c->subt[e] = (int32_t *)wa_alloc(&L->ar, sizeof(int32_t) * (uint32_t)n); c->subc[e] = c->subt[e] ? n : 0; if (c->subt[e]) memset(c->subt[e], 0xFF, sizeof(int32_t) * (size_t)n); }
    if (!c->subt[e]) return;
    c->subn[e] = n; c->subg[e] = hueco; int d = Q6(hueco - hueco_de(c, e, -1)) / 2;
    for (int i = 0; i < n; i++) { int v = t[i].base + (i ? d : 0) + (i < n - 1 ? d : 0); if (!i) v -= Q6(e ? c->mt + c->bt + c->pt : c->ml + c->bl + c->pl); if (i == n - 1) v -= Q6(e ? c->mb + c->bb + c->pb : c->mr + c->br + c->pr); if (v < 0) v = 0; if (c->subt[e][i] != v) { c->subt[e][i] = v; c->mw = c->lw = -1; } }
}
static void sub_coge(const struct wbox *b, int e, struct wpis *t, int n) { for (int i = 0; i < n; i++) { memset(&t[i], 0, sizeof t[i]); t[i].base = t[i].lim = i < b->subn[e] ? b->subt[e][i] : 0; } }
static void rej_suelta(struct wrej *R) { kfree(R->it); kfree(R->col); kfree(R->fil); }
/* coloca los elementos (8.5) y monta las pistas. cw < 0: para saber cuanto pide */
static int rej_monta(struct wlay *L, struct wbox *b, int cw, int ch, struct wrej *R)
{
    const struct wstyle *s = b->st; int gc = hueco_de(b, 0, cw), gr = hueco_de(b, 1, ch), n = 0, kc, kf; const int sc = es_sub(b, 0) ? b->subn[0] : 0, sf = es_sub(b, 1) ? b->subn[1] : 0; memset(R, 0, sizeof *R);
    for (struct wbox *c = b->first; c; c = c->next) if (!(c->flags & BF_ABS) && c->kind != BK_TROW) n++;
    R->it = (struct writ *)kmalloc(sizeof(struct writ) * (size_t)(n + 1)); R->col = (struct wpis *)kmalloc(sizeof(struct wpis) * RJ_COL); R->fil = (struct wpis *)kmalloc(sizeof(struct wpis) * RJ_FIL); uint64_t *oc = (uint64_t *)kmalloc(8u * RJ_FIL);
    if (!R->it || !R->col || !R->fil || !oc) { if (R->it) kfree(R->it); if (R->col) kfree(R->col); if (R->fil) kfree(R->fil); if (oc) kfree(oc); return 0; }
    memset(R->it, 0, sizeof(struct writ) * (size_t)(n + 1)); memset(oc, 0, 8u * RJ_FIL); struct writ *it = R->it; int k = 0;
    for (struct wbox *c = b->first; c; c = c->next) if (!(c->flags & BF_ABS) && c->kind != BK_TROW) { it[k++].b = c; c->flags &= (uint8_t)~BF_FLOAT; }
    for (int i = 1; i < n; i++) { struct writ t = it[i]; int j = i - 1; while (j >= 0 && it[j].b->st->order > t.b->st->order) { it[j + 1] = it[j]; j--; } it[j + 1] = t; }
    struct garea ar[24]; int na = 0, af = 0, ac = 0; if (s->gx && s->gx->areas) na = grid_areas_parse(s->gx->areas, ar, 24, &af, &ac);
    int nc = pis_plantilla(s->gt[0], R->col, RJ_COL, cw, gc, &kc), nf = pis_plantilla(s->gt[1], R->fil, RJ_FIL, ch, gr, &kf), ec, ef, porcol = s->grid_flow & 1, denso = s->grid_flow & 2;
    if (sc) for (nc = 0; nc < sc && nc < RJ_COL; nc++) pis_auto(&R->col[nc]);
    if (sf) for (nf = 0; nf < sf && nf < RJ_FIL; nf++) pis_auto(&R->fil[nf]);
    for (; nc < ac && nc < RJ_COL; nc++) { if (s->gt[2]) pis_de(&R->col[nc], &s->gt[2]->p[(nc) % s->gt[2]->n]); else pis_auto(&R->col[nc]); }
    for (; nf < af && nf < RJ_FIL; nf++) { if (s->gt[3]) pis_de(&R->fil[nf], &s->gt[3]->p[(nf) % s->gt[3]->n]); else pis_auto(&R->fil[nf]); }
    ec = nc; ef = nf;
    for (int i = 0; i < n; i++) {
        const struct wstyle *cs = it[i].b->flags & BF_ANON ? 0 : it[i].b->st; int p[2] = { -1, -1 }, t[2] = { 1, 1 };
        if (cs && cs->garea) for (int a = 0; a < na; a++) if (ar[a].nl == (int)wu_strlen(cs->garea) && !memcmp(ar[a].name, cs->garea, (size_t)ar[a].nl)) { p[1] = ar[a].r0; p[0] = ar[a].c0; t[1] = ar[a].r1 - ar[a].r0; t[0] = ar[a].c1 - ar[a].c0; break; }
        for (int e = 0; cs && e < 2; e++) {
            if (p[e] >= 0) continue;
            int a = cs->gs[e], z = cs->ge[e], sp = cs->gsp[e] ? cs->gsp[e] : (!e && cs->col_span > 1 ? cs->col_span : 0), tl = (e ? ef : ec) + 1; const struct wpistas *g = s->gt[e]; const char *na0 = cs->gx ? cs->gx->nm[e * 2] : 0, *na1 = cs->gx ? cs->gx->nm[e * 2 + 1] : 0;
            if (!na0 && !na1 && cs->garea && !a && !z) na0 = na1 = cs->garea;
            if (na0) { int l = linea_de(s, e, na0, 0, ar, na, g, e ? kf : kc); if (l > 0) a = l; }
            if (na1) { int l = linea_de(s, e, na1, 1, ar, na, g, e ? kf : kc); if (l > 0) z = l; }
            if (a < 0) a = wmax(1, tl + a + 1);
            if (z < 0) z = wmax(1, tl + z + 1);
            if (a > 0 && z > 0) { if (z < a) { int q = a; a = z; z = q; } if (z == a) z = a + 1; p[e] = a - 1; t[e] = z - a; }
            else if (a > 0) { p[e] = a - 1; t[e] = sp ? sp : 1; } else if (z > 0) { t[e] = sp ? sp : 1; p[e] = wmax(0, z - 1 - t[e]); } else if (sp) t[e] = sp;
        }
        t[0] = wclamp(t[0], 1, RJ_COL); t[1] = wclamp(t[1], 1, 200); if (p[0] >= 0) { p[0] = wmin(p[0], RJ_COL - 1); if (p[0] + t[0] > RJ_COL) t[0] = RJ_COL - p[0]; } if (p[1] >= 0) p[1] = wmin(p[1], RJ_FIL - 201);
        if (sc) { t[0] = wmin(t[0], sc); if (p[0] >= 0) p[0] = wmin(p[0], sc - t[0]); }
        if (sf) { t[1] = wmin(t[1], sf); if (p[1] >= 0) p[1] = wmin(p[1], sf - t[1]); }
        it[i].c0 = p[0]; it[i].cs = t[0]; it[i].r0 = p[1]; it[i].rs = t[1];
        if (p[0] >= 0) nc = wmax(nc, p[0] + t[0]); else if (!porcol) nc = wmax(nc, t[0]);
        if (p[1] >= 0) nf = wmax(nf, p[1] + t[1]); else if (porcol) nf = wmax(nf, t[1]);
    }
    if (nc < 1) nc = 1;
    if (nf < 1) nf = 1;
#define LIBRE(r, c, i) ({ uint64_t m_ = mas_c(c, it[i].cs); int ok_ = 1; for (int y_ = (r); y_ < (r) + it[i].rs && y_ < RJ_FIL; y_++) if (oc[y_] & m_) { ok_ = 0; break; } ok_; })
#define MARCA(i) do { uint64_t m_ = mas_c(it[i].c0, it[i].cs); for (int y_ = it[i].r0; y_ < it[i].r0 + it[i].rs && y_ < RJ_FIL; y_++) oc[y_] |= m_; } while (0)
    for (int i = 0; i < n; i++) if (it[i].c0 >= 0 && it[i].r0 >= 0) MARCA(i);
    for (int i = 0; i < n; i++) {                                            /* fijos en el eje que manda */
        if (!porcol && it[i].r0 >= 0 && it[i].c0 < 0) { int c = 0; while (c + it[i].cs <= RJ_COL && !LIBRE(it[i].r0, c, i)) c++; if (c + it[i].cs > RJ_COL) c = 0; it[i].c0 = c; nc = wmax(nc, c + it[i].cs); MARCA(i); }
        else if (porcol && it[i].c0 >= 0 && it[i].r0 < 0) { int r = 0; while (r + it[i].rs < RJ_FIL && !LIBRE(r, it[i].c0, i)) r++; it[i].r0 = r; nf = wmax(nf, r + it[i].rs); MARCA(i); }
    }
    int cr = 0, cc = 0;
    for (int i = 0; i < n; i++) {
        if (it[i].c0 >= 0 && it[i].r0 >= 0) continue;
        if (denso) { cr = 0; cc = 0; }
        if (!porcol) {
            if (it[i].c0 >= 0) { if (it[i].c0 < cc) cr++; cc = it[i].c0; while (cr + it[i].rs < RJ_FIL && !LIBRE(cr, cc, i)) cr++; }
            else for (;;) { if (cc + it[i].cs > nc) { cc = 0; cr++; } if (cr + it[i].rs >= RJ_FIL || LIBRE(cr, cc, i)) break; cc++; }
        } else {
            if (it[i].r0 >= 0) { if (it[i].r0 < cr) cc++; cr = it[i].r0; while (cc + it[i].cs < RJ_COL && !LIBRE(cr, cc, i)) cc++; }
            else for (;;) { if (cr + it[i].rs > nf) { cr = 0; cc++; } if (cc + it[i].cs >= RJ_COL || LIBRE(cr, cc, i)) break; cr++; }
        }
        if (cr + it[i].rs > RJ_FIL) cr = RJ_FIL - it[i].rs;
        if (cc + it[i].cs > RJ_COL) cc = RJ_COL - it[i].cs;
        it[i].c0 = cc; it[i].r0 = cr; MARCA(i); nc = wmax(nc, cc + it[i].cs); nf = wmax(nf, cr + it[i].rs); if (!porcol) cc += it[i].cs; else cr += it[i].rs;
    }
    kfree(oc); nc = wmin(nc, RJ_COL); nf = wmin(nf, RJ_FIL);
    if (sc) { nc = wmin(sc, RJ_COL); for (int i = 0; i < n; i++) it[i].c0 = wmin(it[i].c0, nc - it[i].cs); }         /* un subgrid no tiene pistas de mas */
    if (sf) { nf = wmin(sf, RJ_FIL); for (int i = 0; i < n; i++) it[i].r0 = wmin(it[i].r0, nf - it[i].rs); }
    for (int i = ec; i < nc; i++) { if (s->gt[2] && s->gt[2]->n) pis_de(&R->col[i], &s->gt[2]->p[(i - ec) % s->gt[2]->n]); else pis_auto(&R->col[i]); }
    for (int i = ef; i < nf; i++) { if (s->gt[3] && s->gt[3]->n) pis_de(&R->fil[i], &s->gt[3]->p[(i - ef) % s->gt[3]->n]); else pis_auto(&R->fil[i]); }
    if (s->gt[0] && s->gt[0]->rep_fit) {                                     /* auto-fit: las repetidas que se quedan vacias desaparecen */
        for (int i = s->gt[0]->rep_at; i < s->gt[0]->rep_at + kc * s->gt[0]->rep_n && i < nc; i++) { int u = 0; for (int q = 0; q < n; q++) if (it[q].c0 <= i && i < it[q].c0 + it[q].cs) u = 1; if (!u) { memset(&R->col[i], 0, sizeof R->col[i]); R->col[i].mn.kind = R->col[i].mx.kind = LK_VAL; R->col[i].inf = 2; } }
    }
    R->nc = nc; R->nf = nf; R->n = n;
    for (int i = 0; i < n; i++) for (int e = 0; e < 2; e++) if (es_sub(it[i].b, e)) { it[i].b->subn[e] = e ? it[i].rs : it[i].cs; it[i].b->subg[e] = e ? gr : gc; }
    for (int i = 0; i < n; i++) { struct wbox *c = it[i].b; intrinsic(L, c); int a, z; outer_mm(c, &a, &z); const struct wstyle *cs = estilo(c); it[i].z[0] = Q6(z); it[i].a[1] = Q6(a); int m = a; if (recorta(c) || cruza_fr(R->col, it[i].c0, it[i].cs, nc) || (cs && cs->min_w.kind == LK_VAL && cs->min_w_hay)) m = wmin(a, hextra(c) + hmargin(c) + (cs && cs->min_w.kind == LK_VAL && !cs->min_w.pct ? wmax(0, cs->min_w.px - (cs->box_sizing ? hextra(c) : 0)) : 0)); if (cs && cs->width.kind == LK_VAL && !cs->width.pct) m = a; it[i].a[0] = Q6(m); }
    for (int i = 0; i < n; i++) {                                            /* lo de dentro de un subgrid pide sitio en las columnas de fuera */
        struct wbox *c = it[i].b; struct wrej S; if (es_sub(c, 0)) edges(c, wmax(0, cw));
        if (!es_sub(c, 0) || web_stack_left() < 6000 || !rej_monta(L, c, -1, -1, &S)) continue;
        int k = S.n + S.nv; struct writ *m = (struct writ *)kmalloc(sizeof(struct writ) * (size_t)(n + R->nv + k + 1));
        if (m) {
            memcpy(m, R->it, sizeof(struct writ) * (size_t)(n + R->nv)); int g = gc - hueco_de(c, 0, -1);
            for (int q = 0; q < k; q++) { struct writ *w = &m[n + R->nv + q]; *w = S.it[q]; int x = (w->c0 ? -g / 2 : c->ml + c->bl + c->pl) + (w->c0 + w->cs < S.nc ? -g / 2 : c->mr + c->br + c->pr); for (int v = 0; v < 2; v++) { w->a[v] = wmax(0, w->a[v] + Q6(x)); w->z[v] = wmax(0, w->z[v] + Q6(x)); } w->c0 += it[i].c0; }
            m[i].a[0] = m[i].a[1] = m[i].z[0] = Q6(hextra(c) + hmargin(c)); kfree(R->it); R->it = it = m; R->nv += k;
        }
        rej_suelta(&S);
    }
    return 1;
}
static void pst_guarda(struct wlay *L, struct wbox *b, int k, const struct wpis *t, int n) { if (n > 200) n = 200; if (b->npst[k] < n) b->pst[k] = (int32_t *)wa_alloc(&L->ar, sizeof(int32_t) * (uint32_t)n); b->npst[k] = b->pst[k] ? n : 0; for (int i = 0; i < b->npst[k]; i++) b->pst[k][i] = (int32_t)t[i].base; }
static void rej_vacias(const struct wrej *R, int vac[RJ_COL], int *nv) { *nv = 0; for (int i = 0; i < R->nc; i++) { vac[i] = R->col[i].inf == 2 && R->col[i].mx.kind == LK_VAL; *nv += vac[i]; } }
static void rej_intr(struct wlay *L, struct wbox *b, int *mn, int *mx)      /* lo que pide a lo ancho */
{
    struct wrej R; *mn = *mx = 0; if (!rej_monta(L, b, -1, -1, &R)) return;
    int g = hueco_de(b, 0, -1), vac[RJ_COL], nv; rej_vacias(&R, vac, &nv); for (int v = 0; v < 2; v++) { pistas(R.col, R.nc, R.it, R.n + R.nv, 0, -1, g, 0, v == 0); int64_t t = Q6(g * (R.nc - nv - 1)); for (int i = 0; i < R.nc; i++) t += R.col[i].base; int r = (int)((t + 63) >> 6); if (v) *mx = r; else *mn = r; }
    rej_suelta(&R);
}
static int lay_grid(struct wlay *L, struct wbox *b, int cw)
{
    const struct wstyle *s = b->st; struct wrej R; int left = b->pl + b->bl, top = b->pt + b->bt, cbh = b->def_h, minh, maxh; lim_v(b, b->cbh, &minh, &maxh);
    int alto0 = cbh >= 0 ? cbh : minh > 0 ? minh : -1;
    if (!rej_monta(L, b, cw, alto0 >= 0 ? alto0 : maxh != BIG ? maxh : -1, &R)) return 0;
    const int sc = es_sub(b, 0) && b->subt[0] && b->subn[0], sf = es_sub(b, 1) && b->subt[1] && b->subn[1];
    int gc = hueco_de(b, 0, cw), gr = hueco_de(b, 1, cbh), vac[RJ_COL], nv; rej_vacias(&R, vac, &nv);
    if (!R.n) { int t = 0; if (s->gt[1]) { pistas(R.fil, R.nf, R.it, 0, 1, cbh, gr, 0, 0); for (int i = 0; i < R.nf; i++) t += R.fil[i].base; t = (t + 32) / 64 + gr * (R.nf - 1); } rej_suelta(&R); flex_abs(b, cw, wmax(wmax(cbh, minh), t)); return wmax(t, minh); }
    if (sc) sub_coge(b, 0, R.col, R.nc); else pistas(R.col, R.nc, R.it, R.n + R.nv, 0, cw + gc * nv, gc, !s->jc_hay, 0);
    struct writ *itf = R.it; int nif = R.n;                                  /* los de las filas: los de dentro de un subgrid cuentan en la suya */
    int64_t X[RJ_COL + 1], x = 0; { int64_t t = Q6(gc * (R.nc - nv - 1)); for (int i = 0; i < R.nc; i++) t += R.col[i].base; int off, extra; reparte(s->jc_hay ? reparto_de(s, 1) : JC_START, cw - (int)((t + 32) >> 6), R.nc - nv, &off, &extra); x = Q6(off); for (int i = 0; i < R.nc; i++) { X[i] = x; x += R.col[i].base + (vac[i] ? 0 : Q6(gc) + extra / 4); } X[R.nc] = x; }
    pst_guarda(L, b, 0, R.col, R.nc);
#define FIN_C(i) (X[(i)] + R.col[(i)].base)
    for (int q = 0; q < R.n; q++) {
        struct wbox *c = R.it[q].b; const struct wstyle *cs = estilo(c); int x0 = (int)((X[R.it[q].c0] + 32) >> 6), x1 = (int)((FIN_C(R.it[q].c0 + R.it[q].cs - 1) + 32) >> 6), an = x1 - x0, js = cs && cs->justify_self ? cs->justify_self : s->justify_items, rw, rh;
        edges(c, an); rel_pon(c, an, -1); if (es_sub(c, 0)) { js = 0; sub_pon(L, c, 0, &R.col[R.it[q].c0], R.it[q].cs, gc); }
        if (es_sub(c, 1)) { c->subc[1] = 0; c->subt[1] = 0; c->mw = c->lw = -1; }
        int mn, mx, w, hw = wmax(0, an - c->ml - c->mr - relh(c)), altof = alto_css(c, -1); lim_h(c, an, &mn, &mx);
        if (c->kind == BK_REPL) { repl_size(L, c, an, -1, &rw, &rh); w = estirable(c) && !js && !(c->mauto & 3) && cs->width.kind != LK_VAL && cs->width.kind != LK_FIT ? hw : rw; }
        else if (cs && cs->width.kind == LK_VAL) w = wmax(0, lenv(&cs->width, an, 0) - (cs->box_sizing ? relh(c) : 0)); else if (cs && cs->width.kind == LK_MINC) w = c->imin;
        else if (altof >= 0 && cs && cs->ar_w) w = ancho_prop(c, altof);
        else if (js || (c->mauto & 3) || (cs && cs->width.kind == LK_FIT)) w = cs && cs->width.kind == LK_FIT && cs->width.px ? c->imax : wmin(wmax(c->imin, hw), c->imax); else w = hw;
        c->w = wclamp(w, mn, mx) + relh(c); { int64_t e = FIN_C(R.it[q].c0 + R.it[q].cs - 1) - X[R.it[q].c0] - Q6(an); cq_pon(c, w == hw && c->w == hw + relh(c) && c->kind != BK_REPL && e > -64 && e < 64 ? (int)e : 0); } pon_bfc(c); int fuera = an - c->w - c->ml - c->mr;
        if ((c->mauto & 3) && fuera > 0) { if ((c->mauto & 3) == 3) c->ml += fuera / 2; else if (c->mauto & 1) c->ml += fuera; fuera = 0; }
        c->x = left + x0 + c->ml + (c->mauto & 3 ? 0 : js == 2 ? fuera : js == 3 ? fuera / 2 : 0);
        int h = mide(L, c, an, -1); R.it[q].a[0] = R.it[q].a[1] = R.it[q].z[0] = Q6(h + c->mt + c->mb); if ((recorta(c) || cruza_fr(R.fil, R.it[q].r0, R.it[q].rs, R.nf) || (cs && cs->min_h.kind == LK_VAL && cs->min_h_hay)) && c->kind != BK_REPL) { int m0, m1; lim_v(c, -1, &m0, &m1); R.it[q].a[0] = altof >= 0 ? R.it[q].a[1] : Q6(m0 + relv(c) + c->mt + c->mb); }
    }
    for (int q = 0, k = 0; q < R.n; q++) if (es_sub(R.it[q].b, 1)) {
        struct wbox *c = R.it[q].b; if (itf == R.it) { int m = R.n; for (int i = 0; i < R.n; i++) if (es_sub(R.it[i].b, 1)) m += R.it[i].rs; itf = (struct writ *)kmalloc(sizeof(struct writ) * (size_t)(m + 1)); if (!itf) { itf = R.it; break; } memcpy(itf, R.it, sizeof(struct writ) * (size_t)R.n); k = R.n; }
        int d = (gr - hueco_de(c, 1, -1)) / 2; itf[q].a[0] = itf[q].a[1] = itf[q].z[0] = Q6(relv(c) + c->mt + c->mb);
        for (int i = 0; i < R.it[q].rs && i < c->npst[1]; i++) { struct writ *w = &itf[k++]; *w = R.it[q]; w->r0 += i; w->rs = 1; int v = c->pst[1][i] - Q6(i ? d : -c->mt - c->bt - c->pt) - Q6(i < R.it[q].rs - 1 ? d : -c->mb - c->bb - c->pb); w->a[0] = w->a[1] = w->z[0] = wmax(0, v); }
        nif = k;
    }
#define FILAS(a) do { if (sf) sub_coge(b, 1, R.fil, R.nf); else pistas(R.fil, R.nf, itf, nif, 1, a, gr, estira, 0); } while (0)
    int estira = !s->ac_hay, ch = cbh; FILAS(cbh); int64_t t = 0; for (int i = 0; i < R.nf; i++) t += R.fil[i].base;
    int nat = (int)((t + 32) >> 6) + gr * (R.nf - 1); if (cbh < 0) { ch = wclamp(nat, minh, maxh); if (ch != nat) { FILAS(ch); t = 0; for (int i = 0; i < R.nf; i++) t += R.fil[i].base; nat = (int)((t + 32) >> 6) + gr * (R.nf - 1); } }
    int off, extra; reparte(s->ac_hay ? s->align_content : JC_START, ch - nat, R.nf, &off, &extra); int64_t *Y = (int64_t *)kmalloc(8u * (size_t)(R.nf + 1)); if (itf != R.it) kfree(itf);
    if (!Y) { rej_suelta(&R); return 0; }
    int64_t y = Q6(off); for (int i = 0; i < R.nf; i++) { Y[i] = y; y += R.fil[i].base + Q6(gr) + extra / 4; }
    b->baseline = -1;
    for (int q = 0; q < R.n; q++) {
        struct wbox *c = R.it[q].b; const struct wstyle *cs = estilo(c); int ul = R.it[q].r0 + R.it[q].rs - 1, y0 = (int)((Y[R.it[q].r0] + 32) >> 6), y1 = (int)((Y[ul] + R.fil[ul].base + 32) >> 6), al = alinea(s, c), hh = y1 - y0, h = c->h;
        if (cs && cs->height.kind == LK_VAL && cs->height.pct) h = alto_css(c, hh) + relv(c);
        else if ((al == AI_STRETCH || es_sub(c, 1)) && !(c->mauto & 12) && estirable(c) && !(cs && (cs->height.kind == LK_VAL || cs->height.kind == LK_FIT)) && !(cs && cs->ar_w)) { int mn, mx; lim_v(c, hh, &mn, &mx); h = wclamp(wmax(0, hh - c->mt - c->mb - relv(c)), mn, mx) + relv(c); }
        else { int mn, mx; lim_v(c, hh, &mn, &mx); h = wclamp(h - relv(c), mn, mx) + relv(c); }
        if (es_sub(c, 1)) { al = AI_STRETCH; sub_pon(L, c, 1, &R.fil[R.it[q].r0], R.it[q].rs, gr); c->lw = -1; }
        coloca(L, c, h, hh); int fuera = hh - h - c->mt - c->mb; if ((c->mauto & 12) && fuera > 0) { if ((c->mauto & 12) == 12) c->mt += fuera / 2; else if (c->mauto & 4) c->mt += fuera; fuera = 0; }
        c->y = top + y0 + c->mt + (c->mauto & 12 ? 0 : al == AI_END ? fuera : al == AI_CENTER ? fuera / 2 : 0);
        if (b->baseline < 0 && R.it[q].r0 == 0 && c->baseline >= 0) b->baseline = c->y + c->baseline;
    }
    pst_guarda(L, b, 1, R.fil, R.nf); kfree(Y); rej_suelta(&R); flex_abs(b, cw, ch); return ch;
}
