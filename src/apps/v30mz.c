/* SOMA_709_WONDERSWAN: el NEC V30MZ (ver v30mz.h) */
#include "v30mz.h"

#define AX c->r[V_AX]
#define CX c->r[V_CX]
#define DX c->r[V_DX]
#define SP c->r[V_SP]
#define FL c->f

static uint32_t lin(uint16_t seg, uint16_t off) { return (((uint32_t)seg << 4) + off) & 0xFFFFF; }
static uint8_t rb(struct v30 *c, uint16_t seg, uint16_t off) { return c->lee(c->ctx, lin(seg, off)); }
static uint16_t rw(struct v30 *c, uint16_t seg, uint16_t off) { uint16_t l = rb(c, seg, off); return (uint16_t)(l | rb(c, seg, (uint16_t)(off + 1)) << 8); }
static void wb(struct v30 *c, uint16_t seg, uint16_t off, uint8_t v) { c->esc(c->ctx, lin(seg, off), v); }
static void ww(struct v30 *c, uint16_t seg, uint16_t off, uint16_t v) { wb(c, seg, off, (uint8_t)v); wb(c, seg, (uint16_t)(off + 1), (uint8_t)(v >> 8)); }
static uint8_t f8(struct v30 *c) { return rb(c, c->s[V_CS], c->ip++); }
static uint16_t f16(struct v30 *c) { uint16_t l = f8(c); return (uint16_t)(l | f8(c) << 8); }
static void push(struct v30 *c, uint16_t v) { SP = (uint16_t)(SP - 2); ww(c, c->s[V_SS], SP, v); }
static uint16_t pop(struct v30 *c) { uint16_t v = rw(c, c->s[V_SS], SP); SP = (uint16_t)(SP + 2); return v; }
static int paridad(uint8_t v) { v ^= v >> 4; v ^= v >> 2; v ^= v >> 1; return !(v & 1); }
static uint16_t flags_lee(const struct v30 *c) { return (uint16_t)((c->f & 0x0FD5) | 0xF002); }

void v30_reinicia(struct v30 *c)
{
    for (int i = 0; i < 8; i++) c->r[i] = 0;
    c->s[V_ES] = c->s[V_SS] = c->s[V_DS] = 0; c->s[V_CS] = 0xFFFF; c->ip = 0;
    c->f = 0xF002; c->parado = 0; c->sti_espera = 0;
}
void v30_int(struct v30 *c, uint8_t n)
{
    push(c, flags_lee(c)); push(c, c->s[V_CS]); push(c, c->ip);
    c->f &= (uint16_t)~(VF_I | VF_T);
    c->ip = rw(c, 0, (uint16_t)(n * 4)); c->s[V_CS] = rw(c, 0, (uint16_t)(n * 4 + 2));
}

