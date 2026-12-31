/* SOMA_1314_INSTRUCCIONES: ejecuta lo que traduce web_js_bc_comp.inc. Se incluye en web_js_run.c.
 *
 * rt->rp es la pila de valores (los registros de todas las llamadas en marcha) y rt->frs la de marcos. Llamar de una funcion traducida a otra no gasta pila de C: se pone un marco y
 * el bucle sigue. Los argumentos no se copian: quien llama los deja donde la otra espera sus parametros. Las funciones de C que llaman a JavaScript (map, los eventos...) vuelven a
 * entrar por bc_entra.
 *
 * Un fallo (js_throw) salta al ultimo setjmp. Solo hay uno por entrada, y solo si alguna funcion de las que se han llamado tiene un try o un for-of (bc_armado): alli se mira, marco a
 * marco, si la instruccion que fallo estaba dentro de un try, y se sigue por donde diga. */
#if defined(WEB_HOST_TEST)
#define X(n) #n,
#define Y(n) #n "_RR", #n "_RK",
#define Z(n) "JT_" #n "_RR", "JT_" #n "_RK", "JF_" #n "_RR", "JF_" #n "_RK",
static const char *const BC_NOMBRES[] = { BC_OPS(X) BC_BIN(Y) BC_CMP(Z) };
#undef X
#undef Y
#undef Z
#endif
#define BC_REGS (web_big_mem() ? 262144u : 8192u)
#define BC_MARCOS (web_big_mem() ? 10100u : 420u)
struct bcf {
    const struct bci *pc; jv *r, *cima; struct scope *sc; struct bcfn *f; jobj *fo, *nt, *ao; jv *argv; char *tope; jv thisv; int argc, d; uint16_t dst; uint8_t entra;
};
struct bcts { char *stop; struct scope *sc; };                        /* lo que guarda TRYSC en un registro */
struct bcit { jv it, nx; void *p; jobj *o; const struct jforma *fo; uint32_t i, np; uint8_t tipo, asinc; };        /* un for-of o un for-in, en 5 registros */
_Static_assert(sizeof(struct bcts) <= sizeof(jv) && sizeof(struct bcit) <= 5 * sizeof(jv), "registros");

static int bc_modo = -1;                                               /* SOMA_1326: lo que se haya pedido con 'navegador js' */
static int bc_si(void)                                                 /* soma.jsinstr=off: todo por el arbol. En el banco, BANCO_JS=arbol */
{
    static int v = -1; if (bc_modo >= 0) return bc_modo; if (v >= 0) return v;
#if defined(WEB_HOST_TEST)
    extern char *getenv(const char *); const char *e = getenv("BANCO_JS"); v = !(e && e[0] == 'a') && !web_feat_off("jsinstr");
#else
    v = !web_feat_off("jsinstr");
#endif
    return v;
}
int js_modo(int m) { if (m == 1 || m == 2) bc_modo = m - 1; return bc_si(); }
static int bc_prepara(struct jrt *rt)
{
    if (rt->rp) return 1;
    if (!bc_si()) return 0;
    rt->rp = (jv *)kmalloc((size_t)BC_REGS * sizeof(jv)); rt->frs = (struct bcf *)kmalloc((size_t)BC_MARCOS * sizeof(struct bcf));
    if (!rt->rp || !rt->frs) { if (rt->rp) kfree(rt->rp); if (rt->frs) kfree(rt->frs); rt->rp = 0; rt->frs = 0; return 0; }
    memset(rt->frs, 0, sizeof(struct bcf)); rt->rp_fin = rt->rp + BC_REGS; rt->fr = rt->frs; return 1;
}
void js_bc_suelta(struct jrt *rt) { if (rt->rp) { kfree(rt->rp); kfree(rt->frs); } rt->rp = 0; rt->frs = rt->fr = 0; }
static inline jv *bc_cima(struct jrt *rt) { struct bcf *f = rt->fr; return !f->f ? rt->rp : f->cima ? f->cima : f->r + f->f->nregs; }      /* cima: el cuerpo de una corrutina tiene sus registros aparte; lo que llama, en la pila de todos */
void js_bc_raices(struct jrt *rt, void (*f)(struct jrt *, const char *, const char *)) { if (!rt->rp) return; f(rt, (const char *)rt->rp, (const char *)bc_cima(rt)); f(rt, (const char *)rt->frs, (const char *)(rt->fr + 1)); }
static int bc_linea(const struct bcfn *f, const struct bci *pc)
{
    uint32_t p = (uint32_t)(pc - f->code); if (p) p--;
    uint32_t a = 0, b = f->nlin; while (a < b) { uint32_t m = (a + b) / 2; if (f->lin[m].pc <= p) a = m + 1; else b = m; }
    return a ? f->lin[a - 1].line : 0;
}
/* las llamadas en marcha no van apuntando por que linea iban: se saca de aqui cuando alguien lo pregunta (una traza) */
void js_bc_lineas(struct jrt *rt)
{
    if (!rt->rp) return;
    for (struct bcf *f = rt->fr; f->f && (!rt->ses || f > rt->ses_fr || (f == rt->ses_fr && rt->ses_cu)); f--) { int l = bc_linea(f->f, f->pc); if (f->d + 1 == rt->depth) rt->cur_line = l; else if (f->d + 1 < JS_TRAZA && f->d + 1 >= 0) rt->fline[f->d + 1] = l; }
}
static __attribute__((noinline, noreturn)) void bc_no_fun(struct jrt *rt, jv f, const char *que)
{
    (void)f; struct bcf *fr = rt->fr; uint32_t pc = (uint32_t)(fr->pc - fr->f->code) - 1; const struct bcnom *n = 0; char t[180];
    for (uint32_t i = 0; i < fr->f->nnom; i++) if (fr->f->nom[i].pc == pc) n = &fr->f->nom[i];
    js_throw_err(rt, E_TYPE, que, js_texto_de(rt, n ? n->p : 0, n ? n->n : 0, t, sizeof t)); __builtin_unreachable();
}
static __attribute__((noinline)) void bc_ambito(struct jrt *rt, struct bcf *n)
{
    const struct bcfn *f = n->f; const struct bcblq *b = f->fsc; uint32_t nv = b ? b->n : 0; struct scope *s = scope_nuevo(rt, n->fo->u.fn.env, (int)nv + (f->guarda ? 1 : 0), f->sc_pila, !f->arrow);
    if (f->arrow) { s->arrow = 1; s->is_fn = 0; } else { s->is_fn = 1; s->this_v = f->deriv && n->nt ? jundef() : n->thisv; s->callee = n->fo; s->argv = n->argv; s->argc = n->argc; s->newtarget = n->nt; s->home = FN_CASA(n->fo); }
    if (nv) { memcpy(s->vars, b->v, nv * sizeof(struct jvar)); s->n = nv; if (nv > 24) scope_index(rt, s); }
    n->sc = s;
}
static __attribute__((noinline, noreturn)) void bc_hondo(struct jrt *rt) { js_throw_err(rt, E_RANGE, "Maximum call stack size exceeded"); __builtin_unreachable(); }
SIEMPRE struct bcf *bc_mete(struct jrt *rt, jobj *fo, struct bcfn *f, jv thisv, jv *av, int argc, jobj *nt, int dst, int entra)
{
    struct bcf *n = rt->fr + 1; jv *r = av; const int np = f->nprm;
    if (__builtin_expect((entra < 2 && av + argc + f->nregs + 8 >= rt->rp_fin) || n >= rt->frs + BC_MARCOS - 1 || rt->depth > 10000, 0)) bc_hondo(rt);
    if (__builtin_expect(f->guarda, 0)) { r = av + argc; for (int i = 0; i < np; i++) r[i] = i < argc ? av[i] : jundef(); } else for (int i = argc; i < np; i++) r[i] = jundef();
    { jv *q = r + np; for (int i = f->nvar; i > 0; i--) *q++ = jundef(); }
    f->fi->uso = rt->epoca; const int d = rt->depth++; if (d < JS_TRAZA) { rt->fstk[d] = f->fi->name; rt->fsrc[d] = f->fi->casa ? 0 : f->fi->src; rt->fline[d] = rt->cur_line; }
    if (f->usa_this | f->con_sc) { if (__builtin_expect(thisv.t != JT_OBJ && !f->strict && !f->arrow, 0)) thisv = this_suelto(rt, thisv, f->fi); if (f->usa_this) r[f->rthis] = thisv; }
    n->pc = f->code; n->cima = 0; n->r = r; n->f = f; n->fo = fo; n->nt = nt; n->ao = 0; n->argv = av; n->argc = argc; n->d = d; n->tope = rt->stop; n->thisv = thisv; n->dst = (uint16_t)dst; n->entra = (uint8_t)entra; n->sc = fo->u.fn.env;
    rt->fr = n; if (f->con_sc) bc_ambito(rt, n);
    BC_CUENTA(g_bc_llamadas); return n;
}

