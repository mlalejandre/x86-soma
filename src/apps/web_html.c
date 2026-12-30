/* SOMA_PARCHE_NAVEGADOR: tokenizador HTML5 simplificado, constructor de arbol y API DOM. */
#include "web_dom.h"

static const char *const tag_names[WT_COUNT] = {
    "", "html", "head", "body", "title", "meta", "link", "style", "script", "noscript", "base",
    "div", "span", "p", "a", "img", "br", "hr", "h1", "h2", "h3", "h4", "h5", "h6",
    "ul", "ol", "li", "dl", "dt", "dd", "table", "thead", "tbody", "tfoot", "tr", "td", "th",
    "caption", "colgroup", "col", "form", "input", "button", "select", "option", "optgroup",
    "textarea", "label", "fieldset", "legend", "pre", "code", "blockquote", "b", "strong", "i",
    "em", "u", "s", "small", "sub", "sup", "iframe", "svg", "canvas", "video", "audio",
    "nav", "header", "footer", "main", "section", "article", "aside", "figure", "figcaption",
    "details", "summary", "center", "font", "wbr", "source", "embed", "param", "track",
    "address", "menu", "dialog", "template", "object", "picture", "area", "map", "kbd", "samp",
    "mark", "q", "cite", "abbr", "del", "ins", "big", "strike", "tt", "dfn", "var", "time",
    "output", "progress", "meter", "datalist", "frame", "frameset", "ruby", "rt", "rp", "bdi", "bdo",
};

int wd_tag_of(const char *name, uint32_t n)
{
    for (int i = 1; i < WT_COUNT; i++) {
        const char *t = tag_names[i]; uint32_t k = 0;
        while (k < n && t[k] && t[k] == name[k]) k++;
        if (k == n && !t[k]) return i;
    }
    return WT_NONE;
}

static int is_void_tag(int t)
{
    switch (t) {
    case WT_META: case WT_LINK: case WT_BASE: case WT_IMG: case WT_BR: case WT_HR: case WT_INPUT: case WT_COL:
    case WT_WBR: case WT_SOURCE: case WT_EMBED: case WT_PARAM: case WT_TRACK: case WT_AREA: case WT_FRAME: return 1;
    }
    return 0;
}

/* ---------------- entidades ---------------- */
static const char latin1_names[] =
    "nbsp iexcl cent pound curren yen brvbar sect uml copy ordf laquo not shy reg macr deg plusmn sup2 sup3 acute micro para middot cedil sup1 ordm raquo frac14 frac12 frac34 iquest "
    "Agrave Aacute Acirc Atilde Auml Aring AElig Ccedil Egrave Eacute Ecirc Euml Igrave Iacute Icirc Iuml ETH Ntilde Ograve Oacute Ocirc Otilde Ouml times Oslash Ugrave Uacute Ucirc Uuml Yacute THORN szlig "
    "agrave aacute acirc atilde auml aring aelig ccedil egrave eacute ecirc euml igrave iacute icirc iuml eth ntilde ograve oacute ocirc otilde ouml divide oslash ugrave uacute ucirc uuml yacute thorn yuml";
