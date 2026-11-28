/* SOMA_380_SNES: ver spc700.h. "io" es un ciclo sin acceso al bus. */
#include "spc700.h"

#define FL(f) ((s->psw & (f)) != 0)

static inline uint8_t rd(struct spc700 *s, uint16_t a) { s->ciclos++; return s->lee(s->ctx, a); }
static inline void wr(struct spc700 *s, uint16_t a, uint8_t v) { s->ciclos++; s->esc(s->ctx, a, v); }
static inline void io(struct spc700 *s) { s->ciclos++; s->io(s->ctx); }
static inline uint8_t fe(struct spc700 *s) { return rd(s, s->pc++); }
static inline uint16_t dp(struct spc700 *s, uint8_t a) { return (uint16_t)((FL(S_P) ? 0x100 : 0) | a); }
static inline void push(struct spc700 *s, uint8_t v) { wr(s, (uint16_t)(0x100 | s->sp--), v); }
static inline uint8_t pull(struct spc700 *s) { return rd(s, (uint16_t)(0x100 | ++s->sp)); }
static inline void nz(struct spc700 *s, uint8_t v) { s->psw = (uint8_t)((s->psw & ~(S_N | S_Z)) | (v & 0x80) | (v ? 0 : S_Z)); }
static inline void nz16(struct spc700 *s, uint16_t v) { s->psw = (uint8_t)((s->psw & ~(S_N | S_Z)) | ((v >> 8) & 0x80) | (v ? 0 : S_Z)); }
static inline void pon(struct spc700 *s, uint8_t f, int v) { if (v) s->psw |= f; else s->psw &= (uint8_t)~f; }

static uint8_t adc(struct spc700 *s, uint8_t a, uint8_t b)
{
    int r = a + b + FL(S_C);
    pon(s, S_V, ~(a ^ b) & (a ^ r) & 0x80); pon(s, S_H, (a ^ b ^ r) & 0x10); pon(s, S_C, r > 0xFF);
    nz(s, (uint8_t)r); return (uint8_t)r;
}
static uint8_t alu(struct spc700 *s, int op, uint8_t a, uint8_t b)
{
    switch (op) {
    case 0: a |= b; break;
    case 1: a &= b; break;
    case 2: a ^= b; break;
    case 3: { int r = a - b; pon(s, S_C, r >= 0); nz(s, (uint8_t)r); return a; }
    case 4: return adc(s, a, b);
    case 5: return adc(s, a, (uint8_t)~b);
    }
    nz(s, a); return a;
}
static uint8_t desp(struct spc700 *s, int op, uint8_t v)
{
    int c;
    switch (op) {
    case 0: c = v >> 7; v = (uint8_t)(v << 1); break;                     /* ASL */
    case 1: c = v >> 7; v = (uint8_t)((v << 1) | FL(S_C)); break;         /* ROL */
    case 2: c = v & 1; v = (uint8_t)(v >> 1); break;                      /* LSR */
    case 3: c = v & 1; v = (uint8_t)((v >> 1) | (FL(S_C) << 7)); break;   /* ROR */
    case 4: v--; nz(s, v); return v;                                      /* DEC */
    default: v++; nz(s, v); return v;                                     /* INC */
    }
    pon(s, S_C, c); nz(s, v); return v;
}
static void rama(struct spc700 *s, int cond)
{
    int8_t o = (int8_t)fe(s);
    if (!cond) return;
    io(s); io(s); s->pc = (uint16_t)(s->pc + o);
}
static uint16_t palabra(struct spc700 *s, uint8_t d, int idle_medio)
{
    uint16_t l = rd(s, dp(s, d)); if (idle_medio) io(s);
    return (uint16_t)(l | (rd(s, dp(s, (uint8_t)(d + 1))) << 8));
}

void spc700_reinicia(struct spc700 *s)
{
    s->a = s->x = s->y = 0; s->sp = 0xEF; s->psw = 0x02; s->parada = 0;
    uint16_t l = s->lee(s->ctx, 0xFFFE); s->pc = (uint16_t)(l | (s->lee(s->ctx, 0xFFFF) << 8));
}

