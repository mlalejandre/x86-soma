/* SOMA_981_EFECTOS: filter, backdrop-filter, clip-path, mask, mix-blend-mode y text-shadow (incluido en web_layout.c, tras web_capas.inc). La caja, con
 * todo lo de dentro, se dibuja aparte (color por alfa) y se le hace lo que toque, en este orden: filtros, recorte, mascara, opacidad y mezcla. */
/* ---------------------------------------------------------------- desenfoque: tres medias seguidas, casi una gaussiana; de ancho con decimales */
static uint32_t *s_ef_t; static size_t s_ef_tn;                         /* sitio de trabajo */
static void desenfoca(uint32_t *b, int w, int h, int s16)               /* s16: desviacion en 1/16 de pixel */
{
    if (s16 <= 2 || w <= 0 || h <= 0 || w > PF_MAX || h > PF_MAX) return;
    int f = 1; while (s16 / f > 16 * 5 && f < 16) f *= 2;
    int W = (w + f - 1) / f, H = (h + f - 1) / f; size_t n = (size_t)(W + 1) * (size_t)(H + 1) * 2;
    if (s_ef_tn < n) { if (s_ef_t) kfree(s_ef_t); s_ef_t = (uint32_t *)kmalloc((n + n / 4) * 4u); s_ef_tn = s_ef_t ? n + n / 4 : 0; }
    uint32_t *A = s_ef_t, *B = A + n / 2; if (!A) return;
    int64_t s = s16 / f; if (f > 1) { s = s * s - 16 * 16 * ((int64_t)f * f - 1) / (6 * (int64_t)f * f); s = s > 0 ? (int64_t)raiz32((uint32_t)s) : 0; }   /* reducir y ampliar ya desenfoca un poco */
    uint32_t d = raiz32((uint32_t)(4 * s * s + 256)) * 16; int r = (int)(d >> 8); r = r > 0 ? (r - 1) / 2 : 0; uint32_t e = (d - (uint32_t)(2 * r + 1) * 256) / 2, inv = (1u << 24) / ((uint32_t)(2 * r + 1) * 256 + 2 * e); if (e > 256) e = 256;
    uint32_t *F = (uint32_t *)kmalloc((size_t)(w > h ? w : h) * 40u); if (!F) return;      /* SOMA_1300_PIXELES: web_px.h */
    if (f == 1) { px_media_dir(b, A, w, h, r, e, inv, F); px_media_dir(A, b, h, w, r, e, inv, F); kfree(F); return; }
    px_reduce(b, A, w, h, W, H, f);
    px_media_dir(A, B, W, H, r, e, inv, F); px_media_dir(B, A, H, W, r, e, inv, F);
    /* ampliar, entre los centros. SOMA_1300: cada fila pequena se ensancha una vez y vale para las f filas que salen de ella */
    uint32_t *L[2] = { F, F + w }; int de[2] = { -1, -1 };
    for (int y = 0; y < h; y++) {
        int v = (2 * y + 1) * 128 / f - 128, y0 = v < 0 ? 0 : v >> 8, y1 = y0 + 1 < H ? y0 + 1 : H - 1; uint32_t t = v < 0 ? 0 : (uint32_t)v & 255;
        if (de[0] != y0 && de[1] == y0) { uint32_t *q = L[0]; L[0] = L[1]; L[1] = q; de[0] = y0; de[1] = -1; }
        for (int k = 0; k < 2; k++) if (de[k] != (k ? y1 : y0)) {
            const uint32_t *p = A + (size_t)(k ? y1 : y0) * W; uint32_t *o = L[k]; de[k] = k ? y1 : y0;
            for (int x = 0; x < w; x++) { int u = (2 * x + 1) * 128 / f - 128, x0 = u < 0 ? 0 : u >> 8, x1 = x0 + 1 < W ? x0 + 1 : W - 1; o[x] = p[x0] == p[x1] ? p[x0] : pre_mez(p[x0], p[x1], u < 0 ? 0 : (uint32_t)u & 255); }
        }
        uint32_t *o = b + (size_t)y * w; for (int x = 0; x < w; x++) o[x] = L[0][x] == L[1][x] ? L[0][x] : pre_mez(L[0][x], L[1][x], t);
    }
    kfree(F);
}
static void color_matriz(uint32_t *b, size_t n, const int32_t *m)
{
    uint32_t ap = 0, ar = 0; for (size_t i = 0; i < n; i++) {
        uint32_t p = b[i]; if (p == ap) { b[i] = ar; continue; }          /* casi todo son trozos lisos */
        int64_t r = (p >> 16) & 255, g = (p >> 8) & 255, u = p & 255; int a = (int)(p >> 24); uint32_t o = (uint32_t)a << 24; if (!a) continue;
        for (int k = 0; k < 3; k++) { int v = (int)((m[k * 4] * r + m[k * 4 + 1] * g + m[k * 4 + 2] * u + (int64_t)m[k * 4 + 3] * a + 32768) >> 16); o |= (uint32_t)(v < 0 ? 0 : v > a ? a : v) << (16 - 8 * k); }
        ap = p; ar = b[i] = o;
    }
}
/* SOMA_1132: un desenfoque grande se hace a menor tamano, por grupos de hasta 16 puntos: que los grupos caigan siempre en el mismo sitio de la caja (x, y), se pinte entera
 * o solo un trozo; si no, el mismo punto salia un tono distinto */
