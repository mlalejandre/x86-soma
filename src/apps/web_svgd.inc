/* SOMA_979_SVG: lo que pide la pagina a los <svg> que lleva dentro (web_svg.h). Incluido en web_svg.inc. */
struct svg *svgd_abre(int nodos, int atributos, void *ud)
{
    struct svg *S = (struct svg *)kmalloc(sizeof *S); if (!S) return 0;
    memset(S, 0, sizeof *S); S->ncap = nodos + 1; S->acap = atributos + 1; S->ud = ud; S->hit = S->hit_de = -1;
    S->nd = (struct snode *)kmalloc((size_t)S->ncap * sizeof(struct snode)); S->at = (struct sattr *)kmalloc((size_t)S->acap * sizeof(struct sattr));
    if (!S->nd || !S->at) { sv_suelta(S); return 0; }
    return S;
}
static int sd_crece(struct svg *S)
{
    if (S->nn < S->ncap) return 1;
    int c = S->ncap * 2 + 16; struct snode *q = c > 600000 ? 0 : (struct snode *)kmalloc((size_t)c * sizeof *q); if (!q) return 0;
    memcpy(q, S->nd, (size_t)S->nn * sizeof *q); kfree(S->nd); S->nd = q; S->ncap = c; return 1;
}
static const char *sd_sin_prefijo(const char *k) { const char *r = k; for (const char *p = k; *p; p++) if (*p == ':') r = p + 1; return r; }
int svgd_nodo(struct svg *S, int pa, const char *nombre, const void *dom) { return sd_crece(S) ? sv_nodo(S, pa, sd_sin_prefijo(nombre), dom) : -1; }
/* SOMA_1340: apunta el id del nodo i. Sin memoria, cids = -1 y se busca de uno en uno. Con dos iguales vale el primero */
static void sd_id(struct svg *S, int i)
{
    if (S->cids < 0) return;
    if (S->nids * 2 >= S->cids) {
        int c = S->cids ? S->cids * 2 : 64; int32_t *t = (int32_t *)kmalloc((size_t)c * sizeof *t), *v = S->ids; if (!t) { if (v) kfree(v); S->ids = 0; S->cids = -1; return; }
        memset(t, 255, (size_t)c * sizeof *t);
        for (int k = 0; k < S->cids; k++) if (v[k] >= 0) { const char *q = sv_attr(S, v[k], "id"); uint32_t h = sv_id_h(q, (int)sv_strlen(q)) & (uint32_t)(c - 1); while (t[h] >= 0) h = (h + 1) & (uint32_t)(c - 1); t[h] = v[k]; }
        if (v) kfree(v);
        S->ids = t; S->cids = c;
    }
    const char *q = sv_attr(S, i, "id"); if (!q) return;
    int l = (int)sv_strlen(q); uint32_t m = (uint32_t)S->cids - 1, h = sv_id_h(q, l) & m; for (; S->ids[h] >= 0; h = (h + 1) & m) if (sv_id_es(S, S->ids[h], q, l)) return;
    S->ids[h] = i; S->nids++;
}
void svgd_atr(struct svg *S, const char *k, const char *v)
{
    if (!S->nn) return;
    if (S->na >= S->acap) { int c = S->acap * 2 + 16; struct sattr *q = c > 3000000 ? 0 : (struct sattr *)kmalloc((size_t)c * sizeof *q); if (!q) return; memcpy(q, S->at, (size_t)S->na * sizeof *q); kfree(S->at); S->at = q; S->acap = c; }
    S->at[S->na].k = (char *)(uintptr_t)sd_sin_prefijo(k); S->at[S->na].v = (char *)(uintptr_t)(v ? v : ""); S->na++; S->nd[S->nn - 1].nat++;
    if (v && *v && sv_eq(S->at[S->na - 1].k, "id")) sd_id(S, S->nn - 1);
}
void svgd_texto(struct svg *S, int pa, const char *t, uint32_t n, const void *dom) { if (sd_crece(S)) sv_hijo_texto(S, pa, t, (int)n, dom); }
int svgd_busca(const struct svg *S, const char *id, uint32_t n) { return sv_find_id(S, id, (int)n); }
int svgd_cuantos(const struct svg *S) { return S->nn; }
const void *svgd_dom(const struct svg *S, int n) { return n >= 0 && n < S->nn ? S->nd[n].dom : 0; }
void svgd_cierra(struct svg *S) { if (S) sv_suelta(S); }
static struct smat sd_m(const int64_t m[6]) { struct smat r = { m[0], m[1], m[2], m[3], m[4], m[5] }; return r; }
void svgd_vista(struct svg *S, int w, int h, int64_t m[6], int64_t v[2])
{
    struct smat t = sv_encaja(sv_attr(S, 0, "viewBox"), sv_attr(S, 0, "preserveAspectRatio"), FXI(w), FXI(h), &v[0], &v[1]);
    m[0] = t.a; m[1] = t.b; m[2] = t.c; m[3] = t.d; m[4] = t.e; m[5] = t.f;
}
int svgd_pinta(struct svg *S, uint32_t *px, int W, int H, int ox, int oy, const int64_t m[6], const int64_t v[2], uint32_t color) { const int32_t z[4] = { 0, 0, W, H }; return svgd_pinta_zona(S, px, W, H, ox, oy, m, v, color, z); }
/* SOMA_1306_FIGURAS: lo que se pintaria, sin pintarlo. 0 = hay algo que no se sabe acotar. La lista, para kfree */
int svgd_apunta(struct svg *S, int W, int H, int ox, int oy, const int64_t m[6], const int64_t v[2], uint32_t color, struct svgd_dib **d, int *n)
{
    struct slista L; memset(&L, 0, sizeof L); struct smat t = sd_m(m); t.e -= FXI(ox); t.f -= FXI(oy); S->px = 0; S->W = W; S->H = H; S->cx0 = S->cy0 = 0; S->cx1 = W; S->cy1 = H; S->fail = 0; S->nodes_drawn = 0; S->modo = 0; S->capas = 0; S->lis = &L;
    struct sstyle st; sv_raiz(S, 0, color, v[0], v[1], &st); st.opacity = FX1; sv_children(S, 0, t, &st, 0, v[0], v[1]); S->lis = 0;
    if (L.raro || S->fail) { if (L.v) kfree(L.v); *d = 0; *n = 0; return 0; }
    *d = L.v; *n = L.n; return 1;
}
/* solo lo que cae en z (x0, y0, x1, y1); lo demas de px no se toca */
int svgd_pinta_zona(struct svg *S, uint32_t *px, int W, int H, int ox, int oy, const int64_t m[6], const int64_t v[2], uint32_t color, const int32_t z[4])
{
    struct smat t = sd_m(m); t.e -= FXI(ox); t.f -= FXI(oy); S->px = px; S->W = W; S->H = H; S->cx0 = z[0]; S->cy0 = z[1]; S->cx1 = z[2]; S->cy1 = z[3]; S->fail = 0; S->nodes_drawn = 0; S->modo = 0; S->capas = 0;
    S->part = (int32_t *)kmalloc((size_t)(W + 2) * 4); S->diff = (int32_t *)kmalloc((size_t)(W + 2) * 4); int r = S->part && S->diff;
    if (r) { memset(S->part, 0, (size_t)(W + 2) * 4); memset(S->diff, 0, (size_t)(W + 2) * 4); struct sstyle st; sv_raiz(S, 0, color, v[0], v[1], &st); st.opacity = FX1; sv_children(S, 0, t, &st, 0, v[0], v[1]); }
    if (S->part) kfree(S->part);
    if (S->diff) kfree(S->diff);
    S->part = S->diff = 0; S->px = 0; return r;
}
int svgd_toca(struct svg *S, const int64_t m[6], const int64_t v[2], int64_t x, int64_t y)
{
    struct sstyle st; sv_raiz(S, 0, 0, v[0], v[1], &st); S->modo = 1; S->hit = S->hit_de = -1; S->hx = sv_dev(x); S->hy = sv_dev(y); S->fail = 0; S->nodes_drawn = 0; S->ne = 0; S->cx0 = S->cy0 = 0; S->cx1 = S->cy1 = 0;
    sv_children(S, 0, sd_m(m), &st, 0, v[0], v[1]); S->modo = 0; return S->hit;
}
int svgd_mide(struct svg *S, int n, const int64_t v[2], int64_t c[4])
{
    S->fail = 0; S->nodes_drawn = 0; S->hit_de = -1; if (n) return sv_mide(S, n, v[0], v[1], c);
    struct smat m = { FX1, 0, 0, FX1, 0, 0 }; struct sstyle st; sv_raiz(S, 0, 0, v[0], v[1], &st); S->modo = 2; S->hayq = 0; S->qx0 = S->qy0 = (fx)1 << 60; S->qx1 = S->qy1 = -((fx)1 << 60);
    sv_children(S, 0, m, &st, 1, v[0], v[1]); S->modo = 0; c[0] = S->qx0; c[1] = S->qy0; c[2] = S->qx1; c[3] = S->qy1; return S->hayq;
}
void svgd_matriz(struct svg *S, int n, const int64_t v[2], int64_t o[6])
{
    int ch[64], k = 0; for (int q = n; q > 0 && k < 64; q = S->nd[q].parent) ch[k++] = q;
    struct smat m = { FX1, 0, 0, FX1, 0, 0 }; fx w = v[0], h = v[1];
    while (k-- > 0) {
        int q = ch[k]; m = sv_mat_nodo(S, q, m, w, h);
        if (sv_eq(S->nd[q].name, "svg")) { fx aw = sv_alen(S, q, "width", w, w), ah = sv_alen(S, q, "height", h, h), bw, bh; struct smat t = { FX1, 0, 0, FX1, sv_alen(S, q, "x", w, 0), sv_alen(S, q, "y", h, 0) }; m = sm_mul(m, sm_mul(t, sv_encaja(sv_attr(S, q, "viewBox"), sv_attr(S, q, "preserveAspectRatio"), aw, ah, &bw, &bh))); w = bw; h = bh; }
    }
    o[0] = m.a; o[1] = m.b; o[2] = m.c; o[3] = m.d; o[4] = m.e; o[5] = m.f;
}
int64_t svgd_largo(struct svg *S, int n, const int64_t v[2], int64_t en, int64_t p[2])
{
    S->fail = 0; S->modo = 0; if (!sv_figura(S, n, FXI(8), v[0], v[1])) return -1;
    fx t = sv_largo(S), a = 0; if (!p) return t;
    p[0] = S->np ? S->pts[0] : 0; p[1] = S->np ? S->pts[1] : 0; if (en > t) en = t;
    for (int s = 0; s < S->nsub; s++) { const struct ssub *U = &S->sub[s]; for (int i = 1; i < U->n + (U->closed ? 1 : 0); i++) {
        const fx *x = S->pts + (U->start + i - 1) * 2, *y = S->pts + (U->start + i % U->n) * 2; fx L = sv_dist(x, y); if (a + L >= en && L > 0) { fx k = fxdiv(en - a, L); if (k < 0) k = 0; p[0] = x[0] + fxmul(y[0] - x[0], k); p[1] = x[1] + fxmul(y[1] - x[1], k); return t; } a += L; p[0] = y[0]; p[1] = y[1]; } }
    return t;
}
int svgd_letras(struct svg *S, int n, const int64_t v[2], int desde, int cuantas, int64_t r[6])
{
    int raiz = n; while (raiz > 0 && !sv_eq(S->nd[raiz].name, "text")) raiz = S->nd[raiz].parent;
    if (raiz <= 0) return 0;
    struct sstyle st; sv_raiz(S, 0, 0, v[0], v[1], &st); { int ch[64], k = 0; for (int q = raiz; q > 0 && k < 64; q = S->nd[q].parent) ch[k++] = q; while (k-- > 0) sv_estilo(S, ch[k], &st, v[0], v[1]); }
    struct stexto T; S->fail = 0; S->modo = 0; sv_coloca(S, raiz, &st, v[0], v[1], &T); int c = 0; memset(r, 0, 6 * sizeof *r);
    for (int i = 0; i < T.n; i++) {
        const struct strozo *Z = &T.z[i]; int q = Z->nodo; while (q > 0 && q != n) q = S->nd[q].parent;
        if (q != n) continue;
        fx x = Z->x; for (int j = 0; j < Z->n;) {
            int k = j + 1; while (k < Z->n && (Z->t[k] & 0xC0) == 0x80) k++;
            fx w = sv_ancho(&Z->st, Z->t + j, k - j); if (c >= desde && c < desde + cuantas) { if (c == desde) { r[1] = x; r[2] = Z->y; } r[0] += w; r[3] = x + w; r[4] = Z->y; r[5] = Z->st.fs; }
            x += w; c++; j = k;
        }
    }
    if (T.z) kfree(T.z);
    return c;
}
int64_t svgd_medida(struct svg *S, int n, const char *nom, int64_t rel, int64_t def) { return sv_alen(S, n, nom, rel, def); }
int svgd_dentro(struct svg *S, int n, const int64_t v[2], int64_t x, int64_t y, int trazo)
{
    struct sstyle st; sv_raiz(S, 0, 0, v[0], v[1], &st); { int ch[64], k = 0; for (int q = n; q > 0 && k < 64; q = S->nd[q].parent) ch[k++] = q; while (k-- > 0) sv_estilo(S, ch[k], &st, v[0], v[1]); }
    S->fail = 0; S->modo = 1; S->ne = 0; if (!sv_figura(S, n, FXI(4), v[0], v[1])) { S->modo = 0; return 0; }
    struct smat m = { FXI(8), 0, 0, FXI(8), 0, 0 }; S->hx = sv_dev(x * 8); S->hy = sv_dev(y * 8); if (trazo) sv_stroke_edges(S, &m, &st, st.sw); else sv_fill_edges(S, &m);
    int r = sv_dentro(S, trazo ? 0 : st.evenodd); S->modo = 0; return r;
}
