/* SOMA_373_MATEMATICO: expresiones: construir, leer, imprimir, simplificar, evaluar y derivar. */
#include "mate_expr.h"
#include "mate.h"

char mt_err[300];
char mt_nota[400];
int  mt_grados;
int mt_error(const char *s) { if (!mt_err[0]) mt_cpy(mt_err, s, sizeof mt_err); return -1; }
void mt_anota(const char *s)
{
    /* sin repetir */
    uint32_t n = mt_slen(s), k = mt_slen(mt_nota);
    for (uint32_t i = 0; i + n <= k; i++) { uint32_t j = 0; while (j < n && mt_nota[i + j] == s[j]) j++; if (j == n) return; }
    if (k) mt_cat(mt_nota, "; ", sizeof mt_nota);
    mt_cat(mt_nota, s, sizeof mt_nota);
}
static int mt_strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
static char *mt_dup(const char *s, uint32_t n) { char *d = (char *)mt_mem(n + 1); if (!d) return (char *)""; for (uint32_t i = 0; i < n; i++) d[i] = s[i]; d[n] = 0; return d; }

/* ---------------------------------------------------------------- construir */
static mt_e *nodo(int t) { mt_e *e = (mt_e *)mt_mem(sizeof *e); uint8_t *b = (uint8_t *)e; for (uint32_t i = 0; i < sizeof *e; i++) b[i] = 0; e->t = (uint8_t)t; return e; }
mt_e *e_num(mt_rac q) { mt_e *e = nodo(E_NUM); e->q = q; return e; }
mt_e *e_int(int64_t v) { return e_num(rac_de(v, 1)); }
mt_e *e_frac(int64_t n, int64_t d) { return e_num(rac_de(n, d)); }
mt_e *e_real(f64 r) { mt_e *e = nodo(E_REAL); e->r = r; return e; }
mt_e *e_const(int c) { mt_e *e = nodo(E_CONST); e->f = (uint8_t)c; return e; }
mt_e *e_var(const char *s) { mt_e *e = nodo(E_VAR); e->s = mt_dup(s, mt_slen(s)); return e; }
mt_e *e_txt(const char *s) { mt_e *e = nodo(E_TXT); e->s = mt_dup(s, mt_slen(s)); return e; }
mt_e *e_inf(int signo) { mt_e *e = nodo(E_INF); e->f = signo < 0 ? 2 : 1; return e; }
mt_e *e_nary(int t, int n) { mt_e *e = nodo(t); e->n = (uint16_t)n; e->a = (mt_e **)mt_mem((uint32_t)(n > 0 ? n : 1) * sizeof(mt_e *)); for (int i = 0; i < n; i++) e->a[i] = 0; return e; }
mt_e *e_fun(int f, int n, mt_e *a0, mt_e *a1) { mt_e *e = e_nary(E_FUN, n); e->f = (uint8_t)f; if (n > 0) e->a[0] = a0; if (n > 1) e->a[1] = a1; return e; }
static mt_e *bin(int t, mt_e *a, mt_e *b) { mt_e *e = e_nary(t, 2); e->a[0] = a; e->a[1] = b; return e; }
mt_e *e_suma(mt_e *a, mt_e *b) { return bin(E_SUMA, a, b); }
mt_e *e_prod(mt_e *a, mt_e *b) { return bin(E_PROD, a, b); }
mt_e *e_pot(mt_e *a, mt_e *b) { return bin(E_POT, a, b); }
mt_e *e_neg(mt_e *a) { return e_prod(e_int(-1), a); }
mt_e *e_resta(mt_e *a, mt_e *b) { return e_suma(a, e_neg(b)); }
mt_e *e_div(mt_e *a, mt_e *b) { return e_prod(a, e_pot(b, e_int(-1))); }
mt_e *e_igual(mt_e *a, mt_e *b) { return bin(E_IGUAL, a, b); }
mt_e *e_lista(int n) { return e_nary(E_LISTA, n); }
mt_e *e_copia(const mt_e *e)
{
    if (mt_pila_llena()) { mt_error("la expresion es demasiado compleja (anidada)"); return (mt_e *)e; }
    mt_e *c = nodo(e->t); *c = *e; c->hecho = 0;
    if (e->n) { c->a = (mt_e **)mt_mem((uint32_t)e->n * sizeof(mt_e *)); for (int i = 0; i < e->n; i++) c->a[i] = e_copia(e->a[i]); }
    return c;
}

/* ---------------------------------------------------------------- mirar */
int e_es_num(const mt_e *e) { return e->t == E_NUM; }
int e_es_int(const mt_e *e, int64_t *v) { return e->t == E_NUM && rac_es_ent(e->q) && ent_a_i64(e->q.n, v); }
int e_es(const mt_e *e, int64_t v) { return e->t == E_NUM && rac_eq_i(e->q, v); }
int e_es_cte(const mt_e *e)
{
    if (e->t == E_VAR || e->t == E_TXT) return 0;
    if (e->t == E_FUN && (e->f == F_NADA || (e->f >= F_ORDENES && e->f != F_EXCEL))) return 0;
    for (int i = 0; i < e->n; i++) if (!e_es_cte(e->a[i])) return 0;
    return 1;
}
int e_tiene(const mt_e *e, const char *x)
{
    if (e->t == E_VAR) return !mt_strcmp(e->s, x);
    if (e->t == E_CONST && e->f == C_I && !mt_strcmp(x, "i")) return 1;
    for (int i = 0; i < e->n; i++) if (e_tiene(e->a[i], x)) return 1;
    return 0;
}
static int rango_e(const mt_e *e)
{
    /* e^x (base constante, exponente con letras) va detras de las variables: x*e^x */
    if (e->t == E_POT && e->a[0]->t == E_CONST && !e_es_cte(e->a[1])) return 7;
    switch (e->t) { case E_NUM: return 0; case E_REAL: return 1; case E_INF: return 2; case E_CONST: return 3; case E_VAR: return 4;
    case E_POT: return 5; case E_PROD: return 6; case E_FUN: return 8; case E_SUMA: return 9; case E_LISTA: return 10; case E_IGUAL: return 11; }
    return 12;
}
static int cmp_n(const mt_e *a, const mt_e *b)
{
    if (a->n != b->n) return a->n < b->n ? -1 : 1;
    for (int i = 0; i < a->n; i++) { int c = e_cmp(a->a[i], b->a[i]); if (c) return c; }
    return 0;
}
int e_cmp(const mt_e *a, const mt_e *b)
{
    if (mt_pila_llena()) { mt_error("la expresion es demasiado compleja (anidada)"); return a == b ? 0 : a < b ? -1 : 1; }
    /* las potencias se ordenan por su base: x, x^2, y */
    { int ra = rango_e(a), rb = rango_e(b); if (ra == 7 || rb == 7) { if (ra != rb) return ra < rb ? -1 : 1; int c = e_cmp(a->a[0], b->a[0]); return c ? c : e_cmp(a->a[1], b->a[1]); } }
    if ((a->t == E_POT) != (b->t == E_POT)) {
        const mt_e *ba = a->t == E_POT ? a->a[0] : a, *bb = b->t == E_POT ? b->a[0] : b;
        int c = e_cmp(ba, bb);
        if (c) return c;
        return a->t == E_POT ? 1 : -1;
    }
    if (a->t != b->t) return rango_e(a) < rango_e(b) ? -1 : 1;
    switch (a->t) {
    case E_NUM: return rac_cmp(a->q, b->q);
    case E_REAL: return a->r == b->r ? 0 : f64_lt(a->r, b->r) ? -1 : 1;
    case E_CONST: case E_INF: return a->f == b->f ? 0 : a->f < b->f ? -1 : 1;
    case E_VAR: case E_TXT: { int c = mt_strcmp(a->s, b->s); return c < 0 ? -1 : c > 0; }
    case E_FUN:
        if (a->f != b->f) return a->f < b->f ? -1 : 1;
        if (a->f == F_NADA || a->f == F_EXCEL) { int c = mt_strcmp(a->s ? a->s : "", b->s ? b->s : ""); if (c) return c < 0 ? -1 : 1; }
        return cmp_n(a, b);
    case E_POT: { int c = e_cmp(a->a[0], b->a[0]); if (c) return c; return e_cmp(a->a[1], b->a[1]); }
    }
    return cmp_n(a, b);
}
int e_eq(const mt_e *a, const mt_e *b) { return !e_cmp(a, b); }
int e_es_matriz(const mt_e *e, int *f, int *c)
{
    if (e->t != E_LISTA || !e->n) return 0;
    int nc = -1;
    for (int i = 0; i < e->n; i++) { if (e->a[i]->t != E_LISTA) return 0; if (nc < 0) nc = e->a[i]->n; else if (nc != e->a[i]->n) return 0; for (int j = 0; j < e->a[i]->n; j++) if (e->a[i]->a[j]->t == E_LISTA) return 0; }
    if (nc <= 0) return 0;
    if (f) *f = e->n;
    if (c) *c = nc;
    return 1;
}
void e_vars(const mt_e *e, const char **v, int *n, int max)
{
    if (e->t == E_VAR) {
        for (int i = 0; i < *n; i++) if (!mt_strcmp(v[i], e->s)) return;
        if (*n < max) {
            /* en orden alfabetico */
            int k = *n; while (k > 0 && mt_strcmp(v[k - 1], e->s) > 0) { v[k] = v[k - 1]; k--; }
            v[k] = e->s; (*n)++;
        }
        return;
    }
    for (int i = 0; i < e->n; i++) e_vars(e->a[i], v, n, max);
}

