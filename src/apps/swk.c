/* SOMA_528_WIKI_SWK: lectura de una Wikipedia convertida (ver swk.h). Logica pura: se le da una funcion para leer cada archivo de
 * la carpeta a trozos. Todo lo que se lee se comprueba (tamanos, indices, claves) antes de usarlo. */
#include <stddef.h>
#include "swk.h"

void *kmalloc(size_t n);
void kfree(void *p);

uint16_t swk_le16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
uint32_t swk_le32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
void swk_pon16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
void swk_pon32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t slen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void scpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void zcpy(char *d, const uint8_t *s, uint32_t n, uint32_t cap) { uint32_t i = 0; while (i < n && s[i] && i + 1 < cap) { d[i] = (char)s[i]; i++; } d[i] = 0; }

const char *swk_nombre_fich(int f, char *b, uint32_t cap)
{
    static const char *const N[] = { "wiki.swk", "entradas.dat", "nombres.dat", "rutas.pag", "rutas.idx", "titulos.pag", "titulos.idx", "bloques.dat" };
    if (f >= 0 && f <= SWK_F_BLQ) { scpy(b, N[f], cap); return b; }
    if (f >= SWK_F_DATOS && f < SWK_F_DATOS + 1000 && cap >= 14) {
        int k = f - SWK_F_DATOS; const char *p = "datos_"; uint32_t i = 0;
        while (*p) b[i++] = *p++;
        b[i++] = (char)('0' + k / 100); b[i++] = (char)('0' + k / 10 % 10); b[i++] = (char)('0' + k % 10);
        b[i++] = '.'; b[i++] = 'd'; b[i++] = 'a'; b[i++] = 't'; b[i] = 0; return b;
    }
    if (cap) b[0] = 0;
    return b;
}
int swk_cmp_clave(const uint8_t *a, uint32_t an, const uint8_t *b, uint32_t bn)
{
    uint32_t n = an < bn ? an : bn;
    for (uint32_t i = 0; i < n; i++) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    return an == bn ? 0 : (an < bn ? -1 : 1);
}
static int lee(const struct swk *w, int f, uint64_t off, void *b, uint32_t n) { return w->lee(w->ctx, f, off, b, n) == (int)n ? SWK_OK : SWK_E_LEER; }

void swk_cierra(struct swk *w)
{
    if (w->ridx) kfree(w->ridx);
    if (w->tidx) kfree(w->tidx);
    w->ridx = w->tidx = 0; w->entradas = 0;
}
static int carga_idx(struct swk *w, int f, uint32_t npag, uint8_t **out)
{
    *out = 0;
    if (!npag) return SWK_OK;
    if (npag > (64u << 20) / SWK_IDX) return SWK_E_FORMATO;
    uint8_t *b = (uint8_t *)kmalloc((size_t)npag * SWK_IDX); if (!b) return SWK_E_MEM;
    for (uint32_t i = 0; i < npag; i += 1024) {                      /* a trozos: lecturas de 64 KiB */
        uint32_t k = npag - i < 1024 ? npag - i : 1024;
        if (lee(w, f, (uint64_t)i * SWK_IDX, b + (size_t)i * SWK_IDX, k * SWK_IDX)) { kfree(b); return SWK_E_LEER; }
    }
    for (uint32_t i = 0; i < npag; i++) if (b[(size_t)i * SWK_IDX] >= SWK_IDX) { kfree(b); return SWK_E_FORMATO; }
    *out = b; return SWK_OK;
}
int swk_abre(struct swk *w, swk_lee_fn f, void *ctx)
{
    w->lee = f; w->ctx = ctx; w->ridx = w->tidx = 0; w->entradas = 0;
    uint8_t *h = (uint8_t *)kmalloc(SWK_CAB); if (!h) return SWK_E_MEM;
    int r = lee(w, SWK_F_CAB, 0, h, SWK_CAB);
    if (r) { kfree(h); return r; }
    for (int i = 0; i < 8; i++) if (h[i] != (uint8_t)SWK_MAGIA[i]) { kfree(h); return SWK_E_FORMATO; }
    if (swk_le32(h + 8) != SWK_VERSION) { kfree(h); return SWK_E_FORMATO; }
    uint32_t ent = swk_le32(h + 12);
    w->principal = swk_le32(h + 16); w->bloques = swk_le32(h + 20); w->ficheros = swk_le32(h + 24);
    w->pag_rutas = swk_le32(h + 28); w->pag_titulos = swk_le32(h + 32); w->titulos = swk_le32(h + 36);
    int nmime = h[41];
    if (ent > (1u << 28) || w->bloques > (1u << 28) || w->ficheros > 900 || nmime > 32 || (w->principal != 0xFFFFFFFFu && w->principal >= ent)) { kfree(h); return SWK_E_FORMATO; }
    zcpy(w->titulo, h + 44, 96, sizeof w->titulo); zcpy(w->fecha, h + 140, 16, sizeof w->fecha);
    zcpy(w->idioma, h + 156, 16, sizeof w->idioma); zcpy(w->fuente, h + 172, 128, sizeof w->fuente);
    struct zim *z = &w->z; uint8_t *zb = (uint8_t *)z; for (uint32_t i = 0; i < sizeof *z; i++) zb[i] = 0;
    z->nuevo = h[40] ? 1 : 0; z->nmime = nmime; z->entradas = ent; z->principal = w->principal;
    for (int i = 0; i < nmime; i++) zcpy(z->mime[i], h + 512 + i * 48, 48, sizeof z->mime[0]);
    kfree(h);
    if ((r = carga_idx(w, SWK_F_RIDX, w->pag_rutas, &w->ridx)) != SWK_OK) return r;
    if ((r = carga_idx(w, SWK_F_TIDX, w->pag_titulos, &w->tidx)) != SWK_OK) { swk_cierra(w); return r; }
    w->entradas = ent;
    return SWK_OK;
}

