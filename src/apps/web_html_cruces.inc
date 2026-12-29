/* SOMA_1127_CRUCES: etiquetas de letra cruzadas o sin cerrar, como manda la norma de HTML (13.2.4.3 y 13.2.6.4.7). Lo incluye web_html.c.
 * <b><p>uno</b> dos</p>: el </b> no cierra el parrafo, lo parte: <b></b><p><b>uno</b> dos</p>. Y una letra sin cerrar sigue en el parrafo siguiente.
 * af: las letras abiertas ("lista de elementos con formato"). En vez de marcas, cada una guarda en que celda, titulo u object se abrio (amb): fuera de el no se ve */
#define AF_MAX 96
static int es_letra(const struct wnode *n, const char *nombre)          /* las que se reparten */
{
    switch (n ? n->tag : WT_NONE) { case WT_A: case WT_B: case WT_BIG: case WT_CODE: case WT_EM: case WT_FONT: case WT_I: case WT_S: case WT_SMALL: case WT_STRIKE: case WT_STRONG: case WT_TT: case WT_U: return 1; default: break; }
    return nombre && wu_streq(nombre, "nobr");
}
static int es_especial(const struct wnode *n)                           /* las que paran a un cierre suelto */
{
    static const char *const M[] = { "applet", "basefont", "bgsound", "dir", "hgroup", "keygen", "listing", "marquee", "noembed", "noframes", "plaintext", "search", "xmp", "foreignobject", 0 };
    switch (n->tag) {
    case WT_ADDRESS: case WT_AREA: case WT_ARTICLE: case WT_ASIDE: case WT_BASE: case WT_BLOCKQUOTE: case WT_BODY: case WT_BR: case WT_BUTTON: case WT_CAPTION: case WT_CENTER: case WT_COL: case WT_COLGROUP:
    case WT_DD: case WT_DETAILS: case WT_DIV: case WT_DL: case WT_DT: case WT_EMBED: case WT_FIELDSET: case WT_FIGCAPTION: case WT_FIGURE: case WT_FOOTER: case WT_FORM: case WT_FRAME: case WT_FRAMESET:
    case WT_H1: case WT_H2: case WT_H3: case WT_H4: case WT_H5: case WT_H6: case WT_HEAD: case WT_HEADER: case WT_HR: case WT_HTML: case WT_IFRAME: case WT_IMG: case WT_INPUT: case WT_LI: case WT_LINK:
    case WT_MAIN: case WT_MENU: case WT_META: case WT_NAV: case WT_NOSCRIPT: case WT_OBJECT: case WT_OL: case WT_P: case WT_PARAM: case WT_PRE: case WT_SCRIPT: case WT_SECTION: case WT_SELECT: case WT_SOURCE:
    case WT_STYLE: case WT_SUMMARY: case WT_TABLE: case WT_TBODY: case WT_TD: case WT_TEMPLATE: case WT_TEXTAREA: case WT_TFOOT: case WT_TH: case WT_THEAD: case WT_TITLE: case WT_TR: case WT_TRACK: case WT_UL: case WT_WBR: return 1;
    case WT_NONE: for (int i = 0; M[i]; i++) if (n->name && wu_streq(n->name, M[i])) return 1; return 0;
    default: return 0;
    }
}
static int en_dibujo(const struct ps *s)
{
    for (int i = s->sp - 1; i > 0; i--) { const struct wnode *q = s->stk[i]; if (q->tag == WT_SVG) return 1; if (q->tag == WT_NONE && q->name) { if (wu_streq(q->name, "math")) return 1; if (wu_streq(q->name, "foreignobject") || wu_streq(q->name, "desc")) return 0; } }
    return s->dib;
}
static const struct wnode *ambito(const struct ps *s)                   /* la celda, el titulo, el object o la plantilla donde se esta */
{
    for (int i = s->sp - 1; i > 0; i--) switch (s->stk[i]->tag) { case WT_TD: case WT_TH: case WT_CAPTION: case WT_OBJECT: case WT_TEMPLATE: return s->stk[i]; default: break; }
    return 0;
}
static int en_pila(const struct ps *s, const struct wnode *n) { for (int i = s->sp - 1; i > 0; i--) if (s->stk[i] == n) return i; return -1; }
static void af_quita(struct ps *s, int i) { for (s->naf--; i < s->naf; i++) s->af[i] = s->af[i + 1]; }
static void af_mete(struct ps *s, int i, struct wnode *n, const struct wnode *amb)
{
    if (s->naf >= AF_MAX) { af_quita(s, 0); if (i > 0) i--; }
    for (int k = s->naf++; k > i; k--) s->af[k] = s->af[k - 1];
    s->af[i].n = n; s->af[i].amb = amb;
}
static int af_de(const struct ps *s, const struct wnode *n) { for (int i = s->naf - 1; i >= 0; i--) if (s->af[i].n == n) return i; return -1; }
static void af_limpia(struct ps *s)                                     /* las de una celda ya cerrada se van */
{
    for (int i = s->naf - 1; i >= 0; i--) if (s->af[i].amb && en_pila(s, s->af[i].amb) < 0) af_quita(s, i);
}
static int iguales(const struct wnode *a, const struct wnode *b)
{
    int k = 0; if (a->tag != b->tag || !wu_streq(a->name, b->name)) return 0;
    for (const struct wattr *x = a->attrs; x; x = x->next, k++) { const char *v = wd_attr(b, x->name); if (!v || !wu_streq(v, x->val ? x->val : "")) return 0; }
    for (const struct wattr *x = b->attrs; x; x = x->next) k--;
    return !k;
}
static void af_apunta(struct ps *s, struct wnode *n)
{
    const struct wnode *amb = ambito(s); int k = 0, q = -1;
    for (int i = s->naf - 1; i >= 0 && s->af[i].amb == amb; i--) if (iguales(s->af[i].n, n)) { k++; q = i; }
    if (k >= 3) af_quita(s, q);                                         /* tres iguales como mucho */
    af_mete(s, s->naf, n, amb);
}
/* antes de un texto o de casi cualquier etiqueta: se vuelven a abrir las letras que un bloque cerro por el camino */
static void rehace_letras(struct ps *s)
{
    if (!s->naf || (!s->frag && !s->body_started)) return;
    switch (cur(s)->tag) { case WT_COLGROUP: case WT_SELECT: case WT_HEAD: case WT_HTML: return; default: break; }
    if (en_pila(s, s->af[s->naf - 1].n) > 0) return;                     /* lo de casi siempre */
    if (en_dibujo(s)) return;
    af_limpia(s); const struct wnode *amb = ambito(s); int i = s->naf; if (!i || s->af[i - 1].amb != amb) return;
    while (i > 0 && s->af[i - 1].amb == amb && en_pila(s, s->af[i - 1].n) < 0) i--;
    for (; i < s->naf && s->sp < MAX_DEPTH; i++) { struct wnode *c = wd_clone(s->d, s->af[i].n, 0); if (!c) return; push(s, c); s->af[i].n = c; }
}
/* un cierre sin regla propia: </span>, </label>, </mi-elemento>. No atraviesa un bloque */
static void cierra_otra(struct ps *s, int tag, const char *nombre)
{
    for (int i = s->sp - 1; i > 0; i--) {
        const struct wnode *n = s->stk[i]; if ((tag != WT_NONE && n->tag == tag) || (tag == WT_NONE && wu_streq(n->name, nombre))) { pop_to(s, i); return; }
        if (es_especial(n)) return;
    }
}
static void pila_quita(struct ps *s, int i) { for (s->sp--; i < s->sp; i++) s->stk[i] = s->stk[i + 1]; }
static struct wnode *tabla_fuera(struct ps *s, const struct wnode *c);
static void cuelga(struct ps *s, struct wnode *donde, struct wnode *n)  /* lo que caeria suelto en una tabla va delante de ella */
{
    struct wnode *t = tabla_fuera(s, donde); wd_remove(n); if (t) wd_insert_before(t->parent, n, t); else wd_append(donde, n);
}
/* el "algoritmo de la agencia de adopcion": </b> con un bloque abierto dentro */
static void cierra_letra(struct ps *s, int tag, const char *nombre)
{
    if (s->sp > 1 && cur(s)->tag == tag && wu_streq(cur(s)->name, nombre) && af_de(s, cur(s)) < 0) { s->sp--; return; }
    for (int vuelta = 0; vuelta < 8; vuelta++) {
        const struct wnode *amb = ambito(s); int k = -1, fi, bi = -1;
        for (int i = s->naf - 1; i >= 0 && s->af[i].amb == amb && k < 0; i--) if (s->af[i].n->tag == tag && wu_streq(s->af[i].n->name, nombre)) k = i;
        if (k < 0) { if (!vuelta) cierra_otra(s, tag, nombre); return; }
        struct wnode *fe = s->af[k].n; const struct wnode *fa = s->af[k].amb; fi = en_pila(s, fe); if (fi < 0) { af_quita(s, k); return; }
        for (int i = s->sp - 1; i > fi; i--) for (int j = 0; j < 8; j++) if (scope_sinb[j] == s->stk[i]->tag) return;
        for (int i = fi + 1; i < s->sp && bi < 0; i++) if (es_especial(s->stk[i])) bi = i;
        if (bi < 0) { pop_to(s, fi); af_quita(s, k); return; }
        struct wnode *ca = s->stk[fi - 1], *fb = s->stk[bi], *ult = fb; int marca = k, ni = bi;
        for (int dentro = 1;; dentro++) {
            struct wnode *n = s->stk[--ni]; if (n == fe) break;
            int a = af_de(s, n); if (dentro > 3 && a >= 0) { af_quita(s, a); if (a < marca) marca--; a = -1; }
            if (a < 0) { pila_quita(s, ni); bi--; continue; }
            struct wnode *c = wd_clone(s->d, n, 0); if (!c) return;
            s->af[a].n = c; s->stk[ni] = c; if (ult == fb) marca = a + 1;
            wd_remove(ult); wd_append(c, ult); ult = c;
        }
        cuelga(s, ca, ult);
        struct wnode *c = wd_clone(s->d, fe, 0); if (!c) return;
        while (fb->first) { struct wnode *q = fb->first; wd_remove(q); wd_append(c, q); }
        wd_append(fb, c);
        k = af_de(s, fe); if (k >= 0) { af_quita(s, k); if (k < marca) marca--; }
        af_mete(s, marca < s->naf ? marca : s->naf, c, fa);
        fi = en_pila(s, fe); if (fi > 0) { pila_quita(s, fi); bi--; }
        if (s->sp < MAX_DEPTH) { for (int i = s->sp++; i > bi + 1; i--) s->stk[i] = s->stk[i - 1]; s->stk[bi + 1] = c; }
    }
}
/* 1 = se ha encargado del cierre. Los de bloque siguen como estaban */
static int cierre_cruzado(struct ps *s, int tag, const char *nombre)
{
    if (en_dibujo(s)) for (int i = s->sp - 1; i > 0; i--) {              /* dentro de un dibujo, por el nombre; si no es de ahi, como si no hubiera dibujo */
        const struct wnode *q = s->stk[i]; if (wu_strieq(q->name, nombre)) { pop_to(s, i); return 1; }
        if (q->tag == WT_SVG || (q->tag == WT_NONE && wu_streq(q->name, "math"))) break;
        if (s->dib && i == 1) return 1;                                  /* SOMA_1303: un cierre que no es de nada del trozo */
    }
    struct wnode m; m.tag = tag; m.name = nombre;
    if (es_letra(&m, nombre)) { cierra_letra(s, tag, nombre); return 1; }
    if (tag >= WT_H1 && tag <= WT_H6) { for (int i = s->sp - 1; i > 0; i--) { int t = s->stk[i]->tag; if (t >= WT_H1 && t <= WT_H6) { pop_to(s, i); return 1; } for (int k = 0; k < 8; k++) if (scope_sinb[k] == t) return 1; } return 1; }
    if (es_especial(&m) || ((tag == WT_OPTION || tag == WT_OPTGROUP) && in_stack(s, WT_SELECT, scope_sinb, 7) > 0)) return 0;
    cierra_otra(s, tag, nombre); return 1;
}
/* antes de meter una etiqueta de apertura */
static void letras_antes(struct ps *s, int tag, const char *nombre)
{
    if ((!s->frag && !s->body_started) || !s->naf) return;
    if (tag == WT_A || (tag == WT_NONE && wu_streq(nombre, "nobr"))) {
        const struct wnode *amb = ambito(s); struct wnode *a = 0; for (int i = s->naf - 1; i >= 0 && s->af[i].amb == amb && !a; i--) if (s->af[i].n->tag == tag && wu_streq(s->af[i].n->name, nombre)) a = s->af[i].n;
        if (a && !en_dibujo(s)) { cierra_letra(s, tag, nombre); int k = af_de(s, a); if (k >= 0) af_quita(s, k); k = en_pila(s, a); if (k > 0) pila_quita(s, k); }
    }
    if (closes_p(tag) || is_head_tag(tag) || tag == WT_CAPTION || tag == WT_COL || tag == WT_COLGROUP || tag == WT_TBODY || tag == WT_THEAD || tag == WT_TFOOT || tag == WT_TR || tag == WT_TD || tag == WT_TH || tag == WT_PARAM ||
        tag == WT_SOURCE || tag == WT_TRACK || tag == WT_TEXTAREA || tag == WT_IFRAME || tag == WT_NOSCRIPT || tag == WT_RP || tag == WT_RT || tag == WT_FRAME || tag == WT_FRAMESET) return;
    rehace_letras(s);
}
