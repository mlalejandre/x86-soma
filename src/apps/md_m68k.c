/* SOMA_372_MEGADRIVE: ver md_m68k.h */
#include "md_m68k.h"

#define FC 0x0001u
#define FV 0x0002u
#define FZ 0x0004u
#define FN 0x0008u
#define FX 0x0010u
#define SR_S 0x2000u
#define SR_T 0x8000u

static const uint32_t MASK[3] = { 0xFFu, 0xFFFFu, 0xFFFFFFFFu };
static const uint32_t MSB[3] = { 0x80u, 0x8000u, 0x80000000u };
static const int BYTES[3] = { 1, 2, 4 };

/* ---------------------------------------------------------------- memoria (con el error de direccion del 68000) */
static int g_err;                 /* error de direccion en la instruccion en curso */
static uint32_t g_err_dir; static int g_err_esc, g_err_ins;
static void fallo(uint32_t dir, int esc, int ins) { if (!g_err) { g_err = 1; g_err_dir = dir; g_err_esc = esc; g_err_ins = ins; } }
static struct m68k *g_bcpu; static int g_bus;      /* SOMA_1251_LISA */
void m68k_con_bus(struct m68k *c) { g_bcpu = c; g_bus = 0; }
void m68k_fallo_bus(int si) { g_bus = si; }
static uint32_t bus(struct m68k *c, uint32_t a, int esc, int ins, uint32_t v) { if (__builtin_expect(g_bus, 0) && c == g_bcpu) { g_bus = 0; fallo(a, esc, ins); g_err = 2; return 0; } return v; }
static uint32_t lee8(struct m68k *c, uint32_t a) { if (g_err) return 0; return bus(c, a, 0, 0, c->lee8(c->ctx, a & 0xFFFFFF)); }
static uint32_t lee16(struct m68k *c, uint32_t a) { if (g_err) return 0; if (a & 1) { fallo(a, 0, 0); return 0; } return bus(c, a, 0, 0, c->lee16(c->ctx, a & 0xFFFFFF)); }
static uint32_t lee32(struct m68k *c, uint32_t a) { uint32_t h = lee16(c, a); return h << 16 | lee16(c, a + 2); }
static void esc8(struct m68k *c, uint32_t a, uint32_t v) { if (g_err) return; c->esc8(c->ctx, a & 0xFFFFFF, (uint8_t)v); bus(c, a, 1, 0, 0); }
static void esc16(struct m68k *c, uint32_t a, uint32_t v) { if (g_err) return; if (a & 1) { fallo(a, 1, 0); return; } c->esc16(c->ctx, a & 0xFFFFFF, (uint16_t)v); bus(c, a, 1, 0, 0); }
static void esc32(struct m68k *c, uint32_t a, uint32_t v) { if (g_err) return; if (a & 1) { fallo(a, 1, 0); return; } c->esc16(c->ctx, a & 0xFFFFFF, (uint16_t)(v >> 16)); bus(c, a, 1, 0, 0); if (g_err) return; c->esc16(c->ctx, (a + 2) & 0xFFFFFF, (uint16_t)v); bus(c, a + 2, 1, 0, 0); }
static uint32_t lee(struct m68k *c, uint32_t a, int sz) { return sz == 0 ? lee8(c, a) : sz == 1 ? lee16(c, a) : lee32(c, a); }
static void esc(struct m68k *c, uint32_t a, int sz, uint32_t v) { if (sz == 0) esc8(c, a, v); else if (sz == 1) esc16(c, a, v); else esc32(c, a, v); }
static uint32_t pide16(struct m68k *c) { if (c->pc & 1) { fallo(c->pc, 0, 1); return 0; } uint32_t v = g_err ? 0 : bus(c, c->pc, 0, 1, c->lee16(c->ctx, c->pc & 0xFFFFFF)); c->pc += 2; return v; }
static uint32_t pide32(struct m68k *c) { uint32_t h = pide16(c); return h << 16 | pide16(c); }
static void mete16(struct m68k *c, uint32_t v) { c->a[7] -= 2; esc16(c, c->a[7], v); }
static void mete32(struct m68k *c, uint32_t v) { c->a[7] -= 4; esc32(c, c->a[7], v); }
static uint32_t saca16(struct m68k *c) { uint32_t v = lee16(c, c->a[7]); c->a[7] += 2; return v; }
static uint32_t saca32(struct m68k *c) { uint32_t v = lee32(c, c->a[7]); c->a[7] += 4; return v; }
static uint32_t sx8(uint32_t v) { return (uint32_t)(int32_t)(int8_t)v; }
static uint32_t sx16(uint32_t v) { return (uint32_t)(int32_t)(int16_t)v; }

void m68k_pon_sr(struct m68k *c, uint16_t sr)
{
    sr &= 0xA71F;
    if ((sr ^ c->sr) & SR_S) { uint32_t t = c->a[7]; c->a[7] = c->osp; c->osp = t; }
    c->sr = sr;
}
static int cond(const struct m68k *c, int cc)
{
    uint16_t s = c->sr; int C = s & FC, V = (s & FV) != 0, Z = s & FZ, N = (s & FN) != 0;
    switch (cc) {
    case 0: return 1; case 1: return 0; case 2: return !C && !Z; case 3: return C || Z; case 4: return !C; case 5: return C != 0;
    case 6: return !Z; case 7: return Z != 0; case 8: return !V; case 9: return V; case 10: return !N; case 11: return N;
    case 12: return N == V; case 13: return N != V; case 14: return !Z && N == V; default: return Z || N != V;
    }
}
static void nz(struct m68k *c, uint32_t v, int sz) { c->sr = (uint16_t)((c->sr & ~(FN | FZ | FV | FC)) | ((v & MSB[sz]) ? FN : 0) | ((v & MASK[sz]) ? 0 : FZ)); }
static uint32_t suma(struct m68k *c, uint32_t d, uint32_t s, uint32_t x, int sz, int extendida)
{
    uint32_t m = MASK[sz], r = (d + s + x) & m;
    uint64_t lr = (uint64_t)(d & m) + (s & m) + x;
    int carry = (lr >> (sz == 0 ? 8 : sz == 1 ? 16 : 32)) & 1;
    int v = ((s ^ r) & (d ^ r) & MSB[sz]) != 0;
    uint16_t f = c->sr & ~(FX | FN | FV | FC);
    if (!extendida) f &= ~FZ;
    f |= (carry ? FC | FX : 0) | (v ? FV : 0) | ((r & MSB[sz]) ? FN : 0);
    if (extendida) { if (r) f &= ~FZ; } else if (!r) f |= FZ;
    c->sr = f;
    return r;
}
static uint32_t resta(struct m68k *c, uint32_t d, uint32_t s, uint32_t x, int sz, int extendida, int cmp)
{
    uint32_t m = MASK[sz], r = (d - s - x) & m;
    int borrow = (uint64_t)(s & m) + x > (d & m);
    int v = ((s ^ d) & (r ^ d) & MSB[sz]) != 0;
    uint16_t f = c->sr & ~(FN | FV | FC | (cmp ? 0 : FX));
    if (!extendida) f &= ~FZ;
    f |= (borrow ? FC | (cmp ? 0 : FX) : 0) | (v ? FV : 0) | ((r & MSB[sz]) ? FN : 0);
    if (extendida) { if (r) f &= ~FZ; } else if (!r) f |= FZ;
    c->sr = f;
    return r;
}