/* ---------------------------------------------------------------- nombres de funciones */
struct mt_fn { const char *nom; uint8_t f, min, max; };
static const struct mt_fn FNOM[] = {
    { "sin", F_SIN, 1, 1 }, { "sen", F_SIN, 1, 1 }, { "seno", F_SIN, 1, 1 }, { "cos", F_COS, 1, 1 }, { "coseno", F_COS, 1, 1 },
    { "tan", F_TAN, 1, 1 }, { "tg", F_TAN, 1, 1 }, { "tangente", F_TAN, 1, 1 },
    { "asin", F_ASIN, 1, 1 }, { "arcsin", F_ASIN, 1, 1 }, { "asen", F_ASIN, 1, 1 }, { "arcsen", F_ASIN, 1, 1 }, { "arcoseno", F_ASIN, 1, 1 },
    { "acos", F_ACOS, 1, 1 }, { "arccos", F_ACOS, 1, 1 }, { "arcocoseno", F_ACOS, 1, 1 },
    { "atan", F_ATAN, 1, 1 }, { "arctan", F_ATAN, 1, 1 }, { "arctg", F_ATAN, 1, 1 }, { "atg", F_ATAN, 1, 1 }, { "arcotangente", F_ATAN, 1, 1 },
    { "sinh", F_SINH, 1, 1 }, { "senh", F_SINH, 1, 1 }, { "cosh", F_COSH, 1, 1 }, { "tanh", F_TANH, 1, 1 }, { "tgh", F_TANH, 1, 1 },
    { "asinh", F_ASINH, 1, 1 }, { "asenh", F_ASINH, 1, 1 }, { "arcsinh", F_ASINH, 1, 1 }, { "acosh", F_ACOSH, 1, 1 }, { "arccosh", F_ACOSH, 1, 1 },
    { "atanh", F_ATANH, 1, 1 }, { "arctanh", F_ATANH, 1, 1 },
    { "sec", F_SEC, 1, 1 }, { "csc", F_CSC, 1, 1 }, { "cosec", F_CSC, 1, 1 }, { "cot", F_COT, 1, 1 }, { "cotg", F_COT, 1, 1 }, { "cotan", F_COT, 1, 1 },
    { "exp", F_EXP, 1, 1 }, { "ln", F_LN, 1, 1 }, { "log", F_LOG, 1, 2 }, { "log10", F_LOG10, 1, 1 }, { "log2", F_LOG2, 1, 1 }, { "logaritmo", F_LOG, 1, 2 },
    { "abs", F_ABS, 1, 1 }, { "valor_absoluto", F_ABS, 1, 1 }, { "sign", F_SIGNO, 1, 1 }, { "signo", F_SIGNO, 1, 1 }, { "sgn", F_SIGNO, 1, 1 },
    { "floor", F_SUELO, 1, 1 }, { "suelo", F_SUELO, 1, 1 }, { "piso", F_SUELO, 1, 1 }, { "entero", F_SUELO, 1, 1 }, { "int", F_SUELO, 1, 1 },
    { "ceil", F_TECHO, 1, 1 }, { "ceiling", F_TECHO, 1, 1 }, { "techo", F_TECHO, 1, 1 },
    { "round", F_REDONDEA, 1, 2 }, { "redondea", F_REDONDEA, 1, 2 }, { "redondear", F_REDONDEA, 1, 2 }, { "trunc", F_TRUNC, 1, 2 }, { "truncar", F_TRUNC, 1, 2 },
    { "fact", F_FACT, 1, 1 }, { "factorial", F_FACT, 1, 1 },
    { "gcd", F_MCD, 1, 255 }, { "mcd", F_MCD, 1, 255 }, { "m.c.d.", F_MCD, 1, 255 }, { "lcm", F_MCM, 1, 255 }, { "mcm", F_MCM, 1, 255 },
    { "mod", F_MOD, 2, 2 }, { "residuo", F_MOD, 2, 2 }, { "resto", F_MOD, 2, 2 },
    { "comb", F_COMB, 2, 2 }, { "binomial", F_COMB, 2, 2 }, { "combinat", F_COMB, 2, 2 }, { "combinaciones", F_COMB, 2, 2 }, { "ncr", F_COMB, 2, 2 },
    { "perm", F_PERM, 2, 2 }, { "permutaciones", F_PERM, 2, 2 }, { "variaciones", F_PERM, 2, 2 }, { "npr", F_PERM, 2, 2 },
    { "fib", F_FIB, 1, 1 }, { "fibonacci", F_FIB, 1, 1 }, { "max", F_MAX, 1, 255 }, { "maximo", F_MAX, 1, 255 }, { "min", F_MIN, 1, 255 }, { "minimo", F_MIN, 1, 255 },
    { "atan2", F_ATAN2, 2, 2 }, { "gamma", F_GAMMA, 1, 1 }, { "erf", F_ERF, 1, 1 }, { "hypot", F_HIP, 2, 2 }, { "hipotenusa", F_HIP, 2, 2 },
    /* raices: se convierten en potencias al leer */
    { "sqrt", 250, 1, 1 }, { "raiz", 250, 1, 2 }, { "raiz_cuadrada", 250, 1, 1 }, { "root", 250, 1, 2 }, { "cbrt", 251, 1, 1 }, { "raiz_cubica", 251, 1, 1 },
    /* ordenes */
    { "deriva", F_DERIVA, 1, 3 }, { "derivada", F_DERIVA, 1, 3 }, { "derivar", F_DERIVA, 1, 3 }, { "diff", F_DERIVA, 1, 3 }, { "derivative", F_DERIVA, 1, 3 },
    { "integra", F_INTEGRA, 1, 4 }, { "integral", F_INTEGRA, 1, 4 }, { "integrar", F_INTEGRA, 1, 4 }, { "integrate", F_INTEGRA, 1, 4 }, { "primitiva", F_INTEGRA, 1, 2 },
    { "resuelve", F_RESUELVE, 1, 2 }, { "resolver", F_RESUELVE, 1, 2 }, { "solve", F_RESUELVE, 1, 2 }, { "soluciones", F_RESUELVE, 1, 2 },
    { "simplifica", F_SIMPLIFICA, 1, 1 }, { "simplificar", F_SIMPLIFICA, 1, 1 }, { "simplify", F_SIMPLIFICA, 1, 1 },
    { "expande", F_EXPANDE, 1, 1 }, { "expandir", F_EXPANDE, 1, 1 }, { "expand", F_EXPANDE, 1, 1 }, { "desarrolla", F_EXPANDE, 1, 1 }, { "desarrollar", F_EXPANDE, 1, 1 },
    { "factoriza", F_FACTORIZA, 1, 2 }, { "factorizar", F_FACTORIZA, 1, 2 }, { "factor", F_FACTORIZA, 1, 2 }, { "descompon", F_FACTORIZA, 1, 2 },
    { "limite", F_LIMITE, 2, 4 }, { "lim", F_LIMITE, 2, 4 }, { "limit", F_LIMITE, 2, 4 },
    { "sumatorio", F_SUMATORIO, 4, 4 }, { "sumatoria", F_SUMATORIO, 4, 4 }, { "sum", F_SUMATORIO, 1, 4 }, { "suma", F_SUMATORIO, 1, 255 }, { "serie", F_SUMATORIO, 4, 4 },
    { "productorio", F_PRODUCTORIO, 4, 4 }, { "product", F_PRODUCTORIO, 1, 4 }, { "prod", F_PRODUCTORIO, 1, 4 }, { "producto", F_PRODUCTORIO, 1, 255 },
    { "edo", F_EDO, 1, 8 }, { "dsolve", F_EDO, 1, 8 }, { "ode", F_EDO, 1, 8 }, { "ecuacion_diferencial", F_EDO, 1, 8 },
    { "det", F_DET, 1, 1 }, { "determinante", F_DET, 1, 1 }, { "inversa", F_INVERSA, 1, 1 }, { "inv", F_INVERSA, 1, 1 }, { "inverse", F_INVERSA, 1, 1 }, { "minversa", F_INVERSA, 1, 1 },
    { "traspuesta", F_TRASPUESTA, 1, 1 }, { "transpuesta", F_TRASPUESTA, 1, 1 }, { "transpose", F_TRASPUESTA, 1, 1 }, { "rango", F_RANGO, 1, 1 }, { "rank", F_RANGO, 1, 1 },
    { "autovalores", F_AUTOVAL, 1, 1 }, { "valores_propios", F_AUTOVAL, 1, 1 }, { "eigenvalues", F_AUTOVAL, 1, 1 }, { "eigenvals", F_AUTOVAL, 1, 1 },
    { "aprox", F_APROX, 1, 2 }, { "aproxima", F_APROX, 1, 2 }, { "aproximar", F_APROX, 1, 2 }, { "evalf", F_APROX, 1, 2 }, { "decimal", F_APROX, 1, 2 },
    { "primo", F_ESPRIMO, 1, 1 }, { "esprimo", F_ESPRIMO, 1, 1 }, { "es_primo", F_ESPRIMO, 1, 1 }, { "isprime", F_ESPRIMO, 1, 1 },
    { "factores", F_FACTORES, 1, 1 }, { "factorint", F_FACTORES, 1, 1 }, { "factores_primos", F_FACTORES, 1, 1 },
    { "divisores", F_DIVISORES, 1, 1 }, { "divisors", F_DIVISORES, 1, 1 }, { "modpot", F_MODPOT, 3, 3 }, { "powmod", F_MODPOT, 3, 3 },
    { "sustituye", F_SUSTITUYE, 2, 3 }, { "sustituir", F_SUSTITUYE, 2, 3 }, { "subs", F_SUSTITUYE, 2, 3 }, { "evalua", F_SUSTITUYE, 2, 8 }, { "evaluar", F_SUSTITUYE, 2, 8 },
    { "taylor", F_TAYLOR, 1, 4 }, { "series", F_TAYLOR, 1, 4 }, { "excel", F_EXCEL, 1, 1 }, { "hoja", F_EXCEL, 1, 1 },
    { "raices", F_RAICES, 1, 2 }, { "roots", F_RAICES, 1, 2 }, { "nroots", F_RAICES, 1, 2 }, { "sigprimo", F_SIGPRIMO, 1, 1 }, { "nextprime", F_SIGPRIMO, 1, 1 }, { "siguiente_primo", F_SIGPRIMO, 1, 1 },
    { "tabla", F_TABLA, 4, 5 }, { "table", F_TABLA, 4, 5 }, { "grados", F_GRADOS, 1, 1 }, { "degrees", F_GRADOS, 1, 1 }, { "radianes", F_RADIANES, 1, 1 }, { "radians", F_RADIANES, 1, 1 },
    { "numerador", F_NUMERADOR, 1, 1 }, { "numer", F_NUMERADOR, 1, 1 }, { "denominador", F_DENOMINADOR, 1, 1 }, { "denom", F_DENOMINADOR, 1, 1 },
    { "fraccion", F_FRACCION, 1, 1 }, { "fraction", F_FRACCION, 1, 1 }, { "racional", F_FRACCION, 1, 1 },
    { "cociente", F_COCIENTE, 2, 3 }, { "div", F_COCIENTE, 2, 3 }, { "divide", F_COCIENTE, 2, 3 },
    { "prodvect", F_PRODVECT, 2, 2 }, { "cross", F_PRODVECT, 2, 2 }, { "producto_vectorial", F_PRODVECT, 2, 2 },
    { "prodesc", F_PRODESC, 2, 2 }, { "dot", F_PRODESC, 2, 2 }, { "producto_escalar", F_PRODESC, 2, 2 },
    { "norma", F_NORMA, 1, 1 }, { "norm", F_NORMA, 1, 1 }, { "modulo", F_NORMA, 1, 1 }, { "identidad", F_IDENTIDAD, 1, 1 }, { "eye", F_IDENTIDAD, 1, 1 },
    { "grafica", F_GRAFICA, 1, 4 }, { "grafico", F_GRAFICA, 1, 4 }, { "dibuja", F_GRAFICA, 1, 4 }, { "representa", F_GRAFICA, 1, 4 }, { "plot", F_GRAFICA, 1, 4 },   /* SOMA_376_GRAFICAS */
};
static const char *const FNOMBRE[F_N_] = {
    [F_SIN] = "sin", [F_COS] = "cos", [F_TAN] = "tan", [F_ASIN] = "asin", [F_ACOS] = "acos", [F_ATAN] = "atan", [F_SINH] = "sinh", [F_COSH] = "cosh",
    [F_TANH] = "tanh", [F_ASINH] = "asinh", [F_ACOSH] = "acosh", [F_ATANH] = "atanh", [F_SEC] = "sec", [F_CSC] = "csc", [F_COT] = "cot", [F_EXP] = "exp",
    [F_LN] = "ln", [F_LOG] = "log", [F_LOG10] = "log10", [F_LOG2] = "log2", [F_ABS] = "abs", [F_SIGNO] = "signo", [F_SUELO] = "suelo", [F_TECHO] = "techo",
    [F_REDONDEA] = "redondea", [F_TRUNC] = "trunc", [F_FACT] = "factorial", [F_MCD] = "mcd", [F_MCM] = "mcm", [F_MOD] = "mod", [F_COMB] = "comb",
    [F_PERM] = "perm", [F_FIB] = "fib", [F_MAX] = "max", [F_MIN] = "min", [F_ATAN2] = "atan2", [F_GAMMA] = "gamma", [F_ERF] = "erf", [F_HIP] = "hypot",
    [F_DERIVA] = "deriva", [F_INTEGRA] = "integra", [F_RESUELVE] = "resuelve", [F_SIMPLIFICA] = "simplifica", [F_EXPANDE] = "expande",
    [F_FACTORIZA] = "factoriza", [F_LIMITE] = "limite", [F_SUMATORIO] = "sumatorio", [F_PRODUCTORIO] = "productorio", [F_EDO] = "edo", [F_DET] = "det",
    [F_INVERSA] = "inversa", [F_TRASPUESTA] = "traspuesta", [F_RANGO] = "rango", [F_AUTOVAL] = "autovalores", [F_APROX] = "aprox", [F_PRIMO] = "primo",
    [F_FACTORES] = "factores", [F_DIVISORES] = "divisores", [F_MODPOT] = "modpot", [F_SUSTITUYE] = "sustituye", [F_TAYLOR] = "taylor", [F_EXCEL] = "excel",
    [F_RAICES] = "raices", [F_ESPRIMO] = "esprimo", [F_SIGPRIMO] = "sigprimo", [F_EVALUA] = "evalua", [F_TABLA] = "tabla", [F_GRADOS] = "grados",
    [F_RADIANES] = "radianes", [F_NUMERADOR] = "numerador", [F_DENOMINADOR] = "denominador", [F_FRACCION] = "fraccion", [F_COCIENTE] = "cociente",
    [F_PRODVECT] = "prodvect", [F_PRODESC] = "prodesc", [F_NORMA] = "norma", [F_IDENTIDAD] = "identidad", [F_GRAFICA] = "grafica",
};
const char *mt_func_nombre(int f) { return f > 0 && f < F_N_ && FNOMBRE[f] ? FNOMBRE[f] : "?"; }
/* minusculas y sin tildes (utf-8 de a/e/i/o/u/n con tilde) */
static void clave(const char *s, uint32_t n, char *k, uint32_t cap)
{
    uint32_t j = 0;
    for (uint32_t i = 0; i < n && j + 1 < cap; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == 0xC3 && i + 1 < n) {
            unsigned char d = (unsigned char)s[++i];
            char r = 0;
            if (d == 0xA1 || d == 0x81) r = 'a'; else if (d == 0xA9 || d == 0x89) r = 'e'; else if (d == 0xAD || d == 0x8D) r = 'i';
            else if (d == 0xB3 || d == 0x93) r = 'o'; else if (d == 0xBA || d == 0x9A || d == 0xBC) r = 'u'; else if (d == 0xB1 || d == 0x91) r = 'n';
            k[j++] = r ? r : '?';
            continue;
        }
        k[j++] = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c);
    }
    k[j] = 0;
}
static int busca_fn(const char *k)
{
    for (uint32_t i = 0; i < sizeof FNOM / sizeof FNOM[0]; i++) if (!mt_strcmp(FNOM[i].nom, k)) return (int)i;
    return -1;
}
int mt_func_id(const char *nombre, int n)
{
    char k[40]; clave(nombre, mt_slen(nombre), k, sizeof k);
    int i = busca_fn(k);
    if (i < 0 || n < FNOM[i].min || n > FNOM[i].max) return 0;
    return FNOM[i].f;
}

/* ---------------------------------------------------------------- lector */
/* puentes opcionales (si no se enlaza la hoja o la sesion, valen 0) */
__attribute__((weak)) int hj_funcion_existe(const char *nombre) { (void)nombre; return 0; }   /* SOMA_377_GITHUB: definicion debil (en macOS una referencia debil sin definir no enlaza) */
struct ps { const char *s; int i, n; int prof; int ninguno; };
static int prof_lee;
void mt_reinicia_lector(void) { prof_lee = 0; }
static mt_e *p_ecuacion(struct ps *p);
static mt_e *p_unario(struct ps *p);
static int perr(struct ps *p, const char *m)
{
    if (mt_err[0]) return -1;
    char b[200]; mt_cpy(b, m, sizeof b);
    if (p->i < p->n) {
        mt_cat(b, " (cerca de \"", sizeof b);
        char t[24]; int k = 0; for (int j = p->i; j < p->n && k < 16; j++) t[k++] = p->s[j]; t[k] = 0;
        mt_cat(b, t, sizeof b); mt_cat(b, "\")", sizeof b);
    }
    return mt_error(b);
}
static void sp(struct ps *p) { while (p->i < p->n && (p->s[p->i] == ' ' || p->s[p->i] == '\t' || p->s[p->i] == '\n' || p->s[p->i] == '\r')) p->i++; }
static int ve(struct ps *p) { sp(p); return p->i < p->n ? (unsigned char)p->s[p->i] : 0; }
static int ve2(struct ps *p) { return p->i + 1 < p->n ? (unsigned char)p->s[p->i + 1] : 0; }
static int letra(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 0x80; }
static int cifra(int c) { return c >= '0' && c <= '9'; }

/* normaliza simbolos unicode a ascii */
static char *normaliza(const char *s, int *nn)
{
    uint32_t n = mt_slen(s), cap = n * 4 + 16, k = 0;
    char *o = (char *)mt_mem(cap);
    if (!o) { *nn = 0; return (char *)""; }
#define PON(t) do { const char *_t = (t); while (*_t && k + 1 < cap) o[k++] = *_t++; } while (0)
    for (uint32_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i], c1 = i + 1 < n ? (unsigned char)s[i + 1] : 0, c2 = i + 2 < n ? (unsigned char)s[i + 2] : 0;
        if (c == 0xCF && c1 == 0x80) { PON(" pi "); i += 1; continue; }                       /* pi */
        if (c == 0xC2 && c1 == 0xB2) { PON("^2"); i += 1; continue; }
        if (c == 0xC2 && c1 == 0xB3) { PON("^3"); i += 1; continue; }
        if (c == 0xC2 && c1 == 0xB9) { PON("^1"); i += 1; continue; }
        if (c == 0xE2 && c1 == 0x81 && c2 >= 0xB4 && c2 <= 0xB9) { char t[3] = { '^', (char)('4' + c2 - 0xB4), 0 }; PON(t); i += 2; continue; }
        if (c == 0xC3 && c1 == 0x97) { PON("*"); i += 1; continue; }                          /* x */
        if (c == 0xC2 && c1 == 0xB7) { PON("*"); i += 1; continue; }                          /* punto medio */
        if (c == 0xE2 && c1 == 0x8B && c2 == 0x85) { PON("*"); i += 2; continue; }
        if (c == 0xE2 && c1 == 0x88 && c2 == 0x99) { PON("*"); i += 2; continue; }
        if (c == 0xC3 && c1 == 0xB7) { PON("/"); i += 1; continue; }                          /* division */
        if (c == 0xE2 && c1 == 0x88 && c2 == 0x92) { PON("-"); i += 2; continue; }            /* menos */
        if (c == 0xE2 && c1 == 0x80 && (c2 == 0x93 || c2 == 0x94)) { PON("-"); i += 2; continue; }
        if (c == 0xE2 && c1 == 0x88 && c2 == 0x9E) { PON(" inf "); i += 2; continue; }        /* infinito */
        if (c == 0xE2 && c1 == 0x88 && c2 == 0x9A) { PON(" sqrt "); i += 2; continue; }       /* raiz */
        if (c == 0xE2 && c1 == 0x88 && c2 == 0x9B) { PON(" cbrt "); i += 2; continue; }
        if (c == 0xC2 && c1 == 0xB0) { PON("*(pi/180)"); i += 1; continue; }                  /* grados */
        if (c == 0xE2 && c1 == 0x80 && (c2 == 0x98 || c2 == 0x99)) { PON("'"); i += 2; continue; }
        if (c == 0xE2 && c1 == 0x80 && (c2 == 0xB2)) { PON("'"); i += 2; continue; }          /* prima */
        if (c == 0xE2 && c1 == 0x80 && (c2 == 0xB3)) { PON("''"); i += 2; continue; }
        if (c == 0xE2 && c1 == 0x89 && c2 == 0xA0) { PON("!="); i += 2; continue; }
        if (c == 0xC2 && c1 == 0xA0) { PON(" "); i += 1; continue; }
        if (c == '*' && c1 == '*') { PON("^"); i += 1; continue; }
        if (c == ':' && c1 == '=') { PON("="); i += 1; continue; }
        o[k++] = (char)c;
        if (k + 12 >= cap) break;
    }
#undef PON
    o[k] = 0; *nn = (int)k;
    return o;
}

