/* SOMA_PARCHE_NAVEGADOR: puente DOM <-> JavaScript (document, elementos, estilo, almacenamiento, ventana). */
#include "web_js_i.h"
#include "web_net.h"
#include "rng.h"
#include "web_css.h"   /* SOMA_188: innerText usa el estilo calculado */
#include "web_layout.h"   /* SOMA_962: struct wlcaja (solo la estructura) */

struct wcss;
int wc_query(struct wcss *c, struct wnode *root, const char *sel, struct wnode **out, int max, int first_only);
int wc_matches(struct wcss *c, struct wnode *n, const char *sel);
#include "web_js_prelude.h"
#include "web_js_vista.h"   /* SOMA_962 */
#include "web_js_base.h"    /* SOMA_968 */
#include "web_js_edita.h"   /* SOMA_969 */
#include "web_js_raton.h"   /* SOMA_970 */
#include "web_js_cripto.h"   /* SOMA_977 */
#include "web_js_svg.h"   /* SOMA_979 */
#include "web_js_tiempos.h"
#include "web_js_letras.h"
#include "web_js_lienzo.h"
#ifdef SOMA_GL
#include "web_js_gl.h"
#include "web_js_glya.h"
void wgl_js_register(struct jrt *rt);      /* src/user/gl/gljs.c */
static jv g_gl_carga(struct jrt *rt, jv t, jv *a, int n, int m) { (void)t; (void)a; (void)n; (void)m; int ok = 1, casa = rt->de_casa; wgl_js_register(rt); rt->de_casa = 1; jv r = js_eval_string(rt, WEB_GL, (uint32_t)sizeof WEB_GL - 1, &ok); rt->de_casa = (uint8_t)casa; if (!ok) js_throw(rt, r); return jundef(); }
#endif
#include "web_js_formas.h"   /* SOMA_972 */
#include "web_js_apis.h"    /* SOMA_971 */
#include "web_js_anima.h"   /* SOMA_964 */
#include "web_js_medios.h"   /* SOMA_1032: generado desde web_js_medios.js */
#include "web_js_subtitulos.h"   /* SOMA_1039 */
#include "web_js_red.h"     /* SOMA_960: generado desde web_js_red.js (tools/js_a_h.py) */
#include "web_js_url.h"
#include "web_js_clases.h"
#include "web_js_mas.h"
#include "web_js_intl.h"
#include "web_js_ventana.h"
#include "web_diag.h"

#define ARG(i) ((i) < argc ? args[i] : jundef())
enum { HK_NODE = 1, HK_STYLE, HK_CSTYLE, HK_DATASET, HK_STORAGE, HK_CLASSLIST, HK_RANGO, HK_L_NODOS, HK_L_HIJOS, HK_L_TAG, HK_L_CLASE, HK_L_NOMBRE, HK_L_CONTROLES, HK_L_OPCIONES, HK_L_ELEGIDAS };   /* L: SOMA_971, listas vivas (0 = fija) */

struct dom {
    jobj *p_hdoc;   /* SOMA_346: HTMLDocument.prototype (el de los documentos) */
    jobj *p_node, *p_elem, *p_html, *p_doc, *p_text, *p_comment, *p_frag, *p_style, *p_cstyle, *p_dataset, *p_storage, *p_classlist, *p_nodelist, *p_coleccion;
    jobj *p_tag[WT_COUNT];
    jobj *local, *session;
    char url[WN_URL_MAX + 64]; struct wnode *cur_script; jobj *mo148_cb;
    jobj **env; uint32_t nenv, capenv;   /* SOMA_980: los envoltorios de nodos y lo demas que apunta a uno (estilos, listas de clases...). Punteros flojos: ver dom_marca */
};
#define DOM(rt) ((struct dom *)(rt)->dom)
#define HOST(rt) ((rt)->host)
#define DOC(rt) ((rt)->doc)

static jv S(struct jrt *rt, const char *c) { return jstrv(js_str_cstr(rt, c ? c : "")); }
static jv Sn(struct jrt *rt, const char *c, uint32_t n) { return jstrv(js_str_new(rt, c, n)); }
static void touch(struct jrt *rt) { if (HOST(rt) && HOST(rt)->dirty) HOST(rt)->dirty(HOST(rt)->ud, 1); }
/* SOMA_352_MENOS_MAQUETAR: un cambio en un nodo que no esta en el documento (new Image().src de un contador de visitas, un <div>
 * suelto usado de plantilla con innerHTML) no cambia nada de lo que se ve: no hace falta recalcular estilos ni maquetar. Al meterlo
 * en el documento, appendChild/insertBefore avisan como siempre. */
static void touch_dom(struct jrt *rt) { if (HOST(rt) && HOST(rt)->dirty) HOST(rt)->dirty(HOST(rt)->ud, 2); }   /* SOMA_994: un cambio del arbol: web_html.c ya ha dicho cual */
static void touch_on(struct jrt *rt, const struct wnode *n) { if (n && !(n->flags & WNF_INDOC)) return; touch_dom(rt); }
static void touch_es(struct jrt *rt, const struct wnode *n) { if (n && !(n->flags & WNF_INDOC)) return; touch(rt); }   /* de otra cosa: valor, estado, seleccion */
/* SOMA_1038: va a cambiar (o acaba de cambiar) el estado de un campo: se rehacen los estilos de quien dependa de el (:checked, :invalid...) y no los de toda la pagina.
 * Marcar una casilla desde el script costaba en rtve.es 80 ms cada vez */
static void estado_de(struct jrt *rt, struct wnode *n) { if (wd_cambio && n && (n->flags & WNF_INDOC)) wd_cambio(DOC(rt), n, 7, 0, 0, 0); }
/* SOMA_980_MEMORIA: que envoltorios siguen haciendo falta. Un nodo cuelga de su arbol: si el script tiene cualquiera de sus nodos, los tiene todos (puede
 * llegar a ellos), con lo que les haya puesto. El arbol del documento, siempre. Los demas se sueltan: el nodo se queda sin envoltorio y wd_recicla lo libera. */
static void env_mete(struct jrt *rt, jobj *o)
{
    struct dom *d = DOM(rt); if (!d) return;
    if (d->nenv >= d->capenv) { uint32_t c = d->capenv ? d->capenv * 2 : 1024; jobj **q = (jobj **)kmalloc((size_t)c * sizeof *q); if (!q) return; if (d->env) { memcpy(q, d->env, d->nenv * sizeof *q); kfree(d->env); } d->env = q; d->capenv = c; }
    d->env[d->nenv++] = o; js_gc_pesa(rt, 600);
}
static struct wnode *env_raiz(struct wnode *n) { while (n->parent) n = n->parent; return n; }
static void env_arbol(struct jrt *rt, struct wnode *n)
{
    for (struct wnode *c = n; c;) {
        if (c->js) js_gc_marca(rt, c->js);
        if (c->type == WN_ELEM && c->shadow) env_arbol(rt, c->shadow);
        if (c->first) { c = c->first; continue; }
        while (c && c != n && !c->next) c = c->parent;
        if (!c || c == n) break;
        c = c->next;
    }
}
/* se llama al marcar, hasta que no da nada nuevo */
static int dom_marca(struct jrt *rt, int vuelta)
{
    struct dom *d = DOM(rt); static uint32_t s_v; int nuevo = 0; if (!d) return 0;
    if (!vuelta) { s_v++; s_v |= 0x80000000u; }                        /* con el bit de arriba no se confunde con las de wd_recicla */
    if (!vuelta && DOC(rt)->root) { DOC(rt)->root->guarda = s_v; env_arbol(rt, DOC(rt)->root); nuevo = 1; }
    for (uint32_t i = 0; i < d->nenv; i++) {
        jobj *o = d->env[i]; struct wnode *n = (struct wnode *)o->u.host.p; if (!n) continue;
        /* lo que esta cargando avisa al acabar aunque nadie lo tenga */
        int espera = !vuelta && o->u.host.kind == HK_NODE && n->type == WN_ELEM && !(n->flags & WNF_INDOC) && ((n->tag == WT_IMG && !(n->flags & WNF_IMGEV) && wd_attr(n, "src")) || n->tag == WT_SCRIPT || n->tag == WT_IFRAME || n->tag == WT_LINK || n->tag == WT_VIDEO || n->tag == WT_AUDIO);
        if (!espera && !js_gc_marcado(rt, o)) continue;
        struct wnode *r = env_raiz(n); if (r->guarda == s_v) continue;
        r->guarda = s_v; env_arbol(rt, r); nuevo = 1;
    }
    return nuevo;
}
static void dom_poda(struct jrt *rt)                                    /* tras marcar: fuera los que nadie tiene */
{
    struct dom *d = DOM(rt); uint32_t k = 0; if (!d) return;
    for (uint32_t i = 0; i < d->nenv; i++) { jobj *o = d->env[i]; if (js_gc_marcado(rt, o)) { d->env[k++] = o; continue; } struct wnode *n = (struct wnode *)o->u.host.p; if (o->u.host.kind == HK_NODE && n && n->js == o) n->js = 0; }
    d->nenv = k;
}
void js_dom_protege(struct jrt *rt)                                     /* para wd_recicla */
{
    struct dom *d = DOM(rt); if (!d) return;
    for (uint32_t i = 0; i < d->nenv; i++) if (d->env[i]->u.host.kind != HK_NODE) wd_protege(DOC(rt), (struct wnode *)d->env[i]->u.host.p);
    wd_protege(DOC(rt), d->cur_script); wd_protege(DOC(rt), rt->envia); wd_protege(DOC(rt), rt->rat.rel);
}
void js_dom_env_fuera(struct jrt *rt) { struct dom *d = DOM(rt); if (d && d->env) { kfree(d->env); d->env = 0; d->nenv = d->capenv = 0; } }
static jv hostobj(struct jrt *rt, jobj *proto, int kind, void *p, int dynamic)
{
    jobj *o = js_obj_cls(rt, proto, JC_HOST); o->u.host.kind = kind; o->u.host.p = p; if (dynamic) o->flag |= 1;
    if (kind != HK_STORAGE && kind != HK_RANGO) env_mete(rt, o);
    return jobjv(o);
}
/* SOMA_1344: de que clase es (0: no es del navegador). Con lo de otra clase, u.host.p es otra cosa: no se mira */
static int host_k(jv v) { return v.t == JT_OBJ && v.u.o->cls == JC_HOST ? v.u.o->u.host.kind : 0; }
static void *host_p(jv v, int kind) { return host_k(v) == kind ? v.u.o->u.host.p : 0; }
static struct wnode *node_or_null(jv v) { return (v.t == JT_OBJ && v.u.o->cls == JC_HOST && v.u.o->u.host.kind == HK_NODE) ? (struct wnode *)v.u.o->u.host.p : 0; }
static struct wnode *tonode(struct jrt *rt, jv v)
{
    struct wnode *n = node_or_null(v);
    if (!n) js_throw_err(rt, E_TYPE, "El valor no es un nodo del DOM");
    return n;
}
/* SOMA_1098_ENCAJE: wd_plantilla: el content de un <template>, si ya lo tiene. Una pagina puede meter una plantilla dentro de si misma: hay un tope de veces y
 * otro de pila (la de JavaScript, que es la que corre aqui) */
static struct jrt *s_pl_rt; static int s_pl_n;
static struct wnode *plantilla_de(const struct wnode *n)
{
    if (!s_pl_rt || !n->js || (char *)__builtin_frame_address(0) < s_pl_rt->stack_lo || ++s_pl_n > 20000) return 0;
    struct wnode *f = node_or_null(js_get(s_pl_rt, jobjv((jobj *)n->js), js_intern_c(s_pl_rt, "_tc"))); return f && !f->parent && f->type != WN_TEXT ? f : 0;
}
/* SOMA_859_WEBS: interfaz por etiqueta para las que el prologo crea (HTMLTrackElement...) y para los hijos de <svg> (SVGAElement,
 * SVGPathElement...): svelte.dev comprueba «e instanceof SVGAElement». Se busca el constructor global en cada envoltorio, sin cache:
 * el prototipo vive mientras viva el global o algun envoltorio. */
static int svg_ns(const struct wnode *n);
static jobj *proto_global(struct jrt *rt, const char *nombre)
{
    jv c = js_get_c(rt, jobjv(rt->global), nombre);
    if (c.t != JT_OBJ) return 0;
    jv pr = js_get(rt, c, rt->s_prototype);
    return pr.t == JT_OBJ ? pr.u.o : 0;
}
static jobj *proto_extra(struct jrt *rt, const struct wnode *n)
{
    static const struct { int tag; const char *nombre; } H[] = {
        { WT_TRACK, "HTMLTrackElement" }, { WT_SOURCE, "HTMLSourceElement" }, { WT_PICTURE, "HTMLPictureElement" }, { WT_TIME, "HTMLTimeElement" },
        { WT_OBJECT, "HTMLObjectElement" }, { WT_PARAM, "HTMLParamElement" }, { WT_MAP, "HTMLMapElement" }, { WT_AREA, "HTMLAreaElement" },
        { WT_OPTGROUP, "HTMLOptGroupElement" }, { WT_OUTPUT, "HTMLOutputElement" }, { WT_METER, "HTMLMeterElement" }, { WT_DATALIST, "HTMLDataListElement" },
        { WT_LEGEND, "HTMLLegendElement" }, { WT_MENU, "HTMLMenuElement" }, { WT_EMBED, "HTMLEmbedElement" }, { WT_CAPTION, "HTMLTableCaptionElement" },
        { WT_THEAD, "HTMLTableSectionElement" }, { WT_TBODY, "HTMLTableSectionElement" }, { WT_TFOOT, "HTMLTableSectionElement" },
        { WT_COL, "HTMLTableColElement" }, { WT_COLGROUP, "HTMLTableColElement" }, { WT_DL, "HTMLDListElement" }, { WT_BLOCKQUOTE, "HTMLQuoteElement" }, { WT_Q, "HTMLQuoteElement" },
        { WT_DEL, "HTMLModElement" }, { WT_INS, "HTMLModElement" }, { WT_FRAME, "HTMLFrameElement" }, { WT_FRAMESET, "HTMLFrameSetElement" }, { 0, 0 } };
    static const char *const SVG[][2] = {
        { "a", "SVGAElement" }, { "path", "SVGPathElement" }, { "g", "SVGGElement" }, { "circle", "SVGCircleElement" }, { "rect", "SVGRectElement" },
        { "text", "SVGTextElement" }, { "image", "SVGImageElement" }, { "line", "SVGLineElement" }, { "polygon", "SVGPolygonElement" },
        { "polyline", "SVGPolylineElement" }, { "ellipse", "SVGEllipseElement" }, { "use", "SVGUseElement" }, { "symbol", "SVGSymbolElement" },
        { "animate", "SVGAnimateElement" }, { "animatetransform", "SVGAnimateTransformElement" }, { "animatemotion", "SVGAnimateMotionElement" }, { "set", "SVGSetElement" }, { "mpath", "SVGMPathElement" }, { "tspan", "SVGTSpanElement" }, { "foreignobject", "SVGForeignObjectElement" }, { "switch", "SVGSwitchElement" }, { "defs", "SVGDefsElement" }, { "lineargradient", "SVGLinearGradientElement" }, { "radialgradient", "SVGRadialGradientElement" }, { "stop", "SVGStopElement" }, { "clippath", "SVGClipPathElement" }, { "mask", "SVGMaskElement" }, { "pattern", "SVGPatternElement" }, { "marker", "SVGMarkerElement" },   /* SOMA_979 */
        { "title", "SVGTitleElement" }, { "desc", "SVGDescElement" }, { "style", "SVGStyleElement" }, { "script", "SVGScriptElement" }, { "metadata", "SVGMetadataElement" }, { "filter", "SVGFilterElement" }, { "textpath", "SVGTextPathElement" }, { 0, 0 } };
    if (n->type != WN_ELEM || !n->name) return 0;
    if (n->tag == WT_SVG) { jobj *o = proto_global(rt, "SVGSVGElement"); if (o) return o; }   /* SOMA_979 */
    if (n->tag != WT_SVG && svg_ns(n)) {
        for (int i = 0; SVG[i][0]; i++) if (wu_strieq(n->name, SVG[i][0])) { jobj *o = proto_global(rt, SVG[i][1]); if (o) return o; break; }
        jobj *o = proto_global(rt, "SVGGraphicsElement"); return o ? o : proto_global(rt, "SVGElement");
    }
    if (n->tag < WT_COUNT && DOM(rt)->p_tag[n->tag]) return 0;
    for (int i = 0; H[i].nombre; i++) if (H[i].tag == n->tag) return proto_global(rt, H[i].nombre);
    static const char *const E[][2] = { { "slot", "HTMLSlotElement" }, { "data", "HTMLDataElement" }, { "base", "HTMLBaseElement" }, { "dir", "HTMLDirectoryElement" }, { "font", "HTMLFontElement" }, { "marquee", "HTMLMarqueeElement" }, { 0, 0 } };   /* SOMA_971 */
    if (n->tag != WT_SVG) for (int i = 0; E[i][0]; i++) if (wu_streq(n->name, E[i][0])) return proto_global(rt, E[i][1]);
    return 0;
}
static jobj *wrap(struct jrt *rt, struct wnode *n)
{
    if (n->js) return (jobj *)n->js;
    struct dom *d = DOM(rt); jobj *proto;
    if (n->type == WN_DOC) proto = d->p_hdoc ? d->p_hdoc : d->p_doc;   /* SOMA_346: document instanceof HTMLDocument */
    else if (n->type == WN_TEXT) proto = d->p_text;
    else if (n->type == WN_COMMENT) proto = d->p_comment;
    else if (n->name && n->name[0] == '#') proto = d->p_frag;
    else if ((proto = proto_extra(rt, n)) != 0) {}
    else proto = (n->tag < WT_COUNT && d->p_tag[n->tag]) ? d->p_tag[n->tag] : d->p_html;
    jobj *o = hostobj(rt, proto, HK_NODE, n, 0).u.o; if (n->type == WN_DOC || (n->type == WN_ELEM && n->tag == WT_FORM)) o->flag |= 2; n->js = o;   /* SOMA_187A: flag 2 = acceso por nombre */
    return o;
}
static jv W(struct jrt *rt, struct wnode *n) { return n ? jobjv(wrap(rt, n)) : jnull(); }
/* SOMA_148_NATIVE_MO_BRIDGE: notificacion tras setters C, sin
 * ejecutar los callbacks del usuario hasta la cola de microtareas. */
static void mo148_emit(struct jrt *rt, struct wnode *n, const char *type, const char *name, const char *old)
{
    if (n && n->tag == WT_IMG && name && (wu_streq(name, "src") || wu_streq(name, "srcset")) && HOST(rt) && HOST(rt)->img_src)
        HOST(rt)->img_src(HOST(rt)->ud, n);   /* SOMA_346_NAVEGADOR_RENDER: que la cargue y le dispare load/error */
    struct dom *state = DOM(rt);
    if (!state || !state->mo148_cb) return;
    jv cb = jobjv(state->mo148_cb);
    jv args[4] = { S(rt, type), W(rt, n), name ? S(rt, name) : jnull(), old ? S(rt, old) : jnull() };
    (void)js_call(rt, cb, jundef(), args, 4);
}
static int mo148_diff(const char *a, const char *b)
{
    if (!a || !b) return a != b;
    return !wu_streq(a, b);
}
static jstr *Kc(struct jrt *rt, const char *c);
static int is_elem(const struct wnode *n);
/* SOMA_188: listas sin tope de 1024 (childNodes, querySelectorAll, getElementsBy*...): bufer del tamano del documento */
static struct wnode **nbuf(struct jrt *rt, int *cap)
{
    int c = (int)DOC(rt)->nodes + 64; if (c < 64) c = 64; if (c > 400000) c = 400000;
    struct wnode **b = (struct wnode **)kmalloc((uint32_t)c * (uint32_t)sizeof *b);
    if (!b) js_throw_err(rt, E_RANGE, "memoria agotada");
    *cap = c; return b;
}
static jv nodelist_free(struct jrt *rt, struct wnode **ns, int n);
/* SOMA_971_LISTAS: querySelectorAll da una lista fija; las demas (children, childNodes, getElementsBy..., form.elements, options) estan vivas: se
 * rehacen si el documento ha cambiado (wd_gen) desde la ultima vez que se miraron */
static jv nodelist(struct jrt *rt, struct wnode **ns, int n)
{
    jobj *a = js_obj_cls(rt, DOM(rt)->p_nodelist, JC_ARGS); a->flag |= 4; if (n) { a->el = (jv *)js_alloc(rt, (uint32_t)n * (uint32_t)sizeof(jv)); a->acap = (uint32_t)n; }
    for (int i = 0; i < n; i++) js_arr_push(rt, a, W(rt, ns[i]));
    return jobjv(a);
}
static void opt_collect(struct wnode *n, struct wnode **o, int *c, int max);
static void collect_tag(struct wnode *root, const char *tag, int all, struct wnode **out, int *n, int max);
static void collect_class(struct wnode *root, const char *list, struct wnode **out, int *n, int max);
static void collect_name(struct wnode *root, const char *nm, struct wnode **out, int *n, int max);
static void collect_controls(struct wnode *root, struct wnode **out, int *n, int max);
static void controles_de(struct wnode *f, struct wnode **out, int *n, int max); static int op_elegida(const struct wnode *sel, const struct wnode *o);
static int sel_index(struct wnode *n);
/* SOMA_1317_DOM: children, childNodes y getElementsByTagName solo dependen del arbol: cambiar un atributo no los rehace */
static uint32_t lista_gen(int kind) { return kind == HK_L_NODOS || kind == HK_L_HIJOS || kind == HK_L_TAG ? wd_gen_a : wd_gen; }
static void lista_rehace(struct jrt *rt, jobj *a)
{
    struct wnode *n = (struct wnode *)a->u.host.p; int kind = a->u.host.kind, cap, c = 0; struct wnode **b = nbuf(rt, &cap); const char *q = 0;
    if (kind == HK_L_TAG || kind == HK_L_CLASE || kind == HK_L_NOMBRE) { struct jprop pv, *p = js_ve(a, Kc(rt, "\377\376q"), &pv); q = p && p->val.t == JT_STR ? p->val.u.s->d : ""; }
    switch (kind) {
    case HK_L_NODOS: for (struct wnode *k = n->first; k && c < cap; k = k->next) b[c++] = k; break;
    case HK_L_HIJOS: for (struct wnode *k = n->first; k && c < cap; k = k->next) if (k->type == WN_ELEM) b[c++] = k; break;
    case HK_L_TAG: collect_tag(n, q, wu_streq(q, "*"), b, &c, cap); break;
    case HK_L_CLASE: collect_class(n, q, b, &c, cap); break;
    case HK_L_NOMBRE: collect_name(n, q, b, &c, cap); break;
    case HK_L_CONTROLES: controles_de(n, b, &c, cap); break;
    case HK_L_OPCIONES: opt_collect(n, b, &c, cap); break;
    case HK_L_ELEGIDAS: { opt_collect(n, b, &c, cap); int q = 0, si = wd_attr(n, "multiple") ? -1 : sel_index(n); for (int i = 0; i < c; i++) if (si < 0 ? op_elegida(n, b[i]) == 1 : i == si) b[q++] = b[i]; c = q; break; }
    default: break;
    }
    a->alen = 0; for (int i = 0; i < c; i++) js_arr_push(rt, a, W(rt, b[i]));
    a->u.host.gen = lista_gen(kind); kfree(b);
}
static void lista_fresca(struct jrt *rt, jobj *a) { if (a->u.host.kind && (a->u.host.gen != lista_gen(a->u.host.kind) || a->u.host.kind == HK_L_ELEGIDAS)) lista_rehace(rt, a); }
static jv lista_viva(struct jrt *rt, struct wnode *n, int kind, jstr *q, const char *donde)   /* donde: propiedad oculta del nodo que la guarda (la misma lista cada vez) */
{
    jobj *w = donde ? wrap(rt, n) : 0;
    if (w) { struct jprop pv, *p = js_ve(w, Kc(rt, donde), &pv); if (p && p->val.t == JT_OBJ) return p->val; }
    jv v = nodelist(rt, 0, 0); jobj *a = v.u.o; if (kind != HK_L_NODOS && kind != HK_L_NOMBRE) a->proto = DOM(rt)->p_coleccion;
    js_def(rt, a, Kc(rt, "\377\376raiz"), W(rt, n), 0); if (q) js_def(rt, a, Kc(rt, "\377\376q"), jstrv(q), 0);
    a->u.host.p = n; a->u.host.kind = kind; a->u.host.gen = lista_gen(kind) - 1; env_mete(rt, a);
    if (w) js_def(rt, w, Kc(rt, donde), v, 0);
    return v;
}
/* SOMA_1094_ENCARGOS: los controles que se llaman key, si son mas de uno, como RadioNodeList (web_js_formas.js) */
static jv control_varios(struct jrt *rt, struct wnode **b, int c, jstr *key, int *found)
{
    int k = 0; for (int i = 0; i < c; i++) { const char *nm = wd_attr(b[i], "name"), *id = wd_attr(b[i], "id"), *t = b[i]->tag == WT_INPUT ? wd_attr(b[i], "type") : 0; if (t && wu_strieq(t, "image")) continue; if ((nm && wu_streq(nm, key->d)) || (id && wu_streq(id, key->d))) b[k++] = b[i]; }
    if (k < 2) return jundef();
    jv l = nodelist(rt, b, k), R = js_get_c(rt, jobjv(rt->global), "RadioNodeList"); if (R.t == JT_OBJ) { jv pr = js_get(rt, R, rt->s_prototype); if (pr.t == JT_OBJ) l.u.o->proto = pr.u.o; }
    *found = 1; return l;
}
static jv lista_nombre(struct jrt *rt, jobj *a, jstr *key, int *found)     /* coleccion.id, coleccion.name */
{
    if (key->d[0] == '\377' || !key->len || a->proto != DOM(rt)->p_coleccion) return jundef();
    lista_fresca(rt, a);
    if (a->u.host.kind == HK_L_CONTROLES && a->u.host.p) { struct wnode *b[512]; int c = 0; controles_de((struct wnode *)a->u.host.p, b, &c, 512); jv v = control_varios(rt, b, c, key, found); if (*found) return v; }
    for (int k = 0; k < 2; k++) for (uint32_t i = 0; i < a->alen; i++) { struct wnode *n = node_or_null(a->el[i]); const char *nm = is_elem(n) ? wd_attr(n, k ? "name" : "id") : 0; if (nm && wu_streq(nm, key->d)) { *found = 1; return a->el[i]; } }
    return jundef();
}
static struct wcss *css(struct jrt *rt) { return (struct wcss *)DOC(rt)->sheets; }
static int is_elem(const struct wnode *n) { return n && n->type == WN_ELEM && n->name && n->name[0] != '#'; }
static int is_frag(const struct wnode *n) { return n && n->type == WN_ELEM && n->name && n->name[0] == '#'; }
static char *dupn(struct jrt *rt, const char *s, uint32_t n)
{
    char *p = (char *)(uintptr_t)wd_cad(DOC(rt), s, n);                /* SOMA_980: solo para pasarla a wd_set_attr, que la copia: se devuelve en la siguiente limpieza */
    if (!p) js_throw_err(rt, E_RANGE, "memoria agotada"); else wd_cad_tira(DOC(rt), p);
    return p;
}
static jstr *Kc(struct jrt *rt, const char *c) { return js_intern_c(rt, c); }
static jv hidden_get(struct jrt *rt, jobj *o, const char *key) { return js_get(rt, jobjv(o), Kc(rt, key)); }

/* ------------------------------------------------------------ camelCase <-> guiones */
static void hyphenate(const char *in, char *out, uint32_t max)
{
    uint32_t o = 0;
    if (wu_streq(in, "cssFloat")) in = "float";
    if ((wu_starts(in, "webkit") && in[6] >= 'A' && in[6] <= 'Z') || (wu_starts(in, "moz") && in[3] >= 'A' && in[3] <= 'Z') || (wu_starts(in, "ms") && in[2] >= 'A' && in[2] <= 'Z')) out[o++] = '-';
    for (; *in && o + 3 < max; in++) { if (*in >= 'A' && *in <= 'Z') { if (o) out[o++] = '-'; out[o++] = (char)(*in + 32); } else out[o++] = *in; }
    out[o] = 0;
}
static void camelize(const char *in, char *out, uint32_t max)
{
    uint32_t o = 0;
    for (; *in && o + 2 < max; in++) { if (*in == '-' && in[1] >= 'a' && in[1] <= 'z') { in++; out[o++] = (char)(*in - 32); } else out[o++] = *in; }
    out[o] = 0;
}
#include "web_css_nombres.h"   /* SOMA_971 */
#define N_CSS_NOMBRES ((int)(sizeof CSS_NOMBRES / sizeof CSS_NOMBRES[0]))
static int css_nombre(const char *k)                                   /* su sitio en la tabla, o -1 */
{
    int a = 0, b = N_CSS_NOMBRES - 1;
    while (a <= b) { int m = (a + b) / 2, i = 0; const char *x = CSS_NOMBRES[m].n; while (x[i] && x[i] == k[i]) i++; int d = (unsigned char)x[i] - (unsigned char)k[i]; if (!d) return m; if (d < 0) a = m + 1; else b = m - 1; }
    return -1;
}
static int css_n_calc(void) { static int n; if (!n) for (int i = 0; i < N_CSS_NOMBRES; i++) n += CSS_NOMBRES[i].c; return n; }
static const char *css_calc_i(int k) { for (int i = 0; i < N_CSS_NOMBRES; i++) if (CSS_NOMBRES[i].c && k-- == 0) return CSS_NOMBRES[i].n; return 0; }
static int css_key_ok(const char *k) { if (!*k) return 0; for (; *k; k++) if (!(wu_isalnum(*k) || *k == '-' || *k == '_')) return 0; return 1; }

