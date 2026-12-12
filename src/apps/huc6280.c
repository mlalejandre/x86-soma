/* SOMA_706_PCENGINE: ver huc6280.h */
#include "huc6280.h"

uint8_t huc_lee(struct huc6280 *c, uint16_t a) { return c->lee(c->ctx, (uint32_t)c->mpr[a >> 13] << 13 | (a & 0x1FFFu)); }
void huc_esc(struct huc6280 *c, uint16_t a, uint8_t v) { c->esc(c->ctx, (uint32_t)c->mpr[a >> 13] << 13 | (a & 0x1FFFu), v); }
#define RD(a) huc_lee(c, (uint16_t)(a))
#define WR(a, v) huc_esc(c, (uint16_t)(a), (uint8_t)(v))
/* la pagina cero y la pila estan en 2000 y 2100 (en la pagina de MPR1) */
#define ZP(z) (0x2000u | (uint8_t)(z))
static uint8_t f8(struct huc6280 *c) { return RD(c->pc++); }
static uint16_t f16(struct huc6280 *c) { uint16_t l = f8(c); return (uint16_t)(l | f8(c) << 8); }
static uint16_t zp16(struct huc6280 *c, uint8_t z) { return (uint16_t)(RD(ZP(z)) | RD(ZP((uint8_t)(z + 1))) << 8); }
static void push(struct huc6280 *c, uint8_t v) { WR(0x2100u | c->s, v); c->s--; }
static uint8_t pull(struct huc6280 *c) { c->s++; return RD(0x2100u | c->s); }
static uint16_t pull16(struct huc6280 *c) { uint16_t l = pull(c); return (uint16_t)(l | pull(c) << 8); }
static void nz(struct huc6280 *c, uint8_t v) { c->p = (uint8_t)((c->p & ~(HUC_N | HUC_Z)) | (v & 0x80) | (v ? 0 : HUC_Z)); }

void huc_reinicia(struct huc6280 *c)
{
    c->a = c->x = c->y = 0; c->s = 0xFF; c->p = HUC_I; c->veloz = 0; c->irq = 0; c->mascara = 0;
    for (int i = 0; i < 8; i++) c->mpr[i] = 0xFF;
    c->mpr[7] = 0;                                                      /* el banco 0 de la tarjeta en E000: los vectores */
    c->pc = (uint16_t)(RD(0xFFFE) | RD(0xFFFF) << 8);
}

static uint8_t adc(struct huc6280 *c, uint8_t a, uint8_t m)
{
    unsigned cin = c->p & HUC_C;
    if (c->p & HUC_D) {                                                 /* decimal */
        unsigned lo = (a & 15) + (m & 15) + cin, hi = (a >> 4) + (m >> 4);
        if (lo > 9) { lo += 6; hi++; }
        if (hi > 9) hi += 6;
        uint8_t r = (uint8_t)((hi << 4) | (lo & 15));
        c->p = (uint8_t)((c->p & ~HUC_C) | (hi > 15 ? HUC_C : 0)); nz(c, r);
        return r;
    }
    unsigned s = a + m + cin; uint8_t r = (uint8_t)s;
    c->p = (uint8_t)((c->p & ~(HUC_C | HUC_V)) | (s > 255 ? HUC_C : 0) | ((~(a ^ m) & (a ^ r) & 0x80) ? HUC_V : 0));
    nz(c, r);
    return r;
}
static uint8_t sbc(struct huc6280 *c, uint8_t a, uint8_t m)
{
    unsigned bor = !(c->p & HUC_C);
    if (c->p & HUC_D) {
        int lo = (a & 15) - (m & 15) - (int)bor, hi = (a >> 4) - (m >> 4);
        if (lo < 0) { lo -= 6; hi--; }
        if (hi < 0) hi -= 6;
        uint8_t r = (uint8_t)(((unsigned)hi << 4) | ((unsigned)lo & 15));
        c->p = (uint8_t)((c->p & ~HUC_C) | (hi >= 0 ? HUC_C : 0)); nz(c, r);
        return r;
    }
    int s = a - m - (int)bor; uint8_t r = (uint8_t)s;
    c->p = (uint8_t)((c->p & ~(HUC_C | HUC_V)) | (s >= 0 ? HUC_C : 0) | (((a ^ m) & (a ^ r) & 0x80) ? HUC_V : 0));
    nz(c, r);
    return r;
}
static void cmp(struct huc6280 *c, uint8_t r, uint8_t m) { c->p = (uint8_t)((c->p & ~HUC_C) | (r >= m ? HUC_C : 0)); nz(c, (uint8_t)(r - m)); }
static uint8_t asl(struct huc6280 *c, uint8_t v) { c->p = (uint8_t)((c->p & ~HUC_C) | (v >> 7)); v = (uint8_t)(v << 1); nz(c, v); return v; }
static uint8_t lsr(struct huc6280 *c, uint8_t v) { c->p = (uint8_t)((c->p & ~HUC_C) | (v & 1)); v >>= 1; nz(c, v); return v; }
static uint8_t rol(struct huc6280 *c, uint8_t v) { uint8_t ci = c->p & HUC_C; c->p = (uint8_t)((c->p & ~HUC_C) | (v >> 7)); v = (uint8_t)(v << 1 | ci); nz(c, v); return v; }
static uint8_t ror(struct huc6280 *c, uint8_t v) { uint8_t ci = c->p & HUC_C; c->p = (uint8_t)((c->p & ~HUC_C) | (v & 1)); v = (uint8_t)(v >> 1 | ci << 7); nz(c, v); return v; }
static void bit(struct huc6280 *c, uint8_t m) { c->p = (uint8_t)((c->p & ~(HUC_N | HUC_V | HUC_Z)) | (m & 0xC0) | ((c->a & m) ? 0 : HUC_Z)); }
static void tst(struct huc6280 *c, uint8_t imm, uint8_t m) { c->p = (uint8_t)((c->p & ~(HUC_N | HUC_V | HUC_Z)) | (m & 0xC0) | ((imm & m) ? 0 : HUC_Z)); }
static int rama(struct huc6280 *c, int cond) { int8_t d = (int8_t)f8(c); if (cond) { c->pc = (uint16_t)(c->pc + d); return 4; } return 2; }