static void zona_cuadra(struct wzona *z, int x, int y) { z->x0 -= (z->x0 - x) & 15; z->y0 -= (z->y0 - y) & 15; z->x1 += (x - z->x1) & 15; z->y1 += (y - z->y1) & 15; }
static int fil_margen(const struct wfilt *f) { int m = 0; for (uint32_t i = 0; f && i < f->n; i++) { const struct wfiop *o = &f->o[i]; if (o->op == FI_BLUR) m += (o->v * 3 + 15) / 16 + 1; else if (o->op == FI_SOMBRA) { int a = o->x < 0 ? -o->x : o->x, b = o->y < 0 ? -o->y : o->y; m += (o->v * 3 + (a > b ? a : b) + 15) / 16 + 1; } } return m > 1500 ? 1500 : m; }
static void filtra(uint32_t *b, int w, int h, const struct wfilt *f)
{
    size_t n = (size_t)w * (size_t)h; int32_t m[12];
    for (uint32_t i = 0; f && i < f->n; i++) {
        const struct wfiop *o = &f->o[i];
        if (o->op == FI_BLUR) desenfoca(b, w, h, o->v);
        else if (o->op == FI_OPACO) { uint32_t k = (uint32_t)(((int64_t)o->v * 255 + 32768) >> 16); for (size_t j = 0; j < n; j++) b[j] = pre_por(b[j], k); }
        else if (o->op == FI_SOMBRA) {
            uint32_t *t = (uint32_t *)kmalloc(n * 4u), c = premul(o->c); int dx = (o->x + (o->x < 0 ? -8 : 8)) / 16, dy = (o->y + (o->y < 0 ? -8 : 8)) / 16; if (!t) continue;
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int sx = x - dx, sy = y - dy; t[(size_t)y * w + x] = sx < 0 || sy < 0 || sx >= w || sy >= h ? 0 : pre_por(c, b[(size_t)sy * w + sx] >> 24); }
            desenfoca(t, w, h, o->v); for (size_t j = 0; j < n; j++) b[j] = pre_sobre(t[j], b[j]);
            kfree(t);
        } else if (wc_fil_matriz(o, m)) color_matriz(b, n, m);
    }
}
/* ---------------------------------------------------------------- recortes */
struct wpunt { int32_t x, y; };                                          /* Q8, desde el borde de la caja */
#define PT_MAX 132
static int32_t cl_q8(const struct wlen *l, int base) { return l->ex ? lenv(l, base, 0) * 256 : (int32_t)(l->px * 256 + (int64_t)l->pct * base * 256 / 10000); }
static int cl_puntos(const struct wclipf *c, const struct wbox *b, struct wpunt *o)
{
    int X = 0, Y = 0, w = b->w, h = b->h, n = 0; if (c->caja) { X = b->bl; Y = b->bt; w -= b->bl + b->br; h -= b->bt + b->bb; if (c->caja == 2) { X += b->pl; Y += b->pt; w -= b->pl + b->pr; h -= b->pt + b->pb; } }
    if (c->tipo == CL_POLIGONO) for (int i = 0; i + 1 < c->n && n < PT_MAX; i += 2, n++) { o[n].x = cl_q8(&c->p[i], w); o[n].y = cl_q8(&c->p[i + 1], h); }
    else if (c->tipo == CL_ELIPSE) {
        int32_t cx = cl_q8(&c->p[2], w), cy = cl_q8(&c->p[3], h), l = cx < 0 ? -cx : cx, r = w * 256 - cx, t = cy < 0 ? -cy : cy, d = h * 256 - cy, rx, ry; if (r < 0) r = -r;
        if (d < 0) d = -d;
        rx = c->ext & 1 ? wmax(l, r) : wmin(l, r); ry = c->ext & (c->regla ? 1 : 2) ? wmax(t, d) : wmin(t, d);
        if (c->regla) { rx = ry = c->ext & 1 ? wmax(rx, ry) : wmin(rx, ry); if (c->p[0].kind == LK_VAL) { uint64_t q = ((uint64_t)((int64_t)w * w) + (uint64_t)((int64_t)h * h)) * 32768u; int32_t bs = 0; while (q > 0xFFFFFFFFull) { q >>= 2; bs++; } bs = (int32_t)(raiz32((uint32_t)q) << bs); rx = ry = c->p[0].ex ? lenv(&c->p[0], bs / 256, 0) * 256 : (int32_t)(c->p[0].px * 256 + (int64_t)c->p[0].pct * bs / 10000); } }
        else { if (c->p[0].kind == LK_VAL) rx = cl_q8(&c->p[0], w); if (c->p[1].kind == LK_VAL) ry = cl_q8(&c->p[1], h); }
        for (n = 0; n < 128; n++) { int a = n * 45 * 125 / 2; o[n].x = cx + (int32_t)((int64_t)rx * wc_seno(a + 90000) >> 16); o[n].y = cy + (int32_t)((int64_t)ry * wc_seno(a) >> 16); }
    } else {
        int32_t q[4]; for (int i = 0; i < 4; i++) q[i] = cl_q8(&c->p[i], i & 1 ? w : h);
        int32_t x0 = q[3], x1 = w * 256 - q[1], y0 = q[0], y1 = h * 256 - q[2]; if (x0 >= x1 || y0 >= y1) return 0;
        int64_t f = 65536, W = x1 - x0, H = y1 - y0; int32_t rx[4], ry[4]; for (int i = 0; i < 4; i++) { rx[i] = cl_q8(&c->p[4 + i], w); ry[i] = cl_q8(&c->p[8 + i], h); if (rx[i] <= 0 || ry[i] <= 0) rx[i] = ry[i] = 0; }
        const int64_t S[4] = { (int64_t)rx[0] + rx[1], (int64_t)ry[1] + ry[2], (int64_t)rx[3] + rx[2], (int64_t)ry[0] + ry[3] }; for (int i = 0; i < 4; i++) { int64_t L = i & 1 ? H : W; if (S[i] > L && L * 65536 / S[i] < f) f = L * 65536 / S[i]; }
        for (int k = 0; k < 4; k++) {                                       /* arriba izq., arriba der., abajo der., abajo izq. */
            int64_t a = rx[k] * f / 65536, e = ry[k] * f / 65536; int32_t cx = (int32_t)(k == 1 || k == 2 ? x1 - a : x0 + a), cy = (int32_t)(k > 1 ? y1 - e : y0 + e), pasos = a ? 24 : 0;
            for (int i = 0; i <= pasos; i++) { int g = 180000 + k * 90000 + (pasos ? i * 3750 : 0); o[n].x = cx + (int32_t)(a * wc_seno(g + 90000) >> 16); o[n++].y = cy + (int32_t)(e * wc_seno(g) >> 16); }
        }
    }
    for (int i = 0; i < n; i++) { o[i].x += X * 256; o[i].y += Y * 256; }
    return n;
}
/* cobertura de la fila y (en pixeles, desde el borde de la caja), columnas x0.. ; 4 medidas por fila */
static void cl_fila(const struct wpunt *p, int n, int par, int y, int x0, int w, uint8_t *c)
{
    static uint16_t ac[PF_MAX + 2]; memset(ac, 0, ((size_t)w + 1) * sizeof *ac);
    for (int k = 0; k < 4; k++) {
        int32_t yy = y * 256 + k * 64 + 32; struct { int32_t x; int s; } q[PT_MAX]; int m = 0;
        for (int i = 0; i < n; i++) { const struct wpunt *a = &p[i], *b = &p[i + 1 < n ? i + 1 : 0]; if ((a->y <= yy) == (b->y <= yy)) continue; int32_t x = a->x + (int32_t)((int64_t)(b->x - a->x) * (yy - a->y) / (b->y - a->y)); int j = m++; while (j > 0 && q[j - 1].x > x) { q[j] = q[j - 1]; j--; } q[j].x = x; q[j].s = a->y < b->y ? 1 : -1; }
        for (int i = 0, g = 0; i + 1 < m; i++) {
            g += par ? 1 : q[i].s; if (par ? !(g & 1) : !g) continue;
            int32_t a = q[i].x - x0 * 256, b = q[i + 1].x - x0 * 256; if (a < 0) a = 0;
            if (b > w * 256) b = w * 256;
            if (a >= b) continue;
            int ia = a >> 8, ib = b >> 8; if (ia == ib) { ac[ia] = (uint16_t)(ac[ia] + (b - a)); continue; }
            ac[ia] = (uint16_t)(ac[ia] + 256 - (a & 255)); for (int x = ia + 1; x < ib; x++) ac[x] = (uint16_t)(ac[x] + 256);
            if (b & 255) ac[ib] = (uint16_t)(ac[ib] + (b & 255));
        }
    }
    for (int x = 0; x < w; x++) c[x] = (uint8_t)(ac[x] >= 1020 ? 255 : ac[x] >> 2);
}
static int cl_dentro(const struct wclipf *c, const struct wbox *b, int px, int py)   /* para los clics */
{
    struct wpunt p[PT_MAX]; int n = cl_puntos(c, b, p), g = 0, par = c->tipo == CL_POLIGONO && c->regla; int32_t x = px * 256 + 128, y = py * 256 + 128;
    for (int i = 0; i < n; i++) { const struct wpunt *a = &p[i], *q = &p[i + 1 < n ? i + 1 : 0]; if ((a->y <= y) == (q->y <= y)) continue; if (a->x + (int32_t)((int64_t)(q->x - a->x) * (y - a->y) / (q->y - a->y)) <= x) g += par ? 1 : a->y < q->y ? 1 : -1; }
    return par ? g & 1 : g != 0;
}
/* ---------------------------------------------------------------- mascaras: cada capa se dibuja como un fondo y se mira su alfa */
static void mascara(struct wpt *P, const struct wbox *b, int x, int y, const struct wzona *z, uint8_t *M)
{
    int w = z->x1 - z->x0, h = z->y1 - z->y0; size_t n = (size_t)w * (size_t)h; const struct wfondo *f = b->st->mas; int op = b->st->mk_op;
    s_capa_prof++; uint32_t *N = capa_buf(0, n), *B = capa_buf(1, n); if (!N || !B) { s_capa_prof--; memset(M, 255, n); return; }
    for (int i = (int)f->n - 1; i >= 0; i--) {
        for (int k = 0; k < 2; k++) {
            uint32_t *q = k ? B : N, c = k ? 0xFFFFFFFFu : 0xFF000000u; for (size_t j = 0; j < n; j++) q[j] = c;
            if (!fb_capa_mete(q, (uint32_t)w, (uint32_t)h)) continue;
            struct wpt Q = *P; Q.cx0 = 0; Q.cy0 = 0; Q.cx1 = w; Q.cy1 = h; Q.tx0 = Q.ty0 = 0; Q.tx1 = w; Q.ty1 = h; Q.vx -= z->x0; Q.vy -= z->y0; clip_apply(&Q);
            if (f->c[i].tipo) fondo_capa(&Q, b, &f->c[i], x - z->x0, y - z->y0, b->w, b->h, 255);
            fb_capa_saca();
        }
        for (size_t j = 0; j < n; j++) {
            int a = 255 - ((int)((B[j] >> 8) & 255) - (int)((N[j] >> 8) & 255)), d = i == (int)f->n - 1 ? 0 : M[j]; if (a < 0) a = 0;
            if (a > 255) a = 255;
            if (i == (int)f->n - 1) d = a; else d = op == 1 ? a * (255 - d) / 255 : op == 2 ? a * d / 255 : op == 3 ? (a * (255 - d) + d * (255 - a)) / 255 : a + d * (255 - a) / 255;
            M[j] = (uint8_t)d;
        }
    }
    s_capa_prof--;
}
/* ---------------------------------------------------------------- mix-blend-mode: s, premultiplicado, sobre d, opaco -> premultiplicado */
static int mz_1(int m, int b, int s)                                     /* 0..255; b: lo de debajo */
{
    switch (m) {
    case 1: return b * s / 255; case 2: return b + s - b * s / 255; case 3: return b < 128 ? 2 * b * s / 255 : 255 - 2 * (255 - b) * (255 - s) / 255;
    case 4: return b < s ? b : s; case 5: return b > s ? b : s; case 6: return !b ? 0 : s >= 255 ? 255 : wmin(255, b * 255 / (255 - s)); case 7: return b >= 255 ? 255 : !s ? 0 : 255 - wmin(255, (255 - b) * 255 / s);
    case 8: return s < 128 ? 2 * b * s / 255 : 255 - 2 * (255 - b) * (255 - s) / 255;
    case 9: { if (s <= 127) return b - (255 - 2 * s) * b / 255 * (255 - b) / 255; int d = b <= 63 ? (int)(((int64_t)(16 * b - 12 * 255) * b / 255 + 4 * 255) * b / 255) : (int)raiz32((uint32_t)b * 255u); return b + (2 * s - 255) * (d - b) / 255; }
    case 10: return b > s ? b - s : s - b; case 11: return b + s - 2 * b * s / 255; case 16: return wmin(255, b + s);
    default: return s;
    }
}
static int lum_de(const int *c) { return (c[0] * 77 + c[1] * 151 + c[2] * 28) >> 8; }
static void lum_pon(int *c, int l)
{
    int d = l - lum_de(c); for (int i = 0; i < 3; i++) c[i] += d;
    int L = lum_de(c), n = wmin(c[0], wmin(c[1], c[2])), x = wmax(c[0], wmax(c[1], c[2]));
    for (int i = 0; i < 3; i++) { if (n < 0 && L != n) c[i] = L + (c[i] - L) * L / (L - n); if (x > 255 && x != L) c[i] = L + (c[i] - L) * (255 - L) / (x - L); c[i] = c[i] < 0 ? 0 : c[i] > 255 ? 255 : c[i]; }
}
static void sat_pon(int *c, int s) { int n = wmin(c[0], wmin(c[1], c[2])), x = wmax(c[0], wmax(c[1], c[2])); for (int i = 0; i < 3; i++) c[i] = x > n ? (c[i] - n) * s / (x - n) : 0; }
static int sat_de(const int *c) { return wmax(c[0], wmax(c[1], c[2])) - wmin(c[0], wmin(c[1], c[2])); }
static uint32_t mezcla_px(int m, uint32_t d, uint32_t s)
{
    int a = (int)(s >> 24); if (!a) return 0;
    int S[3], D[3]; for (int i = 0; i < 3; i++) { S[i] = (int)((s >> (16 - 8 * i)) & 255) * 255 / a; if (S[i] > 255) S[i] = 255; D[i] = (int)((d >> (16 - 8 * i)) & 255); }
    if (m >= 12 && m <= 15) {
        int r[3], l = lum_de(D); memcpy(r, m == 13 || m == 15 ? D : S, sizeof r); if (m == 12) sat_pon(r, sat_de(D)); else if (m == 13) sat_pon(r, sat_de(S)); else if (m == 15) l = lum_de(S);
        lum_pon(r, l); memcpy(S, r, sizeof r);
    } else for (int i = 0; i < 3; i++) S[i] = mz_1(m, D[i], S[i]);
    uint32_t o = (uint32_t)a << 24; for (int i = 0; i < 3; i++) o |= (uint32_t)((S[i] * a + 127) / 255) << (16 - 8 * i);
    return o;
}
/* SOMA_1307_CRISTAL: lo que hay pintado en g. Lo que se sale de t (la ventana, o el trozo que se pinta) sale del borde: asi g empieza siempre en el mismo sitio de la caja y un trozo da los
 * mismos puntos que el total */
