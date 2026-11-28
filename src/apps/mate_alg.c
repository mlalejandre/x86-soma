/* SOMA_373_MATEMATICO: algebra: polinomios y raices, ecuaciones y sistemas, matrices, teoria de numeros y las ordenes. */
#include "mate_expr.h"

static int scmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
static f64 fabs_(f64 x) { return x & ~(1ULL << 63); }
static f64 D(const char *s) { return f64_parse(s, 0); }
#define L2(a, b) ((mt_e *[]){ (a), (b) })

/* simplifica capturando el error (para intentos) */
mt_e *intenta(mt_e *e, int *ok)
{
    char viejo[300]; mt_cpy(viejo, mt_err, sizeof viejo); mt_err[0] = 0;
    mt_e *r = simp(e);
    *ok = !mt_err[0];
    mt_cpy(mt_err, viejo, sizeof mt_err);
    return r;
}
int num_valor(const mt_e *e, f64 *v)
{
    if (!e_es_cte(e) || e_tiene(e, "i")) return 0;
    *v = ev(e, 0, 0);
    return f64_is_finite(*v);
}
int es_finito_num(const mt_e *e) { return e->t == E_NUM || (e->t == E_REAL && f64_is_finite(e->r)); }
const char *var_principal(const mt_e *e, const char *pref)
{
    const char *v[24]; int n = 0;
    e_vars(e, v, &n, 24);
    /* sin las primas de las edo */
    int k = 0; for (int i = 0; i < n; i++) { const char *s = v[i]; int pr = 0; while (*s) { if (*s == '\'') pr = 1; s++; } if (!pr) v[k++] = v[i]; }
    n = k;
    if (pref) for (int i = 0; i < n; i++) if (!scmp(v[i], pref)) return pref;
    if (n == 1) return v[0];
    static const char *const PREF[] = { "x", "t", "y", "z", "n", "k" };
    for (int j = 0; j < 6; j++) for (int i = 0; i < n; i++) if (!scmp(v[i], PREF[j])) return v[i];
    if (n) return v[0];
    return pref ? pref : "x";
}
static mt_e *S(mt_e *e) { return simp(e); }
static mt_e *resta2(mt_e *a, mt_e *b) { return S(e_resta(a, b)); }
static mt_e *mul2(mt_e *a, mt_e *b) { return S(e_prod(a, b)); }
static mt_e *div2(mt_e *a, mt_e *b) { return S(e_div(a, b)); }
static int es_cero(const mt_e *e) { return (e->t == E_NUM && rac_es_cero(e->q)) || (e->t == E_REAL && f64_eq(e->r, 0)); }

/* ---------------------------------------------------------------- complejos y raices numericas */
static cx cx_mk(f64 a, f64 b) { cx z; z.re = a; z.im = b; return z; }
static cx cx_add(cx a, cx b) { return cx_mk(f64_add(a.re, b.re), f64_add(a.im, b.im)); }
static cx cx_sub(cx a, cx b) { return cx_mk(f64_sub(a.re, b.re), f64_sub(a.im, b.im)); }
static cx cx_mul(cx a, cx b) { return cx_mk(f64_sub(f64_mul(a.re, b.re), f64_mul(a.im, b.im)), f64_add(f64_mul(a.re, b.im), f64_mul(a.im, b.re))); }
static cx cx_div(cx a, cx b)
{
    f64 d = f64_add(f64_mul(b.re, b.re), f64_mul(b.im, b.im));
    return cx_mk(f64_div(f64_add(f64_mul(a.re, b.re), f64_mul(a.im, b.im)), d), f64_div(f64_sub(f64_mul(a.im, b.re), f64_mul(a.re, b.im)), d));
}
static f64 cx_abs(cx a) { return f64_sqrt(f64_add(f64_mul(a.re, a.re), f64_mul(a.im, a.im))); }
static cx horner(const f64 *a, int g, cx z) { cx p = cx_mk(a[g], 0); for (int k = g - 1; k >= 0; k--) p = cx_add(cx_mul(p, z), cx_mk(a[k], 0)); return p; }
/* Durand-Kerner y pulido con Newton; a[0..g], a[g] != 0 */
int dk(const f64 *a0, int g, cx *z)
{
    if (g < 1 || g > 80) return -1;
    f64 a[81];
    for (int k = 0; k <= g; k++) a[k] = f64_div(a0[k], a0[g]);
    f64 R = F(1);
    for (int k = 0; k < g; k++) { f64 v = fabs_(a[k]); if (f64_lt(R, f64_add(v, F(1)))) R = f64_add(v, F(1)); }
    if (f64_lt(F(1000000), R)) R = F(1000000);
    for (int k = 0; k < g; k++) {
        f64 ang = f64_add(f64_div(f64_mul(F(2 * k), F64_PI), F(g)), D("0.4"));
        z[k] = cx_mk(f64_mul(R, f64_mul(D("0.9"), f64_cos(ang))), f64_mul(R, f64_mul(D("0.9"), f64_sin(ang))));
    }
    for (int it = 0; it < 3000; it++) {
        mt_tic();
        f64 cambio = 0;
        for (int k = 0; k < g; k++) {
            cx num = horner(a, g, z[k]), den = cx_mk(F(1), 0);
            for (int j = 0; j < g; j++) if (j != k) den = cx_mul(den, cx_sub(z[k], z[j]));
            if (f64_eq(cx_abs(den), 0)) den = cx_mk(D("1e-30"), 0);
            cx d = cx_div(num, den);
            z[k] = cx_sub(z[k], d);
            f64 rel = f64_div(cx_abs(d), f64_add(F(1), cx_abs(z[k])));
            if (f64_lt(cambio, rel)) cambio = rel;
        }
        if (f64_lt(cambio, D("1e-17"))) break;
    }
    /* Newton sobre el polinomio original */
    f64 da[81]; for (int k = 1; k <= g; k++) da[k - 1] = f64_mul(a[k], F(k));
    for (int k = 0; k < g; k++) for (int it = 0; it < 4; it++) {
        cx p = horner(a, g, z[k]), dp = horner(da, g - 1, z[k]);
        if (f64_eq(cx_abs(dp), 0)) break;
        cx nz = cx_sub(z[k], cx_div(p, dp));
        if (!f64_is_finite(nz.re) || !f64_is_finite(nz.im)) break;
        if (f64_lt(cx_abs(horner(a, g, z[k])), cx_abs(horner(a, g, nz)))) break;
        z[k] = nz;
    }
    return 0;
}

/* ---------------------------------------------------------------- polinomios de coeficientes racionales */
pq *pq_nuevo(void) { pq *p = (pq *)mt_mem(sizeof(pq)); for (int i = 0; i <= PG; i++) p->c[i] = rac_de(0, 1); p->g = 0; return p; }
static void pq_norm(pq *p) { while (p->g > 0 && rac_es_cero(p->c[p->g])) p->g--; }
int pq_de(mt_e **c, int g, pq *p)
{
    if (g > PG) return 0;
    for (int k = 0; k <= g; k++) { if (c[k]->t != E_NUM) return 0; p->c[k] = c[k]->q; }
    p->g = g; pq_norm(p);
    return 1;
}
mt_rac pq_val(const pq *p, mt_rac x) { mt_rac r = p->c[p->g]; for (int k = p->g - 1; k >= 0; k--) r = rac_suma(rac_mul(r, x), p->c[k]); return r; }
void pq_divlin(pq *p, mt_rac r)
{
    /* p / (x - r), se supone exacto */
    mt_rac b = p->c[p->g];
    for (int k = p->g - 1; k >= 0; k--) { mt_rac t = p->c[k]; p->c[k] = b; b = rac_suma(t, rac_mul(b, r)); }
    p->c[p->g] = rac_de(0, 1); p->g--;
    if (p->g < 0) p->g = 0;
}
mt_e *pq_a_e(const pq *p, const char *x)
{
    mt_e **c = (mt_e **)mt_mem((uint32_t)(p->g + 1) * sizeof(mt_e *));
    for (int k = 0; k <= p->g; k++) c[k] = e_num(p->c[k]);
    return e_de_poli(c, p->g, x);
}
void pq_divmod(const pq *a, const pq *b, pq *q, pq *r)
{
    *r = *a; for (int i = 0; i <= PG; i++) q->c[i] = rac_de(0, 1); q->g = 0;
    pq_norm(r);
    if (b->g == 0 && rac_es_cero(b->c[0])) return;
    while (r->g >= b->g && !(r->g == 0 && rac_es_cero(r->c[0]))) {
        mt_rac f; rac_div(r->c[r->g], b->c[b->g], &f);
        int s = r->g - b->g;
        q->c[s] = f; if (s > q->g) q->g = s;
        for (int k = 0; k <= b->g; k++) r->c[k + s] = rac_resta(r->c[k + s], rac_mul(f, b->c[k]));
        r->c[r->g] = rac_de(0, 1);
        if (r->g == 0) break;
        r->g--; pq_norm(r);
        if (mt_sin_memoria) return;
    }
}
static int pq_cero(const pq *p) { return p->g == 0 && rac_es_cero(p->c[0]); }
static pq *pq_mcd(const pq *a0, const pq *b0)
{
    pq *a = pq_nuevo(), *b = pq_nuevo(), *q = pq_nuevo(), *r = pq_nuevo();
    *a = *a0; *b = *b0;
    for (int it = 0; it < 200 && !pq_cero(b); it++) { pq_divmod(a, b, q, r); *a = *b; *b = *r; }
    /* monico */
    mt_rac l = a->c[a->g];
    if (!rac_es_cero(l)) for (int k = 0; k <= a->g; k++) rac_div(a->c[k], l, &a->c[k]);
    return a;
}
/* raices racionales con multiplicidad (las saca de p) */
int pq_raices_rac(pq *p, mt_rac *rz, int max)
{
    int n = 0;
    while (p->g >= 1 && rac_es_cero(p->c[0]) && n < max) {          /* x = 0 */
        for (int k = 0; k < p->g; k++) p->c[k] = p->c[k + 1];
        p->c[p->g] = rac_de(0, 1); p->g--;
        rz[n++] = rac_de(0, 1);
    }
    /* denominadores candidatos: divisores del primer coeficiente entero */
    for (int vuelta = 0; vuelta < PG && p->g >= 1 && n < max; vuelta++) {
        mt_ent mcm = ent_de(1);
        for (int k = 0; k <= p->g; k++) { mt_ent d = p->c[k].d, g = ent_mcd(mcm, d), q, r; ent_divmod(ent_mul(mcm, d), g, &q, &r); mcm = q; }
        mt_rac lead = rac_mul(p->c[p->g], rac_ent(mcm));
        int64_t L; int dens[200], nd = 0;
        if (ent_a_i64(ent_abs(lead.n), &L) && L > 0 && L < 1000000000000LL) {
            for (int64_t d = 1; d * d <= L && nd < 190; d++) if (L % d == 0) { dens[nd++] = (int)(d < 2000000000 ? d : 1); if (d != L / d && L / d < 2000000000) dens[nd++] = (int)(L / d); }
        } else { for (int d = 1; d <= 60; d++) dens[nd++] = d; }
        f64 *a = (f64 *)mt_mem((PG + 1) * sizeof(f64)); for (int k = 0; k <= p->g; k++) a[k] = rac_a_f64(p->c[k]);
        cx *z = (cx *)mt_mem(PG * sizeof(cx));
        if (dk(a, p->g, z)) break;
        int hallada = 0;
        for (int k = 0; k < p->g && !hallada; k++) {
            if (f64_lt(f64_mul(D("1e-6"), f64_add(F(1), fabs_(z[k].re))), fabs_(z[k].im))) continue;
            for (int j = 0; j < nd && !hallada; j++) {
                f64 num = f64_round(f64_mul(z[k].re, F(dens[j])));
                if (!f64_is_finite(num) || f64_lt(D("1e15"), fabs_(num))) continue;
                mt_rac r = rac_de(f64_to_i64(num), dens[j]);
                if (rac_es_cero(pq_val(p, r))) { pq_divlin(p, r); rz[n++] = r; hallada = 1; }
            }
        }
        if (!hallada) break;
    }
    return n;
}

