/* SOMA_1314_INSTRUCCIONES: cada funcion de JavaScript se traduce, la primera vez que se la llama, a una lista de instrucciones de tamano fijo que ejecuta web_js_bc_maq.inc.
 * Se incluye en web_js_run.c.
 *
 * Es una maquina de registros. Cada llamada tiene un trozo de una pila de valores: los parametros (que ya estan ahi: los dejo quien llama), las variables que no usa ninguna funcion
 * de dentro y los temporales. Las variables que si usa alguna funcion de dentro siguen viviendo en un ambito (struct scope), como en el interprete de arbol, y se escriben y leen ahi.
 * Cuales son se sabe mirando el texto de las funciones de dentro (que suelen estar aun sin analizar): si el nombre sale en el, va al ambito.
 *
 * Lo que el traductor no sabe hacer lo deja al interprete de arbol de dos maneras: una expresion suelta (super, una clase, una plantilla con etiqueta) se ejecuta con eval() en su
 * sitio, con todos los nombres que use en el ambito; una funcion entera (generadores, async, with, eval directo) no se traduce. La decision es de la funcion, no de la llamada:
 * el codigo de dentro recuerda en que ambito esta cada variable, y eso no puede cambiar de una llamada a otra. */

#define BC_NO ((struct bcfn *)(uintptr_t)1)         /* esta funcion va por el arbol */
struct bci { uint16_t op, a, b, c; };
#define BC_D(i) ((int32_t)((uint32_t)(i)->b | (uint32_t)(i)->c << 16))
struct bcprop { jstr *key; struct jic ic; };        /* una propiedad que se lee o se escribe, y donde estaba la ultima vez */
struct bcvar { jstr *name; int32_t h; uint32_t i, gn; };   /* una variable de fuera: h ambitos por encima del de la funcion, en el sitio i; h = -1: global, en el sitio i del objeto global con gn variables let/const */
struct bcblq { uint32_t n, cap; uint8_t pila; struct jvar v[]; };     /* lo que declara un bloque y usa alguna funcion de dentro */
struct bcexc { uint32_t de, a, sal; uint16_t rsc, rx; uint8_t cat; };             /* de la instruccion de a la a: si falla algo se sigue en sal, con el fallo en rx y el ambito que se guardo en rsc */
struct bclin { uint32_t pc; int32_t line; };
struct bcnom { uint32_t pc, n; const char *p; };                         /* SOMA_1326: donde esta escrito lo que se llama, para decirlo si no es una funcion: guardar su arbol sujetaba medio programa */
struct bclit { uint32_t n; struct jforma *fo; uint8_t met; struct { jstr *k; uint8_t met; } p[]; };        /* { a: 1, b: f }: sus claves y la forma que sale */
struct bctab { int32_t min; uint32_t n; int32_t def; int32_t sal[]; };                    /* switch de enteros seguidos */
struct bcfn {
    struct bci *code; jv *k; struct bcprop *ic; struct bcvar *vc; void **nod; struct bcexc *ex; struct bclin *lin; struct bcnom *nom; struct bcblq *fsc;
    uint32_t ncode, nk, nic, nvc, nnod, nex, nlin, nnom, nregs; uint16_t nprm, nvar;
    uint8_t con_sc, sc_pila, usa_this, guarda, strict, arrow, deriv, resto; uint16_t rthis; struct jn *fn; struct jfi *fi;
};

#define BC_BIN(X) X(ADD) X(SUB) X(MUL) X(DIV) X(MOD) X(BAND) X(BOR) X(BXOR) X(SHL) X(SHR) X(USHR) X(EXP) X(LT) X(GT) X(LE) X(GE) X(EQ) X(NE) X(SEQ) X(SNE)
#define BC_CMP(X) X(LT) X(GT) X(LE) X(GE) X(EQ) X(SEQ)
#define BC_OPS(X) X(NOP) X(MOVE) X(LDK) X(LDU) X(LDNULL) X(LDT) X(LDF) X(LDH) X(VACIO) X(TDZ) X(CONSTX) X(LDSC) X(STSC) X(INISC) X(LDFV) X(LDFVT) X(STFV) \
    X(INST) X(IN) X(NEG) X(NUM) X(NUME) X(NOT) X(BNOT) X(TYPEOF) X(INC) X(DEC) X(JMP) X(JT) X(JF) X(JNUL) X(JNNUL) X(JUND) X(JNUND) \
    X(GETP) X(GETM) X(LDFVP) X(LDFVM) X(SETP) X(GETI) X(SETI) X(LEN) X(DELP) X(DELI) X(CALL) X(CALL0) X(CALLV) X(NEW) X(NEWV) X(RET) X(RETU) X(THROW) X(CLOS) X(CALLEE) X(OBJL) X(OBJN) X(ODEF) X(ARR) X(ARRMAS) X(ARRV) \
    X(TOSTR) X(CATN) X(REGEX) X(CLASS) X(EVAL) X(BIND) X(THISA) X(THISD) X(ARGSO) X(ARGSY) X(ARGC) X(ARGI) X(NEWT) X(RESTO) X(TRYSC) X(PUSHS) X(POPS) X(COPYS) X(FIN) X(AWAIT) X(YIELD) \
    X(ITER) X(ITNX) X(ITCL) X(ITCX) X(ITAW) X(SWT) X(ARRP) X(ARRSL) X(ORESTO) X(PATN) X(OBJCO)
enum {
#define X(n) O_##n,
    BC_OPS(X)
#undef X
#define X(n) O_##n##_RR, O_##n##_RK,
    BC_BIN(X)
#undef X
#define X(n) O_JT_##n##_RR, O_JT_##n##_RK, O_JF_##n##_RR, O_JF_##n##_RK,
    BC_CMP(X)
#undef X
    O_CUANTAS };

/* ------------------------------ el traductor ------------------------------ */
#define BC_SUYO 4                                                       /* kind: el nombre de una expresion de funcion, que no se puede cambiar */
struct bcv { jstr *name; uint8_t kind, amb, ini; uint16_t r; };       /* amb: en el ambito (r: su sitio); si no, r es su registro. ini: ya se sabe que tiene valor */
struct bcs { struct bcs *up; struct bcv *v; int n, cap; uint8_t mat, sw; uint32_t vacio; uint32_t *ix, icap; };     /* mat: al ejecutar hay un ambito de verdad; sw: el de un switch */
struct bcet { int pos; int lista; };                                  /* una etiqueta: donde esta (-1: aun no) y las que saltan a ella (por orden, enlazadas en ps) */
enum { BD_BUCLE = 1, BD_SWITCH, BD_ETIQ, BD_AMB, BD_FOROF, BD_FIN };
struct bcd { struct bcd *up; int t; jstr *etq; struct bcet *sal, *sig; int r; struct bcfin *f; struct bcd *queda; };      /* queda: con continue, hasta aqui no se deshace */
           /* lo que hay que deshacer al salir con break, continue o return */
struct bcfin { struct bcet ini; int rk, n; struct { int t; jstr *etq; } s[24]; };                     /* un finally: por donde se ha salido de su try */
struct bcc {
    struct jrt *rt; struct jn *fn; struct jfi *fi; struct bcfn *o; struct bcs *sc; struct bcd *d; struct scope *env;
    int nreg, maxreg, mal, largo, nmira, nvarr; int ccode, ck, cic, cvc, cnod, cex, clin, cnom; struct jn **nj; int nnj, cnj; struct { int pc, sig; } *ps; int nps, cps;
    uint32_t *vi, vih; jstr **nm; uint8_t *nmc; uint32_t nmh; int nnm; int hay_this, hay_amb, todo, sigue; int linea; uint8_t casa, thisdin;
};
#define BC_MAL(c) do { (c)->mal = 1; } while (0)
static void *bc_mas(struct bcc *c, void *v, int n, int *cap, uint32_t tam, int at)
{
    if (n < *cap) return v;
    int nc = *cap ? *cap * 2 : 16; void *q = at ? js_alloc_atomic(c->rt, (uint32_t)nc * tam) : js_alloc(c->rt, (uint32_t)nc * tam); if (n) memcpy(q, v, (size_t)n * tam);
    *cap = nc; return q;
}
static int bc_pon(struct bcc *c, int op, int a, int b, int d)
{
    struct bcfn *o = c->o; if (a > 65535 || b > 65535 || d > 65535 || a < 0 || b < 0 || d < 0) { BC_MAL(c); a = b = d = 0; }
    if (c->linea && (!o->nlin || o->lin[o->nlin - 1].line != c->linea)) { o->lin = (struct bclin *)bc_mas(c, o->lin, (int)o->nlin, &c->clin, sizeof *o->lin, 1); o->lin[o->nlin].pc = o->ncode; o->lin[o->nlin++].line = c->linea; }
    o->code = (struct bci *)bc_mas(c, o->code, (int)o->ncode, &c->ccode, sizeof *o->code, 1);
    struct bci *i = &o->code[o->ncode]; i->op = (uint16_t)op; i->a = (uint16_t)a; i->b = (uint16_t)b; i->c = (uint16_t)d; return (int)o->ncode++;
}
static int bc_pon32(struct bcc *c, int op, int a, uint32_t d) { return bc_pon(c, op, a, (int)(d & 0xFFFF), (int)(d >> 16)); }
static uint32_t bc_k(struct bcc *c, jv v)
{
    struct bcfn *o = c->o; for (uint32_t i = o->nk > 48 ? o->nk - 48 : 0; i < o->nk; i++) if (o->k[i].t == v.t && o->k[i].u.n == v.u.n) return i;
    o->k = (jv *)bc_mas(c, o->k, (int)o->nk, &c->ck, sizeof *o->k, 0); o->k[o->nk] = v; return o->nk++;
}
static int bc_ic(struct bcc *c, jstr *k)
{
    struct bcfn *o = c->o; o->ic = (struct bcprop *)bc_mas(c, o->ic, (int)o->nic, &c->cic, sizeof *o->ic, 0); struct bcprop *p = &o->ic[o->nic]; p->key = k; p->ic.p = 0; p->ic.num = (uint64_t)IC_NO | (uint64_t)IC_NO << 32; return (int)o->nic++;
}
static int bc_nod(struct bcc *c, void *n) { struct bcfn *o = c->o; o->nod = (void **)bc_mas(c, o->nod, (int)o->nnod, &c->cnod, sizeof *o->nod, 0); o->nod[o->nnod] = n; return (int)o->nnod++; }
static int bc_nj(struct bcc *c, struct jn *n) { c->nj = (struct jn **)bc_mas(c, c->nj, c->nnj, &c->cnj, sizeof *c->nj, 0); c->nj[c->nnj++] = n; return bc_nod(c, n); }      /* SOMA_1326: un nodo del programa (y no una tabla): al acabar se le quita el que lo sigue */
static void bc_nom(struct bcc *c, struct jn *n) { struct bcfn *o = c->o; const char *de = (const char *)n->p, *a = (const char *)n->d; if (!de || a <= de || a - de > 400) return; o->nom = (struct bcnom *)bc_mas(c, o->nom, (int)o->nnom, &c->cnom, sizeof *o->nom, 0); o->nom[o->nnom].pc = o->ncode; o->nom[o->nnom].p = de; o->nom[o->nnom++].n = (uint32_t)(a - de); }
static int bc_reg(struct bcc *c, int n) { int r = c->nreg; c->nreg += n; if (c->nreg > c->maxreg) c->maxreg = c->nreg; if (c->nreg > 60000) { BC_MAL(c); c->nreg = 0; r = 0; } return r; }
#define BC_ET { -1, -1 }
static int bc_corto(int op) { return op >= O_JT_LT_RR; }               /* salta con 16 bits (en c) */
static void bc_parchea(struct bcc *c, int pc, int a)
{
    int32_t d = a - (pc + 1); struct bci *i = &c->o->code[pc];
    if (bc_corto(i->op)) { if (d > 32767 || d < -32768) c->largo = 2; i->c = (uint16_t)(int16_t)d; } else { i->b = (uint16_t)((uint32_t)d & 0xFFFF); i->c = (uint16_t)((uint32_t)d >> 16); }
}
static void bc_salta(struct bcc *c, int pc, struct bcet *e)            /* la instruccion pc salta a e */
{
    if (e->pos >= 0) { bc_parchea(c, pc, e->pos); return; }
    c->ps = bc_mas(c, c->ps, c->nps, &c->cps, sizeof *c->ps, 1); c->ps[c->nps].pc = pc; c->ps[c->nps].sig = e->lista; e->lista = c->nps++;
}
static void bc_aqui(struct bcc *c, struct bcet *e) { e->pos = (int)c->o->ncode; for (int i = e->lista; i >= 0; i = c->ps[i].sig) bc_parchea(c, c->ps[i].pc, e->pos); e->lista = -1; }
static void bc_ve(struct bcc *c, struct bcet *e) { bc_salta(c, bc_pon(c, O_JMP, 0, 0, 0), e); }

