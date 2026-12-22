/* SOMA 188B: BigInt (ES2020) para el interprete de JavaScript del navegador.
 *
 * El script principal de Google (y cualquier codigo con Protocol Buffers moderno) hace BigInt(Number.MAX_SAFE_INTEGER) al
 * cargarse: sin BigInt, un ReferenceError detiene el fichero entero. Es un objeto de clase JC_BIGINT con typeof "bigint": se compara por
 * valor, 0n es falso, y mezclarlo con un numero en una operacion aritmetica lanza TypeError como en el estandar.
 * Se desactiva con soma.jsbigint=off. */
#include "web_js_i.h"

#define ARG(i) ((i) < argc ? args[i] : jundef())
/* SOMA_968_BIGINT: sin limite de tamano (antes daban la vuelta a los 128 bits: las firmas y claves de la web, de 256 bits o mas, salian
 * mal sin avisar). Valor absoluto en cifras de 32 bits, la de menos peso primero y sin ceros por delante, y el signo aparte. */
#define BIG_MAX (1u << 20)                      /* 32 millones de bits */
struct bn { uint32_t *d; uint32_t n; int neg; };

int js_is_big(jv v) { return v.t == JT_OBJ && v.u.o->cls == JC_BIGINT; }
static struct bn bval(jv v) { struct bn r = { v.u.o->u.big.d, v.u.o->u.big.n, v.u.o->u.big.neg }; return r; }
static struct bn bpide(struct jrt *rt, uint32_t n)
{
    if (n > BIG_MAX) js_throw_err(rt, E_RANGE, "Maximum BigInt size exceeded");
    struct bn r = { (uint32_t *)js_alloc_atomic(rt, (n + 1) * 4u), n, 0 }; return r;
}
static jv bnew(struct jrt *rt, struct bn x)
{
    while (x.n && !x.d[x.n - 1]) x.n--;
    jobj *o = js_obj_new(rt, rt->p_bigint ? rt->p_bigint : rt->p_object); o->cls = JC_BIGINT;
    o->u.big.d = x.d; o->u.big.n = x.n; o->u.big.neg = x.n ? x.neg : 0; return jobjv(o);
}
static struct bn bu64(uint32_t *d, uint64_t v, int neg) { d[0] = (uint32_t)v; d[1] = (uint32_t)(v >> 32); struct bn r = { d, d[1] ? 2u : d[0] ? 1u : 0u, neg }; return r; }
static jv bnew_i64(struct jrt *rt, int64_t v) { struct bn r = bpide(rt, 2); return bnew(rt, bu64(r.d, v < 0 ? 0 - (uint64_t)v : (uint64_t)v, v < 0)); }
uint64_t js_big_low64(jv v) { struct bn b = bval(v); uint64_t u = (b.n ? b.d[0] : 0) | (uint64_t)(b.n > 1 ? b.d[1] : 0) << 32; return b.neg ? 0 - u : u; }
int js_big_is_zero(jv v) { return !v.u.o->u.big.n; }
static int ucmp(struct bn a, struct bn b)
{
    if (a.n != b.n) return a.n < b.n ? -1 : 1;
    for (uint32_t i = a.n; i-- > 0; ) if (a.d[i] != b.d[i]) return a.d[i] < b.d[i] ? -1 : 1;
    return 0;
}
static int bcmp2(struct bn a, struct bn b) { if (a.neg != b.neg) return a.neg ? -1 : 1; int c = ucmp(a, b); return a.neg ? -c : c; }
int js_big_same(jv a, jv b) { return !bcmp2(bval(a), bval(b)); }

