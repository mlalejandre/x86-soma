/* SOMA_379_NES: ver cpu6502.h */
#include "cpu6502.h"

static const uint8_t CICLOS[256] = {
    7,6,2,8,3,3,5,5,3,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
    6,6,2,8,3,3,5,5,4,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
    6,6,2,8,3,3,5,5,3,2,2,2,3,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
    6,6,2,8,3,3,5,5,4,2,2,2,5,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
    2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4, 2,6,2,6,4,4,4,4,2,5,2,5,5,5,5,5,
    2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4, 2,5,2,5,4,4,4,4,2,4,2,4,4,4,4,4,
    2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
    2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7 };

#define LEE(a) c->lee(c->ctx, (uint16_t)(a))
#define ESC(a, v) c->esc(c->ctx, (uint16_t)(a), (uint8_t)(v))
static int g_cruce;                                   /* la ultima direccion cruzo de pagina */

static uint8_t sig(struct c6502 *c) { return LEE(c->pc++); }
static uint16_t sig16(struct c6502 *c) { uint8_t l = sig(c); return (uint16_t)(l | sig(c) << 8); }
static void push(struct c6502 *c, uint8_t v) { ESC(0x100 | c->s, v); c->s--; }
static uint8_t pop(struct c6502 *c) { c->s++; return LEE(0x100 | c->s); }
static void nz(struct c6502 *c, uint8_t v) { c->p = (uint8_t)((c->p & ~(C6_N | C6_Z)) | (v & 0x80) | (v ? 0 : C6_Z)); }

/* modos de direccionamiento */
static uint16_t zp(struct c6502 *c) { return sig(c); }
static uint16_t zpx(struct c6502 *c) { return (uint8_t)(sig(c) + c->x); }
static uint16_t zpy(struct c6502 *c) { return (uint8_t)(sig(c) + c->y); }
static uint16_t ab(struct c6502 *c) { return sig16(c); }
static uint16_t abx(struct c6502 *c) { uint16_t b = sig16(c), a = (uint16_t)(b + c->x); g_cruce = (a ^ b) >> 8 != 0; return a; }
static uint16_t aby(struct c6502 *c) { uint16_t b = sig16(c), a = (uint16_t)(b + c->y); g_cruce = (a ^ b) >> 8 != 0; return a; }
static uint16_t izx(struct c6502 *c) { uint8_t z = (uint8_t)(sig(c) + c->x); return (uint16_t)(LEE(z) | LEE((uint8_t)(z + 1)) << 8); }
static uint16_t izy(struct c6502 *c) { uint8_t z = sig(c); uint16_t b = (uint16_t)(LEE(z) | LEE((uint8_t)(z + 1)) << 8), a = (uint16_t)(b + c->y); g_cruce = (a ^ b) >> 8 != 0; return a; }

