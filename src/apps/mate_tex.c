/* SOMA_464_PROBLEMAS: ver mate_tex.h */
#include <stdint.h>
#include "mate_tex.h"
#include "mem.h"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static int letra(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static int cifra(int c) { return c >= '0' && c <= '9'; }
static int igual(const char *a, uint32_t n, const char *b) { uint32_t i = 0; for (; i < n; i++) if (a[i] != b[i]) return 0; return b[n] == 0; }

struct out { char *o; uint32_t cap, k; int lleno; };
static void put(struct out *w, const char *s) { while (s && *s) { if (w->k + 1 < w->cap) w->o[w->k++] = *s; else w->lleno = 1; s++; } if (w->cap) w->o[w->k < w->cap ? w->k : w->cap - 1] = 0; }
static void putn(struct out *w, const char *s, uint32_t n) { for (uint32_t i = 0; i < n && s[i]; i++) { if (w->k + 1 < w->cap) w->o[w->k++] = s[i]; else w->lleno = 1; } if (w->cap) w->o[w->k < w->cap ? w->k : w->cap - 1] = 0; }

/* ---------------------------------------------------------------- arbol */
enum { N_NUM = 1, N_VAR, N_FUN, N_SUMA, N_RESTA, N_PROD, N_DIV, N_POT, N_NEG, N_FACT, N_PRIMA, N_PORC, N_REL, N_LISTA, N_ASIG, N_MOD, N_SUST };
#define NMAX 600
#define AMAX 1200
struct nodo { uint8_t t; uint8_t imp; uint16_t na; int a0; const char *s; uint32_t n; char rel[4]; };   /* imp: producto implicito (2x) */
struct st {
    struct nodo N[NMAX]; int nn;
    int arg[AMAX]; int narg;
    const char *p, *fin; int prof; int mal;
    mt_tex_sust_fn sust; void *u;
    const char *pool[24]; int npool;              /* los textos de las sustituciones (se leen aparte) */
};
static int nuevo(struct st *S, int t) { if (S->nn >= NMAX) { S->mal = 1; return -1; } struct nodo *x = &S->N[S->nn]; x->t = (uint8_t)t; x->imp = 0; x->na = 0; x->a0 = S->narg; x->s = 0; x->n = 0; x->rel[0] = 0; return S->nn++; }
static int hijo(struct st *S, int i, int k) { return S->arg[S->N[i].a0 + k]; }
static void sp(struct st *S) { while (S->p < S->fin && (*S->p == ' ' || *S->p == '\t' || *S->p == '\n' || *S->p == '\r')) S->p++; }
static int mira(struct st *S) { sp(S); return S->p < S->fin ? (unsigned char)*S->p : 0; }

