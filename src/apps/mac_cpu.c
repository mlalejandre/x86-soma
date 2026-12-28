/* SOMA_1225_MAC_030: ver mac_cpu.h */
#include "mac_cpu.h"
#define INL static inline __attribute__((always_inline))
#define D(i) c->r[i]
#define A(i) c->r[8 + (i)]
enum { B1 = 0, W2 = 1, L4 = 2 };
static const uint8_t NB[3] = { 1, 2, 4 }, SH[3] = { 24, 16, 0 };
static const uint32_t MK[3] = { 0xFF, 0xFFFF, 0xFFFFFFFF };
INL uint32_t sx8(uint32_t v) { return (uint32_t)(int32_t)(int8_t)v; }
INL uint32_t sx16(uint32_t v) { return (uint32_t)(int32_t)(int16_t)v; }
INL uint32_t g16(const uint8_t *p) { uint16_t v; __builtin_memcpy(&v, p, 2); return __builtin_bswap16(v); }
INL uint32_t g32(const uint8_t *p) { uint32_t v; __builtin_memcpy(&v, p, 4); return __builtin_bswap32(v); }
INL void p16(uint8_t *p, uint32_t v) { uint16_t w = __builtin_bswap16((uint16_t)v); __builtin_memcpy(p, &w, 2); }
INL void p32(uint8_t *p, uint32_t v) { v = __builtin_bswap32(v); __builtin_memcpy(p, &v, 4); }

/* ---------------------------------------------------------------- la memoria */
static void marco7(struct mcpu *c, uint32_t sr, uint32_t vec, uint32_t dir); static uint32_t traduce(struct mcpu *c, uint32_t a, int esc, uint32_t fc);       /* mac_cpu_mmu.inc: la direccion fisica; pone err si no hay */
static void fallo(struct mcpu *c, int que, uint32_t a, uint32_t fc, int esc, int n, uint32_t v) { if (c->err) return; c->err = (uint8_t)que; c->f_atc = 0; c->f_dir = a; c->f_fc = (uint8_t)fc; c->f_esc = (uint8_t)esc; c->f_n = (uint8_t)n; c->f_dato = v; c->f_ins = (fc & 3) == 2; }
#define CHICA(c) ((c)->modelo == 30 && (c)->tc >> 31 && ((c)->tc >> 20 & 15) < 12)      /* SOMA_1271: paginas de menos de 4 KB: no se guardan las ya encontradas, que van de 4 en 4 */
static uint32_t lento_l(struct mcpu *c, uint32_t a, int n, uint32_t fc)
{
    if (c->err) return 0;
    uint32_t o = a & 0xFFF, v = 0; if (o + (uint32_t)n > 4096 || (CHICA(c) && (a & 255) + (uint32_t)n > 256)) { for (int i = 0; i < n; i++) v = v << 8 | lento_l(c, a + (uint32_t)i, 1, fc); return v; }
    uint32_t f = traduce(c, a, 0, fc); if (c->err) { c->f_n = (uint8_t)n; return 0; }
    uint8_t *p = c->pagina(c->ctx, f & ~0xFFFu, 0);
    if (p) { if (CHICA(c)) o = f & 0xFFF; else if ((fc & 3) == 1) { struct mcpu_tlb *t = &c->tl[a >> 12 & (MCPU_TLB - 1)]; t->tag = (a & ~0xFFFu) | 1 | (fc & 4) >> 1; t->p = p; } p += o; return n == 1 ? *p : n == 2 ? g16(p) : g32(p); }
    if (a & (uint32_t)(n - 1)) { int k = n == 4 && !(a & 1) ? 2 : 1; for (int i = 0; i < n; i += k) v = v << (8 * k) | lento_l(c, a + (uint32_t)i, k, fc); return v; }
    c->cic += 4; if (c->lee(c->ctx, f, n, &v)) { fallo(c, 1, a, fc, 0, n, 0); return 0; }
    return v;
}
static void lento_e(struct mcpu *c, uint32_t a, int n, uint32_t v, uint32_t fc)
{
    if (c->err) return;
    uint32_t o = a & 0xFFF; if (o + (uint32_t)n > 4096 || (CHICA(c) && (a & 255) + (uint32_t)n > 256)) { (void)traduce(c, a + (uint32_t)n - 1, 1, fc); for (int i = 0; i < n; i++) lento_e(c, a + (uint32_t)i, 1, v >> (8 * (n - 1 - i)) & 255, fc); return; }      /* primero, que se pueda en las dos */
    uint32_t f = traduce(c, a, 1, fc); if (c->err) { c->f_dato = v; c->f_n = (uint8_t)n; return; }
    uint8_t *p = c->pagina(c->ctx, f & ~0xFFFu, 1);
    if (p) { if (CHICA(c)) o = f & 0xFFF; else if ((fc & 3) == 1) { struct mcpu_tlb *t = &c->te[a >> 12 & (MCPU_TLB - 1)]; t->tag = (a & ~0xFFFu) | 1 | (fc & 4) >> 1; t->p = p; } p += o; if (n == 1) *p = (uint8_t)v; else if (n == 2) p16(p, v); else p32(p, v); return; }
    if (a & (uint32_t)(n - 1)) { int k = n == 4 && !(a & 1) ? 2 : 1; for (int i = 0; i < n; i += k) lento_e(c, a + (uint32_t)i, k, v >> (8 * (n - k - i)) & (k == 2 ? 0xFFFFu : 0xFFu), fc); return; }
    c->cic += 4; if (c->esc(c->ctx, f, n, v)) fallo(c, 1, a, fc, 1, n, v);
}
#define DATOS(c) ((c)->s ? 5u : 1u)
#define TAG(c, a) (((a) & ~0xFFFu) | 1u | (uint32_t)(c)->s << 1)
INL uint32_t l8(struct mcpu *c, uint32_t a) { const struct mcpu_tlb *t = &c->tl[a >> 12 & (MCPU_TLB - 1)]; c->cic += 2; if (t->tag == TAG(c, a) && !c->err) return t->p[a & 0xFFF]; return lento_l(c, a, 1, DATOS(c)); }
INL uint32_t l16(struct mcpu *c, uint32_t a) { const struct mcpu_tlb *t = &c->tl[a >> 12 & (MCPU_TLB - 1)]; c->cic += 2; if (t->tag == TAG(c, a) && (a & 0xFFF) < 0xFFF && !c->err) return g16(t->p + (a & 0xFFF)); return lento_l(c, a, 2, DATOS(c)); }
INL uint32_t l32(struct mcpu *c, uint32_t a) { const struct mcpu_tlb *t = &c->tl[a >> 12 & (MCPU_TLB - 1)]; c->cic += 3; if (t->tag == TAG(c, a) && (a & 0xFFF) < 0xFFD && !c->err) return g32(t->p + (a & 0xFFF)); return lento_l(c, a, 4, DATOS(c)); }
INL void e8(struct mcpu *c, uint32_t a, uint32_t v) { const struct mcpu_tlb *t = &c->te[a >> 12 & (MCPU_TLB - 1)]; c->cic += 2; if (t->tag == TAG(c, a) && !c->err) t->p[a & 0xFFF] = (uint8_t)v; else lento_e(c, a, 1, v & 255, DATOS(c)); }
INL void e16(struct mcpu *c, uint32_t a, uint32_t v) { const struct mcpu_tlb *t = &c->te[a >> 12 & (MCPU_TLB - 1)]; c->cic += 2; if (t->tag == TAG(c, a) && (a & 0xFFF) < 0xFFF && !c->err) p16(t->p + (a & 0xFFF), v); else lento_e(c, a, 2, v & 0xFFFF, DATOS(c)); }
INL void e32(struct mcpu *c, uint32_t a, uint32_t v) { const struct mcpu_tlb *t = &c->te[a >> 12 & (MCPU_TLB - 1)]; c->cic += 3; if (t->tag == TAG(c, a) && (a & 0xFFF) < 0xFFD && !c->err) p32(t->p + (a & 0xFFF), v); else lento_e(c, a, 4, v, DATOS(c)); }
INL uint32_t lz(struct mcpu *c, uint32_t a, int z) { return z == B1 ? l8(c, a) : z == W2 ? l16(c, a) : l32(c, a); }
INL void ez(struct mcpu *c, uint32_t a, int z, uint32_t v) { if (z == B1) e8(c, a, v); else if (z == W2) e16(c, a, v); else e32(c, a, v); }
static uint32_t pide_lento(struct mcpu *c)
{
    uint32_t a = c->pc, fc = c->s ? 6 : 2, v = 0; if (c->err) return 0;
    if (a & 1) { fallo(c, 2, a, fc, 0, 2, 0); return 0; }
    uint32_t f = traduce(c, a, 0, fc); if (c->err) return 0;
    uint8_t *p = c->pagina(c->ctx, f & ~0xFFFu, 2); if (p) { if (!CHICA(c)) { c->ipag = a & ~0xFFFu; c->iptr = p; } c->pc += 2; return g16(p + (f & 0xFFF)); }
    if (c->lee(c->ctx, f, 2, &v)) { fallo(c, 1, a, fc, 0, 2, 0); return 0; }
    c->pc += 2; return v;
}
INL uint32_t pide16(struct mcpu *c) { uint32_t a = c->pc; if ((a & 0xFFFFF001u) == c->ipag && !c->err) { c->pc = a + 2; return g16(c->iptr + (a & 0xFFF)); } return pide_lento(c); }
INL uint32_t pide32(struct mcpu *c) { uint32_t h = pide16(c); return h << 16 | pide16(c); }
void mcpu_vacia(struct mcpu *c) { for (uint32_t i = 0; i < MCPU_TLB; i++) c->tl[i].tag = c->te[i].tag = 0; c->ipag = 1; }
uint32_t mcpu_l8(struct mcpu *c, uint32_t a) { uint8_t e = c->err; int k = c->cic; c->err = 0; uint32_t v = lento_l(c, a, 1, 5); if (c->err) v = 0; c->err = e; c->cic = k; return v; }
void mcpu_e8(struct mcpu *c, uint32_t a, uint32_t v) { uint8_t e = c->err; int k = c->cic; c->err = 0; lento_e(c, a, 1, v & 255, 5); c->err = e; c->cic = k; }