/* ---------------------------------------------------------------- las banderas de la aritmetica */
static void szp(struct v30 *c, uint32_t r, int w)
{
    uint32_t m = w ? 0xFFFF : 0xFF;
    c->f = (uint16_t)((c->f & ~(VF_S | VF_Z | VF_P)) | ((r & m) == 0 ? VF_Z : 0) | ((r & (w ? 0x8000 : 0x80)) ? VF_S : 0) | (paridad((uint8_t)r) ? VF_P : 0));
}
static uint32_t alu(struct v30 *c, int op, uint32_t a, uint32_t b, int w)
{
    uint32_t m = w ? 0xFFFF : 0xFF, sb = w ? 0x8000 : 0x80, r, cin = (c->f & VF_C) ? 1 : 0;
    switch (op) {
    case 0: case 2:                                                      /* ADD, ADC */
        if (op == 0) cin = 0;
        r = a + b + cin;
        c->f = (uint16_t)((c->f & ~(VF_C | VF_O | VF_A)) | ((r > m) ? VF_C : 0) | (((a ^ r) & (b ^ r) & sb) ? VF_O : 0) | (((a ^ b ^ r) & 0x10) ? VF_A : 0));
        break;
    case 3: case 5: case 7:                                              /* SBB, SUB, CMP */
        if (op != 3) cin = 0;
        r = a - b - cin;
        c->f = (uint16_t)((c->f & ~(VF_C | VF_O | VF_A)) | ((b + cin > a) ? VF_C : 0) | (((a ^ b) & (a ^ r) & sb) ? VF_O : 0) | (((a ^ b ^ r) & 0x10) ? VF_A : 0));
        break;
    case 1: r = a | b; c->f &= (uint16_t)~(VF_C | VF_O | VF_A); break;
    case 4: r = a & b; c->f &= (uint16_t)~(VF_C | VF_O | VF_A); break;
    default: r = a ^ b; c->f &= (uint16_t)~(VF_C | VF_O | VF_A); break;
    }
    r &= m; szp(c, r, w);
    return r;
}
static uint32_t incdec(struct v30 *c, uint32_t a, int dec, int w)
{
    uint32_t m = w ? 0xFFFF : 0xFF, sb = w ? 0x8000 : 0x80, r = (dec ? a - 1 : a + 1) & m;
    c->f = (uint16_t)((c->f & ~(VF_O | VF_A)) | ((dec ? (a == sb) : (r == sb)) ? VF_O : 0) | (((a ^ r) & 0x10) ? VF_A : 0));
    szp(c, r, w);
    return r;
}
static uint32_t rot(struct v30 *c, int op, uint32_t v, int n, int w)
{
    uint32_t m = w ? 0xFFFF : 0xFF, bits = w ? 16 : 8, sb = w ? 0x8000 : 0x80;
    n &= 0x1F;
    if (!n) return v;
    for (int i = 0; i < n; i++) {
        uint32_t cf;
        switch (op) {
        case 0: cf = (v & sb) != 0; v = ((v << 1) | cf) & m; break;                                   /* ROL */
        case 1: cf = v & 1; v = (v >> 1) | (cf ? sb : 0); break;                                      /* ROR */
        case 2: cf = (v & sb) != 0; v = ((v << 1) | ((c->f & VF_C) ? 1 : 0)) & m; break;               /* RCL */
        case 3: cf = v & 1; v = (v >> 1) | ((c->f & VF_C) ? sb : 0); break;                          /* RCR */
        case 4: case 6: cf = (v & sb) != 0; v = (v << 1) & m; break;                                  /* SHL */
        case 5: cf = v & 1; v >>= 1; break;                                                           /* SHR */
        default: cf = v & 1; v = (v >> 1) | (v & sb); break;                                          /* SAR */
        }
        c->f = (uint16_t)((c->f & ~VF_C) | (cf ? VF_C : 0));
    }
    (void)bits;
    int cf = (c->f & VF_C) != 0, msb = (v & sb) != 0, msb2 = (v & (sb >> 1)) != 0;
    int of;
    switch (op) {
    case 0: case 2: case 4: case 6: of = msb ^ cf; break;
    case 1: case 3: of = msb ^ msb2; break;
    case 5: of = 0; break;
    default: of = 0; break;
    }
    c->f = (uint16_t)((c->f & ~VF_O) | (of ? VF_O : 0));
    if (op >= 4) szp(c, v, w);
    return v;
}

/* ---------------------------------------------------------------- ModRM */
struct modrm { int mod, reg, rm; uint16_t seg, off; };
static int seg_pref;                    /* -1 sin prefijo (de una sola instruccion: no se guarda) */
static void decodifica(struct v30 *c, struct modrm *d)
{
    uint8_t b = f8(c);
    d->mod = b >> 6; d->reg = (b >> 3) & 7; d->rm = b & 7;
    if (d->mod == 3) return;
    uint16_t off = 0; int seg = V_DS;
    switch (d->rm) {
    case 0: off = (uint16_t)(c->r[V_BX] + c->r[V_SI]); break;
    case 1: off = (uint16_t)(c->r[V_BX] + c->r[V_DI]); break;
    case 2: off = (uint16_t)(c->r[V_BP] + c->r[V_SI]); seg = V_SS; break;
    case 3: off = (uint16_t)(c->r[V_BP] + c->r[V_DI]); seg = V_SS; break;
    case 4: off = c->r[V_SI]; break;
    case 5: off = c->r[V_DI]; break;
    case 6: if (d->mod == 0) off = f16(c); else { off = c->r[V_BP]; seg = V_SS; } break;
    default: off = c->r[V_BX]; break;
    }
    if (d->mod == 1) off = (uint16_t)(off + (int8_t)f8(c));
    else if (d->mod == 2) off = (uint16_t)(off + f16(c));
    d->seg = c->s[seg_pref >= 0 ? seg_pref : seg]; d->off = off;
}
static uint8_t reg8(struct v30 *c, int i) { uint16_t v = c->r[i & 3]; return (uint8_t)((i & 4) ? v >> 8 : v); }
static void set8(struct v30 *c, int i, uint8_t v) { uint16_t *r = &c->r[i & 3]; *r = (i & 4) ? (uint16_t)((*r & 0x00FF) | v << 8) : (uint16_t)((*r & 0xFF00) | v); }
static uint32_t lee_rm(struct v30 *c, const struct modrm *d, int w)
{
    if (d->mod == 3) return w ? c->r[d->rm] : reg8(c, d->rm);
    return w ? rw(c, d->seg, d->off) : rb(c, d->seg, d->off);
}
static void esc_rm(struct v30 *c, const struct modrm *d, int w, uint32_t v)
{
    if (d->mod == 3) { if (w) c->r[d->rm] = (uint16_t)v; else set8(c, d->rm, (uint8_t)v); return; }
    if (w) ww(c, d->seg, d->off, (uint16_t)v); else wb(c, d->seg, d->off, (uint8_t)v);
}
static uint32_t lee_reg(struct v30 *c, int i, int w) { return w ? c->r[i] : reg8(c, i); }
static void esc_reg(struct v30 *c, int i, int w, uint32_t v) { if (w) c->r[i] = (uint16_t)v; else set8(c, i, (uint8_t)v); }

