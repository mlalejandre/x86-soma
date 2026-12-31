/* SOMA_183: corrutinas del interprete JavaScript: generadores (function*), async/await de verdad y generadores asincronos.
 *
 * El interprete recorre el arbol de forma recursiva sobre la pila de C, asi que suspender una funcion a medias exige
 * otra pila de C por cada generador/funcion async viva. Cada corrutina tiene su pila (CO_STACK), su cadena de excepciones
 * (struct jtry) y su pila de ambitos; el cambio de contexto guarda solo los registros que el ABI exige conservar.
 * Solo x86_64 (el T480s): en otras arquitecturas el motor sigue como antes (await en sincrono, sin generadores). */
#include "web_js_i.h"
#define ARG(i) ((i) < argc ? args[i] : jundef())

#if defined(__x86_64__)
#define SOMA_CO 1
#else
#define SOMA_CO 0
#endif

/* SOMA_188: con memoria grande (>= 2 GiB de montón) pilas de 1 MiB: Nuxt/Vue anidan muchas llamadas dentro de funciones async */
/* SOMA_750_GITHUB: en las pruebas con ASan de clang los marcos de C ocupan mas que con gcc: alli la pila de cada corrutina, doble */
#if defined(WEB_HOST_TEST) && defined(__has_feature)
#if __has_feature(address_sanitizer)
#define CO_ESCALA 2u
#endif
#endif
#ifndef CO_ESCALA
#define CO_ESCALA 1u
#endif
#define CO_STACK (CO_ESCALA * (web_big_mem() ? (4096u * 1024u) : (512u * 1024u)))      /* SOMA_1032: era 1 MiB; solo ocupa lo que se toca */
#define CO_SLACK (56u * 1024u)            /* margen bajo stack_lo para funciones nativas (regex, JSON, DOM) */

enum { CS_NEW = 0, CS_SUSP, CS_RUN, CS_DONE };
enum { RES_YIELD = 0, RES_DONE, RES_THROW, RES_AWAIT };

struct jco {
    uintptr_t sig, ant;                 /* lista de corrutinas con pila (punteros del reves: ver CO_P) */
    struct jrt *rt;
    char *stack; void *sp, *caller_sp;
    char *img; uint32_t nimg, cimg; int hueco; char *viva;    /* SOMA_968: su pila guardada (nimg bytes) mientras otra usa el mismo sitio */
    uint8_t state, kind, unwinding, busy, visto;
    struct jtry *try_top; int depth; char *stop, *send;     /* contexto de la corrutina mientras esta suspendida */
    jobj *fn; jv thisv; jv *args; int argc;
    jv xfer; int xmode;                 /* lo que recibe al reanudarse */
    jv out; int out_kind;               /* lo que entrega al ceder o terminar */
    jv ret_val;                         /* valor de return() mientras se desenrolla */
    jobj *self, *prom, *queue;
    void *marco;                        /* SOMA_1314: el marco del cuerpo, si esta traducido, mientras espera */
};

char *g_co_lo, *g_co_hi;                /* pila de la corrutina en curso (web_stack_left() de browser.c) */

#if SOMA_CO
void soma_co_switch(void **save_sp, void *new_sp);
void soma_co_tramp(void);
__asm__(".pushsection .text\n"
        ".globl soma_co_switch\n"
        "soma_co_switch:\n"
        "  pushq %rbp\n  pushq %rbx\n  pushq %r12\n  pushq %r13\n  pushq %r14\n  pushq %r15\n"
        "  movq %rsp, (%rdi)\n"
        "  movq %rsi, %rsp\n"
        "  popq %r15\n  popq %r14\n  popq %r13\n  popq %r12\n  popq %rbx\n  popq %rbp\n"
        "  ret\n"
        ".globl soma_co_tramp\n"
        "soma_co_tramp:\n"
        "  movq %r12, %rdi\n"
        "  andq $-16, %rsp\n"
        "  call soma_co_main\n"
        "  ud2\n"
        ".popsection\n");
#endif

/* ------------------------------ pilas ------------------------------ */
/* SOMA_968_CORRUTINAS: cada funcion async a medias y cada generador tenia su propia pila de 1 MiB: con unos cientos a la vez (una pagina que
 * pide 1000 cosas) ya no habia para mas y salia "demasiados generadores". Ahora hay CO_HUECOS pilas para todas. Una corrutina siempre corre en
 * la misma direccion (sus marcos se apuntan entre si); si alli hay otra esperando, la parte usada de esa se guarda aparte (unos KiB) y se le
 * devuelve cuando le toca. */
