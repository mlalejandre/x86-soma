/* SOMA_781_DECO_GBA: el ARM7TDMI del Deconstructor (la Game Boy Advance): de bytes a texto y de texto a bytes, en sus dos
 * modos: ARM (palabras de 32 bits) y Thumb (de 16). Solo lo que hace un ARMv4T; lo demas (coprocesadores, lo indefinido, lo que
 * tiene bits que deberian ir a cero y no van) sale como datos. El texto dice todo lo que va en los bits, para que la vuelta de los
 * mismos bytes:
 *   ARM:   addeqs r0, r1, #$3F0         el inmediato, si se puede escribir asi; si no, #$3F, ror #28 (el giro que lleva)
 *          mov r0, r1, lsl #2 / lsr #32 / rrx / asr r3
 *          ldreqb r0, [r1, #-$4]!  ldr r0, [r1], -r2, lsl #2  ldrt  ldrh r0, [r1, #$6]  ldrsb  ldrsh  swpb
 *          ldmia r0!, {r1, r4, lr}^  stmdb sp!, {r4-r7, lr}   b L08000124  bl  bx r0  swi $000005
 *          mul / mla / umull / umlal / smull / smlal   mrs r0, cpsr   msr cpsr_fc, r0   msr spsr_f, #$F0000000
 *   Thumb: lsl r0, r1, #2   add r0, r1, #3   add r0, #$12   and r0, r1   add r8, r1   bx lr   ldr r0, [pc, #$10]
 *          ldrb r0, [r1, r2]   ldrsh   str r0, [r1, #$4]   ldr r0, [sp, #$8]   add r0, sp, #$8   add sp, #-$10
 *          push {r4, lr}   pop {r4, pc}   stmia r0!, {r1, r2}   beq L08000124   swi $05   b   bl (dos medias palabras)
 * Las cuentas con $ (hex). Las direcciones de los saltos, con etiqueta. Puro: se prueba en el anfitrion (tests/test_deco_781.c). */
#include "deco.h"
#include "deco_int.h"

