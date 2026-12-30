/* SOMA_840_WEB_WORKERS: Web Workers (Worker dedicado) y structuredClone de verdad.
 *
 * Un worker es otro motor JS (otra struct wjs, con su propio arena) sin documento visible: window y document no existen, self es el
 * objeto global, y estan postMessage, onmessage, close e importScripts. Lo crea y lo mueve la pagina: wjs_pump de la pagina, al
 * acabar lo suyo, entrega los mensajes pendientes en las dos direcciones y bombea los temporizadores de cada worker (que puede
 * tener sus propios workers). Todo va en el mismo hilo: un worker que calcula mucho rato no bloquea la ventana (el interprete cede
 * con web_yield) pero si retrasa el JS de la pagina hasta que acaba su tarea. Una tarea de un worker puede durar mas que una de la
 * pagina (WK_TASK_MS) porque para eso esta.
 *
 * Los mensajes cruzan como texto + buffers: el prelude (WK_PRELUDE) serializa con el algoritmo de clonado estructurado (ciclos,
 * Map, Set, Date, RegExp, BigInt, -0, NaN, ArrayBuffer y vistas, Blob/File, errores, WebAssembly.Module) a un JSON con
 * referencias y una lista de ArrayBuffer; aqui se copian los bytes (kmalloc, fuera de los dos arenas) y en el otro lado se
 * rehacen. Los ArrayBuffer de la lista de transferencia quedan separados en el origen, como en un navegador. */
#include "web_js_i.h"
#include "web_net.h"
#define ARG(i) ((i) < argc ? args[i] : jundef())

#define WK_MAX 8                     /* workers vivos por pagina (y por worker) */
#define WK_COLA_MAX (64u << 20)      /* bytes en cola hacia un lado: mas es un bucle que no consume */
#define WK_TASK_MS 60000u

struct wkmsg { struct wkmsg *next; char *j; uint32_t jn, nb; uint8_t **b; uint32_t *bl; uint8_t error; uint32_t nsh; struct wshared **sh; };   /* SOMA_841: sh = SharedArrayBuffer (compartidos, no copiados) */
struct wkcola { struct wkmsg *ini, *fin; uint32_t bytes; };
enum { WK_ESPERA = 0, WK_LISTO, WK_CERRADO };
struct wkr {
    struct wkr *next; uint32_t id; int estado, quiere_cerrar;
    struct wjs *padre, *hijo; struct wdoc *doc; struct wjs_host host;
    char url[WN_URL_MAX + 64], *nombre; char *src;      /* SOMA_1008: enteros: msn.com le pasa los ajustes al worker detras de la # */ uint32_t srcn;
    struct wkcola a_hijo, a_padre;
};

