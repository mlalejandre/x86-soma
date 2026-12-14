/* SOMA_780_DECO_PCE: el HuC6280 del Deconstructor (la PC Engine): de bytes a texto y de texto a bytes. Es un 65C02 (con las de
 * Rockwell: rmb, smb, bbr, bbs) mas las de Hudson: tam/tma (la MMU), st0/st1/st2 (el video), las de bloque (tii, tdd, tin, tia,
 * tai: origen, destino, cuantos), tst, sax/say/sxy, cla/clx/cly, bsr, csl/csh y set. Como en el 6502 (deco_6502.c), el tamano va
 * en las cifras: lda $12 es de la pagina cero (que en la PC Engine esta en $2000) y lda $1234 absoluto. Los saltos, con etiqueta.
 * Puro: se prueba en el anfitrion (tests/test_deco_780.c). */
#include "deco.h"
#include "deco_int.h"

static const char MN[117][5] = { "adc", "and", "asl", "bbr0", "bbr1", "bbr2", "bbr3", "bbr4", "bbr5", "bbr6", "bbr7", "bbs0", "bbs1", "bbs2", "bbs3", "bbs4", "bbs5", "bbs6", "bbs7", "bcc", "bcs", "beq", "bit", "bmi", "bne", "bpl", "bra", "brk", "bsr", "bvc", "bvs", "cla", "clc", "cld", "cli", "clv", "clx", "cly", "cmp", "cpx", "cpy", "csh", "csl", "dec", "dex", "dey", "eor", "inc", "inx", "iny", "jmp", "jsr", "lda", "ldx", "ldy", "lsr", "nop", "ora", "pha", "php", "phx", "phy", "pla", "plp", "plx", "ply", "rmb0", "rmb1", "rmb2", "rmb3", "rmb4", "rmb5", "rmb6", "rmb7", "rol", "ror", "rti", "rts", "sax", "say", "sbc", "sec", "sed", "sei", "set", "smb0", "smb1", "smb2", "smb3", "smb4", "smb5", "smb6", "smb7", "st0", "st1", "st2", "sta", "stx", "sty", "stz", "sxy", "tai", "tam", "tax", "tay", "tdd", "tia", "tii", "tin", "tma", "trb", "tsb", "tst", "tsx", "txa", "txs", "tya" };
enum { H_IMP, H_ACC, H_IMM, H_ZP, H_ZPX, H_ZPY, H_ABS, H_ABX, H_ABY, H_IND, H_IAX, H_IZX, H_IZY, H_IZ, H_REL, H_ZPREL, H_BLK, H_TZP, H_TABS, H_TZPX, H_TABX, H_N };
static const uint8_t OP[256][2] = {
    {28,H_IMP}, {58,H_IZX}, {101,H_IMP}, {94,H_IMM}, {112,H_ZP}, {58,H_ZP}, {3,H_ZP}, {67,H_ZP},
    {60,H_IMP}, {58,H_IMM}, {3,H_ACC}, {0,0}, {112,H_ABS}, {58,H_ABS}, {3,H_ABS}, {4,H_ZPREL},
    {26,H_REL}, {58,H_IZY}, {58,H_IZ}, {95,H_IMM}, {111,H_ZP}, {58,H_ZPX}, {3,H_ZPX}, {68,H_ZP},
    {33,H_IMP}, {58,H_ABY}, {48,H_ACC}, {0,0}, {111,H_ABS}, {58,H_ABX}, {3,H_ABX}, {5,H_ZPREL},
    {52,H_ABS}, {2,H_IZX}, {79,H_IMP}, {96,H_IMM}, {23,H_ZP}, {2,H_ZP}, {75,H_ZP}, {69,H_ZP},
    {64,H_IMP}, {2,H_IMM}, {75,H_ACC}, {0,0}, {23,H_ABS}, {2,H_ABS}, {75,H_ABS}, {6,H_ZPREL},
    {24,H_REL}, {2,H_IZY}, {2,H_IZ}, {0,0}, {23,H_ZPX}, {2,H_ZPX}, {75,H_ZPX}, {70,H_ZP},
    {82,H_IMP}, {2,H_ABY}, {44,H_ACC}, {0,0}, {23,H_ABX}, {2,H_ABX}, {75,H_ABX}, {7,H_ZPREL},
    {77,H_IMP}, {47,H_IZX}, {80,H_IMP}, {110,H_IMM}, {29,H_REL}, {47,H_ZP}, {56,H_ZP}, {71,H_ZP},
    {59,H_IMP}, {47,H_IMM}, {56,H_ACC}, {0,0}, {51,H_ABS}, {47,H_ABS}, {56,H_ABS}, {8,H_ZPREL},
    {30,H_REL}, {47,H_IZY}, {47,H_IZ}, {103,H_IMM}, {43,H_IMP}, {47,H_ZPX}, {56,H_ZPX}, {72,H_ZP},
    {35,H_IMP}, {47,H_ABY}, {62,H_IMP}, {0,0}, {0,0}, {47,H_ABX}, {56,H_ABX}, {9,H_ZPREL},
    {78,H_IMP}, {1,H_IZX}, {32,H_IMP}, {0,0}, {100,H_ZP}, {1,H_ZP}, {76,H_ZP}, {73,H_ZP},
    {63,H_IMP}, {1,H_IMM}, {76,H_ACC}, {0,0}, {51,H_IND}, {1,H_ABS}, {76,H_ABS}, {10,H_ZPREL},
    {31,H_REL}, {1,H_IZY}, {1,H_IZ}, {108,H_BLK}, {100,H_ZPX}, {1,H_ZPX}, {76,H_ZPX}, {74,H_ZP},
    {84,H_IMP}, {1,H_ABY}, {66,H_IMP}, {0,0}, {51,H_IAX}, {1,H_ABX}, {76,H_ABX}, {11,H_ZPREL},
    {27,H_REL}, {97,H_IZX}, {37,H_IMP}, {113,H_TZP}, {99,H_ZP}, {97,H_ZP}, {98,H_ZP}, {86,H_ZP},
    {46,H_IMP}, {23,H_IMM}, {115,H_IMP}, {0,0}, {99,H_ABS}, {97,H_ABS}, {98,H_ABS}, {12,H_ZPREL},
    {20,H_REL}, {97,H_IZY}, {97,H_IZ}, {113,H_TABS}, {99,H_ZPX}, {97,H_ZPX}, {98,H_ZPY}, {87,H_ZP},
    {117,H_IMP}, {97,H_ABY}, {116,H_IMP}, {0,0}, {100,H_ABS}, {97,H_ABX}, {100,H_ABX}, {13,H_ZPREL},
    {55,H_IMM}, {53,H_IZX}, {54,H_IMM}, {113,H_TZPX}, {55,H_ZP}, {53,H_ZP}, {54,H_ZP}, {88,H_ZP},
    {105,H_IMP}, {53,H_IMM}, {104,H_IMP}, {0,0}, {55,H_ABS}, {53,H_ABS}, {54,H_ABS}, {14,H_ZPREL},
    {21,H_REL}, {53,H_IZY}, {53,H_IZ}, {113,H_TABX}, {55,H_ZPX}, {53,H_ZPX}, {54,H_ZPY}, {89,H_ZP},
    {36,H_IMP}, {53,H_ABY}, {114,H_IMP}, {0,0}, {55,H_ABX}, {53,H_ABX}, {54,H_ABY}, {15,H_ZPREL},
    {41,H_IMM}, {39,H_IZX}, {38,H_IMP}, {106,H_BLK}, {41,H_ZP}, {39,H_ZP}, {44,H_ZP}, {90,H_ZP},
    {50,H_IMP}, {39,H_IMM}, {45,H_IMP}, {0,0}, {41,H_ABS}, {39,H_ABS}, {44,H_ABS}, {16,H_ZPREL},
    {25,H_REL}, {39,H_IZY}, {39,H_IZ}, {109,H_BLK}, {42,H_IMP}, {39,H_ZPX}, {44,H_ZPX}, {91,H_ZP},
    {34,H_IMP}, {39,H_ABY}, {61,H_IMP}, {0,0}, {0,0}, {39,H_ABX}, {44,H_ABX}, {17,H_ZPREL},
    {40,H_IMM}, {81,H_IZX}, {0,0}, {107,H_BLK}, {40,H_ZP}, {81,H_ZP}, {48,H_ZP}, {92,H_ZP},
    {49,H_IMP}, {81,H_IMM}, {57,H_IMP}, {0,0}, {40,H_ABS}, {81,H_ABS}, {48,H_ABS}, {18,H_ZPREL},
    {22,H_REL}, {81,H_IZY}, {81,H_IZ}, {102,H_BLK}, {85,H_IMP}, {81,H_ZPX}, {48,H_ZPX}, {93,H_ZP},
    {83,H_IMP}, {81,H_ABY}, {65,H_IMP}, {0,0}, {0,0}, {81,H_ABX}, {48,H_ABX}, {19,H_ZPREL},
};
static const uint8_t LARGO[H_N] = { 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 2, 2, 2, 2, 3, 7, 3, 4, 3, 4 };

