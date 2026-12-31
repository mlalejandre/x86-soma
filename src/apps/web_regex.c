/* SOMA_PARCHE_NAVEGADOR: motor de expresiones regulares (retroceso, UTF-8). */
#include "web_regex.h"

const char *wre_stack_lo;

enum { R_EMPTY = 1, R_CHAR, R_ANY, R_CLASS, R_BOL, R_EOL, R_WORDB, R_NWORDB, R_BACK, R_NBACK, R_GROUP, R_REPEAT, R_LOOK };
struct rng { uint32_t lo, hi; };
struct rnode {
    uint8_t atras;                                /* SOMA_1342: esta dentro de (?<=...) o (?<!...): se empareja de derecha a izquierda, y su lista va al reves */
    uint8_t t, neg, greedy, behind, simple;       /* simple: 1 un solo signo; 2 una fila de largo fijo sin grupos (SOMA_1124) */
    uint16_t largo;                               /* de las de simple = 2, los signos de una vuelta */
    int32_t a, min, max, cap_lo, cap_hi;
    struct rnode *next, *altnext, *alts;          /* alts: lista de secuencias (GROUP/LOOK) o cuerpo (REPEAT) */
    struct rng *rs; int nrs; char *name;
};
struct wre { struct rnode top; int ngroups, flags; char *names[WRE_MAXG + 1]; int first;
    uint8_t anclado, hay_primeros, unid;   /* unid: SOMA_971, sin bandera u y con mitades de par (\\uD83D[\\uDE00-\\uDE4F]): empareja unidad a unidad */ 
    uint32_t detras[8]; uint8_t hay_detras;                             /* SOMA_1342: empieza por (?<=...): los bytes en que puede acabar lo que hay antes */
    uint32_t primeros[8]; };   /* SOMA_843: ^ al principio de todo; bytes con los que puede empezar */

/* ------------------------------------------------------------------ analisis */
struct rp { struct wre *re; struct wa_arena *ar; const char *s, *e, *cur; char *err; uint32_t errmax; int failed, depth, uni; uint32_t pend; };

static void fail(struct rp *p, const char *m) { if (!p->failed) wu_copy(p->err, m, p->errmax); p->failed = 1; }
static struct rnode g_dummy;
static struct rnode *nn(struct rp *p, int t)
{
    struct rnode *n = (struct rnode *)wa_zalloc(p->ar, (uint32_t)sizeof *n);
    if (!n) { fail(p, "memoria agotada"); memset(&g_dummy, 0, sizeof g_dummy); g_dummy.t = R_EMPTY; return &g_dummy; }
    n->t = (uint8_t)t; n->greedy = 1; n->max = -1; return n;
}
static uint32_t fold(uint32_t c)
{
    if (c < 128) return (c >= 'A' && c <= 'Z') ? c + 32 : c;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;
    if (c >= 0x410 && c <= 0x42F) return c + 32;
    if (c >= 0x400 && c <= 0x40F) return c + 80;
    if (c >= 0x391 && c <= 0x3A9) return c + 32;
    if (c >= 0x100 && c <= 0x137 && !(c & 1)) return c + 1;
    return c;
}
static uint32_t upper(uint32_t c)
{
    if (c < 128) return (c >= 'a' && c <= 'z') ? c - 32 : c;
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return c - 32;
    if (c >= 0x430 && c <= 0x44F) return c - 32;
    if (c >= 0x450 && c <= 0x45F) return c - 80;
    if (c >= 0x3B1 && c <= 0x3C9 && c != 0x3C2) return c - 32;
    if (c >= 0x101 && c <= 0x137 && (c & 1)) return c - 1;
    return c;
}
static int is_word(uint32_t c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }

static void add_rng(struct rp *p, struct rnode *n, uint32_t lo, uint32_t hi)
{
    struct rng *nr = n->rs;                                            /* SOMA_968: sitio para 4, 8, 16... (pedia una lista nueva por tramo) */
    if (!n->nrs || (n->nrs >= 4 && !(n->nrs & (n->nrs - 1)))) {
        nr = (struct rng *)wa_alloc(p->ar, (uint32_t)(n->nrs ? n->nrs * 2 : 4) * (uint32_t)sizeof(struct rng));
        if (!nr) { fail(p, "memoria agotada"); return; }
        if (n->nrs) memcpy(nr, n->rs, (uint32_t)n->nrs * sizeof(struct rng));
    }
    nr[n->nrs].lo = lo; nr[n->nrs].hi = hi; n->rs = nr; n->nrs++;
}
static void class_esc(struct rp *p, struct rnode *n, char c)
{
    switch (c) {
    case 'd': add_rng(p, n, '0', '9'); break;
    case 'w': add_rng(p, n, '0', '9'); add_rng(p, n, 'A', 'Z'); add_rng(p, n, '_', '_'); add_rng(p, n, 'a', 'z'); break;
    case 's': add_rng(p, n, 9, 13); add_rng(p, n, ' ', ' '); add_rng(p, n, 0xA0, 0xA0); add_rng(p, n, 0x1680, 0x1680); add_rng(p, n, 0x2000, 0x200A);
              add_rng(p, n, 0x2028, 0x2029); add_rng(p, n, 0x202F, 0x202F); add_rng(p, n, 0x205F, 0x205F); add_rng(p, n, 0x3000, 0x3000); add_rng(p, n, 0xFEFF, 0xFEFF); break;
    case 'D': add_rng(p, n, 0, '0' - 1); add_rng(p, n, '9' + 1, 0x10FFFF); break;
    case 'W': add_rng(p, n, 0, '0' - 1); add_rng(p, n, '9' + 1, 'A' - 1); add_rng(p, n, 'Z' + 1, '_' - 1); add_rng(p, n, '_' + 1, 'a' - 1); add_rng(p, n, 'z' + 1, 0x10FFFF); break;
    case 'S': add_rng(p, n, 0, 8); add_rng(p, n, 14, 31); add_rng(p, n, 33, 0x9F); add_rng(p, n, 0xA1, 0x167F); add_rng(p, n, 0x1681, 0x1FFF); add_rng(p, n, 0x200B, 0x2027);
              add_rng(p, n, 0x202A, 0x202E); add_rng(p, n, 0x2030, 0x205E); add_rng(p, n, 0x2060, 0x2FFF); add_rng(p, n, 0x3001, 0xFEFE); add_rng(p, n, 0xFF00, 0x10FFFF); break;
    default: break;
    }
}
/* SOMA_1109_ESTADO: \p{..} con los datos de Unicode (antes, tablas aproximadas: con [\p{Pattern_Syntax}] los textos traducidos de miles de webs no se podian leer) */
#include "web_regex_props.h"
static void add_prop(struct rp *p, struct rnode *n, const char *nm, uint32_t nl, int neg)
{
    char key[64]; uint32_t k = 0, e = 0; while (e < nl && nm[e] != '=') e++;
    if (e < nl) {                                                       /* \p{Script=Latin}, \p{sc=Latn}, \p{scx=Latn}, \p{gc=L} */
        int gc = (e == 2 && nm[0] == 'g') || (e == 16 && nm[0] == 'G'); if (!gc) key[k++] = '='; nm += e + 1; nl -= e + 1;
    }
    for (uint32_t i = 0; i < nl && k < sizeof key - 1; i++) key[k++] = nm[i];
    key[k] = 0; int q = -1;
    for (uint32_t i = 0; i < sizeof UPN / sizeof UPN[0]; i++) if (wu_streq(UPN[i].nombre, key)) { q = (int)i; break; }
    if (q < 0) { fail(p, "propiedad unicode desconocida"); return; }
    const uint8_t *d = UPR + UPN[q].i; uint32_t u = 0, sig = 0;
    for (int i = 0; i < UPN[q].n; i++) {
        uint32_t v[2]; for (int j = 0; j < 2; j++) { uint32_t s = 0; v[j] = 0; do v[j] |= (uint32_t)(*d & 127) << s, s += 7; while (*d++ & 128); }
        uint32_t lo = u + v[0], hi = lo + v[1]; u = hi + 1;
        if (!neg) add_rng(p, n, lo, hi); else { if (lo > sig) add_rng(p, n, sig, lo - 1); sig = hi + 1; }
    }
    if (neg && sig <= 0x10FFFF) add_rng(p, n, sig, 0x10FFFF);
}
static uint32_t read_cp(struct rp *p)
{
    uint32_t adv = 1, c = wu_utf8_next(p->cur, &adv);
    if (!adv) adv = 1;
    p->cur += adv; return c;
}
/* tras '\\'. Devuelve el codepoint, o 0 con *cls = d,D,w,W,s,S,p,P si es una clase */
static uint32_t read_escape(struct rp *p, int in_class, char *cls, struct rnode *cnode)
{
    char c = *p->cur++; *cls = 0;
    switch (c) {
    case 'd': case 'D': case 'w': case 'W': case 's': case 'S': *cls = c; return 0;
    case 'p': case 'P':
        if (p->uni && p->cur < p->e && *p->cur == '{') {
            const char *a = ++p->cur; while (p->cur < p->e && *p->cur != '}') p->cur++;
            if (p->cur >= p->e) { fail(p, "propiedad unicode sin cerrar"); return 0; }
            add_prop(p, cnode, a, (uint32_t)(p->cur - a), c == 'P'); p->cur++; *cls = 'p'; return 0;
        }
        return (uint32_t)(uint8_t)c;
    case 'n': return '\n'; case 't': return '\t'; case 'r': return '\r'; case 'f': return '\f'; case 'v': return '\v';
    case '0': case '1': case '2': case '3': case '4': case '5': case '6': case '7': {      /* SOMA_1013: \012 en octal, como siempre sin la u; con ella, solo \0 */
        if (p->uni) { if (c != '0' || (p->cur < p->e && wu_isdigit(*p->cur))) fail(p, "escape invalido"); return 0; }
        uint32_t v = (uint32_t)(c - '0'); for (int i = 0; i < 2 && p->cur < p->e && *p->cur >= '0' && *p->cur <= '7' && v * 8 + (uint32_t)(*p->cur - '0') < 256; i++) v = v * 8 + (uint32_t)(*p->cur++ - '0');
        return v; }
    case 'b': if (in_class) return '\b'; return 'b';
    case 'x': if (p->cur + 2 <= p->e && wu_ishex(p->cur[0]) && wu_ishex(p->cur[1])) { uint32_t v = (uint32_t)(wu_hexval(p->cur[0]) * 16 + wu_hexval(p->cur[1])); p->cur += 2; return v; } return 'x';
    case 'u':
        if (p->cur < p->e && *p->cur == '{' && p->uni) {
            p->cur++; uint32_t v = 0;
            while (p->cur < p->e && *p->cur != '}') { if (!wu_ishex(*p->cur)) { fail(p, "escape unicode invalido"); return 0; } v = v * 16 + (uint32_t)wu_hexval(*p->cur++); if (v > 0x10FFFF) { fail(p, "codepoint fuera de rango"); return 0; } }
            p->cur++; return v;
        }
        if (p->cur + 4 <= p->e && wu_ishex(p->cur[0]) && wu_ishex(p->cur[1]) && wu_ishex(p->cur[2]) && wu_ishex(p->cur[3])) {
            uint32_t v = 0; for (int i = 0; i < 4; i++) v = v * 16 + (uint32_t)wu_hexval(*p->cur++);
            if (!p->uni && v >= 0xD800 && v <= 0xDFFF) return v;        /* SOMA_971 */
            if (v >= 0xD800 && v <= 0xDBFF && p->cur + 6 <= p->e && p->cur[0] == '\\' && p->cur[1] == 'u' && wu_ishex(p->cur[2]) && wu_ishex(p->cur[3]) && wu_ishex(p->cur[4]) && wu_ishex(p->cur[5])) {
                uint32_t lo = 0; for (int i = 2; i < 6; i++) lo = lo * 16 + (uint32_t)wu_hexval(p->cur[i]);
                if (lo >= 0xDC00 && lo <= 0xDFFF) { p->cur += 6; return 0x10000 + ((v - 0xD800) << 10) + (lo - 0xDC00); }
            }
            return v;
        }
        return 'u';
    case 'c': if (p->cur < p->e && wu_isalpha(*p->cur)) return (uint32_t)(*p->cur++ & 31); return 'c';
    default: break;
    }
    if ((uint8_t)c >= 0x80) { p->cur--; return read_cp(p); }
    return (uint32_t)(uint8_t)c;
}
/* SOMA_968: clases de la bandera v: [\p{L}--[a-z]], [[a-z]&&[aeiou]]. Un conjunto es una lista de tramos ordenados y sin solapes */
static void cl_ordena(struct rnode *n)
{
    for (int i = 1; i < n->nrs; i++) { struct rng t = n->rs[i]; int j = i; while (j > 0 && n->rs[j - 1].lo > t.lo) { n->rs[j] = n->rs[j - 1]; j--; } n->rs[j] = t; }
    int w = 0;
    for (int i = 0; i < n->nrs; i++) { if (w && n->rs[i].lo <= n->rs[w - 1].hi + 1) { if (n->rs[i].hi > n->rs[w - 1].hi) n->rs[w - 1].hi = n->rs[i].hi; } else n->rs[w++] = n->rs[i]; }
    n->nrs = w;
}
/* SOMA_1109: una clase con muchos tramos se mira por mitades; `a` dice que esta ordenada */
#define CL_ORDEN 77
static struct rnode *cl_lista(struct rnode *n) { if (n->t == R_CLASS && n->nrs > 8 && n->a != CL_ORDEN) { cl_ordena(n); n->a = CL_ORDEN; } return n; }
static struct rnode *cl_contrario(struct rp *p, struct rnode *n)
{
    struct rnode *r = nn(p, R_CLASS); cl_ordena(n); uint32_t d = 0;
    for (int i = 0; i < n->nrs; i++) { if (n->rs[i].lo > d) add_rng(p, r, d, n->rs[i].lo - 1); d = n->rs[i].hi + 1; }
    if (d <= 0x10FFFF) add_rng(p, r, d, 0x10FFFF);
    return r;
}
static struct rnode *cl_comun(struct rp *p, struct rnode *a, struct rnode *b)
{
    struct rnode *r = nn(p, R_CLASS); cl_ordena(a); cl_ordena(b);
    for (int i = 0, j = 0; i < a->nrs && j < b->nrs; ) {
        uint32_t lo = a->rs[i].lo > b->rs[j].lo ? a->rs[i].lo : b->rs[j].lo, hi = a->rs[i].hi < b->rs[j].hi ? a->rs[i].hi : b->rs[j].hi;
        if (lo <= hi) add_rng(p, r, lo, hi);
        if (a->rs[i].hi < b->rs[j].hi) i++; else j++;
    }
    return r;
}
static struct rnode *parse_class_v(struct rp *p)
{
    struct rnode *n = nn(p, R_CLASS); int neg = 0, op = 0, hay = 0;
    if (++p->depth > 100) { fail(p, "clase demasiado anidada"); return n; }
    if (p->cur < p->e && *p->cur == '^') { neg = 1; p->cur++; }
    while (p->cur < p->e && *p->cur != ']' && !p->failed) {
        if (hay && p->cur + 1 < p->e && ((p->cur[0] == '-' && p->cur[1] == '-') || (p->cur[0] == '&' && p->cur[1] == '&'))) { op = p->cur[0]; p->cur += 2; continue; }
        struct rnode *o = nn(p, R_CLASS);
        if (*p->cur == '[') { p->cur++; o = parse_class_v(p); }
        else {
            uint32_t lo, hi; char cls = 0;
            if (*p->cur == '\\') {
                p->cur++; if (p->cur >= p->e) { fail(p, "escape al final"); break; }
                if (*p->cur == 'q' && p->cur + 1 < p->e && p->cur[1] == '{') { p->cur += 2; while (p->cur < p->e && *p->cur != '}') { uint32_t q = read_cp(p); if (q != '|') add_rng(p, o, q, q); } if (p->cur < p->e) p->cur++; goto junta; }
                lo = read_escape(p, 1, &cls, o); if (cls) { if (cls != 'p') class_esc(p, o, cls); goto junta; }
            } else lo = read_cp(p);
            hi = lo;
            if (p->cur + 1 < p->e && *p->cur == '-' && p->cur[1] != '-' && p->cur[1] != ']') { p->cur++; char c2 = 0; if (*p->cur == '\\') { p->cur++; hi = read_escape(p, 1, &c2, o); } else hi = read_cp(p); if (hi < lo) { fail(p, "rango invalido en la clase"); break; } }
            add_rng(p, o, lo, hi);
        }
    junta:
        if (!op) for (int i = 0; i < o->nrs; i++) add_rng(p, n, o->rs[i].lo, o->rs[i].hi);
        else n = cl_comun(p, n, op == '-' ? cl_contrario(p, o) : o);
        op = 0; hay = 1;
    }
    if (p->cur >= p->e) fail(p, "clase sin cerrar"); else p->cur++;
    p->depth--;
    return neg ? cl_contrario(p, n) : n;
}
static struct rnode *parse_class(struct rp *p)
{
    if (p->re->flags & WRE_V) return parse_class_v(p);
    struct rnode *n = nn(p, R_CLASS);
    if (p->cur < p->e && *p->cur == '^') { n->neg = 1; p->cur++; }
    while (p->cur < p->e && *p->cur != ']' && !p->failed) {
        uint32_t lo; char cls = 0;
        if (*p->cur == '\\') { p->cur++; if (p->cur >= p->e) { fail(p, "escape al final"); break; } lo = read_escape(p, 1, &cls, n); if (cls == 'p') continue; if (cls) { class_esc(p, n, cls); continue; } }
        else lo = read_cp(p);
        if (lo >= 0x10000 && p->re->unid) { lo -= 0x10000; add_rng(p, n, 0xD800 + (lo >> 10), 0xD800 + (lo >> 10)); lo = 0xDC00 + (lo & 0x3FF); }
        if (p->cur + 1 < p->e && *p->cur == '-' && p->cur[1] != ']') {
            p->cur++; uint32_t hi; char c2 = 0;
            if (*p->cur == '\\') { p->cur++; hi = read_escape(p, 1, &c2, n); if (c2) { add_rng(p, n, lo, lo); add_rng(p, n, '-', '-'); if (c2 != 'p') class_esc(p, n, c2); continue; } }
            else hi = read_cp(p);
            if (hi >= 0x10000 && p->re->unid) { hi -= 0x10000; add_rng(p, n, 0xDC00 + (hi & 0x3FF), 0xDC00 + (hi & 0x3FF)); hi = 0xD800 + (hi >> 10); }
            if (hi < lo) { fail(p, "rango invalido en la clase"); break; }
            add_rng(p, n, lo, hi);
        } else add_rng(p, n, lo, lo);
    }
    if (p->cur >= p->e) fail(p, "clase sin cerrar"); else p->cur++;
    return n;
}
static int quant_at(struct rp *p, int32_t *mn, int32_t *mx, const char **after)
{
    /* cur apunta a '{'; devuelve 1 si es {n}, {n,} o {n,m} valido */
    const char *c = p->cur + 1; int64_t a = 0, b = -1; int any = 0;
    while (c < p->e && wu_isdigit(*c)) { if (a < 100000) a = a * 10 + (*c - '0'); c++; any = 1; }
    if (!any) return 0;
    if (c < p->e && *c == ',') {
        c++; int any2 = 0; int64_t v = 0;
        while (c < p->e && wu_isdigit(*c)) { if (v < 100000) v = v * 10 + (*c - '0'); c++; any2 = 1; }
        b = any2 ? v : -1;
    } else b = a;
    if (c >= p->e || *c != '}') return 0;
    *mn = (int32_t)a; *mx = (int32_t)b; *after = c + 1; return 1;
}
static struct rnode *parse_disj(struct rp *p, struct rnode *holder);
/* (?:a|[b-c]|d) -> una sola clase: permite el camino rapido de repeticion simple */
static struct rnode *try_merge(struct rp *p, struct rnode *g)
{
    if (g->t != R_GROUP || g->a >= 0 || p->failed) return g;
    for (struct rnode *s = g->alts; s; s = s->altnext)
        if (s->next || !(s->t == R_CHAR || (s->t == R_CLASS && !s->neg))) return g;
    struct rnode *c = nn(p, R_CLASS);
    for (struct rnode *s = g->alts; s; s = s->altnext) {
        if (s->t == R_CHAR) add_rng(p, c, (uint32_t)s->a, (uint32_t)s->a);
        else for (int i = 0; i < s->nrs; i++) add_rng(p, c, s->rs[i].lo, s->rs[i].hi);
    }
    return c;
}
static int cuantos_grupos(const struct rp *p)
{
    int n = 0, cl = 0; for (const char *q = p->s; q < p->e; q++) { if (*q == '\\') q++; else if (cl) { if (*q == ']') cl = 0; } else if (*q == '[') cl = 1; else if (*q == '(' && (q + 1 >= p->e || q[1] != '?' || (q + 3 < p->e && q[2] == '<' && q[3] != '=' && q[3] != '!'))) n++; }
    return n;
}
/* SOMA_1124: (?:[A-Za-z0-9+/]{4})* o (?:\r\n)+: cada vuelta mide lo mismo y solo puede salir de una manera. Se cuenta cuantas hay y, si hace falta, se
 * vuelve atras de una en una, sin guardar nada. Devuelve los signos de la fila, 0 si no es de esas */