static const char greek_names[] = "alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu nu xi omicron pi rho sigmaf sigma tau upsilon phi chi psi omega";
static const char greekc_names[] = "Alpha Beta Gamma Delta Epsilon Zeta Eta Theta Iota Kappa Lambda Mu Nu Xi Omicron Pi Rho - Sigma Tau Upsilon Phi Chi Psi Omega";
struct ent { const char *n; uint16_t cp; };
static const struct ent ents[] = {
    {"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}, {"ensp", 0x2002}, {"emsp", 0x2003}, {"thinsp", 0x2009},
    {"zwnj", 0x200C}, {"zwj", 0x200D}, {"lrm", 0x200E}, {"rlm", 0x200F}, {"ndash", 0x2013}, {"mdash", 0x2014}, {"lsquo", 0x2018},
    {"rsquo", 0x2019}, {"sbquo", 0x201A}, {"ldquo", 0x201C}, {"rdquo", 0x201D}, {"bdquo", 0x201E}, {"dagger", 0x2020},
    {"Dagger", 0x2021}, {"bull", 0x2022}, {"hellip", 0x2026}, {"permil", 0x2030}, {"prime", 0x2032}, {"Prime", 0x2033},
    {"lsaquo", 0x2039}, {"rsaquo", 0x203A}, {"euro", 0x20AC}, {"trade", 0x2122}, {"larr", 0x2190}, {"uarr", 0x2191},
    {"rarr", 0x2192}, {"darr", 0x2193}, {"harr", 0x2194}, {"lArr", 0x21D0}, {"rArr", 0x21D2}, {"hArr", 0x21D4},
    {"forall", 0x2200}, {"part", 0x2202}, {"exist", 0x2203}, {"empty", 0x2205}, {"nabla", 0x2207}, {"isin", 0x2208},
    {"sum", 0x2211}, {"minus", 0x2212}, {"radic", 0x221A}, {"infin", 0x221E}, {"and", 0x2227}, {"or", 0x2228},
    {"cap", 0x2229}, {"cup", 0x222A}, {"int", 0x222B}, {"asymp", 0x2248}, {"ne", 0x2260}, {"equiv", 0x2261},
    {"le", 0x2264}, {"ge", 0x2265}, {"loz", 0x25CA}, {"spades", 0x2660}, {"clubs", 0x2663}, {"hearts", 0x2665},
    {"diams", 0x2666}, {"OElig", 0x152}, {"oelig", 0x153}, {"Scaron", 0x160}, {"scaron", 0x161}, {"Yuml", 0x178},
    {"fnof", 0x192}, {"circ", 0x2C6}, {"tilde", 0x2DC}, {"check", 0x2713}, {"star", 0x2606}, {"starf", 0x2605},
};

static int ent_lookup(const char *s, uint32_t n, uint32_t *cp)
{
    if (n == 0 || n > 10) return 0;
    for (uint32_t i = 0; i < sizeof(ents) / sizeof(ents[0]); i++)
        if (wu_strneq(ents[i].n, s, n) && ents[i].n[n] == 0) { *cp = ents[i].cp; return 1; }
    const char *tabs[3] = { latin1_names, greek_names, greekc_names };
    uint32_t bases[3] = { 160, 0x3B1, 0x391 };
    for (int t = 0; t < 3; t++) {
        const char *p = tabs[t]; uint32_t idx = 0;
        while (*p) {
            const char *q = p; while (*q && *q != ' ') q++;
            uint32_t len = (uint32_t)(q - p);
            if (len == n && wu_strneq(p, s, n)) { *cp = bases[t] + idx; return 1; }
            idx++; p = *q ? q + 1 : q;
        }
    }
    return 0;
}

#include "web_entidades.inc"
/* SOMA_993: con el nombre exacto y su punto y coma, cualquiera de los 2125 de HTML; sin el, solo los viejos (&copy, &amp...), y en un atributo tampoco
 * esos si detras viene = o una letra: en "?a=1&or=2" no hay ningun "o" logico */
static int ent_escribe(const char *s, uint32_t n, struct wb *out)
{
    uint32_t cp = 0; if (ent_lookup(s, n, &cp)) { char u[4]; wb_addn(out, u, (uint32_t)wu_utf8_put(cp, u)); return 1; }
    for (const char *p = ENT_TODAS; *p; ) {
        uint32_t l = 0; while (p[l] != '=') l++;
        const char *v = p + l + 1; uint32_t m = 0; while (v[m] != 1) m++;
        if (l == n && !memcmp(p, s, n)) { wb_addn(out, v, m); return 1; }
        p = v + m + 1;
    }
    return 0;
}
static uint32_t ent_vieja(const char *s, uint32_t n)                      /* la mas larga de las viejas con que empieza */
{
    for (const char *p = ENT_VIEJAS; *p; ) { uint32_t l = 0; while (p[l] != ' ') l++; if (l <= n && !memcmp(p, s, l)) return l; p += l + 1; }
    return 0;
}
static void entidades(const char *s, uint32_t n, struct wb *out, int atr)
{
    static const uint16_t W[32] = { 0x20AC, 0x81, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0x8D, 0x17D, 0x8F, 0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0x9D, 0x17E, 0x178 };
    uint32_t i = 0;
    while (i < n) {
        if (s[i] != '&') { uint32_t j = i; while (j < n && s[j] != '&') j++; wb_addn(out, s + i, j - i); i = j; continue; }
        uint32_t j = i + 1;
        if (j < n && s[j] == '#') {
            j++; uint32_t v = 0; int any = 0;
            if (j < n && (s[j] == 'x' || s[j] == 'X')) { j++; while (j < n && wu_ishex(s[j])) { if (v < 0x110000) v = v * 16 + (uint32_t)wu_hexval(s[j]); j++; any = 1; } }
            else { while (j < n && wu_isdigit(s[j])) { if (v < 0x110000) v = v * 10 + (uint32_t)(s[j] - '0'); j++; any = 1; } }
            if (any) {
                if (j < n && s[j] == ';') j++;
                if (v == 0 || v > 0x10FFFF || (v >= 0xD800 && v < 0xE000)) v = 0xFFFD; else if (v >= 0x80 && v < 0xA0) v = W[v - 0x80];
                char u[4]; wb_addn(out, u, (uint32_t)wu_utf8_put(v, u)); i = j; continue;
            }
        } else {
            uint32_t k = j; while (k < n && k - j < 32 && wu_isalnum(s[k])) k++;
            if (k > j && k < n && s[k] == ';' && ent_escribe(s + j, k - j, out)) { i = k + 1; continue; }
            uint32_t l = k > j ? ent_vieja(s + j, k - j) : 0;
            if (l && !(atr && j + l < n && (s[j + l] == '=' || wu_isalnum(s[j + l]))) && ent_escribe(s + j, l, out)) { i = j + l; continue; }
        }
        wb_addc(out, '&'); i++;
    }
}
void wd_decode_entities(const char *s, uint32_t n, struct wb *out) { entidades(s, n, out, 0); }

uint32_t wd_latin1_to_utf8(const uint8_t *in, uint32_t n, char *out, uint32_t max)
{
    static const uint16_t w1252[32] = {
        0x20AC, 0x81, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0x8D, 0x17D, 0x8F,
        0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0x9D, 0x17E, 0x178 };
    uint32_t o = 0;
    for (uint32_t i = 0; i < n && o + 4 < max; i++) {
        uint32_t c = in[i];
        if (c >= 0x80 && c < 0xA0) c = w1252[c - 0x80];
        o += (uint32_t)wu_utf8_put(c, out + o);
    }
    out[o] = 0; return o;
}

/* ---------------- DOM basico ---------------- */
#include "web_css.h"
#ifdef __SANITIZE_ADDRESS__                                             /* el banco con SAN=1: lo devuelto no se puede ni leer, y se devuelve en cuanto se puede */
void __asan_poison_memory_region(void const volatile *p, size_t n); void __asan_unpoison_memory_region(void const volatile *p, size_t n);
#define VETA(p, n) __asan_poison_memory_region(p, n)
#define ABRE(p, n) __asan_unpoison_memory_region(p, n)
#define YA 1
int __asan_address_is_poisoned(void const volatile *p);
#define SUELTO_YA(p) __asan_address_is_poisoned(p)                      /* apuntado como suelto y devuelto ya con su arbol */
#else
#define VETA(p, n) ((void)0)
#define ABRE(p, n) ((void)0)
#define YA 0
#define SUELTO_YA(p) 0
#endif
static int tira(struct wdoc *d, int que, const void *p); static const char *atomo(struct wdoc *d, const char *s, uint32_t n); static struct wdoc *s_docs; static struct wdoc *doc_de(const struct wnode *n); static void estilos_tira(struct wdoc *d, struct wnode *n); static void mem_fuera(struct wdoc *d);   /* SOMA_980: web_mem.inc */
struct wdoc *wd_new(void)
{
    struct wdoc *d = (struct wdoc *)kmalloc(sizeof(struct wdoc));
    if (!d) return 0;
    memset(d, 0, sizeof(*d));
    d->ar.limit = 20u * 1024u * 1024u;
    struct wnode *r = (struct wnode *)wa_zalloc(&d->ar, sizeof(struct wnode));
    if (!r) { kfree(d); return 0; }
    r->type = WN_DOC; r->flags = WNF_INDOC; r->name = "#document"; r->uid = ++d->next_uid;
    d->root = r; d->nodes = 1; d->sigd = s_docs; s_docs = d;
    return d;
}

struct wd_canvas_hooks wd_canvas;   /* SOMA_526_CANVAS */
int (*wd_archivo)(const struct wnode *n, int i, const char **nombre, uint32_t *tam, const char **tipo);   /* SOMA_823_SUBIR */
void (*wd_al_liberar)(struct wdoc *d);   /* SOMA_830_BUSCAR: quien guarde punteros a nodos de un documento se entera de que se va */
static void id_cache_vacia(void);
static void rango_olvida(const struct wrango *r);
void wd_free(struct wdoc *d) { if (!d) return; if (d->esc) wd_escribe_fin(d); wb_free(&d->tras_t); rango_olvida(&d->rsel); if (wd_canvas.doc_free) wd_canvas.doc_free(d); if (wd_al_liberar) wd_al_liberar(d); mem_fuera(d); wa_free_all(&d->ar); kfree(d); id_cache_vacia(); }

/* SOMA_1315_NODOS: cuantos nodos caben. Eran 60.000 en total: a partir de ahi createElement daba null y la pagina se rompia sin avisar. Con memoria grande lo que manda es la memoria del
 * documento (ar.limit); este tope solo es una red. Al abrir una pagina se leen como mucho TOPE_LEER: con mas de 90.000, web_page.c le quita el JavaScript */
#define TOPE_NODOS (web_big_mem() ? 2000000u : 60000u)
#define TOPE_LEER (web_big_mem() ? 88000u : 60000u)
static struct wnode *new_node(struct wdoc *d, int type)
{
    if ((uint32_t)d->nodes > TOPE_NODOS) return 0;
    struct wnode *n = d->libres; if (n) { ABRE(n, sizeof *n); d->libres = n->next; n->next = 0; } else n = (struct wnode *)wa_zalloc(&d->ar, sizeof(struct wnode));
    if (!n) return 0;
    n->type = (uint8_t)type; n->uid = ++d->next_uid; d->nodes++; n->f2 = F2_SUELTO; (void)tira(d, 2, n);
    return n;
}

struct wnode *wd_new_elem(struct wdoc *d, const char *name, uint32_t nlen)
{
    struct wnode *n = new_node(d, WN_ELEM); if (!n) return 0;
    char tmp[64], *nm = nlen < sizeof tmp ? tmp : (char *)wa_alloc(&d->ar, nlen + 1); if (!nm) return 0;
    for (uint32_t i = 0; i < nlen; i++) nm[i] = (char)wu_lower(name[i]);
    nm[nlen] = 0; n->name = nm == tmp ? atomo(d, tmp, nlen) : nm; n->tlen = nlen; if (!n->name) return 0;
    n->tag = (uint8_t)wd_tag_of(nm, nlen);
    if (is_void_tag(n->tag)) n->flags |= WNF_VOID;
    if (n->tag == WT_VIDEO || n->tag == WT_AUDIO) d->hay_medio = 1;      /* SOMA_1032_VIDEO */
    if (n->tag == WT_IFRAME) d->hay_marco = 1;                           /* SOMA_991 */
    if ((nlen == 3 && wu_streq(nm, "set")) || (nlen >= 7 && nm[0] == 'a' && wu_strneq(nm, "animate", 7))) d->hay_smil = 1;   /* SOMA_987 */
    n->flags |= WNF_DIRTY;
    return n;
}

struct wnode *wd_new_text(struct wdoc *d, const char *s, uint32_t n)
{
    struct wnode *t = new_node(d, WN_TEXT); if (!t) return 0;
    t->name = wd_cad(d, s, n); t->tlen = n; if (!t->name) return 0;
    return t;
}

static void mark_indoc(struct wnode *n, int on)
{
    struct wnode *c = n;
    while (c) {
        if (on) c->flags |= WNF_INDOC; else c->flags &= (uint16_t)~WNF_INDOC;
        if (c->type == WN_ELEM && c->shadow) mark_indoc(c->shadow, on);   /* SOMA_188 */
        if (c->first) { c = c->first; continue; }
        while (c && c != n && !c->next) c = c->parent;
        if (!c || c == n) break;
        c = c->next;
    }
}

/* SOMA_969_EDITAR: los trozos vivos (la seleccion de cada pagina y los Range del script) */
static struct wrango **s_rg; static int s_nrg, s_crg;
int wd_rango_mete(struct wrango *r)
{
    if (s_nrg == s_crg) { int nc = s_crg ? s_crg * 2 : 32; struct wrango **v = (struct wrango **)kmalloc((size_t)nc * sizeof *v); if (!v) return 0; if (s_nrg) memcpy(v, s_rg, (size_t)s_nrg * sizeof *v); if (s_rg) kfree(s_rg); s_rg = v; s_crg = nc; }
    s_rg[s_nrg++] = r; return 1;
}
void wd_rangos_poda(int (*vivo)(void *ud, void *r), void *ud) { int w = 0; for (int i = 0; i < s_nrg; i++) if (vivo(ud, s_rg[i])) s_rg[w++] = s_rg[i]; s_nrg = w; }
static void rango_olvida(const struct wrango *r) { int w = 0; for (int i = 0; i < s_nrg; i++) if (s_rg[i] != r) s_rg[w++] = s_rg[i]; s_nrg = w; }   /* SOMA_972 */
#include "web_mem.inc"   /* SOMA_980_MEMORIA */
void wd_rsel_viva(struct wdoc *d) { d->rsel.d = d; if (!d->rsel_lista && wd_rango_mete(&d->rsel)) d->rsel_lista = 1; }
uint32_t wd_indice(const struct wnode *n) { uint32_t i = 0; for (const struct wnode *k = n->prev; k; k = k->prev) i++; return i; }
int wd_cmp_pos(const struct wnode *a, uint32_t ao, const struct wnode *b, uint32_t bo)
{
    if (a == b) return ao < bo ? -1 : ao > bo;
    int da = 0, db = 0; const struct wnode *x = a, *y = b; for (const struct wnode *q = a; q->parent; q = q->parent) da++;
    for (const struct wnode *q = b; q->parent; q = q->parent) db++;
    const struct wnode *hx = 0, *hy = 0; while (da > db) { hx = x; x = x->parent; da--; }
    while (db > da) { hy = y; y = y->parent; db--; }
    while (x != y) { hx = x; hy = y; x = x->parent; y = y->parent; if (!x || !y) return 2; }
    if (!hx) return wd_indice(hy) < ao ? 1 : -1;                        /* a contiene a b */
    if (!hy) return wd_indice(hx) < bo ? -1 : 1;
    for (const struct wnode *k = hx->next; k; k = k->next) if (k == hy) return -1;
    return 1;
}
uint32_t wd_gen_a;
uint32_t wd_gen;                                                       /* SOMA_971: sube con cada cambio del arbol o de un atributo (listas vivas) */
void wd_texto_cambia(struct wnode *n, uint32_t desde, uint32_t quita, uint32_t pone)
{
    wd_gen++;
    for (int i = 0; i < s_nrg; i++) for (int k = 0; k < 2; k++) { struct wrango *r = s_rg[i]; if (r->n[k] != n || r->o[k] <= desde) continue; r->o[k] = r->o[k] <= desde + quita ? desde : r->o[k] + pone - quita; }
}
void wd_texto_parte(struct wnode *n, uint32_t en, struct wnode *nuevo)   /* tras insertar nuevo detras de n y antes de recortar n */
{
    for (int i = 0; i < s_nrg; i++) for (int k = 0; k < 2; k++) { struct wrango *r = s_rg[i]; if (r->n[k] == n && r->o[k] > en) { r->n[k] = nuevo; r->o[k] -= en; } }
}
static void rangos_quita(struct wnode *c)
{
    struct wnode *p = c->parent; int64_t ix = -1;
    for (int i = 0; i < s_nrg; i++) for (int k = 0; k < 2; k++) {
        struct wrango *r = s_rg[i]; if (!r->n[k]) continue;
        if (r->n[k] == p) { if (ix < 0) ix = wd_indice(c); if (r->o[k] > (uint32_t)ix) r->o[k]--; continue; }
        for (struct wnode *a = r->n[k]; a; a = a->parent) if (a == c) { if (ix < 0) ix = wd_indice(c); r->n[k] = p; r->o[k] = (uint32_t)ix; break; }
    }
}
static void rangos_pone(struct wnode *c)
{
    int64_t ix = -1;
    for (int i = 0; i < s_nrg; i++) for (int k = 0; k < 2; k++) { struct wrango *r = s_rg[i]; if (r->n[k] != c->parent) continue; if (ix < 0) ix = wd_indice(c); if (r->o[k] > (uint32_t)ix) r->o[k]++; }
}

void (*wd_cambio)(struct wdoc *d, struct wnode *n, int que, const char *nom, const char *v0, const char *v1);   /* SOMA_994: lo pone web_page.c */
static void avisa(struct wnode *n, int que, const char *nom, const char *v0, const char *v1) { if (wd_cambio && (n->flags & WNF_INDOC)) { struct wdoc *d = doc_de(n); if (d) { wd_cambio(d, n, que, nom, v0, v1); wd_gen++; } } }   /* wd_gen: lo que se mire al avisar es de antes del cambio */
void wd_remove(struct wnode *c)
{
    if (!c || !c->parent) return;
    wd_gen++; wd_gen_a++; avisa(c, 3, 0, 0, 0);
    if (s_nrg) rangos_quita(c);
    struct wnode *p = c->parent;
    if (c->prev) c->prev->next = c->next; else p->first = c->next;
    if (c->next) c->next->prev = c->prev; else p->last = c->prev;
    c->parent = c->prev = c->next = 0;
    if (c->flags & WNF_INDOC) { struct wdoc *d = doc_de(p); if (d) { estilos_tira(d, c); if (!(c->f2 & F2_SUELTO)) { c->f2 |= F2_SUELTO; (void)tira(d, 2, c); } } }   /* SOMA_980 */
    else if (!(c->f2 & F2_SUELTO)) { struct wdoc *d = doc_de(p); if (!d) d = s_docs && !s_docs->sigd ? s_docs : 0; if (d) { c->f2 |= F2_SUELTO; (void)tira(d, 2, c); } }
    mark_indoc(c, 0);
    p->flags |= WNF_DIRTY; /* SOMA_146: invalidar layout al eliminar un hijo */
}

static uint32_t s_id_gen;   /* SOMA_959_POR_ID: sube al insertar un nodo y al cambiar un id */
void wd_insert_before(struct wnode *p, struct wnode *c, struct wnode *ref)
{
    s_id_gen++; wd_gen++; wd_gen_a++;
    if (!p || !c || c == ref) return;
    if (c->parent) wd_remove(c);
    avisa(p, 5, 0, (const char *)c, 0);
    c->parent = p;
    if (!ref) { c->prev = p->last; c->next = 0; if (p->last) p->last->next = c; else p->first = c; p->last = c; }
    else { c->next = ref; c->prev = ref->prev; if (ref->prev) ref->prev->next = c; else p->first = c; ref->prev = c; }
    if (p->flags & WNF_INDOC) mark_indoc(c, 1);
    if (s_nrg) rangos_pone(c);
    p->flags |= WNF_DIRTY; avisa(c, 2, 0, 0, 0);
}

void wd_append(struct wnode *p, struct wnode *c) { wd_insert_before(p, c, 0); }

const char *wd_attr(const struct wnode *n, const char *name)
{
    if (!n || !name || !(n->atm & wd_atbit(name))) return 0;                  /* SOMA_1031: casi todas las preguntas son por uno que no esta */
    for (const struct wattr *a = n->attrs; a; a = a->next) if (wu_streq(a->name, name)) return a->val;
    return 0;
}

/* SOMA_1031: los id que alguna vez se han puesto (64 Ki bits, uno por resumen). Preguntar por uno que no ha existido nunca (los scripts lo hacen sin parar:
 * "hay ya un #loquesea?") recorria el arbol entero cada vez que algo habia cambiado. Solo crece: sobra algun bit, nunca falta */
static uint32_t s_idm[2048];
static inline uint32_t id_res(const char *s) { uint32_t h = 2166136261u; for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u; return h; }
uint32_t wd_marco_src;                                                  /* SOMA_1129: cuantas veces se ha puesto la direccion de un marco */
void wd_set_attr(struct wdoc *d, struct wnode *n, const char *name, const char *val)
{
    if (!n || !name) return;
    wd_gen++;
    if (name[0] == 'i' && name[1] == 'd' && !name[2]) { s_id_gen++; if (val) { uint32_t h = id_res(val); h ^= h >> 16; s_idm[h >> 5 & 2047] |= 1u << (h & 31); } }                              /* SOMA_959_POR_ID */
    const char *v = wd_cad(d, val ? val : "", val ? wu_strlen(val) : 0);
    if (n->tag == WT_IFRAME && (wu_streq(name, "src") || wu_streq(name, "srcdoc"))) { n->flags &= (uint16_t)~WNF_IMGEV; wd_marco_src++; }      /* SOMA_1129: volver a poner la misma direccion tambien lo carga otra vez */
    if (n->tag == WT_IMG && (wu_streq(name, "src") || wu_streq(name, "srcset"))) n->flags &= (uint16_t)~WNF_IMGEV;   /* SOMA_346: otro load/error */
    for (struct wattr *a = n->attrs; a; a = a->next) if (wu_streq(a->name, name)) { avisa(n, 1, name, a->val, v); if (name[0] != '#' && (!wu_streq(name, "style") || !wu_find(a->val, "url("))) wd_cad_tira(d, a->val); a->val = v; n->flags |= WNF_DIRTY; return; }
    avisa(n, 1, name, 0, v);
    struct wattr *a = d->atrs; if (a) d->atrs = a->next; else a = (struct wattr *)wa_alloc(&d->ar, sizeof(*a));
    if (!a) return;
    a->name = atomo(d, name, wu_strlen(name)); a->val = v; a->next = 0;
    n->atm |= wd_atbit(name);
    if (!n->attrs) n->attrs = a; else { struct wattr *t = n->attrs; while (t->next) t = t->next; t->next = a; }
    n->flags |= WNF_DIRTY;
}

void wd_del_attr(struct wnode *n, const char *name)
{
    struct wattr **pp = &n->attrs; wd_gen++;
    while (*pp) { if (wu_streq((*pp)->name, name)) { avisa(n, 1, name, (*pp)->val, 0); *pp = (*pp)->next; n->flags |= WNF_DIRTY; return; } pp = &(*pp)->next; }
}

/* recorrido en preorden sin recursion */
static struct wnode *tree_next(struct wnode *n, struct wnode *root)
{
    if (n->first) return n->first;
    while (n && n != root) { if (n->next) return n->next; n = n->parent; }
    return 0;
}

/* SOMA_959_POR_ID: getElementById recorria el arbol entero cada vez. Una cache pequena: lo encontrado se vuelve a comprobar (sigue
 * teniendo ese id y sigue colgando de esa raiz) y lo no encontrado vale hasta que se inserte algo o cambie algun id. */
static struct { const struct wnode *root; struct wnode *n; uint32_t h, gen; } s_idc[256];
static void id_cache_vacia(void) { memset(s_idc, 0, sizeof s_idc); }
static struct wnode *id_busca(struct wnode *root, const char *id)
{
    for (struct wnode *n = root; n; n = tree_next(n, root)) {
        if (n->type != WN_ELEM) continue;
        const char *v = wd_attr(n, "id");
        if (v && wu_streq(v, id)) return n;
    }
    return 0;
}
struct wnode *wd_by_id(struct wnode *root, const char *id)
{
    if (!root || !id || !*id) return 0;
    uint32_t h = id_res(id); { uint32_t q = h ^ h >> 16; if (!(s_idm[q >> 5 & 2047] >> (q & 31) & 1)) return 0; }
    int k = (int)((h ^ (h >> 8) ^ (h >> 16)) & 255);
    if (s_idc[k].root == root && s_idc[k].h == h) {
        struct wnode *n = s_idc[k].n;
        if (!n) { if (s_idc[k].gen == s_id_gen) return 0; }
        else { const char *v = wd_attr(n, "id"); if (v && wu_streq(v, id)) { const struct wnode *p = n; while (p && p != root) p = p->parent; if (p) return n; } }
    }
    struct wnode *r = id_busca(root, id);
    s_idc[k].root = root; s_idc[k].h = h; s_idc[k].n = r; s_idc[k].gen = s_id_gen;
    return r;
}

int wd_has_class(const struct wnode *n, const char *cls)
{
    const char *c = wd_attr(n, "class"); if (!c) return 0;
    uint32_t cl = wu_strlen(cls);
    while (*c) {
        while (wu_isspace(*c)) c++;
        const char *s = c; while (*c && !wu_isspace(*c)) c++;
        if ((uint32_t)(c - s) == cl && wu_strneq(s, cls, cl)) return 1;
    }
    return 0;
}

int wd_is_ancestor(const struct wnode *a, const struct wnode *n)
{
    for (const struct wnode *p = n; p; p = p->parent) if (p == a) return 1;
    return 0;
}

void wd_text_content(const struct wnode *n, struct wb *out)
{
    if (!n) return;
    if (n->type == WN_TEXT || n->type == WN_COMMENT) { wb_addn(out, n->name, n->tlen); return; }
    struct wnode *root = (struct wnode *)n;
    for (struct wnode *c = tree_next(root, root); c; c = tree_next(c, root))
        if (c->type == WN_TEXT) wb_addn(out, c->name, c->tlen);
}

void wd_set_text(struct wdoc *d, struct wnode *n, const char *s)
{
    if (!n) return;
    if (n->type == WN_TEXT || n->type == WN_COMMENT) { if (n->type == WN_TEXT) avisa(n, 4, 0, 0, 0); wd_cad_tira(d, n->name); n->name = wd_cad(d, s, wu_strlen(s)); n->tlen = wu_strlen(s); n->flags |= WNF_DIRTY; if (n->parent) n->parent->flags |= WNF_DIRTY; return; }
    while (n->first) wd_remove(n->first);
    if (s && *s) { struct wnode *t = wd_new_text(d, s, wu_strlen(s)); if (t) wd_append(n, t); }
}

static void esc_text(struct wb *o, const char *s, uint32_t n, int attr)
{
    for (uint32_t i = 0; i < n; i++) {
        char c = s[i];
        if (c == '&') wb_add(o, "&amp;");
        else if (c == '<') wb_add(o, "&lt;");                          /* SOMA_969: tambien en los atributos (Chrome 138, Safari 26) */
        else if (c == '>') wb_add(o, "&gt;");
        else if ((uint8_t)c == 0xC2 && i + 1 < n && (uint8_t)s[i + 1] == 0xA0) { wb_add(o, "&nbsp;"); i++; }
        else if (c == '"' && attr) wb_add(o, "&quot;");
        else wb_addc(o, c);
    }
}

/* SOMA_979_SVG: el analizador guarda todos los nombres en minusculas; los de los dibujos llevan mayusculas dentro y asi hay que darlos */
int wd_es_svg(const struct wnode *n)
{
    for (const struct wnode *a = n; a && a->type == WN_ELEM; a = a->parent) { if (a->tag == WT_SVG || (a->f2 & F2_SVG)) return 1; if (a != n && a->name && wu_streq(a->name, "foreignobject")) return 0; }
    return 0;
}
static const char *con_mayusculas(const char *n, const char *const *T) { uint32_t l = wu_strlen(n); if (l < 5) return n; for (int i = 0; T[i]; i++) if (wu_strieq(T[i], n)) return T[i]; return n; }
const char *wd_nombre(const struct wnode *n)
{
    static const char *const T[] = { "linearGradient", "radialGradient", "clipPath", "foreignObject", "textPath", "animateMotion", "animateTransform", "feBlend", "feColorMatrix", "feComponentTransfer", "feComposite", "feConvolveMatrix", "feDiffuseLighting", "feDisplacementMap", "feDistantLight", "feDropShadow",
        "feFlood", "feFuncA", "feFuncB", "feFuncG", "feFuncR", "feGaussianBlur", "feImage", "feMerge", "feMergeNode", "feMorphology", "feOffset", "fePointLight", "feSpecularLighting", "feSpotLight", "feTile", "feTurbulence", 0 };
    return n->tag || (n->flags & WNF_XML) || !n->name || !wd_es_svg(n) ? n->name : con_mayusculas(n->name, T);
}
const char *wd_nombre_atr(const struct wnode *n, const char *a)
{
    static const char *const T[] = { "viewBox", "preserveAspectRatio", "gradientUnits", "gradientTransform", "spreadMethod", "patternUnits", "patternContentUnits", "patternTransform", "clipPathUnits", "maskUnits", "maskContentUnits", "markerWidth", "markerHeight", "markerUnits", "pathLength", "textLength", "lengthAdjust", "startOffset",
        "stdDeviation", "filterUnits", "primitiveUnits", "baseFrequency", "numOctaves", "tableValues", "attributeName", "attributeType", "repeatCount", "repeatDur", "calcMode", "keyTimes", "keySplines", "keyPoints", "xChannelSelector", "yChannelSelector", "refX", "refY", 0 };
    if ((n->flags & WNF_XML) || !wd_es_svg(n)) return a;
    if (wu_streq(a, "refx")) return "refX";
    if (wu_streq(a, "refy")) return "refY";
    return con_mayusculas(a, T);
}
/* SOMA_1098_ENCAJE: lo de dentro de un <template> no son sus hijos, pero se lee y se copia con el. Se perdia: Vue saca de ahi sus <template v-if> (instant-gaming.com
 * encontraba 12 juegos y no ensenaba ninguno) y en Alpine las plantillas dentro de otras se copiaban vacias */
struct wnode *(*wd_plantilla)(const struct wnode *n);
static const struct wnode *de_plantilla(const struct wnode *n)
{
    const struct wnode *f = wd_plantilla && n->type == WN_ELEM && n->tag == WT_TEMPLATE && !n->first && !(n->flags & WNF_XML) ? wd_plantilla(n) : 0; return f && f != n && f->first ? f : 0;
}
void wd_outer_html(const struct wnode *n, struct wb *o, int inner_only) { wd_html_hasta(n, o, inner_only, 0); }
void wd_html_hasta(const struct wnode *n, struct wb *o, int inner_only, const struct wnode *hasta)
{
    if (!n) return;
    int fin = 0;
    if (inner_only) { const struct wnode *f = de_plantilla(n); if (f) n = f; }
    struct wnode *root = (struct wnode *)n;
    struct wnode *c = inner_only ? root->first : root;
    while (c) {
        int solo = 0, raw = c->parent && (c->parent->tag == WT_SCRIPT || c->parent->tag == WT_STYLE);
        if (c->type == WN_TEXT) { if (raw) wb_addn(o, c->name, c->tlen); else esc_text(o, c->name, c->tlen, 0); }
        else if (c->type == WN_COMMENT) { wb_add(o, "<!--"); wb_addn(o, c->name, c->tlen); wb_add(o, "-->"); }
        else if (c->type == WN_ELEM) {
            wb_addc(o, '<'); wb_add(o, wd_nombre(c));
            for (struct wattr *a = c->attrs; a; a = a->next) { wb_addc(o, ' '); wb_add(o, wd_nombre_atr(c, a->name)); wb_add(o, "=\""); esc_text(o, a->val, wu_strlen(a->val), 1); wb_addc(o, '"'); }
            if ((c->flags & WNF_XML) && !c->first) { wb_add(o, "/>"); solo = 1; } else wb_addc(o, '>');
            { const struct wnode *f = de_plantilla(c); if (f) wd_outer_html(f, o, 1); }
        }
        /* siguiente en preorden emitiendo cierres */
        if (c->type == WN_ELEM && c->first) { c = c->first; continue; }
        for (;;) {
            if (c->type == WN_ELEM && !(c->flags & WNF_VOID) && !solo) { wb_add(o, "</"); wb_add(o, wd_nombre(c)); wb_addc(o, '>'); }
            solo = 0;
            if (c == root) { c = 0; break; }
            if (c == hasta) fin = 1;
            if (inner_only && c->parent == root && (!c->next || fin)) { c = 0; break; }
            if (c->next && !fin) { c = c->next; break; }
            c = c->parent;
            if (!c) break;
            if (c == root) { if (!inner_only && c->type == WN_ELEM && !(c->flags & WNF_VOID)) { wb_add(o, "</"); wb_add(o, wd_nombre(c)); wb_addc(o, '>'); } c = 0; break; }
        }
    }
}

/* SOMA_1124: SOMA lee la pagina entera antes de ejecutar sus guiones; un navegador va por donde va. document.head.innerHTML += '...' desde un guion
 * volvia a escribir tambien los guiones de detras, y un guion puesto con innerHTML no se ejecuta: aena.es se quedaba sin su aviso de cookies y sin media pagina */
struct wnode *wd_por_llegar(const struct wdoc *d, const struct wnode *e)
{
    const struct wnode *a = d->analiza; if (!a || !(a->flags & WNF_INDOC) || a == e) return 0;
    while (a && a->parent != e) a = a->parent;
    return a ? a->next : 0;
}
struct wnode *wd_clone(struct wdoc *d, const struct wnode *n, int deep)
{
    struct wnode *c = 0;
    if (n->type == WN_TEXT || n->type == WN_COMMENT) { c = wd_new_text(d, n->name, n->tlen); if (c) c->type = n->type; return c; }
    c = wd_new_elem(d, n->name, n->tlen); if (!c) return 0;
    if (n->flags & WNF_XML) { c->name = atomo(d, n->name, n->tlen); c->flags = (uint16_t)((c->flags & ~WNF_VOID) | WNF_XML); }
    for (const struct wattr *a = n->attrs; a; a = a->next) wd_set_attr(d, c, a->name, a->val);
    c->value = n->value ? wd_cad(d, n->value, wu_strlen(n->value)) : 0; c->flags |= (n->flags & WNF_CHECKED);
    c->f2 |= (uint16_t)(n->f2 & F2_SVG);
    if (deep) for (const struct wnode *f = de_plantilla(n), *k = f ? f->first : n->first; k; k = k->next) { struct wnode *kc = wd_clone(d, k, 1); if (kc) wd_append(c, kc); }
    return c;
}

/* ---------------- constructor de arbol ---------------- */
#define MAX_DEPTH 180
struct ps {
    struct wdoc *d;
    struct wnode *stk[MAX_DEPTH + 4];
    int sp;
    int body_started, frag, skip_nl, fin_cab;
    int dib;             /* SOMA_1303_TROZOS: el trozo va dentro de un <svg> o un <math> que ya esta en la pagina */
    int keep_comments;   /* SOMA_188 */
    int trozo, escribe; const char *resto; struct wnode *guion;      /* SOMA_1331 (web_escribe.inc): puede venir mas texto: lo que quede a medias, desde resto; el script en el que se ha parado */
    struct wb txt;
    struct { struct wnode *n; const struct wnode *amb; } af[96]; int naf;      /* SOMA_1127 (web_html_cruces.inc): las letras abiertas y donde se abrio cada una */
};

static struct wnode *cur(struct ps *s) { return s->stk[s->sp - 1]; }

/* SOMA_1127: lo que cae suelto dentro de <table>, fuera de sus celdas, va delante de la tabla (la norma: "foster parenting"). c: donde caeria; devuelve la tabla, o 0 */
static struct wnode *tabla_fuera(struct ps *s, const struct wnode *c)
{
    if (c->tag != WT_TABLE && c->tag != WT_TBODY && c->tag != WT_THEAD && c->tag != WT_TFOOT && c->tag != WT_TR) return 0;
    for (int i = s->sp - 1; i > 0; i--) { if (s->stk[i]->tag == WT_TEMPLATE) return 0; if (s->stk[i]->tag == WT_TABLE) return s->stk[i]->parent ? s->stk[i] : 0; }
    return 0;
}
static int cabe_en_tabla(const struct wnode *n)
{
    switch (n->tag) { case WT_CAPTION: case WT_COLGROUP: case WT_COL: case WT_TBODY: case WT_THEAD: case WT_TFOOT: case WT_TR: case WT_TD: case WT_TH: case WT_STYLE: case WT_SCRIPT: case WT_TEMPLATE: case WT_FORM: return 1; default: break; }
    const char *t = n->tag == WT_INPUT ? wd_attr(n, "type") : 0; return t && wu_strieq(t, "hidden");
}
static void push(struct ps *s, struct wnode *n)
{
    struct wnode *t = cabe_en_tabla(n) ? 0 : tabla_fuera(s, cur(s)); if (t) wd_insert_before(t->parent, n, t); else
    wd_append(cur(s), n);
    if (!(n->flags & WNF_VOID) && s->sp < MAX_DEPTH) s->stk[s->sp++] = n;
}

static int is_ws_only(const char *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) if (!wu_isspace(p[i])) return 0; return 1; }