int swk_ficha(const struct swk *w, uint32_t idx, struct swk_ficha *f)
{
    if (idx >= w->entradas) return SWK_E_FORMATO;
    uint8_t d[SWK_ENT]; if (lee(w, SWK_F_ENT, (uint64_t)idx * SWK_ENT, d, SWK_ENT)) return SWK_E_LEER;
    f->bloque = swk_le32(d); f->desp = swk_le32(d + 4); f->tam = swk_le32(d + 8); f->destino = swk_le32(d + 12); f->nombre = swk_le32(d + 16);
    f->mime = swk_le16(d + 20); f->ns = d[22]; f->tipo = d[23];
    if (f->tipo > SWK_T_NADA) return SWK_E_FORMATO;
    if (f->tipo == SWK_T_REDIR && f->destino >= w->entradas) return SWK_E_FORMATO;
    if (f->tipo == SWK_T_DATOS && (f->bloque >= w->bloques || f->tam > SWK_BLOQUE_MAX || f->desp > SWK_BLOQUE_MAX)) return SWK_E_FORMATO;
    return SWK_OK;
}
int swk_entrada(const struct swk *w, uint32_t idx, struct zim_ent *e)
{
    struct swk_ficha f; int r = swk_ficha(w, idx, &f); if (r) return r;
    uint8_t d[520]; int n = w->lee(w->ctx, SWK_F_NOM, f.nombre, d, sizeof d);
    if (n <= 0) return SWK_E_LEER;
    uint32_t i = 0, k = 0;
    while (i < (uint32_t)n && d[i]) { if (k + 1 < sizeof e->ruta) e->ruta[k++] = (char)d[i]; i++; }
    e->ruta[k] = 0; if (i >= (uint32_t)n) return SWK_E_FORMATO;
    i++; k = 0;
    while (i < (uint32_t)n && d[i]) { if (k + 1 < sizeof e->titulo) e->titulo[k++] = (char)d[i]; i++; }
    e->titulo[k] = 0;
    if (!e->titulo[0]) scpy(e->titulo, e->ruta, sizeof e->titulo);
    e->ns = (char)f.ns; e->redir = f.tipo == SWK_T_REDIR; e->mime = e->redir ? 0xFFFF : f.mime;
    e->destino = e->redir ? f.destino : 0; e->cluster = f.bloque; e->blob = idx;
    return SWK_OK;
}

