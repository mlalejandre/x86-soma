/* SOMA_712_LYNX: ver w65c02.h */
#include "w65c02.h"

static uint8_t rd(struct w65c02 *c, uint16_t a) { return a < c->io ? c->ram[a] : c->lee(c->ctx, a); }
static void wr(struct w65c02 *c, uint16_t a, uint8_t v) { if (a < c->io) c->ram[a] = v; else c->esc(c->ctx, a, v); }
static uint16_t rd16(struct w65c02 *c, uint16_t a) { uint8_t lo = rd(c, a); uint8_t hi = rd(c, (uint16_t)(a + 1)); return (uint16_t)(lo | hi << 8); }
static uint16_t rd16zp(struct w65c02 *c, uint8_t a) { return (uint16_t)(c->ram[a] | c->ram[(uint8_t)(a + 1)] << 8); }
static void push(struct w65c02 *c, uint8_t v) { c->ram[0x100 | c->s] = v; c->s--; }
static uint8_t pull(struct w65c02 *c) { c->s++; return c->ram[0x100 | c->s]; }
static uint8_t imm(struct w65c02 *c) { return rd(c, c->pc++); }
static uint16_t imm16(struct w65c02 *c) { uint8_t lo = imm(c); uint8_t hi = imm(c); return (uint16_t)(lo | hi << 8); }
static uint16_t pull16(struct w65c02 *c) { uint8_t lo = pull(c); uint8_t hi = pull(c); return (uint16_t)(lo | hi << 8); }
static void nz(struct w65c02 *c, uint8_t v) { c->p = (uint8_t)((c->p & ~(WC_N | WC_Z)) | (v & 0x80) | (v ? 0 : WC_Z)); }

/* ciclos base del 65C02 */
static const uint8_t CIC[256] = {
    7,6,2,1,5,3,5,1,3,2,2,1,6,4,6,1, 2,5,5,1,5,4,6,1,2,4,2,1,6,4,6,1,
    6,6,2,1,3,3,5,1,4,2,2,1,4,4,6,1, 2,5,5,1,4,4,6,1,2,4,2,1,4,4,6,1,
    6,6,2,1,3,3,5,1,3,2,2,1,3,4,6,1, 2,5,5,1,4,4,6,1,2,4,3,1,8,4,6,1,
    6,6,2,1,3,3,5,1,4,2,2,1,6,4,6,1, 2,5,5,1,4,4,6,1,2,4,4,1,6,4,6,1,
    3,6,2,1,3,3,3,1,2,2,2,1,4,4,4,1, 2,6,5,1,4,4,4,1,2,5,2,1,4,5,5,1,
    2,6,2,1,3,3,3,1,2,2,2,1,4,4,4,1, 2,5,5,1,4,4,4,1,2,4,2,1,4,4,4,1,
    2,6,2,1,3,3,5,1,2,2,2,1,4,4,6,1, 2,5,5,1,4,4,6,1,2,4,3,1,4,4,7,1,
    2,6,2,1,3,3,5,1,2,2,2,1,4,4,6,1, 2,5,5,1,4,4,6,1,2,4,4,1,4,4,7,1 };

