/* SOMA_1338_MEDIDAS: lo que se contesta a los scripts, en pixeles de la pagina. Se incluye en web_page.c.
 *
 * El motor coloca y pinta en puntos de pantalla, con el zoom ya puesto (g_wc_zoom: el de Ctrl + por la pinza). Los scripts escriben medidas en pixeles de
 * la pagina, y se les contestaba en puntos: al 200 % un script leia 600 de ancho, ponia «width: 600px» y salian 1200. Carruseles, menus y ventanas emergentes
 * se colocaban mal. Aqui se convierte todo lo que sale hacia un script, y al reves lo que entra: ninguna otra parte tiene que saber del zoom.
 *
 * Con la pagina ampliada con los dedos, ademas, «la ventana» de un script es la de colocar (SOMA_1335), como en Chrome: innerWidth no cambia, lo fijo esta en el 0,
 * y scrollY solo cambia cuando la ventana que se ve empuja a la de colocar. Un script no nota la pinza; el que quiera saberla la tiene en visualViewport.
 *
 * wc_a_css deshace justo lo que se redondea al ir de pixeles a puntos: lo que un script pone con un numero entero lo vuelve a leer igual, y lo que mide y se pone
 * a si mismo no encoge. Sin zoom, todo pasa tal cual. */
static int jh_max(int a, int b) { return a > b ? a : b; }
static int jh_igual(void) { return wc_medida() == 100 && wp_pinza_pc == 100; }
static void lv_de(struct wpage *p, int *x, int *y)                       /* donde empieza la ventana de colocar, en puntos */
{
    *x = p->sx; *y = p->sy; if (wc_js_crudo || !p->lay || !p->lay->fijo_on) return;
    p->lay->scroll_x = p->sx; p->lay->scroll_y = p->sy; wl_vent_col(p->lay, x, y);
}
/* un eje de una caja: relleno y borde por su lado, y lo que se puso (el contenido o la caja entera, segun box-sizing) tal como se puso */
static void jh_eje(int de_dentro, int *c, int *b0, int *b1, int *p0, int *p1)
{
    const int w = *c + *b0 + *b1, d = *c - *p0 - *p1; *b0 = wc_a_css(*b0); *b1 = wc_a_css(*b1); *p0 = wc_a_css(*p0); *p1 = wc_a_css(*p1);
    *c = de_dentro ? wc_a_css(d < 0 ? 0 : d) + *p0 + *p1 : wc_a_css(w) - *b0 - *b1; if (*c < 0) *c = 0;
}
static int jh_caja(void *ud, struct wnode *n, struct wlcaja *c)
{
    struct wpage *p = (struct wpage *)ud; int r = host_caja(ud, n, c); if (!r || jh_igual() || wc_js_crudo) return r;
    int lx, ly; lv_de(p, &lx, &ly); const int dx = p->sx - lx, dy = p->sy - ly; c->x += dx; c->cx += dx; c->cx1 += dx; c->y += dy; c->cy += dy; c->cy1 += dy;
    const int ex = c->cx1 == c->x + c->w, ey = c->cy1 == c->y + c->h, iw = c->propia && c->w == c->cw + c->bl + c->br, ih = c->propia && c->h == c->ch + c->bt + c->bb, sw = c->sw <= c->cw, sh = c->sh <= c->ch;
    c->fx = c->sw - c->cw; c->fy = c->sh - c->ch;
    if (c->propia) {
        const struct wstyle *s = n->st; const int aj = s && s->box_sizing;
        jh_eje(s && !aj && s->width.kind == LK_VAL && !s->width.pct, &c->cw, &c->bl, &c->br, &c->pl, &c->pr);
        jh_eje(!(aj && s->height.kind == LK_VAL), &c->ch, &c->bt, &c->bb, &c->pt, &c->pb);
    } else { c->cw = wc_a_css(c->cw); c->ch = wc_a_css(c->ch); }
    c->w = iw ? c->cw + c->bl + c->br : wc_a_css(c->w); c->h = ih ? c->ch + c->bt + c->bb : wc_a_css(c->h);
    c->sw = sw ? c->cw : jh_max(c->cw, wc_a_css(c->sw)); c->sh = sh ? c->ch : jh_max(c->ch, wc_a_css(c->sh));
    c->x = wc_a_css(c->x); c->y = wc_a_css(c->y); c->px = wc_a_css(c->px); c->py = wc_a_css(c->py); c->cx = wc_a_css(c->cx); c->cy = wc_a_css(c->cy);
    c->cx1 = ex ? c->x + c->w : wc_a_css(c->cx1); c->cy1 = ey ? c->y + c->h : wc_a_css(c->cy1);
    return r;
}
static void jh_rect(void *ud, struct wnode *n, int *x, int *y, int *w, int *h) { host_layout_rect(ud, n, x, y, w, h); *x = wc_a_css(*x); *y = wc_a_css(*y); *w = wc_a_css(*w); *h = wc_a_css(*h); }
static void jh_topes(struct wpage *p, int *mx, int *my)                 /* hasta donde llega el desplazamiento, en pixeles: lo que mide la pagina menos la ventana, como lo calcula un script */
{
    *mx = p->lay ? wc_a_css(p->lay->doc_w) - wc_a_css(LVW(p)) : 0; *my = p->lay ? wc_a_css(p->lay->doc_h) - wc_a_css(LVH(p)) : 0; if (*mx < 0) *mx = 0; if (*my < 0) *my = 0;
}
static void jh_ventana(void *ud, int *w, int *h, int *sx, int *sy)
{
    struct wpage *p = (struct wpage *)ud; if (jh_igual() || wc_js_crudo) { host_viewport(ud, w, h, sx, sy); return; }
    int lx, ly, mx, my; lv_de(p, &lx, &ly); jh_topes(p, &mx, &my); *w = wc_a_css(LVW(p)); *h = wc_a_css(LVH(p)); *sx = wc_a_css(lx); *sy = wc_a_css(ly);
    if (p->lay && (*sx > mx || lx >= p->lay->doc_w - LVW(p))) *sx = mx;      /* al final del todo, justo lo que sale de restar: muchas paginas lo miran para cargar mas */
    if (p->lay && (*sy > my || ly >= p->lay->doc_h - LVH(p))) *sy = my;
}
static void jh_desplaza(void *ud, int x, int y)
{
    struct wpage *p = (struct wpage *)ud; if (jh_igual() || wc_js_crudo) { host_scroll_to(ud, x, y); return; }
    ensure_layout(p); if (!p->lay) { host_scroll_to(ud, wc_de_css(x), wc_de_css(y)); return; }
    int lx, ly, mx, my; lv_de(p, &lx, &ly); jh_topes(p, &mx, &my);
    int tx = p->lay->doc_w - LVW(p), ty = p->lay->doc_h - LVH(p), dx = p->sx - lx, dy = p->sy - ly; if (tx < 0) tx = 0; if (ty < 0) ty = 0;
    const int nx = x <= 0 ? 0 : x >= mx || wc_de_css(x) > tx ? tx : wc_de_css(x), ny = y <= 0 ? 0 : y >= my || wc_de_css(y) > ty ? ty : wc_de_css(y);
    if (p->lay->fijo_on) { p->lay->lvx = nx; p->lay->lvy = ny; }        /* se mueve la ventana de colocar, y la que se ve va dentro de ella, donde estaba */
    host_scroll_to(ud, nx + dx, ny + dy);
}
static struct wnode *jh_bajo(void *ud, int x, int y)
{
    struct wpage *p = (struct wpage *)ud; if (jh_igual() || wc_js_crudo) return host_bajo(ud, x, y);
    ensure_layout(p); int lx, ly; lv_de(p, &lx, &ly); return host_bajo(ud, wc_de_css(x) + lx - p->sx, wc_de_css(y) + ly - p->sy);
}
static int jh_sel(void *ud, int op, struct wnode *a, uint32_t ao, struct wnode *b, uint32_t bo, int x, int y, int *out, int max, struct wnode **on)
{
    struct wpage *p = (struct wpage *)ud; if (!op || jh_igual() || wc_js_crudo) return host_sel(ud, op, a, ao, b, bo, x, y, out, max, on);
    ensure_layout(p); int lx, ly; lv_de(p, &lx, &ly); if (op == 3) { x = wc_de_css(x) + lx - p->sx; y = wc_de_css(y) + ly - p->sy; }
    int n = host_sel(ud, op, a, ao, b, bo, x, y, out, max, on); if (op == 3) return n;
    for (int i = 0; i < n; i++) { out[i * 4] = wc_a_css(out[i * 4] + p->sx - lx); out[i * 4 + 1] = wc_a_css(out[i * 4 + 1] + p->sy - ly); out[i * 4 + 2] = wc_a_css(out[i * 4 + 2]); out[i * 4 + 3] = wc_a_css(out[i * 4 + 3]); }
    return n;
}
static int jh_svg(void *ud, struct wnode *n, int que, int64_t a, int64_t b, int64_t *r)
{
    int k = host_svg(ud, n, que, a, b, r); const int z = wc_medida(); if (z == 100 || wc_js_crudo) return k;
    if (que == 1 || que == 2) for (int i = 0; i < k; i++) r[i] = r[i] * 100 / z;      /* de las medidas del dibujo a la pantalla */
    if (que == 8 && k == 4) { r[2] = r[2] * 100 / z; r[3] = r[3] * 100 / z; }
    return k;
}
/* matrix(a, b, c, d, e, f) y matrix3d: lo que mueve, en pixeles */
static void matriz_css(char *t, uint32_t max)
{
    const int tres = wu_strnieq(t, "matrix3d(", 9), z = wc_medida(); if (!tres && !wu_strnieq(t, "matrix(", 7)) return;
    struct wb o = {0}; const char *q = t; int k = 0;
    while (*q) {
        const int mio = tres ? k >= 12 && k <= 14 : k >= 4; if (*q == ',') k++;
        if (!mio || (!wu_isdigit(*q) && *q != '-')) { wb_addc(&o, *q++); continue; }
        int neg = *q == '-', d = 0; if (neg) q++;
        int64_t v = 0; while (wu_isdigit(*q)) { if (v < 100000000) v = v * 10 + (*q - '0'); q++; }
        if (*q == '.') { q++; while (wu_isdigit(*q)) { if (d < 3) { v = v * 10 + (*q - '0'); d++; } q++; } }
        if (!d) v = (int64_t)wc_a_css((int)v) * 1000; else { while (d++ < 3) v *= 10; v = (v * 100 + z / 2) / z; }
        if (neg && v) wb_addc(&o, '-');
        wb_addint(&o, (int)(v / 1000)); int r = (int)(v % 1000); if (r) { wb_addc(&o, '.'); wb_addc(&o, (char)('0' + r / 100)); if (r % 100) { wb_addc(&o, (char)('0' + r / 10 % 10)); if (r % 10) wb_addc(&o, (char)('0' + r % 10)); } }
    }
    if (o.p && !o.err) wu_copy(t, o.p, max);
    wb_free(&o);
}
/* getComputedStyle: cada «Npx» de la respuesta, en pixeles. Fuera de comillas y de url() */
static void px_css(char *t, uint32_t max, int fino)
{
    const int z = wc_medida(); if (!wu_find(t, "px")) return;
    struct wb o = {0}; const char *q = t; char com = 0; int ant = 0;
    while (*q) {
        if (com) { if (*q == com) com = 0; wb_addc(&o, *q++); continue; }
        if (*q == '"' || *q == '\'') { com = *q; wb_addc(&o, *q++); ant = 0; continue; }
        if (wu_strnieq(q, "url(", 4)) { while (*q && *q != ')') wb_addc(&o, *q++); continue; }
        if (wu_strnieq(q, "gradient(", 9)) { int h = 0; while (*q) { const char x = *q++; wb_addc(&o, x); if (x == '(') h++; else if (x == ')' && !--h) break; } ant = 0; continue; }      /* un degradado se contesta como se escribio */
        if (wu_isdigit(*q) && !ant) {
            const char *f = q; int64_t v = 0; int d = 0; while (wu_isdigit(*f)) { if (v < 100000000) v = v * 10 + (*f - '0'); f++; }
            if (*f == '.') { f++; while (wu_isdigit(*f)) { if (d < 3) { v = v * 10 + (*f - '0'); d++; } f++; } }
            if (f[0] == 'p' && f[1] == 'x' && v) {
                if (!d && !fino) wb_addint(&o, wc_a_css((int)v));
                else { while (d++ < 3) v *= 10; v = (v * 100 + z / 2) / z; wb_addint(&o, (int)(v / 1000)); int r = (int)(v % 1000); if (r) { wb_addc(&o, '.'); wb_addc(&o, (char)('0' + r / 100)); if (r % 100) { wb_addc(&o, (char)('0' + r / 10 % 10)); if (r % 10) wb_addc(&o, (char)('0' + r % 10)); } } }
                q = f; continue;
            }
            while (q < f) wb_addc(&o, *q++);
            continue;
        }
        ant = wu_isalpha(*q) || *q == '_' || *q == '#' || (*q == '-' && ant); wb_addc(&o, *q++);
    }
    if (o.p && !o.err) wu_copy(t, o.p, max);
    wb_free(&o);
}
static int jh_estilo(void *ud, struct wnode *n, const char *prop, char *out, uint32_t max)
{
    int r = host_computed(ud, n, prop, out, max); if (wc_medida() == 100 || wc_js_crudo || !out[0] || (prop[0] == '-' && prop[1] == '-')) return r;
    if (wu_streq(prop, "transform") || wu_streq(prop, "-webkit-transform")) { matriz_css(out, max); return r; }
    { char t[64]; if (!wu_find(out, "px") || wu_find(prop, "filter") || wu_find(prop, "clip-path") || (wu_starts(prop, "background") && !wu_find(prop, "color")) || wu_starts(prop, "border-image") || wu_find(prop, "mask") || (n && n->type == WN_ELEM && wc_svp_calculado(n, prop, t, sizeof t))) return r; }      /* las que se contestan como se escribieron */
    const int an = wu_streq(prop, "width") || wu_streq(prop, "inline-size"), al = wu_streq(prop, "height") || wu_streq(prop, "block-size");
    if ((an || al) && n && n->box && n->st) {                             /* la misma cuenta que offsetWidth, para que casen */
        struct wlcaja c; if (jh_caja(ud, n, &c) && c.propia) { int v = an ? c.cw + (n->st->box_sizing ? c.bl + c.br : -c.pl - c.pr) : c.ch + (n->st->box_sizing ? c.bt + c.bb : -c.pt - c.pb); fmt_px(v < 0 ? 0 : v, out, max); return r; }
    }
    px_css(out, max, wu_find(prop, "-spacing") && prop[0] != 'b'); return r;      /* fino: con decimales */
}
static int jh_vista(void *ud, int *o)                                    /* visualViewport: offsetLeft, offsetTop, pageLeft, pageTop, width, height, la pinza en % */
{
    struct wpage *p = (struct wpage *)ud; int lx, ly; lv_de(p, &lx, &ly);
    o[0] = wc_a_css(p->sx - lx); o[1] = wc_a_css(p->sy - ly); o[2] = wc_a_css(p->sx); o[3] = wc_a_css(p->sy); o[4] = wc_a_css(p->vw); o[5] = wc_a_css(p->vh); o[6] = p->marco_de ? 100 : wp_pinza_pc; return 1;
}