static mt_e *p_args(struct ps *p, int cierre, int *nargs)
{
    /* devuelve una lista con los argumentos */
    int cap = 16; mt_e **tmp = (mt_e **)mt_mem((uint32_t)cap * sizeof(mt_e *)); int n = 0;
    if (ve(p) == cierre) { p->i++; *nargs = 0; return e_lista(0); }
    for (;;) {
        mt_e *a = p_ecuacion(p);
        if (!a) return 0;
        if (n >= 60000) { perr(p, "demasiados argumentos"); return 0; }
        if (n >= cap) { mt_e **nt = (mt_e **)mt_mem((uint32_t)cap * 2 * sizeof(mt_e *)); for (int i = 0; i < n; i++) nt[i] = tmp[i]; tmp = nt; cap *= 2; }
        tmp[n++] = a;
        int c = ve(p);
        if (c == ',' || c == ';') { p->i++; continue; }
        if (c == cierre) { p->i++; break; }
        perr(p, cierre == ')' ? "falta cerrar el parentesis" : "falta cerrar el corchete");
        return 0;
    }
    mt_e *l = e_lista(n);
    for (int i = 0; i < n; i++) l->a[i] = tmp[i];
    *nargs = n;
    return l;
}
static int es_trig(int f) { return f == F_SIN || f == F_COS || f == F_TAN || f == F_SEC || f == F_CSC || f == F_COT; }
static int es_atrig(int f) { return f == F_ASIN || f == F_ACOS || f == F_ATAN || f == F_ATAN2; }
static mt_e *pi_180(void) { return e_prod(e_const(C_PI), e_frac(1, 180)); }
static mt_e *crea_fun(struct ps *p, const char *nom, int idx, mt_e *args, int n)
{
    int f = FNOM[idx].f;
    if (n < FNOM[idx].min || n > FNOM[idx].max) { char m[80]; mt_cpy(m, "numero de argumentos incorrecto en ", sizeof m); mt_cat(m, nom, sizeof m); perr(p, m); return 0; }
    if (f == 250) {                                     /* sqrt / raiz(x, n) */
        if (n == 2) return e_pot(args->a[0], e_pot(args->a[1], e_int(-1)));
        return e_pot(args->a[0], e_frac(1, 2));
    }
    if (f == 251) return e_pot(args->a[0], e_frac(1, 3));
    if (f == F_EXP) return e_pot(e_const(C_E), args->a[0]);
    if (f == F_LOG10) return e_fun(F_LOG, 2, args->a[0], e_int(10));
    if (f == F_LOG2) return e_fun(F_LOG, 2, args->a[0], e_int(2));
    if (f == F_LOG && n == 1) return e_fun(F_LOG, 2, args->a[0], e_int(10));
    if (f == F_LOG && n == 2) return e_fun(F_LOG, 2, args->a[0], args->a[1]);
    /* "suma"/"producto" con argumentos que no son de serie: suma o producto corriente (como en la hoja) */
    if ((f == F_SUMATORIO || f == F_PRODUCTORIO) && !(n == 4 && args->a[1]->t == E_VAR) && !(n == 4 && args->a[1]->t == E_CONST && args->a[1]->f == C_I)) {
        mt_e *r = e_nary(f == F_SUMATORIO ? E_SUMA : E_PROD, n);
        for (int i = 0; i < n; i++) r->a[i] = args->a[i];
        if (n == 1) { mt_e *u = e_nary(f == F_SUMATORIO ? E_SUMA : E_PROD, 0); (void)u; return e_fun(f, 1, args->a[0], 0); }
        return r;
    }
    mt_e *e = e_nary(E_FUN, n); e->f = (uint8_t)f;
    for (int i = 0; i < n; i++) {
        mt_e *a = args->a[i];
        if (mt_grados && es_trig(f)) a = e_prod(a, pi_180());
        e->a[i] = a;
    }
    if (mt_grados && es_atrig(f)) return e_prod(e, e_pot(pi_180(), e_int(-1)));
    return e;
}
static mt_e *p_primario(struct ps *p)
{
    if (++p->prof > 32) { perr(p, "expresion demasiado anidada"); return 0; }
    int c = ve(p);
    mt_e *r = 0;
    if (cifra(c) || (c == '.' && cifra(ve2(p)))) {
        int i0 = p->i;
        while (p->i < p->n && (cifra(p->s[p->i]) || p->s[p->i] == '.')) p->i++;
        if (p->i < p->n && (p->s[p->i] == 'e' || p->s[p->i] == 'E')) {
            int j = p->i + 1;
            if (j < p->n && (p->s[j] == '+' || p->s[j] == '-')) j++;
            if (j < p->n && cifra(p->s[j])) { p->i = j; while (p->i < p->n && cifra(p->s[p->i])) p->i++; }
        }
        mt_rac q;
        if (rac_lee_dec(p->s + i0, p->i - i0, &q)) { p->i = i0; perr(p, "numero mal escrito"); return 0; }
        r = e_num(q);
    } else if (letra(c)) {
        int i0 = p->i;
        while (p->i < p->n && (letra((unsigned char)p->s[p->i]) || cifra(p->s[p->i]))) p->i++;
        /* "m.c.d." no; primas para las edo */
        int fin_nom = p->i;
        while (p->i < p->n && p->s[p->i] == '\'') p->i++;
        int nprimas = p->i - fin_nom;
        char nom[48]; int ln = fin_nom - i0; if (ln > 40) ln = 40;
        for (int j = 0; j < ln; j++) nom[j] = p->s[i0 + j];
        nom[ln] = 0;
        char k[48]; clave(nom, (uint32_t)ln, k, sizeof k);
        int pegado = p->i < p->n && p->s[p->i] == '(';
        int idx = nprimas ? -1 : busca_fn(k);
        if (!nprimas && (!mt_strcmp(k, "pi") || !mt_strcmp(k, "pi()"))) { if (ve(p) == '(' && ve2(p) == ')') p->i += 2; r = e_const(C_PI); }
        else if (!nprimas && !mt_strcmp(nom, "e") && !pegado) r = e_const(C_E);
        else if (!nprimas && (!mt_strcmp(nom, "i") || !mt_strcmp(nom, "I")) && !pegado) r = e_const(C_I);
        else if (!nprimas && (!mt_strcmp(k, "inf") || !mt_strcmp(k, "infinito") || !mt_strcmp(k, "oo") || !mt_strcmp(k, "infinity"))) r = e_inf(1);
        else if (idx >= 0 && ve(p) == '(') {
            p->i++;
            int na; mt_e *args = p_args(p, ')', &na);
            if (!args) return 0;
            r = crea_fun(p, nom, idx, args, na);
            if (!r) return 0;
        } else if (idx >= 0 && FNOM[idx].f < F_ORDENES && FNOM[idx].min == 1 && ve(p) && ve(p) != ')' && ve(p) != ',' && ve(p) != ';' && ve(p) != '=' && ve(p) != '+' && ve(p) != '*' && ve(p) != '/' && ve(p) != '^') {
            /* sin x, sqrt 2: un argumento sin parentesis */
            mt_e *a = p_unario(p);
            if (!a) return 0;
            mt_e *l = e_lista(1); l->a[0] = a;
            r = crea_fun(p, nom, idx, l, 1);
            if (!r) return 0;
        } else {
            /* sesion: variable o funcion del usuario */
            const char *param = 0;
            const char *cuerpo = pegado && !nprimas ? mt_fun_usuario(nom, &param) : 0;
            const char *valor = !pegado && !nprimas ? mt_var_usuario(nom) : 0;
            if (cuerpo) {
                p->i++;
                int na; mt_e *args = p_args(p, ')', &na);
                if (!args) return 0;
                char *e2 = (char *)mt_mem(160); mt_e *b = mt_lee(cuerpo, e2, 160);
                if (!b) { perr(p, "la funcion definida no se puede leer"); return 0; }
                /* parametros "x,y" */
                const char *q = param; int ia = 0;
                while (q && *q && ia < na) { char pn[24]; int lp = 0; while (*q && *q != ',' && lp < 23) pn[lp++] = *q++; pn[lp] = 0; if (*q == ',') q++; b = sust(b, pn, args->a[ia++]); }
                if (ia != na) { perr(p, "numero de argumentos incorrecto en la funcion definida"); return 0; }
                r = b;
            } else if (valor) {
                char *e2 = (char *)mt_mem(160);
                if (p->prof > 20 || ++prof_lee > 40) { perr(p, "definicion circular"); return 0; }
                r = mt_lee(valor, e2, 160);
                if (!r) { perr(p, "la variable definida no se puede leer"); return 0; }
            } else if (pegado && !nprimas && ln > 1 && hj_funcion_existe(nom)) {
                /* funcion de la hoja de calculo (PAGO, VNA, ...) */
                p->i++;
                int na; mt_e *args = p_args(p, ')', &na);
                if (!args) return 0;
                r = e_nary(E_FUN, na); r->f = F_EXCEL; r->s = mt_dup(nom, mt_slen(nom));
                for (int j = 0; j < na; j++) r->a[j] = args->a[j];
            } else if (pegado && (ln == 1 || nprimas)) {
                /* f(x), y(0), y'(0): llamada sin definir (en edo son condiciones; si no, producto) */
                p->i++;
                int na; mt_e *args = p_args(p, ')', &na);
                if (!args) return 0;
                char vn[52]; mt_cpy(vn, nom, sizeof vn); for (int j = 0; j < nprimas; j++) mt_cat(vn, "'", sizeof vn);
                r = e_nary(E_FUN, na); r->f = F_NADA; r->s = mt_dup(vn, mt_slen(vn));
                for (int j = 0; j < na; j++) r->a[j] = args->a[j];
            } else if (pegado && ln > 1) {
                char m[90]; mt_cpy(m, "funcion desconocida: ", sizeof m); mt_cat(m, nom, sizeof m);
                p->i = i0; perr(p, m); return 0;
            } else {
                char vn[52]; mt_cpy(vn, nom, sizeof vn); for (int j = 0; j < nprimas; j++) mt_cat(vn, "'", sizeof vn);
                r = e_var(vn);
            }
        }
    } else if (c == '(') {
        p->i++;
        r = p_ecuacion(p);
        if (!r) return 0;
        if (ve(p) == ',' || ve(p) == ';') {
            /* (a, b): lista */
            mt_e **tmp = (mt_e **)mt_mem(32 * sizeof(mt_e *)); int n = 0; tmp[n++] = r;
            while (ve(p) == ',' || ve(p) == ';') { p->i++; mt_e *a = p_ecuacion(p); if (!a) return 0; if (n < 32) tmp[n++] = a; }
            r = e_lista(n); for (int i = 0; i < n; i++) r->a[i] = tmp[i];
        }
        if (ve(p) != ')') { perr(p, "falta cerrar el parentesis"); return 0; }
        p->i++;
    } else if (c == '[' || c == '{') {
        p->i++;
        int na; r = p_args(p, c == '[' ? ']' : '}', &na);
        if (!r) return 0;
    } else if (c == '"') {
        p->i++;
        char *t = (char *)mt_mem((uint32_t)p->n + 1); int k = 0;
        for (;;) {
            if (p->i >= p->n) { perr(p, "falta cerrar las comillas"); return 0; }
            if (p->s[p->i] == '"') { if (p->i + 1 < p->n && p->s[p->i + 1] == '"') { t[k++] = '"'; p->i += 2; continue; } p->i++; break; }
            t[k++] = p->s[p->i++];
        }
        t[k] = 0;
        r = e_txt(t);
    } else if (c == '|') {
        p->i++;
        mt_e *a = p_ecuacion(p);
        if (!a) return 0;
        if (ve(p) != '|') { perr(p, "falta cerrar el valor absoluto"); return 0; }
        p->i++;
        r = e_fun(F_ABS, 1, a, 0);
    } else {
        perr(p, c ? "no entiendo la expresion" : "la expresion esta incompleta");
        return 0;
    }
    /* postfijos */
    for (;;) {
        int d = ve(p);
        if (d == '!' && ve2(p) != '=') { p->i++; r = e_fun(F_FACT, 1, r, 0); continue; }
        if (d == '%') { p->i++; r = e_prod(r, e_frac(1, 100)); continue; }
        break;
    }
    p->prof--;
    return r;
}
static mt_e *p_potencia(struct ps *p)
{
    mt_e *b = p_primario(p);
    if (!b) return 0;
    if (ve(p) == '^') {
        p->i++;
        mt_e *x = p_unario(p);
        if (!x) return 0;
        return e_pot(b, x);
    }
    return b;
}
static mt_e *p_unario(struct ps *p)
{
    int c = ve(p);
    if (c == '-') { p->i++; mt_e *a = p_unario(p); return a ? e_neg(a) : 0; }
    if (c == '+') { p->i++; return p_unario(p); }
    return p_potencia(p);
}
static int es_mod(struct ps *p)
{
    sp(p);
    if (p->i + 3 <= p->n && p->s[p->i] == 'm' && p->s[p->i + 1] == 'o' && p->s[p->i + 2] == 'd' && (p->i + 3 == p->n || !letra((unsigned char)p->s[p->i + 3])) && !(p->i + 3 < p->n && p->s[p->i + 3] == '(')) return 1;
    return 0;
}
/* sumas y productos planos (no un arbol de pares): la profundidad no crece con la longitud */
struct acum { mt_e **a; int n, cap; };
static void ac_pon(struct acum *l, mt_e *x)
{
    if (l->n >= l->cap) { int nc = l->cap ? l->cap * 2 : 8; mt_e **na = (mt_e **)mt_mem((uint32_t)nc * sizeof(mt_e *)); for (int i = 0; i < l->n; i++) na[i] = l->a[i]; l->a = na; l->cap = nc; }
    l->a[l->n++] = x;
}
static mt_e *ac_nodo(int t, struct acum *l)
{
    if (l->n == 1) return l->a[0];
    mt_e *r = e_nary(t, l->n);
    for (int i = 0; i < l->n; i++) r->a[i] = l->a[i];
    return r;
}
static mt_e *p_termino(struct ps *p)
{
    mt_e *a = p_unario(p);
    if (!a) return 0;
    struct acum l = { 0, 0, 0 }; ac_pon(&l, a);
    for (;;) {
        int c = ve(p);
        if (c == '*') { p->i++; mt_e *b = p_unario(p); if (!b) return 0; ac_pon(&l, b); continue; }
        if (c == '/') { p->i++; mt_e *b = p_unario(p); if (!b) return 0; ac_pon(&l, e_pot(b, e_int(-1))); continue; }
        if (es_mod(p)) { p->i += 3; mt_e *b = p_unario(p); if (!b) return 0; mt_e *izq = ac_nodo(E_PROD, &l); l.n = 0; ac_pon(&l, e_fun(F_MOD, 2, izq, b)); continue; }
        if (cifra(c) || letra(c) || c == '(' || (c == '.' && cifra(ve2(p))) || c == '[') {
            mt_e *b = p_potencia(p); if (!b) return 0; ac_pon(&l, b); continue;
        }
        break;
    }
    return ac_nodo(E_PROD, &l);
}
static mt_e *p_suma(struct ps *p)
{
    mt_e *a = p_termino(p);
    if (!a) return 0;
    struct acum l = { 0, 0, 0 }; ac_pon(&l, a);
    for (;;) {
        int c = ve(p);
        if (c == '+') { p->i++; mt_e *b = p_termino(p); if (!b) return 0; ac_pon(&l, b); continue; }
        if (c == '-') { p->i++; mt_e *b = p_termino(p); if (!b) return 0; ac_pon(&l, e_neg(b)); continue; }
        break;
    }
    return ac_nodo(E_SUMA, &l);
}
static mt_e *p_ecuacion(struct ps *p)
{
    mt_e *a = p_suma(p);
    if (!a) return 0;
    if (ve(p) == '=') {
        p->i++;
        if (ve(p) == '=') p->i++;
        mt_e *b = p_suma(p);
        if (!b) return 0;
        return e_igual(a, b);
    }
    return a;
}
mt_e *mt_lee(const char *s, char *err, uint32_t ecap)
{
    struct ps p; p.prof = 0; p.ninguno = 0; p.i = 0;
    p.s = normaliza(s, &p.n);
    char viejo[300]; mt_cpy(viejo, mt_err, sizeof viejo); mt_err[0] = 0;
    mt_e *e = p_ecuacion(&p);
    if (e && ve(&p)) { if (ve(&p) == ')') perr(&p, "sobra un parentesis de cierre"); else perr(&p, "no entiendo la expresion"); e = 0; }
    if (!e) { if (err) mt_cpy(err, mt_err[0] ? mt_err : "no entiendo la expresion", ecap); }
    else if (err && ecap) err[0] = 0;
    if (e) mt_cpy(mt_err, viejo, sizeof mt_err);
    return e;
}

