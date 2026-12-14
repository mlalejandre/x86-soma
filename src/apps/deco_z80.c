/* SOMA_778_DECO_SMS: el Z80 del Deconstructor (la Master System y la Game Gear): de bytes a texto y de texto a bytes, con las
 * instrucciones documentadas (sin prefijo, CB, ED, DD/FD con (ix+d) e ix/iy, y DDCB/FDCB). Las no documentadas (ixh, sll, los
 * duplicados de ED) van como datos. Una sola tabla de plantillas para las dos cosas.
 *
 * Sintaxis de Zilog, en minusculas: "ld a, (hl)", "ld (ix+$05), a", "jp (hl)", "ex af, af'", "out ($BE), a", "in a, (c)",
 * "add a, b", "sub b", "rst $38", "djnz Etiqueta". Plantillas: %b un byte, %w dos, %r salto relativo (el destino), %p un puerto
 * (un byte), %d el desplazamiento de ix/iy (+$05 o -$03). Puro: se prueba en el anfitrion (tests/test_deco_778.c). */
#include "deco.h"
#include "deco_int.h"

static const char *const R8[8] = { "b", "c", "d", "e", "h", "l", "(hl)", "a" };
static const char *const RP[4] = { "bc", "de", "hl", "sp" };
static const char *const RP2[4] = { "bc", "de", "hl", "af" };
static const char *const CC[8] = { "nz", "z", "nc", "c", "po", "pe", "p", "m" };
static const char *const ALU[8] = { "add a, ", "adc a, ", "sub ", "sbc a, ", "and ", "xor ", "or ", "cp " };
static const char *const ROT[8] = { "rlc ", "rrc ", "rl ", "rr ", "sla ", "sra ", 0, "srl " };
static const char *const BLI[4][4] = { { "ldi", "cpi", "ini", "outi" }, { "ldd", "cpd", "ind", "outd" }, { "ldir", "cpir", "inir", "otir" }, { "lddr", "cpdr", "indr", "otdr" } };
static const char *const X0Z7[8] = { "rlca", "rrca", "rla", "rra", "daa", "cpl", "scf", "ccf" };

