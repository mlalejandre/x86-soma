/* SOMA_1409_NEOSCRIPT: del arbol al 68000 (incluido en neo_ns.c). Las variables viven en registros mientras se usan; d0, d1, a0 (y d2 y a1
 * cuando no hay llamadas por medio) son para las cuentas. Convenio: los argumentos en d0, d1, d2 y los punteros en a0, a1; el resto, en la
 * pila, cuatro bytes cada uno, el primero el mas cercano. El resultado, en d0 (a0 si es un puntero). Una funcion conserva d3-d7 y a2-a6 */
enum { O_NADA, O_D, O_A, O_IMM, O_IMS, O_MEM };
enum { B_ABS, B_IND, B_SP, B_ARG, B_POST };                                      /* lo que hay debajo de una direccion */
struct oper { uint8_t k, r, base, xl, vol, priv, pres; int8_t x; int32_t d; const char *s; };   /* x: el registro D que hace de indice, o -1; priv: nadie mas apunta ahi; pres: prestado, no se suelta */
enum { I_OP, I_ETQ, I_RAMA, I_JSR, I_TXT, I_LIN, I_PUSH, I_POP, I_RTS, I_FUERA };
struct ins { uint8_t k, sz, n; uint16_t mask; char mn[6]; struct oper a, b; uint32_t etq; const char *s; };
#define INTENTOS 5
struct gen {
    struct ins *i; uint32_t n, cap; uint16_t oc, fij, usados, prohib;             /* oc: con cuentas a medias; fij: con una variable dentro */
    int32_t sp, marco; struct { struct oper m; uint8_t sz; } tiene[8]; int8_t fl_r; uint8_t fl_sz, fl_lim;
    uint32_t rompe, sigue, fin_; uint32_t pos; int mal, interr;
    struct { uint32_t a, b; } *lla; uint32_t lla_n, lla_cap, *bfin, bl_n, bl_cap; int cond; uint32_t bl; uint16_t asmr; struct sim *activos;
    uint32_t ult_lin; uint16_t ult_a; int pide, intento, ret;                                  /* pide: cuantos registros quiere la cuenta mas larga */
};
static struct oper NADA(void) { struct oper o; dzero(&o, sizeof o); o.x = -1; return o; }
static struct oper OD(int r) { struct oper o = NADA(); o.k = O_D; o.r = (uint8_t)r; return o; }
static struct oper OA(int r) { struct oper o = NADA(); o.k = O_A; o.r = (uint8_t)r; return o; }
static struct oper OI(int64_t v) { struct oper o = NADA(); o.k = O_IMM; o.d = (int32_t)(uint32_t)v; return o; }
static struct oper OS(const char *s) { struct oper o = NADA(); o.k = O_IMS; o.s = s; return o; }
static struct oper OM(int base, int r, const char *s, int32_t d) { struct oper o = NADA(); o.k = O_MEM; o.base = (uint8_t)base; o.r = (uint8_t)r; o.s = s; o.d = d; return o; }
static int es_a(const struct tipo *t) { return t->k == K_PTR || t->k == K_FUN; }
static int SZ(const struct tipo *t) { return t->tam == 1 ? 1 : t->tam == 2 ? 2 : 4; }

/* ---------------------------------------------------------------- escribir instrucciones */
static struct ins *pon_i(struct ns *e, int k)
{
    struct gen *g = e->g; static struct ins nada;
    if (g->n >= g->cap) { uint32_t c = g->cap ? g->cap * 2 : 512; struct ins *d = (struct ins *)deco_alloc(c * (uint32_t)sizeof *d); if (!d) { e->memoria = 1; return &nada; } if (g->i) { dmov(d, g->i, g->n * (uint32_t)sizeof *d); deco_free(g->i); } g->i = d; g->cap = c; }
    struct ins *i = &g->i[g->n++]; dzero(i, sizeof *i); i->k = (uint8_t)k; i->a.x = i->b.x = -1; return i;
}
static int mismo(const struct oper *a, const struct oper *b) { return a->k == b->k && a->base == b->base && a->r == b->r && a->x == b->x && (a->x < 0 || a->xl == b->xl) && a->d == b->d && a->s == b->s; }
static int choca(const struct oper *a, int sa, const struct oper *b, int sb)     /* ¿pueden ser el mismo sitio? */
{
    if (a->base == b->base && a->x < 0 && b->x < 0 && (a->base == B_ABS ? a->s == b->s : a->base == B_IND ? a->r == b->r : 1)) return a->d < b->d + sb && b->d < a->d + sa;
    if (a->base == B_ABS && b->base == B_ABS && a->s && b->s && a->s != b->s) return 0;
    if ((a->priv || b->priv) && (a->base != b->base)) return 0;
    return 1;
}
static void olvida(struct ns *e) { for (int i = 0; i < 8; i++) e->g->tiene[i].sz = 0; e->g->fl_r = -1; }
static void toca_d(struct ns *e, int r) { struct gen *g = e->g; g->tiene[r].sz = 0; for (int i = 0; i < 8; i++) if (g->tiene[i].sz && g->tiene[i].m.x == r) g->tiene[i].sz = 0; if (g->fl_r == r) g->fl_r = -1; if (r > 2) g->usados |= (uint16_t)(1u << r); }
static void toca_a(struct ns *e, int r) { struct gen *g = e->g; for (int i = 0; i < 8; i++) if (g->tiene[i].sz && g->tiene[i].m.base == B_IND && g->tiene[i].m.r == r) g->tiene[i].sz = 0; if (r > 1) g->usados |= (uint16_t)(1u << (8 + r)); }
static void toca_m(struct ns *e, const struct oper *m, int sz) { struct gen *g = e->g; for (int i = 0; i < 8; i++) if (g->tiene[i].sz && choca(&g->tiene[i].m, g->tiene[i].sz, m, sz)) g->tiene[i].sz = 0; }
static struct oper en_pila(struct ns *e, struct oper o) { if (o.k == O_MEM && (o.base == B_SP || o.base == B_ARG)) o.d += e->g->sp; return o; }
static void op2(struct ns *e, const char *mn, int sz, struct oper a, struct oper b)   /* b: el destino; con un operando solo, va en b */
{
    struct gen *g = e->g; struct ins *i = pon_i(e, I_OP); dcp(i->mn, mn, sizeof i->mn); i->sz = (uint8_t)sz; i->a = en_pila(e, a); i->b = en_pila(e, b); i->n = a.k == O_NADA ? 1 : 2;
    int lee_ = dig(mn, "cmp") || dig(mn, "tst") || dig(mn, "btst"), mueve = dig(mn, "move") || dig(mn, "moveq");
    if (a.k == O_MEM && a.base == B_POST) toca_a(e, a.r);
    if (b.k == O_D) {
        if (lee_) { g->fl_r = -1; return; }
        toca_d(e, b.r); int f = !dig(mn, "muls") && !dig(mn, "mulu") && !dig(mn, "divs") && !dig(mn, "divu") && !dig(mn, "swap") && !dig(mn, "exg") && mn[0] != 's';
        if (dig(mn, "sub") || dig(mn, "subq")) f = 1;
        g->fl_r = f ? (int8_t)b.r : -1; g->fl_sz = (uint8_t)(dig(mn, "moveq") ? 4 : sz); g->fl_lim = mueve || dig(mn, "and") || dig(mn, "or") || dig(mn, "eor") || dig(mn, "ext") || dig(mn, "clr") || dig(mn, "not") || dig(mn, "lsl") || dig(mn, "lsr") || dig(mn, "asr");
        if (dig(mn, "exg") && a.k == O_D) toca_d(e, a.r);
        if (mueve && a.k == O_MEM && !a.vol && a.base != B_POST && a.x != b.r) { g->tiene[b.r].m = a; g->tiene[b.r].sz = (uint8_t)sz; }
        else if (mueve && a.k == O_D && a.r != b.r && g->tiene[a.r].sz && g->tiene[a.r].sz >= sz && g->tiene[a.r].sz == sz) g->tiene[b.r] = g->tiene[a.r];
    } else if (b.k == O_A) { if (lee_) g->fl_r = -1; else toca_a(e, b.r); }
    else if (b.k == O_MEM) {
        if (lee_) { g->fl_r = -1; return; }
        toca_m(e, &b, sz); g->fl_r = -1; if (b.base == B_POST) toca_a(e, b.r);
        if (mueve && a.k == O_D && !b.vol && b.base != B_POST) { g->tiene[a.r].m = b; g->tiene[a.r].sz = (uint8_t)sz; g->fl_r = (int8_t)a.r; g->fl_sz = (uint8_t)sz; g->fl_lim = 1; }
    }
}
static void op1(struct ns *e, const char *mn, int sz, struct oper b) { op2(e, mn, sz, NADA(), b); }
static uint32_t etq_nueva(struct ns *e) { return ++e->etq; }
static void etq_pon(struct ns *e, uint32_t l) { struct ins *i = pon_i(e, I_ETQ); i->etq = l; olvida(e); }
static void rama(struct ns *e, const char *cc, uint32_t l) { struct ins *i = pon_i(e, I_RAMA); dcp(i->mn, cc, sizeof i->mn); i->etq = l; }

/* ---------------------------------------------------------------- los registros de trabajo */
static int temp_d(struct ns *e)
{
    struct gen *g = e->g; uint16_t no = g->oc | g->fij | g->prohib;
    for (int p = 0; p < 2; p++) for (int r = 0; r < 8; r++) if (!(no >> r & 1) && (p || !g->tiene[r].sz || r > 2) && (r < 3 || p || (g->usados >> r & 1))) { g->oc |= (uint16_t)(1u << r); if (r > 2) g->usados |= (uint16_t)(1u << r); return r; }
    if (g->intento < INTENTOS - 1) { g->mal = 1; return 0; }                    /* otra vez, con menos variables en registros */
    if (!g->mal) { g->mal = 1; errn(e, 0, "esta l\303\255nea hace demasiadas cuentas a la vez: s\303\241cale una parte a una variable", 0, 0); }
    return 0;
}
static int temp_a(struct ns *e)
{
    struct gen *g = e->g; uint16_t no = (uint16_t)((g->oc | g->fij | g->prohib) >> 8);
    for (int r = 0; r < 7; r++) if (!(no >> r & 1)) { g->oc |= (uint16_t)(0x100u << r); if (r > 1) g->usados |= (uint16_t)(0x100u << r); return r; }
    if (g->intento < INTENTOS - 1) { g->mal = 1; return 0; }
    if (!g->mal) { g->mal = 1; errn(e, 0, "esta l\303\255nea usa demasiados punteros a la vez: s\303\241cale una parte a una variable", 0, 0); }
    return 0;
}
static int libres_d(struct ns *e) { struct gen *g = e->g; uint16_t no = g->oc | g->fij | g->prohib; int n = 0; for (int r = 0; r < 8; r++) n += !(no >> r & 1); return n; }
static void suelta(struct ns *e, struct oper o) { struct gen *g = e->g; if (o.pres) return; if (o.k == O_D) g->oc &= (uint16_t)~(1u << o.r); if (o.k == O_A) g->oc &= (uint16_t)~(0x100u << o.r); if (o.k == O_MEM) { if (o.base == B_IND || o.base == B_POST) g->oc &= (uint16_t)~(0x100u << o.r); if (o.x >= 0) g->oc &= (uint16_t)~(1u << o.x); } }
static void suelta_d(struct ns *e, int r) { e->g->oc &= (uint16_t)~(1u << r); }
static int cuantos(uint16_t m) { int n = 0; for (; m; m &= (uint16_t)(m - 1)) n++; return n; }
static void mete_regs(struct ns *e, uint16_t m) { if (!m) return; struct ins *i = pon_i(e, I_PUSH); i->mask = m; e->g->sp += 4 * cuantos(m); }
static void saca_regs(struct ns *e, uint16_t m) { if (!m) return; struct ins *i = pon_i(e, I_POP); i->mask = m; e->g->sp -= 4 * cuantos(m); for (int r = 0; r < 8; r++) { if (m >> r & 1) toca_d(e, r); if (m >> (8 + r) & 1) toca_a(e, r); } e->g->fl_r = -1; }

/* ---------------------------------------------------------------- llevar valores */
static struct oper carga(struct ns *e, struct nodo *n);
static int en_d(struct ns *e, struct nodo *n, int dst);
static int en_a(struct ns *e, struct nodo *n, int dst);
static struct oper dirige(struct ns *e, struct nodo *n);
static void salta(struct ns *e, struct nodo *n, uint32_t l, int si);
static void sts(struct ns *e, struct nodo *l);
static int usa_reg(const struct nodo *n, int r)                                  /* r: 0-7 los D, 8-15 los A */
{
    for (; n; n = n->sig) { if (n->op == N_VAR && n->sim->clase == C_LOCAL && !n->sim->enmem && n->sim->reg == r) return 1; if (n->op == N_INTEGRA && n->sim && n->sim->reg == r) return 1; if ((n->a && usa_reg(n->a, r)) || (n->b && usa_reg(n->b, r)) || (n->c && usa_reg(n->c, r))) return 1; }
    return 0;
}
static void mov_d(struct ns *e, struct oper o, int sz, int r)                    /* un valor, a un registro de datos */
{
    if (o.k == O_D && o.r == r) return;
    if (o.k == O_IMM) { int32_t v = sz == 1 ? (int8_t)o.d : sz == 2 ? (int16_t)o.d : o.d; if (v >= -128 && v < 128) { op2(e, "moveq", 4, OI(v), OD(r)); return; } o.d = v; if (sz == 4 && v > 0xFFFF && !(v & 0xFFFF) && (v >> 16) < 128) { op2(e, "moveq", 4, OI(v >> 16), OD(r)); op1(e, "swap", 2, OD(r)); return; } }
    if (o.k == O_MEM && !o.vol && o.base != B_POST) { struct gen *g = e->g; for (int i = 0; i < 8; i++) if (g->tiene[i].sz == sz && mismo(&g->tiene[i].m, &o)) { if (i != r) op2(e, "move", sz, OD(i), OD(r)); return; } }
    op2(e, "move", sz, o, OD(r));
}
static struct oper ya_en(struct ns *e, int i) { struct oper o = OD(i); if ((e->g->oc | e->g->fij) >> i & 1) o.pres = 1; else e->g->oc |= (uint16_t)(1u << i); return o; }   /* un registro que ya tiene lo que se busca */
static struct oper en_reg(struct ns *e, struct oper o, int sz)                   /* que este en un registro D (para leer) */
{
    if (o.k == O_D) return o;
    if (o.k == O_MEM && !o.vol && o.base != B_POST) { struct gen *g = e->g; for (int i = 0; i < 8; i++) if (g->tiene[i].sz == sz && mismo(&g->tiene[i].m, &o)) { suelta(e, o); return ya_en(e, i); } }
    suelta(e, o); int r = temp_d(e); mov_d(e, o, sz, r); return OD(r);
}
static struct oper var_op(struct ns *e, struct sim *s)
{
    (void)e; if (s->clase == C_LOCAL) { if (s->reg >= 8) return OA(s->reg - 8); if (s->reg >= 0) return OD(s->reg); struct oper o = s->param && s->entomada == 2 ? OM(B_ARG, 0, 0, s->marco) : OM(B_SP, 0, 0, s->marco); o.priv = !s->enmem || !s->asignada; if (s->enmem) o.priv = 0; return o; }
    struct oper o;
    if (s->fijo) { o = s->ini->op == N_NUM ? OM(B_ABS, 0, 0, (int32_t)(uint32_t)s->ini->v) : OM(B_ABS, 0, s->ini->s, 0); o.vol = 1; }
    else o = OM(B_ABS, 0, s->eti, 0);
    return o;
}
static struct oper base_de(struct ns *e, struct nodo *p)                         /* un puntero, como sitio de la memoria */
{
    if (p->op == N_NUM) { struct oper o = OM(B_ABS, 0, 0, (int32_t)(uint32_t)p->v); o.vol = 1; return o; }
    if (p->op == N_SIM) return OM(B_ABS, 0, p->s, 0);
    if (p->op == N_DIR) return dirige(e, p->a);
    if (p->op == N_CAST && es_a(p->a->t)) return base_de(e, p->a);
    if (p->op == N_BIN && (p->v == '+' || p->v == '-') && p->b->op == N_NUM) { struct oper o = base_de(e, p->a); int64_t d = o.d + (p->v == '+' ? p->b->v : -p->b->v); if (o.base == B_ABS || (o.x < 0 ? d >= -32000 && d < 32000 : d >= -120 && d < 120)) { o.d = (int32_t)d; return o; } int r = temp_a(e); suelta(e, o); op2(e, "lea", 4, o, OA(r)); op2(e, "add", 4, OI(p->v == '+' ? p->b->v : -p->b->v), OA(r)); return OM(B_IND, r, 0, 0); }
    if (p->op == N_VAR) { struct oper o = var_op(e, p->sim); if (o.k == O_A) return OM(B_IND, o.r, 0, 0); }
    return OM(B_IND, en_a(e, p, -1), 0, 0);
}
static int por_cte(struct ns *e, int r, int64_t c, int sz);
static struct oper dirige(struct ns *e, struct nodo *n)
{
    struct oper o; struct gen *g = e->g;
    switch (n->op) {
    case N_VAR: return var_op(e, n->sim);
    case N_CAMPO: o = dirige(e, n->a); if (o.x >= 0 && (o.d + n->v < -128 || o.d + n->v > 120)) { int r = temp_a(e); op2(e, "lea", 4, o, OA(r)); suelta(e, o); g->oc |= (uint16_t)(0x100u << r); o = OM(B_IND, r, 0, 0); } o.d += (int32_t)n->v; return o;
    case N_DEREF: o = base_de(e, n->a); if (n->f == 1 && o.base == B_IND && !o.d && o.x < 0) o.base = B_POST; return o;
    case N_INDEX: {
        uint32_t t = n->t->tam; struct nodo *b = n->b; int arr = n->a->t->k == K_ARR; o = arr ? dirige(e, n->a) : base_de(e, n->a);
        if (b->op == N_NUM) { int64_t d = o.d + b->v * t; if (o.base == B_ABS || (o.x < 0 ? d >= -32000 && d < 32000 : d >= -120 && d < 120)) { o.d = (int32_t)d; return o; } int r = temp_a(e); op2(e, "lea", 4, o, OA(r)); suelta(e, o); g->oc |= (uint16_t)(0x100u << r); op2(e, "add", 4, OI(b->v * t), OA(r)); return OM(B_IND, r, 0, 0); }
        int32_t mas = 0; int ancho = b->t->tam == 4 ? 4 : 2;                    /* tabla[i + 3]: el 3, a la direccion */
        if (b->op == N_BIN && (b->v == '+' || b->v == '-') && b->b->op == N_NUM && b->t->tam >= 2 && b->b->v * t < 100) { mas = (int32_t)((b->v == '+' ? b->b->v : -b->b->v) * (int32_t)t); if (mas > -100 && mas < 100) b = b->a; else mas = 0; }
        if (o.base == B_POST) o.base = B_IND;
        if (o.x >= 0 || (o.base != B_ABS && (o.d + mas < -120 || o.d + mas > 100)) || o.base == B_ARG || o.base == B_SP) { int r = temp_a(e); op2(e, "lea", 4, o, OA(r)); suelta(e, o); g->oc |= (uint16_t)(0x100u << r); o = OM(B_IND, r, 0, 0); }
        else if (o.base == B_ABS) { int r = temp_a(e); int v = o.vol; op2(e, "lea", 4, o, OA(r)); o = OM(B_IND, r, 0, 0); o.vol = (uint8_t)v; }
        int x; struct oper i = NADA();
        if (t == 1 && b->t->tam >= 2) { i = en_reg(e, carga(e, b), (int)b->t->tam); x = i.r; }
        else {
            if (b->t->tam == 1) { struct nodo *c = castea(e, b, &TI16); x = en_d(e, c, -1); } else x = en_d(e, b, -1);
            if (t > 1) x = por_cte(e, x, t, ancho);
        }
        o.x = (int8_t)x; o.xl = ancho == 4; o.d += mas; return o; }
    default: { int r = es_a(n->t) ? en_a(e, n, -1) : 0; return OM(B_IND, r, 0, 0); }
    }
}
static struct nodo *base_var(struct nodo *n) { while (n->op == N_CAMPO || (n->op == N_INDEX && n->a->t->k == K_ARR)) n = n->a; return n; }
static struct oper carga(struct ns *e, struct nodo *n)                           /* un valor donde este: registro, numero o memoria */
{
    if (n->op == N_NUM) return OI(n->v);
    if (n->op == N_SIM) return OS(n->s);
    if (n->op == N_VAR && (n->t->k == K_ARR || n->t->k == K_STR)) return dirige(e, n);
    if (lvalor(n)) { struct oper o = dirige(e, n); struct nodo *b = base_var(n); if (b->op == N_DEREF && b->a->op == N_NUM) o.vol = 1; return o; }
    if (n->op == N_CAST) {
        struct tipo *t = n->t, *s = n->a->t;
        if (t->tam < s->tam && s->k != K_FIX && lvalor(n->a)) { struct oper o = carga(e, n->a); if (o.k == O_MEM && o.base != B_POST) { o.d += (int32_t)(s->tam - t->tam); return o; } if (o.k == O_D) return o; if (o.k == O_A) { int r = temp_d(e); op2(e, "move", 4, o, OD(r)); suelta(e, o); return OD(r); } }
        if (s->k == K_FIX && t->k == K_I16 && lvalor(n->a)) { struct oper o = carga(e, n->a); if (o.k == O_MEM) return o; int r = temp_d(e); op2(e, "move", 4, o, OD(r)); op1(e, "swap", 2, OD(r)); return OD(r); }
        if (t->tam == s->tam && !(t->k == K_FIX && s->k != K_FIX && !n->f && s->tam < 4) && !es_a(t)) { if (es_a(s)) { struct oper o = lvalor(n->a) ? carga(e, n->a) : OA(en_a(e, n->a, -1)); return o; } if (t->k != K_FIX || n->f || s->k == K_I32) return carga(e, n->a); }
        if (t->tam < s->tam && s->k != K_FIX && !es_a(s)) { struct oper o = carga(e, n->a); if (o.k == O_MEM && o.base != B_POST) o.d += (int32_t)(s->tam - t->tam); return o; }
    }
    if (n->op == N_INTEGRA) { sts(e, n); return n->sim ? var_op(e, n->sim) : NADA(); }
    if (es_a(n->t)) return OA(en_a(e, n, -1));
    return OD(en_d(e, n, -1));
}