static uint32_t fila_fija(const struct rnode *s)
{
    uint32_t t = 0;
    for (; s; s = s->next) {
        if (s->t == R_CHAR || s->t == R_ANY || s->t == R_CLASS) t++;
        else if (s->t == R_REPEAT && s->simple == 1 && s->min == s->max && s->min > 0 && s->min < 1000) t += (uint32_t)s->min;
        else return 0;
    }
    return t < 4000 ? t : 0;
}
static struct rnode *parse_atom(struct rp *p)
{
    if (p->pend) { struct rnode *n = nn(p, R_CHAR); n->a = (int32_t)p->pend; p->pend = 0; return n; }   /* SOMA_971: la segunda mitad */
    char c = *p->cur;
    if (c == '^') { p->cur++; return nn(p, R_BOL); }
    if (c == '$') { p->cur++; return nn(p, R_EOL); }
    if (c == '.') { p->cur++; return nn(p, R_ANY); }
    if (c == '[') { p->cur++; return cl_lista(parse_class(p)); }
    if (c == '*' || c == '+' || c == '?') { fail(p, "nada que repetir"); p->cur++; return nn(p, R_EMPTY); }
    if (c == '{') { int32_t a, b; const char *af; if (quant_at(p, &a, &b, &af)) { fail(p, "nada que repetir"); return nn(p, R_EMPTY); } p->cur++; struct rnode *n = nn(p, R_CHAR); n->a = '{'; return n; }
    if (c == '(') {
        p->cur++; int kind = 0; const char *name = 0; uint32_t nlen = 0;   /* 0 captura, 1 no captura, 2 =, 3 !, 4 <=, 5 <! */
        if (p->cur < p->e && *p->cur == '?') {
            if (p->cur + 1 < p->e && p->cur[1] == ':') { kind = 1; p->cur += 2; }
            else if (p->cur + 1 < p->e && p->cur[1] == '=') { kind = 2; p->cur += 2; }
            else if (p->cur + 1 < p->e && p->cur[1] == '!') { kind = 3; p->cur += 2; }
            else if (p->cur + 2 < p->e && p->cur[1] == '<' && (p->cur[2] == '=' || p->cur[2] == '!')) { kind = p->cur[2] == '=' ? 4 : 5; p->cur += 3; }
            else if (p->cur + 1 < p->e && p->cur[1] == '<') { p->cur += 2; name = p->cur; while (p->cur < p->e && *p->cur != '>') p->cur++; nlen = (uint32_t)(p->cur - name); if (p->cur < p->e) p->cur++; }
            else { fail(p, "grupo no valido"); return nn(p, R_EMPTY); }
        }
        struct rnode *g = nn(p, kind >= 2 ? R_LOOK : R_GROUP); g->a = -1;
        if (kind == 0) {
            if (p->re->ngroups >= WRE_MAXG) { fail(p, "demasiados grupos de captura"); return g; }
            g->a = ++p->re->ngroups; if (name) p->re->names[g->a] = wa_strndup(p->ar, name, nlen);
        } else if (kind >= 2) { g->neg = (kind == 3 || kind == 5); g->behind = (kind == 4 || kind == 5); }
        if (++p->depth > 100) { fail(p, "expresion demasiado anidada"); return g; }
        parse_disj(p, g); p->depth--;
        if (p->cur >= p->e || *p->cur != ')') { fail(p, "falta ')'"); return g; }
        p->cur++; return cl_lista(try_merge(p, g));
    }
    if (c == '\\') {
        p->cur++;
        if (p->cur >= p->e) { fail(p, "escape al final del patron"); return nn(p, R_EMPTY); }
        char e = *p->cur;
        if (e == 'b' || e == 'B') { p->cur++; return nn(p, e == 'b' ? R_WORDB : R_NWORDB); }
        if (e >= '1' && e <= '9') {
            const char *q = p->cur; int v = 0; while (q < p->e && wu_isdigit(*q)) { if (v < 1000) v = v * 10 + (*q - '0'); q++; }
            int hay = cuantos_grupos(p); if (p->uni && v > hay) { fail(p, "referencia a un grupo que no hay"); return nn(p, R_EMPTY); }
            if (v <= hay) { p->cur = q; struct rnode *n = nn(p, R_BACK); n->a = v; return n; }      /* si no hay tantos parentesis, es un caracter en octal (o el 8 y el 9 tal cual) */
        }
        if (e == 'k' && p->cur + 1 < p->e && p->cur[1] == '<') {
            p->cur += 2; const char *nm = p->cur; while (p->cur < p->e && *p->cur != '>') p->cur++;
            struct rnode *n = nn(p, R_NBACK); n->name = wa_strndup(p->ar, nm, (uint32_t)(p->cur - nm)); if (p->cur < p->e) p->cur++; return n;
        }
        struct rnode *cn = nn(p, R_CLASS); char cls = 0; uint32_t cp = read_escape(p, 0, &cls, cn);
        if (cls == 'p') return cl_lista(cn);
        if (cls) { class_esc(p, cn, cls); return cl_lista(cn); }
        struct rnode *n = nn(p, R_CHAR); n->a = (int32_t)cp; return n;
    }
    uint32_t cp = read_cp(p); struct rnode *n = nn(p, R_CHAR);
    if (cp >= 0x10000 && p->re->unid) { cp -= 0x10000; p->pend = 0xDC00 + (cp & 0x3FF); cp = 0xD800 + (cp >> 10); }
    n->a = (int32_t)cp; return n;
}
static struct rnode *parse_seq(struct rp *p)
{
    struct rnode *head = 0, *tail = 0;
    while ((p->pend || (p->cur < p->e && *p->cur != '|' && *p->cur != ')')) && !p->failed) {
        int g0 = p->re->ngroups;
        struct rnode *a = parse_atom(p);
        if (p->failed) break;
        if (!p->pend && p->cur < p->e && (*p->cur == '*' || *p->cur == '+' || *p->cur == '?' || *p->cur == '{')) {
            int32_t mn = 0, mx = -1; const char *after = 0; int ok = 1;
            switch (*p->cur) {
            case '*': mn = 0; mx = -1; after = p->cur + 1; break;
            case '+': mn = 1; mx = -1; after = p->cur + 1; break;
            case '?': mn = 0; mx = 1; after = p->cur + 1; break;
            default: ok = quant_at(p, &mn, &mx, &after); break;
            }
            if (ok) {
                p->cur = after;
                if (a->t == R_BOL || a->t == R_EOL || a->t == R_WORDB || a->t == R_NWORDB) { fail(p, "nada que repetir"); break; }
                if (mx >= 0 && mx < mn) { fail(p, "cuantificador fuera de orden"); break; }
                struct rnode *r = nn(p, R_REPEAT); r->alts = a; r->min = mn; r->max = mx; r->greedy = 1;
                if (p->cur < p->e && *p->cur == '?') { r->greedy = 0; p->cur++; }
                r->cap_lo = g0 + 1; r->cap_hi = p->re->ngroups;
                r->simple = (a->t == R_CHAR || a->t == R_ANY || a->t == R_CLASS);
                if (a->t == R_GROUP && a->a < 0 && a->alts && !a->alts->altnext && (r->largo = (uint16_t)fila_fija(a->alts)) != 0) r->simple = 2;
                a = r;
            }
        }
        if (tail) tail->next = a; else head = a;
        tail = a;
    }
    if (!head) head = nn(p, R_EMPTY);
    return head;
}
static struct rnode *parse_disj(struct rp *p, struct rnode *holder)
{
    struct rnode *last = 0;
    for (;;) {
        struct rnode *s = parse_seq(p);
        if (last) last->altnext = s; else holder->alts = s;
        last = s;
        if (!p->failed && p->cur < p->e && *p->cur == '|') { p->cur++; continue; }
        break;
    }
    return holder;
}
/* SOMA_843_REGEX_RAPIDO: que puede ser lo primero de un emparejamiento, para no intentarlo en cada posicion del texto.
 * - anclado: todas las alternativas empiezan por ^ y no hay /m: solo puede empezar en 0 (los analizadores, como marked, prueban
 *   /^.../ sobre lo que queda del texto en cada paso: antes eso recorria todo el texto cada vez).
 * - primeros: el conjunto (por encima) de bytes con los que puede empezar lo que se empareje; solo bytes ASCII y bytes que abren
 *   un caracter UTF-8 (nunca los de continuacion), asi que saltar los demas no cae en mitad de un caracter. Si algo puede
 *   emparejar vacio o no se sabe (referencias atras, clases negadas), no hay conjunto y se prueba en cada posicion, como antes. */
