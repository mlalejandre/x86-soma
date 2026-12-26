/* SOMA_967_MAQUETA (incluido en web_css.c): grid-template-columns/rows y grid-auto-columns/rows -> struct wpistas. Se guardan como texto y se
 * convierten al acabar la cascada; las iguales se comparten. */
static int pi_ancho(struct actx *a, const char *s, uint32_t n, struct wlen *o)   /* una medida de pista */
{
    memset(o, 0, sizeof *o); if (is_kw(s, n, "auto")) { o->kind = LK_AUTO; return 1; }
    if (is_kw(s, n, "min-content")) { o->kind = LK_MINC; return 1; }
    if (is_kw(s, n, "max-content")) { o->kind = LK_MAXC; return 1; }
    int64_t m; const char *p = q_num(s, s + n, &m); if (p && s + n - p == 2 && wu_strnieq(p, "fr", 2)) { o->kind = LK_FR; o->px = (int32_t)(m / 10000); return m >= 0; }
    return parse_len(s, n, &a->lc, o, 0) && o->kind == LK_VAL;
}
static int pi_una(struct actx *a, const char *s, uint32_t n, struct wpista *t)
{
    if (n > 7 && wu_strnieq(s, "minmax(", 7)) {
        const char *u, *v, *p = parte_coma(s + 7, s + n - 1, &u, &v); if (!p || !pi_ancho(a, u, (uint32_t)(v - u), &t->mn)) return 0;
        if (!parte_coma(p, s + n - 1, &u, &v) || !pi_ancho(a, u, (uint32_t)(v - u), &t->mx)) return 0;
        if (t->mn.kind == LK_FR) t->mn.kind = LK_AUTO;
        return 1;
    }
    if (n > 12 && wu_strnieq(s, "fit-content(", 12)) { if (!pi_ancho(a, s + 12, n - 13, &t->mx) || t->mx.kind != LK_VAL) return 0; memset(&t->mn, 0, sizeof t->mn); t->mn.kind = LK_AUTO; t->mx.kind = LK_FITC; return 1; }
    if (!pi_ancho(a, s, n, &t->mx)) return 0;
    t->mn = t->mx; if (t->mx.kind == LK_FR) { memset(&t->mn, 0, sizeof t->mn); t->mn.kind = LK_AUTO; } return 1;
}
struct pinom { char b[600]; uint32_t n; };
static void pi_nombres(struct pinom *N, const char *s, const char *e, int linea)
{
    while (s < e) { while (s < e && wu_isspace(*s)) s++; const char *a = s; while (s < e && !wu_isspace(*s)) s++; uint32_t l = (uint32_t)(s - a); if (l && N->n + l + 8 < sizeof N->b) { N->n += (uint32_t)wu_itoa(linea, N->b + N->n); N->b[N->n++] = ':'; memcpy(N->b + N->n, a, l); N->n += l; N->b[N->n++] = ';'; } }
}
static int pi_lista(struct actx *a, const char *p, const char *e, struct wpistas *g, struct pinom *N, int prof)
{
    while (p < e) {
        while (p < e && wu_isspace(*p)) p++;
        if (p >= e) break;
        if (*p == '[') { const char *q = p + 1; while (q < e && *q != ']') q++; pi_nombres(N, p + 1, q, g->sub ? g->sub++ - 1 : g->n); p = q < e ? q + 1 : e; continue; }
        const char *t = p; int d = 0; while (p < e && !(!d && (wu_isspace(*p) || *p == '['))) { if (*p == '(') d++; else if (*p == ')' && !--d) { p++; break; } p++; }      /* SOMA_1122: "minmax(0,1fr)max(340px,33%)", sin espacio */
        uint32_t n = (uint32_t)(p - t);
        if (is_kw(t, n, "subgrid") && !g->n && !prof) { g->sub = 1; continue; }
        if (n > 7 && wu_strnieq(t, "repeat(", 7)) {
            const char *u, *v, *q = parte_coma(t + 7, t + n - 1, &u, &v); if (!q || prof) return 0;
            int af = is_kw(u, (uint32_t)(v - u), "auto-fill"), at = is_kw(u, (uint32_t)(v - u), "auto-fit"), k = af || at ? 1 : wu_atoi(u); if (k < 1) return 0;
            if (af || at) { g->rep_at = g->n; g->rep_fit = (int16_t)at; }
            for (int i = 0; i < k && g->n < WP_N; i++) if (!pi_lista(a, q, t + n - 1, g, N, 1)) return 0;
            if (af || at) g->rep_n = (int16_t)(g->n - g->rep_at);
            continue;
        }
        if (g->n >= WP_N) return 1;
        if (!pi_una(a, t, n, &g->p[g->n])) return 0;
        g->n++;
    }
    return 1;
}
static const struct wpistas *pi_de(struct actx *a, const struct wstyle *st, const char *txt)
{
    struct wcss *c = a->c; struct pik { const char *t; int32_t fp, vw, vh, rp; } key; memset(&key, 0, sizeof key); key.t = txt; key.fp = st->font_px; key.vw = a->lc.vw; key.vh = a->lc.vh; key.rp = a->lc.root_px;
    struct pikn { struct pikn *sig; struct pik k; const struct wpistas *g; } **k = (struct pikn **)&c->pks[wu_hash((const char *)&key, sizeof key) & 63];
    for (struct pikn *q = *k; q; q = q->sig) if (!memcmp(&q->k, &key, sizeof key)) return q->g;
    static struct wpistas G; static struct pinom N; memset(&G, 0, sizeof G); N.n = 0; int s = a->lc.font_px; a->lc.font_px = st->font_px; int ok = pi_lista(a, txt, txt + wu_strlen(txt), &G, &N, 0) && (G.n || G.sub); a->lc.font_px = s;
    struct wpistas *g = 0; if (ok) { uint32_t z = (uint32_t)(sizeof G - sizeof G.p + sizeof G.p[0] * (uint32_t)G.n); g = (struct wpistas *)wa_alloc(&c->d->ar, z); if (g) { memcpy(g, &G, z); g->nom = N.n ? css_guarda(c, N.b, N.n) : 0; } }
    struct pikn *q = (struct pikn *)wa_alloc(&c->d->ar, sizeof *q); if (q) { q->k = key; q->g = g; q->sig = *k; *k = q; } return g;
}
static void pi_fija(struct actx *a, struct wstyle *st) { for (int i = 0; i < 4; i++) st->gt[i] = st->gts[i] && (st->display == D_GRID || st->display == D_INLINE_GRID) ? pi_de(a, st, st->gts[i]) : 0; for (int i = 2; i < 4; i++) if (st->gt[i] && !st->gt[i]->n) st->gt[i] = 0; }
/* grid-template y grid: "filas / columnas", con o sin areas entre comillas; grid tambien "auto-flow / ..." */
static void pi_corta(struct actx *a, struct wstyle *st, const char *v, uint32_t vl, int todo)
{
    for (int i = 0; i < (todo ? 4 : 2); i++) st->gts[i] = 0;
    if (st->gx) st->gx->areas = 0;
    if (todo) st->grid_flow = 0;
    if (is_kw(v, vl, "none")) return;
    const char *e = v + vl, *b = v; int d = 0; char q = 0; for (; b < e && !(*b == '/' && !d && !q); b++) { if (q) { if (*b == q) q = 0; } else if (*b == '"' || *b == '\'') q = *b; else if (*b == '(' || *b == '[') d++; else if (*b == ')' || *b == ']') d--; }
    struct wb ar = {0}, fi = {0}; int sin = 0, afl[2] = { 0, 0 }; const char *cs = b < e ? b + 1 : e;
    for (const char *p = v; p < b;) {                                      /* filas: "a a" 40px "b c" auto */
        while (p < b && wu_isspace(*p)) p++;
        if (p >= b) break;
        if (*p == '"' || *p == '\'') { const char *t = p++; while (p < b && *p != *t) p++; if (p < b) p++; if (sin) wb_add(&fi, " auto"); wb_addn(&ar, t, (uint32_t)(p - t)); wb_addc(&ar, ' '); sin = 1; continue; }
        const char *t = p; int dd = 0; while (p < b && !((wu_isspace(*p) || *p == '"' || *p == '\'') && !dd)) { if (*p == '(' || *p == '[') dd++; else if ((*p == ')' || *p == ']') && !--dd) { p++; break; } p++; }
        if (is_kw(t, (uint32_t)(p - t), "auto-flow")) { afl[0] = 1; continue; }
        if (is_kw(t, (uint32_t)(p - t), "dense")) { st->grid_flow |= 2; continue; }
        wb_addc(&fi, ' '); wb_addn(&fi, t, (uint32_t)(p - t)); if (*t != '[') sin = 0;
    }
    if (sin) wb_add(&fi, " auto");
    while (cs < e && wu_isspace(*cs)) cs++;
    if (e - cs >= 9 && wu_strnieq(cs, "auto-flow", 9)) { afl[1] = 1; cs += 9; while (cs < e && wu_isspace(*cs)) cs++; if (e - cs >= 5 && wu_strnieq(cs, "dense", 5)) { cs += 5; st->grid_flow |= 2; while (cs < e && wu_isspace(*cs)) cs++; } }
    if (ar.len) { struct wgx *g = gx_of(a, st); if (g) g->areas = wa_strndup(&a->c->d->ar, ar.p, ar.len); }
    const char *f = fi.p ? fi.p : ""; uint32_t fn = fi.len; while (fn && *f == ' ') { f++; fn--; }
    if (afl[1]) st->grid_flow |= 1;
    if (fn && !is_kw(f, fn, "none")) st->gts[afl[0] ? 3 : 1] = css_guarda(a->c, f, fn);
    if (cs < e && !is_kw(cs, (uint32_t)(e - cs), "none")) st->gts[afl[1] ? 2 : 0] = css_guarda(a->c, cs, (uint32_t)(e - cs));
    wb_free(&ar); wb_free(&fi);
}
