/* SOMA_373_MATEMATICO: calculo: primitivas (comprobadas derivando), integrales definidas, limites, series,
 * desarrollos de Taylor y ecuaciones diferenciales. */
#include "mate_expr.h"

static int scmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
static f64 NAN_(void) { return f64_div(0, 0); }
static f64 fabs_(f64 x) { return x & ~(1ULL << 63); }
static f64 D(const char *s) { return f64_parse(s, 0); }
static mt_e *S(mt_e *e) { return simp(e); }
static int es_cero(const mt_e *e) { return (e->t == E_NUM && rac_es_cero(e->q)) || (e->t == E_REAL && f64_eq(e->r, 0)); }
int mt_pasos_agotados(void) { return 0; }
static mt_e *X(const char *x) { return e_var(x); }
static int ninguno_tiene(mt_e **v, int n, const char *x) { for (int i = 0; i < n; i++) if (e_tiene(v[i], x)) return 0; return 1; }

/* ---------------------------------------------------------------- integracion numerica (Gauss-Kronrod 7-15 adaptativa) */
static const char *const GK_X[8] = { "0.991455371120812639206854697526329", "0.949107912342758524526189684047851", "0.864864423359769072789712788640926",
    "0.741531185599394439863864773280788", "0.586087235467691130294144845693013", "0.405845151377397166906606412076961",
    "0.207784955007898467600689403773245", "0" };
static const char *const GK_WK[8] = { "0.022935322010529224963732008058970", "0.063092092629978553290700663189204", "0.104790010322250183839876322541518",
    "0.140653259715525918745189590510238", "0.169004726639267902826583426598550", "0.190350578064785409913256402421014",
    "0.204432940075298892414161999234649", "0.209482141084727828012999174891714" };
static const char *const GK_WG[4] = { "0.129484966168869693270611432679082", "0.279705391489276667901467771423780", "0.381830050505118944950369775488975",
    "0.417959183673469387755102040816327" };
struct fn { const mt_e *f; const char *x; int modo; f64 a; };      /* modo 0: f(t); 1: [a, inf); 2: (-inf, a]; 3: (-inf, inf) */
static f64 fn_ev(struct fn *F, f64 t, int *mal)
{
    f64 x, jac = F64_ONE;
    if (F->modo == 0) x = t;
    else if (F->modo == 1) { f64 u = f64_sub(F64_ONE, t); x = f64_add(F->a, f64_div(t, u)); jac = f64_div(F64_ONE, f64_mul(u, u)); }
    else if (F->modo == 2) { f64 u = f64_sub(F64_ONE, t); x = f64_sub(F->a, f64_div(t, u)); jac = f64_div(F64_ONE, f64_mul(u, u)); }
    else { f64 u = f64_sub(F64_ONE, f64_mul(t, t)); x = f64_div(t, u); jac = f64_div(f64_add(F64_ONE, f64_mul(t, t)), f64_mul(u, u)); }
    f64 y = ev(F->f, F->x, x);
    if (!f64_is_finite(y)) { *mal = 1; return 0; }
    f64 r = f64_mul(y, jac);
    if (!f64_is_finite(r)) { if (f64_eq(y, 0)) return 0; *mal = 1; return 0; }
    return r;
}
static void gk(struct fn *F, f64 a, f64 b, f64 *res, f64 *err, int *mal)
{
    f64 c = f64_mul(f64_add(a, b), D("0.5")), h = f64_mul(f64_sub(b, a), D("0.5"));
    f64 fc = fn_ev(F, c, mal);
    f64 rk = f64_mul(fc, D(GK_WK[7])), rg = f64_mul(fc, D(GK_WG[3]));
    for (int j = 0; j < 7; j++) {
        f64 dx = f64_mul(h, D(GK_X[j]));
        f64 f1 = fn_ev(F, f64_sub(c, dx), mal), f2 = fn_ev(F, f64_add(c, dx), mal);
        rk = f64_add(rk, f64_mul(D(GK_WK[j]), f64_add(f1, f2)));
        if (j & 1) rg = f64_add(rg, f64_mul(D(GK_WG[j / 2]), f64_add(f1, f2)));
    }
    *res = f64_mul(rk, h);
    *err = fabs_(f64_mul(f64_sub(rk, rg), h));
}
f64 integra_num(const mt_e *f, const char *x, f64 a, f64 b, f64 *errp)
{
    struct fn Fn; Fn.f = f; Fn.x = x; Fn.modo = 0; Fn.a = 0;
    int signo = 1;
    if (f64_lt(b, a)) { f64 t = a; a = b; b = t; signo = -1; }
    int ia = f64_is_inf(a), ib = f64_is_inf(b);
    if (ia && ib) { Fn.modo = 3; a = F(-1); b = F(1); }
    else if (ib) { Fn.modo = 1; Fn.a = a; a = 0; b = F(1); }
    else if (ia) { Fn.modo = 2; Fn.a = b; a = 0; b = F(1); }
    /* pila de intervalos */
    f64 *ia_ = (f64 *)mt_mem(400 * 8), *ib_ = (f64 *)mt_mem(400 * 8), *ir = (f64 *)mt_mem(400 * 8), *ie = (f64 *)mt_mem(400 * 8); int n = 0; int mal = 0;
    gk(&Fn, a, b, &ir[0], &ie[0], &mal); ia_[0] = a; ib_[0] = b; n = 1;
    f64 total = ir[0], err = ie[0];
    for (int it = 0; it < 2000 && n < 399; it++) {
        f64 tol = f64_add(D("1e-14"), f64_mul(D("1e-12"), fabs_(total)));
        if (f64_lt(err, tol) || f64_eq(err, tol)) break;
        /* el de mas error */
        int k = 0; for (int i = 1; i < n; i++) if (f64_lt(ie[k], ie[i])) k = i;
        f64 m = f64_mul(f64_add(ia_[k], ib_[k]), D("0.5"));
        if (f64_eq(m, ia_[k]) || f64_eq(m, ib_[k])) break;
        f64 r1, e1, r2, e2;
        gk(&Fn, ia_[k], m, &r1, &e1, &mal);
        gk(&Fn, m, ib_[k], &r2, &e2, &mal);
        total = f64_add(f64_sub(total, ir[k]), f64_add(r1, r2));
        err = f64_add(f64_sub(err, ie[k]), f64_add(e1, e2));
        ib_[n] = ib_[k]; ia_[n] = m; ir[n] = r2; ie[n] = e2; n++;
        ib_[k] = m; ir[k] = r1; ie[k] = e1;
    }
    /* suma limpia */
    total = 0; err = 0;
    for (int i = 0; i < n; i++) { total = f64_add(total, ir[i]); err = f64_add(err, ie[i]); }
    if (mal) err = f64_div(F(1), F(0));
    if (errp) *errp = err;
    return signo < 0 ? f64_sub(0, total) : total;
}

