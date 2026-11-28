/* SOMA_372_MEGADRIVE: ver md_z80.h */
#include "md_z80.h"

#define FS 0x80
#define FZ 0x40
#define FY 0x20
#define FH 0x10
#define FX 0x08
#define FP 0x04
#define FN 0x02
#define FC 0x01

static uint8_t PAR[256];
static int g_par_listo;
static void par_ini(void)
{
    for (int i = 0; i < 256; i++) { int n = 0; for (int b = 0; b < 8; b++) n += (i >> b) & 1; PAR[i] = (n & 1) ? 0 : FP; }
    g_par_listo = 1;
}
static uint8_t szxy(uint8_t v) { return (uint8_t)((v & (FS | FY | FX)) | (v ? 0 : FZ)); }
static uint8_t szxyp(uint8_t v) { return (uint8_t)(szxy(v) | PAR[v]); }

#define RD(a) z->lee(z->ctx, (uint16_t)(a))
#define WR(a, v) z->esc(z->ctx, (uint16_t)(a), (uint8_t)(v))
static uint8_t pide(struct z80 *z) { return RD(z->pc++); }
static uint16_t pide16(struct z80 *z) { uint16_t lo = pide(z); return (uint16_t)(lo | pide(z) << 8); }
static uint16_t lee16(struct z80 *z, uint16_t a) { return (uint16_t)(RD(a) | RD((uint16_t)(a + 1)) << 8); }
static void esc16(struct z80 *z, uint16_t a, uint16_t v) { WR(a, v); WR((uint16_t)(a + 1), v >> 8); }
static void mete(struct z80 *z, uint16_t v) { z->sp--; WR(z->sp, v >> 8); z->sp--; WR(z->sp, v); }
static uint16_t saca(struct z80 *z) { uint16_t v = RD(z->sp); z->sp++; v |= (uint16_t)(RD(z->sp) << 8); z->sp++; return v; }
static void r_inc(struct z80 *z) { z->r = (uint8_t)((z->r & 0x80) | ((z->r + 1) & 0x7F)); }

#define BC ((uint16_t)(z->b << 8 | z->c))
#define DE ((uint16_t)(z->d << 8 | z->e))
#define HL ((uint16_t)(z->h << 8 | z->l))
static void pon_bc(struct z80 *z, uint16_t v) { z->b = (uint8_t)(v >> 8); z->c = (uint8_t)v; }
static void pon_de(struct z80 *z, uint16_t v) { z->d = (uint8_t)(v >> 8); z->e = (uint8_t)v; }
static void pon_hl(struct z80 *z, uint16_t v) { z->h = (uint8_t)(v >> 8); z->l = (uint8_t)v; }

