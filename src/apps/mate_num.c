/* SOMA_373_MATEMATICO: enteros de cualquier tamano y fracciones exactas. Sin coma flotante salvo las conversiones (web_f64). */
#include "mate_int.h"

f64 F(int64_t v) { return f64_from_i64(v); }
uint32_t mt_slen(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
void mt_cpy(char *d, const char *s, uint32_t cap) { uint32_t k = 0; if (!cap) return; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } d[k] = 0; }
void mt_cat(char *d, const char *s, uint32_t cap) { uint32_t k = mt_slen(d); while (s && *s && k + 1 < cap) d[k++] = *s++; if (cap) d[k < cap ? k : cap - 1] = 0; }

/* ---------------------------------------------------------------- enteros */
static mt_ent nuevo(int n) { mt_ent r; r.n = 0; r.neg = 0; r.d = n > 0 ? (uint32_t *)mt_mem((uint32_t)n * 4u) : 0; if (n > 0 && !r.d) mt_sin_memoria = 1; return r; }
static void norm(mt_ent *a) { while (a->n > 0 && !a->d[a->n - 1]) a->n--; if (!a->n) a->neg = 0; }
mt_ent ent_de(int64_t v)
{
    mt_ent r = nuevo(2);
    if (!r.d) return r;
    uint64_t u = v < 0 ? (uint64_t)0 - (uint64_t)v : (uint64_t)v;
    r.d[0] = (uint32_t)u; r.d[1] = (uint32_t)(u >> 32); r.n = 2; r.neg = v < 0;
    norm(&r);
    return r;
}
int ent_es_cero(mt_ent a) { return a.n == 0; }
int ent_par(mt_ent a) { return a.n == 0 || !(a.d[0] & 1); }
uint32_t ent_mod_u32(mt_ent a, uint32_t m) { uint64_t r = 0; for (int i = a.n - 1; i >= 0; i--) r = ((r << 32) | a.d[i]) % m; return (uint32_t)r; }
mt_ent ent_shl(mt_ent a, int k)
{
    if (!a.n || k <= 0) return a;
    int w = k / 32, b = k % 32;
    mt_ent r = nuevo(a.n + w + 1); if (!r.d) return r;
    for (int i = 0; i < a.n + w + 1; i++) r.d[i] = 0;
    for (int i = 0; i < a.n; i++) { uint64_t v = (uint64_t)a.d[i] << b; r.d[i + w] |= (uint32_t)v; r.d[i + w + 1] |= (uint32_t)(v >> 32); }
    r.n = a.n + w + 1; r.neg = a.neg; norm(&r);
    return r;
}
mt_ent ent_shr(mt_ent a, int k)
{
    if (!a.n || k <= 0) return a;
    int w = k / 32, b = k % 32;
    if (w >= a.n) return ent_de(0);
    mt_ent r = nuevo(a.n - w); if (!r.d) return r;
    for (int i = 0; i < a.n - w; i++) { uint64_t v = a.d[i + w] | (i + w + 1 < a.n ? (uint64_t)a.d[i + w + 1] << 32 : 0); r.d[i] = (uint32_t)(v >> b); }
    r.n = a.n - w; r.neg = a.neg; norm(&r);
    return r;
}
int ent_cmp_abs(mt_ent a, mt_ent b)
{
    if (a.n != b.n) return a.n < b.n ? -1 : 1;
    for (int i = a.n - 1; i >= 0; i--) if (a.d[i] != b.d[i]) return a.d[i] < b.d[i] ? -1 : 1;
    return 0;
}
int ent_cmp(mt_ent a, mt_ent b)
{
    if (a.neg != b.neg) return a.neg ? -1 : 1;
    int c = ent_cmp_abs(a, b);
    return a.neg ? -c : c;
}
static mt_ent suma_abs(mt_ent a, mt_ent b)
{
    if (a.n < b.n) { mt_ent t = a; a = b; b = t; }
    mt_ent r = nuevo(a.n + 1); if (!r.d) return r;
    uint64_t c = 0;
    for (int i = 0; i < a.n; i++) { c += (uint64_t)a.d[i] + (i < b.n ? b.d[i] : 0); r.d[i] = (uint32_t)c; c >>= 32; }
    r.d[a.n] = (uint32_t)c; r.n = a.n + 1; norm(&r);
    return r;
}
static mt_ent resta_abs(mt_ent a, mt_ent b)          /* |a| >= |b| */
{
    mt_ent r = nuevo(a.n); if (!r.d) return r;
    int64_t br = 0;
    for (int i = 0; i < a.n; i++) { int64_t v = (int64_t)a.d[i] - (i < b.n ? b.d[i] : 0) - br; br = v < 0; if (v < 0) v += (int64_t)1 << 32; r.d[i] = (uint32_t)v; }
    r.n = a.n; norm(&r);
    return r;
}
mt_ent ent_neg(mt_ent a) { a.neg = a.n ? !a.neg : 0; return a; }
mt_ent ent_abs(mt_ent a) { a.neg = 0; return a; }
mt_ent ent_suma(mt_ent a, mt_ent b)
{
    if (a.neg == b.neg) { mt_ent r = suma_abs(a, b); r.neg = r.n ? a.neg : 0; return r; }
    int c = ent_cmp_abs(a, b);
    if (!c) return ent_de(0);
    if (c > 0) { mt_ent r = resta_abs(a, b); r.neg = a.neg; return r; }
    mt_ent r = resta_abs(b, a); r.neg = b.neg; return r;
}
mt_ent ent_resta(mt_ent a, mt_ent b) { return ent_suma(a, ent_neg(b)); }
mt_ent ent_mul(mt_ent a, mt_ent b)
{
    if (!a.n || !b.n) return ent_de(0);
    mt_ent r = nuevo(a.n + b.n); if (!r.d) return r;
    for (int i = 0; i < a.n + b.n; i++) r.d[i] = 0;
    for (int i = 0; i < a.n; i++) {
        uint64_t c = 0;
        for (int j = 0; j < b.n; j++) { c += (uint64_t)a.d[i] * b.d[j] + r.d[i + j]; r.d[i + j] = (uint32_t)c; c >>= 32; }
        r.d[i + b.n] = (uint32_t)c;
    }
    r.n = a.n + b.n; r.neg = a.neg != b.neg; norm(&r);
    return r;
}
/* division por una cifra */
static mt_ent div1(mt_ent a, uint32_t b, uint32_t *resto)
{
    mt_ent q = nuevo(a.n); uint64_t r = 0;
    if (!q.d || !b) { *resto = 0; q.n = 0; q.neg = 0; return q; }
    for (int i = a.n - 1; i >= 0; i--) { r = r << 32 | a.d[i]; q.d[i] = (uint32_t)(r / b); r %= b; }
    q.n = a.n; norm(&q); *resto = (uint32_t)r;
    return q;
}
mt_ent ent_div_u32(mt_ent a, uint32_t m) { uint32_t r; mt_ent q = div1(a, m, &r); q.neg = q.n ? a.neg : 0; return q; }
mt_ent ent_prod_rango(int64_t a, int64_t b)
{
    if (a > b) return ent_de(1);
    if (b - a < 16) { mt_ent r = ent_de(a); for (int64_t k = a + 1; k <= b; k++) r = ent_mul(r, ent_de(k)); return r; }
    mt_tic();
    int64_t m = a + (b - a) / 2;
    return ent_mul(ent_prod_rango(a, m), ent_prod_rango(m + 1, b));
}
void ent_fib(int64_t n, mt_ent *f, mt_ent *f1)
{
    /* F(2k) = F(k) (2 F(k+1) - F(k)),  F(2k+1) = F(k)^2 + F(k+1)^2 */
    if (n == 0) { *f = ent_de(0); *f1 = ent_de(1); return; }
    mt_ent a, b; ent_fib(n / 2, &a, &b);
    mt_tic();
    mt_ent c = ent_mul(a, ent_resta(ent_mul(ent_de(2), b), a));
    mt_ent d = ent_suma(ent_mul(a, a), ent_mul(b, b));
    if (n & 1) { *f = d; *f1 = ent_suma(c, d); } else { *f = c; *f1 = d; }
}
/* Knuth D sobre magnitudes */
static int divmod_abs(mt_ent a, mt_ent b, mt_ent *q, mt_ent *r)
{
    if (ent_cmp_abs(a, b) < 0) { *q = ent_de(0); *r = a; r->neg = 0; return 0; }
    if (b.n == 1) { uint32_t rr; *q = div1(a, b.d[0], &rr); *r = ent_de(rr); return 0; }
    int s = 0; uint32_t top = b.d[b.n - 1]; while (!(top & 0x80000000u)) { top <<= 1; s++; }
    mt_ent u = nuevo(a.n + 1), v = nuevo(b.n); mt_ent qq = nuevo(a.n - b.n + 1);
    if (!u.d || !v.d || !qq.d) return -1;
    for (int i = 0; i < b.n; i++) v.d[i] = (b.d[i] << s) | (s && i ? b.d[i - 1] >> (32 - s) : 0);
    u.d[a.n] = s ? a.d[a.n - 1] >> (32 - s) : 0;
    for (int i = 0; i < a.n; i++) u.d[i] = (a.d[i] << s) | (s && i ? a.d[i - 1] >> (32 - s) : 0);
    int n = b.n, m = a.n - b.n;
    for (int j = m; j >= 0; j--) {
        uint64_t num = (uint64_t)u.d[j + n] << 32 | u.d[j + n - 1];
        uint64_t qh = num / v.d[n - 1], rh = num % v.d[n - 1];
        while (qh >= ((uint64_t)1 << 32) || qh * v.d[n - 2] > ((rh << 32) | u.d[j + n - 2])) { qh--; rh += v.d[n - 1]; if (rh >= ((uint64_t)1 << 32)) break; }
        int64_t br = 0; uint64_t c = 0;
        for (int i = 0; i < n; i++) {
            c += qh * v.d[i];
            int64_t t = (int64_t)u.d[i + j] - (int64_t)(uint32_t)c - br;
            c >>= 32; br = t < 0; if (t < 0) t += (int64_t)1 << 32; u.d[i + j] = (uint32_t)t;
        }
        int64_t t = (int64_t)u.d[j + n] - (int64_t)c - br; br = t < 0; if (t < 0) t += (int64_t)1 << 32; u.d[j + n] = (uint32_t)t;
        if (br) {
            qh--; uint64_t cc = 0;
            for (int i = 0; i < n; i++) { cc += (uint64_t)u.d[i + j] + v.d[i]; u.d[i + j] = (uint32_t)cc; cc >>= 32; }
            u.d[j + n] += (uint32_t)cc;
        }
        qq.d[j] = (uint32_t)qh;
    }
    qq.n = m + 1; norm(&qq);
    mt_ent rr = nuevo(n); if (!rr.d) return -1;
    for (int i = 0; i < n; i++) rr.d[i] = (u.d[i] >> s) | (s && i + 1 < n + 1 ? (uint32_t)((uint64_t)u.d[i + 1] << (32 - s)) : 0);
    rr.n = n; norm(&rr);
    *q = qq; *r = rr;
    return 0;
}
int ent_divmod(mt_ent a, mt_ent b, mt_ent *q, mt_ent *r)
{
    if (!b.n || !b.d[b.n - 1]) { if (q) *q = ent_de(0); if (r) *r = ent_de(0); return -1; }
    mt_ent qq, rr;
    if (divmod_abs(ent_abs(a), ent_abs(b), &qq, &rr)) { mt_sin_memoria = 1; *q = ent_de(0); *r = ent_de(0); return -1; }
    qq.neg = qq.n ? a.neg != b.neg : 0; rr.neg = rr.n ? a.neg : 0;
    if (q) *q = qq;
    if (r) *r = rr;
    return 0;
}
mt_ent ent_mcd(mt_ent a, mt_ent b)
{
    a = ent_abs(a); b = ent_abs(b);
    int guarda = 0;
    while (b.n && guarda++ < 100000) { mt_tic(); mt_ent q, r; if (ent_divmod(a, b, &q, &r)) break; a = b; b = r; }
    return a;
}
mt_ent ent_pot(mt_ent a, uint32_t e)
{
    mt_ent r = ent_de(1);
    while (e && !mt_sin_memoria) { mt_tic(); if (e & 1) r = ent_mul(r, a); e >>= 1; if (e) a = ent_mul(a, a); }
    return r;
}
int ent_a_i64(mt_ent a, int64_t *v)
{
    if (a.n > 2) return 0;
    uint64_t u = (a.n > 0 ? a.d[0] : 0) | (uint64_t)(a.n > 1 ? a.d[1] : 0) << 32;
    if (u > (uint64_t)INT64_MAX) return 0;
    *v = a.neg ? -(int64_t)u : (int64_t)u;
    return 1;
}
int ent_bits(mt_ent a) { if (!a.n) return 0; int b = (a.n - 1) * 32; uint32_t t = a.d[a.n - 1]; while (t) { b++; t >>= 1; } return b; }
f64 ent_a_f64(mt_ent a)
{
    if (!a.n) return 0;
    /* las 3 cifras de arriba bastan para 53 bits (redondeo por truncado: error < 1 ulp) */
    f64 r = 0; f64 base = F(4294967296LL);
    int i0 = a.n - 3 < 0 ? 0 : a.n - 3;
    for (int i = a.n - 1; i >= i0; i--) r = f64_add(f64_mul(r, base), f64_from_u64(a.d[i]));
    for (int i = 0; i < i0; i++) r = f64_mul(r, base);
    return a.neg ? f64_sub(0, r) : r;
}
int ent_lee(const char *s, int n, mt_ent *out)
{
    mt_ent r = ent_de(0), diez9 = ent_de(1000000000);
    int i = 0;
    while (i < n) {
        uint32_t v = 0, k = 0, m = 1;
        while (i < n && k < 9) { if (s[i] < '0' || s[i] > '9') return -1; v = v * 10 + (uint32_t)(s[i] - '0'); m *= 10; i++; k++; }
        r = ent_suma(ent_mul(r, k == 9 ? diez9 : ent_de(m)), ent_de(v));
        if (mt_sin_memoria) return -1;
    }
    *out = r;
    return 0;
}
uint32_t ent_txt(mt_ent a, char *o, uint32_t cap)
{
    if (!cap) return 0;
    if (!a.n) { mt_cpy(o, "0", cap); return mt_slen(o); }
    /* no cabe: no se calcula (las cifras serian como poco bits*0.301) */
    if ((uint64_t)ent_bits(a) * 30103u / 100000u > (uint64_t)cap) {
        if (cap > 4) { mt_cpy(o, "...", cap); }
        return cap - 1;
    }
    /* trozos de 9 cifras, de abajo arriba */
    int maxt = a.n * 10 / 9 + 2;
    uint32_t *t = (uint32_t *)mt_mem((uint32_t)maxt * 4u);
    if (!t) { mt_cpy(o, "(demasiado grande)", cap); return mt_slen(o); }
    int nt = 0;
    /* division por 10^9 sobre una sola copia (sin pedir memoria en cada vuelta) */
    uint32_t *w = (uint32_t *)mt_mem((uint32_t)a.n * 4u);
    if (!w) { mt_cpy(o, "(demasiado grande)", cap); return mt_slen(o); }
    int wn = a.n; for (int i = 0; i < wn; i++) w[i] = a.d[i];
    while (wn && nt < maxt) {
        uint64_t r = 0;
        for (int i = wn - 1; i >= 0; i--) { r = r << 32 | w[i]; w[i] = (uint32_t)(r / 1000000000u); r %= 1000000000u; }
        while (wn && !w[wn - 1]) wn--;
        t[nt++] = (uint32_t)r;
        if ((nt & 255) == 0) mt_tic();
    }
    uint32_t k = 0;
    if (a.neg && k + 1 < cap) o[k++] = '-';
    for (int i = nt - 1; i >= 0; i--) {
        char b[10]; int nb = 0; uint32_t v = t[i];
        for (int j = 0; j < 9; j++) { b[nb++] = (char)('0' + v % 10); v /= 10; if (i == nt - 1 && !v) break; }
        while (nb) { if (k + 4 >= cap) { o[k] = 0; if (cap > 4) { o[cap - 4] = '.'; o[cap - 3] = '.'; o[cap - 2] = '.'; o[cap - 1] = 0; } return cap - 1; } o[k++] = b[--nb]; }
    }
    o[k] = 0;
    return k;
}
uint32_t ent_cabeza(mt_ent a, char *cab, uint32_t ncab)
{
    /* cuantas cifras tiene |a| y las primeras ncab (ncab <= 18) */
    a = ent_abs(a);
    if (!a.n) { mt_cpy(cab, "0", ncab + 1); return 1; }
    int64_t est = (int64_t)ent_bits(a) * 30103 / 100000;            /* cifras - 1, por lo bajo */
    int64_t d0 = est - (int64_t)ncab - 2; if (d0 < 0) d0 = 0;
    mt_ent q, r;
    ent_divmod(a, ent_pot(ent_de(10), (uint32_t)d0), &q, &r);
    char t[64]; uint32_t nt = ent_txt(q, t, sizeof t);
    for (uint32_t i = 0; i < ncab && i < nt; i++) cab[i] = t[i];
    cab[nt < ncab ? nt : ncab] = 0;
    return (uint32_t)d0 + nt;
}
mt_ent ent_raiz_ent(mt_ent a, uint32_t k, int *exacta)
{
    a = ent_abs(a);
    if (a.n == 0 || k <= 1) { if (exacta) *exacta = 1; return a; }
    /* Newton: x = ((k-1) x + a / x^(k-1)) / k, partiendo de arriba */
    int b = ent_bits(a);
    mt_ent x = ent_pot(ent_de(2), (uint32_t)(b / (int)k + 1));
    mt_ent kk = ent_de(k), km1 = ent_de(k - 1);
    for (int it = 0; it < 4000 && !mt_sin_memoria; it++) {
        mt_tic();
        mt_ent q, r, y;
        if (ent_divmod(a, ent_pot(x, k - 1), &q, &r)) break;
        if (ent_divmod(ent_suma(ent_mul(km1, x), q), kk, &y, &r)) break;
        if (ent_cmp(y, x) >= 0) break;
        x = y;
    }
    if (exacta) *exacta = !ent_cmp(ent_pot(x, k), a);
    return x;
}