/* ---------------------------------------------------------------- modos de direccionamiento */
enum { EA_D, EA_A, EA_M, EA_I };
struct ea { int t, r; uint32_t a, v; };
static uint32_t indice(struct m68k *c, uint32_t base)
{
    uint32_t ext = pide16(c);
    uint32_t x = (ext & 0x8000) ? c->a[(ext >> 12) & 7] : c->d[(ext >> 12) & 7];
    if (!(ext & 0x0800)) x = sx16(x);
    return base + x + sx8(ext);
}
/* calcula la direccion (y mueve An en (An)+ y -(An)); devuelve los ciclos del calculo */
static int ea_dec(struct m68k *c, int modo, int reg, int sz, struct ea *e)
{
    int l = sz == 2;
    e->r = reg; e->t = EA_M;
    switch (modo) {
    case 0: e->t = EA_D; return 0;
    case 1: e->t = EA_A; return 0;
    case 2: e->a = c->a[reg]; return l ? 8 : 4;
    case 3: e->a = c->a[reg]; c->a[reg] += (reg == 7 && sz == 0) ? 2 : BYTES[sz]; return l ? 8 : 4;
    case 4: c->a[reg] -= (reg == 7 && sz == 0) ? 2 : BYTES[sz]; e->a = c->a[reg]; return l ? 10 : 6;
    case 5: e->a = c->a[reg] + sx16(pide16(c)); return l ? 12 : 8;
    case 6: e->a = indice(c, c->a[reg]); return l ? 14 : 10;
    default:
        switch (reg) {
        case 0: e->a = sx16(pide16(c)); return l ? 12 : 8;
        case 1: e->a = pide32(c); return l ? 16 : 12;
        case 2: { uint32_t b = c->pc; e->a = b + sx16(pide16(c)); return l ? 12 : 8; }
        case 3: { uint32_t b = c->pc; e->a = indice(c, b); return l ? 14 : 10; }
        case 4: e->t = EA_I; e->v = sz == 2 ? pide32(c) : sz == 1 ? pide16(c) : (pide16(c) & 0xFF); return l ? 8 : 4;
        default: e->t = -1; return 0;
        }
    }
}
/* SOMA_896_DECO_ORIGEN: las etiquetas de lo que se lee y se escribe (solo si c->ti) */
static void ti_de_lee(struct m68k *c, const struct ea *e, int sz)
{
    int n = BYTES[sz];
    for (int i = 0; i < n; i++) {
        switch (e->t) {
        case EA_D: c->ti_lee[i] = c->ti[e->r * 4 + (n - 1 - i)]; break;
        case EA_A: c->ti_lee[i] = c->ti[(8 + e->r) * 4 + (n - 1 - i)]; break;
        case EA_M: c->ti_lee[i] = c->ti_mem ? c->ti_mem(c->ctx, e->a + (uint32_t)i) : 0; break;
        default: c->ti_lee[i] = 0; break;
        }
    }
}
static void ti_de_esc(struct m68k *c, const struct ea *e, int sz)
{
    int n = BYTES[sz];
    switch (e->t) {
    case EA_D: for (int i = 0; i < n; i++) c->ti[e->r * 4 + (n - 1 - i)] = c->ti_lee[i]; break;
    case EA_A: for (int j = 0; j < 4; j++) c->ti[(8 + e->r) * 4 + j] = j < n ? c->ti_lee[n - 1 - j] : c->ti_lee[0]; break;
    case EA_M: if (c->ti_esc) c->ti_esc(c->ctx, e->a, n, c->ti_lee); break;
    default: break;
    }
}
static uint32_t ea_lee(struct m68k *c, const struct ea *e, int sz)
{
    if (c->ti) ti_de_lee(c, e, sz);
    switch (e->t) {
    case EA_D: return c->d[e->r] & MASK[sz];
    case EA_A: return c->a[e->r] & MASK[sz];
    case EA_I: return e->v & MASK[sz];
    default: return lee(c, e->a, sz);
    }
}
static void ea_esc(struct m68k *c, const struct ea *e, int sz, uint32_t v)
{
    if (c->ti) ti_de_esc(c, e, sz);
    switch (e->t) {
    case EA_D: c->d[e->r] = (c->d[e->r] & ~MASK[sz]) | (v & MASK[sz]); return;
    case EA_A: c->a[e->r] = v; return;
    case EA_M: esc(c, e->a, sz, v); return;
    default: return;
    }
}
/* tiempo de los saltos y LEA/PEA por modo de control */
static int t_ctrl(int modo, int reg, const int tabla[7])
{
    if (modo == 2) return tabla[0];
    if (modo == 5) return tabla[1];
    if (modo == 6) return tabla[2];
    if (modo == 7 && reg <= 3) return tabla[3 + reg];
    return tabla[0];
}

/* ---------------------------------------------------------------- excepciones */
static int excepcion(struct m68k *c, int vec, uint32_t pc)
{
    uint16_t viejo = c->sr;
    m68k_pon_sr(c, (uint16_t)((c->sr | SR_S) & ~SR_T));
    mete32(c, pc); mete16(c, viejo);
    c->pc = lee32(c, (uint32_t)vec * 4);
    return 0;
}
static int ilegal(struct m68k *c, uint32_t pc_ins, int vec) { excepcion(c, vec, pc_ins); return 34; }
static int privilegio(struct m68k *c, uint32_t pc_ins) { excepcion(c, 8, pc_ins); return 34; }