/* cuantos registros D hace falta tener libres (por lo alto) */
static int nd(const struct nodo *n)
{
    if (!n) return 0;
    switch (n->op) {
    case N_NUM: case N_SIM: case N_VAR: return 0;
    case N_LLAMA: case N_INTEGRA: return 3;
    case N_CAMPO: case N_DEREF: case N_DIR: return nd(n->a);
    case N_INDEX: { int a = nd(n->a), b = nd(n->b); if (n->b->op != N_NUM && b < 2) b = n->t->tam > 1 ? 2 : 1; return a > b ? a : b; }
    case N_CAST: { int a = nd(n->a); return a ? a : 1; }
    case N_COND: { int a = nd(n->a), b = nd(n->b), c = nd(n->c); if (b > a) a = b; if (c > a) a = c; return a + 1; }
    case N_BIN: case N_CMP: case N_MIN: case N_MAX: { int a = nd(n->a), b = nd(n->b); if (!a) a = 1; int m = a > b ? a : b + 1; if (n->op == N_BIN && (n->v == '*' || n->v == 'D' || n->v == '%' || n->v == '/' || ((n->v == 'L' || n->v == 'R') && m < 2)) && m < 2) m = 2; return m; }
    default: { int a = nd(n->a), b = nd(n->b); int m = a > b ? a : b; return m ? m : 1; }
    }
}
static int directo(const struct nodo *n) { return n->op == N_NUM || n->op == N_SIM || (lvalor(n)) || (n->op == N_CAST && n->t->tam <= n->a->t->tam && n->a->t->k != K_FIX && directo(n->a)); }