#define CO_P(x) ((struct jco *)~(x))
#define CO_U(p) (~(uintptr_t)(p))
#define CO_CADA(rt, c) for (struct jco *c = (rt)->co_lista ? CO_P((rt)->co_lista) : 0; c; c = c->sig ? CO_P(c->sig) : 0)
#define CO_TOPE(co) ((char *)(((uintptr_t)(co)->stack + CO_STACK) & ~(uintptr_t)15))
#if SOMA_CO
#if defined(WEB_HOST_TEST) && defined(__SANITIZE_ADDRESS__)
/* pruebas con ASan: los marcos llevan zonas marcadas; se copian sin mirar y lo que se repone queda sin marcas */
void __asan_unpoison_memory_region(void const volatile *addr, size_t size);
__attribute__((no_sanitize_address, noinline)) static void co_copia(char *a, const char *b, uint32_t n)
{ __asan_unpoison_memory_region(a, n); for (uint32_t i = 0; i < n; i++) ((volatile char *)a)[i] = ((const volatile char *)b)[i]; }
#define CO_LIMPIA(co) __asan_unpoison_memory_region((co)->stack, CO_STACK)
#else
#define CO_LIMPIA(co) ((void)0)
static inline void co_copia(char *a, const char *b, uint32_t n) { memcpy(a, b, n); }
#endif
static int co_guarda(struct jco *d, const char *desde)                 /* 0: sin memoria */
{
    uint32_t n = (uint32_t)(CO_TOPE(d) - desde);
    if (n > d->cimg) { if (d->img) kfree(d->img); d->cimg = 0; d->img = (char *)kmalloc((n + 4095u) & ~4095u); if (!d->img) return 0; d->cimg = (n + 4095u) & ~4095u; }
    co_copia(d->img, desde, n); d->nimg = n; return 1;
}
static void co_pone(struct jco *d)
{
    CO_LIMPIA(d); if (!d->nimg) return;
    co_copia(CO_TOPE(d) - d->nimg, d->img, d->nimg); d->nimg = 0;
    if (d->cimg > (64u << 10)) { kfree(d->img); d->img = 0; d->cimg = 0; }
}
/* cambio con el sitio ocupado por una que esta en marcha (la que reanuda, o una de mas arriba): lo hace otra pila, pequena */
struct trueque { struct jco *co, *due; void *vuelta, *aqui; int mal; };
static void trueque_main(struct trueque *t)
{
    if (!co_guarda(t->due, t->due->viva)) t->mal = 1;
    else {
        co_pone(t->co); soma_co_switch(&t->co->caller_sp, t->co->sp);
        if (t->co->state != CS_DONE && !co_guarda(t->co, (char *)t->co->sp)) t->mal = 1;
        co_pone(t->due);
    }
    soma_co_switch(&t->aqui, t->vuelta);
}
void soma_co_tramp2(void);
__asm__(".pushsection .text\n.globl soma_co_tramp2\nsoma_co_tramp2:\n  movq %r12, %rdi\n  andq $-16, %rsp\n  call *%r13\n  ud2\n.popsection\n");
#endif
static void co_suelta(struct jrt *rt, struct jco *co)
{
    if (!co->stack) return;
    if (co->ant) CO_P(co->ant)->sig = co->sig; else rt->co_lista = co->sig;
    if (co->sig) CO_P(co->sig)->ant = co->ant;
    co->sig = co->ant = 0;
    if (rt->co_hueco[co->hueco].due == CO_U(co)) rt->co_hueco[co->hueco].due = 0;
    if (co->img) kfree(co->img);
    co->img = 0; co->nimg = co->cimg = 0; co->stack = 0;
}
static int co_alloc_stack(struct jrt *rt, struct jco *co)
{
#if SOMA_CO
    int h = -1;
    for (int i = 0; i < rt->co_nh && h < 0; i++) if (!rt->co_hueco[i].due) h = i;
    if (h < 0 && rt->co_nh < CO_REPARTE) { char *p = (char *)kmalloc(CO_STACK); if (p) { h = rt->co_nh++; rt->co_hueco[h].pila = p; rt->co_hueco[h].due = 0; } }
    for (int i = 0; i < rt->co_nh && h < 0; i++) { int k = rt->co_turno++ % rt->co_nh; if (CO_P(rt->co_hueco[k].due)->state != CS_RUN) h = k; }
    /* todas en marcha (una dentro de otra, muchas veces): se piden mas */
    if (h < 0 && rt->co_nh < CO_HUECOS) { char *p = (char *)kmalloc(CO_STACK); if (p) { h = rt->co_nh++; rt->co_hueco[h].pila = p; rt->co_hueco[h].due = 0; } }
    if (h < 0) return 0;
    co->stack = rt->co_hueco[h].pila; co->hueco = h;
    co->ant = 0; co->sig = rt->co_lista; if (rt->co_lista) CO_P(rt->co_lista)->ant = CO_U(co);
    rt->co_lista = CO_U(co);
    /* el marco del que arranca: si el sitio esta ocupado, espera en su imagen */
    uint64_t m[8]; memset(m, 0, sizeof m); m[3] = (uint64_t)(uintptr_t)co; m[6] = (uint64_t)(uintptr_t)soma_co_tramp;   /* r15 r14 r13 r12 rbx rbp ret pad */
    co->sp = CO_TOPE(co) - 64;
    if (rt->co_hueco[h].due) { co->img = (char *)kmalloc(4096); if (!co->img) { co_suelta(rt, co); return 0; } co->cimg = 4096; co->nimg = 64; memcpy(co->img, m, 64); }
    else { CO_LIMPIA(co); memcpy(co->sp, m, 64); rt->co_hueco[h].due = CO_U(co); }
    co->stop = co->send = co->stack;                /* sin pila de ambitos propia: todos los ambitos van al monton */
    co->try_top = 0; co->depth = 0;
    return 1;
#else
    (void)rt; (void)co; return 0;
#endif
}
static void co_release(struct jrt *rt, struct jco *co) { co_suelta(rt, co); }
void js_co_free_all(struct jrt *rt)
{
    while (rt->co_lista) co_suelta(rt, CO_P(rt->co_lista));
    for (int i = 0; i < rt->co_nh; i++) kfree(rt->co_hueco[i].pila);
    for (int i = 0; i < 8; i++) if (rt->co_aux[i]) kfree(rt->co_aux[i]);
    memset(rt->co_aux, 0, sizeof rt->co_aux); rt->co_nh = 0; rt->co_naux = 0; rt->cur_co = 0;
}
#if SOMA_CO
/* pasa a la pila de co y vuelve cuando ceda; 0 si no se pudo (sin memoria) */
static int co_salta(struct jrt *rt, struct jco *co, struct jco *quien)
{
    { char *v = (char *)__builtin_frame_address(0) - 1024; if (quien) quien->viva = v; else rt->co_principal = v; }   /* lo que hay desde aqui hacia arriba sigue en uso */
    struct jco *d = rt->co_hueco[co->hueco].due ? CO_P(rt->co_hueco[co->hueco].due) : 0;
    if (d == co) { co->state = CS_RUN; soma_co_switch(&co->caller_sp, co->sp); return 1; }
    if (!d || d->state != CS_RUN) {
        if (d && !co_guarda(d, (char *)d->sp)) return 0;
        co_pone(co); rt->co_hueco[co->hueco].due = CO_U(co); co->state = CS_RUN;
        soma_co_switch(&co->caller_sp, co->sp); return 1;
    }
    if (rt->co_naux >= 8) return 0;
    if (!rt->co_aux[rt->co_naux]) { rt->co_aux[rt->co_naux] = (char *)kmalloc(16384); if (!rt->co_aux[rt->co_naux]) return 0; }
    /* SOMA_1007: los apuntes del cambio, al fondo de la pila auxiliar. Estaban en la pila de quien llama, que es justo la que se aparta y se pisa si
     * quien reanuda y la reanudada comparten sitio: el navegador se cerraba (o seguia con la memoria estropeada) en webs con muchas cosas a medias */
    struct trueque *t = (struct trueque *)(void *)rt->co_aux[rt->co_naux]; memset(t, 0, sizeof *t); t->co = co; t->due = d;
    uint64_t *sp = (uint64_t *)((((uintptr_t)rt->co_aux[rt->co_naux++] + 16384) & ~(uintptr_t)15) - 64); memset(sp, 0, 64);
    sp[3] = (uint64_t)(uintptr_t)t; sp[2] = (uint64_t)(uintptr_t)trueque_main; sp[6] = (uint64_t)(uintptr_t)soma_co_tramp2;
    rt->co_hueco[co->hueco].due = CO_U(co); co->state = CS_RUN;
    soma_co_switch(&t->vuelta, sp);
    rt->co_hueco[co->hueco].due = CO_U(d); rt->co_naux--;
    return !t->mal;
}
#endif
/* SOMA 189: raices del recolector que viven en pilas de C: la pila en curso (desde cur_sp) y las de quienes esperan a que vuelva. Devuelve 0
 * si no reconoce la pila en curso (entonces no se libera nada). SOMA_968: las suspendidas no son raices por si mismas: ver js_co_gc_vivas. */