/* operaciones */
static void adc(struct c6502 *c, uint8_t v)
{
    int carry = c->p & C6_C;
    if (c->decimal && (c->p & C6_D)) {
        int lo = (c->a & 15) + (v & 15) + carry, hi = (c->a >> 4) + (v >> 4);
        if (lo > 9) { lo += 6; hi++; }
        int bin = c->a + v + carry;
        c->p = (uint8_t)(c->p & ~(C6_Z | C6_N | C6_V | C6_C));
        if (!(bin & 0xFF)) c->p |= C6_Z;
        if (hi & 8) c->p |= C6_N;
        if (~(c->a ^ v) & (c->a ^ (hi << 4)) & 0x80) c->p |= C6_V;
        if (hi > 9) hi += 6;
        if (hi > 15) c->p |= C6_C;
        c->a = (uint8_t)((hi << 4) | (lo & 15));
        return;
    }
    int r = c->a + v + carry;
    c->p = (uint8_t)(c->p & ~(C6_C | C6_V));
    if (r > 0xFF) c->p |= C6_C;
    if (~(c->a ^ v) & (c->a ^ r) & 0x80) c->p |= C6_V;
    c->a = (uint8_t)r; nz(c, c->a);
}
static void sbc(struct c6502 *c, uint8_t v)
{
    if (c->decimal && (c->p & C6_D)) {
        int borrow = !(c->p & C6_C);
        int bin = c->a - v - borrow;
        int lo = (c->a & 15) - (v & 15) - borrow, hi = (c->a >> 4) - (v >> 4);
        if (lo < 0) { lo -= 6; hi--; }
        if (hi < 0) hi -= 6;
        c->p = (uint8_t)(c->p & ~(C6_C | C6_V));
        if (bin >= 0) c->p |= C6_C;
        if ((c->a ^ v) & (c->a ^ bin) & 0x80) c->p |= C6_V;
        nz(c, (uint8_t)bin);
        c->a = (uint8_t)(((unsigned)hi << 4) | ((unsigned)lo & 15u));   /* SOMA_690_ATARI2600: hi puede ser negativo */
        return;
    }
    adc(c, (uint8_t)~v);
}
static void cmp(struct c6502 *c, uint8_t r, uint8_t v) { int d = r - v; c->p = (uint8_t)((c->p & ~C6_C) | (d >= 0 ? C6_C : 0)); nz(c, (uint8_t)d); }
static uint8_t asl(struct c6502 *c, uint8_t v) { c->p = (uint8_t)((c->p & ~C6_C) | (v >> 7)); v = (uint8_t)(v << 1); nz(c, v); return v; }
static uint8_t lsr(struct c6502 *c, uint8_t v) { c->p = (uint8_t)((c->p & ~C6_C) | (v & 1)); v >>= 1; nz(c, v); return v; }
static uint8_t rol(struct c6502 *c, uint8_t v) { int n = (uint8_t)(v << 1 | (c->p & C6_C)); c->p = (uint8_t)((c->p & ~C6_C) | (v >> 7)); nz(c, (uint8_t)n); return (uint8_t)n; }
static uint8_t ror(struct c6502 *c, uint8_t v) { int n = (uint8_t)(v >> 1 | (c->p & C6_C) << 7); c->p = (uint8_t)((c->p & ~C6_C) | (v & 1)); nz(c, (uint8_t)n); return (uint8_t)n; }
static void bit(struct c6502 *c, uint8_t v) { c->p = (uint8_t)((c->p & ~(C6_N | C6_V | C6_Z)) | (v & 0xC0) | ((c->a & v) ? 0 : C6_Z)); }
static int salta(struct c6502 *c, int cond)
{
    int8_t d = (int8_t)sig(c);
    if (!cond) return 0;
    uint16_t a = (uint16_t)(c->pc + d);
    int extra = 1 + (((a ^ c->pc) & 0xFF00) != 0);
    c->pc = a;
    return extra;
}
static void interrupcion(struct c6502 *c, uint16_t vector, int brk)
{
    push(c, (uint8_t)(c->pc >> 8)); push(c, (uint8_t)c->pc);
    push(c, (uint8_t)(c->p | C6_U | (brk ? C6_B : 0)));
    c->p |= C6_I;
    c->pc = (uint16_t)(LEE(vector) | LEE(vector + 1) << 8);
}
void c6502_reinicia(struct c6502 *c)
{
    c->a = c->x = c->y = 0; c->s = 0xFD; c->p = C6_I | C6_U;
    c->nmi_pend = 0; c->atascada = 0;
    c->pc = (uint16_t)(LEE(0xFFFC) | LEE(0xFFFD) << 8);
    c->ciclos += 7;
}

/* lee-modifica-escribe (con la escritura doble del 6502) */
#define RMW(dir, op) do { uint16_t _a = (dir); uint8_t _v = LEE(_a); ESC(_a, _v); _v = op(c, _v); ESC(_a, _v); } while (0)

