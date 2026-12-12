/* SOMA_710_GBA: el ARM7TDMI (ver arm7.h).
 * Las escrituras van con la direccion tal cual (sin alinear): la memoria la alinea, salvo la de 8 bits del cartucho, que la usa.
 * r[15] guarda, entre instruccion e instruccion, la direccion de la siguiente; mientras se ejecuta una vale la suya + 8 (ARM) o
 * + 4 (Thumb), como la lee el programa. Escribir en r15 es saltar. */
#include "arm7.h"

#define R c->r
static int banco(uint32_t modo)
{
    switch (modo & 0x1F) { case M_FIQ: return 1; case M_IRQ: return 2; case M_SVC: return 3; case M_ABT: return 4; case M_UND: return 5; default: return 0; }
}
void arm7_modo(struct arm7 *c, uint32_t modo)
{
    uint32_t viejo = c->cpsr & 0x1F; modo &= 0x1F;
    int bv = banco(viejo), bn = banco(modo);
    if (bv != bn) {
        c->b_sp[bv] = R[13]; c->b_lr[bv] = R[14]; c->b_spsr[bv] = c->spsr;
        if ((bv == 1) != (bn == 1)) {                                    /* r8-r12: los de FIQ o los de todos */
            for (int i = 0; i < 5; i++) { if (bv == 1) c->fiq_r8[i] = R[8 + i]; else c->usr_r8[i] = R[8 + i]; }
            for (int i = 0; i < 5; i++) R[8 + i] = bn == 1 ? c->fiq_r8[i] : c->usr_r8[i];
        }
        R[13] = c->b_sp[bn]; R[14] = c->b_lr[bn]; c->spsr = c->b_spsr[bn];
    }
    c->cpsr = (c->cpsr & ~0x1Fu) | modo;
}
void arm7_reinicia(struct arm7 *c)
{
    for (int i = 0; i < 16; i++) R[i] = 0;
    for (int i = 0; i < 6; i++) { c->b_sp[i] = c->b_lr[i] = c->b_spsr[i] = 0; }
    for (int i = 0; i < 5; i++) c->fiq_r8[i] = c->usr_r8[i] = 0;
    c->cpsr = M_SVC | ARM_I | ARM_F; c->spsr = 0; c->parado = 0; c->irq = 0;
}
uint32_t arm7_pc(const struct arm7 *c) { return c->r[15]; }
static int salto;                                                         /* la instruccion en curso escribio en r15 */
void arm7_salta(struct arm7 *c, uint32_t pc)
{
    if (pc & 1) { c->cpsr |= ARM_T; R[15] = pc & ~1u; } else { c->cpsr &= ~ARM_T; R[15] = pc & ~3u; }
    salto = 1;
}
static void pon_pc(struct arm7 *c, uint32_t v) { R[15] = (c->cpsr & ARM_T) ? v & ~1u : v & ~3u; salto = 1; }
static void escr(struct arm7 *c, int r, uint32_t v) { if (r == 15) pon_pc(c, v); else R[r] = v; }

static void nz(struct arm7 *c, uint32_t r) { c->cpsr = (c->cpsr & ~(ARM_N | ARM_Z)) | (r & ARM_N) | (r ? 0 : ARM_Z); }
static void flag(struct arm7 *c, uint32_t f, int on) { if (on) c->cpsr |= f; else c->cpsr &= ~f; }
static uint32_t suma(struct arm7 *c, uint32_t a, uint32_t b, uint32_t cin, int s)
{
    uint64_t r = (uint64_t)a + b + cin; uint32_t r32 = (uint32_t)r;
    if (s) { nz(c, r32); flag(c, ARM_C, r >> 32); flag(c, ARM_V, (~(a ^ b) & (a ^ r32)) >> 31); }
    return r32;
}
static uint32_t resta(struct arm7 *c, uint32_t a, uint32_t b, uint32_t cin, int s)   /* a - b - !cin */
{
    return suma(c, a, ~b, cin, s);
}
static uint32_t ror(uint32_t v, int n) { n &= 31; return n ? (v >> n) | (v << (32 - n)) : v; }