/* ---- lo que no cabe en el bucle */
static __attribute__((noinline)) jv *bc_aparte(struct jrt *rt, struct bcf *fr, const jv *a, int n) { if (fr->cima + n + 8 >= rt->rp_fin) bc_hondo(rt); memcpy(fr->cima, a, (size_t)n * sizeof *a); return fr->cima; }
/* una corrutina que se para: el marco de su cuerpo se guarda, y vuelve a la pila de marcos, donde toque, al reanudarla */
void *js_bc_saca(struct jrt *rt) { if (!rt->ses_cu) return 0; struct bcf *m = (struct bcf *)js_alloc(rt, (uint32_t)sizeof *m); *m = *rt->ses_fr; return m; }
void js_bc_vuelve(struct jrt *rt, void *m)
{
    struct bcf *n = rt->fr + 1; if (n >= rt->frs + BC_MARCOS - 1) { rt->ses = rt->ses_n = 0; bc_hondo(rt); }
    jv *cima = bc_cima(rt); *n = *(struct bcf *)m; n->cima = cima; rt->fr = rt->ses_fr = n; rt->ses_cu = 1;
}
static __attribute__((noinline)) jv bc_cat(struct jrt *rt, jstr *a, jstr *b)      /* s += x desde 128 letras: sobre el mismo bufer, como las largas (968) */
{
    uint32_t n = a->len + b->len; if (n >= 128 && n < (32u << 20) && a->len > b->len && b->len && (uint8_t)b->d[0] != 0xED) return jstrv(cad_alarga(rt, a, b, n));
    return jstrv(js_str_concat(rt, a, b));
}
static __attribute__((noinline)) jv bc_bin(struct jrt *rt, int op, jv a, jv b)
{
    if (op == B_ADD && a.t == JT_STR && !ES_SIM(a.u.s)) { if (b.t == JT_STR && !ES_SIM(b.u.s)) return bc_cat(rt, a.u.s, b.u.s); if (b.t == JT_NUM) return bc_cat(rt, a.u.s, js_num_to_str(rt, b.u.n)); }
    return bin_op(rt, op, a, b);
}
static __attribute__((noinline)) int bc_cmpj(struct jrt *rt, int op, jv a, jv b) { return bin_op(rt, op, a, b).u.b; }
static __attribute__((noinline)) jv bc_tipo(struct jrt *rt, jv v)
{
    switch (v.t) {
    case JT_UNDEF: return jstrv(rt->s_undefined); case JT_NULL: return jstrv(rt->s_object); case JT_BOOL: return jstrv(rt->s_boolean); case JT_NUM: return jstrv(rt->s_number);
    case JT_STR: if (!ES_SIM(v.u.s)) return jstrv(rt->s_string); break;
    default: if (v.u.o->cls == JC_FUNC || v.u.o->cls == JC_NATIVE) return jstrv(rt->s_function); if (v.u.o->cls == JC_OBJECT || v.u.o->cls == JC_ARRAY) return jstrv(rt->s_object); break;
    }
    return jstrv(js_intern_c(rt, js_typeof(rt, v)));
}
static __attribute__((noinline)) jv bc_sube(struct jrt *rt, jv v, int d) { if (js_is_big(v)) return js_big_inc(rt, v, d); f64 x = js_tonum(rt, v); return jnum(d > 0 ? f64_add(x, F64_ONE) : f64_sub(x, F64_ONE)); }
static jv this_de(struct jrt *rt, struct scope *sc)
{
    struct scope *f = fn_scope(sc); if (!f) return jobjv(rt->global);
    if (f->this_v.t == JT_UNDEF && f->callee && (f->callee->u.fn.node ? (f->callee->u.fn.node->fl & NF_DERIVED) : FN_CLASE(f->callee) && (FN_CLASE(f->callee)->fl & NF_DERIVED)) && f->newtarget) js_throw_err(rt, E_REFERENCE, "Debe llamar a super() antes de usar 'this'");
    return f->this_v;
}
static __attribute__((noinline)) jv bc_ldsc(struct jrt *rt, struct jvar *v)
{
    if (v->v.t == JT_ENLACE) return enlace_lee(rt, (struct jenl *)v->v.u.o, v->name);
    if (VACIA(v)) js_throw_err(rt, E_REFERENCE, "No se puede acceder a '%s' antes de su inicializacion", v->name->d);
    if (v->v.t == JT_STR) v->v.u.s->solo = 0;
    v->solo = 0; return v->v;
}
static __attribute__((noinline)) void bc_stsc(struct jrt *rt, struct jvar *v, jv x)
{
    if (v->v.t != JT_ENLACE && VACIA(v)) js_throw_err(rt, E_REFERENCE, "No se puede acceder a '%s' antes de su inicializacion", v->name->d);
    if (v->kind == 2) js_throw_err(rt, E_TYPE, "Asignacion a una variable constante '%s'", v->name->d);
    v->v = x;
}
/* una variable de fuera de la funcion: donde esta (y se apunta), o 0 si es global */
static __attribute__((noinline)) struct jvar *bc_fuera_busca(struct jrt *rt, struct bcvar *e, struct scope *env)
{
    int h = 1; for (struct scope *s = env; s; s = s->parent, h++) { struct jvar *v = scope_find(s, e->name); if (v) { e->h = h; e->i = (uint32_t)(v - s->vars); return v; } }
    e->h = 0; return 0;
}
SIEMPRE struct jvar *bc_fuera(struct jrt *rt, struct bcvar *e, struct scope *env)
{
    if (__builtin_expect(e->h > 0, 1)) { struct scope *s = env; for (int h = e->h; --h && s; ) s = s->parent; if (__builtin_expect(s && e->i < s->n && s->vars[e->i].name == e->name, 1)) return &s->vars[e->i]; }
    return bc_fuera_busca(rt, e, env);
}
static __attribute__((noinline)) jv bc_ldfv(struct jrt *rt, struct bcvar *e, struct scope *env, int tipo, int casa)
{
    struct jvar *v = bc_fuera(rt, e, env); if (v) return bc_ldsc(rt, v);
    jv x = ident_global(rt, e->name, tipo);
    if (!casa) { int i = js_pos(rt->global, e->name); if (i >= 0 && !(js_fl(rt->global, i) & JP_ACC)) { e->h = -1; e->i = (uint32_t)i; e->gn = rt->gscope->n; } }
    return x;
}
static __attribute__((noinline)) void bc_stfv(struct jrt *rt, struct bcvar *e, struct scope *env, jv x)
{
    if (e->h < 0) e->h = 0;
    struct jvar *v = bc_fuera(rt, e, env); if (v && v->kind != 2 && !VACIA(v)) { v->v = x; return; }
    assign_ident(rt, e->name, x, env);
}
static __attribute__((noinline)) void bc_odef(struct jrt *rt, jobj *o, jv *v, struct jn *p, struct scope *sc)
{
    if (p->t == N_SPREAD) { obj_mete_todo(rt, o, v[0]); return; }
    jstr *key = (p->fl & NF_COMPUTED) ? js_tokey(rt, v[1]) : p->a->str; key = js_intern(rt, key);
    if (p->fl & (NF_GETTER | NF_SETTER)) { jv f = make_closure(rt, p->b, sc, o); js_def_acc(rt, o, key, (p->fl & NF_GETTER) ? f : jundef(), (p->fl & NF_SETTER) ? f : jundef(), JP_ENUM); }
    else if (p->fl & NF_METHOD) js_def(rt, o, key, make_closure(rt, p->b, sc, o), JP_ENUM);
    else if (key == rt->s_proto && !(p->fl & (NF_SHORT | NF_COMPUTED))) { if (v[0].t == JT_OBJ) o->proto = v[0].u.o; else if (v[0].t == JT_NULL) o->proto = 0; }
    else js_def(rt, o, key, v[0], JP_ENUM);
}
static __attribute__((noinline)) jv bc_objl(struct jrt *rt, struct bclit *l, jv *v)
{
    jobj *o = js_obj_new(rt, rt->p_object); const uint32_t n = l->n;
    if (l->fo) { jv *p = (jv *)js_alloc(rt, n * (uint32_t)sizeof *p); memcpy(p, v, n * sizeof *p); o->pv = p; o->cap = n; o->fo = l->fo; o->np = n; }
    else { for (uint32_t i = 0; i < n; i++) js_def(rt, o, l->p[i].k, v[i], JP_ENUM); if (o->np == n && !o->fo->propia && o->fo->n == n) l->fo = o->fo; }
    if (l->met) for (uint32_t i = 0; i < n; i++) if (l->p[i].met) js_fn_x(rt, v[i].u.o, o, 0);
    return jobjv(o);
}
static __attribute__((noinline)) void bc_tostr(struct jrt *rt, jv *v, int clave)
{
    if (clave) { if (v->t == JT_OBJ) *v = js_toprim(rt, *v, 1); if (v->t != JT_STR && v->t != JT_NUM) *v = jstrv(js_tokey(rt, *v)); return; }
    if (v->t == JT_OBJ) *v = js_toprim(rt, *v, 1);
    if (v->t == JT_STR) { if (ES_SIM(v->u.s)) js_throw_err(rt, E_TYPE, "Cannot convert a Symbol value to a string"); return; }
    *v = jstrv(js_tostr(rt, *v));
}
static __attribute__((noinline)) jv bc_catn(struct jrt *rt, jv *v, int n)
{
    if (n == 1) return v[0];
    uint64_t t = 0; int raro = v[0].u.s->len >= CAD_LARGA; for (int i = 0; i < n; i++) { t += v[i].u.s->len; if (i && v[i].u.s->len && (uint8_t)v[i].u.s->d[0] == 0xED) raro = 1; }
    if (raro || t > (32u << 20)) { jstr *r = v[0].u.s; for (int i = 1; i < n; i++) r = js_str_concat(rt, r, v[i].u.s); return jstrv(r); }
    if (!t) return jstrv(rt->s_empty);
    jstr *r = str_alloc(rt, (uint32_t)t); char *d = r->d; for (int i = 0; i < n; i++) { memcpy(d, v[i].u.s->d, v[i].u.s->len); d += v[i].u.s->len; } return jstrv(r);
}
static jobj *bc_args(struct jrt *rt, struct bcf *fr) { if (!fr->ao) fr->ao = args_crea(rt, fr->argv, fr->argc, fr->fo, fr->f->strict); return fr->ao; }
static __attribute__((noinline)) jv bc_argi(struct jrt *rt, struct bcf *fr, jv k) { uint32_t i; if (!fr->ao && indice(k, &i) && i < (uint32_t)fr->argc) { jv v = fr->argv[i]; if (IS_HOLE(v)) v.u.n = 0; return v; } return js_getv(rt, jobjv(bc_args(rt, fr)), k); }
static __attribute__((noinline)) void bc_iter(struct jrt *rt, struct bcit *I, jv v, int en)
{
    memset(I, 0, sizeof *I);
    if (en == 2) {                                                         /* for await: el iterador asincrono si lo hay; si no, el corriente, esperando cada valor */
        jv m = v.t == JT_OBJ ? js_get(rt, v, js_intern_c(rt, "\377\376asyncIterator")) : jundef();
        if (js_is_callable(m)) { jv it = js_call(rt, m, v, 0, 0); I->it = it; I->nx = js_get(rt, it, rt->s_next); I->tipo = 7; return; }
        I->asinc = 1; en = 0;
    }
    if (en) { if (IS_NULLISH(v)) return; jobj *ks = js_arr_new(rt, 8); collect_keys(rt, v, ks, 0); I->tipo = 6; I->it = v; I->o = ks; if (v.t == JT_OBJ) { I->fo = v.u.o->fo; I->np = v.u.o->np; } return; }
    I->it = v;
    if (v.t == JT_STR && !ES_SIM(v.u.s)) { I->tipo = 2; return; }
    if (v.t != JT_OBJ) js_no_iterable(rt, v);
    jobj *o = I->o = v.u.o;
    if (o->cls == JC_ARRAY || o->cls == JC_ARGS) { I->tipo = 1; return; }
    if (o->cls == JC_SET || o->cls == JC_MAP) { I->tipo = 3; I->p = js_map_mira(rt, o); return; }
    if (o->cls == JC_TYPED) { I->tipo = 4; return; }
    jv m = js_get(rt, v, js_intern_c(rt, "\377\376iterator")); if (!js_is_callable(m)) js_throw_err(rt, E_TYPE, "el objeto no es iterable");
    jv it = js_call(rt, m, v, 0, 0); if (it.t != JT_OBJ) js_throw_err(rt, E_TYPE, "el iterador no es un objeto");
    I->nx = js_get(rt, it, rt->s_next); I->it = it; I->tipo = 5;
}
static __attribute__((noinline)) int bc_itnx(struct jrt *rt, struct bcit *I, jv *v)
{
    jobj *o = I->o;
    switch (I->tipo) {
    case 1: LISTA_AL_DIA(rt, o); if (I->i >= o->alen) return 0; *v = o->el[I->i++]; if (IS_HOLE(*v)) v->u.n = 0; return 1;
    case 2: { jstr *s = I->it.u.s; uint32_t a, i = I->i; if (i >= s->len) return 0; wu_utf8_next(s->d + i, &a); if (!a) a = 1; if (i + a > s->len) a = s->len - i; *v = jstrv(js_str_new(rt, s->d + i, a)); I->i = i + a; return 1; }
    case 3: { uint32_t st = o->cls == JC_MAP ? 2 : 1; struct jhueco *c = (struct jhueco *)I->p; uint32_t i = js_map_sitio(rt, o, &c, I->i); I->p = c; if (i >= o->alen / st) { I->i = i; return 0; } I->i = i + 1; jv x = o->el[i * st]; if (st == 2) { jv pr[2] = { x, o->el[i * 2 + 1] }; x = jobjv(js_array_from(rt, pr, 2)); } *v = x; return 1; }
    case 4: if (I->i >= js_ta_length(o)) return 0; *v = js_ta_get(o, I->i++); return 1;
    case 5: {
        JS_STEP(rt); jv r = js_call(rt, I->nx, I->it, 0, 0); if (r.t != JT_OBJ) js_throw_err(rt, E_TYPE, "el resultado del iterador no es un objeto");
        if (js_truthy(js_get(rt, r, rt->s_done))) { I->tipo = 0; return 0; }
        *v = js_get(rt, r, rt->s_value); return 1;
    }
    case 7: {
        JS_STEP(rt); jv r = js_await(rt, js_call(rt, I->nx, I->it, 0, 0)); if (r.t != JT_OBJ) js_throw_err(rt, E_TYPE, "el resultado del iterador no es un objeto");
        if (js_truthy(js_get(rt, r, rt->s_done))) { I->tipo = 0; return 0; }
        *v = js_get(rt, r, rt->s_value); return 1;
    }
    case 6: while (I->i < o->alen) { jv k = o->el[I->i++]; if (I->it.t == JT_OBJ && !forin_queda(rt, I->it.u.o, I->fo, I->np, k.u.s)) continue; *v = k; return 1; } return 0;
    }
    return 0;
}
static __attribute__((noinline)) void bc_itcl(struct jrt *rt, struct bcit *I) { const int t = I->tipo; if (t != 5 && t != 7) return; I->tipo = 0; jv rf = js_get(rt, I->it, js_intern_c(rt, "return")); if (js_is_callable(rf)) { jv r = js_call(rt, rf, I->it, 0, 0); if (t == 7) js_await(rt, r); } }
static __attribute__((noinline)) jv bc_arrp(struct jrt *rt, jv v, uint32_t n)
{
    if (IS_NULLISH(v)) js_throw_err(rt, E_TYPE, "%s no es iterable", v.t == JT_NULL ? "null" : "undefined");
    if (v.t == JT_OBJ && v.u.o->cls == JC_ARRAY) return v;
    struct hasta h = { js_arr_new(rt, 4), n == 65535 ? ~0u : n }; js_iterate(rt, v, hasta_cb, &h); return jobjv(h.a);
}
static __attribute__((noinline)) jv bc_oresto(struct jrt *rt, jv val, jobj *us)
{
    jobj *resto = js_obj_new(rt, rt->p_object), *used = js_obj_new(rt, 0); for (uint32_t i = 0; i < us->alen; i++) js_def(rt, used, js_intern(rt, js_tokey(rt, us->el[i])), jundef(), 0);
    if (val.t == JT_OBJ && (val.u.o->cls == JC_OBJECT || val.u.o->cls == JC_FUNC)) { for (uint32_t i = 0; i < val.u.o->np; i++) { struct jprop pv, *pp = js_ver(val.u.o, (int)i, &pv); if ((pp->flags & JP_ENUM) && js_pos(used, pp->key) < 0) js_def(rt, resto, pp->key, (pp->flags & JP_ACC) ? js_get(rt, val, pp->key) : pp->val, JP_ENUM); } }
    else { jobj *ks = js_own_keys(rt, val, 0); for (uint32_t i = 0; i < ks->alen; i++) { jstr *k = js_intern(rt, js_tokey(rt, ks->el[i])); if (js_pos(used, k) < 0) js_def(rt, resto, k, js_get(rt, val, k), JP_ENUM); } }
    return jobjv(resto);
}
static __attribute__((noinline)) void bc_copia_ambito(struct jrt *rt, struct bcf *fr)      /* cada vuelta de un for con let tiene su propia copia */
{
    struct scope *a = fr->sc, *n = new_scope(rt, a->parent, (int)a->n + 1, 0); for (uint32_t i = 0; i < a->n; i++) { if (a->vars[i].v.t == JT_STR) a->vars[i].v.u.s->solo = 0; n->vars[i] = a->vars[i]; n->vars[i].solo = 0; }
    n->n = a->n; if (n->n > 24) scope_index(rt, n); fr->sc = n; scope_suelta(rt, a);
}
static __attribute__((noinline)) jv bc_len(struct jrt *rt, jv v) { return js_get(rt, v, rt->s_length); }
static __attribute__((noinline)) jv bc_del(struct jrt *rt, jv o, jstr *k) { return o.t == JT_OBJ ? jbool(js_delete(rt, o.u.o, k)) : jbool(1); }
/* el objeto nuevo de new F() (F corriente o clase que no hereda) */
static __attribute__((noinline)) jv bc_nuevo(struct jrt *rt, jobj *f)
{
    int i = js_pos(f, rt->s_prototype); jv pr = i >= 0 && !(js_fl(f, i) & JP_ACC) ? f->pv[i] : js_get(rt, jobjv(f), rt->s_prototype); jv s = jobjv(js_obj_new(rt, pr.t == JT_OBJ ? pr.u.o : rt->p_object)); if (FN_CLASE(f)) init_fields(rt, f, s); return s;
}
static __attribute__((noinline)) jv bc_fin_new(struct jrt *rt, struct bcf *fr)      /* un constructor que no devuelve un objeto */
{
    if (!fr->f->deriv) return fr->thisv;
    struct scope *f = fn_scope(fr->sc); if (!f || f->this_v.t == JT_UNDEF) js_throw_err(rt, E_REFERENCE, "El constructor derivado debe llamar a super()");
    return f->this_v;
}
static void bc_suelta_sc(struct jrt *rt, struct bcf *fr) { struct scope *e = fr->fo->u.fn.env; for (struct scope *s = fr->sc; s && s != e; ) { struct scope *u = s->parent; scope_suelta(rt, s); s = u; } }

