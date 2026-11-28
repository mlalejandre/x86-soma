/* SOMA_380_SNES: ver cpu65816.h. Las secuencias de ciclos siguen la hoja de datos del 65C816 (y las comprobaciones de
 * SingleStepTests): "io" es un ciclo interno; los accesos van por lee/esc con la direccion de 24 bits. */
#include "cpu65816.h"

#define F(f) ((c->p & (f)) != 0)
#define M8 (c->e || F(W_M))
#define X8 (c->e || F(W_X))

static inline uint8_t rd(struct c65816 *c, uint32_t a) { c->ciclos++; return c->lee(c->ctx, a & 0xFFFFFF); }
static inline void wr(struct c65816 *c, uint32_t a, uint8_t v) { c->ciclos++; c->esc(c->ctx, a & 0xFFFFFF, v); }
static inline void io(struct c65816 *c) { c->ciclos++; c->io(c->ctx); }
static inline uint8_t f8(struct c65816 *c) { uint8_t v = rd(c, ((uint32_t)c->pb << 16) | c->pc); c->pc++; return v; }
static inline uint16_t f16(struct c65816 *c) { uint16_t l = f8(c); return (uint16_t)(l | (f8(c) << 8)); }

/* pagina directa: en emulacion con DL = 0 se queda en su pagina */
static inline uint8_t rdir(struct c65816 *c, uint16_t a)
{
    if (c->e && !(c->d & 0xFF)) return rd(c, (c->d & 0xFF00) | (a & 0xFF));
    return rd(c, (uint16_t)(c->d + a));
}
static inline uint8_t rdirN(struct c65816 *c, uint16_t a) { return rd(c, (uint16_t)(c->d + a)); }
static inline void idle2(struct c65816 *c) { if (c->d & 0xFF) io(c); }

/* la pila: las instrucciones del 6502 se quedan en la pagina 1 en emulacion; las nuevas no (y luego S.h = 1) */
static inline void push(struct c65816 *c, uint8_t v) { wr(c, c->s, v); if (c->e) c->s = (uint16_t)(0x100 | ((c->s - 1) & 0xFF)); else c->s--; }
static inline uint8_t pull(struct c65816 *c) { if (c->e) c->s = (uint16_t)(0x100 | ((c->s + 1) & 0xFF)); else c->s++; return rd(c, c->s); }
static inline void pushN(struct c65816 *c, uint8_t v) { wr(c, c->s, v); c->s--; }
static inline uint8_t pullN(struct c65816 *c) { c->s++; return rd(c, c->s); }
static inline void fixS(struct c65816 *c) { if (c->e) c->s = (uint16_t)(0x100 | (c->s & 0xFF)); }

static inline void nz8(struct c65816 *c, uint8_t v) { c->p = (uint8_t)((c->p & ~(W_N | W_Z)) | (v & 0x80) | (v ? 0 : W_Z)); }
static inline void nz16(struct c65816 *c, uint16_t v) { c->p = (uint8_t)((c->p & ~(W_N | W_Z)) | ((v >> 8) & 0x80) | (v ? 0 : W_Z)); }
static inline void setp(struct c65816 *c, uint8_t v)
{
    c->p = c->e ? (uint8_t)(v | W_M | W_X) : v;
    if (c->p & W_X) { c->x &= 0xFF; c->y &= 0xFF; }
}

/* ---------------------------------------------------------------- direcciones efectivas */
/* un operando en memoria: su direccion y si el segundo byte se queda en el banco 0 (pagina directa y pila) */
struct ea { uint32_t a; int b0; };
static inline uint32_t sig(struct ea e) { return e.b0 ? (e.a & 0xFF0000) | ((e.a + 1) & 0xFFFF) : (e.a + 1) & 0xFFFFFF; }

enum { M_IMM, M_ABS, M_ABSX, M_ABSY, M_ABSL, M_ABSLX, M_DP, M_DPX, M_DPY, M_DPI, M_DPIX, M_DPIY, M_DPIL, M_DPILY, M_SR, M_SRIY };