static void mas_num(struct ns *e, const char *mn, int sz, int64_t v, struct oper d)   /* sumar o restar un numero */
{
    int suma = mn[0] == 'a'; if (v < 0) { v = -v; suma = !suma; } if (sz < 4) v &= sz == 1 ? 0xFF : 0xFFFF; if (!v) return;
    if (v <= 8) { op2(e, suma ? "addq" : "subq", d.k == O_A ? 4 : sz, OI(v), d); return; }
    if (d.k == O_A) { if (v < 32768) op2(e, "lea", 4, OM(B_IND, d.r, 0, suma ? (int32_t)v : -(int32_t)v), d); else op2(e, suma ? "add" : "sub", 4, OI(v), d); return; }
    if (sz == 4 && v < 128 && d.k == O_D && libres_d(e) > 0) { int r = temp_d(e); op2(e, "moveq", 4, OI(v), OD(r)); op2(e, suma ? "add" : "sub", 4, OD(r), d); suelta_d(e, r); return; }
    op2(e, suma ? "add" : "sub", sz, OI(v), d);
}
static void despl(struct ns *e, const char *mn, int sz, int k, int r)            /* desplazar un numero fijo de bits */
{
    int bits = sz * 8, izq = mn[2] == 'l', ar = mn[0] == 'a';
    if (k >= bits) { if (ar) k = bits - 1; else { op2(e, "moveq", 4, OI(0), OD(r)); return; } }
    if (izq && k == 1) { op2(e, "add", sz, OD(r), OD(r)); return; }
    if (izq && k == 2 && sz < 4) { op2(e, "add", sz, OD(r), OD(r)); op2(e, "add", sz, OD(r), OD(r)); return; }
    if (sz == 4 && k >= 16) { if (izq) { op1(e, "swap", 2, OD(r)); op1(e, "clr", 2, OD(r)); } else if (ar) { op1(e, "swap", 2, OD(r)); op1(e, "ext", 4, OD(r)); } else { op1(e, "clr", 2, OD(r)); op1(e, "swap", 2, OD(r)); } k -= 16; if (!k) return; if (izq && k <= 2) { while (k--) op2(e, "add", 4, OD(r), OD(r)); return; } }
    while (k > 0) { int p = k > 8 ? 8 : k; op2(e, mn, sz, OI(p), OD(r)); k -= p; }
}
static int unos(uint32_t v) { int n = 0; for (; v; v &= v - 1) n++; return n; }
static int por_cte(struct ns *e, int r, int64_t c, int sz)                       /* r por un numero fijo; r es de trabajo. Puede acabar en otro */
{
    if (c == 0) { op2(e, "moveq", 4, OI(0), OD(r)); return r; }
    int neg = c < 0; uint32_t v = (uint32_t)(neg ? -c : c); int k = 0; while (!(v & 1)) { v >>= 1; k++; }
    int b = unos(v), tres = !(v & (v + 1)) && v > 1; if (sz == 2) { v &= 0xFFFF; }
    if (b == 1) { if (k) despl(e, "lsl", sz, k, r); }
    else if ((b == 2 || tres || (b == 3 && sz == 2)) && libres_d(e) > 0) {
        int t = temp_d(e); op2(e, "move", sz, OD(r), OD(t));
        if (tres && b > 2) { int s = 0; while (s < 32 && (1u << s) <= v) s++; despl(e, "lsl", sz, s, r); op2(e, "sub", sz, OD(t), OD(r)); }
        else { int alto = 31; while (!(v >> alto & 1)) alto--; int d = 0; for (int i = alto - 1; i >= 0; i--) { d++; if (v >> i & 1) { despl(e, "lsl", sz, d, r); op2(e, "add", sz, OD(t), OD(r)); d = 0; } } }
        suelta_d(e, t); if (k) despl(e, "lsl", sz, k, r);
    } else if (sz == 2) { op2(e, "mulu", 2, OI((v << k) & 0xFFFF), OD(r)); }
    else return -1;
    if (neg) op1(e, "neg", sz, OD(r));
    return r;
}
/* las cuentas que el 68000 no hace de una vez: van a una rutina, con los datos en d0 y d1 */
static const char *const AYUDAS[];
static int ayuda(struct ns *e, int cual, struct nodo *a, struct nodo *b, int dst)
{
    struct gen *g = e->g; int ra, rb;
    if (hay_llamada(b) || nd(b) >= libres_d(e) || libres_d(e) < 3) {            /* poco sitio: el primero espera en la pila */
        ra = en_d(e, a, -1); mete_regs(e, (uint16_t)(1u << ra)); suelta_d(e, ra); rb = en_d(e, b, -1); ra = temp_d(e); saca_regs(e, (uint16_t)(1u << ra));
    } else {                                                                   /* mejor si cada uno nace ya en su registro */
        ra = en_d(e, a, !((g->oc | g->fij | g->prohib) & 1) ? 0 : -1); if (!ra) g->oc |= 1;
        rb = en_d(e, b, !((g->oc | g->fij | g->prohib) & 2) ? 1 : -1); if (rb == 1) g->oc |= 2;
    }
    suelta_d(e, ra); suelta_d(e, rb); uint16_t v = (g->oc | g->fij) & 3; if (dst >= 0) v &= (uint16_t)~(1u << dst);
    mete_regs(e, v);
    if (ra == 1 && rb == 0) op2(e, "exg", 4, OD(0), OD(1)); else if (rb == 0) { op2(e, "move", 4, OD(0), OD(1)); op2(e, "move", 4, OD(ra), OD(0)); } else { if (ra) op2(e, "move", 4, OD(ra), OD(0)); if (rb != 1) op2(e, "move", 4, OD(rb), OD(1)); }
    e->cambia |= 1 << cual; struct ins *i = pon_i(e, I_JSR); i->s = AYUDAS[cual * 2]; i->n = 1; toca_d(e, 0); toca_d(e, 1); g->fl_r = -1;
    int r = 0; if (dst >= 0) { mov_d(e, OD(0), 4, dst); r = dst; } else { if (v & 1) { r = temp_d(e); mov_d(e, OD(0), 4, r); } g->oc |= (uint16_t)(1u << r); }
    saca_regs(e, v); return r;
}
enum { AY_MUL32, AY_MULFF, AY_MULFI, AY_DIVFF, AY_DIVFI, AY_DIVU32, AY_MODU32, AY_DIVS32, AY_MODS32, AY_DIVS16, AY_MODS16, AY_N };
static struct nodo *en16(struct ns *e, struct nodo *n, int *sig)                 /* si cabe en 16 bits, su forma de 16; sig: 1 con signo, 0 sin el, 2 da igual */
{
    if (n->op == N_NUM) { if (n->v >= 0 && n->v < 32768) *sig = 2; else if (n->v >= -32768 && n->v < 0) *sig = 1; else if (n->v < 65536 && n->v > 0) *sig = 0; else return 0; return nnum(e, n->v, &TI16); }
    if (n->op == N_CAST && entero(n->a->t) && n->a->t->tam <= 2) { struct tipo *s = n->a->t; if (s->tam == 2) { *sig = consigno(s); return n->a; } *sig = s->k == K_I8 ? 1 : 2; return castea(e, n->a, &TI16); }
    if (n->t->tam <= 2) { *sig = consigno(n->t); return n; }
    return 0;
}
static int multiplica(struct ns *e, struct nodo *n, int dst)
{
    struct nodo *a = n->a, *b = n->b; int sz = SZ(n->t), sa = 0, sb = 0;
    if (n->t->k == K_FIX) return ayuda(e, b->t->k == K_FIX ? AY_MULFF : AY_MULFI, a, b, dst);
    struct nodo *x = sz == 2 ? a : en16(e, a, &sa), *y = sz == 2 ? b : en16(e, b, &sb);
    if (b->op == N_NUM) {
        uint32_t v = (uint32_t)(b->v < 0 ? -b->v : b->v); if (sz == 2) v &= 0xFFFF; while (v && !(v & 1)) v >>= 1;
        int c = unos(v); if (c <= 2 || !(v & (v + 1)) || (c == 3 && sz == 2)) { int r = en_d(e, a, dst); int era = e->g->oc >> r & 1; if (!era) e->g->oc |= (uint16_t)(1u << r); int q = libres_d(e) ? por_cte(e, r, b->v, sz) : -1; if (!era) e->g->oc &= (uint16_t)~(1u << r); if (q >= 0) return q; if (sz == 2) { op2(e, "muls", 2, OI(b->v), OD(r)); return r; } if (!x) { if (dst < 0) suelta_d(e, r); } else { if (dst < 0) suelta_d(e, r); } }
    }
    if (x && y && !((sa == 1 && sb == 0) || (sa == 0 && sb == 1))) {
        const char *mn = sa == 0 || sb == 0 ? "mulu" : "muls"; if (sz == 2) mn = "muls";
        if (nd(y) > nd(x) && !hay_llamada(x) && !hay_llamada(y)) { struct nodo *z = x; x = y; y = z; }
        if (dst >= 0 && usa_reg(y, dst)) { if (!usa_reg(x, dst) && !hay_llamada(x) && !hay_llamada(y)) { struct nodo *z = x; x = y; y = z; } else { int r = multiplica(e, n, -1); mov_d(e, OD(r), sz, dst); suelta_d(e, r); return dst; } }
        int r; struct oper o;
        if (hay_llamada(y) || nd(y) >= libres_d(e)) { r = en_d(e, x, -1); mete_regs(e, (uint16_t)(1u << r)); suelta_d(e, r); o = carga(e, y); if (o.k == O_A) o = en_reg(e, o, 2); r = dst >= 0 && o.k == O_D && o.r == dst ? temp_d(e) : dst >= 0 ? dst : temp_d(e); saca_regs(e, (uint16_t)(1u << r)); }
        else { r = en_d(e, x, dst); o = carga(e, y); }
        op2(e, mn, 2, o, OD(r)); suelta(e, o); if (dst >= 0 && r != dst) { mov_d(e, OD(r), sz, dst); suelta_d(e, r); r = dst; } if (r != dst) e->g->oc |= (uint16_t)(1u << r); return r;
    }
    return ayuda(e, AY_MUL32, a, b, dst);
}
static int divide(struct ns *e, struct nodo *n, int dst)
{
    struct nodo *a = n->a, *b = n->b; int sz = SZ(n->t), sig = consigno(n->t), resto = n->v == '%';
    if (n->t->k == K_FIX) return resto ? ayuda(e, AY_MODS32, a, b, dst) : ayuda(e, b->t->k == K_FIX ? AY_DIVFF : AY_DIVFI, a, b, dst);
    if (b->op == N_NUM && b->v > 0 && !(b->v & (b->v - 1))) {
        int k = 0; while (1ll << k < b->v) k++;
        int r = en_d(e, a, dst); if (resto) op2(e, "and", sz, OI(b->v - 1), OD(r)); else if (k) despl(e, sig ? "asr" : "lsr", sz, k, r); return r;
    }
    if (sz == 2 && (!sig || (b->op == N_NUM && b->v > 0))) {
        if (dst >= 0 && usa_reg(b, dst)) { int r = divide(e, n, -1); mov_d(e, OD(r), 2, dst); suelta_d(e, r); return dst; }
        int r = en_d(e, castea(e, a, sig ? &TI32 : &TU32), dst); struct oper o;
        if (hay_llamada(b) || nd(b) >= libres_d(e)) { mete_regs(e, (uint16_t)(1u << r)); if (r != dst) suelta_d(e, r); o = en_reg(e, carga(e, b), 2); if (r != dst) r = temp_d(e); saca_regs(e, (uint16_t)(1u << r)); } else o = carga(e, b);
        if (o.k == O_MEM && o.base == B_POST) o = en_reg(e, o, 2);
        if (sig && !resto) { uint32_t l = etq_nueva(e); if (e->g->fl_r != r || e->g->fl_sz != 4) op1(e, "tst", 4, OD(r)); rama(e, "pl", l); mas_num(e, "sub", 4, b->v - 1, OD(r)); etq_pon(e, l); }
        op2(e, sig ? "divs" : "divu", 2, o, OD(r)); suelta(e, o); if (r != dst) e->g->oc |= (uint16_t)(1u << r);
        if (resto) { op1(e, "swap", 2, OD(r)); if (sig) { uint32_t l = etq_nueva(e); op1(e, "tst", 2, OD(r)); rama(e, "pl", l); op2(e, "add", 2, OI(b->v), OD(r)); etq_pon(e, l); } }
        return r;
    }
    if (sz == 2) return ayuda(e, resto ? AY_MODS16 : AY_DIVS16, a, b, dst);
    return ayuda(e, sig ? (resto ? AY_MODS32 : AY_DIVS32) : resto ? AY_MODU32 : AY_DIVU32, a, b, dst);
}
static struct oper llama_(struct ns *e, struct nodo *n);
static int en_d_(struct ns *e, struct nodo *n, int dst)                          /* un valor en un registro D: en dst, o en uno de trabajo */
{
    struct gen *g = e->g; int sz = SZ(n->t), r; struct oper o;
    if (g->mal) return dst >= 0 ? dst : 0;
#define DST (dst >= 0 ? dst : temp_d(e))
    if (n->op == N_NUM || n->op == N_SIM || lvalor(n)) {
        o = carga(e, n);
        if (dst < 0 && o.k == O_MEM && !o.vol && o.base != B_POST) for (int i = 0; i < 3; i++) if (g->tiene[i].sz == sz && mismo(&g->tiene[i].m, &o) && !((g->oc | g->fij) >> i & 1)) { suelta(e, o); g->oc |= (uint16_t)(1u << i); return i; }
        if (dst < 0) { uint16_t x = o.k == O_MEM && o.x >= 0 ? (uint16_t)(1u << o.x) : 0; (void)x; suelta(e, o); r = temp_d(e); } else r = dst;
        if (o.k == O_A) op2(e, "move", sz, o, OD(r)); else mov_d(e, o, sz, r); if (dst >= 0) suelta(e, o); return r;
    }
    switch (n->op) {
    case N_BIN: {
        int op = (int)n->v; struct nodo *a = n->a, *b = n->b;
        if (op == '*') return multiplica(e, n, dst);
        if (op == 'D' || op == '%' || op == '/') return divide(e, n, dst);
        if (op == 'L' || op == 'R') {
            const char *mn = op == 'L' ? "lsl" : consigno(n->t) ? "asr" : "lsr";
            if (b->op == N_NUM) { r = en_d(e, a, dst); despl(e, mn, sz, (int)b->v, r); return r; }
            if (dst >= 0 && usa_reg(b, dst)) { r = en_d(e, n, -1); mov_d(e, OD(r), sz, dst); suelta_d(e, r); return dst; }
            struct nodo *q = b->t->tam < 2 ? castea(e, b, &TI16) : b;
            if (hay_llamada(b) || nd(b) + 1 > libres_d(e) - 1) { r = en_d(e, a, -1); mete_regs(e, (uint16_t)(1u << r)); suelta_d(e, r); o = en_reg(e, carga(e, q), 2); r = DST; saca_regs(e, (uint16_t)(1u << r)); } else { r = en_d(e, a, dst); o = en_reg(e, carga(e, q), 2); }
            op2(e, mn, sz, o, OD(r)); suelta(e, o); if (r != dst) g->oc |= (uint16_t)(1u << r); return r;
        }
        int conm = op != '-', ca = hay_llamada(a), cb = hay_llamada(b);
        if (conm && !ca && !cb && b->op != N_NUM && b->op != N_SIM && ((nd(b) > nd(a) && !(dst >= 0 && usa_reg(a, dst) && !usa_reg(b, dst))) || (dst >= 0 && usa_reg(b, dst) && !usa_reg(a, dst)))) { struct nodo *z = a; a = b; b = z; }
        if (dst >= 0 && usa_reg(b, dst)) { r = en_d(e, n, -1); mov_d(e, OD(r), sz, dst); suelta_d(e, r); return dst; }
        const char *mn = op == '+' ? "add" : op == '-' ? "sub" : op == '&' ? "and" : op == '|' ? "or" : "eor";
        if (es_a(a->t) || es_a(b->t)) { r = temp_a(e); g->oc &= (uint16_t)~(0x100u << r); r = en_a(e, n, -1); int d = DST; op2(e, "move", 4, OA(r), OD(d)); suelta(e, OA(r)); return d; }
        if (cb || (nd(b) && nd(b) >= libres_d(e) - (dst < 0))) { r = en_d(e, a, -1); mete_regs(e, (uint16_t)(1u << r)); suelta_d(e, r); o = carga(e, b); if (o.k == O_MEM) o = en_reg(e, o, sz); r = DST; if (o.k == O_D && o.r == r) { g->oc |= (uint16_t)(1u << r); int q = temp_d(e); mov_d(e, o, sz, q); o = OD(q); } saca_regs(e, (uint16_t)(1u << r)); }
        else { r = en_d(e, a, dst); o = carga(e, b); }
        if (o.k == O_IMM && (op == '+' || op == '-')) { mas_num(e, mn, sz, o.d, OD(r)); return r; }
        if (o.k == O_IMM && sz == 4 && op != '^' && o.d >= -128 && o.d < 128 && libres_d(e)) o = en_reg(e, o, 4);
        if (o.k == O_IMM) o.d = sz == 1 ? o.d & 0xFF : sz == 2 ? o.d & 0xFFFF : o.d;
        if ((o.k == O_A && op != '+' && op != '-') || (op == '^' && o.k == O_MEM)) o = en_reg(e, o, sz);
        op2(e, mn, sz, o, OD(r)); suelta(e, o); if (r != dst) g->oc |= (uint16_t)(1u << r); return r; }
    case N_NEG: r = en_d(e, n->a, dst); op1(e, "neg", sz, OD(r)); return r;
    case N_INV: r = en_d(e, n->a, dst); op1(e, "not", sz, OD(r)); return r;
    case N_ABS: { r = en_d(e, n->a, dst); uint32_t l = etq_nueva(e); if (g->fl_r != r || g->fl_sz != sz) op1(e, "tst", sz, OD(r)); rama(e, "pl", l); op1(e, "neg", sz, OD(r)); etq_pon(e, l); return r; }
    case N_MIN: case N_MAX: {
        struct nodo *a = n->a, *b = n->b; if (dst >= 0 && usa_reg(b, dst)) { if (!usa_reg(a, dst) && !hay_llamada(a) && !hay_llamada(b)) { struct nodo *z = a; a = b; b = z; } else { r = en_d(e, n, -1); mov_d(e, OD(r), sz, dst); suelta_d(e, r); return dst; } }
        if (hay_llamada(b) || (nd(b) && nd(b) >= libres_d(e) - (dst < 0))) { r = en_d(e, a, -1); mete_regs(e, (uint16_t)(1u << r)); suelta_d(e, r); o = en_reg(e, carga(e, b), sz); r = DST; saca_regs(e, (uint16_t)(1u << r)); } else { r = en_d(e, a, dst); o = carga(e, b); }
        if (o.k == O_MEM || (o.k == O_IMM && sz == 4)) o = en_reg(e, o, sz);
        uint32_t l = etq_nueva(e); int s = consigno(n->t); op2(e, "cmp", sz, o, OD(r)); rama(e, n->op == N_MIN ? (s ? "le" : "ls") : s ? "ge" : "cc", l); mov_d(e, o, sz, r); etq_pon(e, l); suelta(e, o); if (r != dst) g->oc |= (uint16_t)(1u << r); return r; }
    case N_CAST: {
        struct tipo *t = n->t, *s = n->a->t; struct nodo *a = n->a;
        if (es_a(s)) { o = lvalor(a) ? carga(e, a) : OA(en_a(e, a, -1)); suelta(e, o); r = DST; op2(e, "move", 4, o, OD(r)); return r; }
        if (s->k == K_FIX && t->tam == 2) { if (lvalor(a)) { o = carga(e, a); if (o.k == O_MEM) { suelta(e, o); r = DST; mov_d(e, o, 2, r); return r; } } r = en_d(e, a, dst); op1(e, "swap", 2, OD(r)); return r; }
        if (t->k == K_FIX && s->k != K_FIX && !n->f) { r = en_d(e, s->tam == 1 ? castea(e, a, s->k == K_I8 ? &TI16 : &TU16) : a, dst); op1(e, "swap", 2, OD(r)); op1(e, "clr", 2, OD(r)); return r; }
        if (t->tam <= s->tam) return en_d(e, a, dst);
        int ss = consigno(s);
        if (ss) { r = en_d(e, a, dst); if (s->tam == 1) op1(e, "ext", 2, OD(r)); if (t->tam == 4) op1(e, "ext", 4, OD(r)); return r; }
        if (directo(a)) { o = carga(e, a); int usa = o.k == O_D || (o.k == O_MEM && o.x >= 0); if (o.k == O_MEM && o.x < 0) o = o; suelta(e, o); if (dst >= 0) r = dst; else { if (usa) g->oc |= (uint16_t)(1u << (o.k == O_D ? o.r : o.x)); r = temp_d(e); if (usa) g->oc &= (uint16_t)~(1u << (o.k == O_D ? o.r : o.x)); g->oc |= (uint16_t)(1u << r); }
            if (!((o.k == O_D && o.r == r) || (o.k == O_MEM && o.x == r))) { op2(e, "moveq", 4, OI(0), OD(r)); mov_d(e, o, (int)s->tam, r); if (o.k == O_MEM) g->tiene[r].sz = 0; g->fl_r = -1; return r; }
            mov_d(e, o, (int)s->tam, r); }
        else r = en_d(e, a, dst);
        op2(e, "and", (int)t->tam, OI(s->tam == 1 ? 0xFF : 0xFFFF), OD(r)); return r; }
    case N_CMP: case N_Y: case N_O: case N_NO: {
        uint32_t l0 = etq_nueva(e), l1 = etq_nueva(e); salta(e, n, l0, 0); r = DST; op2(e, "moveq", 4, OI(1), OD(r)); rama(e, "ra", l1); etq_pon(e, l0); op2(e, "moveq", 4, OI(0), OD(r)); etq_pon(e, l1); return r; }
    case N_COND: {                                                              /* cada rama lee antes de escribir: dst puede salir en las dos */
        uint32_t l0 = etq_nueva(e), l1 = etq_nueva(e); salta(e, n->a, l0, 0); r = DST;
        uint16_t oc = g->oc; (void)en_d(e, n->b, r); rama(e, "ra", l1); etq_pon(e, l0); g->oc = oc; (void)en_d(e, n->c, r); etq_pon(e, l1); g->oc = oc; return r; }
    case N_LLAMA: o = llama_(e, n); r = o.r; if (o.k == O_A) { r = DST; op2(e, "move", 4, o, OD(r)); suelta(e, o); return r; } if (dst >= 0) { mov_d(e, o, sz, dst); suelta(e, o); return dst; } return r;
    case N_INTEGRA: o = carga(e, n); r = DST; mov_d(e, o, sz, r); return r;
    default: { int ra = en_a(e, n, -1); r = DST; op2(e, "move", 4, OA(ra), OD(r)); suelta(e, OA(ra)); return r; }
    }
#undef DST
}
static int en_d(struct ns *e, struct nodo *n, int dst)                           /* mientras tanto, nadie mas usa dst */
{
    struct gen *g = e->g; uint16_t m = dst >= 0 ? (uint16_t)(1u << dst) : 0; if ((g->oc | g->fij) & m) m = 0;
    g->oc |= m; int r = en_d_(e, n, dst); g->oc &= (uint16_t)~m; return r;
}
static int en_a_(struct ns *e, struct nodo *n, int dst);
static int en_a(struct ns *e, struct nodo *n, int dst)
{
    struct gen *g = e->g; uint16_t m = dst >= 0 ? (uint16_t)(0x100u << dst) : 0; if ((g->oc | g->fij) & m) m = 0;
    g->oc |= m; int r = en_a_(e, n, dst); g->oc &= (uint16_t)~m; return r;
}
static int en_a_(struct ns *e, struct nodo *n, int dst)                          /* un puntero, en un registro A */
{
    struct gen *g = e->g; int r; struct oper o; if (g->mal) return dst >= 0 ? dst : 0;
#define DST (dst >= 0 ? dst : temp_a(e))
    switch (n->op) {
    case N_NUM: r = DST; if (!n->v) op2(e, "sub", 4, OA(r), OA(r)); else op2(e, "lea", 4, OM(B_ABS, 0, 0, (int32_t)(uint32_t)n->v), OA(r)); return r;
    case N_SIM: r = DST; op2(e, "lea", 4, OM(B_ABS, 0, n->s, 0), OA(r)); return r;
    case N_VAR: case N_CAMPO: case N_INDEX: case N_DEREF: o = carga(e, n); suelta(e, o); r = DST; if (o.k == O_A && o.r == r) return r; op2(e, "move", 4, o, OA(r)); return r;
    case N_DIR: o = dirige(e, n->a); if (dst < 0 && o.k == O_MEM && o.base == B_IND && o.x < 0 && !o.d && (g->oc >> (8 + o.r) & 1)) return o.r; suelta(e, o); r = DST; if (o.base == B_IND && o.x < 0 && !o.d) { if (o.r != r) op2(e, "move", 4, OA(o.r), OA(r)); } else op2(e, "lea", 4, o, OA(r)); return r;
    case N_BIN: {
        struct nodo *b = n->b;
        if (b->op == N_NUM) { int64_t k = n->v == '+' ? b->v : -b->v; o = base_de(e, n->a); int64_t d = o.d + k; if (o.base == B_ABS || (o.x < 0 && d >= -32000 && d < 32000)) { suelta(e, o); r = DST; if (o.base == B_IND && o.r == r) { mas_num(e, "add", 4, d, OA(r)); return r; } o.d = (int32_t)d; if (d || o.base != B_IND) op2(e, "lea", 4, o, OA(r)); else op2(e, "move", 4, OA(o.r), OA(r)); return r; } suelta(e, o); r = DST; op2(e, "lea", 4, o, OA(r)); op2(e, "add", 4, OI(k), OA(r)); return r; }
        if (dst >= 0 && usa_reg(b, 8 + dst)) { r = en_a(e, n, -1); op2(e, "move", 4, OA(r), OA(dst)); suelta(e, OA(r)); return dst; }
        int w = b->op == N_CAST && b->a->t->k == K_I16; if (hay_llamada(b)) { int ra = en_a(e, n->a, -1); mete_regs(e, (uint16_t)(0x100u << ra)); suelta(e, OA(ra)); int rb = en_d(e, b, -1); r = DST; saca_regs(e, (uint16_t)(0x100u << r)); op2(e, n->v == '+' ? "add" : "sub", 4, OD(rb), OA(r)); suelta_d(e, rb); return r; }
        r = en_a(e, n->a, dst); o = carga(e, w ? b->a : b); op2(e, n->v == '+' ? "add" : "sub", w ? 2 : 4, o, OA(r)); suelta(e, o); if (r != dst) g->oc |= (uint16_t)(0x100u << r); return r; }
    case N_CAST: if (es_a(n->a->t)) return en_a(e, n->a, dst); o = carga(e, n->a); suelta(e, o); r = DST; op2(e, "move", 4, o, OA(r)); return r;
    case N_COND: { uint32_t l0 = etq_nueva(e), l1 = etq_nueva(e); salta(e, n->a, l0, 0); r = DST; uint16_t oc = g->oc; (void)en_a(e, n->b, r); rama(e, "ra", l1); etq_pon(e, l0); g->oc = oc; (void)en_a(e, n->c, r); etq_pon(e, l1); g->oc = oc; return r; }
    case N_LLAMA: o = llama_(e, n); if (o.k == O_D) { r = DST; op2(e, "move", 4, o, OA(r)); suelta(e, o); return r; } if (dst >= 0) { if (o.r != dst) op2(e, "move", 4, o, OA(dst)); suelta(e, o); return dst; } return o.r;
    case N_INTEGRA: o = carga(e, n); suelta(e, o); r = DST; if (!(o.k == O_A && o.r == r)) op2(e, "move", 4, o, OA(r)); return r;
    default: { int d = en_d(e, n, -1); r = DST; op2(e, "move", 4, OD(d), OA(r)); suelta_d(e, d); return r; }
    }
#undef DST
}
/* ---------------------------------------------------------------- llamar */
static struct oper llama_(struct ns *e, struct nodo *n)
{
    struct gen *g = e->g; uint16_t vivos = g->oc; int32_t sp0; if (g->mal) return OD(0);
    if (n->sim) vivos &= 0x0307;                                               /* los demas los conserva la funcion */
    mete_regs(e, vivos); uint16_t resto = g->oc & (uint16_t)~vivos; g->oc = resto; sp0 = g->sp;
    struct { struct nodo *n; int8_t r; uint8_t hecho; } A[24]; int na = 0, d = 0, a = 0, pila = 0;
    for (struct nodo *x = n->b; x; x = x->sig) { if (na >= 24) { errn(e, n, "demasiados argumentos", 0, 0); g->mal = 1; return OD(0); } A[na].n = x->a; A[na].hecho = 0; if (es_a(x->t)) A[na].r = a < 2 ? (int8_t)(8 + a++) : -1; else A[na].r = d < 3 ? (int8_t)d++ : -1; if (A[na].r < 0) pila++; na++; }
    for (int i = na - 1; i >= 0; i--) if (A[i].r < 0) { struct oper o = es_a(A[i].n->t) ? OA(en_a(e, A[i].n, -1)) : OD(en_d(e, A[i].n, -1)); mete_regs(e, (uint16_t)(1u << (o.k == O_A ? 8 + o.r : o.r))); suelta(e, o); A[i].hecho = 1; }
    int fp = -1, nl = 0; int8_t orden_[24];
    if (!n->sim) { int r = en_a(e, n->a, -1); if (r < 2) { g->oc &= (uint16_t)~(0x100u << r); g->oc |= 0x300; int q = temp_a(e); g->oc &= (uint16_t)~0x300; op2(e, "move", 4, OA(r), OA(q)); r = q; } fp = r; }
    for (int i = 0; i < na; i++) if (!A[i].hecho && hay_llamada(A[i].n)) { struct oper o = es_a(A[i].n->t) ? OA(en_a(e, A[i].n, -1)) : OD(en_d(e, A[i].n, -1)); mete_regs(e, (uint16_t)(1u << (o.k == O_A ? 8 + o.r : o.r))); suelta(e, o); A[i].hecho = 1; orden_[nl++] = A[i].r; }
    for (;;) {                                                                  /* primero los que mas sitio piden */
        int m = -1, c = -1; for (int i = 0; i < na; i++) if (!A[i].hecho) { int k = nd(A[i].n); if (k > c) { c = k; m = i; } }
        if (m < 0) break;
        A[m].hecho = 1; int r = A[m].r; if (r >= 8) { int q = en_a(e, A[m].n, r - 8); (void)q; g->oc |= (uint16_t)(1u << r); } else { (void)en_d(e, A[m].n, r); g->oc |= (uint16_t)(1u << r); }
    }
    while (nl--) saca_regs(e, (uint16_t)(1u << orden_[nl]));
    struct ins *i = pon_i(e, I_JSR); if (n->sim) { i->s = n->sim->eti; } else i->a = OM(B_IND, fp, 0, 0);
    olvida(e); g->oc = resto; g->sp = sp0; if (pila) { mas_num(e, "add", 4, 4 * pila, OA(7)); g->usados &= 0x7FFF; }
    if (n->t->k == K_VOID) { saca_regs(e, vivos); g->oc = resto | vivos; return NADA(); }
    int A_ = es_a(n->t), bit = A_ ? 8 : 0; struct oper o = A_ ? OA(0) : OD(0);
    if (vivos >> bit & 1) { g->oc = resto | vivos; int r = A_ ? temp_a(e) : temp_d(e); op2(e, "move", 4, o, A_ ? OA(r) : OD(r)); o.r = (uint8_t)r; }
    g->oc = resto | vivos | (uint16_t)(1u << (bit + o.r)); saca_regs(e, vivos); return o;
}