/* raiz de un polinomio de grado 2: a x^2 + b x + c */
static int cuadratica(mt_e *a, mt_e *b, mt_e *c, mt_e **r)
{
    mt_e *disc = S(e_resta(e_pot(b, e_int(2)), e_prod(e_int(4), e_prod(a, c))));
    if (es_cero(disc)) { r[0] = S(e_div(e_neg(b), e_prod(e_int(2), a))); r[1] = r[0]; return 2; }
    mt_e *sq = S(e_pot(disc, e_frac(1, 2)));
    mt_e *x1 = S(e_div(e_resta(e_neg(b), sq), e_prod(e_int(2), a)));
    mt_e *x2 = S(e_div(e_suma(e_neg(b), sq), e_prod(e_int(2), a)));
    f64 v1, v2;
    if (num_valor(x1, &v1) && num_valor(x2, &v2) && f64_lt(v2, v1)) { mt_e *t = x1; x1 = x2; x2 = t; }
    r[0] = x1; r[1] = x2;
    return 2;
}
static int cmp_raiz(mt_e *a, mt_e *b)
{
    f64 va, vb; int ra = num_valor(a, &va), rb = num_valor(b, &vb);
    if (ra && rb) return f64_lt(va, vb) ? -1 : f64_lt(vb, va) ? 1 : 0;
    if (ra != rb) return ra ? -1 : 1;
    return 0;
}
static mt_e *complejo(cx z)
{
    f64 tol = f64_mul(D("1e-12"), f64_add(F(1), cx_abs(z)));
    if (f64_lt(fabs_(z.im), tol)) return e_real(z.re);
    mt_e *im = e_prod(e_real(z.im), e_const(C_I));
    if (f64_lt(fabs_(z.re), tol)) return S(im);
    return S(e_suma(e_real(z.re), im));
}
/* raices (con multiplicidad), ordenadas: reales primero */
mt_e *raices_poli(mt_e **c, int g, int *aprox)
{
    mt_e **r = (mt_e **)mt_mem((uint32_t)(g + 4) * sizeof(mt_e *)); int n = 0;
    if (aprox) *aprox = 0;
    pq *p = pq_nuevo();
    if (pq_de(c, g, p)) {
        mt_rac *rz = (mt_rac *)mt_mem(PG * sizeof(mt_rac)); int nr = pq_raices_rac(p, rz, PG);
        for (int i = 0; i < nr; i++) r[n++] = e_num(rz[i]);
        int d = p->g;
        if (d == 1) { mt_rac v; rac_div(rac_neg(p->c[0]), p->c[1], &v); r[n++] = e_num(v); }
        else if (d == 2) n += cuadratica(e_num(p->c[2]), e_num(p->c[1]), e_num(p->c[0]), r + n);
        else if (d == 4 && rac_es_cero(p->c[1]) && rac_es_cero(p->c[3])) {
            mt_e *y[2]; cuadratica(e_num(p->c[4]), e_num(p->c[2]), e_num(p->c[0]), y);
            for (int j = 0; j < 2; j++) { mt_e *s = S(e_pot(y[j], e_frac(1, 2))); r[n++] = S(e_neg(s)); r[n++] = s; }
        } else if (d >= 3) {
            f64 *a = (f64 *)mt_mem((PG + 1) * sizeof(f64)); for (int k = 0; k <= d; k++) a[k] = rac_a_f64(p->c[k]);
            cx *z = (cx *)mt_mem(PG * sizeof(cx));
            if (!dk(a, d, z)) { for (int k = 0; k < d; k++) r[n++] = complejo(z[k]); if (aprox) *aprox = 1; }
        }
    } else {
        /* coeficientes con letras */
        if (g == 1) r[n++] = S(e_div(e_neg(c[0]), c[1]));
        else if (g == 2) n += cuadratica(c[2], c[1], c[0], r + n);
        else if (g == 4 && es_cero(c[1]) && es_cero(c[3])) {
            mt_e *y[2]; cuadratica(c[4], c[2], c[0], y);
            for (int j = 0; j < 2; j++) { mt_e *s = S(e_pot(y[j], e_frac(1, 2))); r[n++] = S(e_neg(s)); r[n++] = s; }
        } else {
            /* si los coeficientes son constantes, numerico */
            f64 *a = (f64 *)mt_mem((PG + 1) * sizeof(f64)); int ok = g <= PG;
            for (int k = 0; k <= g && ok; k++) if (!num_valor(c[k], &a[k])) ok = 0;
            if (!ok) { mt_error("no se resolver ese polinomio con coeficientes simbolicos"); return e_lista(0); }
            cx *z = (cx *)mt_mem(PG * sizeof(cx));
            if (!dk(a, g, z)) { for (int k = 0; k < g; k++) r[n++] = complejo(z[k]); if (aprox) *aprox = 1; }
        }
    }
    /* reales ordenadas, luego complejas */
    for (int i = 1; i < n; i++) { mt_e *x = r[i]; int j = i; while (j > 0 && cmp_raiz(r[j - 1], x) > 0) { r[j] = r[j - 1]; j--; } r[j] = x; }
    mt_e *l = e_lista(n);
    for (int i = 0; i < n; i++) l->a[i] = r[i];
    return l;
}

/* ---------------------------------------------------------------- denominadores */
static int den_factor(mt_e *f, const char *x, mt_e **base, int64_t *ex)
{
    int64_t n;
    if (f->t == E_POT && e_es_int(f->a[1], &n) && n < 0 && e_tiene(f->a[0], x)) { *base = f->a[0]; *ex = -n; return 1; }
    return 0;
}
mt_e *mt_junta(mt_e *f, const char *x, mt_e **den)
{
    f = S(f);
    int nt = f->t == E_SUMA ? f->n : 1;
    mt_e *bases[64]; int64_t exps[64]; int nb = 0;
    for (int i = 0; i < nt; i++) {
        mt_e *t = f->t == E_SUMA ? f->a[i] : f;
        int nf = t->t == E_PROD ? t->n : 1;
        for (int j = 0; j < nf; j++) {
            mt_e *g = t->t == E_PROD ? t->a[j] : t, *b; int64_t ex;
            if (!den_factor(g, x, &b, &ex)) continue;
            int k; for (k = 0; k < nb; k++) if (e_eq(bases[k], b)) break;
            if (k < nb) { if (ex > exps[k]) exps[k] = ex; }
            else if (nb < 64) { bases[nb] = b; exps[nb] = ex; nb++; }
        }
    }
    mt_e *L = e_int(1);
    for (int k = 0; k < nb; k++) L = mul2(L, e_pot(bases[k], e_int(exps[k])));
    if (den) *den = L;
    if (!nb) return f;
    mt_e **t = (mt_e **)mt_mem((uint32_t)nt * sizeof(mt_e *));
    for (int i = 0; i < nt; i++) t[i] = expande(e_prod(f->t == E_SUMA ? f->a[i] : f, L));
    mt_e *s = e_nary(E_SUMA, nt); for (int i = 0; i < nt; i++) s->a[i] = t[i];
    return expande(s);
}