/* escribe = 1 para escrituras y lectura-modificacion-escritura (siempre pagan el ciclo del indice) */
static struct ea calcula(struct c65816 *c, int modo, int escribe)
{
    struct ea e = { 0, 0 };
    uint32_t dbk = (uint32_t)c->db << 16;
    switch (modo) {
    case M_ABS: e.a = dbk | f16(c); break;
    case M_ABSX: case M_ABSY: {
        uint16_t b = f16(c), ix = modo == M_ABSX ? c->x : c->y;
        if (escribe || !X8 || ((b ^ (uint16_t)(b + ix)) & 0xFF00)) io(c);
        e.a = ((dbk | b) + ix) & 0xFFFFFF; break; }
    case M_ABSL: { uint32_t l = f16(c); e.a = l | ((uint32_t)f8(c) << 16); break; }
    case M_ABSLX: { uint32_t l = f16(c); l |= (uint32_t)f8(c) << 16; e.a = (l + c->x) & 0xFFFFFF; break; }
    case M_DP: { uint8_t o = f8(c); idle2(c); e.a = (uint16_t)(c->d + o); e.b0 = 1; break; }
    case M_DPX: case M_DPY: {
        uint8_t o = f8(c); idle2(c); io(c);
        uint16_t ix = modo == M_DPX ? c->x : c->y;
        if (c->e && !(c->d & 0xFF)) e.a = (c->d & 0xFF00) | ((o + ix) & 0xFF);
        else e.a = (uint16_t)(c->d + o + ix);
        e.b0 = 1; break; }
    case M_DPI: { uint8_t o = f8(c); idle2(c); uint16_t p = rdir(c, o); p |= (uint16_t)(rdir(c, (uint16_t)(o + 1)) << 8); e.a = dbk | p; break; }
    case M_DPIX: {
        uint8_t o = f8(c); idle2(c); io(c);
        uint16_t b = (uint16_t)(o + c->x), p = rdir(c, b); p |= (uint16_t)(rdir(c, (uint16_t)(b + 1)) << 8);
        e.a = dbk | p; break; }
    case M_DPIY: {
        uint8_t o = f8(c); idle2(c); uint16_t p = rdir(c, o); p |= (uint16_t)(rdir(c, (uint16_t)(o + 1)) << 8);
        if (escribe || !X8 || ((p ^ (uint16_t)(p + c->y)) & 0xFF00)) io(c);
        e.a = ((dbk | p) + c->y) & 0xFFFFFF; break; }
    case M_DPIL: case M_DPILY: {
        uint8_t o = f8(c); idle2(c);
        uint32_t p = rdirN(c, o); p |= (uint32_t)rdirN(c, (uint16_t)(o + 1)) << 8; p |= (uint32_t)rdirN(c, (uint16_t)(o + 2)) << 16;
        e.a = modo == M_DPILY ? (p + c->y) & 0xFFFFFF : p; break; }
    case M_SR: { uint8_t o = f8(c); io(c); e.a = (uint16_t)(c->s + o); e.b0 = 1; break; }
    case M_SRIY: {
        uint8_t o = f8(c); io(c);
        uint16_t b = (uint16_t)(c->s + o), p = rd(c, b); p |= (uint16_t)(rd(c, (uint16_t)(b + 1)) << 8);
        io(c);
        e.a = ((dbk | p) + c->y) & 0xFFFFFF; break; }
    }
    return e;
}