/* ---------------------------------------------------------------- primitivas */
static mt_e *prim_r(mt_e *f, const char *x, int prof);
static int lineal(mt_e *u, const char *x, mt_e **a)
{
    mt_e *c[3]; int g;
    if (!e_tiene(u, x) || !e_poli(u, x, c, &g, 2) || g != 1) return 0;
    if (e_tiene(c[1], x)) return 0;
    *a = c[1];
    return 1;
}
static mt_e *ln_abs(mt_e *u) { return e_fun(F_LN, 1, e_fun(F_ABS, 1, u, 0), 0); }
/* integrales de tabla con argumento lineal (a x + b) */
static mt_e *tabla(mt_e *f, const char *x)
{
    mt_e *a;
    if (f->t == E_VAR) return e_div(e_pot(f, e_int(2)), e_int(2));
    if (f->t == E_POT) {
        mt_e *u = f->a[0], *n = f->a[1];
        if (!e_tiene(n, x) && lineal(u, x, &a)) {
            if (e_es(n, -1)) return e_div(ln_abs(u), a);
            return e_div(e_pot(u, e_suma(n, e_int(1))), e_prod(e_suma(n, e_int(1)), a));
        }
        if (!e_tiene(u, x) && lineal(n, x, &a)) {
            if (u->t == E_CONST && u->f == C_E) return e_div(f, a);
            return e_div(f, e_prod(a, e_fun(F_LN, 1, u, 0)));
        }
        /* e^(-k x^2) */
        if (u->t == E_CONST && u->f == C_E) {
            mt_e *c[3]; int g; f64 kv;
            if (e_poli(n, x, c, &g, 2) && g == 2 && es_cero(c[1]) && es_cero(c[0]) && !e_tiene(c[2], x) && num_valor(c[2], &kv) && (kv >> 63)) {
                mt_e *k = S(e_neg(c[2]));
                mt_e *sk = e_pot(k, e_frac(1, 2));
                return e_prod(e_div(e_pot(e_const(C_PI), e_frac(1, 2)), e_prod(e_int(2), sk)), e_fun(F_ERF, 1, e_prod(sk, X(x)), 0));
            }
        }
        /* potencias de funciones trigonometricas */
        int64_t k;
        if (e_es_int(n, &k) && u->t == E_FUN && u->n == 1 && lineal(u->a[0], x, &a)) {
            mt_e *v = u->a[0];
            if (u->f == F_COS && k == -1) return e_div(ln_abs(e_suma(e_pot(e_fun(F_COS, 1, v, 0), e_int(-1)), e_fun(F_TAN, 1, v, 0))), a);
            if (u->f == F_SIN && k == -1) return e_div(ln_abs(e_fun(F_TAN, 1, e_div(v, e_int(2)), 0)), a);
            if (u->f == F_COS && k == -2) return e_div(e_fun(F_TAN, 1, v, 0), a);
            if (u->f == F_SIN && k == -2) return e_neg(e_div(e_pot(e_fun(F_TAN, 1, v, 0), e_int(-1)), a));
            if (u->f == F_SIN && k == 2) return e_div(e_resta(e_div(v, e_int(2)), e_div(e_fun(F_SIN, 1, e_prod(e_int(2), v), 0), e_int(4))), a);
            if (u->f == F_COS && k == 2) return e_div(e_suma(e_div(v, e_int(2)), e_div(e_fun(F_SIN, 1, e_prod(e_int(2), v), 0), e_int(4))), a);
            if (u->f == F_TAN && k == 2) return e_resta(e_div(e_fun(F_TAN, 1, v, 0), a), X(x));
            if (u->f == F_COSH && k == -2) return e_div(e_fun(F_TANH, 1, v, 0), a);
        }
        /* (c0 + c2 x^2)^(+-1/2) y cuadraticas generales completando el cuadrado */
        mt_e *c[3]; int g;
        if (n->t == E_NUM && (rac_cmp(n->q, rac_de(1, 2)) == 0 || rac_cmp(n->q, rac_de(-1, 2)) == 0) && e_poli(u, x, c, &g, 2) && g == 2 && ninguno_tiene(c, 3, x)) {
            f64 c2v, c0v;
            mt_e *h = S(e_div(c[1], e_prod(e_int(2), c[2])));              /* u = c2 (x + h)^2 + k */
            mt_e *k0 = S(e_resta(c[0], e_div(e_pot(c[1], e_int(2)), e_prod(e_int(4), c[2]))));
            mt_e *t = S(e_suma(X(x), h));
            if (!num_valor(c[2], &c2v) || !num_valor(k0, &c0v)) return 0;
            mt_e *rq = e_pot(u, e_frac(1, 2));
            if (rac_signo(n->q) < 0) {
                if ((c2v >> 63) && f64_lt(0, c0v)) {                        /* asin */
                    mt_e *kk = S(e_neg(c[2]));
                    return e_div(e_fun(F_ASIN, 1, e_prod(t, e_pot(e_div(kk, k0), e_frac(1, 2))), 0), e_pot(kk, e_frac(1, 2)));
                }
                if (f64_lt(0, c2v)) {
                    mt_e *s2 = e_pot(c[2], e_frac(1, 2));
                    return e_div(ln_abs(e_suma(e_prod(s2, t), rq)), s2);
                }
                return 0;
            }
            if ((c2v >> 63) && f64_lt(0, c0v)) {
                mt_e *kk = S(e_neg(c[2]));
                return e_suma(e_prod(e_div(t, e_int(2)), rq), e_prod(e_div(k0, e_prod(e_int(2), e_pot(kk, e_frac(1, 2)))), e_fun(F_ASIN, 1, e_prod(t, e_pot(e_div(kk, k0), e_frac(1, 2))), 0)));
            }
            if (f64_lt(0, c2v)) {
                mt_e *s2 = e_pot(c[2], e_frac(1, 2));
                return e_suma(e_prod(e_div(t, e_int(2)), rq), e_prod(e_div(k0, e_prod(e_int(2), s2)), ln_abs(e_suma(e_prod(s2, t), rq))));
            }
        }
        return 0;
    }
    if (f->t == E_FUN && f->n >= 1 && lineal(f->a[0], x, &a)) {
        mt_e *u = f->a[0];
        switch (f->f) {
        case F_SIN: return e_neg(e_div(e_fun(F_COS, 1, u, 0), a));
        case F_COS: return e_div(e_fun(F_SIN, 1, u, 0), a);
        case F_TAN: return e_neg(e_div(ln_abs(e_fun(F_COS, 1, u, 0)), a));
        case F_SINH: return e_div(e_fun(F_COSH, 1, u, 0), a);
        case F_COSH: return e_div(e_fun(F_SINH, 1, u, 0), a);
        case F_TANH: return e_div(e_fun(F_LN, 1, e_fun(F_COSH, 1, u, 0), 0), a);
        case F_LN: return e_div(e_resta(e_prod(u, e_fun(F_LN, 1, u, 0)), u), a);
        case F_LOG: if (e_tiene(f->a[1], x)) return 0; return e_div(e_resta(e_prod(u, e_fun(F_LN, 1, u, 0)), u), e_prod(a, e_fun(F_LN, 1, f->a[1], 0)));
        case F_ATAN: return e_div(e_resta(e_prod(u, e_fun(F_ATAN, 1, u, 0)), e_div(e_fun(F_LN, 1, e_suma(e_int(1), e_pot(u, e_int(2))), 0), e_int(2))), a);
        case F_ASIN: return e_div(e_suma(e_prod(u, e_fun(F_ASIN, 1, u, 0)), e_pot(e_resta(e_int(1), e_pot(u, e_int(2))), e_frac(1, 2))), a);
        case F_ACOS: return e_div(e_resta(e_prod(u, e_fun(F_ACOS, 1, u, 0)), e_pot(e_resta(e_int(1), e_pot(u, e_int(2))), e_frac(1, 2))), a);
        case F_ABS: return e_div(e_prod(u, e_fun(F_ABS, 1, u, 0)), e_prod(e_int(2), a));
        case F_SIGNO: return e_div(e_fun(F_ABS, 1, u, 0), a);
        case F_ERF: return e_div(e_suma(e_prod(u, e_fun(F_ERF, 1, u, 0)), e_div(e_pot(e_const(C_E), e_neg(e_pot(u, e_int(2)))), e_pot(e_const(C_PI), e_frac(1, 2)))), a);
        }
    }
    return 0;
}
/* fracciones de polinomios: fracciones simples */
static mt_e *racional(mt_e *f, const char *x)
{
    mt_e *den; mt_e *num = mt_junta(f, x, &den);
    if (!e_tiene(den, x)) return 0;
    mt_e *cn[PG + 1], *cd[PG + 1]; int gn, gd;
    mt_e *dex = expande(den);
    if (!e_poli(num, x, cn, &gn, PG) || !e_poli(dex, x, cd, &gd, PG) || gd < 1 || gd > 24) return 0;
    pq *pn = pq_nuevo(), *pd = pq_nuevo();
    if (!pq_de(cn, gn, pn) || !pq_de(cd, gd, pd)) return 0;
    /* monico */
    mt_rac lead = pd->c[pd->g];
    for (int k = 0; k <= pd->g; k++) rac_div(pd->c[k], lead, &pd->c[k]);
    for (int k = 0; k <= pn->g; k++) rac_div(pn->c[k], lead, &pn->c[k]);
    pq *q = pq_nuevo(), *r = pq_nuevo();
    pq_divmod(pn, pd, q, r);
    /* parte entera */
    mt_e *res = e_int(0);
    if (!(q->g == 0 && rac_es_cero(q->c[0]))) for (int k = 0; k <= q->g; k++) res = e_suma(res, e_div(e_prod(e_num(q->c[k]), e_pot(X(x), e_int(k + 1))), e_int(k + 1)));
    if (r->g == 0 && rac_es_cero(r->c[0])) return res;
    /* factores del denominador */
    pq *t = pq_nuevo(); *t = *pd;
    mt_rac *rz = (mt_rac *)mt_mem(PG * sizeof(mt_rac)); int nr = pq_raices_rac(t, rz, PG);
    if (t->g > 2) return 0;
    int quad = t->g == 2;
    if (quad) { /* irreducible? */ mt_rac d = rac_resta(rac_mul(t->c[1], t->c[1]), rac_mul(rac_de(4, 1), rac_mul(t->c[2], t->c[0]))); if (rac_signo(d) >= 0) return 0; }
    mt_rac lq = t->c[t->g];
    /* raices distintas con multiplicidad */
    mt_rac *rr = (mt_rac *)mt_mem(PG * sizeof(mt_rac)); int *mu = (int *)mt_mem(PG * sizeof(int)), nd = 0;
    for (int i = 0; i < nr; i++) { int k; for (k = 0; k < nd; k++) if (!rac_cmp(rr[k], rz[i])) break; if (k < nd) mu[k]++; else { rr[nd] = rz[i]; mu[nd] = 1; nd++; } }
    /* incognitas: A_ij (j = 1..mu) y B, C */
    int nu = 0; for (int i = 0; i < nd; i++) nu += mu[i];
    if (quad) nu += 2;
    int n = pd->g;
    if (nu != n || n > 24) return 0;
    mt_rac (*M)[25] = (mt_rac (*)[25])mt_mem(24 * sizeof(*M));
    int col = 0;
    for (int i = 0; i < nd; i++) for (int j = 1; j <= mu[i]; j++) {
        /* pd / (x - r)^j */
        pq *b = pq_nuevo(); *b = *pd;
        for (int k = 0; k < j; k++) pq_divlin(b, rr[i]);
        for (int k = 0; k < n; k++) M[k][col] = k <= b->g ? b->c[k] : rac_de(0, 1);
        col++;
    }
    if (quad) {
        pq *Q = pq_nuevo(); *Q = *t; pq *b = pq_nuevo(), *rm = pq_nuevo();
        pq_divmod(pd, Q, b, rm);
        for (int k = 0; k < n; k++) { M[k][col] = k >= 1 && k - 1 <= b->g ? b->c[k - 1] : rac_de(0, 1); M[k][col + 1] = k <= b->g ? b->c[k] : rac_de(0, 1); }
        col += 2;
    }
    for (int k = 0; k < n; k++) M[k][n] = k <= r->g ? r->c[k] : rac_de(0, 1);
    /* Gauss exacto */
    for (int c = 0; c < n; c++) {
        int p = -1; for (int i = c; i < n; i++) if (!rac_es_cero(M[i][c])) { p = i; break; }
        if (p < 0) return 0;
        for (int k = 0; k <= n; k++) { mt_rac z = M[c][k]; M[c][k] = M[p][k]; M[p][k] = z; }
        mt_rac pv = M[c][c];
        for (int k = 0; k <= n; k++) rac_div(M[c][k], pv, &M[c][k]);
        for (int i = 0; i < n; i++) if (i != c && !rac_es_cero(M[i][c])) { mt_rac fc = M[i][c]; for (int k = 0; k <= n; k++) M[i][k] = rac_resta(M[i][k], rac_mul(fc, M[c][k])); }
    }
    col = 0;
    for (int i = 0; i < nd; i++) for (int j = 1; j <= mu[i]; j++) {
        mt_e *A = e_num(M[col][n]); col++;
        mt_e *lin = e_resta(X(x), e_num(rr[i]));
        if (j == 1) res = e_suma(res, e_prod(A, ln_abs(lin)));
        else res = e_suma(res, e_div(e_neg(A), e_prod(e_int(j - 1), e_pot(lin, e_int(j - 1)))));
    }
    if (quad) {
        /* (B x + C) / (lq (x^2 + p x + q)) */
        mt_e *B = e_num(M[col][n]), *C = e_num(M[col + 1][n]);
        mt_rac pp, qq; rac_div(t->c[1], lq, &pp); rac_div(t->c[0], lq, &qq);
        mt_e *P = e_num(pp), *Qc = e_num(qq), *ilq = e_num(rac_red(lq.d, lq.n));
        mt_e *qx = e_suma(e_suma(e_pot(X(x), e_int(2)), e_prod(P, X(x))), Qc);
        mt_e *w = e_pot(e_resta(e_prod(e_int(4), Qc), e_pot(P, e_int(2))), e_frac(1, 2));
        mt_e *t1 = e_prod(e_div(B, e_int(2)), e_fun(F_LN, 1, qx, 0));
        mt_e *t2 = e_prod(e_div(e_prod(e_int(2), e_resta(C, e_div(e_prod(B, P), e_int(2)))), w), e_fun(F_ATAN, 1, e_div(e_suma(e_prod(e_int(2), X(x)), P), w), 0));
        res = e_suma(res, e_prod(ilq, e_suma(t1, t2)));
    }
    return res;
}
/* candidatos para u = g(x): argumentos de funciones, bases y exponentes */
static void candidatos(mt_e *e, const char *x, mt_e **c, int *n, int max)
{
    if (*n >= max || !e_tiene(e, x)) return;
    mt_e *cand = 0;
    if (e->t == E_FUN && e->n >= 1) cand = e->a[0];
    if (e->t == E_POT) {
        if (e_tiene(e->a[0], x) && !(e->a[0]->t == E_VAR)) cand = e->a[0];
        if (e_tiene(e->a[1], x) && *n < max) { mt_e *v = e->a[1]; int rep = 0; for (int i = 0; i < *n; i++) if (e_eq(c[i], v)) rep = 1; if (!rep && v->t != E_VAR) c[(*n)++] = v; }
        if (e->a[0]->t == E_VAR && !e_tiene(e->a[1], x) && *n < max) { int rep = 0; for (int i = 0; i < *n; i++) if (e_eq(c[i], e)) rep = 1; if (!rep) c[(*n)++] = e; }
    }
    if ((e->t == E_FUN || (e->t == E_POT && !e_tiene(e->a[0], x))) && *n < max) { int rep = 0; for (int i = 0; i < *n; i++) if (e_eq(c[i], e)) rep = 1; if (!rep) c[(*n)++] = e; }
    if (cand && cand->t != E_VAR && *n < max) { int rep = 0; for (int i = 0; i < *n; i++) if (e_eq(c[i], cand)) rep = 1; if (!rep) c[(*n)++] = cand; }
    for (int i = 0; i < e->n; i++) candidatos(e->a[i], x, c, n, max);
}
static mt_e *sust_pot(mt_e *e, mt_e *u, mt_e *t, const char *x)
{
    if (e->t == E_POT && e_eq(e->a[0], u->a[0]) && e_tiene(e->a[1], x)) {
        int ok; mt_e *c = intenta(e_div(e->a[1], u->a[1]), &ok);
        if (ok && !e_tiene(c, x)) return e_pot(t, c);
    }
    if (!e->n) return e;
    mt_e *r = e_copia(e);
    for (int i = 0; i < e->n; i++) r->a[i] = sust_pot(e->a[i], u, t, x);
    return r;
}
static mt_e *sustitucion(mt_e *f, const char *x, int prof)
{
    mt_e *c[24]; int n = 0;
    candidatos(f, x, c, &n, 24);
    for (int i = 0; i < n; i++) {
        mt_e *u = c[i];
        if (e_es_cte(u) || u->t == E_VAR) continue;
        mt_e *du = deriva(u, x);
        if (mt_err[0] || es_cero(du)) { mt_err[0] = 0; continue; }
        int ok;
        mt_e *q = intenta(e_div(f, du), &ok); if (!ok) continue;
        mt_e *t = e_var("__u");
        mt_e *q2 = S(sust_sub(q, u, t));
        mt_e *al;
        if (e_tiene(q2, x) && lineal(u, x, &al)) {
            /* u = a x + b: x = (u - b) / a */
            mt_e *b0 = S(sust(u, x, e_int(0)));
            q2 = intenta(expande(sust(q, x, e_div(e_resta(t, b0), al))), &ok);
            if (!ok) continue;
        }
        if (e_tiene(q2, x) && u->t == E_POT && !e_tiene(u->a[0], x)) {
            /* u = B^g: B^h = u^(h/g) */
            q2 = S(sust_pot(q, u, t, x));
        }
        if (e_tiene(q2, x)) {
            /* u = x^n: x = u^(1/n) */
            if (u->t == E_POT && u->a[0]->t == E_VAR && u->a[1]->t == E_NUM) {
                q2 = intenta(sust(q2, x, e_pot(t, e_pot(u->a[1], e_int(-1)))), &ok);
                if (!ok || e_tiene(q2, x)) continue;
            } else {
                mt_e *q3 = S(sust_sub(expande(q), u, t));
                if (e_tiene(q3, x)) continue;
                q2 = q3;
            }
        }
        if (e_eq(q2, f)) continue;
        mt_e *G = prim_r(q2, "__u", prof + 1);
        if (G) return sust(G, "__u", u);
    }
    return 0;
}
static int es_poli_x(mt_e *g, const char *x) { mt_e *c[PG + 1]; int gr; return e_tiene(g, x) && e_poli(g, x, c, &gr, 30); }
static int es_trans(mt_e *g, const char *x)
{
    mt_e *a;
    if (g->t == E_POT && !e_tiene(g->a[0], x) && lineal(g->a[1], x, &a)) return 1;
    if (g->t == E_FUN && g->n == 1 && (g->f == F_SIN || g->f == F_COS || g->f == F_SINH || g->f == F_COSH) && lineal(g->a[0], x, &a)) return 1;
    return 0;
}
static int es_log(mt_e *g, const char *x)
{
    if (g->t == E_FUN && (g->f == F_LN || g->f == F_ATAN || g->f == F_ASIN || g->f == F_ACOS || g->f == F_LOG || g->f == F_ATANH || g->f == F_ASINH)) return 1;
    if (g->t == E_POT && g->a[0]->t == E_FUN && g->a[0]->f == F_LN && e_es(g->a[1], 2)) return 1;
    (void)x;
    return 0;
}
static mt_e *partes(mt_e *f, const char *x, int prof)
{
    if (f->t != E_PROD && !es_log(f, x)) return 0;
    int n = f->t == E_PROD ? f->n : 1;
    mt_e *P = e_int(1), *T = 0; int nt = 0;
    for (int i = 0; i < n; i++) {
        mt_e *g = f->t == E_PROD ? f->a[i] : f;
        if (!e_tiene(g, x)) { P = e_prod(P, g); continue; }
        if (es_poli_x(g, x)) { P = e_prod(P, g); continue; }
        if (T) { nt = 2; break; }
        T = g; nt = 1;
    }
    if (nt != 1) {
        /* e^(ax) sin(bx) */
        if (f->t == E_PROD && f->n >= 2) {
            mt_e *E = 0, *Tr = 0, *c = e_int(1);
            for (int i = 0; i < f->n; i++) {
                mt_e *g = f->a[i], *a;
                if (!e_tiene(g, x)) c = e_prod(c, g);
                else if (g->t == E_POT && g->a[0]->t == E_CONST && g->a[0]->f == C_E && lineal(g->a[1], x, &a) && !E) E = g;
                else if (g->t == E_FUN && (g->f == F_SIN || g->f == F_COS) && lineal(g->a[0], x, &a) && !Tr) Tr = g;
                else return 0;
            }
            if (!E || !Tr) return 0;
            mt_e *a, *b; lineal(E->a[1], x, &a); lineal(Tr->a[0], x, &b);
            mt_e *u = Tr->a[0], *den = e_suma(e_pot(a, e_int(2)), e_pot(b, e_int(2)));
            mt_e *sn = e_fun(F_SIN, 1, u, 0), *cs = e_fun(F_COS, 1, u, 0);
            mt_e *in = Tr->f == F_SIN ? e_resta(e_prod(a, sn), e_prod(b, cs)) : e_suma(e_prod(a, cs), e_prod(b, sn));
            return e_prod(c, e_div(e_prod(E, in), den));
        }
        return 0;
    }
    P = S(P);
    if (es_trans(T, x)) {
        /* tabla: sum (-1)^k P^(k) T_(k+1) */
        mt_e *res = e_int(0), *Pk = P, *Tk = T;
        for (int k = 0; k < 40; k++) {
            Tk = prim_r(Tk, x, prof + 1); if (!Tk) return 0; Tk = S(Tk);
            res = e_suma(res, e_prod(e_int((k & 1) ? -1 : 1), e_prod(Pk, Tk)));
            Pk = deriva(Pk, x);
            if (es_cero(Pk)) return res;
            if (mt_err[0]) return 0;
        }
        return 0;
    }
    if (es_log(T, x)) {
        /* u = T, dv = P: T * V - int V T' */
        mt_e *V = prim_r(P, x, prof + 1); if (!V) return 0; V = S(V);
        mt_e *dT = deriva(T, x); if (mt_err[0]) return 0;
        mt_e *W = prim_r(S(e_prod(V, dT)), x, prof + 1);
        if (!W) { W = prim_r(expande(e_prod(V, dT)), x, prof + 1); if (!W) return 0; }
        return e_resta(e_prod(T, V), W);
    }
    return 0;
}
/* sin^n, cos^n y productos de senos y cosenos */
static mt_e *trig_reescribe(mt_e *f, const char *x)
{
    mt_e *a;
    if (f->t == E_POT && f->a[0]->t == E_FUN && (f->a[0]->f == F_SIN || f->a[0]->f == F_COS) && lineal(f->a[0]->a[0], x, &a)) {
        int64_t n; if (!e_es_int(f->a[1], &n) || n < 2 || n > 12) return 0;
        mt_e *u = f->a[0]->a[0]; int s = f->a[0]->f == F_SIN;
        mt_e *otra = e_fun(s ? F_COS : F_SIN, 1, u, 0), *esta = f->a[0];
        if (n & 1) return expande(e_prod(esta, e_pot(e_resta(e_int(1), e_pot(otra, e_int(2))), e_int(n / 2))));
        mt_e *c2 = e_fun(F_COS, 1, e_prod(e_int(2), u), 0);
        return expande(e_pot(e_div(s ? e_resta(e_int(1), c2) : e_suma(e_int(1), c2), e_int(2)), e_int(n / 2)));
    }
    if (f->t == E_PROD) {
        int i1 = -1, i2 = -1;
        for (int i = 0; i < f->n; i++) {
            mt_e *g = f->a[i];
            if (g->t == E_FUN && (g->f == F_SIN || g->f == F_COS) && lineal(g->a[0], x, &a)) { if (i1 < 0) i1 = i; else if (i2 < 0) i2 = i; }
        }
        if (i1 >= 0 && i2 >= 0) {
            mt_e *A = f->a[i1], *B = f->a[i2], *u = A->a[0], *v = B->a[0], *r;
            if (A->f == F_SIN && B->f == F_COS) r = e_div(e_suma(e_fun(F_SIN, 1, e_suma(u, v), 0), e_fun(F_SIN, 1, e_resta(u, v), 0)), e_int(2));
            else if (A->f == F_COS && B->f == F_SIN) r = e_div(e_suma(e_fun(F_SIN, 1, e_suma(u, v), 0), e_fun(F_SIN, 1, e_resta(v, u), 0)), e_int(2));
            else if (A->f == F_SIN) r = e_div(e_resta(e_fun(F_COS, 1, e_resta(u, v), 0), e_fun(F_COS, 1, e_suma(u, v), 0)), e_int(2));
            else r = e_div(e_suma(e_fun(F_COS, 1, e_resta(u, v), 0), e_fun(F_COS, 1, e_suma(u, v), 0)), e_int(2));
            mt_e *g = r;
            for (int i = 0; i < f->n; i++) if (i != i1 && i != i2) g = e_prod(g, f->a[i]);
            return expande(g);
        }
        /* algun factor sin^n */
        for (int i = 0; i < f->n; i++) {
            mt_e *g = f->a[i];
            if (g->t == E_POT && g->a[0]->t == E_FUN && (g->a[0]->f == F_SIN || g->a[0]->f == F_COS)) {
                mt_e *r = trig_reescribe(g, x); if (!r) return 0;
                mt_e *h = r; for (int j = 0; j < f->n; j++) if (j != i) h = e_prod(h, f->a[j]);
                return expande(h);
            }
        }
    }
    return 0;
}
static mt_e *prim_r(mt_e *f, const char *x, int prof)
{
    if (prof > 7 || mt_err[0] || mt_sin_memoria || mt_pila_llena()) return 0;
    f = S(f);
    if (!e_tiene(f, x)) return e_prod(f, X(x));
    if (f->t == E_SUMA) {
        mt_e *r = e_nary(E_SUMA, f->n);
        for (int i = 0; i < f->n; i++) { r->a[i] = prim_r(f->a[i], x, prof + 1); if (!r->a[i]) goto entera; }
        return r;
    entera:;
        mt_e *g = racional(f, x);
        if (g) return g;
        return 0;
    }
    if (f->t == E_PROD) {
        mt_e *c = e_int(1), *g = e_int(1); int nc = 0;
        for (int i = 0; i < f->n; i++) { if (e_tiene(f->a[i], x)) g = e_prod(g, f->a[i]); else { c = e_prod(c, f->a[i]); nc++; } }
        if (nc) { mt_e *G = prim_r(S(g), x, prof + 1); return G ? e_prod(c, G) : 0; }
    }
    mt_e *r = tabla(f, x);
    if (r) return r;
    r = racional(f, x);
    if (r) return r;
    r = partes(f, x, prof);
    if (r) return r;
    r = sustitucion(f, x, prof);
    if (r) return r;
    r = trig_reescribe(f, x);
    if (r && !e_eq(r, f)) { mt_e *G = prim_r(r, x, prof + 1); if (G) return G; }
    mt_e *ex = expande(f);
    if (!e_eq(ex, f) && ex->t == E_SUMA) { mt_e *G = prim_r(ex, x, prof + 1); if (G) return G; }
    return 0;
}
/* comprueba F' = f en varios puntos (las demas letras, parametros, con valores de prueba) */
static int comprueba(mt_e *Fp, mt_e *f, const char *x)
{
    mt_e *d = deriva(Fp, x);
    if (mt_err[0]) { mt_err[0] = 0; return 0; }
    static const char *const P[] = { "0.37", "1.21", "2.9", "-0.83", "-1.7", "0.61", "5.3", "-3.4", "0.093", "11.7" };
    static const char *const PV[] = { "0.83", "1.37", "0.29", "2.11", "0.61", "1.73", "0.47", "1.19" };
    const char *nm[10]; f64 val[10]; int n = 0;
    nm[n++] = x;
    { const char *v[16]; int nv = 0; e_vars(f, v, &nv, 16); e_vars(Fp, v, &nv, 16);
      for (int i = 0; i < nv && n < 9; i++) if (scmp(v[i], x)) { val[n] = D(PV[n - 1]); nm[n++] = v[i]; } }
    int buenos = 0;
    for (int i = 0; i < 10; i++) {
        val[0] = D(P[i]);
        f64 a = ev2(d, nm, val, n), b = ev2(f, nm, val, n);
        if (!f64_is_finite(a) || !f64_is_finite(b)) continue;
        if (f64_lt(f64_mul(D("1e-7"), f64_add(F(1), fabs_(b))), fabs_(f64_sub(a, b)))) return 0;
        buenos++;
    }
    return buenos >= 2;
}
mt_e *primitiva(mt_e *f, const char *x)
{
    char viejo[300]; mt_cpy(viejo, mt_err, sizeof viejo); mt_err[0] = 0;
    f = S(f);
    if (mt_err[0]) return 0;
    mt_e *F = prim_r(f, x, 0);
    if (mt_err[0]) F = 0;
    mt_err[0] = 0;
    if (F) {
        int ok; F = intenta(F, &ok);
        if (!ok || !comprueba(F, f, x)) {
            /* expandida a veces se compara mejor */
            F = 0;
        }
    }
    mt_cpy(mt_err, viejo, sizeof mt_err);
    return F;
}