/* ---------------------------------------------------------------- el estado */
INL uint32_t ccr(const struct mcpu *c) { return (uint32_t)c->x << 4 | (c->n >> 31) << 3 | (uint32_t)!c->nz << 2 | (c->v >> 31) << 1 | c->cf; }
INL void pon_ccr(struct mcpu *c, uint32_t v) { c->x = v >> 4 & 1; c->n = v << 28; c->nz = ~v & 4; c->v = v << 30; c->cf = v & 1; }
uint32_t mcpu_sr(const struct mcpu *c) { return ccr(c) | (uint32_t)c->ipm << 8 | (uint32_t)c->m << 12 | (uint32_t)c->s << 13 | (uint32_t)c->t << 14; }
static void modo(struct mcpu *c, int s, int m)
{
    if (!c->s) c->usp = c->r[15]; else if (c->m) c->msp = c->r[15]; else c->isp = c->r[15];
    if (s != c->s) c->ipag = 1;
    c->s = (uint8_t)s; c->m = (uint8_t)m; c->r[15] = !s ? c->usp : m ? c->msp : c->isp;
}
void mcpu_pon_sr(struct mcpu *c, uint32_t v) { pon_ccr(c, v); c->ipm = v >> 8 & 7; c->t = v >> 14 & 3; int s = v >> 13 & 1, m = v >> 12 & 1; if (s != c->s || m != c->m) modo(c, s, m); }
INL void mete16(struct mcpu *c, uint32_t v) { c->r[15] -= 2; e16(c, c->r[15], v); }
INL void mete32(struct mcpu *c, uint32_t v) { c->r[15] -= 4; e32(c, c->r[15], v); }
INL uint32_t saca32(struct mcpu *c) { uint32_t v = l32(c, c->r[15]); c->r[15] += 4; return v; }
static void salta(struct mcpu *c, uint32_t a) { if (a & 1) fallo(c, 2, a, c->s ? 6 : 2, 0, 2, 0); c->pc = a; }