/* ---------------------------------------------------------------- ecuaciones */
mt_e *sust_sub(mt_e *e, const mt_e *sub, mt_e *v)
{
    if (e_eq(e, sub)) return v;
    if (!e->n) return e;
    mt_e *r = e_copia(e);
    for (int i = 0; i < e->n; i++) r->a[i] = sust_sub(e->a[i], sub, v);
    return r;
}
static mt_e *busca_radical(mt_e *e, const char *x)
{
    if (e->t == E_POT && e->a[1]->t == E_NUM && !rac_es_ent(e->a[1]->q) && e_tiene(e->a[0], x)) return e;
    for (int i = 0; i < e->n; i++) { mt_e *r = busca_radical(e->a[i], x); if (r) return r; }
    return 0;
}
/* |f(v)| pequeno respecto al tamano de sus terminos */
static int verifica(mt_e *f, const char *x, mt_e *v)
{
    f64 xv;
    if (!num_valor(v, &xv)) return 1;            /* simbolica o compleja: no se comprueba aqui */
    f64 y = ev(f, x, xv);
    if (!f64_is_finite(y)) return 0;
    f64 esc = F(1);
    if (f->t == E_SUMA) for (int i = 0; i < f->n; i++) { f64 t = fabs_(ev(f->a[i], x, xv)); if (f64_is_finite(t)) esc = f64_add(esc, t); }
    return f64_lt(fabs_(y), f64_mul(D("1e-9"), esc));
}
static int nota_periodo;
/* aislar la x cuando aparece una sola vez */
static int invierte(mt_e *l, mt_e *r, const char *x, mt_e **sol, int *ns, int max, int prof)
{
    if (prof > 20 || *ns >= max) return -1;
    int ok;
    l = intenta(l, &ok); if (!ok) return 0;
    r = intenta(r, &ok); if (!ok) return 0;
    if (l->t == E_VAR && !scmp(l->s, x)) { sol[(*ns)++] = r; return 0; }
    if (!e_tiene(l, x)) return -1;
    if (e_tiene(r, x)) return -1;
    switch (l->t) {
    case E_SUMA: case E_PROD: {
        mt_e *con = 0; mt_e *resto = e_int(l->t == E_SUMA ? 0 : 1);
        for (int i = 0; i < l->n; i++) {
            if (e_tiene(l->a[i], x)) { if (con) return -1; con = l->a[i]; }
            else resto = l->t == E_SUMA ? e_suma(resto, l->a[i]) : e_prod(resto, l->a[i]);
        }
        if (l->t == E_PROD) { mt_e *rs = intenta(resto, &ok); if (ok && es_cero(rs)) return -1; }
        return invierte(con, l->t == E_SUMA ? e_resta(r, resto) : e_div(r, resto), x, sol, ns, max, prof + 1);
    }
    case E_POT: {
        mt_e *u = l->a[0], *v = l->a[1];
        if (!e_tiene(v, x)) {
            int64_t n;
            if (e_es_int(v, &n) && n != 0) {
                mt_e *rr = e_pot(r, e_frac(1, n < 0 ? -n : n));
                if (n < 0) rr = e_pot(rr, e_int(-1));
                if (!(n & 1)) { int a = invierte(u, rr, x, sol, ns, max, prof + 1); int b = invierte(u, e_neg(rr), x, sol, ns, max, prof + 1); return a < 0 && b < 0 ? -1 : 0; }
                return invierte(u, rr, x, sol, ns, max, prof + 1);
            }
            if (v->t == E_NUM) {
                /* u^(p/q) = r: u = r^(q/p) */
                mt_rac iv; rac_div(rac_de(1, 1), v->q, &iv);
                f64 rv;
                if (num_valor(r, &rv) && (rv >> 63) && ent_par(v->q.d)) return 0;   /* raiz par = negativo: sin solucion real */
                return invierte(u, e_pot(r, e_num(iv)), x, sol, ns, max, prof + 1);
            }
            return invierte(u, e_pot(r, e_pot(v, e_int(-1))), x, sol, ns, max, prof + 1);
        }
        if (!e_tiene(u, x)) {
            f64 rv; if (num_valor(r, &rv) && !f64_lt(0, rv)) return 0;              /* a^v > 0 */
            mt_e *lnr = e_fun(F_LN, 1, r, 0);
            if (u->t == E_CONST && u->f == C_E) return invierte(v, lnr, x, sol, ns, max, prof + 1);
            return invierte(v, e_div(lnr, e_fun(F_LN, 1, u, 0)), x, sol, ns, max, prof + 1);
        }
        return -1;
    }
    case E_FUN: {
        if (l->n != 1 && l->f != F_LOG) return -1;
        mt_e *u = l->a[0];
        switch (l->f) {
        case F_LN: return invierte(u, e_pot(e_const(C_E), r), x, sol, ns, max, prof + 1);
        case F_LOG: if (e_tiene(l->a[1], x)) return -1; return invierte(u, e_pot(l->a[1], r), x, sol, ns, max, prof + 1);
        case F_SIN: {
            mt_e *a = e_fun(F_ASIN, 1, r, 0); nota_periodo = 1;
            mt_e *as = intenta(a, &ok); if (!ok) return 0;
            invierte(u, as, x, sol, ns, max, prof + 1);
            mt_e *b = S(e_resta(e_const(C_PI), as));
            if (!e_eq(b, as)) invierte(u, b, x, sol, ns, max, prof + 1);
            return 0;
        }
        case F_COS: {
            mt_e *a = e_fun(F_ACOS, 1, r, 0); nota_periodo = 1;
            mt_e *ac = intenta(a, &ok); if (!ok) return 0;
            invierte(u, ac, x, sol, ns, max, prof + 1);
            mt_e *b = S(e_neg(ac));
            if (!e_eq(b, ac)) invierte(u, b, x, sol, ns, max, prof + 1);
            return 0;
        }
        case F_TAN: nota_periodo = 2; return invierte(u, e_fun(F_ATAN, 1, r, 0), x, sol, ns, max, prof + 1);
        case F_ASIN: return invierte(u, e_fun(F_SIN, 1, r, 0), x, sol, ns, max, prof + 1);
        case F_ACOS: return invierte(u, e_fun(F_COS, 1, r, 0), x, sol, ns, max, prof + 1);
        case F_ATAN: return invierte(u, e_fun(F_TAN, 1, r, 0), x, sol, ns, max, prof + 1);
        case F_SINH: return invierte(u, e_fun(F_ASINH, 1, r, 0), x, sol, ns, max, prof + 1);
        case F_TANH: return invierte(u, e_fun(F_ATANH, 1, r, 0), x, sol, ns, max, prof + 1);
        case F_COSH: { mt_e *a = e_fun(F_ACOSH, 1, r, 0); invierte(u, a, x, sol, ns, max, prof + 1); invierte(u, e_neg(a), x, sol, ns, max, prof + 1); return 0; }
        case F_ABS: { f64 rv; if (num_valor(r, &rv) && (rv >> 63)) return 0; invierte(u, r, x, sol, ns, max, prof + 1); invierte(u, e_neg(r), x, sol, ns, max, prof + 1); return 0; }
        }
        return -1;
    }
    }
    return -1;
}
/* raices reales numericas en [-100, 100] */
static int resuelve_num(mt_e *f, const char *x, f64 *raiz, int max)
{
    int n = 0;
    f64 xa = 0, ya = 0; int hay = 0;
    f64 yp = 0; int hay_p = 0;                      /* punto anterior al anterior (minimos de |f|) */
    for (int i = 0; i <= 4000 && n < max; i++) {
        f64 xv;
        if (i <= 2000) xv = f64_sub(f64_div(F(i), F(100)), F(10));
        else { int j = i - 2001; xv = j < 1000 ? f64_sub(F(-100), f64_mul(F(-j), D("0.09"))) : f64_add(F(10), f64_mul(F(j - 1000), D("0.09"))); }
        if (i == 2001) hay = hay_p = 0;
        if (i == 3001) hay = hay_p = 0;
        f64 y = ev(f, x, xv);
        if (!f64_is_finite(y)) { hay = hay_p = 0; continue; }
        if (f64_eq(y, 0)) { raiz[n++] = xv; yp = ya; hay_p = hay; xa = xv; ya = y; hay = 1; continue; }
        if (hay && !f64_eq(ya, 0) && ((ya >> 63) != (y >> 63))) {
            /* biseccion */
            f64 a = xa, b = xv, fa = ya;
            for (int k = 0; k < 200; k++) {
                f64 m = f64_mul(f64_add(a, b), D("0.5"));
                if (f64_eq(m, a) || f64_eq(m, b)) break;
                f64 fm = ev(f, x, m);
                if (!f64_is_finite(fm)) break;
                if ((fm >> 63) == (fa >> 63)) { a = m; fa = fm; } else b = m;
            }
            f64 m = f64_mul(f64_add(a, b), D("0.5")), fm = ev(f, x, m);
            /* polo (cambio de signo por salto) o raiz */
            if (f64_is_finite(fm) && !f64_lt(f64_add(fabs_(ya), fabs_(y)), fabs_(fm))) raiz[n++] = m;
        } else if (hay && hay_p && f64_lt(fabs_(ya), fabs_(yp)) && f64_lt(fabs_(ya), fabs_(y)) && f64_lt(fabs_(ya), D("1e-2"))) {
            /* toca el eje: Newton sobre f' */
            f64 t = xa;
            for (int k = 0; k < 60; k++) {
                f64 h = f64_mul(D("1e-7"), f64_add(F(1), fabs_(t)));
                f64 f0 = ev(f, x, t), f1 = ev(f, x, f64_add(t, h)), fm1 = ev(f, x, f64_sub(t, h));
                f64 d1 = f64_div(f64_sub(f1, fm1), f64_mul(F(2), h)), d2 = f64_div(f64_add(f64_sub(f1, f64_mul(F(2), f0)), fm1), f64_mul(h, h));
                if (f64_eq(d2, 0) || !f64_is_finite(d2)) break;
                f64 nt = f64_sub(t, f64_div(d1, d2));
                if (!f64_is_finite(nt)) break;
                if (f64_lt(fabs_(f64_sub(nt, t)), f64_mul(D("1e-15"), f64_add(F(1), fabs_(t))))) { t = nt; break; }
                t = nt;
            }
            f64 ft = ev(f, x, t);
            if (f64_is_finite(ft) && f64_lt(fabs_(ft), D("1e-10"))) raiz[n++] = t;
        }
        yp = ya; hay_p = hay;
        xa = xv; ya = y; hay = 1;
    }
    /* ordena y quita repetidas */
    for (int i = 1; i < n; i++) { f64 v = raiz[i]; int j = i; while (j > 0 && f64_lt(v, raiz[j - 1])) { raiz[j] = raiz[j - 1]; j--; } raiz[j] = v; }
    int k = 0;
    for (int i = 0; i < n; i++) if (!k || f64_lt(f64_mul(D("1e-9"), f64_add(F(1), fabs_(raiz[i]))), fabs_(f64_sub(raiz[i], raiz[k - 1])))) raiz[k++] = raiz[i];
    return k;
}
static mt_e *distintas(mt_e *l)
{
    mt_e *r = e_lista(l->n); int n = 0;
    for (int i = 0; i < l->n; i++) {
        int rep = 0;
        for (int j = 0; j < n; j++) {
            if (e_eq(r->a[j], l->a[i])) { rep = 1; break; }
            f64 a, b;
            if (r->a[j]->t == E_REAL && num_valor(l->a[i], &b) && num_valor(r->a[j], &a) && f64_lt(fabs_(f64_sub(a, b)), f64_mul(D("1e-10"), f64_add(F(1), fabs_(a))))) { rep = 1; break; }
        }
        if (!rep) r->a[n++] = l->a[i];
    }
    r->n = (uint16_t)n;
    return r;
}
static mt_e *resuelve_r(mt_e *f, const char *x, int prof);
static mt_e *resuelve_r(mt_e *f, const char *x, int prof)
{
    if (prof > 4) return 0;
    mt_e *c[PG + 1]; int g;
    if (e_poli(f, x, c, &g, PG)) {
        if (g == 0) return e_lista(0);
        int ap; mt_e *r = raices_poli(c, g, &ap);
        if (ap) mt_anota("raices aproximadas (metodo numerico)");
        return distintas(r);
    }
    if (mt_err[0]) return 0;
    /* fracciones: se quitan los denominadores y se descartan los polos */
    mt_e *den = 0; mt_e *num = mt_junta(f, x, &den);
    if (den && e_tiene(den, x)) {
        mt_e *r = resuelve_r(num, x, prof + 1);
        if (!r) return 0;
        mt_e *o = e_lista(r->n); int n = 0;
        for (int i = 0; i < r->n; i++) {
            f64 xv, dv;
            if (num_valor(r->a[i], &xv)) { dv = ev(den, x, xv); if (!f64_is_finite(dv) || f64_lt(fabs_(dv), D("1e-12"))) continue; }
            o->a[n++] = r->a[i];
        }
        o->n = (uint16_t)n;
        return o;
    }
    /* un radical: se aisla y se eleva al cuadrado; se comprueban las soluciones */
    mt_e *R = busca_radical(f, x);
    if (R) {
        mt_e *t = e_var("__r");
        mt_e *g2 = S(sust_sub(f, R, t));
        mt_e *cr[3]; int gr;
        if (!e_tiene(g2, x) || 1) {
            if (e_poli(g2, "__r", cr, &gr, 2) && gr == 1) {
                /* A R + B = 0 -> R = -B/A -> base^(1/q)... -> base = (-B/A)^q */
                mt_e *val = S(e_div(e_neg(cr[0]), cr[1]));
                mt_e *q = e_pot(R->a[1], e_int(-1));
                mt_e *nueva = S(e_resta(R->a[0], e_pot(val, q)));
                mt_e *r = resuelve_r(nueva, x, prof + 1);
                if (r) {
                    mt_e *o = e_lista(r->n); int n = 0;
                    for (int i = 0; i < r->n; i++) if (verifica(f, x, r->a[i])) o->a[n++] = r->a[i];
                    o->n = (uint16_t)n;
                    return o;
                }
            }
        }
    }
    /* una sola aparicion: se invierte */
    {
        mt_e *sol[32]; int ns = 0; nota_periodo = 0;
        if (invierte(f, e_int(0), x, sol, &ns, 32, 0) == 0) {
            mt_e *o = e_lista(ns); int n = 0;
            for (int i = 0; i < ns; i++) if (verifica(f, x, sol[i])) o->a[n++] = sol[i];
            o->n = (uint16_t)n;
            if (nota_periodo == 1) mt_anota("ademas, las que resultan de sumar 2*k*pi (k entero)");
            if (nota_periodo == 2) mt_anota("ademas, las que resultan de sumar k*pi (k entero)");
            return distintas(o);
        }
    }
    /* numerico */
    f64 raiz[64];
    int n = resuelve_num(f, x, raiz, 64);
    mt_anota("soluciones numericas buscadas en [-100, 100]");
    mt_e *o = e_lista(n);
    for (int i = 0; i < n; i++) o->a[i] = e_real(raiz[i]);
    return o;
}
mt_e *resuelve_una(mt_e *ec, const char *x)
{
    mt_e *f = ec->t == E_IGUAL ? S(e_resta(ec->a[0], ec->a[1])) : S(ec);
    if (mt_err[0]) return 0;
    if (!e_tiene(f, x)) {
        if (es_cero(f)) { mt_e *l = e_lista(1); l->a[0] = e_txt("cualquier valor"); return l; }
        return e_lista(0);
    }
    mt_e *r = resuelve_r(f, x, 0);
    if (!r) return 0;
    /* descarta las exactas que no cumplen (p.ej. por elevar al cuadrado) */
    mt_e *o = e_lista(r->n); int n = 0;
    for (int i = 0; i < r->n; i++) if (r->a[i]->t == E_TXT || verifica(f, x, r->a[i])) o->a[n++] = r->a[i];
    o->n = (uint16_t)n;
    return o;
}

