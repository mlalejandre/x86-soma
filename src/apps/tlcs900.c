/* SOMA_713_NGP: ver tlcs900.h */
#include "tlcs900.h"

enum { FC = 1, FN = 2, FV = 4, FH = 16, FZ = 64, FS = 128 };
uint32_t tl_basura;                 /* los codigos de registro que no existen (y el banco anterior al 0) */

/* ---------------------------------------------------------------- memoria */
uint8_t tl_lee8(struct tlcs900 *c, uint32_t a) { return c->lee(c->ctx, a & 0xFFFFFF); }
uint16_t tl_lee16(struct tlcs900 *c, uint32_t a) { uint8_t lo = tl_lee8(c, a); uint8_t hi = tl_lee8(c, a + 1); return (uint16_t)(lo | hi << 8); }
uint32_t tl_lee32(struct tlcs900 *c, uint32_t a) { uint16_t lo = tl_lee16(c, a); uint16_t hi = tl_lee16(c, a + 2); return lo | (uint32_t)hi << 16; }
void tl_esc8(struct tlcs900 *c, uint32_t a, uint8_t v) { c->esc(c->ctx, a & 0xFFFFFF, v); }
void tl_esc16(struct tlcs900 *c, uint32_t a, uint16_t v) { tl_esc8(c, a, (uint8_t)v); tl_esc8(c, a + 1, (uint8_t)(v >> 8)); }
void tl_esc32(struct tlcs900 *c, uint32_t a, uint32_t v) { tl_esc16(c, a, (uint16_t)v); tl_esc16(c, a + 2, (uint16_t)(v >> 16)); }
static uint32_t lee(struct tlcs900 *c, uint32_t a, int t) { return t == 0 ? tl_lee8(c, a) : t == 1 ? tl_lee16(c, a) : tl_lee32(c, a); }
static void esc(struct tlcs900 *c, uint32_t a, int t, uint32_t v) { if (t == 0) tl_esc8(c, a, (uint8_t)v); else if (t == 1) tl_esc16(c, a, (uint16_t)v); else tl_esc32(c, a, v); }
static uint8_t f8(struct tlcs900 *c) { uint8_t v = tl_lee8(c, c->pc); c->pc = (c->pc + 1) & 0xFFFFFF; return v; }
static uint16_t f16(struct tlcs900 *c) { uint8_t lo = f8(c); uint8_t hi = f8(c); return (uint16_t)(lo | hi << 8); }
static uint32_t f24(struct tlcs900 *c) { uint16_t lo = f16(c); uint8_t hi = f8(c); return lo | (uint32_t)hi << 16; }
static uint32_t f32(struct tlcs900 *c) { uint16_t lo = f16(c); uint16_t hi = f16(c); return lo | (uint32_t)hi << 16; }
static uint32_t fet(struct tlcs900 *c, int t) { return t == 0 ? f8(c) : t == 1 ? f16(c) : f32(c); }

/* ---------------------------------------------------------------- registros */
static int rfp(const struct tlcs900 *c) { return (c->sr >> 8) & 3; }
static uint32_t *cod32(struct tlcs900 *c, uint8_t cod)
{
    if (cod < 0x40) return &c->banco[cod >> 4][(cod >> 2) & 3];
    if (cod >= 0xF0) return &c->gpr[(cod >> 2) & 3];
    if (cod >= 0xE0) return &c->banco[rfp(c)][(cod >> 2) & 3];
    if (cod >= 0xD0) return rfp(c) ? &c->banco[rfp(c) - 1][(cod >> 2) & 3] : &tl_basura;
    return &tl_basura;
}
static int valido(const struct tlcs900 *c, uint8_t cod) { return cod < 0x40 || cod >= 0xE0 || (cod >= 0xD0 && rfp(c)); }
static uint32_t rd(struct tlcs900 *c, uint8_t cod, int t)
{
    uint32_t v = *cod32(c, cod);
    if (!valido(c, cod)) cod = 0;
    if (t == 0) return (v >> (8 * (cod & 3))) & 0xFF;
    if (t == 1) return (v >> ((cod & 2) ? 16 : 0)) & 0xFFFF;
    return v;
}
static void wr(struct tlcs900 *c, uint8_t cod, int t, uint32_t x)
{
    uint32_t *p = cod32(c, cod);
    if (!valido(c, cod)) cod = 0;
    if (t == 0) { int s = 8 * (cod & 3); *p = (*p & ~(0xFFu << s)) | (x & 0xFF) << s; }
    else if (t == 1) { int s = (cod & 2) ? 16 : 0; *p = (*p & ~(0xFFFFu << s)) | (x & 0xFFFF) << s; }
    else *p = x;
}
static const uint8_t COD_B[8] = { 0xE1, 0xE0, 0xE5, 0xE4, 0xE9, 0xE8, 0xED, 0xEC };
static uint8_t cod_r(int r, int t) { return t == 0 ? COD_B[r & 7] : (uint8_t)(0xE0 + (r & 7) * 4); }
uint32_t *tl_regl(struct tlcs900 *c, int r) { return cod32(c, (uint8_t)(0xE0 + (r & 7) * 4)); }
#define XSP (c->gpr[3])
#define REG_A(c) rd(c, 0xE0, 0)