/* ---------------------------------------------------------------- imprimir */
struct out { char *o; uint32_t cap, k; };
static void put(struct out *o, const char *s) { while (*s) { if (o->k + 1 < o->cap) o->o[o->k++] = *s; s++; } if (o->cap) o->o[o->k < o->cap ? o->k : o->cap - 1] = 0; }
static void pr(struct out *o, const mt_e *e, int ctx);
static int es_negativo(const mt_e *e)
{
    if (e->t == E_NUM) return rac_signo(e->q) < 0;
    if (e->t == E_REAL) return (e->r >> 63) && !f64_is_nan(e->r);
    if (e->t == E_INF) return e->f == 2;
    if (e->t == E_PROD && e->n) return es_negativo(e->a[0]);
    return 0;
}
int mt_txt_largo;                                      /* un numero no cabia al escribirlo */
static void pr_num(struct out *o, mt_rac q)
{
    uint32_t cap = 20000;
    if (o->cap - o->k < cap) cap = o->cap - o->k + 2;
    if ((uint64_t)(ent_bits(q.n) + ent_bits(q.d)) * 30103u / 100000u + 4 > (uint64_t)cap) { mt_txt_largo = 1; put(o, "..."); return; }
    char *b = (char *)mt_mem(cap + 8);
    if (!b) { put(o, "?"); return; }
    rac_txt(q, b, cap + 8); put(o, b);
}
static int grado_term(const mt_e *t)
{
    if (t->t == E_VAR) return 1;
    if (t->t == E_POT) { int64_t v; if (e_es_int(t->a[1], &v) && v > 0 && v < 1000) return (int)v * (t->a[0]->t == E_VAR ? 1 : 0) + (t->a[0]->t == E_VAR ? 0 : 0); return 0; }
    if (t->t == E_PROD) { int g = 0; for (int i = 0; i < t->n; i++) g += grado_term(t->a[i]); return g; }
    return 0;
}
static int tiene_var(const mt_e *e) { if (e->t == E_VAR) return 1; for (int i = 0; i < e->n; i++) if (tiene_var(e->a[i])) return 1; return 0; }
/* abs(e) con signo positivo (para restar) */
static const mt_e *sin_signo(const mt_e *e, mt_e *tmp, mt_e **tmpa)
{
    if (e->t == E_NUM) { *tmp = *e; tmp->q = rac_neg(e->q); return tmp; }
    if (e->t == E_REAL) { *tmp = *e; tmp->r = e->r ^ (1ULL << 63); return tmp; }
    if (e->t == E_INF) { *tmp = *e; tmp->f = 1; return tmp; }
    if (e->t == E_PROD) {
        *tmp = *e; tmp->a = tmpa;
        for (int i = 0; i < e->n; i++) tmpa[i] = e->a[i];
        mt_e *c = (mt_e *)mt_mem(sizeof(mt_e)); *c = *e->a[0];
        if (c->t == E_NUM) c->q = rac_neg(c->q); else c->r ^= 1ULL << 63;
        tmpa[0] = c;
        if (c->t == E_NUM && rac_eq_i(c->q, 1)) { tmp->a = tmpa + 1; tmp->n--; if (tmp->n == 1) return tmp->a[0]; }
        return tmp;
    }
    return e;
}
static void pr_factor(struct out *o, const mt_e *e, int ctx_pot);
static void pr_pot(struct out *o, const mt_e *b, const mt_e *x)
{
    if (x->t == E_NUM && rac_cmp(x->q, rac_de(1, 2)) == 0) { put(o, "sqrt("); pr(o, b, 0); put(o, ")"); return; }
    if (b->t == E_CONST && b->f == C_E) { put(o, "e^"); pr_factor(o, x, 1); return; }
    pr_factor(o, b, 1);
    put(o, "^");
    pr_factor(o, x, 1);
}
/* atomo o entre parentesis */
static void pr_factor(struct out *o, const mt_e *e, int ctx_pot)
{
    int atom = e->t == E_VAR || e->t == E_CONST || e->t == E_FUN || e->t == E_LISTA || e->t == E_TXT ||
               (e->t == E_NUM && rac_es_ent(e->q) && rac_signo(e->q) >= 0) || (e->t == E_REAL && !(e->r >> 63)) || (e->t == E_INF && e->f == 1);
    if (e->t == E_POT && !ctx_pot) atom = 1;
    if (e->t == E_POT && ctx_pot && e->a[1]->t == E_NUM && rac_cmp(e->a[1]->q, rac_de(1, 2)) == 0) atom = 1;
    if (atom) pr(o, e, 3);
    else { put(o, "("); pr(o, e, 0); put(o, ")"); }
}
static void pr_prod(struct out *o, const mt_e *e, int ctx)
{
    /* coeficiente, numerador y denominador */
    const mt_e **num = (const mt_e **)mt_mem(64 * sizeof(mt_e *)), **den = (const mt_e **)mt_mem(64 * sizeof(mt_e *));
    mt_e *dtmp = (mt_e *)mt_mem(64 * sizeof(mt_e)); int nn = 0, nd = 0;
    mt_rac c = rac_de(1, 1); int creal = 0; f64 cr = 0;
    for (int i = 0; i < e->n && i < 64; i++) {
        const mt_e *f = e->a[i];
        if (f->t == E_NUM) { c = rac_mul(c, f->q); continue; }
        if (f->t == E_REAL && i == 0) { creal = 1; cr = f->r; continue; }
        if (f->t == E_POT && f->a[1]->t == E_NUM && rac_signo(f->a[1]->q) < 0) {
            dtmp[nd] = *f; mt_e **aa = (mt_e **)mt_mem(2 * sizeof(mt_e *)); aa[0] = f->a[0]; aa[1] = e_num(rac_neg(f->a[1]->q)); dtmp[nd].a = aa;
            den[nd] = rac_eq_i(aa[1]->q, 1) ? f->a[0] : &dtmp[nd]; nd++; continue;
        }
        num[nn++] = f;
    }
    if (ctx > 2) put(o, "(");
    int neg = creal ? (int)(cr >> 63) : rac_signo(c) < 0;
    if (neg) { put(o, "-"); if (creal) cr ^= 1ULL << 63; else c = rac_neg(c); }
    mt_ent cn = c.n, cd = c.d;
    int escrito = 0;
    if (creal) { char b[40]; mt_f64_txt(cr, b, sizeof b); put(o, b); escrito = 1; }
    else if (!(cn.n == 1 && cn.d[0] == 1) || (!nn)) { pr_num(o, rac_ent(cn)); escrito = 1; }
    for (int i = 0; i < nn; i++) {
        if (escrito) put(o, "*");
        if (num[i]->t == E_SUMA) { put(o, "("); pr(o, num[i], 0); put(o, ")"); }
        else pr_factor(o, num[i], 0);
        escrito = 1;
    }
    int dnum = !(cd.n == 1 && cd.d[0] == 1);
    if (dnum || nd) {
        put(o, "/");
        int nf = (dnum ? 1 : 0) + nd;
        if (nf > 1) put(o, "(");
        int w = 0;
        if (dnum) { pr_num(o, rac_ent(cd)); w = 1; }
        for (int i = 0; i < nd; i++) { if (w) put(o, "*"); if (nf == 1 && den[i]->t == E_POT) pr(o, den[i], 3); else pr_factor(o, den[i], nf > 1 ? 0 : 1); w = 1; }
        if (nf > 1) put(o, ")");
    }
    if (ctx > 2) put(o, ")");
}
static void pr(struct out *o, const mt_e *e, int ctx)
{
    if (mt_pila_llena()) { put(o, "..."); return; }
    switch (e->t) {
    case E_NUM:
        if (ctx >= 2 && (rac_signo(e->q) < 0 || !rac_es_ent(e->q))) { put(o, "("); pr_num(o, e->q); put(o, ")"); }
        else pr_num(o, e->q);
        return;
    case E_REAL: { char b[48]; mt_f64_txt(e->r, b, sizeof b); if (ctx >= 2 && (e->r >> 63)) { put(o, "("); put(o, b); put(o, ")"); } else put(o, b); return; }
    case E_CONST: put(o, e->f == C_PI ? "pi" : e->f == C_E ? "e" : "i"); return;
    case E_INF: put(o, e->f == 2 ? "-infinito" : "infinito"); return;
    case E_VAR: put(o, e->s); return;
    case E_TXT: put(o, e->s); return;
    case E_LISTA:
        put(o, "[");
        for (int i = 0; i < e->n; i++) { if (i) put(o, ", "); pr(o, e->a[i], 0); }
        put(o, "]");
        return;
    case E_IGUAL: pr(o, e->a[0], 0); put(o, " = "); pr(o, e->a[1], 0); return;
    case E_FUN:
        if (e->f == F_LOG && e->n == 2 && e_es(e->a[1], 10)) { put(o, "log("); pr(o, e->a[0], 0); put(o, ")"); return; }
        put(o, e->f == F_NADA || e->f == F_EXCEL ? (e->s ? e->s : "?") : mt_func_nombre(e->f));
        put(o, "(");
        for (int i = 0; i < e->n; i++) { if (i) put(o, ", "); pr(o, e->a[i], 0); }
        put(o, ")");
        return;
    case E_POT:
        if (e->a[1]->t == E_NUM && rac_signo(e->a[1]->q) < 0) {
            /* x^-n = 1/x^n */
            mt_e uno; uno = *e_int(1); mt_e pp; mt_e **aa = (mt_e **)mt_mem(2 * sizeof(mt_e *)); pp = *e; aa[0] = e->a[0]; aa[1] = e_num(rac_neg(e->a[1]->q)); pp.a = aa;
            if (ctx > 2) put(o, "(");
            put(o, "1/");
            if (rac_eq_i(aa[1]->q, 1)) pr_factor(o, e->a[0], 1); else pr_factor(o, &pp, 1);
            if (ctx > 2) put(o, ")");
            (void)uno;
            return;
        }
        if (ctx > 3) put(o, "(");
        pr_pot(o, e->a[0], e->a[1]);
        if (ctx > 3) put(o, ")");
        return;
    case E_PROD: pr_prod(o, e, ctx); return;
    case E_SUMA: {
        /* orden de lectura: mayor grado primero, constantes al final */
        const mt_e **t = (const mt_e **)mt_mem(256 * sizeof(mt_e *)); int n = e->n < 256 ? e->n : 256;
        for (int i = 0; i < n; i++) t[i] = e->a[i];
        for (int i = 1; i < n; i++) {
            const mt_e *x = t[i]; int gx = grado_term(x), vx = tiene_var(x); int j = i;
            while (j > 0) {
                int gy = grado_term(t[j - 1]), vy = tiene_var(t[j - 1]);
                int antes = (vx && !vy) || (vx == vy && gx > gy);
                if (!antes) break;
                t[j] = t[j - 1]; j--;
            }
            t[j] = x;
        }
        int alguna_var = 0; for (int j = 0; j < n; j++) if (tiene_var(t[j])) alguna_var = 1;
        if (n > 1 && es_negativo(t[0]) && alguna_var) {
            for (int j = 1; j < n; j++) if (!es_negativo(t[j])) { const mt_e *p0 = t[j]; for (int m = j; m > 0; m--) t[m] = t[m - 1]; t[0] = p0; break; }
        }
        if (ctx >= 1) put(o, "(");
        for (int i = 0; i < n; i++) {
            if (i && es_negativo(t[i])) {
                mt_e *tmp = (mt_e *)mt_mem(sizeof(mt_e)); mt_e **ta = (mt_e **)mt_mem(64 * sizeof(mt_e *));
                const mt_e *a = t[i]->t == E_PROD && t[i]->n > 64 ? t[i] : sin_signo(t[i], tmp, ta);
                put(o, " - "); pr(o, a, 1);
            } else {
                if (i) put(o, " + ");
                pr(o, t[i], 1);
            }
        }
        if (ctx >= 1) put(o, ")");
        return;
    }
    }
    put(o, "?");
}
uint32_t mt_imprime(const mt_e *e, char *o, uint32_t cap)
{
    struct out w; w.o = o; w.cap = cap; w.k = 0;
    mt_txt_largo = 0;
    if (cap) o[0] = 0;
    pr(&w, e, 0);
    return w.k;
}