static int fondo_lee(const struct wzona *g, const struct wzona *t, uint32_t *A)
{
    const int w = g->x1 - g->x0, h = g->y1 - g->y0, x0 = wmax(g->x0, t->x0), x1 = wmin(g->x1, t->x1), y0 = wmax(g->y0, t->y0), y1 = wmin(g->y1, t->y1); if (x0 >= x1 || y0 >= y1) return 0;
    for (int y = y0; y < y1; y++) {
        uint32_t *f = A + (size_t)(y - g->y0) * (size_t)w; const int a = x0 - g->x0, b = x1 - g->x0; if (!fb_read_rect(x0, y, x1 - x0, 1, f + a)) return 0;
        for (int i = a; i < b; i++) f[i] |= 0xFF000000u;
        for (int i = 0; i < a; i++) f[i] = f[a];
        for (int i = b; i < w; i++) f[i] = f[b - 1];
    }
    for (int y = 0; y < y0 - g->y0; y++) memcpy(A + (size_t)y * (size_t)w, A + (size_t)(y0 - g->y0) * (size_t)w, (size_t)w * 4);
    for (int y = y1 - g->y0; y < h; y++) memcpy(A + (size_t)y * (size_t)w, A + (size_t)(y1 - 1 - g->y0) * (size_t)w, (size_t)w * 4);
    return 1;
}
/* ---------------------------------------------------------------- la caja con efectos */
static struct wbox *s_sin_ef;                                          /* la que ya se esta pintando para ellos */
static int hay_efecto(const struct wstyle *s) { return s->fil || s->bdf || s->rec || s->mas || s->mezcla; }
/* SOMA_1323: el cristal solo ve lo que tiene debajo: mas alla de su borde se repite, del reves, lo de dentro (como en Chrome). Antes un boton de cristal cogia el blanco del de al lado */
static int cristal_ref(int v, int a, int n) { int k = (v - a) % (2 * n); if (k < 0) k += 2 * n; return a + (k < n ? k : 2 * n - 1 - k); }
static void cristal_borde(uint32_t *A, const struct wzona *g, int x, int y, int bw, int bh)
{
    const int w = g->x1 - g->x0, h = g->y1 - g->y0, x0 = wclamp(x - g->x0, 0, w), x1 = wclamp(x + bw - g->x0, 0, w), y0 = wclamp(y - g->y0, 0, h), y1 = wclamp(y + bh - g->y0, 0, h);
    if (x0 >= x1 || y0 >= y1) return;
    if (x0 > 0 || x1 < w) for (int j = y0; j < y1; j++) {
        uint32_t *f = A + (size_t)j * (size_t)w;
        for (int i = 0; i < x0; i++) f[i] = f[wclamp(cristal_ref(g->x0 + i, x, bw) - g->x0, x0, x1 - 1)];
        for (int i = x1; i < w; i++) f[i] = f[wclamp(cristal_ref(g->x0 + i, x, bw) - g->x0, x0, x1 - 1)];
    }
    for (int j = 0; j < h; j++) if (j < y0 || j >= y1) memcpy(A + (size_t)j * (size_t)w, A + (size_t)wclamp(cristal_ref(g->y0 + j, y, bh) - g->y0, y0, y1 - 1) * (size_t)w, (size_t)w * 4u);
}
static void paint_efecto(struct wpt *P, struct wbox *b, int ox, int oy, int x, int y, int alpha, int a2, int depth)
{
    const struct wstyle *s = b->st; static uint8_t C[PF_MAX]; struct wpunt pt[PT_MAX]; int np = s->rec ? cl_puntos(s->rec, b, pt) : 0, par = s->rec && s->rec->tipo == CL_POLIGONO && s->rec->regla; if (s->rec && !np) return;
    if (s->bdf) P->L->con_bdf = 1;                                         /* SOMA_1113 */
    if (s->bdf && b->w > 0 && b->h > 0) {                                  /* lo de detras, solo donde esta la caja */
        struct wzona r = { x, y, x + b->w, y + b->h }; zona_corta(&r, P->cx0, P->cy0, P->cx1, P->cy1); int m = fil_margen(s->bdf); if (fb_firma && m > 16) m += 16; struct wzona g = { r.x0 - m, r.y0 - m, r.x1 + m, r.y1 + m }; struct wzona t = { P->tx0, P->ty0, P->tx1, P->ty1 }; if (fb_firma) zona_corta(&g, t.x0, t.y0, t.x1, t.y1); else zona_cuadra(&g, x, y);
        int w = g.x1 - g.x0, h = g.y1 - g.y0; uint32_t *A = r.x0 < r.x1 && r.y0 < r.y1 && w > 0 && h > 0 && w <= PF_MAX && h <= PF_MAX ? capa_buf(0, (size_t)w * (size_t)h) : 0;
        if (fb_firma) { clip_apply(P); struct wlay *L = P->L; if (s_capa_prof || L->nbdf >= 32 || L->marco) L->nbdf = 99; else if (r.x0 < r.x1 && r.y0 < r.y1) { int32_t *z = L->bdf[L->nbdf++]; z[0] = g.x0; z[1] = g.y0; z[2] = g.x1; z[3] = g.y1; z[4] = m; }
            int q[2] = { a2, np }; fb_firma_op(r.x0, r.y0, r.x1 - r.x0, r.y1 - r.y0, fb_firma_de(fb_firma_de(16, s->bdf, sizeof *s->bdf), q, sizeof q)); }      /* SOMA_1132 */
        else if (A && fondo_lee(&g, &t, A)) {
            cristal_borde(A, &g, x, y, b->w, b->h); filtra(A, w, h, s->bdf); struct wesq e; esq_pon(&e, s, b->w, b->h); clip_apply(P); int k = r.x1 - r.x0;
            for (int py = r.y0; py < r.y1; py++) {
                uint32_t *f = A + (size_t)(py - g.y0) * w + (r.x0 - g.x0); if (e.hay) { esq_fila(&e, py - y, r.x0 - x, r.x1 - x, C); for (int i = 0; i < k; i++) if (C[i] < 255) f[i] = pre_por(f[i], C[i]); }
                if (np) { cl_fila(pt, np, par, py - y, r.x0 - x, k, C); for (int i = 0; i < k; i++) if (C[i] < 255) f[i] = pre_por(f[i], C[i]); }
                fb_mezcla_pre(r.x0, py, f, k, (uint32_t)a2);
            }
        }
    }
    if (!(s->fil || s->rec || s->mas || s->mezcla)) { struct wbox *a = s_sin_ef; s_sin_ef = b; paint_box(P, b, ox, oy, alpha, depth); s_sin_ef = a; return; }
    struct wzona l = { x, y, x + b->w, y + b->h }; caja_zona(P->L, b, x, y, &l, 0); if (b->ln) zona_capas(P->L, b, x, y, P->vx, P->vy, &l);
    int mg = fil_margen(s->fil); if (s->rec) { int32_t q[4] = { INT32_MAX, INT32_MAX, INT32_MIN, INT32_MIN }; for (int i = 0; i < np; i++) { q[0] = wmin(q[0], pt[i].x); q[1] = wmin(q[1], pt[i].y); q[2] = wmax(q[2], pt[i].x); q[3] = wmax(q[3], pt[i].y); } struct wzona k = l; zona_corta(&k, x + (q[0] >> 8) - mg, y + (q[1] >> 8) - mg, x + (q[2] >> 8) + 1 + mg, y + (q[3] >> 8) + 1 + mg); l = k; }
    if (s->mas) zona_corta(&l, x, y, x + b->w, y + b->h);
    if (l.x0 >= l.x1 || l.y0 >= l.y1) return;
    struct wzona o = { l.x0 - mg, l.y0 - mg, l.x1 + mg, l.y1 + mg }, z; zona_corta(&o, P->cx0, P->cy0, P->cx1, P->cy1); if (o.x0 >= o.x1 || o.y0 >= o.y1) return;
    z.x0 = o.x0 - mg; z.y0 = o.y0 - mg; z.x1 = o.x1 + mg; z.y1 = o.y1 + mg; zona_corta(&z, l.x0 - mg, l.y0 - mg, l.x1 + mg, l.y1 + mg); if (mg) zona_cuadra(&z, x, y);
    int w = z.x1 - z.x0, h = z.y1 - z.y0, k = o.x1 - o.x0; if (w <= 0 || h <= 0 || w > PF_MAX || h > PF_MAX || (int64_t)w * h > 12000000) return;
    size_t n = (size_t)w * (size_t)h; uint32_t *N = capa_buf(0, n), *B = capa_buf(1, n); if (!N || !B) return;
    /* SOMA_1306_FIGURAS: con un filtro, un cambio dentro solo se nota a mg puntos: cada cuadro de fuera depende de los de dentro que tiene a esa distancia. Se apuntaba el efecto entero, y
     * un contador dentro de una tarjeta con sombra repintaba (y desenfocaba) la tarjeta entera en cada cuadro */
    static uint64_t *s_rj; static size_t s_rjn; int rc = 0, rf = 0, rcols = 0, rfil = 0, rj = 0; int32_t ry = 0;
    if (fb_firma && !s->mas && fb_firma_rejilla(0, 0, 0, 0, 0, 0, 0, &ry) && z.y0 + ry >= 0) {
        const int zx = z.x0 > 0 ? z.x0 : 0; rc = zx / FF_W; rf = (z.y0 + ry) / FF_H; rcols = (z.x1 - 1) / FF_W - rc + 1; rfil = (z.y1 + ry - 1) / FF_H - rf + 1; const size_t q = rcols > 0 && rfil > 0 ? (size_t)rcols * (size_t)rfil : 0;
        if (q > s_rjn) { if (s_rj) kfree(s_rj); s_rj = (uint64_t *)kmalloc(q * 8); s_rjn = s_rj ? q : 0; }
        if (q && s_rjn >= q) { memset(s_rj, 0, q * 8); rj = fb_firma_rejilla(s_rj, rc, rf, rcols, rfil, z.x0, z.y0, 0); }
    }
    struct wbox *a0 = s_sin_ef; s_sin_ef = b; int ok = capa_pinta(P, b, ox, oy, depth, N, &z, 0xFF000000u);
    if (fb_firma) {                                                      /* SOMA_1132_FIRMA */
        s_sin_ef = a0; if (!ok) return;
        if (rj) {
            int q[6] = { x, y + ry, par, s->mezcla, a2, mg }; uint64_t f = fb_firma_de(0x1306, q, sizeof q); if (np) f = fb_firma_de(f, pt, (size_t)np * sizeof pt[0]);
            if (s->fil) f = fb_firma_de(f, s->fil, sizeof *s->fil);
            const int m = mg ? mg + 16 : 0; clip_apply(P);                /* 16: el desenfoque trabaja por bloques */
            for (int F = (o.y0 + ry) / FF_H; F <= (o.y1 + ry - 1) / FF_H; F++) for (int C = wmax(o.x0, 0) / FF_W; C <= (o.x1 - 1) / FF_W; C++) {
                const int X = C * FF_W, Y = F * FF_H, c0 = wmax((X - m) / FF_W, rc), c1 = wmin((X + FF_W - 1 + m) / FF_W, rc + rcols - 1), f0 = wmax((Y - m) / FF_H, rf), f1 = wmin((Y + FF_H - 1 + m) / FF_H, rf + rfil - 1); uint64_t h = f; int hay = 0;
                for (int i = f0; i <= f1; i++) for (int j = c0; j <= c1; j++) { const uint64_t v = s_rj[(size_t)(i - rf) * (size_t)rcols + (size_t)(j - rc)]; hay |= v != 0; h = (h ^ v) * 0x9E3779B97F4A7C15ull; h ^= h >> 32; }
                if (!hay) continue;                                       /* no hay nada pintado cerca */
                const int x0 = wmax(X, o.x0), y0 = wmax(Y - ry, o.y0), x1 = wmin(X + FF_W, o.x1), y1 = wmin(Y - ry + FF_H, o.y1); fb_firma_op(x0, y0, x1 - x0, y1 - y0, h);
            }
            return;
        }
        int q[6] = { z.x0 - x, z.y0 - y, par, s->mezcla, a2, s->mk_op }; uint64_t f = fb_firma_de(fb_firma_grupo(), q, sizeof q); if (np) f = fb_firma_de(f, pt, (size_t)np * sizeof pt[0]);
        if (s->fil) f = fb_firma_de(f, s->fil, sizeof *s->fil);
        if (s->mas) for (int i = (int)s->mas->n - 1; i >= 0; i--) {
            if (!s->mas->c[i].tipo || !fb_capa_mete(N, (uint32_t)w, (uint32_t)h)) continue;
            struct wpt Q = *P; Q.cx0 = 0; Q.cy0 = 0; Q.cx1 = w; Q.cy1 = h; Q.tx0 = Q.ty0 = 0; Q.tx1 = w; Q.ty1 = h; Q.vx -= z.x0; Q.vy -= z.y0; clip_apply(&Q); s_capa_prof++;
            fondo_capa(&Q, b, &s->mas->c[i], x - z.x0, y - z.y0, b->w, b->h, 255); s_capa_prof--; fb_capa_saca(); f = f * 31 + fb_firma_grupo(); }
        clip_apply(P); fb_firma_op(o.x0, o.y0, o.x1 - o.x0, o.y1 - o.y0, f); return;
    } s_sin_ef = b; ok = ok && capa_pinta(P, b, ox, oy, depth, B, &z, 0xFFFFFFFFu); s_sin_ef = a0; if (!ok) return;
    for (size_t i = 0; i < n; i++) { int a = 255 - ((int)((B[i] >> 8) & 255) - (int)((N[i] >> 8) & 255)); if (a < 0) a = 0; if (a > 255) a = 255; N[i] = a ? (N[i] & 0xFFFFFF) | (uint32_t)a << 24 : 0; }
    filtra(N, w, h, s->fil);
    uint8_t *M = s->mas ? (uint8_t *)kmalloc(n) : 0; if (M) mascara(P, b, x, y, &z, M);
    clip_apply(P);
    for (int py = o.y0; py < o.y1; py++) {
        uint32_t *f = N + (size_t)(py - z.y0) * w + (o.x0 - z.x0);
        if (np) { cl_fila(pt, np, par, py - y, o.x0 - x, k, C); for (int i = 0; i < k; i++) if (C[i] < 255) f[i] = pre_por(f[i], C[i]); }
        if (M) { const uint8_t *q = M + (size_t)(py - z.y0) * w + (o.x0 - z.x0); for (int i = 0; i < k; i++) if (q[i] < 255) f[i] = pre_por(f[i], q[i]); }
        if (s->mezcla) { if (fb_read_rect(o.x0, py, k, 1, B)) for (int i = 0; i < k; i++) if (!ais_nada(o.x0 + i, py, B[i])) f[i] = mezcla_px(s->mezcla, B[i], f[i]); }
        fb_mezcla_pre(o.x0, py, f, k, (uint32_t)a2);
    }
    if (M) kfree(M);
}
/* ---------------------------------------------------------------- text-shadow de un trozo de texto */
static void sombra_texto(struct wpt *P, const struct wstyle *s, const struct wfrag *f, int x, int by, int alpha)
{
    for (int i = (int)s->tsom->n - 1; i >= 0; i--) {
        const struct wsombra *q = &s->tsom->s[i]; int sx = x + q->x, sy = by + q->y, a = (int)((q->c >> 24) * (uint32_t)alpha / 255), m = q->b ? q->b * 3 / 2 + 2 : 0; if (!a) continue;
        if (!m) { wf_draw(sx, sy, f->txt, f->len, s->font_px, q->c & 0xFFFFFF, fontfl(s), a); continue; }
        struct wzona o = { sx - m - 2, sy - f->asc - m, sx + f->w + m + 4, sy + f->dsc + m }, z; zona_corta(&o, P->cx0, P->cy0, P->cx1, P->cy1); if (o.x0 >= o.x1 || o.y0 >= o.y1) continue;
        z.x0 = o.x0 - m; z.y0 = o.y0 - m; z.x1 = o.x1 + m; z.y1 = o.y1 + m; zona_corta(&z, sx - m - 2, sy - f->asc - m, sx + f->w + m + 4, sy + f->dsc + m); zona_cuadra(&z, sx, sy);
        int w = z.x1 - z.x0, h = z.y1 - z.y0; if (w > PF_MAX || h > PF_MAX || (int64_t)w * h > 4000000) continue;
        size_t n = (size_t)w * (size_t)h; s_capa_prof++; uint32_t *N = capa_buf(0, n); s_capa_prof--; if (!N || !fb_capa_mete(N, (uint32_t)w, (uint32_t)h)) continue;
        if (!fb_firma) memset(N, 0, n * 4u);
        struct wpt Q = *P; Q.cx0 = 0; Q.cy0 = 0; Q.cx1 = w; Q.cy1 = h; clip_apply(&Q); wf_draw(sx - z.x0, sy - z.y0, f->txt, f->len, s->font_px, 0xFFFFFF, fontfl(s), 255); fb_capa_saca(); clip_apply(P);
        if (fb_firma) { fb_firma_op(o.x0, o.y0, o.x1 - o.x0, o.y1 - o.y0, fb_firma_grupo() + ((uint64_t)(uint32_t)q->b << 40 | (uint64_t)(uint32_t)a << 24 | (q->c & 0xFFFFFF)) * 0x9E3779B97F4A7C15ull); continue; }      /* SOMA_1132 */
        uint32_t c = premul((q->c & 0xFFFFFF) | (uint32_t)a << 24); for (size_t j = 0; j < n; j++) { uint32_t v = (N[j] >> 8) & 255; N[j] = v * 0x01010101u; }
        desenfoca(N, w, h, q->b * 8);
        for (int py = o.y0; py < o.y1; py++) { uint32_t *r = N + (size_t)(py - z.y0) * w + (o.x0 - z.x0); for (int j = 0; j < o.x1 - o.x0; j++) r[j] = pre_por(c, r[j] >> 24); fb_mezcla_pre(o.x0, py, r, o.x1 - o.x0, 255); }
    }
}
