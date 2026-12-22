/* SOMA_969_EDITAR: lo que web_js_edita.js necesita de aqui dentro: trozos vivos del documento (Range), la seleccion de la pagina, el texto de
 * los nodos por posiciones y las medidas de la maquetacion. Se incluye en web_js_dom.c. */
enum { SG_NUEVO, SG_LEE, SG_PON, SG_CMP, SG_TXT, SG_SEL, SG_SELPON, SG_MIDE, SG_PUNTO, SG_HIJO, SG_COPIA, SG_CAPTURA };
static struct wrango *rango_de(struct jrt *rt, jv v)
{
    if (v.t != JT_OBJ || v.u.o->cls != JC_HOST || v.u.o->u.host.kind != HK_RANGO) js_throw_err(rt, E_TYPE, "Illegal invocation");
    return (struct wrango *)v.u.o->u.host.p;
}
static int rango_vivo(void *ud, void *r) { int e = js_gc_suya((struct jrt *)ud, r); return e != 1; }
static int rango_ajeno(void *ud, void *r) { return js_gc_suya((struct jrt *)ud, r) == 0; }
void js_dom_rangos_fuera(struct jrt *rt) { wd_rangos_poda(rango_ajeno, rt); }   /* SOMA_972: al cerrar la pagina; antes quedaban apuntando a memoria devuelta */
static void rangos_poda(struct jrt *rt) { wd_rangos_poda(rango_vivo, rt); }
static uint32_t entero(struct jrt *rt, jv v) { f64 d = js_tonum(rt, v); return f64_is_nan(d) || (d >> 63) ? 0 : f64_to_u32(d); }
static jv g_sel(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    const struct wjs_host *h = HOST(rt); struct wdoc *d = DOC(rt);
    switch (magic) {
    case SG_NUEVO: {                                                    /* (prototipo, nodo) */
        struct wrango *r = (struct wrango *)js_alloc_atomic(rt, (uint32_t)sizeof *r); r->n[0] = r->n[1] = tonode(rt, ARG(1)); r->d = d;
        jv o = hostobj(rt, ARG(0).t == JT_OBJ ? args[0].u.o : rt->p_object, HK_RANGO, r, 0); if (!wd_rango_mete(r)) js_throw_err(rt, E_RANGE, "memoria agotada");
        return o;
    }
    case SG_LEE: { struct wrango *r = rango_de(rt, ARG(0)); int i = f64_to_i32(js_tonum(rt, ARG(1))) & 3; return (i & 1) ? jint(r->o[i >> 1]) : W(rt, r->n[i >> 1]); }
    case SG_PON: { struct wrango *r = rango_de(rt, ARG(0)); int i = js_truthy(ARG(1)); r->n[i] = tonode(rt, ARG(2)); r->o[i] = entero(rt, ARG(3)); return jundef(); }
    case SG_HIJO: {                                                     /* (nodo, i): el hijo i o null; -1: cuantos hijos; -2: su sitio entre los hermanos */
        struct wnode *n = tonode(rt, ARG(0)); int i = f64_to_i32(js_tonum(rt, ARG(1))); if (i == -2) return jint(wd_indice(n));
        if (i < 0) return n->type == WN_TEXT || n->type == WN_COMMENT ? jint(js_u16len_n(n->name ? n->name : "", n->tlen)) : jint(n->last ? wd_indice(n->last) + 1 : 0);
        struct wnode *c = n->first; while (c && i-- > 0) c = c->next;
        return W(rt, c);
    }
    case SG_COPIA: { jstr *s = js_tostr(rt, ARG(0)); return jbool(h && h->copia && h->copia(h->ud, s->d, s->len)); }
    case SG_CAPTURA: if (h && h->captura) h->captura(h->ud, node_or_null(ARG(0))); return jundef();   /* SOMA_970 */
    case SG_CMP: return jint(wd_cmp_pos(tonode(rt, ARG(0)), entero(rt, ARG(1)), tonode(rt, ARG(2)), entero(rt, ARG(3))));
    case SG_TXT: {                                                      /* (nodo, op, desde, cuantos, texto): 0 replaceData, 1 splitText, 2 substringData */
        struct wnode *n = tonode(rt, ARG(0)); if (n->type != WN_TEXT && n->type != WN_COMMENT) js_throw_err(rt, E_TYPE, "Illegal invocation");
        jstr *s = js_tostr(rt, text_of(rt, n)); uint32_t len = js_u16len(s), a = entero(rt, ARG(2)), c = entero(rt, ARG(3)); int op = f64_to_i32(js_tonum(rt, ARG(1)));
        if (a > len) return jnull();
        if (c > len - a || op == 1) c = len - a;
        if (op == 2) return jstrv(js_u16_slice(rt, s, a, a + c));
        const char *old = n->name;
        if (op == 1) {
            jstr *r = js_u16_slice(rt, s, a, len); struct wnode *m = wd_new_text(d, dupn(rt, r->d, r->len), r->len); if (!m) js_throw_err(rt, E_RANGE, "memoria agotada");
            if (n->parent) { wd_insert_before(n->parent, m, n->next); }
            wd_texto_parte(n, a, m); set_text(rt, n, js_u16_slice(rt, s, 0, a)); mo148_emit(rt, n, "characterData", 0, old); return W(rt, m);
        }
        jstr *x = js_tostr(rt, ARG(4)); wd_texto_cambia(n, a, c, js_u16len(x));
        set_text(rt, n, js_str_concat(rt, js_str_concat(rt, js_u16_slice(rt, s, 0, a), x), js_u16_slice(rt, s, a + c, len)));
        mo148_emit(rt, n, "characterData", 0, old); return jundef();
    }
    case SG_SEL: {                                                      /* -> [ancla, n, foco, n] o null */
        if (!d->rsel_hay) return jnull();
        int k = d->rsel_atras ? 1 : 0; jv v[4] = { W(rt, d->rsel.n[k]), jint(d->rsel.o[k]), W(rt, d->rsel.n[!k]), jint(d->rsel.o[!k]) }; return jobjv(js_array_from(rt, v, 4));
    }
    case SG_SELPON: {                                                   /* (ancla, n, foco, n) o () */
        if (argc < 4) { d->rsel_hay = 0; if (h && h->sel) h->sel(h->ud, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0); return jundef(); }
        struct wnode *a = tonode(rt, args[0]), *b = tonode(rt, args[2]); uint32_t ao = entero(rt, args[1]), bo = entero(rt, args[3]); int at = wd_cmp_pos(a, ao, b, bo) == 1;
        d->rsel.n[at] = a; d->rsel.o[at] = ao; d->rsel.n[!at] = b; d->rsel.o[!at] = bo; d->rsel_hay = 1; d->rsel_atras = (uint8_t)at; wd_rsel_viva(d);
        if (h && h->sel) h->sel(h->ud, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
        return jundef();
    }
    case SG_MIDE: {                                                     /* (nodo, n, nodo, n) -> [x, y, w, h, ...] en la ventana; con 2 argumentos, el cursor */
        if (!h || !h->sel) return jobjv(js_arr_new(rt, 0));
        int max = argc > 2 ? 400 : 1, *o = (int *)kmalloc((size_t)max * 16); if (!o) return jobjv(js_arr_new(rt, 0));
        struct wnode *a = tonode(rt, ARG(0)), *b = argc > 2 ? tonode(rt, args[2]) : 0; uint32_t ao = entero(rt, ARG(1)), bo = argc > 2 ? entero(rt, ARG(3)) : 0;
        int n = h->sel(h->ud, argc > 2 ? 1 : 2, a, ao, b, bo, 0, 0, o, max, 0); jobj *r = js_arr_new(rt, (uint32_t)n * 4 + 1);
        for (int i = 0; i < n * 4; i++) js_arr_push(rt, r, jint(o[i]));
        kfree(o); return jobjv(r);
    }
    case SG_PUNTO: {                                                    /* (x, y, dentro) -> [nodo, n] o null */
        if (!h || !h->sel) return jnull();
        int off = 0; struct wnode *q = 0; (void)h->sel(h->ud, 3, node_or_null(ARG(2)), 0, 0, 0, f64_to_i32(js_tonum(rt, ARG(0))), f64_to_i32(js_tonum(rt, ARG(1))), &off, 1, &q); if (!q) return jnull();
        jv v[2] = { W(rt, q), jint(off) }; return jobjv(js_array_from(rt, v, 2));
    }
    }
    return jundef();
}
/* avisos de la pagina: que 0: el raton cambio la seleccion; 1: tecla o texto en algo editable (1 = atendida); 2: copiar (*out: el texto, con kmalloc) */
int js_dom_edita(struct jrt *rt, int que, struct wnode *n, int key, const char *txt, int mods, char **out)
{
    jv f = js_get(rt, jobjv(rt->global), Kc(rt, "\377\376edita")); if (!js_is_callable(f)) return 0;
    jv v[5] = { jint(que), n ? W(rt, n) : jnull(), jint(key), txt ? S(rt, txt) : S(rt, ""), jint(mods) }; jv r = js_call(rt, f, jundef(), v, 5);
    if (out && r.t == JT_STR) { *out = (char *)kmalloc(r.u.s->len + 1); if (*out) { memcpy(*out, r.u.s->d, r.u.s->len); (*out)[r.u.s->len] = 0; return 1; } return 0; }
    return js_truthy(r);
}