/* ---------------------------------------------------------------- evaluar en coma flotante */
static f64 HALF(void) { return f64_div(F(1), F(2)); }
static f64 fsinh(f64 x) { return f64_div(f64_sub(f64_exp(x), f64_exp(f64_sub(0, x))), F(2)); }
static f64 fcosh(f64 x) { return f64_div(f64_add(f64_exp(x), f64_exp(f64_sub(0, x))), F(2)); }
static f64 ftanh(f64 x)
{
    if (f64_lt(F(20), x)) return F(1);
    if (f64_lt(x, F(-20))) return F(-1);
    f64 a = f64_exp(f64_mul(F(2), x)); return f64_div(f64_sub(a, F(1)), f64_add(a, F(1)));
}
static f64 fabs_(f64 x) { return x & ~(1ULL << 63); }
/* Lanczos (g = 7, 9 coeficientes): ~15 cifras */
static f64 fgamma(f64 x)
{
    static const char *const C[] = { "0.99999999999980993", "676.5203681218851", "-1259.1392167224028", "771.32342877765313", "-176.61502916214059",
                                     "12.507343278686905", "-0.13857109526572012", "9.9843695780195716e-6", "1.5056327351493116e-7" };
    if (f64_lt(x, HALF())) {
        f64 s = f64_sin(f64_mul(F64_PI, x));
        if (f64_eq(s, 0)) return f64_div(F(1), F(0));
        return f64_div(F64_PI, f64_mul(s, fgamma(f64_sub(F(1), x))));
    }
    x = f64_sub(x, F(1));
    f64 a = f64_parse(C[0], 0), t = f64_add(x, f64_parse("7.5", 0));
    for (int i = 1; i < 9; i++) a = f64_add(a, f64_div(f64_parse(C[i], 0), f64_add(x, F(i))));
    return f64_mul(f64_mul(f64_sqrt(f64_mul(F(2), F64_PI)), f64_pow(t, f64_add(x, HALF()))), f64_mul(f64_exp(f64_sub(0, t)), a));
}
static f64 ferf(f64 x)
{
    /* serie de Taylor para |x| < 3, fraccion continua (erfc) para el resto */
    int neg = (int)(x >> 63); f64 ax = fabs_(x);
    if (f64_lt(F(6), ax)) return neg ? F(-1) : F(1);
    f64 r;
    if (f64_lt(ax, F(3))) {
        f64 s = 0, t = ax, x2 = f64_mul(ax, ax);
        for (int n = 0; n < 200; n++) {
            f64 term = f64_div(t, F(2 * n + 1));
            s = f64_add(s, term);
            t = f64_div(f64_mul(f64_sub(0, t), x2), F(n + 1));
            if (f64_lt(fabs_(term), f64_mul(fabs_(s), f64_parse("1e-17", 0)))) break;
        }
        r = f64_mul(s, f64_div(F(2), f64_sqrt(F64_PI)));
    } else {
        /* erfc(x) = exp(-x^2)/sqrt(pi) * 1/(x+ 1/2/(x+ 1/(x+ 3/2/(x+ ...)))) */
        f64 f = ax;
        for (int k = 60; k >= 1; k--) f = f64_add(ax, f64_div(f64_div(F(k), F(2)), f));
        f64 erfc = f64_div(f64_exp(f64_sub(0, f64_mul(ax, ax))), f64_mul(f64_sqrt(F64_PI), f));
        r = f64_sub(F(1), erfc);
    }
    return neg ? f64_sub(0, r) : r;
}
static f64 NAN_(void) { return f64_div(0, 0); }
static f64 ev_r(const mt_e *e, const char **xs, const f64 *vs, int nx);
static f64 fact_f(f64 x) { return fgamma(f64_add(x, F(1))); }
static f64 ev_fun(const mt_e *e, const char **xs, const f64 *vs, int nx)
{
    f64 a = e->n > 0 ? ev_r(e->a[0], xs, vs, nx) : 0, b = e->n > 1 ? ev_r(e->a[1], xs, vs, nx) : 0;
    switch (e->f) {
    case F_SIN: return f64_sin(a); case F_COS: return f64_cos(a); case F_TAN: return f64_tan(a);
    case F_ASIN: return f64_asin(a); case F_ACOS: return f64_acos(a); case F_ATAN: return f64_atan(a);
    case F_SINH: return fsinh(a); case F_COSH: return fcosh(a); case F_TANH: return ftanh(a);
    case F_ASINH: return f64_log(f64_add(a, f64_sqrt(f64_add(f64_mul(a, a), F(1)))));
    case F_ACOSH: return f64_log(f64_add(a, f64_sqrt(f64_sub(f64_mul(a, a), F(1)))));
    case F_ATANH: return f64_mul(HALF(), f64_log(f64_div(f64_add(F(1), a), f64_sub(F(1), a))));
    case F_SEC: return f64_div(F(1), f64_cos(a)); case F_CSC: return f64_div(F(1), f64_sin(a)); case F_COT: return f64_div(F(1), f64_tan(a));
    case F_EXP: return f64_exp(a); case F_LN: return f64_log(a);
    case F_LOG: return f64_div(f64_log(a), f64_log(b));
    case F_ABS: return fabs_(a);
    case F_SIGNO: return f64_is_nan(a) ? a : f64_eq(a, 0) ? 0 : (a >> 63) ? F(-1) : F(1);
    case F_SUELO: return f64_floor(a); case F_TECHO: return f64_ceil(a);
    case F_REDONDEA: { f64 m = e->n > 1 ? f64_pow(F(10), b) : F(1); f64 v = f64_mul(a, m); f64 r = f64_floor(f64_add(fabs_(v), HALF())); if (v >> 63) r = f64_sub(0, r); return f64_div(r, m); }
    case F_TRUNC: { f64 m = e->n > 1 ? f64_pow(F(10), b) : F(1); return f64_div(f64_trunc(f64_mul(a, m)), m); }
    case F_FACT: return fact_f(a);
    case F_GAMMA: return fgamma(a);
    case F_ERF: return ferf(a);
    case F_ATAN2: return f64_atan2(a, b);
    case F_HIP: return f64_sqrt(f64_add(f64_mul(a, a), f64_mul(b, b)));
    case F_MOD: { if (f64_eq(b, 0)) return NAN_(); f64 q = f64_floor(f64_div(a, b)); return f64_sub(a, f64_mul(b, q)); }
    case F_MAX: case F_MIN: {
        f64 r = a;
        for (int i = 1; i < e->n; i++) { f64 v = ev_r(e->a[i], xs, vs, nx); if (e->f == F_MAX ? f64_lt(r, v) : f64_lt(v, r)) r = v; }
        return r;
    }
    case F_COMB: { f64 r = f64_div(fact_f(a), f64_mul(fact_f(b), fact_f(f64_sub(a, b)))); return f64_round(r); }
    case F_PERM: { f64 r = f64_div(fact_f(a), fact_f(f64_sub(a, b))); return f64_round(r); }
    case F_EXCEL: {
        f64 args[16]; int n = e->n < 16 ? e->n : 16;
        for (int i = 0; i < n; i++) args[i] = ev_r(e->a[i], xs, vs, nx);
        f64 r;
        if (mt_excel_num(e->s, args, n, &r)) return NAN_();
        return r;
    }
    }
    return NAN_();
}
static f64 ev_r(const mt_e *e, const char **xs, const f64 *vs, int nx)
{
    mt_tic();
    switch (e->t) {
    case E_NUM: return rac_a_f64(e->q);
    case E_REAL: return e->r;
    case E_CONST: return e->f == C_PI ? F64_PI : e->f == C_E ? F64_E : NAN_();
    case E_INF: return f64_div(e->f == 2 ? F(-1) : F(1), F(0));
    case E_VAR: for (int i = 0; i < nx; i++) if (!mt_strcmp(xs[i], e->s)) return vs[i]; return NAN_();
    case E_SUMA: { f64 s = 0; for (int i = 0; i < e->n; i++) s = f64_add(s, ev_r(e->a[i], xs, vs, nx)); return s; }
    case E_PROD: { f64 s = F(1); for (int i = 0; i < e->n; i++) s = f64_mul(s, ev_r(e->a[i], xs, vs, nx)); return s; }
    case E_POT: {
        f64 b = ev_r(e->a[0], xs, vs, nx);
        const mt_e *x = e->a[1];
        if (x->t == E_NUM && !rac_es_ent(x->q) && (b >> 63) && !f64_is_nan(b)) {
            /* raiz real de indice impar de un negativo */
            int64_t d; if (ent_a_i64(x->q.d, &d) && (d & 1)) { f64 r = f64_pow(fabs_(b), rac_a_f64(x->q)); int64_t nu; ent_a_i64(x->q.n, &nu); return (nu & 1) ? f64_sub(0, r) : r; }
            return NAN_();
        }
        if (e->a[0]->t == E_CONST && e->a[0]->f == C_E) return f64_exp(ev_r(x, xs, vs, nx));
        if (x->t == E_NUM) {
            /* exponentes racionales pequenos: raiz con Newton (mas exacto que pow) */
            int64_t p, q;
            if (ent_a_i64(x->q.n, &p) && ent_a_i64(x->q.d, &q) && q <= 16 && p >= -64 && p <= 64 && !(b >> 63)) {
                f64 r = q == 1 ? F(1) : q == 2 ? f64_sqrt(b) : f64_pow(b, f64_div(F(1), F(q)));
                if (q > 2 && f64_lt(0, r) && f64_is_finite(r)) {
                    f64 rq1 = F(1); for (int i = 0; i < q - 1; i++) rq1 = f64_mul(rq1, r);
                    r = f64_sub(r, f64_div(f64_sub(f64_mul(rq1, r), b), f64_mul(F(q), rq1)));
                }
                int64_t ap = p < 0 ? -p : p;
                f64 s = F(1); for (int64_t i = 0; i < ap; i++) s = f64_mul(s, q == 1 ? b : r);
                if (q == 1 && ap > 64) s = f64_pow(b, F(ap));
                return p < 0 ? f64_div(F(1), s) : s;
            }
        }
        f64 xv = ev_r(x, xs, vs, nx);
        if (f64_eq(b, 0) && (xv >> 63) && !f64_eq(xv, 0)) return NAN_();
        return f64_pow(b, xv);
    }
    case E_FUN:
        if (e->f == F_NADA) { if (e->n == 1) return f64_mul(ev_r(e->a[0], xs, vs, nx), NAN_()); return NAN_(); }
        if (e->f >= F_ORDENES && e->f != F_EXCEL) return NAN_();
        return ev_fun(e, xs, vs, nx);
    }
    return NAN_();
}
f64 ev(const mt_e *e, const char *x, f64 vx) { const char *xs[1] = { x }; f64 vs[1] = { vx }; return ev_r(e, xs, vs, x ? 1 : 0); }
f64 ev2(const mt_e *e, const char **xs, const f64 *vs, int n) { return ev_r(e, xs, vs, n); }

/* ---------------------------------------------------------------- simplificar */
static mt_e *s_suma(mt_e **t, int n);
static mt_e *s_prod(mt_e **t, int n);
static mt_e *s_pot(mt_e *b, mt_e *x);
static mt_e *s_fun(mt_e *e);
static int tiene_real(const mt_e *e) { if (e->t == E_REAL) return 1; for (int i = 0; i < e->n; i++) if (tiene_real(e->a[i])) return 1; return 0; }
static int tiene_lista(const mt_e *e) { if (e->t == E_LISTA) return 1; for (int i = 0; i < e->n; i++) if (tiene_lista(e->a[i])) return 1; return 0; }
static mt_e *pliega_real(mt_e *r)
{
    if (r->t != E_REAL && r->t != E_NUM && tiene_real(r) && e_es_cte(r) && !tiene_lista(r)) {
        f64 v = ev(r, 0, 0);
        if (!f64_is_nan(v)) return e_real(v);
    }
    return r;
}
static int prof_s;
long mt_pasos;
void mt_reinicia(void) { prof_s = 0; }
mt_e *simp(mt_e *e)
{
    if (!e || mt_sin_memoria || mt_err[0]) return e ? e : e_int(0);
    if (e->hecho) return e;
    mt_tic();
    if (++mt_pasos > MT_PASOS_MAX) { mt_error("el calculo es demasiado largo"); return e; }
    if (mt_pila_llena()) { mt_error("la expresion es demasiado compleja (anidada)"); return e; }
    if (++prof_s > 400) { prof_s--; mt_error("expresion demasiado profunda"); return e; }
    mt_e *r = e;
    switch (e->t) {
    case E_LISTA: case E_IGUAL: {
        r = e_nary(e->t, e->n);
        for (int i = 0; i < e->n; i++) r->a[i] = simp(e->a[i]);
        break;
    }
    case E_SUMA: case E_PROD: {
        mt_e **t = (mt_e **)mt_mem((uint32_t)(e->n ? e->n : 1) * sizeof(mt_e *));
        for (int i = 0; i < e->n; i++) t[i] = simp(e->a[i]);
        r = e->t == E_SUMA ? s_suma(t, e->n) : s_prod(t, e->n);
        break;
    }
    case E_POT: r = s_pot(simp(e->a[0]), simp(e->a[1])); break;
    case E_FUN:
        if (e->f >= F_ORDENES) { r = orden(e); break; }
        r = s_fun(e);
        break;
    case E_REAL:
        break;
    default: break;
    }
    prof_s--;
    if (r && !mt_err[0] && !mt_sin_memoria) r->hecho = 1;
    return r;
}

/* lista de terminos o factores (aplanando) */
struct lst { mt_e **a; int n, cap; };
static void l_ini(struct lst *l, int cap) { l->cap = cap < 8 ? 8 : cap; l->n = 0; l->a = (mt_e **)mt_mem((uint32_t)l->cap * sizeof(mt_e *)); }
static void l_pon(struct lst *l, mt_e *x)
{
    if (l->n >= l->cap) { int nc = l->cap * 2; mt_e **na = (mt_e **)mt_mem((uint32_t)nc * sizeof(mt_e *)); for (int i = 0; i < l->n; i++) na[i] = l->a[i]; l->a = na; l->cap = nc; }
    l->a[l->n++] = x;
}
static void l_ordena(struct lst *l)
{
    for (int i = 1; i < l->n; i++) { mt_e *x = l->a[i]; int j = i; while (j > 0 && e_cmp(l->a[j - 1], x) > 0) { l->a[j] = l->a[j - 1]; j--; } l->a[j] = x; }
}
static mt_e *de_lst(int t, struct lst *l, int64_t neutro)
{
    if (!l->n) return e_int(neutro);
    if (l->n == 1) return l->a[0];
    mt_e *r = e_nary(t, l->n);
    for (int i = 0; i < l->n; i++) r->a[i] = l->a[i];
    return r;
}
/* listas: operacion elemento a elemento */
static mt_e *por_elementos(int t, mt_e **x, int n)
{
    int len = -1;
    for (int i = 0; i < n; i++) if (x[i]->t == E_LISTA) { if (len < 0) len = x[i]->n; else if (len != x[i]->n) { mt_error("las listas no tienen el mismo tamano"); return e_int(0); } }
    mt_e *r = e_lista(len);
    for (int k = 0; k < len; k++) {
        mt_e **y = (mt_e **)mt_mem((uint32_t)n * sizeof(mt_e *));
        for (int i = 0; i < n; i++) y[i] = x[i]->t == E_LISTA ? x[i]->a[k] : x[i];
        r->a[k] = t == E_SUMA ? s_suma(y, n) : s_prod(y, n);
    }
    return r;
}
static void separa_coef(mt_e *t, mt_e **coef, mt_e **resto)
{
    if (t->t == E_PROD && t->n >= 2 && (t->a[0]->t == E_NUM || t->a[0]->t == E_REAL)) {
        *coef = t->a[0];
        if (t->n == 2) *resto = t->a[1];
        else { mt_e *r = e_nary(E_PROD, t->n - 1); for (int i = 1; i < t->n; i++) r->a[i - 1] = t->a[i]; *resto = r; }
        return;
    }
    *coef = e_int(1); *resto = t;
}
static mt_e *num_suma(mt_e *a, mt_e *b)
{
    if (a->t == E_NUM && b->t == E_NUM) return e_num(rac_suma(a->q, b->q));
    return e_real(f64_add(ev(a, 0, 0), ev(b, 0, 0)));
}
static mt_e *num_mul(mt_e *a, mt_e *b)
{
    if (a->t == E_NUM && b->t == E_NUM) return e_num(rac_mul(a->q, b->q));
    return e_real(f64_mul(ev(a, 0, 0), ev(b, 0, 0)));
}
static int num_cero(mt_e *a) { return (a->t == E_NUM && rac_es_cero(a->q)) || (a->t == E_REAL && f64_eq(a->r, 0)); }
static int num_uno(mt_e *a) { return a->t == E_NUM && rac_eq_i(a->q, 1); }
/* coef * resto ya simplificados */
static mt_e *con_coef(mt_e *c, mt_e *resto)
{
    if (num_uno(c)) return resto;
    if (num_cero(c)) return e_int(0);
    if (resto->t == E_PROD) {
        mt_e *r = e_nary(E_PROD, resto->n + 1); r->a[0] = c;
        for (int i = 0; i < resto->n; i++) r->a[i + 1] = resto->a[i];
        return r;
    }
    mt_e *r = e_nary(E_PROD, 2); r->a[0] = c; r->a[1] = resto;
    return r;
}
static mt_e *s_suma(mt_e **t, int n)
{
    struct lst l; l_ini(&l, n * 2);
    int hay_lista = 0;
    for (int i = 0; i < n; i++) {
        if (t[i]->t == E_SUMA) { for (int j = 0; j < t[i]->n; j++) l_pon(&l, t[i]->a[j]); }
        else l_pon(&l, t[i]);
        if (t[i]->t == E_LISTA) hay_lista = 1;
    }
    if (hay_lista) return por_elementos(E_SUMA, l.a, l.n);
    /* infinitos */
    int inf_p = 0, inf_n = 0;
    for (int i = 0; i < l.n; i++) if (l.a[i]->t == E_INF) { if (l.a[i]->f == 2) inf_n = 1; else inf_p = 1; }
    if (inf_p && inf_n) return e_real(NAN_());
    if (inf_p || inf_n) return e_inf(inf_n ? -1 : 1);
    mt_e *num = e_int(0);
    mt_e **coef = (mt_e **)mt_mem((uint32_t)(l.n + 1) * sizeof(mt_e *)), **resto = (mt_e **)mt_mem((uint32_t)(l.n + 1) * sizeof(mt_e *));
    int nr = 0;
    for (int i = 0; i < l.n; i++) {
        mt_e *x = l.a[i];
        if (x->t == E_NUM || x->t == E_REAL) { num = num_suma(num, x); continue; }
        mt_e *c, *r; separa_coef(x, &c, &r);
        int k;
        for (k = 0; k < nr; k++) if (e_eq(resto[k], r)) break;
        if (k < nr) coef[k] = num_suma(coef[k], c);
        else { coef[nr] = c; resto[nr] = r; nr++; }
    }
    struct lst o; l_ini(&o, nr + 1);
    for (int k = 0; k < nr; k++) {
        if (num_cero(coef[k]) && coef[k]->t == E_NUM) continue;
        mt_e *x = con_coef(coef[k], resto[k]);
        /* 2*(a+b) dentro de una suma: se reparte */
        if (x->t == E_PROD && x->n == 2 && x->a[0]->t == E_NUM && x->a[1]->t == E_SUMA) {
            for (int j = 0; j < x->a[1]->n; j++) { mt_e *y[2] = { x->a[0], x->a[1]->a[j] }; mt_e *z = s_prod(y, 2); mt_e *w[2] = { e_int(0), z }; (void)w; l_pon(&o, z); }
            /* vuelve a juntar */
            mt_e *rr = s_suma(o.a, o.n);
            struct lst o2; l_ini(&o2, 4); l_pon(&o2, rr);
            for (int k2 = k + 1; k2 < nr; k2++) l_pon(&o2, con_coef(coef[k2], resto[k2]));
            l_pon(&o2, num);
            return s_suma(o2.a, o2.n);
        }
        l_pon(&o, x);
    }
    l_ordena(&o);
    if (!num_cero(num) || num->t == E_REAL) {
        if (!(num->t == E_REAL && f64_eq(num->r, 0) && o.n)) {
            /* el numero va delante en el arbol (al imprimir se pone al final) */
            l_pon(&o, num); for (int i = o.n - 1; i > 0; i--) o.a[i] = o.a[i - 1]; o.a[0] = num;
        }
    }
    return pliega_real(de_lst(E_SUMA, &o, 0));
}
static void base_exp(mt_e *f, mt_e **b, mt_e **x)
{
    if (f->t == E_POT) { *b = f->a[0]; *x = f->a[1]; }
    else { *b = f; *x = e_int(1); }
}
static int es_matriz_o_vec(mt_e *e) { return e->t == E_LISTA; }
mt_e *mt_matmul(mt_e *a, mt_e *b);
static mt_e *s_prod(mt_e **t, int n)
{
    struct lst l; l_ini(&l, n * 2);
    int listas = 0;
    for (int i = 0; i < n; i++) {
        if (t[i]->t == E_PROD) { for (int j = 0; j < t[i]->n; j++) l_pon(&l, t[i]->a[j]); }
        else l_pon(&l, t[i]);
        if (t[i]->t == E_LISTA) listas++;
    }
    if (listas) {
        /* matriz * matriz o matriz * vector: producto de matrices */
        int fa, ca;
        if (listas == 2 && l.n == 2 && e_es_matriz(l.a[0], &fa, &ca) && (e_es_matriz(l.a[1], 0, 0) || l.a[1]->t == E_LISTA)) return mt_matmul(l.a[0], l.a[1]);
        if (listas >= 2) {
            /* escalares fuera, y producto de matrices por orden */
            mt_e *esc = e_int(1); mt_e *m = 0; int matmul = 1;
            for (int i = 0; i < l.n; i++) {
                if (l.a[i]->t != E_LISTA) { mt_e *y[2] = { esc, l.a[i] }; esc = s_prod(y, 2); continue; }
                if (!m) { m = l.a[i]; continue; }
                if (e_es_matriz(m, 0, 0)) m = mt_matmul(m, l.a[i]);
                else { matmul = 0; mt_e *y[2] = { m, l.a[i] }; m = por_elementos(E_PROD, y, 2); }
            }
            (void)matmul;
            mt_e *y[2] = { esc, m };
            return por_elementos(E_PROD, y, 2);
        }
        return por_elementos(E_PROD, l.a, l.n);
    }
    (void)es_matriz_o_vec;
    int inf = 0, infneg = 0;
    mt_e *coef = e_int(1);
    mt_e **bases = 0, **exps = 0;
    int nb = 0;
    for (int pasada = 0; pasada < 3; pasada++) {
        bases = (mt_e **)mt_mem((uint32_t)(l.n + 1) * sizeof(mt_e *)); exps = (mt_e **)mt_mem((uint32_t)(l.n + 1) * sizeof(mt_e *));
        for (int i = 0; i < l.n; i++) {
            mt_e *f = l.a[i];
            if (f->t == E_NUM || f->t == E_REAL) { coef = num_mul(coef, f); continue; }
            if (f->t == E_INF) { inf = 1; if (f->f == 2) infneg ^= 1; continue; }
            mt_e *b, *x; base_exp(f, &b, &x);
            int k;
            for (k = 0; k < nb; k++) if (e_eq(bases[k], b)) break;
            if (k < nb) { mt_e *y[2] = { exps[k], x }; exps[k] = s_suma(y, 2); }
            else { bases[nb] = b; exps[nb] = x; nb++; }
        }
        /* rehace las potencias; lo que salga numerico va al coeficiente */
        struct lst o; l_ini(&o, nb + 1);
        int otra = 0;
        for (int k = 0; k < nb; k++) {
            mt_e *p = s_pot(bases[k], exps[k]);
            if (p->t == E_NUM || p->t == E_REAL) { coef = num_mul(coef, p); continue; }
            if (p->t == E_PROD) { otra = 1; for (int j = 0; j < p->n; j++) l_pon(&o, p->a[j]); continue; }
            l_pon(&o, p);
        }
        if (!otra || pasada == 2) {
            if (inf) {
                if (num_cero(coef)) return e_real(NAN_());
                int s = ((coef->t == E_NUM ? rac_signo(coef->q) < 0 : (int)(coef->r >> 63))) ^ infneg;
                if (!o.n) return e_inf(s ? -1 : 1);
                l_pon(&o, e_inf(s ? -1 : 1)); coef = e_int(1);
            }
            if (num_cero(coef) && coef->t == E_NUM) return e_int(0);
            l_ordena(&o);
            if (!o.n) return coef;
            /* numero * (a + b) solo: se reparte, como hacen los CAS */
            if (o.n == 1 && o.a[0]->t == E_SUMA && coef->t == E_NUM && !num_uno(coef)) {
                mt_e *s = o.a[0];
                mt_e **y = (mt_e **)mt_mem((uint32_t)s->n * sizeof(mt_e *));
                for (int j = 0; j < s->n; j++) { mt_e *z[2] = { coef, s->a[j] }; y[j] = s_prod(z, 2); }
                return s_suma(y, s->n);
            }
            return pliega_real(con_coef(coef, de_lst(E_PROD, &o, 1)));
        }
        l = o; nb = 0;
    }
    return coef;
}