void w65c02_reinicia(struct w65c02 *c)
{
    c->a = c->x = c->y = 0; c->s = 0xFF; c->p = WC_U | WC_I; c->irq = 0; c->nmi_pend = 0;
    c->pc = rd16(c, 0xFFFC);
}
static void interrupcion(struct w65c02 *c, uint16_t vec, int brk)
{
    push(c, (uint8_t)(c->pc >> 8)); push(c, (uint8_t)c->pc);
    push(c, (uint8_t)(brk ? (c->p | WC_B | WC_U) : ((c->p | WC_U) & ~WC_B)));
    c->p = (uint8_t)((c->p | WC_I) & ~WC_D);
    c->pc = rd16(c, vec);
}
static void adc(struct w65c02 *c, uint8_t v)
{
    int a = c->a, k = c->p & WC_C;
    if (c->p & WC_D) {                                   /* el algoritmo del 65C02 (N, V y Z del resultado) */
        int lo = (a & 15) + (v & 15) + k;
        if (lo >= 10) lo = ((lo + 6) & 15) + 16;
        int r = (a & 0xF0) + (v & 0xF0) + lo;
        int vf = (~(a ^ v) & (a ^ r) & 0x80) != 0;
        if (r >= 0xA0) r += 0x60;
        c->p = (uint8_t)((c->p & ~(WC_C | WC_V)) | (r >= 0x100 ? WC_C : 0) | (vf ? WC_V : 0));
        c->a = (uint8_t)r; nz(c, c->a); c->ciclos++;
    } else {
        int r = a + v + k;
        c->p = (uint8_t)((c->p & ~(WC_C | WC_V)) | (r > 255 ? WC_C : 0) | ((~(a ^ v) & (a ^ r) & 0x80) ? WC_V : 0));
        c->a = (uint8_t)r; nz(c, c->a);
    }
}
static void sbc(struct w65c02 *c, uint8_t v)
{
    int a = c->a, k = c->p & WC_C;
    int r = a - v + k - 1;
    c->p = (uint8_t)((c->p & ~(WC_C | WC_V)) | (r >= 0 ? WC_C : 0) | (((a ^ v) & (a ^ r) & 0x80) ? WC_V : 0));
    if (c->p & WC_D) {
        int lo = (a & 15) - (v & 15) + k - 1;
        if (r < 0) r -= 0x60;
        if (lo < 0) r -= 6;
        c->ciclos++;
    }
    c->a = (uint8_t)r; nz(c, c->a);
}
static void cmp(struct w65c02 *c, uint8_t r, uint8_t v) { c->p = (uint8_t)((c->p & ~WC_C) | (r >= v ? WC_C : 0)); nz(c, (uint8_t)(r - v)); }
static void bit(struct w65c02 *c, uint8_t v, int inm)
{
    c->p = (uint8_t)((c->p & ~WC_Z) | ((c->a & v) ? 0 : WC_Z));
    if (!inm) c->p = (uint8_t)((c->p & ~(WC_N | WC_V)) | (v & (WC_N | WC_V)));
}
static void rama(struct w65c02 *c, int cond)
{
    int8_t d = (int8_t)imm(c);
    if (cond) { uint16_t n = (uint16_t)(c->pc + d); c->ciclos += 1 + ((n ^ c->pc) & 0xFF00 ? 1 : 0); c->pc = n; }
}

int w65c02_paso(struct w65c02 *c)
{
    if (c->nmi_pend) { c->nmi_pend = 0; interrupcion(c, 0xFFFA, 0); c->ciclos = 7; return 7; }
    if (c->irq && !(c->p & WC_I)) { interrupcion(c, 0xFFFE, 0); c->ciclos = 7; return 7; }
    uint8_t op = imm(c);
    c->ciclos = CIC[op];
    uint16_t ad = 0; uint8_t v;
    /* direccion segun el modo (grupo a grupo) */
#define ZP()   (ad = imm(c))
#define ZPX()  (ad = (uint8_t)(imm(c) + c->x))
#define ZPY()  (ad = (uint8_t)(imm(c) + c->y))
#define ABS()  (ad = imm16(c))
#define ABX(p) do { uint16_t b_ = imm16(c); ad = (uint16_t)(b_ + c->x); if ((p) && ((b_ ^ ad) & 0xFF00)) c->ciclos++; } while (0)
#define ABY(p) do { uint16_t b_ = imm16(c); ad = (uint16_t)(b_ + c->y); if ((p) && ((b_ ^ ad) & 0xFF00)) c->ciclos++; } while (0)
#define IZX()  (ad = rd16zp(c, (uint8_t)(imm(c) + c->x)))
#define IZY(p) do { uint16_t b_ = rd16zp(c, imm(c)); ad = (uint16_t)(b_ + c->y); if ((p) && ((b_ ^ ad) & 0xFF00)) c->ciclos++; } while (0)
#define IZP()  (ad = rd16zp(c, imm(c)))
    switch (op) {
    /* ORA AND EOR ADC LDA CMP SBC */
#define ALU(o) do { v = rd(c, ad); switch (o) { case 0: c->a |= v; nz(c, c->a); break; case 1: c->a &= v; nz(c, c->a); break; \
                    case 2: c->a ^= v; nz(c, c->a); break; case 3: adc(c, v); break; case 5: c->a = v; nz(c, v); break; \
                    case 6: cmp(c, c->a, v); break; default: sbc(c, v); break; } } while (0)
#define GRUPO(base, o) \
    case base + 0x01: IZX(); ALU(o); break; case base + 0x05: ZP(); ALU(o); break; \
    case base + 0x09: ad = c->pc++; ALU(o); break; case base + 0x0D: ABS(); ALU(o); break; \
    case base + 0x11: IZY(1); ALU(o); break; case base + 0x12: IZP(); ALU(o); break; \
    case base + 0x15: ZPX(); ALU(o); break; case base + 0x19: ABY(1); ALU(o); break; case base + 0x1D: ABX(1); ALU(o); break;
    GRUPO(0x00, 0) GRUPO(0x20, 1) GRUPO(0x40, 2) GRUPO(0x60, 3) GRUPO(0xA0, 5) GRUPO(0xC0, 6) GRUPO(0xE0, 7)
