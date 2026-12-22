/* SOMA_841_HILOS: Atomics de verdad sobre arrays tipados enteros y SharedArrayBuffer, con wait/notify/waitAsync entre la pagina y
 * sus workers.
 *
 * Todos los motores (pagina y workers, web_js_worker.c) van en el mismo hilo, asi que cada operacion ya es atomica; lo que hay que
 * hacer bien es esperar. Atomics.wait en un worker no puede parar el hilo: mientras duerme mueve a los demas motores del arbol
 * (js_wk_sched: la pagina y los otros workers que no estan a mitad de una tarea) hasta que alguien le hace notify o vence el plazo.
 * Las esperas se anidan en la pila de C: un worker que espera solo vuelve cuando han vuelto los que empezaron a esperar despues de el
 * (limitacion conocida; ver docs/PARCHE_841_HILOS.md). En la pagina, Atomics.wait da TypeError como en los navegadores y
 * waitAsync devuelve una promesa que se resuelve al bombear. Un bucle de espera activa de la pagina (Atomics.load o pause en un
 * bucle, como hace Emscripten en el hilo principal) deja avanzar a los workers (js_wk_asiste). */
#include "web_js_i.h"
#define ARG(i) ((i) < argc ? args[i] : jundef())

#define WAIT_TOPE_MS 60000u           /* una espera sin plazo que nadie despierta: error en vez de colgar el worker */

struct wwait { struct wwait *next; struct wshared *s; uint32_t off; struct jrt *rt; uint32_t id; uint8_t async, despierto; uint64_t limite; };

static void quita(struct wwait *w)
{
    struct wwait **pp = &w->s->esperas;
    while (*pp) { if (*pp == w) { *pp = w->next; return; } pp = &(*pp)->next; }
}
static void pon(struct wwait *w)
{
    struct wwait **pp = &w->s->esperas; while (*pp) pp = &(*pp)->next;
    w->next = 0; *pp = w;
}
int js_atomics_avisa(struct wshared *s, uint32_t off, uint32_t cuantos)
{
    int n = 0;
    for (struct wwait *w = s->esperas; w && (uint32_t)n < cuantos; w = w->next) if (w->off == off && !w->despierto) { w->despierto = 1; n++; }
    return n;
}
/* quita (y libera las asincronas de) las esperas de rt en todos sus bloques */
void js_atomics_olvida(struct jrt *rt)
{
    for (uint32_t i = 0; i < rt->nsab; i++) {
        struct wshared *s = rt->sab[i]; struct wwait **pp = &s->esperas;
        while (*pp) { struct wwait *w = *pp; if (w->rt == rt) { *pp = w->next; if (w->async) kfree(w); } else pp = &w->next; }
    }
}
int js_atomics_espera(struct jrt *rt, struct wshared *s, uint32_t off, uint64_t ms_max)
{
    struct wwait w; memset(&w, 0, sizeof w); w.s = s; w.off = off; w.rt = rt;
    pon(&w);
    uint64_t t0 = web_now_ms();
    for (;;) {
        if (w.despierto) { quita(&w); return 1; }
        uint64_t pasado = web_now_ms() - t0;
        if (ms_max != ~0ull && pasado >= ms_max) { quita(&w); return 0; }
        if (ms_max == ~0ull && pasado >= WAIT_TOPE_MS) { quita(&w); js_throw_err(rt, E_ERROR, "Atomics.wait: nadie despierta a este worker (%d s)", (int)(WAIT_TOPE_MS / 1000u)); }
        js_wk_sched(rt);
        web_yield();
    }
}
/* waitAsync: las que estan despiertas o vencidas se resuelven (en una tarea de rt) */
void js_atomics_pump(struct jrt *rt)
{
    jv f = jundef(); uint64_t ahora = web_now_ms();
    for (uint32_t i = 0; i < rt->nsab; i++) {
        struct wshared *s = rt->sab[i]; struct wwait **pp = &s->esperas;
        while (*pp) {
            struct wwait *w = *pp;
            if (w->rt == rt && w->async && (w->despierto || (w->limite && ahora >= w->limite))) {
                *pp = w->next;
                if (f.t == JT_UNDEF) f = js_get_c(rt, jobjv(rt->global), "__atomResuelve");
                jv a[2] = { jnum(f64_from_i64(w->id)), jstrv(js_str_cstr(rt, w->despierto ? "ok" : "timed-out")) };
                kfree(w);
                if (js_is_callable(f)) js_call(rt, f, jundef(), a, 2);
            } else pp = &w->next;
        }
    }
}
static int hay_async(struct jrt *rt)
{
    for (uint32_t i = 0; i < rt->nsab; i++) for (struct wwait *w = rt->sab[i]->esperas; w; w = w->next) if (w->rt == rt && w->async) return 1;
    return 0;
}
int js_atomics_hay(struct jrt *rt) { return hay_async(rt); }

