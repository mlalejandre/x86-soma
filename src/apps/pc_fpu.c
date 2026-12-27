/* SOMA_1212_PC_X87: las cuentas del x87 (ver pc_fpu.h). Un resultado exacto se lleva como signo, exponente y 128 bits con el primero a uno, y lo que se
 * pierde por debajo se junta en el ultimo; redondea() lo deja en 80 bits como manda la palabra de control. Las trascendentes van con 128 bits de precision en
 * todos los pasos y se redondean una vez. Sin divisiones de 128 bits del compilador: en el proceso aislado no hay libgcc. */
#include "pc_fpu.h"
typedef unsigned __int128 u128;
#define U128(a, b) ((u128)(a) << 64 | (b))
#define ALTO64 0x8000000000000000ull
#define ALTO128 ((u128)1 << 127)
#define EXPO(a) ((int32_t)((a).se & 0x7FFF))
#define NEG(a) ((a).se >> 15)
#define TAPADA(x, f) ((x)->cw & (f))

static int clz64(uint64_t v) { return __builtin_clzll(v); }
static int clz128(u128 v) { uint64_t h = (uint64_t)(v >> 64); return h ? clz64(h) : 64 + clz64((uint64_t)v); }
static struct f80 f80_de(int s, uint32_t e, uint64_t m) { struct f80 r; r.m = m; r.se = (uint16_t)((s ? 0x8000u : 0) | e); return r; }
static struct f80 nada(void) { return f80_de(1, 0x7FFF, 0xC000000000000000ull); }         /* el NaN de las operaciones que no valen */
static struct f80 infinito(int s) { return f80_de(s, 0x7FFF, ALTO64); }
static struct f80 cero(int s) { return f80_de(s, 0, 0); }
static int es_nan(struct f80 a) { return EXPO(a) == 0x7FFF && (a.m & ALTO64) && (a.m << 1); }
static int es_inf(struct f80 a) { return EXPO(a) == 0x7FFF && a.m == ALTO64; }
static int es_cero(struct f80 a) { return !EXPO(a) && !a.m; }
static int es_raro(struct f80 a) { return EXPO(a) && !(a.m & ALTO64); }                    /* los formatos que solo usaba el 8087 */
static int grita(struct f80 a) { return es_nan(a) && !(a.m & (ALTO64 >> 1)); }              /* NaN de los que avisan */
int fx_clase(struct f80 a) { return es_raro(a) ? 0 : es_nan(a) ? 1 : EXPO(a) == 0x7FFF ? 3 : es_cero(a) ? 4 : EXPO(a) ? 2 : 6; }

static int mal(struct fx *x, struct f80 *r) { x->ex |= FX_IE; if (!TAPADA(x, FX_IE)) return 0; *r = nada(); return 1; }
/* con algun NaN: 1 si ya hay resultado, 0 si no lo habra, -1 si no los hay */
static int con_nan(struct fx *x, struct f80 a, struct f80 b, struct f80 *r)
{
    if (es_raro(a) || es_raro(b)) return mal(x, r);
    int na = es_nan(a), nb = es_nan(b); if (!na && !nb) return -1;
    int ga = grita(a), gb = grita(b); if (ga || gb) { x->ex |= FX_IE; if (!TAPADA(x, FX_IE)) return 0; }
    struct f80 q; uint64_t ma = a.m | ALTO64 >> 1, mb = b.m | ALTO64 >> 1;
    if (na && nb && ga != gb) q = ga ? b : a;                                                  /* el que no avisa */
    else if (na && nb) q = ma > mb ? a : mb > ma ? b : NEG(a) ? b : a;                          /* el de mas mantisa */
    else q = na ? a : b;
    q.m |= ALTO64 >> 1; *r = q;
    return 1;
}
static int desnormal(struct fx *x, struct f80 a) { if (!EXPO(a) && a.m) { x->ex |= FX_DE; return !TAPADA(x, FX_DE); } return 0; }
/* numero corriente a exponente (el del formato) y mantisa con el primer bit a uno */
static uint64_t abre(struct f80 a, int32_t *e) { *e = EXPO(a); if (!*e) *e = 1; if (!a.m) return 0; int k = (a.m & ALTO64) ? 0 : clz64(a.m); *e -= k; return a.m << k; }