static void ensure_html(struct ps *s)
{
    if (s->frag || s->d->html) return;
    struct wnode *h = wd_new_elem(s->d, "html", 4); if (!h) return;
    s->d->html = h; push(s, h);
}
static void ensure_head(struct ps *s)
{
    if (s->frag || s->d->head) return;
    ensure_html(s);
    struct wnode *h = wd_new_elem(s->d, "head", 4); if (!h) return;
    s->d->head = h;
    while (s->sp > 2) s->sp--;
    push(s, h);
}
static void ensure_body(struct ps *s)
{
    if (s->frag || s->body_started) return;
    if (s->escribe && s->d->body) { s->body_started = 1; while (s->sp > 2) s->sp--; s->stk[s->sp++] = s->d->body; return; }      /* SOMA_1331: escrito desde la cabecera: el cuerpo ya esta leido */
    ensure_html(s);
    if (!s->d->head && !web_feat_off("htmlparse")) ensure_head(s);   /* SOMA_188: <head> implicito (vacio) antes del cuerpo, como el algoritmo HTML */
    s->body_started = 1;
    while (s->sp > 2) s->sp--;
    if (s->sp == 3) s->sp--;
    struct wnode *b = wd_new_elem(s->d, "body", 4); if (!b) return;
    s->d->body = b; push(s, b);
}