/* --------- potencias de numeros: raices exactas */
static const uint16_t PRIMOS_P[] = { 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71, 73, 79, 83, 89, 97 };
/* m^(1/q) = fuera * dentro^(1/q), m > 0 entero */
static void saca_potencias(mt_ent m, uint32_t q, mt_ent *fuera, mt_ent *dentro)
{
    mt_ent fu = ent_de(1), de = ent_de(1);
    int ex; mt_ent rz = ent_raiz_ent(m, q, &ex);
    if (ex) { *fuera = rz; *dentro = ent_de(1); return; }
    /* primos pequenos */
    for (uint32_t p = 2; p < 2000 && !mt_sin_memoria; p += (p == 2 ? 1 : 2)) {
        int esp = 1; for (uint32_t d = 3; d * d <= p; d += 2) if (p % d == 0) { esp = 0; break; }
        if (!esp) continue;
        mt_ent P = ent_de(p);
        uint32_t k = 0;
        for (;;) { mt_ent qq, rr; ent_divmod(m, P, &qq, &rr); if (rr.n) break; m = qq; k++; }
        if (k) { fu = ent_mul(fu, ent_pot(P, k / q)); de = ent_mul(de, ent_pot(P, k % q)); }
        if (m.n == 1 && m.d[0] == 1) break;
    }
    /* lo que queda puede ser una potencia perfecta */
    if (!(m.n == 1 && m.d[0] == 1)) {
        rz = ent_raiz_ent(m, q, &ex);
        if (ex) fu = ent_mul(fu, rz); else de = ent_mul(de, m);
    }
    (void)PRIMOS_P;
    *fuera = fu; *dentro = de;
}
/* n^(r/q) con n entero > 0, 0 < r < q */
static mt_e *raiz_ent(mt_ent n, int64_t r, int64_t q)
{
    if (n.n == 1 && n.d[0] == 1) return e_int(1);
    mt_ent fu, de;
    saca_potencias(n, (uint32_t)q, &fu, &de);
    /* (fu^q * de)^(r/q) = fu^r * de^(r/q) */
    mt_e *c = e_num(rac_ent(ent_pot(fu, (uint32_t)r)));
    if (de.n == 1 && de.d[0] == 1) return c;
    /* de puede ser potencia j-esima con j | q: de^(r/q) = t^(r j / q) */
    int64_t rr = r, qq = q;
    for (int64_t j = qq; j >= 2; j--) {
        if (qq % j) continue;
        int ex; mt_ent t = ent_raiz_ent(de, (uint32_t)j, &ex);
        if (ex) { de = t; rr = rr * j; int64_t g = rr, h = qq; while (h) { int64_t z = g % h; g = h; h = z; } rr /= g; qq /= g; break; }
    }
    mt_e *pw = e_pot(e_num(rac_ent(de)), e_frac(rr, qq));
    if (rr >= qq) { /* no deberia pasar */ }
    if (num_uno(c)) return pw;
    return con_coef(c, pw);
}
/* q^(x) con q racional y x racional no entero */
static mt_e *pot_rac(mt_rac b, mt_rac x)
{
    int64_t p, q;
    if (!ent_a_i64(x.n, &p) || !ent_a_i64(x.d, &q) || q > 64) return 0;
    if (rac_signo(b) < 0) {
        mt_e *m = pot_rac(rac_neg(b), x);
        if (!m) return 0;
        if (q & 1) return (p & 1) ? s_prod((mt_e *[]){ e_int(-1), m }, 2) : m;
        if (q == 2) { /* (-1)^(p/2) = i^p */ mt_e *ip = s_pot(e_const(C_I), e_int(p)); mt_e *y[2] = { ip, m }; return s_prod(y, 2); }
        return 0;
    }
    /* p = k q + r */
    int64_t k = p / q, r = p % q; if (r < 0) { r += q; k--; }
    mt_rac bk; if (rac_pot(b, k, &bk)) return 0;
    mt_e *f1 = e_num(bk);
    /* b^(r/q) = n^(r/q) * d^(-r/q) = n^(r/q) * d^((q-r)/q) / d */
    mt_e *fn = raiz_ent(b.n, r, q);
    mt_e *y[4]; int ny = 0;
    y[ny++] = f1; y[ny++] = fn;
    if (!(b.d.n == 1 && b.d.d[0] == 1)) { y[ny++] = raiz_ent(b.d, q - r, q); y[ny++] = e_num(rac_red(ent_de(1), b.d)); }
    /* producto sin volver a s_pot de numeros (evita bucles): se monta a mano */
    mt_rac c = rac_de(1, 1); struct lst o; l_ini(&o, 6);
    for (int i = 0; i < ny; i++) {
        mt_e *f = y[i];
        if (f->t == E_NUM) { c = rac_mul(c, f->q); continue; }
        if (f->t == E_PROD) { for (int j = 0; j < f->n; j++) { if (f->a[j]->t == E_NUM) c = rac_mul(c, f->a[j]->q); else l_pon(&o, f->a[j]); } continue; }
        l_pon(&o, f);
    }
    /* juntar bases iguales (p.ej. 2^(1/2) de numerador y denominador) */
    for (int i = 0; i < o.n; i++) for (int j = i + 1; j < o.n; j++) {
        if (o.a[i]->t == E_POT && o.a[j]->t == E_POT && e_eq(o.a[i]->a[0], o.a[j]->a[0])) {
            mt_rac s = rac_suma(o.a[i]->a[1]->q, o.a[j]->a[1]->q);
            mt_e *z = pot_rac(o.a[i]->a[0]->q, s);
            if (!z) continue;
            o.a[j] = o.a[--o.n];
            if (z->t == E_NUM) { c = rac_mul(c, z->q); o.a[i] = o.a[--o.n]; i--; break; }
            o.a[i] = z; break;
        }
    }
    l_ordena(&o);
    if (!o.n) return e_num(c);
    return con_coef(e_num(c), de_lst(E_PROD, &o, 1));
}
mt_e *mt_matinv(mt_e *m);
static mt_e *s_pot(mt_e *b, mt_e *x)
{
    int64_t xi;
    if (b->t == E_LISTA) {
        int f, c;
        if (e_es_matriz(b, &f, &c) && f == c && e_es_int(x, &xi)) {
            if (xi < 0) { b = mt_matinv(b); xi = -xi; if (mt_err[0]) return b; }
            if (xi > 1000) { mt_error("exponente demasiado grande"); return b; }
            mt_e *r = 0, *p = b;
            while (xi) { if (xi & 1) r = r ? mt_matmul(r, p) : p; xi >>= 1; if (xi) p = mt_matmul(p, p); }
            if (!r) { /* identidad */ r = e_lista(f); for (int i = 0; i < f; i++) { r->a[i] = e_lista(f); for (int j = 0; j < f; j++) r->a[i]->a[j] = e_int(i == j); } }
            return r;
        }
        mt_e *r = e_lista(b->n);
        for (int i = 0; i < b->n; i++) r->a[i] = s_pot(b->a[i], x);
        return r;
    }
    if (x->t == E_LISTA) { mt_e *r = e_lista(x->n); for (int i = 0; i < x->n; i++) r->a[i] = s_pot(b, x->a[i]); return r; }
    if (num_cero(x) && x->t == E_NUM) return e_int(1);
    if (num_uno(x)) return b;
    if (b->t == E_NUM && rac_eq_i(b->q, 1)) return e_int(1);
    if (b->t == E_NUM && rac_es_cero(b->q)) {
        if (x->t == E_NUM && rac_signo(x->q) > 0) return e_int(0);
        if (x->t == E_NUM || x->t == E_REAL) { mt_error("division por cero"); return e_int(0); }
    }
    if (b->t == E_INF) {
        if (x->t == E_NUM && rac_signo(x->q) < 0) return e_int(0);
        if (x->t == E_NUM && rac_signo(x->q) > 0) { if (b->f == 2 && rac_es_ent(x->q) && ent_par(x->q.n)) return e_inf(1); return b->f == 2 && !rac_es_ent(x->q) ? e_real(NAN_()) : e_inf(b->f == 2 ? -1 : 1); }
    }
    if (b->t == E_NUM && x->t == E_NUM) {
        if (rac_es_ent(x->q)) {
            int64_t e;
            mt_rac r;
            if (ent_a_i64(x->q.n, &e) && !rac_pot(b->q, e, &r)) return e_num(r);
            /* demasiado grande: aproximado */
            f64 v = f64_pow(rac_a_f64(b->q), rac_a_f64(x->q));
            if (f64_is_finite(v)) { mt_anota("resultado aproximado (el valor exacto es demasiado grande)"); return e_real(v); }
            mt_error("el resultado es demasiado grande");
            return e_int(0);
        }
        mt_e *r = pot_rac(b->q, x->q);
        if (r) return r;
    }
    if ((b->t == E_REAL && e_es_cte(x)) || (x->t == E_REAL && e_es_cte(b))) {
        f64 v = ev(e_pot(b, x), 0, 0);
        if (!f64_is_nan(v)) return e_real(v);
    }
    /* i^n */
    if (b->t == E_CONST && b->f == C_I && e_es_int(x, &xi)) {
        int m = (int)(((xi % 4) + 4) % 4);
        return m == 0 ? e_int(1) : m == 1 ? e_const(C_I) : m == 2 ? e_int(-1) : s_prod((mt_e *[]){ e_int(-1), e_const(C_I) }, 2);
    }
    /* e^ln(y) = y; e^(k ln y) = y^k */
    if (b->t == E_CONST && b->f == C_E) {
        if (x->t == E_FUN && x->f == F_LN) return x->a[0];
        if (x->t == E_PROD && x->n == 2 && x->a[0]->t == E_NUM && x->a[1]->t == E_FUN && x->a[1]->f == F_LN) return s_pot(x->a[1]->a[0], x->a[0]);
    }
    /* (a^y)^x */
    if (b->t == E_POT) {
        mt_e *y = b->a[1];
        int ok = e_es_int(x, &xi);
        if (!ok && y->t == E_NUM && x->t == E_NUM) {
            /* (a^(p))^(q): seguro si y es impar entero o a > 0 */
            int64_t yi;
            if (e_es_int(y, &yi) && (yi & 1)) ok = 1;
            if (b->a[0]->t == E_NUM && rac_signo(b->a[0]->q) > 0) ok = 1;
            if (b->a[0]->t == E_CONST && b->a[0]->f != C_I) ok = 1;
            /* (x^(1/2))^2 = x */
            if (!rac_es_ent(y->q) && rac_es_ent(rac_mul(y->q, x->q))) ok = 1;
        }
        if (b->a[0]->t == E_CONST && b->a[0]->f == C_E) ok = 1;
        if (ok) { mt_e *z[2] = { y, x }; return s_pot(b->a[0], s_prod(z, 2)); }
    }
    /* (a*b)^n */
    if (b->t == E_PROD) {
        if (e_es_int(x, &xi)) {
            mt_e **y = (mt_e **)mt_mem((uint32_t)b->n * sizeof(mt_e *));
            for (int i = 0; i < b->n; i++) y[i] = s_pot(b->a[i], x);
            return s_prod(y, b->n);
        }
        /* coeficiente positivo y factores constantes positivos fuera */
        if (b->a[0]->t == E_NUM && rac_signo(b->a[0]->q) > 0) {
            mt_e *c, *resto; separa_coef(b, &c, &resto);
            mt_e *y[2] = { s_pot(c, x), s_pot(resto, x) };
            return s_prod(y, 2);
        }
    }
    if (x->t == E_INF) {
        if (b->t == E_NUM) {
            int c = rac_cmp(rac_ent(ent_abs(b->q.n)), rac_ent(b->q.d));
            if (x->f == 1) { if (c < 0) return e_int(0); if (c > 0 && rac_signo(b->q) > 0) return e_inf(1); }
            else { if (c > 0) return e_int(0); if (c < 0 && rac_signo(b->q) > 0) return e_inf(1); }
        }
        if (b->t == E_CONST && b->f != C_I) return x->f == 1 ? e_inf(1) : e_int(0);
    }
    return e_pot(b, x);
}