static void pon_byte(uint32_t *b, uint32_t x) { b[x >> 5] |= 1u << (x & 31); }
static void pon_altos(uint32_t *b) { for (uint32_t x = 0xC0; x < 0x100; x++) pon_byte(b, x); }
static void pon_cp(uint32_t *b, uint32_t cp, int icase)
{
    if (cp >= 0x80) { pon_altos(b); return; }
    pon_byte(b, cp);
    if (icase) { pon_byte(b, fold(cp)); pon_byte(b, upper(cp)); if (cp == 'k' || cp == 'K' || cp == 's' || cp == 'S') pon_altos(b); }   /* K de Kelvin, s larga */
}
static int primeros_seq(const struct rnode *n, uint32_t *b, int icase, int hondo)
{
    if (hondo > 24) return 0;
    for (; n; n = n->next) {
        switch (n->t) {
        case R_EMPTY: case R_BOL: case R_EOL: case R_WORDB: case R_NWORDB: case R_LOOK: continue;   /* no gastan caracter */
        case R_CHAR: pon_cp(b, (uint32_t)n->a, icase); return 1;
        case R_ANY: for (uint32_t x = 0; x < 0x80; x++) pon_byte(b, x); pon_altos(b); return 1;
        case R_CLASS:
            if (n->neg) { for (uint32_t x = 0; x < 0x80; x++) pon_byte(b, x); pon_altos(b); return 1; }
            for (int i = 0; i < n->nrs; i++) {
                uint32_t lo = n->rs[i].lo, hi = n->rs[i].hi;
                if (hi >= 0x80) pon_altos(b);
                for (uint32_t x = lo; x <= hi && x < 0x80; x++) pon_cp(b, x, icase);
            }
            if (icase) pon_altos(b);                                  /* plegado fuera de ASCII */
            return 1;
        case R_GROUP:
            for (const struct rnode *a = n->alts; a; a = a->altnext) if (!primeros_seq(a, b, icase, hondo + 1)) return 0;
            return 1;
        case R_REPEAT:
            if (!primeros_seq(n->alts, b, icase, hondo + 1)) return 0;
            if (n->min > 0) return 1;
            continue;                                                 /* puede no estar: tambien lo que sigue */
        default: return 0;                                            /* referencias atras: no se sabe */
        }
    }
    return 0;                                                         /* puede emparejar vacio */
}
/* SOMA_1342_DETRAS: lo que mira hacia atras, de derecha a izquierda, como dice la norma: se da la vuelta a sus listas al prepararlo, y cada pieza gasta lo que tiene antes. Hasta aqui se probaban, de izquierda
 * a derecha, todos los comienzos posibles hasta el principio del texto, en cada letra: con un texto de 5.000, doce millones de intentos (microsoft.com limpia asi sus direcciones: dos segundos seguidos) */
