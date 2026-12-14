/* SOMA_788_DECO_WS: el NEC V30MZ de la WonderSwan (un 80186 sin la unidad de coma flotante) para el Deconstructor: de bytes a texto
 * y de texto a bytes. El texto dice todo lo que va en los bits, para que la vuelta de los mismos bytes:
 *   - registros al cl dl bl ah ch dh bh, ax cx dx bx sp bp si di, es cs ss ds; la memoria [bx+si], [bp+$12] (desplazamiento de 8
 *     bits, con su signo: -$12), [bx+$1234] (de 16), [$1234] (directo), con el segmento delante si lo cambia un prefijo (es:[di]);
 *     "byte" o "word" delante cuando ningun registro dice el tamano;
 *   - los inmediatos de 8 bits con dos cifras ($12) y los de 16 con cuatro ($1234); los de 8 bits que se extienden con su signo
 *     (83, 6A, 6B) con su signo ($7F, -$01); los desplazamientos de 1 bit, con "1" (D0-D3) y los de n, con $nn (C0, C1);
 *   - los saltos: "jmp short" (EB, 8 bits) y "jmp" (E9, 16); jcc, loop, jcxz (8 bits); call (E8); "jmp far $F000:$0010" (EA) y
 *     "call far" (9A); los indirectos "jmp word [bx]", "jmp far [bx]";
 *   - registro con registro: "add ax, bx" es la forma de 01 (el destino en r/m); la de 03 (el destino en reg) lleva ".d":
 *     "add.d ax, bx";
 *   - los prefijos: rep, repe, repne (solo con las de cadenas), lock, y el segmento delante de las de cadenas (es: movsb).
 * Lo que tiene dos formas con el mismo texto (add al con 80, mov reg con C7, mov al,[x] con 8A...), lo que no es de un 80186 y los
 * prefijos repetidos o que no hacen nada salen como datos (0). El ensamblador prueba las formas que tiene la palabra, y se queda con
 * la que, desensamblada, da el mismo texto. */
#include "deco.h"
#include "deco_int.h"

#define NADA 0xFFFFFFFFu
static int dcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
static int dncmp(const char *a, const char *b, uint32_t n) { for (uint32_t i = 0; i < n; i++) { if (a[i] != b[i]) return (unsigned char)a[i] - (unsigned char)b[i]; if (!a[i]) return 0; } return 0; }
static const char *const R8[8] = { "al", "cl", "dl", "bl", "ah", "ch", "dh", "bh" };
static const char *const R16[8] = { "ax", "cx", "dx", "bx", "sp", "bp", "si", "di" };
static const char *const SR[4] = { "es", "cs", "ss", "ds" };
static const char *const MEMB[8] = { "bx+si", "bx+di", "bp+si", "bp+di", "si", "di", "bp", "bx" };
static const char *const ALU[8] = { "add", "or", "adc", "sbb", "and", "sub", "xor", "cmp" };
static const char *const ROT[8] = { "rol", "ror", "rcl", "rcr", "shl", "shr", 0, "sar" };
static const char *const JCC[16] = { "jo", "jno", "jb", "jnb", "jz", "jnz", "jbe", "ja", "js", "jns", "jp", "jnp", "jl", "jge", "jle", "jg" };

/* ---------------------------------------------------------------- texto */
struct sal { char *o; uint32_t cap, n; };
static void pc_(struct sal *s, char c) { if (s->n + 1 < s->cap) s->o[s->n++] = c; s->o[s->n < s->cap ? s->n : s->cap - 1] = 0; }
static void ps(struct sal *s, const char *t) { while (*t) pc_(s, *t++); }
static void phex(struct sal *s, uint32_t v, int cif) { static const char H[] = "0123456789ABCDEF"; pc_(s, '$'); for (int i = cif - 1; i >= 0; i--) pc_(s, H[(v >> (i * 4)) & 15]); }
static void ps8(struct sal *s, uint8_t v) { if (v & 0x80) { pc_(s, '-'); phex(s, (uint32_t)(0x100 - v), 2); } else phex(s, v, 2); }

/* la parte r/m de un ModRM en t; devuelve los bytes que ocupa (con el ModRM) o 0 */
struct rm { int mod, reg, rm, len; int32_t disp; };
static int lee_rm(const uint8_t *b, uint32_t n, struct rm *r)
{
    if (n < 1) return 0;
    r->mod = b[0] >> 6; r->reg = b[0] >> 3 & 7; r->rm = b[0] & 7; r->disp = 0;
    int k = 1;
    if (r->mod == 0 && r->rm == 6) { if (n < 3) return 0; r->disp = b[1] | b[2] << 8; k = 3; }
    else if (r->mod == 1) { if (n < 2) return 0; r->disp = (int8_t)b[1]; k = 2; }
    else if (r->mod == 2) { if (n < 3) return 0; r->disp = b[1] | b[2] << 8; k = 3; }
    r->len = k; return k;
}
static void pon_rm(struct sal *s, const struct rm *r, int w, int seg, int tam)
{
    if (r->mod == 3) { ps(s, w ? R16[r->rm] : R8[r->rm]); return; }
    if (tam) ps(s, w ? "word " : "byte ");
    if (seg >= 0) { ps(s, SR[seg]); pc_(s, ':'); }
    pc_(s, '[');
    if (r->mod == 0 && r->rm == 6) phex(s, (uint32_t)r->disp & 0xFFFF, 4);
    else {
        ps(s, MEMB[r->rm]);
        if (r->mod == 1) { pc_(s, r->disp < 0 ? '-' : '+'); phex(s, (uint32_t)(r->disp < 0 ? -r->disp : r->disp), 2); }
        else if (r->mod == 2) { pc_(s, '+'); phex(s, (uint32_t)r->disp & 0xFFFF, 4); }
    }
    pc_(s, ']');
}
static void pon_dest(struct sal *s, uint16_t d, const char *(*et)(void *, uint32_t), void *ctx)
{
    const char *e = et ? et(ctx, d) : 0;
    if (e) ps(s, e); else phex(s, d, 4);
}

