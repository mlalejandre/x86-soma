/* SOMA_965_PINTURA, la parte de estilos (incluido en web_css.c): las capas de background con sus degradados, las listas de sombras y las
 * esquinas. Las propiedades se guardan como textos (st->fo) y aqui, ya acabada la cascada, se convierten en un wfondo; los iguales se comparten.
 * Quien los dibuja es web_fondo.inc (web_layout.c). */
enum { FO_IMG, FO_POS, FO_SIZE, FO_REP, FO_ATT, FO_ORI, FO_CLIP };
static const char *parte_coma(const char *p, const char *e, const char **s, const char **t)   /* el siguiente trozo hasta una coma de fuera; 0 = no hay mas */
{
    if (p > e || !p) return 0;
    int d = 0; const char *q = p; while (q < e && !(*q == ',' && !d)) { if (*q == '(') d++; else if (*q == ')') d--; else if (*q == '"' || *q == '\'') { char c = *q++; while (q < e && *q != c) { if (*q == '\\') q++; q++; } } q++; }
    *s = p; *t = q > e ? e : q; while (*s < *t && wu_isspace(**s)) (*s)++;
    while (*t > *s && wu_isspace((*t)[-1])) (*t)--;
    return q + 1;
}
static int es_img(const char *t, uint32_t n)
{
    if (n > 7 && t[0] == '-' && t[1] == 'w') { t += 8; n -= 8; }                 /* -webkit- */
    return (n > 4 && wu_strnieq(t, "url(", 4)) || (n > 10 && wu_strnieq(t, "image-set(", 10)) || (n > 12 && t[n - 1] == ')' && (wu_strnieq(t, "linear-grad", 11) || wu_strnieq(t, "radial-grad", 11) || wu_strnieq(t, "conic-grad", 10) || wu_strnieq(t, "repeating-", 10)));
}
/* mask-composite: 0 add, 1 subtract, 2 intersect, 3 exclude; -1 = otra cosa */
static int mk_modo(const char *s, uint32_t n)
{
    static const char *const K[] = { "add", "subtract", "intersect", "exclude", "source-over", "source-out", "source-in", "xor" }; for (int i = 0; i < 8; i++) if (is_kw(s, n, K[i])) return i & 3;
    return -1;
}
/* background: cada capa reparte sus trozos; se quedan en st->fo como si se hubieran escrito por separado */
static void fo_corta(struct actx *a, struct wstyle *st, const char *v, uint32_t vl, const char **D)   /* D: st->fo o st->mk (mask) */
{
    static const char *const DEF[7] = { "none", "0% 0%", "auto", "repeat", "scroll", "padding-box", "border-box" };
    struct wb o[7]; memset(o, 0, sizeof o); const char *p = v, *e = v + vl, *s, *t; int cap = 0;
    while ((p = parte_coma(p, e, &s, &t)) != 0 && cap++ < 12) {
        int cajas = 0, barra = 0; uint32_t n0[7]; if (cap > 1) for (int i = 0; i < 7; i++) wb_addc(&o[i], ',');
        for (int i = 0; i < 7; i++) n0[i] = o[i].len;
        const char *ts; uint32_t tl; const char *q = s;
        while ((q = next_tok(q, t, &ts, &tl))) {
            int k = -1, ok;
            if (tl == 1 && *ts == '/') { barra = 1; continue; }
            if (D == st->mk) { int m = mk_modo(ts, tl); if (m >= 0) { if (cap == 1) st->mk_op = (uint8_t)m; continue; } if (is_kw(ts, tl, "alpha") || is_kw(ts, tl, "luminance") || is_kw(ts, tl, "match-source") || is_kw(ts, tl, "no-clip")) continue; }   /* SOMA_981 */
            if (es_img(ts, tl) || is_kw(ts, tl, "none")) k = FO_IMG;
            else if (is_kw(ts, tl, "scroll") || is_kw(ts, tl, "fixed") || is_kw(ts, tl, "local")) k = FO_ATT;
            else if (is_kw(ts, tl, "border-box") || is_kw(ts, tl, "padding-box") || is_kw(ts, tl, "content-box") || is_kw(ts, tl, "text")) { k = cajas++ ? FO_CLIP : FO_ORI; if (k == FO_ORI) { wb_addn(&o[FO_CLIP], ts, tl); if (is_kw(ts, tl, "text")) continue; } else { o[FO_CLIP].len = n0[FO_CLIP]; } }
            else if (is_kw(ts, tl, "repeat") || is_kw(ts, tl, "no-repeat") || is_kw(ts, tl, "repeat-x") || is_kw(ts, tl, "repeat-y") || is_kw(ts, tl, "round") || is_kw(ts, tl, "space")) k = FO_REP;
            else if (barra) k = FO_SIZE;
            else { (void)tok_color(ts, tl, st->color, &ok); if (ok) continue; k = FO_POS; }
            if (o[k].len > n0[k]) wb_addc(&o[k], ' ');
            wb_addn(&o[k], ts, tl);
        }
        for (int i = 0; i < 7; i++) if (o[i].len == n0[i]) wb_add(&o[i], D == st->mk && i == FO_ORI ? "border-box" : DEF[i]);
    }
    for (int i = 0; i < 7; i++) { D[i] = o[i].p ? css_guarda(a->c, o[i].p, o[i].len) : 0; wb_free(&o[i]); }
}
/* "left 10px top 20%", "center", "right"... -> dos longitudes: pct % del hueco que sobra + px */
static void fo_pos(struct actx *a, const char *s, const char *t, struct wlen *x, struct wlen *y)
{
    struct { int kw; struct wlen l; } k[4]; int n = 0; const char *ts; uint32_t tl; tf_px(x, 0); tf_px(y, 0);
    while (n < 4 && (s = next_tok(s, t, &ts, &tl))) {
        k[n].kw = is_kw(ts, tl, "left") ? 1 : is_kw(ts, tl, "right") ? 2 : is_kw(ts, tl, "top") ? 3 : is_kw(ts, tl, "bottom") ? 4 : is_kw(ts, tl, "center") ? 5 : 0;
        if (!k[n].kw && !(parse_len(ts, tl, &a->lc, &k[n].l, 1) && k[n].l.kind == LK_VAL)) return;
        n++;
    }
    int ex = 0, puesto[2] = { 0, 0 }; struct wlen *D[2] = { x, y }; if (!n) return;
    if (n == 1) { D[0]->pct = D[1]->pct = 5000; }
    if (n >= 2 && ((k[0].kw == 3 || k[0].kw == 4) || k[n - 1].kw == 1 || k[n - 1].kw == 2)) ex = 1;       /* vertical primero */
    for (int i = 0; i < n; i++) {
        int c = k[i].kw, eje = c == 1 || c == 2 ? 0 : c == 3 || c == 4 ? 1 : !puesto[ex] ? ex : !ex; if (puesto[eje]) eje = !eje; if (puesto[eje]) return;
        struct wlen *d = D[eje]; puesto[eje] = 1; d->px = 0; d->pct = c == 2 || c == 4 ? 10000 : c == 5 ? 5000 : 0;
        if (!c) *d = k[i].l; else if (c != 5 && i + 1 < n && !k[i + 1].kw && (n > 2)) { i++; if (c == 2 || c == 4) { d->px = -k[i].l.px; d->pct = 10000 - k[i].l.pct; } else *d = k[i].l; }
    }
}
/* las paradas de un degradado. con: conico (angulos) */
static int fo_paradas(struct actx *a, struct wfcapa *f, const char *p, const char *e, int con)
{
    struct wfcol *c = f->col; int n = 0; const char *s, *t;
    while ((p = parte_coma(p, e, &s, &t)) != 0 && n < WF_COL) {
        const char *ts; uint32_t tl; const char *q = s; int hay = 0, np = 0; uint32_t col = 0; struct wlen l[2]; memset(l, 0, sizeof l);
        while ((q = next_tok(q, t, &ts, &tl))) {
            int ok; int32_t g; struct wlen x; uint32_t cc = tok_color(ts, tl, f->cc, &ok); if (ok) { col = cc; hay = 1; continue; }
            if (np < 2 && con && ts[tl - 1] != '%' && tf_angulo(a, ts, ts + tl, &g)) { tf_px(&l[np], g); np++; continue; }
            if (np < 2 && parse_len(ts, tl, &a->lc, &x, 1) && x.kind == LK_VAL) { l[np++] = x; continue; }
            return 0;
        }
        if (!hay && !np) return 0;
        if (hay) { c[n].c = col; c[n].hay = np > 0; c[n].p = l[0]; c[n].sug = 0; n++; if (np == 2 && n < WF_COL) { c[n] = c[n - 1]; c[n].p = l[1]; n++; } }
        else if (n) { c[n].sug = 1; c[n].hay = 1; c[n].p = l[0]; c[n].c = 0; n++; }
    }
    if (n == 1) { c[1] = c[0]; n = 2; }
    f->n = (uint8_t)n; return n > 1;
}
static int fo_imagen(struct actx *a, struct wfcapa *f, const char *s, const char *t)
{
    f->tipo = WF_NADA; if (t - s > 8 && wu_strnieq(s, "-webkit-", 8)) s += 8;
    if (t - s > 10 && wu_strnieq(s, "image-set(", 10)) { const char *u, *v; const char *p = s + 10; if (!parte_coma(p, t - 1, &u, &v)) return 0; const char *ts; uint32_t tl; if (!next_tok(u, v, &ts, &tl)) return 0; if (*ts == '"' || *ts == '\'') { f->tipo = WF_URL; f->url = css_guarda(a->c, ts + 1, tl - 2); return 1; } s = ts; t = ts + tl; }
    if (t - s > 4 && wu_strnieq(s, "url(", 4)) {
        const char *p = s + 4, *e = t - 1; while (p < e && wu_isspace(*p)) p++;
        while (e > p && wu_isspace(e[-1])) e--;
        if (p < e && (*p == '"' || *p == '\'')) { p++; if (e > p) e--; }
        if (e <= p) return 0;
        const char *u = css_unescape188(&a->c->d->ar, p, (uint32_t)(e - p)); f->tipo = WF_URL; f->url = u ? css_guarda(a->c, u, wu_strlen(u)) : 0; return f->url != 0;
    }
    f->repite = t - s > 10 && wu_strnieq(s, "repeating-", 10); if (f->repite) s += 10;
    int k = t - s < 12 ? 0 : wu_strnieq(s, "linear-", 7) ? WF_LINEAL : wu_strnieq(s, "radial-", 7) ? WF_RADIAL : wu_strnieq(s, "conic-", 6) ? WF_CONICO : 0; if (!k) return 0;
    while (s < t && *s != '(') s++;
    s++; t--; const char *u, *v, *ts; uint32_t tl; const char *p = parte_coma(s, t, &u, &v); if (!p) return 0;
    int ok = 0, usado = 0; if (next_tok(u, v, &ts, &tl)) (void)tok_color(ts, tl, f->cc, &ok);
    f->ang = k == WF_LINEAL ? 180000 : 0; f->cx.kind = f->cy.kind = LK_VAL; f->cx.pct = f->cy.pct = 5000; f->ext = 3;     /* farthest-corner */
    if (!ok) {
        const char *q = u; int32_t g; struct wlen l; int nl = 0;
        while ((q = next_tok(q, v, &ts, &tl))) {
            if (is_kw(ts, tl, "at")) { fo_pos(a, q, v, &f->cx, &f->cy); usado = 1; break; }
            if (is_kw(ts, tl, "from")) { usado = 1; continue; }
            if (is_kw(ts, tl, "in")) { usado = 1; q = next_tok(q, v, &ts, &tl); if (!q) break; continue; }            /* espacio de color: se mezcla en sRGB */
            if (is_kw(ts, tl, "to")) { usado = 1; continue; }
            if (k == WF_LINEAL && (is_kw(ts, tl, "left") || is_kw(ts, tl, "right") || is_kw(ts, tl, "top") || is_kw(ts, tl, "bottom"))) { f->lado |= (uint8_t)(is_kw(ts, tl, "left") ? 1 : is_kw(ts, tl, "right") ? 2 : is_kw(ts, tl, "top") ? 4 : 8); usado = 1; continue; }
            if (k != WF_RADIAL && tf_angulo(a, ts, ts + tl, &g)) { f->ang = g; usado = 1; continue; }
            if (k == WF_RADIAL && is_kw(ts, tl, "circle")) { f->circ = 1; usado = 1; continue; }
            if (k == WF_RADIAL && is_kw(ts, tl, "ellipse")) { usado = 1; continue; }
            if (k == WF_RADIAL && tl > 11 && (wu_strnieq(ts, "closest-", 8) || wu_strnieq(ts, "farthest-", 9))) { f->ext = (uint8_t)((ts[0] == 'c' || ts[0] == 'C' ? 0 : 1) | (ts[tl - 1] == 'r' || ts[tl - 1] == 'R' ? 2 : 0)); usado = 1; continue; }
            if (k == WF_RADIAL && nl < 2 && parse_len(ts, tl, &a->lc, &l, 0) && l.kind == LK_VAL) { if (nl++) f->ry = l; else f->rx = f->ry = l; f->ext = 4; usado = 1; if (nl == 1) f->circ = 1; else f->circ = 0; continue; }
            return 0;
        }
        if (!usado) return 0;
    }
    if (!fo_paradas(a, f, usado ? p : s, t, k == WF_CONICO)) return 0;
    f->tipo = (uint8_t)k; return 1;
}
static const struct wfondo *fo_guarda(struct wcss *c, const struct wfondo *f)
{
    uint32_t sz = (uint32_t)(sizeof *f - sizeof f->c + sizeof f->c[0] * f->n), h = wu_hash((const char *)f, sz); struct wfn { struct wfn *sig; uint32_t h, sz; struct wfondo f; } **k = (struct wfn **)&c->fns[h & 127];
    for (struct wfn *q = *k; q; q = q->sig) if (q->h == h && q->sz == sz && !memcmp(&q->f, f, sz)) return &q->f;
    struct wfn *q = (struct wfn *)wa_alloc(&c->d->ar, (uint32_t)(sizeof *q - sizeof q->f) + sz); if (!q) return 0;
    q->h = h; q->sz = sz; memcpy(&q->f, f, sz); q->sig = *k; *k = q; return &q->f;
}
static int fo_caja(const char *s, const char *t, int def) { uint32_t n = (uint32_t)(t - s); return is_kw(s, n, "border-box") ? 0 : is_kw(s, n, "padding-box") ? 1 : is_kw(s, n, "content-box") ? 2 : is_kw(s, n, "text") ? 3 : def; }
static const struct wfondo *fo_haz(struct actx *a, struct wstyle *st, const char *const *fo)
{
    struct wcss *c = a->c;
    struct fok { const char *fo[7]; int32_t fp, vw, vh, rp; uint32_t col; } key; memset(&key, 0, sizeof key); for (int i = 0; i < 7; i++) key.fo[i] = fo[i];
    key.fp = st->font_px; key.vw = a->lc.vw; key.vh = a->lc.vh; key.rp = a->lc.root_px; key.col = st->color; struct fokn { struct fokn *sig; struct fok k; const struct wfondo *f; } **k = (struct fokn **)&c->fks[wu_hash((const char *)&key, sizeof key) & 127];
    for (struct fokn *q = *k; q; q = q->sig) if (!memcmp(&q->k, &key, sizeof key)) return q->f;
    static struct wfondo F; memset(&F, 0, sizeof F); a->lc.font_px = st->font_px;
    const char *im = fo[FO_IMG], *p = im ? im : "none", *e = p + wu_strlen(p), *s, *t; int i = 0;
    while (F.n < WF_CAPAS && (p = parte_coma(p, e, &s, &t)) != 0) {
        struct wfcapa *f = &F.c[F.n]; uint32_t n; const char *q; f->cc = st->color; int hay = fo_imagen(a, f, s, t); f->cc = 0; if (!hay) f->tipo = WF_NADA;
        tf_px(&f->px, 0); tf_px(&f->py, 0); if (fo[FO_POS]) { q = lista_i(fo[FO_POS], i, &n); fo_pos(a, q, q + n, &f->px, &f->py); }
        f->sw.kind = f->sh.kind = LK_AUTO;
        if (fo[FO_SIZE]) { q = lista_i(fo[FO_SIZE], i, &n); if (is_kw(q, n, "cover")) f->modo = 1; else if (is_kw(q, n, "contain")) f->modo = 2; else { const char *ts; uint32_t tl; struct wlen l; const char *r = next_tok(q, q + n, &ts, &tl); if (r && parse_len(ts, tl, &a->lc, &l, 0) && l.kind == LK_VAL) { f->sw = l; f->modo = 3; } if (r && next_tok(r, q + n, &ts, &tl) && parse_len(ts, tl, &a->lc, &l, 0) && l.kind == LK_VAL) { f->sh = l; f->modo = 3; } } }
        if (fo[FO_REP]) { q = lista_i(fo[FO_REP], i, &n); const char *ts; uint32_t tl; const char *r = next_tok(q, q + n, &ts, &tl); if (r) { if (is_kw(ts, tl, "repeat-x")) f->norep = 2; else if (is_kw(ts, tl, "repeat-y")) f->norep = 1; else { f->norep = is_kw(ts, tl, "no-repeat") ? 3 : 0; if (next_tok(r, q + n, &ts, &tl)) f->norep = (uint8_t)((f->norep & 1) | (is_kw(ts, tl, "no-repeat") ? 2 : 0)); } } }
        if (fo[FO_ATT]) { q = lista_i(fo[FO_ATT], i, &n); f->fija = (uint8_t)is_kw(q, n, "fixed"); }
        f->ori = 1; if (fo[FO_ORI]) { q = lista_i(fo[FO_ORI], i, &n); f->ori = (uint8_t)fo_caja(q, q + n, 1); }
        if (fo[FO_CLIP]) { q = lista_i(fo[FO_CLIP], i, &n); f->clip = (uint8_t)fo_caja(q, q + n, 0); }
        F.n++; i++;
    }
    const struct wfondo *r = F.n ? fo_guarda(c, &F) : 0;
    struct fokn *q = (struct fokn *)wa_alloc(&c->d->ar, sizeof *q); if (q) { q->k = key; q->f = r; q->sig = *k; *k = q; }
    return r;
}
/* al acabar la cascada: el fondo de verdad. Una sola imagen con lo de siempre sigue por el camino de siempre (st->bg_image) */
static void fo_fija(struct actx *a, struct wstyle *st)
{
    st->fon = 0; const char *im = st->fo[FO_IMG]; int clip = st->fo[FO_CLIP] && wu_find(st->fo[FO_CLIP], "text") != 0;
    if ((!im && !(st->fo[FO_CLIP] && st->bg_color)) || g_wl181_off) return;
    if (im && !wu_find(im, "gradient(") && !wu_find(im, ",") && !wu_find(im, "image-set") && !clip && !(st->fo[FO_ATT] && wu_find(st->fo[FO_ATT], "fixed")) && !(st->fo[FO_CLIP] && !wu_streq(st->fo[FO_CLIP], "border-box"))) return;
    st->fon = fo_haz(a, st, st->fo); if (st->fon) st->has_grad = 1;
}
static const struct wsombras *so_guarda(struct wcss *c, const struct wsombras *S)
{
    uint32_t h = wu_hash((const char *)S, sizeof *S); struct wsn { struct wsn *sig; struct wsombras s; } **k = (struct wsn **)&c->sns[h & 127];
    for (struct wsn *q = *k; q; q = q->sig) if (!memcmp(&q->s, S, sizeof *S)) return &q->s;
    struct wsn *q = (struct wsn *)wa_alloc(&c->d->ar, sizeof *q); if (!q) return 0;
    q->s = *S; q->sig = *k; *k = q; return &q->s;
}
/* box-shadow: toda la lista */
static void so_lee(struct actx *a, struct wstyle *st, const char *v, uint32_t vl)
{
    struct wsombras S; memset(&S, 0, sizeof S); const char *p = v, *e = v + vl, *s, *t; st->som = 0;
    while (S.n < WF_SOM && (p = parte_coma(p, e, &s, &t)) != 0) {
        struct wsombra *o = &S.s[S.n]; int n = 0, v4[4] = { 0, 0, 0, 0 }, ok; const char *ts; uint32_t tl; const char *q = s; struct wlen l; memset(o, 0, sizeof *o); o->c = st->color;
        while ((q = next_tok(q, t, &ts, &tl))) { if (is_kw(ts, tl, "inset")) { o->dentro = 1; continue; } uint32_t c = tok_color(ts, tl, st->color, &ok); if (ok) { o->c = c; continue; } if (n < 4 && parse_len(ts, tl, &a->lc, &l, 1) && l.kind == LK_VAL) v4[n++] = l.px < -2000 ? -2000 : l.px > 2000 ? 2000 : l.px; }
        if (n < 2 || !(o->c >> 24)) continue;
        o->x = (int16_t)v4[0]; o->y = (int16_t)v4[1]; o->b = (int16_t)(v4[2] < 0 ? 0 : v4[2]); o->e = (int16_t)v4[3]; if (!o->x && !o->y && !o->b && !o->e) continue;
        S.n++;
    }
    if (S.n) st->som = so_guarda(a->c, &S);
}
/* border-radius: "a b c d / e f g h" (las cuatro esquinas; de la barra se toma la parte vertical) o una esquina */
static void ra_lee(struct actx *a, struct wstyle *st, int cual, const char *v, uint32_t vl)
{
    struct wlen l[2][4]; int n[2] = { 0, 0 }, k = 0; const char *p = v, *e = v + vl, *ts; uint32_t tl;
    while ((p = next_tok(p, e, &ts, &tl))) { if (tl == 1 && *ts == '/') { if (k) return; k = 1; continue; } struct wlen x; if (n[k] >= 4 || !parse_len(ts, tl, &a->lc, &x, 0) || x.kind != LK_VAL) return; if (x.px < 0) x.px = 0; l[k][n[k]++] = x; }
    if (!n[0]) return;
    if (cual >= 0) { st->rad[0][cual] = l[0][0]; st->rad[1][cual] = n[0] > 1 ? l[0][1] : l[0][0]; }
    else { if (!k) { memcpy(l[1], l[0], sizeof l[0]); n[1] = n[0]; } for (int q = 0; q < 2; q++) for (int i = 0; i < 4; i++) st->rad[q][i] = l[q][i < n[q] ? i : i == 3 && n[q] > 1 ? 1 : i == 1 ? 0 : i - 2 < n[q] ? i - 2 : 0]; }
    int m = 0; for (int i = 0; i < 4; i++) { int r = st->rad[0][i].pct >= 4900 ? 999 : st->rad[0][i].px; if (st->rad[0][i].pct && r < 1) r = 1; if (r > m) m = r; }
    st->radius = (int16_t)(m > 999 ? 999 : m);
}