/* ---------------------------------------------------------------- ALU */
static int g_fl;                  /* esta instruccion cambio F (para Q) */
static void setf(struct z80 *z, uint8_t f) { z->f = f; g_fl = 1; }
static void alu(struct z80 *z, int op, uint8_t v)
{
    uint8_t a = z->a; int r; uint8_t f;
    switch (op) {
    case 0: case 1: {                                                /* ADD ADC */
        int c = op == 1 ? (z->f & FC) : 0;
        r = a + v + c;
        f = (uint8_t)(szxy((uint8_t)r) | ((a ^ v ^ r) & FH) | (((a ^ ~v) & (a ^ r) & 0x80) ? FP : 0) | (r > 0xFF ? FC : 0));
        z->a = (uint8_t)r; setf(z, f); return; }
    case 2: case 3: case 7: {                                        /* SUB SBC CP */
        int c = op == 3 ? (z->f & FC) : 0;
        r = a - v - c;
        f = (uint8_t)((szxy((uint8_t)r) & ~(FY | FX)) | ((a ^ v ^ r) & FH) | (((a ^ v) & (a ^ r) & 0x80) ? FP : 0) | (r < 0 ? FC : 0) | FN);
        if (op == 7) f = (uint8_t)((f & ~(FY | FX)) | (v & (FY | FX)));
        else { f |= (uint8_t)(r & (FY | FX)); z->a = (uint8_t)r; }
        setf(z, f); return; }
    case 4: z->a = a & v; setf(z, (uint8_t)(szxyp(z->a) | FH)); return;
    case 5: z->a = a ^ v; setf(z, szxyp(z->a)); return;
    default: z->a = a | v; setf(z, szxyp(z->a)); return;
    }
}
static uint8_t inc8(struct z80 *z, uint8_t v) { uint8_t r = (uint8_t)(v + 1); setf(z, (uint8_t)((z->f & FC) | szxy(r) | ((r & 0xF) == 0 ? FH : 0) | (r == 0x80 ? FP : 0))); return r; }
static uint8_t dec8(struct z80 *z, uint8_t v) { uint8_t r = (uint8_t)(v - 1); setf(z, (uint8_t)((z->f & FC) | szxy(r) | ((r & 0xF) == 0xF ? FH : 0) | (r == 0x7F ? FP : 0) | FN)); return r; }
static uint16_t add16(struct z80 *z, uint16_t a, uint16_t b)
{
    uint32_t r = (uint32_t)a + b;
    z->wz = (uint16_t)(a + 1);
    setf(z, (uint8_t)((z->f & (FS | FZ | FP)) | ((r >> 8) & (FY | FX)) | (((a ^ b ^ r) >> 8) & FH) | (r > 0xFFFF ? FC : 0)));
    return (uint16_t)r;
}
static void adc16(struct z80 *z, uint16_t b)
{
    uint16_t a = HL; uint32_t r = (uint32_t)a + b + (z->f & FC);
    z->wz = (uint16_t)(a + 1);
    uint16_t r16 = (uint16_t)r;
    setf(z, (uint8_t)(((r16 >> 8) & (FS | FY | FX)) | (r16 ? 0 : FZ) | (((a ^ b ^ r) >> 8) & FH) | (((a ^ ~b) & (a ^ r) & 0x8000) ? FP : 0) | (r > 0xFFFF ? FC : 0)));
    pon_hl(z, r16);
}
static void sbc16(struct z80 *z, uint16_t b)
{
    uint16_t a = HL; int32_t r = (int32_t)a - b - (z->f & FC);
    z->wz = (uint16_t)(a + 1);
    uint16_t r16 = (uint16_t)r;
    setf(z, (uint8_t)(((r16 >> 8) & (FS | FY | FX)) | (r16 ? 0 : FZ) | (((a ^ b ^ (uint32_t)r) >> 8) & FH) | (((a ^ b) & (a ^ (uint32_t)r) & 0x8000) ? FP : 0) | (r < 0 ? FC : 0) | FN));
    pon_hl(z, r16);
}
/* rotaciones y desplazamientos de CB */
static uint8_t rot(struct z80 *z, int op, uint8_t v)
{
    uint8_t c = z->f & FC, r, nc;
    switch (op) {
    case 0: nc = v >> 7; r = (uint8_t)(v << 1 | nc); break;            /* RLC */
    case 1: nc = v & 1; r = (uint8_t)(v >> 1 | nc << 7); break;        /* RRC */
    case 2: nc = v >> 7; r = (uint8_t)(v << 1 | c); break;             /* RL */
    case 3: nc = v & 1; r = (uint8_t)(v >> 1 | c << 7); break;         /* RR */
    case 4: nc = v >> 7; r = (uint8_t)(v << 1); break;                 /* SLA */
    case 5: nc = v & 1; r = (uint8_t)((v >> 1) | (v & 0x80)); break;   /* SRA */
    case 6: nc = v >> 7; r = (uint8_t)(v << 1 | 1); break;             /* SLL (no documentada) */
    default: nc = v & 1; r = v >> 1; break;                            /* SRL */
    }
    setf(z, (uint8_t)(szxyp(r) | nc));
    return r;
}
static void daa(struct z80 *z)
{
    uint8_t a = z->a, f = z->f, d = 0, c = f & FC;
    if ((f & FH) || (a & 0xF) > 9) d = 6;
    if (c || a > 0x99) { d |= 0x60; c = 1; }
    uint8_t r = (f & FN) ? (uint8_t)(a - d) : (uint8_t)(a + d);
    uint8_t h = (f & FN) ? ((f & FH) && (a & 0xF) < 6 ? FH : 0) : ((a & 0xF) > 9 ? FH : 0);
    z->a = r;
    setf(z, (uint8_t)(szxyp(r) | h | (f & FN) | c));
}
static int cond(struct z80 *z, int cc)
{
    switch (cc) {
    case 0: return !(z->f & FZ); case 1: return (z->f & FZ) != 0; case 2: return !(z->f & FC); case 3: return (z->f & FC) != 0;
    case 4: return !(z->f & FP); case 5: return (z->f & FP) != 0; case 6: return !(z->f & FS); default: return (z->f & FS) != 0;
    }
}

