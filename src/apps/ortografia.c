/* SOMA_454_ORTOGRAFIA: corrector ortografico (ver ortografia.h). Lee el formato de Hunspell tal cual lo usa el diccionario es_ES
 * (banderas de un caracter UTF-8, PFX/SFX con condiciones y producto cruzado, sufijos dobles por clases de continuacion, REP, MAP y
 * TRY) y comprueba como Hunspell: la palabra tal cual, quitando un sufijo (o dos), un prefijo, o un prefijo y un sufijo. */
#include "ortografia.h"
#include "hoja_core.h"

/* ------------------------------------------------------------------------------------------------ utilidades */
static void mcpy(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void mset(void *d, int v, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = (uint8_t)v; }
uint32_t or_utf8(const char *s, uint32_t n, uint32_t *i)
{
    const uint8_t *p = (const uint8_t *)s; uint32_t k = *i, c = p[k];
    if (c < 0x80) { *i = k + 1; return c; }
    int m = c >= 0xF8 ? 0 : c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 ? 1 : 0;
    if (!m || k + (uint32_t)m >= n) { *i = k + 1; return 0xFFFD; }
    uint32_t v = c & (0x3Fu >> m);
    for (int j = 1; j <= m; j++) { uint8_t b = p[k + (uint32_t)j]; if ((b & 0xC0) != 0x80) { *i = k + 1; return 0xFFFD; } v = (v << 6) | (b & 0x3Fu); }
    *i = k + 1 + (uint32_t)m;
    return v;
}
static uint32_t pon8(uint32_t c, char *o)
{
    if (c < 0x80) { o[0] = (char)c; return 1; }
    if (c < 0x800) { o[0] = (char)(0xC0 | (c >> 6)); o[1] = (char)(0x80 | (c & 63)); return 2; }
    if (c < 0x10000) { o[0] = (char)(0xE0 | (c >> 12)); o[1] = (char)(0x80 | ((c >> 6) & 63)); o[2] = (char)(0x80 | (c & 63)); return 3; }
    o[0] = (char)(0xF0 | (c >> 18)); o[1] = (char)(0x80 | ((c >> 12) & 63)); o[2] = (char)(0x80 | ((c >> 6) & 63)); o[3] = (char)(0x80 | (c & 63)); return 4;
}
static uint32_t minus(uint32_t c)
{
    if (c >= 'A' && c <= 'Z') return c + 32;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;
    if (c >= 0x100 && c <= 0x17F && c != 0x130 && c != 0x131 && c != 0x138 && c != 0x149 && c != 0x178) {
        int par = (c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E);   /* en esos tramos la mayuscula es la impar */
        if (par ? (c & 1) : !(c & 1)) return c + 1;
    }
    if (c == 0x178) return 0xFF;
    return c;
}
static uint32_t mayus(uint32_t c)
{
    if (c >= 'a' && c <= 'z') return c - 32;
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return c - 32;
    if (c == 0xFF) return 0x178;
    if (c >= 0x100 && c <= 0x17F && c != 0x130 && c != 0x131 && c != 0x138 && c != 0x149) {
        int par = (c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E);
        if (par ? !(c & 1) : (c & 1)) return c - 1;
    }
    return c;
}
static int es_mayus(uint32_t c) { return minus(c) != c; }
int or_es_letra(uint32_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0x24F && c != 0xD7 && c != 0xF7); }

