/* SOMA_1136_WEBGL: de vertices a pixeles. Los vertices y los pixeles se sombrean por tandas de SL_N; los pixeles se juntan de cuatro en cuatro (2x2),
 * vengan del triangulo que vengan, asi que una malla de triangulos pequenos no desperdicia la tanda. */
#include "gl.h"
#include "cad.h"
#include "../../apps/web_hilos.h"
#include <emmintrin.h>
void *kmalloc(size_t n);
void kfree(void *p);
extern uint64_t timer_get_uptime_ms(void);
const float ms_pos[4][2] = { { -.125f, -.375f }, { .375f, -.125f }, { -.375f, .125f }, { .125f, .375f } };
#define SUB 8                                                               /* bits de subpixel */
#define NV_MAX (8 + SL_MAXVAR)
static inline float raizf(float a) { return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a))); }
static inline int sueloi(float a) { int i = (int)a; return i - (a < (float)i); }
static inline float satf(float a) { return a > 0 ? a < 1 ? a : 1 : 0; }

/* ------------------------------------------------------------ texturas */
struct tsam { const struct gltex *t; const struct glsam *s; int base, maxn, lin, mlin, mip, mlinm, tipo, com; float minl, maxl; };    /* lin: ampliar suave; mlin: reducir suave; mip: usa niveles; mlinm: entre dos */
static inline int envuelve(int m, int i, int n)
{
    if ((unsigned)i < (unsigned)n) return i;
    if (m == 0x2901) { if (!(n & (n - 1))) return i & (n - 1); i %= n; return i < 0 ? i + n : i; }
    if (m == 0x8370) { int p = 2 * n; i %= p; if (i < 0) i += p; return i < n ? i : p - 1 - i; }
    return i < 0 ? 0 : n - 1;
}
static inline void texel(const struct glimg *m, size_t k, float o[4])
{
    if (m->sf == SF_RGBA8) { uint32_t v = ((const uint32_t *)m->px)[k]; if (m->srgb) { o[0] = srgb_lin[v & 255]; o[1] = srgb_lin[v >> 8 & 255]; o[2] = srgb_lin[v >> 16 & 255]; } else { o[0] = (float)(v & 255) * (1.f / 255); o[1] = (float)(v >> 8 & 255) * (1.f / 255); o[2] = (float)(v >> 16 & 255) * (1.f / 255); } o[3] = (float)(v >> 24) * (1.f / 255); }
    else if (m->sf == SF_PROF) { o[0] = m->hayp ? ((const float *)m->px)[k] : (float)m->st[k]; o[1] = o[2] = 0; o[3] = 1; } else memcpy(o, (const float *)m->px + k * 4, 16);
}
void resuelve(const struct glimg *m, int z, int x, int y, float o[4]) { texel(m, img_ix(m, x, y, z), o); }
static inline __m128 tx8(const struct glimg *m, size_t k) { return _mm_cvtepi32_ps(_mm_unpacklo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128((int)((const uint32_t *)m->px)[k]), _mm_setzero_si128()), _mm_setzero_si128())); }
static inline __m128 txf(const struct glimg *m, size_t k)
{
    if (m->sf != SF_RGBA8) return _mm_loadu_ps((const float *)m->px + k * 4); if (!m->srgb) return _mm_mul_ps(tx8(m, k), _mm_set1_ps(1.f / 255));
    const uint32_t v = ((const uint32_t *)m->px)[k]; return _mm_setr_ps(srgb_lin[v & 255], srgb_lin[v >> 8 & 255], srgb_lin[v >> 16 & 255], (float)(v >> 24) * (1.f / 255));
}
static int cmp(int f, float r, float d) { switch (f) { case 0x0200: return 0; case 0x0201: return r < d; case 0x0202: return r == d; case 0x0203: return r <= d; case 0x0204: return r > d; case 0x0205: return r != d; case 0x0206: return r >= d; } return 1; }
static void nivel(const struct tsam *T, int cara, int nv, const float *c, float ref, int lin, const int *des, int som, float o[4])
{
    const struct glimg *m = &T->t->im[cara][nv]; const struct glsam *s = T->s; int z = 0; const int w = m->w, h = m->h; float u = c[0] * (float)w, v = c[1] * (float)h; if (!(u > -1e9f && u < 1e9f)) u = 0; if (!(v > -1e9f && v < 1e9f)) v = 0;
    const int tres = T->tipo == 0x806F; int z1 = 0; float fz = 0; if (T->tipo == 0x8C1A) { z = sueloi(c[2] + .5f); z = z < 0 ? 0 : z >= m->d ? m->d - 1 : z; }
    else if (tres) { float q = c[2] * (float)m->d; if (!(q > -1e9f && q < 1e9f)) q = 0; if (lin) { q -= .5f; z = sueloi(q); fz = q - (float)z; z1 = envuelve(s->wr, z + 1 + des[2], m->d); z = envuelve(s->wr, z + des[2], m->d); } else z = envuelve(s->wr, sueloi(q) + des[2], m->d); }
    if (!lin) { int x = envuelve(s->ws, sueloi(u) + des[0], w), y = envuelve(s->wt, sueloi(v) + des[1], h); texel(m, img_ix(m, x, y, z), o); if (som) { o[0] = (float)cmp(s->cmpf, ref, o[0]); o[1] = o[2] = 0; o[3] = 1; } return; }
    u -= .5f; v -= .5f; int x = sueloi(u), y = sueloi(v); float fx = u - (float)x, fy = v - (float)y; int x1 = x + 1 + des[0], y1 = y + 1 + des[1]; x += des[0]; y += des[1];
    if (cara >= 0 && T->tipo == 0x8513) { x = x < 0 ? 0 : x; y = y < 0 ? 0 : y; x1 = x1 >= w ? w - 1 : x1; y1 = y1 >= h ? h - 1 : y1; if (x1 < 0) x1 = 0; if (y1 < 0) y1 = 0; if (x >= w) x = w - 1; if (y >= h) y = h - 1; } else { x = envuelve(s->ws, x, w); x1 = envuelve(s->ws, x1, w); y = envuelve(s->wt, y, h); y1 = envuelve(s->wt, y1, h); }
    if (m->sf == SF_RGBA8 && !m->srgb && !tres && !som) {
        const size_t a = img_ix(m, 0, y, z), b = img_ix(m, 0, y1, z); const __m128 X = _mm_set1_ps(fx), Y = _mm_set1_ps(fy); __m128 p = tx8(m, a + (size_t)x), q = tx8(m, b + (size_t)x); p = _mm_add_ps(p, _mm_mul_ps(_mm_sub_ps(tx8(m, a + (size_t)x1), p), X)); q = _mm_add_ps(q, _mm_mul_ps(_mm_sub_ps(tx8(m, b + (size_t)x1), q), X)); _mm_storeu_ps(o, _mm_mul_ps(_mm_add_ps(p, _mm_mul_ps(_mm_sub_ps(q, p), Y)), _mm_set1_ps(1.f / 255))); return;
    }
    if (som || m->sf == SF_PROF) {                                          /* un solo canal: las sombras */
        const size_t a = img_ix(m, 0, y, z), b = img_ix(m, 0, y1, z); float t[4]; if (m->hayp) { const float *P = (const float *)m->px; t[0] = P[a + (size_t)x]; t[1] = P[a + (size_t)x1]; t[2] = P[b + (size_t)x]; t[3] = P[b + (size_t)x1]; } else { float r[4]; const size_t K[4] = { a + (size_t)x, a + (size_t)x1, b + (size_t)x, b + (size_t)x1 }; for (int i = 0; i < 4; i++) { texel(m, K[i], r); t[i] = r[0]; } }
        if (som) for (int i = 0; i < 4; i++) t[i] = (float)cmp(s->cmpf, ref, t[i]); const float p = t[0] + (t[1] - t[0]) * fx, q = t[2] + (t[3] - t[2]) * fx; o[0] = p + (q - p) * fy; o[1] = o[2] = 0; o[3] = 1; return;
    }
    const __m128 X = _mm_set1_ps(fx), Y = _mm_set1_ps(fy); __m128 r[2]; for (int k = 0; k < (tres ? 2 : 1); k++) { const int zz = k ? z1 : z; const size_t a = img_ix(m, 0, y, zz), b = img_ix(m, 0, y1, zz); __m128 p = txf(m, a + (size_t)x), q = txf(m, b + (size_t)x); p = _mm_add_ps(p, _mm_mul_ps(_mm_sub_ps(txf(m, a + (size_t)x1), p), X)); q = _mm_add_ps(q, _mm_mul_ps(_mm_sub_ps(txf(m, b + (size_t)x1), q), X)); r[k] = _mm_add_ps(p, _mm_mul_ps(_mm_sub_ps(q, p), Y)); }
    _mm_storeu_ps(o, tres ? _mm_add_ps(r[0], _mm_mul_ps(_mm_sub_ps(r[1], r[0]), _mm_set1_ps(fz))) : r[0]);
}
static int cubo(const float *c, float *o)                                   /* direccion -> cara y sitio */
{
    float x = c[0], y = c[1], z = c[2], ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, az = z < 0 ? -z : z, m, s, t; int f;
    if (ax >= ay && ax >= az) { f = x < 0; m = ax; s = f ? z : -z; t = -y; } else if (ay >= az) { f = 2 + (y < 0); m = ay; s = x; t = f == 2 ? z : -z; } else { f = 4 + (z < 0); m = az; s = f == 4 ? x : -x; t = -y; }
    if (!(m > 0)) { o[0] = o[1] = .5f; return 0; } m = .5f / m; o[0] = s * m + .5f; o[1] = t * m + .5f; return f;
}
static inline float log2a(float v) { union { float f; int32_t i; } u = { v }; if (!(v > 0)) return -100; if (u.i >= 0x7F800000) return 100; int e = (u.i >> 23) - 127; u.i = (u.i & 0x7FFFFF) | 0x3F800000; float m = u.f - 1; return (float)e + m * (1.4425449f + m * (-.7181452f + m * (.4575485f + m * (-.2779042f + m * (.1217970f - m * .0258414f))))); }
static void texf(struct sl_ej *e, const uint32_t *A, int n)
{
    float *const R = (float *)e->r; const struct tsam *T = &((const struct tsam *)e->tex)[A[0]]; const uint32_t fl = A[1] & 0xFFFF; float *d[4]; for (int i = 0; i < 4; i++) d[i] = R + (size_t)A[2 + i] * SL_N;
    float vac[4][SL_N]; const int ent = T->t && T->t->im[0][T->base].sf == SF_I32;
    if (!T->com) { for (int i = 0; i < n; i++) { d[0][i] = d[1][i] = d[2][i] = 0; if ((A[1] >> 16) >= SS_I2D) ((uint32_t *)d[3])[i] = 1; else d[3][i] = 1; } return; }
    const float *c[3], *q9 = R + (size_t)A[9] * SL_N, *lo = R + (size_t)A[10] * SL_N; for (int i = 0; i < 3; i++) c[i] = R + (size_t)A[6 + i] * SL_N; const int32_t *D[3]; for (int i = 0; i < 3; i++) D[i] = (const int32_t *)R + (size_t)A[17 + i] * SL_N;
    const int cub = T->tipo == 0x8513, tres = T->tipo == 0x806F, capa = T->tipo == 0x8C1A, som = (fl & TX_SOMBRA) && T->s->cmpm; const struct glimg *b0 = &T->t->im[0][T->base]; const float W = (float)b0->w, H = (float)b0->h;
    if (fl & TX_FETCH) {
        for (int i = 0; i < n; i++) { int l = ((const int32_t *)lo)[i] + T->base; float o[4] = { 0, 0, 0, 0 }; if (l >= T->base && l <= T->maxn) { const struct glimg *m = &T->t->im[0][l]; int x = ((const int32_t *)c[0])[i] + D[0][i], y = ((const int32_t *)c[1])[i] + D[1][i], z = capa ? ((const int32_t *)q9)[i] : tres ? ((const int32_t *)c[2])[i] + D[2][i] : 0; if (x >= 0 && y >= 0 && z >= 0 && x < m->w && y < m->h && z < m->d) texel(m, img_ix(m, x, y, z), o); } for (int k = 0; k < 4; k++) vac[k][i] = o[k]; }
        for (int k = 0; k < 4; k++) memcpy(d[k], vac[k], (size_t)n * 4); return;
    }
    const int nivs = T->mip || T->lin != T->mlin || (fl & TX_LOD); const int der = nivs && !(fl & (TX_LOD | TX_VERT));
    for (int q = 0; q < n; q += 4) {
        float lod = 0, eje[2] = { 0, 0 }, cc[4][3]; int nan = 1; int ca[4] = { 0 }; const int nq = n - q < 4 ? n - q : 4;
        for (int i = 0; i < 4; i++) { int k = i < nq ? q + i : q; if (cub) { float v[3] = { c[0][k], c[1][k], c[2][k] }; ca[i] = cubo(v, cc[i]); cc[i][2] = 0; } else { cc[i][0] = c[0][k]; cc[i][1] = c[1][k]; cc[i][2] = capa ? q9[k] : tres ? c[2][k] : 0; } }
        if (der && nq == 4) {
            float r2 = 0, l2[2], du[2][2]; for (int j = 0; j < 2; j++) {
                float u, v, w2 = 0;
                if (fl & TX_GRAD) { const float *G[3]; for (int k = 0; k < 3; k++) G[k] = R + (size_t)A[11 + 3 * j + k] * SL_N; if (cub) { float a = c[0][q], b = c[1][q], z = c[2][q], x = G[0][q], y = G[1][q], w = G[2][q], p[2][3], l[2][3] = { { a, b, z }, { a + x, b + y, z + w } }; int f = cubo(l[0], p[0]); float m = f < 2 ? l[1][0] : f < 4 ? l[1][1] : l[1][2]; if (m < 0) m = -m; m = m > 1e-9f ? .5f / m : 0; float s = f == 0 ? -l[1][2] : f == 1 ? l[1][2] : f == 5 ? -l[1][0] : l[1][0], t = f == 2 ? l[1][2] : f == 3 ? -l[1][2] : -l[1][1]; u = s * m + .5f - p[0][0]; v = t * m + .5f - p[0][1]; } else { u = G[0][q]; v = G[1][q]; if (tres) w2 = G[2][q] * (float)b0->d; } }
                else if (cub) { const int k = j ? 2 : 1; float l[3] = { c[0][q + k], c[1][q + k], c[2][q + k] }; int f = ca[0]; float m = f < 2 ? l[0] : f < 4 ? l[1] : l[2]; if (m < 0) m = -m; m = m > 1e-9f ? .5f / m : 0; float s = f == 0 ? -l[2] : f == 1 ? l[2] : f == 5 ? -l[0] : l[0], t = f == 2 ? l[2] : f == 3 ? -l[2] : -l[1]; u = s * m + .5f - cc[0][0]; v = t * m + .5f - cc[0][1]; }
                else { const int k = j ? 2 : 1; u = cc[k][0] - cc[0][0]; v = cc[k][1] - cc[0][1]; if (tres) w2 = (cc[k][2] - cc[0][2]) * (float)b0->d; }
                du[j][0] = u; du[j][1] = v; u *= W; v *= H; float s = u * u + v * v + w2 * w2; l2[j] = s; if (s > r2) r2 = s;
            }
            if (T->s->anis > 1 && T->mip && !cub && !tres) { const int g = l2[1] > l2[0]; const float mn = l2[!g]; float k = mn > 0 ? raizf(r2 / mn) : 4; const float mx = T->s->anis < 4 ? T->s->anis : 4; if (k > mx) k = mx; nan = (int)(k + .5f); if (nan < 1) nan = 1; if (nan > 1) { eje[0] = du[g][0]; eje[1] = du[g][1]; r2 /= (float)(nan * nan); } }      /* superficies de canto: varias lecturas a lo largo */
            lod = .5f * log2a(r2);
        }
        for (int i = 0; i < nq; i++) {
            float l = lod, o[4]; const int k = q + i; if (fl & TX_LOD) l = lo[k]; else if (fl & TX_BIAS) l += lo[k];
            if (!(l == l)) l = 0; if (l < T->minl) l = T->minl; if (l > T->maxl) l = T->maxl; int des[3] = { 0, 0, 0 }; if (fl & TX_DESP) for (int j = 0; j < 3; j++) des[j] = D[j][k];
            float ref = fl & TX_SOMBRA ? capa ? c[2][k] : q9[k] : 0; if (som) ref = satf(ref);
            const int veces = nan; float suma[4] = { 0 }, c0[2] = { cc[i][0], cc[i][1] }; for (int vz = 0; vz < veces; vz++) { if (veces > 1) { const float d = ((float)vz + .5f) / (float)veces - .5f; cc[i][0] = c0[0] + eje[0] * d; cc[i][1] = c0[1] + eje[1] * d; }
            if (l <= 0 || !nivs) nivel(T, ca[i], T->base, cc[i], ref, l <= 0 ? T->lin : T->mlin, des, som, o);
            else if (!T->mip) nivel(T, ca[i], T->base, cc[i], ref, T->mlin, des, som, o);
            else if (!T->mlinm) { int z = T->base + (int)(l + .4999999f); nivel(T, ca[i], z > T->maxn ? T->maxn : z, cc[i], ref, T->mlin, des, som, o); }
            else { int z = T->base + (int)l; float f = l - (float)(int)l; if (z >= T->maxn) nivel(T, ca[i], T->maxn, cc[i], ref, T->mlin, des, som, o); else { nivel(T, ca[i], z, cc[i], ref, T->mlin, des, som, o); if (f > 0) { float p[4]; nivel(T, ca[i], z + 1, cc[i], ref, T->mlin, des, som, p); for (int j = 0; j < 4; j++) o[j] += (p[j] - o[j]) * f; } } }
            if (veces > 1) for (int j = 0; j < 4; j++) suma[j] += o[j]; } if (veces > 1) for (int j = 0; j < 4; j++) o[j] = suma[j] / (float)veces;
            for (int j = 0; j < 4; j++) vac[j][k] = o[j];
        }
    }
    (void)ent; for (int k = 0; k < 4; k++) memcpy(d[k], vac[k], (size_t)n * 4);
}
static void tamf(struct sl_ej *e, const uint32_t *A, int n)
{
    const struct tsam *T = &((const struct tsam *)e->tex)[A[0]]; const int32_t *lo = (const int32_t *)e->r + (size_t)A[10] * SL_N; int32_t v[3][SL_N];
    for (int i = 0; i < n; i++) { v[0][i] = v[1][i] = v[2][i] = 0; if (!T->t) continue; int l = lo[i] + T->base; if (l < 0 || l >= GL_NIV) continue; const struct glimg *m = &T->t->im[0][l]; v[0][i] = m->w; v[1][i] = m->h; v[2][i] = m->d; }
    for (int k = 0; k < 3; k++) memcpy((int32_t *)e->r + (size_t)A[2 + k] * SL_N, v[k], (size_t)n * 4);
}
static struct tsam *texturas(struct gl *g, struct glprog *p, int cual)      /* una ficha por cada uniforme que es un muestreador */
{
    const struct sl_prog *P = p->p[cual]; if (!P->hay_tex) return 0; struct tsam *T = (struct tsam *)kmalloc(sizeof *T * (size_t)(P->tuni + 1)); if (!T) return 0; memset(T, 0, sizeof *T * (size_t)(P->tuni + 1));
    static const uint8_t q[SS_NUM] = { 0, 1, 2, 3, 0, 1, 3, 0, 1, 2, 3, 0, 1, 2, 3 };
    for (int i = 0; i < p->nu; i++) {
        const struct gluni *u = &p->u[i]; if (u->t.b < SB_SAM || u->slot[cual] < 0) continue;
        for (int k = 0; k < u->tam; k++) {
            uint32_t un = p->uv[cual][u->slot[cual] + k]; if (un >= GL_UNI) continue; struct tsam *t = &T[u->slot[cual] + k]; const struct gltex *x = g->tex[un][q[u->t.b - SB_SAM]]; if (!x) continue; const struct glsam *s = g->sam[un] ? g->sam[un] : &x->s;
            t->t = x; t->s = s; t->tipo = (int)x->dest; t->base = x->inmut && x->base >= x->niveles ? x->niveles - 1 : x->base < GL_NIV ? x->base : GL_NIV - 1; t->lin = s->magf == 0x2601; t->mlin = s->minf == 0x2601 || s->minf == 0x2701 || s->minf == 0x2703; t->mip = s->minf >= 0x2700; t->mlinm = s->minf >= 0x2702; t->com = tex_completa(g, x, s); t->minl = s->minl; t->maxl = s->maxl;
            const struct glimg *b = &x->im[0][t->base]; int l = b->w > b->h ? b->w : b->h, nv = 0; if (x->dest == 0x806F && b->d > l) l = b->d; while (l > 1) { l >>= 1; nv++; } t->maxn = t->base + nv; if (x->inmut && t->maxn > x->niveles - 1) t->maxn = x->niveles - 1; if (t->maxn > x->maxn) t->maxn = x->maxn < t->base ? t->base : x->maxn; if (t->maxn >= GL_NIV) t->maxn = GL_NIV - 1; if (!t->mip) { if (t->mlin == t->lin) t->maxl = 0 < t->maxl ? 0 : t->maxl; }
            if ((b->sf == SF_I32 || (b->sf == SF_PROF && !s->cmpm)) && (t->lin || t->mlin) && 0) t->com = 0;
        }
    }
    return T;
}