/* ---------------------------------------------------------------- registros por indice (con IX/IY en lugar de HL) */
static uint8_t *reg8(struct z80 *z, int i, int px)
{
    switch (i) {
    case 0: return &z->b; case 1: return &z->c; case 2: return &z->d; case 3: return &z->e;
    case 4: return px == 1 ? (uint8_t *)&z->ix + 1 : px == 2 ? (uint8_t *)&z->iy + 1 : &z->h;
    case 5: return px == 1 ? (uint8_t *)&z->ix : px == 2 ? (uint8_t *)&z->iy : &z->l;
    default: return &z->a;
    }
}
/* (los dos bytes de IX/IY: se supone una maquina little endian, como x86 y aarch64) */
static uint16_t rp(struct z80 *z, int i, int px)
{
    switch (i) { case 0: return BC; case 1: return DE; case 2: return px == 1 ? z->ix : px == 2 ? z->iy : HL; default: return z->sp; }
}
static void pon_rp(struct z80 *z, int i, int px, uint16_t v)
{
    switch (i) { case 0: pon_bc(z, v); break; case 1: pon_de(z, v); break; case 2: if (px == 1) z->ix = v; else if (px == 2) z->iy = v; else pon_hl(z, v); break; default: z->sp = v; }
}

/* ---------------------------------------------------------------- CB (y DDCB/FDCB) */
static int ej_cb(struct z80 *z, int px, uint16_t dir_idx)
{
    uint8_t op;
    if (px) op = pide(z); else { r_inc(z); op = pide(z); }
    int x = op >> 6, y = (op >> 3) & 7, k = op & 7;
    uint8_t v; uint16_t dir = px ? dir_idx : HL;
    int mem = px || k == 6;
    v = mem ? RD(dir) : *reg8(z, k, 0);
    if (x == 1) {                                                    /* BIT */
        uint8_t res = v & (uint8_t)(1 << y);
        uint8_t f = (uint8_t)((z->f & FC) | FH | (res ? 0 : FZ | FP) | (y == 7 && res ? FS : 0));
        if (mem) { if (px) z->wz = dir; f |= (uint8_t)((z->wz >> 8) & (FY | FX)); }
        else f |= v & (FY | FX);
        setf(z, f);
        return px ? 20 : mem ? 12 : 8;
    }
    uint8_t r;
    if (x == 0) r = rot(z, y, v);
    else if (x == 2) r = v & (uint8_t)~(1 << y);
    else r = v | (uint8_t)(1 << y);
    if (mem) { WR(dir, r); if (px && k != 6) *reg8(z, k, 0) = r; }
    else *reg8(z, k, 0) = r;
    return px ? 23 : mem ? 15 : 8;
}

