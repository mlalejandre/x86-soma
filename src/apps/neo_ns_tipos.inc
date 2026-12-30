/* SOMA_1409_NEOSCRIPT: los tipos, las constantes y lo que se resuelve al compilar (incluido en neo_ns.c). ex() y st() no tocan el arbol que
 * leen: hacen otro, con su tipo en cada nodo; asi una funcion @inline o una lista calculada se puede volver a leer las veces que haga falta */
static struct nodo *ex(struct ns *e, struct nodo *n);
static struct nodo *conv(struct ns *e, struct nodo *n, struct tipo *t);
static struct nodo *st(struct ns *e, struct nodo *l);
static int entero(const struct tipo *t) { return t->k >= K_BOOL && t->k <= K_I32; }
static int esint(const struct tipo *t) { return entero(t) || t->k == K_LIT; }
static int consigno(const struct tipo *t) { return t->k == K_I8 || t->k == K_I16 || t->k == K_I32 || t->k == K_FIX || t->k == K_LIT; }
static struct tipo *int_t(int tam, int sig) { return tam == 1 ? (sig ? &TI8 : &TU8) : tam == 2 ? (sig ? &TI16 : &TU16) : (sig ? &TI32 : &TU32); }
static int cabe(int64_t v, const struct tipo *t) { switch (t->k) { case K_BOOL: return v == 0 || v == 1; case K_U8: return v >= 0 && v < 256; case K_I8: return v >= -128 && v < 128; case K_U16: return v >= 0 && v < 65536; case K_I16: return v >= -32768 && v < 32768; case K_U32: return v >= 0 && v <= 0xFFFFFFFFll; default: return v >= -2147483648ll && v < 2147483648ll; } }
static int64_t ajusta(int64_t v, const struct tipo *t) { switch (t->k) { case K_BOOL: return v != 0; case K_U8: return (uint8_t)v; case K_I8: return (int8_t)v; case K_U16: return (uint16_t)v; case K_I16: return (int16_t)v; case K_U32: case K_PTR: case K_FUN: return (uint32_t)v; case K_LIT: return v; default: return (int32_t)v; } }
static uint32_t alin(const struct tipo *t) { return t->k == K_ARR ? alin(t->b) : t->k == K_STR ? (t->st->fijo ? 2 : 1) : t->tam >= 2 ? 2 : 1; }

static APARTE void cerca(struct ns *e, const char *n, char *o, uint32_t cap)      /* "¿querias decir ...?": el nombre mas parecido */
{
    uint32_t mejor = 3, ln = dl(n); const char *m = 0; o[0] = 0; if (ln < 3 || ln > 40) return;
    const struct lig *l = e->amb; struct sim *s = e->orden;
    while (l || s) {
        const char *c = l ? l->nom : s->nom; if (l) l = l->sig; else s = s->sig;
        uint32_t lc = dl(c); if (lc > 40 || lc + 2 < ln || ln + 2 < lc || c == n || !lc) continue;
        uint8_t f[42]; for (uint32_t j = 0; j <= lc; j++) f[j] = (uint8_t)j;
        for (uint32_t i = 1; i <= ln; i++) { uint8_t d = f[0]; f[0] = (uint8_t)i; for (uint32_t j = 1; j <= lc; j++) { uint8_t x = f[j], v = (uint8_t)(d + ((n[i - 1] | 32) != (c[j - 1] | 32))); if (f[j] + 1 < v) v = (uint8_t)(f[j] + 1); if (f[j - 1] + 1 < v) v = (uint8_t)(f[j - 1] + 1); f[j] = v; d = x; } }
        if (f[lc] < mejor) { mejor = f[lc]; m = c; }
    }
    if (m) { dcp(o, ". \302\277Quer\303\255as decir ", cap); uint32_t k = dl(o); dcp(o + k, m, cap - k); k = dl(o); dcp(o + k, "?", cap - k); }
}
static APARTE void no_existe(struct ns *e, const struct nodo *n, const char *que, const char *nom) { char o[90]; cerca(e, nom, o, sizeof o); if (n) { e->a = n->arch; e->lin = n->lin; } err4(e, e->a, e->lin, que, nom, o[0] ? o : 0, 0); }

/* ---------------------------------------------------------------- los tipos */
static struct tipo *rtipo(struct ns *e, struct tipo *t);
static void estructura(struct ns *e, struct sim *s)
{
    if (s->estado == 2) return;
    if (s->estado == 1) { err4(e, s->arch, s->lin, "la estructura ", s->nom, " se contiene a s\303\255 misma: usa ptr[", "...]"); s->estado = 2; return; }
    s->estado = 1; struct tipo *t = s->t; uint32_t o = 0, par = 0; uint16_t a = e->a; uint32_t l = e->lin;
    for (struct sim *c = s->campos; c; c = c->sig) { e->a = c->arch; e->lin = c->lin; c->t = rtipo(e, c->t); if (c->t->k == K_VOID || (c->t->k == K_ARR && !c->t->n)) err1(e, "ese tipo no vale para un campo"); if (alin(c->t) == 2) { o = (o + 1) & ~1u; par = 1; } c->dir = o; o += c->t->tam; }
    if (par) o = (o + 1) & ~1u;
    if (!o) o = 2;
    if (o > 32000) { err4(e, s->arch, s->lin, "la estructura ", s->nom, " es demasiado grande", 0); o = 2; }
    s->fijo = (uint8_t)par; t->tam = o; s->estado = 2; e->a = a; e->lin = l;
}
static struct tipo *rtipo(struct ns *e, struct tipo *t)
{
    if (t->listo) return t;
    if (++e->prof > ANIDA_MAX) { e->prof--; err1(e, "ese tipo es demasiado complicado"); return &TMAL; }
    if (t->k == K_NOM) {
        struct sim *s = global(e, t->nom);
        if (!s || s->clase != C_TIPO) { no_existe(e, 0, "no conozco el tipo ", t->nom); e->prof--; return &TMAL; }
        s->usado = 1; if (s->rom) { e->prof--; return &TU8; }                    /* enum */
        if (!s->t) { s->t = ntipo(e, K_STR, 0); s->t->st = s; s->t->listo = 1; }
        estructura(e, s); e->prof--; return s->t;
    }
    if (t->k == K_ARR) {
        t->b = rtipo(e, t->b); t->n = 0;
        if (t->nx) { struct nodo *x = ex(e, t->nx); if (x->op != N_NUM || !esint(x->t) || x->v < 1 || x->v > 0x100000) { if (x->t->k != K_MAL) errn(e, t->nx, "el tama\303\261o de una tabla es un n\303\272mero fijo, de 1 en adelante", 0, 0); } else t->n = (uint32_t)x->v; if (!t->n) t->n = 1; }
        if (t->b->k == K_VOID || (t->b->k == K_ARR && !t->b->n)) err1(e, "ese tipo no vale para una tabla");
        uint64_t z = (uint64_t)t->b->tam * t->n; if (z > 0x100000) { err1(e, "esa tabla no cabe en ning\303\272n sitio"); z = 2; } t->tam = (uint32_t)z;
    } else if (t->k == K_FUN) { t->b = rtipo(e, t->b); for (struct tlis *p = t->par; p; p = p->sig) p->t = rtipo(e, p->t); }
    t->listo = 1; e->prof--; return t;
}
/* los ptr[...] nacen "listos" (miden 4), pero a que apuntan se mira al usarlos */
static struct tipo *de(struct ns *e, struct tipo *t) { if (!t->b->listo || t->b->k == K_NOM) t->b = rtipo(e, t->b); return t->b; }
static int igual(struct ns *e, struct tipo *a, struct tipo *b)
{
    int k = 0;
    while (a != b) { if (a->k != b->k || ++k > 8) return 0; if (a->k == K_STR) return a->st == b->st; if (a->k == K_ARR && a->n != b->n) return 0; if (a->k == K_FUN) { struct tlis *x = a->par, *y = b->par; for (; x && y; x = x->sig, y = y->sig) if (x->t->k != y->t->k) return 0; if (x || y) return 0; } if (!a->b) return 1; a = de(e, a); b = de(e, b); }
    return 1;
}
static void tx_tipo(struct ns *e, struct tx *t, struct tipo *p, int k)
{
    static const char *const N[] = { "nada", "bool", "u8", "i8", "u16", "i16", "u32", "i32", "fix", "un n\303\272mero" };
    if (p->k <= K_LIT) tx_pon(t, N[p->k]); else if (k > 5) tx_pon(t, "..."); else if (p->k == K_PTR) { tx_pon(t, "ptr["); tx_tipo(e, t, de(e, p), k + 1); tx_c(t, ']'); }
    else if (p->k == K_ARR) { tx_tipo(e, t, p->b, k + 1); tx_c(t, '['); if (p->n) tx_num(t, p->n); tx_c(t, ']'); } else if (p->k == K_STR) tx_pon(t, p->st->nom); else tx_pon(t, p->k == K_FUN ? "func" : p->nom ? p->nom : "?");
}
static APARTE void err_tipo(struct ns *e, const struct nodo *n, struct tipo *es, struct tipo *quiere, const char *mas)
{
    if (es->k == K_MAL || quiere->k == K_MAL) return;
    struct tx t; dzero(&t, sizeof t); tx_pon(&t, "aqu\303\255 va un "); tx_tipo(e, &t, quiere, 0); tx_pon(&t, " y esto es "); tx_tipo(e, &t, es, 0); if (mas) tx_pon(&t, mas); errn(e, n, t.d ? t.d : "", 0, 0); tx_libera(&t);
}

/* ---------------------------------------------------------------- cuentas que se hacen al compilar */
static const int32_t SEN90[65] = {                                              /* sen(i * 90 / 64 grados) * 65536 */
    0, 1608, 3216, 4821, 6424, 8022, 9616, 11204, 12785, 14359, 15924, 17479, 19024, 20557, 22078, 23586, 25080, 26558, 28020, 29466, 30893, 32303, 33692, 35062, 36410, 37736, 39040, 40320, 41576, 42806, 44011, 45190, 46341, 47464, 48559, 49624, 50660, 51665, 52639, 53581, 54491, 55368, 56212, 57022, 57798, 58538, 59244, 59914, 60547, 61145, 61705, 62228, 62714, 63162, 63572, 63944, 64277, 64571, 64827, 65043, 65220, 65358, 65457, 65516, 65536 };
