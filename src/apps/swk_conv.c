/* SOMA_528_WIKI_SWK: conversion ZIM -> SOMA Wiki (ver swk_conv.h y swk.h). Sin dependencias del nucleo: memoria con kmalloc/kfree,
 * todo lo demas por las funciones de struct swk_conv_io. La ZIM se lee con zim.c (con limites) y lo que sale de ella se trata
 * como datos: solo se copia, se comprime con DEFLATE (arc_deflate.c) y se ordena. */
#include <stddef.h>
#include "swk_conv.h"
#include "swk.h"
#include "arc_deflate.h"

void *kmalloc(size_t n);
void kfree(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);

static uint32_t slen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static int prefijo(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static int contiene(const char *s, const char *p) { for (; *s; s++) if (prefijo(s, p)) return 1; return 0; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
/* hace sitio para `need` elementos en *p (cap en elementos) */
static int crece(void **p, uint64_t *cap, uint64_t need, uint32_t elem)
{
    if (need <= *cap) return 1;
    uint64_t nc = *cap ? *cap : 1024; while (nc < need) nc *= 2;
    if (nc * elem > (uint64_t)0x7FFFFFFF * 8u) return 0;
    void *q = kmalloc((size_t)(nc * elem)); if (!q) return 0;
    if (*p) { memcpy(q, *p, (size_t)(*cap * elem)); kfree(*p); }
    *p = q; *cap = nc; return 1;
}

/* ---------------------------------------------------------------- salida con un bufer por archivo */
#define NSAL 10
#define SAL_BUF (64u << 10)
struct conv;
struct sal { uint8_t *b; uint32_t n; int fich, abierto; };
struct ent { uint32_t cluster, blob, destino, bloque, desp, tam, nom; uint16_t mime; uint8_t ns, tipo, texto, pad; };
struct tit { uint32_t ent, k; uint16_t kn; };
struct acum { uint8_t *p; uint32_t n, cap, lim; int deflate; uint32_t *ents; uint32_t ne, ecap; };
struct conv {
    const struct swk_conv_io *io; int err;
    struct sal s[NSAL];
    struct ent *E; uint32_t NE;
    char *NOM; uint64_t nom_n, nom_cap;
    int fich; uint64_t dat_n; uint32_t nblq; uint64_t bin, bout;
    struct adef *def; uint8_t *dbuf; uint64_t dcap; uint32_t dn;
    /* paginas */
    uint8_t pag[SWK_PAG]; uint32_t ppos, pn, ptot; uint8_t ult[SWK_CLAVE + 1]; uint32_t ultn; int hay, fpag, fidx;
};
static int sal_slot(struct conv *C, int fich)
{
    int i = fich >= SWK_F_DATOS ? NSAL - 1 : fich;
    if (i < 0 || i >= NSAL) return -1;
    if (C->s[i].abierto && C->s[i].fich == fich) return i;
    if (C->s[i].abierto) return -1;
    if (!C->s[i].b) { C->s[i].b = (uint8_t *)kmalloc(SAL_BUF); if (!C->s[i].b) { C->err = SWKC_E_MEM; return -1; } }
    if (C->io->abre(C->io->ctx, fich)) { C->err = SWKC_E_ESCRIBIR; return -1; }
    C->s[i].fich = fich; C->s[i].abierto = 1; C->s[i].n = 0;
    return i;
}
static void sal_vacia(struct conv *C, int i)
{
    struct sal *S = &C->s[i];
    if (S->n && !C->err && C->io->escribe(C->io->ctx, S->fich, S->b, S->n)) C->err = SWKC_E_ESCRIBIR;
    S->n = 0;
}
static void sal_pon(struct conv *C, int fich, const void *p, uint32_t n)
{
    if (C->err) return;
    int i = sal_slot(C, fich); if (i < 0) { if (!C->err) C->err = SWKC_E_ESCRIBIR; return; }
    struct sal *S = &C->s[i]; const uint8_t *q = (const uint8_t *)p;
    while (n && !C->err) {
        uint32_t k = SAL_BUF - S->n; if (k > n) k = n;
        memcpy(S->b + S->n, q, k); S->n += k; q += k; n -= k;
        if (S->n == SAL_BUF) sal_vacia(C, i);
    }
}
static void sal_cierra(struct conv *C, int fich)
{
    int i = fich >= SWK_F_DATOS ? NSAL - 1 : fich;
    if (i < 0 || i >= NSAL || !C->s[i].abierto || C->s[i].fich != fich) return;
    sal_vacia(C, i);
    if (C->io->cierra(C->io->ctx, fich) && !C->err) C->err = SWKC_E_ESCRIBIR;
    C->s[i].abierto = 0;
}

/* ---------------------------------------------------------------- paginas ordenadas */
static void pag_ini(struct conv *C, int fpag, int fidx) { C->fpag = fpag; C->fidx = fidx; C->ppos = 2; C->pn = 0; C->ptot = 0; C->hay = 0; C->ultn = 0; }
static void pag_vacia(struct conv *C)
{
    if (!C->pn) return;
    swk_pon16(C->pag, (uint16_t)C->pn); memset(C->pag + C->ppos, 0, SWK_PAG - C->ppos);
    sal_pon(C, C->fpag, C->pag, SWK_PAG); C->ptot++; C->pn = 0; C->ppos = 2;
}
static void pag_pon(struct conv *C, const uint8_t *k, uint32_t kn, uint32_t ent)
{
    if (kn > SWK_CLAVE) kn = SWK_CLAVE;
    if (C->hay && swk_cmp_clave(k, kn, C->ult, C->ultn) < 0) return;            /* fuera de orden: no puede pasar con una ZIM bien hecha */
    memcpy(C->ult, k, kn); C->ultn = kn; C->hay = 1;
    if (C->ppos + 1 + kn + 4 > SWK_PAG) pag_vacia(C);
    if (C->pn == 0) { uint8_t e[SWK_IDX]; memset(e, 0, sizeof e); uint32_t c = kn < SWK_IDX - 1 ? kn : SWK_IDX - 1; e[0] = (uint8_t)c; memcpy(e + 1, k, c); sal_pon(C, C->fidx, e, SWK_IDX); }
    C->pag[C->ppos] = (uint8_t)kn; memcpy(C->pag + C->ppos + 1, k, kn); swk_pon32(C->pag + C->ppos + 1 + kn, ent);
    C->ppos += 1 + kn + 4; C->pn++;
}
static uint32_t pag_fin(struct conv *C) { pag_vacia(C); sal_cierra(C, C->fpag); sal_cierra(C, C->fidx); return C->ptot; }

/* ceder la CPU a mitad de un trabajo largo (fase 0: sin cambiar el progreso) */
static void cede(struct conv *C) { if (C->io->progreso && C->io->progreso(C->io->ctx, 0, 0, 0) && !C->err) C->err = SWKC_E_CANCELADO; }

/* ---------------------------------------------------------------- bloques de datos */
static int emite(void *ctx, const uint8_t *p, uint32_t n)
{
    struct conv *C = (struct conv *)ctx;
    if (!crece((void **)&C->dbuf, &C->dcap, (uint64_t)C->dn + n, 1)) return -1;
    memcpy(C->dbuf + C->dn, p, n); C->dn += n; return 0;
}
static uint32_t escribe_bloque(struct conv *C, const uint8_t *d, uint32_t n, int deflate)
{
    const uint8_t *sal = d; uint32_t sn = n; int comp = SWK_C_NADA;
    if (deflate && n > 64) {
        C->dn = 0; adef_ini(C->def, C->io->nivel > 0 ? C->io->nivel : 6, emite, C);
        int ok = 1;
        for (uint32_t o = 0; o < n && ok; o += 16384u) { uint32_t q = n - o < 16384u ? n - o : 16384u; ok = adef_escribe(C->def, d + o, q) == 0; cede(C); }   /* a trozos: cede entre uno y otro */
        if (ok && adef_fin(C->def) == 0 && C->dn < n) { sal = C->dbuf; sn = C->dn; comp = SWK_C_DEFLATE; }
    }
    if (C->fich < 0 || C->dat_n + sn > SWK_FICH) {
        if (C->fich >= 0) sal_cierra(C, SWK_F_DATOS + C->fich);
        C->fich++; C->dat_n = 0;
        if (C->fich >= 900) { C->err = SWKC_E_GRANDE; return 0; }
    }
    uint8_t r[SWK_BLQ]; memset(r, 0, sizeof r);
    swk_pon16(r, (uint16_t)C->fich); r[2] = (uint8_t)comp; swk_pon32(r + 4, (uint32_t)C->dat_n); swk_pon32(r + 8, sn); swk_pon32(r + 12, n);
    sal_pon(C, SWK_F_BLQ, r, SWK_BLQ); sal_pon(C, SWK_F_DATOS + C->fich, sal, sn);
    C->dat_n += sn; C->bout += sn;
    return C->nblq++;
}
static void acum_vacia(struct conv *C, struct acum *A)
{
    if (!A->ne || C->err) { A->n = A->ne = 0; return; }
    uint32_t b = escribe_bloque(C, A->p, A->n, A->deflate);
    for (uint32_t i = 0; i < A->ne; i++) C->E[A->ents[i]].bloque = b;
    A->n = 0; A->ne = 0;
}
static void acum_pon(struct conv *C, struct acum *A, uint32_t ent, const uint8_t *d, uint32_t n)
{
    if (A->n && A->n + n > A->lim) acum_vacia(C, A);
    uint64_t cap = A->cap, ecap = A->ecap;
    if (!crece((void **)&A->p, &cap, (uint64_t)A->n + n, 1) || !crece((void **)&A->ents, &ecap, (uint64_t)A->ne + 1, 4)) { C->err = SWKC_E_MEM; return; }
    A->cap = (uint32_t)cap; A->ecap = (uint32_t)ecap;
    C->E[ent].desp = A->n; C->E[ent].tam = n; memcpy(A->p + A->n, d, n); A->n += n; A->ents[A->ne++] = ent;
    C->bin += n;
    if (A->n >= A->lim) acum_vacia(C, A);
}

/* ---------------------------------------------------------------- ordenar (por monticulo: sin recursion ni memoria extra) */
static int menor_cl(const struct conv *C, uint32_t a, uint32_t b)
{
    const struct ent *x = &C->E[a], *y = &C->E[b];
    return x->cluster != y->cluster ? x->cluster < y->cluster : x->blob < y->blob;
}
static void hunde_cl(const struct conv *C, uint32_t *v, uint32_t i, uint32_t n)
{
    for (;;) { uint32_t m = i, l = 2 * i + 1, r = l + 1;
        if (l < n && menor_cl(C, v[m], v[l])) m = l;
        if (r < n && menor_cl(C, v[m], v[r])) m = r;
        if (m == i) return;
        uint32_t t = v[i]; v[i] = v[m]; v[m] = t; i = m; }
}
static void cede(struct conv *C);
static void ordena_cl(struct conv *C, uint32_t *v, uint32_t n)
{
    if (n < 2) return;
    for (uint32_t i = n / 2; i-- > 0;) { hunde_cl(C, v, i, n); if ((i & 8191) == 0) cede(C); }
    for (uint32_t e = n - 1; e > 0; e--) { uint32_t t = v[0]; v[0] = v[e]; v[e] = t; hunde_cl(C, v, 0, e); if ((e & 8191) == 0) cede(C); }
}
static int menor_tit(const char *TK, const struct tit *x, const struct tit *y)
{
    int c = swk_cmp_clave((const uint8_t *)TK + x->k, x->kn, (const uint8_t *)TK + y->k, y->kn);
    return c ? c < 0 : x->ent < y->ent;
}
static void hunde_tit(const char *TK, struct tit *v, uint32_t i, uint32_t n)
{
    for (;;) { uint32_t m = i, l = 2 * i + 1, r = l + 1;
        if (l < n && menor_tit(TK, &v[m], &v[l])) m = l;
        if (r < n && menor_tit(TK, &v[m], &v[r])) m = r;
        if (m == i) return;
        struct tit t = v[i]; v[i] = v[m]; v[m] = t; i = m; }
}
static void ordena_tit(struct conv *C, const char *TK, struct tit *v, uint32_t n)
{
    if (n < 2) return;
    for (uint32_t i = n / 2; i-- > 0;) { hunde_tit(TK, v, i, n); if ((i & 8191) == 0) cede(C); }
    for (uint32_t e = n - 1; e > 0; e--) { struct tit t = v[0]; v[0] = v[e]; v[e] = t; hunde_tit(TK, v, 0, e); if ((e & 8191) == 0) cede(C); }
}
static int es_texto(const char *m) { return prefijo(m, "text/") || contiene(m, "javascript") || contiene(m, "json") || contiene(m, "xml") || prefijo(m, "image/svg"); }

const char *swk_conv_error(int e)
{
    switch (e) {
    case SWKC_OK: return "bien";
    case SWKC_E_ZIM: return "no es una ZIM valida";
    case SWKC_E_MEM: return "no hay memoria suficiente";
    case SWKC_E_ESCRIBIR: return "no se pudo escribir (disco lleno?)";
    case SWKC_E_CANCELADO: return "cancelado";
    case SWKC_E_GRANDE: return "demasiado grande para el formato";
    default: return "error";
    }
}

static int avisa(struct conv *C, int fase, uint64_t h, uint64_t t)
{
    if (C->io->progreso && C->io->progreso(C->io->ctx, fase, h, t)) { if (!C->err) C->err = SWKC_E_CANCELADO; return 1; }
    return 0;
}
static int convierte(struct conv *C, struct swk_conv_res *res)
{
    const struct swk_conv_io *io = C->io; struct zim z;
    if (zim_abre(&z, io->lee_zim, io->ctx, io->tam_zim) != ZIM_OK) return SWKC_E_ZIM;
    char nsart = z.nuevo ? 'C' : 'A';
    /* 1. fichas y nombres */
    C->NE = z.entradas;
    C->E = (struct ent *)kmalloc((size_t)(C->NE ? C->NE : 1) * sizeof *C->E); if (!C->E) return SWKC_E_MEM;
    memset(C->E, 0, (size_t)(C->NE ? C->NE : 1) * sizeof *C->E);
    struct zim_ent *e = (struct zim_ent *)kmalloc(sizeof *e); if (!e) return SWKC_E_MEM;
    for (uint32_t i = 0; i < C->NE && !C->err; i++) {
        struct ent *x = &C->E[i];
        const char *ru = "", *ti = "";
        if (zim_entrada(&z, i, e) != ZIM_OK) x->tipo = SWK_T_NADA;
        else {
            x->ns = (uint8_t)e->ns; x->mime = e->redir ? 0 : e->mime; x->cluster = e->cluster; x->blob = e->blob; x->destino = e->destino;
            ru = e->ruta; ti = igual(e->titulo, e->ruta) ? "" : e->titulo;
            if (e->redir) x->tipo = e->destino < C->NE ? SWK_T_REDIR : SWK_T_NADA;
            else {
                const char *m = zim_mime(&z, e->mime);
                int fuera = e->ns == 'X' || (io->sin_imagenes && prefijo(m, "image/")) || e->cluster >= z.clusters;
                x->tipo = fuera ? SWK_T_NADA : SWK_T_DATOS; x->texto = (uint8_t)es_texto(m);
            }
        }
        uint32_t la = slen(ru) + 1, lb = slen(ti) + 1;
        if (C->nom_n + la + lb > 0xFFFFFFFFull) { kfree(e); return SWKC_E_GRANDE; }
        if (!crece((void **)&C->NOM, &C->nom_cap, C->nom_n + la + lb, 1)) { kfree(e); return SWKC_E_MEM; }
        x->nom = (uint32_t)C->nom_n; memcpy(C->NOM + C->nom_n, ru, la); C->nom_n += la; memcpy(C->NOM + C->nom_n, ti, lb); C->nom_n += lb;
        if ((i & 255) == 0 && avisa(C, 1, i, C->NE)) break;
    }
    kfree(e);
    if (C->err) return C->err;
    /* 2. datos, cluster a cluster */
    uint32_t *ord = (uint32_t *)kmalloc((size_t)(C->NE ? C->NE : 1) * 4u), nord = 0; if (!ord) return SWKC_E_MEM;
    for (uint32_t i = 0; i < C->NE; i++) if (C->E[i].tipo == SWK_T_DATOS) ord[nord++] = i;
    ordena_cl(C, ord, nord);
    C->def = (struct adef *)kmalloc(sizeof *C->def); if (!C->def) { kfree(ord); return SWKC_E_MEM; }
    struct acum T, B; memset(&T, 0, sizeof T); memset(&B, 0, sizeof B); T.lim = SWK_TEXTO; T.deflate = 1; B.lim = 256u << 10;
    uint8_t *cin = 0, *cdat = 0; uint64_t cin_cap = 0; uint32_t cdat_n = 0; int cdat_k = 0;      /* cdat_k: 1 = cdat es de kmalloc aparte */
    uint32_t ccur = 0xFFFFFFFFu; int cext = 0, cok = 0;
    char titulo[96], fecha[16], idioma[16]; titulo[0] = fecha[0] = idioma[0] = 0;
    for (uint32_t k = 0; k < nord && !C->err; k++) {
        uint32_t i = ord[k]; struct ent *x = &C->E[i];
        if (x->cluster != ccur) {
            ccur = x->cluster; cok = 0;
            if (cdat_k && cdat) kfree(cdat);
            cdat = 0; cdat_k = 0;
            uint64_t off; uint32_t tam; int comp;
            if (zim_cluster(&z, ccur, &off, &tam, &comp, &cext) == ZIM_OK && crece((void **)&cin, &cin_cap, tam, 1) && io->lee_zim(io->ctx, off, cin, tam) == (int)tam) {
                if (comp == 0 || comp == 1) { cdat = cin; cdat_n = tam; cok = 1; }
                else if (comp == 5) { uint8_t *o = 0; int64_t r = io->zstd(io->ctx, cin, tam, &o); if (r >= 0 && o) { cdat = o; cdat_n = (uint32_t)r; cdat_k = 1; cok = 1; } else if (o) kfree(o); }
                else if (comp == 4) res->xz++;
            }
            if (avisa(C, 2, k, nord)) break;
        }
        uint32_t ini, lar;
        if (!cok || zim_blob(cdat, cdat_n, cext, x->blob, &ini, &lar) != ZIM_OK || lar > SWK_BLOQUE_MAX) { x->tipo = SWK_T_NADA; res->sin_datos++; continue; }
        if (x->ns == 'M') {
            const char *ru = C->NOM + x->nom; char *d = 0; uint32_t cap = 0;
            if (igual(ru, "Title")) { d = titulo; cap = sizeof titulo; } else if (igual(ru, "Date")) { d = fecha; cap = sizeof fecha; } else if (igual(ru, "Language")) { d = idioma; cap = sizeof idioma; }
            if (d) { uint32_t q = lar < cap - 1 ? lar : cap - 1; memcpy(d, cdat + ini, q); d[q] = 0; for (uint32_t j = 0; j < q; j++) if ((uint8_t)d[j] < 0x20) d[j] = ' '; }
        }
        acum_pon(C, x->texto ? &T : &B, i, cdat + ini, lar);
    }
    acum_vacia(C, &T); acum_vacia(C, &B);
    if (cdat_k && cdat) kfree(cdat);
    if (cin) kfree(cin);
    if (T.p) kfree(T.p);
    if (T.ents) kfree(T.ents);
    if (B.p) kfree(B.p);
    if (B.ents) kfree(B.ents);
    kfree(ord);
    if (C->err) return C->err;
    sal_cierra(C, SWK_F_BLQ); if (C->fich >= 0) sal_cierra(C, SWK_F_DATOS + C->fich);
    if (C->nblq == 0) { sal_pon(C, SWK_F_BLQ, "", 0); sal_cierra(C, SWK_F_BLQ); }
    avisa(C, 3, 0, 4);
    /* 3. entradas.dat y nombres.dat */
    sal_pon(C, SWK_F_NOM, C->NOM, 0);
    for (uint64_t o = 0; o < C->nom_n && !C->err; o += 1u << 20) { uint64_t q = C->nom_n - o; if (q > (1u << 20)) q = 1u << 20; sal_pon(C, SWK_F_NOM, C->NOM + o, (uint32_t)q); }
    sal_cierra(C, SWK_F_NOM);
    for (uint32_t i = 0; i < C->NE && !C->err; i++) {
        uint8_t r[SWK_ENT]; memset(r, 0, sizeof r); const struct ent *x = &C->E[i];
        if (x->tipo == SWK_T_DATOS) { swk_pon32(r, x->bloque); swk_pon32(r + 4, x->desp); swk_pon32(r + 8, x->tam); }
        if (x->tipo == SWK_T_REDIR) swk_pon32(r + 12, x->destino);
        swk_pon32(r + 16, x->nom); swk_pon16(r + 20, x->mime); r[22] = x->ns; r[23] = x->tipo;
        sal_pon(C, SWK_F_ENT, r, SWK_ENT);
        if ((i & 16383) == 0) cede(C);
    }
    sal_cierra(C, SWK_F_ENT);
    if (avisa(C, 3, 1, 4)) return C->err;
    /* 4. rutas (la ZIM ya esta ordenada por espacio de nombres y ruta) */
    pag_ini(C, SWK_F_RPAG, SWK_F_RIDX);
    for (uint32_t i = 0; i < C->NE && !C->err; i++) {
        if (C->E[i].ns == 'X' || !C->E[i].ns) continue;
        const char *r = C->NOM + C->E[i].nom; uint8_t kk[SWK_CLAVE + 1]; uint32_t kn = 0; kk[kn++] = C->E[i].ns;
        while (*r && kn < SWK_CLAVE) kk[kn++] = (uint8_t)*r++;
        if (*r) continue;                                                /* ruta demasiado larga: no se puede buscar */
        pag_pon(C, kk, kn, i);
        if ((i & 16383) == 0) cede(C);
    }
    uint32_t prut = pag_fin(C);
    if (avisa(C, 3, 2, 4)) return C->err;
    /* 5. titulos: articulos y redirecciones a articulos, por titulo plegado */
    struct tit *TT = (struct tit *)kmalloc((size_t)(C->NE ? C->NE : 1) * sizeof *TT); if (!TT) return SWKC_E_MEM;
    char *TK = 0; uint64_t tk_n = 0, tk_cap = 0; uint32_t nt = 0; char pl[256];
    for (uint32_t i = 0; i < C->NE; i++) {
        const struct ent *x = &C->E[i];
        if (x->ns != (uint8_t)nsart || x->tipo == SWK_T_NADA) continue;
        uint32_t f = i; int saltos = 0; while (C->E[f].tipo == SWK_T_REDIR && saltos++ < 8) f = C->E[f].destino;
        if (C->E[f].tipo != SWK_T_DATOS || C->E[f].ns != (uint8_t)nsart || !prefijo(zim_mime(&z, C->E[f].mime), "text/html")) continue;
        const char *ru = C->NOM + x->nom, *ti = ru + slen(ru) + 1; if (!*ti) ti = ru;
        zim_pliega(ti, pl, sizeof pl);
        uint32_t kn = slen(pl); if (!kn) continue;
        if (kn > SWK_CLAVE) kn = SWK_CLAVE;
        if (tk_n + kn > 0xFFFFFFFFull || !crece((void **)&TK, &tk_cap, tk_n + kn, 1)) { kfree(TT); if (TK) kfree(TK); return SWKC_E_MEM; }
        memcpy(TK + tk_n, pl, kn); TT[nt].ent = i; TT[nt].k = (uint32_t)tk_n; TT[nt].kn = (uint16_t)kn; tk_n += kn; nt++;
        if ((i & 16383) == 0) cede(C);
    }
    ordena_tit(C, TK, TT, nt);
    pag_ini(C, SWK_F_TPAG, SWK_F_TIDX);
    for (uint32_t i = 0; i < nt && !C->err; i++) { pag_pon(C, (const uint8_t *)TK + TT[i].k, TT[i].kn, TT[i].ent); if ((i & 16383) == 0) cede(C); }
    uint32_t ptit = pag_fin(C);
    kfree(TT); if (TK) kfree(TK);
    if (avisa(C, 3, 3, 4)) return C->err;
    /* 6. la cabecera, la ultima: sin ella la carpeta no se abre (una conversion a medias no se toma por buena) */
    uint8_t *h = (uint8_t *)kmalloc(SWK_CAB); if (!h) return SWKC_E_MEM;
    memset(h, 0, SWK_CAB);
    for (int i = 0; i < 8; i++) h[i] = (uint8_t)SWK_MAGIA[i];
    swk_pon32(h + 8, SWK_VERSION); swk_pon32(h + 12, C->NE);
    swk_pon32(h + 16, z.principal < C->NE ? z.principal : 0xFFFFFFFFu); swk_pon32(h + 20, C->nblq); swk_pon32(h + 24, (uint32_t)(C->fich + 1));
    swk_pon32(h + 28, prut); swk_pon32(h + 32, ptit); swk_pon32(h + 36, nt); h[40] = (uint8_t)z.nuevo; h[41] = (uint8_t)z.nmime;
    memcpy(h + 44, titulo, slen(titulo)); memcpy(h + 140, fecha, slen(fecha)); memcpy(h + 156, idioma, slen(idioma));
    if (io->fuente) { uint32_t l = slen(io->fuente); if (l > 127) l = 127; memcpy(h + 172, io->fuente, l); }
    for (int i = 0; i < z.nmime && i < 32; i++) { uint32_t l = slen(z.mime[i]); if (l > 47) l = 47; memcpy(h + 512 + i * 48, z.mime[i], l); }
    sal_pon(C, SWK_F_CAB, h, SWK_CAB); sal_cierra(C, SWK_F_CAB); kfree(h);
    res->entradas = C->NE; res->titulos = nt; res->bloques = C->nblq; res->ficheros = (uint32_t)(C->fich + 1); res->bytes_in = C->bin; res->bytes_out = C->bout;
    avisa(C, 3, 4, 4);
    return C->err;
}
int swk_convierte(const struct swk_conv_io *io, struct swk_conv_res *res)
{
    struct conv *C = (struct conv *)kmalloc(sizeof *C); if (!C) return SWKC_E_MEM;
    memset(C, 0, sizeof *C); memset(res, 0, sizeof *res);
    C->io = io; C->fich = -1;
    int r = convierte(C, res);
    if (!r && C->err) r = C->err;
    for (int i = 0; i < NSAL; i++) { if (C->s[i].abierto) { if (!r) sal_vacia(C, i); io->cierra(io->ctx, C->s[i].fich); } if (C->s[i].b) kfree(C->s[i].b); }
    if (C->E) kfree(C->E);
    if (C->NOM) kfree(C->NOM);
    if (C->def) kfree(C->def);
    if (C->dbuf) kfree(C->dbuf);
    kfree(C);
    return r;
}