/* ---------------------------------------------------------------- ED */
static void io_repite(struct z80 *z, uint8_t v)
{
    uint8_t f = (uint8_t)((z->f & ~(FY | FX)) | ((z->pc >> 8) & (FY | FX)));
    if (f & FC) {
        f &= (uint8_t)~FH;
        if (v & 0x80) { f ^= (uint8_t)((PAR[(z->b - 1) & 7] ^ FP) & FP); if ((z->b & 0x0F) == 0x00) f |= FH; }
        else { f ^= (uint8_t)((PAR[(z->b + 1) & 7] ^ FP) & FP); if ((z->b & 0x0F) == 0x0F) f |= FH; }
    } else f ^= (uint8_t)((PAR[z->b & 7] ^ FP) & FP);
    z->f = f;
}
static void bloque_io_flags(struct z80 *z, uint8_t v, unsigned k)
{
    uint8_t f = (uint8_t)(szxy(z->b) | ((v & 0x80) ? FN : 0) | (k > 255 ? FH | FC : 0) | PAR[(uint8_t)((k & 7) ^ z->b)]);
    setf(z, f);
}
static int ej_ed(struct z80 *z)
{
    r_inc(z);
    uint8_t op = pide(z);
    int x = op >> 6, y = (op >> 3) & 7, k = op & 7, p = y >> 1, qq = y & 1;
    if (x == 1) {
        switch (k) {
        case 0: { uint8_t v = z->ent ? z->ent(z->ctx, BC) : 0xFF; z->wz = (uint16_t)(BC + 1); if (y != 6) *reg8(z, y, 0) = v; setf(z, (uint8_t)((z->f & FC) | szxyp(v))); return 12; }
        case 1: { uint8_t v = y == 6 ? 0 : *reg8(z, y, 0); if (z->sal) z->sal(z->ctx, BC, v); z->wz = (uint16_t)(BC + 1); return 12; }
        case 2: if (qq == 0) sbc16(z, rp(z, p, 0)); else adc16(z, rp(z, p, 0)); return 15;
        case 3: { uint16_t a = pide16(z); if (qq == 0) esc16(z, a, rp(z, p, 0)); else pon_rp(z, p, 0, lee16(z, a)); z->wz = (uint16_t)(a + 1); return 20; }
        case 4: { uint8_t v = z->a; z->a = 0; alu(z, 2, v); return 8; }                 /* NEG */
        case 5: z->pc = saca(z); z->wz = z->pc; z->iff1 = z->iff2; return 14;            /* RETN / RETI */
        case 6: z->im = (uint8_t)((y & 3) == 0 ? 0 : (y & 3) == 1 ? 0 : (y & 3) == 2 ? 1 : 2); return 8;
        default:
            switch (y) {
            case 0: z->i = z->a; return 9;
            case 1: z->r = z->a; return 9;
            case 2: z->a = z->i; setf(z, (uint8_t)((z->f & FC) | szxy(z->a) | (z->iff2 ? FP : 0))); return 9;
            case 3: z->a = z->r; setf(z, (uint8_t)((z->f & FC) | szxy(z->a) | (z->iff2 ? FP : 0))); return 9;
            case 4: { uint8_t m = RD(HL); WR(HL, (m >> 4) | (z->a << 4)); z->a = (uint8_t)((z->a & 0xF0) | (m & 0x0F)); z->wz = (uint16_t)(HL + 1); setf(z, (uint8_t)((z->f & FC) | szxyp(z->a))); return 18; }  /* RRD */
            case 5: { uint8_t m = RD(HL); WR(HL, (m << 4) | (z->a & 0x0F)); z->a = (uint8_t)((z->a & 0xF0) | (m >> 4)); z->wz = (uint16_t)(HL + 1); setf(z, (uint8_t)((z->f & FC) | szxyp(z->a))); return 18; }  /* RLD */
            default: return 8;
            }
        }
    }
    if (x == 2 && y >= 4 && k <= 3) {                                /* bloques */
        int dec = y & 1, rep = y >= 6;
        int t = 16;
        switch (k) {
        case 0: {                                                    /* LDI LDD LDIR LDDR */
            uint8_t v = RD(HL); WR(DE, v);
            pon_hl(z, (uint16_t)(HL + (dec ? -1 : 1))); pon_de(z, (uint16_t)(DE + (dec ? -1 : 1))); pon_bc(z, (uint16_t)(BC - 1));
            uint8_t n = (uint8_t)(v + z->a);
            uint8_t f = (uint8_t)((z->f & (FS | FZ | FC)) | (BC ? FP : 0) | ((n & 2) ? FY : 0) | (n & FX));
            if (rep && BC) { z->pc -= 2; z->wz = (uint16_t)(z->pc + 1); f = (uint8_t)((f & ~(FY | FX)) | ((z->pc >> 8) & (FY | FX))); t = 21; }
            setf(z, f);
            return t; }
        case 1: {                                                    /* CPI CPD CPIR CPDR */
            uint8_t v = RD(HL); uint8_t r = (uint8_t)(z->a - v);
            uint8_t h = (uint8_t)((z->a ^ v ^ r) & FH);
            pon_hl(z, (uint16_t)(HL + (dec ? -1 : 1))); pon_bc(z, (uint16_t)(BC - 1));
            z->wz = (uint16_t)(z->wz + (dec ? -1 : 1));
            uint8_t n = (uint8_t)(r - (h ? 1 : 0));
            uint8_t f = (uint8_t)((z->f & FC) | (r & FS) | (r ? 0 : FZ) | h | (BC ? FP : 0) | FN | ((n & 2) ? FY : 0) | (n & FX));
            if (rep && BC && r) { z->pc -= 2; z->wz = (uint16_t)(z->pc + 1); f = (uint8_t)((f & ~(FY | FX)) | ((z->pc >> 8) & (FY | FX))); t = 21; }
            setf(z, f);
            return t; }
        case 2: {                                                    /* INI IND INIR INDR */
            uint8_t v = z->ent ? z->ent(z->ctx, BC) : 0xFF;
            z->wz = (uint16_t)(BC + (dec ? -1 : 1));
            WR(HL, v); z->b--; pon_hl(z, (uint16_t)(HL + (dec ? -1 : 1)));
            unsigned kk = (unsigned)v + (uint8_t)(z->c + (dec ? -1 : 1));
            bloque_io_flags(z, v, kk);
            if (rep && z->b) { z->pc -= 2; t = 21; z->wz = (uint16_t)(z->pc + 1); io_repite(z, v); }
            return t; }
        default: {                                                   /* OUTI OUTD OTIR OTDR */
            uint8_t v = RD(HL);
            z->b--;
            z->wz = (uint16_t)(BC + (dec ? -1 : 1));
            if (z->sal) z->sal(z->ctx, BC, v);
            pon_hl(z, (uint16_t)(HL + (dec ? -1 : 1)));
            unsigned kk = (unsigned)v + z->l;
            bloque_io_flags(z, v, kk);
            if (rep && z->b) { z->pc -= 2; t = 21; z->wz = (uint16_t)(z->pc + 1); io_repite(z, v); }
            return t; }
        }
    }
    return 8;                                                        /* ED sin efecto: como dos NOP */
}

