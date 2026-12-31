/* SOMA_979_SVG: pintar un SVG: trazos (uniones, rayas), textos, recortes, mascaras, dibujos repetidos, puntas de flecha e imagenes. Tambien, con
 * el mismo recorrido, buscar que hay en un punto (modo 1) y medir (modo 2). Incluido en web_svg.inc. */
/* ---------------- trazo ---------------- */
/* un poligono, siempre en el mismo sentido que los tramos del trazo */
static void sv_poli(struct svg *S, const int32_t *p, int n)
{
    int64_t a = 0; for (int i = 0; i < n; i++) { int j = (i + 1) % n; a += (int64_t)p[i * 2] * p[j * 2 + 1] - (int64_t)p[j * 2] * p[i * 2 + 1]; }
    for (int i = 0; i < n; i++) { int j = (i + 1) % n; if (a >= 0) sv_edge(S, p[i * 2], p[i * 2 + 1], p[j * 2], p[j * 2 + 1]); else sv_edge(S, p[j * 2], p[j * 2 + 1], p[i * 2], p[i * 2 + 1]); }
}
/* la union de dos tramos en (x, y); (ux, uy) y (vx, vy): sus direcciones, 16.16. join: 0 en punta, 1 redonda, 2 cortada */
static void sv_union(struct svg *S, int32_t x, int32_t y, fx ux, fx uy, fx vx, fx vy, int32_t hw, int join, fx miter, int curva)
{
    if (join == 1 && !curva) { sv_disc(S, x, y, hw); return; }
    if (curva) join = 0;
    fx cr = fxmul(ux, vy) - fxmul(uy, vx), co = fxmul(ux, vx) + fxmul(uy, vy); if (cr > -200 && cr < 200 && co > 0) return;
    int g = cr > 0 ? -1 : 1;                                            /* el lado de fuera */
    int32_t p[8] = { x, y, x + (int32_t)(-uy * g * hw / FX1), y + (int32_t)(ux * g * hw / FX1), 0, 0, x + (int32_t)(-vy * g * hw / FX1), y + (int32_t)(vx * g * hw / FX1) };
    fx c2 = (FX1 + co) / 2, inv = c2 > 60 ? fxdiv(FX1, c2) : (fx)1 << 40;      /* 1 / cos^2 de medio giro = (largo de la punta)^2 */
    if (join == 0 && inv <= fxmul(miter, miter)) { fx mx = (-uy - vy) * g / 2, my = (ux + vx) * g / 2; p[4] = x + (int32_t)(fxmul(mx, inv) * hw / FX1); p[5] = y + (int32_t)(fxmul(my, inv) * hw / FX1); sv_poli(S, p, 4); }
    else { p[4] = p[6]; p[5] = p[7]; sv_poli(S, p, 3); }
}
/* SOMA_1306_FIGURAS: que pinta cada figura y donde. Al cambiar algo en un <svg> (una aguja, un anillo, una barra) se dibujaba entero en cada cuadro; ahora se apunta todo lo que se va a
 * pintar (los bordes ya colocados, y la pintura), se compara con lo de la vez anterior y se dibuja solo la parte en la que hay algo distinto. Con capas (mascaras, recortes, grupos con
 * opacidad) o imagenes no se intenta (raro) */