/* ------------------------------------------------------------ pixeles */
struct tri { float z0, zx, zy, w0, wx, wy; float a[SL_MAXVAR][3]; float x0, y0; int frente; };      /* planos: valor en (x0, y0) y lo que cambia por punto */
struct obra {
    struct gl *g; struct glprog *p; const struct sl_prog *F; struct sl_ej e; int ms, tarde, nq; int x[SL_N / 4], y[SL_N / 4]; uint32_t cub[SL_N / 4]; /* 4 bits por muestra */ float z[4][SL_N] __attribute__((aligned(16))); uint8_t fr[SL_N / 4];
    struct glimg *col[GL_COL], *prof, *plan; int ncol, yo, de; /* de cuantos nucleos, y cual: cada uno hace una franja de 8 filas de cada tantas */ int x0, y0, x1, y1; int zt, zw, st; uint32_t cuenta; float dn, df; int sinfs, pun;
};
static int plantilla(struct obra *o, size_t k, int cara, int pasa_z, int prueba)      /* prueba 0: aplicar segun la z; 1: solo mirar */
{
    const struct glcara *c = &o->g->pl[cara]; uint8_t *s = &o->plan->st[k]; const int r = c->ref < 0 ? 0 : c->ref > 255 ? 255 : c->ref; const uint32_t a = (uint32_t)r & c->mk, b = *s & c->mk; int ok;
    switch (c->fun) { case 0x0200: ok = 0; break; case 0x0201: ok = a < b; break; case 0x0202: ok = a == b; break; case 0x0203: ok = a <= b; break; case 0x0204: ok = a > b; break; case 0x0205: ok = a != b; break; case 0x0206: ok = a >= b; break; default: ok = 1; }
    if (prueba) return ok; uint32_t op = !ok ? c->f : pasa_z ? c->zp : c->zf, v = *s;
    switch (op) { case 0: v = 0; break; case 0x1E01: v = (uint32_t)r; break; case 0x1E02: v = v < 255 ? v + 1 : 255; break; case 0x1E03: v = v ? v - 1 : 0; break; case 0x150A: v = ~v; break; case 0x8507: v++; break; case 0x8508: v--; break; default: break; }
    *s = (uint8_t)((*s & ~c->wmk) | (v & c->wmk)); return ok;
}
static uint32_t pruebas(struct obra *o, int q)                              /* plantilla y profundidad de un cuadrado: devuelve lo que queda */
{
    uint32_t c = o->cub[q], r = 0; const int x = o->x[q], y = o->y[q]; const uint32_t f = o->zt ? o->g->zf : 0x0207; const int cara = !o->fr[q];
    if (!o->st) {                                                           /* sin plantilla, los cuatro puntos a la vez */
        if (!o->zt) return c; const int W = o->prof->w; if (x + 1 < W && y + 1 < o->prof->h) {
            const size_t pl = (size_t)W * (size_t)o->prof->h; float *d = (float *)o->prof->px + img_ix(o->prof, x, y, 0); static const uint32_t B[4] __attribute__((aligned(16))) = { 1, 2, 4, 8 };
            for (int s = 0; s < o->ms; s++, d += pl) { const uint32_t b = c >> (4 * s) & 15; if (!b) continue; const __m128 z = _mm_load_ps(o->z[s] + q * 4), D = _mm_loadh_pi(_mm_loadl_pi(_mm_setzero_ps(), (const __m64 *)(const void *)d), (const __m64 *)(const void *)(d + W)); __m128 k;
                switch (f) { case 0x0200: k = _mm_setzero_ps(); break; case 0x0201: k = _mm_cmplt_ps(z, D); break; case 0x0202: k = _mm_cmpeq_ps(z, D); break; case 0x0203: k = _mm_cmple_ps(z, D); break; case 0x0204: k = _mm_cmpgt_ps(z, D); break; case 0x0205: k = _mm_cmpneq_ps(z, D); break; case 0x0206: k = _mm_cmpge_ps(z, D); break; default: k = _mm_castsi128_ps(_mm_set1_epi32(-1)); }
                const uint32_t m = (uint32_t)_mm_movemask_ps(k) & b; if (!m) continue; r |= m << (4 * s); if (!o->zw) continue;
                const __m128 e = _mm_castsi128_ps(_mm_cmpeq_epi32(_mm_and_si128(_mm_set1_epi32((int)m), _mm_load_si128((const __m128i *)B)), _mm_load_si128((const __m128i *)B))), n = _mm_or_ps(_mm_and_ps(e, z), _mm_andnot_ps(e, D)); _mm_storel_pi((__m64 *)(void *)d, n); _mm_storeh_pi((__m64 *)(void *)(d + W), n); }
            return r; }
    }
    for (int s = 0; s < o->ms; s++) for (int i = 0; i < 4; i++) {
        const uint32_t bit = 1u << (4 * s + i); if (!(c & bit)) continue; const int X = x + (i & 1), Y = y + (i >> 1); const float z = o->z[s][q * 4 + i]; int ok = 1;
        if (o->st && !plantilla(o, (size_t)s * (size_t)o->plan->w * (size_t)o->plan->h + img_ix(o->plan, X, Y, 0), cara, 0, 1)) { plantilla(o, (size_t)s * (size_t)o->plan->w * (size_t)o->plan->h + img_ix(o->plan, X, Y, 0), cara, 0, 0); continue; }
        if (o->zt) { float *d = (float *)o->prof->px + (size_t)s * (size_t)o->prof->w * (size_t)o->prof->h + img_ix(o->prof, X, Y, 0); ok = cmp((int)f, z, *d); if (ok && o->zw) *d = z; }
        if (o->st) plantilla(o, (size_t)s * (size_t)o->plan->w * (size_t)o->plan->h + img_ix(o->plan, X, Y, 0), cara, ok, 0);
        if (ok) r |= bit;
    }
    return r;
}
static inline __m128 factor(uint32_t f, const __m128 *s, const __m128 *d, const float *k, int c)
{
    const __m128 uno = _mm_set1_ps(1);
    switch (f) { case 0: return _mm_setzero_ps(); case 1: return uno; case 0x0300: return s[c]; case 0x0301: return _mm_sub_ps(uno, s[c]); case 0x0302: return s[3]; case 0x0303: return _mm_sub_ps(uno, s[3]); case 0x0304: return d[3]; case 0x0305: return _mm_sub_ps(uno, d[3]); case 0x0306: return d[c]; case 0x0307: return _mm_sub_ps(uno, d[c]); case 0x0308: return c == 3 ? uno : _mm_min_ps(s[3], _mm_sub_ps(uno, d[3]));
    case 0x8001: return _mm_set1_ps(k[c]); case 0x8002: return _mm_set1_ps(1 - k[c]); case 0x8003: return _mm_set1_ps(k[3]); case 0x8004: return _mm_set1_ps(1 - k[3]); } return uno;
}
static void mezcla(const struct gl *g, int i, __m128 *s, const __m128 *d, int satura)
{
    const __m128 cero = _mm_setzero_ps(), uno = _mm_set1_ps(1); if (satura) for (int c = 0; c < 4; c++) s[c] = _mm_min_ps(_mm_max_ps(s[c], cero), uno); float k[4]; for (int c = 0; c < 4; c++) k[c] = satura ? satf(g->bc4[c]) : g->bc4[c]; __m128 r[4];
    for (int c = 0; c < 4; c++) { const int a = c == 3; const uint32_t e = g->be[i][a]; if (e == 0x8007) { r[c] = _mm_min_ps(s[c], d[c]); continue; } if (e == 0x8008) { r[c] = _mm_max_ps(s[c], d[c]); continue; } const __m128 x = _mm_mul_ps(s[c], factor(g->bs[i][a], s, d, k, c)), y = _mm_mul_ps(d[c], factor(g->bd[i][a], s, d, k, c)); r[c] = e == 0x800A ? _mm_sub_ps(x, y) : e == 0x800B ? _mm_sub_ps(y, x) : _mm_add_ps(x, y); }
    for (int c = 0; c < 4; c++) s[c] = r[c];
}
static void escribe(struct obra *o)                                         /* los colores de la tanda, a su sitio */
{
    struct gl *g = o->g; const struct sl_prog *F = o->F; const float *R = (const float *)o->e.r;
    for (int t = 0; t < o->ncol; t++) {
        struct glimg *m = o->col[t]; const int src = F->reparte ? 0 : t; if (!m || src >= F->ncolor) continue;      /* gl_FragColor va a todos los destinos */ if (F->rcolor[src][0] < 0) continue; const uint8_t *cm = g->cm[t]; const float *C[4]; for (int c = 0; c < 4; c++) C[c] = R + (size_t)F->rcolor[src][c] * SL_N;
        uint32_t wm = 0; for (int c = 0; c < 4; c++) if (cm[c] && (m->can >> c & 1)) wm |= 255u << (8 * c); if (!wm) continue; const int bl = g->mez[t] && m->sf != SF_I32; const size_t pl = (size_t)m->w * (size_t)m->h;
        for (int q = 0; q < o->nq; q++) {
            const uint32_t cu = o->cub[q]; if (!cu) continue; const size_t k0 = img_ix(m, o->x[q], o->y[q], 0); const int par = o->x[q] + 1 < m->w, sub = o->y[q] + 1 < m->h; size_t k[4] = { k0, k0 + (size_t)par, k0 + (sub ? (size_t)m->w : 0), k0 + (sub ? (size_t)m->w : 0) + (size_t)par };
            __m128 s0[4]; for (int c = 0; c < 4; c++) s0[c] = _mm_load_ps(C[c] + q * 4);
            if (m->sf == SF_RGBA8) {
                uint32_t *D = (uint32_t *)m->px; uint32_t v0[4]; if (!bl) { __m128i r = _mm_setzero_si128(); const __m128 cero = _mm_setzero_ps(), uno = _mm_set1_ps(1);
                    if (m->srgb) { float f[4][4]; for (int c = 0; c < 4; c++) _mm_storeu_ps(f[c], s0[c]); for (int i = 0; i < 4; i++) v0[i] = lin_srgb(f[0][i]) | lin_srgb(f[1][i]) << 8 | lin_srgb(f[2][i]) << 16 | (uint32_t)(satf(f[3][i]) * 255 + .5f) << 24; }
                    else { for (int c = 0; c < 4; c++) { __m128i x = _mm_cvtps_epi32(_mm_mul_ps(_mm_min_ps(_mm_max_ps(s0[c], cero), uno), _mm_set1_ps(255))); r = _mm_or_si128(r, _mm_slli_epi32(x, 8 * c)); } _mm_storeu_si128((__m128i *)v0, r); } }
                for (int s = 0; s < o->ms; s++) {
                    const uint32_t b = cu >> (4 * s) & 15; if (!b) continue; uint32_t *S = D + (size_t)s * pl; const uint32_t *v = v0; uint32_t w[4];
                    if (bl) {
                        __m128 a[4], d[4]; memcpy(a, s0, sizeof a);
                        if (m->srgb) { float f[4][4]; for (int i = 0; i < 4; i++) { uint32_t z = S[k[i]]; f[0][i] = srgb_lin[z & 255]; f[1][i] = srgb_lin[z >> 8 & 255]; f[2][i] = srgb_lin[z >> 16 & 255]; f[3][i] = (float)(z >> 24) * (1.f / 255); } for (int c = 0; c < 4; c++) d[c] = _mm_loadu_ps(f[c]); mezcla(g, t, a, d, 1); for (int c = 0; c < 4; c++) _mm_storeu_ps(f[c], a[c]); for (int i = 0; i < 4; i++) w[i] = lin_srgb(f[0][i]) | lin_srgb(f[1][i]) << 8 | lin_srgb(f[2][i]) << 16 | (uint32_t)(satf(f[3][i]) * 255 + .5f) << 24; }
                        else { __m128i z = _mm_set_epi32((int)S[k[3]], (int)S[k[2]], (int)S[k[1]], (int)S[k[0]]), m8 = _mm_set1_epi32(255); for (int c = 0; c < 4; c++) d[c] = _mm_mul_ps(_mm_cvtepi32_ps(_mm_and_si128(_mm_srli_epi32(z, 8 * c), m8)), _mm_set1_ps(1.f / 255)); mezcla(g, t, a, d, 1); __m128i r = _mm_setzero_si128(); for (int c = 0; c < 4; c++) r = _mm_or_si128(r, _mm_slli_epi32(_mm_cvtps_epi32(_mm_mul_ps(_mm_min_ps(_mm_max_ps(a[c], _mm_setzero_ps()), _mm_set1_ps(1)), _mm_set1_ps(255))), 8 * c)); _mm_storeu_si128((__m128i *)w, r); }
                        v = w;
                    }
                    if (wm == 0xFFFFFFFFu) { if (b == 15) { S[k[0]] = v[0]; S[k[1]] = v[1]; S[k[2]] = v[2]; S[k[3]] = v[3]; } else for (int i = 0; i < 4; i++) if (b >> i & 1) S[k[i]] = v[i]; } else for (int i = 0; i < 4; i++) if (b >> i & 1) S[k[i]] = (S[k[i]] & ~wm) | (v[i] & wm);
                }
            } else for (int s = 0; s < o->ms; s++) {
                const uint32_t b = cu >> (4 * s) & 15; if (!b) continue; float *S = (float *)m->px + (size_t)s * pl * 4, f[4][4]; __m128 a[4]; memcpy(a, s0, sizeof a);
                if (bl) { __m128 d[4]; for (int c = 0; c < 4; c++) d[c] = _mm_set_ps(S[k[3] * 4 + (size_t)c], S[k[2] * 4 + (size_t)c], S[k[1] * 4 + (size_t)c], S[k[0] * 4 + (size_t)c]); mezcla(g, t, a, d, 0); }
                for (int c = 0; c < 4; c++) _mm_storeu_ps(f[c], a[c]); for (int i = 0; i < 4; i++) if (b >> i & 1) for (int c = 0; c < 4; c++) if (wm >> (8 * c) & 1) { if (m->sf == SF_I32) { int32_t x; memcpy(&x, &f[c][i], 4); if (m->uns & 2) { if (m->uns & 1) { if ((uint32_t)x > 255) x = 255; } else x = x < -128 ? -128 : x > 127 ? 127 : x; } else if (m->uns & 4) { if (m->uns & 1) { if ((uint32_t)x > 65535) x = 65535; } else x = x < -32768 ? -32768 : x > 32767 ? 32767 : x; } memcpy(&S[k[i] * 4 + (size_t)c], &x, 4); } else S[k[i] * 4 + (size_t)c] = f[c][i]; }
            }
        }
    }
}
static void vacia(struct obra *o)
{
    if (!o->nq) return; const int n = o->nq * 4; const struct sl_prog *F = o->F; if (n < SL_N) { /* los carriles de sobra: iguales al ultimo cuadrado */ }
    if (!o->sinfs) sl_corre(F, &o->e, F->cod, F->ncod, n);
    if (F->rmata >= 0) { const int32_t *k = (const int32_t *)o->e.r + (size_t)F->rmata * SL_N; for (int i = 0; i < n; i++) if (k[i]) o->cub[i >> 2] &= ~(0x1111u << (i & 3)); }
    if (F->rprof >= 0) { const float *z = (const float *)o->e.r + (size_t)F->rprof * SL_N; for (int s = 0; s < o->ms; s++) for (int i = 0; i < n; i++) o->z[s][i] = satf(z[i]); }
    if (o->g->c_a2c && o->ms > 1 && F->ncolor && F->rcolor[0][3] >= 0) { const float *a = (const float *)o->e.r + (size_t)F->rcolor[0][3] * SL_N; for (int i = 0; i < n; i++) { int c = (int)(satf(a[i]) * 4 + .5f); for (int s = c; s < 4; s++) o->cub[i >> 2] &= ~(1u << (4 * s + (i & 3))); } }
    if (o->g->c_cov && o->ms > 1) { int c = (int)(satf(o->g->cov) * 4 + .5f); uint32_t m = 0; for (int s = 0; s < 4; s++) if ((s < c) != o->g->covi) m |= 15u << (4 * s); for (int q = 0; q < o->nq; q++) o->cub[q] &= m; }
    if (o->tarde) for (int q = 0; q < o->nq; q++) if (o->cub[q]) { o->cub[q] = pruebas(o, q); o->cuenta |= o->cub[q]; }
    if (!o->sinfs) escribe(o); o->nq = 0;
}
static inline int es_mia(const struct obra *o, int b) { const int k = b % o->de; return (k < 0 ? k + o->de : k) == o->yo; }
static inline void cuadrado(struct obra *o, const struct tri *t, int x, int y, uint32_t cub)   /* x, y pares */
{
    const int q = o->nq; const float dx = (float)x + .5f - t->x0, dy = (float)y + .5f - t->y0; const __m128 X = _mm_setr_ps(dx, dx + 1, dx, dx + 1), Y = _mm_setr_ps(dy, dy, dy + 1, dy + 1); o->x[q] = x; o->y[q] = y; o->cub[q] = cub; o->fr[q] = (uint8_t)t->frente;
    const __m128 z = _mm_add_ps(_mm_set1_ps(t->z0), _mm_add_ps(_mm_mul_ps(_mm_set1_ps(t->zx), X), _mm_mul_ps(_mm_set1_ps(t->zy), Y))); const __m128 lo = _mm_set1_ps(0), hi = _mm_set1_ps(1);
    if (o->ms == 1) _mm_store_ps(o->z[0] + q * 4, _mm_min_ps(_mm_max_ps(z, lo), hi)); else for (int s = 0; s < 4; s++) _mm_store_ps(o->z[s] + q * 4, _mm_min_ps(_mm_max_ps(_mm_add_ps(z, _mm_set1_ps(t->zx * ms_pos[s][0] + t->zy * ms_pos[s][1])), lo), hi));
    if (!o->tarde) { if (o->zt || o->st) { o->cub[q] = cub = pruebas(o, q); if (!cub) return; } o->cuenta |= cub; if (o->sinfs) return; }
    const struct sl_prog *F = o->F; float *R = (float *)o->e.r; const __m128 iw = _mm_add_ps(_mm_set1_ps(t->w0), _mm_add_ps(_mm_mul_ps(_mm_set1_ps(t->wx), X), _mm_mul_ps(_mm_set1_ps(t->wy), Y))), w = _mm_div_ps(_mm_set1_ps(1), iw);
    for (uint32_t i = 0; i < F->nre; i++) { const int s = F->re[i].slot; float *d = R + (size_t)F->re[i].reg * SL_N + q * 4; const float *a = t->a[i]; (void)s; if (o->p->vplano[s]) { _mm_store_ps(d, _mm_set1_ps(a[0])); continue; } _mm_store_ps(d, _mm_mul_ps(_mm_add_ps(_mm_set1_ps(a[0]), _mm_add_ps(_mm_mul_ps(_mm_set1_ps(a[1]), X), _mm_mul_ps(_mm_set1_ps(a[2]), Y))), w)); }
    const int32_t *E = F->esp; if (E[SI_FRAGX] >= 0) { const float fx = (float)x + .5f; _mm_store_ps(R + (size_t)E[SI_FRAGX] * SL_N + q * 4, _mm_setr_ps(fx, fx + 1, fx, fx + 1)); } if (E[SI_FRAGY] >= 0) { const float fy = (float)y + .5f; _mm_store_ps(R + (size_t)E[SI_FRAGY] * SL_N + q * 4, _mm_setr_ps(fy, fy, fy + 1, fy + 1)); }
    if (E[SI_FRAGZ] >= 0) _mm_store_ps(R + (size_t)E[SI_FRAGZ] * SL_N + q * 4, z); if (E[SI_FRAGW] >= 0) _mm_store_ps(R + (size_t)E[SI_FRAGW] * SL_N + q * 4, iw); if (E[SI_FRENTE] >= 0) _mm_store_si128((__m128i *)(R + (size_t)E[SI_FRENTE] * SL_N + q * 4), _mm_set1_epi32(t->frente ? -1 : 0));
    if (o->pun) { const float *a = t->a[SL_MAXVAR - 1]; if (E[SI_PUNTOX] >= 0) _mm_store_ps(R + (size_t)E[SI_PUNTOX] * SL_N + q * 4, _mm_add_ps(_mm_set1_ps(a[0]), _mm_mul_ps(_mm_set1_ps(a[2]), X))); if (E[SI_PUNTOY] >= 0) _mm_store_ps(R + (size_t)E[SI_PUNTOY] * SL_N + q * 4, _mm_sub_ps(_mm_set1_ps(a[1]), _mm_mul_ps(_mm_set1_ps(a[2]), Y))); }
    if (++o->nq == SL_N / 4) vacia(o);
}
/* poligono convexo de n lados en 1/256 de punto (contrario a las agujas del reloj, con la y hacia arriba) */
static void rellena(struct obra *o, const struct tri *t, const int32_t (*v)[2], int n)
{
    int32_t mx0 = v[0][0], mx1 = mx0, my0 = v[0][1], my1 = my0; for (int i = 1; i < n; i++) { if (v[i][0] < mx0) mx0 = v[i][0]; if (v[i][0] > mx1) mx1 = v[i][0]; if (v[i][1] < my0) my0 = v[i][1]; if (v[i][1] > my1) my1 = v[i][1]; }
    int x0 = mx0 >> SUB, x1 = (mx1 >> SUB) + 1, y0 = my0 >> SUB, y1 = (my1 >> SUB) + 1; if (x0 < o->x0) x0 = o->x0; if (y0 < o->y0) y0 = o->y0; if (x1 > o->x1) x1 = o->x1; if (y1 > o->y1) y1 = o->y1; if (x0 >= x1 || y0 >= y1) return;
    int64_t A[4], B[4], C[4]; int corto = 1; const int ms = o->ms; int32_t sx[4] = { 128 }, sy[4] = { 128 }; if (ms > 1) for (int s = 0; s < 4; s++) { sx[s] = 128 + (int32_t)(ms_pos[s][0] * 256); sy[s] = 128 + (int32_t)(ms_pos[s][1] * 256); }
    for (int i = 0; i < n; i++) { const int32_t *a = v[i], *b = v[(i + 1) % n]; A[i] = (int64_t)a[1] - b[1]; B[i] = (int64_t)b[0] - a[0]; C[i] = -(A[i] * a[0] + B[i] * a[1]); if (!(A[i] > 0 || (A[i] == 0 && B[i] < 0))) C[i]--; if (A[i] > 400000 || A[i] < -400000 || B[i] > 400000 || B[i] < -400000) corto = 0; }     /* el lado de arriba y el de la izquierda entran */
    const int bx0 = x0 & ~7, by0 = y0 & ~7;
    for (int by = by0; by < y1; by += 8) if (o->de == 1 || es_mia(o, by >> 3)) for (int bx = bx0; bx < x1; bx += 8) {
        /* el bloque de 8x8: fuera, dentro del todo o a trozos */
        int fuera = 0, ent[4], dentro = bx >= x0 && by >= y0 && bx + 8 <= x1 && by + 8 <= y1; int64_t E[4];
        for (int i = 0; i < n; i++) { const int64_t e = A[i] * ((int64_t)bx << SUB) + B[i] * ((int64_t)by << SUB) + C[i]; E[i] = e; const int64_t mx = e + (A[i] > 0 ? A[i] * 2048 : 0) + (B[i] > 0 ? B[i] * 2048 : 0), mn = e + (A[i] < 0 ? A[i] * 2048 : 0) + (B[i] < 0 ? B[i] * 2048 : 0); if (mx < 0) { fuera = 1; break; } ent[i] = mn >= 0; if (mn < 0) dentro = 0; }
        if (fuera) continue; if (dentro) { const uint32_t todo = ms > 1 ? 0xFFFF : 15; for (int y = 0; y < 8; y += 2) for (int x = 0; x < 8; x += 2) cuadrado(o, t, bx + x, by + y, todo); continue; }
        uint64_t mk[4]; for (int s = 0; s < ms; s++) { uint64_t m = ~0ull; for (int i = 0; i < n; i++) { if (ent[i]) continue; int64_t f = E[i] + A[i] * sx[s] + B[i] * sy[s];
            if (corto) {                                                    /* el borde pasa por el bloque y el poligono no es enorme: cabe en 32 bits, de cuatro en cuatro */
                const int a1 = (int)(A[i] << SUB); __m128i p = _mm_add_epi32(_mm_set1_epi32((int)f), _mm_setr_epi32(0, a1, 2 * a1, 3 * a1)), q = _mm_add_epi32(p, _mm_set1_epi32(4 * a1)); const __m128i b1 = _mm_set1_epi32((int)(B[i] << SUB)); uint64_t k = 0;
                for (int y = 0; y < 8; y++) { k |= (uint64_t)(uint32_t)(_mm_movemask_ps(_mm_castsi128_ps(p)) | _mm_movemask_ps(_mm_castsi128_ps(q)) << 4) << (8 * y); p = _mm_add_epi32(p, b1); q = _mm_add_epi32(q, b1); }
                m &= ~k; if (!m) break; continue;
            }
            const int64_t a = A[i] << SUB, b = B[i] << SUB; uint64_t k = 0; for (int y = 0; y < 8; y++, f += b) { int64_t g = f; uint32_t r = 0; for (int x = 0; x < 8; x++, g += a) r |= (uint32_t)((uint64_t)~g >> 63) << x; k |= (uint64_t)r << (8 * y); } m &= k; if (!m) break; } mk[s] = m; }
        uint64_t rec = ~0ull; if (bx < x0) rec &= 0x0101010101010101ull * (uint8_t)(255 << (x0 - bx)); if (bx + 8 > x1) rec &= 0x0101010101010101ull * (uint8_t)(255 >> (bx + 8 - x1)); if (by < y0) rec &= ~0ull << (8 * (y0 - by)); if (by + 8 > y1) rec &= ~0ull >> (8 * (by + 8 - y1));
        for (int y = 0; y < 8; y += 2) for (int x = 0; x < 8; x += 2) { uint32_t c = 0; for (int s = 0; s < ms; s++) { const uint64_t m = mk[s] & rec; c |= (uint32_t)((m >> (y * 8 + x) & 3) | (m >> (y * 8 + x + 8) & 3) << 2) << (4 * s); } if (c) cuadrado(o, t, bx + x, by + y, c); }
    }
}
/* un vertice ya sombreado: x y z w, tamano de punto, y sus valores */
static int planos(struct obra *o, struct tri *t, const float *a, const float *b, const float *c, const float *S /* x y z 1/w de los tres */, const float *plano)
{
    const float x0 = S[0], y0 = S[1], x1 = S[4] - x0, y1 = S[5] - y0, x2 = S[8] - x0, y2 = S[9] - y0, d = x1 * y2 - x2 * y1; if (!(d > 0 || d < 0)) return 0; const float k = 1 / d; t->x0 = x0; t->y0 = y0;
#define PL(p, q, r, A, X, Y) { const float u = (q) - (p), v = (r) - (p); A = (p); X = (u * y2 - v * y1) * k; Y = (v * x1 - u * x2) * k; }
    PL(S[2], S[6], S[10], t->z0, t->zx, t->zy) PL(S[3], S[7], S[11], t->w0, t->wx, t->wy)
    const struct sl_prog *F = o->F; for (uint32_t i = 0; i < F->nre; i++) { const int s = 5 + F->re[i].slot; if (o->p->vplano[F->re[i].slot]) { t->a[i][0] = plano[s]; continue; } const float p = a[s] * S[3], q = b[s] * S[7], r = c[s] * S[11]; PL(p, q, r, t->a[i][0], t->a[i][1], t->a[i][2]) }
    return 1;
}
static void ventana(const struct obra *o, const float *v, float *S)
{
    const struct gl *g = o->g; const float w = 1 / v[3]; S[0] = (v[0] * w * .5f + .5f) * (float)g->vp[2] + (float)g->vp[0]; S[1] = (v[1] * w * .5f + .5f) * (float)g->vp[3] + (float)g->vp[1]; S[2] = (v[2] * w * .5f + .5f) * (o->df - o->dn) + o->dn; S[3] = w;
}
#define FIJO(f) ((int32_t)((f) * 256.f + ((f) < 0 ? -.5f : .5f)))
static void un_tri(struct obra *o, const float *a, const float *b, const float *c, const float *plano)
{
    float S[12]; ventana(o, a, S); ventana(o, b, S + 4); ventana(o, c, S + 8); int32_t v[3][2]; for (int i = 0; i < 3; i++) for (int k = 0; k < 2; k++) v[i][k] = FIJO(S[i * 4 + k]);
    const int64_t ar = (int64_t)(v[1][0] - v[0][0]) * (v[2][1] - v[0][1]) - (int64_t)(v[2][0] - v[0][0]) * (v[1][1] - v[0][1]); if (!ar) return; const struct gl *g = o->g; const int fr = (ar > 0) == (g->front == 0x0901);
    if (g->c_cull && (g->cull == 0x0408 || (g->cull == 0x0404) == fr)) return; struct tri t; t.frente = fr; for (int i = 0; i < 3; i++) for (int k = 0; k < 2; k++) S[i * 4 + k] = (float)v[i][k] * (1.f / 256);
    if (o->de > 1) { int32_t m = v[0][1], n = m; for (int i = 1; i < 3; i++) { if (v[i][1] < m) m = v[i][1]; if (v[i][1] > n) n = v[i][1]; } m >>= SUB + 3; n >>= SUB + 3; if (n - m < o->de - 1) { int si = 0; for (; m <= n; m++) si |= es_mia(o, m); if (!si) return; } }
    if (!planos(o, &t, a, b, c, S, plano)) return;
    if (g->c_po) { float mx = t.zx < 0 ? -t.zx : t.zx, my = t.zy < 0 ? -t.zy : t.zy; float d = (mx > my ? mx : my) * g->po[0] + g->po[1] * (1.f / 16777216.f); t.z0 += d; }
    if (ar < 0) { int32_t q = v[1][0]; v[1][0] = v[2][0]; v[2][0] = q; q = v[1][1]; v[1][1] = v[2][1]; v[2][1] = q; }
    rellena(o, &t, (const int32_t (*)[2])v, 3);
}
/* recorta contra cerca, lejos y una franja ancha alrededor de la ventana */
static float dist(const struct obra *o, const float *v, int p) { const float kx = o->g->vp[2] > 0 ? 32000.f / (float)o->g->vp[2] : 1, ky = o->g->vp[3] > 0 ? 32000.f / (float)o->g->vp[3] : 1; switch (p) { case 0: return v[2] + v[3]; case 1: return v[3] - v[2]; case 2: return kx * v[3] - v[0]; case 3: return kx * v[3] + v[0]; case 4: return ky * v[3] - v[1]; case 5: return ky * v[3] + v[1]; } return v[3] - 1e-10f; }
static int recorta(const struct obra *o, float (*p)[5 + SL_MAXVAR], int n, int nv, uint32_t que)
{
    float q[12][5 + SL_MAXVAR];
    for (int k = 6; k >= 0 && n; k--) if (que >> k & 1) { int m = 0; for (int i = 0; i < n; i++) { const float *a = p[i], *b = p[(i + 1) % n]; const float da = dist(o, a, k), db = dist(o, b, k); if (da >= 0) memcpy(q[m++], a, (size_t)nv * 4); if ((da >= 0) != (db >= 0) && m < 12) { const float t = da / (da - db); for (int j = 0; j < nv; j++) q[m][j] = a[j] + (b[j] - a[j]) * t; m++; } if (m >= 11) break; } memcpy(p, q, sizeof q[0] * (size_t)m); n = m; }
    return n;
}
static uint32_t fuera(const struct obra *o, const float *v) { uint32_t r = 0; for (int k = 0; k < 7; k++) if (!(dist(o, v, k) >= 0)) r |= 1u << k; return r; }
static void triangulo(struct obra *o, const float *a, const float *b, const float *c, const float *pl)
{
    const uint32_t x = fuera(o, a), y = fuera(o, b), z = fuera(o, c); if (x & y & z) return; if (!(x | y | z)) { un_tri(o, a, b, c, pl); return; }
    if (!(a[3] == a[3] && b[3] == b[3] && c[3] == c[3] && a[0] == a[0] && b[0] == b[0] && c[0] == c[0])) return;
    float p[12][5 + SL_MAXVAR]; const int nv = 5 + o->F->tent; memcpy(p[0], a, (size_t)nv * 4); memcpy(p[1], b, (size_t)nv * 4); memcpy(p[2], c, (size_t)nv * 4); const int n = recorta(o, p, 3, nv, x | y | z); for (int i = 1; i + 1 < n; i++) un_tri(o, p[0], p[i], p[i + 1], pl);
}
static void linea(struct obra *o, const float *a, const float *b)
{
    const uint32_t x = fuera(o, a), y = fuera(o, b); if (x & y) return; float p[2][5 + SL_MAXVAR]; const int nv = 5 + o->F->tent; memcpy(p[0], a, (size_t)nv * 4); memcpy(p[1], b, (size_t)nv * 4);
    for (int k = 6; k >= 0; k--) if ((x | y) >> k & 1) { const float da = dist(o, p[0], k), db = dist(o, p[1], k); if (da < 0 && db < 0) return; if ((da >= 0) == (db >= 0)) continue; const float t = da / (da - db); float *q = da < 0 ? p[0] : p[1]; for (int j = 0; j < nv; j++) q[j] = p[0][j] + (p[1][j] - p[0][j]) * t; }
    float S[12]; ventana(o, p[0], S); ventana(o, p[1], S + 4); const float dx = S[4] - S[0], dy = S[5] - S[1]; const int hor = (dx < 0 ? -dx : dx) >= (dy < 0 ? -dy : dy); const float h = .5f; float px = hor ? 0 : h, py = hor ? h : 0; if (o->ms > 1) { const float l = raizf(dx * dx + dy * dy); if (!(l > 0)) return; px = -dy / l * h; py = dx / l * h; }
    struct tri t; memset(&t, 0, sizeof t); t.frente = 1; const float l2 = dx * dx + dy * dy; if (!(l2 > 0)) return; const float ux = dx / l2, uy = dy / l2; t.x0 = S[0]; t.y0 = S[1];
#define RE(p, q, A, X, Y) { const float u = (q) - (p); A = (p); X = u * ux; Y = u * uy; }
    RE(S[2], S[6], t.z0, t.zx, t.zy) RE(S[3], S[7], t.w0, t.wx, t.wy) for (uint32_t i = 0; i < o->F->nre; i++) { const int s = 5 + o->F->re[i].slot; if (o->p->vplano[o->F->re[i].slot]) t.a[i][0] = b[s]; else RE(p[0][s] * S[3], p[1][s] * S[7], t.a[i][0], t.a[i][1], t.a[i][2]) }
    int32_t v[4][2] = { { FIJO(S[0] - px), FIJO(S[1] - py) }, { FIJO(S[4] - px), FIJO(S[5] - py) }, { FIJO(S[4] + px), FIJO(S[5] + py) }, { FIJO(S[0] + px), FIJO(S[1] + py) } }; int64_t ar = 0; for (int i = 0; i < 4; i++) ar += (int64_t)v[i][0] * v[(i + 1) & 3][1] - (int64_t)v[(i + 1) & 3][0] * v[i][1]; if (!ar) return;
    if (ar < 0) for (int k = 0; k < 2; k++) { int32_t q = v[1][k]; v[1][k] = v[3][k]; v[3][k] = q; } rellena(o, &t, (const int32_t (*)[2])v, 4);
}
static void punto(struct obra *o, const float *a)
{
    if (fuera(o, a) & 0x43) return; float S[4]; ventana(o, a, S); float d = a[4]; if (!(d > 0)) return; if (d < 1) d = 1; if (d > 1024) d = 1024; const float r = d * .5f; if (S[0] + r < -20000 || S[0] - r > 20000 || S[1] + r < -20000 || S[1] - r > 20000) return; if (S[0] < -((float)0) - r || S[1] < -r) return;
    struct tri t; memset(&t, 0, sizeof t); t.frente = 1; t.x0 = S[0]; t.y0 = S[1]; t.z0 = S[2]; t.w0 = S[3]; for (uint32_t i = 0; i < o->F->nre; i++) { const int s = o->F->re[i].slot; t.a[i][0] = o->p->vplano[s] ? a[5 + s] : a[5 + s] * S[3]; } t.a[SL_MAXVAR - 1][0] = .5f; t.a[SL_MAXVAR - 1][1] = .5f; t.a[SL_MAXVAR - 1][2] = 1 / d;
    int32_t v[4][2] = { { FIJO(S[0] - r), FIJO(S[1] - r) }, { FIJO(S[0] + r), FIJO(S[1] - r) }, { FIJO(S[0] + r), FIJO(S[1] + r) }, { FIJO(S[0] - r), FIJO(S[1] + r) } }; o->pun = 1; rellena(o, &t, (const int32_t (*)[2])v, 4); o->pun = 0;
}

