/* SOMA_723_CREADOR_MD: ver mdpy.h. Un solo paso: el analizador lee el Python y escribe a la vez el codigo de pila del motor
 * (mdpy_motor.s); los saltos y llamadas hacia delante se apuntan y se rellenan al final, y todo lo que es una direccion de la ROM se
 * apunta tambien (va relativo al codigo o a los textos hasta saber donde caen). */
#include "mdpy.h"
#include "mdpy_motor.h"
#include "../fonts/font_classic.h"

/* ---------------------------------------------------------------- el codigo de pila (igual que la tabla ops de mdpy_motor.s) */
enum { OP_FIN, OP_K, OP_V, OP_PV, OP_SUMA, OP_RESTA, OP_POR, OP_DIV, OP_MOD, OP_Y, OP_O, OP_XO, OP_IZQ, OP_DER, OP_NEG, OP_NO, OP_INV,
       OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE, OP_SALTA, OP_SI0, OP_SINO0, OP_LLAMA, OP_VUELVE, OP_LEE, OP_PON, OP_SIS, OP_SACA,
       OP_DUP, OP_LARGO, OP_TRAMPA };
struct sis_def { const char *n; int sis, amin, amax; };
static const struct sis_def SIS[] = {
    { "espera", 0, 0, 0 }, { "sprite", 1, 4, 5 }, { "oculta", 2, 1, 1 }, { "fondo", 3, 3, 4 }, { "texto", 4, 3, 3 }, { "numero", 5, 3, 3 },
    { "limpia", 6, 0, 0 }, { "mando", 7, 0, 1 }, { "azar", 8, 1, 1 }, { "color", 9, 3, 3 }, { "sonido", 10, 3, 3 }, { "ruido", 11, 1, 1 },
    { "desplaza", 12, 2, 2 }, { "choca", 13, 8, 8 }, { "cuadro", 14, 0, 0 }, { "fondo_color", 15, 1, 1 }, { "abs", 16, 1, 1 },
    { "min", 17, 2, 2 }, { "max", 18, 2, 2 }, { "rellena", 19, 1, 2 }, { 0, 0, 0, 0 } };
struct cte_def { const char *n; int32_t v; };
static const struct cte_def CTE[] = {
    { "ARRIBA", 1 }, { "ABAJO", 2 }, { "IZQUIERDA", 4 }, { "DERECHA", 8 }, { "BOTON_B", 16 }, { "BOTON_C", 32 }, { "BOTON_A", 64 },
    { "START", 128 }, { "ANCHO", 320 }, { "ALTO", 224 }, { "True", 1 }, { "False", 0 }, { "None", 0 }, { 0, 0 } };
/* la paleta de siempre (si el juego no pone las suyas): 16 colores claros y distintos; el 15 es el blanco del texto */
static const uint16_t PAL_DEF[16] = { 0x000, 0x235, 0x725, 0x085, 0xA53, 0x655, 0xCCC, 0xFCA, 0xF05, 0xFA0, 0xFE2, 0x0E3, 0x2AF, 0x879, 0xF7A, 0xFFF };

#define RAM_VARS   0x00FF0000u
#define RAM_LISTAS 0x00FF4000u
#define RAM_LISTAS_FIN 0x00FFC000u
#define MAX_VARS   4000
#define MAX_SIM    1500
#define COD_MAX    (192u << 10)
#define TXT_MAX    (32u << 10)
#define CAS_MAX    1200                                  /* casillas de 8x8 del juego (VRAM 0x1000-0xB000) */
#define IMG_MAX    256
#define REU_MAX    8192                                  /* direcciones por recolocar */
#define PEND_MAX   2048                                  /* llamadas a funciones aun no definidas */
#define INI_MAX    (16u << 10)                           /* valores iniciales de las listas (longs) */

/* ---------------------------------------------------------------- estado */
enum { T_FIN, T_NL, T_IND, T_DED, T_NOM, T_NUM, T_TXT, T_OP };
struct tok { int t; int32_t v; char s[48]; int linea; const char *txt; uint32_t ntxt; };
enum { S_VAR = 1, S_FUNC, S_LISTA, S_IMG, S_GLOBAL };
struct sim { char n[40]; uint8_t tipo; int16_t ambito; int32_t val, len; int8_t nparams, definida, global; int16_t params[8]; };
static struct {
    const char *src; uint32_t n, p; int linea;
    struct tok t, sig; int hay_sig;
    int ind[64], nind, pend_ded, ini_linea, parens;
    uint8_t cod[COD_MAX]; uint32_t ncod;
    char txt[TXT_MAX]; uint32_t ntxt;
    uint32_t reu[REU_MAX]; uint8_t reu_t[REU_MAX]; int nreu;          /* 0: relativo al codigo, 1: a los textos */
    struct { uint32_t pos; int sim; int args; int linea; } pend[PEND_MAX]; int npend;
    struct sim s[MAX_SIM]; int ns;
    int nvars; uint32_t lista_sig;
    uint32_t ini[INI_MAX]; uint32_t nini;
    uint8_t cas[CAS_MAX][32]; int ncas;
    uint16_t img[IMG_MAX][3]; int nimg;
    uint16_t pal[64]; int pal_puesta;
    char titulo[49]; char modulo[24];
    int ambito, en_funcion;                                           /* la funcion que se compila (-1 fuera) */
    struct { uint32_t pos[64]; int n; uint32_t cont; int es_for; } bucle[16]; int nbucle;
    int nfun;
    struct mdpy_error *err; int fallo;
} G;
static char g_ultimo[220];

/* ---------------------------------------------------------------- utiles */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t k = 0; if (!cap) return; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } d[k] = 0; }
static void cat(char *d, const char *s, uint32_t cap) { uint32_t k = sl(d); while (s && *s && k + 1 < cap) d[k++] = *s++; if (k < cap) d[k] = 0; }
static void num(char *d, uint32_t cap, int32_t v)
{
    char b[16]; int k = 0; uint32_t u = v < 0 ? (uint32_t)-v : (uint32_t)v;
    do { b[k++] = (char)('0' + u % 10); u /= 10; } while (u);
    if (v < 0) b[k++] = '-';
    char o[16]; for (int i = 0; i < k; i++) o[i] = b[k - 1 - i]; o[k] = 0; cat(d, o, cap);
}
static void falla(const char *m, const char *x)
{
    if (G.fallo) return;
    G.fallo = 1; G.err->linea = G.t.linea ? G.t.linea : G.linea;
    cpy(G.err->msg, m, sizeof G.err->msg);
    if (x) { cat(G.err->msg, " '", sizeof G.err->msg); cat(G.err->msg, x, sizeof G.err->msg); cat(G.err->msg, "'", sizeof G.err->msg); }
}