/* ------------------------------------------------------------ colas */
static void msg_libera(struct wkmsg *m)
{
    if (!m) return;
    for (uint32_t i = 0; i < m->nb; i++) if (m->b[i]) kfree(m->b[i]);
    for (uint32_t i = 0; i < m->nsh; i++) js_sab_suelta(m->sh[i]);
    if (m->sh) kfree(m->sh);
    if (m->b) kfree(m->b);
    if (m->bl) kfree(m->bl);
    if (m->j) kfree(m->j);
    kfree(m);
}
static void cola_vacia(struct wkcola *c) { struct wkmsg *m = c->ini; while (m) { struct wkmsg *n = m->next; msg_libera(m); m = n; } c->ini = c->fin = 0; c->bytes = 0; }
static void cola_pon(struct wkcola *c, struct wkmsg *m) { m->next = 0; if (c->fin) c->fin->next = m; else c->ini = m; c->fin = m; c->bytes += m->jn; for (uint32_t i = 0; i < m->nb; i++) c->bytes += m->bl[i]; }
static struct wkmsg *cola_saca(struct wkcola *c)
{
    struct wkmsg *m = c->ini; if (!m) return 0;
    c->ini = m->next; if (!c->ini) c->fin = 0;
    uint32_t t = m->jn; for (uint32_t i = 0; i < m->nb; i++) t += m->bl[i];
    c->bytes = c->bytes > t ? c->bytes - t : 0;
    return m;
}
/* copia (texto, [ArrayBuffer...]) de JS a un mensaje fuera del arena */
static struct wkmsg *msg_de_js(struct jrt *rt, jv texto, jv bufs, jv sabs)
{
    jstr *s = js_tostr(rt, texto);
    uint32_t nb = 0;
    if (bufs.t == JT_OBJ && bufs.u.o->cls == JC_ARRAY) nb = bufs.u.o->alen;
    if (nb > 100000) js_throw_err(rt, E_RANGE, "postMessage: demasiados buffers");
    struct wkmsg *m = (struct wkmsg *)kmalloc(sizeof *m);
    if (!m) js_throw_err(rt, E_RANGE, "postMessage: sin memoria");
    memset(m, 0, sizeof *m);
    m->j = (char *)kmalloc(s->len + 1); m->jn = s->len;
    if (nb) { m->b = (uint8_t **)kmalloc(nb * sizeof *m->b); m->bl = (uint32_t *)kmalloc(nb * sizeof *m->bl); }
    if (!m->j || (nb && (!m->b || !m->bl))) { msg_libera(m); js_throw_err(rt, E_RANGE, "postMessage: sin memoria"); }
    memcpy(m->j, s->d, s->len); m->j[s->len] = 0;
    if (nb) { memset(m->b, 0, nb * sizeof *m->b); memset(m->bl, 0, nb * sizeof *m->bl); }
    m->nb = nb;
    for (uint32_t i = 0; i < nb; i++) {
        const uint8_t *p; uint32_t n;
        if (!js_bin_bytes(bufs.u.o->el[i], &p, &n)) { msg_libera(m); js_throw_err(rt, E_TYPE, "postMessage: buffer no valido"); }
        m->b[i] = (uint8_t *)kmalloc(n ? n : 1); m->bl[i] = n;
        if (!m->b[i]) { msg_libera(m); js_throw_err(rt, E_RANGE, "postMessage: sin memoria"); }
        if (n) memcpy(m->b[i], p, n);
    }
    uint32_t ns = sabs.t == JT_OBJ && sabs.u.o->cls == JC_ARRAY ? sabs.u.o->alen : 0;   /* SOMA_841: los compartidos van por referencia */
    if (ns) {
        m->sh = (struct wshared **)kmalloc(ns * sizeof *m->sh); if (!m->sh) { msg_libera(m); js_throw_err(rt, E_RANGE, "postMessage: sin memoria"); }
        for (uint32_t i = 0; i < ns; i++) {
            jv v = sabs.u.o->el[i];
            struct jbuf *jb = v.t == JT_OBJ && v.u.o->cls == JC_ABUF ? (struct jbuf *)v.u.o->u.host.p : 0;
            if (!jb || !jb->blk) { msg_libera(m); js_throw_err(rt, E_TYPE, "postMessage: SharedArrayBuffer no valido"); }
            m->sh[i] = jb->blk; jb->blk->refs++; m->nsh = i + 1;   /* el mensaje retiene el bloque hasta entregarse */
        }
    }
    return m;
}
static struct wkmsg *msg_error(const char *txt)
{
    struct wkmsg *m = (struct wkmsg *)kmalloc(sizeof *m); if (!m) return 0;
    memset(m, 0, sizeof *m); uint32_t n = wu_strlen(txt);
    m->j = (char *)kmalloc(n + 1); if (!m->j) { kfree(m); return 0; }
    memcpy(m->j, txt, n + 1); m->jn = n; m->error = 1;
    return m;
}

/* ------------------------------------------------------------ la lista de cada motor */
static struct wkr *wk_busca(struct jrt *rt, uint32_t id) { for (struct wkr *w = rt->wk_list; w; w = w->next) if (w->id == id) return w; return 0; }
static int wh_red(void *ud, int op, int id, const struct wjs_red *q);
static void wk_libera(struct wkr *w)
{
    if (w->hijo) { struct wjs_red q; memset(&q, 0, sizeof q); q.para = w->hijo; (void)wh_red(w, 9, 0, &q); wjs_free(w->hijo); w->hijo = 0; }
    if (w->doc) { wd_free(w->doc); w->doc = 0; }
    cola_vacia(&w->a_hijo); cola_vacia(&w->a_padre);
    if (w->src) { kfree(w->src); w->src = 0; }
    if (w->nombre) kfree(w->nombre);
    kfree(w);
}
void js_worker_free_all(struct jrt *rt)
{
    struct wkr *w = rt->wk_list; rt->wk_list = 0;
    while (w) { struct wkr *n = w->next; wk_libera(w); w = n; }
}