/* ---------------------------------------------------------------- las condiciones */
static void compara_(struct ns *e, struct nodo *n, uint32_t l, int si)
{
    struct nodo *a = n->a, *b = n->b; int op = (int)n->v, sz = SZ(a->t), sg = consigno(a->t); struct gen *g = e->g; struct oper x, y;
    if (!si) { static const char A[] = "en<gl>", B[] = "neg<>l"; for (int i = 0; A[i]; i++) if (A[i] == op) { op = B[i]; break; } }
    static const char *const C[2][6] = { { "eq", "ne", "cs", "hi", "ls", "cc" }, { "eq", "ne", "lt", "gt", "le", "ge" } }, *const V[2][6] = { { "eq", "ne", "hi", "cs", "cc", "ls" }, { "eq", "ne", "gt", "lt", "ge", "le" } };
    int k = op == 'e' ? 0 : op == 'n' ? 1 : op == '<' ? 2 : op == '>' ? 3 : op == 'l' ? 4 : 5;
    if (es_a(a->t)) {
        if (b->op == N_NUM && !b->v) { x = carga(e, a); if (x.k == O_A) { struct oper z = OI(0); op2(e, "cmp", 2, z, x); } else if (x.k == O_IMS) { suelta(e, x); return rama(e, k == 1 ? "ra" : "f", l); } else op1(e, "tst", 4, x); suelta(e, x); rama(e, C[0][k], l); return; }
        int r = en_a(e, a, -1); y = b->op == N_SIM ? OS(b->s) : carga(e, b); op2(e, "cmp", 4, y, OA(r)); suelta(e, y); suelta(e, OA(r)); rama(e, C[0][k], l); return;
    }
    if (b->op == N_NUM && !b->v) {
        if (a->op == N_BIN && a->v == '&' && k < 2 && a->b->op == N_NUM && unos((uint32_t)a->b->v) == 1 && !hay_llamada(a->a)) {   /* un bit solo */
            int bit = 0; while (!((uint32_t)a->b->v >> bit & 1)) bit++;
            struct nodo *q = a->a; if (directo(q) || q->t->tam == 1) { x = carga(e, q); if (x.k == O_A || x.k == O_IMS || x.k == O_IMM) x = en_reg(e, x, sz); if (x.k == O_MEM && (x.vol || x.base == B_POST) && q->t->tam > 1) x = en_reg(e, x, sz); if (x.k == O_MEM) x.d += SZ(q->t) - 1 - bit / 8, bit &= 7; op2(e, "btst", x.k == O_D ? 4 : 1, OI(bit), x); suelta(e, x); rama(e, C[0][k], l); return; }
        }
        x = carga(e, a); if (x.k == O_IMM || x.k == O_IMS) x = en_reg(e, x, sz);
        if (x.k == O_MEM && !x.vol && x.base != B_POST) for (int i = 0; i < 8; i++) if (g->tiene[i].sz == sz && mismo(&g->tiene[i].m, &x)) { suelta(e, x); x = ya_en(e, i); break; }
        int ya = x.k == O_D && g->fl_r == x.r && g->fl_sz == sz && (g->fl_lim || k < 2 || (sg && (k == 2 || k == 5))); if (!ya) op1(e, "tst", sz, x);
        suelta(e, x); if (!sg && k == 2) return; if (!sg && k == 5) { rama(e, "ra", l); return; }
        rama(e, sg && k == 2 ? "mi" : sg && k == 5 ? "pl" : !sg && k == 3 ? "ne" : !sg && k == 4 ? "eq" : C[1][k], l); return;
    }
    if (b->op == N_NUM || b->op == N_SIM) {
        y = carga(e, b); if (y.k == O_IMM) y.d = sz == 1 ? y.d & 0xFF : sz == 2 ? (int16_t)y.d : y.d;
        x = carga(e, a); if (x.k == O_A || x.k == O_IMS || x.k == O_IMM || (x.k == O_MEM && x.base == B_ABS && 0)) x = en_reg(e, x, sz);
        if (x.k == O_MEM && !x.vol && x.base != B_POST) for (int i = 0; i < 8; i++) if (g->tiene[i].sz == sz && mismo(&g->tiene[i].m, &x)) { suelta(e, x); x = ya_en(e, i); break; }
        if (sz == 4 && y.k == O_IMM && y.d >= -128 && y.d < 128 && libres_d(e)) { if (x.k == O_MEM) { int r = temp_d(e); op2(e, "moveq", 4, y, OD(r)); op2(e, "cmp", 4, x, OD(r)); suelta_d(e, r); suelta(e, x); rama(e, V[sg][k], l); return; } y = en_reg(e, y, 4); }
        op2(e, "cmp", sz, y, x); suelta(e, y); suelta(e, x); rama(e, C[sg][k], l); return;
    }
    int cb = hay_llamada(b), gira = 0;
    if (cb || (nd(b) && nd(b) >= libres_d(e) - 1)) { int r = en_d(e, a, -1); mete_regs(e, (uint16_t)(1u << r)); suelta_d(e, r); y = carga(e, b); if (y.k == O_MEM) y = en_reg(e, y, sz); r = temp_d(e); saca_regs(e, (uint16_t)(1u << r)); x = OD(r); }
    else {
        if (directo(b) && !directo(a)) { x = OD(en_d(e, a, -1)); y = carga(e, b); } else { x = carga(e, a); if (x.k == O_MEM && nd(b)) x = en_reg(e, x, sz); y = carga(e, b); }
        if (x.k != O_D) { if (y.k == O_D) { struct oper z = x; x = y; y = z; gira = 1; } else x = en_reg(e, x, sz); }
    }
    if (y.k == O_A) y = en_reg(e, y, sz);
    op2(e, "cmp", sz, y, x); suelta(e, x); suelta(e, y); rama(e, (gira ? V : C)[sg][k], l);
}
static void salta(struct ns *e, struct nodo *n, uint32_t l, int si)              /* a l, si la condicion es si */
{
    if (e->g->mal) return;
    if (n->op == N_NUM) { if ((n->v != 0) == si) rama(e, "ra", l); return; }
    if (n->op == N_NO) { salta(e, n->a, l, !si); return; }
    if (n->op == N_CMP) { compara_(e, n, l, si); return; }
    if (n->op == N_Y || n->op == N_O) {
        if ((n->op == N_O) == (si != 0)) { salta(e, n->a, l, si); salta(e, n->b, l, si); }
        else { uint32_t f = etq_nueva(e); salta(e, n->a, f, !si); salta(e, n->b, l, si); etq_pon(e, f); }
        return;
    }
    struct oper x = carga(e, n); if (x.k == O_IMS || x.k == O_IMM) x = en_reg(e, x, 1); op1(e, "tst", 1, x); suelta(e, x); rama(e, si ? "ne" : "eq", l);
}

/* ---------------------------------------------------------------- las ordenes */
static void copia_mem(struct ns *e, struct nodo *a, struct nodo *b, uint32_t n)  /* una estructura encima de otra */
{
    int rb, ra; struct nodo *da = a_dir(e, a), *db = a_dir(e, b); rb = en_a(e, db, -1); if (!(e->g->oc >> (8 + rb) & 1)) { int r = temp_a(e); op2(e, "move", 4, OA(rb), OA(r)); rb = r; }
    ra = en_a(e, da, -1); if (!(e->g->oc >> (8 + ra) & 1)) { int r = temp_a(e); op2(e, "move", 4, OA(ra), OA(r)); ra = r; }
    int par = alin(a->t) == 2, u = par ? 4 : 1; uint32_t k = n / (uint32_t)u; struct oper x = OM(B_POST, rb, 0, 0), y = OM(B_POST, ra, 0, 0);
    if (k <= 6) while (k--) op2(e, "move", u, x, y); else { int r = temp_d(e); mov_d(e, OI(k - 1), 2, r); uint32_t l = etq_nueva(e); etq_pon(e, l); op2(e, "move", u, x, y); struct ins *i = pon_i(e, I_RAMA); dcp(i->mn, "dbra", sizeof i->mn); i->a = OD(r); i->etq = l; toca_d(e, r); suelta_d(e, r); }
    if (par && (n & 2)) op2(e, "move", 2, x, y);
    suelta(e, OA(ra)); suelta(e, OA(rb));
}
static void s_asig(struct ns *e, struct nodo *a, struct nodo *b)
{
    int sz = SZ(a->t); struct oper x, y;
    if (a->t->k == K_STR) { copia_mem(e, a, b, a->t->tam); return; }
    if (a->op == N_VAR && a->sim->clase == C_LOCAL && !a->sim->enmem && a->sim->reg >= 0) { int r = a->sim->reg; if (r >= 8) (void)en_a(e, b, r - 8); else (void)en_d(e, b, r); return; }
    if (es_a(a->t)) { if (b->op == N_NUM) y = OI(b->v); else if (b->op == N_SIM) y = OS(b->s); else y = carga(e, b); }
    else if (b->op == N_NUM || b->op == N_SIM) y = carga(e, b);
    else if (directo(b)) { y = carga(e, b); if (y.k == O_MEM && (hay_llamada(a) || (y.base == B_POST) || sz == 1 || nd(a) || y.x >= 0)) y = en_reg(e, y, sz); }
    else y = OD(en_d(e, b, -1));
    x = dirige(e, a); { struct nodo *q = base_var(a); if (q->op == N_DEREF && q->a->op == N_NUM) x.vol = 1; }
    if (y.k == O_IMM) {
        int32_t v = sz == 1 ? y.d & 0xFF : sz == 2 ? y.d & 0xFFFF : y.d; y.d = v;
        if (!v && !x.vol) { op1(e, "clr", sz, x); suelta(e, x); return; }
        if (sz == 4 && y.d >= -128 && y.d < 128 && libres_d(e)) y = en_reg(e, y, 4);
    }
    op2(e, "move", sz, y, x); suelta(e, x); suelta(e, y);
}
static void s_asigop(struct ns *e, struct nodo *n)
{
    struct nodo *a = n->a, *b = n->b; int sz = SZ(a->t), op = (int)n->v; struct oper x, y; const char *mn = op == '+' ? "add" : op == '-' ? "sub" : op == '&' ? "and" : op == '|' ? "or" : "eor";
    int suma = op == '+' || op == '-', aa = es_a(a->t);
    if (aa && b->op != N_NUM && b->op == N_CAST && b->a->t->k == K_I16) { y = carga(e, b->a); sz = 2; } else y = directo(b) ? carga(e, b) : OD(en_d(e, b, -1));
    if (hay_llamada(a) && y.k == O_MEM) y = en_reg(e, y, sz);
    x = dirige(e, a); { struct nodo *q = base_var(a); if (q->op == N_DEREF && q->a->op == N_NUM) x.vol = 1; }
    if (y.k == O_IMM && suma) { if (x.k == O_MEM && sz == 4 && (y.d > 8 || y.d < -8) && y.d < 128 && y.d > -128 && libres_d(e)) { y = en_reg(e, y, 4); op2(e, mn, 4, y, x); } else mas_num(e, mn, sz, y.d, x); suelta(e, y); suelta(e, x); return; }
    if (y.k == O_IMM) y.d = sz == 1 ? y.d & 0xFF : sz == 2 ? y.d & 0xFFFF : y.d;
    if (aa && x.k == O_MEM && sz == 2) { int r = en_reg(e, y, 2).r; if (!(e->g->oc >> r & 1)) { int q = temp_d(e); mov_d(e, OD(r), 2, q); r = q; } op1(e, "ext", 4, OD(r)); y = OD(r); sz = 4; }
    if (x.k == O_MEM && (y.k == O_MEM || y.k == O_A)) y = en_reg(e, y, sz);
    if (x.k == O_D && ((op == '^' && y.k == O_MEM) || (y.k == O_A && !suma))) y = en_reg(e, y, sz);
    op2(e, mn, sz, y, x); suelta(e, x); suelta(e, y);
}
static APARTE void s_asm(struct ns *e, struct nodo *n)
{
    struct tx t; dzero(&t, sizeof t); struct gen *g = e->g; uint32_t lin = (uint32_t)n->v; int nueva = 1;
    for (const char *p = n->s; *p; ) {
        if (nueva) { tx_pon(&t, "        linea \""); tx_pon(&t, e->arc[n->arch].ruta); tx_pon(&t, "\","); tx_num(&t, lin); tx_c(&t, '\n'); nueva = 0; }
        if (*p == '{') {
            const char *q = p + 1, *f = q; while (*f && *f != '}' && *f != '\n') f++;
            if (*f == '}') {
                const char *nom = unico(e, q, (uint32_t)(f - q)); struct sim *s = 0; for (struct lig *l = (struct lig *)(void *)n->d; l; l = l->sig) if (l->nom == nom && l->s) { s = l->s; break; }
                if (s) { struct oper o = en_pila(e, var_op(e, s)); if (o.k == O_D || o.k == O_A) { tx_c(&t, o.k == O_D ? 'd' : 'a'); tx_num(&t, o.r); } else { tx_num(&t, o.d); if (o.base == B_ARG) tx_pon(&t, "+_args"); tx_pon(&t, "(sp)"); } p = f + 1; continue; }
                struct sim *gl = global(e, nom); if (gl && (gl->clase == C_VAR || gl->clase == C_FUN)) { tx_pon(&t, gl->eti); p = f + 1; continue; } if (gl && gl->clase == C_CONST) { struct nodo *v = valor_de(e, gl); tx_pon(&t, sim_txt(e, v)); p = f + 1; continue; }
                errn(e, n, "en asm: no conozco {", nom, "}"); p = f + 1; continue;
            }
        }
        tx_c(&t, *p); if (*p++ == '\n') { lin++; nueva = *p != 0; }
    }
    if (t.n && t.d[t.n - 1] != '\n') tx_c(&t, '\n');
    struct ins *i = pon_i(e, I_TXT); char *d = (char *)nuevo(e, t.n + 1); if (d && t.d) dmov(d, t.d, t.n); i->s = d ? d : ""; if (t.err) e->memoria = 1; tx_libera(&t);
    olvida(e); g->ult_lin = 0;
}
static int con_sigue(const struct nodo *n)                                       /* ¿hay un continue de este bucle? */
{
    for (; n; n = n->sig) { if (n->op == S_SIGUE || n->op == S_ASM) return 1; if (n->op == S_SI && (con_sigue(n->b) || con_sigue(n->c))) return 1; if (n->op == S_EXPR || n->op == S_ASIG) continue; }
    return 0;
}
static void s_uno(struct ns *e, struct nodo *n)
{
    struct gen *g = e->g; uint32_t l0, l1, r0 = g->rompe, s0 = g->sigue;
    switch (n->op) {
    case S_EXPR: if (n->a->op == N_INTEGRA) sts(e, n->a); else { struct oper o = llama_(e, n->a); suelta(e, o); } break;
    case S_ASIG: s_asig(e, n->a, n->b); break;
    case S_ASIGOP: s_asigop(e, n); break;
    case S_SI: l0 = etq_nueva(e); salta(e, n->a, l0, 0); sts(e, n->b); if (n->c) { l1 = etq_nueva(e); rama(e, "ra", l1); etq_pon(e, l0); sts(e, n->c); etq_pon(e, l1); } else etq_pon(e, l0); break;
    case S_MIENTRAS: {                                                           /* la condicion, abajo: un salto menos por vuelta */
        l0 = etq_nueva(e); l1 = etq_nueva(e); uint32_t f = etq_nueva(e); int siempre = n->a->op == N_NUM; g->rompe = f; g->sigue = l1; int dos = !siempre && !hay_llamada(n->a) && !con_sigue(n->b); if (dos) salta(e, n->a, f, 0); else if (!siempre) rama(e, "ra", l1);
        etq_pon(e, l0); sts(e, n->b); if (!dos) etq_pon(e, l1);
        g->fij = (uint16_t)n->d->v; salta(e, n->a, l0, 1); etq_pon(e, f); break; }
    case S_CUENTA: {
        l0 = etq_nueva(e); l1 = etq_nueva(e); uint32_t f = etq_nueva(e); g->rompe = f; g->sigue = l1; struct oper c = var_op(e, n->sim); if (c.k == O_D) mov_d(e, OI(n->v - 1), 2, c.r); else op2(e, "move", 2, OI(n->v - 1), c);
        etq_pon(e, l0); sts(e, n->b); if (con_sigue(n->b)) etq_pon(e, l1);
        g->fij = (uint16_t)n->d->v; sts(e, n->c); g->fij = (uint16_t)n->d->v;
        if (c.k == O_D) { struct ins *i = pon_i(e, I_RAMA); dcp(i->mn, "dbra", sizeof i->mn); i->a = c; i->etq = l0; toca_d(e, c.r); } else { op2(e, "subq", 2, OI(1), c); rama(e, "cc", l0); }
        etq_pon(e, f); break; }
    case S_PARA: {
        l0 = etq_nueva(e); l1 = etq_nueva(e); uint32_t f = etq_nueva(e), t = etq_nueva(e); g->rompe = f; g->sigue = l1; int sz = SZ(n->a->t); struct oper i = var_op(e, n->sim);
        struct nodo *q = nn(e, N_CMP, n->a, n->b); q->v = n->v > 0 ? '<' : '>'; q->t = &TB; (void)t;
        if (!n->f) salta(e, q, f, 0);
        etq_pon(e, l0); sts(e, n->c); if (con_sigue(n->c)) etq_pon(e, l1);
        g->fij = (uint16_t)n->d->v; if (n->x) { sts(e, n->x); g->fij = (uint16_t)n->d->v; }
        if (n->v == -1 && n->b->op == N_NUM && n->b->v == -1 && sz == 2 && i.k == O_D && n->f) { struct ins *q = pon_i(e, I_RAMA); dcp(q->mn, "dbra", sizeof q->mn); q->a = i; q->etq = l0; toca_d(e, i.r); etq_pon(e, f); break; }
        mas_num(e, "add", sz, n->v, i); salta(e, q, l0, 1);
        etq_pon(e, f); break; }
    case S_ROMPE: rama(e, "ra", g->rompe); break;
    case S_SIGUE: rama(e, "ra", g->sigue); break;
    case S_RET: if (n->f) { rama(e, "ra", (uint32_t)n->v); break; } if (n->a) { if (es_a(n->a->t)) { int r = en_a(e, n->a, -1); if (r) op2(e, "move", 4, OA(r), OA(0)); suelta(e, OA(r)); } else { int r = n->a->op == N_LLAMA || nd(n->a) < 2 ? en_d(e, n->a, 0) : en_d(e, n->a, -1); if (r) mov_d(e, OD(r), SZ(n->a->t), 0); suelta_d(e, r); } } rama(e, "ra", g->fin_); break;
    case S_ASM: s_asm(e, n); break;
    default: break;
    }
    g->rompe = r0; g->sigue = s0;
}
static uint16_t activos(struct ns *e, uint32_t a, uint32_t b)                    /* los registros con una variable viva entre a y b */
{
    uint16_t m = 0; for (struct sim *s = e->loc; s; s = s->sig) if (s->reg >= 0 && s->desde <= b && s->hasta >= a) m |= (uint16_t)(1u << s->reg); return m;
}
static void sts(struct ns *e, struct nodo *l)
{
    struct gen *g = e->g; uint16_t f0 = g->fij, vivos = 0; int integra_ = l && l->op == N_INTEGRA; struct nodo *in = l;
    if (integra_) { vivos = g->oc; mete_regs(e, vivos); g->oc = 0; l = l->a; }
    if (++e->prof > 60) { g->mal = 1; errn(e, l, "demasiados bloques unos dentro de otros", 0, 0); }
    else for (struct nodo *n = l; n && !g->mal && !e->memoria; n = n->sig) {
        if (n->lin != g->ult_lin || n->arch != g->ult_a) { struct ins *i = pon_i(e, I_LIN); i->etq = n->lin; i->n = 0; i->mask = n->arch; g->ult_lin = n->lin; g->ult_a = n->arch; }
        e->a = n->arch; e->lin = n->lin; uint16_t oc = g->oc; g->fij = (uint16_t)(n->d && n->op != S_ASM ? (uint32_t)n->d->v : activos(e, (uint32_t)(n->f == 77 ? 0 : 0), 0)); s_uno(e, n); g->oc = oc;
    }
    e->prof--;
    if (integra_) { etq_pon(e, (uint32_t)in->v); saca_regs(e, vivos); g->oc = vivos; }
    g->fij = f0;
}

