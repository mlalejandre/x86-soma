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
#define IH_N 8000                                                      /* SOMA_1339: eran 400, fijas: cnn.com tiene mas, y sin sitio para una cada cosa que entraba en la pagina rehacia los estilos de toda ella (140 ms). Ahora crece */
#define IP_N 4096
struct wihp { struct wnode *n; uint16_t h; uint8_t antes; };            /* lo que daba el :has() h en n antes del primer cambio */
static uint32_t inc_otros(const struct wcss *c);
static struct wambr *amb_en(const struct wcss *c, const struct wnode *raiz);
/* una parte con :hover, :focus, :checked... y a quien llega. SOMA_1298_RATON: k: aquello a lo que la regla da estilo (0: no se sabe acotar);
 * hijo: solo puede ser un hijo directo */
struct wies { const struct wsimple *s, *k; uint8_t donde, hijo; };
#define IE_N 24000                                                      /* SOMA_1298: eran 1200, fijas: IKEA y Filmaffinity tienen mas, y sin sitio para una se rehacia todo lo de dentro en cada movimiento. Ahora crece */
#define IS_N 96
/* SOMA_1038: lo que depende de los hermanos. r: a quien le puede cambiar; q: el hermano de antes que hace falta (0: es por la posicion). cual: 1 solo el siguiente, 2 todos los
 * siguientes, 4 solo el anterior, 8 todos los anteriores. abajo: r no es lo elegido, sino uno de los de arriba */
