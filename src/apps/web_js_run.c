/* SOMA_PARCHE_NAVEGADOR: nucleo del interprete JavaScript (valores, objetos, ambitos, ejecucion). */
#include "web_js_i.h"
#include "web_fault.h"
#include "web_diag.h"
#include <stdarg.h>
/* SOMA_750_GITHUB: ASan no ve los saltos de __builtin_longjmp (si los de longjmp de libc): sin avisarle, la pila que se abandona
 * queda envenenada y con clang las pruebas fallan al azar (gcc tiene la misma regla, pero no se notaba) */
#if defined(WEB_HOST_TEST) && defined(__has_feature)
#if __has_feature(address_sanitizer)
void __asan_handle_no_return(void);
#define JS_ANTES_DE_SALTAR() __asan_handle_no_return()
#endif
#endif
#if defined(WEB_HOST_TEST) && !defined(JS_ANTES_DE_SALTAR) && defined(__SANITIZE_ADDRESS__)
void __asan_handle_no_return(void);
#define JS_ANTES_DE_SALTAR() __asan_handle_no_return()
#endif
#ifdef JS_ANTES_DE_SALTAR
extern char *g_co_lo, *g_co_hi;   /* web_js_co.c */
/* SOMA_1314: en la pila de una corrutina ASan no sabe donde acaba, no limpia nada, y un marco posterior tropieza con las marcas de los abandonados */
void __asan_unpoison_memory_region(void const volatile *addr, size_t size);
__attribute__((no_sanitize_address, noinline)) static void antes_de_saltar(void)
{ char *p = (char *)__builtin_frame_address(0); if (g_co_lo && p >= g_co_lo && p < g_co_hi) __asan_unpoison_memory_region(p, (size_t)(g_co_hi - p)); else __asan_handle_no_return(); }
#undef JS_ANTES_DE_SALTAR
#define JS_ANTES_DE_SALTAR() antes_de_saltar()
#else
#define JS_ANTES_DE_SALTAR() ((void)0)
#endif

enum { C_NORMAL = 0, C_BREAK, C_CONTINUE, C_RETURN };

/* ------------------------------ memoria y cadenas ------------------------------ */
static void *alloc2(struct jrt *rt, uint32_t n, int atomic)
{
    void *p = js_gc_alloc(rt, n, atomic);           /* SOMA 189: monton con recolector (antes una arena que solo crecia) */
    if (!p) {                                       /* sin memoria real: no se puede ni construir el error */
        rt->halted = 1; wu_copy(rt->errbuf, "memoria agotada", sizeof rt->errbuf);
        js_throw(rt, jundef());
    }
    uint32_t tot = js_heap_uso(rt);
    /* SOMA_1123: antes de decir que no hay memoria se recoge, y cuenta lo que esta en uso, no los trozos con huecos. Un buscador de hoteles (React) tiene un rato la pagina
     * vieja y la nueva a la vez: se paraba con la mitad de lo contado ya sin dueno, y la pagina no volvia a contestar a un clic */
    if (tot > rt->heap_cap && !rt->halted) { js_gc_collect(rt); tot = js_heap_uso(rt); if (tot < rt->heap_cap - rt->heap_cap / 16) return p; tot = tot > rt->heap_cap ? tot : rt->heap_cap + 1; }
    if (tot > rt->heap_cap) {
        /* SOMA 188B: la primera vez solo falla el script en curso (RangeError) y queda una reserva de 1/4 del tope para lo que ya
         * estaba en marcha. Agotada tambien la reserva, el interprete se detiene. (El recolector ya ha corrido antes de llegar aqui.) */
        if (!rt->heap_over) {
            rt->heap_over = 1; uint32_t extra = rt->heap_cap / 4; if (extra < (8u << 20)) extra = 8u << 20;
            rt->heap_cap = rt->heap_cap > 0xFFFFFFFFu - extra ? 0xFFFFFFFFu : rt->heap_cap + extra;
            if (rt->heap_cap < tot + (512u << 10)) rt->heap_cap = tot + (512u << 10);
            js_throw_err(rt, E_RANGE, "memoria del script agotada");
        }
        if (!rt->halted) { rt->halted = 1; wu_copy(rt->errbuf, "memoria del script agotada", sizeof rt->errbuf); }
        rt->heap_cap = tot + (512u << 10);  /* reserva para construir el error */
        js_throw_err(rt, E_RANGE, "memoria del script agotada");
    }
    return p;
}
void *js_alloc(struct jrt *rt, uint32_t n) { return alloc2(rt, n, 0); }
static void *js_alloc_raw(struct jrt *rt, uint32_t n) { return alloc2(rt, n, 2); }
void *js_alloc_nodo(struct jrt *rt, uint32_t n) { return alloc2(rt, n, 3); }      /* SOMA_1326: el analisis de un programa, que se suelta en cuanto esta traducido */
void *js_alloc_atomic(struct jrt *rt, uint32_t n) { return alloc2(rt, n, 1); }   /* bloque sin punteros (texto): el recolector no lo recorre */
/* SOMA_344_JS: las cadenas. Construir una cadena con += en un bucle (lo que hacen las paginas para montar HTML) era cuadratico y con
 * una constante enorme: cada concatenacion calculaba la huella de la cadena ENTERA byte a byte, ponia a cero la memoria que iba a
 * copiar encima y la dejaba como memoria con punteros que el recolector recorria entera. Ahora la huella se calcula la primera vez
 * que hace falta (internar, comparar, Map) y se guarda (0 = sin calcular), y el texto va en memoria sin punteros y sin poner a cero. */
static uint32_t hash_bytes(const char *s, uint32_t n) { uint32_t h = wu_hash(s, n); return h ? h : 1u; }
uint32_t js_str_hash(jstr *s) { if (!s->hash) s->hash = hash_bytes(s->d, s->len); return s->hash; }
static jstr *str_alloc(struct jrt *rt, uint32_t n)
{
    jstr *r = (jstr *)alloc2(rt, (uint32_t)sizeof(jstr) + n + 1, 2); r->d = (char *)(r + 1); r->comp = 0;
    r->len = n; r->hash = 0; r->u16 = 0; r->interned = 0; r->solo = 0; r->part = 0; r->cap = 0; r->d[n] = 0;
    return r;
}
jstr *js_str_hueco(struct jrt *rt, uint32_t n) { return str_alloc(rt, n); }   /* de n bytes, por escribir */
/* SOMA_524_CADENAS: una cadena con sitio de sobra detras (para "s += x" en un bucle) */
static jstr *str_alloc_cap(struct jrt *rt, uint32_t n, uint32_t cap)
{
    jstr *r = (jstr *)alloc2(rt, (uint32_t)sizeof(jstr) + cap + 1, 2); r->d = (char *)(r + 1); r->comp = 0;
    r->len = n; r->hash = 0; r->u16 = 0; r->interned = 0; r->solo = 0; r->part = 0; r->cap = cap; r->d[n] = 0;
    return r;
}
jstr *js_str_new(struct jrt *rt, const char *s, uint32_t n)
{
    if (n == 0 && rt->s_empty) return rt->s_empty;
    if (n == 1 && rt->s_chars[0] && (uint8_t)s[0] < 128) return rt->s_chars[(uint8_t)s[0]];
    jstr *r = str_alloc(rt, n);
    memcpy(r->d, s, n); return r;
}
jstr *js_str_cstr(struct jrt *rt, const char *s) { return js_str_new(rt, s, wu_strlen(s)); }
int js_str_eq(const jstr *a, const jstr *b) { return a == b || (a->len == b->len && (!a->hash || !b->hash || a->hash == b->hash) && !memcmp(a->d, b->d, a->len)); }
static void itab_grow(struct jrt *rt)
{
    uint32_t nc = rt->itab_cap ? rt->itab_cap * 2 : 1024; jstr **nt = (jstr **)js_alloc(rt, nc * (uint32_t)sizeof(jstr *));
    for (uint32_t i = 0; i < rt->itab_cap; i++) { jstr *s = rt->itab[i]; if (!s) continue; uint32_t h = js_str_hash(s) & (nc - 1); while (nt[h]) h = (h + 1) & (nc - 1); nt[h] = s; }
    rt->itab = nt; rt->itab_cap = nc;
}
jstr *js_intern(struct jrt *rt, jstr *s)
{
    if (s->interned) return s;
    if (rt->itab_n * 2 >= rt->itab_cap) itab_grow(rt);
    uint32_t sh = js_str_hash(s), h = sh & (rt->itab_cap - 1);
    while (rt->itab[h]) { jstr *t = rt->itab[h]; if (t->len == s->len && js_str_hash(t) == sh && !memcmp(t->d, s->d, s->len)) return t; h = (h + 1) & (rt->itab_cap - 1); }
    s->interned = 1; rt->itab[h] = s; rt->itab_n++; return s;
}
jstr *js_intern_n(struct jrt *rt, const char *s, uint32_t n)
{
    if (rt->itab_cap) {
        uint32_t hh = hash_bytes(s, n), h = hh & (rt->itab_cap - 1);
        while (rt->itab[h]) { jstr *t = rt->itab[h]; if (t->len == n && js_str_hash(t) == hh && !memcmp(t->d, s, n)) return t; h = (h + 1) & (rt->itab_cap - 1); }
    }
    return js_intern(rt, js_str_new(rt, s, n));
}
jstr *js_intern_c(struct jrt *rt, const char *s) { return js_intern_n(rt, s, wu_strlen(s)); }
/* SOMA_968_CADENAS: concatenar copiaba las dos cadenas. Montar un texto largo a trozos (html += ..., o.salida += ..., s = s + a + b)
 * copiaba todo lo anterior en cada paso: 20 000 trozos de 14 bytes movian 2,8 GB, y la memoria se llenaba de copias. A partir de
 * CAD_LARGA la suma es una cabecera nueva sobre el mismo bufer, que crece por el final: solo se copia lo que se anade. */
#define CAD_LARGA 4096u
static jstr *cad_cabecera(struct jrt *rt, struct jcbuf *b, char *d, uint32_t n)
{
    struct jcomp *c = (struct jcomp *)js_alloc(rt, (uint32_t)sizeof *c);
    c->b = b; c->s.d = d; c->s.len = n; c->s.comp = 1; return &c->s;
}
static jstr *cad_alarga(struct jrt *rt, jstr *a, jstr *b, uint32_t n)
{
    struct jcbuf *q = a->comp ? ((struct jcomp *)a)->b : 0;
    uint32_t o = q ? (uint32_t)(a->d - q->d) : 0;
    if (!q || o + a->len != q->usado || o + n > q->cap) {
        uint32_t cap = n + n / 2;
        q = (struct jcbuf *)js_alloc_raw(rt, (uint32_t)sizeof *q + cap); q->cap = cap;
        memcpy(q->d, a->d, a->len); o = 0;
    }
    memcpy(q->d + o + a->len, b->d, b->len); q->usado = o + n; q->d[o + n] = 0;
    jstr *r = cad_cabecera(rt, q, q->d + o, n);
    if (a->u16 && b->len < 64) r->u16 = a->u16 + js_u16len(b);
    return r;
}
/* el final de una cadena larga (los analizadores hacen s = s.slice(n) por cada ficha): los mismos bytes, sin copiar */
jstr *js_str_cola(struct jrt *rt, jstr *s, uint32_t o)
{
    if (s->len - o < CAD_LARGA) return js_str_new(rt, s->d + o, s->len - o);
    s->solo = 0;
    return cad_cabecera(rt, s->comp ? ((struct jcomp *)s)->b : 0, s->d + o, s->len - o);
}
jstr *js_str_concat(struct jrt *rt, jstr *a, jstr *b)
{
    if (!a->len) return b;
    if (!b->len) return a;
    if ((uint64_t)a->len + b->len > (64u << 20)) js_throw_err(rt, E_RANGE, "cadena demasiado larga");
    if (a->len >= 3 && b->len >= 3 && (uint8_t)a->d[a->len - 3] == 0xED && ((uint8_t)a->d[a->len - 2] & 0xF0) == 0xA0 && (uint8_t)b->d[0] == 0xED && ((uint8_t)b->d[1] & 0xF0) == 0xB0 && js_u16_on()) {
        /* SOMA_185: mitad alta suelta + mitad baja suelta = un caracter fuera del plano basico (4 bytes en lugar de 3 + 3) */
        uint32_t hi = 0xD000u | ((uint32_t)((uint8_t)a->d[a->len - 2] & 0x3F) << 6) | ((uint8_t)a->d[a->len - 1] & 0x3Fu);
        uint32_t lo = 0xD000u | ((uint32_t)((uint8_t)b->d[1] & 0x3F) << 6) | ((uint8_t)b->d[2] & 0x3Fu);
        uint32_t cp = 0x10000 + ((hi - 0xD800) << 10) + (lo - 0xDC00); char t[4]; int n = wu_utf8_put(cp, t);
        uint32_t nl = a->len - 3 + (uint32_t)n + b->len - 3;
        jstr *r = str_alloc(rt, nl);
        memcpy(r->d, a->d, a->len - 3); memcpy(r->d + a->len - 3, t, (uint32_t)n); memcpy(r->d + a->len - 3 + n, b->d + 3, b->len - 3);
        return r;
    }
    uint32_t n = a->len + b->len;
    if (n >= CAD_LARGA && a->len > b->len) return cad_alarga(rt, a, b, n);
    jstr *r = str_alloc(rt, n);
    memcpy(r->d, a->d, a->len); memcpy(r->d + a->len, b->d, b->len); return r;
}

/* ------------------------------ errores ------------------------------ */
void js_throw(struct jrt *rt, jv exc)
{
    struct jtry *t = rt->try_top;
    if (!t) { rt->last_exc = exc; rt->exc_pending = 1; rt->halted = 1; for (;;) web_yield(); }
    rt->fr_lanza = rt->fr; rt->fr = t->ses == rt->ses || rt->halted ? t->fr : rt->ses_fr; if (!rt->fr) rt->fr = rt->frs;      /* SOMA_1327: el try es de antes de que hubiera marcos: con 0, la llamada siguiente tiraba el proceso */      /* SOMA_1314: dentro de una corrutina, un try puesto en otra reanudacion: las llamadas que habia al reanudarla ahora */
    t->exc = exc; rt->try_top = t->up; JS_ANTES_DE_SALTAR(); __builtin_longjmp(t->jb, 1);
}
/* SOMA_188: traza al estilo de V8: "Nombre: mensaje\n    at f (script:linea)" con las funciones activas */
void js_fuente_apunta(struct jrt *rt, const char *a, uint32_t len, const char *nom)   /* SOMA_858: este texto es de este script */
{
    if (!a || !nom) return;
    uint32_t i = rt->nfte++ % JS_FUENTES; rt->fte[i].a = a; rt->fte[i].b = a + len; wu_copy(rt->fte[i].nom, nom, sizeof rt->fte[i].nom);
}
static const char *fuente_de(struct jrt *rt, const char *p, const char *def)
{
    if (p) for (uint32_t k = 0; k < JS_FUENTES && k < rt->nfte; k++) { uint32_t i = (rt->nfte - 1 - k) % JS_FUENTES; if (p >= rt->fte[i].a && p < rt->fte[i].b) return rt->fte[i].nom; }
    return def;
}
/* SOMA_1008: de que script es este texto, y el de la funcion que se esta ejecutando: de ahi salen las direcciones de import() */
const char *js_fuente_nombre(struct jrt *rt, const char *p) { return fuente_de(rt, p, 0); }
const char *js_quien_llama(struct jrt *rt)
{
    for (int d = (rt->depth < JS_TRAZA ? rt->depth : JS_TRAZA) - 1; d >= 0; d--) if (rt->fsrc[d]) return fuente_de(rt, rt->fsrc[d], rt->cur_src);
    return rt->cur_src;
}
static void traza_guion(struct jrt *rt, const char *g, const char *def, int line, struct wb *b) { wb_add(b, "\n    at "); wb_add(b, fuente_de(rt, g, def)); if (line > 0) { wb_addc(b, ':'); wb_addint(b, line); } }
void js_stack_trace(struct jrt *rt, const char *head, struct wb *b)
{
    js_bc_lineas(rt); wb_add(b, head);
    const char *src0 = rt->cur_src ? rt->cur_src : "<anonymous>", *src = src0; int line = rt->cur_line, shown = 0;
    const char *g = rt->guion; int gp = rt->guion_prof;                    /* SOMA_1109_ESTADO: el renglon del propio guion (lo que no esta en ninguna funcion) tambien cuenta: los
                                                                            * gestores de anuncios miran en la traza de que archivo viene la llamada */
    for (int d = rt->depth - 1; d >= 0 && shown < 10; d--, shown++) {
        if (g && d + 1 == gp && shown) { traza_guion(rt, g, src0, line, b); shown++; g = 0; }
        if (d >= JS_TRAZA) { line = 0; continue; }
        if (!rt->fsrc[d]) { line = rt->fline[d]; shown--; continue; }      /* SOMA_1008: funciones del propio navegador: como si fueran nativas */
        src = fuente_de(rt, rt->fsrc[d], src0);
        jstr *nm = rt->fstk[d];
        wb_add(b, "\n    at "); if (nm && nm->len) { wb_addn(b, nm->d, nm->len); wb_add(b, " ("); }
        wb_add(b, src); if (line > 0) { wb_addc(b, ':'); wb_addint(b, line); } if (nm && nm->len) wb_addc(b, ')');
        line = rt->fline[d];
    }
    if (g && gp == 0 && shown && shown < 10) traza_guion(rt, g, src0, line, b);
    if (!shown || rt->depth == 0) { wb_add(b, "\n    at "); wb_add(b, src); if (line > 0) { wb_addc(b, ':'); wb_addint(b, line); } }
}
#include "web_js_ingles.inc"
/* SOMA_1324: el texto de lo que se llama, como lo escribe Chrome: a.b.c, a(...).b, (intermediate value).c */
static uint32_t texto_n(struct jrt *rt, const struct jn *n, char *o, uint32_t m, int prof)
{
    uint32_t k = 0; const char *nada = "(intermediate value)";
    if (!n || prof > 8 || m < 32) return wu_copy(o, nada, m);
    if (n->t == N_IDENT && n->str) return wu_copy(o, n->str->d, m);
    if (n->t == N_THIS) return wu_copy(o, "this", m);
    if (n->t == N_NUM) return wu_copy(o, js_num_to_str(rt, n->num)->d, m);
    if (n->t == N_CALL) { k = texto_n(rt, n->a, o, m - 8, prof + 1); return k + wu_copy(o + k, "(...)", m - k); }
    if ((n->t == N_ARRAY || n->t == N_OBJECT) && !n->a) return wu_copy(o, n->t == N_ARRAY ? "[]" : "{}", m);
    if (n->t == N_STR && n->str && !ES_SIM(n->str)) { o[k++] = '"'; k += wu_copy(o + k, n->str->d, m - 3); o[k++] = '"'; o[k] = 0; return k; }
    if (n->t != N_MEMBER) return wu_copy(o, nada, m);
    k = texto_n(rt, n->a, o, m - 16, prof + 1);
    if (n->fl & NF_SHORT) { o[k++] = '.'; return k + wu_copy(o + k, n->b->str ? n->b->str->d : "?", m - k); }
    if (n->b->t == N_IDENT || n->b->t == N_NUM) { o[k++] = '['; k += texto_n(rt, n->b, o + k, m - k - 2, prof + 1); o[k++] = ']'; o[k] = 0; return k; }
    return wu_copy(o, nada, m);
}
/* un valor en pocas letras, para los mensajes */
const char *js_corto(struct jrt *rt, jv v, char *o, uint32_t m)
{
    if (v.t == JT_OBJ) return js_is_callable(v) ? "function" : v.u.o->cls == JC_ARRAY ? "[object Array]" : "#<Object>";
    if (v.t == JT_STR && ES_SIM(v.u.s)) return "Symbol()";
    wu_copy(o, js_tostr(rt, v)->d, m); return o;
}
void js_no_iterable(struct jrt *rt, jv v)
{
    char t[80]; if (!rt->ingles) js_throw_err(rt, E_TYPE, "el valor no es iterable");
    js_throw_err(rt, E_TYPE, "%s is not iterable", js_corto(rt, v, t, sizeof t));
}
void js_no_desestr(struct jrt *rt, jv v)
{
    const char *q = v.t == JT_NULL ? "null" : "undefined"; js_throw_err(rt, E_TYPE, rt->ingles ? "Cannot destructure '%s' as it is %s." : "No se puede desestructurar '%s'", q, q);
}
const char *js_texto(struct jrt *rt, const struct jn *n, char *o, uint32_t m)
{
    if (!rt->ingles) { const struct jstr *s = !n ? 0 : n->t == N_IDENT ? n->str : n->t == N_MEMBER && (n->fl & NF_SHORT) ? n->b->str : 0; return s ? s->d : "la expresion"; }
    texto_n(rt, n, o, m, 0); return o;
}
/* lo mismo, desde el programa como esta escrito (de una funcion ya traducida no queda el arbol) */
const char *js_texto_de(struct jrt *rt, const char *p, uint32_t n, char *o, uint32_t m)
{
    if (!p || !n) return js_texto(rt, 0, o, m);
    uint32_t i = 0; while (i < n && (wu_isalnum(p[i]) || p[i] == '_' || p[i] == '$' || p[i] == '.' || p[i] == '#')) i++;
    if (i == n) { if (!rt->ingles) while (i > 0 && p[i - 1] != '.') i--; else i = 0; const uint32_t k = n - i < m - 1 ? n - i : m - 1; memcpy(o, p + i, k); o[k] = 0; return o; }
    int l = 0; char e[160]; struct jn *g = js_parse(rt, p, n, &l, e, sizeof e), *x = g ? g->b : 0; if (x && x->t == N_EXPR) x = x->a;
    return js_texto(rt, x, o, m);
}
jobj *js_make_error(struct jrt *rt, int kind, const char *msg)
{
    msg = js_ingles(rt, msg);
    jobj *e = js_obj_new(rt, rt->p_errs[kind]); e->cls = JC_ERROR;
    js_def(rt, e, rt->s_message, jstrv(js_str_cstr(rt, msg)), 0);
    static const char *EN[] = { "Error", "TypeError", "ReferenceError", "RangeError", "SyntaxError", "EvalError", "URIError" };
    struct wb b = {0}; char h[240]; wu_copy(h, kind >= 0 && kind < 7 ? EN[kind] : "Error", sizeof h); uint32_t n = wu_strlen(h);
    if (msg && *msg && n + 3 < sizeof h) { h[n++] = ':'; h[n++] = ' '; wu_copy(h + n, msg, sizeof h - n); }
    if (rt->s_stack) { js_stack_trace(rt, h, &b); if (b.p) js_def(rt, e, rt->s_stack, jstrv(js_str_new(rt, b.p, b.len)), 0); }
    wb_free(&b);
    return e;
}
/* SOMA_1324: el error de leer un programa. En una pagina, el mensaje es el de Chrome y el sitio va en la pila; la columna y el trozo quedan para la consola */
jobj *js_err_sintaxis(struct jrt *rt, const char *msg, const char *name, int line)
{
    char m[260]; uint32_t k = wu_copy(m, msg, sizeof m);
    if (!rt->ingles) {
        if (name && k + 4 < sizeof m) { k += wu_copy(m + k, " (", sizeof m - k); k += wu_copy(m + k, name, sizeof m - k - 24); k += wu_copy(m + k, ", linea ", sizeof m - k); }
        else k += wu_copy(m + k, " (linea ", sizeof m - k);
        if (k + 14 < sizeof m) { k += (uint32_t)wu_itoa(line, m + k); m[k++] = ')'; m[k] = 0; }
        return js_make_error(rt, E_SYNTAX, m);
    }
    const char *c = wu_find(m, " (col "); int col = 1; char s[72]; s[0] = 0;
    if (c) { wu_copy(s, c, sizeof s); m[c - m] = 0; col = (int)wu_atoi(s + 6); }
    jobj *e = js_make_error(rt, E_SYNTAX, m); jv st = js_get_c(rt, jobjv(e), "stack");
    if (name && rt->s_stack) {
        struct wb b = {0}; const char *t = st.t == JT_STR ? st.u.s->d : ""; const char *f = t; while (*f && *f != '\n') f++;
        wb_addn(&b, t, (uint32_t)(f - t)); wb_add(&b, "\n    at "); wb_add(&b, name); wb_addc(&b, ':'); wb_addint(&b, line); wb_addc(&b, ':'); wb_addint(&b, col); wb_add(&b, f);
        if (b.p) js_def(rt, e, rt->s_stack, jstrv(js_str_new(rt, b.p, b.len)), 0);
        wb_free(&b);
    }
    wu_copy(rt->sint, s, sizeof rt->sint); rt->sint_e = e;
    return e;
}
void js_throw_err(struct jrt *rt, int kind, const char *fmt, ...)
{
    char buf[300]; va_list ap; va_start(ap, fmt); uint32_t o = 0; fmt = js_ingles(rt, fmt);
    for (const char *f = fmt; *f && o + 2 < sizeof buf; f++) {
        if (*f != '%') { buf[o++] = *f; continue; }
        f++;
        if (*f == 's') { const char *s = va_arg(ap, const char *); if (!s) s = "?"; s = js_ingles(rt, s); while (*s && o + 2 < sizeof buf) buf[o++] = *s++; }
        else if (*f == 'd' || *f == 'u') { int64_t v = *f == 'u' ? (int64_t)va_arg(ap, unsigned) : va_arg(ap, int); char t[16]; wu_itoa(v, t); for (char *q = t; *q && o + 2 < sizeof buf; q++) buf[o++] = *q; }
        else buf[o++] = *f;
    }
    buf[o] = 0; va_end(ap);
    if (kind == E_ERROR && rt->doc && buf[0] >= 'A' && buf[0] <= 'Z') {      /* SOMA_1324: "NotFoundError: ..." es un DOMException con ese nombre, que es lo que miran las paginas (e.name, e.code) */
        uint32_t k = 0; while (buf[k] && wu_isalnum(buf[k])) k++;
        if (k > 5 && buf[k] == ':' && buf[k + 1] == ' ' && wu_strneq(buf + k - 5, "Error", 5)) {
            jv f = js_get_c(rt, jobjv(rt->global), "DOMException");
            if (js_is_callable(f)) { jv a[2]; a[0] = jstrv(js_str_cstr(rt, js_ingles(rt, buf + k + 2))); a[1] = jstrv(js_str_new(rt, buf, k)); js_throw(rt, js_construct(rt, f, a, 2, 0)); }
        }
    }
    jobj *e = rt->p_errs[kind] ? js_make_error(rt, kind, buf) : 0;
    if (!e) { rt->halted = 1; }
    js_throw(rt, e ? jobjv(e) : jundef());
}
void js_check_stack(struct jrt *rt) { if ((char *)__builtin_frame_address(0) < rt->stack_lo) js_throw_err(rt, E_RANGE, "Maximum call stack size exceeded"); }
volatile int js_corta;                   /* SOMA_1327: lo pone el proceso del navegador (websvc.c) y lo quita al acabar la vuelta */
void js_step(struct jrt *rt)
{
    static uint64_t last_yield;          /* SOMA_PARCHE_028_UI: cesion por tiempo (los scripts no congelan la GUI) */
    rt->steps = 0;
    { uint64_t t = web_now_ms(); if (t - last_yield >= 4) { last_yield = t; web_yield(); } }
    if (!rt->halted && rt->task_start && web_now_ms() > rt->task_start && web_now_ms() - rt->task_start > (rt->task_ms ? rt->task_ms : 30000u)) { rt->halted = 1; rt->timed_out = 1; wu_copy(rt->errbuf, "tiempo de ejecucion del script excedido", sizeof rt->errbuf); }   /* SOMA_274_JS: limite configurable. SOMA_858: task_start puede ir por delante (plazo alargado) */
    /* SOMA_1327_ATASCOS: la persona quiere irse (otra pagina, otra pestana, parar): se deja la tarea en marcha, sin que cuente como una de las que pasan del tiempo */
    if (js_corta && !rt->halted && rt->task_start && !rt->fija) { rt->halted = 1; rt->timed_out = 1; rt->cortada = js_corta == 1; wu_copy(rt->errbuf, "script detenido", sizeof rt->errbuf); }
    if (rt->halted) {                               /* script detenido: salta al marco externo saltandose los try/catch del script */
        if (rt->base_try) rt->try_top = rt->base_try;
        js_throw_err(rt, E_ERROR, "%s", rt->errbuf[0] ? rt->errbuf : "script detenido");
    }
}