/* el desplazador: el valor y el acarreo que sale */
static uint32_t desplaza(struct arm7 *c, uint32_t v, int tipo, int n, int por_reg, int *cout)
{
    int cin = (c->cpsr & ARM_C) != 0;
    *cout = cin;
    if (por_reg && n == 0) return v;
    switch (tipo) {
    case 0:                                                              /* LSL */
        if (n == 0) return v;
        if (n < 32) { *cout = (v >> (32 - n)) & 1; return v << n; }
        *cout = n == 32 ? (int)(v & 1) : 0; return 0;
    case 1:                                                              /* LSR */
        if (n == 0 && !por_reg) n = 32;
        if (n < 32) { *cout = (v >> (n - 1)) & 1; return v >> n; }
        *cout = n == 32 ? (int)(v >> 31) : 0; return 0;
    case 2:                                                              /* ASR */
        if (n == 0 && !por_reg) n = 32;
        if (n < 32) { *cout = (v >> (n - 1)) & 1; return (uint32_t)((int32_t)v >> n); }
        *cout = (int)(v >> 31); return (v >> 31) ? 0xFFFFFFFFu : 0;
    default:                                                             /* ROR y RRX */
        if (n == 0 && !por_reg) { *cout = (int)(v & 1); return (v >> 1) | ((uint32_t)cin << 31); }
        n &= 31;
        if (n == 0) { *cout = (int)(v >> 31); return v; }
        *cout = (v >> (n - 1)) & 1; return ror(v, n);
    }
}

/* ---------------------------------------------------------------- la memoria, con el giro de las lecturas desalineadas */
static uint32_t ld32(struct arm7 *c, uint32_t a) { uint32_t v = c->lee32(c->ctx, a & ~3u); return ror(v, (int)(a & 3) * 8); }
static uint32_t ld16(struct arm7 *c, uint32_t a) { uint32_t v = c->lee16(c->ctx, a & ~1u); return (a & 1) ? ror(v, 8) : v; }
static uint32_t lds16(struct arm7 *c, uint32_t a) { if (a & 1) return (uint32_t)(int32_t)(int8_t)c->lee8(c->ctx, a); return (uint32_t)(int32_t)(int16_t)c->lee16(c->ctx, a); }

static void excepcion(struct arm7 *c, uint32_t modo, uint32_t vector, uint32_t lr)
{
    uint32_t viejo = c->cpsr;
    arm7_modo(c, modo);
    c->spsr = viejo; R[14] = lr;
    c->cpsr = (c->cpsr & ~ARM_T) | ARM_I;
    R[15] = vector; salto = 1;
}