int huc_largo(const uint8_t *b, uint32_t n)
{
    if (!n || !OP[b[0]][0]) return 0;
    int l = LARGO[OP[b[0]][1]];
    return (uint32_t)l <= n ? l : 0;
}
static void hx(struct tx *t, uint32_t v, int d) { tx_c(t, '$'); tx_hex(t, v, d); }
static void dir(struct tx *t, uint16_t a, const char *(*et)(void *, uint16_t), void *ctx)
{
    const char *e = et ? et(ctx, a) : 0;
    if (e) tx_pon(t, e); else hx(t, a, 4);
}
int huc_dis(const uint8_t *b, uint32_t n, uint16_t pc, char *o, uint32_t cap, const char *(*et)(void *, uint16_t), void *ctx, uint16_t *destino, int *flujo)
{
    int l = huc_largo(b, n);
    if (destino) *destino = 0;
    if (flujo) *flujo = DECO_FL_SIGUE;
    if (!l) { if (cap) o[0] = 0; return 0; }
    uint8_t op = b[0]; int m = OP[op][1];
    uint16_t a8 = l >= 2 ? b[1] : 0, a16 = l >= 3 ? (uint16_t)(b[1] | b[2] << 8) : 0, d = 0; int hay = 0;
    struct tx t; dzero(&t, sizeof t);
    tx_pon(&t, MN[OP[op][0] - 1]);
    switch (m) {
    case H_IMP: break;
    case H_ACC: tx_pon(&t, " a"); break;
    case H_IMM: tx_pon(&t, " #"); hx(&t, a8, 2); break;
    case H_ZP: tx_c(&t, ' '); hx(&t, a8, 2); break;
    case H_ZPX: tx_c(&t, ' '); hx(&t, a8, 2); tx_pon(&t, ",x"); break;
    case H_ZPY: tx_c(&t, ' '); hx(&t, a8, 2); tx_pon(&t, ",y"); break;
    case H_ABS:
        tx_c(&t, ' ');
        if (op == 0x4C || op == 0x20) { d = a16; hay = 1; dir(&t, a16, et, ctx); } else hx(&t, a16, 4);
        break;
    case H_ABX: tx_c(&t, ' '); hx(&t, a16, 4); tx_pon(&t, ",x"); break;
    case H_ABY: tx_c(&t, ' '); hx(&t, a16, 4); tx_pon(&t, ",y"); break;
    case H_IND: tx_pon(&t, " ("); hx(&t, a16, 4); tx_c(&t, ')'); break;
    case H_IAX: tx_pon(&t, " ("); hx(&t, a16, 4); tx_pon(&t, ",x)"); break;
    case H_IZX: tx_pon(&t, " ("); hx(&t, a8, 2); tx_pon(&t, ",x)"); break;
    case H_IZY: tx_pon(&t, " ("); hx(&t, a8, 2); tx_pon(&t, "),y"); break;
    case H_IZ: tx_pon(&t, " ("); hx(&t, a8, 2); tx_c(&t, ')'); break;
    case H_REL: d = (uint16_t)(pc + 2 + (int8_t)b[1]); hay = 1; tx_c(&t, ' '); dir(&t, d, et, ctx); break;
    case H_ZPREL: d = (uint16_t)(pc + 3 + (int8_t)b[2]); hay = 1; tx_c(&t, ' '); hx(&t, a8, 2); tx_pon(&t, ", "); dir(&t, d, et, ctx); break;
    case H_BLK: tx_c(&t, ' '); hx(&t, a16, 4); tx_pon(&t, ", "); hx(&t, (uint32_t)(b[3] | b[4] << 8), 4); tx_pon(&t, ", "); hx(&t, (uint32_t)(b[5] | b[6] << 8), 4); break;
    case H_TZP: tx_pon(&t, " #"); hx(&t, a8, 2); tx_pon(&t, ", "); hx(&t, b[2], 2); break;
    case H_TZPX: tx_pon(&t, " #"); hx(&t, a8, 2); tx_pon(&t, ", "); hx(&t, b[2], 2); tx_pon(&t, ",x"); break;
    case H_TABS: tx_pon(&t, " #"); hx(&t, a8, 2); tx_pon(&t, ", "); hx(&t, (uint32_t)(b[2] | b[3] << 8), 4); break;
    case H_TABX: tx_pon(&t, " #"); hx(&t, a8, 2); tx_pon(&t, ", "); hx(&t, (uint32_t)(b[2] | b[3] << 8), 4); tx_pon(&t, ",x"); break;
    }
    if (t.err || !t.d || t.n + 1 > cap) { tx_libera(&t); if (cap) o[0] = 0; return 0; }
    dmov(o, t.d, t.n + 1); tx_libera(&t);
    if (destino && hay) *destino = d;
    if (flujo) {
        if (op == 0x4C || op == 0x80) *flujo = DECO_FL_SALTO;
        else if (m == H_REL && op != 0x44) *flujo = DECO_FL_SI;
        else if (m == H_ZPREL) *flujo = DECO_FL_SI;
        else if (op == 0x20 || op == 0x44) *flujo = DECO_FL_LLAMA;
        else if (op == 0x60 || op == 0x40 || op == 0x6C || op == 0x7C || op == 0x00) *flujo = DECO_FL_FIN;
    }
    return l;
}

