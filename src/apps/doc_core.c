/* SOMA_368_DOCUMENTOS: ver doc_core.h */
#include "doc_core.h"
#include "hoja_core.h"            /* hj_alloc / hj_free */

static void dz(void *p, uint32_t n) { uint8_t *q = (uint8_t *)p; while (n--) *q++ = 0; }
static void dm(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; if (a < b) while (n--) *a++ = *b++; else { a += n; b += n; while (n--) *--a = *--b; } }
static uint32_t ds(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static const char *const ESTILOS[DCE_N] = { "Normal", "T\303\255tulo 1", "T\303\255tulo 2", "T\303\255tulo 3", "Vi\303\261etas", "Numerada", "Cita" };
const char *dc_nombre_estilo(int e) { return e >= 0 && e < DCE_N ? ESTILOS[e] : ESTILOS[0]; }

/* ---------------------------------------------------------------- memoria */
static int par_hueco(struct dc_par *p, uint32_t extra)
{
    if (p->n + extra > DC_MAXN) return 0;
    if (p->n + extra + 1 <= p->cap) return 1;
    uint32_t nc = p->cap ? p->cap : 32; while (nc < p->n + extra + 1) nc *= 2;
    char *t = (char *)hj_alloc(nc); uint8_t *f = (uint8_t *)hj_alloc(nc);
    if (!t || !f) { if (t) hj_free(t); if (f) hj_free(f); return 0; }
    if (p->t) { dm(t, p->t, p->n); dm(f, p->f, p->n); hj_free(p->t); hj_free(p->f); }
    t[p->n] = 0; p->t = t; p->f = f; p->cap = nc;
    return 1;
}
static void par_libera(struct dc_par *p) { if (p->t) hj_free(p->t); if (p->f) hj_free(p->f); dz(p, sizeof *p); }
static int doc_hueco(struct dc_doc *d, uint32_t extra)
{
    if (d->np + extra > DC_MAXP) return 0;
    if (d->np + extra <= d->cap) return 1;
    uint32_t nc = d->cap ? d->cap : 16; while (nc < d->np + extra) nc *= 2;
    struct dc_par *np = (struct dc_par *)hj_alloc(nc * (uint32_t)sizeof *np);
    if (!np) return 0;
    dz(np, nc * (uint32_t)sizeof *np);
    if (d->p) { dm(np, d->p, d->np * (uint32_t)sizeof *np); hj_free(d->p); }
    d->p = np; d->cap = nc;
    return 1;
}
/* parrafo vacio nuevo en la posicion i */
static struct dc_par *par_nuevo(struct dc_doc *d, uint32_t i, int estilo, int alin)
{
    if (!doc_hueco(d, 1)) return 0;
    dm(&d->p[i + 1], &d->p[i], (d->np - i) * (uint32_t)sizeof d->p[0]);
    d->np++;
    struct dc_par *p = &d->p[i]; dz(p, sizeof *p);
    p->estilo = (uint8_t)estilo; p->alin = (uint8_t)alin;
    if (!par_hueco(p, 0)) { dm(&d->p[i], &d->p[i + 1], (d->np - i - 1) * (uint32_t)sizeof d->p[0]); d->np--; return 0; }
    return p;
}
int dc_nuevo(struct dc_doc *d)
{
    dz(d, sizeof *d);
    return par_nuevo(d, 0, DCE_NORMAL, DCA_IZQ) ? 0 : -1;
}
void dc_libera(struct dc_doc *d)
{
    for (uint32_t i = 0; i < d->np; i++) par_libera(&d->p[i]);
    if (d->p) hj_free(d->p);
    dz(d, sizeof *d);
}
int dc_copia(struct dc_doc *dst, const struct dc_doc *src)
{
    dz(dst, sizeof *dst);
    if (!doc_hueco(dst, src->np ? src->np : 1)) return -1;
    for (uint32_t i = 0; i < src->np; i++) {
        struct dc_par *p = &dst->p[i]; dz(p, sizeof *p);
        if (!par_hueco(p, src->p[i].n)) { dst->np = i; dc_libera(dst); return -1; }
        dm(p->t, src->p[i].t, src->p[i].n); dm(p->f, src->p[i].f, src->p[i].n); p->n = src->p[i].n; p->t[p->n] = 0;
        p->estilo = src->p[i].estilo; p->alin = src->p[i].alin;
        dst->np = i + 1;
    }
    if (!dst->np) return dc_nuevo(dst);
    return 0;
}

/* ---------------------------------------------------------------- posiciones */
int dc_pos_cmp(struct dc_pos a, struct dc_pos b) { return a.p != b.p ? (a.p < b.p ? -1 : 1) : a.o != b.o ? (a.o < b.o ? -1 : 1) : 0; }
struct dc_pos dc_fin(const struct dc_doc *d) { struct dc_pos x = { d->np ? d->np - 1 : 0, d->np ? d->p[d->np - 1].n : 0 }; return x; }
static int cont(uint8_t c) { return (c & 0xC0) == 0x80; }
struct dc_pos dc_ajusta(const struct dc_doc *d, struct dc_pos x)
{
    if (!d->np) { x.p = x.o = 0; return x; }
    if (x.p >= d->np) return dc_fin(d);
    const struct dc_par *p = &d->p[x.p];
    if (x.o > p->n) x.o = p->n;
    while (x.o > 0 && x.o < p->n && cont((uint8_t)p->t[x.o])) x.o--;
    return x;
}
uint32_t dc_ant(const struct dc_par *p, uint32_t o) { if (!o) return 0; o--; while (o > 0 && cont((uint8_t)p->t[o])) o--; return o; }
uint32_t dc_sig(const struct dc_par *p, uint32_t o) { if (o >= p->n) return p->n; o++; while (o < p->n && cont((uint8_t)p->t[o])) o++; return o; }

/* ---------------------------------------------------------------- editar */
/* parte el parrafo en at; el nuevo lleva el estilo est */
static struct dc_pos parte(struct dc_doc *d, struct dc_pos at, int est)
{
    struct dc_par *b = par_nuevo(d, at.p + 1, est, d->p[at.p].alin);
    if (!b) return at;
    struct dc_par *a = &d->p[at.p];
    uint32_t k = a->n - at.o;
    if (k && par_hueco(b, k)) { dm(b->t, a->t + at.o, k); dm(b->f, a->f + at.o, k); b->n = k; b->t[k] = 0; a->n = at.o; a->t[a->n] = 0; }
    struct dc_pos r = { at.p + 1, 0 };
    return r;
}
struct dc_pos dc_parte(struct dc_doc *d, struct dc_pos at)
{
    at = dc_ajusta(d, at);
    struct dc_par *a = &d->p[at.p];
    int est = a->estilo;
    if ((est == DCE_VINETA || est == DCE_NUMERADA) && a->n == 0) { a->estilo = DCE_NORMAL; return at; }   /* Intro en un elemento vacio: fin de la lista */
    int sig = (est == DCE_T1 || est == DCE_T2 || est == DCE_T3) && at.o >= a->n ? DCE_NORMAL : est;   /* tras un titulo, texto normal */
    return parte(d, at, sig);
}
struct dc_pos dc_inserta(struct dc_doc *d, struct dc_pos at, const char *s, uint32_t n, uint8_t f)
{
    at = dc_ajusta(d, at);
    for (uint32_t i = 0; i < n; ) {
        if (s[i] == '\r') { i++; continue; }
        if (s[i] == '\n') { at = parte(d, at, d->p[at.p].estilo); i++; continue; }
        uint32_t j = i; while (j < n && s[j] != '\n' && s[j] != '\r') j++;
        struct dc_par *p = &d->p[at.p];
        uint32_t k = j - i;
        if (!par_hueco(p, k)) break;
        dm(p->t + at.o + k, p->t + at.o, p->n - at.o); dm(p->f + at.o + k, p->f + at.o, p->n - at.o);
        for (uint32_t q = 0; q < k; q++) { char c = s[i + q]; p->t[at.o + q] = (uint8_t)c < 32 && c != '\t' ? ' ' : c; p->f[at.o + q] = f & DCF_TODO; }
        p->n += k; p->t[p->n] = 0; at.o += k;
        i = j;
    }
    return at;
}
struct dc_pos dc_borra(struct dc_doc *d, struct dc_pos a, struct dc_pos b)
{
    a = dc_ajusta(d, a); b = dc_ajusta(d, b);
    if (dc_pos_cmp(a, b) > 0) { struct dc_pos t = a; a = b; b = t; }
    if (!dc_pos_cmp(a, b)) return a;
    struct dc_par *pa = &d->p[a.p], *pb = &d->p[b.p];
    if (a.p == b.p) {
        dm(pa->t + a.o, pa->t + b.o, pa->n - b.o); dm(pa->f + a.o, pa->f + b.o, pa->n - b.o);
        pa->n -= b.o - a.o; pa->t[pa->n] = 0; return a;
    }
    uint32_t cola = pb->n - b.o;                                 /* lo de detras de b se une a a */
    if (!par_hueco(pa, cola)) return a;
    pb = &d->p[b.p];
    dm(pa->t + a.o, pb->t + b.o, cola); dm(pa->f + a.o, pb->f + b.o, cola);
    pa->n = a.o + cola; pa->t[pa->n] = 0;
    for (uint32_t i = a.p + 1; i <= b.p; i++) par_libera(&d->p[i]);
    dm(&d->p[a.p + 1], &d->p[b.p + 1], (d->np - b.p - 1) * (uint32_t)sizeof d->p[0]);
    d->np -= b.p - a.p;
    return a;
}
int dc_formato(struct dc_doc *d, struct dc_pos a, struct dc_pos b, uint8_t mask, int on)
{
    a = dc_ajusta(d, a); b = dc_ajusta(d, b);
    if (dc_pos_cmp(a, b) > 0) { struct dc_pos t = a; a = b; b = t; }
    int c = 0;
    for (uint32_t i = a.p; i <= b.p && i < d->np; i++) {
        struct dc_par *p = &d->p[i];
        uint32_t o0 = i == a.p ? a.o : 0, o1 = i == b.p ? b.o : p->n;
        for (uint32_t o = o0; o < o1; o++) { uint8_t v = on ? (uint8_t)(p->f[o] | mask) : (uint8_t)(p->f[o] & ~mask); if (v != p->f[o]) { p->f[o] = v; c = 1; } }
    }
    return c;
}
uint8_t dc_formato_en(const struct dc_doc *d, struct dc_pos x)
{
    x = dc_ajusta(d, x);
    const struct dc_par *p = &d->p[x.p];
    if (x.o > 0) return p->f[dc_ant(p, x.o)];
    return p->n ? p->f[0] : 0;
}
int dc_tiene(const struct dc_doc *d, struct dc_pos a, struct dc_pos b, uint8_t mask)
{
    a = dc_ajusta(d, a); b = dc_ajusta(d, b);
    if (dc_pos_cmp(a, b) > 0) { struct dc_pos t = a; a = b; b = t; }
    if (!dc_pos_cmp(a, b)) return (dc_formato_en(d, a) & mask) == mask;
    int alguno = 0;
    for (uint32_t i = a.p; i <= b.p && i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        uint32_t o0 = i == a.p ? a.o : 0, o1 = i == b.p ? b.o : p->n;
        for (uint32_t o = o0; o < o1; o++) { if ((p->f[o] & mask) != mask) return 0; alguno = 1; }
    }
    return alguno;
}
void dc_estilo(struct dc_doc *d, uint32_t pa, uint32_t pb, int e) { if (e < 0 || e >= DCE_N) return; for (uint32_t i = pa; i <= pb && i < d->np; i++) d->p[i].estilo = (uint8_t)e; }
void dc_alin(struct dc_doc *d, uint32_t pa, uint32_t pb, int a) { if (a < 0 || a >= DCA_N) return; for (uint32_t i = pa; i <= pb && i < d->np; i++) d->p[i].alin = (uint8_t)a; }
int dc_inserta_doc(struct dc_doc *d, struct dc_pos at, const struct dc_doc *src, struct dc_pos *fin)
{
    at = dc_ajusta(d, at);
    for (uint32_t i = 0; i < src->np; i++) {
        const struct dc_par *s = &src->p[i];
        if (i) at = parte(d, at, s->estilo);
        if (i || d->p[at.p].n == 0) { d->p[at.p].estilo = s->estilo; d->p[at.p].alin = s->alin; }
        struct dc_par *p = &d->p[at.p];
        if (!par_hueco(p, s->n)) return -1;
        dm(p->t + at.o + s->n, p->t + at.o, p->n - at.o); dm(p->f + at.o + s->n, p->f + at.o, p->n - at.o);
        dm(p->t + at.o, s->t, s->n); dm(p->f + at.o, s->f, s->n);
        p->n += s->n; p->t[p->n] = 0; at.o += s->n;
    }
    if (fin) *fin = at;
    return 0;
}
uint32_t dc_texto(const struct dc_doc *d, struct dc_pos a, struct dc_pos b, char *o, uint32_t cap)
{
    a = dc_ajusta(d, a); b = dc_ajusta(d, b);
    if (dc_pos_cmp(a, b) > 0) { struct dc_pos t = a; a = b; b = t; }
    uint32_t k = 0;
    for (uint32_t i = a.p; i <= b.p && i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        uint32_t o0 = i == a.p ? a.o : 0, o1 = i == b.p ? b.o : p->n;
        for (uint32_t q = o0; q < o1 && k + 1 < cap; q++) o[k++] = p->t[q];
        if (i < b.p && k + 1 < cap) o[k++] = '\n';
    }
    if (cap) o[k] = 0;
    return k;
}

/* ---------------------------------------------------------------- buscar */
static char pl(const char *s, uint32_t *i, uint32_t n)           /* un caracter plegado (sin tilde, minuscula); avanza */
{
    unsigned char c = (unsigned char)s[*i];
    if (c == 0xC3 && *i + 1 < n) { unsigned char e = (unsigned char)s[*i + 1] | 0x20; *i += 2; return e == 0xA1 || e == 0xA0 ? 'a' : e == 0xA9 || e == 0xA8 ? 'e' : e == 0xAD || e == 0xAC ? 'i' : e == 0xB3 || e == 0xB2 ? 'o' : e == 0xBA || e == 0xB9 || e == 0xBC ? 'u' : e == 0xB1 ? 'n' : e == 0xA7 ? 'c' : '?'; }
    (*i)++;
    return c >= 'A' && c <= 'Z' ? (char)(c + 32) : (char)c;
}
static int coincide(const struct dc_par *p, uint32_t o, const char *q, uint32_t qn, uint32_t *fin)
{
    uint32_t i = o, j = 0;
    while (j < qn) { if (i >= p->n) return 0; if (pl(p->t, &i, p->n) != pl(q, &j, qn)) return 0; }
    *fin = i; return 1;
}
int dc_busca(const struct dc_doc *d, struct dc_pos desde, const char *q, struct dc_pos *a, struct dc_pos *b)
{
    uint32_t qn = ds(q); if (!qn || !d->np) return 0;
    desde = dc_ajusta(d, desde);
    for (uint32_t vuelta = 0; vuelta <= d->np; vuelta++) {
        uint32_t i = (desde.p + vuelta) % d->np;
        const struct dc_par *p = &d->p[i];
        uint32_t o0 = vuelta == 0 ? desde.o : 0;
        for (uint32_t o = o0; o < p->n; o = dc_sig(p, o)) {
            uint32_t f;
            if (vuelta == d->np && o >= desde.o) return 0;
            if (coincide(p, o, q, qn, &f)) { a->p = b->p = i; a->o = o; b->o = f; return 1; }
        }
    }
    return 0;
}
int dc_reemplaza_todo(struct dc_doc *d, const char *q, const char *r)
{
    uint32_t qn = ds(q), rn = ds(r); int c = 0;
    if (!qn) return 0;
    for (uint32_t i = 0; i < d->np; i++) {
        for (uint32_t o = 0; o < d->p[i].n; ) {
            uint32_t f;
            if (coincide(&d->p[i], o, q, qn, &f)) {
                uint8_t fm = d->p[i].f[o];
                struct dc_pos a = { i, o }, b = { i, f };
                dc_borra(d, a, b);
                dc_inserta(d, a, r, rn, fm);
                o += rn; c++;
                if (c > 100000) return c;
            } else o = dc_sig(&d->p[i], o);
        }
    }
    return c;
}
void dc_cuenta(const struct dc_doc *d, uint32_t *pal, uint32_t *car)
{
    uint32_t w = 0, c = 0;
    for (uint32_t i = 0; i < d->np; i++) {
        int en = 0;
        for (uint32_t o = 0; o < d->p[i].n; o++) {
            unsigned char x = (unsigned char)d->p[i].t[o];
            if (!cont(x)) c++;
            int letra = !(x == ' ' || x == '\t' || x == ',' || x == '.' || x == ';' || x == ':' || x == '!' || x == '?' || x == '(' || x == ')' || x == '"');
            if (letra && !en) w++;
            en = letra;
        }
    }
    if (pal) *pal = w;
    if (car) *car = c;
}

/* ---------------------------------------------------------------- formato propio */
static void sput(char *o, uint32_t cap, uint32_t *k, const char *s, uint32_t n) { for (uint32_t i = 0; i < n; i++) { if (*k + 1 < cap) o[*k] = s[i]; (*k)++; } }
static void sputn(char *o, uint32_t cap, uint32_t *k, uint32_t v) { char b[12]; int i = 11; b[i] = 0; do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v); sput(o, cap, k, b + i, (uint32_t)(11 - i)); }
uint32_t dc_serializa_tam(const struct dc_doc *d) { uint32_t n = 32; for (uint32_t i = 0; i < d->np; i++) n += 32 + 2 * d->p[i].n; return n; }
uint32_t dc_serializa(const struct dc_doc *d, char *o, uint32_t cap)
{
    uint32_t k = 0;
    sput(o, cap, &k, "SOMA-DOC 1\n", 11);
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        sput(o, cap, &k, "P ", 2); sputn(o, cap, &k, p->estilo); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, p->alin); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, p->n); sput(o, cap, &k, "\n", 1);
        sput(o, cap, &k, p->t, p->n);
        for (uint32_t q = 0; q < p->n; q++) { char c = (char)('a' + (p->f[q] & DCF_TODO)); sput(o, cap, &k, &c, 1); }
        sput(o, cap, &k, "\n", 1);
    }
    if (k + 1 > cap) return 0;
    o[k] = 0;
    return k;
}
static int lnum(const char *s, uint32_t n, uint32_t *i, uint32_t *v)
{
    uint32_t x = 0, k = 0; while (*i < n && s[*i] >= '0' && s[*i] <= '9' && k < 9) { x = x * 10 + (uint32_t)(s[*i] - '0'); (*i)++; k++; }
    *v = x; return k > 0;
}
static int utf8_ok(const char *t, uint32_t n)
{
    for (uint32_t i = 0; i < n; ) {
        unsigned char c = (unsigned char)t[i];
        uint32_t k = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
        if (!k || i + k > n || (k == 2 && c < 0xC2)) return 0;
        for (uint32_t j = 1; j < k; j++) if (!cont((unsigned char)t[i + j])) return 0;
        i += k;
    }
    return 1;
}
int dc_carga(struct dc_doc *d, const char *s, uint32_t n)
{
    dz(d, sizeof *d);
    if (n < 11) return -1;
    const char *H = "SOMA-DOC 1\n"; for (int i = 0; i < 11; i++) if (s[i] != H[i]) return -1;
    uint32_t i = 11;
    while (i < n) {
        uint32_t e, a, len;
        if (i + 2 > n || s[i] != 'P' || s[i + 1] != ' ') break;
        i += 2;
        if (!lnum(s, n, &i, &e) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &a) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &len) || i >= n || s[i++] != '\n') { dc_libera(d); return -2; }
        if (e >= DCE_N || a >= DCA_N || len > DC_MAXN || (uint64_t)i + 2ull * len + 1 > n) { dc_libera(d); return -2; }
        if (!utf8_ok(s + i, len)) { dc_libera(d); return -3; }
        struct dc_par *p = par_nuevo(d, d->np, (int)e, (int)a);
        if (!p || !par_hueco(p, len)) { dc_libera(d); return -4; }
        for (uint32_t q = 0; q < len; q++) { char c = s[i + q]; p->t[q] = (uint8_t)c < 32 && c != '\t' ? ' ' : c; }
        for (uint32_t q = 0; q < len; q++) { char c = s[i + len + q]; if (c < 'a' || c > 'a' + 15) { dc_libera(d); return -2; } p->f[q] = (uint8_t)(c - 'a'); }
        p->n = len; p->t[len] = 0;
        i += 2 * len;
        if (i >= n || s[i] != '\n') { dc_libera(d); return -2; }
        i++;
    }
    if (!d->np) return dc_nuevo(d);
    return 0;
}