static int32_t seno_fix(int64_t a)                                             /* a: la vuelta entera son 256 (con 16 bits de decimales) */
{
    uint32_t x = (uint32_t)a & 0xFFFFFF; int neg = x >= 0x800000; x &= 0x7FFFFF; if (x > 0x400000) x = 0x800000 - x;
    uint32_t i = x >> 16, f = x & 0xFFFF; int32_t v = SEN90[i]; if (f) v += (int32_t)(((int64_t)(SEN90[i + 1] - SEN90[i]) * f + 32768) >> 16); return neg ? -v : v;
}
static int64_t raiz_(uint64_t v) { uint64_t r = 0, b = 1ull << 62; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (int64_t)r; }
static int64_t suelo_div(int64_t a, int64_t b) { int64_t q = a / b; return (a % b) && ((a < 0) != (b < 0)) ? q - 1 : q; }
static int cte(const struct nodo *n) { return n->op == N_NUM || n->op == N_SIM; }
static const char *sim_txt(struct ns *e, const struct nodo *n) { if (n->op == N_SIM) return n->s; struct tx t; dzero(&t, sizeof t); if (n->v < 0) tx_c(&t, '('); tx_num(&t, n->v); if (n->v < 0) tx_c(&t, ')'); const char *s = t.d ? U(e, t.d) : "0"; tx_libera(&t); return s; }
static struct nodo *nsim(struct ns *e, const char *a, const char *b, const char *c, const char *d, struct tipo *t)
{
    struct tx x; dzero(&x, sizeof x); tx_pon(&x, a); if (b) tx_pon(&x, b); if (c) tx_pon(&x, c); if (d) tx_pon(&x, d);
    struct nodo *n = nn(e, N_SIM, 0, 0); n->t = t; if (x.n > 400) { errn(e, 0, "esa cuenta con nombres del ensamblador es demasiado larga", 0, 0); n->s = "0"; } else n->s = x.d ? U(e, x.d) : "0"; tx_libera(&x); return n;
}
static struct nodo *cuenta(struct ns *e, int op, struct nodo *a, struct nodo *b, struct tipo *t)   /* dos fijos: el resultado, o 0 si no se puede */
{
    if (a->op == N_NUM && b->op == N_NUM) {
        int64_t x = a->v, y = b->v, v = 0; int fx = t->k == K_FIX;
        switch (op) {
        case '+': v = x + y; break; case '-': v = x - y; break; case '&': v = x & y; break; case '|': v = x | y; break; case '^': v = x ^ y; break;
        case '*': v = fx && a->t->k == K_FIX && b->t->k == K_FIX ? (x * y) >> 16 : (int64_t)((uint64_t)x * (uint64_t)y); break;
        case 'L': v = y < 0 || y > 31 ? 0 : (int64_t)((uint64_t)x << y); break; case 'R': v = y < 0 || y > 31 ? (x < 0 ? -1 : 0) : x >> y; break;
        default: if (!y) { errn(e, b, "divisi\303\263n por cero", 0, 0); return nmal(e); } v = op == '/' ? (b->t->k == K_FIX ? (x * 65536) / y : x / y) : op == 'D' ? suelo_div(x, y) : x - suelo_div(x, y) * y;
        }
        if (t->k == K_LIT && (v > 0xFFFFFFFFll || v < -2147483648ll)) { errn(e, a, "esa cuenta no cabe en 32 bits", 0, 0); v = 0; }
        struct nodo *n = nnum(e, ajusta(v, t), t); n->lin = a->lin; n->arch = a->arch; return n;
    }
    if (t->k == K_FIX && (op == '*' || op == '/')) return 0;
    static const char *const T = "+-*&|^LRD%"; static const char *const O[] = { "+", "-", "*", "&", "|", "^", "<<", ">>", "/", "%" };
    for (int i = 0; T[i]; i++) if (T[i] == op) { struct nodo *m = nsim(e, "(", sim_txt(e, a), O[i], sim_txt(e, b), t); m->s = nsim(e, m->s, ")", 0, 0, t)->s; return m; }
    return 0;
}

/* ---------------------------------------------------------------- pasar de un tipo a otro */
static int lvalor(const struct nodo *n) { return n->op == N_VAR || n->op == N_CAMPO || n->op == N_INDEX || n->op == N_DEREF; }
static void a_memoria(struct nodo *n) { while (n->op == N_CAMPO || (n->op == N_INDEX && n->a->t->k == K_ARR)) n = n->a; if (n->op == N_VAR) n->sim->enmem = 1; }
static struct nodo *castea(struct ns *e, struct nodo *n, struct tipo *t) { if (n->op == N_NUM && entero(n->t) && entero(t)) { struct nodo *q = nnum(e, ajusta(n->v, t), t); q->lin = n->lin; q->arch = n->arch; return q; } struct nodo *c = nn(e, N_CAST, n, 0); c->t = t; c->lin = n->lin; c->arch = n->arch; return c; }
static struct nodo *copia_n(struct ns *e, const struct nodo *n) { struct nodo *c = (struct nodo *)nuevo(e, sizeof *c); *c = *n; c->sig = 0; return c; }
/* la misma cuenta, hecha con menos bits: sumar en 32 para quedarse 16 es tirar el tiempo */
static struct nodo *estrecha(struct ns *e, struct nodo *n, struct tipo *t)
{
    if (n->op == N_NUM) return nnum(e, ajusta(n->v, t), t);
    if (n->t->tam == t->tam) { if (n->t->k == t->k) return n; struct nodo *c = copia_n(e, n); if (n->op == N_BIN && (n->v == 'R' || n->v == 'D' || n->v == '%')) return castea(e, n, t); if (n->op == N_MIN || n->op == N_MAX || n->op == N_ABS || n->op == N_VAR || n->op == N_INTEGRA || n->op == N_LLAMA || n->op == N_CAST) return castea(e, n, t); c->t = t; return c; }
    if (n->t->tam < t->tam || !entero(n->t)) return castea(e, n, t);
    if (n->op == N_BIN && (n->v == '+' || n->v == '-' || n->v == '&' || n->v == '|' || n->v == '^' || (n->v == '*' && t->tam == 2))) { struct nodo *c = copia_n(e, n); c->a = estrecha(e, n->a, t); c->b = estrecha(e, n->b, t); c->t = t; return c; }
    if (n->op == N_BIN && n->v == 'L' && n->b->op == N_NUM) { struct nodo *c = copia_n(e, n); c->a = estrecha(e, n->a, t); c->t = t; return c; }
    if (n->op == N_NEG || n->op == N_INV) { struct nodo *c = copia_n(e, n); c->a = estrecha(e, n->a, t); c->t = t; return c; }
    if (n->op == N_COND) { struct nodo *c = copia_n(e, n); c->b = estrecha(e, n->b, t); c->c = estrecha(e, n->c, t); c->t = t; return c; }
    if (n->op == N_CAST && entero(n->a->t)) { if (n->a->t->tam >= t->tam) return estrecha(e, n->a, t); return castea(e, n->a, t); }
    if (n->op == N_SIM) { struct nodo *c = copia_n(e, n); c->t = t; c->s = nsim(e, "(", n->s, t->tam == 1 ? ")&$FF" : ")&$FFFF", 0, t)->s; c->s = nsim(e, "(", c->s, ")", 0, t)->s; return c; }
    return castea(e, n, t);
}
static struct nodo *a_dir(struct ns *e, struct nodo *n)                         /* la direccion de algo que esta en memoria */
{
    if (n->op == N_DEREF) return n->a;
    a_memoria(n); struct nodo *d = nn(e, N_DIR, n, 0); d->lin = n->lin; d->arch = n->arch; d->t = ptr_a(e, n->t->k == K_ARR ? n->t->b : n->t); return d;
}
static struct nodo *decae(struct ns *e, struct nodo *n) { return (n->t->k == K_STR || n->t->k == K_ARR) && lvalor(n) ? a_dir(e, n) : n; }   /* una tabla o una estructura, por su direccion */
static struct nodo *conv(struct ns *e, struct nodo *n, struct tipo *t)
{
    if (t->k != K_STR && t->k != K_ARR) n = decae(e, n);
    struct tipo *s = n->t; if (s->k == K_MAL || t->k == K_MAL) return n;
    if (n->op == N_NUM && s->k == K_LIT) {
        if (t->k == K_FIX) { if (n->v < -32768 || n->v > 32767) { errn(e, n, "un fix va de -32768 a 32767", 0, 0); return nmal(e); } return nnum(e, n->v * 65536, t); }
        if (entero(t) && t->k != K_BOOL) { int64_t m = 1ll << (t->tam * 8 - 1); if (n->v < -m || n->v >= 2 * m) { struct tx x; dzero(&x, sizeof x); tx_num(&x, n->v); tx_pon(&x, " no cabe en un "); tx_tipo(e, &x, t, 0); errn(e, n, x.d ? x.d : "", 0, 0); tx_libera(&x); return nmal(e); } return nnum(e, ajusta(n->v, t), t); }
        if (t->k == K_BOOL) return nnum(e, n->v != 0, t);
        if (t->k == K_LIT) return n;
        err_tipo(e, n, s, t, t->k == K_PTR ? ": una direcci\303\263n se escribe ptr[u16](0x400000)" : 0); return nmal(e);
    }
    if (igual(e, s, t)) return n;
    if (t->k == K_BOOL && (esint(s) || s->k == K_PTR || s->k == K_FUN)) { if (n->op == N_NUM) return nnum(e, n->v != 0, t); struct nodo *c = nn(e, N_CMP, n, nnum(e, 0, s)); c->v = 'n'; c->t = &TB; return c; }
    if (entero(t) && entero(s)) { if (n->op == N_NUM) return nnum(e, ajusta(n->v, t), t); return t->tam <= s->tam ? estrecha(e, n, t) : n->op == N_SIM ? nsim(e, n->s, 0, 0, 0, t) : castea(e, n, t); }
    if (t->k == K_FIX && entero(s)) { if (n->op == N_NUM) return nnum(e, ajusta(n->v * 65536, t), t); return castea(e, s->tam == 4 ? estrecha(e, n, &TI16) : n, t); }
    if (entero(t) && s->k == K_FIX) { err_tipo(e, n, s, t, ": usa int(...) para quitar los decimales"); return nmal(e); }
    if (t->k == K_PTR && s->k == K_PTR) { if (de(e, s)->k == K_VOID || de(e, t)->k == K_VOID) { struct nodo *c = copia_n(e, n); c->t = t; return c; } if (n->op == N_SIM && n->f == 9) { struct nodo *c = copia_n(e, n); c->t = t; return c; } err_tipo(e, n, s, t, ": si es lo que quieres, convi\303\251rtelo con ptr[...](...)"); return nmal(e); }
    if (t->k == K_FUN && s->k == K_PTR && de(e, s)->k == K_VOID) { struct nodo *c = copia_n(e, n); c->t = t; return c; }
    err_tipo(e, n, s, t, 0); return nmal(e);
}
static struct nodo *forzado(struct ns *e, struct nodo *n, struct tipo *t)        /* u8(x), ptr[u16](x): lo que se pide a mano */
{
    n = decae(e, n); struct tipo *s = n->t; if (s->k == K_MAL || t->k == K_MAL) return n;
    if (t->k == K_PTR || t->k == K_FUN) { if (esint(s) || s->k == K_PTR || s->k == K_FUN) { if (n->op == N_NUM) return nnum(e, (uint32_t)n->v, t); struct nodo *c; if (s->tam == 4 || n->op == N_SIM) { if (n->op == N_SIM) { c = copia_n(e, n); c->t = t; return c; } return castea(e, n, t); } return castea(e, castea(e, n, consigno(s) ? &TI32 : &TU32), t); } }
    if (entero(t) && t->k != K_BOOL && (s->k == K_PTR || s->k == K_FUN)) { struct nodo *c; if (n->op == N_NUM) return nnum(e, ajusta(n->v, t), t); if (n->op == N_SIM) { c = copia_n(e, n); c->t = &TU32; } else c = castea(e, n, &TU32); return t->tam == 4 ? (c->t = t, c) : estrecha(e, c, t); }
    if (entero(t) && s->k == K_FIX) { if (n->op == N_NUM) return nnum(e, ajusta(n->v >> 16, t), t); struct nodo *c = castea(e, n, &TI16); return t->k == K_I16 ? c : conv(e, c, t); }
    if (n->op == N_NUM && s->k == K_LIT && entero(t)) return nnum(e, ajusta(n->v, t), t);
    return conv(e, n, t);
}
static struct tipo *comun(struct tipo *a, struct tipo *b)                        /* en que tipo se hace una cuenta con los dos */
{
    if (a->k == K_FIX || b->k == K_FIX) return &TFIX;
    int ta = a->tam < 2 ? 2 : (int)a->tam, tb = b->tam < 2 ? 2 : (int)b->tam, sa = consigno(a) || a->tam < 2, sb = consigno(b) || b->tam < 2;   /* un byte cabe con su signo en 16 bits */
    if (ta == tb) { if (sa == sb) return int_t(ta, sa); if (a->tam < 2 || b->tam < 2) { if ((a->tam < 2 && a->k != K_I8) || (b->tam < 2 && b->k != K_I8)) return int_t(ta, a->tam < 2 ? sb : sa); } return &TI32; }
    return int_t(4, consigno(a) || consigno(b));                                /* si uno puede ser negativo, el resultado tambien */
}
static struct tipo *tlit(int64_t v) { return v >= -32768 && v < 32768 ? &TI16 : v >= 0 && v < 65536 ? &TU16 : v < 2147483648ll ? &TI32 : &TU32; }
static void fija_lit(struct ns *e, struct nodo **a, struct nodo **b)             /* un numero suelto toma el tipo del otro, si cabe */
{
    if ((*a)->t->k == K_LIT && (*b)->t->k != K_LIT) { struct nodo **x = a; a = b; b = x; }
    if ((*b)->t->k != K_LIT || (*a)->t->k == K_LIT || !entero((*a)->t)) return;
    struct tipo *t = (*a)->t; if (t->k == K_BOOL) t = &TU8;
    *b = nnum(e, (*b)->v, cabe((*b)->v, t) ? t : tlit((*b)->v));
}