/* SOMA_188: interruptores de arranque soma.<nombre>=off de las funciones nuevas del navegador */
#if defined(WEB_HOST_TEST) || defined(SOMA_HOST_TEST)
int (*g_web_feat_hook)(const char *name);
int web_feat_off(const char *n) { return g_web_feat_hook ? g_web_feat_hook(n) : 0; }
#elif defined(__x86_64__)
extern int bootinfo_disabled(const char *name);
int web_feat_off(const char *n) { return bootinfo_disabled(n); }
#else
int web_feat_off(const char *n) { (void)n; return 0; }
#endif
static void rehace_letras(struct ps *s);
static void flush_text(struct ps *s)
{
    if (!s->txt.len) return;
    if (s->sp > 1 && cur(s)->tag == WT_COLGROUP && !is_ws_only(s->txt.p, s->txt.len)) s->sp--;
    if (!is_ws_only(s->txt.p, s->txt.len) || !tabla_fuera(s, cur(s))) rehace_letras(s);      /* SOMA_1127 */
    struct wnode *c = cur(s);
    if (!s->frag && !s->body_started && (c->type == WN_DOC || c->tag == WT_HTML || c->tag == WT_HEAD)) {
        if (is_ws_only(s->txt.p, s->txt.len)) { wb_clear(&s->txt); return; }
        ensure_body(s);
        c = cur(s);
    }
    struct wnode *fuera = is_ws_only(s->txt.p, s->txt.len) ? 0 : tabla_fuera(s, c), *ant = c->last;      /* SOMA_1127 */
    if (fuera) { ant = 0; for (struct wnode *q = fuera->parent->first; q && q != fuera; q = q->next) ant = q; }
    if (ant && ant->type == WN_TEXT) {
        /* fusionar con el texto previo */
        struct wb m = {0, 0, 0, 0};
        wb_addn(&m, ant->name, ant->tlen); wb_addn(&m, s->txt.p, s->txt.len);
        if (!m.err) ant->name = wa_strndup(&s->d->ar, m.p, m.len), ant->tlen = m.len;
        wb_free(&m);
    } else {
        struct wnode *t = wd_new_text(s->d, s->txt.p, s->txt.len);
        if (t && fuera) wd_insert_before(fuera->parent, t, fuera); else if (t) wd_append(c, t);
    }
    wb_clear(&s->txt);
}