/* ---------------------------------------------------------------- quien vive en que registro */
static void toca(struct ns *e, struct sim *s, int escribe_)
{
    struct gen *g = e->g; if (s->clase != C_LOCAL) return;
    if (!s->entomada) { s->entomada = 1; s->desde = g->pos; s->primera = (uint8_t)(escribe_ ? 1 : 2); s->marco = (int32_t)g->bl; }
    s->hasta = g->pos; uint32_t p = 1; for (int i = 0; i < e->retorna && p < 4096; i++) p *= 8; if (s->peso < 0x7FFFFFFF - p) s->peso += p;
}
static void mira(struct ns *e, struct nodo *n);
static void llamada_en(struct ns *e, uint32_t a) { struct gen *g = e->g; if (g->lla_n >= g->lla_cap) { uint32_t c = g->lla_cap ? g->lla_cap * 2 : 64; void *d = deco_alloc(c * 8); if (!d) { e->memoria = 1; return; } if (g->lla) { dmov(d, g->lla, g->lla_n * 8); deco_free(g->lla); } g->lla = d; g->lla_cap = c; } g->lla[g->lla_n].a = a; g->lla[g->lla_n++].b = g->pos; }
static uint32_t abre_bl(struct ns *e) { struct gen *g = e->g; if (g->bl_n >= g->bl_cap) { uint32_t c = g->bl_cap ? g->bl_cap * 2 : 64; uint32_t *d = (uint32_t *)deco_alloc(c * 4); if (!d) { e->memoria = 1; return 0; } if (g->bfin) { dmov(d, g->bfin, g->bl_n * 4); deco_free(g->bfin); } g->bfin = d; g->bl_cap = c; } uint32_t a = g->bl; g->bfin[g->bl_n] = 0xFFFFFFFF; g->bl = g->bl_n++; return a; }
static void cierra_bl(struct ns *e, uint32_t a) { struct gen *g = e->g; if (g->bl < g->bl_n) g->bfin[g->bl] = g->pos; g->bl = a; }
static void bucle(struct ns *e, uint32_t ini)                                    /* lo que entra vivo en un bucle, vive hasta que acaba */
{
    struct gen *g = e->g; uint32_t fin = g->pos;
    for (struct sim *s = e->loc; s; s = s->sig) if (s->entomada && s->hasta >= ini && s->desde <= fin) {
        if (s->desde < ini) { if (s->hasta < fin) s->hasta = fin; }
        else if (s->primera != 1 || s->hasta > g->bfin[s->marco]) { s->desde = ini; if (s->hasta < fin) s->hasta = fin; }
    }
}
static void anota(struct ns *e, struct nodo *n, uint32_t a) { struct nodo *q = nn(e, N_NUM, 0, 0); q->lin = a; q->v = e->g->pos; n->d = q; }
static int nd(const struct nodo *n);
static void mira_e(struct ns *e, struct nodo *n)                                 /* una expresion, en el orden en que se calcula */
{
    struct gen *g = e->g;
    for (; n; n = n->sig) {
        if (n->op == N_VAR) { toca(e, n->sim, 0); continue; }
        if (n->op == N_NUM || n->op == N_SIM) continue;
        if (n->op == N_LLAMA) { uint32_t a = g->pos; if (n->a) mira_e(e, n->a); if (n->b) mira_e(e, n->b); g->pos++; llamada_en(e, a); g->pos++; continue; }
        if (n->op == N_INTEGRA) { uint32_t b = abre_bl(e); mira(e, n->a); if (n->sim) toca(e, n->sim, 0); cierra_bl(e, b); continue; }
        if (n->a) mira_e(e, n->a);
        if (n->b) mira_e(e, n->b);
        if (n->c) mira_e(e, n->c);
    }
}
static void mira_t(struct ns *e, struct nodo *n) { int k = n ? nd(n) : 0; if (k > e->g->pide) e->g->pide = k; mira_e(e, n); }
static void mira_lados(struct ns *e, struct nodo *n) { for (; n; n = n->sig) { if (n->op == N_VAR) { toca(e, n->sim, 0); if (n->sim->peso) n->sim->peso--; } if (n->op == N_NUM || n->op == N_SIM) continue; if (n->a && n->op != N_INTEGRA) mira_lados(e, n->a); if (n->b) mira_lados(e, n->b); if (n->c) mira_lados(e, n->c); } }
static uint16_t regs_asm(const char *s) { uint16_t m = 0; for (const char *p = s; *p; p++) if ((p == s || !(letra((uint8_t)p[-1]) || cifra(p[-1]) || p[-1] == '$' || p[-1] == '{')) && ((*p | 32) == 'd' || (*p | 32) == 'a') && p[1] >= '0' && p[1] <= '7' && !letra((uint8_t)p[2]) && !cifra(p[2])) { int b = (*p | 32) == 'a' ? 8 : 0, r = p[1] - '0'; m |= (uint16_t)(1u << (b + r)); if (p[2] == '-' && (p[3] | 32) == (*p | 32) && p[4] >= '0' && p[4] <= '7') for (int k = r; k <= p[4] - '0'; k++) m |= (uint16_t)(1u << (b + k)); } return m; }
static void mira(struct ns *e, struct nodo *l)
{
    struct gen *g = e->g; uint32_t b, ini;
    for (struct nodo *n = l; n; n = n->sig) {
        uint32_t a = g->pos;
        switch (n->op) {
        case S_EXPR: mira_t(e, n->a); break;
        case S_ASIG: mira_t(e, n->b); if (n->a->op == N_VAR && n->a->t->k != K_STR) { mira_lados(e, n->b); g->pos++; toca(e, n->a->sim, 1); } else mira_t(e, n->a); mira_lados(e, n->b); break;
        case S_ASIGOP: mira_t(e, n->b); mira_t(e, n->a); mira_lados(e, n->b); break;
        case S_SI: mira_t(e, n->a); mira_lados(e, n->a); b = abre_bl(e); mira(e, n->b); g->pos++; cierra_bl(e, b); b = abre_bl(e); mira(e, n->c); g->pos++; cierra_bl(e, b); break;
        case S_MIENTRAS: ini = ++g->pos; e->retorna++; b = abre_bl(e); mira(e, n->b); mira_t(e, n->a); mira_lados(e, n->a); g->pos++; cierra_bl(e, b); e->retorna--; bucle(e, ini); break;
        case S_CUENTA: toca(e, n->sim, 1); ini = ++g->pos; e->retorna++; b = abre_bl(e); mira(e, n->b); mira(e, n->c); toca(e, n->sim, 0); g->pos++; cierra_bl(e, b); e->retorna--; bucle(e, ini); break;
        case S_PARA: ini = ++g->pos; e->retorna++; toca(e, n->sim, 0); b = abre_bl(e); mira(e, n->c); mira(e, n->x); mira_t(e, n->a); mira_t(e, n->b); g->pos++; cierra_bl(e, b); e->retorna--; bucle(e, ini); break;
        case S_RET: if (n->a) { mira_t(e, n->a); mira_lados(e, n->a); } break;
        case S_ASM: for (struct lig *q = (struct lig *)(void *)n->d; q; q = q->sig) if (q->s) toca(e, q->s, 0); g->pos++; llamada_en(e, a); for (struct lig *q = (struct lig *)(void *)n->d; q; q = q->sig) if (q->s) toca(e, q->s, 0); g->asmr |= regs_asm(n->s); break;
        default: break;
        }
        g->pos++; if (n->op != S_ASM) anota(e, n, a);
        g->pos++;
    }
}
static void fijos_de(struct ns *e, struct nodo *l)                               /* con los registros repartidos: los que hay vivos en cada orden */
{
    for (; l; l = l->sig) {
        if (l->op >= S_EXPR && l->op != S_ASM && l->d) l->d->v = activos(e, l->d->lin, (uint32_t)l->d->v);
        if (l->op == S_ASM || l->op == N_NUM || l->op == N_SIM) continue;
        if (l->a) fijos_de(e, l->a);
        if (l->b) fijos_de(e, l->b);
        if (l->c) fijos_de(e, l->c);
        if (l->x) fijos_de(e, l->x);
    }
}
static void reparte(struct ns *e)
{
    struct gen *g = e->g; uint16_t no = g->asmr; if (g->pide >= 2) no |= 4; if (g->pide >= 4) no |= 0x80;
    { static const uint16_t Q[INTENTOS] = { 0, 0x6004 | 0x80, 0x7000 | 0xC4, 0x7800 | 0xE4, 0x7E00 | 0xF4 }; no |= Q[g->intento]; }
    for (struct sim *s = e->loc; s; s = s->sig) s->reg = -1;
    for (;;) {                                                                  /* de la que mas se usa a la que menos */
        struct sim *m = 0; for (struct sim *s = e->loc; s; s = s->sig) if (s->entomada && !s->hsig && !s->enmem && (!m || s->peso > m->peso)) m = s;
        if (!m) break;
        m->hsig = m; int A = es_a(m->t), b0 = A ? 8 : 0, r0 = A ? 1 : 2, r1 = A ? 7 : 8, cruza = 0;
        for (uint32_t i = 0; i < g->lla_n && !cruza; i++) if (m->desde <= g->lla[i].b && m->hasta >= g->lla[i].a) cruza = 1;
        for (int p = 0; p < 2 && m->reg < 0; p++) for (int r = r0; r < r1 && m->reg < 0; r++) {
            int R = b0 + r; if (no >> R & 1) continue; if (r == r0 && cruza) continue;
            if (!p && r > r0 && !(g->usados >> R & 1)) continue;               /* antes, los que ya hay que guardar */
            if (p && r > r0 && m->peso < 2) continue;
            int libre = 1; for (struct sim *s = e->loc; s && libre; s = s->sig) if (s != m && s->reg == R && s->desde <= m->hasta && s->hasta >= m->desde) libre = 0;
            if (libre) { m->reg = (int8_t)R; if (r > r0) g->usados |= (uint16_t)(1u << R); }
        }
    }
    g->prohib = 0; g->usados |= (uint16_t)(g->asmr & 0x7CF8);
    for (struct sim *s = e->loc; s; s = s->sig) { s->hsig = 0; int arg = s->param && s->entomada == 2; (void)arg; }
}

/* ---------------------------------------------------------------- repaso: lo que sobra */
static const char *contraria(const char *c) { static const char *const P[] = { "eq", "ne", "lt", "ge", "gt", "le", "cs", "cc", "hi", "ls", "mi", "pl", 0 }; for (int i = 0; P[i]; i++) if (dig(P[i], c)) return P[i ^ 1]; return 0; }
/* que registros lee y cuales cambia una instruccion. De cada D, tres trozos: el byte bajo (bits 0-7), el siguiente (24-31) y la mitad alta
 * (32-39); los A, bits 8-15; las banderas, el 16 */