/* ---------------------------------------------------------------- paginas ordenadas */
/* la ultima pagina cuya primera clave (recortada en el indice) es <= clave */
static uint32_t pag_de(const uint8_t *ix, uint32_t npag, const uint8_t *k, uint32_t kn)
{
    uint32_t lo = 0, hi = npag;
    while (hi - lo > 1) {
        uint32_t m = lo + (hi - lo) / 2; const uint8_t *e = ix + (size_t)m * SWK_IDX;
        if (swk_cmp_clave(e + 1, e[0], k, kn) <= 0) lo = m; else hi = m;
    }
    return lo;
}
struct pag { uint8_t d[SWK_PAG]; uint32_t n, pos, rec; };
static int pag_lee(const struct swk *w, int f, uint32_t p, struct pag *P)
{
    if (lee(w, f, (uint64_t)p * SWK_PAG, P->d, SWK_PAG)) return SWK_E_LEER;
    P->n = swk_le16(P->d); P->pos = 2; P->rec = 0;
    if (P->n > SWK_PAG / 6) return SWK_E_FORMATO;
    return SWK_OK;
}
/* siguiente registro de la pagina: clave y entrada; 0 si no hay mas */
static int pag_sig(const struct swk *w, struct pag *P, const uint8_t **k, uint32_t *kn, uint32_t *ent)
{
    if (P->rec >= P->n || P->pos >= SWK_PAG) return 0;
    uint32_t l = P->d[P->pos];
    if (P->pos + 1 + l + 4 > SWK_PAG) { P->rec = P->n; return 0; }
    *k = P->d + P->pos + 1; *kn = l; *ent = swk_le32(P->d + P->pos + 1 + l);
    P->pos += 1 + l + 4; P->rec++;
    if (*ent >= w->entradas) { P->rec = P->n; return 0; }
    return 1;
}
/* pagina donde estaria la clave: la del indice, o la anterior si su primera clave real es mayor (el indice la recorta) */
static int pag_busca(const struct swk *w, int f, const uint8_t *ix, uint32_t npag, const uint8_t *k, uint32_t kn, struct pag *P, uint32_t *np)
{
    if (!npag) return SWK_E_NO;
    uint32_t p = pag_de(ix, npag, k, kn);
    int r = pag_lee(w, f, p, P); if (r) return r;
    const uint8_t *k0; uint32_t k0n, e0; struct pag Q = *P;
    if (p > 0 && pag_sig(w, &Q, &k0, &k0n, &e0) && swk_cmp_clave(k, kn, k0, k0n) < 0) { p--; if ((r = pag_lee(w, f, p, P))) return r; }
    *np = p;
    return SWK_OK;
}
int swk_busca_ruta(const struct swk *w, char ns, const char *ruta, uint32_t *idx)
{
    uint8_t k[SWK_CLAVE + 1]; uint32_t kn = 0; k[kn++] = (uint8_t)ns;
    for (uint32_t i = 0; ruta[i]; i++) { if (kn >= SWK_CLAVE) return SWK_E_NO; k[kn++] = (uint8_t)ruta[i]; }
    struct pag *P = (struct pag *)kmalloc(sizeof *P); if (!P) return SWK_E_MEM;
    uint32_t p; int r = pag_busca(w, SWK_F_RPAG, w->ridx, w->pag_rutas, k, kn, P, &p);
    if (r) { kfree(P); return r; }
    const uint8_t *rk; uint32_t rn, e; r = SWK_E_NO;
    while (pag_sig(w, P, &rk, &rn, &e)) {
        int c = swk_cmp_clave(rk, rn, k, kn);
        if (c == 0) { *idx = e; r = SWK_OK; break; }
        if (c > 0) break;
    }
    kfree(P);
    return r;
}
int swk_resuelve(const struct swk *w, uint32_t idx, struct zim_ent *e, uint32_t *final)
{
    for (int i = 0; i < 8; i++) {
        int r = swk_entrada(w, idx, e); if (r) return r;
        if (!e->redir) { if (final) *final = idx; return SWK_OK; }
        idx = e->destino;
    }
    return SWK_E_FORMATO;
}
static int empieza(const uint8_t *s, uint32_t sn, const uint8_t *p, uint32_t pn) { if (sn < pn) return 0; for (uint32_t i = 0; i < pn; i++) if (s[i] != p[i]) return 0; return 1; }
int swk_busca_titulos(const struct swk *w, const char *q, uint32_t *idx, int max)
{
    char pq[256]; zim_pliega(q, pq, sizeof pq);
    uint32_t kn = slen(pq); if (!kn || max <= 0) return 0;
    if (kn > SWK_CLAVE) kn = SWK_CLAVE;
    const uint8_t *k = (const uint8_t *)pq;
    struct pag *P = (struct pag *)kmalloc(sizeof *P); if (!P) return 0;
    uint32_t p; int n = 0;
    if (pag_busca(w, SWK_F_TPAG, w->tidx, w->pag_titulos, k, kn, P, &p) == SWK_OK) {
        for (int pags = 0; pags < 4 && n < max; pags++) {
            const uint8_t *rk; uint32_t rn, e; int fin = 0;
            while (n < max && pag_sig(w, P, &rk, &rn, &e)) {
                if (swk_cmp_clave(rk, rn, k, kn) < 0) continue;
                if (!empieza(rk, rn, k, kn)) { fin = 1; break; }
                int ya = 0; for (int j = 0; j < n; j++) if (idx[j] == e) ya = 1;
                if (!ya) idx[n++] = e;
            }
            if (fin || n >= max || ++p >= w->pag_titulos || pag_lee(w, SWK_F_TPAG, p, P)) break;
        }
    }
    kfree(P);
    return n;
}
int swk_al_azar(const struct swk *w, uint32_t azar, uint32_t *idx)
{
    if (!w->pag_titulos) return SWK_E_NO;
    struct pag *P = (struct pag *)kmalloc(sizeof *P); if (!P) return SWK_E_MEM;
    int r = SWK_E_NO;
    for (int t = 0; t < 8 && r; t++) {
        uint32_t p = (azar + (uint32_t)t * 2654435761u) % w->pag_titulos;
        if (pag_lee(w, SWK_F_TPAG, p, P) || !P->n) continue;
        uint32_t want = (azar / w->pag_titulos + (uint32_t)t) % P->n, i = 0;
        const uint8_t *rk; uint32_t rn, e;
        while (pag_sig(w, P, &rk, &rn, &e)) {
            if (i++ < want) continue;
            struct zim_ent en; uint32_t fin;
            if (swk_resuelve(w, e, &en, &fin) == SWK_OK && zim_es_articulo(&w->z, &en) && fin != w->principal) { *idx = fin; r = SWK_OK; }
            break;
        }
    }
    kfree(P);
    return r;
}
int swk_blq(const struct swk *w, uint32_t b, struct swk_blq *o)
{
    if (b >= w->bloques) return SWK_E_FORMATO;
    uint8_t d[SWK_BLQ]; if (lee(w, SWK_F_BLQ, (uint64_t)b * SWK_BLQ, d, SWK_BLQ)) return SWK_E_LEER;
    o->fich = swk_le16(d); o->comp = d[2]; o->desp = swk_le32(d + 4); o->clen = swk_le32(d + 8); o->ulen = swk_le32(d + 12);
    if (o->fich >= w->ficheros || o->comp > SWK_C_DEFLATE || o->ulen > SWK_BLOQUE_MAX || o->clen > SWK_BLOQUE_MAX + (SWK_BLOQUE_MAX >> 4) ||
        (uint64_t)o->desp + o->clen > SWK_FICH || (o->comp == SWK_C_NADA && o->clen != o->ulen)) return SWK_E_FORMATO;
    return SWK_OK;
}
int swk_trozo(const struct swk_ficha *f, const struct swk_blq *b, uint32_t *ini, uint32_t *largo)
{
    if (f->tipo != SWK_T_DATOS || (uint64_t)f->desp + f->tam > b->ulen) return SWK_E_FORMATO;
    *ini = f->desp; *largo = f->tam; return SWK_OK;
}
