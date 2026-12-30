/* SOMA_1034_REPINTA (incluido en web_css.c): cuando un cambio de estilos no mueve nada. Pasar el raton por un enlace, abrir un menu o marcar una pestana casi siempre
 * cambia colores, sombras, opacidades o transformaciones, y aun asi se recolocaba la pagina entera. Al recalcular un elemento se compara con como estaba: si lo que
 * cambia solo se ve (NIV_PINTA), la maquetacion que hay sigue valiendo. Lo que no esta en la lista de abajo cuenta como que mueve: ante la duda se recoloca. */
enum { NIV_NADA = 0, NIV_PINTA = 1, NIV_MUEVE = 2 };
void (*wc_retoca)(struct wnode *n, const struct wstyle *antes, const struct wstyle *ahora);      /* lo pone web_layout.c: lo que la maquetacion tenga copiado del estilo */
/* hay dentro de n algo colocado respecto a un antepasado? Entonces ponerle o quitarle una transformacion lo cambia de sitio */
static int rp_absoluto(const struct wnode *n)
{
    int k = 0; for (const struct wnode *q = n; (q = wd_walk_next((struct wnode *)(uintptr_t)q, n)) != 0 && q != n;) { if (++k > 300) return 1; if (q->type == WN_ELEM && q->st && (q->st->position == P_ABSOLUTE || q->st->position == P_FIXED)) return 1; }
    return 0;
}
/* lo mismo escrito dos veces: cada pasada vuelve a guardar los textos y las listas */
static int rp_txt(const char *a, const char *b) { return a == b || (a && b && wu_streq(a, b)); }
static int rp_pistas(const struct wpistas *a, const struct wpistas *b)
{
    if (a == b) return 1;
    if (!a || !b || a->n != b->n || a->rep_at != b->rep_at || a->rep_n != b->rep_n || a->rep_fit != b->rep_fit || a->sub != b->sub || !rp_txt(a->nom, b->nom)) return 0;
    return !memcmp(a->p, b->p, (size_t)(a->n > 0 ? a->n : 0) * sizeof a->p[0]);
}
static int rp_gx(const struct wgx *a, const struct wgx *b)
{
    if (a == b) return 1;
    if (!a || !b || a->nrows != b->nrows || memcmp(a->rows, b->rows, sizeof a->rows) || memcmp(&a->auto_rows, &b->auto_rows, sizeof a->auto_rows) || a->rep_at != b->rep_at || a->rep_n != b->rep_n) return 0;
    for (int i = 0; i < 4; i++) if (!rp_txt(a->nm[i], b->nm[i])) return 0;
    return rp_txt(a->areas, b->areas) && rp_txt(a->cnames, b->cnames) && rp_txt(a->rnames, b->rnames);
}
static int rp_nivel(struct wcss *c, struct wnode *n, const struct wstyle *a, struct wstyle *b)
{
    if (!memcmp(a, b, sizeof *a)) return NIV_NADA;
    if (a->display == D_NONE && b->display == D_NONE) return NIV_NADA;      /* SOMA_1036: ni estaba ni esta */
    static struct wstyle x; x = *b;
#define I(f) x.f = a->f
#define IV(f) memcpy(x.f, a->f, sizeof x.f)
    I(color); I(bg_color); IV(border_color); I(text_decor); I(dec_st); I(dec_hay); I(dec_g); I(dec_off); I(dec_c); I(caret_c); I(caret_hay); I(grad_dir); I(has_grad); I(grad_a); I(grad_b); I(bg_image); I(bg_repeat); I(bg_size_mode); I(bg_pos_x); I(bg_pos_y); I(bg_off_x); I(bg_off_y); I(bg_w); I(bg_h);
    I(shadow_color); I(shadow_x); I(shadow_y); I(shadow_blur); I(shadow_spread); I(ish_color); I(ish_x); I(ish_y); I(ish_blur); I(ish_spread); IV(xsh_c); IV(xsh_x); IV(xsh_y); IV(xsh_b); IV(xsh_s);
    IV(fo); I(fon); I(som); I(tsom); IV(bi); I(bim); IV(ef); IV(mk); I(fil); I(bdf); I(rec); I(mas); I(mezcla); I(mk_op); IV(rad); I(radius); I(ol_w); I(ol_off); I(ol_s); I(ol_c); I(tfill); I(tfill_hay);
    I(pointer); I(no_sel); I(no_ptr); I(acento); I(barra_c); I(pixelado); I(obj_fit); I(obj_pos_x); I(obj_pos_y); I(crule_c); I(bd_col); I(visibility); I(svg_fill); I(svg_stroke); I(svg_sw); IV(tr); IV(an); I(vars); I(vars_h); I(her_raro); I(cnt); I(svp_hay);
    if (b->display != D_INLINE) {                                        /* los de linea se parten al colocarlos, y ahi va su opacidad */
        I(z_index); I(z_hay); I(capa); I(opacity);                      /* el orden de pintado se rehace solo (ord_ok) */
        if (!((a->aisla ^ b->aisla) & AISLA_ATRAPA)) I(aisla);
    }
    if (!b->en_svg && !(n->flags & WNF_PSEUDO) && (a->tf_hay == b->tf_hay || !rp_absoluto(n))) {
        if (a->tf_hay || b->tf_hay) c->movido = 1;
        I(tf); IV(tfi); I(tf_hay); I(tf_cx); I(no_dorso); I(tr_x); I(tr_y); I(to_x); I(to_y); }
    if (rp_txt(a->garea, b->garea)) I(garea);
    if (rp_txt(a->cont_n, b->cont_n)) I(cont_n);
    if (rp_gx(a->gx, b->gx)) I(gx);
    for (int i = 0; i < 4; i++) { if (rp_pistas(a->gt[i], b->gt[i])) x.gt[i] = a->gt[i]; if (rp_txt(a->gts[i], b->gts[i])) x.gts[i] = a->gts[i]; }
    for (int k = 0; k < PT_N; k++) {
        if (a->par[k] == b->par[k]) continue;
        const struct wparte *p = a->par[k] && a->par[k] <= c->npar ? c->par[a->par[k] - 1] : 0, *q = b->par[k] && b->par[k] <= c->npar ? c->par[b->par[k] - 1] : 0;
        if (k == PT_SELEC || (p && q && !memcmp(&p->st, &q->st, sizeof p->st) && rp_txt(p->txt, q->txt))) I(par[k]);
    }
#undef I
#undef IV
    if (memcmp(a, &x, sizeof x)) return NIV_MUEVE;
    /* SOMA_1036: en columnas, por donde se puede partir una caja depende de si tiene fondo, sombra, transformacion... */
    if (c->usa_cols && b->display != D_INLINE) for (const struct wnode *p = n->parent; p; p = p->parent) if (p->st && (p->st->col_n > 1 || p->st->col_w > 0)) return NIV_MUEVE;
    return NIV_PINTA;
}