#include "web_cssom.inc"   /* SOMA_1003_CSSOM */
static jv jv_wb(struct jrt *rt, struct wb *b) { jv r = Sn(rt, b->p ? b->p : "", b->len); wb_free(b); return r; }
/* ------------------------------------------------------------ propiedades dinamicas (style, dataset, storage) */
static const char *storage_op(struct jrt *rt, int local, const char *k, const char *v, int op)
{
    if (!HOST(rt) || !HOST(rt)->storage) return 0;
    return HOST(rt)->storage(HOST(rt)->ud, local, k, v, op);
}
static int is_local(jobj *o) { return o->u.host.p == (void *)1; }
static jv estilo_i(struct jrt *rt, jobj *o, jstr *k);
static const char *css_calculado(struct jrt *rt, struct wnode *n, const char *prop, char *buf, uint32_t max)
{
    buf[0] = 0; int r = 0; if (HOST(rt) && HOST(rt)->computed) r = HOST(rt)->computed(HOST(rt)->ud, n, prop, buf, max);
    if (!buf[0] && r != 2 && prop[0] != '-') { int k = css_nombre(prop); if (k >= 0 && n && (n->flags & WNF_INDOC)) return CSS_NOMBRES[k].v; }   /* lo que el motor no calcula: su valor inicial */
    return buf;
}
/* SOMA_1006: la clase numero i de class="..." (sin repetidas); con i < 0, cuantas hay */
static int cl_num(const char *cur, int i, const char **t, uint32_t *tn)
{
    int k = 0; const char *p = cur ? cur : "";
    for (;;) {
        while (wu_isspace(*p)) p++;
        if (!*p) return i < 0 ? k : -1;
        const char *a = p; while (*p && !wu_isspace(*p)) p++;
        uint32_t n = (uint32_t)(p - a); int rep = 0;
        for (const char *q = cur; q < a && !rep; ) { while (wu_isspace(*q)) q++; const char *b = q; while (*q && !wu_isspace(*q)) q++; rep = b < a && (uint32_t)(q - b) == n && !memcmp(a, b, n); }
        if (!rep && k++ == i) { *t = a; *tn = n; return i; }
    }
}
static jv dyn_get(struct jrt *rt, jobj *o, jstr *key, int *found)
{
    char buf[600], prop[120]; struct wnode *n = (struct wnode *)o->u.host.p;
    switch (o->u.host.kind) {
    case HK_STYLE:
        if (key->d[0] >= '0' && key->d[0] <= '9') { jv r = estilo_i(rt, o, key); *found = 1; return r.t == JT_STR && r.u.s->len ? r : jundef(); }
        if (!css_key_ok(key->d)) return jundef();
        hyphenate(key->d, prop, sizeof prop); if (css_nombre(prop) < 0) return jundef(); *found = 1; { struct wb o = {0}; co_el_da(n, prop, &o, 0); return jv_wb(rt, &o); }
    case HK_CSTYLE:
        if (key->d[0] >= '0' && key->d[0] <= '9') { const char *c = css_calc_i(wu_atoi(key->d)); if (!c) return jundef(); *found = 1; return S(rt, c); }
        if (!css_key_ok(key->d)) return jundef();
        hyphenate(key->d, prop, sizeof prop); if (css_nombre(prop) < 0) return jundef();
        *found = 1; return S(rt, css_calculado(rt, n, prop, buf, sizeof buf));
    case HK_DATASET: {
        wu_copy(buf, "data-", sizeof buf); hyphenate(key->d, buf + 5, sizeof buf - 5);
        const char *v = wd_attr(n, buf); if (!v) return jundef(); *found = 1; return S(rt, v);
    }
    case HK_CLASSLIST: { const char *t; uint32_t tn; if (key->d[0] < '0' || key->d[0] > '9' || cl_num(wd_attr(n, "class"), wu_atoi(key->d), &t, &tn) < 0) return jundef(); *found = 1; return Sn(rt, t, tn); }
    case HK_STORAGE: { const char *v = storage_op(rt, is_local(o), key->d, 0, 0); if (!v) return jundef(); *found = 1; return S(rt, v); }
    default: return jundef();
    }
}
static void dyn_put(struct jrt *rt, jobj *o, jstr *key, jv val)
{
    char buf[600], prop[120]; struct wnode *n = (struct wnode *)o->u.host.p; jstr *vs = js_tostr(rt, val);
    switch (o->u.host.kind) {
    case HK_STYLE:
        if (!css_key_ok(key->d)) return;
        hyphenate(key->d, prop, sizeof prop); if (css_nombre(prop) < 0) { js_def(rt, o, key, val, JP_ENUM); return; } const char *old_style = wd_attr(n, "style");
        co_el_pon(DOC(rt), n, prop, vs->d, val.t == JT_NULL ? 0 : vs->len, 0);
        if (!mo148_diff(old_style, wd_attr(n, "style"))) return;        /* SOMA_352: el mismo valor que ya tenia: nada que maquetar */
        mo148_emit(rt, n, "attributes", "style", old_style);
        touch_on(rt, n); return;
    case HK_DATASET:
        wu_copy(buf, "data-", sizeof buf); hyphenate(key->d, buf + 5, sizeof buf - 5);
        const char *old_data = wd_attr(n, buf);
        wd_set_attr(DOC(rt), n, buf, dupn(rt, vs->d, vs->len));
        mo148_emit(rt, n, "attributes", buf, old_data); if (mo148_diff(old_data, wd_attr(n, buf))) touch_on(rt, n);
        return;
    case HK_STORAGE: storage_op(rt, is_local(o), key->d, vs->d, 1); return;
    case HK_CLASSLIST: if (key->d[0] < '0' || key->d[0] > '9') js_def(rt, o, key, val, JP_ENUM); return;
    default: return;
    }
}
static int dyn_del(struct jrt *rt, jobj *o, jstr *key)
{
    char buf[600]; struct wnode *n = (struct wnode *)o->u.host.p;
    switch (o->u.host.kind) {
    case HK_STYLE: return 1;                                             /* SOMA_1003: borrar la propiedad no toca el estilo */
    case HK_DATASET: { wu_copy(buf, "data-", sizeof buf); hyphenate(key->d, buf + 5, sizeof buf - 5);
        const char *old = wd_attr(n, buf); wd_del_attr(n, buf);
        if (old) { mo148_emit(rt, n, "attributes", buf, old); touch_on(rt, n); }
        return 1; }
    case HK_STORAGE: storage_op(rt, is_local(o), key->d, 0, 2); return 1;
    default: return 1;
    }
}
static int dyn_has(struct jrt *rt, jobj *o, jstr *key)
{
    char buf[600];
    switch (o->u.host.kind) {
    case HK_DATASET: wu_copy(buf, "data-", sizeof buf); hyphenate(key->d, buf + 5, sizeof buf - 5); return wd_attr((struct wnode *)o->u.host.p, buf) != 0;
    case HK_CLASSLIST: { const char *t; uint32_t tn; return key->d[0] >= '0' && key->d[0] <= '9' && cl_num(wd_attr((struct wnode *)o->u.host.p, "class"), wu_atoi(key->d), &t, &tn) >= 0; }
    case HK_STORAGE: return storage_op(rt, is_local(o), key->d, 0, 0) != 0;
    case HK_STYLE: case HK_CSTYLE: { char prop[120]; if (key->d[0] == '-' && key->d[1] == '-') return 0; hyphenate(key->d, prop, sizeof prop); return css_nombre(prop) >= 0; }   /* SOMA_971: "transform" in el.style */
    default: return 0;
    }
}
static jobj *dyn_keys(struct jrt *rt, jobj *o)
{
    jobj *out = js_arr_new(rt, 4); char buf[200];
    if (o->u.host.kind == HK_DATASET) {
        for (struct wattr *a = ((struct wnode *)o->u.host.p)->attrs; a; a = a->next)
            if (wu_starts(a->name, "data-")) { camelize(a->name + 5, buf, sizeof buf); js_arr_push(rt, out, S(rt, buf)); }
    } else if (o->u.host.kind == HK_STORAGE) {
        for (int i = 0; i < 4096; i++) { char ib[16]; wu_itoa(i, ib); const char *k = storage_op(rt, is_local(o), ib, 0, 4); if (!k) break; js_arr_push(rt, out, S(rt, k)); }
    } else if (o->u.host.kind == HK_STYLE || o->u.host.kind == HK_CSTYLE) {
        if (o->u.host.kind == HK_CSTYLE) { int n = css_n_calc(); for (int i = 0; i < n; i++) { char ib[16]; int l = wu_itoa(i, ib); ib[l] = 0; js_arr_push(rt, out, S(rt, ib)); } }
        for (int i = 0; i < N_CSS_NOMBRES; i++) { const char *x = CSS_NOMBRES[i].n; camelize(x[0] == '-' ? x + 1 : x, buf, sizeof buf); js_arr_push(rt, out, S(rt, wu_streq(buf, "float") ? "cssFloat" : buf)); }
    }
    return out;
}
/* SOMA_187A: acceso por nombre. document.f devuelve <form name="f"> (tambien <img>, <embed>, <iframe> con name) y form.q devuelve el control con name o id "q" */
static jv dyn_named(struct jrt *rt, jobj *o, jstr *key, int *found)
{
    if (o->cls == JC_ARGS) return lista_nombre(rt, o, key, found);
    struct wnode *d = (struct wnode *)o->u.host.p;
    if (!d || !key->len || key->d[0] == '\377') return jundef();
    int doc = d->type == WN_DOC;
    if (!doc && !(d->type == WN_ELEM && d->tag == WT_FORM)) return jundef();
    if (!doc) { struct wnode *b[512]; int c = 0; controles_de(d, b, &c, 512); jv v = control_varios(rt, b, c, key, found); if (*found) return v; }
    for (struct wnode *n = d->first; n; ) {
        if (n->type == WN_ELEM) {
            const char *nm = wd_attr(n, "name");
            if (doc) { if ((n->tag == WT_FORM || n->tag == WT_IMG || n->tag == WT_EMBED || n->tag == WT_IFRAME) && nm && wu_streq(nm, key->d)) { *found = 1; return W(rt, n); } }
            else if (n->tag == WT_INPUT || n->tag == WT_SELECT || n->tag == WT_TEXTAREA || n->tag == WT_BUTTON || n->tag == WT_IMG) {
                const char *id = wd_attr(n, "id");
                if ((nm && wu_streq(nm, key->d)) || (id && wu_streq(id, key->d))) { *found = 1; return W(rt, n); }
            }
        }
        if (n->first) { n = n->first; continue; }
        while (n && n != d && !n->next) n = n->parent;
        if (!n || n == d) break;
        n = n->next;
    }
    return jundef();
}
/* SOMA_959_POR_ID: un elemento con id es tambien una variable global (y window.id), si nada mas se llama asi */
static jv dyn_global(struct jrt *rt, jstr *key, int *found)
{
    if (!key->len || key->len > 60 || key->d[0] == '\377' || (key->d[0] == '_' && key->d[1] == '_')) return jundef();
    struct wdoc *d = DOC(rt); struct wnode *n = d ? wd_by_id(d->root, key->d) : 0; if (!n) return jundef();
    *found = 1; return W(rt, n);
}
static const struct jdyn DYN = { dyn_get, dyn_put, dyn_del, dyn_has, dyn_keys, lista_fresca, dyn_named, dyn_global };

/* ------------------------------------------------------------ utilidades de nodos */
static int script_is_js(const struct wnode *n)
{
    const char *t = wd_attr(n, "type");
    if (!t || !*t) return 1;
    return wu_strieq(t, "text/javascript") || wu_strieq(t, "application/javascript") || wu_strieq(t, "text/ecmascript") || wu_strieq(t, "application/ecmascript") || wu_strieq(t, "text/jscript") || wu_strieq(t, "text/babel");
}
static void run_script_node(struct jrt *rt, struct wnode *n)
{
    if (n->sel) return;
    n->sel = 1;
    { const char *t = wd_attr(n, "type"); if (t && wu_strieq(t, "module")) { if (HOST(rt)->load_script) HOST(rt)->load_script(HOST(rt)->ud, n); return; } if (wd_attr(n, "nomodule")) return; }   /* SOMA_993: los modulos que pone el script no se ejecutaban */
    if (!script_is_js(n)) return;
    const char *src = wd_attr(n, "src");
    if (src && *src) { if (HOST(rt)->load_script) HOST(rt)->load_script(HOST(rt)->ud, n); return; }
    struct wb b = {0}; wd_text_content(n, &b);
    if (b.len) { struct wnode *prev = DOM(rt)->cur_script; DOM(rt)->cur_script = n; wjs_eval(rt->js, b.p, b.len, "script"); DOM(rt)->cur_script = prev; }
    wb_free(&b);
}
/* SOMA_1331_ESCRIBE: document.write. Mientras el analizador esta parado en un script, en su sitio; despues, al final (Chrome vaciaria la pagina) */
static void escribe(struct jrt *rt, struct wb *b)
{
    struct wnode *g = 0, *aq = DOC(rt)->analiza;
    for (int k = 0; k < 2000 && b->len && !b->err && DOC(rt)->body; k++) {
        struct wb r = {0}; const int n = aq ? wd_escribe(DOC(rt), aq, b->p, b->len, &g, &r) : -1;
        if (n < 0) wd_parse_fragment(DOC(rt), DOC(rt)->body, b->p, b->len);
        touch(rt); wb_free(b); *b = r;
        if (n < 1) break;
        run_script_node(rt, g);                                             /* escrito y en linea: corre ya, y lo que escriba va antes que lo que queda */
    }
}
/* el script en el que estaba parado el analizador ha acabado (o no se ejecuta): se lee lo que se escribio detras de el */
void js_escribe_tras(struct jrt *rt, void *nodo)
{
    struct wdoc *d = DOC(rt); struct wnode *s = (struct wnode *)nodo;
    if (d->tras == s) { struct wb b = d->tras_t; memset(&d->tras_t, 0, sizeof b); d->tras = 0; struct wnode *a = d->analiza; d->analiza = s; escribe(rt, &b); wb_free(&b); if (d->analiza == s) d->analiza = a; }
}
static void run_scripts(struct jrt *rt, struct wnode *n)
{
    if (!(n->flags & WNF_INDOC)) return;
    if (n->tag == WT_SCRIPT && n->type == WN_ELEM) { run_script_node(rt, n); return; }
    if (n->tag == WT_LINK && n->type == WN_ELEM && HOST(rt) && HOST(rt)->load_script) { const char *r = wd_attr(n, "rel"); if (r && wu_strieq(r, "modulepreload")) HOST(rt)->load_script(HOST(rt)->ud, n); return; }   /* SOMA_999 */
    for (struct wnode *c = n->first; c; c = c->next) run_scripts(rt, c);
}
/* SOMA_146: scripts parseados desde cadenas HTML son inertes; los scripts
 * creados por document.createElement('script') siguen ejecutandose al insertarse. */
static void mark_fragment_scripts_inert(struct wnode *root)
{
    struct wnode *n = root;
    while (n) {
        if (n->type == WN_ELEM && n->tag == WT_SCRIPT) n->sel = 1;
        if (n->first) { n = n->first; continue; }
        while (n && n != root && !n->next) n = n->parent;
        if (!n || n == root) break;
        n = n->next;
    }
}
static void insert_node(struct jrt *rt, struct wnode *parent, struct wnode *c, struct wnode *ref)
{
    if (parent->type == WN_TEXT || parent->type == WN_COMMENT) js_throw_err(rt, E_ERROR, "HierarchyRequestError: el nodo padre no admite hijos");
    if (c == parent || wd_is_ancestor(c, parent)) js_throw_err(rt, E_ERROR, "HierarchyRequestError: no se puede insertar un nodo dentro de si mismo");
    if (ref && ref->parent != parent) js_throw_err(rt, E_ERROR, "NotFoundError: el nodo de referencia no es hijo de este nodo");
    if (is_frag(c)) {
        while (c->first) { struct wnode *k = c->first; wd_remove(k); if (ref) wd_insert_before(parent, k, ref); else wd_append(parent, k); run_scripts(rt, k); }
        touch_dom(rt); return;
    }
    if (c == ref) return;
    if (c->parent) wd_remove(c);
    if (ref) wd_insert_before(parent, c, ref); else wd_append(parent, c);
    run_scripts(rt, c); touch_dom(rt);
}
static struct wnode *to_node_or_text(struct jrt *rt, jv v)
{
    struct wnode *n = node_or_null(v);
    if (n) return n;
    jstr *s = js_tostr(rt, v); return wd_new_text(DOC(rt), s->d, s->len);
}
static struct wnode *first_elem(struct wnode *n) { for (n = n->first; n; n = n->next) if (n->type == WN_ELEM) return n; return 0; }
static struct wnode *last_elem(struct wnode *n) { struct wnode *r = 0; for (n = n->first; n; n = n->next) if (n->type == WN_ELEM) r = n; return r; }
static struct wnode *next_elem(struct wnode *n) { for (n = n->next; n; n = n->next) if (n->type == WN_ELEM) return n; return 0; }
static struct wnode *prev_elem(struct wnode *n) { for (n = n->prev; n; n = n->prev) if (n->type == WN_ELEM) return n; return 0; }
static struct mtag { const struct wnode *root; struct wnode **v; uint32_t uid, gen; int n, cap; char tag[24]; } s_mtag[16];
static void collect_tag(struct wnode *root, const char *tag, int all, struct wnode **out, int *n, int max)
{
    const uint32_t l = all ? 0 : wu_strlen(tag); struct mtag *m = 0; const int n0 = *n;
    /* SOMA_1317: rtve.es pregunta por los <video> en cada temporizador: mientras no cambie el arbol, lo mismo que la ultima vez */
    if (!n0 && l < sizeof s_mtag[0].tag && root->uid) {
        m = &s_mtag[(root->uid * 31u + (all ? 7u : wu_hash(tag, l))) & 15u];
        if (m->root == root && m->uid == root->uid && m->gen == wd_gen_a && m->n <= max && !memcmp(m->tag, all ? "" : tag, l + 1)) { if (m->n) memcpy(out, m->v, (size_t)m->n * sizeof *out); *n = m->n; return; }
    }
    for (struct wnode *c = root->first; c && *n < max;) {
        if (c->type == WN_ELEM) {
            if (all || (c->tlen == l && wu_streq(c->name, tag))) out[(*n)++] = c;
            if (c->first) { c = c->first; continue; }
        }
        while (c && !c->next) { c = c->parent; if (c == root) c = 0; }
        if (c) c = c->next;
    }
    if (!m || *n >= max || *n > 4096) return;
    if (m->cap < *n) { if (m->v) kfree(m->v); m->v = (struct wnode **)kmalloc((size_t)*n * sizeof *m->v); m->cap = m->v ? *n : 0; if (!m->v) { m->root = 0; return; } }
    if (*n) memcpy(m->v, out, (size_t)*n * sizeof *out);
    m->root = root; m->uid = root->uid; m->gen = wd_gen_a; m->n = *n; memcpy(m->tag, all ? "" : tag, l + 1);
}
static int has_all_classes(const struct wnode *n, const char *list)
{
    char cls[96]; int any = 0; const char *p = list;
    while (*p) {
        while (wu_isspace(*p)) p++;
        uint32_t k = 0; while (*p && !wu_isspace(*p) && k + 1 < sizeof cls) cls[k++] = *p++;
        while (*p && !wu_isspace(*p)) p++;
        cls[k] = 0; if (!k) continue; any = 1;
        if (!wd_has_class(n, cls)) return 0;
    }
    return any;
}
static void collect_class(struct wnode *root, const char *list, struct wnode **out, int *n, int max)
{
    for (struct wnode *c = root->first; c && *n < max; c = c->next) {
        if (c->type != WN_ELEM) continue;
        if (has_all_classes(c, list)) out[(*n)++] = c;
        collect_class(c, list, out, n, max);
    }
}
static void collect_name(struct wnode *root, const char *nm, struct wnode **out, int *n, int max)
{
    for (struct wnode *c = root->first; c && *n < max; c = c->next) {
        if (c->type != WN_ELEM) continue;
        const char *v = wd_attr(c, "name"); if (v && wu_streq(v, nm)) out[(*n)++] = c;
        collect_name(c, nm, out, n, max);
    }
}
static void lower_copy(const char *s, uint32_t n, char *out, uint32_t max) { uint32_t i = 0; for (; i < n && i + 1 < max; i++) out[i] = (char)wu_lower(s[i]); out[i] = 0; }
static void opt_collect(struct wnode *n, struct wnode **o, int *c, int max)
{
    for (struct wnode *k = n->first; k && *c < max; k = k->next) { if (k->tag == WT_OPTION) o[(*c)++] = k; else if (k->tag == WT_OPTGROUP) opt_collect(k, o, c, max); }
}
static int op_elegida(const struct wnode *sel, const struct wnode *o) { return wd_attr(sel, "multiple") ? ((o->flags & WNF_EDITED) ? (o->flags & WNF_CHECKED) != 0 : wd_attr(o, "selected") != 0) : -1; }   /* SOMA_972: en una multiple cada opcion lleva lo suyo */
static void op_elige(struct wnode *o, int si) { o->flags = (uint16_t)((o->flags & ~WNF_CHECKED) | WNF_EDITED | (si ? WNF_CHECKED : 0)); }
static int sel_index(struct wnode *n) { return wl_select_index(n); }
static jv opt_text(struct jrt *rt, struct wnode *o) { struct wb b = {0}; wd_text_content(o, &b); jv r = Sn(rt, b.p ? b.p : "", b.len); wb_free(&b); return r; }
static jv opt_value(struct jrt *rt, struct wnode *o) { const char *v = wd_attr(o, "value"); return v ? S(rt, v) : opt_text(rt, o); }
static struct wnode *form_of(struct wnode *n) { return n->tag == WT_FORM ? 0 : wd_formulario(n); }   /* SOMA_972: tambien form="id" */
static void collect_controls(struct wnode *root, struct wnode **out, int *n, int max);
static void controles_de(struct wnode *f, struct wnode **out, int *n, int max)   /* los de un formulario: tambien los de fuera con form="id" y sin los de dentro que son de otro */
{
    struct wnode *r = f; const char *id = wd_attr(f, "id"); if (f->tag == WT_FORM && id && *id) while (r->parent) r = r->parent;
    collect_controls(r, out, n, max); if (f->tag != WT_FORM) return;
    int c = 0; for (int i = 0; i < *n; i++) if (form_of(out[i]) == f) out[c++] = out[i];
    *n = c;
}
static void collect_controls(struct wnode *root, struct wnode **out, int *n, int max)
{
    for (struct wnode *c = root->first; c && *n < max; c = c->next) {
        if (c->type != WN_ELEM) continue;
        if (c->tag == WT_INPUT || c->tag == WT_SELECT || c->tag == WT_TEXTAREA || c->tag == WT_BUTTON || c->tag == WT_FIELDSET || c->tag == WT_OBJECT) out[(*n)++] = c;
        collect_controls(c, out, n, max);
    }
}
static int is_checkable(struct wnode *n)
{
    if (n->tag != WT_INPUT) return 0;
    const char *t = wd_attr(n, "type"); return t && (wu_strieq(t, "checkbox") || wu_strieq(t, "radio"));
}
static const char *ctl_value(struct jrt *rt, struct wnode *n, jv *tmp)
{
    if (n->tag == WT_SELECT) { struct wnode *o[1024]; int c = 0, i = sel_index(n); opt_collect(n, o, &c, 1024); if (i < 0 || i >= c) return ""; *tmp = opt_value(rt, o[i]); return tmp->u.s->d; }
    if (n->tag == WT_OPTION) { *tmp = opt_value(rt, n); return tmp->u.s->d; }
    if (n->value) return n->value;
    if (n->tag == WT_TEXTAREA) { struct wb b = {0}; wd_text_content(n, &b); *tmp = Sn(rt, b.p ? b.p : "", b.len); wb_free(&b); return tmp->u.s->d; }
    const char *v = wd_attr(n, "value");
    if (!v && is_checkable(n)) return "on";
    return v ? v : "";
}
static void elegidas_de(struct jrt *rt, struct wnode *sel, struct wnode **o, int c)      /* SOMA_1038: el <select> y sus opciones elegidas: antes y despues de cambiarlas */
{
    if (!(sel->flags & WNF_INDOC)) return;
    estado_de(rt, sel); if (wd_attr(sel, "multiple")) { for (int i = 0; i < c; i++) if (op_elegida(sel, o[i])) estado_de(rt, o[i]); } else { int i = sel_index(sel); if (i >= 0 && i < c) estado_de(rt, o[i]); }
}
static void set_ctl_value(struct jrt *rt, struct wnode *n, jstr *s)
{
    if (n->tag == WT_SELECT) {
        struct wnode *o[1024]; int c = 0; opt_collect(n, o, &c, 1024); elegidas_de(rt, n, o, c); wl_select_pon(n, -1);
        for (int i = 0; i < c; i++) { jv v = opt_value(rt, o[i]); if (v.u.s->len == s->len && !memcmp(v.u.s->d, s->d, s->len)) { wl_select_pon(n, i); break; } }
        elegidas_de(rt, n, o, c); touch_on(rt, n); return;
    }
    if (n->tag == WT_OPTION) { wd_set_attr(DOC(rt), n, "value", dupn(rt, s->d, s->len)); return; }
    if (n->value && wu_strlen(n->value) == s->len && !memcmp(n->value, s->d, s->len)) { n->flags |= WNF_EDITED; return; }   /* lo mismo que habia: el cursor no se mueve */
    if (wd_cambio && (n->flags & WNF_INDOC)) wd_cambio(DOC(rt), n, 7, 0, 0, 0);
    wd_valor(DOC(rt), n, s->d, s->len); n->flags |= WNF_EDITED; n->sel = (int32_t)s->len; n->sel_anc = 0; touch_on(rt, n);
}
/* SOMA_972: la seleccion de un campo, para el script (en unidades UTF-16) */
static int con_seleccion(const struct wnode *n)
{
    if (n->tag == WT_TEXTAREA) return 1;
    if (n->tag != WT_INPUT) return 0;
    const char *t = wd_attr(n, "type"); if (!t) return 1;
    static const char *const NO[] = { "checkbox", "radio", "submit", "button", "reset", "image", "file", "range", "color", "hidden", "number", "email", "date", "time", "month", "week", "datetime-local", 0 };
    for (int i = 0; NO[i]; i++) if (wu_strieq(t, NO[i])) return 0;
    return 1;
}
static int a16(const char *v, int b) { return (int)js_u16len_n(v, (uint32_t)b); }
static int de16(const char *v, int u) { int k = 0, i = 0; while (v[i] && k < u) { uint8_t c = (uint8_t)v[i]; k += c >= 0xF0 ? 2 : 1; i++; while (((uint8_t)v[i] & 0xC0) == 0x80) i++; } return i; }
static void campo_sel(struct wnode *n, const char *v, int *a, int *b)
{
    int len = (int)wu_strlen(v), x = n->sel < 0 ? 0 : n->sel > len ? len : n->sel, y = n->sel_anc > 0 ? n->sel_anc - 1 : x; if (y > len) y = len;
    *a = x < y ? x : y; *b = x < y ? y : x;
}
static void campo_sel_pon(struct jrt *rt, struct wnode *n, const char *v, int a, int b, int atras)   /* unidades UTF-16 */
{
    if (b < 0) b = 0;
    if (a < 0) a = 0;
    if (a > b) a = b;
    int x = de16(v, a), y = de16(v, b); n->sel = atras ? x : y; n->sel_anc = x == y ? 0 : (atras ? y : x) + 1; n->flags |= WNF_EDITED;
    if (!n->value && n->tag != WT_SELECT) wd_valor(DOC(rt), n, v, wu_strlen(v));
    estado_de(rt, n); touch_on(rt, n);
}
static void set_checked(struct jrt *rt, struct wnode *n, int on)
{
    if ((n->flags & WNF_EDITED) && ((n->flags & WNF_CHECKED) != 0) == (on != 0)) return;                  /* SOMA_1038: ya estaba asi */
    estado_de(rt, n); if (on) n->flags |= WNF_CHECKED; else n->flags &= (uint16_t)~WNF_CHECKED;
    n->flags |= WNF_EDITED;
    const char *t = wd_attr(n, "type");
    if (on && t && wu_strieq(t, "radio")) {
        const char *nm = wd_attr(n, "name");
        if (nm && *nm) {
            struct wnode *root = form_of(n); if (!root) root = DOC(rt)->root;
            struct wnode *ctl[512]; int c = 0; collect_controls(root, ctl, &c, 512);
            for (int i = 0; i < c; i++) if (ctl[i] != n && ctl[i]->tag == WT_INPUT) { const char *t2 = wd_attr(ctl[i], "type"), *n2 = wd_attr(ctl[i], "name"); if (t2 && wu_strieq(t2, "radio") && n2 && wu_streq(n2, nm)) { estado_de(rt, ctl[i]); ctl[i]->flags &= (uint16_t)~WNF_CHECKED; } }      /* SOMA_1298: a todos los del grupo les puede cambiar el :invalid */
        }
    }
    touch_on(rt, n);
}
static void reset_form(struct jrt *rt, struct wnode *f)
{
    for (struct wnode *c = f->first; c; c = c->next) {
        if (c->type != WN_ELEM) continue;
        wd_valor(DOC(rt), c, 0, 0); c->sel_anc = 0; c->flags &= (uint16_t)~(c->tag == WT_OPTION ? WNF_EDITED | WNF_CHECKED : WNF_EDITED); c->f2 &= (uint16_t)~F2_TOCADO;
        if (is_checkable(c)) { if (wd_attr(c, "checked")) c->flags |= WNF_CHECKED; else c->flags &= (uint16_t)~WNF_CHECKED; }
        reset_form(rt, c);
    }
}
/* class tokens */
static jv class_get(struct jrt *rt, struct wnode *n) { const char *c = wd_attr(n, "class"); return S(rt, c ? c : ""); }
static int cl_has(const char *list, const char *tok, uint32_t tl)
{
    const char *p = list ? list : "";
    while (*p) { while (wu_isspace(*p)) p++; const char *s = p; while (*p && !wu_isspace(*p)) p++; if ((uint32_t)(p - s) == tl && !memcmp(s, tok, tl)) return 1; }
    return 0;
}
static void cl_edit(struct jrt *rt, struct wnode *n, const char *tok, uint32_t tl, int add)
{
    const char *cur = wd_attr(n, "class"); struct wb b = {0}; const char *p = cur ? cur : ""; int has = 0;
    while (*p) {
        while (wu_isspace(*p)) p++;
        const char *s = p; while (*p && !wu_isspace(*p)) p++;
        if (p == s) break;
        if ((uint32_t)(p - s) == tl && !memcmp(s, tok, tl)) { has = 1; if (!add) continue; }
        if (b.len) wb_addc(&b, ' ');
        wb_addn(&b, s, (uint32_t)(p - s));
    }
    if (add && !has) { if (b.len) wb_addc(&b, ' '); wb_addn(&b, tok, tl); }
    if (cur ? mo148_diff(cur, b.p ? b.p : "") : (b.len != 0)) {
        wd_set_attr(DOC(rt), n, "class", dupn(rt, b.p ? b.p : "", b.len));
        mo148_emit(rt, n, "attributes", "class", cur); touch_on(rt, n);
    }
    wb_free(&b);
}
static void check_token(struct jrt *rt, jstr *t)
{
    if (!t->len) js_throw_err(rt, E_ERROR, "SyntaxError: el token no puede estar vacio");
    for (uint32_t i = 0; i < t->len; i++) if (wu_isspace(t->d[i])) js_throw_err(rt, E_ERROR, "InvalidCharacterError: el token contiene espacios");
}