/* ---------------------------------------------------------------- sistemas */
int sistema_lineal(mt_e **ec, int ne, const char **v, int nv, mt_e **sol, int *libres)
{
    if (nv > 24 || ne > 24) return -2;
    mt_e *(*A)[25] = (mt_e *(*)[25])mt_mem(24 * sizeof(*A));
    for (int i = 0; i < ne; i++) {
        mt_e *r = ec[i];
        for (int j = 0; j < nv; j++) {
            mt_e *a = deriva(ec[i], v[j]);
            for (int k = 0; k < nv; k++) if (e_tiene(a, v[k])) return -2;
            A[i][j] = a;
            r = sust(r, v[j], e_int(0));
        }
        A[i][nv] = S(e_neg(r));
        if (mt_err[0]) return -2;
    }
    int piv[24], np = 0, fila = 0;
    for (int j = 0; j < nv && fila < ne; j++) {
        int p = -1;
        for (int i = fila; i < ne; i++) if (!es_cero(A[i][j]) && A[i][j]->t == E_NUM) { p = i; break; }
        if (p < 0) for (int i = fila; i < ne; i++) if (!es_cero(A[i][j])) { p = i; break; }
        if (p < 0) continue;
        for (int k = 0; k <= nv; k++) { mt_e *t = A[fila][k]; A[fila][k] = A[p][k]; A[p][k] = t; }
        mt_e *pv = A[fila][j];
        for (int k = 0; k <= nv; k++) A[fila][k] = div2(A[fila][k], pv);
        for (int i = 0; i < ne; i++) {
            if (i == fila || es_cero(A[i][j])) continue;
            mt_e *m = A[i][j];
            for (int k = 0; k <= nv; k++) A[i][k] = S(expande(e_resta(A[i][k], e_prod(m, A[fila][k]))));
        }
        piv[np++] = j; fila++;
        if (mt_err[0]) return -2;
    }
    for (int i = fila; i < ne; i++) if (!es_cero(A[i][nv])) return -1;
    int es_piv[24] = { 0 };
    for (int k = 0; k < np; k++) es_piv[piv[k]] = 1;
    int nl = 0;
    for (int j = 0; j < nv; j++) if (!es_piv[j]) { sol[j] = e_var(v[j]); nl++; }
    for (int k = 0; k < np; k++) {
        mt_e *r = A[k][nv];
        for (int j = 0; j < nv; j++) if (!es_piv[j]) r = e_resta(r, e_prod(A[k][j], e_var(v[j])));
        sol[piv[k]] = S(r);
    }
    if (libres) *libres = nl;
    return nl ? 1 : 0;
}
static mt_e *iguales(const char **v, int nv, mt_e **val)
{
    mt_e *l = e_lista(nv);
    for (int j = 0; j < nv; j++) l->a[j] = e_igual(e_var(v[j]), val[j]);
    return l;
}
/* Newton multivariable desde varios puntos */
static mt_e *sistema_num(mt_e **f, int n, const char **v)
{
    if (n > 6) return 0;
    mt_e *J[6][6];
    for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) J[i][j] = deriva(f[i], v[j]);
    if (mt_err[0]) return 0;
    mt_e *sols = e_lista(40); int ns = 0;
    static const int INI[] = { 1, -1, 2, -2, 3, -3, 5, -5, 0 };
    for (int s = 0; s < 200 && ns < 40; s++) {
        f64 x[6];
        for (int j = 0; j < n; j++) { int k = (s / (j == 0 ? 1 : j == 1 ? 9 : 81)) % 9; x[j] = f64_add(F(INI[k]), f64_mul(D("0.1"), F(j + 1))); }
        int ok = 0;
        for (int it = 0; it < 60; it++) {
            f64 fv[6], M[6][7];
            for (int i = 0; i < n; i++) { fv[i] = ev2(f[i], v, x, n); for (int j = 0; j < n; j++) M[i][j] = ev2(J[i][j], v, x, n); M[i][n] = f64_sub(0, fv[i]); }
            int mal = 0; for (int i = 0; i < n; i++) { if (!f64_is_finite(fv[i])) mal = 1; for (int j = 0; j < n; j++) if (!f64_is_finite(M[i][j])) mal = 1; }
            if (mal) break;
            /* Gauss */
            for (int c = 0; c < n && !mal; c++) {
                int p = c; for (int i = c + 1; i < n; i++) if (f64_lt(fabs_(M[p][c]), fabs_(M[i][c]))) p = i;
                if (f64_eq(M[p][c], 0)) { mal = 1; break; }
                for (int k = 0; k <= n; k++) { f64 t = M[c][k]; M[c][k] = M[p][k]; M[p][k] = t; }
                for (int i = 0; i < n; i++) if (i != c) { f64 m = f64_div(M[i][c], M[c][c]); for (int k = c; k <= n; k++) M[i][k] = f64_sub(M[i][k], f64_mul(m, M[c][k])); }
            }
            if (mal) break;
            f64 paso = 0;
            for (int j = 0; j < n; j++) { f64 d = f64_div(M[j][n], M[j][j]); x[j] = f64_add(x[j], d); f64 r = f64_div(fabs_(d), f64_add(F(1), fabs_(x[j]))); if (f64_lt(paso, r)) paso = r; }
            if (f64_lt(paso, D("1e-14"))) { ok = 1; break; }
        }
        if (!ok) continue;
        int buena = 1;
        for (int i = 0; i < n; i++) { f64 r = ev2(f[i], v, x, n); if (!f64_is_finite(r) || f64_lt(D("1e-9"), fabs_(r))) buena = 0; }
        if (!buena) continue;
        /* repetida? */
        int rep = 0;
        for (int k = 0; k < ns && !rep; k++) {
            int igual = 1;
            for (int j = 0; j < n; j++) { f64 a = sols->a[k]->a[j]->a[1]->r; if (f64_lt(f64_mul(D("1e-8"), f64_add(F(1), fabs_(a))), fabs_(f64_sub(a, x[j])))) igual = 0; }
            if (igual) rep = 1;
        }
        if (rep) continue;
        mt_e *val[6]; for (int j = 0; j < n; j++) val[j] = e_real(x[j]);
        sols->a[ns++] = iguales(v, n, val);
    }
    sols->n = (uint16_t)ns;
    mt_anota("soluciones numericas (Newton desde varios puntos)");
    return sols;
}
static mt_e *resuelve_sis(mt_e **f, int n, const char **v, int nv, int prof)
{
    if (prof > 8) return 0;
    mt_e *sol[24]; int libres = 0;
    int st = sistema_lineal(f, n, v, nv, sol, &libres);
    if (st == -1) return e_lista(0);
    if (st >= 0) {
        mt_e *l = e_lista(1); l->a[0] = iguales(v, nv, sol);
        if (st == 1) mt_anota("el sistema tiene infinitas soluciones (quedan variables libres)");
        return l;
    }
    /* eliminacion: una ecuacion lineal en alguna variable */
    for (int i = 0; i < n; i++) for (int j = 0; j < nv; j++) {
        mt_e *c[3]; int g;
        if (!e_tiene(f[i], v[j]) || !e_poli(f[i], v[j], c, &g, 2) || g != 1) continue;
        int ok = 1;
        for (int k = 0; k < nv; k++) if (e_tiene(c[1], v[k])) ok = 0;
        if (!ok || es_cero(c[1])) continue;
        mt_e *vj = S(e_div(e_neg(c[0]), c[1]));
        if (n == 1 && nv == 1) break;
        mt_e *g2[24]; int m = 0;
        for (int k = 0; k < n; k++) if (k != i) g2[m++] = S(sust(f[k], v[j], vj));
        const char *w[24]; int mw = 0; for (int k = 0; k < nv; k++) if (k != j) w[mw++] = v[k];
        mt_e *r;
        if (m == 1 && mw == 1) {
            mt_e *s = resuelve_una(g2[0], w[0]);
            if (!s) return 0;
            r = e_lista(s->n);
            for (int k = 0; k < s->n; k++) { mt_e *t = e_lista(1); t->a[0] = e_igual(e_var(w[0]), s->a[k]); r->a[k] = t; }
        } else if (m == 0) { r = e_lista(1); r->a[0] = e_lista(0); }
        else r = resuelve_sis(g2, m, w, mw, prof + 1);
        if (!r) return 0;
        /* vuelve a poner v[j] */
        mt_e *o = e_lista(r->n);
        for (int s = 0; s < r->n; s++) {
            mt_e *vals[24]; mt_e *sl = r->a[s];
            mt_e *x = vj;
            for (int k = 0; k < sl->n; k++) x = sust(x, sl->a[k]->a[0]->s, sl->a[k]->a[1]);
            x = S(x);
            for (int k = 0; k < nv; k++) {
                if (k == j) { vals[k] = x; continue; }
                vals[k] = e_var(v[k]);
                for (int t = 0; t < sl->n; t++) if (!scmp(sl->a[t]->a[0]->s, v[k])) vals[k] = sl->a[t]->a[1];
            }
            o->a[s] = iguales(v, nv, vals);
        }
        return o;
    }
    mt_e *ff[6]; if (n != nv) { mt_error("el sistema no lineal debe tener tantas ecuaciones como incognitas"); return 0; }
    for (int i = 0; i < n && i < 6; i++) ff[i] = f[i];
    return sistema_num(ff, n, v);
}

