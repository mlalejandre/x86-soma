/* SOMA_986_AMBITOS (incluido en web_css.c): a que arbol se aplica cada regla. Las hojas de un arbol sombra valen solo dentro de el (y para su anfitrion,
 * con :host, y para lo que se le mete, con ::slotted); las del documento no entran en los arboles sombra, salvo con ::part. Cada hoja distinta tiene un
 * numero (wrule.amb; 0 = del documento) y cada raiz sombra, un mapa de bits con las suyas, que web_page.c rehace antes de calcular los estilos. */
#define AMB_N 1024
struct wambr { const struct wnode *raiz; uint32_t b[AMB_N / 32]; };
static struct wambr *amb_en(const struct wcss *c, const struct wnode *raiz)
{
    if (!c->ambs) return 0;
    uint32_t h = (uint32_t)((uintptr_t)raiz >> 5) * 2654435761u; struct wambr *t = (struct wambr *)c->ambs;
    for (uint32_t i = 0; i < c->cap_amb; i++) { struct wambr *a = &t[(h + i) & (c->cap_amb - 1)]; if (a->raiz == raiz || !a->raiz) return a; }
    return 0;
}
static int amb_tiene(const struct wcss *c, const struct wnode *raiz, uint32_t id) { const struct wambr *a = amb_en(c, raiz); return a && a->raiz && id < AMB_N && (a->b[id >> 5] >> (id & 31) & 1); }
void wc_amb_vacia(struct wcss *c)
{
    if (!c) return;
    if (c->ambs && c->n_amb) memset(c->ambs, 0, sizeof(struct wambr) * c->cap_amb);
    if (!c->amb_ord) c->amb_ord = (uint16_t *)kmalloc(sizeof(uint16_t) * AMB_N);
    if (c->amb_ord) memset(c->amb_ord, 0, sizeof(uint16_t) * AMB_N);
    memset(c->fcache, 0, sizeof c->fcache); c->n_amb = 0; c->amb_k = 0; c->amb_firma = 2166136261u; c->nsec1 = 0;
}
int wc_amb_viva(const struct wcss *c, uint32_t id) { return c && c->amb_ord && id < AMB_N && c->amb_ord[id]; }
/* reglas de hojas que ya no estan; con quita, las tira (las demas siguen en su orden) */
int wc_amb_muertas(struct wcss *c, int quita)
{
    int n = 0, k = 0;
    /* SOMA_1302_PARONES: cuantas reglas tiene cada hoja, contadas una vez: esto se pregunta en cada pasada, y habia que ir a las ocho o diez mil reglas una a una */
    if (!quita) {
        if (!c->amb_nr) { c->amb_nr = (uint32_t *)kmalloc(sizeof(uint32_t) * AMB_N); c->amb_visto = 0; if (c->amb_nr) memset(c->amb_nr, 0, sizeof(uint32_t) * AMB_N); }
        if (c->amb_nr) {
            for (; c->amb_visto < c->nrules; c->amb_visto++) { const uint32_t a = c->rules[c->amb_visto]->amb; if (a < AMB_N) c->amb_nr[a]++; }
            for (uint32_t i = 1; i < AMB_N; i++) if (c->amb_nr[i] && !wc_amb_viva(c, i)) n += (int)c->amb_nr[i];
            return n;
        }
    } else { c->amb_visto = 0; if (c->amb_nr) memset(c->amb_nr, 0, sizeof(uint32_t) * AMB_N); }
    for (int i = 0; i < c->nrules; i++) { struct wrule *r = c->rules[i]; int m = r->amb && !wc_amb_viva(c, r->amb); n += m; if (quita && !m) c->rules[k++] = r; }
    if (quita) { c->nrules = k; c->val_n = 0; c->indice = 0; c->inc_quita = 1; }
    return n;
}
uint32_t wc_amb_firma(const struct wcss *c) { uint32_t h = c->amb_firma * 31u + (uint32_t)c->nrules; for (int i = 0; i < c->nsec1; i++) h = h * 16777619u ^ (uint32_t)c->sec1[i].id ^ (uint32_t)((uintptr_t)c->sec1[i].raiz >> 4); return h; }      /* SOMA_1298: para que el banco compruebe que no hacia falta volver a mirar las hojas */
/* tarde: hojas adoptadas, que van detras de las del arbol */
void wc_amb_pon(struct wcss *c, const struct wnode *raiz, uint32_t id, int tarde)
{
    if (!c || !id || id >= AMB_N || !c->amb_ord) return;
    if (c->amb_k < 0x7FFE) c->amb_k++;
    if (!c->sec1) c->sec1 = (struct wsec *)kmalloc(sizeof(struct wsec) * AMB_N * 2);
    if (c->sec1 && c->nsec1 < AMB_N * 2) { struct wsec *q = &c->sec1[c->nsec1++]; q->raiz = raiz; q->id = (uint16_t)id; q->tarde = (uint8_t)(tarde != 0); }
    c->amb_firma = ((c->amb_firma ^ id) * 16777619u ^ (uint32_t)((uintptr_t)raiz >> 4)) * 16777619u ^ (uint32_t)tarde;
    c->amb_ord[id] = (uint16_t)(c->amb_k | (tarde ? 0x8000u : 0));       /* si hay dos iguales, vale el sitio de la ultima */
    if (c->n_amb * 2 >= c->cap_amb) {
        uint32_t v = c->cap_amb, k = v ? v * 2 : 64; struct wambr *t = (struct wambr *)kmalloc(sizeof *t * k), *a = (struct wambr *)c->ambs; if (!t) return;
        memset(t, 0, sizeof *t * k); c->ambs = t; c->cap_amb = k; for (uint32_t i = 0; i < v; i++) if (a[i].raiz) *amb_en(c, a[i].raiz) = a[i];
        if (a) kfree(a);
    }
    struct wambr *a = amb_en(c, raiz); if (!a->raiz) { a->raiz = raiz; c->n_amb++; }
    a->b[id >> 5] |= 1u << (id & 31);
}
void wc_amb_act(struct wcss *c, uint32_t id) { if (c) c->amb_act = (uint16_t)id; }    /* de quien son las hojas que se anadan ahora */