/* ------------------------------------------------------------ URLs y geometria */
static jv abs_url(struct jrt *rt, const char *v)
{
    char out[WN_URL_MAX + 64]; const char *base = DOC(rt)->base[0] ? DOC(rt)->base : DOM(rt)->url;
    if (!v || !*v) return S(rt, base);
    if (wu_startsi(v, "data:")) return S(rt, v);                       /* SOMA_1008: entera, aunque no quepa en out */
    if (wn_url_resolve(base, v, out, sizeof out) != 0) return S(rt, v);
    return S(rt, out);
}
static void node_rect(struct jrt *rt, struct wnode *n, int *x, int *y, int *w, int *h)
{
    *x = *y = *w = *h = 0;
    if (HOST(rt) && HOST(rt)->layout_rect) HOST(rt)->layout_rect(HOST(rt)->ud, n, x, y, w, h);
}
static int doc_alto(struct jrt *rt, int vh)                                /* alto del documento entero */
{
    struct wlcaja c; int a = HOST(rt)->caja(HOST(rt)->ud, DOC(rt)->html, &c) ? c.sh > c.h ? c.sh : c.h : 0;
    return a > vh ? a : vh;
}
static void view_info(struct jrt *rt, int *w, int *h, int *sx, int *sy)
{
    *w = 800; *h = 600; *sx = *sy = 0;
    if (HOST(rt) && HOST(rt)->viewport) HOST(rt)->viewport(HOST(rt)->ud, w, h, sx, sy);
}
static jv link_part(struct jrt *rt, struct wnode *n, int which)
{
    jv h = abs_url(rt, wd_attr(n, "href")); struct wn_url u; char tmp[WN_URL_MAX + 64];
    if (wn_url_parse(h.u.s->d, &u) != 0) return S(rt, "");
    switch (which) {
    case 0: wu_copy(tmp, u.scheme, sizeof tmp); wu_copy(tmp + wu_strlen(tmp), ":", 2); return S(rt, tmp);
    case 1: case 2: case 7: {
        int dp = (wu_streq(u.scheme, "http") && u.port == 80) || (wu_streq(u.scheme, "https") && u.port == 443) || u.port <= 0;
        if (which == 2) return S(rt, u.host);
        uint32_t k = 0; if (which == 7) { k = wu_copy(tmp, u.scheme, sizeof tmp); k += wu_copy(tmp + k, "://", sizeof tmp - k); }
        k += wu_copy(tmp + k, u.host, sizeof tmp - k);
        if (!dp) { tmp[k++] = ':'; k += (uint32_t)wu_itoa(u.port, tmp + k); }
        tmp[k] = 0; return S(rt, tmp);
    }
    case 3: { tmp[0] = 0; int dp = (wu_streq(u.scheme, "http") && u.port == 80) || (wu_streq(u.scheme, "https") && u.port == 443) || u.port <= 0; if (!dp) wu_itoa(u.port, tmp); return S(rt, tmp); }
    case 4: case 5: {
        const char *q = wu_strchr(u.path, '?');
        if (which == 4) return Sn(rt, u.path, q ? (uint32_t)(q - u.path) : wu_strlen(u.path));
        return S(rt, q && q[1] ? q : "");
    }
    case 6: { const char *z = h.t == JT_STR ? wu_strchr(h.u.s->d, '#') : 0; return S(rt, z && z[1] ? z : ""); }      /* SOMA_1039: entero: se cortaba a 127 letras */
    }
    return S(rt, "");
}

/* ------------------------------------------------------------ atributos reflejados */
enum { AK_STR, AK_URL, AK_BOOL, AK_INT };
struct attrdef { const char *prop, *attr; int kind; };
static const struct attrdef ATTRS[] = {
    { "src", "src", AK_URL }, { "href", "href", AK_URL }, { "action", "action", AK_URL }, { "poster", "poster", AK_URL }, { "alt", "alt", AK_STR }, { "name", "name", AK_STR },
    { "placeholder", "placeholder", AK_STR }, { "rel", "rel", AK_STR }, { "target", "target", AK_STR }, { "method", "method", AK_STR }, { "htmlFor", "for", AK_STR }, { "content", "content", AK_STR },
    { "charset", "charset", AK_STR }, { "media", "media", AK_STR }, { "width", "width", AK_INT }, { "height", "height", AK_INT }, { "colSpan", "colspan", AK_INT }, { "rowSpan", "rowspan", AK_INT },
    { "maxLength", "maxlength", AK_INT }, { "min", "min", AK_STR }, { "max", "max", AK_STR }, { "step", "step", AK_STR }, { "pattern", "pattern", AK_STR }, { "accept", "accept", AK_STR },
    { "autocomplete", "autocomplete", AK_STR }, { "role", "role", AK_STR }, { "download", "download", AK_STR }, { "async", "async", AK_BOOL }, { "defer", "defer", AK_BOOL },
    { "disabled", "disabled", AK_BOOL }, { "readOnly", "readonly", AK_BOOL }, { "required", "required", AK_BOOL }, { "multiple", "multiple", AK_BOOL }, { "autofocus", "autofocus", AK_BOOL },
    { "open", "open", AK_BOOL }, { "noValidate", "novalidate", AK_BOOL }, { "crossOrigin", "crossorigin", AK_STR }, { "integrity", "integrity", AK_STR }, { "srcset", "srcset", AK_STR },
    { "sizes", "sizes", AK_STR }, { "loading", "loading", AK_STR }, { "decoding", "decoding", AK_STR }, { "referrerPolicy", "referrerpolicy", AK_STR }, { "enctype", "enctype", AK_STR },
    { "label", "label", AK_STR }, { "wrap", "wrap", AK_STR }, { "cols", "cols", AK_INT }, { "rows", "rows", AK_INT }, { "size", "size", AK_INT }, { "start", "start", AK_INT },
    { "scope", "scope", AK_STR }, { "title", "title", AK_STR }, { "lang", "lang", AK_STR }, { "dir", "dir", AK_STR }, { "accessKey", "accesskey", AK_STR }, { "slot", "slot", AK_STR },
    { "useMap", "usemap", AK_STR }, { "httpEquiv", "http-equiv", AK_STR }, { "nonce", "nonce", AK_STR }, { "inputMode", "inputmode", AK_STR }, { "autocapitalize", "autocapitalize", AK_STR },
    { "controls", "controls", AK_BOOL }, { "loop", "loop", AK_BOOL }, { "muted", "muted", AK_BOOL }, { "autoplay", "autoplay", AK_BOOL }, { "preload", "preload", AK_STR },
    { "frameBorder", "frameborder", AK_STR }, { "allowFullscreen", "allowfullscreen", AK_BOOL }, { "sandbox", "sandbox", AK_STR }, { "align", "align", AK_STR }, { "bgColor", "bgcolor", AK_STR },
    { "valign", "valign", AK_STR }, { "border", "border", AK_STR }, { "cellPadding", "cellpadding", AK_STR }, { "cellSpacing", "cellspacing", AK_STR }, { "noModule", "nomodule", AK_BOOL },
    { "as", "as", AK_STR }, { "hreflang", "hreflang", AK_STR }, { "ping", "ping", AK_STR }, { "span", "span", AK_INT }, { "dateTime", "datetime", AK_STR }, { "cite", "cite", AK_STR },
    { "acceptCharset", "accept-charset", AK_STR }, { "formAction", "formaction", AK_URL }, { "formMethod", "formmethod", AK_STR }, { "formTarget", "formtarget", AK_STR }, { "enterKeyHint", "enterkeyhint", AK_STR },
    { 0, 0, 0 }
};
#define ATTR_BASE 1000
static void node_changed_attr(struct jrt *rt, struct wnode *n, const char *name, int on);
static jv attr_prop(struct jrt *rt, struct wnode *n, const struct attrdef *a, int argc, jv *args)
{
    if (argc > 0) {
        const char *old = wd_attr(n, a->attr);
        if (n->tag == WT_SCRIPT && wu_streq(a->attr, "async")) n->f2 &= (uint16_t)~F2_DIN;   /* SOMA_993: async = false: en el orden en que se pusieron */
        if (a->kind == AK_BOOL) { if (js_truthy(args[0])) wd_set_attr(DOC(rt), n, a->attr, ""); else wd_del_attr(n, a->attr); if (!old != !js_truthy(args[0])) node_changed_attr(rt, n, a->attr, js_truthy(args[0])); }   /* SOMA_972: disabled = false tambien quita lo del nodo */
        else { jstr *s = js_tostr(rt, args[0]); wd_set_attr(DOC(rt), n, a->attr, dupn(rt, s->d, s->len)); }
        if (old || wd_attr(n, a->attr)) mo148_emit(rt, n, "attributes", a->attr, old);
        if (mo148_diff(old, wd_attr(n, a->attr))) touch_on(rt, n);
        return jundef();   /* SOMA_352 */
    }
    const char *v = wd_attr(n, a->attr);
    if (n->tag == WT_IMG && a->kind == AK_INT && (wu_streq(a->attr, "width") || wu_streq(a->attr, "height"))) {
        /* SOMA_346_NAVEGADOR_RENDER: img.width/height = la caja si se dibuja; si no (new Image()), el tamano natural; si no, el atributo */
        int x, y, w, h; if (n->box) { node_rect(rt, n, &x, &y, &w, &h); if (w > 0 || h > 0) return jint(wu_streq(a->attr, "width") ? w : h); }
        int iw = 0, ih = 0; if (HOST(rt) && HOST(rt)->img_info && HOST(rt)->img_info(HOST(rt)->ud, n, &iw, &ih) == 2) return jint(wu_streq(a->attr, "width") ? iw : ih);
    }
    switch (a->kind) {
    case AK_BOOL: return jbool(v != 0 || (n->tag == WT_SCRIPT && (n->f2 & F2_DIN) && wu_streq(a->attr, "async")));
    case AK_URL: return v ? abs_url(rt, v) : S(rt, "");
    case AK_INT: if (a->attr[3] == 's' && a->attr[4] == 'p') { int q = v ? wu_atoi(v) : 1; return jint(q < 1 ? 1 : q); }      /* colspan, rowspan */
        if (!v) return jint(a->attr[0] == 'c' && a->attr[1] == 'o' && a->attr[2] == 'l' && a->attr[3] == 's' ? 20 : (a->attr[0] == 'r' ? 2 : (a->attr[0] == 's' ? (n->tag == WT_SELECT ? 0 : 20) : (a->attr[0] == 'm' ? -1 : 0))));
        return jint(wu_atoi(v));
    default: return S(rt, v ? v : "");
    }
}

/* ------------------------------------------------------------ propiedades de nodo */
enum {
    P_NODETYPE = 1, P_NODENAME, P_NODEVALUE, P_PARENTNODE, P_PARENTELEMENT, P_CHILDNODES, P_FIRSTCHILD, P_LASTCHILD, P_NEXTSIB, P_PREVSIB, P_OWNERDOC, P_ISCONNECTED, P_TEXTCONTENT, P_BASEURI,
    P_TAGNAME, P_LOCALNAME, P_NS, P_ID, P_CLASSNAME, P_CHILDREN, P_FIRSTELEM, P_LASTELEM, P_NEXTELEM, P_PREVELEM, P_CHILDCOUNT, P_INNERHTML, P_OUTERHTML, P_INNERTEXT, P_CLASSLIST, P_STYLE, P_DATASET, P_ATTRIBUTES,
    P_OFFSETW, P_OFFSETH, P_OFFSETT, P_OFFSETL, P_OFFSETPARENT, P_CLIENTW, P_CLIENTH, P_CLIENTT, P_CLIENTL, P_SCROLLW, P_SCROLLH, P_SCROLLT, P_SCROLLL, P_TABINDEX, P_HIDDEN, P_CONTENTEDITABLE, P_ISCE, P_SHADOWROOT,
    P_VALUE, P_CHECKED, P_DEFCHECKED, P_DEFVALUE, P_SELECTED, P_SELINDEX, P_OPTIONS, P_FORM, P_ELEMENTS, P_LENGTH, P_FILES, P_INDETERMINATE, P_SELSTART, P_SELEND, P_VALIDITY, P_WILLVALIDATE, P_TEXT, P_TYPE,
    P_LABELS, P_NATW, P_NATH, P_COMPLETE, P_CURRENTSRC, P_CONTENTWINDOW, P_CONTENTDOC, P_ROWS_UNUSED, P_VALUEASNUMBER, P_SELECTEDOPTIONS, P_INDEX, P_CELLS_UNUSED,
    P_LINK0 = 200,
    P_DOCELEM = 300, P_HEAD, P_BODY, P_TITLE, P_URL, P_DOMAIN, P_REFERRER, P_COOKIE, P_READYSTATE, P_CHARSET, P_CONTENTTYPE, P_COMPAT, P_DEFVIEW, P_ACTIVEEL, P_FORMS, P_IMAGES, P_LINKS, P_SCRIPTS, P_ALL,
    P_STYLESHEETS, P_FONTS, P_DOCHIDDEN, P_VISIBILITY, P_LASTMOD, P_DOCTYPE, P_SCROLLINGEL, P_EMBEDS, P_CURRENTSCRIPT
};
static jv text_of(struct jrt *rt, struct wnode *n)
{
    if (n->type == WN_TEXT || n->type == WN_COMMENT) return Sn(rt, n->name ? n->name : "", n->tlen);
    struct wb b = {0}; wd_text_content(n, &b); jv r = Sn(rt, b.p ? b.p : "", b.len); wb_free(&b); return r;
}
/* SOMA_188: innerText segun la maquetacion (algoritmo "rendered text collection" simplificado, como Chrome):
   omite display:none, visibility:hidden, <script>/<style>/<template>; colapsa espacios segun white-space; saltos por
   bloques (2 en <p>), <br>, tabuladores entre celdas; aplica text-transform. Sin estilo calculado: textContent. */
