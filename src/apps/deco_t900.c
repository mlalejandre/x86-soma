/* SOMA_793_DECO_NGP: el TLCS-900/H del Deconstructor (la Neo Geo Pocket): de bytes a texto y de texto a bytes, siguiendo a
 * tlcs900.c. Una instruccion es un prefijo (que dice el operando "A": un registro o una direccion de memoria, y el tamano) y un
 * segundo byte con la operacion (src: leer de memoria; dst: escribir; reg: con registro), o un solo codigo (0x00-0x7F, LDX, SWI).
 * El texto, para que cada uno diga unos bytes concretos:
 *   - registros: w a b c d e h l, wa bc de hl ix iy iz sp, xwa xbc xde xhl xix xiy xiz xsp; con su codigo completo (prefijos C7,
 *     D7, E7 o en (r32+r8)...): r_E1, rw_E0, rx_10;
 *   - memoria: (xhl), (xhl+$12) o (xhl-$12) (8 bits), ($12), ($1234), ($123456), (rx_E0), (xhl+$1234) (16 bits), (xhl+a),
 *     (xhl+wa), (pc+$1234), (-xhl:2) y (xhl+:2) (antes y despues, de 1, 2 o 4);
 *   - el tamano de lo que solo va con memoria, en la palabra: ld.b ($1234), $12; push.w (xhl); add.l (xix), xwa;
 *   - los saltos relativos, con su destino: jr nz, $201234; las condiciones siempre (jp t, ...).
 * El ensamblador no lleva tablas propias: la primera vez desensambla cada segundo byte de cada clase con el operando A como "@" y
 * los ordena por su forma (sin los numeros); para una linea prueba a poner cada operando como A, busca la forma y rellena los
 * numeros, y se queda con la que desensamblada da el mismo texto. Puro: se prueba en el anfitrion (tests/test_deco_793.c). */
#include "deco.h"
#include "deco_int.h"

static int dcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (uint8_t)*a - (uint8_t)*b; }
static int dncmp(const char *a, const char *b, int n) { for (int i = 0; i < n; i++) { if (a[i] != b[i]) return 1; if (!a[i]) return 0; } return 0; }
struct sal { char *o; uint32_t cap, n; };
static void pc_(struct sal *s, char c) { if (s->n + 1 < s->cap) { s->o[s->n++] = c; s->o[s->n] = 0; } }
static void ps(struct sal *s, const char *t) { while (*t) pc_(s, *t++); }
static void phex(struct sal *s, uint32_t v, int cif) { static const char H[] = "0123456789ABCDEF"; pc_(s, '$'); for (int i = cif - 1; i >= 0; i--) pc_(s, H[(v >> (i * 4)) & 15]); }

static const char *const RB[8] = { "w", "a", "b", "c", "d", "e", "h", "l" };
static const char *const RW[8] = { "wa", "bc", "de", "hl", "ix", "iy", "iz", "sp" };
static const char *const RL[8] = { "xwa", "xbc", "xde", "xhl", "xix", "xiy", "xiz", "xsp" };
static const uint8_t COD_B[8] = { 0xE1, 0xE0, 0xE5, 0xE4, 0xE9, 0xE8, 0xED, 0xEC };
static const char *const CC[16] = { "f", "lt", "le", "ule", "ov", "mi", "z", "c", "t", "ge", "gt", "ugt", "nov", "pl", "nz", "nc" };
static const char *const ALU[8] = { "add", "adc", "sub", "sbc", "and", "xor", "or", "cp" };
static const char *const ROT[8] = { "rlc", "rrc", "rl", "rr", "sla", "sra", "sll", "srl" };
static const char SUF[3] = { 'b', 'w', 'l' };

static int cod_valido(uint8_t c) { return c < 0x40 || c >= 0xD0; }
/* un registro por su codigo completo: el nombre corto si lo tiene, o r_XX / rw_XX / rx_XX */
static void reg_cod(struct sal *s, uint8_t c, int t)
{
    if (t == 0) { for (int i = 0; i < 8; i++) if (COD_B[i] == c) { ps(s, RB[i]); return; } ps(s, "r_"); }
    else if (t == 1) { if (c >= 0xE0 && !(c & 3)) { ps(s, RW[(c - 0xE0) >> 2]); return; } ps(s, "rw_"); }
    else { if (c >= 0xE0 && !(c & 3)) { ps(s, RL[(c - 0xE0) >> 2]); return; } ps(s, "rx_"); }
    static const char H[] = "0123456789abcdef"; pc_(s, H[c >> 4]); pc_(s, H[c & 15]);
}
static void reg_lar(struct sal *s, uint8_t c) { ps(s, "rx_"); static const char H[] = "0123456789abcdef"; pc_(s, H[c >> 4]); pc_(s, H[c & 15]); }
static void sgn(struct sal *s, int32_t v, int cif) { if (v < 0) { pc_(s, '-'); v = -v; } else pc_(s, '+'); phex(s, (uint32_t)v, cif); }

/* los campos numericos del cuerpo (lo que va detras del segundo byte), en el orden en que salen en el texto */
enum { C_U = 1, C_R8, C_R16 };                                            /* sin signo; relativo de 8 y de 16 bits (al destino) */
struct campo { uint8_t pos, n, tipo; };
struct cuerpo { int len; int nc; struct campo c[4]; int num_campo[8]; int nnum; };   /* num_campo: de cada numero del texto, su campo (o -1) */
static void num_c(struct sal *s, struct cuerpo *k, const uint8_t *b, int pos, int n)
{
    uint32_t v = 0; for (int i = n - 1; i >= 0; i--) v = v << 8 | b[pos + i];
    phex(s, v, n * 2);
    if (k->nc < 4) { k->c[k->nc].pos = (uint8_t)pos; k->c[k->nc].n = (uint8_t)n; k->c[k->nc].tipo = C_U; }
    if (k->nnum < 8) k->num_campo[k->nnum++] = k->nc;
    k->nc++;
}
static void num_s(struct sal *s, struct cuerpo *k, uint32_t v, int cif) { phex(s, v, cif); if (k->nnum < 8) k->num_campo[k->nnum++] = -1; }   /* un numero que va en el codigo */
static void num_rel(struct sal *s, struct cuerpo *k, const uint8_t *b, int pos, int n, uint32_t base, uint32_t *de)
{
    int32_t d = n == 1 ? (int8_t)b[pos] : (int16_t)(b[pos] | b[pos + 1] << 8);
    uint32_t t = (base + (uint32_t)d) & 0xFFFFFF; *de = t;
    phex(s, t, 6);
    if (k->nc < 4) { k->c[k->nc].pos = (uint8_t)pos; k->c[k->nc].n = (uint8_t)n; k->c[k->nc].tipo = n == 1 ? C_R8 : C_R16; }
    if (k->nnum < 8) k->num_campo[k->nnum++] = k->nc;
    k->nc++;
}
#define NEC(x) do { if (n < (uint32_t)(x)) return 0; } while (0)
enum { K_NADA = 0, K_SRC0, K_SRC1, K_SRC2, K_DST, K_REG0, K_REG1, K_REG2, K_N };

