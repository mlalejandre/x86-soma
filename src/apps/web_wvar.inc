/* SOMA_995_LETRAS (incluido en web_wfont.c): fuentes variables y contornos PostScript.
 *   wff_instancia  de una fuente con ejes (fvar + gvar: grosor, tamano optico, inclinacion...) saca otra normal, con los puntos ya movidos al sitio que toca
 *   wff_cff        de una fuente OpenType con contornos CFF o CFF2 (curvas cubicas) saca una TrueType (cuadraticas), que es lo que dibuja vfont.h
 * Todo en enteros (16.16) y mirando que nada se salga: los datos vienen de Internet. */
static int64_t s_dx[WFF_MAX_PTS + 8], s_dy[WFF_MAX_PTS + 8];             /* lo que se mueve cada punto, en 16.16 */
static uint8_t s_toca[WFF_MAX_PTS + 8]; static int32_t s_tx[WFF_MAX_PTS + 8], s_ty[WFF_MAX_PTS + 8]; static uint16_t s_pn[WFF_MAX_PTS + 8], s_pc[WFF_MAX_PTS + 8];
#define EJ_MAX 16
struct ejes { int n; uint32_t tag[EJ_MAX]; int32_t mn[EJ_MAX], df[EJ_MAX], mx[EJ_MAX]; };
static int sf_abre(struct sf *s, const uint8_t *d, uint32_t n)
{
    s->n = 0; if (n < 12) return 0;
    uint32_t nt = be16(d + 4); if (!nt || nt > WFF_MAXT || 12 + 16 * nt > n) return 0;
    for (uint32_t i = 0; i < nt; i++) { const uint8_t *r = d + 12 + 16 * i; uint32_t off = be32(r + 8), len = be32(r + 12); if (off > n || len > n - off) return 0; struct tab *t = &s->t[s->n++]; t->tag = be32(r); t->d = d + off; t->len = len; t->own = 0; }
    return 1;
}
static void sf_quita(struct sf *s, uint32_t tag) { for (int i = 0; i < s->n; i++) if (s->t[i].tag == tag) { if (s->t[i].own) kfree(s->t[i].own); s->t[i] = s->t[--s->n]; return; } }
static void sf_cambia(struct sf *s, uint32_t tag, uint8_t *d, uint32_t n) { struct tab *t = sf_find(s, tag); if (!t) { if (s->n >= WFF_MAXT) { kfree(d); return; } t = &s->t[s->n++]; t->tag = tag; t->own = 0; } if (t->own) kfree(t->own); t->own = d; t->d = d; t->len = n; }
static int ejes_lee(struct sf *s, struct ejes *e)
{
    e->n = 0; struct tab *t = sf_find(s, TAG('f', 'v', 'a', 'r')); if (!t || t->len < 16) return 0;
    uint32_t o = be16(t->d + 4), k = be16(t->d + 8), z = be16(t->d + 10); if (z < 20 || k == 0 || k > EJ_MAX || o + k * z > t->len) return 0;
    for (uint32_t i = 0; i < k; i++) { const uint8_t *p = t->d + o + i * z; e->tag[i] = be32(p); e->mn[i] = (int32_t)be32(p + 4); e->df[i] = (int32_t)be32(p + 8); e->mx[i] = (int32_t)be32(p + 12); if (e->mn[i] > e->df[i] || e->df[i] > e->mx[i]) return 0; }
    return e->n = (int)k;
}
/* los ejes de una fuente: cuantos hay; mn, df y mx en 16.16 */
int wff_ejes(const uint8_t *d, uint32_t n, uint32_t *tag, int32_t *mn, int32_t *df, int32_t *mx, int max)
{
    struct sf s; struct ejes e; if (!sf_abre(&s, d, n) || !ejes_lee(&s, &e) || !sf_find(&s, TAG('g', 'v', 'a', 'r'))) return 0;
    for (int i = 0; i < e.n && i < max; i++) { tag[i] = e.tag[i]; mn[i] = e.mn[i]; df[i] = e.df[i]; mx[i] = e.mx[i]; }
    return e.n < max ? e.n : max;
}
/* donde cae cada eje, de -1 a 1 en 2.14, con las curvas de avar */
static void ejes_norma(struct sf *s, const struct ejes *e, const uint32_t *tag, const int32_t *val, int nv, int32_t *c)
{
    for (int i = 0; i < e->n; i++) {
        int32_t v = e->df[i]; for (int k = 0; k < nv; k++) if (tag[k] == e->tag[i]) v = val[k];
        if (v < e->mn[i]) v = e->mn[i];
        if (v > e->mx[i]) v = e->mx[i];
        c[i] = v < e->df[i] ? (int32_t)(-((int64_t)(e->df[i] - v) << 14) / (e->df[i] - e->mn[i])) : v > e->df[i] ? (int32_t)(((int64_t)(v - e->df[i]) << 14) / (e->mx[i] - e->df[i])) : 0;
    }
    struct tab *t = sf_find(s, TAG('a', 'v', 'a', 'r')); if (!t || t->len < 8 || be16(t->d + 6) != (uint32_t)e->n) return;
    struct rd r = { t->d, t->len, 8, 0 };
    for (int i = 0; i < e->n; i++) {
        uint32_t k = r16(&r); int32_t a0 = 0, b0 = 0, v = c[i], res = v; int ya = 0;
        for (uint32_t j = 0; j < k && !r.err; j++) { int32_t a = rs16(&r), b = rs16(&r); if (!ya) { if (v == a) { res = b; ya = 1; } else if (v < a) { res = j && a > a0 ? b0 + (int32_t)((int64_t)(v - a0) * (b - b0) / (a - a0)) : b; ya = 1; } } a0 = a; b0 = b; }
        if (!r.err && k) c[i] = res;
    }
}
void wff_norma(const uint8_t *d, uint32_t n, const int32_t *v, int32_t *c) { struct sf s; struct ejes e; if (sf_abre(&s, d, n) && ejes_lee(&s, &e)) ejes_norma(&s, &e, e.tag, v, e.n, c); }
/* cuanto pesa una zona (pico, y principio y fin si los trae) en el sitio c: 16.16 */
static int64_t zona_peso(const int32_t *pico, const int32_t *ini, const int32_t *fin, const int32_t *c, int n)
{
    int64_t s = 65536;
    for (int i = 0; i < n; i++) {
        int32_t p = pico[i], v = c[i], a = ini ? ini[i] : p < 0 ? p : 0, b = fin ? fin[i] : p > 0 ? p : 0;
        if (!p || v == p) continue;
        if (ini && (a > p || p > b || (a < 0 && b > 0))) continue;
        if (v <= a || v >= b) return 0;
        s = v < p ? s * (v - a) / (p - a) : s * (b - v) / (b - p);
    }
    return s;
}
static uint32_t puntos_lee(struct rd *r, uint16_t *o, uint32_t max)      /* lista de puntos; 0 = todos */
{
    uint32_t n = r8(r), k = 0, v = 0; if (n & 0x80) n = (n & 0x7F) << 8 | r8(r);
    if (n > max) { r->err = 1; return 0; }
    while (k < n && !r->err) { uint32_t c = r8(r), m = (c & 0x7F) + 1; while (m-- && k < n) { v += c & 0x80 ? r16(r) : r8(r); o[k++] = (uint16_t)v; } }
    return n;
}
static void deltas_lee(struct rd *r, int32_t *o, uint32_t n)
{
    uint32_t k = 0;
    while (k < n && !r->err) { uint32_t c = r8(r), m = (c & 0x3F) + 1; while (m-- && k < n) o[k++] = c & 0x80 ? 0 : c & 0x40 ? rs16(r) : (int32_t)(int8_t)r8(r); }
    if (r->err) for (; k < n; k++) o[k] = 0;
}
/* lo que se mueve un punto que no sale en la lista, entre dos que si (a y b, en su contorno) */
static int64_t entre(int32_t x, int32_t xa, int32_t xb, int32_t da, int32_t db, int64_t s)
{
    if (xa > xb) { int32_t t = xa; xa = xb; xb = t; t = da; da = db; db = t; }
    if (xa == xb) return da == db ? da * s : 0;
    if (x <= xa) return da * s;
    if (x >= xb) return db * s;
    return da * s + (int64_t)(db - da) * s * (x - xa) / (xb - xa);
}
/* suma en s_dx, s_dy lo que gvar dice para el glifo g (np puntos con los 4 fantasma; contornos en s_end, o nc = 0 si es compuesto) */
static void gvar_suma(const struct tab *gv, uint32_t g, const int32_t *c, int nej, uint32_t np, int nc)
{
    memset(s_dx, 0, np * sizeof *s_dx); memset(s_dy, 0, np * sizeof *s_dy);
    if (gv->len < 20 || be16(gv->d + 4) != (uint32_t)nej || g >= be16(gv->d + 12)) return;
    uint32_t nsh = be16(gv->d + 6), osh = be32(gv->d + 8), fl = be16(gv->d + 14), oda = be32(gv->d + 16), a, b;
    if (fl & 1) { if (20 + 4 * g + 8 > gv->len) return; a = be32(gv->d + 20 + 4 * g); b = be32(gv->d + 24 + 4 * g); } else { if (20 + 2 * g + 4 > gv->len) return; a = be16(gv->d + 20 + 2 * g) * 2; b = be16(gv->d + 22 + 2 * g) * 2; }
    if (b <= a || oda > gv->len || b > gv->len - oda) return;
    const uint8_t *d = gv->d + oda + a; uint32_t n = b - a; struct rd h = { d, n, 0, 0 };
    uint32_t cnt = r16(&h), od = r16(&h), nsp = 0; if (od > n) return;
    struct rd q = { d, n, od, 0 }; static uint16_t comun[WFF_MAX_PTS + 8]; if (cnt & 0x8000) nsp = puntos_lee(&q, comun, np);
    uint32_t pos = q.o; cnt &= 0xFFF;
    for (uint32_t t = 0; t < cnt && !h.err; t++) {
        uint32_t sz = r16(&h), ix = r16(&h); int32_t pk[EJ_MAX], in[EJ_MAX], fi[EJ_MAX];
        if (ix & 0x8000) for (int i = 0; i < nej; i++) pk[i] = rs16(&h);
        else { uint32_t k = ix & 0xFFF; if (k >= nsh || osh + (k + 1) * (uint32_t)nej * 2 > gv->len) return; for (int i = 0; i < nej; i++) pk[i] = (int16_t)be16(gv->d + osh + (k * (uint32_t)nej + (uint32_t)i) * 2); }
        if (ix & 0x4000) { for (int i = 0; i < nej; i++) in[i] = rs16(&h); for (int i = 0; i < nej; i++) fi[i] = rs16(&h); }
        if (sz > n - pos) return;
        struct rd v = { d, pos + sz, pos, 0 }; pos += sz;
        int64_t s = h.err ? 0 : zona_peso(pk, ix & 0x4000 ? in : 0, ix & 0x4000 ? fi : 0, c, nej); if (!s) continue;
        const uint16_t *P = comun; uint32_t k = nsp; if (ix & 0x2000) { k = puntos_lee(&v, s_pn, np); P = s_pn; }
        uint32_t m = k ? k : np; deltas_lee(&v, s_tx, m); deltas_lee(&v, s_ty, m); if (v.err) continue;
        if (!k) { for (uint32_t i = 0; i < np; i++) { s_dx[i] += s_tx[i] * s; s_dy[i] += s_ty[i] * s; } continue; }
        if (!nc) { for (uint32_t i = 0; i < k; i++) if (P[i] < np) { s_dx[P[i]] += s_tx[i] * s; s_dy[P[i]] += s_ty[i] * s; } continue; }
        memset(s_toca, 0, np); for (uint32_t i = 0; i < k; i++) if (P[i] < np) { s_toca[P[i]] = 1; s_pc[P[i]] = (uint16_t)i; s_dx[P[i]] += s_tx[i] * s; s_dy[P[i]] += s_ty[i] * s; }
        for (int e = 0, i0 = 0; e < nc; i0 = s_end[e] + 1, e++) {        /* los demas del contorno, entre sus vecinos movidos */
            int i1 = s_end[e], pr = -1; for (int i = i0; i <= i1; i++) if (s_toca[i]) { pr = i; break; }
            if (pr < 0) continue;
            int ant = pr;
            for (int i = pr + 1, vu = 0; ; i++) {
                if (i > i1) { i = i0; vu = 1; }
                if (s_toca[i]) { ant = i; if (i == pr) break; continue; }
                int sig = i; do { sig = sig >= i1 ? i0 : sig + 1; } while (!s_toca[sig]);
                s_dx[i] += entre(s_px[i], s_px[ant], s_px[sig], s_tx[s_pc[ant]], s_tx[s_pc[sig]], s); s_dy[i] += entre(s_py[i], s_py[ant], s_py[sig], s_ty[s_pc[ant]], s_ty[s_pc[sig]], s); (void)vu;
            }
        }
    }
}
static int32_t red16(int64_t v) { return (int32_t)((v + 32768) >> 16); }
/* escribe el glifo que hay en s_px, s_py, s_on, s_end */
static int32_t glifo_pon(struct ob *g, int nc)                          /* devuelve su x minima */
{
    if (nc <= 0) return 0;
    int np = s_end[nc - 1] + 1; int32_t x0 = 32767, y0 = 32767, x1 = -32768, y1 = -32768;
    for (int i = 0; i < np; i++) { if (s_px[i] < x0) x0 = s_px[i]; if (s_px[i] > x1) x1 = s_px[i]; if (s_py[i] < y0) y0 = s_py[i]; if (s_py[i] > y1) y1 = s_py[i]; }
    ob16(g, (uint32_t)nc); ob16(g, (uint32_t)x0); ob16(g, (uint32_t)y0); ob16(g, (uint32_t)x1); ob16(g, (uint32_t)y1); for (int i = 0; i < nc; i++) ob16(g, s_end[i]);
    ob16(g, 0); ob_need(g, (uint32_t)np * 5 + 4); if (g->err) return 0;
    uint8_t *o = g->p + g->len; for (int i = 0; i < np; i++) *o++ = s_on[i] & 1;
    for (int k = 0; k < 2; k++) { const int32_t *v = k ? s_py : s_px; int32_t a = 0; for (int i = 0; i < np; i++) { put16(o, (uint32_t)(v[i] - a)); a = v[i]; o += 2; } }
    g->len = (uint32_t)(o - g->p); while (g->len & 3) g->p[g->len++] = 0;
    return x0;
}
static void loca_pon(struct ob *l, uint32_t v) { ob16(l, v >> 16); ob16(l, v); }
static int glifo_lee(const uint8_t *d, uint32_t n)                       /* simple: a s_px...; cuantos contornos, 0 vacio, -1 compuesto, -2 mal */
{
    struct rd r = { d, n, 0, 0 }; int nc = rs16(&r); r.o = 10; if (nc < 0) return -1;
    if (!nc) return 0;
    if (nc > 4096) return -2;
    int np = 0; for (int i = 0; i < nc; i++) { s_end[i] = (uint16_t)r16(&r); if (s_end[i] + 1 <= np && i) return -2; np = s_end[i] + 1; }
    rskip(&r, r16(&r)); if (r.err || np > WFF_MAX_PTS) return -2;
    static uint8_t f[WFF_MAX_PTS]; for (int i = 0; i < np && !r.err;) { uint32_t v = r8(&r); f[i++] = (uint8_t)v; if (v & 8) { uint32_t k = r8(&r); while (k-- && i < np) f[i++] = (uint8_t)v; } }
    int32_t v = 0; for (int i = 0; i < np; i++) { if (f[i] & 2) { int32_t k = (int32_t)r8(&r); v += f[i] & 16 ? k : -k; } else if (!(f[i] & 16)) v += rs16(&r); s_px[i] = v; s_on[i] = f[i] & 1; }
    v = 0; for (int i = 0; i < np; i++) { if (f[i] & 4) { int32_t k = (int32_t)r8(&r); v += f[i] & 32 ? k : -k; } else if (!(f[i] & 32)) v += rs16(&r); s_py[i] = v; }
    return r.err ? -2 : nc;
}
static int cabeceras(struct sf *s, uint32_t ng, uint8_t *hm)              /* loca larga y un ancho por glifo */
{
    struct tab *th = sf_find(s, T_HEAD), *hh = sf_find(s, T_HHEA); if (!th || th->len < 54 || !hh || hh->len < 36) { kfree(hm); return WFF_E_TABLES; }
    uint8_t *a = (uint8_t *)kmalloc(th->len), *b = (uint8_t *)kmalloc(hh->len); if (!a || !b) { if (a) kfree(a); if (b) kfree(b); kfree(hm); return WFF_E_MEM; }
    memcpy(a, th->d, th->len); put16(a + 50, 1); memcpy(b, hh->d, hh->len); put16(b + 34, ng); uint32_t la = th->len, lb = hh->len;
    sf_cambia(s, T_HEAD, a, la); sf_cambia(s, T_HHEA, b, lb); sf_cambia(s, T_HMTX, hm, ng * 4); return WFF_OK;
}
/* val: el sitio de cada eje (16.16); los que no se digan, en el suyo */
int wff_instancia(const uint8_t *in, uint32_t n, const uint32_t *tag, const int32_t *val, int nv, uint8_t **out, uint32_t *out_n)
{
    struct sf s; struct ejes e; int32_t c[EJ_MAX]; *out = 0; *out_n = 0; if (!sf_abre(&s, in, n) || !ejes_lee(&s, &e)) return WFF_E_TABLES;
    struct tab *gv = sf_find(&s, TAG('g', 'v', 'a', 'r')), *gl = sf_find(&s, T_GLYF), *lo = sf_find(&s, T_LOCA), *mp = sf_find(&s, T_MAXP), *hm = sf_find(&s, T_HMTX), *hh = sf_find(&s, T_HHEA), *hd = sf_find(&s, T_HEAD);
    if (!gv || !gl || !lo || !mp || !hm || !hh || !hd || mp->len < 6 || hh->len < 36 || hd->len < 54) return WFF_E_TABLES;
    ejes_norma(&s, &e, tag, val, nv, c);
    uint32_t ng = be16(mp->d + 4), nh = be16(hh->d + 34); int largo = be16(hd->d + 50) != 0; struct ob g = {0}, l = {0}; uint8_t *h = (uint8_t *)kmalloc((size_t)ng * 4 + 4); if (!h) return WFF_E_MEM;
    if (!nh || nh > ng || hm->len < nh * 4) { kfree(h); return WFF_E_TABLES; }
    ob_need(&g, gl->len * 2 < WFF_MAX_OUT ? gl->len * 2 : gl->len);
    for (uint32_t i = 0; i < ng && !g.err && !l.err; i++) {
        uint32_t a = 0, b = 0, adv = be16(hm->d + (i < nh ? i : nh - 1) * 4), lsb = i < nh ? be16(hm->d + i * 4 + 2) : nh * 4 + (i - nh) * 2 + 2 <= hm->len ? be16(hm->d + nh * 4 + (i - nh) * 2) : 0;
        if (largo ? i * 4 + 8 <= lo->len : i * 2 + 4 <= lo->len) { a = largo ? be32(lo->d + i * 4) : be16(lo->d + i * 2) * 2; b = largo ? be32(lo->d + i * 4 + 4) : be16(lo->d + i * 2 + 2) * 2; }
        loca_pon(&l, g.len);
        int nc = b > a && b <= gl->len ? glifo_lee(gl->d + a, b - a) : 0; const uint8_t *q = gl->d + a; uint32_t qn = b - a, np;
        if (nc >= 0) {
            np = nc ? s_end[nc - 1] + 1u : 0; if (np + 4 > WFF_MAX_PTS) { nc = 0; np = 0; }
            for (int k = 0; k < 4; k++) s_px[np + (uint32_t)k] = s_py[np + (uint32_t)k] = 0;
            s_px[np + 1] = (int32_t)adv; gvar_suma(gv, i, c, e.n, np + 4, nc ? nc : 0);
            for (uint32_t k = 0; k < np; k++) { s_px[k] += red16(s_dx[k]); s_py[k] += red16(s_dy[k]); }
            lsb = (uint32_t)glifo_pon(&g, nc);
        } else if (nc == -1) {
            uint32_t p[64]; np = 0; struct rd r = { q, qn, 10, 0 }; uint32_t f;
            do { p[np] = r.o; f = r16(&r); r16(&r); rskip(&r, f & 1 ? 4 : 2); rskip(&r, f & 8 ? 2 : f & 0x40 ? 4 : f & 0x80 ? 8 : 0); np++; } while ((f & 0x20) && !r.err && np < 64);
            if (r.err) np = 0;
            gvar_suma(gv, i, c, e.n, np + 4, 0); if (np) obn(&g, q, 10);
            for (uint32_t k = 0; k < np; k++) {
                r.o = p[k]; r.err = 0; f = r16(&r); uint32_t gi = r16(&r); int32_t x, y; if (f & 1) { x = rs16(&r); y = rs16(&r); } else { x = f & 2 ? (int8_t)r8(&r) : (int32_t)r8(&r); y = f & 2 ? (int8_t)r8(&r) : (int32_t)r8(&r); }
                if (f & 2) { x += red16(s_dx[k]); y += red16(s_dy[k]); }
                ob16(&g, (f | 1) & ~0x100u); ob16(&g, gi); ob16(&g, (uint32_t)x); ob16(&g, (uint32_t)y); obn(&g, q + r.o, f & 8 ? 2 : f & 0x40 ? 4 : f & 0x80 ? 8 : 0);
            }
            while (g.len & 3) obn(&g, (const uint8_t *)"", 1);
        } else { np = 0; memset(s_dx, 0, 32); }
        int32_t w = (int32_t)adv + red16(s_dx[np + 1]) - red16(s_dx[np]); if (w < 0) w = 0;
        put16(h + i * 4, (uint32_t)w); put16(h + i * 4 + 2, lsb);
    }
    loca_pon(&l, g.len);
    int rc = g.err ? g.err : l.err; if (rc) { if (g.p) kfree(g.p); if (l.p) kfree(l.p); kfree(h); return rc; }
    if (!g.p) { ob_need(&g, 4); if (g.err) { kfree(h); if (l.p) kfree(l.p); return g.err; } }
    if ((rc = cabeceras(&s, ng, h))) { kfree(g.p); kfree(l.p); sf_free(&s); return rc; }
    sf_cambia(&s, T_GLYF, g.p, g.len); sf_cambia(&s, T_LOCA, l.p, l.len);
    static const char FUERA[][5] = { "gvar", "fvar", "avar", "HVAR", "VVAR", "MVAR", "STAT", "cvar", "name", "post", "DSIG", "fpgm", "prep", "cvt ", "gasp" };
    for (unsigned i = 0; i < sizeof FUERA / 5; i++) sf_quita(&s, TAG(FUERA[i][0], FUERA[i][1], FUERA[i][2], FUERA[i][3]));
    rc = sf_build(&s, 0x00010000u, out, out_n); sf_free(&s); return rc;
}

