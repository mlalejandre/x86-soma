/* SOMA_790_DECO_32X: el SH-2 del Deconstructor (el 32X): de bytes a texto y de texto a bytes. Todas las instrucciones son de 16 bits
 * (en big endian), asi que el ensamblador no tiene tablas propias: la primera vez desensambla las 65536 y las ordena por su palabra
 * (mov.l, bra...); para una linea prueba las de esa palabra y se queda con la que da el mismo texto. La ida y vuelta es exacta.
 * El texto: "mov.l @(L03_06000124,pc), r3" (la direccion que se carga, con etiqueta o $06000124), "bra $06000200", "add #-$01, r4"
 * (lo que lleva signo, con signo), "and #$0F, r0", "mov.l r1, @($0C,r4)" (el desplazamiento ya multiplicado), "@(r0,gbr)".
 * Puro: se prueba en el anfitrion (tests/test_deco_790.c). */
#include "deco.h"
#include "deco_int.h"

static int dcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (uint8_t)*a - (uint8_t)*b; }
static int dncmp(const char *a, const char *b, int n) { for (int i = 0; i < n; i++) { if (a[i] != b[i]) return 1; if (!a[i]) return 0; } return 0; }
struct sal { char *o; uint32_t cap, n; };
static void pc_(struct sal *s, char c) { if (s->n + 1 < s->cap) { s->o[s->n++] = c; s->o[s->n] = 0; } }
static void ps(struct sal *s, const char *t) { while (*t) pc_(s, *t++); }
static void phex(struct sal *s, uint32_t v, int cif) { static const char H[] = "0123456789ABCDEF"; pc_(s, '$'); for (int i = cif - 1; i >= 0; i--) pc_(s, H[(v >> (i * 4)) & 15]); }
static void reg(struct sal *s, int r) { pc_(s, 'r'); if (r >= 10) { pc_(s, '1'); pc_(s, (char)('0' + r - 10)); } else pc_(s, (char)('0' + r)); }
static void imm_s(struct sal *s, int v) { pc_(s, '#'); if (v < 0) { pc_(s, '-'); v = -v; } phex(s, (uint32_t)v, 2); }
static void imm_u(struct sal *s, int v) { pc_(s, '#'); phex(s, (uint32_t)v, 2); }
static void disp(struct sal *s, uint32_t d) { phex(s, d, d > 0xFF ? 3 : 2); }
static void dest(struct sal *s, uint32_t a, const char *(*et)(void *, uint32_t), void *ctx) { const char *e = et ? et(ctx, a) : 0; if (e) ps(s, e); else phex(s, a, 8); }