typedef uint64_t regs_t;
#define BANDERAS 0x10000ull
static regs_t trozos(int r, int sz) { regs_t m = 1ull << r; if (sz > 1) m |= 1ull << (24 + r); if (sz > 2) m |= 1ull << (32 + r); return m; }
static regs_t de_mascara(uint32_t m) { regs_t x = m & 0xFF00u; for (int r = 0; r < 8; r++) if (m >> r & 1) x |= trozos(r, 4); return x; }
static regs_t lee_op(const struct oper *o, int sz) { regs_t m = 0; if (o->k == O_D) m |= trozos(o->r, sz); if (o->k == O_A) m |= 0x100ull << o->r; if (o->k == O_MEM) { if (o->base == B_IND || o->base == B_POST) m |= 0x100ull << o->r; if (o->x >= 0) m |= trozos(o->x, o->xl ? 4 : 2); } return m; }
static void usos(const struct gen *g, const struct ins *p, regs_t *lee, regs_t *pon)
{
    regs_t l = 0, w = 0; int sz = p->sz;
    switch (p->k) {
    case I_OP: {
        const char *mn = p->mn; int mira_ = dig(mn, "cmp") || dig(mn, "tst") || dig(mn, "btst"), solo = dig(mn, "move") || dig(mn, "moveq") || dig(mn, "lea") || dig(mn, "clr"), mul = dig(mn, "muls") || dig(mn, "mulu"), dv = dig(mn, "divs") || dig(mn, "divu");
        int cuenta_r = p->a.k == O_D && (dig(mn, "lsl") || dig(mn, "lsr") || dig(mn, "asr")); if (dig(mn, "moveq") || dig(mn, "lea") || dig(mn, "swap") || dig(mn, "exg")) sz = 4;
        l = lee_op(&p->a, cuenta_r ? 1 : mul || dv ? 2 : sz); if (p->a.k == O_MEM && p->a.base == B_POST) w |= 0x100ull << p->a.r;
        if (p->b.k == O_D) {
            int r = p->b.r; if (dig(mn, "btst")) l |= trozos(r, 4); else if (dig(mn, "ext")) { l |= trozos(r, sz / 2); w |= trozos(r, sz) & ~trozos(r, sz / 2); }
            else if (mul) { l |= trozos(r, 2); w |= trozos(r, 4); } else if (dv) { l |= trozos(r, 4); w |= trozos(r, 4); }
            else { if (!solo) l |= trozos(r, sz); if (dig(mn, "sub") && p->a.k == O_D && p->a.r == r) l &= ~trozos(r, sz); if (!mira_) w |= trozos(r, sz); if (dig(mn, "exg")) w |= lee_op(&p->a, 4); }
        } else if (p->b.k == O_A) { regs_t b = 0x100ull << p->b.r; if (!solo && !(dig(mn, "sub") && p->a.k == O_A && p->a.r == p->b.r)) l |= b; if (dig(mn, "sub") && p->a.k == O_A && p->a.r == p->b.r) l = 0; if (!mira_) w |= b; }
        else { l |= lee_op(&p->b, 4); if (p->b.k == O_MEM && p->b.base == B_POST) w |= 0x100ull << p->b.r; }
        if (!(p->b.k == O_A && !mira_)) w |= BANDERAS;
        break; }
    case I_RAMA: if (dig(p->mn, "dbra")) l = w = trozos(p->a.r, 2); else if (!dig(p->mn, "ra")) l = BANDERAS; break;
    case I_JSR: l = de_mascara(0x307); if (!p->s) l |= lee_op(&p->a, 4); w = de_mascara(0x307) | BANDERAS; if (p->n) { l = de_mascara(3); w = de_mascara(3) | BANDERAS; } break;
    case I_TXT: l = de_mascara(0xFFFF); w = BANDERAS; break;
    case I_PUSH: l = de_mascara(p->mask); w = BANDERAS; break;
    case I_POP: w = de_mascara(p->mask) | BANDERAS; break;
    case I_RTS: l = g->ret == 'a' ? 0x100u : g->ret ? trozos(0, g->ret) : 0; break;
    default: break;
    }
    *lee = l; *pon = w;
}
static uint32_t sigue_i(struct gen *g, uint32_t i) { while (++i < g->n && (g->i[i].k == I_FUERA || g->i[i].k == I_LIN)) { } return i; }
static void vivos(struct ns *e, regs_t *v, regs_t *don)                      /* v[i]: lo que se leera despues de la instruccion i */
{
    struct gen *g = e->g; uint32_t max = e->etq + 1; for (uint32_t i = 0; i < max; i++) don[i] = 0;   /* don[l]: lo vivo al llegar a la etiqueta l */
    for (int otra = 1, k = 0; otra && k < 40; k++) {
        otra = 0; regs_t s = 0;
        for (uint32_t i = g->n; i-- > 0; ) {
            struct ins *p = &g->i[i]; regs_t l, w;
            if (p->k == I_FUERA || p->k == I_LIN) { v[i] = s; continue; }
            if (p->k == I_ETQ) { v[i] = s; if (don[p->etq] != (don[p->etq] | s)) { don[p->etq] |= s; otra = 1; } continue; }
            if (p->k == I_RAMA) s = dig(p->mn, "ra") ? don[p->etq] : s | don[p->etq];
            if (p->k == I_RTS) s = 0;
            v[i] = s; usos(g, p, &l, &w); s = (s & ~w) | l;
        }
        if (k == 39) for (uint32_t i = 0; i < g->n; i++) v[i] = ~0ull;
    }
}
static int nombra(const struct oper *o, int r) { return (o->k == O_A && o->r == r) || (o->k == O_MEM && (o->base == B_IND || o->base == B_POST) && o->r == r); }
static void repasa(struct ns *e)
{
    struct gen *g = e->g; uint32_t max = e->etq + 1, *don = (uint32_t *)deco_alloc(max * 8); regs_t *vi = (regs_t *)deco_alloc((max + g->n) * 8); if (!don || !vi) { if (don) deco_free(don); if (vi) deco_free(vi); e->memoria = 1; return; } uint32_t *ref = don + max;
    for (int vuelta = 0, otra = 1; otra && vuelta < 400; vuelta++) {
        otra = 0; for (uint32_t i = 0; i < max; i++) { don[i] = 0xFFFFFFFF; ref[i] = 0; }
        for (uint32_t i = 0; i < g->n; i++) { if (g->i[i].k == I_ETQ) don[g->i[i].etq] = i; }
        for (uint32_t i = 0; i < g->n; i++) if (g->i[i].k == I_RAMA) {
            struct ins *r = &g->i[i]; if (dig(r->mn, "f")) { r->k = I_FUERA; otra = 1; continue; }
            for (int k = 0; k < 8; k++) { uint32_t d = don[r->etq]; if (d == 0xFFFFFFFF) break; while (d < g->n && (g->i[d].k == I_ETQ || g->i[d].k == I_LIN || g->i[d].k == I_FUERA)) d++; if (d < g->n && d != i && g->i[d].k == I_RAMA && dig(g->i[d].mn, "ra") && g->i[d].etq != r->etq) { r->etq = g->i[d].etq; otra = 1; } else { if (d < g->n && g->i[d].k == I_RTS && dig(r->mn, "ra")) { r->k = I_RTS; otra = 1; } break; } }
        }
        for (uint32_t i = 0; i < g->n; i++) if (g->i[i].k == I_RAMA) ref[g->i[i].etq]++;
        for (uint32_t i = 0; i < g->n; i++) {
            struct ins *p = &g->i[i]; if (p->k == I_ETQ && !ref[p->etq]) { p->k = I_FUERA; otra = 1; continue; }
            if (p->k == I_RTS || (p->k == I_RAMA && dig(p->mn, "ra"))) for (uint32_t j = i + 1; j < g->n && g->i[j].k != I_ETQ; j++) if (g->i[j].k != I_FUERA && g->i[j].k != I_LIN) { g->i[j].k = I_FUERA; otra = 1; }
            if (p->k == I_RAMA && !dig(p->mn, "dbra")) {
                uint32_t j = sigue_i(g, i), k = j; int nada = 0; while (k < g->n && g->i[k].k == I_ETQ) { if (g->i[k].etq == p->etq) nada = 1; k = sigue_i(g, k); }
                if (nada) { p->k = I_FUERA; otra = 1; continue; }
                if (j < g->n && g->i[j].k == I_RAMA && dig(g->i[j].mn, "ra") && contraria(p->mn)) { k = sigue_i(g, j); while (k < g->n && g->i[k].k == I_ETQ) { if (g->i[k].etq == p->etq) nada = 1; k = sigue_i(g, k); } if (nada) { dcp(p->mn, contraria(p->mn), sizeof p->mn); p->etq = g->i[j].etq; g->i[j].k = I_FUERA; otra = 1; } }
            }
            if (p->k == I_OP) {                                                  /* leer (a2) y luego sumarle lo leido: (a2)+ */
                uint32_t j = sigue_i(g, i); const struct oper *u = p->a.k == O_MEM && p->a.base == B_IND ? &p->a : p->b.k == O_MEM && p->b.base == B_IND ? &p->b : 0;
                if (u) for (int k = 0; k < 8 && j < g->n && g->i[j].k == I_OP && !nombra(&g->i[j].a, u->r) && !nombra(&g->i[j].b, u->r); k++) j = sigue_i(g, j);   /* lo de en medio no toca ese puntero */
                if (j < g->n && g->i[j].k == I_OP && (dig(g->i[j].mn, "addq")) && g->i[j].b.k == O_A) {
                    int r = g->i[j].b.r; struct oper *o = p->a.k == O_MEM && p->a.base == B_IND && p->a.r == r && !p->a.d && p->a.x < 0 && !nombra(&p->b, r) ? &p->a : p->b.k == O_MEM && p->b.base == B_IND && p->b.r == r && !p->b.d && p->b.x < 0 && !nombra(&p->a, r) ? &p->b : 0;
                    if (o && p->sz == g->i[j].a.d && !dig(p->mn, "lea") && !dig(p->mn, "btst") && r != 7) { o->base = B_POST; g->i[j].k = I_FUERA; otra = 1; }
                }
            }
        }
        vivos(e, vi, vi + g->n);
        for (uint32_t i = 0; i < g->n; i++) {
            struct ins *p = &g->i[i]; if (p->k != I_OP) continue;
            regs_t l, w; usos(g, p, &l, &w);
            if (!(w & vi[i]) && w && (p->b.k == O_D || p->b.k == O_A) && !(p->a.k == O_MEM && p->a.vol) && !(p->b.k == O_A && p->b.r == 7) && !dig(p->mn, "divs") && !dig(p->mn, "divu")) { p->k = I_FUERA; otra = 1; break; }   /* nadie lo lee */
            if (dig(p->mn, "cmp") || dig(p->mn, "tst")) { if (!(vi[i] & BANDERAS) && !(w & 0xFFFFu) && !(p->b.k == O_MEM && p->b.vol) && !(p->a.k == O_MEM && p->a.vol)) { p->k = I_FUERA; otra = 1; break; } continue; }
            if (!dig(p->mn, "move") || p->b.k != O_D) continue;                  /* move X,dN / move dN,Y y dN no hace falta mas: move X,Y */
            uint32_t j = sigue_i(g, i); if (j >= g->n || g->i[j].k != I_OP) continue;
            struct ins *q = &g->i[j]; int r = p->b.r;
            if (dig(q->mn, "move") && q->a.k == O_D && q->a.r == r && q->sz <= p->sz && !(vi[j] & trozos(r, 4)) && !(lee_op(&q->b, 4) & trozos(r, 4))) {
                if (q->sz < p->sz && p->a.k == O_MEM) continue;
                if (p->a.k == O_MEM && p->a.base == B_POST && nombra(&q->b, p->a.r)) continue;
                if (q->b.k == O_A && p->a.k == O_A && q->sz < 4) continue;
                if (p->a.k == O_A && q->sz == 1) continue;
                q->a = p->a; p->k = I_FUERA; otra = 1; break;
            }
        }
    }
    deco_free(don); deco_free(vi);
}

/* ---------------------------------------------------------------- pasarlo a texto */
static void tx_op(struct tx *t, const struct oper *o, int32_t args_)
{
    switch (o->k) {
    case O_D: tx_c(t, 'd'); tx_num(t, o->r); break;
    case O_A: if (o->r == 7) tx_pon(t, "sp"); else { tx_c(t, 'a'); tx_num(t, o->r); } break;
    case O_IMM: tx_c(t, '#'); tx_num(t, o->d); break;
    case O_IMS: tx_c(t, '#'); tx_pon(t, o->s); break;
    case O_MEM: {
        int32_t d = o->d + (o->base == B_ARG ? args_ : 0);
        if (o->base == B_ABS) { if (!o->s) { tx_c(t, '$'); tx_hex(t, (uint32_t)d, 6); } else { tx_pon(t, o->s); if (d > 0) tx_c(t, '+'); if (d) tx_num(t, d); } break; }
        if (d && o->base != B_POST) tx_num(t, d);
        if (o->base == B_SP || o->base == B_ARG) tx_pon(t, "(sp"); else { tx_pon(t, "(a"); tx_num(t, o->r); }
        if (o->x >= 0) { tx_pon(t, ",d"); tx_num(t, o->x); tx_pon(t, o->xl ? ".l" : ".w"); }
        tx_c(t, ')'); if (o->base == B_POST) tx_c(t, '+'); break; }
    default: break;
    }
}
static void tx_regs(struct tx *t, uint16_t m) { int k = 0; for (int r = 0; r < 15; r++) if (m >> r & 1) { if (k++) tx_c(t, '/'); tx_c(t, r < 8 ? 'd' : 'a'); tx_num(t, r & 7); } }
static void tx_mete(struct tx *t, uint16_t m, int mete_) { if (!m) return; int uno_ = cuantos(m) == 1; tx_pon(t, uno_ ? "        move.l  " : "        movem.l "); if (mete_) { tx_regs(t, m); tx_pon(t, ",-(sp)\n"); } else { tx_pon(t, "(sp)+,"); tx_regs(t, m); tx_c(t, '\n'); } }
static void escribe_f(struct ns *e, struct sim *f, struct tx *t, int32_t marco)
{
    struct gen *g = e->g; uint16_t guarda = g->interr ? 0x7FFF : g->usados & 0x7CF8; int32_t args_ = marco + 4 * cuantos(guarda) + 4;
    int hay_asm = 0; for (uint32_t i = 0; i < g->n; i++) if (g->i[i].k == I_TXT) hay_asm = 1;
    tx_pon(t, "        even\n"); if (hay_asm) { tx_pon(t, "_args set "); tx_num(t, args_); tx_c(t, '\n'); } tx_pon(t, f->eti); tx_pon(t, ":\n"); tx_mete(t, guarda, 1);
    if (marco) { tx_pon(t, "        lea     -"); tx_num(t, marco); tx_pon(t, "(sp),sp\n"); }
    int fin_simple = !guarda && !marco && !g->interr;
    for (uint32_t i = 0; i < g->n; i++) {
        struct ins *p = &g->i[i];
        switch (p->k) {
        case I_LIN: { uint32_t j = i + 1; while (j < g->n && g->i[j].k == I_FUERA) j++; if (j < g->n && g->i[j].k == I_LIN) break; tx_pon(t, "        linea \""); tx_pon(t, e->arc[p->mask].ruta); tx_pon(t, "\","); tx_num(t, p->etq); tx_c(t, '\n'); break; }
        case I_ETQ: tx_pon(t, "_L"); tx_num(t, p->etq); tx_pon(t, ":\n"); break;
        case I_RAMA: tx_pon(t, "        "); if (dig(p->mn, "dbra")) { tx_pon(t, "dbra    "); tx_op(t, &p->a, 0); tx_pon(t, ","); } else { tx_c(t, 'b'); tx_pon(t, p->mn); tx_pon(t, "     "); } tx_pon(t, "_L"); tx_num(t, p->etq); tx_c(t, '\n'); break;
        case I_JSR: tx_pon(t, "        jsr     "); if (p->s) tx_pon(t, p->s); else tx_op(t, &p->a, args_); tx_c(t, '\n'); break;
        case I_TXT: tx_pon(t, p->s); break;
        case I_PUSH: tx_mete(t, p->mask, 1); break;
        case I_POP: tx_mete(t, p->mask, 0); break;
        case I_RTS: if (fin_simple) tx_pon(t, "        rts\n"); else { uint32_t j = i + 1; while (j < g->n && (g->i[j].k == I_FUERA || g->i[j].k == I_LIN)) j++; if (j >= g->n) break; tx_pon(t, "        bra     _fin_"); tx_pon(t, f->eti); tx_c(t, '\n'); }; break;
        case I_OP: {
            uint32_t a = t->n; tx_pon(t, "        "); tx_pon(t, p->mn);
            if (!dig(p->mn, "moveq") && !dig(p->mn, "lea") && !dig(p->mn, "swap") && !dig(p->mn, "exg") && !dig(p->mn, "btst")) { tx_c(t, '.'); tx_c(t, p->sz == 1 ? 'b' : p->sz == 2 ? 'w' : 'l'); }
            do tx_c(t, ' '); while (t->n - a < 16 && !t->err);
            if (p->a.k) { tx_op(t, &p->a, args_); tx_c(t, ','); } tx_op(t, &p->b, args_); tx_c(t, '\n'); break; }
        default: break;
        }
    }
    if (!fin_simple) { tx_pon(t, "_fin_"); tx_pon(t, f->eti); tx_pon(t, ":\n"); if (marco) { tx_pon(t, "        lea     "); tx_num(t, marco); tx_pon(t, "(sp),sp\n"); } tx_mete(t, guarda, 0); tx_pon(t, g->interr ? "        rte\n" : "        rts\n"); }
}