/* ---------------------------------------------------------------- fracciones */
mt_rac rac_red(mt_ent n, mt_ent d)
{
    mt_rac r;
    if (d.neg) { n = ent_neg(n); d = ent_neg(d); }
    if (!n.n) { r.n = ent_de(0); r.d = ent_de(1); return r; }
    mt_ent g = ent_mcd(n, d);
    if (g.n && !(g.n == 1 && g.d[0] == 1)) { mt_ent q, rr; ent_divmod(n, g, &q, &rr); n = q; ent_divmod(d, g, &q, &rr); d = q; }
    r.n = n; r.d = d;
    return r;
}
mt_rac rac_ent(mt_ent n) { mt_rac r; r.n = n; r.d = ent_de(1); return r; }
mt_rac rac_de(int64_t n, int64_t d) { return rac_red(ent_de(n), ent_de(d)); }
int rac_es_cero(mt_rac a) { return !a.n.n; }
int rac_es_ent(mt_rac a) { return a.d.n == 1 && a.d.d[0] == 1; }
int rac_signo(mt_rac a) { return !a.n.n ? 0 : a.n.neg ? -1 : 1; }
int rac_cmp(mt_rac a, mt_rac b) { return ent_cmp(ent_mul(a.n, b.d), ent_mul(b.n, a.d)); }
int rac_eq_i(mt_rac a, int64_t v) { int64_t x; return rac_es_ent(a) && ent_a_i64(a.n, &x) && x == v; }
mt_rac rac_suma(mt_rac a, mt_rac b) { if (rac_es_ent(a) && rac_es_ent(b)) return rac_ent(ent_suma(a.n, b.n)); return rac_red(ent_suma(ent_mul(a.n, b.d), ent_mul(b.n, a.d)), ent_mul(a.d, b.d)); }
mt_rac rac_resta(mt_rac a, mt_rac b) { return rac_suma(a, rac_neg(b)); }
mt_rac rac_mul(mt_rac a, mt_rac b) { if (rac_es_ent(a) && rac_es_ent(b)) return rac_ent(ent_mul(a.n, b.n)); return rac_red(ent_mul(a.n, b.n), ent_mul(a.d, b.d)); }
int rac_div(mt_rac a, mt_rac b, mt_rac *r) { if (!b.n.n) return -1; *r = rac_red(ent_mul(a.n, b.d), ent_mul(a.d, b.n)); return 0; }
mt_rac rac_neg(mt_rac a) { a.n = ent_neg(a.n); return a; }
int rac_pot(mt_rac a, int64_t e, mt_rac *r)
{
    if (!a.n.n) { if (e < 0) return -1; *r = e == 0 ? rac_de(1, 1) : a; return 0; }
    uint64_t ue = e < 0 ? (uint64_t)0 - (uint64_t)e : (uint64_t)e;
    /* acota el tamano: bits del resultado */
    int bits = ent_bits(a.n) > ent_bits(a.d) ? ent_bits(a.n) : ent_bits(a.d);
    if (bits > 1 && ue > 0 && (uint64_t)bits * ue > 400000) return -1;
    if (bits <= 1 && ue > 100000000ULL && !(a.n.n == 1 && a.n.d[0] == 1 && rac_es_ent(a))) return -1;
    mt_rac x; x.n = ent_pot(a.n, (uint32_t)ue); x.d = ent_pot(a.d, (uint32_t)ue);
    if (mt_sin_memoria) return -1;
    if (e < 0) { mt_ent t = x.n; x.n = x.d; x.d = t; if (x.d.neg) { x.d.neg = 0; x.n = ent_neg(x.n); } }
    *r = x;
    return 0;
}
f64 rac_a_f64(mt_rac a)
{
    if (rac_es_ent(a)) return ent_a_f64(a.n);
    /* con numeros enormes se escala para no dar inf/inf */
    int bn = ent_bits(a.n), bd = ent_bits(a.d);
    if (bn < 1000 && bd < 1000) return f64_div(ent_a_f64(a.n), ent_a_f64(a.d));
    /* (n * 2^k) / d con k para dejar ~64 bits de cociente */
    int k = 64 - (bn - bd);
    mt_ent n = a.n, d = a.d;
    if (k > 0) n = ent_mul(n, ent_pot(ent_de(2), (uint32_t)k)); else if (k < 0) d = ent_mul(d, ent_pot(ent_de(2), (uint32_t)-k));
    mt_ent q, r; ent_divmod(n, d, &q, &r);
    f64 v = ent_a_f64(q);
    if (k > 0) v = f64_div(v, f64_pow(F(2), F(k))); else if (k < 0) v = f64_mul(v, f64_pow(F(2), F(-k)));
    return v;
}
int rac_de_f64(f64 x, mt_rac *r)
{
    if (!f64_is_finite(x)) return -1;
    int neg = (x >> 63) & 1; int ex = (int)((x >> 52) & 0x7FF); uint64_t m = x & 0xFFFFFFFFFFFFFULL;
    if (!ex && !m) { *r = rac_de(0, 1); return 0; }
    if (ex) m |= 1ULL << 52; else ex = 1;
    int e = ex - 1075;
    mt_ent n = ent_de((int64_t)m);
    if (neg) n = ent_neg(n);
    if (e >= 0) *r = rac_ent(ent_mul(n, ent_pot(ent_de(2), (uint32_t)e)));
    else *r = rac_red(n, ent_pot(ent_de(2), (uint32_t)-e));
    return 0;
}
int rac_lee_dec(const char *s, int n, mt_rac *r)
{
    char dig[400]; int nd = 0, dec = 0, punto = 0, i = 0;
    while (i < n && ((s[i] >= '0' && s[i] <= '9') || s[i] == '.')) {
        if (s[i] == '.') { if (punto) return -1; punto = 1; }
        else { if (nd >= (int)sizeof dig - 1) return -1; dig[nd++] = s[i]; if (punto) dec++; }
        i++;
    }
    if (!nd) return -1;
    int ex = 0;
    if (i < n && (s[i] == 'e' || s[i] == 'E')) {
        int j = i + 1, sg = 1; if (j < n && (s[j] == '+' || s[j] == '-')) { if (s[j] == '-') sg = -1; j++; }
        int v = 0, k = 0; while (j < n && s[j] >= '0' && s[j] <= '9' && v < 100000) { v = v * 10 + (s[j] - '0'); j++; k++; }
        if (!k) return -1;
        ex = sg * v; i = j;
    }
    if (i != n) return -1;
    mt_ent num; if (ent_lee(dig, nd, &num)) return -1;
    int p = ex - dec;
    if (p > 20000 || p < -20000) return -1;
    if (p >= 0) *r = rac_ent(ent_mul(num, ent_pot(ent_de(10), (uint32_t)p)));
    else *r = rac_red(num, ent_pot(ent_de(10), (uint32_t)-p));
    return mt_sin_memoria ? -1 : 0;
}
uint32_t rac_txt(mt_rac a, char *o, uint32_t cap)
{
    uint32_t k = ent_txt(a.n, o, cap);
    if (!rac_es_ent(a) && k + 2 < cap) { o[k++] = '/'; k += ent_txt(a.d, o + k, cap - k); }
    return k;
}
mt_rac rac_suelo(mt_rac a)
{
    mt_ent q, r; ent_divmod(a.n, a.d, &q, &r);
    if (r.n && a.n.neg) q = ent_resta(q, ent_de(1));
    return rac_ent(q);
}
uint32_t rac_dec(mt_rac a, int cifras, char *o, uint32_t cap, int *exacto)
{
    /* parte entera y decimales por division larga; redondeo al ultimo */
    if (cifras > 2000) cifras = 2000;
    mt_ent p10 = ent_pot(ent_de(10), (uint32_t)cifras);
    mt_ent n = ent_mul(ent_abs(a.n), p10), q, r;
    ent_divmod(n, a.d, &q, &r);
    if (exacto) *exacto = !r.n;
    /* redondeo: 2r >= d */
    if (r.n && ent_cmp_abs(ent_mul(r, ent_de(2)), a.d) >= 0) q = ent_suma(q, ent_de(1));
    static char t[8200]; uint32_t nt = ent_txt(q, t, sizeof t);
    uint32_t k = 0;
    if (a.n.neg && q.n && k + 1 < cap) o[k++] = '-';
    int ent_dig = (int)nt - cifras;
    if (ent_dig <= 0) { if (k + 1 < cap) o[k++] = '0'; }
    else for (int i = 0; i < ent_dig && k + 1 < cap; i++) o[k++] = t[i];
    if (cifras > 0) {
        /* decimales sin ceros al final */
        int fin = (int)nt; while (fin > (ent_dig > 0 ? ent_dig : 0) && fin > 0 && t[fin - 1] == '0' && (int)nt - fin < cifras) fin--;
        int desde = ent_dig;
        int nd = fin - (desde > 0 ? desde : 0) + (desde < 0 ? -desde : 0);
        if (nd > 0 && fin > (desde > 0 ? desde : 0)) {
            if (k + 1 < cap) o[k++] = '.';
            for (int i = desde; i < fin && k + 1 < cap; i++) o[k++] = i < 0 ? '0' : t[i];
        }
    }
    if (cap) o[k < cap ? k : cap - 1] = 0;
    return k;
}