/* ---------------------------------------------------------------- las variables */
static struct sim *local(struct ns *e, const char *nom, struct tipo *t)
{
    struct sim *s = (struct sim *)nuevo(e, sizeof *s); s->nom = nom; s->clase = C_LOCAL; s->t = t; s->reg = -1; s->lin = e->lin; s->arch = e->a; s->sig = e->loc; e->loc = s;
    if (t->k == K_STR || t->k == K_ARR) s->enmem = 1;
    return s;
}
static void liga(struct ns *e, const char *nom, struct sim *s, struct nodo *cte_) { struct lig *l = (struct lig *)nuevo(e, sizeof *l); l->nom = nom; l->s = s; l->cte = cte_; l->sig = e->amb; e->amb = l; }
static struct lig *ligado(struct ns *e, const char *n) { for (struct lig *l = e->amb; l; l = l->sig) if (l->nom == n) return l; return 0; }
static struct nodo *nvar(struct ns *e, struct sim *s) { struct nodo *n = nn(e, N_VAR, 0, 0); n->sim = s; n->t = s->t; if (s->usado < 255) s->usado++; return n; }
static struct nodo *asigna(struct ns *e, struct nodo *a, struct nodo *b) { struct nodo *n = nn(e, S_ASIG, a, b); n->lin = b->lin; n->arch = b->arch; return n; }
static struct tipo *tvar(struct ns *e, struct nodo *v)                           /* el tipo de una variable que nace con ese valor */
{
    (void)e; if (v->t->k == K_LIT) return tlit(v->v); if (v->t->k == K_MAL) return &TI16; return v->t;
}
/* la direccion de algo de fuera es un valor fijo: sirve para rellenar tablas */
static struct nodo *dir_fija(struct ns *e, struct nodo *n)
{
    if (n->op != N_DIR) return n;
    struct nodo *b = n->a; int64_t o = 0;
    while (b->op == N_CAMPO || (b->op == N_INDEX && b->a->t->k == K_ARR && b->b->op == N_NUM)) { o += b->op == N_CAMPO ? b->v : b->b->v * b->t->tam; b = b->a; }
    if (b->op != N_VAR || b->sim->clase != C_VAR || b->sim->fijo) return n;
    struct tx t; dzero(&t, sizeof t); tx_num(&t, o); struct nodo *r = o ? nsim(e, b->sim->eti, "+", t.d ? t.d : "0", 0, n->t) : nsim(e, b->sim->eti, 0, 0, 0, n->t); tx_libera(&t); return r;
}
/* una variable de fuera: su tipo (y, si no lo dice, el de su valor) */
static void mira_var(struct ns *e, struct sim *s)
{
    if (s->estado) return;
    uint16_t a = e->a; uint32_t l = e->lin; struct lig *m = e->amb; e->a = s->arch; e->lin = s->lin; e->amb = 0; s->estado = 1;
    if (s->t) s->t = rtipo(e, s->t);
    if (s->fijo) { struct nodo *n = ex(e, s->ini); n = forzado(e, n, &TU32); if (!cte(n)) { errn(e, s->ini, "la direcci\303\263n de at tiene que ser un n\303\272mero fijo", 0, 0); n = nnum(e, 0, &TU32); } s->ini = n; }
    else if (s->ini && !s->t) { struct nodo *n = dir_fija(e, decae(e, ex(e, s->ini))); if (!cte(n) || n->t->k == K_MAL) { if (n->t->k != K_MAL) errn(e, s->ini, "el valor inicial de una variable de fuera tiene que ser fijo", 0, 0); s->t = &TI16; s->ini = nnum(e, 0, &TI16); } else { s->t = tvar(e, n); s->ini = n; } }
    if (s->t && s->t->k == K_ARR && !s->t->n) {                                  /* u8[] = ...: tantos como valores */
        struct nodo *i = s->ini; uint32_t n = 0;
        if (i && i->op == N_CAD) n = (uint32_t)i->v + 1; else if (i && i->op == N_LISTA) { for (struct nodo *x = i->a; x; x = x->sig) n++; }
        else if (i && i->op == N_COMPR) { struct nodo *q[3] = { 0, 0, 0 }; int k = 0; for (struct nodo *x = i->b; x && k < 3; x = x->sig) q[k++] = ex(e, x->a); int64_t d = 0, h = 0, p = 1; if (k) { if (k == 1) h = q[0]->v; else { d = q[0]->v; h = q[1]->v; } if (k == 3) p = q[2]->v; } if (p > 0 && h > d) n = (uint32_t)((h - d + p - 1) / p); else if (p < 0 && h < d) n = (uint32_t)((d - h - p - 1) / -p); }
        else if (i && i->op == N_LLAMA) n = 0xFFFFFF;                           /* archivo(...): lo que mida */
        else if (i && i->op == N_BIN && i->v == '*' && i->a->op == N_LISTA) { struct nodo *c = ex(e, i->b); n = 1; for (struct nodo *x = i->a->a; x && x->sig; x = x->sig) n++; if (c->op == N_NUM && c->v > 0 && c->v < 0x100000) n *= (uint32_t)c->v; }
        if (n == 0xFFFFFF) { s->t->nx = 0; s->t->tam = s->t->b->tam; s->ext |= 2; } else { if (!n && !s->ext) { err1(e, "esa tabla no dice cu\303\241ntos valores tiene"); n = 1; } s->t->n = n; s->t->tam = n * s->t->b->tam; }
    }
    if (s->t && s->t->k == K_VOID) err1(e, "ese tipo no vale para una variable");
    s->estado = 2; e->a = a; e->lin = l; e->amb = m;
}
static struct nodo *valor_de(struct ns *e, struct sim *s)                        /* una constante */
{
    if (s->estado == 1) { errn(e, 0, "la constante ", s->nom, " se calcula con ella misma"); return nmal(e); }
    if (!s->estado) {
        uint16_t a = e->a; uint32_t l = e->lin; struct lig *m = e->amb; e->a = s->arch; e->lin = s->lin; e->amb = 0; s->estado = 1;
        if (++e->prof > ANIDA_MAX) { err1(e, "demasiadas constantes que dependen unas de otras"); s->ini = nmal(e); } else { struct nodo *n = ex(e, s->ini); if (!cte(n)) { errn(e, s->ini, "una constante necesita un valor fijo", 0, 0); n = nmal(e); } s->ini = n; }
        e->prof--; s->estado = 2; e->a = a; e->lin = l; e->amb = m;
    }
    struct nodo *n = copia_n(e, s->ini); n->lin = e->lin; n->arch = e->a; return n;
}
static const char *eti_de(struct sim *s) { return s->eti; }
static struct nodo *nombre_(struct ns *e, struct nodo *n)
{
    struct lig *l = ligado(e, n->s); if (l) { if (l->cte) return copia_n(e, l->cte); return nvar(e, l->s); }
    struct sim *s = global(e, n->s); if (!s) { no_existe(e, n, "no conozco ", n->s); return nmal(e); }
    if (s->clase == C_CONST) return valor_de(e, s);
    if (s->clase == C_VAR) { mira_var(e, s); if (!s->usado) s->usado = 1; struct nodo *v = nn(e, N_VAR, 0, 0); v->sim = s; v->t = s->t ? s->t : &TMAL; return v; }
    if (s->clase == C_FUN) { if (s->interr || s->integra) { errn(e, n, "la direcci\303\263n de una funci\303\263n @inline no existe: qu\303\255tale @inline a ", s->nom, 0); return nmal(e); } s->usado = 1; struct tipo *t = ntipo(e, K_FUN, 0); t->tam = 4; t->listo = 1; s->t = rtipo(e, s->t); t->b = s->t; struct tlis **z = &t->par; for (struct sim *p = s->campos; p; p = p->sig) { p->t = rtipo(e, p->t); struct tlis *x = (struct tlis *)nuevo(e, sizeof *x); x->t = p->t->k == K_STR ? ptr_a(e, p->t) : p->t; *z = x; z = &x->sig; } return nsim(e, eti_de(s), 0, 0, 0, t); }
    errn(e, n, s->nom, " es un tipo, no un valor", 0); return nmal(e);
}