/* ------------------------------ objetos ------------------------------ */
#define JOBJ_CORTO ((uint32_t)offsetof(jobj, u) + 8u)
/* SOMA_1344: OBJ_PRUEBA=1 (HOST_CFLAGS del banco): los objetos y ambitos cortos llevan basura donde acaban: quien lea lo que no tienen se nota */
#ifndef OBJ_PRUEBA
#define OBJ_PRUEBA 0
#endif
static inline jobj *obj_corto(struct jrt *rt) { if (!OBJ_PRUEBA) return (jobj *)js_alloc(rt, JOBJ_CORTO); jobj *o = (jobj *)js_alloc(rt, sizeof *o); __builtin_memset((char *)o + JOBJ_CORTO, 0x5A, sizeof *o - JOBJ_CORTO); return o; }
jobj *js_obj_new(struct jrt *rt, jobj *proto)
{
    jobj *o = obj_corto(rt); o->proto = proto; o->extensible = 1; return o;
}
/* SOMA_1344: de una clase que guarda algo mas que propiedades y elementos */
static const uint8_t JOBJ_MAS[JC_BIGINT + 1] = { [JC_FUNC] = 24, [JC_REGEXP] = 24, [JC_PROMISE] = 24, [JC_MAP] = 40, [JC_SET] = 40, [JC_HOST] = 16, [JC_GEN] = 16, [JC_ABUF] = 16, [JC_TYPED] = 16, [JC_DVIEW] = 16, [JC_BIGINT] = 16, [JC_ARGS] = 16 };
_Static_assert(sizeof(((jobj *)0)->u.fn) <= 24 && sizeof(((jobj *)0)->u.re) <= 24 && sizeof(((jobj *)0)->u.prom) <= 24 && sizeof(((jobj *)0)->u.map) <= 40 && sizeof(((jobj *)0)->u.host) <= 16 && sizeof(((jobj *)0)->u.big) <= 16, "JOBJ_MAS");
jobj *js_obj_cls(struct jrt *rt, jobj *proto, int cls)
{
    jobj *o = JOBJ_MAS[cls] ? (jobj *)js_alloc(rt, (uint32_t)offsetof(jobj, u) + JOBJ_MAS[cls]) : obj_corto(rt); o->proto = proto; o->extensible = 1; o->cls = (uint8_t)cls; return o;
}
void js_fn_x(struct jrt *rt, jobj *f, jobj *home, struct jn *cls)
{
    if (!f->u.fn.x) { if (!home && !cls) return; f->u.fn.x = (struct jfx *)js_alloc(rt, sizeof(struct jfx)); }
    f->u.fn.x->home = home; if (cls) f->u.fn.x->cls = cls;
}
/* un objeto recien hecho del todo (lo leido de un JSON): se queda con el sitio que usa. Nadie mas tiene todavia sus listas */
void js_justo(struct jrt *rt, jobj *o)
{
    for (int k = 0; k < 2; k++) {
        jv *v = k ? o->el : o->pv; const uint32_t n = k ? o->alen : o->np, c = k ? o->acap : o->cap; if (c < n + 2 + (n >> 3) || c * sizeof(jv) > 2048) continue;
        jv *q = 0; if (n) { q = (jv *)js_alloc(rt, n * (uint32_t)sizeof *q); memcpy(q, v, n * sizeof *q); }
        if (k) { o->el = q; o->acap = n; } else { o->pv = q; o->cap = n; }
        js_gc_free(rt, v, c * (uint32_t)sizeof *v);
    }
}
jobj *js_arr_new(struct jrt *rt, uint32_t cap)
{
    jobj *a = js_obj_new(rt, rt->p_array); a->cls = JC_ARRAY;
    if (cap) { a->el = (jv *)js_alloc(rt, cap * (uint32_t)sizeof(jv)); a->acap = cap; }
    return a;
}
static void arr_reserve(struct jrt *rt, jobj *a, uint32_t need)
{
    if (need <= a->acap) return;
    if (need > (8u << 20)) js_throw_err(rt, E_RANGE, "array demasiado grande");
    uint32_t nc = a->acap ? a->acap * 2 : 4; while (nc < need) nc *= 2;
    jv *ne = (jv *)js_alloc(rt, nc * (uint32_t)sizeof(jv)); if (a->alen) memcpy(ne, a->el, a->alen * sizeof(jv));
    a->el = ne; a->acap = nc;
}
void js_arr_push(struct jrt *rt, jobj *a, jv v) { arr_reserve(rt, a, a->alen + 1); if (IS_HOLE(v)) v.u.n = 0; a->el[a->alen++] = v; }
void js_arr_push_raw(struct jrt *rt, jobj *a, jv v) { arr_reserve(rt, a, a->alen + 1); a->el[a->alen++] = v; }   /* conserva huecos (concat, slice, map) */
jobj *js_array_from(struct jrt *rt, jv *items, uint32_t n)
{
    jobj *a = js_arr_new(rt, n); if (n) { memcpy(a->el, items, n * sizeof(jv)); a->alen = n; } return a;
}
/* ---- SOMA_1004_FORMAS */
static void tabla_ix(struct jrt *rt, struct jtabla *t)
{
    uint32_t nc = 16; while (nc < t->usado * 2 + 4) nc *= 2;
    uint32_t *ix = (uint32_t *)js_alloc_atomic(rt, nc * 4); memset(ix, 0, nc * 4);
    for (uint32_t i = 0; i < t->usado; i++) { uint32_t h = js_str_hash(t->k[i]) & (nc - 1); while (ix[h]) h = (h + 1) & (nc - 1); ix[h] = i + 1; }
    t->ix = ix; t->icap = nc;
}
static void tabla_mete(struct jrt *rt, struct jtabla *t, jstr *key, int fl)
{
    if (t->usado == t->cap) {
        uint32_t nc = t->cap ? t->cap * 2 : 4; jstr **k = (jstr **)js_alloc(rt, nc * (uint32_t)sizeof *k); uint8_t *f = (uint8_t *)js_alloc_atomic(rt, nc);
        if (t->usado) { memcpy(k, t->k, t->usado * sizeof *k); memcpy(f, t->fl, t->usado); }
        t->k = k; t->fl = f; t->cap = nc;
    }
    t->k[t->usado] = key; t->fl[t->usado] = (uint8_t)fl; t->usado++;
    if (t->ix) { if (t->usado * 2 > t->icap) tabla_ix(rt, t); else { uint32_t h = js_str_hash(key) & (t->icap - 1); while (t->ix[h]) h = (h + 1) & (t->icap - 1); t->ix[h] = t->usado; } }
    else if (t->usado > 8) tabla_ix(rt, t);
}
static struct jtabla *tabla_copia(struct jrt *rt, const struct jtabla *a, uint32_t n)
{
    struct jtabla *t = (struct jtabla *)js_alloc(rt, sizeof *t); uint32_t nc = 4; while (nc < n + 1) nc *= 2;
    if (!n) return t;
    t->k = (jstr **)js_alloc(rt, nc * (uint32_t)sizeof *t->k); t->fl = (uint8_t *)js_alloc_atomic(rt, nc); t->cap = nc;
    memcpy(t->k, a->k, n * sizeof *t->k); memcpy(t->fl, a->fl, n); t->usado = n; if (n > 8) tabla_ix(rt, t);
    return t;
}
/* la forma de quien tiene la forma f y gana key; 0 = que se quede una para el solo */
static struct jforma *forma_sig(struct jrt *rt, struct jforma *f, jstr *key, int fl)
{
    if (f->sk == key && f->sf == fl) return FO_SIG(f);
    uint32_t h = js_str_hash(key) + (uint32_t)fl * 7u;
    if (f->mas) for (uint32_t i = h & (f->cmas - 1); f->mas[i]; i = (i + 1) & (f->cmas - 1)) { struct jforma *q = f->mas[i]; if (q->t->k[q->n - 1] == key && q->t->fl[q->n - 1] == fl) return q; }
    if (f->n >= 256 || f->nmas >= (f->n ? 1024u : 16384u) || rt->nformas > 400000) return 0;
    if (rt->nformas == rt->cformas) {
        uint32_t nc = rt->cformas ? rt->cformas * 2 : 1024; struct jforma **q = (struct jforma **)kmalloc(nc * sizeof *q); if (!q) return 0;
        if (rt->nformas) memcpy(q, rt->formas, rt->nformas * sizeof *q);
        if (rt->formas) kfree(rt->formas);
        rt->formas = q; rt->cformas = nc;
    }
    struct jforma *nf = (struct jforma *)js_alloc(rt, sizeof *nf);
    nf->t = f->t->usado == f->n ? f->t : tabla_copia(rt, f->t, f->n); tabla_mete(rt, nf->t, key, fl); nf->n = f->n + 1; nf->de = f; rt->formas[rt->nformas++] = nf;
    if (!f->sk) { f->sk = key; f->sf = (uint8_t)fl; f->sig = ~(uintptr_t)nf; return nf; }
    if ((f->nmas + 1) * 2 > f->cmas) {
        uint32_t nc = f->cmas ? f->cmas * 2 : 8; struct jforma **m = (struct jforma **)js_alloc_atomic(rt, nc * (uint32_t)sizeof *m); memset(m, 0, nc * sizeof *m);
        for (uint32_t i = 0; i < f->cmas; i++) if (f->mas[i]) { struct jforma *q = f->mas[i]; uint32_t j = (js_str_hash(q->t->k[q->n - 1]) + (uint32_t)q->t->fl[q->n - 1] * 7u) & (nc - 1); while (m[j]) j = (j + 1) & (nc - 1); m[j] = q; }
        f->mas = m; f->cmas = nc;
    }
    uint32_t i = h & (f->cmas - 1); while (f->mas[i]) i = (i + 1) & (f->cmas - 1);
    f->mas[i] = nf; f->nmas++; return nf;
}
/* SOMA_1125: al recoger, las formas que ya no tiene nadie se van. Antes se quedaban todas para siempre, y con 60.000 (las hacen los objetos que se usan de
 * diccionario) cada objeto nuevo se llevaba una para el solo: en trivago.es, 677.000 de 1.030.000, el doble de memoria y sin atajos para leer sus propiedades */
void js_formas_poda(struct jrt *rt)
{
    uint32_t k = 0; if (!rt->nformas) return;
    struct jforma *f0 = rt->fo0;
    for (uint32_t i = 0; i <= rt->nformas; i++) {
        struct jforma *f = i < rt->nformas ? rt->formas[i] : f0; if (!f || !js_gc_marcado(rt, f)) continue;
        if (f->sk && !js_gc_marcado(rt, FO_SIG(f))) { f->sk = 0; f->sf = 0; f->sig = 0; }
        if (f->nmas) {
            uint32_t v = 0, m = f->cmas - 1; for (uint32_t j = 0; j < f->cmas; j++) if (f->mas[j] && js_gc_marcado(rt, f->mas[j])) v++;
            if (v != f->nmas) {                                          /* se vuelve a hacer en su sitio: primero juntas, luego cada una donde le toca */
                uint32_t n = 0; for (uint32_t j = 0; j < f->cmas; j++) { struct jforma *q = f->mas[j]; f->mas[j] = 0; if (q && js_gc_marcado(rt, q)) f->mas[n++] = q; }
                struct jforma **t = n ? (struct jforma **)kmalloc(n * sizeof *t) : 0; f->nmas = 0;
                if (t) memcpy(t, f->mas, n * sizeof *t);
                memset(f->mas, 0, f->cmas * sizeof *f->mas);
                for (uint32_t j = 0; t && j < n; j++) { uint32_t h = (js_str_hash(t[j]->t->k[t[j]->n - 1]) + (uint32_t)t[j]->t->fl[t[j]->n - 1] * 7u) & m; while (f->mas[h]) h = (h + 1) & m; f->mas[h] = t[j]; f->nmas++; }
                if (t) kfree(t);
            }
        }
    }
    for (uint32_t i = 0; i < rt->nformas; i++) if (js_gc_marcado(rt, rt->formas[i])) rt->formas[k++] = rt->formas[i];
    rt->nformas = k;
}
static void forma_propia(struct jrt *rt, jobj *o)                        /* desde ahora su forma es solo suya y se puede cambiar */
{
    if (o->fo && o->fo->propia) return;
    struct jforma *f = (struct jforma *)js_alloc(rt, sizeof *f); f->propia = 1; f->n = o->np; f->t = tabla_copia(rt, o->fo ? o->fo->t : 0, o->np); o->fo = f;
}
int js_pos(const jobj *o, jstr *key)
{
    uint32_t n = o->np; if (!n) return -1;
    const struct jtabla *t = o->fo->t; jstr *const *k = t->k;
    if (n <= 8 || !t->ix) { for (uint32_t i = 0; i < n; i++) if (k[i] == key) return (int)i; return -1; }
    uint32_t m = t->icap - 1, h = js_str_hash(key) & m;
    for (uint32_t i; (i = t->ix[h]); h = (h + 1) & m) if (k[i - 1] == key) return i <= n ? (int)i - 1 : -1;
    return -1;
}
struct jprop *js_ver(const jobj *o, int i, struct jprop *p)
{
    if (i < 0) return 0;
    p->key = o->fo->t->k[i]; p->flags = o->fo->t->fl[i];
    if (p->flags & JP_ACC) { struct jacc *a = js_acc(o, i); p->val = a->get; p->set = a->set; } else { p->val = o->pv[i]; p->set = jundef(); }
    return p;
}
void js_flags(struct jrt *rt, jobj *o, int i, int fl) { if (o->fo->t->fl[i] == (uint8_t)fl) return; forma_propia(rt, o); o->fo->t->fl[i] = (uint8_t)fl; }
static void pv_crece(struct jrt *rt, jobj *o, uint32_t h)                /* h: si otros con esta forma han seguido creciendo, se reserva ya para eso */
{
    uint32_t nc = o->np < 8 ? o->np + 2 : o->np + o->np / 2; if (h > nc && h <= o->np + 24) nc = h;
    jv *v = (jv *)js_alloc(rt, nc * (uint32_t)sizeof *v); if (o->np) memcpy(v, o->pv, o->np * sizeof *v);
    o->pv = v; o->cap = nc;
}
static int add_prop(struct jrt *rt, jobj *o, jstr *key, int fl)          /* key, internada y que no este ya. Su sitio */
{
#ifdef WJS_DEBUG_COL
    if (o == rt->p_object && rt->cur_line) { extern int fprintf(void *, const char *, ...); extern void *stderr; fprintf(stderr, "[proto] Object.prototype.%s en l:%d:%d\n", key->d, rt->cur_line, rt->cur_col); }
#endif
    if (!o->fo) { if (!rt->fo0) { rt->fo0 = (struct jforma *)js_alloc(rt, sizeof *rt->fo0); rt->fo0->t = tabla_copia(rt, 0, 0); } o->fo = rt->fo0; }
    struct jforma *f = o->fo, *nf = f->propia ? 0 : forma_sig(rt, f, key, fl);
    if (o->np >= o->cap) pv_crece(rt, o, nf ? nf->t->usado : 0);
    if (nf) o->fo = nf; else { forma_propia(rt, o); f = o->fo; tabla_mete(rt, f->t, key, fl); f->n++; }
    o->pv[o->np] = jundef(); return (int)o->np++;
}
static int dyn_is(struct jrt *rt, jobj *o, jstr *key);
int js_delete(struct jrt *rt, jobj *o, jstr *key)
{
    if (!key->interned) key = js_intern(rt, key);
    if (dyn_is(rt, o, key)) return rt->dyn->del(rt, o, key);
    if (o->cls == JC_PROXY) return js_proxy_delete(rt, o, key);   /* SOMA_188 */
    if ((o->cls == JC_ARRAY || o->cls == JC_ARGS) && key->d[0] >= '0' && key->d[0] <= '9') { int64_t ix = wu_atoi(key->d); if (ix >= 0 && (uint32_t)ix < o->alen) { o->el[ix] = jhole(); return 1; } }
    int i = js_pos(o, key); if (FN_CLS(o) && !o->frozen && o->extensible && (key == rt->s_length || key == rt->s_name)) o->extensible |= key == rt->s_length ? 2 : 4;
    if (i < 0) return 1;
    if (o->frozen || (js_fl(o, i) & JP_NOCONF)) return 0;
    forma_propia(rt, o); struct jtabla *t = o->fo->t; uint32_t q = o->np - (uint32_t)i - 1;
    memmove(&t->k[i], &t->k[i + 1], q * sizeof *t->k); memmove(&t->fl[i], &t->fl[i + 1], q); memmove(&o->pv[i], &o->pv[i + 1], q * sizeof *o->pv);
    o->np--; o->fo->n--; t->usado--; t->k[t->usado] = 0; o->pv[o->np] = jundef(); if (t->ix) tabla_ix(rt, t);
    return 1;
}
void js_def(struct jrt *rt, jobj *o, jstr *key, jv val, int flags)
{
    if (!key->interned) key = js_intern(rt, key);
    int i = js_pos(o, key); if (i < 0) i = add_prop(rt, o, key, (uint8_t)flags); else js_flags(rt, o, i, flags);
    o->pv[i] = val;
}
/* SOMA_1312_JSON: los objetos de una lista suelen ser todos iguales: si el nombre que toca es el que siguio la ultima vez a esta forma, se sabe sin buscarlo */
jstr *js_sig_clave(struct jrt *rt, const jobj *o, const char *s, uint32_t n)
{
    const struct jforma *f = o->fo ? o->fo : rt->fo0; return f && f->sk && f->sk->len == n && !memcmp(f->sk->d, s, n) ? f->sk : 0;
}
void js_def_sig(struct jrt *rt, jobj *o, jstr *k, jv v)
{
    struct jforma *f = o->fo ? o->fo : rt->fo0;
    if (!f || f->sk != k || f->sf != JP_ENUM || f->propia) { js_def(rt, o, k, v, JP_ENUM); return; }
    struct jforma *nf = FO_SIG(f); if (o->np >= o->cap) pv_crece(rt, o, nf->t->usado);
    o->fo = nf; o->pv[o->np++] = v;
}
void js_def_acc(struct jrt *rt, jobj *o, jstr *key, jv getter, jv setter, int flags)
{
    if (!key->interned) key = js_intern(rt, key);
    int i = js_pos(o, key), era = i >= 0 && (js_fl(o, i) & JP_ACC); struct jacc *a = (struct jacc *)js_alloc(rt, sizeof *a); a->get = a->set = jundef();
    if (era) *a = *js_acc(o, i);
    if (getter.t == JT_OBJ) a->get = getter;
    if (setter.t == JT_OBJ) a->set = setter;
    if (i < 0) i = add_prop(rt, o, key, (uint8_t)(flags | JP_ACC)); else js_flags(rt, o, i, flags | JP_ACC);
    o->pv[i] = jobjv((jobj *)(void *)a);
}
void js_set_c(struct jrt *rt, jobj *o, const char *key, jv val) { js_def(rt, o, js_intern_c(rt, key), val, JP_ENUM); }
jobj *js_native(struct jrt *rt, const char *name, jnative f, int nargs, int magic)
{
    jobj *o = js_obj_cls(rt, rt->p_function, JC_NATIVE); o->u.nat.f = f; o->magic = (int16_t)magic; o->flag = (uint8_t)nargs;
    if (name) js_def(rt, o, rt->s_name, jstrv(js_str_cstr(rt, name)), JP_RO);
    return o;
}
void js_method(struct jrt *rt, jobj *o, const char *name, jnative f, int nargs, int magic) { js_def(rt, o, js_intern_c(rt, name), jobjv(js_native(rt, name, f, nargs, magic)), 0); }
void js_getter(struct jrt *rt, jobj *o, const char *name, jnative get, jnative set, int magic)
{
    char b[80]; memcpy(b, "get ", 4); wu_copy(b + 4, name, sizeof b - 4); jobj *G = get ? js_native(rt, b, get, 0, magic) : 0; memcpy(b, "set ", 4); jobj *S = set ? js_native(rt, b, set, 1, magic) : 0;
    if (G) G->lee = 1;      /* SOMA_1009: descriptor.get.call(nodo, otra cosa) escribia (x.com) */
    if (S) S->lee = 2;
    jv g = G ? jobjv(G) : jundef(), s = S ? jobjv(S) : jundef();
    js_def_acc(rt, o, js_intern_c(rt, name), g, s, 0);
}
int js_is_callable(jv v) { return v.t == JT_OBJ && (v.u.o->cls == JC_FUNC || v.u.o->cls == JC_NATIVE || v.u.o->cls == JC_BOUND || (v.u.o->cls == JC_PROXY && js_proxy_callable(v.u.o))); }

/* ------------------------------ conversiones ------------------------------ */
jstr *js_num_to_str(struct jrt *rt, f64 n)
{
    if (f64_is_int(n) && f64_lt(f64_abs(n), 0x4130000000000000ULL /* 2^20 */)) {
        int32_t v = (int32_t)f64_to_i64(n);
        if (v >= 0 && v < 10) return rt->s_chars['0' + v];
        char t[16]; int l = wu_itoa(v, t); return js_str_new(rt, t, (uint32_t)l);
    }
    char buf[80]; int l = f64_to_str(n, buf, 10); return js_str_new(rt, buf, (uint32_t)l);
}
static jstr *func_src(struct jrt *rt, jobj *f)
{
    if (f->cls == JC_FUNC && FN_CLASE(f) && FN_CLASE(f)->p) { struct jfi *ci = FN_CLASE(f)->p; if (ci->src) return js_str_new(rt, ci->src, ci->srclen); }   /* SOMA 188B: una clase devuelve su texto completo */
    if (f->cls == JC_FUNC && f->u.fn.node && f->u.fn.node->p) { struct jfi *fi = f->u.fn.node->p; if (fi->src) return js_str_new(rt, fi->src, fi->srclen); }
    return js_str_cstr(rt, "function () { [native code] }");
}
jv js_toprim(struct jrt *rt, jv v, int hint_str)
{
    if (v.t != JT_OBJ) return v;
    jobj *o = v.u.o;
    if (o->cls == JC_BIGINT) return hint_str == 1 ? jstrv(js_big_tostr(rt, v, 10)) : jnum(js_big_tonum(v));   /* SOMA 188B */
    /* SOMA_968: Symbol.toPrimitive (y las fechas, que al sumarse dan texto). hint_str: 0 numero, 1 texto, 2 lo que toque (+, ==) */
    jv tp = js_get(rt, v, js_intern_c(rt, "\377\376toPrimitive"));
    if (js_is_callable(tp)) {
        jv h = jstrv(js_intern_c(rt, hint_str == 1 ? "string" : hint_str ? "default" : "number")), r = js_call(rt, tp, v, &h, 1);
        if (r.t != JT_OBJ || r.u.o->cls == JC_BIGINT) return r;
        js_throw_err(rt, E_TYPE, "No se puede convertir el objeto a un valor primitivo");
    }
    if (hint_str == 2) hint_str = o->cls == JC_DATE;
    jstr *first = hint_str ? js_intern_c(rt, "toString") : js_intern_c(rt, "valueOf"), *second = hint_str ? js_intern_c(rt, "valueOf") : js_intern_c(rt, "toString");
    for (int i = 0; i < 2; i++) {
        jv f = js_get(rt, v, i ? second : first);
        if (js_is_callable(f)) { jv r = js_call(rt, f, v, 0, 0); if (r.t != JT_OBJ) return r; }
    }
    (void)o; js_throw_err(rt, E_TYPE, "No se puede convertir el objeto a un valor primitivo"); return jundef();
}
/* SOMA_1318: el nombre de una propiedad: un simbolo se queda como es. Para un texto, js_tostr, que con un simbolo da error, como manda la norma */
jstr *js_tokey(struct jrt *rt, jv v) { if (v.t == JT_STR) return v.u.s; if (v.t == JT_OBJ) { v = js_toprim(rt, v, 1); if (v.t == JT_STR) return v.u.s; } return js_tostr(rt, v); }
jstr *js_tostr(struct jrt *rt, jv v)
{
    switch (v.t) {
    case JT_UNDEF: return rt->s_undefined; case JT_NULL: return rt->s_null; case JT_BOOL: return v.u.b ? rt->s_true : rt->s_false;
    case JT_NUM: return js_num_to_str(rt, v.u.n); case JT_STR: if (ES_SIM(v.u.s)) js_throw_err(rt, E_TYPE, "Cannot convert a Symbol value to a string"); return v.u.s;
    default: { jv p = js_toprim(rt, v, 1); if (p.t == JT_STR && p.u.s->len > 2 && p.u.s->d[0] == '\377' && p.u.s->d[1] == '\376') js_throw_err(rt, E_TYPE, "Cannot convert a Symbol value to a string"); return js_tostr(rt, p); }   /* SOMA_1006 */
    }
}
static f64 str_to_num(const char *s, uint32_t n)
{
    uint32_t i = 0; while (i < n && (wu_isspace(s[i]) || (uint8_t)s[i] == 0xC2)) i++;
    uint32_t e = n; while (e > i && wu_isspace(s[e - 1])) e--;
    if (i == e) return F64_ZERO;
    char buf[400]; uint32_t l = e - i; if (l >= sizeof buf) l = sizeof buf - 1; memcpy(buf, s + i, l); buf[l] = 0;
    if (buf[0] == '0' && l > 2 && (buf[1] | 32) == 'x') { f64 v = 0; for (uint32_t k = 2; k < l; k++) { if (!wu_ishex(buf[k])) return F64_NAN; v = f64_add(f64_mul(v, f64_from_i32(16)), f64_from_i32(wu_hexval(buf[k]))); } return v; }
    if (buf[0] == '0' && l > 2 && (buf[1] | 32) == 'b') { f64 v = 0; for (uint32_t k = 2; k < l; k++) { if (buf[k] != '0' && buf[k] != '1') return F64_NAN; v = f64_add(f64_mul(v, f64_from_i32(2)), f64_from_i32(buf[k] - '0')); } return v; }
    if (buf[0] == '0' && l > 2 && (buf[1] | 32) == 'o') { f64 v = 0; for (uint32_t k = 2; k < l; k++) { if (buf[k] < '0' || buf[k] > '7') return F64_NAN; v = f64_add(f64_mul(v, f64_from_i32(8)), f64_from_i32(buf[k] - '0')); } return v; }
    const char *p = buf; int neg = 0;
    if (wu_streq(p, "Infinity") || wu_streq(p, "+Infinity")) return F64_INF;
    if (wu_streq(p, "-Infinity")) return F64_NINF;
    if (*p == '+' || *p == '-') { neg = *p == '-'; p++; }
    if (!(wu_isdigit(*p) || (*p == '.' && wu_isdigit(p[1])))) return F64_NAN;
    const char *end; f64 v = f64_parse(p, &end); if (!end || *end) return F64_NAN;
    return neg ? f64_neg(v) : v;
}
f64 js_tonum(struct jrt *rt, jv v)
{
    switch (v.t) {
    case JT_UNDEF: return F64_NAN; case JT_NULL: return F64_ZERO; case JT_BOOL: return v.u.b ? F64_ONE : F64_ZERO;
    case JT_NUM: return v.u.n; case JT_STR: if (ES_SIM(v.u.s)) js_throw_err(rt, E_TYPE, "Cannot convert a Symbol value to a number"); return str_to_num(v.u.s->d, v.u.s->len);
    default: return js_tonum(rt, js_toprim(rt, v, 0));
    }
}
int js_truthy(jv v)
{
    switch (v.t) {
    case JT_UNDEF: case JT_NULL: return 0; case JT_BOOL: return v.u.b; case JT_NUM: return !(f64_abs(v.u.n) == 0 || f64_is_nan(v.u.n));
    case JT_STR: return v.u.s->len != 0; default: return !(v.u.o->cls == JC_BIGINT && js_big_is_zero(v));
    }
}
jobj *js_toobj(struct jrt *rt, jv v)
{
    if (v.t == JT_OBJ) return v.u.o;
    if (v.t <= JT_NULL) js_throw_err(rt, E_TYPE, "No se puede convertir undefined o null a objeto");
    /* SOMA_858_CHATGPT: Object(simbolo) es un envoltorio de Symbol (antes, de String): core-js mira Object(s) instanceof Symbol y, si no,
     * cree que no hay simbolos nativos y pone los suyos (cadenas): URLSearchParams y demas dejaban de ser iterables con for-of */
    int es_sim = v.t == JT_STR && v.u.s->len > 2 && v.u.s->d[0] == '\377' && v.u.s->d[1] == '\376' && rt->p_symbol;
    jobj *o = js_obj_new(rt, es_sim ? rt->p_symbol : v.t == JT_STR ? rt->p_string : v.t == JT_NUM ? rt->p_number : rt->p_boolean);
    o->cls = v.t == JT_STR ? JC_STRING : v.t == JT_NUM ? JC_NUMBER : JC_BOOL; o->el = (jv *)js_alloc(rt, sizeof(jv)); o->el[0] = v; return o;
}
const char *js_typeof(struct jrt *rt, jv v)
{
    (void)rt;
    switch (v.t) {
    case JT_UNDEF: return "undefined"; case JT_NULL: return "object"; case JT_BOOL: return "boolean"; case JT_NUM: return "number";
    case JT_STR: return (v.u.s->len > 2 && v.u.s->d[0] == '\377' && v.u.s->d[1] == '\376') ? "symbol" : "string";
    default: return v.u.o->cls == JC_BIGINT ? "bigint" : js_is_callable(v) ? "function" : "object";
    }
}
int js_strict_eq(jv a, jv b)
{
    if (a.t != b.t) return 0;
    switch (a.t) {
    case JT_UNDEF: case JT_NULL: return 1; case JT_BOOL: return a.u.b == b.u.b; case JT_NUM: return f64_eq(a.u.n, b.u.n);
    case JT_STR: return js_str_eq(a.u.s, b.u.s); default: return a.u.o == b.u.o || (a.u.o->cls == JC_BIGINT && b.u.o->cls == JC_BIGINT && js_big_same(a, b));
    }
}
int js_same_zero(jv a, jv b)
{
    if (a.t == JT_NUM && b.t == JT_NUM && f64_is_nan(a.u.n) && f64_is_nan(b.u.n)) return 1;
    return js_strict_eq(a, b);
}
int js_loose_eq(struct jrt *rt, jv a, jv b)
{
    if (js_is_big(a) || js_is_big(b)) return js_big_eq(rt, a, b);   /* SOMA 188B */
    if (a.t == b.t) return js_strict_eq(a, b);
    if ((a.t == JT_STR && ES_SIM(a.u.s) && b.t != JT_OBJ) || (b.t == JT_STR && ES_SIM(b.u.s) && a.t != JT_OBJ)) return 0;
    if (IS_NULLISH(a) && IS_NULLISH(b)) return 1;
    if (IS_NULLISH(a) || IS_NULLISH(b)) return 0;
    if (a.t == JT_OBJ && b.t != JT_OBJ) return js_loose_eq(rt, js_toprim(rt, a, 2), b);
    if (b.t == JT_OBJ && a.t != JT_OBJ) return js_loose_eq(rt, a, js_toprim(rt, b, 2));
    return f64_eq(js_tonum(rt, a), js_tonum(rt, b));
}
static inline int f64_es_int(f64 a, int32_t *o)
{
    if (a == 0) { *o = 0; return 1; }
    uint32_t e = (uint32_t)(a >> 52) & 0x7FFu;
    if (e < 1023u || e > 1023u + 29u) return 0;
    uint32_t sh = 52u - (e - 1023u);
    uint64_t m = (a & 0xFFFFFFFFFFFFFull) | (1ull << 52);
    if (m & ((1ull << sh) - 1)) return 0;
    int32_t v = (int32_t)(m >> sh);
    *o = (a >> 63) ? -v : v; return 1;
}
int js_to_index(struct jrt *rt, jv v, int64_t *out)
{
    (void)rt;
    if (v.t == JT_NUM) { if (f64_is_int(v.u.n) && !(v.u.n >> 63) && f64_lt(v.u.n, 0x41E0000000000000ULL)) { *out = f64_to_i64(v.u.n); return 1; } return 0; }
    if (v.t == JT_STR && v.u.s->len && v.u.s->len < 10 && v.u.s->d[0] >= '0' && v.u.s->d[0] <= '9') {
        if (v.u.s->d[0] == '0' && v.u.s->len > 1) return 0;
        int64_t r = 0; for (uint32_t i = 0; i < v.u.s->len; i++) { if (v.u.s->d[i] < '0' || v.u.s->d[i] > '9') return 0; r = r * 10 + (v.u.s->d[i] - '0'); }
        *out = r; return 1;
    }
    return 0;
}
/* SOMA_345_NAVEGADOR_REAL: el "prototype" de una funcion se crea la primera vez que se lee (js_get). Object.defineProperty,
 * getOwnPropertyDescriptor, hasOwnProperty y la lista de claves propias no lo leen: no lo encontraban, y Babel, que hace
 * Object.defineProperty(Clase, "prototype", {writable: false}) en cada clase, la dejaba sin prototipo ("Cannot call a class as a
 * function" en 20minutos.es). Antes de mirar las propiedades propias de una funcion se crea el que falte. */
