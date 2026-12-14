/* SOMA_777_DECO_NES: el 6502 del Deconstructor (la NES): de bytes a texto y de texto a bytes, solo con las 151 instrucciones
 * oficiales (las demas van como datos). El texto lleva el tamano en las cifras, para que salgan los mismos bytes:
 *   lda #$10       inmediato              lda $10        pagina cero (2 cifras)      lda $0010     absoluto (4 cifras)
 *   lda $10,x / lda $0010,x / ldx $10,y / lda $1234,y     lda ($10,x) / lda ($10),y    jmp ($1234)
 *   asl a          acumulador             bne L03_8012   relativo
 * Con una etiqueta (L03_8012) o una expresion, es absoluto (o relativo en los saltos). #<expr y #>expr: el byte bajo y el alto. */
#include "deco.h"
#include "deco_int.h"

static const char MN[56][4] = { "adc", "and", "asl", "bcc", "bcs", "beq", "bit", "bmi", "bne", "bpl", "brk", "bvc", "bvs", "clc", "cld", "cli", "clv", "cmp", "cpx", "cpy", "dec", "dex", "dey", "eor", "inc", "inx", "iny", "jmp", "jsr", "lda", "ldx", "ldy", "lsr", "nop", "ora", "pha", "php", "pla", "plp", "rol", "ror", "rti", "rts", "sbc", "sec", "sed", "sei", "sta", "stx", "sty", "tax", "tay", "tsx", "txa", "txs", "tya" };
enum { M_IMP, M_ACC, M_IMM, M_ZP, M_ZPX, M_ZPY, M_ABS, M_ABSX, M_ABSY, M_IND, M_INDX, M_INDY, M_REL, M_N };
static const uint8_t LARGO[M_N] = { 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 2, 2, 2 };
/* por codigo: { la palabra + 1 (0 = no oficial), el modo } */
static const uint8_t OP[256][2] = {
    {11,0}, {35,10}, {0,0}, {0,0}, {0,0}, {35,3}, {3,3}, {0,0}, {37,0}, {35,2}, {3,1}, {0,0}, {0,0}, {35,6}, {3,6}, {0,0},
    {10,12}, {35,11}, {0,0}, {0,0}, {0,0}, {35,4}, {3,4}, {0,0}, {14,0}, {35,8}, {0,0}, {0,0}, {0,0}, {35,7}, {3,7}, {0,0},
    {29,6}, {2,10}, {0,0}, {0,0}, {7,3}, {2,3}, {40,3}, {0,0}, {39,0}, {2,2}, {40,1}, {0,0}, {7,6}, {2,6}, {40,6}, {0,0},
    {8,12}, {2,11}, {0,0}, {0,0}, {0,0}, {2,4}, {40,4}, {0,0}, {45,0}, {2,8}, {0,0}, {0,0}, {0,0}, {2,7}, {40,7}, {0,0},
    {42,0}, {24,10}, {0,0}, {0,0}, {0,0}, {24,3}, {33,3}, {0,0}, {36,0}, {24,2}, {33,1}, {0,0}, {28,6}, {24,6}, {33,6}, {0,0},
    {12,12}, {24,11}, {0,0}, {0,0}, {0,0}, {24,4}, {33,4}, {0,0}, {16,0}, {24,8}, {0,0}, {0,0}, {0,0}, {24,7}, {33,7}, {0,0},
    {43,0}, {1,10}, {0,0}, {0,0}, {0,0}, {1,3}, {41,3}, {0,0}, {38,0}, {1,2}, {41,1}, {0,0}, {28,9}, {1,6}, {41,6}, {0,0},
    {13,12}, {1,11}, {0,0}, {0,0}, {0,0}, {1,4}, {41,4}, {0,0}, {47,0}, {1,8}, {0,0}, {0,0}, {0,0}, {1,7}, {41,7}, {0,0},
    {0,0}, {48,10}, {0,0}, {0,0}, {50,3}, {48,3}, {49,3}, {0,0}, {23,0}, {0,0}, {54,0}, {0,0}, {50,6}, {48,6}, {49,6}, {0,0},
    {4,12}, {48,11}, {0,0}, {0,0}, {50,4}, {48,4}, {49,5}, {0,0}, {56,0}, {48,8}, {55,0}, {0,0}, {0,0}, {48,7}, {0,0}, {0,0},
    {32,2}, {30,10}, {31,2}, {0,0}, {32,3}, {30,3}, {31,3}, {0,0}, {52,0}, {30,2}, {51,0}, {0,0}, {32,6}, {30,6}, {31,6}, {0,0},
    {5,12}, {30,11}, {0,0}, {0,0}, {32,4}, {30,4}, {31,5}, {0,0}, {17,0}, {30,8}, {53,0}, {0,0}, {32,7}, {30,7}, {31,8}, {0,0},
    {20,2}, {18,10}, {0,0}, {0,0}, {20,3}, {18,3}, {21,3}, {0,0}, {27,0}, {18,2}, {22,0}, {0,0}, {20,6}, {18,6}, {21,6}, {0,0},
    {9,12}, {18,11}, {0,0}, {0,0}, {0,0}, {18,4}, {21,4}, {0,0}, {15,0}, {18,8}, {0,0}, {0,0}, {0,0}, {18,7}, {21,7}, {0,0},
    {19,2}, {44,10}, {0,0}, {0,0}, {19,3}, {44,3}, {25,3}, {0,0}, {26,0}, {44,2}, {34,0}, {0,0}, {19,6}, {44,6}, {25,6}, {0,0},
    {6,12}, {44,11}, {0,0}, {0,0}, {0,0}, {44,4}, {25,4}, {0,0}, {46,0}, {44,8}, {0,0}, {0,0}, {0,0}, {44,7}, {25,7}, {0,0},
};