/* ---------------------------------------------------------------- las operaciones */
static struct nodo *nbin(struct ns *e, int op, struct nodo *a, struct nodo *b, struct tipo *t)
{
    if (cte(a) && cte(b)) { struct nodo *c = cuenta(e, op, a, b, t); if (c) return c; }
    if (b->op == N_NUM && !b->v && (op == '+' || op == '-' || op == '|' || op == '^' || op == 'L' || op == 'R')) return a->t->k == t->k ? a : castea(e, a, t);
    if (b->op == N_NUM && b->t->k != K_FIX && b->v == 1 && (op == '*' || op == '/' || op == 'D')) return a->t->k == t->k ? a : castea(e, a, t);
    if ((op == '+' || op == '-') && b->op == N_NUM && a->op == N_BIN && (a->v == '+' || a->v == '-') && a->b->op == N_NUM && a->t->k == t->k && t->k != K_PTR) { int64_t v = (a->v == '-' ? -a->b->v : a->b->v) + (op == '-' ? -b->v : b->v); struct nodo *c = copia_n(e, a); c->v = '+'; c->b = nnum(e, ajusta(v, t), t); return c; }
    struct nodo *n = nn(e, N_BIN, a, b); n->v = op; n->t = t; n->lin = a->lin; n->arch = a->arch; return n;
}
static struct nodo *por_tam(struct ns *e, struct nodo *i, uint32_t tam)          /* un indice, en bytes */
{
    if (i->op == N_NUM) return nnum(e, i->v * tam, &TI32);
    if (tam == 1) return conv(e, i, &TI32);
    struct nodo *k = nnum(e, tam, &TI32);
    if (!(tam & (tam - 1))) { int b = 0; while (1u << b < tam) b++; return nbin(e, 'L', conv(e, i, &TI32), nnum(e, b, &TI16), &TI32); }
    return nbin(e, '*', conv(e, i, &TI32), k, &TI32);
}
static struct nodo *opera(struct ns *e, int op, struct nodo *a, struct nodo *b, const struct nodo *n)
{
    a = decae(e, a); b = decae(e, b); struct tipo *x = a->t, *y = b->t; if (x->k == K_MAL || y->k == K_MAL) return nmal(e);
    if (x->k == K_PTR || y->k == K_PTR) {
        if (op == '+' && y->k == K_PTR) { struct nodo *z = a; a = b; b = z; x = a->t; y = b->t; }
        if (op == '-' && x->k == K_PTR && y->k == K_PTR && igual(e, x, y)) { struct nodo *d = nbin(e, '-', forzado(e, a, &TI32), forzado(e, b, &TI32), &TI32); uint32_t t = de(e, x)->tam; return t > 1 ? opera(e, 'D', d, nnum(e, t, &TI32), n) : d; }
        if ((op == '+' || op == '-') && esint(y) && x->k == K_PTR) { uint32_t t = de(e, x)->tam; if (!t) { errn(e, n, "ese puntero no dice a qu\303\251 apunta", 0, 0); return nmal(e); } struct nodo *k = por_tam(e, b, t); if (cte(a) && cte(k)) return cuenta(e, op, a, k, x); struct nodo *r = nn(e, N_BIN, a, k); r->v = op; r->t = x; return r; }
        errn(e, n, "con un puntero solo se puede sumar o restar un n\303\272mero", 0, 0); return nmal(e);
    }
    if (!(esint(x) || x->k == K_FIX) || !(esint(y) || y->k == K_FIX)) { errn(e, n, "esa operaci\303\263n es entre n\303\272meros", 0, 0); return nmal(e); }
    if ((op == 'D' || op == '%' || op == '/') && b->op == N_NUM && !b->v) { errn(e, n, "divisi\303\263n por cero", 0, 0); return nmal(e); }
    if (op == 'L' || op == 'R') {
        if (y->k == K_FIX) { errn(e, n, "se desplaza un n\303\272mero entero de bits", 0, 0); return nmal(e); }
        if (b->op == N_NUM && (b->v < 0 || b->v > 31)) { errn(e, n, "se puede desplazar de 0 a 31 bits", 0, 0); return nmal(e); }
        if (x->k == K_LIT && y->k == K_LIT) return nbin(e, op, a, b, &TLIT);
        if (x->k == K_LIT) a = nnum(e, a->v, a->v >= 0 && a->v < 65536 ? &TU16 : tlit(a->v));
        else if (x->tam < 2 && op == 'L') a = conv(e, a, x->k == K_I8 ? &TI16 : &TU16);
        else if (x->k == K_BOOL) a = conv(e, a, &TU8);
        if (b->t->k == K_LIT) b = nnum(e, b->v, &TI16);
        if (b->t->tam == 4) b = estrecha(e, b, &TI16);
        return nbin(e, op, a, b, a->t);
    }
    if (x->k == K_FIX || y->k == K_FIX) {
        if (op == '&' || op == '|' || op == '^') { errn(e, n, "con decimales no hay operaciones de bits: usa bits(...)", 0, 0); return nmal(e); }
        if (op == 'D') { errn(e, n, "con decimales se divide con /", 0, 0); return nmal(e); }
        if (op == '*' || op == '/') {                                            /* por un entero de 16 bits es mas barato que por otro fix */
            if (op == '*' && x->k != K_FIX) { struct nodo *z = a; a = b; b = z; }
            if (a->t->k == K_FIX && esint(b->t)) {
                if (b->op == N_NUM && b->v > 0 && b->v < 32768 && !(b->v & (b->v - 1)) && a->op != N_NUM) { int k = 0; while (1 << k < b->v) k++; return k ? nbin(e, op == '*' ? 'L' : 'R', a, nnum(e, k, &TI16), &TFIX) : a; }
                b = b->t->k == K_LIT ? conv(e, b, &TI16) : b->t->tam == 4 ? estrecha(e, b, &TI16) : b->t->k == K_U16 ? conv(e, b, &TFIX) : conv(e, b, &TI16); return nbin(e, op, a, b, &TFIX);
            }
            if (op == '*' && b->op == N_NUM && !(b->v & 0xFFFF) && a->op != N_NUM) return opera(e, op, a, nnum(e, b->v >> 16, &TLIT), n);
            a = conv(e, a, &TFIX);
        }
        return nbin(e, op, conv(e, a, &TFIX), op == '/' || op == '*' ? b : conv(e, b, &TFIX), &TFIX);
    }
    if (op == '/') { if (a->op == N_NUM && b->op == N_NUM && x->k == K_LIT && y->k == K_LIT) return nbin(e, '/', conv(e, a, &TFIX), conv(e, b, &TFIX), &TFIX); errn(e, n, "entre enteros se divide con // (o pasa uno a fix para tener decimales)", 0, 0); return nmal(e); }
    if (x->k == K_LIT && y->k == K_LIT) return nbin(e, op, a, b, &TLIT);
    fija_lit(e, &a, &b); struct tipo *t; x = a->t; y = b->t;
    if (op == '&' || op == '|' || op == '^') { if (x->tam == y->tam && !consigno(x) && !consigno(y)) t = x->k == K_BOOL ? y : x; else t = comun(x, y); if (op == '&' && !consigno(x) && x->tam < y->tam) t = x; if (op == '&' && !consigno(y) && y->tam < x->tam) t = y; if (t->k == K_BOOL && x->k != y->k) t = &TU8; }
    else if ((op == '%' || op == 'D') && !consigno(x) && !consigno(y) && x->tam < 4 && y->tam < 4) t = &TU16;
    else if (op == '*' && !consigno(x) && !consigno(y) && x->tam < 2 && y->tam < 2) t = &TU16;
    else { t = comun(x, y); if (op == '*' && t->tam == 2) t = int_t(4, consigno(t)); }
    return nbin(e, op, conv(e, a, t), conv(e, b, t), t);
}
static struct nodo *niega_c(struct ns *e, struct nodo *c)
{
    if (c->op == N_NUM) return nnum(e, !c->v, &TB);
    if (c->op == N_NO) return c->a;
    if (c->op == N_CMP) { struct nodo *x = copia_n(e, c); static const char A[] = "en<gl>", B[] = "neg<>l"; for (int i = 0; A[i]; i++) if (A[i] == c->v) { x->v = B[i]; break; } return x; }
    struct nodo *n = nn(e, N_NO, c, 0); n->t = &TB; return n;
}
static struct nodo *cond(struct ns *e, struct nodo *n) { n = decae(e, n); if (n->t->k == K_BOOL || n->t->k == K_MAL) return n; if (n->t->k == K_FIX) { struct nodo *c = nn(e, N_CMP, n, nnum(e, 0, &TFIX)); c->v = 'n'; c->t = &TB; return c; } return conv(e, n, &TB); }
static struct nodo *ncmp(struct ns *e, int op, struct nodo *a, struct nodo *b, const struct nodo *n)
{
    a = decae(e, a); b = decae(e, b); if (a->t->k == K_MAL || b->t->k == K_MAL) return nmal(e);
    if (a->t->k == K_PTR || b->t->k == K_PTR || a->t->k == K_FUN || b->t->k == K_FUN) { if (a->t->k == K_PTR && de(e, a->t)->k == K_VOID) a = conv(e, a, b->t); else b = conv(e, b, a->t); }
    else if (a->t->k == K_FIX || b->t->k == K_FIX) { a = conv(e, a, &TFIX); b = conv(e, b, &TFIX); }
    else if (!esint(a->t) || !esint(b->t)) { errn(e, n, "eso no se puede comparar", 0, 0); return nmal(e); }
    else { if (a->t->k == K_LIT && b->t->k == K_LIT) { } else { fija_lit(e, &a, &b); if (a->t->k != b->t->k) { struct tipo *t = comun(a->t, b->t); a = conv(e, a, t); b = conv(e, b, t); } } }
    if (a->t->k == K_MAL || b->t->k == K_MAL) return nmal(e);
    if (a->op == N_NUM && b->op == N_NUM) { int64_t x = a->v, y = b->v; return nnum(e, op == 'e' ? x == y : op == 'n' ? x != y : op == '<' ? x < y : op == '>' ? x > y : op == 'l' ? x <= y : x >= y, &TB); }
    if (a->op == N_NUM) { struct nodo *z = a; a = b; b = z; op = op == '<' ? '>' : op == '>' ? '<' : op == 'l' ? 'g' : op == 'g' ? 'l' : op; }
    struct nodo *c = nn(e, N_CMP, a, b); c->v = op; c->t = &TB; c->lin = n->lin; c->arch = n->arch; return c;
}

