/* SOMA_972_CONTROLES: lo que hacen el raton y el teclado en deslizadores, listas, numeros, fechas y botones de radio. Se incluye en web_page.c. */
static void avisa_valor(struct wpage *p, struct wnode *n, int cambio) { n->f2 |= F2_TOCADO; fire(p, n, "input", 0, 0, 0, 0, 0); if (cambio && !p->dead) fire(p, n, "change", 0, 0, 0, 0, 0); }
static void pon_mil(struct wpage *p, struct wnode *n, int64_t v)        /* milesimas, sin ceros de mas */
{
    char b[40]; int k = 0; if (v < 0) { b[k++] = '-'; v = -v; }
    k += wu_itoa((int)(v / 1000), b + k); int d = (int)(v % 1000);
    if (d) { b[k++] = '.'; b[k++] = (char)('0' + d / 100); if (d % 100) b[k++] = (char)('0' + d / 10 % 10); if (d % 10) b[k++] = (char)('0' + d % 10); }
    b[k] = 0; set_value(p, n, b, (uint32_t)k, k);
}
static void num_lim(const struct wnode *n, int rango, int64_t *lo, int64_t *hi, int64_t *st)
{
    if (!wf_numero(n, wd_attr(n, "min"), lo)) *lo = rango ? 0 : -((int64_t)1 << 40);
    if (!wf_numero(n, wd_attr(n, "max"), hi)) *hi = rango ? 100000 : (int64_t)1 << 40;
    const char *s = wd_attr(n, "step"); if (s && wu_strieq(s, "any")) *st = rango ? 1 : 1000; else if (!wf_numero(n, s, st) || *st <= 0) *st = 1000;
}
/* ------------------------------------------------------------ deslizador */
static int64_t rango_val(const struct wnode *n, int64_t lo, int64_t hi) { int64_t v; if (!wf_numero(n, n->value ? n->value : wd_attr(n, "value"), &v)) v = lo + (hi - lo) / 2; return v < lo ? lo : v > hi && hi >= lo ? hi : v; }
static int rango_pon(struct wpage *p, struct wnode *n, int64_t v, int64_t lo, int64_t hi, int64_t st)
{
    if (hi < lo) hi = lo;
    v = lo + (v - lo + st / 2) / st * st; if (v > hi) v = lo + (hi - lo) / st * st;
    if (v < lo) v = lo;
    if (v == rango_val(n, lo, hi) && n->value) return 0;
    int antes = v == rango_val(n, lo, hi); campo_va(p, n); pon_mil(p, n, v); p->gen++; if (!p->need_style) p->need_style = 2; return !antes;
}
static void rango_en(struct wpage *p, struct wnode *n, int px)
{
    struct wlcaja c; int64_t lo, hi, st; if (!p->lay || !wl_caja(p->lay, n, 0, 0, &c) || !n->box) return;
    int a = n->box->bl + n->box->pl + wl_rango_boton(p->lay, n) / 2, w = c.w - 2 * a, x = px - c.x - a; if (w < 1) return;
    if (x < 0) x = 0;
    if (x > w) x = w;
    num_lim(n, 1, &lo, &hi, &st);
    if (rango_pon(p, n, lo + (hi - lo) * x / w, lo, hi, st)) { p->rango_v = 1; avisa_valor(p, n, 0); }
}
static int rango_tecla(struct wpage *p, struct wnode *n, int key)
{
    int64_t lo, hi, st, v; num_lim(n, 1, &lo, &hi, &st); v = rango_val(n, lo, hi); int64_t g = (hi - lo) / 10; if (g < st) g = st;
    if (key == 2 || key == 14) v -= st; else if (key == 6 || key == 16) v += st; else if (key == 1) v = lo; else if (key == 5) v = hi; else if (key == 28) v += g; else if (key == 29) v -= g; else return 0;
    if (rango_pon(p, n, v < lo ? lo : v, lo, hi, st)) avisa_valor(p, n, 1);
    return 1;
}
static int numero_paso(struct wpage *p, struct wnode *n, int dir)
{
    if (wd_attr(n, "readonly")) return 1;
    int64_t lo, hi, st, v = 0, b = 0; num_lim(n, 0, &lo, &hi, &st); int hay = wf_numero(n, wl_ctl_text(n), &v); if (!hay) v = 0;
    if (!wf_numero(n, wd_attr(n, "min"), &b)) b = 0;
    int64_t r = (v - b) % st; if (r < 0) r += st;
    v = r ? (dir > 0 ? v - r + st : v - r) : v + dir * st;
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    pon_mil(p, n, v); avisa_valor(p, n, 1); foco_orig(p, n->value); return 1;
}
/* ------------------------------------------------------------ botones de radio: las flechas pasan al siguiente del grupo */
static int radio_tecla(struct wpage *p, struct wnode *r, int dir)
{
    const char *nm = wd_attr(r, "name"); struct wnode *f = enclosing_form(r), *pri = 0, *ult = 0, *ant = 0, *sig = 0; int visto = 0; if (!nm || !*nm) return 1;
    for (struct wnode *n = p->doc->root; n; n = wd_walk_next(n, p->doc->root)) {
        if (n->type != WN_ELEM || n->tag != WT_INPUT || !es_tipo_de(n, "radio") || ctl_disabled(n)) continue;
        const char *m = wd_attr(n, "name"); if (!m || !wu_streq(m, nm) || enclosing_form(n) != f) continue;
        if (!pri) pri = n;
        if (n == r) { visto = 1; ant = ult; } else if (visto && !sig) sig = n;
        ult = n;
    }
    struct wnode *t = dir > 0 ? (sig ? sig : pri) : (ant ? ant : ult);
    if (t && t != r) { set_focus(p, t); t->f2 |= F2_FOCO_V; scroll_into_view(p, t); clic_en(p, t); }
    return 1;
}
/* ------------------------------------------------------------ listas que se ven enteras (<select multiple> o size) */
static void lista_ve(struct wnode *s, int i)                             /* que la opcion elegida se vea */
{
    if (!s->box || !s->st) return;
    int fh = wc_line_px(s->st) + 2, h = s->box->cont_h, y = i * fh; if (y < s->scy) s->scy = y;
    if (y + fh > s->scy + h) s->scy = y + fh - h;
}
static void lista_elige(struct wpage *p, struct wnode *s, int i, int modo)   /* modo 0: solo esa; 1: la cambia; 2: desde la ultima hasta esa */
{
    int c = wl_select_count(s), mul = wd_attr(s, "multiple") != 0, cambio = 0; if (i < 0 || i >= c) return;
    struct wnode *o = wl_select_option(s, i); if (!o || ctl_disabled(o)) return;
    if (!mul) { cambio = !wl_opt_elegida(s, o); wl_select_pon(s, i); }
    else {
        int a = modo == 2 ? s->sel : i, b = i; if (a < 0) a = i;
        if (a > b) { int t = a; a = b; b = t; }
        for (int k = 0; k < c; k++) {
            struct wnode *q = wl_select_option(s, k); if (!q) continue;
            int era = wl_opt_elegida(s, q), va = modo == 1 ? (k == i ? !era : era) : (k >= a && k <= b && !ctl_disabled(q));
            if (era != va) cambio = 1;
            q->flags = (uint16_t)((q->flags & ~WNF_CHECKED) | WNF_EDITED | (va ? WNF_CHECKED : 0));
        }
        if (modo != 2) s->sel = i;
    }
    s->flags |= WNF_EDITED; lista_ve(s, i); p->need_style = 1; if (cambio) avisa_valor(p, s, 1);
}
static void lista_pulsa(struct wpage *p, struct wnode *s, int py, int mods)
{
    struct wnode *o = wl_lista_en(p->lay, s, py); if (!o) return;
    for (int i = 0, c = wl_select_count(s); i < c; i++) if (wl_select_option(s, i) == o) { lista_elige(p, s, i, (mods & 1) ? 2 : (mods & 10) ? 1 : 0); return; }
}
static int lista_tecla(struct wpage *p, struct wnode *s, int key, int mods)
{
    int c = wl_select_count(s), i = wd_attr(s, "multiple") && (s->flags & WNF_EDITED) ? s->sel : wl_select_index(s);
    if (key == 16) i--; else if (key == 14) i++; else if (key == 1) i = 0; else if (key == 5) i = c - 1; else if (key == ' ') { lista_elige(p, s, i, 1); return 1; } else return 0;
    if (i < 0) i = 0;
    if (i >= c) i = c - 1;
    lista_elige(p, s, i, (mods & 1) && key != 1 && key != 5 ? 2 : 0); return 1;
}
/* ------------------------------------------------------------ fechas y horas: se escriben por partes (dia, mes, ano...) */
static const uint8_t FPARTE[6][5] = { { 0 }, { 2, 1, 0 }, { 3, 4 }, { 2, 1, 0, 3, 4 }, { 1, 0 }, { 1, 0 } }; static const uint8_t FNUM[6] = { 0, 3, 2, 5, 2, 2 };
static int dias_mes(int a, int m) { static const uint8_t D[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }; if (m < 1 || m > 12) return 31; return m == 2 && a > 0 && ((a % 4 == 0 && a % 100) || a % 400 == 0) ? 29 : D[m - 1]; }
static void fecha_abre(struct wpage *p, struct wnode *n)
{
    struct wlay *L = p->lay; if (!L || L->fecha_n == n) return;
    L->fecha_n = n; L->fecha_parte = 0; p->fecha_dig = 0; wl_fecha_lee(wl_ctl_text(n), wl_tipo_fecha(n), L->fecha);
}
static void cifras(struct wb *b, int v, int n) { char t[16]; int k = wu_itoa(v, t); t[k] = 0; for (; k < n; k++) wb_addc(b, '0'); wb_add(b, t); }
/* escribe el valor si esta completo (o vacio si no) y avisa si ha cambiado */
static void fecha_pon(struct wpage *p, struct wnode *n)
{
    int *f = p->lay->fecha, t = wl_tipo_fecha(n), todo = 1; struct wb b = {0}; for (int i = 0; i < FNUM[t]; i++) if (f[FPARTE[t][i]] < 0) todo = 0;
    if (todo && (t == 1 || t == 3) && f[2] > dias_mes(f[0], f[1])) todo = 0;
    if (todo && t != 2 && f[0] < 1) todo = 0;
    if (todo) {
        if (t != 2) { cifras(&b, f[0], 4); wb_add(&b, t == 5 ? "-W" : "-"); cifras(&b, f[1], 2); }
        if (t == 1 || t == 3) { wb_addc(&b, '-'); cifras(&b, f[2], 2); }
        if (t == 3) wb_addc(&b, 'T');
        if (t == 2 || t == 3) { cifras(&b, f[3], 2); wb_addc(&b, ':'); cifras(&b, f[4], 2); }
    }
    const char *v = b.p ? b.p : ""; if (!wu_streq(v, wl_ctl_text(n))) { set_value(p, n, v, b.len, 0); avisa_valor(p, n, 1); foco_orig(p, n->value); }
    wb_free(&b); p->need_style = 1;
}
static void fecha_pulsa(struct wpage *p, struct wnode *n, int px)
{
    struct wlay *L = p->lay; struct wlcaja c; fecha_abre(p, n); if (!L || !n->st || !n->box || !wl_caja(L, n, 0, 0, &c)) return;
    int t = wl_tipo_fecha(n), x = px - c.x - n->box->bl - n->box->pl; L->fecha_parte = 0; p->fecha_dig = 0;
    for (int i = 0; i < FNUM[t]; i++) { struct wb b = {0}; int a = 0, z = 0; wl_fecha_texto(t, L->fecha, &b, i, &a, &z); if (b.p && x >= wl_texto_ancho(n->st, b.p, (uint32_t)a) - 2) L->fecha_parte = i; wb_free(&b); }
    caret_reset(p);
}
static int fecha_tecla(struct wpage *p, struct wnode *n, int key, const char *utf8, int mods)
{
    struct wlay *L = p->lay; int t = wl_tipo_fecha(n), np = FNUM[t]; if (!L || (mods & 2) || key == 13 || key == 10 || key == 9 || key == 27) return 0;
    fecha_abre(p, n); int q = FPARTE[t][L->fecha_parte], *f = L->fecha;
    static const int MIN[5] = { 1, 1, 1, 0, 0 }, MAX[5] = { 9999, 12, 31, 23, 59 }; int mx = t == 5 && q == 1 ? 53 : MAX[q], mn = MIN[q];
    if (wd_attr(n, "readonly") && key != 2 && key != 6) return 1;
    if (key == 2 || key == 6) { L->fecha_parte += key == 2 ? -1 : 1; if (L->fecha_parte < 0) L->fecha_parte = 0; if (L->fecha_parte >= np) L->fecha_parte = np - 1; p->fecha_dig = 0; caret_reset(p); return 1; }
    if (key == 16 || key == 14) {
        if (f[q] < 0) { int a, m, d, h, mi; wjs_hoy(&a, &m, &d, &h, &mi); int hoy[5] = { a, m, d, h, mi }; f[q] = t == 5 && q == 1 ? 1 : hoy[q]; }
        else { f[q] += key == 16 ? 1 : -1; if (f[q] > mx) f[q] = mn; if (f[q] < mn) f[q] = mx; }
        p->fecha_dig = 0; fecha_pon(p, n); return 1;
    }
    if (key == 8 || key == 127 || key == 4 || key == WPK_CORTAR) { f[q] = -1; p->fecha_dig = 0; fecha_pon(p, n); return 1; }
    if (key == WPK_PEGAR) { int g[5]; wl_fecha_lee(utf8, t, g); int ok = 1; for (int i = 0; i < np; i++) if (g[FPARTE[t][i]] < 0) ok = 0; if (ok) { memcpy(f, g, sizeof g); fecha_pon(p, n); } return 1; }
    if (utf8 && wu_isdigit(utf8[0])) {
        int d = utf8[0] - '0', lleno; if (!p->fecha_dig) f[q] = -1;
        int v = p->fecha_dig ? f[q] * 10 + d : d; if (v > mx) v = d;
        f[q] = v; p->fecha_dig++;
        lleno = q == 0 ? p->fecha_dig >= 4 : p->fecha_dig >= 2 || v * 10 > mx;
        if (lleno) { if (f[q] < mn) f[q] = mn; p->fecha_dig = 0; if (L->fecha_parte < np - 1) L->fecha_parte++; }
        fecha_pon(p, n); return 1;
    }
    if (utf8 && (utf8[0] == '/' || utf8[0] == '-' || utf8[0] == ':' || utf8[0] == ' ' || utf8[0] == '.' || utf8[0] == ',')) { if (p->fecha_dig && L->fecha_parte < np - 1) L->fecha_parte++; p->fecha_dig = 0; caret_reset(p); return 1; }
    return utf8 && utf8[0] != 0;
}
