/* SOMA_963_TRANSFORMA: transform, translate, rotate, scale y transform-origin de verdad (incluido en web_css.c). Antes solo se movian las
 * cajas (translate); girar y escalar se dibujaba nada mas en cajas vacias de un color. Todo en punto fijo Q16 (el nucleo no usa coma
 * flotante). La lista de funciones se guarda tal cual (hace falta para animar entre dos listas) y se convierte en matriz con el tamano. */
#define Q1 65536
static int64_t qmul(int64_t a, int64_t b) { return (a * b + (1 << 15)) >> 16; }
static int64_t q_sen(int64_t g)                                        /* g en 1/1000 de grado -> Q16 */
{
    g %= 360000; if (g < 0) g += 360000;
    int s = 1; if (g >= 180000) { g -= 180000; s = -1; }
    if (g > 90000) g = 180000 - g;
    int cosn = g > 45000; if (cosn) g = 90000 - g;
    int64_t x = g * 18740330LL / 1000 , x2 = (x * x) >> 30, r;         /* pi/180 en Q30 = 18740330 */
    if (!cosn) r = x - (((x * x2) >> 30) / 6) + (((((x * x2) >> 30) * x2) >> 30) / 120) - ((((((((x * x2) >> 30) * x2) >> 30) * x2) >> 30)) / 5040);
    else r = (1LL << 30) - x2 / 2 + (((x2 * x2) >> 30) / 24) - ((((((x2 * x2) >> 30) * x2) >> 30)) / 720);
    r = (r + (1 << 13)) >> 14; return s * r;
}
static int64_t q_cos(int64_t g) { return q_sen(g + 90000); }
static int64_t q_tan(int64_t g) { int64_t c = q_cos(g); if (c > -8 && c < 8) c = c < 0 ? -8 : 8; return q_sen(g) * Q1 / c; }
static int64_t q_raiz(uint64_t v) { uint64_t r = 0, b = 1ull << 62; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (int64_t)r; }
static int64_t q_atan2(int64_t y, int64_t x)                           /* -> 1/1000 de grado (CORDIC) */
{
    static const int32_t A[] = { 45000, 26565, 14036, 7125, 3576, 1790, 895, 448, 224, 112, 56, 28, 14, 7, 3, 2, 1 };
    if (!x && !y) return 0;
    int64_t z = 0; if (x < 0) { x = -x; y = -y; z = 180000; }
    while (x > (1LL << 40) || y > (1LL << 40) || y < -(1LL << 40)) { x >>= 1; y >>= 1; }
    x <<= 16; y <<= 16;
    for (int i = 0; i < 17; i++) { int64_t nx; if (y > 0) { nx = x + (y >> i); y -= x >> i; z += A[i]; } else { nx = x - (y >> i); y += x >> i; z -= A[i]; } x = nx; }
    return z > 180000 ? z - 360000 : z;
}
/* un numero con 6 decimales y exponente -> Q16 (o millonesimas). Devuelve el puntero tras el, o 0 */
static const char *q_num(const char *p, const char *e, int64_t *mill)
{
    int neg = 0, any = 0; int64_t v = 0; if (p < e && (*p == '-' || *p == '+')) neg = *p++ == '-';
    while (p < e && wu_isdigit(*p)) { if (v < 1000000000LL) v = v * 10 + (*p - '0'); p++; any = 1; }
    int fd = 0; if (p < e && *p == '.') { p++; while (p < e && wu_isdigit(*p)) { if (fd < 6) { v = v * 10 + (*p - '0'); fd++; } p++; any = 1; } }
    if (!any) return 0;
    while (fd < 6) { v *= 10; fd++; }
    if (p + 1 < e && (*p == 'e' || *p == 'E') && (wu_isdigit(p[1]) || ((p[1] == '-' || p[1] == '+') && p + 2 < e && wu_isdigit(p[2])))) { p++; int es = 1, n = 0; if (*p == '-' || *p == '+') es = *p++ == '-' ? -1 : 1; while (p < e && wu_isdigit(*p)) n = n * 10 + (*p++ - '0'); if (n > 12) n = 12; while (n--) v = es > 0 ? (v < 1000000000000000LL ? v * 10 : v) : v / 10; }
    *mill = neg ? -v : v; return p;
}
static int64_t q_de_mill(int64_t m) { return m >= 0 ? (m * Q1 + 500000) / 1000000 : -((-m * Q1 + 500000) / 1000000); }
static int tf_numero(struct actx *a, const char *s, const char *e, int64_t *q)   /* "1.5", "150%", "calc(...)" -> Q16 */
{
    if (e - s > 5 && wu_strnieq(s, "calc(", 5)) { struct lin r; memset(&r, 0, sizeof r); const char *p = s + 5; if (!calc_val(&p, e, &a->lc, &r, 0)) return 0; *q = r.scalar ? r.sc * Q1 / 1000 : r.pct / 1000 * Q1 / 100000; return 1; }
    int64_t m; const char *p = q_num(s, e, &m); if (!p) return 0; if (p < e && *p == '%') m /= 100; *q = q_de_mill(m); return 1;
}
static int tf_angulo(struct actx *a, const char *s, const char *e, int32_t *g)   /* -> 1/1000 de grado */
{
    (void)a; if (e - s > 5 && wu_strnieq(s, "calc(", 5)) {                      /* calc(45deg * -1), calc(1turn / 3): numero con unidad y un factor */
        const char *p = s + 5, *t = p; int32_t b = 0; while (t < e && *t != '*' && *t != '/' && *t != ')') t++;
        const char *u = t; while (u > p && wu_isspace(u[-1])) u--; while (p < u && wu_isspace(*p)) p++;
        if (!tf_angulo(a, p, u, &b)) return 0;
        if (t < e && *t != ')') { char op = *t++; while (t < e && wu_isspace(*t)) t++; int64_t f; const char *x = q_num(t, e, &f); if (!x || !f) return 0; b = (int32_t)(op == '*' ? (int64_t)b * f / 1000000 : (int64_t)b * 1000000 / f); }
        *g = b; return 1;
    }
    int64_t m; const char *p = q_num(s, e, &m); if (!p) return 0; uint32_t n = (uint32_t)(e - p);
    int64_t v = m / 1000; if (n == 4 && wu_strnieq(p, "turn", 4)) v = m * 360 / 1000; else if (n == 4 && wu_strnieq(p, "grad", 4)) v = m * 9 / 10000; else if (n == 3 && wu_strnieq(p, "rad", 3)) v = m * 572958 / 10000000;
    else if (n && !(n == 3 && wu_strnieq(p, "deg", 3))) return 0; else if (!n && m) return 0;
    *g = (int32_t)(v > 2000000000 ? 2000000000 : v < -2000000000 ? -2000000000 : v); return 1;
}
/* listas ya leidas: el mismo texto da el mismo puntero (y no se gasta memoria en cada calculo de estilos) */
static struct wtf *tf_guarda(struct wcss *c, const struct wtf *t)
{
    if (!t->n) return 0;
    uint32_t h = wu_hash((const char *)t->op, (uint32_t)(sizeof t->op[0] * t->n)); struct wtf **k = &c->tfs[h & 255];
    for (struct wtf *q = *k; q; q = q->sig) if (q->n == t->n && !memcmp(q->op, t->op, sizeof t->op[0] * t->n)) return q;
    uint32_t sz = (uint32_t)(sizeof(struct wtf) - sizeof t->op + sizeof t->op[0] * t->n); struct wtf *q = (struct wtf *)wa_alloc(&c->d->ar, sz); if (!q) return 0;
    memset(q, 0, sz); q->n = t->n; memcpy(q->op, t->op, sizeof t->op[0] * t->n); q->sig = *k; *k = q; return q;
}
static const char *css_guarda(struct wcss *c, const char *s, uint32_t n)      /* lo mismo para textos cortos (nombres, listas) */
{
    uint32_t h = wu_hash(s, n); struct wtx { struct wtx *sig; uint32_t n; char t[]; } **k = (struct wtx **)&c->txs[h & 255];
    for (struct wtx *q = *k; q; q = q->sig) if (q->n == n && !memcmp(q->t, s, n)) return q->t;
    struct wtx *q = (struct wtx *)wa_alloc(&c->d->ar, (uint32_t)sizeof *q + n + 1); if (!q) return 0;
    q->n = n; memcpy(q->t, s, n); q->t[n] = 0; q->sig = *k; *k = q; return q->t;
}
static void tf_px(struct wlen *l, int px) { memset(l, 0, sizeof *l); l->kind = LK_VAL; l->px = px; }
/* que: 0 transform, 1 translate, 2 rotate, 3 scale. 0 = no se entiende (la declaracion se ignora) */
static int tf_lee(struct actx *a, const char *v, uint32_t vl, int que, struct wtf *o)
{
    memset(o, 0, sizeof *o); const char *p = v, *e = v + vl, *ts; uint32_t tl; if (is_kw(v, vl, "none")) return 1;
    if (que) {
        struct wtfop *t = &o->op[0]; int n = 0; const char *tk[4]; uint32_t tn[4]; while (n < 4 && (p = next_tok(p, e, &ts, &tl))) { tk[n] = ts; tn[n++] = tl; }
        if (!n) return 0;
        if (que == 1) { t->op = TF_MUEVE; tf_px(&t->y, 0); if (!parse_len(tk[0], tn[0], &a->lc, &t->x, 1) || t->x.kind != LK_VAL) return 0; if (n > 1 && (!parse_len(tk[1], tn[1], &a->lc, &t->y, 1) || t->y.kind != LK_VAL)) return 0; }
        else if (que == 3) { int64_t s[2]; t->op = TF_ESCALA; if (!tf_numero(a, tk[0], tk[0] + tn[0], &s[0])) return 0; s[1] = s[0]; if (n > 1 && !tf_numero(a, tk[1], tk[1] + tn[1], &s[1])) return 0; t->v[0] = (int32_t)s[0]; t->v[1] = (int32_t)s[1]; }
        else { t->op = TF_GIRA; int g = n - 1; if (!tf_angulo(a, tk[g], tk[g] + tn[g], &t->v[0]) && !(g && tf_angulo(a, tk[0], tk[0] + tn[0], &t->v[0]))) return 0; if (n == 2) { char c = (char)wu_lower(tk[0][0]); if (c == 'x') t->op = TF_GIRAX; else if (c == 'y') t->op = TF_GIRAY; } }
        o->n = 1; return 1;
    }
    while (p < e && o->n < TF_MAX) {
        while (p < e && wu_isspace(*p)) p++;
        if (p >= e) break;
        const char *fs = p; while (p < e && *p != '(') p++;
        if (p >= e) return 0;
        uint32_t fl = (uint32_t)(p - fs); const char *as = ++p; int d = 1; while (p < e && d) { if (*p == '(') d++; else if (*p == ')') d--; p++; }
        const char *ae = d ? p : p - 1; const char *ar[16]; const char *arf[16]; int na = 0;
        for (const char *q = as; q <= ae && na < 16;) { const char *r = q; int dd = 0; while (r < ae && !(*r == ',' && !dd)) { if (*r == '(') dd++; else if (*r == ')') dd--; r++; } const char *q0 = q, *r0 = r; while (q0 < r0 && wu_isspace(*q0)) q0++; while (r0 > q0 && wu_isspace(r0[-1])) r0--; ar[na] = q0; arf[na++] = r0; q = r + 1; }
        struct wtfop *t = &o->op[o->n]; memset(t, 0, sizeof *t); int64_t s0 = Q1, s1 = Q1;
#define FN(s) (fl == sizeof s - 1 && wu_strnieq(fs, s, fl))
#define LEN(i, d) parse_len(ar[i], (uint32_t)(arf[i] - ar[i]), &a->lc, d, 1)
#define NUM(i, d) tf_numero(a, ar[i], arf[i], d)
#define ANG(i, d) tf_angulo(a, ar[i], arf[i], d)
        if (FN("translate") || FN("translate3d") || FN("translateX") || FN("translateY")) {
            t->op = TF_MUEVE; tf_px(&t->x, 0); tf_px(&t->y, 0); if (FN("translateY")) { if (!LEN(0, &t->y)) return 0; } else { if (!LEN(0, &t->x)) return 0; if (na > 1 && !LEN(1, &t->y)) return 0; }
            if (t->x.kind != LK_VAL || t->y.kind != LK_VAL) return 0;
        } else if (FN("translateZ") || FN("perspective")) continue;
        else if (FN("scale") || FN("scale3d") || FN("scaleX") || FN("scaleY") || FN("scaleZ")) {
            if (FN("scaleZ")) continue;
            t->op = TF_ESCALA; if (!NUM(0, &s0)) return 0; s1 = s0; if (FN("scaleX")) s1 = Q1; else if (FN("scaleY")) s0 = Q1; else if (na > 1 && !NUM(1, &s1)) return 0;
            t->v[0] = (int32_t)s0; t->v[1] = (int32_t)s1;
        } else if (FN("rotate") || FN("rotateZ")) { t->op = TF_GIRA; if (!ANG(0, &t->v[0])) return 0; }
        else if (FN("rotateX")) { t->op = TF_GIRAX; if (!ANG(0, &t->v[0])) return 0; } else if (FN("rotateY")) { t->op = TF_GIRAY; if (!ANG(0, &t->v[0])) return 0; }
        else if (FN("rotate3d")) { int64_t x = 0, y = 0, z = 0; if (na < 4 || !NUM(0, &x) || !NUM(1, &y) || !NUM(2, &z) || !ANG(3, &t->v[0])) return 0; int64_t ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, az = z < 0 ? -z : z; t->op = az >= ax && az >= ay ? TF_GIRA : ax >= ay ? TF_GIRAX : TF_GIRAY; if ((t->op == TF_GIRA ? z : t->op == TF_GIRAX ? x : y) < 0) t->v[0] = -t->v[0]; }
        else if (FN("skew") || FN("skewX") || FN("skewY")) { t->op = TF_SESGA; if (!ANG(0, &t->v[FN("skewY") ? 1 : 0])) return 0; if (FN("skew") && na > 1 && !ANG(1, &t->v[1])) return 0; }
        else if (FN("matrix")) { t->op = TF_MATRIZ; if (na != 6) return 0; for (int i = 0; i < 6; i++) { if (!NUM(i, &s0)) return 0; t->v[i] = (int32_t)(s0 > 2000000000 ? 2000000000 : s0 < -2000000000 ? -2000000000 : s0); } }
        else if (FN("matrix3d")) { static const uint8_t I[6] = { 0, 1, 4, 5, 12, 13 }; t->op = TF_MATRIZ; if (na != 16) return 0; for (int i = 0; i < 6; i++) { if (!NUM(I[i], &s0)) return 0; t->v[i] = (int32_t)s0; } }
        else return 0;
#undef FN
#undef LEN
#undef NUM
#undef ANG
        o->n++;
    }
    return o->n > 0 || p >= e;
}
/* matriz 3D de 3x4 (filas): lo justo para girar en X y en Y y quedarse con lo que se ve de frente */
struct m34 { int64_t m[3][4]; };
static void m34_por(struct m34 *a, const struct m34 *b)
{
    struct m34 r; for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) { int64_t s = j == 3 ? a->m[i][3] : 0; for (int k = 0; k < 3; k++) s += qmul(a->m[i][k], b->m[k][j]); r.m[i][j] = s; } *a = r;
}
static void m34_id(struct m34 *a) { memset(a, 0, sizeof *a); a->m[0][0] = a->m[1][1] = a->m[2][2] = Q1; }
static int64_t len_q(const struct wlen *l, int base) { if (l->kind != LK_VAL) return 0; if (l->ex) return (int64_t)wc_expr_eval(l->ex, base) * Q1; return (int64_t)l->px * Q1 + (int64_t)l->pct * base * Q1 / 10000; }
static void tf_aplica(struct m34 *M, const struct wtf *t, int w, int h)
{
    for (int i = 0; t && i < t->n; i++) {
        const struct wtfop *o = &t->op[i]; struct m34 b; m34_id(&b); int64_t s = q_sen(o->v[0]), c = q_cos(o->v[0]);
        switch (o->op) {
        case TF_MUEVE: b.m[0][3] = len_q(&o->x, w); b.m[1][3] = len_q(&o->y, h); break;
        case TF_ESCALA: b.m[0][0] = o->v[0]; b.m[1][1] = o->v[1]; break;
        case TF_GIRA: b.m[0][0] = c; b.m[0][1] = -s; b.m[1][0] = s; b.m[1][1] = c; break;
        case TF_GIRAX: b.m[1][1] = c; b.m[1][2] = -s; b.m[2][1] = s; b.m[2][2] = c; break;
        case TF_GIRAY: b.m[0][0] = c; b.m[0][2] = s; b.m[2][0] = -s; b.m[2][2] = c; break;
        case TF_SESGA: b.m[0][1] = q_tan(o->v[0]); b.m[1][0] = q_tan(o->v[1]); break;
        case TF_MATRIZ: b.m[0][0] = o->v[0]; b.m[1][0] = o->v[1]; b.m[0][1] = o->v[2]; b.m[1][1] = o->v[3]; b.m[0][3] = o->v[4]; b.m[1][3] = o->v[5]; break;
        }
        m34_por(M, &b);
    }
}
/* con origen: 1 = la matriz va de coordenadas del borde de la caja a ellas mismas (para pintar); 0 = la de getComputedStyle */
int wc_tf_matriz(const struct wstyle *s, int w, int h, int origen, struct wmat *o)
{
    struct m34 M; m34_id(&M); tf_aplica(&M, s->tfi[0], w, h); tf_aplica(&M, s->tfi[1], w, h); tf_aplica(&M, s->tfi[2], w, h); tf_aplica(&M, s->tf, w, h);
    o->a = M.m[0][0]; o->c = M.m[0][1]; o->e = M.m[0][3]; o->b = M.m[1][0]; o->d = M.m[1][1]; o->f = M.m[1][3]; o->dorso = M.m[2][2] < 0;
    if (origen) { int64_t ox = s->to_x.kind == LK_VAL ? len_q(&s->to_x, w) : (int64_t)w * Q1 / 2, oy = s->to_y.kind == LK_VAL ? len_q(&s->to_y, h) : (int64_t)h * Q1 / 2;
        o->e += ox - qmul(o->a, ox) - qmul(o->c, oy); o->f += oy - qmul(o->b, ox) - qmul(o->d, oy); }
    return !(o->a == Q1 && o->d == Q1 && !o->b && !o->c && !o->e && !o->f);
}
int wc_mat_inv(const struct wmat *m, struct wmat *o)                   /* 0 = aplastada (no se ve) */
{
    int64_t det = qmul(m->a, m->d) - qmul(m->b, m->c); if (det > -4 && det < 4) return 0;
    o->a = m->d * Q1 / det; o->b = -m->b * Q1 / det; o->c = -m->c * Q1 / det; o->d = m->a * Q1 / det; o->dorso = 0;
    o->e = -(qmul(o->a, m->e) + qmul(o->c, m->f)); o->f = -(qmul(o->b, m->e) + qmul(o->d, m->f)); return 1;
}
/* tras la cascada: si todo son desplazamientos, van por el camino barato (tr_x, tr_y: se suman a la posicion); si no, tf_cx */
static void tf_fija(struct wstyle *st)
{
    const struct wtf *L[4] = { st->tfi[0], st->tfi[1], st->tfi[2], st->tf }; struct wlen x, y; tf_px(&x, 0); tf_px(&y, 0); int hay = 0, cx = 0;
    for (int k = 0; k < 4; k++) for (int i = 0; L[k] && i < L[k]->n; i++) { const struct wtfop *o = &L[k]->op[i]; hay = 1;
        if (o->op == TF_MUEVE && !o->x.ex && !o->y.ex) { x.px += o->x.px; x.pct += o->x.pct; y.px += o->y.px; y.pct += o->y.pct; }
        else if (o->op == TF_ESCALA && o->v[0] == Q1 && o->v[1] == Q1) { } else if ((o->op == TF_GIRA || o->op == TF_GIRAX || o->op == TF_GIRAY) && o->v[0] % 360000 == 0) { } else if (o->op == TF_SESGA && !o->v[0] && !o->v[1]) { }
        else if (o->op == TF_MATRIZ && o->v[0] == Q1 && o->v[3] == Q1 && !o->v[1] && !o->v[2]) { x.px += (o->v[4] + Q1 / 2) >> 16; y.px += (o->v[5] + Q1 / 2) >> 16; }      /* SOMA_1125: matrix(1, 0, 0, 1, x, y) */
        else cx = 1; }
    st->tf_cx = (uint8_t)cx; st->tf_hay = (uint8_t)hay;
    if (hay && !cx) { st->tr_x = x; st->tr_y = y; } else st->tr_x.kind = st->tr_y.kind = LK_AUTO;
}
static void tf_origen(struct actx *a, struct wstyle *st, const char *v, uint32_t vl)
{
    const char *p = v, *e = v + vl, *ts; uint32_t tl; int n = 0; struct wlen x, y; memset(&x, 0, sizeof x); x.kind = LK_VAL; x.pct = 5000; y = x; int vx = 0, vy = 0;
    while (n < 2 && (p = next_tok(p, e, &ts, &tl))) {
        struct wlen l; memset(&l, 0, sizeof l); l.kind = LK_VAL; int eje = -1;
        if (is_kw(ts, tl, "left")) { eje = 0; } else if (is_kw(ts, tl, "right")) { eje = 0; l.pct = 10000; } else if (is_kw(ts, tl, "top")) { eje = 1; } else if (is_kw(ts, tl, "bottom")) { eje = 1; l.pct = 10000; } else if (is_kw(ts, tl, "center")) l.pct = 5000;
        else if (!parse_len(ts, tl, &a->lc, &l, 1) || l.kind != LK_VAL) return;
        if (eje < 0) eje = n == 0 ? (vx ? 1 : 0) : (vx ? 1 : 0);
        if (eje == 0) { x = l; vx = 1; } else { y = l; vy = 1; }
        n++;
    }
    (void)vy; if (n) { st->to_x = x; st->to_y = y; }
}