/* m a p bits, segun el redondeo; en *sube, si se ha ido hacia arriba, y en *inex, si se ha perdido algo. Devuelve 1 si se ha pasado de vuelta */
static int corta(uint16_t cw, int s, uint64_t *o, u128 m, int p, int *sube, int *inex)
{
    u128 q = m >> (128 - p) << (128 - p), resto = m - q, medio = (u128)1 << (127 - p); int rc = cw >> 10 & 3, up;
    *inex = resto != 0;
    up = rc == 0 ? resto > medio || (resto == medio && (m >> (128 - p) & 1)) : rc == 1 ? s && resto : rc == 2 ? !s && resto : 0;
    *sube = up;
    uint64_t h = (uint64_t)(q >> 64); if (up) { uint64_t n = h + (1ull << (64 - p)); if (n < h) { *o = ALTO64; return 1; } h = n; }
    *o = h; return 0;
}
static u128 baja(u128 m, int32_t k) { return k <= 0 ? m : k > 127 ? m != 0 : m >> k | ((m << (128 - k)) != 0); }      /* a la derecha, juntando lo que se pierde */
/* (-1)^s x 1,m x 2^(e - 16383), con m de primer bit a uno, al formato de 80 bits. pc: con la precision de la palabra de control */
static int redondea(struct fx *x, int s, int32_t e, u128 m, int pc, struct f80 *r)
{
    static const uint8_t P[4] = { 24, 64, 53, 64 };
    int p = pc ? P[x->cw >> 8 & 3] : 64, sube, inex; uint64_t h;
    if (!m) { *r = cero(s); return 1; }
    if (e < 1) {                                                                             /* muy pequeno */
        int v = corta(x->cw, s, &h, m, p, &sube, &inex);
        if (e + v < 1) {
            if (TAPADA(x, FX_UE)) {
                v = corta(x->cw, s, &h, baja(m, 1 - e), p, &sube, &inex);
                if (inex) { x->ex |= FX_UE | FX_PE; if (sube) x->ex |= FX_C1; }
                *r = f80_de(s, h & ALTO64 ? 1 : 0, h);
                return 1;
            }
            x->ex |= FX_UE; e += 24576; if (e < 1) { x->ex |= FX_PE; *r = cero(s); return 1; }
            v = corta(x->cw, s, &h, m, p, &sube, &inex); e += v; if (inex) x->ex |= FX_PE;
            if (sube) x->ex |= FX_C1;
            *r = f80_de(s, (uint32_t)e, h); return 1;
        }
    }
    e += corta(x->cw, s, &h, m, p, &sube, &inex);
    if (e >= 0x7FFF) {                                                                       /* muy grande */
        x->ex |= FX_OE;
        if (TAPADA(x, FX_OE)) {
            int rc = x->cw >> 10 & 3, inf = rc == 0 || (rc == 1 && s) || (rc == 2 && !s);
            x->ex |= FX_PE; if (inf) x->ex |= FX_C1;
            *r = inf ? infinito(s) : f80_de(s, 0x7FFE, ~0ull << (64 - p)); return 1;
        }
        e -= 24576; if (e >= 0x7FFF) { x->ex |= FX_PE | FX_C1; *r = infinito(s); return 1; }
    }
    if (inex) x->ex |= FX_PE;
    if (sube) x->ex |= FX_C1;
    *r = f80_de(s, (uint32_t)e, h);
    return 1;
}