static int in_stack(struct ps *s, int tag, const int *stops, int nstops)
{
    for (int i = s->sp - 1; i > 0; i--) {
        int t = s->stk[i]->tag;
        if (t == tag) return i;
        for (int k = 0; k < nstops; k++) if (stops[k] == t) return -1;
    }
    return -1;
}
static const int scope_stops[] = { WT_HTML, WT_TABLE, WT_TD, WT_TH, WT_CAPTION, WT_BUTTON, WT_OBJECT, WT_TEMPLATE, WT_SELECT };
static const int scope_sinb[] = { WT_HTML, WT_TABLE, WT_TD, WT_TH, WT_CAPTION, WT_OBJECT, WT_TEMPLATE, WT_SELECT };      /* SOMA_1127: el <button> solo para a los de <p> */
static const int list_stops[] = { WT_HTML, WT_UL, WT_OL, WT_TABLE, WT_DL, WT_TD, WT_TH };
static const int cell_stops[] = { WT_HTML, WT_TABLE, WT_TEMPLATE };

static void pop_to(struct ps *s, int idx) { if (idx > 0) s->sp = idx; }

static int closes_p(int t)
{
    switch (t) {
    case WT_DIV: case WT_P: case WT_H1: case WT_H2: case WT_H3: case WT_H4: case WT_H5: case WT_H6: case WT_UL: case WT_OL:
    case WT_LI: case WT_DL: case WT_DT: case WT_DD: case WT_TABLE: case WT_FORM: case WT_FIELDSET: case WT_PRE: case WT_BLOCKQUOTE:
    case WT_HR: case WT_NAV: case WT_HEADER: case WT_FOOTER: case WT_MAIN: case WT_SECTION: case WT_ARTICLE: case WT_ASIDE:
    case WT_FIGURE: case WT_FIGCAPTION: case WT_DETAILS: case WT_SUMMARY: case WT_CENTER: case WT_ADDRESS: case WT_MENU: case WT_DIALOG:
        return 1;
    }
    return 0;
}

static int is_head_tag(int t);
#include "web_html_cruces.inc"   /* SOMA_1127_CRUCES */
static int parte_de_tabla(int t) { return t == WT_TR || t == WT_TD || t == WT_TH || t == WT_TBODY || t == WT_THEAD || t == WT_TFOOT || t == WT_CAPTION || t == WT_COL || t == WT_COLGROUP; }
static int fuera_de_tabla(const struct ps *s)
{
    for (int i = s->sp - 1; i >= 0; i--) { int t = s->stk[i]->tag; if (t == WT_TABLE || t == WT_TEMPLATE || (!i && s->frag && (parte_de_tabla(t) || s->stk[0]->type != WN_ELEM || s->stk[0]->name[0] == '#'))) return 0; }
    return 1;
}
/* SOMA_1127: <tr>, <td>... cierran lo que se haya colado suelto en la tabla (menos un <form>, que sigue llevandose sus campos) */
static void vuelve_a_tabla(struct ps *s, int tag)
{
    int f = -1; for (int i = s->sp - 1; i >= 0; i--) {
        int t = s->stk[i]->tag, grupo = t == WT_TBODY || t == WT_THEAD || t == WT_TFOOT, bien = t == WT_TABLE || (grupo && (tag == WT_TR || tag == WT_TD || tag == WT_TH)) || (t == WT_TR && (tag == WT_TD || tag == WT_TH));
        if (t == WT_FORM) f = i;
        if (t == WT_TEMPLATE || (!i && !bien)) return;
        if (bien) { s->sp = (f == i + 1 ? f : i) + 1; return; }
    }
}
static void implied_end_for_start(struct ps *s, int t)
{
    int i;
    if (closes_p(t)) { i = in_stack(s, WT_P, scope_stops, 9); if (i > 0) pop_to(s, i); }
    if (t == WT_CAPTION || t == WT_COL || t == WT_COLGROUP || t == WT_TBODY || t == WT_THEAD || t == WT_TFOOT || t == WT_TR || t == WT_TD || t == WT_TH) { i = in_stack(s, WT_CAPTION, cell_stops, 3); if (i > 0) pop_to(s, i); }      /* SOMA_1126: <caption>titulo<tr>: la fila cierra el titulo */
    switch (t) {
    case WT_LI: case WT_DT: case WT_DD:                                  /* SOMA_1127: hacia fuera hasta un bloque que no sea address, div o p */
        for (i = s->sp - 1; i > 0; i--) {
            int k = s->stk[i]->tag; if (t == WT_LI ? k == WT_LI : k == WT_DT || k == WT_DD) { pop_to(s, i); break; }
            if (es_especial(s->stk[i]) && k != WT_ADDRESS && k != WT_DIV && k != WT_P) break;
        }
        break;
    /* SOMA_1004_CIERRES: el primero de la pila (el elemento al que se le pone innerHTML) no se quita: con un <h2> dentro de otro <h2> la pila quedaba vacia */
    case WT_OPTION: case WT_OPTGROUP:
        if (in_stack(s, WT_SELECT, scope_sinb, 7) > 0 || (s->frag && s->stk[0]->tag == WT_SELECT)) { while (s->sp > 1 && (cur(s)->tag == WT_OPTION || cur(s)->tag == WT_P || cur(s)->tag == WT_LI || cur(s)->tag == WT_DT || cur(s)->tag == WT_DD || (t == WT_OPTGROUP && cur(s)->tag == WT_OPTGROUP))) s->sp--; }
        else if (s->sp > 1 && cur(s)->tag == WT_OPTION) s->sp--;
        break;
    case WT_H1: case WT_H2: case WT_H3: case WT_H4: case WT_H5: case WT_H6:
        if (s->sp > 1 && cur(s)->tag >= WT_H1 && cur(s)->tag <= WT_H6) s->sp--;
        break;
    case WT_TR:
        i = in_stack(s, WT_TD, cell_stops, 3); if (i < 0) i = in_stack(s, WT_TH, cell_stops, 3);
        if (i > 0) pop_to(s, i);
        i = in_stack(s, WT_TR, cell_stops, 3); if (i > 0) pop_to(s, i); break;
    case WT_TD: case WT_TH:
        i = in_stack(s, WT_TD, cell_stops, 3); if (i < 0) i = in_stack(s, WT_TH, cell_stops, 3);
        if (i > 0) pop_to(s, i);
        break;
    case WT_THEAD: case WT_TBODY: case WT_TFOOT:
        i = in_stack(s, WT_TD, cell_stops, 3); if (i < 0) i = in_stack(s, WT_TH, cell_stops, 3); if (i > 0) pop_to(s, i);
        i = in_stack(s, WT_TR, cell_stops, 3); if (i > 0) pop_to(s, i);
        i = in_stack(s, WT_TBODY, cell_stops, 3); if (i < 0) i = in_stack(s, WT_THEAD, cell_stops, 3); if (i < 0) i = in_stack(s, WT_TFOOT, cell_stops, 3);
        if (i > 0) pop_to(s, i);
        break;
    case WT_BUTTON: i = in_stack(s, WT_BUTTON, scope_sinb, 8); if (i > 0) pop_to(s, i); break;
    }
}

static int is_head_tag(int t)
{
    return t == WT_TITLE || t == WT_META || t == WT_LINK || t == WT_STYLE || t == WT_SCRIPT || t == WT_BASE || t == WT_TEMPLATE;
}

/* texto sin procesar hasta </nombre */
static const char *find_close(const char *p, const char *end, const char *name, uint32_t nl)
{
    while (p < end) {
        if (p[0] == '<' && p[1] == '/' && (uint32_t)(end - p) > nl + 2 && wu_strnieq(p + 2, name, nl)) {
            char c = p[2 + nl];
            if (wu_isspace(c) || c == '>' || c == '/') return p;
        }
        p++;
    }
    return end;
}

static void add_attr_raw(struct ps *s, struct wnode *n, const char *nm, uint32_t nl, const char *v, uint32_t vl, int has_v)
{
    char name[160]; uint32_t k = 0;
    for (; k < nl && k < 159; k++) name[k] = (char)wu_lower(nm[k]);
    name[k] = 0;
    if (wd_attr(n, name)) return;
    struct wb dec = {0, 0, 0, 0};
    if (has_v) entidades(v, vl, &dec, 1);
    wd_set_attr(s->d, n, name, dec.p ? dec.p : "");
    wb_free(&dec);
}

/* SOMA_1098_ENCAJE: un <svg> (o un <math>) sin cerrar se cierra solo en cuanto llega algo de HTML: <div>, <p>, <span>... como dice la norma. En gog.com la
 * hoja de iconos no se cierra y la pagina entera quedaba dentro de un <svg> de 0 x 0 */