static struct rnode *orienta(struct rnode *n, int atras);
static void orienta_alts(struct rnode *g, int atras)
{
    struct rnode **pp = &g->alts;
    for (struct rnode *a = g->alts, *sig; a; a = sig) { sig = a->altnext; a->altnext = 0; struct rnode *h = orienta(a, atras); *pp = h; h->altnext = sig; pp = &h->altnext; }
}
static struct rnode *orienta(struct rnode *n, int atras)
{
    struct rnode *h = n, *ant = 0;
    for (struct rnode *sig; n; n = sig) { sig = n->next; n->atras = (uint8_t)atras; if (n->alts) orienta_alts(n, n->t == R_LOOK ? n->behind : atras); if (atras) { n->next = ant; ant = h = n; } }
    return h;
}
static void analiza_inicio(struct wre *re)
{
    int anc = 1;
    for (const struct rnode *a = re->top.alts; a; a = a->altnext) {
        const struct rnode *n = a; while (n && n->t == R_EMPTY) n = n->next;
        if (!n || n->t != R_BOL) anc = 0;
    }
    re->anclado = (uint8_t)(anc && !(re->flags & WRE_M));
    uint32_t b[8]; memset(b, 0, sizeof b); int ok = 1;
    for (const struct rnode *a = re->top.alts; a && ok; a = a->altnext) ok = primeros_seq(a, b, (re->flags & WRE_I) != 0, 0);
    if (ok) { memcpy(re->primeros, b, sizeof b); re->hay_primeros = 1; }
    const struct rnode *q = re->top.alts; while (q && q->t == R_EMPTY) q = q->next;
    if (re->top.alts->altnext || !q || q->t != R_LOOK || !q->behind || q->neg) return;
    memset(b, 0, sizeof b); for (const struct rnode *a = q->alts; a; a = a->altnext) if (!primeros_seq(a, b, (re->flags & WRE_I) != 0, 0)) return;      /* va al reves: lo primero es el final */
    uint32_t altos = b[4] | b[5] | b[6] | b[7]; if (altos) for (int i = 4; i < 8; i++) b[i] = 0xFFFFFFFFu;      /* de los que ocupan varios bytes, cualquiera de los de dentro */
    memcpy(re->detras, b, sizeof b); re->hay_detras = 1;
}
struct wre *wre_compile(struct wa_arena *ar, const char *pat, uint32_t n, int flags, char *err, uint32_t errmax)
{
    struct wre *re = (struct wre *)wa_zalloc(ar, (uint32_t)sizeof *re);
    if (!re) { wu_copy(err, "memoria agotada", errmax); return 0; }
    struct rp p; memset(&p, 0, sizeof p);
    p.re = re; p.ar = ar; p.s = p.cur = pat; p.e = pat + n; p.err = err; p.errmax = errmax; p.uni = (flags & WRE_U) != 0;
    err[0] = 0; re->flags = flags; re->top.t = R_GROUP; re->top.a = -1; re->first = -1;
    if (!p.uni && !(flags & WRE_V)) for (uint32_t i = 0; i < n && !re->unid; i++) {   /* SOMA_971 */
        if ((uint8_t)pat[i] >= 0xF0) { for (uint32_t j = 0; j < n; j++) if (pat[j] == '[') re->unid = 1; }
        else if (pat[i] == '\\' && i + 5 < n) { if (pat[i + 1] == 'u' && (pat[i + 2] | 32) == 'd' && wu_ishex(pat[i + 3]) && wu_hexval(pat[i + 3]) >= 8) re->unid = 1; else i++; }
    }
    parse_disj(&p, &re->top);
    if (!p.failed && p.cur < p.e) fail(&p, "parentesis ')' sin abrir");
    if (p.failed) return 0;
    if (!re->top.alts->altnext && re->top.alts->t == R_CHAR && re->top.alts->a < 128 && !(flags & WRE_I)) re->first = re->top.alts->a;
    if (!re->top.alts->altnext && re->top.alts->t == R_REPEAT && re->top.alts->min > 0 && re->top.alts->alts->t == R_CHAR && re->top.alts->alts->a < 128 && !(flags & WRE_I)) re->first = re->top.alts->alts->a;
    orienta_alts(&re->top, 0); analiza_inicio(re);
    return re;
}
int wre_ngroups(const struct wre *re) { return re->ngroups; }
const char *wre_group_name(const struct wre *re, int i) { return i > 0 && i <= re->ngroups ? re->names[i] : 0; }
int wre_por_unidades(const struct wre *re) { return re->unid; }
int wre_flags(const struct wre *re) { return re->flags; }