/* ------------------------------------------------------------ el anfitrion de un worker: lo de la pagina que tiene sentido */
static const struct wjs_host *ph(void *ud) { return ((struct wkr *)ud)->padre ? wjs_rt(((struct wkr *)ud)->padre)->host : 0; }
static void wh_log(void *ud, int level, const char *msg)
{
    struct wkr *w = (struct wkr *)ud; const struct wjs_host *h = ph(ud);
    char b[400]; uint32_t k = wu_copy(b, "[worker] ", sizeof b); wu_copy(b + k, msg, sizeof b - k);
    if (h && h->log) h->log(h->ud, level, b);
    /* un error sin atrapar del worker es un evento error en el objeto Worker de la pagina */
    if (level == 2 && msg[0] == 'U' && wu_starts(msg, "Uncaught") && w->a_padre.bytes < WK_COLA_MAX) { struct wkmsg *m = msg_error(msg); if (m) cola_pon(&w->a_padre, m); }
}
static void wh_dirty(void *ud, int what) { (void)ud; (void)what; }
/* SOMA_971: el texto de un blob: de esta pagina o, desde un worker, de quien lo creo (lo que hay que liberar con kfree; 0 = no esta) */
struct pideblob { const char *u; char *t; uint32_t n; };
static void do_blob(struct jrt *rt, void *ud)
{
    struct pideblob *b = (struct pideblob *)ud; jv f = js_get_c(rt, jobjv(rt->global), "__blobTexto"); if (!js_is_callable(f)) return;
    jv a = jstrv(js_str_cstr(rt, b->u)), r = js_call(rt, f, jundef(), &a, 1); if (r.t != JT_STR) return;
    b->t = (char *)kmalloc(r.u.s->len + 1); if (b->t) { memcpy(b->t, r.u.s->d, r.u.s->len); b->t[r.u.s->len] = 0; b->n = r.u.s->len; }
}
char *js_blob_texto(struct jrt *rt, const char *u, uint32_t *n)
{
    struct pideblob b = { u, 0, 0 }; do_blob(rt, &b);
    for (struct jrt *r = rt; !b.t && r->wk_yo && r->wk_yo->padre; ) { r = wjs_rt(r->wk_yo->padre); (void)wjs_call_in(r->js, do_blob, &b); }
    *n = b.n; return b.t;
}
static int wh_fetch(void *ud, const char *method, const char *url, const char *body, uint32_t blen, const char *req_ctype,
                    int with_cred, int *status, char **out, uint32_t *outlen, char *ctype, uint32_t ctmax)
{
    const struct wjs_host *h = ph(ud);
    if (!h || !h->fetch) return -1;
    return h->fetch(h->ud, method, url, body, blen, req_ctype, with_cred, status, out, outlen, ctype, ctmax);
}
/* SOMA_1032_VIDEO: la red de un worker, sin esperas, como la de la pagina: la lleva ella (web_red.inc) y le entrega al worker lo suyo. Antes cada fetch de un
 * worker paraba la pagina entera hasta tener la respuesta: los reproductores de video (twitch.tv, hls.js) la piden siempre desde uno */
static int wh_red(void *ud, int op, int id, const struct wjs_red *q) { const struct wjs_host *h = ph(ud); return h && h->red ? h->red(h->ud, op, id, q) : -1; }
static const char *wh_get_cookie(void *ud, char *buf, uint32_t max) { (void)ud; if (max) buf[0] = 0; return buf; }   /* sin document.cookie */
static void wh_set_cookie(void *ud, const char *c) { (void)ud; (void)c; }
static const char *wh_storage(void *ud, int local, const char *key, const char *val, int op) { (void)ud; (void)local; (void)key; (void)val; (void)op; return 0; }
static void wh_rect(void *ud, struct wnode *n, int *x, int *y, int *w, int *h) { (void)ud; (void)n; *x = *y = *w = *h = 0; }
static void wh_viewport(void *ud, int *w, int *h, int *sx, int *sy) { (void)ud; *w = *h = *sx = *sy = 0; }
static int wh_computed(void *ud, struct wnode *n, const char *prop, char *out, uint32_t max) { (void)ud; (void)n; (void)prop; if (max) out[0] = 0; return 0; }
static int wh_img_info(void *ud, struct wnode *img, int *w, int *h) { (void)ud; (void)img; *w = *h = 0; return 0; }