int m65_largo(const uint8_t *b, uint32_t n)
{
    if (!n || !OP[b[0]][0]) return 0;
    int l = LARGO[OP[b[0]][1]];
    return (uint32_t)l <= n ? l : 0;
}
static void h2(struct tx *t, uint32_t v) { tx_c(t, '$'); tx_hex(t, v, 2); }
static void dir(struct tx *t, uint16_t a, const char *(*et)(void *, uint16_t), void *ctx)
{
    const char *e = et ? et(ctx, a) : 0;
    if (e) tx_pon(t, e); else { tx_c(t, '$'); tx_hex(t, a, 4); }
}
int m65_dis(const uint8_t *b, uint32_t n, uint16_t pc, char *o, uint32_t cap, const char *(*et)(void *, uint16_t), void *ctx, uint16_t *destino, int *flujo)
{
    int l = m65_largo(b, n);
    if (destino) *destino = 0;
    if (flujo) *flujo = 0;
    if (!l) { if (cap) o[0] = 0; return 0; }
    int k = OP[b[0]][0] - 1, m = OP[b[0]][1];
    uint16_t a = l == 3 ? (uint16_t)(b[1] | b[2] << 8) : b[1], d = 0; int hay = 0;
    struct tx t; dzero(&t, sizeof t);
    tx_pon(&t, MN[k]);
    switch (m) {
    case M_IMP: break;
    case M_ACC: tx_pon(&t, " a"); break;
    case M_IMM: tx_pon(&t, " #"); h2(&t, a); break;
    case M_ZP: tx_c(&t, ' '); h2(&t, a); break;
    case M_ZPX: tx_c(&t, ' '); h2(&t, a); tx_pon(&t, ",x"); break;
    case M_ZPY: tx_c(&t, ' '); h2(&t, a); tx_pon(&t, ",y"); break;
    case M_ABS: tx_c(&t, ' '); dir(&t, a, et, ctx); d = a; hay = 1; break;
    case M_ABSX: tx_c(&t, ' '); dir(&t, a, et, ctx); tx_pon(&t, ",x"); d = a; hay = 1; break;
    case M_ABSY: tx_c(&t, ' '); dir(&t, a, et, ctx); tx_pon(&t, ",y"); d = a; hay = 1; break;
    case M_IND: tx_pon(&t, " ("); dir(&t, a, et, ctx); tx_c(&t, ')'); d = a; hay = 1; break;
    case M_INDX: tx_pon(&t, " ("); h2(&t, a); tx_pon(&t, ",x)"); break;
    case M_INDY: tx_pon(&t, " ("); h2(&t, a); tx_pon(&t, "),y"); break;
    case M_REL: d = (uint16_t)(pc + 2 + (int8_t)b[1]); tx_c(&t, ' '); dir(&t, d, et, ctx); hay = 1; break;
    }
    if (t.err || !t.d || t.n + 1 > cap) { tx_libera(&t); if (cap) o[0] = 0; return 0; }
    dmov(o, t.d, t.n + 1); tx_libera(&t);
    if (destino && hay) *destino = d;
    if (flujo) {                                                       /* 0 sigue, 1 salta y sigue, 2 no sigue */
        uint8_t c = b[0];
        if (c == 0x4C || c == 0x6C || c == 0x60 || c == 0x40 || c == 0x00) *flujo = 2;
        else if (m == M_REL || c == 0x20) *flujo = 1;
    }
    return l;
}