static uint32_t masc(int t) { return t == 0 ? 0xFF : t == 1 ? 0xFFFF : 0xFFFFFFFFu; }
static uint32_t sgn(int t) { return t == 0 ? 0x80 : t == 1 ? 0x8000 : 0x80000000u; }
static void pon(struct tlcs900 *c, uint16_t f, int v) { if (v) c->sr |= f; else c->sr &= (uint16_t)~f; }
static int paridad(uint32_t v) { v ^= v >> 16; v ^= v >> 8; v ^= v >> 4; v ^= v >> 2; v ^= v >> 1; return !(v & 1); }
static void szp(struct tlcs900 *c, uint32_t r, int t)
{
    pon(c, FS, r & sgn(t)); pon(c, FZ, !(r & masc(t)));
    if (t < 2) pon(c, FV, paridad(r & masc(t)));
}
static void push(struct tlcs900 *c, int t, uint32_t v) { XSP -= (uint32_t)(1 << t); esc(c, XSP, t, v); }
static uint32_t pop(struct tlcs900 *c, int t) { uint32_t v = lee(c, XSP, t); XSP += (uint32_t)(1 << t); return v; }
static void cambia_sr(struct tlcs900 *c, uint16_t v) { c->sr = v; if (c->ei) c->ei(c->ctx); }

/* ---------------------------------------------------------------- aritmetica */
enum { O_ADD, O_ADC, O_SUB, O_SBC, O_AND, O_XOR, O_OR, O_CP };
static uint32_t alu(struct tlcs900 *c, int op, int t, uint32_t a, uint32_t b)
{
    uint32_t m = masc(t), s = sgn(t), r;
    uint64_t r64;
    uint32_t k = c->sr & FC;
    a &= m; b &= m;
    switch (op) {
    case O_ADD: case O_ADC: {
        uint32_t kk = op == O_ADC ? k : 0;
        r64 = (uint64_t)a + b + kk; r = (uint32_t)r64 & m;
        if (t < 2) pon(c, FH, ((a & 15) + (b & 15) + kk) > 15);
        pon(c, FV, (~(a ^ b) & (a ^ r) & s) != 0);
        pon(c, FC, r64 > m); pon(c, FN, 0);
        pon(c, FS, r & s); pon(c, FZ, !r);
        return r; }
    case O_SUB: case O_SBC: case O_CP: {
        uint32_t kk = op == O_SBC ? k : 0;
        r64 = (uint64_t)a - b - kk; r = (uint32_t)r64 & m;
        if (t < 2) pon(c, FH, (uint32_t)((a & 15) - (b & 15) - kk) > 15);
        pon(c, FV, ((a ^ b) & (a ^ r) & s) != 0);
        pon(c, FC, (uint64_t)a < (uint64_t)b + kk); pon(c, FN, 1);
        pon(c, FS, r & s); pon(c, FZ, !r);
        return r; }
    case O_AND: r = a & b; szp(c, r, t); pon(c, FH, 1); pon(c, FN, 0); pon(c, FC, 0); return r;
    case O_XOR: r = a ^ b; szp(c, r, t); pon(c, FH, 0); pon(c, FN, 0); pon(c, FC, 0); return r;
    default:    r = a | b; szp(c, r, t); pon(c, FH, 0); pon(c, FN, 0); pon(c, FC, 0); return r;
    }
}
static uint32_t incdec(struct tlcs900 *c, int t, uint32_t a, uint32_t n, int dec, int banderas)
{
    uint32_t m = masc(t), r = (dec ? a - n : a + n) & m;
    if (banderas) {
        pon(c, FS, r & sgn(t)); pon(c, FZ, !r); pon(c, FN, dec);
        pon(c, FH, dec ? (uint32_t)((a & 15) - n) > 15 : ((a & 15) + n) > 15);
        pon(c, FV, dec ? ((a & sgn(t)) && !(r & sgn(t))) : (!(a & sgn(t)) && (r & sgn(t))));
    }
    return r;
}
static uint32_t divide(struct tlcs900 *c, int t, uint32_t num, uint32_t div, int consigno)
{
    if (t == 0) {
        if (!(div & 0xFF)) { pon(c, FV, 1); return ((num << 8) | (((num >> 8) ^ 0xFF) & 0xFF)) & 0xFFFF; }
        int32_t q, r;
        if (consigno) { q = (int16_t)num / (int8_t)div; r = (int16_t)num % (int8_t)div; }
        else { q = (int32_t)((num & 0xFFFF) / (div & 0xFF)); r = (int32_t)((num & 0xFFFF) % (div & 0xFF)); }
        pon(c, FV, q > 0xFF);
        return ((uint32_t)q & 0xFF) | ((uint32_t)r & 0xFF) << 8;
    }
    if (!(div & 0xFFFF)) { pon(c, FV, 1); return (num << 16) | (((num >> 16) ^ 0xFFFF) & 0xFFFF); }
    int64_t q, r;
    if (consigno) { q = (int64_t)(int32_t)num / (int16_t)div; r = (int64_t)(int32_t)num % (int16_t)div; }
    else { q = (int64_t)(num / (div & 0xFFFF)); r = (int64_t)(num % (div & 0xFFFF)); }
    pon(c, FV, q > 0xFFFF);
    return ((uint32_t)q & 0xFFFF) | ((uint32_t)r & 0xFFFF) << 16;
}
/* desplazamientos: op 0 RLC, 1 RRC, 2 RL, 3 RR, 4 SLA, 5 SRA, 6 SLL, 7 SRL */
static uint32_t rota(struct tlcs900 *c, int op, int t, uint32_t v, int n)
{
    uint32_t m = masc(t), s = sgn(t);
    v &= m;
    for (int i = 0; i < n; i++) {
        uint32_t k = c->sr & FC, sale;
        switch (op) {
        case 0: sale = v & s; v = ((v << 1) | (sale ? 1 : 0)) & m; break;
        case 1: sale = v & 1; v = (v >> 1) | (sale ? s : 0); break;
        case 2: sale = v & s; v = ((v << 1) | k) & m; break;
        case 3: sale = v & 1; v = (v >> 1) | (k ? s : 0); break;
        case 4: case 6: sale = v & s; v = (v << 1) & m; break;
        case 5: sale = v & 1; v = (v >> 1) | (v & s); break;
        default: sale = v & 1; v >>= 1; break;
        }
        pon(c, FC, sale != 0);
    }
    szp(c, v, t); pon(c, FH, 0); pon(c, FN, 0);
    return v;
}
static int condicion(struct tlcs900 *c, int cc)
{
    int s = (c->sr & FS) != 0, z = (c->sr & FZ) != 0, v = (c->sr & FV) != 0, k = (c->sr & FC) != 0, r;
    switch (cc & 7) {
    case 0: r = 0; break;
    case 1: r = s ^ v; break;
    case 2: r = (s ^ v) | z; break;
    case 3: r = k | z; break;
    case 4: r = v; break;
    case 5: r = s; break;
    case 6: r = z; break;
    default: r = k; break;
    }
    return (cc & 8) ? !r : r;
}