/* ---------------------------------------------------------------- limites */
static int prof_lim, llamadas_lim;
static mt_e *lim_r(mt_e *f, const char *x, mt_e *a, int lado);
static int es_inf(const mt_e *e) { return e->t == E_INF; }
static int busca_raiz(const mt_e *e) { if (e->t == E_POT && e->a[1]->t == E_NUM && !rac_es_ent(e->a[1]->q)) return 1; for (int i = 0; i < e->n; i++) if (busca_raiz(e->a[i])) return 1; return 0; }
static int finito(const mt_e *e) { f64 v; return e->t != E_INF && e->t != E_TXT && num_valor(e, &v); }
static mt_e *no_existe(f64 der, f64 izq)
{
    char b[160], t[48]; mt_cpy(b, "no existe (por la derecha ", sizeof b);
    mt_f64_txt(der, t, sizeof t); mt_cat(b, t, sizeof b); mt_cat(b, "; por la izquierda ", sizeof b);
    mt_f64_txt(izq, t, sizeof t); mt_cat(b, t, sizeof b); mt_cat(b, ")", sizeof b);
    return e_txt(b);
}
/* valor numerico cerca de a (lado: 1 derecha, -1 izquierda) */
static f64 cerca(mt_e *f, const char *x, mt_e *a, int lado, int k)
{
    f64 h = f64_pow(F(10), F(-k));
    if (es_inf(a)) { f64 xv = f64_pow(F(10), F(k)); return ev(f, x, a->f == 2 ? f64_sub(0, xv) : xv); }
    f64 av; if (!num_valor(a, &av)) return NAN_();
    f64 xv = lado < 0 ? f64_sub(av, f64_mul(h, f64_add(F(1), fabs_(av)))) : f64_add(av, f64_mul(h, f64_add(F(1), fabs_(av))));
    return ev(f, x, xv);
}
/* estimacion numerica con extrapolacion de Richardson: finito, +-inf o NaN (no converge) */
static int lim_num_ok;
static f64 lim_num(mt_e *f, const char *x, mt_e *a, int lado)
{
    f64 v[9]; int n = 0;
    lim_num_ok = 0;
    for (int k = 1; k <= 8; k++) v[n++] = cerca(f, x, a, lado, es_inf(a) ? k + 1 : k);
    /* crece sin cota */
    f64 u = v[n - 1];
    if (f64_is_inf(u)) return u;
    int crece = 1; for (int i = 3; i < n; i++) if (!f64_is_finite(v[i]) || !f64_lt(fabs_(v[i - 1]), fabs_(v[i]))) crece = 0;
    if (crece && f64_lt(D("1e5"), fabs_(u)) && f64_lt(f64_mul(F(3), fabs_(v[3])), fabs_(u))) return f64_div((u >> 63) ? F(-1) : F(1), F(0));
    /* Richardson (error ~ h): R_i = v_i + (v_i - v_(i-1)) / 9 */
    f64 R[9]; int nr = 0;
    for (int i = 1; i < n; i++) { if (!f64_is_finite(v[i]) || !f64_is_finite(v[i - 1])) { nr = 0; continue; } R[nr++] = f64_add(v[i], f64_div(f64_sub(v[i], v[i - 1]), F(9))); }
    if (nr < 3) return f64_is_finite(u) ? u : NAN_();
    /* el par de extrapolaciones consecutivas mas parecido (antes de que mande el redondeo) */
    int mejor = -1; f64 md = 0;
    for (int i = 1; i < nr; i++) { f64 d = fabs_(f64_sub(R[i], R[i - 1])); if (mejor < 0 || f64_lt(d, md)) { mejor = i; md = d; } }
    f64 L = R[mejor];
    if (f64_lt(f64_mul(D("1e-6"), f64_add(F(1), fabs_(L))), md)) {
        /* sin convergencia clara: si las ultimas apenas cambian, vale el ultimo valor */
        if (f64_lt(fabs_(f64_sub(v[n - 1], v[n - 2])), f64_mul(D("1e-4"), f64_add(F(1), fabs_(u))))) return u;
        return NAN_();
    }
    lim_num_ok = 1;
    /* entero o fraccion sencilla muy cerca: se redondea (solo en la estimacion) */
    return L;
}
static mt_e *de_num(f64 v) { if (f64_is_inf(v)) return e_inf((v >> 63) ? -1 : 1); return e_real(v); }
static int signo_cerca(mt_e *f, const char *x, mt_e *a, int lado)
{
    f64 y = cerca(f, x, a, lado, 7);
    if (!f64_is_finite(y) || f64_eq(y, 0)) y = cerca(f, x, a, lado, 5);
    if (!f64_is_finite(y) || f64_eq(y, 0)) return 0;
    return (y >> 63) ? -1 : 1;
}
/* c / 0 */
static mt_e *infinito_de(mt_e *f, const char *x, mt_e *a, int lado)
{
    if (lado) { int s = signo_cerca(f, x, a, lado); return s ? e_inf(s) : 0; }
    int d = signo_cerca(f, x, a, 1), i = signo_cerca(f, x, a, -1);
    if (d && d == i) return e_inf(d);
    if (d && i) return no_existe(f64_div(F(d), F(0)), f64_div(F(i), F(0)));
    return 0;
}
/* f = N / D sin denominadores dentro (como together) */
static void junta_nd(mt_e *e, const char *x, mt_e **N, mt_e **Dn, int prof)
{
    int64_t k;
    if (prof > 12 || !e_tiene(e, x)) { *N = e; *Dn = e_int(1); return; }
    if (e->t == E_SUMA) {
        mt_e *n[32], *d[32]; int m = e->n < 32 ? e->n : 32;
        for (int i = 0; i < m; i++) junta_nd(e->a[i], x, &n[i], &d[i], prof + 1);
        mt_e *s = e_nary(E_SUMA, m), *dd = e_nary(E_PROD, m);
        for (int i = 0; i < m; i++) {
            mt_e *t = n[i];
            for (int j = 0; j < m; j++) if (j != i && !e_es(d[j], 1)) t = e_prod(t, d[j]);
            s->a[i] = t; dd->a[i] = d[i];
        }
        *N = S(s); *Dn = S(dd);
        return;
    }
    if (e->t == E_PROD) {
        mt_e *nn = e_nary(E_PROD, e->n), *dd = e_nary(E_PROD, e->n);
        for (int i = 0; i < e->n; i++) junta_nd(e->a[i], x, &nn->a[i], &dd->a[i], prof + 1);
        *N = S(nn); *Dn = S(dd);
        return;
    }
    if (e->t == E_POT && e_es_int(e->a[1], &k)) {
        mt_e *n, *d; junta_nd(e->a[0], x, &n, &d, prof + 1);
        if (k < 0) { *N = S(e_pot(d, e_int(-k))); *Dn = S(e_pot(n, e_int(-k))); }
        else { *N = S(e_pot(n, e_int(k))); *Dn = S(e_pot(d, e_int(k))); }
        return;
    }
    *N = e; *Dn = e_int(1);
}
static void separa_nd(mt_e *f, mt_e **N, mt_e **Dn, const char *x)
{
    mt_e *n = e_int(1), *d = e_int(1);
    int nf = f->t == E_PROD ? f->n : 1;
    for (int i = 0; i < nf; i++) {
        mt_e *g = f->t == E_PROD ? f->a[i] : f;
        if (g->t == E_POT && g->a[1]->t == E_NUM && rac_signo(g->a[1]->q) < 0 && e_tiene(g->a[0], x)) d = e_prod(d, e_pot(g->a[0], e_num(rac_neg(g->a[1]->q))));
        else n = e_prod(n, g);
    }
    *N = S(n); *Dn = S(d);
}
static mt_e *aplica_inf(mt_e *f, mt_e *L, const char *x, mt_e *a, int lado, mt_e *u)
{
    /* f es funcion de u con lim u = L infinito o un borde */
    int pos = L->t == E_INF ? L->f == 1 : 0;
    if (f->t == E_POT && !e_tiene(f->a[1], x)) {
        f64 n; if (!num_valor(f->a[1], &n)) return 0;
        if (L->t == E_INF) { if (f64_lt(n, 0)) return e_int(0); if (pos) return e_inf(1); int64_t k; if (e_es_int(f->a[1], &k)) return e_inf((k & 1) ? -1 : 1); return 0; }
        if (es_cero(L) && f64_lt(n, 0)) return infinito_de(f, x, a, lado);
        return 0;
    }
    if (f->t == E_POT && f->a[0]->t == E_CONST && f->a[0]->f == C_E) { if (L->t == E_INF) return pos ? e_inf(1) : e_int(0); return 0; }
    if (f->t == E_POT && !e_tiene(f->a[0], x) && L->t == E_INF) {
        f64 b; if (!num_valor(f->a[0], &b) || !f64_lt(0, b)) return 0;
        int mayor = f64_lt(F(1), b);
        if (f64_eq(b, F(1))) return e_int(1);
        return (mayor == pos) ? e_inf(1) : e_int(0);
    }
    if (f->t != E_FUN || f->n != 1) return 0;
    switch (f->f) {
    case F_LN: case F_LOG:
        if (L->t == E_INF && pos) return e_inf(1);
        if (es_cero(L)) return e_inf(-1);
        return 0;
    case F_ATAN: if (L->t == E_INF) return S(e_prod(e_frac(pos ? 1 : -1, 2), e_const(C_PI))); return 0;
    case F_TANH: if (L->t == E_INF) return e_int(pos ? 1 : -1); return 0;
    case F_SINH: case F_ASINH: if (L->t == E_INF) return e_inf(pos ? 1 : -1); return 0;
    case F_COSH: if (L->t == E_INF) return e_inf(1); return 0;
    case F_ACOSH: if (L->t == E_INF && pos) return e_inf(1); return 0;
    case F_ABS: if (L->t == E_INF) return e_inf(1); return 0;
    case F_ERF: if (L->t == E_INF) return e_int(pos ? 1 : -1); return 0;
    case F_SIN: case F_COS: if (L->t == E_INF) return e_txt("no existe (oscila)"); return 0;
    }
    (void)u;
    return 0;
}
/* x -> +inf: S^r = x^(d r) (S / x^d)^r con S polinomio de grado d (x > 0) */
static mt_e *saca_dominante(mt_e *e, const char *x)
{
    if (e->t == E_POT && e->a[1]->t == E_NUM && !rac_es_ent(e->a[1]->q) && e_tiene(e->a[0], x)) {
        mt_e *c[PG + 1]; int g;
        mt_e *B = saca_dominante(e->a[0], x);
        if (e_poli(B, x, c, &g, 40) && g >= 1) {
            mt_e *xd = e_pot(X(x), e_int(g));
            mt_e *q = expande(e_div(B, xd));
            return S(e_prod(e_pot(X(x), e_prod(e_int(g), e->a[1])), e_pot(q, e->a[1])));
        }
        return S(e_pot(B, e->a[1]));
    }
    if (!e->n) return e;
    mt_e *r = e_copia(e);
    for (int i = 0; i < e->n; i++) r->a[i] = saca_dominante(e->a[i], x);
    return S(r);
}
static mt_e *lim_r(mt_e *f, const char *x, mt_e *a, int lado)
{
    if (++llamadas_lim > 600 || mt_sin_memoria || mt_pila_llena()) return 0;
    if (++prof_lim > 12) { prof_lim--; return 0; }
    mt_e *r = 0; int ok;
    f = S(f);
    if (!e_tiene(f, x)) { r = f; goto fin; }
    if (es_inf(a) && a->f == 2) {
        /* x -> -inf: x = -u con u -> +inf */
        const char *u = scmp(x, "__v") ? "__v" : "__w";
        mt_e *g = intenta(sust(f, x, e_neg(e_var(u))), &ok);
        if (ok) { r = lim_r(g, u, e_inf(1), 0); goto fin; }
    }
    if (es_inf(a)) {
        f = saca_dominante(f, x);
        mt_e *t = e_var("__t");
        mt_e *g = intenta(sust(f, x, e_pot(t, e_int(-1))), &ok);
        if (ok) { r = lim_r(g, "__t", e_int(0), a->f == 2 ? -1 : 1); if (r) goto fin; }
    }
    if (!es_inf(a)) {
        /* sustitucion directa */
        mt_e *v = intenta(sust(f, x, a), &ok);
        if (ok && !e_tiene(v, x) && v->t != E_INF && !(v->t == E_REAL && f64_is_nan(v->r))) {
            f64 vv;
            if (!num_valor(v, &vv) || f64_is_finite(vv)) {
                /* funciones a saltos: comprueba numericamente */
                f64 nd = lim_num(f, x, a, lado ? lado : 1);
                if (num_valor(v, &vv) && f64_is_finite(nd) && f64_lt(f64_mul(D("1e-6"), f64_add(F(1), fabs_(vv))), fabs_(f64_sub(nd, vv)))) {
                    if (!lado) { f64 ni = lim_num(f, x, a, -1); if (!f64_eq(ni, nd)) { r = no_existe(nd, ni); goto fin; } }
                    r = de_num(nd); goto fin;
                }
                if (!lado) {
                    f64 ni = lim_num(f, x, a, -1);
                    if (num_valor(v, &vv) && f64_is_finite(ni) && f64_lt(f64_mul(D("1e-6"), f64_add(F(1), fabs_(vv))), fabs_(f64_sub(ni, vv)))) { r = no_existe(nd, ni); goto fin; }
                }
                r = v; goto fin;
            }
        }
    }
    /* sumas */
    if (f->t == E_SUMA) {
        mt_e *s = e_int(0); int pinf = 0, ninf = 0, mal = 0;
        for (int i = 0; i < f->n; i++) {
            mt_e *l = lim_r(f->a[i], x, a, lado);
            if (!l || l->t == E_TXT) { mal = 1; break; }
            if (l->t == E_INF) { if (l->f == 1) pinf = 1; else ninf = 1; }
            else s = e_suma(s, l);
        }
        if (!mal && !(pinf && ninf)) { r = pinf ? e_inf(1) : ninf ? e_inf(-1) : S(s); goto fin; }
        /* inf - inf con una raiz: por el conjugado (A + B) = (A^2 - B^2) / (A - B) */
        if (f->n == 2 && (busca_raiz(f->a[0]) || busca_raiz(f->a[1]))) {
            mt_e *A = f->a[0], *B = f->a[1];
            mt_e *nu = expande(e_resta(e_pot(A, e_int(2)), e_pot(B, e_int(2))));
            mt_e *de = S(e_resta(A, B));
            mt_e *l = lim_r(S(e_div(nu, de)), x, a, lado);
            if (l) { r = l; goto fin; }
        }
        /* inf - inf: una sola fraccion */
        mt_e *den; mt_e *num = mt_junta(f, x, &den);
        if (e_tiene(den, x)) { r = lim_r(S(e_div(num, den)), x, a, lado); if (r) goto fin; }
    }
    /* cocientes */
    for (int intento = 0; intento < 2; intento++) {
        mt_e *N, *Dn;
        if (!intento) separa_nd(f, &N, &Dn, x);
        else { junta_nd(f, x, &N, &Dn, 0); N = expande(N); Dn = expande(Dn); mt_e *q = S(e_div(N, Dn)); if (mt_err[0]) { mt_err[0] = 0; break; } separa_nd(q, &N, &Dn, x); if (e_es(Dn, 1)) break; }
        if (!e_es(Dn, 1)) {
            mt_e *ln = lim_r(N, x, a, lado), *ld = lim_r(Dn, x, a, lado);
            if (ln && ld && ln->t != E_TXT && ld->t != E_TXT) {
                int n0 = es_cero(ln), d0 = es_cero(ld), ni = es_inf(ln), di = es_inf(ld);
                if ((n0 && d0) || (ni && di)) {
                    mt_e *dn = deriva(N, x), *dd = deriva(Dn, x);
                    if (!mt_err[0]) { r = lim_r(S(e_div(dn, dd)), x, a, lado); if (r) goto fin; }
                    mt_err[0] = 0;
                } else if (d0 && !ni) { r = infinito_de(f, x, a, lado); if (r) goto fin; }
                else if (ni && finito(ld)) { f64 dv; num_valor(ld, &dv); r = e_inf(((ln->f == 2) ^ (int)(dv >> 63)) ? -1 : 1); goto fin; }
                else if (di && finito(ln)) { r = e_int(0); goto fin; }
                else if (finito(ln) && finito(ld)) { r = S(e_div(ln, ld)); goto fin; }
            }
        }
    }
    /* 0 * inf */
    if (f->t == E_PROD) {
        int i0 = -1, iinf = -1; mt_e *lims[32]; int n = f->n < 32 ? f->n : 32;
        for (int i = 0; i < n; i++) {
            lims[i] = lim_r(f->a[i], x, a, lado);
            if (!lims[i]) continue;
            if (es_cero(lims[i]) && i0 < 0) i0 = i;
            if (es_inf(lims[i]) && iinf < 0) iinf = i;
        }
        if (i0 >= 0 && iinf >= 0) {
            mt_e *A = f->a[i0], *B = f->a[iinf], *resto = e_int(1);
            for (int i = 0; i < f->n; i++) if (i != i0 && i != iinf) resto = e_prod(resto, f->a[i]);
            /* B / (1/A): el que tiende a infinito arriba (x ln x = ln x / (1/x)) */
            mt_e *q = 0;
            mt_e *dn = deriva(B, x), *dd = deriva(S(e_pot(A, e_int(-1))), x);
            if (!mt_err[0]) {
                mt_e *l1 = lim_r(S(e_div(dn, dd)), x, a, lado);
                if (!l1) { mt_e *dn2 = deriva(A, x), *dd2 = deriva(S(e_pot(B, e_int(-1))), x); if (!mt_err[0]) l1 = lim_r(S(e_div(dn2, dd2)), x, a, lado); }
                mt_err[0] = 0;
                if (l1) { mt_e *lr = lim_r(resto, x, a, lado); if (lr && finito(lr) && finito(l1)) { r = S(e_prod(l1, lr)); goto fin; } }
            }
            mt_err[0] = 0; (void)q;
        }
        /* producto de limites */
        int ok2 = 1, sg = 1, inf = 0; mt_e *p = e_int(1);
        for (int i = 0; i < n; i++) {
            if (!lims[i] || lims[i]->t == E_TXT) { ok2 = 0; break; }
            if (es_inf(lims[i])) { inf = 1; if (lims[i]->f == 2) sg = -sg; continue; }
            p = e_prod(p, lims[i]);
        }
        if (ok2) {
            p = S(p);
            if (!inf) { r = p; goto fin; }
            f64 pv; if (num_valor(p, &pv) && !f64_eq(pv, 0)) { r = e_inf(((pv >> 63) ? -sg : sg)); goto fin; }
        }
    }
    /* potencias con x en base y exponente: e^(v ln u) */
    if (f->t == E_POT && e_tiene(f->a[0], x) && e_tiene(f->a[1], x)) {
        mt_e *l = lim_r(S(e_prod(f->a[1], e_fun(F_LN, 1, f->a[0], 0))), x, a, lado);
        if (l) { if (l->t == E_INF) r = l->f == 1 ? e_inf(1) : e_int(0); else if (l->t != E_TXT) r = S(e_pot(e_const(C_E), l)); if (r) goto fin; }
    }
    /* funcion de algo que tiende a infinito o a un borde */
    if ((f->t == E_FUN && f->n == 1) || f->t == E_POT) {
        mt_e *u = f->t == E_FUN ? f->a[0] : (e_tiene(f->a[0], x) ? f->a[0] : f->a[1]);
        mt_e *L = lim_r(u, x, a, lado);
        if (L && L->t != E_TXT) {
            mt_e *g = aplica_inf(f, L, x, a, lado, u);
            if (g) { r = g; goto fin; }
            if (L->t != E_INF) {
                /* continua en L */
                mt_e *h = intenta(sust_sub(f, u, L), &ok);
                f64 hv;
                if (ok && num_valor(h, &hv)) { r = h; goto fin; }
            }
        }
    }
    /* numerico */
    {
        f64 d = lim_num(f, x, a, lado ? lado : 1);
        if (!lado && !es_inf(a)) {
            f64 i = lim_num(f, x, a, -1);
            if (f64_is_nan(d) || f64_is_nan(i)) { r = 0; goto fin; }
            int iguales = f64_is_inf(d) ? f64_eq(d, i) : f64_lt(fabs_(f64_sub(d, i)), f64_mul(D("1e-6"), f64_add(F(1), fabs_(d))));
            if (!iguales) { r = no_existe(d, i); goto fin; }
        }
        if (f64_is_nan(d)) { r = 0; goto fin; }
        mt_anota("limite estimado numericamente");
        r = de_num(d);
    }
fin:
    prof_lim--;
    return r;
}
mt_e *limite(mt_e *f, const char *x, mt_e *a, int lado)
{
    prof_lim = 0; llamadas_lim = 0;
    char viejo[300]; mt_cpy(viejo, mt_err, sizeof viejo); mt_err[0] = 0;
    mt_e *r = lim_r(f, x, a, lado);
    mt_err[0] = 0;
    mt_cpy(mt_err, viejo, sizeof mt_err);
    if (!r) { mt_error("no he podido calcular el limite (puede que no exista)"); return f; }
    /* comprobacion numerica del resultado exacto: si no casa, manda la estimacion numerica */
    f64 v, nd;
    if (r->t != E_REAL && r->t != E_TXT) {
        nd = lim_num(S(f), x, a, lado ? lado : 1);
        int fiable = lim_num_ok;
        if (num_valor(r, &v)) {
            if (fiable && f64_is_finite(nd) && f64_lt(f64_mul(D("1e-5"), f64_add(F(1), fabs_(v))), fabs_(f64_sub(nd, v)))) { mt_anota("limite estimado numericamente"); return e_real(nd); }
        } else if (r->t == E_INF) {
            if (fiable && f64_is_finite(nd)) { mt_anota("limite estimado numericamente"); return e_real(nd); }
        }
    }
    return r;
}