int js_co_gc_roots(struct jrt *rt, const char *cur_sp)
{
    const char *main_hi = rt->gc_main_hi; if (!main_hi) return 0;
#if SOMA_CO
    struct jco *in = rt->cur_co;
    if (in) {
        if (!(cur_sp >= in->stack && cur_sp < in->stack + CO_STACK)) return 0;
        js_gc_scan_stack(rt, cur_sp, in->stack + CO_STACK); js_gc_scan_stack(rt, rt->co_principal, main_hi);
    } else { if (!(cur_sp < main_hi && (size_t)(main_hi - cur_sp) < ((size_t)64 << 20))) return 0; js_gc_scan_stack(rt, cur_sp, main_hi); }
    CO_CADA(rt, c) {
        if (c->state != CS_RUN) continue;
        js_gc_scan_stack(rt, (const char *)&c, (const char *)(&c + 1));
        if (c == in) continue;
        if (c->nimg) js_gc_scan_stack(rt, c->img, c->img + c->nimg); else js_gc_scan_stack(rt, c->viva, c->stack + CO_STACK);
    }
    return 1;
#else
    if (!(cur_sp < main_hi && (size_t)(main_hi - cur_sp) < ((size_t)64 << 20))) return 0;
    js_gc_scan_stack(rt, cur_sp, main_hi); return 1;
#endif
}
/* SOMA_968: una corrutina suspendida esta viva si alguien puede reanudarla (llega a su objeto self): entonces se recorre su pila. Devuelve
 * cuantas se han anadido (el recolector repite hasta que no salga ninguna). Con fin = 1 se sueltan las demas: generadores abandonados a
 * medias y funciones que esperan una promesa que ya no existe. Antes duraban hasta cerrar la pagina. */