/* ---------------------------------------------------------------- el lexico (con la sangria de Python) */
static int es_letra(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (uint8_t)c >= 0x80; }
static int es_cifra(char c) { return c >= '0' && c <= '9'; }
static void lee_tok(struct tok *t)
{
    t->s[0] = 0; t->v = 0; t->txt = 0; t->ntxt = 0;
    if (G.pend_ded) { G.pend_ded--; t->t = T_DED; t->linea = G.linea; return; }
    for (;;) {
        if (G.ini_linea && !G.parens) {                              /* principio de linea: la sangria */
            int col = 0; uint32_t q = G.p;
            while (q < G.n && (G.src[q] == ' ' || G.src[q] == '\t')) { col = G.src[q] == '\t' ? (col / 8 + 1) * 8 : col + 1; q++; }
            if (q >= G.n) { G.p = q; break; }
            if (G.src[q] == '#' || G.src[q] == '\n' || G.src[q] == '\r') {   /* linea vacia o comentario: no cuenta */
                while (q < G.n && G.src[q] != '\n') q++;
                if (q < G.n) { q++; G.linea++; }
                G.p = q; continue;
            }
            G.p = q; G.ini_linea = 0;
            if (col > G.ind[G.nind - 1]) {
                if (G.nind >= 63) { falla("demasiada sangria", 0); t->t = T_FIN; return; }
                G.ind[G.nind++] = col; t->t = T_IND; t->linea = G.linea; return;
            }
            if (col < G.ind[G.nind - 1]) {
                int n = 0; while (G.nind > 1 && col < G.ind[G.nind - 1]) { G.nind--; n++; }
                if (col != G.ind[G.nind - 1]) { falla("la sangria no cuadra con la de antes", 0); t->t = T_FIN; return; }
                G.pend_ded = n - 1; t->t = T_DED; t->linea = G.linea; return;
            }
        }
        if (G.p >= G.n) break;
        char c = G.src[G.p];
        if (c == ' ' || c == '\t' || c == '\r') { G.p++; continue; }
        if (c == '\\' && G.p + 1 < G.n && G.src[G.p + 1] == '\n') { G.p += 2; G.linea++; continue; }
        if (c == '#') { while (G.p < G.n && G.src[G.p] != '\n') G.p++; continue; }
        if (c == '\n') {
            G.p++; t->linea = G.linea; G.linea++;
            if (G.parens) continue;
            G.ini_linea = 1; t->t = T_NL; return;
        }
        t->linea = G.linea;
        if (es_letra(c)) {
            uint32_t k = 0; while (G.p < G.n && (es_letra(G.src[G.p]) || es_cifra(G.src[G.p]))) { if (k + 1 < sizeof t->s) t->s[k++] = G.src[G.p]; G.p++; }
            t->s[k] = 0; t->t = T_NOM; return;
        }
        if (es_cifra(c)) {
            uint32_t v = 0; int base = 10;
            if (c == '0' && G.p + 1 < G.n && (G.src[G.p + 1] == 'x' || G.src[G.p + 1] == 'X')) { base = 16; G.p += 2; }
            else if (c == '0' && G.p + 1 < G.n && (G.src[G.p + 1] == 'b' || G.src[G.p + 1] == 'B')) { base = 2; G.p += 2; }
            while (G.p < G.n) {
                char d = G.src[G.p]; int x;
                if (d == '_') { G.p++; continue; }
                if (es_cifra(d)) x = d - '0'; else if (d >= 'a' && d <= 'f') x = d - 'a' + 10; else if (d >= 'A' && d <= 'F') x = d - 'A' + 10; else break;
                if (x >= base) break;
                v = v * (uint32_t)base + (uint32_t)x; G.p++;
            }
            if (G.p < G.n && (G.src[G.p] == '.' || es_letra(G.src[G.p]))) { falla("solo hay numeros enteros", 0); }
            t->t = T_NUM; t->v = (int32_t)v; return;
        }
        if (c == '"' || c == '\'') {                                 /* textos: '...', "..." y """...""" */
            int triple = G.p + 2 < G.n && G.src[G.p + 1] == c && G.src[G.p + 2] == c;
            G.p += triple ? 3 : 1;
            uint32_t ini = G.p;
            for (;;) {
                if (G.p >= G.n) { falla("falta cerrar las comillas", 0); t->t = T_FIN; return; }
                char d = G.src[G.p];
                if (triple && d == c && G.p + 2 < G.n && G.src[G.p + 1] == c && G.src[G.p + 2] == c) { t->txt = G.src + ini; t->ntxt = G.p - ini; G.p += 3; break; }
                if (!triple && d == c) { t->txt = G.src + ini; t->ntxt = G.p - ini; G.p++; break; }
                if (!triple && d == '\n') { falla("falta cerrar las comillas", 0); t->t = T_FIN; return; }
                if (d == '\n') G.linea++;
                if (d == '\\') G.p++;
                G.p++;
            }
            t->t = T_TXT; return;
        }
        /* operadores: los de dos y tres letras primero */
        static const char *const OPS[] = { "**=", "//=", ">>=", "<<=", "==", "!=", "<=", ">=", "//", "<<", ">>", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "**", "->", 0 };
        for (int i = 0; OPS[i]; i++) { uint32_t k = sl(OPS[i]); if (G.p + k <= G.n) { uint32_t j = 0; while (j < k && G.src[G.p + j] == OPS[i][j]) j++; if (j == k) { cpy(t->s, OPS[i], sizeof t->s); G.p += k; t->t = T_OP; return; } } }
        if (c == '(' || c == '[' || c == '{') G.parens++;
        if ((c == ')' || c == ']' || c == '}') && G.parens) G.parens--;
        t->s[0] = c; t->s[1] = 0; G.p++; t->t = T_OP;
        if (!(c == '(' || c == ')' || c == '[' || c == ']' || c == ',' || c == ':' || c == '.' || c == '+' || c == '-' || c == '*' || c == '/' || c == '%' ||
              c == '<' || c == '>' || c == '=' || c == '&' || c == '|' || c == '^' || c == '~')) { char x[2] = { c, 0 }; falla("no entiendo el caracter", x); t->t = T_FIN; }
        return;
    }
    /* el final: cierra la ultima linea y las sangrias */
    t->linea = G.linea;
    if (!G.ini_linea) { G.ini_linea = 1; t->t = T_NL; return; }
    if (G.nind > 1) { G.nind--; t->t = T_DED; return; }
    t->t = T_FIN;
}
static void avanza(void) { if (G.hay_sig) { G.t = G.sig; G.hay_sig = 0; } else lee_tok(&G.t); }
static struct tok *mira(void) { if (!G.hay_sig) { lee_tok(&G.sig); G.hay_sig = 1; } return &G.sig; }
static int es_op(const char *o) { return G.t.t == T_OP && igual(G.t.s, o); }
static int es_nom(const char *o) { return G.t.t == T_NOM && igual(G.t.s, o); }
static void espera_op(const char *o) { if (!es_op(o)) { char m[40]; m[0] = 0; cat(m, "falta '", sizeof m); cat(m, o, sizeof m); cat(m, "'", sizeof m); falla(m, G.t.t == T_NOM ? G.t.s : 0); return; } avanza(); }