/* ---------------------------------------------------------------- una funcion */
static APARTE void funcion(struct ns *e, struct sim *f)
{
    struct gen *g = e->g; void *m[3] = { g->i, g->lla, g->bfin }; uint32_t c[3] = { g->cap, g->lla_cap, g->bl_cap };
    dzero(g, sizeof *g); g->i = m[0]; g->lla = m[1]; g->bfin = m[2]; g->cap = c[0]; g->lla_cap = c[1]; g->bl_cap = c[2]; g->fl_r = -1; g->interr = f->interr; int e0 = e->nerr;
    e->fun = f; e->loc = 0; e->amb = 0; e->retv = 0; e->integrando = 0; e->retorna = 0; e->bloque = 0; e->prof = 0; f->t = rtipo(e, f->t); e->ret = f->t; e->a = f->arch; e->lin = f->lin;
    if (f->interr && (f->campos || f->t->k != K_VOID)) errn(e, 0, "una @interrupcion no lleva argumentos ni devuelve nada", 0, 0);
    struct sim *P[32]; int np = 0; for (struct sim *p = f->campos; p; p = p->sig) { p->t = rtipo(e, p->t); if (p->t->k == K_PTR) de(e, p->t); if (p->t->k == K_VOID) errn(e, 0, "un argumento no puede ser de ese tipo", 0, 0); struct tipo *t = p->t->k == K_STR ? ptr_a(e, p->t) : p->t->k == K_ARR ? ptr_a(e, p->t->b) : p->t; struct sim *s = local(e, p->nom, t); s->param = 1; s->asignada = 1; liga(e, p->nom, s, 0); if (np < 24) P[np++] = s; else errn(e, 0, "demasiados argumentos", 0, 0); }
    struct nodo *cu = st(e, f->cuerpo);
    if (f->t->k != K_VOID) { struct nodo *u = cu; while (u && u->sig) u = u->sig; if (!u || (u->op != S_RET && u->op != S_MIENTRAS && u->op != S_SI && u->op != S_ASM)) { e->a = f->arch; e->lin = f->lin; errn(e, 0, "a esta funci\303\263n le falta un return al final: ", f->nom, 0); } }
    if (e->nerr != e0 || e->memoria) return;
    /* donde vive cada cosa */
    int32_t marco = 0;
    for (int t = 0; t < INTENTOS; t++) {
    m[0] = g->i; m[1] = g->lla; m[2] = g->bfin; c[0] = g->cap; c[1] = g->lla_cap; c[2] = g->bl_cap; dzero(g, sizeof *g); g->i = m[0]; g->lla = m[1]; g->bfin = m[2]; g->cap = c[0]; g->lla_cap = c[1]; g->bl_cap = c[2]; g->fl_r = -1; g->interr = f->interr; g->intento = t; g->ret = f->t->k == K_VOID || f->interr ? 0 : es_a(f->t) ? 'a' : SZ(f->t);
    for (struct sim *s = e->loc; s; s = s->sig) { s->entomada = 0; s->peso = 0; s->reg = -1; s->hsig = 0; }
    abre_bl(e); int d = 0, a = 0, pila = 0; int8_t llega[32];
    for (int i = 0; i < np; i++) { if (es_a(P[i]->t)) llega[i] = a < 2 ? (int8_t)(8 + a++) : -1; else llega[i] = d < 3 ? (int8_t)d++ : -1; if (llega[i] >= 0) toca(e, P[i], 1); }
    g->pos = 2; e->retorna = 0; mira(e, cu); cierra_bl(e, 0);
    marco = 0;
    for (int i = 0; i < np; i++) if (llega[i] < 0) { int usado = P[i]->entomada; P[i]->marco = 4 * pila++ + (4 - SZ(P[i]->t)); if (!usado || 1) P[i]->entomada = usado ? 1 : 0; }
    { int k = 0; for (int i = 0; i < np; i++) if (llega[i] < 0) { P[i]->desde = 0; P[i]->primera = 1; k++; } (void)k; }
    int32_t sitio[32]; for (int i = 0; i < np; i++) sitio[i] = P[i]->marco;
    reparte(e); fijos_de(e, cu);
    for (struct sim *s = e->loc; s; s = s->sig) if (s->reg < 0 && s->entomada) { int k = -1; for (int i = 0; i < np; i++) if (P[i] == s) k = i; if (k >= 0 && llega[k] < 0) { s->entomada = 2; s->marco = sitio[k]; continue; } uint32_t t = (s->t->tam + 1) & ~1u; s->marco = marco; marco += (int32_t)t; }
    if (marco > 8192) { errn(e, 0, "demasiada memoria para las variables de ", f->nom, ": ponlas fuera"); return; }
    /* los argumentos, a su sitio: d2 y a1 los primeros, por si alguien va ahi */
    for (int v = 0; v < 2; v++) for (int i = 0; i < np; i++) if (P[i]->entomada && llega[i] >= 0 && (llega[i] == 2 || llega[i] == 9) == !v) { struct oper o = llega[i] >= 8 ? OA(llega[i] - 8) : OD(llega[i]), h = var_op(e, P[i]); if (h.k == o.k && h.r == o.r) continue; op2(e, "move", h.k == O_MEM ? SZ(P[i]->t) : 4, o, h); }
    for (int i = 0; i < np; i++) if (P[i]->entomada == 1 && llega[i] < 0 && P[i]->reg >= 0) { struct oper o = OM(B_ARG, 0, 0, sitio[i]); op2(e, "move", SZ(P[i]->t), o, P[i]->reg >= 8 ? OA(P[i]->reg - 8) : OD(P[i]->reg)); }
    for (int i = 0; i < 8; i++) g->tiene[i].sz = 0;
    g->fin_ = etq_nueva(e); sts(e, cu); etq_pon(e, g->fin_); pon_i(e, I_RTS);
    if (!g->mal || e->memoria || e->nerr != e0) break;
    }
    if (g->mal || e->memoria) return;
    if (g->sp) errn(e, 0, "fallo del compilador: la pila no cuadra en ", f->nom, " (av\303\255sanos)");
    repasa(e); escribe_f(e, f, &e->cue, marco); e->r->funciones++;
}

/* las rutinas de las cuentas largas: d0 y d1 -> d0; solo cambian d0 y d1. Con signo, la division redondea hacia abajo, como en Python */
static const char *const AYUDAS[] = {
    "_mul32", "_mul32: move.l d2,-(sp)\n        move.l d3,-(sp)\n        move.l d0,d2\n        move.l d1,d3\n        swap d2\n        swap d3\n        mulu d1,d2\n        mulu d0,d3\n        mulu d1,d0\n        add.w d3,d2\n        swap d2\n        clr.w d2\n        add.l d2,d0\n        move.l (sp)+,d3\n        move.l (sp)+,d2\n        rts\n",
    "_mulff", "_mulff: movem.l d2-d5,-(sp)\n        moveq #0,d5\n        tst.l d0\n        bpl .a\n        neg.l d0\n        addq #1,d5\n.a:     tst.l d1\n        bpl .b\n        neg.l d1\n        addq #1,d5\n.b:     move.l d0,d2\n        swap d2\n        move.l d1,d3\n        swap d3\n        move.w d2,d4\n        mulu d3,d4\n        mulu d1,d2\n        mulu d0,d3\n        mulu d1,d0\n        clr.w d0\n        swap d0\n        add.l d2,d0\n        add.l d3,d0\n        swap d4\n        clr.w d4\n        add.l d4,d0\n        btst #0,d5\n        beq .c\n        neg.l d0\n.c:     movem.l (sp)+,d2-d5\n        rts\n",
    "_mulfi", "_mulfi: move.l d2,-(sp)\n        move.l d0,d2\n        swap d2\n        muls d1,d2\n        tst.w d1\n        bmi .n\n        mulu d1,d0\n        swap d2\n        clr.w d2\n        add.l d2,d0\n        move.l (sp)+,d2\n        rts\n.n:     neg.w d1\n        mulu d1,d0\n        neg.l d0\n        swap d2\n        clr.w d2\n        add.l d2,d0\n        move.l (sp)+,d2\n        rts\n",
    "_divff", "_divff: movem.l d2-d5,-(sp)\n        moveq #0,d5\n        tst.l d0\n        bpl .a\n        neg.l d0\n        addq #1,d5\n.a:     tst.l d1\n        bpl .b\n        neg.l d1\n        addq #1,d5\n.b:     beq .z\n        moveq #0,d2\n        moveq #0,d3\n        moveq #47,d4\n.l:     add.l d3,d3\n        addx.l d0,d0\n        addx.l d2,d2\n        bcs .s\n        cmp.l d1,d2\n        bcs .m\n.s:     sub.l d1,d2\n        addq.l #1,d3\n.m:     dbra d4,.l\n        move.l d3,d0\n        btst #0,d5\n        beq .c\n        neg.l d0\n.c:     movem.l (sp)+,d2-d5\n        rts\n.z:     move.l #$7FFFFFFF,d0\n        btst #0,d5\n        beq .c\n        neg.l d0\n        bra .c\n",
    "_divfi", "_divfi: movem.l d2-d3,-(sp)\n        moveq #0,d3\n        tst.l d0\n        bpl .a\n        neg.l d0\n        addq #1,d3\n.a:     tst.w d1\n        bpl .b\n        neg.w d1\n        addq #1,d3\n.b:     beq .z\n        moveq #0,d2\n        swap d0\n        move.w d0,d2\n        divu d1,d2\n        move.w d2,d0\n        swap d0\n        move.w d0,d2\n        divu d1,d2\n        move.w d2,d0\n        btst #0,d3\n        beq .c\n        neg.l d0\n.c:     movem.l (sp)+,d2-d3\n        rts\n.z:     move.l #$7FFFFFFF,d0\n        btst #0,d3\n        beq .c\n        neg.l d0\n        bra .c\n",
    "_divu32", "_divu32: move.l d1,-(sp)\n        jsr _dm32\n        move.l (sp)+,d1\n        rts\n",
    "_modu32", "_modu32: jsr _dm32\n        move.l d1,d0\n        rts\n",
    "_divs32", "_divs32: movem.l d2-d4,-(sp)\n        move.l d1,d4\n        moveq #0,d3\n        tst.l d1\n        bpl .a\n        neg.l d1\n        neg.l d0\n.a:     tst.l d0\n        bpl .b\n        moveq #1,d3\n        neg.l d0\n        add.l d1,d0\n        subq.l #1,d0\n.b:     jsr _dm32\n        tst.l d3\n        beq .c\n        neg.l d0\n.c:     movem.l (sp)+,d2-d4\n        rts\n",
    "_mods32", "_mods32: movem.l d2-d4,-(sp)\n        move.l d1,d4\n        move.l d0,d3\n        tst.l d1\n        bpl .a\n        neg.l d1\n.a:     tst.l d0\n        bpl .b\n        neg.l d0\n.b:     jsr _dm32\n        move.l d1,d0\n        beq .c\n        tst.l d3\n        bpl .d\n        neg.l d0\n.d:     eor.l d4,d3\n        bpl .c\n        add.l d4,d0\n.c:     movem.l (sp)+,d2-d4\n        rts\n",
    "_divs16", "_divs16: ext.l d0\n        ext.l d1\n        jmp _divs32\n",
    "_mods16", "_mods16: ext.l d0\n        ext.l d1\n        jmp _mods32\n",
    /* d0 entre d1, sin signo: d0 el cociente y d1 el resto. Si el divisor cabe en 16 bits, con dos divu */
    "_dm32", "_dm32:  tst.l d1\n        beq .z\n        movem.l d2-d3,-(sp)\n        cmp.l #$FFFF,d1\n        bhi .g\n        move.w d1,d3\n        moveq #0,d2\n        swap d0\n        move.w d0,d2\n        divu d3,d2\n        move.w d2,d0\n        swap d0\n        move.w d0,d2\n        divu d3,d2\n        move.w d2,d0\n        moveq #0,d1\n        swap d2\n        move.w d2,d1\n        movem.l (sp)+,d2-d3\n        rts\n.g:     moveq #0,d2\n        move.w d0,d2\n        swap d2\n        clr.w d0\n        swap d0\n        moveq #15,d3\n.l:     add.l d2,d2\n        addx.l d0,d0\n        bcs .s\n        cmp.l d1,d0\n        bcs .m\n.s:     sub.l d1,d0\n        addq.l #1,d2\n.m:     dbra d3,.l\n        move.l d0,d1\n        moveq #0,d0\n        move.w d2,d0\n        movem.l (sp)+,d2-d3\n        rts\n.z:     moveq #-1,d0\n        moveq #0,d1\n        rts\n"
};