/* el return() de un generador se deshace como un fallo que los catch no ven; mientras se hace un finally se guarda con esta marca */
#define BC_CIERRE 0x43494552
static __attribute__((noinline, noreturn)) void bc_relanza(struct jrt *rt, jv x) { if (x.t == JT_UNDEF && x.u.b == BC_CIERRE) { rt->gen_unwind = 1; x = jundef(); } js_throw(rt, x); __builtin_unreachable(); }
#define BC_ARMA 1
#if defined(BC_PARES)
uint64_t g_bc_pares[O_CUANTAS][O_CUANTAS];
void bc_pares_escribe(void)
{
    extern int fprintf(void *, const char *, ...); extern void *stderr; uint64_t t = 0; for (int a = 0; a < O_CUANTAS; a++) for (int b = 0; b < O_CUANTAS; b++) t += g_bc_pares[a][b];
    fprintf(stderr, "instrucciones: %llu\n", (unsigned long long)t);
    for (int a = 0; a < O_CUANTAS; a++) { uint64_t u = 0; for (int b = 0; b < O_CUANTAS; b++) u += g_bc_pares[b][a]; if (u * 400 > t) fprintf(stderr, "UNA %5.2f %s\n", 100.0 * (double)u / (double)t, BC_NOMBRES[a]); }
    for (int a = 0; a < O_CUANTAS; a++) for (int b = 0; b < O_CUANTAS; b++) if (g_bc_pares[a][b] * 300 > t) fprintf(stderr, "PAR %5.2f %s %s\n", 100.0 * (double)g_bc_pares[a][b] / (double)t, BC_NOMBRES[a], BC_NOMBRES[b]);
}
#endif
/* base: el marco por el que se entro. Devuelve BC_ARMA (y no ha hecho nada con esa llamada, que ya esta puesta) si hace falta que alguien recoja los fallos */
static __attribute__((noinline)) int bc_corre(struct jrt *rt, int armado, jv *sal)
{
#define X(n) &&L_##n,
#define Y(n) &&L_##n##_RR, &&L_##n##_RK,
#define Z(n) &&L_JT_##n##_RR, &&L_JT_##n##_RK, &&L_JF_##n##_RR, &&L_JF_##n##_RK,
    static const void *const SALTOS[O_CUANTAS] = { BC_OPS(X) BC_BIN(Y) BC_CMP(Z) };
#undef X
#undef Y
#undef Z
    struct bcf *fr = rt->fr; const struct bci *pc, *i; jv *r; const jv *k; struct bcfn *f; jv res;
#define CARGA() (f = fr->f, pc = fr->pc, r = fr->r, k = f->k)
#define GUARDA() (fr->pc = pc)
#if defined(BC_PARES)                                                   /* cc -DBC_PARES: cuantas veces se hace cada instruccion y cual va detras (BANCO_MIDE=1 lo escribe): de ahi salen las que conviene juntar */
    extern uint64_t g_bc_pares[O_CUANTAS][O_CUANTAS];
#define SIGUE do { const int ant_ = i->op; i = pc++; g_bc_pares[ant_][i->op]++; goto *SALTOS[i->op]; } while (0)
#else
#define SIGUE do { i = pc++; goto *SALTOS[i->op]; } while (0)
#endif
#define OP(n) L_##n:
#define A r[i->a]
#define B r[i->b]
#define C r[i->c]
#define VE(d) do { int32_t D = (d); pc += D; if (D < 0 && __builtin_expect(++rt->steps > rt->step_limit, 0)) { GUARDA(); js_step(rt); } SIGUE; } while (0)
/* la variable de fuera e, si esta donde se la vio la ultima vez; si no, por lo largo */
#define FUERA(v, e) do { \
        if (__builtin_expect((e)->h > 0, 1)) { struct scope *s_ = fr->fo->u.fn.env; for (int h_ = (e)->h; --h_ && s_; ) s_ = s_->parent; if (__builtin_expect(s_ && (e)->i < s_->n && s_->vars[(e)->i].name == (e)->name, 1)) { struct jvar *v_ = &s_->vars[(e)->i]; if (__builtin_expect(v_->v.t - 1u < JT_OBJ && !v_->solo, 1)) { (v) = v_->v; break; } } } \
        else if ((e)->h < 0) { jobj *g_ = rt->global; if (__builtin_expect((e)->gn == rt->gscope->n && (e)->i < g_->np && g_->fo->t->k[(e)->i] == (e)->name && !(g_->fo->t->fl[(e)->i] & JP_ACC), 1)) { (v) = g_->pv[(e)->i]; break; } } \
        GUARDA(); (v) = bc_ldfv(rt, (e), fr->fo->u.fn.env, 0, f->fi->casa); } while (0)
    CARGA(); if (f->nex && !armado) return BC_ARMA;
    i = f->code; SIGUE;
    OP(NOP) SIGUE;
    OP(MOVE) A = B; SIGUE;
    OP(LDK) A = k[(uint32_t)BC_D(i)]; SIGUE;
    OP(LDU) A = jundef(); SIGUE;
    OP(LDNULL) A = jnull(); SIGUE;
    OP(LDT) A = jbool(1); SIGUE;
    OP(LDF) A = jbool(0); SIGUE;
    OP(LDH) A = jhole(); SIGUE;
    OP(VACIO) { jv v = jundef(); v.u.b = VAR_VACIA; for (int q = 0; q < i->b; q++) r[i->a + q] = v; SIGUE; }
    OP(TDZ) if (__builtin_expect(A.t == JT_UNDEF && A.u.b == VAR_VACIA, 0)) { GUARDA(); js_throw_err(rt, E_REFERENCE, "No se puede acceder a '%s' antes de su inicializacion", k[(uint32_t)BC_D(i)].u.s->d); } SIGUE;
    OP(CONSTX) GUARDA(); js_throw_err(rt, E_TYPE, "Asignacion a una variable constante '%s'", k[(uint32_t)BC_D(i)].u.s->d);
    OP(LDSC) { struct scope *s = fr->sc; for (int h = i->b; h; h--) s = s->parent; struct jvar *v = &s->vars[i->c]; if (__builtin_expect(v->v.t - 1u < JT_OBJ && !v->solo, 1)) A = v->v; else { GUARDA(); A = bc_ldsc(rt, v); } SIGUE; }
    OP(STSC) { struct scope *s = fr->sc; for (int h = i->b; h; h--) s = s->parent; struct jvar *v = &s->vars[i->c]; if (__builtin_expect(v->v.t - 1u < JT_OBJ && v->kind != 2, 1)) v->v = A; else { GUARDA(); bc_stsc(rt, v, A); } SIGUE; }
    OP(INISC) { struct scope *s = fr->sc; for (int h = i->b; h; h--) s = s->parent; s->vars[i->c].v = A; SIGUE; }
    OP(LDFV) { struct bcvar *w = &f->vc[(uint32_t)BC_D(i)]; jv v; FUERA(v, w); A = v; SIGUE; }
    OP(LDFVT) GUARDA(); A = bc_ldfv(rt, &f->vc[(uint32_t)BC_D(i)], fr->fo->u.fn.env, 1, f->fi->casa); SIGUE;
    OP(STFV) {
        struct bcvar *e = &f->vc[(uint32_t)BC_D(i)];
        if (__builtin_expect(e->h > 0, 1)) { struct scope *s = fr->fo->u.fn.env; for (int h = e->h; --h && s; ) s = s->parent; if (__builtin_expect(s && e->i < s->n && s->vars[e->i].name == e->name, 1)) { struct jvar *v = &s->vars[e->i]; if (__builtin_expect(v->v.t - 1u < JT_OBJ && v->kind != 2, 1)) { v->v = A; SIGUE; } } }
        GUARDA(); bc_stfv(rt, e, fr->fo->u.fn.env, A); SIGUE;
    }
