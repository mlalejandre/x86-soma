/* SOMA_734_DECONSTRUCTOR_MD: desensamblador y ensamblador del Motorola 68000 (la Mega Drive), con ida y vuelta exacta.
 * La sintaxis dice todo lo que decide la codificacion, para que el texto vuelva a dar los mismos bytes:
 *   - el tamano siempre (.b .w .l) donde la instruccion lo tiene; los saltos, .s (8 bits) o .w (16 bits);
 *   - direcciones absolutas con su tamano: ($1234).w y ($00FF0000).l; relativas al PC con la direccion de destino: L_000200(pc);
 *   - las formas "rapidas" y las de inmediato son otra palabra: addq/addi/add #, moveq/move, cmpi/cmp #, movea, adda...
 * Lo que no se pueda escribir asi (palabras ilegales, inmediatos de byte con basura arriba...) lo deja el desensamblador como dc.w:
 * deco_md comprueba cada instruccion (texto -> bytes) antes de usarla. */
#include "deco.h"
#include "deco_int.h"

static const char *const CC[16] = { "t", "f", "hi", "ls", "cc", "cs", "ne", "eq", "vc", "vs", "pl", "mi", "ge", "lt", "gt", "le" };
static const char SZ[3] = { 'b', 'w', 'l' };

/* ================================================================ desensamblador */
struct dis { const uint8_t *b; uint32_t n, pos, pc; struct tx *o; int mal;
             const char *(*et)(void *, uint32_t); void *ctx; uint32_t destino; };
