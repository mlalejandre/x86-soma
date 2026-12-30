/* SOMA_1409_NEOSCRIPT: ver neo_ns.h. Aqui, leer y entender (piezas, arbol, tipos, constantes); el codigo del 68000 sale de neo_ns_gen.inc */
#include "neo_ns.h"
#include "neo_textos.h"                 /* SOMA_1424: en437 y utf8 */
static inline void ns_sin_usar(void) { (void)parte437; (void)TEX_DEF; (void)IDI; (void)IDI_N; }

#define APARTE __attribute__((noinline))
#define ANIDA_MAX 32                      /* parentesis y operaciones unas dentro de otras */
#define BLOQUE_MAX 14                     /* bloques unos dentro de otros */
#define INTEGRA_MAX 6                     /* funciones @inline unas dentro de otras */
#define OP(a, b) ((a) | (b) << 8)

/* ================================================================ lo que se maneja */
enum { T_FIN, T_NL, T_MAS, T_MENOS, T_ID, T_NUM, T_FIX, T_CAD, T_OP, T_CRUDO };
struct tok { uint8_t k; uint16_t op; uint32_t lin; int64_t v; const char *s; };                     /* s: el nombre (unico), el texto o el ensamblador */

enum { K_VOID, K_BOOL, K_U8, K_I8, K_U16, K_I16, K_U32, K_I32, K_FIX, K_LIT, K_PTR, K_ARR, K_STR, K_FUN, K_NOM, K_MAL };
struct nodo; struct sim;
struct tipo { uint8_t k, listo; struct tipo *b; struct nodo *nx; uint32_t n, tam; const char *nom; struct sim *st; struct tlis *par; };   /* b: de que; n: cuantos */
struct tlis { struct tipo *t; struct tlis *sig; };

enum { N_NUM, N_SIM, N_VAR, N_CAMPO, N_INDEX, N_DEREF, N_DIR, N_BIN, N_CMP, N_NEG, N_INV, N_NO, N_Y, N_O, N_CAST, N_LLAMA, N_COND, N_MIN, N_MAX, N_ABS, N_INTEGRA,
       N_NOMBRE, N_PUNTO, N_CAD, N_LISTA, N_COMPR, N_ARG,                    /* solo antes de entender los tipos */
       S_EXPR, S_ASIG, S_ASIGOP, S_DECL, S_SI, S_MIENTRAS, S_PARA, S_CUENTA, S_ROMPE, S_SIGUE, S_RET, S_ASM, S_NADA, S_CASO };
/* f: lo que cada uno necesite. a, b, c, d: los hijos; x: en un for, lo que avanza con el; sig: el siguiente de una lista */
struct nodo { uint8_t op, f; uint16_t arch; uint32_t lin; struct tipo *t; struct nodo *a, *b, *c, *d, *x, *sig; int64_t v; const char *s; struct sim *sim; };

enum { C_CONST, C_VAR, C_FUN, C_TIPO, C_LOCAL };
struct sim {
    const char *nom, *eti; uint8_t clase, estado, usado, rom, ext, fijo, conini;     /* eti: como se llama en el ensamblador; estado: 0 sin mirar, 1 mirandolo, 2 hecho */
    int8_t banco; uint16_t arch; uint32_t lin; int64_t dir;                    /* fijo: esta en la direccion dir */
    struct tipo *t; struct nodo *ini; struct sim *sig, *campos;                 /* campos: de una estructura (con dir = donde cae) o los parametros */
    /* las funciones */
    struct nodo *cuerpo; uint8_t integra, interr; int retorna;
    /* las locales */
    uint32_t desde, hasta, peso; int8_t reg; uint8_t entomada, enmem, asignada, primera, param; int32_t marco; struct sim *hsig;
};
struct arch { char *ruta; char *d; int n; int vista; };
struct bloq { struct bloq *sig; uint32_t n, cap; };
struct lig { const char *nom; struct sim *s; struct nodo *cte; struct lig *sig; };   /* un nombre de dentro de una funcion: su variable, o un valor fijo */

#define HASH 1024
struct ns {
    const struct deco_es *es; struct ns_res *r; int memoria, mal, depura; int nerr;
    struct bloq *mem; const char **ho[HASH]; uint32_t dummy;
    struct sim *glob[HASH], *orden, **cola;                                      /* todos los de fuera, y en el orden en que se escribieron */
    struct arch *arc; uint32_t arc_n; uint16_t a;                                /* a: el archivo que se mira */
    struct tok *t, *tfin; uint32_t lin; int prof, bloque, integrando;
    struct tx sal, cue, pre;                                                     /* sal: lo que sale; cue: el cuerpo de la funcion; pre: lo de arriba (los include) */
    struct sim *fun, *loc; struct lig *amb; struct nodo *cab; struct tipo *ret; struct sim *retv; int retorna;
    int64_t vueltas;                                                             /* lo que se lleva calculado al compilar */
    uint32_t etq, pos; struct cads { const char *s; uint32_t n, id; struct cads *sig; } *cads;
    struct gen *g; int cambia;
};
static struct tipo TV = { .k = K_VOID, .listo = 1 }, TB = { .k = K_BOOL, .listo = 1, .tam = 1 }, TU8 = { .k = K_U8, .listo = 1, .tam = 1 }, TI8 = { .k = K_I8, .listo = 1, .tam = 1 }, TU16 = { .k = K_U16, .listo = 1, .tam = 2 },
    TI16 = { .k = K_I16, .listo = 1, .tam = 2 }, TU32 = { .k = K_U32, .listo = 1, .tam = 4 }, TI32 = { .k = K_I32, .listo = 1, .tam = 4 }, TFIX = { .k = K_FIX, .listo = 1, .tam = 4 }, TLIT = { .k = K_LIT, .listo = 1, .tam = 2 }, TMAL = { .k = K_MAL, .listo = 1, .tam = 2 };

/* ---------------------------------------------------------------- memoria: se pide y se suelta toda al final */
static void *nuevo(struct ns *e, uint32_t n)
{
    n = (n + 7u) & ~7u;
    if (!e->mem || e->mem->n + n > e->mem->cap) {
        uint32_t c = n > 65000u ? n : 65000u; struct bloq *b = (struct bloq *)deco_alloc(c + (uint32_t)sizeof *b);
        if (!b) { static uint64_t nada[64]; e->memoria = 1; dzero(nada, sizeof nada); return n <= sizeof nada ? nada : 0; }
        b->sig = e->mem; b->n = 0; b->cap = c; e->mem = b;
    }
    uint8_t *p = (uint8_t *)(e->mem + 1) + e->mem->n; e->mem->n += n; dzero(p, n); return p;
}
struct uni { struct uni *sig; char s[1]; };                                       /* los nombres, una vez cada uno: se comparan por direccion */
static const char *unico(struct ns *e, const char *s, uint32_t n)
{
    uint32_t h = 2166136261u; for (uint32_t i = 0; i < n; i++) { h ^= (uint8_t)s[i]; h *= 16777619u; }
    h %= HASH; struct uni **p = (struct uni **)&e->ho[h];
    for (struct uni *u = *p; u; u = u->sig) { uint32_t i = 0; while (i < n && u->s[i] == s[i] && u->s[i]) i++; if (i == n && !u->s[n]) return u->s; }
    struct uni *u = (struct uni *)nuevo(e, (uint32_t)sizeof *u + n); if (!u) return ""; dmov(u->s, s, n); u->s[n] = 0; u->sig = *p; *p = u; return u->s;
}
static const char *U(struct ns *e, const char *s) { return unico(e, s, dl(s)); }