/* ------------------------------------------------------------ __wk: lo nativo */
enum { K_NUEVO, K_FUENTE, K_ENVIAR, K_CERRAR, K_CARGAR, K_SAB };
static jv wk_op(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    (void)thisv;
    switch (magic) {
    case K_NUEVO: {                                                  /* nuevo(url absoluta, nombre) -> id */
        uint32_t vivos = 0; for (struct wkr *w = rt->wk_list; w; w = w->next) if (w->estado != WK_CERRADO) vivos++;
        if (vivos >= WK_MAX) js_throw_err(rt, E_RANGE, "Worker: como mucho %d workers a la vez por pagina", WK_MAX);
        struct wkr *w = (struct wkr *)kmalloc(sizeof *w); if (!w) js_throw_err(rt, E_RANGE, "Worker: sin memoria");
        memset(w, 0, sizeof *w);
        w->id = ++rt->wk_next; w->padre = rt->js;
        wu_copy(w->url, js_tostr(rt, ARG(0))->d, sizeof w->url); { jstr *nm = js_tostr(rt, ARG(1)); if (nm->len && (w->nombre = (char *)kmalloc(nm->len + 1))) { memcpy(w->nombre, nm->d, nm->len); w->nombre[nm->len] = 0; } }
        w->next = rt->wk_list; rt->wk_list = w;
        return jnum(f64_from_i64(w->id));
    }
    case K_FUENTE: {                                                 /* fuente(id, codigo): ya se puede arrancar */
        struct wkr *w = wk_busca(rt, (uint32_t)f64_to_i32(js_tonum(rt, ARG(0)))); if (!w || w->estado != WK_ESPERA || w->src) return jundef();
        jstr *s = js_tostr(rt, ARG(1)); w->src = (char *)kmalloc(s->len + 1); if (!w->src) js_throw_err(rt, E_RANGE, "Worker: sin memoria");
        memcpy(w->src, s->d, s->len); w->src[s->len] = 0; w->srcn = s->len;
        return jundef();
    }
    case K_ENVIAR: {                                                 /* enviar(id, texto, [buffers]); id 0 = desde el worker a su pagina */
        uint32_t id = (uint32_t)f64_to_i32(js_tonum(rt, ARG(0)));
        struct wkr *w = id ? wk_busca(rt, id) : rt->wk_yo; struct wkcola *c;
        if (!w || w->estado == WK_CERRADO) return jundef();          /* a un worker terminado: se pierde, como en un navegador */
        c = id ? &w->a_hijo : &w->a_padre;
        if (c->bytes > WK_COLA_MAX) js_throw_err(rt, E_RANGE, "postMessage: la cola de mensajes del worker esta llena");
        cola_pon(c, msg_de_js(rt, ARG(1), ARG(2), ARG(3)));
        return jundef();
    }
    case K_CERRAR: {                                                 /* cerrar(id): terminate() desde la pagina; cerrar(0): close() del worker */
        uint32_t id = (uint32_t)f64_to_i32(js_tonum(rt, ARG(0)));
        struct wkr *w = id ? wk_busca(rt, id) : rt->wk_yo; if (!w) return jundef();
        if (id) { w->estado = WK_CERRADO; cola_vacia(&w->a_hijo); cola_vacia(&w->a_padre); } else w->quiere_cerrar = 1;
        return jundef();
    }
    case K_SAB: {                                                    /* sab(x): otro SharedArrayBuffer sobre la misma memoria (structuredClone) */
        jv v = ARG(0); struct jbuf *jb = v.t == JT_OBJ && v.u.o->cls == JC_ABUF ? (struct jbuf *)v.u.o->u.host.p : 0;
        if (!jb || !jb->blk) js_throw_err(rt, E_TYPE, "se esperaba un SharedArrayBuffer");
        return jobjv(js_sab_objeto(rt, jb->blk, jb->len));
    }
    case K_CARGAR: {                                                 /* cargar(url): importScripts, sincrono */
        const struct wjs_host *h = rt->host; if (!h || !h->fetch) js_throw_err(rt, E_ERROR, "importScripts: sin red");
        /* SOMA_1008: es un script, no un dato: puede ser de otro sitio sin que este lo permita aparte (reCAPTCHA los trae de gstatic.com). A cambio no se devuelve su
         * texto: se ejecuta aqui y tiene que venir como JavaScript */
        int st = 200, r = 0; char *o = 0; uint32_t on = 0; char ct[80]; ct[0] = 0;
        jstr *u = js_tostr(rt, ARG(0));
        if (wu_starts(u->d, "blob:")) { if (!(o = js_blob_texto(rt, u->d, &on))) r = -1; }
        else r = h->fetch(h->ud, "GET", u->d, 0, 0, 0, 2, &st, &o, &on, ct, sizeof ct);
        if (r == 0 && ct[0] && !wu_findi(ct, "script") && !wu_startsi(u->d, "data:")) r = -1;
        if (r != 0 || st < 200 || st >= 300) { if (o) kfree(o); jobj *e = js_make_error(rt, E_ERROR, "importScripts: no se pudo cargar"); js_put(rt, jobjv(e), js_intern_c(rt, "name"), jstrv(js_intern_c(rt, "NetworkError"))); js_throw(rt, jobjv(e)); }
        const char *src = js_fuente(rt, o ? o : "", on); if (o) kfree(o);
        js_fuente_apunta(rt, src, on, u->d);
        int ok; jv v = js_eval_string(rt, src, on, &ok); if (!ok) js_throw_err(rt, E_SYNTAX, "%s", v.t == JT_STR ? v.u.s->d : "importScripts");
        return jundef();
    }
    }
    return jundef();
}
void js_worker_init(struct jrt *rt)
{
    js_atomics_init(rt);                                             /* SOMA_841_HILOS */
    static const char *const N[] = { "nuevo", "fuente", "enviar", "cerrar", "cargar", "sab" };
    jobj *o = js_obj_new(rt, rt->p_object);
    for (int i = 0; i <= K_SAB; i++) js_method(rt, o, N[i], wk_op, 4, i);
    js_def(rt, rt->global, js_intern_c(rt, "__wk"), jobjv(o), 0);
}