/* ---------------------------------------------------------------- las llamadas */
static int hay_llamada(const struct nodo *n)                                     /* algo que puede cambiar la memoria por el camino */
{
    for (; n; n = n->sig) { if (n->op == N_LLAMA || n->op == N_INTEGRA) return 1; if (n->op == N_NUM || n->op == N_SIM || n->op == N_VAR) continue; if ((n->a && hay_llamada(n->a)) || (n->b && hay_llamada(n->b)) || (n->c && hay_llamada(n->c))) return 1; }
    return 0;
}
static int nargs(const struct nodo *l) { int n = 0; for (; l; l = l->sig) n++; return n; }
static APARTE const char *ruta_arg(struct ns *e, struct nodo *l, const char *f)
{
    if (!l || !l->a || l->a->op != N_CAD) { errn(e, l, f, " lleva el nombre de un archivo, entre comillas", 0); return 0; }
    const char *r = l->a->s + l->a->v + 1;                                /* como se escribio */
    for (const char *q = r; *q; q++) if (*q == '"' || *q == '\n') { errn(e, l, "ese nombre de archivo no vale", 0, 0); return 0; }
    return r;
}
/* algo que se trae de un archivo: se apunta una vez y sale al final. k: g sprites, l letras, p paleta, b bytes, 1 y 2 voces */
struct recurso { const char *txt, *eti; char k; uint16_t arch; uint32_t lin; struct recurso *sig; };
static struct nodo *recurso(struct ns *e, char k, const char *txt, struct tipo *t);
static struct nodo *integra(struct ns *e, struct sim *f, struct nodo *args_, const struct nodo *n);
static struct nodo *pasa(struct ns *e, struct sim *f, struct tlis *pt, struct nodo *l, const struct nodo *n)   /* los argumentos, en su orden y con su tipo */
{
    struct nodo *r = 0, **z = &r; const char *nom = f ? f->nom : "esa funci\303\263n"; int k = 0;
    if (!f) { for (; pt && l; pt = pt->sig, l = l->sig) { if (l->s) { errn(e, l, "aqu\303\255 los argumentos van sin nombre", 0, 0); return 0; } struct nodo *a = nn(e, N_ARG, conv(e, ex(e, l->a), pt->t), 0); a->t = pt->t; *z = a; z = &a->sig; } if (pt || l) errn(e, n, "a esa funci\303\263n ", pt ? "le faltan argumentos" : "le sobran argumentos", 0); return r; }
    for (struct sim *p = f->campos; p; p = p->sig, k++) {
        p->t = rtipo(e, p->t); struct nodo *v = 0; int i = 0;
        for (struct nodo *x = l; x; x = x->sig, i++) if (x->s ? x->s == p->nom : i == k) { if (v) errn(e, x, "el argumento ", p->nom, " est\303\241 dos veces"); v = x->a; }
        if (v) { v = ex(e, v); } else if (p->ini) { struct lig *m = e->amb; e->amb = 0; v = ex(e, p->ini); e->amb = m; } else { errn(e, n, nom, ": falta el argumento ", p->nom); return r; }
        struct tipo *t = p->t->k == K_STR || p->t->k == K_ARR ? ptr_a(e, p->t->k == K_ARR ? p->t->b : p->t) : p->t;
        struct nodo *a = nn(e, N_ARG, conv(e, v, t), 0); a->t = t; a->sim = p; *z = a; z = &a->sig;
    }
    int i = 0; for (struct nodo *x = l; x; x = x->sig, i++) { if (!x->s) { if (i >= k) { errn(e, n, nom, ": le sobran argumentos", 0); break; } } else { struct sim *p = f->campos; while (p && p->nom != x->s) p = p->sig; if (!p) { errn(e, x, nom, " no tiene ning\303\272n argumento ", x->s); break; } } }
    return r;
}
static struct nodo *llama_f(struct ns *e, struct sim *f, struct nodo *l, const struct nodo *n)
{
    f->t = rtipo(e, f->t);
    if (f->interr) { errn(e, n, f->nom, " es una interrupci\303\263n: no se llama", 0); return nmal(e); }
    if (f->integra) return integra(e, f, l, n);
    f->usado = 1; struct nodo *c = nn(e, N_LLAMA, 0, pasa(e, f, 0, l, n)); c->sim = f; c->t = f->t->k == K_STR || f->t->k == K_ARR ? &TMAL : f->t; if (c->t == &TMAL) errn(e, n, f->nom, " no puede devolver una estructura entera: devuelve ptr[...]", 0); c->lin = n->lin; c->arch = n->arch; return c;
}
static APARTE struct nodo *de_casa(struct ns *e, const char *s, struct nodo *l, const struct nodo *n, int *si)   /* las que trae el lenguaje */
{
    int k = nargs(l); *si = 1;
    struct nodo *a = l ? l->a : 0, *b = k > 1 ? l->sig->a : 0;
    static const struct { const char *n; int k; } F[] = { { "len", 1 }, { "sizeof", 1 }, { "ord", 1 }, { "alto", 1 }, { "bajo", 1 }, { "int", 1 }, { "bits", 1 }, { "de_bits", 1 }, { "sen", 1 }, { "cos", 1 }, { "raiz", 1 }, { "abs", 1 }, { "min", 2 }, { "max", 2 }, { "color", 3 }, { "imagen", 1 }, { "letras", 1 }, { "paleta", 1 }, { "archivo", 1 }, { "ancho", 1 }, { "altura", 1 }, { "casillas", 1 }, { "tamano", 1 }, { "existe", 1 }, { "banco", 1 }, { "voz", 1 }, { "voz_b", 1 }, { 0, 0 } };
    int i = 0; while (F[i].n && !dig(F[i].n, s)) i++;
    if (!F[i].n) { *si = 0; return 0; }
    if (k != F[i].k && !(k == 2 && dig(s, "imagen"))) { char c[2] = { (char)('0' + F[i].k), 0 }; errn(e, n, s, F[i].k == 1 ? " lleva un argumento" : " lleva argumentos: ", F[i].k == 1 ? 0 : c); return nmal(e); }
    if (dig(s, "len")) { if (a->op == N_CAD) return nnum(e, a->v, &TLIT); a = ex(e, a); if (a->t->k == K_MAL) return a; if (a->t->k != K_ARR || !a->t->n) { errn(e, n, "len es para tablas", 0, 0); return nmal(e); } return nnum(e, a->t->n, &TLIT); }
    if (dig(s, "sizeof")) { struct tipo *t = 0; if (a->op == N_NOMBRE && !ligado(e, a->s)) { t = basico(a->s); struct sim *g = global(e, a->s); if (!t && g && g->clase == C_TIPO) { t = ntipo(e, K_NOM, 0); t->nom = a->s; t = rtipo(e, t); } } if (!t) t = ex(e, a)->t; return nnum(e, t->tam, &TLIT); }
    if (dig(s, "ord")) { if (a->op != N_CAD || a->v != 1) { errn(e, n, "ord lleva una letra, entre comillas", 0, 0); return nmal(e); } return nnum(e, (uint8_t)a->s[0], &TLIT); }
    static const char *const RUTA[] = { "ancho", "altura", "casillas", "tamano", "existe", 0 };
    for (int j = 0; RUTA[j]; j++) if (dig(RUTA[j], s)) { const char *r = ruta_arg(e, l, s); if (!r) return nmal(e); struct nodo *x = nsim(e, s, "(\"", r, "\")", dig(s, "tamano") ? &TU32 : &TI16); return x; }
    if (dig(s, "imagen")) { const char *r = ruta_arg(e, l, s); if (!r) return nmal(e); uint32_t lr = dl(r); int crudo = lr > 4 && dig(r + lr - 4, ".bin"); const char *x = nsim(e, "\"", r, "\"", crudo ? "" : ", columnas", &TU32)->s; if (k == 2) { const char *q = ruta_arg(e, l->sig, s); if (!q) return nmal(e); x = nsim(e, x, ", paleta \"", q, "\"", &TU32)->s; } return recurso(e, crudo ? 'c' : 'g', x, &TU32); }
    if (dig(s, "letras")) { const char *r = ruta_arg(e, l, s); return r ? recurso(e, 'l', nsim(e, "\"", r, "\"", 0, &TU16)->s, &TU16) : nmal(e); }
    if (dig(s, "paleta")) { const char *r = ruta_arg(e, l, s); return r ? recurso(e, 'p', nsim(e, "\"", r, "\"", 0, &TU16)->s, ptr_a(e, &TU16)) : nmal(e); }
    if (dig(s, "archivo") || dig(s, "voz") || dig(s, "voz_b")) { const char *r = ruta_arg(e, l, s); if (!r) return nmal(e); int v = s[0] == 'v'; struct nodo *x = recurso(e, !v ? 'b' : s[3] ? '2' : '1', nsim(e, "\"", r, "\"", 0, &TU8)->s, v ? &TU16 : ptr_a(e, &TU8)); if (!v) x->f = 9; return x; }
    if (dig(s, "color")) { struct nodo *q[3]; int j = 0; for (struct nodo *x = l; x; x = x->sig) { q[j] = ex(e, x->a); if (q[j]->op != N_NUM || q[j]->v < 0 || q[j]->v > 31) { errn(e, x, "color lleva rojo, verde y azul, de 0 a 31 y fijos", 0, 0); return nmal(e); } j++; } int c = 0; for (j = 0; j < 3; j++) { int v = (int)q[j]->v; c |= ((v >> 1) & 15) << (8 - 4 * j) | (v & 1) << (14 - j); } return nnum(e, c, &TU16); }
    a = decae(e, ex(e, a)); if (b) b = decae(e, ex(e, b)); if (a->t->k == K_MAL || (b && b->t->k == K_MAL)) return nmal(e);
    if (dig(s, "banco")) { if (a->op != N_SIM) { errn(e, n, "banco lleva el nombre de una tabla o una funci\303\263n", 0, 0); return nmal(e); } return nsim(e, "banco(", a->s, ")", 0, &TI16); }
    if (dig(s, "int")) { if (a->t->k != K_FIX && !esint(a->t)) { errn(e, n, "int es para n\303\272meros", 0, 0); return nmal(e); } return a->t->k == K_FIX ? forzado(e, a, &TI16) : a; }
    if (dig(s, "bits")) { if (a->t->k != K_FIX) { errn(e, n, "bits es para un fix", 0, 0); return nmal(e); } if (a->op == N_NUM) return nnum(e, a->v, &TI32); return castea(e, a, &TI32); }
    if (dig(s, "de_bits")) { a = conv(e, a, &TI32); if (a->op == N_NUM) return nnum(e, a->v, &TFIX); struct nodo *c = castea(e, a, &TFIX); c->f = 1; return c; }
    if (dig(s, "alto") || dig(s, "bajo")) { if (a->t->k == K_FIX) a = a->op == N_NUM ? nnum(e, a->v, &TI32) : castea(e, a, &TI32); else a = forzado(e, a, &TU32); if (a->op == N_NUM) return nnum(e, s[0] == 'a' ? (a->v >> 16) & 0xFFFF : a->v & 0xFFFF, &TU16); if (s[0] == 'b') return estrecha(e, a, &TU16); return estrecha(e, nbin(e, 'R', forzado(e, a, &TU32), nnum(e, 16, &TI16), &TU32), &TU16); }
    if (dig(s, "sen") || dig(s, "cos")) { if (a->op != N_NUM) { errn(e, n, s, " aqu\303\255 solo trabaja con n\303\272meros fijos, para hacer tablas; en marcha, usa seno() o coseno() del motor", 0); return nmal(e); } int64_t v = a->t->k == K_FIX ? a->v : a->v * 65536; return nnum(e, seno_fix(v + (s[0] == 'c' ? 0x400000 : 0)), &TFIX); }
    if (dig(s, "raiz")) { if (a->op != N_NUM || a->v < 0) { errn(e, n, "raiz aqu\303\255 solo trabaja con n\303\272meros fijos, de 0 en adelante", 0, 0); return nmal(e); } int64_t v = a->t->k == K_FIX ? a->v : a->v * 65536; return nnum(e, raiz_((uint64_t)v << 16), &TFIX); }
    if (dig(s, "abs")) { if (!esint(a->t) && a->t->k != K_FIX) { errn(e, n, "abs es para n\303\272meros", 0, 0); return nmal(e); } if (a->op == N_NUM) return nnum(e, a->v < 0 ? -a->v : a->v, a->t); if (!consigno(a->t)) return a; struct nodo *x = nn(e, N_ABS, a->t->tam == 1 ? conv(e, a, &TI16) : a, 0); x->t = x->a->t; return x; }
    if (!(esint(a->t) || a->t->k == K_FIX) || !(esint(b->t) || b->t->k == K_FIX)) { errn(e, n, s, " es para n\303\272meros", 0); return nmal(e); }
    if (a->t->k != K_LIT || b->t->k != K_LIT) { fija_lit(e, &a, &b); if (a->t->k != b->t->k) { struct tipo *t = comun(a->t, b->t); a = conv(e, a, t); b = conv(e, b, t); } }
    int mx = s[1] == 'a'; if (a->op == N_NUM && b->op == N_NUM) return mx == (a->v > b->v) ? a : b;
    if (a->op == N_NUM) { struct nodo *z = a; a = b; b = z; }
    struct nodo *x = nn(e, mx ? N_MAX : N_MIN, a, b); x->t = a->t; return x;
}
static struct sim *campo(struct tipo *t, const char *n) { for (struct sim *c = t->st->campos; c; c = c->sig) if (c->nom == n) return c; return 0; }
static struct nodo *llamada(struct ns *e, struct nodo *n)
{
    struct nodo *a = n->a;
    if (a->op == N_NOMBRE && !ligado(e, a->s)) {
        struct tipo *t = basico(a->s); struct sim *g = global(e, a->s);
        if (t) { if (nargs(n->b) != 1) { errn(e, n, "para convertir a ", a->s, " va un solo valor"); return nmal(e); } return forzado(e, ex(e, n->b->a), t); }
        if (g && g->clase == C_FUN) return llama_f(e, g, n->b, n);
        if (g && g->clase == C_TIPO) { errn(e, n, "una estructura con valores solo se escribe en una tabla const o al declarar una variable de fuera", 0, 0); return nmal(e); }
        if (!g) { int si; struct nodo *r = de_casa(e, a->s, n->b, n, &si); if (si) { r->lin = n->lin; r->arch = n->arch; return r; } no_existe(e, n, "no conozco la funci\303\263n ", a->s); return nmal(e); }
    }
    if (a->op == N_PUNTO) {                                                      /* bala.mueve(3) es mueve(bala, 3), si mueve no es un campo */
        struct sim *g = global(e, a->s);
        if (g && g->clase == C_FUN) { struct nodo *o = ex(e, a->a), *q = decae(e, o); if (q->t->k == K_MAL) return q; struct tipo *t = q->t->k == K_PTR ? de(e, q->t) : 0; if (!t || t->k != K_STR || !campo(t, a->s)) { struct nodo *p = nn(e, N_ARG, a->a, 0); p->sig = n->b; return llama_f(e, g, p, n); } }
    }
    struct nodo *f = ex(e, a); if (f->t->k == K_MAL) return f;
    if (f->t->k != K_FUN) { errn(e, n, "eso no es una funci\303\263n", 0, 0); return nmal(e); }
    f->t->b = rtipo(e, f->t->b); struct nodo *c = nn(e, N_LLAMA, f, pasa(e, 0, f->t->par, n->b, n)); c->t = f->t->b; return c;
}
/* una expresion: la misma, con los nombres buscados, los tipos puestos y lo fijo ya calculado */
static struct nodo *ex(struct ns *e, struct nodo *n)
{
    struct nodo *r, *a, *b; uint16_t ar = e->a; uint32_t li = e->lin;
    if (!n) { if (!e->nerr) err1(e, "aqu\303\255 falta un valor"); return nmal(e); }
    if (++e->prof > ANIDA_MAX + 12) { e->prof--; errn(e, n, "demasiadas cosas unas dentro de otras: s\303\241calo a una variable", 0, 0); return nmal(e); }
    e->a = n->arch; e->lin = n->lin;
    switch (n->op) {
    case N_NUM: case N_SIM: r = n->t ? copia_n(e, n) : nmal(e); break;
    case N_CAD: {
        struct cads *c = e->cads; while (c && !(c->n == n->v && dig(c->s, n->s))) c = c->sig;
        if (!c) { c = (struct cads *)nuevo(e, sizeof *c); c->s = n->s; c->n = (uint32_t)n->v; c->id = ++e->etq; c->sig = e->cads; e->cads = c; }
        struct tx t; dzero(&t, sizeof t); tx_num(&t, c->id); r = nsim(e, "_texto", t.d, 0, 0, ptr_a(e, &TU8)); tx_libera(&t); break; }
    case N_NOMBRE: r = nombre_(e, n); break;
    case N_PUNTO:
        if (n->a->op == N_NOMBRE && !ligado(e, n->a->s)) { struct sim *s = global(e, n->a->s); if (s && s->clase == C_TIPO && s->rom) { s = global(e, n->s); if (s && s->clase == C_CONST) { r = valor_de(e, s); break; } no_existe(e, n, "no conozco ", n->s); r = nmal(e); break; } }
        a = decae(e, ex(e, n->a)); if (a->t->k == K_MAL) { r = a; break; }
        if (a->t->k != K_PTR || de(e, a->t)->k != K_STR) { errn(e, n, "eso no es una estructura: no tiene campo ", n->s, 0); r = nmal(e); break; }
        { struct tipo *t = de(e, a->t); struct sim *c = campo(t, n->s); if (!c) { struct tx q; dzero(&q, sizeof q); for (struct sim *z = t->st->campos; z && q.n < 200; z = z->sig) { if (q.n) tx_pon(&q, ", "); tx_pon(&q, z->nom); } char m[260]; dcp(m, " no tiene ese campo; tiene: ", sizeof m); uint32_t k = dl(m); dcp(m + k, q.d ? q.d : "", (uint32_t)sizeof m - k); tx_libera(&q); errn(e, n, t->st->nom, m, 0); r = nmal(e); break; }
          if (a->op == N_DIR) a = a->a; else { struct nodo *d = nn(e, N_DEREF, a, 0); d->t = t; a = d; }
          if (a->op == N_CAMPO) { r = copia_n(e, a); r->v += c->dir; } else { r = nn(e, N_CAMPO, a, 0); r->v = c->dir; } r->t = c->t; } break;
    case N_INDEX: {
        a = ex(e, n->a); b = decae(e, ex(e, n->b)); if (a->t->k == K_MAL || b->t->k == K_MAL) { r = nmal(e); break; }
        if (b->t->k == K_FIX || !esint(b->t)) { errn(e, n->b, "la posici\303\263n en una tabla es un n\303\272mero entero", b->t->k == K_FIX ? ": usa int(...)" : 0, 0); r = nmal(e); break; }
        struct tipo *t; uint64_t tam = 0;
        if (a->t->k == K_ARR) { t = a->t->b; tam = a->t->tam; if (b->op == N_NUM && a->t->n && !(a->op == N_VAR && a->sim->ext & 2) && (b->v < 0 || b->v >= a->t->n)) { struct tx q; dzero(&q, sizeof q); tx_pon(&q, "esa tabla va del 0 al "); tx_num(&q, a->t->n - 1); errn(e, n->b, q.d ? q.d : "", 0, 0); tx_libera(&q); r = nmal(e); break; } }
        else if (a->t->k == K_PTR) t = de(e, a->t); else { errn(e, n, "eso no es una tabla", 0, 0); r = nmal(e); break; }
        if (t->k == K_VOID) { errn(e, n, "ese puntero no dice a qu\303\251 apunta", 0, 0); r = nmal(e); break; }
        if (b->t->k == K_LIT) b = nnum(e, b->v, &TI32); else if (b->t->k == K_BOOL) b = conv(e, b, &TU8);
        if (b->t->tam == 4 && b->op != N_NUM && tam && tam <= 32768) b = estrecha(e, b, &TI16);
        if (b->op == N_NUM && a->t->k == K_ARR && a->op == N_CAMPO) { r = copia_n(e, a); r->v += b->v * t->tam; r->t = t; break; }
        r = nn(e, N_INDEX, a, b); r->t = t; break; }
    case N_DEREF: a = decae(e, ex(e, n->a)); if (a->t->k == K_MAL) { r = a; break; } if (a->t->k != K_PTR || de(e, a->t)->k == K_VOID) { errn(e, n, "* es para punteros", 0, 0); r = nmal(e); break; } r = nn(e, N_DEREF, a, 0); r->t = a->t->b; break;
    case N_DIR: a = ex(e, n->a); if (a->t->k == K_MAL || a->t->k == K_FUN) { r = a; break; } if (!lvalor(a)) { errn(e, n, "& es para algo que est\303\251 en la memoria", 0, 0); r = nmal(e); break; } r = a_dir(e, a); break;
    case N_BIN: a = ex(e, n->a); b = ex(e, n->b); r = opera(e, (int)n->v, a, b, n); break;
    case N_CMP: a = ex(e, n->a); b = ex(e, n->b); r = ncmp(e, (int)n->v, a, b, n); break;
    case N_NEG: case N_INV:
        a = ex(e, n->a); if (a->t->k == K_MAL) { r = a; break; } if (!esint(a->t) && (a->t->k != K_FIX || n->op == N_INV)) { errn(e, n, "eso no es un n\303\272mero", 0, 0); r = nmal(e); break; }
        if (a->op == N_NUM) { r = nnum(e, n->op == N_NEG ? -a->v : a->t->k == K_LIT || consigno(a->t) ? ~a->v : ajusta(~a->v, a->t), a->t); if (n->op == N_NEG && a->t->k != K_LIT && !cabe(r->v, a->t)) r->t = &TI32; break; }
        if (a->t->tam < 2 && n->op == N_NEG) a = conv(e, a, &TI16); else if (n->op == N_NEG && a->t->k == K_U16) a = conv(e, a, &TI32); else if (a->t->k == K_BOOL) a = conv(e, a, &TU8);
        r = nn(e, n->op, a, 0); r->t = a->t->k == K_U32 && n->op == N_NEG ? &TI32 : a->t; break;
    case N_NO: a = cond(e, ex(e, n->a)); r = a->t->k == K_MAL ? a : niega_c(e, a); break;
    case N_Y: case N_O:
        a = cond(e, ex(e, n->a)); b = cond(e, ex(e, n->b)); if (a->t->k == K_MAL || b->t->k == K_MAL) { r = nmal(e); break; }
        if (a->op == N_NUM) { r = (a->v != 0) == (n->op == N_Y) ? b : a; break; }
        if (b->op == N_NUM && (b->v != 0) == (n->op == N_Y)) { r = a; break; }
        r = nn(e, n->op, a, b); r->t = &TB; break;
    case N_COND: {
        struct nodo *c = cond(e, ex(e, n->a)); a = decae(e, ex(e, n->b)); b = decae(e, ex(e, n->c)); if (c->t->k == K_MAL || a->t->k == K_MAL || b->t->k == K_MAL) { r = nmal(e); break; }
        if (c->op == N_NUM) { r = c->v ? a : b; break; }
        if (a->t->k == K_LIT && b->t->k == K_LIT) { struct tipo *t = tlit(a->v), *u = tlit(b->v); t = t->k == u->k ? t : &TI32; a = conv(e, a, t); b = conv(e, b, t); }
        else if (esint(a->t) && esint(b->t)) { fija_lit(e, &a, &b); if (a->t->k != b->t->k) { struct tipo *t = comun(a->t, b->t); a = conv(e, a, t); b = conv(e, b, t); } }
        else if (a->t->k == K_FIX || b->t->k == K_FIX) { a = conv(e, a, &TFIX); b = conv(e, b, &TFIX); } else if (a->t->k == K_PTR && de(e, a->t)->k == K_VOID) a = conv(e, a, b->t); else b = conv(e, b, a->t);
        r = nn(e, N_COND, c, a); r->c = b; r->t = a->t; break; }
    case N_CAST: a = ex(e, n->a); { struct tipo *t = rtipo(e, n->t); if (t->k == K_PTR) de(e, t); r = forzado(e, a, t); } break;
    case N_LLAMA: r = llamada(e, n); break;
    case N_LISTA: case N_COMPR: errn(e, n, "una lista de valores solo se escribe en una tabla const o al declarar una variable de fuera", 0, 0); r = nmal(e); break;
    default: r = nmal(e);
    }
    e->a = ar; e->lin = li; e->prof--; return r;
}