/* ------------------------------------------------------------ Atomics */
enum { A_LOAD, A_STORE, A_ADD, A_SUB, A_AND, A_OR, A_XOR, A_XCHG, A_CMPXCHG, A_LOCKFREE, A_WAIT, A_NOTIFY, A_WAITASYNC, A_PAUSE };
static struct jta *entero(struct jrt *rt, jv v, int solo32)
{
    if (v.t != JT_OBJ || v.u.o->cls != JC_TYPED) js_throw_err(rt, E_TYPE, "Atomics: se esperaba un array tipado entero");
    struct jta *t = (struct jta *)v.u.o->u.host.p;
    if (t->buf->detached) js_throw_err(rt, E_TYPE, "Atomics: el ArrayBuffer esta separado");
    if (solo32 ? t->kind != TA_I32 : (t->kind == TA_U8C || t->kind == TA_F32 || t->kind == TA_F64)) js_throw_err(rt, E_TYPE, solo32 ? "Atomics: se esperaba un Int32Array" : "Atomics: se esperaba un array tipado entero");
    return t;
}
static uint32_t indice(struct jrt *rt, struct jta *t, jv v)
{
    f64 n = js_tonum(rt, v); if (f64_is_nan(n)) n = 0;
    n = f64_trunc(n);
    static const uint8_t SZ[TA_N] = { 1, 1, 1, 2, 2, 4, 4, 4, 8 };
    uint32_t bl = t->buf->len, len = t->track ? (bl > t->off ? (bl - t->off) / SZ[t->kind] : 0) : t->len;
    if (f64_lt(n, 0) || !f64_lt(n, f64_from_i64(len))) js_throw_err(rt, E_RANGE, "Atomics: indice fuera de rango");
    return (uint32_t)f64_to_i64(n);
}
static uint32_t lee(const struct jta *t, uint8_t *p)
{
    switch (t->kind) {
    case TA_I8: case TA_U8: return p[0];
    case TA_I16: case TA_U16: { uint16_t v; memcpy(&v, p, 2); return v; }
    default: { uint32_t v; memcpy(&v, p, 4); return v; }
    }
}
static void escribe(const struct jta *t, uint8_t *p, uint32_t v)
{
    switch (t->kind) {
    case TA_I8: case TA_U8: p[0] = (uint8_t)v; break;
    case TA_I16: case TA_U16: { uint16_t q = (uint16_t)v; memcpy(p, &q, 2); break; }
    default: memcpy(p, &v, 4); break;
    }
}
static jv como_num(const struct jta *t, uint32_t v)
{
    switch (t->kind) {
    case TA_I8: return jint((int8_t)v); case TA_U8: return jint((uint8_t)v);
    case TA_I16: return jint((int16_t)v); case TA_U16: return jint((uint16_t)v);
    case TA_I32: return jint((int32_t)v); default: return jint(v);
    }
}
static uint32_t a_entero(struct jrt *rt, jv v) { return (uint32_t)f64_to_i32(js_tonum(rt, v)); }
static uint64_t plazo(struct jrt *rt, jv v)                     /* ms; ~0 = sin limite */
{
    if (v.t == JT_UNDEF) return ~0ull;
    f64 n = js_tonum(rt, v);
    if (f64_is_nan(n) || !f64_is_finite(n)) return f64_is_nan(n) || !f64_lt(n, 0) ? ~0ull : 0;
    if (!f64_lt(0, n)) return 0;
    f64 t = f64_ceil(n); return f64_lt(t, 0x43E0000000000000ULL) ? (uint64_t)f64_to_i64(t) : ~0ull;
}
static jv atomics(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    (void)thisv;
    if (magic == A_LOCKFREE) { f64 n = js_tonum(rt, ARG(0)); return jbool(f64_eq(n, 0x3FF0000000000000ULL) || f64_eq(n, 0x4000000000000000ULL) || f64_eq(n, 0x4010000000000000ULL) || f64_eq(n, 0x4020000000000000ULL)); }
    if (magic == A_PAUSE) { js_wk_asiste(rt); return jundef(); }
    struct jta *t = entero(rt, ARG(0), magic == A_WAIT || magic == A_WAITASYNC);
    uint32_t i = indice(rt, t, ARG(1));
    uint8_t *p = t->buf->d + t->off + (uint64_t)i * (t->kind <= TA_U8C ? 1 : t->kind <= TA_U16 ? 2 : 4);
    uint32_t off = (uint32_t)(p - t->buf->d);
    switch (magic) {
    case A_LOAD: { if (t->buf->blk && !rt->wk_yo) js_wk_asiste(rt); return como_num(t, lee(t, p)); }
    case A_STORE: { f64 n = js_tonum(rt, ARG(2)); n = f64_is_nan(n) ? 0 : f64_trunc(n); escribe(t, p, (uint32_t)f64_to_i32(n)); return jnum(n & 0x8000000000000000ULL && !(n & 0x7FFFFFFFFFFFFFFFULL) ? 0 : n); }
    case A_ADD: case A_SUB: case A_AND: case A_OR: case A_XOR: case A_XCHG: {
        uint32_t v = a_entero(rt, ARG(2)), o = lee(t, p), r;
        switch (magic) { case A_ADD: r = o + v; break; case A_SUB: r = o - v; break; case A_AND: r = o & v; break; case A_OR: r = o | v; break; case A_XOR: r = o ^ v; break; default: r = v; }
        escribe(t, p, r); return como_num(t, o);
    }
    case A_CMPXCHG: {
        uint32_t e = a_entero(rt, ARG(2)), v = a_entero(rt, ARG(3)), o = lee(t, p);
        uint32_t m = t->kind <= TA_U8 ? 0xFFu : t->kind <= TA_U16 ? 0xFFFFu : 0xFFFFFFFFu;
        if ((o & m) == (e & m)) escribe(t, p, v);
        if (t->buf->blk && !rt->wk_yo) js_wk_asiste(rt);
        return como_num(t, o);
    }
    case A_NOTIFY: {
        uint32_t c = 0xFFFFFFFFu;
        if (ARG(2).t != JT_UNDEF) { f64 n = js_tonum(rt, ARG(2)); if (f64_is_nan(n) || f64_lt(n, 0)) n = 0; c = f64_lt(n, 0x41EFFFFFFFE00000ULL) ? (uint32_t)f64_to_i64(f64_trunc(n)) : 0xFFFFFFFFu; }
        if (!t->buf->blk) return jint(0);
        return jint(js_atomics_avisa(t->buf->blk, off, c));
    }
    case A_WAIT: case A_WAITASYNC: {
        if (!t->buf->blk) js_throw_err(rt, E_TYPE, "Atomics.wait: hace falta un SharedArrayBuffer");
        uint32_t v = a_entero(rt, ARG(2)); uint64_t ms = plazo(rt, ARG(3));
        if (magic == A_WAIT && !rt->wk_yo) js_throw_err(rt, E_TYPE, "Atomics.wait no se puede usar en el hilo principal de la pagina");
        if (lee(t, p) != v) return jstrv(js_str_cstr(rt, "not-equal"));
        if (ms == 0) return jstrv(js_str_cstr(rt, "timed-out"));
        if (magic == A_WAIT) return jstrv(js_str_cstr(rt, js_atomics_espera(rt, t->buf->blk, off, ms) ? "ok" : "timed-out"));
        struct wwait *w = (struct wwait *)kmalloc(sizeof *w); if (!w) js_throw_err(rt, E_RANGE, "Atomics.waitAsync: sin memoria");
        memset(w, 0, sizeof *w); w->s = t->buf->blk; w->off = off; w->rt = rt; w->async = 1; w->id = ++rt->wa_next;
        w->limite = ms == ~0ull ? 0 : web_now_ms() + ms; if (w->limite == 0 && ms != ~0ull) w->limite = 1;
        pon(w);
        return jint(w->id);                                     /* el prelude lo envuelve en { async: true, value: promesa } */
    }
    }
    return jundef();
}
void js_atomics_init(struct jrt *rt)
{
    if (!js_bin_on()) return;
    static const char *const N[] = { "load", "store", "add", "sub", "and", "or", "xor", "exchange", "compareExchange", "isLockFree", "wait", "notify", "__waitAsync", "pause" };
    static const uint8_t NA[] = { 2, 3, 3, 3, 3, 3, 3, 3, 4, 1, 4, 3, 4, 0 };
    jobj *o = js_obj_new(rt, rt->p_object);
    for (int i = 0; i <= A_PAUSE; i++) js_method(rt, o, N[i], atomics, NA[i], i);
    js_def(rt, o, js_intern_c(rt, "\377\376toStringTag"), jstrv(js_intern_c(rt, "Atomics")), 0);
    js_def(rt, rt->global, js_intern_c(rt, "Atomics"), jobjv(o), 0);
}