/* ---------------------------------------------------------------- los errores */
static APARTE void err4(struct ns *e, uint16_t a, uint32_t lin, const char *x, const char *y, const char *z, const char *w)
{
    e->mal = 1; if (e->nerr >= NENS_ERR_MAX) { e->nerr++; return; }
    struct tx *t = &e->r->err; if (a < e->arc_n) tx_pon(t, e->arc[a].ruta); if (lin) { tx_pon(t, ", l\303\255nea "); tx_num(t, lin); } tx_pon(t, ": "); tx_pon(t, x); if (y) tx_pon(t, y); if (z) tx_pon(t, z); if (w) tx_pon(t, w); tx_c(t, '\n'); e->nerr++;
}
static void err3(struct ns *e, const char *x, const char *y, const char *z) { err4(e, e->a, e->lin, x, y, z, 0); }
static void err1(struct ns *e, const char *x) { err4(e, e->a, e->lin, x, 0, 0, 0); }
static void errn(struct ns *e, const struct nodo *n, const char *x, const char *y, const char *z) { if (n) { e->a = n->arch; e->lin = n->lin; } err4(e, e->a, e->lin, x, y, z, 0); }

/* ================================================================ las piezas */
static int letra(int c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c >= 0x80; }
static int cifra(int c) { return c >= '0' && c <= '9'; }
static int hexa(int c) { return cifra(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
struct lista_t { struct tok *d; uint32_t n, cap; };
static void mete(struct ns *e, struct lista_t *l, int k, int op, uint32_t lin, int64_t v, const char *s)
{
    if (l->n >= l->cap) { uint32_t c = l->cap ? l->cap * 2 : 1024; struct tok *d = (struct tok *)deco_alloc(c * (uint32_t)sizeof *d); if (!d) { e->memoria = 1; return; } if (l->d) { dmov(d, l->d, l->n * (uint32_t)sizeof *d); deco_free(l->d); } l->d = d; l->cap = c; }
    struct tok *t = &l->d[l->n++]; t->k = (uint8_t)k; t->op = (uint16_t)op; t->lin = lin; t->v = v; t->s = s;
}
static APARTE void piezas(struct ns *e, const char *p, struct lista_t *l)
{
    uint32_t lin = 1; int sang[BLOQUE_MAX * 4], ns = 0, par = 0; sang[0] = 0;
    for (;;) {                                                                  /* una linea */
        const char *ini = p; int s = 0; while (*p == ' ' || *p == '\t') { s = *p == '\t' ? (s / 4 + 1) * 4 : s + 1; p++; }
        (void)ini; e->lin = lin;
        if (*p == '#' || *p == '\r' || *p == '\n') { while (*p && *p != '\n') p++; if (*p) { p++; lin++; continue; } }
        if (!*p) break;
        if (s > sang[ns]) { if (ns + 1 >= BLOQUE_MAX * 4) { err1(e, "demasiados bloques unos dentro de otros"); return; } sang[++ns] = s; mete(e, l, T_MAS, 0, lin, 0, 0); }
        else { while (ns && s < sang[ns]) { ns--; mete(e, l, T_MENOS, 0, lin, 0, 0); } if (s != sang[ns]) { err1(e, "los espacios del principio no coinciden con ning\303\272n bloque de arriba"); if (ns) sang[ns] = s; } }
        uint32_t de = l->n;
        while (*p && !(*p == '\n' && !par)) {
            int c = (uint8_t)*p;
            if (c == '\n') { p++; lin++; e->lin = lin; continue; }
            if (c == ' ' || c == '\t' || c == '\r') { p++; continue; }
            if (c == '#') { while (*p && *p != '\n') p++; continue; }
            if (c == '\\' && (p[1] == '\n' || (p[1] == '\r' && p[2] == '\n'))) { p += p[1] == '\r' ? 3 : 2; lin++; continue; }
            if (letra(c)) { const char *q = p; while (letra((uint8_t)*p) || cifra(*p)) p++; if (p - q > 60) { err1(e, "ese nombre es demasiado largo"); p = q + 1; while (letra((uint8_t)*p) || cifra(*p)) p++; mete(e, l, T_ID, 0, lin, 0, U(e, "_")); continue; } mete(e, l, T_ID, 0, lin, 0, unico(e, q, (uint32_t)(p - q))); continue; }
            if (cifra(c) || (c == '.' && cifra(p[1])) || (c == '$' && hexa(p[1]) >= 0)) {
                int64_t v = 0; int base = 10;
                if (c == '$') { base = 16; p++; } else if (c == '0' && (p[1] | 32) == 'x') { base = 16; p += 2; } else if (c == '0' && (p[1] | 32) == 'b') { base = 2; p += 2; }
                for (int h; *p == '_' || ((h = hexa(*p)) >= 0 && h < base); p++) if (*p != '_') { h = hexa(*p); v = v * base + h; if (v > 0xFFFFFFFFll) { err1(e, "ese n\303\272mero no cabe en 32 bits"); v = 0; } }
                if (base == 10 && *p == '.' && !letra((uint8_t)p[1]) && p[1] != '.') { int64_t f = 0, d = 1; for (p++; cifra(*p); p++) if (d < 100000000) { f = f * 10 + (*p - '0'); d *= 10; } if (v > 32767) { err1(e, "un n\303\272mero con decimales va de -32768 a 32767"); v = 0; } mete(e, l, T_FIX, 0, lin, (v << 16) + ((f << 16) + d / 2) / d, 0); }
                else mete(e, l, T_NUM, 0, lin, v, 0);
                if (letra((uint8_t)*p)) { err1(e, "hay letras pegadas a un n\303\272mero"); while (letra((uint8_t)*p) || cifra(*p)) p++; }
                continue;
            }
            if (c == '"' || c == '\'') {
                struct tx t, t2; dzero(&t, sizeof t); dzero(&t2, sizeof t2); int q = c; p++;
                while (*p && *p != q && *p != '\n') { int h = (uint8_t)*p++; if (h == '\\') { int m = *p ? *p++ : 0; if (m == 'n') h = 10; else if (m == 'x') { int a = hexa(p[0]), b = a >= 0 ? hexa(p[1]) : -1; if (b < 0) { err1(e, "\\x lleva dos cifras hexadecimales"); a = b = 0; } else p += 2; h = a * 16 + b; if (!h) { err1(e, "un texto no puede llevar un 0 dentro: usa una lista de n\303\272meros"); h = ' '; } } else h = m; } else if (h >= 0x80) { const char *z = p - 1; uint32_t u = utf8(&z); if (z > p - 1 && u >= 0x80) { tx_c(&t2, (char)h); while (p < z) tx_c(&t2, *p++); h = en437(u); tx_c(&t, (char)h); continue; } } tx_c(&t, (char)h); tx_c(&t2, (char)h); }
                if (*p != q) err1(e, "a ese texto le faltan las comillas del final"); else p++;
                /* SOMA_1424_NEOGEO_RAPIDO: las letras con tilde del fuente (UTF-8) pasan a las de la consola. Detras del texto, tras su cero, va tal como se escribio: para los nombres de archivo */
                char *d = (char *)nuevo(e, t.n + t2.n + 2); if (d) { if (t.d) dmov(d, t.d, t.n); d[t.n] = 0; if (t2.d) dmov(d + t.n + 1, t2.d, t2.n); d[t.n + 1 + t2.n] = 0; } if (t2.err) e->memoria = 1; tx_libera(&t2); mete(e, l, T_CAD, 0, lin, t.n, d); if (t.err) e->memoria = 1; tx_libera(&t); continue;
            }
            static const char *const D[] = { "==", "!=", "<=", ">=", "<<", ">>", "//", "**", "->", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", 0 };
            int k = 0; for (; D[k]; k++) if (p[0] == D[k][0] && p[1] == D[k][1]) break;
            if (D[k]) { int o = OP(p[0], p[1]); p += 2; if (*p == '=' && (o == OP('<', '<') || o == OP('>', '>') || o == OP('/', '/'))) { o |= 0x8000; p++; } mete(e, l, T_OP, o, lin, 0, 0); continue; }
            int bien = 0; for (const char *q = "+-*/%&|^~<>=()[]{}.,:@"; *q; q++) if (*q == c) bien = 1;
            if (!bien) { char m[4] = { (char)c, 0, 0, 0 }; err3(e, "no entiendo este s\303\255mbolo: ", m, 0); p++; continue; }
            if (c == '(' || c == '[' || c == '{') par++;
            if ((c == ')' || c == ']' || c == '}') && par) par--;
            mete(e, l, T_OP, c, lin, 0, 0); p++;
        }
        if (par) { err1(e, "falta cerrar un par\303\251ntesis o un corchete"); par = 0; }
        if (l->n == de) { if (!*p) break; p++; lin++; continue; }
        int es_asm = l->n - de == 2 && l->d[de].k == T_ID && l->d[de].s == U(e, "asm") && l->d[de + 1].k == T_OP && l->d[de + 1].op == ':';
        mete(e, l, T_NL, 0, lin, 0, 0);
        if (*p) { p++; lin++; }
        if (es_asm) {                                                           /* lo de dentro, tal cual, hasta que vuelva a la sangria de antes */
            const char *q = p, *fin = p; uint32_t l0 = lin, ln = lin;
            while (*q) { const char *z = q; int w = 0; while (*z == ' ' || *z == '\t') { w = *z == '\t' ? (w / 4 + 1) * 4 : w + 1; z++; } int vacia = *z == '\n' || *z == '\r' || !*z; if (!vacia && w <= s) break; while (*z && *z != '\n') z++; if (*z) z++; ln++; q = z; if (!vacia) { fin = z; lin = ln; } }
            char *d = (char *)nuevo(e, (uint32_t)(fin - p) + 1); if (d) dmov(d, p, (uint32_t)(fin - p));
            mete(e, l, T_CRUDO, 0, l0, 0, d); p = fin;
        }
        if (e->memoria) return;
    }
    while (ns-- > 0) mete(e, l, T_MENOS, 0, lin, 0, 0);
    mete(e, l, T_FIN, 0, lin, 0, 0);
}

/* ================================================================ el arbol */
static struct nodo *nn(struct ns *e, int op, struct nodo *a, struct nodo *b)
{
    struct nodo *n = (struct nodo *)nuevo(e, sizeof *n); n->op = (uint8_t)op; n->a = a; n->b = b; n->lin = e->lin; n->arch = e->a; return n;
}
static struct nodo *nnum(struct ns *e, int64_t v, struct tipo *t) { struct nodo *n = nn(e, N_NUM, 0, 0); n->v = v; n->t = t; return n; }
static struct nodo *nmal(struct ns *e) { return nnum(e, 0, &TMAL); }
static struct tipo *ntipo(struct ns *e, int k, struct tipo *b) { struct tipo *t = (struct tipo *)nuevo(e, sizeof *t); t->k = (uint8_t)k; t->b = b; return t; }
static struct tipo *ptr_a(struct ns *e, struct tipo *b) { struct tipo *t = ntipo(e, K_PTR, b); t->tam = 4; t->listo = 1; return t; }

static void avanza(struct ns *e) { if (e->t < e->tfin) e->t++; e->lin = e->t->lin; }
static int es_op(struct ns *e, int o) { return e->t->k == T_OP && e->t->op == o; }
static int es_pal(struct ns *e, const char *s) { return e->t->k == T_ID && dig(e->t->s, s); }
static int si_op(struct ns *e, int o) { if (!es_op(e, o)) return 0; avanza(e); return 1; }
static int si_pal(struct ns *e, const char *s) { if (!es_pal(e, s)) return 0; avanza(e); return 1; }
static int pide_op(struct ns *e, int o, const char *que) { if (si_op(e, o)) return 1; if (!e->mal) err3(e, "aqu\303\255 falta ", que, 0); return 0; }
static const char *const PALABRAS[] = { "def", "struct", "enum", "if", "elif", "else", "while", "for", "in", "return", "break", "continue", "pass", "and", "or", "not", "import", "from", "include", "const", "True", "False", "None", "at", "asm", "match", "case", "extern", "global", "ptr", "func", 0 };
static int reservada(const char *s) { for (int i = 0; PALABRAS[i]; i++) if (dig(PALABRAS[i], s)) return 1; return 0; }
static const char *pide_nombre(struct ns *e, const char *que)
{
    if (e->t->k != T_ID || reservada(e->t->s)) { if (!e->mal) err3(e, "aqu\303\255 va ", que, e->t->k == T_ID ? " (esa palabra es del lenguaje)" : 0); return 0; }
    const char *s = e->t->s; avanza(e); return s;
}
static struct nodo *expr(struct ns *e);
static const struct { const char *n; struct tipo *t; } BASICOS[] = { { "bool", &TB }, { "u8", &TU8 }, { "i8", &TI8 }, { "u16", &TU16 }, { "i16", &TI16 }, { "u32", &TU32 }, { "i32", &TI32 }, { "fix", &TFIX }, { "fix16", &TFIX }, { 0, 0 } };
static struct tipo *basico(const char *s) { for (int i = 0; BASICOS[i].n; i++) if (dig(BASICOS[i].n, s)) return BASICOS[i].t; return 0; }
static struct tipo *tipo_(struct ns *e)
{
    struct tipo *t = 0;
    if (++e->prof > ANIDA_MAX) { err1(e, "ese tipo es demasiado complicado"); e->prof--; return &TMAL; }
    if (si_pal(e, "ptr")) { if (pide_op(e, '[', "[ (como en ptr[u16])")) { t = ptr_a(e, tipo_(e)); pide_op(e, ']', "]"); } }
    else if (si_pal(e, "func")) {
        t = ntipo(e, K_FUN, &TV); t->tam = 4; t->listo = 1; struct tlis **z = &t->par;
        if (si_op(e, '(')) { while (!es_op(e, ')') && !e->mal) { struct tlis *x = (struct tlis *)nuevo(e, sizeof *x); x->t = tipo_(e); *z = x; z = &x->sig; if (!si_op(e, ',')) break; } pide_op(e, ')', ")"); }
        if (si_op(e, OP('-', '>'))) t->b = tipo_(e);
    } else { const char *s = pide_nombre(e, "un tipo (u8, i16, fix, el nombre de una estructura...)"); if (s && !(t = basico(s))) { t = ntipo(e, K_NOM, 0); t->nom = s; } }
    if (!t) t = &TMAL;
    if (es_op(e, '[')) {                                                        /* u8[4][8]: 4 filas de 8 */
        struct tipo *d[4]; int n = 0;
        while (si_op(e, '[')) { struct tipo *x = ntipo(e, K_ARR, 0); if (!es_op(e, ']')) x->nx = expr(e); pide_op(e, ']', "]"); if (n < 4) d[n++] = x; else if (!e->mal) err1(e, "como mucho, cuatro dimensiones"); }
        while (n--) { d[n]->b = t; t = d[n]; }
    }
    e->prof--; return t;
}
static struct nodo *args(struct ns *e, int fin)
{
    struct nodo *l = 0, **z = &l;
    while (!es_op(e, fin) && !e->mal) {
        struct nodo *n;
        if (e->t->k == T_ID && e->t[1].k == T_OP && e->t[1].op == '=') { n = nn(e, N_ARG, 0, 0); n->s = e->t->s; avanza(e); avanza(e); n->a = expr(e); }
        else { n = nn(e, N_ARG, 0, 0); n->a = expr(e); }
        *z = n; z = &n->sig; if (!si_op(e, ',')) break;
    }
    pide_op(e, fin, fin == ')' ? ")" : "]"); return l;
}
static struct nodo *uno(struct ns *e)
{
    struct nodo *n; uint32_t lin = e->lin;
    if (e->t->k == T_NUM) { n = nnum(e, e->t->v, &TLIT); avanza(e); }
    else if (e->t->k == T_FIX) { n = nnum(e, e->t->v, &TFIX); avanza(e); }
    else if (e->t->k == T_CAD) { n = nn(e, N_CAD, 0, 0); n->s = e->t->s; n->v = e->t->v; avanza(e); while (e->t->k == T_CAD) { const char *c1 = n->s + n->v + 1, *c2 = e->t->s + e->t->v + 1; uint32_t l1 = dl(c1), l2 = dl(c2); char *d = (char *)nuevo(e, (uint32_t)(n->v + e->t->v) + l1 + l2 + 2); if (!d) break; dmov(d, n->s, (uint32_t)n->v); dmov(d + n->v, e->t->s, (uint32_t)e->t->v); d[n->v + e->t->v] = 0; dmov(d + n->v + e->t->v + 1, c1, l1); dmov(d + n->v + e->t->v + 1 + l1, c2, l2 + 1); n->s = d; n->v += e->t->v; avanza(e); } }
    else if (si_pal(e, "True")) n = nnum(e, 1, &TB);
    else if (si_pal(e, "False")) n = nnum(e, 0, &TB);
    else if (si_pal(e, "None")) n = nnum(e, 0, ptr_a(e, &TV));
    else if (es_pal(e, "ptr")) { struct tipo *t = tipo_(e); pide_op(e, '(', "( (como en ptr[u16](0x400000))"); n = nn(e, N_CAST, expr(e), 0); n->t = t; pide_op(e, ')', ")"); }
    else if (e->t->k == T_ID && !reservada(e->t->s)) { n = nn(e, N_NOMBRE, 0, 0); n->s = e->t->s; avanza(e); }
    else if (si_op(e, '(')) { n = expr(e); pide_op(e, ')', ")"); }
    else if (si_op(e, '[')) {
        n = nn(e, N_LISTA, 0, 0);
        if (!es_op(e, ']')) {
            struct nodo *p = expr(e);
            if (si_pal(e, "for")) {
                n->op = N_COMPR; n->a = p; n->s = pide_nombre(e, "un nombre"); if (!si_pal(e, "in") && !e->mal) err1(e, "aqu\303\255 falta in");
                if (!si_pal(e, "range") && !e->mal) err1(e, "una lista calculada recorre un range(...)");
                if (pide_op(e, '(', "(")) n->b = args(e, ')');
            } else { n->a = p; while (si_op(e, ',')) { if (es_op(e, ']')) break; p->sig = expr(e); p = p->sig; if (e->mal) break; } }
        }
        pide_op(e, ']', "]");
    } else { if (!e->mal) err1(e, e->t->k == T_NL || e->t->k == T_FIN ? "la l\303\255nea se acaba antes de tiempo: aqu\303\255 falta un valor" : "aqu\303\255 esperaba un valor"); return nmal(e); }
    n->lin = lin;
    while (!e->mal) {
        if (si_op(e, '.')) { struct nodo *m = nn(e, N_PUNTO, n, 0); m->s = e->t->k == T_ID ? e->t->s : 0; if (!m->s) { err1(e, "detr\303\241s del punto va el nombre de un campo"); return nmal(e); } avanza(e); n = m; }
        else if (si_op(e, '[')) { struct nodo *m = nn(e, N_INDEX, n, 0); m->b = expr(e); pide_op(e, ']', "]"); n = m; }
        else if (si_op(e, '(')) { struct nodo *m = nn(e, N_LLAMA, n, 0); m->b = args(e, ')'); n = m; }
        else break;
    }
    return n;
}
static struct nodo *unario(struct ns *e)
{
    int op = 0;
    if (++e->prof > ANIDA_MAX) { if (!e->mal) err1(e, "demasiadas cosas unas dentro de otras: s\303\241calo a una variable"); e->prof--; return nmal(e); }
    struct nodo *n;
    if (es_op(e, '-')) op = N_NEG; else if (es_op(e, '~')) op = N_INV; else if (es_op(e, '&')) op = N_DIR; else if (es_op(e, '+')) op = 255; else if (es_op(e, '*')) op = N_DEREF;
    if (op) { avanza(e); n = unario(e); if (op != 255) n = nn(e, op, n, 0); } else n = uno(e);
    e->prof--; return n;
}
/* las prioridades de Python: | ^ & (<< >>) (+ -) (* / // %) */
static int prio(int o) { switch (o) { case '|': return 1; case '^': return 2; case '&': return 3; case OP('<', '<'): case OP('>', '>'): return 4; case '+': case '-': return 5; case '*': case '/': case '%': case OP('/', '/'): return 6; default: return 0; } }
static int cod(int o) { return o == OP('<', '<') ? 'L' : o == OP('>', '>') ? 'R' : o == OP('/', '/') ? 'D' : o; }
static struct nodo *bin(struct ns *e, int min)
{
    struct nodo *a = unario(e); int k = 0;
    for (;;) {
        int o = e->t->k == T_OP ? e->t->op : 0, p = o & 0x8000 ? 0 : prio(o); if (!p || p < min || e->mal) return a;
        if (++k > 400) { err1(e, "esa cuenta es demasiado larga"); return nmal(e); }
        avanza(e); if (++e->prof > ANIDA_MAX) { err1(e, "demasiadas cosas unas dentro de otras: s\303\241calo a una variable"); e->prof--; return nmal(e); }
        struct nodo *b = bin(e, p + 1); e->prof--; a = nn(e, N_BIN, a, b); a->v = cod(o);
    }
}
static int llama_ahi(const struct nodo *n) { for (; n; n = n->sig) if (n->op == N_LLAMA || (n->a && llama_ahi(n->a)) || (n->b && llama_ahi(n->b)) || (n->c && llama_ahi(n->c))) return 1; return 0; }
static struct nodo *compara(struct ns *e)
{
    struct nodo *a = bin(e, 1), *r = 0;
    for (;;) {
        int o = e->t->k == T_OP ? e->t->op : 0, c = o == OP('=', '=') ? 'e' : o == OP('!', '=') ? 'n' : o == '<' ? '<' : o == '>' ? '>' : o == OP('<', '=') ? 'l' : o == OP('>', '=') ? 'g' : 0;
        if (!c || e->mal) return r ? r : a;
        if (r && llama_ahi(a)) err1(e, "en a < f() < b la funci\303\263n se llamar\303\255a dos veces: guarda antes lo que devuelve");
        avanza(e); struct nodo *b = bin(e, 1), *x = nn(e, N_CMP, a, b); x->v = c; r = r ? nn(e, N_Y, r, x) : x; a = b;       /* 0 <= x < 10, como en Python */
    }
}
static struct nodo *niega(struct ns *e) { int k = 0; while (si_pal(e, "not")) k++; struct nodo *n = compara(e); return k & 1 ? nn(e, N_NO, n, 0) : k ? nn(e, N_NO, nn(e, N_NO, n, 0), 0) : n; }
static struct nodo *y_(struct ns *e) { struct nodo *a = niega(e); int k = 0; while (!e->mal && si_pal(e, "and")) { a = nn(e, N_Y, a, niega(e)); if (++k > ANIDA_MAX) { err1(e, "demasiadas condiciones seguidas"); break; } } return a; }
static struct nodo *o_(struct ns *e) { struct nodo *a = y_(e); int k = 0; while (!e->mal && si_pal(e, "or")) { a = nn(e, N_O, a, y_(e)); if (++k > ANIDA_MAX) { err1(e, "demasiadas condiciones seguidas"); break; } } return a; }
static struct nodo *expr(struct ns *e)
{
    if (++e->prof > ANIDA_MAX) { if (!e->mal) err1(e, "demasiadas cosas unas dentro de otras: s\303\241calo a una variable"); e->prof--; return nmal(e); }
    struct nodo *a = o_(e);
    if (!e->mal && si_pal(e, "if")) { struct nodo *c = o_(e); if (!si_pal(e, "else") && !e->mal) err1(e, "a este if le falta su else"); struct nodo *n = nn(e, N_COND, c, a); n->c = expr(e); a = n; }
    e->prof--; return a;
}

/* ---------------------------------------------------------------- lo que se hace */
static struct nodo *bloque(struct ns *e);
static void a_otra(struct ns *e)                                                 /* tras un error: a la linea siguiente (y si abre un bloque, detras de el) */
{
    while (e->t->k != T_NL && e->t->k != T_FIN) avanza(e);
    if (e->t->k == T_NL) avanza(e);
    if (e->t->k == T_CRUDO) avanza(e);
    if (e->t->k == T_MAS) { int n = 0; do { if (e->t->k == T_MAS) n++; if (e->t->k == T_MENOS) n--; avanza(e); } while (n && e->t->k != T_FIN); }
}
static int fin_linea(struct ns *e) { if (e->mal) return 0; if (e->t->k == T_NL) { avanza(e); return 1; } if (e->t->k == T_FIN) return 1; err1(e, "sobra esto al final de la l\303\255nea"); return 0; }
static APARTE struct nodo *simple(struct ns *e)                                  /* una orden de una linea, sin el final */
{
    struct nodo *n;
    if (si_pal(e, "pass")) return nn(e, S_NADA, 0, 0);
    if (si_pal(e, "break")) return nn(e, S_ROMPE, 0, 0);
    if (si_pal(e, "continue")) return nn(e, S_SIGUE, 0, 0);
    if (si_pal(e, "return")) { n = nn(e, S_RET, 0, 0); if (e->t->k != T_NL && e->t->k != T_FIN) n->a = expr(e); return n; }
    if (si_pal(e, "global")) { do pide_nombre(e, "el nombre de una variable"); while (si_op(e, ',')); return nn(e, S_NADA, 0, 0); }
    if (e->t->k == T_ID && !reservada(e->t->s) && e->t[1].k == T_OP && e->t[1].op == ':') {
        n = nn(e, S_DECL, 0, 0); n->s = e->t->s; avanza(e); avanza(e); n->t = tipo_(e); if (si_op(e, '=')) n->a = expr(e); return n;
    }
    struct nodo *a = expr(e); int o = e->t->k == T_OP ? e->t->op : 0, c = 0; n = 0;
    if (o == '=') { avanza(e); n = nn(e, S_ASIG, a, expr(e)); if (es_op(e, '=') && !e->mal) err1(e, "una asignaci\303\263n por l\303\255nea"); return n; }
    if (o & 0x8000) c = cod(o & 0x7FFF); else if ((o >> 8) == '=' && (o & 255) != '=' && (o & 255) != '!' && (o & 255) != '<' && (o & 255) != '>') c = o & 255;
    if (c) { avanza(e); n = nn(e, S_ASIGOP, a, expr(e)); n->v = c; return n; }
    return nn(e, S_EXPR, a, 0);
}
static struct nodo *orden(struct ns *e)
{
    struct nodo *n = 0; e->mal = 0; e->prof = 0;
    if (e->t->k == T_MAS) { err1(e, "esta l\303\255nea est\303\241 m\303\241s adentro que la de arriba, y la de arriba no abre ning\303\272n bloque"); avanza(e); int k = 1; while (k && e->t->k != T_FIN) { if (e->t->k == T_MAS) k++; if (e->t->k == T_MENOS) k--; avanza(e); } return nn(e, S_NADA, 0, 0); }
    if (si_pal(e, "if")) {
        n = nn(e, S_SI, expr(e), 0); n->b = bloque(e); struct nodo *u = n;
        while (es_pal(e, "elif")) { avanza(e); e->mal = 0; struct nodo *m = nn(e, S_SI, expr(e), 0); m->b = bloque(e); u->c = m; u = m; }
        if (si_pal(e, "else")) u->c = bloque(e);
        return n;
    }
    if (si_pal(e, "while")) { n = nn(e, S_MIENTRAS, expr(e), 0); n->b = bloque(e); return n; }
    if (si_pal(e, "for")) {                                                      /* f: 0 range, 1 una tabla, 2 enumerate */
        n = nn(e, S_PARA, 0, 0); n->s = pide_nombre(e, "un nombre"); const char *otro = 0; if (si_op(e, ',')) otro = pide_nombre(e, "otro nombre");
        if (!si_pal(e, "in") && !e->mal) err1(e, "a este for le falta in");
        if (!otro && es_pal(e, "range")) { avanza(e); if (pide_op(e, '(', "(")) n->a = args(e, ')'); int k = 0; for (struct nodo *x = n->a; x; x = x->sig) k++; if (!e->mal && (k < 1 || k > 3)) err1(e, "range lleva de uno a tres n\303\272meros"); }
        else if (otro) { n->f = 2; if (!si_pal(e, "enumerate") && !e->mal) err1(e, "con dos nombres se usa enumerate(tabla)"); if (pide_op(e, '(', "(")) { n->a = expr(e); pide_op(e, ')', ")"); } struct nodo *i = nn(e, N_NOMBRE, 0, 0); i->s = n->s; n->c = i; n->s = otro; }
        else { n->f = 1; n->a = expr(e); }
        n->b = bloque(e); return n;
    }
    if (si_pal(e, "match")) {
        n = nn(e, S_CASO, expr(e), 0); if (!pide_op(e, ':', "dos puntos") || !fin_linea(e) || e->t->k != T_MAS) { if (!e->mal) err1(e, "detr\303\241s de match van los case, m\303\241s adentro"); a_otra(e); return n; }
        avanza(e); struct nodo **z = &n->b;
        while (e->t->k != T_MENOS && e->t->k != T_FIN) {
            e->mal = 0; if (!si_pal(e, "case")) { err1(e, "dentro de match solo van case"); a_otra(e); continue; }
            struct nodo *c = nn(e, S_CASO, 0, 0), **y = &c->a; if (es_pal(e, "_")) { avanza(e); c->f = 1; } else do { *y = bin(e, 2); y = &(*y)->sig; } while (!e->mal && si_op(e, '|'));
            c->b = bloque(e); *z = c; z = &c->sig;
        }
        if (e->t->k == T_MENOS) avanza(e);
        return n;
    }
    if (es_pal(e, "asm")) { n = nn(e, S_ASM, 0, 0); n->s = ""; avanza(e); if (!pide_op(e, ':', "dos puntos") || !fin_linea(e)) { a_otra(e); return n; } if (e->t->k == T_CRUDO) { n->s = e->t->s; n->v = e->t->lin; avanza(e); } else n->s = ""; return n; }
    if (e->t->k == T_ID && (dig(e->t->s, "def") || dig(e->t->s, "struct") || dig(e->t->s, "enum") || dig(e->t->s, "import"))) err1(e, "eso va fuera de las funciones, sin espacios delante");
    if (es_pal(e, "else") || es_pal(e, "elif")) err1(e, "este else no tiene su if (mira los espacios del principio)");
    n = e->mal ? nn(e, S_NADA, 0, 0) : simple(e); if (!fin_linea(e)) a_otra(e);
    return n;
}
static struct nodo *bloque(struct ns *e)                                         /* desde los dos puntos: en la misma linea o debajo, mas adentro */
{
    struct nodo *l = 0, **z = &l;
    if (e->mal || !pide_op(e, ':', "dos puntos")) { a_otra(e); return nn(e, S_NADA, 0, 0); }
    if (e->t->k != T_NL) { l = simple(e); if (!fin_linea(e)) a_otra(e); return l; }
    avanza(e);
    if (e->t->k != T_MAS) { err1(e, "aqu\303\255 falta el bloque: lo de dentro va con espacios delante (o pon pass)"); e->mal = 0; return nn(e, S_NADA, 0, 0); }
    avanza(e);
    if (++e->bloque > BLOQUE_MAX) { err1(e, "demasiados bloques unos dentro de otros"); e->t = e->tfin; e->bloque--; return nn(e, S_NADA, 0, 0); }
    while (e->t->k != T_MENOS && e->t->k != T_FIN && !e->memoria) { *z = orden(e); z = &(*z)->sig; e->mal = 0; }
    if (e->t->k == T_MENOS) avanza(e);
    e->bloque--; return l ? l : nn(e, S_NADA, 0, 0);
}

/* ---------------------------------------------------------------- lo de fuera */
static uint32_t hdir(const char *s) { return (uint32_t)(((uintptr_t)s >> 3) * 2654435761u) % HASH; }
static struct sim *global_de(struct ns *e, const char *n, int todo);
static struct sim *global(struct ns *e, const char *n) { return global_de(e, n, 0); }
/* SOMA_1423_NEOGEO_GENEROS: el motor no ve los nombres del codigo de uno. Si no, llamar "marca" a una variable tuya cambiaba lo que hacia el motor con las suyas */
static int del_motor(const struct ns *e, uint16_t a) { const char *r = a < e->arc_n ? e->arc[a].ruta : 0; static const char M[] = "motor/"; if (!r) return 0; for (int i = 0; i < 6; i++) if (r[i] != M[i]) return 0; return 1; }
static int del_autor(const struct ns *e, uint16_t a) { const char *r = a < e->arc_n ? e->arc[a].ruta : 0; static const char M[] = "salida/"; if (!r || del_motor(e, a)) return 0; for (int i = 0; i < 7; i++) if (r[i] != M[i]) return 1; return 0; }
static struct sim *global_de(struct ns *e, const char *n, int todo) { for (struct sim *s = e->glob[hdir(n)]; s; s = s->hsig) if (s->nom == n) return !todo && e->fun && !s->fijo && del_autor(e, s->arch) && del_motor(e, e->a) ? 0 : s; return 0; }
static struct sim *declara(struct ns *e, const char *n, int clase, uint32_t lin)
{
    struct sim *s = global_de(e, n, 1);
    if (s) { char b[24]; struct tx t; dzero(&t, sizeof t); tx_num(&t, s->lin); dcp(b, t.d ? t.d : "", sizeof b); tx_libera(&t); if (!s->fijo || s->lin) err4(e, e->a, lin, "ese nombre ya est\303\241 usado: ", n, ", en la l\303\255nea ", b); }
    if (basico(n) && !e->mal) err3(e, "ese nombre es el de un tipo: ", n, 0);
    s = (struct sim *)nuevo(e, sizeof *s); s->nom = n; s->clase = (uint8_t)clase; s->lin = lin; s->arch = e->a; s->banco = -1; s->reg = -1;
    /* los nombres que no pueden ser etiquetas (registros y funciones del ensamblador), con un _ detras */
    static const char *const M[] = { "a", "b", "c", "d", "e", "h", "l", "i", "r", "af", "bc", "de", "hl", "ix", "iy", "sp", "pc", "sr", "ccr", "usp", "nz", "z", "nc", "po", "pe", "p", "m", "banco", "alto", "bajo", "definido", "color", "ancho", "altura", "casillas", "tamano", "existe", "ixh", "ixl", "iyh", "iyl", 0 };
    int raro = 0; for (int i = 0; M[i]; i++) if (dig(M[i], n)) raro = 1;
    uint32_t k = dl(n); if (k == 2 && ((n[0] | 32) == 'a' || (n[0] | 32) == 'd') && cifra(n[1])) raro = 1;
    char o[132]; uint32_t j = 0; for (const char *q = n; *q && j < 120; q++) { if ((uint8_t)*q < 0x80) o[j++] = *q; else { static const char H[] = "0123456789ABCDEF"; o[j++] = '_'; o[j++] = H[(uint8_t)*q >> 4]; o[j++] = H[*q & 15]; } }      /* n con tilde */
    char mi[4] = { 0 }; if (k <= 3) { for (uint32_t i = 0; i < k; i++) mi[i] = (char)(n[i] >= 'A' && n[i] <= 'Z' ? n[i] + 32 : n[i]); for (int i = 0; M[i]; i++) if (dig(M[i], mi)) raro = 1; }
    if (raro) o[j++] = '_';
    s->eti = unico(e, o, j);
    uint32_t h = hdir(n); s->hsig = e->glob[h]; e->glob[h] = s; *e->cola = s; e->cola = &s->sig; return s;
}
static int todo_mayus(const char *s) { int h = 0; for (; *s; s++) { if (*s >= 'a' && *s <= 'z') return 0; if (*s >= 'A' && *s <= 'Z') h = 1; } return h; }
static void indice(struct ns *e, char k, uint32_t lin, const char *a, const char *b) { struct tx *t = &e->r->idx; tx_c(t, k); tx_c(t, ' '); tx_pon(t, e->arc[e->a].ruta); tx_c(t, ' '); tx_num(t, lin); tx_c(t, ' '); tx_pon(t, a); if (b) tx_pon(t, b); tx_c(t, '\n'); }
static void linea_de(struct ns *e, uint32_t lin, char *o, uint32_t cap)          /* el texto de una linea, para el indice */
{
    const char *p = e->arc[e->a].d; while (--lin && *p) { while (*p && *p != '\n') p++; if (*p) p++; }
    while (*p == ' ') p++;
    uint32_t k = 0; while (*p && *p != '\n' && *p != '\r' && k + 1 < cap) o[k++] = *p++;
    while (k && (o[k - 1] == ' ' || o[k - 1] == ':')) k--;
    o[k] = 0;
}
static int trae(struct ns *e, const char *ruta, int queja);
static APARTE void importa(struct ns *e)
{
    int de = es_pal(e, "from"); avanza(e);
    do {
        if (e->t->k == T_CAD) { const char *r = e->t->s + e->t->v + 1; avanza(e); if (trae(e, r, 1) < 0) return; }
        else {
            const char *n = pide_nombre(e, "el nombre de un archivo de c\303\263digo, sin .ns"); if (!n) return;
            static const char *const D[] = { "", "codigo/", "motor/", "salida/", 0 }; int bien = 0; char ru[128];
            const char *yo = e->arc[e->a].ruta; uint32_t c = 0; for (uint32_t i = 0; yo[i]; i++) if (yo[i] == '/') c = i + 1;
            for (int i = 0; D[i] && !bien; i++) { if (!i) { if (c > 60) continue; dmov(ru, yo, c); ru[c] = 0; } else dcp(ru, D[i], sizeof ru); uint32_t k = dl(ru); dcp(ru + k, n, (uint32_t)sizeof ru - k); k = dl(ru); dcp(ru + k, ".ns", (uint32_t)sizeof ru - k); bien = trae(e, ru, 0) >= 0; }
            if (!bien) { err3(e, "no encuentro ese archivo: ", n, ".ns (ni aqu\303\255, ni en codigo, ni en motor)"); return; }
        }
    } while (!de && si_op(e, ','));
    if (de) { if (!si_pal(e, "import") && !e->mal) err1(e, "aqu\303\255 falta import"); if (!si_op(e, '*')) do pide_nombre(e, "un nombre"); while (si_op(e, ',')); }
}
static APARTE void una_fun(struct ns *e, int integra, int interr, int banco, int ext)
{
    uint32_t lin = e->lin; const char *n = pide_nombre(e, "el nombre de la funci\303\263n"); if (!n) return;
    struct sim *s = declara(e, n, C_FUN, lin), **z = &s->campos; s->integra = (uint8_t)integra; s->interr = (uint8_t)interr; s->banco = (int8_t)banco; s->ext = (uint8_t)ext; s->t = &TV; s->cuerpo = nn(e, S_NADA, 0, 0);
    char l[160]; linea_de(e, lin, l, sizeof l); indice(e, 'f', lin, l, 0);
    if (!pide_op(e, '(', "(")) return;
    while (!es_op(e, ')') && !e->mal) {
        struct sim *p = (struct sim *)nuevo(e, sizeof *p); p->clase = C_LOCAL; p->param = 1; p->arch = e->a; p->lin = e->lin; p->nom = pide_nombre(e, "el nombre de un par\303\241metro"); if (!p->nom) return;
        for (struct sim *q = s->campos; q; q = q->sig) if (q->nom == p->nom) err3(e, "dos par\303\241metros con el mismo nombre: ", p->nom, 0);
        if (!pide_op(e, ':', "el tipo (como en x: i16)")) return;
        p->t = tipo_(e); if (si_op(e, '=')) p->ini = expr(e);
        *z = p; z = &p->sig; if (!si_op(e, ',')) break;
    }
    if (!pide_op(e, ')', ")")) return;
    if (si_op(e, OP('-', '>'))) { if (es_pal(e, "None")) avanza(e); else s->t = tipo_(e); }
    if (ext) return;
    s->cuerpo = bloque(e); e->mal = 0;
}
static APARTE void una_struct(struct ns *e)
{
    uint32_t lin = e->lin; const char *n = pide_nombre(e, "el nombre de la estructura"); if (!n) return;
    struct sim *s = declara(e, n, C_TIPO, lin), **z = &s->campos; indice(e, 's', lin, n, 0);
    if (!pide_op(e, ':', "dos puntos") || !fin_linea(e)) return;
    if (e->t->k != T_MAS) { err1(e, "aqu\303\255 faltan los campos, con espacios delante (como en x: i16)"); return; }
    avanza(e);
    while (e->t->k != T_MENOS && e->t->k != T_FIN) {
        e->mal = 0; if (si_pal(e, "pass")) { fin_linea(e); continue; }
        do {
            struct sim *p = (struct sim *)nuevo(e, sizeof *p); p->lin = e->lin; p->arch = e->a; p->nom = pide_nombre(e, "el nombre de un campo"); if (!p->nom || !pide_op(e, ':', "el tipo (como en x: i16)")) break;
            for (struct sim *q = s->campos; q; q = q->sig) if (q->nom == p->nom) err3(e, "dos campos con el mismo nombre: ", p->nom, 0);
            p->t = tipo_(e); *z = p; z = &p->sig;
        } while (!e->mal && si_op(e, ','));
        if (!fin_linea(e)) a_otra(e);
    }
    if (e->t->k == T_MENOS) avanza(e);
}
static APARTE void una_enum(struct ns *e)
{
    const char *nom = 0; if (!es_op(e, ':')) { nom = pide_nombre(e, "el nombre de la lista"); if (!nom) return; struct sim *s = declara(e, nom, C_TIPO, e->lin); s->t = &TU8; s->rom = 1; indice(e, 's', s->lin, nom, 0); }
    if (!pide_op(e, ':', "dos puntos")) return;
    int abajo = e->t->k == T_NL; if (abajo) { avanza(e); if (e->t->k != T_MAS) { err1(e, "aqu\303\255 faltan los nombres"); return; } avanza(e); }
    struct nodo *ant = 0; int64_t mas = 0;
    while (e->t->k != T_MENOS && e->t->k != T_FIN && !e->mal) {
        uint32_t lin = e->lin; int con = 0; const char *n = pide_nombre(e, "un nombre"); if (!n) return;
        struct sim *s = declara(e, n, C_CONST, lin); struct nodo *v;
        if (si_op(e, '=')) { v = expr(e); con = 1; } else if (ant) { struct nodo *u = nn(e, N_NOMBRE, 0, 0); u->s = ant->s; v = nn(e, N_BIN, u, nnum(e, ++mas, &TLIT)); v->v = '+'; } else v = nnum(e, mas++, &TLIT);
        if (con) { ant = nn(e, N_NOMBRE, 0, 0); ant->s = n; mas = 0; }                /* los siguientes, desde el ultimo con su valor */
        s->ini = v;
        if (abajo) { si_op(e, ','); if (e->t->k == T_NL) avanza(e); } else if (!si_op(e, ',')) break;
    }
    if (abajo) { if (e->t->k == T_MENOS) avanza(e); } else fin_linea(e);
}
static APARTE void una_global(struct ns *e, int cte, int ext, int banco)
{
    uint32_t lin = e->lin; const char *n = pide_nombre(e, "un nombre"); if (!n) return;
    if (es_op(e, ':')) {
        avanza(e); int rom = si_pal(e, "const") || cte;
        struct sim *s = declara(e, n, C_VAR, lin); s->rom = (uint8_t)rom; s->ext = (uint8_t)ext; s->t = tipo_(e); s->banco = (int8_t)banco;
        if (si_pal(e, "at")) { s->fijo = 1; s->ini = expr(e); } else if (si_op(e, '=')) { s->ini = expr(e); s->conini = 1; }
        if (ext && s->ini) err1(e, "lo de extern est\303\241 en otro sitio: no lleva valor");
        if (rom && !ext && !s->ini && !e->mal) err1(e, "una tabla const necesita sus valores");
        if (cte && !rom) s->rom = 1;
        indice(e, 'v', lin, n, 0);
    } else if (ext && cte) { struct sim *s = declara(e, n, C_CONST, lin); struct nodo *v = nn(e, N_SIM, 0, 0); v->s = s->eti; v->t = &TI32; s->ini = v; }
    else if (si_op(e, '=')) { int rec = es_pal(e, "imagen") || es_pal(e, "letras") || es_pal(e, "voz") || es_pal(e, "voz_b");   /* heroe = imagen(...): un grafico no cambia */
        struct sim *s = declara(e, n, cte || rec || todo_mayus(n) ? C_CONST : C_VAR, lin); s->ini = expr(e); s->conini = 1; indice(e, 'v', lin, n, 0); }
    else if (!e->mal) err1(e, "esto no lo entiendo aqu\303\255 fuera: van import, def, struct, enum, y variables como vidas: u8");
}
static APARTE void fuera(struct ns *e)                                          /* un archivo entero */
{
    while (e->t->k != T_FIN && !e->memoria) {
        e->mal = 0; e->prof = 0; e->bloque = 0; int integra = 0, interr = 0, banco = -1;
        if (e->t->k == T_NL || e->t->k == T_MENOS) { avanza(e); continue; }
        if (e->t->k == T_MAS) { err1(e, "esta l\303\255nea tiene espacios delante y no est\303\241 dentro de nada"); avanza(e); continue; }
        while (es_op(e, '@') && !e->mal) {
            avanza(e); const char *d = pide_nombre(e, "inline, interrupcion o banco(n)"); if (!d) break;
            if (dig(d, "inline")) integra = 1; else if (dig(d, "interrupcion") || dig(d, "interrupt")) interr = 1;
            else if (dig(d, "banco")) { if (pide_op(e, '(', "(") && e->t->k == T_NUM && e->t->v < NENS_BANCOS) { banco = (int)e->t->v; avanza(e); pide_op(e, ')', ")"); } else if (!e->mal) err1(e, "los bancos van del 0 al 7"); }
            else err3(e, "no conozco @", d, ": hay @inline, @interrupcion y @banco(n)");
            if (e->t->k == T_NL) avanza(e);
        }
        if (e->mal) { a_otra(e); continue; }
        if (es_pal(e, "import") || es_pal(e, "from")) { importa(e); if (!fin_linea(e)) a_otra(e); }
        else if (si_pal(e, "include")) { if (e->t->k != T_CAD) { err1(e, "detr\303\241s de include va un archivo de ensamblador, entre comillas"); a_otra(e); } else { tx_pon(&e->pre, "        include \""); tx_pon(&e->pre, e->t->s + e->t->v + 1); tx_pon(&e->pre, "\"\n"); avanza(e); if (!fin_linea(e)) a_otra(e); } }
        else if (si_pal(e, "def")) { una_fun(e, integra, interr, banco, 0); if (e->mal) a_otra(e); }
        else if (si_pal(e, "struct")) { una_struct(e); if (e->mal) a_otra(e); }
        else if (si_pal(e, "enum")) { una_enum(e); if (e->mal) a_otra(e); }
        else if (es_pal(e, "asm")) { struct nodo *n = orden(e); if (n->s) { struct sim *s = (struct sim *)nuevo(e, sizeof *s); s->nom = s->eti = ""; s->clase = 255; s->cuerpo = n; s->arch = e->a; s->lin = n->lin; *e->cola = s; e->cola = &s->sig; } }
        else if (si_pal(e, "extern")) { if (si_pal(e, "def")) una_fun(e, 0, 0, -1, 1); else { int c = si_pal(e, "const"); una_global(e, c, 1, -1); } if (!fin_linea(e)) a_otra(e); }
        else if (si_pal(e, "pass")) { if (!fin_linea(e)) a_otra(e); }
        else { int c = si_pal(e, "const"); una_global(e, c, 0, banco); if (!fin_linea(e)) a_otra(e); }
    }
}
static int trae(struct ns *e, const char *ruta, int queja)                       /* apunta un archivo para leerlo; su numero, o -1 */
{
    for (uint32_t i = 0; i < e->arc_n; i++) if (dig(e->arc[i].ruta, ruta)) return (int)i;
    uint8_t *d = 0; int n = e->es->lee(e->es->ctx, ruta, &d);
    if (n < 0) { if (queja) err3(e, "no encuentro el archivo ", ruta, 0); return -1; }
    if (e->arc_n >= 256) { deco_free(d); err1(e, "demasiados archivos de c\303\263digo"); return -1; }
    char *t = (char *)deco_alloc((uint32_t)n + 1); if (!t) { deco_free(d); e->memoria = 1; return -1; }
    dmov(t, d, (uint32_t)n); t[n] = 0; deco_free(d);
    struct arch *a = &e->arc[e->arc_n]; uint32_t k = dl(ruta) + 1; a->ruta = (char *)nuevo(e, k); if (a->ruta) dcp(a->ruta, ruta, k); a->d = t; a->n = n; return (int)e->arc_n++;
}
#include "neo_ns_tipos.inc"
#include "neo_ns_gen.inc"
