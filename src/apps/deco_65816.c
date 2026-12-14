/* SOMA_779_DECO_SNES: el 65C816 del Deconstructor (la Super Nintendo): de bytes a texto y de texto a bytes. El tamano va en las
 * cifras, para que salgan los mismos bytes: lda #$12 (8 bits) y lda #$1234 (16); lda $12 pagina directa, lda $1234 absoluto y
 * lda $123456 largo. Los inmediatos de A dependen de M y los de X e Y de X: quien desensambla dice como estan (m8, x8).
 * Los saltos, con etiqueta: jsl y jml son largos (24 bits); jmp, jsr y los relativos, del mismo banco. mvn/mvp: origen,destino.
 * Puro: se prueba en el anfitrion (tests/test_deco_779.c). */
#include "deco.h"
#include "deco_int.h"

static const char MN[92][4] = { "brk", "ora", "cop", "tsb", "asl", "php", "phd", "bpl", "trb", "clc", "inc", "tcs", "jsr", "and", "jsl", "bit", "rol", "plp", "pld", "bmi", "sec", "dec", "tsc", "rti", "eor", "wdm", "mvp", "lsr", "pha", "phk", "jmp", "bvc", "mvn", "cli", "phy", "tcd", "jml", "rts", "adc", "per", "stz", "ror", "pla", "rtl", "bvs", "sei", "ply", "tdc", "bra", "sta", "brl", "sty", "stx", "dey", "txa", "phb", "bcc", "tya", "txs", "txy", "ldy", "lda", "ldx", "tay", "tax", "plb", "bcs", "clv", "tsx", "tyx", "cpy", "cmp", "rep", "iny", "dex", "wai", "bne", "pei", "cld", "phx", "stp", "cpx", "sbc", "sep", "inx", "nop", "xba", "beq", "pea", "sed", "plx", "xce" };
enum { M_IMP, M_ACC, M_IM, M_IX, M_I8, M_SIG, M_DP, M_DX, M_DY, M_DI, M_DXI, M_DIY, M_DIL, M_DILY, M_AB, M_ABX, M_ABY, M_AL, M_ALX, M_AI, M_AIX, M_AIL, M_R8, M_R16, M_SR, M_SIY, M_BLK, M_N };
static const uint8_t OP[256][2] = {
    {0,5}, {1,10}, {2,5}, {1,24}, {3,6}, {1,6}, {4,6}, {1,12}, {5,0}, {1,2}, {4,1}, {6,0}, {3,14}, {1,14}, {4,14}, {1,17},
    {7,22}, {1,11}, {1,9}, {1,25}, {8,6}, {1,7}, {4,7}, {1,13}, {9,0}, {1,16}, {10,1}, {11,0}, {8,14}, {1,15}, {4,15}, {1,18},
    {12,14}, {13,10}, {14,17}, {13,24}, {15,6}, {13,6}, {16,6}, {13,12}, {17,0}, {13,2}, {16,1}, {18,0}, {15,14}, {13,14}, {16,14}, {13,17},
    {19,22}, {13,11}, {13,9}, {13,25}, {15,7}, {13,7}, {16,7}, {13,13}, {20,0}, {13,16}, {21,1}, {22,0}, {15,15}, {13,15}, {16,15}, {13,18},
    {23,0}, {24,10}, {25,5}, {24,24}, {26,26}, {24,6}, {27,6}, {24,12}, {28,0}, {24,2}, {27,1}, {29,0}, {30,14}, {24,14}, {27,14}, {24,17},
    {31,22}, {24,11}, {24,9}, {24,25}, {32,26}, {24,7}, {27,7}, {24,13}, {33,0}, {24,16}, {34,0}, {35,0}, {36,17}, {24,15}, {27,15}, {24,18},
    {37,0}, {38,10}, {39,23}, {38,24}, {40,6}, {38,6}, {41,6}, {38,12}, {42,0}, {38,2}, {41,1}, {43,0}, {30,19}, {38,14}, {41,14}, {38,17},
    {44,22}, {38,11}, {38,9}, {38,25}, {40,7}, {38,7}, {41,7}, {38,13}, {45,0}, {38,16}, {46,0}, {47,0}, {30,20}, {38,15}, {41,15}, {38,18},
    {48,22}, {49,10}, {50,23}, {49,24}, {51,6}, {49,6}, {52,6}, {49,12}, {53,0}, {15,2}, {54,0}, {55,0}, {51,14}, {49,14}, {52,14}, {49,17},
    {56,22}, {49,11}, {49,9}, {49,25}, {51,7}, {49,7}, {52,8}, {49,13}, {57,0}, {49,16}, {58,0}, {59,0}, {40,14}, {49,15}, {40,15}, {49,18},
    {60,3}, {61,10}, {62,3}, {61,24}, {60,6}, {61,6}, {62,6}, {61,12}, {63,0}, {61,2}, {64,0}, {65,0}, {60,14}, {61,14}, {62,14}, {61,17},
    {66,22}, {61,11}, {61,9}, {61,25}, {60,7}, {61,7}, {62,8}, {61,13}, {67,0}, {61,16}, {68,0}, {69,0}, {60,15}, {61,15}, {62,16}, {61,18},
    {70,3}, {71,10}, {72,4}, {71,24}, {70,6}, {71,6}, {21,6}, {71,12}, {73,0}, {71,2}, {74,0}, {75,0}, {70,14}, {71,14}, {21,14}, {71,17},
    {76,22}, {71,11}, {71,9}, {71,25}, {77,9}, {71,7}, {21,7}, {71,13}, {78,0}, {71,16}, {79,0}, {80,0}, {36,21}, {71,15}, {21,15}, {71,18},
    {81,3}, {82,10}, {83,4}, {82,24}, {81,6}, {82,6}, {10,6}, {82,12}, {84,0}, {82,2}, {85,0}, {86,0}, {81,14}, {82,14}, {10,14}, {82,17},
    {87,22}, {82,11}, {82,9}, {82,25}, {88,14}, {82,7}, {10,7}, {82,13}, {89,0}, {82,16}, {90,0}, {91,0}, {12,20}, {82,15}, {10,15}, {82,18},
};