/* ---------------------------------------------------------------- las excepciones. pcs: el PC que se guarda; fmt 2 guarda ademas donde empieza la instruccion */
static void exc(struct mcpu *c, uint32_t vec, int fmt, uint32_t pcs)
{
    uint32_t sr = mcpu_sr(c), de = c->pc0; c->cuenta_exc[vec < 64 ? vec : 63]++; modo(c, 1, c->m); c->t = 0; c->cic += 20;
    if (fmt == 2) mete32(c, de);
    mete16(c, (uint32_t)fmt << 12 | vec * 4); mete32(c, pcs); mete16(c, sr); c->pc = l32(c, c->vbr + vec * 4);
}
static void interrumpe(struct mcpu *c, int nivel)
{
    uint32_t sr = mcpu_sr(c), pc = c->pc, vec = 24 + (uint32_t)nivel; c->parado = 0; c->cuenta_exc[vec]++; c->cic += 26;
    modo(c, 1, c->m); c->t = 0; c->ipm = (uint8_t)nivel; mete16(c, vec * 4); mete32(c, pc); mete16(c, sr);
    if (c->m) { sr = mcpu_sr(c); modo(c, 1, 0); mete16(c, 0x1000 | vec * 4); mete32(c, pc); mete16(c, sr); }
    c->pc = l32(c, c->vbr + vec * 4);
}
/* fallo de bus o direccion impar: se deshace la instruccion y se guarda el formato largo ($B). Al volver, se repite entera */
static void atiende_fallo(struct mcpu *c)
{
    int que = c->err; if (c->doble_fallo) return;
    if (c->s != c->g.s || c->m != c->g.m) { c->s = c->g.s; c->m = c->g.m; c->ipag = 1; }
    c->t = c->g.t; c->ipm = c->g.ipm; c->usp = c->g.sp[0]; c->msp = c->g.sp[1]; c->isp = c->g.sp[2];
    for (int i = 0; i < 16; i++) c->r[i] = c->g.r[i];
    c->n = c->g.n; c->nz = c->g.nz; c->v = c->g.v; c->cf = c->g.cf; c->x = c->g.x; c->err = 0;
    if (c->modelo == 40 && que == 2) { c->pc0 &= ~1u; exc(c, 3, 2, c->pc0); if (c->err) { c->doble_fallo = 1; c->err = 0; } return; }
    uint32_t vec = que == 2 ? 3 : 2, sr = mcpu_sr(c), siz = c->f_n == 1 ? 1 : c->f_n == 2 ? 2 : 0, ssw = (c->f_ins ? 0x5000u : 0x0100u) | (c->f_esc ? 0 : 0x40u) | siz << 4 | c->f_fc, dir = c->f_dir, dato = c->f_dato; c->cuenta_exc[vec]++; modo(c, 1, c->m); c->t = 0; c->cic += 50;
    if (c->modelo == 40) marco7(c, sr, vec, dir); else {
    uint32_t b = c->r[15] -= 92; for (uint32_t i = 8; i < 92; i += 4) e32(c, b + i, 0);
    e16(c, b, sr); e32(c, b + 2, c->pc0); e16(c, b + 6, 0xB000 | vec * 4); e16(c, b + 0x0A, ssw); e16(c, b + 0x0C, c->ir); e32(c, b + 0x10, dir); e32(c, b + 0x18, dato); e32(c, b + 0x24, dir); }
    c->pc = l32(c, c->vbr + vec * 4); if (c->err) { c->doble_fallo = 1; c->err = 0; }
}
static void rte(struct mcpu *c)
{
    for (;;) {
        uint32_t b = c->r[15], sr = l16(c, b), pc = l32(c, b + 2), f = l16(c, b + 6) >> 12, n; if (c->err) return;
        switch (f) { case 0: case 1: n = 8; break; case 2: n = 12; break; case 3: case 4: case 7: if (c->modelo != 40) { exc(c, 14, 0, c->pc0); return; } n = f == 3 ? 12 : f == 4 ? 16 : 60; break; case 9: n = 20; break; case 0xA: n = 32; break; case 0xB: n = 92; break; default: exc(c, 14, 0, c->pc0); return; }
        if (l8(c, b + n - 1), c->err) return;
        c->r[15] = b + n; mcpu_pon_sr(c, sr); if (f == 1) continue;
        salta(c, pc); return;
    }
}
INL int cond(const struct mcpu *c, uint32_t k)
{
    int r; switch (k >> 1) {
    case 0: r = 1; break; case 1: r = !c->cf && c->nz; break; case 2: r = !c->cf; break; case 3: r = c->nz != 0; break;
    case 4: r = !(c->v >> 31); break; case 5: r = !(c->n >> 31); break; case 6: r = !((c->n ^ c->v) >> 31); break; default: r = c->nz && !((c->n ^ c->v) >> 31); break;
    }
    return r ^ (int)(k & 1);
}
INL void logica(struct mcpu *c, uint32_t v, int z) { c->n = c->nz = v << SH[z]; c->v = 0; c->cf = 0; }
INL uint32_t suma(struct mcpu *c, uint32_t d, uint32_t s, int z) { d <<= SH[z]; s <<= SH[z]; uint32_t r = d + s; c->cf = c->x = r < d; c->v = (s ^ r) & (d ^ r); c->n = c->nz = r; return r >> SH[z]; }
INL uint32_t resta(struct mcpu *c, uint32_t d, uint32_t s, int z) { d <<= SH[z]; s <<= SH[z]; uint32_t r = d - s; c->cf = c->x = d < s; c->v = (d ^ s) & (d ^ r); c->n = c->nz = r; return r >> SH[z]; }
INL void compara(struct mcpu *c, uint32_t d, uint32_t s, int z) { d <<= SH[z]; s <<= SH[z]; uint32_t r = d - s; c->cf = d < s; c->v = (d ^ s) & (d ^ r); c->n = c->nz = r; }
static uint32_t sumax(struct mcpu *c, uint32_t d, uint32_t s, int z) { d <<= SH[z]; s <<= SH[z]; uint64_t t = (uint64_t)d + s + ((uint64_t)c->x << SH[z]); uint32_t r = (uint32_t)t; c->cf = c->x = (uint8_t)(t >> 32); c->v = (s ^ r) & (d ^ r); c->n = r; if (r) c->nz = 1; return r >> SH[z]; }
static uint32_t restax(struct mcpu *c, uint32_t d, uint32_t s, int z) { d <<= SH[z]; s <<= SH[z]; uint64_t t = (uint64_t)d - s - ((uint64_t)c->x << SH[z]); uint32_t r = (uint32_t)t; c->cf = c->x = t >> 32 != 0; c->v = (d ^ s) & (d ^ r); c->n = r; if (r) c->nz = 1; return r >> SH[z]; }
static uint32_t abcd(struct mcpu *c, uint32_t d, uint32_t s) { uint32_t l = (d & 15) + (s & 15) + c->x, r = (d & 0xF0) + (s & 0xF0) + l, a = r; if (l > 9) r += 6; c->cf = c->x = r > 0x9F; if (c->cf) r += 0x60; c->v = (~a & r & 0x80) << 24; r &= 255; c->n = r << 24; if (r) c->nz = 1; return r; }
static uint32_t sbcd(struct mcpu *c, uint32_t d, uint32_t s) { int l = (int)(d & 15) - (int)(s & 15) - c->x, r = (int)(d & 0xF0) - (int)(s & 0xF0) + l, a = r; if (l < 0) r -= 6; int p = (int)d - (int)s - c->x; if (p < 0) r -= 0x60; c->cf = c->x = p < 0 || r < 0; c->v = ((uint32_t)a & ~(uint32_t)r & 0x80) << 24; r &= 255; c->n = (uint32_t)r << 24; if (r) c->nz = 1; return (uint32_t)r; }