/* ---------------------------------------------------------------- integral definida */
static mt_e *valor_borde(mt_e *F, const char *x, mt_e *a, int lado)
{
    if (a->t != E_INF) {
        int ok; mt_e *v = intenta(sust(F, x, a), &ok);
        f64 vv;
        if (ok && (!num_valor(v, &vv) || f64_is_finite(vv)) && !(v->t == E_REAL && f64_is_nan(v->r))) return v;
    }
    return limite(F, x, a, lado);
}
mt_e *integral_def(mt_e *f, const char *x, mt_e *a, mt_e *b)
{
    f = S(f);
    if (e_eq(a, b)) return e_int(0);
    f64 av, bv; int na = a->t == E_INF || num_valor(a, &av), nb = b->t == E_INF || num_valor(b, &bv);
    if (a->t == E_INF) av = f64_div(a->f == 2 ? F(-1) : F(1), F(0));
    if (b->t == E_INF) bv = f64_div(b->f == 2 ? F(-1) : F(1), F(0));
    mt_e *Fp = primitiva(f, x);
    if (!na || !nb) {
        if (!Fp) { mt_error("no encuentro primitiva y los limites no son numericos"); return f; }
        return S(e_resta(sust(Fp, x, b), sust(Fp, x, a)));
    }
    f64 err; f64 N = integra_num(f, x, av, bv, &err);
    int num_ok = f64_is_finite(N) && f64_lt(err, f64_mul(D("1e-6"), f64_add(F(1), fabs_(N))));
    /* singularidades dentro (intervalo finito) */
    int sing = 0;
    if (!f64_is_inf(av) && !f64_is_inf(bv)) {
        for (int i = 1; i < 200; i++) { f64 t = f64_add(av, f64_mul(f64_sub(bv, av), f64_div(F(i), F(200)))); if (!f64_is_finite(ev(f, x, t))) { sing = 1; break; } }
    }
    if (Fp && !sing) {
        int lo = f64_lt(av, bv) ? 1 : -1;
        mt_e *Fa = valor_borde(Fp, x, a, lo), *Fb = valor_borde(Fp, x, b, -lo);
        if (!mt_err[0] && Fa->t != E_TXT && Fb->t != E_TXT) {
            if (Fa->t == E_INF || Fb->t == E_INF) {
                mt_e *r = S(e_resta(Fb, Fa));
                if (r->t == E_INF) { mt_anota("la integral diverge"); return r; }
            } else {
                mt_e *r = S(e_resta(Fb, Fa));
                f64 rv;
                if (num_valor(r, &rv)) {
                    if (num_ok && f64_lt(f64_mul(D("1e-6"), f64_add(F(1), fabs_(N))), fabs_(f64_sub(rv, N)))) { mt_anota("calculo numerico (la primitiva no es continua en el intervalo)"); return e_real(N); }
                    return r;
                }
                return r;
            }
        }
        mt_err[0] = 0;
    }
    if (sing) {
        /* singularidad interior: si la primitiva es continua y finita en los bordes sirve igualmente */
        if (!num_ok) { mt_error("la integral no converge (hay una singularidad en el intervalo)"); return f; }
    }
    if (!num_ok) {
        if (f64_is_finite(N)) { mt_anota("calculo numerico con poca precision: puede que la integral no converja"); return e_real(N); }
        mt_error("la integral no converge");
        return f;
    }
    mt_anota("integral calculada numericamente");
    return e_real(N);
}

