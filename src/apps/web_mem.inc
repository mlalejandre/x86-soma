/* SOMA_980_MEMORIA: devolver la memoria de lo que ya no esta en la pagina. Incluido en web_html.c.
 * Antes, cada texto, atributo, nodo y estilo se quedaba hasta cambiar de pagina: un chat de una tarde la llenaba. Ahora:
 *  - los textos y los valores de los atributos salen de bloques propios (wd_cad) y al cambiarlos se apuntan (wd_cad_tira);
 *  - los nodos sueltos (d->sue) se liberan si ningun script los tiene (n->js, que quita el recolector) ni los usa el navegador (en_uso);
 *  - los estilos, al salir su nodo del documento.
 * Nada se libera sobre la marcha: solo en wd_recicla, que se llama entre tareas y con la maquetacion al dia, cuando nadie guarda punteros a medias. Los
 * nodos y los estilos reciclados siguen siendo nodos y estilos: un puntero olvidado veria otro nodo, nunca otra cosa. */
#define CAD_N 14
static const uint16_t CAD_T[CAD_N] = { 16, 32, 48, 64, 96, 128, 192, 256, 384, 512, 1024, 2048, 4096, 8192 };
#define CAD_BLQ 65536u
struct wcadb { char *p; uint32_t n; int cls; };                          /* cls: -1 = un solo texto, grande */
static struct wcadb *cad_en(const struct wdoc *d, const char *s)
{
    int lo = 0, hi = d->ncad; while (lo < hi) { int m = (lo + hi) / 2; struct wcadb *b = &d->cad[m]; if (s < b->p) hi = m; else if (s >= b->p + b->n) lo = m + 1; else return b; }
    return 0;
}
static char *cad_bloque(struct wdoc *d, uint32_t n, int cls)
{
    if (d->ncad >= d->capcad) { int c = d->capcad ? d->capcad * 2 : 64; struct wcadb *q = (struct wcadb *)kmalloc((size_t)c * sizeof *q); if (!q) return 0; if (d->cad) { memcpy(q, d->cad, (size_t)d->ncad * sizeof *q); kfree(d->cad); } d->cad = q; d->capcad = c; }
    if (d->ar.limit && d->cad_b + n > d->ar.limit) return 0;
    char *p = (char *)kmalloc(n); if (!p) return 0;
    int i = d->ncad++; while (i > 0 && d->cad[i - 1].p > p) { d->cad[i] = d->cad[i - 1]; i--; }
    d->cad[i].p = p; d->cad[i].n = n; d->cad[i].cls = cls; d->cad_b += n; return p;
}
const char *wd_cad(struct wdoc *d, const char *s, uint32_t n)
{
    char *p = 0; int c = 0; while (c < CAD_N && CAD_T[c] < n + 1) c++;
    if (c == CAD_N) p = cad_bloque(d, n + 1, -1);
    else {
        if (!d->cadl[c]) { char *b = cad_bloque(d, CAD_BLQ, c); if (b) for (uint32_t i = 0; i + CAD_T[c] <= CAD_BLQ; i += CAD_T[c]) { *(void **)(void *)(b + i) = d->cadl[c]; d->cadl[c] = b + i; } }
        p = (char *)d->cadl[c]; if (p) ABRE(p, CAD_T[c]);
        if (p) d->cadl[c] = *(void **)(void *)p;
    }
    if (!p) return wa_strndup(&d->ar, s, n);
    memcpy(p, s, n); p[n] = 0; return p;
}
static int tira(struct wdoc *d, int que, const void *p)                  /* 0 textos, 1 estilos, 2 nodos sueltos */
{
    struct wtira *t = &d->tira[que];
    if (t->n >= t->cap) { uint32_t c = t->cap ? t->cap * 2 : 256; const void **q = (const void **)kmalloc((size_t)c * sizeof *q); if (!q) return 0; if (t->p) { memcpy(q, t->p, t->n * sizeof *q); kfree(t->p); } t->p = q; t->cap = c; }
    t->p[t->n++] = p; return 1;
}
/* SOMA_1299_IMAGENES: si s es el principio de un texto largo guardado aparte (el src de una imagen incrustada), lo que mide, sin recorrerlo; 0 si no lo es. wd_cad_sueltas sube
 * al devolver uno de esos: hasta entonces, la misma direccion de memoria es el mismo texto */