/* ---------------------------------------------------------------- f64 a texto */
uint32_t mt_f64_txt(f64 v, char *o, uint32_t cap)
{
    static char b[F64_STR_MAX];
    if (f64_is_nan(v)) { mt_cpy(o, "indefinido", cap); return mt_slen(o); }
    if (f64_is_inf(v)) { mt_cpy(o, (v >> 63) ? "-infinito" : "infinito", cap); return mt_slen(o); }
    if (f64_eq(v, 0)) { mt_cpy(o, "0", cap); return 1; }
    f64 av = (v >> 63) ? f64_sub(0, v) : v;
    if (f64_lt(av, f64_parse("1e-6", 0)) || !f64_lt(av, f64_parse("1e15", 0))) {
        f64_to_exponential(v, 14, b);
        /* quita ceros de la mantisa: 1.50000000000000e+3 -> 1.5e+3 */
        char m[64]; int k = 0, i = 0; while (b[i] && b[i] != 'e' && k < 60) m[k++] = b[i++]; m[k] = 0;
        int j = k; if (mt_slen(m)) { while (j > 0 && m[j - 1] == '0') j--; if (j > 0 && m[j - 1] == '.') j--; m[j] = 0; }
        mt_cpy(o, m, cap); mt_cat(o, b + i, cap);
        return mt_slen(o);
    }
    f64_to_precision(v, 15, b);
    /* 15 cifras: quita ceros finales tras el punto */
    int n = (int)mt_slen(b), pt = 0; for (int i = 0; i < n; i++) if (b[i] == '.') pt = 1;
    if (pt) { while (n > 0 && b[n - 1] == '0') n--; if (n > 0 && b[n - 1] == '.') n--; b[n] = 0; }
    mt_cpy(o, b, cap);
    return mt_slen(o);
}