/* ---------------------------------------------------------------- operaciones con memoria (src y dst) */
static uint8_t objetivo_RR(int r, int t)     /* MUL/DIV RR: el destino que dice R */
{
    if (t == 0) return (r & 1) ? (uint8_t)(0xE0 + (r >> 1) * 4) : 0;
    return (uint8_t)(0xE0 + r * 4);
}
static void src(struct tlcs900 *c, uint8_t pri, uint32_t mem, int t)
{
    uint8_t seg = f8(c); int r = seg & 7;
    c->ciclos += 4;
    if (t == 2 && seg < 0x80 && (seg < 0x20 || seg >= 0x28)) return;    /* de largo solo LD y la aritmetica con registro */
    if (seg >= 0x80) {                                           /* ADD..CP R,(mem) y (mem),R */
        int op = (seg >> 4) & 7;
        uint8_t cr = cod_r(r, t);
        if (!(seg & 8)) { uint32_t x = alu(c, op, t, rd(c, cr, t), lee(c, mem, t)); if (op != O_CP) wr(c, cr, t, x); }
        else { uint32_t x = alu(c, op, t, lee(c, mem, t), rd(c, cr, t)); if (op != O_CP) { esc(c, mem, t, x); c->ciclos += 2; } }
        return;
    }
    switch (seg) {
    case 0x04: push(c, t, lee(c, mem, t)); return;
    case 0x06: case 0x07: {                                      /* RLD, RRD */
        uint8_t a = (uint8_t)REG_A(c), mm = tl_lee8(c, mem), na, nm;
        if (seg == 0x06) { na = (uint8_t)((a & 0xF0) | (mm >> 4)); nm = (uint8_t)((mm << 4) | (a & 15)); }
        else { na = (uint8_t)((a & 0xF0) | (mm & 15)); nm = (uint8_t)(((a & 15) << 4) | (mm >> 4)); }
        wr(c, 0xE0, 0, na); tl_esc8(c, mem, nm);
        szp(c, na, 0); pon(c, FH, 0); pon(c, FN, 0);
        return; }
    case 0x10: case 0x11: case 0x12: case 0x13: {               /* LDI LDIR LDD LDDR */
        int d = 2, o = 3, n = (seg & 2) ? -1 : 1;
        if ((pri & 15) == 5) { d = 4; o = 5; }
        int guarda = 0x10000;
        do {
            uint32_t *pd = tl_regl(c, d), *po = tl_regl(c, o);
            esc(c, *pd, t, lee(c, *po, t));
            *pd += (uint32_t)(n * (1 << t)); *po += (uint32_t)(n * (1 << t));
            uint32_t bc = (rd(c, 0xE4, 1) - 1) & 0xFFFF; wr(c, 0xE4, 1, bc);
            pon(c, FV, bc != 0); c->ciclos += 4;
        } while ((seg & 1) && (c->sr & FV) && --guarda);
        pon(c, FH, 0); pon(c, FN, 0);
        return; }
    case 0x14: case 0x15: case 0x16: case 0x17: {               /* CPI CPIR CPD CPDR */
        int n = (seg & 2) ? -1 : 1, guarda = 0x10000;
        uint32_t *p = tl_regl(c, pri & 7);
        do {
            alu(c, O_CP, t, rd(c, 0xE0, t), lee(c, *p, t));
            *p += (uint32_t)(n * (1 << t));
            uint32_t bc = (rd(c, 0xE4, 1) - 1) & 0xFFFF; wr(c, 0xE4, 1, bc);
            pon(c, FV, bc != 0); c->ciclos += 4;
        } while ((seg & 1) && (c->sr & FV) && !(c->sr & FZ) && --guarda);
        return; }
    case 0x19: esc(c, f16(c), t, lee(c, mem, t)); return;      /* LD (nn),(mem) */
    default: break;
    }
    switch (seg >> 3) {
    case 0x4: wr(c, cod_r(r, t), t, lee(c, mem, t)); return;    /* LD R,(mem) */
    case 0x6: { uint32_t x = lee(c, mem, t), y = rd(c, cod_r(r, t), t); wr(c, cod_r(r, t), t, x); esc(c, mem, t, y); return; }   /* EX (mem),R */
    case 0x7: {                                                  /* ADD..CP (mem),# */
        uint32_t i = fet(c, t), x = alu(c, r, t, lee(c, mem, t), i);
        if (r != O_CP) esc(c, mem, t, x);
        return; }
    case 0x8: case 0x9: case 0xA: case 0xB: {                   /* MUL MULS DIV DIVS RR,(mem) */
        uint8_t o = objetivo_RR(r, t); if (!o) return;
        uint32_t x = lee(c, mem, t), a = rd(c, o, t + 1);
        int k = (seg >> 3) - 0x8;
        if (k == 0) wr(c, o, t + 1, (a & masc(t)) * x);
        else if (k == 1) wr(c, o, t + 1, (uint32_t)((t ? (int32_t)(int16_t)a : (int32_t)(int8_t)a) * (t ? (int32_t)(int16_t)x : (int32_t)(int8_t)x)));
        else wr(c, o, t + 1, divide(c, t, a, x, k == 3));
        c->ciclos += 12;
        return; }
    case 0xC: case 0xD: {                                        /* INC DEC #,(mem) */
        uint32_t n = r ? (uint32_t)r : 8;
        esc(c, mem, t, incdec(c, t, lee(c, mem, t), n, (seg >> 3) == 0xD, 1));
        return; }
    case 0xF: esc(c, mem, t, rota(c, r, t, lee(c, mem, t), 1)); return;   /* RLC..SRL (mem) */
    default: break;
    }
}