static int cond(const struct v30 *c, int n)
{
    uint16_t f = c->f; int r;
    switch (n >> 1) {
    case 0: r = (f & VF_O) != 0; break;
    case 1: r = (f & VF_C) != 0; break;
    case 2: r = (f & VF_Z) != 0; break;
    case 3: r = (f & (VF_C | VF_Z)) != 0; break;
    case 4: r = (f & VF_S) != 0; break;
    case 5: r = (f & VF_P) != 0; break;
    case 6: r = ((f & VF_S) != 0) != ((f & VF_O) != 0); break;
    default: r = (f & VF_Z) || (((f & VF_S) != 0) != ((f & VF_O) != 0)); break;
    }
    return (n & 1) ? !r : r;
}

/* ---------------------------------------------------------------- las de cadena */
static int cadena(struct v30 *c, uint8_t op, int rep, uint16_t ip0)
{
    int w = op & 1, paso = (c->f & VF_D) ? -(1 + w) : (1 + w), ciclos = 0;
    uint16_t sseg = c->s[seg_pref >= 0 ? seg_pref : V_DS];
    for (;;) {
        if (rep && !CX) break;
        uint32_t a, b;
        switch (op) {
        case 0xA4: case 0xA5: a = w ? rw(c, sseg, c->r[V_SI]) : rb(c, sseg, c->r[V_SI]); if (w) ww(c, c->s[V_ES], c->r[V_DI], (uint16_t)a); else wb(c, c->s[V_ES], c->r[V_DI], (uint8_t)a);
                              c->r[V_SI] = (uint16_t)(c->r[V_SI] + paso); c->r[V_DI] = (uint16_t)(c->r[V_DI] + paso); break;
        case 0xA6: case 0xA7: a = w ? rw(c, sseg, c->r[V_SI]) : rb(c, sseg, c->r[V_SI]); b = w ? rw(c, c->s[V_ES], c->r[V_DI]) : rb(c, c->s[V_ES], c->r[V_DI]);
                              alu(c, 7, a, b, w); c->r[V_SI] = (uint16_t)(c->r[V_SI] + paso); c->r[V_DI] = (uint16_t)(c->r[V_DI] + paso); break;
        case 0xAA: case 0xAB: if (w) ww(c, c->s[V_ES], c->r[V_DI], AX); else wb(c, c->s[V_ES], c->r[V_DI], (uint8_t)AX); c->r[V_DI] = (uint16_t)(c->r[V_DI] + paso); break;
        case 0xAC: case 0xAD: if (w) AX = rw(c, sseg, c->r[V_SI]); else set8(c, 0, rb(c, sseg, c->r[V_SI])); c->r[V_SI] = (uint16_t)(c->r[V_SI] + paso); break;
        case 0xAE: case 0xAF: b = w ? rw(c, c->s[V_ES], c->r[V_DI]) : rb(c, c->s[V_ES], c->r[V_DI]); alu(c, 7, w ? AX : (AX & 0xFF), b, w); c->r[V_DI] = (uint16_t)(c->r[V_DI] + paso); break;
        case 0x6C: case 0x6D: { uint8_t v = c->ent(c->ctx, DX); wb(c, c->s[V_ES], c->r[V_DI], v); if (w) wb(c, c->s[V_ES], (uint16_t)(c->r[V_DI] + 1), c->ent(c->ctx, (uint16_t)(DX + 1))); c->r[V_DI] = (uint16_t)(c->r[V_DI] + paso); break; }
        default: { c->sal(c->ctx, DX, rb(c, sseg, c->r[V_SI])); if (w) c->sal(c->ctx, (uint16_t)(DX + 1), rb(c, sseg, (uint16_t)(c->r[V_SI] + 1))); c->r[V_SI] = (uint16_t)(c->r[V_SI] + paso); break; }
        }
        ciclos += 3;
        if (!rep) break;
        CX--;
        if ((op & 0xF6) == 0xA6) {                                       /* CMPS y SCAS: REPE / REPNE */
            int z = (c->f & VF_Z) != 0;
            if ((rep == 0xF3 && !z) || (rep == 0xF2 && z)) break;
        }
        if (ciclos > 20000 && CX) { c->ip = ip0; break; }               /* se sigue en el paso siguiente (las interrupciones) */
    }
    return ciclos + 2;
}