static int interrupcion(struct huc6280 *c, uint16_t vector)
{
    push(c, (uint8_t)(c->pc >> 8)); push(c, (uint8_t)c->pc); push(c, (uint8_t)(c->p & ~(HUC_B | HUC_T)));
    c->p = (uint8_t)((c->p | HUC_I) & ~(HUC_D | HUC_T));
    c->pc = (uint16_t)(RD(vector) | RD(vector + 1) << 8);
    return 8;
}
/* las transferencias de bloque: modo 0 TII, 1 TDD, 2 TIN, 3 TIA, 4 TAI */
static int bloque(struct huc6280 *c, int modo)
{
    uint16_t o = f16(c), d = f16(c), n = f16(c);
    uint32_t cuantos = n ? n : 65536u;
    for (uint32_t i = 0; i < cuantos; i++) {
        uint16_t so = o, sd = d;
        switch (modo) {
        case 3: sd = (uint16_t)(d + (i & 1)); break;
        case 4: so = (uint16_t)(o + (i & 1)); break;
        default: break;
        }
        WR(sd, RD(so));
        switch (modo) {
        case 0: o++; d++; break;
        case 1: o--; d--; break;
        case 2: o++; break;
        case 3: o++; break;
        case 4: d++; break;
        default: break;
        }
    }
    return 17 + 6 * (int)cuantos;
}

/* las direcciones de cada modo */
#define A_ZP   ZP(f8(c))
#define A_ZPX  ZP((uint8_t)(f8(c) + c->x))
#define A_ZPY  ZP((uint8_t)(f8(c) + c->y))
#define A_ABS  f16(c)
#define A_ABX  (uint16_t)(f16(c) + c->x)
#define A_ABY  (uint16_t)(f16(c) + c->y)
#define A_IZX  zp16(c, (uint8_t)(f8(c) + c->x))
#define A_IZY  (uint16_t)(zp16(c, f8(c)) + c->y)
#define A_IZ   zp16(c, f8(c))

