/* SOMA_1136_WEBGL: del arbol a operaciones sobre escalares. Las funciones se copian en cada llamada, los bucles de vueltas contadas se desenrollan y
 * cada valor se escribe una sola vez; lo que va dentro de un if se calcula con la mascara de los carriles que entran. Incluido en sl.c */
enum { VC, VT, VU, VE, VH };                                               /* constante, resultado, uniforme, entrada, sitio fijo (se reescribe) */
struct vl { uint8_t k, un; uint32_t v; int def; };                         /* un: solo depende de constantes y uniformes */
struct gi { uint16_t op, x; int d, a, b, c; uint32_t imm; };
struct wl { int *p, ant; };
struct cs { uint32_t h; int ant, v; };
struct ctx { int *ret, *rv; int cm0; };                                     /* funcion que se esta copiando */
struct bu { int cont, brk, sw; struct bu *ant; };                          /* lo que han salido por continue y por break; sw: es un switch. Todo lo que se apunta en el diario vive en el arena */
struct cg {
    struct vl *v; int nv, cv; struct gi *i; int ni, ci; uint32_t *ax; int na, ca; struct wl *w; int nw, cw; struct cs *cs; int ncs, ccs; int *cab;
    int cm, mata, prof, bucles; struct ctx f; struct bu *bu; int cte0, cte1, todo; int unif[4096], ent[1024]; int nsalto;
};
#define G (S->g)
static int crece(struct sl *S, void *pp, int *cap, int n, size_t t)
{
    if (n < *cap) return 1; void **p = (void **)pp; int c = *cap ? *cap * 2 : 1024; while (c <= n) c *= 2;
    if (c > 1 << 21) { if (!S->mal) falla(S, 0, "", "shader too complex"); return 0; }
    void *q = kmalloc((size_t)c * t); if (!q) { S->mal = 2; return 0; } if (*p) { memcpy(q, *p, (size_t)*cap * t); kfree(*p); } *p = q; *cap = c; return 1;
}
static int val(struct sl *S, int k, uint32_t v, int un, int def) { if (!crece(S, &G->v, &G->cv, G->nv, sizeof *G->v)) return 0; struct vl *q = &G->v[G->nv]; q->k = (uint8_t)k; q->v = v; q->un = (uint8_t)un; q->def = def; return G->nv++; }
static uint32_t hsh(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { uint32_t h = a * 0x9E3779B1u ^ b; h = (h ^ h >> 15) * 0x85EBCA77u ^ c; h = (h ^ h >> 13) * 0xC2B2AE3Du ^ d; h ^= h >> 16; h *= 0x27D4EB2Fu; return h ^ h >> 14; }
#define NCAB 8192
static void cs_pon(struct sl *S, uint32_t h, int v) { if (!crece(S, &G->cs, &G->ccs, G->ncs, sizeof *G->cs)) return; struct cs *c = &G->cs[G->ncs]; c->h = h; c->v = v; c->ant = G->cab[h & (NCAB - 1)]; G->cab[h & (NCAB - 1)] = G->ncs++; }
static void cs_quita(struct sl *S, int n) { while (G->ncs > n) { struct cs *c = &G->cs[--G->ncs]; G->cab[c->h & (NCAB - 1)] = c->ant; } }
static int cte(struct sl *S, uint32_t u)
{
    uint32_t h = hsh(77777, u, 0, 0); for (int k = G->cab[h & (NCAB - 1)]; k >= 0; k = G->cs[k].ant) if (G->cs[k].h == h && G->v[G->cs[k].v].k == VC && G->v[G->cs[k].v].v == u) return G->cs[k].v;
    int v = val(S, VC, u, 1, -1); cs_pon(S, h, v); return v;
}
static int ctf(struct sl *S, float f) { return cte(S, fb(f)); }
static int es_c(struct sl *S, int v, uint32_t u) { return G->v[v].k == VC && G->v[v].v == u; }
static int uni(struct sl *S, int slot)
{
    if (slot < 4096 && G->unif[slot] > 0) return G->unif[slot] - 1; int v = val(S, VU, (uint32_t)slot, 1, -1); if (slot < 4096) G->unif[slot] = v + 1; return v;
}
static int entr(struct sl *S, int slot) { if (G->ent[slot] > 0) return G->ent[slot] - 1; int v = val(S, VE, (uint32_t)slot, 0, -1); G->ent[slot] = v + 1; return v; }
static struct gi *ins(struct sl *S, int op, int d, int a, int b, int c, uint32_t imm) { static struct gi nada; if (!crece(S, &G->i, &G->ci, G->ni, sizeof *G->i)) return &nada; struct gi *q = &G->i[G->ni++]; q->op = (uint16_t)op; q->x = 0; q->d = d; q->a = a; q->b = b; q->c = c; q->imm = imm; return q; }
static int nargs(int op) { return op == OP_MAD || op == OP_SEL ? 3 : (op >= OP_ADD && op <= OP_DIV) || op == OP_MIN || op == OP_MAX || op == OP_POW || op == OP_ATAN2 || (op >= OP_FLT && op <= OP_FNE) || (op >= OP_IADD && op <= OP_UMOD) || (op >= OP_IMIN && op <= OP_UMAX) || (op >= OP_ILT && op <= OP_ANDN) || (op >= OP_SHL && op <= OP_USHR) || op == OP_F2H ? 2 : 1; }
static uint32_t pliega(int op, uint32_t a, uint32_t b, uint32_t c)
{
    static uint32_t r[4 * SL_N] __attribute__((aligned(64))); for (int i = 0; i < 8; i++) { r[i] = a; r[SL_N + i] = b; r[2 * SL_N + i] = c; }
    struct sl_in q = { (uint16_t)op, 3, 0, 1, 2, 0, 0 }; struct sl_ej e; memset(&e, 0, sizeof e); e.r = r; sl_corre4(0, &e, &q, 1, 8); return r[3 * SL_N];
}
static int em(struct sl *S, int op, int a, int b, int c)
{
    if (S->mal) return 0; const int n = nargs(op); struct vl *V = G->v; if (n < 2) b = G->cte0; if (n < 3) c = G->cte0; V = G->v;
    const int ca = V[a].k == VC, cb = V[b].k == VC, cc = V[c].k == VC; const uint32_t A = V[a].v, B = V[b].v, UNO = 0x3F800000u;
    if (ca && cb && cc) return cte(S, pliega(op, A, B, V[c].v));
    switch (op) {
    case OP_ADD: if (ca && A == 0) return b; if (cb && B == 0) return a; break;
    case OP_SUB: if (cb && B == 0) return a; break;
    case OP_MUL: if (ca && A == UNO) return b; if (cb && B == UNO) return a; if ((ca && A == 0) || (cb && B == 0)) return cte(S, 0); break;
    case OP_DIV: if (cb && B == UNO) return a; if (cb && B && (B & 0x7FFFFF) == 0 && (B >> 23 & 255) > 2 && (B >> 23 & 255) < 252) return em(S, OP_MUL, a, cte(S, (B & 0x80000000u) | ((254 - (B >> 23 & 255)) << 23)), 0); break;
    case OP_SEL: if (ca) return A ? b : c; if (b == c) return b; if (es_c(S, b, 0xFFFFFFFFu) && es_c(S, c, 0)) return a; break;
    case OP_AND: if (ca) { if (!A) return a; if (A == 0xFFFFFFFFu) return b; } if (cb) { if (!B) return b; if (B == 0xFFFFFFFFu) return a; } if (a == b) return a; break;
    case OP_OR: if (ca) { if (!A) return b; if (A == 0xFFFFFFFFu) return a; } if (cb) { if (!B) return a; if (B == 0xFFFFFFFFu) return b; } if (a == b) return a; break;
    case OP_ANDN: if (cb && !B) return a; if (cb && B == 0xFFFFFFFFu) return cte(S, 0); if (ca && A == 0xFFFFFFFFu) return em(S, OP_NOT, b, 0, 0); if (ca && !A) return a; if (a == b) return cte(S, 0); break;
    case OP_NOT: if (V[a].k == VT && G->i[V[a].def].op == OP_NOT) return G->i[V[a].def].a; break;
    case OP_NEG: if (V[a].k == VT && G->i[V[a].def].op == OP_NEG) return G->i[V[a].def].a; break;
    case OP_IADD: if (ca && !A) return b; if (cb && !B) return a; break; case OP_ISUB: if (cb && !B) return a; break; case OP_IMUL: if (ca && A == 1) return b; if (cb && B == 1) return a; break;
    }
    if ((op == OP_ADD || op == OP_MUL || op == OP_IADD || op == OP_IMUL || op == OP_AND || op == OP_OR) && a > b) { int t = a; a = b; b = t; }
    uint32_t h = hsh((uint32_t)op, (uint32_t)a, (uint32_t)b, (uint32_t)c);
    for (int k = G->cab[h & (NCAB - 1)]; k >= 0; k = G->cs[k].ant) if (G->cs[k].h == h) { int v = G->cs[k].v; if (G->v[v].k != VT) continue; const struct gi *q = &G->i[G->v[v].def]; if (q->op == op && q->a == a && q->b == b && q->c == c && q->d == v) return v; }
    int un = V[a].un && V[b].un && V[c].un, d = val(S, VT, 0, un, G->ni); ins(S, op, d, a, b, c, 0); cs_pon(S, h, d); return d;
}
#define E1(o, a) em(S, o, a, 0, 0)
#define E2(o, a, b) em(S, o, a, b, 0)
#define ADD(a, b) E2(OP_ADD, a, b)
#define SUB(a, b) E2(OP_SUB, a, b)
#define MUL(a, b) E2(OP_MUL, a, b)
/* ---- escribir: con mascara si hay carriles de fuera que deben quedarse como estaban */
static void ata(struct sl *S, int *p, int v) { if (*p == v || S->mal) return; if (!crece(S, &G->w, &G->cw, G->nw, sizeof *G->w)) return; G->w[G->nw].p = p; G->w[G->nw++].ant = *p; *p = v; }
static void pon(struct sl *S, struct va *v, int i, int nv) { if (G->cm != G->todo && v->dm != G->cm && v->dm != -2) nv = em(S, OP_SEL, G->cm, nv, v->b[i]); ata(S, &v->b[i], nv); }
static void vuelve(struct sl *S, int nw) { while (G->nw > nw) { G->nw--; *G->w[G->nw].p = G->w[G->nw].ant; } }
static int *enteros(struct sl *S, int n) { return (int *)al(S, (uint32_t)(n + 1) * 4u); }
static void nace(struct sl *S, struct va *v)
{
    int *b = enteros(S, v->tam); for (int i = 0; i < v->tam; i++) b[i] = G->cte0; v->b = b; v->dm = G->cm;
}
static int es_var(struct va *v) { return v->cal == Q_LOCAL || v->cal == Q_PARAM || v->cal == Q_SAL || v->cal == Q_ESP || v->cal == Q_CONST; }
/* saltar un trozo si no entra ningun carril */
struct salto { int i, w, cs, m; };
static struct salto salta(struct sl *S, int m) { struct salto s = { -1, G->nw, G->ncs, m }; if (G->v[m].k != VC) { s.i = G->ni; ins(S, OP_SALTA, -1, m, 0, 0, 0); } return s; }
static void junta(struct sl *S, struct salto s, int pesa)
{
    if (s.i < 0 || S->mal) return; int n = 0, tex = 0; for (int k = s.i + 1; k < G->ni; k++) { const struct gi *q = &G->i[k]; if (q->op >= OP_TEX) tex = 1; if (q->op != OP_NOP && !(q->op < OP_PURAS && q->d >= 0 && G->v[q->d].un)) n++; }
    if (!tex && n < pesa) { G->i[s.i].op = OP_NOP; return; }
    cs_quita(S, s.cs); const int f = G->ni; ins(S, OP_FINSALTO, -1, 0, 0, 0, 0); G->i[s.i].imm = (uint32_t)G->ni; G->nsalto++;
    /* si se salta, lo que cambio dentro vale lo de antes */
    for (int k = s.w; k < G->nw && !S->mal; k++) {
        int *p = G->w[k].p, cur = *p, ant = G->w[k].ant, rep = 0; if (cur < 0 || ant < 0 || cur == ant || G->v[cur].k != VT || G->v[cur].un || G->v[cur].def < s.i) continue;
        if (k - s.w < 64) { for (int q = s.w; q < k; q++) if (G->w[q].p == p) rep = 1; } else { for (int q = f + 1; q < G->ni; q++) if (G->i[q].d == cur) rep = 1; if (!rep) for (int q = k - 64; q < k; q++) if (G->w[q].p == p) rep = 1; if (!rep) for (int q = s.w; q < k; q++) if (G->w[q].p == p) { rep = 1; break; } }
        if (!rep) ins(S, OP_MOV, cur, ant, 0, 0, 1);
    }
    G->i[f].imm = (uint32_t)G->ni; ins(S, OP_NOP, -1, 0, 0, 0, 0);
}
/* ---- lugares: variable + escalares, con indices que no se saben */
struct niv { int v, paso, n; };
struct lug { struct va *v; struct gn *raiz; int *ix, n; struct niv d[6]; int nd; int *tmp, ntmp; };
static void ev(struct sl *S, struct gn *n, int *o);
static int ev1(struct sl *S, struct gn *n) { int *o = enteros(S, sl_tam(S->P, n->t)); ev(S, n, o); return o[0]; }
static void lugar(struct sl *S, struct gn *n, struct lug *l)
{
    if (n->op == N_VAR) { memset(l, 0, sizeof *l); l->v = n->v; l->n = n->v->tam; l->ix = enteros(S, l->n); for (int i = 0; i < l->n; i++) l->ix[i] = i; return; }
    if (n->op != N_CAMPO && n->op != N_IDX && n->op != N_SWZ) { memset(l, 0, sizeof *l); l->n = l->ntmp = sl_tam(S->P, n->t); l->tmp = enteros(S, l->n); ev(S, n, l->tmp); l->ix = enteros(S, l->n); for (int i = 0; i < l->n; i++) l->ix[i] = i; return; }
    /* sin escribir la lista entera de una variable grande: primero la base */
    lugar(S, n->a, l); if (S->mal) return;
    if (n->op == N_CAMPO) { l->ix += n->k; l->n = sl_tam(S->P, n->t); return; }
    if (n->op == N_SWZ) { int *q = enteros(S, 4); for (int i = 0; i < n->t.r; i++) q[i] = l->ix[(n->k >> (2 * i)) & 3]; l->ix = q; l->n = n->t.r; return; }
    int t = sl_tam(S->P, n->t), i = ev1(S, n->b); if (n->k < 1 || t < 1) { l->n = t; return; }
    if (G->v[i].k == VC) { int k = (int)G->v[i].v; if (k < 0) k = 0; if (k >= n->k) k = n->k - 1; l->ix += k * t; l->n = t; return; }
    /* el indice se queda dentro de la lista */
    i = em(S, OP_IMAX, em(S, OP_IMIN, i, cte(S, (uint32_t)(n->k - 1)), 0), G->cte0, 0);
    int paso = n->k > 1 ? l->ix[t] - l->ix[0] : 0; if (l->nd < 6) { l->d[l->nd].v = i; l->d[l->nd].paso = paso; l->d[l->nd].n = n->k; l->nd++; } l->n = t;
}
static int comp(struct sl *S, struct lug *l, int k)                       /* un escalar, sin indices por saber */
{
    if (l->tmp) return l->tmp[k]; struct va *v = l->v;
    if (v->cal == Q_UNI) { if (v->bloque >= 0) S->P->bl[v->bloque].usado = 1; else if (v->idx >= 0) S->P->uni[v->idx].usado = 1; return uni(S, v->slot + k); }
    if (v->cal == Q_ENT) { if (v->esp) return entr(S, 1000 + (v->esp == ES_FC ? SI_FRAGX : v->esp == ES_FR ? SI_FRENTE : v->esp == ES_PC ? SI_PUNTOX : v->esp == ES_VI ? SI_VERT : SI_INST) + k); if (v->idx >= 0) S->P->ent[v->idx].usado = 1; if (v->slot + k >= 900) { falla(S, v->lin, v->id->s, "too many inputs"); return 0; } return entr(S, v->slot + k); }
    if (!v->b) { if (v->cal == Q_CONST && v->ini) { int cm = G->cm; G->cm = G->todo; int *b = enteros(S, v->tam); ev(S, v->ini, b); G->cm = cm; v->b = b; } else nace(S, v); }
    if (v->cal == Q_CONST) return v->b[k]; return v->b[k] < 0 ? G->cte0 : v->b[k];
}
static int aux(struct sl *S, int n) { while (G->na + n >= G->ca) if (!crece(S, &G->ax, &G->ca, G->na + n, 4)) return 0; int k = G->na; memset(G->ax + k, 0, (size_t)n * 4); G->na += n; return k; }
static void lee(struct sl *S, struct lug *l, int *o)
{
    if (!l->nd) { for (int i = 0; i < l->n; i++) o[i] = comp(S, l, l->ix[i]); return; }
    /* desplazamiento = suma de indice * paso; el conjunto va de 0 a tot */
    int off = G->cte0, tot = 1, un = 1; for (int i = 0; i < l->nd; i++) { off = em(S, OP_IADD, off, em(S, OP_IMUL, l->d[i].v, cte(S, (uint32_t)l->d[i].paso), 0), 0); tot += l->d[i].paso * (l->d[i].n - 1); }
    un = G->v[off].un;
    if (l->v && l->v->cal == Q_UNI) { (void)comp(S, l, l->ix[0]); for (int i = 0; i < l->n; i++) { int d = val(S, VT, 0, un, G->ni); ins(S, OP_LDU, d, off, G->cte0, G->cte0, (uint32_t)(l->v->slot + l->ix[i]))->x = (uint16_t)(tot > 65535 ? 65535 : tot); o[i] = d; } return; }
    int paso = l->d[l->nd - 1].paso; if (l->nd == 1 && paso > 1) { /* solo hacen falta los del paso */
        int n = l->d[0].n; for (int i = 0; i < l->n; i++) { int ax = aux(S, n), ig = 1; for (int k = 0; k < n; k++) { int c = comp(S, l, l->ix[i] + k * paso); G->ax[ax + k] = (uint32_t)c; ig &= c == (int)G->ax[ax]; } if (ig) { o[i] = (int)G->ax[ax]; continue; } int d = val(S, VT, 0, 0, G->ni); ins(S, OP_LDX, d, l->d[0].v, G->cte0, G->cte0, (uint32_t)ax)->x = (uint16_t)n; o[i] = d; } return; }
    for (int i = 0; i < l->n; i++) { int ax = aux(S, tot); for (int k = 0; k < tot; k++) { int c = comp(S, l, l->ix[i] + k); G->ax[ax + k] = (uint32_t)c; } int d = val(S, VT, 0, 0, G->ni); ins(S, OP_LDX, d, off, G->cte0, G->cte0, (uint32_t)ax)->x = (uint16_t)(tot > 65535 ? 65535 : tot); o[i] = d; }
}
static void guarda(struct sl *S, struct lug *l, const int *v)
{
    if (!l->v || !es_var(l->v)) return; if (!l->v->b) nace(S, l->v);
    if (!l->nd) { for (int i = 0; i < l->n; i++) pon(S, l->v, l->ix[i], v[i]); return; }
    int q[6] = { 0 };
    for (;;) {
        int m = G->todo, off = 0; for (int i = 0; i < l->nd; i++) { m = em(S, OP_AND, m, em(S, OP_IEQ, l->d[i].v, cte(S, (uint32_t)q[i]), 0), 0); off += q[i] * l->d[i].paso; }
        for (int i = 0; i < l->n; i++) { int k = l->ix[i] + off; pon(S, l->v, k, em(S, OP_SEL, m, v[i], l->v->b[k])); }
        int i = l->nd - 1; while (i >= 0 && ++q[i] >= l->d[i].n) q[i--] = 0; if (i < 0 || S->mal) break;
    }
}
/* ---- expresiones */
static int conv(struct sl *S, int v, int de, int a)                       /* de una base a otra */
{
    if (de == a) return v;
    if (a == SB_FLOAT) return E1(de == SB_INT ? OP_I2F : de == SB_UINT ? OP_U2F : OP_B2F, v);
    if (a == SB_BOOL) return de == SB_FLOAT ? E2(OP_FNE, v, G->cte0) : E2(OP_INE, v, G->cte0);
    if (de == SB_BOOL) return E1(OP_B2I, v); if (de == SB_FLOAT) return E1(a == SB_INT ? OP_F2I : OP_F2U, v); return v;
}
static int punto(struct sl *S, const int *a, const int *b, int n) { int r = MUL(a[0], b[0]); for (int i = 1; i < n; i++) r = ADD(r, MUL(a[i], b[i])); return r; }
static int bases(struct sl *S, struct sl_ty t, int *b)                    /* la base de cada escalar */
{
    int n = 0, m = t.n > 0 ? t.n : 1; for (int k = 0; k < m; k++) if (t.b == SB_STRUCT) { const struct sl_st *s = &S->P->st[t.s]; for (int i = 0; i < s->nc; i++) n += bases(S, s->c[i].t, b ? b + n : 0); } else for (int i = 0; i < t.c * t.r; i++) { if (b) b[n] = t.b; n++; } return n;
}
static int igual(struct sl *S, struct sl_ty t, const int *a, const int *b) { int n = sl_tam(S->P, t), *q = enteros(S, n), r = G->todo; bases(S, t, q); for (int i = 0; i < n; i++) r = E2(OP_AND, r, E2(q[i] == SB_FLOAT ? OP_FEQ : OP_IEQ, a[i], b[i])); return r; }
static int oper(struct sl *S, uint32_t o, int b, int x, int y)
{
    int f = b == SB_FLOAT, u = b == SB_UINT;
    switch (o) {
    case '+': return E2(f ? OP_ADD : OP_IADD, x, y); case '-': return E2(f ? OP_SUB : OP_ISUB, x, y); case '*': return E2(f ? OP_MUL : OP_IMUL, x, y); case '/': return E2(f ? OP_DIV : u ? OP_UDIV : OP_IDIV, x, y); case '%': return E2(u ? OP_UMOD : OP_IMOD, x, y);
    case '&': return E2(OP_AND, x, y); case '|': return E2(OP_OR, x, y); case '^': return E2(OP_XOR, x, y); case O2('<', '<'): return E2(OP_SHL, x, y); case O2('>', '>'): return E2(u ? OP_USHR : OP_SHR, x, y);
    case '<': return E2(f ? OP_FLT : u ? OP_ULT : OP_ILT, x, y); case '>': return E2(f ? OP_FLT : u ? OP_ULT : OP_ILT, y, x); case O2('<', '='): return E2(f ? OP_FLE : u ? OP_ULE : OP_ILE, x, y); case O2('>', '='): return E2(f ? OP_FLE : u ? OP_ULE : OP_ILE, y, x);
    } return x;
}
static void bin(struct sl *S, uint32_t o, struct sl_ty ta, const int *a, struct sl_ty tb, const int *b, struct sl_ty t, int *r)
{
    int ea = ta.c * ta.r == 1, eb = tb.c * tb.r == 1, n = t.c * t.r;
    if (o == O2('=', '=')) { r[0] = igual(S, ta, a, b); return; } if (o == O2('!', '=')) { r[0] = E1(OP_NOT, igual(S, ta, a, b)); return; } if (o == O2('^', '^')) { r[0] = E2(OP_XOR, a[0], b[0]); return; }
    if (o == '*' && !ea && !eb && (ta.c > 1 || tb.c > 1)) {
        int c = tb.c, f = ta.r, m = ta.c; if (ta.c == 1) { for (int j = 0; j < tb.c; j++) r[j] = punto(S, a, b + j * tb.r, tb.r); return; }
        for (int j = 0; j < c; j++) for (int i = 0; i < f; i++) { int q[4]; for (int k = 0; k < m; k++) q[k] = a[k * f + i]; r[j * f + i] = punto(S, q, b + j * tb.r, m); } return;
    }
    for (int i = 0; i < n; i++) r[i] = oper(S, o, ta.b, a[ea ? 0 : i], b[eb ? 0 : i]);
}
static int raiz_n(struct sl *S, const int *a, int n) { return n == 1 ? E1(OP_ABS, a[0]) : E1(OP_SQRT, punto(S, a, a, n)); }
static int det(struct sl *S, const int *m, int n)
{
#define M(c, f) m[(c) * n + (f)]
    if (n == 2) return SUB(MUL(M(0, 0), M(1, 1)), MUL(M(1, 0), M(0, 1)));
    int r = -1; for (int c = 0; c < n; c++) { int q[9], k = 0; for (int i = 0; i < n; i++) if (i != c) for (int f = 1; f < n; f++) q[k++] = M(i, f); int d = MUL(M(c, 0), det(S, q, n - 1)); r = r < 0 ? d : c & 1 ? SUB(r, d) : ADD(r, d); } return r;
}
static void propia_f(struct sl *S, struct gn *n, int *o)
{
    int *a[3] = { 0 }, k = 0, na[3] = { 0 }, tb = n->a->t.b; const int r = n->t.c * n->t.r;
    if (n->k == BI_MODF) { int *x = enteros(S, 16), e[4]; ev(S, n->a, x); struct lug l; lugar(S, n->a->sig, &l); for (int i = 0; i < r; i++) { e[i] = E1(OP_TRUNC, x[i]); o[i] = SUB(x[i], e[i]); } guarda(S, &l, e); return; }
    for (struct gn *q = n->a; q && k < 3; q = q->sig, k++) { na[k] = sl_tam(S->P, q->t); a[k] = enteros(S, na[k]); ev(S, q, a[k]); }
#define A0 a[0][na[0] == 1 ? 0 : i]
#define A1 a[1][na[1] == 1 ? 0 : i]
#define A2 a[2][na[2] == 1 ? 0 : i]
#define CADA for (int i = 0; i < r; i++) o[i]
    const int f = tb == SB_FLOAT, u = tb == SB_UINT, uno = ctf(S, 1); int t, w;
    switch (n->k) {
    case BI_RAD: CADA = MUL(A0, ctf(S, 0.017453292519943295f)); break; case BI_DEG: CADA = MUL(A0, ctf(S, 57.29577951308232f)); break; case BI_SIN: CADA = E1(OP_SIN, A0); break; case BI_COS: CADA = E1(OP_COS, A0); break; case BI_TAN: CADA = E1(OP_TAN, A0); break;
    case BI_ASIN: CADA = E1(OP_ASIN, A0); break; case BI_ACOS: CADA = E1(OP_ACOS, A0); break; case BI_ATAN: CADA = E1(OP_ATAN, A0); break; case BI_ATAN2: CADA = E2(OP_ATAN2, A0, A1); break; case BI_POW: for (int i = 0; i < r; i++) { if (es_c(S, A1, 0x40000000u)) o[i] = MUL(A0, A0); else o[i] = E2(OP_POW, A0, A1); } break;
    case BI_EXP: CADA = E1(OP_EXP, A0); break; case BI_LOG: CADA = E1(OP_LOG, A0); break; case BI_EXP2: CADA = E1(OP_EXP2, A0); break; case BI_LOG2: CADA = E1(OP_LOG2, A0); break; case BI_SQRT: CADA = E1(OP_SQRT, A0); break; case BI_RSQ: CADA = E1(OP_RSQ, A0); break;
    case BI_ABS: CADA = E1(f ? OP_ABS : OP_IABS, A0); break; case BI_SIGN: CADA = E1(f ? OP_SIGN : OP_ISIGN, A0); break; case BI_FLOOR: CADA = E1(OP_FLOOR, A0); break; case BI_CEIL: CADA = E1(OP_CEIL, A0); break; case BI_FRACT: CADA = E1(OP_FRACT, A0); break; case BI_TRUNC: CADA = E1(OP_TRUNC, A0); break; case BI_ROUND: CADA = E1(OP_ROUND, A0); break;
    case BI_MOD: CADA = SUB(A0, MUL(A1, E1(OP_FLOOR, E2(OP_DIV, A0, A1)))); break; case BI_MIN: CADA = E2(f ? OP_MIN : u ? OP_UMIN : OP_IMIN, A0, A1); break; case BI_MAX: CADA = E2(f ? OP_MAX : u ? OP_UMAX : OP_IMAX, A0, A1); break;
    case BI_CLAMP: CADA = E2(f ? OP_MIN : u ? OP_UMIN : OP_IMIN, E2(f ? OP_MAX : u ? OP_UMAX : OP_IMAX, A0, A1), A2); break;
    case BI_MIX: CADA = ADD(MUL(A0, SUB(uno, A2)), MUL(A1, A2)); break; case BI_MIXB: CADA = em(S, OP_SEL, A2, A1, A0); break; case BI_STEP: CADA = em(S, OP_SEL, E2(OP_FLT, A1, A0), G->cte0, uno); break;
    case BI_SMOOTH: for (int i = 0; i < r; i++) { t = E2(OP_MIN, E2(OP_MAX, E2(OP_DIV, SUB(A2, A0), SUB(A1, A0)), G->cte0), uno); o[i] = MUL(MUL(t, t), SUB(ctf(S, 3), MUL(ctf(S, 2), t))); } break;
    case BI_LEN: o[0] = raiz_n(S, a[0], na[0]); break; case BI_DIST: { int d[4]; for (int i = 0; i < na[0]; i++) d[i] = SUB(a[0][i], a[1][i]); o[0] = raiz_n(S, d, na[0]); break; } case BI_DOT: o[0] = punto(S, a[0], a[1], na[0]); break;
    case BI_CROSS: for (int i = 0; i < 3; i++) o[i] = SUB(MUL(a[0][(i + 1) % 3], a[1][(i + 2) % 3]), MUL(a[1][(i + 1) % 3], a[0][(i + 2) % 3])); break;
    case BI_NORM: if (r == 1) { o[0] = E1(OP_SIGN, a[0][0]); break; } t = E1(OP_RSQ, punto(S, a[0], a[0], r)); CADA = MUL(A0, t); break;
    case BI_FFWD: t = E2(OP_FLT, punto(S, a[2], a[1], r), G->cte0); CADA = em(S, OP_SEL, t, A0, E1(OP_NEG, A0)); break; case BI_REFL: t = MUL(ctf(S, 2), punto(S, a[1], a[0], r)); CADA = SUB(A0, MUL(t, A1)); break;
    case BI_REFR: { int d = punto(S, a[1], a[0], r), e = a[2][0]; t = SUB(uno, MUL(MUL(e, e), SUB(uno, MUL(d, d)))); w = ADD(MUL(e, d), E1(OP_SQRT, E2(OP_MAX, t, G->cte0))); int ng = E2(OP_FLT, t, G->cte0); CADA = em(S, OP_SEL, ng, G->cte0, SUB(MUL(e, A0), MUL(w, A1))); break; }
    case BI_MCM: CADA = MUL(A0, A1); break; case BI_LT: CADA = oper(S, '<', tb, A0, A1); break; case BI_LE: CADA = oper(S, O2('<', '='), tb, A0, A1); break; case BI_GT: CADA = oper(S, '>', tb, A0, A1); break; case BI_GE: CADA = oper(S, O2('>', '='), tb, A0, A1); break;
    case BI_EQ: CADA = E2(f ? OP_FEQ : OP_IEQ, A0, A1); break; case BI_NE: CADA = E2(f ? OP_FNE : OP_INE, A0, A1); break; case BI_ANY: t = a[0][0]; for (int i = 1; i < na[0]; i++) t = E2(OP_OR, t, a[0][i]); o[0] = t; break; case BI_ALL: t = a[0][0]; for (int i = 1; i < na[0]; i++) t = E2(OP_AND, t, a[0][i]); o[0] = t; break; case BI_NOT: CADA = E1(OP_NOT, A0); break;
    case BI_DX: case BI_DY: case BI_FW: for (int i = 0; i < r; i++) { int d[2]; for (int q = 0; q < 2; q++) { if (n->k == (q ? BI_DX : BI_DY)) { d[q] = 0; continue; } if (G->v[A0].un) { d[q] = G->cte0; continue; } d[q] = val(S, VT, 0, 0, G->ni); ins(S, q ? OP_DFDY : OP_DFDX, d[q], A0, G->cte0, G->cte0, 0); } o[i] = n->k == BI_DX ? d[0] : n->k == BI_DY ? d[1] : ADD(E1(OP_ABS, d[0]), E1(OP_ABS, d[1])); } break;
    case BI_SINH: CADA = E1(OP_SINH, A0); break; case BI_COSH: CADA = E1(OP_COSH, A0); break; case BI_TANH: CADA = E1(OP_TANH, A0); break; case BI_ASINH: CADA = E1(OP_ASINH, A0); break; case BI_ACOSH: CADA = E1(OP_ACOSH, A0); break; case BI_ATANH: CADA = E1(OP_ATANH, A0); break; case BI_NAN: CADA = E1(OP_ISNAN, A0); break; case BI_INF: CADA = E1(OP_ISINF, A0); break; case BI_BITS: CADA = A0; break;
    case BI_PS2: case BI_PU2: { int q[2]; for (int i = 0; i < 2; i++) { int sg = n->k == BI_PS2; q[i] = E1(OP_F2I, E1(OP_ROUND, MUL(E2(OP_MIN, E2(OP_MAX, a[0][i], sg ? ctf(S, -1) : G->cte0), uno), ctf(S, sg ? 32767 : 65535)))); q[i] = E2(OP_AND, q[i], cte(S, 0xFFFF)); } o[0] = E2(OP_OR, q[0], E2(OP_SHL, q[1], cte(S, 16))); break; }
    case BI_UU2: o[0] = E2(OP_DIV, E1(OP_I2F, E2(OP_AND, a[0][0], cte(S, 0xFFFF))), ctf(S, 65535)); o[1] = E2(OP_DIV, E1(OP_I2F, E2(OP_USHR, a[0][0], cte(S, 16))), ctf(S, 65535)); break;
    case BI_US2: o[0] = E2(OP_MAX, E2(OP_DIV, E1(OP_I2F, E2(OP_SHR, E2(OP_SHL, a[0][0], cte(S, 16)), cte(S, 16))), ctf(S, 32767)), ctf(S, -1)); o[1] = E2(OP_MAX, E2(OP_DIV, E1(OP_I2F, E2(OP_SHR, a[0][0], cte(S, 16))), ctf(S, 32767)), ctf(S, -1)); break;
    case BI_PH2: case BI_UH2: for (int i = 0; i < (n->k == BI_PH2 ? 1 : 2); i++) { int d = val(S, VT, 0, G->v[a[0][0]].un && (n->k == BI_UH2 || G->v[a[0][1]].un), G->ni); ins(S, n->k == BI_PH2 ? OP_F2H : OP_H2F, d, a[0][0], n->k == BI_PH2 ? a[0][1] : G->cte0, G->cte0, (uint32_t)i); o[i] = d; } break;
    case BI_OUTER: for (int c = 0; c < n->t.c; c++) for (int i = 0; i < n->t.r; i++) o[c * n->t.r + i] = MUL(a[0][i], a[1][c]); break; case BI_TRANS: for (int c = 0; c < n->t.c; c++) for (int i = 0; i < n->t.r; i++) o[c * n->t.r + i] = a[0][i * n->t.c + c]; break; case BI_DET: o[0] = det(S, a[0], n->a->t.c); break;
    case BI_INV: { int m = n->t.c; const int *q = a[0]; int di = E2(OP_DIV, uno, det(S, q, m)); if (m == 2) { o[0] = MUL(q[3], di); o[1] = E1(OP_NEG, MUL(q[1], di)); o[2] = E1(OP_NEG, MUL(q[2], di)); o[3] = MUL(q[0], di); break; }
        for (int c = 0; c < m; c++) for (int i = 0; i < m; i++) { int s[9], z = 0; for (int x = 0; x < m; x++) if (x != i) for (int y = 0; y < m; y++) if (y != c) s[z++] = q[x * m + y]; int d = MUL(det(S, s, m - 1), di); o[c * m + i] = (c + i) & 1 ? E1(OP_NEG, d) : d; } break; }
    }
}
static void tex(struct sl *S, struct gn *n, int *o)
{
    struct gn *q = n->a; int st = q->t.b - SB_SAM, *s = enteros(S, 2); struct lug l; lugar(S, q, &l); if (l.nd) { falla(S, n->lin, "[]", "array index for samplers must be constant integral expressions"); return; } lee(S, &l, s); if (S->mal) return;
    if (G->v[s[0]].k != VU) { falla(S, n->lin, "texture", "invalid sampler"); return; }
    const uint32_t slot = G->v[s[0]].v; q = q->sig; const int capa = st == SS_2DA || st == SS_2DAS || st == SS_I2DA || st == SS_U2DA, tres = st == SS_CUBE || st == SS_CUBES || st == SS_ICUBE || st == SS_UCUBE || st == SS_3D || st == SS_I3D || st == SS_U3D, nd = tres ? 3 : 2, nsal = n->k < 0 ? n->t.r : 4;
    uint32_t A[TX_AUX]; for (int i = 0; i < TX_AUX; i++) A[i] = (uint32_t)G->cte0; A[0] = slot; A[1] = (uint32_t)(n->k < 0 ? 0 : n->k) | (S->P->frag ? 0 : TX_VERT) | (uint32_t)st << 16;
    if (n->k < 0) A[10] = (uint32_t)ev1(S, q);
    else {
        int c[4]; int *cc = enteros(S, 4); ev(S, q, cc); memcpy(c, cc, sizeof c); int nc = q->t.r; q = q->sig; const int som = n->k & TX_SOMBRA;
        if (n->k2) { int w = E2(OP_DIV, ctf(S, 1), c[nc - 1]); for (int i = 0; i < nc - 1; i++) c[i] = MUL(c[i], w); }
        for (int i = 0; i < nd; i++) A[6 + i] = (uint32_t)c[i]; int k = nd; if (capa) A[9] = (uint32_t)c[k++]; if (som) A[capa ? 8 : 9] = (uint32_t)c[k];      /* sombra: con capa, la referencia va en la tercera coordenada */
        if (n->k & (TX_LOD | TX_FETCH)) { A[10] = (uint32_t)ev1(S, q); q = q->sig; }
        if (n->k & TX_GRAD) for (int g = 0; g < 2; g++, q = q->sig) { int *d = enteros(S, 4); ev(S, q, d); for (int i = 0; i < q->t.r; i++) A[11 + 3 * g + i] = (uint32_t)d[i]; }
        if (n->k & TX_DESP) { int *d = enteros(S, 4); ev(S, q, d); for (int i = 0; i < q->t.r; i++) A[17 + i] = (uint32_t)d[i]; q = q->sig; }
        if (n->k & TX_BIAS) A[10] = (uint32_t)ev1(S, q);
    }
    /* la misma lectura otra vez */
    uint32_t h = hsh(4242, A[0], A[1], A[10]); for (int i = 6; i < 20; i++) if (i != 10) h = hsh(h, A[i], (uint32_t)i, 0);
    for (int k = G->cab[h & (NCAB - 1)]; k >= 0; k = G->cs[k].ant) if (G->cs[k].h == h && G->v[G->cs[k].v].k == VT) { const struct gi *g = &G->i[G->v[G->cs[k].v].def]; if (g->op != (n->k < 0 ? OP_TEXTAM : OP_TEX)) continue; const uint32_t *x = G->ax + g->imm; if (x[0] == A[0] && x[1] == A[1] && !memcmp(x + 6, A + 6, 14 * 4)) { for (int i = 0; i < nsal && i < n->t.r; i++) o[i] = (int)x[2 + i]; return; } }
    int d[4]; for (int i = 0; i < 4; i++) { d[i] = val(S, VT, 0, 0, G->ni); A[2 + i] = (uint32_t)d[i]; } int ax = aux(S, TX_AUX); if (S->mal) return; memcpy(G->ax + ax, A, sizeof A);
    ins(S, n->k < 0 ? OP_TEXTAM : OP_TEX, d[0], G->cte0, G->cte0, G->cte0, (uint32_t)ax); cs_pon(S, h, d[0]); for (int i = 0; i < n->t.r && i < 4; i++) o[i] = d[i];
}
static void sent(struct sl *S, struct gn *n);
static void llama(struct sl *S, struct gn *n, int *o)
{
    struct fn *f = n->f; const int nr = sl_tam(S->P, f->t); if (!f->def) { falla(S, n->lin, f->id->s, "function without a body"); return; } if (f->en) { falla(S, n->lin, f->id->s, "Recursive function call"); return; } if (++G->prof > 60) { falla(S, n->lin, f->id->s, "call stack too deep"); return; }
    int *va[32]; struct lug lu[32]; int k = 0; struct gn *q = n->a;
    for (; k < f->np && q; k++, q = q->sig) { struct va *p = f->p[k]; va[k] = enteros(S, p->tam); if (p->dir & 2) { lugar(S, q, &lu[k]); if (p->dir & 1) lee(S, &lu[k], va[k]); else for (int i = 0; i < p->tam; i++) va[k][i] = G->cte0; } else ev(S, q, va[k]); }
    int *ant[32]; for (int i = 0; i < k; i++) { struct va *p = f->p[i]; ant[i] = p->b; p->b = va[i]; p->dm = G->cm; }
    struct ctx fa = G->f; struct bu *ba = G->bu; const int cm = G->cm; int *rv = enteros(S, nr); for (int i = 0; i < nr; i++) rv[i] = G->cte0; G->f.ret = enteros(S, 1); G->f.ret[0] = G->cte0; G->f.rv = rv; G->f.cm0 = cm; G->bu = 0; f->en = 1;
    sent(S, f->cpo); f->en = 0; G->cm = cm; for (int i = 0; i < nr; i++) o[i] = rv[i]; G->f = fa; G->bu = ba;
    for (int i = 0; i < k; i++) { struct va *p = f->p[i]; int *b = p->b; p->b = ant[i]; if (p->dir & 2) guarda(S, &lu[i], b); }
    G->prof--;
}
static void ctor(struct sl *S, struct gn *n, int *o)
{
    const int t = sl_tam(S->P, n->t); struct gn *a = n->a;
    if (n->t.n || n->t.b == SB_STRUCT) { int k = 0; for (; a; a = a->sig) { ev(S, a, o + k); k += sl_tam(S->P, a->t); } return; }
    int na = sl_tam(S->P, a->t); int *v = enteros(S, na);
    if (n->k == 1 && na == 1) { ev(S, a, v); v[0] = conv(S, v[0], a->t.b, n->t.b); for (int i = 0; i < t; i++) o[i] = n->t.c > 1 && i / n->t.r != i % n->t.r ? G->cte0 : v[0]; return; }
    if (n->t.c > 1 && a->t.c > 1) { ev(S, a, v); for (int c = 0; c < n->t.c; c++) for (int f = 0; f < n->t.r; f++) o[c * n->t.r + f] = c < a->t.c && f < a->t.r ? v[c * a->t.r + f] : ctf(S, c == f); return; }
    int k = 0; for (; a && k < t; a = a->sig) { na = sl_tam(S->P, a->t); v = enteros(S, na); ev(S, a, v); for (int i = 0; i < na && k < t; i++) o[k++] = conv(S, v[i], a->t.b, n->t.b); }
}
static void sel_var(struct sl *S, int m, const int *a, const int *b, int n, int *o) { for (int i = 0; i < n; i++) o[i] = em(S, OP_SEL, m, a[i], b[i]); }
static int pesado(struct gn *n, int p) { if (!n || p > 60) return 0; if (n->op == N_LLAMA || n->op == N_ASIG || n->op == N_PRE || n->op == N_POS || n->op == N_TEX || (n->op == N_BI && n->k == BI_MODF)) return 1; if (n->op == N_CTOR || n->op == N_BI) { for (struct gn *q = n->a; q; q = q->sig) if (pesado(q, p + 1)) return 1; return 0; } return pesado(n->a, p + 1) || pesado(n->b, p + 1) || pesado(n->c, p + 1); }
static void ev(struct sl *S, struct gn *n, int *o)
{
    const int t = sl_tam(S->P, n->t); for (int i = 0; i < t; i++) o[i] = G->cte0; if (S->mal) return;
    if (++G->prof > 400) { falla(S, n->lin, "", "expression too complex"); return; }
    switch (n->op) {
    case N_CTE: o[0] = cte(S, n->u); break;
    case N_VAR: case N_CAMPO: case N_IDX: case N_SWZ: { struct lug l; lugar(S, n, &l); if (!S->mal) lee(S, &l, o); break; }
    case N_NEG: ev(S, n->a, o); for (int i = 0; i < t; i++) o[i] = E1(n->t.b == SB_FLOAT ? OP_NEG : OP_INEG, o[i]); break;
    case N_NO: case N_INV: ev(S, n->a, o); for (int i = 0; i < t; i++) o[i] = E1(OP_NOT, o[i]); break;
    case N_BIN: {
        const uint32_t k = (uint32_t)n->k;
        if (k == O2('&', '&') || k == O2('|', '|')) {                     /* el segundo solo si hace falta, cuando se nota */
            const int y = k == O2('&', '&'), a = ev1(S, n->a); if (es_c(S, a, y ? 0 : 0xFFFFFFFFu)) { o[0] = a; break; }
            if (!pesado(n->b, 0)) { o[0] = E2(y ? OP_AND : OP_OR, a, ev1(S, n->b)); break; }
            int cm = G->cm, *r = enteros(S, 1); r[0] = a; G->cm = E2(y ? OP_AND : OP_ANDN, cm, a); struct salto s = salta(S, G->cm); int b = ev1(S, n->b); ata(S, &r[0], em(S, OP_SEL, G->cm, b, a)); junta(S, s, 12); G->cm = cm; o[0] = r[0]; break;
        }
        int ta = sl_tam(S->P, n->a->t), tb = sl_tam(S->P, n->b->t), *a = enteros(S, ta), *b = enteros(S, tb); ev(S, n->a, a); ev(S, n->b, b); if (!S->mal) bin(S, k, n->a->t, a, n->b->t, b, n->t, o); break; }
    case N_ASIG: {
        struct lug l; int *b = enteros(S, sl_tam(S->P, n->b->t));
        if (n->k) { ev(S, n->b, b); lugar(S, n->a, &l); int *a = enteros(S, t); lee(S, &l, a); if (S->mal) break; bin(S, (uint32_t)n->k, n->a->t, a, n->b->t, b, n->t, o); } else { lugar(S, n->a, &l); ev(S, n->b, b); for (int i = 0; i < t; i++) o[i] = b[i]; }
        if (!S->mal) guarda(S, &l, o); break; }
    case N_PRE: case N_POS: { struct lug l; int *b = enteros(S, t); lugar(S, n->a, &l); lee(S, &l, o); if (S->mal) break; const int f = n->t.b == SB_FLOAT, u = f ? ctf(S, (float)n->k) : cte(S, (uint32_t)n->k); for (int i = 0; i < t; i++) b[i] = E2(f ? OP_ADD : OP_IADD, o[i], u); guarda(S, &l, b); if (n->op == N_PRE) for (int i = 0; i < t; i++) o[i] = b[i]; break; }
    case N_TER: {
        int c = ev1(S, n->a), *a = enteros(S, t), *b = enteros(S, t); if (G->v[c].k == VC) { ev(S, G->v[c].v ? n->b : n->c, o); break; }
        if (!pesado(n->b, 0) && !pesado(n->c, 0)) { ev(S, n->b, a); ev(S, n->c, b); sel_var(S, c, a, b, t, o); break; }
        int cm = G->cm, *r = enteros(S, t); for (int i = 0; i < t; i++) r[i] = G->cte0;
        G->cm = E2(OP_AND, cm, c); struct salto s = salta(S, G->cm); ev(S, n->b, a); for (int i = 0; i < t; i++) ata(S, &r[i], a[i]); junta(S, s, 12);
        G->cm = E2(OP_ANDN, cm, c); s = salta(S, G->cm); ev(S, n->c, b); for (int i = 0; i < t; i++) ata(S, &r[i], em(S, OP_SEL, c, r[i], b[i])); junta(S, s, 12); G->cm = cm; for (int i = 0; i < t; i++) o[i] = r[i]; break; }
    case N_COMA: { if (n->a->op == N_DECL) sent(S, n->a); else { int *a = enteros(S, sl_tam(S->P, n->a->t)); ev(S, n->a, a); } ev(S, n->b, o); break; }
    case N_BI: propia_f(S, n, o); break; case N_TEX: tex(S, n, o); break; case N_LLAMA: llama(S, n, o); break; case N_CTOR: ctor(S, n, o); break;
    }
    G->prof--;
}
/* ---- sentencias. Al salir, cm son los carriles que siguen */
static int muerto(struct sl *S) { return es_c(S, G->cm, 0); }
static void lista_s(struct sl *S, struct gn *n) { for (; n && !S->mal && !muerto(S); n = n->sig) sent(S, n); }
static void cuerpo(struct sl *S, struct gn *d, struct bu *b, int peso)      /* una vuelta */
{
    struct salto s = salta(S, G->cm); int *m = enteros(S, 1), cm = G->cm; m[0] = cm; ata(S, &b->cont, G->cte0); sent(S, d); ata(S, &m[0], E2(OP_OR, G->cm, b->cont)); if (peso) junta(S, s, peso); G->cm = m[0];
}
static int es_nuevo(struct sl *S, const void *p, const struct trozo *t0, uint32_t n0)      /* pedido despues de esa marca? */
{
    for (const struct trozo *t = S->ar; t; t = t->sig) { const int k = (const uint8_t *)p >= t->d && (const uint8_t *)p < t->d + t->cap; if (t == t0) return k && (uint32_t)((const uint8_t *)p - t->d) >= n0; if (k) return 1; } return 0;
}
static void bucle(struct sl *S, struct gn *n)
{
    const int ent = G->cm; struct bu *b = (struct bu *)al(S, sizeof *b), *ba = G->bu; struct cg *g = G; const int r0 = *G->f.ret; b->cont = b->brk = G->cte0; b->ant = ba; if (++g->bucles > 12) { falla(S, n->lin, "for", "loops nested too deeply"); return; }
    if (n->a) sent(S, n->a);
    for (struct gn *q = n->a; q; q = q->sig) if (q->op == N_DECL) q->v->dm = -2;      /* su contador solo lo ven los que siguen dando vueltas */
    G->bu = b; const struct trozo *const ar0 = S->ar; const uint32_t an0 = S->ar->n; const int ni = G->ni, nv = G->nv, nw = G->nw, na = G->na, nc = G->ncs, cm = G->cm; int vueltas = 0, ok = 1;
    /* 1: vueltas contadas */
    for (;;) {
        if (n->op == N_FOR || vueltas) { int c = n->b ? n->b->op == N_COMA && n->b->a->op == N_DECL ? -1 : ev1(S, n->b) : G->todo; if (c < 0 || G->v[c].k != VC) { ok = 0; break; } if (!G->v[c].v) break; }
        if (S->mal) return; if (muerto(S)) break; if (++vueltas > 1024 || G->ni - ni > 120000) { ok = 0; break; }
        cuerpo(S, n->d, b, 12); if (S->mal || muerto(S)) break; if (n->c) { int *t = enteros(S, sl_tam(S->P, n->c->t)); int m = G->cm; G->cm = m; ev(S, n->c, t); }
    }
    if (S->mal) return;
    if (!ok) {
        /* 2: no se sabe cuantas. Una pasada en falso dice que cambia; eso va a sitios fijos */
        vuelve(S, nw); cs_quita(S, nc); G->ni = ni; G->na = na; G->cm = cm; b->cont = b->brk = G->cte0; (void)nv; for (struct gn *q = n->a; q; q = q->sig) if (q->op == N_DECL) q->v->dm = -2;
        int ns = 0, cs = 0; struct { int *p, ini; } *s = 0;
        /* las pasadas en falso se repiten hasta que no sale nada nuevo: con lo que cambia puesto en sitios fijos, un if que parecia fijo deja de serlo */
        for (int paso = 0, final = 0; paso < 40; paso++) {
            const int ns0 = ns;
            if (paso) {
                for (int k = nw; k < G->nw; k++) { int *p = G->w[k].p, rep = 0; for (int q = 0; q < ns; q++) if (s[q].p == p) rep = 1; if (rep || es_nuevo(S, p, ar0, an0)) continue; if (!crece(S, &s, &cs, ns, sizeof *s)) return; s[ns].p = p; s[ns++].ini = -1; }
                vuelve(S, nw); cs_quita(S, nc); G->ni = ni; G->na = na; int v = 0; for (int q = 0; q < ns; q++) if (*s[q].p >= 0) s[v++] = s[q]; ns = v; if (paso > 1 && ns == ns0) final = 1;
                for (int q = 0; q < ns; q++) { int h = val(S, VH, 0, 0, G->ni); ins(S, OP_MOV, h, *s[q].p, 0, 0, 0); s[q].ini = h; ata(S, s[q].p, h); }
            }
            int hm = val(S, VH, 0, 0, G->ni); ins(S, OP_MOV, hm, cm, 0, 0, 0);
            const int ini = G->ni; ins(S, OP_BUCLE, -1, 0, 0, 0, 0); G->cm = hm;
            if (n->op == N_FOR && n->b) G->cm = E2(OP_AND, G->cm, ev1(S, n->b));
            cuerpo(S, n->d, b, 1); if (S->mal) return;
            if (!muerto(S)) { if (n->c) { int *t = enteros(S, sl_tam(S->P, n->c->t)); ev(S, n->c, t); } if (n->op == N_DO) G->cm = E2(OP_AND, G->cm, ev1(S, n->b)); }
            if (S->mal) return; if (!final) continue;
            int fin = G->cm, *t = enteros(S, ns); for (int q = 0; q < ns; q++) { int c = *s[q].p; if (c != s[q].ini && G->v[c].k == VH) { int d = val(S, VT, 0, 0, G->ni); ins(S, OP_MOV, d, c, 0, 0, 0); c = d; } t[q] = c; }
            for (int q = 0; q < ns; q++) if (t[q] != s[q].ini) ins(S, OP_MOV, s[q].ini, t[q], 0, 0, 0);
            ins(S, OP_MOV, hm, fin, 0, 0, 0); ins(S, OP_FINBUCLE, -1, hm, 0, 0, (uint32_t)ini); cs_quita(S, nc); for (int q = 0; q < ns; q++) ata(S, s[q].p, s[q].ini); break;
        }
        if (s) kfree(s);
    }
    G->bu = ba; G->cm = *G->f.ret == r0 ? ent : E2(OP_ANDN, ent, *G->f.ret); g->bucles--;
}
static void sent(struct sl *S, struct gn *n)
{
    if (!n || S->mal || muerto(S)) return; if (++G->prof > 400) { falla(S, n->lin, "", "statement nesting too deep"); return; }
    switch (n->op) {
    case N_BLOQUE: lista_s(S, n->a); break;
    case N_DECL: if (n->v->cal == Q_CONST) { n->v->b = 0; int *b = enteros(S, n->v->tam); if (n->a) ev(S, n->a, b); n->v->b = b; n->v->dm = G->cm; } else { int *b = 0; if (n->a) { b = enteros(S, n->v->tam); ev(S, n->a, b); } nace(S, n->v); if (b) n->v->b = b; } if (n->sig && 0) sent(S, n->sig); break;
    case N_EXPR: { int *t = enteros(S, sl_tam(S->P, n->a->t)); ev(S, n->a, t); break; }
    case N_IF: {
        const int c = ev1(S, n->a); if (S->mal) return; if (G->v[c].k == VC) { sent(S, G->v[c].v ? n->b : n->c); break; }
        const int cm = G->cm, mt = E2(OP_AND, cm, c), me = n->c ? E2(OP_ANDN, cm, c) : -1; int *q = enteros(S, 2); q[0] = mt; G->cm = mt; struct salto s = salta(S, mt); sent(S, n->b); ata(S, &q[0], G->cm); junta(S, s, 12);
        if (n->c) { q[1] = me; G->cm = me; s = salta(S, me); sent(S, n->c); ata(S, &q[1], G->cm); junta(S, s, 12); }
        if (q[0] == mt && (!n->c || q[1] == me)) G->cm = cm; else G->cm = E2(OP_OR, q[0], n->c ? q[1] : E2(OP_ANDN, cm, c)); break; }
    case N_FOR: case N_DO: bucle(S, n); break;
    case N_RET: if (n->a) { int t = sl_tam(S->P, n->a->t), *v = enteros(S, t); ev(S, n->a, v); for (int i = 0; i < t; i++) ata(S, &G->f.rv[i], G->cm == G->f.cm0 ? v[i] : em(S, OP_SEL, G->cm, v[i], G->f.rv[i])); } ata(S, G->f.ret, E2(OP_OR, *G->f.ret, G->cm)); G->cm = G->cte0; break;
    case N_BRK: if (G->bu) ata(S, &G->bu->brk, E2(OP_OR, G->bu->brk, G->cm)); G->cm = G->cte0; break;
    case N_CONT: { struct bu *b = G->bu; while (b && b->sw) b = b->ant; if (b) ata(S, &b->cont, E2(OP_OR, b->cont, G->cm)); G->cm = G->cte0; break; }
    case N_DISC: ata(S, &G->mata, E2(OP_OR, G->mata, G->cm)); if (G->bucles) G->cm = G->cte0; break;
    case N_SWITCH: {
        /* m: los que ya han entrado en algun caso y no han salido */
        const int x = ev1(S, n->a), cm = G->cm, r0 = *G->f.ret; struct bu *b = (struct bu *)al(S, sizeof *b), *ba = G->bu, *lz = ba; struct gn *q; int def = G->todo; if (S->mal) return; while (lz && lz->sw) lz = lz->ant;
        for (q = n->b->a; q; q = q->sig) if (q->op == N_CASE && !q->k) def = E2(OP_ANDN, def, E2(OP_IEQ, x, cte(S, q->u)));
        b->cont = b->brk = G->cte0; b->sw = 1; b->ant = ba; G->bu = b; const int c0 = lz ? lz->cont : 0; int en = G->cte0;
        for (q = n->b->a; q && !S->mal; q = q->sig) { if (q->op == N_CASE) { en = E2(OP_OR, en, E2(OP_AND, cm, q->k ? def : E2(OP_IEQ, x, cte(S, q->u)))); continue; } if (es_c(S, en, 0)) continue; G->cm = en; int *m = enteros(S, 1); m[0] = en; struct salto s = salta(S, en); sent(S, q); ata(S, &m[0], G->cm); junta(S, s, 12); en = m[0]; }
        G->bu = ba; G->cm = cm; if (*G->f.ret != r0) G->cm = E2(OP_ANDN, G->cm, *G->f.ret); if (lz && lz->cont != c0) G->cm = E2(OP_ANDN, G->cm, lz->cont); break; }
    }
    G->prof--;
}
/* ---- de la lista a registros */
static int cada_uso(const struct cg *g, const struct gi *q, int k, int **p)          /* el operando k; 0 = no hay mas */
{
    struct gi *w = (struct gi *)q; if (k < 3) { *p = k == 0 ? &w->a : k == 1 ? &w->b : &w->c; return 1; }
    if (q->op == OP_TEX || q->op == OP_TEXTAM) { if (k - 3 >= TX_AUX - 6) return 0; *p = (int *)&g->ax[q->imm + 6 + (uint32_t)(k - 3)]; return 1; }
    if (q->op == OP_LDX) { if (k - 3 >= q->x) return 0; *p = (int *)&g->ax[q->imm + (uint32_t)(k - 3)]; return 1; } return 0;
}
static int con_efecto(int op) { return op >= OP_SALTA; }
static void termina(struct sl *S, int *sal, int nsal)
{
    struct cg *g = G; struct sl_prog *P = S->P; const int n = g->ni, nv = g->nv; int *uso = (int *)kmalloc((size_t)(nv + 1) * 4), *pri = (int *)kmalloc((size_t)(nv + 1) * 4), *ult = (int *)kmalloc((size_t)(nv + 1) * 4), *reg = (int *)kmalloc((size_t)(nv + 1) * 4), *pos = (int *)kmalloc((size_t)(n + 2) * 4); uint8_t *viva = (uint8_t *)kmalloc((size_t)n + 1), *vv = (uint8_t *)kmalloc((size_t)nv + 1); int *p;
    if (!uso || !pri || !ult || !reg || !pos || !viva || !vv) { S->mal = 2; goto fin; }
    memset(viva, 0, (size_t)n + 1); memset(vv, 0, (size_t)nv + 1); memset(uso, 0, (size_t)(nv + 1) * 4);
    for (int i = 0; i < nsal; i++) if (sal[i] >= 0) vv[sal[i]] = 1;
    for (int otra = 1; otra; ) {                                            /* lo que no llega a ninguna salida no se calcula */
        otra = 0;
        for (int i = n - 1; i >= 0; i--) {
            struct gi *q = &g->i[i]; if (viva[i] || q->op == OP_NOP) continue; int v = con_efecto(q->op) || (q->d >= 0 && vv[q->d]); if (!v && (q->op == OP_TEX || q->op == OP_TEXTAM)) for (int k = 2; k < 6; k++) v |= vv[g->ax[q->imm + (uint32_t)k]];
            if (!v) continue; viva[i] = 1; if (q->op == OP_FINSALTO || q->op == OP_BUCLE) continue; for (int k = 0; cada_uso(g, q, k, &p); k++) { if (q->op == OP_SALTA || q->op == OP_FINBUCLE) { if (k) break; } if (!vv[*p]) { vv[*p] = 1; if (g->v[*p].k == VH) otra = 1; } }
        }
        if (g->nsalto) for (int i = 0; i < n; i++) if (!viva[i] && g->i[i].op == OP_MOV && vv[g->i[i].d]) otra = 1;
    }
    /* un salto que ya no se salta nada */
    /* a * b + c en una operacion */
    for (int i = 0; i < n; i++) if (viva[i]) { struct gi *q = &g->i[i]; if (q->op == OP_FINSALTO || q->op == OP_BUCLE) continue; for (int k = 0; cada_uso(g, q, k, &p); k++) uso[*p]++; } for (int i = 0; i < nsal; i++) if (sal[i] >= 0) uso[sal[i]] += 2;
    for (int i = 0; i < n; i++) { struct gi *q = &g->i[i]; if (!viva[i] || q->op != OP_ADD) continue; for (int k = 0; k < 2; k++) { int m = k ? q->a : q->b, o = k ? q->b : q->a; if (g->v[m].k != VT || uso[m] != 1 || g->v[m].un != g->v[q->d].un) continue; int di = g->v[m].def; struct gi *w = &g->i[di]; if (!viva[di] || w->op != OP_MUL || w->d != m) continue; if (!g->v[m].un) { int cruza = 0; for (int z = di + 1; z < i && z - di < 400; z++) if (g->i[z].op >= OP_SALTA && viva[z]) { cruza = 1; break; } if (cruza || i - di >= 400) continue; } q->op = OP_MAD; q->a = w->a; q->b = w->b; q->c = o; viva[di] = 0; break; } }
    /* registros fijos: constantes, uniformes y lo que solo depende de ellos */
    int nr = 0; for (int i = 0; i < nv; i++) { reg[i] = -1; pri[i] = 1 << 30; ult[i] = -1; }
    memset(vv, 0, (size_t)nv + 1);
    for (int i = 0; i < n; i++) if (viva[i]) { struct gi *q = &g->i[i]; int k0 = q->op == OP_FINSALTO || q->op == OP_BUCLE ? -1 : 99999; if (k0 < 0) continue; for (int k = 0; cada_uso(g, q, k, &p); k++) { if ((q->op == OP_SALTA || q->op == OP_FINBUCLE) && k) break; if (k < 3 && k >= nargs(q->op) && q->op < OP_PURAS) continue; if (k && k < 3 && q->op >= OP_PURAS && q->op < OP_SALTA && q->op != OP_F2H) continue; if ((q->op == OP_TEX || q->op == OP_TEXTAM) && !k) continue; vv[*p] = 1; } if (q->d >= 0) vv[q->d] = 1; if (q->op == OP_TEX || q->op == OP_TEXTAM) for (int k = 2; k < 6; k++) vv[g->ax[q->imm + (uint32_t)k]] = 1; }
    for (int i = 0; i < nsal; i++) if (sal[i] >= 0) vv[sal[i]] = 1;
    int nc = 0, nu = 0, ne = 0; for (int i = 0; i < nv; i++) if (vv[i]) { if (g->v[i].k == VC) nc++; else if (g->v[i].k == VU) nu++; else if (g->v[i].k == VE) ne++; }
    P->cte = kmalloc(sizeof *P->cte * (size_t)(nc + 1)); P->ru = kmalloc(sizeof *P->ru * (size_t)(nu + 1)); P->re = kmalloc(sizeof *P->re * (size_t)(ne + 1)); if (!P->cte || !P->ru || !P->re) { S->mal = 2; goto fin; }
    for (int i = 0; i < nv; i++) if (vv[i]) { if (g->v[i].k == VC) { P->cte[P->ncte].reg = (uint16_t)nr; P->cte[P->ncte++].v = g->v[i].v; reg[i] = nr++; } else if (g->v[i].k == VU) { P->ru[P->nru].reg = (uint16_t)nr; P->ru[P->nru++].slot = (uint16_t)g->v[i].v; reg[i] = nr++; } else if (g->v[i].k == VT && g->v[i].un) reg[i] = nr++; }
    /* los demas, por lo que duran */
    for (int i = 0; i < n; i++) if (viva[i]) { struct gi *q = &g->i[i]; if (q->op == OP_FINSALTO || q->op == OP_BUCLE) continue; for (int k = 0; cada_uso(g, q, k, &p); k++) if (reg[*p] < 0) { if (ult[*p] < i) ult[*p] = i; if (g->v[*p].k == VE) pri[*p] = -1; } if (q->d >= 0) { if (pri[q->d] > i) pri[q->d] = i; if (ult[q->d] < i) ult[q->d] = i; } if (q->op == OP_TEX || q->op == OP_TEXTAM) for (int k = 2; k < 6; k++) { int d = (int)g->ax[q->imm + (uint32_t)k]; pri[d] = i; if (ult[d] < i) ult[d] = i; } }
    for (int i = 0; i < nsal; i++) if (sal[i] >= 0 && reg[sal[i]] < 0) { ult[sal[i]] = n + 1; if (g->v[sal[i]].k == VE) pri[sal[i]] = -1; }
    for (int i = 0; i < n; i++) if (viva[i] && g->i[i].op == OP_FINBUCLE) { int b = (int)g->i[i].imm; for (int v = 0; v < nv; v++) if (reg[v] < 0 && pri[v] < b && ult[v] > b && ult[v] < i) ult[v] = i; for (int v = 0; v < nv; v++) if (g->v[v].k == VH && pri[v] < i && ult[v] > b && ult[v] < i) ult[v] = i; }
    { int *lib = (int *)kmalloc((size_t)(nv + 1) * 4), nl = 0, *cad = (int *)kmalloc((size_t)(n + 3) * 4), *sg = (int *)kmalloc((size_t)(nv + 1) * 4); if (!lib || !cad || !sg) { S->mal = 2; if (lib) kfree(lib); if (cad) kfree(cad); if (sg) kfree(sg); goto fin; }
      for (int i = 0; i < n + 3; i++) cad[i] = -1; for (int v = 0; v < nv; v++) if (reg[v] < 0 && ult[v] >= 0) { int u = ult[v] > n ? n + 1 : ult[v]; sg[v] = cad[u]; cad[u] = v; }
      for (int v = 0; v < nv; v++) if (reg[v] < 0 && pri[v] == -1 && ult[v] >= 0) { P->re[P->nre].reg = (uint16_t)nr; P->re[P->nre++].slot = (uint16_t)g->v[v].v; reg[v] = nr++; }
      for (int i = 0; i < n; i++) if (viva[i]) {
          struct gi *q = &g->i[i]; int d[5], nd = 0; if (q->op == OP_TEX || q->op == OP_TEXTAM) for (int k = 2; k < 6; k++) d[nd++] = (int)g->ax[q->imm + (uint32_t)k]; else if (q->d >= 0) d[nd++] = q->d;
          if (q->op < OP_PURAS) { for (int v = cad[i]; v >= 0; v = sg[v]) if (pri[v] != i && reg[v] >= 0) { lib[nl++] = reg[v]; } }      /* sus operandos se pueden pisar: se leen antes de escribir */
          for (int k = 0; k < nd; k++) if (reg[d[k]] < 0) reg[d[k]] = nl ? lib[--nl] : nr++;
          if (q->op < OP_PURAS) { for (int v = cad[i]; v >= 0; v = sg[v]) if (pri[v] == i) lib[nl++] = reg[v]; } else for (int v = cad[i]; v >= 0; v = sg[v]) if (reg[v] >= 0) lib[nl++] = reg[v];
      }
      kfree(lib); kfree(cad); kfree(sg); }
    if (nr > 65000) { falla(S, 0, "", "shader too complex"); goto fin; }
    P->nreg = (uint32_t)nr; int np = 0, nn2 = 0; for (int i = 0; i < n; i++) { pos[i] = nn2; if (viva[i]) { if (g->i[i].op < OP_SALTA && g->i[i].d >= 0 && g->v[g->i[i].d].un) np++; else nn2++; } } pos[n] = nn2;
    P->pre = kmalloc(sizeof *P->pre * (size_t)(np + 1)); P->cod = kmalloc(sizeof *P->cod * (size_t)(nn2 + 1)); P->aux = (uint32_t *)kmalloc((size_t)(g->na + 1) * 4); if (!P->pre || !P->cod || !P->aux) { S->mal = 2; goto fin; }
    for (int i = 0; i < n; i++) if (viva[i]) {
        const struct gi *q = &g->i[i]; int un = q->op < OP_SALTA && q->d >= 0 && g->v[q->d].un; struct sl_in *w = un ? &P->pre[P->npre++] : &P->cod[P->ncod++]; memset(w, 0, sizeof *w); w->op = q->op; w->x = q->x; w->imm = q->imm;
#define RG(v) (uint16_t)((v) >= 0 && reg[v] >= 0 ? reg[v] : 0)
        w->d = RG(q->d); w->a = RG(q->a); w->b = RG(q->b); w->c = RG(q->c); if (q->op == OP_SALTA || q->op == OP_FINSALTO || q->op == OP_FINBUCLE) w->imm = (uint32_t)pos[q->imm > (uint32_t)n ? (uint32_t)n : q->imm];
        if (q->op == OP_LDX) for (int k = 0; k < q->x; k++) P->aux[q->imm + (uint32_t)k] = RG((int)g->ax[q->imm + (uint32_t)k]);
        if (q->op == OP_TEX || q->op == OP_TEXTAM) { P->aux[q->imm] = g->ax[q->imm]; P->aux[q->imm + 1] = g->ax[q->imm + 1]; for (int k = 2; k < TX_AUX; k++) P->aux[q->imm + (uint32_t)k] = RG((int)g->ax[q->imm + (uint32_t)k]); }
    }
    P->naux = (uint32_t)g->na; for (int i = 0; i < nsal; i++) sal[i] = sal[i] < 0 ? -1 : reg[sal[i]];
fin: if (uso) kfree(uso); if (pri) kfree(pri); if (ult) kfree(ult); if (reg) kfree(reg); if (pos) kfree(pos); if (viva) kfree(viva); if (vv) kfree(vv);
}