/* ------------------------------------------------------------------ emparejamiento */
enum { K_ACC, K_LA, K_GROUP, K_REP };
struct cont { int kind; const struct rnode *n; const struct cont *up; int32_t cnt; uint32_t start; };
struct mc { int dlim, con_pila; const struct wre *re; const char *s; uint32_t len; int32_t *caps; int icase, multi, dotall; uint32_t steps; int overflow, depth; uint32_t end; };
#define NONE 0xFFFFFFFFu
#define STEP_LIMIT 6000000u
#define DEPTH_LIMIT_NOSTACK 3000
#define DEPTH_LIMIT_STACK 400000

static int run(struct mc *c, const struct rnode *n, uint32_t i, const struct cont *k);

static uint32_t rd(const struct mc *c, uint32_t i, uint32_t *adv)
{
    uint8_t b = (uint8_t)c->s[i];
    if (b < 0x80) { *adv = 1; return b; }
    uint32_t ch = wu_utf8_next(c->s + i, adv); if (!*adv) *adv = 1;
    return ch;
}
static int in_rs(const struct rnode *n, uint32_t ch)
{
    if (n->a == CL_ORDEN) { int a = 0, b = n->nrs; while (a < b) { int m = (a + b) / 2; if (n->rs[m].hi < ch) a = m + 1; else b = m; } return a < n->nrs && ch >= n->rs[a].lo; }
    for (int i = 0; i < n->nrs; i++) if (ch >= n->rs[i].lo && ch <= n->rs[i].hi) return 1;
    return 0;
}
static uint32_t prev_start(const struct mc *c, uint32_t j) { do { j--; } while (j > 0 && ((uint8_t)c->s[j] & 0xC0) == 0x80); (void)c; return j; }
static inline __attribute__((always_inline)) int cabe1(const struct mc *c, const struct rnode *n, uint32_t ch)
{
    switch (n->t) {
    case R_CHAR: return (uint32_t)n->a == ch || (c->icase && fold(ch) == fold((uint32_t)n->a));
    case R_ANY: return c->dotall || !(ch == '\n' || ch == '\r' || ch == 0x2028 || ch == 0x2029);
    case R_CLASS: {
        int h = in_rs(n, ch);
        if (!h && c->icase) { uint32_t f = fold(ch), u = upper(ch); h = (f != ch && in_rs(n, f)) || (u != ch && in_rs(n, u)); }
        return h != n->neg;
    }
    default: return 0;
    }
}
static uint32_t paso_atras(const struct mc *c, const struct rnode *n, uint32_t i) __attribute__((noinline));      /* SOMA_1342: el signo de antes; da donde empieza */
static uint32_t paso_atras(const struct mc *c, const struct rnode *n, uint32_t i) { if (!i) return NONE; uint32_t adv; const uint32_t j = prev_start(c, i); return cabe1(c, n, rd(c, j, &adv)) ? j : NONE; }
static uint32_t step1(const struct mc *c, const struct rnode *n, uint32_t i)
{
    if (__builtin_expect(n->atras, 0)) return paso_atras(c, n, i);
    if (i >= c->len) return NONE;
    uint32_t adv; const uint32_t ch = rd(c, i, &adv); return cabe1(c, n, ch) ? i + adv : NONE;
}
static int word_at(const struct mc *c, uint32_t i) { return i < c->len && is_word((uint8_t)c->s[i]); }
static int word_before(const struct mc *c, uint32_t i) { return i > 0 && is_word((uint8_t)c->s[i - 1]); }
static int is_nl_before(const struct mc *c, uint32_t i) { return i > 0 && (c->s[i - 1] == '\n' || c->s[i - 1] == '\r'); }
static int is_nl_at(const struct mc *c, uint32_t i) { return i < c->len && (c->s[i] == '\n' || c->s[i] == '\r'); }