/* ---------------------------------------------------------------- una instruccion */
static int ejecuta(struct z80 *z)
{
    int px = 0, t = 0;
    uint8_t op;
    for (;;) {
        r_inc(z);
        op = pide(z);
        if (op == 0xDD) { px = 1; t = 4; z->q = 0; continue; }
        if (op == 0xFD) { px = 2; t = 4; z->q = 0; continue; }
        break;
    }
    if (op == 0xCB) {
        if (px) {
            uint16_t base = px == 1 ? z->ix : z->iy;
            uint16_t dir = (uint16_t)(base + (int8_t)pide(z));
            z->wz = dir;
            return ej_cb(z, px, dir);
        }
        return ej_cb(z, 0, 0);
    }
    if (op == 0xED) return t + ej_ed(z);
    int x = op >> 6, y = (op >> 3) & 7, k = op & 7, p = y >> 1, qq = y & 1;
    uint16_t idx = px == 1 ? z->ix : z->iy;
    #define DIR_HL() (px ? (uint16_t)(z->wz = (uint16_t)(idx + (int8_t)pide(z))) : HL)
    switch (x) {
    case 0:
        switch (k) {
        case 0:
            switch (y) {
            case 0: return t + 4;                                    /* NOP */
            case 1: { uint16_t s = (uint16_t)(z->a << 8 | z->f); z->a = (uint8_t)(z->af2 >> 8); z->f = (uint8_t)z->af2; z->af2 = s; return t + 4; }
            case 2: { int8_t d = (int8_t)pide(z); z->b--; if (z->b) { z->pc = (uint16_t)(z->pc + d); z->wz = z->pc; return t + 13; } return t + 8; }
            case 3: { int8_t d = (int8_t)pide(z); z->pc = (uint16_t)(z->pc + d); z->wz = z->pc; return t + 12; }
            default: { int8_t d = (int8_t)pide(z); if (cond(z, y - 4)) { z->pc = (uint16_t)(z->pc + d); z->wz = z->pc; return t + 12; } return t + 7; }
            }
        case 1:
            if (qq == 0) { pon_rp(z, p, px, pide16(z)); return t + 10; }
            { uint16_t r = add16(z, rp(z, 2, px), rp(z, p, px)); pon_rp(z, 2, px, r); return t + 11; }
        case 2:
            switch (y) {
            case 0: WR(BC, z->a); z->wz = (uint16_t)((z->a << 8) | ((BC + 1) & 0xFF)); return t + 7;
            case 1: z->a = RD(BC); z->wz = (uint16_t)(BC + 1); return t + 7;
            case 2: WR(DE, z->a); z->wz = (uint16_t)((z->a << 8) | ((DE + 1) & 0xFF)); return t + 7;
            case 3: z->a = RD(DE); z->wz = (uint16_t)(DE + 1); return t + 7;
            case 4: { uint16_t a = pide16(z); esc16(z, a, rp(z, 2, px)); z->wz = (uint16_t)(a + 1); return t + 16; }
            case 5: { uint16_t a = pide16(z); pon_rp(z, 2, px, lee16(z, a)); z->wz = (uint16_t)(a + 1); return t + 16; }
            case 6: { uint16_t a = pide16(z); WR(a, z->a); z->wz = (uint16_t)((z->a << 8) | ((a + 1) & 0xFF)); return t + 13; }
            default: { uint16_t a = pide16(z); z->a = RD(a); z->wz = (uint16_t)(a + 1); return t + 13; }
            }
        case 3: pon_rp(z, p, px, (uint16_t)(rp(z, p, px) + (qq ? -1 : 1))); return t + 6;
        case 4: case 5:
            if (y == 6) { uint16_t a = DIR_HL(); uint8_t v = RD(a); v = k == 4 ? inc8(z, v) : dec8(z, v); WR(a, v); return t + (px ? 19 : 11); }
            { uint8_t *r = reg8(z, y, px); *r = k == 4 ? inc8(z, *r) : dec8(z, *r); return t + 4; }
        case 6:
            if (y == 6) { uint16_t a = DIR_HL(); WR(a, pide(z)); return t + (px ? 15 : 10); }
            *reg8(z, y, px) = pide(z); return t + 7;
        default:
            switch (y) {
            case 0: { uint8_t c = z->a >> 7; z->a = (uint8_t)(z->a << 1 | c); setf(z, (uint8_t)((z->f & (FS | FZ | FP)) | (z->a & (FY | FX)) | c)); return t + 4; }
            case 1: { uint8_t c = z->a & 1; z->a = (uint8_t)(z->a >> 1 | c << 7); setf(z, (uint8_t)((z->f & (FS | FZ | FP)) | (z->a & (FY | FX)) | c)); return t + 4; }
            case 2: { uint8_t c = z->a >> 7; z->a = (uint8_t)(z->a << 1 | (z->f & FC)); setf(z, (uint8_t)((z->f & (FS | FZ | FP)) | (z->a & (FY | FX)) | c)); return t + 4; }
            case 3: { uint8_t c = z->a & 1; z->a = (uint8_t)(z->a >> 1 | (z->f & FC) << 7); setf(z, (uint8_t)((z->f & (FS | FZ | FP)) | (z->a & (FY | FX)) | c)); return t + 4; }
            case 4: daa(z); return t + 4;
            case 5: z->a = (uint8_t)~z->a; setf(z, (uint8_t)((z->f & (FS | FZ | FP | FC)) | FH | FN | (z->a & (FY | FX)))); return t + 4;
            case 6: setf(z, (uint8_t)((z->f & (FS | FZ | FP)) | ((((z->q ^ z->f) | z->a)) & (FY | FX)) | FC)); return t + 4;   /* SCF */
            default: { uint8_t c = z->f & FC; setf(z, (uint8_t)((z->f & (FS | FZ | FP)) | ((((z->q ^ z->f) | z->a)) & (FY | FX)) | (c ? FH : FC))); return t + 4; }   /* CCF */
            }
        }
    case 1:
        if (op == 0x76) { z->halt = 1; return t + 4; }             /* HALT: NOP hasta la interrupcion */
        if (y == 6) { uint16_t a = DIR_HL(); WR(a, *reg8(z, k, 0)); return t + (px ? 15 : 7); }
        if (k == 6) { uint16_t a = DIR_HL(); *reg8(z, y, 0) = RD(a); return t + (px ? 15 : 7); }
        *reg8(z, y, px) = *reg8(z, k, px); return t + 4;
    case 2:
        if (k == 6) { uint16_t a = DIR_HL(); alu(z, y, RD(a)); return t + (px ? 15 : 7); }
        alu(z, y, *reg8(z, k, px)); return t + 4;
    default:
        switch (k) {
        case 0: if (cond(z, y)) { z->pc = saca(z); z->wz = z->pc; return t + 11; } return t + 5;
        case 1:
            if (qq == 0) { uint16_t v = saca(z); if (p == 3) { z->a = (uint8_t)(v >> 8); z->f = (uint8_t)v; } else pon_rp(z, p, px, v); return t + 10; }
            switch (p) {
            case 0: z->pc = saca(z); z->wz = z->pc; return t + 10;
            case 1: { uint16_t s; s = BC; pon_bc(z, z->bc2); z->bc2 = s; s = DE; pon_de(z, z->de2); z->de2 = s; s = HL; pon_hl(z, z->hl2); z->hl2 = s; return t + 4; }
            case 2: z->pc = rp(z, 2, px); return t + 4;
            default: z->sp = rp(z, 2, px); return t + 6;
            }
        case 2: { uint16_t a = pide16(z); z->wz = a; if (cond(z, y)) z->pc = a; return t + 10; }
        case 3:
            switch (y) {
            case 0: z->pc = pide16(z); z->wz = z->pc; return t + 10;
            case 2: { uint8_t n = pide(z); if (z->sal) z->sal(z->ctx, (uint16_t)(z->a << 8 | n), z->a); z->wz = (uint16_t)((z->a << 8) | ((n + 1) & 0xFF)); return t + 11; }
            case 3: { uint8_t n = pide(z); uint16_t pt = (uint16_t)(z->a << 8 | n); z->a = z->ent ? z->ent(z->ctx, pt) : 0xFF; z->wz = (uint16_t)(pt + 1); return t + 11; }
            case 4: { uint16_t v = lee16(z, z->sp); esc16(z, z->sp, rp(z, 2, px)); pon_rp(z, 2, px, v); z->wz = v; return t + 19; }
            case 5: { uint16_t s = DE; pon_de(z, HL); pon_hl(z, s); return t + 4; }
            case 6: z->iff1 = z->iff2 = 0; return t + 4;
            default: z->iff1 = z->iff2 = 1; z->ei = 1; return t + 4;
            }
        case 4: { uint16_t a = pide16(z); z->wz = a; if (cond(z, y)) { mete(z, z->pc); z->pc = a; return t + 17; } return t + 10; }
        case 5:
            if (qq == 0) { uint16_t v = p == 3 ? (uint16_t)(z->a << 8 | z->f) : rp(z, p, px); mete(z, v); return t + 11; }
            { uint16_t a = pide16(z); z->wz = a; mete(z, z->pc); z->pc = a; return t + 17; }   /* CALL (p == 0) */
        case 6: alu(z, y, pide(z)); return t + 7;
        default: mete(z, z->pc); z->pc = (uint16_t)(y * 8); z->wz = z->pc; return t + 11;
        }
    }
    #undef DIR_HL
}