/* ---------------------------------------------------------------- operaciones */
static void adc8(struct c65816 *c, uint8_t d)
{
    uint8_t a = (uint8_t)c->a; int r, cy = F(W_C);
    if (!F(W_D)) r = a + d + cy;
    else {
        r = (a & 0x0F) + (d & 0x0F) + cy; if (r > 0x09) r += 0x06; cy = r > 0x0F;
        r = (a & 0xF0) + (d & 0xF0) + (cy << 4) + (r & 0x0F);
    }
    int v = ~(a ^ d) & (a ^ r) & 0x80;
    if (F(W_D) && r > 0x9F) r += 0x60;
    c->p = (uint8_t)((c->p & ~(W_C | W_V)) | (r > 0xFF ? W_C : 0) | (v ? W_V : 0));
    c->a = (uint16_t)((c->a & 0xFF00) | (r & 0xFF)); nz8(c, (uint8_t)r);
}
static void sbc8(struct c65816 *c, uint8_t d)
{
    uint8_t a = (uint8_t)c->a; int r, cy = F(W_C); d = (uint8_t)~d;
    if (!F(W_D)) r = a + d + cy;
    else {
        r = (a & 0x0F) + (d & 0x0F) + cy; if (r <= 0x0F) r -= 0x06; cy = r > 0x0F;
        r = (a & 0xF0) + (d & 0xF0) + (cy << 4) + (r & 0x0F);
    }
    int v = ~(a ^ d) & (a ^ r) & 0x80;
    if (F(W_D) && r <= 0xFF) r -= 0x60;
    c->p = (uint8_t)((c->p & ~(W_C | W_V)) | (r > 0xFF ? W_C : 0) | (v ? W_V : 0));
    c->a = (uint16_t)((c->a & 0xFF00) | (r & 0xFF)); nz8(c, (uint8_t)r);
}
static void adc16(struct c65816 *c, uint16_t d)
{
    uint16_t a = c->a; int r, cy = F(W_C);
    if (!F(W_D)) r = a + d + cy;
    else {
        r = (a & 0x000F) + (d & 0x000F) + cy; if (r > 0x0009) r += 0x0006; cy = r > 0x000F;
        r = (a & 0x00F0) + (d & 0x00F0) + (cy << 4) + (r & 0x000F); if (r > 0x009F) r += 0x0060; cy = r > 0x00FF;
        r = (a & 0x0F00) + (d & 0x0F00) + (cy << 8) + (r & 0x00FF); if (r > 0x09FF) r += 0x0600; cy = r > 0x0FFF;
        r = (a & 0xF000) + (d & 0xF000) + (cy << 12) + (r & 0x0FFF);
    }
    int v = ~(a ^ d) & (a ^ r) & 0x8000;
    if (F(W_D) && r > 0x9FFF) r += 0x6000;
    c->p = (uint8_t)((c->p & ~(W_C | W_V)) | (r > 0xFFFF ? W_C : 0) | (v ? W_V : 0));
    c->a = (uint16_t)r; nz16(c, c->a);
}
static void sbc16(struct c65816 *c, uint16_t d)
{
    uint16_t a = c->a; int r, cy = F(W_C); d = (uint16_t)~d;
    if (!F(W_D)) r = a + d + cy;
    else {
        r = (a & 0x000F) + (d & 0x000F) + cy; if (r <= 0x000F) r -= 0x0006; cy = r > 0x000F;
        r = (a & 0x00F0) + (d & 0x00F0) + (cy << 4) + (r & 0x000F); if (r <= 0x00FF) r -= 0x0060; cy = r > 0x00FF;
        r = (a & 0x0F00) + (d & 0x0F00) + (cy << 8) + (r & 0x00FF); if (r <= 0x0FFF) r -= 0x0600; cy = r > 0x0FFF;
        r = (a & 0xF000) + (d & 0xF000) + (cy << 12) + (r & 0x0FFF);
    }
    int v = ~(a ^ d) & (a ^ r) & 0x8000;
    if (F(W_D) && r <= 0xFFFF) r -= 0x6000;
    c->p = (uint8_t)((c->p & ~(W_C | W_V)) | (r > 0xFFFF ? W_C : 0) | (v ? W_V : 0));
    c->a = (uint16_t)r; nz16(c, c->a);
}
static void cmp(struct c65816 *c, uint16_t r, uint16_t d, int ocho)
{
    if (ocho) { int t = (r & 0xFF) - (d & 0xFF); c->p = (uint8_t)((c->p & ~W_C) | (t >= 0 ? W_C : 0)); nz8(c, (uint8_t)t); }
    else { int t = r - d; c->p = (uint8_t)((c->p & ~W_C) | (t >= 0 ? W_C : 0)); nz16(c, (uint16_t)t); }
}

enum { O_ORA, O_AND, O_EOR, O_ADC, O_STA, O_LDA, O_CMP, O_SBC, O_BIT, O_LDX, O_LDY, O_CPX, O_CPY, O_STX, O_STY, O_STZ,
       O_ASL, O_ROL, O_LSR, O_ROR, O_INC, O_DEC, O_TSB, O_TRB };

static uint16_t lee_op(struct c65816 *c, struct ea e, int ocho)
{
    uint16_t v = rd(c, e.a);
    if (!ocho) v |= (uint16_t)(rd(c, sig(e)) << 8);
    return v;
}
static void alu_m(struct c65816 *c, int op, uint16_t v)
{
    int o = M8;
    switch (op) {
    case O_ORA: if (o) { c->a |= v & 0xFF; nz8(c, (uint8_t)c->a); } else { c->a |= v; nz16(c, c->a); } break;
    case O_AND: if (o) { c->a &= (uint16_t)(0xFF00 | v); nz8(c, (uint8_t)c->a); } else { c->a &= v; nz16(c, c->a); } break;
    case O_EOR: if (o) { c->a ^= v & 0xFF; nz8(c, (uint8_t)c->a); } else { c->a ^= v; nz16(c, c->a); } break;
    case O_ADC: if (o) adc8(c, (uint8_t)v); else adc16(c, v); break;
    case O_SBC: if (o) sbc8(c, (uint8_t)v); else sbc16(c, v); break;
    case O_LDA: if (o) { c->a = (uint16_t)((c->a & 0xFF00) | (v & 0xFF)); nz8(c, (uint8_t)v); } else { c->a = v; nz16(c, v); } break;
    case O_CMP: cmp(c, c->a, v, o); break;
    case O_BIT:
        if (o) c->p = (uint8_t)((c->p & ~(W_N | W_V | W_Z)) | (v & 0xC0) | ((c->a & v & 0xFF) ? 0 : W_Z));
        else c->p = (uint8_t)((c->p & ~(W_N | W_V | W_Z)) | ((v >> 8) & 0xC0) | ((c->a & v) ? 0 : W_Z));
        break;
    }
}
static void alu_x(struct c65816 *c, int op, uint16_t v)
{
    int o = X8;
    switch (op) {
    case O_LDX: c->x = o ? (v & 0xFF) : v; if (o) nz8(c, (uint8_t)v); else nz16(c, v); break;
    case O_LDY: c->y = o ? (v & 0xFF) : v; if (o) nz8(c, (uint8_t)v); else nz16(c, v); break;
    case O_CPX: cmp(c, c->x, v, o); break;
    case O_CPY: cmp(c, c->y, v, o); break;
    }
}
static uint16_t rmw(struct c65816 *c, int op, uint16_t v, int o)
{
    uint16_t msb = o ? 0x80 : 0x8000, mask = o ? 0xFF : 0xFFFF; int cy;
    switch (op) {
    case O_ASL: cy = (v & msb) != 0; v = (uint16_t)((v << 1) & mask); break;
    case O_ROL: cy = (v & msb) != 0; v = (uint16_t)(((v << 1) | F(W_C)) & mask); break;
    case O_LSR: cy = v & 1; v = (uint16_t)(v >> 1); break;
    case O_ROR: cy = v & 1; v = (uint16_t)((v >> 1) | (F(W_C) ? msb : 0)); break;
    case O_INC: v = (uint16_t)((v + 1) & mask); goto nz;
    case O_DEC: v = (uint16_t)((v - 1) & mask); goto nz;
    case O_TSB: c->p = (uint8_t)((c->p & ~W_Z) | ((v & c->a & mask) ? 0 : W_Z)); return (uint16_t)(v | (c->a & mask));
    case O_TRB: c->p = (uint8_t)((c->p & ~W_Z) | ((v & c->a & mask) ? 0 : W_Z)); return (uint16_t)(v & ~c->a & mask);
    default: return v;
    }
    c->p = (uint8_t)((c->p & ~W_C) | (cy ? W_C : 0));
nz:
    if (o) nz8(c, (uint8_t)v); else nz16(c, v);
    return v;
}