/* ---------------------------------------------------------------- las cuatro reglas */
int fx_suma(struct fx *x, struct f80 a, struct f80 b, int resta, struct f80 *r)
{
    int n = con_nan(x, a, b, r); if (n >= 0) return n;
    int sa = NEG(a), sb = NEG(b) ^ resta;
    if (es_inf(a) && es_inf(b) && sa != sb) return mal(x, r);
    if (desnormal(x, a) | desnormal(x, b)) return 0;
    if (es_inf(a)) { *r = a; return 1; }
    if (es_inf(b)) { *r = infinito(sb); return 1; }
    int32_t ea, eb; u128 ma = (u128)abre(a, &ea) << 63, mb = (u128)abre(b, &eb) << 63, m; int s = sa;
    if (!ma && !mb) { *r = cero(sa == sb ? sa : (x->cw >> 10 & 3) == 1); return 1; }
    if (!mb) { eb = ea; } else if (!ma) { ea = eb; }
    if (ea < eb) { ma = baja(ma, eb - ea); ea = eb; } else mb = baja(mb, ea - eb);
    if (sa == sb) m = ma + mb; else if (ma >= mb) m = ma - mb; else { m = mb - ma; s = sb; }
    if (!m) { *r = cero((x->cw >> 10 & 3) == 1); return 1; }
    int k = clz128(m); return redondea(x, s, ea + 1 - k, m << k, 1, r);
}
int fx_mul(struct fx *x, struct f80 a, struct f80 b, struct f80 *r)
{
    int n = con_nan(x, a, b, r), s = NEG(a) ^ NEG(b); if (n >= 0) return n;
    if ((es_inf(a) && es_cero(b)) || (es_inf(b) && es_cero(a))) return mal(x, r);
    if (desnormal(x, a) | desnormal(x, b)) return 0;
    if (es_inf(a) || es_inf(b)) { *r = infinito(s); return 1; }
    int32_t ea, eb; uint64_t ma = abre(a, &ea), mb = abre(b, &eb); if (!ma || !mb) { *r = cero(s); return 1; }
    u128 m = (u128)ma * mb; int k = clz128(m);
    return redondea(x, s, ea + eb - 16383 + 1 - k, m << k, 1, r);
}
/* (h:l) / d con h < d: cociente de 64 bits y resto, con cifras de 32 */
static uint64_t div128(uint64_t h, uint64_t l, uint64_t d, uint64_t *resto)
{
    int k = clz64(d); d <<= k; if (k) { h = h << k | l >> (64 - k); l <<= k; }
    uint64_t dh = d >> 32, dl = d & 0xFFFFFFFFu, q = 0;
    for (int i = 0; i < 2; i++) {
        uint64_t c = i ? l & 0xFFFFFFFFu : l >> 32, t = h / dh, v = h % dh;
        while (t >> 32 || t * dl > (v << 32 | c)) { t--; v += dh; if (v >> 32) break; }
        h = (h << 32 | c) - t * d; q = q << 32 | t;
    }
    *resto = h >> k; return q;
}
int fx_div(struct fx *x, struct f80 a, struct f80 b, struct f80 *r)
{
    int n = con_nan(x, a, b, r), s = NEG(a) ^ NEG(b); if (n >= 0) return n;
    if ((es_inf(a) && es_inf(b)) || (es_cero(a) && es_cero(b))) return mal(x, r);
    if (es_cero(b) && !es_inf(a)) { x->ex |= FX_ZE; if (!TAPADA(x, FX_ZE)) return 0; *r = infinito(s); return 1; }
    if (desnormal(x, a) | desnormal(x, b)) return 0;
    if (es_inf(a)) { *r = infinito(s); return 1; }
    if (es_inf(b) || es_cero(a)) { *r = cero(s); return 1; }
    int32_t ea, eb; uint64_t ma = abre(a, &ea), mb = abre(b, &eb), q1, q2, t; int32_t e = ea - eb + 16383;
    if (ma >= mb) { q1 = div128(ma >> 1, ma << 63, mb, &t); } else { q1 = div128(ma, 0, mb, &t); e--; }
    q2 = div128(t, 0, mb, &t);
    return redondea(x, s, e, U128(q1, q2) | (t != 0), 1, r);
}
int fx_raiz(struct fx *x, struct f80 a, struct f80 *r)
{
    int n = con_nan(x, a, cero(0), r); if (n >= 0) return n;
    if (es_cero(a)) { *r = a; return 1; }
    if (NEG(a)) return mal(x, r);
    if (desnormal(x, a)) return 0;
    if (es_inf(a)) { *r = a; return 1; }
    int32_t e; u128 v = (u128)abre(a, &e) << 63, q = 0, resto = 0; e -= 16383; if (e & 1) { v <<= 1; e--; }
    for (int i = 0; i < 64; i++) { resto = resto << 2 | v >> 126; v <<= 2; u128 t = q << 2 | 1; q <<= 1; if (resto >= t) { resto -= t; q |= 1; } }      /* bit a bit */
    return redondea(x, 0, e / 2 + 16383, q << 64 | (resto > q ? ALTO128 >> 64 : 0) | (resto != 0), 1, r);
}
void fx_compara(struct fx *x, struct f80 a, struct f80 b, int callado)
{
    uint16_t c = 0;
    if (es_raro(a) || es_raro(b) || es_nan(a) || es_nan(b)) { if (es_raro(a) || es_raro(b) || !callado || grita(a) || grita(b)) x->ex |= FX_IE; x->ex |= FX_C3 | FX_C2 | FX_C0; return; }
    (void)desnormal(x, a); (void)desnormal(x, b);
    int32_t ea, eb; uint64_t ma = abre(a, &ea), mb = abre(b, &eb); int g;                    /* g: |a| comparado con |b| */
    if (!ma || !mb) g = ma ? 1 : mb ? -1 : 0; else g = ea != eb ? (ea > eb ? 1 : -1) : ma != mb ? (ma > mb ? 1 : -1) : 0;
    if (ma || mb) { if (!ma) g = NEG(b) ? 1 : -1; else if (!mb || NEG(a) != NEG(b)) g = NEG(a) ? -1 : 1; else if (NEG(a)) g = -g; }
    c = g > 0 ? 0 : g < 0 ? FX_C0 : FX_C3; x->ex |= c;
}
int fx_resto(struct fx *x, struct f80 a, struct f80 b, int ieee, struct f80 *r)
{
    int n = con_nan(x, a, b, r); if (n >= 0) return n;
    if (es_inf(a) || es_cero(b)) return mal(x, r);
    if (desnormal(x, a) | desnormal(x, b)) return 0;
    if (es_cero(a) || es_inf(b)) { *r = a; if (!EXPO(a) && (a.m & ALTO64)) r->se++; return 1; }
    int32_t ea, eb; uint64_t ma = abre(a, &ea), mb = abre(b, &eb), q = 0; int32_t d = ea - eb; int s = NEG(a);
    if (d >= 64) {                                                                            /* de una vez, solo un trozo: C2 y se repite */
        int k = 32 + d % 32; uint64_t t = ma >= mb ? ma - mb : ma; for (int i = 0; i < k; i++) { int c = t >> 63; t <<= 1; if (c || t >= mb) t -= mb; }
        x->ex |= FX_C2; if (!t) { *r = cero(s); return 1; }
        n = clz64(t); return redondea(x, s, ea - k - n, (u128)(t << n) << 64, 0, r);
    }
    uint64_t t = ma; int32_t e = eb;
    if (d >= 0) { if (t >= mb) { t -= mb; q = 1; } for (int i = 0; i < d; i++) { int c = t >> 63; t <<= 1; q <<= 1; if (c || t >= mb) { t -= mb; q |= 1; } } }
    else e = ea;
    if (ieee && d >= -1) {                                                                    /* al entero mas cercano; en el medio, el par */
        u128 v = d >= 0 ? (u128)t << 1 : ma, w = mb; if (v > w || (v == w && (q & 1))) { if (d >= 0) t = mb - t; else { u128 z = ((u128)mb << 1) - ma; int k = clz128(z); q++; x->ex |= (uint16_t)((q & 1 ? FX_C1 : 0) | (q & 2 ? FX_C3 : 0) | (q & 4 ? FX_C0 : 0)); return redondea(x, !s, e + 64 - k, z << k, 0, r); } s = !s; q++; }
    }
    x->ex |= (uint16_t)((q & 1 ? FX_C1 : 0) | (q & 2 ? FX_C3 : 0) | (q & 4 ? FX_C0 : 0));
    if (!t) { *r = cero(NEG(a)); return 1; }
    n = clz64(t); return redondea(x, s, e - n, (u128)(t << n) << 64, 0, r);
}
/* la parte entera, segun el redondeo, de un numero corriente: 1 si no cabe en 64 bits */
static int a_entero(uint16_t cw, struct f80 a, uint64_t *v, int *sube, int *inex)
{
    int32_t e; uint64_t m = abre(a, &e); e -= 16383; *sube = *inex = 0;
    if (!m) { *v = 0; return 0; }
    if (e > 63) return 1;
    if (e == 63) { *v = m; return 0; }
    u128 w = baja((u128)m << 64, 63 - e); uint64_t h = (uint64_t)(w >> 64), l = (uint64_t)w; int rc = cw >> 10 & 3, s = NEG(a);
    *inex = l != 0; *sube = rc == 0 ? l > ALTO64 || (l == ALTO64 && (h & 1)) : rc == 1 ? s && l : rc == 2 ? !s && l : 0;
    *v = h + (uint64_t)*sube; return 0;
}
int fx_entero(struct fx *x, struct f80 a, struct f80 *r)
{
    int n = con_nan(x, a, cero(0), r), sube, inex; if (n >= 0) return n;
    if (desnormal(x, a)) return 0;
    uint64_t v; if (es_inf(a) || es_cero(a) || a_entero(x->cw, a, &v, &sube, &inex)) { *r = a; return 1; }
    if (inex) x->ex |= FX_PE;
    if (sube) x->ex |= FX_C1;
    if (!v) { *r = cero(NEG(a)); return 1; }
    n = clz64(v); *r = f80_de(NEG(a), (uint32_t)(16383 + 63 - n), v << n); return 1;
}
int fx_escala(struct fx *x, struct f80 a, struct f80 b, struct f80 *r)
{
    int n = con_nan(x, a, b, r); if (n >= 0) return n;
    if (es_inf(b)) { if (NEG(b) ? es_inf(a) : es_cero(a)) return mal(x, r); if (desnormal(x, a)) return 0; *r = NEG(b) ? cero(NEG(a)) : infinito(NEG(a)); return 1; }
    if (es_inf(a)) { if (desnormal(x, b)) return 0; *r = a; return 1; }
    if (desnormal(x, a) | desnormal(x, b)) return 0;
    if (es_cero(a) || es_cero(b)) { *r = a; if (!EXPO(a) && (a.m & ALTO64)) r->se++; return 1; }
    int32_t e, eb; uint64_t m = abre(a, &e), mb = abre(b, &eb); eb -= 16383;
    int32_t k = eb < 0 || !mb ? 0 : eb > 16 ? 70000 : (int32_t)(mb >> (63 - eb)); if (NEG(b)) k = -k;
    return redondea(x, NEG(a), e + k, (u128)m << 64, 0, r);
}
int fx_extrae(struct fx *x, struct f80 a, struct f80 *sig, struct f80 *ex)
{
    int n = con_nan(x, a, cero(0), sig); if (n >= 0) { *ex = *sig; return n; }
    if (es_inf(a)) { *sig = a; *ex = infinito(0); return 1; }
    if (es_cero(a)) { x->ex |= FX_ZE; if (!TAPADA(x, FX_ZE)) return 0; *sig = a; *ex = infinito(1); return 1; }
    if (desnormal(x, a)) return 0;
    int32_t e; uint64_t m = abre(a, &e); *sig = f80_de(NEG(a), 16383, m); *ex = fx_deint(e - 16383); return 1;
}