/* ------------------------------------------------------------------------------------------------ datos */
struct ent { uint32_t w, fl, sig; uint16_t nw, nfl; uint8_t personal; };   /* palabra (bytes en txt) y banderas (en pool) */
struct cel { uint8_t tipo, n; uint32_t off; };                  /* condicion: 0 cualquiera, 1 [..], 2 [^..], 3 la letra */
struct regla { uint32_t flag, strip, add, cont, cond; uint8_t sfx, cruz, nstrip, nadd, ncont, ncond; };
struct rep { uint32_t de, a; uint8_t nde, na; };
struct indice { uint32_t cp, ini, n; };                         /* reglas con la misma ultima (o primera) letra de add */
struct or_dic {
    char *txt; uint32_t ntxt, captxt;                           /* palabras (UTF-8) */
    uint32_t *pool; uint32_t npool, cappool;                    /* banderas, letras de las reglas, conjuntos */
    struct ent *e; uint32_t ne, cape;
    uint32_t *tab; uint32_t mtab;                               /* hash: indice + 1 de e (0 = vacio) */
    struct regla *r; uint32_t nr, capr;
    struct cel *c; uint32_t nc, capc;
    struct rep *rep; uint32_t nrep, caprep;
    uint32_t cruz_fl[256]; uint8_t cruz_v[256]; uint32_t ncruz;    /* el producto cruzado de cada bandera (de su cabecera) */
    uint32_t *orden; struct indice *isfx, *ipfx; uint32_t nisfx, nipfx; uint32_t sfx_vacio_ini, sfx_vacio_n, pfx_vacio_ini, pfx_vacio_n;
    uint32_t *cont_de; struct indice *icont; uint32_t nicont;   /* para cada bandera, las reglas que la admiten detras */
    uint32_t try_[96]; uint32_t ntry;
    uint32_t mapa[16][12]; uint8_t nmapa[16]; uint32_t nmap;
    uint32_t npers;
};
static int crece(void **p, uint32_t *cap, uint32_t need, uint32_t tam)
{
    if (need <= *cap) return 0;
    uint32_t nc = *cap ? *cap : 64; while (nc < need) nc *= 2;
    void *q = hj_alloc(nc * tam); if (!q) return -1;
    if (*p) { mcpy(q, *p, *cap * tam); hj_free(*p); }
    *p = q; *cap = nc; return 0;
}
static int pool_pon(struct or_dic *d, const uint32_t *v, uint32_t n, uint32_t *off)
{
    if (crece((void **)&d->pool, &d->cappool, d->npool + n + 1, 4)) return -1;
    *off = d->npool; mcpy(d->pool + d->npool, v, n * 4); d->npool += n;
    return 0;
}
static uint32_t hash(const char *s, uint32_t n) { uint32_t h = 2166136261u; for (uint32_t i = 0; i < n; i++) { h ^= (uint8_t)s[i]; h *= 16777619u; } return h ? h : 1; }
static int igual(const struct or_dic *d, const struct ent *e, const char *s, uint32_t n) { if (e->nw != n) return 0; const char *t = d->txt + e->w; for (uint32_t i = 0; i < n; i++) if (t[i] != s[i]) return 0; return 1; }
static struct ent *busca(const struct or_dic *d, const char *s, uint32_t n)
{
    uint32_t h = hash(s, n), k = h & (d->mtab - 1);
    for (;;) {
        uint32_t x = d->tab[k]; if (!x) return 0;
        struct ent *e = &d->e[x - 1];
        if (e->sig == h && igual(d, e, s, n)) return e;
        k = (k + 1) & (d->mtab - 1);
    }
}
/* anade (o junta las banderas de) una raiz */
static struct ent *pon(struct or_dic *d, const char *s, uint32_t n, const uint32_t *fl, uint32_t nfl)
{
    if (n == 0 || n > 4 * OR_MAXW) return 0;
    struct ent *e = busca(d, s, n);
    if (e) {
        if (!nfl) return e;
        uint32_t nuevo[256], k = 0;
        for (uint32_t i = 0; i < e->nfl && k < 256; i++) nuevo[k++] = d->pool[e->fl + i];
        for (uint32_t i = 0; i < nfl && k < 256; i++) { int ya = 0; for (uint32_t j = 0; j < k; j++) if (nuevo[j] == fl[i]) ya = 1; if (!ya) nuevo[k++] = fl[i]; }
        uint32_t off; if (pool_pon(d, nuevo, k, &off)) return 0;
        e->fl = off; e->nfl = (uint16_t)k; return e;
    }
    if (d->ne + 1 > d->mtab / 2) return 0;                      /* la tabla no crece: se hizo con sitio de sobra */
    if (crece((void **)&d->e, &d->cape, d->ne + 1, sizeof(struct ent))) return 0;
    if (crece((void **)&d->txt, &d->captxt, d->ntxt + n, 1)) return 0;
    e = &d->e[d->ne];
    e->w = d->ntxt; e->nw = (uint16_t)n; mcpy(d->txt + d->ntxt, s, n); d->ntxt += n;
    e->sig = hash(s, n); e->personal = 0; e->nfl = 0; e->fl = 0;
    if (nfl && pool_pon(d, fl, nfl, &e->fl)) return 0;
    e->nfl = (uint16_t)nfl;
    uint32_t k = e->sig & (d->mtab - 1); while (d->tab[k]) k = (k + 1) & (d->mtab - 1);
    d->tab[k] = ++d->ne;
    return e;
}
static int tiene(const struct or_dic *d, const struct ent *e, uint32_t f) { for (uint32_t i = 0; i < e->nfl; i++) if (d->pool[e->fl + i] == f) return 1; return 0; }