/* ------------------------------------------------------------ bombeo (desde wjs_pump de quien los creo) */
struct entrega { uint32_t id; struct wkmsg *m; };
static void do_entrega(struct jrt *rt, void *u)
{
    struct entrega *e = (struct entrega *)u; struct wkmsg *m = e->m;
    jv f = js_get_c(rt, jobjv(rt->global), "__wkEntrega"); if (!js_is_callable(f)) return;
    jobj *bs = js_arr_new(rt, m->nb);
    for (uint32_t i = 0; i < m->nb; i++) {
        jobj *ab = js_bin_buffer_new(rt, m->bl[i]);
        if (m->bl[i]) memcpy(((struct jbuf *)ab->u.host.p)->d, m->b[i], m->bl[i]);
        js_arr_push(rt, bs, jobjv(ab));
    }
    jobj *ss = js_arr_new(rt, m->nsh);
    for (uint32_t i = 0; i < m->nsh; i++) js_arr_push(rt, ss, jobjv(js_sab_objeto(rt, m->sh[i], m->sh[i]->len)));
    jv a[5] = { jnum(f64_from_i64(e->id)), jstrv(js_str_new(rt, m->j, m->jn)), jobjv(bs), jbool(m->error), jobjv(ss) };
    js_call(rt, f, jundef(), a, 5);
    js_run_micro(rt);
}
static const char WK_GLOBAL[] =
    "(function (g) {\n"
    "  var W = g.__wk; try { delete g.__wk; } catch (e) {}\n"
    "  Object.defineProperty(g, '__wk', { value: W, enumerable: false, configurable: true, writable: false });\n"
    "  var quita = ['window', 'document', 'localStorage', 'sessionStorage', 'alert', 'confirm', 'prompt', 'open', 'print', 'frames', 'parent', 'top', 'opener'];\n"
    "  for (var i = 0; i < quita.length; i++) { try { delete g[quita[i]]; } catch (e) {} if (g[quita[i]] !== undefined) try { Object.defineProperty(g, quita[i], { value: undefined, configurable: true, writable: true }); } catch (e) {} }\n"
    "  function WorkerGlobalScope() { throw new TypeError('Illegal constructor'); }\n"
    "  function DedicatedWorkerGlobalScope() { throw new TypeError('Illegal constructor'); }\n"
    "  var P = Object.getPrototypeOf(g) || Object.prototype; WorkerGlobalScope.prototype = P; DedicatedWorkerGlobalScope.prototype = P;\n"
    "  g.WorkerGlobalScope = WorkerGlobalScope; g.DedicatedWorkerGlobalScope = DedicatedWorkerGlobalScope;\n"
    "  g.self = g; g.name = g.__wkNombre || ''; try { delete g.__wkNombre; } catch (e) {}\n"
    "  g.onmessage = null; g.onmessageerror = null; g.onerror = null;\n"
    "  g.postMessage = function (d, t) { var m = g.__clonado.ser(d, t); W.enviar(0, g.__clonado.conPuertos(m, 0), m.b, m.s); g.__clonado.separa(m); g.__clonado.tras(); };   /* SOMA_858 */\n"
    "  g.close = function () { W.cerrar(0); };\n"
    "  g.importScripts = function () {\n"
    "    for (var i = 0; i < arguments.length; i++) {\n"
    "      var u = String(arguments[i]);\n"
    "      W.cargar(/^(data|blob):/.test(u) ? u : new URL(u, g.location.href).href);\n"
    "    }\n"
    "  };\n"
    "})(this);\n";