/* ---- valores absolutos ---- */
static struct bn uadd(struct jrt *rt, struct bn a, struct bn b)
{
    if (a.n < b.n) { struct bn t = a; a = b; b = t; }
    struct bn r = bpide(rt, a.n + 1); uint64_t c = 0;
    for (uint32_t i = 0; i < a.n; i++) { c += (uint64_t)a.d[i] + (i < b.n ? b.d[i] : 0); r.d[i] = (uint32_t)c; c >>= 32; }
    r.d[a.n] = (uint32_t)c; return r;
}
static struct bn usub(struct jrt *rt, struct bn a, struct bn b)     /* a >= b */
{
    struct bn r = bpide(rt, a.n); uint64_t p = 0;
    for (uint32_t i = 0; i < a.n; i++) { uint64_t t = (uint64_t)a.d[i] - (i < b.n ? b.d[i] : 0) - p; r.d[i] = (uint32_t)t; p = t >> 63; }
    return r;
}
static struct bn bsuma(struct jrt *rt, struct bn a, struct bn b)
{
    struct bn r;
    if (a.neg == b.neg) { r = uadd(rt, a, b); r.neg = a.neg; }
    else if (ucmp(a, b) >= 0) { r = usub(rt, a, b); r.neg = a.neg; } else { r = usub(rt, b, a); r.neg = b.neg; }
    while (r.n && !r.d[r.n - 1]) r.n--;
    if (!r.n) r.neg = 0;
    return r;
}
static struct bn bmul(struct jrt *rt, struct bn a, struct bn b)
{
    struct bn r = bpide(rt, a.n + b.n); memset(r.d, 0, (size_t)r.n * 4);
    for (uint32_t i = 0; i < a.n; i++) {
        uint64_t c = 0, x = a.d[i]; if (!x) continue;
        for (uint32_t j = 0; j < b.n; j++) { c += x * b.d[j] + r.d[i + j]; r.d[i + j] = (uint32_t)c; c >>= 32; }
        r.d[i + b.n] = (uint32_t)c;
        if (!(i & 255)) wu_tick();
    }
    r.neg = a.neg != b.neg; while (r.n && !r.d[r.n - 1]) r.n--; return r;
}
static uint32_t udiv1(uint32_t *q, const uint32_t *a, uint32_t n, uint32_t d) { uint64_t r = 0; for (uint32_t i = n; i-- > 0; ) { r = r << 32 | a[i]; q[i] = (uint32_t)(r / d); r %= d; } return (uint32_t)r; }
/* Knuth, algoritmo D: *q y *m pueden ser 0. El signo del resto es el de a */
static void bdiv(struct jrt *rt, struct bn a, struct bn b, struct bn *q, struct bn *m)
{
    if (ucmp(a, b) < 0) { if (q) *q = bpide(rt, 0); if (m) *m = a; return; }
    struct bn Q = bpide(rt, a.n - b.n + 1); Q.neg = a.neg != b.neg;
    if (b.n == 1) { Q.n = a.n; uint32_t r = udiv1(Q.d, a.d, a.n, b.d[0]); if (m) { *m = bpide(rt, 1); m->d[0] = r; m->n = r != 0; m->neg = a.neg; } while (Q.n && !Q.d[Q.n - 1]) Q.n--; if (q) *q = Q; return; }
    int s = __builtin_clz(b.d[b.n - 1]); uint32_t n = b.n, k = a.n - b.n;
    struct bn u = bpide(rt, a.n + 1), v = bpide(rt, n);
    for (uint32_t i = n; i-- > 0; ) v.d[i] = s ? b.d[i] << s | (i ? b.d[i - 1] >> (32 - s) : 0) : b.d[i];
    u.d[a.n] = s ? a.d[a.n - 1] >> (32 - s) : 0;
    for (uint32_t i = a.n; i-- > 0; ) u.d[i] = s ? a.d[i] << s | (i ? a.d[i - 1] >> (32 - s) : 0) : a.d[i];
    for (uint32_t j = k + 1; j-- > 0; ) {
        uint64_t t = (uint64_t)u.d[j + n] << 32 | u.d[j + n - 1], qh = t / v.d[n - 1], rh = t % v.d[n - 1];
        while (qh >> 32 || qh * v.d[n - 2] > (rh << 32 | u.d[j + n - 2])) { qh--; rh += v.d[n - 1]; if (rh >> 32) break; }
        uint64_t c = 0, p = 0;
        for (uint32_t i = 0; i < n; i++) { c += qh * v.d[i]; uint64_t w = (uint64_t)u.d[i + j] - (uint32_t)c - p; u.d[i + j] = (uint32_t)w; p = w >> 63; c >>= 32; }
        uint64_t w = (uint64_t)u.d[j + n] - c - p; u.d[j + n] = (uint32_t)w;
        if (w >> 63) { qh--; c = 0; for (uint32_t i = 0; i < n; i++) { c += (uint64_t)u.d[i + j] + v.d[i]; u.d[i + j] = (uint32_t)c; c >>= 32; } u.d[j + n] += (uint32_t)c; }
        Q.d[j] = (uint32_t)qh;
        if (!(j & 255)) wu_tick();
    }
    while (Q.n && !Q.d[Q.n - 1]) Q.n--;
    if (q) *q = Q;
    if (m) { for (uint32_t i = 0; i < n; i++) u.d[i] = s ? u.d[i] >> s | u.d[i + 1] << (32 - s) : u.d[i]; u.n = n; while (u.n && !u.d[u.n - 1]) u.n--; u.neg = u.n ? a.neg : 0; *m = u; }
}
static struct bn bizq(struct jrt *rt, struct bn a, uint64_t s)
{
    if (!a.n) return a;
    if (s / 32 + a.n + 1 > BIG_MAX) js_throw_err(rt, E_RANGE, "Maximum BigInt size exceeded");
    uint32_t w = (uint32_t)(s / 32), b = (uint32_t)(s % 32); struct bn r = bpide(rt, a.n + w + 1); r.neg = a.neg;
    memset(r.d, 0, (size_t)w * 4); uint32_t c = 0;
    for (uint32_t i = 0; i < a.n; i++) { r.d[i + w] = a.d[i] << b | c; c = b ? a.d[i] >> (32 - b) : 0; }
    r.d[a.n + w] = c; while (r.n && !r.d[r.n - 1]) r.n--; return r;
}
static struct bn bder(struct jrt *rt, struct bn a, uint64_t s)      /* aritmetico: hacia menos infinito */
{
    uint32_t w = s / 32 >= a.n ? a.n : (uint32_t)(s / 32), b = (uint32_t)(s % 32); int resto = 0;
    for (uint32_t i = 0; i < w; i++) if (a.d[i]) resto = 1;
    if (w < a.n && b && (a.d[w] & ((1u << b) - 1))) resto = 1;
    struct bn r = bpide(rt, a.n - w); r.neg = a.neg;
    for (uint32_t i = 0; i < r.n; i++) r.d[i] = b ? a.d[i + w] >> b | (i + w + 1 < a.n ? a.d[i + w + 1] << (32 - b) : 0) : a.d[i + w];
    while (r.n && !r.d[r.n - 1]) r.n--;
    if (a.neg && resto) { uint32_t u = 1; struct bn uno = { &u, 1, 1 }; r = bsuma(rt, r, uno); }
    return r;
}
/* complemento a dos en n cifras (para & | ^ ~ y asIntN) y vuelta */
static uint32_t *bdos(struct jrt *rt, struct bn a, uint32_t n)
{
    uint32_t *t = bpide(rt, n).d; uint64_t c = 1;
    for (uint32_t i = 0; i < n; i++) { uint32_t x = i < a.n ? a.d[i] : 0; if (a.neg) { c += (uint32_t)~x; x = (uint32_t)c; c >>= 32; } t[i] = x; }
    return t;
}
static struct bn bdedos(uint32_t *t, uint32_t n, int neg)
{
    if (neg) { uint64_t c = 1; for (uint32_t i = 0; i < n; i++) { c += (uint32_t)~t[i]; t[i] = (uint32_t)c; c >>= 32; } }
    struct bn r = { t, n, neg }; while (r.n && !r.d[r.n - 1]) r.n--; if (!r.n) r.neg = 0; return r;
}
jstr *js_big_tostr(struct jrt *rt, jv v, int radix)
{
    struct bn x = bval(v); if (radix < 2 || radix > 36) radix = 10;
    if (!x.n) return js_str_new(rt, "0", 1);
    uint32_t ch = (uint32_t)radix; int nc = 1; while ((uint64_t)ch * (uint32_t)radix <= 0xFFFFFFFFu) { ch *= (uint32_t)radix; nc++; }   /* cuantas cifras caben en 32 bits */
    int lb = 31 - __builtin_clz((unsigned)radix); uint32_t cap = x.n * 32u / (uint32_t)lb + 40; char *buf = (char *)js_alloc_atomic(rt, cap); uint32_t k = cap;
    struct bn t = bpide(rt, x.n); memcpy(t.d, x.d, (size_t)x.n * 4); t.n = x.n;
    while (t.n) {
        uint32_t r = udiv1(t.d, t.d, t.n, ch); while (t.n && !t.d[t.n - 1]) t.n--;
        for (int i = 0; i < nc && (t.n || r); i++) { uint32_t d = r % (uint32_t)radix; r /= (uint32_t)radix; buf[--k] = (char)(d < 10 ? '0' + d : 'a' + d - 10); }
        wu_tick();
    }
    if (x.neg) buf[--k] = '-';
    return js_str_new(rt, buf + k, cap - k);
}
f64 js_big_tonum(jv v)
{
    struct bn x = bval(v); if (!x.n) return F64_ZERO;
    int alto = 32 * (int)x.n - __builtin_clz(x.d[x.n - 1]); if (alto > 1024) return x.neg ? F64_NINF : F64_INF;
    uint64_t m = 0; int resto = 0;                                  /* los 54 bits de arriba y si queda algo por debajo */
    for (int i = 0; i < 54; i++) { int p = alto - 1 - i; m = m << 1 | (p >= 0 ? x.d[p / 32] >> (p % 32) & 1 : 0); }
    for (int p = alto - 55; p >= 0 && !resto; p--) { if (p % 32 == 31 && !x.d[p / 32]) { p -= 31; continue; } resto = x.d[p / 32] >> (p % 32) & 1; }
    int sube = (m & 1) && (resto || (m & 2)); m = (m >> 1) + (uint64_t)sube; if (m >> 53) { m >>= 1; alto++; }
    if (alto > 1024) return x.neg ? F64_NINF : F64_INF;
    return (uint64_t)x.neg << 63 | (uint64_t)(alto + 1022) << 52 | (m & 0xFFFFFFFFFFFFFULL);
}
/* texto -> entero: espacios, signo, 0x/0o/0b; "" vale 0. Devuelve 0 si no es un entero valido */
static int big_parse(struct jrt *rt, const char *s, uint32_t n, struct bn *out)
{
    uint32_t i = 0; while (i < n && wu_isspace(s[i])) i++;
    while (n > i && wu_isspace(s[n - 1])) n--;
    int neg = 0; uint32_t base = 10;
    if (i < n && (s[i] == '+' || s[i] == '-')) { neg = s[i] == '-'; i++; if (i == n) return 0; }
    else if (i + 1 < n && s[i] == '0' && ((s[i + 1] | 32) == 'x' || (s[i + 1] | 32) == 'o' || (s[i + 1] | 32) == 'b')) { base = (s[i + 1] | 32) == 'x' ? 16 : (s[i + 1] | 32) == 'o' ? 8 : 2; i += 2; if (i == n) return 0; }
    struct bn r = bpide(rt, (n - i) / (base == 2 ? 32 : base == 8 ? 10 : 8) + 2); r.n = 0; r.neg = neg;
    while (i < n) {
        uint32_t v = 0, mul = 1;
        while (i < n && mul < 0x4000000u) {
            int c = (unsigned char)s[i++], d = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'z' ? (c | 32) - 'a' + 10 : 99;
            if (c == '_') continue;
            if (d >= (int)base) return 0;
            v = v * base + (uint32_t)d; mul *= base;
        }
        uint64_t c = v; for (uint32_t k = 0; k < r.n; k++) { c += (uint64_t)r.d[k] * mul; r.d[k] = (uint32_t)c; c >>= 32; }
        if (c) r.d[r.n++] = (uint32_t)c;
    }
    if (!r.n) r.neg = 0;
    *out = r; return 1;
}
jv js_big_from_i64(struct jrt *rt, int64_t v) { return bnew_i64(rt, v); }   /* SOMA_833_WASM: los i64 de WebAssembly */
jv js_big_literal(struct jrt *rt, jstr *digits)
{
    struct bn x; if (!big_parse(rt, digits->d, digits->len, &x)) js_throw_err(rt, E_SYNTAX, "Literal BigInt no valido");
    return bnew(rt, x);
}
static struct bn bdenum(struct jrt *rt, f64 n)                      /* un numero entero, exacto */
{
    struct bn r = bpide(rt, 2);
    if (f64_lt(f64_abs(n), 0x43E0000000000000ULL /* 2^63 */)) { int64_t v = f64_to_i64(n); return bu64(r.d, v < 0 ? 0 - (uint64_t)v : (uint64_t)v, v < 0); }
    return bizq(rt, bu64(r.d, (n & 0xFFFFFFFFFFFFFULL) | 0x10000000000000ULL, (int)(n >> 63)), (uint64_t)(((n >> 52) & 0x7FF) - 1075));
}
static jv big_from(struct jrt *rt, jv v)
{
    if (js_is_big(v)) return v;
    if (v.t == JT_OBJ) return big_from(rt, js_toprim(rt, v, 0));
    if (v.t == JT_BOOL) return bnew_i64(rt, v.u.b ? 1 : 0);
    if (v.t == JT_NUM) { if (!f64_is_int(v.u.n)) js_throw_err(rt, E_RANGE, "El numero no es un entero y no se puede convertir a BigInt"); return bnew(rt, bdenum(rt, v.u.n)); }
    if (v.t == JT_STR) { struct bn x; if (!big_parse(rt, v.u.s->d, v.u.s->len, &x)) js_throw_err(rt, E_SYNTAX, "No se puede convertir '%s' a BigInt", v.u.s->d); return bnew(rt, x); }
    js_throw_err(rt, E_TYPE, "No se puede convertir el valor a BigInt"); return jundef();
}
jv js_big_neg(struct jrt *rt, jv v) { struct bn x = bval(v); x.neg = !x.neg; return bnew(rt, x); }
jv js_big_inc(struct jrt *rt, jv v, int d) { uint32_t u = 1; struct bn uno = { &u, 1, d < 0 }; return bnew(rt, bsuma(rt, bval(v), uno)); }
jv js_big_not(struct jrt *rt, jv v) { return js_big_neg(rt, js_big_inc(rt, v, 1)); }