struct slista { struct svgd_dib *v; int n, cap, raro; };
#define SL(h, x) ((h) = ((h) ^ (uint64_t)(x)) * 0xFF51AFD7ED558CCDull, (h) ^= (h) >> 32)
static void sl_pon(struct svg *S, uint64_t h, int64_t x0, int64_t y0, int64_t x1, int64_t y1)
{
    struct slista *L = S->lis; if (L->raro) return;
    if (L->n == L->cap) { int c = L->cap ? L->cap * 2 : 64; struct svgd_dib *v = c > 60000 ? 0 : (struct svgd_dib *)kmalloc((size_t)c * sizeof *v); if (!v) { L->raro = 1; return; } if (L->n) memcpy(v, L->v, (size_t)L->n * sizeof *v); if (L->v) kfree(L->v); L->v = v; L->cap = c; }
#define SLR(v) (int32_t)((v) < -100000 ? -100000 : (v) > 100000 ? 100000 : (v))
    struct svgd_dib *d = &L->v[L->n++]; d->h = h; d->x0 = SLR(x0); d->y0 = SLR(y0); d->x1 = SLR(x1); d->y1 = SLR(y1);
}
/* donde caen los bordes acumulados, en pixeles */
static int sl_caja(const struct svg *S, int32_t c[4])
{
    if (!S->ne) return 0;
    int32_t x0 = 0x7FFFFFFF, y0 = x0, x1 = -x0, y1 = -x0;
    for (int i = 0; i < S->ne; i++) { const struct sedge *e = &S->ed[i]; const int32_t a = e->x0 < e->x1 ? e->x0 : e->x1, b = e->x0 < e->x1 ? e->x1 : e->x0; if (a < x0) x0 = a; if (b > x1) x1 = b; if (e->y0 < y0) y0 = e->y0; if (e->y1 > y1) y1 = e->y1; }
    c[0] = (x0 >> 8) - 1; c[1] = (y0 >> 8) - 1; c[2] = (x1 >> 8) + 2; c[3] = (y1 >> 8) + 2; return 1;
}
static uint64_t sl_pintura(uint64_t h, const struct spaint *P, const struct sgrad *G, fx op)
{
    SL(h, op); if (!G) { SL(h, (uint64_t)P->rgb << 32 | (uint32_t)P->alpha); return h; }
    SL(h, (uint64_t)(uint32_t)G->spread << 32 | (uint32_t)(G->radial * 64 + G->ns)); SL(h, G->x1); SL(h, G->y1); SL(h, G->x2); SL(h, G->y2); SL(h, G->r); SL(h, G->len2);
    SL(h, G->inv.a); SL(h, G->inv.b); SL(h, G->inv.c); SL(h, G->inv.d); SL(h, G->inv.e); SL(h, G->inv.f);
    if (G->px) { SL(h, (uint64_t)(uint32_t)G->tw << 32 | (uint32_t)G->th); SL(h, G->pw); SL(h, G->ph); for (size_t i = 0, k = (size_t)G->tw * (size_t)G->th; i < k; i++) SL(h, G->px[i]); }
    else for (int i = 0; i < G->ns; i++) { SL(h, G->st[i].off); SL(h, G->st[i].argb); }
    return h;
}
static fx sv_res(const struct smat *m) { fx det = fxmul(m->a, m->d) - fxmul(m->b, m->c); if (det < 0) det = -det; return fxsqrt(det); }
static void sv_stroke_edges(struct svg *S, const struct smat *m, const struct sstyle *st, fx sw)
{
    fx sc = st->noesc ? FX1 : sv_res(m); int cap = st->cap; int32_t hw = sv_dev(fxmul(sw, sc)) / 2; if (hw < 64 && !S->modo) hw = 64;      /* minimo medio pixel de ancho */
    for (int s = 0; s < S->nsub; s++) {
        const struct ssub *U = &S->sub[s]; int cnt = U->n + (U->closed ? 1 : 0); if (U->n < 1) continue;
        int32_t px = 0, py = 0, x0 = 0, y0 = 0; fx ux = 0, uy = 0, ix = 0, iy = 0; int drew = 0, crv = 0;
        for (int i = 0; i < cnt; i++) {
            int idx = U->start + (i % U->n); int32_t x, y; sv_xf(m, S->pts[idx * 2], S->pts[idx * 2 + 1], &x, &y);
            if (i > 0 && (x != px || y != py)) {
                int64_t dx = x - px, dy = y - py; int64_t len = (int64_t)sv_isqrt((uint64_t)(dx * dx + dy * dy)); if (len < 1) len = 1;
                fx vx = dx * FX1 / len, vy = dy * FX1 / len;
                int32_t nx = (int32_t)(dy * hw / len), ny = (int32_t)(-dx * hw / len), ax = px, ay = py, bx = x, by = y;
                if (cap == 2 && !U->closed) { int32_t ex = (int32_t)(dx * hw / len), ey = (int32_t)(dy * hw / len); if (!drew) { ax -= ex; ay -= ey; } if (i == cnt - 1) { bx += ex; by += ey; } }
                sv_edge(S, ax + nx, ay + ny, bx + nx, by + ny); sv_edge(S, bx + nx, by + ny, bx - nx, by - ny); sv_edge(S, bx - nx, by - ny, ax - nx, ay - ny); sv_edge(S, ax - nx, ay - ny, ax + nx, ay + ny);
                if (drew) sv_union(S, px, py, ux, uy, vx, vy, hw, st->join, st->miter, crv); else { ix = vx; iy = vy; }
                ux = vx; uy = vy; drew = 1;
            }
            if (!i) { x0 = x; y0 = y; }
            crv = !S->vt[idx]; px = x; py = y;
        }
        if (drew && U->closed) sv_union(S, px, py, ux, uy, ix, iy, hw, st->join, st->miter, !S->vt[U->start]);
        else if (cap == 1) { sv_disc(S, x0, y0, hw); if (drew) sv_disc(S, px, py, hw); }
        else if (!drew && cap == 2) { int32_t q[8] = { px - hw, py - hw, px + hw, py - hw, px + hw, py + hw, px - hw, py + hw }; sv_poli(S, q, 4); }
    }
}
static fx sv_dist(const fx *a, const fx *b)
{
    fx x = b[0] - a[0], y = b[1] - a[1]; if (x < 0) x = -x;
    if (y < 0) y = -y;
    if (!x || !y) return x + y;
    int k = 0; while ((x | y) >> k > ((fx)1 << 30)) k++;
    x >>= k; y >>= k; return (fx)sv_isqrt((uint64_t)(x * x) + (uint64_t)(y * y)) << k;
}
static fx sv_largo(const struct svg *S) { fx t = 0; for (int s = 0; s < S->nsub; s++) { const struct ssub *U = &S->sub[s]; for (int i = 1; i < U->n + (U->closed ? 1 : 0); i++) t += sv_dist(S->pts + (U->start + i - 1) * 2, S->pts + (U->start + i % U->n) * 2); } return t; }
/* parte el camino en rayas */
static void sv_rayas(struct svg *S, int n, const struct sstyle *st, fx rel)
{
    fx d[16], tot = 0; int nd = 0; const char *p = st->dash, *e = p + st->dashl;
    while (p < e && nd < 16) {
        while (p < e && (sv_sp(*p) || *p == ',')) p++;
        const char *q = p; while (q < e && !sv_sp(*q) && *q != ',') q++;
        if (q == p) break;
        int ok; fx v = sv_len(p, (int)(q - p), rel, &ok); if (!ok || v < 0) return;
        d[nd++] = v; tot += v; p = q;
    }
    if (!nd || tot < 200) return;
    fx k = FX1; const char *pl = sv_attr(S, n, "pathLength"); if (pl) { int ok; fx v = sv_len(pl, sv_strlen(pl), 0, &ok); if (ok && v > 0) k = fxdiv(sv_largo(S), v); }
    if (nd & 1) { int m = nd; for (int i = 0; i < m && nd < 16; i++) d[nd++] = d[i]; }
    tot = 0; for (int i = 0; i < nd; i++) { d[i] = fxmul(d[i], k); tot += d[i]; }
    if (tot < 200) return;
    fx *P = S->pts; uint8_t *V = S->vt; struct ssub *B = S->sub; int ns = S->nsub; S->pts = 0; S->vt = 0; S->sub = 0; S->np = S->pcap = S->nsub = S->scap = 0;
    fx off = fxmul(st->dashoff, k) % tot; if (off < 0) off += tot;
    for (int s = 0; s < ns && !S->fail; s++) {
        int i0 = 0, giro = 0; fx r = off; while (r >= d[i0] && giro++ < 64) { r -= d[i0]; i0 = (i0 + 1) % nd; }
        fx q = d[i0] - r; int on = !(i0 & 1); const struct ssub *U = &B[s]; const fx *a = P + U->start * 2; if (on) { S->curva = 0; sv_move(S, a[0], a[1]); }
        for (int i = 1; i < U->n + (U->closed ? 1 : 0) && !S->fail; i++) {
            const fx *b = P + (U->start + i % U->n) * 2; fx L = sv_dist(a, b), h = 0; int guarda = 0;
            while (L - h > q && guarda++ < 20000 && S->np < 100000) {
                h += q; fx t = fxdiv(h, L), x = a[0] + fxmul(b[0] - a[0], t), y = a[1] + fxmul(b[1] - a[1], t); S->curva = 0; if (on) sv_pt(S, x, y);
                on = !on; i0 = (i0 + 1) % nd; q = d[i0]; if (on) sv_move(S, x, y);
            }
            q -= L - h; S->curva = !V[U->start + i % U->n]; if (on) sv_pt(S, b[0], b[1]);
            a = b;
        }
    }
    S->curva = 0; if (P) kfree(P);
    if (V) kfree(V);
    if (B) kfree(B);
}
/* ---------------- capas ---------------- */
/* lo que venga se pinta aparte; al quitarla se funde con su opacidad y su mascara. 0 = no se pudo */
static uint32_t *sv_capa(struct svg *S) { if (S->lis) S->lis->raro = 1; if (S->lis || S->capas > 12) return 0; size_t n = (size_t)S->W * (size_t)S->H * 4; uint32_t *v = S->px, *q = (uint32_t *)kmalloc(n); if (!q) return 0; memset(q, 0, n); S->px = q; S->capas++; return v; }
static void sv_capa_fin(struct svg *S, uint32_t *v, fx op, const uint8_t *masc)
{
    uint32_t *q = S->px, o = (uint32_t)(op * 256 / FX1); S->px = v; S->capas--; if (o > 256) o = 256;
    for (int y = S->cy0; y < S->cy1; y++) for (int x = S->cx0; x < S->cx1; x++) {
        size_t i = (size_t)y * (size_t)S->W + (size_t)x; uint32_t c = q[i]; if (!c) continue;
        uint32_t k = masc ? o * masc[i] / 255 : o; if (k < 256) c = (((c & 0xFF00FF) * k) >> 8 & 0xFF00FF) | (((c >> 8 & 0xFF00FF) * k) & 0xFF00FF00u);
        uint32_t ia = 255 - (c >> 24), d = v[i]; if (!ia) { v[i] = c; continue; }
        if (!c) continue;
        uint32_t r = 0; for (int s = 0; s < 32; s += 8) { uint32_t z = ((c >> s) & 255) + ((d >> s) & 255) * ia / 255; r |= (z > 255 ? 255 : z) << s; }
        v[i] = r;
    }
    kfree(q);
}
static void sv_draw(struct svg *S, int n, struct smat m, struct sstyle st, int depth, fx vw, fx vh);
static void sv_children(struct svg *S, int n, struct smat m, const struct sstyle *st, int depth, fx vw, fx vh)
{
    for (int c = S->nd[n].first; c >= 0 && !S->fail; c = S->nd[c].next) if (S->nd[c].name[0] != '#') sv_draw(S, c, m, *st, depth + 1, vw, vh);
}
static void sv_estilo0(struct sstyle *st, uint32_t color)
{
    memset(st, 0, sizeof *st); st->fill.kind = 1; st->fill.alpha = 255; st->fill_op = st->stroke_op = st->opacity = FX1; st->sw = FX1; st->color = 0xFF000000u | color; st->miter = FXI(4); st->fs = FXI(16);
}
/* la caja de un nodo, sin su propio transform, en sus unidades. 0 = no tiene */
static int sv_mide(struct svg *S, int n, fx vw, fx vh, fx *o)
{
    int modo = S->modo, hq = S->hayq, sp = S->hit_de; fx q[4] = { S->qx0, S->qy0, S->qx1, S->qy1 }; uint32_t color = 0;
    struct smat m = { FX1, 0, 0, FX1, 0, 0 }; struct sstyle st; sv_estilo0(&st, color); st.sinp = 1; S->modo = 2; S->hayq = 0; S->qx0 = S->qy0 = (fx)1 << 60; S->qx1 = S->qy1 = -((fx)1 << 60);
    sv_draw(S, n, m, st, 1, vw, vh); int r = S->hayq; o[0] = S->qx0; o[1] = S->qy0; o[2] = S->qx1; o[3] = S->qy1;
    S->modo = modo; S->hayq = hq; S->hit_de = sp; S->qx0 = q[0]; S->qy0 = q[1]; S->qx1 = q[2]; S->qy1 = q[3]; return r;
}
static void sv_mete_caja(struct svg *S, const struct smat *m, fx x0, fx y0, fx x1, fx y1)
{
    for (int i = 0; i < 4; i++) {
        fx x = i & 1 ? x1 : x0, y = i & 2 ? y1 : y0, X = fxmul(m->a, x) + fxmul(m->c, y) + m->e, Y = fxmul(m->b, x) + fxmul(m->d, y) + m->f;
        if (X < S->qx0) S->qx0 = X;
        if (X > S->qx1) S->qx1 = X;
        if (Y < S->qy0) S->qy0 = Y;
        if (Y > S->qy1) S->qy1 = Y;
    }
    S->hayq = 1;
}
/* esta (hx, hy) dentro de los bordes acumulados? */
static int sv_dentro(struct svg *S, int eo)
{
    int w = 0; for (int i = 0; i < S->ne; i++) { const struct sedge *E = &S->ed[i]; if (S->hy < E->y0 || S->hy >= E->y1) continue; int64_t x = E->x0 + (int64_t)(E->x1 - E->x0) * (S->hy - E->y0) / (E->y1 - E->y0); if (x > S->hx) w += eo ? 1 : E->dir; }
    S->ne = 0; return eo ? w & 1 : w != 0;
}
/* pointer-events: 0 nada, 1 lo que se ve, 2 tambien lo que no lleva pintura, 4 solo relleno, 8 solo trazo */
static int sv_toque(const struct svg *S, int n, const struct sstyle *st)
{
    const char *v; int vl; int r = 1; for (int q = n; q >= 0; q = S->nd[q].parent) if (sv_prop(S, q, "pointer-events", &v, &vl) && !sv_eqn(v, vl, "inherit")) {
        r = sv_eqn(v, vl, "none") ? 0 : sv_eqn(v, vl, "all") || sv_eqn(v, vl, "bounding-box") ? 2 : sv_eqn(v, vl, "fill") || sv_eqn(v, vl, "visiblefill") ? 2 | 4 : sv_eqn(v, vl, "stroke") || sv_eqn(v, vl, "visiblestroke") ? 2 | 8 : sv_eqn(v, vl, "visible") ? 2 : 1; break; }
    return st->hidden ? 0 : r;
}
static void sv_acierta(struct svg *S, int n) { S->hit = S->hit_de >= 0 ? S->hit_de : n; }
/* ---------------- dibujo repetido (pattern) ---------------- */
static int sv_patron(struct svg *S, int g, const struct smat *ctm, struct sgrad *G, fx vw, fx vh, int depth)
{
    memset(G, 0, sizeof *G); if (depth > 12) return 0;
    int src = g; for (int k = 0; k < 4 && S->nd[src].first < 0; k++) { const char *h = sv_attr(S, src, "href"); int t = h && *h == '#' ? sv_find_id(S, h + 1, sv_strlen(h + 1)) : -1; if (t < 0 || t == src) break; src = t; }
    const char *un = sv_attr(S, g, "patternUnits"), *cu = sv_attr(S, src, "patternContentUnits"), *vb = sv_attr(S, src, "viewBox"); int user = un && sv_eq(un, "userSpaceOnUse"), cbox = cu && sv_eq(cu, "objectBoundingBox");
    int de = sv_attr(S, g, "width") ? g : src; if (de != g && !un) { un = sv_attr(S, src, "patternUnits"); user = un && sv_eq(un, "userSpaceOnUse"); }
    fx bx = S->bx0, by = S->by0, bw = S->bx1 - bx, bh = S->by1 - by; if (!user && (bw <= 0 || bh <= 0)) return 0;
    fx x = sv_alen(S, de, "x", user ? vw : FX1, 0), y = sv_alen(S, de, "y", user ? vh : FX1, 0), w = sv_alen(S, de, "width", user ? vw : FX1, 0), h = sv_alen(S, de, "height", user ? vh : FX1, 0);
    if (!user) { x = bx + fxmul(x, bw); y = by + fxmul(y, bh); w = fxmul(w, bw); h = fxmul(h, bh); }
    if (w <= 0 || h <= 0) return 0;
    struct smat m = *ctm; const char *pt = sv_attr(S, g, "patternTransform"); if (!pt) pt = sv_attr(S, src, "patternTransform");
    if (pt) m = sm_mul(m, sv_transform(pt, sv_strlen(pt)));
    if (!sm_inv(m, &G->inv)) return 0;
    fx sc = sv_res(&m); int tw = (int)((fxmul(w, sc) + FX1 - 1) / FX1), th = (int)((fxmul(h, sc) + FX1 - 1) / FX1); if (tw < 1) tw = 1;
    if (th < 1) th = 1;
    while (tw > 1024 || th > 1024) { tw = (tw + 1) / 2; th = (th + 1) / 2; }
    size_t nb = (size_t)tw * (size_t)th * 4; uint32_t *t = (uint32_t *)kmalloc(nb); int32_t *pa = (int32_t *)kmalloc((size_t)(tw + 2) * 4), *di = (int32_t *)kmalloc((size_t)(tw + 2) * 4);
    if (!t || !pa || !di) { if (t) kfree(t); if (pa) kfree(pa); if (di) kfree(di); return 0; }
    memset(t, 0, nb); memset(pa, 0, (size_t)(tw + 2) * 4); memset(di, 0, (size_t)(tw + 2) * 4);
    struct svg B = *S; S->lis = 0; S->px = t; S->W = tw; S->H = th; S->part = pa; S->diff = di; S->cx0 = S->cy0 = 0; S->cx1 = tw; S->cy1 = th; S->pts = 0; S->vt = 0; S->sub = 0; S->ed = 0; S->np = S->pcap = S->nsub = S->scap = S->ne = S->ecap = 0; S->capas = 0;
    fx ex = fxdiv(FXI(tw), w), ey = fxdiv(FXI(th), h); struct smat c = { ex, 0, 0, ey, -fxmul(x, ex), -fxmul(y, ey) };
    if (vb) { const char *p = vb, *e = vb + sv_strlen(vb); int o1, o2, o3, o4; fx vx = sv_num(&p, e, &o1), vy = sv_num(&p, e, &o2), ww = sv_num(&p, e, &o3), hh = sv_num(&p, e, &o4); if (o1 && o2 && o3 && o4 && ww > 0 && hh > 0) { fx s1 = fxdiv(FXI(tw), ww), s2 = fxdiv(FXI(th), hh); struct smat z = { s1, 0, 0, s2, -fxmul(vx, s1), -fxmul(vy, s2) }; c = z; } }
    else if (cbox) { struct smat z = { bw, 0, 0, bh, bx, by }; c = sm_mul(c, z); }
    struct sstyle st; sv_estilo0(&st, 0); sv_children(S, src, c, &st, depth + 1, vw, vh);
    if (S->pts) kfree(S->pts);
    if (S->vt) kfree(S->vt);
    if (S->sub) kfree(S->sub);
    if (S->ed) kfree(S->ed);
    kfree(pa); kfree(di); int dib = S->nodes_drawn; *S = B; S->nodes_drawn = dib;
    G->px = t; G->tw = tw; G->th = th; G->pw = w; G->ph = h; G->x1 = x; G->y1 = y; return 1;
}
/* la pintura de un relleno o un trazo, lista para usar. 0 = nada que pintar */
static int sv_pintura(struct svg *S, const struct spaint *P, const struct smat *m, const struct sstyle *st, struct sgrad *G, struct spaint *sol, const struct sgrad **gp, fx vw, fx vh, int depth)
{
    *gp = 0; *sol = *P; G->px = 0; if (!P->kind) return 0;
    if (P->kind == 2) { int r = sv_grad_prep(S, P->node, m, G, st->color); if (r <= 0) return 0; if (G->ns == 1) { sol->kind = 1; sol->rgb = G->st[0].argb & 0xFFFFFF; sol->alpha = (int)(G->st[0].argb >> 24); } else { sv_grad_listo(G); *gp = G; } }
    if (P->kind == 3) { if (!sv_patron(S, P->node, m, G, vw, vh, depth)) return 0; *gp = G; }
    return 1;
}
static void sv_shape_paint(struct svg *S, int n, const struct smat *m, const struct sstyle *st, fx vw, fx vh, int depth)
{
    if (S->np < 1) return;
    if (S->modo == 2) { for (int i = 0; i < S->np; i++) sv_mete_caja(S, m, S->pts[i * 2], S->pts[i * 2 + 1], S->pts[i * 2], S->pts[i * 2 + 1]); return; }
    if (S->modo == 1) {
        int t = sv_toque(S, n, st), si = 0; if (!t) return;
        if ((st->fill.kind || (t & 2)) && !(t & 8)) { S->ne = 0; sv_fill_edges(S, m); si = sv_dentro(S, S->enclip ? st->clip_eo : st->evenodd); }
        if (!si && (st->stroke.kind || (t & 2)) && !(t & 4) && st->sw > 0) { S->ne = 0; sv_stroke_edges(S, m, st, st->sw); si = sv_dentro(S, 0); }
        if (si) sv_acierta(S, n);
        return;
    }
    if (st->hidden) return;
    fx b0 = S->bx0, b1 = S->by0, b2 = S->bx1, b3 = S->by1;
    for (int k = 0; k < 2 && !S->fail; k++) {
        int pass = st->sinp ? !k : k; const struct spaint *P = pass ? &st->stroke : &st->fill; if (!P->kind || (pass && st->sw <= 0)) continue;
        fx op = fxmul(st->opacity, pass ? st->stroke_op : st->fill_op); if (op <= 0) continue;
        struct sgrad G; const struct sgrad *gp; struct spaint sol; S->bx0 = b0; S->by0 = b1; S->bx1 = b2; S->by1 = b3; if (!sv_pintura(S, P, m, st, &G, &sol, &gp, vw, vh, depth)) continue;
        S->ne = 0;
        if (pass) { if (st->dash) sv_rayas(S, n, st, (vw + vh) / 2); sv_stroke_edges(S, m, st, st->sw); } else sv_fill_edges(S, m);
        const int eo = pass ? 0 : S->enclip ? st->clip_eo : st->evenodd; int32_t cj[4];
        if (S->lis) {                                                     /* SOMA_1306 */
            if (sl_caja(S, cj)) { uint64_t h = 0x9E3779B97F4A7C15ull + (uint64_t)eo; for (int i = 0; i < S->ne; i++) { const struct sedge *e = &S->ed[i]; SL(h, (uint64_t)(uint32_t)e->x0 << 32 | (uint32_t)e->y0); SL(h, (uint64_t)(uint32_t)e->x1 << 32 | (uint32_t)(e->y1 ^ e->dir)); } sl_pon(S, sl_pintura(h, &sol, gp, op), cj[0], cj[1], cj[2], cj[3]); }
            S->ne = 0;
        } else if (!sl_caja(S, cj) || cj[0] >= S->cx1 || cj[2] <= S->cx0 || cj[1] >= S->cy1 || cj[3] <= S->cy0) S->ne = 0;      /* fuera de lo que se dibuja ahora */
        else sv_raster(S, eo, &sol, gp, op);
        if (G.px) kfree(G.px);
    }
}
/* ---------------- textos ---------------- */
struct strozo { const char *t; int n; fx x, y, w; struct sstyle st; int nodo, grupo, nuevo; const void *dom; int de; };
struct stexto { struct strozo *z; int n, cap; fx x, y; int grupo, blanco, abre; };
/* ancho de un texto en unidades del dibujo */
static fx sv_ancho(const struct sstyle *st, const char *t, int n)
{
    if (!svg_g.ancho || n <= 0) return 0;
    fx w = (fx)svg_g.ancho(t, (uint32_t)n, 64, st->fl) * 16 * st->fs / FX1; int c = 0; if (st->ls) for (int i = 0; i < n; i++) if ((t[i] & 0xC0) != 0x80) c++;
    return w + st->ls * c;
}
static int sv_lista(const struct svg *S, int n, const char *k, fx *v, int max, fx rel)
{
    const char *a = sv_attr(S, n, k); if (!a) return 0;
    const char *e = a + sv_strlen(a); int c = 0;
    while (a < e && c < max) { while (a < e && (sv_sp(*a) || *a == ',')) a++; const char *q = a; while (q < e && !sv_sp(*q) && *q != ',') q++; int ok; if (q == a) break; fx x = sv_len(a, (int)(q - a), rel, &ok); if (!ok) break; if (q[-1] == 'm' && q[-2] == 'e') { const char *p = a; x = 0; (void)p; int o; x = sv_num(&p, q, &o); x = o ? -((fx)1 << 58) + x : 0; } v[c++] = x; a = q; }
    return c;
}
/* los em van marcados: dependen de la letra del elemento */
static fx sv_em(fx v, const struct sstyle *st) { return v < -((fx)1 << 57) ? fxmul(v + ((fx)1 << 58), st->fs) : v; }
static void sv_letra(struct svg *S, int n, struct sstyle *st);
static void sv_estilo(struct svg *S, int n, struct sstyle *st, fx vw, fx vh);
static fx sv_linea_base(const struct sstyle *st)
{
    int a = 0, d = 0, px = (int)((st->fs + FX1 / 2) / FX1); if (px < 1) px = 1;
    if (!st->base || !svg_g.medidas) return 0;
    svg_g.medidas(px, st->fl, &a, &d); fx A = FXI(a) * st->fs / FXI(px), D = FXI(d) * st->fs / FXI(px);
    return st->base == 1 ? st->fs * 26 / 100 : st->base == 2 ? (A - D) / 2 : st->base == 3 ? A * 8 / 10 : st->base == 4 ? A : -D;
}
static void sv_junta(struct svg *S, struct stexto *T, int n, const struct sstyle *st0, fx vw, fx vh, int depth, const fx *px, int npx, const fx *py, int npy, int *ic)
{
    if (depth > 20) return;
    fx X[256], Y[256], DX[64], DY[64]; int nx = sv_lista(S, n, "x", X, 256, vw), ny = sv_lista(S, n, "y", Y, 256, vh), ndx = sv_lista(S, n, "dx", DX, 64, vw), ndy = sv_lista(S, n, "dy", DY, 64, vh), c0 = *ic, mi = 0;
    if (!nx && npx > c0) { for (int i = c0; i < npx && nx < 256; i++) X[nx++] = px[i]; }
    if (!ny && npy > c0) { for (int i = c0; i < npy && ny < 256; i++) Y[ny++] = py[i]; }
    for (int c = S->nd[n].first; c >= 0 && !S->fail; c = S->nd[c].next) {
        const struct snode *N = &S->nd[c];
        if (N->name[0] != '#') {
            if (!sv_eq(N->name, "tspan") && !sv_eq(N->name, "a") && !sv_eq(N->name, "textPath")) continue;
            const char *v; int vl; if (sv_prop(S, c, "display", &v, &vl) && sv_eqn(v, vl, "none")) continue;
            struct sstyle st = *st0; sv_estilo(S, c, &st, vw, vh); int antes = *ic; sv_junta(S, T, c, &st, vw, vh, depth + 1, X, nx, Y, ny, &mi); *ic += mi - (mi < antes ? mi : 0); continue;
        }
        const char *t = N->txt, *e = t + N->tl; int pre = st0->noesc & 2;
        while (t < e) {
            /* un trozo: hasta un cambio de sitio, o los blancos que sobran */
            if (!pre && sv_sp(*t)) { const char *q = t; while (q < e && sv_sp(*q)) q++; if (T->blanco || !T->abre) { t = q; continue; } }
            const char *q = t; int esp = 0;
            int suelto = mi < nx || mi < ny || mi < ndx || mi < ndy;
            if (suelto) { if (sv_sp(*q)) { esp = 1; while (q < e && sv_sp(*q)) q++; } else { q++; while (q < e && (*q & 0xC0) == 0x80) q++; } }
            else if (sv_sp(*q) && !pre) { esp = 1; while (q < e && sv_sp(*q)) q++; }
            else { while (q < e && (pre || !sv_sp(*q) || (*q == ' ' && q + 1 < e && !sv_sp(q[1])))) q++; }
            if (T->n >= T->cap) { int nc = T->cap ? T->cap * 2 : 32; if (nc > 20000) return; struct strozo *z = (struct strozo *)kmalloc((size_t)nc * sizeof *z); if (!z) return; if (T->z) { memcpy(z, T->z, (size_t)T->n * sizeof *z); kfree(T->z); } T->z = z; T->cap = nc; }
            struct strozo *Z = &T->z[T->n]; memset(Z, 0, sizeof *Z);
            if (mi < nx) { T->x = sv_em(X[mi], st0); T->grupo++; }
            if (mi < ny) { T->y = sv_em(Y[mi], st0); if (mi >= nx) T->grupo++; }
            if (mi < ndx) T->x += sv_em(DX[mi], st0);
            if (mi < ndy) T->y += sv_em(DY[mi], st0);
            Z->t = esp ? " " : t; Z->n = esp ? 1 : (int)(q - t); Z->st = *st0; Z->nodo = n; Z->grupo = T->grupo; Z->x = T->x; Z->y = T->y; Z->dom = N->dom; Z->de = (int)(t - N->txt);
            Z->w = sv_ancho(st0, Z->t, Z->n); T->x += Z->w; T->n++; T->abre = 1; T->blanco = esp || (Z->n && Z->t[Z->n - 1] == ' ');
            if (suelto) mi++; else for (const char *k = t; k < q; k++) if ((*k & 0xC0) != 0x80) mi++;
            t = q;
        }
    }
    *ic += mi;
}
static void sv_mezcla(struct svg *S, int x, int y, uint32_t cov, const struct spaint *P, const struct sgrad *G, fx op)
{
    if (!cov || x < S->cx0 || y < S->cy0 || x >= S->cx1 || y >= S->cy1) return;
    uint32_t c = G ? sv_grad_at(G, x, y) : (uint32_t)P->alpha << 24 | P->rgb, a = (uint32_t)((c >> 24) * op / FX1) * cov / 255; if (!a) return;
    if (a > 255) a = 255;
    uint32_t *q = S->px + (size_t)y * (size_t)S->W + x; *q = px_sobre_pre(*q, c, a);
}
/* un trozo: su dibujo en grises y de ahi al lienzo */
static void sv_letras(struct svg *S, const struct strozo *Z, const struct smat *m, fx vw, fx vh, int depth)
{
    const struct sstyle *st = &Z->st; if (st->hidden || !svg_g.masc || (Z->n == 1 && Z->t[0] == ' ')) return;
    fx sc = sv_res(m), fd = fxmul(st->fs, sc); int px = (int)((fd + FX1 / 2) / FX1), recto = m->b > -100 && m->b < 100 && m->c > -100 && m->c < 100 && m->a > 0 && m->d > 0 && m->a - m->d < FX1 / 50 && m->d - m->a < FX1 / 50; if (px < 1 || px > 400) return;
    fx ox = fxmul(m->a, Z->x) + fxmul(m->c, Z->y) + m->e, oy = fxmul(m->b, Z->x) + fxmul(m->d, Z->y) + m->f; fx hw = st->stroke.kind && st->sw > 0 ? fxmul(st->sw, sc) / 2 : 0;
    int fl = st->fl; { const struct spaint *q = &st->fill; if (q->kind == 1 && ((q->rgb >> 16) & 255) * 3 + ((q->rgb >> 8) & 255) * 6 + (q->rgb & 255) < 1280) fl |= SVG_OSCURO; }      /* las letras oscuras se dibujan mas finas */
    int bo = (int)((hw + FX1 - 1) / FX1) + 2, asc = px + px / 4, w = (int)((fxmul(Z->w, sc) + FX1) / FX1) + px / 2 + 2 * bo, h = asc + px / 2 + 2 * bo; if (w > 8000 || (int64_t)w * h > 4000000) return;
    if (recto && !S->lis && (ox / FX1 - bo > S->cx1 || ox / FX1 + w < S->cx0 || oy / FX1 - asc - bo > S->cy1 || oy / FX1 + h < S->cy0)) return;
    if (S->lis || !recto) {                                               /* SOMA_1306: su sitio, con el giro */
        const fx c0[4] = { -FXI(bo), fxmul(Z->w, sc) + FXI(px / 2 + bo), -FXI(asc + bo), FXI(px / 2 + bo) }; fx x0 = (fx)1 << 50, y0 = x0, x1 = -x0, y1 = -x0;
        for (int i = 0; i < 4; i++) { const fx ux = Z->x + fxdiv(c0[i & 1], sc), uy = Z->y + fxdiv(c0[2 + (i >> 1)], sc), X = fxmul(m->a, ux) + fxmul(m->c, uy) + m->e, Y = fxmul(m->b, ux) + fxmul(m->d, uy) + m->f; if (X < x0) x0 = X; if (X > x1) x1 = X; if (Y < y0) y0 = Y; if (Y > y1) y1 = Y; }
        if (S->lis) {
            if (st->fill.kind > 1 || st->stroke.kind > 1) { S->lis->raro = 1; return; }
            uint64_t h = 0xC2B2AE3D27D4EB4Full; for (int i = 0; i < Z->n; i++) SL(h, (uint8_t)Z->t[i]);
            SL(h, m->a); SL(h, m->b); SL(h, m->c); SL(h, m->d); SL(h, ox); SL(h, oy); SL(h, Z->w); SL(h, st->ls); SL(h, hw); SL(h, (uint64_t)(uint32_t)px << 32 | (uint32_t)fl); SL(h, st->sinp * 4 + (st->fill.kind ? 1 : 0) + (st->stroke.kind ? 2 : 0));
            h = sl_pintura(h, &st->fill, 0, fxmul(st->opacity, st->fill_op)); h = sl_pintura(h, &st->stroke, 0, fxmul(st->opacity, st->stroke_op));
            sl_pon(S, h, (x0 >> 16) - 2, (y0 >> 16) - 2, (x1 >> 16) + 3, (y1 >> 16) + 3); return;
        }
        if ((x0 >> 16) > S->cx1 + 1 || (x1 >> 16) + 2 < S->cx0 || (y0 >> 16) > S->cy1 + 1 || (y1 >> 16) + 2 < S->cy0) return;
    }
    uint8_t *M = (uint8_t *)kmalloc((size_t)w * (size_t)h), *T = 0; if (!M) return;
    memset(M, 0, (size_t)w * (size_t)h);
    if (st->ls) { fx x = 0; for (int i = 0; i < Z->n;) { int j = i + 1; while (j < Z->n && (Z->t[j] & 0xC0) == 0x80) j++; svg_g.masc(M, w, h, bo + (int)((fxmul(x, sc) + FX1 / 2) / FX1), bo + asc, Z->t + i, (uint32_t)(j - i), px, fl); x += sv_ancho(st, Z->t + i, j - i); i = j; } }
    else svg_g.masc(M, w, h, bo, bo + asc, Z->t, (uint32_t)Z->n, px, fl);
    if (hw) {                                                            /* el trazo: las letras engordadas */
        T = (uint8_t *)kmalloc((size_t)w * (size_t)h); int r = (int)((hw + FX1 - 1) / FX1), h2 = (int)(hw / 256);
        if (T) for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int b = 0; for (int j = -r; j <= r && b < 255; j++) { int Y = y + j; if (Y < 0 || Y >= h) continue; for (int i = -r; i <= r; i++) { int X = x + i; if (X < 0 || X >= w || !M[Y * w + X]) continue; int ds = (int)sv_isqrt((uint64_t)(i * i + j * j) * 65536), k = h2 + 128 - ds; if (k <= 0) continue; int c = M[Y * w + X] * (k > 256 ? 256 : k) / 256; if (c > b) b = c; } } T[y * w + x] = (uint8_t)b; }
    }
    S->bx0 = Z->x; S->bx1 = Z->x + Z->w; S->by0 = Z->y - st->fs; S->by1 = Z->y + st->fs / 4; struct smat inv; if (!recto && !sm_inv(*m, &inv)) { kfree(M); if (T) kfree(T); return; }
    for (int k = 0; k < 2; k++) {
        int pass = st->sinp ? !k : k; const uint8_t *Q = pass ? T : M; const struct spaint *P = pass ? &st->stroke : &st->fill; if (!Q || !P->kind) continue;
        fx op = fxmul(st->opacity, pass ? st->stroke_op : st->fill_op); struct sgrad G; const struct sgrad *gp; struct spaint sol; if (op <= 0 || !sv_pintura(S, P, m, st, &G, &sol, &gp, vw, vh, depth)) continue;
        if (recto) { int X = (int)((ox + FX1 / 2) >> 16) - bo, Y = (int)((oy + FX1 / 2) >> 16) - bo - asc; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (Q[y * w + x]) sv_mezcla(S, X + x, Y + y, Q[y * w + x], &sol, gp, op); }
        else {
            fx c0[4] = { -FXI(bo), fxmul(Z->w, sc) + FXI(px / 2 + bo), -FXI(asc + bo), FXI(px / 2 + bo) }, x0 = (fx)1 << 50, y0 = x0, x1 = -x0, y1 = -x0;
            for (int i = 0; i < 4; i++) { fx ux = Z->x + fxdiv(c0[i & 1], sc), uy = Z->y + fxdiv(c0[2 + (i >> 1)], sc), X = fxmul(m->a, ux) + fxmul(m->c, uy) + m->e, Y = fxmul(m->b, ux) + fxmul(m->d, uy) + m->f; if (X < x0) x0 = X; if (X > x1) x1 = X; if (Y < y0) y0 = Y; if (Y > y1) y1 = Y; }
            int X0 = (int)(x0 >> 16), Y0 = (int)(y0 >> 16), X1 = (int)(x1 >> 16) + 2, Y1 = (int)(y1 >> 16) + 2; if (X0 < S->cx0) X0 = S->cx0;
            if (Y0 < S->cy0) Y0 = S->cy0;
            if (X1 > S->cx1) X1 = S->cx1;
            if (Y1 > S->cy1) Y1 = S->cy1;
            for (int y = Y0; y < Y1; y++) for (int x = X0; x < X1; x++) {
                fx dx = FXI(x) + FX1 / 2, dy = FXI(y) + FX1 / 2, ux = fxmul(inv.a, dx) + fxmul(inv.c, dy) + inv.e - Z->x, uy = fxmul(inv.b, dx) + fxmul(inv.d, dy) + inv.f - Z->y;
                fx sx = fxmul(ux, sc) + FXI(bo) - FX1 / 2, sy = fxmul(uy, sc) + FXI(bo + asc) - FX1 / 2; int ix = (int)(sx >> 16), iy = (int)(sy >> 16); if (ix < -1 || iy < -1 || ix >= w || iy >= h) continue;
                uint32_t u = (uint32_t)(sx >> 8) & 255, v = (uint32_t)(sy >> 8) & 255, p00 = ix >= 0 && iy >= 0 ? Q[iy * w + ix] : 0, p10 = ix + 1 < w && iy >= 0 ? Q[iy * w + ix + 1] : 0, p01 = ix >= 0 && iy + 1 < h ? Q[(iy + 1) * w + ix] : 0, p11 = ix + 1 < w && iy + 1 < h ? Q[(iy + 1) * w + ix + 1] : 0;
                uint32_t c = (p00 * (256 - u) * (256 - v) + p10 * u * (256 - v) + p01 * (256 - u) * v + p11 * u * v) >> 16; if (c) sv_mezcla(S, x, y, c, &sol, gp, op);
            }
        }
        if (G.px) kfree(G.px);
    }
    kfree(M); if (T) kfree(T);
}
/* coloca un <text> entero. Lo que devuelve T hay que soltarlo con kfree(T->z) */
static void sv_coloca(struct svg *S, int n, const struct sstyle *st, fx vw, fx vh, struct stexto *T)
{
    memset(T, 0, sizeof *T); int ic = 0; sv_junta(S, T, n, st, vw, vh, 0, 0, 0, 0, 0, &ic);
    while (T->n && T->z[T->n - 1].n == 1 && T->z[T->n - 1].t[0] == ' ' && !(T->z[T->n - 1].st.noesc & 2)) T->n--;      /* el blanco del final */
    if (T->n) { struct strozo *z = &T->z[T->n - 1]; if (!(z->st.noesc & 2)) while (z->n > 1 && z->t[z->n - 1] == ' ') { z->n--; z->w = sv_ancho(&z->st, z->t, z->n); } }
    fx tl; const char *a = sv_attr(S, n, "textLength"); int ok = 0; if (a && (tl = sv_len(a, sv_strlen(a), vw, &ok)) > 0 && ok && T->n) {      /* repartido entre las letras */
        fx w = 0; int c = 0; for (int i = 0; i < T->n; i++) { w += T->z[i].w; for (int j = 0; j < T->z[i].n; j++) if ((T->z[i].t[j] & 0xC0) != 0x80) c++; }
        if (c > 1) { fx k = (tl - w) / (c - 1), x = T->z[0].x; for (int i = 0; i < T->n; i++) { T->z[i].x = x; T->z[i].st.ls += k; T->z[i].w = sv_ancho(&T->z[i].st, T->z[i].t, T->z[i].n); x += T->z[i].w; } }
    }
    for (int i = 0; i < T->n;) {                                       /* text-anchor, por tramos */
        int j = i; fx w = 0; while (j < T->n && T->z[j].grupo == T->z[i].grupo) { w = T->z[j].x + T->z[j].w - T->z[i].x; j++; }
        fx d = T->z[i].st.ancla == 1 ? -w / 2 : T->z[i].st.ancla == 2 ? -w : 0; for (int k = i; k < j; k++) { T->z[k].x += d; T->z[k].y += sv_linea_base(&T->z[k].st); }
        i = j;
    }
}
static void sv_texto(struct svg *S, int n, const struct smat *m, const struct sstyle *st, fx vw, fx vh, int depth)
{
    struct stexto T; sv_coloca(S, n, st, vw, vh, &T);
    for (int i = 0; i < T.n && !S->fail; i++) {
        const struct strozo *Z = &T.z[i]; if (!S->modo) { sv_letras(S, Z, m, vw, vh, depth); continue; }
        int a = 0, d = 0, px = (int)((Z->st.fs + FX1 / 2) / FX1); if (px < 1) px = 1;
        if (svg_g.medidas) svg_g.medidas(px, Z->st.fl, &a, &d);
        fx A = FXI(a) * Z->st.fs / FXI(px), D = FXI(d) * Z->st.fs / FXI(px);
        if (S->modo == 2) sv_mete_caja(S, m, Z->x, Z->y - A, Z->x + Z->w, Z->y + D);
        else if (sv_toque(S, Z->nodo, &Z->st)) { sv_begin(S); sv_move(S, Z->x, Z->y - A); sv_pt(S, Z->x + Z->w, Z->y - A); sv_pt(S, Z->x + Z->w, Z->y + D); sv_pt(S, Z->x, Z->y + D); S->ne = 0; sv_fill_edges(S, m); if (sv_dentro(S, 0)) sv_acierta(S, Z->nodo); }
    }
    if (T.z) kfree(T.z);
}
/* ---------------- imagen ---------------- */
static void sv_imagen(struct svg *S, int n, const struct smat *m, const struct sstyle *st, fx vw, fx vh)
{
    if (S->lis) { S->lis->raro = 1; return; }
    const char *h = sv_attr(S, n, "href"); fx x = sv_alen(S, n, "x", vw, 0), y = sv_alen(S, n, "y", vh, 0), w = sv_alen(S, n, "width", vw, -1), hh = sv_alen(S, n, "height", vh, -1); const uint32_t *px = 0; int iw = 0, ih = 0, alfa = 0;
    int hay = h && svg_g.imagen && svg_g.imagen(S->ud, h, &px, &iw, &ih, &alfa) && iw > 0 && ih > 0; if (hay && w < 0 && hh < 0) { w = FXI(iw); hh = FXI(ih); } else if (hay && w < 0) w = hh * iw / ih; else if (hay && hh < 0) hh = w * ih / iw;
    if (w <= 0 || hh <= 0) return;
    if (S->modo == 2) { sv_mete_caja(S, m, x, y, x + w, y + hh); return; }
    if (S->modo == 1) { if (sv_toque(S, n, st)) { sv_begin(S); sv_move(S, x, y); sv_pt(S, x + w, y); sv_pt(S, x + w, y + hh); sv_pt(S, x, y + hh); S->ne = 0; sv_fill_edges(S, m); if (sv_dentro(S, 0)) sv_acierta(S, n); } return; }
    if (!hay || !px || st->hidden) return;
    const char *par = sv_attr(S, n, "preserveAspectRatio"); fx sx = fxdiv(w, FXI(iw)), sy = fxdiv(hh, FXI(ih)), tx = x, ty = y; if (sx <= 0 || sy <= 0) return;
    if (!(par && sv_strstr(par, "none"))) { fx s = par && sv_strstr(par, "slice") ? (sx > sy ? sx : sy) : sx < sy ? sx : sy; int ax = par && sv_strstr(par, "xMin") ? 0 : par && sv_strstr(par, "xMax") ? 2 : 1, ay = par && sv_strstr(par, "YMin") ? 0 : par && sv_strstr(par, "YMax") ? 2 : 1; tx += (w - s * iw) * ax / 2; ty += (hh - s * ih) * ay / 2; sx = sy = s; }
    struct smat t = { sx, 0, 0, sy, tx, ty }, u = sm_mul(*m, t), inv; if (!sm_inv(u, &inv)) return;
    fx x0 = (fx)1 << 50, y0 = x0, x1 = -x0, y1 = -x0; for (int i = 0; i < 4; i++) { fx a = i & 1 ? x + w : x, b = i & 2 ? y + hh : y, X = fxmul(m->a, a) + fxmul(m->c, b) + m->e, Y = fxmul(m->b, a) + fxmul(m->d, b) + m->f; if (X < x0) x0 = X; if (X > x1) x1 = X; if (Y < y0) y0 = Y; if (Y > y1) y1 = Y; }
    int X0 = (int)((x0 + FX1 / 2) >> 16), Y0 = (int)((y0 + FX1 / 2) >> 16), X1 = (int)((x1 + FX1 / 2) >> 16), Y1 = (int)((y1 + FX1 / 2) >> 16); if (X0 < S->cx0) X0 = S->cx0;
    if (Y0 < S->cy0) Y0 = S->cy0;
    if (X1 > S->cx1) X1 = S->cx1;
    if (Y1 > S->cy1) Y1 = S->cy1;
    fx esc = sv_res(&inv); int k = (int)(esc / FX1); if (k < 1) k = 1; if (k > 8) k = 8;      /* reducida: media de k x k */
    for (int Y = Y0; Y < Y1; Y++) for (int X = X0; X < X1; X++) {
        fx dx = FXI(X) + FX1 / 2, dy = FXI(Y) + FX1 / 2, gx = fxmul(inv.a, dx) + fxmul(inv.c, dy) + inv.e, gy = fxmul(inv.b, dx) + fxmul(inv.d, dy) + inv.f; uint32_t A = 0, R = 0, G = 0, B = 0, c = 0;
        if (gx < 0 || gy < 0 || gx >= FXI(iw) || gy >= FXI(ih)) continue;
        if (k == 1) {
            fx bx = gx - FX1 / 2, by = gy - FX1 / 2; int ix = (int)(bx >> 16), iy = (int)(by >> 16); uint32_t u1 = (uint32_t)(bx >> 8) & 255, v1 = (uint32_t)(by >> 8) & 255;
            for (int q = 0; q < 4; q++) { int a = ix + (q & 1), b = iy + (q >> 1); a = a < 0 ? 0 : a >= iw ? iw - 1 : a; b = b < 0 ? 0 : b >= ih ? ih - 1 : b; uint32_t p = px[(size_t)b * (size_t)iw + (size_t)a], f = (q & 1 ? u1 : 256 - u1) * (q >> 1 ? v1 : 256 - v1) >> 8, al = alfa ? p >> 24 : 255; A += al * f; R += ((p >> 16) & 255) * al / 255 * f; G += ((p >> 8) & 255) * al / 255 * f; B += (p & 255) * al / 255 * f; c += f; }
        } else for (int j = 0; j < k; j++) for (int i = 0; i < k; i++) { int a = (int)(gx >> 16) - k / 2 + i, b = (int)(gy >> 16) - k / 2 + j; if (a < 0 || b < 0 || a >= iw || b >= ih) continue; uint32_t p = px[(size_t)b * (size_t)iw + (size_t)a], al = alfa ? p >> 24 : 255; A += al; R += ((p >> 16) & 255) * al / 255; G += ((p >> 8) & 255) * al / 255; B += (p & 255) * al / 255; c++; }
        if (!c || !A) continue;
        A /= c; R /= c; G /= c; B /= c; uint32_t o = (uint32_t)(st->opacity * 256 / FX1); if (o < 256) { A = A * o >> 8; R = R * o >> 8; G = G * o >> 8; B = B * o >> 8; }
        uint32_t *q = S->px + (size_t)Y * (size_t)S->W + X, d = *q, ia = 255 - A; *q = (A + (d >> 24) * ia / 255) << 24 | (R + ((d >> 16) & 255) * ia / 255) << 16 | (G + ((d >> 8) & 255) * ia / 255) << 8 | (B + (d & 255) * ia / 255);
    }
}
/* ---------------- estilo de cada nodo ---------------- */
static int sv_ref(const struct svg *S, const char *v, int vl) { if (vl < 6 || !sv_eqn(v, 4, "url(")) return -1; const char *p = v + 4, *e = v + vl; while (p < e && (*p == '"' || *p == '\'' || sv_sp(*p))) p++; while (p < e && *p != '#') p++; const char *q = ++p; while (q < e && *q != ')' && *q != '"' && *q != '\'') q++; return p < e ? sv_find_id(S, p, (int)(q - p)) : -1; }
static void sv_letra(struct svg *S, int n, struct sstyle *st)
{
    if (S->nd[n].dom) { if (svg_g.letra) { int f = 0, ls = 0, pre = 0; svg_g.letra(S->nd[n].dom, &f, &st->fl, &ls, &pre); st->fs = f; st->ls = ls; st->noesc = (st->noesc & 1) | (pre ? 2 : 0); } return; }
    const char *v; int vl, ok; if (sv_prop(S, n, "font-size", &v, &vl)) { fx f = sv_len(v, vl, st->fs, &ok); if (ok && f > 0) st->fs = f; }
    if (sv_prop(S, n, "letter-spacing", &v, &vl)) { fx f = sv_len(v, vl, st->fs, &ok); st->ls = ok ? f : 0; }
    if (sv_prop(S, n, "font-weight", &v, &vl)) { int b = sv_eqn(v, vl, "bold") || sv_eqn(v, vl, "bolder") || (vl == 3 && v[0] >= '6' && v[0] <= '9'); st->fl = (st->fl & ~1) | b; }
    if (sv_prop(S, n, "font-style", &v, &vl)) st->fl = (st->fl & ~2) | (sv_eqn(v, vl, "italic") || sv_eqn(v, vl, "oblique") ? 2 : 0);
    if (sv_prop(S, n, "font-family", &v, &vl)) { char t[64]; int k = vl < 63 ? vl : 63; for (int i = 0; i < k; i++) t[i] = (char)sv_lc(v[i]); t[k] = 0; int sans = sv_strstr(t, "sans") || sv_strstr(t, "arial") || sv_strstr(t, "helvetica"); st->fl &= ~(4 | 0x800); if (sv_strstr(t, "mono") || sv_strstr(t, "courier")) st->fl |= 4; else if (!sans && (sv_strstr(t, "serif") || sv_strstr(t, "times") || sv_strstr(t, "georgia"))) st->fl |= 0x800; }
}
static void sv_estilo(struct svg *S, int n, struct sstyle *st, fx vw, fx vh)
{
    const char *v; int vl;
    if (sv_prop(S, n, "visibility", &v, &vl)) st->hidden = sv_eqn(v, vl, "hidden") || sv_eqn(v, vl, "collapse");
    if (sv_prop(S, n, "color", &v, &vl)) { uint32_t rgb; int a, rl; const char *ref; int k = sv_color(v, vl, &rgb, &a, &ref, &rl); if (k == 1) st->color = (uint32_t)a << 24 | (rgb & 0xFFFFFF); else if (k == 0) st->color = 0; }
    sv_letra(S, n, st); sv_paint(S, n, "fill", &st->fill, st->color); sv_paint(S, n, "stroke", &st->stroke, st->color);
    st->fill_op = sv_opac(S, n, "fill-opacity", st->fill_op); st->stroke_op = sv_opac(S, n, "stroke-opacity", st->stroke_op);
    st->opacity = fxmul(st->opacity, sv_opac(S, n, "opacity", FX1)); st->sw = sv_alen(S, n, "stroke-width", (vw + vh) / 2, st->sw);
#define PON(nom, cosa) if (sv_prop(S, n, nom, &v, &vl) && !sv_eqn(v, vl, "inherit")) { cosa; }
    PON("stroke-linecap", st->cap = sv_eqn(v, vl, "round") ? 1 : sv_eqn(v, vl, "square") ? 2 : 0)
    PON("stroke-linejoin", st->join = sv_eqn(v, vl, "round") ? 1 : sv_eqn(v, vl, "bevel") ? 2 : 0)
    PON("stroke-miterlimit", { const char *p = v; int ok; fx x = sv_num(&p, v + vl, &ok); if (ok && x >= FX1) st->miter = x; })
    PON("stroke-dasharray", { st->dash = sv_eqn(v, vl, "none") ? 0 : v; st->dashl = vl; })
    PON("stroke-dashoffset", { int ok; fx x = sv_len(v, vl, (vw + vh) / 2, &ok); if (ok) st->dashoff = x; })
    PON("fill-rule", st->evenodd = sv_eqn(v, vl, "evenodd")) PON("clip-rule", st->clip_eo = sv_eqn(v, vl, "evenodd"))
    PON("text-anchor", st->ancla = sv_eqn(v, vl, "middle") ? 1 : sv_eqn(v, vl, "end") ? 2 : 0)
    for (int i = 0; i < 2; i++) PON(i ? "alignment-baseline" : "dominant-baseline", st->base = sv_eqn(v, vl, "middle") ? 1 : sv_eqn(v, vl, "central") ? 2 : sv_eqn(v, vl, "hanging") ? 3 : sv_eqn(v, vl, "text-before-edge") || sv_eqn(v, vl, "text-top") || sv_eqn(v, vl, "before-edge") ? 4 : sv_eqn(v, vl, "text-after-edge") || sv_eqn(v, vl, "text-bottom") || sv_eqn(v, vl, "after-edge") || sv_eqn(v, vl, "ideographic") ? 5 : i ? st->base : 0)
    PON("paint-order", st->sinp = vl > 5 && sv_eqn(v, 6, "stroke"))
    static const char *const MK[3] = { "marker-start", "marker-mid", "marker-end" }; PON("marker", { for (int i = 0; i < 3; i++) { st->mk[i] = v; st->mkl[i] = vl; } })
    for (int i = 0; i < 3; i++) PON(MK[i], { st->mk[i] = v; st->mkl[i] = vl; })
#undef PON
    st->noesc = (st->noesc & 2) | (sv_prop(S, n, "vector-effect", &v, &vl) && sv_eqn(v, vl, "non-scaling-stroke"));
}
/* lo que hereda el <svg> de fuera y lo suyo */
static void sv_raiz(struct svg *S, int root, uint32_t color, fx vw, fx vh, struct sstyle *st) { sv_estilo0(st, color); sv_estilo(S, root, st, vw, vh); }
/* ---------------- geometria ---------------- */
static int sv_viewbox(const char *vb, fx *o) { if (!vb) return 0; const char *p = vb, *e = vb + sv_strlen(vb); int a, b, c, d; o[0] = sv_num(&p, e, &a); o[1] = sv_num(&p, e, &b); o[2] = sv_num(&p, e, &c); o[3] = sv_num(&p, e, &d); return a && b && c && d && o[2] > 0 && o[3] > 0; }
/* de las unidades de un viewBox a una caja de w x h */
static struct smat sv_encaja(const char *vb, const char *par, fx w, fx h, fx *bw, fx *bh)
{
    struct smat m = { FX1, 0, 0, FX1, 0, 0 }; fx v[4]; *bw = w; *bh = h; if (!sv_viewbox(vb, v)) return m;
    fx sx = fxdiv(w, v[2]), sy = fxdiv(h, v[3]); *bw = v[2]; *bh = v[3];
    if (par && sv_strstr(par, "none")) { m.a = sx; m.d = sy; m.e = -fxmul(v[0], sx); m.f = -fxmul(v[1], sy); return m; }
    fx s = par && sv_strstr(par, "slice") ? (sx > sy ? sx : sy) : sx < sy ? sx : sy; int ax = 1, ay = 1;
    if (par) { if (sv_strstr(par, "xMin") || sv_strstr(par, "xmin")) ax = 0; else if (sv_strstr(par, "xMax") || sv_strstr(par, "xmax")) ax = 2; if (sv_strstr(par, "YMin") || sv_strstr(par, "ymin")) ay = 0; else if (sv_strstr(par, "YMax") || sv_strstr(par, "ymax")) ay = 2; }
    m.a = m.d = s; m.e = (w - fxmul(v[2], s)) * ax / 2 - fxmul(v[0], s); m.f = (h - fxmul(v[3], s)) * ay / 2 - fxmul(v[1], s); return m;
}
/* el contorno de una figura en S->pts. 0 = no lo es, 1 = si, 2 = sin relleno */
static int sv_figura(struct svg *S, int n, fx res, fx vw, fx vh)
{
    const char *nm = S->nd[n].name, *v; int vl; sv_begin(S); S->curva = 0;
    if (sv_eq(nm, "path")) {
        const char *d = sv_attr(S, n, "d"); char *t = 0;
        if (S->nd[n].dom && sv_prop(S, n, "d", &v, &vl) && vl > 7 && sv_eqn(v, 5, "path(")) { t = (char *)kmalloc((size_t)vl); if (t) { memcpy(t, v + 6, (size_t)vl - 8); t[vl - 8] = 0; d = t; } }
        if (d) sv_path(S, res, d);
        if (t) kfree(t);
    } else if (sv_eq(nm, "rect")) {
        fx x = sv_alen(S, n, "x", vw, 0), y = sv_alen(S, n, "y", vh, 0), w = sv_alen(S, n, "width", vw, 0), h = sv_alen(S, n, "height", vh, 0), rx = sv_alen(S, n, "rx", vw, -1), ry = sv_alen(S, n, "ry", vh, -1);
        if (S->modo == 2 && (w >= 0 && h >= 0)) { sv_move(S, x, y); sv_pt(S, x + w, y + h); return 1; }
        if (w <= 0 || h <= 0) return 1;
        if (rx < 0 && ry < 0) rx = ry = 0; else if (rx < 0) rx = ry; else if (ry < 0) ry = rx;
        if (rx > w / 2) rx = w / 2;
        if (ry > h / 2) ry = h / 2;
        if (rx <= 0 || ry <= 0) { sv_move(S, x, y); sv_pt(S, x + w, y); sv_pt(S, x + w, y + h); sv_pt(S, x, y + h); }
        else { sv_move(S, x + rx, y); sv_pt(S, x + w - rx, y); sv_arc(S, res, x + w - rx, y, rx, ry, 0, 0, 1, x + w, y + ry); sv_pt(S, x + w, y + h - ry); sv_arc(S, res, x + w, y + h - ry, rx, ry, 0, 0, 1, x + w - rx, y + h);
               sv_pt(S, x + rx, y + h); sv_arc(S, res, x + rx, y + h, rx, ry, 0, 0, 1, x, y + h - ry); sv_pt(S, x, y + ry); sv_arc(S, res, x, y + ry, rx, ry, 0, 0, 1, x + rx, y); }
        if (S->nsub) S->sub[S->nsub - 1].closed = 1;
    } else if (sv_eq(nm, "circle") || sv_eq(nm, "ellipse")) {
        int c = sv_lc(nm[0]) == 'c'; fx r = c ? sv_alen(S, n, "r", (vw + vh) / 2, 0) : 0, rx = c ? r : sv_alen(S, n, "rx", vw, -1), ry = c ? r : sv_alen(S, n, "ry", vh, -1), x = sv_alen(S, n, "cx", vw, 0), y = sv_alen(S, n, "cy", vh, 0); if (rx < 0) rx = ry; if (ry < 0) ry = rx;
        if (S->modo == 2) { if (rx >= 0 && ry >= 0) { sv_move(S, x - rx, y - ry); sv_pt(S, x + rx, y + ry); } return 1; }
        sv_ellipse(S, res, x, y, rx, ry); S->curva = 0; for (int i = 0; i < S->np; i++) S->vt[i] = 0;
    } else if (sv_eq(nm, "line")) { sv_move(S, sv_alen(S, n, "x1", vw, 0), sv_alen(S, n, "y1", vh, 0)); sv_pt(S, sv_alen(S, n, "x2", vw, 0), sv_alen(S, n, "y2", vh, 0)); return 2; }
    else if (sv_eq(nm, "polyline") || sv_eq(nm, "polygon")) {
        const char *p = sv_attr(S, n, "points"); if (!p) return 1;
        const char *e = p + sv_strlen(p); int first = 1;
        for (;;) { int o1, o2; fx x = sv_num(&p, e, &o1), y = sv_num(&p, e, &o2); if (!o1 || !o2) break; if (first) { sv_move(S, x, y); first = 0; } else sv_pt(S, x, y); if (S->fail) break; }
        if (sv_lc(nm[4]) == 'g' && S->nsub) S->sub[S->nsub - 1].closed = 1;
    } else return 0;
    return 1;
}
static void sv_puntas(struct svg *S, const struct smat *m, const struct sstyle *st, fx vw, fx vh, int depth)
{
    int id[3], hay = 0; for (int i = 0; i < 3; i++) { id[i] = st->mk[i] ? sv_ref(S, st->mk[i], st->mkl[i]) : -1; if (id[i] >= 0 && !sv_eq(S->nd[id[i]].name, "marker")) id[i] = -1; hay |= id[i] >= 0; }
    if (!hay || depth > 14 || S->np < 1 || S->np > 60000) return;
    int np = S->np, ns = S->nsub; fx *P = (fx *)kmalloc((size_t)np * 2 * sizeof(fx)); uint8_t *V = (uint8_t *)kmalloc((size_t)np); struct ssub *B = (struct ssub *)kmalloc((size_t)ns * sizeof *B);
    if (P && V && B) {
        memcpy(P, S->pts, (size_t)np * 2 * sizeof(fx)); memcpy(V, S->vt, (size_t)np); memcpy(B, S->sub, (size_t)ns * sizeof *B);
        for (int s = 0; s < ns; s++) for (int i = 0; i < B[s].n && !S->fail; i++) {
            int k = B[s].start + i, ini = s == 0 && i == 0, fin = s == ns - 1 && i == B[s].n - 1, cual = ini ? 0 : fin ? 2 : 1; if (!ini && !fin && !V[k]) continue;
            for (int vez = 0; vez < (ini && fin ? 2 : 1); vez++) {
                int g = id[vez ? 2 : cual]; if (g < 0) continue;
                const char *o = sv_attr(S, g, "orient"), *mu = sv_attr(S, g, "markerUnits"); fx ang = 0, ax = 0, ay = 0, bx = 0, by = 0, L;
                if (i > 0) { L = sv_dist(P + (k - 1) * 2, P + k * 2); if (L > 0) { ax = fxdiv(P[k * 2] - P[(k - 1) * 2], L); ay = fxdiv(P[k * 2 + 1] - P[(k - 1) * 2 + 1], L); } }
                if (i + 1 < B[s].n) { L = sv_dist(P + k * 2, P + (k + 1) * 2); if (L > 0) { bx = fxdiv(P[(k + 1) * 2] - P[k * 2], L); by = fxdiv(P[(k + 1) * 2 + 1] - P[k * 2 + 1], L); } }
                if (o && sv_lc(o[0]) == 'a') { ang = sv_atan2(ay + by, ax + bx); if (cual == 0 && !vez && sv_strstr(o, "reverse")) ang += FXI(180); } else if (o) { const char *p = o; int ok; ang = sv_num(&p, o + sv_strlen(o), &ok); if (!ok) ang = 0; }
                fx sn, cs, w = sv_alen(S, g, "markerWidth", vw, FXI(3)), h = sv_alen(S, g, "markerHeight", vh, FXI(3)), bw, bh; sv_sincos(ang, &sn, &cs); struct smat t = { cs, sn, -sn, cs, P[k * 2], P[k * 2 + 1] }; t = sm_mul(*m, t);
                if (!mu || !sv_eq(mu, "userSpaceOnUse")) { struct smat z = { st->sw, 0, 0, st->sw, 0, 0 }; t = sm_mul(t, z); }
                struct smat vb = sv_encaja(sv_attr(S, g, "viewBox"), sv_attr(S, g, "preserveAspectRatio"), w, h, &bw, &bh); vb.e = vb.f = 0; fx rx = sv_alen(S, g, "refX", bw, 0), ry = sv_alen(S, g, "refY", bh, 0); struct smat z = { FX1, 0, 0, FX1, -rx, -ry }; t = sm_mul(sm_mul(t, vb), z);
                struct sstyle q; sv_estilo0(&q, 0); q.color = st->color; q.opacity = st->opacity; q.hidden = st->hidden; sv_estilo(S, g, &q, bw, bh); sv_children(S, g, t, &q, depth + 1, bw, bh);
            }
        }
    }
    if (P) kfree(P);
    if (V) kfree(V);
    if (B) kfree(B);
}
/* el recorte de clip-path. 0 = nada se ve; 1 = hecho (con *masc, o ajustando la caja de recorte) */
static int sv_recorte(struct svg *S, int c, int n, struct smat m, fx vw, fx vh, uint8_t **masc, int depth)
{
    const char *u = sv_attr(S, c, "clipPathUnits"), *v; int vl; *masc = 0; if (depth > 14) return 1;
    if (u && sv_eq(u, "objectBoundingBox")) { fx b[4]; if (!sv_mide(S, n, vw, vh, b)) return 0; struct smat z = { b[2] - b[0], 0, 0, b[3] - b[1], b[0], b[1] }; m = sm_mul(m, z); vw = vh = FX1; }
    if (sv_prop(S, c, "transform", &v, &vl)) m = sm_mul(m, sv_transform(v, vl));
    int f = -1, k = 0; for (int q = S->nd[c].first; q >= 0; q = S->nd[q].next) if (S->nd[q].name[0] != '#') { f = q; k++; }
    if (!k) return 0;
    struct sstyle st; sv_estilo0(&st, 0);
    if (S->modo == 1) { int h = S->hit, hd = S->hit_de; S->hit = -1; S->hit_de = -1; S->enclip++; st.sinp = 1; for (int q = S->nd[c].first; q >= 0; q = S->nd[q].next) if (S->nd[q].name[0] != '#') { struct sstyle z = st; sv_draw(S, q, m, z, depth + 1, vw, vh); } S->enclip--; int si = S->hit >= 0; S->hit = h; S->hit_de = hd; return si; }
    if (k == 1 && sv_eq(S->nd[f].name, "rect") && !sv_attr(S, f, "transform") && !sv_attr(S, f, "rx") && !sv_attr(S, f, "ry") && m.b == 0 && m.c == 0 && !sv_prop(S, f, "clip-path", &v, &vl)) {
        fx x = sv_alen(S, f, "x", vw, 0), y = sv_alen(S, f, "y", vh, 0), w = sv_alen(S, f, "width", vw, 0), h = sv_alen(S, f, "height", vh, 0); if (w <= 0 || h <= 0) return 0;
        fx a = fxmul(m.a, x) + m.e, b = fxmul(m.a, x + w) + m.e, p = fxmul(m.d, y) + m.f, q = fxmul(m.d, y + h) + m.f; if (a > b) { fx t = a; a = b; b = t; } if (p > q) { fx t = p; p = q; q = t; }
        int64_t X0 = (a + FX1 / 2) >> 16, X1 = (b + FX1 / 2) >> 16, Y0 = (p + FX1 / 2) >> 16, Y1 = (q + FX1 / 2) >> 16; if (X0 > S->cx0) S->cx0 = X0 > S->W ? S->W : (int)X0;
        if (Y0 > S->cy0) S->cy0 = Y0 > S->H ? S->H : (int)Y0;
        if (X1 < S->cx1) S->cx1 = X1 < 0 ? 0 : (int)X1;
        if (Y1 < S->cy1) S->cy1 = Y1 < 0 ? 0 : (int)Y1;
        return S->cx0 < S->cx1 && S->cy0 < S->cy1;
    }
    uint32_t *V = sv_capa(S); if (!V) return 1;
    S->enclip++; sv_children(S, c, m, &st, depth + 1, vw, vh); S->enclip--;
    size_t N = (size_t)S->W * (size_t)S->H; uint8_t *M = (uint8_t *)kmalloc(N); if (M) for (size_t i = 0; i < N; i++) M[i] = (uint8_t)(S->px[i] >> 24);
    kfree(S->px); S->px = V; S->capas--; *masc = M; return 1;
}
static uint8_t *sv_mascara(struct svg *S, int c, int n, struct smat m, fx vw, fx vh, int depth)
{
    if (depth > 14) return 0;
    const char *u = sv_attr(S, c, "maskContentUnits"), *ty = sv_attr(S, c, "mask-type"); if (u && sv_eq(u, "objectBoundingBox")) { fx b[4]; if (!sv_mide(S, n, vw, vh, b)) return 0; struct smat z = { b[2] - b[0], 0, 0, b[3] - b[1], b[0], b[1] }; m = sm_mul(m, z); vw = vh = FX1; }
    uint32_t *V = sv_capa(S); if (!V) return 0;
    struct sstyle st; sv_estilo0(&st, 0); sv_estilo(S, c, &st, vw, vh); st.opacity = FX1; sv_children(S, c, m, &st, depth + 1, vw, vh);
    size_t N = (size_t)S->W * (size_t)S->H; uint8_t *M = (uint8_t *)kmalloc(N); int al = ty && sv_eq(ty, "alpha");
    if (M) for (size_t i = 0; i < N; i++) { uint32_t p = S->px[i]; M[i] = (uint8_t)(al ? p >> 24 : (((p >> 16) & 255) * 54 + ((p >> 8) & 255) * 183 + (p & 255) * 19) >> 8); }
    kfree(S->px); S->px = V; S->capas--; return M;
}
static struct smat sv_mat_nodo(struct svg *S, int n, struct smat m, fx vw, fx vh)
{
    const char *v; int vl; fx t[6];
    if (S->nd[n].dom && svg_g.gira) {
        fx b[4] = { 0, 0, vw, vh }; int r = svg_g.gira(S->nd[n].dom, b, t); if (r == 2) { if (!sv_mide(S, n, vw, vh, b)) b[0] = b[1] = b[2] = b[3] = 0; b[2] -= b[0]; b[3] -= b[1]; r = svg_g.gira(S->nd[n].dom, b, t); }
        if (r) { struct smat z = { t[0], t[1], t[2], t[3], t[4], t[5] }; return sm_mul(m, z); }
    }
    if (S->nd[n].dom) { v = sv_attr(S, n, "transform"); return v ? sm_mul(m, sv_transform(v, sv_strlen(v))) : m; }
    return sv_prop(S, n, "transform", &v, &vl) ? sm_mul(m, sv_transform(v, vl)) : m;
}
/* lo de dentro de un nodo, ya con su estilo y su sitio */
static void sv_dibuja(struct svg *S, int n, struct smat m, const struct sstyle *st, int depth, fx vw, fx vh)
{
    const char *nm = S->nd[n].name;
    if (sv_eq(nm, "svg")) {                                             /* anidado: con sitio y viewBox propios */
        fx w = sv_alen(S, n, "width", vw, vw), h = sv_alen(S, n, "height", vh, vh), bw, bh; struct smat t = { FX1, 0, 0, FX1, sv_alen(S, n, "x", vw, 0), sv_alen(S, n, "y", vh, 0) };
        if (w <= 0 || h <= 0) return;
        t = sm_mul(t, sv_encaja(sv_attr(S, n, "viewBox"), sv_attr(S, n, "preserveAspectRatio"), w, h, &bw, &bh)); sv_children(S, n, sm_mul(m, t), st, depth, bw, bh); return;
    }
    if (sv_eq(nm, "use")) {
        const char *h = sv_attr(S, n, "href"); int t = h && *h == '#' ? sv_find_id(S, h + 1, sv_strlen(h + 1)) : -1; if (t < 0) return;
        for (int q = n; q >= 0; q = S->nd[q].parent) if (q == t) return;
        struct smat tr = { FX1, 0, 0, FX1, sv_alen(S, n, "x", vw, 0), sv_alen(S, n, "y", vh, 0) }; m = sm_mul(m, tr); int de = S->hit_de; if (S->hit_de < 0) S->hit_de = n;
        if (sv_eq(S->nd[t].name, "symbol") || sv_eq(S->nd[t].name, "svg")) {
            fx w = sv_alen(S, n, "width", vw, -1), hh = sv_alen(S, n, "height", vh, -1), v[4], bw, bh; const char *vb = sv_attr(S, t, "viewBox"); int hay = sv_viewbox(vb, v);
            if (w < 0) w = sv_eq(S->nd[t].name, "svg") ? sv_alen(S, t, "width", vw, vw) : vw;
            if (hh < 0) hh = sv_eq(S->nd[t].name, "svg") ? sv_alen(S, t, "height", vh, vh) : vh;
            struct sstyle q = *st; sv_estilo(S, t, &q, vw, vh); if (hay) m = sm_mul(m, sv_encaja(vb, sv_attr(S, t, "preserveAspectRatio"), w, hh, &bw, &bh)); else { bw = w; bh = hh; }
            sv_children(S, t, m, &q, depth, bw, bh);
        } else sv_draw(S, t, m, *st, depth + 2, vw, vh);
        S->hit_de = de; return;
    }
    if (sv_eq(nm, "text")) { sv_texto(S, n, &m, st, vw, vh, depth); return; }
    if (sv_eq(nm, "image")) { sv_imagen(S, n, &m, st, vw, vh); return; }
    int f = sv_figura(S, n, S->modo == 2 ? sv_res(&m) * 8 : sv_res(&m), vw, vh); if (!f) { sv_children(S, n, m, st, depth, vw, vh); return; }
    struct sstyle q = *st; if (f == 2) q.fill.kind = 0;
    int puntas = !S->enclip && !S->modo && (q.mk[0] || q.mk[1] || q.mk[2]) && !st->hidden; struct svg A; A.pts = 0;
    if (puntas) { A = *S; if (q.dash) { fx *p = (fx *)kmalloc((size_t)(S->np + 1) * 2 * sizeof(fx)); uint8_t *v = (uint8_t *)kmalloc((size_t)S->np + 1); struct ssub *b = (struct ssub *)kmalloc((size_t)(S->nsub + 1) * sizeof *b); if (p && v && b) { memcpy(p, S->pts, (size_t)S->np * 2 * sizeof(fx)); memcpy(v, S->vt, (size_t)S->np); memcpy(b, S->sub, (size_t)S->nsub * sizeof *b); A.pts = p; A.vt = v; A.sub = b; } else { if (p) kfree(p); if (v) kfree(v); if (b) kfree(b); puntas = 0; } } }
    sv_shape_paint(S, n, &m, &q, vw, vh, depth);
    if (puntas) {
        if (q.dash) { if (S->pts) kfree(S->pts); if (S->vt) kfree(S->vt); if (S->sub) kfree(S->sub); S->pts = A.pts; S->vt = A.vt; S->sub = A.sub; S->np = S->pcap = A.np; S->nsub = S->scap = A.nsub; }
        sv_puntas(S, &m, &q, vw, vh, depth);
    }
}
static void sv_draw(struct svg *S, int n, struct smat m, struct sstyle st, int depth, fx vw, fx vh)
{
    static const char *const NO[] = { "defs", "symbol", "clipPath", "mask", "linearGradient", "radialGradient", "style", "title", "desc", "metadata", "pattern", "filter", "marker", "script", "foreignObject", 0 };
    const char *nm = S->nd[n].name, *v; int vl; if (depth > 40 || ++S->nodes_drawn > 400000) return;
    for (int i = 0; NO[i]; i++) if (sv_eq(nm, NO[i])) return;
    if (sv_prop(S, n, "display", &v, &vl) && sv_eqn(v, vl, "none")) return;
    fx op0 = st.opacity; if (S->modo != 2 || depth != 1) m = sv_mat_nodo(S, n, m, vw, vh);
    sv_estilo(S, n, &st, vw, vh);
    if (S->modo == 2) { sv_dibuja(S, n, m, &st, depth, vw, vh); return; }
    if (st.opacity <= 0 && !S->modo) return;
    int cl = -1, ma = -1, R[4] = { S->cx0, S->cy0, S->cx1, S->cy1 }; uint8_t *M = 0, *K = 0;
    if (sv_prop(S, n, "clip-path", &v, &vl)) cl = sv_ref(S, v, vl);
    if (!S->modo && !S->enclip && sv_prop(S, n, "mask", &v, &vl)) ma = sv_ref(S, v, vl);
    if (cl >= 0 && sv_eq(S->nd[cl].name, "clipPath") && !sv_recorte(S, cl, n, m, vw, vh, &M, depth)) goto fin;
    if (ma >= 0 && sv_eq(S->nd[ma].name, "mask")) { K = sv_mascara(S, ma, n, m, vw, vh, depth); if (!K) goto fin; }
    int hijos = S->nd[n].first >= 0 && S->nd[S->nd[n].first].next >= 0, junto = !S->modo && hijos && st.opacity < FX1 && !sv_eq(nm, "text");      /* un grupo medio transparente se funde entero */
    if (M && K) { size_t N = (size_t)S->W * (size_t)S->H; for (size_t i = 0; i < N; i++) M[i] = (uint8_t)(M[i] * K[i] / 255); kfree(K); K = 0; } else if (K) { M = K; K = 0; }
    uint32_t *V = M || junto ? sv_capa(S) : 0;
    if (V) { fx op = st.opacity; st.opacity = FX1; (void)op0; sv_dibuja(S, n, m, &st, depth, vw, vh); sv_capa_fin(S, V, op, M); } else sv_dibuja(S, n, m, &st, depth, vw, vh);
fin:
    if (M) kfree(M);
    if (K) kfree(K);
    S->cx0 = R[0]; S->cy0 = R[1]; S->cx1 = R[2]; S->cy1 = R[3];
}
static void sv_suelta(struct svg *S)
{
    void *q[] = { S->px, S->part, S->diff, S->ed, S->pts, S->vt, S->sub, S->rules, S->nd, S->at, S->buf, S->ids };
    for (unsigned i = 0; i < sizeof q / sizeof *q; i++) if (q[i]) kfree(q[i]);
    kfree(S);
}
