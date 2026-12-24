/* SOMA_1037_COMPLETA (incluido en web_page.c): requestFullscreen(). El elemento pasa a ocupar la ventana entera (web_css.c le pone lo que dice la norma) por encima
 * de todo (d->sup), y la ventana ocupa la pantalla (browser.c y src/ui/gui_web_completa.c). Si esta en un marco, el marco tambien, en su pagina, y asi hasta
 * arriba. Lo pide un script con un gesto de la persona; lo quitan el script, la persona (Esc) o que el elemento se vaya. */
static void llena_marca(struct wpage *p, struct wnode *n, int si)
{
    if (!!(n->f3 & F3_LLENA) == si) return;
    wc_estado(p->css, n, 0, PS_LLENA_ESTADO); if (si) n->f3 |= F3_LLENA; else n->f3 &= (uint8_t)~F3_LLENA;
    if (si || !(n->f2 & (F2_POP | F2_MODAL))) wd_encima(p->doc, n, si);
    wc_inc_marca(n, 1); wl_marca(n, 1); wd_gen++; p->recoloca = 1; if (!p->need_style) p->need_style = 2; p->gen++;
}
static void llena_pon(struct wpage *p, struct wnode *n)                  /* n = 0: ninguno */
{
    struct wdoc *d = p->doc; struct wnode *v = d->llena; if (v == n) return;
    if (v) llena_marca(p, v, 0);
    d->llena = n; if (n) llena_marca(p, n, 1);
    p->llena_de = v; p->llena_t = now_ms(); p->llena_avisa = 1; p->llena_vw = p->vw; p->llena_vh = p->vh;      /* la pagina se entera cuando la ventana ya tiene su tamano (llena_paso) */
    struct wpage *m = p->marco_de ? pag_de(p->marco_de) : 0; if (m && m->doc && p->marco_n) { if (n) llena_pon(m, p->marco_n); else if (m->doc->llena == p->marco_n) llena_pon(m, 0); }
}
static int llena_deja(const struct wpage *p)                             /* un marco necesita que se lo dejen */
{
    if (!p->marco_de) return 1;
    struct wpage *m = pag_de(p->marco_de); if (!m || !p->marco_n || !llena_deja(m)) return 0;
    const char *a = wd_attr(p->marco_n, "allow"); if (wd_attr(p->marco_n, "allowfullscreen") || wd_attr(p->marco_n, "webkitallowfullscreen") || (a && wu_findi(a, "fullscreen"))) return 1;
    char x[164], y[164]; pag_origen((struct wpage *)(uintptr_t)p, x, sizeof x); pag_origen(m, y, sizeof y); return wu_streq(x, y);
}
/* __medio 30: a[0]: 1 ponerlo, 0 quitarlo, 2 se puede?. 1 = bien, -1 = sin gesto, -2 = no se lo dejan */
static int llena_pide(struct wpage *p, struct wnode *n, int que)
{
    if (que == 2) return llena_deja(p);
    if (!que) { if (!p->doc->llena) return 0; wp_completa_fuera(p); return 1; }
    if (!n || n->type != WN_ELEM || !(n->flags & WNF_INDOC)) return 0;
    if (!llena_deja(p)) return -2;
    struct wpage *r = marco_raiz(p); uint64_t t = p->t_gesto > r->t_gesto ? p->t_gesto : r->t_gesto; if (!t || now_ms() - t > 5000) return -1;
    llena_pon(p, n); return 1;
}
static struct wpage *llena_dentro(struct wpage *p)                       /* la pagina del elemento de verdad: por dentro de los marcos */
{
    for (int g = 0; g < 8 && p->doc && p->doc->llena && p->doc->llena->tag == WT_IFRAME; g++) { struct wpage *c = marco_de(p->doc->llena); if (!c || !c->doc || !c->doc->llena) break; p = c; }
    return p;
}
int  wp_completa(struct wpage *p) { return p && p->doc && p->doc->llena != 0; }
void wp_completa_fuera(struct wpage *p) { if (wp_completa(p)) { struct wpage *c = llena_dentro(p); llena_pon(c, 0); if (p->doc->llena) llena_pon(p, 0); } }
static int llena_paso(struct wpage *p)                                   /* en cada vuelta. Devuelve en cuantos ms volver (-1: nada) */
{
    struct wdoc *d = p->doc; if (!d) return -1;
    if (d->llena && !(d->llena->flags & WNF_INDOC)) llena_pon(p, 0);        /* se ha ido con el puesto */
    else if (d->llena && d->llena->tag == WT_IFRAME && !p->llena_avisa) { struct wpage *c = marco_de(d->llena); if (c && c->doc && !c->doc->llena && !c->llena_avisa && c->llena_t) llena_pon(p, 0); }      /* el de dentro ha cambiado de pagina */
    if (!p->llena_avisa) return -1;
    uint64_t t = now_ms() - p->llena_t; if (t < 700 && !(t >= 30 && (p->vw != p->llena_vw || p->vh != p->llena_vh))) return 20;
    { struct wpage *m = p->marco_de ? pag_de(p->marco_de) : 0; if (m && m->llena_avisa && t < 1500) return 5; }      /* primero se enteran las de fuera */
    p->llena_avisa = 0;
    struct wnode *n = d->llena ? d->llena : p->llena_de && (p->llena_de->flags & WNF_INDOC) ? p->llena_de : d->html; p->llena_de = 0; if (p->js && n) wjs_medio_ev(p->js, n, 20, d->llena != 0, 0, 0, 0, 0, 0);
    return 1;
}