/* ---- que nombres usan las funciones de dentro */
static void nm_mete(struct bcc *c, jstr *k)
{
    if (!k) return;
    if ((uint32_t)(c->nnm + 1) * 2 > c->nmh) {
        uint32_t nh = c->nmh ? c->nmh * 2 : 64; jstr **q = (jstr **)js_alloc(c->rt, nh * (uint32_t)sizeof *q); uint8_t *f = (uint8_t *)js_alloc_atomic(c->rt, nh); memset(f, 0, nh);
        for (uint32_t i = 0; i < c->nmh; i++) if (c->nm[i]) { uint32_t h = js_str_hash(c->nm[i]) & (nh - 1); while (q[h]) h = (h + 1) & (nh - 1); q[h] = c->nm[i]; f[h] = c->nmc[i]; }
        c->nm = q; c->nmc = f; c->nmh = nh;
    }
    uint32_t h = js_str_hash(k) & (c->nmh - 1); while (c->nm[h]) { if (c->nm[h] == k) return; h = (h + 1) & (c->nmh - 1); }
    c->nm[h] = k; c->nnm++;
}
static int nm_sitio(struct bcc *c, const char *s, uint32_t n, uint32_t hh) { if (!c->nmh) return -1; uint32_t h = hh & (c->nmh - 1); while (c->nm[h]) { jstr *k = c->nm[h]; if (js_str_hash(k) == hh && k->len == n && !memcmp(k->d, s, n)) return (int)h; h = (h + 1) & (c->nmh - 1); } return -1; }
static void nm_capta(struct bcc *c, jstr *k) { int i = k ? nm_sitio(c, k->d, k->len, js_str_hash(k)) : -1; if (i >= 0) { c->nmc[i] |= 1; c->hay_amb = 1; } }
static int nm_captado(struct bcc *c, jstr *k) { if (c->todo) return 1; int i = nm_sitio(c, k->d, k->len, js_str_hash(k)); return i >= 0 && (c->nmc[i] & 1); }
static uint8_t bc_letra[256];
/* los nombres que salen en un texto (el de una funcion o una clase de dentro). flecha: comparte this, arguments, super y new.target con la de fuera */
static void nm_texto(struct bcc *c, const char *s, uint32_t n, int flecha)
{
    const char *e = s + n; if (!bc_letra['a']) for (int i = 0; i < 256; i++) bc_letra[i] = wu_isalpha(i) || i == '_' || i == '$' || i >= 128 ? 1 : wu_isdigit(i) ? 2 : i == '\\' ? 3 : 0;
    uint32_t v = 0;
    while (s < e) {
        uint8_t q = bc_letra[(uint8_t)*s]; if (!q) { s++; continue; }
        if (q == 2) { while (s < e && bc_letra[(uint8_t)*s]) s++; continue; }
        const char *a = s; int raro = 0; while (s < e && bc_letra[(uint8_t)*s]) raro |= bc_letra[(uint8_t)*s++] == 3;
        if ((++v & 0x3FFF) == 0) wu_tick();
        uint32_t l = (uint32_t)(s - a);
        if (raro) { if (a[0] == '\\' && l <= 2) continue; c->todo = c->hay_amb = 1; continue; }        /* un nombre con \u: a lo seguro */
        if (a > e - n && a[-1] == '.' && !(a - 2 >= e - n && a[-2] == '.')) continue;                  /* o.nombre (y no ...nombre) */
        if (flecha && ((l == 4 && !memcmp(a, "this", 4)) || (l == 5 && !memcmp(a, "super", 5)) || (l == 3 && !memcmp(a, "new", 3)))) c->hay_this = 1;
        if (flecha && l == 9 && !memcmp(a, "arguments", 9)) { nm_mete(c, c->rt->s_arguments); nm_capta(c, c->rt->s_arguments); c->hay_this = 1; }
        if (l == 4 && !memcmp(a, "eval", 4)) c->todo = c->hay_amb = c->hay_this = 1;
        if (l == 8 && !memcmp(a, "function", 8)) { while (s < e && (*s == ' ' || *s == '*')) s++; if (s < e && bc_letra[(uint8_t)*s] == 1) while (s < e && bc_letra[(uint8_t)*s] && *s != '\\') s++; continue; }      /* su nombre: ahi se declara, no se usa */
        int i = nm_sitio(c, a, l, hash_bytes(a, l)); if (i >= 0 && !(c->nmc[i] & 2)) { c->nmc[i] = 1; c->hay_amb = 1; }
    }
}
/* primera pasada: los nombres que se declaran dentro. Segunda (f = 1): las funciones de dentro y lo que se queda para el arbol */
static void bc_nombres_pat(struct bcc *c, struct jn *p)
{
    if (!p) return;
    switch (p->t) {
    case N_IDENT: nm_mete(c, p->str); break;
    case N_ASSIGN: case N_SPREAD: bc_nombres_pat(c, p->a); break;
    case N_ARRAY: for (p = p->a; p; p = p->next) bc_nombres_pat(c, p); break;
    case N_OBJECT: for (p = p->a; p; p = p->next) bc_nombres_pat(c, p->t == N_PROP ? p->b : p); break;
    default: break;
    }
}
/* una expresion que hara el interprete de arbol: todo lo que nombre, en el ambito */
static void bc_arbol(struct bcc *c, struct jn *n);
static void bc_arbol_lista(struct bcc *c, struct jn *n) { for (; n; n = n->next) bc_arbol(c, n); }
static void bc_dentro(struct bcc *c, struct jn *n)
{
    struct jfi *fi = (struct jfi *)n->p;
    if (c->todo) { c->hay_amb = c->hay_this = 1; return; }
    if (!fi || !fi->src || !fi->srclen || (fi->casa && fi->srclen > 1500)) { c->todo = c->hay_amb = c->hay_this = 1; return; }      /* SOMA_1321: en los scripts del navegador, sin leer las funciones largas: todo en el ambito, que es donde acababa casi todo */
    /* sus parametros tapan a los de fuera que se llamen igual (en el codigo comprimido, casi todos) */
    const int f = n->t != N_CLASS && n->t != N_CLASSDECL; int np = f ? fi->nvp : 0; if (np > 64) np = 0;
    int si[64]; for (int i = 0; i < np; i++) { si[i] = nm_sitio(c, fi->vn[i]->d, fi->vn[i]->len, js_str_hash(fi->vn[i])); if (si[i] >= 0) c->nmc[si[i]] |= 2; }
    nm_texto(c, fi->src, fi->srclen, n->t == N_CLASS || n->t == N_CLASSDECL || (n->fl & NF_ARROW));
    for (int i = 0; i < np; i++) if (si[i] >= 0) c->nmc[si[i]] &= (uint8_t)~2;
    if (n->t == N_CLASS || n->t == N_CLASSDECL) c->hay_this = 1;
}
static void bc_arbol(struct bcc *c, struct jn *n)
{
    if (!n) return;
    c->hay_this = 1; js_check_stack(c->rt);
    switch (n->t) {
    case N_IDENT: nm_capta(c, n->str); return;
    case N_ARGS: nm_mete(c, c->rt->s_arguments); nm_capta(c, c->rt->s_arguments); return;
    case N_FUNC: case N_CLASS: case N_CLASSDECL: bc_dentro(c, n); return;
    case N_NUM: case N_STR: case N_REGEX: case N_THIS: case N_NULL: case N_TRUE: case N_FALSE: case N_UNDEF: case N_SUPER: case N_HOLE: case N_NEWTARGET: return;
    case N_TPL: bc_arbol_lista(c, n->b); return;
    case N_ARRAY: case N_OBJECT: bc_arbol_lista(c, n->a); return;
    case N_PROP: if (n->fl & NF_COMPUTED) bc_arbol(c, n->a); bc_arbol(c, n->b); return;
    case N_CALL: case N_NEW: bc_arbol(c, n->a); bc_arbol_lista(c, n->b); return;
    case N_TAGGED: bc_arbol(c, n->a); if (n->b) bc_arbol_lista(c, n->b->b); return;
    case N_MEMBER: bc_arbol(c, n->a); if (!(n->fl & NF_SHORT)) bc_arbol(c, n->b); return;
    case N_COND: bc_arbol(c, n->a); bc_arbol(c, n->b); bc_arbol(c, n->c); return;
    case N_SEQ: bc_arbol_lista(c, n->a); return;
    case N_UNARY: case N_UPDATE: case N_SPREAD: case N_AWAIT: case N_YIELD: bc_arbol(c, n->a); return;
    case N_BINARY: case N_LOGICAL: case N_ASSIGN: bc_arbol(c, n->a); bc_arbol(c, n->b); return;
    default: BC_MAL(c);
    }
}
static int bc_es_super(const struct jn *n) { return n->t == N_MEMBER && n->a->t == N_SUPER; }
/* lo que hace el arbol en su sitio (con O_EVAL) */
static int bc_para_arbol(const struct jn *n)
{
    switch (n->t) {
    case N_TAGGED: return 1;
    case N_MEMBER: return n->a->t == N_SUPER;
    case N_CALL: return n->a->t == N_SUPER || bc_es_super(n->a);
    case N_ASSIGN: case N_UPDATE: return bc_es_super(n->a);
    case N_UNARY: return n->op == 'd' && n->a->t == N_MEMBER && (bc_es_super(n->a) || (n->a->fl & (NF_OPT | NF_CADENA)));
    default: return 0;
    }
}
static void bc_mira(struct bcc *c, struct jn *n, int f);
static void bc_mira_lista(struct bcc *c, struct jn *n, int f) { for (; n && !c->mal; n = n->next) bc_mira(c, n, f); }
static void bc_mira(struct bcc *c, struct jn *n, int f)
{
    if (!n || c->mal) return;
    js_check_stack(c->rt); if (++c->nmira > 400000) { BC_MAL(c); return; }
    if (f && bc_para_arbol(n)) { bc_arbol(c, n); return; }
    switch (n->t) {
    case N_NUM: case N_STR: case N_REGEX: case N_IDENT: case N_NULL: case N_TRUE: case N_FALSE: case N_UNDEF: case N_SUPER: case N_HOLE: case N_EMPTY: case N_BREAK: case N_CONTINUE: return;
    case N_THIS: c->o->usa_this = 1; return;
    case N_NEWTARGET: c->hay_this = 1; return;
    case N_ARGS: if (!(c->fn->fl & NF_ARROW)) c->o->guarda = 1; return;
    case N_TPL: bc_mira_lista(c, n->b, f); return;
    case N_ARRAY: case N_OBJECT: case N_SEQ: bc_mira_lista(c, n->a, f); return;
    case N_PROP: if (n->fl & NF_COMPUTED) bc_mira(c, n->a, f); bc_mira(c, n->b, f); return;
    case N_FUNC: if (f) bc_dentro(c, n); return;
    case N_FUNCDECL: if (!f) nm_mete(c, n->str); else bc_dentro(c, n); return;
    case N_CLASSDECL: if (!f) nm_mete(c, n->str); else bc_dentro(c, n); return;
    case N_CLASS: if (f) bc_dentro(c, n); return;
    case N_UNARY: case N_UPDATE: case N_SPREAD: case N_AWAIT: case N_YIELD: bc_mira(c, n->a, f); return;
    case N_BINARY: case N_LOGICAL: case N_ASSIGN: bc_mira(c, n->a, f); bc_mira(c, n->b, f); return;
    case N_COND: case N_IF: bc_mira(c, n->a, f); bc_mira(c, n->b, f); bc_mira(c, n->c, f); if (n->t == N_IF && ((n->b && n->b->t == N_FUNCDECL) || (n->c && n->c->t == N_FUNCDECL))) BC_MAL(c); return;
    case N_CALL: case N_NEW: bc_mira(c, n->a, f); bc_mira_lista(c, n->b, f); return;
    case N_TAGGED: bc_mira(c, n->a, f); if (n->b) bc_mira_lista(c, n->b->b, f); return;
    case N_MEMBER: bc_mira(c, n->a, f); if (!(n->fl & NF_SHORT)) bc_mira(c, n->b, f); return;
    case N_VAR: for (struct jn *d = n->a; d; d = d->next) { if (!f) bc_nombres_pat(c, d->a); bc_mira(c, d->a, f); bc_mira(c, d->b, f); } return;
    case N_EXPR: case N_RETURN: case N_THROW: case N_LABEL: bc_mira(c, n->a, f); return;
    case N_BLOCK: bc_mira_lista(c, n->a, f); return;
    case N_FOR: bc_mira(c, n->a, f); bc_mira(c, n->b, f); bc_mira(c, n->c, f); bc_mira(c, n->d, f); return;
    case N_FOROF: case N_FORIN: bc_mira(c, n->a, f); bc_mira(c, n->b, f); bc_mira(c, n->c, f); return;
    case N_WHILE: case N_DO: bc_mira(c, n->a, f); bc_mira(c, n->b, f); return;
    case N_TRY: bc_mira(c, n->a, f); if (n->d) { if (!f) bc_nombres_pat(c, n->d); bc_mira(c, n->d, f); } bc_mira(c, n->b, f); bc_mira(c, n->c, f); return;
    case N_SWITCH: bc_mira(c, n->a, f); for (struct jn *k = n->b; k; k = k->next) { bc_mira(c, k->a, f); bc_mira_lista(c, k->b, f); } return;
    default: BC_MAL(c);                                                  /* with y lo que no se conozca */
    }
}