void js_fn_proto_ensure(struct jrt *rt, jv v)
{
    if (v.t != JT_OBJ) return;
    jobj *o = v.u.o;
    if (o->cls != JC_FUNC || !o->u.fn.node || (o->u.fn.node->fl & (NF_ARROW | NF_METHOD | NF_GETTER | NF_SETTER))) return;
    if (js_pos(o, rt->s_prototype) < 0) (void)js_get(rt, v, rt->s_prototype);
}

/* ------------------------------ acceso a propiedades ------------------------------ */
static jv proto_of_prim(struct jrt *rt, jv v) { return jobjv(v.t == JT_STR ? rt->p_string : v.t == JT_NUM ? rt->p_number : rt->p_boolean); }
static jv get_from(struct jrt *rt, jobj *start, jv self, jstr *key)
{
    for (jobj *o = start; o; o = o->proto) {
        if (o->cls == JC_PROXY) return js_proxy_get(rt, o, key, self);   /* SOMA_188 */
        int i = js_pos(o, key);
        if (i >= 0) {
            if (js_fl(o, i) & JP_ACC) { jv g = js_acc(o, i)->get; if (g.t != JT_OBJ) return jundef(); return js_call(rt, g, self, 0, 0); }
            return o->pv[i];
        }
        if (FN_CLS(o) && !((o->extensible & 6) && (key == rt->s_length || key == rt->s_name) && !FN_SUYA(rt, o, key))) {
            if (key == rt->s_prototype && o->cls == JC_FUNC && o->u.fn.node && !(o->u.fn.node->fl & (NF_ARROW | NF_METHOD | NF_GETTER | NF_SETTER))) {
                int gen = o->u.fn.node->fl & NF_GEN; jobj *pr = js_obj_new(rt, !gen ? rt->p_object : (o->u.fn.node->fl & NF_ASYNC) ? rt->p_asyncgen : rt->p_generator); if (!gen) js_def(rt, pr, rt->s_constructor, jobjv(o), 0); js_def(rt, o, rt->s_prototype, jobjv(pr), JP_NOCONF); return jobjv(pr);
            }
            if (key == rt->s_name && o->cls == JC_FUNC && o->u.fn.node) return jstrv(o->u.fn.node->str ? o->u.fn.node->str : o->u.fn.node->p && ((struct jfi *)o->u.fn.node->p)->name ? ((struct jfi *)o->u.fn.node->p)->name : rt->s_empty);
            if (key == rt->s_name && o->cls == JC_BOUND && o->el) { jstr *bn = js_tostr(rt, js_get(rt, o->el[0], key)); return jstrv(js_str_concat(rt, js_str_cstr(rt, "bound "), bn)); }
            if (key == rt->s_length) { if (o->cls == JC_FUNC && o->u.fn.node && o->u.fn.node->p) return jint(((struct jfi *)o->u.fn.node->p)->nparams); if (o->cls == JC_BOUND && o->el) { int bl = f64_to_i32(js_tonum(rt, js_get(rt, o->el[0], key))) - ((int)o->alen - 2); return jint(bl > 0 ? bl : 0); } return jint(o->cls == JC_NATIVE ? o->flag : 0); }
        }
    }
    if (start == rt->global && rt->dyn && rt->dyn->global) { int f = 0; jv v = rt->dyn->global(rt, key, &f); if (f) return v; }   /* SOMA_959_POR_ID */
    if (start == rt->global && web_diag_hook && key->d[0] >= 'A' && key->d[0] <= 'Z') web_diag_hook('A', key->d, key->len);   /* SOMA_959_DIAGNOSTICO */
    return jundef();
}
static int dyn_is(struct jrt *rt, jobj *o, jstr *key)
{
    if (o->cls != JC_HOST || !(o->flag & 1) || !rt->dyn) return 0;
    for (jobj *q = o; q; q = q->proto) if (js_pos(q, key) >= 0) return 0;
    return 1;
}
jv js_get(struct jrt *rt, jv obj, jstr *key)
{
    if (!key->interned) key = js_intern(rt, key);
    switch (obj.t) {
    case JT_OBJ: {
        jobj *o = obj.u.o;
        if (o->cls == JC_PROXY) return js_proxy_get(rt, o, key, obj);   /* SOMA_188 */
        if (dyn_is(rt, o, key)) { int found = 0; jv v = rt->dyn->get(rt, o, key, &found); if (found) return v; }
        if (o->cls == JC_ARRAY || o->cls == JC_ARGS) {
            LISTA_AL_DIA(rt, o);
            if (key == rt->s_length) return jint(o->alen);
            if (key->d[0] >= '0' && key->d[0] <= '9') { int64_t ix; if (js_to_index(rt, jstrv(key), &ix)) { if ((uint32_t)ix >= o->alen) return jundef(); jv ev = o->el[ix]; if (IS_HOLE(ev)) ev.u.n = 0; return ev; } }
            if (o->cls == JC_ARGS && (o->flag & 4) && rt->dyn) { jv r = get_from(rt, o, obj, key); if (r.t == JT_UNDEF) { int found = 0; jv v = rt->dyn->named(rt, o, key, &found); if (found) return v; } return r; }   /* form.elements.nombre */
        } else if (o->cls == JC_TYPED) {                                    /* SOMA_186 */
            if (key == rt->s_length) return jint(js_ta_length(o));
            if (key->d[0] >= '0' && key->d[0] <= '9') { int64_t ix; if (js_to_index(rt, jstrv(key), &ix)) return (uint64_t)ix < js_ta_length(o) ? js_ta_get(o, (uint32_t)ix) : jundef(); }
        } else if (o->cls == JC_STRING) {
            jstr *s = o->el[0].u.s;
            if (key == rt->s_length) return jint(js_u16len(s));
            int64_t ix; if (js_to_index(rt, jstrv(key), &ix)) { jstr *c = (uint64_t)ix < js_u16len(s) ? js_u16_char(rt, s, (uint32_t)ix) : 0; return c ? jstrv(c) : jundef(); }
        }
        if (o->cls == JC_HOST && (o->flag & 2) && rt->dyn && rt->dyn->named) {   /* SOMA_187A */
            jv r = get_from(rt, o, obj, key);
            if (r.t == JT_UNDEF) { int found = 0; jv v = rt->dyn->named(rt, o, key, &found); if (found) return v; }
            return r;
        }
        return get_from(rt, o, obj, key);
    }
    case JT_STR: {
        jstr *s = obj.u.s;
        if (key == rt->s_length) return jint(js_u16len(s));
        if (key->d[0] >= '0' && key->d[0] <= '9') { int64_t ix; if (js_to_index(rt, jstrv(key), &ix)) { jstr *c = (uint64_t)ix < js_u16len(s) ? js_u16_char(rt, s, (uint32_t)ix) : 0; return c ? jstrv(c) : jundef(); } }
        if (key->len == 11 && s->len > 2 && s->d[0] == '\377' && s->d[1] == '\376' && !memcmp(key->d, "description", 11)) return js_sym_description(rt, s);   /* SOMA_187 */
        if (s->len > 2 && s->d[0] == '\377' && s->d[1] == '\376') return get_from(rt, rt->p_symbol, obj, key);   /* SOMA_1006 */
        return get_from(rt, rt->p_string, obj, key);
    }
    case JT_NUM: case JT_BOOL: return get_from(rt, proto_of_prim(rt, obj).u.o, obj, key);
    default: js_throw_err(rt, E_TYPE, "No se pueden leer propiedades de %s (leyendo '%s')", obj.t == JT_NULL ? "null" : "undefined", key->d); return jundef();
    }
}
jv js_get_c(struct jrt *rt, jv obj, const char *key) { return js_get(rt, obj, js_intern_c(rt, key)); }
jv js_getv(struct jrt *rt, jv obj, jv key)
{
    if (obj.t == JT_OBJ && key.t == JT_NUM) {
        jobj *o = obj.u.o;
        if (o->cls == JC_ARRAY || o->cls == JC_ARGS) {
            int64_t ix; int32_t k; LISTA_AL_DIA(rt, o); if (f64_es_int(key.u.n, &k) && k >= 0) { if ((uint32_t)k >= o->alen) return jundef(); jv ev = o->el[k]; if (IS_HOLE(ev)) ev.u.n = 0; return ev; }   /* SOMA_1007 */
            if (js_to_index(rt, key, &ix)) { if ((uint32_t)ix >= o->alen) return jundef(); jv ev = o->el[ix]; if (IS_HOLE(ev)) ev.u.n = 0; return ev; } }
        if (o->cls == JC_TYPED) { int64_t ix; if (js_to_index(rt, key, &ix)) return (uint64_t)ix < js_ta_length(o) ? js_ta_get(o, (uint32_t)ix) : jundef(); }   /* SOMA_186 */
    }
    if (obj.t == JT_STR && key.t == JT_NUM) { int64_t ix; if (js_to_index(rt, key, &ix)) { jstr *c = (uint64_t)ix < js_u16len(obj.u.s) ? js_u16_char(rt, obj.u.s, (uint32_t)ix) : 0; return c ? jstrv(c) : jundef(); } }
    if (key.t != JT_STR) key = jstrv(js_tokey(rt, key.t == JT_OBJ ? js_toprim(rt, key, 1) : key));
    return js_get(rt, obj, key.u.s);
}
static void arr_set_len(struct jrt *rt, jobj *a, uint32_t n)
{
    if (n > a->alen) { arr_reserve(rt, a, n); for (uint32_t i = a->alen; i < n; i++) a->el[i] = jhole(); }
    a->alen = n;
}
void js_put(struct jrt *rt, jv obj, jstr *key, jv val)
{
    if (!key->interned) key = js_intern(rt, key);
    if (obj.t != JT_OBJ) {
        if (obj.t <= JT_NULL) js_throw_err(rt, E_TYPE, "No se pueden asignar propiedades de %s (asignando '%s')", obj.t == JT_NULL ? "null" : "undefined", key->d);
        return;
    }
    jobj *o = obj.u.o;
    if (o->cls == JC_PROXY) { js_proxy_set(rt, o, key, val, obj); return; }   /* SOMA_188 */
    if (dyn_is(rt, o, key)) { rt->dyn->put(rt, o, key, val); return; }
    /* SOMA_859_WEBS: el "prototype" perezoso de una funcion es propio aunque aun no exista: asignarlo no mira la cadena. tslib hace
     * Object.setPrototypeOf(Hija, Madre) y luego Hija.prototype = ...; si Madre tiene prototype de solo lectura (clases de Babel),
     * la asignacion se perdia y ObservableQuery de Apollo (Twitch) no heredaba de Observable */
    if (key == rt->s_prototype && o->cls == JC_FUNC && o->u.fn.node && !(o->u.fn.node->fl & (NF_ARROW | NF_METHOD | NF_GETTER | NF_SETTER)) && js_pos(o, key) < 0) {
        if (!o->frozen && o->extensible) js_def(rt, o, key, val, JP_NOCONF);
        return;
    }
    if (o->cls == JC_ARGS && (o->flag & 4) && (key == rt->s_length || (key->d[0] >= '0' && key->d[0] <= '9'))) return;   /* una lista del DOM no se escribe */
    if (o->cls == JC_ARRAY || o->cls == JC_ARGS) {
        if (key == rt->s_length) { f64 n = js_tonum(rt, val); if (!f64_is_int(n) || (n >> 63)) js_throw_err(rt, E_RANGE, "Longitud de array no valida"); if (!o->frozen && !o->magic) arr_set_len(rt, o, (uint32_t)f64_to_i64(n)); return; }
        int64_t ix; if (key->d[0] >= '0' && key->d[0] <= '9' && js_to_index(rt, jstrv(key), &ix)) {
            if (o->frozen) return;
            if ((uint64_t)ix > o->alen + (1u << 22)) js_throw_err(rt, E_RANGE, "indice de array demasiado grande");
            if ((uint32_t)ix >= o->alen) arr_set_len(rt, o, (uint32_t)ix + 1);
            o->el[ix] = val; return;
        }
    }
    if (o->cls == JC_TYPED && key->d[0] >= '0' && key->d[0] <= '9') { int64_t ix; if (js_to_index(rt, jstrv(key), &ix)) { if (!o->frozen) js_ta_set(rt, o, (uint32_t)(ix > 0xFFFFFFFFll ? 0xFFFFFFFFu : ix), val); return; } }   /* SOMA_186 */
    int i = js_pos(o, key);
    if (i >= 0) {
        int fl = js_fl(o, i);
        if (fl & JP_ACC) { jv s = js_acc(o, i)->set; if (s.t == JT_OBJ) js_call(rt, s, obj, &val, 1); return; }
        if ((fl & JP_RO) || o->frozen) return;
        o->pv[i] = val; return;
    }
    if (FN_CLS(o) && FN_SUYA(rt, o, key)) return;                       /* f.name = 'x': no se escribe (con defineProperty, si) */
    for (jobj *q = o->proto; q; q = q->proto) {
        while (q->cls == JC_PROXY) { jobj *t = js_proxy_sin_set(rt, q); if (!t) { js_proxy_set(rt, q, key, val, obj); return; } q = t; }      /* SOMA_1038: Object.create(proxy).x = v pasa por su set; si no tiene, se queda en el objeto */
        int k = js_pos(q, key);
        if (k >= 0) { int fl = js_fl(q, k); if (fl & JP_ACC) { jv s = js_acc(q, k)->set; if (s.t == JT_OBJ && (s.u.o->flag & 128)) break;      /* SOMA_1039: __blanda: se queda en el objeto, sin llamar a nadie */
            if (s.t == JT_OBJ) js_call(rt, s, obj, &val, 1);
            return; } if (fl & JP_RO) return; break; }
    }
    if (!o->extensible || o->frozen) return;
    i = add_prop(rt, o, key, JP_ENUM); o->pv[i] = val;
}
void js_putv(struct jrt *rt, jv obj, jv key, jv val)
{
    if (obj.t == JT_OBJ && key.t == JT_NUM && (obj.u.o->cls == JC_ARRAY || (obj.u.o->cls == JC_ARGS && !(obj.u.o->flag & 4))) && !obj.u.o->frozen) {
        int64_t ix; int32_t k; int fac = f64_es_int(key.u.n, &k) && k >= 0; if (fac) ix = k;
        if ((fac || js_to_index(rt, key, &ix)) && (uint64_t)ix <= obj.u.o->alen + (1u << 22)) {
            jobj *a = obj.u.o; if ((uint32_t)ix >= a->alen) arr_set_len(rt, a, (uint32_t)ix + 1); if (IS_HOLE(val)) val.u.n = 0; a->el[ix] = val; return;
        }
    }
    if (obj.t == JT_OBJ && key.t == JT_NUM && obj.u.o->cls == JC_TYPED && !obj.u.o->frozen) { int64_t ix; if (js_to_index(rt, key, &ix)) { js_ta_set(rt, obj.u.o, (uint32_t)(ix > 0xFFFFFFFFll ? 0xFFFFFFFFu : ix), val); return; } }   /* SOMA_186 */
    if (key.t != JT_STR) key = jstrv(js_tokey(rt, key.t == JT_OBJ ? js_toprim(rt, key, 1) : key));
    js_put(rt, obj, key.u.s, val);
}
int js_has(struct jrt *rt, jobj *o, jstr *key)
{
    if (!key->interned) key = js_intern(rt, key);
    if (dyn_is(rt, o, key) && rt->dyn->has(rt, o, key)) return 1;
    if (((o->cls == JC_ARGS && (o->flag & 4)) || (o->cls == JC_HOST && (o->flag & 2) && rt->dyn && rt->dyn->named)) && rt->dyn) { int found = 0; (void)rt->dyn->named(rt, o, key, &found); if (found) return 1; }      /* SOMA_1039: 'campo' in formulario */
    for (jobj *q = o; q; q = q->proto) {
        if (q->cls == JC_PROXY) return js_proxy_has(rt, q, key);   /* SOMA_188 */
        if ((q->cls == JC_ARRAY || q->cls == JC_ARGS)) { LISTA_AL_DIA(rt, q); if (key == rt->s_length) return 1; int64_t ix; if (key->d[0] >= '0' && key->d[0] <= '9' && js_to_index(rt, jstrv(key), &ix) && (uint64_t)ix < q->alen && !IS_HOLE(q->el[ix])) return 1; }      /* un indice con get esta entre las propiedades, y si no, puede estar en el prototipo */
        if (q->cls == JC_TYPED && key->d[0] >= '0' && key->d[0] <= '9') { int64_t ix; if (js_to_index(rt, jstrv(key), &ix)) return (uint64_t)ix < js_ta_length(q); }   /* SOMA_186 */
        if (js_pos(q, key) >= 0) return 1;
        /* SOMA_859_WEBS: solo las funciones que tendran prototype perezoso; una flecha o un metodo no tienen («"prototype" in A» de
         * Preact era cierto para un componente flecha y luego A.prototype.render fallaba: el aviso de cookies de Didomi) */
        if (q->cls == JC_FUNC && key == rt->s_prototype && q->u.fn.node && !(q->u.fn.node->fl & (NF_ARROW | NF_METHOD | NF_GETTER | NF_SETTER))) return 1;
    }
    return 0;
}
int js_instanceof(struct jrt *rt, jv v, jv ctor)
{
    if (ctor.t == JT_OBJ && rt->s_hasinst) {                              /* SOMA_1009: Symbol.hasInstance propio (Zod, y con el Spotify) */
        jv h = js_get(rt, ctor, rt->s_hasinst); if (!IS_NULLISH(h) && h.u.o != rt->f_hasinst) { jv a[1] = { v }; return js_truthy(js_call(rt, h, ctor, a, 1)); }
    }
    return js_instancia(rt, v, ctor);
}
int js_instancia(struct jrt *rt, jv v, jv ctor)                              /* la de siempre: por la cadena de prototipos */
{
    if (!js_is_callable(ctor)) js_throw_err(rt, E_TYPE, "El lado derecho de instanceof no es invocable");
    if (ctor.u.o->cls == JC_BOUND) return js_instanceof(rt, v, ctor.u.o->el[0]);
    if (v.t != JT_OBJ) return 0;
    jv pr = js_get(rt, ctor, rt->s_prototype); if (pr.t == JT_UNDEF) return 0;
    if (pr.t != JT_OBJ) js_throw_err(rt, E_TYPE, "Function has non-object prototype in instanceof check");
    for (jobj *o = v.u.o->proto; o; o = o->proto) if (o == pr.u.o) return 1;
    return 0;
}
jv js_make_iter_result(struct jrt *rt, jv value, int done)
{
    jobj *o = js_obj_new(rt, rt->p_object); js_def(rt, o, rt->s_value, value, JP_ENUM); js_def(rt, o, rt->s_done, jbool(done), JP_ENUM); return jobjv(o);
}
/* llama a iter.return() sin que un fallo suyo tape la excepcion en curso */
void js_cierra_iter(struct jrt *rt, jv iter)
{
    struct jtry tb; int gu = rt->gen_unwind; rt->gen_unwind = 0;
    tb.up = rt->try_top; tb.depth = rt->depth; tb.sstop = rt->stop; JTRY_BC(rt, tb); rt->try_top = &tb;
    if (__builtin_setjmp(tb.jb)) { rt->depth = tb.depth; rt->stop = tb.sstop; }
    else { jv rf = js_get(rt, iter, js_intern_c(rt, "return")); if (js_is_callable(rf)) js_call(rt, rf, iter, 0, 0); rt->try_top = tb.up; }
    rt->gen_unwind = gu;
}
int js_iterate(struct jrt *rt, jv it, int (*cb)(struct jrt *, jv, void *), void *ud)
{
    if (it.t == JT_STR) {
        jstr *s = it.u.s; uint32_t i = 0;
        while (i < s->len) { uint32_t adv; wu_utf8_next(s->d + i, &adv); if (!adv) adv = 1; if (i + adv > s->len) adv = s->len - i; if (!cb(rt, jstrv(js_str_new(rt, s->d + i, adv)), ud)) return 0; i += adv; }
        return 1;
    }
    if (it.t != JT_OBJ) js_no_iterable(rt, it);
    jobj *o = it.u.o;
    if (o->cls == JC_ARRAY || o->cls == JC_ARGS) { for (uint32_t i = 0; ; i++) { LISTA_AL_DIA(rt, o); if (i >= o->alen) break; if (!cb(rt, o->el[i], ud)) return 0; } return 1; }
    if (o->cls == JC_SET || o->cls == JC_MAP) {                       /* SOMA_968: se puede borrar y anadir mientras se recorre */
        struct jhueco *c = js_map_mira(rt, o); uint32_t st = o->cls == JC_MAP ? 2 : 1;
        for (uint32_t i = 0; (i = js_map_sitio(rt, o, &c, i)) < o->alen / st; i++) { jv v = o->el[i * st]; if (st == 2) { jv pr[2] = { v, o->el[i * 2 + 1] }; v = jobjv(js_array_from(rt, pr, 2)); } if (!cb(rt, v, ud)) return 0; }
        return 1;
    }
    if (o->cls == JC_TYPED) { for (uint32_t i = 0; i < js_ta_length(o); i++) { if (!cb(rt, js_ta_get(o, i), ud)) return 0; } return 1; }   /* SOMA_186 */
    jv m = js_get(rt, it, js_intern_c(rt, "\377\376iterator"));
    if (!js_is_callable(m)) js_throw_err(rt, E_TYPE, "el objeto no es iterable");
    jv iter = js_call(rt, m, it, 0, 0);
    if (iter.t != JT_OBJ) js_throw_err(rt, E_TYPE, "el iterador no es un objeto");
    jv nx = js_get(rt, iter, rt->s_next);
    /* SOMA_968: si el cuerpo del bucle lanza (o el generador donde esta se cierra), el iterador tambien se cierra */
    struct jtry tb; volatile int dentro = 0; tb.up = rt->try_top; tb.depth = rt->depth; tb.sstop = rt->stop; JTRY_BC(rt, tb); rt->try_top = &tb;
    if (__builtin_setjmp(tb.jb)) {
        rt->depth = tb.depth; rt->stop = tb.sstop; jv exc = tb.exc;
        if (dentro) js_cierra_iter(rt, iter);
        js_throw(rt, exc);
    }
    for (;;) {
        JS_STEP(rt);
        jv r = js_call(rt, nx, iter, 0, 0);
        if (r.t != JT_OBJ) js_throw_err(rt, E_TYPE, "el resultado del iterador no es un objeto");
        if (js_truthy(js_get(rt, r, rt->s_done))) { rt->try_top = tb.up; return 1; }
        jv valor = js_get(rt, r, rt->s_value); dentro = 1;
        int sigue = cb(rt, valor, ud); dentro = 0;
        if (!sigue) {
            rt->try_top = tb.up;
            jv rf = js_get(rt, iter, js_intern_c(rt, "return")); if (js_is_callable(rf)) js_call(rt, rf, iter, 0, 0);
            return 0;
        }
    }
}

/* ------------------------------ ambitos ------------------------------ */
/* SOMA 189: busqueda de un nombre en un ambito. Los ambitos pequenos se recorren; los grandes (la funcion que envuelve un script
 * de megas tiene miles de variables) llevan un indice de dispersion por puntero de nombre (los nombres estan internados). */