static void sale_de_dibujo(struct ps *s, const char *nombre, const struct wnode *el)
{
    static const char *const H[] = { "b", "big", "blockquote", "body", "br", "center", "code", "dd", "div", "dl", "dt", "em", "embed", "h1", "h2", "h3", "h4", "h5", "h6", "head", "hr", "i", "img", "li", "listing", "menu", "meta", "nobr",
        "ol", "p", "pre", "ruby", "s", "small", "span", "strong", "strike", "sub", "sup", "table", "tt", "u", "ul", "var", 0 };
    int k = -1;
    for (int i = s->sp - 1; i > 0 && k < 0; i--) {
        const struct wnode *q = s->stk[i]; if (q->tag == WT_SVG || (q->name && wu_streq(q->name, "math"))) k = i;
        else if (q->tag == WT_TITLE || (q->name && (wu_streq(q->name, "foreignobject") || wu_streq(q->name, "desc") || wu_streq(q->name, "mi") || wu_streq(q->name, "mo") || wu_streq(q->name, "mn") || wu_streq(q->name, "ms") || wu_streq(q->name, "mtext") || wu_streq(q->name, "annotation-xml")))) return;
    }
    if (k < 0 && !s->dib) return;
    int si = wu_streq(nombre, "font") && (wd_attr(el, "color") || wd_attr(el, "face") || wd_attr(el, "size")); for (int i = 0; H[i] && !si; i++) si = wu_streq(H[i], nombre);
    if (!si) return;
    if (k < 0) { if (s->sp > 1) pop_to(s, 1); return; }                /* SOMA_1303: el <svg> es el sitio donde va el trozo: hasta ahi */
    pop_to(s, k); sale_de_dibujo(s, nombre, el);                       /* un <svg> dentro de otro */
}
/* SOMA_1119: 1 = un <!doctype> de ahora; 2 = de los que piden el modo antiguo (la lista de la norma, la que se ve de verdad) */
static int doctype_de(const char *p, const char *e)
{
    static const char *const VIEJOS[] = { "-//w3c//dtd html 3", "-//w3c//dtd html 4.0 transitional//", "-//w3c//dtd html 4.0 frameset//", "-//ietf//dtd html", "-//netscape", "-//microsoft//dtd internet explorer", "-//w3o//dtd", 0 };
    static const char *const SIN[] = { "-//w3c//dtd html 4.01 transitional//", "-//w3c//dtd html 4.01 frameset//", 0 };      /* solo si no dice donde esta su definicion */
    while (p < e && wu_isspace(*p)) p++;
    if (e - p < 4 || !wu_strnieq(p, "html", 4) || (e - p > 4 && !wu_isspace(p[4]))) return 2;
    char t[200]; uint32_t k = 0; int com = 0; for (const char *q = p; q < e && k + 1 < sizeof t; q++) { com += *q == '"' || *q == '\''; t[k++] = (char)wu_lower(*q); } t[k] = 0;
    for (int i = 0; VIEJOS[i]; i++) if (wu_find(t, VIEJOS[i])) return 2;
    for (int i = 0; SIN[i]; i++) if (wu_find(t, SIN[i])) return com < 4 ? 2 : 3;
    if (wu_find(t, "-//w3c//dtd xhtml 1.0 transitional//") || wu_find(t, "-//w3c//dtd xhtml 1.0 frameset//")) return 3;      /* SOMA_1124: "casi normal" */
    return 1;
}
/* SOMA_1126: el analizador lee \r\n y \r como \n (norma de HTML y de XML). Devuelve el mismo texto si no lleva ninguno; si no, una copia que hay que soltar con kfree */
const char *wd_sin_cr(const char *h, uint32_t *n)
{
    uint32_t i = 0; while (i < *n && h[i] != '\r') i++;
    if (i == *n) return h;
    char *d = (char *)kmalloc(*n + 1); if (!d) return h;
    memcpy(d, h, i); uint32_t k = i;
    for (; i < *n; i++) { if (h[i] != '\r') d[k++] = h[i]; else if (i + 1 >= *n || h[i + 1] != '\n') d[k++] = '\n'; }
    d[k] = 0; *n = k; return d;
}
static int s_sin_sombra;                                                 /* se lee para DOMParser o createHTMLDocument */
/* SOMA_1331: la etiqueta que empieza en p (y, si es de texto crudo, su cierre) esta entera */
static int entera(const char *p, const char *end)
{
    if (end - p < 2) return 0;
    if (end - p >= 4 && p[1] == '!' && p[2] == '-' && p[3] == '-') { for (const char *q = p + 4; q + 2 < end; q++) if (q[0] == '-' && q[1] == '-' && q[2] == '>') return 1; return 0; }
    const char *q = p + 1 + (p[1] == '/'), *n = q; if (q < end && !wu_isalpha(*q) && *q != '!' && *q != '?') return q < end;
    while (q < end && !wu_isspace(*q) && *q != '>' && *q != '/') q++;
    const uint32_t l = (uint32_t)(q - n); char c = 0;
    for (; q < end && (c || *q != '>'); q++) if (c) { if (*q == c) c = 0; } else if ((*q == '"' || *q == '\'') && q[-1] == '=') c = *q;
    if (q >= end) return 0;
    static const char *const CRUDO[] = { "script", "style", "textarea", "title", "noscript", "iframe", "xmp", "noembed", "noframes", 0 };
    if (p[1] != '/') for (int i = 0; CRUDO[i]; i++) if (wu_strlen(CRUDO[i]) == l && wu_strnieq(n, CRUDO[i], l)) return find_close(q + 1, end, CRUDO[i], l) < end;
    return 1;
}
static void parse_core(struct ps *s, const char *html, uint32_t len)
{
    const char *p = html, *end = html + len;
    while (p < end) {
        wu_tick();
        if (s->d->ar.fail || (uint32_t)s->d->nodes > (s->frag ? TOPE_NODOS : TOPE_LEER)) break;
        if (*p != '<') {
            const char *q = p; while (q < end && *q != '<') q++;
            if (s->skip_nl && *p == '\n') { p++; }
            s->skip_nl = 0;
            wd_decode_entities(p, (uint32_t)(q - p), &s->txt);
            p = q; continue;
        }
        if (s->trozo && !entera(p, end)) { s->resto = p; break; }         /* SOMA_1331 */
        /* comentarios / doctype / basura */
        if (end - p >= 4 && p[1] == '!' && p[2] == '-' && p[3] == '-') {
            flush_text(s);
            const char *cs = p + 4, *q = cs, *cz;
            if (q < end && *q == '>') { cz = q; p = q + 1; }                                   /* <!--> */
            else if (q + 1 < end && q[0] == '-' && q[1] == '>') { cz = q; p = q + 2; }       /* <!---> */
            else {
                while (q + 2 < end && !(q[0] == '-' && q[1] == '-' && q[2] == '>')) q++;
                if (q + 2 < end) { cz = q; p = q + 3; } else { cz = end; p = end; }
            }
            if (s->keep_comments) {   /* SOMA_188: el comentario queda en el DOM (lit-html, Vue, etc. lo usan como ancla) */
                struct wnode *cm = wd_new_text(s->d, cs, (uint32_t)(cz - cs));
                if (cm) { cm->type = WN_COMMENT; wd_append(cur(s), cm); }
            }
            continue;
        }
        if (p + 1 < end && (p[1] == '!' || p[1] == '?')) {
            flush_text(s);
            const char *q = p + 2; while (q < end && *q != '>') q++;
            /* SOMA_188: "comentario falso" del algoritmo HTML: <?...> (dato con el '?') y <!...> que no es DOCTYPE.
               lit-html marca asi las partes de texto (<?lit$123$>): sin el comentario no rellenaba listas ni contadores */
            if (s->keep_comments && !(p[1] == '!' && end - p >= 9 && wu_strnieq(p + 2, "doctype", 7))) {
                const char *cs = p[1] == '?' ? p + 1 : p + 2;
                struct wnode *cm = wd_new_text(s->d, cs, (uint32_t)(q - cs));
                if (cm) { cm->type = WN_COMMENT; wd_append(cur(s), cm); }
            }
            if (!s->d->dt && !s->d->html && p[1] == '!' && end - p >= 9 && wu_strnieq(p + 2, "doctype", 7)) s->d->dt = (uint8_t)doctype_de(p + 9, q);
            p = q < end ? q + 1 : end; continue;
        }
        int closing = (p + 1 < end && p[1] == '/');
        const char *q = p + 1 + closing;
        if (!(q < end && wu_isalpha(*q))) {
            if (closing && q < end && *q == '>') { p = q + 1; continue; }
            if (closing) { const char *r = q; while (r < end && *r != '>') r++; p = r < end ? r + 1 : end; continue; }
            wb_addc(&s->txt, '<'); p++; continue;
        }
        const char *ns = q; while (q < end && !wu_isspace(*q) && *q != '>' && *q != '/') q++;
        uint32_t nl = (uint32_t)(q - ns);
        flush_text(s);
        int tag = wd_tag_of(ns, nl);
        char lname[160]; uint32_t ll = nl < 159 ? nl : 159;       /* SOMA_1122: con 39 letras se cortaba <correos-cdk-section-automatic-responsive> */
        for (uint32_t i = 0; i < ll; i++) lname[i] = (char)wu_lower(ns[i]);
        lname[ll] = 0;
        if (tag == WT_NONE) tag = wd_tag_of(lname, ll);

        if (closing) {
            const char *r = q; while (r < end && *r != '>') r++;
            p = r < end ? r + 1 : end;
            if (tag == WT_HEAD && s->d->head) s->fin_cab = 1;
            if (tag == WT_HTML || tag == WT_BODY || tag == WT_HEAD) continue;
            if (tag == WT_BR) { ensure_body(s); struct wnode *b = wd_new_elem(s->d, "br", 2); if (b) push(s, b); continue; }
            if (tag == WT_P) {
                if (en_dibujo(s)) for (int i = s->sp - 1; i > 0; i--) if (s->stk[i]->tag == WT_SVG || (s->stk[i]->tag == WT_NONE && wu_streq(s->stk[i]->name, "math"))) { pop_to(s, i); break; }
                int i = in_stack(s, WT_P, scope_stops, 9);
                if (i > 0) pop_to(s, i); else { ensure_body(s); struct wnode *e = wd_new_elem(s->d, "p", 1); if (e) { push(s, e); if (cur(s) == e) s->sp--; } }
                continue;
            }
            if (cierre_cruzado(s, tag, lname)) continue;                     /* SOMA_1127 */
            if (tag == WT_FORM) { int i = in_stack(s, WT_FORM, scope_sinb, 8); if (i > 0 && i == s->sp - 1) s->sp--; else if (i > 0) pila_quita(s, i); continue; }      /* SOMA_1127: </form> solo se lleva el formulario: lo que siga abierto dentro sigue abierto */
            const int *stops = scope_sinb; int ns2 = 8;
            if (tag == WT_LI) { stops = list_stops; ns2 = 7; }
            else if (tag == WT_TD || tag == WT_TH || tag == WT_TR || tag == WT_TBODY || tag == WT_THEAD || tag == WT_TFOOT) { stops = cell_stops; ns2 = 3; }
            else if (tag == WT_TABLE) { stops = cell_stops; ns2 = 1; }
            else if (tag == WT_TEMPLATE) ns2 = 0;
            int idx = -1;
            for (int i = s->sp - 1; i > 0; i--) {
                struct wnode *n = s->stk[i];
                if ((tag != WT_NONE && n->tag == tag) || (tag == WT_NONE && wu_streq(n->name, lname))) { idx = i; break; }
                int stop = 0; for (int k = 0; k < ns2; k++) if (stops[k] == n->tag) stop = 1;
                if (stop) break;
            }
            if (idx > 0) pop_to(s, idx);
            continue;
        }

        /* etiqueta de apertura: atributos */
        struct wnode *el = wd_new_elem(s->d, lname, ll);
        if (!el) { p = end; break; }
        int self_close = 0;
        for (;;) {
            while (q < end && (wu_isspace(*q) || *q == '/')) { if (*q == '/') self_close = 1; q++; if (q < end && wu_isspace(*q)) self_close = 0; }
            if (q >= end || *q == '>') break;
            self_close = 0;
            const char *as = q;
            while (q < end && !wu_isspace(*q) && *q != '=' && *q != '>' && !(*q == '/' && q + 1 < end && q[1] == '>')) q++;
            uint32_t al = (uint32_t)(q - as);
            while (q < end && wu_isspace(*q)) q++;
            if (q < end && *q == '=') {
                q++; while (q < end && wu_isspace(*q)) q++;
                const char *vs; uint32_t vl;
                if (q < end && (*q == '"' || *q == '\'')) {
                    char qc = *q++; vs = q; while (q < end && *q != qc) q++; vl = (uint32_t)(q - vs); if (q < end) q++;
                } else { vs = q; while (q < end && !wu_isspace(*q) && *q != '>') q++; vl = (uint32_t)(q - vs); }
                if (al) add_attr_raw(s, el, as, al, vs, vl, 1);
            } else if (al) add_attr_raw(s, el, as, al, 0, 0, 0);
        }
        p = q < end ? q + 1 : end;
        sale_de_dibujo(s, lname, el);
        /* SOMA_PARCHE_028_UI: dentro de <svg> (contenido foraneo) el cierre "/>" si cuenta: sin esto <path/><path/> quedaban anidados */
        const int foreign_leaf = self_close && (tag == WT_SVG || (tag == WT_NONE && wu_streq(lname, "math")) || en_dibujo(s));      /* SOMA_1303: tambien en un trozo, y no en el HTML de un <foreignObject> */

        /* estructura implicita */
        if (tag == WT_HTML) {
            ensure_html(s);
            if (s->d->html) for (struct wattr *a = el->attrs; a; a = a->next) if (!wd_attr(s->d->html, a->name)) wd_set_attr(s->d, s->d->html, a->name, a->val);
            continue;
        }
        if (tag == WT_HEAD) { if (!s->body_started && !s->d->head) { ensure_head(s); if (s->d->head) for (struct wattr *a = el->attrs; a; a = a->next) wd_set_attr(s->d, s->d->head, a->name, a->val); } continue; }   /* SOMA_1008: con sus atributos */   /* SOMA_188: un <head> tras empezar el cuerpo se ignora */
        if (tag == WT_BODY) {
            if (s->body_started && s->d->body) { for (struct wattr *a = el->attrs; a; a = a->next) if (!wd_attr(s->d->body, a->name)) wd_set_attr(s->d, s->d->body, a->name, a->val); continue; }
            ensure_body(s);
            if (s->d->body) for (struct wattr *a = el->attrs; a; a = a->next) wd_set_attr(s->d, s->d->body, a->name, a->val);
            continue;
        }
        if (!s->frag && !s->body_started) {
            if (is_head_tag(tag) || (tag == WT_NOSCRIPT && !s->fin_cab)) ensure_head(s); else ensure_body(s);
        }
        if (tag == WT_FORM && in_stack(s, WT_FORM, cell_stops, 3) > 0) { int pl = 0; for (int i = s->sp - 1; i > 0; i--) pl |= s->stk[i]->tag == WT_TEMPLATE; if (!pl) continue; }
        if (tag == WT_HR && in_stack(s, WT_SELECT, scope_sinb, 7) > 0) while (cur(s)->tag == WT_OPTION || cur(s)->tag == WT_OPTGROUP) s->sp--;
        if ((tag == WT_SELECT || tag == WT_INPUT) && !en_dibujo(s)) { int i = in_stack(s, WT_SELECT, scope_sinb, 7); if (i > 0) { pop_to(s, i); if (tag == WT_SELECT) continue; } }
        if (parte_de_tabla(tag) && fuera_de_tabla(s)) continue;             /* SOMA_1127: <tr> o <td> sin tabla: no se hace caso de la etiqueta */
        implied_end_for_start(s, tag);
        if (tag == WT_TABLE) for (int i = s->sp - 1; i > 0; i--) { int t = s->stk[i]->tag; if (t == WT_TD || t == WT_TH || t == WT_CAPTION || t == WT_TEMPLATE) break; if (t == WT_TABLE) { pop_to(s, i); break; } }      /* SOMA_1127: una tabla suelta dentro de otra la cierra */
        if (parte_de_tabla(tag)) vuelve_a_tabla(s, tag); else letras_antes(s, tag, lname);      /* SOMA_1127 */
        if (cur(s)->tag == WT_COLGROUP && s->sp > 1 && tag != WT_COL && tag != WT_TEMPLATE) s->sp--;      /* SOMA_1126: <col> suelta abre su <colgroup>, y cualquier otra etiqueta lo cierra */
        if (tag == WT_COL && cur(s)->tag == WT_TABLE) { struct wnode *g = wd_new_elem(s->d, "colgroup", 8); if (g) push(s, g); }
        if ((tag == WT_TD || tag == WT_TH) && cur(s)->tag == WT_TABLE) { struct wnode *tb = wd_new_elem(s->d, "tbody", 5); if (tb) push(s, tb); }
        if (tag == WT_TD || tag == WT_TH) { if (cur(s)->tag == WT_TABLE || cur(s)->tag == WT_TBODY || cur(s)->tag == WT_THEAD || cur(s)->tag == WT_TFOOT) { struct wnode *tr = wd_new_elem(s->d, "tr", 2); if (tr) push(s, tr); } }
        if (tag == WT_TR && cur(s)->tag == WT_TABLE) { struct wnode *tb = wd_new_elem(s->d, "tbody", 5); if (tb) push(s, tb); }
        if (s->sp >= MAX_DEPTH && !(el->flags & WNF_VOID)) s->sp--;
        push(s, el);
        if (es_letra(el, lname) && cur(s) == el && !en_dibujo(s)) af_apunta(s, el);      /* SOMA_1127 */
        if (foreign_leaf) { if (s->sp > 1 && cur(s) == el) s->sp--; continue; }

        /* elementos de texto crudo */
        const int in_svg = tag == WT_TITLE && en_dibujo(s);   /* SOMA_188: <title> de SVG no es el del documento */
        if (in_svg && tag == WT_TITLE) { /* elemento normal dentro de <svg> */ }
        else if (tag == WT_SCRIPT || tag == WT_STYLE || tag == WT_TEXTAREA || tag == WT_TITLE || (tag == WT_NOSCRIPT && !s_sin_sombra) || tag == WT_IFRAME ||      /* SOMA_1127: en DOMParser no hay guiones: <noscript> se lee como lo demas */
            (tag == WT_NONE && (wu_streq(lname, "xmp") || wu_streq(lname, "noembed") || wu_streq(lname, "noframes") || wu_streq(lname, "plaintext")))) {
            const char *close = find_close(p, end, lname, ll);
            if (close > p) {
                if (tag == WT_TEXTAREA || tag == WT_TITLE) {
                    const char *b = p; if (tag == WT_TEXTAREA && *b == '\n') b++;
                    wd_decode_entities(b, (uint32_t)(close - b), &s->txt);
                } else wb_addn(&s->txt, p, (uint32_t)(close - p));
                flush_text(s);
            }
            if (tag == WT_TITLE && el->first && el->first->type == WN_TEXT && !s->d->title) s->d->title = el->first->name;
            p = close;
            if (p < end) { while (p < end && *p != '>') p++; if (p < end) p++; }
            if (s->sp > 1) s->sp--;
            if (tag == WT_SCRIPT && s->escribe && (!wd_attr(el, "src") || !(wd_attr(el, "async") || wd_attr(el, "defer") || wu_strieq(wd_attr(el, "type") ? wd_attr(el, "type") : "", "module")))) { s->guion = el; s->resto = p; break; }      /* SOMA_1331 */
            continue;
        }
        if (tag == WT_PRE || tag == WT_TEXTAREA) s->skip_nl = 1;
    }
    flush_text(s);
}