/* ---------------------------------------------------------------- sumas y productos */
static mt_e *valor_k(mt_e *f, const char *k, mt_rac v) { return S(sust(f, k, e_num(v))); }
static mt_rac bernoulli(int m)
{
    static mt_rac B[64]; static int hecho;
    if (!hecho || m >= 64) {
        B[0] = rac_de(1, 1);
        for (int n = 1; n < 64; n++) {
            mt_rac s = rac_de(0, 1); mt_ent c = ent_de(1);              /* C(n+1, k) */
            for (int k = 0; k < n; k++) { s = rac_suma(s, rac_mul(rac_ent(c), B[k])); mt_ent q, r; ent_divmod(ent_mul(c, ent_de(n + 1 - k)), ent_de(k + 1), &q, &r); c = q; }
            mt_rac t; rac_div(rac_neg(s), rac_de(n + 1, 1), &t); B[n] = t;
        }
        hecho = 0;   /* las fracciones viven en el monton del calculo: se rehacen cada vez */
    }
    return B[m < 64 ? m : 0];
}
static mt_e *zeta_par(int p)
{
    /* zeta(2m) = (-1)^(m+1) B_2m (2 pi)^2m / (2 (2m)!) */
    int m = p / 2;
    mt_rac b = bernoulli(2 * m);
    mt_ent f = ent_de(1); for (int i = 2; i <= 2 * m; i++) f = ent_mul(f, ent_de(i));
    mt_rac c = rac_mul(b, rac_ent(ent_pot(ent_de(2), (uint32_t)(2 * m))));
    rac_div(c, rac_ent(ent_mul(ent_de(2), f)), &c);
    if (!(m & 1)) c = rac_neg(c);
    return S(e_prod(e_num(c), e_pot(e_const(C_PI), e_int(2 * m))));
}
static mt_e *suma_directa(mt_e *f, const char *k, mt_rac a, mt_rac b, int prod)
{
    mt_e *acc = e_int(prod ? 1 : 0);
    mt_e **bloque = (mt_e **)mt_mem(65 * sizeof(mt_e *)); int nb = 0;
    for (mt_rac t = a; rac_cmp(t, b) <= 0; t = rac_suma(t, rac_de(1, 1))) {
        int ok; mt_e *v = intenta(sust(f, k, e_num(t)), &ok);
        if (!ok) { mt_error(prod ? "un factor no esta definido" : "un termino no esta definido"); return f; }
        bloque[nb++] = v;
        if (nb == 64) { mt_e *s = e_nary(prod ? E_PROD : E_SUMA, nb + 1); s->a[0] = acc; for (int i = 0; i < nb; i++) s->a[i + 1] = bloque[i]; acc = S(s); nb = 0; }
        if (mt_sin_memoria) return f;
    }
    mt_e *s = e_nary(prod ? E_PROD : E_SUMA, nb + 1); s->a[0] = acc; for (int i = 0; i < nb; i++) s->a[i + 1] = bloque[i];
    return S(s);
}
/* razon constante f(k+1)/f(k) */
static mt_e *razon(mt_e *f, const char *k)
{
    int ok; mt_e *q = intenta(e_div(sust(f, k, e_suma(X(k), e_int(1))), f), &ok);
    if (!ok) return 0;
    q = S(expande(q));
    if (e_tiene(q, k)) { /* x^(k+1)/x^k */ mt_e *c[2]; (void)c; return 0; }
    return q;
}
/* suma infinita numerica con correccion de cola */
static mt_e *suma_num(mt_e *f, const char *k, mt_rac a)
{
    f64 s = 0; int64_t a0; if (!ent_a_i64(rac_suelo(a).n, &a0)) return 0;
    int64_t N = 20000;
    f64 prev = 0; int alterna = 1;
    f64 parc[4]; int np = 0;
    for (int64_t j = a0; j < a0 + N; j++) {
        f64 t = ev(f, k, F(j));
        if (!f64_is_finite(t)) { mt_error("un termino no esta definido"); return 0; }
        if (j > a0 && !f64_eq(prev, 0) && ((prev >> 63) == (t >> 63))) alterna = 0;
        prev = t;
        s = f64_add(s, t);
        if (j >= a0 + N - 4) parc[np++] = s;
    }
    f64 tN = fabs_(ev(f, k, F(a0 + N))), t2N = fabs_(ev(f, k, F(a0 + 2 * N)));
    if (alterna) {
        /* media de sumas parciales consecutivas (Euler) */
        for (int it = 0; it < 3; it++) { for (int i = 0; i + 1 < np; i++) parc[i] = f64_mul(f64_add(parc[i], parc[i + 1]), D("0.5")); np--; }
        mt_anota("suma calculada numericamente");
        return e_real(parc[0]);
    }
    /* criterio: si los terminos no bajan como 1/k^p con p > 1, diverge */
    if (f64_eq(tN, 0)) { mt_anota("suma calculada numericamente"); return e_real(s); }
    f64 p = f64_div(f64_log(f64_div(tN, t2N)), f64_log(F(2)));
    if (!f64_is_finite(p) || f64_lt(p, D("1.02"))) { mt_anota("la serie diverge"); return e_inf(1); }
    f64 err; f64 cola = integra_num(f, k, f64_add(F(a0 + N), D("-0.5")), f64_div(F(1), F(0)), &err);
    if (!f64_is_finite(cola)) { mt_anota("la serie diverge"); return e_inf(1); }
    mt_anota("suma calculada numericamente");
    return e_real(f64_add(s, cola));
}
mt_e *sumatorio(mt_e *f, const char *k, mt_e *a, mt_e *b, int prod)
{
    if (a->t != E_NUM || !rac_es_ent(a->q)) { mt_error("el limite inferior debe ser un entero"); return f; }
    if (!e_tiene(f, k)) {
        if (b->t == E_INF) { if (es_cero(f)) return e_int(0); return prod ? (mt_error("producto infinito"), f) : e_inf(1); }
        mt_e *n = S(e_suma(e_resta(b, a), e_int(1)));
        return prod ? S(e_pot(f, n)) : S(e_prod(f, n));
    }
    if (b->t == E_NUM) {
        if (!rac_es_ent(b->q)) { mt_error("el limite superior debe ser un entero"); return f; }
        mt_rac n = rac_resta(b->q, a->q);
        if (rac_signo(n) < 0) return e_int(prod ? 1 : 0);
        int64_t nn; if (ent_a_i64(n.n, &nn) && nn <= (prod ? 5000 : 20000)) return suma_directa(f, k, a->q, b->q, prod);
    }
    if (prod) {
        if (f->t == E_VAR) { /* b! / (a-1)! */ return S(e_div(e_fun(F_FACT, 1, b, 0), e_fun(F_FACT, 1, e_resta(a, e_int(1)), 0))); }
        mt_error("no se calcular ese producto"); return f;
    }
    /* polinomio en k: interpolacion exacta de las sumas parciales */
    mt_e *c[PG + 1]; int g;
    if (e_poli(f, k, c, &g, 30) && ninguno_tiene(c, g + 1, k)) {
        if (b->t == E_INF) { mt_anota("la serie diverge"); return e_inf(1); }
        int m = g + 2;
        mt_e *ys[34]; mt_rac xs[34];
        mt_e *acc = e_int(0);
        for (int i = 0; i < m; i++) { xs[i] = rac_suma(a->q, rac_de(i, 1)); acc = S(e_suma(acc, valor_k(f, k, xs[i]))); ys[i] = acc; }
        /* Lagrange en b */
        mt_e *s = e_int(0);
        for (int i = 0; i < m; i++) {
            mt_e *t = ys[i];
            for (int j = 0; j < m; j++) if (j != i) { mt_rac d = rac_resta(xs[i], xs[j]), inv; rac_div(rac_de(1, 1), d, &inv); t = e_prod(t, e_prod(e_resta(b, e_num(xs[j])), e_num(inv))); }
            s = e_suma(s, t);
        }
        return expande(s);
    }
    /* geometrica */
    mt_e *r = razon(f, k);
    if (r) {
        mt_e *f0 = valor_k(f, k, a->q);
        if (b->t == E_INF) {
            f64 rv; if (!num_valor(r, &rv)) { mt_error("no se si la serie converge"); return f; }
            if (!f64_lt(fabs_(rv), F(1))) { mt_anota("la serie diverge"); return e_inf(1); }
            return S(e_div(f0, e_resta(e_int(1), r)));
        }
        if (e_es(r, 1)) return S(e_prod(f0, e_suma(e_resta(b, a), e_int(1))));
        return S(e_div(e_prod(f0, e_resta(e_int(1), e_pot(r, e_suma(e_resta(b, a), e_int(1))))), e_resta(e_int(1), r)));
    }
    /* c / k^p */
    {
        mt_e *g2 = S(e_prod(f, e_pot(X(k), e_int(1))));
        (void)g2;
        int nf = f->t == E_PROD ? f->n : 1; mt_e *cte = e_int(1); int64_t p = 0; int okp = 1;
        for (int i = 0; i < nf; i++) {
            mt_e *h = f->t == E_PROD ? f->a[i] : f;
            if (!e_tiene(h, k)) { cte = e_prod(cte, h); continue; }
            if (h->t == E_POT && h->a[0]->t == E_VAR && e_es_int(h->a[1], &p) && p < 0) continue;
            okp = 0;
        }
        if (okp && p < 0 && b->t == E_INF) {
            int64_t q = -p;
            if (q <= 1) { mt_anota("la serie diverge"); return e_inf(1); }
            int64_t a0; ent_a_i64(a->q.n, &a0);
            if (a0 >= 1 && !(q & 1) && q <= 40) {
                mt_e *z = zeta_par((int)q);
                if (a0 > 1) z = e_resta(z, suma_directa(e_pot(X(k), e_int(p)), k, rac_de(1, 1), rac_de(a0 - 1, 1), 0));
                return S(e_prod(cte, z));
            }
        }
    }
    /* racional con raices enteras en el denominador: telescopica */
    {
        mt_e *den; mt_e *num = mt_junta(f, k, &den);
        mt_e *cn[PG + 1], *cd[PG + 1]; int gn, gd;
        pq *pn = pq_nuevo(), *pd = pq_nuevo();
        if (e_tiene(den, k) && e_poli(num, k, cn, &gn, PG) && e_poli(expande(den), k, cd, &gd, PG) && pq_de(cn, gn, pn) && pq_de(cd, gd, pd) && gd >= 2 && gn <= gd - 2 + (b->t != E_INF)) {
            pq *t = pq_nuevo(); *t = *pd;
            mt_rac *rz = (mt_rac *)mt_mem(PG * sizeof(mt_rac)); int nr = pq_raices_rac(t, rz, PG);
            int enteras = nr == gd;
            for (int i = 0; i < nr; i++) { if (!rac_es_ent(rz[i])) enteras = 0; for (int j = 0; j < i; j++) if (!rac_cmp(rz[i], rz[j])) enteras = 0; }
            if (enteras && gn < gd) {
                /* A_i = num(r_i) / den'(r_i) */
                mt_rac *A = (mt_rac *)mt_mem(PG * sizeof(mt_rac)); mt_rac sA = rac_de(0, 1);
                pq *dd = pq_nuevo(); dd->g = pd->g - 1; for (int j = 1; j <= pd->g; j++) dd->c[j - 1] = rac_mul(pd->c[j], rac_de(j, 1));
                for (int i = 0; i < nr; i++) { rac_div(pq_val(pn, rz[i]), pq_val(dd, rz[i]), &A[i]); sA = rac_suma(sA, A[i]); }
                int64_t a0; ent_a_i64(a->q.n, &a0);
                int polos = 0; for (int i = 0; i < nr; i++) { int64_t ri; ent_a_i64(rz[i].n, &ri); if (a0 - ri - 1 < 0) polos = 1; }
                if (!polos) {
                    if (b->t == E_INF) {
                        if (!rac_es_cero(sA)) { mt_anota("la serie diverge"); return e_inf(1); }
                        /* S = - sum A_i H(a - r_i - 1) */
                        mt_rac s = rac_de(0, 1);
                        for (int i = 0; i < nr; i++) {
                            int64_t ri; ent_a_i64(rz[i].n, &ri); int64_t m = a0 - ri - 1;
                            mt_rac H = rac_de(0, 1); for (int64_t j = 1; j <= m; j++) H = rac_suma(H, rac_de(1, j));
                            s = rac_resta(s, rac_mul(A[i], H));
                        }
                        return e_num(s);
                    }
                    if (rac_es_cero(sA)) {
                        /* hasta n: sum A_i (H(n - r_i) - H(a - r_i - 1)); con sum A_i = 0, H(n - R) se cancela */
                        int64_t R = 0; for (int i = 0; i < nr; i++) { int64_t ri; ent_a_i64(rz[i].n, &ri); if (!i || ri > R) R = ri; }
                        mt_e *s = e_int(0);
                        for (int i = 0; i < nr; i++) {
                            int64_t ri; ent_a_i64(rz[i].n, &ri); int64_t m = a0 - ri - 1;
                            mt_rac H = rac_de(0, 1); for (int64_t j = 1; j <= m; j++) H = rac_suma(H, rac_de(1, j));
                            mt_e *part = e_num(rac_neg(H));
                            for (int64_t tt = ri; tt <= R - 1; tt++) part = e_suma(part, e_pot(e_resta(b, e_int(tt)), e_int(-1)));
                            s = e_suma(s, e_prod(e_num(A[i]), part));
                        }
                        return S(s);
                    }
                }
            }
        }
    }
    /* 1/k! y r^k/k! */
    if (b->t == E_INF) {
        int ok; mt_e *g = intenta(e_prod(f, e_fun(F_FACT, 1, X(k), 0)), &ok);
        if (ok && !e_eq(g, f)) {
            g = S(g);
            int64_t a0; ent_a_i64(a->q.n, &a0);
            if (!e_tiene(g, k) || razon(g, k)) {
                mt_e *rr = e_tiene(g, k) ? razon(g, k) : e_int(1);
                mt_e *g0 = valor_k(g, k, rac_de(0, 1));
                if (rr && !e_tiene(rr, k) && a0 >= 0 && a0 < 200) {
                    mt_e *tot = S(e_prod(g0, e_pot(e_const(C_E), rr)));
                    if (a0 > 0) tot = S(e_resta(tot, suma_directa(f, k, rac_de(0, 1), rac_de(a0 - 1, 1), 0)));
                    return tot;
                }
            }
        }
        mt_e *n = suma_num(f, k, a->q);
        if (n) return n;
        return f;
    }
    mt_error("no encuentro una formula cerrada para esa suma");
    return f;
}

/* ---------------------------------------------------------------- Taylor */
mt_e *taylor(mt_e *f, const char *x, mt_e *a, int n)
{
    mt_e *s = e_int(0), *g = f;
    mt_ent fact = ent_de(1);
    for (int k = 0; k <= n; k++) {
        if (k) { g = deriva(g, x); fact = ent_mul(fact, ent_de(k)); if (mt_err[0]) return f; }
        int ok; mt_e *v = intenta(sust(g, x, a), &ok);
        f64 vv;
        if (!ok || (num_valor(v, &vv) == 0 && e_es_cte(v)) ) {
            v = limite(g, x, a, 0);
            if (mt_err[0]) return f;
        }
        if (v->t == E_INF || v->t == E_TXT) { mt_error("la funcion no es derivable en ese punto"); return f; }
        mt_e *t = e_prod(e_div(v, e_num(rac_ent(fact))), e_pot(e_resta(X(x), a), e_int(k)));
        s = e_suma(s, t);
    }
    return S(s);
}

