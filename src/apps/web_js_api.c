/* SOMA_PARCHE_NAVEGADOR: capa de arranque del motor JS (pila grande, marcos de excepcion, API publica wjs_*). */
#include "web_js_i.h"

#define WJS_BIG_STACK  (web_big_mem() ? (10u << 20) : (768u * 1024u))   /* SOMA_188: el doble con memoria grande. SOMA_1032: 10 MB (en ring 3 solo ocupa lo que se toca): React recorre el arbol llamandose a si mismo y con 800 llamadas de fondo twitch.tv no pasaba */       /* pila en la que se ejecuta el interprete (los hilos del kernel solo tienen 32 KiB) */
#define WJS_STACK_SLACK (56u * 1024u)       /* margen bajo stack_lo para funciones nativas y avisos */
#define WJS_SSTACK     (160u * 1024u)       /* pila LIFO de ambitos */
#define WJS_HEAP_CAP   (24u << 20)
#define WJS_HOST_STACK (5u << 20)           /* en las pruebas de host se usa la pila normal */

struct wjs { struct jrt rt; int strikes; };

__attribute__((weak)) uint64_t web_epoch_ms(void) { return 1767225600000ull + web_now_ms(); }   /* 2026-01-01 + tiempo de actividad */

/* ------------------------------------------------------------ cambio de pila */
#if !defined(WEB_HOST_TEST) && defined(__x86_64__)
static void call_on_stack(char *top, void (*fn)(void *), void *arg)
{
    __asm__ volatile(
        "mov %%rsp, %%rbx\n\t"
        "mov %0, %%rsp\n\t"
        "call *%1\n\t"
        "mov %%rbx, %%rsp\n\t"
        : : "r"(top), "r"(fn), "D"(arg)
        : "rbx", "rax", "rcx", "rdx", "rsi", "r8", "r9", "r10", "r11", "memory", "cc");
}
#elif !defined(WEB_HOST_TEST) && defined(__aarch64__)
static void call_on_stack(char *top, void (*fn)(void *), void *arg)
{
    register void *x0 __asm__("x0") = arg;
    __asm__ volatile(
        "mov x19, sp\n\t"
        "mov sp, %1\n\t"
        "blr %2\n\t"
        "mov sp, x19\n\t"
        : "+r"(x0) : "r"(top), "r"(fn)
        : "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x19", "x30", "memory", "cc");
}
#endif

/* Ejecuta fn en otra pila (la usa el hilo trabajador del navegador para tener 1 MiB). En pruebas de host llama directamente. */
void web_call_on_stack(char *top, void (*fn)(void *), void *arg)
{
#if defined(WEB_HOST_TEST) || !(defined(__x86_64__) || defined(__aarch64__))
    (void)top; fn(arg);
#else
    call_on_stack(top, fn, arg);
#endif
}

void js_run_big(struct jrt *rt, void (*fn)(void *), void *arg)
{
    if (rt->in_task) { fn(arg); return; }
#if defined(WEB_HOST_TEST) || !(defined(__x86_64__) || defined(__aarch64__))
    char *old = rt->stack_lo;
    rt->stack_lo = (char *)__builtin_frame_address(0) - WJS_HOST_STACK;
#if defined(WEB_HOST_TEST) && defined(__linux__)
    { extern void *__libc_stack_end __attribute__((weak));   /* SOMA 189: tope de la pila que recorre el recolector (glibc lo publica) */
      rt->gc_main_hi = &__libc_stack_end && __libc_stack_end && (char *)__libc_stack_end - (char *)__builtin_frame_address(0) < (ptrdiff_t)(64 << 20) && (char *)__libc_stack_end > (char *)__builtin_frame_address(0) ? (char *)__libc_stack_end : (char *)(((uintptr_t)__builtin_frame_address(0) + 1024) & ~(uintptr_t)15); }
#elif defined(WEB_HOST_TEST)
    rt->gc_main_hi = (char *)(((uintptr_t)__builtin_frame_address(0) + 1024) & ~(uintptr_t)15);   /* otros anfitriones: los marcos de quien llama */
#else
    rt->gc_main_hi = 0;                              /* arquitectura sin cambio de pila: sin recolector */
#endif
    rt->in_task = 1; fn(arg); rt->in_task = 0; rt->stack_lo = old; rt->gc_main_hi = 0;
#else
    if (!rt->big_stack) rt->big_stack = (char *)kmalloc(WJS_BIG_STACK);
    if (!rt->big_stack) { rt->halted = 1; wu_copy(rt->errbuf, "sin memoria para la pila del interprete", sizeof rt->errbuf); js_log(rt, 2, rt->errbuf); return; }
    char *old = rt->stack_lo;
    rt->stack_lo = rt->big_stack + WJS_STACK_SLACK;
    rt->in_task = 1;
    rt->gc_main_hi = (char *)(((uintptr_t)rt->big_stack + WJS_BIG_STACK) & ~(uintptr_t)15); rt->gc_outer_sp = (char *)__builtin_frame_address(0);   /* SOMA 189 */
    call_on_stack(rt->gc_main_hi, fn, arg);
    rt->in_task = 0; rt->stack_lo = old; rt->gc_main_hi = 0; rt->gc_outer_sp = 0;
#endif
}