struct itx { struct wb *b; int req; int ws_pending; };
static void itx_flush(struct itx *x)
{
    if (x->req && x->b->len) { while (x->b->len && x->b->p[x->b->len - 1] == ' ') x->b->len--; for (int i = 0; i < x->req; i++) wb_addc(x->b, '\n'); }
    x->req = 0;
}
static void itx_req(struct itx *x, int n) { if (n > x->req) x->req = n; }
static void itx_text(struct itx *x, const struct wstyle *ps, const char *t, uint32_t n)
{
    int ws = ps ? ps->white_space : 0, tt = ps ? ps->text_transform : 0;
    int pre = ws == WS_PRE || ws == WS_PRE_WRAP, keepnl = pre || ws == WS_PRE_LINE;
    for (uint32_t i = 0; i < n; i++) {
        char c = t[i];
        if (!pre && (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f')) {
            if (c == '\n' && keepnl) { x->ws_pending = 0; itx_flush(x); wb_addc(x->b, '\n'); continue; }
            x->ws_pending = 1; continue;
        }
        if (c == '\r') continue;
        if (x->req) { x->ws_pending = 0; itx_flush(x); }
        if (x->ws_pending) { x->ws_pending = 0; if (x->b->len && x->b->p[x->b->len - 1] != '\n' && x->b->p[x->b->len - 1] != ' ' && x->b->p[x->b->len - 1] != '\t') wb_addc(x->b, ' '); }
        if (tt == 1 && c >= 'a' && c <= 'z') c = (char)(c - 32); else if (tt == 2 && c >= 'A' && c <= 'Z') c = (char)(c + 32);
        else if (tt == 3 && c >= 'a' && c <= 'z' && (!x->b->len || x->b->p[x->b->len - 1] == ' ' || x->b->p[x->b->len - 1] == '\n')) c = (char)(c - 32);
        wb_addc(x->b, c);
    }
}
static void itx_walk(struct itx *x, struct wnode *n, int depth)
{
    if (depth > 400) return;
    for (struct wnode *c = n->first; c; c = c->next) {
        if (c->type == WN_TEXT) { const struct wstyle *ps = n->st; if (ps && ps->visibility) continue; if (c->tlen) itx_text(x, ps, c->name, c->tlen); continue; }
        if (c->type != WN_ELEM) continue;
        const struct wstyle *s = c->st;
        if (!s || s->display == D_NONE) continue;
        int t = c->tag;
        if (t == WT_SCRIPT || t == WT_STYLE || t == WT_TEMPLATE || t == WT_HEAD || t == WT_NOSCRIPT) continue;
        if (t == WT_BR) { x->ws_pending = 0; if (x->req) itx_flush(x); wb_addc(x->b, '\n'); continue; }
        int d = s->display, blockish = d == D_BLOCK || d == D_LIST_ITEM || d == D_FLEX || d == D_GRID || d == D_TABLE || d == D_TABLE_CAPTION || d == D_TABLE_GROUP;
        if (n->st && (n->st->display == D_FLEX || n->st->display == D_INLINE_FLEX || n->st->display == D_GRID || n->st->display == D_INLINE_GRID)) blockish = 1;   /* hijos de flex/grid: bloques */
        int rq = t == WT_P ? 2 : (blockish || d == D_TABLE_ROW) ? 1 : 0;
        if (rq) { x->ws_pending = 0; itx_req(x, rq); }
        if (c->tag == WT_INPUT || c->tag == WT_TEXTAREA || c->tag == WT_SELECT || c->tag == WT_IMG) { if (c->tag != WT_IMG && c->tag != WT_INPUT) {} }
        else if (c->tag != WT_TEXTAREA) itx_walk(x, c, depth + 1);
        if (rq) { x->ws_pending = 0; itx_req(x, rq); }
        if (d == D_TABLE_CELL) { struct wnode *nx = c->next; while (nx && nx->type != WN_ELEM) nx = nx->next; if (nx) { x->ws_pending = 0; if (x->req) itx_flush(x); wb_addc(x->b, '\t'); } }
    }
}
static jv inner_text(struct jrt *rt, struct wnode *n)
{
    if (n->type != WN_ELEM) return text_of(rt, n);
    char tmp[16]; if (HOST(rt) && HOST(rt)->computed) HOST(rt)->computed(HOST(rt)->ud, n, "display", tmp, sizeof tmp);   /* estilo al dia */
    if (!n->st || n->st->display == D_NONE || !(n->flags & WNF_INDOC) || n->tag == WT_SCRIPT || n->tag == WT_STYLE) return text_of(rt, n);
    for (struct wnode *a = n->parent; a; a = a->parent) if (a->type == WN_ELEM && a->st && a->st->display == D_NONE) return text_of(rt, n);
    struct wb b = {0}; struct itx x = { &b, 0, 0 };
    itx_walk(&x, n, 0);
    while (b.len && (b.p[b.len - 1] == ' ')) b.len--;   /* espacios finales colapsables */
    jv r = Sn(rt, b.p ? b.p : "", b.len); wb_free(&b); return r;
}
static void set_text(struct jrt *rt, struct wnode *n, jstr *s)
{
    if (n->type == WN_TEXT || n->type == WN_COMMENT) {
        if (n->tlen == s->len && n->name && !memcmp(n->name, s->d, s->len)) return;   /* SOMA_352: el mismo texto (un reloj que no ha cambiado) */
        if (n->type == WN_TEXT && wd_cambio && (n->flags & WNF_INDOC)) wd_cambio(DOC(rt), n, 4, 0, 0, 0);      /* SOMA_1034: nodeValue y data tambien mueven */
        const char *q = wd_cad(DOC(rt), s->d, s->len); if (!q) js_throw_err(rt, E_RANGE, "memoria agotada");
        if (!(n->parent && n->parent->type == WN_ELEM && (n->parent->tag == WT_STYLE || n->parent->tag == WT_SCRIPT || n->parent->tag == WT_TITLE))) wd_cad_tira(DOC(rt), n->name);
        n->name = q; n->tlen = s->len;
    }
    else { while (n->first) wd_remove(n->first); if (s->len) wd_append(n, wd_new_text(DOC(rt), s->d, s->len)); }
    touch_on(rt, n);
}
static void set_text(struct jrt *rt, struct wnode *n, jstr *s);
static void set_inner_html(struct jrt *rt, struct wnode *n, jstr *s)
{
    /* SOMA_859_WEBS: <script> y <style> son texto crudo: script.innerHTML = '...r<t;r++...' (BBC, stub de __tcfapi) no se analiza
     * como HTML; antes '<t' abria una etiqueta y el script quedaba roto («se esperaba ';'») */
    if (n->type == WN_ELEM && (n->tag == WT_SCRIPT || n->tag == WT_STYLE)) { set_text(rt, n, s); return; }
    struct wnode *sig = wd_por_llegar(DOC(rt), n), *luego = 0;             /* SOMA_1124: lo que aun no ha llegado se aparta y vuelve a ir detras */
    if (sig && (luego = wd_new_elem(DOC(rt), "div", 3)) != 0) { while (sig) { struct wnode *k = sig; sig = sig->next; wd_remove(k); wd_append(luego, k); } }
    while (n->first) wd_remove(n->first);
    if (s->len) {
        wd_parse_fragment(DOC(rt), n, s->d, s->len);
        for (struct wnode *k = n->first; k; k = k->next) mark_fragment_scripts_inert(k);
    }
    if (luego) { DOC(rt)->analiza = n->last; while (luego->first) { struct wnode *k = luego->first; wd_remove(k); wd_append(n, k); } }
    touch_on(rt, n);
}
static jv doc_collect(struct jrt *rt, int kind)
{
    static const char *const T[] = { "form", "img", 0, "script", "*", "embed" }, *const D[] = { "\377\376cf", "\377\376ci", 0, "\377\376cs", "\377\376ct", "\377\376ce" };
    if (T[kind]) return lista_viva(rt, DOC(rt)->root, HK_L_TAG, js_str_cstr(rt, T[kind]), D[kind]);   /* SOMA_971: vivas, con document.forms.nombre */
    int cap; struct wnode **buf = nbuf(rt, &cap); int c = 0; struct wnode *r = DOC(rt)->root;
    switch (kind) {
    case 0: collect_tag(r, "form", 0, buf, &c, cap); break;
    case 1: collect_tag(r, "img", 0, buf, &c, cap); break;
    case 2: { int n = 0; collect_tag(r, "a", 0, buf, &n, cap); for (int i = 0; i < n; i++) if (wd_attr(buf[i], "href")) buf[c++] = buf[i]; break; }
    case 3: collect_tag(r, "script", 0, buf, &c, cap); break;
    case 4: collect_tag(r, "", 1, buf, &c, cap); break;
    case 5: collect_tag(r, "embed", 0, buf, &c, cap); break;
    }
    jv v = nodelist_free(rt, buf, c); v.u.o->proto = DOM(rt)->p_coleccion; return v;
}
/* SOMA_188: elemento del espacio de nombres SVG (<svg> o dentro, salvo <foreignObject>) */
static int svg_ns(const struct wnode *n) { return wd_es_svg(n); }
static jv nodelist_free(struct jrt *rt, struct wnode **ns, int n) { jv r = nodelist(rt, ns, n); kfree(ns); return r; }
static jv node_prop(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    if (magic >= ATTR_BASE && !node_or_null(thisv) && thisv.t == JT_OBJ) {
        /* SOMA 188B: los atributos reflejados viven todos en HTMLElement.prototype (en un navegador, cada uno en su interfaz: async solo en
         * HTMLScriptElement). Un prototipo que hereda de HTMLElement y define un metodo con ese nombre (Polymer: proto.async = function) no
         * debe tropezar con el setter: se crea la propiedad propia, como si el accesor no existiera para ese objeto. */
        if (argc > 0) { js_def(rt, thisv.u.o, js_intern_c(rt, ATTRS[magic - ATTR_BASE].prop), ARG(0), 0); return jundef(); }
        return jundef();
    }
    struct wnode *n = tonode(rt, thisv); int set = argc > 0; jv a0 = ARG(0); struct dom *dm = DOM(rt);
    if (magic >= ATTR_BASE) return attr_prop(rt, n, &ATTRS[magic - ATTR_BASE], argc, args);
    if (magic >= P_LINK0 && magic < P_LINK0 + 8) { if (set) { wd_set_attr(DOC(rt), n, "href", dupn(rt, js_tostr(rt, a0)->d, js_tostr(rt, a0)->len)); touch_on(rt, n); return jundef(); } return link_part(rt, n, magic - P_LINK0); }
    switch (magic) {
    case P_NODETYPE: return jint(n == DOC(rt)->root ? 9 : is_frag(n) ? 11 : n->type);
    case P_NODENAME: if (n->type == WN_ELEM && !is_frag(n) && ((n->flags & WNF_XML) || svg_ns(n))) return S(rt, wd_nombre(n));
        if (n->type == WN_ELEM && !is_frag(n)) { char u[160]; uint32_t i = 0; for (; n->name[i] && i < 158; i++) u[i] = (char)((n->name[i] >= 'a' && n->name[i] <= 'z') ? n->name[i] - 32 : n->name[i]); u[i] = 0; return S(rt, u); }
        return S(rt, n->type == WN_TEXT ? "#text" : n->type == WN_COMMENT ? "#comment" : n->type == WN_DOC ? "#document" : "#document-fragment");
    case P_NS: if (n->type != WN_ELEM || is_frag(n)) return jnull();
        if (n->flags & WNF_XML) { const char *dp = wu_strchr(n->name, ':'); char k[80]; wu_copy(k, "xmlns", sizeof k); if (dp) { k[5] = ':'; uint32_t l = (uint32_t)(dp - n->name); if (l > 60) l = 60; memcpy(k + 6, n->name, l); k[6 + l] = 0; } for (const struct wnode *a = n; a; a = a->parent) { const char *v = a->type == WN_ELEM ? wd_attr(a, k) : 0; if (v) return *v ? S(rt, v) : jnull(); } return jnull(); } return S(rt, svg_ns(n) ? "http://www.w3.org/2000/svg" : "http://www.w3.org/1999/xhtml");   /* SOMA_188 */
    case P_TAGNAME: if (svg_ns(n) || (n->flags & WNF_XML)) return S(rt, wd_nombre(n)); { char u[160]; uint32_t i = 0; for (; n->name[i] && i < 158; i++) u[i] = (char)((n->name[i] >= 'a' && n->name[i] <= 'z') ? n->name[i] - 32 : n->name[i]); u[i] = 0; return S(rt, u); }
    case P_LOCALNAME: { const char *dp = (n->flags & WNF_XML) ? wu_strchr(n->name, ':') : 0; return S(rt, dp ? dp + 1 : wd_nombre(n)); }
    case P_NODEVALUE: if (set) { if (n->type == WN_TEXT || n->type == WN_COMMENT) {
            const char *old = n->name; jstr *nv = IS_NULLISH(a0) ? rt->s_empty : js_tostr(rt, a0); wd_texto_cambia(n, 0, js_u16len_n(old ? old : "", n->tlen), js_u16len(nv)); set_text(rt, n, nv);
            mo148_emit(rt, n, "characterData", 0, old);
        } return jundef(); } return (n->type == WN_TEXT || n->type == WN_COMMENT) ? text_of(rt, n) : jnull();
    case P_PARENTNODE: return wd_is_shadow_root(n) ? jnull() : W(rt, n->parent);   /* SOMA_188: la raiz sombra no tiene padre */
    case P_PARENTELEMENT: return (is_elem(n->parent) && !wd_is_shadow_root(n)) ?   /* SOMA_1008: un fragmento no es un elemento */ W(rt, n->parent) : jnull();
    case P_CHILDNODES: return lista_viva(rt, n, HK_L_NODOS, 0, "\377\376ln");
    case P_CHILDREN: return lista_viva(rt, n, HK_L_HIJOS, 0, "\377\376lh");
    case P_FIRSTCHILD: return W(rt, n->first);
    case P_LASTCHILD: return W(rt, n->last);
    case P_NEXTSIB: return W(rt, n->next);
    case P_PREVSIB: return W(rt, n->prev);
    case P_FIRSTELEM: return W(rt, first_elem(n));
    case P_LASTELEM: return W(rt, last_elem(n));
    case P_NEXTELEM: return W(rt, next_elem(n));
    case P_PREVELEM: return W(rt, prev_elem(n));
    case P_CHILDCOUNT: { int c = 0; for (struct wnode *k = n->first; k; k = k->next) if (k->type == WN_ELEM) c++; return jint(c); }
    case P_OWNERDOC: { if (n->type == WN_DOC) return jnull(); struct wnode *t = n; while (t->parent) t = t->parent;
        if (is_frag(t) && t->js && js_pos((jobj *)t->js, Kc(rt, "__tplc")) >= 0) { jv f = js_get_c(rt, jobjv(rt->global), "__inerte"); if (js_is_callable(f)) return js_call(rt, f, jundef(), 0, 0); }   /* contenido de <template> */
        return W(rt, t->type == WN_DOC ? t : DOC(rt)->root); }   /* SOMA_971 */
    case P_ISCONNECTED: { const struct wnode *r = n; if (!(n->flags & WNF_INDOC)) while (r->parent) r = r->parent; return jbool((n->flags & WNF_INDOC) || r->type == WN_DOC); }   /* SOMA_1003: tambien en otro documento */
    case P_BASEURI: return S(rt, DOC(rt)->base[0] ? DOC(rt)->base : dm->url);
    case P_TEXTCONTENT: case P_INNERTEXT: if (set) { set_text(rt, n, js_tostr(rt, a0)); return jundef(); } if (n->type == WN_DOC) return jnull();
        if (magic == P_INNERTEXT && !web_feat_off("innertext")) return inner_text(rt, n);   /* SOMA_188 (soma.innertext=off: como antes) */
        return text_of(rt, n);
    case P_ID: if (set) { jstr *s = js_tostr(rt, a0); const char *old = wd_attr(n, "id");
        wd_set_attr(DOC(rt), n, "id", dupn(rt, s->d, s->len));
        mo148_emit(rt, n, "attributes", "id", old); if (mo148_diff(old, wd_attr(n, "id"))) touch_on(rt, n);
        return jundef(); } { const char *v = wd_attr(n, "id"); return S(rt, v ? v : ""); }
    case P_CLASSNAME: if (set) { jstr *s = js_tostr(rt, a0); const char *old = wd_attr(n, "class");
        wd_set_attr(DOC(rt), n, "class", dupn(rt, s->d, s->len));
        mo148_emit(rt, n, "attributes", "class", old); if (mo148_diff(old, wd_attr(n, "class"))) touch_on(rt, n);
        return jundef(); } return class_get(rt, n);
    case P_INNERHTML:
        if (set) { set_inner_html(rt, n, js_tostr(rt, a0)); return jundef(); }
        { struct wb b = {0}; s_pl_rt = rt; s_pl_n = 0; wd_html_hasta(n, &b, 1, DOC(rt)->analiza); s_pl_rt = 0; jv r = Sn(rt, b.p ? b.p : "", b.len); wb_free(&b); return r; }
    case P_OUTERHTML:
        if (set) {
            struct wnode *p = n->parent; if (!p) return jundef(); jstr *s = js_tostr(rt, a0);
            struct wnode *tmp = p->type == WN_ELEM && p->tag != WT_NONE ? wd_new_elem(DOC(rt), p->name, wu_strlen(p->name)) : wd_new_elem(DOC(rt), "div", 3);      /* SOMA_1127: el sitio cuenta: un <tr> solo vale dentro de una tabla */
            if (!tmp) js_throw_err(rt, E_RANGE, "memoria agotada");
            wd_parse_fragment_en(DOC(rt), tmp, p, s->d, s->len); mark_fragment_scripts_inert(tmp);
            while (tmp->first) { struct wnode *k = tmp->first; wd_remove(k); wd_insert_before(p, k, n); }
            wd_remove(n); touch_dom(rt); return jundef();
        }
        { struct wb b = {0}; s_pl_rt = rt; s_pl_n = 0; wd_html_hasta(n, &b, 0, DOC(rt)->analiza); s_pl_rt = 0; jv r = Sn(rt, b.p ? b.p : "", b.len); wb_free(&b); return r; }
    case P_CLASSLIST: { jobj *w = n->js; jv c = js_get(rt, jobjv(w), Kc(rt, "\377\376cl")); if (c.t == JT_OBJ) return c; c = hostobj(rt, dm->p_classlist, HK_CLASSLIST, n, 1); js_def(rt, w, Kc(rt, "\377\376cl"), c, 0); return c; }
    case P_STYLE: {
        jobj *w = n->js;
        if (set) { jstr *s = js_tostr(rt, a0); const char *old = wd_attr(n, "style");
            wd_set_attr(DOC(rt), n, "style", dupn(rt, s->d, s->len));
            mo148_emit(rt, n, "attributes", "style", old); if (mo148_diff(old, wd_attr(n, "style"))) touch_on(rt, n);
            return jundef(); }
        jv c = js_get(rt, jobjv(w), Kc(rt, "\377\376st")); if (c.t == JT_OBJ) return c; c = hostobj(rt, dm->p_style, HK_STYLE, n, 1); js_def(rt, w, Kc(rt, "\377\376st"), c, 0); return c;
    }
    case P_DATASET: { jobj *w = n->js; jv c = js_get(rt, jobjv(w), Kc(rt, "\377\376ds")); if (c.t == JT_OBJ) return c; c = hostobj(rt, dm->p_dataset, HK_DATASET, n, 1); js_def(rt, w, Kc(rt, "\377\376ds"), c, 0); return c; }
    case P_ATTRIBUTES: {
        jobj *a = js_arr_new(rt, 8); a->proto = dm->p_nodelist;
        for (struct wattr *t = n->attrs; t; t = t->next) { jobj *o = js_obj_new(rt, dm->p_node ? rt->p_object : rt->p_object); js_set_c(rt, o, "name", S(rt, t->name)); js_set_c(rt, o, "nodeName", S(rt, t->name)); js_set_c(rt, o, "value", S(rt, t->val)); js_set_c(rt, o, "nodeValue", S(rt, t->val)); js_set_c(rt, o, "specified", jbool(1)); js_arr_push(rt, a, jobjv(o)); }
        return jobjv(a);
    }
    case P_OFFSETW: case P_OFFSETH: case P_OFFSETT: case P_OFFSETL: case P_CLIENTW: case P_CLIENTH: case P_SCROLLW: case P_SCROLLH: {
        struct wlcaja c;                                                  /* SOMA_962_VISTA: medidas de verdad (antes las tres anchuras eran la misma) */
        if (HOST(rt) && HOST(rt)->caja) {
            int hay = HOST(rt)->caja(HOST(rt)->ud, n, &c), html = n == (DOC(rt)->raro && DOC(rt)->body ? DOC(rt)->body : DOC(rt)->html);
            if (html && magic != P_OFFSETW && magic != P_OFFSETH && magic != P_OFFSETT && magic != P_OFFSETL) {
                int vw, vh, sx, sy; view_info(rt, &vw, &vh, &sx, &sy);
                return jint(magic == P_CLIENTW ? vw : magic == P_CLIENTH ? vh : magic == P_SCROLLW ? (hay && c.w > vw ? c.w : vw) : doc_alto(rt, vh));
            }
            if (!hay) return jint(0);
            switch (magic) { case P_OFFSETW: return jint(c.propia ? c.cw + c.bl + c.br : c.w); case P_OFFSETH: return jint(c.propia ? c.ch + c.bt + c.bb : c.h); case P_OFFSETT: return jint(c.py); case P_OFFSETL: return jint(c.px);
                             case P_CLIENTW: return jint(c.cw); case P_CLIENTH: return jint(c.ch); case P_SCROLLW: return jint(c.sw); default: return jint(c.sh); }
        }
        int x, y, w, h; node_rect(rt, n, &x, &y, &w, &h);
        if (n == DOC(rt)->body || n == DOC(rt)->html) { int vw, vh, sx, sy; view_info(rt, &vw, &vh, &sx, &sy); if (magic == P_CLIENTW) return jint(vw); if (magic == P_CLIENTH) return jint(vh); }
        switch (magic) { case P_OFFSETW: case P_CLIENTW: case P_SCROLLW: return jint(w); case P_OFFSETH: case P_CLIENTH: case P_SCROLLH: return jint(h); case P_OFFSETT: return jint(y); default: return jint(x); }
    }
    case P_CLIENTT: case P_CLIENTL: { struct wlcaja c; if (HOST(rt) && HOST(rt)->caja && HOST(rt)->caja(HOST(rt)->ud, n, &c)) return jint(magic == P_CLIENTT ? c.bt : c.bl); return jint(0); }
    case P_OFFSETPARENT:   /* SOMA_859_WEBS: body y html no tienen (antes body.offsetParent era body: los bucles do{e=e.offsetParent}while(e)
                            * de sticky-js en lavanguardia.com no acababan). offsetTop es respecto a la pagina, asi que el padre es body */
        if (n == DOC(rt)->body || n == DOC(rt)->html || !DOC(rt)->body) return jnull();
        { const struct wnode *a = n->parent; while (a && a->type == WN_ELEM) a = a->parent; if (!a || a->type != WN_DOC) return jnull(); }
        { struct wlcaja c; if (HOST(rt) && HOST(rt)->caja) return HOST(rt)->caja(HOST(rt)->ud, n, &c) && c.padre ? W(rt, c.padre) : jnull(); }   /* SOMA_962_VISTA */
        return W(rt, DOC(rt)->body);
    case P_SCROLLT: case P_SCROLLL: if (n != DOC(rt)->body && n != DOC(rt)->html) {   /* SOMA_181, SOMA_962 y SOMA_988: de cajas con overflow; como mucho hasta el final, y avisa con "scroll" */
            int32_t *w = magic == P_SCROLLT ? &n->scy : &n->scx; struct wlcaja c; int hay = HOST(rt) && HOST(rt)->caja, m = hay && HOST(rt)->caja(HOST(rt)->ud, n, &c) ? (magic == P_SCROLLT ? c.sh - c.ch : c.sw - c.cw) : 0;
            if (hay && n->st && !(magic == P_SCROLLT ? n->st->overflow_y : n->st->overflow_x) && n->tag != WT_TEXTAREA && n->tag != WT_SELECT) m = 0;
            if (!set) { int v = wc_a_css(*w); return jint(hay && (v > m || (wc_medida() != 100 && m > 0 && *w >= (magic == P_SCROLLT ? c.fy : c.fx))) ? m : v); }      /* SOMA_1338: *w, en puntos; lo demas, en pixeles */
            if (n->st && n->st->suave) { jv f = js_get_c(rt, jobjv(rt->global), "__desliza"); if (js_is_callable(f)) { jv A[3] = { W(rt, n), jint(magic != P_SCROLLT), jnum(js_tonum(rt, a0)) }; (void)js_call(rt, f, jundef(), A, 3); return jundef(); } }      /* SOMA_1124 */
            int64_t v = f64_to_i64(js_tonum(rt, a0)); int32_t nv = v < 0 ? 0 : v > 10000000 ? 10000000 : (int32_t)v; if (hay && nv > m) nv = m;
            nv = wc_medida() == 100 ? nv : wc_de_css(nv) + (hay && nv && nv == m ? 2 : 0);      /* al final del todo, que sea el final (al pintar se recorta) */
            if (n->st && (n->st->snap_t & (magic == P_SCROLLT ? 2 : 1)) && HOST(rt)->engancha) nv = HOST(rt)->engancha(HOST(rt)->ud, n, magic != P_SCROLLT, nv, 0);      /* SOMA_1124 */
            if (nv != *w) { *w = nv; wd_rodo(DOC(rt), n); } return jundef(); }
        if (set) { if (n == DOC(rt)->body || n == DOC(rt)->html) { int vw, vh, sx, sy; view_info(rt, &vw, &vh, &sx, &sy); if (HOST(rt)->scroll_to) HOST(rt)->scroll_to(HOST(rt)->ud, magic == P_SCROLLL ? (int)f64_to_i64(js_tonum(rt, a0)) : sx, magic == P_SCROLLT ? (int)f64_to_i64(js_tonum(rt, a0)) : sy); } return jundef(); }
        { int vw, vh, sx, sy; view_info(rt, &vw, &vh, &sx, &sy); if (n == DOC(rt)->body || n == DOC(rt)->html) return jint(magic == P_SCROLLT ? sy : sx); return jint(0); }
    case P_TABINDEX: if (set) { const char *old = wd_attr(n, "tabindex");
        jstr *s = js_tostr(rt, a0); wd_set_attr(DOC(rt), n, "tabindex", dupn(rt, s->d, s->len));
        mo148_emit(rt, n, "attributes", "tabindex", old); return jundef(); } { const char *v = wd_attr(n, "tabindex"); return jint(v ? wu_atoi(v) : ((n->tag == WT_A || n->tag == WT_INPUT || n->tag == WT_BUTTON || n->tag == WT_SELECT || n->tag == WT_TEXTAREA) ? 0 : -1)); }
    case P_HIDDEN: if (set) { const char *old = wd_attr(n, "hidden");
        if (js_truthy(a0)) wd_set_attr(DOC(rt), n, "hidden", ""); else wd_del_attr(n, "hidden");
        if (old || wd_attr(n, "hidden")) mo148_emit(rt, n, "attributes", "hidden", old);
        if (!old != !wd_attr(n, "hidden")) touch_on(rt, n);
        return jundef(); } return jbool(wd_attr(n, "hidden") != 0);
    case P_CONTENTEDITABLE: if (set) { const char *old = wd_attr(n, "contenteditable");
        jstr *s = js_tostr(rt, a0); wd_set_attr(DOC(rt), n, "contenteditable", dupn(rt, s->d, s->len));
        mo148_emit(rt, n, "attributes", "contenteditable", old); return jundef(); } { const char *v = wd_attr(n, "contenteditable"); return S(rt, v ? (*v ? v : "true") : "inherit"); }
    case P_ISCE: { const char *v = wd_attr(n, "contenteditable"); return jbool(v && (!*v || wu_strieq(v, "true"))); }
    case P_SHADOWROOT: { struct wnode *sr = n->shadow; const char *md = sr ? wd_attr(sr, "mode") : 0; return sr && !(md && wu_streq(md, "closed")) ? W(rt, sr) : jnull(); }   /* SOMA_188 */
    case P_VALUE: {
        if (n->tag == WT_LI || n->tag == WT_PROGRESS || n->tag == WT_METER) { const char *v = wd_attr(n, "value"); return jint(v ? wu_atoi(v) : 0); }
        if (set) { if (n->tag == WT_INPUT) { const char *t = wd_attr(n, "type"); if (t && wu_strieq(t, "file")) return jundef(); } jstr *v = js_tostr(rt, a0); if (n->tag == WT_TEXTAREA) { uint32_t l = v->len; const char *x = wd_sin_cr(v->d, &l); if (x != v->d) { v = js_str_new(rt, x, l); kfree((void *)x); } } set_ctl_value(rt, n, v); return jundef(); }
        jv tmp = jundef(); const char *v = ctl_value(rt, n, &tmp); return S(rt, v);
    }
    case P_DEFVALUE: { const char *v = wd_attr(n, "value"); if (n->tag == WT_TEXTAREA) return text_of(rt, n); return S(rt, v ? v : ""); }
    case P_CHECKED: if (set) { set_checked(rt, n, js_truthy(a0)); return jundef(); } if (n->flags & WNF_CHECKED) return jbool(1); return jbool(!(n->flags & WNF_EDITED) && wd_attr(n, "checked") != 0 && 0);
    case P_DEFCHECKED: return jbool(wd_attr(n, "checked") != 0);
    case P_INDETERMINATE: if (set) { if (js_truthy(a0) != ((n->f2 & F2_MEDIAS) != 0)) { estado_de(rt, n); n->f2 ^= F2_MEDIAS; touch_on(rt, n); } return jundef(); } return jbool((n->f2 & F2_MEDIAS) != 0);
    case P_SELECTED: {
        if (n->tag != WT_OPTION) return jbool(0);
        struct wnode *sel = n->parent; while (sel && sel->tag != WT_SELECT) sel = sel->parent;
        struct wnode *o[1024]; int c = 0, idx = -1; if (sel) { opt_collect(sel, o, &c, 1024); for (int i = 0; i < c; i++) if (o[i] == n) idx = i; }
        if (sel && wd_attr(sel, "multiple")) { if (set) { elegidas_de(rt, sel, o, c); op_elige(n, js_truthy(a0)); elegidas_de(rt, sel, o, c); touch_on(rt, sel); return jundef(); } return jbool(op_elegida(sel, n)); }
        if (set) { if (sel && idx >= 0 && js_truthy(a0)) { elegidas_de(rt, sel, o, c); wl_select_pon(sel, idx); elegidas_de(rt, sel, o, c); } else if (sel && idx >= 0 && sel_index(sel) == idx) { elegidas_de(rt, sel, o, c); wl_select_pon(sel, -1); sel->sel_anc = -1; elegidas_de(rt, sel, o, c); } else if (!sel) op_elige(n, js_truthy(a0)); touch_on(rt, sel ? sel : n); return jundef(); }
        return jbool(sel ? sel_index(sel) == idx : (n->flags & WNF_EDITED) ? (n->flags & WNF_CHECKED) != 0 : wd_attr(n, "selected") != 0);
    }
    case P_SELINDEX: if (set) { int32_t nu = (int32_t)f64_to_i64(js_tonum(rt, a0)); struct wnode *o[1024]; int c = 0; opt_collect(n, o, &c, 1024); elegidas_de(rt, n, o, c); wl_select_pon(n, nu); elegidas_de(rt, n, o, c); touch_on(rt, n); return jundef(); } return jint(n->tag == WT_SELECT ? sel_index(n) : -1);
    case P_INDEX: { struct wnode *sel = n->parent; while (sel && sel->tag != WT_SELECT) sel = sel->parent; if (!sel) return jint(0); struct wnode *o[1024]; int c = 0; opt_collect(sel, o, &c, 1024); for (int i = 0; i < c; i++) if (o[i] == n) return jint(i); return jint(0); }
    case P_OPTIONS: return lista_viva(rt, n, HK_L_OPCIONES, 0, "\377\376lo"); case P_SELECTEDOPTIONS: return lista_viva(rt, n, HK_L_ELEGIDAS, 0, "\377\376le");
    case P_FORM: return W(rt, form_of(n));
    case P_ELEMENTS: return lista_viva(rt, n, HK_L_CONTROLES, 0, "\377\376lc");
    case P_LENGTH:
        if (n->type == WN_TEXT || n->type == WN_COMMENT) return jint(js_u16len_n(n->name, n->tlen));      /* SOMA_185: unidades UTF-16 */
        if (n->tag == WT_SELECT) { struct wnode *o[1024]; int c = 0; opt_collect(n, o, &c, 1024); return jint(c); }
        { struct wnode *buf[512]; int c = 0; controles_de(n, buf, &c, 512); return jint(c); }
    case P_FILES: {                                                /* SOMA_823_SUBIR: los elegidos (nombre, tamano, tipo) */
        jobj *a = js_arr_new(rt, 0); const char *nom, *tipo; uint32_t tam;
        for (int i = 0; wd_archivo && i < 16 && wd_archivo(n, i, &nom, &tam, &tipo); i++) {
            jobj *o = js_obj_new(rt, rt->p_object);
            js_set_c(rt, o, "name", S(rt, nom)); js_set_c(rt, o, "size", jnum(f64_from_i64((int64_t)tam))); js_set_c(rt, o, "type", S(rt, tipo));
            js_set_c(rt, o, "lastModified", jnum(f64_from_i64((int64_t)web_now_ms())));
            js_arr_push(rt, a, jobjv(o));
        }
        return jobjv(a); }
    case P_SELSTART: case P_SELEND: {                              /* SOMA_972: de verdad, con principio y fin */
        if (!con_seleccion(n)) { if (set && !(n->tag == WT_INPUT || n->tag == WT_TEXTAREA)) return jundef(); if (set) js_throw_err(rt, E_ERROR, "InvalidStateError: este campo no tiene seleccion"); return n->tag == WT_INPUT ? jnull() : jundef(); }
        jv tmp = jundef(); const char *v = ctl_value(rt, n, &tmp); int a, b; campo_sel(n, v, &a, &b); a = a16(v, a); b = a16(v, b); if (!set) return jint(magic == P_SELEND ? b : a);
        int q = IS_NULLISH(a0) ? 0 : (int)f64_to_i64(js_tonum(rt, a0)); if (magic == P_SELSTART) { a = q; if (b < a) b = a; } else { b = q; if (a > b) a = b; }
        campo_sel_pon(rt, n, v, a, b, 0); return jundef(); }
    case P_VALIDITY: return jundef();                              /* web_js_formas.js */
    case P_WILLVALIDATE: return jbool(wf_candidato(n));
    case P_TEXT:
        if (n->type == WN_ELEM && n->tag != WT_A && n->tag != WT_SCRIPT && n->tag != WT_OPTION && n->tag != WT_TITLE && !web_feat_off("webcomp")) {
            /* SOMA_188: 'text' solo existe en <a>, <script>, <option> y <title>; en otros es una propiedad normal
               (lit-html asigna .text a componentes antes de mejorarlos: escribia el texto en el DOM visible) */
            if (set) { js_def(rt, thisv.u.o, js_intern_c(rt, "text"), a0, JP_ENUM); return jundef(); }
            return jundef();
        }
        if (set) { set_text(rt, n, js_tostr(rt, a0)); return jundef(); } return text_of(rt, n);
    case P_TYPE: {
        if (set) { jstr *s = js_tostr(rt, a0); const char *old = wd_attr(n, "type");
            wd_set_attr(DOC(rt), n, "type", dupn(rt, s->d, s->len));
            mo148_emit(rt, n, "attributes", "type", old); touch_on(rt, n); return jundef(); }
        const char *v = wd_attr(n, "type"); char low[40]; if (v) lower_copy(v, wu_strlen(v), low, sizeof low);
        if (n->tag == WT_INPUT) return S(rt, v && *v ? low : "text");
        if (n->tag == WT_BUTTON) return S(rt, v && *v ? low : "submit");
        if (n->tag == WT_SELECT) return S(rt, wd_attr(n, "multiple") ? "select-multiple" : "select-one");
        if (n->tag == WT_TEXTAREA) return S(rt, "textarea");
        return S(rt, v ? v : "");
    }
    case P_LABELS: return jobjv(js_arr_new(rt, 0));
    case P_NATW: case P_NATH: case P_COMPLETE: case P_CURRENTSRC: {
        if (magic == P_CURRENTSRC) { int w0, h0; if (n->tag == WT_IMG && HOST(rt) && HOST(rt)->img_info) (void)HOST(rt)->img_info(HOST(rt)->ud, n, &w0, &h0); const char *cs = n->isrc && n->tag == WT_IMG ? n->isrc : wd_attr(n, "src"); return cs && *cs ? abs_url(rt, cs) : S(rt, ""); }
        /* SOMA_346_NAVEGADOR_RENDER: estado y tamano natural de verdad (antes complete siempre era true y naturalWidth era la caja) */
        int iw = 0, ih = 0, ist = HOST(rt) && HOST(rt)->img_info ? HOST(rt)->img_info(HOST(rt)->ud, n, &iw, &ih) : -1;
        if (magic == P_COMPLETE) return jbool(ist != 1);
        if (ist >= 0) return jint(ist == 2 ? (magic == P_NATW ? iw : ih) : 0);
        int x, y, w, h; node_rect(rt, n, &x, &y, &w, &h); return jint(magic == P_NATW ? w : h);
    }
    case P_CONTENTWINDOW: case P_CONTENTDOC: return jnull();
    default: break;
    }
    /* documento */
    struct wdoc *d = DOC(rt);
    if (n->type == WN_DOC && n != d->root) {                           /* SOMA_971: el de DOMParser o createHTMLDocument */
        struct wnode *h = n->first; while (h && h->type != WN_ELEM) h = h->next;
        const char *q = magic == P_HEAD ? "head" : magic == P_BODY ? "body" : magic == P_TITLE ? "title" : 0; struct wnode *f = 0; int c = 0, xml = (n->flags & WNF_XML) != 0;
        if (q && magic != P_TITLE) { for (f = h ? h->first : 0; f && !(f->type == WN_ELEM && wu_streq(f->name, q)); ) f = f->next; if (magic == P_BODY && set) { struct wnode *b = node_or_null(a0); if (f) wd_remove(f); if (b && h) wd_append(h, b); return jundef(); } return W(rt, f); }
        switch (magic) {
        case P_DOCELEM: case P_SCROLLINGEL: return W(rt, h);
        case P_TITLE: collect_tag(n, "title", 0, &f, &c, 1);
            if (set) { if (!f) { struct wnode *hd = h ? h->first : 0; while (hd && !(hd->type == WN_ELEM && hd->tag == WT_HEAD)) hd = hd->next; if (hd) { f = wd_new_elem(d, "title", 5); wd_append(hd, f); } } if (f) set_text(rt, f, js_tostr(rt, a0)); return jundef(); }
            { struct wb b = {0}; if (f) wd_text_content(f, &b); jv r = Sn(rt, b.p ? b.p : "", b.len); wb_free(&b); return r; }
        case P_COOKIE: return S(rt, ""); case P_READYSTATE: return S(rt, "complete"); case P_CONTENTTYPE: return S(rt, xml ? "application/xml" : "text/html"); case P_DEFVIEW: case P_CURRENTSCRIPT: return jnull();
        case P_ACTIVEEL: for (f = h ? h->first : 0; f && f->tag != WT_BODY; ) f = f->next; return W(rt, f);
        case P_FORMS: return lista_viva(rt, n, HK_L_TAG, js_str_cstr(rt, "form"), 0); case P_IMAGES: return lista_viva(rt, n, HK_L_TAG, js_str_cstr(rt, "img"), 0); case P_SCRIPTS: return lista_viva(rt, n, HK_L_TAG, js_str_cstr(rt, "script"), 0); case P_EMBEDS: return lista_viva(rt, n, HK_L_TAG, js_str_cstr(rt, "embed"), 0);
        case P_ALL: return lista_viva(rt, n, HK_L_TAG, js_str_cstr(rt, "*"), 0); case P_DOCHIDDEN: return jbool(1); case P_VISIBILITY: return S(rt, "hidden");
        default: break;
        }
    }
    switch (magic) {
    case P_DOCELEM: return W(rt, d->html);
    case P_HEAD: return W(rt, d->head);
    case P_BODY: if (set) { struct wnode *b = node_or_null(a0); if (b && d->html) { if (d->body && d->body != b) { d->body->parent ? (void)wd_remove(d->body) : (void)0; } wd_append(d->html, b); d->body = b; touch(rt); } return jundef(); } return W(rt, d->body);
    case P_SCROLLINGEL: return W(rt, d->raro && d->body ? d->body : d->html);
    case P_TITLE: {
        struct wnode *t = 0; struct wnode *buf[32]; int c = 0; collect_tag(d->root, "title", 0, buf, &c, 32);
        for (int i = 0; i < c && !t; i++) { int sv = 0; for (struct wnode *a = buf[i]->parent; a; a = a->parent) if (a->tag == WT_SVG) { sv = 1; break; } if (!sv) t = buf[i]; }   /* SOMA_188 */
        if (set) {
            jstr *s = js_tostr(rt, a0);
            if (!t && d->head) { t = wd_new_elem(d, "title", 5); wd_append(d->head, t); }
            if (t) set_text(rt, t, s);
            d->title = wd_cad(DOC(rt), s->d, s->len); touch_dom(rt); return jundef();
        }
        if (!t) return S(rt, d->title ? d->title : "");
        { struct wb b = {0}; wd_text_content(t, &b); uint32_t i = 0, o = 0; char *p = b.p ? b.p : ""; jstr *tmp = js_str_new(rt, p, b.len); char *w = tmp->d; int sp = 1;
          for (; i < tmp->len; i++) { if (wu_isspace(w[i])) { if (!sp) w[o++] = ' '; sp = 1; } else { w[o++] = w[i]; sp = 0; } } if (o && w[o - 1] == ' ') o--; wb_free(&b); return Sn(rt, w, o); }
    }
    case P_URL: return S(rt, dm->url);
    case P_DOMAIN: { struct wn_url u; if (wn_url_parse(dm->url, &u) == 0) return S(rt, u.host); return S(rt, ""); }
    case P_REFERRER: return S(rt, "");
    case P_COOKIE:
        if (set) { if (HOST(rt)->set_cookie) HOST(rt)->set_cookie(HOST(rt)->ud, js_tostr(rt, a0)->d); return jundef(); }
        { static char buf[16384]; buf[0] = 0; const char *c = HOST(rt)->get_cookie ? HOST(rt)->get_cookie(HOST(rt)->ud, buf, sizeof buf) : 0; return S(rt, c ? c : buf); }
    case P_READYSTATE: { jv v = js_get(rt, jobjv(n->js), Kc(rt, "\377\376rs")); return IS_UNDEF(v) ? S(rt, "loading") : v; }
    case P_CHARSET: return S(rt, "UTF-8");
    case P_CONTENTTYPE: return S(rt, "text/html");
    case P_COMPAT: return S(rt, d->raro ? "BackCompat" : "CSS1Compat");
    case P_DEFVIEW: return jobjv(rt->global);
    case P_ACTIVEEL: return d->focus ? W(rt, d->focus) : W(rt, d->body);
    case P_FORMS: return doc_collect(rt, 0);
    case P_IMAGES: return doc_collect(rt, 1);
    case P_LINKS: return doc_collect(rt, 2);
    case P_SCRIPTS: return doc_collect(rt, 3);
    case P_ALL: return doc_collect(rt, 4);
    case P_EMBEDS: return doc_collect(rt, 5);
    case P_STYLESHEETS: return jobjv(js_arr_new(rt, 0));
    case P_FONTS: { jv f = js_get(rt, jobjv(n->js), Kc(rt, "\377\376fonts")); if (f.t == JT_OBJ) return f; return jundef(); }
    case P_DOCHIDDEN: return jbool(HOST(rt)->oculta && HOST(rt)->oculta(HOST(rt)->ud));
    case P_VISIBILITY: return S(rt, HOST(rt)->oculta && HOST(rt)->oculta(HOST(rt)->ud) ? "hidden" : "visible");
    case P_LASTMOD: return S(rt, "01/01/2026 00:00:00");
    case P_DOCTYPE: return jnull();
    case P_CURRENTSCRIPT: return DOM(rt)->cur_script ? W(rt, DOM(rt)->cur_script) : jnull();
    default: return jundef();
    }
}

/* ------------------------------------------------------------ metodos de nodo */
enum {
    M_APPEND = 1, M_INSBEFORE, M_REMOVECHILD, M_REPLACECHILD, M_CLONE, M_CONTAINS, M_HASCHILD, M_GETROOT, M_ISSAME, M_ORDEN,
    M_GETATTR, M_SETATTR, M_REMOVEATTR, M_HASATTR, M_ATTRNS, M_ATTRNS1, M_ATTRNS2, M_ATTRNS3, M_HASATTRS, M_ATTRNAMES, M_QS, M_QSA, M_MATCHES, M_CLOSEST,
    M_BYTAG, M_BYCLASS, M_BYNAME, M_RESET, M_SUBMIT, M_SELECT, M_RECT, M_BYID, M_CREATEELEM, M_CREATETEXT, M_CREATECOMMENT,
    M_CREATEFRAG, M_IMPORT, M_HASFOCUS, M_WRITE, M_WRITELN, M_NOP, M_FALSE, M_ELEMFROMPOINT, M_TOSTRING_ELEM, M_NAMEDITEM, M_ITEM,
    M_STYLE_GET, M_STYLE_SET, M_STYLE_REMOVE, M_CL_ADD, M_CL_REMOVE, M_CL_TOGGLE, M_CL_CONTAINS, M_CL_REPLACE, M_CL_ITEM, M_CL_STR, M_CL_FOREACH, M_CL_ITER,
    M_ST_GETITEM, M_ST_SETITEM, M_ST_REMOVEITEM, M_ST_CLEAR, M_ST_KEY, M_CSSTEXT, M_CL_LENGTH, M_ST_LENGTH, M_STYLE_LENGTH, M_STYLE_ITEM, M_CL_VALUE
};
static jv make_rect(struct jrt *rt, int x, int y, int w, int h)
{
    jobj *o = js_obj_new(rt, rt->p_object);
    js_set_c(rt, o, "x", jint(x)); js_set_c(rt, o, "y", jint(y)); js_set_c(rt, o, "left", jint(x)); js_set_c(rt, o, "top", jint(y));
    js_set_c(rt, o, "right", jint(x + w)); js_set_c(rt, o, "bottom", jint(y + h)); js_set_c(rt, o, "width", jint(w)); js_set_c(rt, o, "height", jint(h));
    return jobjv(o);
}
static void node_changed_attr(struct jrt *rt, struct wnode *n, const char *name, int on)
{
    if (wu_streq(name, "checked") && !(n->flags & WNF_EDITED)) { if (on) n->flags |= WNF_CHECKED; else n->flags &= (uint16_t)~WNF_CHECKED; }
    else if (wu_streq(name, "disabled")) { if (on) n->flags |= WNF_DISABLED; else n->flags &= (uint16_t)~WNF_DISABLED; }
    else if (wu_streq(name, "value") && !(n->flags & WNF_EDITED)) wd_valor(DOC(rt), n, 0, 0);
    touch_on(rt, n);                                                      /* SOMA_1038: wd_set_attr ya ha dicho cual y a quien le importa */
    if (n->tag == WT_DETAILS && wu_streq(name, "open")) { jv f = js_get(rt, jobjv(rt->global), Kc(rt, "\377\376alterna")); if (js_is_callable(f)) { jv v[2] = { W(rt, n), jbool(on) }; js_call(rt, f, jundef(), v, 2); } }   /* SOMA_972: suceso toggle y grupos con name */
}
static void clear_js(struct wnode *n) { n->js = 0; for (struct wnode *c = n->first; c; c = c->next) clear_js(c); }
/* las plantillas de una copia: lo suyo, a su content, como en las de la pagina; de la ultima a la primera, que una puede estar dentro de otra */
static void vacia_plantillas(struct jrt *rt, struct wnode *c)
{
    for (int g = 0; g < 4000; g++) {
        struct wnode *u = 0; for (struct wnode *q = c; q; q = wd_walk_next(q, c)) if (q->type == WN_ELEM && q->tag == WT_TEMPLATE && q->first) u = q;
        if (!u) return;
        (void)js_get(rt, W(rt, u), Kc(rt, "content")); if (u->first) return;
    }
}
static jv node_method(struct jrt *rt, jv thisv, jv *args, int argc, int magic);
static jv estilo_i(struct jrt *rt, jobj *o, jstr *k) { jv ix = jstrv(k); return node_method(rt, jobjv(o), &ix, 1, M_STYLE_ITEM); }
/* SOMA_1324: lo que no se entiende como selector es un error, no una busqueda sin resultados */
/* SOMA_1340: lo que se queda abierto al final del texto se da por cerrado, como en Chrome: `a:not([b="c"]` y `[data-a` valen. Da s, o s con lo que le falta */
static const char *cierra_sel(const char *s)
{
    static char t[2048]; char pila[32]; int k = 0; uint32_t n = 0; char q = 0;
    for (; s[n]; n++) {
        const char c = s[n]; if (c == '\\') { if (!s[n + 1]) return s; n++; continue; }
        if (q) { if (c == q) q = 0; continue; }
        if (c == '"' || c == '\'') q = c; else if (c == '(' || c == '[') { if (k >= 32) return s; pila[k++] = c == '(' ? ')' : ']'; } else if (c == ')' || c == ']') { if (!k || pila[--k] != c) return s; }
    }
    if ((!k && !q) || n + 34 >= sizeof t) return s;
    memcpy(t, s, n); if (q) t[n++] = q; while (k) t[n++] = pila[--k]; t[n] = 0; return t;
}
static const char *mira_sel(struct jrt *rt, struct wnode *n, const char *s, const char *que)
{
    const char *v = cierra_sel(s); if (!css(rt) || wc_sel_vale(v)) return v;
    js_throw_err(rt, E_ERROR, *s ? "SyntaxError: Failed to execute '%s' on '%s': '%s' is not a valid selector." : "SyntaxError: Failed to execute '%s' on '%s': The provided selector is empty.", que, n->type == WN_ELEM ? "Element" : n->type == WN_DOC ? "Document" : "DocumentFragment", s);
    return v;
}
/* los nombres de etiqueta que admite createElement (los de Chrome desde 2025) */
static int nombre_etq(const char *s)
{
    if (!*s) return 0;
    if (wu_isalpha(*s)) { for (; *s; s++) if (wu_isspace(*s) || *s == '/' || *s == '>') return 0; return 1; }
    if (*s != ':' && *s != '_' && !((uint8_t)*s & 0x80)) return 0;
    for (s++; *s; s++) if (!wu_isalnum(*s) && *s != '-' && *s != '.' && *s != ':' && *s != '_' && !((uint8_t)*s & 0x80)) return 0;
    return 1;
}
#define NOMBRE_ATR(d, l, o, m) do { if (n->flags & WNF_XML) wu_copy((o), (d), (m)); else lower_copy((d), (l), (o), (m)); } while (0)   /* SOMA_971 */
static jv node_method(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    struct wnode *n = (magic >= M_STYLE_GET || magic == M_NAMEDITEM || magic == M_ITEM) ? 0 : tonode(rt, thisv);
    char low[128];
    switch (magic) {
    case M_APPEND: insert_node(rt, n, tonode(rt, ARG(0)), 0); return ARG(0);
    case M_INSBEFORE: insert_node(rt, n, tonode(rt, ARG(0)), IS_NULLISH(ARG(1)) ? 0 : tonode(rt, ARG(1))); return ARG(0);
    case M_REMOVECHILD: { struct wnode *c = tonode(rt, ARG(0)); if (c->parent != n) js_throw_err(rt, E_ERROR, "NotFoundError: el nodo no es hijo de este nodo"); wd_remove(c); touch_dom(rt); return ARG(0); }
    case M_REPLACECHILD: { struct wnode *nc = tonode(rt, ARG(0)), *old = tonode(rt, ARG(1)); if (old->parent != n) js_throw_err(rt, E_ERROR, "NotFoundError: el nodo no es hijo de este nodo"); if (nc == old) return ARG(1); insert_node(rt, n, nc, old); if (old->parent == n) wd_remove(old); touch_dom(rt); return ARG(1); }
    case M_CLONE: case M_IMPORT: { struct wnode *src = magic == M_CLONE ? n : tonode(rt, ARG(0)); s_pl_rt = rt; s_pl_n = 0; struct wnode *c = wd_clone(DOC(rt), src, magic == M_CLONE ? js_truthy(ARG(0)) : js_truthy(ARG(1))); s_pl_rt = 0; if (!c) return jnull(); clear_js(c); vacia_plantillas(rt, c); return W(rt, c); }
    case M_CONTAINS: { struct wnode *o = node_or_null(ARG(0)); return jbool(o && (o == n || wd_is_ancestor(n, o))); }
    case M_HASCHILD: return jbool(n->first != 0);
    case M_ORDEN: {                                                      /* SOMA_1316: cual va antes. Era JavaScript, recorria el documento entero por pregunta y con textos se equivocaba */
        struct wnode *o = node_or_null(ARG(0)); if (!o) js_throw_err(rt, E_TYPE, "Failed to execute 'compareDocumentPosition' on 'Node': parameter 1 is not of type 'Node'.");
        if (o == n) return jint(0);
        int pn = 0, po = 0; struct wnode *a = n, *b = o; for (struct wnode *q = n; q->parent && !wd_is_shadow_root(q); q = q->parent) pn++;
        for (struct wnode *q = o; q->parent && !wd_is_shadow_root(q); q = q->parent) po++;
        const int dn = pn, dd = po; for (; pn > po; pn--) a = a->parent; for (; po > pn; po--) b = b->parent;
        if (a == b) return jint(dn > dd ? 10 : 20);                      /* uno esta dentro del otro */
        while (pn > 0 && a->parent != b->parent) { a = a->parent; b = b->parent; pn--; }
        if (!pn) return jint(33 | (n->uid < o->uid ? 4 : 2));            /* de arboles distintos: un orden cualquiera, pero siempre el mismo */
        for (const struct wnode *x = a->next, *y = a->prev; x || y; x = x ? x->next : 0, y = y ? y->prev : 0) { if (x == b) return jint(4); if (y == b) return jint(2); }
        return jint(4);
    }
    case M_GETROOT: { struct wnode *r = n; while (r->parent) r = r->parent; return W(rt, r); }
    case M_ISSAME: return jbool(node_or_null(ARG(0)) == n);
    case M_ATTRNS: case M_ATTRNS1: case M_ATTRNS2: case M_ATTRNS3: {       /* SOMA_1120: (espacio, nombre...): antes se tomaba el espacio por el nombre: setAttributeNS(null, "d", ...) ponia un atributo "null" */
        jv a[2] = { ARG(1), ARG(2) }; if (magic == M_ATTRNS1) return node_method(rt, thisv, a, 2, M_SETATTR);
        jstr *ns = ARG(0).t == JT_NULL || ARG(0).t == JT_UNDEF ? 0 : js_tostr(rt, ARG(0)), *k = js_tostr(rt, ARG(1)); const char *q = 0; if (ns && !ns->len) ns = 0;
        NOMBRE_ATR(k->d, k->len, low, sizeof low);
        for (struct wattr *t = n->attrs; t && !q; t = t->next) { const char *d = wu_strchr(t->name, ':'); int sin = !d || !(wu_starts(t->name, "xlink:") || wu_starts(t->name, "xml:") || wu_starts(t->name, "xmlns:")); if (ns ? d && wu_streq(d + 1, low) : sin && wu_streq(t->name, low)) q = t->name; }
        if (!q) return magic == M_ATTRNS3 ? jbool(0) : magic == M_ATTRNS ? jnull() : jundef();
        a[0] = S(rt, q); return node_method(rt, thisv, a, 1, magic == M_ATTRNS ? M_GETATTR : magic == M_ATTRNS2 ? M_REMOVEATTR : M_HASATTR); }
    case M_GETATTR: { jstr *k = js_tostr(rt, ARG(0)); NOMBRE_ATR(k->d, k->len, low, sizeof low); const char *v = wd_attr(n, low); return v ? S(rt, v) : jnull(); }
    case M_SETATTR: { jstr *k = js_tostr(rt, ARG(0)), *v = js_tostr(rt, ARG(1)); NOMBRE_ATR(k->d, k->len, low, sizeof low);
        const char *old = wd_attr(n, low); int same = old && wu_strlen(old) == v->len && !memcmp(old, v->d, v->len);   /* SOMA_352 */
        wd_set_attr(DOC(rt), n, low, dupn(rt, v->d, v->len));
        if (!same || wu_streq(low, "value") || wu_streq(low, "checked") || wu_streq(low, "disabled")) node_changed_attr(rt, n, low, 1);
        return jundef(); }
    case M_REMOVEATTR: { jstr *k = js_tostr(rt, ARG(0)); NOMBRE_ATR(k->d, k->len, low, sizeof low); int had = wd_attr(n, low) != 0; wd_del_attr(n, low); if (had) node_changed_attr(rt, n, low, 0); return jundef(); }
    case M_HASATTR: { jstr *k = js_tostr(rt, ARG(0)); NOMBRE_ATR(k->d, k->len, low, sizeof low); return jbool(wd_attr(n, low) != 0); }
    case M_HASATTRS: return jbool(n->attrs != 0);
    case M_ATTRNAMES: { jobj *a = js_arr_new(rt, 8); for (struct wattr *t = n->attrs; t; t = t->next) js_arr_push(rt, a, S(rt, t->name)); return jobjv(a); }
    case M_QS: case M_QSA: {
        jstr *s = js_tostr(rt, ARG(0)); const char *sd = mira_sel(rt, n, s->d, magic == M_QS ? "querySelector" : "querySelectorAll");
        if (magic == M_QS) { struct wnode *one[1]; int c1 = wc_query(css(rt), n, sd, one, 1, 1); return c1 ? W(rt, one[0]) : jnull(); }
        int cap; struct wnode **buf = nbuf(rt, &cap); int c = wc_query(css(rt), n, sd, buf, cap, 0);
        return nodelist_free(rt, buf, c);
    }
    case M_MATCHES: { jstr *s = js_tostr(rt, ARG(0)); const char *sd = mira_sel(rt, n, s->d, "matches"); return jbool(is_elem(n) && wc_matches(css(rt), n, sd)); }
    case M_CLOSEST: { jstr *s = js_tostr(rt, ARG(0)); const char *sd = mira_sel(rt, n, s->d, "closest"); for (struct wnode *p = n; is_elem(p); p = p->parent) if (wc_matches(css(rt), p, sd)) return W(rt, p); return jnull(); }
    case M_BYTAG: { jstr *s = js_tostr(rt, ARG(0)); NOMBRE_ATR(s->d, s->len, low, sizeof low); return lista_viva(rt, n, HK_L_TAG, js_str_new(rt, low, wu_strlen(low)), 0); }
    case M_BYCLASS: return lista_viva(rt, n, HK_L_CLASE, js_tostr(rt, ARG(0)), 0);
    case M_BYNAME: return lista_viva(rt, n, HK_L_NOMBRE, js_tostr(rt, ARG(0)), 0);
    case M_RESET: reset_form(rt, n); touch(rt); return jundef();
    case M_SUBMIT: if (HOST(rt)->submit) HOST(rt)->submit(HOST(rt)->ud, n); return jundef();
    case M_SELECT: { if (n->tag != WT_INPUT && n->tag != WT_TEXTAREA) return jundef(); jv tmp = jundef(); const char *v = ctl_value(rt, n, &tmp); campo_sel_pon(rt, n, v, 0, 1 << 30, 0); return jundef(); }
    case M_RECT: if (HOST(rt) && HOST(rt)->caja) { struct wlcaja c; if (!HOST(rt)->caja(HOST(rt)->ud, n, &c)) return make_rect(rt, 0, 0, 0, 0); return make_rect(rt, c.x, c.y, c.w, c.h); }   /* SOMA_962_VISTA */
    { int x, y, w, h, vw, vh, sx, sy; node_rect(rt, n, &x, &y, &w, &h); view_info(rt, &vw, &vh, &sx, &sy); return make_rect(rt, x - sx, y - sy, w, h); }
    case M_BYID: { jstr *s = js_tostr(rt, ARG(0)); struct wnode *r = wd_by_id(n, s->d);   /* SOMA_971: en este arbol (un fragmento, otro documento) */
        return W(rt, r); }
    case M_CREATEELEM: { jstr *s = js_tostr(rt, ARG(0)); if (!nombre_etq(s->d)) js_throw_err(rt, E_ERROR, "InvalidCharacterError: Failed to execute 'createElement' on 'Document': The tag name provided ('%s') is not a valid name.", s->d); lower_copy(s->d, s->len, low, sizeof low); struct wnode *e = wd_new_elem(DOC(rt), low, (uint32_t)wu_strlen(low)); if (e && e->tag == WT_SCRIPT) e->f2 |= F2_DIN; return W(rt, e); }
    case M_CREATETEXT: case M_CREATECOMMENT: { jstr *s = js_tostr(rt, ARG(0)); struct wnode *t = wd_new_text(DOC(rt), s->d, s->len); if (magic == M_CREATECOMMENT) t->type = WN_COMMENT; return W(rt, t); }
    case M_CREATEFRAG: return W(rt, wd_new_elem(DOC(rt), "#document-fragment", 18));
    case M_HASFOCUS: return jbool(1);
    case M_WRITELN: case M_WRITE: {
        struct wb b = {0}; for (int i = 0; i < argc; i++) { jstr *s = js_tostr(rt, args[i]); wb_addn(&b, s->d, s->len); }
        if (magic == M_WRITELN) wb_addc(&b, '\n');
        if (!DOC(rt)->sin_escribir) escribe(rt, &b);
        wb_free(&b); return jundef(); }
    case M_NOP: return jundef();
    case M_FALSE: return jbool(0);
    case M_ELEMFROMPOINT:                                            /* SOMA_963: el que hay de verdad en ese punto (antes, siempre body) */
        if (HOST(rt) && HOST(rt)->bajo) { int x = f64_to_i32(js_tonum(rt, ARG(0))), y = f64_to_i32(js_tonum(rt, ARG(1))), vw, vh, sx, sy; view_info(rt, &vw, &vh, &sx, &sy); if (x < 0 || y < 0 || x >= vw || y >= vh) return jnull();
            struct wnode *q = HOST(rt)->bajo(HOST(rt)->ud, x, y); while (q && (q->type != WN_ELEM || (q->flags & WNF_PSEUDO))) q = q->parent;
            while (q) { struct wnode *r = q; while (r && !wd_is_shadow_root(r)) r = r->parent; if (!r || r == n) break; q = r->parent; }      /* SOMA_1008: desde fuera, un arbol sombra es su anfitrion */
            return W(rt, q ? q : DOC(rt)->html ? DOC(rt)->html : DOC(rt)->body); }
        return W(rt, DOC(rt)->body);
    case M_NAMEDITEM: { jobj *a = thisv.u.o; LISTA_AL_DIA(rt, a); jstr *s = js_tostr(rt, ARG(0)); if (a->cls == JC_ARGS && (a->flag & 4) && a->u.host.kind == HK_L_CONTROLES && a->u.host.p) { struct wnode *b[512]; int c = 0, f = 0; controles_de((struct wnode *)a->u.host.p, b, &c, 512); jv v = control_varios(rt, b, c, s, &f); if (f) return v; } for (uint32_t i = 0; i < a->alen; i++) { struct wnode *e = node_or_null(a->el[i]); if (e) { const char *id = wd_attr(e, "id"), *nm = wd_attr(e, "name"); if ((id && wu_streq(id, s->d)) || (nm && wu_streq(nm, s->d))) return a->el[i]; } } return jnull(); }
    case M_ITEM: { if (thisv.t != JT_OBJ) return jnull(); jobj *a = thisv.u.o; LISTA_AL_DIA(rt, a); int64_t i = f64_to_i64(js_tonum(rt, ARG(0))); return (i >= 0 && (uint32_t)i < a->alen) ? a->el[i] : jnull(); }
    default: break;
    }
    /* style */
    if (magic >= M_STYLE_GET && magic <= M_STYLE_REMOVE) {
        if (host_k(thisv) != HK_STYLE && host_k(thisv) != HK_CSTYLE) js_throw_err(rt, E_TYPE, "Illegal invocation");
        struct wnode *sn = (struct wnode *)thisv.u.o->u.host.p; jstr *k = js_tostr(rt, ARG(0)); char prop[120], buf[600];
        if (k->len && k->d[0] == '-' && k->d[1] == '-') wu_copy(prop, k->d, sizeof prop); else hyphenate(k->d, prop, sizeof prop);
        if (magic == M_STYLE_GET) {
            if (thisv.u.o->u.host.kind == HK_CSTYLE) return S(rt, css_calculado(rt, sn, prop, buf, sizeof buf));
            { struct wb o = {0}; co_el_da(sn, prop, &o, 0); return jv_wb(rt, &o); }
        }
        if (thisv.u.o->u.host.kind == HK_CSTYLE) return jundef();
        if (magic == M_STYLE_SET) { jstr *v = js_tostr(rt, ARG(1)); const char *old = wd_attr(sn, "style");
            int imp = 0; if (argc > 2 && !IS_NULLISH(ARG(2))) { jstr *q = js_tostr(rt, ARG(2)); if (wu_strieq(q->d, "important")) imp = 1; else if (q->len) return jundef(); }
            co_el_pon(DOC(rt), sn, prop, v->d, ARG(1).t == JT_NULL ? 0 : v->len, imp);
            if (mo148_diff(old, wd_attr(sn, "style"))) { mo148_emit(rt, sn, "attributes", "style", old); touch_on(rt, sn); }   /* SOMA_352: sin cambio, sin maquetar */
            return jundef(); }
        struct wb o = {0}; co_el_da(sn, prop, &o, 0); const char *old = wd_attr(sn, "style");
        co_el_pon(DOC(rt), sn, prop, "", 0, 0);
        if (mo148_diff(old, wd_attr(sn, "style"))) { mo148_emit(rt, sn, "attributes", "style", old); touch_on(rt, sn); }
        return jv_wb(rt, &o);
    }
    if (magic == M_CSSTEXT || magic == M_STYLE_LENGTH || magic == M_STYLE_ITEM) {
        if (host_k(thisv) != HK_STYLE && host_k(thisv) != HK_CSTYLE) return jundef();
        if (thisv.u.o->u.host.kind == HK_CSTYLE) { if (magic == M_STYLE_LENGTH) return jint(css_n_calc()); if (magic == M_CSSTEXT) return S(rt, ""); const char *c = css_calc_i(f64_to_i32(js_tonum(rt, ARG(0)))); return S(rt, c ? c : ""); }
        struct wnode *sn = (struct wnode *)thisv.u.o->u.host.p; const char *cur = wd_attr(sn, "style");
        if (magic == M_CSSTEXT) { if (argc > 0) { jstr *s = js_tostr(rt, args[0]); const char *old = wd_attr(sn, "style");
            { struct cobl *b = co_lee(s->d, 0); if (b) { co_a(DOC(rt), sn, b); co_vacia(b); } }
            mo148_emit(rt, sn, "attributes", "style", old); if (mo148_diff(old, wd_attr(sn, "style"))) touch_on(rt, sn);
            return jundef(); }
            struct wb o = {0}; struct cobl *b = cur ? co_de(sn) : 0; if (b) { co_escribe(b, &o); co_vacia(b); } return jv_wb(rt, &o); }
        struct cobl *b = cur ? co_de(sn) : 0; int c = b ? b->n : 0; int64_t i = magic == M_STYLE_LENGTH ? -1 : f64_to_i64(js_tonum(rt, ARG(0)));
        jv r = magic == M_STYLE_LENGTH ? jint(c) : i >= 0 && i < c ? S(rt, b->d[i].p) : S(rt, ""); if (b) co_vacia(b);
        return r;
    }
    /* classList */
    if (magic >= M_CL_ADD && magic <= M_CL_ITER) {
        struct wnode *cn = (struct wnode *)host_p(thisv, HK_CLASSLIST); const char *cur = wd_attr(cn, "class");
        switch (magic) {
        case M_CL_ADD: case M_CL_REMOVE: for (int i = 0; i < argc; i++) { jstr *t = js_tostr(rt, args[i]); check_token(rt, t); cl_edit(rt, cn, t->d, t->len, magic == M_CL_ADD); } return jundef();
        case M_CL_TOGGLE: { jstr *t = js_tostr(rt, ARG(0)); check_token(rt, t); int has = cl_has(cur, t->d, t->len), want = argc > 1 && !IS_UNDEF(args[1]) ? js_truthy(args[1]) : !has; if (want != has) cl_edit(rt, cn, t->d, t->len, want); return jbool(want); }
        case M_CL_CONTAINS: { jstr *t = js_tostr(rt, ARG(0)); return jbool(cl_has(cur, t->d, t->len)); }
        case M_CL_REPLACE: { jstr *o = js_tostr(rt, ARG(0)), *nw = js_tostr(rt, ARG(1)); if (!cl_has(cur, o->d, o->len)) return jbool(0); cl_edit(rt, cn, o->d, o->len, 0); cl_edit(rt, cn, nw->d, nw->len, 1); return jbool(1); }
        case M_CL_STR: return S(rt, cur ? cur : "");
        default: break;
        }
        jobj *a = js_arr_new(rt, 4);
        { const char *t; uint32_t tn; for (int i = 0; cl_num(cur, i, &t, &tn) >= 0; i++) js_arr_push(rt, a, Sn(rt, t, tn)); }
        if (magic == M_CL_ITEM) { int64_t i = f64_to_i64(js_tonum(rt, ARG(0))); return (i >= 0 && (uint32_t)i < a->alen) ? a->el[i] : jnull(); }
        if (magic == M_CL_ITER) return js_call(rt, js_get_c(rt, jobjv(a), "values"), jobjv(a), 0, 0);
        for (uint32_t i = 0; i < a->alen; i++) { jv cb[3] = { a->el[i], jint(i), thisv }; js_call(rt, ARG(0), jundef(), cb, 3); }
        return jundef();
    }
    if (magic == M_CL_LENGTH || magic == M_CL_VALUE) {
        struct wnode *cn = (struct wnode *)host_p(thisv, HK_CLASSLIST); const char *cur = wd_attr(cn, "class");
        if (magic == M_CL_VALUE) { if (argc > 0) { jstr *s = js_tostr(rt, args[0]); const char *old = wd_attr(cn, "class");
            wd_set_attr(DOC(rt), cn, "class", dupn(rt, s->d, s->len));
            mo148_emit(rt, cn, "attributes", "class", old); if (mo148_diff(old, wd_attr(cn, "class"))) touch_on(rt, cn);
            return jundef(); } return S(rt, cur ? cur : ""); }
        return jint(cl_num(cur, -1, 0, 0));
    }
    /* almacenamiento */
    jobj *so = thisv.t == JT_OBJ ? thisv.u.o : 0; if (host_k(thisv) != HK_STORAGE) js_throw_err(rt, E_TYPE, "Illegal invocation");
    int loc = is_local(so);
    switch (magic) {
    case M_ST_GETITEM: { const char *v = storage_op(rt, loc, js_tostr(rt, ARG(0))->d, 0, 0); return v ? S(rt, v) : jnull(); }
    case M_ST_SETITEM: { jstr *k = js_tostr(rt, ARG(0)), *v = js_tostr(rt, ARG(1)); storage_op(rt, loc, k->d, v->d, 1);
        const char *q = storage_op(rt, loc, k->d, 0, 0);
        if (!q || !wu_streq(q, v->d)) {                               /* SOMA_961: no cabe: el error que las paginas esperan, no perderlo en silencio */
            jv a[2] = { S(rt, "Failed to execute 'setItem' on 'Storage': Setting the value exceeded the quota."), S(rt, "QuotaExceededError") };
            js_throw(rt, js_construct(rt, js_get_c(rt, jobjv(rt->global), "DOMException"), a, 2, 0));
        }
        return jundef(); }
    case M_ST_REMOVEITEM: storage_op(rt, loc, js_tostr(rt, ARG(0))->d, 0, 2); return jundef();
    case M_ST_CLEAR: storage_op(rt, loc, 0, 0, 3); return jundef();
    case M_ST_KEY: { char ib[16]; wu_itoa(f64_to_i64(js_tonum(rt, ARG(0))), ib); const char *k = storage_op(rt, loc, ib, 0, 4); return k ? S(rt, k) : jnull(); }
    case M_ST_LENGTH: { const char *t = storage_op(rt, loc, "", 0, 5); if (t) return jint(wu_atoi(t)); int c = 0; for (; c < 4096; c++) { char ib[16]; wu_itoa(c, ib); if (!storage_op(rt, loc, ib, 0, 4)) break; } return jint(c); }
    default: return jundef();
    }
}

/* ------------------------------------------------------------ funciones globales internas (__xxx) y ventana */
static jv g_resolve(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    char out[WN_URL_MAX + 64]; jstr *b = js_tostr(rt, ARG(0)), *r = js_tostr(rt, ARG(1));
    if (wu_startsi(r->d, "data:")) return jstrv(r);
    if (wn_url_resolve(b->d, r->d, out, sizeof out) != 0) return jstrv(r);
    return S(rt, out);
}
static jv g_url(struct jrt *rt, jv t, jv *args, int argc, int magic) { return S(rt, DOM(rt)->url); }
static jv g_nav(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    jstr *u = js_tostr(rt, ARG(0)); int mode = (int)f64_to_i64(js_tonum(rt, ARG(1)));
    if (HOST(rt)->navigate) HOST(rt)->navigate(HOST(rt)->ud, u->d, mode);
    /* SOMA_192: la URL que ve el script solo cambia si el navegador acepto el pushState/replaceState (el parche 191 rechaza los que
     * salen del origen, pero document.URL y la base de las URL relativas se quedaban con la URL rechazada) */
    if (mode == 2 || mode == 3) wu_copy(DOM(rt)->url, HOST(rt)->url && HOST(rt)->navigate ? HOST(rt)->url : u->d, sizeof DOM(rt)->url);
    return jundef();
}
static jv g_hist(struct jrt *rt, jv t, jv *args, int argc, int magic) { if (HOST(rt)->history) HOST(rt)->history(HOST(rt)->ud, (int)f64_to_i64(js_tonum(rt, ARG(0)))); return jundef(); }
static jv g_ua(struct jrt *rt, jv t, jv *args, int argc, int magic) { return S(rt, HOST(rt)->ua ? HOST(rt)->ua : "SOMA"); }
#include "web_zip.inc"
/* SOMA_984: __win(op, id, a, b) -> numero, o el texto (ops 6 y 9; null si no hay) */
static jv g_win(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    const struct wjs_host *h = HOST(rt); (void)t; (void)magic; int op = f64_to_i32(js_tonum(rt, ARG(0))); jstr *a = argc > 2 && args[2].t != JT_UNDEF ? js_tostr(rt, args[2]) : 0, *b = argc > 3 ? js_tostr(rt, args[3]) : 0; char *o = 0;
    if (op == 12) { struct wnode *n = node_or_null(ARG(1)); return jint(n ? h->ventana(h->ud, 12, 0, (const char *)n, 0, "", &o) : 0); }   /* SOMA_991 */
    int r = h->ventana(h->ud, op, (uint32_t)f64_to_i32(js_tonum(rt, ARG(1))), a ? a->d : op == 9 ? 0 : "", a ? a->len : 0, b ? b->d : "", &o); if (op != 6 && op != 9 && op != 13 && op != 14) return jint(r);
    jv v = o ? S(rt, o) : jnull(); if (o) kfree(o);
    return v;
}
static jv g_alert(struct jrt *rt, jv t, jv *args, int argc, int magic)   /* SOMA_983: 0 alert, 1 confirm, 2 prompt */
{
    const struct wjs_host *h = HOST(rt); jstr *m = js_tostr(rt, ARG(0)), *d = magic == 2 && argc > 1 ? js_tostr(rt, args[1]) : 0; (void)t;
    if (!h->dialogo) { if (h->alert) h->alert(h->ud, m->d); return magic == 1 ? jbool(0) : magic ? jnull() : jundef(); }
    uint64_t t0 = web_now_ms(); char *o = 0; int si = h->dialogo(h->ud, magic, m->d, d ? d->d : "", &o); if (rt->task_start) rt->task_start += web_now_ms() - t0;
    jv r = magic == 1 ? jbool(si) : !magic ? jundef() : si && o ? S(rt, o) : jnull(); if (o) kfree(o);
    return r;
}
static jv g_now(struct jrt *rt, jv t, jv *args, int argc, int magic) { return jnum(f64_from_i64((int64_t)web_now_ms())); }
/* SOMA_192: crypto.getRandomValues/randomUUID piden aqui 32 bits al generador del nucleo (antes usaban Math.random). */
static jv g_rnd32(struct jrt *rt, jv t, jv *args, int argc, int magic) { (void)rt; return jnum(f64_from_i64((int64_t)rng_u32())); }
static jv g_scroll(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    if (HOST(rt)->scroll_to) HOST(rt)->scroll_to(HOST(rt)->ud, (int)f64_to_i64(js_tonum(rt, ARG(0))), (int)f64_to_i64(js_tonum(rt, ARG(1))));
    return jundef();
}
static jv g_fetch(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    jstr *m = js_tostr(rt, ARG(0)), *u = js_tostr(rt, ARG(1)), *b = js_tostr(rt, ARG(2)), *ct = js_tostr(rt, ARG(3));
    if (!HOST(rt)->fetch) return jnull();
    int status = 0; char *out = 0; uint32_t olen = 0; char ctype[96]; ctype[0] = 0;
    int cred = argc > 4 && js_truthy(args[4]);                                     /* SOMA_390: credentials 'include' / withCredentials */
    uint64_t t_red = web_now_ms();
    int rc; if (wu_starts(u->d, "blob:")) { out = js_blob_texto(rt, u->d, &olen); status = 200; wu_copy(ctype, "text/javascript", sizeof ctype); rc = out ? 0 : -1; }   /* SOMA_971 */
    else rc = HOST(rt)->fetch(HOST(rt)->ud, m->d, u->d, b->len ? b->d : 0, b->len, ct->len ? ct->d : 0, cred, &status, &out, &olen, ctype, sizeof ctype);
    if (rt->task_start) rt->task_start += web_now_ms() - t_red;   /* SOMA_858_CHATGPT: esperar a la red no cuenta como tiempo de script (los
                                                                    * modulos de ChatGPT, unos 20 MiB, se piden aqui en la misma tarea) */
    if (rc != 0) { if (out) kfree(out); return jnull(); }
    jobj *o = js_obj_new(rt, rt->p_object);
    js_set_c(rt, o, "status", jint(status)); js_set_c(rt, o, "ctype", S(rt, ctype)); js_set_c(rt, o, "url", jstrv(u));
    if (olen > (64u << 20)) olen = 64u << 20;
    js_set_c(rt, o, "body", Sn(rt, out ? out : "", olen)); if (out) kfree(out);
    return jobjv(o);
}
__attribute__((weak)) uint32_t wn_medida_texto(char *o, uint32_t cap) { (void)o; (void)cap; return 0; }      /* la buena, en web_net.c: hay pruebas sin el */
/* SOMA_959_DIAGNOSTICO: __diag(desde): un trozo (3000 bytes) del informe de la pagina; "" = no hay mas */
static jv g_diag(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    static char b[40000]; static uint32_t n;
    int32_t d = argc > 0 && args[0].t == JT_NUM ? f64_to_i32(args[0].u.n) : 0;
    if (d < 0) { char m[600]; uint32_t k = wn_medida_texto(m, sizeof m); return Sn(rt, m, k); }      /* SOMA_1104_TIEMPOS */
    if (d <= 0) { d = 0; n = web_diag_lee ? web_diag_lee(b, sizeof b) : 0; }
    if ((uint32_t)d >= n) return Sn(rt, "", 0);
    uint32_t e = (uint32_t)d + 3000; if (e >= n) e = n; else while (e > (uint32_t)d + 1 && ((uint8_t)b[e] & 0xC0) == 0x80) e--;
    return Sn(rt, b + d, e - (uint32_t)d);
}
/* SOMA_960_FETCH: __net(url, metodo, cuerpo, cabeceras, tipo, modo, cred, redir, simple, cache) -> numero de la peticion (-1: por el camino de
 * siempre); __net2(op, id): 1 cancelar, 2 esperar. Lo que llega entra por la funcion que el prelude deja en "\377\376net". */
static jv g_net(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    const struct wjs_host *h = HOST(rt); if (!h || !h->red) return jint(-1);
    if (magic == 2) { jstr *a = js_tostr(rt, ARG(2)), *b = js_tostr(rt, ARG(3)), *c = js_tostr(rt, ARG(4)); struct wjs_red q; memset(&q, 0, sizeof q); q.url = a->d; q.cab = b->d; q.cuerpo = c->d; q.cuerpo_n = c->len; q.simple = js_truthy(ARG(5)); q.para = rt->wk_yo ? rt->js : 0; return jint(h->red(h->ud, f64_to_i32(js_tonum(rt, ARG(0))), f64_to_i32(js_tonum(rt, ARG(1))), &q)); }   /* SOMA_982: __net3(op, id, url, protocolos, datos, binario) */
    if (magic) return jint(h->red(h->ud, f64_to_i32(js_tonum(rt, ARG(0))), f64_to_i32(js_tonum(rt, ARG(1))), 0));
    jstr *u = js_tostr(rt, ARG(0)), *m = js_tostr(rt, ARG(1)), *b = js_tostr(rt, ARG(2)), *c = js_tostr(rt, ARG(3)), *ty = js_tostr(rt, ARG(4));
    struct wjs_red q = { u->d, m->d, b->d, c->d, ty->d, b->len, f64_to_i32(js_tonum(rt, ARG(5))), f64_to_i32(js_tonum(rt, ARG(6))), f64_to_i32(js_tonum(rt, ARG(7))), f64_to_i32(js_tonum(rt, ARG(8))), rt->wk_yo ? rt->js : 0, argc > 9 ? f64_to_i32(js_tonum(rt, ARG(9))) : 0 };      /* SOMA_1111: cache */
    return jint(h->red(h->ud, 0, 0, &q));
}
int js_dom_red_ev(struct jrt *rt, int id, int clase, int num, const char *a, uint32_t an, const char *b)
{
    jv f = js_get(rt, jobjv(rt->global), Kc(rt, "\377\376net")); if (!js_is_callable(f)) return 0;
    jv v[5] = { jint(id), jint(clase), jint(num), Sn(rt, a ? a : "", an), S(rt, b ? b : "") };
    (void)js_call(rt, f, jundef(), v, 5); return 1;
}
/* SOMA_962_VISTA: __caja(el) -> [x, y, ancho, alto, dentroAncho, dentroAlto, rellenoIzq, rellenoArr, x0, y0, x1, y1 visibles] o null;
 * __medios(consulta); __cuadro(que); __rodo() -> las cajas que se han desplazado desde la ultima vez */
enum { VG_CAJA, VG_MEDIOS, VG_CUADRO, VG_RODO };
static jv g_vista(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    const struct wjs_host *h = HOST(rt); if (!h || !h->caja) return jnull();
    if (magic == VG_MEDIOS) return jbool(h->medios(h->ud, js_tostr(rt, ARG(0))->d));
    if (magic == VG_CUADRO) { h->cuadro(h->ud, f64_to_i32(js_tonum(rt, ARG(0)))); return jundef(); }
    if (magic == VG_RODO) { struct wdoc *d = DOC(rt); jobj *a = js_arr_new(rt, 4); for (int i = 0; i < d->nrodo; i++) js_arr_push(rt, a, W(rt, d->rodo[i])); d->nrodo = 0; return jobjv(a); }
    struct wlcaja c; if (!h->caja(h->ud, tonode(rt, ARG(0)), &c)) return jnull();
    int v[14] = { c.x, c.y, c.w, c.h, c.propia ? c.cw - c.pl - c.pr : 0, c.propia ? c.ch - c.pt - c.pb : 0, c.pl, c.pt, c.cx, c.cy, c.cx1, c.cy1, c.propia ? c.cw + c.bl + c.br : c.w, c.propia ? c.ch + c.bt + c.bb : c.h };
    jobj *a = js_arr_new(rt, 14); for (int i = 0; i < 14; i++) js_arr_push(rt, a, jint(v[i])); return jobjv(a);
}
/* SOMA_1338: __vv() -> lo de visualViewport */
static jv g_vv(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    (void)t; (void)args; (void)argc; (void)magic; int o[7]; if (!HOST(rt) || !HOST(rt)->vista || !HOST(rt)->vista(HOST(rt)->ud, o)) return jnull();
    jobj *a = js_arr_new(rt, 7); for (int i = 0; i < 7; i++) js_arr_push(rt, a, jint(o[i])); return jobjv(a);
}
/* SOMA_1001_TIEMPOS: __tpo(op, i), para web_js_tiempos.js. Los tiempos, en ms desde que se empezo a ir a la pagina */
static jv g_tiempo(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    const struct wjs_host *h = HOST(rt); int64_t v[8] = {0}, z[8] = {0}; const char *ti = "", *u = ""; int op = magic ? 4 : f64_to_i32(js_tonum(rt, ARG(0)));
    if (!h || !h->tiempo) return jnum(f64_from_i64((int64_t)web_now_ms()));
    int r = h->tiempo(h->ud, op, op == 1 || op == 3 ? (uint32_t)f64_to_i32(js_tonum(rt, ARG(1))) : 0, v, &ti, &u);
    if (op == 4) return jnum(f64_from_i64(r && v[0] ? v[0] : (int64_t)web_now_ms()));
    (void)h->tiempo(h->ud, 4, 0, z, &ti, &ti); int64_t b = z[0];
    if (op >= 2) return jint(r && v[0] > b ? (int)(v[0] - b) : 0);
    if (!r) return jnull();
    jobj *a = js_arr_new(rt, 9); int n = op ? 7 : 5; for (int i = 0; i < n; i++) { int64_t x = v[i]; if (op ? i >= 1 && i <= 3 : i < 2) x = x > b ? x - b : 0; js_arr_push(rt, a, jnum(f64_from_i64(x))); }
    if (op) { (void)h->tiempo(h->ud, 1, (uint32_t)v[0], v, &ti, &u); js_arr_push(rt, a, S(rt, ti)); js_arr_push(rt, a, S(rt, u)); }
    return jobjv(a);
}
/* SOMA_1032_VIDEO: __medio(op, elemento, a, b, c, d, e, datos o texto, f), para web_js_medios.js */
static jv g_medio(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    (void)t; (void)magic; const struct wjs_host *h = HOST(rt); int op = f64_to_i32(js_tonum(rt, ARG(0))); struct wnode *n = ARG(1).t == JT_OBJ ? tonode(rt, ARG(1)) : 0; int64_t v[6];
    for (int i = 0; i < 5; i++) { f64 x = js_tonum(rt, ARG(2 + i)); v[i] = f64_is_finite(x) ? f64_to_i64(x) : 0; }
    { f64 x = js_tonum(rt, ARG(8)); v[5] = f64_is_finite(x) ? f64_to_i64(x) : 0; }
    const uint8_t *d = 0; uint32_t dn = 0; const char *s = 0; if (op == 12 || op == 22) { if (ARG(7).t == JT_OBJ && !js_bin_bytes(ARG(7), &d, &dn)) return jint(-1); if (ARG(7).t == JT_OBJ && !d) d = (const uint8_t *)""; } else if (ARG(7).t == JT_STR) s = js_tostr(rt, ARG(7))->d;
    static int64_t o[128]; int r = h->medio(h->ud, op, n, v, s, d, dn, o, 128); if (op != 14 && op != 18) return jint(r);
    if (r <= 0) return jnull();
    jobj *a = js_arr_new(rt, (uint32_t)r); for (int i = 0; i < r; i++) js_arr_push(rt, a, jnum(f64_from_i64(o[i])));
    return jobjv(a);
}
void js_dom_medio_ev(struct jrt *rt, struct wnode *n, int que, const int64_t *v, const char *txt)
{
    jv f = js_get(rt, jobjv(rt->global), Kc(rt, "\377\376medio")); if (!js_is_callable(f)) return;
    jv a[9] = { jobjv(wrap(rt, n)), jint(que) }; for (int i = 0; i < 4; i++) a[2 + i] = jnum(f64_from_i64(v[i]));
    if (que == 1) { a[6] = jint((int)(v[4] >> 32)); a[7] = jint((int)(uint32_t)v[4]); } else { a[6] = jnum(f64_from_i64(v[4])); a[7] = jint(0); }
    a[8] = txt && *txt ? S(rt, txt) : jundef(); (void)js_call(rt, f, jundef(), a, 9);
}
/* SOMA_1010_LETRAS: __fte(op, i, x), para web_js_letras.js */
static jv g_fuente(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    (void)t; (void)magic; const struct wjs_host *h = HOST(rt); int op = f64_to_i32(js_tonum(rt, ARG(0))), i = f64_to_i32(js_tonum(rt, ARG(1))); const struct wcfont *f = 0; const char *fam = "";
    if (op == 2) { jstr *s = js_tostr(rt, ARG(2)); return jint(s ? h->fuente(h->ud, 2, 0, s->d, &f, &fam) : -1); }
    if (op) return jint(h->fuente(h->ud, op, i, op == 3 && js_truthy(ARG(2)) ? "1" : 0, &f, &fam));
    int r = h->fuente(h->ud, 0, i, 0, &f, &fam); if (!r) return jnull();
    jobj *a = js_arr_new(rt, 9); js_arr_push(rt, a, S(rt, fam)); js_arr_push(rt, a, jint(f->w0)); js_arr_push(rt, a, jint(f->w1)); js_arr_push(rt, a, jint(f->autow)); js_arr_push(rt, a, jint(f->italic)); js_arr_push(rt, a, jint(f->state)); js_arr_push(rt, a, S(rt, f->rango ? f->rango : "")); js_arr_push(rt, a, jint(r == 1)); js_arr_push(rt, a, jint(r == 3));
    return jobjv(a);
}
/* SOMA_964_ANIMACIONES: __anima(el, op, id, fotogramas, curva, [8 numeros]) -> id; __animas(el) -> una linea por transicion o animacion */
static jv g_anima(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    const struct wjs_host *h = HOST(rt); struct wnode *n = tonode(rt, ARG(0)); if (!h || !h->anima || !n) return magic ? S(rt, "") : jint(0);
    if (magic) { struct wb b = {0}; h->animas(h->ud, n, &b); jv r = Sn(rt, b.p ? b.p : "", b.len); wb_free(&b); return r; }
    int64_t v[8]; for (int i = 0; i < 8; i++) { char k[2] = { (char)('0' + i), 0 }; jv x = ARG(5).t == JT_OBJ ? js_get_c(rt, ARG(5), k) : jundef(); v[i] = x.t == JT_UNDEF ? 0 : f64_to_i32(js_tonum(rt, x)); }
    jv a = ARG(3), c = ARG(4);
    return jint(h->anima(h->ud, n, f64_to_i32(js_tonum(rt, ARG(1))), f64_to_i32(js_tonum(rt, ARG(2))), a.t == JT_STR ? js_tostr(rt, a)->d : 0, c.t == JT_STR ? js_tostr(rt, c)->d : 0, v));
}
#include "web_js_sel.inc"   /* SOMA_969_EDITAR */
void js_dom_cuadro(struct jrt *rt, int que)
{
    rt->ncuadro++;
    jv f = js_get(rt, jobjv(rt->global), Kc(rt, "\377\376cuadro")); if (!js_is_callable(f)) return;
    jv v[1] = { jint(que) }; (void)js_call(rt, f, jundef(), v, 1);
}
static jv g_cstyle(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    struct wnode *n = tonode(rt, ARG(0)); int k = ARG(1).t == JT_NUM ? (int)f64_to_i64(js_tonum(rt, ARG(1))) : -1; char v[32];   /* SOMA_978: 0 y 1, ::before y ::after */
    if (k >= 0 && k < 2 && HOST(rt)->computed) { (void)HOST(rt)->computed(HOST(rt)->ud, n, "display", v, sizeof v); if (n->st && n->st->pse[k] && n->st->pse[k]->st && n->st->pse[k]->st->display) n = n->st->pse[k]; }
    return hostobj(rt, DOM(rt)->p_cstyle, HK_CSTYLE, n, 1);
}
static jv g_blanda(struct jrt *rt, jv t, jv *args, int argc, int magic) { (void)rt; (void)t; (void)magic; jv f = ARG(0); if (js_is_callable(f)) f.u.o->flag |= 128; return f; }      /* un set que solo guarda el valor en el objeto */
static jv g_imgmira(struct jrt *rt, jv t, jv *args, int argc, int magic) { (void)t; (void)magic; struct wnode *n = tonode(rt, ARG(0)); if (n && n->tag == WT_IMG && HOST(rt) && HOST(rt)->img_mira) HOST(rt)->img_mira(HOST(rt)->ud, n); return jundef(); }
static jv g_attrfn(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    struct wnode *n = tonode(rt, ARG(0)); jstr *ty = js_tostr(rt, ARG(1)); char an[80], key[96];
    wu_copy(an, "on", sizeof an); wu_copy(an + 2, ty->d, sizeof an - 2);
    const char *code = wd_attr(n, an); if (!code) return jnull();
    wu_copy(key, "\377\376", sizeof key); wu_copy(key + 2, an, sizeof key - 2);
    jv c = js_get(rt, jobjv(n->js), Kc(rt, key)); if (c.t == JT_OBJ) return c;
    /* SOMA_1039: dentro del atributo, media es this.media, y value, form o cookie los del elemento, su formulario y el documento: <link media="none" onload="if(media!='all')media='all'"> dejaba la
     * pagina sin su hoja (Dailymotion) */
    struct wnode *fo = n->tag == WT_INPUT || n->tag == WT_BUTTON || n->tag == WT_SELECT || n->tag == WT_TEXTAREA ? form_of(n) : 0;
    struct wb b = {0}; wb_add(&b, "(function(e,f,d){with(d)"); if (fo) wb_add(&b, "with(f)"); wb_add(&b, "with(e)return function(event){"); wb_add(&b, code); wb_add(&b, "\n}})");
    int ok = 0; jv f = js_eval_string(rt, b.p, b.len, &ok); wb_free(&b);
    if (!ok || !js_is_callable(f)) return jnull();
    { jv a[3] = { jobjv(n->js), fo ? W(rt, fo) : jundef(), W(rt, DOC(rt)->root) }; f = js_call(rt, f, jundef(), a, 3); if (!js_is_callable(f)) return jnull(); }
    js_def(rt, n->js, Kc(rt, key), f, 0); return f;
}
static jv g_parsefrag(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    jstr *h = js_tostr(rt, ARG(0)); struct wnode *f = wd_new_elem(DOC(rt), "#document-fragment", 18);
    { struct wnode *en = node_or_null(ARG(1)); wd_parse_fragment_en(DOC(rt), f, en ? en : f, h->d, h->len); } mark_fragment_scripts_inert(f); return W(rt, f);
}
static jv g_xmlelem(struct jrt *rt, jv t, jv *args, int argc, int magic) { (void)t; (void)magic; jstr *k = js_tostr(rt, ARG(0)); struct wnode *n = xml_elem(DOC(rt), k->d, k->len); if (n && !IS_NULLISH(ARG(1))) wd_set_attr(DOC(rt), n, "xmlns", dupn(rt, js_tostr(rt, args[1])->d, js_tostr(rt, args[1])->len)); return W(rt, n); }
static jv g_docnuevo(struct jrt *rt, jv t, jv *args, int argc, int magic)   /* (texto o null, xml) -> documento, o null si el XML esta mal */
{
    (void)t; (void)magic; jstr *h = IS_NULLISH(ARG(0)) ? 0 : js_tostr(rt, ARG(0)); int xml = js_truthy(ARG(1));
    struct wnode *r = wd_doc_nuevo(DOC(rt), h ? h->d : 0, h ? h->len : 0, xml); if (!r) return jnull();
    for (struct wnode *k = r->first; k; k = k->next) mark_fragment_scripts_inert(k);
    if (xml) { jobj *p = proto_global(rt, "XMLDocument"); jv w = W(rt, r); if (p) w.u.o->proto = p; return w; }
    return W(rt, r);
}
static jv g_activate(struct jrt *rt, jv t, jv *args, int argc, int magic) { struct wnode *n = tonode(rt, ARG(0)); if (HOST(rt)->activate) HOST(rt)->activate(HOST(rt)->ud, n); return jundef(); }
/* SOMA_188: shadow DOM. La raiz es un nodo "#shadow-root" (nodeType 11) con parent = anfitrion, fuera de su lista de hijos */
static jv g_attachshadow(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    struct wnode *h = tonode(rt, ARG(0)); jstr *mode = js_tostr(rt, ARG(1));
    if (h->type != WN_ELEM) js_throw_err(rt, E_TYPE, "attachShadow sobre un nodo que no es elemento");
    const char *dc = h->shadow ? wd_attr(h->shadow, "#decl") : 0; const char *dm = h->shadow ? wd_attr(h->shadow, "mode") : 0;
    if (dc && *dc && dm && wu_streq(dm, mode->d)) {      /* SOMA_1098_ENCAJE: el que venia en el HTML: se vacia y vale */
        while (h->shadow->first) wd_remove(h->shadow->first);
        wd_set_attr(DOC(rt), h->shadow, "#decl", ""); touch_on(rt, h); return W(rt, h->shadow);
    }
    if (h->shadow) js_throw_err(rt, E_ERROR, "NotSupportedError: el elemento ya tiene una raiz sombra");
    struct wnode *sr = wd_new_elem(DOC(rt), "#shadow-root", 12); if (!sr) js_throw_err(rt, E_RANGE, "memoria agotada");
    sr->parent = h; h->shadow = sr; if (h->flags & WNF_INDOC) sr->flags |= WNF_INDOC;
    wd_set_attr(DOC(rt), sr, "mode", dupn(rt, mode->d, mode->len));
    if (wd_cambio && (h->flags & WNF_INDOC)) wd_cambio(DOC(rt), h, 6, 0, 0, 0);
    touch_on(rt, h); return W(rt, sr);
}
static jv g_sombrasdecl(struct jrt *rt, jv t, jv *args, int argc, int magic)       /* SOMA_1098_ENCAJE: elemento, raiz, modo, foco, elemento... */
{
    (void)t; (void)args; (void)argc; (void)magic; jobj *a = js_arr_new(rt, 0); struct wdoc *d = DOC(rt); if (!d->sombras) return jobjv(a);
    for (struct wnode *n = d->root; n; n = wd_walk_next(n, 0)) if (n->type == WN_ELEM && n->shadow && wd_attr(n->shadow, "#decl")) { js_arr_push(rt, a, W(rt, n)); js_arr_push(rt, a, W(rt, n->shadow)); js_arr_push(rt, a, jbool(!wu_streq(wd_attr(n->shadow, "mode"), "closed"))); js_arr_push(rt, a, jbool(wd_attr(n->shadow, "#foco") != 0)); }
    return jobjv(a);
}
/* SOMA_188: CSS de adoptedStyleSheets: se guarda en la raiz (sombra o documento) y scan_styles lo aplica (sin <style> visible en el DOM) */
static jv g_adoptcss(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    struct wnode *n = node_or_null(ARG(0)); if (!n) return jundef();
    jstr *css = js_tostr(rt, ARG(1));
    wd_set_attr(DOC(rt), n, "#adopted", dupn(rt, css->d, css->len)); n->sel_anc = 0; DOC(rt)->hojas_mut++;   /* SOMA_986 */
    touch_dom(rt); return jundef();
}
static jv g_decl(struct jrt *rt, jv t, jv *args, int argc, int magic) { struct cobl *b = co_lee(js_tostr(rt, ARG(0))->d, 0); struct wb o = {0}; if (b) { co_escribe(b, &o); co_vacia(b); } return jv_wb(rt, &o); }      /* SOMA_1003: un bloque de declaraciones, como lo escribe un navegador */
/* SOMA_1003_CSSOM: las reglas de un <style> que cambia un script. Viven en una lista de JavaScript (una cadena por regla) colgada de su envoltorio; la hoja
 * se rehace una vez al maquetar, no en cada insertRule, y el texto del elemento no se toca. __hojaR(el, lista) la pone; __hojaR(el) da un numero que
 * cambia si cambia el texto del elemento: entonces la lista deja de valer. */
static uint64_t hoja_num(const struct wnode *n) { uint64_t h = 7; if (n->tag == WT_LINK) { const char *u = wd_attr(n, "href"); if (u) h = wu_hash(u, wu_strlen(u)); } for (const struct wnode *c = n->first; c; c = c->next) h = h * 1000003u + ((uint64_t)(uintptr_t)c->name >> 3) + c->tlen; return h & 0xFFFFFFFFFFFFULL; }
static jv g_rueda(struct jrt *rt, jv t, jv *args, int argc, int magic);
static jv g_hojar(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    struct wnode *n = node_or_null(ARG(0)); if (!n) return jundef();
    jv id = jnum(f64_from_i64((int64_t)hoja_num(n))); if (argc < 2) return id;
    jobj *w = wrap(rt, n); js_def(rt, w, Kc(rt, "\377\376hl"), ARG(1), 0); js_def(rt, w, Kc(rt, "\377\376hi"), id, 0); n->f2 |= F2_HOJA; DOC(rt)->hojas_mut++; touch_on(rt, n); return id;
}
/* SOMA_1124: __rueda(el, eje, v, como, dir) para web_js_vista.js. como 0: a v y ya; 1: a v, de camino; 2: donde se pararia si va a v */
static jv g_rueda(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    (void)t; (void)magic; struct wnode *n = node_or_null(ARG(0)); if (!n || argc < 4) return jundef();
    int eje = js_truthy(args[1]), v = (int)f64_to_i64(js_tonum(rt, args[2])), como = (int)f64_to_i64(js_tonum(rt, args[3])), en = n->st && (n->st->snap_t & (eje ? 1 : 2)) && HOST(rt)->engancha;
    if (v < 0) v = 0;
    if (como == 2) return jint(en ? wc_a_css(HOST(rt)->engancha(HOST(rt)->ud, n, eje, wc_de_css(v), (int)f64_to_i64(js_tonum(rt, ARG(4))))) : v);      /* SOMA_1338: v, en pixeles; dentro, en puntos */
    v = wc_de_css(v);
    int32_t *w = eje ? &n->scx : &n->scy; if (*w != v) { *w = v; wd_rodo(DOC(rt), n); }
    if (en && como == 1) (void)HOST(rt)->engancha(HOST(rt)->ud, n, eje, v, 9);
    return jundef();
}
/* SOMA_1007_FLUIDO: elementos personalizados: los que hay de n para abajo (n incluido), en orden, sin entrar en los <template>; tambien los que tienen arbol
 * sombra (quien llama entra en el). Con nombre, solo los de ese nombre. En JavaScript, cada define() miraba el documento entero: YouTube hace 800 */
static int ce_es(const struct wnode *q, const char *nom) { return q->type == WN_ELEM && ((q->name && !q->tag && q->name[0] != '#' && wu_strchr(q->name, '-') && (!nom || wu_streq(q->name, nom))) || q->shadow); }
static const struct wnode *ce_sig(const struct wnode *q, const struct wnode *n)
{
    if (q->first && !(q->type == WN_ELEM && q->tag == WT_TEMPLATE)) return q->first;
    while (q != n && !q->next) q = q->parent;
    return q == n ? 0 : q->next;
}
static int ce_inerte(const struct wnode *n) { for (const struct wnode *q = n; q; q = q->parent) if (q->type == WN_ELEM && q->tag == WT_TEMPLATE) return 1; return 0; }
static jv g_ce_busca(struct jrt *rt, jv t, jv *args, int argc, int m)      /* m 1: solo si hay alguno */
{
    (void)t; struct wnode *n = node_or_null(ARG(0)); const char *nom = argc > 1 && IS_STR(args[1]) ? args[1].u.s->d : 0;
    if (m) { if (n) for (const struct wnode *q = n; q; q = ce_sig(q, n)) if (ce_es(q, 0)) return jbool(1); return jbool(0); }
    jobj *a = js_arr_new(rt, 1); if (!n || ce_inerte(n)) return jobjv(a);
    for (const struct wnode *q = n; q; q = ce_sig(q, n)) if (ce_es(q, nom)) js_arr_push(rt, a, W(rt, (struct wnode *)(uintptr_t)q));
    return jobjv(a);
}
/* SOMA_1007: el texto de una hoja, regla a regla. styled-components y emotion meten miles, de una en una */
static jv g_parte_css(struct jrt *rt, jv t, jv *args, int argc, int m)
{
    (void)t; (void)m; jobj *a = js_arr_new(rt, 1); if (!argc) return jobjv(a);
    jstr *s = js_tostr(rt, args[0]); const char *d = s->d; uint32_t n = s->len, st = 0; int h = 0; char q = 0;
    for (uint32_t i = 0; i < n; i++) {
        char c = d[i]; int fin = 0;
        if (q) { if (c == '\\') i++; else if (c == q) q = 0; continue; }
        if (c == '"' || c == '\'') q = c;
        else if (c == '/' && i + 1 < n && d[i + 1] == '*') { i += 2; while (i + 1 < n && !(d[i] == '*' && d[i + 1] == '/')) i++; i++; }
        else if (c == '{') h++;
        else if (c == '}') { if (--h <= 0) { h = 0; fin = 1; } }
        else if (c == ';' && !h) fin = 1;
        if (fin) { uint32_t x = st, y = i + 1; while (x < y && wu_isspace(d[x])) x++; while (y > x && wu_isspace(d[y - 1])) y--; if (y > x) js_arr_push(rt, a, !x && y == n ? jstrv(s) : jstrv(js_str_new(rt, d + x, y - x))); st = i + 1; }
    }
    return jobjv(a);
}
int js_dom_hoja(struct jrt *rt, struct wnode *n, struct wb *o)               /* sus reglas en texto; 0 = ya no valen */
{
    if (!rt->dom || !n->js) return 0;
    jv l = js_get(rt, jobjv(n->js), Kc(rt, "\377\376hl")), id = js_get(rt, jobjv(n->js), Kc(rt, "\377\376hi"));
    if (l.t != JT_OBJ || js_tonum(rt, id) != f64_from_i64((int64_t)hoja_num(n))) return 0;
    for (uint32_t i = 0; i < l.u.o->alen; i++) if (IS_STR(l.u.o->el[i])) { wb_addn(o, l.u.o->el[i].u.s->d, l.u.o->el[i].u.s->len); wb_addc(o, '\n'); }
    return 1;
}
static jv g_feat(struct jrt *rt, jv t, jv *args, int argc, int magic) { jstr *n = js_tostr(rt, ARG(0)); char b[32]; uint32_t k = n->len < 31 ? n->len : 31; memcpy(b, n->d, k); b[k] = 0; return jbool(!web_feat_off(b)); }   /* SOMA_188 */
static jv g_shadowhost(struct jrt *rt, jv t, jv *args, int argc, int magic) { struct wnode *n = node_or_null(ARG(0)); return n && wd_is_shadow_root(n) ? W(rt, n->parent) : jnull(); }
static jv g_focus(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    struct wnode *n = node_or_null(ARG(0)); if (argc > 1 || (n && wl_inerte(DOC(rt), n))) return jbool(n && wl_inerte(DOC(rt), n));   /* SOMA_978: con un 1 detras, solo lo mira */
    wd_foco(DOC(rt), n);                                                 /* SOMA_972 */
    if (HOST(rt)->focus) HOST(rt)->focus(HOST(rt)->ud, n);
    touch_dom(rt); return jundef();
}
static jv g_svgelem(struct jrt *rt, jv t, jv *args, int argc, int magic) { (void)t; (void)magic; jstr *s = js_tostr(rt, ARG(0)); struct wnode *e = wd_new_elem(DOC(rt), s->d, s->len); if (e) e->f2 |= F2_SVG; return W(rt, e); }
/* SOMA_979_SVG: __svg(nodo, que, a, b): enteros en 16.16, o null */
static jv g_svg(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    (void)t; (void)magic; struct wnode *n = node_or_null(ARG(0)); int64_t r[8]; int k = n && HOST(rt)->svg ? HOST(rt)->svg(HOST(rt)->ud, n, (int)f64_to_i64(js_tonum(rt, ARG(1))), f64_to_i64(js_tonum(rt, ARG(2))), f64_to_i64(js_tonum(rt, ARG(3))), r) : 0;
    if (k <= 0) return jnull();
    jobj *a = js_arr_new(rt, (uint32_t)k); for (int i = 0; i < k; i++) js_arr_push(rt, a, jnum(f64_from_i64(r[i]))); return jobjv(a);
}
/* SOMA_972_CONTROLES: __cam(nodo, que, a, b, c), para web_js_formas.js */
static jv g_campo(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    struct wnode *n = tonode(rt, ARG(0)); int que = (int)f64_to_i64(js_tonum(rt, ARG(1)));
    switch (que) {
    case 0: return jint(wf_validez(n));
    case 1: { struct wb b = {0}; wf_mensaje(DOC(rt), n, wf_validez(n), &b); jv r = Sn(rt, b.p ? b.p : "", b.len); wb_free(&b); return r; }
    case 2: { jstr *m = js_tostr(rt, ARG(2)); wd_aviso_pon(DOC(rt), n, m->d); touch_es(rt, n); return jundef(); }
    case 3: { int b = (int)f64_to_i64(js_tonum(rt, ARG(2))); if (argc > 3) { if (b & (F2_POP | F2_MODAL)) wd_encima(DOC(rt), n, js_truthy(ARG(3)));   /* SOMA_978 */ n->f2 = (uint16_t)(js_truthy(ARG(3)) ? n->f2 | b : n->f2 & ~b); touch_es(rt, n); } return jbool((n->f2 & b) != 0); }
    case 4: { if (!con_seleccion(n)) return jbool(0); jv tmp = jundef(); const char *v = ctl_value(rt, n, &tmp); campo_sel_pon(rt, n, v, (int)f64_to_i64(js_tonum(rt, ARG(2))), (int)f64_to_i64(js_tonum(rt, ARG(3))), js_truthy(ARG(4))); return jbool(1); }
    case 5: return jbool(n->sel_anc > 0 && n->sel < n->sel_anc - 1);
    case 6: return jint(HOST(rt)->clic ? HOST(rt)->clic(HOST(rt)->ud, n, (int)f64_to_i64(js_tonum(rt, ARG(2)))) : 0);
    }
    return jundef();
}
static jv g_setready(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    js_def(rt, DOC(rt)->root->js, Kc(rt, "\377\376rs"), ARG(0), 0); return jundef();
}
static jv win_prop(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    int w, h, sx, sy; view_info(rt, &w, &h, &sx, &sy);
    switch (magic) { case 0: case 2: return jint(w); case 1: case 3: return jint(h); case 4: case 6: return jint(sx); case 5: case 7: return jint(sy); default: return jint(1); }
}
static jv illegal_ctor(struct jrt *rt, jv t, jv *args, int argc, int magic) { js_throw_err(rt, E_TYPE, "Illegal constructor"); }
static jv make_ctor_fn0(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    (void)t; rt->new_target = 0;
    switch (magic) {
    case 0: { jv a[1] = { S(rt, "img") }; jv el = node_method(rt, W(rt, DOC(rt)->root), a, 1, M_CREATEELEM); struct wnode *n = node_or_null(el);
        if (argc > 0) wd_set_attr(DOC(rt), n, "width", dupn(rt, js_tostr(rt, args[0])->d, js_tostr(rt, args[0])->len));
        if (argc > 1) wd_set_attr(DOC(rt), n, "height", dupn(rt, js_tostr(rt, args[1])->d, js_tostr(rt, args[1])->len));
        return el; }
    case 1: { jv a[1] = { S(rt, "option") }; jv el = node_method(rt, W(rt, DOC(rt)->root), a, 1, M_CREATEELEM); struct wnode *n = node_or_null(el);
        if (argc > 0) { jstr *s = js_tostr(rt, args[0]); wd_append(n, wd_new_text(DOC(rt), s->d, s->len)); }
        if (argc > 1) wd_set_attr(DOC(rt), n, "value", dupn(rt, js_tostr(rt, args[1])->d, js_tostr(rt, args[1])->len));
        if (argc > 3 && js_truthy(args[3])) wd_set_attr(DOC(rt), n, "selected", "");
        return el; }
    case 2: { jv a[1] = { S(rt, "audio") }; jv el = node_method(rt, W(rt, DOC(rt)->root), a, 1, M_CREATEELEM);
        if (argc > 0) wd_set_attr(DOC(rt), node_or_null(el), "src", dupn(rt, js_tostr(rt, args[0])->d, js_tostr(rt, args[0])->len));
        return el; }
    case 3: case 4: { jv v = ARG(0); if (v.t == JT_UNDEF) v = S(rt, ""); return node_method(rt, W(rt, DOC(rt)->root), &v, 1, magic == 3 ? M_CREATETEXT : M_CREATECOMMENT); }      /* new Text() esta vacio, no dice "undefined" */
    default: return node_method(rt, W(rt, DOC(rt)->root), args, argc, M_CREATEFRAG);
    }
}
/* SOMA_1120: class Plantilla extends DocumentFragment: lo creado es de la clase que lo pide (el reproductor de Mux y media-chrome: pexels.com) */
static jv make_ctor_fn(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    jobj *nt = rt->new_target, *yo = rt->cur_native; jv r = make_ctor_fn0(rt, t, args, argc, magic);
    if (nt && nt != yo && r.t == JT_OBJ) { jv p = js_get(rt, jobjv(nt), rt->s_prototype); if (p.t == JT_OBJ) r.u.o->proto = p.u.o; }
    return r;
}

/* ------------------------------------------------------------ registro */
struct pdef { const char *name; int id; int rw; };
static const struct pdef NODE_P[] = {
    { "nodeType", P_NODETYPE, 0 }, { "nodeName", P_NODENAME, 0 }, { "nodeValue", P_NODEVALUE, 1 }, { "parentNode", P_PARENTNODE, 0 }, { "parentElement", P_PARENTELEMENT, 0 }, { "childNodes", P_CHILDNODES, 0 },
    { "firstChild", P_FIRSTCHILD, 0 }, { "lastChild", P_LASTCHILD, 0 }, { "nextSibling", P_NEXTSIB, 0 }, { "previousSibling", P_PREVSIB, 0 }, { "ownerDocument", P_OWNERDOC, 0 }, { "isConnected", P_ISCONNECTED, 0 },
    { "textContent", P_TEXTCONTENT, 1 }, { "baseURI", P_BASEURI, 0 }, { 0, 0, 0 }
};
static const struct pdef ELEM_P[] = {
    { "tagName", P_TAGNAME, 0 }, { "localName", P_LOCALNAME, 0 }, { "namespaceURI", P_NS, 0 }, { "id", P_ID, 1 }, { "className", P_CLASSNAME, 1 }, { "children", P_CHILDREN, 0 }, { "firstElementChild", P_FIRSTELEM, 0 }, { "lastElementChild", P_LASTELEM, 0 },
    { "nextElementSibling", P_NEXTELEM, 0 }, { "previousElementSibling", P_PREVELEM, 0 }, { "childElementCount", P_CHILDCOUNT, 0 }, { "innerHTML", P_INNERHTML, 1 }, { "outerHTML", P_OUTERHTML, 1 }, { "innerText", P_INNERTEXT, 1 },
    { "classList", P_CLASSLIST, 0 }, { "style", P_STYLE, 1 }, { "dataset", P_DATASET, 0 }, { "attributes", P_ATTRIBUTES, 0 }, { "offsetWidth", P_OFFSETW, 0 }, { "offsetHeight", P_OFFSETH, 0 }, { "offsetTop", P_OFFSETT, 0 },
    { "offsetLeft", P_OFFSETL, 0 }, { "offsetParent", P_OFFSETPARENT, 0 }, { "clientWidth", P_CLIENTW, 0 }, { "clientHeight", P_CLIENTH, 0 }, { "clientTop", P_CLIENTT, 0 }, { "clientLeft", P_CLIENTL, 0 },
    { "scrollWidth", P_SCROLLW, 0 }, { "scrollHeight", P_SCROLLH, 0 }, { "scrollTop", P_SCROLLT, 1 }, { "scrollLeft", P_SCROLLL, 1 }, { "tabIndex", P_TABINDEX, 1 }, { "hidden", P_HIDDEN, 1 },
    { "contentEditable", P_CONTENTEDITABLE, 1 }, { "isContentEditable", P_ISCE, 0 }, { "shadowRoot", P_SHADOWROOT, 0 },
    { "value", P_VALUE, 1 }, { "checked", P_CHECKED, 1 }, { "defaultChecked", P_DEFCHECKED, 0 }, { "defaultValue", P_DEFVALUE, 0 }, { "selected", P_SELECTED, 1 }, { "selectedIndex", P_SELINDEX, 1 }, { "options", P_OPTIONS, 0 },
    { "selectedOptions", P_SELECTEDOPTIONS, 0 }, { "form", P_FORM, 0 }, { "elements", P_ELEMENTS, 0 }, { "length", P_LENGTH, 0 }, { "files", P_FILES, 0 }, { "indeterminate", P_INDETERMINATE, 1 }, { "selectionStart", P_SELSTART, 1 },
    { "selectionEnd", P_SELEND, 1 }, { "validity", P_VALIDITY, 0 }, { "willValidate", P_WILLVALIDATE, 0 }, { "text", P_TEXT, 1 }, { "type", P_TYPE, 1 }, { "labels", P_LABELS, 0 }, { "naturalWidth", P_NATW, 0 },
    { "naturalHeight", P_NATH, 0 }, { "complete", P_COMPLETE, 0 }, { "currentSrc", P_CURRENTSRC, 0 }, { "contentWindow", P_CONTENTWINDOW, 0 }, { "contentDocument", P_CONTENTDOC, 0 }, { "index", P_INDEX, 0 },
    { "protocol", P_LINK0 + 0, 1 }, { "host", P_LINK0 + 1, 1 }, { "hostname", P_LINK0 + 2, 1 }, { "port", P_LINK0 + 3, 1 }, { "pathname", P_LINK0 + 4, 1 }, { "search", P_LINK0 + 5, 1 }, { "hash", P_LINK0 + 6, 1 }, { "origin", P_LINK0 + 7, 0 },
    { 0, 0, 0 }
};
static const struct pdef DOC_P[] = {
    { "documentElement", P_DOCELEM, 0 }, { "head", P_HEAD, 0 }, { "body", P_BODY, 1 }, { "title", P_TITLE, 1 }, { "URL", P_URL, 0 }, { "documentURI", P_URL, 0 }, { "domain", P_DOMAIN, 0 }, { "referrer", P_REFERRER, 0 },
    { "cookie", P_COOKIE, 1 }, { "readyState", P_READYSTATE, 0 }, { "characterSet", P_CHARSET, 0 }, { "charset", P_CHARSET, 0 }, { "inputEncoding", P_CHARSET, 0 }, { "contentType", P_CONTENTTYPE, 0 }, { "compatMode", P_COMPAT, 0 },
    { "defaultView", P_DEFVIEW, 0 }, { "activeElement", P_ACTIVEEL, 0 }, { "forms", P_FORMS, 0 }, { "images", P_IMAGES, 0 }, { "links", P_LINKS, 0 }, { "scripts", P_SCRIPTS, 0 }, { "all", P_ALL, 0 }, { "embeds", P_EMBEDS, 0 },
    { "styleSheets", P_STYLESHEETS, 0 }, { "hidden", P_DOCHIDDEN, 0 }, { "visibilityState", P_VISIBILITY, 0 }, { "lastModified", P_LASTMOD, 0 }, { "doctype", P_DOCTYPE, 0 }, { "scrollingElement", P_SCROLLINGEL, 0 },
    { "currentScript", P_CURRENTSCRIPT, 0 }, { 0, 0, 0 }
};
struct mdef { const char *name; int id; int nargs; };
static const struct mdef NODE_M[] = {
    { "appendChild", M_APPEND, 1 }, { "insertBefore", M_INSBEFORE, 2 }, { "removeChild", M_REMOVECHILD, 1 }, { "replaceChild", M_REPLACECHILD, 2 }, { "cloneNode", M_CLONE, 1 }, { "contains", M_CONTAINS, 1 }, { "compareDocumentPosition", M_ORDEN, 1 },
    { "hasChildNodes", M_HASCHILD, 0 }, { "getRootNode", M_GETROOT, 0 }, { "isSameNode", M_ISSAME, 1 }, { "normalize", M_NOP, 0 }, { 0, 0, 0 }
};
static const struct mdef ELEM_M[] = {
    { "getAttribute", M_GETATTR, 1 }, { "setAttribute", M_SETATTR, 2 }, { "removeAttribute", M_REMOVEATTR, 1 }, { "hasAttribute", M_HASATTR, 1 }, { "hasAttributes", M_HASATTRS, 0 }, { "getAttributeNames", M_ATTRNAMES, 0 },
    { "getAttributeNS", M_ATTRNS, 2 }, { "setAttributeNS", M_ATTRNS + 1, 3 }, { "removeAttributeNS", M_ATTRNS + 2, 2 }, { "hasAttributeNS", M_ATTRNS + 3, 2 },
    { "querySelector", M_QS, 1 }, { "querySelectorAll", M_QSA, 1 }, { "matches", M_MATCHES, 1 }, { "webkitMatchesSelector", M_MATCHES, 1 }, { "msMatchesSelector", M_MATCHES, 1 }, { "closest", M_CLOSEST, 1 },
    { "getElementsByTagName", M_BYTAG, 1 }, { "getElementsByClassName", M_BYCLASS, 1 }, { "getElementsByTagNameNS", M_BYTAG, 2 }, { "reset", M_RESET, 0 }, { "submit", M_SUBMIT, 0 }, { "select", M_SELECT, 0 },
    { "getBoundingClientRect", M_RECT, 0 }, { 0, 0, 0 }
};
static const struct mdef DOC_M[] = {
    { "getElementById", M_BYID, 1 }, { "getElementsByName", M_BYNAME, 1 }, { "createElement", M_CREATEELEM, 1 }, { "createTextNode", M_CREATETEXT, 1 }, { "createComment", M_CREATECOMMENT, 1 },
    { "createDocumentFragment", M_CREATEFRAG, 0 }, { "importNode", M_IMPORT, 2 }, { "adoptNode", M_NOP, 1 }, { "hasFocus", M_HASFOCUS, 0 }, { "write", M_WRITE, 1 }, { "writeln", M_WRITELN, 1 },
    { "open", M_NOP, 0 }, { "close", M_NOP, 0 }, { "execCommand", M_FALSE, 1 }, { "elementFromPoint", M_ELEMFROMPOINT, 2 }, { 0, 0, 0 }
};
static jobj *mkclass(struct jrt *rt, const char *name, jobj *parent_proto)
{
    jobj *proto = js_obj_new(rt, parent_proto ? parent_proto : rt->p_object);
    jobj *c = js_native(rt, name, illegal_ctor, 0, 0);
    js_def(rt, c, rt->s_prototype, jobjv(proto), JP_NOCONF | JP_RO); js_def(rt, proto, rt->s_constructor, jobjv(c), 0);
    js_def(rt, rt->global, js_intern_c(rt, name), jobjv(c), 0);
    js_def(rt, proto, js_intern_c(rt, "\377\376toStringTag"), S(rt, name), 0);
    return proto;
}
static void reg_props(struct jrt *rt, jobj *proto, const struct pdef *t)
{
    for (; t->name; t++) js_getter(rt, proto, t->name, node_prop, t->rw ? node_prop : 0, t->id);
}
static void reg_methods(struct jrt *rt, jobj *proto, const struct mdef *t)
{
    for (; t->name; t++) js_method(rt, proto, t->name, node_method, t->nargs, t->id);
}
/* SOMA_530_CSS: CSS.supports(prop, valor) y CSS.supports("(cond)") con lo que de verdad sabe el motor (antes, siempre false) */
static jv g_csssup(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    (void)t; (void)magic;
    jstr *a = js_tostr(rt, ARG(0));
    if (argc > 1) { jstr *b = js_tostr(rt, ARG(1)); return jbool(wc_supports(css(rt), a->d, a->len, b->d, b->len) != 0); }
    return jbool(wc_supports(css(rt), a->d, a->len, 0, 0) != 0);
}
static void reg_g(struct jrt *rt, const char *name, jnative f, int nargs) { js_def(rt, rt->global, js_intern_c(rt, name), jobjv(js_native(rt, name, f, nargs, 0)), 0); }
static void reg_g2(struct jrt *rt, const char *name, jnative f, int nargs, int magic) { js_def(rt, rt->global, js_intern_c(rt, name), jobjv(js_native(rt, name, f, nargs, magic)), 0); }

static void todo_poda(struct jrt *rt) { dom_poda(rt); rangos_poda(rt); }
void js_dom_init(struct jrt *rt)
{
    web_diag_quieto++;                                               /* SOMA_959: lo que mira el propio motor al arrancar no cuenta */
    struct dom *d = (struct dom *)js_alloc(rt, (uint32_t)sizeof *d); rt->dom = d; rt->dyn = &DYN; rt->al_marcar = dom_marca; rt->al_podar = todo_poda; wd_plantilla = plantilla_de;   /* SOMA_980 */
    wu_copy(d->url, HOST(rt)->url ? HOST(rt)->url : "about:blank", sizeof d->url);
    /* jerarquia de prototipos */
    mkclass(rt, "EventTarget", 0);
    d->p_node = mkclass(rt, "Node", 0);
    d->p_elem = mkclass(rt, "Element", d->p_node);
    d->p_html = mkclass(rt, "HTMLElement", d->p_elem);
    d->p_doc = mkclass(rt, "Document", d->p_node);
    d->p_hdoc = mkclass(rt, "HTMLDocument", d->p_doc);
    jobj *cd = mkclass(rt, "CharacterData", d->p_node);
    d->p_text = mkclass(rt, "Text", cd); d->p_comment = mkclass(rt, "Comment", cd);
    (void)mkclass(rt, "CDATASection", d->p_text); (void)mkclass(rt, "ProcessingInstruction", cd);   /* SOMA 188B: los parchea el polyfill ShadyDOM de YouTube */
    d->p_frag = mkclass(rt, "DocumentFragment", d->p_node);
    jobj *svg = mkclass(rt, "SVGElement", d->p_elem);
    static const struct { int tag; const char *name; } TAGS[] = {
        { WT_A, "HTMLAnchorElement" }, { WT_IMG, "HTMLImageElement" }, { WT_INPUT, "HTMLInputElement" }, { WT_FORM, "HTMLFormElement" }, { WT_BUTTON, "HTMLButtonElement" },
        { WT_SELECT, "HTMLSelectElement" }, { WT_TEXTAREA, "HTMLTextAreaElement" }, { WT_OPTION, "HTMLOptionElement" }, { WT_CANVAS, "HTMLCanvasElement" }, { WT_SCRIPT, "HTMLScriptElement" },
        { WT_IFRAME, "HTMLIFrameElement" }, { WT_BODY, "HTMLBodyElement" }, { WT_HTML, "HTMLHtmlElement" }, { WT_HEAD, "HTMLHeadElement" }, { WT_LINK, "HTMLLinkElement" }, { WT_STYLE, "HTMLStyleElement" },
        { WT_TABLE, "HTMLTableElement" }, { WT_TR, "HTMLTableRowElement" }, { WT_TD, "HTMLTableCellElement" }, { WT_VIDEO, "HTMLVideoElement" }, { WT_AUDIO, "HTMLAudioElement" }, { WT_DIV, "HTMLDivElement" },
        { WT_SPAN, "HTMLSpanElement" }, { WT_P, "HTMLParagraphElement" }, { WT_UL, "HTMLUListElement" }, { WT_OL, "HTMLOListElement" }, { WT_LI, "HTMLLIElement" }, { WT_LABEL, "HTMLLabelElement" },
        { WT_META, "HTMLMetaElement" }, { WT_TITLE, "HTMLTitleElement" }, { WT_BR, "HTMLBRElement" }, { WT_HR, "HTMLHRElement" }, { WT_H1, "HTMLHeadingElement" }, { WT_PRE, "HTMLPreElement" }, { WT_DIALOG, "HTMLDialogElement" },
        { WT_TEMPLATE, "HTMLTemplateElement" }, { WT_DETAILS, "HTMLDetailsElement" }, { WT_FIELDSET, "HTMLFieldSetElement" }, { WT_PROGRESS, "HTMLProgressElement" }, { 0, 0 }
    };
    for (int i = 0; TAGS[i].name; i++) d->p_tag[TAGS[i].tag] = mkclass(rt, TAGS[i].name, d->p_html);
    for (int t = WT_H2; t <= WT_H6; t++) d->p_tag[t] = d->p_tag[WT_H1];
    d->p_tag[WT_TH] = d->p_tag[WT_TD]; d->p_tag[WT_SVG] = svg;
    d->p_style = js_obj_new(rt, rt->p_object); d->p_cstyle = js_obj_new(rt, d->p_style); d->p_dataset = js_obj_new(rt, rt->p_object);
    d->p_storage = js_obj_new(rt, rt->p_object); d->p_classlist = js_obj_new(rt, rt->p_object);
    d->p_nodelist = js_obj_new(rt, rt->p_object); d->p_coleccion = js_obj_new(rt, rt->p_object);
    {   /* SOMA_971: no son Array, pero tienen lo suyo (y, sin que se vea, map y filter: los usa el prelude) */
        static const char *const NM[] = { "forEach", "entries", "keys", "values", "map", "filter", "some", "every", "find", "findIndex", "indexOf", "includes", "slice", "concat", "reduce", "join", "\377\376iterator", 0 };
        for (int i = 0; NM[i]; i++) { jv f = js_get_c(rt, jobjv(rt->p_array), NM[i]); js_def(rt, d->p_nodelist, js_intern_c(rt, NM[i]), f, i < 4 ? JP_ENUM : 0); js_def(rt, d->p_coleccion, js_intern_c(rt, NM[i]), f, 0); }
        js_def(rt, d->p_nodelist, js_intern_c(rt, "\377\376toStringTag"), S(rt, "NodeList"), 0); js_def(rt, d->p_coleccion, js_intern_c(rt, "\377\376toStringTag"), S(rt, "HTMLCollection"), 0);
    }
    js_def(rt, rt->global, js_intern_c(rt, "NodeList"), jobjv(js_native(rt, "NodeList", illegal_ctor, 0, 0)), 0);
    js_def(rt, js_get_c(rt, jobjv(rt->global), "NodeList").u.o, rt->s_prototype, jobjv(d->p_nodelist), 0);
    { jobj *c = js_native(rt, "HTMLCollection", illegal_ctor, 0, 0); js_def(rt, c, rt->s_prototype, jobjv(d->p_coleccion), JP_NOCONF | JP_RO); js_def(rt, d->p_coleccion, rt->s_constructor, jobjv(c), 0); js_def(rt, rt->global, js_intern_c(rt, "HTMLCollection"), jobjv(c), 0); }
    js_method(rt, d->p_coleccion, "item", node_method, 1, M_ITEM); js_method(rt, d->p_coleccion, "namedItem", node_method, 1, M_NAMEDITEM); js_def(rt, d->p_nodelist, rt->s_constructor, js_get_c(rt, jobjv(rt->global), "NodeList"), 0);
    reg_props(rt, d->p_node, NODE_P); reg_props(rt, d->p_elem, ELEM_P); reg_props(rt, d->p_doc, DOC_P);
    for (const struct attrdef *a = ATTRS; a->prop; a++) js_getter(rt, d->p_html, a->prop, node_prop, node_prop, ATTR_BASE + (int)(a - ATTRS));
    js_getter(rt, d->p_text, "data", node_prop, node_prop, P_NODEVALUE); js_getter(rt, d->p_text, "length", node_prop, 0, P_LENGTH); js_getter(rt, d->p_comment, "data", node_prop, node_prop, P_NODEVALUE);
    js_getter(rt, d->p_text, "wholeText", node_prop, 0, P_TEXTCONTENT);
    reg_methods(rt, d->p_node, NODE_M); reg_methods(rt, d->p_elem, ELEM_M); reg_methods(rt, d->p_doc, DOC_M);
    reg_methods(rt, d->p_doc, (const struct mdef[]){ { "querySelector", M_QS, 1 }, { "querySelectorAll", M_QSA, 1 }, { "getElementsByTagName", M_BYTAG, 1 }, { "getElementsByClassName", M_BYCLASS, 1 }, { 0, 0, 0 } });
    reg_methods(rt, d->p_frag, (const struct mdef[]){ { "querySelector", M_QS, 1 }, { "querySelectorAll", M_QSA, 1 }, { "getElementById", M_BYID, 1 }, { "elementFromPoint", M_ELEMFROMPOINT, 2 }, { 0, 0, 0 } });
    {   /* SOMA 188B: mezcla ParentNode tambien en DocumentFragment y Document (YouTube: Array.from(fragment.children)) */
        static const struct pdef PN[] = { { "children", P_CHILDREN, 0 }, { "firstElementChild", P_FIRSTELEM, 0 }, { "lastElementChild", P_LASTELEM, 0 }, { "childElementCount", P_CHILDCOUNT, 0 }, { 0, 0, 0 } };
        reg_props(rt, d->p_frag, PN); reg_props(rt, d->p_doc, PN);
    }
    js_method(rt, d->p_nodelist, "item", node_method, 1, M_ITEM);
    js_method(rt, d->p_style, "getPropertyValue", node_method, 1, M_STYLE_GET); js_method(rt, d->p_style, "setProperty", node_method, 3, M_STYLE_SET); js_method(rt, d->p_style, "removeProperty", node_method, 1, M_STYLE_REMOVE);
    js_method(rt, d->p_style, "item", node_method, 1, M_STYLE_ITEM); js_getter(rt, d->p_style, "cssText", node_method, node_method, M_CSSTEXT); js_getter(rt, d->p_style, "length", node_method, 0, M_STYLE_LENGTH);
    js_method(rt, d->p_cstyle, "getPropertyValue", node_method, 1, M_STYLE_GET);
    js_method(rt, d->p_classlist, "add", node_method, 1, M_CL_ADD); js_method(rt, d->p_classlist, "remove", node_method, 1, M_CL_REMOVE); js_method(rt, d->p_classlist, "toggle", node_method, 2, M_CL_TOGGLE);
    js_method(rt, d->p_classlist, "contains", node_method, 1, M_CL_CONTAINS); js_method(rt, d->p_classlist, "replace", node_method, 2, M_CL_REPLACE); js_method(rt, d->p_classlist, "item", node_method, 1, M_CL_ITEM);
    js_method(rt, d->p_classlist, "toString", node_method, 0, M_CL_STR); js_method(rt, d->p_classlist, "forEach", node_method, 1, M_CL_FOREACH);
    js_def(rt, d->p_classlist, js_intern_c(rt, "\377\376iterator"), jobjv(js_native(rt, "values", node_method, 0, M_CL_ITER)), 0);
    js_getter(rt, d->p_classlist, "length", node_method, 0, M_CL_LENGTH); js_getter(rt, d->p_classlist, "value", node_method, node_method, M_CL_VALUE);
    js_method(rt, d->p_storage, "getItem", node_method, 1, M_ST_GETITEM); js_method(rt, d->p_storage, "setItem", node_method, 2, M_ST_SETITEM); js_method(rt, d->p_storage, "removeItem", node_method, 1, M_ST_REMOVEITEM);
    js_method(rt, d->p_storage, "clear", node_method, 0, M_ST_CLEAR); js_method(rt, d->p_storage, "key", node_method, 1, M_ST_KEY); js_getter(rt, d->p_storage, "length", node_method, 0, M_ST_LENGTH);
    /* constructores de fabrica */
    static const char *FN[] = { "Image", "Option", "Audio", "Text", "Comment", "DocumentFragment" };
    for (int i = 0; i < 6; i++) {
        jobj *c = js_native(rt, FN[i], make_ctor_fn, 0, i); jv old = js_get_c(rt, jobjv(rt->global), FN[i]);
        if (old.t == JT_OBJ) { jv pr = js_get(rt, old, rt->s_prototype); js_def(rt, c, rt->s_prototype, pr, JP_NOCONF | JP_RO); }
        js_def(rt, rt->global, js_intern_c(rt, FN[i]), jobjv(c), 0);
    }
    /* objetos globales */
    jobj *docw = wrap(rt, DOC(rt)->root);
    js_def(rt, rt->global, js_intern_c(rt, "document"), jobjv(docw), 0);
    js_def(rt, rt->global, js_intern_c(rt, "localStorage"), hostobj(rt, d->p_storage, HK_STORAGE, (void *)1, 1), 0);
    js_def(rt, rt->global, js_intern_c(rt, "sessionStorage"), hostobj(rt, d->p_storage, HK_STORAGE, (void *)2, 1), 0);
    static const char *WP[] = { "innerWidth", "innerHeight", "outerWidth", "outerHeight", "scrollX", "scrollY", "pageXOffset", "pageYOffset", "devicePixelRatio" };
    for (int i = 0; i < 9; i++) js_getter(rt, rt->global, WP[i], win_prop, 0, i);
    reg_g(rt, "__resolve", g_resolve, 2); reg_g(rt, "__url", g_url, 0); reg_g(rt, "__nav", g_nav, 2); reg_g(rt, "__rnd32", g_rnd32, 0); reg_g(rt, "__hist", g_hist, 1); reg_g(rt, "__ua", g_ua, 0);
    wcv_js_register(rt);   /* SOMA_526_CANVAS */
    wc_css_vale_h = wc_css_vale; reg_g(rt, "__csssup", g_csssup, 2);   /* SOMA_530_CSS */
    reg_g(rt, "__alert", g_alert, 1); js_def(rt, rt->global, js_intern_c(rt, "__confirm"), jobjv(js_native(rt, "__confirm", g_alert, 1, 1)), 0); js_def(rt, rt->global, js_intern_c(rt, "__prompt"), jobjv(js_native(rt, "__prompt", g_alert, 2, 2)), 0); reg_g(rt, "__now", g_now, 0); reg_g(rt, "__scrollTo", g_scroll, 2); reg_g(rt, "__fetch", g_fetch, 5); reg_g(rt, "__cstyle", g_cstyle, 1);
    reg_g(rt, "__attrfn", g_attrfn, 2); reg_g(rt, "__sombrasDecl", g_sombrasdecl, 0); reg_g(rt, "__imgMira", g_imgmira, 1); reg_g(rt, "__blanda", g_blanda, 1); reg_g(rt, "__parseFrag", g_parsefrag, 1); reg_g(rt, "__activate", g_activate, 1); reg_g(rt, "__cam", g_campo, 2); reg_g(rt, "__docNuevo", g_docnuevo, 2); reg_g(rt, "__xmlElem", g_xmlelem, 2); reg_g(rt, "__focus", g_focus, 1); reg_g(rt, "__attachShadow", g_attachshadow, 2); reg_g(rt, "__shadowHost", g_shadowhost, 1); reg_g(rt, "__adoptCss", g_adoptcss, 2); reg_g(rt, "__feat", g_feat, 1); reg_g(rt, "__setready", g_setready, 1);
    js_worker_init(rt);   /* SOMA_840_WEB_WORKERS: __wk antes del prelude */
    /* prelude en JS */
    reg_g(rt, "__diag", g_diag, 1); reg_g(rt, "__hojaR", g_hojar, 2); reg_g(rt, "__rueda", g_rueda, 5); reg_g(rt, "__parteCss", g_parte_css, 1); reg_g(rt, "__ceBusca", g_ce_busca, 2); reg_g2(rt, "__ceHay", g_ce_busca, 1, 1); reg_g(rt, "__decl", g_decl, 1); reg_g2(rt, "__t0", g_tiempo, 0, 1);
    if (HOST(rt) && HOST(rt)->red) { js_def(rt, rt->global, js_intern_c(rt, "__net3"), jobjv(js_native(rt, "__net3", g_net, 6, 2)), 0); js_def(rt, rt->global, js_intern_c(rt, "__net"), jobjv(js_native(rt, "__net", g_net, 9, 0)), 0); js_def(rt, rt->global, js_intern_c(rt, "__net2"), jobjv(js_native(rt, "__net2", g_net, 2, 1)), 0); }
    rt->de_casa = 1;
    int ok = 0; jv r = js_eval_string(rt, WEB_BASE, (uint32_t)sizeof WEB_BASE - 1, &ok);   /* SOMA_968: src/apps/web_js_base.js */
    if (ok) r = js_eval_string(rt, WEB_PRELUDE, (uint32_t)sizeof WEB_PRELUDE - 1, &ok);
    { jv tp = js_get_c(rt, jobjv(rt->global), "__tipos"); if (tp.t == JT_OBJ) js_def(rt, rt->global, Kc(rt, "\377\376tipos"), tp, 0); (void)js_delete(rt, rt->global, Kc(rt, "__tipos")); }   /* SOMA_970 */
    if (ok) r = js_eval_string(rt, WEB_URL, (uint32_t)sizeof WEB_URL - 1, &ok);             /* SOMA_982: src/apps/web_js_url.js */
    if (HOST(rt) && HOST(rt)->ventana) js_def(rt, rt->global, js_intern_c(rt, "__win"), jobjv(js_native(rt, "__win", g_win, 4, 0)), 0);
    if (ok) r = js_eval_string(rt, WEB_RED, (uint32_t)sizeof WEB_RED - 1, &ok);             /* SOMA_960_FETCH: src/apps/web_js_red.js */
    if (ok) r = js_eval_string(rt, WEB_VENTANA, (uint32_t)sizeof WEB_VENTANA - 1, &ok);             /* SOMA_984: src/apps/web_js_ventana.js */
    { void js_cripto_init(struct jrt *rt); js_cripto_init(rt); if (ok) r = js_eval_string(rt, WEB_CRIPTO, (uint32_t)sizeof WEB_CRIPTO - 1, &ok); (void)js_delete(rt, rt->global, Kc(rt, "__cri")); }   /* SOMA_977_CRIPTO: src/apps/web_js_cripto.js */
    if (HOST(rt) && HOST(rt)->caja) {                                                      /* SOMA_962_VISTA: src/apps/web_js_vista.js */
        reg_g2(rt, "__caja", g_vista, 1, VG_CAJA); reg_g2(rt, "__medios", g_vista, 1, VG_MEDIOS); reg_g2(rt, "__cuadro", g_vista, 1, VG_CUADRO); reg_g2(rt, "__rodo", g_vista, 0, VG_RODO); reg_g(rt, "__vv", g_vv, 0);
        if (ok) r = js_eval_string(rt, WEB_VISTA, (uint32_t)sizeof WEB_VISTA - 1, &ok);
        if (HOST(rt)->anima) { reg_g2(rt, "__anima", g_anima, 6, 0); reg_g2(rt, "__animas", g_anima, 1, 1); if (ok) r = js_eval_string(rt, WEB_ANIMA, (uint32_t)sizeof WEB_ANIMA - 1, &ok); }   /* SOMA_964: src/apps/web_js_anima.js */
        {   /* SOMA_969: src/apps/web_js_edita.js */
            static const char *const SN[] = { "__rnew", "__rget", "__rset", "__rcmp", "__rtxt", "__sget", "__sset", "__rmide", "__rpunto", "__rhijo", "__clip", "__captura" };
            for (int i = 0; i < 12; i++) reg_g2(rt, SN[i], g_sel, 2, i);
            if (ok) r = js_eval_string(rt, WEB_EDITA, (uint32_t)sizeof WEB_EDITA - 1, &ok);
            if (ok) r = js_eval_string(rt, WEB_RATON, (uint32_t)sizeof WEB_RATON - 1, &ok);
            for (int i = 0; i < 12; i++) (void)js_delete(rt, rt->global, Kc(rt, SN[i]));
            jv e = js_get_c(rt, jobjv(rt->global), "__editaEv"); if (js_is_callable(e)) js_def(rt, rt->global, Kc(rt, "\377\376edita"), e, 0);
            (void)js_delete(rt, rt->global, Kc(rt, "__editaEv"));
        }
        if (HOST(rt)->tiempo) { reg_g2(rt, "__tpo", g_tiempo, 2, 0); if (ok) r = js_eval_string(rt, WEB_TIEMPOS, (uint32_t)sizeof WEB_TIEMPOS - 1, &ok); }   /* SOMA_1001: src/apps/web_js_tiempos.js */
        jv f = js_get_c(rt, jobjv(rt->global), "__cuadroEv"); if (js_is_callable(f)) js_def(rt, rt->global, Kc(rt, "\377\376cuadro"), f, 0);
        (void)js_delete(rt, rt->global, Kc(rt, "__cuadroEv"));
    }
    if (HOST(rt) && HOST(rt)->fuente) reg_g(rt, "__fte", g_fuente, 3);
    if (ok) r = js_eval_string(rt, WEB_LETRAS, (uint32_t)sizeof WEB_LETRAS - 1, &ok);      /* SOMA_1010: src/apps/web_js_letras.js; SOMA_1014: tambien sin maquetador */
    if (ok) r = js_eval_string(rt, WEB_APIS, (uint32_t)sizeof WEB_APIS - 1, &ok);          /* SOMA_971_COMPAT: src/apps/web_js_apis.js */
    if (HOST(rt) && HOST(rt)->svg) { reg_g(rt, "__svg", g_svg, 4); reg_g(rt, "__svgElem", g_svgelem, 1); if (ok) r = js_eval_string(rt, WEB_SVG, (uint32_t)sizeof WEB_SVG - 1, &ok); (void)js_delete(rt, rt->global, Kc(rt, "__svg")); (void)js_delete(rt, rt->global, Kc(rt, "__svgElem")); }   /* SOMA_979_SVG: src/apps/web_js_svg.js */
    if (ok) r = js_eval_string(rt, WEB_FORMAS, (uint32_t)sizeof WEB_FORMAS - 1, &ok);      /* SOMA_972_CONTROLES: src/apps/web_js_formas.js */
    reg_g(rt, "__zip", g_zip, 5); if (ok) r = js_eval_string(rt, WEB_MAS, (uint32_t)sizeof WEB_MAS - 1, &ok);      /* SOMA_985: src/apps/web_js_mas.js */
    if (ok) r = js_eval_string(rt, WEB_INTL, (uint32_t)sizeof WEB_INTL - 1, &ok);          /* SOMA_1098_ENCAJE: src/apps/web_js_intl.js */
    if (ok) r = js_eval_string(rt, WEB_LIENZO, (uint32_t)sizeof WEB_LIENZO - 1, &ok);      /* SOMA_1011: src/apps/web_js_lienzo.js */
#ifdef SOMA_GL
    reg_g(rt, "__glCarga", g_gl_carga, 0); if (ok) r = js_eval_string(rt, WEB_GLYA, (uint32_t)sizeof WEB_GLYA - 1, &ok);      /* SOMA_1136: src/apps/web_js_glya.js y web_js_gl.js */
#endif
    if (HOST(rt) && HOST(rt)->medio) { reg_g(rt, "__medio", g_medio, 9); if (ok) r = js_eval_string(rt, WEB_MEDIOS, (uint32_t)sizeof WEB_MEDIOS - 1, &ok); if (ok) r = js_eval_string(rt, WEB_SUBTITULOS, (uint32_t)sizeof WEB_SUBTITULOS - 1, &ok); { jv f = js_get_c(rt, jobjv(rt->global), "__medioEv"); if (js_is_callable(f)) js_def(rt, rt->global, Kc(rt, "\377\376medio"), f, 0); (void)js_delete(rt, rt->global, Kc(rt, "__medioEv")); } }   /* SOMA_1032_VIDEO */
    if (ok) r = js_eval_string(rt, WEB_CLASES, (uint32_t)sizeof WEB_CLASES - 1, &ok);      /* SOMA_985_CLASES: src/apps/web_js_clases.js, la ultima */
    { jv f = js_get_c(rt, jobjv(rt->global), "__alterna"); if (js_is_callable(f)) js_def(rt, rt->global, Kc(rt, "\377\376alterna"), f, 0); (void)js_delete(rt, rt->global, Kc(rt, "__alterna")); (void)js_delete(rt, rt->global, Kc(rt, "__cam")); }
    { jv f = js_get_c(rt, jobjv(rt->global), "__netEv"); if (js_is_callable(f)) js_def(rt, rt->global, Kc(rt, "\377\376net"), f, 0); (void)js_delete(rt, rt->global, Kc(rt, "__netEv")); } web_diag_quieto--;
    /* SOMA 148: capturar callback privado y borrar el gancho global. */
    if (ok) { jv mo = js_get_c(rt, jobjv(rt->global), "__soma148MutationNotify");
        if (js_is_callable(mo)) d->mo148_cb = mo.u.o;
        (void)js_delete(rt, rt->global, Kc(rt, "__soma148MutationNotify"));
    }
    {   jobj *L = js_obj_new(rt, 0), *G = rt->global;                /* SOMA_1009 */
        for (uint32_t k = 0; k < G->np; k++) { struct jprop pv, *q; jstr *nm = G->fo->t->k[k]; if (!nm || nm->d[0] == '_' || (uint8_t)nm->d[0] > 127 || !(q = js_ve(G, nm, &pv)) || (q->flags & JP_ACC)) continue;
            if (js_is_callable(q->val) || wu_streq(nm->d, "JSON") || wu_streq(nm->d, "Math") || wu_streq(nm->d, "Reflect")) js_def(rt, L, nm, q->val, 0); }
        js_def(rt, G, js_intern_c(rt, "\377\376limpio"), jobjv(L), 0); rt->limpio = L; }
    rt->de_casa = 0;
    if (!ok) { jstr *m = js_tostr(rt, js_get(rt, r, rt->s_message)); char b[300]; wu_copy(b, "prelude: ", sizeof b); wu_copy(b + 9, m->d, sizeof b - 9); js_log(rt, 2, b); }
}

/* ------------------------------------------------------------ eventos desde el navegador */
static const char *event_class(const char *t)
{
    if (wu_streq(t, "click") || wu_streq(t, "contextmenu") || wu_streq(t, "auxclick") || wu_streq(t, "gotpointercapture") || wu_streq(t, "lostpointercapture")) return "PointerEvent";
    if (wu_streq(t, "dblclick") || wu_streq(t, "mousedown") || wu_streq(t, "mouseup") || wu_streq(t, "mousemove") || wu_streq(t, "mouseover") || wu_streq(t, "mouseout") ||
        wu_streq(t, "mouseenter") || wu_streq(t, "mouseleave") || 0) return "MouseEvent";
    if (wu_starts(t, "pointer")) return "PointerEvent";
    if (wu_streq(t, "keydown") || wu_streq(t, "keyup") || wu_streq(t, "keypress")) return "KeyboardEvent";
    if (wu_streq(t, "focus") || wu_streq(t, "blur") || wu_streq(t, "focusin") || wu_streq(t, "focusout")) return "FocusEvent";
    if (wu_streq(t, "wheel")) return "WheelEvent";
    if (wu_streq(t, "input") || wu_streq(t, "beforeinput")) return "InputEvent";
    if (wu_streq(t, "submit")) return "SubmitEvent";
    if (wu_starts(t, "transition")) return "TransitionEvent";   /* SOMA_188 */
    if (wu_starts(t, "animation")) return "AnimationEvent";
    return "Event";
}
/* SOMA_187A: KeyboardEvent.code a partir de key (disposicion US): "h" -> "KeyH", "7" -> "Digit7", " " -> "Space", signos -> "Minus"... */
static void key_code_name(const char *k, char *out, uint32_t max)
{
    out[0] = 0; if (!k || !k[0]) return;
    if (!k[1]) {
        char c = k[0];
        if (c >= 'a' && c <= 'z') { wu_copy(out, "KeyX", max); out[3] = (char)(c - 32); return; }
        if (c >= 'A' && c <= 'Z') { wu_copy(out, "KeyX", max); out[3] = c; return; }
        if (c >= '0' && c <= '9') { wu_copy(out, "DigitX", max); out[5] = c; return; }
        static const struct { char c; const char *n; } P[] = { { ' ', "Space" }, { '-', "Minus" }, { '=', "Equal" }, { ',', "Comma" }, { '.', "Period" }, { '/', "Slash" }, { ';', "Semicolon" },
            { '\'', "Quote" }, { '[', "BracketLeft" }, { ']', "BracketRight" }, { '\\', "Backslash" }, { '`', "Backquote" }, { 0, 0 } };
        for (int i = 0; P[i].n; i++) if (P[i].c == c) { wu_copy(out, P[i].n, max); return; }
        return;
    }
    wu_copy(out, k, max);   /* Enter, Tab, Escape, ArrowUp... coinciden con key */
}
int js_dom_escucha(struct jrt *rt, const char *tipo) { jv tp = js_get(rt, jobjv(rt->global), Kc(rt, "\377\376tipos")); return tp.t == JT_OBJ && js_pos(tp.u.o, Kc(rt, tipo)) >= 0; }   /* SOMA_970 */
/* SOMA_1091_MENUS: este nodo, el mismo, escucha ese evento (addEventListener u onclick = f). Solo mira lo guardado: no corre nada de la pagina */
int js_dom_oye(struct jrt *rt, const struct wnode *n, const char *tipo)
{
    const jobj *o = n ? (const jobj *)n->js : 0; struct jprop p, q; if (!o) return 0;
    if (js_ve(o, Kc(rt, "__l"), &p) && p.val.t == JT_OBJ && js_ve(p.val.u.o, Kc(rt, tipo), &q) && q.val.t == JT_OBJ && q.val.u.o->alen > 0) return 1;
    char k[40]; k[0] = 1; k[1] = 'o'; k[2] = 'n'; wu_copy(k + 3, tipo, sizeof k - 3);
    return js_ve(o, Kc(rt, k), &p) && p.val.t == JT_OBJ;
}
int js_dom_dispatch(struct jrt *rt, struct wnode *target, const char *type, int x, int y, int key, const char *keystr, int mods)
{
    const char *cls = event_class(type);
    int hay_rat = rt->rat.hay; rt->rat.hay = 0;
    if ((cls[0] == 'T' && cls[1] == 'r') || cls[0] == 'A' || (hay_rat && (cls[0] == 'M' || cls[0] == 'P' || cls[0] == 'W'))) {      /* SOMA_964, SOMA_970: puede haber miles y casi nunca los escucha nadie */
        jv tp = js_get(rt, jobjv(rt->global), Kc(rt, "\377\376tipos"));   /* lo que alguien ha pedido escuchar alguna vez (web_js_prelude.h) */
        if (tp.t == JT_OBJ && js_pos(tp.u.o, Kc(rt, type)) < 0) {
            char at[40]; wu_copy(at, "on", sizeof at); wu_copy(at + 2, type, sizeof at - 2);
            const struct wnode *q = target; while (q && !(q->type == WN_ELEM && wd_attr(q, at))) q = q->parent;
            if (!q) return 0;
        }
    }
    int nobub = wu_streq(type, "focus") || wu_streq(type, "blur") || wu_streq(type, "mouseenter") || wu_streq(type, "mouseleave") || wu_streq(type, "load") || wu_streq(type, "scroll") || wu_streq(type, "error");
    if (hay_rat && (wu_streq(type, "pointerenter") || wu_streq(type, "pointerleave"))) nobub = 1;
    int nocancel = wu_streq(type, "focus") || wu_streq(type, "blur") || wu_streq(type, "focusin") || wu_streq(type, "focusout") || wu_streq(type, "load") || wu_streq(type, "scroll") || wu_streq(type, "input") || wu_streq(type, "change");
    jobj *init = js_obj_new(rt, rt->p_object); int vw, vh, sx, sy; view_info(rt, &vw, &vh, &sx, &sy);
    js_set_c(rt, init, "bubbles", jbool(!nobub)); js_set_c(rt, init, "cancelable", jbool(!nocancel));
    { int nocomp = wu_streq(type, "load") || wu_streq(type, "scroll") || wu_streq(type, "error") || wu_streq(type, "change") || wu_streq(type, "mouseenter") || wu_streq(type, "mouseleave");
      js_set_c(rt, init, "composed", jbool(!nocomp)); }   /* SOMA_188: eventos de usuario cruzan el shadow DOM, como en los navegadores */
    js_set_c(rt, init, "clientX", jint(x)); js_set_c(rt, init, "clientY", jint(y)); js_set_c(rt, init, "x", jint(x)); js_set_c(rt, init, "y", jint(y));
    js_set_c(rt, init, "pageX", jint(x + sx)); js_set_c(rt, init, "pageY", jint(y + sy)); js_set_c(rt, init, "screenX", jint(x)); js_set_c(rt, init, "screenY", jint(y));
    js_set_c(rt, init, "shiftKey", jbool(mods & 1)); js_set_c(rt, init, "ctrlKey", jbool(mods & 2)); js_set_c(rt, init, "altKey", jbool(mods & 4)); js_set_c(rt, init, "metaKey", jbool(mods & 8));
    if (cls[0] == 'K') {
        js_set_c(rt, init, "keyCode", jint(key)); js_set_c(rt, init, "which", jint(key)); js_set_c(rt, init, "key", S(rt, keystr ? keystr : ""));
        { char cb[24]; key_code_name(keystr, cb, sizeof cb); js_set_c(rt, init, "code", S(rt, cb)); }   /* SOMA_187A */
    } else if (cls[0] == 'T' || cls[0] == 'A') {   /* SOMA_188: TransitionEvent/AnimationEvent: nombre en keystr, ms en key */
        const char *sp = keystr ? wu_find(keystr, "\n") : 0;       /* SOMA_964: "nombre\n::before" */
        js_set_c(rt, init, cls[0] == 'T' ? "propertyName" : "animationName", Sn(rt, keystr ? keystr : "", keystr ? (sp ? (uint32_t)(sp - keystr) : wu_strlen(keystr)) : 0)); js_set_c(rt, init, "pseudoElement", S(rt, sp ? sp + 1 : ""));
        js_set_c(rt, init, "elapsedTime", jnum(f64_div(f64_from_i64(key), f64_from_i64(1000))));
    } else if (cls[0] == 'I') {   /* SOMA_187A: InputEvent con data e inputType */
        if (keystr) js_set_c(rt, init, "data", S(rt, keystr));
        js_set_c(rt, init, "inputType", S(rt, !keystr ? "deleteContentBackward" : (keystr[0] == '\n' || keystr[0] == '\r') ? "insertLineBreak" : "insertText"));
    } else if (cls[0] == 'M' || cls[0] == 'P' || cls[0] == 'W') {
        js_set_c(rt, init, "button", jint(hay_rat ? key : wu_streq(type, "contextmenu") ? 2 : 0)); js_set_c(rt, init, "buttons", jint(hay_rat ? rt->rat.bot : wu_streq(type, "mousedown") ? 1 : 0));
        js_set_c(rt, init, "detail", jint(hay_rat ? rt->rat.det : wu_streq(type, "dblclick") ? 2 : 1));
        if (hay_rat) {                                               /* SOMA_970_RATON */
            js_set_c(rt, init, "relatedTarget", rt->rat.rel ? W(rt, rt->rat.rel) : jnull()); js_set_c(rt, init, "movementX", jint(rt->rat.mvx)); js_set_c(rt, init, "movementY", jint(rt->rat.mvy));
            js_set_c(rt, init, "deltaX", jint(rt->rat.dx)); js_set_c(rt, init, "deltaY", jint(rt->rat.dy)); if (rt->rat.bot) js_set_c(rt, init, "pressure", jnum(0x3FE0000000000000ULL));
        }
    }
    if (cls[0] == 'S' && cls[1] == 'u') js_set_c(rt, init, "submitter", rt->envia ? W(rt, rt->envia) : jnull());   /* SOMA_972 */
    jv ctor = js_get_c(rt, jobjv(rt->global), cls);
    jv targs[2] = { S(rt, type), jobjv(init) };
    jv ev = js_construct(rt, ctor, targs, 2, 0);
    js_set_c(rt, ev.u.o, "isTrusted", jbool(1));
    jv tv = target ? W(rt, target) : jobjv(rt->global);
    jv disp = js_get_c(rt, tv, "dispatchEvent");
    js_call(rt, disp, tv, &ev, 1);
    return js_truthy(js_get_c(rt, ev, "defaultPrevented"));
}
static void fire_simple(struct jrt *rt, jv target, const char *type, int bubbles)
{
    jobj *init = js_obj_new(rt, rt->p_object); js_set_c(rt, init, "bubbles", jbool(bubbles));
    jv a[2] = { S(rt, type), jobjv(init) }; jv ev = js_construct(rt, js_get_c(rt, jobjv(rt->global), "Event"), a, 2, 0);
    js_call(rt, js_get_c(rt, target, "dispatchEvent"), target, &ev, 1);
}
void js_dom_fire_load(struct jrt *rt, int que)                              /* SOMA_1001: que: 1 DOMContentLoaded, 2 load */
{
    jv doc = jobjv(DOC(rt)->root->js), win = jobjv(rt->global); jv a = S(rt, "interactive");
    jv cur = js_get(rt, doc, Kc(rt, "\377\376rs"));   /* SOMA_347: si ya es "interactive" (scripts diferidos), no se repite */
    if ((que & 1) && !(IS_STR(cur) && cur.u.s->len == 11 && !memcmp(cur.u.s->d, "interactive", 11))) { g_setready(rt, jundef(), &a, 1, 0); fire_simple(rt, doc, "readystatechange", 0); }
    if (que & 1) fire_simple(rt, doc, "DOMContentLoaded", 1);
    if (!(que & 2)) return;
    a = S(rt, "complete"); g_setready(rt, jundef(), &a, 1, 0); fire_simple(rt, doc, "readystatechange", 0);
    fire_simple(rt, win, "load", 0);
}

/* SOMA_347_NAVEGADOR_DEFER: fin del analisis del documento: readyState "interactive" y su readystatechange */
void js_dom_set_ready(struct jrt *rt, const char *st)
{
    if (!rt->dom || !DOC(rt)->root || !DOC(rt)->root->js) return;
    jv a = S(rt, st); g_setready(rt, jundef(), &a, 1, 0); fire_simple(rt, jobjv(DOC(rt)->root->js), "readystatechange", 0);
}
void js_dom_set_script(struct jrt *rt, struct wnode *n) { if (rt->dom) DOM(rt)->cur_script = n; }
/* SOMA_1098_ENCAJE: <script charset="ISO-8859-1"> en una pagina UTF-8 (las estaciones de renfe.com). Da el texto en UTF-8 (se suelta con kfree), o 0 si no hace falta */
char *js_dom_script_utf8(struct jrt *rt, const char *s, uint32_t n, uint32_t *k)
{
    const struct wnode *sc = rt->dom ? DOM(rt)->cur_script : 0; const char *c = sc ? wd_attr(sc, "charset") : 0;
    if (!c || !(wu_startsi(c, "iso-8859") || wu_startsi(c, "latin") || wu_startsi(c, "windows-125") || wu_startsi(c, "cp125")) || n > (64u << 20)) return 0;
    uint32_t i = 0; while (i < n) {                                        /* ya es UTF-8 valido: nada que hacer */
        uint8_t b = (uint8_t)s[i++]; if (b < 0x80) continue; int m = b >= 0xC2 && b < 0xE0 ? 1 : b >= 0xE0 && b < 0xF0 ? 2 : b >= 0xF0 && b < 0xF5 ? 3 : 0;
        if (!m || i + (uint32_t)m > n) break;
        int mal = 0; while (m--) mal |= ((uint8_t)s[i++] & 0xC0) != 0x80;
        if (mal) { i = 0; break; }
        if (i >= n) return 0;
    }
    if (i >= n && n && (uint8_t)s[n - 1] < 0x80) return 0;
    char *o = (char *)kmalloc(n * 2 + 2); if (!o) return 0;
    *k = wd_latin1_to_utf8((const uint8_t *)s, n, o, n * 2 + 1); o[*k] = 0; return o;
}
/* SOMA_1330: location y document.URL dan la direccion como la escribiria Chrome: en la consulta, el apostrofo, las comillas, < y > van con % */
void js_dom_set_url(struct jrt *rt, const char *url)
{
    if (!rt->dom) return;
    char *o = DOM(rt)->url; const uint32_t max = sizeof DOM(rt)->url; uint32_t n = 0; int q = 0; const int web = wu_startsi(url, "http") || wu_startsi(url, "file:");
    for (; *url && n + 4 < max; url++) {
        const char c = *url; if (c == '#') q = 2; else if (c == '?' && !q) q = 1;
        if (web && q == 1 && (c == '\'' || c == '"' || c == '<' || c == '>')) { o[n++] = '%'; o[n++] = c == '\'' || c == '"' ? '2' : '3'; o[n++] = c == '\'' ? '7' : c == '"' ? '2' : c == '<' ? 'C' : 'E'; } else o[n++] = c;
    }
    o[n] = 0;
}