/* operadores binarios aritmeticos y de bits: los dos operandos han de ser BigInt */
jv js_big_binop(struct jrt *rt, int op, jv a, jv b)
{
    if (!js_is_big(a) || !js_is_big(b)) js_throw_err(rt, E_TYPE, "No se pueden mezclar BigInt y otros tipos: usa conversiones explicitas");
    struct bn x = bval(a), y = bval(b);
    switch (op) {
    case B_ADD: return bnew(rt, bsuma(rt, x, y));
    case B_SUB: y.neg = !y.neg; return bnew(rt, bsuma(rt, x, y));
    case B_MUL: return bnew(rt, bmul(rt, x, y));
    case B_DIV: case B_MOD: { if (!y.n) js_throw_err(rt, E_RANGE, "Division por cero"); struct bn r; if (op == B_DIV) bdiv(rt, x, y, &r, 0); else bdiv(rt, x, y, 0, &r); return bnew(rt, r); }
    case B_EXP: {
        if (y.neg) js_throw_err(rt, E_RANGE, "El exponente debe ser no negativo");
        if (!y.n) return bnew_i64(rt, 1);
        if (!x.n || (x.n == 1 && x.d[0] == 1)) { x.neg = x.neg && (y.d[0] & 1); return bnew(rt, x); }
        if (y.n > 1) js_throw_err(rt, E_RANGE, "Maximum BigInt size exceeded");
        uint32_t e = y.d[0], u = 1; struct bn r = { &u, 1, 0 };
        for (;;) { if (e & 1) r = bmul(rt, r, x); e >>= 1; if (!e) break; x = bmul(rt, x, x); }
        return bnew(rt, r);
    }
    case B_AND: case B_OR: case B_XOR: {
        uint32_t n = (x.n > y.n ? x.n : y.n) + 1, *p = bdos(rt, x, n), *q = bdos(rt, y, n);
        for (uint32_t i = 0; i < n; i++) p[i] = op == B_AND ? p[i] & q[i] : op == B_OR ? p[i] | q[i] : p[i] ^ q[i];
        return bnew(rt, bdedos(p, n, (int)(p[n - 1] >> 31)));
    }
    case B_SHL: case B_SHR: {
        int izq = (op == B_SHL) != y.neg; uint64_t s = y.n > 2 ? ~0ull >> 1 : (y.n ? y.d[0] : 0) | (uint64_t)(y.n > 1 ? y.d[1] : 0) << 32;
        return bnew(rt, izq ? bizq(rt, x, s) : bder(rt, x, s));
    }
    case B_USHR: js_throw_err(rt, E_TYPE, "BigInt no admite >>>: usa >>");
    }
    js_throw_err(rt, E_TYPE, "Operacion no valida con BigInt"); return jundef();
}
/* compara un BigInt con otro valor: -1, 0, 1; 2 = no comparables (NaN o texto que no es un entero) */
static int bcompara(struct jrt *rt, jv a, jv b)
{
    if (!js_is_big(a)) { int c = bcompara(rt, b, a); return c == 2 ? 2 : -c; }
    struct bn x = bval(a), y;
    if (js_is_big(b)) return bcmp2(x, bval(b));
    if (b.t == JT_OBJ) { b = js_toprim(rt, b, 0); if (js_is_big(b)) return bcmp2(x, bval(b)); }
    if (b.t == JT_STR) return big_parse(rt, b.u.s->d, b.u.s->len, &y) ? bcmp2(x, y) : 2;
    f64 n = js_tonum(rt, b); if (f64_is_nan(n)) return 2;
    if (f64_is_inf(n)) return (n >> 63) ? 1 : -1;
    if (f64_is_int(n)) return bcmp2(x, bdenum(rt, n));
    if (f64_lt(f64_abs(n), 0x43E0000000000000ULL)) {                /* con decimales: se compara con su parte entera y desempata el resto */
        int64_t t = f64_to_i64(n); uint32_t d[2]; int c = bcmp2(x, bu64(d, t < 0 ? 0 - (uint64_t)t : (uint64_t)t, t < 0)); return c ? c : (n >> 63) ? 1 : -1;
    }
    return 2;
}
int js_big_lt(struct jrt *rt, jv a, jv b, int *undef) { int c = bcompara(rt, a, b); *undef = c == 2; return c == -1; }
/* a == b cuando al menos uno es BigInt (comparacion debil) */
int js_big_eq(struct jrt *rt, jv a, jv b) { if (IS_NULLISH(a) || IS_NULLISH(b)) return 0; return bcompara(rt, a, b) == 0; }