/* ---------------------------------------------------------------- CFF y CFF2 */
struct cidx { const uint8_t *d; uint32_t n, off, sz, dat, len; };           /* un INDEX: n elementos */
static uint32_t cf_n(const uint8_t *p, uint32_t k) { uint32_t v = 0; while (k--) v = v << 8 | *p++; return v; }
static uint32_t cidx_lee(struct cidx *x, const uint8_t *d, uint32_t len, uint32_t o, int v2)    /* devuelve donde acaba; 0 = mal */
{
    x->n = 0; x->d = d; x->len = len; uint32_t h = v2 ? 4 : 2; if (o > len || len - o < h) return 0;
    x->n = v2 ? be32(d + o) : be16(d + o); if (!x->n) return o + h;
    if (len - o < h + 1) return 0;
    x->sz = d[o + h]; x->off = o + h + 1; if (x->sz < 1 || x->sz > 4 || x->n > 70000 || (uint64_t)(x->n + 1) * x->sz > len - x->off) return 0;
    x->dat = x->off + (x->n + 1) * x->sz - 1; uint32_t f = cf_n(d + x->off + x->n * x->sz, x->sz); if (f > len - x->dat) return 0;
    return x->dat + f;
}
static const uint8_t *cidx_el(const struct cidx *x, uint32_t i, uint32_t *n)
{
    *n = 0; if (i >= x->n) return 0;
    uint32_t a = cf_n(x->d + x->off + i * x->sz, x->sz), b = cf_n(x->d + x->off + (i + 1) * x->sz, x->sz); if (a < 1 || b < a || b > x->len - x->dat) return 0;
    *n = b - a; return x->d + x->dat + a;
}
/* un DICT: el operador op (los de dos bytes, 1200 + x): hasta max numeros enteros; cuantos */
static int cf_dict(const uint8_t *d, uint32_t n, uint32_t op, int32_t *v, int max)
{
    int32_t p[48]; int k = 0;
    for (uint32_t i = 0; i < n;) {
        uint32_t b = d[i++];
        if (b <= 24 && b != 22 && b != 23) { uint32_t o = b; if (b == 12) { if (i >= n) return 0; o = 1200 + d[i++]; } if (o == op) { int m = k < max ? k : max; for (int j = 0; j < m; j++) v[j] = p[k - m + j]; return m; } k = 0; continue; }
        int32_t x = 0;
        if (b == 28) { if (n - i < 2) return 0; x = (int16_t)be16(d + i); i += 2; } else if (b == 29) { if (n - i < 4) return 0; x = (int32_t)be32(d + i); i += 4; }
        else if (b == 30) { while (i < n) { uint32_t c = d[i++]; if ((c & 15) == 15 || c >> 4 == 15) break; } }
        else if (b >= 32 && b <= 246) x = (int32_t)b - 139; else if (b >= 247 && b <= 250) { if (i >= n) return 0; x = (int32_t)(b - 247) * 256 + d[i++] + 108; } else if (b >= 251 && b <= 254) { if (i >= n) return 0; x = -(int32_t)(b - 251) * 256 - d[i++] - 108; }
        if (k < 48) p[k++] = x;
    }
    return 0;
}
struct cf2 { struct cidx gs, ls; int32_t p[520]; int np, hints, ancho, nc, n, abierto, mal, pasos, v2, reg; int32_t x, y; const uint8_t *vs; uint32_t vsn; };    /* p: la pila, en 16.16 */
static void cf_punto(struct cf2 *f, int32_t x, int32_t y, int en) { if (f->n >= WFF_MAX_PTS - 8) { f->mal = 1; return; } s_px[f->n] = (x + 32768) >> 16; s_py[f->n] = (y + 32768) >> 16; s_on[f->n++] = (uint8_t)en; }
static void cf_cierra(struct cf2 *f)
{
    if (!f->abierto) return;
    f->abierto = 0; int i0 = f->nc ? s_end[f->nc - 1] + 1 : 0; if (f->n - i0 > 1 && s_px[f->n - 1] == s_px[i0] && s_py[f->n - 1] == s_py[i0] && s_on[f->n - 1]) f->n--;
    if (f->n - i0 < 2) { f->n = i0; return; }
    if (f->nc >= 4000) { f->mal = 1; return; }
    s_end[f->nc++] = (uint16_t)(f->n - 1);
}
static void cf_mueve(struct cf2 *f, int32_t dx, int32_t dy) { cf_cierra(f); f->x += dx; f->y += dy; cf_punto(f, f->x, f->y, 1); f->abierto = 1; }
static void cf_linea(struct cf2 *f, int32_t dx, int32_t dy) { f->x += dx; f->y += dy; cf_punto(f, f->x, f->y, 1); }
static void cf_curva(struct cf2 *f, int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t g)      /* cubica -> una o varias cuadraticas */
{
    int64_t x0 = f->x, y0 = f->y, x1 = x0 + a, y1 = y0 + b, x2 = x1 + c, y2 = y1 + d, x3 = x2 + e, y3 = y2 + g, ex = x3 - 3 * x2 + 3 * x1 - x0, ey = y3 - 3 * y2 + 3 * y1 - y0; if (ex < 0) ex = -ex; if (ey < 0) ey = -ey;
    int64_t er = (ex > ey ? ex : ey) >> 16; int k = er < 8 ? 1 : er < 60 ? 2 : er < 210 ? 3 : 4;                       /* el error es ex * 0,048 / k^3: menos de media unidad */
    int64_t ax = x0, ay = y0;
    for (int i = 1; i <= k; i++) {
        int64_t t = 65536 * i / k, u = 65536 - t, t2 = t * t >> 16, u2 = u * u >> 16, B0 = u2 * u >> 16, B1 = 3 * (u2 * t >> 16), B2 = 3 * (u * t2 >> 16), B3 = t2 * t >> 16, bx, by;
        if (i == k) { bx = x3; by = y3; } else { bx = (x0 * B0 + x1 * B1 + x2 * B2 + x3 * B3) >> 16; by = (y0 * B0 + y1 * B1 + y2 * B2 + y3 * B3) >> 16; }
        /* tangentes en los dos extremos del trozo -> su punto de control: (3*(c1+c2) - p0 - p3)/4 con los controles de la cubica recortada */
        int64_t s = 65536 * (i - 1) / k, h = t - s, us = 65536 - s;
        int64_t dax = ((x1 - x0) * (us * us >> 16) + 2 * (x2 - x1) * (us * s >> 16) + (x3 - x2) * (s * s >> 16)) >> 16, day = ((y1 - y0) * (us * us >> 16) + 2 * (y2 - y1) * (us * s >> 16) + (y3 - y2) * (s * s >> 16)) >> 16;
        int64_t dbx = ((x1 - x0) * u2 + 2 * (x2 - x1) * (u * t >> 16) + (x3 - x2) * t2) >> 16, dby = ((y1 - y0) * u2 + 2 * (y2 - y1) * (u * t >> 16) + (y3 - y2) * t2) >> 16;
        int64_t c1x = ax + (dax * h >> 16), c1y = ay + (day * h >> 16), c2x = bx - (dbx * h >> 16), c2y = by - (dby * h >> 16);
        cf_punto(f, (int32_t)((3 * (c1x + c2x) - ax - bx) / 4), (int32_t)((3 * (c1y + c2y) - ay - by) / 4), 0); cf_punto(f, (int32_t)bx, (int32_t)by, 1); ax = bx; ay = by;
    }
    f->x = (int32_t)x3; f->y = (int32_t)y3;
}
static int cf_corre(struct cf2 *f, const uint8_t *d, uint32_t n, int prof)   /* 1 = ha llegado a endchar */
{
#define P(i) (f->p[i])
    for (uint32_t i = 0; i < n && !f->mal;) {
        uint32_t b = d[i++]; if (++f->pasos > 200000) { f->mal = 1; return 1; }
        if (b >= 32 || b == 28) {
            int32_t v; if (b == 28) { if (n - i < 2) return 1; v = (int32_t)((uint32_t)(int32_t)(int16_t)be16(d + i) << 16); i += 2; } else if (b < 247) v = ((int32_t)b - 139) * 65536; else if (b < 251) { if (i >= n) return 1; v = ((int32_t)(b - 247) * 256 + d[i++] + 108) * 65536; } else if (b < 255) { if (i >= n) return 1; v = (-(int32_t)(b - 251) * 256 - d[i++] - 108) * 65536; } else { if (n - i < 4) return 1; v = (int32_t)be32(d + i); i += 4; }
            if (f->np < 513) P(f->np++) = v;
            continue;
        }
        int k = 0, m = f->np;
        switch (b) {
        case 1: case 3: case 18: case 23: f->hints += m / 2; f->ancho = 1; f->np = 0; break;
        case 19: case 20: f->hints += m / 2; f->ancho = 1; f->np = 0; i += (uint32_t)(f->hints + 7) / 8; break;
        case 21: if (m >= 2) cf_mueve(f, P(m - 2), P(m - 1)); f->ancho = 1; f->np = 0; break;
        case 22: if (m) cf_mueve(f, P(m - 1), 0); f->ancho = 1; f->np = 0; break;
        case 4: if (m) cf_mueve(f, 0, P(m - 1)); f->ancho = 1; f->np = 0; break;
        case 5: for (; k + 1 < m; k += 2) cf_linea(f, P(k), P(k + 1)); f->np = 0; break;
        case 6: case 7: for (int h = b == 6; k < m; k++, h = !h) cf_linea(f, h ? P(k) : 0, h ? 0 : P(k)); f->np = 0; break;
        case 8: for (; k + 5 < m; k += 6) cf_curva(f, P(k), P(k + 1), P(k + 2), P(k + 3), P(k + 4), P(k + 5)); f->np = 0; break;
        case 24: for (; k + 7 < m; k += 6) cf_curva(f, P(k), P(k + 1), P(k + 2), P(k + 3), P(k + 4), P(k + 5)); if (k + 1 < m) cf_linea(f, P(k), P(k + 1)); f->np = 0; break;
        case 25: for (; k + 7 < m; k += 2) cf_linea(f, P(k), P(k + 1)); if (k + 5 < m) cf_curva(f, P(k), P(k + 1), P(k + 2), P(k + 3), P(k + 4), P(k + 5)); f->np = 0; break;
        case 26: { int32_t x = 0; if (m & 1) x = P(k++); for (; k + 3 < m; k += 4) { cf_curva(f, x, P(k), P(k + 1), P(k + 2), 0, P(k + 3)); x = 0; } f->np = 0; break; }
        case 27: { int32_t y = 0; if (m & 1) y = P(k++); for (; k + 3 < m; k += 4) { cf_curva(f, P(k), y, P(k + 1), P(k + 2), P(k + 3), 0); y = 0; } f->np = 0; break; }
        case 30: case 31: for (int h = b == 31; k + 3 < m; k += 4, h = !h) { int32_t u = m - k == 5 ? P(k + 4) : 0; if (h) cf_curva(f, P(k), 0, P(k + 1), P(k + 2), u, P(k + 3)); else cf_curva(f, 0, P(k), P(k + 1), P(k + 2), P(k + 3), u); } f->np = 0; break;
        case 10: case 29: {
            if (!m || prof > 10) return 1;
            const struct cidx *x = b == 10 ? &f->ls : &f->gs; int32_t q = (P(--f->np) >> 16) + (x->n < 1240 ? 107 : x->n < 33900 ? 1131 : 32768); uint32_t l; const uint8_t *s = q >= 0 ? cidx_el(x, (uint32_t)q, &l) : 0;
            if (s && cf_corre(f, s, l, prof + 1)) return 1;
            break; }
        case 11: return 0;
        case 14: return 1;
        case 15: if (f->v2 && m) { int32_t q = P(--f->np) >> 16; f->reg = 0; if (f->vs && f->vsn > 8) { uint32_t cn = be16(f->vs + 6); if (q >= 0 && (uint32_t)q < cn && 8 + 4 * (uint32_t)q + 4 <= f->vsn) { uint32_t o = be32(f->vs + 8 + 4 * q); if (o + 6 <= f->vsn) f->reg = (int)be16(f->vs + o + 4); } } } break;
        case 16: if (f->v2 && m) { int32_t q = P(--f->np) >> 16; int tot = q * (f->reg + 1); if (q < 0 || tot > f->np) { f->mal = 1; break; } f->np -= q * f->reg; } break;      /* blend: se queda la de siempre */
        case 12: {
            if (i >= n) return 1;
            uint32_t c = d[i++];
            if (c == 35 && m >= 13) { cf_curva(f, P(0), P(1), P(2), P(3), P(4), P(5)); cf_curva(f, P(6), P(7), P(8), P(9), P(10), P(11)); }
            else if (c == 34 && m >= 7) { cf_curva(f, P(0), 0, P(1), P(2), P(3), 0); cf_curva(f, P(4), 0, P(5), -P(2), P(6), 0); }
            else if (c == 36 && m >= 9) { cf_curva(f, P(0), P(1), P(2), P(3), P(4), 0); cf_curva(f, P(5), 0, P(6), P(7), P(8), -(P(1) + P(3) + P(7))); }
            else if (c == 37 && m >= 11) { int32_t x = P(0) + P(2) + P(4) + P(6) + P(8), y = P(1) + P(3) + P(5) + P(7) + P(9), h = (x < 0 ? -(int64_t)x : x) > (y < 0 ? -(int64_t)y : y); cf_curva(f, P(0), P(1), P(2), P(3), P(4), P(5)); cf_curva(f, P(6), P(7), P(8), P(9), h ? P(10) : -x, h ? -y : P(10)); }
            f->np = 0; break; }
        default: f->np = 0; break;
        }
    }
#undef P
    return f->v2 && !prof;
}
static uint32_t cf_fd(const uint8_t *d, uint32_t len, uint32_t o, uint32_t g)   /* FDSelect: de que grupo es el glifo g */
{
    if (!o || o >= len) return 0;
    if (d[o] == 0) return o + 1 + g < len ? d[o + 1 + g] : 0;
    if (d[o] == 3 && o + 3 <= len) { uint32_t k = be16(d + o + 1), r = 0; for (uint32_t i = 0; i < k && o + 3 + i * 3 + 3 <= len; i++) { if (be16(d + o + 3 + i * 3) > g) break; r = d[o + 5 + i * 3]; } return r; }
    return 0;
}
static int cff_convierte(struct sf *s, uint8_t **out, uint32_t *out_n)
{
    struct tab *t = sf_find(s, TAG('C', 'F', 'F', ' ')); int v2 = 0; if (!t) { t = sf_find(s, TAG('C', 'F', 'F', '2')); v2 = 1; }
    struct tab *mp = sf_find(s, T_MAXP); if (!t || t->len < 8 || !mp || mp->len < 6 || !sf_find(s, T_CMAP) || !sf_find(s, T_HMTX)) return WFF_E_TABLES;
    const uint8_t *d = t->d; uint32_t len = t->len, o = d[2], tn; struct cidx x, cs, fda; const uint8_t *top; static struct cf2 f; memset(&f, 0, sizeof f); memset(&fda, 0, sizeof fda);
    if (v2) { tn = be16(d + 3); if (o > len || tn > len - o) return WFF_E_TABLES; top = d + o; o += tn; if (!cidx_lee(&f.gs, d, len, o, 1)) return WFF_E_TABLES; }
    else { if (!(o = cidx_lee(&x, d, len, o, 0)) || !(o = cidx_lee(&x, d, len, o, 0)) || !(top = cidx_el(&x, 0, &tn)) || !(o = cidx_lee(&x, d, len, o, 0)) || !cidx_lee(&f.gs, d, len, o, 0)) return WFF_E_TABLES; }
    int32_t v[2]; if (cf_dict(top, tn, 17, v, 1) != 1 || !cidx_lee(&cs, d, len, (uint32_t)v[0], v2) || !cs.n) return WFF_E_TABLES;
    uint32_t fds = 0; if (cf_dict(top, tn, 1236, v, 1) == 1 && !cidx_lee(&fda, d, len, (uint32_t)v[0], v2)) return WFF_E_TABLES;
    if (cf_dict(top, tn, 1237, v, 1) == 1) fds = (uint32_t)v[0];
    f.v2 = v2; if (v2 && cf_dict(top, tn, 24, v, 1) == 1 && (uint32_t)v[0] + 2 < len) { f.vs = d + v[0] + 2; f.vsn = len - (uint32_t)v[0] - 2; }
    uint32_t ng = be16(mp->d + 4), ult = ~0u; if (ng > cs.n) ng = cs.n;
    struct tab *hm = sf_find(s, T_HMTX), *hh = sf_find(s, T_HHEA); uint32_t nh = hh && hh->len >= 36 ? be16(hh->d + 34) : 0; if (!nh || nh > ng || hm->len < nh * 4) return WFF_E_TABLES;
    uint8_t *h = (uint8_t *)kmalloc((size_t)ng * 4 + 4); if (!h) return WFF_E_MEM;
    struct ob g = {0}, l = {0};
    for (uint32_t i = 0; i < ng && !g.err && !l.err; i++) {
        uint32_t fd = fda.n ? cf_fd(d, len, fds, i) : 0;
        if (fd != ult) {                                                 /* las subrutinas de su grupo */
            ult = fd; memset(&f.ls, 0, sizeof f.ls); uint32_t dn; const uint8_t *fo = fda.n ? cidx_el(&fda, fd, &dn) : top; if (!fda.n) dn = tn;
            if (fo && cf_dict(fo, dn, 18, v, 2) == 2 && v[0] >= 0 && v[1] >= 0 && (uint32_t)v[1] <= len && (uint32_t)v[0] <= len - (uint32_t)v[1]) { uint32_t po = (uint32_t)v[1]; int32_t w; if (cf_dict(d + po, (uint32_t)v[0], 19, &w, 1) == 1 && !cidx_lee(&f.ls, d, len, po + (uint32_t)w, v2)) memset(&f.ls, 0, sizeof f.ls); }
        }
        loca_pon(&l, g.len); uint32_t cn; int32_t xm = 0; const uint8_t *q = cidx_el(&cs, i, &cn);
        f.np = f.hints = f.ancho = f.nc = f.n = f.abierto = f.mal = f.pasos = 0; f.x = f.y = 0; f.reg = 0; if (f.vs && f.vsn > 12 && be16(f.vs + 6)) { uint32_t vo = be32(f.vs + 8); if (vo + 6 <= f.vsn) f.reg = (int)be16(f.vs + vo + 4); }
        if (q) { (void)cf_corre(&f, q, cn, 0); cf_cierra(&f); if (!f.mal) xm = glifo_pon(&g, f.nc); }
        put16(h + i * 4, be16(hm->d + (i < nh ? i : nh - 1) * 4)); put16(h + i * 4 + 2, (uint32_t)xm);
    }
    loca_pon(&l, g.len);
    int rc = g.err ? g.err : l.err; if (!rc && !g.p) { ob_need(&g, 4); rc = g.err; }
    if (rc) { if (g.p) kfree(g.p); if (l.p) kfree(l.p); kfree(h); return rc; }
    if ((rc = cabeceras(s, ng, h))) { kfree(g.p); kfree(l.p); return rc; }
    uint8_t *m = (uint8_t *)kmalloc(32); if (!m) { kfree(g.p); kfree(l.p); return WFF_E_MEM; }
    memset(m, 0, 32); put32(m, 0x00010000u); put16(m + 4, ng); sf_cambia(s, T_MAXP, m, 32);
    sf_cambia(s, T_GLYF, g.p, g.len); sf_cambia(s, T_LOCA, l.p, l.len);
    static const char FUERA[][5] = { "CFF ", "CFF2", "VORG", "fvar", "avar", "HVAR", "VVAR", "MVAR", "STAT", "name", "post", "DSIG" };
    for (unsigned i = 0; i < sizeof FUERA / 5; i++) sf_quita(s, TAG(FUERA[i][0], FUERA[i][1], FUERA[i][2], FUERA[i][3]));
    return sf_build(s, 0x00010000u, out, out_n);
}
/* un sfnt con contornos PostScript (lo que hay en *d) -> TrueType en su sitio */
static int wff_cff(uint8_t **d, uint32_t *n)
{
    struct sf s; if (!sf_abre(&s, *d, *n)) return WFF_E_TABLES;
    uint8_t *o = 0; uint32_t on = 0; int rc = cff_convierte(&s, &o, &on); sf_free(&s); if (rc) return rc;
    kfree(*d); *d = o; *n = on; return WFF_OK;
}