void z80_reinicia(struct z80 *z)
{
    if (!g_par_listo) par_ini();
    z->pc = 0; z->i = 0; z->r = 0; z->im = 0; z->iff1 = z->iff2 = 0; z->halt = 0; z->ei = 0; z->q = 0;
    z->a = 0xFF; z->f = 0xFF; z->sp = 0xFFFF;
}
int z80_nmi(struct z80 *z)
{
    z->halt = 0;
    r_inc(z); z->iff1 = 0;
    mete(z, z->pc); z->pc = 0x66; z->wz = z->pc;
    return 11;
}
int z80_paso(struct z80 *z)
{
    if (!g_par_listo) par_ini();
    if (z->irq && z->iff1 && !z->ei) {
        z->halt = 0;
        r_inc(z);
        z->iff1 = z->iff2 = 0; z->q = 0;
        if (z->im == 2) { mete(z, z->pc); uint16_t v = (uint16_t)(z->i << 8 | z->bus_irq); z->pc = lee16(z, v); z->wz = z->pc; return 19; }
        mete(z, z->pc); z->pc = z->im == 1 ? 0x38 : (uint16_t)(z->bus_irq & 0x38); z->wz = z->pc;
        return 13;
    }
    z->ei = 0;
    if (z->halt) { r_inc(z); z->q = 0; return 4; }
    g_fl = 0;
    int n = ejecuta(z);
    z->q = g_fl ? z->f : 0;
    return n;
}
