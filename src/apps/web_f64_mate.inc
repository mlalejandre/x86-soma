/* SOMA_1006_NATIVOS: exponencial, logaritmo, seno, coseno, arcotangente y potencia con las cuentas de fdlibm, que son las que usan los demas
 * navegadores: las mismas cifras (menos de una unidad de error) y entre 3 y 8 veces mas deprisa que las series de antes. Con las operaciones de
 * web_f64.h: sirve igual por el procesador que por software. Lo incluye web_f64.c.
 * ====================================================
 * Copyright (C) 1993, 2004 by Sun Microsystems, Inc. All rights reserved.
 * Developed at SunSoft, a Sun Microsystems, Inc. business.
 * Permission to use, copy, modify, and distribute this software is freely granted, provided that this notice is preserved.
 * ==================================================== */
#define A_ f64_add
#define S_ f64_sub
#define M_ f64_mul
#define D_ f64_div
#define HI(x) ((int32_t)((x) >> 32))
#define HALF 0x3FE0000000000000ULL
#define TWO 0x4000000000000000ULL
static f64 bajo0(f64 x) { return x & 0xFFFFFFFF00000000ULL; }           /* sin los 32 bits de abajo */
static f64 poli(f64 z, const f64 *c, int n) { f64 r = c[n - 1]; for (int i = n - 2; i >= 0; i--) r = A_(c[i], M_(z, r)); return r; }
static const f64 EP[5] = { 0x3FC555555555553EULL, 0xBF66C16C16BEBD93ULL, 0x3F11566AAF25DE2CULL, 0xBEBBBD41C5D26BF1ULL, 0x3E66376972BEA4D0ULL };
#define LN2H 0x3FE62E42FEE00000ULL
#define LN2L 0x3DEA39EF35793C76ULL
#define IVLN2 0x3FF71547652B82FEULL
f64 f64_exp(f64 x)
{
    if (f64_is_nan(x)) return x;
    if (f64_is_inf(x)) return (x & SIGN) ? 0 : F64_INF;
    if (f64_lt(0x40862E42FEFA39EFULL, x)) return F64_INF;
    if (f64_lt(x, 0xC0874910D52D3051ULL)) return 0;
    if (x == F64_ONE) return 0x4005BF0A8B145769ULL;
    f64 a = f64_abs(x), hi = x, lo = 0; int k = 0;
    if (f64_lt(0x3FD62E42FEFA39EFULL, a)) {
        if (f64_lt(a, 0x3FF0A2B23F3BAB73ULL)) { k = (x & SIGN) ? -1 : 1; hi = S_(x, (x & SIGN) ? LN2H | SIGN : LN2H); lo = (x & SIGN) ? LN2L | SIGN : LN2L; }
        else { k = (int)f64_to_i64(A_(M_(IVLN2, x), (x & SIGN) ? HALF | SIGN : HALF)); hi = S_(x, M_(fi(k), LN2H)); lo = M_(fi(k), LN2L); }
        x = S_(hi, lo);
    } else if (HI(a) < 0x3E300000) return A_(F64_ONE, x);
    f64 t = M_(x, x), c = S_(x, M_(t, poli(t, EP, 5)));
    if (!k) return S_(F64_ONE, S_(D_(M_(x, c), S_(c, TWO)), x));
    return ldexp2(S_(F64_ONE, S_(S_(lo, D_(M_(x, c), S_(TWO, c))), hi)), k);
}
static const f64 LG[7] = { 0x3FE5555555555593ULL, 0x3FD999999997FA04ULL, 0x3FD2492494229359ULL, 0x3FCC71C51D8E78AFULL, 0x3FC7466496CB03DEULL, 0x3FC39A09D078C69FULL, 0x3FC2F112DF3E5244ULL };
static f64 lg_r(f64 s) { f64 z = M_(s, s), w = M_(z, z); return A_(M_(w, A_(LG[1], M_(w, A_(LG[3], M_(w, LG[5]))))), M_(z, A_(LG[0], M_(w, A_(LG[2], M_(w, A_(LG[4], M_(w, LG[6])))))))); }
f64 f64_log(f64 x)
{
    if (f64_is_nan(x) || ((x & SIGN) && !is_zero(x))) return F64_NAN;
    if (is_zero(x)) return F64_NINF;
    if (f64_is_inf(x)) return x;
    int k = 0; if (HI(x) < 0x00100000) { k = -54; x = M_(x, 0x4350000000000000ULL); }
    int hx = HI(x); k += (hx >> 20) - 1023; hx &= 0xFFFFF; int i = (hx + 0x95F64) & 0x100000;
    x = (x & 0xFFFFFFFFULL) | ((uint64_t)(uint32_t)(hx | (i ^ 0x3FF00000)) << 32); k += i >> 20;
    f64 f = S_(x, F64_ONE), dk = fi(k);
    if ((0xFFFFF & (2 + hx)) < 3) {
        if (is_zero(f)) return k ? A_(M_(dk, LN2H), M_(dk, LN2L)) : 0;
        f64 R = M_(M_(f, f), S_(HALF, M_(0x3FD5555555555555ULL, f)));
        return k ? S_(M_(dk, LN2H), S_(S_(R, M_(dk, LN2L)), f)) : S_(f, R);
    }
    f64 s = D_(f, A_(TWO, f)), R = lg_r(s);
    if (((hx - 0x6147A) | (0x6B851 - hx)) > 0) { f64 h = M_(M_(HALF, f), f); return k ? S_(M_(dk, LN2H), S_(S_(h, A_(M_(s, A_(h, R)), M_(dk, LN2L))), f)) : S_(f, S_(h, M_(s, A_(h, R)))); }
    return k ? S_(M_(dk, LN2H), S_(S_(M_(s, S_(f, R)), M_(dk, LN2L)), f)) : S_(f, M_(s, S_(f, R)));
}
f64 f64_log10(f64 x)
{
    if (!f64_is_finite(x) || (x & SIGN) || is_zero(x)) return f64_log(x);
    int k = 0; if (HI(x) < 0x00100000) { k = -54; x = M_(x, 0x4350000000000000ULL); }
    k += (HI(x) >> 20) - 1023; int i = k < 0; f64 y = fi(k + i); x = (x & 0x000FFFFFFFFFFFFFULL) | (uint64_t)(0x3FF - i) << 52;
    return A_(A_(M_(y, 0x3D59FEF311F12B36ULL), M_(0x3FDBCB7B1526E50EULL, f64_log(x))), M_(y, 0x3FD34413509F6000ULL));
}
f64 f64_log1p(f64 x)
{
    if (f64_is_nan(x) || f64_lt(x, F64_ONE | SIGN)) return F64_NAN;
    if (x == (F64_ONE | SIGN)) return F64_NINF;
    if (f64_is_inf(x) || HI(f64_abs(x)) < 0x3C900000) return x;
    if (HI(f64_abs(x)) < 0x3E200000) return S_(x, M_(M_(x, x), HALF));
    f64 f = x, c = 0; int k = 0, hu = 1;
    if (!(HI(x) > 0x3FDA827A || (x & SIGN && HI(f64_abs(x)) >= 0x3FD2BEC4))) goto pol;
    {
        f64 u; if (HI(x) < 0x43400000) { u = A_(F64_ONE, x); k = (HI(u) >> 20) - 1023; c = k > 0 ? S_(F64_ONE, S_(u, x)) : S_(x, S_(u, F64_ONE)); c = D_(c, u); } else { u = x; k = (HI(u) >> 20) - 1023; }
        hu = HI(u) & 0xFFFFF;
        if (hu < 0x6A09E) u = (u & 0xFFFFFFFFULL) | ((uint64_t)(uint32_t)(hu | 0x3FF00000) << 32); else { k++; u = (u & 0xFFFFFFFFULL) | ((uint64_t)(uint32_t)(hu | 0x3FE00000) << 32); hu = (0x100000 - hu) >> 2; }
        f = S_(u, F64_ONE);
    }
pol:; f64 dk = fi(k), h = M_(M_(HALF, f), f);
    if (!hu) {
        if (is_zero(f)) return k ? A_(M_(dk, LN2H), A_(c, M_(dk, LN2L))) : 0;
        f64 R = M_(h, S_(F64_ONE, M_(0x3FE5555555555555ULL, f))); return k ? S_(M_(dk, LN2H), S_(S_(R, A_(M_(dk, LN2L), c)), f)) : S_(f, R);
    }
    f64 s = D_(f, A_(TWO, f)), z = M_(s, s), R = M_(z, poli(z, LG, 7));
    return k ? S_(M_(dk, LN2H), S_(S_(h, A_(M_(s, A_(h, R)), A_(M_(dk, LN2L), c))), f)) : S_(f, S_(h, M_(s, A_(h, R))));
}
static const f64 EQ[6] = { 0x3FF0000000000000ULL, 0xBFA11111111110F4ULL, 0x3F5A01A019FE5585ULL, 0xBF14CE199EAADBB7ULL, 0x3ED0CFCA86E65239ULL, 0xBE8AFDB76E09C32DULL };
f64 f64_expm1(f64 x)
{
    f64 a = f64_abs(x), hi, lo, c = 0; int k = 0;
    if (f64_is_nan(x)) return x;
    if (HI(a) >= 0x4043687A) { if (f64_is_inf(a)) return (x & SIGN) ? F64_ONE | SIGN : x; if (x & SIGN) return F64_ONE | SIGN; if (f64_lt(0x40862E42FEFA39EFULL, x)) return F64_INF; }
    if (HI(a) > 0x3FD62E42) {
        if (HI(a) < 0x3FF0A2B2) { k = (x & SIGN) ? -1 : 1; hi = S_(x, (x & SIGN) ? LN2H | SIGN : LN2H); lo = (x & SIGN) ? LN2L | SIGN : LN2L; }
        else { k = (int)f64_to_i64(A_(M_(IVLN2, x), (x & SIGN) ? HALF | SIGN : HALF)); hi = S_(x, M_(fi(k), LN2H)); lo = M_(fi(k), LN2L); }
        x = S_(hi, lo); c = S_(S_(hi, x), lo);
    } else if (HI(a) < 0x3C900000) return x;
    f64 hf = M_(HALF, x), hx = M_(x, hf), r = poli(hx, EQ, 6), t = S_(0x4008000000000000ULL, M_(r, hf)), e = M_(hx, D_(S_(r, t), S_(0x4018000000000000ULL, M_(x, t))));
    if (!k) return S_(x, S_(M_(x, e), hx));
    e = S_(S_(M_(x, S_(e, c)), c), hx);
    if (k == -1) return S_(M_(HALF, S_(x, e)), HALF);
    if (k == 1) return f64_lt(x, 0xBFD0000000000000ULL) ? M_(TWO | SIGN, S_(e, A_(x, HALF))) : A_(F64_ONE, M_(TWO, S_(x, e)));
    if (k <= -2 || k > 56) return S_(ldexp2(S_(F64_ONE, S_(e, x)), k), F64_ONE);
    if (k < 20) return ldexp2(S_(S_(F64_ONE, ldexp2(F64_ONE, -k)), S_(e, x)), k);
    return ldexp2(A_(S_(x, A_(e, ldexp2(F64_ONE, -k))), F64_ONE), k);
}
static const f64 SN[6] = { 0xBFC5555555555549ULL, 0x3F8111111110F8A6ULL, 0xBF2A01A019C161D5ULL, 0x3EC71DE357B1FE7DULL, 0xBE5AE5E68A2B9CEBULL, 0x3DE5D93A5ACFD57CULL };
static const f64 CN[6] = { 0x3FA555555555554CULL, 0xBF56C16C16C15177ULL, 0x3EFA01A019CB1590ULL, 0xBE927E4F809C52ADULL, 0x3E21EE9EBDB4B1C4ULL, 0xBDA8FAE9BE8838D4ULL };
static f64 k_sin(f64 x, f64 y)
{
    if (HI(f64_abs(x)) < 0x3E400000) return x;
    f64 z = M_(x, x), v = M_(z, x), r = poli(z, SN + 1, 5); return S_(x, S_(S_(M_(z, S_(M_(HALF, y), M_(v, r))), y), M_(v, SN[0])));
}
static f64 k_cos(f64 x, f64 y)
{
    int ix = HI(f64_abs(x)); if (ix < 0x3E400000) return F64_ONE;
    f64 z = M_(x, x), r = M_(z, poli(z, CN, 6)), h = M_(HALF, z), w = S_(F64_ONE, h); return A_(w, A_(S_(S_(F64_ONE, w), h), S_(M_(z, r), M_(x, y))));
}
#define DOS_P(h, l, a, b) do { f64 a_ = (a), b_ = (b), p_ = M_(a_, b_), c_ = M_(0x41A0000002000000ULL, a_), ah = S_(c_, S_(c_, a_)), al = S_(a_, ah), d_ = M_(0x41A0000002000000ULL, b_), bh = S_(d_, S_(d_, b_)), bl = S_(b_, bh); (h) = p_; (l) = A_(A_(A_(S_(M_(ah, bh), p_), M_(ah, bl)), M_(al, bh)), M_(al, bl)); } while (0)
#define PIO2L 0x3C91A62633145C07ULL
/* SOMA_1006: |x| grande: hacen falta mas cifras de 2/pi cuanto mayor es x (Payne y Hanek). 2/pi con 1280 bits; se cogen los 256 que importan */
static int rem_gordo(f64 a, f64 *y0, f64 *y1)
{
    static const uint64_t DP[20] = { 0xA2F9836E4E441529ULL, 0xFC2757D1F534DDC0ULL, 0xDB6295993C439041ULL, 0xFE5163ABDEBBC561ULL, 0xB7246E3A424DD2E0ULL, 0x06492EEA09D1921CULL, 0xFE1DEB1CB129A73EULL, 0xE88235F52EBB4484ULL, 0xE99C7026B45F7E41ULL, 0x3991D639835339F4ULL, 0x9C845F8BBDF9283BULL, 0x1FF897FFDE05980FULL, 0xEF2F118B5A0A6D1FULL, 0x6D367ECF27CB09B7ULL, 0x4F463F669E5FEA2DULL, 0x7527BAC7EBE5F17BULL, 0x3D0739F78A5292EAULL, 0x6BFB5FB11F8D5D08ULL, 0x56033046FC7B6BABULL, 0xF0CFBC209AF4361DULL };
    int e = (int)(a >> 52) - 1075, s = e > 2 ? e - 1 : 1, fp = s + 255 - e; uint64_t m = (a & FRAC) | (1ULL << 52), p[4], r[6] = { 0, 0, 0, 0, 0, 0 };      /* a = m * 2^e; p: 256 bits de 2/pi desde el bit s */
    for (int k = 0; k < 4; k++) { int b = s - 1 + 64 * (3 - k), w = b >> 6, d = b & 63; p[k] = d ? DP[w] << d | DP[w + 1] >> (64 - d) : DP[w]; }
    u128 c = 0; for (int k = 0; k < 4; k++) { c += (u128)p[k] * m; r[k] = (uint64_t)c; c >>= 64; }
    r[4] = (uint64_t)c;                                                 /* r = m * p; el punto, en el bit fp */
    int w = fp >> 6, d = fp & 63, n = (int)((d ? r[w] >> d | r[w + 1] << (64 - d) : r[w]) & 3);
    uint64_t f[3]; for (int k = 0; k < 3; k++) { int b = fp - 64 * (k + 1), q = b >> 6, z = b & 63; f[k] = b < 0 ? 0 : z ? r[q] >> z | r[q + 1] << (64 - z) : r[q]; }      /* la fraccion: 192 bits */
    int neg = f[0] >> 63 != 0; if (neg) { n++; f[2] = ~f[2] + 1; f[1] = ~f[1] + !f[2]; f[0] = ~f[0] + (!f[2] && !f[1]); }
    int k = 0; while (!f[0] && k < 128) { f[0] = f[1]; f[1] = f[2]; f[2] = 0; k += 64; }
    int l = f[0] ? __builtin_clzll(f[0]) : 0; if (l) { f[0] = f[0] << l | f[1] >> (64 - l); f[1] = f[1] << l | f[2] >> (64 - l); } k += l;
    f64 h = ldexp2(f64_from_u64(f[0] >> 11), -53 - k), t = ldexp2(f64_from_u64((f[0] & 0x7FF) << 42 | f[1] >> 22), -106 - k), a0, a1; DOS_P(a0, a1, h, C_PI2);
    a1 = A_(a1, A_(M_(h, PIO2L), M_(t, C_PI2))); *y0 = A_(a0, a1); *y1 = S_(a1, S_(*y0, a0)); if (neg) { *y0 = f64_neg(*y0); *y1 = f64_neg(*y1); }
    return n & 3;
}
static int rem_pio2(f64 x, f64 *y0, f64 *y1)                             /* x = n * pi/2 + y0 + y1 */
{
    f64 a = f64_abs(x); if (f64_le(a, 0x3FE921FB54442D18ULL)) { *y0 = x; *y1 = 0; return 0; }
    if (f64_lt(0x413921FB00000000ULL, a)) { int n = rem_gordo(a, y0, y1); if (x & SIGN) { *y0 = f64_neg(*y0); *y1 = f64_neg(*y1); return -n & 3; } return n; }
    int64_t n = f64_to_i64(A_(M_(a, 0x3FE45F306DC9C883ULL), HALF)); f64 fn = f64_from_i64(n), r = S_(a, M_(fn, 0x3FF921FB54400000ULL)), w = M_(fn, 0x3DD0B4611A626331ULL), y = S_(r, w); int j = HI(a) >> 20;
    if (j - ((HI(y) >> 20) & 0x7FF) > 16) {
        f64 t = r; w = M_(fn, 0x3DD0B4611A600000ULL); r = S_(t, w); w = S_(M_(fn, 0x3BA3198A2E037073ULL), S_(S_(t, r), w)); y = S_(r, w);
        if (j - ((HI(y) >> 20) & 0x7FF) > 49) { t = r; w = M_(fn, 0x3BA3198A2E000000ULL); r = S_(t, w); w = S_(M_(fn, 0x397B839A252049C1ULL), S_(S_(t, r), w)); y = S_(r, w); }
    }
    f64 z = S_(S_(r, y), w); if (x & SIGN) { *y0 = f64_neg(y); *y1 = f64_neg(z); return (int)(-n & 3); }
    *y0 = y; *y1 = z; return (int)(n & 3);
}
f64 f64_sin(f64 x) { if (!f64_is_finite(x)) return F64_NAN; f64 a, b; int n = rem_pio2(x, &a, &b); f64 r = n & 1 ? k_cos(a, b) : k_sin(a, b); return n & 2 ? f64_neg(r) : r; }
f64 f64_cos(f64 x) { if (!f64_is_finite(x)) return F64_NAN; f64 a, b; int n = rem_pio2(x, &a, &b); f64 r = n & 1 ? k_sin(a, b) : k_cos(a, b); return n == 1 || n == 2 ? f64_neg(r) : r; }
f64 f64_tan(f64 x) { if (!f64_is_finite(x)) return F64_NAN; if (is_zero(x)) return x; f64 a, b; int n = rem_pio2(x, &a, &b); f64 s = k_sin(a, b), c = k_cos(a, b); return n & 1 ? f64_neg(D_(c, s)) : D_(s, c); }
f64 f64_atan(f64 x)
{
    static const f64 H[4] = { 0x3FDDAC670561BB4FULL, 0x3FE921FB54442D18ULL, 0x3FEF730BD281F69BULL, 0x3FF921FB54442D18ULL }, L[4] = { 0x3C7A2B7F222F65E2ULL, 0x3C81A62633145C07ULL, 0x3C7007887AF0CBBDULL, 0x3C91A62633145C07ULL };
    static const f64 T[11] = { 0x3FD555555555550DULL, 0xBFC999999998EBC4ULL, 0x3FC24924920083FFULL, 0xBFBC71C6FE231671ULL, 0x3FB745CDC54C206EULL, 0xBFB3B0F2AF749A6DULL, 0x3FB10D66A0D03D51ULL, 0xBFADDE2D52DEFD9AULL, 0x3FA97B4B24760DEBULL, 0xBFA2B4442C6A6C2FULL, 0x3F90AD3AE322DA11ULL };
    if (f64_is_nan(x)) return x;
    f64 a = f64_abs(x), sg = x & SIGN; int ix = HI(a), id = -1;
    if (ix >= 0x44100000) return A_(H[3], L[3]) | sg;
    if (ix < 0x3FDC0000) { if (ix < 0x3E200000) return x; }
    else if (ix < 0x3FE60000) { id = 0; a = D_(S_(M_(TWO, a), F64_ONE), A_(TWO, a)); }
    else if (ix < 0x3FF30000) { id = 1; a = D_(S_(a, F64_ONE), A_(a, F64_ONE)); }
    else if (ix < 0x40038000) { id = 2; a = D_(S_(a, 0x3FF8000000000000ULL), A_(F64_ONE, M_(0x3FF8000000000000ULL, a))); }
    else { id = 3; a = D_(F64_ONE | SIGN, a); }
    f64 z = M_(a, a), w = M_(z, z), s1 = M_(z, A_(T[0], M_(w, A_(T[2], M_(w, A_(T[4], M_(w, A_(T[6], M_(w, A_(T[8], M_(w, T[10]))))))))))), s2 = M_(w, A_(T[1], M_(w, A_(T[3], M_(w, A_(T[5], M_(w, A_(T[7], M_(w, T[9])))))))));
    if (id < 0) return S_(x, M_(x, A_(s1, s2)));
    return S_(H[id], S_(S_(M_(a, A_(s1, s2)), L[id]), a)) ^ sg;
}
/* a^b con a > 0 finito y b finito, sin los casos especiales (los mira f64_pow) */
static f64 pow_pos(f64 x, f64 y)
{
    static const f64 L[6] = { 0x3FE3333333333303ULL, 0x3FDB6DB6DB6FABFFULL, 0x3FD55555518F264DULL, 0x3FD17460A91D4101ULL, 0x3FCD864A93C9DB65ULL, 0x3FCA7E284A454EEFULL };
    if (HI(f64_abs(y)) > 0x43F00000) { int gt = f64_lt(F64_ONE, x); return x == F64_ONE ? x : ((y & SIGN) ? !gt : gt) ? F64_INF : 0; }
    int n = 0, k, ix = HI(x); if (ix < 0x00100000) { x = M_(x, 0x4340000000000000ULL); n = -53; ix = HI(x); }
    n += (ix >> 20) - 1023; int j = ix & 0xFFFFF; ix = j | 0x3FF00000;
    if (j <= 0x3988E) k = 0; else if (j < 0xBB67A) k = 1; else { k = 0; n++; ix -= 0x00100000; }
    f64 ax = (x & 0xFFFFFFFFULL) | ((uint64_t)(uint32_t)ix << 32), bp = k ? 0x3FF8000000000000ULL : F64_ONE, u = S_(ax, bp), v = D_(F64_ONE, A_(ax, bp)), s = M_(u, v), sh = bajo0(s);
    f64 th = (uint64_t)(uint32_t)(((ix >> 1) | 0x20000000) + 0x00080000 + (k << 18)) << 32, tl = S_(ax, S_(th, bp)), sl = M_(v, S_(S_(u, M_(sh, th)), M_(sh, tl))), s2 = M_(s, s), r = M_(M_(s2, s2), poli(s2, L, 6));
    r = A_(r, M_(sl, A_(sh, s))); s2 = M_(sh, sh); th = bajo0(A_(A_(0x4008000000000000ULL, s2), r)); tl = S_(r, S_(S_(th, 0x4008000000000000ULL), s2));
    u = M_(sh, th); v = A_(M_(sl, th), M_(tl, s)); f64 ph = bajo0(A_(u, v)), pl = S_(v, S_(ph, u)), zh = M_(0x3FEEC709E0000000ULL, ph), zl = A_(A_(M_(0xBE3E2FE0145B01F5ULL, ph), M_(pl, 0x3FEEC709DC3A03FDULL)), k ? 0x3E4CFDEB43CFD006ULL : 0);
    f64 t = fi(n), dh = k ? 0x3FE2B80340000000ULL : 0, t1 = bajo0(A_(A_(A_(zh, zl), dh), t)), t2 = S_(zl, S_(S_(S_(t1, t), dh), zh));
    f64 y1 = bajo0(y); pl = A_(M_(S_(y, y1), t1), M_(y, t2)); ph = M_(y1, t1); f64 z = A_(pl, ph); int i;
    if (f64_le(0x4090000000000000ULL, z) && (z != 0x4090000000000000ULL || f64_lt(S_(z, ph), A_(pl, 0x3C971547652B82FEULL)))) return F64_INF;
    if (f64_le(z, 0xC090CC0000000000ULL)) return 0;
    n = 0; i = HI(z) & 0x7FFFFFFF; if (i > 0x3FE00000) { n = (int)f64_to_i64(A_(z, (z & SIGN) ? HALF | SIGN : HALF)); ph = S_(ph, fi(n)); }
    t = bajo0(A_(pl, ph)); u = M_(t, 0x3FE62E4300000000ULL); v = A_(M_(S_(pl, S_(t, ph)), 0x3FE62E42FEFA39EFULL), M_(t, 0xBE205C610CA86C39ULL)); z = A_(u, v); f64 w = S_(v, S_(z, u));
    t = M_(z, z); t1 = S_(z, M_(t, poli(t, EP, 5))); r = S_(D_(M_(z, t1), S_(t1, TWO)), A_(w, M_(z, w))); return ldexp2(S_(F64_ONE, S_(r, z)), n);
}
/* cociente que usan arcoseno y arcocoseno */
static f64 as_r(f64 t)
{
    static const f64 P[6] = { 0x3FC5555555555555ULL, 0xBFD4D61203EB6F7DULL, 0x3FC9C1550E884455ULL, 0xBFA48228B5688F3BULL, 0x3F49EFE07501B288ULL, 0x3F023DE10DFDF709ULL }, Q[5] = { 0x3FF0000000000000ULL, 0xC0033A271C8A2D4BULL, 0x40002AE59C598AC8ULL, 0xBFE6066C1B8D0159ULL, 0x3FB3B8C5B12E9282ULL };
    return D_(M_(t, poli(t, P, 6)), poli(t, Q, 5));
}
f64 f64_asin(f64 x)
{
    f64 a = f64_abs(x), sg = x & SIGN; if (f64_is_nan(x) || f64_lt(F64_ONE, a)) return F64_NAN;
    if (a == F64_ONE) return C_PI2 | sg;
    if (HI(a) < 0x3FE00000) return HI(a) < 0x3E400000 ? x : A_(x, M_(x, as_r(M_(x, x))));
    f64 t = M_(S_(F64_ONE, a), HALF), r = as_r(t), s = f64_sqrt(t);
    if (HI(a) >= 0x3FEF3333) return S_(C_PI2, S_(M_(TWO, A_(s, M_(s, r))), PIO2L)) ^ sg;
    f64 w = bajo0(s), c = D_(S_(t, M_(w, w)), A_(s, w)), p = S_(M_(M_(TWO, s), r), S_(PIO2L, M_(TWO, c))), q = S_(0x3FE921FB54442D18ULL, M_(TWO, w)); return S_(0x3FE921FB54442D18ULL, S_(p, q)) ^ sg;
}
f64 f64_acos(f64 x)
{
    f64 a = f64_abs(x); if (f64_is_nan(x) || f64_lt(F64_ONE, a)) return F64_NAN;
    if (a == F64_ONE) return x & SIGN ? F64_PI : 0;
    if (HI(a) < 0x3FE00000) return HI(a) <= 0x3C600000 ? C_PI2 : S_(C_PI2, S_(x, S_(PIO2L, M_(x, as_r(M_(x, x))))));
    f64 z = M_(S_(F64_ONE, a), HALF), r = as_r(z), s = f64_sqrt(z);
    if (x & SIGN) return S_(F64_PI, M_(TWO, A_(s, S_(M_(r, s), PIO2L))));
    f64 df = bajo0(s), c = D_(S_(z, M_(df, df)), A_(s, df)); return M_(TWO, A_(df, A_(M_(r, s), c)));
}
/* a^n con n entero, llevando el resto de cada producto: bien redondeado (10^-5 es 0.00001 y no 0.000009999999999999999). 0: no se puede asi */
static f64 pow_n(f64 a, int n)
{
    int neg = n < 0, e; if (neg) n = -n;
    e = HI(a) >> 20 & 0x7FF; if (!e || (e - 1023 < 0 ? 1024 - e : e - 1022) * n > 900) return 0;
    f64 rh = F64_ONE, rl = 0, bh_ = a, bl_ = 0, h, l;
    for (;;) {
        if (n & 1) { DOS_P(h, l, rh, bh_); l = A_(l, A_(M_(rh, bl_), M_(rl, bh_))); rh = A_(h, l); rl = S_(l, S_(rh, h)); }
        if (!(n >>= 1)) break;
        DOS_P(h, l, bh_, bh_); l = A_(l, M_(TWO, M_(bh_, bl_))); bh_ = A_(h, l); bl_ = S_(l, S_(bh_, h));
    }
    if (!neg) return rh;
    f64 q = D_(F64_ONE, rh); DOS_P(h, l, q, rh); return A_(q, M_(q, S_(S_(S_(F64_ONE, h), l), M_(q, rl))));
}
#undef A_
#undef S_
#undef M_
#undef D_
#undef HI
#undef HALF
#undef TWO