/* ---------------------------------------------------------------- matrices */
static int matriz(mt_e *m, int *f, int *c) { return e_es_matriz(m, f, c); }
mt_e *mt_matmul(mt_e *a, mt_e *b)
{
    int fa, ca, fb, cb;
    if (!matriz(a, &fa, &ca)) { mt_error("no es una matriz"); return a; }
    if (matriz(b, &fb, &cb)) {
        if (ca != fb) { mt_error("las dimensiones de las matrices no casan"); return a; }
        mt_e *r = e_lista(fa);
        for (int i = 0; i < fa; i++) {
            r->a[i] = e_lista(cb);
            for (int j = 0; j < cb; j++) {
                mt_e *s = e_nary(E_SUMA, ca);
                for (int k = 0; k < ca; k++) s->a[k] = e_prod(a->a[i]->a[k], b->a[k]->a[j]);
                r->a[i]->a[j] = S(s);
            }
        }
        return r;
    }
    if (b->t == E_LISTA && b->n == ca) {
        mt_e *r = e_lista(fa);
        for (int i = 0; i < fa; i++) { mt_e *s = e_nary(E_SUMA, ca); for (int k = 0; k < ca; k++) s->a[k] = e_prod(a->a[i]->a[k], b->a[k]); r->a[i] = S(s); }
        return r;
    }
    mt_error("las dimensiones no casan");
    return a;
}
static mt_e *menor(mt_e *m, int fi, int co)
{
    int n = m->n; mt_e *r = e_lista(n - 1); int ii = 0;
    for (int i = 0; i < n; i++) {
        if (i == fi) continue;
        r->a[ii] = e_lista(n - 1); int jj = 0;
        for (int j = 0; j < n; j++) if (j != co) r->a[ii]->a[jj++] = m->a[i]->a[j];
        ii++;
    }
    return r;
}
static int todo_num(mt_e *m) { for (int i = 0; i < m->n; i++) for (int j = 0; j < m->a[i]->n; j++) if (m->a[i]->a[j]->t != E_NUM) return 0; return 1; }
mt_e *mt_det(mt_e *m)
{
    int f, c;
    if (!matriz(m, &f, &c) || f != c) { mt_error("el determinante pide una matriz cuadrada"); return e_int(0); }
    int n = f;
    if (n > 24) { mt_error("matriz demasiado grande"); return e_int(0); }
    if (todo_num(m)) {
        mt_rac (*A)[24] = (mt_rac (*)[24])mt_mem(24 * sizeof(*A));
        for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) A[i][j] = m->a[i]->a[j]->q;
        mt_rac d = rac_de(1, 1);
        for (int k = 0; k < n; k++) {
            int p = -1; for (int i = k; i < n; i++) if (!rac_es_cero(A[i][k])) { p = i; break; }
            if (p < 0) return e_int(0);
            if (p != k) { for (int j = 0; j < n; j++) { mt_rac t = A[k][j]; A[k][j] = A[p][j]; A[p][j] = t; } d = rac_neg(d); }
            d = rac_mul(d, A[k][k]);
            for (int i = k + 1; i < n; i++) {
                if (rac_es_cero(A[i][k])) continue;
                mt_rac fct; rac_div(A[i][k], A[k][k], &fct);
                for (int j = k; j < n; j++) A[i][j] = rac_resta(A[i][j], rac_mul(fct, A[k][j]));
            }
        }
        return e_num(d);
    }
    if (n == 1) return m->a[0]->a[0];
    if (n > 7) { mt_error("determinante simbolico demasiado grande"); return e_int(0); }
    mt_e *s = e_nary(E_SUMA, n);
    for (int j = 0; j < n; j++) s->a[j] = e_prod(e_int((j & 1) ? -1 : 1), e_prod(m->a[0]->a[j], mt_det(menor(m, 0, j))));
    return expande(s);
}
mt_e *mt_matinv(mt_e *m)
{
    int f, c;
    if (!matriz(m, &f, &c) || f != c) { mt_error("la inversa pide una matriz cuadrada"); return m; }
    int n = f;
    if (n > 24) { mt_error("matriz demasiado grande"); return m; }
    mt_e *(*A)[48] = (mt_e *(*)[48])mt_mem(24 * sizeof(*A));
    for (int i = 0; i < n; i++) for (int j = 0; j < 2 * n; j++) A[i][j] = j < n ? m->a[i]->a[j] : e_int(j - n == i);
    for (int k = 0; k < n; k++) {
        int p = -1;
        for (int i = k; i < n; i++) if (!es_cero(A[i][k]) && A[i][k]->t == E_NUM) { p = i; break; }
        if (p < 0) for (int i = k; i < n; i++) if (!es_cero(A[i][k])) { p = i; break; }
        if (p < 0) { mt_error("la matriz no es invertible (determinante 0)"); return m; }
        for (int j = 0; j < 2 * n; j++) { mt_e *t = A[k][j]; A[k][j] = A[p][j]; A[p][j] = t; }
        mt_e *pv = A[k][k];
        for (int j = 0; j < 2 * n; j++) A[k][j] = div2(A[k][j], pv);
        for (int i = 0; i < n; i++) {
            if (i == k || es_cero(A[i][k])) continue;
            mt_e *fc = A[i][k];
            for (int j = 0; j < 2 * n; j++) A[i][j] = S(e_resta(A[i][j], e_prod(fc, A[k][j])));
        }
    }
    mt_e *r = e_lista(n);
    for (int i = 0; i < n; i++) { r->a[i] = e_lista(n); for (int j = 0; j < n; j++) r->a[i]->a[j] = S(A[i][j + n]); }
    return r;
}
static int mt_rango(mt_e *m)
{
    int f, c;
    if (!matriz(m, &f, &c)) { if (m->t == E_LISTA) { for (int i = 0; i < m->n; i++) if (!es_cero(S(m->a[i]))) return 1; return 0; } mt_error("el rango pide una matriz"); return 0; }
    if (f > 24 || c > 24) { mt_error("matriz demasiado grande"); return 0; }
    mt_e *(*A)[24] = (mt_e *(*)[24])mt_mem(24 * sizeof(*A));
    for (int i = 0; i < f; i++) for (int j = 0; j < c; j++) A[i][j] = m->a[i]->a[j];
    int r = 0;
    for (int j = 0; j < c && r < f; j++) {
        int p = -1;
        for (int i = r; i < f; i++) {
            mt_e *x = A[i][j];
            if (x->t == E_REAL) { if (f64_lt(D("1e-10"), fabs_(x->r))) { p = i; break; } continue; }
            if (!es_cero(x)) { p = i; break; }
        }
        if (p < 0) continue;
        for (int k = 0; k < c; k++) { mt_e *t = A[r][k]; A[r][k] = A[p][k]; A[p][k] = t; }
        for (int i = r + 1; i < f; i++) {
            if (es_cero(A[i][j])) continue;
            mt_e *fc = div2(A[i][j], A[r][j]);
            for (int k = j; k < c; k++) A[i][k] = S(expande(e_resta(A[i][k], e_prod(fc, A[r][k]))));
        }
        r++;
    }
    return r;
}
static mt_e *traspuesta(mt_e *m)
{
    int f, c;
    if (!matriz(m, &f, &c)) {
        if (m->t == E_LISTA) { mt_e *r = e_lista(m->n); for (int i = 0; i < m->n; i++) { r->a[i] = e_lista(1); r->a[i]->a[0] = m->a[i]; } return r; }
        mt_error("no es una matriz"); return m;
    }
    mt_e *r = e_lista(c);
    for (int j = 0; j < c; j++) { r->a[j] = e_lista(f); for (int i = 0; i < f; i++) r->a[j]->a[i] = m->a[i]->a[j]; }
    return r;
}
static mt_e *autovalores(mt_e *m)
{
    int f, c;
    if (!matriz(m, &f, &c) || f != c) { mt_error("los autovalores piden una matriz cuadrada"); return m; }
    int n = f;
    if (n > 20) { mt_error("matriz demasiado grande"); return m; }
    mt_e *cf[PG + 1];
    if (todo_num(m)) {
        /* Faddeev-LeVerrier: coeficientes exactos del polinomio caracteristico */
        mt_rac (*A)[20] = (mt_rac (*)[20])mt_mem(20 * sizeof(*A)), (*M)[20] = (mt_rac (*)[20])mt_mem(20 * sizeof(*A)), (*T)[20] = (mt_rac (*)[20])mt_mem(20 * sizeof(*A)); mt_rac *cn = (mt_rac *)mt_mem(21 * sizeof(mt_rac));
        for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) { A[i][j] = m->a[i]->a[j]->q; M[i][j] = rac_de(0, 1); }
        cn[n] = rac_de(1, 1);
        for (int k = 1; k <= n; k++) {
            /* M = A M + c I */
            for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) {
                mt_rac s = rac_de(0, 1);
                for (int t = 0; t < n; t++) s = rac_suma(s, rac_mul(A[i][t], M[t][j]));
                if (i == j) s = rac_suma(s, cn[n - k + 1]);
                T[i][j] = s;
            }
            for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) M[i][j] = T[i][j];
            mt_rac tr = rac_de(0, 1);
            for (int i = 0; i < n; i++) for (int t = 0; t < n; t++) tr = rac_suma(tr, rac_mul(A[i][t], M[t][i]));
            rac_div(rac_neg(tr), rac_de(k, 1), &cn[n - k]);
        }
        for (int k = 0; k <= n; k++) cf[k] = e_num(cn[k]);
    } else {
        mt_e *lam = e_var("__l");
        mt_e *B = e_lista(n);
        for (int i = 0; i < n; i++) { B->a[i] = e_lista(n); for (int j = 0; j < n; j++) B->a[i]->a[j] = i == j ? S(e_resta(m->a[i]->a[j], lam)) : m->a[i]->a[j]; }
        mt_e *d = mt_det(B);
        int g;
        if (!e_poli(d, "__l", cf, &g, PG) || g != n) { mt_error("no puedo obtener el polinomio caracteristico"); return m; }
    }
    int ap; mt_e *r = raices_poli(cf, n, &ap);
    if (ap) mt_anota("autovalores aproximados (metodo numerico)");
    return r;
}

/* ---------------------------------------------------------------- teoria de numeros */
static mt_ent modmul(mt_ent a, mt_ent b, mt_ent m) { mt_ent q, r; ent_divmod(ent_mul(a, b), m, &q, &r); return r; }
static mt_ent modpot(mt_ent a, mt_ent e, mt_ent m)
{
    mt_ent r = ent_de(1), q, t;
    ent_divmod(a, m, &q, &t); a = t;
    if (a.neg) a = ent_suma(a, m);
    int nb = ent_bits(e);
    for (int i = nb - 1; i >= 0 && !mt_sin_memoria; i--) {
        mt_tic();
        r = modmul(r, r, m);
        if ((e.d[i / 32] >> (i % 32)) & 1) r = modmul(r, a, m);
    }
    ent_divmod(r, m, &q, &t);
    return t;
}
static int es_uno(mt_ent a) { return a.n == 1 && a.d[0] == 1 && !a.neg; }
/* 1 primo, 0 compuesto; *seguro = 0 si la prueba es probabilistica */
static int es_primo(mt_ent n, int *seguro)
{
    if (seguro) *seguro = 1;
    n = ent_abs(n);
    int64_t v;
    if (ent_a_i64(n, &v) && v < 4) return v >= 2;
    if (ent_par(n)) return 0;
    static const uint32_t P[] = { 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71, 73, 79, 83, 89, 97 };
    for (unsigned i = 0; i < sizeof P / 4; i++) { if (ent_mod_u32(n, P[i]) == 0) return ent_a_i64(n, &v) && v == (int64_t)P[i]; }
    mt_ent nm1 = ent_resta(n, ent_de(1)), d = nm1; int s = 0;
    while (ent_par(d)) { d = ent_shr(d, 1); s++; }
    static const uint32_t B[] = { 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41 };
    for (unsigned i = 0; i < sizeof B / 4; i++) {
        mt_ent x = modpot(ent_de(B[i]), d, n);
        if (es_uno(x) || !ent_cmp(x, nm1)) continue;
        int comp = 1;
        for (int r = 1; r < s; r++) { x = modmul(x, x, n); if (!ent_cmp(x, nm1)) { comp = 0; break; } }
        if (comp) return 0;
    }
    if (seguro && ent_bits(n) > 81) *seguro = 0;            /* bases fijas: seguras hasta 3.3e24 */
    return 1;
}
/* Pollard-Brent: un factor no trivial o 0 */
static int rho(mt_ent n, mt_ent *fac)
{
    for (uint32_t c = 1; c < 12; c++) {
        mt_ent y = ent_de(2), x, g = ent_de(1), q = ent_de(1), ys = y; mt_ent C = ent_de(c);
        uint32_t r = 1, m = 64;
        int pasos = 0;
        while (es_uno(g) && pasos < 400000) {
            x = y;
            for (uint32_t i = 0; i < r; i++) y = ent_suma(modmul(y, y, n), C);
            uint32_t k = 0;
            while (k < r && es_uno(g)) {
                ys = y;
                for (uint32_t i = 0; i < m && i < r - k; i++) {
                    mt_tic();
                    y = ent_suma(modmul(y, y, n), C);
                    mt_ent t = ent_resta(x, y); if (t.neg) t = ent_neg(t);
                    q = modmul(q, t, n);
                    pasos++;
                }
                g = ent_mcd(q, n);
                k += m;
                if (mt_sin_memoria) return 0;
            }
            r *= 2;
            if (r > (1u << 22)) break;
        }
        if (!ent_cmp(g, n)) {
            do { ys = ent_suma(modmul(ys, ys, n), C); mt_ent t = ent_resta(x, ys); if (t.neg) t = ent_neg(t); g = ent_mcd(t, n); } while (es_uno(g) && !mt_sin_memoria);
        }
        if (!es_uno(g) && ent_cmp(g, n)) { *fac = g; return 1; }
    }
    return 0;
}
struct fac { mt_ent p[80]; int e[80]; int n; int incompleta; };
static void fac_pon(struct fac *F, mt_ent p, int e)
{
    for (int i = 0; i < F->n; i++) if (!ent_cmp(F->p[i], p)) { F->e[i] += e; return; }
    if (F->n >= 80) return;
    int k = F->n++;
    while (k > 0 && ent_cmp(F->p[k - 1], p) > 0) { F->p[k] = F->p[k - 1]; F->e[k] = F->e[k - 1]; k--; }
    F->p[k] = p; F->e[k] = e;
}
static void factoriza_r(mt_ent n, struct fac *F, int prof)
{
    if (es_uno(n) || prof > 60) return;
    int seg;
    if (es_primo(n, &seg)) { fac_pon(F, n, 1); return; }
    mt_ent d;
    if (rho(n, &d)) { mt_ent q, r; ent_divmod(n, d, &q, &r); factoriza_r(d, F, prof + 1); factoriza_r(q, F, prof + 1); return; }
    fac_pon(F, n, 1); F->incompleta = 1;
}
static void factoriza_ent(mt_ent n, struct fac *F)
{
    F->n = 0; F->incompleta = 0;
    n = ent_abs(n);
    for (uint32_t p = 2; p < 50000 && !es_uno(n); p += (p == 2 ? 1 : 2)) {
        if (ent_mod_u32(n, p)) continue;
        int e = 0; while (n.n && !ent_mod_u32(n, p)) { n = ent_div_u32(n, p); e++; }
        fac_pon(F, ent_de(p), e);
        int64_t v; if (ent_a_i64(n, &v) && v < (int64_t)p * p && v > 1) { fac_pon(F, n, 1); n = ent_de(1); }
    }
    if (!es_uno(n) && n.n) factoriza_r(n, F, 0);
}
static mt_e *fac_txt(mt_ent n0, struct fac *F)
{
    char *b = (char *)mt_mem(4096); b[0] = 0;
    if (n0.neg) mt_cat(b, "-1 * ", 4096);
    for (int i = 0; i < F->n; i++) {
        char t[1200]; ent_txt(F->p[i], t, sizeof t);
        if (i) mt_cat(b, " * ", 4096);
        mt_cat(b, t, 4096);
        if (F->e[i] > 1) { char z[16]; int k = 0, v = F->e[i]; char r[16]; while (v) { r[k++] = (char)('0' + v % 10); v /= 10; } int j = 0; z[j++] = '^'; while (k) z[j++] = r[--k]; z[j] = 0; mt_cat(b, z, 4096); }
    }
    if (F->incompleta) mt_anota("hay un factor compuesto que no he podido descomponer");
    return e_txt(b);
}