static void pon(char *t, uint32_t *k, const char *s) { while (*s && *k < 47) t[(*k)++] = *s++; t[*k] = 0; }
static void pon2(char *t, uint32_t *k, const char *a, const char *b) { pon(t, k, a); pon(t, k, b); }
/* las plantillas sin prefijo */
static int principal(uint8_t op, char *t)
{
    uint32_t k = 0; t[0] = 0;
    int x = op >> 6, y = (op >> 3) & 7, z = op & 7, p = y >> 1, q = y & 1;
    if (x == 0) {
        switch (z) {
        case 0: if (y == 0) pon(t, &k, "nop"); else if (y == 1) pon(t, &k, "ex af, af'"); else if (y == 2) pon(t, &k, "djnz %r"); else if (y == 3) pon(t, &k, "jr %r");
                else { pon2(t, &k, "jr ", CC[y - 4]); pon(t, &k, ", %r"); } return 1;
        case 1: if (!q) { pon2(t, &k, "ld ", RP[p]); pon(t, &k, ", %w"); } else pon2(t, &k, "add hl, ", RP[p]); return 1;
        case 2: { static const char *const A[8] = { "ld (bc), a", "ld a, (bc)", "ld (de), a", "ld a, (de)", "ld (%w), hl", "ld hl, (%w)", "ld (%w), a", "ld a, (%w)" }; pon(t, &k, A[p * 2 + q]); return 1; }
        case 3: pon2(t, &k, q ? "dec " : "inc ", RP[p]); return 1;
        case 4: pon2(t, &k, "inc ", R8[y]); return 1;
        case 5: pon2(t, &k, "dec ", R8[y]); return 1;
        case 6: pon2(t, &k, "ld ", R8[y]); pon(t, &k, ", %b"); return 1;
        default: pon(t, &k, X0Z7[y]); return 1;
        }
    }
    if (x == 1) { if (op == 0x76) pon(t, &k, "halt"); else { pon2(t, &k, "ld ", R8[y]); pon2(t, &k, ", ", R8[z]); } return 1; }
    if (x == 2) { pon2(t, &k, ALU[y], R8[z]); return 1; }
    switch (z) {
    case 0: pon2(t, &k, "ret ", CC[y]); return 1;
    case 1: if (!q) pon2(t, &k, "pop ", RP2[p]); else { static const char *const B[4] = { "ret", "exx", "jp (hl)", "ld sp, hl" }; pon(t, &k, B[p]); } return 1;
    case 2: pon2(t, &k, "jp ", CC[y]); pon(t, &k, ", %w"); return 1;
    case 3: { static const char *const C[8] = { "jp %w", 0, "out (%p), a", "in a, (%p)", "ex (sp), hl", "ex de, hl", "di", "ei" }; if (!C[y]) return 0; pon(t, &k, C[y]); return 1; }
    case 4: pon2(t, &k, "call ", CC[y]); pon(t, &k, ", %w"); return 1;
    case 5: if (!q) { pon2(t, &k, "push ", RP2[p]); return 1; } if (p == 0) { pon(t, &k, "call %w"); return 1; } return 0;
    case 6: pon2(t, &k, ALU[y], "%b"); return 1;
    default: { char r[8] = { 'r', 's', 't', ' ', '$', '0', (char)"08"[y & 1], 0 }; r[5] = (char)('0' + (y >> 1) * 1); r[5] = "0123"[y >> 1]; pon(t, &k, r); return 1; }
    }
}
/* con DD o FD: (hl) -> (ix+d), hl -> ix; si no toca hl, o usa h o l sueltos, no esta documentada */
static int indice(uint8_t op, const char *ix, char *t)
{
    char b[48]; if (!principal(op, b) || op == 0x76 || op == 0xEB || op == 0x08) return 0;
    uint32_t k = 0; t[0] = 0; int cambia = 0, con_m = 0, suelto = 0;
    if (op == 0xE9) { pon(t, &k, "jp ("); pon(t, &k, ix); pon(t, &k, ")"); return 1; }   /* jp (ix): sin desplazamiento */
    for (const char *s = b; *s; s++) if (s[0] == '(' && s[1] == 'h' && s[2] == 'l' && s[3] == ')') con_m = 1;
    const char *s = b;
    while (*s) {
        if (s[0] == '(' && s[1] == 'h' && s[2] == 'l' && s[3] == ')') { pon(t, &k, "("); pon(t, &k, ix); pon(t, &k, "%d)"); s += 4; cambia = 1; continue; }
        int ini_tok = s == b || s[-1] == ' ' || s[-1] == ',';
        if (ini_tok && s[0] == 'h' && s[1] == 'l' && (s[2] == 0 || s[2] == ',' || s[2] == ' ')) { pon(t, &k, ix); s += 2; cambia = 1; continue; }
        if (ini_tok && s > b && (s[0] == 'h' || s[0] == 'l') && (s[1] == 0 || s[1] == ',')) suelto = 1;
        char c[2] = { *s, 0 }; pon(t, &k, c); s++;
    }
    if (!cambia || (suelto && !con_m)) return 0;
    if (con_m) { for (const char *u = b; *u; u++) if (u[0] == 'h' && u[1] == 'l' && u[-1] != '(') return 0; }   /* (hl) y hl a la vez: no hay */
    return 1;
}
/* las plantillas de un prefijo: 0 nada, 1 CB, 2 ED, 3 DD, 4 FD, 5 DDCB, 6 FDCB */
static int plantilla(int pre, uint8_t op, char *t)
{
    uint32_t k = 0; t[0] = 0;
    int x = op >> 6, y = (op >> 3) & 7, z = op & 7, p = y >> 1, q = y & 1;
    switch (pre) {
    case 0: if (op == 0xCB || op == 0xED || op == 0xDD || op == 0xFD) return 0; return principal(op, t);
    case 1: if (x == 0) { if (!ROT[y]) return 0; pon2(t, &k, ROT[y], R8[z]); return 1; }
            { char n[2] = { (char)('0' + y), 0 }; pon(t, &k, x == 1 ? "bit " : x == 2 ? "res " : "set "); pon2(t, &k, n, ", "); pon(t, &k, R8[z]); return 1; }
    case 2:
        if (x == 1) {
            switch (z) {
            case 0: if (y == 6) return 0; pon2(t, &k, "in ", R8[y]); pon(t, &k, ", (c)"); return 1;
            case 1: if (y == 6) return 0; pon2(t, &k, "out (c), ", R8[y]); return 1;
            case 2: pon2(t, &k, q ? "adc hl, " : "sbc hl, ", RP[p]); return 1;
            case 3: if (p == 2) return 0; if (!q) { pon2(t, &k, "ld (%w), ", RP[p]); } else { pon2(t, &k, "ld ", RP[p]); pon(t, &k, ", (%w)"); } return 1;
            case 4: if (y) return 0; pon(t, &k, "neg"); return 1;
            case 5: if (y > 1) return 0; pon(t, &k, y ? "reti" : "retn"); return 1;
            case 6: if (y == 0) pon(t, &k, "im 0"); else if (y == 2) pon(t, &k, "im 1"); else if (y == 3) pon(t, &k, "im 2"); else return 0; return 1;
            default: { static const char *const E[8] = { "ld i, a", "ld r, a", "ld a, i", "ld a, r", "rrd", "rld", 0, 0 }; if (!E[y]) return 0; pon(t, &k, E[y]); return 1; }
            }
        }
        if (x == 2 && z <= 3 && y >= 4) { pon(t, &k, BLI[y - 4][z]); return 1; }
        return 0;
    case 3: case 4: return indice(op, pre == 3 ? "ix" : "iy", t);
    default: {
        const char *ix = pre == 5 ? "ix" : "iy";
        if (z != 6) return 0;
        if (x == 0) { if (!ROT[y]) return 0; pon2(t, &k, ROT[y], "("); pon2(t, &k, ix, "%d)"); return 1; }
        char n[2] = { (char)('0' + y), 0 }; pon(t, &k, x == 1 ? "bit " : x == 2 ? "res " : "set "); pon2(t, &k, n, ", ("); pon2(t, &k, ix, "%d)"); return 1;
    }
    }
}
static int campos(const char *t) { int n = 0; for (; *t; t++) if (*t == '%') n += t[1] == 'w' ? 2 : 1; return n; }
/* el prefijo y el codigo de los bytes p; el largo de la instruccion, 0 si no es documentada */
static int decodifica(const uint8_t *p, uint32_t n, int *pre, uint8_t *op, char *t)
{
    if (!n) return 0;
    int base = 1;
    *pre = 0; *op = p[0];
    if (p[0] == 0xCB) { if (n < 2) return 0; *pre = 1; *op = p[1]; base = 2; }
    else if (p[0] == 0xED) { if (n < 2) return 0; *pre = 2; *op = p[1]; base = 2; }
    else if (p[0] == 0xDD || p[0] == 0xFD) {
        if (n < 2) return 0;
        if (p[1] == 0xCB) { if (n < 4) return 0; *pre = p[0] == 0xDD ? 5 : 6; *op = p[3]; if (!plantilla(*pre, *op, t)) return 0; return 4; }
        *pre = p[0] == 0xDD ? 3 : 4; *op = p[1]; base = 2;
    }
    if (!plantilla(*pre, *op, t)) return 0;
    int l = base + campos(t);
    return (uint32_t)l <= n ? l : 0;
}
int z80_largo(const uint8_t *p, uint32_t n) { int pre; uint8_t op; char t[48]; return decodifica(p, n, &pre, &op, t); }
static void hexs(struct tx *o, uint32_t v, int dig) { tx_c(o, '$'); tx_hex(o, v, dig); }
int z80_dis(const uint8_t *p, uint32_t n, uint16_t pc, char *o, uint32_t cap, const char *(*et)(void *, uint16_t), void *ctx)
{
    int pre; uint8_t op; char t[48];
    int l = decodifica(p, n, &pre, &op, t);
    if (!l) { if (cap) o[0] = 0; return 0; }
    const uint8_t *a = p + (pre == 0 ? 1 : 2); int dd_ini = pre >= 5;
    struct tx s; dzero(&s, sizeof s);
    for (const char *c = t; *c; c++) {
        if (*c != '%') { tx_c(&s, *c); continue; }
        char f = *++c;
        if (f == 'd') { int8_t d = (int8_t)(dd_ini ? p[2] : a[0]); if (!dd_ini) a++; tx_c(&s, d < 0 ? '-' : '+'); hexs(&s, (uint32_t)(d < 0 ? -d : d), 2); }
        else if (f == 'b' || f == 'p') { hexs(&s, a[0], 2); a++; }
        else if (f == 'w' || f == 'r') {
            uint16_t v = f == 'w' ? (uint16_t)(a[0] | a[1] << 8) : (uint16_t)(pc + 2 + (int8_t)a[0]);
            a += f == 'w' ? 2 : 1;
            const char *e = et ? et(ctx, v) : 0;
            if (e) tx_pon(&s, e); else hexs(&s, v, 4);
        }
    }
    if (s.err || !s.d || s.n + 1 > cap) { tx_libera(&s); if (cap) o[0] = 0; return 0; }
    dmov(o, s.d, s.n + 1); tx_libera(&s);
    return l;
}
int z80_flujo(const uint8_t *p, uint32_t n, uint16_t pc, uint16_t *d)
{
    int l = z80_largo(p, n);
    if (!l) return DECO_FL_FIN;
    uint8_t op = p[0];
    if (op == 0xC3) { *d = (uint16_t)(p[1] | p[2] << 8); return DECO_FL_SALTO; }
    if (op == 0x18) { *d = (uint16_t)(pc + 2 + (int8_t)p[1]); return DECO_FL_SALTO; }
    if ((op & 0xC7) == 0xC2) { *d = (uint16_t)(p[1] | p[2] << 8); return DECO_FL_SI; }
    if (op == 0x10 || op == 0x20 || op == 0x28 || op == 0x30 || op == 0x38) { *d = (uint16_t)(pc + 2 + (int8_t)p[1]); return DECO_FL_SI; }
    if (op == 0xCD || (op & 0xC7) == 0xC4) { *d = (uint16_t)(p[1] | p[2] << 8); return DECO_FL_LLAMA; }
    if ((op & 0xC7) == 0xC7) { *d = (uint16_t)(op & 0x38); return DECO_FL_LLAMA; }
    if (op == 0xC9 || op == 0xE9) return DECO_FL_FIN;
    if ((op == 0xDD || op == 0xFD) && p[1] == 0xE9) return DECO_FL_FIN;
    if (op == 0xED && (p[1] == 0x45 || p[1] == 0x4D)) return DECO_FL_FIN;
    return DECO_FL_SIGUE;
}