/* ---------------------------------------------------------------- los datos */
static struct recurso *recursos; static uint32_t n_recursos;
static struct nodo *recurso(struct ns *e, char k, const char *txt, struct tipo *t)
{
    struct recurso *r = recursos, **z = &recursos; for (; r; z = &r->sig, r = r->sig) if (r->k == k && r->txt == txt) break;
    if (!r) { r = (struct recurso *)nuevo(e, sizeof *r); r->k = k; r->txt = txt; r->arch = e->a; r->lin = e->lin; struct tx x; dzero(&x, sizeof x); tx_pon(&x, k == 'g' || k == 'c' ? "_imagen" : k == 'l' ? "_letras" : k == 'p' ? "_paleta" : k == 'b' ? "_archivo" : "_voz"); tx_num(&x, ++n_recursos); r->eti = U(e, x.d ? x.d : "_r"); tx_libera(&x); *z = r; }
    return nsim(e, r->eti, 0, 0, 0, t);
}
struct dat { struct tx *t; int sz, n; };
static void dato(struct dat *d, int sz, const char *v) { if (d->sz != sz || d->n >= 16) { if (d->n) tx_c(d->t, '\n'); tx_pon(d->t, sz == 1 ? "        dc.b    " : sz == 2 ? "        dc.w    " : "        dc.l    "); d->sz = sz; d->n = 0; } else tx_c(d->t, ','); tx_pon(d->t, v); d->n++; }
static void dato_n(struct dat *d, int sz, int64_t v) { struct tx t; dzero(&t, sizeof t); tx_num(&t, v); dato(d, sz, t.d ? t.d : "0"); tx_libera(&t); }
static void corta(struct dat *d) { if (d->n) tx_c(d->t, '\n'); d->n = 0; d->sz = 0; }
static void ceros(struct dat *d, uint32_t n) { if (!n) return; corta(d); tx_pon(d->t, "        ds.b    "); tx_num(d->t, n); tx_pon(d->t, ",0\n"); }
static void valores(struct ns *e, struct dat *d, struct tipo *t, struct nodo *n)
{
    if (++e->prof > ANIDA_MAX || (e->vueltas += 1) > 4000000) { if (e->vueltas < 5000000) errn(e, n, "esos valores son demasiado complicados", 0, 0); e->vueltas = 6000000; e->prof--; return; }
    if (n) { e->a = n->arch; e->lin = n->lin; }
    if (!n) ceros(d, t->tam);
    else if (t->k == K_ARR) {
        int b = t->b->tam == 1 && !es_a(t->b); uint32_t k = 0;
        if (n->op == N_CAD && b) { for (; k < n->v && k < t->n; k++) dato_n(d, 1, (uint8_t)n->s[k]); if (n->v > t->n) errn(e, n, "ese texto no cabe en la tabla", 0, 0); }
        else if (n->op == N_LISTA) { for (struct nodo *x = n->a; x; x = x->sig, k++) { if (k >= t->n) { errn(e, x, "hay m\303\241s valores que sitios en la tabla", 0, 0); break; } valores(e, d, t->b, x); } }
        else if (n->op == N_COMPR) {
            struct nodo *q[3] = { 0, 0, 0 }; int c = 0; for (struct nodo *x = n->b; x && c < 3; x = x->sig) q[c++] = ex(e, x->a);
            int64_t a = 0, h = 0, p = 1; int mal = !c; for (int i = 0; i < c; i++) if (q[i]->op != N_NUM || !esint(q[i]->t)) mal = 1;
            if (!mal) { if (c == 1) h = q[0]->v; else { a = q[0]->v; h = q[1]->v; } if (c == 3) p = q[2]->v; } if (mal || !p) { errn(e, n, "el range de una lista calculada lleva n\303\272meros fijos", 0, 0); e->prof--; return; }
            struct lig *am = e->amb; for (int64_t i = a; p > 0 ? i < h : i > h; i += p, k++) { if (k >= t->n) { errn(e, n, "la lista calculada da m\303\241s valores que sitios en la tabla", 0, 0); break; } struct bloq *b0 = e->mem; uint32_t n0 = b0 ? b0->n : 0; int e0 = e->nerr, r0 = (int)n_recursos; struct cads *cd = e->cads; e->amb = am; liga(e, n->s, 0, nnum(e, i, &TLIT)); valores(e, d, t->b, n->a); if (e->nerr != e0) break; if (e->mem == b0 && b0 && (int)n_recursos == r0 && e->cads == cd && !e->cambia) { (void)n0; } }
            e->amb = am;
        } else if (n->op == N_BIN && n->v == '*' && n->a->op == N_LISTA) { struct nodo *c = ex(e, n->b); if (c->op != N_NUM || c->v < 0) errn(e, n, "[...] * n: n es un n\303\272mero fijo", 0, 0); else for (int64_t i = 0; i < c->v; i++) for (struct nodo *x = n->a->a; x; x = x->sig, k++) { if (k >= t->n) { errn(e, n, "hay m\303\241s valores que sitios en la tabla", 0, 0); i = c->v; break; } valores(e, d, t->b, x); } }
        else if (n->op == N_LLAMA && n->a->op == N_NOMBRE && (dig(n->a->s, "archivo") || dig(n->a->s, "paleta"))) {
            const char *r = ruta_arg(e, n->b, n->a->s); if (r) { corta(d); int p = n->a->s[0] == 'p'; if (p && (t->n != 16 || t->b->tam != 2)) errn(e, n, "una paleta va en una tabla u16[16]", 0, 0); tx_pon(d->t, p ? "        incpal  \"" : "        incbin  \""); tx_pon(d->t, r); tx_pon(d->t, "\"\n"); }
            k = t->n;
        } else { errn(e, n, "aqu\303\255 va una lista de valores, entre corchetes", 0, 0); k = t->n; }
        if (k < t->n) ceros(d, (t->n - k) * t->b->tam);
    } else if (t->k == K_STR) {
        uint32_t o = 0; struct nodo *x = 0; int por = 0;
        if (n->op == N_LISTA) x = n->a; else if (n->op == N_LLAMA && n->a->op == N_NOMBRE && n->a->s == t->st->nom) { x = n->b; por = 1; } else { errn(e, n, "aqu\303\255 van los valores de una estructura ", t->st->nom, ": entre corchetes, o como en Bala(x=1, y=2)"); e->prof--; return; }
        struct nodo *y = x; for (struct sim *c = t->st->campos; c; c = c->sig) { struct nodo *v = 0; if (por) { for (struct nodo *z = x; z; z = z->sig) if (z->s == c->nom) v = z->a; if (!v && y && !y->s) { v = y->a; y = y->sig; } } else if (y) { v = y; y = y->sig; } if ((uint32_t)c->dir > o) ceros(d, (uint32_t)c->dir - o); valores(e, d, c->t, v); o = (uint32_t)c->dir + c->t->tam; }
        if (!por && y) errn(e, y, "hay m\303\241s valores que campos en ", t->st->nom, 0);
        if (por) for (struct nodo *z = x; z; z = z->sig) if (z->s && !campo(t, z->s)) errn(e, z, t->st->nom, " no tiene ning\303\272n campo ", z->s);
        if (t->tam > o) ceros(d, t->tam - o);
    } else { struct nodo *v = ex(e, n); if (v->t->k != K_MAL) { v = dir_fija(e, conv(e, v, t)); if (v->t->k != K_MAL) { if (!cte(v)) errn(e, n, "aqu\303\255 va un valor fijo", 0, 0); else if (v->op == N_SIM) { corta(d); dato(d, SZ(t), v->s); corta(d); } else dato_n(d, SZ(t), v->v); } } }
    e->prof--;
}
static int a_cero(const struct nodo *n) { return n->op == N_NUM && !n->v; }
static APARTE void globales(struct ns *e, struct tx *rom, struct tx *ram, struct tx *ini)
{
    int bk = -1;
    for (struct sim *s = e->orden; s; s = s->sig) if (s->clase == C_VAR && s->usado == 1 && !s->fijo && !(s->ext & 1)) {
        mira_var(e, s); s->usado = 2; if (!s->t || s->t->k == K_MAL) continue; e->a = s->arch; e->lin = s->lin; e->amb = 0; e->prof = 0; e->r->globales++;
        if (s->rom) {
            struct tx v; dzero(&v, sizeof v); struct dat d = { &v, 0, 0 }; valores(e, &d, s->t, s->ini); corta(&d); if (v.err) e->memoria = 1;
            if (s->banco != bk) { bk = s->banco; if (bk < 0) tx_pon(rom, "        seccion p\n"); else { tx_pon(rom, "        seccion banco "); tx_num(rom, bk); tx_c(rom, '\n'); } }
            tx_pon(rom, "        even\n"); tx_pon(rom, s->eti); tx_pon(rom, ":\n"); if (v.d) tx_pon(rom, v.d); tx_libera(&v); continue;
        }
        if (alin(s->t) == 2 || s->t->tam > 1) tx_pon(ram, "        even\n");
        tx_pon(ram, s->eti); tx_pon(ram, ": ds.b "); tx_num(ram, s->t->tam); tx_c(ram, '\n');
        { struct tx *q = &e->r->var; tx_pon(q, "v "); tx_pon(q, s->eti); tx_c(q, ' '); tx_tipo(e, q, s->t, 0); tx_c(q, '\n'); }   /* SOMA_1419_NEOGEO_DEPURADOR */
        if (!s->ini || (s->ini->op == N_NUM && a_cero(s->ini))) continue;
        struct tx v; dzero(&v, sizeof v); struct dat d = { &v, 0, 0 }; valores(e, &d, s->t, s->ini); corta(&d); if (v.err) e->memoria = 1;
        tx_pon(rom, "        seccion p\n        even\n_ini_"); bk = -1; tx_pon(rom, s->eti); tx_pon(rom, ":\n"); if (v.d) tx_pon(rom, v.d); tx_libera(&v);
        tx_pon(ini, "        lea     _ini_"); tx_pon(ini, s->eti); tx_pon(ini, ",a0\n        lea     "); tx_pon(ini, s->eti); tx_pon(ini, ",a1\n        move.w  #"); tx_num(ini, s->t->tam - 1); tx_pon(ini, ",d0\n.c\\@"); tx_num(ini, e->r->globales); tx_pon(ini, ": move.b (a0)+,(a1)+\n        dbra    d0,.c\\@"); tx_num(ini, e->r->globales); tx_c(ini, '\n');
        if (s->t->tam > 65536) errn(e, 0, "demasiados valores iniciales", 0, 0);
    }
    if (bk >= 0) tx_pon(rom, "        seccion p\n");
}
static APARTE void rastrea(struct ns *e, const char *t, int hondo)               /* lo que nombra un archivo de ensamblador, hace falta */
{
    for (const char *p = t; *p; ) {
        if (*p == ';') { while (*p && *p != '\n') p++; continue; }
        if (*p == '"') { p++; while (*p && *p != '"' && *p != '\n') p++; if (*p) p++; continue; }
        if (!letra((uint8_t)*p)) { p++; continue; }
        const char *q = p; while (letra((uint8_t)*p) || cifra(*p)) p++;
        uint32_t n = (uint32_t)(p - q); if (n > 60) continue;
        if (n == 7 && hondo < 4 && (q[0] | 32) == 'i' && (q[1] | 32) == 'n' && (q[2] | 32) == 'c' && (q[3] | 32) == 'l' && (q[4] | 32) == 'u' && (q[5] | 32) == 'd') { const char *r = p; while (*r == ' ' || *r == '\t') r++; if (*r == '"') { const char *s = ++r; while (*s && *s != '"' && *s != '\n') s++; const char *ru = unico(e, r, (uint32_t)(s - r)); uint8_t *d = 0; int k = e->es->lee(e->es->ctx, ru, &d); if (k >= 0) { char *c = (char *)deco_alloc((uint32_t)k + 1); if (c) { dmov(c, d, (uint32_t)k); c[k] = 0; rastrea(e, c, hondo + 1); deco_free(c); } deco_free(d); } } continue; }
        struct sim *s = global(e, unico(e, q, n)); if (s && (s->clase == C_FUN || s->clase == C_VAR)) { if (s->clase == C_VAR) mira_var(e, s); if (!s->usado) s->usado = 1; }
    }
}
void ns_libera(struct ns_res *r) { tx_libera(&r->sal); tx_libera(&r->err); tx_libera(&r->idx); tx_libera(&r->var); }
int ns_compila(const struct deco_es *es, const char *principal, int depura, const struct nens_def *def, int ndef, struct ns_res *r)
{
    dzero(r, sizeof *r); struct ns *e = (struct ns *)deco_alloc(sizeof *e); if (!e) return DECO_E_MEMORIA; dzero(e, sizeof *e);
    e->es = es; e->r = r; e->depura = depura; e->cola = &e->orden; recursos = 0; n_recursos = 0; struct tx rom, ram, ini; dzero(&rom, sizeof rom); dzero(&ram, sizeof ram); dzero(&ini, sizeof ini);
    e->arc = (struct arch *)deco_alloc(256 * (uint32_t)sizeof *e->arc); e->g = (struct gen *)deco_alloc(sizeof *e->g); if (!e->arc || !e->g) { e->memoria = 1; goto fin; }
    dzero(e->g, sizeof *e->g); dzero(e->arc, 256 * (uint32_t)sizeof *e->arc);
    for (int i = 0; i < ndef; i++) { struct sim *s = declara(e, U(e, def[i].nombre), C_CONST, 0); s->ini = nnum(e, def[i].v, &TLIT); s->estado = 2; }
    { struct sim *s = declara(e, U(e, "DEPURA"), C_CONST, 0); s->ini = nnum(e, depura != 0, &TB); s->estado = 2; }
    if (trae(e, principal, 0) < 0) { if (!e->memoria) { e->lin = 0; err3(e, "no encuentro el archivo ", principal, 0); } goto fin; }
    for (uint32_t i = 0; i < e->arc_n && !e->memoria; i++) {
        struct lista_t l; dzero(&l, sizeof l); e->a = (uint16_t)i; e->lin = 1; const char *t = e->arc[i].d; if ((uint8_t)t[0] == 0xEF && (uint8_t)t[1] == 0xBB) t += 3;
        piezas(e, t, &l); if (l.n && !e->memoria) { struct tok z = l.d[l.n - 1]; if (z.k != T_FIN) mete(e, &l, T_FIN, 0, z.lin, 0, 0); mete(e, &l, T_FIN, 0, z.lin, 0, 0); e->t = l.d; e->tfin = l.d + l.n - 2; e->lin = e->t->lin; fuera(e); r->lineas += z.lin; }
        if (l.d) deco_free(l.d);
    }
    if (e->memoria) goto fin;
    for (struct sim *s = e->orden; s; s = s->sig) if (s->clase == C_TIPO && !s->rom) { struct tipo *q = ntipo(e, K_NOM, 0); q->nom = s->nom; e->prof = 0; rtipo(e, q); }
    /* por donde se empieza: principal, las interrupciones y lo que nombre el ensamblador */
    { struct sim *p = global(e, U(e, "principal")); if (!p) p = global(e, U(e, "main")); if (p && p->clase == C_FUN) p->usado = 1; else { e->a = 0; e->lin = 0; err1(e, "falta la funci\303\263n por la que empieza el juego: def principal():"); } }
    if (e->pre.d) rastrea(e, e->pre.d, 0);
    for (struct sim *s = e->orden; s; s = s->sig) { if (s->clase == C_FUN && s->interr) s->usado = 1; if (s->clase == 255) rastrea(e, s->cuerpo->s, 0); }
    for (int mas = 1; mas && !e->memoria; ) {
        mas = 0;
        for (struct sim *s = e->orden; s && !e->memoria; s = s->sig) if (s->clase == C_FUN && s->usado && !s->integra && !(s->ext & 1) && s->estado != 2) { s->estado = 2; mas = 1; uint32_t c0 = e->cue.n; (void)c0; if (s->banco >= 0) { tx_pon(&e->cue, "        seccion banco "); tx_num(&e->cue, s->banco); tx_c(&e->cue, '\n'); } funcion(e, s); if (s->banco >= 0) tx_pon(&e->cue, "        seccion p\n"); }
        uint32_t g0 = r->globales; e->fun = 0; globales(e, &rom, &ram, &ini); if (r->globales != g0) mas = 1;
    }
    /* y lo que no se usa tambien se mira, para decir sus errores */
    for (struct sim *s = e->orden; s && !e->memoria && !e->nerr; s = s->sig) if (s->clase == C_FUN && !s->usado && !s->integra && !s->ext) { struct tx c = e->cue; dzero(&e->cue, sizeof e->cue); uint32_t f = r->funciones, u = e->etq; int ay = e->cambia; struct recurso *rc = recursos; (void)rc; funcion(e, s); tx_libera(&e->cue); e->cue = c; r->funciones = f; e->cambia = ay; (void)u; }
    for (int i = AY_DIVU32; i <= AY_MODS16; i++) if (e->cambia >> i & 1) { if (i == AY_DIVS16) e->cambia |= 1 << AY_DIVS32; if (i == AY_MODS16) e->cambia |= 1 << AY_MODS32; e->cambia |= 1 << AY_N; }
    {
        struct tx *t = &r->sal; tx_pon(t, "; Lo escribe el compilador de NeoScript: no lo cambies, que se vuelve a hacer cada vez.\n"); if (e->pre.d) tx_pon(t, e->pre.d);
        tx_pon(t, "        seccion p\n"); if (e->cue.d) tx_pon(t, e->cue.d);
        for (int i = 0; i <= AY_N; i++) if (e->cambia >> i & 1) { tx_pon(t, "        even\n"); tx_pon(t, AYUDAS[i * 2 + 1]); }
        tx_pon(t, "        even\n_inicia:                                ; la memoria del juego, a cero, y los valores del principio\n        lea     _ram_ini,a0\n        move.l  #_ram_fin,d0\n        sub.l   a0,d0\n        beq     .hecho\n        subq.l  #1,d0\n.cero:  clr.b   (a0)+\n        dbra    d0,.cero\n.hecho:\n");
        if (ini.d) for (const char *p = ini.d; *p; p++) { if (*p == '\\' && p[1] == '@') { p++; continue; } tx_c(t, *p); }
        tx_pon(t, "        rts\n");
        for (struct sim *s = e->orden; s; s = s->sig) if (s->clase == 255) { tx_pon(t, "        lineas \""); /* SOMA_1426_NEOGEO_PASOS: un bloque de ensamblador tal cual: cada renglon, su linea */ tx_pon(t, e->arc[s->arch].ruta); tx_pon(t, "\","); tx_num(t, s->cuerpo->v); tx_c(t, '\n'); tx_pon(t, s->cuerpo->s); tx_pon(t, "\n        seccion p\n"); }
        if (rom.d) tx_pon(t, rom.d);
        for (struct cads *c = e->cads; c; c = c->sig) { tx_pon(t, "_texto"); tx_num(t, c->id); tx_pon(t, ":\n"); struct dat d = { t, 0, 0 }; for (uint32_t i = 0; i < c->n; i++) dato_n(&d, 1, (uint8_t)c->s[i]); dato_n(&d, 1, 0); corta(&d); }
        static const char K[] = "pbgcl12"; static const char *const S[] = { "        seccion p\n        even\n", "        seccion p\n        even\n", "        seccion c\n", "        seccion c\n", "        seccion s\n", "        seccion v1\n", "        seccion v2\n" };
        for (int k = 0; k < 7; k++) { int hay = 0; for (struct recurso *q = recursos; q; q = q->sig) if (q->k == K[k]) { if (!hay++) { tx_pon(t, S[k]); if (K[k] == 'g' || K[k] == 'c') tx_pon(t, "        if * == 0\n        ds.b    128                     ; la casilla 0, vacia\n        endif\n"); } if (K[k] == 'b') tx_pon(t, "        even\n"); tx_pon(t, "        linea \""); tx_pon(t, e->arc[q->arch].ruta); tx_pon(t, "\","); tx_num(t, q->lin); tx_c(t, '\n'); tx_pon(t, q->eti); tx_pon(t, K[k] == 'p' ? ": incpal  " : K[k] == 'g' || K[k] == 'l' ? ": incpng  " : ": incbin  "); tx_pon(t, q->txt); tx_c(t, '\n'); } }
        tx_pon(t, "        seccion ram\n        even\n_ram_ini:\n"); if (ram.d) tx_pon(t, ram.d); tx_pon(t, "_ram_fin:\n        seccion p\n        even\n");
    }
    for (struct sim *s = e->orden; s; s = s->sig) if (s->clase == C_TIPO && s->t && s->t->k == K_STR && s->t->listo) { struct tx *q = &r->var; tx_pon(q, "s "); tx_pon(q, s->nom); tx_c(q, ' '); tx_num(q, s->t->tam); tx_c(q, '\n'); for (struct sim *c = s->campos; c; c = c->sig) { tx_pon(q, "c "); tx_pon(q, c->nom); tx_c(q, ' '); tx_num(q, c->dir); tx_c(q, ' '); if (c->t) tx_tipo(e, q, c->t, 0); tx_c(q, '\n'); } }
fin:
    r->nerr = e->nerr; int x = e->memoria || r->sal.err || rom.err || ram.err || ini.err || e->cue.err || r->err.err ? DECO_E_MEMORIA : e->nerr ? DECO_E_ENSAMBLA : 0;
    tx_libera(&rom); tx_libera(&ram); tx_libera(&ini); tx_libera(&e->cue); tx_libera(&e->pre); if (e->g) { if (e->g->i) deco_free(e->g->i); if (e->g->lla) deco_free(e->g->lla); if (e->g->bfin) deco_free(e->g->bfin); deco_free(e->g); }
    if (e->arc) { for (uint32_t i = 0; i < e->arc_n; i++) if (e->arc[i].d) deco_free(e->arc[i].d); deco_free(e->arc); }
    while (e->mem) { struct bloq *b = e->mem->sig; deco_free(e->mem); e->mem = b; } deco_free(e); recursos = 0; return x;
}