/* ---------------------------------------------------------------- el codigo */
static void w16(uint32_t at, uint32_t v) { if (at + 1 < COD_MAX) { G.cod[at] = (uint8_t)(v >> 8); G.cod[at + 1] = (uint8_t)v; } }
static void w32(uint32_t at, uint32_t v) { w16(at, v >> 16); w16(at + 2, v & 0xFFFF); }
static uint32_t r32(uint32_t at) { return (uint32_t)G.cod[at] << 24 | (uint32_t)G.cod[at + 1] << 16 | (uint32_t)G.cod[at + 2] << 8 | G.cod[at + 3]; }
static void e16(uint32_t v) { if (G.ncod + 2 > COD_MAX) { falla("el juego es demasiado largo", 0); return; } w16(G.ncod, v); G.ncod += 2; }
static void e32(uint32_t v) { e16(v >> 16); e16(v & 0xFFFF); }
static void op(int o) { e16((uint32_t)o); }
static void reubica(uint32_t at, int tipo) { if (G.nreu >= REU_MAX) { falla("el juego es demasiado largo", 0); return; } G.reu[G.nreu] = at; G.reu_t[G.nreu++] = (uint8_t)tipo; }
static void k(int32_t v) { op(OP_K); e32((uint32_t)v); }
static uint32_t salto(int o) { op(o); uint32_t at = G.ncod; reubica(at, 0); e32(0); return at; }   /* hacia delante: se rellena con aqui() */
static void aqui(uint32_t at) { w32(at, G.ncod); }
static void salta_a(int o, uint32_t destino) { op(o); reubica(G.ncod, 0); e32(destino); }
static void sis(int n) { op(OP_SIS); e16((uint32_t)n); }

/* ---------------------------------------------------------------- simbolos */
static int busca(const char *n, int ambito)
{
    for (int i = G.ns - 1; i >= 0; i--) if (G.s[i].ambito == ambito && igual(G.s[i].n, n)) return i;
    return -1;
}
static int nuevo(const char *n, int tipo, int ambito)
{
    if (G.ns >= MAX_SIM) { falla("demasiados nombres", 0); return 0; }
    struct sim *s = &G.s[G.ns]; __builtin_memset(s, 0, sizeof *s);
    cpy(s->n, n, sizeof s->n); s->tipo = (uint8_t)tipo; s->ambito = (int16_t)ambito;
    if (tipo == S_VAR) { if (G.nvars >= MAX_VARS) falla("demasiadas variables", 0); s->val = G.nvars++; }
    return G.ns++;
}
static int var_oculta(void) { char n[16]; n[0] = 0; cat(n, "$", sizeof n); num(n, sizeof n, G.nvars); return nuevo(n, S_VAR, -2); }
/* un nombre que se lee: el de la funcion, el global, o -1 */
static int resuelve(const char *n)
{
    if (G.en_funcion) {
        int i = busca(n, G.ambito);
        if (i >= 0 && G.s[i].tipo != S_GLOBAL) return i;
    }
    return busca(n, -1);
}
/* un nombre al que se asigna (crea la variable si no estaba) */
static int destino(const char *n)
{
    if (G.en_funcion) {
        int i = busca(n, G.ambito);
        if (i >= 0) return G.s[i].tipo == S_GLOBAL ? (busca(n, -1) >= 0 ? busca(n, -1) : nuevo(n, S_VAR, -1)) : i;
        return nuevo(n, S_VAR, G.ambito);
    }
    int i = busca(n, -1);
    return i >= 0 ? i : nuevo(n, S_VAR, -1);
}
static int es_sis(const char *n) { for (int i = 0; SIS[i].n; i++) if (igual(SIS[i].n, n)) return i; return -1; }
static int es_cte(const char *n, int32_t *v) { for (int i = 0; CTE[i].n; i++) if (igual(CTE[i].n, n)) { *v = CTE[i].v; return 1; } return 0; }