/* ---------------------------------------------------------------- de bytes a texto */
int v30_dis(const uint8_t *b, uint32_t n, uint16_t ip, char *o, uint32_t cap, const char *(*et)(void *, uint32_t), void *ctx, uint32_t *destino, int *flujo)
{
    struct sal s = { o, cap, 0 }; if (cap) o[0] = 0;
    uint32_t de = NADA; int fl = DECO_FL_SIGUE;
    uint32_t k = 0; int seg = -1, rep = 0, lock = 0;
    while (k < n && k < 4) {                                            /* los prefijos: uno de cada como mucho */
        uint8_t p = b[k];
        if (p == 0x26 || p == 0x2E || p == 0x36 || p == 0x3E) { if (seg >= 0) return 0; seg = (p >> 3) & 3; k++; }
        else if (p == 0xF2 || p == 0xF3) { if (rep || seg >= 0) return 0; rep = p; k++; }     /* en este orden: lock, rep, el segmento */
        else if (p == 0xF0) { if (lock || rep || seg >= 0) return 0; lock = 1; k++; }
        else break;
    }
    if (k >= n) return 0;
    uint8_t op = b[k++]; int w = op & 1, usa_seg = 0, cadena = 0;
    const uint8_t *q = b + k; uint32_t m = n - k;
    char t[96]; struct sal x = { t, sizeof t, 0 }; t[0] = 0;
    struct rm r; int l;
#define RM(tam) do { l = lee_rm(q, m, &r); if (!l) return 0; k += (uint32_t)l; q += l; m -= (uint32_t)l; if (r.mod != 3) usa_seg = 1; } while (0)
#define I8() (m >= 1 ? (k++, m--, *q++) : -1)
#define NECESITA(c) do { if (m < (c)) return 0; } while (0)
    if (op < 0x40 && (op & 7) < 6) {                                    /* add or adc sbb and sub xor cmp */
        const char *mn = ALU[op >> 3]; int f = op & 7;
        if (f < 4) {
            RM(0); int d = f & 2;
            if (d && r.mod == 3) { ps(&x, mn); ps(&x, ".d "); } else { ps(&x, mn); pc_(&x, ' '); }
            if (d) { ps(&x, w ? R16[r.reg] : R8[r.reg]); ps(&x, ", "); pon_rm(&x, &r, w, seg, 0); }
            else { pon_rm(&x, &r, w, seg, 0); ps(&x, ", "); ps(&x, w ? R16[r.reg] : R8[r.reg]); }
        } else {
            if (f == 4) { NECESITA(1); ps(&x, mn); ps(&x, " al, "); phex(&x, q[0], 2); k += 1; }
            else { NECESITA(2); ps(&x, mn); ps(&x, " ax, "); phex(&x, (uint32_t)(q[0] | q[1] << 8), 4); k += 2; }
        }
    } else if (op < 0x20 && (op & 7) >= 6) {                            /* push/pop es cs ss ds */
        if (op == 0x0F) return 0;
        ps(&x, op & 1 ? "pop " : "push "); ps(&x, SR[op >> 3]);
    } else if (op == 0x27 || op == 0x2F || op == 0x37 || op == 0x3F) ps(&x, op == 0x27 ? "daa" : op == 0x2F ? "das" : op == 0x37 ? "aaa" : "aas");
    else if (op >= 0x40 && op < 0x60) { static const char *const M[4] = { "inc ", "dec ", "push ", "pop " }; ps(&x, M[(op - 0x40) >> 3]); ps(&x, R16[op & 7]); }
    else if (op == 0x60) ps(&x, "pusha");
    else if (op == 0x61) ps(&x, "popa");
    else if (op == 0x62) { RM(0); if (r.mod == 3) return 0; ps(&x, "bound "); ps(&x, R16[r.reg]); ps(&x, ", "); pon_rm(&x, &r, 1, seg, 0); }
    else if (op == 0x68) { NECESITA(2); ps(&x, "push "); phex(&x, (uint32_t)(q[0] | q[1] << 8), 4); k += 2; }
    else if (op == 0x6A) { NECESITA(1); ps(&x, "push "); ps8(&x, q[0]); k += 1; }
    else if (op == 0x69 || op == 0x6B) {
        RM(0); ps(&x, "imul "); ps(&x, R16[r.reg]); ps(&x, ", "); pon_rm(&x, &r, 1, seg, 0); ps(&x, ", ");
        if (op == 0x6B) { NECESITA(1); ps8(&x, q[0]); k += 1; } else { NECESITA(2); phex(&x, (uint32_t)(q[0] | q[1] << 8), 4); k += 2; }
    }
    else if (op >= 0x6C && op <= 0x6F) { static const char *const M[4] = { "insb", "insw", "outsb", "outsw" }; ps(&x, M[op - 0x6C]); cadena = 1; usa_seg = op >= 0x6E; }
    else if (op >= 0x70 && op < 0x80) { NECESITA(1); uint16_t d = (uint16_t)(ip + k + 1 + (uint32_t)(int8_t)q[0]); k += 1; ps(&x, JCC[op & 15]); pc_(&x, ' '); pon_dest(&x, d, et, ctx); de = d; fl = DECO_FL_SI; }
    else if (op >= 0x80 && op <= 0x83) {
        if (op == 0x82) return 0;
        RM(0);
        if (r.mod == 3 && r.rm == 0 && op != 0x83) return 0;            /* al/ax: tiene su forma corta */
        ps(&x, ALU[r.reg]); pc_(&x, ' '); pon_rm(&x, &r, w, seg, 1); ps(&x, ", ");
        if (op == 0x81) { NECESITA(2); phex(&x, (uint32_t)(q[0] | q[1] << 8), 4); k += 2; }
        else if (op == 0x83) { NECESITA(1); ps8(&x, q[0]); k += 1; }
        else { NECESITA(1); phex(&x, q[0], 2); k += 1; }
    }
    else if (op == 0x84 || op == 0x85) { RM(0); ps(&x, "test "); pon_rm(&x, &r, w, seg, 0); ps(&x, ", "); ps(&x, w ? R16[r.reg] : R8[r.reg]); }
    else if (op == 0x86 || op == 0x87) {
        RM(0); if (w && r.mod == 3 && (r.rm == 0 || r.reg == 0)) return 0;   /* con ax: la forma de un byte */
        ps(&x, "xchg "); pon_rm(&x, &r, w, seg, 0); ps(&x, ", "); ps(&x, w ? R16[r.reg] : R8[r.reg]);
    }
    else if (op >= 0x88 && op <= 0x8B) {
        RM(0); int d = op & 2;
        if (r.mod == 0 && r.rm == 6 && r.reg == 0) return 0;            /* mov al/ax con [x]: la forma de A0-A3 */
        if (d && r.mod == 3) ps(&x, "mov.d "); else ps(&x, "mov ");
        if (d) { ps(&x, w ? R16[r.reg] : R8[r.reg]); ps(&x, ", "); pon_rm(&x, &r, w, seg, 0); }
        else { pon_rm(&x, &r, w, seg, 0); ps(&x, ", "); ps(&x, w ? R16[r.reg] : R8[r.reg]); }
    }
    else if (op == 0x8C) { RM(0); if (r.reg > 3) return 0; ps(&x, "mov "); pon_rm(&x, &r, 1, seg, 0); ps(&x, ", "); ps(&x, SR[r.reg]); }
    else if (op == 0x8E) { RM(0); if (r.reg > 3 || r.reg == 1) return 0; ps(&x, "mov "); ps(&x, SR[r.reg]); ps(&x, ", "); pon_rm(&x, &r, 1, seg, 0); }
    else if (op == 0x8D) { RM(0); if (r.mod == 3) return 0; ps(&x, "lea "); ps(&x, R16[r.reg]); ps(&x, ", "); pon_rm(&x, &r, 1, seg, 0); }
    else if (op == 0x8F) { RM(0); if (r.reg || r.mod == 3) return 0; ps(&x, "pop "); pon_rm(&x, &r, 1, seg, 1); }
    else if (op == 0x90) ps(&x, "nop");
    else if (op > 0x90 && op < 0x98) { ps(&x, "xchg ax, "); ps(&x, R16[op & 7]); }
    else if (op == 0x98) ps(&x, "cbw");
    else if (op == 0x99) ps(&x, "cwd");
    else if (op == 0x9A || op == 0xEA) {
        NECESITA(4); uint16_t of = (uint16_t)(q[0] | q[1] << 8), sg = (uint16_t)(q[2] | q[3] << 8); k += 4;
        ps(&x, op == 0x9A ? "call far " : "jmp far "); phex(&x, sg, 4); pc_(&x, ':'); phex(&x, of, 4);
        de = 0x10000000u | ((((uint32_t)sg << 4) + of) & 0xFFFFFu); fl = op == 0x9A ? DECO_FL_LLAMA : DECO_FL_SALTO;
    }
    else if (op == 0x9B) ps(&x, "wait");
    else if (op == 0x9C) ps(&x, "pushf");
    else if (op == 0x9D) ps(&x, "popf");
    else if (op == 0x9E) ps(&x, "sahf");
    else if (op == 0x9F) ps(&x, "lahf");
    else if (op >= 0xA0 && op <= 0xA3) {
        NECESITA(2); struct rm d = { 0, 0, 6, 0, q[0] | q[1] << 8 }; k += 2; usa_seg = 1;
        ps(&x, "mov ");
        if (op < 0xA2) { ps(&x, w ? "ax, " : "al, "); pon_rm(&x, &d, w, seg, 0); } else { pon_rm(&x, &d, w, seg, 0); ps(&x, w ? ", ax" : ", al"); }
    }
    else if ((op >= 0xA4 && op <= 0xA7) || (op >= 0xAA && op <= 0xAF)) {
        static const char *const M[12] = { "movsb", "movsw", "cmpsb", "cmpsw", 0, 0, "stosb", "stosw", "lodsb", "lodsw", "scasb", "scasw" };
        ps(&x, M[op - 0xA4]); cadena = 1 + (op == 0xA6 || op == 0xA7 || op == 0xAE || op == 0xAF); usa_seg = op <= 0xA7 || op == 0xAC || op == 0xAD;
    }
    else if (op == 0xA8) { NECESITA(1); ps(&x, "test al, "); phex(&x, q[0], 2); k += 1; }
    else if (op == 0xA9) { NECESITA(2); ps(&x, "test ax, "); phex(&x, (uint32_t)(q[0] | q[1] << 8), 4); k += 2; }
    else if (op >= 0xB0 && op < 0xC0) {
        int ww = op >= 0xB8; ps(&x, "mov "); ps(&x, ww ? R16[op & 7] : R8[op & 7]); ps(&x, ", ");
        if (ww) { NECESITA(2); phex(&x, (uint32_t)(q[0] | q[1] << 8), 4); k += 2; } else { NECESITA(1); phex(&x, q[0], 2); k += 1; }
    }
    else if (op == 0xC0 || op == 0xC1 || (op >= 0xD0 && op <= 0xD3)) {
        RM(0); if (!ROT[r.reg]) return 0;
        ps(&x, ROT[r.reg]); pc_(&x, ' '); pon_rm(&x, &r, w, seg, 1); ps(&x, ", ");
        if (op <= 0xC1) { NECESITA(1); phex(&x, q[0], 2); k += 1; } else if (op <= 0xD1) pc_(&x, '1'); else ps(&x, "cl");
    }
    else if (op == 0xC2 || op == 0xCA) { NECESITA(2); ps(&x, op == 0xC2 ? "ret " : "retf "); phex(&x, (uint32_t)(q[0] | q[1] << 8), 4); k += 2; fl = DECO_FL_FIN; }
    else if (op == 0xC3) { ps(&x, "ret"); fl = DECO_FL_FIN; }
    else if (op == 0xCB) { ps(&x, "retf"); fl = DECO_FL_FIN; }
    else if (op == 0xC4 || op == 0xC5) { RM(0); if (r.mod == 3) return 0; ps(&x, op == 0xC4 ? "les " : "lds "); ps(&x, R16[r.reg]); ps(&x, ", "); pon_rm(&x, &r, 1, seg, 0); }
    else if (op == 0xC6 || op == 0xC7) {
        RM(0); if (r.reg || r.mod == 3) return 0;                       /* a un registro: la forma de B0-BF */
        ps(&x, "mov "); pon_rm(&x, &r, w, seg, 1); ps(&x, ", ");
        if (w) { NECESITA(2); phex(&x, (uint32_t)(q[0] | q[1] << 8), 4); k += 2; } else { NECESITA(1); phex(&x, q[0], 2); k += 1; }
    }
    else if (op == 0xC8) { NECESITA(3); ps(&x, "enter "); phex(&x, (uint32_t)(q[0] | q[1] << 8), 4); ps(&x, ", "); phex(&x, q[2], 2); k += 3; }
    else if (op == 0xC9) ps(&x, "leave");
    else if (op == 0xCC) ps(&x, "int3");
    else if (op == 0xCD) { NECESITA(1); ps(&x, "int "); phex(&x, q[0], 2); k += 1; }
    else if (op == 0xCE) ps(&x, "into");
    else if (op == 0xCF) { ps(&x, "iret"); fl = DECO_FL_FIN; }
    else if (op == 0xD4 || op == 0xD5) { NECESITA(1); ps(&x, op == 0xD4 ? "aam" : "aad"); if (q[0] != 0x0A) { pc_(&x, ' '); phex(&x, q[0], 2); } k += 1; }
    else if (op == 0xD6) ps(&x, "salc");
    else if (op == 0xD7) { ps(&x, "xlat"); usa_seg = 1; cadena = 3; }    /* el segmento delante, como en las de cadenas (sin rep) */
    else if (op >= 0xE0 && op <= 0xE3) {
        static const char *const M[4] = { "loopnz ", "loopz ", "loop ", "jcxz " };
        NECESITA(1); uint16_t d = (uint16_t)(ip + k + 1 + (uint32_t)(int8_t)q[0]); k += 1; ps(&x, M[op - 0xE0]); pon_dest(&x, d, et, ctx); de = d; fl = DECO_FL_SI;
    }
    else if (op == 0xE4 || op == 0xE5) { NECESITA(1); ps(&x, op == 0xE4 ? "in al, " : "in ax, "); phex(&x, q[0], 2); k += 1; }
    else if (op == 0xE6 || op == 0xE7) { NECESITA(1); ps(&x, "out "); phex(&x, q[0], 2); ps(&x, op == 0xE6 ? ", al" : ", ax"); k += 1; }
    else if (op == 0xE8 || op == 0xE9) { NECESITA(2); uint16_t d = (uint16_t)(ip + k + 2 + (uint32_t)(int16_t)(q[0] | q[1] << 8)); k += 2; ps(&x, op == 0xE8 ? "call " : "jmp "); pon_dest(&x, d, et, ctx); de = d; fl = op == 0xE8 ? DECO_FL_LLAMA : DECO_FL_SALTO; }
    else if (op == 0xEB) { NECESITA(1); uint16_t d = (uint16_t)(ip + k + 1 + (uint32_t)(int8_t)q[0]); k += 1; ps(&x, "jmp short "); pon_dest(&x, d, et, ctx); de = d; fl = DECO_FL_SALTO; }
    else if (op == 0xEC) ps(&x, "in al, dx");
    else if (op == 0xED) ps(&x, "in ax, dx");
    else if (op == 0xEE) ps(&x, "out dx, al");
    else if (op == 0xEF) ps(&x, "out dx, ax");
    else if (op == 0xF4) { ps(&x, "hlt"); }
    else if (op == 0xF5) ps(&x, "cmc");
    else if (op == 0xF6 || op == 0xF7) {
        static const char *const M[8] = { "test", 0, "not", "neg", "mul", "imul", "div", "idiv" };
        RM(0); if (!M[r.reg]) return 0;
        if (!r.reg && r.mod == 3 && r.rm == 0) return 0;                /* test al/ax: la forma de A8/A9 */
        ps(&x, M[r.reg]); pc_(&x, ' '); pon_rm(&x, &r, w, seg, 1);
        if (!r.reg) { ps(&x, ", "); if (w) { NECESITA(2); phex(&x, (uint32_t)(q[0] | q[1] << 8), 4); k += 2; } else { NECESITA(1); phex(&x, q[0], 2); k += 1; } }
    }
    else if (op >= 0xF8 && op <= 0xFD) { static const char *const M[6] = { "clc", "stc", "cli", "sti", "cld", "std" }; ps(&x, M[op - 0xF8]); }
    else if (op == 0xFE) { RM(0); if (r.reg > 1) return 0; ps(&x, r.reg ? "dec " : "inc "); pon_rm(&x, &r, 0, seg, 1); }
    else if (op == 0xFF) {
        RM(0);
        switch (r.reg) {
        case 0: case 1: if (r.mod == 3) return 0; ps(&x, r.reg ? "dec " : "inc "); pon_rm(&x, &r, 1, seg, 1); break;   /* a un registro: 40-4F */
        case 2: ps(&x, "call "); pon_rm(&x, &r, 1, seg, 1); fl = DECO_FL_LLAMA; break;
        case 3: if (r.mod == 3) return 0; ps(&x, "call far "); pon_rm(&x, &r, 1, seg, 0); fl = DECO_FL_LLAMA; break;
        case 4: ps(&x, "jmp "); pon_rm(&x, &r, 1, seg, 1); fl = DECO_FL_FIN; break;
        case 5: if (r.mod == 3) return 0; ps(&x, "jmp far "); pon_rm(&x, &r, 1, seg, 0); fl = DECO_FL_FIN; break;
        case 6: if (r.mod == 3) return 0; ps(&x, "push "); pon_rm(&x, &r, 1, seg, 1); break;   /* a un registro: 50-57 */
        default: return 0;
        }
    }
    else return 0;
#undef RM
#undef I8
#undef NECESITA
    if (seg >= 0 && !usa_seg) return 0;                                 /* un segmento que no cambia nada */
    if (rep && (!cadena || cadena == 3)) return 0;
    if (lock) ps(&s, "lock ");
    if (rep) ps(&s, rep == 0xF2 ? (cadena == 2 ? "repne " : "repne ") : (cadena == 2 ? "repe " : "rep "));
    if (seg >= 0 && cadena) { ps(&s, SR[seg]); ps(&s, ": "); }
    ps(&s, t);
    if (destino) *destino = de;
    if (flujo) *flujo = fl;
    if (k > n) return 0;
    return (int)k;
}
int v30_largo(const uint8_t *b, uint32_t n) { char t[96]; return v30_dis(b, n, 0, t, sizeof t, 0, 0, 0, 0); }