/* ------------------------------------------------------------------------------------------------ leer el .aff y el .dic */
struct linea { const char *s; uint32_t n; };
static int sig_linea(const char *t, uint32_t n, uint32_t *i, struct linea *l)
{
    if (*i >= n) return 0;
    uint32_t a = *i; while (*i < n && t[*i] != '\n') (*i)++;
    uint32_t b = *i; if (*i < n) (*i)++;
    while (b > a && (t[b - 1] == '\r' || t[b - 1] == ' ' || t[b - 1] == '\t')) b--;
    l->s = t + a; l->n = b - a; return 1;
}
static int campos(struct linea l, struct linea *f, int max)      /* separa por espacios */
{
    int k = 0; uint32_t i = 0;
    while (i < l.n && k < max) {
        while (i < l.n && (l.s[i] == ' ' || l.s[i] == '\t')) i++;
        if (i >= l.n) break;
        uint32_t a = i; while (i < l.n && l.s[i] != ' ' && l.s[i] != '\t') i++;
        f[k].s = l.s + a; f[k].n = i - a; k++;
    }
    return k;
}
static int es(struct linea l, const char *w) { uint32_t i = 0; for (; w[i]; i++) if (i >= l.n || l.s[i] != w[i]) return 0; return i == l.n; }
static uint32_t cps(struct linea l, uint32_t *o, uint32_t max) { uint32_t i = 0, k = 0; while (i < l.n && k < max) o[k++] = or_utf8(l.s, l.n, &i); return k; }
static int numero(struct linea l) { int v = 0; for (uint32_t i = 0; i < l.n; i++) { if (l.s[i] < '0' || l.s[i] > '9') return -1; v = v * 10 + (l.s[i] - '0'); } return l.n ? v : -1; }
static int lee_cond(struct or_dic *d, struct linea l, struct regla *r)
{
    uint32_t c[128]; uint32_t n = cps(l, c, 128);
    r->cond = d->nc; r->ncond = 0;
    if (n == 1 && c[0] == '.') return 0;
    for (uint32_t i = 0; i < n;) {
        if (crece((void **)&d->c, &d->capc, d->nc + 1, sizeof(struct cel))) return -1;
        struct cel *e = &d->c[d->nc];
        if (c[i] == '[') {
            uint32_t j = i + 1; int neg = 0; if (j < n && c[j] == '^') { neg = 1; j++; }
            uint32_t a = j; while (j < n && c[j] != ']') j++;
            if (j >= n) return -1;
            e->tipo = (uint8_t)(neg ? 2 : 1); e->n = (uint8_t)(j - a > 255 ? 255 : j - a);
            if (pool_pon(d, c + a, e->n, &e->off)) return -1;
            i = j + 1;
        } else if (c[i] == '.') { e->tipo = 0; e->n = 0; e->off = 0; i++; }
        else { e->tipo = 3; e->n = 1; if (pool_pon(d, &c[i], 1, &e->off)) return -1; i++; }
        d->nc++; if (++r->ncond > 60) return -1;
    }
    return 0;
}
static int cel_ok(const struct or_dic *d, const struct cel *e, uint32_t c)
{
    if (e->tipo == 0) return 1;
    if (e->tipo == 3) return d->pool[e->off] == c;
    int en = 0; for (uint32_t i = 0; i < e->n; i++) if (d->pool[e->off + i] == c) { en = 1; break; }
    return e->tipo == 1 ? en : !en;
}
static int cond_ok(const struct or_dic *d, const struct regla *r, const uint32_t *w, uint32_t n)
{
    if (r->ncond > n) return 0;
    uint32_t base = r->sfx ? n - r->ncond : 0;
    for (uint32_t i = 0; i < r->ncond; i++) if (!cel_ok(d, &d->c[r->cond + i], w[base + i])) return 0;
    return 1;
}
static void ordena(uint32_t *v, uint32_t n, const uint32_t *clave)   /* por clave (estable; Shell sort con insercion final) */
{
    for (uint32_t gap = n / 2; gap > 0; gap /= 2)
        for (uint32_t i = gap; i < n; i++) { uint32_t t = v[i], j = i; while (j >= gap && clave[v[j - gap]] > clave[t]) { v[j] = v[j - gap]; j -= gap; } v[j] = t; }
}
static int haz_indice(struct or_dic *d)
{
    uint32_t *clave = (uint32_t *)hj_alloc((d->nr + 1) * 4); d->orden = (uint32_t *)hj_alloc((d->nr + 1) * 4);
    d->isfx = (struct indice *)hj_alloc((d->nr + 1) * sizeof(struct indice)); d->ipfx = (struct indice *)hj_alloc((d->nr + 1) * sizeof(struct indice));
    if (!clave || !d->orden || !d->isfx || !d->ipfx) { if (clave) hj_free(clave); return -1; }
    /* orden: primero los sufijos sin add, luego los sufijos por su ultima letra, luego igual los prefijos */
    for (uint32_t i = 0; i < d->nr; i++) {
        const struct regla *r = &d->r[i];
        uint32_t letra = !r->nadd ? 0 : r->sfx ? d->pool[r->add + r->nadd - 1] : d->pool[r->add];
        clave[i] = (r->sfx ? 0 : 0x80000000u) | (letra & 0x7FFFFFFFu);
        d->orden[i] = i;
    }
    ordena(d->orden, d->nr, clave);
    d->nisfx = d->nipfx = 0; d->sfx_vacio_n = d->pfx_vacio_n = 0; d->sfx_vacio_ini = d->pfx_vacio_ini = 0;
    for (uint32_t i = 0; i < d->nr;) {
        uint32_t k = clave[d->orden[i]], j = i; while (j < d->nr && clave[d->orden[j]] == k) j++;
        int sfx = !(k & 0x80000000u); uint32_t letra = k & 0x7FFFFFFFu;
        if (!letra) { if (sfx) { d->sfx_vacio_ini = i; d->sfx_vacio_n = j - i; } else { d->pfx_vacio_ini = i; d->pfx_vacio_n = j - i; } }
        else { struct indice *x = sfx ? &d->isfx[d->nisfx++] : &d->ipfx[d->nipfx++]; x->cp = letra; x->ini = i; x->n = j - i; }
        i = j;
    }
    hj_free(clave);
    /* para los sufijos dobles: por cada bandera, las reglas que la llevan en su continuacion */
    uint32_t total = 0; for (uint32_t i = 0; i < d->nr; i++) total += d->r[i].ncont;
    d->cont_de = (uint32_t *)hj_alloc((total + 1) * 4); d->icont = (struct indice *)hj_alloc((total + 1) * sizeof(struct indice));
    if (!d->cont_de || !d->icont) return -1;
    d->nicont = 0; uint32_t k = 0;
    for (uint32_t i = 0; i < d->nr; i++) for (uint32_t c = 0; c < d->r[i].ncont; c++) {
        uint32_t f = d->pool[d->r[i].cont + c], x;
        for (x = 0; x < d->nicont && d->icont[x].cp != f; x++) {}
        if (x == d->nicont) { d->icont[x].cp = f; d->icont[x].n = 0; d->nicont++; }
        d->icont[x].n++;
    }
    for (uint32_t x = 0; x < d->nicont; x++) { d->icont[x].ini = k; k += d->icont[x].n; d->icont[x].n = 0; }
    for (uint32_t i = 0; i < d->nr; i++) for (uint32_t c = 0; c < d->r[i].ncont; c++) {
        uint32_t f = d->pool[d->r[i].cont + c], x;
        for (x = 0; x < d->nicont && d->icont[x].cp != f; x++) {}
        d->cont_de[d->icont[x].ini + d->icont[x].n++] = i;
    }
    return 0;
}
static const struct indice *indice_de(const struct indice *v, uint32_t n, uint32_t cp)
{
    uint32_t a = 0, b = n;
    while (a < b) { uint32_t m = (a + b) / 2; if (v[m].cp < cp) a = m + 1; else b = m; }
    return a < n && v[a].cp == cp ? &v[a] : 0;
}
struct or_dic *or_carga(const char *aff, uint32_t naff, const char *dic, uint32_t ndic)
{
    if (!aff || !dic) return 0;
    struct or_dic *d = (struct or_dic *)hj_alloc(sizeof *d);
    if (!d) return 0;
    mset(d, 0, sizeof *d);
    uint32_t i = 0; struct linea l, f[8];
    /* el .aff */
    while (sig_linea(aff, naff, &i, &l)) {
        int k = campos(l, f, 8);
        if (k < 2 || f[0].s[0] == '#') continue;
        if (es(f[0], "TRY")) { d->ntry = cps(f[1], d->try_, 96); continue; }
        if (es(f[0], "REP") && k >= 3) {
            if (crece((void **)&d->rep, &d->caprep, d->nrep + 1, sizeof(struct rep))) goto mal;
            struct rep *r = &d->rep[d->nrep++];
            uint32_t a[32], b[32], na = cps(f[1], a, 32), nb = cps(f[2], b, 32);
            for (uint32_t q = 0; q < nb; q++) if (b[q] == '_') b[q] = ' ';
            if (pool_pon(d, a, na, &r->de) || pool_pon(d, b, nb, &r->a)) goto mal;
            r->nde = (uint8_t)na; r->na = (uint8_t)nb;
            continue;
        }
        if (es(f[0], "MAP") && k >= 2 && numero(f[1]) < 0 && d->nmap < 16) {
            d->nmapa[d->nmap] = (uint8_t)cps(f[1], d->mapa[d->nmap], 12); d->nmap++;
            continue;
        }
        if ((es(f[0], "PFX") || es(f[0], "SFX")) && k >= 4) {
            int sfx = f[0].s[0] == 'S';
            uint32_t fl; uint32_t q = 0; fl = or_utf8(f[1].s, f[1].n, &q);
            if (k == 4 && numero(f[3]) >= 0 && (es(f[2], "Y") || es(f[2], "N"))) {   /* cabecera: el producto cruzado de la bandera */
                uint32_t x; for (x = 0; x < d->ncruz && d->cruz_fl[x] != (fl | (uint32_t)sfx << 31); x++) {}
                if (x == d->ncruz && d->ncruz < 256) d->ncruz++;
                if (x < 256) { d->cruz_fl[x] = fl | (uint32_t)sfx << 31; d->cruz_v[x] = (uint8_t)es(f[2], "Y"); }
                continue;
            }
            if (crece((void **)&d->r, &d->capr, d->nr + 1, sizeof(struct regla))) goto mal;
            struct regla *r = &d->r[d->nr]; mset(r, 0, sizeof *r);
            r->sfx = (uint8_t)sfx; r->flag = fl; r->cruz = 1;
            for (uint32_t x = 0; x < d->ncruz; x++) if (d->cruz_fl[x] == (fl | (uint32_t)sfx << 31)) r->cruz = d->cruz_v[x];
            uint32_t s[32], a[64], cn[64];
            uint32_t ns = es(f[2], "0") ? 0 : cps(f[2], s, 32);
            struct linea add = f[3], cont = { 0, 0 };
            for (uint32_t z = 0; z < add.n; z++) if (add.s[z] == '/') { cont.s = add.s + z + 1; cont.n = add.n - z - 1; add.n = z; break; }
            uint32_t na = (add.n == 1 && add.s[0] == '0') ? 0 : cps(add, a, 64), nc = cont.n ? cps(cont, cn, 64) : 0;
            if (ns > 32 || na > 64) goto mal;
            if (pool_pon(d, s, ns, &r->strip) || pool_pon(d, a, na, &r->add) || pool_pon(d, cn, nc, &r->cont)) goto mal;
            r->nstrip = (uint8_t)ns; r->nadd = (uint8_t)na; r->ncont = (uint8_t)nc;
            struct linea cond = k >= 5 ? f[4] : (struct linea){ ".", 1 };
            if (lee_cond(d, cond, r)) goto mal;
            d->nr++;
            continue;
        }
    }
    /* el .dic: la primera linea es la cuenta */
    i = 0;
    if (!sig_linea(dic, ndic, &i, &l)) goto mal;
    { int cuenta = numero(l); if (cuenta < 0) goto mal;
      uint32_t m = 1024; while (m < (uint32_t)cuenta * 2u + 65536u) m *= 2;
      d->mtab = m; d->tab = (uint32_t *)hj_alloc(m * 4); if (!d->tab) goto mal; mset(d->tab, 0, m * 4);
      if (crece((void **)&d->e, &d->cape, (uint32_t)cuenta + 16, sizeof(struct ent))) goto mal;
      if (crece((void **)&d->txt, &d->captxt, ndic, 1)) goto mal; }
    while (sig_linea(dic, ndic, &i, &l)) {
        if (!l.n) continue;
        uint32_t corte = l.n, z;
        for (z = 0; z < l.n; z++) { if (l.s[z] == '/' && z > 0 && l.s[z - 1] != '\\') { corte = z; break; } if (l.s[z] == '\t') { corte = z; break; } }
        uint32_t fl[128], nfl = 0;
        if (corte < l.n && l.s[corte] == '/') {
            uint32_t q = corte + 1, fin = q; while (fin < l.n && l.s[fin] != ' ' && l.s[fin] != '\t') fin++;
            while (q < fin && nfl < 128) fl[nfl++] = or_utf8(l.s, fin, &q);
        }
        (void)pon(d, l.s, corte, fl, nfl);
    }
    if (haz_indice(d)) goto mal;
    return d;
mal:
    or_libera(d);
    return 0;
}
void or_libera(struct or_dic *d)
{
    if (!d) return;
    void *v[] = { d->txt, d->pool, d->e, d->tab, d->r, d->c, d->rep, d->orden, d->isfx, d->ipfx, d->cont_de, d->icont };
    for (unsigned k = 0; k < sizeof v / sizeof v[0]; k++) if (v[k]) hj_free(v[k]);
    hj_free(d);
}
uint32_t or_palabras(const struct or_dic *d) { return d ? d->ne - d->npers : 0; }

