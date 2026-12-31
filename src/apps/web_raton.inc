/* SOMA_970_RATON: el raton de la pagina. Se incluye en web_page.c.
 *
 * Antes la pagina solo se enteraba del clic, ya terminado. Ahora recibe cada cosa cuando pasa: moverse, pulsar, soltar, la rueda y salir de la
 * ventana, en el orden de los navegadores (pointer* antes que mouse*, out/leave/over/enter al cambiar de elemento), con los botones pulsados y
 * con captura (setPointerCapture). Con eso funcionan deslizadores, mapas, dibujo a mano, menus que se abren al pasar y arrastrar tarjetas. */
static struct wnode *rat_elem(struct wnode *n) { while (n && n->type != WN_ELEM) n = wc_padre(n); return n; }   /* SOMA_1022_RANURAS */
static struct wnode *rat_hit(struct wpage *p, int px, int py)          /* bajo el contenido sigue estando <html>, como en los navegadores */
{
    struct wnode *n = rat_elem(wl_hit(p->lay, px, py, 0, 0)); return n || !p->doc ? n : p->doc->html;
}
static int rat_ev(struct wpage *p, struct wnode *n, const char *tipo, int boton, int mods, int detalle, struct wnode *rel)
{
    if (!p->js || p->in_script || !n || p->dead) return 0;
    if (wu_streq(tipo, "click") || wu_streq(tipo, "dblclick") || wu_streq(tipo, "mousedown") || wu_streq(tipo, "mouseup")) for (const struct wnode *a = n; a; a = a->parent) if (a->type == WN_ELEM && (a->tag == WT_BUTTON || a->tag == WT_INPUT || a->tag == WT_SELECT || a->tag == WT_TEXTAREA) && ctl_disabled(a)) return 0;
    wjs_raton(p->js, rel, p->rat_bot, detalle, wc_a_css(p->rat_x) - wc_a_css(p->rat_xa), wc_a_css(p->rat_y) - wc_a_css(p->rat_ya), wc_a_css(p->rat_dx), wc_a_css(p->rat_dy));
    return fire(p, n, tipo, p->rat_x, p->rat_y, boton, 0, mods);
}
static int contiene(const struct wnode *a, const struct wnode *n) { for (; n; n = n->parent) if (n == a) return 1; return 0; }
/* el puntero pasa de estar sobre `v` a estar sobre `n` (0 = fuera) */
static void rat_cambia(struct wpage *p, struct wnode *v, struct wnode *n, int mods)
{
    static const char *const T[2][4] = { { "pointerout", "pointerleave", "pointerover", "pointerenter" }, { "mouseout", "mouseleave", "mouseover", "mouseenter" } };
    for (int k = 0; k < 2; k++) {
        if (v) rat_ev(p, v, T[k][0], -1, mods, 0, n);
        for (struct wnode *a = v; a && a->type == WN_ELEM; a = a->parent) if (!contiene(a, n)) rat_ev(p, a, T[k][1], -1, mods, 0, n);
        if (n) rat_ev(p, n, T[k][2], -1, mods, 0, v);
        struct wnode *c[64]; int nc = 0; for (struct wnode *a = n; a && a->type == WN_ELEM && nc < 64; a = a->parent) if (!contiene(a, v)) c[nc++] = a;
        while (nc > 0) rat_ev(p, c[--nc], T[k][3], -1, mods, 0, v);
    }
}
static int rat_vivo(const struct wnode *n) { return n && (n->flags & WNF_INDOC); }
/* SOMA_1098_ENCAJE: <label for="x"> dentro de un arbol sombra: su "x" es la de ese mismo arbol, no la del documento (los "Solo ida" de renfe.com). 1 = hecho */
static int etiqueta_sombra(struct wpage *p, struct wnode *n)
{
    for (; n; n = wc_padre(n)) if (n->type == WN_ELEM) {
        if (n->tag == WT_A || n->tag == WT_BUTTON || n->tag == WT_INPUT || n->tag == WT_SELECT || n->tag == WT_TEXTAREA) return 0;
        if (n->tag != WT_LABEL) continue;
        const char *f = wd_attr(n, "for"); struct wnode *r = n; while (r->parent && !wd_is_shadow_root(r)) r = r->parent;
        if (!f || !*f || !wd_is_shadow_root(r)) return 0;
        struct wnode *t = wd_by_id(r, f); if (!t || ctl_disabled(t)) return 1;
        if (is_text_ctl(t) || t->tag == WT_SELECT) set_focus(p, t);
        clic_en(p, t); return 1;
    }
    return 0;
}
static void rat_sobre(struct wpage *p, struct wnode *n)                /* :hover */
{
    struct wnode *old = p->hover; if (n == old) return;
    const int va = p->hover_rules ? wc_estado_cadena(p->css, rat_vivo(old) ? old : 0, n, 0) : 0;      /* SOMA_994; SOMA_1298: y dice si hay algo que rehacer: no hay que volver a mirar todas las reglas */
    for (struct wnode *a = old; a; a = a->parent) a->flags &= (uint16_t)~WNF_HOVER;
    for (struct wnode *a = n; a; a = a->parent) a->flags |= WNF_HOVER;
    p->hover = n; if (p->lay) p->lay->hover = n;
    if (va && !p->need_style && (va > 0 || wc_hover_affects(p->css, old, n))) p->need_style = 2;   /* SOMA_152: solo si alguna regla :hover cambia */
}
int wp_raton(struct wpage *p, int que, int px, int py, int boton, int mods, int n_clics)
{
    p->t_mano = now_ms();
    if (!p->lay || p->dead) return 0;
    { int r = 0; if (!p->marco_paso && marco_raton(p, que, px, py, boton, mods, n_clics, &r)) { p->late_en = 0; return r; } }   /* SOMA_991 */
    if ((que == RAT_PULSA || que == RAT_SUELTA) && p->rat_hay && (px - p->sx != p->rat_x || py - p->sy != p->rat_y)) { (void)wp_raton(p, RAT_MUEVE, px, py, 0, mods, 0); if (!p->lay || p->dead) return 0; }   /* nunca se pulsa ni se suelta sin haber llegado */
    if (que == RAT_PULSA || que == RAT_SUELTA) { p->user_acted = 1; p->t_gesto = now_ms(); }
    if (que != RAT_FUERA) { p->rat_xa = p->rat_hay ? p->rat_x : px - p->sx; p->rat_ya = p->rat_hay ? p->rat_y : py - p->sy; p->rat_x = px - p->sx; p->rat_y = py - p->sy; p->rat_hay = 1; }
    p->rat_dx = p->rat_dy = 0;
    if (!rat_vivo(p->rat_cap)) p->rat_cap = 0;
    if (!rat_vivo(p->rat_en)) p->rat_en = 0;
    if (que == RAT_FUERA) { rat_sobre(p, 0); if (p->rat_en) rat_cambia(p, p->rat_en, 0, mods); p->rat_en = 0; p->rat_hay = 0; flush_nav(p); return 0; }
    if (que != RAT_MUEVE) { p->forced = 0; ensure_layout(p); }
    /* SOMA_988: las barras de las cajas se cogen con el raton (y la pagina no se entera) */
    if (que == RAT_PULSA && boton == 0 && !p->rat_cap) {
        int eje, toma; struct wnode *q = wl_barra_en(p->lay, px, py, &eje, &toma);
        if (q) { p->bar_n = q; p->bar_eje = (uint8_t)eje; p->bar_toma = toma; if (toma < 0) { (void)wl_barra_lleva(p->lay, q, eje, -1, px, py); (void)wl_barra_en(p->lay, px, py, &eje, &p->bar_toma); } p->rat_no = 1; return 1; }
    }
    if (p->bar_n) {
        if (!rat_vivo(p->bar_n)) p->bar_n = 0;
        else if (que == RAT_MUEVE) { (void)wl_barra_lleva(p->lay, p->bar_n, p->bar_eje, p->bar_toma, px, py); return 0; }
        else if (que == RAT_SUELTA) { struct wnode *q = p->bar_n; int32_t *w = p->bar_eje ? &q->scx : &q->scy; p->bar_n = 0; p->rat_no = 0; int v = wl_engancha(p->lay, q, p->bar_eje, *w, 0); if (v != *w) { *w = v; wd_rodo(p->doc, q); } return 1; }
    }
    struct wnode *n = rat_hit(p, px, py), *t = p->rat_cap ? p->rat_cap : n;
    rat_sobre(p, n);
    if (t != p->rat_en) { struct wnode *v = p->rat_en; p->rat_en = t; rat_cambia(p, v, t, mods); }
    if (que == RAT_MUEVE) {
        if (p->rango) { if (rat_vivo(p->rango)) rango_en(p, p->rango, px); else p->rango = 0; }   /* SOMA_972 */
        if (p->rat_arr && p->js) { if (p->rat_arr == 1) { int dx = p->rat_x - p->rat_px, dy = p->rat_y - p->rat_py; if (dx * dx + dy * dy > 16) p->rat_arr = wjs_edita(p->js, 3, p->rat_bajo, p->rat_x, 0, p->rat_y, 0) ? 2 : 0; } else (void)wjs_edita(p->js, 4, n, p->rat_x, 0, p->rat_y, 0); if (p->rat_arr == 2) { flush_nav(p); return 0; } }
        int pd = rat_ev(p, t, "pointermove", -1, mods, 0, 0); if (!pd) rat_ev(p, t, "mousemove", 0, mods, 0, 0);
        flush_nav(p); return 0;
    }
    if (!n) { if (que == RAT_PULSA) { set_focus(p, 0); p->rat_bajo = 0; } return 0; }
    if (que == RAT_PULSA) {
        p->con_raton = 1; p->dd_sel = 0; p->rat_bot |= boton == 2 ? 2 : boton == 1 ? 4 : 1; p->rat_bajo = n; p->rat_px = p->rat_x; p->rat_py = p->rat_y; p->rat_arr = 0;
        /* SOMA_188: pointerdown, mousedown (su preventDefault deja el foco donde estaba), foco */
        p->rat_pdn = rat_ev(p, t, "pointerdown", boton, mods, 0, 0);
        int mdn = p->rat_pdn ? 0 : rat_ev(p, t, "mousedown", boton, mods, n_clics, 0); p->rat_no = (uint8_t)(mdn || p->rat_cap);
        if (p->dead || !n->parent) { flush_nav(p); return 0; }
        struct wnode *f = focusable(n);
        if (!f || !is_text_ctl(f)) { struct wnode *tc = (f && f->tag != WT_A && f->tag != WT_BUTTON) || !f ? text_ctl_at(p, n, px, py) : 0; if (tc) { int inside = !f; for (struct wnode *a = tc->parent; a && !inside; a = a->parent) if (a == f) inside = 1; if (inside) f = tc; } }
        if (boton == 0) { wc_estado_cadena(p->css, 0, n, 1); p->activo = n; for (struct wnode *a = n; a; a = a->parent) a->f2 |= F2_ACTIVO; if (p->css && wc_cambia_estado(p->css, 1, 0, n) && !p->need_style) p->need_style = 2; }
        if (!mdn) set_focus(p, f);
        if (!mdn && boton == 0 && f && p->focus == f && !ctl_disabled(f)) {
            if (f->tag == WT_INPUT && es_tipo_de(f, "range")) { p->rango = f; p->rango_v = 0; p->rat_no = 1; rango_en(p, f, px); }
            else if (f->tag == WT_SELECT && wl_es_lista(f)) { p->rat_no = 1; lista_pulsa(p, f, py, mods); }
            else if (wl_tipo_fecha(f)) { p->rat_no = 1; fecha_pulsa(p, f, px); }
        }
        if (f && is_text_ctl(f) && p->focus == f && !mdn && !wl_tipo_fecha(f)) { f->sel = caret_from_click(p, f, px, py); f->flags |= WNF_EDITED; caret_reset(p); f->sel_anc = 0; }   /* SOMA_819: un clic quita la seleccion del campo */
        if (!mdn && boton == 0) for (struct wnode *a = n; a && a->type == WN_ELEM && !is_text_ctl(a); a = a->parent) {
            const char *v = wd_attr(a, "draggable"); if (v && wu_strieq(v, "true")) { p->rat_arr = 1; p->rat_bajo = n; p->rat_no = 1; break; }
            if (a->st && a->st->no_sel && !wl_editable(n)) { p->rat_no = 1; break; }
        }
        flush_nav(p); return mdn;
    }
    if (que == RAT_SUELTA) {
        struct wnode *b = rat_vivo(p->rat_bajo) ? p->rat_bajo : 0; int arr = p->rat_arr; p->rat_arr = 0; p->rat_bajo = 0; p->rat_bot &= ~(boton == 2 ? 2 : boton == 1 ? 4 : 1);
        if (arr == 2) { if (p->js) (void)wjs_edita(p->js, 5, n, p->rat_x, 0, p->rat_y, 0); p->rat_no = 0; flush_nav(p); return 0; }
        rat_ev(p, t, "pointerup", boton, mods, 0, 0); if (!p->rat_pdn) rat_ev(p, t, "mouseup", boton, mods, n_clics, 0);
        if (p->rat_cap) { struct wnode *c = p->rat_cap; p->rat_cap = 0; rat_ev(p, c, "lostpointercapture", 0, mods, 0, 0); if (rat_vivo(n) && n != p->rat_en) { struct wnode *v = p->rat_en; p->rat_en = n; rat_cambia(p, rat_vivo(v) ? v : 0, n, mods); } }
        p->rat_pdn = 0;
        if (p->activo) { struct wnode *v = p->activo; wc_estado_cadena(p->css, v, 0, 1); for (struct wnode *a = v; a; a = a->parent) a->f2 &= (uint16_t)~F2_ACTIVO; p->activo = 0; if (p->css && wc_cambia_estado(p->css, 1, v, 0) && !p->need_style) p->need_style = 2; }   /* SOMA_972: :active */
        if (p->rango) { struct wnode *q = p->rango; p->rango = 0; q->f2 |= F2_TOCADO; if (p->rango_v) fire(p, q, "change", 0, 0, 0, 0, 0); }
        while (b && !contiene(b, n)) b = b->parent;                      /* el clic es del elemento comun a donde se pulso y donde se solto */
        if (b && b->type == WN_ELEM && !p->dead) {
            struct clic_era e = {0}; if (boton == 0) clic_antes(p, b, &e);   /* SOMA_972 */
            int pr = rat_ev(p, b, boton ? "auxclick" : "click", boton, mods, n_clics, 0);
            if (boton == 0 && !p->dead) clic_despues(p, &e, pr);
            if (!pr && boton == 0 && !p->dead && !etiqueta_sombra(p, b)) activate_node(p, b, px, py);
            if (boton == 0 && n_clics == 2 && rat_vivo(b)) rat_ev(p, b, "dblclick", 0, mods, 2, 0);
        }
        flush_nav(p); return 0;
    }
    if (que == RAT_MENU) { int pr = rat_ev(p, n, "contextmenu", 2, mods, 0, 0); flush_nav(p); return pr; }
    return 0;
}
/* la rueda: primero la pagina (que puede quedarsela), luego la caja que haya debajo, luego la pagina entera. 1 = ya esta */
int wp_rueda(struct wpage *p, int px, int py, int dx, int dy, int mods)
{
    p->t_mano = now_ms();
    if (!p->lay || p->dead) return 0;
    { int cx, cy; struct wpage *c = marco_en(p, 0, px, py, &cx, &cy);     /* SOMA_991: primero lo de dentro del marco; si no se mueve mas, la de fuera */
      if (c) { if (wp_rueda(c, cx, cy, dx, dy, mods)) return 1; int m = c->lay ? c->lay->doc_h - c->vh : 0, v = c->sy + ((mods & 1) ? 0 : dy); if (m < 0) m = 0; v = v < 0 ? 0 : v > m ? m : v; if (v != c->sy) { c->sy = v; c->late_en = 0; return 1; } return !p->js ? 0 : wl_inner_scroll2(p->lay, px, py, dy, 0); } }
    struct wnode *n = rat_hit(p, px, py); if (!n) return 0;
    p->rat_x = px - p->sx; p->rat_y = py - p->sy; p->rat_xa = p->rat_x; p->rat_ya = p->rat_y; p->rat_dx = dx; p->rat_dy = dy;
    if ((mods & 1) && dy && !dx) { dx = dy; dy = 0; p->rat_dx = dx; p->rat_dy = 0; }   /* SOMA_988: con Mayus, a lo ancho */
    int r = rat_ev(p, n, "wheel", 0, mods, 0, 0); p->rat_dx = p->rat_dy = 0; flush_nav(p);
    if (r || p->lay_busy || !p->lay) return r;
    int hx = dx ? wl_inner_scroll2(p->lay, px, py, dx, 1) : 0, hy = dy ? wl_inner_scroll2(p->lay, px, py, dy, 0) : 0; return hx || hy || dx;
}
void wp_mouse_click(struct wpage *p, int px, int py, int button, int mods, int dbl)   /* de una vez (pruebas y teclado) */
{
    (void)wp_raton(p, RAT_PULSA, px, py, button, mods, dbl ? 2 : 1);
    if (button == 2) (void)wp_raton(p, RAT_MENU, px, py, 2, mods, 1);
    (void)wp_raton(p, RAT_SUELTA, px, py, button, mods, dbl ? 2 : 1);
}
void wp_mouse_move(struct wpage *p, int px, int py) { (void)wp_raton(p, RAT_MUEVE, px, py, 0, 0, 0); }
/* setPointerCapture (n) y releasePointerCapture (0) */
static void host_captura(void *ud, struct wnode *n)
{
    struct wpage *p = (struct wpage *)ud; struct wnode *v = p->rat_cap; if (v == n || (n && !p->rat_bot)) return;
    p->rat_cap = n; if (n) p->rat_no = 1;
}