uint32_t wd_cad_sueltas = 1;
uint32_t wd_cad_largo(const struct wdoc *d, const char *s) { const struct wcadb *b = d ? cad_en((struct wdoc *)(uintptr_t)(const void *)d, s) : 0; return b && b->cls < 0 && b->p == s ? b->n - 1 : 0; }
void wd_cad_tira(struct wdoc *d, const char *s) { if (d && s && cad_en(d, s)) { (void)tira(d, 0, s); d->tira_b += wu_strlen(s); } }
/* lo escrito en un campo; s = 0: nada */
uint32_t wd_valor_n;                                                     /* SOMA_1317: cuantas veces se ha escrito en un campo */
void wd_valor(struct wdoc *d, struct wnode *n, const char *s, uint32_t len) { wd_valor_n++; const char *v = s ? wd_cad(d, s, len) : 0; if (s && !v) return; wd_cad_tira(d, n->value); n->value = v; }
/* nombres de elementos y atributos: siempre el mismo texto */
static const char *atomo(struct wdoc *d, const char *s, uint32_t n)
{
    uint32_t h = wu_hash(s, n) & 255; struct wat { struct wat *sig; uint32_t n; char t[]; } **k = (struct wat **)(void *)&d->atomos[h];
    for (struct wat *q = *k; q; q = q->sig) if (q->n == n && !memcmp(q->t, s, n)) return q->t;
    struct wat *q = (struct wat *)wa_alloc(&d->ar, (uint32_t)sizeof *q + n + 1); if (!q) return 0;
    q->n = n; memcpy(q->t, s, n); q->t[n] = 0; q->sig = *k; *k = q; return q->t;
}
/* s_docs: los abiertos: para saber de quien es un nodo que se quita */
static struct wdoc *doc_de(const struct wnode *n) { while (n && n->parent) n = n->parent; for (struct wdoc *d = s_docs; d; d = d->sigd) if (d->root == n) return d; return 0; }
static void estilos_tira(struct wdoc *d, struct wnode *n)               /* n y lo de dentro ya no estan en el documento */
{
    for (struct wnode *c = n; c;) {
        if (c->type == WN_ELEM && c->st && !c->mov) { if (tira(d, 1, c->st)) c->st = 0; }
        if (c->type == WN_ELEM && c->shadow) estilos_tira(d, c->shadow);
        if (c->first) { c = c->first; continue; }
        while (c && c != n && !c->next) c = c->parent;
        if (!c || c == n) break;
        c = c->next;
    }
}
static struct wnode *raiz_de(struct wnode *n) { while (n->parent) n = n->parent; return n; }
void wd_protege(struct wdoc *d, const struct wnode *n) { if (n) raiz_de((struct wnode *)(uintptr_t)n)->guarda = d->vuelta; }
/* 1 si el arbol suelto n no lo tiene nadie */
static int libre(const struct wdoc *d, const struct wnode *n)
{
    if (n->guarda == d->vuelta) return 0;
    for (const struct wnode *c = n; c;) {
        if (c->js || c->mov || (c->type == WN_ELEM && (c->tag == WT_STYLE || c->tag == WT_LINK || c->tag == WT_SCRIPT || c->tag == WT_CANVAS || c->tag == WT_IFRAME || c->tag == WT_VIDEO || c->tag == WT_AUDIO || c->tag == WT_OBJECT || c->tag == WT_EMBED || c->tag == WT_TITLE))) return 0;
        if (c->type == WN_ELEM && c->shadow && !libre(d, c->shadow)) return 0;
        if (c->first) { c = c->first; continue; }
        while (c && c != n && !c->next) c = c->parent;
        if (!c || c == n) break;
        c = c->next;
    }
    return 1;
}
static void suelta(struct wdoc *d, struct wnode *n)                      /* n y lo de dentro, a la lista de nodos libres */
{
    if (n->shadow) { suelta(d, n->shadow); n->shadow = 0; }
    for (struct wnode *c = n->first, *s; c; c = s) { s = c->next; suelta(d, c); }
    for (struct wattr *a = n->attrs, *s; a; a = s) { s = a->next; if (cad_en(d, a->val)) (void)tira(d, 0, a->val); a->next = d->atrs; d->atrs = a; }
    if (n->type != WN_ELEM && cad_en(d, n->name)) (void)tira(d, 0, n->name);
    if (n->value && cad_en(d, n->value)) (void)tira(d, 0, n->value);
    if (n->st) (void)tira(d, 1, n->st);
    memset(n, 0, sizeof *n); n->next = d->libres; d->libres = n; VETA(n, sizeof *n); if (d->nodes) d->nodes--;
}
int wd_por_reciclar(const struct wdoc *d) { if (YA) return d->tira[0].n || d->tira[1].n || d->tira[2].n;
    return d->tira_b > (256u << 10) || d->tira[0].n > 4000 || d->tira[1].n > 300 || d->tira[2].n > d->sue_antes + 1500; }
