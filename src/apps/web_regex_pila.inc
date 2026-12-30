/* SOMA_1124: el emparejador con la pila en memoria. run() llama a si misma por cada vuelta de (?:...)*, y un texto largo (una foto en base64 dentro de un
 * JSON, un CSS entero) agotaba la pila: contestaba «no coincide» sin serlo (correos.es: «Error de configuracion del widget»). Cuando pasa, wre_exec sigue
 * con este, que hace lo mismo paso a paso: q->k son las continuaciones (lo que va detras de cada grupo) y q->c los caminos por probar. Se incluye en web_regex.c */
struct pk { const struct rnode *n; int32_t kind; uint32_t up; int32_t cnt; uint32_t start; };
enum { CH_ALT, CH_SIGUE, CH_VUELTA, CH_MENOS, CH_MAS, CH_CAP };
struct pc { const struct rnode *n; uint32_t i, k, t; int32_t a, b; uint32_t nk; };
extern volatile int js_corta __attribute__((weak));
struct pila { struct mc *m; struct pk *k; struct pc *c; uint32_t nk, ck, nc, cc; };
#define PILA_TOPE 1600000u                                               /* de cada una: unos 100 MB entre las dos */
#define STEP_LIMIT_PILA 80000000u
static int crece(void **p, uint32_t *cap, uint32_t tam, struct mc *m)
{
    uint32_t n = *cap ? *cap * 2 : 1024; if (*cap >= PILA_TOPE) { m->overflow = 1; return 0; }
    if (n > PILA_TOPE) n = PILA_TOPE;
    void *q = kmalloc((uint64_t)n * tam); if (!q) { m->overflow = 1; return 0; }
    if (*p) { memcpy(q, *p, (uint64_t)*cap * tam); kfree(*p); }
    *p = q; *cap = n; return 1;
}
static uint32_t pk_mete(struct pila *q, int kind, const struct rnode *n, uint32_t up, int32_t cnt, uint32_t start)
{
    if (q->nk == q->ck && !crece((void **)&q->k, &q->ck, (uint32_t)sizeof *q->k, q->m)) return 0;
    struct pk *x = &q->k[q->nk]; x->n = n; x->kind = kind; x->up = up; x->cnt = cnt; x->start = start; return q->nk++;
}
static void pc_mete(struct pila *q, uint32_t t, const struct rnode *n, uint32_t i, uint32_t k, int32_t a, int32_t b)
{
    if (q->nc == q->cc && !crece((void **)&q->c, &q->cc, (uint32_t)sizeof *q->c, q->m)) return;
    struct pc *x = &q->c[q->nc++]; x->t = t; x->n = n; x->i = i; x->k = k; x->a = a; x->b = b; x->nk = q->nk;
}
static void cap_pon(struct pila *q, int g, int32_t v0, int32_t v1) { int32_t *c = q->m->caps + 2 * g; if (c[0] == v0 && c[1] == v1) return; pc_mete(q, CH_CAP, 0, (uint32_t)g, 0, c[0], c[1]); c[0] = v0; c[1] = v1; }
static int pila_run(struct pila *q, const struct rnode *n, uint32_t i, uint32_t k)
{
    struct mc *c = q->m; uint32_t base = q->nc; int32_t cnt; uint32_t j;
#define SI_NO(x) do { if (!(x)) goto atras; } while (0)
    if (wre_stack_lo && (const char *)__builtin_frame_address(0) < wre_stack_lo) { c->overflow = 1; return 0; }
    for (;;) {
        if (c->overflow) return 0;
        if (++c->steps > STEP_LIMIT_PILA) { c->overflow = 1; return 0; }
        if (!(c->steps & 0x3FFF)) { wu_tick(); if (&js_corta && js_corta) { c->overflow = 1; return 0; } }      /* SOMA_1327: hasta dos segundos sin ceder, y sin poder pararla */
        if (!n) {
            struct pk f = q->k[k];
            if (f.kind == K_ACC) { c->end = i; return 1; }
            if (f.kind == K_LA) return 1;
            if (f.kind == K_LB) { SI_NO(i == f.start); return 1; }
            if (f.kind == K_GROUP) { if (f.n->a >= 0) cap_pon(q, f.n->a, (int32_t)f.start, (int32_t)i); n = f.n->next; k = f.up; continue; }
            SI_NO(!(i == f.start && f.cnt > f.n->min)); n = f.n; cnt = f.cnt; k = f.up; goto repite;
        }
        switch (n->t) {
        case R_CHAR: case R_ANY: case R_CLASS: j = step1(c, n, i); SI_NO(j != NONE); i = j; break;
        case R_BOL: SI_NO(i == 0 || (c->multi && is_nl_before(c, i))); break;
        case R_EOL: SI_NO(i == c->len || (c->multi && is_nl_at(c, i))); break;
        case R_WORDB: SI_NO(word_before(c, i) != word_at(c, i)); break;
        case R_NWORDB: SI_NO(word_before(c, i) == word_at(c, i)); break;
        case R_BACK: SI_NO(backref(c, n->a, &i)); break;
        case R_NBACK: { int gi = 0; for (int g = 1; g <= c->re->ngroups; g++) if (c->re->names[g] && wu_streq(c->re->names[g], n->name)) { gi = g; break; } SI_NO(backref(c, gi, &i)); break; }
        case R_LOOK: {
            uint32_t nc0 = q->nc, nk0 = q->nk; int ok = 0, ng = 2 * (c->re->ngroups + 1); int32_t *sv = (int32_t *)kmalloc((uint32_t)ng * sizeof *sv); if (!sv) { c->overflow = 1; return 0; }
            memcpy(sv, c->caps, (uint32_t)ng * sizeof *sv);
            for (const struct rnode *a = n->alts; a && !ok && !c->overflow; a = a->altnext) {
                if (!n->behind) { uint32_t kk = pk_mete(q, K_LA, 0, 0, 0, 0); ok = !c->overflow && pila_run(q, a, i, kk); }
                else for (uint32_t s = i; !c->overflow; s = prev_start(c, s)) { uint32_t kk = pk_mete(q, K_LB, 0, 0, 0, i); ok = !c->overflow && pila_run(q, a, s, kk); if (ok || s == 0) break; }
            }
            q->nc = nc0; q->nk = nk0; if (c->overflow) { kfree(sv); return 0; }
            if (ok && !n->neg) for (int g = 0; g < ng / 2; g++) { int32_t v0 = c->caps[2 * g], v1 = c->caps[2 * g + 1]; c->caps[2 * g] = sv[2 * g]; c->caps[2 * g + 1] = sv[2 * g + 1]; cap_pon(q, g, v0, v1); }
            else memcpy(c->caps, sv, (uint32_t)ng * sizeof *sv);
            kfree(sv); SI_NO(n->neg ? !ok : ok); break; }
        case R_GROUP: { uint32_t kk = pk_mete(q, K_GROUP, n, k, 0, i); if (n->alts->altnext) pc_mete(q, CH_ALT, n->alts->altnext, i, kk, 0, 0); n = n->alts; k = kk; continue; }
        case R_REPEAT:
            cnt = 0; if (!n->simple) goto repite;
            j = i;
            if (n->greedy) {
                while (n->max < 0 || cnt < n->max) { uint32_t nj = paso_n(c, n, j); if (nj == NONE) break; j = nj; cnt++; }
                SI_NO(cnt >= n->min); if (cnt > n->min) pc_mete(q, CH_MENOS, n, j, k, cnt, 0);
            } else {
                while (cnt < n->min) { uint32_t nj = paso_n(c, n, j); SI_NO(nj != NONE); j = nj; cnt++; }
                if (n->max < 0 || cnt < n->max) pc_mete(q, CH_MAS, n, j, k, cnt, 0);
            }
            i = j; break;
        default: break;
        }
        n = n->next; continue;
    repite:                                                              /* n: la repeticion; cnt vueltas hechas; k: lo de detras */
        if (cnt >= n->min) {
            if (n->max >= 0 && cnt >= n->max) { n = n->next; continue; }
            if (n->greedy) pc_mete(q, CH_SIGUE, n->next, i, k, 0, 0);
            else { pc_mete(q, CH_VUELTA, n, i, k, cnt, 0); n = n->next; continue; }
        }
    vuelta:
        for (int g = n->cap_lo; g <= n->cap_hi; g++) cap_pon(q, g, -1, -1);
        k = pk_mete(q, K_REP, n, k, cnt + 1, i); n = n->alts; continue;
    atras:
        for (;;) {
            if (c->overflow || q->nc == base) return 0;
            struct pc x = q->c[--q->nc]; q->nk = x.nk;
            if (x.t == CH_CAP) { c->caps[2 * x.i] = x.a; c->caps[2 * x.i + 1] = x.b; continue; }
            n = x.n; i = x.i; k = x.k; cnt = x.a;
            if (x.t == CH_ALT) { if (n->altnext) pc_mete(q, CH_ALT, n->altnext, i, k, 0, 0); break; }
            if (x.t == CH_SIGUE) break;
            if (x.t == CH_VUELTA) goto vuelta;
            if (x.t == CH_MENOS) { cnt--; i = menos_n(c, n, i); if (cnt > n->min) pc_mete(q, CH_MENOS, n, i, k, cnt, 0); n = n->next; break; }
            j = paso_n(c, n, i); if (j == NONE) continue;                 /* CH_MAS */
            i = j; cnt++; if (n->max < 0 || cnt < n->max) pc_mete(q, CH_MAS, n, i, k, cnt, 0);
            n = n->next; break;
        }
    }
#undef SI_NO
}
static int attempt_pila(struct mc *c, uint32_t pos)
{
    struct pila q; memset(&q, 0, sizeof q); q.m = c; int r = 0;
    for (const struct rnode *a = c->re->top.alts; a && !r && !c->overflow; a = a->altnext) {
        for (int i = 0; i < 2 * (c->re->ngroups + 1); i++) c->caps[i] = -1;
        q.nk = q.nc = 0; uint32_t k = pk_mete(&q, K_ACC, 0, 0, 0, 0); if (!c->overflow) r = pila_run(&q, a, pos, k);
    }
    kfree(q.k); kfree(q.c); return c->overflow ? -1 : r;
}