/* SOMA_1098_ENCAJE: shadow DOM declarativo: <template shadowrootmode="open"> dentro de un elemento es su arbol sombra, sin JavaScript. Solo al leer una pagina, no en innerHTML
 * ni en DOMParser. #decl: attachShadow de ese elemento lo vacia y lo aprovecha en vez de quejarse */
static void sombras_declaradas(struct wdoc *d)
{
    for (struct wnode *n = d->root, *sig; n; n = sig) {
        const char *m; struct wnode *h = n->parent;
        if (n->type == WN_ELEM && n->tag == WT_TEMPLATE && h && h->type == WN_ELEM && !h->shadow && (m = wd_attr(n, "shadowrootmode")) && (wu_strieq(m, "open") || wu_strieq(m, "closed"))) {
            struct wnode *sr = wd_new_elem(d, "#shadow-root", 12); if (!sr) return;
            sr->parent = h; h->shadow = sr; if (h->flags & WNF_INDOC) sr->flags |= WNF_INDOC;
            wd_set_attr(d, sr, "mode", wu_strieq(m, "closed") ? "closed" : "open"); wd_set_attr(d, sr, "#decl", "1"); if (wd_attr(n, "shadowrootdelegatesfocus")) wd_set_attr(d, sr, "#foco", "1");
            while (n->first) { struct wnode *c = n->first; wd_remove(c); wd_append(sr, c); }
            wd_remove(n); d->sombras = 1; sig = wd_walk_next(h, 0); continue;
        }
        sig = wd_walk_next(n, 0);
    }
}
void wd_parse(struct wdoc *d, const char *html, uint32_t len)
{
    struct ps *s = (struct ps *)kmalloc(sizeof(struct ps)); if (!s) return;
    memset(s, 0, sizeof(*s));
    s->d = d; s->stk[0] = d->root; s->sp = 1; s->keep_comments = !web_feat_off("htmlparse");
    const char *suyo = html; html = wd_sin_cr(html, &len);
    parse_core(s, html, len); if (html != suyo) kfree((void *)html);
    if (!d->html) ensure_html(s);
    if (!d->head) ensure_head(s);
    if (!d->body) ensure_body(s);
    wb_free(&s->txt); kfree(s); if (!s_sin_sombra) sombras_declaradas(d);
}

/* SOMA_1303_TROZOS: lo que se ponga dentro de n se lee como dibujo (los nombres, y <circle/> se cierra solo) */
static int en_dibujo_de(const struct wnode *n)
{
    for (const struct wnode *a = n; a && a->type == WN_ELEM; a = a->parent) {
        if (a->tag == WT_NONE && a->name && (wu_streq(a->name, "foreignobject") || wu_streq(a->name, "desc"))) return 0;
        if (a->tag == WT_SVG || (a->f2 & F2_SVG) || (a->tag == WT_NONE && a->name && wu_streq(a->name, "math"))) return 1;
    }
    return 0;
}
void wd_parse_fragment(struct wdoc *d, struct wnode *ctx, const char *html, uint32_t len) { wd_parse_fragment_en(d, ctx, ctx, html, len); }
/* sitio: donde va a ir (outerHTML e insertAdjacentHTML lo leen aparte y luego lo ponen) */
void wd_parse_fragment_en(struct wdoc *d, struct wnode *ctx, const struct wnode *sitio, const char *html, uint32_t len)
{
    struct ps *s = (struct ps *)kmalloc(sizeof(struct ps)); if (!s) return;
    memset(s, 0, sizeof(*s));
    s->d = d; s->stk[0] = ctx; s->sp = 1; s->frag = 1; s->dib = en_dibujo_de(sitio); s->body_started = 1; s->keep_comments = !web_feat_off("htmlparse");
    const char *suyo = html; html = wd_sin_cr(html, &len);
    /* SOMA_1004: dentro de estos todo es texto (textarea.innerHTML = '&lt;b&gt;' es la forma corriente de quitar entidades) */
    if (ctx->tag == WT_TEXTAREA || ctx->tag == WT_TITLE) { wd_decode_entities(html, len, &s->txt); flush_text(s); }
    else if (ctx->tag == WT_STYLE || ctx->tag == WT_SCRIPT) { wb_addn(&s->txt, html, len); flush_text(s); }
    else parse_core(s, html, len);
    if (s->dib && sitio != ctx) for (struct wnode *k = ctx->first; k; k = k->next) if (k->type == WN_ELEM && (k->tag == WT_NONE || k->tag == WT_A || k->tag == WT_TITLE || k->tag == WT_STYLE)) k->f2 |= F2_SVG;      /* aun no cuelga de su <svg> */
    wb_free(&s->txt); kfree(s); if (html != suyo) kfree((void *)html);
}