/* ------------------------------------------------------------ vertices */
static int tam_tipo(uint32_t t) { switch (t) { case 0x1400: case 0x1401: return 1; case 0x1402: case 0x1403: case 0x140B: return 2; default: return 4; } }
static void leeatr(const struct glat_v *a, const float *fijo, int b, int c, const uint32_t *ix, const uint32_t *inst, int n, uint32_t *o)
{
    static const float def[4] = { 0, 0, 0, 1 }; if (!a->on || !a->b) { for (int i = 0; i < n; i++) memcpy(&o[i], &fijo[c], 4); return; }
    if (c >= a->n) { uint32_t v; if (a->ent) v = c == 3; else memcpy(&v, &def[c], 4); for (int i = 0; i < n; i++) o[i] = v; return; }
    const uint32_t t = a->tipo, em = t == 0x8D9F || t == 0x8368, tm = (uint32_t)tam_tipo(t), ps = a->paso ? (uint32_t)a->paso : em ? 4 : tm * (uint32_t)a->n; const uint8_t *d = a->b->d; const uint32_t tot = a->b->n, pide = em ? 4 : tm; (void)b;
    for (int i = 0; i < n; i++) {
        const uint64_t k = (uint64_t)a->off + (uint64_t)(a->div ? inst[i] / (uint32_t)a->div : ix[i]) * ps + (em ? 0 : (uint64_t)c * tm); float f = 0; if (k + pide > tot) { o[i] = 0; continue; } const uint8_t *p = d + k;
        if (t == 0x1406) { memcpy(&o[i], p, 4); continue; } int32_t v = 0; uint32_t u = 0;
        switch (t) { case 0x1400: v = (int8_t)p[0]; break; case 0x1401: v = p[0]; break; case 0x1402: { int16_t s; memcpy(&s, p, 2); v = s; break; } case 0x1403: { uint16_t s; memcpy(&s, p, 2); v = s; break; } case 0x1404: memcpy(&v, p, 4); break; case 0x1405: memcpy(&u, p, 4); break; case 0x140B: { uint16_t s; memcpy(&s, p, 2); f = gl_hf(s); memcpy(&o[i], &f, 4); continue; }
            case 0x8D9F: memcpy(&u, p, 4); v = c == 3 ? (int32_t)u >> 30 : (int32_t)(u << (22 - 10 * c)) >> 22; f = a->norm ? (float)v / (c == 3 ? 1.f : 511.f) : (float)v; if (a->norm && f < -1) f = -1; memcpy(&o[i], &f, 4); continue; case 0x8368: memcpy(&u, p, 4); v = (int32_t)(c == 3 ? u >> 30 : u >> (10 * c) & 1023); f = a->norm ? (float)v / (c == 3 ? 3.f : 1023.f) : (float)v; memcpy(&o[i], &f, 4); continue; }
        if (a->ent) { o[i] = t == 0x1405 ? u : (uint32_t)v; continue; }
        if (t == 0x1405) f = a->norm ? (float)((double)u / 4294967295.0) : (float)u; else if (a->norm) { f = (float)v / (t == 0x1400 ? 127.f : t == 0x1401 ? 255.f : t == 0x1402 ? 32767.f : t == 0x1403 ? 65535.f : 2147483647.f); if (f < -1) f = -1; } else f = (float)v;
        memcpy(&o[i], &f, 4);
    }
}
static int registros(struct gl *g, int k, uint32_t n) { struct glej *j = &g->ej[k]; if (j->nreg >= n && j->r) return 1; if (j->r) kfree(((void **)j->r)[-1]); j->r = 0; j->nreg = 0; uint8_t *m = (uint8_t *)kmalloc((size_t)(n + 1) * SL_N * 4 + 128); if (!m) return 0; uint8_t *a = (uint8_t *)(((uintptr_t)m + 64 + 63) & ~(uintptr_t)63); ((void **)a)[-1] = m; j->r = (uint32_t *)a; j->nreg = n; return 1; }
static void prepara(const struct sl_prog *P, struct sl_ej *e, const uint32_t *uv)     /* constantes, uniformes y lo que solo depende de ellos: una vez por dibujo */
{
    e->uni = uv; e->texf = texf; e->tamf = tamf; e->cap = 1u << 16; for (uint32_t i = 0; i < P->ncte; i++) { uint32_t *d = e->r + (size_t)P->cte[i].reg * SL_N; const __m128i v = _mm_set1_epi32((int)P->cte[i].v); for (int k = 0; k < SL_N; k += 4) _mm_store_si128((__m128i *)(d + k), v); }
    for (uint32_t i = 0; i < P->nru; i++) { uint32_t *d = e->r + (size_t)P->ru[i].reg * SL_N; const __m128i v = _mm_set1_epi32((int)uv[P->ru[i].slot]); for (int k = 0; k < SL_N; k += 4) _mm_store_si128((__m128i *)(d + k), v); }
    sl_corre(P, e, P->pre, P->npre, SL_N);
}
static void sombrea(struct gl *g, struct glprog *p, struct sl_ej *e, const uint32_t *ix, uint32_t nn, uint32_t in0, uint32_t ini, uint32_t n, float *o, int nv)   /* de ini a n; ix lleva nn vertices, que se repiten en cada ejemplar; o: nv floats cada uno */
{
    const struct sl_prog *V = p->p[0]; uint32_t *R = e->r;
    for (uint32_t h = ini; h < n; h += SL_N) {
        const int k = n - h < SL_N ? (int)(n - h) : SL_N; uint32_t t[SL_N], q[SL_N]; { uint32_t a = h % nn, b = in0 + h / nn; for (int i = 0; i < SL_N; i++) { t[i] = ix[a]; q[i] = b; if (i + 1 < k && ++a == nn) { a = 0; b++; } } } const int kk = (k + 7) & ~7;
        for (uint32_t i = 0; i < p->nle; i++) { const struct gllig *l = &p->le[i]; leeatr(&g->vao->a[l->loc], g->atr[l->loc], l->b, l->c, t, q, kk, R + (size_t)l->reg * SL_N); }
        if (V->esp[SI_VERT] >= 0) memcpy(R + (size_t)V->esp[SI_VERT] * SL_N, t, sizeof t); if (V->esp[SI_INST] >= 0) memcpy(R + (size_t)V->esp[SI_INST] * SL_N, q, sizeof q);
        sl_corre(V, e, V->cod, V->ncod, kk);
        for (int c = 0; c < 4; c++) { const float *s = (const float *)R + (size_t)V->rpos[c] * SL_N; for (int i = 0; i < k; i++) o[(h + (uint32_t)i) * (uint32_t)nv + (uint32_t)c] = s[i]; }
        if (V->rtam >= 0) { const float *s = (const float *)R + (size_t)V->rtam * SL_N; for (int i = 0; i < k; i++) o[(h + (uint32_t)i) * (uint32_t)nv + 4] = s[i]; } else for (int i = 0; i < k; i++) o[(h + (uint32_t)i) * (uint32_t)nv + 4] = 1;
        for (int c = 0; c < p->nvar; c++) { const int r = p->vmap[c]; const float *s = r < 0 ? 0 : (const float *)R + (size_t)r * SL_N; for (int i = 0; i < k; i++) o[(h + (uint32_t)i) * (uint32_t)nv + 5 + (uint32_t)c] = s ? s[i] : 0; }
        if (g->tf->act && !g->tf->pausa && p->ntfv) for (int i = 0; i < k; i++) {      /* transform feedback: los puntos en orden */
            uint32_t of = 0, tt = 0; for (int q = 0; q < p->ntfv; q++) tt += (uint32_t)p->tfv[q].tam; for (int q = 0; q < p->ntfv; q++) for (int c = 0; c < p->tfv[q].tam; c++, of++) { const int b = p->tfsep ? q : 0; struct glbuf *B = g->tf->b[b].b; if (!B) continue; const uint64_t pos = (uint64_t)g->tf->b[b].off + ((uint64_t)g->tf->esc * (p->tfsep ? (uint32_t)p->tfv[q].tam : tt) + (p->tfsep ? (uint32_t)c : of)) * 4; if (pos + 4 > B->n) continue; int r = p->tfv[q].slot < 0 ? V->rpos[c] : V->rs[p->tfv[q].slot + c]; uint32_t v = r == 0xFFFF || r < 0 ? 0 : R[(size_t)r * SL_N + (size_t)i]; memcpy(B->d + pos, &v, 4); }
            g->tf->esc++; }
    }
}
static uint32_t indice(const uint8_t *d, uint32_t t, uint32_t i) { if (t == 0x1401) return d[i]; if (t == 0x1403) { uint16_t v; memcpy(&v, d + (size_t)i * 2, 2); return v; } uint32_t v; memcpy(&v, d + (size_t)i * 4, 4); return v; }
static void sube_bloques(struct gl *g, struct glprog *p);
/* ---- un dibujo entre varios nucleos: primero los vertices, a trozos; luego cada nucleo recorre todos los triangulos y pinta solo sus filas, y asi
 * dentro de cada punto el orden es el de siempre */