void m68k_reinicia(struct m68k *c)
{
    g_err = 0;
    c->sr = 0x2700; c->parado = 0; c->doble_fallo = 0; c->ipl = 0;
    c->a[7] = (uint32_t)c->lee16(c->ctx, 0) << 16 | c->lee16(c->ctx, 2);   /* SOMA_571_FUZZ_ARCHIVOS: sin desplazar un int */
    c->pc = (uint32_t)c->lee16(c->ctx, 4) << 16 | c->lee16(c->ctx, 6);
    c->osp = 0;
}

/* ---------------------------------------------------------------- tiempos de la division (Jorge Cwik) */
static int t_divu(uint32_t dvd, uint32_t dvs)
{
    if ((dvd >> 16) >= dvs) return 10;
    uint32_t mc = 38, h = dvs << 16;
    for (int i = 0; i < 15; i++) {
        uint32_t t = dvd; dvd <<= 1;
        if ((int32_t)t < 0) dvd -= h;
        else { mc += 2; if (dvd >= h) { dvd -= h; mc--; } }
    }
    return (int)mc * 2;
}
static int t_divs(int32_t dvd, int16_t dvs)
{
    int mc = 6;
    if (dvd < 0) mc++;
    uint32_t ad = dvd < 0 ? (uint32_t)-dvd : (uint32_t)dvd, as = dvs < 0 ? (uint32_t)-dvs : (uint32_t)dvs;
    if ((ad >> 16) >= as) return (mc + 2) * 2;
    {   uint32_t q = ad / as; int neg = (dvd < 0) != (dvs < 0);
        if (q > (neg ? 32768u : 32767u)) return (mc + 2) * 2; }
    mc += 55;
    if (dvs >= 0) { if (dvd >= 0) mc--; else mc++; }
    uint32_t aq = ad / as;
    for (int i = 0; i < 15; i++) { if ((int16_t)aq >= 0) mc++; aq <<= 1; }
    return mc * 2;
}

/* ---------------------------------------------------------------- BCD */
static uint32_t abcd(struct m68k *c, uint32_t d, uint32_t s)
{
    int x = (c->sr & FX) ? 1 : 0;
    int sin = (int)(d + s) + x;
    int r = (int)(d & 0xF) + (int)(s & 0xF) + x;
    r += (int)(d & 0xF0) + (int)(s & 0xF0) + (((9 - r) >> 4) & 0x06);
    r += ((0x9F - r) >> 4) & 0x60;
    uint16_t f = c->sr & ~(FX | FC | FN | FV);
    if (r & ~0xFF) f |= FX | FC;
    if (r & 0x80) f |= FN;
    if (~sin & r & 0x80) f |= FV;
    if (r & 0xFF) f &= ~FZ;
    c->sr = f;
    return (uint32_t)r & 0xFF;
}
static uint32_t sbcd(struct m68k *c, uint32_t d, uint32_t s)
{
    uint32_t x = (c->sr & FX) ? 1 : 0;
    uint32_t sin = (d - s - x) & 0x1FF;
    uint32_t bajo = (d & 0xF) - (s & 0xF) - x;
    uint32_t r = sin;
    if (bajo & 0x10) r -= 6;
    int carry = (sin & 0x100) != 0;
    if (carry) r -= 0x60;
    int c2 = (r & 0x100) != 0 || carry;
    (void)c2;
    uint16_t f = c->sr & ~(FX | FC | FN | FV);
    if (carry || ((bajo & 0x10) && sin < 6)) f |= FX | FC;
    if (r & 0x80) f |= FN;
    if (sin & ~r & 0x80) f |= FV;
    if (r & 0xFF) f &= ~FZ;
    c->sr = f;
    return r & 0xFF;
}

/* ---------------------------------------------------------------- desplazamientos */
static uint32_t desplaza(struct m68k *c, int tipo, int izq, uint32_t v, int n, int sz)
{
    uint32_t m = MASK[sz], msb = MSB[sz]; int bits = BYTES[sz] * 8;
    v &= m;
    uint16_t f = c->sr & ~(FN | FZ | FV | FC);
    int carry = 0, ov = 0;
    if (n == 0) {
        if (tipo == 2) carry = (c->sr & FX) != 0;     /* ROXd con 0: C = X */
        f |= carry ? FC : 0;
    } else {
        switch (tipo) {
        case 0:                                        /* AS */
            if (izq) {
                for (int i = 0; i < n; i++) { carry = (v & msb) != 0; uint32_t nv = (v << 1) & m; if ((nv ^ v) & msb) ov = 1; v = nv; }
            } else {
                for (int i = 0; i < n; i++) { carry = v & 1; v = (v >> 1) | (v & msb); }
                if (n > bits) carry = 0;                       /* como en las pruebas de referencia */
            }
            f = (uint16_t)((f & ~FX) | (carry ? FX | FC : 0));
            if (ov) f |= FV;
            break;
        case 1:                                        /* LS */
            for (int i = 0; i < n; i++) { if (izq) { carry = (v & msb) != 0; v = (v << 1) & m; } else { carry = v & 1; v >>= 1; } }
            f = (uint16_t)((f & ~FX) | (carry ? FX | FC : 0));
            break;
        case 2: {                                      /* ROX */
            int x = (c->sr & FX) != 0;
            for (int i = 0; i < n; i++) {
                if (izq) { carry = (v & msb) != 0; v = ((v << 1) | (uint32_t)x) & m; }
                else { carry = v & 1; v = (v >> 1) | (x ? msb : 0); }
                x = carry;
            }
            f = (uint16_t)((f & ~FX) | (x ? FX | FC : 0));
            break; }
        default:                                       /* RO */
            for (int i = 0; i < n; i++) {
                if (izq) { carry = (v & msb) != 0; v = ((v << 1) | (uint32_t)carry) & m; }
                else { carry = v & 1; v = (v >> 1) | (carry ? msb : 0); }
            }
            if (carry) f |= FC;
            break;
        }
        (void)bits;
    }
    if (v & msb) f |= FN;
    if (!(v & m)) f |= FZ;
    c->sr = f;
    return v;
}