int sh2_dis(const uint8_t *b, uint32_t n, uint32_t pc, char *o, uint32_t cap, const char *(*et)(void *, uint32_t), void *ctx, uint32_t *destino, int *flujo)
{
    struct sal s = { o, cap, 0 }; if (cap) o[0] = 0;
    uint32_t de = 0xFFFFFFFFu; int fl = DECO_FL_SIGUE;
    if (n < 2) return 0;
    uint16_t op = (uint16_t)(b[0] << 8 | b[1]);
    int rn = (op >> 8) & 15, rm = (op >> 4) & 15, i8 = (int8_t)(op & 0xFF), u8 = op & 0xFF, d4 = op & 15;
    switch (op >> 12) {
    case 0x0:
        switch (op & 0xF) {
        case 0x2: if (rm > 2) return 0; ps(&s, "stc "); ps(&s, rm == 0 ? "sr" : rm == 1 ? "gbr" : "vbr"); ps(&s, ", "); reg(&s, rn); break;
        case 0x3: if (rm != 0 && rm != 2) return 0; ps(&s, rm ? "braf " : "bsrf "); reg(&s, rn); fl = rm ? DECO_FL_FIN : DECO_FL_LLAMA; break;
        case 0x4: case 0x5: case 0x6: { static const char *const M[3] = { "mov.b ", "mov.w ", "mov.l " }; ps(&s, M[(op & 0xF) - 4]); reg(&s, rm); ps(&s, ", @(r0,"); reg(&s, rn); pc_(&s, ')'); break; }
        case 0x7: ps(&s, "mul.l "); reg(&s, rm); ps(&s, ", "); reg(&s, rn); break;
        case 0x8: if (rn || rm > 2) return 0; ps(&s, rm == 0 ? "clrt" : rm == 1 ? "sett" : "clrmac"); break;
        case 0x9: if (rm == 0 && !rn) ps(&s, "nop"); else if (rm == 1 && !rn) ps(&s, "div0u"); else if (rm == 2) { ps(&s, "movt "); reg(&s, rn); } else return 0; break;
        case 0xA: if (rm > 2) return 0; ps(&s, "sts "); ps(&s, rm == 0 ? "mach" : rm == 1 ? "macl" : "pr"); ps(&s, ", "); reg(&s, rn); break;
        case 0xB: if (rn || rm > 2) return 0; ps(&s, rm == 0 ? "rts" : rm == 1 ? "sleep" : "rte"); if (rm != 1) fl = DECO_FL_FIN; break;
        case 0xC: case 0xD: case 0xE: { static const char *const M[3] = { "mov.b ", "mov.w ", "mov.l " }; ps(&s, M[(op & 0xF) - 0xC]); ps(&s, "@(r0,"); reg(&s, rm); ps(&s, "), "); reg(&s, rn); break; }
        case 0xF: ps(&s, "mac.l @"); reg(&s, rm); ps(&s, "+, @"); reg(&s, rn); pc_(&s, '+'); break;
        default: return 0;
        }
        break;
    case 0x1: ps(&s, "mov.l "); reg(&s, rm); ps(&s, ", @("); disp(&s, (uint32_t)d4 * 4); pc_(&s, ','); reg(&s, rn); pc_(&s, ')'); break;
    case 0x2: {
        static const char *const M[16] = { "mov.b ", "mov.w ", "mov.l ", 0, "mov.b ", "mov.w ", "mov.l ", "div0s ", "tst ", "and ", "xor ", "or ", "cmp/str ", "xtrct ", "mulu.w ", "muls.w " };
        int k = op & 15; if (!M[k]) return 0;
        ps(&s, M[k]); reg(&s, rm); ps(&s, k < 3 ? ", @" : k < 7 ? ", @-" : ", "); reg(&s, rn);
        break; }
    case 0x3: {
        static const char *const M[16] = { "cmp/eq ", 0, "cmp/hs ", "cmp/ge ", "div1 ", "dmulu.l ", "cmp/hi ", "cmp/gt ", "sub ", 0, "subc ", "subv ", "add ", "dmuls.l ", "addc ", "addv " };
        int k = op & 15; if (!M[k]) return 0;
        ps(&s, M[k]); reg(&s, rm); ps(&s, ", "); reg(&s, rn);
        break; }
    case 0x4: {
        int k = op & 0xFF;
        static const struct { uint8_t k; const char *m; int forma; } T[] = {
            { 0x00, "shll", 0 }, { 0x10, "dt", 0 }, { 0x20, "shal", 0 }, { 0x01, "shlr", 0 }, { 0x11, "cmp/pz", 0 }, { 0x21, "shar", 0 },
            { 0x02, "sts.l mach", 1 }, { 0x12, "sts.l macl", 1 }, { 0x22, "sts.l pr", 1 }, { 0x03, "stc.l sr", 1 }, { 0x13, "stc.l gbr", 1 }, { 0x23, "stc.l vbr", 1 },
            { 0x04, "rotl", 0 }, { 0x24, "rotcl", 0 }, { 0x05, "rotr", 0 }, { 0x15, "cmp/pl", 0 }, { 0x25, "rotcr", 0 },
            { 0x06, "lds.l", 2 }, { 0x16, "lds.l", 2 }, { 0x26, "lds.l", 2 }, { 0x07, "ldc.l", 2 }, { 0x17, "ldc.l", 2 }, { 0x27, "ldc.l", 2 },
            { 0x08, "shll2", 0 }, { 0x18, "shll8", 0 }, { 0x28, "shll16", 0 }, { 0x09, "shlr2", 0 }, { 0x19, "shlr8", 0 }, { 0x29, "shlr16", 0 },
            { 0x0A, "lds", 3 }, { 0x1A, "lds", 3 }, { 0x2A, "lds", 3 }, { 0x0B, "jsr @", 4 }, { 0x1B, "tas.b @", 4 }, { 0x2B, "jmp @", 4 },
            { 0x0E, "ldc", 3 }, { 0x1E, "ldc", 3 }, { 0x2E, "ldc", 3 } };
        if ((k & 15) == 0xF) { ps(&s, "mac.w @"); reg(&s, rm); ps(&s, "+, @"); reg(&s, rn); pc_(&s, '+'); break; }
        int i = 0, nt = (int)(sizeof T / sizeof T[0]);
        while (i < nt && T[i].k != k) i++;
        if (i == nt) return 0;
        static const char *const ESP[3] = { "mach", "macl", "pr" }, *const ESC[3] = { "sr", "gbr", "vbr" };
        const char *esp = (k & 15) == 6 || (k & 15) == 0xA ? ESP[rm] : ESC[rm];
        switch (T[i].forma) {
        case 0: ps(&s, T[i].m); pc_(&s, ' '); reg(&s, rn); break;
        case 1: ps(&s, T[i].m); ps(&s, ", @-"); reg(&s, rn); break;
        case 2: ps(&s, T[i].m); ps(&s, " @"); reg(&s, rn); ps(&s, "+, "); ps(&s, esp); break;
        case 3: ps(&s, T[i].m); pc_(&s, ' '); reg(&s, rn); ps(&s, ", "); ps(&s, esp); break;
        default: ps(&s, T[i].m); reg(&s, rn); break;
        }
        if (k == 0x0B) fl = DECO_FL_LLAMA; else if (k == 0x2B) fl = DECO_FL_FIN;
        break; }
    case 0x5: ps(&s, "mov.l @("); disp(&s, (uint32_t)d4 * 4); pc_(&s, ','); reg(&s, rm); ps(&s, "), "); reg(&s, rn); break;
    case 0x6: {
        static const char *const M[16] = { "mov.b @", "mov.w @", "mov.l @", "mov ", "mov.b @", "mov.w @", "mov.l @", "not ", "swap.b ", "swap.w ", "negc ", "neg ", "extu.b ", "extu.w ", "exts.b ", "exts.w " };
        int k = op & 15; ps(&s, M[k]); reg(&s, rm); if (k >= 4 && k <= 6) pc_(&s, '+'); ps(&s, ", "); reg(&s, rn);
        break; }
    case 0x7: ps(&s, "add "); imm_s(&s, i8); ps(&s, ", "); reg(&s, rn); break;
    case 0x8:
        switch (rn) {
        case 0x0: ps(&s, "mov.b r0, @("); disp(&s, (uint32_t)d4); pc_(&s, ','); reg(&s, rm); pc_(&s, ')'); break;
        case 0x1: ps(&s, "mov.w r0, @("); disp(&s, (uint32_t)d4 * 2); pc_(&s, ','); reg(&s, rm); pc_(&s, ')'); break;
        case 0x4: ps(&s, "mov.b @("); disp(&s, (uint32_t)d4); pc_(&s, ','); reg(&s, rm); ps(&s, "), r0"); break;
        case 0x5: ps(&s, "mov.w @("); disp(&s, (uint32_t)d4 * 2); pc_(&s, ','); reg(&s, rm); ps(&s, "), r0"); break;
        case 0x8: ps(&s, "cmp/eq "); imm_s(&s, i8); ps(&s, ", r0"); break;
        case 0x9: case 0xB: case 0xD: case 0xF: {
            de = pc + 4 + (uint32_t)(i8 * 2);
            ps(&s, rn == 9 ? "bt " : rn == 0xB ? "bf " : rn == 0xD ? "bt/s " : "bf/s "); dest(&s, de, et, ctx); fl = DECO_FL_SI;
            break; }
        default: return 0;
        }
        break;
    case 0x9: { uint32_t a = pc + 4 + (uint32_t)u8 * 2; ps(&s, "mov.w @("); dest(&s, a, et, ctx); ps(&s, ",pc), "); reg(&s, rn); break; }
    case 0xA: case 0xB: {
        int d = op & 0xFFF; if (d & 0x800) d -= 0x1000;
        de = pc + 4 + (uint32_t)(d * 2);
        ps(&s, (op >> 12) == 0xA ? "bra " : "bsr "); dest(&s, de, et, ctx); fl = (op >> 12) == 0xA ? DECO_FL_SALTO : DECO_FL_LLAMA;
        break; }
    case 0xC: {
        int k = rn;
        static const char *const M[16] = { "mov.b r0, @(", "mov.w r0, @(", "mov.l r0, @(", "trapa ", "mov.b @(", "mov.w @(", "mov.l @(", "mova @(", "tst ", "and ", "xor ", "or ", "tst.b ", "and.b ", "xor.b ", "or.b " };
        ps(&s, M[k]);
        if (k <= 2) { disp(&s, (uint32_t)u8 << k); ps(&s, ",gbr)"); }
        else if (k == 3) imm_u(&s, u8);
        else if (k <= 6) { disp(&s, (uint32_t)u8 << (k - 4)); ps(&s, ",gbr), r0"); }
        else if (k == 7) { uint32_t a = (pc & ~3u) + 4 + (uint32_t)u8 * 4; dest(&s, a, et, ctx); ps(&s, ",pc), r0"); }
        else if (k <= 11) { imm_u(&s, u8); ps(&s, ", r0"); }
        else { imm_u(&s, u8); ps(&s, ", @(r0,gbr)"); }
        break; }
    case 0xD: { uint32_t a = (pc & ~3u) + 4 + (uint32_t)u8 * 4; ps(&s, "mov.l @("); dest(&s, a, et, ctx); ps(&s, ",pc), "); reg(&s, rn); break; }
    case 0xE: ps(&s, "mov "); imm_s(&s, i8); ps(&s, ", "); reg(&s, rn); break;
    default: return 0;
    }
    if (destino) *destino = de;
    if (flujo) *flujo = fl;
    return 2;
}
/* las que llevan ranura de retardo (la instruccion de detras se ejecuta antes de saltar) */
int sh2_retardo(const uint8_t *b)
{
    uint16_t op = (uint16_t)(b[0] << 8 | b[1]);
    int h = op >> 12, k = op & 0xFF;
    if (h == 0xA || h == 0xB) return 1;
    if (h == 0x8 && (((op >> 8) & 15) == 0xD || ((op >> 8) & 15) == 0xF)) return 1;
    if (h == 0x0 && ((op & 0xFF) == 0x03 || (op & 0xFF) == 0x23 || op == 0x000B || op == 0x002B)) return 1;
    if (h == 0x4 && (k == 0x0B || k == 0x2B)) return 1;
    return 0;
}