/* ---- ambitos */
/* por nombre; con muchos (el modulo principal de YouTube declara 65.000 en una funcion), con un indice */
static struct bcv *bc_en(const struct bcs *s, const jstr *name)
{
    if (!s->ix) { for (int i = 0; i < s->n; i++) if (s->v[i].name == name) return &s->v[i]; return 0; }
    for (uint32_t m = s->icap - 1, h = nm_hash((jstr *)name) & m; s->ix[h]; h = (h + 1) & m) if (s->v[s->ix[h] - 1].name == name) return &s->v[s->ix[h] - 1];
    return 0;
}
static void bc_indice(struct bcc *c, struct bcs *s)                      /* el ultimo de s->v, al indice */
{
    if (s->n <= 12) return;
    if (!s->ix || (uint32_t)s->n * 2 > s->icap) { uint32_t nc = 64; while (nc < (uint32_t)s->n * 4) nc *= 2; s->ix = (uint32_t *)js_alloc_atomic(c->rt, nc * 4); memset(s->ix, 0, nc * 4); s->icap = nc; for (int i = 0; i < s->n; i++) { uint32_t h = nm_hash(s->v[i].name) & (nc - 1); while (s->ix[h]) h = (h + 1) & (nc - 1); s->ix[h] = (uint32_t)i + 1; } return; }
    uint32_t h = nm_hash(s->v[s->n - 1].name) & (s->icap - 1); while (s->ix[h]) h = (h + 1) & (s->icap - 1); s->ix[h] = (uint32_t)s->n;
}
static struct bcv *bc_declara(struct bcc *c, struct bcs *s, jstr *name, int kind)
{
    { struct bcv *v = bc_en(s, name); if (v) { if (kind) v->kind = (uint8_t)kind; return v; } }      /* let f; { function f() {} }: tambien esta entre los var */
    s->v = (struct bcv *)bc_mas(c, s->v, s->n, &s->cap, sizeof *s->v, 0); struct bcv *v = &s->v[s->n++]; memset(v, 0, sizeof *v); v->name = name; v->kind = (uint8_t)kind; v->ini = kind == 0; bc_indice(c, s); return v;
}
static struct bcs *bc_abre(struct bcc *c) { struct bcs *s = (struct bcs *)js_alloc(c->rt, sizeof *s); s->up = c->sc; s->vacio = ~0u; c->sc = s; return s; }
/* lo declarado ya esta en s: cada cosa a su registro o a su ambito, que se crea si hace falta */
static void bc_coloca(struct bcc *c, struct bcs *s, int pila)
{
    uint32_t na = 0; for (int i = 0; i < s->n; i++) if (nm_captado(c, s->v[i].name)) na++;
    int r0 = -1, nr = 0;
    for (int i = 0; i < s->n; i++) { struct bcv *v = &s->v[i]; if (na && nm_captado(c, v->name)) { v->amb = 1; continue; } v->r = (uint16_t)bc_reg(c, 1); if (v->kind) { if (r0 < 0) r0 = v->r; nr = v->r - r0 + 1; } }
    if (na) {
        struct bcblq *b = (struct bcblq *)js_alloc(c->rt, (uint32_t)sizeof *b + na * (uint32_t)sizeof(struct jvar)); b->n = na; b->cap = na + 1; b->pila = (uint8_t)pila; uint32_t k = 0;
        for (int i = 0; i < s->n; i++) if (s->v[i].amb) { b->v[k].name = s->v[i].name; b->v[k].v = jundef(); b->v[k].kind = s->v[i].kind; if (s->v[i].kind) b->v[k].v.u.b = VAR_VACIA; s->v[i].r = (uint16_t)k++; }
        s->mat = 1; bc_pon32(c, O_PUSHS, 0, (uint32_t)bc_nod(c, b)); struct bcd *d = (struct bcd *)js_alloc(c->rt, sizeof *d); d->t = BD_AMB; d->up = c->d; c->d = d;
    }
    if (nr) s->vacio = (uint32_t)bc_pon(c, O_VACIO, r0, nr, 0);
}
static void bc_cierra(struct bcc *c)
{
    struct bcs *s = c->sc; if (s->mat) { bc_pon(c, O_POPS, 0, 0, 0); c->d = c->d->up; }
    if (s->vacio != ~0u && !s->sw && c->o->code[s->vacio].c == 0) c->o->code[s->vacio].op = O_NOP;       /* nadie ha mirado si estaban sin valor: no hace falta ponerlo */
    c->sc = s->up;
}
struct bcq { struct bcv *v; struct bcs *s; int h; };                  /* donde esta un nombre: v = 0, fuera de la funcion */
static struct bcq bc_busca(struct bcc *c, jstr *n) { struct bcq q = { 0, 0, 0 }; for (struct bcs *s = c->sc; s; s = s->up) { if ((q.v = bc_en(s, n))) { q.s = s; return q; } if (s->mat) q.h++; } return q; }
static int bc_vc(struct bcc *c, jstr *n)
{
    struct bcfn *o = c->o;
    if (o->nvc * 2 >= c->vih) { uint32_t nh = c->vih ? c->vih * 2 : 32; c->vi = (uint32_t *)js_alloc_atomic(c->rt, nh * 4); memset(c->vi, 0, nh * 4); c->vih = nh; for (uint32_t i = 0; i < o->nvc; i++) { uint32_t h = nm_hash(o->vc[i].name) & (nh - 1); while (c->vi[h]) h = (h + 1) & (nh - 1); c->vi[h] = i + 1; } }
    uint32_t h = nm_hash(n) & (c->vih - 1); for (; c->vi[h]; h = (h + 1) & (c->vih - 1)) if (o->vc[c->vi[h] - 1].name == n) return (int)c->vi[h] - 1;
    c->vi[h] = o->nvc + 1;
    o->vc = (struct bcvar *)bc_mas(c, o->vc, (int)o->nvc, &c->cvc, sizeof *o->vc, 0); struct bcvar *v = &o->vc[o->nvc]; v->name = n; v->h = 0; v->i = v->gn = 0; return (int)o->nvc++;
}
static void bc_tdz(struct bcc *c, struct bcq q) { if (q.v->ini || q.v->amb) return; if (q.s->vacio != ~0u) c->o->code[q.s->vacio].c = 1; bc_pon32(c, O_TDZ, q.v->r, bc_k(c, jstrv(q.v->name))); }

static int bc_expr(struct bcc *c, struct jn *n, int dst);
static void bc_a(struct bcc *c, struct jn *n, int dst) { int r = bc_expr(c, n, dst); if (r != dst) bc_pon(c, O_MOVE, dst, r, 0); }
static int bc_dst(struct bcc *c, int dst) { return dst >= 0 ? dst : bc_reg(c, 1); }
/* puede n cambiar la variable que esta en el registro r? */
static int bc_toca(struct bcc *c, struct jn *n, int r, int *b)
{
    if (!n || *b <= 0) return *b <= 0;
    (*b)--;
    switch (n->t) {
    case N_NUM: case N_STR: case N_REGEX: case N_IDENT: case N_NULL: case N_TRUE: case N_FALSE: case N_UNDEF: case N_THIS: case N_ARGS: case N_FUNC: case N_HOLE: case N_NEWTARGET: case N_SUPER: return 0;
    case N_ASSIGN: case N_UPDATE:
        if (n->a->t == N_IDENT) { struct bcq q = bc_busca(c, n->a->str); if (q.v && !q.v->amb && q.v->r == r) return 1; } else if (n->a->t != N_MEMBER || bc_toca(c, n->a, r, b)) return 1;
        return n->t == N_ASSIGN && bc_toca(c, n->b, r, b);
    case N_BINARY: case N_LOGICAL: return bc_toca(c, n->a, r, b) || bc_toca(c, n->b, r, b);
    case N_MEMBER: return bc_toca(c, n->a, r, b) || (!(n->fl & NF_SHORT) && bc_toca(c, n->b, r, b));
    case N_COND: return bc_toca(c, n->a, r, b) || bc_toca(c, n->b, r, b) || bc_toca(c, n->c, r, b);
    case N_UNARY: case N_SPREAD: return bc_toca(c, n->a, r, b);
    case N_CALL: case N_NEW: if (bc_toca(c, n->a, r, b)) return 1; for (struct jn *a = n->b; a; a = a->next) if (bc_toca(c, a, r, b)) return 1; return 0;
    case N_ARRAY: case N_SEQ: for (struct jn *a = n->a; a; a = a->next) if (bc_toca(c, a, r, b)) return 1; return 0;
    case N_TPL: for (struct jn *a = n->b; a; a = a->next) if (bc_toca(c, a, r, b)) return 1; return 0;
    default: return 1;
    }
}
/* n se evalua antes que otro y se usa despues: si es una variable en su registro y el otro la puede cambiar, una copia */
static int bc_antes(struct bcc *c, struct jn *n, struct jn *otro, struct jn *otro2)
{
    int r = bc_expr(c, n, -1), b = 60; if (r >= c->nvarr || r == c->o->rthis) return r;
    if (!bc_toca(c, otro, r, &b) && !(otro2 && bc_toca(c, otro2, r, &b))) return r;
    int t = bc_reg(c, 1); bc_pon(c, O_MOVE, t, r, 0); return t;
}
static const uint8_t BC_DE[] = { [B_ADD] = O_ADD_RR, [B_SUB] = O_SUB_RR, [B_MUL] = O_MUL_RR, [B_DIV] = O_DIV_RR, [B_MOD] = O_MOD_RR, [B_EXP] = O_EXP_RR, [B_EQ] = O_EQ_RR, [B_NE] = O_NE_RR, [B_SEQ] = O_SEQ_RR, [B_SNE] = O_SNE_RR, [B_LT] = O_LT_RR, [B_GT] = O_GT_RR,
    [B_LE] = O_LE_RR, [B_GE] = O_GE_RR, [B_SHL] = O_SHL_RR, [B_SHR] = O_SHR_RR, [B_USHR] = O_USHR_RR, [B_AND] = O_BAND_RR, [B_OR] = O_BOR_RR, [B_XOR] = O_BXOR_RR };
static int bc_es_k(struct jn *n, jv *k) { if (n->t == N_NUM && n->ival != 0x42) { *k = jnum(n->num); return 1; } if (n->t == N_STR) { *k = jstrv(n->str); return 1; } if (n->t == N_NULL) { *k = jnull(); return 1; } return 0; }
static void bc_binop(struct bcc *c, int op, int dst, int a, struct jn *der)      /* dst = a op der */
{
    jv k; if (op != B_INSTANCEOF && op != B_IN && bc_es_k(der, &k)) { uint32_t i = bc_k(c, k); if (i < 65536) { bc_pon(c, BC_DE[op] + 1, dst, a, (int)i); return; } }
    int b = bc_expr(c, der, -1); bc_pon(c, op == B_INSTANCEOF ? O_INST : op == B_IN ? O_IN : BC_DE[op], dst, a, b);
}
static void bc_var_lee(struct bcc *c, struct bcq q, jstr *name, int dst)       /* que no esta en un registro */
{
    if (q.v) bc_pon(c, O_LDSC, dst, q.h, q.v->r); else bc_pon32(c, O_LDFV, dst, (uint32_t)bc_vc(c, name));
}
static void bc_var_pon(struct bcc *c, jstr *name, int r)              /* name = r[r] */
{
    struct bcq q = bc_busca(c, name);
    if (!q.v) { bc_pon32(c, O_STFV, r, (uint32_t)bc_vc(c, name)); return; }
    if (q.v->kind == BC_SUYO) { if (c->o->strict) bc_pon32(c, O_CONSTX, 0, bc_k(c, jstrv(name))); return; }
    if (q.v->kind) bc_tdz(c, q);
    if (q.v->kind == 2 && !q.v->amb) { bc_pon32(c, O_CONSTX, 0, bc_k(c, jstrv(name))); return; }
    if (q.v->amb) bc_pon(c, O_STSC, r, q.h, q.v->r); else if (q.v->r != r) bc_pon(c, O_MOVE, q.v->r, r, 0);
}
/* el registro de una variable que se puede escribir ahi mismo, o -1 */
static int bc_var_reg(struct bcc *c, jstr *name) { struct bcq q = bc_busca(c, name); return q.v && !q.v->amb && q.v->kind != 2 && q.v->kind != BC_SUYO && q.v->ini ? q.v->r : -1; }
/* lo ultimo que hace esta expresion es escribir su resultado: se le puede dar directamente la variable de destino */
static int bc_de_una(struct jn *n) { switch (n->t) { case N_BINARY: case N_NUM: case N_STR: case N_IDENT: case N_NULL: case N_TRUE: case N_FALSE: case N_UNDEF: case N_FUNC: case N_CALL: case N_NEW: case N_THIS: case N_REGEX: return 1;
    case N_MEMBER: return !(n->fl & (NF_OPT | NF_CADENA)); case N_UNARY: return n->op != 'v'; default: return 0; } }
static void bc_pon_nueva(struct bcc *c, struct jn *id, int r) { struct bcq q = bc_busca(c, id->str); if (!q.v) { bc_var_pon(c, id->str, r); return; } if (q.v->amb) bc_pon(c, O_INISC, r, q.h, q.v->r); else if (q.v->r != r) bc_pon(c, O_MOVE, q.v->r, r, 0); if (!q.s->sw) q.v->ini = 1; }

