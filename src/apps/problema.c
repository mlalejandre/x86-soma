/* SOMA_464_PROBLEMAS: ver problema.h */
#include <stdint.h>
#include <stddef.h>
#include "problema.h"
#include "mate.h"
#include "mate_tex.h"
#include "magnitudes.h"
#include "mem.h"

/* ---------------------------------------------------------------- texto */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void cpyn(char *d, const char *s, uint32_t n, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (i < n && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void cat(char *d, const char *s, uint32_t cap) { uint32_t k = sl(d); while (s && *s && k + 1 < cap) d[k++] = *s++; if (cap) d[k < cap ? k : cap - 1] = 0; }
static void catn(char *d, int v, uint32_t cap) { char t[12], r[12]; int k = 0, j = 0; if (v < 0) { cat(d, "-", cap); v = -v; } do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11); while (k) r[j++] = t[--k]; r[j] = 0; cat(d, r, cap); }
static int letra(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static int cifra(int c) { return c >= '0' && c <= '9'; }
static int mi(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int eq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int pref(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static int contiene(const char *s, const char *p)               /* p en minusculas, sin tildes; s puede tenerlas */
{
    uint32_t n = sl(p);
    for (; s && *s; s++) { uint32_t i = 0; const char *q = s; while (i < n && *q) { int c = (unsigned char)*q; if (c == 0xC3 && q[1]) { int d = (unsigned char)q[1]; c = (d == 0xA1 || d == 0x81) ? 'a' : (d == 0xA9 || d == 0x89) ? 'e' : (d == 0xAD || d == 0x8D) ? 'i' : (d == 0xB3 || d == 0x93) ? 'o' : (d == 0xBA || d == 0x9A) ? 'u' : (d == 0xB1 || d == 0x91) ? 'n' : '?'; q += 2; } else { c = mi(c); q++; } if (c != p[i]) break; i++; } if (i == n) return 1; }
    return 0;
}
static void recorta(char *s)
{
    uint32_t a = 0, n = sl(s);
    while (a < n && (s[a] == ' ' || s[a] == '\t' || s[a] == '`' || s[a] == '*' || s[a] == '"')) a++;
    while (n > a && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '`' || s[n - 1] == '*' || s[n - 1] == '"' || s[n - 1] == '.' || s[n - 1] == ';')) n--;
    uint32_t k = 0; for (uint32_t i = a; i < n; i++) s[k++] = s[i];
    s[k] = 0;
}
/* simbolos matematicos que escriben los modelos -> sintaxis del motor */
static void a_motor(const char *in, char *o, uint32_t cap)
{
    char t[600]; uint32_t k = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && k + 8 < sizeof t; ) {
        if (p[0] == 0xC2 && p[1] == 0xB7) { t[k++] = '*'; p += 2; continue; }                       /* · */
        if (p[0] == 0xC3 && p[1] == 0x97) { t[k++] = '*'; p += 2; continue; }                       /* × */
        if (p[0] == 0xC3 && p[1] == 0xB7) { t[k++] = '/'; p += 2; continue; }                       /* ÷ */
        if (p[0] == 0xE2 && p[1] == 0x88 && p[2] == 0x92) { t[k++] = '-'; p += 3; continue; }       /* − */
        if (p[0] == 0xE2 && p[1] == 0x8B && p[2] == 0x85) { t[k++] = '*'; p += 3; continue; }       /* ⋅ */
        if (p[0] == 0xC2 && p[1] == 0xB2) { t[k++] = '^'; t[k++] = '2'; p += 2; continue; }         /* ² */
        if (p[0] == 0xC2 && p[1] == 0xB3) { t[k++] = '^'; t[k++] = '3'; p += 2; continue; }         /* ³ */
        if (p[0] == 0xE2 && p[1] == 0x88 && p[2] == 0x9A) { const char *r = "sqrt"; while (*r) t[k++] = *r++; p += 3; continue; }   /* √ */
        if (p[0] == 0xCF && p[1] == 0x80) { t[k++] = 'p'; t[k++] = 'i'; p += 2; continue; }         /* π */
        if (p[0] == 0xCE && p[1] == 0xB1) { const char *r = "alpha"; while (*r) t[k++] = *r++; p += 2; continue; }
        if (p[0] == 0xCE && p[1] == 0xB8) { const char *r = "theta"; while (*r) t[k++] = *r++; p += 2; continue; }
        if (p[0] == 0xCE && p[1] == 0x94) { const char *r = "Delta"; while (*r) t[k++] = *r++; p += 2; continue; }
        if (p[0] == 0xCE && p[1] == 0xBC) { const char *r = "mu"; while (*r) t[k++] = *r++; p += 2; continue; }
        if (p[0] == 0xCF && p[1] == 0x89) { const char *r = "omega"; while (*r) t[k++] = *r++; p += 2; continue; }
        if (p[0] == 0xCE && p[1] == 0xBB) { const char *r = "lambda"; while (*r) t[k++] = *r++; p += 2; continue; }
        if (p[0] == 0xCF && p[1] == 0x81) { const char *r = "rho"; while (*r) t[k++] = *r++; p += 2; continue; }
        if (p[0] == '\\' && p[1] == 'c' && p[2] == 'd' && p[3] == 'o' && p[4] == 't') { t[k++] = '*'; p += 5; continue; }
        t[k++] = (char)*p++;
    }
    t[k] = 0;
    mate_coma_decimal(t, o, cap);
}

/* ---------------------------------------------------------------- el plan del modelo */
enum { K_NADA = 0, K_TIPO, K_OBJ, K_PLAN, K_DATO, K_INC, K_PASO, K_COMP, K_GRAF, K_FIG };
static int clave(const char *l, const char **resto)
{
    const unsigned char *p = (const unsigned char *)l;
    for (;;) {                                                     /* vinetas, numeros, negritas */
        while (*p == ' ' || *p == '\t' || *p == '>' || *p == '`') p++;
        if ((*p == '-' || *p == '*' || *p == '+') && p[1] == ' ') { p += 2; continue; }
        if (p[0] == 0xE2 && p[1] == 0x80 && p[2] == 0xA2) { p += 3; continue; }
        if (*p == '*' && p[1] == '*') { p += 2; continue; }
        if (*p == '#') { while (*p == '#') p++; continue; }
        if (cifra(*p)) { const unsigned char *q = p; while (cifra(*q)) q++; if ((*q == '.' || *q == ')') && q[1] == ' ') { p = q + 2; continue; } }
        break;
    }
    char k[24]; int n = 0;
    while (*p && *p != ':' && n < 22) {
        int c = *p;
        if (c == 0xC3 && p[1]) { int d = p[1]; c = (d == 0xA1 || d == 0x81) ? 'a' : (d == 0xA9 || d == 0x89) ? 'e' : (d == 0xAD || d == 0x8D) ? 'i' : (d == 0xB3 || d == 0x93) ? 'o' : (d == 0xBA || d == 0x9A) ? 'u' : (d == 0xB1 || d == 0x91) ? 'n' : '?'; p += 2; }
        else { c = mi(c); p++; }
        if (c == '*') continue;
        if (!(letra(c) || cifra(c) || c == ' ')) return K_NADA;
        k[n++] = (char)c;
    }
    if (*p != ':') return K_NADA;
    while (n && (k[n - 1] == ' ' || cifra(k[n - 1]))) n--;            /* "paso 1" */
    k[n] = 0;
    p++; while (*p == ' ' || *p == '*') p++;
    *resto = (const char *)p;
    static const struct { const char *k; int v; } T[] = { { "tipo", K_TIPO }, { "objetivo", K_OBJ }, { "planteamiento", K_PLAN }, { "dato", K_DATO }, { "datos", K_DATO },
        { "incognita", K_INC }, { "incognitas", K_INC }, { "paso", K_PASO }, { "pasos", K_PASO }, { "comprueba", K_COMP }, { "comprobacion", K_COMP }, { "comprobar", K_COMP },
        { "grafica", K_GRAF }, { "grafico", K_GRAF }, { "figura", K_FIG }, { "figuras", K_FIG }, { "dibujo", K_FIG }, { 0, 0 } };
    for (int i = 0; T[i].k; i++) if (eq(k, T[i].k)) return T[i].v;
    return K_NADA;
}
static int campos(const char *s, char f[][360], int max)
{
    int n = 0; uint32_t k = 0;
    if (max <= 0) return 0;
    f[0][0] = 0;
    for (; *s && *s != '\n'; s++) {
        if (*s == '|') { f[n][k] = 0; recorta(f[n]); if (n + 1 >= max) break; n++; k = 0; f[n][0] = 0; continue; }
        if (k + 1 < 360) f[n][k++] = *s;
    }
    f[n][k] = 0; recorta(f[n]);
    return n + 1;
}
static int parece_expr(const char *s)
{
    int ops = 0, letras = 0;
    for (; *s; s++) { if (*s == '*' || *s == '/' || *s == '^' || *s == '(' || *s == '+' || *s == '=') ops++; if (letra((unsigned char)*s)) letras++; }
    return ops > 0 || (letras > 0 && letras < 8);
}
/* "t = sqrt(...)" o "t := ..." con el propio simbolo delante: fuera */
static void quita_simbolo(char *e, const char *sim)
{
    uint32_t n = sl(sim); if (!n) return;
    const char *p = e; while (*p == ' ') p++;
    if (!pref(p, sim)) return;
    const char *q = p + n; while (*q == ' ') q++;
    if (q[0] == ':' && q[1] == '=') q += 2; else if (q[0] == '=' && q[1] != '=') q++; else return;
    while (*q == ' ') q++;
    uint32_t k = 0; while (q[k]) { e[k] = q[k]; k++; } e[k] = 0;
}
/* "20 m" -> valor 20, unidad m */
static void separa_unidad(char *val, char *uni, uint32_t ucap)
{
    uint32_t n = sl(val), i = 0;
    while (i < n && (cifra(val[i]) || val[i] == '.' || val[i] == ',' || val[i] == '-' || val[i] == '+' || val[i] == 'e' || val[i] == 'E' || val[i] == '*' || val[i] == '^' || val[i] == '/' || val[i] == ' ' || val[i] == '(' || val[i] == ')')) {
        if ((val[i] == 'e' || val[i] == 'E') && !(i > 0 && cifra(val[i - 1]) && i + 1 < n && (cifra(val[i + 1]) || val[i + 1] == '-'))) break;
        i++;
    }
    if (i == 0 || i >= n) return;
    uint32_t j = i; while (j > 0 && val[j - 1] == ' ') j--;
    if (j == i && !(val[i] == ' ')) { if (letra((unsigned char)val[i]) && i > 0 && val[i - 1] != ' ') { /* 20m */ } else return; }
    if (!uni[0]) { cpy(uni, val + i, ucap); recorta(uni); }
    val[j] = 0; recorta(val);
}
static void limpia_pb(struct pb *P) { P->tipo[0] = P->obj[0] = P->plan[0] = 0; P->nd = P->ni = P->np = P->nc = P->ng = P->nfg = 0; }
int pb_lee_plan(struct pb *P, const char *txt)
{
    limpia_pb(P);
    char f[5][360];
    for (const char *l = txt; l && *l; ) {
        const char *fin = l; while (*fin && *fin != '\n') fin++;
        const char *r = 0;
        int k = clave(l, &r);
        if (k) {
            char lin[1200]; cpyn(lin, r, (uint32_t)(fin - r), sizeof lin);
            int nf = campos(lin, f, 5);
            switch (k) {
            case K_TIPO: cpy(P->tipo, f[0], sizeof P->tipo); break;
            case K_OBJ: cpy(P->obj, lin, sizeof P->obj); recorta(P->obj); break;
            case K_PLAN: { char t[600]; cpy(t, lin, sizeof t); recorta(t); if (t[0]) { if (P->plan[0]) cat(P->plan, " ", sizeof P->plan); cat(P->plan, t, sizeof P->plan); } break; }
            case K_DATO:
                if (P->nd < PB_MAXD && nf >= 2) {
                    struct pb_dato *d = &P->d[P->nd];
                    for (uint32_t z = 0; z < sizeof *d; z++) ((uint8_t *)d)[z] = 0;
                    cpy(d->sim, f[0], sizeof d->sim);
                    if (nf == 2) { cpy(d->val, f[1], sizeof d->val); }
                    else { cpy(d->que, f[1], sizeof d->que); cpy(d->val, f[2], sizeof d->val); if (nf >= 4) cpy(d->uni, f[3], sizeof d->uni); }
                    char v[160]; a_motor(d->val, v, sizeof v); cpy(d->val, v, sizeof d->val);
                    quita_simbolo(d->val, d->sim);
                    separa_unidad(d->val, d->uni, sizeof d->uni);
                    d->conocido = contiene(d->que, "constante") || contiene(d->que, "conocid") || contiene(d->que, "aceleracion de la gravedad");
                    if (d->sim[0] && d->val[0]) P->nd++;
                }
                break;
            case K_INC:
                if (P->ni < PB_MAXI && f[0][0]) {
                    struct pb_inc *x = &P->in[P->ni++];
                    cpy(x->sim, f[0], sizeof x->sim); cpy(x->que, nf >= 2 ? f[1] : "", sizeof x->que); cpy(x->uni, nf >= 3 ? f[2] : "", sizeof x->uni);
                }
                break;
            case K_PASO:
                if (P->np < PB_MAXP && nf >= 2) {
                    struct pb_paso *p = &P->p[P->np];
                    for (uint32_t z = 0; z < sizeof *p; z++) ((uint8_t *)p)[z] = 0;
                    cpy(p->sim, f[0], sizeof p->sim);
                    const char *ex = "", *que = "", *uni = "";
                    if (nf == 2) ex = f[1];
                    else if (nf == 3) { if (parece_expr(f[2]) && !parece_expr(f[1])) { que = f[1]; ex = f[2]; } else if (parece_expr(f[1])) { ex = f[1]; uni = f[2]; } else { que = f[1]; ex = f[2]; } }
                    else { que = f[1]; ex = f[2]; uni = f[3]; }
                    cpy(p->que, que, sizeof p->que); cpy(p->uni, uni, sizeof p->uni);
                    a_motor(ex, p->expr, sizeof p->expr);
                    quita_simbolo(p->expr, p->sim);
                    if (p->sim[0] && p->expr[0]) P->np++;
                }
                break;
            case K_COMP:
                if (P->nc < PB_MAXC) {
                    struct pb_comp *c = &P->c[P->nc];
                    for (uint32_t z = 0; z < sizeof *c; z++) ((uint8_t *)c)[z] = 0;
                    if (nf >= 2) { cpy(c->que, f[0], sizeof c->que); a_motor(f[1], c->expr, sizeof c->expr); }
                    else a_motor(f[0], c->expr, sizeof c->expr);
                    if (c->expr[0]) P->nc++;
                }
                break;
            case K_GRAF:
                if (P->ng < PB_MAXG && f[0][0]) {
                    struct pb_graf *g = &P->g[P->ng++];
                    g->ok = 0; g->err[0] = 0;
                    a_motor(f[0], g->f, sizeof g->f); quita_simbolo(g->f, "y"); quita_simbolo(g->f, "f(x)");
                    a_motor(nf >= 2 ? f[1] : "", g->x0, sizeof g->x0); a_motor(nf >= 3 ? f[2] : "", g->x1, sizeof g->x1); cpy(g->tit, nf >= 4 ? f[3] : "", sizeof g->tit);
                }
                break;
            case K_FIG:                                                 /* SOMA_465: FIGURA: tipo | puntos | titulo */
                if (P->nfg < PB_MAXF && nf >= 2) {
                    struct pb_fig *g = &P->fg[P->nfg];
                    for (uint32_t z = 0; z < sizeof *g; z++) ((uint8_t *)g)[z] = 0;
                    g->tipo = contiene(f[0], "circ") ? PB_FIG_CIRCULO : (contiene(f[0], "segm") || contiene(f[0], "vector") || contiene(f[0], "recta")) ? PB_FIG_SEGMENTO :
                              contiene(f[0], "punt") ? PB_FIG_PUNTOS : PB_FIG_POLIGONO;
                    a_motor(f[1], g->def, sizeof g->def); cpy(g->tit, nf >= 3 ? f[2] : f[0], sizeof g->tit);
                    if (g->def[0]) P->nfg++;
                }
                break;
            }
        }
        l = *fin ? fin + 1 : fin;
    }
    return P->np;
}

/* ---------------------------------------------------------------- revisar el plan */
static const char *const RESERVADOS[] = { "pi", "e", "i", "inf", "infinito", "mod", "sin", "sen", "cos", "tan", "tg", "asin", "acos", "atan", "sinh", "cosh", "tanh", "sec",
    "csc", "cot", "exp", "ln", "log", "sqrt", "raiz", "cbrt", "abs", "max", "min", "ans", "deriva", "integra", "limite", "resuelve", "sumatorio", "grafica", "det", "fact",
    "mcd", "mcm", "comb", "perm", "gamma", "erf", "signo", "suelo", "techo", 0 };
static int reservado(const char *s) { for (int i = 0; RESERVADOS[i]; i++) if (eq(s, RESERVADOS[i])) return 1; return 0; }
static int nombre_ok(const char *s)
{
    if (!letra((unsigned char)s[0])) return 0;
    for (const char *q = s; *q; q++) if (!letra((unsigned char)*q) && !cifra(*q)) return 0;
    return sl(s) < 24;
}
/* las cifras de s (una a una) */
static int sig_num(const char *s, uint32_t *i, char *num, uint32_t cap)
{
    uint32_t k = *i;
    while (s[k] && !(cifra(s[k]) && !(k > 0 && (letra((unsigned char)s[k - 1]) || cifra(s[k - 1]) || s[k - 1] == '.')))) k++;
    if (!s[k]) { *i = k; return 0; }
    uint32_t n = 0;
    while (s[k] && (cifra(s[k]) || ((s[k] == '.' || s[k] == ',') && cifra(s[k + 1])) || ((s[k] == 'e' || s[k] == 'E') && (cifra(s[k + 1]) || (s[k + 1] == '-' && cifra(s[k + 2])))) || (n && (s[k] == '-') && (s[k - 1] == 'e' || s[k - 1] == 'E'))) && n + 1 < cap) {
        num[n++] = s[k] == ',' ? '.' : s[k]; k++;
    }
    num[n] = 0; *i = k;
    return 1;
}
static int num_igual(const char *a, const char *b) { return f64_eq(f64_parse(a, 0), f64_parse(b, 0)); }
static int en_texto(const char *txt, const char *num)              /* el numero aparece en el texto (9,8 = 9.8) */
{
    uint32_t i = 0; char m[64];
    while (sig_num(txt, &i, m, sizeof m)) if (num_igual(m, num)) return 1;
    return 0;
}
static int cifra_permitida(const struct pb *P, const char *num)
{
    f64 v = f64_parse(num, 0);
    if (f64_is_int(v) && f64_lt(v, f64_from_i64(13)) && !f64_lt(v, 0)) return 1;
    static const char *const FACT[] = { "100", "1000", "3600", "60", "360", "180", "24", "365", "1000000", "1024", "1e3", "1e6", "1e-3", "1e-6", "1e9", "1e-9", 0 };
    for (int i = 0; FACT[i]; i++) if (num_igual(num, FACT[i])) return 1;
    if (en_texto(P->enun, num)) return 1;
    for (int k = 0; k < P->nd; k++) if (en_texto(P->d[k].val, num)) return 1;
    return 0;
}
static int definido(const struct pb *P, const char *nom, int hasta)
{
    for (int k = 0; k < P->nd; k++) if (eq(P->d[k].sim, nom)) return 1;
    for (int k = 0; k < hasta && k < P->np; k++) {
        const char *s = P->p[k].sim; uint32_t n = sl(nom);
        for (const char *q = s; *q; ) { while (*q == ' ' || *q == ',') q++; const char *a = q; while (*q && *q != ',' && *q != ' ') q++; if ((uint32_t)(q - a) == n && pref(a, nom)) return 1; }
    }
    return 0;
}
static int tiene_orden(const char *e)
{
    static const char *const O[] = { "resuelve(", "deriva(", "integra(", "limite(", "sumatorio(", "productorio(", "taylor(", "edo(", "grafica(", "sustituye(", 0 };
    for (int i = 0; O[i]; i++) for (const char *q = e; *q; q++) if (pref(q, O[i]) && (q == e || !letra((unsigned char)q[-1]))) return 1;
    return 0;
}
static void falla(char *f, uint32_t cap, int *n, const char *a, const char *b, const char *c)
{
    (*n)++;
    if (sl(f) > cap - 200) return;
    cat(f, "- ", cap); cat(f, a, cap); if (b) cat(f, b, cap); if (c) cat(f, c, cap); cat(f, "\n", cap);
}
static void revisa_expr(const struct pb *P, const char *e, int hasta, const char *donde, char *f, uint32_t cap, int *n)
{
    char t[400];
    if (mt_tex(e, t, sizeof t, 0, 0)) { falla(f, cap, n, donde, ": la calculadora no entiende la expresion ", e); return; }
    int orden = tiene_orden(e);
    if (pref(e, "resuelve(")) {                                    /* la incognita (ultimo argumento) no puede ser un DATO ni un PASO */
        int prof = 0; const char *ult = 0, *q = e + 9;
        for (; *q; q++) { if (*q == '(' || *q == '[') prof++; else if (*q == ')' || *q == ']') { if (!prof) break; prof--; } else if ((*q == ',' || *q == ';') && !prof) ult = q + 1; }
        if (ult) for (const char *z = ult; z < q; ) {
            while (z < q && !letra((unsigned char)*z)) z++;
            const char *a = z; while (z < q && (letra((unsigned char)*z) || cifra(*z))) z++;
            if (z > a) { char nom[40]; cpyn(nom, a, (uint32_t)(z - a), sizeof nom); if (definido(P, nom, hasta)) { char m[200]; cpy(m, donde, sizeof m); cat(m, ": la incognita de resuelve (", sizeof m); cat(m, nom, sizeof m); falla(f, cap, n, m, ") ya es un DATO o un PASO; usa otra letra (x, y, z...)", 0); } }
        }
    }
    /* simbolos */
    for (uint32_t i = 0; e[i]; ) {
        if (!letra((unsigned char)e[i]) || (i > 0 && (cifra(e[i - 1]) && 0))) { i++; continue; }
        if (i > 0 && (letra((unsigned char)e[i - 1]) || cifra(e[i - 1]))) { i++; continue; }
        uint32_t a = i; while (e[i] && (letra((unsigned char)e[i]) || cifra(e[i]))) i++;
        char nom[40]; cpyn(nom, e + a, i - a, sizeof nom);
        uint32_t j = i; while (e[j] == ' ') j++;
        if (e[j] == '(') continue;                                  /* funcion */
        if (eq(nom, "pi") || eq(nom, "e") || eq(nom, "i") || eq(nom, "inf") || eq(nom, "mod") || definido(P, nom, hasta)) continue;
        if (orden && sl(nom) <= 2) continue;                        /* la incognita de resuelve, la x de deriva... */
        char m[160]; cpy(m, donde, sizeof m); cat(m, " usa \302\253", sizeof m); cat(m, nom, sizeof m);
        falla(f, cap, n, m, "\302\273, que no es un DATO ni un PASO anterior", 0);
    }
    /* cifras: solo las del enunciado, las de los datos y las pequenas (2, 1/2, 4/3...) o factores de unidades */
    uint32_t i = 0; char num[64];
    while (sig_num(e, &i, num, sizeof num)) {
        if (cifra_permitida(P, num)) continue;
        char m[200]; cpy(m, donde, sizeof m); cat(m, " lleva la cifra ", sizeof m); cat(m, num, sizeof m);
        falla(f, cap, n, m, ", que no esta en el enunciado: si es un dato o una constante, ponla como DATO; si es un resultado, no lo escribas (pon la formula)", 0);
    }
}
int pb_valida(struct pb *P, char *f, uint32_t cap)
{
    int n = 0; if (cap) f[0] = 0;
    if (!P->np) falla(f, cap, &n, "no hay ninguna linea PASO", 0, 0);
    for (int k = 0; k < P->nd; k++) {
        struct pb_dato *d = &P->d[k];
        char m[120]; cpy(m, "el DATO ", sizeof m); cat(m, d->sim, sizeof m);
        if (!nombre_ok(d->sim)) falla(f, cap, &n, m, ": el simbolo debe ser letras y cifras, sin espacios", 0);
        else if (reservado(d->sim)) falla(f, cap, &n, m, ": ese nombre es de la calculadora (pi, e, i, sin, ln...); usa otro", 0);
        for (int j = 0; j < k; j++) if (eq(P->d[j].sim, d->sim)) falla(f, cap, &n, m, " esta repetido", 0);
        uint32_t i = 0; char num[64]; d->supuesto = 0;
        while (sig_num(d->val, &i, num, sizeof num)) if (!en_texto(P->enun, num) && !d->conocido && !(f64_is_int(f64_parse(num, 0)) && f64_lt(f64_parse(num, 0), f64_from_i64(13)))) d->supuesto = 1;
        for (const char *q = d->val; *q; q++) if (letra((unsigned char)*q)) {
            const char *a = q; while (letra((unsigned char)*q) || cifra(*q)) q++;
            char nom[24]; cpyn(nom, a, (uint32_t)(q - a), sizeof nom);
            if (!eq(nom, "pi") && !eq(nom, "e") && !eq(nom, "sqrt") && !eq(nom, "raiz")) { falla(f, cap, &n, m, ": el valor debe ser un numero (las unidades van aparte)", 0); break; }
            if (!*q) break;
        }
    }
    for (int k = 0; k < P->np; k++) {
        struct pb_paso *p = &P->p[k];
        char m[120]; cpy(m, "el PASO ", sizeof m); catn(m, k + 1, sizeof m); cat(m, " (", sizeof m); cat(m, p->sim, sizeof m); cat(m, ")", sizeof m);
        char s1[48]; cpy(s1, p->sim, sizeof s1);
        for (char *q = s1; *q; ) {                                  /* "x, y": cada uno */
            while (*q == ' ' || *q == ',') q++;
            char *a = q; while (*q && *q != ',' && *q != ' ') q++;
            char c = *q; *q = 0;
            if (*a) {
                if (!nombre_ok(a)) falla(f, cap, &n, m, ": el simbolo debe ser letras y cifras, sin espacios", 0);
                else if (reservado(a)) falla(f, cap, &n, m, ": ese nombre es de la calculadora (pi, e, i, sin, ln...); usa otro", 0);
                else if (definido(P, a, k)) falla(f, cap, &n, m, ": ese simbolo ya esta definido; usa uno nuevo", 0);
            }
            *q = c;
        }
        revisa_expr(P, p->expr, k, m, f, cap, &n);
    }
    for (int k = 0; k < P->nc; k++) {
        char m[80]; cpy(m, "la COMPRUEBA ", sizeof m); catn(m, k + 1, sizeof m);
        int hay = 0; for (const char *q = P->c[k].expr; *q; q++) if (*q == '=' || *q == '<' || *q == '>') hay = 1;
        if (!hay) falla(f, cap, &n, m, ": debe ser una igualdad (izquierda = derecha)", 0);
        else revisa_expr(P, P->c[k].expr, P->np, m, f, cap, &n);
    }
    return n;
}

/* ---------------------------------------------------------------- calcular */
#ifdef WEB_HOST_TEST
uint32_t pb_pausa_ms;
#else
uint32_t pb_pausa_ms = 300;                                         /* que se vea cada paso (la calculadora tarda milisegundos) */
#endif
static struct pb *g_pub_de;                                         /* el que se ensena (lo publica cada cambio) */
static void publica(struct pb *P);
static void pausa(void);
static struct mate_sesion *g_ses;
static struct mate_res *g_r;
static int motor(void)
{
    if (!g_ses) g_ses = (struct mate_sesion *)kmalloc(sizeof *g_ses);
    if (!g_r) g_r = (struct mate_res *)kmalloc(sizeof *g_r);
    return g_ses && g_r;
}
/* la calculadora lee I, PI o INF como las constantes i, pi e infinito: los simbolos del problema con esos nombres van como I_ */
static void traduce(const char *in, char *o, uint32_t cap)
{
    uint32_t k = 0;
    for (uint32_t i = 0; in[i] && k + 2 < cap; ) {
        if (letra((unsigned char)in[i]) && !(i && (letra((unsigned char)in[i - 1]) || cifra(in[i - 1])))) {
            uint32_t a = i; while (letra((unsigned char)in[i]) || cifra(in[i])) i++;
            char nom[40]; cpyn(nom, in + a, i - a, sizeof nom);
            char lo[40]; uint32_t z = 0; for (; nom[z] && z + 1 < sizeof lo; z++) lo[z] = (char)mi(nom[z]); lo[z] = 0;
            int choca = (eq(lo, "i") || eq(lo, "pi") || eq(lo, "inf") || eq(lo, "infinito")) && !eq(nom, lo) && in[i] != '(';
            for (uint32_t q = a; q < i && k + 2 < cap; q++) o[k++] = in[q];
            if (choca && k + 2 < cap) o[k++] = '_';
            continue;
        }
        o[k++] = in[i++];
    }
    o[k] = 0;
}
static int calc(const char *orden)
{
    uint8_t *z = (uint8_t *)g_r; for (uint32_t i = 0; i < sizeof *g_r; i++) z[i] = 0;
    char *t = (char *)kmalloc(1200); if (!t) return 0;
    traduce(orden, t, 1200);
    int ok = mate_evalua(g_ses, t, g_r) == 0 && g_r->ok;
    kfree(t);
    return ok;
}
static void tras_igual(const char *txt, char *o, uint32_t cap)    /* "t = 10*sqrt(2)/7" -> "10*sqrt(2)/7" */
{
    const char *q = txt; while (*q && !(q[0] == ' ' && q[1] == '=' && q[2] == ' ')) q++;
    cpy(o, *q ? q + 3 : txt, cap);
}
/* las soluciones de resuelve: "[x = 2, x = 3]", "[x = 6, y = 4]", "[[x = 4, y = 3], [x = 3, y = 4]]" */
#define SOLS 8
struct sol { int n; char var[4][16]; char val[4][160]; };
static int trozos(const char *s, uint32_t n, uint32_t *ini, uint32_t *len, int max)    /* separa por comas de nivel 0 */
{
    int k = 0, prof = 0; uint32_t a = 0;
    for (uint32_t i = 0; i <= n; i++) {
        char c = i < n ? s[i] : ',';
        if (c == '[' || c == '(') prof++;
        else if (c == ']' || c == ')') prof--;
        else if (c == ',' && prof == 0) { while (a < i && s[a] == ' ') a++; if (k < max && i > a) { ini[k] = a; len[k] = i - a; k++; } a = i + 1; }
    }
    return k;
}
static int asignacion(const char *s, uint32_t n, char *var, char *val)
{
    for (uint32_t i = 0; i + 2 < n; i++) if (s[i] == ' ' && s[i + 1] == '=' && s[i + 2] == ' ') { cpyn(var, s, i, 16); cpyn(val, s + i + 3, n - i - 3, 160); return 1; }
    return 0;
}
static int lee_sols(const char *txt, struct sol *S)
{
    uint32_t n = sl(txt);
    if (n < 2 || txt[0] != '[' || txt[n - 1] != ']') return 0;
    uint32_t ini[SOLS * 4], len[SOLS * 4];
    int k = trozos(txt + 1, n - 2, ini, len, SOLS * 4);
    int ns = 0;
    if (k && txt[1 + ini[0]] == '[') {                              /* varias soluciones de un sistema */
        for (int j = 0; j < k && ns < SOLS; j++) {
            const char *s = txt + 1 + ini[j]; uint32_t m = len[j]; if (m < 2) continue;
            uint32_t i2[4], l2[4]; int k2 = trozos(s + 1, m - 2, i2, l2, 4);
            S[ns].n = 0;
            for (int q = 0; q < k2; q++) if (asignacion(s + 1 + i2[q], l2[q], S[ns].var[S[ns].n], S[ns].val[S[ns].n])) S[ns].n++;
            if (S[ns].n) ns++;
        }
        return ns;
    }
    char v0[16] = ""; int misma = 1;
    struct sol t; t.n = 0;
    for (int j = 0; j < k; j++) {
        char var[16], val[160];
        if (!asignacion(txt + 1 + ini[j], len[j], var, val)) continue;
        if (!v0[0]) cpy(v0, var, sizeof v0); else if (!eq(v0, var)) misma = 0;
        if (t.n < 4) { cpy(t.var[t.n], var, 16); cpy(t.val[t.n], val, 160); t.n++; }
        if (ns < SOLS) { S[ns].n = 1; cpy(S[ns].var[0], var, 16); cpy(S[ns].val[0], val, 160); ns++; }
    }
    if (!misma) { S[0] = t; return 1; }                             /* un sistema con una solucion */
    return ns;
}
static int valor_real(const char *expr, f64 *v)
{
    struct mate_res *r = (struct mate_res *)kmalloc(sizeof *r); if (!r) return 0;
    uint8_t *z = (uint8_t *)r; for (uint32_t i = 0; i < sizeof *r; i++) z[i] = 0;
    int ok = mate_evalua(0, expr, r) == 0 && r->ok && r->es_num && f64_is_finite(r->valor);
    if (ok) *v = r->valor;
    kfree(r);
    return ok;
}
static int paso_resuelve(struct pb_paso *p)
{
    if (!calc(p->expr)) { cpy(p->err, g_r->err[0] ? g_r->err : "la calculadora no ha podido", sizeof p->err); return -1; }
    cpy(p->sols, g_r->txt, sizeof p->sols);
    if (g_r->nota[0]) cpy(p->nota, g_r->nota, sizeof p->nota);
    struct sol *S = (struct sol *)kmalloc(sizeof(struct sol) * SOLS); if (!S) { cpy(p->err, "sin memoria", sizeof p->err); return -1; }
    int ns = lee_sols(g_r->txt, S);
    if (!ns) { kfree(S); cpy(p->err, contiene(g_r->txt, "cualquier") ? "la ecuacion se cumple para cualquier valor" : "la ecuacion no tiene solucion", sizeof p->err); return -1; }
    /* las reales y su valor (la primera incognita) */
    f64 v[SOLS]; int real[SOLS], nr = 0;
    for (int k = 0; k < ns; k++) { real[k] = 1; for (int q = 0; q < S[k].n; q++) { f64 x; if (!valor_real(S[k].val[q], &x)) real[k] = 0; else if (!q) v[k] = x; } if (real[k]) nr++; }
    int elegida = -1; const char *por = 0;
    if (!nr) { kfree(S); cpy(p->err, "la ecuacion no tiene soluciones reales", sizeof p->err); return -1; }
    if (nr == 1) for (int k = 0; k < ns; k++) if (real[k]) elegida = k;
    if (elegida < 0) {
        int quiere = contiene(p->que, "positiv") ? 1 : contiene(p->que, "negativ") ? 2 : (contiene(p->que, "mayor") || contiene(p->que, "maxim")) ? 3 : (contiene(p->que, "menor") || contiene(p->que, "minim")) ? 4 : 0;
        if (quiere == 1 || quiere == 2) {
            int cuantas = 0;
            for (int k = 0; k < ns; k++) if (real[k] && (quiere == 1 ? f64_lt(0, v[k]) : f64_lt(v[k], 0))) { if (elegida < 0) elegida = k; cuantas++; }
            por = quiere == 1 ? "la positiva" : "la negativa";
            if (cuantas > 1) por = quiere == 1 ? "la primera positiva" : "la primera negativa";
        } else if (quiere == 3 || quiere == 4) {
            for (int k = 0; k < ns; k++) if (real[k] && (elegida < 0 || (quiere == 3 ? f64_lt(v[elegida], v[k]) : f64_lt(v[k], v[elegida])))) elegida = k;
            por = quiere == 3 ? "la mayor" : "la menor";
        }
        if (elegida < 0) {                                          /* lo que suele tener sentido: la unica positiva */
            int pos = -1, npos = 0; for (int k = 0; k < ns; k++) if (real[k] && f64_lt(0, v[k])) { if (pos < 0) pos = k; npos++; }
            if (npos == 1) { elegida = pos; por = "la positiva (la unica con sentido si es una magnitud)"; }
            else { for (int k = 0; k < ns; k++) if (real[k]) { elegida = k; break; } por = "la primera"; }
        }
    }
    /* se guarda: un simbolo o varios (x, y) */
    char syms[4][24]; int nsy = 0;
    { char t[48]; cpy(t, p->sim, sizeof t); for (char *q = t; *q && nsy < 4; ) { while (*q == ' ' || *q == ',') q++; char *a = q; while (*q && *q != ',' && *q != ' ') q++; char c = *q; *q = 0; if (*a) cpy(syms[nsy++], a, 24); *q = c; } }
    struct sol *E = &S[elegida];
    p->res[0] = 0;
    for (int j = 0; j < nsy; j++) {
        int q = -1; for (int z = 0; z < E->n; z++) if (eq(E->var[z], syms[j])) q = z;
        if (q < 0) q = j < E->n ? j : 0;
        char o[220]; cpy(o, syms[j], sizeof o); cat(o, " := ", sizeof o); cat(o, E->val[q], sizeof o);
        if (!calc(o)) { kfree(S); cpy(p->err, g_r->err, sizeof p->err); return -1; }
        if (nsy > 1) { if (p->res[0]) cat(p->res, ", ", sizeof p->res); cat(p->res, syms[j], sizeof p->res); cat(p->res, " = ", sizeof p->res); }
        char t[420]; tras_igual(g_r->txt, t, sizeof t); cat(p->res, t, sizeof p->res);
        if (nsy == 1) cpy(p->aprox, g_r->aprox, sizeof p->aprox);
    }
    if (ns > 1 && por) { char m[200]; cpy(m, "se toma ", sizeof m); cat(m, por, sizeof m); if (p->nota[0]) { cat(m, "; ", sizeof m); cat(m, p->nota, sizeof m); } cpy(p->nota, m, sizeof p->nota); }
    kfree(S);
    return 0;
}
int pb_calcula(struct pb *P)
{
    if (!motor()) { cpy(P->err, "sin memoria para la calculadora", sizeof P->err); return 0; }
    mate_sesion_limpia(g_ses);
    P->fase = PB_DATOS; publica(P);
    for (int k = 0; k < P->nd; k++) {
        struct pb_dato *d = &P->d[k];
        P->actual = k; d->est = 2; publica(P); pausa();
        char o[160]; cpy(o, d->sim, sizeof o); cat(o, " := ", sizeof o); cat(o, d->val, sizeof o);
        if (!calc(o)) { d->est = -1; cpy(d->err, g_r->err, sizeof d->err); publica(P); return -2 - k; }
        d->est = 1; publica(P);
    }
    P->fase = PB_CALCULANDO; publica(P);
    for (int k = 0; k < P->np; k++) {
        struct pb_paso *p = &P->p[k];
        P->actual = k; p->est = 2; p->err[0] = p->res[0] = p->aprox[0] = p->nota[0] = p->sols[0] = 0; publica(P); pausa();
        const char *e = p->expr; while (*e == ' ') e++;
        int r;
        if (pref(e, "resuelve(")) r = paso_resuelve(p);
        else {
            char o[420]; cpy(o, p->sim, sizeof o); cat(o, " := ", sizeof o); cat(o, p->expr, sizeof o);
            r = calc(o) ? 0 : -1;
            if (!r) { tras_igual(g_r->txt, p->res, sizeof p->res); cpy(p->aprox, g_r->aprox, sizeof p->aprox); cpy(p->nota, g_r->nota, sizeof p->nota); }
            else cpy(p->err, g_r->err[0] ? g_r->err : "la calculadora no ha podido", sizeof p->err);
        }
        p->est = r ? -1 : 1; publica(P);
        if (r) return k;
    }
    return -1;
}
static void parte_igual(const char *e, char *a, char *b, uint32_t cap)
{
    int prof = 0; const char *q = e;
    for (; *q; q++) { if (*q == '(' || *q == '[') prof++; else if (*q == ')' || *q == ']') prof--; else if (*q == '=' && !prof && q[1] != '=' && (q == e || (q[-1] != '<' && q[-1] != '>' && q[-1] != '!'))) break; }
    if (!*q) { cpy(a, e, cap); b[0] = 0; return; }
    cpyn(a, e, (uint32_t)(q - e), cap); cpy(b, q + 1, cap);
}
void pb_comprueba(struct pb *P)
{
    if (!motor()) return;
    P->fase = PB_COMPROBANDO; publica(P);
    for (int k = 0; k < P->nc; k++) {
        struct pb_comp *c = &P->c[k];
        P->actual = k; c->est = 2; c->det[0] = 0; publica(P); pausa();
        if (!calc(c->expr)) { c->est = -2; cpy(c->det, g_r->err, sizeof c->det); publica(P); continue; }
        if (eq(g_r->txt, "verdadero")) { c->est = 1; if (g_r->nota[0]) cpy(c->det, g_r->nota, sizeof c->det); }
        else if (eq(g_r->txt, "falso")) {
            c->est = -1;
            char a[360], b[360]; parte_igual(c->expr, a, b, sizeof a);
            if (b[0]) {
                char va[80] = "", vb[80] = "";
                if (calc(a)) cpy(va, g_r->aprox[0] ? g_r->aprox : g_r->txt, sizeof va);
                if (calc(b)) cpy(vb, g_r->aprox[0] ? g_r->aprox : g_r->txt, sizeof vb);
                cpy(c->det, "izquierda = ", sizeof c->det); cat(c->det, va, sizeof c->det); cat(c->det, "; derecha = ", sizeof c->det); cat(c->det, vb, sizeof c->det);
            }
        } else { c->est = -2; cpy(c->det, "no es una igualdad que se pueda comprobar", sizeof c->det); }
        publica(P);
    }
}

/* ---------------------------------------------------------------- SOMA_466_UNIDADES: analisis dimensional */
struct ctx_ud { const struct pb *P; int hasta; struct ud pu[PB_MAXP]; int8_t pv[PB_MAXP]; };
static int ud_sim(const char *nom, struct ud *u, void *c)
{
    struct ctx_ud *X = (struct ctx_ud *)c;
    for (int k = 0; k < X->P->nd; k++) if (eq(X->P->d[k].sim, nom)) return ud_lee(X->P->d[k].uni, u);
    for (int k = 0; k < X->hasta && k < X->P->np; k++) if (eq(X->P->p[k].sim, nom)) { if (!X->pv[k]) return -1; *u = X->pu[k]; return 0; }
    return -1;
}
int pb_unidades(struct pb *P, char *f, uint32_t cap)
{
    int n = 0; if (cap) f[0] = 0;
    struct ctx_ud *X = (struct ctx_ud *)kmalloc(sizeof *X); if (!X) return 0;
    X->P = P;
    P->ud_bien = P->ud_mal = 0;
    for (int k = 0; k < P->np; k++) {
        struct pb_paso *p = &P->p[k];
        p->uest = 0; p->umsg[0] = 0; X->pv[k] = 0; X->hasta = k;
        int multi = 0; for (const char *q = p->sim; *q; q++) if (*q == ',') multi = 1;
        struct ud dec; int hay_dec = !ud_lee(p->uni, &dec);
        if (multi || pref(p->expr, "resuelve(")) { if (hay_dec) { X->pu[k] = dec; X->pv[k] = 1; } continue; }
        struct ud e; int mono = 0; f64 fac = F64_ONE; char err[200];
        int r = ud_expr(p->expr, ud_sim, X, &e, &mono, &fac, err, sizeof err);
        char m[120]; cpy(m, "el PASO ", sizeof m); catn(m, k + 1, sizeof m); cat(m, " (", sizeof m); cat(m, p->sim, sizeof m); cat(m, "): ", sizeof m);
        if (r < 0) { p->uest = -1; cpy(p->umsg, err, sizeof p->umsg); falla(f, cap, &n, m, err, 0); P->ud_mal++; if (hay_dec) { X->pu[k] = dec; X->pv[k] = 1; } continue; }
        if (r == 0) { if (hay_dec) { X->pu[k] = dec; X->pv[k] = 1; } continue; }
        if (hay_dec) {
            char te[80]; ud_txt(&e, te, sizeof te);
            if (!ud_igual_dim(&e, &dec)) {
                p->uest = -1;
                cpy(p->umsg, "la f\303\263rmula da ", sizeof p->umsg); cat(p->umsg, te, sizeof p->umsg); cat(p->umsg, " y el paso dice ", sizeof p->umsg); cat(p->umsg, p->uni, sizeof p->umsg);
                char t[300]; cpy(t, "con las unidades de los datos la formula da ", sizeof t); cat(t, te, sizeof t); cat(t, ", pero el paso dice ", sizeof t); cat(t, p->uni, sizeof t);
                falla(f, cap, &n, m, t, ": revisa la formula (o la unidad)"); P->ud_mal++;
                X->pu[k] = dec; X->pv[k] = 1; continue;
            }
            f64 puro = f64_div(f64_mul(fac, dec.k), e.k);
            if (mono && ud_factor_de_cambio(puro)) {
                p->uest = -1;
                cpy(p->umsg, "falta pasar a las unidades del paso (", sizeof p->umsg); cat(p->umsg, p->uni, sizeof p->umsg); cat(p->umsg, ")", sizeof p->umsg);
                char t[300]; cpy(t, "un dato esta en otras unidades que las del paso (", sizeof t); cat(t, p->uni, sizeof t);
                cat(t, "): falta el cambio de unidades (o sobra); hazlo con un PASO antes", sizeof t);
                falla(f, cap, &n, m, t, 0); P->ud_mal++;
                X->pu[k] = dec; X->pv[k] = 1; continue;
            }
            p->uest = 1; cpy(p->umsg, p->uni, sizeof p->umsg); P->ud_bien++;
            X->pu[k] = dec; X->pv[k] = 1;
        } else {
            p->uest = 1; ud_txt(&e, p->umsg, sizeof p->umsg); P->ud_bien++;      /* sin unidad dicha: la que sale, en el SI */
            X->pu[k] = e; X->pv[k] = 1;
        }
    }
    X->hasta = P->np;                                                  /* las comprobaciones: los dos lados igual */
    for (int k = 0; k < P->nc; k++) {
        char a[360], b[360]; parte_igual(P->c[k].expr, a, b, sizeof a);
        if (!b[0]) continue;
        struct ud ua, ub; char ea[200], eb[200];
        int ra = ud_expr(a, ud_sim, X, &ua, 0, 0, ea, sizeof ea), rb = ud_expr(b, ud_sim, X, &ub, 0, 0, eb, sizeof eb);
        char m[120]; cpy(m, "la COMPRUEBA ", sizeof m); catn(m, k + 1, sizeof m); cat(m, ": ", sizeof m);
        if (ra < 0 || rb < 0) { falla(f, cap, &n, m, ra < 0 ? ea : eb, 0); P->ud_mal++; continue; }
        if (ra == 1 && rb == 1) {
            if (!ud_igual_dim(&ua, &ub)) { char ta[80], tb[80]; ud_txt(&ua, ta, sizeof ta); ud_txt(&ub, tb, sizeof tb); char t[240]; cpy(t, "la izquierda da ", sizeof t); cat(t, ta, sizeof t); cat(t, " y la derecha ", sizeof t); cat(t, tb, sizeof t); falla(f, cap, &n, m, t, 0); P->ud_mal++; }
            else P->ud_bien++;
        }
    }
    kfree(X);
    return n;
}

/* ---------------------------------------------------------------- SOMA_465: graficas y figuras */
static int num_de(const char *e, f64 *v)                             /* el valor de una expresion con los simbolos del problema */
{
    if (!e || !e[0] || !calc(e)) return 0;
    if (!g_r->es_num || !f64_is_finite(g_r->valor)) return 0;
    *v = g_r->valor; return 1;
}
static void rango(const f64 *ys, int n, f64 *y0, f64 *y1)
{
    int hay = 0; f64 lo = 0, hi = 0;
    for (int i = 0; i < n; i++) { if (!f64_is_finite(ys[i])) continue; if (!hay || f64_lt(ys[i], lo)) lo = ys[i]; if (!hay || f64_lt(hi, ys[i])) hi = ys[i]; hay = 1; }
    if (!hay) { *y0 = f64_from_i64(-1); *y1 = F64_ONE; return; }
    f64 d = f64_sub(hi, lo);
    if (f64_lt(d, f64_parse("1e-9", 0))) { lo = f64_sub(lo, F64_ONE); hi = f64_add(hi, F64_ONE); d = f64_from_i64(2); }
    f64 m = f64_mul(d, f64_parse("0.08", 0));
    *y0 = f64_sub(lo, m); *y1 = f64_add(hi, m);
}
/* "A(0, 0), B(b, 0), C(0, a)": etiquetas y coordenadas; el resto (el radio de un circulo) en *resto */
static int puntos(struct pb_fig *g, const char *s, const char **resto)
{
    g->n = 0; *resto = 0;
    const char *q = s;
    while (*q && g->n < PB_FPTS) {
        while (*q == ' ' || *q == ',' || *q == ';') q++;
        if (!*q) break;
        const char *a = q; while (letra((unsigned char)*q) || cifra(*q) || *q == '\'') q++;
        const char *b = q; while (*q == ' ') q++;
        if (*q != '(') { *resto = a; break; }
        q++;
        int prof = 0; const char *coma = 0, *ini = q;
        for (; *q; q++) { if (*q == '(' || *q == '[') prof++; else if (*q == ')' || *q == ']') { if (!prof) break; prof--; } else if ((*q == ',' || *q == ';') && !prof && !coma) coma = q; }
        if (*q != ')' || !coma) return -1;
        char ex[160], ey[160]; cpyn(ex, ini, (uint32_t)(coma - ini), sizeof ex); cpyn(ey, coma + 1, (uint32_t)(q - coma - 1), sizeof ey);
        q++;
        if (!num_de(ex, &g->x[g->n]) || !num_de(ey, &g->y[g->n])) return -1;
        uint32_t ne = (uint32_t)(b - a); cpyn(g->et[g->n], a, ne, sizeof g->et[0]);
        g->n++;
    }
    return g->n;
}
void pb_figuras(struct pb *P)
{
    if (!motor()) return;
    for (int k = 0; k < P->ng; k++) {
        struct pb_graf *g = &P->g[k]; g->ok = 0; g->err[0] = 0;
        f64 a = f64_from_i64(-10), b = f64_from_i64(10), t;
        if (g->x0[0]) { if (num_de(g->x0, &t)) a = t; else { cpy(g->err, "el intervalo no se entiende", sizeof g->err); continue; } }
        if (g->x1[0]) { if (num_de(g->x1, &t)) b = t; else { cpy(g->err, "el intervalo no se entiende", sizeof g->err); continue; } }
        if (!f64_lt(a, b)) { f64 c = a; a = b; b = c; }
        if (!f64_lt(a, b)) { a = f64_sub(a, F64_ONE); b = f64_add(b, F64_ONE); }
        char fx[600]; traduce(g->f, fx, sizeof fx);
        char err[160]; err[0] = 0;
        if (mate_muestrea(g_ses, fx, "x", a, b, PB_NS, g->ys, 1, err, sizeof err)) { cpy(g->err, err[0] ? err : "no se puede dibujar", sizeof g->err); continue; }
        int fin = 0; for (int i = 0; i < PB_NS; i++) if (f64_is_finite(g->ys[i])) fin++;
        if (fin < 2) { cpy(g->err, "no esta definida en ese intervalo", sizeof g->err); continue; }
        g->a = a; g->b = b; rango(g->ys, PB_NS, &g->y0, &g->y1);
        g->ok = 1;
    }
    for (int k = 0; k < P->nfg; k++) {
        struct pb_fig *g = &P->fg[k]; g->ok = 0; g->err[0] = 0;
        const char *resto = 0;
        int n = puntos(g, g->def, &resto);
        if (n < 0) { cpy(g->err, "una coordenada no se puede calcular", sizeof g->err); continue; }
        if (g->tipo == PB_FIG_CIRCULO) {
            if (n < 1 || !resto || !num_de(resto, &g->r) || !f64_lt(0, g->r)) { cpy(g->err, "falta el centro o el radio", sizeof g->err); continue; }
        } else if ((g->tipo == PB_FIG_POLIGONO && n < 3) || (g->tipo == PB_FIG_SEGMENTO && n < 2) || n < 1) { cpy(g->err, "faltan puntos", sizeof g->err); continue; }
        g->ok = 1;
    }
    publica(P);
}

/* ---------------------------------------------------------------- valores para leer */
static int paso_de(const struct pb *P, const char *sim)
{
    for (int k = 0; k < P->np; k++) if (eq(P->p[k].sim, sim) && P->p[k].est == 1) return k;
    return -1;
}
static void decimal4(const char *aprox, char *o, uint32_t cap)      /* "2.02030508910442" -> "2.020" (cuatro cifras significativas) */
{
    f64 v = f64_parse(aprox, 0);
    char b[F64_STR_MAX];
    if (!f64_is_finite(v)) { cpy(o, aprox, cap); return; }
    f64_to_precision(v, 4, b);
    /* 2.020 -> 2.02, 1.600e-19 -> 1.6e-19, 1.235e+5 -> 123500 */
    char m[64]; uint32_t k = 0, i = 0; int ex = 0, hay_e = 0, neg = 0;
    for (; b[i] && b[i] != 'e' && k + 1 < sizeof m; i++) m[k++] = b[i];
    m[k] = 0;
    if (b[i] == 'e') { hay_e = 1; i++; if (b[i] == '-') { neg = 1; i++; } else if (b[i] == '+') i++; while (cifra(b[i])) ex = ex * 10 + (b[i++] - '0'); }
    int punto = 0; for (uint32_t z = 0; z < k; z++) if (m[z] == '.') punto = 1;
    if (punto) { while (k && m[k - 1] == '0') m[--k] = 0; if (k && m[k - 1] == '.') m[--k] = 0; }
    if (hay_e && !neg && ex < 7) {                                   /* 1.235e+5: mejor sin exponente */
        char e2[80]; uint32_t q = 0, z = 0; int dec = -1;
        for (; m[z]; z++) { if (m[z] == '.') { dec = 0; continue; } if (dec >= 0) dec++; e2[q++] = m[z]; }
        if (dec < 0) dec = 0;
        for (int c = dec; c < ex; c++) e2[q++] = '0';
        e2[q] = 0;
        cpy(o, e2, cap);
        return;
    }
    cpy(o, m, cap);
    if (hay_e) { cat(o, neg ? "e-" : "e", cap); catn(o, ex, cap); }
}
static void a_coma(char *s) { for (; *s; s++) if (*s == '.') *s = ','; }
static void decimal_txt(const char *d, char *o, uint32_t cap)        /* "1.6e-19" -> "1,6·10⁻¹⁹" para el texto */
{
    o[0] = 0;
    const char *e = d; while (*e && *e != 'e') e++;
    char m[64]; cpyn(m, d, (uint32_t)(e - d), sizeof m); a_coma(m); cat(o, m, cap);
    if (*e == 'e') {
        static const char *const SUP[] = { "\342\201\260", "\302\271", "\302\262", "\302\263", "\342\201\264", "\342\201\265", "\342\201\266", "\342\201\267", "\342\201\270", "\342\201\271" };
        cat(o, "\302\26710", cap); e++;
        if (*e == '-') { cat(o, "\342\201\273", cap); e++; }
        for (; cifra(*e); e++) cat(o, SUP[*e - '0'], cap);
    }
}
static int solo_numero(const char *s) { if (*s == '-') s++; if (!*s) return 0; for (; *s; s++) if (!cifra(*s) && *s != '.') return 0; return 1; }
static void unidad_tex(const char *u, char *o, uint32_t cap)
{
    o[0] = 0; if (!u[0]) return;
    /* m/s^2 -> \mathrm{m/s}^{2}: el exponente fuera de \mathrm (dentro no lo entiende el maquetador) */
    cat(o, "\\ ", cap);
    int dentro = 0;
    for (const char *q = u; *q; q++) {
        if (*q == '^') {
            if (dentro) { cat(o, "}", cap); dentro = 0; }
            cat(o, "^{", cap); q++; if (*q == '-') { cat(o, "-", cap); q++; } while (cifra(*q)) { char c[2] = { *q, 0 }; cat(o, c, cap); q++; } q--; cat(o, "}", cap); continue;
        }
        if (*q == '{' || *q == '}' || *q == '\\') continue;
        if (!dentro) { cat(o, "\\mathrm{", cap); dentro = 1; }
        if (*q == '*') { cat(o, "\\cdot ", cap); continue; }
        if (*q == ' ') { cat(o, "\\,", cap); continue; }
        if (*q == '%' || *q == '#' || *q == '_' || *q == '&' || *q == '$') { char c[3] = { '\\', *q, 0 }; cat(o, c, cap); continue; }
        char c[2] = { *q, 0 }; cat(o, c, cap);
    }
    if (dentro) cat(o, "}", cap);
}
static void unidad_txt(const char *u, char *o, uint32_t cap)          /* m/s^2 -> m/s², N*m -> N·m */
{
    static const char *const SUP[] = { "\342\201\260", "\302\271", "\302\262", "\302\263", "\342\201\264", "\342\201\265", "\342\201\266", "\342\201\267", "\342\201\270", "\342\201\271" };
    o[0] = 0;
    for (const char *q = u; *q; q++) {
        if (*q == '^') { q++; if (*q == '-') { cat(o, "\342\201\273", cap); q++; } while (cifra(*q)) { cat(o, SUP[*q - '0'], cap); q++; } q--; continue; }
        if (*q == '*') { cat(o, "\302\267", cap); continue; }
        char c[2] = { *q, 0 }; cat(o, c, cap);
    }
}
void pb_valor(const struct pb *P, int k, int tex, char *o, uint32_t cap)
{
    o[0] = 0;
    if (k < 0 || k >= P->np || P->p[k].est != 1) return;
    const struct pb_paso *p = &P->p[k];
    char d4[64] = ""; if (p->aprox[0]) decimal4(p->aprox, d4, sizeof d4);
    int multi = 0; for (const char *q = p->sim; *q; q++) if (*q == ',') multi = 1;
    if (tex) {
        char t[700];
        if (multi) { cpy(o, "\\text{", cap); char x[420]; mt_tex_texto(p->res, x, sizeof x); cat(o, x, cap); cat(o, "}", cap); return; }
        mt_tex(p->res, t, sizeof t, 0, 0); cpy(o, t, cap);
        if (d4[0] && !solo_numero(p->res)) { char n[96]; mt_tex_numero(d4, n, sizeof n); cat(o, " \\approx ", cap); cat(o, n, cap); }
        char u[120]; unidad_tex(p->uni, u, sizeof u); cat(o, u, cap);
        return;
    }
    if (multi) { cpy(o, p->res, cap); return; }
    char t[200];
    if (solo_numero(p->res)) {                                      /* 20, 2.5: tal cual (o con cuatro cifras si es largo) */
        if (sl(p->res) > 9) { decimal4(p->res, t, sizeof t); } else cpy(t, p->res, sizeof t);
        decimal_txt(t, o, cap);
        if (p->uni[0]) { char un[64]; unidad_txt(p->uni, un, sizeof un); cat(o, " ", cap); cat(o, un, cap); }
        return;
    }
    if (d4[0] && p->uni[0]) { char un[64]; unidad_txt(p->uni, un, sizeof un); cpy(o, "\342\211\210 ", cap); decimal_txt(d4, t, sizeof t); cat(o, t, cap); cat(o, " ", cap); cat(o, un, cap); return; }
    char x[700]; mt_tex(p->res, x, sizeof x, 0, 0);
    cpy(o, "$", cap); cat(o, x, cap); cat(o, "$", cap);
    if (d4[0]) { cat(o, " (\342\211\210 ", cap); decimal_txt(d4, t, sizeof t); cat(o, t, cap); cat(o, ")", cap); }
    if (p->uni[0]) { char un[64]; unidad_txt(p->uni, un, sizeof un); cat(o, " ", cap); cat(o, un, cap); }
}

/* ---------------------------------------------------------------- la respuesta definitiva */
int pb_pon_respuesta(struct pb *P, const char *pl, char *fallos, uint32_t cap)
{
    if (cap) fallos[0] = 0;
    char *o = P->resp; uint32_t oc = sizeof P->resp; o[0] = 0;
    /* sin vallas ni etiquetas */
    const char *s = pl; while (*s == ' ' || *s == '\n') s++;
    if (pref(s, "```")) { while (*s && *s != '\n') s++; }
    { char k[40]; cpyn(k, s, 30, sizeof k); for (char *q = k; *q; q++) *q = (char)mi(*q); if (pref(k, "respuesta:") || pref(k, "respuesta definitiva:")) { while (*s != ':') s++; s++; } }
    int malas = 0; char lista[200] = "";
    uint32_t k = 0;
    for (const char *q = s; *q && k + 1 < oc; ) {
        if (pref(q, "```")) break;
        if (*q == '{') {
            const char *a = q + 1; const char *b = a; while (*b && *b != '}' && *b != '{' && b - a < 40) b++;
            if (*b == '}') {
                char nom[48]; cpyn(nom, a, (uint32_t)(b - a), sizeof nom); recorta(nom);
                int ex = 0; for (char *z = nom; *z; z++) if (*z == ':') { *z = 0; ex = 1; break; }
                int pk = paso_de(P, nom);
                if (pk >= 0) {
                    char v[700];
                    if (ex) { char t[700]; pb_valor(P, pk, 1, t, sizeof t); cpy(v, "$", sizeof v); cat(v, t, sizeof v); cat(v, "$", sizeof v); }
                    else pb_valor(P, pk, 0, v, sizeof v);
                    int neg = v[0] != '$';
                    if (neg) { o[k] = 0; cat(o, "**", oc); }
                    else o[k] = 0;
                    cat(o, v, oc);
                    if (neg) cat(o, "**", oc);
                    k = sl(o); q = b + 1; continue;
                }
                for (int d = 0; d < P->nd; d++) if (eq(P->d[d].sim, nom)) { o[k] = 0; char t[160]; decimal_txt(P->d[d].val, t, sizeof t); cat(o, t, oc); if (P->d[d].uni[0]) { char un[64]; unidad_txt(P->d[d].uni, un, sizeof un); cat(o, " ", oc); cat(o, un, oc); } k = sl(o); q = b + 1; pk = 1; break; }
                if (pk >= 0) continue;
                o[k] = 0; cat(o, nom, oc); k = sl(o); q = b + 1; continue;
            }
        }
        /* una cifra: tiene que venir del enunciado (o ser pequena: "dos soluciones", "el paso 3") */
        if (cifra(*q) && !(q > s && (letra((unsigned char)q[-1]) || cifra(q[-1]) || q[-1] == '_'))) {
            uint32_t i = 0; char num[64]; const char *ini = q;
            if (sig_num(q, &i, num, sizeof num)) {
                f64 v = f64_parse(num, 0);
                int ok = (f64_is_int(v) && f64_lt(v, f64_from_i64(13))) || en_texto(P->enun, num);
                if (!ok) { malas++; if (sl(lista) < 150) { if (lista[0]) cat(lista, ", ", sizeof lista); cat(lista, num, sizeof lista); } }
                for (uint32_t z = 0; z < i && k + 1 < oc; z++) o[k++] = ini[z];
                q += i; continue;
            }
        }
        o[k++] = *q++;
    }
    o[k] = 0;
    while (k && (o[k - 1] == '\n' || o[k - 1] == ' ')) o[--k] = 0;
    if (malas) { cpy(fallos, "estas cifras no las ha calculado la calculadora: ", cap); cat(fallos, lista, cap); cat(fallos, ". No escribas cifras: pon {simbolo} y SOMA pondra el valor.", cap); }
    return malas;
}
void pb_respuesta_basica(struct pb *P)
{
    char *o = P->resp; uint32_t c = sizeof P->resp; o[0] = 0;
    int hay = 0;
    for (int k = 0; k < P->ni; k++) {
        int pk = paso_de(P, P->in[k].sim); if (pk < 0) continue;
        char v[700]; pb_valor(P, pk, 0, v, sizeof v);
        if (hay) cat(o, "\n\n", c);
        cat(o, P->in[k].que[0] ? P->in[k].que : P->in[k].sim, c); cat(o, ": **", c); cat(o, v, c); cat(o, "**", c); hay = 1;
    }
    if (!hay && P->np && P->p[P->np - 1].est == 1) {
        const struct pb_paso *p = &P->p[P->np - 1];
        char v[700]; pb_valor(P, P->np - 1, 0, v, sizeof v);
        cat(o, p->que[0] ? p->que : p->sim, c); cat(o, ": **", c); cat(o, v, c); cat(o, "**", c);
    }
}

/* ---------------------------------------------------------------- de principio a fin */
pb_modelo_fn pb_modelo;
const char *const PB_SIS_PLAN =
    "Eres el PROFESOR de matematicas y fisica de SOMA. Preparas la resolucion de un problema para que la CALCULADORA EXACTA de SOMA haga TODAS "
    "las cuentas. TU NO CALCULAS NADA: nunca escribas el resultado de una operacion, ni aproximado.\n"
    "Responde SOLO con lineas que empiecen por estas etiquetas, en este orden, sin markdown ni nada mas:\n"
    "TIPO: rama y tema (por ejemplo: Fisica - Cinematica, caida libre)\n"
    "OBJETIVO: lo que pide el problema, en una frase\n"
    "PLANTEAMIENTO: la idea, ley o formula que se usa y por que (de 1 a 3 lineas que empiezan por PLANTEAMIENTO:)\n"
    "DATO: simbolo | que es | valor | unidad\n"
    "INCOGNITA: simbolo | que es | unidad\n"
    "PASO: simbolo | que se calcula y con que formula | expresion para la calculadora | unidad\n"
    "COMPRUEBA: que se comprueba | igualdad para la calculadora\n"
    "GRAFICA: funcion de x | desde | hasta | titulo   (opcional, si ayuda a entenderlo; puede usar los simbolos: h - g*x^2/2 | 0 | t)\n"
    "FIGURA: poligono, circulo, segmento o puntos | puntos con coordenadas | titulo   (opcional, en geometria: "
    "A(0, 0), B(b, 0), C(0, a); un circulo: O(0, 0), r; las coordenadas pueden usar simbolos de DATO y PASO)\n"
    "Reglas:\n"
    "1. DATO: todos los datos del enunciado con su valor tal como aparece (punto decimal: 9.8; el valor sin unidades; 20% es 20/100) y las "
    "constantes que hagan falta (g 9.8 m/s^2, c 3e8 m/s, G 6.67e-11 N*m^2/kg^2...), estas con la palabra constante en \"que es\".\n"
    "2. PASO: cada paso define un simbolo NUEVO con una expresion que use SOLO simbolos de DATO o de PASOS anteriores, numeros pequenos "
    "(2, 1/2, 4/3) y pi. Los cambios de unidades tambien son PASOS (v = vkmh*1000/3600). Un paso por calculo, en orden.\n"
    "3. Expresiones de la calculadora: + - * / ^ ( ), sqrt(x), raiz(x, n), sin cos tan asin acos atan (en radianes: un angulo en grados "
    "se multiplica por pi/180), ln, log(x), log(x, b), exp, abs, pi; resuelve(ecuacion, x) despeja x de una ecuacion (si da varias "
    "soluciones, di en \"que es\" cual vale: la positiva, la mayor, la menor); para un sistema: PASO: x, y | ... | resuelve([ec1, ec2], [x, y]) | ...; "
    "deriva(f, x), integra(f, x, a, b), limite(f, x, a), sumatorio(f, k, a, b). La incognita de resuelve o la variable de deriva/integra "
    "debe ser una letra que no sea DATO ni PASO.\n"
    "4. Simbolos: letras y cifras, sin espacios ni tildes (h, v0, t1, alpha, Ec). No uses pi, e, i ni nombres de funciones.\n"
    "5. COMPRUEBA: al menos una comprobacion de verdad, como igualdad: sustituir la solucion en la ecuacion o ley de partida, o llegar por "
    "otro camino (g*t^2/2 = h; v^2 = 2*g*h).\n"
    "6. Unidades (SOMA_466): pon la unidad de cada DATO y PASO con simbolos (m, s, kg, m/s, m/s^2, N, J, W, Pa, A, V, ohm, K, mol, o las del "
    "enunciado: km/h, min, g, cm, %); SOMA comprueba que cada formula da la unidad de su paso y que no se mezclan unidades sin convertir.\n"
    "7. Si el problema no es de matematicas o fisica, responde solo: TIPO: no es un problema";
const char *const PB_SIS_RESP =
    "Eres el profesor de SOMA. La calculadora exacta ya ha resuelto el problema. Escribe la RESPUESTA DEFINITIVA para el alumno: de 2 a 5 "
    "frases claras en castellano que respondan exactamente a lo que pide el enunciado, con las unidades y, si ayuda, una frase sobre lo que "
    "significa el resultado. NO ESCRIBAS CIFRAS de resultados: para cada valor escribe su simbolo entre llaves ({t}, {v}) y SOMA pondra el "
    "valor calculado (con su unidad). Si alguna comprobacion no se cumple, dilo. Sin listas ni titulos ni markdown.";
static volatile int g_cancela;
#ifndef WEB_HOST_TEST
static int modelo_soma(const char *sis, const char *pet, char *resp, uint32_t cap);
#endif
static int pide(struct pb *P, const char *sis, const char *pet, char *resp, uint32_t cap)
{
    P->llamadas++;
    pb_modelo_fn m = pb_modelo;
#ifndef WEB_HOST_TEST
    if (!m) m = modelo_soma;
#endif
    if (!m) { cpy(resp, "no hay modelo de lenguaje", cap); return 0; }
    return m(sis, pet, resp, cap);
}
#define RESP (24u * 1024u)
int pb_resuelve(struct pb *P, const char *enun)
{
    uint32_t t0 = 0;
    for (uint32_t z = 0; z < sizeof *P; z++) ((uint8_t *)P)[z] = 0;
    cpy(P->enun, enun, sizeof P->enun); recorta(P->enun);
    char *r = (char *)kmalloc(RESP), *pr = (char *)kmalloc(RESP), *fallos = (char *)kmalloc(4096);
    if (!r || !pr || !fallos) { if (r) kfree(r); if (pr) kfree(pr); if (fallos) kfree(fallos); cpy(P->err, "sin memoria", sizeof P->err); P->fase = PB_FALLO; publica(P); return -1; }
    (void)t0;
    int ok = -1;
    /* 1-4: el plan */
    P->fase = PB_PLANTEANDO; publica(P);
    pr[0] = 0; cat(pr, "ENUNCIADO:\n", RESP); cat(pr, P->enun, RESP); cat(pr, "\n", RESP);
    if (!pide(P, PB_SIS_PLAN, pr, r, RESP)) { cpy(P->err, "la IA no ha contestado: ", sizeof P->err); cat(P->err, r, sizeof P->err); goto fin; }
    if (g_cancela) { cpy(P->err, "cancelado", sizeof P->err); goto fin; }
    pb_lee_plan(P, r);
    if (contiene(P->tipo, "no es un problema")) { cpy(P->err, "la IA dice que no es un problema de matematicas o fisica", sizeof P->err); goto fin; }
    int unidades_dichas = 0;
    for (int ronda = 0;; ronda++) {
        publica(P);
        int nf = pb_valida(P, fallos, 4096);
        int fallo_calc = -1;
        if (!nf) {                                                     /* SOMA_466: las unidades, una vez (si siguen mal, se avisa) */
            int nu = pb_unidades(P, fallos, 4096);
            publica(P);
            if (nu && !unidades_dichas && ronda < 2) { unidades_dichas = 1; nf = -1; }
            else fallos[0] = 0;
        }
        if (!nf) {
            fallo_calc = pb_calcula(P);
            if (fallo_calc == -1) break;                           /* todo calculado */
            fallos[0] = 0;
            if (fallo_calc <= -2) { int d = -2 - fallo_calc; cat(fallos, "- el DATO ", 4096); cat(fallos, P->d[d].sim, 4096); cat(fallos, " (", 4096); cat(fallos, P->d[d].val, 4096); cat(fallos, ") da error en la calculadora: ", 4096); cat(fallos, P->d[d].err, 4096); cat(fallos, "\n", 4096); }
            else { cat(fallos, "- el PASO ", 4096); catn(fallos, fallo_calc + 1, 4096); cat(fallos, " (", 4096); cat(fallos, P->p[fallo_calc].sim, 4096); cat(fallos, " = ", 4096); cat(fallos, P->p[fallo_calc].expr, 4096); cat(fallos, ") da error en la calculadora: ", 4096); cat(fallos, P->p[fallo_calc].err, 4096); cat(fallos, "\n", 4096); }
        }
        if (ronda >= 2 || g_cancela) {
            cpy(P->err, nf > 0 ? "el plan de la IA sigue teniendo fallos" : "un paso no se puede calcular", sizeof P->err);
            cpy(P->aviso, fallos, sizeof P->aviso);
            goto fin;
        }
        /* se le devuelve al modelo con los fallos exactos */
        P->rondas++; P->fase = PB_CORRIGIENDO; publica(P);
        pr[0] = 0;
        cat(pr, "ENUNCIADO:\n", RESP); cat(pr, P->enun, RESP);
        cat(pr, "\n\nTU PLAN:\n", RESP); cat(pr, r, RESP);
        cat(pr, "\n\nFALLOS QUE HAY QUE CORREGIR:\n", RESP); cat(pr, fallos, RESP);
        cat(pr, "\nDevuelve el plan COMPLETO corregido, con el mismo formato (TIPO, OBJETIVO, PLANTEAMIENTO, DATO, INCOGNITA, PASO, COMPRUEBA).", RESP);
        char *r2 = (char *)kmalloc(RESP);
        if (!r2) { cpy(P->err, "sin memoria", sizeof P->err); goto fin; }
        int bien = pide(P, PB_SIS_PLAN, pr, r2, RESP);
        if (!bien) { kfree(r2); cpy(P->err, "la IA no ha contestado al corregir el plan", sizeof P->err); goto fin; }
        cpy(r, r2, RESP); kfree(r2);
        pb_lee_plan(P, r);
        P->fase = PB_PLANTEANDO;
    }
    pb_figuras(P);                                                  /* SOMA_465: las graficas y figuras, con los resultados */
    /* 6: comprobar */
    pb_comprueba(P);
    for (int d = 0; d < P->nd; d++) if (P->d[d].supuesto) { if (!P->aviso[0]) cpy(P->aviso, "Datos que no est\303\241n en el enunciado: ", sizeof P->aviso); else cat(P->aviso, ", ", sizeof P->aviso); cat(P->aviso, P->d[d].sim, sizeof P->aviso); }
    if (P->ud_mal) { if (P->aviso[0]) cat(P->aviso, ". ", sizeof P->aviso); cat(P->aviso, "Las unidades no cuadran en ", sizeof P->aviso); catn(P->aviso, P->ud_mal, sizeof P->aviso); cat(P->aviso, P->ud_mal == 1 ? " sitio" : " sitios", sizeof P->aviso); }
    { int mal = 0; for (int k = 0; k < P->nc; k++) if (P->c[k].est != 1) mal++; if (mal) { if (P->aviso[0]) cat(P->aviso, ". ", sizeof P->aviso); catn(P->aviso, mal, sizeof P->aviso); cat(P->aviso, mal == 1 ? " comprobaci\303\263n no se cumple." : " comprobaciones no se cumplen.", sizeof P->aviso); } }
    /* 7: la respuesta */
    P->fase = PB_REDACTANDO; publica(P);
    pr[0] = 0;
    cat(pr, "ENUNCIADO:\n", RESP); cat(pr, P->enun, RESP);
    cat(pr, "\n\nOBJETIVO: ", RESP); cat(pr, P->obj, RESP);
    cat(pr, "\n\nRESULTADOS DE LA CALCULADORA (usa {simbolo}, no escribas las cifras):\n", RESP);
    for (int k = 0; k < P->np; k++) {
        char v[700]; pb_valor(P, k, 0, v, sizeof v);
        cat(pr, "{", RESP); cat(pr, P->p[k].sim, RESP); cat(pr, "} = ", RESP); cat(pr, P->p[k].que, RESP); cat(pr, ": ", RESP); cat(pr, v, RESP); cat(pr, "\n", RESP);
    }
    cat(pr, "\nCOMPROBACIONES: ", RESP);
    for (int k = 0; k < P->nc; k++) { cat(pr, P->c[k].que[0] ? P->c[k].que : P->c[k].expr, RESP); cat(pr, P->c[k].est == 1 ? " (se cumple); " : " (NO se cumple); ", RESP); }
    int puesta = 0;
    for (int intento = 0; intento < 2 && !g_cancela; intento++) {
        if (!pide(P, PB_SIS_RESP, pr, r, RESP)) break;
        if (!pb_pon_respuesta(P, r, fallos, 4096)) { puesta = 1; break; }
        cat(pr, "\n\nAVISO: ", RESP); cat(pr, fallos, RESP);
    }
    if (!puesta) pb_respuesta_basica(P);
    ok = 0;
    P->fase = PB_HECHO;
fin:
    if (ok) P->fase = PB_FALLO;
    publica(P);
    kfree(r); kfree(pr); kfree(fallos);
    return ok;
}

/* ---------------------------------------------------------------- el cuaderno */
struct md { char *o; uint32_t cap, k; };
static void w(struct md *m, const char *s) { while (s && *s) { if (m->k + 1 < m->cap) m->o[m->k++] = *s; s++; } if (m->cap) m->o[m->k < m->cap ? m->k : m->cap - 1] = 0; }
static void wn(struct md *m, int v) { char t[16]; t[0] = 0; catn(t, v, sizeof t); w(m, t); }
static void wtex(struct md *m, const char *e) { char t[1600]; mt_tex(e, t, sizeof t, 0, 0); w(m, t); }
static void wtxt(struct md *m, const char *s)                       /* texto del modelo dentro de Markdown: sin que rompa tablas */
{
    for (; s && *s; s++) { char c[2] = { *s == '|' ? '/' : *s == '\n' ? ' ' : *s, 0 }; w(m, c); }
}
struct sust_u { const struct pb *P; int hasta; char buf[8][200]; int nb; int aprox; };
static const char *sust(const char *nom, void *u)
{
    struct sust_u *S = (struct sust_u *)u;
    for (int k = 0; k < S->P->nd; k++) if (eq(S->P->d[k].sim, nom)) return S->P->d[k].val;
    for (int k = 0; k < S->hasta; k++) {
        const struct pb_paso *p = &S->P->p[k];
        if (!eq(p->sim, nom) || p->est != 1) continue;
        if (S->nb >= 8) return 0;
        char *b = S->buf[S->nb++];
        /* con unidades (fisica), el decimal; sin ellas, el exacto si es corto */
        int exacto = solo_numero(p->res) ? sl(p->res) <= 12 : (!p->uni[0] && sl(p->res) <= 20);
        if (exacto || !p->aprox[0]) cpy(b, p->res, 200);
        else { decimal4(p->aprox, b, 200); S->aprox = 1; }
        return b;
    }
    return 0;
}
static int usa_simbolos(const struct pb *P, const char *e)
{
    for (uint32_t i = 0; e[i]; i++) {
        if (!letra((unsigned char)e[i]) || (i && (letra((unsigned char)e[i - 1]) || cifra(e[i - 1])))) continue;
        uint32_t a = i; while (letra((unsigned char)e[i]) || cifra(e[i])) i++;
        char nom[40]; cpyn(nom, e + a, i - a, sizeof nom);
        if (e[i] != '(' && definido(P, nom, P->np)) return 1;
        if (!e[i]) break;
    }
    return 0;
}
uint32_t pb_cuaderno(const struct pb *P, char *o, uint32_t cap) { return pb_cuaderno_ex(P, o, cap, 1); }
uint32_t pb_cuaderno_ex(const struct pb *P, char *o, uint32_t cap, int imagenes)
{
    struct md M = { o, cap, 0 }; struct md *m = &M;
    if (cap) o[0] = 0;
    int f = P->fase;
    int calc_hecho = f >= PB_COMPROBANDO && f != PB_FALLO;
    /* 1 */
    w(m, "### 1 \302\267 Planteamiento\n\n");
    if (P->tipo[0]) { w(m, "**"); wtxt(m, P->tipo); w(m, "**"); if (P->obj[0]) w(m, "  \n"); }
    if (P->obj[0]) { w(m, "*Se pide:* "); wtxt(m, P->obj); }
    if (P->tipo[0] || P->obj[0]) w(m, "\n\n");
    if (P->plan[0]) { wtxt(m, P->plan); w(m, "\n\n"); }
    if (!P->tipo[0] && !P->obj[0] && !P->plan[0]) w(m, (f == PB_PLANTEANDO) ? "*La IA est\303\241 leyendo el enunciado\342\200\246*\n\n" : "\342\200\224\n\n");
    /* 2 */
    w(m, "### 2 \302\267 Datos del enunciado\n\n");
    if (P->nd) {
        w(m, "| | Qu\303\251 es | Valor |\n|:-:|:--|--:|\n");
        for (int k = 0; k < P->nd; k++) {
            const struct pb_dato *d = &P->d[k];
            char s[80]; mt_tex_nombre(d->sim, s, sizeof s);
            w(m, "| $"); w(m, s); w(m, "$ | "); wtxt(m, d->que); if (d->supuesto) w(m, " *(no est\303\241 en el enunciado)*");
            w(m, " | $"); char v[300]; mt_tex(d->val, v, sizeof v, 0, 0); w(m, v); char u[120]; unidad_tex(d->uni, u, sizeof u); w(m, u); w(m, "$");
            if (d->est == 1) w(m, " \342\234\223"); else if (d->est == -1) w(m, " \303\227");
            w(m, " |\n");
        }
        w(m, "\n");
    } else w(m, f <= PB_CORRIGIENDO ? "*\342\200\246*\n\n" : "\342\200\224\n\n");
    if (P->ni) {
        w(m, "*Inc\303\263gnitas:* ");
        for (int k = 0; k < P->ni; k++) { char s[80]; mt_tex_nombre(P->in[k].sim, s, sizeof s); if (k) w(m, ", "); w(m, "$"); w(m, s); w(m, "$"); if (P->in[k].que[0]) { w(m, " ("); wtxt(m, P->in[k].que); w(m, ")"); } }
        w(m, "\n\n");
    }
    /* 3 */
    w(m, "### 3 \302\267 Plan de resoluci\303\263n\n\n");
    for (int k = 0; k < P->np; k++) {
        const struct pb_paso *p = &P->p[k];
        wn(m, k + 1); w(m, ". "); if (p->que[0]) { wtxt(m, p->que); w(m, ": "); }
        char s[120]; s[0] = 0;
        int multi = 0; for (const char *q = p->sim; *q; q++) if (*q == ',') multi = 1;
        if (!multi) mt_tex_nombre(p->sim, s, sizeof s); else { char t[100]; mt_tex_texto(p->sim, t, sizeof t); cpy(s, t, sizeof s); }
        w(m, "$"); w(m, s); w(m, " = "); wtex(m, p->expr); w(m, "$\n");
    }
    if (!P->np) w(m, f <= PB_CORRIGIENDO ? "*\342\200\246*\n" : "\342\200\224\n");
    w(m, "\n");
    /* 4 */
    w(m, "### 4 \302\267 C\303\263mo se comprobar\303\241\n\n");
    for (int k = 0; k < P->nc; k++) { wn(m, k + 1); w(m, ". "); if (P->c[k].que[0]) { wtxt(m, P->c[k].que); w(m, ": "); } w(m, "$"); wtex(m, P->c[k].expr); w(m, "$\n"); }
    if (!P->nc) w(m, f <= PB_CORRIGIENDO ? "*\342\200\246*\n" : "\342\200\224\n");
    w(m, "\n");
    if (f == PB_CORRIGIENDO) { w(m, "> *El plan ten\303\255a fallos: la IA lo est\303\241 corrigiendo (ronda "); wn(m, P->rondas); w(m, ").*\n\n"); }
    /* 5 */
    w(m, "### 5 \302\267 C\303\241lculo con la calculadora exacta\n\n");
    if (f >= PB_DATOS && f != PB_CORRIGIENDO) {
        for (int k = 0; k < P->np; k++) {
            const struct pb_paso *p = &P->p[k];
            if (!p->est) continue;
            w(m, "**Paso "); wn(m, k + 1); w(m, "**"); if (p->que[0]) { w(m, " \302\267 "); wtxt(m, p->que); }
            if (p->est == 2) { w(m, " \342\200\224 *calculando\342\200\246*\n\n"); continue; }
            w(m, "\n\n");
            int multi = 0; for (const char *q = p->sim; *q; q++) if (*q == ',') multi = 1;
            if (p->est == -1) { w(m, "\303\227 La calculadora no ha podido: "); wtxt(m, p->err); w(m, "\n\n"); continue; }
            if (multi || pref(p->expr, "resuelve(")) {
                w(m, "$$"); wtex(m, p->expr); w(m, "$$\n\n");
                if (p->sols[0]) { w(m, "Soluciones: $"); wtex(m, p->sols); w(m, "$"); if (p->nota[0]) { w(m, " \342\200\224 "); wtxt(m, p->nota); } w(m, "\n\n"); }
                w(m, "$$"); if (!multi) { char s[80]; mt_tex_nombre(p->sim, s, sizeof s); w(m, s); w(m, " = "); } { char v[800]; pb_valor(P, k, 1, v, sizeof v); w(m, v); } w(m, "$$\n\n");
                continue;
            }
            char s[80]; mt_tex_nombre(p->sim, s, sizeof s);
            w(m, "$$"); w(m, s); w(m, " = "); wtex(m, p->expr);
            int aprox = 0;
            if (usa_simbolos(P, p->expr)) {
                struct sust_u *U = (struct sust_u *)kmalloc(sizeof *U);
                if (U) { U->P = P; U->hasta = k; U->nb = 0; U->aprox = 0; char t[1600]; if (!mt_tex(p->expr, t, sizeof t, sust, U)) { aprox = U->aprox; w(m, aprox ? " \\approx " : " = "); w(m, t); } kfree(U); }
            }
            char v[800];
            if (aprox && p->aprox[0]) {                              /* con decimales metidos: el resultado, tambien en decimal */
                char d4[64], n[96], u[120]; decimal4(p->aprox, d4, sizeof d4); mt_tex_numero(d4, n, sizeof n); unidad_tex(p->uni, u, sizeof u);
                cpy(v, n, sizeof v); cat(v, u, sizeof v); w(m, " \\approx "); w(m, v);
                if (!solo_numero(p->res)) { char t[700]; mt_tex(p->res, t, sizeof t, 0, 0); w(m, "\\qquad \\text{(exacto: }"); w(m, t); w(m, "\\text{)}"); }
            } else { pb_valor(P, k, 1, v, sizeof v); w(m, " = "); w(m, v); }
            w(m, "$$\n\n");
            if (p->nota[0]) { w(m, "*"); wtxt(m, p->nota); w(m, "*\n\n"); }
            if (p->uest == 1) { w(m, "*Unidades:* \342\234\223 "); { char un[64]; unidad_txt(p->umsg, un, sizeof un); wtxt(m, un); } w(m, "\n\n"); }      /* SOMA_466 */
            else if (p->uest == -1) { w(m, "**Unidades:** \303\227 "); wtxt(m, p->umsg); w(m, "\n\n"); }
        }
        if (f == PB_DATOS) w(m, "*Pasando los datos a la calculadora\342\200\246*\n\n");
        if (imagenes && f >= PB_COMPROBANDO && f != PB_FALLO) {          /* SOMA_465: lo que dibuja la calculadora */
            int hay = 0;
            for (int k = 0; k < P->ng; k++) if (P->g[k].ok) hay = 1;
            for (int k = 0; k < P->nfg; k++) if (P->fg[k].ok) hay = 1;
            if (hay) w(m, "**La calculadora lo dibuja**\n\n");
            for (int k = 0; k < P->ng; k++) if (P->g[k].ok) {
                w(m, "![");
                if (P->g[k].tit[0]) wtxt(m, P->g[k].tit); else { w(m, "y = "); wtxt(m, P->g[k].f); }
                w(m, "](pbfig:g"); wn(m, k); w(m, ")\n\n");
                w(m, "*$y = "); wtex(m, P->g[k].f); w(m, "$"); if (P->g[k].tit[0]) { w(m, " \302\267 "); wtxt(m, P->g[k].tit); } w(m, "*\n\n");
            }
            for (int k = 0; k < P->nfg; k++) if (P->fg[k].ok) {
                w(m, "![");
                wtxt(m, P->fg[k].tit);
                w(m, "](pbfig:f"); wn(m, k); w(m, ")\n\n");
                if (P->fg[k].tit[0]) { w(m, "*"); wtxt(m, P->fg[k].tit); w(m, "*\n\n"); }
            }
        }
    } else w(m, "*Cuando el plan est\303\251 listo, cada paso se calcula aqu\303\255.*\n\n");
    /* 6 */
    w(m, "### 6 \302\267 Comprobaci\303\263n\n\n");
    if (f >= PB_COMPROBANDO && f != PB_FALLO) {
        for (int k = 0; k < P->nc; k++) {
            const struct pb_comp *c = &P->c[k];
            if (!c->est) continue;
            w(m, c->est == 1 ? "\342\234\223 " : c->est == 2 ? "\342\200\246 " : "\303\227 ");
            if (c->que[0]) { wtxt(m, c->que); w(m, ": "); }
            w(m, "$"); wtex(m, c->expr); w(m, "$");
            w(m, c->est == 1 ? " \342\200\224 **se cumple**" : c->est == -1 ? " \342\200\224 **no se cumple**" : c->est == -2 ? " \342\200\224 no se pudo comprobar" : " \342\200\224 *comprobando\342\200\246*");
            if (c->det[0] && c->est != 1) { w(m, " ("); wtxt(m, c->det); w(m, ")"); }
            w(m, "\n\n");
        }
        if (!P->nc) w(m, "\342\200\224\n\n");
        if (P->ud_bien || P->ud_mal) {                                 /* SOMA_466: el analisis dimensional, de SOMA */
            w(m, P->ud_mal ? "\303\227 " : "\342\234\223 ");
            w(m, "An\303\241lisis dimensional (lo hace SOMA, sin IA): ");
            if (!P->ud_mal) { w(m, "las unidades cuadran en "); wn(m, P->ud_bien); w(m, P->ud_bien == 1 ? " sitio" : " sitios"); w(m, " \342\200\224 **se cumple**"); }
            else { w(m, "**no cuadran en "); wn(m, P->ud_mal); w(m, P->ud_mal == 1 ? " sitio**" : " sitios**"); }
            w(m, "\n\n");
        }
    } else w(m, calc_hecho ? "\n" : "*Despu\303\251s del c\303\241lculo.*\n\n");
    /* 7 */
    w(m, "### 7 \302\267 Respuesta\n\n");
    if (f == PB_HECHO && P->resp[0]) { w(m, "> "); for (const char *q = P->resp; *q; q++) { char c[2] = { *q, 0 }; w(m, c); if (*q == '\n' && q[1]) w(m, "> "); } w(m, "\n\n"); }
    else if (f == PB_REDACTANDO) w(m, "*La IA est\303\241 redactando la respuesta con los resultados de la calculadora\342\200\246*\n\n");
    else if (f == PB_FALLO) { w(m, "\303\227 No se ha podido resolver: "); wtxt(m, P->err); w(m, ".\n\n"); if (P->aviso[0]) { w(m, "```\n"); w(m, P->aviso); w(m, "\n```\n\n"); } }
    else w(m, "*Al final.*\n\n");
    if (f == PB_HECHO && P->aviso[0]) { w(m, "*Aviso:* "); wtxt(m, P->aviso); w(m, "\n\n"); }
    return m->k;
}

/* ---------------------------------------------------------------- en un hilo */
char pb_vivo_txt[8192];
volatile uint32_t pb_vivo_n;
static char g_pen[2048]; static volatile uint32_t g_pen_n;
static struct pb *g_trab, *g_pub;
static volatile uint32_t g_seq;
static volatile int g_ocupado;
static char g_enun[PB_ENUN];
static uint64_t g_t0;
static volatile uint32_t *g_vivo_np, *g_pen_np;                     /* en el nucleo: los contadores del streaming */
static uint32_t vivo_n(void) { return g_vivo_np ? *g_vivo_np : pb_vivo_n; }
static uint32_t pen_n(void) { return g_pen_np ? *g_pen_np : g_pen_n; }
#ifdef WEB_HOST_TEST
#include <time.h>
static uint64_t ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u; }
void thread_sleep(uint32_t ms);
struct tcb; typedef void (*thread_func_t)(void *);
struct tcb *thread_create(const char *name, thread_func_t entry, void *arg);
#else
#include "idt.h"
#include "thread.h"
static uint64_t ahora(void) { return timer_get_uptime_ms(); }
#endif
static void publica(struct pb *P)
{
    P->ver++;
    if (P != g_pub_de || !g_pub) return;
    P->ms_total = (uint32_t)(ahora() - g_t0);
    __sync_fetch_and_add(&g_seq, 1); __sync_synchronize();
    uint8_t *d = (uint8_t *)g_pub; const uint8_t *s = (const uint8_t *)P; for (uint32_t i = 0; i < sizeof *P; i++) d[i] = s[i];
    __sync_synchronize(); __sync_fetch_and_add(&g_seq, 1);
}
static void pausa(void) { if (pb_pausa_ms && g_pub_de) thread_sleep(pb_pausa_ms); }
static int prepara(const char *enun)
{
    if (__sync_lock_test_and_set(&g_ocupado, 1)) return -1;
    if (!g_trab) g_trab = (struct pb *)kmalloc(sizeof *g_trab);
    if (!g_pub) { g_pub = (struct pb *)kmalloc(sizeof *g_pub); if (g_pub) { uint8_t *z = (uint8_t *)g_pub; for (uint32_t i = 0; i < sizeof *g_pub; i++) z[i] = 0; } }
    if (!g_trab || !g_pub) { g_ocupado = 0; return -1; }
    cpy(g_enun, enun, sizeof g_enun);
    pb_vivo_n = 0; pb_vivo_txt[0] = 0; g_pen_n = 0; g_pen[0] = 0; g_cancela = 0; g_vivo_np = 0; g_pen_np = 0;
    g_t0 = ahora();
    g_pub_de = g_trab;
    return 0;
}
static void hilo(void *a) { (void)a; (void)pb_resuelve(g_trab, g_enun); g_ocupado = 0; }
int problema_pide(const char *enun)
{
    if (prepara(enun)) return -1;
    g_pub->fase = PB_PLANTEANDO; cpy(g_pub->enun, enun, sizeof g_pub->enun); g_pub->ver++;
    if (!thread_create("problema", hilo, 0)) { g_ocupado = 0; return -1; }
    return 0;
}
int problema_resuelve_aqui(const char *enun)
{
    if (prepara(enun)) return -1;
    int r = pb_resuelve(g_trab, g_enun);
    g_ocupado = 0;
    return r;
}
int problema_ocupado(void) { return g_ocupado; }
void problema_cancela(void) { g_cancela = 1; }
uint32_t problema_segundos(void) { return g_ocupado ? (uint32_t)((ahora() - g_t0) / 1000u) : 0; }
int problema_vista(struct pb *c, uint32_t ver_visto)
{
    (void)ver_visto;
    if (!g_pub) return 0;
    uint32_t s1 = g_seq; __sync_synchronize();
    if (s1 & 1) return 0;
    uint8_t *d = (uint8_t *)c; const uint8_t *s = (const uint8_t *)g_pub; for (uint32_t i = 0; i < sizeof *c; i++) d[i] = s[i];
    __sync_synchronize();
    if (g_seq != s1) return 0;
    /* mientras el modelo escribe el plan, lo que va llegando */
    if ((c->fase == PB_PLANTEANDO || c->fase == PB_CORRIGIENDO) && vivo_n() && c->np == 0) {
        static char t[8192]; uint32_t n = vivo_n(); if (n > sizeof t - 1) n = sizeof t - 1;
        for (uint32_t i = 0; i < n; i++) t[i] = pb_vivo_txt[i];
        t[n] = 0;
        pb_lee_plan(c, t);
    }
    return 1;
}
const char *problema_pensando(void)
{
    static char t[200];
    uint32_t n = pen_n(); if (!n) return "";
    if (n > sizeof g_pen) n = sizeof g_pen;
    uint32_t a = n; while (a > 0 && g_pen[a - 1] != '\n' && n - a < 150) a--;
    while (a < n && g_pen[a] == ' ') a++;
    uint32_t k = 0; for (uint32_t i = a; i < n && k + 1 < sizeof t; i++) t[k++] = g_pen[i];
    t[k] = 0;
    return t;
}

#ifndef WEB_HOST_TEST
/* ---------------------------------------------------------------- el modelo de verdad (con lo que va llegando) */
#include "llm.h"
#include "llm_vivo.h"
#include "llm_proto.h"
#include "inv_tema.h"
static int modelo_soma(const char *sis, const char *pet, char *resp, uint32_t cap)
{
    llm_trace_tag("problema");
    static struct llm_vivo v;
    v.txt = pb_vivo_txt; v.cap = sizeof pb_vivo_txt; v.n = 0; v.pen = g_pen; v.pcap = sizeof g_pen; v.pn = 0; v.vivo = 0; v.ver = 0;
    pb_vivo_n = 0; g_vivo_np = &v.n; g_pen_np = &v.pn;
    llm_vivo_pon(&v);
    struct llm_msg msg = { LLM_ROL_USER, pet };
    resp[0] = 0;
    int ok = llm_chat_hist(sis, &msg, 1, 0, 0, 4000, resp, cap, 300000u, &g_cancela);
    llm_vivo_pon(0);
    if (ok == 1 && it_sin_razonamiento(resp) == 0) { ok = 0; cpy(resp, LLM_SOLO_RAZONAMIENTO, cap); }   /* SOMA_565_IA_SIN_RAZONAR: que diga lo que pasa */
    else if (ok != 1) cpy(resp, llm_last_error[0] ? llm_last_error : "el modelo de lenguaje no ha contestado (mira Ajustes > Inteligencia artificial)", cap);
    return ok == 1;
}
#endif
#ifdef WEB_HOST_TEST
struct pb *pb_prueba_pub(void);
struct pb *pb_prueba_pub(void) { return g_pub; }
#endif

#ifndef WEB_HOST_TEST
/* ---------------------------------------------------------------- desde el orbe (el matematico) */
int gui_is_running(void);
void gui_open_problema(const char *enun);
int problema_orbe(const char *mision, char *out, uint32_t cap)
{
    if (cap) out[0] = 0;
    if (problema_ocupado()) return -1;
    if (gui_is_running()) gui_open_problema(mision);
    int r = problema_resuelve_aqui(mision);
    struct pb *V = (struct pb *)kmalloc(sizeof *V);
    if (!V) return -1;
    if (!problema_vista(V, 0) || r || V->fase != PB_HECHO) { kfree(V); return -1; }
    cpy(out, V->resp, cap);
    cat(out, "\n\n**Pasos** (todas las cuentas, con la calculadora exacta de SOMA):", cap);
    for (int k = 0; k < V->np; k++) {
        char v[700]; pb_valor(V, k, 1, v, sizeof v);
        char e[800]; mt_tex(V->p[k].expr, e, sizeof e, 0, 0);
        char s[80]; mt_tex_nombre(V->p[k].sim, s, sizeof s);
        cat(out, "\n- ", cap); if (V->p[k].que[0]) { cat(out, V->p[k].que, cap); cat(out, ": ", cap); }
        cat(out, "$", cap); if (!pref(V->p[k].expr, "resuelve(")) { cat(out, s, cap); cat(out, " = ", cap); cat(out, e, cap); cat(out, " = ", cap); } else { cat(out, s, cap); cat(out, " = ", cap); } cat(out, v, cap); cat(out, "$", cap);
    }
    int bien = 0; for (int k = 0; k < V->nc; k++) if (V->c[k].est == 1) bien++;
    if (V->nc) { cat(out, "\n\nComprobaci\303\263n: ", cap); catn(out, bien, cap); cat(out, " de ", cap); catn(out, V->nc, cap); cat(out, bien == V->nc ? " se cumplen." : " se cumplen (mira la Calculadora).", cap); }
    if (gui_is_running()) cat(out, "\n\nLo tienes paso a paso en la Calculadora (modo Problemas).", cap);
    kfree(V);
    return 1;
}
#endif

/* ---------------------------------------------------------------- SOMA_465_PROBLEMAS_MAQUETA: el documento LaTeX */
static void wl(struct md *m, const char *s) { char t[1200]; mt_tex_texto(s ? s : "", t, sizeof t); w(m, t); }
/* texto con **negrita** y $formulas$ (lo que escribe la respuesta) */
static void wl_md(struct md *m, const char *s)
{
    int neg = 0;
    for (const char *q = s; q && *q; ) {
        if (q[0] == '$') {                                             /* la formula tal cual */
            const char *e = q + 1; while (*e && *e != '$') e++;
            if (*e) { for (const char *z = q; z <= e; z++) { char c[2] = { *z, 0 }; w(m, c); } q = e + 1; continue; }
        }
        if (q[0] == '*' && q[1] == '*') { w(m, neg ? "}" : "\\textbf{"); neg = !neg; q += 2; continue; }
        if (q[0] == '\n') { w(m, q[1] == '\n' ? "\n\n" : " "); q += (q[1] == '\n') ? 2 : 1; continue; }
        char c[2] = { *q, 0 }; char t[24]; mt_tex_texto(c, t, sizeof t); w(m, t); q++;
    }
    if (neg) w(m, "}");
}
uint32_t pb_latex(const struct pb *P, char *o, uint32_t cap, const char *(*imagen)(int i, void *u), void *u)
{
    struct md M = { o, cap, 0 }; struct md *m = &M;
    if (cap) o[0] = 0;
    w(m, "\\documentclass{article}\n\\usepackage[utf8]{inputenc}\n\\usepackage{amsmath}\n\\usepackage{graphicx}\n");
    w(m, "\\title{Problema resuelto paso a paso}\n\\author{SOMA \302\267 Calculadora (todas las cuentas con la calculadora exacta)}\n\\date{\\today}\n");
    w(m, "\\begin{document}\n\\maketitle\n\n");
    w(m, "\\section*{Enunciado}\n"); wl(m, P->enun); w(m, "\n\n");
    w(m, "\\section*{1. Planteamiento}\n");
    if (P->tipo[0]) { w(m, "\\textbf{"); wl(m, P->tipo); w(m, "}\\\\\n"); }
    if (P->obj[0]) { w(m, "\\emph{Se pide:} "); wl(m, P->obj); w(m, "\n\n"); }
    if (P->plan[0]) { wl(m, P->plan); w(m, "\n\n"); }
    w(m, "\\section*{2. Datos del enunciado}\n");
    if (P->nd) {
        w(m, "\\begin{center}\n\\begin{tabular}{|c|l|r|}\n\\hline\n\\textbf{S\303\255mbolo} & \\textbf{Qu\303\251 es} & \\textbf{Valor} \\\\\n\\hline\n");
        for (int k = 0; k < P->nd; k++) {
            const struct pb_dato *d = &P->d[k];
            char s[80], v[300], un[120]; mt_tex_nombre(d->sim, s, sizeof s); mt_tex(d->val, v, sizeof v, 0, 0); unidad_tex(d->uni, un, sizeof un);
            w(m, "$"); w(m, s); w(m, "$ & "); wl(m, d->que); if (d->supuesto) w(m, " (no est\303\241 en el enunciado)"); w(m, " & $"); w(m, v); w(m, un); w(m, "$ \\\\\n");
        }
        w(m, "\\hline\n\\end{tabular}\n\\end{center}\n\n");
    }
    if (P->ni) {
        w(m, "\\emph{Inc\303\263gnitas:} ");
        for (int k = 0; k < P->ni; k++) { char s[80]; mt_tex_nombre(P->in[k].sim, s, sizeof s); if (k) w(m, ", "); w(m, "$"); w(m, s); w(m, "$"); if (P->in[k].que[0]) { w(m, " ("); wl(m, P->in[k].que); w(m, ")"); } }
        w(m, ".\n\n");
    }
    w(m, "\\section*{3. Plan de resoluci\303\263n}\n\\begin{enumerate}\n");
    for (int k = 0; k < P->np; k++) {
        const struct pb_paso *p = &P->p[k];
        w(m, "\\item "); if (p->que[0]) { wl(m, p->que); w(m, ": "); }
        int multi = 0; for (const char *q = p->sim; *q; q++) if (*q == ',') multi = 1;
        char s[120]; if (!multi) mt_tex_nombre(p->sim, s, sizeof s); else mt_tex_texto(p->sim, s, sizeof s);
        w(m, "$"); w(m, s); w(m, " = "); wtex(m, p->expr); w(m, "$\n");
    }
    w(m, "\\end{enumerate}\n\n");
    if (P->nc) {
        w(m, "\\section*{4. C\303\263mo se comprobar\303\241}\n\\begin{enumerate}\n");
        for (int k = 0; k < P->nc; k++) { w(m, "\\item "); if (P->c[k].que[0]) { wl(m, P->c[k].que); w(m, ": "); } w(m, "$"); wtex(m, P->c[k].expr); w(m, "$\n"); }
        w(m, "\\end{enumerate}\n\n");
    }
    w(m, "\\section*{5. C\303\241lculo con la calculadora exacta}\n");
    for (int k = 0; k < P->np; k++) {
        const struct pb_paso *p = &P->p[k];
        if (p->est != 1) continue;
        w(m, "\\paragraph{Paso "); wn(m, k + 1); w(m, ".} "); if (p->que[0]) wl(m, p->que); w(m, "\n");
        int multi = 0; for (const char *q = p->sim; *q; q++) if (*q == ',') multi = 1;
        char v[800]; pb_valor(P, k, 1, v, sizeof v);
        if (multi || pref(p->expr, "resuelve(")) {
            w(m, "\\[ "); wtex(m, p->expr); w(m, " \\]\n");
            if (p->sols[0]) { w(m, "Soluciones: $"); wtex(m, p->sols); w(m, "$"); if (p->nota[0]) { w(m, " --- "); wl(m, p->nota); } w(m, ".\n"); }
            w(m, "\\[ "); if (!multi) { char s[80]; mt_tex_nombre(p->sim, s, sizeof s); w(m, s); w(m, " = "); } w(m, v); w(m, " \\]\n\n");
            continue;
        }
        char s[80]; mt_tex_nombre(p->sim, s, sizeof s);
        w(m, "\\[ "); w(m, s); w(m, " = "); wtex(m, p->expr);
        int aprox = 0;
        if (usa_simbolos(P, p->expr)) {
            struct sust_u *U = (struct sust_u *)kmalloc(sizeof *U);
            if (U) { U->P = P; U->hasta = k; U->nb = 0; U->aprox = 0; char t[1600]; if (!mt_tex(p->expr, t, sizeof t, sust, U)) { aprox = U->aprox; w(m, aprox ? " \\approx " : " = "); w(m, t); } kfree(U); }
        }
        if (aprox && p->aprox[0]) {
            char d4[64], n[96], un[120]; decimal4(p->aprox, d4, sizeof d4); mt_tex_numero(d4, n, sizeof n); unidad_tex(p->uni, un, sizeof un);
            w(m, " \\approx "); w(m, n); w(m, un); w(m, " \\]\n");
            if (!solo_numero(p->res)) { w(m, "(Valor exacto: $"); wtex(m, p->res); w(m, "$.)\n"); }
        } else { w(m, " = "); w(m, v); w(m, " \\]\n"); }
        if (p->nota[0]) { w(m, "\\emph{"); wl(m, p->nota); w(m, "}\n"); }
        w(m, "\n");
    }
    /* graficas y figuras */
    int nimg = 0;
    for (int k = 0; k < P->ng + P->nfg; k++) {
        int ok = k < P->ng ? P->g[k].ok : P->fg[k - P->ng].ok;
        const char *ruta = ok && imagen ? imagen(k, u) : 0;
        if (!ruta) continue;
        const char *tit = k < P->ng ? P->g[k].tit : P->fg[k - P->ng].tit;
        if (!nimg++) w(m, "\\subsection*{Gr\303\241ficas y figuras}\n");
        w(m, "\\begin{figure}[h]\n\\centering\n\\includegraphics[width=0.8\\textwidth]{"); w(m, ruta); w(m, "}\n\\caption{");
        if (k < P->ng) { w(m, "$y = "); wtex(m, P->g[k].f); w(m, "$"); if (tit[0]) { w(m, ": "); wl(m, tit); } }
        else wl(m, tit);
        w(m, "}\n\\end{figure}\n\n");
    }
    if (P->nc) {
        w(m, "\\section*{6. Comprobaci\303\263n}\n\\begin{itemize}\n");
        for (int k = 0; k < P->nc; k++) {
            const struct pb_comp *c = &P->c[k];
            w(m, "\\item "); if (c->que[0]) { wl(m, c->que); w(m, ": "); }
            w(m, "$"); wtex(m, c->expr); w(m, "$ --- ");
            w(m, c->est == 1 ? "\\textbf{se cumple}" : c->est == -1 ? "\\textbf{no se cumple}" : "no se pudo comprobar");
            if (c->det[0] && c->est != 1) { w(m, " ("); wl(m, c->det); w(m, ")"); }
            w(m, ".\n");
        }
        if (P->ud_bien || P->ud_mal) { w(m, "\\item An\303\241lisis dimensional (SOMA): "); if (!P->ud_mal) { w(m, "las unidades cuadran --- \\textbf{se cumple}.\n"); } else { w(m, "\\textbf{las unidades no cuadran en "); wn(m, P->ud_mal); w(m, P->ud_mal == 1 ? " sitio}.\n" : " sitios}.\n"); } }
        w(m, "\\end{itemize}\n\n");
    }
    w(m, "\\section*{7. Respuesta}\n\\begin{quote}\n"); wl_md(m, P->resp); w(m, "\n\\end{quote}\n");
    if (P->aviso[0]) { w(m, "\n\\emph{Aviso:} "); wl(m, P->aviso); w(m, "\n"); }
    w(m, "\n\\end{document}\n");
    return M.k + 1 < cap ? M.k : 0;
}