struct dib { struct gl *g; struct glprog *p; const uint32_t *ix; const uint8_t *id; float *vb; int nv, indexado, denso, m, lote, de; uint32_t itipo, modo, mn, nn, in0; struct obra *o[WH_N + 1]; struct sl_ej ev[WH_N + 1]; };
static void parte_vertices(struct dib *d, int k)
{
    const uint32_t n = d->nn * (uint32_t)d->lote, t = (n / (uint32_t)d->de + SL_N - 1) / SL_N * SL_N, a = t * (uint32_t)k, b = k == d->de - 1 || a + t > n ? n : a + t; if (a < b) sombrea(d->g, d->p, &d->ev[k], d->ix, d->nn, d->in0, a, b, d->vb, d->nv);
}
static void parte_puntos(struct dib *d, int k)
{
    struct obra *o = d->o[k]; const int v2 = d->g->v2; const uint32_t re = d->itipo == 0x1401 ? 255 : d->itipo == 0x1403 ? 65535 : ~0u;
    for (int in = 0; in < d->lote; in++) {
        const float *vb = d->vb + (size_t)in * d->nn * (size_t)d->nv; int a = 0;
#define VT(i) (vb + (size_t)(d->indexado && d->denso ? indice(d->id, d->itipo, (uint32_t)(i)) - d->mn : (uint32_t)(i)) * (size_t)d->nv)
        while (a < d->m) {
            int b = a; if (d->indexado && v2) { while (b < d->m && indice(d->id, d->itipo, (uint32_t)b) != re) b++; } else b = d->m; const int l = b - a;
            switch (d->modo) {
            case 0: for (int i = 0; i < l; i++) punto(o, VT(a + i)); break;
            case 1: for (int i = 0; i + 1 < l; i += 2) linea(o, VT(a + i), VT(a + i + 1)); break;
            case 2: case 3: for (int i = 0; i + 1 < l; i++) linea(o, VT(a + i), VT(a + i + 1)); if (d->modo == 2 && l > 1) linea(o, VT(a + l - 1), VT(a)); break;
            case 4: for (int i = 0; i + 2 < l; i += 3) { const float *c = VT(a + i + 2); triangulo(o, VT(a + i), VT(a + i + 1), c, c); } break;
            case 5: for (int i = 0; i + 2 < l; i++) { const float *c = VT(a + i + 2); if (i & 1) triangulo(o, VT(a + i + 1), VT(a + i), c, c); else triangulo(o, VT(a + i), VT(a + i + 1), c, c); } break;
            case 6: for (int i = 1; i + 1 < l; i++) { const float *c = VT(a + i + 1); triangulo(o, VT(a), VT(a + i), c, c); } break;
            }
            a = b + 1;
        }
    }
    vacia(o);
}
struct encargo { struct dib *d; void (*f)(struct dib *, int); int k; };
static void hace(void *a) { struct encargo *e = (struct encargo *)a; e->f(e->d, e->k); }
static void entre(struct dib *d, void (*f)(struct dib *, int))
{
    struct encargo e[WH_N + 1]; int h[WH_N + 1]; for (int k = 1; k < d->de; k++) { e[k].d = d; e[k].f = f; e[k].k = k; h[k] = wh_lanza(hace, &e[k]); }
    f(d, 0); for (int k = 1; k < d->de; k++) if (h[k] < 0) f(d, k);
    for (int k = 1; k < d->de; k++) if (h[k] >= 0) { int q; while ((q = wh_sigue(h[k])) == 1) for (int i = 0; i < 20; i++) _mm_pause(); if (q < 0) f(d, k); }      /* si un ayudante se muere, su parte se hace aqui */
}
/* cuantos puntos de pantalla puede tocar: el rectangulo que rodea a los vertices */
static float ocupa(const struct obra *o, const float *vb, uint32_t n, int nv)
{
    const uint32_t pa = n > 256 ? n / 256 : 1; float a = 1, b = -1, c = 1, d = -1; for (uint32_t i = 0; i < n; i += pa) { const float *v = vb + (size_t)i * (size_t)nv; if (!(v[3] > 0)) { a = c = -1; b = d = 1; break; } const float x = v[0] / v[3], y = v[1] / v[3]; if (x < a) a = x; if (x > b) b = x; if (y < c) c = y; if (y > d) d = y; }
    if (a < -1) a = -1; if (b > 1) b = 1; if (c < -1) c = -1; if (d > 1) d = 1; float w = (b - a) * .5f * (float)o->g->vp[2], h = (d - c) * .5f * (float)o->g->vp[3]; if (w > (float)(o->x1 - o->x0)) w = (float)(o->x1 - o->x0); if (h > (float)(o->y1 - o->y0)) h = (float)(o->y1 - o->y0); return w > 0 && h > 0 ? w * h : 0;
}
void gl_dibuja(struct gl *g, uint32_t modo, int pri, int n, uint32_t itipo, uint32_t ioff, int inst, int indexado)
{
    struct glprog *p = g->prog; const struct sl_prog *V = p->p[0], *F = p->p[1]; if (n <= 0 || inst <= 0) return; if (p->nbl) sube_bloques(g, p);
    const size_t to = (sizeof(struct obra) + 63) & ~(size_t)63; void *om = kmalloc(to * (WH_N + 1) + 64); if (!om) { gl_error(g, E_MEM); return; } struct obra *o = (struct obra *)(((uintptr_t)om + 63) & ~(uintptr_t)63); memset(o, 0, sizeof *o); o->g = g; o->p = p; o->F = F; o->dn = g->dn; o->df = g->df; o->de = 1; struct tsam *tv = 0, *tf = 0; struct dib d; memset(&d, 0, sizeof d); d.g = g; d.p = p; d.modo = modo; d.itipo = itipo; d.indexado = indexado; d.de = 1; d.o[0] = o; uint32_t *ix = 0; float *vb = 0;
    if (!registros(g, 0, V->nreg) || !registros(g, WH_N + 1, F->nreg)) { gl_error(g, E_MEM); goto fin; }
    d.ev[0].r = g->ej[0].r; o->e.r = g->ej[WH_N + 1].r; tv = texturas(g, p, 0); tf = texturas(g, p, 1); if ((V->hay_tex && !tv) || (F->hay_tex && !tf)) { gl_error(g, E_MEM); goto fin; } d.ev[0].tex = tv; o->e.tex = tf; prepara(V, &d.ev[0], p->uv[0]);
    /* destino */
    int W = 1 << 30, H = 1 << 30, hay = 0; o->ms = 1; o->ncol = g->v2 || g->fbd ? GL_COL : 1; for (int i = 0; i < o->ncol; i++) { o->col[i] = fb_col(g, g->fbd, i); if (o->col[i]) { if (o->col[i]->w < W) W = o->col[i]->w; if (o->col[i]->h < H) H = o->col[i]->h; o->ms = o->col[i]->ms; hay = 1; } }
    struct glimg *zp = fb_prof(g, g->fbd, 0), *sp = fb_prof(g, g->fbd, 1); if (zp) { if (zp->w < W) W = zp->w; if (zp->h < H) H = zp->h; if (!hay) o->ms = zp->ms; } if (sp) { if (sp->w < W) W = sp->w; if (sp->h < H) H = sp->h; } if (W == 1 << 30) { if (g->fbd && !zp && !sp) { struct glimg *q = 0; for (int i = 0; i < GL_COL && !q; i++) q = at_img(&g->fbd->col[i]); if (q) { W = q->w; H = q->h; } } if (W == 1 << 30) W = H = 0; }
    o->prof = zp; o->plan = sp; o->zt = zp && g->c_prof; o->zw = o->zt && g->zw; o->st = sp && g->c_plan; o->tarde = F->rmata >= 0 || F->rprof >= 0 || (g->c_a2c && o->ms > 1) || (g->c_cov && o->ms > 1);
    o->x0 = 0; o->y0 = 0; o->x1 = W; o->y1 = H; if (g->c_sc) { if (g->sc[0] > o->x0) o->x0 = g->sc[0]; if (g->sc[1] > o->y0) o->y0 = g->sc[1]; int64_t a = (int64_t)g->sc[0] + g->sc[2], b = (int64_t)g->sc[1] + g->sc[3]; if (a < o->x1) o->x1 = (int)(a < 0 ? 0 : a); if (b < o->y1) o->y1 = (int)(b < 0 ? 0 : b); }
    { int x = 0; for (int i = 0; i < o->ncol; i++) if (o->col[i] && (i < F->ncolor || (F->reparte && F->ncolor)) && (g->cm[i][0] | g->cm[i][1] | g->cm[i][2] | g->cm[i][3])) x = 1; o->sinfs = !x && !o->tarde; }
    const int sin_r = g->c_rd; const int nv = 5 + p->nvar; const uint8_t *id = 0; uint32_t mn = 0, mx = 0; if (indexado) { id = g->vao->ind->d + ioff; mn = ~0u; const uint32_t re = itipo == 0x1401 ? 255 : itipo == 0x1403 ? 65535 : ~0u; for (int i = 0; i < n; i++) { const uint32_t v = indice(id, itipo, (uint32_t)i); if (g->v2 && v == re) continue; if (v < mn) mn = v; if (v > mx) mx = v; } if (mn > mx) goto fin; }
    /* que vertices: el tramo entero si los indices lo aprovechan; si no, uno por indice. Y si son pocos y hay muchos ejemplares, varios de una vez */
    const int denso = indexado && (uint64_t)mx - mn + 1 <= (uint64_t)n * 3 + 1000; const int lista3 = modo == 4 && !indexado; const uint32_t tanda = lista3 ? 3 * 8192 : 0; const uint32_t total = indexado ? denso ? mx - mn + 1 : (uint32_t)n : (uint32_t)n, cab = tanda && total > tanda ? tanda : total;
    int lote = 1; if (inst > 1 && total < 8192) { lote = (int)(16384 / total); if (lote > inst) lote = inst; }
    ix = (uint32_t *)kmalloc((size_t)(cab + 1) * 4); { const uint64_t pide = (uint64_t)cab * (uint64_t)lote * (uint64_t)nv * 4; if (pide < 1u << 30) { if (g->nvb < pide) { if (g->vb) kfree(g->vb); g->vb = (float *)kmalloc(pide); g->nvb = g->vb ? (uint32_t)pide : 0; } vb = g->vb; } } if (!ix || !vb) { gl_error(g, E_MEM); goto fin; }
    d.ix = ix; d.id = id; d.vb = vb; d.nv = nv; d.denso = denso; d.mn = mn; const int tf_va = g->tf->act && !g->tf->pausa && p->ntfv; int hay_v = 1, hay_p = 0, libres = -1; if (!sin_r) { prepara(F, &o->e, p->uv[1]); hay_p = 1; }
    const uint64_t t0 = timer_get_uptime_ms(); for (int in = 0; in < inst; in += lote) { if (in && timer_get_uptime_ms() - t0 > 8000) break;      /* un dibujo sin fin no se queda con la pagina */
    for (uint32_t h = 0; h < total; h += cab) {
        const uint32_t nn = total - h < cab ? total - h : cab; for (uint32_t i = 0; i < nn; i++) ix[i] = indexado ? denso ? mn + i : indice(id, itipo, i) : (uint32_t)pri + h + i;
        d.nn = nn; d.in0 = (uint32_t)in; d.lote = inst - in < lote ? inst - in : lote; d.m = indexado ? n : (int)nn; const uint32_t nt = nn * (uint32_t)d.lote;
        d.de = 1; if (nt * V->ncod > 200000 && !tf_va) { if (libres < 0) libres = wh_libres(); for (; hay_v <= libres; hay_v++) { if (!registros(g, hay_v, V->nreg)) break; d.ev[hay_v].r = g->ej[hay_v].r; d.ev[hay_v].tex = tv; prepara(V, &d.ev[hay_v], p->uv[0]); } d.de = hay_v; }
        entre(&d, parte_vertices); if (sin_r) continue;
        const float ar = ocupa(o, vb, nt, nv); d.de = 1; if (ar > 3000 && (ar * (float)(F->ncod + 20) > 400000 || d.m * d.lote > 3000)) {
            if (libres < 0) libres = wh_libres(); for (; hay_p <= libres; hay_p++) { if (!registros(g, WH_N + 1 + hay_p, F->nreg)) break; struct obra *q = d.o[hay_p] = (struct obra *)((char *)o + to * (size_t)hay_p); memcpy(q, o, sizeof *o); q->cuenta = 0; q->nq = 0; q->e.r = g->ej[WH_N + 1 + hay_p].r; prepara(F, &q->e, p->uv[1]); } d.de = hay_p; }
        for (int k = 0; k < d.de; k++) { d.o[k]->yo = k; d.o[k]->de = d.de; } entre(&d, parte_puntos);
    } }
    for (int k = 1; k < hay_p; k++) o->cuenta |= d.o[k]->cuenta;
    if (o->cuenta) for (int i = 0; i < 2; i++) if (g->qry[i]) g->qry[i]->val = 1; if (!g->fbd) g->sucio = 1;
fin: if (ix) kfree(ix); if (tv) kfree(tv); if (tf) kfree(tf); kfree(om); g->draws++;
}
static void miembro(const struct sl_prog *P, struct sl_ty t, const uint8_t *d, uint32_t n, uint32_t off, uint32_t *o, int fila)       /* de std140 a escalares seguidos */
{
    const int m = t.n ? t.n : 1; int al, tm; extern int gl_al140(const struct sl_prog *P, struct sl_ty t, int *tam, int fila); struct sl_ty e = t; e.n = 0; al = gl_al140(P, e, &tm, fila); const int ps = t.n ? (tm + 15) / 16 * 16 : tm; (void)al; const int ne = sl_tam(P, e);
    for (int k = 0; k < m; k++) { const uint32_t b = off + (uint32_t)(k * ps); uint32_t *w = o + k * ne;
        if (t.b == SB_STRUCT) { const struct sl_st *s = &P->st[t.s]; int q = 0; for (int i = 0; i < s->nc; i++) { int z, a = gl_al140(P, s->c[i].t, &z, fila); q = (q + a - 1) / a * a; miembro(P, s->c[i].t, d, n, b + (uint32_t)q, w + s->c[i].off, fila); q += z; } continue; }
        for (int c = 0; c < t.c; c++) for (int r = 0; r < t.r; r++) { const uint32_t x = b + (uint32_t)(t.c > 1 && fila ? r * 16 + c * 4 : c * 16 + r * 4); uint32_t v = 0; if (x + 4 <= n) memcpy(&v, d + x, 4); if (t.b == SB_BOOL) v = v ? 0xFFFFFFFFu : 0; w[c * t.r + r] = v; } }
}
static void sube_bloques(struct gl *g, struct glprog *p)
{
    for (int i = 0; i < p->nbl; i++) { const int b = p->bl[i].bind; if (b < 0 || b >= GL_UBO || !g->ubo[b].b) continue; const struct glbuf *B = g->ubo[b].b; uint32_t off = g->ubo[b].off, n = g->ubo[b].n ? g->ubo[b].n : B->n > off ? B->n - off : 0; if (off + n > B->n) n = B->n > off ? B->n - off : 0;
        for (int s = 0; s < 2; s++) { const int r = p->bl[i].ref[s]; if (r < 0) continue; const struct sl_prog *P = p->p[s]; const struct sl_bloque *q = &P->bl[r & 0xFFFF]; int tm = 0; for (int k = 0; k < q->nm; k++) tm += sl_tam(P, P->mb[q->m0 + k].t); for (int k = 0; k < q->nm; k++) { const struct sl_miembro *m = &P->mb[q->m0 + k]; miembro(P, m->t, B->d + off, n, (uint32_t)m->off, p->uv[s] + m->slot + (r >> 16) * tm, m->fila); } } }
}
