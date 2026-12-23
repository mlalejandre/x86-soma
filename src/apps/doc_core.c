/* SOMA_368_DOCUMENTOS: ver doc_core.h */
#include "doc_core.h"
#include "hoja_core.h"            /* hj_alloc / hj_free */

static void dz(void *p, uint32_t n) { uint8_t *q = (uint8_t *)p; while (n--) *q++ = 0; }
static void dm(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; if (a < b) while (n--) *a++ = *b++; else { a += n; b += n; while (n--) *--a = *--b; } }
static uint32_t ds(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void dmf(uint16_t *d, const uint16_t *s, uint32_t n) { dm(d, s, n * 2u); }
static void img_suelta(struct dc_imgdat *x) { if (x && !--x->ref) hj_free(x); }   /* SOMA_445_IMAGENES */
static int img_cp(const char *t) { const uint8_t *u = (const uint8_t *)t; return u[0] == 0xEE && u[1] >= 0x84 && (u[1] & 0xC0) == 0x80 && (u[2] & 0xC0) == 0x80 ? (int)(((u[1] & 0x3Fu) << 6 | (u[2] & 0x3Fu)) - 0x100u) : -1; }
static void img_pon(char *t, int k) { uint32_t c = 0xE100u + (uint32_t)k; t[0] = (char)0xEE; t[1] = (char)(0x80 | ((c >> 6) & 0x3F)); t[2] = (char)(0x80 | (c & 0x3F)); }   /* SOMA_431_FORMATO: atributos de 2 bytes */
static int nota_cp(const char *t) { const uint8_t *u = (const uint8_t *)t; return u[0] == 0xEF && u[1] >= 0x80 && u[1] <= 0x9F && (u[2] & 0xC0) == 0x80 ? (int)((u[1] & 0x1Fu) << 6 | (u[2] & 0x3Fu)) : -1; }   /* SOMA_459_NOTAS: U+F000 + k */
static void nota_pon(char *t, int k) { uint32_t c = 0xF000u + (uint32_t)k; t[0] = (char)0xEF; t[1] = (char)(0x80 | ((c >> 6) & 0x3F)); t[2] = (char)(0x80 | (c & 0x3F)); }
static void fffd(char *t) { t[0] = (char)0xEF; t[1] = (char)0xBF; t[2] = (char)0xBD; }
static const char *const ESTILOS[DCE_N] = { "Normal", "T\303\255tulo 1", "T\303\255tulo 2", "T\303\255tulo 3", "Vi\303\261etas", "Numerada", "Cita", "\303\215ndice 1", "\303\215ndice 2", "\303\215ndice 3" };
const char *dc_nombre_estilo(int e) { return e >= 0 && e < DCE_N ? ESTILOS[e] : ESTILOS[0]; }

/* ---------------------------------------------------------------- memoria */
static int par_hueco(struct dc_par *p, uint32_t extra)
{
    if (p->n + extra > DC_MAXN) return 0;
    if (p->n + extra + 1 <= p->cap) return 1;
    uint32_t nc = p->cap ? p->cap : 32; while (nc < p->n + extra + 1) nc *= 2;
    char *t = (char *)hj_alloc(nc); uint16_t *f = (uint16_t *)hj_alloc(nc * 2u);
    if (!t || !f) { if (t) hj_free(t); if (f) hj_free(f); return 0; }
    if (p->t) { dm(t, p->t, p->n); dmf(f, p->f, p->n); hj_free(p->t); hj_free(p->f); }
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
    if (d->at) hj_free(d->at);
    for (int z = 0; z < DCZ_N; z++) if (d->zona[z]) { dc_libera(d->zona[z]); hj_free(d->zona[z]); }   /* SOMA_440_PAGINA */
    if (d->tb) hj_free(d->tb);                                        /* SOMA_444_TABLAS */
    for (uint32_t k = 0; k < d->nimg; k++) img_suelta(d->img[k].dat);   /* SOMA_445_IMAGENES */
    if (d->img) hj_free(d->img);
    for (uint32_t k = 0; k < d->nnota; k++) if (d->nota[k]) { dc_libera(d->nota[k]); hj_free(d->nota[k]); }   /* SOMA_459_NOTAS */
    if (d->nota) hj_free(d->nota);
    for (uint32_t k = 0; k < d->ncom; k++) if (d->com[k].t) hj_free(d->com[k].t);   /* SOMA_934_COMENTARIOS */
    if (d->com) hj_free(d->com);
    if (d->rev) hj_free(d->rev);                                      /* SOMA_1060_CAMBIOS */
    dz(d, sizeof *d);
}
int dc_copia(struct dc_doc *dst, const struct dc_doc *src)
{
    dz(dst, sizeof *dst);
    if (!doc_hueco(dst, src->np ? src->np : 1)) return -1;
    if (src->nat) {                                               /* SOMA_431_FORMATO: la tabla de atributos tal cual */
        dst->at = (struct dc_atr *)hj_alloc(src->nat * (uint32_t)sizeof *dst->at);
        if (!dst->at) { hj_free(dst->p); dz(dst, sizeof *dst); return -1; }
        dm(dst->at, src->at, src->nat * (uint32_t)sizeof *dst->at); dst->nat = dst->capat = src->nat;
    }
    for (uint32_t i = 0; i < src->np; i++) {
        struct dc_par *p = &dst->p[i]; dz(p, sizeof *p);
        if (!par_hueco(p, src->p[i].n)) { dst->np = i; dc_libera(dst); return -1; }
        dm(p->t, src->p[i].t, src->p[i].n); dmf(p->f, src->p[i].f, src->p[i].n); p->n = src->p[i].n; p->t[p->n] = 0;
        p->estilo = src->p[i].estilo; p->alin = src->p[i].alin; p->fm = src->p[i].fm; p->pf = src->p[i].pf;   /* SOMA_439_PARRAFO */
        p->tabla = src->p[i].tabla; p->fila = src->p[i].fila; p->col = src->p[i].col; p->fondo = src->p[i].fondo;   /* SOMA_444_TABLAS */
        p->mins = src->p[i].mins; p->mdel = src->p[i].mdel;            /* SOMA_1060_CAMBIOS */
        dst->np = i + 1;
    }
    if (!dst->np) { dc_libera(dst); if (dc_nuevo(dst)) return -1; }   /* SOMA_431_FORMATO: sin perder la tabla */
    if (src->ntb) {                                                   /* SOMA_444_TABLAS */
        dst->tb = (struct dc_tbl *)hj_alloc(src->ntb * (uint32_t)sizeof *dst->tb);
        if (!dst->tb) { dc_libera(dst); return -1; }
        dm(dst->tb, src->tb, src->ntb * (uint32_t)sizeof *dst->tb); dst->ntb = dst->captb = src->ntb;
    }
    if (src->nimg) {                                                  /* SOMA_445_IMAGENES: los mismos bytes, uno mas que los usa */
        dst->img = (struct dc_img *)hj_alloc(src->nimg * (uint32_t)sizeof *dst->img);
        if (!dst->img) { dc_libera(dst); return -1; }
        dm(dst->img, src->img, src->nimg * (uint32_t)sizeof *dst->img); dst->nimg = dst->capimg = src->nimg;
        for (uint32_t k = 0; k < dst->nimg; k++) dst->img[k].dat->ref++;
    }
    dst->pag = src->pag;                                              /* SOMA_440_PAGINA: la pagina y los encabezados y pies */
    for (int z = 0; z < DCZ_N; z++) {
        if (!src->zona[z]) continue;
        struct dc_doc *x = (struct dc_doc *)hj_alloc((uint32_t)sizeof *x);
        if (!x || dc_copia(x, src->zona[z])) { if (x) hj_free(x); dc_libera(dst); return -1; }
        dst->zona[z] = x;
    }
    if (src->nnota) {                                                 /* SOMA_459_NOTAS */
        dst->nota = (struct dc_doc **)hj_alloc(src->nnota * (uint32_t)sizeof *dst->nota);
        if (!dst->nota) { dc_libera(dst); return -1; }
        dst->capnota = src->nnota;
        for (uint32_t k = 0; k < src->nnota; k++) {
            struct dc_doc *x = (struct dc_doc *)hj_alloc((uint32_t)sizeof *x);
            if (!x || dc_copia(x, src->nota[k])) { if (x) hj_free(x); dc_libera(dst); return -1; }
            dst->nota[k] = x; dst->nnota = k + 1;
        }
    }
    for (uint32_t k = 0; k < src->ncom; k++) {                        /* SOMA_934_COMENTARIOS: los mismos numeros */
        const struct dc_com *c = &src->com[k];
        if (dc_com_nuevo(dst, c->t, c->n, c->autor, c->fecha) != (int)k) { dc_libera(dst); return -1; }
        dst->com[k].hecho = c->hecho;
    }
    if (src->nrev) {                                                  /* SOMA_1060_CAMBIOS */
        dst->rev = (struct dc_rev *)hj_alloc(src->nrev * (uint32_t)sizeof *dst->rev); if (!dst->rev) { dc_libera(dst); return -1; }
        dm(dst->rev, src->rev, src->nrev * (uint32_t)sizeof *dst->rev); dst->nrev = dst->caprev = src->nrev;
    }
    dst->marcar = src->marcar; dst->rastreo = src->rastreo;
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
static uint16_t rev_entra(struct dc_doc *d, uint16_t f); static void rev_borra(struct dc_doc *d, struct dc_pos a, struct dc_pos b); static int rev_toca(const struct dc_doc *d, const struct dc_par *p, uint32_t a, uint32_t b);   /* SOMA_1060_CAMBIOS (doc_cambios.inc) */
/* parte el parrafo en at; el nuevo lleva el estilo est */
static struct dc_pos parte(struct dc_doc *d, struct dc_pos at, int est)
{
    struct dc_par *b = par_nuevo(d, at.p + 1, est, d->p[at.p].alin);
    if (!b) return at;
    struct dc_par *a = &d->p[at.p];
    uint16_t marca = at.o > 0 ? a->f[at.o - 1] : a->n ? a->f[0] : a->fm;   /* SOMA_431_FORMATO: el parrafo nuevo sigue con ese formato */
    b->fm = marca; if (at.o == 0) a->fm = marca;
    b->pf = a->pf; b->pf.marcas &= (uint8_t)~DCM_SALTO;                /* SOMA_439_PARRAFO: el nuevo sigue con el formato (sin el salto) */
    b->tabla = a->tabla; b->fila = a->fila; b->col = a->col; b->fondo = a->fondo;   /* SOMA_444_TABLAS: en la misma celda */
    uint32_t k = a->n - at.o;
    if (k && par_hueco(b, k)) { dm(b->t, a->t + at.o, k); dmf(b->f, a->f + at.o, k); b->n = k; b->t[k] = 0; a->n = at.o; a->t[a->n] = 0; }
    if (d->rastreo != DC_REV_CRUDO) { b->mins = a->mins; b->mdel = a->mdel; a->mins = d->rastreo <= d->nrev ? d->rastreo : 0; a->mdel = 0; }   /* SOMA_1060_CAMBIOS: el fin nuevo es el del primero; un lector no toca el suyo */
    struct dc_pos r = { at.p + 1, 0 };
    return r;
}
struct dc_pos dc_parte(struct dc_doc *d, struct dc_pos at)
{
    at = dc_ajusta(d, at);
    struct dc_par *a = &d->p[at.p];
    int est = a->estilo;
    if ((est == DCE_VINETA || est == DCE_NUMERADA) && a->n == 0) { a->estilo = DCE_NORMAL; return at; }   /* Intro en un elemento vacio: fin de la lista */
    int sig = (DCE_ES_TITULO(est) || DCE_ES_INDICE(est)) && at.o >= a->n ? DCE_NORMAL : est;   /* tras un titulo (o el final de una linea del indice: SOMA_456_INDICE), texto normal */
    return parte(d, at, sig);
}
struct dc_pos dc_inserta(struct dc_doc *d, struct dc_pos at, const char *s, uint32_t n, uint16_t f)
{
    at = dc_ajusta(d, at);
    if (f >= DC_ATR_FIJOS + d->nat) f = 0;                        /* SOMA_431_FORMATO: solo atributos de este documento */
    f = rev_entra(d, f);                                          /* SOMA_1060_CAMBIOS */
    for (uint32_t i = 0; i < n; ) {
        if (s[i] == '\r') { i++; continue; }
        if (s[i] == '\n') { at = parte(d, at, d->p[at.p].estilo); i++; continue; }
        uint32_t j = i; while (j < n && s[j] != '\n' && s[j] != '\r') j++;
        struct dc_par *p = &d->p[at.p];
        uint32_t k = j - i;
        if (!par_hueco(p, k)) break;
        dm(p->t + at.o + k, p->t + at.o, p->n - at.o); dmf(p->f + at.o + k, p->f + at.o, p->n - at.o);
        for (uint32_t q = 0; q < k; q++) { char c = s[i + q]; p->t[at.o + q] = (uint8_t)c < 32 && c != '\t' ? ' ' : c; p->f[at.o + q] = f; }
        for (uint32_t q = 0; q + 3 <= k; q++) if (img_cp(p->t + at.o + q) >= 0 || nota_cp(p->t + at.o + q) >= 0) { fffd(p->t + at.o + q); q += 2; }   /* SOMA_445_IMAGENES, SOMA_459_NOTAS: lo de fuera no trae imagenes ni notas (U+FFFD) */
        p->n += k; p->t[p->n] = 0; at.o += k;
        i = j;
    }
    return at;
}
static int mismo_sitio(const struct dc_par *a, const struct dc_par *b) { return a->tabla == b->tabla && (!a->tabla || (a->fila == b->fila && a->col == b->col)); }
static struct dc_pos borra_tramo(struct dc_doc *d, struct dc_pos a, struct dc_pos b)
{
    if (!dc_pos_cmp(a, b)) return a;
    struct dc_par *pa = &d->p[a.p], *pb = &d->p[b.p];
    uint16_t f0 = a.o < pa->n ? pa->f[a.o] : pa->n ? pa->f[pa->n - 1] : pa->fm;   /* SOMA_431_FORMATO: si queda vacio, lo recuerda */
    if (a.p == b.p) {
        dm(pa->t + a.o, pa->t + b.o, pa->n - b.o); dmf(pa->f + a.o, pa->f + b.o, pa->n - b.o);
        pa->n -= b.o - a.o; pa->t[pa->n] = 0; if (!pa->n) pa->fm = f0; return a;
    }
    uint32_t cola = pb->n - b.o;                                 /* lo de detras de b se une a a */
    if (!par_hueco(pa, cola)) return a;
    pb = &d->p[b.p];
    dm(pa->t + a.o, pb->t + b.o, cola); dmf(pa->f + a.o, pb->f + b.o, cola);
    pa->n = a.o + cola; pa->t[pa->n] = 0;
    if (!pa->n) pa->fm = f0;
    pa->mins = pb->mins; pa->mdel = pb->mdel;                     /* SOMA_1060_CAMBIOS: el fin que queda es el del ultimo */
    for (uint32_t i = a.p + 1; i <= b.p; i++) par_libera(&d->p[i]);
    dm(&d->p[a.p + 1], &d->p[b.p + 1], (d->np - b.p - 1) * (uint32_t)sizeof d->p[0]);
    d->np -= b.p - a.p;
    return a;
}
/* SOMA_1060_CAMBIOS: une dos parrafos seguidos (x = el final de uno, y = el principio del siguiente); si el primero esta vacio, el que queda es el segundo, con su estilo */
static void une_par(struct dc_doc *d, struct dc_pos x, struct dc_pos y)
{
    if (d->p[x.p].n) { (void)borra_tramo(d, x, y); return; }
    par_libera(&d->p[x.p]); dm(&d->p[x.p], &d->p[x.p + 1], (d->np - x.p - 1) * (uint32_t)sizeof d->p[0]); d->np--;
}
/* SOMA_444_TABLAS: lo que cruza celdas (o entra o sale de una tabla) se borra por tramos del mismo sitio, sin unir celdas */
struct dc_pos dc_borra(struct dc_doc *d, struct dc_pos a, struct dc_pos b)
{
    a = dc_ajusta(d, a); b = dc_ajusta(d, b);
    if (dc_pos_cmp(a, b) > 0) { struct dc_pos t = a; a = b; b = t; }
    if (!dc_pos_cmp(a, b)) return a;
    if (d->rastreo && d->rastreo <= d->nrev) { rev_borra(d, a, b); return dc_ajusta(d, a); }   /* SOMA_1060_CAMBIOS */
    uint32_t fin = b.p;
    for (;;) {
        uint32_t ini = fin; while (ini > a.p && mismo_sitio(&d->p[ini - 1], &d->p[fin])) ini--;
        struct dc_pos x = { ini, ini == a.p ? a.o : 0 }, y = { fin, fin == b.p ? b.o : d->p[fin].n };
        (void)borra_tramo(d, x, y);
        if (ini == a.p) break;
        fin = ini - 1;
    }
    return a;
}
/* ---------------------------------------------------------------- SOMA_431_FORMATO: atributos */
static const struct dc_atr CERO;
static struct dc_atr g_fijo[DC_ATR_FIJOS];
const struct dc_atr *dc_atr_de(const struct dc_doc *d, uint16_t id)
{
    if (id < DC_ATR_FIJOS) { struct dc_atr *a = &g_fijo[id]; a->fl = (uint8_t)id; return a; }   /* la mascara es el numero */
    if (d && (uint32_t)(id - DC_ATR_FIJOS) < d->nat) return &d->at[id - DC_ATR_FIJOS];
    return &CERO;
}
int dc_atr_igual(const struct dc_atr *a, const struct dc_atr *b) { return a->fl == b->fl && a->fuente == b->fuente && a->tam == b->tam && a->color == b->color && a->fondo == b->fondo && a->enl == b->enl && a->com == b->com && a->ins == b->ins && a->del == b->del; }   /* SOMA_934: com */
void dc_atr_norma(struct dc_atr *a)
{
    a->fl &= DCF_MARCAS;
    if ((a->fl & DCF_SUP) && (a->fl & DCF_SUB)) a->fl &= (uint8_t)~DCF_SUB;
    if (a->fuente >= DCL_N) a->fuente = DCL_ESTILO;
    if (a->tam && a->tam < DC_TAM_MIN) a->tam = DC_TAM_MIN;
    if (a->tam > DC_TAM_MAX) a->tam = DC_TAM_MAX;
    if (a->color) a->color = DC_RGB(a->color);
    if (a->fondo) a->fondo = DC_RGB(a->fondo);
    if (a->enl && !*dc_url(a->enl)) a->enl = 0;                     /* SOMA_455_VINCULOS */
}
/* quita de la tabla los atributos que ya no usa ningun caracter (y renumera) */
static void compacta(struct dc_doc *d)
{
    uint16_t *nuevo = (uint16_t *)hj_alloc(d->nat * 2u + 2u); if (!nuevo) return;
    for (uint32_t k = 0; k < d->nat; k++) nuevo[k] = 0;
    for (uint32_t i = 0; i < d->np; i++) { for (uint32_t o = 0; o < d->p[i].n; o++) { uint16_t f = d->p[i].f[o]; if (f >= DC_ATR_FIJOS && (uint32_t)(f - DC_ATR_FIJOS) < d->nat) nuevo[f - DC_ATR_FIJOS] = 1; }
        uint16_t f = d->p[i].fm; if (f >= DC_ATR_FIJOS && (uint32_t)(f - DC_ATR_FIJOS) < d->nat) nuevo[f - DC_ATR_FIJOS] = 1; }
    uint32_t m = 0;
    for (uint32_t k = 0; k < d->nat; k++) if (nuevo[k]) { d->at[m] = d->at[k]; nuevo[k] = (uint16_t)(DC_ATR_FIJOS + m); m++; }
    for (uint32_t i = 0; i < d->np; i++) for (uint32_t o = 0; o < d->p[i].n; o++) { uint16_t f = d->p[i].f[o]; if (f >= DC_ATR_FIJOS) d->p[i].f[o] = (uint32_t)(f - DC_ATR_FIJOS) < d->nat ? nuevo[f - DC_ATR_FIJOS] : 0; }
    for (uint32_t i = 0; i < d->np; i++) { uint16_t f = d->p[i].fm; if (f >= DC_ATR_FIJOS) d->p[i].fm = (uint32_t)(f - DC_ATR_FIJOS) < d->nat && nuevo[f - DC_ATR_FIJOS] ? nuevo[f - DC_ATR_FIJOS] : 0; }
    d->nat = m;
    hj_free(nuevo);
}
uint16_t dc_atr_id(struct dc_doc *d, const struct dc_atr *a0)
{
    struct dc_atr a = *a0; dc_atr_norma(&a);
    if (!a.fuente && !a.tam && !a.color && !a.fondo && !a.enl && !a.com && !a.ins && !a.del) return a.fl;    /* solo marcas (SOMA_934: y sin comentario) */
    for (uint32_t k = 0; k < d->nat; k++) if (dc_atr_igual(&d->at[k], &a)) return (uint16_t)(DC_ATR_FIJOS + k);
    if (d->nat >= DC_MAXATR) { compacta(d); if (d->nat >= DC_MAXATR) return a.fl; }
    if (d->nat == d->capat) {
        uint32_t nc = d->capat ? d->capat * 2 : 16; if (nc > DC_MAXATR) nc = DC_MAXATR;
        struct dc_atr *x = (struct dc_atr *)hj_alloc(nc * (uint32_t)sizeof *x); if (!x) return a.fl;
        if (d->at) { dm(x, d->at, d->nat * (uint32_t)sizeof *x); hj_free(d->at); }
        d->at = x; d->capat = nc;
    }
    d->at[d->nat] = a;
    return (uint16_t)(DC_ATR_FIJOS + d->nat++);
}
void dc_atr_campo(struct dc_atr *a, int campo, uint32_t v)
{
    if (campo == DCC_FUENTE) a->fuente = (uint8_t)(v < DCL_N ? v : 0);
    else if (campo == DCC_TAM) a->tam = (uint16_t)(v > DC_TAM_MAX ? DC_TAM_MAX : v);
    else if (campo == DCC_COLOR) a->color = v ? DC_RGB(v) : 0;
    else if (campo == DCC_FONDO) a->fondo = v ? DC_RGB(v) : 0;
    else if (campo == DCC_VERT) a->fl = (uint8_t)((a->fl & ~(DCF_SUP | DCF_SUB)) | (v & (DCF_SUP | DCF_SUB)));
    else if (campo == DCC_ENL) a->enl = (uint16_t)(v <= 0xFFFFu ? v : 0);   /* SOMA_455_VINCULOS */
    else if (campo == DCC_COM) a->com = (uint16_t)(v <= DC_COM_MAX ? v : 0);   /* SOMA_934_COMENTARIOS */
    else if (campo == DCC_INS) a->ins = (uint16_t)(v <= DC_REV_MAX ? v : 0);   /* SOMA_1060_CAMBIOS */
    else if (campo == DCC_DEL) a->del = (uint16_t)(v <= DC_REV_MAX ? v : 0);
    dc_atr_norma(a);
}
/* ---------------------------------------------------------------- SOMA_455_VINCULOS: las direcciones de los vinculos */
static char *g_url[DC_URL_N + 1]; static uint32_t g_nurl, g_url_bytes;
#define URL_HASH 16384u
static uint16_t g_url_h[URL_HASH];
int dc_url_valida(const char *u, uint32_t n)
{
    if (!u || !n || n > DC_URL_MAX) return 0;
    for (uint32_t i = 0; i < n; i++) {
        uint8_t c = (uint8_t)u[i];
        if (c <= 32 || c == 127 || c == '"' || c == '<' || c == '>' || c == '\\' || c == '^' || c == '`' || c == '{' || c == '|' || c == '}') return 0;
        if (c >= 0x80) {                                             /* UTF-8 bien formado (las direcciones con tildes) */
            uint32_t k = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 ? 1 : 0;
            if (!k || c > 0xF4 || i + k >= n) return 0;
            for (uint32_t j = 1; j <= k; j++) if (((uint8_t)u[i + j] & 0xC0) != 0x80) return 0;
            i += k;
        }
    }
    return 1;
}
static uint32_t url_hash(const char *u, uint32_t n) { uint32_t h = 2166136261u; for (uint32_t i = 0; i < n; i++) { h ^= (uint8_t)u[i]; h *= 16777619u; } return h; }
static int url_igual(const char *a, const char *b, uint32_t n) { for (uint32_t i = 0; i < n; i++) if (a[i] != b[i]) return 0; return !a[n]; }
uint16_t dc_url_id(const char *u, uint32_t n)
{
    if (!dc_url_valida(u, n)) return 0;
    uint32_t h = url_hash(u, n) & (URL_HASH - 1);
    for (uint32_t k = 0; k < URL_HASH; k++, h = (h + 1) & (URL_HASH - 1)) {
        uint16_t id = g_url_h[h];
        if (!id) break;
        if (url_igual(g_url[id], u, n)) return id;
    }
    if (g_nurl >= DC_URL_N || g_url_bytes + n > 4u * 1024u * 1024u) return 0;   /* lleno: el texto se queda sin vinculo */
    char *c = (char *)hj_alloc(n + 1); if (!c) return 0;
    dm(c, u, n); c[n] = 0;
    g_url[++g_nurl] = c; g_url_bytes += n + 1; g_url_h[h] = (uint16_t)g_nurl;
    return (uint16_t)g_nurl;
}
const char *dc_url(uint16_t id) { return id && id <= g_nurl ? g_url[id] : ""; }
static int empieza(const char *u, const char *p) { uint32_t i = 0; for (; p[i]; i++) { char c = u[i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != p[i]) return 0; } return 1; }
int dc_url_segura(const char *u) { return u && (empieza(u, "http://") || empieza(u, "https://") || empieza(u, "mailto:")); }
uint32_t dc_url_normal(const char *u, uint32_t n, char *o, uint32_t cap)
{
    while (n && (u[0] == ' ' || u[0] == '\t')) { u++; n--; }
    while (n && (u[n - 1] == ' ' || u[n - 1] == '\t' || u[n - 1] == '\n' || u[n - 1] == '\r')) n--;
    if (!dc_url_valida(u, n)) return 0;
    const char *pre = "";
    int esquema = 0; for (uint32_t i = 0; i < n && i < 12; i++) { char c = u[i]; if (c == ':') { esquema = i > 1; break; } if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.')) break; }
    int arroba = 0, punto = 0; for (uint32_t i = 0; i < n; i++) { if (u[i] == '@') arroba++; if (u[i] == '.') punto = 1; }
    if (u[0] == '#') pre = "";
    else if (esquema) pre = "";
    else if (arroba == 1 && punto && u[0] != '@') pre = "mailto:";
    else if (punto) pre = "https://";
    else return 0;
    uint32_t lp = 0; while (pre[lp]) lp++;
    if (lp + n + 1 > cap || lp + n > DC_URL_MAX) return 0;
    for (uint32_t i = 0; i < lp; i++) o[i] = pre[i];
    for (uint32_t i = 0; i < n; i++) o[lp + i] = u[i];
    o[lp + n] = 0;
    return lp + n;
}
int dc_enlace_rango(const struct dc_doc *d, struct dc_pos x, struct dc_pos *a, struct dc_pos *b)
{
    x = dc_ajusta(d, x);
    const struct dc_par *p = &d->p[x.p];
    uint32_t o = x.o;
    uint16_t e = o < p->n ? dc_atr_de(d, p->f[o])->enl : 0;
    if (!e && o > 0) { o = dc_ant(p, o); e = dc_atr_de(d, p->f[o])->enl; }
    if (!e) return 0;
    uint32_t i = o, j = o;
    while (i > 0 && dc_atr_de(d, p->f[i - 1])->enl == e) i--;
    while (j < p->n && dc_atr_de(d, p->f[j])->enl == e) j++;
    if (a) { a->p = x.p; a->o = i; }
    if (b) { b->p = x.p; b->o = j; }
    return e;
}
/* cambia cada atributo de [a, b) con cambia(); recuerda las ultimas traducciones (el mismo atributo, el mismo resultado) */
struct cambio_atr { int modo; uint8_t mask; int on; int campo; uint32_t v; const struct dc_atr *x; };
static void aplica_cambio(const struct cambio_atr *c, struct dc_atr *a)
{
    if (c->modo == 0) { if (c->on) { a->fl |= c->mask; if (c->mask & DCF_SUP) a->fl &= (uint8_t)~DCF_SUB; if (c->mask & DCF_SUB) a->fl &= (uint8_t)~DCF_SUP; } else a->fl &= (uint8_t)~c->mask; }
    else if (c->modo == 1) dc_atr_campo(a, c->campo, c->v);
    else { uint16_t e = a->enl, cm = a->com, in = a->ins, de = a->del; *a = c->x ? *c->x : CERO; a->enl = e; a->com = cm; a->ins = in; a->del = de; }   /* SOMA_455_VINCULOS: quitar o copiar el formato no toca el vinculo (SOMA_934: ni el comentario) */
    dc_atr_norma(a);
}
static int cambia_rango(struct dc_doc *d, struct dc_pos a, struct dc_pos b, const struct cambio_atr *c)
{
    a = dc_ajusta(d, a); b = dc_ajusta(d, b);
    if (dc_pos_cmp(a, b) > 0) { struct dc_pos t = a; a = b; b = t; }
    uint16_t de[16], a_[16]; int nm = 0; uint32_t nat0 = d->nat;
    int r = 0;
    for (uint32_t i = a.p; i <= b.p && i < d->np; i++) {
        struct dc_par *p = &d->p[i];
        uint32_t o0 = i == a.p ? a.o : 0, o1 = i == b.p ? b.o : p->n;
        if (!p->n && (a.p != b.p || !dc_pos_cmp(a, b))) {               /* vacio (en el tramo o donde esta el cursor): su marca */
            struct dc_atr x = *dc_atr_de(d, p->fm); aplica_cambio(c, &x); uint16_t g = dc_atr_id(d, &x);
            if (g != p->fm) { p->fm = g; r = 1; }
            nm = 0; nat0 = d->nat;
            continue;
        }
        for (uint32_t o = o0; o < o1; o++) {
            uint16_t f = p->f[o], g = 0; int hay = 0;
            if (d->nat < nat0) nm = 0;                               /* se compacto: lo recordado ya no vale */
            nat0 = d->nat;
            for (int k = 0; k < nm; k++) if (de[k] == f) { g = a_[k]; hay = 1; break; }
            if (!hay) {
                struct dc_atr x = *dc_atr_de(d, f); aplica_cambio(c, &x); g = dc_atr_id(d, &x);
                if (d->nat < nat0) { nm = 0; nat0 = d->nat; f = p->f[o]; }  /* compactado al anadir: f ya esta renumerado */
                if (nm < 16) { de[nm] = f; a_[nm] = g; nm++; } else { de[0] = f; a_[0] = g; }
            }
            if (g != p->f[o]) { p->f[o] = g; r = 1; }
        }
    }
    return r;
}
int dc_formato(struct dc_doc *d, struct dc_pos a, struct dc_pos b, uint8_t mask, int on)
{
    struct cambio_atr c; dz(&c, sizeof c); c.modo = 0; c.mask = (uint8_t)(mask & DCF_MARCAS); c.on = on;
    return cambia_rango(d, a, b, &c);
}
int dc_pon(struct dc_doc *d, struct dc_pos a, struct dc_pos b, int campo, uint32_t v)
{
    struct cambio_atr c; dz(&c, sizeof c); c.modo = 1; c.campo = campo; c.v = v;
    return cambia_rango(d, a, b, &c);
}
int dc_aplica(struct dc_doc *d, struct dc_pos a, struct dc_pos b, const struct dc_atr *x)
{
    struct cambio_atr c; dz(&c, sizeof c); c.modo = 2; c.x = x;
    return cambia_rango(d, a, b, &c);
}
uint32_t dc_atr_rango(const struct dc_doc *d, struct dc_pos a, struct dc_pos b, struct dc_atr *o)
{
    a = dc_ajusta(d, a); b = dc_ajusta(d, b);
    if (dc_pos_cmp(a, b) > 0) { struct dc_pos t = a; a = b; b = t; }
    *o = *dc_atr_de(d, dc_formato_en(d, a)); if (!dc_pos_cmp(a, b)) return 0;
    uint32_t mezcla = 0; int primero = 1;
    for (uint32_t i = a.p; i <= b.p && i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        uint32_t o0 = i == a.p ? a.o : 0, o1 = i == b.p ? b.o : p->n; uint16_t ult = 0xFFFF;
        for (uint32_t q = o0; q < o1; q++) {
            if (p->f[q] == ult) continue;
            ult = p->f[q]; const struct dc_atr *x = dc_atr_de(d, ult);
            if (primero) { *o = *x; primero = 0; continue; }
            if (x->fuente != o->fuente) mezcla |= DCC_FUENTE;
            if (x->tam != o->tam) mezcla |= DCC_TAM;
            if (x->color != o->color) mezcla |= DCC_COLOR;
            if (x->fondo != o->fondo) mezcla |= DCC_FONDO;
            if ((x->fl ^ o->fl) & (DCF_SUP | DCF_SUB)) mezcla |= DCC_VERT;
            if (x->enl != o->enl) mezcla |= DCC_ENL;                   /* SOMA_455_VINCULOS */
        }
    }
    return mezcla;
}
static const char *const FUENTES[DCL_X0] = { "Del estilo", "Liberation Sans", "Liberation Serif", "Liberation Mono" };
const char *dc_nombre_fuente(int f) { return DCL_ES_X(f) ? fx_nombre(f - DCL_X0) : f >= 0 && f < DCL_X0 ? FUENTES[f] : FUENTES[0]; }   /* SOMA_517_FUENTES */
uint16_t dc_formato_en(const struct dc_doc *d, struct dc_pos x)
{
    x = dc_ajusta(d, x);
    const struct dc_par *p = &d->p[x.p];
    if (x.o > 0) return p->f[dc_ant(p, x.o)];
    return p->n ? p->f[0] : p->fm;
}
int dc_tiene(const struct dc_doc *d, struct dc_pos a, struct dc_pos b, uint8_t mask)
{
    a = dc_ajusta(d, a); b = dc_ajusta(d, b);
    if (dc_pos_cmp(a, b) > 0) { struct dc_pos t = a; a = b; b = t; }
    if (!dc_pos_cmp(a, b)) return (dc_atr_de(d, dc_formato_en(d, a))->fl & mask) == mask;
    int alguno = 0;
    for (uint32_t i = a.p; i <= b.p && i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        uint32_t o0 = i == a.p ? a.o : 0, o1 = i == b.p ? b.o : p->n;
        for (uint32_t o = o0; o < o1; o++) { if ((dc_atr_de(d, p->f[o])->fl & mask) != mask) return 0; alguno = 1; }
    }
    return alguno;
}
void dc_estilo(struct dc_doc *d, uint32_t pa, uint32_t pb, int e) { if (e < 0 || e >= DCE_N) return; for (uint32_t i = pa; i <= pb && i < d->np; i++) d->p[i].estilo = (uint8_t)e; }
/* ---------------------------------------------------------------- SOMA_440_PAGINA: la pagina, el encabezado y el pie */
void dc_pag_defecto(struct dc_pag *g)
{
    dz(g, sizeof *g);
    g->ancho = 11906; g->alto = 16838; g->sup = g->inf = 1417; g->izq = g->der = 1701; g->cab = g->pie = 708; g->inicio = 1;
}
void dc_pag_norma(struct dc_pag *g)
{
    if (!g->ancho) { uint8_t m = g->marcas; uint16_t ini = g->inicio; dc_pag_defecto(g); g->marcas = m; g->inicio = ini ? ini : 1; }
    if (g->ancho < DC_PAG_MIN) g->ancho = DC_PAG_MIN;
    if (g->ancho > DC_MAXMED) g->ancho = DC_MAXMED;
    if (g->alto < DC_PAG_MIN) g->alto = DC_PAG_MIN;
    if (g->alto > DC_MAXMED) g->alto = DC_MAXMED;
    int32_t libre_h = (int32_t)g->ancho - 1134, libre_v = (int32_t)g->alto - 1134;    /* quedan al menos 2 cm de texto */
    if ((int32_t)g->izq + g->der > libre_h) { int32_t t = (int32_t)g->izq + g->der; g->izq = (uint16_t)((int64_t)g->izq * libre_h / t); g->der = (uint16_t)(libre_h - g->izq); }
    if ((int32_t)g->sup + g->inf > libre_v) { int32_t t = (int32_t)g->sup + g->inf; g->sup = (uint16_t)((int64_t)g->sup * libre_v / t); g->inf = (uint16_t)(libre_v - g->sup); }
    if (g->cab > g->alto / 3) g->cab = (uint16_t)(g->alto / 3);
    if (g->pie > g->alto / 3) g->pie = (uint16_t)(g->alto / 3);
    if (g->inicio > 9999) g->inicio = 9999;
    g->marcas &= DCG_TODO;
}
int dc_pag_igual(const struct dc_pag *a, const struct dc_pag *b)
{
    return a->ancho == b->ancho && a->alto == b->alto && a->sup == b->sup && a->inf == b->inf && a->izq == b->izq && a->der == b->der
        && a->cab == b->cab && a->pie == b->pie && a->inicio == b->inicio && a->marcas == b->marcas;
}
void dc_pag_de(const struct dc_doc *d, struct dc_pag *g) { *g = d->pag; dc_pag_norma(g); }
int dc_pag_pon(struct dc_doc *d, const struct dc_pag *g)
{
    struct dc_pag n = *g, v; dc_pag_norma(&n); dc_pag_de(d, &v);
    if (dc_pag_igual(&n, &v)) return 0;
    d->pag = n; return 1;
}
struct dc_doc *dc_zona(struct dc_doc *d, int z, int crear)
{
    if (z < 0 || z >= DCZ_N) return 0;
    if (d->zona[z] || !crear) return d->zona[z];
    struct dc_doc *x = (struct dc_doc *)hj_alloc((uint32_t)sizeof *x);
    if (!x) return 0;
    if (dc_nuevo(x)) { hj_free(x); return 0; }
    d->zona[z] = x; return x;
}
int dc_zona_vacia(const struct dc_doc *z) { return !z || !z->np || (z->np == 1 && !z->p[0].n); }
void dc_zona_quita(struct dc_doc *d, int z) { if (z >= 0 && z < DCZ_N && d->zona[z]) { dc_libera(d->zona[z]); hj_free(d->zona[z]); d->zona[z] = 0; } }
int dc_campo(const struct dc_par *p, uint32_t o)
{
    if (o + 3 > p->n) return DCK_NADA;
    const uint8_t *t = (const uint8_t *)p->t + o;
    if (t[0] != 0xEE || t[1] != 0x80) return DCK_NADA;
    return t[2] == 0x80 ? DCK_PAG : t[2] == 0x81 ? DCK_NPAG : DCK_NADA;
}
/* ---------------------------------------------------------------- SOMA_445_IMAGENES: imagenes */
static uint32_t be32(const uint8_t *b) { return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3]; }
int dc_img_medidas(const uint8_t *b, uint32_t n, int *w, int *h)
{
    uint32_t x = 0, y = 0; int f = DCIM_NADA;
    if (n >= 24 && b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G' && b[12] == 'I' && b[13] == 'H' && b[14] == 'D' && b[15] == 'R') { x = be32(b + 16); y = be32(b + 20); f = DCIM_PNG; }
    else if (n >= 10 && b[0] == 'G' && b[1] == 'I' && b[2] == 'F' && b[3] == '8') { x = (uint32_t)b[6] | (uint32_t)b[7] << 8; y = (uint32_t)b[8] | (uint32_t)b[9] << 8; f = DCIM_GIF; }
    else if (n >= 4 && b[0] == 0xFF && b[1] == 0xD8) {                 /* JPEG: el primer SOF */
        uint32_t i = 2;
        while (i + 9 < n) {
            if (b[i] != 0xFF) { i++; continue; }
            uint8_t m = b[i + 1];
            if (m == 0xFF) { i++; continue; }
            if (m == 0xD8 || m == 0x01 || (m >= 0xD0 && m <= 0xD7)) { i += 2; continue; }
            uint32_t l = (uint32_t)b[i + 2] << 8 | b[i + 3];
            if (l < 2) break;
            if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) { y = (uint32_t)b[i + 5] << 8 | b[i + 6]; x = (uint32_t)b[i + 7] << 8 | b[i + 8]; f = DCIM_JPEG; break; }
            if (m == 0xD9 || m == 0xDA) break;
            i += 2 + l;
        }
    }
    if (!f || !x || !y || x > 30000 || y > 30000) return DCIM_NADA;
    *w = (int)x; *h = (int)y; return f;
}
static int img_hueco(struct dc_doc *d)
{
    if (d->nimg >= DC_IMG_MAX) return 0;
    if (d->nimg < d->capimg) return 1;
    uint32_t nc = d->capimg ? d->capimg * 2 : 8; if (nc > DC_IMG_MAX) nc = DC_IMG_MAX;
    struct dc_img *x = (struct dc_img *)hj_alloc(nc * (uint32_t)sizeof *x); if (!x) return 0;
    if (d->img) { dm(x, d->img, d->nimg * (uint32_t)sizeof *x); hj_free(d->img); }
    d->img = x; d->capimg = nc; return 1;
}
static int32_t med(int32_t v) { return v < DC_IMG_MIN ? DC_IMG_MIN : v > DC_MAXMED ? DC_MAXMED : v; }
int dc_img_nueva(struct dc_doc *d, const uint8_t *b, uint32_t n, int32_t ancho, int32_t alto)
{
    int w, h, f = n <= DC_IMG_BYTES ? dc_img_medidas(b, n, &w, &h) : DCIM_NADA;
    if (!f || !img_hueco(d)) return -1;
    struct dc_imgdat *x = (struct dc_imgdat *)hj_alloc((uint32_t)sizeof *x + n); if (!x) return -1;
    x->ref = 1; x->n = n; dm(x->b, b, n);
    if (ancho <= 0 || alto <= 0) { ancho = w * 15; alto = h * 15; }  /* a 96 puntos por pulgada */
    if (ancho > DC_MAXMED || alto > DC_MAXMED) { int64_t a = ancho, l = alto; if (a >= l) { l = l * DC_MAXMED / a; a = DC_MAXMED; } else { a = a * DC_MAXMED / l; l = DC_MAXMED; } ancho = (int32_t)a; alto = (int32_t)l; }
    struct dc_img *m = &d->img[d->nimg]; m->dat = x; m->pw = (uint16_t)w; m->ph = (uint16_t)h; m->ancho = med(ancho); m->alto = med(alto); m->fmt = (uint8_t)f;
    return (int)d->nimg++;
}
int dc_img_copia(struct dc_doc *d, const struct dc_doc *src, int k)
{
    if (k < 0 || (uint32_t)k >= src->nimg || !img_hueco(d)) return -1;
    d->img[d->nimg] = src->img[k]; d->img[d->nimg].dat->ref++;
    return (int)d->nimg++;
}
int dc_img_en(const struct dc_par *p, uint32_t o) { if (o + 3 > p->n) return 0; int k = img_cp(p->t + o); return k < 0 ? 0 : k + 1; }
struct dc_pos dc_inserta_img(struct dc_doc *d, struct dc_pos at, int k, uint16_t f)
{
    at = dc_ajusta(d, at);
    if (k < 0 || (uint32_t)k >= d->nimg) return at;
    struct dc_pos e = dc_inserta(d, at, "\357\277\275", 3, f);
    if (e.p == at.p && e.o == at.o + 3) img_pon(d->p[at.p].t + at.o, k);
    return e;
}
int dc_img_tam(struct dc_doc *d, int k, int32_t ancho, int32_t alto)
{
    if (k < 0 || (uint32_t)k >= d->nimg) return 0;
    struct dc_img *m = &d->img[k]; ancho = med(ancho); alto = med(alto);
    if (m->ancho == ancho && m->alto == alto) return 0;
    m->ancho = ancho; m->alto = alto; return 1;
}
void dc_img_limpia(struct dc_doc *d)
{
    for (int z = 0; z < DCZ_N; z++) if (d->zona[z]) dc_img_limpia(d->zona[z]);
    for (uint32_t k = 0; k < d->nnota; k++) if (d->nota[k]) dc_img_limpia(d->nota[k]);   /* SOMA_459_NOTAS */
    if (!d->nimg) return;
    uint16_t *nuevo = (uint16_t *)hj_alloc(d->nimg * 2u); if (!nuevo) return;
    for (uint32_t k = 0; k < d->nimg; k++) nuevo[k] = 0xFFFF;
    uint32_t n = 0;                                                    /* en el orden en que salen */
    for (uint32_t i = 0; i < d->np; i++) for (uint32_t q = 0; q + 3 <= d->p[i].n; q++) { int k = img_cp(d->p[i].t + q); if (k < 0) continue; if ((uint32_t)k < d->nimg && nuevo[k] == 0xFFFF) nuevo[k] = (uint16_t)n++; q += 2; }
    struct dc_img *x = n ? (struct dc_img *)hj_alloc(n * (uint32_t)sizeof *x) : 0;
    if (n && !x) { hj_free(nuevo); return; }
    for (uint32_t k = 0; k < d->nimg; k++) { if (nuevo[k] == 0xFFFF) img_suelta(d->img[k].dat); else x[nuevo[k]] = d->img[k]; }
    for (uint32_t i = 0; i < d->np; i++) for (uint32_t q = 0; q + 3 <= d->p[i].n; q++) { int k = img_cp(d->p[i].t + q); if (k < 0) continue;
        if ((uint32_t)k < d->nimg) img_pon(d->p[i].t + q, nuevo[k]); else { d->p[i].t[q] = (char)0xEF; d->p[i].t[q + 1] = (char)0xBF; d->p[i].t[q + 2] = (char)0xBD; } q += 2; }
    hj_free(d->img); hj_free(nuevo); d->img = x; d->nimg = d->capimg = n;
}
/* ---------------------------------------------------------------- SOMA_459_NOTAS: notas al pie */
int dc_nota_en(const struct dc_par *p, uint32_t o) { if (o + 3 > p->n) return 0; int k = nota_cp(p->t + o); return k < 0 ? 0 : k + 1; }
static int nota_hueco(struct dc_doc *d)
{
    if (d->nnota >= DC_NOTA_MAX) return 0;
    if (d->nnota < d->capnota) return 1;
    uint32_t nc = d->capnota ? d->capnota * 2 : 4; if (nc > DC_NOTA_MAX) nc = DC_NOTA_MAX;
    struct dc_doc **x = (struct dc_doc **)hj_alloc(nc * (uint32_t)sizeof *x); if (!x) return 0;
    if (d->nota) { dm(x, d->nota, d->nnota * (uint32_t)sizeof *x); hj_free(d->nota); }
    d->nota = x; d->capnota = nc; return 1;
}
static int nota_pon_doc(struct dc_doc *d, struct dc_doc *x)            /* x (hj_alloc) pasa a ser de d: su numero o -1 (y x liberado) */
{
    if (!nota_hueco(d)) { dc_libera(x); hj_free(x); return -1; }
    d->nota[d->nnota] = x; return (int)d->nnota++;
}
int dc_nota_nueva(struct dc_doc *d)
{
    struct dc_doc *x = (struct dc_doc *)hj_alloc((uint32_t)sizeof *x); if (!x) return -1;
    if (dc_nuevo(x)) { hj_free(x); return -1; }
    return nota_pon_doc(d, x);
}
int dc_nota_copia(struct dc_doc *d, const struct dc_doc *src, int k)
{
    if (k < 0 || (uint32_t)k >= src->nnota || !src->nota[k]) return -1;
    struct dc_doc *x = (struct dc_doc *)hj_alloc((uint32_t)sizeof *x); if (!x) return -1;
    if (dc_copia(x, src->nota[k])) { hj_free(x); return -1; }
    return nota_pon_doc(d, x);
}
struct dc_pos dc_inserta_nota(struct dc_doc *d, struct dc_pos at, int k, uint16_t f)
{
    at = dc_ajusta(d, at);
    if (k < 0 || (uint32_t)k >= d->nnota) return at;
    struct dc_pos e = dc_inserta(d, at, "\357\277\275", 3, f);
    if (e.p == at.p && e.o == at.o + 3) nota_pon(d->p[at.p].t + at.o, k);
    return e;
}
int dc_nota_orden(const struct dc_doc *d, int k)
{
    int n = 0;
    for (uint32_t i = 0; i < d->np; i++) for (uint32_t q = 0; q + 3 <= d->p[i].n; q++) { int x = nota_cp(d->p[i].t + q); if (x < 0) continue; n++; if (x == k) return n; q += 2; }
    return 0;
}
uint32_t dc_notas_hay(const struct dc_doc *d)
{
    uint32_t n = 0;
    if (d->nnota) for (uint32_t i = 0; i < d->np; i++) for (uint32_t q = 0; q + 3 <= d->p[i].n; q++) { int x = nota_cp(d->p[i].t + q); if (x < 0) continue; if ((uint32_t)x < d->nnota) n++; q += 2; }
    return n;
}
void dc_notas_limpia(struct dc_doc *d)
{
    if (!d->nnota) return;
    uint32_t hay = 0;
    for (uint32_t i = 0; i < d->np; i++) for (uint32_t q = 0; q + 3 <= d->p[i].n; q++) { if (nota_cp(d->p[i].t + q) >= 0) { hay++; q += 2; } }
    struct dc_doc **x = hay ? (struct dc_doc **)hj_alloc(hay * (uint32_t)sizeof *x) : 0;
    uint8_t *usada = (uint8_t *)hj_alloc(d->nnota);
    if ((hay && !x) || !usada) { if (x) hj_free(x); if (usada) hj_free(usada); return; }
    dz(usada, d->nnota);
    uint32_t n = 0;
    for (uint32_t i = 0; i < d->np; i++) for (uint32_t q = 0; q + 3 <= d->p[i].n; q++) {
        int k = nota_cp(d->p[i].t + q); if (k < 0) continue;
        struct dc_doc *y = 0;
        if ((uint32_t)k < d->nnota && d->nota[k]) {
            if (!usada[k]) { y = d->nota[k]; usada[k] = 1; }
            else { y = (struct dc_doc *)hj_alloc((uint32_t)sizeof *y); if (y && dc_copia(y, d->nota[k])) { hj_free(y); y = 0; } }   /* la misma dos veces: otra igual */
        }
        if (y && n < hay) { x[n] = y; nota_pon(d->p[i].t + q, (int)n); n++; } else { if (y && y != d->nota[k]) { dc_libera(y); hj_free(y); } fffd(d->p[i].t + q); }
        q += 2;
    }
    for (uint32_t k = 0; k < d->nnota; k++) if (!usada[k] && d->nota[k]) { dc_libera(d->nota[k]); hj_free(d->nota[k]); }
    hj_free(usada); hj_free(d->nota);
    d->nota = x; d->nnota = n; d->capnota = hay;
}
/* ---------------------------------------------------------------- SOMA_934_COMENTARIOS */
static uint32_t com_corta(const char *t, uint32_t n, uint32_t cap)   /* n, sin pasar de cap ni partir un caracter */
{
    if (n <= cap) return n;
    n = cap; while (n && ((uint8_t)t[n] & 0xC0) == 0x80) n--;
    return n;
}
static void com_cad(char *o, uint32_t cap, const char *s)            /* copia una linea (sin controles), cortada sin partir un caracter */
{
    uint32_t n = 0; if (s) while (s[n] && n + 1 < cap) n++;
    if (s && s[n]) n = com_corta(s, n, cap - 1);
    uint32_t k = 0; for (uint32_t i = 0; i < n; i++) { uint8_t c = (uint8_t)s[i]; o[k++] = c < 32 || c == 127 ? ' ' : (char)c; }
    o[k] = 0;
}
int dc_com_texto(struct dc_doc *d, int k, const char *t, uint32_t n)
{
    if (k < 0 || (uint32_t)k >= d->ncom) return -1;
    n = com_corta(t, n, DC_COM_TXT);
    char *x = (char *)hj_alloc(n + 1); if (!x) return -1;
    for (uint32_t i = 0; i < n; i++) { char c = t[i]; x[i] = c == '\r' ? '\n' : ((uint8_t)c < 32 && c != '\n' && c != '\t') || c == 127 ? ' ' : c; }
    x[n] = 0;
    if (d->com[k].t) hj_free(d->com[k].t);
    d->com[k].t = x; d->com[k].n = n; return 0;
}
void dc_com_meta(struct dc_doc *d, int k, const char *autor, const char *fecha)
{
    if (k < 0 || (uint32_t)k >= d->ncom) return;
    com_cad(d->com[k].autor, sizeof d->com[k].autor, autor); com_cad(d->com[k].fecha, sizeof d->com[k].fecha, fecha);
}
int dc_com_nuevo(struct dc_doc *d, const char *t, uint32_t n, const char *autor, const char *fecha)
{
    if (d->ncom >= DC_COM_MAX) return -1;
    if (d->ncom == d->capcom) {
        uint32_t nc = d->capcom ? d->capcom * 2 : 8; if (nc > DC_COM_MAX) nc = DC_COM_MAX;
        struct dc_com *x = (struct dc_com *)hj_alloc(nc * (uint32_t)sizeof *x); if (!x) return -1;
        if (d->com) { dm(x, d->com, d->ncom * (uint32_t)sizeof *x); hj_free(d->com); }
        d->com = x; d->capcom = nc;
    }
    struct dc_com *c = &d->com[d->ncom]; dz(c, sizeof *c);
    com_cad(c->autor, sizeof c->autor, autor); com_cad(c->fecha, sizeof c->fecha, fecha);
    int k = (int)d->ncom++;
    if (dc_com_texto(d, k, t ? t : "", t ? n : 0)) { d->ncom--; return -1; }
    return k;
}
int dc_com_pon(struct dc_doc *d, struct dc_pos a, struct dc_pos b, int k)
{
    if (k < 0 || (uint32_t)k >= d->ncom) return 0;
    return dc_pon(d, a, b, DCC_COM, (uint32_t)k + 1);
}
static uint16_t com_de(const struct dc_doc *d, uint16_t f) { return f < DC_ATR_FIJOS ? 0 : dc_atr_de(d, f)->com; }
int dc_com_quita(struct dc_doc *d, int k)
{
    int hubo = 0; struct dc_pos a, b;
    while (dc_com_rango(d, k, &a, &b)) {                               /* tramo a tramo (puede estar partido) */
        struct dc_pos e = a; const struct dc_par *p = &d->p[a.p];
        while (1) { if (e.o < p->n && com_de(d, p->f[e.o]) == (uint16_t)(k + 1)) { e.o++; continue; } break; }
        if (!dc_pon(d, a, e, DCC_COM, 0)) break;
        hubo = 1;
    }
    return hubo;
}
int dc_com_en(const struct dc_doc *d, struct dc_pos x)
{
    x = dc_ajusta(d, x);
    const struct dc_par *p = &d->p[x.p];
    uint16_t c = x.o < p->n ? com_de(d, p->f[x.o]) : 0;
    if (!c && x.o > 0) c = com_de(d, p->f[dc_ant(p, x.o)]);
    return c && c <= d->ncom ? c : 0;
}
int dc_com_rango(const struct dc_doc *d, int k, struct dc_pos *a, struct dc_pos *b)
{
    if (k < 0 || (uint32_t)k >= d->ncom) return 0;
    uint16_t c = (uint16_t)(k + 1); int hay = 0;
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        for (uint32_t q = 0; q < p->n; q++) if (com_de(d, p->f[q]) == c) {
            if (!hay) { a->p = i; a->o = q; hay = 1; }
            b->p = i; b->o = q + 1;
        }
    }
    if (hay) { const struct dc_par *p = &d->p[b->p]; while (b->o < p->n && ((uint8_t)p->t[b->o] & 0xC0) == 0x80) b->o++; }
    return hay;
}
uint32_t dc_com_lista(const struct dc_doc *d, int *o, uint32_t cap)
{
    if (!d->ncom) return 0;
    uint8_t *visto = (uint8_t *)hj_alloc(d->ncom); if (!visto) return 0;
    dz(visto, d->ncom);
    uint32_t n = 0;
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i]; uint16_t ult = 0xFFFF;
        for (uint32_t q = 0; q < p->n; q++) {
            if (p->f[q] == ult) continue;
            ult = p->f[q]; uint16_t c = com_de(d, ult);
            if (!c || c > d->ncom || visto[c - 1]) continue;
            visto[c - 1] = 1; if (n < cap) o[n] = c - 1; n++;
        }
    }
    hj_free(visto);
    return n;
}
/* ---------------------------------------------------------------- SOMA_444_TABLAS: tablas */
static int tabla_def_ok(const struct dc_tbl *t)
{
    if (!t->ncol || t->ncol > DC_MAXCOL || (t->marcas & 3) >= DCB_N || (t->marcas & ~(3u | DCT_CAB))) return 0;
    for (uint32_t c = 0; c < t->ncol; c++) if (t->ancho[c] < DC_COL_MIN || t->ancho[c] > DC_MAXMED) return 0;
    for (uint32_t c = t->ncol; c < DC_MAXCOL; c++) if (t->ancho[c]) return 0;
    return 1;
}
int dc_tablas_ok(const struct dc_doc *d)
{
    for (uint32_t k = 0; k < d->ntb; k++) if (!tabla_def_ok(&d->tb[k])) return 0;
    uint8_t vista[DC_MAXTB / 8 + 1]; dz(vista, sizeof vista);
    for (uint32_t i = 0; i < d->np; ) {
        const struct dc_par *p = &d->p[i];
        if (p->fondo && (p->fondo < 0x01000000u || p->fondo > 0x01FFFFFFu)) return 0;
        if (!p->tabla) { if (p->fila || p->col || p->fondo) return 0; i++; continue; }
        uint32_t t = p->tabla;
        if (t > d->ntb || (vista[t / 8] & (1u << (t % 8)))) return 0;   /* cada tabla, un tramo */
        vista[t / 8] |= (uint8_t)(1u << (t % 8));
        uint32_t nc = d->tb[t - 1].ncol, f = 0, c = 0;
        if (p->fila || p->col) return 0;                               /* empieza en (0, 0) */
        uint32_t j = i;
        while (j < d->np && d->p[j].tabla == t) {
            const struct dc_par *q = &d->p[j];
            if (q->fila == f && q->col == c) { if (j > i && d->p[j - 1].fondo != q->fondo && mismo_sitio(&d->p[j - 1], q)) return 0; j++; continue; }
            uint32_t sf = c + 1 < nc ? f : f + 1, sc = c + 1 < nc ? c + 1 : 0;   /* la celda siguiente */
            if (q->fila != sf || q->col != sc) return 0;
            f = sf; c = sc;
            if (q->fondo && (q->fondo < 0x01000000u || q->fondo > 0x01FFFFFFu)) return 0;
            j++;
        }
        if (c != nc - 1) return 0;                                      /* la ultima fila, entera */
        i = j;
    }
    return 1;
}
const struct dc_tbl *dc_tabla_de(const struct dc_doc *d, uint32_t p) { return p < d->np && d->p[p].tabla && d->p[p].tabla <= d->ntb ? &d->tb[d->p[p].tabla - 1] : 0; }
void dc_tabla_rango(const struct dc_doc *d, uint32_t p, uint32_t *ini, uint32_t *fin)
{
    uint32_t a = p, b = p; uint16_t t = p < d->np ? d->p[p].tabla : 0;
    if (t) { while (a > 0 && d->p[a - 1].tabla == t) a--; while (b + 1 < d->np && d->p[b + 1].tabla == t) b++; }
    *ini = a; *fin = b;
}
void dc_celda_rango(const struct dc_doc *d, uint32_t p, uint32_t *ini, uint32_t *fin)
{
    uint32_t a = p, b = p;
    if (p < d->np && d->p[p].tabla) { while (a > 0 && mismo_sitio(&d->p[a - 1], &d->p[p])) a--; while (b + 1 < d->np && mismo_sitio(&d->p[b + 1], &d->p[p])) b++; }
    *ini = a; *fin = b;
}
uint32_t dc_tabla_filas(const struct dc_doc *d, uint32_t p) { uint32_t a, b; dc_tabla_rango(d, p, &a, &b); return d->p[b].tabla ? (uint32_t)d->p[b].fila + 1 : 0; }
uint32_t dc_celda_busca(const struct dc_doc *d, uint32_t p, uint32_t fila, uint32_t col)
{
    uint32_t a, b; dc_tabla_rango(d, p, &a, &b);
    for (uint32_t i = a; i <= b && d->p[i].tabla; i++) if (d->p[i].fila == fila && d->p[i].col == col) return i;
    return 0xFFFFFFFFu;
}
int dc_tabla_def(struct dc_doc *d, const struct dc_tbl *t0)
{
    struct dc_tbl t = *t0;
    if (!t.ncol) return 0;
    if (t.ncol > DC_MAXCOL) t.ncol = DC_MAXCOL;
    t.marcas &= (uint8_t)(3u | DCT_CAB); if ((t.marcas & 3) >= DCB_N) t.marcas &= (uint8_t)~3u;
    for (uint32_t c = 0; c < DC_MAXCOL; c++) t.ancho[c] = c >= t.ncol ? 0 : t.ancho[c] < DC_COL_MIN ? DC_COL_MIN : t.ancho[c] > DC_MAXMED ? DC_MAXMED : t.ancho[c];
    if (d->ntb >= DC_MAXTB) return 0;
    if (d->ntb == d->captb) {
        uint32_t nc = d->captb ? d->captb * 2 : 4; if (nc > DC_MAXTB) nc = DC_MAXTB;
        struct dc_tbl *x = (struct dc_tbl *)hj_alloc(nc * (uint32_t)sizeof *x); if (!x) return 0;
        if (d->tb) { dm(x, d->tb, d->ntb * (uint32_t)sizeof *x); hj_free(d->tb); }
        d->tb = x; d->captb = nc;
    }
    d->tb[d->ntb++] = t;
    return (int)d->ntb;
}
/* parrafos [a, b] fuera (siempre queda uno en el documento) */
static void quita_pars(struct dc_doc *d, uint32_t a, uint32_t b)
{
    for (uint32_t i = a; i <= b; i++) par_libera(&d->p[i]);
    dm(&d->p[a], &d->p[b + 1], (d->np - b - 1) * (uint32_t)sizeof d->p[0]);
    d->np -= b - a + 1;
    if (!d->np) (void)par_nuevo(d, 0, DCE_NORMAL, DCA_IZQ);
}
/* un parrafo de celda nuevo en i, con el aspecto de ref (o el de una tabla nueva: sin espacio detras, interlineado sencillo) */
static struct dc_par *celda_nueva(struct dc_doc *d, uint32_t i, uint16_t t, uint16_t fila, uint8_t col, const struct dc_par *ref)
{
    struct dc_par r0; if (ref) r0 = *ref;
    struct dc_par *q = par_nuevo(d, i, ref ? r0.estilo : DCE_NORMAL, ref ? r0.alin : DCA_IZQ); if (!q) return 0;
    if (ref) { q->pf = r0.pf; q->pf.marcas &= (uint8_t)~DCM_SALTO; q->fm = r0.fm; q->fondo = r0.fondo; }
    else { q->pf.pon = DCP_DESPUES | DCP_INTER; q->pf.despues = 0; q->pf.inter_modo = DCI_MULT; q->pf.inter = 100; }
    q->tabla = t; q->fila = fila; q->col = col;
    return q;
}
static int tabla_nueva(struct dc_doc *d, uint32_t en, int filas, int cols, int32_t ancho, int cola)
{
    if (filas < 1 || filas > 500 || cols < 1 || cols > DC_MAXCOL || en > d->np) return -1;
    if (en > 0 && en < d->np && d->p[en].tabla && d->p[en - 1].tabla == d->p[en].tabla) return -1;   /* dentro de otra */
    if (!doc_hueco(d, (uint32_t)(filas * cols))) return -1;
    struct dc_tbl t; dz(&t, sizeof t); t.ncol = (uint8_t)cols; t.marcas = DCB_TODOS;
    if (ancho < cols * DC_COL_MIN) ancho = cols * DC_COL_MIN;
    for (int c = 0; c < cols; c++) t.ancho[c] = (uint16_t)(ancho / cols);
    t.ancho[cols - 1] = (uint16_t)(t.ancho[cols - 1] + ancho % cols);     /* lo que sobra, en la ultima: la tabla mide justo eso */
    int id = dc_tabla_def(d, &t); if (!id) return -1;
    for (int k = 0; k < filas * cols; k++)
        if (!celda_nueva(d, en + (uint32_t)k, (uint16_t)id, (uint16_t)(k / cols), (uint8_t)(k % cols), 0)) { if (k) quita_pars(d, en, en + (uint32_t)k - 1); return -1; }
    if (cola && en + (uint32_t)(filas * cols) == d->np && !par_nuevo(d, d->np, DCE_NORMAL, DCA_IZQ)) { quita_pars(d, en, d->np - 1); return -1; }   /* detras, un parrafo para seguir */
    return (int)en;
}
int dc_tabla_nueva(struct dc_doc *d, uint32_t en, int filas, int cols, int32_t ancho) { return tabla_nueva(d, en, filas, cols, ancho, 1); }
int dc_tabla_fila(struct dc_doc *d, uint32_t p, int abajo)
{
    const struct dc_tbl *t = dc_tabla_de(d, p); if (!t) return -1;
    uint32_t a, b; dc_tabla_rango(d, p, &a, &b);
    uint32_t r = d->p[p].fila, nr = abajo ? r + 1 : r, nc = t->ncol;
    if (d->p[b].fila >= 65534u || !doc_hueco(d, nc)) return -1;
    struct dc_par ref[DC_MAXCOL];
    for (uint32_t c = 0; c < nc; c++) { uint32_t i = dc_celda_busca(d, p, r, c); ref[c] = d->p[i]; }
    uint32_t en = a; while (en <= b && d->p[en].fila < nr) en++;        /* delante de la fila nr (o al final) */
    for (uint32_t i = a; i <= b; i++) if (d->p[i].fila >= nr) d->p[i].fila++;
    uint16_t id = d->p[p].tabla;
    for (uint32_t c = 0; c < nc; c++) if (!celda_nueva(d, en + c, id, (uint16_t)nr, (uint8_t)c, &ref[c])) { if (c) quita_pars(d, en, en + c - 1); for (uint32_t i = a; i < d->np && d->p[i].tabla == id; i++) if (d->p[i].fila > nr) d->p[i].fila--; return -1; }
    return (int)en;
}
int dc_tabla_col(struct dc_doc *d, uint32_t p, int derecha)
{
    const struct dc_tbl *t0 = dc_tabla_de(d, p); if (!t0 || t0->ncol >= DC_MAXCOL) return -1;
    uint16_t id = d->p[p].tabla; uint32_t c = d->p[p].col, nc = c + (derecha ? 1u : 0u), filas = dc_tabla_filas(d, p), mi = d->p[p].fila;
    if (!doc_hueco(d, filas)) return -1;
    struct dc_tbl *t = &d->tb[id - 1];
    uint32_t w = t->ancho[c], nw = w / 2 < DC_COL_MIN ? DC_COL_MIN : w / 2;
    t->ancho[c] = (uint16_t)(w - nw < DC_COL_MIN ? DC_COL_MIN : w - nw);
    for (uint32_t k = t->ncol; k > nc; k--) t->ancho[k] = t->ancho[k - 1];
    t->ancho[nc] = (uint16_t)nw; t->ncol++;
    uint32_t a, b; dc_tabla_rango(d, p, &a, &b); (void)b;
    int res = -1;
    for (uint32_t r = filas; r-- > 0; ) {                               /* de abajo arriba: los indices de arriba no se mueven */
        uint32_t ref = dc_celda_busca(d, a, r, c), en;
        if (nc < (uint32_t)t->ncol - 1) en = dc_celda_busca(d, a, r, nc);
        else { uint32_t x, y; dc_celda_rango(d, dc_celda_busca(d, a, r, nc - 1), &x, &y); en = y + 1; }
        struct dc_par rf = d->p[ref];
        for (uint32_t i = en; i < d->np && d->p[i].tabla == id && d->p[i].fila == r; i++) d->p[i].col++;
        if (!celda_nueva(d, en, id, (uint16_t)r, (uint8_t)nc, &rf)) return -1;
        if (r == mi) res = (int)en;
        else if (r < mi && res >= 0) res++;
    }
    return res;
}
int dc_tabla_quita(struct dc_doc *d, uint32_t p)
{
    if (!dc_tabla_de(d, p)) return -1;
    uint32_t a, b; dc_tabla_rango(d, p, &a, &b); quita_pars(d, a, b);
    return 0;
}
int dc_tabla_quita_fila(struct dc_doc *d, uint32_t p)
{
    if (!dc_tabla_de(d, p)) return -1;
    if (dc_tabla_filas(d, p) <= 1) return dc_tabla_quita(d, p);
    uint16_t id = d->p[p].tabla; uint32_t r = d->p[p].fila, a, b; dc_tabla_rango(d, p, &a, &b);
    uint32_t x = a; while (d->p[x].fila < r) x++;
    uint32_t y = x; while (y + 1 <= b && d->p[y + 1].fila == r) y++;
    quita_pars(d, x, y);
    for (uint32_t i = x; i < d->np && d->p[i].tabla == id; i++) d->p[i].fila--;
    return 0;
}
int dc_tabla_quita_col(struct dc_doc *d, uint32_t p)
{
    const struct dc_tbl *t0 = dc_tabla_de(d, p); if (!t0) return -1;
    if (t0->ncol <= 1) return dc_tabla_quita(d, p);
    uint16_t id = d->p[p].tabla; uint32_t c = d->p[p].col, filas = dc_tabla_filas(d, p), a, b; dc_tabla_rango(d, p, &a, &b); (void)b;
    for (uint32_t r = filas; r-- > 0; ) {
        uint32_t x, y; dc_celda_rango(d, dc_celda_busca(d, a, r, c), &x, &y);
        for (uint32_t i = y + 1; i < d->np && d->p[i].tabla == id && d->p[i].fila == r; i++) d->p[i].col--;
        quita_pars(d, x, y);
    }
    struct dc_tbl *t = &d->tb[id - 1];
    for (uint32_t k = c; k + 1 < t->ncol; k++) t->ancho[k] = t->ancho[k + 1];
    t->ncol--; t->ancho[t->ncol] = 0;
    return 0;
}
int dc_tabla_bordes(struct dc_doc *d, uint32_t p, int modo)
{
    if (!dc_tabla_de(d, p) || modo < 0 || modo >= DCB_N) return 0;
    struct dc_tbl *t = &d->tb[d->p[p].tabla - 1]; uint8_t m = (uint8_t)((t->marcas & ~3u) | (uint32_t)modo);
    if (m == t->marcas) return 0;
    t->marcas = m; return 1;
}
int dc_tabla_cab(struct dc_doc *d, uint32_t p, int on)
{
    if (!dc_tabla_de(d, p)) return 0;
    struct dc_tbl *t = &d->tb[d->p[p].tabla - 1]; uint8_t m = (uint8_t)(on ? t->marcas | DCT_CAB : t->marcas & ~DCT_CAB);
    if (m == t->marcas) return 0;
    t->marcas = m; return 1;
}
int dc_tabla_ancho(struct dc_doc *d, uint32_t p, int col, int32_t tw)
{
    if (!dc_tabla_de(d, p)) return 0;
    struct dc_tbl *t = &d->tb[d->p[p].tabla - 1];
    if (col < 0 || col >= t->ncol) return 0;
    if (tw < DC_COL_MIN) tw = DC_COL_MIN;
    if (tw > DC_MAXMED) tw = DC_MAXMED;
    int32_t dlt = tw - t->ancho[col];
    if (col + 1 < t->ncol) {                                            /* la de al lado cede o toma: el ancho total no cambia */
        int32_t v = (int32_t)t->ancho[col + 1] - dlt;
        if (v < DC_COL_MIN) { dlt -= DC_COL_MIN - v; v = DC_COL_MIN; }
        t->ancho[col + 1] = (uint16_t)v;
    }
    if (!dlt) return 0;
    t->ancho[col] = (uint16_t)(t->ancho[col] + dlt);
    return 1;
}
int dc_celda_fondo(struct dc_doc *d, uint32_t pa, uint32_t pb, uint32_t color)
{
    if (color && (color < 0x01000000u || color > 0x01FFFFFFu)) return 0;
    int r = 0;
    for (uint32_t i = pa; i <= pb && i < d->np; i++) {
        if (!d->p[i].tabla) continue;
        uint32_t x, y; dc_celda_rango(d, i, &x, &y);
        for (uint32_t k = x; k <= y; k++) if (d->p[k].fondo != color) { d->p[k].fondo = color; r = 1; }
    }
    return r;
}
void dc_alin(struct dc_doc *d, uint32_t pa, uint32_t pb, int a) { if (a < 0 || a >= DCA_N) return; for (uint32_t i = pa; i <= pb && i < d->np; i++) d->p[i].alin = (uint8_t)a; }