#ifdef F64_EN_SITIO
#define DOSNUM(x, y) __builtin_expect((x).t == JT_NUM && (y).t == JT_NUM, 1)
#define ARIT(N_, b_, e) OP(N_##_RR) { jv x = B, y = C; if (DOSNUM(x, y)) { const double p = hw_de(x.u.n), q = hw_de(y.u.n); A = jnum(hw_n(e)); SIGUE; } GUARDA(); A = bc_bin(rt, b_, x, y); SIGUE; } \
                      OP(N_##_RK) { jv x = B, y = k[i->c]; if (DOSNUM(x, y)) { const double p = hw_de(x.u.n), q = hw_de(y.u.n); A = jnum(hw_n(e)); SIGUE; } GUARDA(); A = bc_bin(rt, b_, x, y); SIGUE; }
#define COMP(N_, b_, e) OP(N_##_RR) { jv x = B, y = C; if (DOSNUM(x, y)) { const double p = hw_de(x.u.n), q = hw_de(y.u.n); A = jbool(e); SIGUE; } GUARDA(); A = bin_op(rt, b_, x, y); SIGUE; } \
                      OP(N_##_RK) { jv x = B, y = k[i->c]; if (DOSNUM(x, y)) { const double p = hw_de(x.u.n), q = hw_de(y.u.n); A = jbool(e); SIGUE; } GUARDA(); A = bin_op(rt, b_, x, y); SIGUE; }
/* de bits: con los dos dentro de 32 bits (con signo) se hace en el sitio */
#define ENT32(x, o) ({ const double z_ = hw_de(x); o = (int32_t)z_; (double)o == z_; })
#define BITS(N_, b_, e) OP(N_##_RR) { jv x = B, y = C; int32_t p, q; if (DOSNUM(x, y) && ENT32(x.u.n, p) && ENT32(y.u.n, q)) { A = jnum(hw_n((double)(e))); SIGUE; } GUARDA(); A = bin_op(rt, b_, x, y); SIGUE; } \
                      OP(N_##_RK) { jv x = B, y = k[i->c]; int32_t p, q; if (DOSNUM(x, y) && ENT32(x.u.n, p) && ENT32(y.u.n, q)) { A = jnum(hw_n((double)(e))); SIGUE; } GUARDA(); A = bin_op(rt, b_, x, y); SIGUE; }
#define SALTAC(N_, b_, e) \
    OP(JT_##N_##_RR) { jv x = A, y = B; int s; if (DOSNUM(x, y)) { const double p = hw_de(x.u.n), q = hw_de(y.u.n); s = e; } else { GUARDA(); s = bc_cmpj(rt, b_, x, y); } if (s) VE((int16_t)i->c); SIGUE; } \
    OP(JT_##N_##_RK) { jv x = A, y = k[i->b]; int s; if (DOSNUM(x, y)) { const double p = hw_de(x.u.n), q = hw_de(y.u.n); s = e; } else { GUARDA(); s = bc_cmpj(rt, b_, x, y); } if (s) VE((int16_t)i->c); SIGUE; } \
    OP(JF_##N_##_RR) { jv x = A, y = B; int s; if (DOSNUM(x, y)) { const double p = hw_de(x.u.n), q = hw_de(y.u.n); s = e; } else { GUARDA(); s = bc_cmpj(rt, b_, x, y); } if (!s) VE((int16_t)i->c); SIGUE; } \
    OP(JF_##N_##_RK) { jv x = A, y = k[i->b]; int s; if (DOSNUM(x, y)) { const double p = hw_de(x.u.n), q = hw_de(y.u.n); s = e; } else { GUARDA(); s = bc_cmpj(rt, b_, x, y); } if (!s) VE((int16_t)i->c); SIGUE; }
#else
#define ARIT(N_, b_, e) OP(N_##_RR) GUARDA(); A = bc_bin(rt, b_, B, C); SIGUE; OP(N_##_RK) GUARDA(); A = bc_bin(rt, b_, B, k[i->c]); SIGUE;
#define COMP ARIT
#define BITS ARIT
#define SALTAC(N_, b_, e) \
    OP(JT_##N_##_RR) GUARDA(); if (bc_cmpj(rt, b_, A, B)) VE((int16_t)i->c); SIGUE; OP(JT_##N_##_RK) GUARDA(); if (bc_cmpj(rt, b_, A, k[i->b])) VE((int16_t)i->c); SIGUE; \
    OP(JF_##N_##_RR) GUARDA(); if (!bc_cmpj(rt, b_, A, B)) VE((int16_t)i->c); SIGUE; OP(JF_##N_##_RK) GUARDA(); if (!bc_cmpj(rt, b_, A, k[i->b])) VE((int16_t)i->c); SIGUE;
#endif
    ARIT(ADD, B_ADD, p + q) ARIT(SUB, B_SUB, p - q) ARIT(MUL, B_MUL, p * q) ARIT(DIV, B_DIV, p / q)
    COMP(LT, B_LT, p < q) COMP(GT, B_GT, p > q) COMP(LE, B_LE, p <= q) COMP(GE, B_GE, p >= q) COMP(EQ, B_EQ, p == q) COMP(NE, B_NE, p != q)
    BITS(BAND, B_AND, p & q) BITS(BOR, B_OR, p | q) BITS(BXOR, B_XOR, p ^ q) BITS(SHL, B_SHL, (int32_t)((uint32_t)p << (q & 31))) BITS(SHR, B_SHR, p >> (q & 31)) BITS(USHR, B_USHR, (uint32_t)p >> (q & 31))
#ifdef F64_EN_SITIO
#define RESTO_(y_) jv x = B, y = y_; int32_t p, q; if (DOSNUM(x, y) && ENT32(x.u.n, p) && ENT32(y.u.n, q) && q > 0 && p >= 0) { A = jnum(hw_n((double)(p % q))); SIGUE; } GUARDA(); A = bin_op(rt, B_MOD, x, y); SIGUE;
#else
#define RESTO_(y_) GUARDA(); A = bin_op(rt, B_MOD, B, y_); SIGUE;
#endif
    OP(MOD_RR) { RESTO_(C) } OP(MOD_RK) { RESTO_(k[i->c]) }
    OP(EXP_RR) GUARDA(); A = bin_op(rt, B_EXP, B, C); SIGUE;
    OP(EXP_RK) GUARDA(); A = bin_op(rt, B_EXP, B, k[i->c]); SIGUE;
/* === : nunca llama a nadie. Dos textos internados son iguales si son el mismo */
#define IDENT(x, y) ({ int s_; if ((x).t != (y).t) s_ = 0; else if ((x).t == JT_STR) s_ = (x).u.s == (y).u.s || (!((x).u.s->interned && (y).u.s->interned) && js_str_eq((x).u.s, (y).u.s)); else if ((x).t == JT_BOOL) s_ = (x).u.b == (y).u.b; else if ((x).t <= JT_NULL) s_ = 1; else s_ = js_strict_eq((x), (y)); s_; })
#ifdef F64_EN_SITIO
#define ESTR(x, y) (DOSNUM(x, y) ? hw_de((x).u.n) == hw_de((y).u.n) : IDENT(x, y))
#else
#define ESTR(x, y) IDENT(x, y)
#endif
    OP(SEQ_RR) { jv x = B, y = C; A = jbool(ESTR(x, y)); SIGUE; } OP(SEQ_RK) { jv x = B, y = k[i->c]; A = jbool(ESTR(x, y)); SIGUE; }
    OP(SNE_RR) { jv x = B, y = C; A = jbool(!ESTR(x, y)); SIGUE; } OP(SNE_RK) { jv x = B, y = k[i->c]; A = jbool(!ESTR(x, y)); SIGUE; }
    OP(JT_SEQ_RR) { jv x = A, y = B; if (ESTR(x, y)) VE((int16_t)i->c); SIGUE; } OP(JT_SEQ_RK) { jv x = A, y = k[i->b]; if (ESTR(x, y)) VE((int16_t)i->c); SIGUE; }
    OP(JF_SEQ_RR) { jv x = A, y = B; if (!ESTR(x, y)) VE((int16_t)i->c); SIGUE; } OP(JF_SEQ_RK) { jv x = A, y = k[i->b]; if (!ESTR(x, y)) VE((int16_t)i->c); SIGUE; }
    SALTAC(LT, B_LT, p < q) SALTAC(GT, B_GT, p > q) SALTAC(LE, B_LE, p <= q) SALTAC(GE, B_GE, p >= q) SALTAC(EQ, B_EQ, p == q)
    OP(INST) GUARDA(); A = jbool(js_instanceof(rt, B, C)); SIGUE;
    OP(IN) GUARDA(); A = bin_op(rt, B_IN, B, C); SIGUE;
    OP(NEG) { jv v = B; if (v.t == JT_NUM) A = jnum(f64_neg(v.u.n)); else { GUARDA(); A = js_is_big(v) ? js_big_neg(rt, v) : jnum(f64_neg(js_tonum(rt, v))); } SIGUE; }
    OP(NUM) { jv v = B; if (v.t == JT_NUM) A = v; else { GUARDA(); A = jnum(js_tonum(rt, v)); } SIGUE; }
    OP(NUME) { jv v = B; if (v.t == JT_NUM) A = v; else { GUARDA(); A = js_is_big(v) ? v : jnum(js_tonum(rt, v)); } SIGUE; }
    OP(NOT) A = jbool(!verdad(B)); SIGUE;
    OP(BNOT) { jv v = B; GUARDA(); A = js_is_big(v) ? js_big_not(rt, v) : jint(~f64_to_i32(js_tonum(rt, v))); SIGUE; }
    OP(TYPEOF) A = bc_tipo(rt, B); SIGUE;
#ifdef F64_EN_SITIO
    OP(INC) if (__builtin_expect(A.t == JT_NUM, 1)) A.u.n = hw_n(hw_de(A.u.n) + 1.0); else { GUARDA(); A = bc_sube(rt, A, 1); } SIGUE;
    OP(DEC) if (__builtin_expect(A.t == JT_NUM, 1)) A.u.n = hw_n(hw_de(A.u.n) - 1.0); else { GUARDA(); A = bc_sube(rt, A, -1); } SIGUE;
#else
    OP(INC) GUARDA(); A = bc_sube(rt, A, 1); SIGUE;
    OP(DEC) GUARDA(); A = bc_sube(rt, A, -1); SIGUE;
#endif
    OP(JMP) VE(BC_D(i));
    OP(JT) if (verdad(A)) VE(BC_D(i)); SIGUE;
    OP(JF) if (!verdad(A)) VE(BC_D(i)); SIGUE;
    OP(JNUL) if (IS_NULLISH(A)) VE(BC_D(i)); SIGUE;
    OP(JNNUL) if (!IS_NULLISH(A)) VE(BC_D(i)); SIGUE;
    OP(JUND) if (IS_UNDEF(A)) VE(BC_D(i)); SIGUE;
    OP(JNUND) if (!IS_UNDEF(A)) VE(BC_D(i)); SIGUE;
#define LEE_PROP(v, e, d) do { \
        if (__builtin_expect((v).t == JT_OBJ, 1)) { \
            jobj *o_ = (v).u.o; const struct jforma *q_ = o_->fo; \
            if (__builtin_expect(q_ && (const void *)q_ == (e)->ic.p, 1)) { uint32_t n_ = (uint32_t)(e)->ic.num; if (n_ != IC_NO) { (d) = o_->pv[n_]; SIGUE; } jobj *u_ = o_->proto; n_ = (uint32_t)((e)->ic.num >> 32); if (u_ && ic_vale(u_, n_, (e)->key)) { (d) = u_->pv[n_]; SIGUE; } } \
        } \
        GUARDA(); jv x_ = ic_get(rt, &(e)->ic, (v), (e)->key); (d) = x_; SIGUE; } while (0)
    OP(GETP) { const jv v = B; struct bcprop *e = &f->ic[i->c]; LEE_PROP(v, e, A); }
    OP(GETM) { const jv v = B; struct bcprop *e = &f->ic[i->c]; r[i->a + 1] = v; LEE_PROP(v, e, A); }      /* el objeto, de this, y su funcion */
    OP(LDFVP) { struct bcvar *w = &f->vc[i->b]; jv v; FUERA(v, w); struct bcprop *e = &f->ic[i->c]; LEE_PROP(v, e, A); }
    OP(LDFVM) { struct bcvar *w = &f->vc[i->b]; jv v; FUERA(v, w); struct bcprop *e = &f->ic[i->c]; r[i->a + 1] = v; LEE_PROP(v, e, A); }
    OP(SETP) {
        jv v = A; struct bcprop *e = &f->ic[i->b]; uint32_t n = (uint32_t)e->ic.num;
        if (__builtin_expect(v.t == JT_OBJ && (v.u.o->cls == JC_OBJECT || v.u.o->cls == JC_FUNC) && !v.u.o->frozen && n < v.u.o->np && v.u.o->fo->t->k[n] == e->key && !(v.u.o->fo->t->fl[n] & (JP_RO | JP_ACC)), 1)) { v.u.o->pv[n] = C; SIGUE; }
        GUARDA(); ic_put(rt, &e->ic, v, e->key, C); SIGUE;
    }
    OP(GETI) {
        jv o = B, q = C; uint32_t n;
        if (o.t == JT_OBJ && q.t == JT_NUM && indice(q, &n)) { if (o.u.o->cls == JC_ARRAY) { if (n < o.u.o->alen) { jv v = o.u.o->el[n]; if (v.t != JT_UNDEF) { A = v; SIGUE; } } } else if (o.u.o->cls == JC_TYPED && n < js_ta_length(o.u.o)) { A = js_ta_get(o.u.o, n); SIGUE; } }
        GUARDA(); if (o.t <= JT_NULL) js_throw_err(rt, E_TYPE, "No se pueden leer propiedades de %s (leyendo '%s')", o.t == JT_NULL ? "null" : "undefined", js_tokey(rt, q)->d);
        A = js_getv(rt, o, q); SIGUE;
    }
    OP(SETI) {
        jv o = A, q = B, v = C; uint32_t n;
        if (o.t == JT_OBJ && q.t == JT_NUM && o.u.o->cls == JC_ARRAY && !o.u.o->frozen && indice(q, &n) && n < o.u.o->alen) { if (v.t == JT_UNDEF) v.u.n = 0; o.u.o->el[n] = v; SIGUE; }
        GUARDA(); js_putv(rt, o, q, v); SIGUE;
    }
    OP(LEN) { jv v = B; if (v.t == JT_OBJ && v.u.o->cls == JC_ARRAY) { A = jint(v.u.o->alen); SIGUE; } if (v.t == JT_STR) { A = jint(js_u16len(v.u.s)); SIGUE; } GUARDA(); A = bc_len(rt, v); SIGUE; }
    OP(DELP) GUARDA(); A = bc_del(rt, B, f->ic[i->c].key); SIGUE;
    OP(DELI) GUARDA(); A = bc_del(rt, B, js_tokey(rt, C)); SIGUE;
    OP(CALL0) r[i->b + 1] = jundef();
    OP(CALL) {
        jv *b = &B; const jv q = b[0]; const int n = i->c; GUARDA();
        if (__builtin_expect(q.t == JT_OBJ, 1)) {
            jobj *o = q.u.o;
            if (o->cls == JC_FUNC && o->u.fn.node) {
                struct bcfn *g = ((struct jfi *)o->u.fn.node->p)->bc;
                if (__builtin_expect((uintptr_t)g > 1, 1)) { if (__builtin_expect(++rt->steps > rt->step_limit, 0)) js_step(rt); fr = bc_mete(rt, o, g, b[1], __builtin_expect(fr->cima != 0, 0) ? bc_aparte(rt, fr, b + 2, n) : b + 2, n, 0, i->a, 0); if (g->nex && !armado) return BC_ARMA; CARGA(); SIGUE; }
            } else if (o->cls == JC_NATIVE && !o->lee) { js_check_stack(rt); rt->new_target = 0; rt->cur_native = o; jv v = o->u.nat.f(rt, b[1], b + 2, n, o->magic); rt->sc_flag = 0; if (v.t == JT_UNDEF) v.u.n = 0; A = v; SIGUE; }      /* pop() de un hueco: aqui es undefined */
            if (js_is_callable(q)) { jv v = js_call(rt, q, b[1], b + 2, n); if (v.t == JT_UNDEF) v.u.n = 0; A = v; SIGUE; }
        }
        bc_no_fun(rt, q, "%s no es una funcion");
    }
    OP(CALLV) { jv *b = &B; GUARDA(); if (!js_is_callable(b[0])) bc_no_fun(rt, b[0], "%s no es una funcion"); jv v = js_call(rt, b[0], b[1], b[2].u.o->el, (int)b[2].u.o->alen); if (v.t == JT_UNDEF) v.u.n = 0; A = v; SIGUE; }
    OP(NEW) {
        jv *b = &B; GUARDA(); if (!js_is_callable(b[0])) bc_no_fun(rt, b[0], "%s no es un constructor");
        jobj *o = b[0].u.o; struct jn *q = o->cls == JC_FUNC ? o->u.fn.node : 0; struct bcfn *g = q ? ((struct jfi *)q->p)->bc : 0;
        if ((uintptr_t)g > 1 && !g->deriv && !(FN_CLASE(o) && (FN_CLASE(o)->fl & NF_DERIVED)) && (!(q->fl & (NF_ARROW | NF_METHOD | NF_GETTER | NF_SETTER)) || (q->fl & NF_CTOR))) {
            const int n = i->c, a = i->a; b[1] = bc_nuevo(rt, o); fr = bc_mete(rt, o, g, b[1], fr->cima ? bc_aparte(rt, fr, b + 2, n) : b + 2, n, o, a, 0); if (g->nex && !armado) return BC_ARMA; CARGA(); SIGUE;
        }
        jv v = js_construct(rt, b[0], b + 2, i->c, 0); A = v; SIGUE;
    }
    OP(NEWV) { jv *b = &B; GUARDA(); if (!js_is_callable(b[0])) bc_no_fun(rt, b[0], "%s no es un constructor"); jv v = js_construct(rt, b[0], b[2].u.o->el, (int)b[2].u.o->alen, 0); A = v; SIGUE; }
    OP(RETU) res = jundef(); goto vuelta;
    OP(RET) res = A;
vuelta:
    if (__builtin_expect(fr->nt != 0, 0) && res.t != JT_OBJ) { GUARDA(); res = bc_fin_new(rt, fr); }
    if (fr->sc != fr->fo->u.fn.env) bc_suelta_sc(rt, fr);
    rt->depth = fr->d; rt->stop = fr->tope;
    { const int entra = fr->entra, dst = fr->dst; rt->fr = --fr; if (entra) { *sal = res; return 0; } CARGA(); r[dst] = res; SIGUE; }
    OP(THROW) GUARDA(); rt->cur_line = bc_linea(f, pc); bc_relanza(rt, A);
    OP(CLOS) GUARDA(); A = make_closure(rt, (struct jn *)f->nod[(uint32_t)BC_D(i)], fr->sc, 0); SIGUE;
    OP(CALLEE) A = jobjv(fr->fo); SIGUE;
    OP(OBJL) { GUARDA(); jv v = bc_objl(rt, (struct bclit *)f->nod[i->c], &B); A = v; SIGUE; }
    OP(OBJN) GUARDA(); A = jobjv(js_obj_new(rt, rt->p_object)); SIGUE;
    OP(ODEF) GUARDA(); bc_odef(rt, A.u.o, &B, (struct jn *)f->nod[i->c], fr->sc); SIGUE;
    OP(ARR) { GUARDA(); jobj *a = js_array_from(rt, &B, i->c); A = jobjv(a); SIGUE; }
    OP(ARRMAS) { GUARDA(); jobj *a = A.u.o; arr_reserve(rt, a, a->alen + i->c); memcpy(a->el + a->alen, &B, i->c * sizeof(jv)); a->alen += i->c; SIGUE; }
    OP(ARRV) GUARDA(); js_iterate(rt, B, spread_cb, A.u.o); SIGUE;
    OP(TOSTR) if (A.t != JT_STR || (!i->b && ES_SIM(A.u.s))) { GUARDA(); jv v = A; bc_tostr(rt, &v, i->b); A = v; } SIGUE;
    OP(CATN) { GUARDA(); jv v = bc_catn(rt, &B, i->c); A = v; SIGUE; }
    OP(REGEX) { GUARDA(); struct jn *n = (struct jn *)f->nod[(uint32_t)BC_D(i)]; A = jobjv(js_regex_new(rt, n->str, (jstr *)n->p)); SIGUE; }
    OP(CLASS) { GUARDA(); jv v = eval_class(rt, (struct jn *)f->nod[(uint32_t)BC_D(i)], fr->sc); fr = rt->fr; A = v; SIGUE; }
    OP(EVAL) { GUARDA(); rt->sc_flag = 0; jv v = eval(rt, (struct jn *)f->nod[(uint32_t)BC_D(i)], fr->sc); fr = rt->fr; rt->sc_flag = 0; A = v; SIGUE; }
    OP(BIND) SIGUE;
    OP(THISA) GUARDA(); A = this_de(rt, fr->sc); SIGUE;
    OP(THISD) GUARDA(); A = this_de(rt, fr->sc); SIGUE;
    OP(ARGSO) GUARDA(); A = jobjv(bc_args(rt, fr)); SIGUE;
    OP(ARGSY) { jobj *a = A.u.o; if (i->b < fr->argc && i->b < a->alen) a->el[i->b] = C; SIGUE; }
    OP(ARGC) if (fr->ao) { GUARDA(); A = bc_len(rt, jobjv(fr->ao)); } else A = jint(fr->argc); SIGUE;
    OP(ARGI) { GUARDA(); jv v = bc_argi(rt, fr, B); A = v; SIGUE; }
    OP(NEWT) { struct scope *s = f->arrow ? fn_scope(fr->sc) : 0; jobj *n = f->arrow ? s ? s->newtarget : 0 : fr->nt; A = n ? jobjv(n) : jundef(); SIGUE; }
    OP(RESTO) { GUARDA(); jobj *a = js_array_from(rt, fr->argv + i->b, fr->argc > i->b ? (uint32_t)(fr->argc - i->b) : 0); for (uint32_t q = 0; q < a->alen; q++) if (a->el[q].t == JT_UNDEF) a->el[q].u.n = 0; A = jobjv(a); SIGUE; }
    OP(TRYSC) { struct bcts *t = (struct bcts *)(void *)&A; t->stop = rt->stop; t->sc = fr->sc; SIGUE; }
    OP(PUSHS) { GUARDA(); const struct bcblq *b = (const struct bcblq *)f->nod[(uint32_t)BC_D(i)]; struct scope *s = new_scope(rt, fr->sc, (int)b->cap, b->pila); memcpy(s->vars, b->v, b->n * sizeof(struct jvar)); s->n = b->n; if (s->n > 24) scope_index(rt, s); fr->sc = s; SIGUE; }
    OP(POPS) { struct scope *s = fr->sc; fr->sc = s->parent; if (s->heap) scope_suelta(rt, s); else rt->stop = (char *)s; SIGUE; }
    OP(COPYS) GUARDA(); bc_copia_ambito(rt, fr); SIGUE;
    OP(FIN) if (A.u.n == F64_ONE) { GUARDA(); bc_relanza(rt, r[i->a + 1]); } SIGUE;
    OP(ITER) { GUARDA(); bc_iter(rt, (struct bcit *)(void *)&A, B, i->c); SIGUE; }
    OP(ITNX) {
        struct bcit *I = (struct bcit *)(void *)&A;
        if (I->tipo == 1 && !I->asinc && I->i < I->o->alen && I->o->cls == JC_ARRAY && I->o->el[I->i].t != JT_UNDEF) { B = I->o->el[I->i++]; pc++; SIGUE; }
        GUARDA(); jv v; if (bc_itnx(rt, I, &v)) { B = v; pc++; } fr = rt->fr; SIGUE;
    }
    OP(ITCL) GUARDA(); bc_itcl(rt, (struct bcit *)(void *)&A); fr = rt->fr; SIGUE;
    OP(AWAIT) { GUARDA(); jv v = js_await(rt, B); fr = rt->fr; A = v; SIGUE; }      /* al volver, su marco puede estar en otro sitio; sus registros, no */
    OP(YIELD) { GUARDA(); jv v = i->c ? js_co_yield_star(rt, B) : js_co_yield(rt, B); fr = rt->fr; A = v; SIGUE; }
    OP(ITAW) { if (((struct bcit *)(void *)&A)->asinc) { GUARDA(); jv v = js_await(rt, B); fr = rt->fr; B = v; } SIGUE; }      /* for await de un iterador corriente: si la promesa se rechaza, el iterador se cierra (va dentro de lo protegido) */
    OP(ITCX) { GUARDA(); struct bcit *I = (struct bcit *)(void *)&A; if (I->tipo == 5) { I->tipo = 0; js_cierra_iter(rt, I->it); } SIGUE; }
    OP(SWT) { const struct bctab *T = (const struct bctab *)f->nod[i->b]; int32_t x, d = T->def; if (A.t == JT_NUM && f64_es_int(A.u.n, &x)) { uint32_t q = (uint32_t)(x - T->min); if (q < T->n) d = T->sal[q]; } pc = f->code + d; SIGUE; }
    OP(ARRP) { GUARDA(); jv v = bc_arrp(rt, B, i->c); A = v; SIGUE; }
    OP(PATN) { jobj *o = B.u.o; jv v = i->c < o->alen ? o->el[i->c] : jundef(); if (v.t == JT_UNDEF) v.u.n = 0; A = v; SIGUE; }
    OP(ARRSL) { GUARDA(); jobj *o = B.u.o, *a = js_arr_new(rt, 4); for (uint32_t q = i->c; q < o->alen; q++) js_arr_push(rt, a, o->el[q]); A = jobjv(a); SIGUE; }
    OP(ORESTO) { GUARDA(); jv v = bc_oresto(rt, B, C.u.o); A = v; SIGUE; }
    OP(OBJCO) if (IS_NULLISH(A)) { GUARDA(); js_no_desestr(rt, A); } SIGUE;
#undef A
#undef B
#undef C
}
/* con quien recoja los fallos */
static __attribute__((noinline)) jv bc_armado(struct jrt *rt, struct bcf *base, int cuerpo)
{
    struct { struct jtry tb; struct bcf *base; struct jrt *rt; jv sal; int cuerpo, d; char *tope; } volatile_, *volatile E = &volatile_;
    E->base = base; E->cuerpo = cuerpo; E->d = base->d; E->tope = base->tope; E->rt = rt; E->tb.up = rt->try_top; E->tb.depth = base->d; E->tb.sstop = base->tope; E->tb.scope = 0; E->tb.fr = base - 1; E->tb.ses = rt->ses; E->tb.exc = jundef();
    rt->try_top = &E->tb;
    if (__builtin_setjmp(E->tb.jb)) {
        struct jrt *R = E->rt; struct bcf *f = R->fr_lanza, *const ba = E->cuerpo ? R->ses_fr : E->base; jv exc = E->tb.exc; const struct bcexc *x = 0; const int cierre = R->gen_unwind;
        for (; f >= ba; f--) { const uint32_t p = (uint32_t)(f->pc - f->f->code) - 1; for (uint32_t i = 0; i < f->f->nex && !x; i++) if (p >= f->f->ex[i].de && p < f->f->ex[i].a && !(cierre && f->f->ex[i].cat)) x = &f->f->ex[i]; if (x) break; }
        if (!x) { R->fr = ba - 1; R->depth = E->d; R->stop = E->tope; js_throw(R, exc); }
        if (cierre) { R->gen_unwind = 0; exc = jundef(); exc.u.b = BC_CIERRE; }
        struct bcts *t = (struct bcts *)(void *)&f->r[x->rsc]; R->fr = f; R->depth = f->d + 1; R->stop = t->stop; f->sc = t->sc; f->r[x->rx] = exc; f->pc = f->f->code + x->sal; R->sc_flag = 0; R->new_target = 0; R->try_top = &E->tb;
    }
    bc_corre(E->rt, 1, &E->sal); E->rt->try_top = E->tb.up; return E->sal;
}
static jv bc_entra(struct jrt *rt, jobj *fo, struct bcfn *f, jv thisv, jv *args, int argc, jobj *nt)
{
    js_check_stack(rt); jv *b = bc_cima(rt), sal; if (b + argc + 8 >= rt->rp_fin) bc_hondo(rt);
    if (argc && b != args) memmove(b, args, (size_t)argc * sizeof(jv));
    struct bcf *base = bc_mete(rt, fo, f, thisv, b, argc, nt, 0, 1);
    if (f->nex || bc_corre(rt, 0, &sal) == BC_ARMA) return bc_armado(rt, base, 0);
    return sal;
}
/* el cuerpo de un generador o de una funcion async: sus registros van en memoria aparte, porque se para a medias y otros usan la pila entre tanto */
static jv bc_cuerpo(struct jrt *rt, jobj *fo, struct bcfn *f, jv thisv, jv *args, int argc)
{
    js_check_stack(rt); jv *m = (jv *)js_alloc(rt, ((uint32_t)argc * 2 + f->nregs + 8) * (uint32_t)sizeof *m), sal; if (argc) memcpy(m, args, (size_t)argc * sizeof(jv));
    jv *cima = bc_cima(rt); const int cu = rt->cur_co != 0; struct bcf *base = bc_mete(rt, fo, f, thisv, m, argc, 0, 0, 2); base->cima = cima; if (cu) { rt->ses_fr = base; rt->ses_cu = 1; }
    if (f->nex || bc_corre(rt, 0, &sal) == BC_ARMA) return bc_armado(rt, base, cu);
    return sal;
}
/* una funcion async que no espera nada, o que no puede pararse (sin corrutinas): se ejecuta entera y su resultado va en una promesa */
static jv bc_async(struct jrt *rt, jobj *fo, struct bcfn *f, jv thisv, jv *args, int argc)
{
    jobj *volatile p = js_promise_new(rt); struct jrt *volatile R = rt; struct jtry tb; tb.up = rt->try_top; tb.depth = rt->depth; tb.sstop = rt->stop; JTRY_BC(rt, tb); rt->try_top = &tb;
    if (__builtin_setjmp(tb.jb)) { R->depth = tb.depth; R->stop = tb.sstop; js_promise_reject(R, p, tb.exc); return jobjv(p); }
    jv v = bc_entra(rt, fo, f, thisv, args, argc, 0); R->try_top = tb.up; js_promise_resolve(R, p, v); return jobjv(p);
}

#if defined(WEB_HOST_TEST)
/* BANCO_JS_VUELCA=nombre (o *): las instrucciones de esa funcion */
static void bc_vuelca(const struct bcfn *f)
{
    extern char *getenv(const char *); extern int fprintf(void *, const char *, ...); extern void *stderr; static const char *q = (const char *)1; if (q == (const char *)1) q = getenv("BANCO_JS_VUELCA");
    if (!q) return;
    jstr *n = f->fi->name; if (q[0] != '*' && !(n && wu_streq(n->d, q))) return;
    fprintf(stderr, "== %s: %u registros, %u parametros, %u variables, ambito %u%s\n", n ? n->d : "(sin nombre)", f->nregs, f->nprm, f->nvar, f->con_sc, f->guarda ? ", guarda" : ""); 
    for (uint32_t i = 0; i < f->ncode; i++) { const struct bci *c = &f->code[i]; fprintf(stderr, "%5u l%-4d %-10s %5u %5u %5u", i, bc_linea(f, c + 1), BC_NOMBRES[c->op], c->a, c->b, c->c);
        if (bc_op32(c->op)) fprintf(stderr, "  -> %d", (int)i + 1 + BC_D(c)); else if (bc_corto(c->op)) fprintf(stderr, "  -> %d", (int)i + 1 + (int16_t)c->c);
        if (c->op == O_GETP || (c->op >= O_GETM && c->op <= O_LDFVM)) fprintf(stderr, "  .%s", f->ic[c->c].key->d); else if (c->op == O_SETP) fprintf(stderr, "  .%s", f->ic[c->b].key->d); else if (c->op == O_LDFV || c->op == O_STFV) fprintf(stderr, "  %s", f->vc[BC_D(c)].name->d);
        fprintf(stderr, "\n"); }
    for (uint32_t i = 0; i < f->nex; i++) fprintf(stderr, "  try %u..%u -> %u (ambito %u, fallo %u)\n", f->ex[i].de, f->ex[i].a, f->ex[i].sal, f->ex[i].rsc, f->ex[i].rx);
}
#endif
/* la primera llamada decide para siempre si una funcion va traducida */
static struct bcfn *bc_de(struct jrt *rt, struct jn *fn, struct jfi *fi, jobj *fo)
{
    if (!bc_prepara(rt)) return fi->bc = BC_NO;
    rt->bc_en = fi; struct bcfn *f = bc_traduce(rt, fn, fi, fo->u.fn.env); rt->bc_en = 0;
#if defined(WEB_HOST_TEST)
    if (f != BC_NO) bc_vuelca(f); else { extern char *getenv(const char *); extern int fprintf(void *, const char *, ...); extern void *stderr; if (getenv("BANCO_JS_NO")) fprintf(stderr, "[por el arbol] %.*s\n", (int)(fi->srclen < 200 ? fi->srclen : 200), fi->src ? fi->src : "?"); }      /* BANCO_JS_NO=1: las que se quedan */
    if (f == BC_NO) g_bc_nofuns++; else { g_bc_funs++; g_bc_bytes += f->ncode * 8 + f->nic * 24 + f->nk * 16; }
#endif
    if (f != BC_NO) bc_sin_arbol(fn, fi);
    if (f != BC_NO && (fn->fl & (NF_GEN | NF_ASYNC))) { fi->bcc = f; f = BC_NO; }
    return fi->bc = f;
}