static uint32_t w16(struct dis *d) { if (d->pos + 2 > d->n) { d->mal = 1; return 0; } uint32_t v = (uint32_t)d->b[d->pos] << 8 | d->b[d->pos + 1]; d->pos += 2; return v; }
static uint32_t w32(struct dis *d) { uint32_t a = w16(d); return a << 16 | w16(d); }
static void hexs(struct tx *t, int32_t v) { if (v < 0) { tx_c(t, '-'); v = -v; } tx_c(t, '$'); tx_hex(t, (uint32_t)v, (uint32_t)v > 0xFFFF ? 8 : (uint32_t)v > 0xFF ? 4 : 2); }
static void dir_o_etiqueta(struct dis *d, uint32_t a)
{
    const char *e = d->et ? d->et(d->ctx, a) : 0;
    if (e) tx_pon(d->o, e); else { tx_c(d->o, '$'); tx_hex(d->o, a, 6); }
}
static void idx(struct dis *d, uint32_t ext)
{
    tx_c(d->o, ext & 0x8000 ? 'a' : 'd'); tx_c(d->o, (char)('0' + ((ext >> 12) & 7))); tx_pon(d->o, ext & 0x800 ? ".l" : ".w");
}
/* modo y registro -> texto. tam: 0 b, 1 w, 2 l (para #inmediato). 0 bien */
static int ea(struct dis *d, int modo, int reg, int tam)
{
    struct tx *o = d->o;
    switch (modo) {
    case 0: tx_c(o, 'd'); tx_c(o, (char)('0' + reg)); return 0;
    case 1: tx_c(o, 'a'); tx_c(o, (char)('0' + reg)); return 0;
    case 2: tx_pon(o, "(a"); tx_c(o, (char)('0' + reg)); tx_c(o, ')'); return 0;
    case 3: tx_pon(o, "(a"); tx_c(o, (char)('0' + reg)); tx_pon(o, ")+"); return 0;
    case 4: tx_pon(o, "-(a"); tx_c(o, (char)('0' + reg)); tx_c(o, ')'); return 0;
    case 5: { int16_t v = (int16_t)w16(d); hexs(o, v); tx_pon(o, "(a"); tx_c(o, (char)('0' + reg)); tx_c(o, ')'); return 0; }
    case 6: { uint32_t e = w16(d); if (e & 0x0700) { d->mal = 1; return -1; } hexs(o, (int8_t)(e & 0xFF)); tx_pon(o, "(a"); tx_c(o, (char)('0' + reg)); tx_c(o, ','); idx(d, e); tx_c(o, ')'); return 0; }
    case 7:
        switch (reg) {
        /* SOMA_1433_DECO_CORTOS: una direccion corta de los primeros 32 KB esta en la ROM: tambien es un destino, y lleva su etiqueta */
        case 0: { uint32_t v = w16(d); const char *e = v < 0x8000u && d->et ? d->et(d->ctx, v) : 0; tx_c(o, '('); if (e) tx_pon(o, e); else { tx_c(o, '$'); tx_hex(o, v, 4); } tx_pon(o, ").w"); if (v < 0x8000u && d->destino == 0xFFFFFFFFu) d->destino = v; return 0; }
        case 1: { uint32_t v = w32(d); tx_c(o, '('); const char *e = d->et ? d->et(d->ctx, v) : 0; if (e) tx_pon(o, e); else { tx_c(o, '$'); tx_hex(o, v, 8); } tx_pon(o, ").l"); if (d->destino == 0xFFFFFFFFu) d->destino = v; return 0; }
        case 2: { uint32_t base = d->pc + d->pos; int16_t v = (int16_t)w16(d); uint32_t a = (base + (uint32_t)(int32_t)v) & 0xFFFFFF; dir_o_etiqueta(d, a); tx_pon(o, "(pc)"); if (d->destino == 0xFFFFFFFFu) d->destino = a; return 0; }
        case 3: { uint32_t base = d->pc + d->pos; uint32_t e = w16(d); if (e & 0x0700) { d->mal = 1; return -1; } uint32_t a = (base + (uint32_t)(int32_t)(int8_t)(e & 0xFF)) & 0xFFFFFF; dir_o_etiqueta(d, a); tx_pon(o, "(pc,"); idx(d, e); tx_c(o, ')'); return 0; }
        case 4: { uint32_t v = tam == 2 ? w32(d) : w16(d); if (tam == 0 && (v & 0xFF00)) { d->mal = 1; return -1; }
                  tx_pon(o, "#$"); tx_hex(o, v, tam == 0 ? 2 : tam == 1 ? 4 : 8); return 0; }
        }
    }
    d->mal = 1; return -1;
}
/* clases de modos: D datos, M memoria, C control, A alterable */
static int ea_ok(int modo, int reg, const char *cl)
{
    int dn = modo == 0, an = modo == 1, imm = modo == 7 && reg == 4, pcr = modo == 7 && (reg == 2 || reg == 3), inval = modo == 7 && reg > 4;
    if (inval) return 0;
    for (const char *c = cl; *c; c++) switch (*c) {
        case 'd': if (an) return 0; break;                                   /* de datos */
        case 'm': if (dn || an) return 0; break;                             /* de memoria */
        case 'c': if (dn || an || modo == 3 || modo == 4 || imm) return 0; break;   /* de control */
        case 'a': if (imm || pcr) return 0; break;                           /* alterable */
        case 'n': if (an) return 0; break;
    }
    return 1;
}
static void mn(struct dis *d, const char *m, int tam) { tx_pon(d->o, m); if (tam >= 0) { tx_c(d->o, '.'); tx_c(d->o, SZ[tam]); } tx_c(d->o, ' '); }
static void lista(struct dis *d, uint32_t mask, int predec)
{
    int primero = 1;
    for (int g = 0; g < 2; g++) {
        for (int i = 0; i < 8; ) {
            int bit = g * 8 + i; int on = (mask >> (predec ? 15 - bit : bit)) & 1;
            if (!on) { i++; continue; }
            int j = i; while (j + 1 < 8 && ((mask >> (predec ? 15 - (g * 8 + j + 1) : g * 8 + j + 1)) & 1)) j++;
            if (!primero) tx_c(d->o, '/');
            tx_c(d->o, g ? 'a' : 'd'); tx_c(d->o, (char)('0' + i));
            if (j > i) { tx_c(d->o, '-'); tx_c(d->o, g ? 'a' : 'd'); tx_c(d->o, (char)('0' + j)); }
            primero = 0; i = j + 1;
        }
    }
}
static int tam2(uint32_t s) { return s == 0 ? 0 : s == 1 ? 1 : s == 2 ? 2 : -1; }
static void rama(struct dis *d, const char *m, uint32_t op)
{
    uint32_t base = d->pc + 2; int8_t d8 = (int8_t)(op & 0xFF); uint32_t a;
    if (d8 == 0) { int16_t v = (int16_t)w16(d); a = (base + (uint32_t)(int32_t)v) & 0xFFFFFF; tx_pon(d->o, m); tx_pon(d->o, ".w "); }
    else { a = (base + (uint32_t)(int32_t)d8) & 0xFFFFFF; tx_pon(d->o, m); tx_pon(d->o, ".s "); }
    d->destino = a; dir_o_etiqueta(d, a);
}
static int dis1(struct dis *d)
{
    uint32_t op = w16(d); if (d->mal) return -1;
    int mo = (op >> 3) & 7, re = op & 7, rx = (op >> 9) & 7, s = (op >> 6) & 3;
    switch (op >> 12) {
    case 0x0:
        if (op == 0x003C) { tx_pon(d->o, "ori.b "); ea(d, 7, 4, 0); tx_pon(d->o, ",ccr"); return 0; }
        if (op == 0x007C) { tx_pon(d->o, "ori.w "); ea(d, 7, 4, 1); tx_pon(d->o, ",sr"); return 0; }
        if (op == 0x023C) { tx_pon(d->o, "andi.b "); ea(d, 7, 4, 0); tx_pon(d->o, ",ccr"); return 0; }
        if (op == 0x027C) { tx_pon(d->o, "andi.w "); ea(d, 7, 4, 1); tx_pon(d->o, ",sr"); return 0; }
        if (op == 0x0A3C) { tx_pon(d->o, "eori.b "); ea(d, 7, 4, 0); tx_pon(d->o, ",ccr"); return 0; }
        if (op == 0x0A7C) { tx_pon(d->o, "eori.w "); ea(d, 7, 4, 1); tx_pon(d->o, ",sr"); return 0; }
        if ((op & 0x0138) == 0x0108) {                                    /* movep */
            int t = (op >> 6) & 3; tx_pon(d->o, t & 1 ? "movep.l " : "movep.w ");
            if (t < 2) { ea(d, 5, re, 1); tx_c(d->o, ','); ea(d, 0, rx, 1); } else { ea(d, 0, rx, 1); tx_c(d->o, ','); ea(d, 5, re, 1); }
            return 0;
        }
        if (op & 0x0100) {                                               /* btst/bchg/bclr/bset dinamico */
            static const char *const B[4] = { "btst", "bchg", "bclr", "bset" };
            if (!ea_ok(mo, re, s == 0 ? "d" : "da")) return -1;
            tx_pon(d->o, B[s]); tx_pon(d->o, mo == 0 ? ".l " : ".b "); ea(d, 0, rx, 1); tx_c(d->o, ','); return ea(d, mo, re, 0);
        }
        if ((op & 0x0F00) == 0x0800) {                                   /* estatico */
            static const char *const B[4] = { "btst", "bchg", "bclr", "bset" };
            if (!ea_ok(mo, re, s == 0 ? "d" : "da") || (mo == 7 && re == 4)) return -1;
            uint32_t n = w16(d); if (n & 0xFF00) return -1;
            tx_pon(d->o, B[s]); tx_pon(d->o, mo == 0 ? ".l #$" : ".b #$"); tx_hex(d->o, n, 2); tx_c(d->o, ','); return ea(d, mo, re, 0);
        }
        {   static const char *const I[8] = { "ori", "andi", "subi", "addi", 0, "eori", "cmpi", 0 };
            const char *m = I[(op >> 9) & 7]; int t = tam2((uint32_t)s);
            if (!m || t < 0 || !ea_ok(mo, re, "da")) return -1;
            mn(d, m, t); ea(d, 7, 4, t); tx_c(d->o, ','); return ea(d, mo, re, t);
        }
    case 0x1: case 0x2: case 0x3: {
        int t = (op >> 12) == 1 ? 0 : (op >> 12) == 3 ? 1 : 2;
        int dm = (op >> 6) & 7, dr = rx;
        if (!ea_ok(mo, re, t == 0 ? "n" : "")) return -1;
        if (dm == 1) { if (t == 0) return -1; mn(d, "movea", t); ea(d, mo, re, t); tx_c(d->o, ','); return ea(d, 1, dr, t); }
        if (!ea_ok(dm, dr, "da")) return -1;
        mn(d, "move", t); ea(d, mo, re, t); tx_c(d->o, ','); return ea(d, dm, dr, t);
    }
    case 0x4:
        if ((op & 0x01C0) == 0x01C0) { if (!ea_ok(mo, re, "c")) return -1; mn(d, "lea", -1); ea(d, mo, re, 2); tx_c(d->o, ','); return ea(d, 1, rx, 2); }
        if ((op & 0x01C0) == 0x0180) { if (!ea_ok(mo, re, "d")) return -1; mn(d, "chk", 1); ea(d, mo, re, 1); tx_c(d->o, ','); return ea(d, 0, rx, 1); }
        if ((op & 0x0100)) return -1;
        switch ((op >> 8) & 0xF) {
        case 0x0: if (s == 3) { if (!ea_ok(mo, re, "da")) return -1; tx_pon(d->o, "move.w sr,"); return ea(d, mo, re, 1); }
                  if (!ea_ok(mo, re, "da")) return -1;
                  mn(d, "negx", s); return ea(d, mo, re, s);
        case 0x2: if (s == 3 || !ea_ok(mo, re, "da")) return -1; mn(d, "clr", s); return ea(d, mo, re, s);
        case 0x4: if (s == 3) { if (!ea_ok(mo, re, "d")) return -1; tx_pon(d->o, "move.w "); ea(d, mo, re, 1); tx_pon(d->o, ",ccr"); return 0; }
                  if (!ea_ok(mo, re, "da")) return -1;
                  mn(d, "neg", s); return ea(d, mo, re, s);
        case 0x6: if (s == 3) { if (!ea_ok(mo, re, "d")) return -1; tx_pon(d->o, "move.w "); ea(d, mo, re, 1); tx_pon(d->o, ",sr"); return 0; }
                  if (!ea_ok(mo, re, "da")) return -1;
                  mn(d, "not", s); return ea(d, mo, re, s);
        case 0x8:
            if (s == 0) { if (!ea_ok(mo, re, "da")) return -1; mn(d, "nbcd", -1); return ea(d, mo, re, 0); }
            if (s == 1) { if (mo == 0) { mn(d, "swap", -1); return ea(d, 0, re, 1); } if (!ea_ok(mo, re, "c")) return -1; mn(d, "pea", -1); return ea(d, mo, re, 2); }
            if (mo == 0) { mn(d, s == 2 ? "ext.w" : "ext.l", -1); return ea(d, 0, re, 1); }
            /* movem registros -> memoria */
            if (!(ea_ok(mo, re, "ca") || mo == 4)) return -1;
            { uint32_t mask = w16(d); mn(d, "movem", s == 2 ? 1 : 2); lista(d, mask, mo == 4); tx_c(d->o, ','); return ea(d, mo, re, 1); }
        case 0xA:
            if (op == 0x4AFC) { tx_pon(d->o, "illegal"); return 0; }
            if (s == 3) { if (!ea_ok(mo, re, "da")) return -1; mn(d, "tas", -1); return ea(d, mo, re, 0); }
            if (!ea_ok(mo, re, "da")) return -1;
            mn(d, "tst", s); return ea(d, mo, re, s);
        case 0xC:
            if (s < 2 || !(ea_ok(mo, re, "c") || mo == 3)) return -1;
            { uint32_t mask = w16(d); mn(d, "movem", s == 2 ? 1 : 2); ea(d, mo, re, 1); tx_c(d->o, ','); lista(d, mask, 0); return 0; }
        case 0xE:
            if ((op & 0xFFF0) == 0x4E40) { tx_pon(d->o, "trap #$"); tx_hex(d->o, op & 15, 1); return 0; }
            if ((op & 0xFFF8) == 0x4E50) { tx_pon(d->o, "link a"); tx_c(d->o, (char)('0' + re)); tx_pon(d->o, ",#"); hexs(d->o, (int16_t)w16(d)); return 0; }
            if ((op & 0xFFF8) == 0x4E58) { tx_pon(d->o, "unlk a"); tx_c(d->o, (char)('0' + re)); return 0; }
            if ((op & 0xFFF8) == 0x4E60) { tx_pon(d->o, "move.l a"); tx_c(d->o, (char)('0' + re)); tx_pon(d->o, ",usp"); return 0; }
            if ((op & 0xFFF8) == 0x4E68) { tx_pon(d->o, "move.l usp,a"); tx_c(d->o, (char)('0' + re)); return 0; }
            switch (op) {
            case 0x4E70: tx_pon(d->o, "reset"); return 0;
            case 0x4E71: tx_pon(d->o, "nop"); return 0;
            case 0x4E72: tx_pon(d->o, "stop #$"); tx_hex(d->o, w16(d), 4); return 0;
            case 0x4E73: tx_pon(d->o, "rte"); return 0;
            case 0x4E75: tx_pon(d->o, "rts"); return 0;
            case 0x4E76: tx_pon(d->o, "trapv"); return 0;
            case 0x4E77: tx_pon(d->o, "rtr"); return 0;
            }
            if (s == 2) { if (!ea_ok(mo, re, "c")) return -1; mn(d, "jsr", -1); return ea(d, mo, re, 2); }
            if (s == 3) { if (!ea_ok(mo, re, "c")) return -1; mn(d, "jmp", -1); return ea(d, mo, re, 2); }
            return -1;
        }
        return -1;
    case 0x5:
        if (s == 3) {
            if (mo == 1) { mn(d, "db", -1); d->o->n--; tx_pon(d->o, CC[(op >> 8) & 15]); tx_c(d->o, ' '); ea(d, 0, re, 1); tx_c(d->o, ',');
                           uint32_t base = d->pc + 2; int16_t v = (int16_t)w16(d); uint32_t a = (base + (uint32_t)(int32_t)v) & 0xFFFFFF; d->destino = a; dir_o_etiqueta(d, a); return 0; }
            if (!ea_ok(mo, re, "da")) return -1;
            tx_c(d->o, 's'); tx_pon(d->o, CC[(op >> 8) & 15]); tx_c(d->o, ' '); return ea(d, mo, re, 0);
        }
        if (!ea_ok(mo, re, "a") || (mo == 1 && s == 0)) return -1;
        mn(d, op & 0x100 ? "subq" : "addq", s); tx_pon(d->o, "#"); tx_c(d->o, (char)('0' + (rx ? rx : 8))); tx_c(d->o, ','); return ea(d, mo, re, s);
    case 0x6: {
        int c = (op >> 8) & 15;
        if (c == 0) rama(d, "bra", op); else if (c == 1) rama(d, "bsr", op); else { char m[4] = { 'b', 0, 0, 0 }; m[1] = CC[c][0]; m[2] = CC[c][1]; rama(d, m, op); }
        return 0;
    }
    case 0x7: if (op & 0x100) return -1; tx_pon(d->o, "moveq #"); hexs(d->o, (int8_t)(op & 0xFF)); tx_pon(d->o, ",d"); tx_c(d->o, (char)('0' + rx)); return 0;
    case 0x8: case 0xC: {
        int esor = (op >> 12) == 8;
        if (s == 3) { if (!ea_ok(mo, re, "d")) return -1; mn(d, esor ? (op & 0x100 ? "divs" : "divu") : (op & 0x100 ? "muls" : "mulu"), 1); ea(d, mo, re, 1); tx_c(d->o, ','); return ea(d, 0, rx, 1); }
        if ((op & 0x1F0) == 0x100) { mn(d, esor ? "sbcd" : "abcd", -1); if (op & 8) { ea(d, 4, re, 0); tx_c(d->o, ','); return ea(d, 4, rx, 0); } ea(d, 0, re, 0); tx_c(d->o, ','); return ea(d, 0, rx, 0); }
        if (!esor && (op & 0x130) == 0x100) {                            /* exg */
            int t = (op >> 3) & 0x1F;
            if (t == 0x08) { mn(d, "exg", -1); ea(d, 0, rx, 2); tx_c(d->o, ','); return ea(d, 0, re, 2); }
            if (t == 0x09) { mn(d, "exg", -1); ea(d, 1, rx, 2); tx_c(d->o, ','); return ea(d, 1, re, 2); }
            if (t == 0x11) { mn(d, "exg", -1); ea(d, 0, rx, 2); tx_c(d->o, ','); return ea(d, 1, re, 2); }
            return -1;
        }
        if (op & 0x100) { if (!ea_ok(mo, re, "ma")) return -1; mn(d, esor ? "or" : "and", s); ea(d, 0, rx, s); tx_c(d->o, ','); return ea(d, mo, re, s); }
        if (!ea_ok(mo, re, "d")) return -1;
        mn(d, esor ? "or" : "and", s); ea(d, mo, re, s); tx_c(d->o, ','); return ea(d, 0, rx, s);
    }
    case 0x9: case 0xD: {
        const char *m = (op >> 12) == 9 ? "sub" : "add";
        if (s == 3) { int t = op & 0x100 ? 2 : 1; char mm[6]; dcp(mm, m, sizeof mm); mm[3] = 'a'; mm[4] = 0; mn(d, mm, t); ea(d, mo, re, t); tx_c(d->o, ','); return ea(d, 1, rx, t); }
        if ((op & 0x130) == 0x100) { char mm[6]; dcp(mm, m, sizeof mm); mm[3] = 'x'; mm[4] = 0; mn(d, mm, s); if (op & 8) { ea(d, 4, re, s); tx_c(d->o, ','); return ea(d, 4, rx, s); } ea(d, 0, re, s); tx_c(d->o, ','); return ea(d, 0, rx, s); }
        if (op & 0x100) { if (!ea_ok(mo, re, "ma")) return -1; mn(d, m, s); ea(d, 0, rx, s); tx_c(d->o, ','); return ea(d, mo, re, s); }
        if (mo == 1 && s == 0) return -1;
        if (!ea_ok(mo, re, "")) return -1;
        mn(d, m, s); ea(d, mo, re, s); tx_c(d->o, ','); return ea(d, 0, rx, s);
    }
    case 0xB:
        if (s == 3) { int t = op & 0x100 ? 2 : 1; mn(d, "cmpa", t); ea(d, mo, re, t); tx_c(d->o, ','); return ea(d, 1, rx, t); }
        if (op & 0x100) {
            if (mo == 1) { mn(d, "cmpm", s); ea(d, 3, re, s); tx_c(d->o, ','); return ea(d, 3, rx, s); }
            if (!ea_ok(mo, re, "da")) return -1;
            mn(d, "eor", s); ea(d, 0, rx, s); tx_c(d->o, ','); return ea(d, mo, re, s);
        }
        if ((mo == 1 && s == 0) || !ea_ok(mo, re, "")) return -1;
        mn(d, "cmp", s); ea(d, mo, re, s); tx_c(d->o, ','); return ea(d, 0, rx, s);
    case 0xE: {
        static const char *const T[4] = { "as", "ls", "rox", "ro" };
        if (s == 3) {
            if (op & 0x0800) return -1;
            if (!ea_ok(mo, re, "ma")) return -1;
            tx_pon(d->o, T[(op >> 9) & 3]); tx_pon(d->o, op & 0x100 ? "l.w " : "r.w "); return ea(d, mo, re, 1);
        }
        tx_pon(d->o, T[(op >> 3) & 3]); tx_c(d->o, op & 0x100 ? 'l' : 'r'); tx_c(d->o, '.'); tx_c(d->o, SZ[s]); tx_c(d->o, ' ');
        if (op & 0x20) { ea(d, 0, rx, 1); } else { tx_c(d->o, '#'); tx_c(d->o, (char)('0' + (rx ? rx : 8))); }
        tx_c(d->o, ','); return ea(d, 0, re, s);
    }
    }
    return -1;
}
/* una instruccion en b (n bytes disponibles) en la direccion pc. Bytes que ocupa (0 = no es una instruccion valida).
 * etiqueta(ctx, dir): el nombre de una direccion (o 0: se escribe el numero). *destino: a donde salta o apunta (0xFFFFFFFF = nada) */