/* el cuerpo de una instruccion con prefijo: b[0] es el segundo byte; a, el texto del operando A; fin: la direccion de detras
 * del prefijo (para los relativos). Devuelve el largo del cuerpo o 0 */
static int cuerpo(const uint8_t *b, uint32_t n, int clase, uint8_t pri, uint8_t cod_, const char *a, uint32_t fin, struct sal *s, struct cuerpo *k, uint32_t *de, int *fl)
{
    NEC(1);
    uint8_t seg = b[0]; int r = seg & 7, len = 1; (void)cod_;
    if (clase >= K_SRC0 && clase <= K_SRC2) {
        int t = clase - K_SRC0;
        if (seg >= 0x80) { ps(s, ALU[(seg >> 4) & 7]); pc_(s, '.'); pc_(s, SUF[t]); pc_(s, ' ');
            if (!(seg & 8)) { ps(s, t == 0 ? RB[r] : t == 1 ? RW[r] : RL[r]); ps(s, ", "); ps(s, a); } else { ps(s, a); ps(s, ", "); ps(s, t == 0 ? RB[r] : t == 1 ? RW[r] : RL[r]); }
            return 1; }
        if (t == 2 && (seg < 0x20 || seg >= 0x28)) return 0;
        switch (seg) {
        case 0x04: ps(s, "push."); pc_(s, SUF[t]); pc_(s, ' '); ps(s, a); return 1;
        case 0x06: case 0x07: if (t) return 0; ps(s, seg == 6 ? "rld a, " : "rrd a, "); ps(s, a); return 1;
        case 0x10: case 0x11: case 0x12: case 0x13: {
            if (pri >= 0xC0 || (pri & 8) || ((pri & 15) != 3 && (pri & 15) != 5)) return 0;
            static const char *const M[4] = { "ldi.", "ldir.", "ldd.", "lddr." };
            ps(s, M[seg & 3]); pc_(s, SUF[t]); ps(s, (pri & 15) == 5 ? " (xix+), (xiy+)" : " (xde+), (xhl+)"); return 1; }
        case 0x14: case 0x15: case 0x16: case 0x17: {
            if (pri >= 0xC0 || (pri & 8)) return 0;
            static const char *const M[4] = { "cpi.", "cpir.", "cpd.", "cpdr." };
            ps(s, M[seg & 3]); pc_(s, SUF[t]); ps(s, t ? " wa, (" : " a, ("); ps(s, RL[pri & 7]); ps(s, (seg & 2) ? "-)" : "+)"); return 1; }
        case 0x19: NEC(3); ps(s, "ld_s."); pc_(s, SUF[t]); ps(s, " ("); num_c(s, k, b, 1, 2); ps(s, "), "); ps(s, a); return 3;   /* _s: la de "src" (la de "dst" escribe igual) */
        default: break;
        }
        switch (seg >> 3) {
        case 0x4: ps(s, "ld."); pc_(s, SUF[t]); pc_(s, ' '); ps(s, t == 0 ? RB[r] : t == 1 ? RW[r] : RL[r]); ps(s, ", "); ps(s, a); return 1;
        case 0x6: ps(s, "ex."); pc_(s, SUF[t]); pc_(s, ' '); ps(s, a); ps(s, ", "); ps(s, t == 0 ? RB[r] : RW[r]); return 1;
        case 0x7: NEC(1 + (t ? 2 : 1)); ps(s, ALU[r]); pc_(s, '.'); pc_(s, SUF[t]); pc_(s, ' '); ps(s, a); ps(s, ", "); num_c(s, k, b, 1, t ? 2 : 1); return 1 + (t ? 2 : 1);
        case 0x8: case 0x9: case 0xA: case 0xB: {
            static const char *const M[4] = { "mul.", "muls.", "div.", "divs." };
            if (t == 0 && !(r & 1)) return 0;
            ps(s, M[(seg >> 3) - 8]); pc_(s, SUF[t]); pc_(s, ' '); ps(s, t == 0 ? RW[r >> 1] : RL[r]); ps(s, ", "); ps(s, a); return 1; }
        case 0xC: case 0xD: ps(s, (seg >> 3) == 0xC ? "inc." : "dec."); pc_(s, SUF[t]); pc_(s, ' '); num_s(s, k, r ? (uint32_t)r : 8u, 2); ps(s, ", "); ps(s, a); return 1;
        case 0xF: ps(s, ROT[r]); pc_(s, '.'); pc_(s, SUF[t]); pc_(s, ' '); ps(s, a); return 1;
        default: return 0;
        }
    }
    if (clase == K_DST) {
        switch (seg) {
        case 0x00: NEC(2); ps(s, pri == 0xF0 ? "ld_p.b " : "ld.b "); ps(s, a); ps(s, ", "); num_c(s, k, b, 1, 1); return 2;   /* _p: la forma larga de 08 y 0A */
        case 0x02: NEC(3); ps(s, pri == 0xF0 ? "ld_p.w " : "ld.w "); ps(s, a); ps(s, ", "); num_c(s, k, b, 1, 2); return 3;
        case 0x04: ps(s, "pop.b "); ps(s, a); return 1;
        case 0x06: ps(s, "pop.w "); ps(s, a); return 1;
        case 0x14: case 0x16: NEC(3); ps(s, seg == 0x14 ? "ld.b " : "ld.w "); ps(s, a); ps(s, ", ("); num_c(s, k, b, 1, 2); pc_(s, ')'); return 3;
        case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x2C: { static const char *const M[5] = { "andcf a, ", "orcf a, ", "xorcf a, ", "ldcf a, ", "stcf a, " }; ps(s, M[seg - 0x28]); ps(s, a); return 1; }
        default: break;
        }
        switch (seg >> 3) {
        case 0x4: ps(s, "lda "); ps(s, RW[r]); ps(s, ", "); ps(s, a); return 1;
        case 0x6: ps(s, "lda "); ps(s, RL[r]); ps(s, ", "); ps(s, a); return 1;
        case 0x8: ps(s, "ld "); ps(s, a); ps(s, ", "); ps(s, RB[r]); return 1;
        case 0xA: ps(s, "ld "); ps(s, a); ps(s, ", "); ps(s, RW[r]); return 1;
        case 0xC: ps(s, "ld "); ps(s, a); ps(s, ", "); ps(s, RL[r]); return 1;
        default: break;
        }
        if (seg >= 0x80 && seg < 0xA8) { static const char *const M[5] = { "andcf ", "orcf ", "xorcf ", "ldcf ", "stcf " }; ps(s, M[(seg - 0x80) >> 3]); num_s(s, k, (uint32_t)r, 1); ps(s, ", "); ps(s, a); return 1; }
        if (seg >= 0xA8 && seg < 0xD0) { static const char *const M[5] = { "tset ", "res ", "set ", "chg ", "bit " }; ps(s, M[(seg - 0xA8) >> 3]); num_s(s, k, (uint32_t)r, 1); ps(s, ", "); ps(s, a); return 1; }
        if (seg >= 0xD0 && seg < 0xE0) { ps(s, "jp "); ps(s, CC[seg & 15]); ps(s, ", "); ps(s, a); *fl = (seg & 15) == 8 ? DECO_FL_FIN : (seg & 15) == 0 ? DECO_FL_SIGUE : DECO_FL_SI; return 1; }
        if (seg >= 0xE0 && seg < 0xF0) { ps(s, "call "); ps(s, CC[seg & 15]); ps(s, ", "); ps(s, a); *fl = (seg & 15) ? DECO_FL_LLAMA : DECO_FL_SIGUE; return 1; }
        if (seg >= 0xF0) { if (pri != 0xB0) return 0; ps(s, "ret "); ps(s, CC[seg & 15]); *fl = (seg & 15) == 8 ? DECO_FL_FIN : DECO_FL_SIGUE; return 1; }
        return 0;
    }
    /* con registro: a es el registro; R, el del segundo byte */
    int t = clase - K_REG0, corto = (pri & 15) >= 8 && pri < 0xF0;
    const char *R = t == 0 ? RB[r] : t == 1 ? RW[r] : RL[r];
    static const uint8_t BASE[16] = { 0x80, 0x90, 0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0 };
    (void)BASE;
    if (seg >= 0x80) {
        int g = seg >> 3;
        switch (g) {
        case 0x10: ps(s, "add "); ps(s, R); ps(s, ", "); ps(s, a); return 1;
        case 0x11: ps(s, "ld "); ps(s, R); ps(s, ", "); ps(s, a); return 1;
        case 0x12: ps(s, "adc "); ps(s, R); ps(s, ", "); ps(s, a); return 1;
        case 0x13: ps(s, "ld.d "); ps(s, a); ps(s, ", "); ps(s, R); return 1;   /* la otra forma de ld R, r: con el destino en el prefijo */
        case 0x14: ps(s, "sub "); ps(s, R); ps(s, ", "); ps(s, a); return 1;
        case 0x15: ps(s, "ld "); ps(s, a); ps(s, ", "); num_s(s, k, (uint32_t)r, 1); return 1;
        case 0x16: ps(s, "sbc "); ps(s, R); ps(s, ", "); ps(s, a); return 1;
        case 0x17: ps(s, "ex "); ps(s, R); ps(s, ", "); ps(s, a); return 1;
        case 0x18: ps(s, "and "); ps(s, R); ps(s, ", "); ps(s, a); return 1;
        case 0x19: NEC(1 + (1 << t)); ps(s, ALU[r]); pc_(s, ' '); ps(s, a); ps(s, ", "); num_c(s, k, b, 1, 1 << t); return 1 + (1 << t);
        case 0x1A: ps(s, "xor "); ps(s, R); ps(s, ", "); ps(s, a); return 1;
        case 0x1B: ps(s, "cp "); ps(s, a); ps(s, ", "); num_s(s, k, (uint32_t)r, 1); return 1;
        case 0x1C: ps(s, "or "); ps(s, R); ps(s, ", "); ps(s, a); return 1;
        case 0x1D: NEC(2); if (b[1] > 15) return 0; ps(s, ROT[r]); pc_(s, ' '); num_c(s, k, b, 1, 1); ps(s, ", "); ps(s, a); return 2;
        case 0x1E: ps(s, "cp "); ps(s, R); ps(s, ", "); ps(s, a); return 1;
        default: ps(s, ROT[r]); ps(s, " a, "); ps(s, a); return 1;
        }
    }
    if (seg >= 0x40 && seg < 0x60) {
        static const char *const M[4] = { "mul ", "muls ", "div ", "divs " };
        if (t == 2 || (t == 0 && !(r & 1))) return 0;
        ps(s, M[(seg - 0x40) >> 3]); ps(s, t == 0 ? RW[r >> 1] : RL[r]); ps(s, ", "); ps(s, a); return 1;
    }
    if (seg >= 0x60 && seg < 0x70) { ps(s, seg >= 0x68 ? "dec " : "inc "); num_s(s, k, r ? (uint32_t)r : 8u, 1); ps(s, ", "); ps(s, a); return 1; }
    if (seg >= 0x70) { if (t == 2) return 0; ps(s, "scc "); ps(s, CC[seg & 15]); ps(s, ", "); ps(s, a); return 1; }
    switch (seg) {
    case 0x03: NEC(1 + (1 << t)); ps(s, corto ? "ld_p " : "ld "); ps(s, a); ps(s, ", "); num_c(s, k, b, 1, 1 << t); return 1 + (1 << t);   /* _p: con el prefijo corto (lo mismo que 20-47) */
    case 0x04: ps(s, corto ? "push_p " : "push "); ps(s, a); return 1;
    case 0x05: ps(s, corto ? "pop_p " : "pop "); ps(s, a); return 1;
    case 0x06: if (t == 2) return 0; ps(s, "cpl "); ps(s, a); return 1;
    case 0x07: if (t == 2) return 0; ps(s, "neg "); ps(s, a); return 1;
    case 0x08: case 0x09: case 0x0A: case 0x0B: {
        if (t == 2) return 0;
        static const char *const M[4] = { "mul ", "muls ", "div ", "divs " };
        NEC(1 + (1 << t)); ps(s, M[seg - 8]); ps(s, a); ps(s, ", "); num_c(s, k, b, 1, 1 << t); return 1 + (1 << t); }
    case 0x0C: if (t != 2) return 0; NEC(3); ps(s, "link "); ps(s, a); ps(s, ", "); num_c(s, k, b, 1, 2); return 3;
    case 0x0D: if (t != 2) return 0; ps(s, "unlk "); ps(s, a); return 1;
    case 0x0E: case 0x0F: if (t != 1) return 0; ps(s, seg == 0x0E ? "bs1f a, " : "bs1b a, "); ps(s, a); return 1;
    case 0x10: if (t != 0) return 0; ps(s, "daa "); ps(s, a); return 1;
    case 0x12: case 0x13: case 0x14: if (t == 0) return 0; ps(s, seg == 0x12 ? "extz " : seg == 0x13 ? "exts " : "paa "); ps(s, a); return 1;
    case 0x16: if (t != 1) return 0; ps(s, "mirr "); ps(s, a); return 1;
    case 0x19: if (t != 2) return 0; ps(s, "mula "); ps(s, a); return 1;
    case 0x1C: if (t == 2) return 0; NEC(2); ps(s, "djnz "); ps(s, a); ps(s, ", "); num_rel(s, k, b, 1, 1, fin + 2, de); *fl = DECO_FL_SI; return 2;
    case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x30: case 0x31: case 0x32: case 0x33: case 0x34: {
        if (t == 2) return 0;
        NEC(2); if (b[1] > (t ? 15 : 7)) return 0;
        static const char *const M[16] = { "andcf ", "orcf ", "xorcf ", "ldcf ", "stcf ", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, *const N[5] = { "res ", "set ", "chg ", "bit ", "tset " };
        ps(s, seg < 0x30 ? M[seg - 0x20] : N[seg - 0x30]); num_c(s, k, b, 1, 1); ps(s, ", "); ps(s, a); return 2; }
    case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x2C: { if (t == 2) return 0; static const char *const M[5] = { "andcf a, ", "orcf a, ", "xorcf a, ", "ldcf a, ", "stcf a, " }; ps(s, M[seg - 0x28]); ps(s, a); return 1; }
    case 0x2E: if (t == 2) return 0; NEC(2); ps(s, "ldc "); num_c(s, k, b, 1, 1); ps(s, ", "); ps(s, a); return 2;
    case 0x2F: if (t == 2) return 0; NEC(2); ps(s, "ldc "); ps(s, a); ps(s, ", "); num_c(s, k, b, 1, 1); return 2;
    case 0x38: case 0x39: case 0x3A: case 0x3C: case 0x3D: case 0x3E: {
        if (t != 1) return 0;
        static const char *const M[8] = { "minc1 ", "minc2 ", "minc4 ", 0, "mdec1 ", "mdec2 ", "mdec4 ", 0 };
        NEC(3); ps(s, M[seg - 0x38]); num_c(s, k, b, 1, 2); ps(s, ", "); ps(s, a); return 3; }
    default: return 0;
    }
    (void)len;
}

/* el operando A de un prefijo: su texto y cuantos bytes ocupa (con el prefijo). clase: K_* */
static int operando(const uint8_t *b, uint32_t n, uint32_t pc, char *a, uint32_t cap, int *clase, uint8_t *cod)
{
    struct sal s = { a, cap, 0 }; if (cap) a[0] = 0;
    uint8_t p = b[0];
    if (p >= 0x80 && p < 0xC0) {
        *clase = p >= 0xB0 ? K_DST : K_SRC0 + ((p >> 4) & 3);
        pc_(&s, '('); ps(&s, RL[p & 7]);
        if (p & 8) { NEC(2); int8_t d = (int8_t)b[1]; sgn(&s, d, 2); pc_(&s, ')'); return 2; }
        pc_(&s, ')'); return 1;
    }
    if (p < 0xC0) return 0;
    int k = p & 15, t = (p >> 4) & 3;
    if (k < 6) {
        *clase = p >= 0xF0 ? K_DST : K_SRC0 + t;
        switch (k) {
        case 0: NEC(2); pc_(&s, '('); phex(&s, b[1], 2); pc_(&s, ')'); return 2;
        case 1: NEC(3); pc_(&s, '('); phex(&s, (uint32_t)(b[1] | b[2] << 8), 4); pc_(&s, ')'); return 3;
        case 2: NEC(4); pc_(&s, '('); phex(&s, (uint32_t)(b[1] | b[2] << 8 | b[3] << 16), 6); pc_(&s, ')'); return 4;
        case 3: {
            NEC(2); uint8_t d = b[1];
            if (d == 0x03 || d == 0x07) {
                NEC(4); uint8_t r32 = b[2], rr = b[3];
                if (!cod_valido(r32) || (r32 & 3) || !cod_valido(rr) || (d == 0x07 && (rr & 1))) return 0;
                pc_(&s, '('); reg_cod(&s, r32, 2); pc_(&s, '+'); reg_cod(&s, rr, d == 0x03 ? 0 : 1); pc_(&s, ')'); return 4;
            }
            if (d == 0x13) { NEC(4); int16_t dd = (int16_t)(b[2] | b[3] << 8); ps(&s, "(pc"); sgn(&s, dd, 4); pc_(&s, ')'); (void)pc; return 4; }
            uint8_t rc = (uint8_t)(d & 0xFC);
            if (!cod_valido(rc) || (d & 3) > 1) return 0;
            if ((d & 3) == 0) { pc_(&s, '('); reg_lar(&s, rc); pc_(&s, ')'); return 2; }
            NEC(4); int16_t dd = (int16_t)(b[2] | b[3] << 8);
            pc_(&s, '('); reg_cod(&s, rc, 2); sgn(&s, dd, 4); pc_(&s, ')'); return 4; }
        default: {
            NEC(2); uint8_t d = b[1], rc = (uint8_t)(d & 0xFC);
            if (!cod_valido(rc)) return 0;
            static const char PASO[4] = { '1', '2', '4', '0' };
            pc_(&s, '(');
            if (k == 4) { pc_(&s, '-'); reg_cod(&s, rc, 2); } else { reg_cod(&s, rc, 2); pc_(&s, '+'); }
            pc_(&s, ':'); pc_(&s, PASO[d & 3]); pc_(&s, ')'); return 2; }
        }
    }
    if (p == 0xC7 || p == 0xD7 || p == 0xE7) {
        NEC(2); uint8_t c = b[1];
        if (!cod_valido(c) || (t == 1 && (c & 1)) || (t == 2 && (c & 3))) return 0;
        *clase = K_REG0 + t; *cod = c;
        static const char *const P[3] = { "r_", "rw_", "rx_" }; ps(&s, P[t]);
        static const char H[] = "0123456789abcdef"; pc_(&s, H[c >> 4]); pc_(&s, H[c & 15]); return 2;
    }
    if (k >= 8 && p < 0xF0) { *clase = K_REG0 + t; *cod = t == 0 ? COD_B[p & 7] : (uint8_t)(0xE0 + (p & 7) * 4); ps(&s, t == 0 ? RB[p & 7] : t == 1 ? RW[p & 7] : RL[p & 7]); return 1; }
    return 0;
}

/* lo que va sin prefijo: un codigo y sus numeros */
static int solo(const uint8_t *b, uint32_t n, uint32_t pc, struct sal *s, struct cuerpo *k, uint32_t *de, int *fl)
{
    uint8_t p = b[0];
    switch (p) {
    case 0x00: ps(s, "nop"); return 1;
    case 0x02: ps(s, "push sr"); return 1;
    case 0x03: ps(s, "pop sr"); return 1;
    case 0x05: ps(s, "halt"); return 1;
    case 0x06: NEC(2); if (b[1] > 7) return 0; ps(s, "ei "); num_c(s, k, b, 1, 1); return 2;
    case 0x07: ps(s, "reti"); *fl = DECO_FL_FIN; return 1;
    case 0x08: NEC(3); ps(s, "ld.b ("); num_c(s, k, b, 1, 1); ps(s, "), "); num_c(s, k, b, 2, 1); return 3;
    case 0x09: NEC(2); ps(s, "push.b "); num_c(s, k, b, 1, 1); return 2;
    case 0x0A: NEC(4); ps(s, "ld.w ("); num_c(s, k, b, 1, 1); ps(s, "), "); num_c(s, k, b, 2, 2); return 4;
    case 0x0B: NEC(3); ps(s, "push.w "); num_c(s, k, b, 1, 2); return 3;
    case 0x0C: ps(s, "incf"); return 1;
    case 0x0D: ps(s, "decf"); return 1;
    case 0x0E: ps(s, "ret"); *fl = DECO_FL_FIN; return 1;
    case 0x0F: NEC(3); ps(s, "retd "); num_c(s, k, b, 1, 2); *fl = DECO_FL_FIN; return 3;
    case 0x10: ps(s, "rcf"); return 1;
    case 0x11: ps(s, "scf"); return 1;
    case 0x12: ps(s, "ccf"); return 1;
    case 0x13: ps(s, "zcf"); return 1;
    case 0x14: ps(s, "push a"); return 1;
    case 0x15: ps(s, "pop a"); return 1;
    case 0x16: ps(s, "ex f, f'"); return 1;
    case 0x17: NEC(2); if (b[1] > 3) return 0; ps(s, "ldf "); num_c(s, k, b, 1, 1); return 2;
    case 0x18: ps(s, "push f"); return 1;
    case 0x19: ps(s, "pop f"); return 1;
    case 0x1A: case 0x1C: NEC(3); ps(s, p == 0x1A ? "jp " : "call "); num_c(s, k, b, 1, 2); *de = (uint32_t)(b[1] | b[2] << 8); *fl = p == 0x1A ? DECO_FL_SALTO : DECO_FL_LLAMA; return 3;
    case 0x1B: case 0x1D: NEC(4); ps(s, p == 0x1B ? "jp " : "call "); num_c(s, k, b, 1, 3); *de = (uint32_t)(b[1] | b[2] << 8 | b[3] << 16); *fl = p == 0x1B ? DECO_FL_SALTO : DECO_FL_LLAMA; return 4;
    case 0x1E: NEC(3); ps(s, "calr "); num_rel(s, k, b, 1, 2, pc + 3, de); *fl = DECO_FL_LLAMA; return 3;
    case 0xF7: NEC(6); if (b[1] || b[3] || b[5]) return 0; ps(s, "ldx ("); num_c(s, k, b, 2, 1); ps(s, "), "); num_c(s, k, b, 4, 1); return 6;
    default: break;
    }
    if (p >= 0xF8) { ps(s, "swi "); num_s(s, k, (uint32_t)(p & 7), 1); return 1; }
    if (p >= 0x20 && p < 0x28) { NEC(2); ps(s, "ld "); ps(s, RB[p & 7]); ps(s, ", "); num_c(s, k, b, 1, 1); return 2; }
    if (p >= 0x28 && p < 0x30) { ps(s, "push "); ps(s, RW[p & 7]); return 1; }
    if (p >= 0x30 && p < 0x38) { NEC(3); ps(s, "ld "); ps(s, RW[p & 7]); ps(s, ", "); num_c(s, k, b, 1, 2); return 3; }
    if (p >= 0x38 && p < 0x40) { ps(s, "push "); ps(s, RL[p & 7]); return 1; }
    if (p >= 0x40 && p < 0x48) { NEC(5); ps(s, "ld "); ps(s, RL[p & 7]); ps(s, ", "); num_c(s, k, b, 1, 4); return 5; }
    if (p >= 0x48 && p < 0x50) { ps(s, "pop "); ps(s, RW[p & 7]); return 1; }
    if (p >= 0x58 && p < 0x60) { ps(s, "pop "); ps(s, RL[p & 7]); return 1; }
    if (p >= 0x60 && p < 0x80) {
        int l = p < 0x70 ? 2 : 3; NEC(l);
        ps(s, p < 0x70 ? "jr " : "jrl "); ps(s, CC[p & 15]); ps(s, ", "); num_rel(s, k, b, 1, l - 1, pc + (uint32_t)l, de);
        *fl = (p & 15) == 8 ? DECO_FL_SALTO : (p & 15) == 0 ? DECO_FL_SIGUE : DECO_FL_SI;
        return l;
    }
    return 0;
}

/* la instruccion entera. a_falso: si no es 0, el operando A se escribe asi (para las formas del ensamblador) */
static int dis_todo(const uint8_t *b, uint32_t n, uint32_t pc, char *o, uint32_t cap, struct cuerpo *k, int *clase, uint32_t *de, int *fl, int *pre)
{
    struct sal s = { o, cap, 0 }; if (cap) o[0] = 0;
    dzero(k, sizeof *k); *de = 0xFFFFFFFFu; *fl = DECO_FL_SIGUE; *clase = K_NADA; *pre = 0;
    if (n < 1) return 0;
    uint8_t p = b[0];
    if (p < 0x80 || p == 0xF7 || p >= 0xF8) { int l = solo(b, n, pc, &s, k, de, fl); return l; }
    char a[48]; uint8_t cod = 0;
    int la = operando(b, n, pc, a, sizeof a, clase, &cod);
    if (!la) return 0;
    *pre = la;
    int lc = cuerpo(b + la, n - (uint32_t)la, *clase, p, cod, a, pc + (uint32_t)la, &s, k, de, fl);
    if (!lc) return 0;
    for (int i = 0; i < k->nc && i < 4; i++) k->c[i].pos = (uint8_t)(k->c[i].pos + la);
    /* los saltos a una direccion absoluta: su destino */
    if (*clase == K_DST && b[la] >= 0xD0 && b[la] < 0xF0 && p >= 0xC0 && (p & 15) <= 2) {
        uint32_t d = b[1]; if ((p & 15) >= 1) d |= (uint32_t)b[2] << 8; if ((p & 15) == 2) d |= (uint32_t)b[3] << 16;
        *de = d;
        if (*fl == DECO_FL_FIN) *fl = DECO_FL_SALTO;
    }
    return la + lc;
}
int t900_dis(const uint8_t *b, uint32_t n, uint32_t pc, char *o, uint32_t cap, const char *(*et)(void *, uint32_t), void *ctx, uint32_t *destino, int *flujo)
{
    struct cuerpo k; int clase, fl, pre; uint32_t de;
    int l = dis_todo(b, n, pc, o, cap, &k, &clase, &de, &fl, &pre);
    if (!l) { if (cap) o[0] = 0; return 0; }
    if (destino) *destino = de;
    if (flujo) *flujo = fl;
    /* las etiquetas: el destino de los saltos (relativos o absolutos de 16 y 24 bits) */
    if (et && de != 0xFFFFFFFFu) {
        const char *e = et(ctx, de);
        if (e) {
            /* se cambia el ultimo numero del texto (el destino) por la etiqueta */
            char *u = 0; for (char *q = o; *q; q++) if (*q == '$') u = q;
            int cif = 0; if (u) while ((u[1 + cif] >= '0' && u[1 + cif] <= '9') || (u[1 + cif] >= 'A' && u[1 + cif] <= 'F')) cif++;
            if (u && cif == 6) {
                char *z = u + 1; while ((*z >= '0' && *z <= '9') || (*z >= 'A' && *z <= 'F')) z++;
                char resto[64]; dcp(resto, z, sizeof resto);
                uint32_t pos = (uint32_t)(u - o); struct sal s = { o, cap, pos }; o[pos] = 0; ps(&s, e); ps(&s, resto);
            }
        }
    }
    return l;
}
int t900_largo(const uint8_t *b, uint32_t n) { char t[96]; return t900_dis(b, n, 0, t, sizeof t, 0, 0, 0, 0); }

/* ---------------------------------------------------------------- de texto a bytes */
/* las formas: por cada clase y segundo byte (y cada codigo sin prefijo), el texto con el operando A como "@", sin los numeros */
#define FORMAS 4096
#define CUBOS 2048
static struct { uint8_t clase, seg, pri, fijo; } g_f[FORMAS]; static uint32_t g_nf, g_ini[CUBOS], g_cuenta[CUBOS]; static uint16_t g_orden[FORMAS]; static int g_hecho;
static uint32_t clave(const char *t)
{
    uint32_t h = 2166136261u;
    for (; *t; t++) {
        if (*t == '$') { h = (h ^ '$') * 16777619u; while ((t[1] >= '0' && t[1] <= '9') || (t[1] >= 'A' && t[1] <= 'F')) t++; continue; }
        h = (h ^ (uint8_t)*t) * 16777619u;
    }
    return h & (CUBOS - 1);
}
static int forma(int clase, uint8_t seg, uint8_t pri, char *o, uint32_t cap, struct cuerpo *k)
{
    uint8_t b[16]; dzero(b, sizeof b); b[0] = seg;
    struct sal s = { o, cap, 0 }; if (cap) o[0] = 0;
    uint32_t de; int fl = 0;
    dzero(k, sizeof *k);
    static const uint8_t PRI[K_N] = { 0, 0x83, 0x93, 0xA3, 0xB0, 0xC9, 0xD8, 0xE8 };
    if (clase == K_NADA) { if (!(seg < 0x80 || seg == 0xF7 || seg >= 0xF8)) return 0; return solo(b, 16, 0, &s, k, &de, &fl); }
    return cuerpo(b, 16, clase, pri ? pri : PRI[clase], 0, "@", 0, &s, k, &de, &fl);
}
static void prepara(void)
{
    if (g_hecho) return;
    char t[96]; struct cuerpo k;
    g_nf = 0;
    for (int c = 0; c < K_N; c++) for (int sg = 0; sg < 256; sg++) {
        if (!forma(c, (uint8_t)sg, 0, t, sizeof t, &k) || g_nf >= FORMAS) continue;
        int con_a = 0; for (const char *z = t; *z; z++) if (*z == '@') con_a = 1;
        if (con_a || c == K_NADA) {
            g_f[g_nf].clase = (uint8_t)c; g_f[g_nf].seg = (uint8_t)sg; g_f[g_nf].pri = 0; g_f[g_nf].fijo = 0; g_nf++;
            /* la otra variante del texto (el prefijo largo del registro, o F0 en las de 8 bits de direccion), si es distinta */
            uint8_t otro = c == K_DST ? 0xF0 : c >= K_REG0 ? (uint8_t)(0xC7 + (c - K_REG0) * 0x10) : 0;
            char t3[96]; struct cuerpo k3;
            if (otro && g_nf < FORMAS && forma(c, (uint8_t)sg, otro, t3, sizeof t3, &k3) && dcmp(t3, t)) { g_f[g_nf].clase = (uint8_t)c; g_f[g_nf].seg = (uint8_t)sg; g_f[g_nf].pri = otro; g_f[g_nf].fijo = 0; g_nf++; }
            continue;
        }
        /* sin el operando A en el texto (ldi, cpi, ret cc): con cada prefijo corto que la acepte */
        uint8_t base = c == K_DST ? 0xB0 : (uint8_t)(0x80 + (c - K_SRC0) * 0x10);
        for (int r = 0; r < 8 && g_nf < FORMAS; r++) if (forma(c, (uint8_t)sg, (uint8_t)(base + r), t, sizeof t, &k)) { g_f[g_nf].clase = (uint8_t)c; g_f[g_nf].seg = (uint8_t)sg; g_f[g_nf].pri = (uint8_t)(base + r); g_f[g_nf].fijo = 1; g_nf++; }
    }
    for (int i = 0; i < CUBOS; i++) g_cuenta[i] = 0;
    static uint32_t cl[FORMAS];
    for (uint32_t i = 0; i < g_nf; i++) { forma(g_f[i].clase, g_f[i].seg, g_f[i].pri, t, sizeof t, &k); cl[i] = clave(t); g_cuenta[cl[i]]++; }
    uint32_t p = 0; for (int i = 0; i < CUBOS; i++) { g_ini[i] = p; p += g_cuenta[i]; g_cuenta[i] = 0; }
    for (uint32_t i = 0; i < g_nf; i++) g_orden[g_ini[cl[i]] + g_cuenta[cl[i]]++] = (uint16_t)i;
    g_hecho = 1;
}
/* minusculas (menos las cifras de los numeros), un espacio tras la palabra, ", " entre operandos fuera de parentesis; igual: deja
 * las mayusculas (las etiquetas se buscan tal cual) */
static void normaliza(const char *a, char *o, uint32_t cap, int igual)
{
    char t[256]; uint32_t n = 0; int num = 0, par = 0;
    while (*a == ' ' || *a == '\t') a++;
    while (*a && *a != ' ' && *a != '\t' && *a != ';' && n + 2 < sizeof t) { char c = *a++; t[n++] = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c); }
    while (*a == ' ' || *a == '\t') a++;
    if (*a && *a != ';' && n + 2 < sizeof t) t[n++] = ' ';
    for (; *a && *a != ';' && n + 3 < sizeof t; a++) {
        char c = *a;
        if (c == ' ' || c == '\t') continue;
        if (c == '$') num = 1; else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) num = 0;
        if (num && c >= 'a' && c <= 'f') c = (char)(c - 32);
        else if (!igual && !num && c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (c == '(') par++; else if (c == ')') par--;
        t[n++] = c;
        if (c == ',' && !par) t[n++] = ' ';
    }
    t[n] = 0; dcp(o, t, cap);
}
static int es_letra(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (c >= '0' && c <= '9') || c == '\''; }
static int reservada(const char *w)
{
    char m[16]; int i = 0; for (; w[i] && i < 15; i++) m[i] = (char)(w[i] >= 'A' && w[i] <= 'Z' ? w[i] + 32 : w[i]);
    m[i] = 0;
    for (int k = 0; k < 8; k++) if (!dcmp(m, RB[k]) || !dcmp(m, RW[k]) || !dcmp(m, RL[k])) return 1;
    for (int k = 0; k < 16; k++) if (!dcmp(m, CC[k])) return 1;
    if (!dcmp(m, "pc") || !dcmp(m, "sr") || !dcmp(m, "f") || !dcmp(m, "f'")) return 1;
    if ((m[0] == 'r' && m[1] == '_') || (m[0] == 'r' && (m[1] == 'w' || m[1] == 'x') && m[2] == '_')) return 1;
    return 0;
}
static int hexv(const char *p, uint32_t *v, int *cif)
{
    if (*p != '$') return 0;
    p++; *v = 0; *cif = 0;
    while ((*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'F')) { *v = *v * 16 + (uint32_t)(*p >= 'A' ? *p - 'A' + 10 : *p - '0'); p++; (*cif)++; }
    return *cif;
}
/* un registro por su nombre: t (0 byte, 1 palabra, 2 largo), el codigo y si es de los ocho cortos (r 0-7) */
static int reg_de(const char *w, uint32_t lw, int *t, uint8_t *cod, int *corto)
{
    for (int k = 0; k < 8; k++) {
        if (dl(RB[k]) == lw && !dncmp(w, RB[k], (int)lw)) { *t = 0; *cod = COD_B[k]; *corto = k; return 1; }
        if (dl(RW[k]) == lw && !dncmp(w, RW[k], (int)lw)) { *t = 1; *cod = (uint8_t)(0xE0 + k * 4); *corto = k; return 1; }
        if (dl(RL[k]) == lw && !dncmp(w, RL[k], (int)lw)) { *t = 2; *cod = (uint8_t)(0xE0 + k * 4); *corto = k; return 1; }
    }
    int pfx = !dncmp(w, "r_", 2) ? 2 : (!dncmp(w, "rw_", 3) || !dncmp(w, "rx_", 3)) ? 3 : 0;
    if (!pfx || lw != (uint32_t)pfx + 2) return 0;
    uint32_t v = 0;
    for (int i = 0; i < 2; i++) { char c = w[pfx + i]; if (c >= 'a' && c <= 'f') c = (char)(c - 32); if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'))) return 0; v = v * 16 + (uint32_t)(c >= 'A' ? c - 'A' + 10 : c - '0'); }
    *t = pfx == 2 ? 0 : w[1] == 'w' ? 1 : 2; *cod = (uint8_t)v; *corto = -1; return 1;
}
/* el operando A desde su texto: los bytes del prefijo (con el de la clase dicha) */
struct opa { int es_reg, t; uint8_t cod; int corto; uint8_t mem[6]; int nmem; };   /* mem[0]: el modo (0-7: (R), 8-15: (R+d8), 0x10+k: C0+k) */
static int lee_opa(const char *x, uint32_t lx, struct opa *a)
{
    dzero(a, sizeof *a);
    if (lx >= 2 && x[0] == '(' && x[lx - 1] == ')') {
        const char *p = x + 1; uint32_t l = lx - 2; uint32_t v; int cif;
        a->es_reg = 0;
        if (hexv(p, &v, &cif) && (uint32_t)cif + 1 == l) {
            if (cif == 2) { a->mem[0] = 0x10; a->mem[1] = (uint8_t)v; a->nmem = 2; return 1; }
            if (cif == 4) { a->mem[0] = 0x11; a->mem[1] = (uint8_t)v; a->mem[2] = (uint8_t)(v >> 8); a->nmem = 3; return 1; }
            if (cif == 6) { a->mem[0] = 0x12; a->mem[1] = (uint8_t)v; a->mem[2] = (uint8_t)(v >> 8); a->mem[3] = (uint8_t)(v >> 16); a->nmem = 4; return 1; }
            return 0;
        }
        int pre = 0; if (*p == '-') { pre = 1; p++; l--; }
        uint32_t i = 0; while (i < l && p[i] != '+' && p[i] != '-' && p[i] != ':') i++;
        int t, corto; uint8_t cod;
        if (!dncmp(p, "pc", 2) && i == 2) {
            if (pre || i >= l) return 0;
            int neg = p[i] == '-'; if (!hexv(p + i + 1, &v, &cif) || cif != 4 || (uint32_t)i + 1 + 5 != l) return 0;
            int32_t d = neg ? -(int32_t)v : (int32_t)v; a->mem[0] = 0x13; a->mem[1] = 0x13; a->mem[2] = (uint8_t)d; a->mem[3] = (uint8_t)(d >> 8); a->nmem = 4; return 1;
        }
        if (!reg_de(p, i, &t, &cod, &corto) || t != 2) return 0;
        if (pre) {                                                           /* (-r:n) */
            if (i + 2 != l - 0 - 0 && !(i + 2 == l)) return 0;
            if (p[i] != ':' || i + 2 != l) return 0;
            int st = p[i + 1] == '1' ? 0 : p[i + 1] == '2' ? 1 : p[i + 1] == '4' ? 2 : p[i + 1] == '0' ? 3 : -1; if (st < 0) return 0;
            a->mem[0] = 0x14; a->mem[1] = (uint8_t)(cod | st); a->nmem = 2; return 1;
        }
        if (i == l) {                                                        /* (r) */
            if (corto >= 0 && p[0] != 'r') { a->mem[0] = (uint8_t)corto; a->nmem = 1; return 1; }
            a->mem[0] = 0x13; a->mem[1] = cod; a->nmem = 2; return 1;
        }
        if (p[i] == '+' && i + 3 == l && p[i + 1] == ':') {                 /* (r+:n) */
            int st = p[i + 2] == '1' ? 0 : p[i + 2] == '2' ? 1 : p[i + 2] == '4' ? 2 : p[i + 2] == '0' ? 3 : -1; if (st < 0) return 0;
            a->mem[0] = 0x15; a->mem[1] = (uint8_t)(cod | st); a->nmem = 2; return 1;
        }
        int neg = p[i] == '-';
        if (hexv(p + i + 1, &v, &cif) && (uint32_t)(i + 1 + 1 + (uint32_t)cif) == l) {
            int32_t d = neg ? -(int32_t)v : (int32_t)v;
            if (cif == 2) { if (corto < 0 || p[0] == 'r' || d < -128 || d > 127) return 0; a->mem[0] = (uint8_t)(8 + corto); a->mem[1] = (uint8_t)d; a->nmem = 2; return 1; }
            if (cif == 4) { if (d < -32768 || d > 32767) return 0; a->mem[0] = 0x13; a->mem[1] = (uint8_t)(cod | 1); a->mem[2] = (uint8_t)d; a->mem[3] = (uint8_t)(d >> 8); a->nmem = 4; return 1; }
            return 0;
        }
        if (neg) return 0;
        int t2, c2; uint8_t cod2;                                            /* (r+r8) o (r+r16) */
        if (!reg_de(p + i + 1, l - i - 1, &t2, &cod2, &c2) || t2 == 2) return 0;
        a->mem[0] = 0x13; a->mem[1] = t2 == 0 ? 0x03 : 0x07; a->mem[2] = cod; a->mem[3] = cod2; a->nmem = 4; return 1;
    }
    int t, corto; uint8_t cod;
    if (!reg_de(x, lx, &t, &cod, &corto)) return 0;
    a->es_reg = 1; a->t = t; a->cod = cod; a->corto = (corto >= 0 && x[0] != 'r') ? corto : -1;
    return 1;
}
/* los bytes del prefijo de la clase */
static int pon_prefijo(const struct opa *a, int clase, uint8_t *o)
{
    if (a->es_reg) {
        if (clase < K_REG0 || clase - K_REG0 != a->t) return 0;
        static const uint8_t CORTO[3] = { 0xC8, 0xD8, 0xE8 }, LARGO[3] = { 0xC7, 0xD7, 0xE7 };
        if (a->corto >= 0) { o[0] = (uint8_t)(CORTO[a->t] + a->corto); return 1; }
        o[0] = LARGO[a->t]; o[1] = a->cod; return 2;
    }
    if (clase < K_SRC0 || clase > K_DST) return 0;
    int dst = clase == K_DST, t = clase - K_SRC0;
    uint8_t m = a->mem[0];
    if (m < 16) {                                                            /* (R) y (R+d8) */
        o[0] = (uint8_t)((dst ? 0xB0 : 0x80 + t * 0x10) + m);
        if (m >= 8) { o[1] = a->mem[1]; return 2; }
        return 1;
    }
    o[0] = (uint8_t)((dst ? 0xF0 : 0xC0 + t * 0x10) + (m - 0x10));
    for (int i = 1; i < a->nmem; i++) o[i] = a->mem[i];
    return a->nmem;
}
int t900_ensambla(const char *lin, uint32_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err)
{
    char nl[256], rs[256];
    normaliza(lin, nl, sizeof nl, 1);
    /* las etiquetas, por su valor (6 cifras) */
    uint32_t k = 0; const char *p = nl; int primera = 1, falta = 0;
    while (*p && k + 12 < sizeof rs) {
        if (primera) { while (*p && *p != ' ') rs[k++] = *p++; primera = 0; continue; }
        if (es_letra(*p) && !(*p >= '0' && *p <= '9') && *p != '\'' && !es_letra(p[-1]) && p[-1] != '$') {
            char w[64]; uint32_t n = 0; const char *q = p;
            while (es_letra(*q) && n + 1 < sizeof w) w[n++] = *q++;
            w[n] = 0;
            if (!reservada(w)) {
                int32_t v = 0;
                if (!(sim && !sim(ctx, w, &v))) { falta = 1; v = (int32_t)pc; }
                static const char H[] = "0123456789ABCDEF"; rs[k++] = '$'; for (int i = 5; i >= 0; i--) rs[k++] = H[((uint32_t)v >> (i * 4)) & 15];
                p = q; continue;
            }
            for (const char *z = p; z < q; z++) rs[k++] = (char)(*z >= 'A' && *z <= 'Z' ? *z + 32 : *z);
            p = q; continue;
        }
        rs[k++] = *p++;
    }
    rs[k] = 0;
    normaliza(rs, nl, sizeof nl, 0);
    if (!nl[0]) { if (err) *err = "linea vacia"; return 0; }
    prepara();
    /* los operandos (separados por ", " fuera de los parentesis) */
    const char *ops[4]; uint32_t lop[4]; int nop = 0;
    const char *q = nl; while (*q && *q != ' ') q++;
    if (*q == ' ') {
        q++;
        while (*q && nop < 4) {
            const char *ini = q; int par = 0;
            while (*q && !(*q == ',' && !par)) { if (*q == '(') par++; else if (*q == ')') par--; q++; }
            ops[nop] = ini; lop[nop] = (uint32_t)(q - ini); nop++;
            if (*q == ',') q += 2;
        }
    }
    char tpl[256], t2[128]; struct cuerpo cu; uint8_t b[16];
    /* con el operando i como A (i = -1: sin prefijo) */
    for (int i = -1; i < nop; i++) {
        struct opa a;
        if (i >= 0) {
            if (!lee_opa(ops[i], lop[i], &a)) continue;
            uint32_t pre = (uint32_t)(ops[i] - nl);
            dcp(tpl, nl, pre + 1); dcp(tpl + pre, "@", 2); dcp(tpl + pre + 1, ops[i] + lop[i], sizeof tpl - pre - 1);
        } else dcp(tpl, nl, sizeof tpl);
        uint32_t c = clave(tpl);
        /* los numeros del texto fuera del operando A, en orden */
        uint32_t nums[8]; int nn = 0;
        for (const char *z = nl; *z && nn < 8; z++) {
            if (i >= 0 && z >= ops[i] && z < ops[i] + lop[i]) continue;
            uint32_t v; int cif; if (*z == '$' && hexv(z, &v, &cif)) { nums[nn++] = v; z += cif; }
        }
        for (uint32_t j = g_ini[c]; j < g_ini[c] + g_cuenta[c]; j++) {
            int clase = g_f[g_orden[j]].clase; uint8_t seg = g_f[g_orden[j]].seg, fpri = g_f[g_orden[j]].pri, fijo = g_f[g_orden[j]].fijo;
            if ((i < 0) != (clase == K_NADA || fijo)) continue;
            if (!forma(clase, seg, fpri, t2, sizeof t2, &cu) || clave(t2) != c || cu.nnum != nn) continue;
            dzero(b, sizeof b);
            int lp = 0;
            if (i >= 0) { lp = pon_prefijo(&a, clase, b); if (!lp) continue; }
            else if (fijo) { b[0] = fpri; lp = 1; }
            b[lp] = seg;
            int lc = forma(clase, seg, fpri, t2, sizeof t2, &cu);
            int ok = 1;
            for (int m = 0; m < nn && ok; m++) {
                int f = cu.num_campo[m]; if (f < 0) continue;
                const struct campo *cf = &cu.c[f]; uint32_t v = nums[m];
                if (cf->tipo == C_R8 || cf->tipo == C_R16) {
                    int32_t d = (int32_t)(v - (pc + (uint32_t)lp + (uint32_t)lc)); if (clase == K_NADA) d = (int32_t)(v - (pc + (uint32_t)lc));
                    if (cf->tipo == C_R8 && (d < -128 || d > 127)) { if (falta) d = 0; else ok = 0; }
                    if (cf->tipo == C_R16 && (d < -32768 || d > 32767)) { if (falta) d = 0; else ok = 0; }
                    v = (uint32_t)d;
                }
                for (int x = 0; x < cf->n; x++) b[lp + cf->pos + x] = (uint8_t)(v >> (8 * x));
            }
            if (!ok) continue;
            if (clase == K_NADA) b[0] = seg;
            char chk[128]; uint32_t de; int fl, cl, pr; struct cuerpo k2;
            int l = dis_todo(b, sizeof b, pc, chk, sizeof chk, &k2, &cl, &de, &fl, &pr);
            if (!l) continue;
            if (dcmp(chk, nl) && !falta) continue;
            if (falta && l != lp + lc) continue;
            for (int x = 0; x < l; x++) out[x] = b[x];
            return l;
        }
    }
    if (err) *err = "no es una instrucci\303\263n del TLCS-900 (o el salto no llega)";
    return 0;
}