static void do_nombre(struct jrt *rt, void *u) { const char *n = (const char *)u; js_put(rt, jobjv(rt->global), js_intern_c(rt, "__wkNombre"), jstrv(js_str_new(rt, n, wu_strlen(n)))); }
static void wk_arranca(struct jrt *rt, struct wkr *w)
{
    (void)rt;
    /* SOMA_986: solo lo que un worker sabe hacer. Antes se copiaba todo lo del padre y se quitaba parte: lo que se fue anadiendo despues (red, ventanas,
     * medidas...) recibia el worker creyendo que era la pagina y leia memoria ajena (monaco) */
    memset(&w->host, 0, sizeof w->host); w->host.ua = wjs_rt(w->padre)->host->ua;
    w->host.ud = w; w->host.log = wh_log; w->host.dirty = wh_dirty; w->host.fetch = wh_fetch; if (ph(w) && ph(w)->red) w->host.red = wh_red;
    w->host.get_cookie = wh_get_cookie; w->host.set_cookie = wh_set_cookie; w->host.storage = wh_storage;
    w->host.layout_rect = wh_rect; w->host.viewport = wh_viewport; w->host.computed = wh_computed; w->host.img_info = wh_img_info;
    w->host.url = w->url;
    static const char H[] = "<!doctype html><html><head></head><body></body></html>";
    w->doc = wd_new(); if (w->doc) wd_parse(w->doc, H, sizeof H - 1);
    w->hijo = w->doc ? wjs_new(w->doc, &w->host) : 0;
    if (!w->hijo) { w->estado = WK_CERRADO; struct wkmsg *m = msg_error("Worker: no se pudo crear (sin memoria)"); if (m) cola_pon(&w->a_padre, m); return; }
    struct jrt *hr = wjs_rt(w->hijo); hr->wk_yo = w; hr->task_ms = WK_TASK_MS;
    if (w->nombre) (void)wjs_call_in(w->hijo, do_nombre, w->nombre);
    (void)wjs_eval(w->hijo, WK_GLOBAL, sizeof WK_GLOBAL - 1, "worker");
    w->estado = WK_LISTO;
    (void)wjs_eval(w->hijo, w->src, w->srcn, w->url);
    kfree(w->src); w->src = 0; w->srcn = 0;
}
/* entrega lo pendiente y bombea cada worker de rt. Devuelve el proximo plazo (ms, -1 nada) combinado con next.
 * SOMA_841_HILOS: tambien se llama desde dentro de una tarea (Atomics.wait de un worker, la espera activa de la pagina): nunca se
 * entra en un motor que esta a mitad de una tarea (in_task), pero si en sus workers; y los terminados solo se liberan en la vuelta
 * de fuera (wk_bombeo == 1), que es la que recorre la lista. */