/* ---------------------------------------------------------------- una instruccion */
static int ejecuta(struct v30 *c)
{
    int rep = 0; seg_pref = -1;
    uint16_t ip0 = c->ip;
    uint8_t op;
    for (;;) {                                                           /* los prefijos */
        op = f8(c);
        if (op == 0x26) seg_pref = V_ES; else if (op == 0x2E) seg_pref = V_CS; else if (op == 0x36) seg_pref = V_SS; else if (op == 0x3E) seg_pref = V_DS;
        else if (op == 0xF2 || op == 0xF3) rep = op;
        else if (op == 0xF0) { }
        else break;
        if (c->ip - ip0 > 8) break;
    }
    struct modrm d; uint32_t a, b, r; int w = op & 1;
    if (op < 0x40 && (op & 7) < 6) {                                    /* ADD OR ADC SBB AND SUB XOR CMP */
        int alu_op = op >> 3;
        switch (op & 7) {
        case 0: case 1: decodifica(c, &d); a = lee_rm(c, &d, w); b = lee_reg(c, d.reg, w); r = alu(c, alu_op, a, b, w); if (alu_op != 7) esc_rm(c, &d, w, r); return d.mod == 3 ? 1 : 3;
        case 2: case 3: decodifica(c, &d); a = lee_reg(c, d.reg, w); b = lee_rm(c, &d, w); r = alu(c, alu_op, a, b, w); if (alu_op != 7) esc_reg(c, d.reg, w, r); return d.mod == 3 ? 1 : 2;
        case 4: b = f8(c); r = alu(c, alu_op, AX & 0xFF, b, 0); if (alu_op != 7) set8(c, 0, (uint8_t)r); return 1;
        default: b = f16(c); r = alu(c, alu_op, AX, b, 1); if (alu_op != 7) AX = (uint16_t)r; return 1;
        }
    }
    switch (op) {
    case 0x06: push(c, c->s[V_ES]); return 2;
    case 0x07: c->s[V_ES] = pop(c); return 3;
    case 0x0E: push(c, c->s[V_CS]); return 2;
    case 0x16: push(c, c->s[V_SS]); return 2;
    case 0x17: c->s[V_SS] = pop(c); c->sti_espera = 1; return 3;
    case 0x1E: push(c, c->s[V_DS]); return 2;
    case 0x1F: c->s[V_DS] = pop(c); return 3;
    case 0x27: case 0x2F: {                                              /* DAA, DAS */
        uint8_t al = (uint8_t)AX, cf = (c->f & VF_C) != 0, viejo = al;
        if ((al & 15) > 9 || (c->f & VF_A)) { al = (uint8_t)(op == 0x27 ? al + 6 : al - 6); c->f |= VF_A; } else c->f &= (uint16_t)~VF_A;
        if (viejo > 0x99 || cf) { al = (uint8_t)(op == 0x27 ? al + 0x60 : al - 0x60); c->f |= VF_C; } else c->f &= (uint16_t)~VF_C;
        set8(c, 0, al); szp(c, al, 0); return 10;
    }
    case 0x37: case 0x3F: {                                              /* AAA, AAS */
        if ((AX & 15) > 9 || (c->f & VF_A)) {
            if (op == 0x37) AX = (uint16_t)(AX + 0x106);
            else AX = (uint16_t)((((AX >> 8) - 1) & 0xFF) << 8 | ((AX - 6) & 0xFF));
            c->f |= VF_A | VF_C;
        } else c->f &= (uint16_t)~(VF_A | VF_C);
        AX &= 0xFF0F; return 9;
    }
    case 0x60: { uint16_t s = SP; for (int i = 0; i < 8; i++) push(c, i == V_SP ? s : c->r[i]); return 9; }
    case 0x61: for (int i = 7; i >= 0; i--) { uint16_t v = pop(c); if (i != V_SP) c->r[i] = v; } return 8;
    case 0x62: { decodifica(c, &d); int16_t lo = (int16_t)rw(c, d.seg, d.off), hi = (int16_t)rw(c, d.seg, (uint16_t)(d.off + 2)), v = (int16_t)c->r[d.reg];
                 if (v < lo || v > hi) { c->ip = ip0; v30_int(c, 5); } return 12; }
    case 0x68: push(c, f16(c)); return 1;
    case 0x6A: push(c, (uint16_t)(int16_t)(int8_t)f8(c)); return 1;
    case 0x69: case 0x6B: {
        decodifica(c, &d); int32_t x = (int16_t)lee_rm(c, &d, 1), y = op == 0x69 ? (int16_t)f16(c) : (int8_t)f8(c), p = x * y;
        c->r[d.reg] = (uint16_t)p;
        if (p < -32768 || p > 32767) c->f |= VF_C | VF_O; else c->f &= (uint16_t)~(VF_C | VF_O);
        return 3;
    }
    case 0x6C: case 0x6D: case 0x6E: case 0x6F: return cadena(c, op, rep, ip0);
    case 0x84: case 0x85: decodifica(c, &d); alu(c, 4, lee_rm(c, &d, w), lee_reg(c, d.reg, w), w); return d.mod == 3 ? 1 : 2;
    case 0x86: case 0x87: decodifica(c, &d); a = lee_rm(c, &d, w); esc_rm(c, &d, w, lee_reg(c, d.reg, w)); esc_reg(c, d.reg, w, a); return 3;
    case 0x88: case 0x89: decodifica(c, &d); esc_rm(c, &d, w, lee_reg(c, d.reg, w)); return 1;
    case 0x8A: case 0x8B: decodifica(c, &d); esc_reg(c, d.reg, w, lee_rm(c, &d, w)); return 1;
    case 0x8C: decodifica(c, &d); esc_rm(c, &d, 1, c->s[d.reg & 3]); return 1;
    case 0x8D: decodifica(c, &d); c->r[d.reg] = d.off; return 1;
    case 0x8E: decodifica(c, &d); c->s[d.reg & 3] = (uint16_t)lee_rm(c, &d, 1); if ((d.reg & 3) == V_SS) c->sti_espera = 1; return 2;
    case 0x8F: decodifica(c, &d); esc_rm(c, &d, 1, pop(c)); return 2;
    case 0x98: AX = (uint16_t)(int16_t)(int8_t)AX; return 1;
    case 0x99: DX = (AX & 0x8000) ? 0xFFFF : 0; return 1;
    case 0x9A: { uint16_t o = f16(c), s = f16(c); push(c, c->s[V_CS]); push(c, c->ip); c->ip = o; c->s[V_CS] = s; return 10; }
    case 0x9B: return 1;
    case 0x9C: push(c, flags_lee(c)); return 2;
    case 0x9D: c->f = (uint16_t)(pop(c) | 0xF002); return 3;
    case 0x9E: c->f = (uint16_t)((c->f & 0xFF00) | ((AX >> 8) & 0xD5) | 2); return 4;
    case 0x9F: set8(c, 4, (uint8_t)flags_lee(c)); return 2;
    case 0xA0: case 0xA1: { uint16_t o = f16(c); uint16_t s = c->s[seg_pref >= 0 ? seg_pref : V_DS]; if (w) AX = rw(c, s, o); else set8(c, 0, rb(c, s, o)); return 1; }
    case 0xA2: case 0xA3: { uint16_t o = f16(c); uint16_t s = c->s[seg_pref >= 0 ? seg_pref : V_DS]; if (w) ww(c, s, o, AX); else wb(c, s, o, (uint8_t)AX); return 1; }
    case 0xA4: case 0xA5: case 0xA6: case 0xA7: case 0xAA: case 0xAB: case 0xAC: case 0xAD: case 0xAE: case 0xAF: return cadena(c, op, rep, ip0);
    case 0xA8: alu(c, 4, AX & 0xFF, f8(c), 0); return 1;
    case 0xA9: alu(c, 4, AX, f16(c), 1); return 1;
    case 0xC0: case 0xC1: case 0xD0: case 0xD1: case 0xD2: case 0xD3: {
        decodifica(c, &d); int n = op < 0xD0 ? f8(c) : op < 0xD2 ? 1 : (CX & 0xFF);
        esc_rm(c, &d, w, rot(c, d.reg, lee_rm(c, &d, w), n, w)); return 3;
    }
    case 0xC2: { uint16_t n = f16(c); c->ip = pop(c); SP = (uint16_t)(SP + n); return 6; }
    case 0xC3: c->ip = pop(c); return 6;
    case 0xC4: case 0xC5: decodifica(c, &d); c->r[d.reg] = rw(c, d.seg, d.off); c->s[op == 0xC4 ? V_ES : V_DS] = rw(c, d.seg, (uint16_t)(d.off + 2)); return 6;
    case 0xC6: case 0xC7: decodifica(c, &d); esc_rm(c, &d, w, w ? f16(c) : f8(c)); return 1;
    case 0xC8: {                                                         /* ENTER */
        uint16_t tam = f16(c); uint8_t nivel = f8(c) & 31;
        push(c, c->r[V_BP]); uint16_t marco = SP;
        for (int i = 1; i < nivel; i++) { c->r[V_BP] = (uint16_t)(c->r[V_BP] - 2); push(c, rw(c, c->s[V_SS], c->r[V_BP])); }
        if (nivel) push(c, marco);
        c->r[V_BP] = marco; SP = (uint16_t)(SP - tam); return 8;
    }
    case 0xC9: SP = c->r[V_BP]; c->r[V_BP] = pop(c); return 2;
    case 0xCA: { uint16_t n = f16(c); c->ip = pop(c); c->s[V_CS] = pop(c); SP = (uint16_t)(SP + n); return 9; }
    case 0xCB: c->ip = pop(c); c->s[V_CS] = pop(c); return 8;
    case 0xCC: v30_int(c, 3); return 9;
    case 0xCD: v30_int(c, f8(c)); return 10;
    case 0xCE: if (c->f & VF_O) { v30_int(c, 4); return 13; } return 6;
    case 0xCF: c->ip = pop(c); c->s[V_CS] = pop(c); c->f = (uint16_t)(pop(c) | 0xF002); return 10;
    case 0xD4: { uint8_t base = f8(c); if (!base) { v30_int(c, 0); return 16; } uint8_t al = (uint8_t)AX; AX = (uint16_t)((al / base) << 8 | (al % base)); szp(c, AX & 0xFF, 0); return 16; }
    case 0xD5: { uint8_t base = f8(c); uint8_t al = (uint8_t)(((AX >> 8) * base + AX) & 0xFF); AX = al; szp(c, al, 0); return 6; }
    case 0xD6: set8(c, 0, (c->f & VF_C) ? 0xFF : 0); return 3;
    case 0xD7: set8(c, 0, rb(c, c->s[seg_pref >= 0 ? seg_pref : V_DS], (uint16_t)(c->r[V_BX] + (AX & 0xFF)))); return 5;
    case 0xD8: case 0xD9: case 0xDA: case 0xDB: case 0xDC: case 0xDD: case 0xDE: case 0xDF: decodifica(c, &d); return 1;   /* sin coprocesador */
    case 0xE0: case 0xE1: case 0xE2: { int8_t dd = (int8_t)f8(c); CX--; int z = (c->f & VF_Z) != 0;
        if (CX && (op == 0xE2 || (op == 0xE1 && z) || (op == 0xE0 && !z))) { c->ip = (uint16_t)(c->ip + dd); return 6; } return 3; }
    case 0xE3: { int8_t dd = (int8_t)f8(c); if (!CX) { c->ip = (uint16_t)(c->ip + dd); return 4; } return 1; }
    case 0xE4: set8(c, 0, c->ent(c->ctx, f8(c))); return 6;
    case 0xE5: { uint8_t p = f8(c); AX = (uint16_t)(c->ent(c->ctx, p) | c->ent(c->ctx, (uint16_t)(p + 1)) << 8); return 6; }
    case 0xE6: c->sal(c->ctx, f8(c), (uint8_t)AX); return 6;
    case 0xE7: { uint8_t p = f8(c); c->sal(c->ctx, p, (uint8_t)AX); c->sal(c->ctx, (uint16_t)(p + 1), (uint8_t)(AX >> 8)); return 6; }
    case 0xE8: { int16_t dd = (int16_t)f16(c); push(c, c->ip); c->ip = (uint16_t)(c->ip + dd); return 5; }
    case 0xE9: { int16_t dd = (int16_t)f16(c); c->ip = (uint16_t)(c->ip + dd); return 4; }
    case 0xEA: { uint16_t o = f16(c), s = f16(c); c->ip = o; c->s[V_CS] = s; return 7; }
    case 0xEB: { int8_t dd = (int8_t)f8(c); c->ip = (uint16_t)(c->ip + dd); return 4; }
    case 0xEC: set8(c, 0, c->ent(c->ctx, DX)); return 6;
    case 0xED: AX = (uint16_t)(c->ent(c->ctx, DX) | c->ent(c->ctx, (uint16_t)(DX + 1)) << 8); return 6;
    case 0xEE: c->sal(c->ctx, DX, (uint8_t)AX); return 6;
    case 0xEF: c->sal(c->ctx, DX, (uint8_t)AX); c->sal(c->ctx, (uint16_t)(DX + 1), (uint8_t)(AX >> 8)); return 6;
    case 0xF4: c->parado = 1; return 9;
    case 0xF5: c->f ^= VF_C; return 4;
    case 0xF6: case 0xF7: {
        decodifica(c, &d); a = lee_rm(c, &d, w);
        switch (d.reg) {
        case 0: case 1: alu(c, 4, a, w ? f16(c) : f8(c), w); return 1;
        case 2: esc_rm(c, &d, w, ~a & (w ? 0xFFFF : 0xFF)); return 1;
        case 3: r = alu(c, 5, 0, a, w); esc_rm(c, &d, w, r); if (a) c->f |= VF_C; else c->f &= (uint16_t)~VF_C; return 1;
        case 4:                                                          /* MUL */
            if (w) { uint32_t p = (uint32_t)AX * a; AX = (uint16_t)p; DX = (uint16_t)(p >> 16); if (DX) c->f |= VF_C | VF_O; else c->f &= (uint16_t)~(VF_C | VF_O); }
            else { uint16_t p = (uint16_t)((AX & 0xFF) * a); AX = p; if (p >> 8) c->f |= VF_C | VF_O; else c->f &= (uint16_t)~(VF_C | VF_O); }
            return 3;
        case 5:                                                          /* IMUL */
            if (w) { int32_t p = (int32_t)(int16_t)AX * (int16_t)a; AX = (uint16_t)p; DX = (uint16_t)((uint32_t)p >> 16); if (p < -32768 || p > 32767) c->f |= VF_C | VF_O; else c->f &= (uint16_t)~(VF_C | VF_O); }
            else { int16_t p = (int16_t)((int8_t)AX * (int8_t)a); AX = (uint16_t)p; if (p < -128 || p > 127) c->f |= VF_C | VF_O; else c->f &= (uint16_t)~(VF_C | VF_O); }
            return 3;
        case 6:                                                          /* DIV */
            if (!a) { v30_int(c, 0); return 16; }
            if (w) { uint32_t n = (uint32_t)DX << 16 | AX, q = n / a; if (q > 0xFFFF) { v30_int(c, 0); return 16; } AX = (uint16_t)q; DX = (uint16_t)(n % a); }
            else { uint16_t n = AX, q = (uint16_t)(n / a); if (q > 0xFF) { v30_int(c, 0); return 16; } AX = (uint16_t)((n % a) << 8 | q); }
            return w ? 24 : 15;
        default:                                                         /* IDIV */
            if (!a) { v30_int(c, 0); return 16; }
            if (w) { int32_t n = (int32_t)((uint32_t)DX << 16 | AX), dv = (int16_t)a; if (n == INT32_MIN && dv == -1) { v30_int(c, 0); return 16; } int32_t q = n / dv; if (q < -32768 || q > 32767) { v30_int(c, 0); return 16; } AX = (uint16_t)q; DX = (uint16_t)(n % dv); }
            else { int16_t n = (int16_t)AX, dv = (int8_t)a; int16_t q = (int16_t)(n / dv); if (q < -128 || q > 127) { v30_int(c, 0); return 16; } AX = (uint16_t)((uint8_t)(n % dv) << 8 | (uint8_t)q); }
            return w ? 24 : 17;
        }
    }
    case 0xF8: c->f &= (uint16_t)~VF_C; return 4;
    case 0xF9: c->f |= VF_C; return 4;
    case 0xFA: c->f &= (uint16_t)~VF_I; return 4;
    case 0xFB: if (!(c->f & VF_I)) c->sti_espera = 1; c->f |= VF_I; return 4;
    case 0xFC: c->f &= (uint16_t)~VF_D; return 4;
    case 0xFD: c->f |= VF_D; return 4;
    case 0xFE: case 0xFF:
        decodifica(c, &d);
        switch (d.reg) {
        case 0: case 1: esc_rm(c, &d, w, incdec(c, lee_rm(c, &d, w), d.reg, w)); return 1;
        case 2: if (!w) return 1; a = lee_rm(c, &d, 1); push(c, c->ip); c->ip = (uint16_t)a; return 5;
        case 3: if (!w || d.mod == 3) return 1; { uint16_t o = rw(c, d.seg, d.off), s = rw(c, d.seg, (uint16_t)(d.off + 2)); push(c, c->s[V_CS]); push(c, c->ip); c->ip = o; c->s[V_CS] = s; } return 12;
        case 4: if (!w) return 1; c->ip = (uint16_t)lee_rm(c, &d, 1); return 5;
        case 5: if (!w || d.mod == 3) return 1; { uint16_t o = rw(c, d.seg, d.off), s = rw(c, d.seg, (uint16_t)(d.off + 2)); c->ip = o; c->s[V_CS] = s; } return 10;
        case 6: if (!w) return 1; push(c, (uint16_t)lee_rm(c, &d, 1)); return 2;
        default: return 1;
        }
    default: break;
    }
    if (op >= 0x40 && op < 0x50) { c->r[op & 7] = (uint16_t)incdec(c, c->r[op & 7], op >= 0x48, 1); return 1; }
    if (op >= 0x50 && op < 0x58) { push(c, c->r[op & 7]); return 1; }   /* PUSH SP guarda el de antes, como el 186 */
    if (op >= 0x58 && op < 0x60) { c->r[op & 7] = pop(c); return 1; }
    if (op >= 0x70 && op < 0x80) { int8_t dd = (int8_t)f8(c); if (cond(c, op & 15)) { c->ip = (uint16_t)(c->ip + dd); return 4; } return 1; }
    if (op >= 0x80 && op <= 0x83) {                                      /* el grupo 1 */
        decodifica(c, &d); a = lee_rm(c, &d, w);
        b = op == 0x81 ? f16(c) : op == 0x83 ? (uint16_t)(int16_t)(int8_t)f8(c) : f8(c);
        r = alu(c, d.reg, a, b, w);
        if (d.reg != 7) esc_rm(c, &d, w, r);
        return d.mod == 3 ? 1 : 3;
    }
    if (op >= 0x90 && op < 0x98) { uint16_t t = AX; AX = c->r[op & 7]; c->r[op & 7] = t; return 3; }
    if (op >= 0xB0 && op < 0xB8) { set8(c, op & 7, f8(c)); return 1; }
    if (op >= 0xB8 && op < 0xC0) { c->r[op & 7] = f16(c); return 1; }
    return 1;                                                            /* las que no existen: nada */
}
int v30_paso(struct v30 *c)
{
    if (c->irq && (c->f & VF_I) && !c->sti_espera) {
        c->parado = 0;
        v30_int(c, c->irq_vec);
        return 32;
    }
    c->sti_espera = 0;
    if (c->parado) return 4;
    return ejecuta(c);
}