/* --------- funciones */
static mt_e *raiz2(int n) { return e_pot(e_int(n), e_frac(1, 2)); }
static mt_e *mitad(mt_e *x) { return s_prod((mt_e *[]){ e_frac(1, 2), x }, 2); }
/* sin(m pi / 12) para m multiplo de 2 o 3; 0 si no es un angulo notable */
static mt_e *seno12(int m)
{
    m = ((m % 24) + 24) % 24;
    int neg = 0; if (m >= 12) { neg = 1; m -= 12; }
    mt_e *v = 0;
    switch (m) {
    case 0: v = e_int(0); break;
    case 2: case 10: v = e_frac(1, 2); break;
    case 3: case 9: v = mitad(raiz2(2)); break;
    case 4: case 8: v = mitad(raiz2(3)); break;
    case 6: v = e_int(1); break;
    default: return 0;
    }
    return neg ? s_prod((mt_e *[]){ e_int(-1), v }, 2) : v;
}
/* x = q * pi: devuelve 1 y q */
static int multiplo_pi(mt_e *x, mt_rac *q)
{
    if (x->t == E_NUM && rac_es_cero(x->q)) { *q = x->q; return 1; }
    if (x->t == E_CONST && x->f == C_PI) { *q = rac_de(1, 1); return 1; }
    if (x->t == E_PROD && x->n == 2 && x->a[0]->t == E_NUM && x->a[1]->t == E_CONST && x->a[1]->f == C_PI) { *q = x->a[0]->q; return 1; }
    return 0;
}
static int angulo12(mt_e *x, int *m)
{
    mt_rac q; if (!multiplo_pi(x, &q)) return 0;
    mt_rac t = rac_mul(q, rac_de(12, 1));
    if (!rac_es_ent(t)) return 0;
    /* reduce modulo 24 */
    mt_ent qq, rr; ent_divmod(t.n, ent_de(24), &qq, &rr);
    int64_t v; ent_a_i64(rr, &v);
    *m = (int)v;
    return 1;
}
static mt_e *neg_de(mt_e *x) { return s_prod((mt_e *[]){ e_int(-1), x }, 2); }
static mt_e *trig_exacta(int f, mt_e *x)
{
    int m;
    if (!angulo12(x, &m)) return 0;
    mt_e *s = seno12(m), *c = seno12(m + 6);
    if (!s || !c) return 0;
    if (f == F_SIN) return s;
    if (f == F_COS) return c;
    if (num_cero(c)) { mt_error(f == F_TAN ? "la tangente no esta definida en ese angulo" : "no esta definido en ese angulo"); return e_int(0); }
    if (f == F_TAN) return s_prod((mt_e *[]){ s, s_pot(c, e_int(-1)) }, 2);
    if (f == F_SEC) return s_pot(c, e_int(-1));
    if (num_cero(s)) { mt_error("no esta definido en ese angulo"); return e_int(0); }
    if (f == F_CSC) return s_pot(s, e_int(-1));
    if (f == F_COT) return s_prod((mt_e *[]){ c, s_pot(s, e_int(-1)) }, 2);
    return 0;
}
static mt_e *atrig_exacta(int f, mt_e *x)
{
    /* valores notables */
    static const int MS[] = { 0, 2, 3, 4, 6 };
    if (f == F_ATAN) {
        mt_e *v[4] = { e_int(0), simp(e_pot(e_int(3), e_frac(-1, 2))), e_int(1), raiz2(3) };
        int a[4] = { 0, 2, 3, 4 };
        for (int i = 0; i < 4; i++) {
            v[i] = simp(v[i]);
            if (e_eq(x, v[i])) return s_prod((mt_e *[]){ e_frac(a[i], 12), e_const(C_PI) }, 2);
            if (i && e_eq(x, neg_de(v[i]))) return s_prod((mt_e *[]){ e_frac(-a[i], 12), e_const(C_PI) }, 2);
        }
        return 0;
    }
    for (int i = 0; i < 5; i++) {
        mt_e *s = simp(seno12(MS[i]));
        int m = -1;
        if (e_eq(x, s)) m = MS[i];
        else if (i && e_eq(x, neg_de(s))) m = -MS[i];
        if (m == -1 && !(i == 0)) continue;
        if (m == -1) continue;
        mt_rac q = rac_de(m, 12);
        if (f == F_ACOS) q = rac_resta(rac_de(1, 2), q);
        if (rac_es_cero(q)) return e_int(0);
        return s_prod((mt_e *[]){ e_num(q), e_const(C_PI) }, 2);
    }
    return 0;
}
static mt_e *mt_factorial(int64_t n)
{
    if (n < 0) { mt_error("factorial de un negativo"); return e_int(0); }
    if (n > 100000) { mt_error("factorial demasiado grande"); return e_int(0); }
    return e_num(rac_ent(ent_prod_rango(1, n)));
}
static mt_e *comb_ent(int64_t n, int64_t k, int perm)
{
    if (k < 0 || n < 0 || k > n) return e_int(0);
    if (n > 100000) { mt_error("numeros demasiado grandes"); return e_int(0); }
    if (!perm && k > n - k) k = n - k;
    mt_ent r = ent_prod_rango(n - k + 1, n);
    if (!perm) { mt_ent q, rr; ent_divmod(r, ent_prod_rango(1, k), &q, &rr); r = q; }
    return e_num(rac_ent(r));
}
/* positiva para todo valor real de las variables (cuando esta definida) */
static int es_positivo(const mt_e *e)
{
    int64_t k;
    switch (e->t) {
    case E_NUM: return rac_signo(e->q) >= 0;
    case E_REAL: return !(e->r >> 63);
    case E_CONST: return e->f != C_I;
    case E_POT:
        if (e->a[0]->t == E_CONST && e->a[0]->f != C_I) return 1;
        if (e->a[0]->t == E_NUM && rac_signo(e->a[0]->q) > 0) return 1;
        if (e_es_int(e->a[1], &k) && !(k & 1)) return 1;
        if (e->a[1]->t == E_NUM && ent_par(e->a[1]->q.d)) return 1;           /* raiz par */
        return es_positivo(e->a[0]);
    case E_SUMA: case E_PROD: for (int i = 0; i < e->n; i++) if (!es_positivo(e->a[i])) return 0; return 1;
    case E_FUN: return e->f == F_ABS || e->f == F_COSH || (e->f == F_EXP);
    }
    return 0;
}
static int todos_num(mt_e *e) { for (int i = 0; i < e->n; i++) if (e->a[i]->t != E_NUM) return 0; return 1; }
static int alguno_real(mt_e *e) { for (int i = 0; i < e->n; i++) if (tiene_real(e->a[i])) return 1; return 0; }
static mt_e *s_fun_cuerpo(mt_e *e) __attribute__((noinline));
static mt_e *s_fun(mt_e *e0)
{
    /* argumentos simplificados (marco pequeno durante la recursion) */
    mt_e *e = e_nary(E_FUN, e0->n); e->f = e0->f; e->s = e0->s;
    for (int i = 0; i < e0->n; i++) e->a[i] = simp(e0->a[i]);
    if (mt_err[0]) return e;
    return s_fun_cuerpo(e);
}
static mt_e *s_fun_cuerpo(mt_e *e)
{
    int f = e->f;
    if (f == F_NADA) {
        /* x(2) sin definir: producto */
        if (e->n == 1) {
            mt_e *v = !mt_strcmp(e->s, "e") ? e_const(C_E) : !mt_strcmp(e->s, "i") ? e_const(C_I) : e_var(e->s);
            return s_prod((mt_e *[]){ v, e->a[0] }, 2);
        }
        return e;
    }
    if (f == F_EXCEL) {
        if (e_es_cte(e) && !tiene_lista(e)) {
            mt_e *r = mt_excel_expr(e);
            if (r) return r;
        }
        return e;
    }
    /* listas: elemento a elemento (salvo las que reciben varios valores) */
    if (f != F_MAX && f != F_MIN && f != F_MCD && f != F_MCM && e->n >= 1 && e->a[0]->t == E_LISTA) {
        mt_e *r = e_lista(e->a[0]->n);
        for (int i = 0; i < e->a[0]->n; i++) { mt_e *g = e_nary(E_FUN, e->n); g->f = e->f; g->s = e->s; g->a[0] = e->a[0]->a[i]; for (int j = 1; j < e->n; j++) g->a[j] = e->a[j]; r->a[i] = s_fun(g); }
        return r;
    }
    if ((f == F_MAX || f == F_MIN || f == F_MCD || f == F_MCM) && e->n == 1 && e->a[0]->t == E_LISTA) { mt_e *g = e_nary(E_FUN, e->a[0]->n); g->f = e->f; for (int i = 0; i < g->n; i++) g->a[i] = e->a[0]->a[i]; e = g; }
    mt_e *x = e->n ? e->a[0] : 0;
    /* con algun decimal inexacto y sin variables: numerico */
    if (alguno_real(e) && e_es_cte(e)) { f64 v = ev(e, 0, 0); return e_real(v); }
    int64_t n, k;
    switch (f) {
    case F_SIN: case F_COS: case F_TAN: case F_SEC: case F_CSC: case F_COT: {
        mt_e *r = trig_exacta(f, x);
        if (r) return simp(r);
        /* paridad: sin(-x) = -sin(x) */
        if (es_negativo(x)) {
            mt_e *g = e_fun(f, 1, neg_de(x), 0);
            g = s_fun(g);
            return (f == F_COS || f == F_SEC) ? g : neg_de(g);
        }
        if (f == F_SEC) return s_pot(s_fun(e_fun(F_COS, 1, x, 0)), e_int(-1));
        if (f == F_CSC) return s_pot(s_fun(e_fun(F_SIN, 1, x, 0)), e_int(-1));
        if (f == F_COT) return s_pot(s_fun(e_fun(F_TAN, 1, x, 0)), e_int(-1));
        /* sin(asin(y)) = y */
        if (x->t == E_FUN && ((f == F_SIN && x->f == F_ASIN) || (f == F_COS && x->f == F_ACOS) || (f == F_TAN && x->f == F_ATAN))) return x->a[0];
        return e;
    }
    case F_ASIN: case F_ACOS: case F_ATAN: {
        mt_e *r = atrig_exacta(f, x);
        if (r) return r;
        if (x->t == E_NUM && (f != F_ATAN) && rac_cmp(rac_ent(ent_abs(x->q.n)), rac_ent(x->q.d)) > 0) { mt_error(f == F_ASIN ? "arcoseno fuera de [-1, 1]" : "arcocoseno fuera de [-1, 1]"); return e; }
        if (es_negativo(x) && f != F_ACOS) return neg_de(s_fun(e_fun(f, 1, neg_de(x), 0)));
        return e;
    }
    case F_SINH: case F_TANH: case F_ASINH: case F_ATANH:
        if (num_cero(x)) return e_int(0);
        if (es_negativo(x)) return neg_de(s_fun(e_fun(f, 1, neg_de(x), 0)));
        return e;
    case F_COSH:
        if (num_cero(x)) return e_int(1);
        if (es_negativo(x)) return s_fun(e_fun(f, 1, neg_de(x), 0));
        return e;
    case F_ACOSH:
        if (e_es(x, 1)) return e_int(0);
        return e;
    case F_LN:
        if (e_es(x, 1)) return e_int(0);
        if (x->t == E_NUM && rac_es_cero(x->q)) { mt_error("el logaritmo de 0 no esta definido"); return e; }
        if (x->t == E_CONST && x->f == C_E) return e_int(1);
        if (x->t == E_POT && x->a[0]->t == E_CONST && x->a[0]->f == C_E) return x->a[1];
        if (x->t == E_POT && x->a[1]->t == E_NUM && !e_es_cte(x->a[0])) {
            /* ln(u^k) = k ln(u) (k con numerador impar) o k ln|u| */
            mt_e *u = x->a[0];
            if (!ent_par(x->a[1]->q.n)) return s_prod((mt_e *[]){ x->a[1], s_fun(e_fun(F_LN, 1, u, 0)) }, 2);
            return s_prod((mt_e *[]){ x->a[1], s_fun(e_fun(F_LN, 1, s_fun(e_fun(F_ABS, 1, u, 0)), 0)) }, 2);
        }
        if (x->t == E_NUM && rac_signo(x->q) < 0) { mt_error("el logaritmo de un negativo no es real"); return e; }
        return e;
    case F_LOG: {
        mt_e *b = e->a[1];
        if (e_es(x, 1)) return e_int(0);
        if (x->t == E_NUM && rac_signo(x->q) <= 0) { mt_error(rac_es_cero(x->q) ? "el logaritmo de 0 no esta definido" : "el logaritmo de un negativo no es real"); return e; }
        if (e_eq(x, b)) return e_int(1);
        if (x->t == E_POT && e_eq(x->a[0], b)) return x->a[1];
        if (b->t == E_CONST && b->f == C_E) return s_fun(e_fun(F_LN, 1, x, 0));
        if (x->t == E_NUM && b->t == E_NUM && rac_signo(b->q) > 0 && !rac_eq_i(b->q, 1)) {
            /* log exacto si x = b^k (k entero o racional pequeno) */
            f64 est = f64_div(f64_log(rac_a_f64(x->q)), f64_log(rac_a_f64(b->q)));
            for (int den = 1; den <= 6; den++) {
                f64 t = f64_round(f64_mul(est, F(den)));
                if (!f64_is_finite(t)) break;
                int64_t kn = f64_to_i64(t);
                if (kn > 100000 || kn < -100000) break;
                mt_e *p = s_pot(b, e_frac(kn, den));
                if (p->t == E_NUM && !rac_cmp(p->q, x->q)) return e_frac(kn, den);
            }
        }
        return e;
    }
    case F_ABS:
        if (x->t == E_NUM) return e_num(rac_signo(x->q) < 0 ? rac_neg(x->q) : x->q);
        if (es_positivo(x)) return x;
        if (x->t == E_INF) return e_inf(1);
        if (es_negativo(x)) return s_fun(e_fun(F_ABS, 1, neg_de(x), 0));
        if (e_es_cte(x) && !e_tiene(x, "i")) { f64 v = ev(x, 0, 0); if (f64_is_finite(v) && f64_lt(0, v)) return x; if (f64_is_finite(v) && f64_lt(v, 0)) return neg_de(x); }
        if (x->t == E_FUN && x->f == F_ABS) return x;
        return e;
    case F_SIGNO:
        if (x->t == E_NUM) return e_int(rac_signo(x->q));
        if (e_es_cte(x)) { f64 v = ev(x, 0, 0); if (f64_is_finite(v)) return e_int(f64_eq(v, 0) ? 0 : (v >> 63) ? -1 : 1); }
        return e;
    case F_SUELO: case F_TECHO: case F_TRUNC: case F_REDONDEA: {
        mt_rac q; int exacto = 0;
        int64_t dig = 0;
        if (e->n > 1) { if (!e_es_int(e->a[1], &dig) || dig > 1000 || dig < -1000) return e; }
        if (x->t == E_NUM) { q = x->q; exacto = 1; }
        else if (e_es_cte(x)) {
            f64 v = ev(x, 0, 0);
            if (!f64_is_finite(v)) return e;
            /* solo si no esta pegado a un entero */
            f64 m = f64_mul(v, f64_pow(F(10), F(dig)));
            f64 fr = f64_sub(m, f64_floor(m));
            if (f64_lt(fr, f64_parse("1e-9", 0)) || f64_lt(f64_parse("0.999999999", 0), fr) || (f == F_REDONDEA && f64_lt(fabs_(f64_sub(fr, HALF())), f64_parse("1e-9", 0)))) return e;
            if (rac_de_f64(v, &q)) return e;
            exacto = 1;
        }
        if (!exacto) return e;
        mt_rac esc; rac_pot(rac_de(10, 1), dig, &esc);
        mt_rac m = rac_mul(q, esc), r;
        if (f == F_SUELO) r = rac_suelo(m);
        else if (f == F_TECHO) r = rac_neg(rac_suelo(rac_neg(m)));
        else if (f == F_TRUNC) r = rac_signo(m) < 0 ? rac_neg(rac_suelo(rac_neg(m))) : rac_suelo(m);
        else { /* redondeo como la hoja: mitades lejos del cero */
            mt_rac a = rac_signo(m) < 0 ? rac_neg(m) : m;
            r = rac_suelo(rac_suma(a, rac_de(1, 2)));
            if (rac_signo(m) < 0) r = rac_neg(r);
        }
        mt_rac out; rac_div(r, esc, &out);
        return e_num(out);
    }
    case F_FACT:
        if (e_es_int(x, &n)) return mt_factorial(n);
        if (x->t == E_NUM) { /* gamma(x+1) */ return e; }
        return e;
    case F_GAMMA:
        if (e_es_int(x, &n)) { if (n <= 0) { mt_error("gamma no esta definida en enteros no positivos"); return e; } return mt_factorial(n - 1); }
        if (x->t == E_NUM && rac_cmp(x->q, rac_de(1, 2)) == 0) return e_pot(e_const(C_PI), e_frac(1, 2));
        return e;
    case F_MCD: case F_MCM: {
        if (!todos_num(e)) return e;
        mt_ent g = ent_de(f == F_MCD ? 0 : 1);
        for (int i = 0; i < e->n; i++) {
            if (!rac_es_ent(e->a[i]->q)) { mt_error("mcd y mcm piden enteros"); return e; }
            mt_ent v = ent_abs(e->a[i]->q.n);
            if (f == F_MCD) g = ent_mcd(g, v);
            else { if (!v.n) { g = ent_de(0); break; } mt_ent d = ent_mcd(g, v), q, r; ent_divmod(ent_mul(g, v), d, &q, &r); g = q; }
        }
        return e_num(rac_ent(g));
    }
    case F_MOD:
        if (todos_num(e)) {
            mt_rac a = e->a[0]->q, b = e->a[1]->q, q;
            if (rac_div(a, b, &q)) { mt_error("modulo entre 0"); return e; }
            return e_num(rac_resta(a, rac_mul(b, rac_suelo(q))));
        }
        return e;
    case F_COMB: case F_PERM:
        if (e_es_int(e->a[0], &n) && e_es_int(e->a[1], &k)) return comb_ent(n, k, f == F_PERM);
        return e;
    case F_FIB:
        if (e_es_int(x, &n)) {
            if (n < 0 || n > 1000000) { mt_error("fib: n entre 0 y 1000000"); return e; }
            mt_ent a, b; ent_fib(n, &a, &b);
            return e_num(rac_ent(a));
        }
        return e;
    case F_MAX: case F_MIN: {
        if (!e_es_cte(e)) return e;
        int best = 0; f64 bv = ev(e->a[0], 0, 0);
        for (int i = 1; i < e->n; i++) {
            int c;
            if (e->a[i]->t == E_NUM && e->a[best]->t == E_NUM) c = rac_cmp(e->a[i]->q, e->a[best]->q);
            else { f64 v = ev(e->a[i], 0, 0); c = f64_lt(v, bv) ? -1 : f64_lt(bv, v) ? 1 : 0; }
            if ((f == F_MAX && c > 0) || (f == F_MIN && c < 0)) { best = i; bv = ev(e->a[i], 0, 0); }
        }
        return e->a[best];
    }
    case F_ATAN2:
        if (e_es_cte(e)) {
            mt_e *y = e->a[0], *xx = e->a[1];
            if (num_cero(y) && xx->t == E_NUM && rac_signo(xx->q) > 0) return e_int(0);
            if (e_eq(y, xx) && xx->t == E_NUM && rac_signo(xx->q) > 0) return s_prod((mt_e *[]){ e_frac(1, 4), e_const(C_PI) }, 2);
        }
        return e;
    case F_HIP:
        return simp(e_pot(e_suma(e_pot(e->a[0], e_int(2)), e_pot(e->a[1], e_int(2))), e_frac(1, 2)));
    case F_ERF:
        if (num_cero(x)) return e_int(0);
        if (es_negativo(x)) return neg_de(s_fun(e_fun(f, 1, neg_de(x), 0)));
        return e;
    }
    return e;
}