#undef GRUPO
    /* STA */
    case 0x81: IZX(); wr(c, ad, c->a); break; case 0x85: ZP(); wr(c, ad, c->a); break; case 0x8D: ABS(); wr(c, ad, c->a); break;
    case 0x91: IZY(0); wr(c, ad, c->a); break; case 0x92: IZP(); wr(c, ad, c->a); break; case 0x95: ZPX(); wr(c, ad, c->a); break;
    case 0x99: ABY(0); wr(c, ad, c->a); break; case 0x9D: ABX(0); wr(c, ad, c->a); break;
    /* STX STY STZ */
    case 0x86: ZP(); wr(c, ad, c->x); break; case 0x96: ZPY(); wr(c, ad, c->x); break; case 0x8E: ABS(); wr(c, ad, c->x); break;
    case 0x84: ZP(); wr(c, ad, c->y); break; case 0x94: ZPX(); wr(c, ad, c->y); break; case 0x8C: ABS(); wr(c, ad, c->y); break;
    case 0x64: ZP(); wr(c, ad, 0); break; case 0x74: ZPX(); wr(c, ad, 0); break; case 0x9C: ABS(); wr(c, ad, 0); break; case 0x9E: ABX(0); wr(c, ad, 0); break;
    /* LDX LDY */
    case 0xA2: c->x = imm(c); nz(c, c->x); break; case 0xA6: ZP(); c->x = rd(c, ad); nz(c, c->x); break;
    case 0xB6: ZPY(); c->x = rd(c, ad); nz(c, c->x); break; case 0xAE: ABS(); c->x = rd(c, ad); nz(c, c->x); break;
    case 0xBE: ABY(1); c->x = rd(c, ad); nz(c, c->x); break;
    case 0xA0: c->y = imm(c); nz(c, c->y); break; case 0xA4: ZP(); c->y = rd(c, ad); nz(c, c->y); break;
    case 0xB4: ZPX(); c->y = rd(c, ad); nz(c, c->y); break; case 0xAC: ABS(); c->y = rd(c, ad); nz(c, c->y); break;
    case 0xBC: ABX(1); c->y = rd(c, ad); nz(c, c->y); break;
    /* CPX CPY */
    case 0xE0: cmp(c, c->x, imm(c)); break; case 0xE4: ZP(); cmp(c, c->x, rd(c, ad)); break; case 0xEC: ABS(); cmp(c, c->x, rd(c, ad)); break;
    case 0xC0: cmp(c, c->y, imm(c)); break; case 0xC4: ZP(); cmp(c, c->y, rd(c, ad)); break; case 0xCC: ABS(); cmp(c, c->y, rd(c, ad)); break;
    /* BIT */
    case 0x24: ZP(); bit(c, rd(c, ad), 0); break; case 0x2C: ABS(); bit(c, rd(c, ad), 0); break;
    case 0x34: ZPX(); bit(c, rd(c, ad), 0); break; case 0x3C: ABX(1); bit(c, rd(c, ad), 0); break; case 0x89: bit(c, imm(c), 1); break;
    /* desplazamientos y INC/DEC en memoria */