static void dst(struct tlcs900 *c, uint32_t mem)
{
    uint8_t seg = f8(c); int r = seg & 7;
    c->ciclos += 4;
    switch (seg) {
    case 0x00: tl_esc8(c, mem, f8(c)); return;                  /* LD (mem),# */
    case 0x02: tl_esc16(c, mem, f16(c)); return;                /* LDW (mem),## */
    case 0x04: tl_esc8(c, mem, (uint8_t)pop(c, 0)); return;
    case 0x06: tl_esc16(c, mem, (uint16_t)pop(c, 1)); return;
    case 0x14: tl_esc8(c, mem, tl_lee8(c, f16(c))); return;     /* LD (mem),(nn) */
    case 0x16: tl_esc16(c, mem, tl_lee16(c, f16(c))); return;
    case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x2C: {    /* ANDCF..STCF A,(mem) */
        int b = (int)(REG_A(c) & 15); uint8_t m = tl_lee8(c, mem); int x = (m >> b) & 1, k = c->sr & FC;
        if (b >= 8) return;
        switch (seg) {
        case 0x28: pon(c, FC, k & x); break;
        case 0x29: pon(c, FC, k | x); break;
        case 0x2A: pon(c, FC, k ^ x); break;
        case 0x2B: pon(c, FC, x); break;
        default: tl_esc8(c, mem, (uint8_t)((m & ~(1 << b)) | (k << b))); break;
        }
        return; }
    default: break;
    }
    switch (seg >> 3) {
    case 0x4: wr(c, cod_r(r, 1), 1, mem); return;                       /* LDA R,mem (16) */
    case 0x6: wr(c, cod_r(r, 2), 2, mem); return;                       /* LDA XR,mem */
    case 0x8: tl_esc8(c, mem, (uint8_t)rd(c, cod_r(r, 0), 0)); return; /* LD (mem),R */
    case 0xA: tl_esc16(c, mem, (uint16_t)rd(c, cod_r(r, 1), 1)); return;
    case 0xC: tl_esc32(c, mem, rd(c, cod_r(r, 2), 2)); return;
    default: break;
    }
    if (seg >= 0x80 && seg < 0xA8) {                             /* ANDCF ORCF XORCF LDCF STCF #,(mem) */
        int b = r; uint8_t m = tl_lee8(c, mem); int x = (m >> b) & 1, k = c->sr & FC;
        switch ((seg - 0x80) >> 3) {
        case 0: pon(c, FC, k & x); break;
        case 1: pon(c, FC, k | x); break;
        case 2: pon(c, FC, k ^ x); break;
        case 3: pon(c, FC, x); break;
        default: tl_esc8(c, mem, (uint8_t)((m & ~(1 << b)) | (k << b))); break;
        }
        return;
    }
    if (seg >= 0xA8 && seg < 0xD0) {                             /* TSET RES SET CHG BIT #,(mem) */
        uint8_t m = tl_lee8(c, mem), b = (uint8_t)(1 << r);
        switch ((seg - 0xA8) >> 3) {
        case 0: pon(c, FZ, !(m & b)); pon(c, FH, 1); pon(c, FN, 0); tl_esc8(c, mem, m | b); break;
        case 1: tl_esc8(c, mem, (uint8_t)(m & ~b)); break;
        case 2: tl_esc8(c, mem, m | b); break;
        case 3: tl_esc8(c, mem, m ^ b); break;
        default: pon(c, FZ, !(m & b)); pon(c, FH, 1); pon(c, FN, 0); break;
        }
        return;
    }
    if (seg >= 0xD0 && seg < 0xE0) { if (condicion(c, seg & 15)) { c->pc = mem & 0xFFFFFF; c->ciclos += 4; } return; }             /* JP cc,mem */
    if (seg >= 0xE0 && seg < 0xF0) { if (condicion(c, seg & 15)) { push(c, 2, c->pc); c->pc = mem & 0xFFFFFF; c->ciclos += 8; } return; }   /* CALL cc,mem */
    if (seg >= 0xF0) { if (condicion(c, seg & 15)) { c->pc = pop(c, 2) & 0xFFFFFF; c->ciclos += 6; } return; }   /* RET cc */
}