/* ------------------------------------------------------------ excepciones */
static int try_call(struct jrt *rt, void (*fn)(struct jrt *, void *), void *ud, jv *exc)
{
    struct jtry tb; int depth = rt->depth; char *stop = rt->stop; int root = rt->try_top == 0; struct jco *co0 = rt->cur_co; int sinc0 = rt->co_sync; struct bcf *fr0 = rt->fr, *sfr0 = rt->ses_fr; const uint32_t ses0 = rt->ses; const int cu0 = rt->ses_cu;
    tb.up = rt->try_top; tb.depth = depth; tb.sstop = stop; JTRY_BC(rt, tb); tb.scope = 0; tb.exc = jundef();
    if (root) rt->base_try = &tb;
    rt->try_top = &tb;
    if (__builtin_setjmp(tb.jb)) {
        rt->try_top = tb.up; rt->depth = depth; rt->stop = stop; rt->sc_flag = 0; rt->new_target = 0; rt->fr = fr0 ? fr0 : rt->frs; rt->ses = ses0; rt->ses_fr = sfr0; rt->ses_cu = cu0;
        if (co0 && rt->cur_co == co0) { rt->gen_unwind = 0; rt->co_body = 0; rt->co_sync = sinc0; } else js_co_reset(rt);   /* SOMA_183. SOMA_968: un fallo en un evento que lanza una funcion async no la da por terminada */
        if (root) rt->base_try = 0;
        *exc = tb.exc; return -1;
    }
    fn(rt, ud);
    rt->try_top = tb.up; if (root) rt->base_try = 0;
    return 0;
}
struct rep { jv exc; char *out; uint32_t max; };
static void rep_fn(struct jrt *rt, void *u)
{
    struct rep *r = (struct rep *)u; jv e = r->exc; char tmp[300]; tmp[0] = 0;
    if (e.t == JT_OBJ && e.u.o->cls == JC_ERROR) {
        jstr *n = js_tostr(rt, js_get_c(rt, e, "name")), *m = js_tostr(rt, js_get(rt, e, rt->s_message));
        uint32_t k = wu_copy(tmp, n->d, sizeof tmp); if (k + 2 < sizeof tmp) { tmp[k++] = ':'; tmp[k++] = ' '; k += wu_copy(tmp + k, m->d, sizeof tmp - k); }
        jv st = js_get_c(rt, e, "stack");   /* SOMA_347: y donde (las 2 primeras llamadas de la pila) */
        if (st.t == JT_STR) { const char *p = st.u.s->d; int lines = 0, named = 0; uint32_t k0 = k; while (*p && *p != '\n') p++;
            while (*p && k + 1 < sizeof tmp) { if (*p == '\n' && ++lines > 2) break; if (p[0] == ' ' && p[1] == '(') named = 1; tmp[k++] = *p == '\n' ? ' ' : *p; p++; }
            if ((!named && lines < 2) || (rt->sint[0] && e.u.o == rt->sint_e)) k = k0;   /* un unico "at script:1" no aporta nada a (l:N); SOMA_1109: con dos o mas, aunque sean funciones sin nombre, si */
            tmp[k] = 0; }
    } else if (IS_UNDEF(e) && rt->errbuf[0]) wu_copy(tmp, rt->errbuf, sizeof tmp);
    else { jstr *s = e.t == JT_OBJ ? js_inspect(rt, e, 1) : js_tokey(rt, e); wu_copy(tmp, s->d, sizeof tmp); }
    uint32_t k = wu_copy(r->out, "Uncaught ", r->max); k += wu_copy(r->out + k, tmp, r->max - k);
    if (rt->sint[0] && e.t == JT_OBJ && e.u.o == rt->sint_e) { k += wu_copy(r->out + k, rt->sint, r->max - k); rt->sint[0] = 0; }      /* SOMA_1324: la columna y el trozo, que el mensaje ya no lleva */
    if (rt->cur_line > 0 && k + 16 < r->max) { r->out[k++] = ' '; r->out[k++] = '('; r->out[k++] = 'l'; r->out[k++] = ':'; k += (uint32_t)wu_itoa(rt->cur_line, r->out + k);
#ifdef WJS_DEBUG_COL
        if (k + 12 < r->max) { r->out[k++] = ':'; k += (uint32_t)wu_itoa(rt->cur_col, r->out + k); }
#endif
        r->out[k++] = ')'; r->out[k] = 0; }
    if (e.t == JT_OBJ && e.u.o->cls == JC_ERROR) {   /* SOMA 188B: de que script viene (primer marco de la pila) */
        jv st = js_get_c(rt, e, "stack");
        if (st.t == JT_STR) {
            const char *d = st.u.s->d; const char *at = 0; for (const char *q = d; *q; q++) if (q[0] == 'a' && q[1] == 't' && q[2] == ' ') { at = q + 3; break; }
            if (at) { uint32_t n = 0; while (at[n] && at[n] != '\n') n++; const char *b = n > 70 ? at + n - 70 : at; uint32_t bn = n > 70 ? 70 : n;
                if (k + bn + 8 < r->max) { k += wu_copy(r->out + k, " en ", r->max - k); for (uint32_t i = 0; i < bn; i++) r->out[k++] = b[i]; r->out[k] = 0; } }
        }
    }
}
static void report(struct jrt *rt, jv exc)
{
    if (js_error_event(rt, exc, 0, jundef())) return;   /* SOMA_859_WEBS */
    char buf[400]; struct rep r; r.exc = exc; r.out = buf; r.max = sizeof buf; jv e2;
    if (try_call(rt, rep_fn, &r, &e2) != 0) wu_copy(buf, "Uncaught (excepcion no representable)", sizeof buf);
    js_log(rt, 2, buf);
}
/* SOMA_1326_MEMORIA_JS: o[0..7] = js_med, o[8] = KB que usa el JavaScript de esta pagina, o[9] = 1 si va por instrucciones; y se empieza de nuevo. modo: 0 nada, 1 las paginas que se abran desde ahora
 * van por el arbol, 2 por instrucciones */