/* ---------------------------------------------------------------- otros formatos */
/* tal cual: el NaN que avisa sigue avisando, y den dice si era un desnormal (en 80 bits ya no se nota) */
struct f80 fx_crudo32(uint32_t v, int *den)
{
    int s = v >> 31; uint32_t e = v >> 23 & 255; uint64_t m = (uint64_t)(v & 0x7FFFFF) << 40; *den = 0;
    if (e == 255) return f80_de(s, 0x7FFF, m | ALTO64);
    if (!e) { if (!m) return cero(s); int k = clz64(m); *den = 1; return f80_de(s, (uint32_t)(16383 - 126 - k), m << k); }
    return f80_de(s, e + 16383 - 127, m | ALTO64);
}
struct f80 fx_crudo64(uint64_t v, int *den)
{
    int s = (int)(v >> 63); uint32_t e = (uint32_t)(v >> 52) & 2047; uint64_t m = (v & 0xFFFFFFFFFFFFFull) << 11; *den = 0;
    if (e == 2047) return f80_de(s, 0x7FFF, m | ALTO64);
    if (!e) { if (!m) return cero(s); int k = clz64(m); *den = 1; return f80_de(s, (uint32_t)(16383 - 1022 - k), m << k); }
    return f80_de(s, e + 16383 - 1023, m | ALTO64);
}
/* FLD: el desnormal avisa pero se carga igual, este tapado o no; el NaN que avisa, solo si esta tapado */
int fx_carga(struct fx *x, struct f80 v, int den, struct f80 *r)
{
    *r = v; if (den) x->ex |= FX_DE;
    if (grita(v)) { x->ex |= FX_IE; if (!TAPADA(x, FX_IE)) return 0; r->m |= ALTO64 >> 1; }
    return 1;
}
struct f80 fx_deint(int64_t v) { if (!v) return cero(0); uint64_t u = v < 0 ? 0 - (uint64_t)v : (uint64_t)v; int k = clz64(u); return f80_de(v < 0, (uint32_t)(16383 + 63 - k), u << k); }
/* a 32 o 64 bits: p bits de mantisa y exponente maximo em (con el del formato pequeno) */
static int a_menor(struct fx *x, struct f80 a, int p, int32_t em, uint64_t *r)
{
    int s = NEG(a); uint64_t sg = s ? 1ull << (p == 24 ? 31 : 63) : 0, inf = (uint64_t)em << (p - 1);
    if (es_raro(a)) { x->ex |= FX_IE; if (!TAPADA(x, FX_IE)) return 0; *r = (p == 24 ? 1ull << 31 : ALTO64) | inf | 1ull << (p - 2); return 1; }
    if (es_nan(a)) { if (grita(a)) { x->ex |= FX_IE; if (!TAPADA(x, FX_IE)) return 0; } *r = sg | inf | 1ull << (p - 2) | (a.m << 1 >> (65 - p)); return 1; }
    if (es_inf(a)) { *r = sg | inf; return 1; }
    if (es_cero(a)) { *r = sg; return 1; }
    if (!EXPO(a)) { x->ex |= FX_UE * !TAPADA(x, FX_UE); }
    int32_t e; u128 m = (u128)abre(a, &e) << 64; e -= 16383 - em / 2; uint64_t h; int sube, inex, v = corta(x->cw, s, &h, m, p, &sube, &inex);
    if (e + v < 1) {
        if (!TAPADA(x, FX_UE)) { x->ex |= FX_UE; return 0; }
        (void)corta(x->cw, s, &h, baja(m, 1 - e), p, &sube, &inex);
        if (inex) { x->ex |= FX_UE | FX_PE; if (sube) x->ex |= FX_C1; }
        *r = sg | h >> (64 - p); return 1;                                                    /* si llega al bit de arriba, sale solo el exponente 1 */
    }
    e += v;
    if (e >= em) {
        x->ex |= FX_OE; if (!TAPADA(x, FX_OE)) return 0;
        int rc = x->cw >> 10 & 3, i = rc == 0 || (rc == 1 && s) || (rc == 2 && !s); x->ex |= FX_PE; if (i) x->ex |= FX_C1;
        *r = sg | (i ? inf : inf - 1); return 1;
    }
    if (inex) x->ex |= FX_PE;
    if (sube) x->ex |= FX_C1;
    *r = sg | (uint64_t)e << (p - 1) | (h << 1 >> (65 - p)); return 1;
}
int fx_a32(struct fx *x, struct f80 a, uint32_t *r) { uint64_t v = 0; int k = a_menor(x, a, 24, 255, &v); *r = (uint32_t)v; return k; }
int fx_a64(struct fx *x, struct f80 a, uint64_t *r) { return a_menor(x, a, 53, 2047, r); }
int fx_aint(struct fx *x, struct f80 a, int bits, int corta_, int64_t *r)
{
    uint64_t v = 0, tope = 1ull << (bits - 1); int s = NEG(a), sube = 0, inex = 0, k = es_raro(a) || EXPO(a) == 0x7FFF || a_entero(corta_ ? 0xC00 : x->cw, a, &v, &sube, &inex);
    if (k || v > (s ? tope : tope - 1)) { x->ex |= FX_IE; if (!TAPADA(x, FX_IE)) return 0; *r = (int64_t)(0 - tope); return 1; }
    if (inex) x->ex |= FX_PE;
    if (sube) x->ex |= FX_C1;
    *r = (int64_t)(s ? 0 - v : v); return 1;
}
struct f80 fx_debcd(const uint8_t *b) { uint64_t v = 0; for (int i = 8; i >= 0; i--) v = v * 100 + (uint64_t)(b[i] >> 4) * 10 + (b[i] & 15); struct f80 r = fx_deint((int64_t)v); if (b[9] & 0x80) r.se |= 0x8000; return r; }
int fx_abcd(struct fx *x, struct f80 a, uint8_t *b)
{
    uint64_t v = 0; int sube = 0, inex = 0;
    if (es_raro(a) || EXPO(a) == 0x7FFF || a_entero(x->cw, a, &v, &sube, &inex) || v > 999999999999999999ull) {
        x->ex |= FX_IE; if (!TAPADA(x, FX_IE)) return 0;
        for (int i = 0; i < 10; i++) b[i] = i < 7 ? 0 : i == 7 ? 0xC0 : 0xFF;
        return 1;
    }
    if (inex) x->ex |= FX_PE;
    if (sube) x->ex |= FX_C1;
    for (int i = 0; i < 9; i++) { uint32_t d = (uint32_t)(v % 100); v /= 100; b[i] = (uint8_t)(d / 10 << 4 | d % 10); }
    b[9] = NEG(a) ? 0x80 : 0; return 1;
}