/* ---------------------------------------------------------------- expandir */
static mt_e *mul_expandido(mt_e *a, mt_e *b)
{
    /* (suma) * (suma) termino a termino */
    int na = a->t == E_SUMA ? a->n : 1, nb = b->t == E_SUMA ? b->n : 1;
    if ((int64_t)na * nb > 20000) { mt_error("la expansion es demasiado grande"); return e_int(0); }
    mt_e **t = (mt_e **)mt_mem((uint32_t)(na * nb) * sizeof(mt_e *));
    int k = 0;
    for (int i = 0; i < na; i++) for (int j = 0; j < nb; j++) {
        mt_e *x = a->t == E_SUMA ? a->a[i] : a, *y = b->t == E_SUMA ? b->a[j] : b;
        t[k++] = s_prod((mt_e *[]){ x, y }, 2);
    }
    return s_suma(t, k);
}
mt_e *expande(mt_e *e)
{
    if (mt_pila_llena()) { mt_error("la expresion es demasiado compleja (anidada)"); return e; }
    e = simp(e);
    if (mt_err[0] || mt_sin_memoria) return e;
    switch (e->t) {
    case E_SUMA: case E_LISTA: case E_IGUAL: {
        mt_e *r = e_nary(e->t, e->n);
        for (int i = 0; i < e->n; i++) r->a[i] = expande(e->a[i]);
        return simp(r);
    }
    case E_PROD: {
        mt_e *r = e_int(1);
        for (int i = 0; i < e->n; i++) { r = mul_expandido(r, expande(e->a[i])); if (mt_err[0]) return e; }
        return r;
    }
    case E_POT: {
        mt_e *b = expande(e->a[0]); int64_t n;
        if (b->t == E_SUMA && e_es_int(e->a[1], &n) && n > 1 && n <= 60) {
            mt_e *r = b;
            for (int64_t i = 1; i < n; i++) { r = mul_expandido(r, b); if (mt_err[0]) return e; }
            return r;
        }
        if (b->t == E_SUMA && e_es_int(e->a[1], &n) && n < -1 && n >= -60) return s_pot(expande(s_pot(b, e_int(-n))), e_int(-1));
        if (b->t == E_PROD) return expande(s_pot(b, e->a[1]));
        return s_pot(b, e->a[1]);
    }
    case E_FUN: {
        mt_e *r = e_nary(E_FUN, e->n); r->f = e->f; r->s = e->s;
        for (int i = 0; i < e->n; i++) r->a[i] = expande(e->a[i]);
        return s_fun(r);
    }
    }
    return e;
}

/* ---------------------------------------------------------------- sustituir */
mt_e *sust(const mt_e *e, const char *x, const mt_e *v)
{
    if (mt_pila_llena()) { mt_error("la expresion es demasiado compleja (anidada)"); return (mt_e *)e; }
    if (e->t == E_VAR && !mt_strcmp(e->s, x)) return (mt_e *)v;
    if (e->t == E_CONST && e->f == C_I && !mt_strcmp(x, "i")) return (mt_e *)v;
    if (!e->n) return (mt_e *)e;
    mt_e *r = nodo(e->t); *r = *e; r->hecho = 0;
    r->a = (mt_e **)mt_mem((uint32_t)e->n * sizeof(mt_e *));
    for (int i = 0; i < e->n; i++) r->a[i] = sust(e->a[i], x, v);
    return r;
}

/* ---------------------------------------------------------------- derivar */
static mt_e *d_r(const mt_e *e, const char *x);
static mt_e *mul2(mt_e *a, mt_e *b) { return e_prod(a, b); }
static mt_e *d_fun(const mt_e *e, const char *x)
{
    mt_e *u = e->a[0];
    if (e->f == F_LOG) {
        if (e_tiene(e->a[1], x)) return d_r(e_div(e_fun(F_LN, 1, u, 0), e_fun(F_LN, 1, e->a[1], 0)), x);
        return mul2(d_r(u, x), e_pot(e_prod(u, e_fun(F_LN, 1, e->a[1], 0)), e_int(-1)));
    }
    if (e->f == F_EXCEL || e->f == F_NADA) { mt_error("no se derivar esa funcion"); return e_int(0); }
    if (e->n != 1) {
        if (e->f == F_HIP) return d_r(e_pot(e_suma(e_pot(e->a[0], e_int(2)), e_pot(e->a[1], e_int(2))), e_frac(1, 2)), x);
        int dep = 0; for (int i = 0; i < e->n; i++) if (e_tiene(e->a[i], x)) dep = 1;
        if (!dep) return e_int(0);
        mt_error("no se derivar esa funcion"); return e_int(0);
    }
    mt_e *du = d_r(u, x), *g;
    switch (e->f) {
    case F_SIN: g = e_fun(F_COS, 1, u, 0); break;
    case F_COS: g = e_neg(e_fun(F_SIN, 1, u, 0)); break;
    case F_TAN: g = e_suma(e_int(1), e_pot(e_fun(F_TAN, 1, u, 0), e_int(2))); break;
    case F_SEC: g = e_prod(e_fun(F_SEC, 1, u, 0), e_fun(F_TAN, 1, u, 0)); break;
    case F_CSC: g = e_neg(e_prod(e_fun(F_CSC, 1, u, 0), e_fun(F_COT, 1, u, 0))); break;
    case F_COT: g = e_neg(e_suma(e_int(1), e_pot(e_fun(F_COT, 1, u, 0), e_int(2)))); break;
    case F_ASIN: g = e_pot(e_resta(e_int(1), e_pot(u, e_int(2))), e_frac(-1, 2)); break;
    case F_ACOS: g = e_neg(e_pot(e_resta(e_int(1), e_pot(u, e_int(2))), e_frac(-1, 2))); break;
    case F_ATAN: g = e_pot(e_suma(e_int(1), e_pot(u, e_int(2))), e_int(-1)); break;
    case F_SINH: g = e_fun(F_COSH, 1, u, 0); break;
    case F_COSH: g = e_fun(F_SINH, 1, u, 0); break;
    case F_TANH: g = e_resta(e_int(1), e_pot(e_fun(F_TANH, 1, u, 0), e_int(2))); break;
    case F_ASINH: g = e_pot(e_suma(e_pot(u, e_int(2)), e_int(1)), e_frac(-1, 2)); break;
    case F_ACOSH: g = e_pot(e_resta(e_pot(u, e_int(2)), e_int(1)), e_frac(-1, 2)); break;
    case F_ATANH: g = e_pot(e_resta(e_int(1), e_pot(u, e_int(2))), e_int(-1)); break;
    case F_LN: g = e_pot(u, e_int(-1)); break;
    case F_ABS: g = e_prod(u, e_pot(e_fun(F_ABS, 1, u, 0), e_int(-1))); break;
    case F_ERF: g = e_prod(e_prod(e_int(2), e_pot(e_const(C_PI), e_frac(-1, 2))), e_pot(e_const(C_E), e_neg(e_pot(u, e_int(2))))); break;
    case F_SUELO: case F_TECHO: case F_SIGNO: case F_TRUNC: case F_REDONDEA: g = e_int(0); break;
    default:
        if (!e_tiene(u, x)) return e_int(0);
        mt_error("no se derivar esa funcion"); return e_int(0);
    }
    return mul2(g, du);
}
static mt_e *d_r(const mt_e *e, const char *x)
{
    if (mt_err[0]) return e_int(0);
    if (mt_pila_llena()) { mt_error("la expresion es demasiado compleja (anidada)"); return e_int(0); }
    if (!e_tiene(e, x)) return e_int(0);
    switch (e->t) {
    case E_VAR: return e_int(1);
    case E_CONST: return e_int(1);                 /* solo si x es "i" */
    case E_SUMA: case E_LISTA: case E_IGUAL: {
        mt_e *r = e_nary(e->t, e->n);
        for (int i = 0; i < e->n; i++) r->a[i] = d_r(e->a[i], x);
        return r;
    }
    case E_PROD: {
        mt_e *r = e_nary(E_SUMA, e->n);
        for (int i = 0; i < e->n; i++) {
            mt_e *t = e_nary(E_PROD, e->n);
            for (int j = 0; j < e->n; j++) t->a[j] = i == j ? d_r(e->a[j], x) : e->a[j];
            r->a[i] = t;
        }
        return r;
    }
    case E_POT: {
        mt_e *u = e->a[0], *v = e->a[1];
        if (!e_tiene(v, x)) return e_prod(e_prod(v, e_pot(u, e_suma(v, e_int(-1)))), d_r(u, x));
        if (!e_tiene(u, x)) {
            if (u->t == E_CONST && u->f == C_E) return e_prod((mt_e *)e, d_r(v, x));
            return e_prod(e_prod((mt_e *)e, e_fun(F_LN, 1, u, 0)), d_r(v, x));
        }
        return e_prod((mt_e *)e, e_suma(e_prod(d_r(v, x), e_fun(F_LN, 1, u, 0)), e_prod(v, e_prod(d_r(u, x), e_pot(u, e_int(-1))))));
    }
    case E_FUN: return d_fun(e, x);
    }
    return e_int(0);
}
mt_e *deriva(const mt_e *e, const char *x) { return simp(d_r(e, x)); }

/* ---------------------------------------------------------------- aproximar */
mt_e *aprox(const mt_e *e)
{
    if (e->t == E_LISTA || e->t == E_IGUAL) { mt_e *r = e_nary(e->t, e->n); for (int i = 0; i < e->n; i++) r->a[i] = aprox(e->a[i]); return r; }
    if (e->t == E_NUM || e->t == E_REAL || e->t == E_INF || e->t == E_TXT) return e->t == E_NUM ? e_real(rac_a_f64(e->q)) : (mt_e *)e;
    if (e_es_cte(e) && !e_tiene(e, "i")) { f64 v = ev(e, 0, 0); if (!f64_is_nan(v)) return e_real(v); }
    if (!e->n) return (mt_e *)e;
    mt_e *r = nodo(e->t); *r = *e; r->hecho = 0; r->a = (mt_e **)mt_mem((uint32_t)e->n * sizeof(mt_e *));
    for (int i = 0; i < e->n; i++) r->a[i] = aprox(e->a[i]);
    return simp(r);
}

/* ---------------------------------------------------------------- polinomios */
int e_poli(const mt_e *e0, const char *x, mt_e **c, int *g, int max)
{
    mt_e *e = expande((mt_e *)e0);
    if (mt_err[0]) return 0;
    for (int i = 0; i <= max; i++) c[i] = e_int(0);
    int n = e->t == E_SUMA ? e->n : 1;
    int gr = 0;
    for (int i = 0; i < n; i++) {
        mt_e *t = e->t == E_SUMA ? e->a[i] : e;
        if (!e_tiene(t, x)) { c[0] = s_suma((mt_e *[]){ c[0], t }, 2); continue; }
        int nf = t->t == E_PROD ? t->n : 1;
        int k = -1; struct lst resto; l_ini(&resto, nf);
        for (int j = 0; j < nf; j++) {
            mt_e *f = t->t == E_PROD ? t->a[j] : t;
            if (!e_tiene(f, x)) { l_pon(&resto, f); continue; }
            int64_t ex;
            if (k >= 0) return 0;
            if (f->t == E_VAR) k = 1;
            else if (f->t == E_POT && f->a[0]->t == E_VAR && !mt_strcmp(f->a[0]->s, x) && e_es_int(f->a[1], &ex) && ex > 0 && ex <= max) k = (int)ex;
            else return 0;
        }
        if (k < 0 || k > max) return 0;
        mt_e *cf = s_prod(resto.a, resto.n);
        c[k] = s_suma((mt_e *[]){ c[k], cf }, 2);
        if (k > gr) gr = k;
    }
    while (gr > 0 && num_cero(c[gr]) && c[gr]->t == E_NUM) gr--;
    *g = gr;
    return 1;
}
mt_e *e_de_poli(mt_e **c, int g, const char *x)
{
    mt_e **t = (mt_e **)mt_mem((uint32_t)(g + 1) * sizeof(mt_e *));
    mt_e *vx = e_var(x);
    for (int k = 0; k <= g; k++) t[k] = s_prod((mt_e *[]){ c[k], s_pot(vx, e_int(k)) }, 2);
    return s_suma(t, g + 1);
}