/* ---------------------------------------------------------------- expresiones */
static void expr(void);
/* las constantes de lo que se hace al compilar (paleta, listas): numeros, signos y operaciones entre ellos */
static int32_t cte(void);
static int32_t cte_primario(void)
{
    if (G.t.t == T_NUM) { int32_t v = G.t.v; avanza(); return v; }
    if (es_op("-")) { avanza(); return -cte_primario(); }
    if (es_op("+")) { avanza(); return cte_primario(); }
    if (es_op("~")) { avanza(); return ~cte_primario(); }
    if (es_op("(")) { avanza(); int32_t v = cte(); espera_op(")"); return v; }
    if (G.t.t == T_NOM) {
        int32_t v; char n[48]; cpy(n, G.t.s, sizeof n);
        if (G.modulo[0] && igual(n, G.modulo) && mira()->t == T_OP && igual(mira()->s, ".")) { avanza(); avanza(); cpy(n, G.t.s, sizeof n); }
        if (es_cte(n, &v)) { avanza(); return v; }
        int i = busca(n, -1);
        if (i >= 0 && G.s[i].tipo == S_IMG) { avanza(); return G.s[i].val; }
    }
    falla("aqui hace falta un numero fijo", G.t.t == T_NOM ? G.t.s : 0); avanza(); return 0;
}
static int32_t cte(void)
{
    int32_t v = cte_primario();
    for (;;) {
        if (es_op("+")) { avanza(); v += cte_primario(); }
        else if (es_op("-")) { avanza(); v -= cte_primario(); }
        else if (es_op("*")) { avanza(); v *= cte_primario(); }
        else if (es_op("|")) { avanza(); v |= cte_primario(); }
        else if (es_op("<<")) { avanza(); v <<= cte_primario() & 31; }
        else return v;
    }
}
/* los argumentos de una llamada: cuantos se han puesto en la pila */
static int args(void)
{
    int n = 0;
    espera_op("(");
    while (!es_op(")") && !G.fallo && G.t.t != T_FIN && G.t.t != T_NL) {
        expr(); n++;
        if (es_op(",")) avanza(); else break;
    }
    espera_op(")");
    return n;
}
static void llamada(const char *n)
{
    int si = es_sis(n);
    if (si >= 0) {
        if (igual(n, "texto")) {                                     /* texto(x, y, "...") */
            espera_op("("); expr(); espera_op(","); expr(); espera_op(",");
            if (G.t.t != T_TXT) { falla("texto() lleva un texto entre comillas (para numeros, numero())", 0); return; }
            if (G.ntxt + G.t.ntxt + 2 > TXT_MAX) { falla("demasiado texto", 0); return; }
            uint32_t at = G.ntxt;
            for (uint32_t i = 0; i < G.t.ntxt; i++) { char c = G.t.txt[i]; if (c == '\\' && i + 1 < G.t.ntxt) c = G.t.txt[++i]; G.txt[G.ntxt++] = c; }
            G.txt[G.ntxt++] = 0;
            avanza();
            op(OP_K); reubica(G.ncod, 1); e32(at);
            espera_op(")"); sis(SIS[si].sis); return;
        }
        int a = args();
        if (a < SIS[si].amin || a > SIS[si].amax) { char m[80]; m[0] = 0; cat(m, n, sizeof m); cat(m, "() no lleva ese numero de datos", sizeof m); falla(m, 0); return; }
        while (a < SIS[si].amax) { k(0); a++; }                       /* lo que falta: 0 (la paleta, el mando 1...) */
        sis(SIS[si].sis); return;
    }
    if (igual(n, "len")) {
        espera_op("(");
        int i = G.t.t == T_NOM ? resuelve(G.t.s) : -1;
        if (i < 0 || G.s[i].tipo != S_LISTA) { falla("len() es para las listas", G.t.t == T_NOM ? G.t.s : 0); return; }
        avanza(); espera_op(")");
        op(OP_LARGO); e32((uint32_t)G.s[i].val); return;
    }
    if (igual(n, "int")) { espera_op("("); expr(); espera_op(")"); return; }
    if (igual(n, "imagen") || igual(n, "paleta") || igual(n, "titulo")) { char m[90]; m[0] = 0; cat(m, n, sizeof m); cat(m, "() va fuera de las funciones, en su propia linea", sizeof m); falla(m, 0); return; }
    if (igual(n, "print")) { falla("en la Mega Drive no hay print(): usa texto(x, y, \"...\") o numero(x, y, valor)", 0); return; }
    int i = busca(n, -1);
    if (i < 0) i = nuevo(n, S_FUNC, -1);                             /* una funcion que se define mas abajo */
    if (G.s[i].tipo != S_FUNC) { falla("eso no es una funcion", n); return; }
    int a = args();
    op(OP_LLAMA); uint32_t at = G.ncod; reubica(at, 0); e32(0);
    if (G.s[i].definida) { w32(at, (uint32_t)G.s[i].val); if (a != G.s[i].nparams) falla("la funcion no lleva ese numero de datos", n); }
    else if (G.npend < PEND_MAX) { G.pend[G.npend].pos = at; G.pend[G.npend].sim = i; G.pend[G.npend].args = a; G.pend[G.npend].linea = G.t.linea; G.npend++; }
    else falla("demasiadas llamadas", 0);
}
static void primario(void)
{
    if (G.fallo) return;
    if (G.t.t == T_NUM) { k(G.t.v); avanza(); return; }
    if (es_op("(")) { avanza(); expr(); espera_op(")"); return; }
    if (G.t.t == T_TXT) { falla("los textos solo pueden ir en texto()", 0); return; }
    if (G.t.t != T_NOM) { falla("aqui falta un valor", G.t.s[0] ? G.t.s : 0); return; }
    char n[48]; cpy(n, G.t.s, sizeof n); avanza();
    if (G.modulo[0] && igual(n, G.modulo) && es_op(".")) { avanza(); if (G.t.t != T_NOM) { falla("falta el nombre", 0); return; } cpy(n, G.t.s, sizeof n); avanza(); }
    if (es_op("(")) { llamada(n); return; }
    int32_t v;
    if (es_cte(n, &v)) { k(v); return; }
    int i = resuelve(n);
    if (i < 0) { falla("no conozco", n); return; }
    struct sim *s = &G.s[i];
    if (s->tipo == S_VAR) { op(OP_V); e16((uint32_t)s->val); return; }
    if (s->tipo == S_IMG) { k(s->val); return; }
    if (s->tipo == S_LISTA) {
        if (!es_op("[")) { falla("una lista se usa con [indice] o len()", n); return; }
        avanza(); expr(); espera_op("]");
        op(OP_LEE); e32((uint32_t)s->val); return;
    }
    falla("no se puede usar asi", n);
}
static void potencia(void)
{
    primario();
    if (es_op("**")) {
        avanza();
        if (G.t.t != T_NUM || G.t.v < 0 || G.t.v > 16) { falla("** solo con un exponente fijo de 0 a 16", 0); return; }
        int e = G.t.v; avanza();
        if (e == 0) { op(OP_SACA); k(1); return; }
        for (int i = 1; i < e; i++) op(OP_DUP);
        for (int i = 1; i < e; i++) op(OP_POR);
    }
}
static void unario(void)
{
    if (es_op("-")) { avanza(); unario(); op(OP_NEG); return; }
    if (es_op("+")) { avanza(); unario(); return; }
    if (es_op("~")) { avanza(); unario(); op(OP_INV); return; }
    potencia();
}
static void termino(void)
{
    unario();
    for (;;) {
        int o = es_op("*") ? OP_POR : es_op("//") || es_op("/") ? OP_DIV : es_op("%") ? OP_MOD : -1;
        if (o < 0 || G.fallo) return;
        avanza(); unario(); op(o);
    }
}
static void suma(void)
{
    termino();
    for (;;) {
        int o = es_op("+") ? OP_SUMA : es_op("-") ? OP_RESTA : -1;
        if (o < 0 || G.fallo) return;
        avanza(); termino(); op(o);
    }
}
static void desplaz(void) { suma(); for (;;) { int o = es_op("<<") ? OP_IZQ : es_op(">>") ? OP_DER : -1; if (o < 0 || G.fallo) return; avanza(); suma(); op(o); } }
static void bit_y(void) { desplaz(); while (es_op("&") && !G.fallo) { avanza(); desplaz(); op(OP_Y); } }
static void bit_xo(void) { bit_y(); while (es_op("^") && !G.fallo) { avanza(); bit_y(); op(OP_XO); } }
static void bit_o(void) { bit_xo(); while (es_op("|") && !G.fallo) { avanza(); bit_xo(); op(OP_O); } }
static int op_cmp(void)
{
    return es_op("==") ? OP_EQ : es_op("!=") ? OP_NE : es_op("<") ? OP_LT : es_op("<=") ? OP_LE : es_op(">") ? OP_GT : es_op(">=") ? OP_GE : -1;
}
static void compara(void)
{
    bit_o();
    int o = op_cmp();
    if (o < 0) return;
    avanza(); bit_o();
    int o2 = op_cmp();
    if (o2 < 0) { op(o); return; }
    /* a < b < c: (a < b) and (b < c), con b guardado */
    int t = var_oculta();
    op(OP_DUP); op(OP_PV); e16((uint32_t)G.s[t].val); op(o);
    uint32_t fuera[16]; int nf = 0;
    while (o2 >= 0 && !G.fallo) {
        op(OP_DUP); if (nf < 16) fuera[nf++] = salto(OP_SI0); op(OP_SACA);
        avanza(); op(OP_V); e16((uint32_t)G.s[t].val); bit_o();
        int o3 = op_cmp();
        if (o3 >= 0) { op(OP_DUP); op(OP_PV); e16((uint32_t)G.s[t].val); }
        op(o2); o2 = o3;
    }
    for (int i = 0; i < nf; i++) aqui(fuera[i]);
}
static void negacion(void) { if (es_nom("not")) { avanza(); negacion(); op(OP_NO); return; } compara(); }
static void conjuncion(void)
{
    negacion();
    while (es_nom("and") && !G.fallo) { avanza(); op(OP_DUP); uint32_t f = salto(OP_SI0); op(OP_SACA); negacion(); aqui(f); }
}
static void expr(void)
{
    conjuncion();
    while (es_nom("or") && !G.fallo) { avanza(); op(OP_DUP); uint32_t f = salto(OP_SINO0); op(OP_SACA); conjuncion(); aqui(f); }
}