/* ---------------------------------------------------------------- de texto a bytes */
/* el texto, normalizado: minusculas, un espacio entre palabras, ", " entre operandos, sin espacios dentro de los corchetes */
static void normaliza(const char *a, char *o, uint32_t cap, int igual)
{
    uint32_t k = 0; int esp = 0, cor = 0;
    while (*a == ' ' || *a == '\t') a++;
    for (; *a && *a != ';' && k + 2 < cap; a++) {
        char c = *a;
        if (!igual && c >= 'A' && c <= 'Z' && !(k && o[k - 1] == '$') && !(k > 1 && o[k - 2] == '$')) c = (char)(c + 32);
        if (c == '[') cor = 1; else if (c == ']') cor = 0;
        if (c == ' ' || c == '\t') { if (!cor) esp = 1; continue; }
        if (c == ',') { o[k++] = ','; esp = 1; continue; }
        if (esp && k) o[k++] = ' ';
        esp = 0; o[k++] = c;
    }
    while (k && o[k - 1] == ' ') k--;
    o[k] = 0;
    /* las cifras hexadecimales, en mayusculas */
    for (uint32_t i = 0; i < k; i++) if (o[i] == '$') for (uint32_t j = i + 1; j < k && ((o[j] >= '0' && o[j] <= '9') || (o[j] >= 'a' && o[j] <= 'f') || (o[j] >= 'A' && o[j] <= 'F')); j++) if (o[j] >= 'a') o[j] = (char)(o[j] - 32);
    /* ", " */
    char t[256]; uint32_t n = 0;
    for (uint32_t i = 0; i < k && n + 2 < sizeof t; i++) { t[n++] = o[i]; if (o[i] == ',' && (i + 1 >= k || o[i + 1] != ' ')) t[n++] = ' '; }
    t[n] = 0; dcp(o, t, cap);
}
static int es_letra(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (c >= '0' && c <= '9'); }
/* cambia en el texto cada etiqueta (fuera de los registros y las palabras) por su valor en $XXXX; el operando de los saltos, igual */
static int resuelve(const char *in, char *o, uint32_t cap, int (*sim)(void *, const char *, int32_t *), void *ctx, int *falta)
{
    uint32_t k = 0; *falta = 0;
    static const char *const RES[] = { "al","cl","dl","bl","ah","ch","dh","bh","ax","cx","dx","bx","sp","bp","si","di","es","cs","ss","ds","byte","word","far","short",0 };
    const char *p = in; int primera = 1;
    while (*p && k + 8 < cap) {
        if (es_letra(*p) && !(*p >= '0' && *p <= '9') && (p == in || !es_letra(p[-1])) && (p == in || p[-1] != '$')) {
            const char *q = p; char w[64]; uint32_t n = 0;
            while (es_letra(*q) || *q == '.') { if (n + 1 < sizeof w) w[n++] = *q; q++; }
            w[n] = 0;
            char m[64]; for (uint32_t i = 0; i <= n; i++) m[i] = (char)(w[i] >= 'A' && w[i] <= 'Z' ? w[i] + 32 : w[i]);   /* las etiquetas, tal cual; lo demas, en minusculas */
            int res = primera; for (int i = 0; RES[i] && !res; i++) if (!dcmp(m, RES[i])) res = 1;
            if (!(primera && (!dcmp(m, "lock") || !dcmp(m, "rep") || !dcmp(m, "repe") || !dcmp(m, "repne") || *q == ':'))) primera = 0;   /* los prefijos y la palabra */
            if (!res) {
                int32_t v = 0;
                if (sim && !sim(ctx, w, &v)) { static const char H[] = "0123456789ABCDEF"; o[k++] = '$'; for (int i = 3; i >= 0; i--) o[k++] = H[(v >> (i * 4)) & 15]; }
                else { *falta = 1; o[k++] = '$'; o[k++] = '0'; o[k++] = '0'; o[k++] = '0'; o[k++] = '0'; }
                p = q; continue;
            }
            for (const char *z = p; z < q; z++) o[k++] = *z;
            p = q; continue;
        }
        if (*p == ' ' && primera == 0) { }
        o[k++] = *p++;
    }
    o[k] = 0;
    return 0;
}
/* un numero $XXXX o -$XX: su valor y sus cifras (0 si no lo es) */
static int numero(const char *p, int32_t *v, int *cif, int *neg)
{
    *neg = 0; if (*p == '-') { *neg = 1; p++; }
    if (*p != '$') return 0;
    p++; int n = 0; int32_t x = 0;
    while ((*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'F') || (*p >= 'a' && *p <= 'f')) { char c = *p; x = x * 16 + (c >= 'a' ? c - 'a' + 10 : c >= 'A' ? c - 'A' + 10 : c - '0'); n++; p++; }
    if (!n || *p) return 0;
    *v = *neg ? -x : x; *cif = n; return 1;
}
static int reg_de(const char *t, const char *const *L, int nl) { for (int i = 0; i < nl; i++) if (!dcmp(t, L[i])) return i; return -1; }
/* un operando de memoria (con su tamano y su segmento delante): ModRM, desplazamiento, prefijo */
struct mem { int ok, w, seg, mod, rm; int32_t disp; };
static int mem_de(const char *t, struct mem *m)
{
    m->ok = 0; m->w = -1; m->seg = -1;
    if (!dncmp(t, "byte ", 5)) { m->w = 0; t += 5; } else if (!dncmp(t, "word ", 5)) { m->w = 1; t += 5; }
    if (t[0] && t[1] && t[2] == ':') { char s[3] = { t[0], t[1], 0 }; m->seg = reg_de(s, SR, 4); if (m->seg < 0) return 0; t += 3; }
    if (*t != '[') return 0;
    t++;
    char in[64]; uint32_t n = 0; while (*t && *t != ']' && n + 1 < sizeof in) in[n++] = *t++;
    in[n] = 0; if (*t != ']' || t[1]) return 0;
    int32_t v; int cif, neg;
    if (numero(in, &v, &cif, &neg)) { if (cif != 4 || neg) return 0; m->mod = 0; m->rm = 6; m->disp = v; m->ok = 1; return 1; }
    for (int r = 0; r < 8; r++) {
        uint32_t L = dl(MEMB[r]);
        if (dncmp(in, MEMB[r], L)) continue;
        const char *z = in + L;
        if (!*z) { if (r == 6) continue; m->mod = 0; m->rm = r; m->disp = 0; m->ok = 1; return 1; }
        if (*z != '+' && *z != '-') continue;
        if (!numero(*z == '+' ? z + 1 : z, &v, &cif, &neg)) continue;
        if (cif == 2) { if (*z == '+' && (v < 0 || v > 0x7F)) return 0; if (*z == '-' && (v > 0 || v < -0x80)) return 0; m->mod = 1; m->rm = r; m->disp = v; m->ok = 1; return 1; }
        if (cif == 4 && *z == '+') { m->mod = 2; m->rm = r; m->disp = v; m->ok = 1; return 1; }
        return 0;
    }
    return 0;
}
static int pon_modrm(uint8_t *o, int mod, int reg, int rm, int32_t disp)
{
    o[0] = (uint8_t)(mod << 6 | reg << 3 | rm);
    if (mod == 0 && rm == 6) { o[1] = (uint8_t)disp; o[2] = (uint8_t)(disp >> 8); return 3; }
    if (mod == 1) { o[1] = (uint8_t)disp; return 2; }
    if (mod == 2) { o[1] = (uint8_t)disp; o[2] = (uint8_t)(disp >> 8); return 3; }
    return 1;
}
/* las formas que se prueban: cada una, unos bytes; se queda la que desensamblada da el mismo texto */
int v30_ensambla(const char *lin, uint16_t ip, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err)
{
    char nl[256], rs[256]; int falta = 0;
    normaliza(lin, nl, sizeof nl, 1);                                    /* las etiquetas se buscan como estan escritas */
    resuelve(nl, rs, sizeof rs, sim, ctx, &falta);
    normaliza(rs, nl, sizeof nl, 0);
    if (!nl[0]) { if (err) *err = "linea vacia"; return 0; }
    /* los prefijos de delante */
    uint8_t pre[4]; int np = 0; const char *p = nl;
    for (;;) {
        if (!dncmp(p, "lock ", 5)) { pre[np++] = 0xF0; p += 5; }
        else if (!dncmp(p, "rep ", 4)) { pre[np++] = 0xF3; p += 4; }
        else if (!dncmp(p, "repe ", 5)) { pre[np++] = 0xF3; p += 5; }
        else if (!dncmp(p, "repne ", 6)) { pre[np++] = 0xF2; p += 6; }
        else if (p[0] && p[1] && p[2] == ':' && p[3] == ' ') { char s[3] = { p[0], p[1], 0 }; int sg = reg_de(s, SR, 4); if (sg < 0) break; pre[np++] = (uint8_t)(0x26 | sg << 3); p += 4; }
        else break;
        if (np > 3) break;
    }
    char mn[16]; uint32_t mk = 0; while (*p && *p != ' ' && mk + 1 < sizeof mn) mn[mk++] = *p++;
    mn[mk] = 0; if (*p == ' ') p++;
    char opd[3][64]; int no = 0;
    while (*p && no < 3) {                                              /* los operandos (separados por ", "; "far $X:$Y" es uno) */
        uint32_t k = 0; int cor = 0;
        while (*p && (cor || !(p[0] == ',' && p[1] == ' ')) && k + 1 < sizeof opd[0]) { if (*p == '[') cor = 1; if (*p == ']') cor = 0; opd[no][k++] = *p++; }
        opd[no][k] = 0; no++;
        if (*p == ',') p += 2;
    }
    /* los operandos ya leidos */
    int rg[3], tipo[3]; int32_t iv[3]; int icif[3], ineg[3]; struct mem mm[3];
    for (int i = 0; i < no; i++) {
        tipo[i] = 0;
        if ((rg[i] = reg_de(opd[i], R8, 8)) >= 0) tipo[i] = 1;
        else if ((rg[i] = reg_de(opd[i], R16, 8)) >= 0) tipo[i] = 2;
        else if ((rg[i] = reg_de(opd[i], SR, 4)) >= 0) tipo[i] = 3;
        else if (numero(opd[i], &iv[i], &icif[i], &ineg[i])) tipo[i] = 4;
        else if (mem_de(opd[i], &mm[i])) tipo[i] = 5;
        else if (!dcmp(opd[i], "1")) tipo[i] = 6;
    }
    /* las formas */
    uint8_t c[16][12]; int cl[16]; int nc = 0;
#define FORMA(...) do { if (nc < 16) { const uint8_t f_[] = { __VA_ARGS__ }; for (uint32_t i_ = 0; i_ < sizeof f_; i_++) c[nc][i_] = f_[i_]; cl[nc] = (int)sizeof f_; nc++; } } while (0)
    int dsuf = 0; char base[16]; dcp(base, mn, sizeof base);
    { uint32_t L = dl(base); if (L > 2 && base[L - 2] == '.' && base[L - 1] == 'd') { base[L - 2] = 0; dsuf = 1; } }
    int alu = reg_de(base, ALU, 8), rot = -1; for (int i = 0; i < 8; i++) if (ROT[i] && !dcmp(base, ROT[i])) rot = i;
    int jcc = reg_de(base, JCC, 16);
    /* rm (registro o memoria) en el operando i con el campo reg dado: los bytes de ModRM en b; su largo */
#define RMB(i, regf, b) (tipo[i] == 5 ? pon_modrm(b, mm[i].mod, regf, mm[i].rm, mm[i].disp) : (b[0] = (uint8_t)(0xC0 | (regf) << 3 | rg[i]), 1))
    uint8_t tmp[12]; int L;
    int segp = -1; for (int i = 0; i < no; i++) if (tipo[i] == 5 && mm[i].seg >= 0) segp = mm[i].seg;
    if (alu >= 0 && no == 2) {
        int a8 = tipo[0] == 1 || (tipo[0] == 5 && tipo[1] == 1), w = tipo[0] == 2 || tipo[1] == 2 || (tipo[0] == 5 && mm[0].w == 1);
        if ((tipo[0] == 1 || tipo[0] == 2 || tipo[0] == 5) && (tipo[1] == 1 || tipo[1] == 2)) {
            if (!dsuf) { L = RMB(0, rg[1], tmp); uint8_t b[12] = { (uint8_t)(alu << 3 | (tipo[1] == 2)) }; for (int i = 0; i < L; i++) b[1 + i] = tmp[i]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; } }
            else if (tipo[0] <= 2 && tipo[1] <= 2) { uint8_t b[2] = { (uint8_t)(alu << 3 | 2 | (tipo[0] == 2)), (uint8_t)(0xC0 | rg[0] << 3 | rg[1]) }; if (nc < 16) { dmov(c[nc], b, 2); cl[nc++] = 2; } }
        }
        if ((tipo[0] == 1 || tipo[0] == 2) && tipo[1] == 5 && !dsuf) { L = RMB(1, rg[0], tmp); uint8_t b[12] = { (uint8_t)(alu << 3 | 2 | (tipo[0] == 2)) }; for (int i = 0; i < L; i++) b[1 + i] = tmp[i]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; } }
        if (tipo[1] == 4) {
            if (tipo[0] == 1 && rg[0] == 0 && icif[1] == 2) FORMA((uint8_t)(alu << 3 | 4), (uint8_t)iv[1]);
            if (tipo[0] == 2 && rg[0] == 0 && icif[1] == 4) FORMA((uint8_t)(alu << 3 | 5), (uint8_t)iv[1], (uint8_t)(iv[1] >> 8));
            L = RMB(0, alu, tmp);
            uint8_t b[12]; int k;
            if (icif[1] == 2 && (a8 || (tipo[0] == 5 && mm[0].w == 0))) { b[0] = 0x80; for (k = 0; k < L; k++) b[1 + k] = tmp[k]; b[1 + L] = (uint8_t)iv[1]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 2); cl[nc++] = L + 2; } }
            if (icif[1] == 2 && w) { b[0] = 0x83; for (k = 0; k < L; k++) b[1 + k] = tmp[k]; b[1 + L] = (uint8_t)iv[1]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 2); cl[nc++] = L + 2; } }
            if (icif[1] == 4 && w) { b[0] = 0x81; for (k = 0; k < L; k++) b[1 + k] = tmp[k]; b[1 + L] = (uint8_t)iv[1]; b[2 + L] = (uint8_t)(iv[1] >> 8); if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 3); cl[nc++] = L + 3; } }
        }
    }
    else if (!dcmp(base, "mov") && no == 2) {
        if ((tipo[0] == 1 || tipo[0] == 2) && tipo[1] == 4) { if (tipo[0] == 2) FORMA((uint8_t)(0xB8 | rg[0]), (uint8_t)iv[1], (uint8_t)(iv[1] >> 8)); else FORMA((uint8_t)(0xB0 | rg[0]), (uint8_t)iv[1]); }
        if (tipo[0] == 5 && tipo[1] == 4) { L = RMB(0, 0, tmp); uint8_t b[12] = { (uint8_t)(0xC6 | (mm[0].w == 1)) }; int k; for (k = 0; k < L; k++) b[1 + k] = tmp[k]; b[1 + L] = (uint8_t)iv[1]; b[2 + L] = (uint8_t)(iv[1] >> 8); if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 2 + (mm[0].w == 1)); cl[nc++] = L + 2 + (mm[0].w == 1); } }
        if ((tipo[0] == 1 || tipo[0] == 2) && tipo[1] == 5 && mm[1].mod == 0 && mm[1].rm == 6 && rg[0] == 0) FORMA((uint8_t)(0xA0 | (tipo[0] == 2)), (uint8_t)mm[1].disp, (uint8_t)(mm[1].disp >> 8));
        if (tipo[0] == 5 && (tipo[1] == 1 || tipo[1] == 2) && mm[0].mod == 0 && mm[0].rm == 6 && rg[1] == 0) FORMA((uint8_t)(0xA2 | (tipo[1] == 2)), (uint8_t)mm[0].disp, (uint8_t)(mm[0].disp >> 8));
        if ((tipo[0] == 1 || tipo[0] == 2 || tipo[0] == 5) && (tipo[1] == 1 || tipo[1] == 2) && !dsuf) { L = RMB(0, rg[1], tmp); uint8_t b[12] = { (uint8_t)(0x88 | (tipo[1] == 2)) }; for (int k = 0; k < L; k++) b[1 + k] = tmp[k]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; } }
        if ((tipo[0] == 1 || tipo[0] == 2) && (tipo[1] == 5 || (dsuf && tipo[1] <= 2))) { L = RMB(1, rg[0], tmp); uint8_t b[12] = { (uint8_t)(0x8A | (tipo[0] == 2)) }; for (int k = 0; k < L; k++) b[1 + k] = tmp[k]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; } }
        if ((tipo[0] == 2 || tipo[0] == 5) && tipo[1] == 3) { L = RMB(0, rg[1], tmp); uint8_t b[12] = { 0x8C }; for (int k = 0; k < L; k++) b[1 + k] = tmp[k]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; } }
        if (tipo[0] == 3 && (tipo[1] == 2 || tipo[1] == 5)) { L = RMB(1, rg[0], tmp); uint8_t b[12] = { 0x8E }; for (int k = 0; k < L; k++) b[1 + k] = tmp[k]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; } }
    }
    else if (rot >= 0 && no == 2 && (tipo[0] == 1 || tipo[0] == 2 || tipo[0] == 5)) {
        int w = tipo[0] == 2 || (tipo[0] == 5 && mm[0].w == 1); L = RMB(0, rot, tmp);
        uint8_t b[12]; int k;
        if (tipo[1] == 6) { b[0] = (uint8_t)(0xD0 | w); for (k = 0; k < L; k++) b[1 + k] = tmp[k]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; } }
        if (tipo[1] == 1 && rg[1] == 1) { b[0] = (uint8_t)(0xD2 | w); for (k = 0; k < L; k++) b[1 + k] = tmp[k]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; } }
        if (tipo[1] == 4 && icif[1] == 2) { b[0] = (uint8_t)(0xC0 | w); for (k = 0; k < L; k++) b[1 + k] = tmp[k]; b[1 + L] = (uint8_t)iv[1]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 2); cl[nc++] = L + 2; } }
    }
    else if (jcc >= 0 && no == 1 && tipo[0] == 4) { int32_t d = (int16_t)(uint16_t)(iv[0] - (ip + np + 2)); if (falta) d = 0; if (d >= -128 && d <= 127) FORMA((uint8_t)(0x70 | jcc), (uint8_t)d); else if (err) { *err = "el salto no llega (128 bytes como mucho)"; return 0; } }
    else if ((!dcmp(base, "loopnz") || !dcmp(base, "loopz") || !dcmp(base, "loop") || !dcmp(base, "jcxz")) && no == 1 && tipo[0] == 4) {
        int k = !dcmp(base, "loopnz") ? 0 : !dcmp(base, "loopz") ? 1 : !dcmp(base, "loop") ? 2 : 3; int32_t d = (int16_t)(uint16_t)(iv[0] - (ip + np + 2)); if (falta) d = 0;
        if (d >= -128 && d <= 127) FORMA((uint8_t)(0xE0 + k), (uint8_t)d); else if (err) { *err = "el salto no llega (128 bytes como mucho)"; return 0; }
    }
    else if ((!dcmp(base, "jmp") || !dcmp(base, "call")) && no == 1) {
        int call = base[0] == 'c'; const char *t = opd[0];
        if (!dncmp(t, "short ", 6) && !call) { int32_t v; int cf, ng; if (numero(t + 6, &v, &cf, &ng)) { int32_t d = (int16_t)(uint16_t)(v - (ip + np + 2)); if (falta) d = 0; if (d >= -128 && d <= 127) FORMA(0xEB, (uint8_t)d); else if (err) { *err = "el salto no llega (128 bytes como mucho)"; return 0; } } }
        else if (!dncmp(t, "far ", 4)) {
            const char *z = t + 4; char a[16], bq[16]; uint32_t n = 0; while (*z && *z != ':' && n + 1 < sizeof a) a[n++] = *z++;
            a[n] = 0; int32_t sg, of; int cf, ng;
            if (*z == ':' && numero(a, &sg, &cf, &ng)) { dcp(bq, z + 1, sizeof bq); if (numero(bq, &of, &cf, &ng)) FORMA(call ? 0x9A : 0xEA, (uint8_t)of, (uint8_t)(of >> 8), (uint8_t)sg, (uint8_t)(sg >> 8)); }
            else { struct mem me; if (mem_de(t + 4, &me)) { int k = pon_modrm(tmp, me.mod, call ? 3 : 5, me.rm, me.disp); uint8_t b[12] = { 0xFF }; for (int i = 0; i < k; i++) b[1 + i] = tmp[i]; if (nc < 16) { dmov(c[nc], b, (uint32_t)k + 1); cl[nc++] = k + 1; } segp = me.seg; } }
        }
        else if (tipo[0] == 4) { int32_t d = iv[0] - (ip + np + 3); if (falta) d = 0; FORMA(call ? 0xE8 : 0xE9, (uint8_t)d, (uint8_t)(d >> 8)); }
        else if (tipo[0] == 2 || tipo[0] == 5) { L = RMB(0, call ? 2 : 4, tmp); uint8_t b[12] = { 0xFF }; for (int k = 0; k < L; k++) b[1 + k] = tmp[k]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; } }
    }
    else if ((!dcmp(base, "inc") || !dcmp(base, "dec")) && no == 1) {
        int d = base[0] == 'd';
        if (tipo[0] == 2) FORMA((uint8_t)(0x40 | d << 3 | rg[0]));
        if (tipo[0] == 1 || tipo[0] == 2 || tipo[0] == 5) { int w = tipo[0] == 2 || (tipo[0] == 5 && mm[0].w == 1); L = RMB(0, d, tmp); uint8_t b[12] = { (uint8_t)(0xFE | w) }; for (int k = 0; k < L; k++) b[1 + k] = tmp[k]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; } }
    }
    else if ((!dcmp(base, "push") || !dcmp(base, "pop")) && no == 1) {
        int pop = base[1] == 'o';
        if (tipo[0] == 2) FORMA((uint8_t)((pop ? 0x58 : 0x50) | rg[0]));
        if (tipo[0] == 3) FORMA((uint8_t)(rg[0] << 3 | 6 | pop));
        if (tipo[0] == 4 && !pop) { if (icif[0] == 2) FORMA(0x6A, (uint8_t)iv[0]); if (icif[0] == 4) FORMA(0x68, (uint8_t)iv[0], (uint8_t)(iv[0] >> 8)); }
        if (tipo[0] == 5 || tipo[0] == 2) { L = RMB(0, pop ? 0 : 6, tmp); uint8_t b[12] = { pop ? 0x8F : 0xFF }; for (int k = 0; k < L; k++) b[1 + k] = tmp[k]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; } }
    }
    else if ((!dcmp(base, "test") || !dcmp(base, "xchg")) && no == 2) {
        int xc = base[0] == 'x';
        if (xc && tipo[0] == 2 && rg[0] == 0 && tipo[1] == 2) FORMA((uint8_t)(0x90 | rg[1]));
        if ((tipo[0] == 1 || tipo[0] == 2 || tipo[0] == 5) && (tipo[1] == 1 || tipo[1] == 2)) { L = RMB(0, rg[1], tmp); uint8_t b[12] = { (uint8_t)((xc ? 0x86 : 0x84) | (tipo[1] == 2)) }; for (int k = 0; k < L; k++) b[1 + k] = tmp[k]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; } }
        if (!xc && tipo[1] == 4) {
            if (tipo[0] == 1 && rg[0] == 0) FORMA(0xA8, (uint8_t)iv[1]);
            if (tipo[0] == 2 && rg[0] == 0) FORMA(0xA9, (uint8_t)iv[1], (uint8_t)(iv[1] >> 8));
            int w = tipo[0] == 2 || (tipo[0] == 5 && mm[0].w == 1); L = RMB(0, 0, tmp); uint8_t b[12] = { (uint8_t)(0xF6 | w) }; int k;
            for (k = 0; k < L; k++) { b[1 + k] = tmp[k]; }
            b[1 + L] = (uint8_t)iv[1]; b[2 + L] = (uint8_t)(iv[1] >> 8);
            if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 2 + w); cl[nc++] = L + 2 + w; }
        }
    }
    else if ((!dcmp(base, "not") || !dcmp(base, "neg") || !dcmp(base, "mul") || !dcmp(base, "imul") || !dcmp(base, "div") || !dcmp(base, "idiv")) && no == 1) {
        int f = !dcmp(base, "not") ? 2 : !dcmp(base, "neg") ? 3 : !dcmp(base, "mul") ? 4 : !dcmp(base, "imul") ? 5 : !dcmp(base, "div") ? 6 : 7;
        int w = tipo[0] == 2 || (tipo[0] == 5 && mm[0].w == 1); L = RMB(0, f, tmp); uint8_t b[12] = { (uint8_t)(0xF6 | w) }; for (int k = 0; k < L; k++) b[1 + k] = tmp[k]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; }
    }
    else if (!dcmp(base, "imul") && no == 3 && tipo[0] == 2 && tipo[2] == 4) {
        L = RMB(1, rg[0], tmp); uint8_t b[12] = { icif[2] == 2 ? 0x6B : 0x69 }; int k; for (k = 0; k < L; k++) b[1 + k] = tmp[k]; b[1 + L] = (uint8_t)iv[2]; b[2 + L] = (uint8_t)(iv[2] >> 8);
        if (nc < 16) { dmov(c[nc], b, (uint32_t)L + (icif[2] == 2 ? 2 : 3)); cl[nc++] = L + (icif[2] == 2 ? 2 : 3); }
    }
    else if ((!dcmp(base, "lea") || !dcmp(base, "les") || !dcmp(base, "lds") || !dcmp(base, "bound")) && no == 2 && tipo[0] == 2 && tipo[1] == 5) {
        L = RMB(1, rg[0], tmp); uint8_t b[12] = { base[0] == 'b' ? 0x62 : !dcmp(base, "lea") ? 0x8D : !dcmp(base, "les") ? 0xC4 : 0xC5 }; for (int k = 0; k < L; k++) b[1 + k] = tmp[k]; if (nc < 16) { dmov(c[nc], b, (uint32_t)L + 1); cl[nc++] = L + 1; }
    }
    else if ((!dcmp(base, "in") || !dcmp(base, "out")) && no == 2) {
        int in = base[0] == 'i'; int a = in ? 0 : 1, pp = in ? 1 : 0;
        if (tipo[a] == 1 || tipo[a] == 2) { int w = tipo[a] == 2; if (tipo[pp] == 4) FORMA((uint8_t)((in ? 0xE4 : 0xE6) | w), (uint8_t)iv[pp]); if (tipo[pp] == 2 && rg[pp] == 2) FORMA((uint8_t)((in ? 0xEC : 0xEE) | w)); }
    }
    else if ((!dcmp(base, "ret") || !dcmp(base, "retf")) && no == 1 && tipo[0] == 4) FORMA(base[3] ? 0xCA : 0xC2, (uint8_t)iv[0], (uint8_t)(iv[0] >> 8));
    else if (!dcmp(base, "int") && no == 1 && tipo[0] == 4) FORMA(0xCD, (uint8_t)iv[0]);
    else if ((!dcmp(base, "aam") || !dcmp(base, "aad"))) FORMA(base[2] == 'm' ? 0xD4 : 0xD5, no == 1 && tipo[0] == 4 ? (uint8_t)iv[0] : 0x0A);
    else if (!dcmp(base, "enter") && no == 2 && tipo[0] == 4 && tipo[1] == 4) FORMA(0xC8, (uint8_t)iv[0], (uint8_t)(iv[0] >> 8), (uint8_t)iv[1]);
    else if (no == 0) {
        static const char *const S[] = { "daa","das","aaa","aas","pusha","popa","insb","insw","outsb","outsw","nop","cbw","cwd","wait","pushf","popf","sahf","lahf",
                                         "movsb","movsw","cmpsb","cmpsw","stosb","stosw","lodsb","lodsw","scasb","scasw","ret","retf","leave","int3","into","iret","salc","xlat",
                                         "in","out","hlt","cmc","clc","stc","cli","sti","cld","std",0 };
        static const uint8_t B[] = { 0x27,0x2F,0x37,0x3F,0x60,0x61,0x6C,0x6D,0x6E,0x6F,0x90,0x98,0x99,0x9B,0x9C,0x9D,0x9E,0x9F,
                                     0xA4,0xA5,0xA6,0xA7,0xAA,0xAB,0xAC,0xAD,0xAE,0xAF,0xC3,0xCB,0xC9,0xCC,0xCE,0xCF,0xD6,0xD7,
                                     0x00,0x00,0xF4,0xF5,0xF8,0xF9,0xFA,0xFB,0xFC,0xFD };
        for (int i = 0; S[i]; i++) if (!dcmp(base, S[i]) && B[i]) FORMA(B[i]);
    }