int js_worker_pump(struct jrt *rt, uint64_t now, int next, int *ran)
{
    if (rt->wk_bombeo > 32) return next;                             /* esperas anidadas sin fin: no mas hondo */
    rt->wk_bombeo++;
    for (int vuelta = 0; vuelta < 4; vuelta++) {
        int hubo = 0;
        for (struct wkr *w = rt->wk_list; w; w = w->next) {
            if (w->estado == WK_ESPERA && w->src) { wk_arranca(rt, w); hubo = 1; }
            if (w->estado == WK_LISTO && w->hijo) {
                struct jrt *hr = wjs_rt(w->hijo);
                if (!hr->in_task) {
                    struct wkmsg *m; int n = 0;
                    while (n < 64 && (m = cola_saca(&w->a_hijo))) { struct entrega e = { 0, m }; (void)wjs_call_in(w->hijo, do_entrega, &e); msg_libera(m); n++; hubo = 1; }
                    int r2 = 0; int t = wjs_pump(w->hijo, now, &r2); if (r2) hubo = 1;
                    if (t >= 0 && (next < 0 || t < next)) next = t;
                    if (wjs_halted(w->hijo) || w->quiere_cerrar) { w->estado = WK_CERRADO; cola_vacia(&w->a_hijo); }
                } else if (hr->wk_list) {                            /* esta esperando: sus workers si pueden seguir */
                    int r2 = 0; int t = js_worker_pump(hr, now, -1, &r2); if (r2) hubo = 1;
                    if (t >= 0 && (next < 0 || t < next)) next = t;
                }
            }
            if (!rt->in_task) {
                struct wkmsg *m; int n = 0;
                while (n < 64 && (m = cola_saca(&w->a_padre))) { struct entrega e = { w->id, m }; (void)wjs_call_in(rt->js, do_entrega, &e); msg_libera(m); n++; hubo = 1; }
            }
        }
        if (rt->wk_bombeo == 1) {                                    /* los cerrados ya sin nada que entregar se liberan */
            struct wkr **pp = &rt->wk_list;
            while (*pp) { struct wkr *w = *pp; if (w->estado == WK_CERRADO && !w->a_padre.ini) { *pp = w->next; wk_libera(w); } else pp = &w->next; }
        }
        if (!hubo) break;
        if (ran) *ran = 1;
    }
    for (struct wkr *w = rt->wk_list; w; w = w->next) if ((w->a_padre.ini && !rt->in_task) || (w->estado == WK_LISTO && w->a_hijo.ini) || (w->estado == WK_ESPERA && w->src)) next = 0;
    rt->wk_bombeo--;
    return next;
}
/* SOMA_841_HILOS: mueve todo el arbol de motores (desde la pagina) salvo lo que esta a mitad de una tarea */
void js_wk_sched(struct jrt *rt)
{
    struct jrt *r = rt; int saltos = 0;
    while (r->wk_yo && r->wk_yo->padre && saltos++ < 64) r = wjs_rt(r->wk_yo->padre);
    int ran = 0; uint64_t now = web_now_ms();
    if (!r->in_task) (void)wjs_pump(r->js, now, &ran);               /* la pagina libre: sus temporizadores y, dentro, sus workers */
    else if (r->wk_list) (void)js_worker_pump(r, now, -1, &ran);
}
/* desde la pagina: una espera activa (Atomics.load/compareExchange/pause en bucle) deja correr a los workers cada milisegundo */
void js_wk_asiste(struct jrt *rt)
{
    if (rt->wk_yo || !rt->wk_list) return;
    uint64_t now = web_now_ms(); if (now == rt->wk_asiste) return;
    /* solo si la tarea ya lleva un rato (una espera activa de verdad): desde una tarea corta, un worker que se pusiera a esperar
     * a esa misma tarea no podria volver hasta que ella acabara */
    if (!rt->task_start || now < rt->task_start + 3) return;   /* SOMA_858: (task_start puede ir por delante) */
    rt->wk_asiste = now;
    int ran = 0; (void)js_worker_pump(rt, now, -1, &ran);
}
int js_worker_hay(struct jrt *rt) { return rt->wk_list != 0; }