/* ---------------------------------------------------------------- lo que se hace al compilar: imagen, paleta, listas, titulo */
static uint16_t a_md(int32_t rgb) { return (uint16_t)(((rgb >> 8) & 0xE) | (rgb & 0xE0) | ((rgb & 0xE) << 8)); }
static int32_t imagen_txt(const char *t, uint32_t n)
{
    /* las lineas, sin la sangria comun ni las vacias de los extremos */
    const char *L[256]; uint32_t LN[256]; int nl = 0;
    uint32_t i = 0;
    while (i <= n && nl < 256) { uint32_t j = i; while (j < n && t[j] != '\n') j++; L[nl] = t + i; LN[nl] = j - i; while (LN[nl] && (L[nl][LN[nl] - 1] == '\r' || L[nl][LN[nl] - 1] == ' ')) LN[nl]--; nl++; i = j + 1; }
    int a = 0, b = nl; while (a < b && !LN[a]) a++; while (b > a && !LN[b - 1]) b--;
    if (a >= b) { falla("la imagen esta vacia", 0); return 0; }
    uint32_t sang = 0xFFFF; for (int l = a; l < b; l++) { uint32_t s = 0; while (s < LN[l] && L[l][s] == ' ') s++; if (LN[l] && s < sang) sang = s; }
    int w = 0, h = b - a; for (int l = a; l < b; l++) if ((int)(LN[l] - (LN[l] > sang ? sang : LN[l])) > w) w = (int)(LN[l] - (LN[l] > sang ? sang : LN[l]));
    int cw = (w + 7) / 8, ch = (h + 7) / 8;
    if (cw > 64 || ch > 32) { falla("la imagen es demasiado grande (como mucho 512 x 256)", 0); return 0; }
    if (G.ncas + cw * ch > CAS_MAX) { falla("no caben mas imagenes (hay sitio para 1200 casillas de 8 x 8)", 0); return 0; }
    if (G.nimg >= IMG_MAX) { falla("demasiadas imagenes", 0); return 0; }
    int base = G.ncas;
    for (int cx = 0; cx < cw; cx++) for (int cy = 0; cy < ch; cy++) {       /* por columnas, como los sprites de la Mega Drive */
        uint8_t *c = G.cas[G.ncas++];
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
            int py = cy * 8 + y, px = cx * 8 + x, v = 0;
            if (py < h) { int l = a + py; uint32_t q = sang + (uint32_t)px; if (q < LN[l]) { char z = L[l][q];
                if (z >= '0' && z <= '9') v = z - '0'; else if (z >= 'a' && z <= 'f') v = z - 'a' + 10; else if (z >= 'A' && z <= 'F') v = z - 'A' + 10;
                else if (z == '.' || z == ' ') v = 0; else { char m[2] = { z, 0 }; falla("en las imagenes van . (nada) y 1-9 A-F (colores), no", m); return 0; } } }
            if (x & 1) c[y * 4 + x / 2] |= (uint8_t)v; else c[y * 4 + x / 2] = (uint8_t)(v << 4);
        }
    }
    G.img[G.nimg][0] = (uint16_t)base; G.img[G.nimg][1] = (uint16_t)cw; G.img[G.nimg][2] = (uint16_t)ch;
    return G.nimg++;
}
static void lista(int si)
{
    /* [a, b, c] o [v] * n, con valores fijos */
    uint32_t vals[1024]; uint32_t nv = 0;
    espera_op("[");
    while (!es_op("]") && !G.fallo) { int32_t v = cte(); if (nv < 1024) vals[nv++] = (uint32_t)v; if (es_op(",")) avanza(); else break; }
    espera_op("]");
    uint32_t n = nv;
    if (es_op("*")) {
        avanza(); int32_t r = cte();
        if (r < 0 || (uint64_t)nv * (uint64_t)r > 8192) { falla("la lista es demasiado larga (como mucho 8192)", 0); return; }
        n = nv * (uint32_t)r;
    }
    if (!n) { falla("la lista no puede estar vacia (pon [0] * cuantos)", 0); return; }
    uint32_t tam = 4 + 4 * n;
    if (G.lista_sig + tam > RAM_LISTAS_FIN) { falla("no caben mas listas en la memoria", 0); return; }
    if (G.nini + 2 + n + 1 > INI_MAX) { falla("demasiados valores en las listas", 0); return; }
    G.s[si].tipo = S_LISTA; G.s[si].val = (int32_t)G.lista_sig; G.s[si].len = (int32_t)n;
    G.ini[G.nini++] = G.lista_sig; G.ini[G.nini++] = n;
    for (uint32_t i = 0; i < n; i++) G.ini[G.nini++] = nv ? vals[i % nv] : 0;
    G.lista_sig += tam;
}