/* ---------------------------------------------------------------- de texto a bytes */
static char mi(char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; }
static int busca(int k, int m) { for (int c = 0; c < 256; c++) if (OP[c][0] == k + 1 && OP[c][1] == m) return c; return -1; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
/* un valor: ancho 1 o 2 por sus cifras (los numeros), 0 si lleva una etiqueta o una cuenta */
static int valor(const char **ps, int (*sim)(void *, const char *, int32_t *), void *ctx, int32_t *v, int *ancho)
{
    const char *p = *ps; int sr = 0; *ancho = 0;
    if (*p == '$') { int dg = 0; const char *q = p + 1; while ((*q >= '0' && *q <= '9') || (mi(*q) >= 'a' && mi(*q) <= 'f')) { q++; dg++; }
                     if (dg && (*q == 0 || *q == ',' || *q == ')')) *ancho = dg <= 2 ? 1 : 2; }
    else if (*p >= '0' && *p <= '9') { const char *q = p; int32_t x = 0; while (*q >= '0' && *q <= '9') x = x * 10 + (*q++ - '0');
                                       if (*q == 0 || *q == ',' || *q == ')') *ancho = x < 256 ? 1 : 2; }
    if (deco_expr(&p, sim, ctx, v, &sr)) return -1;
    *ps = p;
    return 0;
}
static int inmediato(const char **ps, int (*sim)(void *, const char *, int32_t *), void *ctx, int32_t *v)
{
    const char *p = *ps; int parte = 0, an;
    if (*p != '#') return -1;
    p++;
    if (*p == '<') { parte = 1; p++; } else if (*p == '>') { parte = 2; p++; }
    if (valor(&p, sim, ctx, v, &an)) return -1;
    if (parte == 1) *v &= 0xFF; else if (parte == 2) *v = (*v >> 8) & 0xFF;
    *ps = p;
    return 0;
}
int huc_ensambla(const char *lin, uint16_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err)
{
    if (err) *err = 0;
    const char *p = lin; while (*p == ' ' || *p == '\t') p++;
    char m[6]; int i = 0;
    while (i < 5 && *p && *p != ' ' && *p != '\t') m[i++] = mi(*p++);
    m[i] = 0;
    if (i < 3 || (*p && *p != ' ' && *p != '\t')) return 0;
    int k = -1; for (int j = 0; j < (int)(sizeof MN / sizeof MN[0]); j++) if (igual(MN[j], m)) { k = j; break; }
    if (k < 0) return 0;
    char op[160]; int n = 0;
    for (; *p && n < 159; p++) if (*p != ' ' && *p != '\t') op[n++] = *p;
    op[n] = 0;
    for (int j = 1; j < n; j++) if ((op[j] == 'X' || op[j] == 'Y') && op[j - 1] == ',') op[j] = mi(op[j]);
    int c = -1, an = 0; int32_t v = 0, v2 = 0, v3 = 0; const char *f = op;
    if (!n) { c = busca(k, H_IMP); if (c < 0) c = busca(k, H_ACC); if (c < 0) return 0; out[0] = (uint8_t)c; return 1; }
    if ((op[0] == 'a' || op[0] == 'A') && !op[1]) { c = busca(k, H_ACC); if (c < 0) return 0; out[0] = (uint8_t)c; return 1; }
    if ((c = busca(k, H_BLK)) >= 0) {                                    /* tii origen, destino, cuantos */
        int a1, a2, a3;
        if (valor(&f, sim, ctx, &v, &a1) || *f != ',') return 0;
        f++; if (valor(&f, sim, ctx, &v2, &a2) || *f != ',') return 0;
        f++; if (valor(&f, sim, ctx, &v3, &a3) || *f) return 0;
        out[0] = (uint8_t)c; out[1] = (uint8_t)v; out[2] = (uint8_t)(v >> 8); out[3] = (uint8_t)v2; out[4] = (uint8_t)(v2 >> 8); out[5] = (uint8_t)v3; out[6] = (uint8_t)(v3 >> 8);
        return 7;
    }
    if (op[0] == '#') {
        if (inmediato(&f, sim, ctx, &v)) return 0;
        if (!*f) {
            c = busca(k, H_IMM); if (c < 0) return 0;
            if ((v < -128 || v > 255) && err) *err = "el valor no cabe en un byte";
            out[0] = (uint8_t)c; out[1] = (uint8_t)v; return 2;
        }
        if (*f != ',') return 0;                                           /* tst #$12, direccion */
        f++;
        if (valor(&f, sim, ctx, &v2, &an)) return 0;
        int ix = 0; if (f[0] == ',' && f[1] == 'x' && !f[2]) ix = 1; else if (*f) return 0;
        if (an == 1) c = busca(k, ix ? H_TZPX : H_TZP);
        if (c < 0) c = busca(k, ix ? H_TABX : H_TABS);
        if (c < 0) return 0;
        int l = LARGO[OP[c][1]];
        out[0] = (uint8_t)c; out[1] = (uint8_t)v; out[2] = (uint8_t)v2; if (l == 4) out[3] = (uint8_t)(v2 >> 8);
        return l;
    }
    if (op[0] == '(') {
        f = op + 1;
        if (valor(&f, sim, ctx, &v, &an)) return 0;
        int md = -1;
        if (f[0] == ',' && f[1] == 'x' && f[2] == ')' && !f[3]) md = an == 1 ? H_IZX : H_IAX;
        else if (f[0] == ')' && f[1] == ',' && f[2] == 'y' && !f[3]) md = H_IZY;
        else if (f[0] == ')' && !f[1]) md = an == 1 ? H_IZ : H_IND;
        if (md < 0) return 0;
        c = busca(k, md);
        if (c < 0 && md == H_IZ) c = busca(k, H_IND);
        if (c < 0 && md == H_IZX) c = busca(k, H_IAX);
        if (c < 0) return 0;
        int l = LARGO[OP[c][1]];
        out[0] = (uint8_t)c; out[1] = (uint8_t)v; if (l == 3) out[2] = (uint8_t)(v >> 8);
        return l;
    }
    if (valor(&f, sim, ctx, &v, &an)) return 0;
    int zr = busca(k, H_ZPREL);
    if (zr >= 0) {                                                         /* bbr0 $12, destino */
        if (*f != ',') return 0;
        f++; int a2; if (valor(&f, sim, ctx, &v2, &a2) || *f) return 0;
        int32_t d = (int32_t)(uint16_t)v2 - (int32_t)(uint16_t)(pc + 3);
        if (d > 32767) d -= 65536; else if (d < -32768) d += 65536;
        if ((d < -128 || d > 127) && err) *err = "el salto no llega (mas de 128 bytes)";
        out[0] = (uint8_t)zr; out[1] = (uint8_t)v; out[2] = (uint8_t)d; return 3;
    }
    int ix = 0; if (f[0] == ',' && f[1] == 'x' && !f[2]) ix = 1; else if (f[0] == ',' && f[1] == 'y' && !f[2]) ix = 2; else if (*f) return 0;
    int rl = busca(k, H_REL);
    if (rl >= 0 && !ix) {
        int32_t d = (int32_t)(uint16_t)v - (int32_t)(uint16_t)(pc + 2);
        if (d > 32767) d -= 65536; else if (d < -32768) d += 65536;
        if ((d < -128 || d > 127) && err) *err = "el salto no llega (mas de 128 bytes)";
        out[0] = (uint8_t)rl; out[1] = (uint8_t)d; return 2;
    }
    static const int ZP[3] = { H_ZP, H_ZPX, H_ZPY }, AB[3] = { H_ABS, H_ABX, H_ABY };
    if (an == 1) c = busca(k, ZP[ix]);
    if (c < 0) c = busca(k, AB[ix]);
    if (c < 0) return 0;
    int l = LARGO[OP[c][1]];
    out[0] = (uint8_t)c; out[1] = (uint8_t)v; if (l == 3) out[2] = (uint8_t)(v >> 8);
    return l;
}

/* SOMA_789_DECO_LYNX: el 65SC02 del Lynx: el HuC6280 sin las de Rockwell (rmb, smb, bbr, bbs) ni las de Hudson. Mismo texto. */
static int de_hudson(const char *t)
{
    static const char *const NO[] = { "bbr", "bbs", "rmb", "smb", "bsr", "cla", "clx", "cly", "csh", "csl", "sax", "say", "sxy", "set",
                                      "st0", "st1", "st2", "tai", "tam", "tdd", "tia", "tii", "tin", "tma", "tst", 0 };
    while (*t == ' ' || *t == '\t') t++;
    char w[8]; int k = 0;
    while (k < 7 && t[k] && t[k] != ' ' && t[k] != '\t') { char c = t[k]; w[k] = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c); k++; }
    w[k] = 0;
    for (int i = 0; NO[i]; i++) { int j = 0; while (NO[i][j] && NO[i][j] == w[j]) j++; if (!NO[i][j] && (!w[j] || (w[j] >= '0' && w[j] <= '7' && !w[j + 1]))) return 1; }
    return 0;
}
int c02_dis(const uint8_t *b, uint32_t n, uint16_t pc, char *o, uint32_t cap, const char *(*et)(void *, uint16_t), void *ctx, uint16_t *destino, int *flujo)
{
    int l = huc_dis(b, n, pc, o, cap, et, ctx, destino, flujo);
    if (l && de_hudson(o)) { if (cap) o[0] = 0; return 0; }
    return l;
}
int c02_ensambla(const char *lin, uint16_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err)
{
    if (de_hudson(lin)) { if (err) *err = "esa instrucci\303\263n no es del 65SC02 del Lynx"; return 0; }
    return huc_ensambla(lin, pc, sim, ctx, out, err);
}