/* SOMA_1124: una vuelta mas (o menos) de una repeticion simple */
static uint32_t paso_n(struct mc *c, const struct rnode *n, uint32_t i)
{
    if (n->simple == 1) return step1(c, n->alts, i);
    c->steps++;
    for (const struct rnode *s = n->alts->alts; s; s = s->next) {
        if (s->t != R_REPEAT) { if ((i = step1(c, s, i)) == NONE) return NONE; continue; }
        for (int32_t k = 0; k < s->min; k++) if ((i = step1(c, s->alts, i)) == NONE) return NONE;
    }
    return i;
}
static uint32_t menos_n(const struct mc *c, const struct rnode *n, uint32_t j) { for (int k = n->simple == 1 ? 1 : n->largo; k > 0; k--) if (n->atras) { uint32_t a; (void)rd(c, j, &a); j += a; } else j = prev_start(c, j); return j; }
static int finish(struct mc *c, uint32_t i, const struct cont *k);
static int rep_try(struct mc *c, const struct rnode *n, int32_t cnt, uint32_t i, const struct cont *up);

static int rep_iter(struct mc *c, const struct rnode *n, int32_t cnt, uint32_t i, const struct cont *up)
{
    struct cont nk; nk.kind = K_REP; nk.n = n; nk.up = up; nk.cnt = cnt + 1; nk.start = i;
    int32_t sv[32]; int lo = n->cap_lo, hi = n->cap_hi, ns = 0;
    if (hi >= lo && (hi - lo + 1) * 2 <= 32) { for (int g = lo; g <= hi; g++) { sv[ns++] = c->caps[2 * g]; sv[ns++] = c->caps[2 * g + 1]; c->caps[2 * g] = c->caps[2 * g + 1] = -1; } }
    int r = run(c, n->alts, i, &nk);
    if (!r && ns) { ns = 0; for (int g = lo; g <= hi; g++) { c->caps[2 * g] = sv[ns++]; c->caps[2 * g + 1] = sv[ns++]; } }
    return r;
}
static int rep_try(struct mc *c, const struct rnode *n, int32_t cnt, uint32_t i, const struct cont *up)
{
    if (cnt < n->min) return rep_iter(c, n, cnt, i, up);
    if (n->max >= 0 && cnt >= n->max) return run(c, n->next, i, up);
    if (n->greedy) { if (rep_iter(c, n, cnt, i, up)) return 1; if (c->overflow) return 0; return run(c, n->next, i, up); }
    if (run(c, n->next, i, up)) return 1;
    if (c->overflow) return 0;
    return rep_iter(c, n, cnt, i, up);
}
static int finish(struct mc *c, uint32_t i, const struct cont *k)
{
    switch (k->kind) {
    case K_ACC: c->end = i; return 1;
    case K_LA: return 1;
    case K_GROUP: {
        const struct rnode *g = k->n; int gi = g->a;
        if (gi < 0) return run(c, g->next, i, k->up);
        int32_t o0 = c->caps[2 * gi], o1 = c->caps[2 * gi + 1];
        c->caps[2 * gi] = (int32_t)(g->atras ? i : k->start); c->caps[2 * gi + 1] = (int32_t)(g->atras ? k->start : i);
        if (run(c, g->next, i, k->up)) return 1;
        c->caps[2 * gi] = o0; c->caps[2 * gi + 1] = o1; return 0;
    }
    case K_REP:
        if (i == k->start && k->cnt > k->n->min) return 0;           /* iteracion vacia */
        return rep_try(c, k->n, k->cnt, i, k->up);
    }
    return 0;
}
static int look(struct mc *c, const struct rnode *n, uint32_t i) __attribute__((noinline));
static int look(struct mc *c, const struct rnode *n, uint32_t i)
{
    int32_t sv[2 * (WRE_MAXG + 1)]; int nc = 2 * (c->re->ngroups + 1);
    memcpy(sv, c->caps, (uint32_t)nc * sizeof(int32_t));
    int ok = 0;
    for (const struct rnode *a = n->alts; a && !ok; a = a->altnext) {
        struct cont k = { K_LA, 0, 0, 0, 0 }; ok = run(c, a, i, &k);
        if (c->overflow) return 0;
    }
    if (!ok || n->neg) memcpy(c->caps, sv, (uint32_t)nc * sizeof(int32_t));
    return n->neg ? !ok : ok;
}
/* SOMA_1342: lo que captura un (?=...) que se cumple se deshace si lo de detras no: se quedaba puesto en el camino siguiente */
static int look_y_sigue(struct mc *c, const struct rnode *n, uint32_t i, const struct cont *k) __attribute__((noinline));
static int look_y_sigue(struct mc *c, const struct rnode *n, uint32_t i, const struct cont *k)
{
    int32_t sv[2 * (WRE_MAXG + 1)]; const uint32_t nc = 2 * (uint32_t)(c->re->ngroups + 1) * (uint32_t)sizeof *sv; memcpy(sv, c->caps, nc);
    if (look(c, n, i) && run(c, n->next, i, k)) return 1;
    memcpy(c->caps, sv, nc); return 0;
}
static int backref(struct mc *c, int gi, uint32_t *i, int atras)
{
    if (gi < 1 || gi > c->re->ngroups) return 1;
    int32_t a = c->caps[2 * gi], b = c->caps[2 * gi + 1];
    if (a < 0 || b < 0) return 1;
    uint32_t n = (uint32_t)(b - a);
    if (atras ? n > *i : *i + n > c->len) return 0;
    const uint32_t d = atras ? *i - n : *i;
    for (uint32_t t = 0; t < n; t++) {
        uint8_t x = (uint8_t)c->s[a + (int32_t)t], y = (uint8_t)c->s[d + t];
        if (x != y && !(c->icase && x < 128 && y < 128 && fold(x) == fold(y))) return 0;
    }
    *i = atras ? d : *i + n; return 1;
}
static int run(struct mc *c, const struct rnode *n, uint32_t i, const struct cont *k)
{
    if (++c->depth > c->dlim || (wre_stack_lo && (const char *)__builtin_frame_address(0) < wre_stack_lo)) { c->overflow = 1; c->depth--; return 0; }
    int res = 0;
    for (;;) {
        if (!n) { res = finish(c, i, k); break; }
        if (++c->steps > STEP_LIMIT) { c->overflow = 1; res = 0; break; }
        switch (n->t) {
        case R_EMPTY: break;
        case R_CHAR: case R_ANY: case R_CLASS: { uint32_t j = step1(c, n, i); if (j == NONE) goto out; i = j; break; }
        case R_BOL: if (!(i == 0 || (c->multi && is_nl_before(c, i)))) goto out; break;
        case R_EOL: if (!(i == c->len || (c->multi && is_nl_at(c, i)))) goto out; break;
        case R_WORDB: if (word_before(c, i) == word_at(c, i)) goto out; break;
        case R_NWORDB: if (word_before(c, i) != word_at(c, i)) goto out; break;
        case R_BACK: if (!backref(c, n->a, &i, n->atras)) goto out; break;
        case R_NBACK: {
            int gi = 0; for (int g = 1; g <= c->re->ngroups; g++) if (c->re->names[g] && wu_streq(c->re->names[g], n->name)) { gi = g; break; }
            if (!backref(c, gi, &i, n->atras)) goto out;
            break;
        }
        case R_LOOK: if (c->re->ngroups && !n->neg) { res = look_y_sigue(c, n, i, k); goto out; } if (!look(c, n, i)) goto out; break;
        case R_GROUP: {
            struct cont nk; nk.kind = K_GROUP; nk.n = n; nk.up = k; nk.cnt = 0; nk.start = i;
            for (const struct rnode *a = n->alts; a; a = a->altnext) { if (run(c, a, i, &nk)) { res = 1; goto out; } if (c->overflow) goto out; }
            goto out;
        }
        case R_REPEAT: {
            if (n->simple) {
                uint32_t j = i; int32_t cnt = 0;
                if (n->greedy) {
                    while (n->max < 0 || cnt < n->max) { uint32_t nj = paso_n(c, n, j); if (nj == NONE) break; j = nj; cnt++; }
                    if (cnt < n->min) goto out;
                    for (;;) {
                        if (run(c, n->next, j, k)) { res = 1; goto out; }
                        if (c->overflow || cnt <= n->min) goto out;
                        if (++c->steps > STEP_LIMIT) { c->overflow = 1; goto out; }
                        cnt--; j = menos_n(c, n, j);
                    }
                }
                while (cnt < n->min) { uint32_t nj = paso_n(c, n, j); if (nj == NONE) goto out; j = nj; cnt++; }
                for (;;) {
                    if (run(c, n->next, j, k)) { res = 1; goto out; }
                    if (c->overflow || (n->max >= 0 && cnt >= n->max)) goto out;
                    if (++c->steps > STEP_LIMIT) { c->overflow = 1; goto out; }
                    uint32_t nj = paso_n(c, n, j); if (nj == NONE) goto out; j = nj; cnt++;
                }
            }
            res = rep_try(c, n, 0, i, k); goto out;
        }
        default: goto out;
        }
        n = n->next;
    }
out:
    c->depth--; return res;
}
#include "web_regex_pila.inc"
static int attempt(struct mc *c, uint32_t pos)
{
    if (c->con_pila) return attempt_pila(c, pos);
    int nc = 2 * (c->re->ngroups + 1);
    for (int i = 0; i < nc; i++) c->caps[i] = -1;
    struct cont k = { K_ACC, 0, 0, 0, 0 };
    for (const struct rnode *a = c->re->top.alts; a; a = a->altnext) { if (run(c, a, pos, &k)) return 1; if (c->overflow) { c->overflow = c->depth = 0; c->con_pila = 1; return attempt_pila(c, pos); } }      /* SOMA_1124 */
    return 0;
}
static void mc_init(struct mc *c, const struct wre *re, const char *s, uint32_t len, int32_t *caps)
{
    memset(c, 0, sizeof *c); c->dlim = wre_stack_lo ? DEPTH_LIMIT_STACK : DEPTH_LIMIT_NOSTACK; c->re = re; c->s = s; c->len = len; c->caps = caps;
#ifdef WRE_SOLO_PILA
    c->con_pila = 1;                                                      /* para comprobar el de repuesto con las mismas pruebas */
#endif
    c->icase = (re->flags & WRE_I) != 0; c->multi = (re->flags & WRE_M) != 0; c->dotall = (re->flags & WRE_S) != 0;
}
int wre_match_at(const struct wre *re, const char *s, uint32_t len, uint32_t pos, int32_t *caps)
{
    struct mc c; mc_init(&c, re, s, len, caps);
    if (pos > len) return 0;
    int r = attempt(&c, pos);
    if (r > 0) { caps[0] = (int32_t)pos; caps[1] = (int32_t)c.end; }
    return r;
}
int wre_exec(const struct wre *re, const char *s, uint32_t len, uint32_t start, int32_t *caps)
{
    struct mc c; mc_init(&c, re, s, len, caps);
    if (re->anclado && !(re->flags & WRE_Y) && start > 0) return 0;     /* SOMA_843: ^ sin /m solo empareja en 0 */
    for (uint32_t i = start; i <= len; ) {
        if (re->hay_detras && !(re->flags & WRE_Y)) { const uint32_t *d = re->detras; if (!i) i = 1; while (i <= len && (!(d[(uint8_t)s[i - 1] >> 5] >> ((uint8_t)s[i - 1] & 31) & 1) || (i < len && ((uint8_t)s[i] & 0xC0) == 0x80))) i++; if (i > len) return 0; }      /* SOMA_1342 */
        if (re->first >= 0 && !(re->flags & WRE_Y)) { while (i < len && (uint8_t)s[i] != (uint8_t)re->first) i++; if (i >= len) return 0; }
        else if (re->hay_primeros && !(re->flags & WRE_Y)) {             /* SOMA_843: saltar lo que no puede empezar */
            const uint32_t *pb = re->primeros;
            while (i < len && !(pb[(uint8_t)s[i] >> 5] & (1u << ((uint8_t)s[i] & 31)))) i++;
            if (i >= len) return 0;                                    /* hace falta al menos un caracter */
        }
        int r = attempt(&c, i);
        if (r > 0) { caps[0] = (int32_t)i; caps[1] = (int32_t)c.end; return 1; }
        if (r < 0) return -1;
        if (re->flags & WRE_Y) return 0;
        if (re->anclado) return 0;                                     /* SOMA_843 */
        if (i >= len) break;
        uint32_t adv; rd(&c, i, &adv); i += adv;
    }
    return 0;
}