/* ------------------------------------------------------------------------------------------------ comprobar */
static struct ent *busca_cp(const struct or_dic *d, const uint32_t *w, uint32_t n)
{
    char b[4 * OR_MAXW + 8]; uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) { if (k + 4 > sizeof b) return 0; k += pon8(w[i], b + k); }
    return busca(d, b, k);
}
/* quitar un sufijo (y, si hace falta, el de dentro: sufijos dobles); pfx: la bandera del prefijo ya quitado (0 = ninguno) */
static int por_sufijo(const struct or_dic *d, const uint32_t *w, uint32_t n, uint32_t pfx)
{
    uint32_t s[OR_MAXW + 40];
    for (int vuelta = 0; vuelta < 2; vuelta++) {
        uint32_t ini, cuantas;
        if (vuelta == 0) { ini = d->sfx_vacio_ini; cuantas = d->sfx_vacio_n; }
        else { const struct indice *x = n ? indice_de(d->isfx, d->nisfx, w[n - 1]) : 0; if (!x) continue; ini = x->ini; cuantas = x->n; }
        for (uint32_t q = 0; q < cuantas; q++) {
            const struct regla *r = &d->r[d->orden[ini + q]];
            if (r->nadd >= n || (pfx && !r->cruz)) continue;
            const uint32_t *a = d->pool + r->add; int ok = 1;
            for (uint32_t z = 0; z < r->nadd; z++) if (w[n - r->nadd + z] != a[z]) { ok = 0; break; }
            if (!ok) continue;
            uint32_t m = n - r->nadd; if (m + r->nstrip > OR_MAXW + 32) continue;
            mcpy(s, w, m * 4); mcpy(s + m, d->pool + r->strip, r->nstrip * 4); m += r->nstrip;
            if (!cond_ok(d, r, s, m)) continue;
            const struct ent *e = busca_cp(d, s, m);
            if (e && tiene(d, e, r->flag) && (!pfx || tiene(d, e, pfx))) return 1;
            /* sufijo doble: r es el de fuera; dentro, una regla que lo admita en su continuacion */
            if (pfx) continue;
            uint32_t x;
            for (x = 0; x < d->nicont && d->icont[x].cp != r->flag; x++) {}
            if (x == d->nicont) continue;
            for (uint32_t t = 0; t < d->icont[x].n; t++) {
                const struct regla *r1 = &d->r[d->cont_de[d->icont[x].ini + t]];
                if (!r1->sfx || r1->nadd >= m) continue;
                const uint32_t *a1 = d->pool + r1->add; int ok1 = 1;
                for (uint32_t z = 0; z < r1->nadd; z++) if (s[m - r1->nadd + z] != a1[z]) { ok1 = 0; break; }
                if (!ok1) continue;
                uint32_t s2[OR_MAXW + 80], m2 = m - r1->nadd; if (m2 + r1->nstrip > OR_MAXW + 72) continue;
                mcpy(s2, s, m2 * 4); mcpy(s2 + m2, d->pool + r1->strip, r1->nstrip * 4); m2 += r1->nstrip;
                if (!cond_ok(d, r1, s2, m2)) continue;
                const struct ent *e2 = busca_cp(d, s2, m2);
                if (e2 && tiene(d, e2, r1->flag)) return 1;
            }
        }
    }
    return 0;
}
static int por_prefijo(const struct or_dic *d, const uint32_t *w, uint32_t n)
{
    uint32_t s[OR_MAXW + 40];
    for (int vuelta = 0; vuelta < 2; vuelta++) {
        uint32_t ini, cuantas;
        if (vuelta == 0) { ini = d->pfx_vacio_ini; cuantas = d->pfx_vacio_n; }
        else { const struct indice *x = n ? indice_de(d->ipfx, d->nipfx, w[0]) : 0; if (!x) continue; ini = x->ini; cuantas = x->n; }
        for (uint32_t q = 0; q < cuantas; q++) {
            const struct regla *r = &d->r[d->orden[ini + q]];
            if (r->sfx || r->nadd >= n) continue;
            const uint32_t *a = d->pool + r->add; int ok = 1;
            for (uint32_t z = 0; z < r->nadd; z++) if (w[z] != a[z]) { ok = 0; break; }
            if (!ok) continue;
            uint32_t m = r->nstrip + (n - r->nadd); if (m > OR_MAXW + 32) continue;
            mcpy(s, d->pool + r->strip, r->nstrip * 4); mcpy(s + r->nstrip, w + r->nadd, (n - r->nadd) * 4);
            if (!cond_ok(d, r, s, m)) continue;
            const struct ent *e = busca_cp(d, s, m);
            if (e && tiene(d, e, r->flag)) return 1;
            if (r->cruz && por_sufijo(d, s, m, r->flag)) return 1;
        }
    }
    return 0;
}
static int exacta(const struct or_dic *d, const uint32_t *w, uint32_t n)
{
    if (!n) return 0;
    if (busca_cp(d, w, n)) return 1;
    return por_sufijo(d, w, n, 0) || por_prefijo(d, w, n);
}
/* con las mayusculas: tal cual; la primera en mayuscula (principio de frase) tambien vale en minuscula */
static int con_mayus(const struct or_dic *d, const uint32_t *w, uint32_t n)
{
    if (exacta(d, w, n)) return 1;
    if (n && es_mayus(w[0])) {
        int resto = 1; for (uint32_t i = 1; i < n; i++) if (es_mayus(w[i])) { resto = 0; break; }
        if (resto) { uint32_t v[OR_MAXW]; mcpy(v, w, n * 4); v[0] = minus(v[0]); if (exacta(d, v, n)) return 1; }
    }
    return 0;
}
static int a_cps(const char *s, uint32_t n, uint32_t *w, uint32_t *nw)
{
    uint32_t i = 0, k = 0;
    while (i < n) { if (k >= OR_MAXW) return -1; w[k++] = or_utf8(s, n, &i); }
    *nw = k; return 0;
}
int or_bien(struct or_dic *d, const char *s, uint32_t n)
{
    if (!d || !n) return 1;
    uint32_t w[OR_MAXW], k;
    if (a_cps(s, n, w, &k)) return 1;
    int mayus = 0, letras = 0;
    for (uint32_t i = 0; i < k; i++) { if (w[i] >= '0' && w[i] <= '9') return 1; if (!or_es_letra(w[i])) continue; letras++; if (es_mayus(w[i])) mayus++; }
    if (!letras) return 1;                                         /* signos sueltos: no son palabras */
    if (letras > 1 && mayus == letras) return 1;                  /* siglas y TODO EN MAYUSCULAS: no se revisan (como Word) */
    return con_mayus(d, w, k);
}