/* ---- llamadas y miembros */
static int bc_con_spread(struct jn *a) { for (; a; a = a->next) if (a->t == N_SPREAD) return 1; return 0; }
static void bc_lista(struct bcc *c, struct jn *a, int dst)            /* [a, b, ...c] en dst */
{
    int r0 = c->nreg, n = 0, hecho = 0;
    for (; a; a = a->next) {
        if (a->t == N_SPREAD) { if (n || !hecho) { bc_pon(c, hecho ? O_ARRMAS : O_ARR, dst, r0, n); hecho = 1; n = 0; c->nreg = r0; } int r = bc_expr(c, a->a, -1); bc_pon(c, O_ARRV, dst, r, 0); c->nreg = r0; continue; }
        int r = bc_reg(c, 1); if (a->t == N_HOLE) bc_pon(c, O_LDH, r, 0, 0); else bc_a(c, a, r);
        c->nreg = r + 1; if (++n == 64) { bc_pon(c, hecho ? O_ARRMAS : O_ARR, dst, r0, n); hecho = 1; n = 0; c->nreg = r0; }
    }
    if (n || !hecho) bc_pon(c, hecho ? O_ARRMAS : O_ARR, dst, r0, n);
    c->nreg = r0;
}
static void bc_clave(struct bcc *c, struct jn *m, int dst, int o)     /* dst = o.nombre u o[k] */
{
    if (m->fl & NF_SHORT) { if (m->b->str == c->rt->s_length) bc_pon(c, O_LEN, dst, o, 0); else bc_pon(c, O_GETP, dst, o, bc_ic(c, m->b->str)); return; }
    int t = c->nreg, k = bc_expr(c, m->b, -1); bc_pon(c, O_GETI, dst, o, k); c->nreg = t;
}
/* a?.b.c(d): corto es a donde se va si algo es null o undefined. this_a: donde dejar el objeto (para llamar), o -1 */
static void bc_cadena(struct bcc *c, struct jn *n, int dst, int this_a, struct bcet *corto);
static int bc_arglista(struct bcc *c, struct jn *n, int base, int *v)     /* detras de la funcion y el this. *v: van en una lista */
{
    int k = 0; if ((*v = bc_con_spread(n->b))) { int r = bc_reg(c, 1); bc_lista(c, n->b, r); return 1; }
    for (struct jn *a = n->b; a; a = a->next, k++) { int r = bc_reg(c, 1); bc_a(c, a, r); c->nreg = r + 1; }
    (void)base; return k;
}
static void bc_llama(struct bcc *c, struct jn *n, int dst, int base, int sin_this)
{
    int v, k = bc_arglista(c, n, base, &v); int l = c->linea; c->linea = n->line; if (sin_this && v) bc_pon(c, O_LDU, base + 1, 0, 0);
    bc_nom(c, n); bc_pon(c, v ? O_CALLV : sin_this ? O_CALL0 : O_CALL, dst, base, k); c->linea = l;
}
static void bc_cadena(struct bcc *c, struct jn *n, int dst, int this_a, struct bcet *corto)
{
    js_check_stack(c->rt);
    if (n->t == N_CALL) {
        int r0 = c->nreg, base = bc_reg(c, 2); struct jn *f = n->a; int sin = 0;
        if (bc_para_arbol(f)) { bc_pon32(c, O_EVAL, base, (uint32_t)bc_nj(c, f)); sin = 1; }
        else if (f->t == N_MEMBER && !(f->fl & NF_PAREN && 0)) { struct bcet otro = BC_ET; int mismo = ES_CADENA(f); bc_cadena(c, f, base, base + 1, mismo ? corto : &otro); if (!mismo && otro.lista >= 0) { struct bcet y = BC_ET; bc_ve(c, &y); bc_aqui(c, &otro); bc_pon(c, O_LDU, base, 0, 0); bc_pon(c, O_LDU, base + 1, 0, 0); bc_aqui(c, &y); } }
        else { if (ES_CADENA(f)) bc_cadena(c, f, base, -1, corto); else bc_a(c, f, base); sin = 1; }
        if (n->fl & NF_OPT) bc_salta(c, bc_pon(c, O_JNUL, base, 0, 0), corto);
        bc_llama(c, n, dst, base, sin); c->nreg = r0; return;
    }
    /* miembro */
    int r0 = c->nreg, o;
    if (n->fl & NF_SHORT && !(n->fl & NF_OPT) && n->b->str != c->rt->s_length && (n->a->t == N_IDENT || (n->a->t == N_THIS && this_a == dst + 1 && !c->o->deriv && !c->thisdin))) {
        /* o.f(...) y x.a con x de fuera: las dos cosas de una vez */
        if (n->a->t == N_THIS) { bc_pon(c, O_GETM, dst, c->o->rthis, bc_ic(c, n->b->str)); return; }
        struct bcq q = bc_busca(c, n->a->str);
        if (q.v && !q.v->amb && this_a == dst + 1) { bc_tdz(c, q); bc_pon(c, O_GETM, dst, q.v->r, bc_ic(c, n->b->str)); return; }
        if (!q.v && n->a->str != c->rt->s_undefined && (this_a < 0 || this_a == dst + 1)) { int v = bc_vc(c, n->a->str); if (v < 65536) { bc_pon(c, this_a < 0 ? O_LDFVP : O_LDFVM, dst, v, bc_ic(c, n->b->str)); return; } }
    }
    if (this_a >= 0) { o = this_a; if (ES_CADENA(n->a)) bc_cadena(c, n->a, o, -1, corto); else bc_a(c, n->a, o); }
    else if (ES_CADENA(n->a)) { o = bc_reg(c, 1); bc_cadena(c, n->a, o, -1, corto); } else o = bc_antes(c, n->a, n->fl & NF_SHORT ? 0 : n->b, 0);
    if (n->fl & NF_OPT) bc_salta(c, bc_pon(c, O_JNUL, o, 0, 0), corto);
    bc_clave(c, n, dst, o); c->nreg = r0;
}
static int bc_miembro(struct bcc *c, struct jn *n, int dst)
{
    int r0 = c->nreg, t = bc_dst(c, dst), r1 = c->nreg;
    if (n->fl & (NF_OPT | NF_CADENA)) { struct bcet corto = BC_ET, fin = BC_ET; int q = dst >= 0 ? bc_reg(c, 1) : t; bc_cadena(c, n, q, -1, &corto); if (q != t) bc_pon(c, O_MOVE, t, q, 0); bc_ve(c, &fin); bc_aqui(c, &corto); bc_pon(c, O_LDU, t, 0, 0); bc_aqui(c, &fin); c->nreg = r1; return t; }
    if (n->a->t == N_ARGS && n->t == N_MEMBER && !(c->fn->fl & NF_ARROW) && !nm_captado(c, c->rt->s_arguments)) {       /* arguments.length y arguments[i], sin crear el objeto */
        if (n->fl & NF_SHORT) { if (n->b->str == c->rt->s_length) { bc_pon(c, O_ARGC, t, 0, 0); return t; } }
        else if (!c->sigue) { int k = bc_expr(c, n->b, -1); bc_pon(c, O_ARGI, t, k, 0); c->nreg = r1; return t; }
    }
    c->nreg = r0; if (dst < 0) bc_reg(c, 1);
    bc_cadena(c, n, t, -1, 0); c->nreg = r1; return t;
}

/* ---- saltar segun una condicion: se va a e si n es cierto (si = 1) o falso (si = 0); si no, se sigue */
static int bc_cmp(int op) { switch (op) { case B_LT: return O_JT_LT_RR; case B_GT: return O_JT_GT_RR; case B_LE: return O_JT_LE_RR; case B_GE: return O_JT_GE_RR; case B_EQ: case B_NE: return O_JT_EQ_RR; case B_SEQ: case B_SNE: return O_JT_SEQ_RR; default: return 0; } }
static void bc_cond(struct bcc *c, struct jn *n, int si, struct bcet *e)
{
    int r0 = c->nreg; js_check_stack(c->rt);
    if (n->t == N_UNARY && n->op == '!') { bc_cond(c, n->a, !si, e); return; }
    if (n->t == N_LOGICAL && n->op != B_NULLISH) {
        int y = n->op == B_LAND;
        if (y == !si) { bc_cond(c, n->a, si, e); bc_cond(c, n->b, si, e); }              /* a && b, salta si falso; a || b, salta si cierto */
        else { struct bcet no = BC_ET; bc_cond(c, n->a, !si, &no); bc_cond(c, n->b, si, e); bc_aqui(c, &no); }
        return;
    }
    if (n->t == N_TRUE || n->t == N_FALSE) { if ((n->t == N_TRUE) == si) bc_ve(c, e); return; }
    int op = n->t == N_BINARY && !c->largo ? bc_cmp(n->op) : 0;
    if (op) {
        if (n->op == B_NE || n->op == B_SNE) si = !si;
        if (!si) op += 2;
        jv k; uint32_t i; int a = bc_antes(c, n->a, n->b, 0);
        if (bc_es_k(n->b, &k) && (i = bc_k(c, k)) < 65536) bc_salta(c, bc_pon(c, op + 1, a, (int)i, 0), e); else { int b = bc_expr(c, n->b, -1); bc_salta(c, bc_pon(c, op, a, b, 0), e); }
    } else { int r = bc_expr(c, n, -1); bc_salta(c, bc_pon(c, si ? O_JT : O_JF, r, 0, 0), e); }
    c->nreg = r0;
}

/* ---- desestructurar. modo: -1 asignar, 0 var, 1 let, 2 const */
static void bc_patron(struct bcc *c, struct jn *p, int r, int modo);
static void bc_ref_pon(struct bcc *c, struct jn *m, int r)            /* m (miembro) = r */
{
    int r0 = c->nreg;
    if (m->a->t == N_SUPER) { BC_MAL(c); return; }
    int o = bc_antes(c, m->a, m->fl & NF_SHORT ? 0 : m->b, 0);
    if (m->fl & NF_SHORT) bc_pon(c, O_SETP, o, bc_ic(c, m->b->str), r); else { int k = bc_expr(c, m->b, -1); bc_pon(c, O_SETI, o, k, r); }
    c->nreg = r0;
}
static void bc_patron(struct bcc *c, struct jn *p, int r, int modo)
{
    int r0 = c->nreg; js_check_stack(c->rt);
    switch (p->t) {
    case N_IDENT: if (modo > 0) bc_pon_nueva(c, p, r); else bc_var_pon(c, p->str, r); return;
    case N_MEMBER: bc_ref_pon(c, p, r); return;
    case N_ASSIGN: { struct bcet y = BC_ET; int t = bc_reg(c, 1); bc_pon(c, O_MOVE, t, r, 0); bc_salta(c, bc_pon(c, O_JNUND, t, 0, 0), &y); bc_a(c, p->b, t); bc_aqui(c, &y); bc_patron(c, p->a, t, modo); c->nreg = r0; return; }
    case N_ARRAY: {
        int l = bc_reg(c, 1), n = 0; for (struct jn *e = p->a; e; e = e->next) { if (e->t == N_SPREAD) { n = 65535; break; } n++; }
        bc_pon(c, O_ARRP, l, r, n); int i = 0;
        for (struct jn *e = p->a; e; e = e->next, i++) {
            if (e->t == N_HOLE) continue;
            int t = bc_reg(c, 1); if (e->t == N_SPREAD) { bc_pon(c, O_ARRSL, t, l, i); bc_patron(c, e->a, t, modo); break; }
            bc_pon(c, O_PATN, t, l, i); bc_patron(c, e, t, modo); c->nreg = l + 1;
        }
        c->nreg = r0; return;
    }
    case N_OBJECT: {
        int resto = 0, us = -1; for (struct jn *e = p->a; e; e = e->next) if (e->t == N_SPREAD) resto = 1;
        bc_pon(c, O_OBJCO, r, 0, 0); if (resto) { us = bc_reg(c, 1); bc_pon(c, O_ARR, us, us, 0); }
        for (struct jn *e = p->a; e; e = e->next) {
            int r1 = c->nreg, t = bc_reg(c, 1);
            if (e->t == N_SPREAD) { bc_pon(c, O_ORESTO, t, r, us); bc_patron(c, e->a, t, modo); c->nreg = r1; continue; }
            if (e->fl & NF_COMPUTED) { int k = bc_reg(c, 1); bc_a(c, e->a, k); bc_pon(c, O_TOSTR, k, 1, 0); if (resto) bc_pon(c, O_ARRMAS, us, k, 1); bc_pon(c, O_GETI, t, r, k); }
            else { jstr *k = js_intern(c->rt, e->a->str); if (resto) { int q = bc_reg(c, 1); bc_pon32(c, O_LDK, q, bc_k(c, jstrv(k))); bc_pon(c, O_ARRMAS, us, q, 1); } bc_pon(c, O_GETP, t, r, bc_ic(c, k)); }
            bc_patron(c, e->b, t, modo); c->nreg = r1;
        }
        c->nreg = r0; return;
    }
    default: BC_MAL(c);
    }
}