static int expr(struct st *S);
/* nodos con varios hijos: se apilan en arg[] al final (por eso se copian al cerrar) */
static int cierra(struct st *S, int t, const int *h, int n)
{
    int i = nuevo(S, t); if (i < 0) return -1;
    if (S->narg + n > AMAX) { S->mal = 1; return -1; }
    S->N[i].a0 = S->narg; S->N[i].na = (uint16_t)n;
    for (int k = 0; k < n; k++) S->arg[S->narg++] = h[k];
    return i;
}
static int lista_args(struct st *S, int *h, int max, char fin)   /* tras '(' o '[': a, b; c ... hasta fin */
{
    int n = 0;
    if (mira(S) == fin) { S->p++; return 0; }
    for (;;) {
        int e = expr(S); if (e < 0) return -1;
        if (n < max) h[n++] = e; else { S->mal = 1; return -1; }
        int c = mira(S);
        if (c == ',' || c == ';') { S->p++; continue; }
        if (c == fin) { S->p++; return n; }
        S->mal = 1; return -1;
    }
}
static int primario(struct st *S)
{
    int c = mira(S);
    if (!c) { S->mal = 1; return -1; }
    if (S->prof > 60) { S->mal = 1; return -1; }
    if (cifra(c) || (c == '.' && S->p + 1 < S->fin && cifra(S->p[1]))) {
        const char *a = S->p;
        while (S->p < S->fin && (cifra(*S->p) || *S->p == '.')) S->p++;
        /* exponente: 1.6e-19 (pero 2e o 2e*x es 2 por e) */
        if (S->p < S->fin && (*S->p == 'e' || *S->p == 'E')) {
            const char *q = S->p + 1; if (q < S->fin && (*q == '-' || *q == '+')) q++;
            if (q < S->fin && cifra(*q)) { while (q < S->fin && cifra(*q)) q++; if (!(q < S->fin && letra((unsigned char)*q))) S->p = q; }
        }
        int i = nuevo(S, N_NUM); if (i < 0) return -1; S->N[i].s = a; S->N[i].n = (uint32_t)(S->p - a); return i;
    }
    if (letra(c)) {
        const char *a = S->p;
        while (S->p < S->fin && (letra((unsigned char)*S->p) || cifra(*S->p))) S->p++;
        uint32_t n = (uint32_t)(S->p - a);
        if (mira(S) == '(') {                                   /* funcion */
            S->p++; S->prof++;
            int h[16]; int k = lista_args(S, h, 16, ')');
            S->prof--;
            if (k < 0) return -1;
            int i = cierra(S, N_FUN, h, k); if (i < 0) return -1; S->N[i].s = a; S->N[i].n = n; return i;
        }
        if (S->sust && S->npool < 24) {                        /* sustituir el nombre por su valor */
            char nom[40]; uint32_t m = n < 39 ? n : 39; for (uint32_t j = 0; j < m; j++) nom[j] = a[j]; nom[m] = 0;
            const char *v = S->sust(nom, S->u);
            if (v && v[0]) {
                const char *gp = S->p, *gf = S->fin;
                S->p = v; S->fin = v + sl(v); S->prof++;
                int e = expr(S);
                int bien = e >= 0 && mira(S) == 0;
                S->prof--; S->p = gp; S->fin = gf;
                if (bien) { int i = cierra(S, N_SUST, &e, 1); return i; }
                S->mal = 0;                                    /* no se entiende el valor: se deja el nombre */
            }
        }
        int i = nuevo(S, N_VAR); if (i < 0) return -1; S->N[i].s = a; S->N[i].n = n; return i;
    }
    if (c == '(') {
        S->p++; S->prof++;
        int e = expr(S);
        S->prof--;
        if (e < 0) return -1;
        if (mira(S) != ')') { S->mal = 1; return -1; }
        S->p++;
        return e;
    }
    if (c == '[') {
        S->p++; S->prof++;
        int h[32]; int k = lista_args(S, h, 32, ']');
        S->prof--;
        if (k < 0) return -1;
        return cierra(S, N_LISTA, h, k);
    }
    S->mal = 1; return -1;
}
static int postfijo(struct st *S)
{
    int e = primario(S);
    while (e >= 0) {
        int c = mira(S);
        if (c == '!') { if (S->p + 1 < S->fin && S->p[1] == '=') break; S->p++; e = cierra(S, N_FACT, &e, 1); continue; }
        if (c == '\'') { S->p++; e = cierra(S, N_PRIMA, &e, 1); continue; }
        if (c == '%') { S->p++; e = cierra(S, N_PORC, &e, 1); continue; }
        break;
    }
    return e;
}
static int unario(struct st *S);
static int potencia(struct st *S)
{
    int b = postfijo(S); if (b < 0) return -1;
    if (mira(S) == '^') {
        S->p++; S->prof++;
        int e = unario(S);
        S->prof--;
        if (e < 0) return -1;
        int h[2] = { b, e }; return cierra(S, N_POT, h, 2);
    }
    if (mira(S) == '*' && S->p + 1 < S->fin && S->p[1] == '*') {          /* 2**3 */
        S->p += 2; S->prof++;
        int e = unario(S);
        S->prof--;
        if (e < 0) return -1;
        int h[2] = { b, e }; return cierra(S, N_POT, h, 2);
    }
    return b;
}
static int unario(struct st *S)
{
    int c = mira(S);
    if (c == '-') { S->p++; S->prof++; int e = unario(S); S->prof--; if (e < 0) return -1; return cierra(S, N_NEG, &e, 1); }
    if (c == '+') { S->p++; return unario(S); }
    return potencia(S);
}
static int es_mod(struct st *S) { sp(S); return S->fin - S->p >= 4 && S->p[0] == 'm' && S->p[1] == 'o' && S->p[2] == 'd' && S->p[3] == ' '; }
static int termino(struct st *S)
{
    int a = unario(S); if (a < 0) return -1;
    for (;;) {
        int c = mira(S);
        if (c == '*' && !(S->p + 1 < S->fin && S->p[1] == '*')) { S->p++; int b = unario(S); if (b < 0) return -1; int h[2] = { a, b }; a = cierra(S, N_PROD, h, 2); continue; }
        if (c == '/') { S->p++; int b = unario(S); if (b < 0) return -1; int h[2] = { a, b }; a = cierra(S, N_DIV, h, 2); continue; }
        if (es_mod(S)) { S->p += 3; int b = unario(S); if (b < 0) return -1; int h[2] = { a, b }; a = cierra(S, N_MOD, h, 2); continue; }
        if (c && (letra(c) || cifra(c) || c == '(')) {                     /* producto implicito: 2x, 2(x+1), x y */
            int b = potencia(S); if (b < 0) return -1; int h[2] = { a, b }; a = cierra(S, N_PROD, h, 2); if (a >= 0) S->N[a].imp = 1; continue;
        }
        return a;
    }
}
static int suma(struct st *S)
{
    int a = termino(S); if (a < 0) return -1;
    for (;;) {
        int c = mira(S);
        if (c == '+') { S->p++; int b = termino(S); if (b < 0) return -1; int h[2] = { a, b }; a = cierra(S, N_SUMA, h, 2); continue; }
        if (c == '-') { S->p++; int b = termino(S); if (b < 0) return -1; int h[2] = { a, b }; a = cierra(S, N_RESTA, h, 2); continue; }
        return a;
    }
}
static int expr(struct st *S)
{
    if (S->prof > 60) { S->mal = 1; return -1; }
    S->prof++;
    int a = suma(S);
    if (a >= 0) {
        int c = mira(S);
        char r[4] = { 0, 0, 0, 0 };
        if (c == ':' && S->p + 1 < S->fin && S->p[1] == '=') { S->p += 2; int b = suma(S); S->prof--; if (b < 0) return -1; int h[2] = { a, b }; return cierra(S, N_ASIG, h, 2); }
        if (c == '=' || c == '<' || c == '>' || (c == '!' && S->p + 1 < S->fin && S->p[1] == '=')) {
            r[0] = (char)c; S->p++;
            if (S->p < S->fin && (*S->p == '=' || *S->p == '>') && c != '=') { r[1] = *S->p; S->p++; }
            else if (c == '=' && S->p < S->fin && *S->p == '=') S->p++;
            int b = suma(S); if (b < 0) { S->prof--; return -1; }
            int h[2] = { a, b }; int i = cierra(S, N_REL, h, 2); if (i >= 0) { S->N[i].rel[0] = r[0]; S->N[i].rel[1] = r[1]; }
            S->prof--;
            return i;
        }
    }
    S->prof--;
    return a;
}