/* ---------------------------------------------------------------- sentencias */
static void bloque(void);
static void sentencia(void);
static void fin_linea(void) { if (G.t.t == T_NL) avanza(); else if (G.t.t != T_FIN && G.t.t != T_DED) falla("sobra algo al final de la linea", G.t.t == T_NOM || G.t.t == T_OP ? G.t.s : 0); }
static void asigna_a(int i, int como)                                /* el valor ya esta en la pila */
{
    struct sim *s = &G.s[i];
    if (s->tipo == S_FUNC || s->tipo == S_IMG) { falla("no se puede cambiar", s->n); return; }
    if (s->tipo == S_LISTA) { falla("una lista no se puede cambiar entera: cambia sus elementos (lista[i] = ...)", s->n); return; }
    (void)como;
    op(OP_PV); e16((uint32_t)s->val);
}
static int op_aum(const char *o)
{
    static const char *const A[] = { "+=", "-=", "*=", "//=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=", 0 };
    static const int O[] = { OP_SUMA, OP_RESTA, OP_POR, OP_DIV, OP_DIV, OP_MOD, OP_Y, OP_O, OP_XO, OP_IZQ, OP_DER };
    for (int i = 0; A[i]; i++) if (igual(o, A[i])) return O[i];
    return -1;
}
static void sent_nombre(void)
{
    char n[48]; cpy(n, G.t.s, sizeof n);
    struct tok *s2 = mira();
    /* lo que se hace al compilar */
    if (!G.en_funcion && igual(n, "paleta") && s2->t == T_OP && igual(s2->s, "(")) {
        avanza(); avanza(); int32_t p = cte(); espera_op(",");
        if (p < 0 || p > 3) { falla("hay 4 paletas: de la 0 a la 3", 0); return; }
        espera_op("["); int c = 0;
        while (!es_op("]") && !G.fallo) { int32_t v = cte(); if (c < 16) G.pal[p * 16 + c] = a_md(v); c++; if (es_op(",")) avanza(); else break; }
        espera_op("]"); espera_op(")");
        if (c != 16) { falla("una paleta lleva 16 colores (0xRGB)", 0); return; }
        fin_linea(); return;
    }
    if (!G.en_funcion && igual(n, "titulo") && s2->t == T_OP && igual(s2->s, "(")) {
        avanza(); avanza(); if (G.t.t != T_TXT) { falla("titulo(\"...\")", 0); return; }
        uint32_t k2 = 0; for (uint32_t i = 0; i < G.t.ntxt && k2 < 48; i++) { char c = G.t.txt[i]; if (c >= 'a' && c <= 'z') c = (char)(c - 32); if (c < 32 || c > 126) c = ' '; G.titulo[k2++] = c; }
        G.titulo[k2] = 0; avanza(); espera_op(")"); fin_linea(); return;
    }
    if (s2->t == T_OP && (igual(s2->s, "=") || op_aum(s2->s) >= 0)) {
        avanza(); char o[4]; cpy(o, G.t.s, sizeof o); avanza();
        if (igual(o, "=") && G.modulo[0] && es_nom(G.modulo) && mira()->t == T_OP && igual(mira()->s, ".")) { avanza(); avanza(); }   /* md.algo */
        if (igual(o, "=") && es_nom("imagen")) {                     /* NOMBRE = imagen("""...""") */
            if (G.en_funcion) { falla("imagen() va fuera de las funciones", 0); return; }
            avanza(); espera_op("(");
            if (G.t.t != T_TXT) { falla("imagen(\"\"\" ... \"\"\") lleva el dibujo entre comillas", 0); return; }
            int32_t v = imagen_txt(G.t.txt, G.t.ntxt); avanza(); espera_op(")");
            int i = busca(n, -1); if (i >= 0) { falla("ese nombre ya se usa", n); return; }
            i = nuevo(n, S_IMG, -1); G.s[i].val = v;
            fin_linea(); return;
        }
        if (igual(o, "=") && es_op("[")) {                           /* una lista */
            if (G.en_funcion) { falla("las listas se crean fuera de las funciones", n); return; }
            int i = busca(n, -1); if (i >= 0) { falla("ese nombre ya se usa", n); return; }
            i = nuevo(n, S_LISTA, -1); lista(i); fin_linea(); return;
        }
        int oa = op_aum(o);
        if (oa >= 0) { int i = resuelve(n); if (i < 0) { falla("no conozco", n); return; } if (G.s[i].tipo != S_VAR) { falla("no se puede cambiar", n); return; }
                       op(OP_V); e16((uint32_t)G.s[i].val); expr(); op(oa); asigna_a(i, 0); fin_linea(); return; }
        expr();
        int i = destino(n); asigna_a(i, 0); fin_linea(); return;
    }
    if (s2->t == T_OP && igual(s2->s, ",")) {                        /* a, b = x, y */
        char ns[8][48]; int nn = 0;
        while (G.t.t == T_NOM && nn < 8) { cpy(ns[nn++], G.t.s, sizeof ns[0]); avanza(); if (es_op(",")) avanza(); else break; }
        espera_op("=");
        int ne = 0; while (!G.fallo) { expr(); ne++; if (es_op(",")) avanza(); else break; }
        if (ne != nn) { falla("no hay tantos valores como nombres", 0); return; }
        for (int q = nn - 1; q >= 0; q--) { int i = destino(ns[q]); asigna_a(i, 0); }
        fin_linea(); return;
    }
    if (s2->t == T_OP && igual(s2->s, "[")) {                        /* lista[i] = v (o +=...) */
        int i = resuelve(n);
        if (i < 0 || G.s[i].tipo != S_LISTA) { falla("no es una lista", n); return; }
        avanza(); avanza(); expr(); espera_op("]");
        if (es_op("=")) { avanza(); expr(); op(OP_PON); e32((uint32_t)G.s[i].val); fin_linea(); return; }
        int oa = G.t.t == T_OP ? op_aum(G.t.s) : -1;
        if (oa < 0) { falla("falta '=' (lista[i] = valor)", 0); return; }
        avanza();
        int t = var_oculta();
        op(OP_PV); e16((uint32_t)G.s[t].val); op(OP_V); e16((uint32_t)G.s[t].val); op(OP_V); e16((uint32_t)G.s[t].val);
        op(OP_LEE); e32((uint32_t)G.s[i].val); expr(); op(oa); op(OP_PON); e32((uint32_t)G.s[i].val);
        fin_linea(); return;
    }
    /* una llamada (o una expresion): su resultado no se usa */
    expr(); op(OP_SACA); fin_linea();
}
static void sent_si(void)
{
    uint32_t fin[64]; int nf = 0;
    avanza(); expr(); espera_op(":");
    uint32_t sig = salto(OP_SI0);
    bloque();
    for (;;) {
        if (es_nom("elif")) {
            if (nf < 64) fin[nf++] = salto(OP_SALTA);
            aqui(sig); avanza(); expr(); espera_op(":"); sig = salto(OP_SI0); bloque(); continue;
        }
        if (es_nom("else")) {
            if (nf < 64) fin[nf++] = salto(OP_SALTA);
            aqui(sig); sig = 0xFFFFFFFFu; avanza(); espera_op(":"); bloque();
        }
        break;
    }
    if (sig != 0xFFFFFFFFu) aqui(sig);
    for (int i = 0; i < nf; i++) aqui(fin[i]);
}
static void bucle_abre(uint32_t cont) { if (G.nbucle >= 16) { falla("demasiados bucles uno dentro de otro", 0); return; } G.bucle[G.nbucle].n = 0; G.bucle[G.nbucle].cont = cont; G.nbucle++; }
static void bucle_cierra(void) { G.nbucle--; for (int i = 0; i < G.bucle[G.nbucle].n; i++) aqui(G.bucle[G.nbucle].pos[i]); }
static void sent_mientras(void)
{
    avanza();
    uint32_t ini = G.ncod;
    expr(); espera_op(":");
    uint32_t f = salto(OP_SI0);
    bucle_abre(ini); bloque();
    salta_a(OP_SALTA, ini);
    aqui(f); bucle_cierra();
}
static void sent_para(void)
{
    avanza();
    if (G.t.t != T_NOM) { falla("for <nombre> in ...", 0); return; }
    char n[48]; cpy(n, G.t.s, sizeof n); avanza();
    if (!es_nom("in")) { falla("falta 'in'", 0); return; }
    avanza();
    int v = destino(n);
    if (G.s[v].tipo != S_VAR) { falla("no se puede usar como contador", n); return; }
    if (es_nom("range")) {
        avanza(); espera_op("(");
        int fin = var_oculta(); int32_t paso = 1;
        expr();
        if (es_op(",")) { avanza(); op(OP_PV); e16((uint32_t)G.s[v].val); expr(); op(OP_PV); e16((uint32_t)G.s[fin].val);
                          if (es_op(",")) { avanza(); paso = cte(); if (!paso) { falla("el paso de range() no puede ser 0", 0); return; } } }
        else { op(OP_PV); e16((uint32_t)G.s[fin].val); k(0); op(OP_PV); e16((uint32_t)G.s[v].val); }
        espera_op(")"); espera_op(":");
        uint32_t ini = G.ncod;
        op(OP_V); e16((uint32_t)G.s[v].val); op(OP_V); e16((uint32_t)G.s[fin].val); op(paso > 0 ? OP_LT : OP_GT);
        uint32_t f = salto(OP_SI0);
        uint32_t cont_falsa = salto(OP_SALTA);                       /* el cuerpo; continue va al incremento (detras) */
        uint32_t incr = G.ncod;
        op(OP_V); e16((uint32_t)G.s[v].val); k(paso); op(OP_SUMA); op(OP_PV); e16((uint32_t)G.s[v].val);
        salta_a(OP_SALTA, ini);
        aqui(cont_falsa);
        bucle_abre(incr); bloque();
        salta_a(OP_SALTA, incr);
        aqui(f); bucle_cierra();
        return;
    }
    if (G.t.t == T_NOM) {                                            /* for v in lista */
        int l = resuelve(G.t.s);
        if (l < 0 || G.s[l].tipo != S_LISTA) { falla("for ... in range(...) o in una lista", G.t.s); return; }
        avanza(); espera_op(":");
        int idx = var_oculta();
        k(0); op(OP_PV); e16((uint32_t)G.s[idx].val);
        uint32_t ini = G.ncod;
        op(OP_V); e16((uint32_t)G.s[idx].val); op(OP_LARGO); e32((uint32_t)G.s[l].val); op(OP_LT);
        uint32_t f = salto(OP_SI0);
        op(OP_V); e16((uint32_t)G.s[idx].val); op(OP_LEE); e32((uint32_t)G.s[l].val); op(OP_PV); e16((uint32_t)G.s[v].val);
        uint32_t cuerpo = salto(OP_SALTA);
        uint32_t incr = G.ncod;
        op(OP_V); e16((uint32_t)G.s[idx].val); k(1); op(OP_SUMA); op(OP_PV); e16((uint32_t)G.s[idx].val);
        salta_a(OP_SALTA, ini);
        aqui(cuerpo);
        bucle_abre(incr); bloque();
        salta_a(OP_SALTA, incr);
        aqui(f); bucle_cierra();
        return;
    }
    falla("for ... in range(...) o in una lista", 0);
}
static void sent_def(void)
{
    if (G.en_funcion) { falla("las funciones van fuera de otras funciones", 0); return; }
    avanza();
    if (G.t.t != T_NOM) { falla("def <nombre>(...):", 0); return; }
    char n[48]; cpy(n, G.t.s, sizeof n); avanza();
    if (es_sis(n) >= 0 || igual(n, "len") || igual(n, "imagen") || igual(n, "paleta")) { falla("ese nombre ya es del modulo megadrive", n); return; }
    int i = busca(n, -1);
    if (i >= 0 && (G.s[i].tipo != S_FUNC || G.s[i].definida)) { falla("ese nombre ya se usa", n); return; }
    if (i < 0) i = nuevo(n, S_FUNC, -1);
    uint32_t salta_def = salto(OP_SALTA);                           /* lo de arriba sigue por detras de la funcion */
    G.s[i].val = (int32_t)G.ncod; G.s[i].definida = 1;
    G.en_funcion = 1; G.ambito = ++G.nfun;
    espera_op("(");
    int np = 0; int16_t ps[8];
    while (G.t.t == T_NOM && !G.fallo) {
        if (np >= 8) { falla("como mucho 8 datos por funcion", 0); break; }
        int p = nuevo(G.t.s, S_VAR, G.ambito); ps[np++] = (int16_t)p; avanza();
        if (es_op(",")) avanza(); else break;
    }
    espera_op(")"); espera_op(":");
    G.s[i].nparams = (int8_t)np;
    for (int q = np - 1; q >= 0; q--) { op(OP_PV); e16((uint32_t)G.s[ps[q]].val); }   /* los datos, de la pila a sus variables */
    bloque();
    k(0); op(OP_VUELVE);
    G.en_funcion = 0; G.ambito = -1;
    aqui(salta_def);
}
static void sentencia(void)
{
    if (G.fallo) return;
    if (G.t.t == T_NL) { avanza(); return; }
    if (G.t.t == T_NOM) {
        if (es_nom("if")) { sent_si(); return; }
        if (es_nom("while")) { sent_mientras(); return; }
        if (es_nom("for")) { sent_para(); return; }
        if (es_nom("def")) { sent_def(); return; }
        if (es_nom("pass")) { avanza(); fin_linea(); return; }
        if (es_nom("break") || es_nom("continue")) {
            int br = es_nom("break"); avanza();
            if (!G.nbucle) { falla(br ? "break fuera de un bucle" : "continue fuera de un bucle", 0); return; }
            if (br) { int b = G.nbucle - 1; if (G.bucle[b].n < 64) G.bucle[b].pos[G.bucle[b].n++] = salto(OP_SALTA); }
            else salta_a(OP_SALTA, G.bucle[G.nbucle - 1].cont);
            fin_linea(); return;
        }
        if (es_nom("return")) {
            if (!G.en_funcion) { falla("return fuera de una funcion", 0); return; }
            avanza();
            if (G.t.t == T_NL || G.t.t == T_DED || G.t.t == T_FIN) k(0); else expr();
            op(OP_VUELVE); fin_linea(); return;
        }
        if (es_nom("global")) {
            avanza();
            while (G.t.t == T_NOM) { if (G.en_funcion) nuevo(G.t.s, S_GLOBAL, G.ambito); avanza(); if (es_op(",")) avanza(); else break; }
            fin_linea(); return;
        }
        if (es_nom("import") || es_nom("from")) {                    /* import megadrive [as md] / from megadrive import * */
            int de = es_nom("from"); avanza();
            if (!es_nom("megadrive")) { falla("solo se puede importar megadrive", G.t.s); return; }
            avanza();
            if (de) { if (!es_nom("import")) { falla("from megadrive import *", 0); return; } avanza(); while (G.t.t != T_NL && G.t.t != T_FIN) avanza(); }
            else { cpy(G.modulo, "megadrive", sizeof G.modulo); if (es_nom("as")) { avanza(); cpy(G.modulo, G.t.s, sizeof G.modulo); avanza(); } }
            fin_linea(); return;
        }
        if (es_nom("class") || es_nom("lambda") || es_nom("try") || es_nom("with") || es_nom("yield")) { falla("eso no esta en el Python de la Mega Drive", G.t.s); return; }
        sent_nombre(); return;
    }
    expr(); op(OP_SACA); fin_linea();
}
static void bloque(void)
{
    if (G.t.t != T_NL) { sentencia(); return; }                      /* if x: una cosa (en la misma linea) */
    avanza();
    if (G.t.t != T_IND) { falla("aqui va un bloque con sangria", 0); return; }
    avanza();
    while (G.t.t != T_DED && G.t.t != T_FIN && !G.fallo) sentencia();
    if (G.t.t == T_DED) avanza();
}