/* fuera del modo estricto, arguments[i] sigue a su parametro: si alguno se cambia dentro, se ponen al dia cada vez que se mira arguments (como args_ve en el arbol) */
static void bc_sigue_args(struct bcc *c, int a)
{
    if (!c->sigue) return;
    int i = 0, r0 = c->nreg; for (struct jn *p = c->fn->a; p && p->t == N_IDENT; p = p->next, i++) { struct bcs *s = c->sc; while (s->up) s = s->up; struct bcv *v = bc_en(s, p->str); if (!v) continue; int r = v->r; if (v->amb) { struct bcq q = { v, s, 0 }; for (struct bcs *x = c->sc; x != s; x = x->up) q.h += x->mat; r = bc_reg(c, 1); bc_pon(c, O_LDSC, r, q.h, v->r); } bc_pon(c, O_ARGSY, a, i, r); c->nreg = r0; }
}
/* ---- expresiones: devuelve el registro donde queda el valor (dst, si se pide uno) */
static int bc_objeto(struct bcc *c, struct jn *n, int dst)
{
    int t = bc_dst(c, dst), r0 = c->nreg, np = 0, facil = 1, met = 0;
    for (struct jn *p = n->a; p; p = p->next) { np++; if (p->t == N_SPREAD || (p->fl & (NF_COMPUTED | NF_GETTER | NF_SETTER)) || p->a->str == c->rt->s_proto) facil = 0; if (p->fl & NF_METHOD) met = 1; }
    if (!np) { bc_pon(c, O_OBJN, t, 0, 0); return t; }
    if (np > 48) facil = 0;
    if (facil) {
        struct bclit *l = (struct bclit *)js_alloc(c->rt, (uint32_t)sizeof *l + (uint32_t)np * (uint32_t)sizeof l->p[0]); l->n = (uint32_t)np; l->met = (uint8_t)met; int i = 0;
        for (struct jn *p = n->a; p; p = p->next, i++) { l->p[i].k = js_intern(c->rt, p->a->str); l->p[i].met = (p->fl & NF_METHOD) != 0; int r = bc_reg(c, 1); if (l->p[i].met) bc_pon32(c, O_CLOS, r, (uint32_t)bc_nj(c, p->b)); else bc_a(c, p->b, r); c->nreg = r + 1; }
        bc_pon(c, O_OBJL, t, r0, bc_nod(c, l)); c->nreg = r0; return t;
    }
    int o = dst >= 0 ? bc_reg(c, 1) : t, r1 = c->nreg; bc_pon(c, O_OBJN, o, 0, 0);
    for (struct jn *p = n->a; p; p = p->next) {
        int v = bc_reg(c, 2);
        if (p->t == N_SPREAD) bc_a(c, p->a, v);
        else { if (p->fl & NF_COMPUTED) { bc_a(c, p->a, v + 1); bc_pon(c, O_TOSTR, v + 1, 1, 0); } if (!(p->fl & (NF_GETTER | NF_SETTER | NF_METHOD))) bc_a(c, p->b, v); }
        bc_pon(c, O_ODEF, o, v, bc_nj(c, p)); c->nreg = r1;
    }
    if (o != t) bc_pon(c, O_MOVE, t, o, 0);
    c->nreg = r0; return t;
}
static int bc_asigna(struct bcc *c, struct jn *n, int dst)
{
    struct jn *t = n->a; int op = n->op, r0 = c->nreg;
    if (t->t == N_IDENT) {
        int rv = bc_var_reg(c, t->str);
        if (op == 0) {
            if (rv >= 0) { if (bc_de_una(n->b)) bc_a(c, n->b, rv); else { int r = bc_expr(c, n->b, -1); bc_pon(c, O_MOVE, rv, r, 0); } c->nreg = r0; if (dst < 0) return rv; bc_pon(c, O_MOVE, dst, rv, 0); return dst; }
            int r = dst >= 0 ? (bc_a(c, n->b, dst), dst) : bc_expr(c, n->b, -1); bc_var_pon(c, t->str, r); if (r < r0 || dst >= 0) { c->nreg = r0; return r; } c->nreg = r0; int q = bc_reg(c, 1); if (q != r) bc_pon(c, O_MOVE, q, r, 0); return q;
        }
        if (op == B_LAND || op == B_LOR || op == B_NULLISH) {
            int x = bc_dst(c, dst), r1 = c->nreg; struct bcet fin = BC_ET; bc_a(c, t, x); bc_salta(c, bc_pon(c, op == B_LAND ? O_JF : op == B_LOR ? O_JT : O_JNNUL, x, 0, 0), &fin); int v = bc_expr(c, n->b, -1); bc_pon(c, O_MOVE, x, v, 0); bc_var_pon(c, t->str, x); bc_aqui(c, &fin); c->nreg = r1; return x;
        }
        if (rv >= 0) { int a = bc_antes(c, t, n->b, 0); bc_binop(c, op, rv, a, n->b); c->nreg = r0; if (dst < 0) return rv; bc_pon(c, O_MOVE, dst, rv, 0); return dst; }
        int x = bc_dst(c, dst), r1 = c->nreg, a = bc_antes(c, t, n->b, 0); bc_binop(c, op, x, a, n->b); bc_var_pon(c, t->str, x); c->nreg = r1; return x;
    }
    if (t->t == N_MEMBER) {
        int x = dst >= 0 ? dst : -1; if (x < 0 && op) x = bc_reg(c, 1);
        int r1 = c->nreg, o = bc_antes(c, t->a, t->fl & NF_SHORT ? n->b : t->b, t->fl & NF_SHORT ? 0 : n->b), k = -1; if (!(t->fl & NF_SHORT)) k = bc_antes(c, t->b, n->b, 0);
        if (t->a->t == N_ARGS && !c->o->strict) { BC_MAL(c); return 0; }      /* arguments[i] = v cambia el parametro */
        if (op == 0) {
            int v = bc_expr(c, n->b, x); if (t->fl & NF_SHORT) bc_pon(c, O_SETP, o, bc_ic(c, t->b->str), v); else bc_pon(c, O_SETI, o, k, v);
            if (v < r1) { c->nreg = r1; return v; }
            c->nreg = r1; int q = bc_reg(c, 1); if (q != v) bc_pon(c, O_MOVE, q, v, 0); return q;
        }
        int ic = t->fl & NF_SHORT ? bc_ic(c, t->b->str) : 0, v = bc_reg(c, 1);
        if (t->fl & NF_SHORT) bc_pon(c, O_GETP, v, o, ic); else bc_pon(c, O_GETI, v, o, k);
        struct bcet fin = BC_ET;
        if (op == B_LAND || op == B_LOR || op == B_NULLISH) { bc_salta(c, bc_pon(c, op == B_LAND ? O_JF : op == B_LOR ? O_JT : O_JNNUL, v, 0, 0), &fin); bc_a(c, n->b, v); } else bc_binop(c, op, v, v, n->b);
        if (t->fl & NF_SHORT) bc_pon(c, O_SETP, o, bc_ic(c, t->b->str), v); else bc_pon(c, O_SETI, o, k, v);
        bc_aqui(c, &fin); bc_pon(c, O_MOVE, x, v, 0); c->nreg = r1; return x;
    }
    if (op) { BC_MAL(c); return 0; }
    { int x = bc_dst(c, dst), r1 = c->nreg, r = bc_antes(c, n->b, t, 0); bc_patron(c, t, r, -1); bc_pon(c, O_MOVE, x, r, 0); c->nreg = r1; return x; }
}
static int bc_mas_uno(struct bcc *c, struct jn *n, int dst, int vale)       /* ++ y --; vale: se usa el resultado */
{
    struct jn *t = n->a; int pre = n->fl & 1, op = n->op == '+' ? O_INC : O_DEC;
    if (t->t == N_IDENT) {
        int rv = bc_var_reg(c, t->str);
        if (rv >= 0) {
            if (!vale || pre) { bc_pon(c, op, rv, 0, 0); if (dst < 0) return rv; bc_pon(c, O_MOVE, dst, rv, 0); return dst; }
            int x = bc_dst(c, dst); if (x == rv) { bc_pon(c, O_NUME, rv, rv, 0); return x; } bc_pon(c, O_NUME, x, rv, 0); bc_pon(c, op, rv, 0, 0); return x;
        }
        int x = bc_dst(c, dst), r1 = c->nreg, v = bc_reg(c, 1); bc_a(c, t, v); if (vale && !pre) { bc_pon(c, O_NUME, x, v, 0); } bc_pon(c, op, v, 0, 0); bc_var_pon(c, t->str, v); if (vale && pre) bc_pon(c, O_MOVE, x, v, 0); c->nreg = r1; return x;
    }
    if (t->t != N_MEMBER) { BC_MAL(c); return 0; }
    int x = bc_dst(c, dst), r1 = c->nreg, o = bc_antes(c, t->a, t->fl & NF_SHORT ? 0 : t->b, 0), k = t->fl & NF_SHORT ? -1 : bc_expr(c, t->b, -1), v = bc_reg(c, 1), viejo = v;
    if (k < 0) bc_pon(c, O_GETP, v, o, bc_ic(c, t->b->str)); else bc_pon(c, O_GETI, v, o, k);
    if (vale && !pre) { viejo = bc_reg(c, 1); bc_pon(c, O_NUME, viejo, v, 0); }
    bc_pon(c, op, v, 0, 0); if (k < 0) bc_pon(c, O_SETP, o, bc_ic(c, t->b->str), v); else bc_pon(c, O_SETI, o, k, v);
    if (vale) bc_pon(c, O_MOVE, x, viejo, 0);
    c->nreg = r1; return x;
}
static int bc_expr(struct bcc *c, struct jn *n, int dst)
{
    if (c->mal) return dst >= 0 ? dst : 0;
    js_check_stack(c->rt); int r0 = c->nreg, t;
    if (bc_para_arbol(n)) { t = bc_dst(c, dst); int l = c->linea; c->linea = n->line; bc_pon32(c, O_EVAL, t, (uint32_t)bc_nj(c, n)); c->linea = l; return t; }
    switch (n->t) {
    case N_NUM: t = bc_dst(c, dst); if (n->ival == 0x42) bc_pon32(c, O_EVAL, t, (uint32_t)bc_nj(c, n)); else bc_pon32(c, O_LDK, t, bc_k(c, jnum(n->num))); return t;
    case N_STR: t = bc_dst(c, dst); bc_pon32(c, O_LDK, t, bc_k(c, jstrv(n->str))); return t;
    case N_NULL: t = bc_dst(c, dst); bc_pon(c, O_LDNULL, t, 0, 0); return t;
    case N_TRUE: t = bc_dst(c, dst); bc_pon(c, O_LDT, t, 0, 0); return t;
    case N_FALSE: t = bc_dst(c, dst); bc_pon(c, O_LDF, t, 0, 0); return t;
    case N_UNDEF: t = bc_dst(c, dst); bc_pon(c, O_LDU, t, 0, 0); return t;
    case N_IDENT: {
        struct bcq q = bc_busca(c, n->str);
        if (!q.v && n->str == c->rt->s_undefined && !js_scope_lookup(c->env, n->str)) { t = bc_dst(c, dst); bc_pon(c, O_LDU, t, 0, 0); return t; }
        if (q.v && !q.v->amb) { bc_tdz(c, q); if (dst < 0 || dst == q.v->r) return q.v->r; bc_pon(c, O_MOVE, dst, q.v->r, 0); return dst; }
        t = bc_dst(c, dst); bc_var_lee(c, q, n->str, t); return t;
    }
    case N_THIS:
        if (c->o->deriv) { t = bc_dst(c, dst); bc_pon(c, O_THISD, t, 0, 0); return t; }
        if (c->thisdin) { t = bc_dst(c, dst); bc_pon(c, O_THISA, t, 0, 0); return t; }
        if (dst < 0) return c->o->rthis;
        bc_pon(c, O_MOVE, dst, c->o->rthis, 0); return dst;
    case N_ARGS: if (c->fn->fl & NF_ARROW) { t = bc_dst(c, dst); bc_pon32(c, O_EVAL, t, (uint32_t)bc_nj(c, n)); return t; } { struct bcq q = bc_busca(c, c->rt->s_arguments); t = bc_dst(c, dst); if (q.v && q.v->amb) bc_var_lee(c, q, n->str, t); else { bc_pon(c, O_ARGSO, t, 0, 0); bc_sigue_args(c, t); } return t; }
    case N_NEWTARGET: t = bc_dst(c, dst); bc_pon(c, O_NEWT, t, 0, 0); return t;
    case N_FUNC: t = bc_dst(c, dst); bc_pon32(c, O_CLOS, t, (uint32_t)bc_nj(c, n)); return t;
    case N_CLASS: t = bc_dst(c, dst); bc_pon32(c, O_CLASS, t, (uint32_t)bc_nj(c, n)); return t;
    case N_REGEX: t = bc_dst(c, dst); bc_pon32(c, O_REGEX, t, (uint32_t)bc_nj(c, n)); return t;
    case N_OBJECT: return bc_objeto(c, n, dst);
    case N_ARRAY: { t = bc_dst(c, dst); r0 = c->nreg; int q = dst >= 0 && bc_con_spread(n->a) ? bc_reg(c, 1) : t; if (dst >= 0 && q == t) { int m = 0; for (struct jn *a = n->a; a; a = a->next) m++; if (m >= 64) q = bc_reg(c, 1); } bc_lista(c, n->a, q); if (q != t) bc_pon(c, O_MOVE, t, q, 0); c->nreg = r0; return t; }
    case N_TPL: {
        t = bc_dst(c, dst); r0 = c->nreg; int k = 0, hecho = 0; struct jn *s = n->a->next, *e = n->b;
        if (n->a->str->len || !e) { int r = bc_reg(c, 1); bc_pon32(c, O_LDK, r, bc_k(c, jstrv(n->a->str))); k++; }
        for (; e; e = e->next) {
            int r = bc_reg(c, 1); bc_a(c, e, r); c->nreg = r + 1; bc_pon(c, O_TOSTR, r, 0, 0); k++;
            if (s) { if (s->str->len) { int q = bc_reg(c, 1); bc_pon32(c, O_LDK, q, bc_k(c, jstrv(s->str))); k++; } s = s->next; }
            if (k >= 48 && e->next) { bc_pon(c, O_CATN, r0, r0, k); c->nreg = r0 + 1; k = 1; }
        }
        (void)hecho; bc_pon(c, O_CATN, t, r0, k); c->nreg = r0; return t;
    }
    case N_SEQ: { struct jn *e = n->a; if (!e) { t = bc_dst(c, dst); bc_pon(c, O_LDU, t, 0, 0); return t; } for (; e->next; e = e->next) { if (e->t == N_UPDATE) bc_mas_uno(c, e, -1, 0); else bc_expr(c, e, -1); c->nreg = r0; } return bc_expr(c, e, dst); }
    case N_BINARY: {
        t = dst >= 0 ? dst : -1; int a = bc_antes(c, n->a, n->b, 0);
        if (t < 0) { t = r0; if (c->nreg == r0) bc_reg(c, 1); }
        bc_binop(c, n->op, t, a, n->b); c->nreg = dst >= 0 ? r0 : r0 + 1; return t;
    }
    case N_LOGICAL: {
        t = bc_dst(c, dst); int r1 = c->nreg, x = dst >= 0 ? bc_reg(c, 1) : t; struct bcet fin = BC_ET; bc_a(c, n->a, x);
        bc_salta(c, bc_pon(c, n->op == B_LAND ? O_JF : n->op == B_LOR ? O_JT : O_JNNUL, x, 0, 0), &fin); bc_a(c, n->b, x); bc_aqui(c, &fin); if (x != t) bc_pon(c, O_MOVE, t, x, 0);
        c->nreg = r1; return t;
    }
    case N_COND: {
        t = bc_dst(c, dst); int r1 = c->nreg, x = dst >= 0 && !(bc_de_una(n->b) && bc_de_una(n->c)) ? bc_reg(c, 1) : t; struct bcet no = BC_ET, fin = BC_ET; bc_cond(c, n->a, 0, &no);
        bc_a(c, n->b, x); bc_ve(c, &fin); bc_aqui(c, &no); bc_a(c, n->c, x); bc_aqui(c, &fin); if (x != t) bc_pon(c, O_MOVE, t, x, 0);
        c->nreg = r1; return t;
    }
    case N_UNARY: {
        if (n->op == 'v') { bc_expr(c, n->a, -1); c->nreg = r0; t = bc_dst(c, dst); bc_pon(c, O_LDU, t, 0, 0); return t; }
        t = bc_dst(c, dst); int r1 = c->nreg;
        if (n->op == 't' && n->a->t == N_IDENT) { struct bcq q = bc_busca(c, n->a->str); if (!q.v) { bc_pon32(c, O_LDFVT, t, (uint32_t)bc_vc(c, n->a->str)); bc_pon(c, O_TYPEOF, t, t, 0); return t; } }
        if (n->op == 'd') {
            struct jn *m = n->a; if (m->t != N_MEMBER) { if (m->t == N_IDENT) bc_pon(c, O_LDT, t, 0, 0); else { bc_expr(c, m, -1); bc_pon(c, O_LDT, t, 0, 0); } c->nreg = r1; return t; }
            int o = bc_antes(c, m->a, m->fl & NF_SHORT ? 0 : m->b, 0); if (m->fl & NF_SHORT) bc_pon(c, O_DELP, t, o, bc_ic(c, m->b->str)); else { int k = bc_expr(c, m->b, -1); bc_pon(c, O_DELI, t, o, k); }
            c->nreg = r1; return t;
        }
        if (n->op == '-' && n->a->t == N_NUM && n->a->ival != 0x42) { bc_pon32(c, O_LDK, t, bc_k(c, jnum(f64_neg(n->a->num)))); return t; }
        int a = bc_expr(c, n->a, -1); bc_pon(c, n->op == '!' ? O_NOT : n->op == '-' ? O_NEG : n->op == '+' ? O_NUM : n->op == '~' ? O_BNOT : O_TYPEOF, t, a, 0); c->nreg = r1; return t;
    }
    case N_UPDATE: return bc_mas_uno(c, n, dst, 1);
    case N_AWAIT: case N_YIELD: { t = bc_dst(c, dst); int r1 = c->nreg, a; if (n->a) a = bc_expr(c, n->a, -1); else { a = bc_reg(c, 1); bc_pon(c, O_LDU, a, 0, 0); } bc_pon(c, n->t == N_AWAIT ? O_AWAIT : O_YIELD, t, a, n->op ? 1 : 0); c->nreg = r1; return t; }
    case N_ASSIGN: return bc_asigna(c, n, dst);
    case N_MEMBER: return bc_miembro(c, n, dst);
    case N_CALL: return bc_miembro(c, n, dst);
    case N_NEW: { t = bc_dst(c, dst); int r1 = c->nreg, base = bc_reg(c, 2), v; bc_a(c, n->a, base); int k = bc_arglista(c, n, base, &v), l = c->linea; c->linea = n->line; bc_nom(c, n); bc_pon(c, v ? O_NEWV : O_NEW, t, base, k); c->linea = l; c->nreg = r1; return t; }
    default: BC_MAL(c); return dst >= 0 ? dst : 0;
    }
}