/* ---------------------------------------------------------------- escribir */
static const char *const GRIEGAS[] = { "alpha", "beta", "gamma", "delta", "epsilon", "varepsilon", "zeta", "eta", "theta", "vartheta", "iota", "kappa",
    "lambda", "mu", "nu", "xi", "rho", "sigma", "tau", "upsilon", "phi", "varphi", "chi", "psi", "omega", "Gamma", "Delta", "Theta", "Lambda", "Xi",
    "Sigma", "Phi", "Psi", "Omega", 0 };
static int griega(const char *s, uint32_t n) { for (int i = 0; GRIEGAS[i]; i++) if (igual(s, n, GRIEGAS[i])) return i; return -1; }
static void nombre(struct out *w, const char *s, uint32_t n)
{
    if (igual(s, n, "pi")) { put(w, "\\pi"); return; }
    if (igual(s, n, "inf") || igual(s, n, "infinito") || igual(s, n, "oo")) { put(w, "\\infty"); return; }
    if (igual(s, n, "e") || igual(s, n, "i")) { putn(w, s, n); return; }
    /* base_resto */
    uint32_t us = n; for (uint32_t k = 0; k < n; k++) if (s[k] == '_') { us = k; break; }
    uint32_t base = us;
    const char *sub = 0; uint32_t nsub = 0;
    if (us < n) { sub = s + us + 1; nsub = n - us - 1; }
    else {
        /* cifras al final: v0, x12, theta1 */
        uint32_t k = n; while (k > 0 && cifra(s[k - 1])) k--;
        if (k > 0 && k < n) { base = k; sub = s + k; nsub = n - k; }
        else if (n == 2 && griega(s, n) < 0) { base = 1; sub = s + 1; nsub = 1; }   /* vf, Ep, Fn */
    }
    int g = griega(s, base);
    if (g >= 0) { put(w, "\\"); put(w, GRIEGAS[g]); }
    else if (base == 1) putn(w, s, 1);
    else { put(w, "\\mathrm{"); putn(w, s, base); put(w, "}"); }
    if (sub && nsub) {
        put(w, "_{");
        int gs = griega(sub, nsub);
        if (gs >= 0) { put(w, "\\"); put(w, GRIEGAS[gs]); }
        else if (nsub > 1 && !cifra(sub[0])) { put(w, "\\mathrm{"); putn(w, sub, nsub); put(w, "}"); }
        else putn(w, sub, nsub);
        put(w, "}");
    }
}
void mt_tex_nombre(const char *nom, char *o, uint32_t cap) { struct out w = { o, cap, 0, 0 }; if (cap) o[0] = 0; nombre(&w, nom, sl(nom)); }
static void numero(struct out *w, const char *s, uint32_t n)
{
    uint32_t e = n; for (uint32_t k = 0; k < n; k++) if (s[k] == 'e' || s[k] == 'E') { e = k; break; }
    uint32_t a = 0;
    if (a < e && s[a] == '-') { put(w, "-"); a++; }
    /* mantisa con coma decimal (y sin ceros de mas a la derecha) */
    uint32_t fin = e;
    int punto = 0; for (uint32_t k = a; k < e; k++) if (s[k] == '.') punto = 1;
    if (punto) { while (fin > a && s[fin - 1] == '0') fin--; if (fin > a && s[fin - 1] == '.') fin--; }
    if (fin == a) put(w, "0");
    int ent = 0;
    for (uint32_t k = a; k < fin; k++) {
        if (s[k] == '.') { put(w, "{,}"); ent = -1; continue; }
        /* miles con espacio fino: 12\,345 (solo en la parte entera y si tiene mas de 4 cifras) */
        if (ent >= 0) {
            uint32_t q = k; while (q < fin && s[q] != '.') q++;
            uint32_t quedan = q - k;
            uint32_t total = 0; for (uint32_t z = a; z < fin && s[z] != '.'; z++) total++;
            if (total > 4 && ent > 0 && quedan % 3 == 0) put(w, "\\,");
            ent++;
        }
        char c[2] = { s[k], 0 }; put(w, c);
    }
    if (e < n) {
        uint32_t k = e + 1; int neg = 0;
        if (k < n && (s[k] == '-' || s[k] == '+')) { neg = s[k] == '-'; k++; }
        while (k + 1 < n && s[k] == '0') k++;
        put(w, "\\cdot 10^{"); if (neg) put(w, "-"); putn(w, s + k, n - k); put(w, "}");
    }
}
void mt_tex_numero(const char *num, char *o, uint32_t cap) { struct out w = { o, cap, 0, 0 }; if (cap) o[0] = 0; numero(&w, num, sl(num)); }
void mt_tex_texto(const char *s, char *o, uint32_t cap)
{
    struct out w = { o, cap, 0, 0 }; if (cap) o[0] = 0;
    for (; s && *s; s++) {
        char c = *s;
        if (c == '#' || c == '$' || c == '%' || c == '&' || c == '_' || c == '{' || c == '}') { char b[3] = { '\\', c, 0 }; put(&w, b); }
        else if (c == '~') put(&w, "\\textasciitilde{}");
        else if (c == '^') put(&w, "\\textasciicircum{}");
        else if (c == '\\') put(&w, "\\textbackslash{}");
        else { char b[2] = { c, 0 }; put(&w, b); }
    }
}