int m68_dis(const uint8_t *b, uint32_t n, uint32_t pc, char *o, uint32_t cap, const char *(*etiqueta)(void *, uint32_t), void *ctx, uint32_t *destino)
{
    struct tx t; dzero(&t, sizeof t);
    struct dis d; dzero(&d, sizeof d); d.b = b; d.n = n; d.pc = pc; d.o = &t; d.et = etiqueta; d.ctx = ctx; d.destino = 0xFFFFFFFFu;
    int r = dis1(&d);
    int len = r == 0 && !d.mal && !t.err ? (int)d.pos : 0;
    if (len && t.n + 1 > cap) len = 0;
    if (len) { dmov(o, t.d, t.n); o[t.n] = 0; }
    else if (cap) o[0] = 0;
    if (destino) *destino = len ? d.destino : 0xFFFFFFFFu;
    tx_libera(&t);
    return len;
}

/* ================================================================ ensamblador */
enum { O_D = 0, O_A, O_IND, O_POS, O_PRE, O_D16, O_IDX, O_ABSW, O_ABSL, O_PC16, O_PCIDX, O_IMM, O_SR, O_CCR, O_USP, O_LISTA, O_EXPR, O_NADA };
struct op { int k, r; int32_t v; int xr, xa, xl; uint32_t lista; };
static int mi(char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static const char *sp(const char *s) { while (*s == ' ' || *s == '\t') s++; return s; }
static int pre(const char *s, const char *p) { while (*p) { if (mi(*s) != *p) return 0; s++; p++; } return 1; }
static int esreg(const char *s, int *tipo, int *n)                     /* d0-d7 a0-a7 sp */
{
    if (pre(s, "sp") && !((s[2] >= 'a' && s[2] <= 'z') || (s[2] >= '0' && s[2] <= '9') || s[2] == '_')) { *tipo = 1; *n = 7; return 2; }
    char c = (char)mi(*s);
    if ((c == 'd' || c == 'a') && s[1] >= '0' && s[1] <= '7' && !((s[2] >= 'a' && s[2] <= 'z') || (s[2] >= 'A' && s[2] <= 'Z') || (s[2] >= '0' && s[2] <= '9') || s[2] == '_')) { *tipo = c == 'a'; *n = s[1] - '0'; return 2; }
    return 0;
}
struct actx { int (*sim)(void *, const char *, int32_t *); void *ctx; };
static int expr(const char **p, struct actx *a, int32_t *v)
{
    int sr = 0; if (deco_expr(p, a->sim, a->ctx, v, &sr)) return -1;
    return 0;
}
static int parse_lista(const char *s, uint32_t *mask)
{
    *mask = 0; s = sp(s);
    if (!*s) return -1;
    for (;;) {
        int t, n, k = esreg(s, &t, &n); if (!k) return -1;
        s += k; int a = t * 8 + n, b = a;
        if (*s == '-') { int t2, n2, k2 = esreg(s + 1, &t2, &n2); if (!k2 || t2 != t || n2 < n) return -1; s += 1 + k2; b = t2 * 8 + n2; }
        for (int i = a; i <= b; i++) *mask |= 1u << i;
        s = sp(s); if (*s == '/') { s = sp(s + 1); continue; }
        return *s ? -1 : 0;
    }
}
/* un operando (s sin espacios a los lados) */
static int operando(const char *s, struct op *o, struct actx *a)
{
    dzero(o, sizeof *o); o->k = O_NADA;
    int t, n, k = esreg(s, &t, &n);
    if (k && !s[k]) { o->k = t ? O_A : O_D; o->r = n; return 0; }
    if (pre(s, "sr") && !s[2]) { o->k = O_SR; return 0; }
    if (pre(s, "ccr") && !s[3]) { o->k = O_CCR; return 0; }
    if (pre(s, "usp") && !s[3]) { o->k = O_USP; return 0; }
    if (k && (s[k] == '/' || s[k] == '-')) { if (parse_lista(s, &o->lista)) return -1; o->k = O_LISTA; return 0; }
    if (*s == '#') { const char *p = s + 1; if (expr(&p, a, &o->v)) return -1; if (*sp(p)) return -1; o->k = O_IMM; return 0; }
    if (*s == '-' && s[1] == '(') { int t2, n2; if (!esreg(s + 2, &t2, &n2) || !t2 || s[4] != ')' || s[5]) return -1; o->k = O_PRE; o->r = n2; return 0; }
    if (*s == '(') {
        int t2, n2, k2 = esreg(s + 1, &t2, &n2);
        if (k2 && t2 && s[1 + k2] == ')') { if (!s[2 + k2]) { o->k = O_IND; o->r = n2; return 0; } if (s[2 + k2] == '+' && !s[3 + k2]) { o->k = O_POS; o->r = n2; return 0; } return -1; }
        /* (expr).w / (expr).l */
        const char *p = s + 1; if (expr(&p, a, &o->v)) return -1;
        p = sp(p); if (*p != ')') return -1; p++;
        if (pre(p, ".w") && !p[2]) { o->k = O_ABSW; o->xa = s[1] == '_' || (mi(s[1]) >= 'a' && mi(s[1]) <= 'z'); return 0; }   /* xa: con un nombre (SOMA_1433) */
        if (pre(p, ".l") && !p[2]) { o->k = O_ABSL; return 0; }
        return -1;
    }
    /* desplazamiento(...), o una direccion sola (el destino de un salto) */
    const char *p = s; if (expr(&p, a, &o->v)) return -1;
    p = sp(p); if (!*p) { o->k = O_EXPR; return 0; }
    if (*p != '(') return -1;
    p++;
    if (pre(p, "pc")) {
        p += 2;
        if (*p == ')' && !p[1]) { o->k = O_PC16; return 0; }
        if (*p != ',') return -1;
        int t3, n3, k3 = esreg(p + 1, &t3, &n3); if (!k3) return -1; p += 1 + k3;
        if (pre(p, ".w")) { o->xl = 0; p += 2; } else if (pre(p, ".l")) { o->xl = 1; p += 2; } else return -1;
        if (*p != ')' || p[1]) return -1;
        o->k = O_PCIDX; o->xa = t3; o->xr = n3; return 0;
    }
    int t2, n2, k2 = esreg(p, &t2, &n2); if (!k2 || !t2) return -1; p += k2; o->r = n2;
    if (*p == ')' && !p[1]) { o->k = O_D16; return 0; }
    if (*p != ',') return -1;
    int t3, n3, k3 = esreg(p + 1, &t3, &n3); if (!k3) return -1; p += 1 + k3;
    if (pre(p, ".w")) { o->xl = 0; p += 2; } else if (pre(p, ".l")) { o->xl = 1; p += 2; } else return -1;
    if (*p != ')' || p[1]) return -1;
    o->k = O_IDX; o->xa = t3; o->xr = n3; return 0;
}
struct sal { uint8_t b[22]; int n; const char *err; uint32_t pc; };
static int32_t dif24(int32_t destino, uint32_t base) { return (int32_t)(((uint32_t)destino - base) << 8) >> 8; }   /* el bus tiene 24 bits */
static void ow(struct sal *s, uint32_t v) { if (s->n + 2 <= (int)sizeof s->b) { s->b[s->n] = (uint8_t)(v >> 8); s->b[s->n + 1] = (uint8_t)v; } s->n += 2; }
/* modo/registro y extension de un operando de memoria. tam para #. -1 si no es un modo EA */
static int ea_cod(const struct op *o, int tam, int *modo, int *reg)
{
    switch (o->k) {
    case O_D: *modo = 0; *reg = o->r; return 0; case O_A: *modo = 1; *reg = o->r; return 0;
    case O_IND: *modo = 2; *reg = o->r; return 0; case O_POS: *modo = 3; *reg = o->r; return 0; case O_PRE: *modo = 4; *reg = o->r; return 0;
    case O_D16: *modo = 5; *reg = o->r; return 0; case O_IDX: *modo = 6; *reg = o->r; return 0;
    case O_ABSW: *modo = 7; *reg = 0; return 0; case O_ABSL: *modo = 7; *reg = 1; return 0;
    case O_PC16: *modo = 7; *reg = 2; return 0; case O_PCIDX: *modo = 7; *reg = 3; return 0; case O_IMM: *modo = 7; *reg = 4; return 0;
    }
    (void)tam; return -1;
}
/* las palabras de extension de un operando, en la posicion actual */
static void ea_ext(struct sal *s, const struct op *o, int tam)
{
    switch (o->k) {
    case O_D16: if (o->v < -32768 || o->v > 32767) s->err = "desplazamiento fuera de rango"; ow(s, (uint32_t)o->v & 0xFFFF); break;
    case O_IDX: if (o->v < -128 || o->v > 127) s->err = "desplazamiento fuera de rango"; ow(s, (uint32_t)(o->xa << 15 | o->xr << 12 | o->xl << 11) | ((uint32_t)o->v & 0xFF)); break;
    case O_ABSW: if (o->xa && o->v > 0x7FFF) s->err = "direccion demasiado lejos para .w: pon .l"; ow(s, (uint32_t)o->v & 0xFFFF); break;
    case O_ABSL: ow(s, (uint32_t)o->v >> 16); ow(s, (uint32_t)o->v & 0xFFFF); break;
    case O_PC16: { int32_t dsp = dif24(o->v, s->pc + (uint32_t)s->n); if (dsp < -32768 || dsp > 32767) s->err = "destino demasiado lejos"; ow(s, (uint32_t)dsp & 0xFFFF); break; }
    case O_PCIDX: { int32_t dsp = dif24(o->v, s->pc + (uint32_t)s->n); if (dsp < -128 || dsp > 127) s->err = "destino demasiado lejos"; ow(s, (uint32_t)(o->xa << 15 | o->xr << 12 | o->xl << 11) | ((uint32_t)dsp & 0xFF)); break; }
    case O_IMM: if (tam == 2) { ow(s, (uint32_t)o->v >> 16); ow(s, (uint32_t)o->v & 0xFFFF); } else if (tam == 1) ow(s, (uint32_t)o->v & 0xFFFF); else ow(s, (uint32_t)o->v & 0xFF); break;
    }
}
static int cond(const char *c) { for (int i = 0; i < 16; i++) { uint32_t k = dl(CC[i]); if (pre(c, CC[i]) && !c[k]) return i; } if (pre(c, "ra") && !c[2]) return 0; return -1; }
static int memo(const char *m, const char *p) { return pre(m, p) && !m[dl(p)]; }
/* ensambla una linea. Bytes que ocupa (0 = no se entiende) */
int m68_ensambla(const char *lin, uint32_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err)
{
    struct actx ac = { sim, ctx };
    struct sal S; dzero(&S, sizeof S); S.pc = pc;
    char m[16]; uint32_t k = 0; const char *p = sp(lin);
    while (*p && *p != ' ' && *p != '\t' && *p != '.' && k + 1 < sizeof m) m[k++] = (char)mi(*p++);
    m[k] = 0;
    int tam = -1, corto = -1;
    if (*p == '.') { char c = (char)mi(p[1]); if (c == 'b') tam = 0; else if (c == 'w') tam = 1; else if (c == 'l') tam = 2; else if (c == 's') corto = 1; else return 0; p += 2; }
    if (tam == 1 && m[0] == 'b' && cond(m + 1) >= 0) corto = 0;            /* bxx.w */
    if (tam == 1 && memo(m, "bsr")) corto = 0;
    /* los operandos (separados por comas fuera de parentesis) */
    struct op o[3]; int no = 0; char t[3][160];
    p = sp(p);
    if (memo(m, "ext") && tam < 0) return 0;
    while (*p && no < 3) {
        uint32_t q = 0; int par = 0;
        while (*p && (par || *p != ',') && q + 1 < sizeof t[0]) { if (*p == '(') par++; else if (*p == ')') par--; if (*p != ' ' && *p != '\t') t[no][q++] = *p; p++; }
        t[no][q] = 0; if (*p == ',') p++;
        no++; p = sp(p);
    }
    if (*p) return 0;
    for (int i = 0; i < no; i++) if (operando(t[i], &o[i], &ac)) return 0;
    int md, rg, md2, rg2;

#define EA1(x) (ea_cod(&o[x], tam, &md, &rg) == 0)
    /* sin operandos */
    static const struct { const char *m; uint16_t c; } SOLOS[] = { { "reset", 0x4E70 }, { "nop", 0x4E71 }, { "rte", 0x4E73 }, { "rts", 0x4E75 }, { "trapv", 0x4E76 }, { "rtr", 0x4E77 }, { "illegal", 0x4AFC } };
    for (unsigned i = 0; i < sizeof SOLOS / sizeof SOLOS[0]; i++) if (memo(m, SOLOS[i].m)) { if (no || tam >= 0) return 0; ow(&S, SOLOS[i].c); goto fin; }
    if (memo(m, "stop") && no == 1 && o[0].k == O_IMM) { ow(&S, 0x4E72); ow(&S, (uint32_t)o[0].v & 0xFFFF); goto fin; }
    if (memo(m, "trap") && no == 1 && o[0].k == O_IMM && o[0].v >= 0 && o[0].v < 16) { ow(&S, 0x4E40u | (uint32_t)o[0].v); goto fin; }
    if (memo(m, "link") && no == 2 && o[0].k == O_A && o[1].k == O_IMM) { ow(&S, 0x4E50u | (uint32_t)o[0].r); ow(&S, (uint32_t)o[1].v & 0xFFFF); goto fin; }
    if (memo(m, "unlk") && no == 1 && o[0].k == O_A) { ow(&S, 0x4E58u | (uint32_t)o[0].r); goto fin; }
    if (memo(m, "swap") && no == 1 && o[0].k == O_D) { ow(&S, 0x4840u | (uint32_t)o[0].r); goto fin; }
    if (memo(m, "ext") && no == 1 && o[0].k == O_D && tam > 0) { ow(&S, (tam == 1 ? 0x4880u : 0x48C0u) | (uint32_t)o[0].r); goto fin; }
    if (memo(m, "moveq") && no == 2 && o[0].k == O_IMM && o[1].k == O_D) { if (o[0].v < -128 || o[0].v > 255) S.err = "moveq: el valor no cabe"; ow(&S, 0x7000u | (uint32_t)o[1].r << 9 | ((uint32_t)o[0].v & 0xFF)); goto fin; }
    /* saltos */
    if (m[0] == 'b' && no == 1 && o[0].k == O_EXPR && (cond(m + 1) >= 0 || memo(m, "bsr")) && !memo(m, "bset") && !memo(m, "btst") && !memo(m, "bchg") && !memo(m, "bclr")) {
        int c = memo(m, "bsr") ? 1 : cond(m + 1); if (c == 1 && !memo(m, "bsr")) return 0;
        if (corto < 0) return 0;
        int32_t dsp = dif24(o[0].v, pc + 2);
        if (corto) { if (dsp < -128 || dsp > 127 || dsp == 0) S.err = "salto corto fuera de rango"; ow(&S, 0x6000u | (uint32_t)c << 8 | ((uint32_t)dsp & 0xFF)); }
        else { if (dsp < -32768 || dsp > 32767) S.err = "salto fuera de rango"; ow(&S, 0x6000u | (uint32_t)c << 8); ow(&S, (uint32_t)dsp & 0xFFFF); }
        goto fin;
    }
    if (m[0] == 'd' && m[1] == 'b' && cond(m + 2) >= 0 && no == 2 && o[0].k == O_D && o[1].k == O_EXPR) {
        int c = memo(m, "dbra") ? 1 : cond(m + 2);                        /* dbra = dbf */
        int32_t dsp = dif24(o[1].v, pc + 2); if (dsp < -32768 || dsp > 32767) S.err = "salto fuera de rango";
        ow(&S, 0x50C8u | (uint32_t)c << 8 | (uint32_t)o[0].r); ow(&S, (uint32_t)dsp & 0xFFFF); goto fin;
    }
    if (m[0] == 's' && cond(m + 1) >= 0 && no == 1 && tam < 0 && EA1(0)) { ow(&S, 0x50C0u | (uint32_t)cond(m + 1) << 8 | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[0], 0); goto fin; }
    /* move y sus variantes */
    if ((memo(m, "move") || memo(m, "movea")) && no == 2) {
        if (o[0].k == O_SR && tam == 1 && ea_cod(&o[1], 1, &md, &rg) == 0) { ow(&S, 0x40C0u | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[1], 1); goto fin; }
        if (o[1].k == O_CCR && tam == 1 && EA1(0)) { ow(&S, 0x44C0u | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[0], 1); goto fin; }
        if (o[1].k == O_SR && tam == 1 && EA1(0)) { ow(&S, 0x46C0u | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[0], 1); goto fin; }
        if (o[1].k == O_USP && o[0].k == O_A && tam == 2) { ow(&S, 0x4E60u | (uint32_t)o[0].r); goto fin; }
        if (o[0].k == O_USP && o[1].k == O_A && tam == 2) { ow(&S, 0x4E68u | (uint32_t)o[1].r); goto fin; }
        if (tam < 0 || ea_cod(&o[0], tam, &md, &rg) || ea_cod(&o[1], tam, &md2, &rg2)) return 0;
        if ((md2 == 1) != memo(m, "movea")) return 0;
        static const uint32_t MS[3] = { 0x1000, 0x3000, 0x2000 };
        ow(&S, MS[tam] | (uint32_t)(rg2 << 9 | md2 << 6 | md << 3 | rg)); ea_ext(&S, &o[0], tam); ea_ext(&S, &o[1], tam); goto fin;
    }
    if (memo(m, "movem") && no == 2 && tam > 0) {
        int alamem = o[0].k == O_LISTA || o[0].k == O_D || o[0].k == O_A;
        struct op *l = alamem ? &o[0] : &o[1], *e2 = alamem ? &o[1] : &o[0];
        uint32_t mask = l->k == O_LISTA ? l->lista : (uint32_t)1 << (l->k == O_A ? 8 + l->r : l->r);
        if (l->k != O_LISTA && l->k != O_D && l->k != O_A) return 0;
        if (ea_cod(e2, tam, &md, &rg)) return 0;
        if (alamem && md == 4) { uint32_t r = 0; for (int i = 0; i < 16; i++) if (mask >> i & 1) r |= 1u << (15 - i); mask = r; }
        ow(&S, (alamem ? 0x4880u : 0x4C80u) | (tam == 2 ? 0x40u : 0) | (uint32_t)(md << 3 | rg)); ow(&S, mask); ea_ext(&S, e2, tam); goto fin;
    }
    if (memo(m, "movep") && no == 2 && tam > 0) {
        if (o[0].k == O_D16 && o[1].k == O_D) { ow(&S, 0x0108u | (uint32_t)o[1].r << 9 | (tam == 2 ? 0x40u : 0) | (uint32_t)o[0].r); ow(&S, (uint32_t)o[0].v & 0xFFFF); goto fin; }
        if (o[0].k == O_D && o[1].k == O_D16) { ow(&S, 0x0188u | (uint32_t)o[0].r << 9 | (tam == 2 ? 0x40u : 0) | (uint32_t)o[1].r); ow(&S, (uint32_t)o[1].v & 0xFFFF); goto fin; }
        return 0;
    }
    /* inmediatos a ccr/sr y las de inmediato */
    {   static const char *const I[8] = { "ori", "andi", "subi", "addi", 0, "eori", "cmpi", 0 };
        for (int i = 0; i < 8; i++) if (I[i] && memo(m, I[i]) && no == 2 && o[0].k == O_IMM) {
            if (o[1].k == O_CCR) { if (tam != 0 || (i != 0 && i != 1 && i != 5)) return 0; ow(&S, (uint32_t)i << 9 | 0x3Cu); ow(&S, (uint32_t)o[0].v & 0xFF); goto fin; }
            if (o[1].k == O_SR) { if (tam != 1 || (i != 0 && i != 1 && i != 5)) return 0; ow(&S, (uint32_t)i << 9 | 0x7Cu); ow(&S, (uint32_t)o[0].v & 0xFFFF); goto fin; }
            if (tam < 0 || ea_cod(&o[1], tam, &md, &rg)) return 0;
            ow(&S, (uint32_t)i << 9 | (uint32_t)tam << 6 | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[0], tam); ea_ext(&S, &o[1], tam); goto fin;
        }
    }
    {   static const char *const B[4] = { "btst", "bchg", "bclr", "bset" };
        for (int i = 0; i < 4; i++) if (memo(m, B[i]) && no == 2) {
            if (ea_cod(&o[1], 0, &md, &rg)) return 0;
            if ((md == 0) != (tam == 2) || tam == 1) return 0;
            if (o[0].k == O_D) { ow(&S, 0x0100u | (uint32_t)o[0].r << 9 | (uint32_t)i << 6 | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[1], 0); goto fin; }
            if (o[0].k == O_IMM) { ow(&S, 0x0800u | (uint32_t)i << 6 | (uint32_t)(md << 3 | rg)); ow(&S, (uint32_t)o[0].v & 0xFF); ea_ext(&S, &o[1], 0); goto fin; }
            return 0;
        }
    }
    /* un operando de memoria */
    {   static const struct { const char *m; uint16_t c; int tamano; } U[] = {   /* tamano: 1 con .b/.w/.l (bits 6-7), 0 sin, 2 tas/nbcd */
            { "negx", 0x4000, 1 }, { "clr", 0x4200, 1 }, { "neg", 0x4400, 1 }, { "not", 0x4600, 1 }, { "tst", 0x4A00, 1 },
            { "nbcd", 0x4800, 0 }, { "pea", 0x4840, 0 }, { "tas", 0x4AC0, 0 }, { "jsr", 0x4E80, 0 }, { "jmp", 0x4EC0, 0 } };
        for (unsigned i = 0; i < sizeof U / sizeof U[0]; i++) if (memo(m, U[i].m) && no == 1) {
            if (U[i].tamano == 1 ? tam < 0 : tam >= 0) return 0;
            if (ea_cod(&o[0], tam, &md, &rg)) return 0;
            ow(&S, U[i].c | (U[i].tamano == 1 ? (uint32_t)tam << 6 : 0) | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[0], tam < 0 ? 0 : tam); goto fin;
        }
    }
    if (memo(m, "lea") && no == 2 && tam < 0 && o[1].k == O_A && EA1(0)) { ow(&S, 0x41C0u | (uint32_t)o[1].r << 9 | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[0], 2); goto fin; }
    if (memo(m, "chk") && no == 2 && tam == 1 && o[1].k == O_D && EA1(0)) { ow(&S, 0x4180u | (uint32_t)o[1].r << 9 | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[0], 1); goto fin; }
    if ((memo(m, "addq") || memo(m, "subq")) && no == 2 && tam >= 0 && o[0].k == O_IMM && o[0].v >= 1 && o[0].v <= 8 && ea_cod(&o[1], tam, &md, &rg) == 0) {
        ow(&S, 0x5000u | (memo(m, "subq") ? 0x100u : 0) | (uint32_t)(o[0].v & 7) << 9 | (uint32_t)tam << 6 | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[1], tam); goto fin;
    }
    /* mul/div */
    {   static const struct { const char *m; uint16_t c; } MD[] = { { "divu", 0x80C0 }, { "divs", 0x81C0 }, { "mulu", 0xC0C0 }, { "muls", 0xC1C0 } };
        for (int i = 0; i < 4; i++) if (memo(m, MD[i].m) && no == 2 && tam == 1 && o[1].k == O_D && EA1(0)) { ow(&S, MD[i].c | (uint32_t)o[1].r << 9 | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[0], 1); goto fin; }
    }
    if ((memo(m, "abcd") || memo(m, "sbcd")) && no == 2 && tam < 0 && o[0].k == o[1].k && (o[0].k == O_D || o[0].k == O_PRE)) {
        ow(&S, (memo(m, "abcd") ? 0xC100u : 0x8100u) | (uint32_t)o[1].r << 9 | (o[0].k == O_PRE ? 8u : 0) | (uint32_t)o[0].r); goto fin;
    }
    if ((memo(m, "addx") || memo(m, "subx")) && no == 2 && tam >= 0 && o[0].k == o[1].k && (o[0].k == O_D || o[0].k == O_PRE)) {
        ow(&S, (memo(m, "addx") ? 0xD100u : 0x9100u) | (uint32_t)o[1].r << 9 | (uint32_t)tam << 6 | (o[0].k == O_PRE ? 8u : 0) | (uint32_t)o[0].r); goto fin;
    }
    if (memo(m, "cmpm") && no == 2 && tam >= 0 && o[0].k == O_POS && o[1].k == O_POS) { ow(&S, 0xB108u | (uint32_t)o[1].r << 9 | (uint32_t)tam << 6 | (uint32_t)o[0].r); goto fin; }
    if (memo(m, "exg") && no == 2 && tam < 0) {
        if (o[0].k == O_D && o[1].k == O_D) { ow(&S, 0xC140u | (uint32_t)o[0].r << 9 | (uint32_t)o[1].r); goto fin; }
        if (o[0].k == O_A && o[1].k == O_A) { ow(&S, 0xC148u | (uint32_t)o[0].r << 9 | (uint32_t)o[1].r); goto fin; }
        if (o[0].k == O_D && o[1].k == O_A) { ow(&S, 0xC188u | (uint32_t)o[0].r << 9 | (uint32_t)o[1].r); goto fin; }
        return 0;
    }
    /* adda/suba/cmpa */
    {   static const struct { const char *m; uint16_t c; } AA[] = { { "adda", 0xD0C0 }, { "suba", 0x90C0 }, { "cmpa", 0xB0C0 } };
        for (int i = 0; i < 3; i++) if (memo(m, AA[i].m) && no == 2 && tam > 0 && o[1].k == O_A && EA1(0)) { ow(&S, AA[i].c | (uint32_t)o[1].r << 9 | (tam == 2 ? 0x100u : 0) | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[0], tam); goto fin; }
    }
    /* add sub and or cmp eor */
    {   static const struct { const char *m; uint16_t c; int dir; } AO[] = { { "add", 0xD000, 3 }, { "sub", 0x9000, 3 }, { "and", 0xC000, 3 }, { "or", 0x8000, 3 }, { "cmp", 0xB000, 1 }, { "eor", 0xB100, 2 } };
        for (int i = 0; i < 6; i++) if (memo(m, AO[i].m) && no == 2 && tam >= 0) {
            if ((AO[i].dir & 1) && o[1].k == O_D && EA1(0)) { ow(&S, AO[i].c | (uint32_t)o[1].r << 9 | (uint32_t)tam << 6 | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[0], tam); goto fin; }
            if ((AO[i].dir & 2) && o[0].k == O_D && ea_cod(&o[1], tam, &md, &rg) == 0) { ow(&S, AO[i].c | (AO[i].dir == 3 ? 0x100u : 0) | (uint32_t)o[0].r << 9 | (uint32_t)tam << 6 | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[1], tam); goto fin; }
            return 0;
        }
    }
    /* desplazamientos y rotaciones */
    {   static const char *const T[4] = { "as", "ls", "rox", "ro" };
        for (int i = 0; i < 4; i++) {
            uint32_t l = dl(T[i]);
            if (!pre(m, T[i]) || (m[l] != 'l' && m[l] != 'r') || m[l + 1]) continue;
            uint32_t izq = m[l] == 'l' ? 0x100u : 0;
            if (no == 1 && tam == 1 && EA1(0) && md >= 2) { ow(&S, 0xE0C0u | (uint32_t)i << 9 | izq | (uint32_t)(md << 3 | rg)); ea_ext(&S, &o[0], 1); goto fin; }
            if (no == 2 && tam >= 0 && o[1].k == O_D) {
                if (o[0].k == O_IMM && o[0].v >= 1 && o[0].v <= 8) { ow(&S, 0xE000u | (uint32_t)(o[0].v & 7) << 9 | izq | (uint32_t)tam << 6 | (uint32_t)i << 3 | (uint32_t)o[1].r); goto fin; }
                if (o[0].k == O_D) { ow(&S, 0xE020u | (uint32_t)o[0].r << 9 | izq | (uint32_t)tam << 6 | (uint32_t)i << 3 | (uint32_t)o[1].r); goto fin; }
            }
            return 0;
        }
    }
    return 0;
fin:
    if (S.n > (int)sizeof S.b) return 0;
    for (int i = 0; i < S.n; i++) out[i] = S.b[i];
    if (err) *err = S.err;
    return S.n;
#undef EA1
}