static inline uint32_t nm_hash(jstr *name) { return (uint32_t)(((uintptr_t)name >> 4) * 2654435761u); }
static inline struct jvar *scope_find(struct scope *s, jstr *name)
{
    if (s->hidx) {
        uint32_t m = s->hcap - 1, h = nm_hash(name) & m;
        for (;;) { uint32_t e = s->hidx[h]; if (!e) return 0; if (e - 1 < s->n && s->vars[e - 1].name == name) return &s->vars[e - 1]; h = (h + 1) & m; }
    }
    for (int i = (int)s->n - 1; i >= 0; i--) if (s->vars[i].name == name) return &s->vars[i];
    return 0;
}
static void scope_index(struct jrt *rt, struct scope *s)
{
    uint32_t hc = 64; while (hc < s->n * 2u) hc *= 2;      /* SOMA_1344: eran cuatro sitios por nombre */
    uint32_t *h = (uint32_t *)js_alloc(rt, hc * (uint32_t)sizeof(uint32_t)); uint32_t m = hc - 1;
    for (uint32_t i = 0; i < s->n; i++) { uint32_t k = nm_hash(s->vars[i].name) & m; while (h[k]) k = (k + 1) & m; h[k] = i + 1; }
    s->hidx = h; s->hcap = hc;
}
struct jvar *js_scope_lookup(struct scope *s, jstr *name)
{
    for (; s; s = s->parent) { struct jvar *v = scope_find(s, name); if (v) return v; }
    return 0;
}
/* SOMA_1344: el ambito y sus variables, de una vez. entero: el de una funcion que no es flecha (this, arguments...) o el de un with */
static inline __attribute__((always_inline)) struct scope *scope_nuevo(struct jrt *rt, struct scope *parent, int cap, int on_stack, int entero)
{
    const uint32_t h = entero || OBJ_PRUEBA ? (uint32_t)sizeof(struct scope) : SCOPE_CORTO, need = h + (uint32_t)cap * (uint32_t)sizeof(struct jvar); struct scope *s;
    if (on_stack && rt->stop + need <= rt->send) { s = (struct scope *)rt->stop; rt->stop += need; __builtin_memset(s, 0, h); }      /* SOMA_533_JS: las variables por encima de n no se leen nunca: no hace falta ponerlas a cero */
    else { s = (struct scope *)js_alloc(rt, need); s->heap = 1; }
    if (OBJ_PRUEBA && !entero) __builtin_memset((char *)s + SCOPE_CORTO, 0x5A, sizeof *s - SCOPE_CORTO);
    s->parent = parent; s->vars = cap ? (struct jvar *)(void *)((char *)s + h) : 0; s->cap = (uint32_t)cap; s->corto = !entero; s->tam = need; s->has_with = parent ? parent->has_with : 0; return s;
}
static struct scope *new_scope(struct jrt *rt, struct scope *parent, int cap, int on_stack) { return scope_nuevo(rt, parent, cap, on_stack, 0); }
static struct scope *new_scope_fn(struct jrt *rt, struct scope *parent, int cap, int on_stack) { return scope_nuevo(rt, parent, cap, on_stack, 1); }
static struct jvar *scope_add(struct jrt *rt, struct scope *s, jstr *name, jv v, int kind)
{
    { struct jvar *e = scope_find(s, name); if (e) { e->v = v; e->kind = (uint8_t)kind; return e; } }
    if (s->n >= s->cap) {
        uint32_t nc = s->cap ? s->cap * 2u : 4u; struct jvar *nv = (struct jvar *)js_alloc(rt, nc * (uint32_t)sizeof(struct jvar));
        if (s->n) memcpy(nv, s->vars, (uint32_t)s->n * sizeof(struct jvar));
        s->vars = nv; s->cap = nc;
    }
    struct jvar *r = &s->vars[s->n++]; r->name = name; r->v = v; r->kind = (uint8_t)kind; r->solo = 0;
    if (s->hidx) { if (s->n * 2u > s->hcap) scope_index(rt, s); else { uint32_t m = s->hcap - 1, k = nm_hash(name) & m; while (s->hidx[k]) k = (k + 1) & m; s->hidx[k] = s->n; } }
    else if (s->n > 24) scope_index(rt, s);
    return &s->vars[s->n - 1];
}
/* SOMA_974: el ambito de un bloque, con todo lo que declara; pila: 1 si nadie de dentro crea funciones (quien lo pide deja rt->stop como estaba) */
static void lx_mete(struct jrt *rt, struct scope *s, const struct jlx *lx)
{
    if (!lx || !lx->nv) return;
    if (s->n + (uint32_t)lx->nv > s->cap || s->hidx) { for (int i = 0; i < lx->nv; i++) scope_add(rt, s, lx->v[i].name, lx->v[i].v, lx->v[i].kind); return; }
    memcpy(s->vars + s->n, lx->v, (uint32_t)lx->nv * sizeof(struct jvar)); s->n += (uint32_t)lx->nv; if (s->n > 24) scope_index(rt, s);
}
static struct scope *blq_scope(struct jrt *rt, struct scope *sc, const struct jlx *lx, int cap, int pila) { struct scope *s = new_scope(rt, sc, cap, pila); lx_mete(rt, s, lx); return s; }
static struct scope *fn_scope(struct scope *s) { while (s && !s->is_fn) s = s->parent; return s; }
/* SOMA_1028_AMBITOS: una funcion nueva se queda su ambito y todos los de fuera (si uno ya esta apuntado, los de mas afuera tambien) */
static inline void scope_capta(struct scope *s) { for (; s && !s->capt; s = s->parent) s->capt = 1; }
/* la llamada o el bloque han acabado y ninguna funcion se ha quedado el ambito: sus bloques vuelven ya a la lista de libres, sin esperar a
 * la recogida. En las webs de hoy mas de la mitad de lo que se reserva son ambitos de llamadas, y la mayoria acaba asi */
static inline void scope_suelta(struct jrt *rt, struct scope *s)
{
    if (!s->heap || s->capt) return;
    if (s->hidx) js_gc_free(rt, s->hidx, s->hcap * (uint32_t)sizeof(uint32_t));
    if (s->vars && (uintptr_t)s->vars - (uintptr_t)s >= s->tam) js_gc_free(rt, s->vars, s->cap * (uint32_t)sizeof(struct jvar));
    js_gc_free(rt, s, s->tam);
}

/* ------------------------------ evaluacion ------------------------------ */
static jv eval(struct jrt *rt, struct jn *n, struct scope *sc);
static int exec(struct jrt *rt, struct jn *n, struct scope *sc);
static jv make_closure(struct jrt *rt, struct jn *fn, struct scope *sc, jobj *home);
static void bind_pattern(struct jrt *rt, struct jn *pat, jv val, struct scope *sc, int mode);
static jv call_closure(struct jrt *rt, jobj *fo, jv thisv, jv *args, int argc, jobj *newtarget);

/* SOMA_188: with. Devuelve el objeto del with mas interno que tiene la propiedad antes de encontrar la variable, o NULL */
static jobj *with_target(struct jrt *rt, struct scope *s, jstr *name)
{
    for (; s; s = s->parent) {
        for (int i = s->n - 1; i >= 0; i--) if (s->vars[i].name == name) return 0;
        if (!s->corto && s->with_obj && js_has(rt, s->with_obj, name)) return s->with_obj;
        if (!s->has_with) return 0;
    }
    return 0;
}
static jv ident_global(struct jrt *rt, jstr *name, int for_typeof);
#define VACIA(x) (((x)->v.t == JT_UNDEF && (x)->v.u.b == VAR_VACIA && (x)->kind) || (x)->v.t == JT_ENLACE)   /* let, const o class antes de su linea; o un import (SOMA_997) */
/* SOMA_997: el valor de un import. La primera vez se busca de que variable sale (el export es un getter que solo devuelve esa variable, o el import de otro
 * modulo que la pasa); despues se lee de su sitio */
static jv enlace_lee(struct jrt *rt, struct jenl *e, jstr *name)
{
    for (int v = 0; v < 64; v++) {
        if (e->s) {
            struct jvar *q = &e->s->vars[e->i]; if (q->v.t == JT_ENLACE) { e = (struct jenl *)q->v.u.o; continue; }
            if (VACIA(q)) js_throw_err(rt, E_REFERENCE, "No se puede acceder a '%s' antes de su inicializacion", name->d);
            if (q->v.t == JT_STR) q->v.u.s->solo = 0;
            return q->v;
        }
        struct jprop pv, *p = js_ve(e->ns, e->key, &pv); if (!p) return js_get(rt, jobjv(e->ns), e->key);
        if (!(p->flags & JP_ACC)) return p->val;
        if (p->val.t != JT_OBJ) return jundef();
        jobj *f = p->val.u.o; if (f->cls != JC_FUNC) return js_call(rt, p->val, jobjv(e->ns), 0, 0);
        struct jn *fn = f->u.fn.node, *b; struct jfi *fi = (struct jfi *)fn->p; if (fi && fi->pz) js_analiza(rt, fn);
        b = fn->b && fn->b->t == N_BLOCK ? fn->b->a : fn->b;      /* 0 si ya esta traducida y sin arbol (1314) */ struct jn *x = b && b->t == N_RETURN ? b->a : 0;
        if (x && x->t == N_IDENT) {
            for (struct scope *s = f->u.fn.env; s; s = s->parent) { struct jvar *q = scope_find(s, x->str); if (!q) continue; if (!s->heap) break; e->i = (uint32_t)(q - s->vars); e->s = s; break; }
            if (e->s) continue;
        }
        return js_call(rt, p->val, jobjv(e->ns), 0, 0);
    }
    js_throw_err(rt, E_REFERENCE, "'%s': los modulos se la pasan en redondo", name->d); return jundef();
}
jv js_enlace(struct jrt *rt, jobj *ns, jstr *key) { struct jenl *e = (struct jenl *)js_alloc(rt, (uint32_t)sizeof *e); e->ns = ns; e->key = key; e->s = 0; e->i = 0; jv v = jundef(); v.t = JT_ENLACE; v.u.o = (jobj *)(void *)e; return v; }
static __attribute__((noinline)) jv lookup_ident(struct jrt *rt, jstr *name, struct scope *sc, int for_typeof)
{
    if (sc && sc->has_with) { jobj *w = with_target(rt, sc, name); if (w) return js_get(rt, jobjv(w), name); }
    struct jvar *v = js_scope_lookup(sc, name);
    if (v) { if (v->v.t == JT_ENLACE) return enlace_lee(rt, (struct jenl *)v->v.u.o, name);
             if (VACIA(v)) js_throw_err(rt, E_REFERENCE, "No se puede acceder a '%s' antes de su inicializacion", name->d);
             if (v->v.t == JT_STR) v->v.u.s->solo = 0;          /* SOMA_524_CADENAS: alguien mas la ve: ya no se puede alargar en su sitio */
             return v->v; }
    return ident_global(rt, name, for_typeof);
}
static __attribute__((noinline)) jv ident_global(struct jrt *rt, jstr *name, int for_typeof)       /* no esta en ningun ambito */
{
    if (name == rt->s_undefined) return jundef();
    /* SOMA_1009: lo del navegador no usa lo que la pagina haya cambiado. Instagram pone su setTimeout, que va por su planificador, que va por un MessageChannel, que
     * aqui iba por setTimeout: no arrancaba nunca */
    if (rt->limpio && rt->depth > 0 && rt->depth <= JS_TRAZA && !rt->fsrc[rt->depth - 1]) { struct jprop pv, *p = js_ve(rt->limpio, name, &pv); if (p) return p->val; }
    for (jobj *o = rt->global; o; o = o->proto) { struct jprop pv, *p = js_ve(o, name, &pv); if (p) { if (p->flags & JP_ACC) return p->val.t == JT_OBJ ? js_call(rt, p->val, jobjv(rt->global), 0, 0) : jundef(); return p->val; } }
    if (rt->dyn && rt->dyn->global) { int f = 0; jv v = rt->dyn->global(rt, name, &f); if (f) return v; }
    if (web_diag_hook && name->d[0] >= 'A' && name->d[0] <= 'Z') web_diag_hook('A', name->d, name->len);   /* SOMA_959_DIAGNOSTICO */
    if (for_typeof) return jundef();
    js_throw_err(rt, E_REFERENCE, "%s no esta definido", name->d); return jundef();
}
/* SOMA_533_JS: la variable de un identificador, si esta en el ambito actual (no en uno de fuera): el nodo recuerda en que ambito y en
 * que posicion la encontro la ultima vez (p y num, que un N_IDENT no usa). Siempre se comprueba que en esa posicion de ese ambito
 * sigue estando ese nombre, asi que un acierto es exacto; si no, se busca como siempre. Los bucles de una funcion leen y escriben
 * sus variables locales sin buscarlas por nombre. */
/* SOMA_974_AMBITOS: y tambien las de fuera. Cada ambito nace con todo lo que va a tener (struct jlx), asi que desde un sitio del programa una
 * variable esta siempre los mismos ambitos mas arriba (ival - 1) y en la misma posicion (num); ival = -1: no esta en ninguno (es global: solo puede
 * aparecer en el ambito de los scripts). No vale con with ni con eval directo (has_with), y se comprueba el nombre por si acaso */
static __attribute__((noinline)) struct jvar *ident_busca(struct jrt *rt, struct jn *n, struct scope *sc)
{
    int h = 1;
    for (struct scope *s = sc; s; s = s->parent, h++) { struct jvar *v = scope_find(s, n->str); if (v) { n->ival = h; n->num = (uint64_t)(v - s->vars); return v; } if (!s->parent && s == rt->gscope) n->ival = -1; }
    return 0;
}
static inline struct jvar *ident_local(struct jrt *rt, struct jn *n, struct scope *sc)
{
    if (!sc || sc->has_with) return 0;
    int h = n->ival; struct scope *s = sc; uint64_t i = n->num;
    if (h > 0) { while (--h && s) s = s->parent; if (s && i < s->n && s->vars[i].name == n->str) return &s->vars[i]; }
    else if (h < 0) { struct jvar *v = scope_find(rt->gscope, n->str); return v; }
    return ident_busca(rt, n, sc);
}
static __attribute__((noinline)) jv ident_lento(struct jrt *rt, struct jn *n, struct scope *sc)
{
    struct jvar *v = ident_local(rt, n, sc);
    if (v && !VACIA(v)) { if (v->v.t == JT_STR) v->v.u.s->solo = 0; v->solo = 0; return v->v; }
    if (!v && sc && !sc->has_with) return ident_global(rt, n->str, 0);
    return lookup_ident(rt, n->str, sc, 0);
}
static __attribute__((noinline)) jv ident_get(struct jrt *rt, struct jn *n, struct scope *sc)
{
    if (__builtin_expect(sc && !sc->has_with && n->ival > 0, 1)) {       /* SOMA_1038: lo corriente (ya se sabe donde esta y tiene un valor), sin guardar registros */
        struct scope *s = sc; uint64_t i = n->num; for (int h = n->ival; --h && s; ) s = s->parent;
        if (__builtin_expect(s && i < s->n && s->vars[i].name == n->str, 1)) {
            struct jvar *v = &s->vars[i];
            if (__builtin_expect(v->v.t - 1u < JT_OBJ && !v->solo, 1)) return v->v;
        }
    }
    return ident_lento(rt, n, sc);
}
static jv ident_tipo(struct jrt *rt, struct jn *n, struct scope *sc)       /* typeof x */
{
    struct jvar *v = ident_local(rt, n, sc); if (v && !VACIA(v)) return v->v;
    return !v && sc && !sc->has_with ? ident_global(rt, n->str, 1) : lookup_ident(rt, n->str, sc, 1);
}
static void assign_ident(struct jrt *rt, jstr *name, jv val, struct scope *sc);
static void ident_set(struct jrt *rt, struct jn *n, jv val, struct scope *sc)
{
    struct jvar *v = ident_local(rt, n, sc);
    if (v && v->kind != 2 && !VACIA(v)) { v->v = val; return; }
    assign_ident(rt, n->str, val, sc);
}
static void assign_ident(struct jrt *rt, jstr *name, jv val, struct scope *sc)
{
    if (sc && sc->has_with) { jobj *w = with_target(rt, sc, name); if (w) { js_put(rt, jobjv(w), name, val); return; } }
    struct jvar *v = js_scope_lookup(sc, name);
    if (v) { if (v->v.t != JT_ENLACE && VACIA(v)) js_throw_err(rt, E_REFERENCE, "No se puede acceder a '%s' antes de su inicializacion", name->d); if (v->kind == 2) js_throw_err(rt, E_TYPE, "Asignacion a una variable constante '%s'", name->d); v->v = val; return; }
    js_put(rt, jobjv(rt->global), name, val);
}
static void declare(struct jrt *rt, struct scope *sc, jstr *name, jv val, int kind)
{
    if (kind == 0) {
        struct scope *f = sc; while (f && !f->is_fn && !f->arrow && f->parent) f = f->parent;   /* SOMA_183: las flechas tambien delimitan los var (antes se escapaban a la funcion exterior) */
        if (!f->parent && !f->is_fn && !f->arrow) { js_put(rt, jobjv(rt->global), name, val); return; }       /* nivel superior: propiedad global */
        struct jvar *v = 0; for (struct scope *s = sc; s; s = s->parent) { for (uint32_t i = 0; i < s->n; i++) if (s->vars[i].name == name) { v = &s->vars[i]; break; } if (v || s == f) break; }
        if (v) v->v = val; else scope_add(rt, f, name, val, 0);
        return;
    }
    scope_add(rt, sc, name, val, kind);
}
static jv array_literal_spread_item(struct jrt *rt, jv v, jobj *dst);
static int spread_cb(struct jrt *rt, jv item, void *ud) { js_arr_push(rt, (jobj *)ud, item); return 1; }
static jv array_literal_spread_item(struct jrt *rt, jv v, jobj *dst) { js_iterate(rt, v, spread_cb, dst); return jundef(); }

/* SOMA_533_JS: hojas (numero o variable) sin pasar por el switch de eval: la mitad de los operandos de una expresion lo son */
/* SOMA_1131_PASOS: y en el sitio, sin llamar a nada: var_ya es la variable cuando el nodo ya sabe donde esta (0: buscarla), y this y las cadenas tambien son hojas */
#define SIEMPRE static __attribute__((always_inline)) inline
SIEMPRE struct jvar *var_ya(const struct jn *n, struct scope *sc)
{
    if (__builtin_expect(!sc || sc->has_with || n->ival <= 0, 0)) return 0;
    struct scope *s = sc; for (int h = n->ival; --h && s; ) s = s->parent;
    if (__builtin_expect(!s || n->num >= s->n, 0)) return 0;
    struct jvar *v = &s->vars[n->num]; return __builtin_expect(v->name == n->str, 1) ? v : 0;
}
SIEMPRE jv hoja(struct jrt *rt, struct jn *x, struct scope *sc)
{
    if (x->t == N_IDENT) { struct jvar *v = var_ya(x, sc); if (__builtin_expect(v && v->v.t - 1u < JT_OBJ && !v->solo, 1)) return v->v; return ident_lento(rt, x, sc); }
    if (x->t == N_NUM && x->ival != 0x42) return jnum(x->num);
    if (x->t == N_STR) return jstrv(x->str);
    if (x->t == N_THIS) { struct scope *f = sc; while (f && !f->is_fn) f = f->parent; if (f && f->this_v.t != JT_UNDEF) return f->this_v; }
    return eval(rt, x, sc);
}
#define EVAL_HOJA(rt, x, sc) hoja((rt), (x), (sc))
SIEMPRE int verdad(jv v)              /* js_truthy */
{
    if (v.t == JT_BOOL) return v.u.b;
    if (v.t <= JT_NULL) return 0;
    if (v.t == JT_OBJ) return v.u.o->cls != JC_BIGINT || js_truthy(v);
    return js_truthy(v);
}
#ifdef F64_EN_SITIO
SIEMPRE int indice(jv k, uint32_t *i)  /* k es 0, 1, 2... */
{
    if (k.t != JT_NUM) return 0;
    const double x = hw_de(k.u.n); const int64_t y = (int64_t)x;
    if ((uint64_t)y > 0x7FFFFFFFu || (double)y != x) return 0;
    *i = (uint32_t)y; return 1;
}
#else
SIEMPRE int indice(jv k, uint32_t *i) { int32_t y = 0; const int si = k.t == JT_NUM && f64_es_int(k.u.n, &y) && y >= 0; if (si) *i = (uint32_t)y; return si; }
#endif
/* a[i] de una lista con ese hueco lleno: los demas casos, js_getv */
SIEMPRE jv getv_ya(struct jrt *rt, jv o, jv k)
{
    uint32_t i; if (o.t == JT_OBJ && o.u.o->cls == JC_ARRAY && indice(k, &i) && i < o.u.o->alen) { jv v = o.u.o->el[i]; if (v.t != JT_UNDEF) return v; }
    return js_getv(rt, o, k);
}
static int count_args(struct jn *a) { int c = 0; for (; a; a = a->next) c++; return c; }
static jv *eval_args(struct jrt *rt, struct jn *a, struct scope *sc, int *argc, jv *small, int smallcap)
{
    int n = 0; struct jn *q = a; for (; q && q->t != N_SPREAD; q = q->next) n++;
    if (!q) {
        jv *out = n <= smallcap ? small : (jv *)js_alloc(rt, (uint32_t)n * (uint32_t)sizeof(jv)); int i = 0;
        for (; a; a = a->next) out[i++] = EVAL_HOJA(rt, a, sc);
        *argc = n; return out;
    }
    n = count_args(a);
    jobj *tmp = js_arr_new(rt, (uint32_t)n + 4);
    for (; a; a = a->next) { if (a->t == N_SPREAD) js_iterate(rt, eval(rt, a->a, sc), spread_cb, tmp); else js_arr_push(rt, tmp, eval(rt, a, sc)); }
    *argc = (int)tmp->alen; return tmp->el;
}
static jv num_bin(struct jrt *rt, int op, jv a, jv b)
{
    f64 x = js_tonum(rt, a), y = js_tonum(rt, b);
    switch (op) {
    case B_SUB: return jnum(f64_sub(x, y)); case B_MUL: return jnum(f64_mul(x, y)); case B_DIV: return jnum(f64_div(x, y));
    case B_MOD: return jnum(f64_mod(x, y)); case B_EXP: return jnum(f64_pow(x, y));
    case B_AND: return jint(f64_to_i32(x) & f64_to_i32(y)); case B_OR: return jint(f64_to_i32(x) | f64_to_i32(y)); case B_XOR: return jint(f64_to_i32(x) ^ f64_to_i32(y));
    case B_SHL: return jint((int32_t)((uint32_t)f64_to_i32(x) << (f64_to_u32(y) & 31)));
    case B_SHR: return jint(f64_to_i32(x) >> (f64_to_u32(y) & 31));
    case B_USHR: return jint((int64_t)(f64_to_u32(x) >> (f64_to_u32(y) & 31)));
    }
    return jundef();
}
static int cmp_lt(struct jrt *rt, jv a, jv b, int *undef)
{
    *undef = 0; a = js_toprim(rt, a, 0); b = js_toprim(rt, b, 0);
    if (a.t == JT_STR && b.t == JT_STR) {
        if (ES_SIM(a.u.s) || ES_SIM(b.u.s)) js_throw_err(rt, E_TYPE, "Cannot convert a Symbol value to a number");
        uint32_t n = a.u.s->len < b.u.s->len ? a.u.s->len : b.u.s->len; int c = memcmp(a.u.s->d, b.u.s->d, n);
        if (c) return c < 0;
        return a.u.s->len < b.u.s->len;
    }
    f64 x = js_tonum(rt, a), y = js_tonum(rt, b); if (f64_is_nan(x) || f64_is_nan(y)) { *undef = 1; return 0; }
    return f64_lt(x, y);
}
/* SOMA_533_JS: los numeros van en f64 de software (el nucleo no usa la FPU) y cada suma, resta o comparacion costaba decenas de
 * operaciones. Casi siempre son enteros pequenos (contadores, indices, longitudes): con los dos operandos enteros de |v| < 2^30 se
 * opera en int64 y el resultado sale exacto (el mismo que daria f64). -0, fracciones, NaN, infinitos y lo demas siguen por f64. */
/* SOMA_847_ENTEROS_53: lo mismo para enteros de hasta 2^53 (marcas de tiempo, Date.now(), productos y restos de numeros grandes,
 * sumas de comprobacion): fuera de |v| < 2^30 todo iba por f64. Con dos enteros exactos de |v| < 2^53 la suma, la resta, el producto
 * que cabe en 64 bits, la division exacta, el resto y las comparaciones son exactos en int64, y jint() redondea el resultado al doble
 * mas cercano igual que la operacion IEEE (que es el redondeo del resultado exacto). Los operadores de bits usan ToInt32 de un
 * entero (modulo 2^32). Los ceros con signo, las fracciones y lo demas siguen por f64. */
