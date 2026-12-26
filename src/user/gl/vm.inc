/* SOMA_1136_WEBGL: ejecuta las operaciones de sl.c, SL_N carriles por registro, en vectores de W (4 con SSE2, 8 con AVX2: vm4.c y vm8.c).
 * Los carriles van de cuatro en cuatro (un cuadrado de 2x2 pixeles): asi salen las derivadas. Las cuentas son las mismas en los dos anchos. */
#include "sl.h"
#include "cad.h"
#if W == 8 || defined(__SSE2__)
#include <immintrin.h>
#endif
typedef float vf __attribute__((vector_size(4 * W))); typedef int32_t vi __attribute__((vector_size(4 * W))); typedef uint32_t vu __attribute__((vector_size(4 * W)));
#if W == 8
#define K(x) ((vf){ x, x, x, x, x, x, x, x })
#define KI(x) ((vi){ x, x, x, x, x, x, x, x })
static inline vf rz(vf a) { return (vf)_mm256_sqrt_ps((__m256)a); }
static inline vi fti(vf a) { return (vi)_mm256_cvttps_epi32((__m256)a); }
static inline vf itf(vi a) { return (vf)_mm256_cvtepi32_ps((__m256i)a); }
#define BAR1(v) ((vf)_mm256_shuffle_ps((__m256)(v), (__m256)(v), 0xF5))   /* 1 1 3 3 */
#define BAR0(v) ((vf)_mm256_shuffle_ps((__m256)(v), (__m256)(v), 0xA0))   /* 0 0 2 2 */
#define BAA1(v) ((vf)_mm256_shuffle_ps((__m256)(v), (__m256)(v), 0xEE))   /* 2 3 2 3 */
#define BAA0(v) ((vf)_mm256_shuffle_ps((__m256)(v), (__m256)(v), 0x44))   /* 0 1 0 1 */
#define ALGUNO(v) _mm256_movemask_ps((__m256)(v))
#else
#define K(x) ((vf){ x, x, x, x })
#define KI(x) ((vi){ x, x, x, x })
#ifdef __SSE2__
static inline vf rz(vf a) { return (vf)_mm_sqrt_ps((__m128)a); }
static inline vi fti(vf a) { return (vi)_mm_cvttps_epi32((__m128)a); }
static inline vf itf(vi a) { return (vf)_mm_cvtepi32_ps((__m128i)a); }
#define BAR1(v) ((vf)_mm_shuffle_ps((__m128)(v), (__m128)(v), 0xF5))
#define BAR0(v) ((vf)_mm_shuffle_ps((__m128)(v), (__m128)(v), 0xA0))
#define BAA1(v) ((vf)_mm_shuffle_ps((__m128)(v), (__m128)(v), 0xEE))
#define BAA0(v) ((vf)_mm_shuffle_ps((__m128)(v), (__m128)(v), 0x44))
#define ALGUNO(v) _mm_movemask_ps((__m128)(v))
#else
static inline vf rz(vf a) { vf r; for (int i = 0; i < 4; i++) r[i] = __builtin_sqrtf(a[i]); return r; }
static inline vi fti(vf a) { vi r; for (int i = 0; i < 4; i++) r[i] = a[i] >= -2147483648.f && a[i] < 2147483648.f ? (int32_t)a[i] : (int32_t)0x80000000; return r; }
static inline vf itf(vi a) { return (vf){ (float)a[0], (float)a[1], (float)a[2], (float)a[3] }; }
#define BAR1(v) ((vf){ (v)[1], (v)[1], (v)[3], (v)[3] })
#define BAR0(v) ((vf){ (v)[0], (v)[0], (v)[2], (v)[2] })
#define BAA1(v) ((vf){ (v)[2], (v)[3], (v)[2], (v)[3] })
#define BAA0(v) ((vf){ (v)[0], (v)[1], (v)[0], (v)[1] })
#define ALGUNO(v) (((vi)(v))[0] < 0 || ((vi)(v))[1] < 0 || ((vi)(v))[2] < 0 || ((vi)(v))[3] < 0)
#endif
#endif
#define SI(m, a, b) ((__typeof__(a))(((vi)(m) & (vi)(a)) | (~(vi)(m) & (vi)(b))))
#define SIGNO KI((int32_t)0x80000000)
static inline vf absv(vf a) { return (vf)((vi)a & KI(0x7FFFFFFF)); }
static inline vf minv(vf a, vf b) { return SI(b < a, b, a); }
static inline vf maxv(vf a, vf b) { return SI(a < b, b, a); }
static inline vf trunca(vf a) { vf t = itf(fti(a)); t = (vf)((vi)t | ((vi)a & SIGNO)); return SI(absv(a) < K(8388608.f), t, a); }
static inline vf suelo(vf a) { vf t = trunca(a); return t - (vf)((vi)(t > a) & (vi)K(1.f)); }
static inline vf techo(vf a) { vf t = trunca(a); vf r = t + (vf)((vi)(t < a) & (vi)K(1.f)); return (vf)((vi)r | ((vi)a & SIGNO)); }
static inline vf cerca(vf a) { const vf m = (vf)(((vi)a & SIGNO) | (vi)K(8388608.f)); vf r = (a + m) - m; r = (vf)((vi)r | ((vi)a & SIGNO)); return SI(absv(a) < K(8388608.f), r, a); }
static inline vf log2v(vf x)
{
    vi neg = x < K(0.f), cero = x == K(0.f), inf = (vi)x == KI(0x7F800000), nan = x != x, den = x < K(1.17549435e-38f); x = SI(den, x * K(8388608.f), x);
    vi u = (vi)x, e = ((u >> 23) & KI(255)) - KI(127); vf m = (vf)((u & KI(0x7FFFFF)) | KI(0x3F800000)); vi g = m > K(1.41421356f); m = SI(g, m * K(.5f), m); e = e - (vi)g; e = e - (den & KI(23));
    vf t = m - K(1.f), z = t * t; vf y = K(7.0376836292e-2f); y = y * t + K(-1.1514610310e-1f); y = y * t + K(1.1676998740e-1f); y = y * t + K(-1.2420140846e-1f); y = y * t + K(1.4249322787e-1f); y = y * t + K(-1.6668057665e-1f); y = y * t + K(2.0000714765e-1f); y = y * t + K(-2.4999993993e-1f); y = y * t + K(3.3333331174e-1f);
    y = y * t * z - K(.5f) * z; vf r = y * K(0.44269504088896340736f) + t * K(0.44269504088896340736f) + y + t + itf(e);
    r = SI(cero, (vf)KI((int32_t)0xFF800000), r); r = SI(inf, x, r); return SI(neg | nan, (vf)KI(0x7FC00000), r);
}
static inline vf exp2v(vf x)
{
    vi nan = x != x; vi alto = x >= K(128.f), bajo = x < K(-149.f); vf c = maxv(minv(x, K(127.99999f)), K(-149.f)); vf f = cerca(c); vi n = fti(f); f = (c - f) * K(0.693147180559945f);
    vf r = K(1.9875691500e-4f); r = r * f + K(1.3981999507e-3f); r = r * f + K(8.3334519073e-3f); r = r * f + K(4.1665795894e-2f); r = r * f + K(1.6666665459e-1f); r = r * f + K(5.0000001201e-1f); r = r * f * f + f + K(1.f);
    vi a = n >> 1, b = n - a; r = r * (vf)((a + KI(127)) << 23) * (vf)((b + KI(127)) << 23); r = SI(alto, (vf)KI(0x7F800000), r); r = SI(bajo, K(0.f), r); return SI(nan, x, r);
}
static inline void senv(vf x, vf *s, vf *c)
{
    vi mal = ~(absv(x) < K(8.0e6f)); vf j = cerca(x * K(0.636619772367581343f)); vi q = fti(SI(mal, K(0.f), j)); vf y = x - j * K(1.5703125f) - j * K(4.837512969970703125e-4f) - j * K(7.54978995489188216e-8f), z = y * y;
    vf a = K(-1.9515295891e-4f); a = a * z + K(8.3321608736e-3f); a = a * z + K(-1.6666654611e-1f); a = a * z * y + y; vf b = K(2.443315711809948e-5f); b = b * z + K(-1.388731625493765e-3f); b = b * z + K(4.166664568298827e-2f); b = b * z * z - K(.5f) * z + K(1.f);
    vi im = (q & KI(1)) != KI(0); if (s) { vf r = SI(im, b, a); r = (vf)((vi)r ^ ((q & KI(2)) << 30)); vi inf = ~(absv(x) < K(3.4e38f)); *s = SI(inf, (vf)KI(0x7FC00000), SI(mal, K(0.f), r)); } if (c) { vf r = SI(im, a, b); r = (vf)((vi)r ^ (((q + KI(1)) & KI(2)) << 30)); vi inf = ~(absv(x) < K(3.4e38f)); *c = SI(inf, (vf)KI(0x7FC00000), SI(mal, K(1.f), r)); }
}
static inline vf atanv(vf x)
{
    vf a = absv(x); vi g = a > K(2.414213562373095f), m = (a > K(0.4142135623730950f)) & ~g; vf y = SI(g, K(1.5707963267948966f), SI(m, K(0.7853981633974483f), K(0.f))), t = SI(g, K(-1.f) / a, SI(m, (a - K(1.f)) / (a + K(1.f)), a)), z = t * t;
    vf r = K(8.05374449538e-2f); r = r * z + K(-1.38776856032e-1f); r = r * z + K(1.99777106478e-1f); r = r * z + K(-3.33329491539e-1f); y = y + r * z * t + t; return (vf)((vi)y | ((vi)x & SIGNO));
}
static inline vf asinv(vf x)
{
    vf a = absv(x); vi g = a > K(.5f); vf z = SI(g, K(.5f) * (K(1.f) - a), a * a), t = SI(g, rz(z), a); vf r = K(4.2163199048e-2f); r = r * z + K(2.4181311049e-2f); r = r * z + K(4.5470025998e-2f); r = r * z + K(7.4953002686e-2f); r = r * z + K(1.6666752422e-1f); r = r * z * t + t; r = SI(g, K(1.5707963267948966f) - (r + r), r); return (vf)((vi)r | ((vi)x & SIGNO));
}
static inline float hf(uint32_t h) { uint32_t s = (h & 0x8000u) << 16, e = h >> 10 & 31, m = h & 1023; union { uint32_t u; float f; } r; if (e == 31) r.u = s | 0x7F800000u | m << 13; else if (e) r.u = s | (e + 112) << 23 | m << 13; else { r.f = (float)m * 5.9604644775390625e-8f; r.u |= s; } return r.f; }
static inline uint32_t fh(uint32_t u) { uint32_t s = u >> 16 & 0x8000u, e = u >> 23 & 255, m = u & 0x7FFFFF; if (e == 255) return s | 0x7C00 | (m ? 0x200 | m >> 13 : 0); int x = (int)e - 112; if (x >= 31) return s | 0x7C00; if (x <= 0) { if (x < -10) return s; m |= 0x800000; uint32_t k = (uint32_t)(14 - x), v = m >> k, r = m & ((1u << k) - 1), h = 1u << (k - 1); return s | (v + (r > h || (r == h && (v & 1)))); } uint32_t v = (uint32_t)x << 10 | m >> 13, r = m & 0x1FFF; return s | (v + (r > 0x1000 || (r == 0x1000 && (v & 1)))); }