void wjs_medidas(struct wjs *js, uint32_t o[10], int modo)
{
    memcpy(o, js_med, sizeof js_med); memset(js_med, 0, sizeof js_med); o[8] = js ? js_gc_live(&js->rt) >> 10 : 0; o[9] = (uint32_t)js_modo(modo);
}
struct pcall { struct jrt *rt; void (*fn)(struct jrt *, void *); void *ud; int rc; int nested; };
static void pcall_body(void *p)
{
    struct pcall *c = (struct pcall *)p; jv exc;
    const char *g = c->nested ? c->rt->guion : 0; int gp = c->rt->guion_prof; c->rt->guion = g; const int nido = c->rt->nido; c->rt->nido = c->nested;
    if (!c->nested) { js_gc_paso(c->rt); js_tareas++; c->rt->task_start = web_now_ms(); c->rt->steps = 0; }
    const uint64_t t0 = c->nested ? 0 : web_now_ms();
    if (try_call(c->rt, c->fn, c->ud, &exc) != 0) { report(c->rt, exc); c->rc = -1; }
    if (!c->nested) { const uint32_t ms = (uint32_t)(web_now_ms() - t0); if (ms > 16) js_med[0]++; if (ms > js_med[1]) js_med[1] = ms; }      /* SOMA_1326 */
    c->rt->guion = g; c->rt->guion_prof = gp; c->rt->nido = nido;
}
static int pcall(struct wjs *js, void (*fn)(struct jrt *, void *), void *ud)
{
    struct jrt *rt = &js->rt;
    if (rt->halted && rt->timed_out && js->strikes < 3) { rt->halted = 0; rt->timed_out = 0; rt->errbuf[0] = 0; }
    if (rt->halted) return -1;
    struct pcall c; c.rt = rt; c.fn = fn; c.ud = ud; c.rc = 0; c.nested = rt->in_task != 0;
    js_run_big(rt, pcall_body, &c);
    if (!c.nested) { if (rt->timed_out && !rt->cortada) js->strikes++; rt->cortada = 0; rt->task_start = 0; }
    return c.rc;
}