/* ---------------------------------------------------------------- la ROM */
static void p16(uint8_t *r, uint32_t at, uint32_t v) { r[at] = (uint8_t)(v >> 8); r[at + 1] = (uint8_t)v; }
static void p32(uint8_t *r, uint32_t at, uint32_t v) { p16(r, at, v >> 16); p16(r, at + 2, v); }
int mdpy_es_juego(const char *ruta, const uint8_t *cab, uint32_t n)
{
    uint32_t l = sl(ruta);
    if (l < 3 || ruta[l - 3] != '.' || (ruta[l - 2] | 32) != 'p' || (ruta[l - 1] | 32) != 'y') return 0;
    static const char M[] = "megadrive";
    for (uint32_t i = 0; i + 9 <= n; i++) { uint32_t j = 0; while (j < 9 && cab[i + j] == (uint8_t)M[j]) j++; if (j == 9) return 1; }
    return 0;
}
const char *mdpy_ultimo_error(void) { return g_ultimo; }
int mdpy_compila(const char *src, uint32_t n, const char *nombre, uint8_t *rom, uint32_t cap, uint32_t *tam, struct mdpy_error *err)
{
    __builtin_memset(&G, 0, sizeof G);
    G.err = err; err->linea = 0; err->msg[0] = 0; g_ultimo[0] = 0;
    G.src = src; G.n = n > MDPY_FUENTE_MAX ? MDPY_FUENTE_MAX : n; G.linea = 1; G.nind = 1; G.ind[0] = 0; G.ini_linea = 1;
    G.lista_sig = RAM_LISTAS; G.ambito = -1;
    for (int p = 0; p < 4; p++) for (int c = 0; c < 16; c++) G.pal[p * 16 + c] = a_md(PAL_DEF[c]);
    { uint32_t k2 = 0; const char *b = nombre ? nombre : "JUEGO"; for (const char *q = b; *q; q++) if (*q == '/') b = q + 1;
      for (; b[k2] && b[k2] != '.' && k2 < 48; k2++) { char c = b[k2]; if (c >= 'a' && c <= 'z') c = (char)(c - 32); if (c < 32 || c > 126) c = ' '; G.titulo[k2] = c; } G.titulo[k2] = 0; }
    if (n > MDPY_FUENTE_MAX) { G.fallo = 1; err->linea = 1; cpy(err->msg, "el archivo es demasiado grande", sizeof err->msg); }
    avanza();
    while (G.t.t != T_FIN && !G.fallo) {
        if (G.t.t == T_IND) { falla("esta linea tiene sangria y no deberia", 0); break; }
        if (G.t.t == T_DED) { avanza(); continue; }
        sentencia();
    }
    op(OP_FIN);
    for (int i = 0; i < G.npend && !G.fallo; i++) {                   /* las llamadas a funciones definidas mas abajo */
        struct sim *s = &G.s[G.pend[i].sim];
        if (!s->definida) { G.t.linea = G.pend[i].linea; falla("no conozco la funcion", s->n); break; }
        if (s->nparams != G.pend[i].args) { G.t.linea = G.pend[i].linea; falla("la funcion no lleva ese numero de datos", s->n); break; }
        w32(G.pend[i].pos, (uint32_t)s->val);
    }
    if (G.fallo) { cpy(g_ultimo, "linea ", sizeof g_ultimo); num(g_ultimo, sizeof g_ultimo, err->linea); cat(g_ultimo, ": ", sizeof g_ultimo); cat(g_ultimo, err->msg, sizeof g_ultimo); return -1; }
    /* la ROM: el motor, la descripcion en 0x8000 y detras los datos */
    uint32_t at = 0x8000 + 64;
    uint32_t a_pal = at; at += 128;
    uint32_t a_letra = at; at += 96 * 8;
    uint32_t a_img = at; at += (uint32_t)G.nimg * 6; at = (at + 3) & ~3u;
    uint32_t a_cas = at; at += (uint32_t)G.ncas * 32;
    uint32_t a_ini = at; at += (G.nini + 1) * 4;
    uint32_t a_txt = at; at += G.ntxt; at = (at + 3) & ~3u;
    uint32_t a_cod = at; at += G.ncod;
    uint32_t total = (at + 0xFFFF) & ~0xFFFFu;                          /* en trozos de 64 KB */
    if (total > cap || total > MDPY_ROM_MAX) { err->linea = 1; cpy(err->msg, "el juego no cabe en la ROM", sizeof err->msg); cpy(g_ultimo, err->msg, sizeof g_ultimo); return -1; }
    __builtin_memset(rom, 0, total);
    for (uint32_t i = 0; i < MDPY_MOTOR_TAM; i++) rom[i] = MDPY_MOTOR[i];
    rom[0x8000] = 'M'; rom[0x8001] = 'D'; rom[0x8002] = 'P'; rom[0x8003] = 'Y';
    p32(rom, 0x8004, 1); p32(rom, 0x8008, a_pal); p32(rom, 0x800C, a_letra); p32(rom, 0x8010, a_cas); p32(rom, 0x8014, (uint32_t)G.ncas);
    p32(rom, 0x8018, a_cod); p32(rom, 0x801C, (uint32_t)G.nvars); p32(rom, 0x8024, a_ini); p32(rom, 0x8028, a_img); p32(rom, 0x802C, (uint32_t)G.nimg);
    for (int i = 0; i < 64; i++) p16(rom, a_pal + (uint32_t)i * 2, G.pal[i]);
    for (int i = 0; i < 96; i++) for (int j = 0; j < 8; j++) rom[a_letra + (uint32_t)i * 8 + (uint32_t)j] = font_glyph_classic[i][j];
    for (int i = 0; i < G.nimg; i++) { p16(rom, a_img + (uint32_t)i * 6, G.img[i][0]); p16(rom, a_img + (uint32_t)i * 6 + 2, G.img[i][1]); p16(rom, a_img + (uint32_t)i * 6 + 4, G.img[i][2]); }
    for (int i = 0; i < G.ncas; i++) for (int j = 0; j < 32; j++) rom[a_cas + (uint32_t)i * 32 + (uint32_t)j] = G.cas[i][j];
    for (uint32_t i = 0; i < G.nini; i++) p32(rom, a_ini + i * 4, G.ini[i]);
    p32(rom, a_ini + G.nini * 4, 0);
    for (uint32_t i = 0; i < G.ntxt; i++) rom[a_txt + i] = (uint8_t)G.txt[i];
    for (int i = 0; i < G.nreu; i++) w32(G.reu[i], r32(G.reu[i]) + (G.reu_t[i] ? a_txt : a_cod));
    for (uint32_t i = 0; i < G.ncod; i++) rom[a_cod + i] = G.cod[i];
    /* la cabecera: el titulo, el final de la ROM y la suma */
    for (int i = 0; i < 48; i++) { char c = i < (int)sl(G.titulo) ? G.titulo[i] : ' '; rom[0x120 + i] = (uint8_t)c; rom[0x150 + i] = (uint8_t)c; }
    p32(rom, 0x1A4, total - 1);
    uint16_t suma = 0; for (uint32_t i = 0x200; i + 1 < total; i += 2) suma = (uint16_t)(suma + ((uint32_t)rom[i] << 8 | rom[i + 1]));
    p16(rom, 0x18E, suma);
    *tam = total;
    return 0;
}