/* tabla: operacion y modo de los opcodes "normales" (los demas, -1, van uno a uno) */
static const int8_t TOP[256] = {
/*        0      1      2      3      4      5      6      7      8      9      A      B      C      D      E      F */
/*0*/    -1,O_ORA,   -1,O_ORA,O_TSB,O_ORA,O_ASL,O_ORA,   -1,O_ORA,   -1,   -1,O_TSB,O_ORA,O_ASL,O_ORA,
/*1*/    -1,O_ORA,O_ORA,O_ORA,O_TRB,O_ORA,O_ASL,O_ORA,   -1,O_ORA,   -1,   -1,O_TRB,O_ORA,O_ASL,O_ORA,
/*2*/    -1,O_AND,   -1,O_AND,O_BIT,O_AND,O_ROL,O_AND,   -1,O_AND,   -1,   -1,O_BIT,O_AND,O_ROL,O_AND,
/*3*/    -1,O_AND,O_AND,O_AND,O_BIT,O_AND,O_ROL,O_AND,   -1,O_AND,   -1,   -1,O_BIT,O_AND,O_ROL,O_AND,
/*4*/    -1,O_EOR,   -1,O_EOR,   -1,O_EOR,O_LSR,O_EOR,   -1,O_EOR,   -1,   -1,   -1,O_EOR,O_LSR,O_EOR,
/*5*/    -1,O_EOR,O_EOR,O_EOR,   -1,O_EOR,O_LSR,O_EOR,   -1,O_EOR,   -1,   -1,   -1,O_EOR,O_LSR,O_EOR,
/*6*/    -1,O_ADC,   -1,O_ADC,O_STZ,O_ADC,O_ROR,O_ADC,   -1,O_ADC,   -1,   -1,   -1,O_ADC,O_ROR,O_ADC,
/*7*/    -1,O_ADC,O_ADC,O_ADC,O_STZ,O_ADC,O_ROR,O_ADC,   -1,O_ADC,   -1,   -1,   -1,O_ADC,O_ROR,O_ADC,
/*8*/    -1,O_STA,   -1,O_STA,O_STY,O_STA,O_STX,O_STA,   -1,O_BIT,   -1,   -1,O_STY,O_STA,O_STX,O_STA,
/*9*/    -1,O_STA,O_STA,O_STA,O_STY,O_STA,O_STX,O_STA,   -1,O_STA,   -1,   -1,O_STZ,O_STA,O_STZ,O_STA,
/*A*/ O_LDY,O_LDA,O_LDX,O_LDA,O_LDY,O_LDA,O_LDX,O_LDA,   -1,O_LDA,   -1,   -1,O_LDY,O_LDA,O_LDX,O_LDA,
/*B*/    -1,O_LDA,O_LDA,O_LDA,O_LDY,O_LDA,O_LDX,O_LDA,   -1,O_LDA,   -1,   -1,O_LDY,O_LDA,O_LDX,O_LDA,
/*C*/ O_CPY,O_CMP,   -1,O_CMP,O_CPY,O_CMP,O_DEC,O_CMP,   -1,O_CMP,   -1,   -1,O_CPY,O_CMP,O_DEC,O_CMP,
/*D*/    -1,O_CMP,O_CMP,O_CMP,   -1,O_CMP,O_DEC,O_CMP,   -1,O_CMP,   -1,   -1,   -1,O_CMP,O_DEC,O_CMP,
/*E*/ O_CPX,O_SBC,   -1,O_SBC,O_CPX,O_SBC,O_INC,O_SBC,   -1,O_SBC,   -1,   -1,O_CPX,O_SBC,O_INC,O_SBC,
/*F*/    -1,O_SBC,O_SBC,O_SBC,   -1,O_SBC,O_INC,O_SBC,   -1,O_SBC,   -1,   -1,   -1,O_SBC,O_INC,O_SBC,
};
static int modo_de(uint8_t op)
{
    switch (op & 0x1F) {
    case 0x01: return M_DPIX; case 0x03: return M_SR; case 0x04: case 0x05: case 0x06: return M_DP; case 0x07: return M_DPIL;
    case 0x09: case 0x00: case 0x02: return M_IMM; case 0x0C: case 0x0D: case 0x0E: return M_ABS; case 0x0F: return M_ABSL;
    case 0x11: return M_DPIY; case 0x12: return M_DPI; case 0x13: return M_SRIY; case 0x14: case 0x15: case 0x16: return M_DPX;
    case 0x17: return M_DPILY; case 0x19: return M_ABSY; case 0x1C: case 0x1D: case 0x1E: return M_ABSX; case 0x1F: return M_ABSLX;
    }
    return M_IMM;
}