/* ---------------------------------------------------------------- de texto a bytes */
struct pl { char m[6]; char ops[24]; uint8_t pre, op; };
#define NPL_MAX 1400
static struct pl PL[NPL_MAX]; static uint16_t NPL; static int LISTO;
static int mi(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void prepara(void)
{
    if (LISTO) return;
    NPL = 0;
    for (int pre = 0; pre < 7; pre++) for (int op = 0; op < 256 && NPL < NPL_MAX; op++) {
        char t[48]; if (!plantilla(pre, (uint8_t)op, t)) continue;
        struct pl *q = &PL[NPL++]; q->pre = (uint8_t)pre; q->op = (uint8_t)op;
        int i = 0; while (t[i] && t[i] != ' ' && i < 5) { q->m[i] = t[i]; i++; } q->m[i] = 0;
        int k = 0; for (const char *s = t + i; *s && k < 23; s++) if (*s != ' ') q->ops[k++] = *s;
        q->ops[k] = 0;
    }
    LISTO = 1;
}
/* una expresion que no empieza por un nombre de registro o de condicion */
static int registro(const char *s)
{
    static const char *const R[] = { "a", "b", "c", "d", "e", "h", "l", "i", "r", "af", "bc", "de", "hl", "sp", "ix", "iy", "nz", "z", "nc", "po", "pe", "p", "m", "ixh", "ixl", "iyh", "iyl", 0 };
    uint32_t n = 0; while ((s[n] >= 'a' && s[n] <= 'z') || (s[n] >= 'A' && s[n] <= 'Z') || (s[n] >= '0' && s[n] <= '9') || s[n] == '_' || s[n] == '\'') n++;
    if (!n) return 0;
    for (int i = 0; R[i]; i++) { uint32_t m = 0; while (R[i][m]) m++; if (m != n) continue; uint32_t j = 0; while (j < n && mi(s[j]) == R[i][j]) j++; if (j == n) return 1; }
    return 0;
}
static int encaja(const char *t, const char *l, int (*sim)(void *, const char *, int32_t *), void *ctx, int32_t *val, char *tipo, int *nval, int *sinres)
{
    *nval = 0;
    while (*t) {
        if (*t == '%') {
            char f = t[1]; t += 2;
            if (f == 'd' && *l != '+' && *l != '-') return -1;
            if (registro(l)) return -1;
            int32_t v; if (deco_expr(&l, sim, ctx, &v, sinres)) return -1;
            val[*nval] = v; tipo[*nval] = f; (*nval)++;
            continue;
        }
        if (mi(*l) != *t) return -1;
        l++; t++;
    }
    return *l ? -1 : 0;
}
int z80_ensambla(const char *lin, uint16_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *o, const char **err)
{
    if (err) *err = 0;
    prepara();
    while (*lin == ' ' || *lin == '\t') lin++;
    char m[8]; int i = 0; while (lin[i] && lin[i] != ' ' && lin[i] != '\t' && i < 7) { m[i] = (char)mi(lin[i]); i++; } m[i] = 0;
    if (lin[i] && lin[i] != ' ' && lin[i] != '\t') return 0;
    char ops[160]; int k = 0;
    for (const char *s = lin + i; *s && k < 159; s++) if (*s != ' ' && *s != '\t') ops[k++] = *s;
    ops[k] = 0;
    for (uint16_t j = 0; j < NPL; j++) {
        const struct pl *q = &PL[j];
        if (!igual(q->m, m)) continue;
        int32_t v[3]; char ti[3]; int nv = 0, sr = 0;
        if (encaja(q->ops, ops, sim, ctx, v, ti, &nv, &sr)) continue;
        int n = 0, dpos = -1;
        static const uint8_t PRE[7][2] = { { 0, 0 }, { 0xCB, 0 }, { 0xED, 0 }, { 0xDD, 0 }, { 0xFD, 0 }, { 0xDD, 0xCB }, { 0xFD, 0xCB } };
        if (q->pre) o[n++] = PRE[q->pre][0];
        if (q->pre >= 5) { o[n++] = 0xCB; dpos = n; o[n++] = 0; }
        o[n++] = q->op;
        for (int x = 0; x < nv; x++) {
            int32_t y = v[x];
            switch (ti[x]) {
            case 'b': case 'p': if (!sr && (y < -128 || y > 255) && err) *err = "el numero no cabe en un byte"; o[n++] = (uint8_t)y; break;
            case 'd': if (!sr && (y < -128 || y > 127) && err) *err = "el desplazamiento no cabe (-128..127)"; if (dpos >= 0) o[dpos] = (uint8_t)y; else o[n++] = (uint8_t)y; break;
            case 'w': if (!sr && (y < -32768 || y > 65535) && err) *err = "el numero no cabe en 16 bits"; o[n++] = (uint8_t)y; o[n++] = (uint8_t)(y >> 8); break;
            case 'r': { int32_t d = y - (int32_t)(uint16_t)(pc + 2); if (!sr && (d < -128 || d > 127) && err) *err = "el salto relativo esta demasiado lejos (usa jp)"; o[n++] = (uint8_t)d; break; }
            }
        }
        return n;
    }
    return 0;
}