/* ------------------------------------------------------------ evaluacion */
jv js_eval_string(struct jrt *rt, const char *src, uint32_t len, int *ok)
{
    int line = 0; char msg[160]; if (!rt->fija) src = js_fuente(rt, src, len);
    struct jn *prog = js_parse(rt, src, len, &line, msg, sizeof msg);
    if (!prog) { *ok = 0; return jobjv(js_err_sintaxis(rt, msg, 0, line)); }
    *ok = 1; return js_run_program(rt, prog);
}
struct evargs { const char *src; uint32_t len; const char *name; char *out; uint32_t max; };
static void do_eval(struct jrt *rt, void *u)
{
    struct evargs *e = (struct evargs *)u; int line = 0; char msg[160];
    /* SOMA 188B: si el arbol no cabe, se rechaza antes de empezar en vez de gastar toda la memoria en un arbol a medias.
     * SOMA_850_SCRIPTS_ENORMES: la cuenta era de 64 bytes de monton por byte de fuente, de antes del recolector y con add_var
     * cuadratico; ahora el arbol ocupa 23-33 bytes por byte (vue, react-dom, chart, mermaid) y lo que sobra lo recoge el recolector.
     * Con 64, el modulo base de YouTube (7 MiB) se rechazaba con 206 MiB libres. Si aun asi no cabe, salta el tope del monton. */
    if (e->len > (64u << 10) && (uint64_t)e->len * 8u + js_gc_live(rt) > rt->heap_cap)
        js_throw_err(rt, E_RANGE, "script demasiado grande para la memoria del navegador (%d KiB de fuente, %d MiB libres)", (int)(e->len >> 10), (int)((rt->heap_cap > js_gc_live(rt) ? rt->heap_cap - js_gc_live(rt) : 0) >> 20));
    e->src = js_fuente(rt, e->src, e->len);   /* SOMA_973: quien llama devuelve su memoria al volver y las funciones siguen mirando su texto */
    js_fuente_apunta(rt, e->src, e->len, e->name ? e->name : "script");   /* SOMA_858 */
    struct jn *prog = js_parse(rt, e->src, e->len, &line, msg, sizeof msg);
    if (!prog) js_throw(rt, jobjv(js_err_sintaxis(rt, msg, e->name ? e->name : "script", line)));
    wu_copy(rt->srcname188, e->name ? e->name : "script", sizeof rt->srcname188); rt->cur_src = rt->srcname188;   /* SOMA_188 */
    rt->guion = e->src; rt->guion_prof = rt->depth;          /* SOMA_1109 */
    jv v = js_run_program(rt, prog);
    rt->guion = 0;
    js_run_micro(rt);
    if (e->out) { jstr *s = v.t == JT_STR ? v.u.s : js_inspect(rt, v, 2); wu_copy(e->out, s->d, e->max); }
}