/* ---------------------------------------------------------------- precision alta (pi, e, raices, exp, ln) */
static int HPB;                                       /* bits de la escala */
static mt_ent hp_uno(void) { return ent_shl(ent_de(1), HPB); }
static mt_ent hp_mul(mt_ent a, mt_ent b) { mt_ent r = ent_mul(a, b); int neg = r.neg; r = ent_shr(ent_abs(r), HPB); if (neg) r = ent_neg(r); return r; }
static mt_ent hp_div(mt_ent a, mt_ent b) { mt_ent q, r; ent_divmod(ent_shl(a, HPB), b, &q, &r); return q; }
static mt_ent hp_atan_inv(uint32_t n)
{
    /* atan(1/n) = sum (-1)^k / ((2k+1) n^(2k+1)) */
    mt_ent t = ent_div_u32(hp_uno(), n), s = t; uint32_t n2 = n * n;
    for (uint32_t k = 1; t.n && k < 1000000; k++) { mt_tic();
        t = ent_div_u32(t, n2);
        mt_ent q = ent_div_u32(t, 2 * k + 1);
        s = (k & 1) ? ent_resta(s, q) : ent_suma(s, q);
    }
    return s;
}
static mt_ent hp_pi(void) { return ent_resta(ent_mul(ent_de(16), hp_atan_inv(5)), ent_mul(ent_de(4), hp_atan_inv(239))); }
static mt_ent hp_exp(mt_ent x)
{
    /* reduccion: x / 2^r, Taylor, y r cuadrados */
    int neg = x.neg; x = ent_abs(x);
    int r = ent_bits(x) - HPB + 12; if (r < 0) r = 0;
    x = ent_shr(x, r);
    mt_ent s = hp_uno(), t = hp_uno();
    for (uint32_t k = 1; t.n && k < 100000; k++) { mt_tic(); t = ent_div_u32(hp_mul(t, x), k); s = ent_suma(s, t); }
    for (int i = 0; i < r; i++) s = hp_mul(s, s);
    if (neg) s = hp_div(hp_uno(), s);
    return s;
}
static mt_ent hp_ln(mt_ent x, int *ok)
{
    if (x.neg || !x.n) { *ok = 0; return x; }
    *ok = 1;
    /* x = m 2^k con m en [1, 2): ln x = k ln2 + 2 atanh((m-1)/(m+1)) */
    int k = ent_bits(x) - 1 - HPB;
    mt_ent m = k >= 0 ? ent_shr(x, k) : ent_shl(x, -k);
    mt_ent u = hp_uno();
    mt_ent z = hp_div(ent_resta(m, u), ent_suma(m, u)), z2 = hp_mul(z, z), t = z, s = z;
    for (uint32_t j = 1; t.n && j < 1000000; j++) { mt_tic(); t = hp_mul(t, z2); s = ent_suma(s, ent_div_u32(t, 2 * j + 1)); }
    s = ent_mul(s, ent_de(2));
    /* ln 2 = 2 atanh(1/3) */
    mt_ent a = ent_div_u32(u, 3), l2 = a, tt = a;
    for (uint32_t j = 1; tt.n && j < 1000000; j++) { mt_tic(); tt = ent_div_u32(tt, 9); l2 = ent_suma(l2, ent_div_u32(tt, 2 * j + 1)); }
    l2 = ent_mul(l2, ent_de(2));
    return ent_suma(s, ent_mul(l2, ent_de(k)));
}
static int hp_ev(const mt_e *e, mt_ent *r)
{
    if (mt_sin_memoria) return -1;
    switch (e->t) {
    case E_NUM: { mt_ent q, rr; ent_divmod(ent_shl(e->q.n, HPB), e->q.d, &q, &rr); *r = q; return 0; }
    case E_CONST:
        if (e->f == C_PI) { *r = hp_pi(); return 0; }
        if (e->f == C_E) { *r = hp_exp(hp_uno()); return 0; }
        return -1;
    case E_SUMA: { mt_ent s = ent_de(0), t; for (int i = 0; i < e->n; i++) { if (hp_ev(e->a[i], &t)) return -1; s = ent_suma(s, t); } *r = s; return 0; }
    case E_PROD: { mt_ent s = hp_uno(), t; for (int i = 0; i < e->n; i++) { if (hp_ev(e->a[i], &t)) return -1; s = hp_mul(s, t); } *r = s; return 0; }
    case E_POT: {
        mt_ent b; int64_t n;
        if (e->a[0]->t == E_CONST && e->a[0]->f == C_E) { mt_ent x; if (hp_ev(e->a[1], &x)) return -1; *r = hp_exp(x); return 0; }
        if (hp_ev(e->a[0], &b)) return -1;
        if (e_es_int(e->a[1], &n)) {
            if (n < 0) { mt_ent p; mt_e tmp = *e; mt_e **aa = (mt_e **)mt_mem(2 * sizeof(mt_e *)); aa[0] = e->a[0]; aa[1] = e_int(-n); tmp.a = aa; if (hp_ev(&tmp, &p)) return -1; if (!p.n) return -1; *r = hp_div(hp_uno(), p); return 0; }
            mt_ent s = hp_uno(); for (int64_t i = 0; i < n && i < 100000; i++) s = hp_mul(s, b); *r = s; return 0;
        }
        if (e->a[1]->t == E_NUM && !b.neg) {
            int64_t p, q;
            if (ent_a_i64(e->a[1]->q.n, &p) && ent_a_i64(e->a[1]->q.d, &q) && q <= 64 && p > -1000 && p < 1000) {
                /* b^(1/q) = raiz_q(b * 2^(B(q-1))) */
                int ex; mt_ent rz = ent_raiz_ent(ent_shl(b, HPB * (int)(q - 1)), (uint32_t)q, &ex);
                mt_ent s = hp_uno(); int64_t ap = p < 0 ? -p : p;
                for (int64_t i = 0; i < ap; i++) s = hp_mul(s, rz);
                if (p < 0) s = hp_div(hp_uno(), s);
                *r = s; return 0;
            }
        }
        /* b^x = exp(x ln b) */
        { mt_ent x; int ok; if (hp_ev(e->a[1], &x)) return -1; mt_ent l = hp_ln(b, &ok); if (!ok) return -1; *r = hp_exp(hp_mul(x, l)); return 0; }
    }
    case E_FUN:
        if (e->f == F_LN) { mt_ent x; int ok; if (hp_ev(e->a[0], &x)) return -1; *r = hp_ln(x, &ok); return ok ? 0 : -1; }
        if (e->f == F_LOG) { mt_ent x, b; int ok, ok2; if (hp_ev(e->a[0], &x) || hp_ev(e->a[1], &b)) return -1; mt_ent lx = hp_ln(x, &ok), lb = hp_ln(b, &ok2); if (!ok || !ok2 || !lb.n) return -1; *r = hp_div(lx, lb); return 0; }
        if (e->f == F_ABS) { if (hp_ev(e->a[0], r)) return -1; *r = ent_abs(*r); return 0; }
        return -1;
    }
    return -1;
}
/* texto con 'cifras' cifras significativas */
static mt_e *aprox_cifras(mt_e *e, int cifras)
{
    if (cifras < 1) cifras = 1;
    if (cifras > 1000) cifras = 1000;
    f64 v;
    if (e->t == E_LISTA) { mt_e *r = e_lista(e->n); for (int i = 0; i < e->n; i++) r->a[i] = aprox_cifras(e->a[i], cifras); return r; }
    if (!num_valor(e, &v)) return aprox(e);
    if (f64_eq(v, 0)) return e_int(0);
    /* exponente decimal */
    int e10 = 0; { f64 a = fabs_(v); f64 l = f64_div(f64_log(a), f64_log(F(10))); e10 = (int)f64_to_i64(f64_floor(l)); }
    int frac = cifras - 1 - e10; if (frac < 0) frac = 0;
    if (e->t == E_NUM) {
        char *b = (char *)mt_mem(4200); int ex;
        rac_dec(e->q, frac, b, 4200, &ex);
        return e_txt(b);
    }
    HPB = (frac + e10 + 20) * 333 / 100;
    if (HPB < 64) HPB = 64;
    HPB += 64;
    mt_ent X;
    if (cifras <= 15 || hp_ev(e, &X)) {
        if (cifras > 15) mt_anota("con esta expresion solo tengo 15 cifras");
        char b[F64_STR_MAX]; f64_to_precision(v, cifras > 15 ? 15 : cifras, b);
        return e_txt(b);
    }
    /* X / 2^B con 'frac' decimales */
    mt_rac q = rac_red(X, ent_shl(ent_de(1), HPB));
    char *b = (char *)mt_mem(4200); int ex;
    rac_dec(q, frac, b, 4200, &ex);
    return e_txt(b);
}
static mt_e *fraccion(mt_e *e)
{
    if (e->t == E_NUM && ent_bits(e->q.d) < 30) return e;
    f64 v; if (!num_valor(e, &v)) { mt_error("fraccion pide un numero"); return e; }
    /* fracciones continuas */
    mt_rac best = rac_de(0, 1); f64 x = v;
    int64_t h0 = 0, h1 = 1, k0 = 1, k1 = 0;
    for (int i = 0; i < 40; i++) {
        f64 a = f64_floor(x);
        if (!f64_is_finite(a) || f64_lt(D("1e15"), fabs_(a))) break;
        int64_t ai = f64_to_i64(a);
        int64_t h2 = ai * h1 + h0, k2 = ai * k1 + k0;
        if (k2 > 1000000000LL || k2 <= 0) break;
        h0 = h1; h1 = h2; k0 = k1; k1 = k2;
        best = rac_de(h1, k1);
        f64 err = fabs_(f64_sub(rac_a_f64(best), v));
        if (e->t == E_NUM && !f64_lt(f64_mul(D("1e-15"), f64_add(F(1), fabs_(v))), err)) { if (rac_cmp(best, e->q)) mt_anota("fraccion aproximada"); break; }
        if (!f64_lt(f64_mul(D("1e-13"), f64_add(F(1), fabs_(v))), err)) break;
        f64 fr = f64_sub(x, a);
        if (f64_eq(fr, 0)) break;
        x = f64_div(F(1), fr);
    }
    return e_num(best);
}