enum { BG_TOSTRING = 1, BG_VALUEOF, BG_ASUINTN, BG_ASINTN };
static jv big_ctor(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    (void)thisv; (void)magic;
    if (rt->new_target) { rt->new_target = 0; js_throw_err(rt, E_TYPE, "BigInt no es un constructor"); }
    return big_from(rt, ARG(0));
}
static jv big_method(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    switch (magic) {
    case BG_TOSTRING: { if (!js_is_big(thisv)) js_throw_err(rt, E_TYPE, "No es un BigInt"); int radix = IS_UNDEF(ARG(0)) ? 10 : (int)f64_to_i64(js_tonum(rt, args[0])); if (radix < 2 || radix > 36) js_throw_err(rt, E_RANGE, "La base debe estar entre 2 y 36"); return jstrv(js_big_tostr(rt, thisv, radix)); }
    case BG_VALUEOF: if (!js_is_big(thisv)) js_throw_err(rt, E_TYPE, "No es un BigInt"); return thisv;
    case BG_ASUINTN: case BG_ASINTN: {
        int64_t bits = f64_to_i64(js_tonum(rt, ARG(0))); if (bits < 0) js_throw_err(rt, E_RANGE, "Numero de bits no valido");
        struct bn x = bval(big_from(rt, ARG(1)));
        if (bits == 0) return bnew_i64(rt, 0);
        if ((uint64_t)bits > (uint64_t)x.n * 32 + 1 && !(x.neg && magic == BG_ASUINTN)) return bnew(rt, x);
        if (bits > (int64_t)BIG_MAX * 32) js_throw_err(rt, E_RANGE, "Maximum BigInt size exceeded");
        uint32_t n = (uint32_t)(bits / 32) + 1, *t = bdos(rt, x, n), r = (uint32_t)(bits % 32); int neg = 0;
        t[n - 1] &= r ? (1u << r) - 1 : 0;
        if (magic == BG_ASINTN) { uint32_t p = (uint32_t)bits - 1; neg = (int)(t[p / 32] >> (p % 32) & 1); if (neg) t[n - 1] |= r ? ~((1u << r) - 1) : ~0u; }
        return bnew(rt, bdedos(t, n, neg));
    }
    }
    return jundef();
}
static int big_on(void)
{
#if defined(WEB_HOST_TEST)
    extern char *getenv(const char *); extern char *strstr(const char *, const char *); /* SOMA_299_CI */ const char *o = getenv("SOMA_OFF"); return !(o && strstr(o, "jsbigint"));
#elif defined(__x86_64__)
    extern int bootinfo_disabled(const char *name);
    static int v = -1; if (v < 0) v = bootinfo_disabled("jsbigint") ? 0 : 1;
    return v;
#else
    return 1;
#endif
}
void js_big_init(struct jrt *rt)
{
    rt->p_bigint = js_obj_new(rt, rt->p_object);
    js_method(rt, rt->p_bigint, "toString", big_method, 0, BG_TOSTRING); js_method(rt, rt->p_bigint, "toLocaleString", big_method, 0, BG_TOSTRING);
    js_method(rt, rt->p_bigint, "valueOf", big_method, 0, BG_VALUEOF);
    if (!big_on()) return;
    jobj *c = js_native(rt, "BigInt", big_ctor, 1, 0);
    js_def(rt, c, rt->s_prototype, jobjv(rt->p_bigint), JP_NOCONF | JP_RO);
    js_def(rt, rt->p_bigint, js_intern_c(rt, "constructor"), jobjv(c), 0);
    js_def(rt, c, js_intern_c(rt, "asUintN"), jobjv(js_native(rt, "asUintN", big_method, 2, BG_ASUINTN)), 0);
    js_def(rt, c, js_intern_c(rt, "asIntN"), jobjv(js_native(rt, "asIntN", big_method, 2, BG_ASINTN)), 0);
    js_def(rt, rt->global, js_intern_c(rt, "BigInt"), jobjv(c), 0);
}