int c6502_paso(struct c6502 *c)
{
    c->op_ciclos = 7;
    if (c->nmi_pend && !c->nmi_retrasa) { c->nmi_pend = 0; interrupcion(c, 0xFFFA, 0); c->ciclos += 7; return 7; }
    c->nmi_retrasa = 0;
    if (c->irq && !(c->p & C6_I)) { interrupcion(c, 0xFFFE, 0); c->ciclos += 7; return 7; }
    if (c->atascada) { c->ciclos += 2; return 2; }
    uint8_t op = sig(c);
    int cyc = CICLOS[op], extra = 0;
    c->op_ciclos = cyc;
    g_cruce = 0;
    uint16_t a; uint8_t v;
    switch (op) {
    /* --- cargas y almacenes */
    case 0xA9: c->a = sig(c); nz(c, c->a); break;
    case 0xA5: c->a = LEE(zp(c)); nz(c, c->a); break;
    case 0xB5: c->a = LEE(zpx(c)); nz(c, c->a); break;
    case 0xAD: c->a = LEE(ab(c)); nz(c, c->a); break;
    case 0xBD: c->a = LEE(abx(c)); nz(c, c->a); extra = g_cruce; break;
    case 0xB9: c->a = LEE(aby(c)); nz(c, c->a); extra = g_cruce; break;
    case 0xA1: c->a = LEE(izx(c)); nz(c, c->a); break;
    case 0xB1: c->a = LEE(izy(c)); nz(c, c->a); extra = g_cruce; break;
    case 0xA2: c->x = sig(c); nz(c, c->x); break;
    case 0xA6: c->x = LEE(zp(c)); nz(c, c->x); break;
    case 0xB6: c->x = LEE(zpy(c)); nz(c, c->x); break;
    case 0xAE: c->x = LEE(ab(c)); nz(c, c->x); break;
    case 0xBE: c->x = LEE(aby(c)); nz(c, c->x); extra = g_cruce; break;
    case 0xA0: c->y = sig(c); nz(c, c->y); break;
    case 0xA4: c->y = LEE(zp(c)); nz(c, c->y); break;
    case 0xB4: c->y = LEE(zpx(c)); nz(c, c->y); break;
    case 0xAC: c->y = LEE(ab(c)); nz(c, c->y); break;
    case 0xBC: c->y = LEE(abx(c)); nz(c, c->y); extra = g_cruce; break;
    case 0x85: ESC(zp(c), c->a); break;
    case 0x95: ESC(zpx(c), c->a); break;
    case 0x8D: ESC(ab(c), c->a); break;
    case 0x9D: ESC(abx(c), c->a); break;
    case 0x99: ESC(aby(c), c->a); break;
    case 0x81: ESC(izx(c), c->a); break;
    case 0x91: ESC(izy(c), c->a); break;
    case 0x86: ESC(zp(c), c->x); break;
    case 0x96: ESC(zpy(c), c->x); break;
    case 0x8E: ESC(ab(c), c->x); break;
    case 0x84: ESC(zp(c), c->y); break;
    case 0x94: ESC(zpx(c), c->y); break;
    case 0x8C: ESC(ab(c), c->y); break;
    /* --- transferencias */
    case 0xAA: c->x = c->a; nz(c, c->x); break;
    case 0xA8: c->y = c->a; nz(c, c->y); break;
    case 0x8A: c->a = c->x; nz(c, c->a); break;
    case 0x98: c->a = c->y; nz(c, c->a); break;
    case 0xBA: c->x = c->s; nz(c, c->x); break;
    case 0x9A: c->s = c->x; break;
    /* --- pila */
    case 0x48: push(c, c->a); break;
    case 0x08: push(c, (uint8_t)(c->p | C6_B | C6_U)); break;
    case 0x68: c->a = pop(c); nz(c, c->a); break;
    case 0x28: c->p = (uint8_t)((pop(c) & ~C6_B) | C6_U); break;
    /* --- aritmetica y logica */
#define GRUPO(base, accion) \
    case base + 0x09: v = sig(c); accion; break; \
    case base + 0x05: v = LEE(zp(c)); accion; break; \
    case base + 0x15: v = LEE(zpx(c)); accion; break; \
    case base + 0x0D: v = LEE(ab(c)); accion; break; \
    case base + 0x1D: v = LEE(abx(c)); extra = g_cruce; accion; break; \
    case base + 0x19: v = LEE(aby(c)); extra = g_cruce; accion; break; \
    case base + 0x01: v = LEE(izx(c)); accion; break; \
    case base + 0x11: v = LEE(izy(c)); extra = g_cruce; accion; break;
    GRUPO(0x00, c->a |= v; nz(c, c->a))
    GRUPO(0x20, c->a &= v; nz(c, c->a))
    GRUPO(0x40, c->a ^= v; nz(c, c->a))
    GRUPO(0x60, adc(c, v))
    GRUPO(0xC0, cmp(c, c->a, v))
    GRUPO(0xE0, sbc(c, v))
    case 0xEB: sbc(c, sig(c)); break;                                  /* SBC no oficial */
    case 0xE0: cmp(c, c->x, sig(c)); break;
    case 0xE4: cmp(c, c->x, LEE(zp(c))); break;
    case 0xEC: cmp(c, c->x, LEE(ab(c))); break;
    case 0xC0: cmp(c, c->y, sig(c)); break;
    case 0xC4: cmp(c, c->y, LEE(zp(c))); break;
    case 0xCC: cmp(c, c->y, LEE(ab(c))); break;
    case 0x24: bit(c, LEE(zp(c))); break;
    case 0x2C: bit(c, LEE(ab(c))); break;
    /* --- incrementos */
    case 0xE6: { a = zp(c); v = (uint8_t)(LEE(a) + 1); ESC(a, v); nz(c, v); break; }
    case 0xF6: { a = zpx(c); v = (uint8_t)(LEE(a) + 1); ESC(a, v); nz(c, v); break; }
    case 0xEE: { a = ab(c); v = LEE(a); ESC(a, v); v++; ESC(a, v); nz(c, v); break; }
    case 0xFE: { a = abx(c); v = LEE(a); ESC(a, v); v++; ESC(a, v); nz(c, v); break; }
    case 0xC6: { a = zp(c); v = (uint8_t)(LEE(a) - 1); ESC(a, v); nz(c, v); break; }
    case 0xD6: { a = zpx(c); v = (uint8_t)(LEE(a) - 1); ESC(a, v); nz(c, v); break; }
    case 0xCE: { a = ab(c); v = LEE(a); ESC(a, v); v--; ESC(a, v); nz(c, v); break; }
    case 0xDE: { a = abx(c); v = LEE(a); ESC(a, v); v--; ESC(a, v); nz(c, v); break; }
    case 0xE8: c->x++; nz(c, c->x); break;
    case 0xC8: c->y++; nz(c, c->y); break;
    case 0xCA: c->x--; nz(c, c->x); break;
    case 0x88: c->y--; nz(c, c->y); break;
    /* --- desplazamientos */
    case 0x0A: c->a = asl(c, c->a); break;
    case 0x4A: c->a = lsr(c, c->a); break;
    case 0x2A: c->a = rol(c, c->a); break;
    case 0x6A: c->a = ror(c, c->a); break;
#define DESP(base, f) \
    case base + 0x06: { a = zp(c); v = LEE(a); ESC(a, f(c, v)); break; } \
    case base + 0x16: { a = zpx(c); v = LEE(a); ESC(a, f(c, v)); break; } \
    case base + 0x0E: RMW(ab(c), f); break; \
    case base + 0x1E: RMW(abx(c), f); break;
    DESP(0x00, asl)
    DESP(0x40, lsr)
    DESP(0x20, rol)
    DESP(0x60, ror)
    /* --- saltos */
    case 0x4C: c->pc = ab(c); break;
    case 0x6C: { uint16_t p = ab(c); c->pc = (uint16_t)(LEE(p) | LEE((p & 0xFF00) | ((p + 1) & 0xFF)) << 8); break; }   /* el fallo de la pagina */
    case 0x20: { uint16_t d = ab(c); uint16_t r = (uint16_t)(c->pc - 1); push(c, (uint8_t)(r >> 8)); push(c, (uint8_t)r); c->pc = d; break; }
    case 0x60: { uint8_t l = pop(c); c->pc = (uint16_t)((l | pop(c) << 8) + 1); break; }
    case 0x40: { c->p = (uint8_t)((pop(c) & ~C6_B) | C6_U); uint8_t l = pop(c); c->pc = (uint16_t)(l | pop(c) << 8); break; }
    case 0x00: c->pc++; interrupcion(c, 0xFFFE, 1); break;
    case 0x10: extra = salta(c, !(c->p & C6_N)); break;
    case 0x30: extra = salta(c, c->p & C6_N); break;
    case 0x50: extra = salta(c, !(c->p & C6_V)); break;
    case 0x70: extra = salta(c, c->p & C6_V); break;
    case 0x90: extra = salta(c, !(c->p & C6_C)); break;
    case 0xB0: extra = salta(c, c->p & C6_C); break;
    case 0xD0: extra = salta(c, !(c->p & C6_Z)); break;
    case 0xF0: extra = salta(c, c->p & C6_Z); break;
    /* --- indicadores */
    case 0x18: c->p &= (uint8_t)~C6_C; break;
    case 0x38: c->p |= C6_C; break;
    case 0x58: c->p &= (uint8_t)~C6_I; break;
    case 0x78: c->p |= C6_I; break;
    case 0xB8: c->p &= (uint8_t)~C6_V; break;
    case 0xD8: c->p &= (uint8_t)~C6_D; break;
    case 0xF8: c->p |= C6_D; break;
    /* --- NOP (oficial y no oficiales, con sus lecturas) */
    case 0xEA: case 0x1A: case 0x3A: case 0x5A: case 0x7A: case 0xDA: case 0xFA: break;
    case 0x80: case 0x82: case 0x89: case 0xC2: case 0xE2: c->pc++; break;
    case 0x04: case 0x44: case 0x64: (void)LEE(zp(c)); break;
    case 0x14: case 0x34: case 0x54: case 0x74: case 0xD4: case 0xF4: (void)LEE(zpx(c)); break;
    case 0x0C: (void)LEE(ab(c)); break;
    case 0x1C: case 0x3C: case 0x5C: case 0x7C: case 0xDC: case 0xFC: (void)LEE(abx(c)); extra = g_cruce; break;
    /* --- no oficiales */
    case 0xA7: c->a = c->x = LEE(zp(c)); nz(c, c->a); break;                     /* LAX */
    case 0xB7: c->a = c->x = LEE(zpy(c)); nz(c, c->a); break;
    case 0xAF: c->a = c->x = LEE(ab(c)); nz(c, c->a); break;
    case 0xBF: c->a = c->x = LEE(aby(c)); nz(c, c->a); extra = g_cruce; break;
    case 0xA3: c->a = c->x = LEE(izx(c)); nz(c, c->a); break;
    case 0xB3: c->a = c->x = LEE(izy(c)); nz(c, c->a); extra = g_cruce; break;
    case 0xAB: c->a = c->x = sig(c); nz(c, c->a); break;                         /* LAX inmediato (inestable: como lo dejan casi todos) */
    case 0x87: ESC(zp(c), c->a & c->x); break;                                    /* SAX */
    case 0x97: ESC(zpy(c), c->a & c->x); break;
    case 0x8F: ESC(ab(c), c->a & c->x); break;
    case 0x83: ESC(izx(c), c->a & c->x); break;
#define ILEGAL(base, efecto) \
    case base + 0x07: { a = zp(c); v = LEE(a); efecto; break; } \
    case base + 0x17: { a = zpx(c); v = LEE(a); efecto; break; } \
    case base + 0x0F: { a = ab(c); v = LEE(a); ESC(a, v); efecto; break; } \
    case base + 0x1F: { a = abx(c); v = LEE(a); ESC(a, v); efecto; break; } \
    case base + 0x1B: { a = aby(c); v = LEE(a); ESC(a, v); efecto; break; } \
    case base + 0x03: { a = izx(c); v = LEE(a); ESC(a, v); efecto; break; } \
    case base + 0x13: { a = izy(c); v = LEE(a); ESC(a, v); efecto; break; }
    ILEGAL(0x00, v = asl(c, v); ESC(a, v); c->a |= v; nz(c, c->a))                  /* SLO */
    ILEGAL(0x20, v = rol(c, v); ESC(a, v); c->a &= v; nz(c, c->a))                  /* RLA */
    ILEGAL(0x40, v = lsr(c, v); ESC(a, v); c->a ^= v; nz(c, c->a))                  /* SRE */
    ILEGAL(0x60, v = ror(c, v); ESC(a, v); adc(c, v))                               /* RRA */
    ILEGAL(0xC0, v--; ESC(a, v); cmp(c, c->a, v))                                   /* DCP */
    ILEGAL(0xE0, v++; ESC(a, v); sbc(c, v))                                         /* ISB */
    case 0x0B: case 0x2B: c->a &= sig(c); nz(c, c->a); c->p = (uint8_t)((c->p & ~C6_C) | (c->a >> 7)); break;   /* ANC */
    case 0x4B: c->a &= sig(c); c->a = lsr(c, c->a); break;                         /* ALR */
    case 0x6B: { c->a &= sig(c); c->a = (uint8_t)(c->a >> 1 | (c->p & C6_C) << 7); nz(c, c->a);       /* ARR */
                 c->p = (uint8_t)((c->p & ~(C6_C | C6_V)) | ((c->a >> 6) & 1) | (((c->a >> 6) ^ (c->a >> 5)) & 1) << 6); break; }
    case 0xCB: { int t = (c->a & c->x) - sig(c); c->x = (uint8_t)t; c->p = (uint8_t)((c->p & ~C6_C) | (t >= 0 ? C6_C : 0)); nz(c, c->x); break; }   /* AXS */
    case 0xBB: { v = (uint8_t)(LEE(aby(c)) & c->s); extra = g_cruce; c->a = c->x = c->s = v; nz(c, v); break; }   /* LAS */
    case 0x9C: { uint16_t b = sig16(c); a = (uint16_t)(b + c->x); v = (uint8_t)(c->y & ((b >> 8) + 1)); if ((a ^ b) >> 8) a = (uint16_t)((v << 8) | (a & 0xFF)); ESC(a, v); break; }   /* SHY */
    case 0x9E: { uint16_t b = sig16(c); a = (uint16_t)(b + c->y); v = (uint8_t)(c->x & ((b >> 8) + 1)); if ((a ^ b) >> 8) a = (uint16_t)((v << 8) | (a & 0xFF)); ESC(a, v); break; }   /* SHX */
    case 0x9F: { a = aby(c); ESC(a, c->a & c->x & ((a >> 8) + 1)); break; }        /* AHX */
    case 0x93: { a = izy(c); ESC(a, c->a & c->x & ((a >> 8) + 1)); break; }
    case 0x9B: { a = aby(c); c->s = (uint8_t)(c->a & c->x); ESC(a, c->s & ((a >> 8) + 1)); break; }   /* TAS */
    case 0x8B: c->a = (uint8_t)(c->x & sig(c)); nz(c, c->a); break;               /* XAA (inestable) */
    default: c->atascada = 1; c->pc--; break;                                     /* KIL / JAM */
    }
    cyc += extra;
    c->ciclos += (uint64_t)cyc;
    return cyc;
}