/* ---------------------------------------------------------------- ARM */
static void ldm_stm(struct arm7 *c, uint32_t op, int thumb_pc)
{
    int p = (op >> 24) & 1, u = (op >> 23) & 1, s = (op >> 22) & 1, w = (op >> 21) & 1, l = (op >> 20) & 1, rn = (op >> 16) & 15;
    uint32_t lista = op & 0xFFFF, base = R[rn];
    int n = 0; for (int i = 0; i < 16; i++) n += (lista >> i) & 1;
    if (!lista) { lista = 1u << 15; n = 16; }                            /* la lista vacia: el PC y 64 bytes */
    uint32_t dir = u ? base : base - (uint32_t)n * 4u;
    if (p == u) dir += 4;
    uint32_t fin = u ? base + (uint32_t)n * 4u : base - (uint32_t)n * 4u;
    int usuario = s && !(l && (lista & 0x8000));
    uint32_t modo = c->cpsr & 0x1F;
    if (usuario) arm7_modo(c, M_USR);
    int primero = 1;
    for (int i = 0; i < 16; i++) {
        if (!(lista >> i & 1)) continue;
        if (l) {
            uint32_t v = c->lee32(c->ctx, dir & ~3u);
            if (i == 15) { if (s) { uint32_t sp = c->spsr; arm7_modo(c, sp & 0x1F); c->cpsr = sp; } pon_pc(c, v); }
            else R[i] = v;
        } else {
            uint32_t v = i == 15 ? R[15] + (thumb_pc ? 0 : 4) : R[i];
            if (i == rn && !primero && w) v = fin;
            c->esc32(c->ctx, dir & ~3u, v);
        }
        primero = 0;
        dir += 4;
    }
    if (usuario) arm7_modo(c, modo);
    if (w && !(l && (lista >> rn & 1))) R[rn] = fin;
}
static void arm(struct arm7 *c, uint32_t op)
{
    uint32_t cond = op >> 28, f = c->cpsr;
    int z = (f & ARM_Z) != 0, n = (f & ARM_N) != 0, cy = (f & ARM_C) != 0, v = (f & ARM_V) != 0, ok;
    switch (cond) {
    case 0: ok = z; break; case 1: ok = !z; break; case 2: ok = cy; break; case 3: ok = !cy; break;
    case 4: ok = n; break; case 5: ok = !n; break; case 6: ok = v; break; case 7: ok = !v; break;
    case 8: ok = cy && !z; break; case 9: ok = !cy || z; break; case 10: ok = n == v; break; case 11: ok = n != v; break;
    case 12: ok = !z && n == v; break; case 13: ok = z || n != v; break; case 14: ok = 1; break; default: ok = 0; break;
    }
    if (!ok) return;
    uint32_t t = (op >> 25) & 7;
    if ((op & 0x0FFFFFF0) == 0x012FFF10) { arm7_salta(c, R[op & 15]); c->ciclos += 2; return; }   /* BX */
    if (t == 5) {                                                        /* B, BL */
        int32_t off = (int32_t)(op << 8) >> 6;
        if (op & (1u << 24)) R[14] = R[15] - 4;
        pon_pc(c, R[15] + (uint32_t)off); c->ciclos += 2; return;
    }
    if (t == 7) {
        if (op & (1u << 24)) {                                           /* SWI */
            uint32_t num = (op >> 16) & 0xFF;
            if (c->swi && c->swi(c->ctx, c, num)) return;
            excepcion(c, M_SVC, 0x08, R[15] - 4); return;
        }
        return;                                                          /* coprocesador: nada */
    }
    if (t == 4) { ldm_stm(c, op, 0); c->ciclos += 1; return; }
    if (t == 6) return;
    if (t == 0 && (op & 0x90) == 0x90 && (op & 0x60)) {                  /* LDRH, STRH, LDRSB, LDRSH */
        int p = (op >> 24) & 1, u = (op >> 23) & 1, im = (op >> 22) & 1, w = (op >> 21) & 1, l = (op >> 20) & 1, rn = (op >> 16) & 15, rd = (op >> 12) & 15, sh = (op >> 5) & 3;
        uint32_t off = im ? ((op >> 4) & 0xF0) | (op & 15) : R[op & 15];
        uint32_t base = R[rn], dir = p ? (u ? base + off : base - off) : base;
        if (l) {
            uint32_t val = sh == 1 ? ld16(c, dir) : sh == 2 ? (uint32_t)(int32_t)(int8_t)c->lee8(c->ctx, dir) : lds16(c, dir);
            if (!p) R[rn] = u ? base + off : base - off; else if (w) R[rn] = dir;
            escr(c, rd, val);
        } else {
            c->esc16(c->ctx, dir, (uint16_t)(rd == 15 ? R[15] + 4 : R[rd]));
            if (!p) R[rn] = u ? base + off : base - off; else if (w) R[rn] = dir;
        }
        c->ciclos += 1; return;
    }
    if (t == 0 && (op & 0x0FC000F0) == 0x00000090) {                     /* MUL, MLA */
        int rd = (op >> 16) & 15, rn = (op >> 12) & 15, rs = (op >> 8) & 15, rm = op & 15;
        uint32_t r = R[rm] * R[rs]; if (op & (1u << 21)) r += R[rn];
        R[rd] = r; if (op & (1u << 20)) nz(c, r);
        c->ciclos += 3; return;
    }
    if (t == 0 && (op & 0x0F8000F0) == 0x00800090) {                     /* UMULL, UMLAL, SMULL, SMLAL */
        int hi = (op >> 16) & 15, lo = (op >> 12) & 15, rs = (op >> 8) & 15, rm = op & 15;
        uint64_t r = (op & (1u << 22)) ? (uint64_t)((int64_t)(int32_t)R[rm] * (int32_t)R[rs]) : (uint64_t)R[rm] * R[rs];
        if (op & (1u << 21)) r += ((uint64_t)R[hi] << 32) | R[lo];
        R[lo] = (uint32_t)r; R[hi] = (uint32_t)(r >> 32);
        if (op & (1u << 20)) { c->cpsr = (c->cpsr & ~(ARM_N | ARM_Z)) | ((uint32_t)(r >> 32) & ARM_N) | (r ? 0 : ARM_Z); }
        c->ciclos += 4; return;
    }
    if (t == 0 && (op & 0x0FB00FF0) == 0x01000090) {                     /* SWP, SWPB */
        int rn = (op >> 16) & 15, rd = (op >> 12) & 15, rm = op & 15;
        if (op & (1u << 22)) { uint8_t old = c->lee8(c->ctx, R[rn]); c->esc8(c->ctx, R[rn], (uint8_t)R[rm]); R[rd] = old; }
        else { uint32_t old = ld32(c, R[rn]); c->esc32(c->ctx, R[rn] & ~3u, R[rm]); R[rd] = old; }
        c->ciclos += 2; return;
    }
    if ((op & 0x0FBF0FFF) == 0x010F0000) { R[(op >> 12) & 15] = (op & (1u << 22)) ? c->spsr : c->cpsr; return; }   /* MRS */
    if ((op & 0x0DB0F000) == 0x0120F000) {                               /* MSR */
        uint32_t val = (op & (1u << 25)) ? ror(op & 0xFF, (int)((op >> 8) & 15) * 2) : R[op & 15];
        uint32_t mascara = 0;
        if (op & (1u << 19)) mascara |= 0xFF000000u;
        if (op & (1u << 16)) mascara |= 0x000000FFu;
        if (op & (1u << 22)) { c->spsr = (c->spsr & ~mascara) | (val & mascara); return; }
        if ((c->cpsr & 0x1F) == M_USR) mascara &= 0xFF000000u;
        uint32_t nuevo = (c->cpsr & ~mascara) | (val & mascara);
        if ((nuevo & 0x1F) != (c->cpsr & 0x1F)) arm7_modo(c, nuevo & 0x1F);
        c->cpsr = nuevo; return;
    }
    if (t == 2 || t == 3) {                                              /* LDR, STR */
        int p = (op >> 24) & 1, u = (op >> 23) & 1, b = (op >> 22) & 1, w = (op >> 21) & 1, l = (op >> 20) & 1, rn = (op >> 16) & 15, rd = (op >> 12) & 15;
        uint32_t off;
        if (t == 2) off = op & 0xFFF;
        else { int co; off = desplaza(c, R[op & 15], (op >> 5) & 3, (op >> 7) & 31, 0, &co); }
        uint32_t base = R[rn], dir = p ? (u ? base + off : base - off) : base;
        if (l) {
            uint32_t val = b ? c->lee8(c->ctx, dir) : ld32(c, dir);
            if (!p) R[rn] = u ? base + off : base - off; else if (w) R[rn] = dir;
            escr(c, rd, val);
        } else {
            uint32_t val = rd == 15 ? R[15] + 4 : R[rd];
            if (b) c->esc8(c->ctx, dir, (uint8_t)val); else c->esc32(c->ctx, dir, val);
            if (!p) R[rn] = u ? base + off : base - off; else if (w) R[rn] = dir;
        }
        c->ciclos += 1; return;
    }
    /* el proceso de datos */
    int opc = (op >> 21) & 15, s = (op >> 20) & 1, rn = (op >> 16) & 15, rd = (op >> 12) & 15, co;
    uint32_t b2, a = R[rn];
    if (op & (1u << 25)) { int rot = (int)((op >> 8) & 15) * 2; b2 = ror(op & 0xFF, rot); co = rot ? (int)(b2 >> 31) : (c->cpsr & ARM_C) != 0; }
    else if (op & 0x10) {                                                /* desplazamiento por registro: el PC vale + 12 */
        uint32_t vm = R[op & 15] + ((op & 15) == 15 ? 4 : 0);
        if (rn == 15) a += 4;
        b2 = desplaza(c, vm, (op >> 5) & 3, (int)(R[(op >> 8) & 15] & 0xFF), 1, &co); c->ciclos += 1;
    } else b2 = desplaza(c, R[op & 15], (op >> 5) & 3, (op >> 7) & 31, 0, &co);
    uint32_t r = 0, cin = (c->cpsr & ARM_C) ? 1 : 0;
    int logica = 0, escribe = 1, sflags = s && rd != 15;
    switch (opc) {
    case 0: r = a & b2; logica = 1; break;
    case 1: r = a ^ b2; logica = 1; break;
    case 2: r = resta(c, a, b2, 1, sflags); break;
    case 3: r = resta(c, b2, a, 1, sflags); break;
    case 4: r = suma(c, a, b2, 0, sflags); break;
    case 5: r = suma(c, a, b2, cin, sflags); break;
    case 6: r = resta(c, a, b2, cin, sflags); break;
    case 7: r = resta(c, b2, a, cin, sflags); break;
    case 8: r = a & b2; logica = 1; escribe = 0; break;
    case 9: r = a ^ b2; logica = 1; escribe = 0; break;
    case 10: r = resta(c, a, b2, 1, s); escribe = 0; break;
    case 11: r = suma(c, a, b2, 0, s); escribe = 0; break;
    case 12: r = a | b2; logica = 1; break;
    case 13: r = b2; logica = 1; break;
    case 14: r = a & ~b2; logica = 1; break;
    default: r = ~b2; logica = 1; break;
    }
    if (logica && s && (rd != 15 || !escribe)) { nz(c, r); flag(c, ARM_C, co); }
    if (escribe) {
        if (rd == 15 && s) { uint32_t sp = c->spsr; arm7_modo(c, sp & 0x1F); c->cpsr = sp; }
        escr(c, rd, r);
    } else if (rd == 15 && s) { uint32_t sp = c->spsr; arm7_modo(c, sp & 0x1F); c->cpsr = sp; }   /* TSTP, CMPP: el ARM antiguo */
}