/* ---------------------------------------------------------------- una instruccion */
static int ejecuta(struct m68k *c)
{
    uint32_t pc0 = c->pc;
    uint32_t op = pide16(c);
    c->ir = (uint16_t)op;
    if (g_err) return 0;
    int linea = (int)(op >> 12), rx = (int)(op >> 9) & 7, ry = (int)op & 7, modo = (int)(op >> 3) & 7, sz = (int)(op >> 6) & 3;
    struct ea e, e2; uint32_t s, d, r; int t;
    int sup = (c->sr & SR_S) != 0;
    switch (linea) {
    /* ============================================================ 0: inmediatos, bits, MOVEP */
    case 0x0:
        if (op & 0x0100) {
            if (modo == 1) {                                         /* MOVEP */
                uint32_t a = c->a[ry] + sx16(pide16(c));
                int larga = (op >> 6) & 1, a_mem = (op >> 7) & 1;
                if (a_mem) {
                    uint32_t v = c->d[rx];
                    if (larga) { esc8(c, a, v >> 24); esc8(c, a + 2, v >> 16); esc8(c, a + 4, v >> 8); esc8(c, a + 6, v); }
                    else { esc8(c, a, v >> 8); esc8(c, a + 2, v); }
                } else {
                    if (larga) c->d[rx] = lee8(c, a) << 24 | lee8(c, a + 2) << 16 | lee8(c, a + 4) << 8 | lee8(c, a + 6);
                    else c->d[rx] = (c->d[rx] & 0xFFFF0000u) | lee8(c, a) << 8 | lee8(c, a + 2);
                }
                return larga ? 24 : 16;
            }
            /* bits con Dn */
            uint32_t bit = c->d[rx];
            int tipo = sz;
            if (modo == 0) {
                bit &= 31; uint32_t v = c->d[ry];
                c->sr = (uint16_t)((c->sr & ~FZ) | ((v >> bit) & 1 ? 0 : FZ));
                if (tipo == 1) v ^= 1u << bit; else if (tipo == 2) v &= ~(1u << bit); else if (tipo == 3) v |= 1u << bit;
                c->d[ry] = v;
                return tipo == 0 ? 6 : tipo == 2 ? (bit < 16 ? 8 : 10) : (bit < 16 ? 6 : 8);
            }
            t = ea_dec(c, modo, ry, 0, &e); bit &= 7;
            if (e.t == EA_I && tipo != 0) return ilegal(c, pc0, 4);
            uint32_t v = ea_lee(c, &e, 0);
            c->sr = (uint16_t)((c->sr & ~FZ) | ((v >> bit) & 1 ? 0 : FZ));
            if (tipo == 0) return 4 + t + (e.t == EA_I ? 2 : 0);
            if (tipo == 1) v ^= 1u << bit; else if (tipo == 2) v &= ~(1u << bit); else v |= 1u << bit;
            ea_esc(c, &e, 0, v);
            return 8 + t;
        }
        if (rx == 4) {                                               /* bits con #inmediato */
            uint32_t bit = pide16(c) & 0xFF;
            int tipo = sz;
            if (modo == 0) {
                bit &= 31; uint32_t v = c->d[ry];
                c->sr = (uint16_t)((c->sr & ~FZ) | ((v >> bit) & 1 ? 0 : FZ));
                if (tipo == 1) v ^= 1u << bit; else if (tipo == 2) v &= ~(1u << bit); else if (tipo == 3) v |= 1u << bit;
                c->d[ry] = v;
                return tipo == 0 ? 10 : tipo == 2 ? (bit < 16 ? 12 : 14) : (bit < 16 ? 10 : 12);
            }
            t = ea_dec(c, modo, ry, 0, &e); bit &= 7;
            uint32_t v = ea_lee(c, &e, 0);
            c->sr = (uint16_t)((c->sr & ~FZ) | ((v >> bit) & 1 ? 0 : FZ));
            if (tipo == 0) return 8 + t;
            if (tipo == 1) v ^= 1u << bit; else if (tipo == 2) v &= ~(1u << bit); else v |= 1u << bit;
            ea_esc(c, &e, 0, v);
            return 12 + t;
        }
        if (sz == 3) return ilegal(c, pc0, 4);
        if (modo == 7 && ry == 4 && (rx == 0 || rx == 1 || rx == 5)) {   /* a CCR (sz 0) o a SR (sz 1) */
            uint32_t im = pide16(c);
            if (sz == 1 && !sup) { c->pc = pc0; return privilegio(c, pc0); }
            uint32_t viejo = sz == 0 ? (c->sr & 0xFF) : c->sr;
            uint32_t nv = rx == 0 ? (viejo | im) : rx == 1 ? (viejo & im) : (viejo ^ im);
            if (sz == 0) c->sr = (uint16_t)((c->sr & 0xFF00) | (nv & 0x1F)); else m68k_pon_sr(c, (uint16_t)nv);
            return 20;
        }
        {
            uint32_t im = sz == 2 ? pide32(c) : sz == 1 ? pide16(c) : (pide16(c) & 0xFF);
            t = ea_dec(c, modo, ry, sz, &e);
            d = ea_lee(c, &e, sz);
            int reg = modo == 0, l = sz == 2;
            switch (rx) {
            case 0: r = d | im; nz(c, r, sz); ea_esc(c, &e, sz, r); return reg ? (l ? 16 : 8) : (l ? 20 : 12) + t;
            case 1: r = d & im; nz(c, r, sz); ea_esc(c, &e, sz, r); return reg ? (l ? 16 : 8) : (l ? 20 : 12) + t;
            case 2: r = resta(c, d, im, 0, sz, 0, 0); ea_esc(c, &e, sz, r); return reg ? (l ? 16 : 8) : (l ? 20 : 12) + t;
            case 3: r = suma(c, d, im, 0, sz, 0); ea_esc(c, &e, sz, r); return reg ? (l ? 16 : 8) : (l ? 20 : 12) + t;
            case 5: r = d ^ im; nz(c, r, sz); ea_esc(c, &e, sz, r); return reg ? (l ? 16 : 8) : (l ? 20 : 12) + t;
            case 6: resta(c, d, im, 0, sz, 0, 1); return reg ? (l ? 14 : 8) : (l ? 12 : 8) + t;
            default: return ilegal(c, pc0, 4);
            }
        }
    /* ============================================================ 1-3: MOVE */
    case 0x1: case 0x2: case 0x3: {
        int msz = linea == 1 ? 0 : linea == 3 ? 1 : 2;
        int dmodo = (int)(op >> 6) & 7;
        t = ea_dec(c, modo, ry, msz, &e);
        s = ea_lee(c, &e, msz);
        if (dmodo == 1) {                                            /* MOVEA */
            c->a[rx] = msz == 1 ? sx16(s) : s;
            return 4 + t;
        }
        int t2;
        if (dmodo == 4) {                                            /* -(An): se decrementa al escribir (4/8, no 6/10) */
            c->a[rx] -= (rx == 7 && msz == 0) ? 2 : BYTES[msz]; e2.t = EA_M; e2.r = rx; e2.a = c->a[rx]; t2 = msz == 2 ? 8 : 4;
        } else t2 = ea_dec(c, dmodo, rx, msz, &e2);
        nz(c, s, msz);
        ea_esc(c, &e2, msz, s);
        return 4 + t + t2;
    }
    /* ============================================================ 4: varias */
    case 0x4:
        if (op == 0x4AFC) return ilegal(c, pc0, 4);
        if ((op & 0xFFC0) == 0x40C0) {                               /* MOVE from SR */
            t = ea_dec(c, modo, ry, 1, &e);
            if (e.t == EA_M) (void)ea_lee(c, &e, 1);
            ea_esc(c, &e, 1, c->sr);
            return modo == 0 ? 6 : 8 + t;
        }
        if ((op & 0xFFC0) == 0x44C0) {                               /* MOVE to CCR */
            t = ea_dec(c, modo, ry, 1, &e); s = ea_lee(c, &e, 1);
            c->sr = (uint16_t)((c->sr & 0xFF00) | (s & 0x1F));
            return 12 + t;
        }
        if ((op & 0xFFC0) == 0x46C0) {                               /* MOVE to SR */
            if (!sup) { c->pc = pc0; return privilegio(c, pc0); }
            t = ea_dec(c, modo, ry, 1, &e); s = ea_lee(c, &e, 1);
            m68k_pon_sr(c, (uint16_t)s);
            return 12 + t;
        }
        if ((op & 0xF100) == 0x4000 && sz != 3 && (op & 0x0E00) <= 0x0600) {   /* NEGX CLR NEG NOT */
            int cual = (int)(op >> 9) & 7;
            t = ea_dec(c, modo, ry, sz, &e);
            d = ea_lee(c, &e, sz);
            switch (cual) {
            case 0: r = resta(c, 0, d, (c->sr & FX) ? 1 : 0, sz, 1, 0); break;
            case 1: r = 0; c->sr = (uint16_t)((c->sr & ~(FN | FV | FC)) | FZ); break;
            case 2: r = resta(c, 0, d, 0, sz, 0, 0); break;
            default: r = ~d & MASK[sz]; nz(c, r, sz); break;
            }
            ea_esc(c, &e, sz, r);
            return modo == 0 ? (sz == 2 ? 6 : 4) : (sz == 2 ? 12 : 8) + t;
        }
        if ((op & 0xFFC0) == 0x4800) {                               /* NBCD */
            t = ea_dec(c, modo, ry, 0, &e); d = ea_lee(c, &e, 0);
            r = sbcd(c, 0, d);
            ea_esc(c, &e, 0, r);
            return modo == 0 ? 6 : 8 + t;
        }
        if ((op & 0xFFF8) == 0x4840) {                               /* SWAP */
            r = c->d[ry] >> 16 | c->d[ry] << 16; c->d[ry] = r; nz(c, r, 2); return 4;
        }
        if ((op & 0xFFC0) == 0x4840) {                               /* PEA */
            static const int T[7] = { 12, 16, 20, 16, 20, 16, 20 };
            ea_dec(c, modo, ry, 2, &e);
            mete32(c, e.a);
            return t_ctrl(modo, ry, T);
        }
        if ((op & 0xFFB8) == 0x4880) {                               /* EXT */
            if (op & 0x40) { r = sx16(c->d[ry]); c->d[ry] = r; nz(c, r, 2); }
            else { r = sx8(c->d[ry]) & 0xFFFF; c->d[ry] = (c->d[ry] & 0xFFFF0000u) | r; nz(c, r, 1); }
            return 4;
        }
        if ((op & 0xFB80) == 0x4880) {                               /* MOVEM */
            int msz = (op & 0x40) ? 2 : 1, amem = !(op & 0x0400);
            uint32_t lista = pide16(c);
            int n = 0;
            if (amem) {
                if (modo == 4) {                                     /* -(An): de A7 hacia D0, lista invertida */
                    uint32_t a = c->a[ry];
                    for (int i = 15; i >= 0; i--) if (lista & (1u << (15 - i))) {
                        a -= BYTES[msz];
                        uint32_t v = i < 8 ? c->d[i] : c->a[i - 8];
                        if (i - 8 == ry && i >= 8) v = c->a[ry];       /* el 68000 guarda el valor inicial */
                        esc(c, a, msz, v); n++;
                    }
                    c->a[ry] = a;
                    return 8 + n * (msz == 2 ? 8 : 4);
                }
                t = ea_dec(c, modo, ry, msz, &e);
                uint32_t a = e.a;
                for (int i = 0; i < 16; i++) if (lista & (1u << i)) { esc(c, a, msz, i < 8 ? c->d[i] : c->a[i - 8]); a += BYTES[msz]; n++; }
                static const int T[7] = { 8, 12, 14, 12, 16, 12, 14 };
                return t_ctrl(modo, ry, T) + n * (msz == 2 ? 8 : 4);
            } else {
                uint32_t a;
                if (modo == 3) a = c->a[ry]; else { ea_dec(c, modo, ry, msz, &e); a = e.a; }
                for (int i = 0; i < 16; i++) if (lista & (1u << i)) {
                    uint32_t v = lee(c, a, msz); if (msz == 1) v = sx16(v);
                    if (i < 8) c->d[i] = v; else c->a[i - 8] = v;
                    a += BYTES[msz]; n++;
                }
                (void)lee16(c, a);                                   /* el 68000 lee una palabra de mas */
                if (modo == 3) { c->a[ry] = a; return 12 + n * (msz == 2 ? 8 : 4); }
                static const int T[7] = { 12, 16, 18, 16, 20, 16, 18 };
                return t_ctrl(modo, ry, T) + n * (msz == 2 ? 8 : 4);
            }
        }
        if ((op & 0xFF00) == 0x4A00) {
            if (sz == 3) {                                           /* TAS */
                t = ea_dec(c, modo, ry, 0, &e); d = ea_lee(c, &e, 0);
                nz(c, d, 0); ea_esc(c, &e, 0, d | 0x80);
                return modo == 0 ? 4 : 10 + t;
            }
            t = ea_dec(c, modo, ry, sz, &e); d = ea_lee(c, &e, sz);   /* TST */
            nz(c, d, sz);
            return 4 + t;
        }
        if ((op & 0xFFF0) == 0x4E40) return excepcion(c, 32 + (int)(op & 15), c->pc), 34;   /* TRAP */
        if ((op & 0xFFF8) == 0x4E50) {                               /* LINK */
            uint32_t dsp = sx16(pide16(c));
            mete32(c, ry == 7 ? c->a[7] - 4 : c->a[ry]);
            c->a[ry] = c->a[7]; c->a[7] += dsp;
            return 16;
        }
        if ((op & 0xFFF8) == 0x4E58) {                               /* UNLK */
            c->a[7] = c->a[ry]; uint32_t v = saca32(c); c->a[ry] = v;
            return 12;
        }
        if ((op & 0xFFF0) == 0x4E60) {                               /* MOVE USP */
            if (!sup) { c->pc = pc0; return privilegio(c, pc0); }
            if (op & 8) c->a[ry] = c->osp; else c->osp = c->a[ry];
            return 4;
        }
        switch (op) {
        case 0x4E70: if (!sup) { c->pc = pc0; return privilegio(c, pc0); } if (c->reset_ext) c->reset_ext(c->ctx); return 132;
        case 0x4E71: return 4;
        case 0x4E72: { uint32_t im = pide16(c); if (!sup) { c->pc = pc0; return privilegio(c, pc0); } m68k_pon_sr(c, (uint16_t)im); c->parado = 1; return 4; }
        case 0x4E73: {
            if (!sup) { c->pc = pc0; return privilegio(c, pc0); }
            uint32_t nsr = saca16(c); uint32_t npc = saca32(c);
            m68k_pon_sr(c, (uint16_t)nsr); c->pc = npc; return 20; }
        case 0x4E75: c->pc = saca32(c); return 16;
        case 0x4E76: if (c->sr & FV) { excepcion(c, 7, c->pc); return 34; } return 4;
        case 0x4E77: { uint32_t ccr = saca16(c); c->sr = (uint16_t)((c->sr & 0xFF00) | (ccr & 0x1F)); c->pc = saca32(c); return 20; }
        }
        if ((op & 0xFFC0) == 0x4E80) {                               /* JSR */
            static const int T[7] = { 16, 18, 22, 18, 20, 18, 22 };
            ea_dec(c, modo, ry, 2, &e);
            mete32(c, c->pc); c->pc = e.a;
            return t_ctrl(modo, ry, T);
        }
        if ((op & 0xFFC0) == 0x4EC0) {                               /* JMP */
            static const int T[7] = { 8, 10, 14, 10, 12, 10, 14 };
            ea_dec(c, modo, ry, 2, &e); c->pc = e.a;
            return t_ctrl(modo, ry, T);
        }
        if ((op & 0x01C0) == 0x01C0) {                               /* LEA */
            static const int T[7] = { 4, 8, 12, 8, 12, 8, 12 };
            ea_dec(c, modo, ry, 2, &e); c->a[rx] = e.a;
            return t_ctrl(modo, ry, T);
        }
        if ((op & 0x01C0) == 0x0180) {                               /* CHK.w */
            t = ea_dec(c, modo, ry, 1, &e); s = ea_lee(c, &e, 1);
            int16_t v = (int16_t)c->d[rx], lim = (int16_t)s;
            c->sr &= (uint16_t)~(FV | FC | FZ);
            if (v == 0) c->sr |= FZ;
            if (v < 0) { c->sr |= FN; excepcion(c, 6, c->pc); return (v > lim ? 38 : 40) + t; }
            if (v > lim) { c->sr &= (uint16_t)~FN; excepcion(c, 6, c->pc); return 38 + t; }
            return 10 + t;
        }
        return ilegal(c, pc0, 4);
    /* ============================================================ 5: ADDQ SUBQ Scc DBcc */
    case 0x5:
        if (sz == 3) {
            int cc = (int)(op >> 8) & 15;
            if (modo == 1) {                                         /* DBcc */
                uint32_t base = c->pc; uint32_t dsp = sx16(pide16(c));
                if (cond(c, cc)) return 12;
                uint32_t v = (c->d[ry] - 1) & 0xFFFF;
                c->d[ry] = (c->d[ry] & 0xFFFF0000u) | v;
                if (v == 0xFFFF) return 14;
                c->pc = base + dsp;
                return 10;
            }
            t = ea_dec(c, modo, ry, 0, &e);
            int si = cond(c, cc);
            if (e.t == EA_M) (void)ea_lee(c, &e, 0);
            ea_esc(c, &e, 0, si ? 0xFF : 0);
            return modo == 0 ? (si ? 6 : 4) : 8 + t;
        }
        {
            uint32_t q = (uint32_t)rx; if (!q) q = 8;
            int sub = (op >> 8) & 1;
            if (modo == 1) { c->a[ry] = sub ? c->a[ry] - q : c->a[ry] + q; return sz == 2 ? 6 : 8; }
            t = ea_dec(c, modo, ry, sz, &e); d = ea_lee(c, &e, sz);
            r = sub ? resta(c, d, q, 0, sz, 0, 0) : suma(c, d, q, 0, sz, 0);
            ea_esc(c, &e, sz, r);
            return modo == 0 ? (sz == 2 ? 8 : 4) : (sz == 2 ? 12 : 8) + t;
        }
    /* ============================================================ 6: Bcc BRA BSR */
    case 0x6: {
        int cc = (int)(op >> 8) & 15;
        uint32_t base = c->pc, dsp = sx8(op);
        int corto = (op & 0xFF) != 0;
        if (!corto) dsp = sx16(pide16(c));
        if (cc == 1) { mete32(c, c->pc); c->pc = base + dsp; return 18; }
        if (cond(c, cc)) { c->pc = base + dsp; return 10; }
        return corto ? 8 : 12;
    }
    /* ============================================================ 7: MOVEQ */
    case 0x7:
        if (op & 0x100) return ilegal(c, pc0, 4);
        r = sx8(op); c->d[rx] = r; nz(c, r, 2);
        return 4;
    /* ============================================================ 8 / C: OR DIV SBCD / AND MUL ABCD EXG */
    case 0x8: case 0xC: {
        int opm = (int)(op >> 6) & 7;
        if (opm == 3 || opm == 7) {
            t = ea_dec(c, modo, ry, 1, &e); s = ea_lee(c, &e, 1);
            if (linea == 0xC) {                                      /* MULU / MULS */
                if (opm == 3) {
                    r = (c->d[rx] & 0xFFFF) * s; int n = 0; for (uint32_t z = s; z; z >>= 1) n += z & 1;
                    c->d[rx] = r; nz(c, r, 2); return 38 + 2 * n + t;
                }
                r = (uint32_t)((int32_t)(int16_t)c->d[rx] * (int32_t)(int16_t)s);
                int n = 0; uint32_t z = (s << 1) & 0x1FFFF; for (int i = 0; i < 16; i++) { if (((z >> i) & 3) == 1 || ((z >> i) & 3) == 2) n++; }
                c->d[rx] = r; nz(c, r, 2); return 38 + 2 * n + t;
            }
            if (s == 0) {                                            /* division por cero */
                c->sr &= (uint16_t)~(FV | FC | FZ | FN);
                excepcion(c, 5, c->pc); return 38 + t;
            }
            if (opm == 3) {                                          /* DIVU */
                uint32_t dvd = c->d[rx], q = dvd / s, rem = dvd % s;
                int ciclos = t_divu(dvd, s);
                if (q > 0xFFFF) { c->sr = (uint16_t)((c->sr & ~FC) | FV); return ciclos + t; }     /* desbordamiento: N y Z se quedan */
                c->d[rx] = rem << 16 | q; nz(c, q, 1);
                return ciclos + t;
            }
            {                                                        /* DIVS */
                int32_t dvd = (int32_t)c->d[rx], dvs = (int16_t)s;
                int ciclos = t_divs(dvd, (int16_t)dvs);
                if (dvd == (int32_t)0x80000000 && dvs == -1) { c->sr = (uint16_t)((c->sr & ~FC) | FV); return ciclos + t; }
                int32_t q = dvd / dvs, rem = dvd % dvs;
                if (q > 32767 || q < -32768) { c->sr = (uint16_t)((c->sr & ~FC) | FV); return ciclos + t; }
                c->d[rx] = ((uint32_t)rem & 0xFFFF) << 16 | ((uint32_t)q & 0xFFFF); nz(c, (uint32_t)q, 1);
                return ciclos + t;
            }
        }
        if (opm == 4 && modo <= 1) {                                 /* SBCD / ABCD */
            if (modo == 0) { d = c->d[rx] & 0xFF; s = c->d[ry] & 0xFF; r = linea == 8 ? sbcd(c, d, s) : abcd(c, d, s); c->d[rx] = (c->d[rx] & ~0xFFu) | r; return 6; }
            c->a[ry] -= ry == 7 ? 2 : 1; s = lee8(c, c->a[ry]);
            c->a[rx] -= rx == 7 ? 2 : 1; d = lee8(c, c->a[rx]);
            r = linea == 8 ? sbcd(c, d, s) : abcd(c, d, s);
            esc8(c, c->a[rx], r);
            return 18;
        }
        if (linea == 0xC && (opm == 5 || opm == 6) && modo <= 1) {   /* EXG */
            if (opm == 5 && modo == 0) { uint32_t z = c->d[rx]; c->d[rx] = c->d[ry]; c->d[ry] = z; return 6; }
            if (opm == 5 && modo == 1) { uint32_t z = c->a[rx]; c->a[rx] = c->a[ry]; c->a[ry] = z; return 6; }
            if (opm == 6 && modo == 1) { uint32_t z = c->d[rx]; c->d[rx] = c->a[ry]; c->a[ry] = z; return 6; }
            return ilegal(c, pc0, 4);
        }
        {
            int asz = opm & 3, a_ea = opm >= 4;
            t = ea_dec(c, modo, ry, asz, &e);
            if (!a_ea) {
                s = ea_lee(c, &e, asz); d = c->d[rx] & MASK[asz];
                r = linea == 8 ? (d | s) : (d & s);
                nz(c, r, asz); c->d[rx] = (c->d[rx] & ~MASK[asz]) | r;
                return asz == 2 ? 6 + t + ((modo <= 1 || (modo == 7 && ry == 4)) ? 2 : 0) : 4 + t;
            }
            d = ea_lee(c, &e, asz); s = c->d[rx] & MASK[asz];
            r = linea == 8 ? (d | s) : (d & s);
            nz(c, r, asz); ea_esc(c, &e, asz, r);
            return (asz == 2 ? 12 : 8) + t;
        }
    }
    /* ============================================================ 9 / D: SUB ADD (A X) */
    case 0x9: case 0xD: {
        int opm = (int)(op >> 6) & 7, suma_ = linea == 0xD;
        if (opm == 3 || opm == 7) {                                  /* ADDA / SUBA */
            int asz = opm == 3 ? 1 : 2;
            t = ea_dec(c, modo, ry, asz, &e); s = ea_lee(c, &e, asz);
            if (asz == 1) s = sx16(s);
            c->a[rx] = suma_ ? c->a[rx] + s : c->a[rx] - s;
            return asz == 1 ? 8 + t : 6 + t + ((modo <= 1 || (modo == 7 && ry == 4)) ? 2 : 0);
        }
        int asz = opm & 3;
        if (opm >= 4 && modo <= 1) {                                 /* ADDX / SUBX */
            uint32_t x = (c->sr & FX) ? 1 : 0;
            if (modo == 0) {
                d = c->d[rx]; s = c->d[ry];
                r = suma_ ? suma(c, d, s, x, asz, 1) : resta(c, d, s, x, asz, 1, 0);
                c->d[rx] = (c->d[rx] & ~MASK[asz]) | r;
                return asz == 2 ? 8 : 4;
            }
            c->a[ry] -= (ry == 7 && asz == 0) ? 2 : BYTES[asz]; s = lee(c, c->a[ry], asz);
            c->a[rx] -= (rx == 7 && asz == 0) ? 2 : BYTES[asz]; d = lee(c, c->a[rx], asz);
            r = suma_ ? suma(c, d, s, x, asz, 1) : resta(c, d, s, x, asz, 1, 0);
            esc(c, c->a[rx], asz, r);
            return asz == 2 ? 30 : 18;
        }
        t = ea_dec(c, modo, ry, asz, &e);
        if (opm < 4) {
            s = ea_lee(c, &e, asz); d = c->d[rx];
            r = suma_ ? suma(c, d, s, 0, asz, 0) : resta(c, d, s, 0, asz, 0, 0);
            c->d[rx] = (c->d[rx] & ~MASK[asz]) | r;
            return asz == 2 ? 6 + t + ((modo <= 1 || (modo == 7 && ry == 4)) ? 2 : 0) : 4 + t;
        }
        d = ea_lee(c, &e, asz); s = c->d[rx];
        r = suma_ ? suma(c, d, s, 0, asz, 0) : resta(c, d, s, 0, asz, 0, 0);
        ea_esc(c, &e, asz, r);
        return (asz == 2 ? 12 : 8) + t;
    }
    /* ============================================================ B: CMP CMPA CMPM EOR */
    case 0xB: {
        int opm = (int)(op >> 6) & 7;
        if (opm == 3 || opm == 7) {                                  /* CMPA */
            int asz = opm == 3 ? 1 : 2;
            t = ea_dec(c, modo, ry, asz, &e); s = ea_lee(c, &e, asz);
            if (asz == 1) s = sx16(s);
            resta(c, c->a[rx], s, 0, 2, 0, 1);
            return 6 + t;
        }
        int asz = opm & 3;
        if (opm < 3) {                                               /* CMP */
            t = ea_dec(c, modo, ry, asz, &e); s = ea_lee(c, &e, asz);
            resta(c, c->d[rx], s, 0, asz, 0, 1);
            return asz == 2 ? 6 + t : 4 + t;
        }
        if (modo == 1) {                                             /* CMPM */
            s = lee(c, c->a[ry], asz); c->a[ry] += (ry == 7 && asz == 0) ? 2 : BYTES[asz];
            d = lee(c, c->a[rx], asz); c->a[rx] += (rx == 7 && asz == 0) ? 2 : BYTES[asz];
            resta(c, d, s, 0, asz, 0, 1);
            return asz == 2 ? 20 : 12;
        }
        t = ea_dec(c, modo, ry, asz, &e); d = ea_lee(c, &e, asz);   /* EOR */
        r = d ^ (c->d[rx] & MASK[asz]);
        nz(c, r, asz); ea_esc(c, &e, asz, r);
        return modo == 0 ? (asz == 2 ? 8 : 4) : (asz == 2 ? 12 : 8) + t;
    }
    /* ============================================================ E: desplazamientos */
    case 0xE: {
        if (sz == 3) {                                               /* en memoria, de uno en uno */
            int tipo = (int)(op >> 9) & 3, izq = (op >> 8) & 1;
            t = ea_dec(c, modo, ry, 1, &e); d = ea_lee(c, &e, 1);
            r = desplaza(c, tipo, izq, d, 1, 1);
            ea_esc(c, &e, 1, r);
            return 8 + t;
        }
        int tipo = (int)(op >> 3) & 3, izq = (op >> 8) & 1;
        int n = (op & 0x20) ? (int)(c->d[rx] & 63) : (rx ? rx : 8);
        r = desplaza(c, tipo, izq, c->d[ry], n, sz);
        c->d[ry] = (c->d[ry] & ~MASK[sz]) | r;
        return (sz == 2 ? 8 : 6) + 2 * n;
    }
    case 0xA: c->pc = pc0; return ilegal(c, pc0, 10);
    default:  c->pc = pc0; return ilegal(c, pc0, 11);
    }
}