/* ---------------------------------------------------------------- interrupciones */
static void interrupcion(struct c65816 *c, uint16_t vn, uint16_t ve, int brk)
{
    if (!c->e) push(c, c->pb);
    push(c, (uint8_t)(c->pc >> 8)); push(c, (uint8_t)c->pc);
    push(c, c->e && !brk ? (uint8_t)(c->p & ~0x10) : c->p);
    c->p = (uint8_t)((c->p | W_I) & ~W_D); c->pb = 0;
    uint16_t v = c->e ? ve : vn;
    uint16_t l = rd(c, v); c->pc = (uint16_t)(l | (rd(c, (uint16_t)(v + 1)) << 8));
}

void c65816_reinicia(struct c65816 *c)
{
    c->e = 1; c->p = (uint8_t)(W_M | W_X | W_I); c->d = 0; c->db = 0; c->pb = 0;
    c->s = (uint16_t)(0x100 | (c->s & 0xFF)); c->x &= 0xFF; c->y &= 0xFF;
    c->parada = 0; c->espera = 0; c->nmi = 0;
    uint16_t l = rd(c, 0xFFFC); c->pc = (uint16_t)(l | (rd(c, 0xFFFD) << 8));
}

static void salto(struct c65816 *c, int cond)
{
    int8_t o = (int8_t)f8(c);
    if (!cond) return;
    uint16_t t = (uint16_t)(c->pc + o);
    io(c);
    if (c->e && ((t ^ c->pc) & 0xFF00)) io(c);
    c->pc = t;
}