/* ------------------------------------------------------------------------------------------------ sugerir */
struct sug { char (*o)[OR_SUGW]; int n, max; int capital; uint32_t prueba; };
static int ya(const struct sug *g, const char *t, uint32_t n) { for (int i = 0; i < g->n; i++) { uint32_t j = 0; while (j < n && g->o[i][j] == t[j]) j++; if (j == n && !g->o[i][n]) return 1; } return 0; }
static void anota(struct sug *g, const uint32_t *w, uint32_t n)
{
    if (g->n >= g->max || !n) return;
    char t[OR_SUGW]; uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) { uint32_t c = (i == 0 && g->capital) ? mayus(w[i]) : w[i]; if (k + 5 >= OR_SUGW) return; k += pon8(c, t + k); }
    if (ya(g, t, k)) return;
    mcpy(g->o[g->n], t, k); g->o[g->n][k] = 0; g->n++;
}
static int vocal(const uint32_t *w, uint32_t n) { for (uint32_t i = 0; i < n; i++) { uint32_t c = w[i]; if (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y' || c == 0xE1 || c == 0xE9 || c == 0xED || c == 0xF3 || c == 0xFA) return 1; } return 0; }
static int corta_ok(const uint32_t *w, uint32_t n)                /* al separar en dos: las de dos letras, solo las corrientes */
{
    if (n > 2) return 1;
    if (n < 2) return 0;
    static const char *const C[] = { "de", "la", "el", "en", "lo", "le", "se", "me", "te", "su", "tu", "mi", "ya", "no", "si", "un", "al", "es", "ni", "yo", "va", "ve", "ha", "he", "da", "di", "fe", "ti", "vi", "os", "nos" };
    for (unsigned i = 0; i < sizeof C / sizeof C[0]; i++) if ((uint32_t)(uint8_t)C[i][0] == w[0] && (uint32_t)(uint8_t)C[i][1] == w[1] && !C[i][2]) return 1;
    return 0;
}
static int vale(struct sug *g, const struct or_dic *d, const uint32_t *w, uint32_t n)   /* palabra (o dos, si hay un espacio) */
{
    if (++g->prueba > 30000) return 0;                             /* tope de trabajo para palabras rarisimas */
    for (uint32_t i = 0; i < n; i++) if (w[i] == ' ') return i > 1 && i + 2 < n && vocal(w, i) && vocal(w + i + 1, n - i - 1) && corta_ok(w, i) && corta_ok(w + i + 1, n - i - 1) && exacta(d, w, i) && exacta(d, w + i + 1, n - i - 1);
    if (exacta(d, w, n)) return 1;
    if (g->capital && n <= OR_MAXW) { uint32_t v[OR_MAXW]; mcpy(v, w, n * 4); v[0] = mayus(v[0]); return exacta(d, v, n); }   /* nombres propios */
    return 0;
}
static void prueba(struct sug *g, const struct or_dic *d, const uint32_t *w, uint32_t n) { if (g->n < g->max && n && vale(g, d, w, n)) anota(g, w, n); }
int or_sugiere(struct or_dic *d, const char *s, uint32_t n, char out[][OR_SUGW], int max)
{
    if (!d || !n || max <= 0) return 0;
    uint32_t w0[OR_MAXW], k;
    if (a_cps(s, n, w0, &k) || !k) return 0;
    struct sug g; g.o = out; g.n = 0; g.max = max; g.prueba = 0; g.capital = 0;
    uint32_t w[OR_MAXW]; mcpy(w, w0, k * 4);
    int resto_min = 1; for (uint32_t i = 1; i < k; i++) if (es_mayus(w[i])) resto_min = 0;
    if (es_mayus(w[0]) && resto_min) { g.capital = 1; w[0] = minus(w[0]); }      /* se busca en minuscula y se devuelve como venia */
    uint32_t v[OR_MAXW + 2];
    /* 0: la mayuscula (nombres propios: "espana" -> "Espana" con enie) */
    if (!g.capital) { mcpy(v, w, k * 4); v[0] = mayus(v[0]); if (v[0] != w[0] && exacta(d, v, k)) anota(&g, v, k); }
    /* 1: REP (errores tipicos: "ke" -> "que", "x" -> "cc"...) */
    for (uint32_t r = 0; r < d->nrep && g.n < max; r++) {
        const struct rep *x = &d->rep[r]; const uint32_t *de = d->pool + x->de, *a = d->pool + x->a;
        for (uint32_t i = 0; i + x->nde <= k; i++) {
            uint32_t z; for (z = 0; z < x->nde && w[i + z] == de[z]; z++) {}
            if (z < x->nde) continue;
            uint32_t m = 0; if (k - x->nde + x->na > OR_MAXW) continue;
            for (uint32_t q = 0; q < i; q++) v[m++] = w[q];
            for (uint32_t q = 0; q < x->na; q++) v[m++] = a[q];
            for (uint32_t q = i + x->nde; q < k; q++) v[m++] = w[q];
            prueba(&g, d, v, m);
        }
    }
    /* 1a: una tilde ("cancion" -> "cancion" con tilde): antes que las confusiones, que con una tilde dan "sancion" */
    for (uint32_t i = 0; i < k && g.n < max; i++) for (uint32_t m = 0; m < d->nmap; m++) {
        int en = 0; for (uint32_t q = 0; q < d->nmapa[m]; q++) if (d->mapa[m][q] == w[i]) en = 1;
        if (!en) continue;
        for (uint32_t q = 0; q < d->nmapa[m]; q++) { uint32_t c = d->mapa[m][q]; if (c == w[i] || es_mayus(c)) continue; mcpy(v, w, k * 4); v[i] = c; prueba(&g, d, v, k); }
    }
    /* 1b: las confusiones del espanol que mas se ven (la h muda, b/v, g/j, ll/y, c/s/z, x/s, r/rr, m/n) */
    {
        static const char *const CONF[][2] = { { "", "h" }, { "h", "" }, { "b", "v" }, { "v", "b" }, { "g", "j" }, { "j", "g" }, { "ll", "y" }, { "y", "ll" },
            { "c", "z" }, { "z", "c" }, { "s", "c" }, { "c", "s" }, { "s", "z" }, { "z", "s" }, { "x", "s" }, { "s", "x" }, { "r", "rr" }, { "rr", "r" },
            { "n", "m" }, { "m", "n" }, { "k", "qu" }, { "qu", "k" }, { "q", "qu" }, { "cc", "c" }, { "c", "cc" } };
        for (unsigned r = 0; r < sizeof CONF / sizeof CONF[0] && g.n < max; r++) {
            uint32_t de[2], a[2], nde = 0, na = 0;
            for (const char *q = CONF[r][0]; *q; q++) de[nde++] = (uint8_t)*q;
            for (const char *q = CONF[r][1]; *q; q++) a[na++] = (uint8_t)*q;
            for (uint32_t i = 0; i + nde <= k && g.n < max; i++) {
                uint32_t z; for (z = 0; z < nde && w[i + z] == de[z]; z++) {}
                if (z < nde) continue;
                if (!nde && (i > 0 && w[i - 1] == 'h')) continue;
                if (k - nde + na > OR_MAXW) continue;
                uint32_t m = 0;
                for (uint32_t q = 0; q < i; q++) v[m++] = w[q];
                for (uint32_t q = 0; q < na; q++) v[m++] = a[q];
                for (uint32_t q = i + nde; q < k; q++) v[m++] = w[q];
                prueba(&g, d, v, m);
                for (uint32_t j = 0; j < m && g.n < max; j++) for (uint32_t mm = 0; mm < d->nmap; mm++) {   /* y una tilde ("alcolico" -> "alcoholico" con tilde) */
                    int en = 0; for (uint32_t q = 0; q < d->nmapa[mm]; q++) if (d->mapa[mm][q] == v[j]) en = 1;
                    if (!en) continue;
                    for (uint32_t q = 0; q < d->nmapa[mm]; q++) { uint32_t c = d->mapa[mm][q]; if (c == v[j] || es_mayus(c)) continue; uint32_t v2[OR_MAXW + 2]; mcpy(v2, v, m * 4); v2[j] = c; prueba(&g, d, v2, m); }
                }
            }
        }
    }
    /* 2: MAP (tildes: "cancion" -> "cancion" con tilde), una y dos letras */
    for (uint32_t i = 0; i < k && g.n < max; i++) for (uint32_t m = 0; m < d->nmap; m++) {
        int en = 0; for (uint32_t q = 0; q < d->nmapa[m]; q++) if (d->mapa[m][q] == w[i]) en = 1;
        if (!en) continue;
        for (uint32_t q = 0; q < d->nmapa[m]; q++) {
            uint32_t c = d->mapa[m][q]; if (c == w[i] || es_mayus(c)) continue;
            mcpy(v, w, k * 4); v[i] = c; prueba(&g, d, v, k);
            for (uint32_t j = i + 1; j < k && g.n < max; j++) for (uint32_t m2 = 0; m2 < d->nmap; m2++) {
                int en2 = 0; for (uint32_t q2 = 0; q2 < d->nmapa[m2]; q2++) if (d->mapa[m2][q2] == w[j]) en2 = 1;
                if (!en2) continue;
                for (uint32_t q2 = 0; q2 < d->nmapa[m2]; q2++) { uint32_t c2 = d->mapa[m2][q2]; if (c2 == w[j] || es_mayus(c2)) continue; uint32_t v2[OR_MAXW]; mcpy(v2, v, k * 4); v2[j] = c2; prueba(&g, d, v2, k); }
            }
        }
    }
    /* 3: dos letras cambiadas de sitio */
    for (uint32_t i = 0; i + 1 < k && g.n < max; i++) { if (w[i] == w[i + 1]) continue; mcpy(v, w, k * 4); v[i] = w[i + 1]; v[i + 1] = w[i]; prueba(&g, d, v, k); }
    /* 4: una letra de mas */
    for (uint32_t i = 0; i < k && g.n < max && k > 1; i++) { uint32_t m = 0; for (uint32_t q = 0; q < k; q++) if (q != i) v[m++] = w[q]; prueba(&g, d, v, m); }
    /* 5: una letra cambiada (por las de TRY, de mas a menos frecuentes) */
    for (uint32_t t = 0; t < d->ntry && g.n < max; t++) {
        uint32_t c = d->try_[t]; if (es_mayus(c)) continue;
        for (uint32_t i = 0; i < k && g.n < max; i++) { if (w[i] == c) continue; mcpy(v, w, k * 4); v[i] = c; prueba(&g, d, v, k); }
    }
    /* 6: una letra de menos */
    if (k < OR_MAXW)
        for (uint32_t t = 0; t < d->ntry && g.n < max; t++) {
            uint32_t c = d->try_[t]; if (es_mayus(c)) continue;
            for (uint32_t i = 0; i <= k && g.n < max; i++) { uint32_t m = 0; for (uint32_t q = 0; q < i; q++) v[m++] = w[q]; v[m++] = c; for (uint32_t q = i; q < k; q++) v[m++] = w[q]; prueba(&g, d, v, m); }
        }
    /* 7: dos palabras pegadas */
    for (uint32_t i = 2; i + 1 < k && g.n < max && k + 1 < OR_MAXW; i++) { uint32_t m = 0; for (uint32_t q = 0; q < i; q++) v[m++] = w[q]; v[m++] = ' '; for (uint32_t q = i; q < k; q++) v[m++] = w[q]; prueba(&g, d, v, m); }
    return g.n;
}

/* ------------------------------------------------------------------------------------------------ diccionario personal */
int or_anade(struct or_dic *d, const char *w, uint32_t n)
{
    if (!d || !n || n > 4 * OR_MAXW) return 0;
    struct ent *e = busca(d, w, n);
    if (e) { if (e->personal) return 0; }
    uint32_t x[OR_MAXW], k; if (a_cps(w, n, x, &k)) return 0;
    for (uint32_t i = 0; i < k; i++) if (!or_es_letra(x[i]) && x[i] != '-' && x[i] != '\'') return 0;
    if (!e) { e = pon(d, w, n, 0, 0); if (!e) return 0; e->personal = 1; d->npers++; return 1; }
    return 0;                                                       /* ya estaba en el diccionario */
}
int or_quita(struct or_dic *d, const char *w, uint32_t n)
{
    if (!d) return 0;
    struct ent *e = busca(d, w, n);
    if (!e || !e->personal) return 0;
    /* se borra de la tabla (y se recolocan los que venian detras) */
    uint32_t idx = (uint32_t)(e - d->e) + 1, k = e->sig & (d->mtab - 1);
    while (d->tab[k] != idx) k = (k + 1) & (d->mtab - 1);
    d->tab[k] = 0;
    for (uint32_t j = (k + 1) & (d->mtab - 1); d->tab[j]; j = (j + 1) & (d->mtab - 1)) {
        uint32_t x = d->tab[j]; d->tab[j] = 0;
        uint32_t h = d->e[x - 1].sig & (d->mtab - 1); while (d->tab[h]) h = (h + 1) & (d->mtab - 1);
        d->tab[h] = x;
    }
    e->personal = 0; e->nw = 0; e->sig = 0; d->npers--;
    return 1;
}
int or_es_personal(const struct or_dic *d, const char *w, uint32_t n) { const struct ent *e = d ? busca(d, w, n) : 0; return e && e->personal; }
uint32_t or_personales(const struct or_dic *d, char *o, uint32_t cap)
{
    uint32_t k = 0; if (cap) o[0] = 0;
    if (!d) return 0;
    for (uint32_t i = 0; i < d->ne; i++) {
        const struct ent *e = &d->e[i]; if (!e->personal || !e->nw) continue;
        if (k + e->nw + 2 > cap) break;
        mcpy(o + k, d->txt + e->w, e->nw); k += e->nw; o[k++] = '\n';
    }
    if (k < cap) o[k] = 0;
    return k;
}