void CORRE(const struct sl_prog *p, struct sl_ej *e, const struct sl_in *c, uint32_t nc, int n)
{
    uint32_t *const R = e->r; const int nv = (n + W - 1) / W; uint32_t vueltas = 0; const uint32_t *aux = p ? p->aux : 0;
#define RF(r) ((vf *)(void *)(R + (size_t)(r) * SL_N))
#define RI(r) ((vi *)(void *)(R + (size_t)(r) * SL_N))
#define F1(o, x) case o: { vf *d = RF(q->d); const vf *a = RF(q->a); for (int i = 0; i < nv; i++) { const vf A = a[i]; d[i] = (x); } break; }
#define F2(o, x) case o: { vf *d = RF(q->d); const vf *a = RF(q->a), *b = RF(q->b); for (int i = 0; i < nv; i++) { const vf A = a[i], B = b[i]; d[i] = (x); } break; }
#define C2(o, x) case o: { vi *d = RI(q->d); const vf *a = RF(q->a), *b = RF(q->b); for (int i = 0; i < nv; i++) { const vf A = a[i], B = b[i]; d[i] = (vi)(x); } break; }
#define I1(o, x) case o: { vi *d = RI(q->d); const vi *a = RI(q->a); for (int i = 0; i < nv; i++) { const vi A = a[i]; d[i] = (vi)(x); } break; }
#define I2(o, x) case o: { vi *d = RI(q->d); const vi *a = RI(q->a), *b = RI(q->b); for (int i = 0; i < nv; i++) { const vi A = a[i], B = b[i]; d[i] = (vi)(x); } break; }
#define S2(o, x) case o: { int32_t *d = (int32_t *)R + (size_t)q->d * SL_N; const int32_t *a = (int32_t *)R + (size_t)q->a * SL_N, *b = (int32_t *)R + (size_t)q->b * SL_N; for (int i = 0; i < nv * W; i++) { const int32_t A = a[i], B = b[i]; d[i] = (int32_t)(x); } break; }
    for (uint32_t pc = 0; pc < nc; ) {
        const struct sl_in *q = &c[pc++];
        switch (q->op) {
        I1(OP_MOV, A) F2(OP_ADD, A + B) F2(OP_SUB, A - B) F2(OP_MUL, A * B) F2(OP_DIV, A / B)
        case OP_MAD: { vf *d = RF(q->d); const vf *a = RF(q->a), *b = RF(q->b), *k = RF(q->c); for (int i = 0; i < nv; i++) d[i] = a[i] * b[i] + k[i]; break; }
        case OP_SEL: { vi *d = RI(q->d); const vi *a = RI(q->a), *b = RI(q->b), *k = RI(q->c); for (int i = 0; i < nv; i++) d[i] = (a[i] & b[i]) | (~a[i] & k[i]); break; }
        I1(OP_NEG, A ^ SIGNO) F2(OP_MIN, minv(A, B)) F2(OP_MAX, maxv(A, B)) F1(OP_FLOOR, suelo(A)) F1(OP_CEIL, techo(A)) F1(OP_TRUNC, trunca(A)) F1(OP_ROUND, cerca(A)) F1(OP_FRACT, A - suelo(A)) F1(OP_ABS, absv(A))
        F1(OP_SIGN, SI(A > K(0.f), K(1.f), SI(A < K(0.f), K(-1.f), K(0.f)))) F1(OP_SQRT, rz(A)) F1(OP_RSQ, K(1.f) / rz(A)) F1(OP_EXP2, exp2v(A)) F1(OP_LOG2, log2v(A)) F1(OP_EXP, exp2v(A * K(1.4426950408889634f))) F1(OP_LOG, log2v(A) * K(0.6931471805599453f))
        case OP_POW: { vf *d = RF(q->d); const vf *a = RF(q->a), *b = RF(q->b); for (int i = 0; i < nv; i++) { const vf A = a[i], B = b[i]; vf r = exp2v(B * log2v(A)); r = SI(B == K(0.f), K(1.f), r); d[i] = SI((A == K(0.f)) & (B > K(0.f)), K(0.f), r); } break; }
        case OP_SIN: { vf *d = RF(q->d); const vf *a = RF(q->a); for (int i = 0; i < nv; i++) senv(a[i], &d[i], 0); break; }
        case OP_COS: { vf *d = RF(q->d); const vf *a = RF(q->a); for (int i = 0; i < nv; i++) { vf r; senv(a[i], 0, &r); d[i] = r; } break; }
        case OP_TAN: { vf *d = RF(q->d); const vf *a = RF(q->a); for (int i = 0; i < nv; i++) { vf s, k; senv(a[i], &s, &k); d[i] = s / k; } break; }
        F1(OP_ASIN, asinv(A)) F1(OP_ACOS, SI(A < K(-.5f), K(3.14159265358979f) - K(2.f) * asinv(rz(K(.5f) * (K(1.f) + A))), SI(A > K(.5f), K(2.f) * asinv(rz(K(.5f) * (K(1.f) - A))), K(1.5707963267948966f) - asinv(A)))) F1(OP_ATAN, atanv(A))
        case OP_ATAN2: { vf *d = RF(q->d); const vf *a = RF(q->a), *b = RF(q->b); for (int i = 0; i < nv; i++) { const vf y = a[i], x = b[i]; vi cx = x == K(0.f), cy = y == K(0.f), xn = (vi)x < KI(0); vf z = atanv(y / SI(cx, K(1.f), x)); z = z + (vf)((vi)(x < K(0.f)) & ((vi)K(3.14159265358979f) | ((vi)y & SIGNO)));
            z = SI(cx & ~cy, (vf)((vi)K(1.5707963267948966f) | ((vi)y & SIGNO)), z); z = SI(cy, (vf)((xn & (vi)K(3.14159265358979f)) | ((vi)y & SIGNO)), z); d[i] = z; } break; }
        F1(OP_SINH, SI(absv(A) < K(.01f), A * (K(1.f) + A * A * K(.1666666716f)), K(.5f) * (exp2v(A * K(1.4426950408889634f)) - exp2v(A * K(-1.4426950408889634f))))) F1(OP_COSH, K(.5f) * (exp2v(A * K(1.4426950408889634f)) + exp2v(A * K(-1.4426950408889634f))))
        F1(OP_TANH, SI(absv(A) < K(.01f), A * (K(1.f) - A * A * K(.3333333433f)), K(1.f) - K(2.f) / (exp2v(minv(A, K(20.f)) * K(2.885390081777927f)) + K(1.f)))) F1(OP_ASINH, (vf)((vi)(SI(absv(A) < K(.01f), absv(A) * (K(1.f) - A * A * K(.1666666716f)), log2v(absv(A) + rz(A * A + K(1.f))) * K(0.6931471805599453f))) | ((vi)A & SIGNO))) F1(OP_ACOSH, log2v(A + rz(A * A - K(1.f))) * K(0.6931471805599453f))
        F1(OP_ATANH, SI(absv(A) < K(.01f), A * (K(1.f) + A * A * K(.3333333433f)), K(.5f) * log2v((K(1.f) + A) / (K(1.f) - A)) * K(0.6931471805599453f)))
        C2(OP_FLT, A < B) C2(OP_FLE, A <= B) C2(OP_FEQ, A == B) C2(OP_FNE, A != B)
        case OP_ISNAN: { vi *d = RI(q->d); const vf *a = RF(q->a); for (int i = 0; i < nv; i++) d[i] = (vi)(a[i] != a[i]); break; }
        I1(OP_ISINF, (A & KI(0x7FFFFFFF)) == KI(0x7F800000))
        I2(OP_IADD, (vu)A + (vu)B) I2(OP_ISUB, (vu)A - (vu)B) I2(OP_IMUL, (vu)A * (vu)B)
        S2(OP_IDIV, B == 0 ? 0 : B == -1 ? (int32_t)(0u - (uint32_t)A) : A / B) S2(OP_IMOD, B == 0 || B == -1 ? 0 : A % B) S2(OP_UDIV, B ? (uint32_t)A / (uint32_t)B : 0xFFFFFFFFu) S2(OP_UMOD, B ? (uint32_t)A % (uint32_t)B : (uint32_t)A)
        I1(OP_INEG, KI(0) - A) I2(OP_IMIN, SI(A < B, A, B)) I2(OP_IMAX, SI(A > B, A, B)) I2(OP_UMIN, SI((vu)A < (vu)B, A, B)) I2(OP_UMAX, SI((vu)A > (vu)B, A, B)) I1(OP_IABS, SI(A < KI(0), KI(0) - A, A)) I1(OP_ISIGN, (A > KI(0) & KI(1)) | (A < KI(0)))
        I2(OP_ILT, A < B) I2(OP_ILE, A <= B) I2(OP_ULT, (vu)A < (vu)B) I2(OP_ULE, (vu)A <= (vu)B) I2(OP_IEQ, A == B) I2(OP_INE, A != B) I2(OP_AND, A & B) I2(OP_OR, A | B) I2(OP_XOR, A ^ B) I2(OP_ANDN, A & ~B) I1(OP_NOT, ~A)
        S2(OP_SHL, (uint32_t)A << (B & 31)) S2(OP_SHR, A >> (B & 31)) S2(OP_USHR, (uint32_t)A >> (B & 31))
        case OP_F2I: { vi *d = RI(q->d); const vf *a = RF(q->a); for (int i = 0; i < nv; i++) { vf A = a[i]; vi g = A >= K(2147483648.f); d[i] = SI(g, KI(0x7FFFFFFF), SI(A != A, KI(0), fti(A))); } break; }
        case OP_F2U: { vi *d = RI(q->d); const vf *a = RF(q->a); for (int i = 0; i < nv; i++) { vf A = a[i]; vi g = A >= K(2147483648.f), m = A >= K(4294967296.f); vi r = SI(g, fti(A - K(2147483648.f)) ^ SIGNO, fti(A)); d[i] = SI(m, KI(-1), SI(A != A, KI(0), r)); } break; }
        case OP_I2F: { vf *d = RF(q->d); const vi *a = RI(q->a); for (int i = 0; i < nv; i++) d[i] = itf(a[i]); break; }
        case OP_U2F: { vf *d = RF(q->d); const vi *a = RI(q->a); for (int i = 0; i < nv; i++) d[i] = itf((a[i] >> 16) & KI(0xFFFF)) * K(65536.f) + itf(a[i] & KI(0xFFFF)); break; }
        I1(OP_B2F, A & (vi)K(1.f)) I1(OP_B2I, A & KI(1))
        case OP_DFDX: { vf *d = RF(q->d); const vf *a = RF(q->a); for (int i = 0; i < nv; i++) d[i] = BAR1(a[i]) - BAR0(a[i]); break; }
        case OP_DFDY: { vf *d = RF(q->d); const vf *a = RF(q->a); for (int i = 0; i < nv; i++) d[i] = BAA1(a[i]) - BAA0(a[i]); break; }
        case OP_LDU: { uint32_t *d = R + (size_t)q->d * SL_N; const int32_t *a = (int32_t *)R + (size_t)q->a * SL_N; const uint32_t *u = e->uni + q->imm; const int32_t m = q->x - 1; for (int i = 0; i < nv * W; i++) { int32_t k = a[i]; d[i] = u[k < 0 ? 0 : k > m ? m : k]; } break; }
        case OP_LDX: { uint32_t *d = R + (size_t)q->d * SL_N, t[SL_N]; const int32_t *a = (int32_t *)R + (size_t)q->a * SL_N; const uint32_t *x = aux + q->imm; const int32_t m = q->x - 1; for (int i = 0; i < nv * W; i++) { int32_t k = a[i]; t[i] = R[(size_t)x[k < 0 ? 0 : k > m ? m : k] * SL_N + (size_t)i]; } memcpy(d, t, (size_t)nv * W * 4); break; }
        case OP_F2H: { uint32_t *d = R + (size_t)q->d * SL_N; const uint32_t *a = R + (size_t)q->a * SL_N, *b = R + (size_t)q->b * SL_N; for (int i = 0; i < nv * W; i++) d[i] = fh(a[i]) | fh(b[i]) << 16; break; }
        case OP_H2F: { float *d = (float *)R + (size_t)q->d * SL_N; const uint32_t *a = R + (size_t)q->a * SL_N; const int k = q->imm ? 16 : 0; for (int i = 0; i < nv * W; i++) d[i] = hf(a[i] >> k & 0xFFFF); break; }
        case OP_TEX: e->texf(e, aux + q->imm, n); break;
        case OP_TEXTAM: e->tamf(e, aux + q->imm, n); break;
        case OP_SALTA: { const vi *a = RI(q->a); int h = 0; for (int i = 0; i < nv && !h; i++) h = ALGUNO(a[i]); if (!h) pc = q->imm; break; }
        case OP_FINSALTO: pc = q->imm; break;
        case OP_FINBUCLE: { const vi *a = RI(q->a); int h = 0; for (int i = 0; i < nv && !h; i++) h = ALGUNO(a[i]); if (h && ++vueltas < e->cap) pc = q->imm; break; }
        default: break;
        }
    }
}