/* ---------------------------------------------------------------- de texto a bytes */
static char mi(char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; }
static int busca_modo(int k, int m) { for (int c = 0; c < 256; c++) if (OP[c][0] == k + 1 && OP[c][1] == m) return c; return -1; }
/* el operando sin espacios. *ancho: 1 si es un numero de pagina cero (2 cifras o menos de 256), 2 si no */
static int valor(const char *s, int (*sim)(void *, const char *, int32_t *), void *ctx, int32_t *v, int *ancho, const char **fin)
{
    const char *p = s; int sr = 0;
    *ancho = 2;
    if (*p == '$') { int d = 0; const char *q = p + 1; while ((*q >= '0' && *q <= '9') || (mi(*q) >= 'a' && mi(*q) <= 'f')) { q++; d++; }
                     if (d && d <= 2 && (*q == 0 || *q == ',' || *q == ')')) *ancho = 1; }
    else if (*p >= '0' && *p <= '9') { const char *q = p; int32_t x = 0; while (*q >= '0' && *q <= '9') x = x * 10 + (*q++ - '0');
                                       if (x < 256 && (*q == 0 || *q == ',' || *q == ')')) *ancho = 1; }
    if (deco_expr(&p, sim, ctx, v, &sr)) return -1;
    *fin = p;
    return 0;
}
int m65_ensambla(const char *lin, uint16_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err)
{
    if (err) *err = 0;
    const char *p = lin; while (*p == ' ' || *p == '\t') p++;
    char m[4]; int i = 0;
    while (i < 3 && *p && *p != ' ' && *p != '\t') m[i++] = mi(*p++);
    m[i] = 0;
    if (i != 3 || (*p && *p != ' ' && *p != '\t')) return 0;
    int k = -1; for (int j = 0; j < 56; j++) if (MN[j][0] == m[0] && MN[j][1] == m[1] && MN[j][2] == m[2]) { k = j; break; }
    if (k < 0) return 0;
    char op[160]; int n = 0;
    for (; *p && n < 159; p++) if (*p != ' ' && *p != '\t') op[n++] = *p;
    op[n] = 0;
    for (int j = 0; j < n; j++) if ((op[j] == 'X' || op[j] == 'Y') && j && op[j - 1] == ',') op[j] = mi(op[j]);
    int c = -1; int32_t v = 0; int ancho = 2; const char *f = op;
    if (!n) { c = busca_modo(k, M_IMP); if (c < 0) c = busca_modo(k, M_ACC); }
    else if ((op[0] == 'a' || op[0] == 'A') && !op[1]) c = busca_modo(k, M_ACC);
    else if (op[0] == '#') {
        const char *q = op + 1; int parte = 0;
        if (*q == '<') { parte = 1; q++; } else if (*q == '>') { parte = 2; q++; }
        int w; if (valor(q, sim, ctx, &v, &w, &f) || *f) return 0;
        if (parte == 1) v &= 0xFF; else if (parte == 2) v = (v >> 8) & 0xFF;
        c = busca_modo(k, M_IMM);
        if (c >= 0 && (v < -128 || v > 255) && err) *err = "el valor no cabe en un byte";
        if (c >= 0) { out[0] = (uint8_t)c; out[1] = (uint8_t)v; return 2; }
        return 0;
    }
    else if (op[0] == '(') {
        if (valor(op + 1, sim, ctx, &v, &ancho, &f)) return 0;
        if (f[0] == ',' && f[1] == 'x' && f[2] == ')' && !f[3]) c = busca_modo(k, M_INDX);
        else if (f[0] == ')' && f[1] == ',' && f[2] == 'y' && !f[3]) c = busca_modo(k, M_INDY);
        else if (f[0] == ')' && !f[1]) c = busca_modo(k, M_IND);
        if (c < 0) return 0;
        if (OP[c][1] == M_IND) { out[0] = (uint8_t)c; out[1] = (uint8_t)v; out[2] = (uint8_t)(v >> 8); return 3; }
        if ((v < 0 || v > 255) && err) *err = "la direccion no esta en la pagina cero";
        out[0] = (uint8_t)c; out[1] = (uint8_t)v; return 2;
    }
    else {
        if (valor(op, sim, ctx, &v, &ancho, &f)) return 0;
        int ix = 0; if (f[0] == ',' && f[1] == 'x' && !f[2]) ix = 1; else if (f[0] == ',' && f[1] == 'y' && !f[2]) ix = 2; else if (*f) return 0;
        int rel = busca_modo(k, M_REL);
        if (rel >= 0) {
            if (ix) return 0;
            int32_t d = v - (int32_t)((pc + 2) & 0xFFFF);
            if ((d < -128 || d > 127) && err) *err = "el salto no llega (mas de 128 bytes)";
            out[0] = (uint8_t)rel; out[1] = (uint8_t)d; return 2;
        }
        static const int ZP[3] = { M_ZP, M_ZPX, M_ZPY }, AB[3] = { M_ABS, M_ABSX, M_ABSY };
        if (ancho == 1) c = busca_modo(k, ZP[ix]);
        if (c < 0) c = busca_modo(k, AB[ix]);
        if (c < 0 && ancho == 2) { c = busca_modo(k, ZP[ix]); if (c >= 0 && (v < 0 || v > 255) && err) *err = "la direccion no esta en la pagina cero"; }
        if (c < 0) return 0;
        out[0] = (uint8_t)c; out[1] = (uint8_t)v;
        if (LARGO[OP[c][1]] == 3) { out[2] = (uint8_t)(v >> 8); return 3; }
        return 2;
    }
    if (c < 0) return 0;
    out[0] = (uint8_t)c; return 1;
}