/* ---------------------------------------------------------------- las direcciones */
enum { DAT = 1, MEM = 2, CTR = 4, ALT = 8 };
static const uint8_t CL[13] = { DAT | ALT, ALT, 15, DAT | MEM | ALT, DAT | MEM | ALT, 15, 15, 15, 15, DAT | MEM | CTR, DAT | MEM | CTR, DAT | MEM, 0 };
INL int vale(uint32_t m, int que) { uint32_t k = m >> 3 & 7; k = k < 7 ? k : 7 + ((m & 7) > 5 ? 5 : (m & 7)); return (CL[k] & que) == que; }      /* 7.5 a 7.7 no existen */
static uint32_t indice(struct mcpu *c, uint32_t base)
{
    uint32_t e = pide16(c), x = c->r[e >> 12]; if (!(e & 0x800)) x = sx16(x);
    x <<= e >> 9 & 3; if (!(e & 0x100)) return base + x + sx8(e);
    c->cic += 4; if (e & 0x80) base = 0;
    if (e & 0x40) x = 0;
    uint32_t bd = (e >> 4 & 3) == 2 ? sx16(pide16(c)) : (e >> 4 & 3) == 3 ? pide32(c) : 0, i = e & 7; if (!i) return base + bd + x;
    uint32_t od = (i & 3) == 2 ? sx16(pide16(c)) : (i & 3) == 3 ? pide32(c) : 0;
    return i & 4 ? l32(c, base + bd) + x + od : l32(c, base + bd + x) + od;
}
static uint32_t dir_de(struct mcpu *c, uint32_t m, int n)        /* la de un modo de memoria (sin el inmediato); n: bytes, para (An)+ y -(An) */
{
    uint32_t i = m & 7, a; switch (m >> 3 & 7) {
    case 2: return A(i);
    case 3: a = A(i); A(i) = a + (uint32_t)(n == 1 && i == 7 ? 2 : n); return a;
    case 4: return A(i) -= (uint32_t)(n == 1 && i == 7 ? 2 : n);
    case 5: a = A(i); return a + sx16(pide16(c));
    case 6: return indice(c, A(i));
    default: switch (i) {
        case 0: return sx16(pide16(c)); case 1: return pide32(c); case 2: a = c->pc; return a + sx16(pide16(c)); default: a = c->pc; return indice(c, a); }
    }
}
INL uint32_t inm(struct mcpu *c, int z) { return z == L4 ? pide32(c) : z == W2 ? pide16(c) : pide16(c) & 255; }
INL uint32_t op_l(struct mcpu *c, uint32_t m, int z)             /* lee un operando; la direccion queda en c->ea, por si se escribe luego */
{
    m &= 63; if (m < 16) return c->r[m] & MK[z];
    if (m == 0x3C) return inm(c, z);
    c->ea = dir_de(c, m, NB[z]); return lz(c, c->ea, z);
}
INL void reg_e(struct mcpu *c, uint32_t i, int z, uint32_t v) { c->r[i] = z == L4 ? v : (c->r[i] & ~MK[z]) | (v & MK[z]); }
INL void op_v(struct mcpu *c, uint32_t m, int z, uint32_t v) { m &= 63; if (m < 16) reg_e(c, m, z, v); else ez(c, c->ea, z, v); }      /* de vuelta al mismo sitio */
INL void op_e(struct mcpu *c, uint32_t m, int z, uint32_t v) { m &= 63; if (m < 16) reg_e(c, m, z, v); else ez(c, dir_de(c, m, NB[z]), z, v); }
static void ilegal(struct mcpu *c) { c->r[0] = c->g.r[0]; for (int i = 0; i < 16; i++) c->r[i] = c->g.r[i]; exc(c, 4, 0, c->pc0); }
#define EXIGE(k) do { if (!vale(op, k)) { ilegal(c); return; } } while (0)
#define SUPERV() do { if (!c->s) { exc(c, 8, 0, c->pc0); return; } } while (0)

#include "mac_cpu_mmu.inc"
#include "mac_cpu_040.inc"
#include "mac_cpu_fpu.inc"