int js_co_gc_vivas(struct jrt *rt, int fin)
{
    int n = 0;
#if SOMA_CO
    for (struct jco *c = rt->co_lista ? CO_P(rt->co_lista) : 0, *sg; c; c = sg) {
        sg = c->sig ? CO_P(c->sig) : 0; if (c->state == CS_RUN) continue;
        if (fin == 2) { c->visto = 0; continue; }                      /* SOMA_1343: otra ronda: las pilas han podido cambiar */
        if (fin) { if (!c->visto) { c->state = CS_DONE; co_suelta(rt, c); } c->visto = 0; continue; }
        if (c->visto || !js_gc_marcado(rt, c->self)) continue;
        c->visto = 1; n++; js_gc_scan_stack(rt, (const char *)&c, (const char *)(&c + 1));
        if (c->nimg) js_gc_scan_stack(rt, c->img, c->img + c->nimg); else js_gc_scan_stack(rt, (const char *)c->sp, c->stack + CO_STACK);
    }
#else
    (void)rt; (void)fin;
#endif
    return n;
}
void js_co_reset(struct jrt *rt)
{
    rt->cur_co = 0; rt->gen_unwind = 0; rt->co_body = 0; rt->co_sync = 0; g_co_lo = g_co_hi = 0; rt->co_naux = 0;
    for (struct jco *c = rt->co_lista ? CO_P(rt->co_lista) : 0, *sg; c; c = sg) { sg = c->sig ? CO_P(c->sig) : 0; if (c->state == CS_RUN) { c->state = CS_DONE; co_suelta(rt, c); } }   /* las que quedaron a medias al parar el script */
}
/* soma.jsco=off (y el modo seguro): sin corrutinas; el motor se comporta como antes del parche 183 (await en sincrono, sin generadores) */
int js_co_available(void)
{
#if SOMA_CO && !defined(WEB_HOST_TEST)
    extern int bootinfo_disabled(const char *name);
    static int v = -1; if (v < 0) v = bootinfo_disabled("jsco") ? 0 : 1;
    return v;
#elif defined(WEB_HOST_TEST)
    extern int g_jsco_off __attribute__((weak));   /* las pruebas en el anfitrion lo activan para comprobar el modo sin corrutinas */
    return SOMA_CO && !(&g_jsco_off && g_jsco_off);   /* SOMA_750_GITHUB: debil: una prueba que no lo define (enlazada sin resolver) no lee la direccion 0 */
#else
    return SOMA_CO;
#endif
}