/* ---------------------------------------------------------------- 128 bits de precision */
struct grande { int8_t s; int32_t e; u128 m; };                       /* (-1)^s x 1,m x 2^e; m = 0: cero */
#include "pc_fpu_tab.h"
#define VAR(i) K_VARIAS[i]
enum { V_1, V_L2T, V_L2E, V_PI, V_LG2, V_LN2, V_PI2, V_2L2E, V_PI4 };
static struct grande g_de(struct f80 a) { struct grande r; int32_t e; r.m = (u128)abre(a, &e) << 64; r.e = e - 16383; r.s = (int8_t)NEG(a); return r; }
static struct grande g_int(int32_t v) { struct grande r = { v < 0, 0, 0 }; if (v) { u128 u = (uint32_t)(v < 0 ? -v : v); int k = clz128(u); r.m = u << k; r.e = 127 - k; } return r; }
static u128 mul_alto(u128 a, u128 b)                                   /* los 128 de arriba, casi: de los cuatro productos, el de abajo solo da acarreo */
{
    uint64_t ah = (uint64_t)(a >> 64), al = (uint64_t)a, bh = (uint64_t)(b >> 64), bl = (uint64_t)b;
    u128 m1 = (u128)ah * bl, m2 = (u128)al * bh, l = (u128)al * bl, c = (l >> 64) + (uint64_t)m1 + (uint64_t)m2;
    return (u128)ah * bh + (m1 >> 64) + (m2 >> 64) + (c >> 64);
}
static struct grande g_mul(struct grande a, struct grande b)
{
    struct grande r = { (int8_t)(a.s ^ b.s), a.e + b.e + 1, 0 }; if (!a.m || !b.m) return r;
    r.m = mul_alto(a.m, b.m); if (!(r.m & ALTO128)) { r.m <<= 1; r.e--; }
    return r;
}
static struct grande g_sum(struct grande a, struct grande b)
{
    if (!a.m) return b;
    if (!b.m) return a;
    if (a.e < b.e || (a.e == b.e && a.m < b.m)) { struct grande t = a; a = b; b = t; }
    int32_t d = a.e - b.e; u128 v = d > 127 ? 0 : b.m >> d;
    if (a.s == b.s) { u128 t = a.m + v; if (t < v) { t = t >> 1 | ALTO128; a.e++; } a.m = t; return a; }
    a.m -= v; if (!a.m) return a;
    int k = clz128(a.m); a.m <<= k; a.e -= k; return a;
}
static struct grande g_neg(struct grande a) { a.s ^= 1; return a; }
static struct grande g_div(struct grande a, struct grande b)
{
    struct grande r = { (int8_t)(a.s ^ b.s), a.e - b.e, 0 }; if (!a.m) return r;
    u128 t = a.m, q = 0; int c = 0; if (t >= b.m) { t -= b.m; q = 1; } else r.e--;
    for (int i = q ? 1 : 0; i < 128; i++) { c = t >> 127 != 0; t <<= 1; q <<= 1; if (c || t >= b.m) { t -= b.m; q |= 1; } }
    r.m = q; return r;
}
static struct grande serie(const struct grande *k, int n, struct grande z) { struct grande r = k[n - 1]; for (int i = n - 2; i >= 0; i--) r = g_sum(k[i], g_mul(r, z)); return r; }
/* el resultado nunca es exacto: el ultimo bit a uno, para que el redondeo lo sepa */
static int g_fin(struct fx *x, struct grande a, struct f80 *r) { if (!a.m) { *r = cero(a.s); return 1; } return redondea(x, a.s, a.e + 16383, a.m | 1, 0, r); }

