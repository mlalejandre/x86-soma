/* SOMA_998_REMATES (incluido en web_css.c): border-image. bi[0..4]: source, slice, width, outset y repeat, como textos */
static void bi_corta(struct actx *a, struct wstyle *st, const char *v, uint32_t vl)      /* la forma corta: imagen || trozos / anchos / por fuera || repeat */
{
    char t[3][96]; int n[3] = { 0, 0, 0 }, q = 0; struct wb sep = {0}; memset(st->bi, 0, sizeof st->bi);
    int d = 0; for (uint32_t i = 0; i < vl; i++) { if (v[i] == '(') d++; else if (v[i] == ')') d--; if (v[i] == '/' && !d) wb_add(&sep, " / "); else wb_addc(&sep, v[i]); }
    const char *p = sep.p, *e = p ? p + sep.len : p, *ts; uint32_t tl; char rep[40]; int nr = 0;
    while (p && (p = next_tok(p, e, &ts, &tl))) {
        if (tl == 1 && *ts == '/') { if (q < 2) q++; continue; }
        if (is_kw(ts, tl, "none")) continue;
        if (es_img(ts, tl)) { st->bi[0] = css_guarda(a->c, ts, tl); continue; }
        if (is_kw(ts, tl, "stretch") || is_kw(ts, tl, "repeat") || is_kw(ts, tl, "round") || is_kw(ts, tl, "space")) { if (nr + (int)tl + 2 < (int)sizeof rep) { if (nr) rep[nr++] = ' '; memcpy(rep + nr, ts, tl); nr += (int)tl; } continue; }
        if (n[q] + (int)tl + 2 < 96) { if (n[q]) t[q][n[q]++] = ' '; memcpy(t[q] + n[q], ts, tl); n[q] += (int)tl; }
    }
    for (int i = 0; i < 3; i++) if (n[i]) st->bi[1 + i] = css_guarda(a->c, t[i], (uint32_t)n[i]);
    if (nr) st->bi[4] = css_guarda(a->c, rep, (uint32_t)nr);
    wb_free(&sep);
}
static int bi_pon(struct actx *a, struct wstyle *st, int prop, const char *v, uint32_t vl)
{
    switch (prop) {
    case PR_BORDER_IMAGE: bi_corta(a, st, v, vl); return 1;
    case PR_BORDER_IMAGE_SOURCE: st->bi[0] = is_kw(v, vl, "none") ? 0 : css_guarda(a->c, v, vl); return 1;
    case PR_BORDER_IMAGE_SLICE: st->bi[1] = css_guarda(a->c, v, vl); return 1;
    case PR_BORDER_IMAGE_WIDTH: st->bi[2] = css_guarda(a->c, v, vl); return 1;
    case PR_BORDER_IMAGE_OUTSET: st->bi[3] = css_guarda(a->c, v, vl); return 1;
    case PR_BORDER_IMAGE_REPEAT: st->bi[4] = css_guarda(a->c, v, vl); return 1;
    default: return 0;
    }
}
/* cuatro valores (o menos, repetidos como en margin). Un numero suelto: kind LK_NONE y px en centesimas; auto: LK_AUTO */
static void bi_cuatro(struct actx *a, const char *v, struct wlen *o, int def, uint8_t *fill)
{
    int n = 0; const char *ts, *e = v ? v + wu_strlen(v) : 0; uint32_t tl;
    while (v && n < 4 && (v = next_tok(v, e, &ts, &tl))) {
        char b[24]; const char *q = b; int32_t x; if (is_kw(ts, tl, "fill")) { if (fill) *fill = 1; continue; }
        if (tl < sizeof b) { memcpy(b, ts, tl); b[tl] = 0; if (parse_num(&q, &x) && !*q) { memset(&o[n], 0, sizeof *o); o[n].kind = LK_NONE; o[n].px = x / 10; n++; continue; } }
        if (is_kw(ts, tl, "auto")) { memset(&o[n], 0, sizeof *o); o[n++].kind = LK_AUTO; continue; }
        if (parse_len(ts, tl, &a->lc, &o[n], 0)) n++;
    }
    while (fill && !*fill && v && (v = next_tok(v, e, &ts, &tl))) if (is_kw(ts, tl, "fill")) *fill = 1;
    if (!n) { memset(o, 0, sizeof *o); o[0].kind = LK_NONE; o[0].px = def; n = 1; }
    if (n < 2) o[1] = o[0];
    if (n < 3) o[2] = o[0];
    if (n < 4) o[3] = o[1];
}
static void bi_fija(struct actx *a, struct wstyle *st)
{
    st->bim = 0; if (!st->bi[0]) return;
    static struct wbimg B; memset(&B, 0, sizeof B); const char *fo[7] = { st->bi[0], 0, 0, 0, 0, 0, 0 }; B.f = fo_haz(a, st, fo); if (!B.f || B.f->c[0].tipo == WF_NADA) return;
    bi_cuatro(a, st->bi[1], B.corte, 10000, &B.lleno); bi_cuatro(a, st->bi[2], B.ancho, 100, 0); bi_cuatro(a, st->bi[3], B.fuera, 0, 0);
    if (st->bi[4]) { const char *p = st->bi[4], *e = p + wu_strlen(p), *ts; uint32_t tl; int k = 0; while (k < 2 && (p = next_tok(p, e, &ts, &tl))) B.rep[k++] = is_kw(ts, tl, "repeat") ? 1 : is_kw(ts, tl, "round") ? 2 : is_kw(ts, tl, "space") ? 3 : 0; if (k == 1) B.rep[1] = B.rep[0]; }
    st->bim = (const struct wbimg *)igual_guarda(a->c, &B, sizeof B);
}