/* ---------------------------------------------------------------- texto y Markdown */
int dc_de_texto(struct dc_doc *d, const char *s, uint32_t n)
{
    if (dc_nuevo(d)) return -1;
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r')) n--;      /* el salto del final no es un parrafo vacio */
    struct dc_pos x = { 0, 0 };
    dc_inserta(d, x, s, n, 0);
    return 0;
}
uint32_t dc_a_texto(const struct dc_doc *d, char *o, uint32_t cap)
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < d->np; i++) { sput(o, cap, &k, d->p[i].t, d->p[i].n); sput(o, cap, &k, "\n", 1); }
    if (cap) o[k < cap ? k : cap - 1] = 0;
    return k < cap ? k : cap - 1;
}
static int alnum(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (unsigned char)c >= 0x80; }
/* una linea de Markdown en linea -> texto con formato al final del parrafo i */
static void md_linea(struct dc_doc *d, uint32_t i, const char *s, uint32_t n)
{
    uint8_t f = 0;
    for (uint32_t j = 0; j < n; ) {
        if (s[j] == '\\' && j + 1 < n) { struct dc_pos x = { i, d->p[i].n }; dc_inserta(d, x, s + j + 1, 1, f); j += 2; continue; }
        if (j + 1 < n && ((s[j] == '*' && s[j + 1] == '*') || (s[j] == '_' && s[j + 1] == '_'))) { f ^= DCF_B; j += 2; continue; }
        if (j + 1 < n && s[j] == '~' && s[j + 1] == '~') { f ^= DCF_S; j += 2; continue; }
        if (j + 2 < n && s[j] == '<' && (s[j + 1] == 'u' || s[j + 1] == 'U') && s[j + 2] == '>') { f |= DCF_U; j += 3; continue; }
        if (j + 3 < n && s[j] == '<' && s[j + 1] == '/' && (s[j + 2] == 'u' || s[j + 2] == 'U') && s[j + 3] == '>') { f &= (uint8_t)~DCF_U; j += 4; continue; }
        if (s[j] == '*' || (s[j] == '_' && ((f & DCF_I) ? !(j + 1 < n && alnum(s[j + 1])) : !(j > 0 && alnum(s[j - 1]))))) {   /* _ dentro de una palabra no es cursiva */
            /* cursiva: solo si hay una pareja (un '*' suelto se deja) */
            int pareja = (f & DCF_I) != 0;
            if (!pareja) for (uint32_t k = j + 1; k < n; k++) if (s[k] == s[j] && !(k + 1 < n && s[k + 1] == s[j])) { pareja = 1; break; }
            if (pareja) { f ^= DCF_I; j++; continue; }
        }
        uint32_t k = j + 1; while (k < n && s[k] != '*' && s[k] != '_' && s[k] != '~' && s[k] != '<' && s[k] != '\\') k++;
        struct dc_pos x = { i, d->p[i].n }; dc_inserta(d, x, s + j, k - j, f);
        j = k;
    }
}
int dc_de_markdown(struct dc_doc *d, const char *s, uint32_t n)
{
    dz(d, sizeof *d);
    int en_codigo = 0;
    for (uint32_t i = 0; i < n; ) {
        uint32_t e = i; while (e < n && s[e] != '\n') e++;
        uint32_t a = i, b = e; while (b > a && (s[b - 1] == '\r' || s[b - 1] == ' ')) b--;
        i = e < n ? e + 1 : e;
        if (b - a >= 3 && s[a] == '`' && s[a + 1] == '`' && s[a + 2] == '`') { en_codigo = !en_codigo; continue; }
        int estilo = DCE_NORMAL, alin = DCA_IZQ;
        uint32_t c = a; while (c < b && s[c] == ' ') c++;
        if (!en_codigo) {
            if (c == b) continue;                                     /* linea en blanco: separa parrafos */
            if (s[c] == '#') { uint32_t h = 0; while (c < b && s[c] == '#') { h++; c++; } while (c < b && s[c] == ' ') c++; estilo = h == 1 ? DCE_T1 : h == 2 ? DCE_T2 : DCE_T3; }
            else if ((s[c] == '-' || s[c] == '*' || s[c] == '+') && c + 1 < b && s[c + 1] == ' ') { estilo = DCE_VINETA; c += 2; }
            else if (s[c] >= '0' && s[c] <= '9') { uint32_t q = c; while (q < b && s[q] >= '0' && s[q] <= '9') q++; if (q + 1 < b && (s[q] == '.' || s[q] == ')') && s[q + 1] == ' ') { estilo = DCE_NUMERADA; c = q + 2; } }
            else if (s[c] == '>') { estilo = DCE_CITA; c++; while (c < b && s[c] == ' ') c++; }
            else if (b - c >= 3 && (s[c] == '-' || s[c] == '*' || s[c] == '_')) { uint32_t q = c; while (q < b && (s[q] == s[c] || s[q] == ' ')) q++; if (q == b) continue; }   /* --- separador */
        }
        if (!doc_hueco(d, 1)) break;
        if (!par_nuevo(d, d->np, estilo, alin)) break;
        if (en_codigo) { struct dc_pos x = { d->np - 1, 0 }; dc_inserta(d, x, s + a, b - a, 0); }
        else md_linea(d, d->np - 1, s + c, b - c);
    }
    if (!d->np) return dc_nuevo(d);
    return 0;
}
uint32_t dc_a_markdown(const struct dc_doc *d, char *o, uint32_t cap)
{
    uint32_t k = 0; uint32_t num = 0;
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        int lista = p->estilo == DCE_VINETA || p->estilo == DCE_NUMERADA;
        if (p->estilo == DCE_NUMERADA) num++; else num = 0;
        if (i && !(lista && (d->p[i - 1].estilo == DCE_VINETA || d->p[i - 1].estilo == DCE_NUMERADA))) sput(o, cap, &k, "\n", 1);
        if (p->estilo == DCE_T1) sput(o, cap, &k, "# ", 2); else if (p->estilo == DCE_T2) sput(o, cap, &k, "## ", 3); else if (p->estilo == DCE_T3) sput(o, cap, &k, "### ", 4);
        else if (p->estilo == DCE_VINETA) sput(o, cap, &k, "- ", 2); else if (p->estilo == DCE_CITA) sput(o, cap, &k, "> ", 2);
        else if (p->estilo == DCE_NUMERADA) { sputn(o, cap, &k, num); sput(o, cap, &k, ". ", 2); }
        uint8_t f = 0;
        for (uint32_t q = 0; q <= p->n; q++) {
            uint8_t g = q < p->n ? p->f[q] : 0;
            if (g != f) {                                            /* se cierran y abren las marcas que cambian */
                if ((f & DCF_U) && !(g & DCF_U)) sput(o, cap, &k, "</u>", 4);
                if ((f & DCF_S) && !(g & DCF_S)) sput(o, cap, &k, "~~", 2);
                if ((f & DCF_I) && !(g & DCF_I)) sput(o, cap, &k, "*", 1);
                if ((f & DCF_B) && !(g & DCF_B)) sput(o, cap, &k, "**", 2);
                if (!(f & DCF_B) && (g & DCF_B)) sput(o, cap, &k, "**", 2);
                if (!(f & DCF_I) && (g & DCF_I)) sput(o, cap, &k, "*", 1);
                if (!(f & DCF_S) && (g & DCF_S)) sput(o, cap, &k, "~~", 2);
                if (!(f & DCF_U) && (g & DCF_U)) sput(o, cap, &k, "<u>", 3);
                f = g;
            }
            if (q < p->n) { char c = p->t[q]; if (c == '*' || c == '_' || c == '~' || c == '\\' || c == '<' || (c == '#' && q == 0)) sput(o, cap, &k, "\\", 1); sput(o, cap, &k, &c, 1); }
        }
        sput(o, cap, &k, "\n", 1);
    }
    if (cap) o[k < cap ? k : cap - 1] = 0;
    return k < cap ? k : cap - 1;
}
