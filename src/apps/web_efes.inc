/* SOMA_981_EFECTOS, la parte de estilos (incluido en web_css.c): filter, backdrop-filter, clip-path, mask, mix-blend-mode y text-shadow. Los textos
 * se guardan en st->ef y st->mk; aqui, acabada la cascada, se convierten. Los iguales se comparten. Quien los dibuja es web_efecto.inc. */
static const void *igual_guarda(struct wcss *c, const void *p, uint32_t sz)
{
    uint32_t h = wu_hash((const char *)p, sz) ^ sz; struct wig { struct wig *sig; uint32_t h, sz; uint64_t d[]; } **k = (struct wig **)(void *)&c->igs[h & 127];
    for (struct wig *q = *k; q; q = q->sig) if (q->h == h && q->sz == sz && !memcmp(q->d, p, sz)) return q->d;
    struct wig *q = (struct wig *)wa_alloc(&c->d->ar, (uint32_t)sizeof *q + sz); if (!q) return 0;
    q->h = h; q->sz = sz; memcpy(q->d, p, sz); q->sig = *k; *k = q; return q->d;
}
/* el siguiente "nombre(...)"; 0 = no hay mas */
static const char *fun_sig(const char *p, const char *e, const char **f, uint32_t *fl, const char **s, const char **t)
{
    while (p < e && (wu_isspace(*p) || *p == ',')) p++;
    if (p >= e) return 0;
    *f = p; while (p < e && *p != '(' && !wu_isspace(*p)) p++;
    *fl = (uint32_t)(p - *f); if (p >= e || *p != '(') { *s = *t = p; return p; }
    int d = 1; *s = ++p; while (p < e && d) { if (*p == '(') d++; else if (*p == ')') d--; p++; }
    *t = d ? p : p - 1; return p;
}
static int px16(struct actx *a, const char *s, uint32_t n, int32_t *o)   /* longitud en 1/16 de pixel */
{
    int64_t m; const char *p = q_num(s, s + n, &m); struct wlen l;
    if (p && s + n - p == 2 && wu_strnieq(p, "px", 2)) { *o = (int32_t)(m * 16 / 1000000); return 1; }
    if (!parse_len(s, n, &a->lc, &l, 1) || l.kind != LK_VAL || l.pct) return 0;
    *o = l.px * 16; return 1;
}
static const struct { const char *n; uint8_t op; } FI_NOM[] = { { "blur", FI_BLUR }, { "brightness", FI_BRILLO }, { "contrast", FI_CONTRASTE }, { "grayscale", FI_GRIS }, { "hue-rotate", FI_GIRO }, { "invert", FI_INVIERTE }, { "opacity", FI_OPACO }, { "saturate", FI_SATURA }, { "sepia", FI_SEPIA }, { "drop-shadow", FI_SOMBRA } };
static int fi_nulo(int op) { return op == FI_BRILLO || op == FI_CONTRASTE || op == FI_OPACO || op == FI_SATURA ? (int)Q1 : 0; }   /* el valor que no hace nada */
static const struct wfilt *fi_lee(struct actx *a, struct wstyle *st, const char *v)
{
    static struct wfilt F; memset(&F, 0, sizeof F); const char *p = v, *e = v + wu_strlen(v), *f, *s, *t; uint32_t fl;
    while (F.n < FI_MAX && (p = fun_sig(p, e, &f, &fl, &s, &t))) {
        struct wfiop *o = &F.o[F.n]; const char *ts; uint32_t tl; int64_t q; memset(o, 0, sizeof *o);
        for (unsigned i = 0; i < sizeof FI_NOM / sizeof *FI_NOM; i++) if (is_kw(f, fl, FI_NOM[i].n)) o->op = FI_NOM[i].op;
        while (s < t && wu_isspace(*s)) s++;
        while (t > s && wu_isspace(t[-1])) t--;
        if (!o->op) { if (is_kw(f, fl, "url")) continue; return 0; }
        if (o->op == FI_BLUR) { if (s < t && !px16(a, s, (uint32_t)(t - s), &o->v)) return 0; if (o->v < 0) return 0; if (o->v > 16 * 400) o->v = 16 * 400; }
        else if (o->op == FI_GIRO) { if (s < t && !tf_angulo(a, s, t, &o->v)) return 0; }
        else if (o->op == FI_SOMBRA) {
            int n = 0, ok; int32_t *L[3] = { &o->x, &o->y, &o->v }; o->c = st->color;
            while ((s = next_tok(s, t, &ts, &tl))) { uint32_t c = tok_color(ts, tl, st->color, &ok); if (ok) { o->c = c; continue; } if (n >= 3 || !px16(a, ts, tl, L[n])) return 0; n++; }
            if (n < 2) return 0;
        } else {
            q = Q1; if (s < t && !tf_numero(a, s, t, &q)) return 0;
            if (q < 0) return 0;
            if ((o->op == FI_GRIS || o->op == FI_SEPIA || o->op == FI_INVIERTE || o->op == FI_OPACO) && q > Q1) q = Q1;
            o->v = (int32_t)(q > 100 * Q1 ? 100 * Q1 : q);
        }
        F.n++;
    }
    return F.n ? (const struct wfilt *)igual_guarda(a->c, &F, (uint32_t)(sizeof F - sizeof F.o + sizeof F.o[0] * F.n)) : 0;
}
static int cl_len(struct actx *a, const char *s, uint32_t n, struct wlen *o) { return parse_len(s, n, &a->lc, o, 1) && o->kind == LK_VAL; }
static const struct wclipf *cl_lee(struct actx *a, const char *v)
{
    static struct wclipf C; memset(&C, 0, sizeof C); const char *p = v, *e = v + wu_strlen(v), *f, *s, *t, *ts; uint32_t fl, tl; int hay = 0;
    while ((p = fun_sig(p, e, &f, &fl, &s, &t))) {
        if (is_kw(f, fl, "border-box") || is_kw(f, fl, "margin-box") || is_kw(f, fl, "fill-box") || is_kw(f, fl, "stroke-box") || is_kw(f, fl, "view-box")) continue;
        if (is_kw(f, fl, "padding-box")) { C.caja = 1; continue; }
        if (is_kw(f, fl, "content-box")) { C.caja = 2; continue; }
        hay = 1;
        if (is_kw(f, fl, "inset") || is_kw(f, fl, "rect") || is_kw(f, fl, "xywh")) {
            const char *q = s; int n = 0, rn[2] = { 0, 0 }, k = -1; struct wlen l[4], r[2][4]; C.tipo = CL_INSET; C.n = 12;
            while ((q = next_tok(q, t, &ts, &tl))) {
                if (is_kw(ts, tl, "round")) { k = 0; continue; }
                if (k == 0 && tl == 1 && *ts == '/') { k = 1; continue; }
                struct wlen x; if (is_kw(ts, tl, "auto") && k < 0) tf_px(&x, 0); else if (!cl_len(a, ts, tl, &x)) return 0;
                if (k < 0) { if (n >= 4) return 0; l[n++] = x; } else { if (rn[k] >= 4) return 0; r[k][rn[k]++] = x; }
            }
            if (!n) return 0;
            for (int i = 0; i < 4; i++) C.p[i] = l[i < n ? i : i == 3 && n > 1 ? 1 : i == 1 ? 0 : i - 2 < n ? i - 2 : 0];
            if (is_kw(f, fl, "rect")) { if (n != 4) return 0; for (int i = 1; i < 3; i++) { C.p[i].pct = 10000 - C.p[i].pct; C.p[i].px = -C.p[i].px; } }
            if (is_kw(f, fl, "xywh")) { if (n != 4) return 0; C.p[0] = l[1]; C.p[3] = l[0]; for (int i = 0; i < 2; i++) { struct wlen *d = &C.p[i ? 2 : 1]; tf_px(d, 0); d->pct = 10000 - l[i].pct - l[2 + i].pct; d->px = -l[i].px - l[2 + i].px; } }
            for (int j = 0; j < 8; j++) tf_px(&C.p[4 + j], 0);
            if (rn[0]) { if (!rn[1]) { memcpy(r[1], r[0], sizeof r[0]); rn[1] = rn[0]; } for (int q2 = 0; q2 < 2; q2++) for (int i = 0; i < 4; i++) C.p[4 + q2 * 4 + i] = r[q2][i < rn[q2] ? i : i == 3 && rn[q2] > 1 ? 1 : i == 1 ? 0 : i - 2 < rn[q2] ? i - 2 : 0]; }
        } else if (is_kw(f, fl, "circle") || is_kw(f, fl, "ellipse")) {
            int cir = is_kw(f, fl, "circle"), n = 0; const char *q = s; C.tipo = CL_ELIPSE; C.regla = (uint8_t)cir; C.n = 4; for (int i = 0; i < 4; i++) { tf_px(&C.p[i], 0); if (i > 1) C.p[i].pct = 5000; else C.p[i].kind = LK_AUTO; }
            while ((q = next_tok(q, t, &ts, &tl))) {
                if (is_kw(ts, tl, "at")) { fo_pos(a, q, t, &C.p[2], &C.p[3]); break; }
                if (n >= (cir ? 1 : 2)) return 0;
                if (is_kw(ts, tl, "closest-side")) { n++; continue; }
                if (is_kw(ts, tl, "farthest-side")) { C.ext |= (uint8_t)(1 << n); n++; continue; }
                if (!cl_len(a, ts, tl, &C.p[n])) return 0;
                n++;
            }
            if (cir) C.p[1] = C.p[0];
        } else if (is_kw(f, fl, "polygon")) {
            const char *q = s, *u, *w; C.tipo = CL_POLIGONO; C.n = 0;
            while ((q = parte_coma(q, t, &u, &w)) != 0) {
                if (is_kw(u, (uint32_t)(w - u), "evenodd")) { C.regla = 1; continue; }
                if (is_kw(u, (uint32_t)(w - u), "nonzero") || u >= w) continue;
                if (C.n + 2 > CL_MAX) return 0;
                const char *r = u; for (int i = 0; i < 2; i++) { r = next_tok(r, w, &ts, &tl); if (!r || !cl_len(a, ts, tl, &C.p[C.n + i])) return 0; }
                C.n = (uint16_t)(C.n + 2);
            }
            if (C.n < 6) return 0;
        } else return 0;                                                 /* url(#x), path(): sin recorte */
    }
    return hay ? (const struct wclipf *)igual_guarda(a->c, &C, (uint32_t)(sizeof C - sizeof C.p + sizeof C.p[0] * C.n)) : 0;
}
static const char *const MEZ_NOM[] = { "normal", "multiply", "screen", "overlay", "darken", "lighten", "color-dodge", "color-burn", "hard-light", "soft-light", "difference", "exclusion", "hue", "saturation", "color", "luminosity", "plus-lighter", 0 };
const char *wc_mez_nom(int i) { return i >= 0 && i < 17 ? MEZ_NOM[i] : "normal"; }
/* text-shadow: "x y desenfoque color, ..." */
static const struct wsombras *ts_lee(struct actx *a, struct wstyle *st, const char *v, uint32_t vl) { const struct wsombras *q = st->som, *r; so_lee(a, st, v, vl); r = st->som; st->som = q; return r; }
/* las propiedades de aqui, en la cascada. 1 = hecho */
static int ef_pon(struct actx *a, struct wstyle *st, int prop, const char *v, uint32_t vl)
{
    int no = is_kw(v, vl, "none"); const char *g;
    switch (prop) {
    case PR_FILTER: st->ef[0] = no ? 0 : css_guarda(a->c, v, vl); return 1;
    case PR_BACKDROP_FILTER: st->ef[1] = no ? 0 : css_guarda(a->c, v, vl); return 1;
    case PR_CLIP_PATH: st->ef[2] = no ? 0 : css_guarda(a->c, v, vl); return 1;
    case PR_MIX_BLEND_MODE: st->mezcla = 0; for (int i = 0; MEZ_NOM[i]; i++) if (is_kw(v, vl, MEZ_NOM[i])) st->mezcla = (uint8_t)i; return 1;
    case PR_TEXT_SHADOW: st->tsom = no ? 0 : ts_lee(a, st, v, vl); return 1;
    case PR_MASK: st->mk_op = 0; if (no) { memset(st->mk, 0, sizeof st->mk); return 1; } fo_corta(a, st, v, vl, st->mk); return 1;
    case PR_MASK_IMAGE: st->mk[FO_IMG] = no ? 0 : css_guarda(a->c, v, vl); return 1;
    case PR_MASK_SIZE: st->mk[FO_SIZE] = css_guarda(a->c, v, vl); return 1;
    case PR_MASK_POSITION: st->mk[FO_POS] = css_guarda(a->c, v, vl); return 1;
    case PR_MASK_REPEAT: st->mk[FO_REP] = css_guarda(a->c, v, vl); return 1;
    case PR_MASK_ORIGIN: st->mk[FO_ORI] = css_guarda(a->c, v, vl); return 1;
    case PR_MASK_CLIP: st->mk[FO_CLIP] = css_guarda(a->c, v, vl); return 1;
    case PR_MASK_COMPOSITE: g = v; { uint32_t n = 0; while (n < vl && v[n] != ',' && !wu_isspace(v[n])) n++; st->mk_op = (uint8_t)mk_modo(g, n); } return 1;
    default: return 0;
    }
}
static void ef_fija(struct actx *a, struct wstyle *st)
{
    a->lc.font_px = st->font_px;
    st->fil = st->ef[0] ? fi_lee(a, st, st->ef[0]) : 0; st->bdf = st->ef[1] ? fi_lee(a, st, st->ef[1]) : 0; st->rec = st->ef[2] ? cl_lee(a, st->ef[2]) : 0; st->mas = 0;
    if (st->mk[FO_IMG] && !wu_find(st->mk[FO_IMG], "url(#") && !wu_find(st->mk[FO_IMG], "url(\"#")) {
        const char *o = st->mk[FO_ORI]; if (!o) st->mk[FO_ORI] = css_guarda(a->c, "border-box", 10);
        st->mas = fo_haz(a, st, st->mk); st->mk[FO_ORI] = o;
    }
}
/* ---- mezclas para transiciones y animaciones */
static const struct wfilt *mz_fil(struct wcss *c, const struct wfilt *x, const struct wfilt *y, int64_t k)
{
    static const struct wfilt vacio; if (x == y || (k <= 0 && x)) return x;
    if (k == Q1 && y) return y;
    if (!x) x = &vacio;
    if (!y) y = &vacio;
    uint32_t n = x->n > y->n ? x->n : y->n, m = x->n < y->n ? x->n : y->n; for (uint32_t i = 0; i < m; i++) if (x->o[i].op != y->o[i].op) return k < 32768 ? (x->n ? x : 0) : (y->n ? y : 0);
    struct wfilt **s = &c->fi_mz[c->mz_i++ & 63]; if (!*s) *s = (struct wfilt *)wa_alloc(&c->d->ar, sizeof **s);
    struct wfilt *o = *s; if (!o) return y;
    memset(o, 0, sizeof *o); o->n = n;
    for (uint32_t i = 0; i < n; i++) {
        struct wfiop p, q; if (i < x->n) p = x->o[i]; else { memset(&p, 0, sizeof p); p.op = y->o[i].op; p.v = fi_nulo(p.op); }
        if (i < y->n) q = y->o[i]; else { memset(&q, 0, sizeof q); q.op = p.op; q.v = fi_nulo(q.op); }
        o->o[i].op = p.op; o->o[i].v = (int32_t)mz_n(p.v, q.v, k); if (o->o[i].v < 0 && p.op != FI_GIRO) o->o[i].v = 0;
        o->o[i].x = (int32_t)mz_n(p.x, q.x, k); o->o[i].y = (int32_t)mz_n(p.y, q.y, k); o->o[i].c = mz_color(p.c, q.c, k);
    }
    return o;
}
static const struct wclipf *mz_cl(struct wcss *c, const struct wclipf *x, const struct wclipf *y, int64_t k)
{
    if (x == y || k <= 0) return x;
    if (k == Q1) return y;
    if (!x || !y || x->tipo != y->tipo || x->n != y->n || x->regla != y->regla || x->caja != y->caja) return k < 32768 ? x : y;
    for (int i = 0; i < x->n; i++) if (x->p[i].kind != y->p[i].kind) return k < 32768 ? x : y;
    struct wclipf **s = &c->cl_mz[c->mz_i++ & 63]; if (!*s) *s = (struct wclipf *)wa_alloc(&c->d->ar, sizeof **s);
    struct wclipf *o = *s; if (!o) return y;
    memcpy(o, y, sizeof *y - sizeof y->p); for (int i = 0; i < x->n; i++) mz_len(&o->p[i], &x->p[i], &y->p[i], k, 0);
    return o;
}
/* para getComputedStyle: "blur(4px) brightness(0.5)" */
static void txt_q(struct wb *b, int64_t m)                               /* m en millonesimas */
{
    if (m < 0) { wb_addc(b, '-'); m = -m; }
    wb_addint(b, m / 1000000); m = m % 1000000 / 100; if (!m) return;
    char f[4]; int l = 4; for (int i = 3; i >= 0; i--) { f[i] = (char)('0' + m % 10); m /= 10; } while (l && f[l - 1] == '0') l--;
    wb_addc(b, '.'); wb_addn(b, f, (uint32_t)l);
}
const struct wfilt *wc_filtro(struct wcss *c, const char *t)              /* SOMA_1011: el ctx.filter de un canvas */
{
    static struct wstyle st; memset(&st, 0, sizeof st); st.font_px = 10; st.color = 0xFF000000u;
    struct actx a; memset(&a, 0, sizeof a); a.par = &st; a.c = c; a.lc.root_px = c->root_px ? c->root_px : (int)WZ(16); a.lc.vw = c->vw; a.lc.vh = c->vh; a.lc.font_px = st.font_px; a.lc.cqw = c->vw; a.lc.cqh = c->vh;
    return fi_lee(&a, &st, t);
}
void wc_fil_txt(const struct wfilt *f, struct wb *b, void (*color)(uint32_t c, char *o, uint32_t max))
{
    for (uint32_t i = 0; f && i < f->n; i++) {
        const struct wfiop *o = &f->o[i]; if (i) wb_addc(b, ' ');
        for (unsigned k = 0; k < sizeof FI_NOM / sizeof *FI_NOM; k++) if (FI_NOM[k].op == o->op) wb_add(b, FI_NOM[k].n);
        wb_addc(b, '(');
        if (o->op == FI_SOMBRA) { char t[48]; color(o->c, t, sizeof t); wb_add(b, t); wb_addc(b, ' '); txt_q(b, (int64_t)o->x * 62500); wb_add(b, "px "); txt_q(b, (int64_t)o->y * 62500); wb_add(b, "px "); }
        if (o->op == FI_BLUR || o->op == FI_SOMBRA) { txt_q(b, (int64_t)o->v * 62500); wb_add(b, "px"); }
        else if (o->op == FI_GIRO) { txt_q(b, (int64_t)o->v * 1000); wb_add(b, "deg"); }
        else txt_q(b, ((int64_t)o->v * 10000 + 32768) / 65536 * 100);
        wb_addc(b, ')');
    }
}
/* la matriz de un filtro de color: r' = m0 r + m1 g + m2 b + m3 a ... (Q16). 0 = no es de color */
int wc_fil_matriz(const struct wfiop *o, int32_t *m)
{
    const int32_t v = o->v, u = (int32_t)Q1 - v; memset(m, 0, 12 * sizeof *m);
    switch (o->op) {
    case FI_BRILLO: m[0] = m[5] = m[10] = v; return 1;
    case FI_CONTRASTE: m[0] = m[5] = m[10] = v; m[3] = m[7] = m[11] = (int32_t)(Q1 / 2 - v / 2); return 1;
    case FI_INVIERTE: m[0] = m[5] = m[10] = (int32_t)(Q1 - 2 * (int64_t)v); m[3] = m[7] = m[11] = v; return 1;
#define P3(i, a, b, c, d, e, f) do { m[i] = (int32_t)((a) + (((int64_t)(d) * u) >> 16)); m[i + 1] = (int32_t)((b) + (((int64_t)(e) * u) >> 16)); m[i + 2] = (int32_t)((c) + (((int64_t)(f) * u) >> 16)); } while (0)
    case FI_GRIS: case FI_SATURA: {                                      /* grayscale(x) = saturate(1 - x) */
        int64_t s = o->op == FI_GRIS ? u : v, z = Q1 - s; const int32_t L[3] = { 13959, 46871, 4706 }; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) m[i * 4 + j] = (int32_t)((L[j] * z >> 16) + (i == j ? s : 0)); return 1; }
    case FI_SEPIA: P3(0, 25756, 50397, 12386, 39780, -50397, -12386); P3(4, 22872, 44958, 11010, -22872, 20578, -11010); P3(8, 17826, 34996, 8585, -17826, -34996, 56951); return 1;
#undef P3
    case FI_GIRO: {
        int64_t c = q_cos(v), s = q_sen(v); static const int32_t A[9] = { 13959, 46871, 4706, 13959, 46871, 4706, 13959, 46871, 4706 }, C[9] = { 51577, -46871, -4706, -13959, 18665, -4706, -13959, -46871, 60830 }, S[9] = { -13959, -46871, 60830, 9372, 9175, -18547, -51577, 46871, 4706 };
        for (int i = 0; i < 9; i++) m[i / 3 * 4 + i % 3] = (int32_t)(A[i] + ((C[i] * c + S[i] * s) >> 16));
        return 1; }
    default: return 0;
    }
}