/* ---------------------------------------------------------------- operaciones con registro */
static void reg(struct tlcs900 *c, uint8_t cod, int t)
{
    uint8_t seg = f8(c); int r = seg & 7;
    c->ciclos += 2;
    uint32_t v = rd(c, cod, t);
    if (seg >= 0x80 && seg < 0x88) { wr(c, cod_r(r, t), t, alu(c, O_ADD, t, rd(c, cod_r(r, t), t), v)); return; }
    if (seg >= 0x88 && seg < 0x90) { wr(c, cod_r(r, t), t, v); return; }               /* LD R,r */
    if (seg >= 0x90 && seg < 0x98) { wr(c, cod_r(r, t), t, alu(c, O_ADC, t, rd(c, cod_r(r, t), t), v)); return; }
    if (seg >= 0x98 && seg < 0xA0) { wr(c, cod, t, rd(c, cod_r(r, t), t)); return; }  /* LD r,R */
    if (seg >= 0xA0 && seg < 0xA8) { wr(c, cod_r(r, t), t, alu(c, O_SUB, t, rd(c, cod_r(r, t), t), v)); return; }
    if (seg >= 0xA8 && seg < 0xB0) { wr(c, cod, t, (uint32_t)r); return; }            /* LD r,#3 */
    if (seg >= 0xB0 && seg < 0xB8) { wr(c, cod_r(r, t), t, alu(c, O_SBC, t, rd(c, cod_r(r, t), t), v)); return; }
    if (seg >= 0xB8 && seg < 0xC0) { uint32_t x = rd(c, cod_r(r, t), t); wr(c, cod_r(r, t), t, v); wr(c, cod, t, x); return; }   /* EX R,r */
    if (seg >= 0xC0 && seg < 0xC8) { wr(c, cod_r(r, t), t, alu(c, O_AND, t, rd(c, cod_r(r, t), t), v)); return; }
    if (seg >= 0xC8 && seg < 0xD0) { uint32_t x = alu(c, r, t, v, fet(c, t)); if (r != O_CP) wr(c, cod, t, x); return; }   /* <op> r,# */
    if (seg >= 0xD0 && seg < 0xD8) { wr(c, cod_r(r, t), t, alu(c, O_XOR, t, rd(c, cod_r(r, t), t), v)); return; }
    if (seg >= 0xD8 && seg < 0xE0) { alu(c, O_CP, t, v, (uint32_t)r); return; }       /* CP r,#3 */
    if (seg >= 0xE0 && seg < 0xE8) { wr(c, cod_r(r, t), t, alu(c, O_OR, t, rd(c, cod_r(r, t), t), v)); return; }
    if (seg >= 0xE8 && seg < 0xF0) { int n = f8(c) & 15; if (!n) n = 16; wr(c, cod, t, rota(c, r, t, v, n)); c->ciclos += n; return; }
    if (seg >= 0xF0 && seg < 0xF8) { alu(c, O_CP, t, rd(c, cod_r(r, t), t), v); return; }
    if (seg >= 0xF8) { int n = (int)(REG_A(c) & 15); if (!n) n = 16; wr(c, cod, t, rota(c, r, t, v, n)); c->ciclos += n; return; }
    if (seg >= 0x40 && seg < 0x60) {                             /* MUL MULS DIV DIVS RR,r */
        if (t == 2) return;
        uint8_t o = objetivo_RR(r, t); if (!o) o = 0x80;
        uint32_t a = rd(c, o, t + 1);
        int k = (seg - 0x40) >> 3;
        if (k == 0) wr(c, o, t + 1, (a & masc(t)) * v);
        else if (k == 1) wr(c, o, t + 1, (uint32_t)((t ? (int32_t)(int16_t)a : (int32_t)(int8_t)a) * (t ? (int32_t)(int16_t)v : (int32_t)(int8_t)v)));
        else wr(c, o, t + 1, divide(c, t, a, v, k == 3));
        c->ciclos += 12;
        return;
    }
    if (seg >= 0x60 && seg < 0x70) {                             /* INC DEC #3,r (sin banderas en palabra y largo) */
        uint32_t n = r ? (uint32_t)r : 8;
        wr(c, cod, t, incdec(c, t, v, n, seg >= 0x68, t == 0));
        return;
    }
    if (seg >= 0x70 && seg < 0x80) { if (t < 2) wr(c, cod, t, condicion(c, seg & 15) ? 1 : 0); return; }   /* SCC */
    {   /* lo que solo existe en algunos tamanos */
        int ok = 1;
        if ((seg == 0x06 || seg == 0x07 || seg == 0x1C || (seg >= 0x20 && seg <= 0x34)) && t == 2) ok = 0;
        if ((seg == 0x0E || seg == 0x0F || seg == 0x16) && t != 1) ok = 0;
        if ((seg == 0x0C || seg == 0x0D || seg == 0x19) && t != 2) ok = 0;
        if (seg == 0x10 && t != 0) ok = 0;
        if ((seg == 0x12 || seg == 0x13 || seg == 0x14) && t == 0) ok = 0;
        if (!ok) { if (seg == 0x0C || seg == 0x1C || (seg >= 0x20 && seg <= 0x24) || (seg >= 0x30 && seg <= 0x34)) f8(c); if (seg == 0x0C) f8(c); return; }
    }
    switch (seg) {
    case 0x03: wr(c, cod, t, fet(c, t)); return;                 /* LD r,# */
    case 0x04: push(c, t, v); return;
    case 0x05: wr(c, cod, t, pop(c, t)); return;
    case 0x06: wr(c, cod, t, ~v); pon(c, FH, 1); pon(c, FN, 1); return;   /* CPL */
    case 0x07: wr(c, cod, t, alu(c, O_SUB, t, 0, v)); return;   /* NEG */
    case 0x08: case 0x09: case 0x0A: case 0x0B: {               /* MUL MULS DIV DIVS rr,# */
        if (t == 2) return;
        uint8_t o = (uint8_t)(t == 0 ? (cod & ~1u) : (cod & ~3u));
        uint32_t x = fet(c, t), a = rd(c, o, t + 1);
        if (seg == 0x08) wr(c, o, t + 1, (a & masc(t)) * x);
        else if (seg == 0x09) wr(c, o, t + 1, (uint32_t)((t ? (int32_t)(int16_t)a : (int32_t)(int8_t)a) * (t ? (int32_t)(int16_t)x : (int32_t)(int8_t)x)));
        else wr(c, o, t + 1, divide(c, t, a, x, seg == 0x0B));
        c->ciclos += 12;
        return; }
    case 0x0C: { int16_t d = (int16_t)f16(c); push(c, 2, rd(c, cod, 2)); wr(c, cod, 2, XSP); XSP += (uint32_t)(int32_t)d; return; }   /* LINK */
    case 0x0D: XSP = rd(c, cod, 2); wr(c, cod, 2, pop(c, 2)); return;   /* UNLK */
    case 0x0E: case 0x0F: {                                      /* BS1F BS1B */
        uint32_t w = rd(c, cod, 1);
        if (!w) { pon(c, FV, 1); return; }
        pon(c, FV, 0);
        int b; if (seg == 0x0E) { b = 0; while (!(w >> b & 1)) b++; } else { b = 15; while (!(w >> b & 1)) b--; }
        wr(c, 0xE0, 0, (uint32_t)b);
        return; }
    case 0x10: {                                                 /* DAA */
        uint32_t a = v & 0xFF, ad = 0; int k = (c->sr & FC) != 0, h = (c->sr & FH) != 0, n = (c->sr & FN) != 0, nk = 0;
        if (h || (a & 15) > 9) ad |= 0x06;
        if (k || a > 0x99) { ad |= 0x60; nk = 1; }
        uint32_t x = n ? (a - ad) & 0xFF : (a + ad) & 0xFF;
        pon(c, FH, n ? (uint32_t)((a & 15) - (ad & 15)) > 15 : ((a & 15) + (ad & 15)) > 15);
        szp(c, x, 0); pon(c, FC, nk);
        wr(c, cod, 0, x);
        return; }
    case 0x12: if (t == 1) wr(c, cod, 1, v & 0xFF); else if (t == 2) wr(c, cod, 2, v & 0xFFFF); return;   /* EXTZ */
    case 0x13: if (t == 1) wr(c, cod, 1, (uint32_t)(int32_t)(int8_t)v & 0xFFFF); else if (t == 2) wr(c, cod, 2, (uint32_t)(int32_t)(int16_t)v); return;   /* EXTS */
    case 0x14: if (v & 1) wr(c, cod, t, v + 1); return;         /* PAA */
    case 0x16: { uint32_t x = 0; for (int i = 0; i < 16; i++) if (v >> i & 1) x |= 1u << (15 - i); wr(c, cod, 1, x); return; }   /* MIRR */
    case 0x19: {                                                 /* MULA rr */
        uint32_t *xde = tl_regl(c, 2), *xhl = tl_regl(c, 3);
        uint32_t p = (uint32_t)((int32_t)(int16_t)tl_lee16(c, *xde) * (int32_t)(int16_t)tl_lee16(c, *xhl));
        uint32_t x = rd(c, cod, 2), s = x + p;
        pon(c, FS, s >> 31); pon(c, FZ, !s); pon(c, FV, (~(x ^ p) & (x ^ s)) >> 31);
        wr(c, cod, 2, s); *xhl -= 2; c->ciclos += 16;
        return; }
    case 0x1C: {                                                 /* DJNZ */
        int8_t d = (int8_t)f8(c); uint32_t x = (v - 1) & masc(t); wr(c, cod, t, x);
        if (x) { c->pc = (c->pc + (uint32_t)(int32_t)d) & 0xFFFFFF; c->ciclos += 4; }
        return; }
    case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: {    /* ANDCF..STCF #,r */
        int b = f8(c) & 15; int x = (int)(v >> b) & 1, k = c->sr & FC;
        if (t == 0 && b >= 8) return;
        switch (seg) {
        case 0x20: pon(c, FC, k & x); break;
        case 0x21: pon(c, FC, k | x); break;
        case 0x22: pon(c, FC, k ^ x); break;
        case 0x23: pon(c, FC, x); break;
        default: wr(c, cod, t, (v & ~(1u << b)) | (uint32_t)k << b); break;
        }
        return; }
    case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x2C: {    /* ANDCF..STCF A,r */
        int b = (int)(REG_A(c) & 15); int x = (int)(v >> b) & 1, k = c->sr & FC;
        if (t == 0 && b >= 8) return;
        switch (seg) {
        case 0x28: pon(c, FC, k & x); break;
        case 0x29: pon(c, FC, k | x); break;
        case 0x2A: pon(c, FC, k ^ x); break;
        case 0x2B: pon(c, FC, x); break;
        default: wr(c, cod, t, (v & ~(1u << b)) | (uint32_t)k << b); break;
        }
        return; }
    case 0x2E: {                                                 /* LDC cr,r */
        uint8_t cr = f8(c); uint32_t x = rd(c, cod, t);
        if (cr < 0x10) c->dmas[cr >> 2] = x;
        else if (cr < 0x20) c->dmad[(cr - 0x10) >> 2] = x;
        else if (cr < 0x30) { if (cr & 2) c->dmam[(cr - 0x20) >> 2] = (uint8_t)x; else c->dmac[(cr - 0x20) >> 2] = (uint16_t)x; }
        return; }
    case 0x2F: {                                                 /* LDC r,cr */
        uint8_t cr = f8(c); uint32_t x = 0;
        if (cr < 0x10) x = c->dmas[cr >> 2];
        else if (cr < 0x20) x = c->dmad[(cr - 0x10) >> 2];
        else if (cr < 0x30) x = (cr & 2) ? c->dmam[(cr - 0x20) >> 2] : c->dmac[(cr - 0x20) >> 2];
        wr(c, cod, t, x);
        return; }
    case 0x30: case 0x31: case 0x32: case 0x33: case 0x34: {    /* RES SET CHG BIT TSET #,r */
        int b = f8(c) & 15; uint32_t m = 1u << b;
        switch (seg) {
        case 0x30: wr(c, cod, t, v & ~m); break;
        case 0x31: wr(c, cod, t, v | m); break;
        case 0x32: wr(c, cod, t, v ^ m); break;
        case 0x33: pon(c, FZ, !(v & m)); pon(c, FH, 1); pon(c, FN, 0); break;
        default: pon(c, FZ, !(v & m)); pon(c, FH, 1); pon(c, FN, 0); wr(c, cod, t, v | m); break;
        }
        return; }
    case 0x38: case 0x39: case 0x3A: case 0x3C: case 0x3D: case 0x3E: {   /* MINC MDEC */
        int paso = 1 << (seg & 3); uint32_t num = (uint32_t)f16(c) + (uint32_t)paso;
        if (t != 1 || !(num & 0xFFFF)) return;
        num &= 0xFFFF;
        if (seg < 0x3C) wr(c, cod, 1, (v % num) == num - (uint32_t)paso ? v - (num - (uint32_t)paso) : v + (uint32_t)paso);
        else wr(c, cod, 1, (v % num) == 0 ? v + (num - (uint32_t)paso) : v - (uint32_t)paso);
        return; }
    default: return;
    }
}