/* protege: llama a wd_protege con todo nodo que guarde quien llama */
void wd_recicla(struct wdoc *d, void (*protege)(void *ud), void *ud)
{
    if (++d->vuelta == 0) d->vuelta = 1;
    wd_protege(d, d->focus); wd_protege(d, d->llena); wd_protege(d, d->sel_an); wd_protege(d, d->sel_bn); wd_protege(d, d->sel_sn); wd_protege(d, d->sel_en); wd_protege(d, d->rsel.n[0]); wd_protege(d, d->rsel.n[1]);
    for (int i = 0; i < d->nsup; i++) wd_protege(d, d->sup[i]);
    for (int i = 0; i < d->nrodo; i++) wd_protege(d, d->rodo[i]);
    for (const struct waviso *a = d->avisos; a; a = a->next) wd_protege(d, a->n);
    for (int i = 0; i < s_nrg; i++) if (s_rg[i]->d == d) { wd_protege(d, s_rg[i]->n[0]); wd_protege(d, s_rg[i]->n[1]); }
    protege(ud);
    struct wtira *t = &d->tira[2]; uint32_t k = 0;
    for (uint32_t i = 0; i < t->n; i++) {
        struct wnode *n = (struct wnode *)(uintptr_t)t->p[i]; if (SUELTO_YA(n)) continue;
        n->f2 &= (uint16_t)~F2_SUELTO; if (!n->type || n->parent || (n->flags & (WNF_INDOC | WNF_PSEUDO)) || n == d->root) continue;      /* colgado de otro, o ya libre */
        if (n->f2 & F2_VISTO) continue;                                 /* apuntado dos veces */
        if (libre(d, n)) suelta(d, n); else { n->f2 |= F2_VISTO; t->p[k++] = n; }
    }
    t->n = k; d->sue_antes = k; for (uint32_t i = 0; i < k; i++) ((struct wnode *)(uintptr_t)t->p[i])->f2 = (uint16_t)((((const struct wnode *)t->p[i])->f2 & ~F2_VISTO) | F2_SUELTO);
    for (uint32_t i = 0; i < d->tira[1].n; i++) { void *s = (void *)(uintptr_t)d->tira[1].p[i]; if (!tira(d, 3, s)) break; VETA(s, sizeof(struct wstyle)); }
    d->tira[1].n = 0;
    for (uint32_t i = 0; i < d->tira[0].n; i++) {
        char *s = (char *)(uintptr_t)d->tira[0].p[i]; struct wcadb *b = cad_en(d, s); if (!b) continue;
        if (b->cls >= 0) { *(void **)(void *)s = d->cadl[b->cls]; d->cadl[b->cls] = s; VETA(s, CAD_T[b->cls]); continue; }
        wd_cad_sueltas++; kfree(b->p); d->cad_b -= b->n; for (struct wcadb *q = b, *e = d->cad + --d->ncad; q < e; q++) *q = q[1];
    }
    d->tira[0].n = 0; d->tira_b = 0; id_cache_vacia();
}
void *wd_estilo_libre(struct wdoc *d) { if (!d->tira[3].n) return 0; void *s = (void *)(uintptr_t)d->tira[3].p[--d->tira[3].n]; ABRE(s, sizeof(struct wstyle)); return s; }
static void mem_fuera(struct wdoc *d)
{
    wd_cad_sueltas++; for (int i = 0; i < d->ncad; i++) kfree(d->cad[i].p);
    if (d->cad) kfree(d->cad);
    for (int i = 0; i < 4; i++) if (d->tira[i].p) kfree(d->tira[i].p);
    for (struct wdoc **q = &s_docs; *q; q = &(*q)->sigd) if (*q == d) { *q = d->sigd; break; }
}
