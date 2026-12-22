/* SOMA_994_ALMOMENTO (incluido en web_css.c): recalcular solo lo que ha cambiado. Antes, tocar una clase o preguntar una medida rehacia los estilos de la
 * pagina entera. Ahora cada cambio del arbol (web_html.c -> wd_cambio) deja marcados los elementos a los que puede afectar, segun lo que las reglas miran:
 *   F2_E_YO   solo el (style="...", un atributo que ninguna regla usa para llegar a otros)
 *   F2_E_SUB  el y todo lo de dentro
 * y la pasada siguiente salta los demas. Un hijo sin marcar se rehace tambien si cambia algo que hereda. Ante la duda (reglas nuevas, otra ventana,
 * contadores, :has() con seudoclases...) se hace la pasada entera, como siempre: c->inc_todo. */
#define IB_W 128
/* un :has() de alguna regla: la parte del selector que lo lleva, los nombres que mira (filtro de 128 bits), si mira algo mas que nombres (raro), si mira hermanos,
 * y a quien llega: 0 solo al que lo lleva, 1 tambien a lo de dentro */
struct whas { const struct wsimple *s; uint32_t b[4]; uint8_t raro, herm, dentro; };
#define IH_N 400
#define IP_N 4096
struct wihp { struct wnode *n; uint16_t h; uint8_t antes; };            /* lo que daba el :has() h en n antes del primer cambio */
static uint32_t inc_otros(const struct wcss *c);
static struct wambr *amb_en(const struct wcss *c, const struct wnode *raiz);
struct wies { const struct wsimple *s; uint8_t donde; };                 /* una parte con :hover, :focus, :checked... y a quien llega */
#define IE_N 1200
struct wincr {
    struct wies es[IE_N]; int nes; uint8_t es_todo;
    struct whas hs[IH_N]; int nhs; struct wihp pen[IP_N]; int npen; uint16_t tab[IP_N * 2]; uint32_t obra;
    uint32_t desc[IB_W], herm[IB_W], has[IB_W];                          /* nombres de los que depende lo de dentro, los hermanos siguientes y un :has() */
    uint8_t hay_herm, prim, ult, ultn, vacio, hay_has, has_raro;
};
static void ib_pon(uint32_t *b, char k, const char *s) { if (!s) return; uint32_t h = (wu_hash(s, wu_strlen(s)) ^ (uint32_t)(unsigned char)k * 0x9E3779B1u) * 2654435761u; h >>= 20; b[h >> 5] |= 1u << (h & 31); }
static int ib_hay(const uint32_t *b, char k, const char *s, uint32_t n) { uint32_t h = (wu_hash(s, n) ^ (uint32_t)(unsigned char)k * 0x9E3779B1u) * 2654435761u; h >>= 20; return b[h >> 5] >> (h & 31) & 1; }
#define PF_ESTADO (PF_LINK | PF_HOVER | PF_FOCUS | PF_CHECKED | PF_DISABLED | PF_ENABLED)
static void inc_sel(struct wincr *I, const struct wsel *s, int donde, int prof);
static uint32_t h7(char k, const char *s, uint32_t n) { return ((wu_hash(s, n) ^ (uint32_t)(unsigned char)k * 0x9E3779B1u) * 2654435761u) >> 25; }
static void h7_pon(uint32_t *b, char k, const char *s) { if (s) { uint32_t h = h7(k, s, wu_strlen(s)); b[h >> 5] |= 1u << (h & 31); } }
static void has_nombres(struct whas *H, const struct wsel *s, int prof)
{
    if (!s) return;
    if (prof > 4) { H->raro = 1; return; }
    for (int i = 0; i < s->n; i++) {
        const struct wsimple *q = &s->parts[i]; char t[8];
        if (i && (s->parts[i - 1].comb == '+' || s->parts[i - 1].comb == '~')) H->raro = 1;
        if (q->pseudo || q->estado || q->nth_kind || q->esp || q->lang || q->nth_de || q->arg) H->raro = 1;
        int algo = 0; if (q->id) { h7_pon(H->b, '#', q->id); algo = 1; } for (int k = 0; k < q->ncls; k++) { h7_pon(H->b, '.', q->cls[k]); algo = 1; } for (int k = 0; k < q->nattr; k++) { h7_pon(H->b, '[', q->at[k].n); algo = 1; }
        if (q->tag) { t[0] = 't'; int k = wu_itoa(q->tag, t + 1); t[k + 1] = 0; h7_pon(H->b, 't', t); algo = 1; } else if (q->name) { h7_pon(H->b, 'n', q->name); algo = 1; }
        for (const struct wlist *l = q->lists; l; l = l->next) for (int k = 0; k < l->count; k++) { has_nombres(H, l->hsel[k], prof + 1); algo = 1; }
        if (!algo) H->raro = 1;                                          /* un * a secas */
    }
}
/* apunta los nombres de una parte del selector. donde: 0 el propio elemento, 1 de el cuelga lo elegido, 2 es un hermano anterior, 3 esta dentro de :has() */
static void inc_parte(struct wincr *I, const struct wsimple *s, int donde, int prof)
{
    uint32_t *b = donde == 1 ? I->desc : donde == 2 ? I->herm : donde == 3 ? I->has : 0;
    if (s->pseudo & (PF_FIRST | PF_ONLY | PF_FIRST_T | PF_ONLY_T | PF_NTH | PF_LAST_T) || s->nth_kind) I->prim = 1;
    if (s->pseudo & (PF_LAST | PF_ONLY)) I->ult = 1;
    if (s->pseudo & (PF_LAST_T | PF_ONLY_T | PF_NTH) || s->nth_kind) I->ultn = 1;
    if (s->pseudo & PF_EMPTY) I->vacio = 1;
    if (b) {
        ib_pon(b, '#', s->id); for (int i = 0; i < s->ncls; i++) ib_pon(b, '.', s->cls[i]); for (int i = 0; i < s->nattr; i++) ib_pon(b, '[', s->at[i].n);
        if (s->tag || s->name) { char t[8]; if (s->tag) { t[0] = 't'; int k = wu_itoa(s->tag, t + 1); t[k + 1] = 0; ib_pon(b, 't', t); } else ib_pon(b, 'n', s->name); }
    }
    if ((s->pseudo & PF_ESTADO) || s->estado) { if (donde == 3) ; else if (I->nes < IE_N) { I->es[I->nes].s = s; I->es[I->nes++].donde = (uint8_t)donde; } else I->es_todo = 1; }
    if (prof > 5) { I->has_raro = I->hay_has = 1; return; }
    for (const struct wlist *l = s->lists; l; l = l->next) for (int i = 0; i < l->count; i++) {
        if (l->mode == 3) {
            I->hay_has = 1; if (I->nhs >= IH_N || donde == 3) { I->has_raro = 1; continue; }
            struct whas *H = 0; if (I->nhs && I->hs[I->nhs - 1].s == s) H = &I->hs[I->nhs - 1]; else { H = &I->hs[I->nhs++]; memset(H, 0, sizeof *H); H->s = s; }
            if (donde) H->dentro = 1;
            if (donde == 2) H->dentro = 2;
            if (l->hm && l->hm[i] >= 5) H->herm = 1;
            has_nombres(H, l->hsel[i], 0);
        }
        else inc_sel(I, l->hsel[i], donde, prof + 1);
    }
    if (s->nth_de) { I->hay_has = 1; inc_sel(I, s->nth_de, 3, prof + 1); I->has_raro = 1; }
    if (s->arg) inc_sel(I, s->arg, donde, prof + 1);
}
static void inc_sel(struct wincr *I, const struct wsel *s, int donde, int prof)
{
    for (int k = 0; s && k < s->n; k++) {
        int d = donde; if (k) { uint8_t cb = s->parts[k - 1].comb; if (cb == '+' || cb == '~') { if (donde != 3) d = 2; I->hay_herm = 1; } else if (donde != 3) d = 1; }
        inc_parte(I, &s->parts[k], d, prof);
        if (k && donde == 2 && d == 1) inc_parte(I, &s->parts[k], 2, prof);     /* :is(.a .b) + x: .a tambien llega a los hermanos */
    }
}
static void inc_prepara(struct wcss *c)
{
    if (!c->inc) c->inc = (struct wincr *)kmalloc(sizeof *c->inc);
    if (!c->inc) return;
    memset(c->inc, 0, sizeof *c->inc);
    for (int i = 0; i < c->nrules; i++) if (c->rules[i]->sel) inc_sel(c->inc, c->rules[i]->sel, 0, 0);
}
static void im(struct wnode *n, int sub) { if (n && n->type == WN_ELEM) n->f2 |= sub ? F2_E_SUB : F2_E_YO; }
static void im_sigue(struct wnode *n) { for (struct wnode *q = n->next; q; q = q->next) im(q, 1); }
static int has_da(const struct whas *H, struct wnode *n) { s_anfi = 0; return match_simple(H->s, n); }
/* sin su etiqueta, su id o sus clases no puede dar; y si luego se las ponen, ya se marca por el nombre */
static int has_puede(const struct wsimple *s, struct wnode *n)
{
    if ((s->tag && s->tag != n->tag) || (s->name && (!n->name || !wu_streq(s->name, n->name)))) return 0;
    if (s->id) { const char *v = wd_attr(n, "id"); if (!v || !wu_streq(v, s->id)) return 0; }
    if (s->ncls) { uint64_t m = 0; for (int i = 0; i < s->ncls; i++) m |= cls_bits152(s->cls[i], wu_strlen(s->cls[i])); if ((node_bloom152(n) & m) != m) return 0; }
    return 1;
}
static void has_apunta(struct wcss *c, struct wincr *I, int h, struct wnode *n)
{
    if (n->type != WN_ELEM || c->inc_todo || !has_puede(I->hs[h].s, n)) return;
    if (++I->obra > 300000) { c->inc_todo = 7; return; }
    uint32_t x = ((uint32_t)((uintptr_t)n >> 4) * 2654435761u ^ (uint32_t)h * 0x9E3779B1u) >> 11 & (IP_N * 2 - 1);
    for (; I->tab[x]; x = (x + 1) & (IP_N * 2 - 1)) { const struct wihp *q = &I->pen[I->tab[x] - 1]; if (q->n == n && q->h == h) return; }
    if (I->npen >= IP_N) { c->inc_todo = 14; return; }
    I->pen[I->npen].n = n; I->pen[I->npen].h = (uint16_t)h; I->pen[I->npen].antes = (uint8_t)has_da(&I->hs[h], n); I->tab[x] = (uint16_t)++I->npen;
}
/* un cambio en lo que hay en n (o en n) que tiene que ver con los nombres b: que :has() puede cambiar? Se apunta lo que daban */
static void has_mira(struct wcss *c, struct wnode *n, const uint32_t *b, int raro)
{
    struct wincr *I = c->inc; cbloom_new_gen152();
    for (int h = 0; h < I->nhs && !c->inc_todo; h++) {
        const struct whas *H = &I->hs[h]; if (!((H->raro && raro) || (H->b[0] & b[0]) || (H->b[1] & b[1]) || (H->b[2] & b[2]) || (H->b[3] & b[3]))) continue;
        for (struct wnode *q = n; q; q = q->parent) { has_apunta(c, I, h, q); if (H->herm) for (struct wnode *a = q->prev; a; a = a->prev) has_apunta(c, I, h, a); }
    }
}
/* al empezar la pasada: los que ahora dan otra cosa */
static void has_acaba(struct wcss *c)
{
    struct wincr *I = c->inc; if (!I || (!I->npen && !I->obra)) return;
    cbloom_new_gen152();
    for (int i = 0; i < I->npen && !c->inc_todo; i++) {
        struct wihp *q = &I->pen[i]; const struct whas *H = &I->hs[q->h]; if (!(q->n->flags & WNF_INDOC) || has_da(H, q->n) == q->antes) continue;
        im(q->n, H->dentro != 0); if (H->dentro == 2) im_sigue(q->n);
    }
    I->npen = 0; I->obra = 0; memset(I->tab, 0, sizeof I->tab);
}
static void im_nombre(struct wcss *c, struct wnode *n, char k, const char *s, uint32_t l)
{
    const struct wincr *I = c->inc; if (!l) return;
    if (ib_hay(I->desc, k, s, l)) im(n, 1);
    if (I->hay_herm && ib_hay(I->herm, k, s, l)) im_sigue(n);
    if (I->nhs) { uint32_t b[4] = { 0, 0, 0, 0 }, h = h7(k, s, l); b[h >> 5] |= 1u << (h & 31); has_mira(c, n, b, 0); }
}
static int palabra_en(const char *v, const char *s, uint32_t l)
{
    for (const char *p = v; p && *p;) { while (wu_isspace(*p)) p++; const char *z = p; while (*z && !wu_isspace(*z)) z++; if ((uint32_t)(z - p) == l && !memcmp(p, s, l)) return 1; p = z; }
    return 0;
}
static void im_clases(struct wcss *c, struct wnode *n, const char *a, const char *b)     /* las que estan en a y no en b */
{
    for (const char *p = a; p && *p;) { while (wu_isspace(*p)) p++; const char *z = p; while (*z && !wu_isspace(*z)) z++; if (z > p && !palabra_en(b, p, (uint32_t)(z - p))) im_nombre(c, n, '.', p, (uint32_t)(z - p)); p = z; }
}
static void has_filtro(struct wnode *r, uint32_t *b, int *q)              /* los nombres de todo lo de dentro de r */
{
    if (r->type != WN_ELEM) return;
    if (++*q > 600) { b[0] = b[1] = b[2] = b[3] = ~0u; return; }
    char t[8]; t[0] = 't'; int k = wu_itoa(r->tag, t + 1); t[k + 1] = 0; if (r->tag) h7_pon(b, 't', t); else h7_pon(b, 'n', r->name);
    for (const struct wattr *a = r->attrs; a; a = a->next) {
        h7_pon(b, '[', a->name);
        if (wu_streq(a->name, "id")) h7_pon(b, '#', a->val);
        else if (wu_streq(a->name, "class")) for (const char *p = a->val; p && *p;) { while (wu_isspace(*p)) p++; const char *z = p; while (*z && !wu_isspace(*z)) z++; if (z > p) { uint32_t h = h7('.', p, (uint32_t)(z - p)); b[h >> 5] |= 1u << (h & 31); } p = z; }
    }
    for (struct wnode *h = r->first; h; h = h->next) has_filtro(h, b, q);
}
/* va a cambiar el estado de n (:hover, :focus...): a quien le importa. Se llama ANTES de cambiarlo, por los :has() */
void wc_estado(struct wcss *c, struct wnode *n, uint32_t pf, uint32_t es)
{
    if (!c || !c->inc || !c->inc_listo || c->inc_todo || !n || n->type != WN_ELEM || !(n->flags & WNF_INDOC)) return;
    const struct wincr *I = c->inc; if (I->es_todo) { im(n, 1); im_sigue(n); }
    cbloom_new_gen152();
    for (int i = 0; i < I->nes; i++) {
        const struct wies *e = &I->es[i]; if (!((e->s->pseudo & pf) | (e->s->estado & es)) || !has_puede(e->s, n)) continue;
        im(n, e->donde == 1); if (e->donde == 2) im_sigue(n);
    }
    if (n->shadow) im(n, 1);
    if (I->nhs) { uint32_t b[4] = { 0, 0, 0, 0 }; has_mira(c, n, b, 1); }
}
#define PS_VALORES (PS_INVALID | PS_VALID | PS_VACIO | PS_FUERA | PS_DENTRO | PS_MEDIAS | PS_UINV | PS_UVAL)
void wc_estado_cadena(struct wcss *c, struct wnode *v, struct wnode *n, int que)     /* que: 0 :hover, 1 :active, 2 :focus. v: donde estaba; n: donde va a estar */
{
    uint32_t pf = que == 0 ? PF_HOVER : que == 2 ? PF_FOCUS : 0, es = que == 2 ? PS_FOCO_D | PS_FOCO_V : que == 1 ? PS_ACTIVE : 0;
    for (int k = 0; k < 2; k++) for (struct wnode *a = k ? n : v, *o = k ? v : n; a; a = a->parent) { struct wnode *q = o; while (q && q != a) q = q->parent; if (q && a != v && a != n) break; wc_estado(c, a, pf, es); }
}
/* ha llegado una fuente: solo a quien usa alguna de las de la pagina */
void wc_inc_fuentes(struct wcss *c) { if (c) memset(c->fcache, 0, sizeof c->fcache); if (c && c->inc_listo) for (struct wnode *n = c->d->root; n; n = wd_walk_next(n, 0)) if (n->type == WN_ELEM && n->st && (n->st->wfam || n->st->pse[0] || n->st->pse[1])) im(n, 0); }
/* ---- hojas nuevas: si lo de antes sigue igual y solo hay reglas de mas, basta con los elementos a los que tocan */
static int inc_solo_mas(struct wcss *c)
{
    int j = 0; if (!c->sec1 || !c->sec0 || c->nsec1 >= AMB_N * 2 || c->nsec0 >= AMB_N * 2) return 0;
    uint32_t nuevas[AMB_N / 32]; memset(nuevas, 0, sizeof nuevas);
    for (int i = 0; i < c->nsec1; i++) {
        if (j < c->nsec0 && c->sec1[i].id == c->sec0[j].id && c->sec1[i].raiz == c->sec0[j].raiz && c->sec1[i].tarde == c->sec0[j].tarde) { if (nuevas[c->sec1[i].id >> 5] >> (c->sec1[i].id & 31) & 1) return 0; j++; continue; }
        nuevas[c->sec1[i].id >> 5] |= 1u << (c->sec1[i].id & 31);
    }
    if (j < c->nsec0) return 0;
    for (int i = 0; i < c->nsec0; i++) if (nuevas[c->sec0[i].id >> 5] >> (c->sec0[i].id & 31) & 1) return 0;      /* una de antes, repetida */
    int nn = c->nrules - c->inc_nr; if (nn < 0 || nn > 1500) return 0;
    for (int i = c->inc_nr; i < c->nrules; i++) { const struct wrule *r = c->rules[i]; if (!r->amb || !(nuevas[r->amb >> 5] >> (r->amb & 31) & 1)) return 0; }
    for (int i = 0; i < c->inc_nr; i++) { const struct wrule *r = c->rules[i]; if (r->amb && (nuevas[r->amb >> 5] >> (r->amb & 31) & 1)) return 0; }        /* vuelve una de las quitadas */
    struct wrule **R = &c->rules[c->inc_nr]; cbloom_new_gen152();
    if (nn) for (struct wnode *n = c->d->root; n; n = wd_walk_next(n, 0)) if (n->type == WN_ELEM && !(n->f2 & (F2_E_YO | F2_E_SUB))) {
        struct wnode *raiz = 0; const struct wambr *mapa = 0; int ya = 0;
        for (int i = 0; i < nn; i++) {
            if (!R[i]->sel->parts[0].esp && !has_puede(sel_clave(R[i]->sel, 0), n)) continue;
            if (!ya) { raiz = c->n_amb ? raiz_sombra(n) : 0; mapa = c->n_amb ? amb_en(c, raiz ? raiz : c->d->root) : 0; ya = 1; }
            if (amb_vale(c, R[i], n, raiz, mapa) && casa(R[i]->sel, n)) { im(n, 0); break; }
        }
    }
    return 1;
}
static void inc_guarda(struct wcss *c)                                    /* lo de esta pasada, para la siguiente */
{
    if (!c->sec0) c->sec0 = (struct wsec *)kmalloc(sizeof(struct wsec) * AMB_N * 2);
    if (c->sec0 && c->sec1) { memcpy(c->sec0, c->sec1, sizeof(struct wsec) * (size_t)c->nsec1); c->nsec0 = c->nsec1; }
    c->inc_nr = c->nrules; c->inc_ot = inc_otros(c);
}
static int dentro_hay(const struct wcss *c, const struct wnode *n, int que, int *q)     /* que: 1 algo que cuenta (counter-*), 2 un <slot> */
{
    if (n->type != WN_ELEM) return 0;
    if (++*q > 500) return 1;
    if (que == 1 ? (n->st && ((n->st->cnt & 1) || (c->usa_li && n->st->display == D_LIST_ITEM))) : n->name && wu_streq(n->name, "slot")) return 1;
    for (const struct wnode *h = n->first; h; h = h->next) if (dentro_hay(c, h, que, q)) return 1;
    return 0;
}
static void im_metidos(struct wnode *n) { struct wnode *r = raiz_sombra(n); if (r && r->parent) for (struct wnode *h = r->parent->first; h; h = h->next) im(h, 1); }   /* cambian los <slot> de su arbol: lo que se les mete */
static int attr_de_estado(const char *a)
{
    static const char *const L = "checked selected disabled value type required readonly open min max step multiple placeholder contenteditable href pattern minlength maxlength name form popover indeterminate";
    return k_en(L, a, wu_strlen(a)) >= 0;
}
/* un cambio en el arbol. que: 1 atributo (nom; v0 y v1, lo de antes y lo de ahora), 2 n acaba de entrar, 3 n va a salir, 4 ha cambiado el texto n */
void wc_cambio(struct wcss *c, struct wnode *n, int que, const char *nom, const char *v0, const char *v1)
{
    if (!c || !c->inc || !c->inc_listo || c->inc_todo || !n || !(n->flags & WNF_INDOC)) return;
    const struct wincr *I = c->inc; struct wnode *p = n->parent;
    if (que == 7) { wc_estado(c, n, PF_CHECKED, PS_VALORES); for (struct wnode *q = p; q && q->type == WN_ELEM; q = q->parent) if (q->tag == WT_FORM || q->tag == WT_FIELDSET || q->tag == WT_SELECT) wc_estado(c, q, 0, PS_VALORES); return; }   /* va a cambiar el valor de un campo */
    if (que == 8) { wc_estado_cadena(c, n, (struct wnode *)(uintptr_t)(const void *)v0, 2); return; }                                                     /* el foco pasa de n a v0 */
    if (que == 6) { im(n, 1); return; }                                  /* le han puesto un arbol sombra */
    if (que == 5) {                                                      /* en n va a entrar v0 (un nodo): lo que daban los :has() sin el */
        struct wnode *k = (struct wnode *)(uintptr_t)(const void *)v0; if (!I->nhs || (k->type != WN_ELEM && k->type != WN_TEXT)) return;
        uint32_t b[4] = { 0, 0, 0, 0 }; int q = 0; has_filtro(k, b, &q); has_mira(c, n->last ? n->last : n, b, 1); return;
    }
    if (que == 1) {
        if (nom[0] == '#') return;                                       /* lo de adoptedStyleSheets: se ve en la lista de hojas */
        if (n->type != WN_ELEM) { c->inc_todo = 8; return; }
        if (v0 && v1 && wu_streq(v0, v1)) return;
        if (wu_streq(nom, "slot") || wu_streq(nom, "part") || wu_streq(nom, "exportparts")) im(n, 1);
        if (n->tag == 0 && wu_streq(nom, "name")) im_metidos(n);
        im(n, n->shadow != 0 || ((n->tag == WT_TABLE || n->tag == WT_BODY) && !wu_streq(nom, "style") && !wu_streq(nom, "class")) || wu_streq(nom, "dir") || wu_streq(nom, "lang") || wu_streq(nom, "inert"));
        im_nombre(c, n, '[', nom, wu_strlen(nom));
        if (wu_streq(nom, "class")) { im_clases(c, n, v0, v1); im_clases(c, n, v1, v0); }
        else if (wu_streq(nom, "id")) { if (v0) im_nombre(c, n, '#', v0, wu_strlen(v0)); if (v1) im_nombre(c, n, '#', v1, wu_strlen(v1)); }
        else if (attr_de_estado(nom)) { if (n->tag == WT_FIELDSET || n->tag == WT_SELECT || n->tag == WT_OPTGROUP || n->tag == WT_DETAILS) im(n, 1); wc_estado(c, n, PF_ESTADO, ~0u); if (n->tag == WT_INPUT || n->tag == WT_TEXTAREA || n->tag == WT_SELECT || n->tag == WT_OPTION || n->tag == WT_BUTTON) for (struct wnode *q = p; q && q->type == WN_ELEM; q = q->parent) if (q->tag == WT_FORM || q->tag == WT_SELECT || q->tag == WT_FIELDSET) wc_estado(c, q, 0, ~0u); }
        return;
    }
    if (I->vacio && p) {                                                 /* :empty: el padre se queda vacio, o deja de estarlo */
        struct wnode *q = p->first; if (que == 4 || !q || (q == n && !q->next)) { im(p, 1); if (I->hay_herm) im_sigue(p); }
    }
    if (I->has_raro) { c->inc_todo = 11; return; }
    if (I->nhs && que == 3) { uint32_t b[4] = { 0, 0, 0, 0 }; int q = 0; has_filtro(n, b, &q); has_mira(c, n, b, 1); }
    if (n->type != WN_ELEM) return;
    { int q = 0; if (raiz_sombra(n) && dentro_hay(c, n, 2, &q)) im_metidos(n); q = 0; if (que == 3 && c->usa_cnt && dentro_hay(c, n, 1, &q)) { c->inc_todo = 12; return; } }
    if (que == 2) im(n, 1);
    if (I->prim || I->hay_herm) im_sigue(n);
    if (I->ult || I->ultn) for (struct wnode *q = n->prev; q; q = q->prev) if (q->type == WN_ELEM) { im(q, 1); if (!I->ultn) break; }
}
void wc_inc_no(struct wcss *c) { if (c) c->inc_todo = 13; }                /* la siguiente, entera */
void wc_inc_marca(struct wnode *n, int sub) { im(n, sub); }
/* lo que un hijo ve de su padre, es igual en los dos? */
static int hereda_igual(const struct wstyle *a, const struct wstyle *b)
{
    static struct wstyle x, y; init_style(&x, a); init_style(&y, b);
    return !memcmp(&x, &y, sizeof x) && a->oculto == b->oculto && a->cont_t == b->cont_t;
}
int (*wc_mov_quieto)(void *ud, struct wnode *n);                         /* lo pone web_anim.inc */
static void im_hijos(struct wnode *n, int sub)
{
    for (struct wnode *h = n->first; h; h = h->next) im(h, sub);
    if (n->shadow) for (struct wnode *h = n->shadow->first; h; h = h->next) im(h, sub);
    if (n->name && wu_streq(n->name, "slot")) { struct wnode *r = raiz_sombra(n); if (r && r->parent) for (struct wnode *h = r->parent->first; h; h = h->next) im(h, sub); }   /* lo que se le mete hereda de el */
}
/* n puede quedarse como esta? Si no, 0 y se rehace */
static int inc_salta(struct wcss *c, struct wnode *n)
{
    if (!n->st || (n->f2 & (F2_E_YO | F2_E_SUB)) || (c->d->hay_smil && n->st->en_svg)) return 0;      /* <animate> escribe encima del estilo */
    return !n->mov || (c->anima && wc_mov_quieto && wc_mov_quieto(c->anima_ud, n));   /* con transiciones declaradas pero ninguna en marcha, tambien se salta */
}
static uint32_t inc_otros(const struct wcss *c)                          /* lo que no son reglas ni su lista: ventana, @media, capas, fuentes, @property */
{
    uint32_t h = (uint32_t)c->vw * 31u + (uint32_t)c->vh; int m = c->inc_nmq && c->inc_nmq < c->nmq ? c->inc_nmq : c->nmq; for (int i = 0; i < m; i++) h = h * 16777619u ^ (uint32_t)(c->mq[i].ok != 0);
    return ((h * 16777619u ^ (uint32_t)c->ncapas) * 16777619u ^ (uint32_t)c->nfam << 8 ^ (uint32_t)c->nfont) * 16777619u ^ (uint32_t)((uintptr_t)c->kfs >> 3) ^ (uint32_t)c->npreg;
}
static uint32_t inc_firma(const struct wcss *c)
{
    uint32_t h = (uint32_t)c->nrules * 31u + (uint32_t)c->order; h = h * 16777619u ^ c->amb_firma; h = h * 16777619u ^ (uint32_t)c->vw; h = h * 16777619u ^ (uint32_t)c->vh;
    for (int i = 0; i < c->nmq; i++) h = h * 16777619u ^ (uint32_t)(c->mq[i].ok != 0);
    return h ? h : 1;
}