/* el angulo a la vuelta de pi/4: r en [-pi/4, pi/4] y el cuadrante. El x87 divide por un pi de 66 bits: aqui, el mismo */
static struct grande vuelta(struct f80 a, int *cuad)
{
    int32_t e; uint64_t m = abre(a, &e); e -= 16383; struct grande g = g_de(a); g.s = 0; *cuad = 0;
    if (e < -1) return g;                                             /* menor que medio: no llega a pi/4 */
    const u128 P = U128(0x3, 0x243F6A8885A308D3ull);                    /* pi x 2^64, 66 bits */
    u128 t = m; int q = 0;                                             /* t en unidades de 2^(e - 63); se lleva a las de pi/2 = P x 2^-65 */
    for (int i = 0; i < e + 2; i++) { t <<= 1; q <<= 1; if (t >= P) { t -= P; q |= 1; } }
    if ((t << 1) > P) { q++; g.s = 1; t = P - t; } else g.s = 0;
    *cuad = q & 3; g.m = 0; if (t) { int k = clz128(t); g.m = t << k; g.e = 127 - k - 65; }
    return g;
}
static struct grande g_seno(struct grande r) { return g_mul(r, serie(K_SENO, 17, g_mul(r, r))); }
static struct grande g_cos(struct grande r) { return serie(K_COS, 17, g_mul(r, r)); }
static int angulo(struct fx *x, struct f80 a, struct f80 *r)          /* lo comun: -1, sigue */
{
    int n = con_nan(x, a, cero(0), r); if (n >= 0) return n;
    if (es_inf(a)) return mal(x, r);
    if (desnormal(x, a)) return 0;
    if (EXPO(a) >= 16383 + 63) { x->ex |= FX_C2; return 0; }
    return -1;
}
int fx_seno(struct fx *x, struct f80 a, struct f80 *s, struct f80 *c)
{
    struct f80 t; int n = angulo(x, a, &t); if (n == 1) { if (s) *s = t; if (c) *c = t; }      /* SOMA_1225: sin resultado, nada que copiar */
    if (n >= 0) return n;
    if (es_cero(a)) { if (s) *s = a; if (c) *c = f80_de(0, 16383, ALTO64); return 1; }
    int q; struct grande r = vuelta(a, &q), vs, vc;
    if (!r.m) { vs = r; vc = VAR(V_1); } else { vs = g_seno(r); vc = g_cos(r); }
    if (q & 1) { struct grande u = vs; vs = vc; vc = g_neg(u); }
    if (q & 2) { vs = g_neg(vs); vc = g_neg(vc); }
    if (NEG(a)) vs = g_neg(vs);
    if (s && !g_fin(x, vs, s)) return 0;
    if (s && c) x->ex &= (uint16_t)~FX_C1;
    return c ? g_fin(x, vc, c) : 1;
}
int fx_tan(struct fx *x, struct f80 a, struct f80 *r)
{
    int n = angulo(x, a, r), q; if (n >= 0) return n;
    if (es_cero(a)) { *r = a; return 1; }
    struct grande t = vuelta(a, &q), s = t.m ? g_seno(t) : t, c = t.m ? g_cos(t) : VAR(V_1), v = q & 1 ? g_neg(g_div(c, s)) : g_div(s, c);
    if (NEG(a)) v = g_neg(v);
    return g_fin(x, v, r);
}
static struct grande g_atan(struct grande p, struct grande q)            /* el angulo de (q, p), con p sin signo; ninguno de los dos es cero */
{
    int neg = q.s; p.s = q.s = 0; int vuelta_ = p.e > q.e || (p.e == q.e && p.m > q.m);
    struct grande z = vuelta_ ? g_div(q, p) : g_div(p, q), v;           /* en [0, 1] */
    int k = z.e >= 0 ? 16 : z.e < -5 ? 0 : (int)((z.m >> (127 - 5 - z.e)) + 1) >> 1;                          /* el dieciseisavo mas cercano */
    if (k > 16) k = 16;
    if (k) { struct grande c = g_int(k); c.e -= 4; z = g_div(g_sum(z, g_neg(c)), g_sum(VAR(V_1), g_mul(z, c))); }
    v = z.m ? g_mul(z, serie(K_ATAN, 30, g_mul(z, z))) : z; if (k) v = g_sum(v, K_ATAN16[k]);
    if (vuelta_) v = g_sum(VAR(V_PI2), g_neg(v));
    return neg ? g_sum(VAR(V_PI), g_neg(v)) : v;
}
int fx_atan(struct fx *x, struct f80 y, struct f80 b, struct f80 *r)
{
    int n = con_nan(x, y, b, r), s = NEG(y); if (n >= 0) return n;
    if (desnormal(x, y) | desnormal(x, b)) return 0;
    struct grande v;
    if (es_inf(y)) v = es_inf(b) ? NEG(b) ? g_sum(VAR(V_PI2), VAR(V_PI4)) : VAR(V_PI4) : VAR(V_PI2);
    else if (es_inf(b) || es_cero(y)) { if (!NEG(b)) { *r = cero(s); return 1; } v = VAR(V_PI); }
    else if (es_cero(b)) v = VAR(V_PI2);
    else v = g_atan(g_de(y), g_de(b));
    v.s = (int8_t)s; return g_fin(x, v, r);
}
int fx_2xm1(struct fx *x, struct f80 a, struct f80 *r)
{
    int n = con_nan(x, a, cero(0), r); if (n >= 0) return n;
    if (es_inf(a)) { *r = NEG(a) ? f80_de(1, 16383, ALTO64) : a; return 1; }
    if (desnormal(x, a)) return 0;
    if (es_cero(a) || EXPO(a) > 16383 || (EXPO(a) == 16383 && a.m != ALTO64)) { *r = a; return 1; }      /* fuera de [-1, 1] no esta definido */
    if (EXPO(a) == 16383) { *r = f80_de(NEG(a), NEG(a) ? 16382u : 16383u, ALTO64); return 1; }
    struct grande t = g_mul(g_de(a), VAR(V_LN2)); return g_fin(x, g_mul(t, serie(K_EXPM1, 32, t)), r);
}
/* log2 de z/w x 2^k por la serie del arco tangente hiperbolico, con u = (z - w) / (z + w) pequeno */
static struct grande g_log2(struct grande u, int32_t k) { struct grande v = u.m ? g_mul(g_mul(u, serie(K_ATANH, 28, g_mul(u, u))), VAR(V_2L2E)) : u; return k ? g_sum(g_int(k), v) : v; }
int fx_yl2x(struct fx *x, struct f80 a, struct f80 y, int mas1, struct f80 *r)
{
    int n = con_nan(x, a, y, r); if (n >= 0) return n;
    struct grande l;
    if (mas1) {
        if (es_inf(a)) { if (NEG(a) || es_cero(y)) return mal(x, r); if (desnormal(x, y)) return 0; *r = infinito(NEG(y)); return 1; }
        if (es_inf(y)) { if (es_cero(a)) return mal(x, r); if (desnormal(x, a)) return 0; *r = infinito(NEG(y) ^ NEG(a)); return 1; }
        if (desnormal(x, a) | desnormal(x, y)) return 0;
        if (es_cero(a) || es_cero(y)) { *r = cero(NEG(a) ^ NEG(y)); return 1; }
        struct grande g = g_de(a), z = g_sum(g, VAR(V_1)); if (z.s || !z.m) return mal(x, r);
        int32_t k = 0; if (g.e >= -1 || (g.e == -2 && g.s)) { k = z.e; z.e = 0; if (z.m > U128(0xB504F333F9DE6484ull, 0)) { z.e = -1; k++; } }
        if (k) l = g_log2(g_div(g_sum(z, g_neg(VAR(V_1))), g_sum(z, VAR(V_1))), k); else l = g_log2(g_div(g, g_sum(g, g_int(2))), 0);
    } else {
        if (es_cero(a)) { if (es_cero(y)) return mal(x, r); if (es_inf(y)) { *r = infinito(!NEG(y)); return 1; } if (desnormal(x, y)) return 0; x->ex |= FX_ZE; if (!TAPADA(x, FX_ZE)) return 0; *r = infinito(!NEG(y)); return 1; }
        if (NEG(a)) return mal(x, r);
        int uno = EXPO(a) == 16383 && a.m == ALTO64, menos = EXPO(a) < 16383;
        if (es_inf(a)) { if (es_cero(y)) return mal(x, r); if (desnormal(x, y)) return 0; *r = infinito(NEG(y)); return 1; }
        if (es_inf(y)) { if (uno) return mal(x, r); if (desnormal(x, a)) return 0; *r = infinito(NEG(y) ^ menos); return 1; }
        if (desnormal(x, a) | desnormal(x, y)) return 0;
        if (uno || es_cero(y)) { *r = cero(NEG(y) ^ menos); return 1; }
        struct grande z = g_de(a); int32_t k = z.e; z.e = 0; if (z.m > U128(0xB504F333F9DE6484ull, 0)) { z.e = -1; k++; }
        struct grande d = g_sum(z, g_neg(VAR(V_1)));
        if (!d.m) { l = g_mul(g_int(k), g_de(y)); return redondea(x, l.s, l.e + 16383, l.m, 0, r); }                 /* potencia de dos: sale justo */
        l = g_log2(g_div(d, g_sum(z, VAR(V_1))), k);
    }
    return g_fin(x, g_mul(l, g_de(y)), r);
}
struct f80 fx_const(struct fx *x, int k)
{
    struct f80 r; if (k == 6) return cero(0);
    if (!k) return f80_de(0, 16383, ALTO64);
    uint16_t ex = x->ex; struct fx y = { (uint16_t)(x->cw | 0x3F), 0 }; (void)redondea(&y, 0, K_VARIAS[k].e + 16383, K_VARIAS[k].m, 0, &r); x->ex = ex;
    return r;
}