#undef FORMA
#undef RMB
    if (segp >= 0) { if (np < 4) pre[np++] = (uint8_t)(0x26 | segp << 3); }
    /* la que da el mismo texto (en la primera pasada, con etiquetas que aun no se saben, la primera: solo cuenta el largo) */
    if (falta && nc) { int n = 0; for (int k = 0; k < np; k++) out[n++] = pre[k]; for (int k = 0; k < cl[0]; k++) out[n++] = c[0][k]; if (err) *err = 0; return n; }
    for (int i = 0; i < nc; i++) {
        uint8_t b[16]; int n = 0;
        for (int k = 0; k < np; k++) b[n++] = pre[k];
        for (int k = 0; k < cl[i]; k++) b[n++] = c[i][k];
        char t[256], tn[256]; uint32_t de; int fl;
        int l = v30_dis(b, (uint32_t)n, ip, t, sizeof t, 0, 0, &de, &fl);
        if (l != n) continue;
        normaliza(t, tn, sizeof tn, 0);
        if (!dcmp(tn, nl)) { dmov(out, b, (uint32_t)n); if (err) *err = 0; return n; }
    }
    if (err) *err = "no es una instrucci\303\263n del V30MZ (o tiene otra forma: mira el texto que da el desensamblador)";
    return 0;
}