/* ---- sentencias */
static void bc_sent(struct bcc *c, struct jn *n, jstr *etq);
static void bc_sents(struct bcc *c, struct jn *n) { int r0 = c->nreg; for (; n && !c->mal; n = n->next) { bc_sent(c, n, 0); c->nreg = r0; } }
static void bc_funcs(struct bcc *c, struct jn *s)                      /* las funciones declaradas en esta lista, al entrar */
{
    for (; s; s = s->next) if (s->t == N_FUNCDECL && s->str) { int r0 = c->nreg; struct bcq q = bc_busca(c, s->str); int r = q.v && !q.v->amb ? q.v->r : bc_reg(c, 1); bc_pon32(c, O_CLOS, r, (uint32_t)bc_nj(c, s)); if (q.v && q.v->amb) bc_pon(c, O_INISC, r, q.h, q.v->r); else if (!q.v) BC_MAL(c); c->nreg = r0; }
}
static void bc_lex(struct bcc *c, struct bcs *s, const struct jlx *lx) { for (int i = 0; lx && i < lx->nv; i++) bc_declara(c, s, lx->v[i].name, lx->v[i].kind); }
static void bc_lex_pat(struct bcc *c, struct bcs *s, struct jn *p, int kind)
{
    if (!p) return;
    switch (p->t) {
    case N_IDENT: bc_declara(c, s, p->str, kind); break;
    case N_ASSIGN: case N_SPREAD: bc_lex_pat(c, s, p->a, kind); break;
    case N_ARRAY: for (p = p->a; p; p = p->next) bc_lex_pat(c, s, p, kind); break;
    case N_OBJECT: for (p = p->a; p; p = p->next) bc_lex_pat(c, s, p->t == N_PROP ? p->b : p, kind); break;
    default: break;
    }
}
static void bc_bloque(struct bcc *c, struct jn *b)
{
    const struct jlx *lx = (const struct jlx *)b->p; int r0 = c->nreg;
    if (!lx || (!lx->nv && !lx->fn)) { bc_sents(c, b->a); return; }
    struct bcs *s = bc_abre(c); bc_lex(c, s, lx); bc_coloca(c, s, b->fl & NB_PILA); if (lx->fn) bc_funcs(c, b->a);
    bc_sents(c, b->a); bc_cierra(c); c->nreg = r0;
}
/* salir de lo que haya entre aqui y d (sin incluirlo). Devuelve 1 si hay un finally por medio y se ha ido por el */
static int bc_sale(struct bcc *c, struct bcd *hasta, int t, jstr *etq)
{
    for (struct bcd *d = c->d; d != hasta; d = d->up) {
        if (d->t == BD_AMB) bc_pon(c, O_POPS, 0, 0, 0);
        else if (d->t == BD_FOROF) bc_pon(c, O_ITCL, d->r, 0, 0);
        else if (d->t == BD_FIN) {
            struct bcfin *f = d->f; int i = 0; for (; i < f->n; i++) if (f->s[i].t == t && f->s[i].etq == etq) break;
            if (i == f->n) { if (f->n >= 24) { BC_MAL(c); return 1; } f->s[f->n].t = t; f->s[f->n++].etq = etq; }
            bc_pon32(c, O_LDK, f->rk, bc_k(c, jint(i + 2))); bc_ve(c, &f->ini); return 1;
        }
    }
    return 0;
}
static void bc_corta(struct bcc *c, int t, jstr *etq)                 /* t: N_BREAK o N_CONTINUE */
{
    struct bcd *d = c->d; for (; d; d = d->up) { if (d->t == BD_AMB || d->t == BD_FOROF || d->t == BD_FIN) continue; if (t == N_CONTINUE ? d->t == BD_BUCLE && (!etq || d->etq == etq) : etq ? d->etq == etq : d->t != BD_ETIQ) break; }
    if (!d) { BC_MAL(c); return; }
    if (!bc_sale(c, t == N_CONTINUE && d->queda ? d->queda : d, t, etq)) bc_ve(c, t == N_BREAK ? d->sal : d->sig);
}
static void bc_vuelve(struct bcc *c, int r)                           /* return r (-1: nada) */
{
    struct bcfin *f = 0; for (struct bcd *d = c->d; d && !f; d = d->up) if (d->t == BD_FIN) f = d->f;
    if (f) { if (r < 0) bc_pon(c, O_LDU, f->rk + 1, 0, 0); else if (r != f->rk + 1) bc_pon(c, O_MOVE, f->rk + 1, r, 0); bc_sale(c, 0, N_RETURN, 0); return; }
    int hay = 0; for (struct bcd *d = c->d; d; d = d->up) if (d->t == BD_FOROF) hay = 1;
    if (hay && r >= 0 && r < c->nvarr) { int t = bc_reg(c, 1); bc_pon(c, O_MOVE, t, r, 0); r = t; }
    for (struct bcd *d = c->d; d; d = d->up) if (d->t == BD_FOROF) bc_pon(c, O_ITCL, d->r, 0, 0);
    if (r < 0) bc_pon(c, O_RETU, 0, 0, 0); else bc_pon(c, O_RET, r, 0, 0);
}
static void bc_exc(struct bcc *c, int de, int a, int sal, int rsc, int rx, int cat)      /* cat: es un catch (el return() de un generador no entra en ellos) */
{
    struct bcfn *o = c->o; if (de == a) return;
    o->ex = (struct bcexc *)bc_mas(c, o->ex, (int)o->nex, &c->cex, sizeof *o->ex, 1); struct bcexc *e = &o->ex[o->nex++]; e->de = (uint32_t)de; e->a = (uint32_t)a; e->sal = (uint32_t)sal; e->rsc = (uint16_t)rsc; e->rx = (uint16_t)rx; e->cat = (uint8_t)cat;
}
static struct bcd *bd_mete(struct bcc *c, int t, jstr *etq, struct bcet *sal, struct bcet *sig) { struct bcd *d = (struct bcd *)js_alloc(c->rt, sizeof *d); d->t = t; d->etq = etq; d->sal = sal; d->sig = sig; d->r = -1; d->up = c->d; c->d = d; return d; }
static void bc_try(struct bcc *c, struct jn *n)
{
    struct bcfin *f = 0; int rs = bc_reg(c, 1), rx = bc_reg(c, 1), kfin = 0; struct bcet tras = BC_ET; int ex0 = -1;
    if (n->c) { f = (struct bcfin *)js_alloc(c->rt, sizeof *f); f->ini.pos = f->ini.lista = -1; f->rk = bc_reg(c, 2); struct bcd *d = bd_mete(c, BD_FIN, 0, 0, 0); d->f = f; }
    bc_pon(c, O_TRYSC, rs, 0, 0); ex0 = (int)c->o->ncode;
    int de = (int)c->o->ncode; bc_bloque(c, n->a); int a = (int)c->o->ncode;
    if (n->b) {
        if (!f) bc_ve(c, &tras); else { bc_pon32(c, O_LDK, f->rk, bc_k(c, jint(0))); bc_ve(c, &f->ini); }
        bc_exc(c, de, a, (int)c->o->ncode, rs, rx, 1);
        int r0 = c->nreg; struct bcs *s = bc_abre(c); if (n->d) { bc_lex_pat(c, s, n->d, 1); bc_coloca(c, s, n->fl & NB_PILA); bc_patron(c, n->d, rx, 1); }
        bc_bloque(c, n->b); bc_cierra(c); c->nreg = r0;
    }
    if (f) {
        bc_pon32(c, O_LDK, f->rk, bc_k(c, jint(0))); bc_ve(c, &f->ini); kfin = (int)c->o->ncode;
        bc_exc(c, ex0, kfin, kfin, rs, f->rk + 1, 0); bc_pon32(c, O_LDK, f->rk, bc_k(c, jint(1)));      /* un fallo: se guarda, se hace el finally y se vuelve a lanzar */
        c->d = c->d->up; bc_aqui(c, &f->ini); bc_bloque(c, n->c);
        bc_pon(c, O_FIN, f->rk, 0, 0);
        for (int i = 0; i < f->n; i++) {
            struct bcet no = BC_ET; int q = c->nreg; bc_reg(c, 1); bc_pon(c, O_SEQ_RK, q, f->rk, (int)bc_k(c, jint(i + 2))); bc_salta(c, bc_pon(c, O_JF, q, 0, 0), &no); c->nreg = q;
            if (f->s[i].t == N_RETURN) bc_vuelve(c, f->rk + 1); else bc_corta(c, f->s[i].t, f->s[i].etq);
            bc_aqui(c, &no);
        }
    }
    bc_aqui(c, &tras);
}
static void bc_switch(struct bcc *c, struct jn *n, jstr *etq)
{
    const struct jlx *lx = (const struct jlx *)n->p; struct bcet sal = BC_ET; int d = bc_reg(c, 1), nc = 0, ent = 1; int64_t mn = 0, mx = 0; bc_a(c, n->a, d);
    struct bcs *s = bc_abre(c); s->sw = 1; bc_lex(c, s, lx); struct bcd *D = bd_mete(c, BD_SWITCH, etq, &sal, 0); bc_coloca(c, s, n->fl & NB_PILA); if (s->vacio != ~0u) c->o->code[s->vacio].c = 1;
    for (struct jn *k = n->b; k; k = k->next) { if (k->fl & 1) continue; int32_t x; nc++; if (k->a->t == N_NUM && k->a->ival != 0x42 && f64_es_int(k->a->num, &x)) { if (nc == 1) mn = mx = x; if (x < mn) mn = x; if (x > mx) mx = x; } else ent = 0; }
    struct bcet *et = (struct bcet *)js_alloc_atomic(c->rt, (uint32_t)(nc + 1) * (uint32_t)sizeof *et); int i = 0, hay = 0; for (int k = 0; k <= nc; k++) et[k].pos = et[k].lista = -1;
    struct bcet *def = &et[nc]; struct bctab *T = 0; if (lx->fn) for (struct jn *k = n->b; k; k = k->next) bc_funcs(c, k->b);
    if (nc >= 4 && ent && mx - mn < (int64_t)nc * 4 + 8) { T = (struct bctab *)js_alloc_atomic(c->rt, (uint32_t)sizeof *T + (uint32_t)(mx - mn + 1) * 4u); T->min = (int32_t)mn; T->n = (uint32_t)(mx - mn + 1); bc_pon(c, O_SWT, d, bc_nod(c, T), 0); }
    else for (struct jn *k = n->b; k; k = k->next) {
        if (k->fl & 1) continue;
        int r0 = c->nreg; jv kv; uint32_t ki;
        if (!c->largo && bc_es_k(k->a, &kv) && (ki = bc_k(c, kv)) < 65536) bc_salta(c, bc_pon(c, O_JT_SEQ_RK, d, (int)ki, 0), &et[i++]);
        else { int r = bc_expr(c, k->a, -1), q = bc_reg(c, 1); bc_pon(c, O_SEQ_RR, q, d, r); bc_salta(c, bc_pon(c, O_JT, q, 0, 0), &et[i++]); }
        c->nreg = r0;
    }
    if (!T) bc_ve(c, def);
    i = 0; for (struct jn *k = n->b; k; k = k->next) { if (k->fl & 1) { hay = 1; bc_aqui(c, def); } else bc_aqui(c, &et[i++]); bc_sents(c, k->b); }
    if (!hay) bc_aqui(c, def);
    if (T) {
        for (uint32_t k = 0; k < T->n; k++) T->sal[k] = -1;
        T->def = def->pos; i = 0; for (struct jn *k = n->b; k; k = k->next) { if (k->fl & 1) continue; int32_t x = 0; f64_es_int(k->a->num, &x); if (T->sal[x - T->min] < 0) T->sal[x - T->min] = et[i].pos; i++; }
        for (uint32_t k = 0; k < T->n; k++) if (T->sal[k] < 0) T->sal[k] = def->pos;
    }
    bc_cierra(c); c->d = D->up; bc_aqui(c, &sal);
}
/* for (x of y) y for (x in y). El estado va en 5 registros (web_js_bc_maq.inc, struct bcit) */
static void bc_for_de(struct bcc *c, struct jn *n, jstr *etq)
{
    int of = n->t == N_FOROF, st = bc_reg(c, 5), v = bc_reg(c, 1), rs = of ? bc_reg(c, 2) : 0; struct bcet sal = BC_ET, sig = BC_ET; { int r0 = c->nreg, r = bc_expr(c, n->b, -1); bc_pon(c, O_ITER, st, r, of ? n->op == 1 ? 2 : 0 : 1); c->nreg = r0; }
    struct jn *decl = n->a, *pat = decl->t == N_VAR ? decl->a->a : decl; int modo = decl->t == N_VAR ? decl->op : -1;
    struct bcd *D = bd_mete(c, BD_BUCLE, etq, &sal, &sig); if (of) { struct bcd *q = bd_mete(c, BD_FOROF, 0, 0, 0); q->r = st; D->queda = q; bc_pon(c, O_TRYSC, rs, 0, 0); }
    bc_aqui(c, &sig); struct bcet fin = BC_ET; bc_pon(c, O_ITNX, st, v, 0); bc_salta(c, bc_pon(c, O_JMP, 0, 0, 0), &fin); int de = (int)c->o->ncode;
    if (of && n->op == 1) bc_pon(c, O_ITAW, st, v, 0);
    int r0 = c->nreg; struct bcs *s = bc_abre(c); if (modo > 0) { bc_lex_pat(c, s, pat, modo); bc_coloca(c, s, n->fl & NB_PILA); }
    bc_patron(c, pat, v, modo); bc_sent(c, n->c, 0); bc_cierra(c); c->nreg = r0; int a = (int)c->o->ncode;
    bc_ve(c, &sig);
    if (of) { bc_exc(c, de, a, (int)c->o->ncode, rs, rs + 1, 0); bc_pon(c, O_ITCX, st, 0, 0); bc_pon(c, O_THROW, rs + 1, 0, 0); }
    c->d = D->up; bc_aqui(c, &fin); bc_aqui(c, &sal);
}
static void bc_sent(struct bcc *c, struct jn *n, jstr *etq)
{
    js_check_stack(c->rt); int r0 = c->nreg; if (c->mal) return;
    if (n->line) c->linea = n->line;
    switch (n->t) {
    case N_EXPR: if (n->a->t == N_UPDATE && !bc_para_arbol(n->a)) bc_mas_uno(c, n->a, -1, 0); else bc_expr(c, n->a, -1); break;
    case N_VAR:
        for (struct jn *d = n->a; d; d = d->next) {
            if (!d->b) { if (n->op) { if (d->a->t != N_IDENT) { BC_MAL(c); return; } struct bcq q = bc_busca(c, d->a->str); int r = q.v && !q.v->amb ? q.v->r : bc_reg(c, 1); bc_pon(c, O_LDU, r, 0, 0); bc_pon_nueva(c, d->a, r); } c->nreg = r0; continue; }
            if (d->a->t == N_IDENT) {
                struct bcq q = bc_busca(c, d->a->str);
                if (q.v && !q.v->amb && bc_de_una(d->b)) { bc_a(c, d->b, q.v->r); if (n->op && !q.s->sw) q.v->ini = 1; }
                else { int r = bc_expr(c, d->b, -1); if (n->op) bc_pon_nueva(c, d->a, r); else bc_var_pon(c, d->a->str, r); }
            } else { int r = bc_expr(c, d->b, -1); if (r < c->nvarr) { int t = bc_reg(c, 1); bc_pon(c, O_MOVE, t, r, 0); r = t; } bc_patron(c, d->a, r, n->op); }
            c->nreg = r0;
        }
        break;
    case N_IF: { struct bcet no = BC_ET, fin = BC_ET; bc_cond(c, n->a, 0, &no); bc_sent(c, n->b, 0); c->nreg = r0; if (n->c) { bc_ve(c, &fin); bc_aqui(c, &no); bc_sent(c, n->c, 0); bc_aqui(c, &fin); } else bc_aqui(c, &no); break; }
    case N_RETURN: if (!n->a) bc_vuelve(c, -1); else { int r = bc_expr(c, n->a, -1); bc_vuelve(c, r); } break;
    case N_THROW: { int r = bc_expr(c, n->a, -1); bc_pon(c, O_THROW, r, 0, 0); break; }
    case N_BLOCK: if (etq) { struct bcet sal = BC_ET; struct bcd *D = bd_mete(c, BD_ETIQ, etq, &sal, 0); bc_bloque(c, n); c->d = D->up; bc_aqui(c, &sal); } else bc_bloque(c, n); break;
    case N_EMPTY: break;
    case N_BREAK: case N_CONTINUE: bc_corta(c, n->t, n->str); break;
    case N_LABEL: { struct jn *b = n->a; if (b->t == N_LABEL) { BC_MAL(c); return; } if (b->t == N_FOR || b->t == N_WHILE || b->t == N_DO || b->t == N_FOROF || b->t == N_FORIN || b->t == N_SWITCH || b->t == N_BLOCK) bc_sent(c, b, n->str); else { struct bcet sal = BC_ET; struct bcd *D = bd_mete(c, BD_ETIQ, n->str, &sal, 0); bc_sent(c, b, 0); c->d = D->up; bc_aqui(c, &sal); } break; }
    case N_FUNCDECL:
        if ((n->fl & NF_SHORT) && n->str) {                              /* la de un bloque, fuera del modo estricto: tambien se ve en la funcion */
            struct bcq q = bc_busca(c, n->str); if (!q.v) { BC_MAL(c); return; } if (!q.s->up) break;
            struct bcq w = { 0, 0, 0 }; int h = 0; for (struct bcs *s = c->sc; s != q.s; s = s->up) h += s->mat; h += q.s->mat; for (struct bcs *s = q.s->up; s && !w.v; s = s->up) { if ((w.v = bc_en(s, n->str))) { w.s = s; w.h = h; } h += s->mat; }
            if (!w.v || w.v->kind) break;
            int r = q.v->r; if (q.v->amb) { r = bc_reg(c, 1); bc_pon(c, O_LDSC, r, q.h, q.v->r); } if (w.v->amb) bc_pon(c, O_STSC, r, w.h, w.v->r); else bc_pon(c, O_MOVE, w.v->r, r, 0);
        }
        break;
    case N_CLASSDECL: { int r = bc_reg(c, 1); bc_pon32(c, O_CLASS, r, (uint32_t)bc_nj(c, n)); if (n->str) { struct bcq q = bc_busca(c, n->str); if (!q.v) { BC_MAL(c); return; } if (q.v->amb) bc_pon(c, O_INISC, r, q.h, q.v->r); else bc_pon(c, O_MOVE, q.v->r, r, 0); if (!q.s->sw) q.v->ini = 1; } break; }
    case N_WHILE: { struct bcet ini = BC_ET, sal = BC_ET, sig = BC_ET; struct bcd *D = bd_mete(c, BD_BUCLE, etq, &sal, &sig); if (n->a->t != N_TRUE && !(n->a->t == N_NUM && js_truthy(jnum(n->a->num)))) bc_cond(c, n->a, 0, &sal); bc_aqui(c, &ini); bc_sent(c, n->b, 0); c->nreg = r0; bc_aqui(c, &sig); if (n->a->line) c->linea = n->a->line; bc_cond(c, n->a, 1, &ini); c->d = D->up; bc_aqui(c, &sal); break; }
    case N_DO: { struct bcet ini = BC_ET, sal = BC_ET, sig = BC_ET; struct bcd *D = bd_mete(c, BD_BUCLE, etq, &sal, &sig); bc_aqui(c, &ini); bc_sent(c, n->b, 0); c->nreg = r0; bc_aqui(c, &sig); bc_cond(c, n->a, 1, &ini); c->d = D->up; bc_aqui(c, &sal); break; }
    case N_FOR: {
        struct bcet ini = BC_ET, sal = BC_ET, sig = BC_ET; struct jn *i = n->a; struct bcs *s = bc_abre(c); struct bcd *D = bd_mete(c, BD_BUCLE, etq, &sal, &sig);
        if (i && i->t == N_VAR && i->op) { for (struct jn *d = i->a; d; d = d->next) bc_lex_pat(c, s, d->a, i->op); bc_coloca(c, s, n->fl & NB_PILA); }
        int r1 = c->nreg; if (i) { if (i->t == N_VAR) bc_sent(c, i, 0); else bc_expr(c, i, -1); } c->nreg = r1;
        struct bcet fin = BC_ET; if (n->b) bc_cond(c, n->b, 0, &fin); bc_aqui(c, &ini); D->queda = c->d;
        bc_sent(c, n->d, 0); c->nreg = r1; bc_aqui(c, &sig);
        if (s->mat && !(n->fl & NB_PILA)) bc_pon(c, O_COPYS, 0, 0, 0);
        if (n->c) { if (n->c->t == N_UPDATE && !bc_para_arbol(n->c)) bc_mas_uno(c, n->c, -1, 0); else bc_expr(c, n->c, -1); c->nreg = r1; }
        if (n->b) bc_cond(c, n->b, 1, &ini); else bc_ve(c, &ini);
        bc_aqui(c, &fin); bc_cierra(c); c->d = D->up; bc_aqui(c, &sal); break;
    }
    case N_FOROF: case N_FORIN: bc_for_de(c, n, etq); break;
    case N_TRY: if (etq) { struct bcet sal = BC_ET; struct bcd *D = bd_mete(c, BD_ETIQ, etq, &sal, 0); bc_try(c, n); c->d = D->up; bc_aqui(c, &sal); } else bc_try(c, n); break;
    case N_SWITCH: bc_switch(c, n, etq); break;
    default: BC_MAL(c);
    }
    c->nreg = r0;
}