int huc_paso(struct huc6280 *c)
{
    int ciclos;
    if (!(c->p & HUC_I)) {
        uint8_t pend = (uint8_t)(c->irq & ~c->mascara);
        if (pend & HUC_TIRQ) return interrupcion(c, 0xFFFA) * (c->veloz ? 1 : 4);
        if (pend & HUC_IRQ1) return interrupcion(c, 0xFFF8) * (c->veloz ? 1 : 4);
        if (pend & HUC_IRQ2) return interrupcion(c, 0xFFF6) * (c->veloz ? 1 : 4);
    }
    int t = (c->p & HUC_T) != 0;                                        /* SET de la instruccion anterior */
    c->p &= (uint8_t)~HUC_T;
    uint8_t op = f8(c);
    uint16_t ad; uint8_t m;
    /* las cuatro operaciones que con SET trabajan sobre (2000 + X) en vez de sobre A */
#define ALU(OPER, MODO, CIC) do { ad = MODO; m = RD(ad); if (t) { uint16_t tz = (uint16_t)ZP(c->x); uint8_t ac = RD(tz); uint8_t r = OPER(ac, m); WR(tz, r); ciclos = CIC + 3; } else { c->a = OPER(c->a, m); ciclos = CIC; } } while (0)
#define ORA_(x, y) (uint8_t)(nz(c, (uint8_t)((x) | (y))), (uint8_t)((x) | (y)))
#define AND_(x, y) (uint8_t)(nz(c, (uint8_t)((x) & (y))), (uint8_t)((x) & (y)))
#define EOR_(x, y) (uint8_t)(nz(c, (uint8_t)((x) ^ (y))), (uint8_t)((x) ^ (y)))
#define ADC_(x, y) adc(c, (x), (y))
#define LDX(r, MODO, CIC) do { ad = MODO; r = RD(ad); nz(c, r); ciclos = CIC; } while (0)
#define STO(r, MODO, CIC) do { ad = MODO; WR(ad, r); ciclos = CIC; } while (0)
#define RMW(FN, MODO, CIC) do { ad = MODO; m = RD(ad); m = FN(c, m); WR(ad, m); ciclos = CIC; } while (0)
#define CMPX(r, MODO, CIC) do { ad = MODO; cmp(c, r, RD(ad)); ciclos = CIC; } while (0)
#define SBCX(MODO, CIC) do { ad = MODO; c->a = sbc(c, c->a, RD(ad)); ciclos = CIC; } while (0)
    switch (op) {
    /* ORA */
    case 0x09: ad = c->pc++; m = RD(ad); if (t) { uint16_t tz = (uint16_t)ZP(c->x); WR(tz, ORA_(RD(tz), m)); ciclos = 5; } else { c->a = ORA_(c->a, m); ciclos = 2; } break;
    case 0x05: ALU(ORA_, A_ZP, 4); break;
    case 0x15: ALU(ORA_, A_ZPX, 4); break;
    case 0x0D: ALU(ORA_, A_ABS, 5); break;
    case 0x1D: ALU(ORA_, A_ABX, 5); break;
    case 0x19: ALU(ORA_, A_ABY, 5); break;
    case 0x01: ALU(ORA_, A_IZX, 7); break;
    case 0x11: ALU(ORA_, A_IZY, 7); break;
    case 0x12: ALU(ORA_, A_IZ, 7); break;
    /* AND */
    case 0x29: ad = c->pc++; m = RD(ad); if (t) { uint16_t tz = (uint16_t)ZP(c->x); WR(tz, AND_(RD(tz), m)); ciclos = 5; } else { c->a = AND_(c->a, m); ciclos = 2; } break;
    case 0x25: ALU(AND_, A_ZP, 4); break;
    case 0x35: ALU(AND_, A_ZPX, 4); break;
    case 0x2D: ALU(AND_, A_ABS, 5); break;
    case 0x3D: ALU(AND_, A_ABX, 5); break;
    case 0x39: ALU(AND_, A_ABY, 5); break;
    case 0x21: ALU(AND_, A_IZX, 7); break;
    case 0x31: ALU(AND_, A_IZY, 7); break;
    case 0x32: ALU(AND_, A_IZ, 7); break;
    /* EOR */
    case 0x49: ad = c->pc++; m = RD(ad); if (t) { uint16_t tz = (uint16_t)ZP(c->x); WR(tz, EOR_(RD(tz), m)); ciclos = 5; } else { c->a = EOR_(c->a, m); ciclos = 2; } break;
    case 0x45: ALU(EOR_, A_ZP, 4); break;
    case 0x55: ALU(EOR_, A_ZPX, 4); break;
    case 0x4D: ALU(EOR_, A_ABS, 5); break;
    case 0x5D: ALU(EOR_, A_ABX, 5); break;
    case 0x59: ALU(EOR_, A_ABY, 5); break;
    case 0x41: ALU(EOR_, A_IZX, 7); break;
    case 0x51: ALU(EOR_, A_IZY, 7); break;
    case 0x52: ALU(EOR_, A_IZ, 7); break;
    /* ADC */
    case 0x69: ad = c->pc++; m = RD(ad); if (t) { uint16_t tz = (uint16_t)ZP(c->x); WR(tz, adc(c, RD(tz), m)); ciclos = 5; } else { c->a = adc(c, c->a, m); ciclos = 2; } break;
    case 0x65: ALU(ADC_, A_ZP, 4); break;
    case 0x75: ALU(ADC_, A_ZPX, 4); break;
    case 0x6D: ALU(ADC_, A_ABS, 5); break;
    case 0x7D: ALU(ADC_, A_ABX, 5); break;
    case 0x79: ALU(ADC_, A_ABY, 5); break;
    case 0x61: ALU(ADC_, A_IZX, 7); break;
    case 0x71: ALU(ADC_, A_IZY, 7); break;
    case 0x72: ALU(ADC_, A_IZ, 7); break;
    /* SBC */
    case 0xE9: c->a = sbc(c, c->a, f8(c)); ciclos = 2; break;
    case 0xE5: SBCX(A_ZP, 4); break;
    case 0xF5: SBCX(A_ZPX, 4); break;
    case 0xED: SBCX(A_ABS, 5); break;
    case 0xFD: SBCX(A_ABX, 5); break;
    case 0xF9: SBCX(A_ABY, 5); break;
    case 0xE1: SBCX(A_IZX, 7); break;
    case 0xF1: SBCX(A_IZY, 7); break;
    case 0xF2: SBCX(A_IZ, 7); break;
    /* CMP, CPX, CPY */
    case 0xC9: cmp(c, c->a, f8(c)); ciclos = 2; break;
    case 0xC5: CMPX(c->a, A_ZP, 4); break;
    case 0xD5: CMPX(c->a, A_ZPX, 4); break;
    case 0xCD: CMPX(c->a, A_ABS, 5); break;
    case 0xDD: CMPX(c->a, A_ABX, 5); break;
    case 0xD9: CMPX(c->a, A_ABY, 5); break;
    case 0xC1: CMPX(c->a, A_IZX, 7); break;
    case 0xD1: CMPX(c->a, A_IZY, 7); break;
    case 0xD2: CMPX(c->a, A_IZ, 7); break;
    case 0xE0: cmp(c, c->x, f8(c)); ciclos = 2; break;
    case 0xE4: CMPX(c->x, A_ZP, 4); break;
    case 0xEC: CMPX(c->x, A_ABS, 5); break;
    case 0xC0: cmp(c, c->y, f8(c)); ciclos = 2; break;
    case 0xC4: CMPX(c->y, A_ZP, 4); break;
    case 0xCC: CMPX(c->y, A_ABS, 5); break;
    /* cargas */
    case 0xA9: c->a = f8(c); nz(c, c->a); ciclos = 2; break;
    case 0xA5: LDX(c->a, A_ZP, 4); break;
    case 0xB5: LDX(c->a, A_ZPX, 4); break;
    case 0xAD: LDX(c->a, A_ABS, 5); break;
    case 0xBD: LDX(c->a, A_ABX, 5); break;
    case 0xB9: LDX(c->a, A_ABY, 5); break;
    case 0xA1: LDX(c->a, A_IZX, 7); break;
    case 0xB1: LDX(c->a, A_IZY, 7); break;
    case 0xB2: LDX(c->a, A_IZ, 7); break;
    case 0xA2: c->x = f8(c); nz(c, c->x); ciclos = 2; break;
    case 0xA6: LDX(c->x, A_ZP, 4); break;
    case 0xB6: LDX(c->x, A_ZPY, 4); break;
    case 0xAE: LDX(c->x, A_ABS, 5); break;
    case 0xBE: LDX(c->x, A_ABY, 5); break;
    case 0xA0: c->y = f8(c); nz(c, c->y); ciclos = 2; break;
    case 0xA4: LDX(c->y, A_ZP, 4); break;
    case 0xB4: LDX(c->y, A_ZPX, 4); break;
    case 0xAC: LDX(c->y, A_ABS, 5); break;
    case 0xBC: LDX(c->y, A_ABX, 5); break;
    /* almacenamientos */
    case 0x85: STO(c->a, A_ZP, 4); break;
    case 0x95: STO(c->a, A_ZPX, 4); break;
    case 0x8D: STO(c->a, A_ABS, 5); break;
    case 0x9D: STO(c->a, A_ABX, 5); break;
    case 0x99: STO(c->a, A_ABY, 5); break;
    case 0x81: STO(c->a, A_IZX, 7); break;
    case 0x91: STO(c->a, A_IZY, 7); break;
    case 0x92: STO(c->a, A_IZ, 7); break;
    case 0x86: STO(c->x, A_ZP, 4); break;
    case 0x96: STO(c->x, A_ZPY, 4); break;
    case 0x8E: STO(c->x, A_ABS, 5); break;
    case 0x84: STO(c->y, A_ZP, 4); break;
    case 0x94: STO(c->y, A_ZPX, 4); break;
    case 0x8C: STO(c->y, A_ABS, 5); break;
    case 0x64: STO(0, A_ZP, 4); break;
    case 0x74: STO(0, A_ZPX, 4); break;
    case 0x9C: STO(0, A_ABS, 5); break;
    case 0x9E: STO(0, A_ABX, 5); break;
    /* lectura, cambio, escritura */
    case 0x0A: c->a = asl(c, c->a); ciclos = 2; break;
    case 0x06: RMW(asl, A_ZP, 6); break;
    case 0x16: RMW(asl, A_ZPX, 6); break;
    case 0x0E: RMW(asl, A_ABS, 7); break;
    case 0x1E: RMW(asl, A_ABX, 7); break;
    case 0x4A: c->a = lsr(c, c->a); ciclos = 2; break;
    case 0x46: RMW(lsr, A_ZP, 6); break;
    case 0x56: RMW(lsr, A_ZPX, 6); break;
    case 0x4E: RMW(lsr, A_ABS, 7); break;
    case 0x5E: RMW(lsr, A_ABX, 7); break;
    case 0x2A: c->a = rol(c, c->a); ciclos = 2; break;
    case 0x26: RMW(rol, A_ZP, 6); break;
    case 0x36: RMW(rol, A_ZPX, 6); break;
    case 0x2E: RMW(rol, A_ABS, 7); break;
    case 0x3E: RMW(rol, A_ABX, 7); break;
    case 0x6A: c->a = ror(c, c->a); ciclos = 2; break;
    case 0x66: RMW(ror, A_ZP, 6); break;
    case 0x76: RMW(ror, A_ZPX, 6); break;
    case 0x6E: RMW(ror, A_ABS, 7); break;
    case 0x7E: RMW(ror, A_ABX, 7); break;
    case 0x1A: c->a++; nz(c, c->a); ciclos = 2; break;
    case 0x3A: c->a--; nz(c, c->a); ciclos = 2; break;
    case 0xE6: ad = A_ZP; m = (uint8_t)(RD(ad) + 1); WR(ad, m); nz(c, m); ciclos = 6; break;
    case 0xF6: ad = A_ZPX; m = (uint8_t)(RD(ad) + 1); WR(ad, m); nz(c, m); ciclos = 6; break;
    case 0xEE: ad = A_ABS; m = (uint8_t)(RD(ad) + 1); WR(ad, m); nz(c, m); ciclos = 7; break;
    case 0xFE: ad = A_ABX; m = (uint8_t)(RD(ad) + 1); WR(ad, m); nz(c, m); ciclos = 7; break;
    case 0xC6: ad = A_ZP; m = (uint8_t)(RD(ad) - 1); WR(ad, m); nz(c, m); ciclos = 6; break;
    case 0xD6: ad = A_ZPX; m = (uint8_t)(RD(ad) - 1); WR(ad, m); nz(c, m); ciclos = 6; break;
    case 0xCE: ad = A_ABS; m = (uint8_t)(RD(ad) - 1); WR(ad, m); nz(c, m); ciclos = 7; break;
    case 0xDE: ad = A_ABX; m = (uint8_t)(RD(ad) - 1); WR(ad, m); nz(c, m); ciclos = 7; break;
    case 0xE8: c->x++; nz(c, c->x); ciclos = 2; break;
    case 0xCA: c->x--; nz(c, c->x); ciclos = 2; break;
    case 0xC8: c->y++; nz(c, c->y); ciclos = 2; break;
    case 0x88: c->y--; nz(c, c->y); ciclos = 2; break;
    /* BIT, TSB, TRB, TST */
    case 0x89: m = f8(c); bit(c, m); ciclos = 2; break;
    case 0x24: bit(c, RD(A_ZP)); ciclos = 4; break;
    case 0x34: bit(c, RD(A_ZPX)); ciclos = 4; break;
    case 0x2C: bit(c, RD(A_ABS)); ciclos = 5; break;
    case 0x3C: bit(c, RD(A_ABX)); ciclos = 5; break;
    case 0x04: ad = A_ZP; m = RD(ad); c->p = (uint8_t)((c->p & ~(HUC_N | HUC_V | HUC_Z)) | (m & 0xC0) | ((c->a & m) ? 0 : HUC_Z)); WR(ad, m | c->a); ciclos = 6; break;
    case 0x0C: ad = A_ABS; m = RD(ad); c->p = (uint8_t)((c->p & ~(HUC_N | HUC_V | HUC_Z)) | (m & 0xC0) | ((c->a & m) ? 0 : HUC_Z)); WR(ad, m | c->a); ciclos = 7; break;
    case 0x14: ad = A_ZP; m = RD(ad); c->p = (uint8_t)((c->p & ~(HUC_N | HUC_V | HUC_Z)) | (m & 0xC0) | ((c->a & m) ? 0 : HUC_Z)); WR(ad, m & ~c->a); ciclos = 6; break;
    case 0x1C: ad = A_ABS; m = RD(ad); c->p = (uint8_t)((c->p & ~(HUC_N | HUC_V | HUC_Z)) | (m & 0xC0) | ((c->a & m) ? 0 : HUC_Z)); WR(ad, m & ~c->a); ciclos = 7; break;
    case 0x83: { uint8_t i = f8(c); tst(c, i, RD(A_ZP)); ciclos = 7; } break;
    case 0xA3: { uint8_t i = f8(c); tst(c, i, RD(A_ZPX)); ciclos = 7; } break;
    case 0x93: { uint8_t i = f8(c); tst(c, i, RD(A_ABS)); ciclos = 8; } break;
    case 0xB3: { uint8_t i = f8(c); tst(c, i, RD(A_ABX)); ciclos = 8; } break;
    /* saltos */
    case 0x4C: c->pc = f16(c); ciclos = 4; break;
    case 0x6C: ad = f16(c); c->pc = (uint16_t)(RD(ad) | RD((uint16_t)(ad + 1)) << 8); ciclos = 7; break;
    case 0x7C: ad = (uint16_t)(f16(c) + c->x); c->pc = (uint16_t)(RD(ad) | RD((uint16_t)(ad + 1)) << 8); ciclos = 7; break;
    case 0x20: ad = f16(c); c->pc--; push(c, (uint8_t)(c->pc >> 8)); push(c, (uint8_t)c->pc); c->pc = ad; ciclos = 7; break;
    case 0x44: { int8_t d = (int8_t)f8(c); c->pc--; push(c, (uint8_t)(c->pc >> 8)); push(c, (uint8_t)c->pc); c->pc = (uint16_t)(c->pc + 1 + d); ciclos = 8; } break;
    case 0x60: c->pc = pull16(c); c->pc++; ciclos = 7; break;
    case 0x40: c->p = pull(c); c->pc = pull16(c); ciclos = 7; break;
    case 0x00: c->pc++; push(c, (uint8_t)(c->pc >> 8)); push(c, (uint8_t)c->pc); push(c, (uint8_t)(c->p | HUC_B));
               c->p = (uint8_t)((c->p | HUC_I) & ~(HUC_D | HUC_T)); c->pc = (uint16_t)(RD(0xFFF6) | RD(0xFFF7) << 8); ciclos = 8; break;
    case 0x10: ciclos = rama(c, !(c->p & HUC_N)); break;
    case 0x30: ciclos = rama(c, c->p & HUC_N); break;
    case 0x50: ciclos = rama(c, !(c->p & HUC_V)); break;
    case 0x70: ciclos = rama(c, c->p & HUC_V); break;
    case 0x90: ciclos = rama(c, !(c->p & HUC_C)); break;
    case 0xB0: ciclos = rama(c, c->p & HUC_C); break;
    case 0xD0: ciclos = rama(c, !(c->p & HUC_Z)); break;
    case 0xF0: ciclos = rama(c, c->p & HUC_Z); break;
    case 0x80: ciclos = rama(c, 1); break;
    /* pila y registros */
    case 0x48: push(c, c->a); ciclos = 3; break;
    case 0x08: push(c, (uint8_t)(c->p | HUC_B)); ciclos = 3; break;
    case 0xDA: push(c, c->x); ciclos = 3; break;
    case 0x5A: push(c, c->y); ciclos = 3; break;
    case 0x68: c->a = pull(c); nz(c, c->a); ciclos = 4; break;
    case 0x28: c->p = pull(c); ciclos = 4; break;
    case 0xFA: c->x = pull(c); nz(c, c->x); ciclos = 4; break;
    case 0x7A: c->y = pull(c); nz(c, c->y); ciclos = 4; break;
    case 0xAA: c->x = c->a; nz(c, c->x); ciclos = 2; break;
    case 0xA8: c->y = c->a; nz(c, c->y); ciclos = 2; break;
    case 0x8A: c->a = c->x; nz(c, c->a); ciclos = 2; break;
    case 0x98: c->a = c->y; nz(c, c->a); ciclos = 2; break;
    case 0xBA: c->x = c->s; nz(c, c->x); ciclos = 2; break;
    case 0x9A: c->s = c->x; ciclos = 2; break;
    case 0x22: m = c->a; c->a = c->x; c->x = m; ciclos = 3; break;           /* SAX */
    case 0x42: m = c->a; c->a = c->y; c->y = m; ciclos = 3; break;           /* SAY */
    case 0x02: m = c->x; c->x = c->y; c->y = m; ciclos = 3; break;           /* SXY */
    case 0x62: c->a = 0; ciclos = 2; break;                                  /* CLA */
    case 0x82: c->x = 0; ciclos = 2; break;                                  /* CLX */
    case 0xC2: c->y = 0; ciclos = 2; break;                                  /* CLY */
    /* banderas */
    case 0x18: c->p &= (uint8_t)~HUC_C; ciclos = 2; break;
    case 0x38: c->p |= HUC_C; ciclos = 2; break;
    case 0x58: c->p &= (uint8_t)~HUC_I; ciclos = 2; break;
    case 0x78: c->p |= HUC_I; ciclos = 2; break;
    case 0xB8: c->p &= (uint8_t)~HUC_V; ciclos = 2; break;
    case 0xD8: c->p &= (uint8_t)~HUC_D; ciclos = 2; break;
    case 0xF8: c->p |= HUC_D; ciclos = 2; break;
    case 0xF4: c->p |= HUC_T; return c->veloz ? 2 : 8;                      /* SET: la T vale para la siguiente */
    /* lo propio del HuC6280 */
    case 0x54: c->veloz = 0; ciclos = 3; break;                              /* CSL */
    case 0xD4: c->veloz = 1; ciclos = 3; break;                              /* CSH */
    case 0x53: m = f8(c); for (int i = 0; i < 8; i++) if (m >> i & 1) c->mpr[i] = c->a; ciclos = 5; break;   /* TAM */
    case 0x43: m = f8(c); for (int i = 0; i < 8; i++) if (m >> i & 1) { c->a = c->mpr[i]; break; } ciclos = 4; break;   /* TMA */
    case 0x03: c->esc(c->ctx, 0x1FE000u, f8(c)); ciclos = 5; break;          /* ST0: el registro del video */
    case 0x13: c->esc(c->ctx, 0x1FE002u, f8(c)); ciclos = 5; break;          /* ST1 */
    case 0x23: c->esc(c->ctx, 0x1FE003u, f8(c)); ciclos = 5; break;          /* ST2 */
    case 0x73: ciclos = bloque(c, 0); break;
    case 0xC3: ciclos = bloque(c, 1); break;
    case 0xD3: ciclos = bloque(c, 2); break;
    case 0xE3: ciclos = bloque(c, 3); break;
    case 0xF3: ciclos = bloque(c, 4); break;
    default:
        if ((op & 0x0F) == 0x0F) {                                           /* BBR y BBS */
            uint8_t v = RD(A_ZP); int bitn = (op >> 4) & 7, set = op >= 0x80;
            ciclos = 4 + rama(c, ((v >> bitn) & 1) == set);
            break;
        }
        if ((op & 0x0F) == 0x07) {                                           /* RMB y SMB */
            ad = A_ZP; m = RD(ad); int bitn = (op >> 4) & 7;
            WR(ad, op >= 0x80 ? (m | (1 << bitn)) : (m & ~(1 << bitn))); ciclos = 7;
            break;
        }
        ciclos = 2;                                                          /* las que no existen: NOP */
        break;
    }
    return c->veloz ? ciclos : ciclos * 4;
}