/* ---------------------------------------------------------------- simplificar y factorizar */
static mt_e *simplifica(mt_e *e0);
static uint32_t largo(const mt_e *e) { char *b = (char *)mt_mem(4096); return mt_imprime(e, b, 4096); }
static int igual_num(mt_e *a, mt_e *b)
{
    const char *v[8]; int n = 0; e_vars(a, v, &n, 8); e_vars(b, v, &n, 8);
    static const char *const P[] = { "0.37", "1.21", "-0.83", "2.9", "-1.7" };
    int prob = 0;
    for (int k = 0; k < 5; k++) {
        f64 x[8]; for (int i = 0; i < n; i++) x[i] = f64_add(D(P[k]), f64_mul(D("0.113"), F(i)));
        f64 va = ev2(a, v, x, n), vb = ev2(b, v, x, n);
        if (!f64_is_finite(va) || !f64_is_finite(vb)) continue;
        prob++;
        if (f64_lt(f64_mul(D("1e-9"), f64_add(F(1), fabs_(va))), fabs_(f64_sub(va, vb)))) return 0;
    }
    return prob > 0;
}
/* sin^2 + cos^2 = 1 (tambien con un factor comun: R sin^2 + R cos^2 = R) */
static int saca_cuadrado(mt_e *t, int f, mt_e **arg, mt_e **resto)
{
    int n = t->t == E_PROD ? t->n : 1;
    for (int i = 0; i < n; i++) {
        mt_e *g = t->t == E_PROD ? t->a[i] : t;
        if (g->t == E_POT && e_es(g->a[1], 2) && g->a[0]->t == E_FUN && g->a[0]->f == f) {
            mt_e *r = e_int(1);
            for (int j = 0; j < n; j++) if (j != i) r = e_prod(r, t->a[j]);
            *arg = g->a[0]->a[0]; *resto = S(r);
            return 1;
        }
    }
    return 0;
}
static mt_e *pitagoras(mt_e *e)
{
    if (e->t != E_SUMA) return e;
    for (int i = 0; i < e->n; i++) {
        mt_e *ui, *ri;
        if (!saca_cuadrado(e->a[i], F_SIN, &ui, &ri)) continue;
        for (int j = 0; j < e->n; j++) {
            mt_e *uj, *rj;
            if (j == i || !saca_cuadrado(e->a[j], F_COS, &uj, &rj) || !e_eq(ui, uj) || !e_eq(ri, rj)) continue;
            mt_e *r = e_nary(E_SUMA, e->n - 1); int k = 0;
            for (int m = 0; m < e->n; m++) if (m != i && m != j) r->a[k++] = e->a[m];
            r->a[k++] = ri; r->n = (uint16_t)k;
            return pitagoras(S(r));
        }
    }
    return e;
}
static mt_e *cancela(mt_e *e, const char *x)
{
    mt_e *den; mt_e *num = mt_junta(e, x, &den);
    if (!e_tiene(den, x)) return e;
    mt_e *cn[PG + 1], *cd[PG + 1]; int gn, gd;
    mt_e *dex = expande(den);
    if (!e_poli(num, x, cn, &gn, PG) || !e_poli(dex, x, cd, &gd, PG)) return e;
    pq *pn = pq_nuevo(), *pd = pq_nuevo();
    if (!pq_de(cn, gn, pn) || !pq_de(cd, gd, pd)) return e;
    pq *g = pq_mcd(pn, pd);
    if (g->g == 0) return S(e_div(pq_a_e(pn, x), dex));
    pq *q1 = pq_nuevo(), *r1 = pq_nuevo(), *q2 = pq_nuevo(), *r2 = pq_nuevo();
    pq_divmod(pn, g, q1, r1); pq_divmod(pd, g, q2, r2);
    mt_e *nu = pq_a_e(q1, x), *de = pq_a_e(q2, x);
    if (q2->g == 0) return S(e_div(nu, de));
    return S(e_div(nu, de));
}
mt_e *mt_simplifica(mt_e *e0) { return simplifica(e0); }
static mt_e *simplifica(mt_e *e0)
{
    mt_e *e = S(e0);
    if (e->t == E_LISTA || e->t == E_IGUAL) { mt_e *r = e_nary(e->t, e->n); for (int i = 0; i < e->n; i++) r->a[i] = simplifica(e->a[i]); return r; }
    mt_e *cand[6]; int nc = 0;
    cand[nc++] = e;
    int ok;
    mt_e *ex = intenta(expande(e), &ok); if (ok) cand[nc++] = ex;
    cand[nc++] = pitagoras(e);
    if (ok) cand[nc++] = pitagoras(ex);
    const char *x = var_principal(e, 0);
    { mt_e *c = cancela(e, x); if (!mt_err[0]) cand[nc++] = c; else mt_err[0] = 0; }
    mt_e *best = e; uint32_t bl = largo(e);
    for (int i = 1; i < nc; i++) {
        uint32_t l = largo(cand[i]);
        if (l < bl && igual_num(cand[i], e)) { best = cand[i]; bl = l; }
    }
    return best;
}
static mt_e *factoriza_poli(mt_e *e)
{
    const char *x = var_principal(e, 0);
    mt_e *c[PG + 1]; int g;
    mt_e *den = 0; mt_e *num = mt_junta(e, x, &den);
    if (!e_poli(num, x, c, &g, PG)) return e;
    pq *p = pq_nuevo();
    if (!pq_de(c, g, p) || g < 1) {
        /* letras: factor comun numerico y potencia de x */
        return e;
    }
    /* contenido: coeficientes enteros primitivos */
    mt_ent mcm = ent_de(1), mcd = ent_de(0);
    for (int k = 0; k <= p->g; k++) { mt_ent d = p->c[k].d, gg = ent_mcd(mcm, d), q, r; ent_divmod(ent_mul(mcm, d), gg, &q, &r); mcm = q; }
    for (int k = 0; k <= p->g; k++) { mt_rac t = rac_mul(p->c[k], rac_ent(mcm)); mcd = ent_mcd(mcd, t.n); }
    mt_rac cont = rac_red(mcd, mcm);
    if (rac_signo(p->c[p->g]) < 0) cont = rac_neg(cont);
    pq *q = pq_nuevo(); *q = *p;
    for (int k = 0; k <= q->g; k++) rac_div(q->c[k], cont, &q->c[k]);
    mt_rac *rz = (mt_rac *)mt_mem(PG * sizeof(mt_rac)); int nr = pq_raices_rac(q, rz, PG);
    /* factores (q x - p)^m */
    mt_e *f = e_nary(E_PROD, nr + 3); int nf = 0;
    f->a[nf++] = e_num(cont);
    mt_e *vx = e_var(x);
    for (int i = 0; i < nr;) {
        int m = 1; while (i + m < nr && !rac_cmp(rz[i + m], rz[i])) m++;
        mt_e *lin = rac_es_cero(rz[i]) ? vx : S(e_resta(e_prod(e_num(rac_ent(rz[i].d)), vx), e_num(rac_ent(rz[i].n))));
        f->a[nf++] = m > 1 ? e_pot(lin, e_int(m)) : lin;
        i += m;
    }
    /* el resto del polinomio: dividido por los denominadores de las raices */
    mt_rac dd = rac_de(1, 1);
    for (int i = 0; i < nr; i++) dd = rac_mul(dd, rac_ent(rz[i].d));
    for (int k = 0; k <= q->g; k++) rac_div(q->c[k], dd, &q->c[k]);
    if (!(q->g == 0 && rac_eq_i(q->c[0], 1))) f->a[nf++] = pq_a_e(q, x);
    f->n = (uint16_t)nf;
    /* sin simplificar (si no, se vuelve a multiplicar): se ordena a mano */
    mt_e *r = f;
    if (nf == 2 && e_es(f->a[0], 1)) r = f->a[1];
    if (rac_eq_i(cont, 1) && nf > 2) { mt_e *t = e_nary(E_PROD, nf - 1); for (int i = 1; i < nf; i++) t->a[i - 1] = f->a[i]; r = t; }
    if (den && !e_es(den, 1)) r = e_prod(r, e_pot(den, e_int(-1)));
    return r;
}

/* ---------------------------------------------------------------- utilidades de las ordenes */
static mt_e *arg(mt_e *e, int i) { return i < e->n ? e->a[i] : 0; }
static const char *nombre_var(mt_e *a) { if (!a) return 0; if (a->t == E_VAR) return a->s; if (a->t == E_CONST && a->f == C_I) return "i"; if (a->t == E_CONST && a->f == C_E) return "e"; return 0; }
static mt_e *lista_o_una(mt_e *l) { return l; }
static mt_e *polinomio_div(mt_e *a, mt_e *b, const char *x)
{
    mt_e *ca[PG + 1], *cb[PG + 1]; int ga, gb;
    if (!e_poli(a, x, ca, &ga, PG) || !e_poli(b, x, cb, &gb, PG)) { mt_error("cociente pide dos polinomios"); return a; }
    pq *pa = pq_nuevo(), *pb = pq_nuevo(), *q = pq_nuevo(), *r = pq_nuevo();
    if (!pq_de(ca, ga, pa) || !pq_de(cb, gb, pb)) { mt_error("cociente pide coeficientes numericos"); return a; }
    if (pq_cero(pb)) { mt_error("division por cero"); return a; }
    pq_divmod(pa, pb, q, r);
    mt_e *l = e_lista(2); l->a[0] = pq_a_e(q, x); l->a[1] = pq_a_e(r, x);
    mt_anota("[cociente, resto]");
    return l;
}
static mt_e *tabla(mt_e *e)
{
    mt_e *f = S(e->a[0]); const char *x = nombre_var(e->a[1]);
    mt_e *a = S(e->a[2]), *b = S(e->a[3]), *h = e->n > 4 ? S(e->a[4]) : e_int(1);
    if (!x || a->t != E_NUM || b->t != E_NUM || h->t != E_NUM || rac_signo(h->q) <= 0) { mt_error("tabla(expresion, x, desde, hasta, paso)"); return e; }
    mt_e *l = e_lista(201); int n = 0;
    for (mt_rac t = a->q; rac_cmp(t, b->q) <= 0 && n < 201; t = rac_suma(t, h->q)) {
        int ok; mt_e *v = intenta(sust(f, x, e_num(t)), &ok);
        mt_e *par = e_lista(2); par->a[0] = e_num(t); par->a[1] = ok ? v : e_txt("indefinido");
        l->a[n++] = par;
    }
    l->n = (uint16_t)n;
    return l;
}
static mt_e *sustituye(mt_e *e)
{
    mt_e *f = S(e->a[0]);
    if (mt_err[0]) return e;
    if (e->n == 3 && nombre_var(e->a[1])) return S(sust(f, nombre_var(e->a[1]), S(e->a[2])));
    for (int i = 1; i < e->n; i++) {
        mt_e *c = e->a[i];
        if (c->t == E_LISTA) { for (int j = 0; j < c->n; j++) if (c->a[j]->t == E_IGUAL && nombre_var(c->a[j]->a[0])) f = sust(f, nombre_var(c->a[j]->a[0]), S(c->a[j]->a[1])); continue; }
        if (c->t != E_IGUAL || !nombre_var(c->a[0])) { mt_error("sustituye(expresion, x = valor, ...)"); return e; }
        f = sust(f, nombre_var(c->a[0]), S(c->a[1]));
    }
    return S(f);
}
static mt_e *vec(mt_e *a) { a = S(a); if (a->t != E_LISTA) { mt_error("hace falta un vector [a, b, c]"); } return a; }