static struct jco *co_new(struct jrt *rt, int kind, jobj *fn, jv thisv, jv *args, int argc)
{
    struct jco *co = (struct jco *)js_alloc(rt, (uint32_t)sizeof *co);
    co->rt = rt; co->kind = (uint8_t)kind; co->fn = fn; co->thisv = thisv; co->argc = argc;
    if (argc > 0) { co->args = (jv *)js_alloc(rt, (uint32_t)argc * (uint32_t)sizeof(jv)); for (int i = 0; i < argc; i++) co->args[i] = args[i]; }
    return co;
}

/* ------------------------------ cambio de contexto ------------------------------ */
void soma_co_main(struct jco *co)
{
    struct jrt *rt = co->rt;
    struct jtry tb; tb.up = 0; tb.depth = 0; tb.sstop = rt->stop; JTRY_BC(rt, tb); tb.scope = 0; tb.exc = jundef();
    rt->try_top = &tb;
    jv result = jundef(); int kind = RES_DONE;
    if (__builtin_setjmp(tb.jb)) {
        if (rt->gen_unwind) { rt->gen_unwind = 0; result = co->ret_val; kind = RES_DONE; }   /* return() del generador */
        else { result = tb.exc; kind = RES_THROW; }
    } else {
        result = js_call_body(rt, co->fn, co->thisv, co->args, co->argc);
        kind = RES_DONE; rt->try_top = tb.up;
    }
    co->out = result; co->out_kind = kind; co->state = CS_DONE;
#if SOMA_CO
    soma_co_switch(&co->sp, co->caller_sp);
#endif
    for (;;) { }
}
/* entra (o reanuda) la corrutina; vuelve cuando cede o termina */
static void co_enter(struct jrt *rt, struct jco *co, int mode, jv val)
{
#if SOMA_CO
    struct jtry *s_try = rt->try_top; int s_depth = rt->depth; char *s_stop = rt->stop, *s_send = rt->send, *s_lo = rt->stack_lo;
    jv s_ret = rt->retval; jstr *s_brk = rt->brk_label; int s_scf = rt->sc_flag, s_gu = rt->gen_unwind, s_body = rt->co_body;
    jobj *s_nt = rt->new_target, *s_nat = rt->cur_native; int s_sync = rt->co_sync; struct jco *s_cur = rt->cur_co; char *s_glo = g_co_lo, *s_ghi = g_co_hi;
    struct bcf *s_fr = rt->fr, *s_sfr = rt->ses_fr; const uint32_t s_ses = rt->ses; const int s_cu = rt->ses_cu; rt->ses = ++rt->ses_n; rt->ses_fr = s_fr; rt->ses_cu = 0; if (co->marco) js_bc_vuelve(rt, co->marco);      /* SOMA_1314 */
    co->xmode = mode; co->xfer = val;
    rt->cur_co = co; rt->try_top = co->try_top; rt->depth = co->depth; rt->stop = co->stop; rt->send = co->send;
    rt->stack_lo = co->stack + CO_SLACK; rt->gen_unwind = co->unwinding; rt->co_body = 0; rt->co_sync = 0;
    g_co_lo = co->stack; g_co_hi = co->stack + CO_STACK;
    int bien = co_salta(rt, co, s_cur);
    rt->fr = s_fr; rt->ses = s_ses; rt->ses_fr = s_sfr; rt->ses_cu = s_cu;
    rt->cur_co = s_cur; rt->try_top = s_try; rt->depth = s_depth; rt->stop = s_stop; rt->send = s_send; rt->stack_lo = s_lo;
    rt->retval = s_ret; rt->brk_label = s_brk; rt->sc_flag = s_scf; rt->gen_unwind = s_gu; rt->co_body = s_body; rt->co_sync = s_sync;
    rt->new_target = s_nt; rt->cur_native = s_nat; g_co_lo = s_glo; g_co_hi = s_ghi;
    if (!bien) { co->state = CS_DONE; co->out_kind = RES_THROW; co->out = jobjv(js_make_error(rt, E_RANGE, "memoria del script agotada")); }
#else
    (void)rt; (void)co; (void)mode; (void)val;
#endif
}
/* dentro de la corrutina: cede (kind) con un valor; devuelve lo que envien al reanudar */
static jv co_suspend(struct jrt *rt, struct jco *co, int kind, jv val)
{
    co->out = val; co->out_kind = kind;
    co->try_top = rt->try_top; co->depth = rt->depth; co->stop = rt->stop; co->send = rt->send; co->unwinding = (uint8_t)rt->gen_unwind;
    co->state = CS_SUSP; co->marco = js_bc_saca(rt);
#if SOMA_CO
    soma_co_switch(&co->sp, co->caller_sp);
#endif
    /* reanudada: co_enter ya reinstalo el contexto */
    if (co->xmode == 1) js_throw(rt, co->xfer);
    if (co->xmode == 2) { co->ret_val = co->xfer; rt->gen_unwind = 1; js_throw(rt, jundef()); }
    return co->xfer;
}