/* fuera los NOP y cada salto a su sitio */
static int bc_op32(int op) { return op == O_JMP || op == O_JT || op == O_JF || op == O_JNUL || op == O_JNNUL || op == O_JUND || op == O_JNUND; }
static void bc_compacta(struct bcc *c)
{
    struct bcfn *o = c->o; uint32_t n = o->ncode, w = 0; int hay = 0; for (uint32_t i = 0; i < n && !hay; i++) hay = o->code[i].op == O_NOP;
    if (!hay) return;
    uint32_t *m = (uint32_t *)js_alloc_atomic(c->rt, (n + 1) * 4u); for (uint32_t i = 0; i < n; i++) { m[i] = w; if (o->code[i].op != O_NOP) w++; } m[n] = w;
    for (uint32_t i = 0; i < n; i++) {
        struct bci *q = &o->code[i]; if (q->op == O_NOP) continue; struct bci x = *q;
        if (bc_op32(x.op)) { int32_t d = (int32_t)m[(int32_t)i + 1 + BC_D(&x)] - (int32_t)(m[i] + 1); x.b = (uint16_t)((uint32_t)d & 0xFFFF); x.c = (uint16_t)((uint32_t)d >> 16); }
        else if (bc_corto(x.op)) x.c = (uint16_t)(int16_t)((int32_t)m[(int32_t)i + 1 + (int16_t)x.c] - (int32_t)(m[i] + 1));
        else if (x.op == O_SWT) { struct bctab *T = (struct bctab *)o->nod[x.b]; for (uint32_t k = 0; k < T->n; k++) T->sal[k] = (int32_t)m[T->sal[k]]; T->def = (int32_t)m[T->def]; }
        o->code[m[i]] = x;
    }
    o->ncode = w;
    for (uint32_t i = 0; i < o->nex; i++) { o->ex[i].de = m[o->ex[i].de]; o->ex[i].a = m[o->ex[i].a]; o->ex[i].sal = m[o->ex[i].sal]; }
    for (uint32_t i = 0; i < o->nlin; i++) o->lin[i].pc = m[o->lin[i].pc];
    for (uint32_t i = 0; i < o->nnom; i++) o->nom[i].pc = m[o->nom[i].pc];
}
static int bc_puede(struct jrt *rt, const struct jn *fn, const struct jfi *fi)      /* sin mirar por dentro */
{
    if (fi->dinamico || (fi->uses_args & 2)) return 0;
    for (int i = 0; i < fi->nvn; i++) if (fi->vn[i] == rt->s_arguments) return 0;
    if (fn->a && fn->a->t == N_IDENT && wu_streq(fn->a->str->d, "__exp")) return 0;      /* el cuerpo de un modulo: sus import son enlaces a variables de otros (997) */
    int np = 0; for (const struct jn *p = fn->a; p; p = p->next) if (p->t == N_IDENT) for (const struct jn *q = p->next; q; q = q->next) if ((q->t == N_IDENT && q->str == p->str) || ++np > 20000) return 0;
    return 1;
}
/* el analisis ya no hace falta: las instrucciones guardan lo que usan de el (las funciones de dentro). Si es de las que se analizan al llamarlas, se puede rehacer; las cortas se
 * quedan (los import miran si la funcion que da un export es un simple return: enlace_lee) */