/* ---------------------------------------------------------------- las ordenes */
static struct nodo **cuelga(struct nodo **z, struct nodo *n) { *z = n; while (n) { z = &n->sig; n = n->sig; } return z; }
static struct nodo *n_asigop(struct ns *e, struct nodo *a, int op, struct nodo *b) { struct nodo *n = nn(e, S_ASIGOP, a, b); n->v = op; return n; }
static struct sim *oculta(struct ns *e, struct tipo *t) { struct sim *s = local(e, "", t); return s; }
static struct nodo *quieto(struct ns *e, struct nodo *a, struct nodo ***z)      /* un sitio que se usa dos veces: sin llamadas dentro */
{
    if (!hay_llamada(a)) return a;
    struct nodo *d = a_dir(e, a); struct sim *p = oculta(e, d->t); *z = cuelga(*z, asigna(e, nvar(e, p), d)); struct nodo *r = nn(e, N_DEREF, nvar(e, p), 0); r->t = a->t; return r;
}
static int escribible(struct ns *e, struct nodo *a, const struct nodo *n)
{
    if (!lvalor(a)) { errn(e, n, "a eso no se le puede dar un valor", 0, 0); return 0; }
    struct nodo *b = a; while (b->op == N_CAMPO || (b->op == N_INDEX && b->a->t->k == K_ARR)) b = b->a;
    if (b->op == N_VAR && b->sim->rom) { errn(e, n, b->sim->nom, " es const: est\303\241 en el cartucho y no se puede cambiar", 0); return 0; }
    if (a->op == N_VAR) { a->sim->asignada = 1; } return 1;
}
static APARTE struct nodo *st_asig(struct ns *e, struct nodo *n)
{
    struct nodo *l = 0, **z = &l, *a, *b;
    if (n->op == S_DECL) {
        if (ligado(e, n->s) && ligado(e, n->s)->s && ligado(e, n->s)->s->lin) { errn(e, n, "esa variable ya est\303\241 declarada: ", n->s, 0); }
        struct tipo *t = rtipo(e, n->t); if (t->k == K_VOID || (t->k == K_ARR && !t->n)) { errn(e, n, "ese tipo no vale para una variable", 0, 0); t = &TMAL; }
        if (t->k == K_PTR) de(e, t);
        struct nodo *v = n->a ? ex(e, n->a) : 0; struct sim *s = local(e, n->s, t); liga(e, n->s, s, 0);
        if (!v) return 0;
        if (t->k == K_ARR) { errn(e, n, "los valores de una tabla de dentro de una funci\303\263n se ponen uno a uno (o hazla const, fuera)", 0, 0); return 0; }
        s->asignada = 1; return asigna(e, nvar(e, s), t->k == K_STR ? v : conv(e, v, t));
    }
    if (n->a->op == N_NOMBRE && !ligado(e, n->a->s) && !global(e, n->a->s)) {
        if (n->op == S_ASIGOP) { no_existe(e, n, "no conozco ", n->a->s); return 0; }
        b = decae(e, ex(e, n->b)); if (b->t->k == K_VOID) { errn(e, n, "esa funci\303\263n no devuelve nada", 0, 0); return 0; }
        struct sim *s = local(e, n->a->s, tvar(e, b)); if (b->t->k == K_MAL) s->t = &TMAL; liga(e, n->a->s, s, 0); s->asignada = 1; return asigna(e, nvar(e, s), conv(e, b, s->t));
    }
    { struct lig *q = n->a->op == N_NOMBRE ? ligado(e, n->a->s) : 0; int u = q && q->s ? q->s->usado : -1; a = ex(e, n->a); if (u >= 0 && n->op == S_ASIG) q->s->usado = (uint8_t)u; }
    b = ex(e, n->b); if (a->t->k == K_MAL || b->t->k == K_MAL) return 0;
    if (!escribible(e, a, n)) return 0;
    if (n->op == S_ASIG) {
        if (a->t->k == K_ARR) { errn(e, n, "una tabla entera no se copia con =: usa copia() del motor o un for", 0, 0); return 0; }
        if (a->t->k == K_STR) { if (b->t->k == K_PTR && igual(e, de(e, b->t), a->t)) { struct nodo *d = nn(e, N_DEREF, b, 0); d->t = a->t; b = d; } if (!igual(e, a->t, b->t)) { err_tipo(e, n, b->t, a->t, 0); return 0; } }
        else { b = conv(e, b, a->t); if (b->t->k == K_VOID) { errn(e, n, "esa funci\303\263n no devuelve nada", 0, 0); return 0; } }
        struct nodo *r = asigna(e, a, b); r->lin = n->lin; r->arch = n->arch; return r;
    }
    int op = (int)n->v; a = quieto(e, a, &z);
    struct nodo *r; int suma = op == '+' || op == '-';
    if (a->t->k == K_PTR && suma && esint(b->t)) { r = n_asigop(e, a, op, por_tam(e, b, de(e, a->t)->tam ? a->t->b->tam : 1)); }
    else if ((suma || ((op == '&' || op == '|' || op == '^') && entero(a->t))) && (esint(b->t) || a->t->k == K_FIX)) {
        b = conv(e, b, a->t); if (b->t->k == K_MAL) return l; if (b->op == N_NUM && b->v < 0 && suma) { b = nnum(e, -b->v, b->t); op = op == '+' ? '-' : '+'; }
        if (b->op == N_NUM && !b->v && op != '&') return l;
        r = n_asigop(e, a, op, b);
    } else { b = opera(e, op, a, b, n); if (b->t->k == K_MAL) return l; if (b->t->k == K_FIX && entero(a->t)) { errn(e, n, "el resultado tiene decimales y ah\303\255 no caben: usa int(...)", 0, 0); return l; } r = asigna(e, a, conv(e, b, a->t)); }
    r->lin = n->lin; r->arch = n->arch; cuelga(z, r); return l;
}
static struct nodo *cuenta_n(struct ns *e, int64_t veces, struct nodo *cuerpo, struct nodo *paso, const struct nodo *n)   /* repetir un numero fijo de veces */
{
    struct nodo *c = nn(e, S_CUENTA, 0, cuerpo); c->sim = oculta(e, &TI16); c->sim->usado = 2; c->c = paso; c->v = veces; c->lin = n->lin; c->arch = n->arch; return c;
}
/* tabla[i] dentro de un for i: en vez de multiplicar en cada vuelta, un puntero que avanza con el */
static int cambia_var(const struct nodo *n, const struct sim *s)                 /* ¿se le da un valor ahi dentro? */
{
    for (; n; n = n->sig) { if ((n->op == S_ASIG || n->op == S_ASIGOP) && n->a->op == N_VAR && n->a->sim == s) return 1; if ((n->op == S_PARA || n->op == S_CUENTA || n->op == N_INTEGRA) && n->sim == s) return 1; if (n->op == S_ASM) return 1; if (n->op == N_NUM || n->op == N_SIM || n->op == N_VAR) continue; if ((n->a && cambia_var(n->a, s)) || (n->b && cambia_var(n->b, s)) || (n->c && cambia_var(n->c, s)) || (n->x && cambia_var(n->x, s))) return 1; }
    return 0;
}
static int usa_var(const struct nodo *n, const struct sim *s)
{
    for (; n; n = n->sig) { if (n->op == N_VAR && n->sim == s) return 1; if (n->op == S_ASM) return 1; if (n->op == N_NUM || n->op == N_SIM || n->op == N_VAR) continue; if ((n->a && usa_var(n->a, s)) || (n->b && usa_var(n->b, s)) || (n->c && usa_var(n->c, s)) || (n->x && usa_var(n->x, s))) return 1; }
    return 0;
}
static int invariante(const struct nodo *n, const struct nodo *cu, int hondo)    /* una direccion que no cambia mientras dura el bucle */
{
    if (hondo > 6) return 0;
    switch (n->op) {
    case N_NUM: case N_SIM: return 1;
    case N_VAR: return n->t->k == K_ARR || n->t->k == K_STR ? 1 : n->sim->clase == C_LOCAL && !n->sim->enmem && !cambia_var(cu, n->sim);
    case N_CAMPO: case N_DIR: return invariante(n->a, cu, hondo + 1);
    case N_CAST: return n->t->tam >= n->a->t->tam && invariante(n->a, cu, hondo + 1);
    case N_DEREF: return n->a->op == N_VAR && invariante(n->a, cu, hondo + 1);
    case N_BIN: case N_INDEX: return invariante(n->a, cu, hondo + 1) && invariante(n->b, cu, hondo + 1);
    default: return 0;
    }
}
static int iguales_n(const struct nodo *a, const struct nodo *b, int h)
{
    if (a == b) return 1;
    if (!a || !b || h > 8 || a->op != b->op || a->v != b->v || a->sim != b->sim || a->s != b->s || a->t->k != b->t->k) return 0;
    return iguales_n(a->a, b->a, h + 1) && iguales_n(a->b, b->b, h + 1);
}
struct redu { struct nodo *base; struct sim *p; uint32_t tam; };
static void reduce(struct ns *e, struct nodo *n, struct sim *i, struct nodo *cu, struct redu *R, int *nr)
{
    for (; n; n = n->sig) {
        if (n->op == N_NUM || n->op == N_SIM || n->op == N_VAR || n->op == S_ASM) continue;
        if (n->a) reduce(e, n->a, i, cu, R, nr);
        if (n->b) reduce(e, n->b, i, cu, R, nr);
        if (n->c) reduce(e, n->c, i, cu, R, nr);
        if (n->x) reduce(e, n->x, i, cu, R, nr);
        if (n->op != N_INDEX) continue;
        struct nodo *x = n->b; int64_t mas = 0; if (x->op == N_BIN && x->v == '+' && x->b->op == N_NUM && x->t->tam >= 2) { mas = x->b->v; x = x->a; }
        while (x->op == N_CAST && entero(x->a->t) && x->t->tam >= 2 && x->a->t->tam >= 2) x = x->a;
        uint32_t tam = n->t->tam; if (x->op != N_VAR || x->sim != i || mas * tam > 30000 || mas * tam < -30000 || !invariante(n->a, cu, 0)) continue;
        if (n->a->op == N_DEREF && n->a->a->op != N_VAR) continue;
        int k = 0; while (k < *nr && !(R[k].tam == tam && iguales_n(R[k].base, n->a, 0))) k++;
        if (k == *nr) { if (k >= 4) continue; R[k].base = copia_n(e, n->a); R[k].tam = tam; R[k].p = local(e, "", ptr_a(e, n->t)); R[k].p->asignada = 1; ++*nr; }
        struct nodo *q = nvar(e, R[k].p); if (mas) { struct nodo *s = nn(e, N_BIN, q, nnum(e, mas * tam, &TI32)); s->v = '+'; s->t = q->t; q = s; }
        struct tipo *tt = n->t; n->op = N_DEREF; n->a = q; n->b = 0; n->t = tt; n->f = 0; n->v = 0;
    }
}
static APARTE struct nodo *st_para(struct ns *e, struct nodo *n)
{
    struct nodo *l = 0, **z = &l; struct lig *amb = e->amb;
    if (n->f) {                                                                  /* una tabla, elemento a elemento */
        struct nodo *t = ex(e, n->a); if (t->t->k == K_MAL) { return 0; }
        if (t->t->k != K_ARR || !t->t->n || (t->op == N_VAR && t->sim->ext & 2)) { errn(e, n, "for recorre range(...) o una tabla con un tama\303\261o fijo", 0, 0); return 0; }
        if (t->t->n > 65536) { errn(e, n, "esa tabla es demasiado larga para recorrerla as\303\255", 0, 0); return 0; }
        struct tipo *el = t->t->b; int refe = el->k == K_STR || el->k == K_ARR; struct nodo *d = a_dir(e, t); if (el->k == K_ARR) d = castea(e, d, ptr_a(e, el));
        struct sim *p = local(e, refe && el->k == K_STR ? n->s : "", d->t); p->asignada = 1; z = cuelga(z, asigna(e, nvar(e, p), d));
        struct sim *i = 0; if (n->f == 2) { i = local(e, n->c->s, &TI16); i->asignada = 1; liga(e, n->c->s, i, 0); }
        struct nodo *cu = 0, **y = &cu, *paso = 0, **w = &paso;
        if (refe) { liga(e, n->s, p, 0); if (el->k == K_ARR) { errn(e, n, "para recorrer una tabla de tablas, usa for i in range(...)", 0, 0); return 0; } w = cuelga(w, n_asigop(e, nvar(e, p), '+', nnum(e, el->tam, &TI32))); }
        else { struct sim *v = local(e, n->s, el); v->asignada = 1; liga(e, n->s, v, 0); struct nodo *q = nn(e, N_DEREF, nvar(e, p), 0); q->t = el; q->f = 1; y = cuelga(y, asigna(e, nvar(e, v), q)); v->usado = 2; }
        cuelga(y, st(e, n->b));
        if (i && i->usado) { z = cuelga(z, asigna(e, nvar(e, i), nnum(e, 0, &TI16))); w = cuelga(w, n_asigop(e, nvar(e, i), '+', nnum(e, 1, &TI16))); }
        cuelga(z, cuenta_n(e, t->t->n, cu, paso, n)); e->amb = amb; return l;
    }
    struct nodo *q[3] = { 0, 0, 0 }; int k = 0; for (struct nodo *x = n->a; x && k < 3; x = x->sig) { q[k] = decae(e, ex(e, x->a)); if (q[k]->t->k == K_MAL) return 0; if (!esint(q[k]->t)) { errn(e, n, "range lleva n\303\272meros enteros", 0, 0); return 0; } k++; }
    if (!k) return 0;
    struct nodo *de_ = k > 1 ? q[0] : nnum(e, 0, &TLIT), *a = k > 1 ? q[1] : q[0], *pa = k > 2 ? q[2] : nnum(e, 1, &TLIT);
    if (pa->op != N_NUM || !pa->v) { errn(e, n, "el paso de range tiene que ser un n\303\272mero fijo que no sea 0", 0, 0); return 0; }
    struct tipo *t; { struct nodo *x = de_, *y = a; if (x->t->k == K_LIT && y->t->k == K_LIT) { t = tlit(x->v); if (tlit(y->v)->k != t->k) t = &TI32; } else { fija_lit(e, &x, &y); t = x->t->k == y->t->k && x->t->tam >= 2 ? x->t : comun(x->t, y->t); if (x->op == N_NUM && x->v >= 0 && y->t->k == K_U16) t = &TU16; } }
    int64_t veces = -1; if (de_->op == N_NUM && a->op == N_NUM) { int64_t p = pa->v; veces = p > 0 ? (a->v > de_->v ? (a->v - de_->v + p - 1) / p : 0) : (a->v < de_->v ? (de_->v - a->v - p - 1) / -p : 0); if (!veces) return 0; }
    struct sim *i = local(e, n->s, t); i->asignada = 1; liga(e, n->s, i, 0); a = conv(e, a, t); de_ = conv(e, de_, t);
    if (!cte(a)) { struct sim *h = oculta(e, t); z = cuelga(z, asigna(e, nvar(e, h), a)); a = nvar(e, h); }
    i->asignada = 0; struct nodo *cu = st(e, n->b);
    if (veces > 0 && veces <= 65536 && !i->usado) { cuelga(z, cuenta_n(e, veces, cu, 0, n)); e->amb = amb; return l; }
    struct redu R[4]; int nr = 0; struct nodo *paso = 0, **y = &paso; if (!i->asignada && !i->enmem) reduce(e, cu, i, cu, R, &nr);
    for (int k = 0; k < nr; k++) {                                              /* cada puntero, al elemento por el que se empieza */
        struct nodo *x = nn(e, N_INDEX, R[k].base, de_->op == N_NUM ? nnum(e, de_->v, &TI32) : de_), *d = nn(e, N_DIR, x, 0); x->t = R[k].p->t->b; d->t = R[k].p->t;
        z = cuelga(z, asigna(e, nvar(e, R[k].p), d)); int64_t s = pa->v * R[k].tam; y = cuelga(y, n_asigop(e, nvar(e, R[k].p), s < 0 ? '-' : '+', nnum(e, s < 0 ? -s : s, &TI32)));
    }
    if (nr && veces > 0 && veces <= 65536 && !i->asignada && !usa_var(cu, i)) { cuelga(z, cuenta_n(e, veces, cu, paso, n)); e->amb = amb; return l; }
    z = cuelga(z, asigna(e, nvar(e, i), de_));
    struct nodo *r = nn(e, S_PARA, nvar(e, i), a); r->sim = i; r->c = cu; r->v = pa->v; r->x = paso; r->f = veces > 0 ? 1 : 0; r->lin = n->lin; r->arch = n->arch; i->usado = 3;
    cuelga(z, r); e->amb = amb; i->asignada = 1; return l;
}
static APARTE struct nodo *st_caso(struct ns *e, struct nodo *n)
{
    struct nodo *l = 0, **z = &l, *v = decae(e, ex(e, n->a)); if (v->t->k == K_MAL) return 0;
    if (!esint(v->t)) { errn(e, n, "match es para n\303\272meros enteros", 0, 0); return 0; }
    struct sim *s = oculta(e, v->t->tam < 2 ? v->t : tvar(e, v)); z = cuelga(z, asigna(e, nvar(e, s), conv(e, v, s->t)));
    struct nodo *resto = 0; int hay = 0;
    for (struct nodo *c = n->b; c; c = c->sig) {
        if (c->f) { if (c->sig) errn(e, c, "case _ va el \303\272ltimo", 0, 0); resto = st(e, c->b); break; }
        struct nodo *o = 0; for (struct nodo *x = c->a; x; x = x->sig) { struct nodo *w = ex(e, x); if (!cte(w)) { if (w->t->k != K_MAL) errn(e, x, "en un case van n\303\272meros fijos", 0, 0); continue; } w = ncmp(e, 'e', nvar(e, s), w, x); if (o) { struct nodo *y = nn(e, N_O, o, w); y->t = &TB; o = y; } else o = w; }
        struct lig *amb = e->amb; struct nodo *b = st(e, c->b); (void)amb; if (!o) continue;
        struct nodo *i = nn(e, S_SI, o, b); i->lin = c->lin; i->arch = c->arch; z = cuelga(z, i); z = &i->c; hay = 1;
    }
    *z = resto; (void)hay; return l;
}
static struct nodo *st(struct ns *e, struct nodo *l)                             /* una lista de ordenes */
{
    struct nodo *r = 0, **z = &r;
    if (++e->bloque > BLOQUE_MAX * 2) { errn(e, l, "demasiados bloques unos dentro de otros", 0, 0); e->bloque--; return 0; }
    for (struct nodo *n = l; n && !e->memoria; n = n->sig) {
        struct nodo *m = 0; e->a = n->arch; e->lin = n->lin; e->prof = 0;
        switch (n->op) {
        case S_NADA: break;
        case S_EXPR: { struct nodo *x = ex(e, n->a); if (x->t->k == K_MAL) break; if (x->op != N_LLAMA && x->op != N_INTEGRA) { if (!cte(x) || x->op != N_NUM) errn(e, n, "esta l\303\255nea calcula algo y no lo guarda en ning\303\272n sitio", 0, 0); break; } m = nn(e, S_EXPR, x, 0); break; }
        case S_ASIG: case S_ASIGOP: case S_DECL: m = st_asig(e, n); break;
        case S_SI: { struct nodo *c = cond(e, ex(e, n->a)); if (c->op == N_NUM && c->t->k != K_MAL) { m = st(e, c->v ? n->b : n->c); break; } m = nn(e, S_SI, c, st(e, n->b)); m->lin = n->lin; m->arch = n->arch; /* SOMA_1426_NEOGEO_PASOS: la linea del if, no la ultima de su bloque (al ir paso a paso se veia) */ m->c = st(e, n->c); if (c->t->k == K_MAL) m = 0; break; }
        case S_MIENTRAS: { struct nodo *c = cond(e, ex(e, n->a)); if (c->t->k == K_MAL) { st(e, n->b); break; } if (c->op == N_NUM && !c->v) break; m = nn(e, S_MIENTRAS, c, 0); e->retorna++; m->b = st(e, n->b); e->retorna--; break; }
        case S_PARA: e->retorna++; m = st_para(e, n); e->retorna--; break;
        case S_CASO: m = st_caso(e, n); break;
        case S_ROMPE: case S_SIGUE: if (!e->retorna) { errn(e, n, n->op == S_ROMPE ? "break" : "continue", " va dentro de un for o un while", 0); break; } m = nn(e, n->op, 0, 0); break;
        case S_RET: {
            struct nodo *v = n->a ? ex(e, n->a) : 0;
            if (v && v->t->k == K_MAL) break;
            if (e->ret->k == K_VOID) { if (v) { errn(e, n, "esta funci\303\263n no devuelve nada: ponle -> y el tipo", 0, 0); break; } }
            else if (!v) { errn(e, n, "aqu\303\255 falta el valor que devuelve la funci\303\263n", 0, 0); break; } else v = conv(e, v, e->ret);
            if (e->retv && v) { m = asigna(e, nvar(e, e->retv), v); m->sig = nn(e, S_RET, 0, 0); m->sig->v = e->integrando; m->sig->f = 1; } else { m = nn(e, S_RET, v, 0); m->f = e->integrando ? 1 : 0; m->v = e->integrando; }
            break; }
        case S_ASM: m = copia_n(e, n); m->b = 0; { struct lig *q = 0, **w = &q; for (struct lig *x = e->amb; x; x = x->sig) { struct lig *y = (struct lig *)nuevo(e, sizeof *y); *y = *x; y->sig = 0; *w = y; w = &y->sig; } m->d = (struct nodo *)(void *)q; }
            for (struct lig *x = (struct lig *)(void *)m->d; x; x = x->sig) if (x->s) { const char *p = n->s; uint32_t k = dl(x->nom); int es = 0; for (; *p; p++) if (*p == '{') { uint32_t j = 0; while (j < k && p[1 + j] == x->nom[j]) j++; if (j == k && k && p[1 + k] == '}') es = 1; } if (es) { x->s->usado = 3; x->s->asignada = 1; } else x->s = 0; }
            for (const char *p = n->s; *p; ) { if (letra((uint8_t)*p)) { const char *q = p; while (letra((uint8_t)*p) || cifra(*p)) p++; struct sim *g = p - q < 60 ? global(e, unico(e, q, (uint32_t)(p - q))) : 0; if (g) { if (g->clase == C_VAR) mira_var(e, g); if (!g->usado) g->usado = 1; } } else p++; }
            break;
        default: break;
        }
        z = cuelga(z, m);
    }
    e->bloque--; return r;
}
/* @inline: el cuerpo de la funcion, metido donde se la llama. Los argumentos que no cambian y ya son un numero o una variable van tal cual */
static int se_asigna(const struct nodo *l, const char *nom)
{
    for (; l; l = l->sig) { if ((l->op == S_ASIG || l->op == S_ASIGOP) && l->a->op == N_NOMBRE && l->a->s == nom) return 1; if ((l->op == S_PARA && l->s == nom) || (l->op == S_DECL && l->s == nom) || (l->op == N_DIR && l->a->op == N_NOMBRE && l->a->s == nom)) return 1; if (l->op == S_ASM) return 1; if ((l->a && se_asigna(l->a, nom)) || (l->b && se_asigna(l->b, nom)) || (l->c && se_asigna(l->c, nom))) return 1; }
    return 0;
}
static struct nodo *integra(struct ns *e, struct sim *f, struct nodo *args_, const struct nodo *n)
{
    if (e->fun == 0) { errn(e, n, f->nom, " no se puede usar aqu\303\255: no es un valor fijo", 0); return nmal(e); }
    static int hondo; if (++hondo > INTEGRA_MAX) { hondo--; errn(e, n, f->nom, ": demasiadas @inline unas dentro de otras (\302\277se llama a s\303\255 misma?)", 0); return nmal(e); }
    struct nodo *l = 0, **z = &l, *as = pasa(e, f, 0, args_, n); int mal = nargs(as) != nargs((struct nodo *)0) && 0; (void)mal;
    struct lig *amb = e->amb, *mio = 0; struct sim *rv = e->retv; struct tipo *rt = e->ret; int ri = e->integrando, rr = e->retorna, bl = e->bloque; uint16_t ar = e->a; uint32_t li = e->lin; int pr = e->prof;
    for (struct nodo *a = as; a; a = a->sig) {
        struct lig *q = (struct lig *)nuevo(e, sizeof *q); q->nom = a->sim->nom; q->sig = mio;
        if (cte(a->a) && !se_asigna(f->cuerpo, a->sim->nom)) q->cte = a->a;
        else if (a->a->op == N_VAR && a->a->sim->clase == C_LOCAL && !a->a->sim->enmem && !se_asigna(f->cuerpo, a->sim->nom) && a->a->t->k == a->t->k) q->s = a->a->sim;   /* una variable de dentro: la funcion no la puede cambiar */
        else { struct sim *p = local(e, a->sim->nom, a->t); p->asignada = 1; q->s = p; z = cuelga(z, asigna(e, nvar(e, p), a->a)); }
        mio = q;
    }
    e->a = f->arch; e->amb = mio; e->ret = f->t; e->retv = 0; e->integrando = (int)++e->etq; e->retorna = 0; if (f->t->k != K_VOID) { e->retv = oculta(e, f->t); e->retv->asignada = 1; }
    struct nodo *r = nn(e, N_INTEGRA, 0, 0); r->t = f->t; r->sim = e->retv; r->v = e->integrando; if (r->sim) r->sim->usado = 2;
    cuelga(z, st(e, f->cuerpo)); r->a = l;
    e->amb = amb; e->retv = rv; e->ret = rt; e->integrando = ri; e->retorna = rr; e->bloque = bl; e->a = ar; e->lin = li; e->prof = pr; hondo--;
    r->lin = n->lin; r->arch = n->arch; return r;
}