/* ------------------------------ generadores sincronos ------------------------------ */
jv js_gen_create(struct jrt *rt, jobj *fo, jv thisv, jv *args, int argc)
{
    if (!SOMA_CO) js_throw_err(rt, E_ERROR, "los generadores no estan disponibles en esta arquitectura");
    int async = (fo->u.fn.node->fl & NF_ASYNC) != 0;
    struct jco *co = co_new(rt, async ? 2 : 0, fo, thisv, args, argc);
    jobj *gp = async ? rt->p_asyncgen : rt->p_generator;
    { struct jprop pv, *pp = js_ve(fo, rt->s_prototype, &pv); if (pp && pp->val.t == JT_OBJ) gp = pp->val.u.o; }   /* SOMA_968: function* f() {}; f.prototype.x = ... */
    jobj *g = js_obj_new(rt, gp); g->cls = JC_GEN; g->u.host.p = co; g->u.host.kind = co->kind; co->self = g;
    return jobjv(g);
}
static jv gen_resume(struct jrt *rt, struct jco *co, int mode, jv v)
{
    if (co->state == CS_RUN) js_throw_err(rt, E_TYPE, "El generador ya esta en ejecucion");
    if (co->state == CS_NEW && mode != 0) { co->state = CS_DONE; co->out = jundef(); }
    if (co->state == CS_DONE) {
        if (mode == 1) js_throw(rt, v);
        return js_make_iter_result(rt, mode == 2 ? v : jundef(), 1);
    }
    if (co->state == CS_NEW && !co_alloc_stack(rt, co)) js_throw_err(rt, E_RANGE, "demasiados generadores o funciones async vivos");
    co_enter(rt, co, mode, v);
    if (co->out_kind == RES_YIELD) return js_make_iter_result(rt, co->out, 0);
    co_release(rt, co);
    if (co->out_kind == RES_THROW) js_throw(rt, co->out);
    return js_make_iter_result(rt, co->out, 1);
}
/* ------------------------------ generadores asincronos ------------------------------ */
static void agen_pop(struct jco *co)
{
    jobj *q = co->queue; if (!q || q->alen < 3) return;
    for (uint32_t i = 3; i < q->alen; i++) q->el[i - 3] = q->el[i];
    q->alen -= 3;
}
/* procesa lo que la corrutina acaba de entregar; 0 = sigue esperando un await */
static int agen_handle(struct jrt *rt, struct jco *co)
{
    jobj *q = co->queue; jobj *P = q->alen >= 3 && q->el[2].t == JT_OBJ ? q->el[2].u.o : 0;
    switch (co->out_kind) {
    case RES_AWAIT: return 0;
    case RES_YIELD: co->busy = 0; agen_pop(co); if (P) js_promise_resolve(rt, P, js_make_iter_result(rt, co->out, 0)); return 1;
    case RES_DONE: co->busy = 0; agen_pop(co); co_release(rt, co); if (P) js_promise_resolve(rt, P, js_make_iter_result(rt, co->out, 1)); return 1;
    default: co->busy = 0; agen_pop(co); co_release(rt, co); if (P) js_promise_reject(rt, P, co->out); return 1;
    }
}
static void agen_drain(struct jrt *rt, struct jco *co)
{
    while (co->queue && co->queue->alen >= 3 && !co->busy) {
        jobj *q = co->queue; int mode = (int)f64_to_i64(q->el[0].u.n); jv v = q->el[1]; jobj *P = q->el[2].t == JT_OBJ ? q->el[2].u.o : 0;
        if (co->state == CS_NEW && mode != 0) co->state = CS_DONE;
        if (co->state == CS_DONE) {
            agen_pop(co);
            if (!P) continue;
            if (mode == 1) js_promise_reject(rt, P, v); else js_promise_resolve(rt, P, js_make_iter_result(rt, mode == 2 ? v : jundef(), 1));
            continue;
        }
        if (co->state == CS_NEW && !co_alloc_stack(rt, co)) { agen_pop(co); if (P) js_promise_reject(rt, P, jobjv(js_make_error(rt, E_RANGE, "demasiados generadores o funciones async vivos"))); continue; }
        co->busy = 1; co_enter(rt, co, mode, v);
        if (!agen_handle(rt, co)) return;
    }
}
/* ------------------------------ funciones async ------------------------------ */
static void async_after(struct jrt *rt, struct jco *co)
{
    if (co->out_kind == RES_AWAIT) return;
    co_release(rt, co);
    if (co->out_kind == RES_THROW) js_promise_reject(rt, co->prom, co->out); else js_promise_resolve(rt, co->prom, co->out);
}
/* 0 si no hay pila disponible (demasiadas funciones async vivas): el llamador la ejecuta como antes (await en sincrono) */
int js_async_try(struct jrt *rt, jobj *fo, jv thisv, jv *args, int argc, jv *out)
{
    if (!SOMA_CO) return 0;
    struct jco *co = co_new(rt, 1, fo, thisv, args, argc);
    jobj *p = js_promise_new(rt); co->prom = p;
    jobj *g = js_obj_new(rt, 0); g->cls = JC_GEN; g->u.host.p = co; g->u.host.kind = 1; co->self = g;
    if (!co_alloc_stack(rt, co)) return 0;
    co_enter(rt, co, 0, jundef());
    async_after(rt, co);
    *out = jobjv(p); return 1;
}
/* continuacion de un await: se ejecuta como microtarea con el resultado de la promesa */
static void co_continue(struct jrt *rt, struct jco *co, int mode, jv v)
{
    if (co->state != CS_SUSP) return;
    co_enter(rt, co, mode, v);
    if (co->kind == 1) async_after(rt, co);
    else if (co->kind == 2) { if (agen_handle(rt, co)) agen_drain(rt, co); }
}
static jv await_cont(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    jobj *self = rt->cur_native; struct jco *co = (struct jco *)self->el[0].u.o->u.host.p;
    co_continue(rt, co, magic, ARG(0)); return jundef();
}
/* await real: devuelve 1 si estaba en una corrutina (resultado en *out) */
int js_co_await(struct jrt *rt, jobj *p, jv *out)
{
    struct jco *co = rt->cur_co;
    if (!co || (co->kind != 1 && co->kind != 2) || !SOMA_CO || rt->co_sync > 0) return 0;
    jobj *f1 = js_native(rt, 0, await_cont, 1, 0), *f2 = js_native(rt, 0, await_cont, 1, 1);
    f1->el = (jv *)js_alloc(rt, (uint32_t)sizeof(jv)); f1->alen = 1; f1->el[0] = jobjv(co->self);
    f2->el = (jv *)js_alloc(rt, (uint32_t)sizeof(jv)); f2->alen = 1; f2->el[0] = jobjv(co->self);
    js_promise_then(rt, p, jobjv(f1), jobjv(f2));
    *out = co_suspend(rt, co, RES_AWAIT, jundef());
    return 1;
}
/* ------------------------------ yield ------------------------------ */
jv js_co_yield(struct jrt *rt, jv v)
{
    struct jco *co = rt->cur_co;
    if (!co || (co->kind != 0 && co->kind != 2)) js_throw_err(rt, E_SYNTAX, "yield fuera de un generador");
    if (co->kind == 2) v = js_await(rt, v);
    return co_suspend(rt, co, RES_YIELD, v);
}
/* SOMA_968: yield* de verdad: next(v), throw(e) y return(v) llegan al iterador de dentro, y su valor de retorno es el de la expresion
 * (const r = yield* tarea()). Antes solo se cedian los valores uno a uno: redux-saga, Effect y los analizadores escritos con
 * generadores perdian el resultado de cada paso. */