int m68k_paso(struct m68k *c)
{
    if (c->doble_fallo) { c->ciclos = 4; return 4; }
    int nivel = c->ipl & 7, mascara = (c->sr >> 8) & 7;
    if (nivel && (nivel > mascara || nivel == 7)) {
        c->parado = 0;
        uint16_t viejo = c->sr;
        m68k_pon_sr(c, (uint16_t)(((c->sr | SR_S) & ~SR_T & ~0x0700u) | (uint16_t)(nivel << 8)));
        g_err = 0;
        mete32(c, c->pc); mete16(c, viejo);
        c->pc = lee32(c, (uint32_t)(24 + nivel) * 4);
        if (c->ack) c->ack(c->ctx, nivel);
        c->ciclos = 44;
        return 44;
    }
    if (c->parado) { c->ciclos = 4; return 4; }
    g_err = 0; c->error_dir = 0;
    uint32_t pc0 = c->pc;
    uint16_t sr0 = c->sr; uint32_t pf = pc0 + 2, rd[8], ra[8]; if (c == g_bcpu) { __builtin_memcpy(rd, c->d, 32); __builtin_memcpy(ra, c->a, 32); }
    int n = ejecuta(c);
    if (c == g_bcpu && !c->error_dir) {      /* SOMA_1251_LISA: un salto pide la primera instruccion de alli antes de acabar, y si no esta, el PC que se guarda es el del salto */
        uint16_t op = c->ir; int salto = op >> 12 == 6 || (op & 0xFFF8) == 0x4E70 || (op & 0xFF80) == 0x4E80 || (op & 0xF0F8) == 0x50C8;
        if (!g_err && salto && !(c->pc & 1)) {
            (void)bus(c, c->pc, 0, 1, c->lee16(c->ctx, c->pc & 0xFFFFFF));
            if (g_err && (op & 0xFF00) == 0x6100) pf = c->pc;
            else if (g_err && (op & 0xFFC0) == 0x4E80) { c->a[7] += 4; pf = (op & 0x38) == 0x10 ? pc0 + 2 : op == 0x4EB9 ? pc0 + 6 : pc0 + 4; }
        } else if (g_err == 2) { __builtin_memcpy(c->d, rd, 32); if (!((sr0 ^ c->sr) & SR_S)) __builtin_memcpy(c->a, ra, 32); }
    }
    if (!g_err && (c->pc & 1)) fallo(c->pc, 0, 1);              /* saltar a una direccion impar */
    if (g_err) {
        /* error de direccion: marco de grupo 0 (7 palabras) y vector 3 */
        uint32_t dir = g_err_dir; int escr = g_err_esc, ins = g_err_ins, vec = g_err == 2 ? 8 : 12;
        g_err = 0; c->error_dir = 1;
        uint16_t viejo = c->sr;
        (void)sr0;
        m68k_pon_sr(c, (uint16_t)((c->sr | SR_S) & ~SR_T));
        if (c->a[7] & 1) { c->doble_fallo = 1; c->ciclos = 4; return 4; }
        mete32(c, pf); mete16(c, viejo); mete16(c, c->ir);
        mete32(c, dir); mete16(c, (uint16_t)((c->ir & 0xFFE0) | (escr ? 0 : 0x10) | (ins || vec == 8 ? 0 : 0x08) | (((viejo & SR_S) ? 5 : 1) + (ins ? 1 : 0))));
        c->pc = lee32(c, (uint32_t)vec);
        if (g_err) { c->doble_fallo = 1; g_err = 0; }
        n = 50;
    }
    c->ciclos = n;
    return n;
}