/* ---------------------------------------------------------------- Thumb */
static void thumb(struct arm7 *c, uint16_t op)
{
    int co;
    switch (op >> 13) {
    case 0:
        if ((op >> 11) == 3) {                                          /* ADD/SUB de 3 operandos */
            int rd = op & 7, rs = (op >> 3) & 7; uint32_t b = (op & 0x400) ? (uint32_t)((op >> 6) & 7) : R[(op >> 6) & 7];
            R[rd] = (op & 0x200) ? resta(c, R[rs], b, 1, 1) : suma(c, R[rs], b, 0, 1);
        } else {                                                         /* LSL, LSR, ASR inmediatos */
            int rd = op & 7, rs = (op >> 3) & 7;
            uint32_t r = desplaza(c, R[rs], (op >> 11) & 3, (op >> 6) & 31, 0, &co);
            R[rd] = r; nz(c, r); flag(c, ARM_C, co);
        }
        return;
    case 1: {                                                            /* MOV, CMP, ADD, SUB con 8 bits */
        int rd = (op >> 8) & 7; uint32_t im = op & 0xFF;
        switch ((op >> 11) & 3) {
        case 0: R[rd] = im; nz(c, im); break;
        case 1: resta(c, R[rd], im, 1, 1); break;
        case 2: R[rd] = suma(c, R[rd], im, 0, 1); break;
        default: R[rd] = resta(c, R[rd], im, 1, 1); break;
        }
        return;
    }
    case 2:
        if ((op >> 10) == 0x10) {                                        /* las operaciones de la ALU */
            int rd = op & 7, rs = (op >> 3) & 7; uint32_t a = R[rd], b = R[rs], r, cin = (c->cpsr & ARM_C) ? 1 : 0;
            switch ((op >> 6) & 15) {
            case 0: r = a & b; R[rd] = r; nz(c, r); break;
            case 1: r = a ^ b; R[rd] = r; nz(c, r); break;
            case 2: r = desplaza(c, a, 0, (int)(b & 0xFF), 1, &co); R[rd] = r; nz(c, r); flag(c, ARM_C, co); c->ciclos++; break;
            case 3: r = desplaza(c, a, 1, (int)(b & 0xFF), 1, &co); R[rd] = r; nz(c, r); flag(c, ARM_C, co); c->ciclos++; break;
            case 4: r = desplaza(c, a, 2, (int)(b & 0xFF), 1, &co); R[rd] = r; nz(c, r); flag(c, ARM_C, co); c->ciclos++; break;
            case 5: R[rd] = suma(c, a, b, cin, 1); break;
            case 6: R[rd] = resta(c, a, b, cin, 1); break;
            case 7: r = desplaza(c, a, 3, (int)(b & 0xFF), 1, &co); R[rd] = r; nz(c, r); flag(c, ARM_C, co); c->ciclos++; break;
            case 8: nz(c, a & b); break;
            case 9: R[rd] = resta(c, 0, b, 1, 1); break;
            case 10: resta(c, a, b, 1, 1); break;
            case 11: suma(c, a, b, 0, 1); break;
            case 12: r = a | b; R[rd] = r; nz(c, r); break;
            case 13: r = a * b; R[rd] = r; nz(c, r); c->ciclos += 3; break;
            case 14: r = a & ~b; R[rd] = r; nz(c, r); break;
            default: r = ~b; R[rd] = r; nz(c, r); break;
            }
            return;
        }
        if ((op >> 10) == 0x11) {                                        /* registros altos y BX */
            int rd = (op & 7) | ((op >> 4) & 8), rs = (op >> 3) & 15;
            switch ((op >> 8) & 3) {
            case 0: escr(c, rd, R[rd] + R[rs]); break;
            case 1: resta(c, R[rd], R[rs], 1, 1); break;
            case 2: escr(c, rd, R[rs]); break;
            default: arm7_salta(c, R[rs]); c->ciclos += 2; break;
            }
            return;
        }
        if ((op >> 11) == 9) { R[(op >> 8) & 7] = c->lee32(c->ctx, ((R[15] & ~2u) + (uint32_t)(op & 0xFF) * 4u)); c->ciclos++; return; }   /* LDR [PC, #] */
        {
            int ro = (op >> 6) & 7, rb = (op >> 3) & 7, rd = op & 7; uint32_t dir = R[rb] + R[ro];
            if (!(op & 0x200)) {                                         /* con registro: STR, STRB, LDR, LDRB */
                switch ((op >> 10) & 3) {
                case 0: c->esc32(c->ctx, dir, R[rd]); break;
                case 1: c->esc8(c->ctx, dir, (uint8_t)R[rd]); break;
                case 2: R[rd] = ld32(c, dir); break;
                default: R[rd] = c->lee8(c->ctx, dir); break;
                }
            } else {                                                     /* STRH, LDSB, LDRH, LDSH */
                switch ((op >> 10) & 3) {
                case 0: c->esc16(c->ctx, dir, (uint16_t)R[rd]); break;
                case 1: R[rd] = (uint32_t)(int32_t)(int8_t)c->lee8(c->ctx, dir); break;
                case 2: R[rd] = ld16(c, dir); break;
                default: R[rd] = lds16(c, dir); break;
                }
            }
            c->ciclos++;
        }
        return;
    case 3: {                                                            /* LDR/STR con 5 bits */
        int rb = (op >> 3) & 7, rd = op & 7, off = (op >> 6) & 31;
        if (op & 0x1000) { uint32_t dir = R[rb] + (uint32_t)off; if (op & 0x800) R[rd] = c->lee8(c->ctx, dir); else c->esc8(c->ctx, dir, (uint8_t)R[rd]); }
        else { uint32_t dir = R[rb] + (uint32_t)off * 4u; if (op & 0x800) R[rd] = ld32(c, dir); else c->esc32(c->ctx, dir, R[rd]); }
        c->ciclos++; return;
    }
    case 4: {
        if (!(op & 0x1000)) {                                            /* LDRH/STRH con 5 bits */
            int rb = (op >> 3) & 7, rd = op & 7; uint32_t dir = R[rb] + (uint32_t)((op >> 6) & 31) * 2u;
            if (op & 0x800) R[rd] = ld16(c, dir); else c->esc16(c->ctx, dir, (uint16_t)R[rd]);
        } else {                                                         /* relativo a SP */
            int rd = (op >> 8) & 7; uint32_t dir = R[13] + (uint32_t)(op & 0xFF) * 4u;
            if (op & 0x800) R[rd] = ld32(c, dir); else c->esc32(c->ctx, dir, R[rd]);
        }
        c->ciclos++; return;
    }
    case 5:
        if (!(op & 0x1000)) { R[(op >> 8) & 7] = ((op & 0x800) ? R[13] : (R[15] & ~2u)) + (uint32_t)(op & 0xFF) * 4u; return; }   /* ADD rd, PC/SP */
        if ((op & 0xFF00) == 0xB000) { uint32_t im = (uint32_t)(op & 0x7F) * 4u; R[13] = (op & 0x80) ? R[13] - im : R[13] + im; return; }
        if ((op & 0xF600) == 0xB400) {                                   /* PUSH y POP */
            int l = (op >> 11) & 1, rr = (op >> 8) & 1; uint32_t lista = op & 0xFF;
            if (l) {
                uint32_t sp = R[13];
                for (int i = 0; i < 8; i++) if (lista >> i & 1) { R[i] = c->lee32(c->ctx, sp & ~3u); sp += 4; }
                if (rr) { uint32_t v = c->lee32(c->ctx, sp & ~3u); sp += 4; pon_pc(c, v); }
                R[13] = sp;
            } else {
                int n = rr; for (int i = 0; i < 8; i++) n += (lista >> i) & 1;
                uint32_t sp = R[13] - (uint32_t)n * 4u; R[13] = sp;
                for (int i = 0; i < 8; i++) if (lista >> i & 1) { c->esc32(c->ctx, sp & ~3u, R[i]); sp += 4; }
                if (rr) c->esc32(c->ctx, sp & ~3u, R[14]);
            }
            c->ciclos += 2; return;
        }
        return;
    case 6:
        if (!(op & 0x1000)) {                                            /* STMIA, LDMIA */
            int rb = (op >> 8) & 7, l = (op >> 11) & 1; uint32_t lista = op & 0xFF, dir = R[rb];
            if (!lista) { if (l) { pon_pc(c, c->lee32(c->ctx, dir & ~3u)); } else c->esc32(c->ctx, dir & ~3u, R[15] + 2); R[rb] = dir + 0x40; return; }
            int n = 0; for (int i = 0; i < 8; i++) n += (lista >> i) & 1;
            uint32_t fin = dir + (uint32_t)n * 4u; int primero = 1;
            for (int i = 0; i < 8; i++) {
                if (!(lista >> i & 1)) continue;
                if (l) R[i] = c->lee32(c->ctx, dir & ~3u);
                else c->esc32(c->ctx, dir & ~3u, (i == rb && !primero) ? fin : R[i]);
                primero = 0; dir += 4;
            }
            if (!(l && (lista >> rb & 1))) R[rb] = fin;
            c->ciclos += 2; return;
        }
        if ((op & 0xFF00) == 0xDF00) {                                   /* SWI */
            uint32_t num = op & 0xFF;
            if (c->swi && c->swi(c->ctx, c, num)) return;
            excepcion(c, M_SVC, 0x08, R[15] - 2); return;
        }
        {                                                                /* saltos condicionales */
            uint32_t f = c->cpsr; int z = (f & ARM_Z) != 0, n = (f & ARM_N) != 0, cy = (f & ARM_C) != 0, v = (f & ARM_V) != 0, ok;
            switch ((op >> 8) & 15) {
            case 0: ok = z; break; case 1: ok = !z; break; case 2: ok = cy; break; case 3: ok = !cy; break;
            case 4: ok = n; break; case 5: ok = !n; break; case 6: ok = v; break; case 7: ok = !v; break;
            case 8: ok = cy && !z; break; case 9: ok = !cy || z; break; case 10: ok = n == v; break; case 11: ok = n != v; break;
            case 12: ok = !z && n == v; break; case 13: ok = z || n != v; break; default: ok = 0; break;
            }
            if (ok) { pon_pc(c, R[15] + (uint32_t)((int32_t)(int8_t)(op & 0xFF) * 2)); c->ciclos += 2; }
        }
        return;
    default:
        if ((op >> 11) == 0x1C) { pon_pc(c, R[15] + (uint32_t)((int32_t)((uint32_t)op << 21) >> 20)); c->ciclos += 2; return; }   /* B */
        if ((op >> 11) == 0x1E) { R[14] = R[15] + (uint32_t)((int32_t)((uint32_t)op << 21) >> 9); return; }                 /* BL, primera mitad */
        if ((op >> 11) == 0x1F) { uint32_t sig = (R[15] - 2) | 1; pon_pc(c, R[14] + (uint32_t)(op & 0x7FF) * 2u); R[14] = sig; c->ciclos += 2; return; }
        return;
    }
}

int arm7_paso(struct arm7 *c)
{
    c->ciclos = 0;
    if (c->irq && !(c->cpsr & ARM_I)) {
        c->parado = 0;
        uint32_t vuelta = R[15] + 4;                                     /* SUBS PC, LR, #4 vuelve a la que tocaba */
        salto = 0;
        excepcion(c, M_IRQ, 0x18, vuelta);
        return 3 + c->ciclos;
    }
    if (c->parado) return 4;
    salto = 0;
    uint32_t pc = R[15];
    if (c->cpsr & ARM_T) {
        uint16_t op = c->lee16(c->ctx, pc);
        R[15] = pc + 4;
        thumb(c, op);
        if (!salto) R[15] = pc + 2;
    } else {
        uint32_t op = c->lee32(c->ctx, pc);
        R[15] = pc + 8;
        arm(c, op);
        if (!salto) R[15] = pc + 4;
    }
    return c->ciclos + 1;
}