/* ---------------------------------------------------------------- ecuaciones diferenciales */
static int primas(const char *s, char *base, int cap)
{
    int n = 0, k = 0;
    while (s[n] && s[n] != '\'') { if (k + 1 < cap) base[k++] = s[n]; n++; }
    base[k] = 0;
    int p = 0; while (s[n] == '\'') { p++; n++; }
    return s[n] ? -1 : p;
}
static void nombre_der(const char *y, int k, char *o, int cap) { mt_cpy(o, y, (uint32_t)cap); for (int i = 0; i < k; i++) mt_cat(o, "'", (uint32_t)cap); }
/* y(x), y'(x) -> variables */
static mt_e *quita_llamadas(mt_e *e, const char *y, const char *x)
{
    if (e->t == E_FUN && e->f == F_NADA && e->n == 1 && e->a[0]->t == E_VAR && !scmp(e->a[0]->s, x)) {
        char b[40]; if (primas(e->s, b, sizeof b) >= 0 && !scmp(b, y)) return e_var(e->s);
    }
    if (!e->n) return e;
    mt_e *r = e_copia(e);
    for (int i = 0; i < e->n; i++) r->a[i] = quita_llamadas(e->a[i], y, x);
    return r;
}
static void busca_primas(mt_e *e, char *y, int *ord)
{
    if (e->t == E_VAR || (e->t == E_FUN && e->f == F_NADA)) {
        char b[40]; int p = primas(e->s, b, sizeof b);
        if (p > 0) { if (!y[0]) mt_cpy(y, b, 40); if (!scmp(b, y) && p > *ord) *ord = p; }
    }
    for (int i = 0; i < e->n; i++) busca_primas(e->a[i], y, ord);
}
static mt_e *C_(int i) { char b[8] = { 'C', (char)('0' + i), 0 }; return e_var(b); }
/* RK45 (Dormand-Prince) para y' = F(x, y) en dimension 1 o 2 */
static int rk45(mt_e **G, int dim, const char *x, const char **yn, f64 x0, f64 *y0, f64 x1)
{
    static const char *const A[7][6] = {
        { 0 }, { "0.2" }, { "0.075", "0.225" }, { "0.9777777777777777777", "-3.7333333333333333333", "3.5555555555555555556" },
        { "2.9525986892242036275", "-11.595793324188385917", "9.8228928516994360616", "-0.29080932784636488340" },
        { "2.8462752525252525253", "-10.757575757575757576", "8.9064227177434724605", "0.27840909090909090909", "-0.27353130360205831904" },
        { "0.091145833333333333333", "0", "0.44923629829290206649", "0.65104166666666666667", "-0.32237617924528301887", "0.13095238095238095238" } };
    static const char *const Cc[7] = { "0", "0.2", "0.3", "0.8", "0.88888888888888888889", "1", "1" };
    static const char *const E5[7] = { "0.0012326388888888888889", "0", "-0.0042527702905061394", "0.036979166666666666667", "-0.050863797169811320755", "0.041904761904761904762", "-0.025" };
    f64 h = f64_mul(f64_sub(x1, x0), D("0.01"));
    if (f64_eq(h, 0)) return 0;
    f64 xc = x0, y[2] = { y0[0], dim > 1 ? y0[1] : 0 };
    const char *nm[3] = { x, yn[0], dim > 1 ? yn[1] : "" };
    for (int it = 0; it < 200000; it++) {
        int fin = 0;
        if (f64_lt(fabs_(f64_sub(x1, xc)), fabs_(h)) || f64_eq(fabs_(f64_sub(x1, xc)), fabs_(h))) { h = f64_sub(x1, xc); fin = 1; }
        f64 k[7][2];
        for (int s = 0; s < 7; s++) {
            f64 ys[2] = { y[0], y[1] };
            for (int j = 0; j < s; j++) for (int d = 0; d < dim; d++) ys[d] = f64_add(ys[d], f64_mul(h, f64_mul(D(A[s][j]), k[j][d])));
            f64 vals[3] = { f64_add(xc, f64_mul(D(Cc[s]), h)), ys[0], ys[1] };
            for (int d = 0; d < dim; d++) { k[s][d] = ev2(G[d], nm, vals, dim + 1); if (!f64_is_finite(k[s][d])) return -1; }
        }
        f64 yn5[2], er = 0;
        for (int d = 0; d < dim; d++) {
            f64 s5 = y[d], e = 0;
            for (int s = 0; s < 6; s++) s5 = f64_add(s5, f64_mul(h, f64_mul(D(A[6][s]), k[s][d])));
            for (int s = 0; s < 7; s++) e = f64_add(e, f64_mul(h, f64_mul(D(E5[s]), k[s][d])));
            yn5[d] = s5;
            f64 sc = f64_add(D("1e-13"), f64_mul(D("1e-12"), fabs_(s5)));
            f64 r = fabs_(f64_div(e, sc)); if (f64_lt(er, r)) er = r;
        }
        if (!f64_lt(F(1), er)) {
            xc = f64_add(xc, h); y[0] = yn5[0]; y[1] = yn5[1];
            if (fin) { y0[0] = y[0]; if (dim > 1) y0[1] = y[1]; return 0; }
        } else fin = 0;
        f64 fct = f64_eq(er, 0) ? F(5) : f64_mul(D("0.9"), f64_pow(er, D("-0.2")));
        if (f64_lt(F(5), fct)) fct = F(5);
        if (f64_lt(fct, D("0.2"))) fct = D("0.2");
        h = f64_mul(h, fct);
        if (f64_lt(fabs_(h), D("1e-14"))) return -1;
    }
    return -1;
}
static int verifica_edo(mt_e *Fe, mt_e *ysol, const char *y, const char *x, int ord, int nc)
{
    mt_e *d[6]; d[0] = ysol;
    for (int k = 1; k <= ord; k++) { d[k] = deriva(d[k - 1], x); if (mt_err[0]) { mt_err[0] = 0; return 0; } }
    static const char *const CV[] = { "1.1", "-0.7", "0.4", "2.3", "-1.9" };
    static const char *const XV[] = { "0.3", "0.7", "1.3", "2.1" };
    const char *nm[24]; f64 val[24]; int n = 0;
    nm[n] = x; n++;
    for (int k = 0; k <= ord; k++) { char *b = (char *)mt_mem(40); nombre_der(y, k, b, 40); nm[n++] = b; }
    for (int i = 0; i < nc; i++) { char *b = (char *)mt_mem(4); b[0] = 'C'; b[1] = (char)('1' + i); b[2] = 0; nm[n++] = b; }
    /* las demas letras (parametros: y' = -k y) toman valores de prueba */
    const char *otras[8]; int no = 0;
    { const char *v[24]; int nv = 0; e_vars(Fe, v, &nv, 24); e_vars(ysol, v, &nv, 24);
      for (int i = 0; i < nv && no < 8; i++) { int ya = 0; for (int j = 0; j < n; j++) if (!scmp(nm[j], v[i])) ya = 1; if (!ya) otras[no++] = v[i]; } }
    static const char *const PV[] = { "0.83", "1.37", "0.29", "2.11", "0.61", "1.73", "0.47", "1.19" };
    int buenos = 0;
    for (int p = 0; p < 4; p++) {
        val[0] = D(XV[p]);
        for (int i = 0; i < nc; i++) val[2 + ord + i] = D(CV[i]);
        const char *nc_[20]; f64 vc[20]; int m = 0; nc_[m] = x; vc[m++] = val[0];
        for (int i = 0; i < nc; i++) { nc_[m] = nm[2 + ord + i]; vc[m++] = val[2 + ord + i]; }
        for (int i = 0; i < no; i++) { nc_[m] = otras[i]; vc[m++] = D(PV[i]); nm[n + i] = otras[i]; val[n + i] = D(PV[i]); }
        int mal = 0;
        for (int k = 0; k <= ord; k++) { val[1 + k] = ev2(d[k], nc_, vc, m); if (!f64_is_finite(val[1 + k])) mal = 1; }
        if (mal) continue;
        f64 r = ev2(Fe, nm, val, n + no);
        if (!f64_is_finite(r)) continue;
        f64 esc = F(1); for (int k = 0; k <= ord; k++) esc = f64_add(esc, fabs_(val[1 + k]));
        if (f64_lt(f64_mul(D("1e-7"), esc), fabs_(r))) return 0;
        buenos++;
    }
    return buenos >= 2;
}
/* quita los terminos de yp que ya estan en la solucion homogenea */
static mt_e *limpia_particular(mt_e *yp, mt_e **base, int nb, const char *x)
{
    mt_e *e = expande(yp);
    if (e->t != E_SUMA) { for (int i = 0; i < nb; i++) { int ok; mt_e *q = intenta(e_div(e, base[i]), &ok); if (ok && !e_tiene(q, x)) return e_int(0); } return e; }
    mt_e *r = e_nary(E_SUMA, e->n); int n = 0;
    for (int j = 0; j < e->n; j++) {
        int dentro = 0;
        for (int i = 0; i < nb && !dentro; i++) { int ok; mt_e *q = intenta(e_div(e->a[j], base[i]), &ok); if (ok && !e_tiene(q, x)) dentro = 1; }
        if (!dentro) r->a[n++] = e->a[j];
    }
    r->n = (uint16_t)n;
    return S(r);
}
static mt_e *quita_abs_ln(mt_e *e)
{
    if (e->t == E_FUN && e->f == F_LN && e->a[0]->t == E_FUN && e->a[0]->f == F_ABS) return e_fun(F_LN, 1, quita_abs_ln(e->a[0]->a[0]), 0);
    if (!e->n) return e;
    mt_e *r = e_copia(e); for (int i = 0; i < e->n; i++) r->a[i] = quita_abs_ln(e->a[i]);
    return r;
}
mt_e *edo(mt_e *e)
{
    mt_e *ec = e->a[0];
    char y[40] = { 0 }; int ord = 0;
    busca_primas(ec, y, &ord);
    if (!ord) { mt_error("no veo derivadas: escribe la ecuacion con y', y'' (por ejemplo edo(y'' + y = 0))"); return e; }
    /* variable independiente */
    const char *x = 0; mt_e *xeval = 0;
    struct { int k; mt_e *x0, *v; } cond[8]; int nc = 0;
    for (int i = 1; i < e->n; i++) {
        mt_e *a = e->a[i];
        if (a->t == E_VAR) { char b[40]; primas(a->s, b, sizeof b); if (scmp(b, y)) x = a->s; continue; }
        if (a->t == E_IGUAL && a->a[0]->t == E_FUN && a->a[0]->f == F_NADA && a->a[0]->n == 1) {
            char b[40]; int p = primas(a->a[0]->s, b, sizeof b);
            if (p >= 0 && !scmp(b, y) && nc < 8) { cond[nc].k = p; cond[nc].x0 = S(a->a[0]->a[0]); cond[nc].v = S(a->a[1]); nc++; continue; }
        }
        if (a->t == E_IGUAL && a->a[0]->t == E_VAR) { xeval = S(a->a[1]); if (!x) x = a->a[0]->s; continue; }
        if (a->t == E_LISTA) { mt_error("escribe las condiciones separadas: edo(ecuacion, y(0) = 1, y'(0) = 0)"); return e; }
        mt_error("no entiendo un argumento de edo"); return e;
    }
    if (!x) {
        /* x o t si aparecen; si no, x (las demas letras son constantes: y' = -k y) */
        const char *v[24]; int n = 0; e_vars(ec, v, &n, 24);
        for (int i = 0; i < n && !x; i++) if (!scmp(v[i], "x")) x = "x";
        for (int i = 0; i < n && !x; i++) if (!scmp(v[i], "t")) x = "t";
        if (!x) x = "x";
    }
    ec = quita_llamadas(ec, y, x);
    mt_e *Fe = ec->t == E_IGUAL ? S(e_resta(ec->a[0], ec->a[1])) : S(ec);
    if (mt_err[0]) return e;
    char yn[6][40]; for (int k = 0; k <= ord && k < 6; k++) nombre_der(y, k, yn[k], 40);
    if (ord > 5) { mt_error("orden demasiado alto"); return e; }
    mt_e *sol = 0; int nconst = ord;
    mt_e *base[6]; int nb = 0;
    if (ord == 1) {
        mt_e *c[3]; int g;
        mt_e *G = 0;
        if (e_poli(Fe, yn[1], c, &g, 2) && g == 1) G = S(e_div(e_neg(c[0]), c[1]));
        if (G) {
            mt_e *cy[3]; int gy;
            if (e_poli(G, y, cy, &gy, 2) && gy <= 1 && !e_tiene(cy[0], y) && !e_tiene(cy[1], y)) {
                /* lineal: y' = A y + B */
                mt_e *A = gy == 1 ? cy[1] : e_int(0), *B = cy[0];
                if (es_cero(A)) { mt_e *I = primitiva(B, x); if (I) sol = S(e_suma(I, C_(1))); }
                else {
                    mt_e *IA = primitiva(A, x);
                    if (IA) {
                        mt_e *mu = S(e_pot(e_const(C_E), e_neg(quita_abs_ln(IA))));
                        mt_e *I = es_cero(B) ? e_int(0) : primitiva(S(e_prod(mu, B)), x);
                        if (I) { sol = S(e_div(e_suma(I, C_(1)), mu)); base[nb++] = S(e_pot(mu, e_int(-1))); }
                    }
                }
            }
            if (!sol) {
                /* separable: G = f(x) g(y) */
                const char *nm[2] = { x, y };
                static const char *const P[4][2] = { { "0.7", "1.3" }, { "1.9", "0.45" }, { "0.35", "2.2" }, { "1.4", "1.7" } };
                f64 v00 = 0; int sep = 1, hay = 0;
                for (int i = 0; i < 4 && sep; i++) for (int j = 0; j < 4 && sep; j++) {
                    f64 a1[2] = { D(P[i][0]), D(P[i][1]) }, a2[2] = { D(P[j][0]), D(P[j][1]) }, a3[2] = { a1[0], a2[1] }, a4[2] = { a2[0], a1[1] };
                    f64 g1 = ev2(G, nm, a1, 2), g2 = ev2(G, nm, a2, 2), g3 = ev2(G, nm, a3, 2), g4 = ev2(G, nm, a4, 2);
                    if (!f64_is_finite(g1) || !f64_is_finite(g2) || !f64_is_finite(g3) || !f64_is_finite(g4)) continue;
                    f64 l = f64_mul(g1, g2), r = f64_mul(g3, g4);
                    if (f64_lt(f64_mul(D("1e-9"), f64_add(F(1), fabs_(l))), fabs_(f64_sub(l, r)))) sep = 0;
                    hay = 1;
                }
                (void)v00;
                if (sep && hay) {
                    /* punto con G != 0 */
                    mt_e *x0 = 0, *y0 = 0;
                    static const int PX[] = { 1, 2, 3, -1 }, PY[] = { 1, 2, 3, -1 };
                    for (int i = 0; i < 4 && !x0; i++) for (int j = 0; j < 4 && !x0; j++) { const char *nm2[2] = { x, y }; f64 a[2] = { F(PX[i]), F(PY[j]) }; f64 gv = ev2(G, nm2, a, 2); if (f64_is_finite(gv) && !f64_eq(gv, 0)) { x0 = e_int(PX[i]); y0 = e_int(PY[j]); } }
                    if (x0) {
                        int ok;
                        mt_e *fx = intenta(sust(G, y, y0), &ok);
                        mt_e *gy = ok ? intenta(e_div(sust(G, x, x0), sust(sust(G, x, x0), y, y0)), &ok) : 0;
                        if (ok) {
                            mt_e *H = primitiva(S(e_pot(gy, e_int(-1))), y), *K = primitiva(fx, x);
                            if (H && K) {
                                mt_e *ecs = S(e_resta(H, e_suma(K, C_(1))));
                                mt_e *r = resuelve_una(ecs, y);
                                mt_err[0] = 0;
                                if (r && r->n >= 1 && r->n <= 2 && r->a[0]->t != E_TXT && !e_tiene(r->a[0], y)) {
                                    if (r->n == 1) sol = r->a[0];
                                    else {
                                        /* con condiciones se elige la rama; sin ellas, las dos */
                                        sol = r->a[nc ? 0 : 0];
                                        if (nc && cond[0].k == 0) {
                                            for (int i = 0; i < r->n; i++) {
                                                mt_e *cv = sust(r->a[i], x, cond[0].x0);
                                                mt_e *res = resuelve_una(S(e_resta(cv, cond[0].v)), "C1"); mt_err[0] = 0;
                                                if (res && res->n) { sol = r->a[i]; break; }
                                            }
                                        } else if (!nc) {
                                            mt_e *l = e_lista(r->n); for (int i = 0; i < r->n; i++) l->a[i] = e_igual(e_var(y), r->a[i]);
                                            if (verifica_edo(Fe, r->a[0], y, x, 1, 1)) return l;
                                        }
                                    }
                                }
                                if (!sol) { mt_anota("solucion implicita"); return e_igual(H, S(e_suma(K, C_(1)))); }
                            }
                        }
                    }
                }
            }
        }
    } else {
        /* lineal con coeficientes constantes */
        mt_e *a[6]; int ok = 1;
        for (int k = 0; k <= ord; k++) {
            a[k] = deriva(Fe, yn[k]);
            if (mt_err[0]) { mt_err[0] = 0; ok = 0; break; }
            if (e_tiene(a[k], x)) ok = 0;
            for (int j = 0; j <= ord; j++) if (e_tiene(a[k], yn[j])) ok = 0;
        }
        if (ok && !es_cero(a[ord])) {
            mt_e *g = Fe; for (int k = 0; k <= ord; k++) g = sust(g, yn[k], e_int(0));
            g = S(e_neg(g));
            int aprox;
            mt_e *rz = raices_poli(a, ord, &aprox);
            if (!mt_err[0] && rz->n == ord) {
                /* base de soluciones */
                int usado[6] = { 0 };
                for (int i = 0; i < rz->n; i++) {
                    if (usado[i]) continue;
                    mt_e *r = rz->a[i];
                    int mult = 1;
                    for (int j = i + 1; j < rz->n; j++) if (!usado[j] && e_eq(rz->a[j], r)) { usado[j] = 1; mult++; }
                    mt_e *ci[2]; int gi;
                    mt_e *ri = S(sust(r, "i", e_var("__i")));
                    if (e_tiene(ri, "__i") && e_poli(ri, "__i", ci, &gi, 1) && gi == 1) {
                        /* compleja: alfa +- beta i; solo la de parte imaginaria positiva */
                        f64 bv; if (num_valor(ci[1], &bv) && (bv >> 63)) continue;
                        for (int j = i + 1; j < rz->n; j++) { mt_e *rj = S(sust(rz->a[j], "i", e_var("__i"))); mt_e *cj[2]; int gj; if (!usado[j] && e_poli(rj, "__i", cj, &gj, 1) && e_eq(cj[0], ci[0])) usado[j] = 1; }
                        for (int m = 0; m < mult && nb + 1 < 6; m++) {
                            mt_e *xm = e_pot(X(x), e_int(m)), *ex = e_pot(e_const(C_E), e_prod(ci[0], X(x)));
                            base[nb++] = S(e_prod(xm, e_prod(ex, e_fun(F_COS, 1, e_prod(ci[1], X(x)), 0))));
                            base[nb++] = S(e_prod(xm, e_prod(ex, e_fun(F_SIN, 1, e_prod(ci[1], X(x)), 0))));
                        }
                        continue;
                    }
                    for (int m = 0; m < mult && nb < 6; m++) base[nb++] = S(e_prod(e_pot(X(x), e_int(m)), e_pot(e_const(C_E), e_prod(r, X(x)))));
                }
                if (nb == ord) {
                    mt_e *yh = e_int(0);
                    for (int i = 0; i < nb; i++) yh = e_suma(yh, e_prod(C_(i + 1), base[i]));
                    mt_e *yp = e_int(0); int part = 1;
                    if (!es_cero(g)) {
                        part = 0;
                        if (ord == 2) {
                            mt_e *y1 = base[0], *y2 = base[1];
                            mt_e *W = mt_simplifica(S(expande(e_resta(e_prod(y1, deriva(y2, x)), e_prod(deriva(y1, x), y2)))));
                            mt_e *u1 = primitiva(S(e_div(e_neg(e_prod(y2, g)), e_prod(a[2], W))), x);
                            mt_e *u2 = u1 ? primitiva(S(e_div(e_prod(y1, g), e_prod(a[2], W))), x) : 0;
                            if (u1 && u2) { yp = limpia_particular(S(e_suma(e_prod(u1, y1), e_prod(u2, y2))), base, nb, x); part = 1; }
                        } else {
                            /* orden 1 con coeficientes constantes no llega aqui */
                        }
                        if (aprox) mt_anota("raices aproximadas");
                    }
                    if (part) sol = S(e_suma(yh, yp));
                }
            }
        }
        if (!sol && !mt_err[0]) {
            /* lineal de orden 2 con coeficientes variables: Euler x^2 y'' + b x y' + c y = 0 */
        }
    }
    mt_err[0] = 0;
    if (!sol) {
        /* numerico si hay condiciones iniciales y un punto */
        if (xeval && nc >= ord && ord <= 2) {
            mt_e *c[3]; int g;
            if (e_poli(Fe, yn[ord], c, &g, 2) && g == 1) {
                mt_e *Gm = S(e_div(e_neg(c[0]), c[1]));
                f64 x0, x1, y0[2];
                int okc = num_valor(cond[0].x0, &x0) && num_valor(xeval, &x1);
                for (int k = 0; k < ord && okc; k++) {
                    int hallada = 0;
                    for (int i = 0; i < nc; i++) if (cond[i].k == k) { f64 xv; if (num_valor(cond[i].x0, &xv) && f64_eq(xv, x0) && num_valor(cond[i].v, &y0[k])) hallada = 1; }
                    if (!hallada) okc = 0;
                }
                if (okc) {
                    mt_e *Gs[2]; const char *ns[2];
                    if (ord == 1) { Gs[0] = Gm; ns[0] = yn[0]; }
                    else { Gs[0] = e_var(yn[1]); Gs[1] = Gm; ns[0] = yn[0]; ns[1] = yn[1]; }
                    if (!rk45(Gs, ord, x, ns, x0, y0, x1)) { mt_anota("solucion numerica (Runge-Kutta 4-5 de paso variable)"); return e_igual(e_var(y), e_real(y0[0])); }
                    mt_error("la integracion numerica no converge"); return e;
                }
            }
        }
        mt_error("no encuentro una solucion simbolica (con condiciones iniciales y un punto x = valor la calculo numericamente)");
        return e;
    }
    if (!verifica_edo(Fe, sol, y, x, ord, nconst)) {
        mt_error("he encontrado una candidata pero no cumple la ecuacion; no la doy por buena");
        return e;
    }
    /* condiciones */
    if (nc) {
        mt_e *eqs[8]; const char *cv[6]; char cn[6][4];
        for (int i = 0; i < nconst; i++) { cn[i][0] = 'C'; cn[i][1] = (char)('1' + i); cn[i][2] = 0; cv[i] = cn[i]; }
        for (int i = 0; i < nc; i++) {
            mt_e *d = sol; for (int k = 0; k < cond[i].k; k++) d = deriva(d, x);
            eqs[i] = S(e_resta(sust(d, x, cond[i].x0), cond[i].v));
        }
        mt_e *vals[8]; int libres;
        int st = sistema_lineal(eqs, nc, cv, nconst, vals, &libres);
        if (st == -2) {
            /* no lineal en las constantes (p.ej. separables): una a una */
            if (nconst == 1 && nc == 1) {
                mt_e *r = resuelve_una(eqs[0], "C1");
                if (r && r->n >= 1 && r->a[0]->t != E_TXT) { vals[0] = r->a[0]; st = 0; }
            }
        }
        if (st == -1 || st == -2) { mt_err[0] = 0; mt_error("las condiciones no son compatibles con la solucion"); return e; }
        for (int i = 0; i < nconst; i++) if (st == 0 || vals[i]->t != E_VAR) sol = sust(sol, cv[i], vals[i]);
        sol = S(sol);
    }
    {
        int ok; mt_e *s2 = intenta(mt_simplifica(sol), &ok);
        if (ok) sol = s2;
    }
    if (xeval) {
        mt_e *v = S(sust(sol, x, xeval));
        int ok; mt_e *v2 = intenta(mt_simplifica(v), &ok);
        return e_igual(e_var(y), ok ? v2 : v);
    }
    return e_igual(e_var(y), sol);
}