/* ---------------------------------------------------------------- 0xxx: inmediatos, bits, MOVEP, CAS, CMP2 y MOVES */
static void bits(struct mcpu *c, uint32_t op, uint32_t b, int estatico)
{
    int k = op >> 6 & 3; EXIGE(k ? DAT | ALT : DAT); if (!k && (op & 63) == 0x3C && estatico) { ilegal(c); return; }
    if (!(op & 0x38)) { uint32_t i = op & 7, m = 1u << (b & 31); c->nz = D(i) & m; if (k == 1) D(i) ^= m; else if (k == 2) D(i) &= ~m; else if (k == 3) D(i) |= m; c->cic += 2; return; }
    uint32_t v = op_l(c, op, B1), m = 1u << (b & 7); c->nz = v & m; if (k) op_v(c, op, B1, k == 1 ? v ^ m : k == 2 ? v & ~m : v | m);
}
static void cas2(struct mcpu *c, int z)
{
    uint32_t a = pide16(c), b = pide16(c), da = c->r[a >> 12], db = c->r[b >> 12], va = lz(c, da, z), vb = lz(c, db, z); compara(c, va, D(a & 7) & MK[z], z); if (!c->nz) compara(c, vb, D(b & 7) & MK[z], z);
    if (!c->nz) { ez(c, db, z, D(b >> 6 & 7)); ez(c, da, z, D(a >> 6 & 7)); } else if (!c->err) { reg_e(c, b & 7, z, vb); reg_e(c, a & 7, z, va); }
}
static void grupo0(struct mcpu *c, uint32_t op)
{
    if (op & 0x100) {
        if ((op & 0x38) == 8) {                                  /* MOVEP */
            uint32_t a = A(op & 7) + sx16(pide16(c)), i = op >> 9 & 7; int n = op & 0x40 ? 4 : 2;
            if (op & 0x80) for (int k = 0; k < n; k++) e8(c, a + (uint32_t)k * 2, D(i) >> (8 * (n - 1 - k)));
            else { uint32_t v = 0; for (int k = 0; k < n; k++) v = v << 8 | l8(c, a + (uint32_t)k * 2); reg_e(c, i, n == 4 ? L4 : W2, v); }
            return;
        }
        bits(c, op, D(op >> 9 & 7), 0); return;
    }
    uint32_t k = op >> 9 & 7; int z = op >> 6 & 3;
    if (k == 4) { bits(c, op, pide16(c), 1); return; }
    if (z == 3) {
        if (k < 3) {                                             /* CMP2 y CHK2 */
            EXIGE(CTR); int q = (int)k; uint32_t e = pide16(c), a = dir_de(c, op & 63, 0), lo = lz(c, a, q), hi = lz(c, a + NB[q], q), v = c->r[e >> 12];
            if (e & 0x8000) { if (q == B1) { lo = sx8(lo); hi = sx8(hi); } else if (q == W2) { lo = sx16(lo); hi = sx16(hi); } } else v &= MK[q];
            if (c->err) return;
            uint32_t s = e & 0x8000 ? 0 : SH[q]; int fuera = (hi - lo) << s < (v - lo) << s; c->nz = v != lo && v != hi; c->cf = (uint8_t)fuera; if (e & 0x800 && fuera) exc(c, 6, 2, c->pc); return;
        }
        if (k == 3) { ilegal(c); return; }                       /* CALLM y RTM: solo el 68020, y Apple no las uso */
        int q = (int)k - 5; if (op == 0x0CFC || op == 0x0EFC) { cas2(c, q); return; }
        EXIGE(MEM | ALT); uint32_t e = pide16(c), v = op_l(c, op, q); if (c->err) return;
        compara(c, v, D(e & 7) & MK[q], q); if (!c->nz) op_v(c, op, q, D(e >> 6 & 7)); else reg_e(c, e & 7, q, v);
        return;
    }
    if (k == 7) {                                                /* MOVES */
        EXIGE(MEM | ALT); SUPERV(); uint32_t e = pide16(c), a = dir_de(c, op & 63, NB[z]), i = e >> 12; if (e & 0x800) { lento_e(c, a, NB[z], c->r[i] & MK[z], c->dfc); return; }
        uint32_t v = lento_l(c, a, NB[z], c->sfc); if (c->err) return; if (i > 7) c->r[i] = z == B1 ? sx8(v) : z == W2 ? sx16(v) : v; else reg_e(c, i, z, v); return;
    }
    if ((op & 63) == 0x3C && (k == 0 || k == 1 || k == 5) && z < 2) {      /* a CCR y a SR */
        if (z) SUPERV();
        uint32_t v = pide16(c), s = z ? mcpu_sr(c) : ccr(c); s = k == 0 ? s | v : k == 1 ? s & v : s ^ v; if (z) mcpu_pon_sr(c, s); else pon_ccr(c, s); c->cic += 8; return;
    }
    if (k == 6) { EXIGE(DAT); if ((op & 63) == 0x3C) { ilegal(c); return; } } else EXIGE(DAT | ALT);
    uint32_t i = inm(c, z), v = op_l(c, op, z);
    switch (k) {
    case 0: v |= i; logica(c, v, z); break; case 1: v &= i; logica(c, v, z); break; case 2: v = resta(c, v, i, z); break;
    case 3: v = suma(c, v, i, z); break; case 5: v ^= i; logica(c, v, z); break; default: compara(c, v, i, z); return;
    }
    op_v(c, op, z, v);
}
/* ---------------------------------------------------------------- 4xxx */
static void movem(struct mcpu *c, uint32_t op)
{
    int z = op & 0x40 ? L4 : W2, carga = op >> 10 & 1; uint32_t k = pide16(c), md = op >> 3 & 7, i = op & 7, n = NB[z];
    if (!carga && md == 4) {
        uint32_t a = A(i); for (uint32_t j = 0; j < 16; j++) if (k >> j & 1) { a -= n; uint32_t v = c->r[15 - j]; if (15 - j == 8 + i) v -= n; ez(c, a, z, v); }      /* el 68020 guarda su propio registro ya restado */
        A(i) = a; return;
    }
    if (carga ? !(vale(op, CTR) || md == 3) : !vale(op, CTR | ALT)) { ilegal(c); return; }
    uint32_t a = md == 3 ? A(i) : dir_de(c, op & 63, 0);
    for (uint32_t j = 0; j < 16; j++) if (k >> j & 1) { if (carga) { uint32_t v = lz(c, a, z); if (c->err) return; c->r[j] = z == W2 ? sx16(v) : v; } else ez(c, a, z, c->r[j]); a += n; }
    if (md == 3) A(i) = a;
}
static void movec(struct mcpu *c, int al)
{
    SUPERV(); uint32_t e = pide16(c), *r = &c->r[e >> 12], v = *r, q = e & 0xFFF; c->cic += 4;
    if (c->modelo == 40) { if (movec4(c, q, r, al)) return; if (q == 0x802) { ilegal(c); return; } }
    if (al) switch (q) {
        case 0: c->sfc = v & 7; return; case 1: c->dfc = v & 7; return; case 2: c->cacr = v & (c->modelo == 20 ? 3u : 0x3313u); return; case 0x800: c->usp = v; return; case 0x801: c->vbr = v; return; case 0x802: c->caar = v; return;
        case 0x803: if (c->m) c->r[15] = v; else c->msp = v; return; case 0x804: if (!c->m) c->r[15] = v; else c->isp = v; return; default: break; }
    else switch (q) {
        case 0: *r = c->sfc; return; case 1: *r = c->dfc; return; case 2: *r = c->cacr; return; case 0x800: *r = c->usp; return; case 0x801: *r = c->vbr; return; case 0x802: *r = c->caar; return;
        case 0x803: *r = c->m ? c->r[15] : c->msp; return; case 0x804: *r = c->m ? c->isp : c->r[15]; return; default: break; }
    ilegal(c);
}
static void mul32(struct mcpu *c, uint32_t op)
{
    uint32_t e = pide16(c), l = e >> 12 & 7, h = e & 7, v = op_l(c, op, L4); if (c->err) return;
    uint64_t r = e & 0x800 ? (uint64_t)((int64_t)(int32_t)v * (int32_t)D(l)) : (uint64_t)v * D(l); c->cic += 40; c->cf = 0;
    if (e & 0x400) { D(h) = (uint32_t)(r >> 32); D(l) = (uint32_t)r; c->n = (uint32_t)(r >> 32); c->nz = r != 0; c->v = 0; }
    else { D(l) = (uint32_t)r; c->n = c->nz = (uint32_t)r; c->v = (e & 0x800 ? (int64_t)r != (int32_t)r : r >> 32 != 0) ? 1u << 31 : 0; }
}
static void div32(struct mcpu *c, uint32_t op)
{
    uint32_t e = pide16(c), q = e >> 12 & 7, h = e & 7, s = op_l(c, op, L4); if (c->err) return;
    c->cic += 76; c->cf = 0; if (!s) { exc(c, 5, 2, c->pc); return; }
    if (e & 0x800) {
        int64_t n = e & 0x400 ? (int64_t)((uint64_t)D(h) << 32 | D(q)) : (int32_t)D(q); int neg = (n < 0) ^ ((int32_t)s < 0); uint64_t u = n < 0 ? 0 - (uint64_t)n : (uint64_t)n; uint32_t d = (int32_t)s < 0 ? 0 - s : s;
        uint64_t co = u / d; uint32_t r = (uint32_t)(u % d); if (co > (neg ? 0x80000000ull : 0x7FFFFFFFull)) { c->v = 1u << 31; return; }
        uint32_t o = neg ? 0 - (uint32_t)co : (uint32_t)co; if (n < 0) r = 0 - r; D(h) = r; D(q) = o; c->n = c->nz = o; c->v = 0; return;
    }
    uint64_t n = e & 0x400 ? (uint64_t)D(h) << 32 | D(q) : D(q); if ((n >> 32) >= s) { c->v = 1u << 31; return; }
    uint32_t o = (uint32_t)(n / s); D(h) = (uint32_t)(n % s); D(q) = o; c->n = c->nz = o; c->v = 0;
}
static void grupo4(struct mcpu *c, uint32_t op)
{
    uint32_t i = op & 7; int z = op >> 6 & 3;
    if ((op & 0x1C0) == 0x1C0) {
        if ((op & 0xFF8) == 0x9C0) { D(i) = sx8(D(i)); logica(c, D(i), L4); return; }      /* EXTB.L */
        EXIGE(CTR); A(op >> 9 & 7) = dir_de(c, op & 63, 0); return;                        /* LEA */
    }
    if ((op & 0x140) == 0x100) {                                 /* CHK */
        EXIGE(DAT); int q = op & 0x80 ? W2 : L4; uint32_t lim = op_l(c, op, q), v = D(op >> 9 & 7) & MK[q]; int32_t a = (int32_t)(v << SH[q]), b = (int32_t)(lim << SH[q]); if (c->err) return;
        c->cic += 8; if (a < 0 || a > b) { c->n = a < 0 ? 1u << 31 : 0; c->nz = v; c->v = 0; c->cf = 0; exc(c, 6, 2, c->pc); } else { c->nz = v; c->v = 0; c->cf = 0; c->n = 0; }
        return;
    }
    switch (op >> 8 & 15) {
    case 0:                                                      /* NEGX, MOVE SR */
        EXIGE(DAT | ALT); if (z == 3) { SUPERV(); op_e(c, op, W2, mcpu_sr(c)); return; } { uint32_t v = op_l(c, op, z); op_v(c, op, z, restax(c, 0, v, z)); } return;
    case 2: EXIGE(DAT | ALT); if (z == 3) { op_e(c, op, W2, ccr(c)); return; } op_e(c, op, z, 0); logica(c, 0, z); return;      /* CLR, MOVE CCR */
    case 4: if (z == 3) { EXIGE(DAT); uint32_t v = op_l(c, op, W2); if (!c->err) pon_ccr(c, v); return; } EXIGE(DAT | ALT); { uint32_t v = op_l(c, op, z); op_v(c, op, z, resta(c, 0, v, z)); } return;
    case 6: if (z == 3) { EXIGE(DAT); SUPERV(); uint32_t v = op_l(c, op, W2); if (!c->err) mcpu_pon_sr(c, v); c->cic += 6; return; } EXIGE(DAT | ALT); { uint32_t v = ~op_l(c, op, z) & MK[z]; logica(c, v, z); op_v(c, op, z, v); } return;
    case 8:
        if (z == 0) { if ((op & 0x38) == 8) { uint32_t d = pide32(c), a = A(i); if (i == 7) a -= 4; mete32(c, a); A(i) = c->r[15]; c->r[15] += d; return; } EXIGE(DAT | ALT); uint32_t v = op_l(c, op, B1); op_v(c, op, B1, sbcd(c, 0, v)); return; }      /* LINK.L, NBCD */
        if (z == 1) { if (!(op & 0x38)) { D(i) = D(i) << 16 | D(i) >> 16; logica(c, D(i), L4); return; } if ((op & 0x38) == 8) { ilegal(c); return; } EXIGE(CTR); mete32(c, dir_de(c, op & 63, 0)); return; }      /* SWAP, BKPT, PEA */
        if (!(op & 0x38)) { uint32_t v = z == 2 ? sx8(D(i)) : sx16(D(i)); if (z == 2) { reg_e(c, i, W2, v); logica(c, v & 0xFFFF, W2); } else { D(i) = v; logica(c, v, L4); } return; }      /* EXT */
        movem(c, op); return;
    case 0xA:
        if (z == 3) { if (op == 0x4AFC) { ilegal(c); return; } if (op == 0x4AFB && c->gancho) { uint32_t q = pide16(c); if (!c->err && c->gancho(c->ctx, (uint16_t)q)) return; } EXIGE(DAT | ALT); uint32_t v = op_l(c, op, B1); logica(c, v, B1); op_v(c, op, B1, v | 0x80); return; }      /* TAS */
        if (!vale(op, DAT) && !((op & 0x38) == 8 && z)) { ilegal(c); return; }
        { uint32_t v = op_l(c, op, z); logica(c, v, z); } return;
    case 0xC: if (z < 2) { EXIGE(DAT); if (z == 0) mul32(c, op); else div32(c, op); return; } movem(c, op); return;
    case 0xE: break;
    default: ilegal(c); return;
    }
    if (z == 2) { EXIGE(CTR); uint32_t a = dir_de(c, op & 63, 0); mete32(c, c->pc); salta(c, a); c->cic += 2; return; }      /* JSR */
    if (z == 3) { EXIGE(CTR); salta(c, dir_de(c, op & 63, 0)); c->cic += 2; return; }                                       /* JMP */
    switch (op & 0xF8) {
    case 0x40: case 0x48: exc(c, 32 + (op & 15), 0, c->pc); return;                     /* TRAP */
    case 0x50: { uint32_t d = sx16(pide16(c)), a = A(i); if (i == 7) a -= 4; mete32(c, a); A(i) = c->r[15]; c->r[15] += d; return; }
    case 0x58: { uint32_t a = A(i), v = l32(c, a); if (c->err) return; c->r[15] = a + 4; A(i) = v; return; }
    case 0x60: SUPERV(); c->usp = A(i); return;
    case 0x68: SUPERV(); A(i) = c->usp; return;
    default: break;
    }
    switch (op) {
    case 0x4E70: SUPERV(); if (c->reset_ext) c->reset_ext(c->ctx); c->cic += 500; return;
    case 0x4E71: return;
    case 0x4E72: { SUPERV(); uint32_t v = pide16(c); if (c->err) return; mcpu_pon_sr(c, v); c->parado = 1; return; }
    case 0x4E73: SUPERV(); rte(c); c->cic += 16; return;
    case 0x4E74: { uint32_t d = sx16(pide16(c)), a = saca32(c); if (c->err) return; c->r[15] += d; salta(c, a); return; }
    case 0x4E75: { uint32_t a = saca32(c); if (!c->err) salta(c, a); c->cic += 4; return; }
    case 0x4E76: if (c->v >> 31) exc(c, 7, 2, c->pc); return;
    case 0x4E77: { uint32_t s = l16(c, c->r[15]), a = l32(c, c->r[15] + 2); if (c->err) return; c->r[15] += 6; pon_ccr(c, s); salta(c, a); return; }
    case 0x4E7A: movec(c, 0); return;
    case 0x4E7B: movec(c, 1); return;
    default: ilegal(c); return;
    }
}
/* ---------------------------------------------------------------- 5xxx a 9xxx, Bxxx a Dxxx */
static void grupo5(struct mcpu *c, uint32_t op)
{
    int z = op >> 6 & 3; uint32_t q = op >> 9 & 7, k = op >> 8 & 15; if (!q) q = 8;
    if (z == 3) {
        if ((op & 0x38) == 8) {                                  /* DBcc */
            uint32_t b = c->pc, d = sx16(pide16(c)); if (c->err || cond(c, k)) return;
            uint32_t v = (D(op & 7) - 1) & 0xFFFF; reg_e(c, op & 7, W2, v); if (v != 0xFFFF) { salta(c, b + d); c->cic += 4; } return;
        }
        if ((op & 63) >= 0x3A) {                                 /* TRAPcc */
            if ((op & 7) == 2) (void)pide16(c); else if ((op & 7) == 3) (void)pide32(c); else if ((op & 7) != 4) { ilegal(c); return; }
            if (!c->err && cond(c, k)) exc(c, 7, 2, c->pc);
            return;
        }
        EXIGE(DAT | ALT); op_e(c, op, B1, cond(c, k) ? 0xFF : 0); return;
    }
    if ((op & 0x38) == 8) { if (!z) { ilegal(c); return; } A(op & 7) += op & 0x100 ? 0 - q : q; return; }
    EXIGE(ALT); uint32_t v = op_l(c, op, z); op_v(c, op, z, op & 0x100 ? resta(c, v, q, z) : suma(c, v, q, z));
}
static void grupo6(struct mcpu *c, uint32_t op)
{
    uint32_t b = c->pc, d = sx8(op), k = op >> 8 & 15; if (!(op & 255)) d = sx16(pide16(c)); else if ((op & 255) == 255) d = pide32(c);
    if (c->err) return;
    if (k == 1) { mete32(c, c->pc); salta(c, b + d); c->cic += 4; return; }
    if (cond(c, k)) { salta(c, b + d); c->cic += 4; }
}
static void divw(struct mcpu *c, uint32_t op, int signo)
{
    EXIGE(DAT); uint32_t s = op_l(c, op, W2), *r = &D(op >> 9 & 7); if (c->err) return;
    c->cic += signo ? 54 : 42; c->cf = 0; if (!s) { exc(c, 5, 2, c->pc); return; }
    if (signo) { int32_t d = (int16_t)s, n = (int32_t)*r; if (n == INT32_MIN && d == -1) { c->v = 1u << 31; return; } int32_t q = n / d, m = n % d; if (q != (int16_t)q) { c->v = 1u << 31; return; } *r = (uint32_t)m << 16 | ((uint32_t)q & 0xFFFF); c->n = c->nz = (uint32_t)q << 16; c->v = 0; return; }
    uint32_t q = *r / s, m = *r % s; if (q >> 16) { c->v = 1u << 31; return; } *r = m << 16 | q; c->n = c->nz = q << 16; c->v = 0;
}
static void mulw(struct mcpu *c, uint32_t op, int signo) { EXIGE(DAT); uint32_t s = op_l(c, op, W2), *r = &D(op >> 9 & 7); if (c->err) return; *r = signo ? sx16(s) * sx16(*r) : s * (*r & 0xFFFF); logica(c, *r, L4); c->cic += 24; }
static void xmem(struct mcpu *c, uint32_t op, int z, uint32_t (*f)(struct mcpu *, uint32_t, uint32_t, int), uint32_t (*g)(struct mcpu *, uint32_t, uint32_t))      /* ADDX, SUBX, ABCD y SBCD */
{
    uint32_t x = op & 7, y = op >> 9 & 7; if (!(op & 8)) { uint32_t s = D(x) & MK[z], d = D(y) & MK[z]; reg_e(c, y, z, g ? g(c, d, s) : f(c, d, s, z)); if (g) c->cic += 2; return; }
    uint32_t s = lz(c, dir_de(c, 0x20 | x, NB[z]), z), a = dir_de(c, 0x20 | y, NB[z]), d = lz(c, a, z); if (c->err) return; ez(c, a, z, g ? g(c, d, s) : f(c, d, s, z));
}
static void empaqueta(struct mcpu *c, uint32_t op, int des)      /* PACK y UNPK */
{
    uint32_t aj = pide16(c), x = op & 7, y = op >> 9 & 7, v; if (!des) { if (op & 8) v = l16(c, dir_de(c, 0x20 | x, 2)); else v = D(x); v += aj; v = (v >> 4 & 0xF0) | (v & 15); if (op & 8) e8(c, dir_de(c, 0x20 | y, 1), v); else reg_e(c, y, B1, v); return; }
    v = op & 8 ? l8(c, dir_de(c, 0x20 | x, 1)) : D(x); v = (((v & 0xF0) << 4 | (v & 15)) + aj) & 0xFFFF; if (op & 8) e16(c, dir_de(c, 0x20 | y, 2), v); else reg_e(c, y, W2, v);
}
/* ---------------------------------------------------------------- Exxx: desplazar, rotar y campos de bits */
static uint32_t gira(struct mcpu *c, uint32_t v, uint32_t n, int z, int que, int izq)      /* que: 0 AS, 1 LS, 2 ROX, 3 RO */
{
    uint32_t b = (uint32_t)NB[z] * 8, r; uint64_t t = v & MK[z]; c->v = 0;
    if (que == 3) { uint32_t k = n % b; if (!n) c->cf = 0; r = (uint32_t)(k ? izq ? t << k | t >> (b - k) : t >> k | t << (b - k) : t) & MK[z]; if (n) c->cf = izq ? r & 1 : r >> (b - 1) & 1; }
    else if (que == 2) { uint32_t k = n % (b + 1); t |= (uint64_t)c->x << b; if (k) { t = izq ? t << k | t >> (b + 1 - k) : t >> k | t << (b + 1 - k); c->x = t >> b & 1; } c->cf = c->x; r = (uint32_t)t & MK[z]; }
    else if (!n) { c->cf = 0; r = (uint32_t)t; }
    else if (izq) { uint64_t u = t << n; c->cf = c->x = u >> b & 1; r = (uint32_t)u & MK[z]; if (!que) { if (n >= b) c->v = t ? 1u << 31 : 0; else { uint32_t k = MK[z] & ~(uint32_t)(((uint64_t)1 << (b - 1 - n)) - 1), w = (uint32_t)t & k; c->v = w && w != k ? 1u << 31 : 0; } } }
    else if (que) { c->cf = c->x = t >> (n - 1) & 1; r = (uint32_t)(t >> n); }
    else { int64_t s = (int64_t)(int32_t)((uint32_t)t << SH[z]) >> SH[z]; c->cf = c->x = s >> (n - 1) & 1; r = (uint32_t)(s >> n) & MK[z]; }
    c->n = c->nz = r << SH[z]; return r;
}
static void campo(struct mcpu *c, uint32_t op)
{
    uint32_t k = op >> 8 & 7, md = op >> 3 & 7; if (md && !vale(op, k == 0 || k == 1 || k == 3 || k == 5 ? CTR : CTR | ALT)) { ilegal(c); return; }
    uint32_t e = pide16(c), o = e & 0x800 ? D(e >> 6 & 7) : e >> 6 & 31, w = ((e & 0x20 ? D(e & 7) : e) - 1) & 31, i = e >> 12 & 7, v, m = 0xFFFFFFFFu << (31 - w), nb = 0, bit = o & 7, a = 0; uint64_t q = 0; w++; c->cic += 8;      /* v: el campo, pegado arriba */
    if (!md) { o &= 31; v = D(op & 7); if (o) v = v << o | v >> (32 - o); v &= m; }
    else { a = dir_de(c, op & 63, 0) + (uint32_t)((int32_t)o >> 3); nb = (bit + w + 7) / 8; for (uint32_t j = 0; j < nb; j++) q |= (uint64_t)l8(c, a + j) << (56 - 8 * j); if (c->err) return; v = (uint32_t)(q << bit >> 32) & m; }
    uint32_t nu = v; if (k != 7) { c->n = c->nz = v; c->v = 0; c->cf = 0; }
    switch (k) {
    case 0: return;
    case 1: D(i) = v >> (32 - w); return;
    case 3: D(i) = (uint32_t)((int32_t)v >> (32 - w)); return;
    case 5: { uint32_t j = 0; while (j < w && !(v << j >> 31)) j++; D(i) = o + j; return; }
    case 2: nu = ~v & m; break; case 4: nu = 0; break; case 6: nu = m; break;
    default: nu = D(i) << (32 - w); c->n = c->nz = nu; c->v = 0; c->cf = 0; break;
    }
    if (!md) { uint32_t t = o ? nu >> o | nu << (32 - o) : nu, mm = o ? m >> o | m << (32 - o) : m; D(op & 7) = (D(op & 7) & ~mm) | t; return; }
    q = (q & ~((uint64_t)m << 32 >> bit)) | (uint64_t)nu << 32 >> bit; for (uint32_t j = 0; j < nb; j++) e8(c, a + j, (uint32_t)(q >> (56 - 8 * j)) & 255);
}
static void grupoE(struct mcpu *c, uint32_t op)
{
    int z = op >> 6 & 3; if (z == 3) { if (op & 0x800) { campo(c, op); return; } EXIGE(MEM | ALT); uint32_t v = op_l(c, op, W2); op_v(c, op, W2, gira(c, v, 1, W2, op >> 9 & 3, op >> 8 & 1)); return; }
    uint32_t n = op >> 9 & 7; if (op & 0x20) n = D(n) & 63; else if (!n) n = 8;
    c->cic += 2; reg_e(c, op & 7, z, gira(c, D(op & 7), n, z, op >> 3 & 3, op >> 8 & 1));
}
/* ---------------------------------------------------------------- una instruccion */
static void ejecuta(struct mcpu *c)
{
    uint32_t op = pide16(c); if (c->err) return;
    c->ir = (uint16_t)op; uint32_t y = op >> 9 & 7; int z = op >> 6 & 3;
    switch (op >> 12) {
    case 0: grupo0(c, op); return;
    case 1: case 2: case 3: {                                    /* MOVE y MOVEA */
        z = op >> 12 == 1 ? B1 : op >> 12 == 3 ? W2 : L4; uint32_t d = (op >> 3 & 0x38) | y; if (!vale(op, 0) || (z == B1 && (op & 0x38) == 8) || (op & 63) > 0x3C || !vale(d, ALT) || (z == B1 && (d & 0x38) == 8)) { ilegal(c); return; }
        uint32_t v = op_l(c, op, z); if ((d & 0x38) == 8) { A(y) = z == W2 ? sx16(v) : v; return; }
        if (c->err) return;
        op_e(c, d, z, v); logica(c, v, z); return; }
    case 4: grupo4(c, op); return;
    case 5: grupo5(c, op); return;
    case 6: grupo6(c, op); return;
    case 7: if (op & 0x100) { ilegal(c); return; } D(y) = sx8(op); logica(c, D(y), L4); return;
    case 8:
        if (z == 3) { divw(c, op, op >> 8 & 1); return; }
        if ((op & 0x130) == 0x100) { if (!z) xmem(c, op, B1, 0, sbcd); else empaqueta(c, op, z == 2); return; }
        if (op & 0x100) { EXIGE(MEM | ALT); uint32_t v = op_l(c, op, z) | (D(y) & MK[z]); logica(c, v, z); op_v(c, op, z, v); return; }
        EXIGE(DAT); { uint32_t v = op_l(c, op, z) | (D(y) & MK[z]); logica(c, v, z); reg_e(c, y, z, v); } return;
    case 9: case 0xD: {
        int mas = op >> 12 == 0xD; if (z == 3) { if ((op & 63) > 0x3C) { ilegal(c); return; } int q = op & 0x100 ? L4 : W2; uint32_t v = op_l(c, op, q); if (q == W2) v = sx16(v); A(y) += mas ? v : 0 - v; return; }
        if ((op & 0x130) == 0x100) { xmem(c, op, z, mas ? sumax : restax, 0); return; }
        if (op & 0x100) { EXIGE(MEM | ALT); uint32_t v = op_l(c, op, z), d = D(y) & MK[z]; op_v(c, op, z, mas ? suma(c, v, d, z) : resta(c, v, d, z)); return; }
        if ((op & 63) > 0x3C || (!z && (op & 0x38) == 8)) { ilegal(c); return; }
        uint32_t v = op_l(c, op, z), d = D(y) & MK[z]; reg_e(c, y, z, mas ? suma(c, d, v, z) : resta(c, d, v, z)); return; }
    case 0xA: c->trap[c->i_tr] = (uint16_t)op; c->i_tr = (uint8_t)((c->i_tr + 1) % 48); exc(c, 10, 0, c->pc0); return;
    case 0xB:
        if ((op & 63) > 0x3C && !(op & 0x100 && z != 3)) { ilegal(c); return; }
        if (z == 3) { int q = op & 0x100 ? L4 : W2; uint32_t v = op_l(c, op, q); compara(c, A(y), q == W2 ? sx16(v) : v, L4); return; }
        if (op & 0x100) {
            if ((op & 0x38) == 8) { uint32_t s = lz(c, dir_de(c, 0x18 | (op & 7), NB[z]), z), d = lz(c, dir_de(c, 0x18 | y, NB[z]), z); compara(c, d, s, z); return; }
            EXIGE(DAT | ALT); uint32_t v = op_l(c, op, z) ^ (D(y) & MK[z]); logica(c, v, z); op_v(c, op, z, v); return;
        }
        if (!z && (op & 0x38) == 8) { ilegal(c); return; }
        compara(c, D(y) & MK[z], op_l(c, op, z), z); return;
    case 0xC:
        if (z == 3) { mulw(c, op, op >> 8 & 1); return; }
        if ((op & 0x1F0) == 0x100) { xmem(c, op, B1, 0, abcd); return; }
        if ((op & 0x130) == 0x100) { uint32_t i = op >> 3 & 31, a = i == 8 ? y : i == 9 ? 8 + y : i == 17 ? y : 99, b = i == 8 ? op & 7 : 8 + (op & 7), t; if (a == 99) { ilegal(c); return; } t = c->r[a]; c->r[a] = c->r[b]; c->r[b] = t; return; }      /* EXG */
        if (op & 0x100) { EXIGE(MEM | ALT); uint32_t v = op_l(c, op, z) & D(y); logica(c, v, z); op_v(c, op, z, v); return; }
        EXIGE(DAT); { uint32_t v = op_l(c, op, z) & D(y) & MK[z]; logica(c, v, z); reg_e(c, y, z, v); } return;
    case 0xE: grupoE(c, op); return;
    default:
        if (y == 1 && c->con_fpu) { fpu(c, op); return; }
        if (c->modelo == 40) { if (y == 1) sin_fpu(c, op); else if (y == 2 || y == 3) grupoF4(c, op); else exc(c, 11, 0, c->pc0); return; }
        if (y == 0 && c->modelo == 30) { mmu(c, op); return; }
        exc(c, 11, 0, c->pc0); return;
    }
}
void mcpu_corre(struct mcpu *c, int32_t ciclos)
{
    c->queda = ciclos; c->hechos = 0;
    while (c->queda > 0) {
        if (c->doble_fallo) { c->queda = 0; return; }
        c->cic = 2; if (c->ipl > c->ipm || c->ipl == 7) { c->pc0 = c->pc; interrumpe(c, c->ipl); if (c->err) { c->doble_fallo = 1; c->err = 0; } if (c->ipl == 7) c->ipl = 0; }
        if (c->parado) { c->queda = 0; return; }
        for (int i = 0; i < 16; i++) c->g.r[i] = c->r[i];
        c->g.n = c->n; c->g.nz = c->nz; c->g.v = c->v; c->g.cf = c->cf; c->g.x = c->x; c->g.s = c->s; c->g.m = c->m; c->g.t = c->t; c->g.ipm = c->ipm; c->g.sp[0] = c->usp; c->g.sp[1] = c->msp; c->g.sp[2] = c->isp; c->pc0 = c->pc; int t = c->t;
        ejecuta(c); if (c->err) atiende_fallo(c); else if (t & 2) { exc(c, 9, 2, c->pc); if (c->err) atiende_fallo(c); }
        c->queda -= c->cic; c->hechos += c->cic;
    }
}
void mcpu_reinicia(struct mcpu *c)
{
    mcpu_vacia(c); c->s = 1; c->m = 0; c->t = 0; c->ipm = 7; c->parado = c->doble_fallo = c->err = 0; c->vbr = 0; c->cacr = 0; c->tc = 0; c->tt[0] = c->tt[1] = 0; c->mmusr = 0; c->tc4 = c->mmusr4 = 0; c->itt[0] = c->itt[1] = c->dtt[0] = c->dtt[1] = 0; c->fpcr = c->fpsr = 0; c->fp_pend = 0; c->fpu_nula = 1;
    for (int i = 0; i < 8; i++) { c->fp[i].se = 0x7FFF; c->fp[i].m = 0xFFFFFFFFFFFFFFFFull; }
    c->r[15] = l32(c, 0); c->isp = c->r[15]; c->pc = l32(c, 4); if (c->err) { c->doble_fallo = 1; c->err = 0; }
}