/* ---------------------------------------------------------------- las ordenes */
mt_e *orden(mt_e *e)
{
    int f = e->f;
    mt_e *a0 = arg(e, 0);
    if (!a0 && f != F_IDENTIDAD) { mt_error("faltan argumentos"); return e; }
    switch (f) {
    case F_DERIVA: {
        mt_e *g = S(a0);
        const char *x = nombre_var(arg(e, 1));
        int64_t n = 1;
        if (arg(e, 1) && !x) { mt_e *t = S(e->a[1]); if (!e_es_int(t, &n)) { mt_error("deriva(expresion, x, orden)"); return e; } }
        if (arg(e, 2)) { mt_e *t = S(e->a[2]); if (!e_es_int(t, &n)) { const char *y = nombre_var(e->a[2]); if (!y) { mt_error("el orden de la derivada debe ser un entero"); return e; } g = deriva(g, x ? x : var_principal(g, 0)); x = y; n = 1; } }
        if (!x) x = var_principal(g, 0);
        if (n < 0 || n > 50) { mt_error("orden de derivada entre 0 y 50"); return e; }
        for (int64_t i = 0; i < n && !mt_err[0]; i++) g = deriva(g, x);
        return g;
    }
    case F_INTEGRA: {
        mt_e *g = S(a0);
        const char *x = nombre_var(arg(e, 1));
        if (arg(e, 1) && !x) { mt_error("integra(expresion, x) o integra(expresion, x, a, b)"); return e; }
        if (!x) x = var_principal(g, 0);
        if (e->n == 4) return integral_def(g, x, S(e->a[2]), S(e->a[3]));
        if (e->n == 3) { mt_error("la integral definida necesita los dos limites: integra(f, x, a, b)"); return e; }
        mt_e *F = primitiva(g, x);
        if (!F) { if (!mt_err[0]) mt_error("no encuentro una primitiva elemental (puedo calcular la integral definida numericamente)"); return e; }
        return F;
    }
    case F_RESUELVE: {
        mt_e *ec = a0, *vs = arg(e, 1);
        if (ec->t == E_LISTA) {
            int n = ec->n; mt_e *fs[24]; if (n > 24) { mt_error("demasiadas ecuaciones"); return e; }
            for (int i = 0; i < n; i++) fs[i] = ec->a[i]->t == E_IGUAL ? S(e_resta(ec->a[i]->a[0], ec->a[i]->a[1])) : S(ec->a[i]);
            const char *v[24]; int nv = 0;
            if (vs && vs->t == E_LISTA) { for (int i = 0; i < vs->n && nv < 24; i++) { const char *s = nombre_var(vs->a[i]); if (!s) { mt_error("las incognitas deben ser letras"); return e; } v[nv++] = s; } }
            else if (vs && nombre_var(vs)) v[nv++] = nombre_var(vs);
            else { for (int i = 0; i < n; i++) e_vars(fs[i], v, &nv, 24); }
            if (mt_err[0]) return e;
            mt_e *r = resuelve_sis(fs, n, v, nv, 0);
            if (!r) { if (!mt_err[0]) mt_error("no se resolver ese sistema"); return e; }
            if (r->n == 1) return r->a[0];
            return r;
        }
        mt_e *g = ec->t == E_IGUAL ? S(e_resta(ec->a[0], ec->a[1])) : S(ec);
        const char *x = nombre_var(vs);
        if (vs && !x) { mt_error("la incognita debe ser una letra"); return e; }
        if (!x) x = var_principal(g, 0);
        mt_e *r = resuelve_una(g, x);
        if (!r) { if (!mt_err[0]) mt_error("no se resolver esa ecuacion"); return e; }
        mt_e *o = e_lista(r->n);
        for (int i = 0; i < r->n; i++) o->a[i] = r->a[i]->t == E_TXT ? r->a[i] : e_igual(e_var(x), r->a[i]);
        if (!r->n) mt_anota("no tiene solucion real");
        return lista_o_una(o);
    }
    case F_SIMPLIFICA: return simplifica(a0);
    case F_EXPANDE: return expande(a0);
    case F_FACTORIZA: {
        mt_e *g = S(a0);
        if (g->t == E_NUM && rac_es_ent(g->q)) { struct fac *F = (struct fac *)mt_mem(sizeof *F); if (rac_es_cero(g->q)) return g; factoriza_ent(g->q.n, F); return fac_txt(g->q.n, F); }
        if (g->t == E_NUM) { mt_error("factoriza pide un entero o un polinomio"); return e; }
        return factoriza_poli(g);
    }
    case F_FACTORES: {
        mt_e *g = S(a0);
        if (g->t != E_NUM || !rac_es_ent(g->q) || rac_es_cero(g->q)) { mt_error("factores pide un entero distinto de 0"); return e; }
        struct fac *F = (struct fac *)mt_mem(sizeof *F); factoriza_ent(g->q.n, F); return fac_txt(g->q.n, F);
    }
    case F_DIVISORES: {
        mt_e *g = S(a0);
        if (g->t != E_NUM || !rac_es_ent(g->q) || rac_es_cero(g->q)) { mt_error("divisores pide un entero distinto de 0"); return e; }
        struct fac *F = (struct fac *)mt_mem(sizeof *F); factoriza_ent(g->q.n, F);
        if (F->incompleta) { mt_error("no he podido factorizar el numero"); return e; }
        int64_t total = 1; for (int i = 0; i < F->n; i++) total *= F->e[i] + 1;
        if (total > 5000) { mt_error("tiene demasiados divisores para listarlos"); return e; }
        mt_ent *d = (mt_ent *)mt_mem((uint32_t)total * sizeof(mt_ent)); int nd = 1; d[0] = ent_de(1);
        for (int i = 0; i < F->n; i++) { int base = nd; mt_ent pk = ent_de(1); for (int k = 1; k <= F->e[i]; k++) { pk = ent_mul(pk, F->p[i]); for (int j = 0; j < base; j++) d[nd++] = ent_mul(d[j], pk); } }
        for (int i = 1; i < nd; i++) { mt_ent x = d[i]; int j = i; while (j > 0 && ent_cmp(d[j - 1], x) > 0) { d[j] = d[j - 1]; j--; } d[j] = x; }
        mt_e *l = e_lista(nd); for (int i = 0; i < nd; i++) l->a[i] = e_num(rac_ent(d[i]));
        return l;
    }
    case F_ESPRIMO: {
        mt_e *g = S(a0);
        if (g->t != E_NUM || !rac_es_ent(g->q)) { mt_error("esprimo pide un entero"); return e; }
        int seg; int p = rac_signo(g->q) > 0 && es_primo(g->q.n, &seg);
        if (p && !seg) mt_anota("primo con probabilidad altisima (Miller-Rabin)");
        return e_txt(p ? "verdadero" : "falso");
    }
    case F_SIGPRIMO: {
        mt_e *g = S(a0);
        if (g->t != E_NUM) { mt_error("sigprimo pide un numero"); return e; }
        mt_ent n = rac_suelo(g->q).n; n = ent_suma(n, ent_de(1));
        if (ent_cmp(n, ent_de(2)) < 0) return e_int(2);
        for (int i = 0; i < 100000; i++) { int s; if (es_primo(n, &s)) return e_num(rac_ent(n)); n = ent_suma(n, ent_de(1)); }
        mt_error("no lo he encontrado"); return e;
    }
    case F_MODPOT: {
        mt_e *a = S(e->a[0]), *b = S(e->a[1]), *m = S(e->a[2]);
        if (a->t != E_NUM || b->t != E_NUM || m->t != E_NUM || !rac_es_ent(a->q) || !rac_es_ent(b->q) || !rac_es_ent(m->q) || rac_signo(b->q) < 0 || rac_signo(m->q) <= 0) { mt_error("modpot(a, b, m) pide enteros con b >= 0 y m > 0"); return e; }
        return e_num(rac_ent(modpot(a->q.n, b->q.n, m->q.n)));
    }
    case F_DET: { mt_e *m = S(a0); return S(mt_det(m)); }
    case F_INVERSA: { mt_e *m = S(a0); return mt_matinv(m); }
    case F_TRASPUESTA: return traspuesta(S(a0));
    case F_RANGO: { int r = mt_rango(S(a0)); return e_int(r); }
    case F_AUTOVAL: return autovalores(S(a0));
    case F_IDENTIDAD: { mt_e *n = a0 ? S(a0) : e_int(3); int64_t k; if (!e_es_int(n, &k) || k < 1 || k > 24) { mt_error("identidad(n) con n entre 1 y 24"); return e; } mt_e *r = e_lista((int)k); for (int i = 0; i < k; i++) { r->a[i] = e_lista((int)k); for (int j = 0; j < k; j++) r->a[i]->a[j] = e_int(i == j); } return r; }
    case F_PRODESC: { mt_e *u = vec(a0), *v = vec(e->a[1]); if (mt_err[0]) return e; if (u->n != v->n) { mt_error("los vectores no tienen el mismo tamano"); return e; } mt_e *s = e_nary(E_SUMA, u->n); for (int i = 0; i < u->n; i++) s->a[i] = e_prod(u->a[i], v->a[i]); return S(s); }
    case F_PRODVECT: {
        mt_e *u = vec(a0), *v = vec(e->a[1]); if (mt_err[0]) return e;
        if (u->n != 3 || v->n != 3) { mt_error("el producto vectorial pide vectores de 3 componentes"); return e; }
        mt_e *r = e_lista(3);
        r->a[0] = resta2(e_prod(u->a[1], v->a[2]), e_prod(u->a[2], v->a[1]));
        r->a[1] = resta2(e_prod(u->a[2], v->a[0]), e_prod(u->a[0], v->a[2]));
        r->a[2] = resta2(e_prod(u->a[0], v->a[1]), e_prod(u->a[1], v->a[0]));
        return r;
    }
    case F_NORMA: { mt_e *u = vec(a0); if (mt_err[0]) return e; mt_e *s = e_nary(E_SUMA, u->n); for (int i = 0; i < u->n; i++) s->a[i] = e_pot(u->a[i], e_int(2)); return S(e_pot(s, e_frac(1, 2))); }
    case F_APROX: {
        mt_e *g = S(a0);
        if (arg(e, 1)) { mt_e *d = S(e->a[1]); int64_t k; if (!e_es_int(d, &k)) { mt_error("aprox(expresion, cifras)"); return e; } return aprox_cifras(g, (int)k); }
        return aprox(g);
    }
    case F_FRACCION: return fraccion(S(a0));
    case F_NUMERADOR: case F_DENOMINADOR: {
        mt_e *g = S(a0);
        if (g->t == E_NUM) return e_num(rac_ent(f == F_NUMERADOR ? g->q.n : g->q.d));
        mt_e *den; mt_e *num = mt_junta(g, var_principal(g, 0), &den);
        return f == F_NUMERADOR ? num : den;
    }
    case F_SUSTITUYE: return sustituye(e);
    case F_TAYLOR: {
        mt_e *g = S(a0); const char *x = nombre_var(arg(e, 1)); if (!x) x = var_principal(g, 0);
        mt_e *a = arg(e, 2) ? S(e->a[2]) : e_int(0);
        int64_t n = 5; if (arg(e, 3)) { mt_e *t = S(e->a[3]); if (!e_es_int(t, &n) || n < 0 || n > 30) { mt_error("el orden de taylor debe estar entre 0 y 30"); return e; } }
        return taylor(g, x, a, (int)n);
    }
    case F_LIMITE: {
        mt_e *g = S(a0), *a1 = e->a[1], *pa = arg(e, 2);
        const char *x; mt_e *a;
        int lado = 0; int idx_lado = 3;
        if (a1->t == E_IGUAL && nombre_var(a1->a[0])) { x = nombre_var(a1->a[0]); a = S(a1->a[1]); idx_lado = 2; }
        else { x = nombre_var(a1); if (!x || !pa) { mt_error("limite(expresion, x, a) o limite(expresion, x = a)"); return e; } a = S(pa); }
        mt_e *lz = arg(e, idx_lado);
        if (lz) {
            const char *s = nombre_var(lz);
            mt_e *t = S(lz); int64_t v;
            if (s && (s[0] == 'd' || s[0] == 'r')) lado = 1;            /* derecha / right */
            else if (s && (s[0] == 'i' || s[0] == 'l')) lado = -1;      /* izquierda / left */
            else if (e_es_int(t, &v)) lado = v > 0 ? 1 : v < 0 ? -1 : 0;
        }
        return limite(g, x, a, lado);
    }
    case F_SUMATORIO: case F_PRODUCTORIO: {
        if (e->n != 4 && e->n != 3) { mt_error("sumatorio(expresion, k, desde, hasta)"); return e; }
        mt_e *g = a0, *k1 = e->a[1], *a, *b; const char *k;
        if (e->n == 3 && k1->t == E_IGUAL) { k = nombre_var(k1->a[0]); a = k1->a[1]; b = e->a[2]; }
        else { k = nombre_var(k1); a = arg(e, 2); b = arg(e, 3); }
        if (!k || !a || !b) { mt_error("sumatorio(expresion, k, desde, hasta)"); return e; }
        if (!scmp(k, "i")) g = sust(g, "i", e_var("i"));
        if (!scmp(k, "e")) g = sust(g, "e", e_var("e"));
        return sumatorio(S(g), k, S(a), S(b), f == F_PRODUCTORIO);
    }
    case F_EDO: return edo(e);
    case F_RAICES: {
        mt_e *g = a0->t == E_IGUAL ? S(e_resta(a0->a[0], a0->a[1])) : S(a0);
        const char *x = nombre_var(arg(e, 1)); if (!x) x = var_principal(g, 0);
        mt_e *c[PG + 1]; int gr;
        if (!e_poli(g, x, c, &gr, PG)) { mt_error("raices pide un polinomio"); return e; }
        f64 *a = (f64 *)mt_mem((PG + 1) * sizeof(f64)); for (int k = 0; k <= gr; k++) if (!num_valor(c[k], &a[k])) { mt_error("raices pide coeficientes numericos"); return e; }
        if (gr < 1) return e_lista(0);
        cx *z = (cx *)mt_mem(PG * sizeof(cx)); if (dk(a, gr, z)) { mt_error("no converge"); return e; }
        mt_e *l = e_lista(gr); for (int k = 0; k < gr; k++) l->a[k] = complejo(z[k]);
        mt_e *ord = raices_poli(c, gr, 0); (void)ord;
        for (int i = 1; i < gr; i++) { mt_e *t = l->a[i]; int j = i; while (j > 0 && cmp_raiz(l->a[j - 1], t) > 0) { l->a[j] = l->a[j - 1]; j--; } l->a[j] = t; }
        return l;
    }
    case F_TABLA: return tabla(e);
    case F_GRAFICA: return mt_grafica(e);   /* SOMA_376_GRAFICAS */
    case F_GRADOS: return S(e_prod(a0, e_div(e_int(180), e_const(C_PI))));
    case F_RADIANES: return S(e_prod(a0, e_div(e_const(C_PI), e_int(180))));
    case F_COCIENTE: { mt_e *a = S(a0), *b = S(e->a[1]); const char *x = nombre_var(arg(e, 2)); if (!x) x = var_principal(e_suma(a, b), 0); return polinomio_div(a, b, x); }
    case F_EXCEL: {
        if (a0->t == E_TXT && e->n == 1 && !e->s) { mt_e *r = mt_excel_expr(e); if (r) return r; if (!mt_err[0]) mt_error("la hoja no ha podido calcularlo"); return e; }
        mt_e *g = e_nary(E_FUN, e->n); g->f = F_EXCEL; g->s = e->s;
        for (int i = 0; i < e->n; i++) g->a[i] = S(e->a[i]);
        if (e_es_cte(g)) { mt_e *r = mt_excel_expr(g); if (r) return r; }
        return g;
    }
    }
    mt_error("orden desconocida");
    return e;
}
