/* SOMA_998_REMATES (incluido en web_layout.c): pintar un border-image: la imagen (o el degradado) en nueve trozos: las esquinas, a su sitio; los lados,
 * estirados o repetidos; el centro, solo con fill */
static int32_t s_bx[PF_MAX]; static uint32_t s_bo[PF_MAX];
/* de donde sale (en 1/256 de pixel) el punto d de un lado de largo L: -1 = de ninguno. ca, cb: corte en la imagen de largo S; a, b: lo que ocupan en la caja; esc: de imagen a caja, Q16, para repetir */
static int32_t bi_mapa(int d, int L, int a, int b, int S, int ca, int cb, int rep, int64_t esc)
{
    if (d < a) return a ? (int32_t)((((int64_t)d * 2 + 1) * ca * 128) / a) : -1;
    if (d >= L - b) return b ? (int32_t)((int64_t)(S - cb) * 256 + (((int64_t)(d - (L - b)) * 2 + 1) * cb * 128) / b) : -1;
    int m = L - a - b, s = S - ca - cb; if (m <= 0 || s <= 0) return -1;
    int64_t x = d - a, t; if (!rep) return (int32_t)((int64_t)ca * 256 + ((x * 2 + 1) * s * 128) / m);
    t = s * esc >> 16; if (t < 1) t = 1;                                 /* lo que ocupa una repeticion */
    if (rep == 2) { int64_t k = (m + t / 2) / t; if (k < 1) k = 1; x = x * k % m; return (int32_t)((int64_t)ca * 256 + ((x * 2 + 1) * s * 128) / m); }
    if (rep == 3) { int64_t k = m / t; if (k < 1) return -1; int64_t h = (m - k * t) / (k + 1), y = x - h; if (y < 0) return -1; y %= t + h; if (y >= t) return -1; return (int32_t)((int64_t)ca * 256 + ((y * 2 + 1) * s * 128) / t); }
    x -= (m - t) / 2; x %= t; if (x < 0) x += t; return (int32_t)((int64_t)ca * 256 + ((x * 2 + 1) * s * 128) / t);
}
static int bi_largo(const struct wlen *l, int num, int pct) { return l->kind == LK_NONE ? (int)((int64_t)l->px * num / 100) : l->kind == LK_AUTO ? -1 : l->px + (int)((int64_t)pct * l->pct / 10000); }
static uint32_t bi_punto(const struct wimginfo *ii, int pw, int ph, int64_t x, int64_t y)      /* en 1/256 de los pixeles guardados, suavizado; premultiplicado */
{
    x -= 128; y -= 128; int ix = (int)(x >> 8), iy = (int)(y >> 8); uint32_t u = (uint32_t)x & 255, v = (uint32_t)y & 255, c[4];
    for (int k = 0; k < 4; k++) { int a = wmin(wmax(ix + (k & 1), 0), pw - 1), b = wmin(wmax(iy + (k >> 1), 0), ph - 1); uint32_t p = ii->px[(size_t)b * (size_t)pw + (size_t)a]; c[k] = premul(ii->has_alpha ? p : p | 0xFF000000u); }
    return pre_mez(pre_mez(c[0], c[1], u), pre_mez(c[2], c[3], u), v);
}
static int borde_img(struct wpt *P, const struct wbox *b, int x, int y, int w, int h, const int g[4], int alpha)      /* 0 = no se puede (todavia): el borde de siempre */
{
    const struct wbimg *B = b->st->bim; const struct wfcapa *f = &B->f->c[0]; struct wimginfo ii; struct wgrad G; int fu[4], co[4], an[4];
    for (int i = 0; i < 4; i++) fu[i] = wmax(0, bi_largo(&B->fuera[i], g[i], 0));
    x -= fu[3]; y -= fu[0]; w += fu[1] + fu[3]; h += fu[0] + fu[2]; if (w <= 0 || h <= 0) return 1;
    int sw = w, sh = h; if (f->tipo == WF_URL) { if (!img_info(P->L, f->url, &ii) || ii.state != 2 || ii.w <= 0 || ii.h <= 0 || !ii.px) return 0; sw = ii.w; sh = ii.h; if (ii.ratio_only) { sw = w; sh = h; } }
    else { memset(&G, 0, sizeof G); if (w > PF_MAX || !grad_prep(&G, f, w, h)) return 0; }
    for (int i = 0; i < 4; i++) { int S = i & 1 ? sw : sh; co[i] = wmin(S, wmax(0, bi_largo(&B->corte[i], 1, S))); an[i] = bi_largo(&B->ancho[i], g[i], i & 1 ? w : h); if (an[i] < 0) an[i] = co[i]; }
    if (an[1] + an[3] > w && an[1] + an[3] > 0) { int64_t k = ((int64_t)w << 16) / (an[1] + an[3]); for (int i = 0; i < 4; i++) an[i] = (int)(an[i] * k >> 16); }
    if (an[0] + an[2] > h && an[0] + an[2] > 0) { int64_t k = ((int64_t)h << 16) / (an[0] + an[2]); for (int i = 0; i < 4; i++) an[i] = (int)(an[i] * k >> 16); }
    int x0 = wmax(x, P->cx0), x1 = wmin(x + w, P->cx1), y0 = wmax(y, P->cy0), y1 = wmin(y + h, P->cy1); if (x1 - x0 > PF_MAX) x1 = x0 + PF_MAX;
    if (x0 >= x1 || y0 >= y1) return 1;
    int64_t ex = co[0] ? ((int64_t)an[0] << 16) / co[0] : co[2] ? ((int64_t)an[2] << 16) / co[2] : 65536, ey = co[3] ? ((int64_t)an[3] << 16) / co[3] : co[1] ? ((int64_t)an[1] << 16) / co[1] : 65536;
    for (int i = x0; i < x1; i++) s_bx[i - x0] = bi_mapa(i - x, w, an[3], an[1], sw, co[3], co[1], B->rep[0], ex);
    clip_apply(P); int pw = 0, ph = 0; if (f->tipo == WF_URL) { pw = ii.pw ? ii.pw : ii.w; ph = ii.ph ? ii.ph : ii.h; }
    for (int py = y0; py < y1; py++) {
        int32_t sy = bi_mapa(py - y, h, an[0], an[2], sh, co[0], co[2], B->rep[1], ey); int medio = py - y >= an[0] && py - y < h - an[2]; if (sy < 0) continue;
        if (f->tipo != WF_URL) grad_fila(&G, wmin(sy >> 8, h - 1), 0, w, s_pf);
        for (int i = x0; i < x1; i++) {
            int32_t sx = s_bx[i - x0]; int dx = i - x; if (sx < 0 || (medio && !B->lleno && dx >= an[3] && dx < w - an[1])) { s_bo[i - x0] = 0; continue; }
            s_bo[i - x0] = f->tipo != WF_URL ? s_pf[wmin(sx >> 8, w - 1)] : bi_punto(&ii, pw, ph, (int64_t)sx * pw / sw, (int64_t)sy * ph / sh);
        }
        fb_mezcla_pre(x0, py, s_bo, x1 - x0, (uint32_t)alpha);
    }
    return 1;
}