/* prioridad de un nodo (para los parentesis) */
enum { P_REL = 0, P_SUMA = 1, P_PROD = 2, P_NEG = 3, P_POT = 4, P_ATOMO = 5 };
static int prio(struct st *S, int i)
{
    const struct nodo *x = &S->N[i];
    switch (x->t) {
    case N_SUST: return prio(S, hijo(S, i, 0));
    case N_REL: case N_ASIG: return P_REL;
    case N_SUMA: case N_RESTA: return P_SUMA;
    case N_PROD: case N_MOD: return P_PROD;
    case N_DIV: return P_POT;                              /* \frac{}{} es un bloque */
    case N_NEG: return P_NEG;
    case N_POT: return P_POT;
    case N_NUM: { for (uint32_t k = 0; k < x->n; k++) if (x->s[k] == 'e' || x->s[k] == 'E') return P_PROD; return P_ATOMO; }
    default: return P_ATOMO;
    }
}
static int neg_num(struct st *S, int i) { while (S->N[i].t == N_SUST) i = hijo(S, i, 0); return S->N[i].t == N_NEG || (S->N[i].t == N_NUM && S->N[i].n && S->N[i].s[0] == '-'); }
static void tex(struct st *S, struct out *w, int i);
static void entre(struct st *S, struct out *w, int i, int si)      /* con \left( \right) si hace falta */
{
    if (si) { put(w, "\\left("); tex(S, w, i); put(w, "\\right)"); }
    else tex(S, w, i);
}
/* empieza por una cifra (para decidir si el producto lleva \cdot) */
static int empieza_cifra(struct st *S, int i)
{
    for (;;) {
        const struct nodo *x = &S->N[i];
        if (x->t == N_NUM) return 1;
        if (x->t == N_SUST) return 1;                          /* un valor sustituido: siempre con punto */
        if (x->t == N_PROD || x->t == N_POT || x->t == N_FACT || x->t == N_PORC || x->t == N_PRIMA) { i = hijo(S, i, 0); continue; }
        return 0;
    }
}
static int es_fun(struct st *S, int i, const char *nom) { const struct nodo *x = &S->N[i]; return x->t == N_FUN && igual(x->s, x->n, nom); }
static void fun(struct st *S, struct out *w, int i)
{
    const struct nodo *x = &S->N[i];
    int na = x->na;
    #define A(k) hijo(S, i, k)
    static const char *const TRIG[][2] = { { "sin", "\\sin" }, { "sen", "\\sin" }, { "cos", "\\cos" }, { "tan", "\\tan" }, { "tg", "\\tan" }, { "asin", "\\arcsin" },
        { "acos", "\\arccos" }, { "atan", "\\arctan" }, { "arcsin", "\\arcsin" }, { "arccos", "\\arccos" }, { "arctan", "\\arctan" }, { "sinh", "\\sinh" },
        { "cosh", "\\cosh" }, { "tanh", "\\tanh" }, { "sec", "\\sec" }, { "csc", "\\csc" }, { "cot", "\\cot" }, { "ln", "\\ln" }, { "max", "\\max" },
        { "min", "\\min" }, { "det", "\\det" }, { "exp", 0 }, { 0, 0 } };
    if ((es_fun(S, i, "sqrt") || es_fun(S, i, "raiz") || es_fun(S, i, "cbrt")) && na >= 1) {
        put(w, "\\sqrt");
        if (es_fun(S, i, "cbrt")) put(w, "[3]");
        else if (na >= 2) { put(w, "["); tex(S, w, A(1)); put(w, "]"); }
        put(w, "{"); tex(S, w, A(0)); put(w, "}"); return;
    }
    if (es_fun(S, i, "exp") && na == 1) { put(w, "e^{"); tex(S, w, A(0)); put(w, "}"); return; }
    if (es_fun(S, i, "abs") && na == 1) { put(w, "\\left|"); tex(S, w, A(0)); put(w, "\\right|"); return; }
    if (es_fun(S, i, "suelo") && na == 1) { put(w, "\\left\\lfloor "); tex(S, w, A(0)); put(w, "\\right\\rfloor"); return; }
    if (es_fun(S, i, "techo") && na == 1) { put(w, "\\left\\lceil "); tex(S, w, A(0)); put(w, "\\right\\rceil"); return; }
    if (es_fun(S, i, "factorial") && na == 1) { entre(S, w, A(0), prio(S, A(0)) < P_ATOMO); put(w, "!"); return; }
    if (es_fun(S, i, "log") && na == 2) { put(w, "\\log_{"); tex(S, w, A(1)); put(w, "}\\left("); tex(S, w, A(0)); put(w, "\\right)"); return; }
    if ((es_fun(S, i, "log10")) && na == 1) { put(w, "\\log_{10}\\left("); tex(S, w, A(0)); put(w, "\\right)"); return; }
    if ((es_fun(S, i, "log")) && na == 1) { put(w, "\\log\\left("); tex(S, w, A(0)); put(w, "\\right)"); return; }
    if (es_fun(S, i, "comb") && na == 2) { put(w, "\\binom{"); tex(S, w, A(0)); put(w, "}{"); tex(S, w, A(1)); put(w, "}"); return; }
    if (es_fun(S, i, "deriva") && na >= 1) {
        char v[64]; v[0] = 0;
        if (na >= 2 && S->N[A(1)].t == N_VAR) { struct out q = { v, sizeof v, 0, 0 }; nombre(&q, S->N[A(1)].s, S->N[A(1)].n); } else { v[0] = 'x'; v[1] = 0; }
        if (na >= 3) { put(w, "\\frac{d^{"); tex(S, w, A(2)); put(w, "}}{d"); put(w, v); put(w, "^{"); tex(S, w, A(2)); put(w, "}}"); }
        else { put(w, "\\frac{d}{d"); put(w, v); put(w, "}"); }
        put(w, "\\left("); tex(S, w, A(0)); put(w, "\\right)"); return;
    }
    if (es_fun(S, i, "integra") && na >= 1) {
        put(w, "\\int");
        if (na >= 4) { put(w, "_{"); tex(S, w, A(2)); put(w, "}^{"); tex(S, w, A(3)); put(w, "}"); }
        put(w, " "); entre(S, w, A(0), prio(S, A(0)) <= P_SUMA); put(w, "\\,d");
        if (na >= 2) tex(S, w, A(1)); else put(w, "x");
        return;
    }
    if (es_fun(S, i, "limite") && na >= 3) {
        put(w, "\\lim_{"); tex(S, w, A(1)); put(w, "\\to "); tex(S, w, A(2));
        if (na >= 4 && S->N[A(3)].t == N_VAR) put(w, S->N[A(3)].s[0] == 'd' ? "^{+}" : "^{-}");
        put(w, "} "); entre(S, w, A(0), prio(S, A(0)) <= P_SUMA); return;
    }
    if ((es_fun(S, i, "sumatorio") || es_fun(S, i, "productorio")) && na >= 4) {
        put(w, es_fun(S, i, "sumatorio") ? "\\sum_{" : "\\prod_{"); tex(S, w, A(1)); put(w, "="); tex(S, w, A(2)); put(w, "}^{"); tex(S, w, A(3)); put(w, "} ");
        entre(S, w, A(0), prio(S, A(0)) <= P_SUMA); return;
    }
    if (es_fun(S, i, "resuelve") && na >= 1) {
        put(w, "\\text{soluci\303\263n de }"); tex(S, w, A(0));
        if (na >= 2) { put(w, "\\text{ para }"); tex(S, w, A(1)); }
        return;
    }
    if (es_fun(S, i, "grados") && na == 1) { put(w, "\\left("); tex(S, w, A(0)); put(w, "\\right)^{\\circ}"); return; }
    for (int k = 0; TRIG[k][0]; k++) if (es_fun(S, i, TRIG[k][0]) && TRIG[k][1]) {
        put(w, TRIG[k][1]);
        if (na == 1 && prio(S, A(0)) == P_ATOMO && S->N[A(0)].t != N_FUN && S->N[A(0)].t != N_SUST) { put(w, " "); tex(S, w, A(0)); return; }   /* \sin x */
        put(w, "\\left("); for (int a = 0; a < na; a++) { if (a) put(w, ",\\ "); tex(S, w, A(a)); } put(w, "\\right)"); return;
    }
    /* otra: nombre(args) */
    int corto = x->n == 1;
    if (corto) putn(w, x->s, 1);
    else { put(w, "\\operatorname{"); putn(w, x->s, x->n); put(w, "}"); }
    put(w, "\\left("); for (int a = 0; a < na; a++) { if (a) put(w, ",\\ "); tex(S, w, A(a)); } put(w, "\\right)");
    #undef A
}
static int es_matriz(struct st *S, int i, int *f, int *c)
{
    const struct nodo *x = &S->N[i];
    if (x->t != N_LISTA || !x->na) return 0;
    int cc = -1;
    for (int k = 0; k < x->na; k++) { const struct nodo *y = &S->N[hijo(S, i, k)]; if (y->t != N_LISTA) return 0; if (cc < 0) cc = y->na; else if (cc != y->na) return 0; }
    *f = x->na; *c = cc; return cc > 0;
}
static void tex(struct st *S, struct out *w, int i)
{
    if (i < 0) return;
    const struct nodo *x = &S->N[i];
    switch (x->t) {
    case N_NUM: numero(w, x->s, x->n); return;
    case N_VAR: nombre(w, x->s, x->n); return;
    case N_SUST: tex(S, w, hijo(S, i, 0)); return;
    case N_FUN: fun(S, w, i); return;
    case N_SUMA: tex(S, w, hijo(S, i, 0)); put(w, " + "); entre(S, w, hijo(S, i, 1), neg_num(S, hijo(S, i, 1))); return;
    case N_RESTA: tex(S, w, hijo(S, i, 0)); put(w, " - "); entre(S, w, hijo(S, i, 1), prio(S, hijo(S, i, 1)) <= P_SUMA || neg_num(S, hijo(S, i, 1))); return;
    case N_NEG: put(w, "-"); entre(S, w, hijo(S, i, 0), prio(S, hijo(S, i, 0)) <= P_SUMA || neg_num(S, hijo(S, i, 0))); return;
    case N_PROD: case N_MOD: {
        int a = hijo(S, i, 0), b = hijo(S, i, 1);
        entre(S, w, a, prio(S, a) < P_PROD);
        int ent = S->N[a].t == N_NUM; for (uint32_t k = 0; ent && k < S->N[a].n; k++) if (!cifra(S->N[a].s[k])) ent = 0;
        if (x->t == N_MOD) put(w, " \\bmod ");
        else if (empieza_cifra(S, b) || S->N[b].t == N_SUST || S->N[a].t == N_SUST || neg_num(S, b)) put(w, " \\cdot ");
        else if (ent) put(w, "");                                       /* 2x, 2\\sqrt{x}, 2\\left(x+1\\right) */
        else put(w, "\\,");
        entre(S, w, b, prio(S, b) < P_PROD || neg_num(S, b));
        return;
    }
    case N_DIV: put(w, "\\frac{"); tex(S, w, hijo(S, i, 0)); put(w, "}{"); tex(S, w, hijo(S, i, 1)); put(w, "}"); return;
    case N_POT: {
        int b = hijo(S, i, 0), e = hijo(S, i, 1);
        /* x^(1/2) -> raiz */
        if (S->N[e].t == N_DIV && S->N[hijo(S, e, 0)].t == N_NUM && igual(S->N[hijo(S, e, 0)].s, S->N[hijo(S, e, 0)].n, "1") && S->N[hijo(S, e, 1)].t == N_NUM) {
            put(w, "\\sqrt"); if (!igual(S->N[hijo(S, e, 1)].s, S->N[hijo(S, e, 1)].n, "2")) { put(w, "["); tex(S, w, hijo(S, e, 1)); put(w, "]"); }
            put(w, "{"); tex(S, w, b); put(w, "}"); return;
        }
        int pb = prio(S, b);
        int par = pb < P_ATOMO || neg_num(S, b) || S->N[b].t == N_FUN || S->N[b].t == N_DIV;
        if (S->N[b].t == N_FUN && (es_fun(S, b, "sqrt") || es_fun(S, b, "abs"))) par = 0;
        entre(S, w, b, par);
        put(w, "^{"); tex(S, w, e); put(w, "}");
        return;
    }
    case N_FACT: entre(S, w, hijo(S, i, 0), prio(S, hijo(S, i, 0)) < P_ATOMO); put(w, "!"); return;
    case N_PRIMA: tex(S, w, hijo(S, i, 0)); put(w, "'"); return;
    case N_PORC: tex(S, w, hijo(S, i, 0)); put(w, "\\,\\%"); return;
    case N_REL: {
        tex(S, w, hijo(S, i, 0));
        const char *r = x->rel;
        put(w, r[0] == '=' ? " = " : r[0] == '!' ? " \\neq " : r[0] == '<' ? (r[1] == '=' ? " \\leq " : r[1] == '>' ? " \\neq " : " < ") : (r[1] == '=' ? " \\geq " : " > "));
        tex(S, w, hijo(S, i, 1));
        return;
    }
    case N_ASIG: tex(S, w, hijo(S, i, 0)); put(w, " = "); tex(S, w, hijo(S, i, 1)); return;
    case N_LISTA: {
        int f, c;
        if (es_matriz(S, i, &f, &c)) {
            put(w, "\\begin{pmatrix}");
            for (int r = 0; r < f; r++) { int fi = hijo(S, i, r); if (r) put(w, " \\\\ "); for (int k = 0; k < c; k++) { if (k) put(w, " & "); tex(S, w, hijo(S, fi, k)); } }
            put(w, "\\end{pmatrix}");
            return;
        }
        put(w, "\\left[");
        for (int k = 0; k < x->na; k++) { if (k) put(w, ",\\ "); tex(S, w, hijo(S, i, k)); }
        put(w, "\\right]");
        return;
    }
    }
}

int mt_tex(const char *expr_txt, char *o, uint32_t cap, mt_tex_sust_fn sust, void *u)
{
    if (cap) o[0] = 0;
    if (!expr_txt) return -1;
    struct st *S = (struct st *)kmalloc(sizeof *S);           /* ~20 KiB: fuera de la pila */
    if (!S) { struct out q = { o, cap, 0, 0 }; put(&q, "\\texttt{?}"); return -1; }
    S->nn = 0; S->narg = 0; S->prof = 0; S->mal = 0; S->sust = sust; S->u = u; S->npool = 0;
    S->p = expr_txt; S->fin = expr_txt + sl(expr_txt);
    int r = expr(S);
    int bien = r >= 0 && !S->mal && mira(S) == 0;
    struct out w = { o, cap, 0, 0 };
    if (bien) tex(S, &w, r);
    kfree(S);
    if (!bien || w.lleno) { struct out q = { o, cap, 0, 0 }; if (cap) o[0] = 0; put(&q, "\\texttt{"); char t[600]; mt_tex_texto(expr_txt, t, sizeof t); put(&q, t); put(&q, "}"); return -1; }
    return 0;
}