/* ---------------------------------------------------------------- una instruccion */
void tl_reinicia(struct tlcs900 *c, uint32_t pc)
{
    for (int b = 0; b < 4; b++) for (int r = 0; r < 4; r++) c->banco[b][r] = 0;
    for (int i = 0; i < 4; i++) { c->gpr[i] = 0; c->dmas[i] = c->dmad[i] = 0; c->dmac[i] = 0; c->dmam[i] = 0; }
    c->gpr[3] = 0x100; c->sr = 0xF800; c->f2 = 0; c->pc = pc & 0xFFFFFF; c->parado = 0;
}
void tl_interrupcion(struct tlcs900 *c, uint32_t vector, int nivel)
{
    push(c, 2, c->pc); push(c, 1, c->sr);
    int n = nivel < 7 ? nivel + 1 : 7;
    c->sr = (uint16_t)((c->sr & 0x8FFF) | n << 12);
    c->pc = vector & 0xFFFFFF; c->parado = 0;
}
static uint32_t dir_ext(struct tlcs900 *c, uint8_t pri)          /* la direccion de los prefijos C0-C5 (y Dx, Ex, Fx) */
{
    switch (pri & 7) {
    case 0: c->ciclos += 2; return f8(c);
    case 1: c->ciclos += 2; return f16(c);
    case 2: c->ciclos += 3; return f24(c);
    case 3: {
        uint8_t d = f8(c); c->ciclos += 5;
        if (d == 0x03) { uint8_t r32 = f8(c), r8 = f8(c); return rd(c, r32, 2) + (uint32_t)(int32_t)(int8_t)rd(c, r8, 0); }
        if (d == 0x07) { uint8_t r32 = f8(c), r16 = f8(c); return rd(c, r32, 2) + (uint32_t)(int32_t)(int16_t)rd(c, r16, 1); }
        if (d == 0x13) { int16_t dd = (int16_t)f16(c); return c->pc + (uint32_t)(int32_t)dd; }
        uint32_t a = rd(c, (uint8_t)(d & 0xFC), 2);
        if ((d & 3) == 1) a += (uint32_t)(int32_t)(int16_t)f16(c);
        return a; }
    case 4: { uint8_t d = f8(c); uint8_t r = (uint8_t)(d & 0xFC); uint32_t n = (d & 3) == 0 ? 1 : (d & 3) == 1 ? 2 : (d & 3) == 2 ? 4 : 0; wr(c, r, 2, rd(c, r, 2) - n); c->ciclos += 3; return rd(c, r, 2); }
    default: { uint8_t d = f8(c); uint8_t r = (uint8_t)(d & 0xFC); uint32_t n = (d & 3) == 0 ? 1 : (d & 3) == 1 ? 2 : (d & 3) == 2 ? 4 : 0; uint32_t a = rd(c, r, 2); wr(c, r, 2, a + n); c->ciclos += 3; return a; }
    }
}
int tl_paso(struct tlcs900 *c)
{
    if (c->parado) { c->ciclos = 8; return 8; }
    uint8_t p = f8(c);
    c->ciclos = 2;
    if (p >= 0x80 && p < 0xC0) {                                  /* (XRR) y (XRR+d8) */
        uint32_t mem = *tl_regl(c, p & 7);
        if (p & 8) { mem += (uint32_t)(int32_t)(int8_t)f8(c); c->ciclos += 2; }
        if (p < 0xB0) src(c, p, mem, (p >> 4) & 3); else dst(c, mem);
        return c->ciclos;
    }
    if (p >= 0xC0) {
        int t = (p >> 4) & 3;                                    /* C 0, D 1, E 2, F dst */
        int k = p & 0xF;
        if (k < 6) { uint32_t mem = dir_ext(c, p); if (p >= 0xF0) dst(c, mem); else src(c, p, mem, t); return c->ciclos; }
        if (p >= 0xF8) {                                          /* SWI */
            if ((p & 7) == 1) { push(c, 2, c->pc); c->pc = tl_lee32(c, 0xFFFE00 + ((rd(c, 0x31, 0) & 0x1F) << 2)) & 0xFFFFFF; }
            else if (c->swi) c->swi(c->ctx, p & 7);
            c->ciclos = 16; return 16;
        }
        if (p == 0xF7) { f8(c); uint8_t d = f8(c); f8(c); uint8_t s = f8(c); f8(c); tl_esc8(c, d, s); c->ciclos = 9; return 9; }   /* LDX */
        if (k == 6 || p == 0xF6) return c->ciclos;
        if (k == 7) { uint8_t cod = f8(c); reg(c, cod, t); return c->ciclos; }
        reg(c, cod_r(p & 7, t), t);
        return c->ciclos;
    }
    switch (p) {
    case 0x00: case 0x01: case 0x04: break;
    case 0x02: push(c, 1, c->sr); break;
    case 0x03: cambia_sr(c, (uint16_t)pop(c, 1)); break;
    case 0x05: c->parado = 1; break;
    case 0x06: { uint8_t n = f8(c) & 7; c->sr = (uint16_t)((c->sr & 0x8FFF) | n << 12); if (c->ei) c->ei(c->ctx); break; }
    case 0x07: { uint16_t s = (uint16_t)pop(c, 1); c->pc = pop(c, 2) & 0xFFFFFF; cambia_sr(c, s); c->ciclos = 12; break; }
    case 0x08: { uint8_t d = f8(c); uint8_t s = f8(c); tl_esc8(c, d, s); break; }
    case 0x09: push(c, 0, f8(c)); break;
    case 0x0A: { uint8_t d = f8(c); uint16_t s = f16(c); tl_esc16(c, d, s); break; }
    case 0x0B: push(c, 1, f16(c)); break;
    case 0x0C: c->sr = (uint16_t)((c->sr & ~0x300) | (((rfp(c) + 1) & 3) << 8)); break;
    case 0x0D: c->sr = (uint16_t)((c->sr & ~0x300) | (((rfp(c) - 1) & 3) << 8)); break;
    case 0x0E: c->pc = pop(c, 2) & 0xFFFFFF; c->ciclos = 9; break;
    case 0x0F: { int16_t d = (int16_t)f16(c); c->pc = pop(c, 2) & 0xFFFFFF; XSP += (uint32_t)(int32_t)d; c->ciclos = 9; break; }
    case 0x10: pon(c, FN, 0); pon(c, FV, 0); pon(c, FC, 0); break;
    case 0x11: pon(c, FH, 0); pon(c, FN, 0); pon(c, FC, 1); break;
    case 0x12: pon(c, FN, 0); pon(c, FC, !(c->sr & FC)); break;
    case 0x13: pon(c, FN, 0); pon(c, FC, !(c->sr & FZ)); break;
    case 0x14: push(c, 0, REG_A(c)); break;
    case 0x15: wr(c, 0xE0, 0, pop(c, 0)); break;
    case 0x16: { uint8_t f = (uint8_t)c->sr; c->sr = (uint16_t)((c->sr & 0xFF00) | c->f2); c->f2 = f; break; }
    case 0x17: c->sr = (uint16_t)((c->sr & ~0x300) | ((f8(c) & 3) << 8)); break;
    case 0x18: push(c, 0, c->sr & 0xFF); break;
    case 0x19: c->sr = (uint16_t)((c->sr & 0xFF00) | pop(c, 0)); break;
    case 0x1A: c->pc = f16(c); c->ciclos = 7; break;
    case 0x1B: c->pc = f24(c); c->ciclos = 7; break;
    case 0x1C: { uint32_t d = f16(c); push(c, 2, c->pc); c->pc = d; c->ciclos = 12; break; }
    case 0x1D: { uint32_t d = f24(c); push(c, 2, c->pc); c->pc = d; c->ciclos = 12; break; }
    case 0x1E: { int16_t d = (int16_t)f16(c); push(c, 2, c->pc); c->pc = (c->pc + (uint32_t)(int32_t)d) & 0xFFFFFF; c->ciclos = 12; break; }
    case 0x1F: if (c->hle) c->hle(c->ctx); c->ciclos = 8; break;
    default:
        if (p >= 0x20 && p < 0x28) wr(c, cod_r(p & 7, 0), 0, f8(c));
        else if (p < 0x30) push(c, 1, rd(c, cod_r(p & 7, 1), 1));
        else if (p < 0x38) wr(c, cod_r(p & 7, 1), 1, f16(c));
        else if (p < 0x40) { push(c, 2, rd(c, cod_r(p & 7, 2), 2)); c->ciclos = 5; }
        else if (p < 0x48) { wr(c, cod_r(p & 7, 2), 2, f32(c)); c->ciclos = 5; }
        else if (p < 0x50) wr(c, cod_r(p & 7, 1), 1, pop(c, 1));
        else if (p < 0x58) break;
        else if (p < 0x60) { wr(c, cod_r(p & 7, 2), 2, pop(c, 2)); c->ciclos = 6; }
        else if (p < 0x70) { int8_t d = (int8_t)f8(c); if (condicion(c, p & 15)) { c->pc = (c->pc + (uint32_t)(int32_t)d) & 0xFFFFFF; c->ciclos = 8; } else c->ciclos = 4; }
        else { int16_t d = (int16_t)f16(c); if (condicion(c, p & 15)) { c->pc = (c->pc + (uint32_t)(int32_t)d) & 0xFFFFFF; c->ciclos = 8; } else c->ciclos = 4; }
        break;
    }
    return c->ciclos;
}