static inline int f64_es_int53(f64 a, int64_t *o)
{
    if (a == 0) { *o = 0; return 1; }
    uint32_t e = (uint32_t)(a >> 52) & 0x7FFu;
    if (e < 1023u || e > 1023u + 52u) return 0;
    uint32_t sh = 52u - (e - 1023u);
    uint64_t m = (a & 0xFFFFFFFFFFFFFull) | (1ull << 52);
    if (sh && (m & ((1ull << sh) - 1))) return 0;
    int64_t v = (int64_t)(m >> sh);
    *o = (a >> 63) ? -v : v; return 1;
}
#define CAMPO_FL(m, k) (!((m)->fl & NF_COMPUTED) && priv_es(k) ? 0 : JP_ENUM)   /* SOMA_1010: los #privados no se enumeran */
static int priv_es(const jstr *k); static int priv_en(jobj *o, jstr *k);
/* SOMA_1131: las cuentas y comparaciones de dos numeros, sin salir de quien las pide. 0: que lo haga bin_op */
SIEMPRE int num_ya(int op, jv a, jv b, jv *r)
{
#ifdef F64_EN_SITIO
    if (a.t != JT_NUM || b.t != JT_NUM) return 0;
    const double x = hw_de(a.u.n), y = hw_de(b.u.n);
    switch (op) {
    case B_ADD: *r = jnum(hw_n(x + y)); return 1;
    case B_SUB: *r = jnum(hw_n(x - y)); return 1;
    case B_MUL: *r = jnum(hw_n(x * y)); return 1;
    case B_LT: *r = jbool(x < y); return 1;
    case B_GT: *r = jbool(x > y); return 1;
    case B_LE: *r = jbool(x <= y); return 1;
    case B_GE: *r = jbool(x >= y); return 1;
    case B_EQ: case B_SEQ: *r = jbool(x == y); return 1;
    case B_NE: case B_SNE: *r = jbool(x != y); return 1;
    default: return 0;
    }
#else
    (void)op; (void)a; (void)b; (void)r; return 0;
#endif
}
static __attribute__((noinline)) jv bin_op(struct jrt *rt, int op, jv a, jv b)
{
    int64_t X, Y;
#ifdef F64_EN_SITIO
    if (a.t == JT_NUM && b.t == JT_NUM) {                                 /* SOMA_1038: con el procesador y en el sitio. Da los mismos bits que lo de abajo */
        const double x = hw_de(a.u.n), y = hw_de(b.u.n);
        switch (op) {
        case B_ADD: return jnum(hw_n(x + y));
        case B_SUB: return jnum(hw_n(x - y));
        case B_MUL: return jnum(hw_n(x * y));
        case B_DIV: return jnum(hw_n(x / y));
        case B_LT: return jbool(x < y);
        case B_GT: return jbool(x > y);
        case B_LE: return jbool(x <= y);
        case B_GE: return jbool(x >= y);
        case B_EQ: case B_SEQ: return jbool(x == y);
        case B_NE: case B_SNE: return jbool(x != y);
        case B_AND: case B_OR: case B_XOR: case B_SHL: case B_SHR: case B_USHR: {
            X = (int64_t)x; Y = (int64_t)y; if (X == INT64_MIN || Y == INT64_MIN) break;     /* NaN, infinito o enorme: abajo */
            const uint32_t p = (uint32_t)(uint64_t)X, q = (uint32_t)(uint64_t)Y;
            if (op == B_USHR) return jnum(hw_n((double)(p >> (q & 31u))));
            return jnum(hw_n((double)(op == B_AND ? (int32_t)(p & q) : op == B_OR ? (int32_t)(p | q) : op == B_XOR ? (int32_t)(p ^ q) : op == B_SHL ? (int32_t)(p << (q & 31u)) : (int32_t)p >> (q & 31u))));
        }
        default: break;                                                   /* % y ** */
        }
    }
#endif
    if (a.t == JT_NUM && b.t == JT_NUM && f64_es_int53(a.u.n, &X) && f64_es_int53(b.u.n, &Y)) {   /* SOMA_847: una sola extraccion */
        if (X > -(1 << 30) && X < (1 << 30) && Y > -(1 << 30) && Y < (1 << 30)) {
            int32_t x = (int32_t)X, y = (int32_t)Y;
            switch (op) {
            case B_ADD: return jint((int64_t)x + y);
            case B_SUB: return jint((int64_t)x - y);
            case B_MUL: if ((x == 0 && y < 0) || (y == 0 && x < 0)) break; return jint((int64_t)x * y);   /* 0 * -n = -0 */
            case B_DIV: if (y != 0 && x % y == 0 && !(x == 0 && y < 0)) return jint(x / y); break;
            case B_MOD: if (y != 0 && !(x < 0 && x % y == 0)) return jint(x % y); break;          /* -n % m == 0 es -0 */
            case B_LT: return jbool(x < y);
            case B_GT: return jbool(x > y);
            case B_LE: return jbool(x <= y);
            case B_GE: return jbool(x >= y);
            case B_EQ: case B_SEQ: return jbool(x == y);
            case B_NE: case B_SNE: return jbool(x != y);
            case B_AND: return jint(x & y);
            case B_OR: return jint(x | y);
            case B_XOR: return jint(x ^ y);
            case B_SHL: return jint((int32_t)((uint32_t)x << ((uint32_t)y & 31u)));
            case B_SHR: return jint(x >> ((uint32_t)y & 31u));
            case B_USHR: return jint((int64_t)((uint32_t)x >> ((uint32_t)y & 31u)));
            default: break;
            }
        }
        {   /* SOMA_847_ENTEROS_53 */
            int32_t x32 = (int32_t)(uint32_t)(uint64_t)X; uint32_t c = (uint32_t)(uint64_t)Y & 31u;
            switch (op) {
            case B_ADD: return jint(X + Y);
            case B_SUB: return jint(X - Y);
            case B_MUL: { int64_t r; if (X == 0 || Y == 0 || __builtin_mul_overflow(X, Y, &r)) break; return jint(r); }
            case B_DIV: if (Y != 0 && X != 0 && X % Y == 0) return jint(X / Y); break;
            case B_MOD: if (Y != 0) { int64_t r = X % Y; if (!(r == 0 && X < 0)) return jint(r); } break;   /* -n % m == 0 es -0 */
            case B_LT: return jbool(X < Y);
            case B_GT: return jbool(X > Y);
            case B_LE: return jbool(X <= Y);
            case B_GE: return jbool(X >= Y);
            case B_EQ: case B_SEQ: return jbool(X == Y);
            case B_NE: case B_SNE: return jbool(X != Y);
            case B_AND: return jint(x32 & (int32_t)(uint32_t)(uint64_t)Y);
            case B_OR: return jint(x32 | (int32_t)(uint32_t)(uint64_t)Y);
            case B_XOR: return jint(x32 ^ (int32_t)(uint32_t)(uint64_t)Y);
            case B_SHL: return jint((int32_t)((uint32_t)x32 << c));
            case B_SHR: return jint(x32 >> c);
            case B_USHR: return jint((int64_t)((uint32_t)x32 >> c));
            default: break;
            }
        }
    }
    if (op >= B_EQ && op <= B_SNE) {                                      /* SOMA_1038: x == null, x === undefined, typeof x == "..." */
        if (op >= B_SEQ) return jbool(js_strict_eq(a, b) == (op == B_SEQ));
        if (IS_NULLISH(a) || IS_NULLISH(b)) return jbool((IS_NULLISH(a) && IS_NULLISH(b)) == (op == B_EQ));
        return jbool(js_loose_eq(rt, a, b) == (op == B_EQ));
    }
    if ((a.t == JT_OBJ && a.u.o->cls == JC_BIGINT) || (b.t == JT_OBJ && b.u.o->cls == JC_BIGINT)) {
        switch (op) {   /* SOMA 188B: BigInt */
        case B_ADD: { jv o = js_is_big(a) ? b : a; if (o.t == JT_OBJ && !js_is_big(o)) o = js_toprim(rt, o, 2); if (o.t == JT_STR) return jstrv(js_str_concat(rt, js_tostr(rt, a), js_tostr(rt, b))); return js_big_binop(rt, op, a, b); }
        case B_SUB: case B_MUL: case B_DIV: case B_MOD: case B_EXP: case B_AND: case B_OR: case B_XOR: case B_SHL: case B_SHR: case B_USHR: return js_big_binop(rt, op, a, b);
        case B_LT: { int u; int r = js_big_lt(rt, a, b, &u); return jbool(!u && r); }
        case B_GT: { int u; int r = js_big_lt(rt, b, a, &u); return jbool(!u && r); }
        case B_LE: { int u; int r = js_big_lt(rt, b, a, &u); return jbool(!u && !r); }
        case B_GE: { int u; int r = js_big_lt(rt, a, b, &u); return jbool(!u && !r); }
        default: break;
        }
    }
    switch (op) {
    case B_ADD: {
        if (a.t == JT_NUM && b.t == JT_NUM) return jnum(f64_add(a.u.n, b.u.n));
        a = js_toprim(rt, a, 2); b = js_toprim(rt, b, 2);
        if ((a.t == JT_STR && ES_SIM(a.u.s)) || (b.t == JT_STR && ES_SIM(b.u.s))) js_throw_err(rt, E_TYPE, "Cannot convert a Symbol value to a string");   /* SOMA_1006 */
        if (a.t == JT_STR || b.t == JT_STR) return jstrv(js_str_concat(rt, js_tostr(rt, a), js_tostr(rt, b)));
        return jnum(f64_add(js_tonum(rt, a), js_tonum(rt, b)));
    }
    case B_SUB: if (a.t == JT_NUM && b.t == JT_NUM) return jnum(f64_sub(a.u.n, b.u.n)); return num_bin(rt, op, a, b);
    case B_MUL: if (a.t == JT_NUM && b.t == JT_NUM) return jnum(f64_mul(a.u.n, b.u.n)); return num_bin(rt, op, a, b);
    case B_DIV: case B_MOD: case B_EXP: case B_AND: case B_OR: case B_XOR: case B_SHL: case B_SHR: case B_USHR: return num_bin(rt, op, a, b);
    case B_LT: { int u; int r = cmp_lt(rt, a, b, &u); return jbool(!u && r); }
    case B_GT: { int u; int r = cmp_lt(rt, b, a, &u); return jbool(!u && r); }
    case B_LE: { int u; int r = cmp_lt(rt, b, a, &u); return jbool(!u && !r); }
    case B_GE: { int u; int r = cmp_lt(rt, a, b, &u); return jbool(!u && !r); }
    case B_INSTANCEOF: return jbool(js_instanceof(rt, a, b));
    case B_IN: { if (b.t != JT_OBJ) { char t1[80], t2[80]; js_throw_err(rt, E_TYPE, rt->ingles ? "Cannot use 'in' operator to search for '%s' in %s" : "El operando derecho de 'in' no es un objeto", js_corto(rt, a, t1, sizeof t1), js_corto(rt, b, t2, sizeof t2)); } jstr *k = js_tokey(rt, a); return jbool(k->len && k->d[0] == '#' && priv_es(k) ? priv_en(b.u.o, k) : js_has(rt, b.u.o, k)); }
    }
    return jundef();
}
static void put_member(struct jrt *rt, struct jn *m, jv obj, jv val, struct scope *sc)
{
    (void)sc;
    if (m->fl & NF_SHORT) js_put(rt, obj, m->b->str, val);
    else js_putv(rt, obj, eval(rt, m->b, sc), val);
}
/* super.x : propiedad buscada desde el prototipo de home */
static jv super_get(struct jrt *rt, struct scope *sc, jstr *key)
{
    struct scope *f = fn_scope(sc); jobj *home = f ? f->home : 0;
    if (!home || !home->proto) return jundef();
    for (jobj *q = home->proto; q; q = q->proto) if (q->cls == JC_PROXY || js_pos(q, key) >= 0) return get_from(rt, q, f->this_v, key);
    if (f->this_v.t == JT_OBJ && dyn_is(rt, f->this_v.u.o, key)) { int found = 0; jv v = rt->dyn->get(rt, f->this_v.u.o, key, &found); if (found) return v; }   /* SOMA_971: super.innerHTML */
    return jundef();
}
/* SOMA_971: super.x = v: el set de la clase madre si lo hay; si no, la propiedad se define en this (sin pasar por el set de la propia clase) */
static void super_put(struct jrt *rt, struct scope *sc, jstr *key, jv val)
{
    struct scope *f = fn_scope(sc); jobj *home = f ? f->home : 0; if (!f) return;
    if (!key->interned) key = js_intern(rt, key);
    for (jobj *q = home ? home->proto : 0; q; q = q->proto) {
        struct jprop pv, *pp = js_ve(q, key, &pv); if (!pp) continue;
        if (pp->flags & JP_ACC) { if (pp->set.t != JT_OBJ) js_throw_err(rt, E_TYPE, "Cannot set property %s which has only a getter", key->d); js_call(rt, pp->set, f->this_v, &val, 1); return; }
        break;
    }
    if (f->this_v.t != JT_OBJ) return;
    jobj *o = f->this_v.u.o; struct jprop pv, *p = js_ve(o, key, &pv);
    if (p && (p->flags & JP_ACC)) return;
    if (dyn_is(rt, o, key)) rt->dyn->put(rt, o, key, val);              /* super.innerHTML = ... en un elemento propio */
    else if (p || o->cls == JC_PROXY || o->cls == JC_ARRAY || o->cls == JC_TYPED) js_put(rt, f->this_v, key, val);
    else if (o->extensible && !o->frozen) js_def(rt, o, key, val, JP_ENUM);
}
/* escribe en a.b, a[k] o super.b */
/* SOMA_1007_FLUIDO: cada o.nombre del programa recuerda la ultima forma de objeto que vio (p) y donde estaba ahi la propiedad (num): en el objeto (la mitad
 * baja) o, si no la tenia, en su prototipo (la alta). Una forma compartida no cambia nunca, asi que con la misma forma el sitio vale; en el prototipo se
 * comprueba el nombre */
#define IC_NO 0xFFFFFFFFu
_Static_assert(offsetof(struct jn, num) == offsetof(struct jn, p) + 8, "struct jic");
static inline int ic_vale(const jobj *o, uint32_t i, jstr *k) { return i < o->np && o->fo->t->k[i] == k && !(o->fo->t->fl[i] & JP_ACC); }
/* SOMA_1010: #x: lo que no lo tiene da TypeError, y un Proxy no se entera */
static int priv_es(const jstr *k) { return k->d[0] == '#' && k->len > 3 && wu_strchr(k->d, '~') != 0; }
static int priv_en(jobj *o, jstr *k) { for (; o; o = o->proto) if (js_pos(o, k) >= 0) return 1; return 0; }
static jv priv_get(struct jrt *rt, jv v, jstr *k)
{
    if (!priv_es(k)) return js_get(rt, v, k);
    if (v.t != JT_OBJ || !priv_en(v.u.o, k)) js_throw_err(rt, E_TYPE, "Cannot read private member %s from an object whose class did not declare it", k->d);
    int z = js_pos(v.u.o, k); return z >= 0 && !(js_fl(v.u.o, z) & JP_ACC) ? v.u.o->pv[z] : js_get(rt, v, k);
}
static void priv_put(struct jrt *rt, jv v, jstr *k, jv x)
{
    if (!priv_es(k)) { js_put(rt, v, k, x); return; }
    if (v.t != JT_OBJ || !priv_en(v.u.o, k)) js_throw_err(rt, E_TYPE, "Cannot write private member %s to an object whose class did not declare it", k->d);
    int z = js_pos(v.u.o, k); if (z >= 0 && !(js_fl(v.u.o, z) & JP_ACC)) v.u.o->pv[z] = x; else js_put(rt, v, k, x);      /* aunque este congelado */
}
/* una funcion sin k entre lo suyo, y k no es de lo que se crea al preguntar por ello */
static inline int ic_es_fun(const jobj *o) { return o->cls == JC_FUNC || o->cls == JC_NATIVE || o->cls == JC_BOUND; }
static inline int ic_fun(struct jrt *rt, const jstr *k) { return k != rt->s_prototype && k != rt->s_name; }
/* SOMA_1038: la mitad baja de num sirve con cualquier objeto que tenga ese nombre en ese sitio, tenga la forma que tenga: los que llevan una forma para ellos solos
 * (muchas claves, un delete, un defineProperty) se buscaban siempre por nombre, y en la portada de una tienda eran 14 millones de busquedas. La alta vale tambien
 * con las listas y los objetos sin nada suyo (a.push, a.map) y con las funciones (f.call) */
static __attribute__((noinline)) jv ic_busca(struct jrt *rt, struct jic *m, jv v, jstr *k)
{
    if (v.t == JT_OBJ && k->interned) {
        jobj *o = v.u.o, *q = o->proto;
        if (k == rt->s_length) { if (o->cls == JC_ARRAY) return jint(o->alen); return js_get(rt, v, k); }
        if (o->cls == JC_PROXY) return k->d[0] == '#' ? priv_get(rt, v, k) : js_get(rt, v, k);
        int z = o->np ? js_pos(o, k) : -1, fija = o->fo && !o->fo->propia && o->np == o->fo->n;
        if (z >= 0 && !(js_fl(o, z) & JP_ACC)) { m->p = fija ? o->fo : 0; m->num = (uint64_t)(uint32_t)z | (uint64_t)IC_NO << 32; return o->pv[z]; }
        if (z < 0 && q && q->cls != JC_PROXY && (o->fo ? fija && (!ic_es_fun(o) || ic_fun(rt, k)) : o->cls == JC_OBJECT || o->cls == JC_ARRAY || (ic_es_fun(o) && ic_fun(rt, k))) && (z = js_pos(q, k)) >= 0 && !(js_fl(q, z) & JP_ACC)) {
            m->p = o->fo; m->num = (uint64_t)IC_NO | (uint64_t)(uint32_t)z << 32; return q->pv[z];
        }
    } else if (v.t == JT_STR && k->interned && k != rt->s_length) { int z = js_pos(rt->p_string, k); if (z >= 0) { m->p = 0; m->num = (uint64_t)IC_NO | (uint64_t)(uint32_t)z << 32; } }
    return k->d[0] == '#' ? priv_get(rt, v, k) : js_get(rt, v, k);
}
static inline jv ic_get(struct jrt *rt, struct jic *m, jv v, jstr *k)
{
    if (v.t == JT_OBJ) {
        jobj *o = v.u.o, *q; const struct jforma *f = o->fo; uint32_t i = (uint32_t)m->num;
        if (f && (const void *)f == m->p) { if (i != IC_NO) return o->pv[i]; q = o->proto; if (q && ic_vale(q, (uint32_t)(m->num >> 32), k)) return q->pv[m->num >> 32]; }
        else if (i < o->np && ic_vale(o, i, k)) return o->pv[i];
        else if (!f && !m->p && (o->cls == JC_ARRAY || o->cls == JC_OBJECT || (ic_es_fun(o) && ic_fun(rt, k)))) { q = o->proto; if (q && ic_vale(q, (uint32_t)(m->num >> 32), k)) return q->pv[m->num >> 32]; }
        return ic_busca(rt, m, v, k);
    }
    if (v.t == JT_STR && !m->p && k != rt->s_length && !ES_SIM(v.u.s) && ic_vale(rt->p_string, (uint32_t)(m->num >> 32), k)) return rt->p_string->pv[m->num >> 32];
    return ic_busca(rt, m, v, k);
}
/* SOMA_1038: this.x = v en un constructor: con la misma forma de antes se pasa a la misma de despues, si nadie de sus prototipos la tiene (un set, o de solo lectura) */
static __attribute__((noinline)) int ic_nueva(struct jrt *rt, struct jic *m, jobj *o, jstr *k, jv x)
{
    struct jforma *nf = (struct jforma *)m->p; if (!nf || nf->de != (o->fo ? o->fo : rt->fo0) || nf->n != o->np + 1 || nf->t->k[o->np] != k || !o->extensible) return 0;
    for (const jobj *q = o->proto; q; q = q->proto) if (q->cls == JC_PROXY || (q->np && js_pos(q, k) >= 0)) return 0;
    if (o->np >= o->cap) pv_crece(rt, o, nf->t->usado);
    o->fo = nf; o->pv[o->np++] = x; return 1;
}
static inline void ic_put(struct jrt *rt, struct jic *m, jv v, jstr *k, jv x)
{
    if (v.t == JT_OBJ && (v.u.o->cls == JC_OBJECT || v.u.o->cls == JC_FUNC) && !v.u.o->frozen) {
        jobj *o = v.u.o; uint32_t i = (uint32_t)m->num;
        if (i < o->np && o->fo->t->k[i] == k) { if (!(o->fo->t->fl[i] & (JP_RO | JP_ACC))) { o->pv[i] = x; return; } }
        else if (k->interned && o->np) { int z = js_pos(o, k); if (z >= 0 && !(js_fl(o, z) & JP_ACC)) { m->p = !o->fo->propia && o->np == o->fo->n ? o->fo : 0; m->num = (uint64_t)(uint32_t)z | (uint64_t)IC_NO << 32; } else if (z >= 0) goto lento; }
        if (o->cls == JC_OBJECT && k->interned && k->d[0] != '#') {
            if (ic_nueva(rt, m, o, k, x)) return;
            uint32_t n = o->np; js_put(rt, v, k, x);
            if (o->np == n + 1 && !o->fo->propia && o->fo->n == o->np && o->fo->t->k[n] == k && o->fo->t->fl[n] == JP_ENUM) { m->p = o->fo; m->num = (uint64_t)n | (uint64_t)IC_NO << 32; }
            return;
        }
    }
lento:
    if (k->d[0] == '#') priv_put(rt, v, k, x); else js_put(rt, v, k, x);
}
static int args_sigue(struct scope *sc) { struct scope *f = fn_scope(sc); return f && f->callee && f->callee->cls == JC_FUNC && f->callee->u.fn.node && !((struct jfi *)f->callee->u.fn.node->p)->strict; }   /* en modo estricto, arguments y los parametros van cada uno por su lado */
static void ref_put(struct jrt *rt, struct jn *t, struct scope *sc, jv o, jstr *ks, jv key, jv v)
{
    if (t->a->t == N_SUPER) { super_put(rt, sc, ks ? ks : js_tokey(rt, key), v); return; }
    if (ks) ic_put(rt, JIC(t), o, ks, v); else js_putv(rt, o, key, v);
    if (t->a->t == N_ARGS && !ks && o.t == JT_OBJ && o.u.o->cls == JC_ARGS && args_sigue(sc)) {       /* arguments[i] = v cambia tambien el parametro i (modo no estricto) */
        struct scope *f = fn_scope(sc); int64_t ix;
        if (f && f->callee && f->callee->cls == JC_FUNC && js_to_index(rt, key, &ix)) {
            int i = 0; for (struct jn *p = f->callee->u.fn.node->a; p; p = p->next, i++) { if (p->t != N_IDENT || i >= f->argc) break; if (i == ix) { struct jvar *q = scope_find(f, p->str); if (q) q->v = v; break; } }
        }
    }
}
static jv ref_get(struct jrt *rt, struct jn *t, struct scope *sc, jv o, jstr *ks, jv key)
{
    if (t->a->t == N_SUPER) return super_get(rt, sc, js_intern(rt, ks ? ks : js_tokey(rt, key)));
    return ks ? ic_get(rt, JIC(t), o, ks) : js_getv(rt, o, key);
}
static jv eval_member_obj(struct jrt *rt, struct jn *m, struct scope *sc, jv *keyout, jstr **keystr)
{
    jv o; if (m->a->t == N_SUPER) { struct scope *f = fn_scope(sc); o = f ? f->this_v : jundef(); } else o = EVAL_HOJA(rt, m->a, sc);
    *keystr = 0;
    if (m->fl & NF_SHORT) *keystr = m->b->str; else *keyout = EVAL_HOJA(rt, m->b, sc);
    return o;
}
static jv construct_obj(struct jrt *rt, jv fn, jv *args, int argc, jobj *nt);
/* SOMA_188: eval directo (ES 19.2.1.1 PerformEval, modo no estricto): el codigo ve y modifica las variables del ambito que
   llama; sus var y funciones van al ambito de variables de la funcion (o al global); let/const quedan en un ambito propio. */
static void hoist_funcs(struct jrt *rt, struct jn *s, struct scope *sc);
/* SOMA_968: el valor de eval("if (x) 1; else 2") o de un bloque es el de su ultima expresion */
static int eval_valor(struct jrt *rt, struct jn *s, struct scope *sc, jv *last)
{
    for (; s; s = s->next) {
        int c = C_NORMAL;
        if (s->t == N_EXPR) { *last = eval(rt, s->a, sc); continue; }
        if (s->t == N_IF) { struct jn *r = js_truthy(eval(rt, s->a, sc)) ? s->b : s->c; *last = jundef(); if (r) { if (r->t == N_BLOCK || r->t == N_IF || r->t == N_EXPR) { struct jn sola = *r; sola.next = 0; c = eval_valor(rt, &sola, sc, last); } else c = exec(rt, r, sc); } }
        else if (s->t == N_BLOCK) { struct scope *bs = s->ival > 0 ? blq_scope(rt, sc, (struct jlx *)s->p, s->ival, 0) : sc; hoist_funcs(rt, s->a, bs); c = eval_valor(rt, s->a, bs, last); }
        else c = exec(rt, s, sc);
        if (c == C_RETURN || c == C_BREAK || c == C_CONTINUE) return c;
    }
    return C_NORMAL;
}
static jv eval_direct(struct jrt *rt, const char *src, uint32_t len, struct scope *sc)
{
    int line = 0; char msg[160];
    struct jn *prog = js_parse(rt, src, len, &line, msg, sizeof msg);
    if (!prog) js_throw(rt, jobjv(js_err_sintaxis(rt, msg, "eval", line)));
    struct jfi *fi = (struct jfi *)prog->p;
    struct scope *f = sc; while (f && !f->is_fn && !f->arrow && f->parent) f = f->parent;
    int global = !f || (!f->parent && !f->is_fn && !f->arrow);
    struct scope *es = blq_scope(rt, sc, fi->lx, fi->lx->nv + 8, 0);
    for (int i = 0; i < fi->nvn; i++) {
        jstr *nm = fi->vn[i];
        if (global) { if (js_pos(rt->global, nm) < 0) js_def(rt, rt->global, nm, jundef(), JP_ENUM); continue; }
        int found = 0; for (struct scope *q = sc; q && !found; q = q->parent) { for (uint32_t k = 0; k < q->n; k++) if (q->vars[k].name == nm) { found = 1; break; } if (q == f) break; }
        if (!found) scope_add(rt, f, nm, jundef(), 0);
    }
    hoist_funcs(rt, prog->b, global ? rt->gscope : f);
    jv last = jundef();
    (void)eval_valor(rt, prog->b, es, &last);
    return last;
}
static __attribute__((noinline)) jv eval_call_raro(struct jrt *rt, struct jn *n, struct scope *sc)
{
    struct jn *callee = n->a; jv fn, thisv = jundef(); jv small[6]; int argc;
    if (callee->t == N_SUPER) {
        struct scope *f = fn_scope(sc); if (!f || !f->callee) js_throw_err(rt, E_SYNTAX, "'super' fuera de un constructor");
        jobj *parent = f->callee->proto; jv *args = eval_args(rt, n->b, sc, &argc, small, 6);
        if (!parent || !js_is_callable(jobjv(parent))) js_throw_err(rt, E_TYPE, "La clase padre no es un constructor");
        jv r = construct_obj(rt, jobjv(parent), args, argc, f->newtarget ? f->newtarget : f->callee);
        f->this_v = r;
        /* campos de instancia de esta clase */
        if (FN_CLASE(f->callee) && r.t == JT_OBJ) {
            struct scope *cs = f->callee->u.fn.env;
            for (struct jn *m = FN_CLASE(f->callee)->b; m; m = m->next) if ((m->fl & NF_FIELD) && !(m->fl & NF_STATIC)) {
                struct scope *fs = new_scope_fn(rt, cs, 0, 0); fs->is_fn = 1; fs->arrow = 0; fs->this_v = r; fs->home = FN_CASA(f->callee);
                jstr *key = (m->fl & NF_COMPUTED) ? js_tokey(rt, eval(rt, m->a, cs)) : m->a->str;
                js_def(rt, r.u.o, js_intern(rt, key), m->b ? eval(rt, m->b, fs) : jundef(), CAMPO_FL(m, key));
            }
        }
        return r;
    }
    if (callee->t == N_MEMBER) {
        if (callee->a->t == N_SUPER) {
            struct scope *f = fn_scope(sc); jstr *k = (callee->fl & NF_SHORT) ? callee->b->str : js_tokey(rt, eval(rt, callee->b, sc));
            fn = super_get(rt, sc, js_intern(rt, k)); thisv = f ? f->this_v : jundef();
        } else {
            rt->sc_flag = 0;
            jv key; jstr *ks; jv o = eval_member_obj(rt, callee, sc, &key, &ks);
            if (rt->sc_flag && ES_CADENA(callee->a)) return jundef();
            rt->sc_flag = 0;
            if ((callee->fl & NF_OPT) && IS_NULLISH(o)) { rt->sc_flag = 1; return jundef(); }
            thisv = o; fn = ks ? ic_get(rt, JIC(callee), o, ks) : js_getv(rt, o, key);
            if (!js_is_callable(fn)) {
                if ((n->fl & NF_OPT) && IS_NULLISH(fn)) { rt->sc_flag = 1; return jundef(); }
                { char tx[180]; js_throw_err(rt, E_TYPE, "%s no es una funcion", js_texto(rt, callee, tx, sizeof tx)); }
            }
        }
    } else {
        rt->sc_flag = 0;
        /* SOMA_860_WEBS2: dentro de with, f() que se resuelve en el objeto del with recibe ese objeto como this (Alpine.js evalua
         * x-data con with(scope): sus metodos usan this.campo; en arstechnica.com daba false o ReferenceError) */
        if (callee->t == N_IDENT && sc && sc->has_with) { jobj *w = with_target(rt, sc, callee->str); if (w) { fn = js_get(rt, jobjv(w), callee->str); thisv = jobjv(w); goto llamada; } }
        fn = eval(rt, callee, sc);
        if (rt->sc_flag && ES_CADENA(callee)) return jundef();
        if (callee->t == N_IDENT && (callee->str == rt->s_undefined)) {}
    }
llamada:
    if ((n->fl & NF_OPT) && IS_NULLISH(fn)) { rt->sc_flag = 1; return jundef(); }
    if (!js_is_callable(fn)) { char tx[180]; js_throw_err(rt, E_TYPE, "%s no es una funcion", js_texto(rt, callee, tx, sizeof tx)); }
    jv *args = eval_args(rt, n->b, sc, &argc, small, 6);
    if (callee->t == N_IDENT && callee->str == rt->s_eval188 && fn.t == JT_OBJ && fn.u.o == rt->eval_fn && rt->eval_fn && !web_feat_off("jsdeval")) {   /* SOMA_188: eval directo */
        if (argc < 1 || args[0].t != JT_STR) return argc ? args[0] : jundef();
        rt->cur_line = n->line;
        return eval_direct(rt, args[0].u.s->d, args[0].u.s->len, sc);
    }
    rt->cur_line = n->line;
#ifdef WJS_DEBUG_COL
    rt->cur_col = n->col;
#endif

    jv r = js_call(rt, fn, thisv, args, argc); rt->sc_flag = 0; return r;   /* SOMA_1038: un "?." cortado dentro de los argumentos no corta esto: Object.keys(x?.y || {}).forEach(f) no llamaba a f */
}
static jv call_facil(struct jrt *rt, jobj *fo, struct jn *fn, struct jfi *fi, jv thisv, jv *args, int argc);
/* SOMA_1038: o.f(...) y f(...), que son casi todas. Lo demas (super, "?.", with, eval), en eval_call_raro */
static __attribute__((noinline)) jv eval_call(struct jrt *rt, struct jn *n, struct scope *sc)
{
    struct jn *c = n->a; jv fn, thisv = jundef(), small[6]; int argc;
    if (c->t == N_MEMBER && !(c->fl & (NF_OPT | NF_CADENA)) && c->a->t != N_SUPER) {
        thisv = EVAL_HOJA(rt, c->a, sc);
        if (c->fl & NF_SHORT) fn = ic_get(rt, JIC(c), thisv, c->b->str); else { jv k = EVAL_HOJA(rt, c->b, sc); fn = getv_ya(rt, thisv, k); }
    } else if (c->t == N_IDENT && sc && !sc->has_with && c->str != rt->s_eval188) fn = ident_get(rt, c, sc);
    else return eval_call_raro(rt, n, sc);
    if ((n->fl & NF_OPT) && IS_NULLISH(fn)) { rt->sc_flag = 1; return jundef(); }
    jv *args = eval_args(rt, n->b, sc, &argc, small, 6), r; jobj *f = fn.u.o;
    if (!js_is_callable(fn)) { char tx[180]; js_throw_err(rt, E_TYPE, "%s no es una funcion", js_texto(rt, c, tx, sizeof tx)); }      /* SOMA_1314: despues de los argumentos, como manda la norma */
    rt->cur_line = n->line;
#ifdef WJS_DEBUG_COL
    rt->cur_col = n->col;
#endif
    if (f->cls == JC_FUNC && f->u.fn.node && ((struct jfi *)f->u.fn.node->p)->facil == 1 && !rt->co_body) { web_fault_point(2); r = call_facil(rt, f, f->u.fn.node, (struct jfi *)f->u.fn.node->p, thisv, args, argc); }
    else if (f->cls == JC_NATIVE && !f->lee) { js_check_stack(rt); rt->new_target = 0; rt->cur_native = f; r = f->u.nat.f(rt, thisv, args, argc, f->magic); }   /* SOMA_1131 */
    else r = js_call(rt, fn, thisv, args, argc);
    rt->sc_flag = 0; return r;
}