/* ---------------------------------------------------------------- de texto a bytes */
#define CUBOS 8192
static uint16_t g_orden[65536]; static uint32_t g_ini[CUBOS], g_fin[CUBOS]; static uint32_t g_clave[65536]; static int g_hecho;
/* la forma del texto, sin los numeros (ni su signo): "mov.l @($,pc), r3" */
static uint32_t clave(const char *t)
{
    uint32_t h = 2166136261u;
    for (; *t; t++) {
        if (*t == '-' && t[1] == '$') continue;
        if (*t == '$') { h = (h ^ '$') * 16777619u; while ((t[1] >= '0' && t[1] <= '9') || (t[1] >= 'A' && t[1] <= 'F')) t++; continue; }
        h = (h ^ (uint8_t)*t) * 16777619u;
    }
    return h & (CUBOS - 1);
}
static void prepara(void)
{
    if (g_hecho) return;
    static uint32_t cuenta[CUBOS];
    for (int i = 0; i < CUBOS; i++) cuenta[i] = 0;
    char t[64];
    for (uint32_t op = 0; op < 65536; op++) {
        uint8_t b[2] = { (uint8_t)(op >> 8), (uint8_t)op };
        if (!sh2_dis(b, 2, 0, t, sizeof t, 0, 0, 0, 0)) { g_clave[op] = 0xFFFFFFFFu; continue; }
        g_clave[op] = clave(t); cuenta[g_clave[op]]++;
    }
    uint32_t p = 0; for (int i = 0; i < CUBOS; i++) { g_ini[i] = p; g_fin[i] = p; p += cuenta[i]; }
    for (uint32_t op = 0; op < 65536; op++) if (g_clave[op] != 0xFFFFFFFFu) g_orden[g_fin[g_clave[op]]++] = (uint16_t)op;
    g_hecho = 1;
}
/* la instruccion, un espacio y los operandos sin espacios, con ", " entre ellos (fuera de los parentesis); en minusculas menos las
 * cifras de los numeros (en mayusculas) y, si igual, las etiquetas */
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
static int es_letra(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (c >= '0' && c <= '9'); }
static int es_reservada(const char *w)
{
    static const char *const R[] = { "sr", "gbr", "vbr", "mach", "macl", "pr", "pc", 0 };
    char m[16]; int i = 0; for (; w[i] && i < 15; i++) m[i] = (char)(w[i] >= 'A' && w[i] <= 'Z' ? w[i] + 32 : w[i]);
    m[i] = 0;
    if (m[0] == 'r' && ((m[1] >= '0' && m[1] <= '9' && !m[2]) || (m[1] == '1' && m[2] >= '0' && m[2] <= '5' && !m[3]))) return 1;
    for (int k = 0; R[k]; k++) if (!dcmp(m, R[k])) return 1;
    return 0;
}
int sh2_ensambla(const char *lin, uint32_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err)
{
    char nl[256], rs[256];
    normaliza(lin, nl, sizeof nl, 1);
    /* las etiquetas, por su valor (8 cifras); la primera palabra es la instruccion */
    uint32_t k = 0; const char *p = nl; int primera = 1, falta = 0;
    while (*p && k + 12 < sizeof rs) {
        if (primera) { while (*p && *p != ' ') rs[k++] = *p++; primera = 0; continue; }
        if (es_letra(*p) && !(*p >= '0' && *p <= '9') && !es_letra(p[-1]) && p[-1] != '$') {
            char w[64]; uint32_t n = 0; const char *q = p;
            while (es_letra(*q) && n + 1 < sizeof w) w[n++] = *q++;
            w[n] = 0;
            if (!es_reservada(w)) {
                int32_t v = 0;
                if (!(sim && !sim(ctx, w, &v))) { falta = 1; v = (int32_t)pc; }
                static const char H[] = "0123456789ABCDEF"; rs[k++] = '$'; for (int i = 7; i >= 0; i--) rs[k++] = H[((uint32_t)v >> (i * 4)) & 15];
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
    char t[64];
    /* los saltos y las cargas relativas a pc: el campo sale de la direccion (y se comprueba) */
    {   const char *q = nl; while (*q && *q != '$') q++;
        uint32_t v = 0; int cif = 0; if (*q == '$') for (q++; (*q >= '0' && *q <= '9') || (*q >= 'A' && *q <= 'F'); q++, cif++) v = v * 16 + (uint32_t)(*q >= 'A' ? *q - 'A' + 10 : *q - '0');
        if (cif == 8) {
            uint16_t cand[2]; int nc = 0; int32_t d = (int32_t)(v - pc - 4), d4 = (int32_t)(v - ((pc & ~3u) + 4));
            int rr = -1; { const char *z = nl + dl(nl); while (z > nl && z[-1] >= '0' && z[-1] <= '9') z--; if (z > nl && z[-1] == 'r') { rr = 0; for (; *z; z++) rr = rr * 10 + (*z - '0'); } }
            if (!dncmp(nl, "bra ", 4) || !dncmp(nl, "bsr ", 4)) { if (!(d & 1) && d / 2 >= -2048 && d / 2 < 2048) cand[nc++] = (uint16_t)((nl[1] == 'r' ? 0xA000 : 0xB000) | ((d / 2) & 0xFFF)); }
            else if (nl[0] == 'b' && (nl[1] == 't' || nl[1] == 'f')) { if (!(d & 1) && d / 2 >= -128 && d / 2 < 128) { int k = nl[1] == 't' ? 0x8900 : 0x8B00; if (nl[2] == '/') k += 0x400; cand[nc++] = (uint16_t)(k | ((d / 2) & 0xFF)); } }
            else if (!dncmp(nl, "mov.w @(", 8) && rr >= 0 && rr < 16) { if (!(d & 1) && d >= 0 && d / 2 < 256) cand[nc++] = (uint16_t)(0x9000 | rr << 8 | (d / 2)); }
            else if (!dncmp(nl, "mov.l @(", 8) && rr >= 0 && rr < 16) { if (!(d4 & 3) && d4 >= 0 && d4 / 4 < 256) cand[nc++] = (uint16_t)(0xD000 | rr << 8 | (d4 / 4)); }
            else if (!dncmp(nl, "mova @(", 7)) { if (!(d4 & 3) && d4 >= 0 && d4 / 4 < 256) cand[nc++] = (uint16_t)(0xC700 | (d4 / 4)); }
            for (int i = 0; i < nc; i++) {
                uint8_t b[2] = { (uint8_t)(cand[i] >> 8), (uint8_t)cand[i] };
                if (sh2_dis(b, 2, pc, t, sizeof t, 0, 0, 0, 0) && !dcmp(t, nl)) { out[0] = b[0]; out[1] = b[1]; return 2; }
            }
            if (nc) { if (falta) { out[0] = 0; out[1] = 0x09; return 2; } if (err) *err = "el salto o la carga no llega tan lejos"; return 0; }
        } }
    prepara();
    uint32_t c = clave(nl);
    for (uint32_t i = g_ini[c]; i < g_fin[c]; i++) {
        uint16_t op = g_orden[i]; uint8_t b[2] = { (uint8_t)(op >> 8), (uint8_t)op };
        if (!sh2_dis(b, 2, pc, t, sizeof t, 0, 0, 0, 0)) continue;
        if (!dcmp(t, nl)) { out[0] = b[0]; out[1] = b[1]; return 2; }
    }
    if (falta) { out[0] = 0; out[1] = 0x09; return 2; }                /* primera pasada: todas ocupan 2 bytes */
    if (err) *err = "no es una instrucci\303\263n del SH-2 (o el salto no llega)";
    return 0;
}