/* ---- partes especiales de un selector: :host, ::slotted(x), ::part(p) */
static struct wnode *s_anfi;                                             /* el anfitrion del arbol cuyas reglas se estan mirando */
static const struct wnode *s_ambito;                                    /* :scope en querySelector */
static struct wnode *raiz_sombra(const struct wnode *n) { for (struct wnode *q = n->parent; q; q = q->parent) if (wd_is_shadow_root(q)) return q; return 0; }
static const struct wnode *slot_for(const struct wnode *h, const struct wnode *n);
static int parte_es(const struct wnode *n, const char *quiere)           /* ::part(a b): n tiene las dos */
{
    const char *v = wd_attr(n, "part"); if (!v || !quiere) return 0;
    for (const char *q = quiere; *q;) {
        while (wu_isspace(*q)) q++;
        const char *e = q; while (*e && !wu_isspace(*e)) e++;
        if (e == q) break;
        int hay = 0; for (const char *p = v; *p && !hay;) { while (wu_isspace(*p)) p++; const char *z = p; while (*z && !wu_isspace(*z)) z++; hay = z - p == e - q && z > p && !memcmp(p, q, (size_t)(e - q)); p = z; }
        if (!hay) return 0;
        q = e;
    }
    return 1;
}
/* SOMA_999: el <slot> del arbol de h en el que acaba n: puede ir metido en un <slot> que a su vez va metido en otro (un componente dentro de otro) */
static struct wnode *ranura(const struct wnode *n, const struct wnode *h)
{
    for (int k = 0; k < 12 && n && n->parent && n->parent->shadow; k++) { const struct wnode *z = slot_for(n->parent, n); if (n->parent == h) return (struct wnode *)(uintptr_t)z; n = z; }
    return 0;
}
/* casa el selector con n, contando con que su ultima parte puede hablar de otro nodo */
static int casa(const struct wsel *sel, struct wnode *n)
{
    const struct wsimple *s = &sel->parts[0];
    if (s->esp & ESP_SLOT) { struct wnode *z = n->parent && n->parent->shadow ? ranura(n, s_anfi) : 0; if (!s->arg || !match_from(s->arg, 0, n)) return 0; n = z ? z : (struct wnode *)(uintptr_t)(n->parent && n->parent->shadow ? slot_for(n->parent, n) : 0); if (!n) return 0; }
    else if (s->esp & ESP_PART) { struct wnode *r = raiz_sombra(n); if (!r || !parte_es(n, s->parte)) return 0; n = r->parent; if (!n) return 0; }
    return match_from(sel, 0, n);
}
/* vale la regla para n? raiz: la raiz sombra en la que esta n (0: el documento). Deja s_anfi puesto */
static int amb_vale(const struct wcss *c, const struct wrule *r, struct wnode *n, struct wnode *raiz, const struct wambr *mapa)
{
    int e = r->sel->parts[0].esp;
    if (!e) { s_anfi = raiz ? raiz->parent : 0; return r->origin == 0 || (r->amb ? mapa && mapa->raiz && (mapa->b[r->amb >> 5] >> (r->amb & 31) & 1) : !raiz); }
    if (e & ESP_SLOT) { const struct wnode *q = n; for (int k = 0; k < 12 && q && q->parent && q->parent->shadow; k++) { s_anfi = q->parent; if (amb_tiene(c, s_anfi->shadow, r->amb)) return 1; q = slot_for(q->parent, q); } return 0; }
    if (e & ESP_PART) { if (!raiz) return 0; struct wnode *f = raiz_sombra(raiz->parent); s_anfi = f ? f->parent : 0; return f ? r->amb && amb_tiene(c, f, r->amb) : !r->amb || amb_tiene(c, c->d->root, r->amb); }
    s_anfi = n; return n->shadow && amb_tiene(c, n->shadow, r->amb);     /* :host */
}
/* la parte por la que se busca la regla en el indice */
static const struct wsimple *sel_clave(const struct wsel *sel, int prof)
{
    const struct wsimple *s = &sel->parts[0]; if (s->id || s->ncls || s->tag || prof > 4) return s;
    for (const struct wlist *l = s->lists; l; l = l->next) if (l->mode == 1 && l->count == 1) { const struct wsimple *q = sel_clave(l->hsel[0], prof + 1); if (q->id || q->ncls || q->tag) return q; }   /* :where(.a > b) */
    return s;
}