static int largo_modo(int m, int m8, int x8)
{
    switch (m) {
    case M_IMP: case M_ACC: return 1;
    case M_IM: return m8 ? 2 : 3;
    case M_IX: return x8 ? 2 : 3;
    case M_AB: case M_ABX: case M_ABY: case M_AI: case M_AIX: case M_AIL: case M_R16: case M_BLK: return 3;
    case M_AL: case M_ALX: return 4;
    default: return 2;
    }
}
int m816_largo(const uint8_t *b, uint32_t n, int m8, int x8)
{
    if (!n) return 0;
    int l = largo_modo(OP[b[0]][1], m8, x8);
    return (uint32_t)l <= n ? l : 0;
}
static void hx(struct tx *t, uint32_t v, int d) { tx_c(t, '$'); tx_hex(t, v, d); }
static int es_flujo(uint8_t op) { return op == 0x4C || op == 0x20 || op == 0x5C || op == 0x22 || OP[op][1] == M_R8 || op == 0x82; }
int m816_dis(const uint8_t *b, uint32_t n, uint32_t pc, int m8, int x8, char *o, uint32_t cap, const char *(*et)(void *, uint32_t), void *ctx, uint32_t *destino, int *flujo)
{
    int l = m816_largo(b, n, m8, x8);
    if (destino) *destino = 0xFFFFFFFFu;
    if (flujo) *flujo = DECO_FL_SIGUE;
    if (!l) { if (cap) o[0] = 0; return 0; }
    uint8_t q[4] = { 0, 0, 0, 0 }; for (int i = 0; i < l; i++) q[i] = b[i];   /* solo los bytes de la instruccion */
    b = q;
    uint8_t op = b[0]; int m = OP[op][1];
    uint32_t v8 = b[1], v16 = (uint32_t)(b[1] | b[2] << 8), v24 = v16 | (uint32_t)b[3] << 16, d = 0xFFFFFFFFu;
    if (l < 3) v16 = v8;
    if (op == 0x4C || op == 0x20) d = (pc & 0xFF0000u) | v16;
    if (op == 0x5C || op == 0x22) d = v24;
    if (m == M_R8) d = (pc & 0xFF0000u) | ((pc + 2 + (uint32_t)(int32_t)(int8_t)b[1]) & 0xFFFF);
    if (m == M_R16) d = (pc & 0xFF0000u) | ((pc + 3 + (uint32_t)(int32_t)(int16_t)v16) & 0xFFFF);
    const char *e = d != 0xFFFFFFFFu && es_flujo(op) && et ? et(ctx, d) : 0;
    struct tx t; dzero(&t, sizeof t);
    tx_pon(&t, MN[OP[op][0]]);
    switch (m) {
    case M_IMP: break;
    case M_ACC: tx_pon(&t, " a"); break;
    case M_IM: case M_IX: case M_I8: case M_SIG: tx_pon(&t, " #"); hx(&t, l == 3 ? v16 : v8, l == 3 ? 4 : 2); break;
    case M_DP: tx_c(&t, ' '); hx(&t, v8, 2); break;
    case M_DX: tx_c(&t, ' '); hx(&t, v8, 2); tx_pon(&t, ",x"); break;
    case M_DY: tx_c(&t, ' '); hx(&t, v8, 2); tx_pon(&t, ",y"); break;
    case M_DI: tx_pon(&t, " ("); hx(&t, v8, 2); tx_c(&t, ')'); break;
    case M_DXI: tx_pon(&t, " ("); hx(&t, v8, 2); tx_pon(&t, ",x)"); break;
    case M_DIY: tx_pon(&t, " ("); hx(&t, v8, 2); tx_pon(&t, "),y"); break;
    case M_DIL: tx_pon(&t, " ["); hx(&t, v8, 2); tx_c(&t, ']'); break;
    case M_DILY: tx_pon(&t, " ["); hx(&t, v8, 2); tx_pon(&t, "],y"); break;
    case M_SR: tx_c(&t, ' '); hx(&t, v8, 2); tx_pon(&t, ",s"); break;
    case M_SIY: tx_pon(&t, " ("); hx(&t, v8, 2); tx_pon(&t, ",s),y"); break;
    case M_AB: tx_c(&t, ' '); if (e) tx_pon(&t, e); else hx(&t, v16, 4); break;
    case M_ABX: tx_c(&t, ' '); hx(&t, v16, 4); tx_pon(&t, ",x"); break;
    case M_ABY: tx_c(&t, ' '); hx(&t, v16, 4); tx_pon(&t, ",y"); break;
    case M_AL: tx_c(&t, ' '); if (e) tx_pon(&t, e); else hx(&t, v24, 6); break;
    case M_ALX: tx_c(&t, ' '); hx(&t, v24, 6); tx_pon(&t, ",x"); break;
    case M_AI: tx_pon(&t, " ("); hx(&t, v16, 4); tx_c(&t, ')'); break;
    case M_AIX: tx_pon(&t, " ("); hx(&t, v16, 4); tx_pon(&t, ",x)"); break;
    case M_AIL: tx_pon(&t, " ["); hx(&t, v16, 4); tx_c(&t, ']'); break;
    case M_R8: case M_R16: tx_c(&t, ' '); if (e) tx_pon(&t, e); else hx(&t, d & 0xFFFF, 4); break;
    case M_BLK: tx_c(&t, ' '); hx(&t, b[2], 2); tx_c(&t, ','); hx(&t, b[1], 2); break;
    }
    if (t.err || !t.d || t.n + 1 > cap) { tx_libera(&t); if (cap) o[0] = 0; return 0; }
    dmov(o, t.d, t.n + 1); tx_libera(&t);
    if (destino) *destino = d;
    if (flujo) {
        if (op == 0x4C || op == 0x5C || op == 0x80 || op == 0x82) *flujo = DECO_FL_SALTO;
        else if (m == M_R8) *flujo = DECO_FL_SI;
        else if (op == 0x20 || op == 0x22) *flujo = DECO_FL_LLAMA;
        else if (op == 0x60 || op == 0x6B || op == 0x40 || op == 0x6C || op == 0x7C || op == 0xDC || op == 0xDB || op == 0x00) *flujo = DECO_FL_FIN;
    }
    return l;
}