/* ---------------------------------------------------------------- SOMA_439_PARRAFO: formato de parrafo */
/* lo de cada estilo, en twips: lo mismo que dicen los estilos que se escriben en DOCX y ODT (asi lo de fuera vale lo mismo) */
static const struct { int16_t izq, der, pri; uint16_t antes, despues; } EPF[DCE_N] = {
    { 0, 0, 0, 0, 120 }, { 0, 0, 0, 240, 120 }, { 0, 0, 0, 200, 100 }, { 0, 0, 0, 160, 80 }, { 720, 0, -360, 0, 40 }, { 720, 0, -360, 0, 40 }, { 567, 567, 0, 120, 120 },
    { 0, 0, 0, 0, 60 }, { 240, 0, 0, 0, 40 }, { 480, 0, 0, 0, 40 } };   /* SOMA_456_INDICE: los del indice (los de Word: toc 1, 2, 3) */
void dc_pfmt_estilo(int e, struct dc_pfmt *o)
{
    dz(o, sizeof *o); if (e < 0 || e >= DCE_N) e = 0;
    o->izq = EPF[e].izq; o->der = EPF[e].der; o->pri = EPF[e].pri; o->antes = EPF[e].antes; o->despues = EPF[e].despues; o->inter_modo = DCI_MULT; o->inter = 115;
}
void dc_pfmt_efectivo(const struct dc_par *p, struct dc_pfmt *o)
{
    dc_pfmt_estilo(p->estilo, o);
    const struct dc_pfmt *f = &p->pf;
    if (f->pon & DCP_IZQ) o->izq = f->izq;
    if (f->pon & DCP_DER) o->der = f->der;
    if (f->pon & DCP_PRI) o->pri = f->pri;
    if (f->pon & DCP_ANTES) o->antes = f->antes;
    if (f->pon & DCP_DESPUES) o->despues = f->despues;
    if (f->pon & DCP_INTER) { o->inter_modo = f->inter_modo; o->inter = f->inter; }
    o->pon = f->pon; o->marcas = f->marcas; o->ntab = f->ntab; dm(o->tab, f->tab, sizeof o->tab);
}
static int32_t entre(int32_t v, int32_t a, int32_t b) { return v < a ? a : v > b ? b : v; }
void dc_pfmt_norma(struct dc_pfmt *f)
{
    f->pon &= DCP_TODO; f->marcas &= DCM_TODO;
    f->izq = (int16_t)((f->pon & DCP_IZQ) ? entre(f->izq, -DC_MAXMED, DC_MAXMED) : 0);
    f->der = (int16_t)((f->pon & DCP_DER) ? entre(f->der, -DC_MAXMED, DC_MAXMED) : 0);
    f->pri = (int16_t)((f->pon & DCP_PRI) ? entre(f->pri, -DC_MAXMED, DC_MAXMED) : 0);
    f->antes = (uint16_t)((f->pon & DCP_ANTES) ? entre(f->antes, 0, DC_MAXMED) : 0);
    f->despues = (uint16_t)((f->pon & DCP_DESPUES) ? entre(f->despues, 0, DC_MAXMED) : 0);
    if (f->pon & DCP_INTER) {
        if (f->inter_modo >= DCI_N) f->inter_modo = DCI_MULT;
        f->inter = (uint16_t)(f->inter_modo == DCI_MULT ? entre(f->inter, 25, 1000) : entre(f->inter, 20, DC_MAXMED));
    } else { f->inter_modo = 0; f->inter = 0; }
    if (f->ntab > DC_MAXTAB) f->ntab = DC_MAXTAB;
    for (uint32_t k = 0; k < f->ntab; k++) { struct dc_tab *t = &f->tab[k]; t->pos = (int16_t)entre(t->pos, 0, DC_MAXMED); if (t->tipo >= DCT_N) t->tipo = DCT_IZQ; if (t->relleno >= DCR_N) t->relleno = DCR_NADA; }
    for (uint32_t k = 1; k < f->ntab; k++) for (uint32_t j = k; j > 0 && f->tab[j - 1].pos > f->tab[j].pos; j--) { struct dc_tab t = f->tab[j]; f->tab[j] = f->tab[j - 1]; f->tab[j - 1] = t; }
    uint32_t m = 0; for (uint32_t k = 0; k < f->ntab; k++) if (!m || f->tab[m - 1].pos != f->tab[k].pos) f->tab[m++] = f->tab[k];   /* sin repetir */
    f->ntab = (uint8_t)m;
    for (uint32_t k = m; k < DC_MAXTAB; k++) dz(&f->tab[k], sizeof f->tab[k]);
}
int dc_pfmt_igual(const struct dc_pfmt *a, const struct dc_pfmt *b)
{
    if (a->pon != b->pon || a->marcas != b->marcas || a->inter_modo != b->inter_modo || a->ntab != b->ntab || a->izq != b->izq || a->der != b->der || a->pri != b->pri
        || a->antes != b->antes || a->despues != b->despues || a->inter != b->inter) return 0;
    for (uint32_t k = 0; k < a->ntab; k++) if (a->tab[k].pos != b->tab[k].pos || a->tab[k].tipo != b->tab[k].tipo || a->tab[k].relleno != b->tab[k].relleno) return 0;
    return 1;
}
/* cambia el formato de los parrafos [pa, pb] con quehacer(); 1 si alguno cambio */
struct cambio_pf { int que; int campo; int32_t v, w; int x, y; };
static void pf_cambia(struct dc_pfmt *f, const struct cambio_pf *c)
{
    switch (c->que) {
    case 0:
        if (c->campo == DCP_IZQ) f->izq = (int16_t)entre(c->v, -DC_MAXMED, DC_MAXMED);
        else if (c->campo == DCP_DER) f->der = (int16_t)entre(c->v, -DC_MAXMED, DC_MAXMED);
        else if (c->campo == DCP_PRI) f->pri = (int16_t)entre(c->v, -DC_MAXMED, DC_MAXMED);
        else if (c->campo == DCP_ANTES) f->antes = (uint16_t)entre(c->v, 0, DC_MAXMED);
        else if (c->campo == DCP_DESPUES) f->despues = (uint16_t)entre(c->v, 0, DC_MAXMED);
        else if (c->campo == DCP_INTER) { f->inter_modo = (uint8_t)c->w; f->inter = (uint16_t)entre(c->v, 0, DC_MAXMED); }
        else return;
        f->pon |= (uint8_t)c->campo; break;
    case 1: if (c->x) f->marcas |= (uint8_t)c->v; else f->marcas &= (uint8_t)~c->v; break;
    case 2: {
        int32_t pos = entre(c->v, 0, DC_MAXMED); uint32_t k = 0;
        for (; k < f->ntab; k++) if (f->tab[k].pos == pos) break;
        if (k == f->ntab) { if (f->ntab >= DC_MAXTAB) return; f->ntab++; }
        f->tab[k].pos = (int16_t)pos; f->tab[k].tipo = (uint8_t)c->x; f->tab[k].relleno = (uint8_t)c->y; break; }
    case 3: {
        uint32_t m = 0; for (uint32_t k = 0; k < f->ntab; k++) { int32_t dd = f->tab[k].pos - c->v; if (dd < -57 || dd > 57) f->tab[m++] = f->tab[k]; }
        f->ntab = (uint8_t)m; break; }
    case 4: dz(f, sizeof *f); break;
    }
    dc_pfmt_norma(f);
}
static int pf_rango(struct dc_doc *d, uint32_t pa, uint32_t pb, const struct cambio_pf *c)
{
    int r = 0;
    if (pa > pb) { uint32_t t = pa; pa = pb; pb = t; }
    for (uint32_t i = pa; i <= pb && i < d->np; i++) { struct dc_pfmt x = d->p[i].pf; pf_cambia(&x, c); if (!dc_pfmt_igual(&x, &d->p[i].pf)) { d->p[i].pf = x; r = 1; } }
    return r;
}
int dc_pfmt_pon(struct dc_doc *d, uint32_t pa, uint32_t pb, int campo, int32_t v) { struct cambio_pf c; dz(&c, sizeof c); c.que = 0; c.campo = campo; c.v = v; if (campo == DCP_INTER) c.w = DCI_MULT; return pf_rango(d, pa, pb, &c); }
int dc_pfmt_inter(struct dc_doc *d, uint32_t pa, uint32_t pb, int modo, int32_t v) { struct cambio_pf c; dz(&c, sizeof c); c.que = 0; c.campo = DCP_INTER; c.v = v; c.w = modo >= 0 && modo < DCI_N ? modo : DCI_MULT; return pf_rango(d, pa, pb, &c); }
int dc_pfmt_marca(struct dc_doc *d, uint32_t pa, uint32_t pb, uint8_t mask, int on) { struct cambio_pf c; dz(&c, sizeof c); c.que = 1; c.v = mask & DCM_TODO; c.x = on; return pf_rango(d, pa, pb, &c); }
int dc_pfmt_tab(struct dc_doc *d, uint32_t pa, uint32_t pb, int32_t pos, int tipo, int relleno) { struct cambio_pf c; dz(&c, sizeof c); c.que = 2; c.v = pos; c.x = tipo >= 0 && tipo < DCT_N ? tipo : 0; c.y = relleno >= 0 && relleno < DCR_N ? relleno : 0; return pf_rango(d, pa, pb, &c); }
int dc_pfmt_quita_tab(struct dc_doc *d, uint32_t pa, uint32_t pb, int32_t pos) { struct cambio_pf c; dz(&c, sizeof c); c.que = 3; c.v = pos; return pf_rango(d, pa, pb, &c); }
int dc_pfmt_quita(struct dc_doc *d, uint32_t pa, uint32_t pb) { struct cambio_pf c; dz(&c, sizeof c); c.que = 4; return pf_rango(d, pa, pb, &c); }
/* ---------------------------------------------------------------- SOMA_456_INDICE */
static int memcmp_(const char *a, const char *b, uint32_t n) { for (uint32_t i = 0; i < n; i++) if (a[i] != b[i]) return 1; return 0; }
static uint32_t ancla_txt(const struct dc_par *p, char *o, uint32_t cap)   /* el texto del titulo, codificado (sin el "#") */
{
    static const char H[] = "0123456789ABCDEF"; uint32_t k = 0, crudo = 0;
    uint32_t a = 0, b = p->n; while (a < b && (p->t[a] == ' ' || p->t[a] == '\t')) a++; while (b > a && (p->t[b - 1] == ' ' || p->t[b - 1] == '\t')) b--;
    for (uint32_t q = a; q < b && crudo < 160; q++) {
        if (dc_campo(p, q) || dc_img_en(p, q)) { q += 2; continue; }
        uint8_t c = (uint8_t)p->t[q]; crudo++;
        int raro = c <= 32 || c == 127 || c == '"' || c == '<' || c == '>' || c == '\\' || c == '^' || c == '`' || c == '{' || c == '|' || c == '}' || c == '%' || c == '#';
        if (raro) { if (k + 3 >= cap) break; o[k++] = '%'; o[k++] = H[c >> 4]; o[k++] = H[c & 15]; }
        else if (c >= 0x80) {                                        /* un caracter entero (UTF-8) o nada */
            uint32_t l = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2; if (q + l > b || k + l >= cap) break;
            for (uint32_t z = 0; z < l; z++) o[k++] = p->t[q + z];
            q += l - 1;
        } else { if (k + 1 >= cap) break; o[k++] = (char)c; }
    }
    if (cap) o[k < cap ? k : cap - 1] = 0;
    return k;
}
uint32_t dc_ancla(const struct dc_doc *d, uint32_t p, char *o, uint32_t cap)
{
    if (p >= d->np || !DCE_ES_TITULO(d->p[p].estilo) || cap < 16) return 0;
    o[0] = '#'; uint32_t k = 1 + ancla_txt(&d->p[p], o + 1, cap - 8);
    if (k == 1) { o[0] = 0; return 0; }
    uint32_t igual = 0; char t[400];                                 /* los titulos de antes con el mismo texto */
    for (uint32_t q = 0; q < p; q++) {
        if (!DCE_ES_TITULO(d->p[q].estilo)) continue;
        uint32_t m = ancla_txt(&d->p[q], t, sizeof t);
        if (m + 1 == k && !memcmp_(t, o + 1, m)) igual++;
    }
    if (igual) { o[k++] = '#'; uint32_t v = igual + 1; char r[12]; int n = 0; while (v) { r[n++] = (char)('0' + v % 10); v /= 10; } while (n && k + 1 < cap) o[k++] = r[--n]; o[k] = 0; }
    return k;
}
int dc_ancla_busca(const struct dc_doc *d, const char *url)
{
    if (!url || url[0] != '#') return -1;
    char t[420];
    for (uint32_t p = 0; p < d->np; p++) {
        if (!DCE_ES_TITULO(d->p[p].estilo)) continue;
        uint32_t k = dc_ancla(d, p, t, sizeof t);
        if (k && !memcmp_(t, url, k) && !url[k]) return (int)p;
    }
    return -1;
}
void dc_ancla_nombre(const char *url, char *o)
{
    static const char H[] = "0123456789ABCDEF"; uint32_t h = 2166136261u;
    for (const char *u = url; u && *u; u++) { h ^= (uint8_t)*u; h *= 16777619u; }
    o[0] = '_'; o[1] = 'T'; o[2] = 'o'; o[3] = 'c'; for (int i = 0; i < 8; i++) o[4 + i] = H[(h >> (28 - 4 * i)) & 15]; o[12] = 0;
}
void dc_marcas_resuelve(struct dc_doc *d, const struct dc_marca *m, uint32_t n)
{
    for (uint32_t a = 0; a < d->nat; a++) {
        const char *u = dc_url(d->at[a].enl); if (u[0] != '#') continue;
        for (uint32_t k = 0; k < n; k++) {
            if (m[k].p >= d->np || !DCE_ES_TITULO(d->p[m[k].p].estilo)) continue;
            uint32_t i = 0; while (m[k].nom[i] && u[1 + i] == m[k].nom[i]) i++;
            if (m[k].nom[i] || u[1 + i]) continue;
            char an[420]; uint32_t la = dc_ancla(d, m[k].p, an, sizeof an);
            uint16_t id = la ? dc_url_id(an, la) : 0;
            if (id) d->at[a].enl = id;
            break;
        }
    }
}
int dc_indice_rango(const struct dc_doc *d, uint32_t p, uint32_t *a, uint32_t *b)
{
    if (p >= d->np || !DCE_ES_INDICE(d->p[p].estilo)) return 0;
    uint32_t i = p, j = p; while (i > 0 && DCE_ES_INDICE(d->p[i - 1].estilo)) i--; while (j + 1 < d->np && DCE_ES_INDICE(d->p[j + 1].estilo)) j++;
    if (a) *a = i;
    if (b) *b = j;
    return 1;
}
int dc_indice_pon(struct dc_doc *d, uint32_t en, int32_t tab, uint32_t *ini)
{
    if (!d->np) return -1;
    if (en > d->np) en = d->np;
    uint32_t a, b;
    if (en < d->np && dc_indice_rango(d, en, &a, &b)) { quita_pars(d, a, b); en = a; }   /* el que habia ahi: se cambia */
    if (d->np == 0 && dc_nuevo(d)) return -1;
    if (en < d->np && d->p[en].tabla) { uint32_t ta, tb2; dc_tabla_rango(d, en, &ta, &tb2); en = ta; }   /* no dentro de una tabla */
    if (tab < DC_PAG_MIN / 4) tab = DC_PAG_MIN / 4;
    if (tab > DC_MAXMED) tab = DC_MAXMED;
    uint32_t n = 0, nt = 0;
    for (uint32_t p = 0; p < d->np; p++) if (DCE_ES_TITULO(d->p[p].estilo) && d->p[p].n) nt++;
    if (!doc_hueco(d, (nt ? nt : 1) + 1)) return -1;
    uint32_t pos = en;
    /* los titulos (con su indice en el documento antes de meter nada) */
    uint32_t *tit = (uint32_t *)hj_alloc((nt ? nt : 1) * 4u); if (!tit) return -1;
    uint32_t k = 0; for (uint32_t p = 0; p < d->np; p++) if (DCE_ES_TITULO(d->p[p].estilo) && d->p[p].n) tit[k++] = p;
    for (uint32_t i = 0; i < nt; i++) {
        uint32_t tp = tit[i] >= en ? tit[i] + n : tit[i];            /* el titulo, contando las lineas ya metidas */
        char an[420]; uint32_t la = dc_ancla(d, tp, an, sizeof an);
        uint16_t id = la ? dc_url_id(an, la) : 0;
        int e = DCE_IND1 + (d->p[tp].estilo - DCE_T1);
        struct dc_par *q = par_nuevo(d, pos, e, DCA_IZQ); if (!q) { hj_free(tit); return -1; }
        tp = tit[i] >= en ? tit[i] + n + 1 : tit[i];
        const struct dc_par *t = &d->p[tp];
        struct dc_atr at; dz(&at, sizeof at); at.enl = id; uint16_t f = dc_atr_id(d, &at);
        uint32_t a0 = 0, b0 = t->n; while (a0 < b0 && (t->t[a0] == ' ' || t->t[a0] == '\t')) a0++; while (b0 > a0 && (t->t[b0 - 1] == ' ' || t->t[b0 - 1] == '\t')) b0--;
        struct dc_pos x = { pos, 0 };
        for (uint32_t o = a0; o < b0; ) {                               /* el texto del titulo, sin campos ni imagenes ni tabuladores */
            if (dc_campo(t, o) || dc_img_en(t, o)) { o += 3; continue; }
            uint32_t e2 = o; while (e2 < b0 && !dc_campo(t, e2) && !dc_img_en(t, e2) && t->t[e2] != '\t') e2++;
            if (e2 > o) {
                char buf[256]; uint32_t m = e2 - o > 255 ? 255 : e2 - o; while (m > 0 && m < e2 - o && cont((uint8_t)t->t[o + m])) m--;
                dm(buf, t->t + o, m); x = dc_inserta(d, x, buf, m, f); o += m;
                t = &d->p[tp];                                       /* (dc_inserta puede mover los parrafos) */
                if (m == 0) o = e2;
            }
            if (o < b0 && t->t[o] == '\t') { x = dc_inserta(d, x, " ", 1, f); o++; }
        }
        x = dc_inserta(d, x, "\t0", 2, f);
        struct dc_par *qq = &d->p[pos]; dz(&qq->pf, sizeof qq->pf); qq->pf.pon = DCP_IZQ; qq->pf.izq = EPF[e].izq; qq->pf.ntab = 1;   /* la sangria, puesta: en ODT los tabuladores cuentan desde ella */
        qq->pf.tab[0].pos = (int16_t)tab; qq->pf.tab[0].tipo = DCT_DER; qq->pf.tab[0].relleno = DCR_PUNTOS;
        qq->tabla = 0; qq->fila = 0; qq->col = 0; qq->fondo = 0;
        pos++; n++;
    }
    hj_free(tit);
    if (!n) {                                                         /* sin titulos: una linea que lo dice */
        struct dc_par *q = par_nuevo(d, pos, DCE_IND1, DCA_IZQ); if (!q) return -1;
        static const char M[] = "(No hay t\303\255tulos: pon el estilo T\303\255tulo 1, 2 o 3 a los t\303\255tulos y actualiza el \303\255ndice.)";
        struct dc_pos x = { pos, 0 }; dc_inserta(d, x, M, (uint32_t)sizeof M - 1, DCF_I);
    }
    if (ini) *ini = en;
    return (int)n;
}
int dc_indice_paginas(struct dc_doc *d, uint32_t ini, const uint32_t *pag)
{
    uint32_t a, b; if (!dc_indice_rango(d, ini, &a, &b)) return 0;
    uint32_t t = 0, cambios = 0;
    for (uint32_t i = a; i <= b; i++) {
        struct dc_par *q = &d->p[i];
        uint32_t tab = q->n; while (tab > 0 && q->t[tab - 1] != '\t') tab--;
        if (!tab) continue;
        while (t < d->np && !(DCE_ES_TITULO(d->p[t].estilo) && d->p[t].n)) t++;   /* su titulo: el siguiente en orden */
        if (t >= d->np) break;
        char num[12]; uint32_t v = pag[t], nn = 0; char r[12]; int k = 0; do { r[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 10); while (k) num[nn++] = r[--k];
        uint16_t f = tab < q->n ? q->f[tab] : q->f[tab - 1];
        struct dc_pos x0 = { i, tab }, x1 = { i, q->n };
        uint32_t ny = q->n - tab; int igual_ = ny == nn; for (uint32_t z = 0; igual_ && z < nn; z++) if (q->t[tab + z] != num[z]) igual_ = 0;
        if (!igual_) { dc_borra(d, x0, x1); dc_inserta(d, x0, num, nn, f); cambios++; }
        t++;
    }
    return (int)cambios;
}
/* SOMA_444_TABLAS: el texto y el formato de s, detras de at.o en el parrafo at.p (los atributos traducidos a los de d) */
static int pega_par_(struct dc_doc *d, struct dc_pos at, const struct dc_doc *src, const struct dc_par *s);
static int pega_par(struct dc_doc *d, struct dc_pos at, const struct dc_doc *src, const struct dc_par *s)
{
    if (s != &d->p[at.p]) return pega_par_(d, at, src, s);
    struct dc_par c = *s;                                             /* SOMA_459_NOTAS: el parrafo en si mismo: de una copia */
    c.t = (char *)hj_alloc(s->n + 1); c.f = (uint16_t *)hj_alloc(s->n * 2u + 2u);
    if (!c.t || !c.f) { if (c.t) hj_free(c.t); if (c.f) hj_free(c.f); return -1; }
    dm(c.t, s->t, s->n); dmf(c.f, s->f, s->n);
    int r = pega_par_(d, at, src, &c);
    hj_free(c.t); hj_free(c.f);
    return r;
}
static int pega_par_(struct dc_doc *d, struct dc_pos at, const struct dc_doc *src, const struct dc_par *s)
{
    struct dc_par *p = &d->p[at.p];
    if (!par_hueco(p, s->n)) return -1;
    dm(p->t + at.o + s->n, p->t + at.o, p->n - at.o); dmf(p->f + at.o + s->n, p->f + at.o, p->n - at.o);
    dm(p->t + at.o, s->t, s->n);
    p->n += s->n; p->t[p->n] = 0;
    for (uint32_t q = 0; q + 3 <= s->n; q++) {                          /* SOMA_445_IMAGENES: sus imagenes, en d */
        int k = img_cp(s->t + q); if (k < 0) continue;
        int r = d == src ? -1 : dc_img_copia(d, src, k);
        if (d == src && (uint32_t)k < d->nimg) r = k;
        if (r < 0) { p->t[at.o + q] = (char)0xEF; p->t[at.o + q + 1] = (char)0xBF; p->t[at.o + q + 2] = (char)0xBD; } else img_pon(p->t + at.o + q, r);
        q += 2;
    }
    for (uint32_t q = 0; q + 3 <= s->n; q++) {                          /* SOMA_459_NOTAS: sus notas, copiadas (cada nota, una vez) */
        int k = nota_cp(s->t + q); if (k < 0) continue;
        int r = (uint32_t)k < src->nnota ? dc_nota_copia(d, src, k) : -1;
        if (r < 0) fffd(p->t + at.o + q); else nota_pon(p->t + at.o + q, r);
        q += 2;
    }
    uint16_t de = 0, a_ = 0; int hay = 0; uint32_t nat0 = d->nat;
    for (uint32_t q = 0; q < s->n; q++) {
        uint16_t f = s->f[q];
        if (f < DC_ATR_FIJOS && !(d->rastreo && d->rastreo <= d->nrev)) { p->f[at.o + q] = f; continue; }
        if (d->nat < nat0) hay = 0;
        if (!hay || de != f) { de = f; struct dc_atr t_ = *dc_atr_de(src, f); t_.com = 0; t_.ins = d->rastreo <= d->nrev ? d->rastreo : 0; t_.del = 0; a_ = dc_atr_id(d, &t_); hay = 1; if (d->nat < nat0) hay = 0; nat0 = d->nat; }   /* SOMA_934: sin sus comentarios */
        p->f[at.o + q] = a_;
    }
    return 0;
}
int dc_inserta_doc(struct dc_doc *d, struct dc_pos at, const struct dc_doc *src, struct dc_pos *fin)
{
    at = dc_ajusta(d, at);
    int con_tablas = 0; for (uint32_t i = 0; i < src->np; i++) if (src->p[i].tabla) con_tablas = 1;
    if (con_tablas && !d->p[at.p].tabla) {                           /* SOMA_444_TABLAS: sus tablas, enteras, entre dos parrafos */
        if (!doc_hueco(d, src->np + 1)) return -1;
        uint32_t en = at.p;
        if (at.o > 0) { struct dc_pos r = parte(d, at, d->p[at.p].estilo); if (r.p == at.p) return -1; en = r.p; }
        uint16_t mapa[DC_MAXTB + 1]; for (uint32_t k = 0; k <= src->ntb && k <= DC_MAXTB; k++) mapa[k] = 0;
        for (uint32_t i = 0; i < src->np; i++) {
            const struct dc_par *s = &src->p[i];
            struct dc_par *q = par_nuevo(d, en + i, s->estilo, s->alin); if (!q) return -1;
            q->pf = s->pf; if (s->fm < DC_ATR_FIJOS) q->fm = s->fm; else { struct dc_atr t_ = *dc_atr_de(src, s->fm); t_.com = 0; t_.ins = t_.del = 0; q->fm = dc_atr_id(d, &t_); }
            q->mins = d->rastreo <= d->nrev ? d->rastreo : 0;           /* SOMA_1060_CAMBIOS */   /* SOMA_934 */
            if (s->tabla && s->tabla <= src->ntb) {
                if (!mapa[s->tabla]) mapa[s->tabla] = (uint16_t)dc_tabla_def(d, &src->tb[s->tabla - 1]);
                q = &d->p[en + i];
                if (mapa[s->tabla]) { q->tabla = mapa[s->tabla]; q->fila = s->fila; q->col = s->col; q->fondo = s->fondo; }
            }
            struct dc_pos x = { en + i, 0 }; if (pega_par(d, x, src, s)) return -1;
        }
        if (fin) { fin->p = en + src->np - 1; fin->o = d->p[fin->p].n; }
        return 0;
    }
    for (uint32_t i = 0; i < src->np; i++) {
        const struct dc_par *s = &src->p[i];
        if (i) at = parte(d, at, s->estilo);
        if (i || d->p[at.p].n == 0) { d->p[at.p].estilo = s->estilo; d->p[at.p].alin = s->alin; d->p[at.p].pf = s->pf; }
        if (pega_par(d, at, src, s)) return -1;                       /* SOMA_431_FORMATO: los atributos, traducidos */
        at.o += s->n;
    }
    if (fin) *fin = at;
    return 0;
}
static char dc_sep_tras(const struct dc_doc *d, uint32_t i)       /* lo que va entre el parrafo i y el siguiente, en texto */
{
    if (i + 1 >= d->np) return '\n';
    const struct dc_par *a = &d->p[i], *b = &d->p[i + 1];
    if (a->tabla && a->tabla == b->tabla && a->fila == b->fila) return a->col == b->col ? ' ' : '\t';
    return '\n';
}
uint32_t dc_texto(const struct dc_doc *d, struct dc_pos a, struct dc_pos b, char *o, uint32_t cap)
{
    a = dc_ajusta(d, a); b = dc_ajusta(d, b);
    if (dc_pos_cmp(a, b) > 0) { struct dc_pos t = a; a = b; b = t; }
    uint32_t k = 0;
    for (uint32_t i = a.p; i <= b.p && i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        uint32_t o0 = i == a.p ? a.o : 0, o1 = i == b.p ? b.o : p->n;
        for (uint32_t q = o0; q < o1 && k + 1 < cap; q++) { if (dc_borrado(d, p, q)) continue; if (q + 3 <= p->n && (img_cp(p->t + q) >= 0 || nota_cp(p->t + q) >= 0)) { q += 2; continue; } o[k++] = p->t[q]; }   /* SOMA_445_IMAGENES, SOMA_459_NOTAS: sin ellas */
        if (i < b.p && k + 1 < cap && !p->mdel) o[k++] = dc_sep_tras(d, i);         /* SOMA_444_TABLAS: entre celdas, tabulador */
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
            if (coincide(p, o, q, qn, &f) && !rev_toca(d, p, o, f)) { a->p = b->p = i; a->o = o; b->o = f; return 1; }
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
            if (coincide(&d->p[i], o, q, qn, &f) && !rev_toca(d, &d->p[i], o, f)) {   /* SOMA_1060: lo borrado no se busca */
                uint16_t fm = d->p[i].f[o];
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
            if (dc_borrado(d, &d->p[i], o)) continue;                  /* SOMA_1060_CAMBIOS */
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
/* SOMA_431_FORMATO: "SOMA-DOC 2": la tabla de atributos ("A marcas fuente tamano color fondo") y cada parrafo con su texto y,
 * en la linea siguiente, sus tramos de formato ("atributo largo ..."). Se lee tambien el 1 (un byte de formato por byte). */
static uint32_t tramos(const struct dc_par *p) { uint32_t r = 0; for (uint32_t q = 0; q < p->n; q++) if (!q || p->f[q] != p->f[q - 1]) r++; return r; }
uint32_t dc_serializa_tam(const struct dc_doc *d)
{
    uint32_t n = 32 + d->nat * 64; for (uint32_t i = 0; i < d->np; i++) n += 40 + 2 * d->p[i].n + 14 * tramos(&d->p[i]) + 80 + 24 * d->p[i].pf.ntab;
    n += 80; for (int z = 0; z < DCZ_N; z++) if (d->zona[z]) n += 32 + dc_serializa_tam(d->zona[z]);   /* SOMA_440_PAGINA */
    n += d->ntb * (16 + 6 * DC_MAXCOL) + 48 * d->np;                 /* SOMA_444_TABLAS */
    for (uint32_t k = 0; k < d->nimg; k++) n += 64 + (d->img[k].dat->n + 2) / 3 * 4;   /* SOMA_445_IMAGENES */
    for (uint32_t a = 0; a < d->nat; a++) if (d->at[a].enl) n += 16 + (uint32_t)ds(dc_url(d->at[a].enl));   /* SOMA_455_VINCULOS */
    for (uint32_t k = 0; k < d->nnota; k++) if (d->nota[k]) n += 32 + dc_serializa_tam(d->nota[k]);   /* SOMA_459_NOTAS */
    for (uint32_t k = 0; k < d->ncom; k++) n += 48 + d->com[k].n + DC_COM_AUTOR + 24;   /* SOMA_934_COMENTARIOS */
    n += d->nat * 8;
    n += 16 + d->nrev * (24 + DC_COM_AUTOR + 24) + d->nat * 12 + d->np * 16;   /* SOMA_1060_CAMBIOS */
    return n;
}
/* SOMA_440_PAGINA: "SOMA-DOC 4" = el 3 con, detras de la cabecera, la pagina ("G ancho alto sup inf izq der cab pie inicio marcas")
 * si no es la de siempre y cada encabezado o pie con texto ("Z zona largo", y ese documento entero, que no lleva ni G ni Z). Sin
 * nada de eso se sigue escribiendo el 3. */
static int pag_es_defecto(const struct dc_doc *d) { struct dc_pag a, b; dc_pag_de(d, &a); dc_pag_defecto(&b); return dc_pag_igual(&a, &b); }
static int hay_zonas(const struct dc_doc *d) { for (int z = 0; z < DCZ_N; z++) if (!dc_zona_vacia(d->zona[z])) return 1; return 0; }
static void sputs(char *o, uint32_t cap, uint32_t *k, int32_t v) { if (v < 0) { sput(o, cap, k, "-", 1); sputn(o, cap, k, (uint32_t)(-v)); } else sputn(o, cap, k, (uint32_t)v); }
/* SOMA_444_TABLAS: "SOMA-DOC 5" = el 4 con, detras de las zonas, cada tabla ("T ncol marcas ancho...", numeradas por orden de
 * aparicion) y, detras de cada parrafo de una celda (y de su Q), "C tabla fila col fondo". */
/* SOMA_445_IMAGENES: "SOMA-DOC 6" = el 5 con, detras de las tablas, cada imagen ("I ancho alto bytes" y sus bytes en base64 en la
 * linea siguiente), en el orden de d->img: el caracter U+E100 + k del texto es la k */
static void sput64(char *o, uint32_t cap, uint32_t *k, const uint8_t *b, uint32_t n)
{
    static const char B[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (uint32_t i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)b[i] << 16 | (i + 1 < n ? (uint32_t)b[i + 1] << 8 : 0) | (i + 2 < n ? b[i + 2] : 0);
        char c[4] = { B[v >> 18 & 63], B[v >> 12 & 63], i + 1 < n ? B[v >> 6 & 63] : '=', i + 2 < n ? B[v & 63] : '=' };
        if (o && *k + 4 < cap) { o[*k] = c[0]; o[*k + 1] = c[1]; o[*k + 2] = c[2]; o[*k + 3] = c[3]; } *k += 4;
    }
}
/* SOMA_455_VINCULOS: "SOMA-DOC 7" = el 6 con, delante de los atributos, las direcciones de sus vinculos ("U direccion", numeradas
 * desde 1 en ese orden) y un campo mas en cada "A": el numero de la suya (0 = sin vinculo) */
static int hay_enl(const struct dc_doc *d)                          /* lo usa algun caracter (la tabla de atributos solo crece) */
{
    int alguno = 0; for (uint32_t a = 0; a < d->nat; a++) if (d->at[a].enl) alguno = 1;
    if (alguno) for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        if (p->fm >= DC_ATR_FIJOS && dc_atr_de(d, p->fm)->enl) return 1;
        for (uint32_t q = 0; q < p->n; q++) if (p->f[q] >= DC_ATR_FIJOS && (q == 0 || p->f[q] != p->f[q - 1]) && dc_atr_de(d, p->f[q])->enl) return 1;
    }
    for (int z = 0; z < DCZ_N; z++) if (d->zona[z] && hay_enl(d->zona[z])) return 1;
    return 0;
}
/* SOMA_459_NOTAS: "SOMA-DOC 8" = el 7 con, detras de las imagenes, cada nota ("N largo" y ese documento entero, que no lleva ni G,
 * ni Z, ni tablas, ni notas), en el orden de d->nota: el caracter U+F000 + k del texto es la k */
static int hay_imgs(const struct dc_doc *d) { if (d->nimg) return 1; for (int z = 0; z < DCZ_N; z++) if (d->zona[z] && d->zona[z]->nimg) return 1; return 0; }
static void ser(const struct dc_doc *d, char *o, uint32_t cap, uint32_t *kk)
{
    uint32_t k = *kk;
    int v5 = 0; for (uint32_t i = 0; i < d->np; i++) if (d->p[i].tabla) v5 = 1;
    int v4 = !pag_es_defecto(d) || hay_zonas(d);                    /* SOMA_440_PAGINA */
    /* SOMA_934_COMENTARIOS: "SOMA-DOC 9" = el 8 con, detras de las notas, cada comentario que esta en el texto ("M hecho la lf lt" y en
     * la linea siguiente el autor, la fecha y el texto seguidos, de esos largos), numerados desde 1 por donde empiezan, y un campo
     * mas en cada "A": el numero del suyo (0 = sin comentario) */
    int lc[1]; uint32_t ncm = dc_com_lista(d, lc, 0);
    /* SOMA_1060_CAMBIOS: "SOMA-DOC A" (el 10) = el 9 con, detras de los comentarios, "W marcar" y cada revision ("R la lf" y en la linea siguiente su
     * autor y su fecha seguidos), dos campos mas en cada "A" (insertado y borrado: revision + 1) y, detras de cada parrafo cuyo fin esta marcado,
     * "K insertado borrado" */
    int vA = d->marcar || dc_cam_hay(d);
    int v9 = vA || ncm > 0, v8 = v9 || d->nnota > 0, v7 = v8 || hay_enl(d);   /* SOMA_459_NOTAS: el 8 lleva todo lo del 7 */
    sput(o, cap, &k, vA ? "SOMA-DOC A\n" : v9 ? "SOMA-DOC 9\n" : v8 ? "SOMA-DOC 8\n" : v7 ? "SOMA-DOC 7\n" : hay_imgs(d) ? "SOMA-DOC 6\n" : v5 ? "SOMA-DOC 5\n" : v4 ? "SOMA-DOC 4\n" : "SOMA-DOC 3\n", 11);    /* SOMA_439_PARRAFO: el 2 con el formato de parrafo ("Q ...") */
    if (!pag_es_defecto(d)) {
        struct dc_pag g; dc_pag_de(d, &g);
        uint32_t v[10] = { g.ancho, g.alto, g.sup, g.inf, g.izq, g.der, g.cab, g.pie, g.inicio, g.marcas };
        sput(o, cap, &k, "G", 1); for (int z = 0; z < 10; z++) { sput(o, cap, &k, " ", 1); sputn(o, cap, &k, v[z]); } sput(o, cap, &k, "\n", 1);
    }
    for (int z = 0; z < DCZ_N; z++) {
        if (dc_zona_vacia(d->zona[z])) continue;
        uint32_t largo = 0; ser(d->zona[z], 0, 0, &largo);             /* lo que mide, sin escribir */
        sput(o, cap, &k, "Z ", 2); sputn(o, cap, &k, (uint32_t)z); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, largo); sput(o, cap, &k, "\n", 1);
        ser(d->zona[z], o, cap, &k); sput(o, cap, &k, "\n", 1);
    }
    uint16_t nuevo = 0, ult = 0;                                     /* SOMA_444_TABLAS: las tablas, en el orden en que salen */
    for (uint32_t i = 0; i < d->np; i++) {
        uint16_t t = d->p[i].tabla; if (!t || t == ult || t > d->ntb) continue;
        ult = t; nuevo++;
        const struct dc_tbl *x = &d->tb[t - 1];
        sput(o, cap, &k, "T ", 2); sputn(o, cap, &k, x->ncol); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, x->marcas);
        for (uint32_t c = 0; c < x->ncol; c++) { sput(o, cap, &k, " ", 1); sputn(o, cap, &k, x->ancho[c]); }
        sput(o, cap, &k, "\n", 1);
    }
    for (uint32_t m = 0; m < d->nimg; m++) {                          /* SOMA_445_IMAGENES */
        const struct dc_img *x = &d->img[m];
        sput(o, cap, &k, "I ", 2); sputn(o, cap, &k, (uint32_t)x->ancho); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, (uint32_t)x->alto);
        sput(o, cap, &k, " ", 1); sputn(o, cap, &k, x->dat->n); sput(o, cap, &k, "\n", 1);
        sput64(o, cap, &k, x->dat->b, x->dat->n); sput(o, cap, &k, "\n", 1);
    }
    for (uint32_t m = 0; m < d->nnota; m++) {                         /* SOMA_459_NOTAS */
        const struct dc_doc *x = d->nota[m]; struct dc_doc vacia; int vac = !x;
        if (vac) { if (dc_nuevo(&vacia)) continue; x = &vacia; }
        uint32_t largo = 0; ser(x, 0, 0, &largo);
        sput(o, cap, &k, "N ", 2); sputn(o, cap, &k, largo); sput(o, cap, &k, "\n", 1);
        ser(x, o, cap, &k); sput(o, cap, &k, "\n", 1);
        if (vac) dc_libera(&vacia);
    }
    uint16_t *cloc = 0;                                              /* SOMA_934_COMENTARIOS: su numero -> el del archivo */
    if (ncm) {
        int *lista = (int *)hj_alloc(ncm * (uint32_t)sizeof(int)); cloc = (uint16_t *)hj_alloc((d->ncom + 1) * 2u);
        if (lista && cloc) {
            dc_com_lista(d, lista, ncm);
            for (uint32_t z = 0; z <= d->ncom; z++) cloc[z] = 0;
            for (uint32_t z = 0; z < ncm; z++) {
                const struct dc_com *c = &d->com[lista[z]]; uint32_t la = (uint32_t)ds(c->autor), lf = (uint32_t)ds(c->fecha);
                cloc[lista[z] + 1] = (uint16_t)(z + 1);
                sput(o, cap, &k, "M ", 2); sputn(o, cap, &k, c->hecho ? 1u : 0u); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, la); sput(o, cap, &k, " ", 1);
                sputn(o, cap, &k, lf); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, c->n); sput(o, cap, &k, "\n", 1);
                sput(o, cap, &k, c->autor, la); sput(o, cap, &k, c->fecha, lf); sput(o, cap, &k, c->t, c->n); sput(o, cap, &k, "\n", 1);
            }
        } else { if (cloc) hj_free(cloc); cloc = 0; }
        if (lista) hj_free(lista);
    }
    if (vA) {                                                        /* SOMA_1060_CAMBIOS */
        sput(o, cap, &k, "W ", 2); sputn(o, cap, &k, d->marcar ? 1u : 0u); sput(o, cap, &k, "\n", 1);
        for (uint32_t z = 0; z < d->nrev; z++) {
            uint32_t la = (uint32_t)ds(d->rev[z].autor), lf = (uint32_t)ds(d->rev[z].fecha);
            sput(o, cap, &k, "R ", 2); sputn(o, cap, &k, la); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, lf); sput(o, cap, &k, "\n", 1);
            sput(o, cap, &k, d->rev[z].autor, la); sput(o, cap, &k, d->rev[z].fecha, lf); sput(o, cap, &k, "\n", 1);
        }
    }
    nuevo = 0; ult = 0;
    uint16_t *loc = 0;                                               /* SOMA_455_VINCULOS: direccion -> su numero en el archivo */
    if (v7) {
        loc = (uint16_t *)hj_alloc((DC_URL_N + 1) * 2u);
        if (loc) {
            for (uint32_t z = 0; z <= DC_URL_N; z++) loc[z] = 0;
            uint16_t nl = 0;
            for (uint32_t a = 0; a < d->nat; a++) {
                uint16_t e = d->at[a].enl; if (!e || e > DC_URL_N || loc[e]) continue;
                loc[e] = ++nl; const char *u = dc_url(e);
                sput(o, cap, &k, "U ", 2); sput(o, cap, &k, u, ds(u)); sput(o, cap, &k, "\n", 1);
            }
        }
    }
    for (uint32_t a = 0; a < d->nat; a++) {
        const struct dc_atr *x = &d->at[a];
        sput(o, cap, &k, "A ", 2); sputn(o, cap, &k, x->fl); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, x->fuente); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, x->tam);
        sput(o, cap, &k, " ", 1); sputn(o, cap, &k, x->color); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, x->fondo);
        if (v7) { sput(o, cap, &k, " ", 1); sputn(o, cap, &k, loc && x->enl && x->enl <= DC_URL_N ? loc[x->enl] : 0); }
        if (v9) { sput(o, cap, &k, " ", 1); sputn(o, cap, &k, cloc && x->com && x->com <= d->ncom ? cloc[x->com] : 0); }   /* SOMA_934 */
        if (vA) { sput(o, cap, &k, " ", 1); sputn(o, cap, &k, x->ins <= d->nrev ? x->ins : 0); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, x->del <= d->nrev ? x->del : 0); }   /* SOMA_1060 */
        sput(o, cap, &k, "\n", 1);
    }
    if (loc) hj_free(loc);
    if (cloc) hj_free(cloc);
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        sput(o, cap, &k, "P ", 2); sputn(o, cap, &k, p->estilo); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, p->alin); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, p->n); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, p->fm); sput(o, cap, &k, "\n", 1);
        sput(o, cap, &k, p->t, p->n);
        sput(o, cap, &k, "\n", 1);
        for (uint32_t q = 0; q < p->n; ) {
            uint32_t e = q; while (e < p->n && p->f[e] == p->f[q]) e++;
            if (q) sput(o, cap, &k, " ", 1);
            sputn(o, cap, &k, p->f[q]); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, e - q);
            q = e;
        }
        sput(o, cap, &k, "\n", 1);
        const struct dc_pfmt *f = &p->pf;
        if (f->pon || f->marcas || f->ntab) {                          /* "Q pon marcas modo izq der pri antes despues inter ntab (pos tipo relleno)*" */
            int32_t v[10] = { f->pon, f->marcas, f->inter_modo, f->izq, f->der, f->pri, f->antes, f->despues, f->inter, f->ntab };
            sput(o, cap, &k, "Q", 1);
            for (int z = 0; z < 10; z++) { sput(o, cap, &k, " ", 1); sputs(o, cap, &k, v[z]); }
            for (uint32_t z = 0; z < f->ntab; z++) { sput(o, cap, &k, " ", 1); sputn(o, cap, &k, (uint32_t)f->tab[z].pos); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, f->tab[z].tipo); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, f->tab[z].relleno); }
            sput(o, cap, &k, "\n", 1);
        }
        if (p->tabla && p->tabla <= d->ntb) {                          /* SOMA_444_TABLAS */
            if (p->tabla != ult) { ult = p->tabla; nuevo++; }
            sput(o, cap, &k, "C ", 2); sputn(o, cap, &k, nuevo); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, p->fila); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, p->col);
            sput(o, cap, &k, " ", 1); sputn(o, cap, &k, p->fondo); sput(o, cap, &k, "\n", 1);
        }
        if (vA && (p->mins || p->mdel)) { sput(o, cap, &k, "K ", 2); sputn(o, cap, &k, p->mins); sput(o, cap, &k, " ", 1); sputn(o, cap, &k, p->mdel); sput(o, cap, &k, "\n", 1); }   /* SOMA_1060 */
    }
    *kk = k;
}
uint32_t dc_serializa(const struct dc_doc *d, char *o, uint32_t cap)
{
    uint32_t k = 0; ser(d, o, cap, &k);
    if (k + 1 > cap) return 0;
    o[k] = 0;
    return k;
}
static int lnum(const char *s, uint32_t n, uint32_t *i, uint32_t *v)
{
    uint32_t x = 0, k = 0; while (*i < n && s[*i] >= '0' && s[*i] <= '9' && k < 9) { x = x * 10 + (uint32_t)(s[*i] - '0'); (*i)++; k++; }
    *v = x; return k > 0;
}
static int lnums(const char *s, uint32_t n, uint32_t *i, int32_t *v)   /* con signo */
{
    int neg = *i < n && s[*i] == '-'; if (neg) (*i)++;
    uint32_t u; if (!lnum(s, n, i, &u) || u > 1000000u) return 0;
    *v = neg ? -(int32_t)u : (int32_t)u; return 1;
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
/* SOMA_445_IMAGENES: base64 (l multiplo de 4, el relleno solo al final) -> o; los bytes o -1 */
static int64_t b64_dec(const char *s, uint32_t l, uint8_t *o)
{
    if (l % 4) return -1;
    uint32_t k = 0;
    for (uint32_t q = 0; q < l; q += 4) {
        uint32_t v = 0; int pad = 0;
        for (int z = 0; z < 4; z++) {
            char c = s[q + z];
            int x = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : c == '=' && z >= 2 ? (pad++, 0) : -1;
            if (x < 0 || (pad && c != '=')) return -1;
            v = v << 6 | (uint32_t)x;
        }
        if (pad && q + 4 < l) return -1;
        o[k++] = (uint8_t)(v >> 16); if (pad < 2) o[k++] = (uint8_t)(v >> 8); if (pad < 1) o[k++] = (uint8_t)v;
    }
    return k;
}
static int carga(struct dc_doc *d, const char *s, uint32_t n, int zona)
{
    dz(d, sizeof *d);
    if (n < 11) return -1;
    const char *H = "SOMA-DOC 1\n"; for (int i = 0; i < 9; i++) if (s[i] != H[i]) return -1;
    int vA = s[9] == 'A';                                             /* SOMA_1060_CAMBIOS: el 10 */
    if (s[10] != '\n' || ((s[9] < '1' || s[9] > '9') && !vA)) return -1;
    int v2 = s[9] >= '2', v3 = s[9] >= '3', v4 = s[9] >= '4', v5 = s[9] >= '5', v6 = s[9] >= '6', v7 = s[9] >= '7', v8 = s[9] >= '8', v9 = s[9] >= '9';   /* SOMA_934_COMENTARIOS: el 9 */   /* SOMA_439_PARRAFO: el 3; SOMA_440_PAGINA: el 4; SOMA_444_TABLAS: el 5; SOMA_445_IMAGENES: el 6; SOMA_455_VINCULOS: el 7; SOMA_459_NOTAS: el 8 */
    if (v8 && zona) return -2;                                        /* ni un encabezado ni una nota llevan notas */
    uint32_t i = 11;
    if (v4 && !zona && i + 1 < n && s[i] == 'G' && s[i + 1] == ' ') {   /* SOMA_440_PAGINA: la pagina, ya en rango */
        uint32_t v[10]; i++;
        for (int z = 0; z < 10; z++) if (i >= n || s[i++] != ' ' || !lnum(s, n, &i, &v[z]) || v[z] > 65535u) { dc_libera(d); return -2; }
        if (i >= n || s[i++] != '\n') { dc_libera(d); return -2; }
        struct dc_pag g; dz(&g, sizeof g);
        g.ancho = (uint16_t)v[0]; g.alto = (uint16_t)v[1]; g.sup = (uint16_t)v[2]; g.inf = (uint16_t)v[3]; g.izq = (uint16_t)v[4]; g.der = (uint16_t)v[5];
        g.cab = (uint16_t)v[6]; g.pie = (uint16_t)v[7]; g.inicio = (uint16_t)v[8]; g.marcas = (uint8_t)(v[9] > 255 ? 255 : v[9]);
        struct dc_pag h = g; dc_pag_norma(&h);
        if (!g.ancho || !dc_pag_igual(&g, &h)) { dc_libera(d); return -2; }
        d->pag = g;
    }
    while (v4 && !zona && i + 1 < n && s[i] == 'Z' && s[i + 1] == ' ') {   /* los encabezados y pies, cada uno una vez */
        uint32_t z, largo; i += 2;
        if (!lnum(s, n, &i, &z) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &largo) || i >= n || s[i++] != '\n') { dc_libera(d); return -2; }
        if (z >= DCZ_N || d->zona[z] || largo > n - i || i + largo >= n || s[i + largo] != '\n') { dc_libera(d); return -2; }
        struct dc_doc *x = (struct dc_doc *)hj_alloc((uint32_t)sizeof *x);
        if (!x) { dc_libera(d); return -4; }
        int r = carga(x, s + i, largo, 1);   /* (zona 1: sin G, Z ni notas) */
        if (r) { hj_free(x); dc_libera(d); return r; }
        d->zona[z] = x; i += largo + 1;
    }
    while (v5 && i + 1 < n && s[i] == 'T' && s[i + 1] == ' ') {       /* SOMA_444_TABLAS: las tablas, ya en rango */
        uint32_t nc, m; i += 1; struct dc_tbl t; dz(&t, sizeof t);
        if (i >= n || s[i++] != ' ' || !lnum(s, n, &i, &nc) || nc < 1 || nc > DC_MAXCOL || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &m) || m > 255) { dc_libera(d); return -2; }
        t.ncol = (uint8_t)nc; t.marcas = (uint8_t)m;
        for (uint32_t c = 0; c < nc; c++) { uint32_t w; if (i >= n || s[i++] != ' ' || !lnum(s, n, &i, &w) || w > 65535u) { dc_libera(d); return -2; } t.ancho[c] = (uint16_t)w; }
        if (i >= n || s[i++] != '\n' || !tabla_def_ok(&t)) { dc_libera(d); return -2; }
        if (!dc_tabla_def(d, &t)) { dc_libera(d); return -4; }
    }
    while (v6 && i + 1 < n && s[i] == 'I' && s[i + 1] == ' ') {       /* SOMA_445_IMAGENES: cada imagen y sus bytes */
        uint32_t an, al, nb; i += 2;
        if (!lnum(s, n, &i, &an) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &al) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &nb) || i >= n || s[i++] != '\n') { dc_libera(d); return -2; }
        uint32_t l64 = (nb + 2) / 3 * 4;
        if (!nb || nb > DC_IMG_BYTES || an < DC_IMG_MIN || an > DC_MAXMED || al < DC_IMG_MIN || al > DC_MAXMED || l64 >= n - i || s[i + l64] != '\n') { dc_libera(d); return -2; }
        uint8_t *b = (uint8_t *)hj_alloc(nb + 3); if (!b) { dc_libera(d); return -4; }
        if (b64_dec(s + i, l64, b) != (int64_t)nb) { hj_free(b); dc_libera(d); return -2; }
        int r = dc_img_nueva(d, b, nb, (int32_t)an, (int32_t)al); hj_free(b);
        if (r < 0) { dc_libera(d); return -2; }
        i += l64 + 1;
    }
    while (v8 && i + 1 < n && s[i] == 'N' && s[i + 1] == ' ') {       /* SOMA_459_NOTAS: cada nota, un documento */
        uint32_t largo; i += 2;
        if (!lnum(s, n, &i, &largo) || i >= n || s[i++] != '\n' || largo > n - i || i + largo >= n || s[i + largo] != '\n' || d->nnota >= DC_NOTA_MAX) { dc_libera(d); return -2; }
        struct dc_doc *x = (struct dc_doc *)hj_alloc((uint32_t)sizeof *x);
        if (!x) { dc_libera(d); return -4; }
        int r = carga(x, s + i, largo, 2);
        if (r) { hj_free(x); dc_libera(d); return r; }
        if (nota_pon_doc(d, x) < 0) { dc_libera(d); return -4; }
        i += largo + 1;
    }
    while (v9 && i + 1 < n && s[i] == 'M' && s[i + 1] == ' ') {       /* SOMA_934_COMENTARIOS: cada comentario */
        uint32_t he, la, lf, lt; i += 2;
        if (!lnum(s, n, &i, &he) || he > 1 || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &la) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &lf)
            || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &lt) || i >= n || s[i++] != '\n') { dc_libera(d); return -2; }
        if (la >= DC_COM_AUTOR || lf >= 24 || lt > DC_COM_TXT || (uint64_t)la + lf + lt >= n - i || s[i + la + lf + lt] != '\n') { dc_libera(d); return -2; }
        if (!utf8_ok(s + i, la) || !utf8_ok(s + i + la, lf) || !utf8_ok(s + i + la + lf, lt)) { dc_libera(d); return -3; }
        char au[DC_COM_AUTOR], fe[24]; for (uint32_t z = 0; z < la; z++) au[z] = s[i + z]; au[la] = 0; for (uint32_t z = 0; z < lf; z++) fe[z] = s[i + la + z]; fe[lf] = 0;
        int r = dc_com_nuevo(d, s + i + la + lf, lt, au, fe); if (r < 0) { dc_libera(d); return -4; }
        d->com[r].hecho = (uint8_t)he; i += la + lf + lt + 1;
    }
    if (vA) {                                                         /* SOMA_1060_CAMBIOS: si se marca lo que se edita, y las revisiones */
        uint32_t m, la, lf;
        if (i + 1 >= n || s[i] != 'W' || s[i + 1] != ' ') { dc_libera(d); return -2; }
        i += 2; if (!lnum(s, n, &i, &m) || m > 1 || i >= n || s[i++] != '\n') { dc_libera(d); return -2; }
        while (i + 1 < n && s[i] == 'R' && s[i + 1] == ' ') {
            char au[DC_COM_AUTOR], fe[24]; i += 2;
            if (!lnum(s, n, &i, &la) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &lf) || i >= n || s[i++] != '\n' || la >= DC_COM_AUTOR || lf >= 24
                || la + lf >= n - i || s[i + la + lf] != '\n' || !utf8_ok(s + i, la) || !utf8_ok(s + i + la, lf)) { dc_libera(d); return -2; }
            dm(au, s + i, la); au[la] = 0; dm(fe, s + i + la, lf); fe[lf] = 0; i += la + lf + 1;
            uint32_t antes = d->nrev; int r = dc_rev_nueva(d, au, fe);
            if (r != (int)antes) { dc_libera(d); return r < 0 && antes < DC_REV_MAX ? -4 : -2; }   /* ni repetidas ni de mas */
        }
        d->marcar = (uint8_t)m;
    }
    uint16_t *ul = 0; uint32_t nul = 0;                               /* SOMA_455_VINCULOS: las direcciones del archivo */
    while (v7 && i + 1 < n && s[i] == 'U' && s[i + 1] == ' ') {
        i += 2; uint32_t a = i; while (i < n && s[i] != '\n') i++;
        if (i >= n || nul >= DC_URL_N) { if (ul) hj_free(ul); dc_libera(d); return -2; }
        uint16_t id = dc_url_id(s + a, i - a); i++;
        if (!id) { if (ul) hj_free(ul); dc_libera(d); return -2; }   /* direccion mal formada */
        if (!ul) { ul = (uint16_t *)hj_alloc((DC_URL_N + 1) * 2u); if (!ul) { dc_libera(d); return -4; } }
        ul[++nul] = id;
    }
    while (v2 && i + 1 < n && s[i] == 'A' && s[i + 1] == ' ') {           /* SOMA_431_FORMATO: la tabla de atributos */
        uint32_t fl, fu, ta, co, fo, en = 0, cm = 0, in = 0, de = 0; i += 2;
        if (!lnum(s, n, &i, &fl) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &fu) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &ta) || i >= n || s[i++] != ' '
            || !lnum(s, n, &i, &co) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &fo) || (v7 && (i >= n || s[i++] != ' ' || !lnum(s, n, &i, &en) || en > nul)) || (v9 && (i >= n || s[i++] != ' ' || !lnum(s, n, &i, &cm) || cm > d->ncom))
            || (vA && (i >= n || s[i++] != ' ' || !lnum(s, n, &i, &in) || in > d->nrev || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &de) || de > d->nrev)) || i >= n || s[i++] != '\n') { if (ul) hj_free(ul); dc_libera(d); return -2; }
        if (fl > DCF_MARCAS || fu >= DCL_N || ta > DC_TAM_MAX || (ta && ta < DC_TAM_MIN) || co > 0x01FFFFFFu || (co && co < 0x01000000u) || fo > 0x01FFFFFFu || (fo && fo < 0x01000000u) || d->nat >= DC_MAXATR) { if (ul) hj_free(ul); dc_libera(d); return -2; }
        if (d->nat == d->capat) {
            uint32_t nc = d->capat ? d->capat * 2 : 16; if (nc > DC_MAXATR) nc = DC_MAXATR;
            struct dc_atr *x = (struct dc_atr *)hj_alloc(nc * (uint32_t)sizeof *x); if (!x) { if (ul) hj_free(ul); dc_libera(d); return -4; }
            if (d->at) { dm(x, d->at, d->nat * (uint32_t)sizeof *x); hj_free(d->at); }
            d->at = x; d->capat = nc;
        }
        struct dc_atr *x = &d->at[d->nat++]; x->fl = (uint8_t)fl; x->fuente = (uint8_t)fu; x->tam = (uint16_t)ta; x->color = co; x->fondo = fo; x->enl = en ? ul[en] : 0; x->com = (uint16_t)cm; x->ins = (uint16_t)in; x->del = (uint16_t)de;   /* SOMA_934; SOMA_1060 */
    }
    if (ul) hj_free(ul);
    while (i < n) {
        uint32_t e, a, len, fm = 0;
        if (i + 2 > n || s[i] != 'P' || s[i + 1] != ' ') { if (v2) { dc_libera(d); return -2; } break; }   /* SOMA_439_PARRAFO: del 2 en adelante, nada que sobre */
        i += 2;
        if (!lnum(s, n, &i, &e) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &a) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &len)) { dc_libera(d); return -2; }
        if (v2 && (i >= n || s[i++] != ' ' || !lnum(s, n, &i, &fm) || fm >= DC_ATR_FIJOS + d->nat)) { dc_libera(d); return -2; }   /* SOMA_431_FORMATO: la marca */
        if (i >= n || s[i++] != '\n') { dc_libera(d); return -2; }
        if (e >= DCE_N || a >= DCA_N || len > DC_MAXN || (uint64_t)i + (v2 ? 1ull : 2ull) * len + 1 > n) { dc_libera(d); return -2; }
        if (!utf8_ok(s + i, len)) { dc_libera(d); return -3; }
        struct dc_par *p = par_nuevo(d, d->np, (int)e, (int)a);
        if (!p || !par_hueco(p, len)) { dc_libera(d); return -4; }
        p->fm = (uint16_t)fm;
        for (uint32_t q = 0; q < len; q++) { char c = s[i + q]; p->t[q] = (uint8_t)c < 32 && c != '\t' ? ' ' : c; }
        if (v2) {                                                     /* texto, salto y los tramos "atributo largo" */
            i += len; p->n = len; p->t[len] = 0;
            if (i >= n || s[i++] != '\n') { dc_libera(d); return -2; }
            uint32_t q = 0;
            while (q < len) {
                uint32_t id, l;
                if (q && (i >= n || s[i++] != ' ')) { dc_libera(d); return -2; }
                if (!lnum(s, n, &i, &id) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &l)) { dc_libera(d); return -2; }
                if (id >= DC_ATR_FIJOS + d->nat || !l || l > len - q || (q + l < len && cont((unsigned char)p->t[q + l]))) { dc_libera(d); return -2; }   /* sin partir un caracter */
                for (uint32_t z = 0; z < l; z++) p->f[q + z] = (uint16_t)id;
                q += l;
            }
            if (i >= n || s[i] != '\n') { dc_libera(d); return -2; }
            i++;
            if (v3 && i + 1 < n && s[i] == 'Q' && s[i + 1] == ' ') {     /* SOMA_439_PARRAFO: su formato, que tiene que venir ya en orden */
                int32_t v[10]; i += 1;
                for (int z = 0; z < 10; z++) if (i >= n || s[i++] != ' ' || !lnums(s, n, &i, &v[z])) { dc_libera(d); return -2; }
                if (v[0] < 0 || v[0] > DCP_TODO || v[1] < 0 || v[1] > (int32_t)DCM_TODO || v[2] < 0 || v[2] >= DCI_N || v[9] < 0 || v[9] > DC_MAXTAB) { dc_libera(d); return -2; }
                for (int z = 3; z <= 8; z++) if (v[z] < -DC_MAXMED || v[z] > DC_MAXMED || (z >= 6 && v[z] < 0)) { dc_libera(d); return -2; }
                struct dc_pfmt f; dz(&f, sizeof f);
                f.pon = (uint8_t)v[0]; f.marcas = (uint8_t)v[1]; f.inter_modo = (uint8_t)v[2]; f.izq = (int16_t)v[3]; f.der = (int16_t)v[4]; f.pri = (int16_t)v[5];
                f.antes = (uint16_t)v[6]; f.despues = (uint16_t)v[7]; f.inter = (uint16_t)v[8]; f.ntab = (uint8_t)v[9];
                for (int z = 0; z < v[9]; z++) {
                    int32_t a, b, c;
                    if (i >= n || s[i++] != ' ' || !lnums(s, n, &i, &a) || i >= n || s[i++] != ' ' || !lnums(s, n, &i, &b) || i >= n || s[i++] != ' ' || !lnums(s, n, &i, &c)) { dc_libera(d); return -2; }
                    if (a < 0 || a > DC_MAXMED || b < 0 || b >= DCT_N || c < 0 || c >= DCR_N) { dc_libera(d); return -2; }
                    f.tab[z].pos = (int16_t)a; f.tab[z].tipo = (uint8_t)b; f.tab[z].relleno = (uint8_t)c;
                }
                struct dc_pfmt g = f; dc_pfmt_norma(&g);
                if (!dc_pfmt_igual(&f, &g) || i >= n || s[i] != '\n') { dc_libera(d); return -2; }
                i++; p->pf = f;
            }
            if (v5 && i + 1 < n && s[i] == 'C' && s[i + 1] == ' ') {     /* SOMA_444_TABLAS: su celda */
                uint32_t v[4]; i += 1;
                for (int z = 0; z < 4; z++) if (i >= n || s[i++] != ' ' || !lnum(s, n, &i, &v[z])) { dc_libera(d); return -2; }
                if (!v[0] || v[0] > d->ntb || v[1] > 65535u || v[2] >= DC_MAXCOL || (v[3] && (v[3] < 0x01000000u || v[3] > 0x01FFFFFFu)) || i >= n || s[i] != '\n') { dc_libera(d); return -2; }
                i++; p = &d->p[d->np - 1]; p->tabla = (uint16_t)v[0]; p->fila = (uint16_t)v[1]; p->col = (uint8_t)v[2]; p->fondo = v[3];
            }
            if (vA && i + 1 < n && s[i] == 'K' && s[i + 1] == ' ') {     /* SOMA_1060_CAMBIOS: su fin, insertado o borrado */
                uint32_t mi, md; i += 2;
                if (!lnum(s, n, &i, &mi) || i >= n || s[i++] != ' ' || !lnum(s, n, &i, &md) || mi > d->nrev || md > d->nrev || !(mi | md) || i >= n || s[i++] != '\n') { dc_libera(d); return -2; }
                p = &d->p[d->np - 1]; p->mins = (uint16_t)mi; p->mdel = (uint16_t)md;
            }
            continue;
        }
        for (uint32_t q = 0; q < len; q++) { char c = s[i + len + q]; if (c < 'a' || c > 'a' + 15) { dc_libera(d); return -2; } p->f[q] = (uint16_t)(c - 'a'); }
        p->n = len; p->t[len] = 0;
        i += 2 * len;
        if (i >= n || s[i] != '\n') { dc_libera(d); return -2; }
        i++;
    }
    if (!d->np) {                                                 /* SOMA_431_FORMATO: sin perder la tabla */
        struct dc_par *p = par_nuevo(d, 0, DCE_NORMAL, DCA_IZQ);
        if (!p) { dc_libera(d); return -4; }
    }
    if (!dc_tablas_ok(d)) { dc_libera(d); return -2; }              /* SOMA_444_TABLAS: cada tabla, entera y en orden */
    if (zona == 2 && d->ntb) { dc_libera(d); return -2; }           /* SOMA_459_NOTAS: en una nota, sin tablas */
    for (uint32_t a = 0; a < d->np; a++) for (uint32_t q = 0; q + 3 <= d->p[a].n; q++) {   /* SOMA_459_NOTAS: cada nota que esta, una vez */
        int k = nota_cp(d->p[a].t + q); if (k < 0) continue;
        if ((uint32_t)k >= d->nnota || zona) fffd(d->p[a].t + q);
        q += 2;
    }
    if (d->nnota) { uint32_t antes = d->nnota; dc_notas_limpia(d); if (d->nnota != antes) { dc_libera(d); return -2; } }   /* las que sobran o se repiten: mal */
    for (uint32_t a = 0; a < d->np; a++) for (uint32_t q = 0; q + 3 <= d->p[a].n; q++) {   /* SOMA_445_IMAGENES: solo las que hay */
        int k = img_cp(d->p[a].t + q); if (k < 0) continue;
        if ((uint32_t)k >= d->nimg) { d->p[a].t[q] = (char)0xEF; d->p[a].t[q + 1] = (char)0xBF; d->p[a].t[q + 2] = (char)0xBD; }
        q += 2;
    }
    return 0;
}
int dc_carga(struct dc_doc *d, const char *s, uint32_t n) { return carga(d, s, n, 0); }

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
    uint32_t k = 0, nn = 0;
    for (uint32_t i = 0; i < d->np; i++) {
        char c = dc_sep_tras(d, i);                                    /* SOMA_444_TABLAS */
        for (uint32_t q = 0; q < d->p[i].n; ) {                         /* SOMA_445_IMAGENES: sin ellas; SOMA_459_NOTAS: las notas, [1] */
            uint32_t e = q; while (e < d->p[i].n && !dc_img_en(&d->p[i], e) && !dc_nota_en(&d->p[i], e)) e++;
            sput(o, cap, &k, d->p[i].t + q, e - q);
            if (e < d->p[i].n && dc_nota_en(&d->p[i], e)) { sput(o, cap, &k, "[", 1); sputn(o, cap, &k, ++nn); sput(o, cap, &k, "]", 1); }
            q = e < d->p[i].n ? e + 3 : e;
        }
        sput(o, cap, &k, &c, 1);
    }
    if (nn) {                                                          /* SOMA_459_NOTAS: y su texto, al final */
        uint32_t m = 0; sput(o, cap, &k, "\n", 1);
        for (uint32_t i = 0; i < d->np; i++) for (uint32_t q = 0; q + 3 <= d->p[i].n; q++) {
            int x = dc_nota_en(&d->p[i], q); if (!x) continue;
            q += 2; if ((uint32_t)x > d->nnota || !d->nota[x - 1]) continue;
            sput(o, cap, &k, "[", 1); sputn(o, cap, &k, ++m); sput(o, cap, &k, "] ", 2);
            const struct dc_doc *z = d->nota[x - 1];
            for (uint32_t j = 0; j < z->np; j++) { if (j) sput(o, cap, &k, " ", 1); for (uint32_t r = 0; r < z->p[j].n; ) { uint32_t e = r; while (e < z->p[j].n && !dc_img_en(&z->p[j], e)) e++; sput(o, cap, &k, z->p[j].t + r, e - r); r = e < z->p[j].n ? e + 3 : e; } }
            sput(o, cap, &k, "\n", 1);
        }
    }
    if (cap) o[k < cap ? k : cap - 1] = 0;
    return k < cap ? k : cap - 1;
}
static int alnum(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (unsigned char)c >= 0x80; }
/* una linea de Markdown en linea -> texto con formato al final del parrafo i */
/* SOMA_455_VINCULOS: el atributo con el que se escribe: las marcas f y, dentro de un vinculo, su direccion */
static uint16_t md_f(struct dc_doc *d, uint16_t f, uint16_t enl) { if (!enl) return f; struct dc_atr a; dz(&a, sizeof a); a.fl = (uint8_t)f; a.enl = enl; return dc_atr_id(d, &a); }
static uint32_t md_url_fin(const char *s, uint32_t n, uint32_t j)   /* "(direccion)" en j: donde acaba (el ')'), o 0 */
{
    if (j >= n || s[j] != '(') return 0;
    uint32_t e = j + 1; int prof = 0;                                 /* los parentesis de dentro, emparejados (como CommonMark) */
    while (e < n && s[e] != ' ' && e - j <= DC_URL_MAX) { if (s[e] == '(') prof++; else if (s[e] == ')') { if (!prof) break; prof--; } e++; }
    return e < n && s[e] == ')' && e > j + 1 ? e : 0;
}
/* SOMA_459_NOTAS: las notas de Markdown: "texto[^id]" y, en una linea suya, "[^id]: su texto" */
#define MD_NDEF 512
struct md_def { uint32_t ia, il, ta, tl; };
static struct md_def *g_mdd; static uint32_t g_nmdd; static const char *g_mds; static int g_md_nota;
static void md_linea(struct dc_doc *d, uint32_t i, const char *s, uint32_t n);
static int md_nota(struct dc_doc *d, uint32_t i, const char *s, uint32_t n, uint32_t j, uint16_t f, uint32_t *fin)   /* "[^id]" en s[j]: 1 si es una nota */
{
    if (!g_mdd || g_md_nota || j + 3 >= n || s[j + 1] != '^') return 0;
    uint32_t a = j + 2, e = a; while (e < n && s[e] != ']' && s[e] != ' ' && e - a < 64) e++;
    if (e >= n || s[e] != ']' || e == a) return 0;
    for (uint32_t q = 0; q < g_nmdd; q++) {
        const struct md_def *m = &g_mdd[q];
        if (m->il != e - a) continue;
        uint32_t z = 0; while (z < m->il && g_mds[m->ia + z] == s[a + z]) z++;
        if (z < m->il) continue;
        int k = dc_nota_nueva(d); if (k < 0) return 0;
        g_md_nota = 1; md_linea(d->nota[k], 0, g_mds + m->ta, m->tl); g_md_nota = 0;
        struct dc_pos x = { i, d->p[i].n }; dc_inserta_nota(d, x, k, f);
        *fin = e + 1; return 1;
    }
    return 0;
}
static void md_linea(struct dc_doc *d, uint32_t i, const char *s, uint32_t n)
{
    uint16_t f = 0;                                                  /* SOMA_431_FORMATO: solo marcas (el numero es la mascara) */
    uint16_t enl = 0; uint32_t enl_fin = 0xFFFFFFFFu, enl_tras = 0;  /* SOMA_455_VINCULOS: dentro de [texto](url) */
    for (uint32_t j = 0; j < n; ) {
        if (j == enl_fin) { enl = 0; enl_fin = 0xFFFFFFFFu; j = enl_tras; continue; }
        if (s[j] == '[' && !enl) { uint32_t fin; if (md_nota(d, i, s, n, j, f, &fin)) { j = fin; continue; } }   /* SOMA_459_NOTAS */
        if (s[j] == '[' && !enl && !(j > 0 && s[j - 1] == '!')) {      /* [texto](direccion) */
            uint32_t a = j + 1; while (a < n && s[a] != ']' && s[a] != '[') { if (s[a] == '\\' && a + 1 < n) a++; a++; }
            uint32_t e = a < n && s[a] == ']' ? md_url_fin(s, n, a + 1) : 0;
            uint16_t id = e ? dc_url_id(s + a + 2, e - a - 2) : 0;
            if (id && a > j + 1) { enl = id; enl_fin = a; enl_tras = e + 1; j++; continue; }
        }
        if (s[j] == '<' && !enl && j + 8 < n && (s[j + 1] == 'h' || s[j + 1] == 'm')) {   /* <https://...> */
            uint32_t e = j + 1; while (e < n && s[e] != '>' && s[e] != ' ' && e - j <= DC_URL_MAX) e++;
            if (e < n && s[e] == '>' && dc_url_segura(s + j + 1) ) {
                uint16_t id = dc_url_id(s + j + 1, e - j - 1);
                if (id) { const char *t = s + j + 1; uint32_t tn = e - j - 1; if (tn > 7 && t[0] == 'm') { t += 7; tn -= 7; }
                          struct dc_pos x = { i, d->p[i].n }; dc_inserta(d, x, t, tn, md_f(d, f, id)); j = e + 1; continue; }
            }
        }
        if (s[j] == '!' && j + 1 < n && s[j + 1] == '[') {             /* SOMA_445_IMAGENES: ![texto](data:image/...;base64,...) */
            uint32_t a = j + 2; while (a < n && s[a] != ']') a++;
            static const char P[] = "](data:image/";
            uint32_t b = a, q = 0; while (P[q] && b < n && s[b] == P[q]) { b++; q++; }
            if (!P[q]) {
                while (b < n && s[b] != ';' && s[b] != ')') b++;
                static const char B[] = ";base64,"; uint32_t c = b; q = 0; while (B[q] && c < n && s[c] == B[q]) { c++; q++; }
                uint32_t e = c; while (e < n && s[e] != ')') e++;
                if (!B[q] && e < n && e > c && (e - c) % 4 == 0 && (e - c) / 4 * 3 <= DC_IMG_BYTES + 3) {
                    uint8_t *x = (uint8_t *)hj_alloc((e - c) / 4 * 3 + 3); int64_t m = x ? b64_dec(s + c, e - c, x) : -1;
                    int k = m > 0 ? dc_img_nueva(d, x, (uint32_t)m, 0, 0) : -1;
                    if (x) hj_free(x);
                    if (k >= 0) { struct dc_pos y = { i, d->p[i].n }; dc_inserta_img(d, y, k, f); j = e + 1; continue; }
                }
            }
        }
        if (s[j] == '\\' && j + 1 < n) { struct dc_pos x = { i, d->p[i].n }; dc_inserta(d, x, s + j + 1, 1, md_f(d, f, enl)); j += 2; continue; }
        if (j + 1 < n && ((s[j] == '*' && s[j + 1] == '*') || (s[j] == '_' && s[j + 1] == '_'))) { f ^= DCF_B; j += 2; continue; }
        if (j + 1 < n && s[j] == '~' && s[j + 1] == '~') { f ^= DCF_S; j += 2; continue; }
        if (j + 2 < n && s[j] == '<' && (s[j + 1] == 'u' || s[j + 1] == 'U') && s[j + 2] == '>') { f |= DCF_U; j += 3; continue; }
        if (j + 3 < n && s[j] == '<' && s[j + 1] == '/' && (s[j + 2] == 'u' || s[j + 2] == 'U') && s[j + 3] == '>') { f &= (uint16_t)~DCF_U; j += 4; continue; }
        if (j + 4 < n && s[j] == '<' && s[j + 1] == 's' && s[j + 2] == 'u' && (s[j + 3] == 'p' || s[j + 3] == 'b') && s[j + 4] == '>') { f = (uint16_t)((f & ~(DCF_SUP | DCF_SUB)) | (s[j + 3] == 'p' ? DCF_SUP : DCF_SUB)); j += 5; continue; }   /* SOMA_431_FORMATO */
        if (j + 5 < n && s[j] == '<' && s[j + 1] == '/' && s[j + 2] == 's' && s[j + 3] == 'u' && (s[j + 4] == 'p' || s[j + 4] == 'b') && s[j + 5] == '>') { f &= (uint16_t)~(DCF_SUP | DCF_SUB); j += 6; continue; }
        if (s[j] == '*' || (s[j] == '_' && ((f & DCF_I) ? !(j + 1 < n && alnum(s[j + 1])) : !(j > 0 && alnum(s[j - 1]))))) {   /* _ dentro de una palabra no es cursiva */
            /* cursiva: solo si hay una pareja (un '*' suelto se deja) */
            int pareja = (f & DCF_I) != 0;
            if (!pareja) for (uint32_t k = j + 1; k < n; k++) if (s[k] == s[j] && !(k + 1 < n && s[k + 1] == s[j])) { pareja = 1; break; }
            if (pareja) { f ^= DCF_I; j++; continue; }
        }
        uint32_t k = j + 1; while (k < n && k != enl_fin && s[k] != '*' && s[k] != '_' && s[k] != '~' && s[k] != '<' && s[k] != '\\' && s[k] != '!' && s[k] != '[') k++;
        struct dc_pos x = { i, d->p[i].n }; dc_inserta(d, x, s + j, k - j, md_f(d, f, enl));
        j = k;
    }
}
/* SOMA_444_TABLAS: las celdas de una linea "| a | b |" (sin las barras de los extremos; una barra escapada no corta) */
static uint32_t md_celdas(const char *s, uint32_t a, uint32_t b, uint32_t *ca, uint32_t *cb, uint32_t max)
{
    while (a < b && s[a] == ' ') a++;
    while (b > a && s[b - 1] == ' ') b--;
    if (a < b && s[a] == '|') a++;
    if (b > a && s[b - 1] == '|' && !(b - 2 >= a && s[b - 2] == '\\')) b--;
    uint32_t k = 0, x = a;
    for (uint32_t j = a; j <= b && k < max; j++) {
        if (j < b && s[j] == '\\') { j++; continue; }
        if (j == b || s[j] == '|') {
            uint32_t u = x, v = j; while (u < v && s[u] == ' ') u++; while (v > u && s[v - 1] == ' ') v--;
            ca[k] = u; cb[k] = v; k++; x = j + 1;
        }
    }
    return k;
}
static int md_tabla(struct dc_doc *d, const char *s, uint32_t n, uint32_t a, uint32_t b, uint32_t *ii)   /* 1 hecha, 0 no es, -1 sin memoria */
{
    uint32_t i = *ii, e = i; while (e < n && s[e] != '\n') e++;      /* la segunda linea: | --- | :---: | */
    uint32_t sa = i, sb = e; while (sb > sa && (s[sb - 1] == '\r' || s[sb - 1] == ' ')) sb--;
    int guion = 0; for (uint32_t j = sa; j < sb; j++) { if (s[j] == '-') guion = 1; else if (s[j] != '|' && s[j] != ':' && s[j] != ' ') return 0; }
    if (!guion) return 0;
    uint32_t ca[DC_MAXCOL], cb[DC_MAXCOL], xa[DC_MAXCOL], xb[DC_MAXCOL];
    uint32_t nc = md_celdas(s, a, b, ca, cb, DC_MAXCOL), ns = md_celdas(s, sa, sb, xa, xb, DC_MAXCOL);
    if (!nc || ns != nc) return 0;
    int al[DC_MAXCOL];
    for (uint32_t c = 0; c < nc; c++) { int iz = xb[c] > xa[c] && s[xa[c]] == ':', de = xb[c] > xa[c] && s[xb[c] - 1] == ':'; al[c] = iz && de ? DCA_CENTRO : de ? DCA_DER : DCA_IZQ; }
    uint32_t filas = 1, j = e < n ? e + 1 : e;                         /* las filas que siguen, hasta una linea sin '|' */
    for (uint32_t q = j; q < n && filas < 500; ) {
        uint32_t qe = q; while (qe < n && s[qe] != '\n') qe++;
        uint32_t c0 = q; while (c0 < qe && s[c0] == ' ') c0++;
        if (c0 >= qe || s[c0] != '|') break;
        filas++; q = qe < n ? qe + 1 : qe;
    }
    int t0 = tabla_nueva(d, d->np, (int)filas, (int)nc, 8504, 0);     /* el ancho del texto de la pagina de siempre */
    if (t0 < 0) return -1;
    uint32_t base = (uint32_t)t0;
    for (uint32_t c = 0; c < nc; c++) { md_linea(d, base + c, s + ca[c], cb[c] - ca[c]); struct dc_pos x = { base + c, 0 }, y = { base + c, d->p[base + c].n }; dc_formato(d, x, y, DCF_B, 1); d->p[base + c].fm = DCF_B; }
    d->tb[d->p[base].tabla - 1].marcas |= DCT_CAB;                      /* la de arriba es la de encabezado */
    for (uint32_t r = 1; r < filas; r++) {
        uint32_t qe = j; while (qe < n && s[qe] != '\n') qe++;
        uint32_t qb = qe; while (qb > j && (s[qb - 1] == '\r')) qb--;
        uint32_t k = md_celdas(s, j, qb, ca, cb, nc);
        for (uint32_t c = 0; c < k; c++) md_linea(d, base + r * nc + c, s + ca[c], cb[c] - ca[c]);
        j = qe < n ? qe + 1 : qe;
    }
    for (uint32_t r = 0; r < filas; r++) for (uint32_t c = 0; c < nc; c++) d->p[base + r * nc + c].alin = (uint8_t)al[c];
    *ii = j;
    return 1;
}
static int md_es_def(const char *s, uint32_t a, uint32_t b, uint32_t *ia, uint32_t *il, uint32_t *ta)   /* "[^id]: texto" */
{
    if (b - a < 5 || s[a] != '[' || s[a + 1] != '^') return 0;
    uint32_t e = a + 2; while (e < b && s[e] != ']' && s[e] != ' ' && e - a < 66) e++;
    if (e + 1 >= b || s[e] != ']' || s[e + 1] != ':' || e == a + 2) return 0;
    *ia = a + 2; *il = e - a - 2; uint32_t t = e + 2; while (t < b && s[t] == ' ') t++; *ta = t;
    return 1;
}
static int de_markdown(struct dc_doc *d, const char *s, uint32_t n);
int dc_de_markdown(struct dc_doc *d, const char *s, uint32_t n)
{
    struct md_def *defs = 0; uint32_t nd = 0, en_cod = 0;               /* SOMA_459_NOTAS: primero, las definiciones de las notas */
    for (uint32_t i = 0; i < n; ) {
        uint32_t e = i; while (e < n && s[e] != '\n') e++;
        uint32_t a = i, b = e; while (b > a && (s[b - 1] == '\r' || s[b - 1] == ' ')) b--;
        if (b - a >= 3 && s[a] == '`' && s[a + 1] == '`' && s[a + 2] == '`') en_cod = !en_cod;
        uint32_t ia, il, ta;
        if (!en_cod && md_es_def(s, a, b, &ia, &il, &ta)) {
            if (!defs) { defs = (struct md_def *)hj_alloc(MD_NDEF * (uint32_t)sizeof *defs); if (!defs) break; }
            if (nd < MD_NDEF) { defs[nd].ia = ia; defs[nd].il = il; defs[nd].ta = ta; defs[nd].tl = b - ta; nd++; }
        }
        i = e < n ? e + 1 : e;
    }
    g_mdd = defs; g_nmdd = nd; g_mds = s; g_md_nota = 0;
    int r = de_markdown(d, s, n);
    g_mdd = 0; g_nmdd = 0; g_mds = 0;
    if (defs) hj_free(defs);
    if (!r && d->nnota) dc_notas_limpia(d);
    return r;
}
static int de_markdown(struct dc_doc *d, const char *s, uint32_t n)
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
        if (!en_codigo && c < b && s[c] == '|' && i < n) {              /* SOMA_444_TABLAS: una tabla (con su fila de separacion) */
            int r = md_tabla(d, s, n, c, b, &i);
            if (r > 0) continue;
            if (r < 0) break;
        }
        if (!en_codigo) {
            if (c == b) continue;                                     /* linea en blanco: separa parrafos */
            { uint32_t ia, il, ta; if (g_mdd && md_es_def(s, c, b, &ia, &il, &ta)) continue; }   /* SOMA_459_NOTAS: la de una nota */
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
    if (d->p[d->np - 1].tabla && !par_nuevo(d, d->np, DCE_NORMAL, DCA_IZQ)) return -1;   /* SOMA_444_TABLAS: detras de la ultima tabla, un parrafo */
    return 0;
}
/* el texto de un parrafo con sus marcas en Markdown (en una tabla, '|' escapado y los tabuladores como espacios) */
static int g_md_imgs;                                              /* SOMA_445_IMAGENES: con sus bytes (archivo) o solo [imagen] (la IA) */
static void md_marcas(char *o, uint32_t cap, uint32_t *kk, uint8_t f, uint8_t g)   /* se cierran y abren las marcas que cambian */
{
    uint32_t k = *kk;
    if ((f & DCF_SUP) && !(g & DCF_SUP)) sput(o, cap, &k, "</sup>", 6);
    if ((f & DCF_SUB) && !(g & DCF_SUB)) sput(o, cap, &k, "</sub>", 6);
    if ((f & DCF_U) && !(g & DCF_U)) sput(o, cap, &k, "</u>", 4);
    if ((f & DCF_S) && !(g & DCF_S)) sput(o, cap, &k, "~~", 2);
    if ((f & DCF_I) && !(g & DCF_I)) sput(o, cap, &k, "*", 1);
    if ((f & DCF_B) && !(g & DCF_B)) sput(o, cap, &k, "**", 2);
    if (!(f & DCF_B) && (g & DCF_B)) sput(o, cap, &k, "**", 2);
    if (!(f & DCF_I) && (g & DCF_I)) sput(o, cap, &k, "*", 1);
    if (!(f & DCF_S) && (g & DCF_S)) sput(o, cap, &k, "~~", 2);
    if (!(f & DCF_U) && (g & DCF_U)) sput(o, cap, &k, "<u>", 3);
    if (!(f & DCF_SUB) && (g & DCF_SUB)) sput(o, cap, &k, "<sub>", 5);
    if (!(f & DCF_SUP) && (g & DCF_SUP)) sput(o, cap, &k, "<sup>", 5);
    *kk = k;
}
static uint32_t g_md_num;                                          /* SOMA_459_NOTAS: las notas escritas */
static void md_en_linea(const struct dc_doc *d, const struct dc_par *p, char *o, uint32_t cap, uint32_t *kk, int tabla)
{
    uint32_t k = *kk; uint8_t f = 0; uint16_t ve = 0;
    for (uint32_t q = 0; q <= p->n; q++) {
        uint8_t g = q < p->n ? dc_atr_de(d, p->f[q])->fl : 0;        /* SOMA_431_FORMATO: en Markdown solo las marcas */
        uint16_t e = q < p->n ? dc_atr_de(d, p->f[q])->enl : 0;      /* SOMA_455_VINCULOS: [texto](direccion), por fuera de las marcas */
        if (e != ve) {
            md_marcas(o, cap, &k, f, 0); f = 0;
            if (ve) {                                                  /* los parentesis de la direccion, como %28 y %29 */
                const char *u = dc_url(ve); sput(o, cap, &k, "](", 2);
                for (uint32_t z = 0; u[z]; z++) { if (u[z] == '(') sput(o, cap, &k, "%28", 3); else if (u[z] == ')') sput(o, cap, &k, "%29", 3); else sput(o, cap, &k, u + z, 1); }
                sput(o, cap, &k, ")", 1);
            }
            if (e) sput(o, cap, &k, "[", 1);
            ve = e;
        }
        if (g != f) { md_marcas(o, cap, &k, f, g); f = g; }
        if (q < p->n && dc_nota_en(p, q)) {                             /* SOMA_459_NOTAS: [^n] */
            md_marcas(o, cap, &k, f, 0); f = 0;
            sput(o, cap, &k, "[^", 2); sputn(o, cap, &k, ++g_md_num); sput(o, cap, &k, "]", 1);
            q += 2; continue;
        }
        int im = q < p->n ? dc_img_en(p, q) : 0;
        if (im && (uint32_t)im <= d->nimg) {                           /* SOMA_445_IMAGENES */
            const struct dc_img *x = &d->img[im - 1];
            if (g_md_imgs) {
                sput(o, cap, &k, "![imagen](data:image/", 21);
                sput(o, cap, &k, x->fmt == DCIM_PNG ? "png" : x->fmt == DCIM_GIF ? "gif" : "jpeg", x->fmt == DCIM_JPEG ? 4 : 3);
                sput(o, cap, &k, ";base64,", 8);
                sput64(o, cap, &k, x->dat->b, x->dat->n);
                sput(o, cap, &k, ")", 1);
            } else sput(o, cap, &k, "[imagen]", 8);
            q += 2; continue;
        }
        if (q < p->n) {
            char c = p->t[q];
            if (tabla && c == '\t') c = ' ';
            if (c == '*' || c == '_' || c == '~' || c == '\\' || c == '<' || (c == '#' && q == 0) || (tabla && c == '|') || (c == '[' && ve) || (c == ']' && (ve || (q + 1 < p->n && p->t[q + 1] == '(')))) sput(o, cap, &k, "\\", 1);
            sput(o, cap, &k, &c, 1);
        }
    }
    *kk = k;
}
uint32_t dc_a_markdown_img(const struct dc_doc *d, char *o, uint32_t cap) { g_md_imgs = 1; uint32_t r = dc_a_markdown(d, o, cap); g_md_imgs = 0; return r; }
uint32_t dc_a_markdown(const struct dc_doc *d, char *o, uint32_t cap)
{
    uint32_t k = 0; uint32_t num = 0; g_md_num = 0;
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        if (p->tabla && dc_tabla_de(d, i)) {                          /* SOMA_444_TABLAS: | celda | celda | */
            uint32_t a, b; dc_tabla_rango(d, i, &a, &b); const struct dc_tbl *t = dc_tabla_de(d, i);
            if (i) sput(o, cap, &k, "\n", 1);
            for (uint32_t j = a; j <= b; j++) {
                const struct dc_par *q = &d->p[j];
                if (j == a || d->p[j - 1].fila != q->fila) sput(o, cap, &k, "|", 1);
                if (j == a || !mismo_sitio(&d->p[j - 1], q)) sput(o, cap, &k, " ", 1); else sput(o, cap, &k, " ", 1);
                md_en_linea(d, q, o, cap, &k, 1);
                if (j == b || !mismo_sitio(&d->p[j + 1], q)) sput(o, cap, &k, " |", 2);
                if (j == b || d->p[j + 1].fila != q->fila) {
                    sput(o, cap, &k, "\n", 1);
                    if (q->fila == 0) {                                  /* la fila de separacion, con la alineacion de la primera */
                        sput(o, cap, &k, "|", 1);
                        for (uint32_t c = 0; c < t->ncol; c++) { uint32_t x = dc_celda_busca(d, a, 0, c); int al = x < d->np ? d->p[x].alin : 0;
                            sput(o, cap, &k, al == DCA_CENTRO ? " :---: |" : al == DCA_DER ? " ---: |" : " --- |", al == DCA_CENTRO ? 8 : al == DCA_DER ? 7 : 6); }
                        sput(o, cap, &k, "\n", 1);
                    }
                }
            }
            i = b; num = 0; continue;
        }
        int lista = p->estilo == DCE_VINETA || p->estilo == DCE_NUMERADA;
        if (p->estilo == DCE_NUMERADA) num++; else num = 0;
        if (i && !(lista && (d->p[i - 1].estilo == DCE_VINETA || d->p[i - 1].estilo == DCE_NUMERADA))) sput(o, cap, &k, "\n", 1);
        if (p->estilo == DCE_T1) sput(o, cap, &k, "# ", 2); else if (p->estilo == DCE_T2) sput(o, cap, &k, "## ", 3); else if (p->estilo == DCE_T3) sput(o, cap, &k, "### ", 4);
        else if (p->estilo == DCE_VINETA) sput(o, cap, &k, "- ", 2); else if (p->estilo == DCE_CITA) sput(o, cap, &k, "> ", 2);
        else if (p->estilo == DCE_NUMERADA) { sputn(o, cap, &k, num); sput(o, cap, &k, ". ", 2); }
        md_en_linea(d, p, o, cap, &k, 0);
        sput(o, cap, &k, "\n", 1);
    }
    if (g_md_num) {                                                   /* SOMA_459_NOTAS: el texto de cada nota, al final */
        uint32_t n = 0; sput(o, cap, &k, "\n", 1);
        for (uint32_t i = 0; i < d->np; i++) for (uint32_t q = 0; q + 3 <= d->p[i].n; q++) {
            int x = dc_nota_en(&d->p[i], q); if (!x) continue;
            q += 2; if ((uint32_t)x > d->nnota || !d->nota[x - 1]) continue;
            const struct dc_doc *z = d->nota[x - 1];
            sput(o, cap, &k, "[^", 2); sputn(o, cap, &k, ++n); sput(o, cap, &k, "]: ", 3);
            for (uint32_t j = 0; j < z->np; j++) { if (j) sput(o, cap, &k, " ", 1); md_en_linea(z, &z->p[j], o, cap, &k, 1); }
            sput(o, cap, &k, "\n", 1);
        }
    }
    if (cap) o[k < cap ? k : cap - 1] = 0;
    return k < cap ? k : cap - 1;
}
#include "doc_cambios.inc"                                         /* SOMA_1060_CAMBIOS: el control de cambios */
#include "doc_compara.inc"                                         /* SOMA_1061_COMPARA: de un documento a otro, cambiando solo lo que cambia */