/* SOMA_856_YOUTUBE_ARRANCA: arguments no es un Array: hereda de Object y tiene su propio Symbol.iterator (antes heredaba de Array.prototype y "arguments instanceof
 * Array" daba true: el Ew() de Closure lo devolvia tal cual y [x].concat(Ew(arguments)) metia el objeto entero como un solo argumento) */
static jobj *args_crea(struct jrt *rt, jv *args, int argc, jobj *fo, int estricto)
{
    jobj *a = js_array_from(rt, args, (uint32_t)argc); a->cls = JC_ARGS; a->proto = rt->p_object; estricto = estricto != 0;
    struct jforma *f = rt->fo_args[estricto];                             /* SOMA_1131: todos tienen la misma forma: la primera vez se construye y se apunta */
    if (f) { jv *v = (jv *)js_alloc(rt, 2 * (uint32_t)sizeof *v); v[0] = rt->args_iter; if (!estricto) v[1] = jobjv(fo); a->pv = v; a->cap = 2; a->np = f->n; a->fo = f; return a; }
    if (rt->args_iter.t != JT_OBJ) rt->args_iter = js_get_c(rt, jobjv(rt->p_array), "values");
    js_def(rt, a, rt->s_iter, rt->args_iter, 0);
    if (!estricto) js_def(rt, a, rt->s_callee, jobjv(fo), 0);             /* SOMA_968 */
    if (!a->fo->propia && a->fo->n == a->np && a->np <= 2 && rt->args_iter.t == JT_OBJ) rt->fo_args[estricto] = a->fo;
    return a;
}
/* SOMA_1131_PASOS: muchas funciones solo miran arguments.length y arguments[i] (lo que deja un traductor con los valores por defecto y los "..."). El objeto se crea
 * cuando alguien lo pide entero (args_ve); lo otro sale de lo que mando quien llamo (scope.argv). Con cierres, eval o algo que se llame arguments, como siempre: al entrar */
static int args_luego(struct jrt *rt, const struct jfi *fi)
{
    if (fi->uses_args != 1 || fi->has_closure || fi->dinamico) return 0;
    for (int i = 0; i < fi->nvn; i++) if (fi->vn[i] == rt->s_arguments) return 0;
    return 1;
}
SIEMPRE struct jfi *args_fi(const struct scope *f) { return f && f->callee && f->callee->cls == JC_FUNC && f->callee->u.fn.node ? (struct jfi *)f->callee->u.fn.node->p : 0; }
/* SOMA_971: arguments en modo no estricto sigue a los parametros: si alguno se ha cambiado, se ve en arguments[i] */
static __attribute__((noinline)) jv args_ve(struct jrt *rt, struct jn *n, struct scope *sc)
{
    struct scope *f = fn_scope(sc); struct jfi *fi = args_fi(f); jv v;
    if (f && f->con_args == 2) {
        if (sc->has_with) { jobj *w = with_target(rt, sc, n->str); if (w) return js_get(rt, jobjv(w), n->str); }
        v = jobjv(args_crea(rt, f->argv, f->argc, f->callee, fi->strict)); scope_add(rt, f, rt->s_arguments, v, 0); f->con_args = 1;
    } else { struct jvar *q = ident_local(rt, n, sc); v = q && !VACIA(q) ? q->v : lookup_ident(rt, n->str, sc, 0); }
    if (v.t == JT_OBJ && v.u.o->cls == JC_ARGS && fi && fi->prm_set && !fi->strict) {
        uint32_t i = 0;
        for (struct jn *p = f->callee->u.fn.node->a; p && p->t == N_IDENT && (int)i < f->argc && i < v.u.o->alen; p = p->next, i++) { struct jvar *q = scope_find(f, p->str); if (q) v.u.o->el[i] = q->v; }
    }
    return v;
}
static __attribute__((noinline)) jv eval_assign(struct jrt *rt, struct jn *n, struct scope *sc)
{
    struct jn *t = n->a; int op = n->op;
    if (op == 0) {
        if (t->t == N_IDENT) {
            jv v = eval(rt, n->b, sc); struct jvar *q = var_ya(t, sc);
            if (q && q->kind != 2 && q->v.t - 1u < JT_OBJ) q->v = v; else ident_set(rt, t, v, sc);   /* SOMA_533_JS */
            return v;
        }
        if (t->t == N_MEMBER) {
            rt->sc_flag = 0;
            jv key; jstr *ks; jv o = eval_member_obj(rt, t, sc, &key, &ks); jv v;
            v = eval(rt, n->b, sc);
            ref_put(rt, t, sc, o, ks, key, v);
            return v;
        }
        jv v = eval(rt, n->b, sc); bind_pattern(rt, t, v, sc, -1); return v;
    }
    /* compuestas / logicas */
    jv old, o = jundef(), key = jundef(); jstr *ks = 0;
    if (t->t == N_IDENT) old = EVAL_HOJA(rt, t, sc);
    else if (t->t == N_MEMBER) { o = eval_member_obj(rt, t, sc, &key, &ks); old = ref_get(rt, t, sc, o, ks, key); }
    else js_throw_err(rt, E_SYNTAX, "destino de asignacion invalido");
    jv v;
    if (op == B_LAND) { if (!js_truthy(old)) return old; v = eval(rt, n->b, sc); }
    else if (op == B_LOR) { if (js_truthy(old)) return old; v = eval(rt, n->b, sc); }
    else if (op == B_NULLISH) { if (!IS_NULLISH(old)) return old; v = eval(rt, n->b, sc); }
    else { jv b = EVAL_HOJA(rt, n->b, sc); if (!num_ya(op, old, b, &v)) v = bin_op(rt, op, old, b); }
    if (t->t == N_IDENT) ident_set(rt, t, v, sc); else ref_put(rt, t, sc, o, ks, key, v);
    return v;
}
static __attribute__((noinline)) jv eval_update(struct jrt *rt, struct jn *n, struct scope *sc)
{
    struct jn *t = n->a; jv old, o = jundef(), key = jundef(); jstr *ks = 0;
#ifdef F64_EN_SITIO
    if (t->t == N_IDENT) {                                                /* SOMA_1131: i++ */
        struct jvar *q = var_ya(t, sc);
        if (q && q->v.t == JT_NUM && q->kind != 2) { const f64 a = q->v.u.n, b = hw_n(n->op == '+' ? hw_de(a) + 1.0 : hw_de(a) - 1.0); q->v.u.n = b; return jnum(n->fl & 1 ? b : a); }
    }
#endif
    if (t->t == N_IDENT) old = ident_get(rt, t, sc);
    else if (t->t == N_MEMBER) { o = eval_member_obj(rt, t, sc, &key, &ks); old = ref_get(rt, t, sc, o, ks, key); }
    else { js_throw_err(rt, E_SYNTAX, "destino invalido en ++/--"); return jundef(); }
    if (js_is_big(old)) { jv bn = js_big_inc(rt, old, n->op == '+' ? 1 : -1); if (t->t == N_IDENT) assign_ident(rt, t->str, bn, sc); else ref_put(rt, t, sc, o, ks, key, bn); return n->fl & 1 ? bn : old; }   /* SOMA 188B */
    f64 x, y;
#ifdef F64_EN_SITIO
    if (old.t == JT_NUM) { x = old.u.n; y = hw_n(n->op == '+' ? hw_de(x) + 1.0 : hw_de(x) - 1.0); } else
#endif
    { int32_t xi;
    if (old.t == JT_NUM && f64_es_int(old.u.n, &xi)) { x = old.u.n; y = f64_from_i64((int64_t)xi + (n->op == '+' ? 1 : -1)); }   /* SOMA_533_JS: i++ entero */
    else { x = js_tonum(rt, old); y = n->op == '+' ? f64_add(x, F64_ONE) : f64_sub(x, F64_ONE); } }
    jv nv = jnum(y);
    if (t->t == N_IDENT) ident_set(rt, t, nv, sc); else ref_put(rt, t, sc, o, ks, key, nv);
    return n->fl & 1 ? nv : jnum(x);
}
static __attribute__((noinline)) jv eval_unary(struct jrt *rt, struct jn *n, struct scope *sc)
{
    switch (n->op) {
    case '!': return jbool(!js_truthy(eval(rt, n->a, sc)));
    case '-': { jv v = eval(rt, n->a, sc); if (js_is_big(v)) return js_big_neg(rt, v); return jnum(f64_neg(js_tonum(rt, v))); }
    case '+': return jnum(js_tonum(rt, eval(rt, n->a, sc)));
    case '~': { jv v = eval(rt, n->a, sc); if (js_is_big(v)) return js_big_not(rt, v); return jint(~f64_to_i32(js_tonum(rt, v))); }
    case 'v': eval(rt, n->a, sc); return jundef();
    case 't': {
        jv v = n->a->t == N_IDENT ? ident_tipo(rt, n->a, sc) : eval(rt, n->a, sc);
        switch (v.t) {                                                    /* SOMA_1038: las palabras, ya internadas */
        case JT_UNDEF: return jstrv(rt->s_undefined); case JT_NULL: return jstrv(rt->s_object); case JT_BOOL: return jstrv(rt->s_boolean); case JT_NUM: return jstrv(rt->s_number);
        case JT_STR: if (!ES_SIM(v.u.s)) return jstrv(rt->s_string); break;
        default: if (v.u.o->cls == JC_FUNC || v.u.o->cls == JC_NATIVE) return jstrv(rt->s_function); if (v.u.o->cls == JC_OBJECT || v.u.o->cls == JC_ARRAY) return jstrv(rt->s_object); break;
        }
        return jstrv(js_intern_c(rt, js_typeof(rt, v)));
    }
    case 'd': {
        struct jn *t = n->a;
        if (t->t == N_MEMBER) {
            jv key; jstr *ks; jv o = eval_member_obj(rt, t, sc, &key, &ks); if (o.t != JT_OBJ) return jbool(1);
            if (!ks) ks = js_tokey(rt, key);
            return jbool(js_delete(rt, o.u.o, ks));
        }
        return jbool(1);
    }
    }
    return jundef();
}
static void obj_mete_todo(struct jrt *rt, jobj *o, jv s)      /* { ...s } */
{
    if (s.t == JT_OBJ) {
        jobj *so = s.u.o;
        if (so->cls == JC_PROXY || so->cls == JC_HOST || so->cls == JC_STRING) {   /* SOMA_971: lo que da ownKeys */
            jobj *ks = js_own_keys(rt, s, 0);
            for (uint32_t i = 0; i < ks->alen; i++) if (ks->el[i].t == JT_STR) js_def(rt, o, js_intern(rt, ks->el[i].u.s), js_get(rt, s, ks->el[i].u.s), JP_ENUM);
            if (so->cls != JC_HOST) return;
        }
        if (so->cls == JC_ARRAY || so->cls == JC_ARGS) for (uint32_t i = 0; i < so->alen; i++) { char t[16]; int l = wu_itoa(i, t); js_def(rt, o, js_intern_n(rt, t, (uint32_t)l), so->el[i], JP_ENUM); }
        for (uint32_t i = 0; i < so->np; i++) { struct jprop pv, *pp = js_ver(so, (int)i, &pv); if (!(pp->flags & JP_ENUM) || (pp->key->d[0] == '\377' && pp->key->d[1] == '\376' && !js_user_sym(pp->key))) continue;   /* SOMA_345: {...o} copia tambien los simbolos */ js_def(rt, o, pp->key, (pp->flags & JP_ACC) ? js_get(rt, s, pp->key) : pp->val, JP_ENUM); }
    } else if (s.t == JT_STR) { uint32_t n16 = js_u16len(s.u.s); for (uint32_t i = 0; i < n16; i++) { char t[16]; int l = wu_itoa(i, t); js_def(rt, o, js_intern_n(rt, t, (uint32_t)l), jstrv(js_u16_char(rt, s.u.s, i)), JP_ENUM); } }
}
static __attribute__((noinline)) jv eval_object(struct jrt *rt, struct jn *n, struct scope *sc)
{
    jobj *o = js_obj_new(rt, rt->p_object); jv ov = jobjv(o);
    /* SOMA_1038: { a: 1, b: f } hace siempre un objeto de la misma forma: la primera vez se construye y se apunta (p); las demas se ponen los valores en su sitio */
    if (n->p) {
        struct jforma *f = (struct jforma *)n->p; jv *v = (jv *)js_alloc(rt, f->n * (uint32_t)sizeof *v); uint32_t i = 0; o->pv = v; o->cap = f->n;
        for (struct jn *p = n->a; p; p = p->next) v[i++] = p->fl & NF_METHOD ? make_closure(rt, p->b, sc, o) : EVAL_HOJA(rt, p->b, sc);
        o->fo = f; o->np = f->n; return ov;
    }
    int fijo = n->ival == 0; uint32_t cuantas = 0;
    for (struct jn *p = n->a; p; p = p->next) {
        cuantas++; if (p->t == N_SPREAD || (p->fl & (NF_COMPUTED | NF_GETTER | NF_SETTER)) || p->a->str == rt->s_proto) fijo = 0;
        if (p->t == N_SPREAD) {
            obj_mete_todo(rt, o, eval(rt, p->a, sc));
            continue;
        }
        jstr *key = (p->fl & NF_COMPUTED) ? js_tokey(rt, eval(rt, p->a, sc)) : p->a->str; key = js_intern(rt, key);
        if (p->fl & (NF_GETTER | NF_SETTER)) {
            jv f = make_closure(rt, p->b, sc, o);
            js_def_acc(rt, o, key, (p->fl & NF_GETTER) ? f : jundef(), (p->fl & NF_SETTER) ? f : jundef(), JP_ENUM);
        } else if (p->fl & NF_METHOD) js_def(rt, o, key, make_closure(rt, p->b, sc, o), JP_ENUM);
        else {
            jv v = eval(rt, p->b, sc);
            if (key == rt->s_proto && !(p->fl & (NF_SHORT | NF_COMPUTED))) { if (v.t == JT_OBJ) o->proto = v.u.o; else if (v.t == JT_NULL) o->proto = 0; continue; }
            js_def(rt, o, key, v, JP_ENUM);
        }
    }
    if (fijo && cuantas && o->np == cuantas && o->fo && !o->fo->propia && o->fo->n == cuantas) n->p = o->fo; else n->ival = 1;
    return ov;
}
static jv eval_class(struct jrt *rt, struct jn *n, struct scope *sc);
/* SOMA_1007: lo corriente, cada cosa en su funcion y eval solo reparte: con todo dentro, cada llamada guardaba seis registros y apartaba medio KiB de
 * pila para los casos raros */
#define APARTE static __attribute__((noinline))
APARTE jv ev_binaria(struct jrt *rt, struct jn *n, struct scope *sc)   /* SOMA_533_JS */
{
    jv a = EVAL_HOJA(rt, n->a, sc), b = EVAL_HOJA(rt, n->b, sc), r;
    return num_ya(n->op, a, b, &r) ? r : bin_op(rt, n->op, a, b);
}
/* SOMA_1131: una condicion (if, while, for, !, &&, ||, ?:) da si o no sin pasar por un valor */
static int cond(struct jrt *rt, struct jn *n, struct scope *sc)
{
    for (;;) {
        if (n->t == N_UNARY && n->op == '!') return !cond(rt, n->a, sc);
        if (n->t == N_LOGICAL && n->op != B_NULLISH) { if (cond(rt, n->a, sc) != (n->op == B_LAND)) return n->op != B_LAND; n = n->b; continue; }
        return verdad(EVAL_HOJA(rt, n, sc));
    }
}
APARTE jv ev_logica(struct jrt *rt, struct jn *n, struct scope *sc)
{
    jv a = EVAL_HOJA(rt, n->a, sc); int si = n->op == B_LAND ? verdad(a) : n->op == B_LOR ? !verdad(a) : IS_NULLISH(a);
    return si ? EVAL_HOJA(rt, n->b, sc) : a;
}
APARTE jv ev_cond(struct jrt *rt, struct jn *n, struct scope *sc) { struct jn *q = cond(rt, n->a, sc) ? n->b : n->c; return EVAL_HOJA(rt, q, sc); }
APARTE jv ev_no(struct jrt *rt, struct jn *n, struct scope *sc) { return jbool(!cond(rt, n->a, sc)); }
APARTE jv ev_seq(struct jrt *rt, struct jn *n, struct scope *sc) { struct jn *e = n->a; if (!e) return jundef(); for (; e->next; e = e->next) eval(rt, e, sc); return eval(rt, e, sc); }
APARTE jv ev_miembro_raro(struct jrt *rt, struct jn *n, struct scope *sc)
{
    if (n->a->t == N_SUPER) { jstr *k = (n->fl & NF_SHORT) ? n->b->str : js_tokey(rt, eval(rt, n->b, sc)); return super_get(rt, sc, js_intern(rt, k)); }
    rt->sc_flag = 0;
    jv o = eval(rt, n->a, sc), key = jundef(); jstr *ks = 0; if (n->fl & NF_SHORT) ks = n->b->str;
    if (rt->sc_flag && ES_CADENA(n->a)) return jundef();
    if (!ks) key = EVAL_HOJA(rt, n->b, sc);
    rt->sc_flag = 0;
    if (o.t <= JT_NULL) {
        if (n->fl & NF_OPT) { rt->sc_flag = 1; return jundef(); }
        js_throw_err(rt, E_TYPE, "No se pueden leer propiedades de %s (leyendo '%s')", o.t == JT_NULL ? "null" : "undefined", ks ? ks->d : js_tokey(rt, key)->d);
    }
    return ks ? ic_get(rt, JIC(n), o, ks) : js_getv(rt, o, key);
}
static int args_mira(struct jrt *rt, struct jn *n, struct scope *sc, jv *r);
APARTE jv ev_miembro(struct jrt *rt, struct jn *n, struct scope *sc)        /* SOMA_1038: a.b y a[b], que son casi todos */
{
    if ((n->fl & (NF_OPT | NF_CADENA)) || n->a->t == N_SUPER) return ev_miembro_raro(rt, n, sc);
    if (n->a->t == N_ARGS) { jv r; if (args_mira(rt, n, sc, &r)) return r; }
    jv o = EVAL_HOJA(rt, n->a, sc);
    if (n->fl & NF_SHORT) return ic_get(rt, JIC(n), o, n->b->str);
    if (o.t <= JT_NULL) { jv k = EVAL_HOJA(rt, n->b, sc); js_throw_err(rt, E_TYPE, "No se pueden leer propiedades de %s (leyendo '%s')", o.t == JT_NULL ? "null" : "undefined", js_tokey(rt, k)->d); }
    jv k = EVAL_HOJA(rt, n->b, sc); return getv_ya(rt, o, k);
}
/* arguments.length y arguments[i] sin crear arguments. 0: que se cree */
static __attribute__((noinline)) int args_mira(struct jrt *rt, struct jn *n, struct scope *sc, jv *r)
{
    struct scope *f = fn_scope(sc); if (!f || f->con_args != 2 || sc->has_with) return 0;
    if (n->fl & NF_SHORT) { if (n->b->str != rt->s_length) return 0; *r = jint(f->argc); return 1; }
    struct jfi *fi = args_fi(f); if (fi->prm_set && !fi->strict) return 0;
    if (n->b->t != N_IDENT && n->b->t != N_NUM) return 0;                 /* evaluarlo dos veces no puede hacer nada */
    jv k = EVAL_HOJA(rt, n->b, sc); uint32_t i; if (f->con_args != 2 || !indice(k, &i) || i >= (uint32_t)f->argc) return 0;
    *r = f->argv[i]; if (IS_HOLE(*r)) r->u.n = 0; return 1;
}
static jv eval_resto(struct jrt *rt, struct jn *n, struct scope *sc);
/* SOMA_1038: un salto por tabla y nada mas: es lo que mas veces se hace al ejecutar una web (con el switch, cada nodo guardaba y recuperaba registros) */
APARTE jv ev_str(struct jrt *rt, struct jn *n, struct scope *sc) { (void)rt; (void)sc; return jstrv(n->str); }
APARTE jv ev_num(struct jrt *rt, struct jn *n, struct scope *sc) { if (n->ival != 0x42) return jnum(n->num); return eval_resto(rt, n, sc); }
APARTE jv ev_this(struct jrt *rt, struct jn *n, struct scope *sc) { struct scope *f = fn_scope(sc); return f && f->this_v.t != JT_UNDEF ? f->this_v : eval_resto(rt, n, sc); }
APARTE jv ev_const(struct jrt *rt, struct jn *n, struct scope *sc) { (void)rt; (void)sc; return n->t == N_NULL ? jnull() : n->t == N_UNDEF ? jundef() : jbool(n->t == N_TRUE); }
APARTE jv ev_func(struct jrt *rt, struct jn *n, struct scope *sc) { return make_closure(rt, n, sc, 0); }
APARTE jv ev_unaria(struct jrt *rt, struct jn *n, struct scope *sc) { if (n->op == '!') return ev_no(rt, n, sc); return eval_unary(rt, n, sc); }
static jv (*const EV[N_CUANTOS])(struct jrt *, struct jn *, struct scope *) = {
    [0] = eval_resto, [N_TPL ... N_REGEX] = eval_resto, [N_ARRAY] = eval_resto, [N_PROP] = eval_resto, [N_CLASS] = eval_resto, [N_NEW] = eval_resto, [N_SPREAD ... N_CUANTOS - 1] = eval_resto,
    [N_STR] = ev_str, [N_IDENT] = ident_get, [N_NUM] = ev_num, [N_THIS] = ev_this, [N_MEMBER] = ev_miembro, [N_CALL] = eval_call,
    [N_BINARY] = ev_binaria, [N_LOGICAL] = ev_logica, [N_COND] = ev_cond, [N_ASSIGN] = eval_assign, [N_SEQ] = ev_seq, [N_NULL] = ev_const, [N_TRUE] = ev_const, [N_FALSE] = ev_const,
    [N_UNDEF] = ev_const, [N_OBJECT] = eval_object, [N_FUNC] = ev_func, [N_UNARY] = ev_unaria, [N_UPDATE] = eval_update };
APARTE jv ev_paso(struct jrt *rt, struct jn *n, struct scope *sc) { js_step(rt); return EV[n->t](rt, n, sc); }
static inline jv eval(struct jrt *rt, struct jn *n, struct scope *sc)
{
    if (__builtin_expect(++rt->steps > rt->step_limit, 0)) return ev_paso(rt, n, sc);
    return EV[n->t](rt, n, sc);
}
APARTE jv eval_resto(struct jrt *rt, struct jn *n, struct scope *sc)
{
    switch (n->t) {
    case N_NUM: if (n->ival == 0x42 && n->str) return js_big_literal(rt, n->str); return jnum(n->num);
    case N_TPL: {
        jstr *r = n->a->str; struct jn *e = n->b, *s = n->a->next;
        while (e) { jv v = eval(rt, e, sc); if (v.t == JT_STR && ES_SIM(v.u.s)) js_throw_err(rt, E_TYPE, "Cannot convert a Symbol value to a string"); r = js_str_concat(rt, r, js_tostr(rt, v.t == JT_OBJ ? js_toprim(rt, v, 1) : v)); if (s) { r = js_str_concat(rt, r, s->str); s = s->next; } e = e->next; }
        return jstrv(r);
    }
    case N_REGEX: return jobjv(js_regex_new(rt, n->str, (jstr *)n->p));
    case N_ARGS: return args_ve(rt, n, sc);   /* SOMA_971 */
    case N_THIS: { struct scope *f = fn_scope(sc); if (!f) return jobjv(rt->global); if (f->this_v.t == JT_UNDEF && f->callee && (f->callee->u.fn.node ? (f->callee->u.fn.node->fl & NF_DERIVED) : FN_CLASE(f->callee) && (FN_CLASE(f->callee)->fl & NF_DERIVED)) && f->newtarget) js_throw_err(rt, E_REFERENCE, "Debe llamar a super() antes de usar 'this'"); return f->this_v; }
    case N_ARRAY: {
        jobj *a = js_arr_new(rt, 0);
        for (struct jn *e = n->a; e; e = e->next) {
            if (e->t == N_HOLE) js_arr_push_raw(rt, a, jhole());
            else if (e->t == N_SPREAD) js_iterate(rt, eval(rt, e->a, sc), spread_cb, a);
            else js_arr_push(rt, a, eval(rt, e, sc));
        }
        return jobjv(a);
    }
    case N_CLASS: return eval_class(rt, n, sc);
    case N_NEW: {
        jv fn = eval(rt, n->a, sc); jv small[6]; int argc; jv *args = eval_args(rt, n->b, sc, &argc, small, 6);
        if (!js_is_callable(fn)) { char tx[180]; js_throw_err(rt, E_TYPE, "%s no es un constructor", js_texto(rt, n->a, tx, sizeof tx)); }
        rt->cur_line = n->line;
#ifdef WJS_DEBUG_COL
    rt->cur_col = n->col;
#endif
 return js_construct(rt, fn, args, argc, 0);
    }
    case N_AWAIT: { jv v = eval(rt, n->a, sc); return js_await(rt, v); }
    case N_YIELD: { jv v = n->a ? eval(rt, n->a, sc) : jundef(); return n->op ? js_co_yield_star(rt, v) : js_co_yield(rt, v); }   /* SOMA_183 */
    case N_NEWTARGET: { struct scope *f = fn_scope(sc); return f && f->newtarget ? jobjv(f->newtarget) : jundef(); }
    case N_TAGGED: {
        jv fn, thisv = jundef();
        if (n->a->t != N_MEMBER) fn = eval(rt, n->a, sc); else { rt->sc_flag = 0; jv k; jstr *ks; thisv = eval_member_obj(rt, n->a, sc, &k, &ks); fn = ref_get(rt, n->a, sc, thisv, ks, k); }
        /* SOMA_188: el objeto de cadenas es unico por punto del codigo y esta congelado (GetTemplateObject): lit-html
           cachea sus plantillas por esa identidad; antes cada render creaba otra y se rehacia el DOM (perdiendo el foco) */
        jobj *strs = (jobj *)n->p;
        if (!strs) {
            strs = js_arr_new(rt, 4); for (struct jn *s = n->b->a; s; s = s->next) js_arr_push(rt, strs, s->str ? jstrv(s->str) : jundef());
            jobj *raw = js_arr_new(rt, 4); for (struct jn *s = n->b->a; s; s = s->next) js_arr_push(rt, raw, jstrv(s->p ? (jstr *)s->p : s->str));   /* SOMA_968: sin interpretar las barras (String.raw) */
            raw->frozen = 1; raw->extensible = 0;
            js_def(rt, strs, js_intern_c(rt, "raw"), jobjv(raw), JP_RO | JP_NOCONF);
            strs->frozen = 1; strs->extensible = 0; n->p = strs;
        }
        int cnt = 1; for (struct jn *e = n->b->b; e; e = e->next) cnt++;
        jv *args = (jv *)js_alloc(rt, (uint32_t)cnt * (uint32_t)sizeof(jv)); args[0] = jobjv(strs); int i = 1; for (struct jn *e = n->b->b; e; e = e->next) args[i++] = eval(rt, e, sc);
        return js_call(rt, fn, thisv, args, cnt);
    }
    case N_SPREAD: return eval(rt, n->a, sc);
    case N_SUPER: js_throw_err(rt, E_SYNTAX, "'super' no valido aqui"); return jundef();
    default: js_throw_err(rt, E_SYNTAX, "expresion no soportada (%d)", n->t); return jundef();
    }
}