static const char *const COND[16] = { "eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le", "", "nv" };
static const char *const REG[16] = { "r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "sp", "lr", "pc" };
static const char *const DP[16] = { "and", "eor", "sub", "rsb", "add", "adc", "sbc", "rsc", "tst", "teq", "cmp", "cmn", "orr", "mov", "bic", "mvn" };
static const char *const SH[4] = { "lsl", "lsr", "asr", "ror" };
static const char *const TALU[16] = { "and", "eor", "lsl", "lsr", "asr", "adc", "sbc", "ror", "tst", "neg", "cmp", "cmn", "orr", "mul", "bic", "mvn" };

static void hx(struct tx *t, uint32_t v) { tx_c(t, '$'); int d = 1; while (d < 8 && (v >> (d * 4))) d++; tx_hex(t, v, d); }
static void imm(struct tx *t, uint32_t v) { tx_pon(t, "#"); hx(t, v); }
static void simm(struct tx *t, int u, uint32_t v) { tx_pon(t, u ? "#" : "#-"); hx(t, v); }
static uint32_t ror32(uint32_t v, uint32_t r) { r &= 31; return r ? (v >> r) | (v << (32 - r)) : v; }
/* el inmediato de 8 bits girado: el giro mas pequeno con que se escribe v (o -1) */
static int canonico(uint32_t v) { for (int r = 0; r < 16; r++) if (ror32(v, 32 - 2 * (uint32_t)r) <= 255 || (r == 0 && v <= 255)) return r; return -1; }
static void dir(struct tx *t, uint32_t a, const char *(*et)(void *, uint32_t), void *ctx)
{
    const char *e = et ? et(ctx, a) : 0;
    if (e) tx_pon(t, e); else { tx_c(t, '$'); tx_hex(t, a, 8); }
}
static void lista(struct tx *t, uint32_t l)
{
    tx_c(t, '{'); int pri = 1;
    for (int i = 0; i < 16; ) {
        if (!(l >> i & 1)) { i++; continue; }
        int j = i; while (j + 1 < 16 && (l >> (j + 1) & 1)) j++;
        if (!pri) tx_pon(t, ", ");
        pri = 0;
        tx_pon(t, REG[i]);
        if (j >= i + 2) { tx_c(t, '-'); tx_pon(t, REG[j]); i = j + 1; } else i++;
    }
    tx_c(t, '}');
}
/* el segundo operando de un registro desplazado (ARM). 0 si no vale */
static int op2_reg(struct tx *t, uint32_t w, int deja_reg)
{
    uint32_t rm = w & 15, ty = (w >> 5) & 3;
    tx_pon(t, REG[rm]);
    if (w & 0x10) { if (!deja_reg || (w & 0x80)) return 0; tx_pon(t, ", "); tx_pon(t, SH[ty]); tx_c(t, ' '); tx_pon(t, REG[(w >> 8) & 15]); return 1; }
    uint32_t n = (w >> 7) & 31;
    if (!n) { if (ty == 0) return 1; if (ty == 3) { tx_pon(t, ", rrx"); return 1; } n = 32; }
    tx_pon(t, ", "); tx_pon(t, SH[ty]); tx_pon(t, " #"); tx_num(t, n);
    return 1;
}

/* ---------------------------------------------------------------- ARM, de bytes a texto */
static int a32_dis(uint32_t w, uint32_t pc, struct tx *t, const char *(*et)(void *, uint32_t), void *ctx, uint32_t *destino, int *flujo)
{
    uint32_t c = w >> 28;
    if (c == 15) return 0;
    const char *cd = COND[c];
    uint32_t rn = (w >> 16) & 15, rd = (w >> 12) & 15, rs = (w >> 8) & 15, rm = w & 15;
    if ((w & 0x0FFFFFF0) == 0x012FFF10) { tx_pon(t, "bx"); tx_pon(t, cd); tx_c(t, ' '); tx_pon(t, REG[rm]); *flujo = c == 14 ? DECO_FL_FIN : DECO_FL_SIGUE; return 1; }
    if ((w & 0x0FC000F0) == 0x00000090) {                                  /* mul, mla */
        int a = (w >> 21) & 1;
        if (!a && rd) return 0;
        tx_pon(t, a ? "mla" : "mul"); tx_pon(t, cd); if (w & 0x100000) tx_c(t, 's');
        tx_c(t, ' '); tx_pon(t, REG[rn]); tx_pon(t, ", "); tx_pon(t, REG[rm]); tx_pon(t, ", "); tx_pon(t, REG[rs]);
        if (a) { tx_pon(t, ", "); tx_pon(t, REG[rd]); }
        return 1;
    }
    if ((w & 0x0F8000F0) == 0x00800090) {                                  /* umull, umlal, smull, smlal */
        static const char *const M[4] = { "umull", "umlal", "smull", "smlal" };
        tx_pon(t, M[(w >> 21) & 3]); tx_pon(t, cd); if (w & 0x100000) tx_c(t, 's');
        tx_c(t, ' '); tx_pon(t, REG[rd]); tx_pon(t, ", "); tx_pon(t, REG[rn]); tx_pon(t, ", "); tx_pon(t, REG[rm]); tx_pon(t, ", "); tx_pon(t, REG[rs]);
        return 1;
    }
    if ((w & 0x0FB00FF0) == 0x01000090) {                                  /* swp */
        tx_pon(t, "swp"); tx_pon(t, cd); if (w & 0x400000) tx_c(t, 'b');
        tx_c(t, ' '); tx_pon(t, REG[rd]); tx_pon(t, ", "); tx_pon(t, REG[rm]); tx_pon(t, ", ["); tx_pon(t, REG[rn]); tx_c(t, ']');
        return 1;
    }
    if ((w & 0x0E000090) == 0x00000090 && (w & 0x60)) {                    /* ldrh, strh, ldrsb, ldrsh */
        int p = (w >> 24) & 1, u = (w >> 23) & 1, i = (w >> 22) & 1, wb = (w >> 21) & 1, l = (w >> 20) & 1, sh = (w >> 5) & 3;
        if (!l && sh != 1) return 0;                                       /* ldrd/strd: ARMv5 */
        if (!p && wb) return 0;
        if (!i && rs) return 0;
        tx_pon(t, l ? "ldr" : "str"); tx_pon(t, cd); tx_pon(t, sh == 1 ? "h" : sh == 2 ? "sb" : "sh");
        tx_c(t, ' '); tx_pon(t, REG[rd]); tx_pon(t, ", ["); tx_pon(t, REG[rn]);
        if (p) tx_pon(t, ", "); else tx_pon(t, "], ");
        if (i) simm(t, u, (rs << 4) | rm); else { if (!u) tx_c(t, '-'); tx_pon(t, REG[rm]); }
        if (p) { tx_c(t, ']'); if (wb) tx_c(t, '!'); }
        return 1;
    }
    if ((w & 0x0FBF0FFF) == 0x010F0000) { tx_pon(t, "mrs"); tx_pon(t, cd); tx_c(t, ' '); tx_pon(t, REG[rd]); tx_pon(t, w & 0x400000 ? ", spsr" : ", cpsr"); return 1; }
    if ((w & 0x0FB0FFF0) == 0x0120F000 || (w & 0x0FB0F000) == 0x0320F000) {   /* msr */
        uint32_t m = (w >> 16) & 15;
        if (!m) return 0;
        tx_pon(t, "msr"); tx_pon(t, cd); tx_pon(t, w & 0x400000 ? " spsr_" : " cpsr_");
        static const char FL[4] = { 'c', 'x', 's', 'f' };
        for (int k = 3; k >= 0; k--) if (m >> k & 1) tx_c(t, FL[k]);
        tx_pon(t, ", ");
        if (w & 0x02000000) { uint32_t v = ror32(w & 255, ((w >> 8) & 15) * 2); if (canonico(v) == (int)((w >> 8) & 15)) imm(t, v); else { imm(t, w & 255); tx_pon(t, ", ror #"); tx_num(t, ((w >> 8) & 15) * 2); } }
        else tx_pon(t, REG[rm]);
        return 1;
    }
    if ((w & 0x0C000000) == 0) {                                           /* las de datos */
        uint32_t op = (w >> 21) & 15; int s = (w >> 20) & 1, im = (w >> 25) & 1;
        if (op >= 8 && op <= 11 && !s) return 0;
        if (!im && (w & 0x90) == 0x90) return 0;
        if ((op == 13 || op == 15) && rn) return 0;
        if (op >= 8 && op <= 11 && rd) return 0;
        tx_pon(t, DP[op]); tx_pon(t, cd); if (s && !(op >= 8 && op <= 11)) tx_c(t, 's');
        tx_c(t, ' ');
        if (!(op >= 8 && op <= 11)) { tx_pon(t, REG[rd]); tx_pon(t, ", "); }
        if (op != 13 && op != 15) { tx_pon(t, REG[rn]); tx_pon(t, ", "); }
        if (im) { uint32_t r = (w >> 8) & 15, v = ror32(w & 255, r * 2); if (canonico(v) == (int)r) imm(t, v); else { imm(t, w & 255); tx_pon(t, ", ror #"); tx_num(t, r * 2); } }
        else if (!op2_reg(t, w, 1)) return 0;
        if (rd == 15 && op != 8 && op != 9 && op != 10 && op != 11) *flujo = c == 14 ? DECO_FL_FIN : DECO_FL_SIGUE;
        return 1;
    }
    if ((w & 0x0C000000) == 0x04000000) {                                  /* ldr, str */
        int i = (w >> 25) & 1, p = (w >> 24) & 1, u = (w >> 23) & 1, b = (w >> 22) & 1, wb = (w >> 21) & 1, l = (w >> 20) & 1;
        if (i && (w & 0x10)) return 0;
        tx_pon(t, l ? "ldr" : "str"); tx_pon(t, cd); if (b) tx_c(t, 'b'); if (!p && wb) tx_c(t, 't');
        tx_c(t, ' '); tx_pon(t, REG[rd]); tx_pon(t, ", ["); tx_pon(t, REG[rn]);
        if (p) tx_pon(t, ", "); else tx_pon(t, "], ");
        if (!i) simm(t, u, w & 0xFFF);
        else { if (!u) tx_c(t, '-'); if (!op2_reg(t, w, 0)) return 0; }
        if (p) { tx_c(t, ']'); if (wb) tx_c(t, '!'); }
        if (l && rd == 15) *flujo = c == 14 ? DECO_FL_FIN : DECO_FL_SIGUE;
        return 1;
    }
    if ((w & 0x0E000000) == 0x08000000) {                                  /* ldm, stm */
        static const char *const MO[4] = { "da", "ia", "db", "ib" };
        uint32_t lst = w & 0xFFFF;
        if (!lst) return 0;
        tx_pon(t, w & 0x100000 ? "ldm" : "stm"); tx_pon(t, cd); tx_pon(t, MO[(w >> 23) & 3]);
        tx_c(t, ' '); tx_pon(t, REG[rn]); if (w & 0x200000) tx_c(t, '!'); tx_pon(t, ", "); lista(t, lst); if (w & 0x400000) tx_c(t, '^');
        if ((w & 0x100000) && (lst & 0x8000)) *flujo = c == 14 ? DECO_FL_FIN : DECO_FL_SIGUE;
        return 1;
    }
    if ((w & 0x0E000000) == 0x0A000000) {                                  /* b, bl */
        int32_t off = (int32_t)(w << 8) >> 6;
        uint32_t d = pc + 8 + (uint32_t)off;
        tx_pon(t, w & 0x01000000 ? "bl" : "b"); tx_pon(t, cd); tx_c(t, ' '); dir(t, d, et, ctx);
        *destino = d; *flujo = w & 0x01000000 ? DECO_FL_LLAMA : c == 14 ? DECO_FL_SALTO : DECO_FL_SI;
        return 1;
    }
    if ((w & 0x0F000000) == 0x0F000000) { tx_pon(t, "swi"); tx_pon(t, cd); tx_pon(t, " $"); tx_hex(t, w & 0xFFFFFF, 6); return 1; }
    return 0;
}

/* ---------------------------------------------------------------- Thumb, de bytes a texto */
static int thumb_dis(const uint8_t *b, uint32_t n, uint32_t pc, struct tx *t, const char *(*et)(void *, uint32_t), void *ctx, uint32_t *destino, int *flujo)
{
    if (n < 2) return 0;
    uint32_t h = (uint32_t)(b[0] | b[1] << 8);
    uint32_t r0 = h & 7, r3 = (h >> 3) & 7, r6 = (h >> 6) & 7, r8 = (h >> 8) & 7;
    if ((h >> 13) == 0 && ((h >> 11) & 3) != 3) {                          /* lsl, lsr, asr #n */
        uint32_t op = (h >> 11) & 3, k = (h >> 6) & 31; if (op && !k) k = 32;
        tx_pon(t, SH[op]); tx_c(t, ' '); tx_pon(t, REG[r0]); tx_pon(t, ", "); tx_pon(t, REG[r3]); tx_pon(t, ", #"); tx_num(t, k);
        return 2;
    }
    if ((h >> 11) == 3) {                                                  /* add/sub registro o #3 bits */
        tx_pon(t, h & 0x200 ? "sub " : "add "); tx_pon(t, REG[r0]); tx_pon(t, ", "); tx_pon(t, REG[r3]); tx_pon(t, ", ");
        if (h & 0x400) { tx_c(t, '#'); tx_num(t, r6); } else tx_pon(t, REG[r6]);
        return 2;
    }
    if ((h >> 13) == 1) {                                                  /* mov, cmp, add, sub #8 bits */
        static const char *const M[4] = { "mov", "cmp", "add", "sub" };
        tx_pon(t, M[(h >> 11) & 3]); tx_c(t, ' '); tx_pon(t, REG[r8]); tx_pon(t, ", "); imm(t, h & 255);
        return 2;
    }
    if ((h >> 10) == 0x10) { tx_pon(t, TALU[(h >> 6) & 15]); tx_c(t, ' '); tx_pon(t, REG[r0]); tx_pon(t, ", "); tx_pon(t, REG[r3]); return 2; }
    if ((h >> 10) == 0x11) {                                               /* registros altos y bx */
        uint32_t op = (h >> 8) & 3, h1 = (h >> 7) & 1, h2 = (h >> 6) & 1, rd = r0 | h1 << 3, rs = r3 | h2 << 3;
        if (op == 3) { if (h1 || r0) return 0; tx_pon(t, "bx "); tx_pon(t, REG[rs]); *flujo = DECO_FL_FIN; return 2; }
        if (!h1 && !h2 && op == 1) return 0;                               /* cmp de dos bajos: es el de la ALU (add y mov si: el ARM7TDMI los hace) */
        static const char *const M[3] = { "add", "cmp", "mov" };
        tx_pon(t, M[op]); tx_c(t, ' '); tx_pon(t, REG[rd]); tx_pon(t, ", "); tx_pon(t, REG[rs]);
        if (rd == 15 && op != 1) *flujo = DECO_FL_FIN;
        return 2;
    }
    if ((h >> 11) == 9) { tx_pon(t, "ldr "); tx_pon(t, REG[r8]); tx_pon(t, ", [pc, "); imm(t, (h & 255) * 4); tx_c(t, ']'); return 2; }
    if ((h >> 12) == 5) {                                                  /* registro + registro */
        static const char *const M[8] = { "str", "strh", "strb", "ldrsb", "ldr", "ldrh", "ldrb", "ldrsh" };
        tx_pon(t, M[(h >> 9) & 7]); tx_c(t, ' '); tx_pon(t, REG[r0]); tx_pon(t, ", ["); tx_pon(t, REG[r3]); tx_pon(t, ", "); tx_pon(t, REG[r6]); tx_c(t, ']');
        return 2;
    }
    if ((h >> 13) == 3) {                                                  /* registro + #5 bits */
        int bb = (h >> 12) & 1, l = (h >> 11) & 1; uint32_t k = (h >> 6) & 31;
        tx_pon(t, l ? "ldr" : "str"); if (bb) tx_c(t, 'b'); tx_c(t, ' '); tx_pon(t, REG[r0]); tx_pon(t, ", ["); tx_pon(t, REG[r3]); tx_pon(t, ", "); imm(t, bb ? k : k * 4); tx_c(t, ']');
        return 2;
    }
    if ((h >> 12) == 8) { tx_pon(t, h & 0x800 ? "ldrh " : "strh "); tx_pon(t, REG[r0]); tx_pon(t, ", ["); tx_pon(t, REG[r3]); tx_pon(t, ", "); imm(t, ((h >> 6) & 31) * 2); tx_c(t, ']'); return 2; }
    if ((h >> 12) == 9) { tx_pon(t, h & 0x800 ? "ldr " : "str "); tx_pon(t, REG[r8]); tx_pon(t, ", [sp, "); imm(t, (h & 255) * 4); tx_c(t, ']'); return 2; }
    if ((h >> 12) == 10) { tx_pon(t, "add "); tx_pon(t, REG[r8]); tx_pon(t, h & 0x800 ? ", sp, " : ", pc, "); imm(t, (h & 255) * 4); return 2; }
    if ((h >> 8) == 0xB0) { tx_pon(t, "add sp, "); simm(t, !(h & 0x80), (h & 127) * 4); return 2; }
    if ((h & 0xF600) == 0xB400) {                                          /* push, pop */
        uint32_t l = h & 255, pc_lr = (h >> 8) & 1, ld = (h >> 11) & 1;
        if (pc_lr) l |= ld ? 0x8000u : 0x4000u;
        if (!l) return 0;
        tx_pon(t, ld ? "pop " : "push "); lista(t, l);
        if (ld && pc_lr) *flujo = DECO_FL_FIN;
        return 2;
    }
    if ((h >> 12) == 12) {                                                 /* stmia, ldmia */
        if (!(h & 255)) return 0;
        tx_pon(t, h & 0x800 ? "ldmia " : "stmia "); tx_pon(t, REG[r8]); tx_pon(t, "!, "); lista(t, h & 255);
        return 2;
    }
    if ((h >> 12) == 13) {                                                 /* b<cond>, swi */
        uint32_t c = (h >> 8) & 15;
        if (c == 14) return 0;
        if (c == 15) { tx_pon(t, "swi $"); tx_hex(t, h & 255, 2); return 2; }
        uint32_t d = pc + 4 + (uint32_t)((int32_t)(int8_t)(h & 255) * 2);
        tx_c(t, 'b'); tx_pon(t, COND[c]); tx_c(t, ' '); dir(t, d, et, ctx);
        *destino = d; *flujo = DECO_FL_SI;
        return 2;
    }
    if ((h >> 11) == 0x1C) {                                               /* b */
        uint32_t d = pc + 4 + (uint32_t)(((int32_t)(h << 21)) >> 20);
        tx_pon(t, "b "); dir(t, d, et, ctx);
        *destino = d; *flujo = DECO_FL_SALTO;
        return 2;
    }
    if ((h >> 11) == 0x1E && n >= 4) {                                     /* bl: las dos medias */
        uint32_t h2 = (uint32_t)(b[2] | b[3] << 8);
        if ((h2 >> 11) != 0x1F) return 0;
        uint32_t d = pc + 4 + (uint32_t)(((int32_t)(h << 21)) >> 9) + ((h2 & 0x7FF) << 1);
        tx_pon(t, "bl "); dir(t, d, et, ctx);
        *destino = d; *flujo = DECO_FL_LLAMA;
        return 4;
    }
    return 0;
}

/* modo: 0 ARM, 1 Thumb. Lo que mide (0 si no es una instruccion: datos) */
int arm_dis(const uint8_t *b, uint32_t n, uint32_t pc, int modo, char *o, uint32_t cap, const char *(*et)(void *, uint32_t), void *ctx, uint32_t *destino, int *flujo)
{
    uint32_t d = 0xFFFFFFFFu; int fl = DECO_FL_SIGUE, l = 0;
    struct tx t; dzero(&t, sizeof t);
    if (modo) l = thumb_dis(b, n, pc, &t, et, ctx, &d, &fl);
    if (!modo && n >= 4) { uint32_t w = (uint32_t)(b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24); l = a32_dis(w, pc, &t, et, ctx, &d, &fl) ? 4 : 0; }
    if (!l || t.err || !t.d || t.n + 1 > cap) { tx_libera(&t); if (cap) o[0] = 0; if (destino) *destino = 0xFFFFFFFFu; if (flujo) *flujo = DECO_FL_SIGUE; return 0; }
    dmov(o, t.d, t.n + 1); tx_libera(&t);
    if (destino) *destino = d;
    if (flujo) *flujo = fl;
    return l;
}

/* ---------------------------------------------------------------- de texto a bytes */
struct op { char s[96]; };                                               /* un operando, sin espacios de mas */
static char mi(char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; }
/* sin mirar mayusculas (b, en minusculas) */
static int igual(const char *a, const char *b) { while (*a && mi(*a) == *b) { a++; b++; } return mi(*a) == *b; }
static int empieza(const char *a, const char *b) { while (*b && mi(*a) == *b) { a++; b++; } return !*b; }
/* los operandos, separados por comas fuera de [] y {} */
static int trocea(const char *p, struct op *o, int max)
{
    int n = 0, prof = 0; uint32_t k = 0;
    while (*p == ' ' || *p == '\t') p++;
    if (!*p) return 0;
    for (;; p++) {
        char c = *p;
        if (c == '[' || c == '{') prof++;
        if (c == ']' || c == '}') prof--;
        if (!c || (c == ',' && !prof)) {
            while (k && o[n].s[k - 1] == ' ') k--;
            o[n].s[k] = 0; n++; k = 0;
            if (!c || n >= max) break;
            while (p[1] == ' ' || p[1] == '\t') p++;
            continue;
        }
        if (k + 1 >= sizeof o[0].s) return -1;
        o[n].s[k++] = (c == '\t') ? ' ' : c;                              /* las etiquetas, como esten */
    }
    return prof ? -1 : n;
}
static int reg(const char *s)
{
    for (int i = 0; i < 16; i++) if (igual(s, REG[i])) return i;
    return igual(s, "r13") ? 13 : igual(s, "r14") ? 14 : igual(s, "r15") ? 15 : -1;
}
/* un numero o una etiqueta: #$12, #-$4, $08001234, L08001234+1 */
static int numero(const char *s, int (*sim)(void *, const char *, int32_t *), void *ctx, int32_t *v)
{
    const char *p = s; int sr = 0;
    if (deco_expr(&p, sim, ctx, v, &sr)) return -1;
    while (*p == ' ') p++;
    return *p ? -1 : 0;
}
static int inmed(const char *s, int (*sim)(void *, const char *, int32_t *), void *ctx, int32_t *v, int *neg)
{
    if (*s != '#') return -1;
    s++; while (*s == ' ') s++;
    if (neg) *neg = *s == '-';
    return numero(s, sim, ctx, v);
}
/* "lsl #3", "lsr #32", "rrx", "asr r3": el campo de bits 4-11; reg_ok: se deja el registro */
static int desplaza(const char *s, int reg_ok, int (*sim)(void *, const char *, int32_t *), void *ctx, uint32_t *f)
{
    if (igual(s, "rrx")) { *f = 3u << 5; return 0; }
    int ty = -1; for (int i = 0; i < 4; i++) if (empieza(s, SH[i]) && s[3] == ' ') ty = i;
    if (ty < 0) return -1;
    const char *q = s + 4; while (*q == ' ') q++;
    if (*q == '#') {
        int32_t n; if (inmed(q, sim, ctx, &n, 0)) return -1;
        if (n == 32 && (ty == 1 || ty == 2)) n = 0;
        else if (n < 1 || n > 31) return -1;
        *f = (uint32_t)n << 7 | (uint32_t)ty << 5; return 0;
    }
    int rs = reg(q); if (rs < 0 || !reg_ok) return -1;
    *f = (uint32_t)rs << 8 | (uint32_t)ty << 5 | 0x10; return 0;
}
static int lista_lee(const char *s, uint32_t *l, int *sombrero)
{
    *l = 0; if (sombrero) *sombrero = 0;
    if (*s != '{') return -1;
    const char *p = s + 1;
    for (;;) {
        while (*p == ' ') p++;
        if (*p == '}') { p++; break; }
        char a[8]; int k = 0; while (*p && *p != ',' && *p != '}' && *p != '-' && *p != ' ' && k < 7) a[k++] = *p++;
        a[k] = 0; int r1 = reg(a); if (r1 < 0) return -1;
        while (*p == ' ') p++;
        int r2 = r1;
        if (*p == '-') { p++; while (*p == ' ') p++; k = 0; while (*p && *p != ',' && *p != '}' && *p != ' ' && k < 7) a[k++] = *p++; a[k] = 0; r2 = reg(a); if (r2 < r1) return -1; }
        for (int r = r1; r <= r2; r++) *l |= 1u << r;
        while (*p == ' ') p++;
        if (*p == ',') { p++; continue; }
        if (*p == '}') { p++; break; }
        return -1;
    }
    if (*p == '^' && sombrero) { *sombrero = 1; p++; }
    return *p ? -1 : 0;
}
/* la palabra: base, condicion y sufijo (de los que admite esa base) */
static int separa(const char *m, const char *base, const char *const *sufs, int *cond, int *suf)
{
    if (!empieza(m, base)) return 0;
    const char *r = m + dl(base);
    for (int c = 0; c < 15; c++) {
        const char *q = r;
        if (c != 14) { if (!empieza(q, COND[c])) continue; q += 2; }
        for (int s = 0; sufs[s]; s++) if (igual(q, sufs[s])) { *cond = c; *suf = s; return 1; }
    }
    return 0;
}
static void pon32(uint8_t *o, uint32_t w) { o[0] = (uint8_t)w; o[1] = (uint8_t)(w >> 8); o[2] = (uint8_t)(w >> 16); o[3] = (uint8_t)(w >> 24); }
static void pon16(uint8_t *o, uint32_t h) { o[0] = (uint8_t)h; o[1] = (uint8_t)(h >> 8); }

/* [rn, ...] y lo de detras: el modo de una carga (P, U, W, el desplazamiento). imm: el campo inmediato (12 bits en ldr, 8 en ldrh) */
struct mem { int rn, p, u, w, es_reg, rm; uint32_t desp, sh; };
static int memoria(struct op *o, int n, int bits_imm, int sh_ok, int (*sim)(void *, const char *, int32_t *), void *ctx, struct mem *m)
{
    dzero(m, sizeof *m); m->u = 1;
    if (n < 1 || o[0].s[0] != '[') return -1;
    const char *s = o[0].s + 1;
    uint32_t L = dl(o[0].s);
    int pre = !(o[0].s[L - 1] == ']' && n >= 2) || o[0].s[L - 1] == '!';
    char in[96]; uint32_t k = 0; while (*s && *s != ']' && k + 1 < sizeof in) in[k++] = *s++;
    in[k] = 0; if (*s != ']') return -1;
    s++; if (*s == '!') { m->w = 1; s++; } if (*s) return -1;
    struct op q[4]; int nq = trocea(in, q, 4); if (nq < 1) return -1;
    m->rn = reg(q[0].s); if (m->rn < 0) return -1;
    struct op *d; int nd;
    if (nq >= 2) { if (n != 1) return -1; m->p = 1; d = q + 1; nd = nq - 1; }
    else if (n >= 2) { if (m->w) return -1; m->p = 0; d = o + 1; nd = n - 1; }
    else { m->p = 1; d = 0; nd = 0; }                                    /* [rn]: #0 */
    (void)pre;
    if (!nd) { m->desp = 0; return 0; }
    if (d[0].s[0] == '#') {
        int32_t v; int neg; if (inmed(d[0].s, sim, ctx, &v, &neg)) return -1;
        if (nd != 1) return -1;
        if (neg) { m->u = 0; v = -v; }
        if (v < 0 || v >= (1 << bits_imm)) return -1;
        m->desp = (uint32_t)v; return 0;
    }
    const char *r = d[0].s; if (*r == '-') { m->u = 0; r++; } else if (*r == '+') r++;
    m->rm = reg(r); if (m->rm < 0) return -1;
    m->es_reg = 1;
    if (nd == 2) { if (!sh_ok || desplaza(d[1].s, 0, sim, ctx, &m->sh)) return -1; }
    else if (nd > 2) return -1;
    return 0;
}

static int a32_ensambla(const char *mn, struct op *o, int n, uint32_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint32_t *w, const char **err)
{
    static const char *const S0[] = { "", 0 }, *const SS[] = { "", "s", 0 };
    int c = 0, s = 0;
    for (int op = 0; op < 16; op++) {                                    /* las de datos */
        int cmp = op >= 8 && op <= 11, mov = op == 13 || op == 15;
        if (!separa(mn, DP[op], cmp ? S0 : SS, &c, &s)) continue;
        int k = 0, rd = 0, rn = 0;
        if (!cmp) { if (n < 1 || (rd = reg(o[k++].s)) < 0) return -1; }
        if (!mov) { if (n <= k || (rn = reg(o[k++].s)) < 0) return -1; }
        if (n <= k) return -1;
        uint32_t x = (uint32_t)c << 28 | (uint32_t)op << 21 | (uint32_t)(cmp ? 1 : s) << 20 | (uint32_t)rn << 16 | (uint32_t)rd << 12;
        if (o[k].s[0] == '#') {
            int32_t v; if (inmed(o[k].s, sim, ctx, &v, 0)) return -1;
            if (n == k + 2) {                                             /* #imm8, ror #r */
                const char *q = o[k + 1].s; if (!empieza(q, "ror #")) return -1;
                int32_t r; if (numero(q + 5, sim, ctx, &r) || r < 0 || r > 30 || (r & 1) || v < 0 || v > 255) return -1;
                *w = x | 0x02000000 | (uint32_t)(r / 2) << 8 | (uint32_t)v; return 0;
            }
            if (n != k + 1) return -1;
            int r = canonico((uint32_t)v); if (r < 0) { if (err) *err = "ese inmediato no se puede escribir (8 bits girados)"; *w = x; return 0; }
            *w = x | 0x02000000 | (uint32_t)r << 8 | ror32((uint32_t)v, (uint32_t)(32 - 2 * r)); return 0;
        }
        int rm = reg(o[k].s); if (rm < 0) return -1;
        uint32_t f = 0;
        if (n == k + 2) { if (desplaza(o[k + 1].s, 1, sim, ctx, &f)) return -1; }
        else if (n != k + 1) return -1;
        *w = x | f | (uint32_t)rm; return 0;
    }
    { static const char *const SX[] = { "", 0 };
      if (separa(mn, "bx", SX, &c, &s)) { int rm; if (n != 1 || (rm = reg(o[0].s)) < 0) return -1; *w = (uint32_t)c << 28 | 0x012FFF10 | (uint32_t)rm; return 0; } }
    if (separa(mn, "mul", SS, &c, &s) || separa(mn, "mla", SS, &c, &s)) {
        int a = mn[1] == 'l', r[4];
        if (n != (a ? 4 : 3)) return -1;
        for (int i = 0; i < n; i++) if ((r[i] = reg(o[i].s)) < 0) return -1;
        *w = (uint32_t)c << 28 | (uint32_t)a << 21 | (uint32_t)s << 20 | (uint32_t)r[0] << 16 | (uint32_t)(a ? r[3] : 0) << 12 | (uint32_t)r[2] << 8 | 0x90 | (uint32_t)r[1];
        return 0;
    }
    { static const char *const M[4] = { "umull", "umlal", "smull", "smlal" };
      for (int i = 0; i < 4; i++) if (separa(mn, M[i], SS, &c, &s)) {
          int r[4]; if (n != 4) return -1;
          for (int j = 0; j < 4; j++) if ((r[j] = reg(o[j].s)) < 0) return -1;
          *w = (uint32_t)c << 28 | 0x00800090 | (uint32_t)i << 21 | (uint32_t)s << 20 | (uint32_t)r[1] << 16 | (uint32_t)r[0] << 12 | (uint32_t)r[3] << 8 | (uint32_t)r[2];
          return 0;
      } }
    { static const char *const SB[] = { "", "b", 0 };
      if (separa(mn, "swp", SB, &c, &s)) {
          int rd, rm, rn; if (n != 3 || (rd = reg(o[0].s)) < 0 || (rm = reg(o[1].s)) < 0) return -1;
          uint32_t L = dl(o[2].s); if (o[2].s[0] != '[' || o[2].s[L - 1] != ']') return -1;
          char t[8]; uint32_t k = 0; for (uint32_t i = 1; i + 1 < L && k < 7; i++) t[k++] = o[2].s[i]; t[k] = 0;
          if ((rn = reg(t)) < 0) return -1;
          *w = (uint32_t)c << 28 | 0x01000090 | (uint32_t)s << 22 | (uint32_t)rn << 16 | (uint32_t)rd << 12 | (uint32_t)rm; return 0;
      } }
    { static const char *const SH_[] = { "h", "sb", "sh", 0 };            /* ldrh, strh, ldrsb, ldrsh (antes que ldr) */
      for (int l = 0; l < 2; l++) if (separa(mn, l ? "ldr" : "str", SH_, &c, &s)) {
          if (!l && s) return -1;
          int rd; if (n < 2 || (rd = reg(o[0].s)) < 0) return -1;
          struct mem m; if (memoria(o + 1, n - 1, 8, 0, sim, ctx, &m)) return -1;
          if (!m.p && m.w) return -1;
          uint32_t x = (uint32_t)c << 28 | (uint32_t)m.p << 24 | (uint32_t)m.u << 23 | (uint32_t)m.w << 21 | (uint32_t)l << 20 | (uint32_t)m.rn << 16 | (uint32_t)rd << 12 | 0x90 | (uint32_t)(s + 1) << 5;
          if (m.es_reg) x |= (uint32_t)m.rm; else x |= 0x400000 | (m.desp >> 4) << 8 | (m.desp & 15);
          *w = x; return 0;
      } }
    { static const char *const SL[] = { "", "b", "t", "bt", 0 };
      for (int l = 0; l < 2; l++) if (separa(mn, l ? "ldr" : "str", SL, &c, &s)) {
          int rd; if (n < 2 || (rd = reg(o[0].s)) < 0) return -1;
          struct mem m; if (memoria(o + 1, n - 1, 12, 1, sim, ctx, &m)) return -1;
          int b = s == 1 || s == 3, t = s >= 2;
          if (t) { if (m.p || m.w) return -1; m.w = 1; } else if (!m.p && m.w) return -1;
          uint32_t x = (uint32_t)c << 28 | 0x04000000 | (uint32_t)m.p << 24 | (uint32_t)m.u << 23 | (uint32_t)b << 22 | (uint32_t)m.w << 21 | (uint32_t)l << 20 | (uint32_t)m.rn << 16 | (uint32_t)rd << 12;
          if (m.es_reg) x |= 0x02000000 | m.sh | (uint32_t)m.rm; else x |= m.desp;
          *w = x; return 0;
      } }
    { static const char *const SM[] = { "da", "ia", "db", "ib", 0 };
      for (int l = 0; l < 2; l++) if (separa(mn, l ? "ldm" : "stm", SM, &c, &s)) {
          if (n != 2) return -1;
          char t[8]; uint32_t k = 0; const char *q = o[0].s; int wb = 0;
          while (*q && *q != '!' && k < 7) t[k++] = *q++;
          t[k] = 0; if (*q == '!') { wb = 1; q++; } if (*q) return -1;
          int rn = reg(t); if (rn < 0) return -1;
          uint32_t lst; int som; if (lista_lee(o[1].s, &lst, &som) || !lst) return -1;
          *w = (uint32_t)c << 28 | 0x08000000 | (uint32_t)s << 23 | (uint32_t)som << 22 | (uint32_t)wb << 21 | (uint32_t)l << 20 | (uint32_t)rn << 16 | lst;
          return 0;
      } }
    if (separa(mn, "mrs", S0, &c, &s)) {
        int rd; if (n != 2 || (rd = reg(o[0].s)) < 0) return -1;
        int r = igual(o[1].s, "spsr") ? 1 : igual(o[1].s, "cpsr") ? 0 : -1; if (r < 0) return -1;
        *w = (uint32_t)c << 28 | 0x010F0000 | (uint32_t)r << 22 | (uint32_t)rd << 12; return 0;
    }
    if (separa(mn, "msr", S0, &c, &s)) {
        if (n < 2) return -1;
        const char *q = o[0].s; int r;
        if (empieza(q, "cpsr_")) r = 0; else if (empieza(q, "spsr_")) r = 1; else return -1;
        uint32_t mk = 0; for (q += 5; *q; q++) { char qq = mi(*q); if (qq == 'f') mk |= 8; else if (qq == 's') mk |= 4; else if (qq == 'x') mk |= 2; else if (qq == 'c') mk |= 1; else return -1; }
        if (!mk) return -1;
        uint32_t x = (uint32_t)c << 28 | 0x0120F000 | (uint32_t)r << 22 | mk << 16;
        if (o[1].s[0] == '#') {
            int32_t v; if (inmed(o[1].s, sim, ctx, &v, 0)) return -1;
            if (n == 3) { const char *z = o[2].s; int32_t rr; if (!empieza(z, "ror #") || numero(z + 5, sim, ctx, &rr) || rr < 0 || rr > 30 || (rr & 1) || v < 0 || v > 255) return -1; *w = x | 0x02000000 | (uint32_t)(rr / 2) << 8 | (uint32_t)v; return 0; }
            int rr = canonico((uint32_t)v); if (rr < 0 || n != 2) return -1;
            *w = x | 0x02000000 | (uint32_t)rr << 8 | ror32((uint32_t)v, (uint32_t)(32 - 2 * rr)); return 0;
        }
        int rm; if (n != 2 || (rm = reg(o[1].s)) < 0) return -1;
        *w = x | (uint32_t)rm; return 0;
    }
    { static const char *const SX[] = { "", 0 };
      for (int l = 1; l >= 0; l--) if (separa(mn, l ? "bl" : "b", SX, &c, &s)) {
          int32_t v; if (n != 1 || numero(o[0].s, sim, ctx, &v)) return -1;
          int32_t off = (int32_t)((uint32_t)v - (pc + 8));
          if ((off & 3) && err) *err = "el salto no va a una instruccion ARM (multiplo de 4)";
          if ((off < -(1 << 25) || off >= (1 << 25)) && err) *err = "el salto no llega";
          *w = (uint32_t)c << 28 | 0x0A000000 | (uint32_t)l << 24 | (((uint32_t)off >> 2) & 0xFFFFFF); return 0;
      }
      if (separa(mn, "swi", SX, &c, &s)) { int32_t v; if (n != 1 || numero(o[0].s, sim, ctx, &v) || v < 0 || v > 0xFFFFFF) return -1; *w = (uint32_t)c << 28 | 0x0F000000 | (uint32_t)v; return 0; } }
    return -1;
}

static int lo(const char *s) { int r = reg(s); return r >= 0 && r < 8 ? r : -1; }
static int th_ensambla(const char *mn, struct op *o, int n, uint32_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err)
{
    int32_t v; int neg;
    for (int i = 0; i < 3; i++) if (igual(mn, SH[i]) && n == 3) {        /* lsl r0, r1, #n */
        int rd = lo(o[0].s), rs = lo(o[1].s); if (rd < 0 || rs < 0 || inmed(o[2].s, sim, ctx, &v, 0)) return -1;
        if (i && v == 32) v = 0; else if (v < 0 || v > 31 || (i && !v)) return -1;
        pon16(out, (uint32_t)i << 11 | (uint32_t)v << 6 | (uint32_t)rs << 3 | (uint32_t)rd); return 2;
    }
    if ((igual(mn, "add") || igual(mn, "sub")) && n == 3 && lo(o[0].s) >= 0 && lo(o[1].s) >= 0) {   /* add r0, r1, r2 / #3 */
        int rd = lo(o[0].s), rs = lo(o[1].s), sb = mn[0] == 's';
        if (o[2].s[0] == '#') { if (inmed(o[2].s, sim, ctx, &v, 0) || v < 0 || v > 7) return -1; pon16(out, 0x1C00 | (uint32_t)sb << 9 | (uint32_t)v << 6 | (uint32_t)rs << 3 | (uint32_t)rd); return 2; }
        int rn = lo(o[2].s); if (rn < 0) return -1;
        pon16(out, 0x1800 | (uint32_t)sb << 9 | (uint32_t)rn << 6 | (uint32_t)rs << 3 | (uint32_t)rd); return 2;
    }
    { static const char *const M[4] = { "mov", "cmp", "add", "sub" };     /* mov r0, #n */
      for (int i = 0; i < 4; i++) if (igual(mn, M[i]) && n == 2 && o[1].s[0] == '#' && lo(o[0].s) >= 0) {
          if (inmed(o[1].s, sim, ctx, &v, 0) || v < 0 || v > 255) return -1;
          pon16(out, 0x2000 | (uint32_t)i << 11 | (uint32_t)lo(o[0].s) << 8 | (uint32_t)v); return 2;
      } }
    if (n == 2 && lo(o[0].s) >= 0 && lo(o[1].s) >= 0) {                  /* las de la ALU */
        for (int i = 0; i < 16; i++) if (igual(mn, TALU[i])) { pon16(out, 0x4000 | (uint32_t)i << 6 | (uint32_t)lo(o[1].s) << 3 | (uint32_t)lo(o[0].s)); return 2; }
    }
    { static const char *const M[3] = { "add", "cmp", "mov" };            /* con registros altos */
      for (int i = 0; i < 3; i++) if (igual(mn, M[i]) && n == 2 && reg(o[0].s) >= 0 && reg(o[1].s) >= 0) {
          int rd = reg(o[0].s), rs = reg(o[1].s); if (rd < 8 && rs < 8 && i == 1) return -1;
          pon16(out, 0x4400 | (uint32_t)i << 8 | (uint32_t)(rd >> 3) << 7 | (uint32_t)(rs >> 3) << 6 | (uint32_t)(rs & 7) << 3 | (uint32_t)(rd & 7)); return 2;
      } }
    if (igual(mn, "bx") && n == 1) { int rs = reg(o[0].s); if (rs < 0) return -1; pon16(out, 0x4700 | (uint32_t)rs << 3); return 2; }
    { static const char *const M[8] = { "str", "strh", "strb", "ldrsb", "ldr", "ldrh", "ldrb", "ldrsh" };
      for (int i = 0; i < 8; i++) if (igual(mn, M[i]) && n == 2) {
          int rd = lo(o[0].s); if (rd < 0) return -1;
          struct op q[3]; uint32_t L = dl(o[1].s); if (o[1].s[0] != '[' || o[1].s[L - 1] != ']') return -1;
          char in[96]; uint32_t k = 0; for (uint32_t j = 1; j + 1 < L && k + 1 < sizeof in; j++) in[k++] = o[1].s[j];
          in[k] = 0; int nq = trocea(in, q, 3); if (nq != 2) return -1;
          int rb = reg(q[0].s); if (rb < 0) return -1;
          if (q[1].s[0] != '#') {                                       /* [rb, ro] */
              int ro = lo(q[1].s); if (rb > 7 || ro < 0) return -1;
              pon16(out, 0x5000 | (uint32_t)i << 9 | (uint32_t)ro << 6 | (uint32_t)rb << 3 | (uint32_t)rd); return 2;
          }
          if (inmed(q[1].s, sim, ctx, &v, 0) || v < 0) return -1;
          if (rb == 15) { if (i != 4 || (v & 3) || v > 1020) return -1; pon16(out, 0x4800 | (uint32_t)rd << 8 | (uint32_t)(v >> 2)); return 2; }
          if (rb == 13) { if ((i != 0 && i != 4) || (v & 3) || v > 1020) return -1; pon16(out, 0x9000 | (uint32_t)(i == 4) << 11 | (uint32_t)rd << 8 | (uint32_t)(v >> 2)); return 2; }
          if (rb > 7) return -1;
          if (i == 0 || i == 4) { if ((v & 3) || v > 124) return -1; pon16(out, 0x6000 | (uint32_t)(i == 4) << 11 | (uint32_t)(v >> 2) << 6 | (uint32_t)rb << 3 | (uint32_t)rd); return 2; }
          if (i == 2 || i == 6) { if (v > 31) return -1; pon16(out, 0x7000 | (uint32_t)(i == 6) << 11 | (uint32_t)v << 6 | (uint32_t)rb << 3 | (uint32_t)rd); return 2; }
          if (i == 1 || i == 5) { if ((v & 1) || v > 62) return -1; pon16(out, 0x8000 | (uint32_t)(i == 5) << 11 | (uint32_t)(v >> 1) << 6 | (uint32_t)rb << 3 | (uint32_t)rd); return 2; }
          return -1;
      } }
    if (igual(mn, "add") && n == 3 && lo(o[0].s) >= 0 && (igual(o[1].s, "pc") || igual(o[1].s, "sp"))) {
        if (inmed(o[2].s, sim, ctx, &v, 0) || v < 0 || (v & 3) || v > 1020) return -1;
        pon16(out, 0xA000 | (uint32_t)igual(o[1].s, "sp") << 11 | (uint32_t)lo(o[0].s) << 8 | (uint32_t)(v >> 2)); return 2;
    }
    if (igual(mn, "add") && n == 2 && igual(o[0].s, "sp") && o[1].s[0] == '#') {
        if (inmed(o[1].s, sim, ctx, &v, &neg)) return -1;
        if (neg) v = -v;
        if (v < 0 || (v & 3) || v > 508) return -1;
        pon16(out, 0xB000 | (uint32_t)neg << 7 | (uint32_t)(v >> 2)); return 2;
    }
    if ((igual(mn, "push") || igual(mn, "pop")) && n == 1) {
        uint32_t l; int ld = mn[1] == 'o'; if (lista_lee(o[0].s, &l, 0) || !l) return -1;
        uint32_t extra = ld ? 0x8000u : 0x4000u;
        if (l & ~(0xFFu | extra)) return -1;
        pon16(out, 0xB400 | (uint32_t)ld << 11 | (uint32_t)((l & extra) != 0) << 8 | (l & 255)); return 2;
    }
    if ((igual(mn, "stmia") || igual(mn, "ldmia")) && n == 2) {
        uint32_t L = dl(o[0].s); if (L < 2 || o[0].s[L - 1] != '!') return -1;
        char t[8]; uint32_t k = 0; for (uint32_t j = 0; j + 1 < L && k < 7; j++) t[k++] = o[0].s[j]; t[k] = 0;
        int rb = lo(t); uint32_t l; if (rb < 0 || lista_lee(o[1].s, &l, 0) || !l || l > 255) return -1;
        pon16(out, 0xC000 | (uint32_t)(mn[0] == 'l') << 11 | (uint32_t)rb << 8 | l); return 2;
    }
    if (igual(mn, "swi") && n == 1) { if (numero(o[0].s, sim, ctx, &v) || v < 0 || v > 255) return -1; pon16(out, 0xDF00 | (uint32_t)v); return 2; }
    if (mn[0] == 'b' && n == 1) {
        int c = -1;
        if (igual(mn, "b")) c = 14; else if (igual(mn, "bl")) c = 16;
        else for (int i = 0; i < 14; i++) if (igual(mn + 1, COND[i])) c = i;
        if (c < 0 || numero(o[0].s, sim, ctx, &v)) return -1;
        int32_t off = (int32_t)((uint32_t)v - (pc + 4));
        if ((off & 1) && err) *err = "el salto no va a una instruccion Thumb (par)";
        if (c == 16) {
            if ((off < -(1 << 22) || off >= (1 << 22)) && err) *err = "el salto no llega";
            pon16(out, 0xF000 | (((uint32_t)off >> 12) & 0x7FF)); pon16(out + 2, 0xF800 | (((uint32_t)off >> 1) & 0x7FF)); return 4;
        }
        if (c == 14) { if ((off < -2048 || off > 2046) && err) *err = "el salto no llega"; pon16(out, 0xE000 | (((uint32_t)off >> 1) & 0x7FF)); return 2; }
        if ((off < -256 || off > 254) && err) *err = "el salto no llega";
        pon16(out, 0xD000 | (uint32_t)c << 8 | (((uint32_t)off >> 1) & 0xFF)); return 2;
    }
    return -1;
}

int arm_ensambla(const char *lin, uint32_t pc, int modo, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err)
{
    if (err) *err = 0;
    const char *p = lin; while (*p == ' ' || *p == '\t') p++;
    char mn[16]; int i = 0;
    while (i < 15 && *p && *p != ' ' && *p != '\t') mn[i++] = mi(*p++);
    mn[i] = 0;
    if (!i || (*p && *p != ' ' && *p != '\t')) return 0;
    struct op o[6]; int n = trocea(p, o, 6);
    if (n < 0) return 0;
    if (modo) { int k = th_ensambla(mn, o, n, pc, sim, ctx, out, err); return k > 0 ? k : 0; }
    uint32_t w; if (a32_ensambla(mn, o, n, pc, sim, ctx, &w, err)) return 0;
    pon32(out, w);
    return 4;
}