/* SOMA_1326: tampoco la sujetan las funciones de dentro (cada una llevaba detras el resto de sus hermanas) ni hace falta quedarse con ella porque dentro haya una plantilla etiquetada: su nodo esta en la lista */
static void bc_suelta_nodos(struct bcc *c) { if (c->fi->srclen > 80 || c->fi->pz0) for (int i = 0; i < c->nnj; i++) c->nj[i]->next = 0; }
static void bc_sin_arbol(struct jn *fn, struct jfi *fi) { if (fi->srclen > 80 || fi->pz0) { fn->b = 0; fi->lx = 0; fi->vh = 0; fi->vhcap = 0; } }
static struct bcfn *bc_traduce(struct jrt *rt, struct jn *fn, struct jfi *fi, struct scope *env)
{
    if (!bc_puede(rt, fn, fi) || (env && env->has_with)) return BC_NO;
    const int arrow = (fn->fl & NF_ARROW) != 0; int largo = 0;
otra:;
    struct bcc *c = (struct bcc *)js_alloc(rt, sizeof *c); struct bcfn *o = c->o = (struct bcfn *)js_alloc(rt, sizeof *o); c->rt = rt; c->fn = fn; c->fi = fi; c->env = env; c->largo = largo; c->casa = fi->casa; o->fn = fn; o->fi = fi; o->strict = fi->strict != 0; o->arrow = (uint8_t)arrow;
    /* 1: lo que se declara y lo que usan las funciones de dentro (arguments, ya: la tabla no puede crecer mientras se mira una) */
    nm_mete(c, rt->s_arguments);
    for (int i = 0; i < fi->nvn; i++) nm_mete(c, fi->vn[i]);
    for (int i = 0; fi->lx && i < fi->lx->nv; i++) nm_mete(c, fi->lx->v[i].name);
    jstr *suyo = !arrow && fn->t == N_FUNC && fn->str && !(fn->fl & (NF_METHOD | NF_GETTER | NF_SETTER)) ? fn->str : 0; nm_mete(c, suyo);
    for (int f = 0; f < 2; f++) { bc_mira_lista(c, fn->a, f); bc_mira_lista(c, fn->b, f); }
    if (c->mal) return BC_NO;
    c->sigue = fi->uses_args && !arrow && fi->prm_set && !fi->strict;
    const int arg_sc = !arrow && (nm_captado(c, rt->s_arguments) && c->hay_amb); if (arg_sc) o->guarda = 1;
    if (arg_sc && fi->prm_set && !fi->strict) return BC_NO;
    /* 2: los registros: parametros, variables y this */
    struct bcs *s = bc_abre(c); int np = 0, resto = -1; for (struct jn *p = fn->a; p; p = p->next) { if (p->t == N_SPREAD) resto = np; else np++; }
    if (np > 250) return BC_NO;
    o->nprm = (uint16_t)np; bc_reg(c, np); if (resto >= 0) { o->guarda = 1; o->resto = 1; }
    for (int i = 0; i < fi->nvn; i++) bc_declara(c, s, fi->vn[i], 0);
    if (suyo) { int ya = bc_en(s, suyo) != 0; for (int i = 0; fi->lx && i < fi->lx->nv; i++) ya |= fi->lx->v[i].name == suyo; if (ya) suyo = 0; else { struct bcv *v = bc_declara(c, s, suyo, 0); if (!nm_captado(c, suyo)) v->kind = BC_SUYO; } }
    if (arg_sc) bc_declara(c, s, rt->s_arguments, 0);
    const int nv0 = s->n; bc_lex(c, s, fi->lx); uint32_t na = 0; for (int i = 0; i < s->n; i++) if (nm_captado(c, s->v[i].name)) na++;
    o->deriv = (fn->fl & NF_DERIVED) != 0; o->con_sc = na || (!arrow && c->hay_this) || o->deriv; o->sc_pila = !fi->has_closure;
    if (na > 65000) return BC_NO;
    if (na) { o->fsc = (struct bcblq *)js_alloc(rt, (uint32_t)sizeof *o->fsc + na * (uint32_t)sizeof(struct jvar)); o->fsc->n = na; }
    uint32_t k = 0; int r0 = -1, nr = 0;
    for (int i = 0; i < s->n; i++) {
        struct bcv *v = &s->v[i]; if (nm_captado(c, v->name)) { v->amb = 1; v->r = (uint16_t)k; struct jvar *q = &o->fsc->v[k++]; q->name = v->name; q->kind = v->kind; q->v = jundef(); if (v->kind) q->v.u.b = VAR_VACIA; continue; }
        int j = 0; struct jn *p = fn->a; if (i < fi->nvp) for (; p; p = p->next, j++) { struct jn *x = p->t == N_ASSIGN ? p->a : p; if (p->t != N_SPREAD && x->t == N_IDENT && x->str == v->name) break; } else p = 0;
        if (p) v->r = (uint16_t)j; else { v->r = (uint16_t)bc_reg(c, 1); if (i < nv0) o->nvar++; else { if (r0 < 0) r0 = v->r; nr = v->r - r0 + 1; } }
    }
    s->mat = o->con_sc;
    if (!arrow && !o->deriv && o->usa_this) o->rthis = (uint16_t)bc_reg(c, 1); else if (arrow && o->usa_this) {
        struct scope *f = fn_scope(env); c->thisdin = f && f->callee && (f->callee->u.fn.node ? (f->callee->u.fn.node->fl & NF_DERIVED) != 0 : f->callee->u.fn.cls && (f->callee->u.fn.cls->fl & NF_DERIVED));
        if (!c->thisdin) { o->rthis = (uint16_t)bc_reg(c, 1); }
    } else o->rthis = 0xFFFF;
    if (arrow || o->deriv) { if (arrow && o->usa_this && !c->thisdin) bc_pon(c, O_THISA, o->rthis, 0, 0); if (!arrow || c->thisdin) o->rthis = 0xFFFF; o->usa_this = 0; }
    c->nvarr = c->nreg;
    /* 3: al entrar */
    if (suyo) { struct bcq q = bc_busca(c, suyo); int r = q.v->amb ? bc_reg(c, 1) : q.v->r; bc_pon(c, O_CALLEE, r, 0, 0); if (q.v->amb) bc_pon(c, O_INISC, r, q.h, q.v->r); c->nreg = c->nvarr; }
    if (arg_sc) { struct bcq q = bc_busca(c, rt->s_arguments); int r = bc_reg(c, 1); bc_pon(c, O_ARGSO, r, 0, 0); bc_pon(c, O_INISC, r, q.h, q.v->r); c->nreg = c->nvarr; }
    { int i = 0; for (struct jn *p = fn->a; p; p = p->next, i++) if (p->t == N_IDENT) { struct bcq q = bc_busca(c, p->str); if (q.v->amb) bc_pon(c, O_INISC, i, q.h, q.v->r); } }
    { int i = 0; for (struct jn *p = fn->a; p; p = p->next, i++) {
        if (p->t == N_IDENT) continue;
        if (p->t == N_SPREAD) { int r = bc_reg(c, 1); bc_pon(c, O_RESTO, r, i, 0); bc_patron(c, p->a, r, 0); }
        else if (p->t == N_ASSIGN && p->a->t == N_IDENT) { struct bcet y = BC_ET; bc_salta(c, bc_pon(c, O_JNUND, i, 0, 0), &y); bc_a(c, p->b, i); bc_aqui(c, &y); struct bcq q = bc_busca(c, p->a->str); if (q.v->amb) bc_pon(c, O_INISC, i, q.h, q.v->r); }
        else bc_patron(c, p, i, 0);
        c->nreg = c->nvarr; } }
    if (nr) s->vacio = (uint32_t)bc_pon(c, O_VACIO, r0, nr, 0);
    /* 4: el cuerpo */
    if (fn->fl & NF_EXPRBODY) { if (fn->b->line) c->linea = fn->b->line; int r = bc_expr(c, fn->b, -1); bc_pon(c, O_RET, r, 0, 0); }
    else { bc_funcs(c, fn->b); bc_sents(c, fn->b); bc_pon(c, O_RETU, 0, 0, 0); }
    if (s->vacio != ~0u && c->o->code[s->vacio].c == 0) c->o->code[s->vacio].op = O_NOP;
    if (!c->mal && c->largo == 2 && !largo) { largo = 1; goto otra; }
    if (c->mal) return BC_NO;
    bc_compacta(c); bc_suelta_nodos(c); o->nregs = (uint32_t)c->maxreg + 1; return o;
}