/* ------------------------------------------------------------ API publica */
struct wjs *wjs_new(struct wdoc *doc, const struct wjs_host *host)
{
    struct wjs *js = (struct wjs *)kmalloc((uint32_t)sizeof *js);
    if (!js) return 0;
    memset(js, 0, sizeof *js);
    struct jrt *rt = &js->rt;
    rt->js = js; rt->host = host; rt->doc = doc; rt->ingles = host && host->ua && wu_startsi(host->ua, "Mozilla"); rt->heap_cap = web_js_heap_big();   /* SOMA 188B: proporcional al monton tambien en equipos pequenos */
#if defined(WEB_HOST_TEST)
    { extern char *getenv(const char *); const char *hc = getenv("HL_HEAP_MB"); if (hc) rt->heap_cap = (uint32_t)wu_atoi(hc) << 20; }
#endif
    rt->step_limit = 512;
    rt->sstack = (char *)kmalloc(WJS_SSTACK);
    if (!rt->sstack) { kfree(js); return 0; }
    rt->stop = rt->sstack; rt->send = rt->sstack + WJS_SSTACK;
    rt->gc_root_lo = (const char *)js; rt->gc_root_hi = (const char *)js + sizeof *js; rt->gc_sstack_size = WJS_SSTACK;   /* SOMA 189: raices del recolector */
    struct evargs none; memset(&none, 0, sizeof none);
    struct pcall c; c.rt = rt; c.fn = 0; c.ud = 0; c.rc = 0; c.nested = 0;
    /* js_lib_init y js_dom_init se ejecutan ya en la pila grande y con marco de excepcion */
    extern void wjs_init_body(struct jrt *rt, void *ud);
    c.fn = wjs_init_body;
    js_run_big(rt, pcall_body, &c);
    if (c.rc || rt->halted) { wjs_free(js); return 0; }
    return js;
}
void wjs_init_body(struct jrt *rt, void *ud)
{
    (void)ud;
    rt->fija = 1;                                                       /* SOMA_973: el codigo de aqui dentro esta en el programa: no hay que copiarlo */
    js_lib_init(rt);
    if (rt->doc) js_dom_init(rt);
    rt->fija = 0;
}
void wjs_free(struct wjs *js)
{
    if (!js) return;
    struct jrt *rt = &js->rt;
    js_worker_free_all(rt);   /* SOMA_840_WEB_WORKERS: sus workers primero (viven fuera del arena) */
    js_atomics_olvida(rt); js_sab_suelta_todo(rt);   /* SOMA_841_HILOS: sus esperas y sus bloques compartidos */
    js_co_free_all(rt);   /* SOMA_183: pilas de las corrutinas (viven fuera del arena) */
    js_dom_rangos_fuera(rt); js_dom_env_fuera(rt); rt->al_marcar = 0;
    wa_free_all(&rt->ar); js_gc_free_all(rt);
    if (rt->sstack) kfree(rt->sstack);
    if (rt->big_stack) kfree(rt->big_stack);
    js_bc_suelta(rt); kfree(js);
}
char *js_dom_script_utf8(struct jrt *rt, const char *s, uint32_t n, uint32_t *k);
int wjs_eval(struct wjs *js, const char *src, uint32_t len, const char *name)
{
    char *u8 = js_dom_script_utf8(&js->rt, src, len, &len); if (u8) src = u8;
    struct evargs e; e.src = src; e.len = len; e.name = name; e.out = 0; e.max = 0;
    /* SOMA_856_YOUTUBE_ARRANCA: un script de varios MiB tarda en ejecutarse su codigo de arranque mas que uno normal: 12 s y 6 s mas por MiB
     * (el modulo de YouTube, 9,5 MiB, son unos 3 s en un portatil y mas de 12 en QEMU). Los bucles sin fin se siguen cortando */
    struct jrt *rt = &js->rt; uint32_t antes = rt->task_ms;
    if (!antes && len > (1u << 20)) rt->task_ms = 12000u + (len >> 20) * 6000u;
    int r = pcall(js, do_eval, &e); if (u8) kfree(u8);
    rt->task_ms = antes;
    return r;
}
int wjs_eval_str(struct wjs *js, const char *src, char *out, uint32_t max)
{
    struct evargs e; e.src = src; e.len = wu_strlen(src); e.name = "consola"; e.out = out; e.max = max;
    if (max) out[0] = 0;
    return pcall(js, do_eval, &e);
}
int wjs_call_in(struct wjs *js, void (*fn)(struct jrt *, void *), void *ud) { return pcall(js, fn, ud); }   /* SOMA_840_WEB_WORKERS */
struct pumpargs { int ran, next; };
static void do_pump(struct jrt *rt, void *u)
{
    struct pumpargs *p = (struct pumpargs *)u;
    if (rt->nsab) js_atomics_pump(rt);                       /* SOMA_841_HILOS: los waitAsync despiertos o vencidos */
    p->next = js_pump_timers(rt, &p->ran);
    if (rt->nsab && js_atomics_hay(rt) && (p->next < 0 || p->next > 5)) p->next = 5;   /* alguien puede hacer notify: volver pronto */
}
int wjs_pump(struct wjs *js, uint64_t now_ms, int *ran)
{
    (void)now_ms; struct pumpargs p; p.ran = 0; p.next = -1;
    if (pcall(js, do_pump, &p) != 0 && js->rt.halted) return -1;
    if (js->rt.wk_list) p.next = js_worker_pump(&js->rt, now_ms, p.next, &p.ran);   /* SOMA_840_WEB_WORKERS: fuera de la tarea de la pagina */
    if (ran) *ran = p.ran;
    return p.next;
}
/* SOMA_274_JS: acceso al interprete para que un programa anfitrion (jsrun) registre sus propias funciones nativas */
struct jrt *wjs_rt(struct wjs *js) { return &js->rt; }
int wjs_has_timers(struct wjs *js) { return js->rt.timers != 0 || js->rt.mhead != 0 || js->rt.wk_list != 0; }
struct dispargs { struct wnode *t; const char *type; int x, y, key, mods; const char *keystr; int res; };
static void do_dispatch(struct jrt *rt, void *u) { struct dispargs *d = (struct dispargs *)u; d->res = js_dom_dispatch(rt, d->t, d->type, d->x, d->y, d->key, d->keystr, d->mods); js_run_micro(rt); }
int wjs_dispatch(struct wjs *js, struct wnode *target, const char *type, int x, int y, int key, const char *keystr, int mods)
{
    struct dispargs d; d.t = target; d.type = type; d.x = x; d.y = y; d.key = key; d.keystr = keystr; d.mods = mods; d.res = 0;
    pcall(js, do_dispatch, &d); return d.res;
}
/* SOMA_960_FETCH: algo de la peticion `id` para el JavaScript (web_red.inc) */
struct redargs { int id, clase, num; const char *a, *b; uint32_t an; };
static void do_red(struct jrt *rt, void *u) { struct redargs *r = (struct redargs *)u; (void)js_dom_red_ev(rt, r->id, r->clase, r->num, r->a, r->an, r->b); if (!rt->in_task || rt->task_start) js_run_micro(rt); }
int wjs_ocupado(struct wjs *js) { return js && js->rt.in_task; }
int wjs_red_ev(struct wjs *js, int id, int clase, int num, const char *a, uint32_t an, const char *b)
{
    struct redargs r = { id, clase, num, a, b, an };
    return js && js->rt.doc ? pcall(js, do_red, &r) : -1;
}
static void do_cuadro(struct jrt *rt, void *u) { js_dom_cuadro(rt, *(int *)u); js_run_micro(rt); }   /* SOMA_962_VISTA */
struct edita { int que, key, mods, r; struct wnode *n; const char *txt; char **out; };   /* SOMA_969_EDITAR */
static void do_edita(struct jrt *rt, void *u) { struct edita *e = (struct edita *)u; e->r = js_dom_edita(rt, e->que, e->n, e->key, e->txt, e->mods, e->out); if (!rt->cur_co) js_run_micro(rt); }
int wjs_edita(struct wjs *js, int que, struct wnode *n, int key, const char *txt, int mods, char **out) { struct edita e = { que, key, mods, 0, n, txt, out }; if (js && js->rt.doc) (void)pcall(js, do_edita, &e); return e.r; }
int wjs_oye(struct wjs *js, const struct wnode *n, const char *tipo) { return js && js->rt.doc && !js->rt.in_task && js_dom_oye(&js->rt, n, tipo); }
int wjs_escucha(struct wjs *js, const char *tipo) { return js && js->rt.doc && !js->rt.in_task && js_dom_escucha(&js->rt, tipo); }
void wjs_conmuta(struct wjs *js, struct wnode *d) { (void)wjs_edita(js, 6, d, 0, 0, 0, 0); }   /* SOMA_972 */
void wjs_envia(struct wjs *js, struct wnode *boton) { if (js) js->rt.envia = boton; }
void wjs_raton(struct wjs *js, struct wnode *rel, int botones, int detalle, int mvx, int mvy, int dx, int dy)
{
    struct jrt *r = &js->rt; r->rat.rel = rel; r->rat.bot = botones; r->rat.det = detalle; r->rat.mvx = mvx; r->rat.mvy = mvy; r->rat.dx = dx; r->rat.dy = dy; r->rat.hay = 1;
}
struct medioargs { struct wnode *n; int que; int64_t v[5]; const char *txt; };   /* SOMA_1032_VIDEO */
static void do_medio(struct jrt *rt, void *u) { struct medioargs *m = (struct medioargs *)u; js_dom_medio_ev(rt, m->n, m->que, m->v, m->txt); if (!rt->in_task || rt->task_start) js_run_micro(rt); }
void wjs_medio_ev(struct wjs *js, struct wnode *n, int que, int64_t a, int64_t b, int64_t c, int64_t d, int64_t e, const char *txt) { struct medioargs m = { n, que, { a, b, c, d, e }, txt }; if (js && js->rt.doc) (void)pcall(js, do_medio, &m); }
void wjs_cuadro(struct wjs *js, int que) { if (js && js->rt.doc) (void)pcall(js, do_cuadro, &que); }
static void do_load(struct jrt *rt, void *u) { js_dom_fire_load(rt, *(int *)u); js_run_micro(rt); }
void wjs_fire_load(struct wjs *js, int que) { pcall(js, do_load, &que); }
static void do_ready(struct jrt *rt, void *u) { js_dom_set_ready(rt, (const char *)u); js_run_micro(rt); }
void wjs_set_ready(struct wjs *js, const char *st) { pcall(js, do_ready, (void *)st); }   /* SOMA_347_NAVEGADOR_DEFER */
int wjs_heap_used(struct wjs *js) { uint32_t t = js_heap_total(&js->rt); return t > 0x7FFFFFFFu ? 0x7FFFFFFF : (int)t; }
int wjs_halted(struct wjs *js) { return js->rt.halted; }
uint32_t wjs_formas(struct wjs *js) { return js->rt.nformas; }
#if defined(BANCO_PILAS)
static void censo_fn(struct jrt *rt, void *u) { extern void js_gc_censo(struct jrt *); (void)u; js_gc_censo(rt); }
void wjs_censo(struct wjs *js) { pcall(js, censo_fn, 0); }
#endif
void wjs_gc_stats(struct wjs *js, uint32_t *collections, uint32_t *live_bytes) { if (collections) *collections = js_gc_count(&js->rt); if (live_bytes) *live_bytes = js_gc_live(&js->rt); }   /* SOMA 189 */
void wjs_gc_pausas(struct wjs *js, uint32_t o[6]) { js_gc_pausas(&js->rt, o); }   /* SOMA_1311 */
void wjs_set_url(struct wjs *js, const char *url) { if (js->rt.doc && js->rt.dom) js_dom_set_url(&js->rt, url); }
void wjs_escribe_fin(struct wjs *js, struct wdoc *d, struct wnode *s) { if (d->tras == s && js->rt.doc == d) pcall(js, js_escribe_tras, s); wd_escribe_fin(d); }      /* SOMA_1331 */
void wjs_set_script(struct wjs *js, struct wnode *n) { if (js->rt.doc) js_dom_set_script(&js->rt, n); }
struct blobd { const char *u; struct wb *o; int ok; };
static void do_blob(struct jrt *rt, void *ud)
{
    struct blobd *b = (struct blobd *)ud; jv f = js_get_c(rt, jobjv(rt->global), "__blobDatos"); if (!js_is_callable(f)) return;
    jv a = jstrv(js_str_cstr(rt, b->u)), r = js_call(rt, f, jobjv(rt->global), &a, 1); if (r.t != JT_STR) return;
    jstr *s = js_tostr(rt, r); wb_addn(b->o, s->d, s->len); b->ok = !b->o->err;
}
int wjs_blob(struct wjs *js, const char *url, struct wb *o) { struct blobd b = { url, o, 0 }; if (js && js->rt.doc) (void)pcall(js, do_blob, &b); return b.ok; }
int wjs_hoja(struct wjs *js, struct wnode *n, struct wb *o) { return js && js->rt.doc ? js_dom_hoja(&js->rt, n, o) : 0; }
static void do_ocio(struct jrt *rt, void *u) { (void)u; js_gc_ocio(rt); }
void wjs_ocio(struct wjs *js) { pcall(js, do_ocio, 0); }
void wjs_protege(struct wjs *js) { if (js && js->rt.doc) js_dom_protege(&js->rt); }   /* SOMA_980 */

#if defined(WEB_HOST_TEST)
/* SOMA_1030: para el banco (BANCO_PERFIL_JS, perfil_js.py): la funcion de JavaScript en marcha, desde una senal: solo lee. d: 0 la de dentro, 1 quien la llamo... */
const char *wjs_donde(struct wjs *js, int d) { if (!js) return 0; int k = js->rt.depth - 1 - d; if (k < 0 || k >= JS_TRAZA) return 0; return js->rt.fsrc[k] ? js->rt.fsrc[k] : js->rt.fstk[k] ? js->rt.fstk[k]->d : "(propia)"; }
#endif