void c65816_paso(struct c65816 *c)
{
    if (c->parada) { io(c); return; }
    if (c->nmi) { c->nmi = 0; c->espera = 0; rd(c, ((uint32_t)c->pb << 16) | c->pc); io(c); interrupcion(c, 0xFFEA, 0xFFFA, 0); return; }
    if (c->irq && !F(W_I)) { c->espera = 0; rd(c, ((uint32_t)c->pb << 16) | c->pc); io(c); interrupcion(c, 0xFFEE, 0xFFFE, 0); return; }
    if (c->espera) { if (c->irq) c->espera = 0; else { io(c); return; } }   /* WAI sale con una IRQ aunque I este puesta */

    uint8_t op = f8(c);
    int t = TOP[op];
    if (t >= 0) {
        int modo = modo_de(op);
        if (op == 0x96 || op == 0xB6) modo = M_DPY;              /* STX d,Y / LDX d,Y */
        if (op == 0xBE) modo = M_ABSY;                           /* LDX a,Y */
        if (op == 0x9C || op == 0x1C) modo = M_ABS;              /* STZ a / TRB a */
        if (op == 0x14) modo = M_DP;                             /* TRB d */
        if (t <= O_SBC && t != O_STA) {                           /* lecturas del acumulador */
            uint16_t v;
            if (modo == M_IMM) { v = f8(c); if (!M8) v |= (uint16_t)(f8(c) << 8); }
            else { struct ea e = calcula(c, modo, 0); v = lee_op(c, e, M8); }
            alu_m(c, t, v);
        } else if (t == O_BIT) {
            if (op == 0x89) {                                    /* BIT #: solo Z */
                uint16_t v = f8(c); if (!M8) v |= (uint16_t)(f8(c) << 8);
                uint16_t r = (uint16_t)(c->a & v & (M8 ? 0xFF : 0xFFFF));
                c->p = (uint8_t)((c->p & ~W_Z) | (r ? 0 : W_Z));
            } else { struct ea e = calcula(c, modo, 0); alu_m(c, O_BIT, lee_op(c, e, M8)); }
        } else if (t >= O_LDX && t <= O_CPY) {
            uint16_t v;
            if (modo == M_IMM) { v = f8(c); if (!X8) v |= (uint16_t)(f8(c) << 8); }
            else { struct ea e = calcula(c, modo, 0); v = lee_op(c, e, X8); }
            alu_x(c, t, v);
        } else if (t == O_STA || t == O_STZ || t == O_STX || t == O_STY) {
            struct ea e = calcula(c, modo, 1);
            int o = (t == O_STX || t == O_STY) ? X8 : M8;
            uint16_t v = t == O_STA ? c->a : t == O_STZ ? 0 : t == O_STX ? c->x : c->y;
            wr(c, e.a, (uint8_t)v); if (!o) wr(c, sig(e), (uint8_t)(v >> 8));
        } else {                                                 /* lectura, modificacion y escritura */
            struct ea e = calcula(c, modo, 1);
            int o = M8;
            uint16_t v = lee_op(c, e, o);
            io(c);
            v = rmw(c, t, v, o);
            if (!o) wr(c, sig(e), (uint8_t)(v >> 8));
            wr(c, e.a, (uint8_t)v);
        }
        return;
    }

    switch (op) {
    /* ---- saltos */
    case 0x10: salto(c, !F(W_N)); break; case 0x30: salto(c, F(W_N)); break;
    case 0x50: salto(c, !F(W_V)); break; case 0x70: salto(c, F(W_V)); break;
    case 0x90: salto(c, !F(W_C)); break; case 0xB0: salto(c, F(W_C)); break;
    case 0xD0: salto(c, !F(W_Z)); break; case 0xF0: salto(c, F(W_Z)); break;
    case 0x80: salto(c, 1); break;
    case 0x82: { uint16_t o = f16(c); io(c); c->pc = (uint16_t)(c->pc + o); break; }       /* BRL */
    case 0x4C: c->pc = f16(c); break;                                                      /* JMP a */
    case 0x5C: { uint16_t l = f16(c); c->pb = f8(c); c->pc = l; break; }                  /* JML al */
    case 0x6C: { uint16_t a = f16(c); uint16_t l = rd(c, a); c->pc = (uint16_t)(l | (rd(c, (uint16_t)(a + 1)) << 8)); break; }
    case 0x7C: {                                                                           /* JMP (a,X) */
        uint16_t a = (uint16_t)(f16(c) + c->x); io(c);
        uint32_t b = (uint32_t)c->pb << 16; uint16_t l = rd(c, b | a); c->pc = (uint16_t)(l | (rd(c, b | (uint16_t)(a + 1)) << 8)); break; }
    case 0xDC: {                                                                           /* JML [a] */
        uint16_t a = f16(c); uint16_t l = rd(c, a); l |= (uint16_t)(rd(c, (uint16_t)(a + 1)) << 8); c->pb = rd(c, (uint16_t)(a + 2)); c->pc = l; break; }
    case 0x20: { uint16_t a = f16(c); io(c); c->pc--; push(c, (uint8_t)(c->pc >> 8)); push(c, (uint8_t)c->pc); c->pc = a; break; }
    case 0x22: {                                                                           /* JSL */
        uint16_t a = f16(c); pushN(c, c->pb); io(c); uint8_t b = f8(c); c->pc--;
        pushN(c, (uint8_t)(c->pc >> 8)); pushN(c, (uint8_t)c->pc); fixS(c); c->pb = b; c->pc = a; break; }
    case 0xFC: {                                                                           /* JSR (a,X) */
        uint8_t lo = f8(c); pushN(c, (uint8_t)(c->pc >> 8)); pushN(c, (uint8_t)c->pc);
        uint8_t hi = f8(c); io(c);
        uint16_t a = (uint16_t)(((hi << 8) | lo) + c->x); uint32_t b = (uint32_t)c->pb << 16;
        uint16_t l = rd(c, b | a); c->pc = (uint16_t)(l | (rd(c, b | (uint16_t)(a + 1)) << 8)); fixS(c); break; }
    case 0x60: { io(c); io(c); uint16_t l = pull(c); l |= (uint16_t)(pull(c) << 8); io(c); c->pc = (uint16_t)(l + 1); break; }
    case 0x6B: { io(c); io(c); uint16_t l = pullN(c); l |= (uint16_t)(pullN(c) << 8); c->pb = pullN(c); fixS(c); c->pc = (uint16_t)(l + 1); break; }
    case 0x40: {                                                                           /* RTI */
        io(c); io(c); setp(c, pull(c)); uint16_t l = pull(c); l |= (uint16_t)(pull(c) << 8); c->pc = l;
        if (!c->e) c->pb = pull(c);
        break; }
    case 0x00: f8(c); interrupcion(c, 0xFFE6, 0xFFFE, 1); break;                          /* BRK */
    case 0x02: f8(c); interrupcion(c, 0xFFE4, 0xFFF4, 1); break;                          /* COP */
    /* ---- pila */
    case 0x08: io(c); push(c, c->p); break;
    case 0x28: io(c); io(c); setp(c, pull(c)); break;
    case 0x48: io(c); if (!M8) push(c, (uint8_t)(c->a >> 8)); push(c, (uint8_t)c->a); break;
    case 0xDA: io(c); if (!X8) push(c, (uint8_t)(c->x >> 8)); push(c, (uint8_t)c->x); break;
    case 0x5A: io(c); if (!X8) push(c, (uint8_t)(c->y >> 8)); push(c, (uint8_t)c->y); break;
    case 0x68: io(c); io(c); if (M8) { uint8_t v = pull(c); c->a = (uint16_t)((c->a & 0xFF00) | v); nz8(c, v); } else { uint16_t v = pull(c); v |= (uint16_t)(pull(c) << 8); c->a = v; nz16(c, v); } break;
    case 0xFA: io(c); io(c); if (X8) { uint8_t v = pull(c); c->x = v; nz8(c, v); } else { uint16_t v = pull(c); v |= (uint16_t)(pull(c) << 8); c->x = v; nz16(c, v); } break;
    case 0x7A: io(c); io(c); if (X8) { uint8_t v = pull(c); c->y = v; nz8(c, v); } else { uint16_t v = pull(c); v |= (uint16_t)(pull(c) << 8); c->y = v; nz16(c, v); } break;
    case 0x8B: io(c); push(c, c->db); break;                                               /* PHB */
    case 0x4B: io(c); push(c, c->pb); break;                                               /* PHK */
    case 0x0B: io(c); pushN(c, (uint8_t)(c->d >> 8)); pushN(c, (uint8_t)c->d); fixS(c); break;   /* PHD */
    case 0xAB: io(c); io(c); c->db = pullN(c); fixS(c); nz8(c, c->db); break;             /* PLB */
    case 0x2B: { io(c); io(c); uint16_t v = pullN(c); v |= (uint16_t)(pullN(c) << 8); fixS(c); c->d = v; nz16(c, v); break; }   /* PLD */
    case 0xF4: { uint16_t v = f16(c); pushN(c, (uint8_t)(v >> 8)); pushN(c, (uint8_t)v); fixS(c); break; }   /* PEA */
    case 0xD4: {                                                                           /* PEI */
        uint8_t o = f8(c); idle2(c); uint16_t v = rdirN(c, o); v |= (uint16_t)(rdirN(c, (uint16_t)(o + 1)) << 8);
        pushN(c, (uint8_t)(v >> 8)); pushN(c, (uint8_t)v); fixS(c); break; }
    case 0x62: { uint16_t o = f16(c); io(c); uint16_t v = (uint16_t)(c->pc + o); pushN(c, (uint8_t)(v >> 8)); pushN(c, (uint8_t)v); fixS(c); break; }   /* PER */
    /* ---- banderas */
    case 0x18: io(c); c->p &= (uint8_t)~W_C; break; case 0x38: io(c); c->p |= W_C; break;
    case 0x58: io(c); c->p &= (uint8_t)~W_I; break; case 0x78: io(c); c->p |= W_I; break;
    case 0xD8: io(c); c->p &= (uint8_t)~W_D; break; case 0xF8: io(c); c->p |= W_D; break;
    case 0xB8: io(c); c->p &= (uint8_t)~W_V; break;
    case 0xC2: { uint8_t v = f8(c); io(c); setp(c, (uint8_t)(c->p & ~v)); break; }        /* REP */
    case 0xE2: { uint8_t v = f8(c); io(c); setp(c, (uint8_t)(c->p | v)); break; }         /* SEP */
    case 0xFB: {                                                                           /* XCE */
        io(c); int cy = F(W_C); c->p = (uint8_t)((c->p & ~W_C) | (c->e ? W_C : 0)); c->e = (uint8_t)cy;
        if (c->e) { c->p |= W_M | W_X; c->x &= 0xFF; c->y &= 0xFF; c->s = (uint16_t)(0x100 | (c->s & 0xFF)); }
        break; }
    /* ---- registros */
    case 0x0A: case 0x2A: case 0x4A: case 0x6A: {                                         /* ASL/ROL/LSR/ROR A */
        io(c); int o = M8; int opr = op == 0x0A ? O_ASL : op == 0x2A ? O_ROL : op == 0x4A ? O_LSR : O_ROR;
        uint16_t v = rmw(c, opr, o ? (c->a & 0xFF) : c->a, o);
        c->a = o ? (uint16_t)((c->a & 0xFF00) | v) : v; break; }
    case 0x1A: case 0x3A: { io(c); int o = M8; uint16_t v = rmw(c, op == 0x1A ? O_INC : O_DEC, o ? (c->a & 0xFF) : c->a, o); c->a = o ? (uint16_t)((c->a & 0xFF00) | v) : v; break; }
    case 0xE8: io(c); if (X8) { c->x = (c->x + 1) & 0xFF; nz8(c, (uint8_t)c->x); } else { c->x++; nz16(c, c->x); } break;
    case 0xCA: io(c); if (X8) { c->x = (c->x - 1) & 0xFF; nz8(c, (uint8_t)c->x); } else { c->x--; nz16(c, c->x); } break;
    case 0xC8: io(c); if (X8) { c->y = (c->y + 1) & 0xFF; nz8(c, (uint8_t)c->y); } else { c->y++; nz16(c, c->y); } break;
    case 0x88: io(c); if (X8) { c->y = (c->y - 1) & 0xFF; nz8(c, (uint8_t)c->y); } else { c->y--; nz16(c, c->y); } break;
    case 0xAA: io(c); if (X8) { c->x = c->a & 0xFF; nz8(c, (uint8_t)c->x); } else { c->x = c->a; nz16(c, c->x); } break;   /* TAX */
    case 0xA8: io(c); if (X8) { c->y = c->a & 0xFF; nz8(c, (uint8_t)c->y); } else { c->y = c->a; nz16(c, c->y); } break;   /* TAY */
    case 0x8A: io(c); if (M8) { c->a = (uint16_t)((c->a & 0xFF00) | (c->x & 0xFF)); nz8(c, (uint8_t)c->a); } else { c->a = c->x; nz16(c, c->a); } break;   /* TXA */
    case 0x98: io(c); if (M8) { c->a = (uint16_t)((c->a & 0xFF00) | (c->y & 0xFF)); nz8(c, (uint8_t)c->a); } else { c->a = c->y; nz16(c, c->a); } break;   /* TYA */
    case 0x9B: io(c); if (X8) { c->y = c->x & 0xFF; nz8(c, (uint8_t)c->y); } else { c->y = c->x; nz16(c, c->y); } break;   /* TXY */
    case 0xBB: io(c); if (X8) { c->x = c->y & 0xFF; nz8(c, (uint8_t)c->x); } else { c->x = c->y; nz16(c, c->x); } break;   /* TYX */
    case 0x9A: io(c); c->s = c->e ? (uint16_t)(0x100 | (c->x & 0xFF)) : c->x; break;     /* TXS */
    case 0xBA: io(c); if (X8) { c->x = c->s & 0xFF; nz8(c, (uint8_t)c->x); } else { c->x = c->s; nz16(c, c->x); } break;   /* TSX */
    case 0x1B: io(c); c->s = c->e ? (uint16_t)(0x100 | (c->a & 0xFF)) : c->a; break;     /* TCS */
    case 0x3B: io(c); c->a = c->s; nz16(c, c->a); break;                                   /* TSC */
    case 0x5B: io(c); c->d = c->a; nz16(c, c->d); break;                                   /* TCD */
    case 0x7B: io(c); c->a = c->d; nz16(c, c->a); break;                                   /* TDC */
    case 0xEB: io(c); io(c); c->a = (uint16_t)((c->a >> 8) | (c->a << 8)); nz8(c, (uint8_t)c->a); break;   /* XBA */
    /* ---- bloques */
    case 0x54: case 0x44: {                                                                /* MVN / MVP */
        uint8_t db = f8(c), sb = f8(c); c->db = db;
        uint8_t v = rd(c, ((uint32_t)sb << 16) | c->x); wr(c, ((uint32_t)db << 16) | c->y, v); io(c); io(c);
        int d = op == 0x54 ? 1 : -1;
        if (X8) { c->x = (c->x + d) & 0xFF; c->y = (c->y + d) & 0xFF; } else { c->x = (uint16_t)(c->x + d); c->y = (uint16_t)(c->y + d); }
        if (c->a-- != 0) c->pc = (uint16_t)(c->pc - 3);
        break; }
    /* ---- otras */
    case 0xEA: io(c); break;                                                               /* NOP */
    case 0x42: f8(c); break;                                                               /* WDM */
    case 0xCB: io(c); io(c); c->espera = 1; break;                                         /* WAI */
    case 0xDB: io(c); io(c); c->parada = 1; break;                                         /* STP */
    }
}