/* ------------------------------ patrones ------------------------------ */
/* mode: -1 asignacion, 0 var, 1 let, 2 const */
static void bind_target(struct jrt *rt, struct jn *t, jv v, struct scope *sc, int mode)
{
    if (t->t == N_IDENT) { if (mode < 0) assign_ident(rt, t->str, v, sc); else declare(rt, sc, t->str, v, mode); return; }
    if (t->t == N_MEMBER && mode < 0) {
        jv key; jstr *ks; jv o = eval_member_obj(rt, t, sc, &key, &ks); ref_put(rt, t, sc, o, ks, key, v); return;
    }
    bind_pattern(rt, t, v, sc, mode);
}
struct hasta { jobj *a; uint32_t n; };
static int hasta_cb(struct jrt *rt, jv v, void *ud) { struct hasta *h = (struct hasta *)ud; js_arr_push(rt, h->a, v); return h->a->alen < h->n; }
static void bind_pattern(struct jrt *rt, struct jn *pat, jv val, struct scope *sc, int mode)
{
    js_check_stack(rt);
    if (pat->t == N_IDENT || pat->t == N_MEMBER) { bind_target(rt, pat, val, sc, mode); return; }
    if (pat->t == N_ASSIGN) { if (val.t == JT_UNDEF) val = eval(rt, pat->b, sc); bind_pattern(rt, pat->a, val, sc, mode); return; }
    if (pat->t == N_ARRAY) {
        if (IS_NULLISH(val)) js_throw_err(rt, E_TYPE, "%s no es iterable", val.t == JT_NULL ? "null" : "undefined");
        jobj *tmp = val.t == JT_OBJ && val.u.o->cls == JC_ARRAY ? val.u.o : js_arr_new(rt, 4);
        if (tmp != val.u.o || val.t != JT_OBJ) {                                                         /* SOMA_968: solo los que hacen falta (el iterador puede no acabar nunca) */
            uint32_t n = 0; for (struct jn *e = pat->a; e; e = e->next) { if (e->t == N_SPREAD) { n = ~0u; break; } n++; }
            struct hasta h = { tmp, n }; js_iterate(rt, val, hasta_cb, &h);
        }
        uint32_t i = 0;
        for (struct jn *e = pat->a; e; e = e->next, i++) {
            if (e->t == N_HOLE) continue;
            if (e->t == N_SPREAD) { jobj *rest = js_arr_new(rt, 4); for (uint32_t k = i; k < tmp->alen; k++) js_arr_push(rt, rest, tmp->el[k]); bind_target(rt, e->a, jobjv(rest), sc, mode); break; }
            bind_pattern(rt, e, i < tmp->alen ? tmp->el[i] : jundef(), sc, mode);
        }
        return;
    }
    if (pat->t == N_OBJECT) {
        if (IS_NULLISH(val)) js_no_desestr(rt, val);
        jobj *used = 0; for (struct jn *p = pat->a; p; p = p->next) if (p->t == N_SPREAD) used = js_obj_new(rt, 0);
        for (struct jn *p = pat->a; p; p = p->next) {
            if (p->t == N_SPREAD) {
                jobj *rest = js_obj_new(rt, rt->p_object);
                if (val.t == JT_OBJ && (val.u.o->cls == JC_OBJECT || val.u.o->cls == JC_FUNC)) {
                    for (uint32_t i = 0; i < val.u.o->np; i++) { struct jprop pv, *pp = js_ver(val.u.o, (int)i, &pv); if ((pp->flags & JP_ENUM) && js_pos(used, pp->key) < 0) js_def(rt, rest, pp->key, (pp->flags & JP_ACC) ? js_get(rt, val, pp->key) : pp->val, JP_ENUM); }
                } else { jobj *ks = js_own_keys(rt, val, 0); for (uint32_t i = 0; i < ks->alen; i++) { jstr *k = js_intern(rt, js_tokey(rt, ks->el[i])); if (js_pos(used, k) < 0) js_def(rt, rest, k, js_get(rt, val, k), JP_ENUM); } }
                bind_target(rt, p->a, jobjv(rest), sc, mode); continue;
            }
            jstr *key = (p->fl & NF_COMPUTED) ? js_intern(rt, js_tokey(rt, eval(rt, p->a, sc))) : p->a->str; if (used) js_def(rt, used, key, jundef(), 0);
            jv v = js_get(rt, val, key);
            bind_pattern(rt, p->b, v, sc, mode);
        }
        return;
    }
    js_throw_err(rt, E_SYNTAX, "patron de destructuracion invalido");
}

#if defined(WEB_HOST_TEST)
uint32_t g_bc_llamadas, g_bc_arbol, g_bc_funs, g_bc_nofuns; uint64_t g_bc_bytes;
#define BC_CUENTA(x) ((x)++)
#else
#define BC_CUENTA(x) ((void)0)
#endif
/* ------------------------------ closures y llamadas ------------------------------ */
static __attribute__((noinline)) jv make_closure(struct jrt *rt, struct jn *fn, struct scope *sc, jobj *home)
{
    jobj *f = js_obj_cls(rt, (fn->fl & NF_GEN) && rt->p_genfn ? ((fn->fl & NF_ASYNC) ? rt->p_agenfn : rt->p_genfn) : ((fn->fl & NF_ASYNC) && rt->p_asyncfn) ? rt->p_asyncfn : rt->p_function, JC_FUNC);   /* SOMA_531: AsyncFunction */
    if (fn->next) {                                                      /* SOMA_1326: una funcion hecha recorriendo el arbol llevaba detras el resto de el: la suya, suelta */
        struct jfi *fi = (struct jfi *)fn->p; if (!fi->solo) { fi->solo = (struct jn *)js_alloc(rt, sizeof *fn); *fi->solo = *fn; fi->solo->next = 0; } fn = fi->solo;
    }
    f->u.fn.node = fn; f->u.fn.env = sc; if (home) js_fn_x(rt, f, home, 0); scope_capta(sc);   /* SOMA_1028_AMBITOS */
    return jobjv(f);
}
jv js_call(struct jrt *rt, jv fn, jv thisv, jv *args, int argc)
{
    web_fault_point(2);                                            /* SOMA_198: solo pruebas (panic web 2) */
    if (fn.t != JT_OBJ) js_throw_err(rt, E_TYPE, "no es una funcion");
    jobj *f = fn.u.o;
    js_check_stack(rt);
    switch (f->cls) {
    case JC_NATIVE: rt->new_target = 0; rt->cur_native = f; if (f->lee) { jv nada = jundef(); return f->u.nat.f(rt, thisv, argc ? args : &nada, f->lee == 1 ? 0 : argc ? argc : 1, f->magic); } return f->u.nat.f(rt, thisv, args, argc, f->magic);
    case JC_FUNC: { jv r = call_closure(rt, f, thisv, args, argc, 0);
        rt->sc_flag = 0;   /* SOMA_858_CHATGPT: un "?." que se corto dentro de la funcion no corta la expresion de quien la llamo (zod:
                            * en x.loose().extend(y) el params?.parent de clone() dejaba la marca puesta y .extend daba undefined) */
        return r; }
    case JC_PROXY: return js_proxy_call(rt, f, thisv, args, argc);   /* SOMA_188 */
    case JC_BOUND: {
        uint32_t nb = f->alen > 2 ? f->alen - 2 : 0; if (!nb) return js_call(rt, f->el[0], f->el[1], args, argc);
        jv pocos[8], *all = nb + (uint32_t)argc <= 8 ? pocos : (jv *)js_alloc(rt, (nb + (uint32_t)argc + 1) * (uint32_t)sizeof(jv));
        for (uint32_t i = 0; i < nb; i++) all[i] = f->el[2 + i];
        for (int i = 0; i < argc; i++) all[nb + (uint32_t)i] = args[i];
        return js_call(rt, f->el[0], f->el[1], all, (int)nb + argc);
    }
    default: js_throw_err(rt, E_TYPE, "no es una funcion"); return jundef();
    }
}
static void init_fields(struct jrt *rt, jobj *ctor, jv self)
{
    if (!FN_CLASE(ctor) || self.t != JT_OBJ) return;
    struct scope *cs = ctor->u.fn.env;
    for (struct jn *m = FN_CLASE(ctor)->b; m; m = m->next) if ((m->fl & NF_FIELD) && !(m->fl & NF_STATIC)) {
        struct scope *fs = new_scope_fn(rt, cs, 0, 0); fs->is_fn = 1; fs->this_v = self; fs->home = FN_CASA(ctor);
        jstr *key = (m->fl & NF_COMPUTED) ? js_tokey(rt, eval(rt, m->a, cs)) : m->a->str;
        js_def(rt, self.u.o, js_intern(rt, key), m->b ? eval(rt, m->b, fs) : jundef(), CAMPO_FL(m, key));
    }
}
static jv construct_obj(struct jrt *rt, jv fnv, jv *args, int argc, jobj *nt)
{
    jobj *f = fnv.u.o; js_check_stack(rt);
    if (f->cls == JC_PROXY) return js_proxy_construct(rt, f, args, argc, nt);      /* SOMA_1008: class C extends new Proxy(B, {...}) */
    if (f->cls == JC_BOUND) {                                           /* SOMA_856_YOUTUBE_ARRANCA: new con una funcion ligada lleva sus argumentos */
        uint32_t nb = f->alen > 2 ? f->alen - 2 : 0;                     /* (antes se perdian: new (G.bind(null, a, b))() daba G sin a ni b; */
        if (!nb) return construct_obj(rt, f->el[0], args, argc, nt == f ? 0 : nt);   /* el inyector de YouTube crea asi sus servicios) */
        jv *all = (jv *)js_alloc(rt, (nb + (uint32_t)argc + 1) * (uint32_t)sizeof(jv));
        for (uint32_t i = 0; i < nb; i++) all[i] = f->el[2 + i];
        for (int i = 0; i < argc; i++) all[nb + (uint32_t)i] = args[i];
        return construct_obj(rt, f->el[0], all, (int)nb + argc, nt == f ? 0 : nt);
    }
    if (!nt) nt = f;
    if (f == rt->p_function) js_throw_err(rt, E_TYPE, "Function.prototype no es un constructor");
    if (f->cls == JC_NATIVE) { rt->new_target = nt; rt->cur_native = f; jv r = f->u.nat.f(rt, jundef(), args, argc, f->magic); rt->new_target = 0; return r; }
    if (f->cls != JC_FUNC) js_throw_err(rt, E_TYPE, "no es un constructor");
    struct jn *node = f->u.fn.node;
    if (node && (node->fl & (NF_ARROW | NF_METHOD | NF_GETTER | NF_SETTER)) && !(node->fl & NF_CTOR)) js_throw_err(rt, E_TYPE, "%s no es un constructor", node->str ? node->str->d : "la funcion");
    int derived = FN_CLASE(f) ? (FN_CLASE(f)->fl & NF_DERIVED) != 0 : 0;
    if (!node) {   /* constructor por defecto de una clase */
        if (derived) {
            jobj *parent = f->proto; if (!parent || !js_is_callable(jobjv(parent))) js_throw_err(rt, E_TYPE, "La clase padre no es un constructor");
            jv r = construct_obj(rt, jobjv(parent), args, argc, nt); init_fields(rt, f, r); return r;
        }
        jv pr = js_get(rt, jobjv(nt), rt->s_prototype); jobj *o = js_obj_new(rt, pr.t == JT_OBJ ? pr.u.o : rt->p_object); init_fields(rt, f, jobjv(o)); return jobjv(o);
    }
    jv self = jundef();
    if (!derived) { jv pr = js_get(rt, jobjv(nt), rt->s_prototype); self = jobjv(js_obj_new(rt, pr.t == JT_OBJ ? pr.u.o : rt->p_object)); init_fields(rt, f, self); }
    jv r = call_closure(rt, f, self, args, argc, nt); rt->sc_flag = 0;   /* SOMA_858: (como en js_call) */
    return r;
}
jv js_construct(struct jrt *rt, jv fn, jv *args, int argc, jobj *newtarget)
{
    if (!js_is_callable(fn)) js_throw_err(rt, E_TYPE, "no es un constructor");
    if (fn.u.o->cls == JC_PROXY) return js_proxy_construct(rt, fn.u.o, args, argc, newtarget);   /* SOMA_188 */
    return construct_obj(rt, fn, args, argc, newtarget);
}
static int stmts_exec(struct jrt *rt, struct jn *s, struct scope *sc);
static struct bcfn *bc_de(struct jrt *rt, struct jn *fn, struct jfi *fi, jobj *fo); static jv bc_entra(struct jrt *rt, jobj *fo, struct bcfn *f, jv thisv, jv *args, int argc, jobj *nt); static jv bc_cuerpo(struct jrt *rt, jobj *fo, struct bcfn *f, jv thisv, jv *args, int argc);
static jv bc_async(struct jrt *rt, jobj *fo, struct bcfn *f, jv thisv, jv *args, int argc);
jv js_call_body(struct jrt *rt, jobj *fo, jv thisv, jv *args, int argc) { rt->co_body = 1; return call_closure(rt, fo, thisv, args, argc, 0); }   /* SOMA_183 */
static void hoist_funcs(struct jrt *rt, struct jn *s, struct scope *sc)
{
    for (; s; s = s->next) if (s->t == N_FUNCDECL && s->str) { jv f = make_closure(rt, s, sc, 0); struct jvar *suya = 0; for (uint32_t i = 0; i < sc->n && !suya; i++) if (sc->vars[i].name == s->str) suya = &sc->vars[i];
        if (suya) { suya->v = f; continue; }                              /* SOMA_1136: la de un bloque es del bloque; en el nivel de fuera iba a parar a window y dentro del bloque no se veia (modo estricto) */
        if (sc->parent || sc->is_fn) { struct scope *t = sc; declare(rt, t, s->str, f, 0); } else js_put(rt, jobjv(rt->global), s->str, f); }
}
static int sloppy_this(void)   /* soma.jssloppy=off */
{
#if defined(WEB_HOST_TEST)
    extern char *getenv(const char *); extern char *strstr(const char *, const char *); /* SOMA_299_CI */ static int v = -1; if (v < 0) { const char *o = getenv("SOMA_OFF"); v = !(o && strstr(o, "jssloppy")); } return v;
#elif defined(__x86_64__)
    extern int bootinfo_disabled(const char *name);
    static int v = -1; if (v < 0) v = bootinfo_disabled("jssloppy") ? 0 : 1;
    return v;
#else
    return 1;
#endif
}
/* this fuera del modo estricto: nada es el objeto global; un numero, un texto o un booleano (SOMA_1314), su objeto. A las funciones del navegador les llega tal cual */
static __attribute__((noinline)) jv this_suelto(struct jrt *rt, jv t, const struct jfi *fi)
{
    if (t.t <= JT_NULL) return sloppy_this() ? jobjv(rt->global) : t;
    return t.t == JT_OBJ || fi->casa ? t : jobjv(js_toobj(rt, t));
}
/* SOMA_1038: una funcion corriente (ni generador, ni async, sin arguments, sin eval, sin valores por defecto ni desestructurar): una llamada son la mitad de cuentas */
static int es_facil(struct jrt *rt, const struct jn *fn, const struct jfi *fi)
{
    int arrow = (fn->fl & NF_ARROW) != 0; if ((fn->fl & (NF_GEN | NF_ASYNC)) || fi->dinamico || (fi->uses_args && !arrow && !args_luego(rt, fi)) || fi->nvn > fi->ncap + fi->nparams + 3) return 0;
    if (!arrow && fn->t == N_FUNC && fn->str && !(fn->fl & (NF_METHOD | NF_GETTER | NF_SETTER))) return 0;    /* se ve a si misma por su nombre */
    int i = 0; for (const struct jn *p = fn->a; p; p = p->next, i++) if (p->t != N_IDENT || i >= fi->nvn || fi->vn[i] != p->str) return 0;
    return 1;
}
static __attribute__((noinline)) jv call_facil(struct jrt *rt, jobj *fo, struct jn *fn, struct jfi *fi, jv thisv, jv *args, int argc)
{
    if ((char *)__builtin_frame_address(0) < rt->stack_lo || (rt->depth > 400 && rt->depth > (web_big_mem() ? 10000 : 400))) js_throw_err(rt, E_RANGE, "Maximum call stack size exceeded");
    BC_CUENTA(g_bc_arbol);
    if (fi->pz) js_analiza(rt, fn);
    fi->uso = rt->epoca; const struct jlx *lx = fi->lx; struct jn *cuerpo = fn->b; const int nv = fi->nvn;      /* SOMA_1123: si una recogida suelta el analisis de una funcion a medio llamar, la llamada sigue con el suyo */
    char *tope = rt->stop; struct scope *sc = scope_nuevo(rt, fo->u.fn.env, fi->ncap + fi->nparams + 3, !fi->has_closure, !(fn->fl & NF_ARROW));
    if (fn->fl & NF_ARROW) sc->arrow = 1;
    else {
        if (thisv.t != JT_OBJ && !fi->strict) thisv = this_suelto(rt, thisv, fi);
        sc->is_fn = 1; sc->this_v = thisv; sc->callee = fo; sc->argv = args; sc->argc = argc; sc->home = FN_CASA(fo); if (fi->uses_args) sc->con_args = 2;
    }
    int d = rt->depth++; if (d >= 0 && d < JS_TRAZA) { rt->fstk[d] = fi->name; rt->fline[d] = rt->cur_line; rt->fsrc[d] = fi->casa ? 0 : fi->src; }
    struct jvar *q = sc->vars; jstr *const *vn = fi->vn; int i = 0; jv r = jundef();
    for (struct jn *p = fn->a; p; p = p->next, i++) { q[i].name = vn[i]; q[i].v = i < argc ? args[i] : jundef(); q[i].kind = q[i].solo = 0; }
    for (; i < nv; i++) { q[i].name = vn[i]; q[i].v = jundef(); q[i].kind = q[i].solo = 0; }
    sc->n = (uint32_t)nv; if (nv > 24) scope_index(rt, sc);
    if (fn->fl & NF_EXPRBODY) r = eval(rt, cuerpo, sc);
    else {
        if (lx && lx->nv) lx_mete(rt, sc, lx);
        if (!lx || lx->fn) hoist_funcs(rt, cuerpo, sc);
        for (struct jn *s = cuerpo; s; s = s->next) { int c = exec(rt, s, sc); if (c == C_RETURN) { r = rt->retval; rt->retval = jundef(); } if (c != C_NORMAL) break; }
    }
    rt->depth = d; rt->stop = tope; scope_suelta(rt, sc); return r;
}
static jv call_closure(struct jrt *rt, jobj *fo, jv thisv, jv *args, int argc, jobj *newtarget)
{
    struct jn *fn = fo->u.fn.node;
    if (!fn) { if (newtarget) return construct_obj(rt, jobjv(fo), args, argc, newtarget); js_throw_err(rt, E_TYPE, "El constructor de clase %s no puede llamarse sin 'new'", FN_CLASE(fo) && FN_CLASE(fo)->str ? FN_CLASE(fo)->str->d : ""); }
    struct jfi *fi = (struct jfi *)fn->p; if (fi->pz) js_analiza(rt, fn);   /* SOMA_973 */
    if (!fi->bc) bc_de(rt, fn, fi, fo);                                 /* SOMA_1314_INSTRUCCIONES */
    if ((uintptr_t)fi->bc > 1) {
        return bc_entra(rt, fo, fi->bc, thisv, args, argc, newtarget);
    }
    if (fi->bcc) {
        struct bcfn *b = fi->bcc;
        const int dentro = rt->co_body; rt->co_body = 0; if (dentro) return bc_cuerpo(rt, fo, b, thisv, args, argc);
        if (fn->fl & NF_GEN) return js_co_available() ? js_gen_create(rt, fo, thisv, args, argc) : bc_cuerpo(rt, fo, b, thisv, args, argc);      /* sin corrutinas, el primer yield da error */
        jv pr; if (!fi->has_await || !js_co_available()) return bc_async(rt, fo, b, thisv, args, argc);
        if (js_async_try(rt, fo, thisv, args, argc, &pr)) return pr;
        rt->co_sync++; pr = bc_async(rt, fo, b, thisv, args, argc); rt->co_sync--; return pr;
    }
    fi->uso = rt->epoca; const struct jlx *lx = fi->lx; struct jn *cuerpo = fn->b; const int nvn = fi->nvn;      /* SOMA_1123 */
    if (!fi->facil) fi->facil = es_facil(rt, fn, fi) ? 1 : 2;
    if (fi->facil == 1 && !newtarget && !rt->co_body) {
        if (!fi->uses_args || (fn->fl & NF_ARROW)) return call_facil(rt, fo, fn, fi, thisv, args, argc);
        char *tope = rt->stop; uint32_t q = (uint32_t)argc * (uint32_t)sizeof(jv);           /* SOMA_1131: arguments se mirara despues, y args puede ser la lista de f.apply(o, lista), que la funcion puede cambiar */
        jv *mios = rt->stop + q <= rt->send ? (jv *)rt->stop : (jv *)js_alloc(rt, q); if ((char *)mios == rt->stop) rt->stop += q;
        if (q) memcpy(mios, args, q);
        jv r = call_facil(rt, fo, fn, fi, thisv, mios, argc); rt->stop = tope; return r;
    }
    BC_CUENTA(g_bc_arbol); int sync_async = 0; int in_body = rt->co_body; rt->co_body = 0;   /* SOMA_183: cuerpo de una corrutina: se ejecuta como funcion normal */
    if (!fi->strict && !newtarget && !(fn->fl & NF_ARROW) && thisv.t != JT_OBJ) thisv = this_suelto(rt, thisv, fi);   /* SOMA 188B: en codigo no estricto, this sin receptor es el objeto global (ES 10.2.1.2 OrdinaryCallBindThis) */
    if (!in_body && js_co_available()) {
        if (fn->fl & NF_GEN) return js_gen_create(rt, fo, thisv, args, argc);
        if ((fn->fl & NF_ASYNC) && fi->has_await) { jv pr; if (js_async_try(rt, fo, thisv, args, argc, &pr)) return pr; sync_async = 1; rt->co_sync++; }
    }
    if (rt->depth > (web_big_mem() ? 10000 : 400)) js_throw_err(rt, E_RANGE, "Maximum call stack size exceeded");   /* SOMA_1032: lo que manda es la pila nativa (js_check_stack): esto solo es un tope; en Chrome son unas 10.000 */
    int arrow = (fn->fl & NF_ARROW) != 0; int is_async = (fn->fl & NF_ASYNC) != 0 && !in_body;
    int on_stack = !fi->has_closure && !is_async;
    char *save_top = rt->stop;
    struct scope *sc = scope_nuevo(rt, fo->u.fn.env, fi->ncap + fi->nparams + 3, on_stack, !arrow);
    sc->is_fn = 1; sc->arrow = (uint8_t)arrow; if (fi->dinamico) sc->has_with = 1;   /* SOMA_974 */
    if (arrow) sc->is_fn = 0; /* las flechas heredan this/arguments del ambito exterior */
    if (!arrow) { sc->this_v = thisv; sc->callee = fo; sc->argv = args; sc->argc = argc; sc->newtarget = newtarget; sc->home = FN_CASA(fo); }
    jobj *promise = 0;
    if (is_async) promise = js_promise_new(rt);
    if (rt->depth >= 0 && rt->depth < JS_TRAZA) { rt->fstk[rt->depth] = fi->name; rt->fline[rt->depth] = rt->cur_line; rt->fsrc[rt->depth] = fi->casa ? 0 : fi->src; }   /* SOMA_188 */
    rt->depth++;
    struct jtry tb; int caught = 0; jv result = jundef();
    if (is_async) {                                                    /* SOMA_1007: quien recoja el fallo deja la profundidad y la pila como estaban: solo hace falta aqui si hay que convertirlo en una promesa */
        tb.up = rt->try_top; tb.depth = rt->depth; tb.sstop = rt->stop; JTRY_BC(rt, tb); rt->try_top = &tb;
        if (__builtin_setjmp(tb.jb)) { caught = 1; rt->depth = tb.depth; rt->stop = tb.sstop; }
    } else { tb.up = 0; }
    if (!caught) {
        /* SOMA_188: una expresion de funcion con nombre ve su propio nombre (parametros y var del mismo nombre lo tapan) */
        if (!arrow && fn->t == N_FUNC && fn->str && !(fn->fl & (NF_METHOD | NF_GETTER | NF_SETTER))) scope_add(rt, sc, fn->str, jobjv(fo), 0);
        /* variables hoisted (vn) incluyen los parametros */
        int i = 0; struct jn *pr = fn->a;
        if (sc->n == 0 && !sc->hidx && (uint32_t)nvn <= sc->cap) {      /* SOMA_533_JS: ambito nuevo y vn sin repetidos (add_var): de una vez */
            struct jvar *q = sc->vars; jstr *const *vn = fi->vn; const int nv = nvn;
            for (; pr && pr->t == N_IDENT && i < nv && vn[i] == pr->str; pr = pr->next, i++) { q[i].name = vn[i]; q[i].v = i < argc ? args[i] : jundef(); q[i].kind = q[i].solo = 0; }   /* SOMA_1038: los parametros, ya con su valor */
            for (int k = i; k < nv; k++) { q[k].name = vn[k]; q[k].v = jundef(); q[k].kind = q[k].solo = 0; }
            sc->n = (uint32_t)nv;
            if (sc->n > 24) scope_index(rt, sc);
        } else for (int i = 0; i < nvn; i++) scope_add(rt, sc, fi->vn[i], jundef(), 0);
        int suyo = 0; if (fi->uses_args) for (int k = 0; k < fi->nparams && k < nvn; k++) suyo |= fi->vn[k] == rt->s_arguments;      /* function (arguments) */
        if (fi->uses_args && !arrow && !suyo) {
jobj *a = args_crea(rt, args, argc, fo, fi->strict);
            scope_add(rt, sc, rt->s_arguments, jobjv(a), 0);
        }
        for (struct jn *p = pr; p; p = p->next, i++) {
            if (p->t == N_IDENT) { if ((uint32_t)i < sc->n && sc->vars[i].name == p->str) sc->vars[i].v = i < argc ? args[i] : jundef(); else scope_add(rt, sc, p->str, i < argc ? args[i] : jundef(), 0); }   /* SOMA_533_JS: el parametro i suele ser vn[i] */
            else if (p->t == N_SPREAD) { jobj *rest = js_arr_new(rt, 4); for (int k = i; k < argc; k++) js_arr_push(rt, rest, args[k]); bind_pattern(rt, p->a, jobjv(rest), sc, 0); }
            else bind_pattern(rt, p, i < argc ? args[i] : jundef(), sc, 0);
        }
        if (fn->fl & NF_EXPRBODY) result = eval(rt, cuerpo, sc);
        else {
            lx_mete(rt, sc, lx); if (!lx || lx->fn) hoist_funcs(rt, cuerpo, sc);
            int c = stmts_exec(rt, cuerpo, sc);
            if (c == C_RETURN) { result = rt->retval; rt->retval = jundef(); }
        }
    }
    if (is_async) { if (!caught) rt->try_top = tb.up; }
    rt->depth--; if (sync_async) rt->co_sync--;
    if (on_stack) rt->stop = save_top;
    if (is_async) {
        if (caught) js_promise_reject(rt, promise, tb.exc); else js_promise_resolve(rt, promise, result);
        return jobjv(promise);
    }
    if (newtarget && result.t != JT_OBJ) {
        if (fn->fl & NF_DERIVED || (FN_CLASE(fo) && (FN_CLASE(fo)->fl & NF_DERIVED))) {
            if (sc->is_fn && sc->this_v.t == JT_UNDEF) js_throw_err(rt, E_REFERENCE, "El constructor derivado debe llamar a super()");
            result = sc->this_v;
        } else result = thisv;
    }
    scope_suelta(rt, sc);                                              /* SOMA_1028_AMBITOS: si ninguna funcion se lo ha quedado, ya esta libre */
    return result;
}