void spc700_paso(struct spc700 *s)
{
    if (s->parada) { io(s); io(s); return; }
    uint8_t op = fe(s);
    uint8_t lo = op & 0x1F;
    /* ---- las 6 operaciones de la ALU con A (filas 0 a A, columnas 4-9 y 14-19) */
    if (op < 0xC0 && ((lo >= 0x04 && lo <= 0x09) || (lo >= 0x14 && lo <= 0x19))) {
        int f = op >> 5; uint8_t v; uint16_t a;
        switch (lo) {
        case 0x04: v = rd(s, dp(s, fe(s))); s->a = alu(s, f, s->a, v); return;                         /* A,d */
        case 0x05: a = fe(s); a |= (uint16_t)(fe(s) << 8); s->a = alu(s, f, s->a, rd(s, a)); return;   /* A,!a */
        case 0x06: rd(s, s->pc); s->a = alu(s, f, s->a, rd(s, dp(s, s->x))); return;                   /* A,(X) */
        case 0x07: { uint8_t d = (uint8_t)(fe(s) + s->x); io(s); a = palabra(s, d, 0); s->a = alu(s, f, s->a, rd(s, a)); return; }   /* A,[d+X] */
        case 0x08: s->a = alu(s, f, s->a, fe(s)); return;                                                /* A,#i */
        case 0x09: { uint8_t ds = fe(s); uint8_t sv = rd(s, dp(s, ds)); uint8_t dd = fe(s); uint8_t dv = rd(s, dp(s, dd));   /* dd,ds */
                     v = alu(s, f, dv, sv); if (f == 3) io(s); else wr(s, dp(s, dd), v); return; }
        case 0x14: { uint8_t d = fe(s); io(s); s->a = alu(s, f, s->a, rd(s, dp(s, (uint8_t)(d + s->x)))); return; }   /* A,d+X */
        case 0x15: case 0x16: a = fe(s); a |= (uint16_t)(fe(s) << 8); io(s);                          /* A,!a+X / A,!a+Y */
                   s->a = alu(s, f, s->a, rd(s, (uint16_t)(a + (lo == 0x15 ? s->x : s->y)))); return;
        case 0x17: { uint8_t d = fe(s); io(s); a = palabra(s, d, 0); s->a = alu(s, f, s->a, rd(s, (uint16_t)(a + s->y))); return; }   /* A,[d]+Y */
        case 0x18: { uint8_t i = fe(s); uint8_t d = fe(s); uint8_t dv = rd(s, dp(s, d));               /* d,#i */
                     v = alu(s, f, dv, i); if (f == 3) io(s); else wr(s, dp(s, d), v); return; }
        case 0x19: { rd(s, s->pc); uint8_t sv = rd(s, dp(s, s->y)); uint8_t dv = rd(s, dp(s, s->x));   /* (X),(Y) */
                     v = alu(s, f, dv, sv); if (f == 3) io(s); else wr(s, dp(s, s->x), v); return; }
        }
    }
    /* ---- desplazamientos, INC y DEC en memoria y en A (columnas B y C de las filas 0-7 y 8-B) */
    if ((lo == 0x0B || lo == 0x0C || lo == 0x1B || lo == 0x1C) && op < 0xC0) {
        int fila = op >> 5;                       /* 0 ASL, 1 ROL, 2 LSR, 3 ROR, 4 DEC, 5 INC */
        uint8_t v; uint16_t a;
        switch (lo) {
        case 0x0B: { uint8_t d = fe(s); v = rd(s, dp(s, d)); wr(s, dp(s, d), desp(s, fila, v)); return; }
        case 0x0C: a = fe(s); a |= (uint16_t)(fe(s) << 8); v = rd(s, a); wr(s, a, desp(s, fila, v)); return;
        case 0x1B: { uint8_t d = (uint8_t)(fe(s) + s->x); io(s); v = rd(s, dp(s, d)); wr(s, dp(s, d), desp(s, fila, v)); return; }
        case 0x1C: rd(s, s->pc); s->a = desp(s, fila, s->a); return;
        }
    }

    switch (op) {
    /* ---- ramas */
    case 0x10: rama(s, !FL(S_N)); break; case 0x30: rama(s, FL(S_N)); break;
    case 0x50: rama(s, !FL(S_V)); break; case 0x70: rama(s, FL(S_V)); break;
    case 0x90: rama(s, !FL(S_C)); break; case 0xB0: rama(s, FL(S_C)); break;
    case 0xD0: rama(s, !FL(S_Z)); break; case 0xF0: rama(s, FL(S_Z)); break;
    case 0x2F: { int8_t o = (int8_t)fe(s); io(s); io(s); s->pc = (uint16_t)(s->pc + o); break; }       /* BRA */
    case 0x03: case 0x23: case 0x43: case 0x63: case 0x83: case 0xA3: case 0xC3: case 0xE3:            /* BBS d.b,r */
    case 0x13: case 0x33: case 0x53: case 0x73: case 0x93: case 0xB3: case 0xD3: case 0xF3: {          /* BBC d.b,r */
        uint8_t d = fe(s); uint8_t v = rd(s, dp(s, d)); io(s);
        int b = (v >> (op >> 5)) & 1; rama(s, (op & 0x10) ? !b : b); break; }
    case 0x2E: { uint8_t d = fe(s); uint8_t v = rd(s, dp(s, d)); io(s); rama(s, s->a != v); break; }   /* CBNE d */
    case 0xDE: { uint8_t d = fe(s); io(s); uint8_t v = rd(s, dp(s, (uint8_t)(d + s->x))); io(s); rama(s, s->a != v); break; }   /* CBNE d+X */
    case 0x6E: { uint8_t d = fe(s); uint8_t v = (uint8_t)(rd(s, dp(s, d)) - 1); wr(s, dp(s, d), v); rama(s, v != 0); break; }   /* DBNZ d */
    case 0xFE: { rd(s, s->pc); io(s); s->y--; rama(s, s->y != 0); break; }                           /* DBNZ Y */
    /* ---- saltos y llamadas */
    case 0x5F: { uint16_t a = fe(s); a |= (uint16_t)(fe(s) << 8); s->pc = a; break; }                  /* JMP !a */
    case 0x1F: { uint16_t a = fe(s); a |= (uint16_t)(fe(s) << 8); io(s); a = (uint16_t)(a + s->x);    /* JMP [!a+X] */
                 uint16_t l = rd(s, a); s->pc = (uint16_t)(l | (rd(s, (uint16_t)(a + 1)) << 8)); break; }
    case 0x3F: { uint16_t a = fe(s); a |= (uint16_t)(fe(s) << 8); io(s); push(s, (uint8_t)(s->pc >> 8)); push(s, (uint8_t)s->pc); io(s); io(s); s->pc = a; break; }   /* CALL */
    case 0x4F: { uint8_t u = fe(s); io(s); push(s, (uint8_t)(s->pc >> 8)); push(s, (uint8_t)s->pc); io(s); s->pc = (uint16_t)(0xFF00 | u); break; }   /* PCALL */
    case 0x01: case 0x11: case 0x21: case 0x31: case 0x41: case 0x51: case 0x61: case 0x71:           /* TCALL n */
    case 0x81: case 0x91: case 0xA1: case 0xB1: case 0xC1: case 0xD1: case 0xE1: case 0xF1: {
        rd(s, s->pc); io(s); push(s, (uint8_t)(s->pc >> 8)); push(s, (uint8_t)s->pc); io(s);
        uint16_t v = (uint16_t)(0xFFDE - 2 * (op >> 4)); uint16_t l = rd(s, v); s->pc = (uint16_t)(l | (rd(s, (uint16_t)(v + 1)) << 8)); break; }
    case 0x0F: {                                                                                        /* BRK */
        rd(s, s->pc); push(s, (uint8_t)(s->pc >> 8)); push(s, (uint8_t)s->pc); push(s, s->psw); io(s);
        uint16_t l = rd(s, 0xFFDE); s->pc = (uint16_t)(l | (rd(s, 0xFFDF) << 8));
        s->psw = (uint8_t)((s->psw | S_B) & ~S_I); break; }
    case 0x6F: { rd(s, s->pc); io(s); uint16_t l = pull(s); s->pc = (uint16_t)(l | (pull(s) << 8)); break; }   /* RET */
    case 0x7F: { rd(s, s->pc); io(s); s->psw = pull(s); uint16_t l = pull(s); s->pc = (uint16_t)(l | (pull(s) << 8)); break; }   /* RETI */
    /* ---- pila */
    case 0x0D: rd(s, s->pc); push(s, s->psw); io(s); break;
    case 0x2D: rd(s, s->pc); push(s, s->a); io(s); break;
    case 0x4D: rd(s, s->pc); push(s, s->x); io(s); break;
    case 0x6D: rd(s, s->pc); push(s, s->y); io(s); break;
    case 0x8E: rd(s, s->pc); io(s); s->psw = pull(s); break;
    case 0xAE: rd(s, s->pc); io(s); s->a = pull(s); break;
    case 0xCE: rd(s, s->pc); io(s); s->x = pull(s); break;
    case 0xEE: rd(s, s->pc); io(s); s->y = pull(s); break;
    /* ---- bits */
    case 0x02: case 0x22: case 0x42: case 0x62: case 0x82: case 0xA2: case 0xC2: case 0xE2:            /* SET1 d.b */
    case 0x12: case 0x32: case 0x52: case 0x72: case 0x92: case 0xB2: case 0xD2: case 0xF2: {          /* CLR1 d.b */
        uint8_t d = fe(s); uint8_t v = rd(s, dp(s, d)); uint8_t m = (uint8_t)(1 << (op >> 5));
        wr(s, dp(s, d), (op & 0x10) ? (uint8_t)(v & ~m) : (uint8_t)(v | m)); break; }
    case 0x0E: case 0x4E: {                                                                            /* TSET1 / TCLR1 !a */
        uint16_t a = fe(s); a |= (uint16_t)(fe(s) << 8); uint8_t v = rd(s, a);
        nz(s, (uint8_t)(s->a - v)); rd(s, a); wr(s, a, op == 0x0E ? (uint8_t)(v | s->a) : (uint8_t)(v & ~s->a)); break; }
    case 0x0A: case 0x2A: case 0x4A: case 0x6A: case 0x8A: case 0xAA: case 0xCA: case 0xEA: {          /* OR1 AND1 EOR1 MOV1 NOT1 */
        uint16_t a = fe(s); a |= (uint16_t)(fe(s) << 8); int b = a >> 13; a &= 0x1FFF;
        uint8_t v = rd(s, a); int bit = (v >> b) & 1;
        switch (op) {
        case 0x0A: io(s); pon(s, S_C, FL(S_C) | bit); break;
        case 0x2A: io(s); pon(s, S_C, FL(S_C) | !bit); break;
        case 0x4A: pon(s, S_C, FL(S_C) & bit); break;
        case 0x6A: pon(s, S_C, FL(S_C) & !bit); break;
        case 0x8A: io(s); pon(s, S_C, FL(S_C) ^ bit); break;
        case 0xAA: pon(s, S_C, bit); break;
        case 0xCA: io(s); v = (uint8_t)((v & ~(1 << b)) | (FL(S_C) << b)); wr(s, a, v); break;
        case 0xEA: v ^= (uint8_t)(1 << b); wr(s, a, v); break;
        }
        break; }
    /* ---- banderas */
    case 0x20: rd(s, s->pc); s->psw &= (uint8_t)~S_P; break;
    case 0x40: rd(s, s->pc); s->psw |= S_P; break;
    case 0x60: rd(s, s->pc); s->psw &= (uint8_t)~S_C; break;
    case 0x80: rd(s, s->pc); s->psw |= S_C; break;
    case 0xE0: rd(s, s->pc); s->psw &= (uint8_t)~(S_V | S_H); break;
    case 0xED: rd(s, s->pc); io(s); s->psw ^= S_C; break;
    case 0xA0: rd(s, s->pc); io(s); s->psw |= S_I; break;
    case 0xC0: rd(s, s->pc); io(s); s->psw &= (uint8_t)~S_I; break;
    /* ---- MOV */
    case 0xE4: s->a = rd(s, dp(s, fe(s))); nz(s, s->a); break;
    case 0xE5: { uint16_t a = fe(s); a |= (uint16_t)(fe(s) << 8); s->a = rd(s, a); nz(s, s->a); break; }
    case 0xE6: rd(s, s->pc); s->a = rd(s, dp(s, s->x)); nz(s, s->a); break;
    case 0xE7: { uint8_t d = (uint8_t)(fe(s) + s->x); io(s); uint16_t a = palabra(s, d, 0); s->a = rd(s, a); nz(s, s->a); break; }
    case 0xE8: s->a = fe(s); nz(s, s->a); break;
    case 0xF4: { uint8_t d = fe(s); io(s); s->a = rd(s, dp(s, (uint8_t)(d + s->x))); nz(s, s->a); break; }
    case 0xF5: case 0xF6: { uint16_t a = fe(s); a |= (uint16_t)(fe(s) << 8); io(s); s->a = rd(s, (uint16_t)(a + (op == 0xF5 ? s->x : s->y))); nz(s, s->a); break; }
    case 0xF7: { uint8_t d = fe(s); io(s); uint16_t a = palabra(s, d, 0); s->a = rd(s, (uint16_t)(a + s->y)); nz(s, s->a); break; }
    case 0xBF: rd(s, s->pc); s->a = rd(s, dp(s, s->x++)); io(s); nz(s, s->a); break;                  /* MOV A,(X)+ */
    case 0xF8: s->x = rd(s, dp(s, fe(s))); nz(s, s->x); break;
    case 0xF9: { uint8_t d = fe(s); io(s); s->x = rd(s, dp(s, (uint8_t)(d + s->y))); nz(s, s->x); break; }
    case 0xE9: { uint16_t a = fe(s); a |= (uint16_t)(fe(s) << 8); s->x = rd(s, a); nz(s, s->x); break; }
    case 0xCD: s->x = fe(s); nz(s, s->x); break;
    case 0xEB: s->y = rd(s, dp(s, fe(s))); nz(s, s->y); break;
    case 0xFB: { uint8_t d = fe(s); io(s); s->y = rd(s, dp(s, (uint8_t)(d + s->x))); nz(s, s->y); break; }
    case 0xEC: { uint16_t a = fe(s); a |= (uint16_t)(fe(s) << 8); s->y = rd(s, a); nz(s, s->y); break; }
    case 0x8D: s->y = fe(s); nz(s, s->y); break;
    /* stores: leen antes de escribir */
    case 0xC4: { uint8_t d = fe(s); rd(s, dp(s, d)); wr(s, dp(s, d), s->a); break; }
    case 0xD8: { uint8_t d = fe(s); rd(s, dp(s, d)); wr(s, dp(s, d), s->x); break; }
    case 0xCB: { uint8_t d = fe(s); rd(s, dp(s, d)); wr(s, dp(s, d), s->y); break; }
    case 0xC5: case 0xC9: case 0xCC: { uint16_t a = fe(s); a |= (uint16_t)(fe(s) << 8); rd(s, a); wr(s, a, op == 0xC5 ? s->a : op == 0xC9 ? s->x : s->y); break; }
    case 0xC6: rd(s, s->pc); rd(s, dp(s, s->x)); wr(s, dp(s, s->x), s->a); break;
    case 0xC7: { uint8_t d = (uint8_t)(fe(s) + s->x); io(s); uint16_t a = palabra(s, d, 0); rd(s, a); wr(s, a, s->a); break; }
    case 0xD4: { uint8_t d = (uint8_t)(fe(s) + s->x); io(s); rd(s, dp(s, d)); wr(s, dp(s, d), s->a); break; }
    case 0xDB: { uint8_t d = (uint8_t)(fe(s) + s->x); io(s); rd(s, dp(s, d)); wr(s, dp(s, d), s->y); break; }
    case 0xD9: { uint8_t d = (uint8_t)(fe(s) + s->y); io(s); rd(s, dp(s, d)); wr(s, dp(s, d), s->x); break; }
    case 0xD5: case 0xD6: { uint16_t a = fe(s); a |= (uint16_t)(fe(s) << 8); io(s); a = (uint16_t)(a + (op == 0xD5 ? s->x : s->y)); rd(s, a); wr(s, a, s->a); break; }
    case 0xD7: { uint8_t d = fe(s); uint16_t a = palabra(s, d, 0); io(s); a = (uint16_t)(a + s->y); rd(s, a); wr(s, a, s->a); break; }
    case 0xAF: rd(s, s->pc); io(s); wr(s, dp(s, s->x++), s->a); break;                              /* MOV (X)+,A */
    case 0x8F: { uint8_t i = fe(s); uint8_t d = fe(s); rd(s, dp(s, d)); wr(s, dp(s, d), i); break; } /* MOV d,#i */
    case 0xFA: { uint8_t ds = fe(s); uint8_t v = rd(s, dp(s, ds)); uint8_t dd = fe(s); wr(s, dp(s, dd), v); break; }   /* MOV dd,ds */
    /* entre registros */
    case 0x5D: rd(s, s->pc); s->x = s->a; nz(s, s->x); break;
    case 0x7D: rd(s, s->pc); s->a = s->x; nz(s, s->a); break;
    case 0xDD: rd(s, s->pc); s->a = s->y; nz(s, s->a); break;
    case 0xFD: rd(s, s->pc); s->y = s->a; nz(s, s->y); break;
    case 0x9D: rd(s, s->pc); s->x = s->sp; nz(s, s->x); break;
    case 0xBD: rd(s, s->pc); s->sp = s->x; break;
    /* ---- comparaciones y aritmetica de X e Y */
    case 0xC8: { int r = s->x - fe(s); pon(s, S_C, r >= 0); nz(s, (uint8_t)r); break; }
    case 0xAD: { int r = s->y - fe(s); pon(s, S_C, r >= 0); nz(s, (uint8_t)r); break; }
    case 0x3E: { int r = s->x - rd(s, dp(s, fe(s))); pon(s, S_C, r >= 0); nz(s, (uint8_t)r); break; }
    case 0x7E: { int r = s->y - rd(s, dp(s, fe(s))); pon(s, S_C, r >= 0); nz(s, (uint8_t)r); break; }
    case 0x1E: case 0x5E: { uint16_t a = fe(s); a |= (uint16_t)(fe(s) << 8); int r = (op == 0x1E ? s->x : s->y) - rd(s, a); pon(s, S_C, r >= 0); nz(s, (uint8_t)r); break; }
    case 0x1D: rd(s, s->pc); s->x--; nz(s, s->x); break;
    case 0x3D: rd(s, s->pc); s->x++; nz(s, s->x); break;
    case 0xDC: rd(s, s->pc); s->y--; nz(s, s->y); break;
    case 0xFC: rd(s, s->pc); s->y++; nz(s, s->y); break;
    /* ---- 16 bits */
    case 0x1A: case 0x3A: {                                                                           /* DECW / INCW */
        uint8_t d = fe(s); uint16_t v = rd(s, dp(s, d)); int dlt = op == 0x3A ? 1 : -1;
        uint16_t r = (uint16_t)(v + dlt); wr(s, dp(s, d), (uint8_t)r);
        v = (uint16_t)(v | (rd(s, dp(s, (uint8_t)(d + 1))) << 8)); r = (uint16_t)(v + dlt);
        wr(s, dp(s, (uint8_t)(d + 1)), (uint8_t)(r >> 8)); nz16(s, r); break; }
    case 0x5A: { uint8_t d = fe(s); uint16_t w = palabra(s, d, 0); int r = ((s->y << 8) | s->a) - w; pon(s, S_C, r >= 0); nz16(s, (uint16_t)r); break; }   /* CMPW */
    case 0x7A: case 0x9A: {                                                                           /* ADDW / SUBW */
        uint8_t d = fe(s); uint16_t w = palabra(s, d, 1), ya = (uint16_t)((s->y << 8) | s->a);
        if (op == 0x9A) w = (uint16_t)~w;
        int r = ya + w + (op == 0x9A ? 1 : 0);
        pon(s, S_V, ~(ya ^ w) & (ya ^ r) & 0x8000); pon(s, S_H, (ya ^ w ^ r) & 0x1000); pon(s, S_C, r > 0xFFFF);
        s->a = (uint8_t)r; s->y = (uint8_t)(r >> 8); nz16(s, (uint16_t)r); break; }
    case 0xBA: { uint8_t d = fe(s); uint16_t w = palabra(s, d, 1); s->a = (uint8_t)w; s->y = (uint8_t)(w >> 8); nz16(s, w); break; }   /* MOVW YA,d */
    case 0xDA: { uint8_t d = fe(s); rd(s, dp(s, d)); wr(s, dp(s, d), s->a); wr(s, dp(s, (uint8_t)(d + 1)), s->y); break; }   /* MOVW d,YA */
    case 0xCF: { rd(s, s->pc); for (int i = 0; i < 7; i++) io(s); uint16_t r = (uint16_t)(s->y * s->a); s->a = (uint8_t)r; s->y = (uint8_t)(r >> 8); nz(s, s->y); break; }   /* MUL */
    case 0x9E: {                                                                                      /* DIV */
        rd(s, s->pc); for (int i = 0; i < 10; i++) io(s);
        uint16_t ya = (uint16_t)((s->y << 8) | s->a); unsigned x = s->x;
        pon(s, S_H, (s->y & 15) >= (x & 15)); pon(s, S_V, s->y >= x);
        if (s->y < (x << 1)) { s->a = (uint8_t)(ya / x); s->y = (uint8_t)(ya % x); }
        else { s->a = (uint8_t)(255 - (ya - (x << 9)) / (256 - x)); s->y = (uint8_t)(x + (ya - (x << 9)) % (256 - x)); }
        nz(s, s->a); break; }
    case 0x9F: rd(s, s->pc); io(s); io(s); io(s); s->a = (uint8_t)((s->a >> 4) | (s->a << 4)); nz(s, s->a); break;   /* XCN */
    case 0xDF: rd(s, s->pc); io(s);                                                                 /* DAA */
        if (FL(S_C) || s->a > 0x99) { s->a = (uint8_t)(s->a + 0x60); s->psw |= S_C; }
        if (FL(S_H) || (s->a & 15) > 9) s->a = (uint8_t)(s->a + 6);
        nz(s, s->a); break;
    case 0xBE: rd(s, s->pc); io(s);                                                                 /* DAS */
        if (!FL(S_C) || s->a > 0x99) { s->a = (uint8_t)(s->a - 0x60); s->psw &= (uint8_t)~S_C; }
        if (!FL(S_H) || (s->a & 15) > 9) s->a = (uint8_t)(s->a - 6);
        nz(s, s->a); break;
    /* ---- el resto */
    case 0x00: rd(s, s->pc); break;                                                                 /* NOP */
    case 0xEF: case 0xFF: rd(s, s->pc); io(s); s->parada = 1; break;                               /* SLEEP / STOP */
    }
}