/* ---------------------------------------------------------------- SOMA_1225_MAC_030: las funciones que el 68881 tiene y el x87 no. Mismos 128 bits de precision */
static struct grande g_logn(struct grande a)                            /* log2 de a > 0 */
{
    int32_t k = a.e; a.e = 0; if (a.m > U128(0xB504F333F9DE6484ull, 0)) { a.e = -1; k++; }
    struct grande d = g_sum(a, g_neg(VAR(V_1))); if (!d.m) return g_int(k);
    return g_log2(g_div(d, g_sum(a, VAR(V_1))), k);
}
static struct grande g_mitad(struct grande a) { a.e--; return a; }
static struct grande g_expm1_2(struct grande t)                         /* 2^t - 1 */
{
    if (!t.m) return t;
    int32_t k = 0; if (t.e > 15) { k = 70000; t.m = 0; if (t.s) return g_int(-1); } else if (t.e >= -1) { uint32_t q = t.e < 0 ? 1 : (uint32_t)(t.m >> (127 - t.e - 1)) + 1; k = (int32_t)(q >> 1); if (t.s) k = -k; }      /* el entero mas cercano */
    struct grande f = k && t.m ? g_sum(t, g_int(-k)) : t, y = f.m ? g_mul(f, VAR(V_LN2)) : f, m = y.m ? g_mul(y, serie(K_EXPM1, 32, y)) : y; if (!k) return m;
    m = g_sum(m, VAR(V_1)); m.e += k; return g_sum(m, g_int(-1));
}
static struct grande g_exp2(struct grande t) { if (t.m && t.s && t.e >= 0) { t.s = 0; struct grande r = g_sum(g_expm1_2(t), VAR(V_1)); return g_div(VAR(V_1), r); } return g_sum(g_expm1_2(t), VAR(V_1)); }
static struct grande g_raiz(struct grande a)                            /* de la de 64 bits, una vuelta de Newton */
{
    int imp = a.e & 1; struct fx y = { 0x37F, 0 }; struct f80 s, v = f80_de(0, 16383u + (uint32_t)imp, (uint64_t)(a.m >> 64)); (void)fx_raiz(&y, v, &s);
    struct grande g = g_de(s), b = a; b.e = imp; g = g_mitad(g_sum(g, g_div(b, g))); g.e += (a.e - imp) / 2; return g;
}
/* fun: ver pc_fpu.h */
int fx_mas(struct fx *x, int fun, struct f80 a, struct f80 *r)
{
    int n = con_nan(x, a, cero(0), r), s = NEG(a); if (n >= 0) return n;
    struct grande g = g_de(a), u = VAR(V_1), v; int inf = es_inf(a), cer = es_cero(a), uno = EXPO(a) == 16383 && a.m == ALTO64, mas = EXPO(a) >= 16383 && !uno; g.s = 0;
    switch (fun) {
    case FXM_EXP: case FXM_EXPM1: case FXM_2X: case FXM_10X:
        if (inf) { *r = !s ? a : fun == FXM_EXPM1 ? f80_de(1, 16383, ALTO64) : cero(0); return 1; }
        if (cer) { *r = fun == FXM_EXPM1 ? a : f80_de(0, 16383, ALTO64); return 1; }
        g.s = (int8_t)s; if (fun != FXM_2X) g = g_mul(g, VAR(fun == FXM_10X ? V_L2T : V_L2E));
        if (fun == FXM_EXPM1) return g_fin(x, g_expm1_2(g), r);
        v = g_exp2(g); if (fun == FXM_2X && g.e >= 0 && g.e < 15 && !(g.m << (g.e + 1))) return redondea(x, 0, v.e + 16383, v.m, 0, r);      /* de un entero, justa */
        return g_fin(x, v, r);
    case FXM_LN: case FXM_LOG10: case FXM_LOG2:
        if (cer) { x->ex |= FX_ZE; *r = infinito(1); return 1; }
        if (s) return mal(x, r);
        if (inf) { *r = a; return 1; }
        if (uno) { *r = cero(0); return 1; }
        v = g_logn(g); if (fun == FXM_LOG2) { if (a.m == ALTO64) return redondea(x, v.s, v.e + 16383, v.m, 0, r); return g_fin(x, v, r); }
        return g_fin(x, g_mul(v, VAR(fun == FXM_LN ? V_LN2 : V_LG2)), r);
    case FXM_LN1P:
        if (cer) { *r = a; return 1; }
        if (s && uno) { x->ex |= FX_ZE; *r = infinito(1); return 1; }
        if (s && mas) return mal(x, r);
        if (inf) { *r = a; return 1; }
        g.s = (int8_t)s; v = g.e < -3 ? g_log2(g_div(g, g_sum(g, g_int(2))), 0) : g_logn(g_sum(g, u)); return g_fin(x, g_mul(v, VAR(V_LN2)), r);
    case FXM_SINH: case FXM_COSH: case FXM_TANH:
        if (inf) { *r = fun == FXM_TANH ? f80_de(s, 16383, ALTO64) : fun == FXM_COSH ? infinito(0) : a; return 1; }
        if (cer) { *r = fun == FXM_COSH ? f80_de(0, 16383, ALTO64) : a; return 1; }
        g = g_mul(g, VAR(V_L2E));
        if (fun == FXM_TANH) { if (g.e > 7) v = u; else { g.e++; v = g_expm1_2(g); v = g_div(v, g_sum(v, g_int(2))); } if (v.e == 0) { v.e = -1; v.m = ~(u128)0; } }
        else if (g.e > 14) { v = u; v.e = 40000; }
        else { struct grande m = g_expm1_2(g), e = g_sum(m, u); v = fun == FXM_COSH ? g_mitad(g_sum(e, g_div(u, e))) : g_mitad(g_sum(m, g_div(m, e))); }
        v.s = (int8_t)(fun != FXM_COSH && s); return g_fin(x, v, r);
    case FXM_ASIN: case FXM_ACOS:
        if (inf || mas) return mal(x, r);
        if (cer && fun == FXM_ASIN) { *r = a; return 1; }
        if (uno) { if (fun == FXM_ACOS && !s) { *r = cero(0); return 1; } v = VAR(fun == FXM_ACOS ? V_PI : V_PI2); v.s = (int8_t)(fun == FXM_ASIN && s); return g_fin(x, v, r); }
        if (cer) return g_fin(x, VAR(V_PI2), r);
        v = g_raiz(g_mul(g_sum(u, g), g_sum(u, g_neg(g)))); if (fun == FXM_ASIN) { v = g_atan(g, v); v.s = (int8_t)s; } else { g.s = (int8_t)s; v = g_atan(v, g); }
        return g_fin(x, v, r);
    case FXM_ATANH:
        if (cer) { *r = a; return 1; }
        if (uno) { x->ex |= FX_ZE; *r = infinito(s); return 1; }
        if (inf || mas) return mal(x, r);
        v = g.e < -3 ? g_log2(g, 0) : g_logn(g_div(g_sum(u, g), g_sum(u, g_neg(g)))); v = g_mitad(g_mul(v, VAR(V_LN2))); v.s = (int8_t)s; return g_fin(x, v, r);
    default: return mal(x, r);
    }
}