/* ------------------------------ clases ------------------------------ */
static jv eval_class(struct jrt *rt, struct jn *n, struct scope *sc)
{
    jobj *parent = 0;
    if (n->a) {
        jv pv = eval(rt, n->a, sc);
        if (pv.t == JT_NULL) parent = 0; else if (!js_is_callable(pv)) js_throw_err(rt, E_TYPE, "La clase padre no es un constructor"); else parent = pv.u.o;
    }
    jobj *protoparent = rt->p_object;
    if (parent) { jv pp = js_get(rt, jobjv(parent), rt->s_prototype); protoparent = pp.t == JT_OBJ ? pp.u.o : 0; }
    jobj *proto = js_obj_new(rt, protoparent);
    struct scope *cs = new_scope(rt, sc, 2, 0);
    struct jn *ctor_node = 0; for (struct jn *m = n->b; m; m = m->next) if (m->fl & NF_CTOR) ctor_node = m->b;
    jobj *ctor = js_obj_cls(rt, parent ? parent : rt->p_function, JC_FUNC); ctor->u.fn.node = ctor_node; ctor->u.fn.env = cs; scope_capta(cs); js_fn_x(rt, ctor, proto, n);
    if (ctor_node) { ctor_node->str = n->str; ctor_node->fl |= NF_CTOR; }
    ctor->flag = 1;
    js_def(rt, ctor, rt->s_prototype, jobjv(proto), JP_NOCONF | JP_RO);
    js_def(rt, proto, rt->s_constructor, jobjv(ctor), 0);
    if (n->str) { js_def(rt, ctor, rt->s_name, jstrv(n->str), JP_RO); scope_add(rt, cs, n->str, jobjv(ctor), 2); }
    else { int hay = 0; for (struct jn *m = n->b; m; m = m->next) if ((m->fl & NF_STATIC) && m->a && m->a->str == rt->s_name) hay = 1; if (!hay) js_def(rt, ctor, rt->s_name, jstrv(n->p && ((struct jfi *)n->p)->name ? ((struct jfi *)n->p)->name : rt->s_empty), JP_RO); }
    /* SOMA_188: como manda ES2022: primero todos los metodos/accesores; despues campos estaticos y bloques static {} en orden */
    for (struct jn *m = n->b; m; m = m->next) {
        if (m->fl & (NF_CTOR | NF_FIELD)) continue;
        int st = (m->fl & NF_STATIC) != 0; jobj *target = st ? ctor : proto;
        jstr *key = (m->fl & NF_COMPUTED) ? js_intern(rt, js_tokey(rt, eval(rt, m->a, cs))) : m->a->str;
        jv f = make_closure(rt, m->b, cs, target);
        if (m->fl & (NF_GETTER | NF_SETTER)) js_def_acc(rt, target, key, (m->fl & NF_GETTER) ? f : jundef(), (m->fl & NF_SETTER) ? f : jundef(), 0);
        else js_def(rt, target, key, f, 0);
    }
    for (struct jn *m = n->b; m; m = m->next) {
        if (!(m->fl & NF_FIELD) || !(m->fl & NF_STATIC)) continue;
        if (!m->a) { jv f = make_closure(rt, m->b, cs, ctor); js_call(rt, f, jobjv(ctor), 0, 0); continue; }   /* static { ... } */
        struct scope *fs = new_scope_fn(rt, cs, 0, 0); fs->is_fn = 1; fs->this_v = jobjv(ctor); fs->home = ctor;
        jstr *key = (m->fl & NF_COMPUTED) ? js_tokey(rt, eval(rt, m->a, cs)) : m->a->str;
        js_def(rt, ctor, js_intern(rt, key), m->b ? eval(rt, m->b, fs) : jundef(), CAMPO_FL(m, key));
    }
    return jobjv(ctor);
}

/* ------------------------------ sentencias ------------------------------ */
static __attribute__((noinline)) int exec_block(struct jrt *rt, struct jn *b, struct scope *sc)
{
    const struct jlx *lx = (const struct jlx *)b->p;
    if (b->ival > 0) {
        char *save_top = rt->stop;
        struct scope *bs = blq_scope(rt, sc, lx, b->ival, b->fl & NB_PILA);   /* SOMA_974: en la pila si nadie puede quedarselo */
        if (lx->fn) hoist_funcs(rt, b->a, bs);
        int c = stmts_exec(rt, b->a, bs);
        rt->stop = save_top; scope_suelta(rt, bs); return c;   /* SOMA_1028_AMBITOS */
    }
    if (lx->fn) hoist_funcs(rt, b->a, sc);
    return stmts_exec(rt, b->a, sc);
}
static int stmts_exec(struct jrt *rt, struct jn *s, struct scope *sc)
{
    for (; s; s = s->next) { int c = exec(rt, s, sc); if (c != C_NORMAL) return c; }
    return C_NORMAL;
}
struct forin_ctx { jobj *keys; };
static void collect_keys(struct jrt *rt, jv v, jobj *out, int own_only)
{
    if (v.t == JT_STR) { uint32_t n16 = js_u16len(v.u.s); for (uint32_t i = 0; i < n16; i++) { char t[16]; int l = wu_itoa(i, t); js_arr_push(rt, out, jstrv(js_str_new(rt, t, (uint32_t)l))); } return; }
    if (v.t != JT_OBJ) return;
    int saltos = 0;
    for (jobj *o = v.u.o, *sig; o; o = sig) {
        sig = o->proto;
        if (o->cls == JC_PROXY) {                                         /* SOMA_1021_PROXY: for-in sobre un Proxy (las props de Vue): sus claves enumerables, con sus trampas, y sigue por su prototipo */
            uint32_t antes = out->alen; jobj *ks = js_proxy_own_keys(rt, o, 0);
            for (uint32_t i = 0; ks && i < ks->alen; i++) {
                jstr *q = ks->el[i].u.s; int dup = 0;
                for (uint32_t k = 0; k < antes && !dup; k++) { jstr *z = out->el[k].u.s; dup = z == q || (z->len == q->len && !memcmp(z->d, q->d, q->len)); }
                if (!dup) js_arr_push(rt, out, ks->el[i]);
            }
            if (own_only) break;
            if (++saltos > 1000) break;                                   /* getPrototypeOf puede devolver siempre el mismo */
            sig = js_proxy_proto(rt, o); continue;
        }
        LISTA_AL_DIA(rt, o); if (o->cls == JC_ARRAY || o->cls == JC_ARGS) for (uint32_t i = 0; i < o->alen; i++) { if (IS_HOLE(o->el[i])) continue; char t[16]; int l = wu_itoa(i, t); js_arr_push(rt, out, jstrv(js_str_new(rt, t, (uint32_t)l))); }
        if (o->cls == JC_TYPED) for (uint32_t i = 0; i < js_ta_length(o); i++) { char t[16]; int l = wu_itoa(i, t); js_arr_push(rt, out, jstrv(js_str_new(rt, t, (uint32_t)l))); }   /* SOMA_186 */
        if (o == v.u.o && js_claves_mete(rt, o, out)) { if (own_only) break; continue; }      /* SOMA_1313 */
        if (o != v.u.o) { uint32_t i = 0; while (i < o->np && !(o->fo->t->fl[i] & JP_ENUM)) i++; if (i == o->np) { if (own_only) break; continue; } }      /* un prototipo sin nada que se vea, que son casi todos */
        uint32_t desde = out->alen;
        for (uint32_t i = 0; i < o->np; i++) {
            struct jprop pv, *p = js_ver(o, (int)i, &pv); if (!(p->flags & JP_ENUM) || (p->key->d[0] == '\377' && p->key->d[1] == '\376')) continue;
            int dup = 0; if (o != v.u.o) for (uint32_t k = 0; k < out->alen; k++) if (out->el[k].u.s == p->key) { dup = 1; break; }
            if (!dup) js_arr_push(rt, out, jstrv(p->key));
        }
        if (out->alen > desde + 1) js_ordena_indices(out, desde);
        if (own_only) break;
    }
}
static int exec_loop_body(struct jrt *rt, struct jn *body, struct scope *sc, jstr *mylabel, int *brk)
{
    int c = exec(rt, body, sc); *brk = 0;
    if (c == C_BREAK) { if (!rt->brk_label || rt->brk_label == mylabel) { rt->brk_label = 0; *brk = 1; return C_NORMAL; } *brk = 1; return C_BREAK; }
    if (c == C_CONTINUE) { if (!rt->brk_label || rt->brk_label == mylabel) { rt->brk_label = 0; return C_NORMAL; } *brk = 1; return C_CONTINUE; }
    if (c == C_RETURN) { *brk = 1; return C_RETURN; }
    return C_NORMAL;
}
struct forof_ctx { struct jrt *rt; struct jn *n; struct scope *sc; jstr *label; int code; };
static int forof_item(struct jrt *rt, jv item, void *ud)
{
    struct forof_ctx *f = (struct forof_ctx *)ud; struct jn *n = f->n;
    char *tope = rt->stop; struct scope *is = new_scope(rt, f->sc, n->ival + 1, n->fl & NB_PILA);
    struct jn *decl = n->a;
    if (decl->t == N_VAR) bind_pattern(rt, decl->a->a, item, is, decl->op); else bind_pattern(rt, decl, item, is, -1);
    int brk; int c = exec_loop_body(rt, n->c, is, f->label, &brk); rt->stop = tope; scope_suelta(rt, is);   /* SOMA_1028_AMBITOS */
    if (brk) { f->code = c; return 0; }
    return 1;
}
/* SOMA_183: for await (x of iterable): iterador asincrono si lo hay; si no, el sincrono esperando cada valor */
static int forof_await_item(struct jrt *rt, jv item, void *ud) { return forof_item(rt, js_await(rt, item), ud); }
static int forawait(struct jrt *rt, jv it, struct forof_ctx *f)
{
    jv m = it.t == JT_OBJ ? js_get(rt, it, js_intern_c(rt, "\377\376asyncIterator")) : jundef();
    if (!js_is_callable(m)) { js_iterate(rt, it, forof_await_item, f); return f->code; }
    jv iter = js_call(rt, m, it, 0, 0); jv nx = js_get(rt, iter, rt->s_next);
    for (;;) {
        JS_STEP(rt);
        jv r = js_await(rt, js_call(rt, nx, iter, 0, 0));
        if (r.t != JT_OBJ) js_throw_err(rt, E_TYPE, "el resultado del iterador no es un objeto");
        if (js_truthy(js_get(rt, r, rt->s_done))) break;
        if (!forof_item(rt, js_get(rt, r, rt->s_value), f)) {
            jv rf = js_get(rt, iter, js_intern_c(rt, "return")); if (js_is_callable(rf)) js_await(rt, js_call(rt, rf, iter, 0, 0));
            break;
        }
    }
    return f->code;
}
/* SOMA_524_CADENAS: "s += x;" y "s = s + x;" (como sentencia) con s una variable local que vale una cadena. Concatenar copia las dos
 * cadenas; en un bucle que va alargando s eso es cuadratico (50 000 vueltas de un caracter: 5,5 s; Chrome, 3 ms). Si la cadena de
 * s solo la tiene s (la creo este mismo camino y nadie la ha leido desde entonces: cualquier lectura de la variable la marca) y le
 * queda sitio, se escribe detras y no se copia nada; si no, se hace una nueva con el doble de sitio. Lo que no encaja en el caso
 * (s global, with, una constante, s no es cadena) vuelve al camino de siempre. */
static int cat_rapido(struct jrt *rt, struct jn *e, struct scope *sc)
{
    if (e->t != N_ASSIGN || e->a->t != N_IDENT || (sc && sc->has_with)) return 0;
    struct jn *rhs;
    if (e->op == B_ADD) rhs = e->b;
    else if (e->op == 0 && e->b->t == N_BINARY && e->b->op == B_ADD && e->b->a->t == N_IDENT && e->b->a->str == e->a->str) rhs = e->b->b;
    else return 0;
    jstr *name = e->a->str;
    struct jvar *v = ident_local(rt, e->a, sc);
    if (!v || v->kind == 2 || v->v.t != JT_STR) return 0;
    jstr *old = v->v.u.s;
    jv r = eval(rt, rhs, sc);
    jstr *add = r.t == JT_STR ? r.u.s : js_tostr(rt, r);
    jstr *res;
    uint32_t need = old->len + add->len;
    if (!add->len) res = old;
    else if (add->len >= 3 && (uint8_t)add->d[0] == 0xED) res = js_str_concat(rt, old, add);   /* SOMA_185: posible pareja suplente partida */
    else if (old->solo && !old->interned && old->cap >= need && old->len >= 3 && (uint8_t)old->d[old->len - 3] != 0xED) {
        memcpy(old->d + old->len, add->d, add->len); old->len = need; old->d[need] = 0; old->hash = 0; old->u16 = 0; res = old;
    } else if (need >= 64 && need <= (32u << 20)) {
        uint32_t cap = need * 2; if (cap < 256) cap = 256;
        res = str_alloc_cap(rt, need, cap);
        memcpy(res->d, old->d, old->len); memcpy(res->d + old->len, add->d, add->len); res->d[need] = 0; res->solo = 1;
    } else res = js_str_concat(rt, old, add);
    v = ident_local(rt, e->a, sc);                                 /* el lado derecho pudo declarar nombres (mover la tabla) */
    if (v && v->kind != 2) { v->v = jstrv(res); v->solo = res->solo; } else { res->solo = 0; assign_ident(rt, name, jstrv(res), sc); }
    return 1;
}
/* var, let o const de un solo nombre: a su sitio, sin buscarlo (el nodo lo recuerda, como al leer) */
static inline void pon_var(struct jrt *rt, struct jn *t, jv v, struct scope *sc, int op)
{
    if (t->t == N_IDENT && !sc->has_with) {
        struct jvar *x = ident_local(rt, t, sc); const struct scope *g = rt->gscope;
        if (x && (op ? x >= sc->vars && x < sc->vars + sc->n : !(x >= g->vars && x < g->vars + g->n))) { x->v = v; if (op) x->kind = (uint8_t)op; return; }
    }
    bind_pattern(rt, t, v, sc, op);
}
APARTE int ex_expr(struct jrt *rt, struct jn *n, struct scope *sc)
{
    rt->cur_line = n->line;
#ifdef WJS_DEBUG_COL
    rt->cur_col = n->col;
#endif
    if (n->a->t != N_ASSIGN || !cat_rapido(rt, n->a, sc)) eval(rt, n->a, sc);
    return C_NORMAL;
}
APARTE int ex_var(struct jrt *rt, struct jn *n, struct scope *sc)
{
    for (struct jn *d = n->a; d; d = d->next) {
        if (!d->b) { if (n->op != 0) pon_var(rt, d->a, jundef(), sc, n->op); continue; }
        jv v = eval(rt, d->b, sc);
        pon_var(rt, d->a, v, sc, n->op);
    }
    return C_NORMAL;
}
APARTE int ex_if(struct jrt *rt, struct jn *n, struct scope *sc) { if (cond(rt, n->a, sc)) return exec(rt, n->b, sc); return n->c ? exec(rt, n->c, sc) : C_NORMAL; }
APARTE int ex_return(struct jrt *rt, struct jn *n, struct scope *sc) { rt->retval = n->a ? EVAL_HOJA(rt, n->a, sc) : jundef(); return C_RETURN; }
static int exec_resto(struct jrt *rt, struct jn *n, struct scope *sc);
APARTE int ex_corta(struct jrt *rt, struct jn *n, struct scope *sc) { (void)sc; rt->brk_label = n->str; return n->t == N_BREAK ? C_BREAK : C_CONTINUE; }
static int (*const EX[N_CUANTOS])(struct jrt *, struct jn *, struct scope *) = {      /* SOMA_1038: como EV */
    [0 ... N_NEWTARGET] = exec_resto, [N_FOR ... N_DO] = exec_resto, [N_THROW ... N_CUANTOS - 1] = exec_resto,
    [N_EXPR] = ex_expr, [N_VAR] = ex_var, [N_IF] = ex_if, [N_RETURN] = ex_return, [N_BLOCK] = exec_block, [N_BREAK] = ex_corta, [N_CONTINUE] = ex_corta };
APARTE int ex_paso(struct jrt *rt, struct jn *n, struct scope *sc) { js_step(rt); return EX[n->t](rt, n, sc); }
static inline int exec(struct jrt *rt, struct jn *n, struct scope *sc)
{
    if (__builtin_expect(++rt->steps > rt->step_limit, 0)) return ex_paso(rt, n, sc);
    return EX[n->t](rt, n, sc);
}
/* SOMA_1313: sigue el objeto teniendo k? Sin cambios desde que se empezo (la misma forma, los mismos valores), no hay que mirar nada */
static inline int forin_queda(struct jrt *rt, jobj *o, const struct jforma *fo, uint32_t np, jstr *k)
{
    if (o->cls == JC_OBJECT && o->fo == fo && o->np == np && (!fo || !fo->propia)) return 1;
    return o->cls == JC_PROXY || js_has(rt, o, k);
}
APARTE int exec_resto(struct jrt *rt, struct jn *n, struct scope *sc)
{
    switch (n->t) {
    case N_THROW: js_throw(rt, eval(rt, n->a, sc)); return C_NORMAL;
    case N_EMPTY: return C_NORMAL;
    case N_FUNCDECL:
        /* SOMA_968: fuera del modo estricto, una funcion declarada dentro de un bloque tambien se ve en la funcion que lo contiene */
        if ((n->fl & NF_SHORT) && n->str && sc) {
            struct jvar *v = scope_find(sc, n->str); if (!v) return C_NORMAL;
            if (IS_UNDEF(v->v)) v->v = make_closure(rt, n, sc, 0);     /* if (x) function f() {} */
            struct scope *f = sc->parent; while (f && !f->is_fn && f->parent) { if (scope_find(f, n->str)) break; f = f->parent; }
            struct jvar *w = f && !sc->is_fn ? scope_find(f, n->str) : 0;
            if (w && w->kind == 0) w->v = v->v; else if (!sc->is_fn && f == rt->gscope && !w) js_put(rt, jobjv(rt->global), n->str, v->v);
        }
        return C_NORMAL;
    case N_CLASSDECL: { jv c = eval_class(rt, n, sc); if (n->str) declare(rt, sc, n->str, c, 1); return C_NORMAL; }
    case N_LABEL: {
        struct jn *b = n->a;
        if (b->t == N_FOR || b->t == N_WHILE || b->t == N_DO || b->t == N_FOROF || b->t == N_FORIN) { b->str = n->str; return exec(rt, b, sc); }
        int c = exec(rt, b, sc); if (c == C_BREAK && rt->brk_label == n->str) { rt->brk_label = 0; return C_NORMAL; } return c;
    }
    case N_WITH: {   /* SOMA_188 */
        jv o = eval(rt, n->a, sc);
        if (o.t == JT_UNDEF || o.t == JT_NULL) js_throw_err(rt, E_TYPE, "with sobre %s", o.t == JT_NULL ? "null" : "undefined");
        if (o.t != JT_OBJ) { jobj *bx = js_obj_new(rt, proto_of_prim(rt, o).u.o); o = jobjv(bx); }   /* primitivo: sus metodos via prototipo */
        struct scope *ws = new_scope_fn(rt, sc, 0, 0); ws->with_obj = o.u.o; ws->has_with = 1;
        return exec(rt, n->b, ws);
    }
    case N_WHILE: {
        for (;;) {
            if (!cond(rt, n->a, sc)) break;
            int brk; int c = exec_loop_body(rt, n->b, sc, n->str, &brk); if (brk) { if (c == C_NORMAL) break; return c; }
        }
        return C_NORMAL;
    }
    case N_DO: {
        for (;;) {
            int brk; int c = exec_loop_body(rt, n->b, sc, n->str, &brk); if (brk) { if (c == C_NORMAL) break; return c; }
            if (!cond(rt, n->a, sc)) break;
        }
        return C_NORMAL;
    }
    case N_FOR: {
        struct scope *ls = sc; int fresh = 0; struct jn *init = n->a; char *tope = rt->stop;
        if (init && init->t == N_VAR && init->op != 0) { ls = new_scope(rt, sc, n->ival + 1, n->fl & NB_PILA); fresh = !(n->fl & NB_PILA); }   /* SOMA_974: sin funciones dentro, no hace falta una copia por vuelta */
        if (init) { if (init->t == N_VAR) exec(rt, init, ls); else eval(rt, init, ls); }
        for (;;) {
            if (n->b && !cond(rt, n->b, ls)) break;
            int brk; int c = exec_loop_body(rt, n->d, ls, n->str, &brk); if (brk) { if (c == C_NORMAL) break; rt->stop = tope; if (ls != sc) scope_suelta(rt, ls); return c; }
            if (fresh && n->ival > 0) {   /* copia por iteracion para que los cierres capturen su propia variable */
                struct scope *nx = new_scope(rt, sc, n->ival + 1, 0);
                for (uint32_t i = 0; i < ls->n; i++) { if (ls->vars[i].v.t == JT_STR) ls->vars[i].v.u.s->solo = 0; scope_add(rt, nx, ls->vars[i].name, ls->vars[i].v, ls->vars[i].kind); }   /* SOMA_524: dos copias */
                scope_suelta(rt, ls); ls = nx;                             /* SOMA_1028_AMBITOS: la copia de la vuelta anterior, si nadie se la quedo */
            }
            if (n->c) eval(rt, n->c, ls);
        }
        rt->stop = tope; if (ls != sc) scope_suelta(rt, ls); return C_NORMAL;
    }
    case N_FORIN: {
        jv obj = eval(rt, n->b, sc); if (IS_NULLISH(obj)) return C_NORMAL;
        jobj *keys = js_arr_new(rt, 8); collect_keys(rt, obj, keys, 0); const struct jforma *fo = obj.t == JT_OBJ ? obj.u.o->fo : 0; const uint32_t np0 = obj.t == JT_OBJ ? obj.u.o->np : 0;
        for (uint32_t i = 0; i < keys->alen; i++) {
            if (obj.t == JT_OBJ && !forin_queda(rt, obj.u.o, fo, np0, keys->el[i].u.s)) continue;      /* SOMA_1313: lo que se ha borrado antes de que le toque no sale */
            char *tope = rt->stop; struct scope *is = new_scope(rt, sc, n->ival + 1, n->fl & NB_PILA); struct jn *decl = n->a;
            if (decl->t == N_VAR) { if (decl->op) bind_pattern(rt, decl->a->a, keys->el[i], is, decl->op); else pon_var(rt, decl->a->a, keys->el[i], sc, 0); } else if (decl->t == N_IDENT) ident_set(rt, decl, keys->el[i], sc); else bind_pattern(rt, decl, keys->el[i], is, -1);
            int brk; int c = exec_loop_body(rt, n->c, is, n->str, &brk); rt->stop = tope; scope_suelta(rt, is); if (brk) { if (c == C_NORMAL) break; return c; }
        }
        return C_NORMAL;
    }
    case N_FOROF: {
        jv it = eval(rt, n->b, sc); struct forof_ctx f; f.rt = rt; f.n = n; f.sc = sc; f.label = n->str; f.code = C_NORMAL;
        if (n->op == 1) return forawait(rt, it, &f);   /* SOMA_183: for await */
        js_iterate(rt, it, forof_item, &f); return f.code;
    }
    case N_SWITCH: {
        jv d = eval(rt, n->a, sc); const struct jlx *lx = (const struct jlx *)n->p; char *tope = rt->stop; struct scope *bs = n->ival > 0 ? blq_scope(rt, sc, lx, n->ival, n->fl & NB_PILA) : sc;
        struct jn *start = 0; int r = C_NORMAL;
        for (struct jn *c = n->b; c && !start; c = c->next) if (!(c->fl & 1) && js_strict_eq(d, eval(rt, c->a, bs))) start = c;
        if (!start) for (struct jn *c = n->b; c; c = c->next) if (c->fl & 1) { start = c; break; }
        if (lx->fn) for (struct jn *c = n->b; c; c = c->next) hoist_funcs(rt, c->b, bs);
        for (struct jn *c = start; c && r == C_NORMAL; c = c->next) r = stmts_exec(rt, c->b, bs);
        rt->stop = tope; if (bs != sc) scope_suelta(rt, bs); return r == C_BREAK && !rt->brk_label ? C_NORMAL : r;
    }
    case N_TRY: {
        struct jtry tb; int code = C_NORMAL; int caught = 0; int pending_throw = 0; jv exc = jundef();
        jv saved_ret = jundef();
        tb.up = rt->try_top; tb.depth = rt->depth; tb.sstop = rt->stop; JTRY_BC(rt, tb); rt->try_top = &tb;
        if (__builtin_setjmp(tb.jb)) { caught = 1; rt->depth = tb.depth; rt->stop = tb.sstop; exc = tb.exc; }
        else { code = exec(rt, n->a, sc); rt->try_top = tb.up; }
        if (caught && n->b && !rt->gen_unwind) {   /* SOMA_183: el desenrollado de return() de un generador no entra en los catch */
            /* catch */
            struct jtry tb2; int caught2 = 0;
            if (n->c) { tb2.up = rt->try_top; tb2.depth = rt->depth; tb2.sstop = rt->stop; JTRY_BC(rt, tb2); rt->try_top = &tb2; if (__builtin_setjmp(tb2.jb)) { caught2 = 1; rt->depth = tb2.depth; rt->stop = tb2.sstop; } }
            if (!caught2) {
                char *tope = rt->stop; struct scope *cs = new_scope(rt, sc, n->ival + 1, n->fl & NB_PILA);
                if (n->d) bind_pattern(rt, n->d, exc, cs, 1);
                code = exec_block(rt, n->b, cs); rt->stop = tope; scope_suelta(rt, cs);
                if (n->c) rt->try_top = tb2.up;
            } else { pending_throw = 1; exc = tb2.exc; }
        } else if (caught) { pending_throw = 1; }
        if (n->c) {
            saved_ret = rt->retval; jstr *sl = rt->brk_label; int gu = rt->gen_unwind; rt->gen_unwind = 0;
            int fc = exec(rt, n->c, sc);
            if (fc != C_NORMAL) return fc;
            rt->retval = saved_ret; rt->brk_label = sl; rt->gen_unwind = gu;
        }
        if (pending_throw) js_throw(rt, exc);
        return code;
    }
    default: eval(rt, n, sc); return C_NORMAL;
    }
}

/* ------------------------------ programa ------------------------------ */
#include "web_js_bc_comp.inc"
#include "web_js_bc_maq.inc"
jv js_run_program(struct jrt *rt, struct jn *prog)
{
    struct jfi *fi = (struct jfi *)prog->p;
    for (int i = 0; i < fi->nvn; i++) { if (js_pos(rt->global, fi->vn[i]) < 0) js_def(rt, rt->global, fi->vn[i], jundef(), JP_ENUM); }
    hoist_funcs(rt, prog->b, rt->gscope);
    jv last = jundef();
    for (struct jn *s = prog->b; s; s = s->next) {
        if (s->t == N_EXPR) { rt->cur_line = s->line;
#ifdef WJS_DEBUG_COL
    rt->cur_col = s->col;
#endif
 last = eval(rt, s->a, rt->gscope); continue; }
        int c = s->t == N_IF || s->t == N_BLOCK ? ({ struct jn sola = *s; sola.next = 0; eval_valor(rt, &sola, rt->gscope, &last); }) : exec(rt, s, rt->gscope);
        if (c == C_RETURN) break;
    }
    return last;
}