static jv estrella_llama(struct jrt *rt, jv f, jv iter, jv v, int async) { jv r = js_call(rt, f, iter, &v, 1); if (async) r = js_await(rt, r); if (r.t != JT_OBJ) js_throw_err(rt, E_TYPE, "el resultado del iterador no es un objeto"); return r; }
jv js_co_yield_star(struct jrt *rt, jv it)
{
    struct jco *co = rt->cur_co; if (!co) js_throw_err(rt, E_SYNTAX, "yield fuera de un generador");
    int async = co->kind == 2; jv m = jundef(), itv = it.t == JT_STR ? jobjv(js_toobj(rt, it)) : it;
    if (itv.t != JT_OBJ) js_no_iterable(rt, itv);
    if (async) m = js_get(rt, itv, js_intern_c(rt, "\377\376asyncIterator"));
    if (!js_is_callable(m)) m = js_get(rt, itv, js_intern_c(rt, "\377\376iterator"));
    if (!js_is_callable(m)) js_throw_err(rt, E_TYPE, "el valor no es iterable");
    jv iter = js_call(rt, m, itv, 0, 0), nx = js_get(rt, iter, rt->s_next); jv r = estrella_llama(rt, nx, iter, jundef(), async);
    for (;;) {
        JS_STEP(rt);
        if (js_truthy(js_get(rt, r, rt->s_done))) return js_get(rt, r, rt->s_value);
        jv v = js_get(rt, r, rt->s_value), env = jundef(); int modo = 0;
        struct jtry tb; tb.up = rt->try_top; tb.depth = rt->depth; tb.sstop = rt->stop; JTRY_BC(rt, tb); rt->try_top = &tb;
        if (__builtin_setjmp(tb.jb)) { rt->depth = tb.depth; rt->stop = tb.sstop; modo = rt->gen_unwind ? 2 : 1; env = tb.exc; }
        else { env = co_suspend(rt, co, RES_YIELD, v); rt->try_top = tb.up; }
        if (!modo) { r = estrella_llama(rt, nx, iter, env, async); continue; }
        if (modo == 1) {
            jv f = js_get(rt, iter, js_intern_c(rt, "throw"));
            if (!js_is_callable(f)) { js_cierra_iter(rt, iter); js_throw_err(rt, E_TYPE, "el iterador no tiene el metodo throw"); }
            r = estrella_llama(rt, f, iter, env, async); continue;
        }
        /* return(v): se cierra el de dentro; si ya ha acabado, sigue el desenrollado de este con el valor que de */
        jv ret = co->ret_val; rt->gen_unwind = 0;
        jv f = js_get(rt, iter, js_intern_c(rt, "return"));
        if (js_is_callable(f)) { r = estrella_llama(rt, f, iter, ret, async); if (!js_truthy(js_get(rt, r, rt->s_done))) continue; ret = js_get(rt, r, rt->s_value); }
        co->ret_val = ret; rt->gen_unwind = 1; js_throw(rt, jundef());
    }
}