struct whrm { const struct wsimple *q, *r; uint8_t cual, abajo; const struct wsel *de; /* SOMA_1339: es solo por :nth-child(N of de) */ const struct wsel *x; int jr; /* r es x->parts[jr] */ };
#define IG_N 12000                                                     /* SOMA_1339: eran 700, fijas: con mas, meter o quitar cualquier cosa en <body> rehacia los estilos de toda la pagina. Ahora crece */
struct wincr {
    struct wies *es; int nes, ces; uint8_t es_todo;
    struct whas *hs; int nhs, chs; struct wihp pen[IP_N]; int npen; uint16_t tab[IP_N * 2]; uint32_t obra;
    uint32_t desc[IB_W], herm[IB_W], has[IB_W];                          /* nombres de los que depende lo de dentro, los hermanos siguientes y un :has() */
    uint8_t hay_herm, prim, ult, ultn, vacio, hay_has, has_raro;
    struct wisuj { uint32_t h; int nr, n; const struct wsimple *q[IS_N]; } suj[8]; int isuj;
    struct { const struct wnode *p; uint32_t obra; } her[16];                /* SOMA_1315_NODOS */
    struct whrm *hrm; const struct whrm **E; int nhrm, chrm; uint8_t hrm_todo;      /* E: sitio para elegir de ellas, sin gastar pila */      /* SOMA_1038: un nombre y a que elementos llega desde un antepasado (n < 0: a cualquiera) */
};
static void ib_pon(uint32_t *b, char k, const char *s) { if (!s) return; uint32_t h = (wu_hash(s, wu_strlen(s)) ^ (uint32_t)(unsigned char)k * 0x9E3779B1u) * 2654435761u; h >>= 20; b[h >> 5] |= 1u << (h & 31); }
static int ib_hay(const uint32_t *b, char k, const char *s, uint32_t n) { uint32_t h = (wu_hash(s, n) ^ (uint32_t)(unsigned char)k * 0x9E3779B1u) * 2654435761u; h >>= 20; return b[h >> 5] >> (h & 31) & 1; }
#define PF_ESTADO (PF_LINK | PF_HOVER | PF_FOCUS | PF_CHECKED | PF_DISABLED | PF_ENABLED)
static void inc_sel(struct wincr *I, const struct wsel *s, int donde, int prof);
static int hs_sitio(struct wincr *I)
{
    if (I->nhs < I->chs) return 1;
    int n = I->chs ? I->chs * 2 : 128; if (n > IH_N) return 0;
    struct whas *q = (struct whas *)kmalloc((size_t)n * sizeof *q); if (!q) return 0;
    if (I->hs) { memcpy(q, I->hs, (size_t)I->nhs * sizeof *q); kfree(I->hs); }
    I->hs = q; I->chs = n; return 1;
}
static int es_sitio(struct wincr *I)
{
    if (I->nes < I->ces) return 1;
    int n = I->ces ? I->ces * 2 : 512; if (n > IE_N) return 0;
    struct wies *q = (struct wies *)kmalloc((size_t)n * sizeof *q); if (!q) return 0;
    if (I->es) { memcpy(q, I->es, (size_t)I->nes * sizeof *q); kfree(I->es); }
    I->es = q; I->ces = n; return 1;
}
static const struct wsel *s_inc_x;                                       /* SOMA_1298: la regla de la que se esta apuntando */
static const struct wsimple *inc_sujeto(const struct wsel *x)
{
    if (!x) return 0;
    for (int j = 0; j < x->n; j++) if (x->parts[j].esp) return 0;        /* :host, ::slotted, ::part: lo elegido esta en otro arbol */
    return &x->parts[0];
}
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
        for (const struct wlist *l = q->lists; l; l = l->next) for (int k = 0; k < l->count; k++) { has_nombres(H, l->hsel[k], prof + 1); algo = 1; if (l->mode == 3) { H->raro = 1; if (l->hm && l->hm[k] >= 5) H->herm = 1; } }      /* SOMA_1339: un :has() dentro de otro: el de fuera mira tambien los nombres del de dentro; quien lo lleva esta igualmente por encima de lo que cambia */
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
    if ((s->pseudo & PF_ESTADO) || s->estado) { if (donde == 3) ; else if (es_sitio(I)) { struct wies *e = &I->es[I->nes++]; e->s = s; e->donde = (uint8_t)donde; e->k = donde ? inc_sujeto(s_inc_x) : 0; e->hijo = donde == 1 && s_inc_x && s_inc_x->n > 1 && s == &s_inc_x->parts[1] && s_inc_x->parts[0].comb == '>'; } else I->es_todo = 1; }
    if (prof > 5) { I->has_raro = I->hay_has = 1; return; }
    for (const struct wlist *l = s->lists; l; l = l->next) for (int i = 0; i < l->count; i++) {
        if (l->mode == 3) {
            I->hay_has = 1; if (donde == 3) continue;                       /* lo lleva apuntado el de fuera (has_nombres) */
            struct whas *H = 0; if (I->nhs && I->hs[I->nhs - 1].s == s) H = &I->hs[I->nhs - 1]; else { if (!hs_sitio(I)) { I->has_raro = 1; continue; } H = &I->hs[I->nhs++]; memset(H, 0, sizeof *H); H->s = s; }
            if (donde) H->dentro = 1;
            if (donde == 2) H->dentro = 2;
            if (l->hm && l->hm[i] >= 5) H->herm = 1;
            has_nombres(H, l->hsel[i], 0);
        }
        else inc_sel(I, l->hsel[i], donde, prof + 1);
    }
    if (s->nth_de) {                                                     /* SOMA_1339: :nth-child(2 of .a): le cambia el sitio que un hermano, de antes o de despues, gane o pierda uno de esos nombres (hermanos_nombre). Con estados u otro :has() dentro, todo */
        struct whas H; memset(&H, 0, sizeof H); has_nombres(&H, s->nth_de, 0);
        if (donde == 3 || prof || H.raro) { I->hay_has = 1; inc_sel(I, s->nth_de, 3, prof + 1); I->has_raro = 1; } else { I->hay_herm = 1; inc_sel(I, s->nth_de, 2, prof + 1); }
    }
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
static int hrm_sitio(struct wincr *I)
{
    if (I->nhrm < I->chrm) return 1;
    int n = I->chrm ? I->chrm * 2 : 256; if (n > IG_N) return 0;
    struct whrm *q = (struct whrm *)kmalloc((size_t)n * sizeof *q); const struct whrm **e = q ? (const struct whrm **)kmalloc((size_t)n * sizeof *e) : 0; if (!e) { if (q) kfree(q); return 0; }
    if (I->hrm) { memcpy(q, I->hrm, (size_t)I->nhrm * sizeof *q); kfree(I->hrm); kfree((void *)(uintptr_t)(const void *)I->E); }
    I->hrm = q; I->E = e; I->chrm = n; return 1;
}
static void hrm_pon(struct wincr *I, const struct wsimple *q, const struct wsel *x, int jr, int cual, int abajo)
{
    const struct wsimple *r = &x->parts[jr];
    for (int i = I->nhrm - 1, k = 0; i >= 0 && k < 6; i--, k++) if (I->hrm[i].q == q && I->hrm[i].r == r) { I->hrm[i].cual |= (uint8_t)cual; I->hrm[i].de = 0; return; }
    if (!hrm_sitio(I)) { I->hrm_todo = 1; return; }
    I->hrm[I->nhrm].de = 0; I->hrm[I->nhrm].x = x; I->hrm[I->nhrm].jr = jr; I->hrm[I->nhrm].q = q; I->hrm[I->nhrm].r = r; I->hrm[I->nhrm].cual = (uint8_t)cual; I->hrm[I->nhrm++].abajo = (uint8_t)abajo;
}
static int hrm_posicion(const struct wsimple *q)                         /* de que posicion depende */
{
    uint32_t p = q->pseudo; int d = 0;
    if (p & (PF_FIRST | PF_ONLY)) d |= 1;
    if (p & (PF_LAST | PF_ONLY)) d |= 4;
    if (p & (PF_FIRST_T | PF_LAST_T | PF_ONLY_T | PF_NTH) || q->nth_kind) d |= 2 | 8;
    if (q->nth_de) d |= 15;
    return d;
}
static int hrm_dentro(const struct wsimple *q, int prof)                 /* :is(a + b), :not(:first-child)... */
{
    int d = 0; if (prof > 5) return 15;
    for (const struct wlist *l = q->lists; l; l = l->next) if (l->mode < 3 || l->mode == 7) for (int i = 0; i < l->count; i++) for (int j = 0; l->hsel[i] && j < l->hsel[i]->n; j++) {
        const struct wsimple *s = &l->hsel[i]->parts[j]; if (j ? hrm_posicion(s) || hrm_dentro(s, prof + 1) : 0) d |= 15;
        if (j && (l->hsel[i]->parts[j - 1].comb == '+' || l->hsel[i]->parts[j - 1].comb == '~')) d |= 15;
        if (!j) d |= hrm_posicion(s) | hrm_dentro(s, prof + 1);
    }
    if (q->arg) for (int j = 0; j < q->arg->n; j++) if (j || hrm_posicion(&q->arg->parts[j]) || hrm_dentro(&q->arg->parts[j], prof + 1)) d |= 15;
    return d;
}
static void hrm_apunta(struct wincr *I, const struct wsel *s)
{
    for (int k = 0; k < s->n; k++) {
        const struct wsimple *p = &s->parts[k]; int de_h = k && (s->parts[k - 1].comb == '+' || s->parts[k - 1].comb == '~'), pos = hrm_posicion(p) | hrm_dentro(p, 0);
        if (p->esp && (pos || de_h)) { I->hrm_todo = 1; return; }
        if (pos) { const int antes = I->nhrm; hrm_pon(I, 0, s, k, pos, k > 0); if (I->nhrm > antes && p->nth_de && !(p->pseudo & (PF_FIRST | PF_LAST | PF_ONLY | PF_FIRST_T | PF_LAST_T | PF_ONLY_T)) && !hrm_dentro(p, 0)) I->hrm[antes].de = p->nth_de; }
        if (pos && de_h) hrm_pon(I, 0, s, k - 1, 15, k > 1);     /* a:first-child + b: tambien le puede cambiar a b */
        if (!de_h) continue;
        const int otro = k > 1 && (s->parts[k - 2].comb == '+' || s->parts[k - 2].comb == '~');
        hrm_pon(I, p, s, k - 1, s->parts[k - 1].comb == '+' ? 1 : 2, k > 1);
        if (otro) for (int j = k - 2; j >= 0; j--) { hrm_pon(I, p, s, j, 2, j > 0); if (!j || !(s->parts[j - 1].comb == '+' || s->parts[j - 1].comb == '~')) break; }      /* a + b + c: a tambien cuenta para c */
    }
}
static void inc_libera(struct wincr *I) { if (I->es) kfree(I->es); if (I->hs) kfree(I->hs); if (I->hrm) { kfree(I->hrm); kfree((void *)(uintptr_t)(const void *)I->E); } kfree(I); }
static void inc_prepara(struct wcss *c)
{
    struct wies *es = c->inc ? c->inc->es : 0; const int ces = c->inc ? c->inc->ces : 0;
    if (!c->inc) { c->inc = (struct wincr *)kmalloc(sizeof *c->inc); if (c->inc) { c->inc->hs = 0; c->inc->chs = 0; c->inc->hrm = 0; c->inc->E = 0; c->inc->chrm = 0; } }
    if (!c->inc) return;
    struct whas *hs = c->inc->hs; const int chs = c->inc->chs; struct whrm *hrm = c->inc->hrm; const struct whrm **E = c->inc->E; const int chrm = c->inc->chrm;
    memset(c->inc, 0, sizeof *c->inc); c->inc->es = es; c->inc->ces = ces; c->inc->hs = hs; c->inc->chs = chs; c->inc->hrm = hrm; c->inc->E = E; c->inc->chrm = chrm;
    for (int i = 0; i < c->nrules; i++) if (c->rules[i]->sel) { s_inc_x = c->rules[i]->sel; inc_sel(c->inc, c->rules[i]->sel, 0, 0); hrm_apunta(c->inc, c->rules[i]->sel); }
    s_inc_x = 0;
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
    for (int i = 0; i < s->nattr; i++) if (!attr_da(&s->at[i], wd_attr(n, s->at[i].n))) return 0;      /* SOMA_1339 */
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
/* SOMA_1038: n acaba de entrar o va a salir. Antes se rehacian enteros todos sus hermanos: un <script> metido al principio de <body> era la pagina entera */
static int parte_nombra(const struct wsimple *q, char k, const char *s, uint32_t l, int dentro, int prof);
/* SOMA_1315_NODOS: meter 60.000 elementos de uno en uno en el mismo sitio miraba, por cada uno, a todos sus hermanos. Pasado un tope de miradas en esa tanda se marcan todos los hijos de una
 * vez y no se vuelve a mirar hasta que se rehagan los estilos (los que entren despues ya entran marcados). 0 = ya estan todos marcados */
static uint32_t *her_obra(struct wincr *I, const struct wnode *p) { unsigned h = (unsigned)(((uintptr_t)p >> 4) ^ ((uintptr_t)p >> 10)) & 15u; if (I->her[h].p != p) { I->her[h].p = p; I->her[h].obra = 0; } return &I->her[h].obra; }
#define HER_TOPE 200000u
static int her_todos(struct wincr *I, const struct wnode *p) { return p && *her_obra(I, p) > HER_TOPE; }
static void her_cuenta(struct wincr *I, const struct wnode *p, uint32_t n) { if (!p) return; uint32_t *o = her_obra(I, p); if ((*o += n) > HER_TOPE) for (struct wnode *q = p->first; q; q = q->next) im(q, 1); }
/* SOMA_1339: lo que pide la regla por encima de r. «.tarjeta > div:first-child» no toca a los hijos de <body>, y con dos mil reglas asi, meter un <script> en <body> rehacia los estilos de
 * toda la pagina (cnn.com: 130 ms cada vez). p: el padre de los hermanos. Si luego p, o uno de los de arriba, gana ese nombre, ya se marca por el nombre */
static int hrm_arriba(const struct whrm *h, struct wnode *p)
{
    if (h->jr + 1 >= h->x->n) return 1;
    const struct wsimple *q = &h->x->parts[h->jr + 1]; const uint8_t cb = h->x->parts[h->jr].comb;
    if (q->esp || cb == '+' || cb == '~' || !p || p->type != WN_ELEM) return 1;
    if (cb == '>') return has_puede(q, p);
    for (; p && p->type == WN_ELEM; p = p->parent) if (has_puede(q, p)) return 1;
    return 0;
}
static uint32_t hrm_marca(struct wnode *n, const struct whrm **E, int ne, int atras)
{
    int cerca = 1, gasto = 0; uint32_t vis = 0;
    for (struct wnode *f = atras ? n->prev : n->next; f; f = atras ? f->prev : f->next) {
        vis++; if (f->type != WN_ELEM) continue;
        if (!(f->f2 & F2_E_SUB)) { if ((gasto += ne) > 6000) im(f, 1); else for (int i = 0; i < ne; i++) if ((E[i]->cual & (atras ? (cerca ? 12 : 8) : (cerca ? 3 : 2))) && has_puede(E[i]->r, f)) { im(f, E[i]->abajo); if (E[i]->abajo) break; } }
        cerca = 0;
    }
    return vis;
}
static void hermanos(struct wcss *c, struct wnode *n)
{
    struct wincr *I = c->inc; if (her_todos(I, n->parent)) return;
    if (I->hrm_todo) { uint32_t v = 0; im_sigue(n); for (struct wnode *q = n->prev; q; q = q->prev, v++) im(q, 1); her_cuenta(I, n->parent, v); return; }
    const struct whrm **E = I->E; int ne = 0; cbloom_new_gen152();
    struct wnode *a = n->prev; while (a && a->type != WN_ELEM) a = a->prev;
    for (int i = 0; i < I->nhrm; i++) { const struct whrm *h = &I->hrm[i]; if (h->de && !match_from(h->de, 0, n)) continue;      /* SOMA_1339: :nth-child(2 of .a) solo cuenta a los .a: si este no lo es, no le cambia el sitio a nadie */
        if ((!h->q || has_puede(h->q, n) || (a && has_puede(h->q, a))) && hrm_arriba(h, n->parent)) E[ne++] = h; }
    if (ne) { uint32_t v = hrm_marca(n, E, ne, 0); her_cuenta(I, n->parent, v + hrm_marca(n, E, ne, 1)); }
}
static void hermanos_nombre(struct wcss *c, struct wnode *n, char k, const char *s, uint32_t l)      /* n gana o pierde un nombre: a quien, de los que van detras */
{
    struct wincr *I = c->inc; if (her_todos(I, n->parent)) return;
    if (I->hrm_todo) { im_sigue(n); return; }
    const struct whrm **E = I->E; int ne = 0, atras = 0; for (int i = 0; i < I->nhrm; i++) { const struct whrm *h = &I->hrm[i]; if ((h->q ? parte_nombra(h->q, k, s, l, 1, 0) != 0 : h->cual == 15) && hrm_arriba(h, n->parent)) { E[ne++] = h; atras |= !h->q; } }
    cbloom_new_gen152(); if (ne) { uint32_t v = hrm_marca(n, E, ne, 0); her_cuenta(I, n->parent, v + (atras ? hrm_marca(n, E, ne, 1) : 0)); }
}
/* un cambio en lo que hay en n (o en n) que tiene que ver con los nombres b: que :has() puede cambiar? Se apunta lo que daban */
/* SOMA_1339: con un solo nombre (l), se confirma que ese :has() lo nombra: el filtro es de 128 cajones y con mil reglas casi cualquier nombre coincide con alguna. En cnn.com, cada
 * data-loquesea que ponia un script evaluaba novecientos :has() para nada, dos veces */
static void has_mira(struct wcss *c, struct wnode *n, const uint32_t *b, int raro, char k, const char *s, uint32_t l)
{
    struct wincr *I = c->inc; cbloom_new_gen152();
    for (int h = 0; h < I->nhs && !c->inc_todo; h++) {
        const struct whas *H = &I->hs[h]; if (l) { if (!((H->b[0] & b[0]) || (H->b[1] & b[1]) || (H->b[2] & b[2]) || (H->b[3] & b[3])) || !parte_nombra(H->s, k, s, l, 0, 0)) continue; } else if (!((H->raro && raro) || (H->b[0] & b[0]) || (H->b[1] & b[1]) || (H->b[2] & b[2]) || (H->b[3] & b[3]))) continue;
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
/* SOMA_1038: al poner una clase en <body> (o en cualquiera con mucho dentro) se rehacian los estilos de todo lo que cuelga de el. Ahora solo los de quien puede ser lo elegido
 * por alguna regla que nombra esa clase mas arriba: ".oscuro .boton a" solo mira los <a>. -1: no se sabe acotar */
static const char *s_at0, *s_at1;                                         /* con '[', lo que valia el atributo y lo que vale */
static int parte_nombra(const struct wsimple *q, char k, const char *s, uint32_t l, int dentro, int prof)
{
    if (prof > 6) return -1;
    if (dentro) {
        if (k == '#' && q->id && wu_strneq(q->id, s, l) && !q->id[l]) return 1;
        if (k == '.') for (int i = 0; i < q->ncls; i++) if (wu_strneq(q->cls[i], s, l) && !q->cls[i][l]) return 1;
        if (k == '[') for (int i = 0; i < q->nattr; i++) if (wu_strneq(q->at[i].n, s, l) && !q->at[i].n[l] && attr_da(&q->at[i], s_at0) != attr_da(&q->at[i], s_at1)) return 1;      /* [class*="x"] que daba lo mismo antes: nada */
    }
    for (const struct wlist *x = q->lists; x; x = x->next) for (int i = 0; i < x->count; i++) for (int j = 0; x->hsel[i] && j < x->hsel[i]->n; j++) { int v = parte_nombra(&x->hsel[i]->parts[j], k, s, l, 1, prof + 1); if (v) return x->mode == 7 ? -1 : v; }
    const struct wsel *o[2] = { q->arg, q->nth_de }; for (int i = 0; i < 2; i++) for (int j = 0; o[i] && j < o[i]->n; j++) if (parte_nombra(&o[i]->parts[j], k, s, l, 1, prof + 1)) return -1;
    return 0;
}
static const struct wisuj *sujetos(struct wcss *c, char k, const char *s, uint32_t l)
{
    struct wincr *I = c->inc; uint32_t h = (wu_hash(s, l) ^ (uint32_t)(unsigned char)k * 0x9E3779B1u) | 1u;
    if (k == '[') h = 0;                                                  /* depende de los valores: no se guarda */
    else for (int i = 0; i < 8; i++) if (I->suj[i].h == h && I->suj[i].nr == c->nrules) return &I->suj[i];
    struct wisuj *J = &I->suj[I->isuj++ & 7]; J->h = h; J->nr = c->nrules; J->n = 0;
    for (int i = 0; i < c->nrules; i++) {
        const struct wsel *x = c->rules[i]->sel; if (!x) continue;
        int v = 0; for (int j = 0; j < x->n && !v; j++) v = parte_nombra(&x->parts[j], k, s, l, j > 0, 0);
        if (!v) continue;
        const struct wsimple *q = sel_clave(x, 0); int raro = v < 0 || J->n >= IS_N || !(q->id || q->ncls || q->tag || q->name); for (int j = 0; j < x->n; j++) if (x->parts[j].esp) raro = 1;
        if (raro) { J->n = -1; return J; }
        J->q[J->n++] = q;
    }
    return J;
}
static void im_dentro(struct wcss *c, struct wnode *n, char k, const char *s, uint32_t l)
{
    int cuantos = 0; if (!n->shadow) for (struct wnode *q = n->first; q && cuantos < 150; q = wd_walk_next(q, n)) cuantos++;
    if (cuantos < 150) { im(n, 1); return; }                             /* poco: no merece la pena mirar las reglas */
    const struct wisuj *J = sujetos(c, k, s, l); if (J->n < 0) { im(n, 1); return; }
    im(n, 0); if (!J->n) return;
    cbloom_new_gen152();
    for (struct wnode *q = n->first; q; q = wd_walk_next(q, n)) if (q->type == WN_ELEM && !(q->f2 & (F2_E_YO | F2_E_SUB))) for (int i = 0; i < J->n; i++) if (has_puede(J->q[i], q)) { im(q, 0); break; }
}
static void im_nombre(struct wcss *c, struct wnode *n, char k, const char *s, uint32_t l)
{
    const struct wincr *I = c->inc; if (!l) return;
    if (ib_hay(I->desc, k, s, l)) im_dentro(c, n, k, s, l);
    if (I->hay_herm && ib_hay(I->herm, k, s, l)) hermanos_nombre(c, n, k, s, l);
    if (I->nhs) { uint32_t b[4] = { 0, 0, 0, 0 }, h = h7(k, s, l); b[h >> 5] |= 1u << (h & 31); has_mira(c, n, b, 0, k, s, l); }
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
/* SOMA_1298_RATON: los de dentro de n a los que alguna de esas reglas puede dar estilo. Antes, pasar el raton por una caja grande con una regla ".caja:hover .x" rehacia los estilos
 * de todo lo que tuviera dentro: en Wikipedia, 2500 por movimiento; en IKEA, 4000 (50 ms) */
#define IK_N 120
struct wikl { const struct wsimple *k[IK_N]; int n, todo; };
static void ik_pon(struct wikl *K, const struct wsimple *k) { if (!k || K->n >= IK_N) { K->todo = 1; return; } for (int i = 0; i < K->n; i++) if (K->k[i] == k) return; K->k[K->n++] = k; }
/* puede ser q lo que dice s? Por lo que no cambia con los estados: etiqueta, id, clases, atributos y las listas de :is(). Si luego le ponen una clase o un atributo, ya se marca por el nombre */
static int suj_puede(const struct wsimple *s, struct wnode *q, int prof)
{
    if (!has_puede(s, q)) return 0;
    for (int i = 0; i < s->nattr; i++) if (!attr_match(&s->at[i], q)) return 0;
    for (const struct wlist *l = s->lists; l && prof < 5; l = l->next) if (l->mode == 1 && l->count) { int v = 0; for (int i = 0; i < l->count && !v; i++) v = !l->hsel[i] || suj_puede(&l->hsel[i]->parts[0], q, prof + 1); if (!v) return 0; }
    return 1;
}
/* y encaja n con s sin contar el estado que va a cambiar? ".a[abierto]:hover" no cambia nada si n no tiene [abierto] */
static int est_puede(const struct wsimple *s, struct wnode *n, uint32_t pf, uint32_t es)
{
    if (!has_puede(s, n)) return 0;
    if (s->esp || s->nth_kind || s->nth_de) return 1;
    struct wsimple t = *s; t.pseudo &= ~pf; t.estado &= ~es; t.lists = 0; t.arg = 0; return match_simple(&t, n);
}
static void ik_mira(const struct wikl *K, struct wnode *q) { if (q->type == WN_ELEM && !(q->f2 & (F2_E_YO | F2_E_SUB))) for (int i = 0; i < K->n; i++) if (suj_puede(K->k[i], q, 0)) { im(q, 0); return; } }
static void ik_dentro(const struct wikl *K, struct wnode *n) { if (K->n) for (struct wnode *q = n->first; q; q = wd_walk_next(q, n)) ik_mira(K, q); }
/* va a cambiar el estado de n (:hover, :focus...): a quien le importa. Se llama ANTES de cambiarlo, por los :has(). 1: puede cambiar algo; 0: nada; -1: no se sabe (se hara la pasada entera) */
int wc_estado(struct wcss *c, struct wnode *n, uint32_t pf, uint32_t es)
{
    if (!c || !c->inc || !c->inc_listo || c->inc_todo || !n || n->type != WN_ELEM || !(n->flags & WNF_INDOC)) return -1;
    const struct wincr *I = c->inc; int algo = 0; if (I->es_todo) { im(n, 1); im_sigue(n); algo = 1; }
    cbloom_new_gen152();
    struct wikl D, H, S; D.n = D.todo = H.n = H.todo = S.n = S.todo = 0;      /* dentro, hijos, hermanos de detras */
    for (int i = 0; i < I->nes; i++) {
        const struct wies *e = &I->es[i]; if (!((e->s->pseudo & pf) | (e->s->estado & es)) || !est_puede(e->s, n, pf, es)) continue;
        algo = 1; if (!e->donde) im(n, 0); else ik_pon(e->donde == 2 ? &S : e->hijo && e->k ? &H : &D, e->k);
    }
    if (D.todo) im(n, 1); else ik_dentro(&D, n);
    if (H.todo) im(n, 1); else if (H.n) for (struct wnode *q = n->first; q; q = q->next) ik_mira(&H, q);
    if (S.todo) im_sigue(n); else if (S.n) for (struct wnode *q = n->next; q; q = q->next) { ik_mira(&S, q); ik_dentro(&S, q); }
    if (n->shadow) { im(n, 1); algo = 1; }
    if (I->nhs) { uint32_t b[4] = { 0, 0, 0, 0 }; has_mira(c, n, b, 1, 0, 0, 0); if (I->npen || I->obra || c->inc_todo) algo = 1; }
    return algo;
}
#define PS_VALORES (PS_INVALID | PS_VALID | PS_VACIO | PS_FUERA | PS_DENTRO | PS_MEDIAS | PS_UINV | PS_UVAL)
int wc_estado_cadena(struct wcss *c, struct wnode *v, struct wnode *n, int que)     /* que: 0 :hover, 1 :active, 2 :focus. v: donde estaba; n: donde va a estar */
{
    uint32_t pf = que == 0 ? PF_HOVER : que == 2 ? PF_FOCUS : 0, es = que == 2 ? PS_FOCO_D | PS_FOCO_V : que == 1 ? PS_ACTIVE : 0; int algo = 0;
    for (int k = 0; k < 2; k++) for (struct wnode *a = k ? n : v, *o = k ? v : n; a; a = a->parent) { struct wnode *q = o; while (q && q != a) q = q->parent; if (q && a != v && a != n) break; int r = a->type == WN_ELEM ? wc_estado(c, a, pf, es) : 0; if (r) algo = r < 0 || algo < 0 ? -1 : 1; }
    return algo;
}
/* ha llegado una fuente. SOMA_1038: lo unico que cambia en los estilos es con que cara se escribe: se busca otra vez y ya esta (antes se rehacian enteros los de casi toda la pagina, por cada fuente) */
static void partes_fuentes(struct wcss *c);
void wc_inc_fuentes(struct wcss *c)
{
    if (!c) return;
    memset(c->fcache, 0, sizeof c->fcache); if (!c->inc_listo) return;
    for (struct wnode *n = c->d->root; n; n = wd_walk_next(n, 0)) if (n->type == WN_ELEM && n->st) { font_resolve(c, n->st); for (int k = 0; k < 3; k++) if (n->st->pse[k] && n->st->pse[k]->st) font_resolve(c, n->st->pse[k]->st); }
    partes_fuentes(c);
}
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
        uint32_t b[4] = { 0, 0, 0, 0 }; int q = 0; has_filtro(k, b, &q); has_mira(c, n->last ? n->last : n, b, 1, 0, 0, 0); return;
    }
    if (que == 1) {
        if (nom[0] == '#') return;                                       /* lo de adoptedStyleSheets: se ve en la lista de hojas */
        if (n->type != WN_ELEM) { c->inc_todo = 8; return; }
        if (v0 && v1 && wu_streq(v0, v1)) return;
        if (wu_streq(nom, "slot") || wu_streq(nom, "part") || wu_streq(nom, "exportparts")) im(n, 1);
        if (n->tag == 0 && wu_streq(nom, "name")) im_metidos(n);
        im(n, n->shadow != 0 || ((n->tag == WT_TABLE || n->tag == WT_BODY) && !wu_streq(nom, "style") && !wu_streq(nom, "class")) || wu_streq(nom, "dir") || wu_streq(nom, "lang") || wu_streq(nom, "inert"));
        s_at0 = v0; s_at1 = v1; im_nombre(c, n, '[', nom, wu_strlen(nom));
        if (wu_streq(nom, "class")) { im_clases(c, n, v0, v1); im_clases(c, n, v1, v0); }
        else if (wu_streq(nom, "id")) { if (v0) im_nombre(c, n, '#', v0, wu_strlen(v0)); if (v1) im_nombre(c, n, '#', v1, wu_strlen(v1)); }
        else if (attr_de_estado(nom)) { if (n->tag == WT_FIELDSET || n->tag == WT_SELECT || n->tag == WT_OPTGROUP || n->tag == WT_DETAILS) im(n, 1); wc_estado(c, n, PF_ESTADO, ~0u); if (n->tag == WT_INPUT || n->tag == WT_TEXTAREA || n->tag == WT_SELECT || n->tag == WT_OPTION || n->tag == WT_BUTTON) for (struct wnode *q = p; q && q->type == WN_ELEM; q = q->parent) if (q->tag == WT_FORM || q->tag == WT_SELECT || q->tag == WT_FIELDSET) wc_estado(c, q, 0, ~0u); }
        return;
    }
    if (I->vacio && p) {                                                 /* :empty: el padre se queda vacio, o deja de estarlo */
        struct wnode *q = p->first; if (que == 4 || !q || (q == n && !q->next)) { im(p, 1); if (I->hay_herm) im_sigue(p); }
    }
    if (I->has_raro) { c->inc_todo = 11; return; }
    if (I->nhs && que == 3) { uint32_t b[4] = { 0, 0, 0, 0 }; int q = 0; has_filtro(n, b, &q); has_mira(c, n, b, 1, 0, 0, 0); }
    if (n->type != WN_ELEM) return;
    { int q = 0; if (raiz_sombra(n) && dentro_hay(c, n, 2, &q)) im_metidos(n); }
    if (que == 2) im(n, 1);
    if (I->prim || I->hay_herm || I->ult || I->ultn) hermanos(c, n);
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