/* ---------------------------------------------------------------- de texto a bytes */
static char mi(char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; }
static int busca(int k, int m) { for (int c = 0; c < 256; c++) if (OP[c][0] == k && OP[c][1] == m) return c; return -1; }
/* el valor de una expresion; ancho: 1, 2 o 3 bytes por sus cifras (los numeros), 0 si lleva una etiqueta */
static int valor(const char *s, int (*sim)(void *, const char *, int32_t *), void *ctx, int32_t *v, int *ancho, const char **fin)
{
    const char *p = s; int sr = 0; *ancho = 0;
    if (*p == '$') { int dg = 0; const char *q = p + 1; while ((*q >= '0' && *q <= '9') || (mi(*q) >= 'a' && mi(*q) <= 'f')) { q++; dg++; }
                     if (dg && (*q == 0 || *q == ',' || *q == ')' || *q == ']')) *ancho = dg <= 2 ? 1 : dg <= 4 ? 2 : 3; }
    else if (*p >= '0' && *p <= '9') { const char *q = p; int32_t x = 0; while (*q >= '0' && *q <= '9') x = x * 10 + (*q++ - '0');
                                       if (*q == 0 || *q == ',' || *q == ')' || *q == ']') *ancho = x < 256 ? 1 : x < 65536 ? 2 : 3; }
    if (deco_expr(&p, sim, ctx, v, &sr)) return -1;
    *fin = p;
    return 0;
}
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
int m816_ensambla(const char *lin, uint32_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err)
{
    if (err) *err = 0;
    const char *p = lin; while (*p == ' ' || *p == '\t') p++;
    char m[4]; int i = 0;
    while (i < 3 && *p && *p != ' ' && *p != '\t') m[i++] = mi(*p++);
    m[i] = 0;
    if (i != 3 || (*p && *p != ' ' && *p != '\t')) return 0;
    int k = -1; for (int j = 0; j < 92; j++) if (igual(MN[j], m)) { k = j; break; }
    if (k < 0) return 0;
    char op[160]; int n = 0;
    for (; *p && n < 159; p++) if (*p != ' ' && *p != '\t') op[n++] = *p;
    op[n] = 0;
    for (int j = 1; j < n; j++) if ((op[j] == 'X' || op[j] == 'Y' || op[j] == 'S') && (op[j - 1] == ',')) op[j] = mi(op[j]);
    int c = -1, ancho = 0; int32_t v = 0, v2 = 0; const char *f = op;
    if (!n) { c = busca(k, M_IMP); if (c < 0) c = busca(k, M_ACC); if (c < 0) return 0; out[0] = (uint8_t)c; return 1; }
    if ((op[0] == 'a' || op[0] == 'A') && !op[1]) { c = busca(k, M_ACC); if (c < 0) return 0; out[0] = (uint8_t)c; return 1; }
    if (op[0] == '#') {
        const char *q = op + 1; int parte = 0;
        if (*q == '<') { parte = 1; q++; } else if (*q == '>') { parte = 2; q++; } else if (*q == '^') { parte = 3; q++; }
        if (valor(q, sim, ctx, &v, &ancho, &f) || *f) return 0;
        if (parte == 1) { v &= 0xFF; ancho = 1; } else if (parte == 2) { v = (v >> 8) & 0xFF; ancho = 1; } else if (parte == 3) { v = (v >> 16) & 0xFF; ancho = 1; }
        static const int MI[4] = { M_IM, M_IX, M_I8, M_SIG };
        for (int z = 0; z < 4 && c < 0; z++) c = busca(k, MI[z]);
        if (c < 0) return 0;
        int md = OP[c][1], dos = (md == M_IM || md == M_IX) && ancho != 1;
        out[0] = (uint8_t)c; out[1] = (uint8_t)v;
        if (dos) { out[2] = (uint8_t)(v >> 8); return 3; }
        if (v < -128 || v > 255) { if (err) *err = "el valor no cabe en un byte"; }
        return 2;
    }
    if (op[0] == '(' || op[0] == '[') {
        int lar = op[0] == '[';
        if (valor(op + 1, sim, ctx, &v, &ancho, &f)) return 0;
        int md = -1;
        if (!lar && f[0] == ',' && f[1] == 'x' && f[2] == ')' && !f[3]) md = ancho == 1 ? M_DXI : M_AIX;
        else if (!lar && f[0] == ',' && f[1] == 's' && f[2] == ')' && f[3] == ',' && f[4] == 'y' && !f[5]) md = M_SIY;
        else if (!lar && f[0] == ')' && f[1] == ',' && f[2] == 'y' && !f[3]) md = M_DIY;
        else if (!lar && f[0] == ')' && !f[1]) md = ancho == 1 ? M_DI : M_AI;
        else if (lar && f[0] == ']' && f[1] == ',' && f[2] == 'y' && !f[3]) md = M_DILY;
        else if (lar && f[0] == ']' && !f[1]) md = ancho == 1 ? M_DIL : M_AIL;
        if (md < 0) return 0;
        c = busca(k, md);
        if (c < 0 && md == M_DI) c = busca(k, M_AI);                  /* jmp ($12): absoluto */
        if (c < 0 && md == M_DIL) c = busca(k, M_AIL);
        if (c < 0 && md == M_DXI) c = busca(k, M_AIX);
        if (c < 0) return 0;
        int l = largo_modo(OP[c][1], 1, 1);
        out[0] = (uint8_t)c; out[1] = (uint8_t)v; if (l == 3) out[2] = (uint8_t)(v >> 8);
        return l;
    }
    if (valor(op, sim, ctx, &v, &ancho, &f)) return 0;
    if (f[0] == ',' && k >= 0 && (busca(k, M_BLK) >= 0)) {           /* mvn/mvp origen,destino */
        const char *g = f + 1; int a2; if (valor(g, sim, ctx, &v2, &a2, &f) || *f) return 0;
        c = busca(k, M_BLK); out[0] = (uint8_t)c; out[1] = (uint8_t)v2; out[2] = (uint8_t)v; return 3;
    }
    int ix = 0; if (f[0] == ',' && f[1] == 'x' && !f[2]) ix = 1; else if (f[0] == ',' && f[1] == 'y' && !f[2]) ix = 2; else if (f[0] == ',' && f[1] == 's' && !f[2]) ix = 3; else if (*f) return 0;
    int r8 = busca(k, M_R8), r16 = busca(k, M_R16);
    if ((r8 >= 0 || r16 >= 0) && !ix) {
        int32_t d = (int32_t)((uint32_t)v & 0xFFFF) - (int32_t)((pc + (r8 >= 0 ? 2u : 3u)) & 0xFFFF);
        if (d > 32767) d -= 65536; else if (d < -32768) d += 65536;
        if (ancho == 0 && ((uint32_t)v >> 16) && ((uint32_t)v >> 16) != (pc >> 16) && err) *err = "el salto va a otro banco";
        if (r8 >= 0) { if ((d < -128 || d > 127) && err) *err = "el salto no llega (mas de 128 bytes)"; out[0] = (uint8_t)r8; out[1] = (uint8_t)d; return 2; }
        out[0] = (uint8_t)r16; out[1] = (uint8_t)d; out[2] = (uint8_t)(d >> 8); return 3;
    }
    static const int DP[4] = { M_DP, M_DX, M_DY, M_SR }, AB[4] = { M_AB, M_ABX, M_ABY, -1 }, AL[4] = { M_AL, M_ALX, -1, -1 };
    if (ancho == 0) {                                                  /* una etiqueta: jsl/jml largos; el resto, absoluto del banco */
        if (busca(k, M_AL) >= 0 && busca(k, M_AB) < 0) ancho = 3;
        else if (ix < 3 && busca(k, AB[ix]) >= 0) ancho = 2;
        else ancho = 3;
    }
    if (ancho == 1) c = busca(k, DP[ix]);
    if (c < 0 && ancho <= 2 && AB[ix] >= 0) c = busca(k, AB[ix]);
    if (c < 0 && AL[ix] >= 0) c = busca(k, AL[ix]);
    if (c < 0) return 0;
    int l = largo_modo(OP[c][1], 1, 1);
    if (l == 3 && ((uint32_t)v >> 16) && ((uint32_t)v >> 16) != (pc >> 16) && (k == 12 || k == 30) && err) *err = "jmp/jsr no llega a otro banco (usa jml/jsl)";
    out[0] = (uint8_t)c; out[1] = (uint8_t)v; if (l >= 3) out[2] = (uint8_t)(v >> 8); if (l == 4) out[3] = (uint8_t)(v >> 16);
    return l;
}
