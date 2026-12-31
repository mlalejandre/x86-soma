/* SOMA_965_PINTURA: el fondo, los bordes, las esquinas, las sombras y el contorno de una caja (incluido en web_layout.c). Todo se calcula por
 * filas de pixeles con el alfa ya multiplicado y se vuelca con fb_mezcla_pre. La cobertura de las curvas sale de 8 medidas por fila. */
#define PF_MAX 8192
static uint32_t s_pf[PF_MAX]; static uint8_t s_cob[PF_MAX], s_cob2[PF_MAX];
struct wesq { int w, h, hay; int32_t rx[4], ry[4]; };                 /* Q8; arriba izq., arriba der., abajo der., abajo izq. */
static uint32_t raiz32(uint32_t v) { uint32_t r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
static void esq_pon(struct wesq *e, const struct wstyle *s, int w, int h)
{
    e->w = w; e->h = h; e->hay = 0; if (!s->radius) { memset(e->rx, 0, sizeof e->rx); memset(e->ry, 0, sizeof e->ry); return; }
    for (int i = 0; i < 4; i++) { e->rx[i] = (int32_t)((int64_t)wmin(s->rad[0][i].px, 32000) * 256 + (int64_t)s->rad[0][i].pct * w * 256 / 10000); e->ry[i] = (int32_t)((int64_t)wmin(s->rad[1][i].px, 32000) * 256 + (int64_t)s->rad[1][i].pct * h * 256 / 10000); if (e->rx[i] <= 0 || e->ry[i] <= 0) e->rx[i] = e->ry[i] = 0; else e->hay = 1; }
    int64_t f = 65536; const int64_t W = (int64_t)w * 256, H = (int64_t)h * 256;                          /* si no caben, todas menguan a la vez */
    int64_t S[4] = { (int64_t)e->rx[0] + e->rx[1], (int64_t)e->ry[1] + e->ry[2], (int64_t)e->rx[3] + e->rx[2], (int64_t)e->ry[0] + e->ry[3] };
    for (int i = 0; i < 4; i++) { int64_t L = i & 1 ? H : W; if (S[i] > L && L * 65536 / S[i] < f) f = L * 65536 / S[i]; }
    if (f < 65536) for (int i = 0; i < 4; i++) { e->rx[i] = (int32_t)(e->rx[i] * f / 65536); e->ry[i] = (int32_t)(e->ry[i] * f / 65536); }
}
static void esq_mete(struct wesq *e, int t, int r, int b, int l)       /* la curva de dentro (o la de fuera, con negativos) */
{
    const int dx[4] = { l, r, r, l }, dy[4] = { t, t, b, b }; e->w -= l + r; e->h -= t + b;
    for (int i = 0; i < 4; i++) { if (!e->rx[i]) continue; e->rx[i] -= dx[i] * 256; e->ry[i] -= dy[i] * 256; if (e->rx[i] <= 0 || e->ry[i] <= 0) e->rx[i] = e->ry[i] = 0; }
}
/* cobertura (0..255) de las columnas x0..x1 en la fila y (relativas a la caja) */
static void esq_fila(const struct wesq *e, int y, int x0, int x1, uint8_t *c)
{
    if (y < 0 || y >= e->h || e->w <= 0) { memset(c, 0, (size_t)(x1 - x0)); return; }
    int a = x0 < 0 ? (x1 < 0 ? x1 : 0) : x0, b = x1 > e->w ? (x0 > e->w ? x0 : e->w) : x1; if (b < a) b = a;
    if (a > x0) memset(c, 0, (size_t)(a - x0));
    memset(c + (a - x0), 255, (size_t)(b - a)); if (x1 > b) memset(c + (b - x0), 0, (size_t)(x1 - b));
    if (!e->hay) return;
    for (int q = 0; q < 4; q++) {
        int64_t rx = e->rx[q], ry = e->ry[q]; if (!rx) continue;
        int arriba = q < 2, der = q == 1 || q == 2, yy = arriba ? y : e->h - 1 - y; if ((int64_t)yy * 256 >= ry) continue;
        uint32_t in[8]; uint32_t mx = 0;
        for (int k = 0; k < 8; k++) { int64_t dy = ry - (yy * 256 + k * 32 + 16); if (dy <= 0) { in[k] = 0; continue; } uint64_t v = (uint64_t)(65536ll * 65536 - (dy * 65536 / ry) * (dy * 65536 / ry)); uint32_t rz = raiz32((uint32_t)(v >> 2)) * 2; in[k] = (uint32_t)(rx - rx * rz / 65536); if (in[k] > mx) mx = in[k]; }
        int n = (int)((mx + 255) >> 8);
        for (int i = 0; i < n; i++) { int X = der ? e->w - 1 - i : i; if (X < x0 || X >= x1 || X < 0 || X >= e->w) continue; uint32_t s = 0; for (int k = 0; k < 8; k++) { int32_t d = (i + 1) * 256 - (int32_t)in[k]; s += d <= 0 ? 0 : d >= 256 ? 256 : (uint32_t)d; } uint32_t v = s * 255 / 2048; if (v < c[X - x0]) c[X - x0] = (uint8_t)v; }
    }
}
static uint32_t premul(uint32_t c) { uint32_t a = c >> 24; if (a == 255) return c; uint32_t rb = (c & 0xFF00FF) * a + 0x800080; rb = ((rb + ((rb >> 8) & 0xFF00FF)) >> 8) & 0xFF00FF; uint32_t g = ((c >> 8) & 255) * a + 128; g = (g + (g >> 8)) >> 8; return a << 24 | rb | g << 8; }
static uint32_t pre_por(uint32_t p, uint32_t k)                        /* k 0..255 */
{
    if (k >= 255) return p;
    k += k >> 7; return ((((p & 0xFF00FF) * k) >> 8) & 0xFF00FF) | ((((p >> 8) & 0xFF00FF) * k) & 0xFF00FF00u);
}
static uint32_t pre_mez(uint32_t a, uint32_t b, uint32_t k)            /* k 0..256 */
{
    return ((((a & 0xFF00FF) * (256 - k) + (b & 0xFF00FF) * k) >> 8) & 0xFF00FF) | ((((a >> 8) & 0xFF00FF) * (256 - k) + ((b >> 8) & 0xFF00FF) * k) & 0xFF00FF00u);
}
static uint32_t pre_sobre(uint32_t d, uint32_t s) { uint32_t a = s >> 24; if (a == 255 || !d) return s; if (!s) return d; uint32_t k = 255 - a; return s + pre_por(d, k); }

/* ---------------------------------------------------------------- degradados */
#define LT_N 1024
struct wgrad { const struct wfcapa *f; int w, h; int64_t t0, dx, dy; int32_t cx, cy, rx, ry; int64_t ini, lar; };   /* t en Q16 sobre la linea; ini..ini+lar: lo que cubre la tabla */
static uint32_t s_lt[LT_N + 1], s_lt_0; static uint32_t s_lt_f; static int64_t s_lt_L;
static int64_t len_q(const struct wlen *l, int64_t L) { return (int64_t)l->pct * 65536 / 10000 + (L > 0 ? (int64_t)l->px * 65536 * 256 / L : 0); }   /* L en Q8 */
static int grad_prep(struct wgrad *g, const struct wfcapa *f, int w, int h)
{
    g->f = f; g->w = w; g->h = h; int64_t L; if (w <= 0 || h <= 0) return 0;
    if (f->tipo == WF_LINEAL) {
        int64_t sx, sy;                                                       /* direccion Q16 */
        if (f->lado) { sx = f->lado & 1 ? -1 : f->lado & 2 ? 1 : 0; sy = f->lado & 4 ? -1 : f->lado & 8 ? 1 : 0; if (sx && sy) { int64_t n = (int64_t)raiz32((uint32_t)(((int64_t)w * w + (int64_t)h * h) > 0xFFFFFFFFll ? 0xFFFFFFFFll : (int64_t)w * w + (int64_t)h * h)); if (!n) n = 1; sx = sx * h * 65536 / n; sy = sy * w * 65536 / n; } else { sx *= 65536; sy *= 65536; } }
        else { sx = wc_seno(f->ang); sy = -wc_seno(f->ang + 90000); }
        L = ((sx < 0 ? -sx : sx) * w + (sy < 0 ? -sy : sy) * h) >> 8; if (L <= 0) return 0;      /* Q8 */
        g->dx = (sx << 16) / L; g->dy = (sy << 16) / L;                                             /* Q24 */
        g->t0 = (1ll << 23) - (g->dx * w + g->dy * h) / 2 + (g->dx + g->dy) / 2;
    } else {
        g->cx = f->cx.px * 256 + (int32_t)((int64_t)f->cx.pct * w * 256 / 10000); g->cy = f->cy.px * 256 + (int32_t)((int64_t)f->cy.pct * h * 256 / 10000); L = 0;
        if (f->tipo == WF_RADIAL) {
            int32_t W = w * 256, H = h * 256, l = g->cx < 0 ? -g->cx : g->cx, r = W - g->cx < 0 ? g->cx - W : W - g->cx, t = g->cy < 0 ? -g->cy : g->cy, b = H - g->cy < 0 ? g->cy - H : H - g->cy; int64_t rx, ry; int lejos = f->ext & 1;
            if (f->ext == 4) { rx = f->rx.px * 256 + (int64_t)f->rx.pct * w * 256 / 10000; ry = f->circ ? rx : f->ry.px * 256 + (int64_t)f->ry.pct * h * 256 / 10000; }
            else { rx = lejos ? wmax(l, r) : wmin(l, r); ry = lejos ? wmax(t, b) : wmin(t, b);
                if (f->ext & 2) { if (f->circ) { int64_t q = (rx >> 4) * (rx >> 4) + (ry >> 4) * (ry >> 4); rx = ry = (int64_t)raiz32(q > 0xFFFFFFFFll ? 0xFFFFFFFFu : (uint32_t)q) * 16; } else { rx = rx * 92682 / 65536; ry = ry * 92682 / 65536; } }
                else if (f->circ) rx = ry = lejos ? (rx > ry ? rx : ry) : (rx < ry ? rx : ry); }
            if (rx < 1) rx = 1;
            if (ry < 1) ry = 1;
            g->rx = (int32_t)rx; g->ry = (int32_t)ry; L = rx;
        }
    }
    /* la tabla: de la primera parada a la ultima */
    int n = f->n; int64_t p[WF_COL]; for (int i = 0; i < n; i++) p[i] = f->col[i].hay ? (f->tipo == WF_CONICO ? (int64_t)f->col[i].p.px * 65536 / 360000 + (int64_t)f->col[i].p.pct * 65536 / 10000 : len_q(&f->col[i].p, L)) : INT64_MIN;
    if (p[0] == INT64_MIN) p[0] = 0;
    if (p[n - 1] == INT64_MIN) p[n - 1] = 65536;
    int64_t m = p[0]; for (int i = 1; i < n; i++) if (p[i] != INT64_MIN) { if (p[i] < m) p[i] = m; m = p[i]; }
    for (int i = 1; i < n; i++) if (p[i] == INT64_MIN) { int j = i; while (p[j] == INT64_MIN) j++; for (int k = i; k < j; k++) p[k] = p[i - 1] + (p[j] - p[i - 1]) * (k - i + 1) / (j - i + 1); }
    g->ini = p[0]; g->lar = p[n - 1] - p[0]; if (g->lar < 1) g->lar = 1;
    uint32_t hs = wu_hash((const char *)f->col, sizeof f->col) ^ (uint32_t)f->n * 2654435761u; if (s_lt_f == hs && s_lt_L == L && L > 0) return 1;   /* la misma tabla que la vez anterior */
    int i = 0; static uint32_t pc[WF_COL]; for (int k = 0; k < n; k++) pc[k] = premul(f->col[k].c);
    for (int k = 0; k <= LT_N; k++) {
        int64_t t = g->ini + g->lar * k / LT_N; if (k == LT_N) t = p[n - 1];
        while (i < n - 2 && t >= p[i + 1] && !(f->col[i + 1].sug)) i++;
        while (i < n - 2 && f->col[i + 1].sug && t >= p[i + 2]) i += 2;
        if (i > n - 2) i = n - 2;
        if (f->col[i].sug) { s_lt[k] = pc[i + 1]; continue; }
        int j = i + 1; int64_t q; if (f->col[j].sug && j + 1 < n) { int64_t me = p[j], a = p[i], b = p[j + 1]; j++; q = t < me ? (me > a ? (t - a) * 128 / (me - a) : 0) : (b > me ? 128 + (t - me) * 128 / (b - me) : 256); } else q = p[j] > p[i] ? (t - p[i]) * 256 / (p[j] - p[i]) : t >= p[j] ? 256 : 0;
        if (q < 0) q = 0;
        if (q > 256) q = 256;
        s_lt[k] = pre_mez(pc[i], pc[j], (uint32_t)q);
    }
    s_lt_0 = pc[f->col[0].sug ? 1 : 0]; s_lt_f = hs; s_lt_L = L; return 1;
}
/* SOMA_1342: dividia una vez por punto (el fondo de una ventana, un millon de divisiones de 64 bits); ahora se multiplica por el inverso, que se saca una vez por renglon. s_lt_m: LT_N / largo, Q40 */
static int64_t s_lt_m, s_lt_i;
static inline void grad_inv(const struct wgrad *g) { const int64_t l = g->lar << 8; s_lt_i = g->ini << 8; s_lt_m = l > 0 ? (((int64_t)LT_N << 40) + l - 1) / l : 0; }
static inline uint32_t grad_col(const struct wgrad *g, int64_t t24)
{
    const int64_t d = t24 - s_lt_i; int64_t v = (int64_t)(((__int128)d * s_lt_m) >> 40);
    if (g->f->repite) { v %= LT_N; if (v < 0) v += LT_N; } else if (d < 0) return s_lt_0; else if (v > LT_N) v = LT_N;
    return s_lt[v];
}
static int32_t giro24(int32_t x, int32_t y)                            /* angulo desde arriba, a derechas: vuelta entera = 1 << 24 */
{
    static int32_t T[257]; if (!T[1]) for (int i = 1; i <= 256; i++) T[i] = (int32_t)(wc_atan2(i, 256) * (1ll << 24) / 360000);
    int32_t ax = x < 0 ? -x : x, ay = y < 0 ? -y : y; if (!ax && !ay) return 0;
    int32_t mn = ax < ay ? ax : ay, mx = ax < ay ? ay : ax; int64_t r = ((int64_t)mn << 16) / mx; int i = (int)(r >> 8), f = (int)(r & 255); int32_t a = i >= 256 ? T[256] : T[i] + (int32_t)(((int64_t)(T[i + 1] - T[i]) * f) >> 8);
    if (ax > ay) a = (1 << 22) - a;                                       /* desde el eje vertical */
    if (y > 0) a = (1 << 23) - a;
    return x < 0 ? (a ? (1 << 24) - a : 0) : a;
}
static int64_t radio(int64_t q, int64_t s)                              /* raiz de q; s: la del vecino, o 0 */
{
    if (!s) { s = q > 0xFFFFFFFFll ? (int64_t)raiz32((uint32_t)(q >> 16 > 0xFFFFFFFFll ? 0xFFFFFFFFll : q >> 16)) << 8 : raiz32((uint32_t)q); if (s < 1) s = 1; }
    s = (s + q / s) >> 1; if (s < 1) s = 1;
    s = (s + q / s) >> 1; return s < 1 ? 1 : s;
}
static void grad_fila(const struct wgrad *g, int y, int x0, int n, uint32_t *o)
{
    grad_inv(g);
    if (g->f->tipo == WF_LINEAL) { int64_t t = g->t0 + g->dy * y + g->dx * x0; if (!g->dx) { uint32_t c = grad_col(g, t); for (int i = 0; i < n; i++) o[i] = c; return; } for (int i = 0; i < n; i++, t += g->dx) o[i] = grad_col(g, t); return; }
    int32_t py = y * 256 + 128 - g->cy;
    if (g->f->tipo == WF_CONICO) { int64_t d = (int64_t)g->f->ang * (1ll << 24) / 360000; for (int i = 0; i < n; i++) { int64_t t = (giro24((x0 + i) * 256 + 128 - g->cx, py) - d) & 0xFFFFFF; o[i] = grad_col(g, t); } return; }
    /* SOMA_1342: la distancia al centro, una raiz (dos divisiones) cada cuatro puntos y lo de en medio en linea recta; a menos de 32 puntos del centro, donde se curva, en todos */
    const int64_t v = (int64_t)py * 32768 / g->ry, v2 = v * v, lim = 32ll * 256 * 32768 / wmin(g->rx, g->ry), du = (256ll * 32768 << 20) / g->rx; int64_t U = (((int64_t)(x0 * 256 + 128 - g->cx) * 32768) << 20) / g->rx, s = 0;      /* Q15; U y du, Q35 */
    for (int i = 0; i < n;) {
        if (!s || s < lim || n - i < 5) { const int64_t u = U >> 20; s = radio(u * u + v2, s); o[i++] = grad_col(g, s << 9); U += du; continue; }
        const int64_t u = (U + 3 * du) >> 20, t = radio(u * u + v2, s);      /* s: el del punto de antes */
        if (t < lim) { const int64_t w = U >> 20; s = radio(w * w + v2, s); o[i++] = grad_col(g, s << 9); U += du; continue; }
        const int64_t d = t - s; o[i] = grad_col(g, (s + d / 4) << 9); o[i + 1] = grad_col(g, (s + d / 2) << 9); o[i + 2] = grad_col(g, (s + d * 3 / 4) << 9); o[i + 3] = grad_col(g, t << 9); s = t; i += 4; U += 4 * du;
    }
}

/* las esquinas de lo que se recorta (overflow con border-radius): se guarda lo que hay y al final se devuelve fuera de la curva */
struct wrec { struct wesq e; int x, y; uint32_t *px; int n[4]; };
static int rec_mete2(struct wrec *R, const struct wbox *b, int x, int y, int borde)   /* borde: la curva de fuera */
{
    esq_pon(&R->e, b->st, b->w, b->h); R->x = x; R->y = y; if (!borde) { esq_mete(&R->e, b->bt, b->br, b->bb, b->bl); R->x = x + b->bl; R->y = y + b->bt; } R->px = 0; if (!R->e.hay || R->e.w <= 0 || R->e.h <= 0) return 0;
    if (fb_firma) { fb_firma_op(R->x, R->y, R->e.w, R->e.h, fb_firma_de(11, &R->e, sizeof R->e)); return 0; }      /* SOMA_1132 */
    size_t t = 0; for (int i = 0; i < 4; i++) { R->n[i] = (int)t; t += (size_t)((R->e.rx[i] + 255) >> 8) * (size_t)((R->e.ry[i] + 255) >> 8); }
    if (!t || t > 3000000 || !(R->px = (uint32_t *)kmalloc(t * 4u))) return 0;
    for (int i = 0; i < 4; i++) { int w = (R->e.rx[i] + 255) >> 8, h = (R->e.ry[i] + 255) >> 8; if (!w || !h) continue; int X = i == 1 || i == 2 ? R->x + R->e.w - w : R->x, Y = i >= 2 ? R->y + R->e.h - h : R->y; memset(R->px + R->n[i], 0, (size_t)w * (size_t)h * 4u); for (int j = 0; j < h; j++) { int a = X < 0 ? -X : 0, d = X + w > (int)fb_get_width() ? X + w - (int)fb_get_width() : 0; if (Y + j >= 0 && w - a - d > 0) (void)fb_read_rect(X + a, Y + j, w - a - d, 1, R->px + R->n[i] + (size_t)j * w + a); }   /* SOMA_1098_ENCAJE: d: lo que se sale por la derecha; la fila entera no se leia y la esquina salia negra */ }
    return 1;
}
static void rec_saca(struct wrec *R)
{
    if (!R->px) return;
    for (int i = 0; i < 4; i++) { int w = (R->e.rx[i] + 255) >> 8, h = (R->e.ry[i] + 255) >> 8; if (!w || !h || w > PF_MAX) continue; int dx = i == 1 || i == 2 ? R->e.w - w : 0, dy = i >= 2 ? R->e.h - h : 0;
        for (int j = 0; j < h; j++) { uint32_t *p = R->px + R->n[i] + (size_t)j * w; esq_fila(&R->e, dy + j, dx, dx + w, s_cob); for (int k = 0; k < w; k++) p[k] = p[k] >> 24 || s_cob[k] < 255 ? pre_por(p[k] | 0xFF000000u, 255u - s_cob[k]) : 0; fb_mezcla_pre(R->x + dx, R->y + dy + j, p, w, 255); } }
    kfree(R->px); R->px = 0;
}
static int rec_mete(struct wrec *R, const struct wbox *b, int x, int y) { return rec_mete2(R, b, x, y, 0); }
/* ---------------------------------------------------------------- las capas de background */
static void draw_bgimage(struct wpt *P, const struct wbox *b, int x, int y, int w, int h, int alpha);
static struct { int hay, x0, y0, x1, y1; } s_lienzo;                     /* el fondo de la pagina: se coloca segun la raiz y se pinta en toda la ventana */
static int s_solo_texto;                                                /* se esta sacando la silueta del texto (background-clip: text) */
static void fondo_capa(struct wpt *P, const struct wbox *b, const struct wfcapa *f, int x, int y, int w, int h, int alpha)
{
    const struct wstyle *s = b->st; int bt = b->bt, br = b->br, bb = b->bb, bl = b->bl;
    if (f->tipo == WF_URL) {                                               /* las fotos, por el camino de siempre (con su cache) */
        static struct wbox B; static struct wstyle S; B = *b; S = *s; B.st = &S; S.fon = 0; S.bg_image = f->url; S.bg_repeat = f->norep == 0 ? 0 : f->norep == 2 ? 1 : f->norep == 1 ? 2 : 3; S.bg_size_mode = f->modo; S.bg_w = f->sw; S.bg_h = f->sh;
        S.bg_pos_x = (int16_t)(f->px.pct / 100); S.bg_off_x = (int16_t)f->px.px; S.bg_pos_y = (int16_t)(f->py.pct / 100); S.bg_off_y = (int16_t)f->py.px;
        if (f->fija) { struct wpt Q = *P; clip_isect(&Q, x, y, w, h); B.bl = B.br = B.bt = B.bb = 0; draw_bgimage(&Q, &B, P->vx, P->vy, P->L->vw, P->L->vh, alpha); clip_apply(P); }
        else { struct wrec r; r.px = 0; if (!s_lienzo.hay && w == b->w && h == b->h) (void)rec_mete2(&r, b, x, y, f->clip == 0); draw_bgimage(P, &B, x, y, w, h, alpha); if (r.px) rec_saca(&r); }   /* SOMA_989: con las esquinas redondeadas (antes salian cuadradas) */
        return;
    }
    if (f->fija && P->L->capa) P->L->fij_mal = 1;                          /* al desplazar no se puede mover lo pintado */
    if (f->tipo == WF_NADA) return;
    int o = f->ori, ax = x, ay = y, aw = w, ah = h; if (o) { ax += bl; ay += bt; aw -= bl + br; ah -= bt + bb; }
    if (o == 2) { ax += b->pl; ay += b->pt; aw -= b->pl + b->pr; ah -= b->pt + b->pb; }
    if (f->fija) { ax = P->vx; ay = P->vy; aw = P->L->vw; ah = P->L->vh; }
    int dw = aw, dh = ah; if (f->modo == 3) { if (f->sw.kind == LK_VAL) dw = f->sw.px + (int)((int64_t)f->sw.pct * aw / 10000); if (f->sh.kind == LK_VAL) dh = f->sh.px + (int)((int64_t)f->sh.pct * ah / 10000); }
    if (dw <= 0 || dh <= 0) return;
    int ox = ax + f->px.px + (int)((int64_t)(aw - dw) * f->px.pct / 10000), oy = ay + f->py.px + (int)((int64_t)(ah - dh) * f->py.pct / 10000);
    struct wesq e; esq_pon(&e, s, w, h); int cx = x, cy = y;
    if (f->clip) { esq_mete(&e, bt, br, bb, bl); cx += bl; cy += bt; if (f->clip == 2) { esq_mete(&e, b->pt, b->pr, b->pb, b->pl); cx += b->pl; cy += b->pt; } }
    int x0 = wmax(cx, P->cx0), x1 = wmin(cx + e.w, P->cx1), y0 = wmax(cy, P->cy0), y1 = wmin(cy + e.h, P->cy1);
    if (f->norep & 1) { x0 = wmax(x0, ox); x1 = wmin(x1, ox + dw); }
    if (f->norep & 2) { y0 = wmax(y0, oy); y1 = wmin(y1, oy + dh); }
    if (s_lienzo.hay) { x0 = wmax(s_lienzo.x0, P->cx0); x1 = wmin(s_lienzo.x1, P->cx1); y0 = wmax(s_lienzo.y0, P->cy0); y1 = wmin(s_lienzo.y1, P->cy1); e.hay = 0; }
    if (x1 - x0 > PF_MAX) x1 = x0 + PF_MAX;
    struct wgrad g; memset(&g, 0, sizeof g); if (x0 >= x1 || y0 >= y1 || !grad_prep(&g, f, dw, dh)) return;
    if (fb_firma) {                                                      /* SOMA_1132 */
        struct wfcapa c = *f; c.url = 0; g.f = 0; int q[4] = { ox - x, oy - y, alpha, s_lienzo.hay }; uint64_t k = fb_firma_de(fb_firma_de(fb_firma_de(fb_firma_de(12, &c, sizeof c), &g, sizeof g), &e, sizeof e), q, sizeof q); clip_apply(P);
        if (s_lienzo.hay) fb_firma_op(ox, oy - (1 << 28), 1 << 28, 1 << 29, k); else { int a0 = cx, b0 = cy, a1 = cx + e.w, b1 = cy + e.h; if (f->norep & 1) { a0 = wmax(a0, ox); a1 = wmin(a1, ox + dw); } if (f->norep & 2) { b0 = wmax(b0, oy); b1 = wmin(b1, oy + dh); } fb_firma_op(a0, b0, a1 - a0, b1 - b0, k); }
        return;
    }
    clip_apply(P); int n = x1 - x0, igual = f->tipo == WF_LINEAL && !g.dy, hecha = 0;
    for (int py = y0; py < y1; py++) {
        int ty = (py - oy) % dh; if (ty < 0) ty += dh;
        if (!(igual && hecha) || e.hay) {
            int tx = (x0 - ox) % dw; if (tx < 0) tx += dw;
            int k = 0; while (k < n) { int m = wmin(dw - tx, n - k); if (k >= dw) { m = wmin(m, k); memcpy(s_pf + k, s_pf + k - dw, (size_t)wmin(m, dw) * 4u); m = wmin(m, dw); } else grad_fila(&g, ty, tx, m, s_pf + k); k += m; tx = (tx + m) % dw; }
            hecha = 1;
        }
        if (e.hay) { esq_fila(&e, py - cy, x0 - cx, x1 - cx, s_cob); for (int i = 0; i < n; i++) if (s_cob[i] != 255) s_pf[i] = pre_por(s_pf[i], s_cob[i]); }
        fb_mezcla_pre(x0, py, s_pf, n, (uint32_t)alpha);
    }
}
static void color_curvo(struct wpt *P, const struct wesq *e, int x, int y, uint32_t c)
{
    int x0 = wmax(x, P->cx0), x1 = wmin(x + e->w, P->cx1), y0 = wmax(y, P->cy0), y1 = wmin(y + e->h, P->cy1); if (x0 >= x1 || y0 >= y1 || !(c >> 24)) return;
    if (!e->hay) { fillr(P, x, y, e->w, e->h, c); return; }
    if (fb_firma) { clip_apply(P); fb_firma_op(x, y, e->w, e->h, fb_firma_de(c, e, sizeof *e)); return; }      /* SOMA_1132 */
    if (x1 - x0 > PF_MAX) x1 = x0 + PF_MAX;
    int arr = (wmax(e->ry[0], e->ry[1]) + 255) >> 8, aba = (wmax(e->ry[2], e->ry[3]) + 255) >> 8; uint32_t p = premul(c); clip_apply(P);
    if (e->h - arr - aba > 0) fillr(P, x, y + arr, e->w, e->h - arr - aba, c);
    for (int py = y0; py < y1; py++) { if (py - y >= arr && py - y < e->h - aba) { py = y + e->h - aba - 1; continue; } esq_fila(e, py - y, x0 - x, x1 - x, s_cob); for (int i = 0; i < x1 - x0; i++) s_pf[i] = pre_por(p, s_cob[i]); fb_mezcla_pre(x0, py, s_pf, x1 - x0, 255); }
}
static int esq_simple(const struct wstyle *s) { for (int q = 0; q < 2; q++) for (int i = 0; i < 4; i++) if (s->rad[q][i].pct || s->rad[q][i].px != s->rad[0][0].px) return 0; return 1; }
static void pinta_fondo(struct wpt *P, const struct wbox *b, int x, int y, int w, int h, int alpha)
{
    const struct wstyle *s = b->st; const struct wfondo *f = s->fon; int clip = f ? f->c[f->n - 1].clip : 0;
    if ((s->bg_color >> 24) && clip != 3) {
        uint32_t c = mul_alpha(s->bg_color, alpha);
        if (!clip && esq_simple(s)) rrect(P, x, y, w, h, s->radius, c);
        else { struct wesq e; esq_pon(&e, s, w, h); int cx = x, cy = y; if (clip) { esq_mete(&e, b->bt, b->br, b->bb, b->bl); cx += b->bl; cy += b->bt; } if (clip == 2) { esq_mete(&e, b->pt, b->pr, b->pb, b->pl); cx += b->pl; cy += b->pt; } color_curvo(P, &e, cx, cy, c); }
    }
    if (f) { for (int i = (int)f->n - 1; i >= 0; i--) if (f->c[i].clip != 3) fondo_capa(P, b, &f->c[i], x, y, w, h, alpha); }
    else if (s->bg_image) { struct wrec r; r.px = 0; if (!s_lienzo.hay && w == b->w && h == b->h) (void)rec_mete2(&r, b, x, y, 1); draw_bgimage(P, b, x, y, w, h, alpha); if (r.px) rec_saca(&r); }   /* SOMA_990 */
}

static uint32_t tcol(const struct wstyle *s) { return s_solo_texto ? 0xFFFFFFFFu : s->tfill_hay ? s->tfill : s->color; }
static void paint_text_lines(struct wpt *P, struct wbox *b, int x, int y, int alpha);
/* background-clip: text: el fondo se pinta entero y despues se devuelve lo que habia donde no hay letra. cont: de quien son las letras (en
 * linea: las lineas de cont; si no, todo lo de dentro). b: la caja con el estilo del fondo */
static void fondo_texto(struct wpt *P, struct wbox *b, int x, int y, int w, int h, int alpha, struct wbox *cont, int cx, int cy, int linea)
{
    int x0 = wmax(wmax(x - 2, P->cx0), 0), x1 = wmin(x + w + 2, P->cx1), y0 = wmax(wmax(y - 2, P->cy0), 0), y1 = wmin(y + h + 2, P->cy1), W = x1 - x0, H = y1 - y0; if (W <= 0 || H <= 0 || W > PF_MAX || (int64_t)W * H > 6000000) return;
    uint32_t *A = capa_buf(0, (size_t)W * (size_t)H), *M = capa_buf(1, (size_t)W * (size_t)H); if (!A || !M || !fb_read_rect(x0, y0, W, H, A) || !fb_capa_mete(M, (uint32_t)W, (uint32_t)H)) return;
    if (!fb_firma) memset(M, 0, (size_t)W * (size_t)H * 4u);
    struct wpt Q = *P; Q.cx0 = 0; Q.cy0 = 0; Q.cx1 = W; Q.cy1 = H; Q.vx -= x0; Q.vy -= y0; Q.bg = 0; s_solo_texto++; s_capa_prof++; clip_apply(&Q);
    if (linea) paint_text_lines(&Q, cont, cx - x0, cy - y0, 255); else { struct wbox *a = s_sin_tf; s_sin_tf = cont; paint_box(&Q, cont, cx - x0, cy - y0, 255, 1); s_sin_tf = a; }
    s_capa_prof--; s_solo_texto--; fb_capa_saca(); clip_apply(P); const uint64_t gr = fb_firma_grupo(); (void)gr;
    const struct wstyle *s = b->st; if (s->bg_color >> 24) fillr(P, x, y, w, h, mul_alpha(s->bg_color, alpha));
    for (int i = (int)s->fon->n - 1; i >= 0; i--) if (s->fon->c[i].clip == 3) { static struct wfcapa f; f = s->fon->c[i]; f.clip = 0; fondo_capa(P, b, &f, x, y, w, h, alpha); }
    if (fb_firma) { clip_apply(P); fb_firma_op(x0, y0, W, H, gr + 14); return; }      /* SOMA_1132 */
    clip_apply(P); for (int j = 0; j < H; j++) { uint32_t *a = A + (size_t)j * W, *m = M + (size_t)j * W; for (int i = 0; i < W; i++) a[i] = pre_por(a[i] | 0xFF000000u, 255 - ((m[i] >> 8) & 255)); fb_mezcla_pre(x0, y0 + j, a, W, 255); }
}
/* ---------------------------------------------------------------- bordes */
/* guiones y puntos: cuantos caben enteros y el hueco que queda entre ellos (Q8) */
static void guiones(int L, int w, int punto, int *len, int *paso) 
{
    int l = punto ? w : w >= 3 ? w * 2 : w * 3, h = punto || w >= 3 ? w : w * 2, n = l + h > 0 ? (L + h) / (l + h) : 1; *len = l; if (n < 2) { *paso = L > l + h ? (L - l) * 256 : 1 << 28; return; }
    int g1 = (L - n * l) * 256 / (n - 1), g2 = (L - (n + 1) * l) * 256 / n, d1 = g1 - h * 256, d2 = g2 - h * 256; if (d1 < 0) d1 = -d1; if (d2 < 0) d2 = -d2;
    *paso = l * 256 + (g2 <= 0 || d1 < d2 ? g1 : g2);
}
/* rayas en un borde redondeado: lo recorrido desde el principio del lado de arriba, a derechas, por el centro del trazo (Q8) */
struct wvuelta { int32_t ini[8], tot, paso, len; };
static void vuelta_prep(struct wvuelta *v, const struct wesq *e, int g, int punto)
{
    const int R[4] = { 1, 2, 3, 0 }; int32_t s = 0; const int32_t W = e->w * 256, H = e->h * 256, L[4] = { W - e->rx[0] - e->rx[1], H - e->ry[1] - e->ry[2], W - e->rx[3] - e->rx[2], H - e->ry[0] - e->ry[3] };
    for (int i = 0; i < 4; i++) { v->ini[i * 2] = s; s += L[i]; v->ini[i * 2 + 1] = s; int32_t r = (e->rx[R[i]] + e->ry[R[i]]) / 2 - g * 128; if (r > 0) s += (int32_t)((int64_t)r * 102944 / 65536); }
    v->tot = s; int l = punto ? g : g >= 3 ? g * 2 : g * 3, h = punto || g >= 3 ? g : g * 2, n = (s / 256 + (l + h) / 2) / (l + h); if (n < 1) n = 1; v->len = l * 256; v->paso = s / n; if (v->paso < v->len) v->paso = v->len + 256;
}
static int vuelta_en(const struct wvuelta *v, const struct wesq *e, int k, int j)   /* 1 = aqui hay raya */
{
    int x = k * 256 + 128, y = j * 256 + 128, W = e->w * 256, H = e->h * 256; int32_t s; static const int Q[4] = { 3, 0, 1, 2 };
    int q = x < e->rx[0] && y < e->ry[0] ? 0 : x > W - e->rx[1] && y < e->ry[1] ? 1 : x > W - e->rx[2] && y > H - e->ry[2] ? 2 : x < e->rx[3] && y > H - e->ry[3] ? 3 : -1;
    if (q >= 0) { int cx = q == 0 || q == 3 ? e->rx[q] : W - e->rx[q], cy = q < 2 ? e->ry[q] : H - e->ry[q]; int32_t a = giro24(x - cx, y - cy) - (q == 0 ? 3 << 22 : (q - 1) << 22); if (a < 0) a = 0; int i = Q[q] * 2 + 1, fin = i < 7 ? v->ini[i + 1] : v->tot; s = v->ini[i] + (int32_t)((int64_t)a * (fin - v->ini[i]) >> 22); }
    else { int d[4] = { y, W - x, H - y, x }, m = 0; for (int i = 1; i < 4; i++) if (d[i] < d[m]) m = i; s = v->ini[m * 2] + (m == 0 ? x - e->rx[0] : m == 1 ? y - e->ry[1] : m == 2 ? W - e->rx[2] - x : H - e->ry[3] - y); }
    if (s < 0) s = 0;
    return s % v->paso < v->len;
}
static void borde_recto(struct wpt *P, int rx, int ry, int rw, int rh, int vert, int est, uint32_t c)
{
    int L = vert ? rh : rw, g = vert ? rw : rh, l, paso; if (L <= 0 || g <= 0) return;
    guiones(L, g, est == 3, &l, &paso);
    for (int64_t p = 0; p < (int64_t)L * 256; p += paso) {
        int q = (int)((p + 128) >> 8), m = wmin(l, L - q); if (m <= 0) break;
        if (est == 3 && g > 2) fb_fill_rrect_aa(vert ? rx : rx + q, vert ? ry + q : ry, g, g, g / 2, c); else fillr(P, vert ? rx : rx + q, vert ? ry + q : ry, vert ? g : m, vert ? m : g, c);
    }
}
/* cualquier borde: el anillo entre la curva de fuera y la de dentro, cada lado con su color (la junta va de esquina a esquina) */
static void anillo(struct wpt *P, int x, int y, const struct wesq *e, const int g[4], const uint32_t col[4], const uint8_t est[4])
{
    struct wesq d = *e; esq_mete(&d, g[0], g[1], g[2], g[3]); int w = e->w, h = e->h; uint32_t c[4]; int iguales = 1, rayas = 0, hueco = d.w > 0 && d.h > 0;
    for (int i = 0; i < 4; i++) { c[i] = g[i] && est[i] ? premul(col[i]) : 0; if (est[i] == 2 || est[i] == 3) rayas = 1; }
    for (int i = 1; i < 4; i++) if (c[i] != c[0] && g[i]) iguales = 0;
    if (!g[0]) iguales = 0;
    int x0 = wmax(x, P->cx0), x1 = wmin(x + w, P->cx1), y0 = wmax(y, P->cy0), y1 = wmin(y + h, P->cy1); if (x0 >= x1 || y0 >= y1) return;
    if (fb_firma) { clip_apply(P); fb_firma_op(x, y, w, h, fb_firma_de(fb_firma_de(fb_firma_de(fb_firma_de(13, e, sizeof *e), g, 4 * sizeof g[0]), col, 4 * sizeof col[0]), est, 4)); return; }      /* SOMA_1132 */
    if (x1 - x0 > PF_MAX) x1 = x0 + PF_MAX;
    int n = x1 - x0, izq = wmax(g[3], (wmax(e->rx[0], e->rx[3]) + 255) >> 8), der = wmax(g[1], (wmax(e->rx[1], e->rx[2]) + 255) >> 8), arr = wmax(g[0], (wmax(e->ry[0], e->ry[1]) + 255) >> 8), aba = wmax(g[2], (wmax(e->ry[2], e->ry[3]) + 255) >> 8);
    struct wvuelta vu; int redondo = rayas && e->hay && iguales && est[0] == est[1] && est[1] == est[2] && est[2] == est[3] && g[0] == g[1] && g[1] == g[2] && g[2] == g[3]; if (redondo) vuelta_prep(&vu, e, g[0], est[0] == 3);
    int len[4], paso[4]; if (rayas) for (int i = 0; i < 4; i++) guiones(i & 1 ? wmax(1, h - arr - aba) : wmax(1, w - izq - der), wmax(1, g[i]), est[i] == 3, &len[i], &paso[i]);
    clip_apply(P);
    for (int py = y0; py < y1; py++) {
        int j = py - y; esq_fila(e, j, x0 - x, x1 - x, s_cob); if (hueco) esq_fila(&d, j - g[0], x0 - x - g[3], x1 - x - g[3], s_cob2); else memset(s_cob2, 0, (size_t)n);
        int medio = j >= arr && j < h - aba, hay = 0;
        for (int i = 0; i < n; i++) {
            int k = x0 - x + i; if (medio && k == izq && w - der > izq) { int sa = wmin(w - der - izq, n - i); memset(s_pf + i, 0, (size_t)sa * 4u); i += sa - 1; continue; }
            int cob = s_cob[i] - s_cob2[i]; if (cob <= 0) { s_pf[i] = 0; continue; }
            uint32_t v; hay = 1;
            if (iguales) v = c[0];
            else {
                int cx = k < izq ? 0 : k >= w - der ? 1 : 2, cy = j < arr ? 0 : j >= h - aba ? 1 : 2;
                if (cx == 2) v = c[cy == 0 ? 0 : 2]; else if (cy == 2) v = c[cx == 0 ? 3 : 1];
                else {
                    int gx = cx ? g[1] : g[3], gy = cy ? g[2] : g[0], dx = cx ? w - 1 - k : k, dy = cy ? h - 1 - j : j; uint32_t H = c[cy ? 2 : 0], V = c[cx ? 1 : 3];
                    if (!gx) v = H; else if (!gy) v = V; else { int m = 0; for (int q = 0; q < 4; q++) { int sx = dx * 4 + (q & 1 ? 3 : 1), sy = dy * 4 + (q & 2 ? 3 : 1); if (sy * gx == sx * gy) m += 1; else if (sy * gx < sx * gy) m += 2; } v = m == 8 ? H : m == 0 ? V : pre_mez(V, H, (uint32_t)m * 32); }
                }
            }
            if (redondo) { if (!vuelta_en(&vu, e, k, j)) v = 0; }
            else if (rayas) { int lado = j < arr && k >= izq && k < w - der ? 0 : j >= h - aba && k >= izq && k < w - der ? 2 : j >= arr && j < h - aba ? (k < izq ? 3 : 1) : -1; if (lado >= 0 && est[lado] > 1) { int pos = lado & 1 ? j - arr : k - izq; if ((pos * 256) % paso[lado] >= len[lado] * 256) v = 0; } }
            s_pf[i] = pre_por(v, (uint32_t)cob);
        }
        if (hay) fb_mezcla_pre(x0, py, s_pf, n, 255);
    }
}
static void pinta_contorno(struct wpt *P, const struct wstyle *s, int x, int y, int w, int h, int alpha)
{
    int g = s->ol_w, f = s->ol_off; if (!s->ol_s || g <= 0) return;
    struct wesq e; esq_pon(&e, s, w, h); int k = f + g; if (w + 2 * k <= 0 || h + 2 * k <= 0) return;
    esq_mete(&e, -k, -k, -k, -k); uint32_t c = mul_alpha(s->ol_c == 1 ? s->color : s->ol_c, alpha); int G[4] = { g, g, g, g }; uint32_t C[4] = { c, c, c, c }; uint8_t E[4] = { s->ol_s, s->ol_s, s->ol_s, s->ol_s };
    if (!e.hay && (s->ol_s == 2 || s->ol_s == 3)) { borde_recto(P, x - k, y - k, w + 2 * k, g, 0, s->ol_s, c); borde_recto(P, x - k, y + h + f, w + 2 * k, g, 0, s->ol_s, c); borde_recto(P, x - k, y - f, g, h + 2 * f, 1, s->ol_s, c); borde_recto(P, x + w + f, y - f, g, h + 2 * f, 1, s->ol_s, c); return; }
    anillo(P, x - k, y - k, &e, G, C, E);
}

/* ---------------------------------------------------------------- sombras: el desenfoque gaussiano de verdad (sigma = la mitad del radio) */
static uint16_t s_fi[1025];                                             /* integral de la campana de -4 a 4 sigmas, 0..65535 */
static void fi_prep(void)
{
    if (s_fi[1024]) return;
    /* paso 1/128 sigma: g(i+1) = g(i) * r, r *= exp(-h^2) */
    int64_t g = 1ll << 30, r = 1073709057ll, q = 1073676289ll, su = 0; static int64_t G[513]; for (int i = 0; i <= 512; i++) { G[i] = g; g = g * r >> 30; r = r * q >> 30; }
    for (int i = 0; i < 1024; i++) { int a = i < 512 ? 512 - i : i - 512, b = i + 1 < 512 ? 511 - i : i - 511; su += (G[a] + G[b]) / 2; }
    int64_t ac = 0; for (int i = 0; i < 1024; i++) { s_fi[i] = (uint16_t)(ac * 65535 / su); int a = i < 512 ? 512 - i : i - 512, b = i + 1 < 512 ? 511 - i : i - 511; ac += (G[a] + G[b]) / 2; }
    s_fi[1024] = 65535;
}
static uint32_t fi(int64_t d, int32_t sg) { int64_t z = d * 128 / sg + 512; return z <= 0 ? 0 : z >= 1024 ? 65535 : s_fi[z]; }   /* d y sg en Q8 */
/* SOMA_1114_SOMBRAS: las esquinas difuminadas (16 rebanadas por punto) son lo caro de una sombra, y las tarjetas de una web suelen ser todas iguales: se guardan las ultimas
 * siluetas, fila a fila segun hacen falta. Columnas: la izquierda y la derecha donde hay curva (o todas, si se juntan); filas: igual. Lo guardado es lo mismo que se calcularia */
struct wsomg { struct wesq S; int blur, al, li, ld, w, fa, fb, h; uint32_t uso; uint8_t *v, *hay; };      /* li, fa: donde acaba lo primero; ld, fb: donde empieza lo segundo */
#define SOMG_N 24
int web_somg_no;                                                          /* banco: 1 = sin guardar nada */
static struct wsomg s_somg[SOMG_N]; static uint32_t s_somg_uso;      /* entre todas, 3 MB como mucho; una sola, 512 KB (un aviso con 68 puntos de difuminado son 180) */
static struct wsomg *somg_de(const struct wesq *S, int blur, int al, int riz, int rde, int rar, int rab)
{
    int k = 0; for (int i = 0; i < SOMG_N; i++) { struct wsomg *g = &s_somg[i]; if (g->v && g->blur == blur && !memcmp(&g->S, S, sizeof *S)) { g->uso = ++s_somg_uso; return g; } if (s_somg[i].uso < s_somg[k].uso) k = i; }
    int li = riz + al, ld = S->w - rde - al, fa = rar + al, fb = S->h - rab - al; if (ld <= li) { li = S->w + al; ld = li; } if (fb <= fa) { fa = S->h + al; fb = fa; }
    int64_t w = (int64_t)li + al + (S->w + al - ld), h = (int64_t)fa + al + (S->h + al - fb); if (w <= 0 || h <= 0 || w * h > 524288) return 0;
    for (;;) { int64_t t = w * h, v = -1; for (int i = 0; i < SOMG_N; i++) if (s_somg[i].v) { t += (int64_t)s_somg[i].w * s_somg[i].h; if (v < 0 || s_somg[i].uso < s_somg[v].uso) v = i; } if (v < 0 || t <= 3 << 20) break; kfree(s_somg[v].v); memset(&s_somg[v], 0, sizeof s_somg[v]); k = (int)v; }
    struct wsomg *g = &s_somg[k]; if (g->v) kfree(g->v);
    memset(g, 0, sizeof *g); g->v = (uint8_t *)kmalloc((size_t)(w * h + h)); if (!g->v) return 0;
    g->hay = g->v + w * h; memset(g->hay, 0, (size_t)h); g->S = *S; g->blur = blur; g->al = al; g->li = li; g->ld = ld; g->w = (int)w; g->fa = fa; g->fb = fb; g->h = (int)h; g->uso = ++s_somg_uso; return g;
}
static int somg_col(const struct wsomg *g, int k) { return k < -g->al || k >= g->S.w + g->al ? -1 : k < g->li ? k + g->al : k >= g->ld ? k - g->ld + g->li + g->al : -1; }
static int somg_fila(const struct wsomg *g, int j) { return j < -g->al || j >= g->S.h + g->al ? -1 : j < g->fa ? j + g->al : j >= g->fb ? j - g->fb + g->fa + g->al : -1; }
struct wreb { int m; uint32_t W16[16]; int32_t li[16], ld[16]; };
static uint8_t reb_punto(const struct wreb *r, int kx, int sg)
{
    uint64_t t = 0; int64_t k = (int64_t)kx * 256 + 128; for (int q = 0; q < r->m; q++) if (r->ld[q] > r->li[q]) t += (uint64_t)r->W16[q] * (fi(k - r->li[q], sg) - fi(k - r->ld[q], sg));
    uint32_t v = (uint32_t)(t >> 24); return (uint8_t)(v > 255 ? 255 : v);
}
static void reb_haz(struct wreb *R, const struct wesq *S, int64_t d, int al, int sg)      /* 16 rebanadas de la silueta, cada una con su peso */
{
    const int W = S->w, H = S->h; int64_t a = d - (int64_t)al * 256, b = d + (int64_t)al * 256; if (a < 0) a = 0; if (b > (int64_t)H * 256) b = (int64_t)H * 256;
    R->m = 0; if (b > a) for (int m = 0; m < 16; R->m = ++m) { int64_t u = a + (b - a) * m / 16, v = a + (b - a) * (m + 1) / 16, yy = (u + v) / 2; R->W16[m] = fi(d - u, sg) - fi(d - v, sg);
        R->li[m] = 0; R->ld[m] = W * 256; for (int q = 0; q < 4; q++) { int64_t ry = S->ry[q], rx = S->rx[q]; if (!rx) continue; int64_t dy = q < 2 ? ry - yy : yy - ((int64_t)H * 256 - ry); if (dy <= 0) continue; if (dy > ry) dy = ry; int64_t k = dy * 32768 / ry; int32_t in = (int32_t)(rx - rx * (int64_t)raiz32((uint32_t)((1ll << 30) - k * k)) / 32768); if (q == 0 || q == 3) { if (in > R->li[m]) R->li[m] = in; } else if (W * 256 - in < R->ld[m]) R->ld[m] = W * 256 - in; } }
}
/* S: la silueta (en sx, sy); se pinta en la zona z sin tapar lo que cubre `no` (sombra de fuera) o solo dentro de `no` y al reves (inset) */
static void sombra(struct wpt *P, const struct wesq *S, int sx, int sy, int blur, uint32_t c, const struct wesq *no, int nx, int ny, int dentro)
{
    fi_prep(); int sg = blur * 128, al = blur ? (blur * 3 + 1) / 2 + 1 : 0; uint32_t p = premul(c);
    int x0, x1, y0, y1; if (dentro) { x0 = nx; y0 = ny; x1 = nx + no->w; y1 = ny + no->h; } else { x0 = sx - al; y0 = sy - al; x1 = sx + S->w + al; y1 = sy + S->h + al; if (S->w <= 0 || S->h <= 0) return; }
    if (fb_firma) { int q[7] = { blur, (int)c, dentro, nx - sx, ny - sy, 0, 0 }; clip_apply(P); fb_firma_op(x0, y0, x1 - x0, y1 - y0, fb_firma_de(fb_firma_de(fb_firma_de(17, S, sizeof *S), no, sizeof *no), q, sizeof q)); return; }      /* SOMA_1132 */
    x0 = wmax(x0, P->cx0); x1 = wmin(x1, P->cx1); y0 = wmax(y0, P->cy0); y1 = wmin(y1, P->cy1); if (x0 >= x1 || y0 >= y1) return;
    if (x1 - x0 > PF_MAX) x1 = x0 + PF_MAX;
    int n = x1 - x0, W = S->w, H = S->h, vacia = W <= 0 || H <= 0; clip_apply(P);
    int riz = (wmax(S->rx[0], S->rx[3]) + 255) >> 8, rde = (wmax(S->rx[1], S->rx[2]) + 255) >> 8, rar = (wmax(S->ry[0], S->ry[1]) + 255) >> 8, rab = (wmax(S->ry[2], S->ry[3]) + 255) >> 8;
    static uint16_t X[PF_MAX]; if (blur && !vacia) for (int i = 0; i < n; i++) { int64_t d = (int64_t)(x0 + i - sx) * 256 + 128; X[i] = (uint16_t)(fi(d, sg) - fi(d - (int64_t)W * 256, sg)); }
    struct wsomg *g = !web_somg_no && blur && !vacia && S->hay ? somg_de(S, blur, al, riz, rde, rar, rab) : 0;
    /* lo que tapa del todo la propia caja (de una curva a la otra) no lleva sombra: ni se calcula ni se mezcla */
    int ta = 0, tb = 0; if (!dentro) { ta = wmax(0, wmin(n, nx + ((wmax(no->rx[0], no->rx[3]) + 255) >> 8) - x0)); tb = wmax(ta, wmin(n, nx + no->w - ((wmax(no->rx[1], no->rx[2]) + 255) >> 8) - x0)); }
    for (int py = y0; py < y1; py++) {
        int j = py - sy, tapa = !dentro && py >= ny && py < ny + no->h, h0 = tapa ? ta : n, h1 = tapa ? tb : n;
        if (vacia) memset(s_cob2, 0, (size_t)n); else if (!blur) esq_fila(S, j, x0 - sx, x1 - sx, s_cob2);
        else {
            int64_t d = (int64_t)j * 256 + 128; uint32_t Y = (fi(d, sg) - fi(d - (int64_t)H * 256, sg)) >> 8;
            int curva = S->hay && (j < rar + al || j >= H - rab - al), f = curva && g ? somg_fila(g, j) : -1; static struct wreb R; const uint8_t *G = 0; int hecha = 0;
            if (f >= 0) { uint8_t *F = g->v + (size_t)f * (size_t)g->w; G = F; if (!g->hay[f]) { g->hay[f] = 1; reb_haz(&R, S, d, al, sg); hecha = 1; for (int k = -al; k < W + al; k++) { if (k == g->li && g->ld > k) k = g->ld; F[somg_col(g, k)] = reb_punto(&R, k, sg); } } }
            int c0 = curva ? wmax(0, wmin(n, sx + riz + al - x0)) : 0, c1 = curva ? wmax(c0, wmin(n, sx + W - rde - al - x0)) : n;
            for (int i = 0; i < n; i++) {
                if (i == h0) { i = h1; if (i >= n) break; }
                if (i >= c0 && i < c1) { uint32_t v = (uint32_t)X[i] * Y >> 16; s_cob2[i] = (uint8_t)(v > 255 ? 255 : v); continue; }
                int c = G ? somg_col(g, x0 + i - sx) : -1; if (c >= 0) { s_cob2[i] = G[c]; continue; }
                if (!hecha) { reb_haz(&R, S, d, al, sg); hecha = 1; }
                s_cob2[i] = reb_punto(&R, x0 + i - sx, sg);
            }
        }
        esq_fila(no, py - ny, x0 - nx, x1 - nx, s_cob);
        if (dentro) { int hay = 0; for (int i = 0; i < n; i++) { uint32_t v = (uint32_t)(255 - s_cob2[i]) * s_cob[i] / 255; s_pf[i] = v ? pre_por(p, v) : 0; hay |= v != 0; } if (hay) fb_mezcla_pre(x0, py, s_pf, n, 255); }
        else for (int t = 0; t < 2; t++) {
            int a = t ? h1 : 0, b = t ? n : h0, hay = 0; for (int i = a; i < b; i++) { uint32_t v = s_cob2[i]; if (s_cob[i]) v = v * (255u - s_cob[i]) / 255; s_pf[i] = v ? pre_por(p, v) : 0; hay |= v != 0; }
            if (hay) fb_mezcla_pre(x0 + a, py, s_pf + a, b - a, 255);
        }
    }
}
static void pinta_sombras(struct wpt *P, const struct wstyle *s, int x, int y, int w, int h, const int g[4], int dentro, int alpha)
{
    const struct wsombras *S = s->som; if (!S) return;
    struct wesq e; esq_pon(&e, s, w, h); if (dentro) { esq_mete(&e, g[0], g[1], g[2], g[3]); x += g[3]; y += g[0]; if (e.w <= 0 || e.h <= 0) return; }
    for (int i = (int)S->n - 1; i >= 0; i--) {
        const struct wsombra *o = &S->s[i]; if (o->dentro != dentro) continue;
        uint32_t c = mul_alpha(o->c, alpha); if (!(c >> 24)) continue;
        struct wesq q = e; int k = dentro ? o->e : -o->e;
        esq_mete(&q, k, k, k, k); sombra(P, &q, x + o->x + k, y + o->y + k, o->b, c, &e, x, y, dentro);
    }
}