#include "web_escribe.inc"
/* SOMA_971_DOCUMENTOS: DOMParser y createHTMLDocument dan un documento de verdad (otro nodo WN_DOC, fuera de la pagina: sin WNF_INDOC) */
struct wnode *xml_elem(struct wdoc *d, const char *nm, uint32_t l)
{
    struct wnode *n = wd_new_elem(d, nm, l); if (!n) return 0;
    char *q = (char *)n->name; for (uint32_t i = 0; i < l; i++) q[i] = nm[i];
    n->flags = (uint16_t)((n->flags & ~WNF_VOID) | WNF_XML); return n;
}
static int xml_blanco(char c) { return c == ' ' || c == '\n' || c == '\t' || c == '\r'; }
static int xml_lee(struct wdoc *d, struct wnode *r, const char *p, uint32_t len)
{
    const char *e = p + len; struct wnode *c = r; int hondo = 0, raiz = 0;
    if (len >= 3 && !memcmp(p, "\xEF\xBB\xBF", 3)) p += 3;
    while (p < e) {
        const char *q = p;
        if (*p != '<') {
            while (p < e && *p != '<') p++;
            if (c == r) { for (; q < p; q++) if (!xml_blanco(*q)) return 0; continue; }
            struct wb b = {0}; wd_decode_entities(q, (uint32_t)(p - q), &b); struct wnode *t = wd_new_text(d, b.p ? b.p : "", b.len); wb_free(&b); if (t) wd_append(c, t); continue;
        }
        if (e - p >= 4 && !memcmp(p, "<!--", 4)) { p += 4; q = p; while (p + 2 < e && memcmp(p, "-->", 3)) p++; if (p + 2 >= e) return 0; struct wnode *t = wd_new_text(d, q, (uint32_t)(p - q)); if (t) { t->type = WN_COMMENT; wd_append(c, t); } p += 3; continue; }
        if (e - p >= 9 && !memcmp(p, "<![CDATA[", 9)) { p += 9; q = p; while (p + 2 < e && memcmp(p, "]]>", 3)) p++; if (p + 2 >= e || c == r) return 0; struct wnode *t = wd_new_text(d, q, (uint32_t)(p - q)); if (t) wd_append(c, t); p += 3; continue; }
        if (p[1] == '?') { while (p + 1 < e && !(p[0] == '?' && p[1] == '>')) p++; if (p + 1 >= e) return 0; p += 2; continue; }
        if (p[1] == '!') { int k = 0; while (p < e && !(*p == '>' && k <= 0)) { if (*p == '[') k++; else if (*p == ']') k--; p++; } if (p >= e) return 0; p++; continue; }
        if (p[1] == '/') {
            p += 2; q = p; while (p < e && *p != '>' && !xml_blanco(*p)) p++;
            if (c == r || wu_strlen(c->name) != (uint32_t)(p - q) || memcmp(c->name, q, (uint32_t)(p - q))) return 0;
            while (p < e && *p != '>') p++;
            if (p >= e) return 0;
            p++; c = c->parent; hondo--; continue;
        }
        p++; q = p; while (p < e && !xml_blanco(*p) && *p != '>' && *p != '/') p++;
        if (p == q || (c == r && raiz) || hondo > 400) return 0;
        struct wnode *n = xml_elem(d, q, (uint32_t)(p - q)); if (!n) return 0;
        for (;;) {
            while (p < e && xml_blanco(*p)) p++;
            if (p >= e) return 0;
            if (*p == '>' || *p == '/') break;
            q = p; while (p < e && *p != '=' && !xml_blanco(*p) && *p != '>') p++;
            char nm[128]; uint32_t l = (uint32_t)(p - q); if (l >= sizeof nm) l = sizeof nm - 1; memcpy(nm, q, l); nm[l] = 0;
            while (p < e && xml_blanco(*p)) p++;
            if (p >= e || *p != '=') return 0;
            p++; while (p < e && xml_blanco(*p)) p++;
            if (p >= e || (*p != '"' && *p != '\'')) return 0;
            char com = *p++; q = p; while (p < e && *p != com) p++;
            if (p >= e) return 0;
            struct wb b = {0}; wd_decode_entities(q, (uint32_t)(p - q), &b); wd_set_attr(d, n, nm, b.p ? b.p : ""); wb_free(&b); p++;
        }
        wd_append(c, n); if (c == r) raiz = 1;
        if (*p == '/') { p++; if (p >= e || *p != '>') return 0; } else { c = n; hondo++; }
        p++;
    }
    return c == r && raiz;
}
struct wnode *wd_doc_nuevo(struct wdoc *d, const char *t, uint32_t len, int xml)
{
    struct wnode *r = (struct wnode *)wa_zalloc(&d->ar, sizeof(struct wnode)); if (!r) return 0;
    r->type = WN_DOC; r->name = "#document"; r->uid = ++d->next_uid; if (xml) r->flags |= WNF_XML;
    if (xml) { if (!t) return r; const char *x = wd_sin_cr(t, &len); int bien = xml_lee(d, r, x, len); if (x != t) kfree((void *)x); return bien ? r : 0; }
    struct wdoc *o = (struct wdoc *)kmalloc(sizeof *o), *m; if (!o) return 0;
    *o = *d; d->root = r; d->html = d->head = d->body = 0;             /* el analizador escribe en el documento: luego se deja como estaba, menos la memoria */
    s_sin_sombra++; wd_parse(d, t ? t : "", len); s_sin_sombra--;
    m = (struct wdoc *)kmalloc(sizeof *m); if (!m) { d->root = o->root; d->html = o->html; d->head = o->head; d->body = o->body; kfree(o); return r; }
    *m = *d; *d = *o; d->ar = m->ar; d->nodes = m->nodes; d->next_uid = m->next_uid; memcpy(&d->cad, &m->cad, __builtin_offsetof(struct wdoc, sigd) - __builtin_offsetof(struct wdoc, cad)); kfree(o); kfree(m);
    return r;
}

/* ------------------------------------------------------------ SOMA_972_CONTROLES */
void wd_foco(struct wdoc *d, struct wnode *n)
{
    struct wnode *v = d->focus; if (wd_cambio && v != n && (v || n)) wd_cambio(d, v ? v : n, 8, 0, (const char *)(v ? n : 0), 0);   /* SOMA_994 */
    if (v) v->flags &= (uint16_t)~WNF_FOCUS;
    for (struct wnode *a = v; a; a = a->parent) a->f2 &= (uint16_t)~(F2_FOCO_D | F2_FOCO_V);
    d->focus = n; if (n) n->flags |= WNF_FOCUS;
    for (struct wnode *a = n; a; a = a->parent) a->f2 |= F2_FOCO_D;
}
const char *wd_aviso(const struct wdoc *d, const struct wnode *n) { if (n->f2 & F2_MALO) for (const struct waviso *a = d->avisos; a; a = a->next) if (a->n == n) return a->txt ? a->txt : ""; return ""; }
void wd_aviso_pon(struct wdoc *d, struct wnode *n, const char *txt)
{
    struct waviso *a = d->avisos; while (a && a->n != n) a = a->next;
    if (!txt || !*txt) { n->f2 &= (uint16_t)~F2_MALO; return; }
    if (a && a->txt && wu_streq(a->txt, txt)) { n->f2 |= F2_MALO; return; }
    if (!a) { a = (struct waviso *)wa_alloc(&d->ar, sizeof *a); if (!a) return; a->n = n; a->next = d->avisos; d->avisos = a; }
    a->txt = wa_strndup(&d->ar, txt, wu_strlen(txt)); n->f2 |= F2_MALO;
}
struct wnode *wd_formulario(struct wnode *n)
{
    const char *f = n && n->type == WN_ELEM ? wd_attr(n, "form") : 0;
    if (f && *f) { struct wnode *r = n; while (r->parent) r = r->parent; struct wnode *q = wd_by_id(r, f); return q && q->tag == WT_FORM ? q : 0; }
    for (; n; n = n->parent) if (n->type == WN_ELEM && n->tag == WT_FORM) return n;
    return 0;
}

/* ------------------------------------------------- la opcion elegida de un <select>. Aqui y no en web_layout.c: tambien la usa jsrun, que no maqueta */
static void reune_op(struct wnode *n, struct wnode **out, int *cnt, int max)
{
    for (struct wnode *c = n->first; c; c = c->next) if (c->type == WN_ELEM) { if (c->tag == WT_OPTION) { if (*cnt < max) out[(*cnt)++] = c; } else if (c->tag == WT_OPTGROUP) reune_op(c, out, cnt, max); }
}
/* SOMA_1122: cual es la opcion elegida lo sabe la opcion (WNF_CHECKED), no un numero en la lista: al meter o quitar otras sigue siendo ella. Con la lista tocada, una
 * opcion nueva que viene con selected se queda elegida; y quitar la elegida, o meter una cuando se habia puesto -1, vuelve a la primera que se pueda (HTML, "ask for a reset") */
int wl_select_index(struct wnode *n)
{
    struct wnode *o[1024]; int c = 0, q = -1, nuevas = 0; reune_op(n, o, &c, 1024); const char *z = wd_attr(n, "size"); const int tocada = (n->flags & WNF_EDITED) != 0;
    if (wd_attr(n, "multiple")) { for (int i = 0; i < c; i++) if ((o[i]->flags & WNF_EDITED) ? (o[i]->flags & WNF_CHECKED) != 0 : wd_attr(o[i], "selected") != 0) return i; return -1; }
    for (int i = 0; i < c; i++) if (!(o[i]->flags & WNF_EDITED)) { nuevas = 1; if (wd_attr(o[i], "selected")) q = i; }
    if (q >= 0) return q;
    for (int i = 0; i < c; i++) if ((o[i]->flags & (WNF_EDITED | WNF_CHECKED)) == (WNF_EDITED | WNF_CHECKED)) q = i;
    if (q >= 0) return q;
    if ((tocada && n->sel < 0 && n->sel_anc == c && !nuevas) || (z && wu_atoi(z) > 1)) return -1;
    for (int i = 0; i < c; i++) if (!wd_attr(o[i], "disabled") && !(o[i]->parent && o[i]->parent->tag == WT_OPTGROUP && wd_attr(o[i]->parent, "disabled"))) return i;
    return -1;
}
void wl_select_pon(struct wnode *n, int i)                               /* elige la i-esima (fuera de la lista: ninguna). No vale para una multiple */
{
    struct wnode *o[1024]; int c = 0; reune_op(n, o, &c, 1024); if (i < 0 || i >= c) i = -1;
    for (int k = 0; k < c; k++) o[k]->flags = (uint16_t)((o[k]->flags & ~WNF_CHECKED) | WNF_EDITED | (k == i ? WNF_CHECKED : 0));
    n->sel = i; n->sel_anc = c; n->flags |= WNF_EDITED;
}