/* ------------------------------ objetos Generator / AsyncGenerator ------------------------------ */
static jv gen_native(struct jrt *rt, jv thisv, jv *args, int argc, int magic)   /* 0 next, 1 throw, 2 return */
{
    if (thisv.t != JT_OBJ || thisv.u.o->cls != JC_GEN) js_throw_err(rt, E_TYPE, "metodo de generador llamado sobre un objeto incompatible");
    struct jco *co = (struct jco *)thisv.u.o->u.host.p;
    if (co->kind == 0) return gen_resume(rt, co, magic, ARG(0));
    jobj *P = js_promise_new(rt);
    if (!co->queue) co->queue = js_arr_new(rt, 6);
    js_arr_push(rt, co->queue, jint(magic)); js_arr_push(rt, co->queue, ARG(0)); js_arr_push(rt, co->queue, jobjv(P));
    if (!co->busy) agen_drain(rt, co);
    return jobjv(P);
}
static jv gen_self(struct jrt *rt, jv thisv, jv *args, int argc, int magic) { (void)rt; (void)args; (void)argc; (void)magic; return thisv; }
void js_co_init(struct jrt *rt)
{
    jobj *g = js_obj_new(rt, rt->p_object); rt->p_generator = g;
    js_method(rt, g, "next", gen_native, 1, 0); js_method(rt, g, "throw", gen_native, 1, 1); js_method(rt, g, "return", gen_native, 1, 2);
    js_method(rt, g, "\377\376iterator", gen_self, 0, 0);
    js_def(rt, g, js_intern_c(rt, "\377\376toStringTag"), jstrv(js_str_cstr(rt, "Generator")), JP_RO);
    jobj *a = js_obj_new(rt, rt->p_object); rt->p_asyncgen = a;
    js_method(rt, a, "next", gen_native, 1, 0); js_method(rt, a, "throw", gen_native, 1, 1); js_method(rt, a, "return", gen_native, 1, 2);
    js_method(rt, a, "\377\376asyncIterator", gen_self, 0, 0);
    js_def(rt, a, js_intern_c(rt, "\377\376toStringTag"), jstrv(js_str_cstr(rt, "AsyncGenerator")), JP_RO);
}