/* ================================================================ SOMA_376_GRAFICAS: grafica(f, x, a, b)
 * Analiza la funcion en [a, b] con muestras y biseccion: cortes con los ejes, maximos y minimos (ceros de la derivada simbolica),
 * asintotas verticales (cambio de signo con |f| que crece sin limite), dominio (si no esta definida a un lado) y el limite en el
 * infinito. Los valores se escriben exactos cuando son "bonitos" (enteros, fracciones, raices de fracciones, multiplos de pi). */
char mt_graf_fun[600], mt_graf_var[16];
f64 mt_graf_x0, mt_graf_x1;
#define GR_N 720
int mt_graf_muestras(const mt_e *f, const char *x, f64 x0, f64 x1, int n, f64 *ys)
{
    if (n < 2) return -1;
    f64 h = f64_div(f64_sub(x1, x0), f64_from_i64(n - 1));
    for (int i = 0; i < n; i++) {
        f64 xi = i == n - 1 ? x1 : f64_add(x0, f64_mul(h, f64_from_i64(i)));
        f64 y = ev(f, x, xi);
        ys[i] = f64_is_finite(y) ? y : F64_NAN;
    }
    return 0;
}
static int gr_cerca(f64 a, f64 b, f64 tol) { f64 d = fabs_(f64_sub(a, b)), m = fabs_(a); if (f64_lt(m, F64_ONE)) m = F64_ONE; return f64_le(d, f64_mul(tol, m)); }
/* el valor "bonito": exacto si es entero, fraccion pequena, raiz de fraccion o multiplo racional de pi; si no, 4 decimales */
static void gr_bonito(f64 v, char *o, uint32_t cap)
{
    if (!f64_is_finite(v)) { mt_cpy(o, "?", cap); return; }
    if (f64_lt(fabs_(v), D("1e-9"))) { mt_cpy(o, "0", cap); return; }
    for (int64_t d = 1; d <= 12; d++) {
        f64 vd = f64_mul(v, f64_from_i64(d)), r = f64_round(vd);
        if (f64_lt(fabs_(r), D("1e12")) && gr_cerca(vd, r, D("1e-9"))) { mt_e *q = S(e_frac(f64_to_i64(r), d)); mt_imprime(q, o, cap); return; }
    }
    f64 t = f64_div(v, F64_PI);
    for (int64_t d = 1; d <= 12; d++) {
        f64 vd = f64_mul(t, f64_from_i64(d)), r = f64_round(vd);
        if (!f64_eq(r, 0) && f64_lt(fabs_(r), D("1e6")) && gr_cerca(vd, r, D("1e-9"))) { mt_e *q = S(e_prod(e_frac(f64_to_i64(r), d), e_const(C_PI))); mt_imprime(q, o, cap); return; }
    }
    f64 v2 = f64_mul(v, v);
    for (int64_t d = 1; d <= 12; d++) {
        f64 vd = f64_mul(v2, f64_from_i64(d)), r = f64_round(vd);
        if (f64_lt(fabs_(r), D("1e9")) && gr_cerca(vd, r, D("1e-9"))) {
            mt_e *q = S(e_div(e_pot(e_int(f64_to_i64(r) * d), e_frac(1, 2)), e_int(d)));   /* sqrt(n/d) = sqrt(n*d)/d */
            if ((v >> 63)) q = S(e_neg(q));
            mt_imprime(q, o, cap); return;
        }
    }
    /* 4 cifras decimales (sin ceros de mas) */
    f64 k = f64_round(f64_mul(v, D("10000")));
    mt_rac q = rac_de(f64_to_i64(k), 10000); int ex; char b[64]; rac_dec(q, 4, b, sizeof b, &ex);
    mt_cpy(o, "\xE2\x89\x88", cap); mt_cat(o, b, cap);
}
/* biseccion de g en [a, b] (g(a) y g(b) de signo distinto) */
static f64 gr_biseca(const mt_e *g, const char *x, f64 a, f64 b, f64 ga)
{
    for (int it = 0; it < 80; it++) {
        f64 m = f64_mul(f64_add(a, b), D("0.5"));
        if (f64_eq(m, a) || f64_eq(m, b)) break;
        f64 gm = ev(g, x, m);
        if (!f64_is_finite(gm)) { b = m; continue; }
        if (f64_eq(gm, 0)) return m;
        if ((gm >> 63) == (ga >> 63)) { a = m; ga = gm; } else b = m;
    }
    return f64_mul(f64_add(a, b), D("0.5"));
}
/* puntos notables ordenados por x (sin repetir los que caen en el mismo sitio) */
struct gr_lista { int n; f64 x[24], y[24]; };
static void gr_mete(struct gr_lista *l, f64 x, f64 y)
{
    for (int k = 0; k < l->n; k++) if (gr_cerca(l->x[k], x, D("1e-6"))) return;
    if (l->n >= 24) return;
    int k = l->n++;
    while (k > 0 && f64_lt(x, l->x[k - 1])) { l->x[k] = l->x[k - 1]; l->y[k] = l->y[k - 1]; k--; }
    l->x[k] = x; l->y[k] = y;
}
/* "x = -2, x = 0 y x = 2" (xs) o "(0, -4) y (2, 1)" (puntos); como mucho 8 y "y N mas" */
static void gr_junta(const struct gr_lista *l, const char *var, int puntos, char *o, uint32_t cap)
{
    int m = l->n < 8 ? l->n : 8;
    for (int i = 0; i < m; i++) {
        if (i) mt_cat(o, i == m - 1 && l->n == m ? " y " : ", ", cap);
        char a[64], b[64]; gr_bonito(l->x[i], a, sizeof a);
        if (puntos) { gr_bonito(l->y[i], b, sizeof b); mt_cat(o, "(", cap); mt_cat(o, a, cap); mt_cat(o, ", ", cap); mt_cat(o, b, cap); mt_cat(o, ")", cap); }
        else { mt_cat(o, var, cap); mt_cat(o, " = ", cap); mt_cat(o, a, cap); }
    }
    if (l->n > m) {
        char b[16]; int k = 0, v = l->n - m; char r[12]; do { r[k++] = (char)('0' + v % 10); v /= 10; } while (v); int j = 0; while (k) b[j++] = r[--k]; b[j] = 0;
        mt_cat(o, " y ", cap); mt_cat(o, b, cap); mt_cat(o, " m\xC3\xA1s", cap);
    }
}
/* en el borde del dominio c: 1 = la funcion llega al eje (sqrt(x) en 0), 2 = asintota vertical (ln(x) en 0), 0 nada. lado = 1 si sigue a la derecha */
static int gr_borde(const mt_e *f, const char *x, f64 c, int lado, f64 esc)
{
    f64 d1 = lado > 0 ? D("1e-6") : D("-1e-6"), d2 = lado > 0 ? D("1e-12") : D("-1e-12");
    f64 v1 = ev(f, x, f64_add(c, d1)), v2 = ev(f, x, f64_add(c, d2));
    if (!f64_is_finite(v1) || !f64_is_finite(v2)) return 0;
    if (f64_lt(fabs_(v2), f64_mul(esc, D("1e-5"))) && f64_lt(fabs_(v2), fabs_(v1))) return 1;
    if (f64_lt(f64_add(fabs_(v1), f64_mul(esc, D("0.5"))), fabs_(v2))) return 2;
    return 0;
}
/* busca el minimo (signo 1) o el maximo (signo -1) de |f| en [lo, hi] por seccion ternaria */
static f64 gr_extremo_abs(const mt_e *f, const char *x, f64 lo, f64 hi, int signo)
{
    for (int it = 0; it < 90; it++) {
        f64 t = f64_div(f64_sub(hi, lo), D("3")), m1 = f64_add(lo, t), m2 = f64_sub(hi, t);
        f64 a1 = fabs_(ev(f, x, m1)), a2 = fabs_(ev(f, x, m2));
        if (!f64_is_finite(a1)) { if (signo < 0) { hi = m2; continue; } break; }
        if (!f64_is_finite(a2)) { if (signo < 0) { lo = m1; continue; } break; }
        int menor = f64_lt(a1, a2);
        if ((signo > 0) == menor) hi = m2; else lo = m1;
    }
    return f64_mul(f64_add(lo, hi), D("0.5"));
}
/* la frase del analisis de una funcion */
static void gr_analiza(const mt_e *f, const char *x, f64 a, f64 b, char *o, uint32_t cap)
{
    f64 *ys = (f64 *)mt_mem(GR_N * sizeof(f64)), *ds = (f64 *)mt_mem(GR_N * sizeof(f64));
    if (!ys || !ds) return;
    mt_graf_muestras(f, x, a, b, GR_N, ys);
    mt_e *df = S(deriva(f, x));
    int hay_d = !mt_err[0]; if (!hay_d) mt_err[0] = 0;
    if (hay_d) mt_graf_muestras(df, x, a, b, GR_N, ds);
    f64 h = f64_div(f64_sub(b, a), F(GR_N - 1));
    #define XI(i) ((i) == GR_N - 1 ? b : f64_add(a, f64_mul(h, F(i))))
    /* escala: el mayor |f| de las muestras (para decidir que es "cero" y que es una asintota) */
    f64 esc = F64_ONE; int finitos = 0;
    for (int i = 0; i < GR_N; i++) if (f64_is_finite(ys[i])) { finitos++; f64 m = fabs_(ys[i]); if (f64_lt(esc, m) && f64_lt(m, D("1e12"))) esc = m; }
    if (!finitos) { mt_cat(o, "no est\xC3\xA1 definida en ese intervalo", cap); return; }
    static struct gr_lista ceros, maxs, mins, asin;
    ceros.n = maxs.n = mins.n = asin.n = 0;
    /* 1) cambios de signo: ceros o saltos (asintotas) */
    for (int i = 0; i + 1 < GR_N; i++) {
        f64 y0 = ys[i], y1 = ys[i + 1];
        if (!f64_is_finite(y0) || !f64_is_finite(y1)) continue;
        if (f64_eq(y0, 0)) { gr_mete(&ceros, XI(i), 0); continue; }
        if ((y0 >> 63) == (y1 >> 63) || f64_eq(y1, 0)) continue;
        f64 r = gr_biseca(f, x, XI(i), XI(i + 1), y0), fr = ev(f, x, r);
        if (f64_is_finite(fr) && !f64_lt(f64_mul(esc, D("1e-6")), fabs_(fr))) { gr_mete(&ceros, r, 0); continue; }
        f64 e1 = fabs_(ev(f, x, f64_sub(r, f64_mul(h, D("1e-3"))))), e2 = fabs_(ev(f, x, f64_add(r, f64_mul(h, D("1e-3")))));
        if ((!f64_is_finite(e1) || f64_lt(fabs_(y0), e1)) && (!f64_is_finite(e2) || f64_lt(fabs_(y1), e2))) gr_mete(&asin, r, 0);
    }
    /* 2) minimos locales de |f| que tocan el eje sin cruzarlo (x^2, |x|) y maximos de |f| que se disparan (1/x^2) */
    for (int i = 1; i + 1 < GR_N; i++) {
        f64 y0 = ys[i - 1], y1 = ys[i], y2 = ys[i + 1];
        if (!f64_is_finite(y0) || !f64_is_finite(y1) || !f64_is_finite(y2) || (y0 >> 63) != (y2 >> 63)) continue;
        f64 a0 = fabs_(y0), a1 = fabs_(y1), a2 = fabs_(y2);
        if (f64_le(a1, a0) && f64_le(a1, a2) && !f64_lt(f64_mul(esc, D("1e-2")), a1)) {
            f64 r = gr_extremo_abs(f, x, XI(i - 1), XI(i + 1), 1), fr = ev(f, x, r);
            if (f64_is_finite(fr) && !f64_lt(f64_mul(esc, D("1e-9")), fabs_(fr))) gr_mete(&ceros, r, 0);
        }
        if (f64_le(a0, a1) && f64_le(a2, a1) && f64_lt(a0, a1)) {
            f64 r = gr_extremo_abs(f, x, XI(i - 1), XI(i + 1), -1), fr = ev(f, x, r);
            if (!f64_is_finite(fr) || f64_lt(f64_mul(a1, D("1e6")), fabs_(fr))) gr_mete(&asin, r, 0);
        }
    }
    /* 3) maximos y minimos: la derivada cambia de signo y la funcion es continua ahi */
    if (hay_d) {
        for (int i = 0; i + 1 < GR_N; i++) {
            f64 d0 = ds[i], d1 = ds[i + 1];
            if (!f64_is_finite(d0) || !f64_is_finite(d1) || !f64_is_finite(ys[i]) || !f64_is_finite(ys[i + 1])) continue;
            int s0 = (int)(d0 >> 63), s1 = (int)(d1 >> 63);
            if (f64_eq(d0, 0) && i > 0 && f64_is_finite(ds[i - 1])) s0 = (int)(ds[i - 1] >> 63);
            if (f64_eq(d1, 0) || s0 == s1) continue;
            f64 r = f64_eq(d0, 0) ? XI(i) : gr_biseca(df, x, XI(i), XI(i + 1), d0), fr = ev(f, x, r);
            if (!f64_is_finite(fr)) continue;
            f64 m = fabs_(ys[i]); if (f64_lt(m, fabs_(ys[i + 1]))) m = fabs_(ys[i + 1]);
            if (f64_lt(f64_add(f64_mul(m, D("1.5")), f64_mul(esc, D("1e-3"))), fabs_(fr))) continue;   /* un polo, no un extremo */
            if (f64_lt(fabs_(fr), f64_mul(esc, D("1e-9")))) fr = 0;
            gr_mete(s0 ? &mins : &maxs, r, fr);
        }
    }
    /* 4) dominio: no definida a un lado (el borde puede ser un cero o una asintota) */
    int izq = -1, der = -1; f64 cizq = 0, cder = 0;
    {
        int i0 = 0; while (i0 < GR_N && !f64_is_finite(ys[i0])) i0++;
        int i1 = GR_N - 1; while (i1 >= 0 && !f64_is_finite(ys[i1])) i1--;
        if (i0 > 2 && i0 < GR_N) {
            f64 lo = XI(i0 - 1), hi = XI(i0);
            for (int it = 0; it < 60; it++) { f64 m = f64_mul(f64_add(lo, hi), D("0.5")); if (f64_is_finite(ev(f, x, m))) hi = m; else lo = m; }
            cizq = f64_lt(fabs_(hi), D("1e-9")) ? 0 : hi; izq = gr_borde(f, x, hi, 1, esc);
            if (izq == 1) gr_mete(&ceros, cizq, 0); else if (izq == 2) gr_mete(&asin, cizq, 0);
        }
        if (i1 < GR_N - 3 && i1 >= 0) {
            f64 lo = XI(i1), hi = XI(i1 + 1);
            for (int it = 0; it < 60; it++) { f64 m = f64_mul(f64_add(lo, hi), D("0.5")); if (f64_is_finite(ev(f, x, m))) lo = m; else hi = m; }
            cder = f64_lt(fabs_(lo), D("1e-9")) ? 0 : lo; der = gr_borde(f, x, lo, -1, esc);
            if (der == 1) gr_mete(&ceros, cder, 0); else if (der == 2) gr_mete(&asin, cder, 0);
        }
    }
    /* un cero no es tambien una asintota */
    for (int k = 0; k < asin.n; k++) for (int j = 0; j < ceros.n; j++) if (gr_cerca(asin.x[k], ceros.x[j], D("1e-6"))) { for (int q = j + 1; q < ceros.n; q++) { ceros.x[q - 1] = ceros.x[q]; ceros.y[q - 1] = ceros.y[q]; } ceros.n--; j--; }
    int frases = 0;
    char *t = (char *)mt_mem(900); if (!t) return;
    #define FRASE() do { if (frases++) mt_cat(o, "; ", cap); mt_cat(o, t, cap); } while (0)
    if (ceros.n) { mt_cpy(t, "corta el eje X en ", 900); gr_junta(&ceros, x, 0, t + mt_slen(t), 900 - mt_slen(t)); FRASE(); }
    else { mt_cpy(t, "no corta el eje X en ese intervalo", 900); FRASE(); }
    if (f64_le(a, F64_ZERO) && f64_le(F64_ZERO, b)) {
        f64 y0 = ev(f, x, 0);
        if (f64_is_finite(y0)) { char v[64]; gr_bonito(y0, v, sizeof v); mt_cpy(t, "corta el eje Y en y = ", 900); mt_cat(t, v, 900); FRASE(); }
    }
    if (maxs.n) { mt_cpy(t, maxs.n == 1 ? "m\xC3\xA1ximo en " : "m\xC3\xA1ximos en ", 900); gr_junta(&maxs, x, 1, t + mt_slen(t), 900 - mt_slen(t)); FRASE(); }
    if (mins.n) { mt_cpy(t, mins.n == 1 ? "m\xC3\xADnimo en " : "m\xC3\xADnimos en ", 900); gr_junta(&mins, x, 1, t + mt_slen(t), 900 - mt_slen(t)); FRASE(); }
    if (asin.n) { mt_cpy(t, asin.n == 1 ? "as\xC3\xADntota vertical en " : "as\xC3\xADntotas verticales en ", 900); gr_junta(&asin, x, 0, t + mt_slen(t), 900 - mt_slen(t)); FRASE(); }
    if (izq >= 0 || der >= 0) {
        char v1[64], v2[64]; gr_bonito(cizq, v1, sizeof v1); gr_bonito(cder, v2, sizeof v2);
        mt_cpy(t, "solo est\xC3\xA1 definida ", 900);
        if (izq >= 0 && der >= 0) { mt_cat(t, "entre ", 900); mt_cat(t, x, 900); mt_cat(t, " = ", 900); mt_cat(t, v1, 900); mt_cat(t, " y ", 900); mt_cat(t, x, 900); mt_cat(t, " = ", 900); mt_cat(t, v2, 900); }
        else { mt_cat(t, "para ", 900); mt_cat(t, x, 900); mt_cat(t, izq >= 0 ? (izq == 2 ? " > " : " \xE2\x89\xA5 ") : (der == 2 ? " < " : " \xE2\x89\xA4 "), 900); mt_cat(t, izq >= 0 ? v1 : v2, 900); }
        FRASE();
    }
    /* 5) el limite en el infinito (asintota horizontal) */
    for (int lado = 0; lado < 2; lado++) {
        f64 u1 = lado ? D("-1e7") : D("1e7"), u2 = lado ? D("-1e8") : D("1e8");
        f64 v1 = ev(f, x, u1), v2 = ev(f, x, u2);
        if (f64_is_finite(v1) && f64_is_finite(v2) && f64_lt(fabs_(f64_sub(v1, v2)), f64_mul(D("1e-5"), f64_add(F64_ONE, fabs_(v2)))) && f64_lt(fabs_(v2), D("1e6"))) {
            char v[64]; gr_bonito(v2, v, sizeof v);
            mt_cpy(t, "tiende a ", 900); mt_cat(t, v, 900); mt_cat(t, " cuando ", 900); mt_cat(t, x, 900);
            mt_cat(t, lado ? " \xE2\x86\x92 -\xE2\x88\x9E" : " \xE2\x86\x92 +\xE2\x88\x9E", 900);
            FRASE();
        }
    }
    #undef FRASE
    #undef XI
}
static int gr_num(mt_e *e, f64 *v) { mt_e *s = S(e); if (mt_err[0]) return 0; f64 r = ev(s, 0, 0); if (!f64_is_finite(r)) return 0; *v = r; return 1; }
mt_e *mt_grafica(mt_e *e)
{
    if (e->n < 1) { mt_error("grafica(f(x)) o grafica(f(x), x, a, b)"); return e; }
    mt_e *fs = e->a[0];
    mt_e *lista[4]; int nf = 0;
    if (fs->t == E_LISTA && !e_es_matriz(fs, 0, 0)) { for (int i = 0; i < fs->n && nf < 4; i++) lista[nf++] = fs->a[i]; }
    else lista[nf++] = fs;
    /* "y = x^2" o "f(x) = x^2": se dibuja el lado derecho */
    for (int i = 0; i < nf; i++) if (lista[i]->t == E_IGUAL && lista[i]->n == 2 && !e_tiene(lista[i]->a[1], "y") && (lista[i]->a[0]->t == E_VAR || lista[i]->a[0]->t == E_FUN)) lista[i] = lista[i]->a[1];
    const char *x = 0; int ia = 1;
    if (e->n >= 2 && e->a[1]->t == E_VAR) { x = e->a[1]->s; ia = 2; }
    f64 a = D("-10"), b = D("10");
    if (e->n > ia) {
        if (e->n < ia + 2) { mt_error("el intervalo es grafica(f, x, desde, hasta)"); return e; }
        if (!gr_num(e->a[ia], &a) || !gr_num(e->a[ia + 1], &b)) { mt_error("los extremos del intervalo deben ser numeros"); return e; }
        if (!f64_lt(a, b)) { mt_error("el intervalo debe ir de menor a mayor"); return e; }
    }
    if (!nf) { mt_error("grafica([f, g]): la lista esta vacia"); return e; }
    mt_e *simps[4] = { 0, 0, 0, 0 };
    for (int i = 0; i < nf; i++) { simps[i] = S(lista[i]); if (mt_err[0]) return e; }
    if (!x) { mt_e *t = nf > 1 ? e_suma(simps[0], simps[1]) : simps[0]; x = var_principal(t, "x"); }
    { const char *vs[4]; int nv = 0; for (int i = 0; i < nf; i++) { nv = 0; e_vars(simps[i], vs, &nv, 4); for (int k = 0; k < nv; k++) if (scmp(vs[k], x)) { char m[120]; mt_cpy(m, "la funcion tiene otra letra ademas de ", sizeof m); mt_cat(m, x, sizeof m); mt_cat(m, ": ", sizeof m); mt_cat(m, vs[k], sizeof m); mt_error(m); return e; } } }
    mt_graf_fun[0] = 0;
    for (int i = 0; i < nf; i++) { char b2[300]; mt_imprime(simps[i], b2, sizeof b2); if (i) mt_cat(mt_graf_fun, "; ", sizeof mt_graf_fun); mt_cat(mt_graf_fun, b2, sizeof mt_graf_fun); }
    mt_cpy(mt_graf_var, x, sizeof mt_graf_var);
    mt_graf_x0 = a; mt_graf_x1 = b;
    /* el texto: por cada funcion, "y = f: analisis" */
    char *o = (char *)mt_mem(2400); if (!o) return e; o[0] = 0;
    char ia_t[48], ib_t[48]; gr_bonito(a, ia_t, sizeof ia_t); gr_bonito(b, ib_t, sizeof ib_t);
    for (int i = 0; i < nf; i++) {
        char b2[300]; mt_imprime(simps[i], b2, sizeof b2);
        if (i) mt_cat(o, ".\n", 2400);
        mt_cat(o, "y = ", 2400); mt_cat(o, b2, 2400);
        if (!i) { mt_cat(o, " en [", 2400); mt_cat(o, ia_t, 2400); mt_cat(o, ", ", 2400); mt_cat(o, ib_t, 2400); mt_cat(o, "]", 2400); }
        mt_cat(o, ": ", 2400);
        uint32_t L = mt_slen(o);
        gr_analiza(simps[i], x, a, b, o + L, 2400 - L);
        if (mt_err[0]) return e;
    }
    mt_cat(o, ".", 2400);
    return e_txt(o);
}