#define RMW(e) do { v = rd(c, ad); e; wr(c, ad, v); nz(c, v); } while (0)
#define ASL_ do { c->p = (uint8_t)((c->p & ~WC_C) | (v >> 7)); v = (uint8_t)(v << 1); } while (0)
#define LSR_ do { c->p = (uint8_t)((c->p & ~WC_C) | (v & 1)); v >>= 1; } while (0)
#define ROL_ do { uint8_t k_ = c->p & WC_C; c->p = (uint8_t)((c->p & ~WC_C) | (v >> 7)); v = (uint8_t)(v << 1 | k_); } while (0)
#define ROR_ do { uint8_t k_ = (uint8_t)((c->p & WC_C) << 7); c->p = (uint8_t)((c->p & ~WC_C) | (v & 1)); v = (uint8_t)(v >> 1 | k_); } while (0)
#define MEMOP(b, e) case b + 0x06: ZP(); RMW(e); break; case b + 0x16: ZPX(); RMW(e); break; case b + 0x0E: ABS(); RMW(e); break; case b + 0x1E: ABX(1); RMW(e); break;
    MEMOP(0x00, ASL_) MEMOP(0x20, ROL_) MEMOP(0x40, LSR_) MEMOP(0x60, ROR_) MEMOP(0xC0, v--) MEMOP(0xE0, v++)
    case 0x0A: v = c->a; ASL_; c->a = v; nz(c, v); break; case 0x2A: v = c->a; ROL_; c->a = v; nz(c, v); break;
    case 0x4A: v = c->a; LSR_; c->a = v; nz(c, v); break; case 0x6A: v = c->a; ROR_; c->a = v; nz(c, v); break;
    case 0x1A: c->a++; nz(c, c->a); break; case 0x3A: c->a--; nz(c, c->a); break;
    /* TSB TRB */
    case 0x04: ZP(); goto tsb; case 0x0C: ABS(); tsb: v = rd(c, ad); c->p = (uint8_t)((c->p & ~WC_Z) | ((v & c->a) ? 0 : WC_Z)); wr(c, ad, v | c->a); break;
    case 0x14: ZP(); goto trb; case 0x1C: ABS(); trb: v = rd(c, ad); c->p = (uint8_t)((c->p & ~WC_Z) | ((v & c->a) ? 0 : WC_Z)); wr(c, ad, (uint8_t)(v & ~c->a)); break;
    /* saltos */
    case 0x10: rama(c, !(c->p & WC_N)); break; case 0x30: rama(c, c->p & WC_N); break;
    case 0x50: rama(c, !(c->p & WC_V)); break; case 0x70: rama(c, c->p & WC_V); break;
    case 0x90: rama(c, !(c->p & WC_C)); break; case 0xB0: rama(c, c->p & WC_C); break;
    case 0xD0: rama(c, !(c->p & WC_Z)); break; case 0xF0: rama(c, c->p & WC_Z); break;
    case 0x80: rama(c, 1); c->ciclos--; break;
    case 0x4C: ABS(); c->pc = ad; break;
    case 0x6C: ABS(); c->pc = rd16(c, ad); break;
    case 0x7C: ABS(); c->pc = rd16(c, (uint16_t)(ad + c->x)); break;
    case 0x20: { uint8_t lo_ = imm(c); uint16_t d = (uint16_t)(lo_ | rd(c, c->pc) << 8); push(c, (uint8_t)(c->pc >> 8)); push(c, (uint8_t)c->pc); c->pc = d; break; }
    case 0x60: c->pc = pull16(c); c->pc++; break;
    case 0x40: c->p = (uint8_t)(pull(c) | WC_U); c->pc = pull16(c); break;
    case 0x00: c->pc++; interrupcion(c, 0xFFFE, 1); break;
    /* pila, banderas y transferencias */
    case 0x08: push(c, c->p | WC_B | WC_U); break; case 0x28: c->p = (uint8_t)(pull(c) | WC_U); break;
    case 0x48: push(c, c->a); break; case 0x68: c->a = pull(c); nz(c, c->a); break;
    case 0xDA: push(c, c->x); break; case 0xFA: c->x = pull(c); nz(c, c->x); break;
    case 0x5A: push(c, c->y); break; case 0x7A: c->y = pull(c); nz(c, c->y); break;
    case 0x18: c->p &= (uint8_t)~WC_C; break; case 0x38: c->p |= WC_C; break;
    case 0x58: c->p &= (uint8_t)~WC_I; break; case 0x78: c->p |= WC_I; break;
    case 0xB8: c->p &= (uint8_t)~WC_V; break; case 0xD8: c->p &= (uint8_t)~WC_D; break; case 0xF8: c->p |= WC_D; break;
    case 0xAA: c->x = c->a; nz(c, c->x); break; case 0x8A: c->a = c->x; nz(c, c->a); break;
    case 0xA8: c->y = c->a; nz(c, c->y); break; case 0x98: c->a = c->y; nz(c, c->a); break;
    case 0xBA: c->x = c->s; nz(c, c->x); break; case 0x9A: c->s = c->x; break;
    case 0xE8: c->x++; nz(c, c->x); break; case 0xCA: c->x--; nz(c, c->x); break;
    case 0xC8: c->y++; nz(c, c->y); break; case 0x88: c->y--; nz(c, c->y); break;
    case 0xEA: break;
    /* lo que no hace nada: con 1, 2 o 3 bytes */
    case 0x02: case 0x22: case 0x42: case 0x62: case 0x82: case 0xC2: case 0xE2:
    case 0x44: case 0x54: case 0xD4: case 0xF4: c->pc++; break;
    case 0x5C: case 0xDC: case 0xFC: c->pc = (uint16_t)(c->pc + 2); break;
    default: break;
    }
    return (int)c->ciclos;
#undef ZP
#undef ZPX
#undef ZPY
#undef ABS
#undef ABX
#undef ABY
#undef IZX
#undef IZY
#undef IZP
#undef ALU
#undef RMW
#undef MEMOP
}
