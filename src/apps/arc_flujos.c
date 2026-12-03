/* SOMA_461_FORMATOS: ver arc_flujos.h */
#include "arc_flujos.h"
#include "tlscrypto.h"

static void cpy(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void mov(uint8_t *d, const uint8_t *s, uint32_t n) { if (d < s) { while (n--) *d++ = *s++; } else { d += n; s += n; while (n--) *--d = *--s; } }
static void zero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }
static void scpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t r64(const uint8_t *p) { return (uint64_t)r32(p) | ((uint64_t)r32(p + 4) << 32); }
static uint32_t mn(uint64_t a, uint64_t b) { return (uint32_t)(a < b ? a : b); }

int arc_et_lee_todo(struct arc_et *e, uint8_t *b, uint32_t n)
{
    uint32_t o = 0;
    while (o < n) {
        int k = e->lee(e, b + o, n - o);
        if (k < 0) return k;
        if (k == 0) break;
        o += (uint32_t)k;
    }
    return (int)o;
}
void arc_et_cierra(struct arc_et *e)
{
    while (e) { struct arc_et *a = e->arriba; e->cierra(e); e = a; }
}
int arc_et_salta(struct arc_et *e, uint64_t n)
{
    uint8_t b[4096];
    while (n) { int k = e->lee(e, b, mn(n, sizeof b)); if (k < 0) return k; if (!k) return ARC_E_CORTADO; n -= (uint32_t)k; }
    return ARC_OK;
}
static void aviso(struct arc_et *e, const char *m) { if (!e->aviso[0]) scpy(e->aviso, m, sizeof e->aviso); }
static int avisa(const struct arc_io *io, uint64_t n) { return (io->prog && io->prog(io->pctx, n)) ? ARC_E_CANCELA : ARC_OK; }

/* ================================================================ un trozo del archivo */
struct et_rango { struct arc_et b; uint64_t off, len, pos; };
static int rango_lee(struct arc_et *e, uint8_t *b, uint32_t n)
{
    struct et_rango *r = (struct et_rango *)e;
    if (r->pos >= r->len) return 0;
    uint32_t k = mn(n, r->len - r->pos);
    if (r->off + r->pos > e->io->tam || k > e->io->tam - (r->off + r->pos)) return ARC_E_CORTADO;
    int q = e->io->lee(e->io->lctx, r->off + r->pos, b, k);
    if (q != (int)k) return ARC_E_LEER;
    r->pos += k;
    if (avisa(e->io, k)) return ARC_E_CANCELA;
    return (int)k;
}
static void libre(struct arc_et *e) { arc_free(e); }
struct arc_et *arc_et_rango(const struct arc_io *io, uint64_t off, uint64_t len)
{
    struct et_rango *r = (struct et_rango *)arc_alloc(sizeof *r);
    if (!r) return 0;
    zero(r, sizeof *r);
    r->b.lee = rango_lee; r->b.cierra = libre; r->b.io = io;
    r->off = off; r->len = len;
    return &r->b;
}

/* ================================================================ descomprimir (LZMA, LZMA2, bzip2, zstd) */
struct et_vdec {
    struct arc_et b;
    struct arc_vest *v;
    uint8_t *inb; uint32_t incap, have, ini; int fin_in;
    uint8_t *buf; uint32_t bufcap, W, hist, op, on, salida;
    int acabado, err;
    uint64_t total, tam;
    void *trabajo;
    /* SOMA_462_RAR: los filtros de RAR se aplican aqui, a la salida (la historia se queda sin filtrar) */
    int rar;                                    /* 0, 5 (RAR 5) o 3 (RAR 2.9-4.x) */
    struct ard_filtro *fq; uint32_t nfq, cfq, fq0;
    uint8_t *fb, *fd; uint32_t fcap, fcol;      /* el bloque que se esta juntando, y la salida de Delta/RGB/audio */
    const uint8_t *fsal; uint32_t fsp, fsn;     /* lo ya filtrado que falta por servir */
    uint64_t fpos;                              /* donde va (en el archivo) el siguiente byte sin filtrar */
};
static void vdec_cierra(struct arc_et *e)
{
    struct et_vdec *d = (struct et_vdec *)e;
    if (d->v) arc_free(d->v);
    if (d->inb) arc_free(d->inb);
    if (d->buf) arc_free(d->buf);
    if (d->trabajo) arc_free(d->trabajo);
    if (d->fq) arc_free(d->fq);
    if (d->fb) arc_free(d->fb);
    if (d->fd) arc_free(d->fd);
    arc_free(d);
}
/* SOMA_462_RAR: los filtros que ha anotado el descompresor, a la cola; y la memoria del modelo PPMd, si la pide */
static int vdec_rar_recoge(struct et_vdec *d, int *algo)
{
    struct ard_filtro t[ARD_NFIL];
    uint32_t k = arc_vdec_filtros(d->v, t, ARD_NFIL);
    *algo = 0;
    if (k) {
        if (d->fq0 && d->fq0 == d->nfq) d->nfq = d->fq0 = 0;
        if (d->nfq + k > d->cfq) {
            if (d->fq0) { for (uint32_t i = d->fq0; i < d->nfq; i++) d->fq[i - d->fq0] = d->fq[i]; d->nfq -= d->fq0; d->fq0 = 0; }
            if (d->nfq + k > d->cfq) {
                uint32_t nc = d->cfq ? d->cfq * 2 : 64;
                if (nc > 8192) return ARC_E_FORMATO;                    /* demasiados filtros pendientes */
                struct ard_filtro *nq = (struct ard_filtro *)arc_alloc(nc * (uint32_t)sizeof *nq);
                if (!nq) return ARC_E_MEMORIA;
                for (uint32_t i = 0; i < d->nfq; i++) nq[i] = d->fq[i];
                if (d->fq) arc_free(d->fq);
                d->fq = nq; d->cfq = nc;
            }
        }
        for (uint32_t i = 0; i < k; i++) {
            if (d->rar == 3 && t[i].len >= 0x40000u) return ARC_E_FORMATO;
            d->fq[d->nfq++] = t[i];
        }
        *algo = 1;
    }
    uint32_t pide = arc_vdec_pide(d->v);
    if (pide) {
        if (pide > AV_EXTRA_MAX) return ARC_E_LIMITE;              /* un modelo PPMd de mas de 40 MiB */
        if (pide > d->v->extra) {
            uint32_t viejo = arc_vdec_tam(d->v), nt = (uint32_t)sizeof(struct arc_vest) + pide;
            uint8_t *nv = (uint8_t *)arc_alloc(nt);
            if (!nv) return ARC_E_MEMORIA;
            zero(nv, nt);
            cpy(nv, d->v, viejo);
            arc_free(d->v);
            d->v = (struct arc_vest *)(void *)nv;
            d->v->extra = pide;
        }
        d->v->pide = 0;
        *algo = 1;
    }
    return 0;
}
static int vdec_llama(struct et_vdec *d, uint32_t cap, uint32_t *u, uint32_t *h)
{
    const struct arc_io *io = d->b.io;
    *u = 0; *h = 0;
    if (!io->vdec) return AV_E_ESTADO;
    return io->vdec(io->vctx, d->v, d->buf, d->hist, cap, d->inb + d->ini, d->have - d->ini, d->fin_in, u, h);
}
static int vdec_produce(struct et_vdec *d)
{
    for (;;) {
        /* lo que queda de historia, al principio */
        uint32_t keep = d->on < d->W ? d->on : d->W;
        if (keep && d->on > keep) mov(d->buf, d->buf + d->on - keep, keep);
        d->hist = keep; d->op = d->on = keep;
        if (!d->fin_in && d->have - d->ini < d->incap / 2) {
            if (d->ini) { mov(d->inb, d->inb + d->ini, d->have - d->ini); d->have -= d->ini; d->ini = 0; }
            int k = arc_et_lee_todo(d->b.arriba, d->inb + d->have, d->incap - d->have);
            if (k < 0) return k;
            if ((uint32_t)k < d->incap - d->have) d->fin_in = 1;
            d->have += (uint32_t)k;
        }
        uint32_t cap = d->hist + d->salida; if (cap > d->bufcap) cap = d->bufcap;
        uint32_t u = 0, h = 0;
        int r = vdec_llama(d, cap, &u, &h), algo = 0;
        if (u > d->have - d->ini || h > cap - d->hist) return ARC_E_FORMATO;      /* lo que diga el servicio se comprueba */
        if (d->rar) { int q = vdec_rar_recoge(d, &algo); if (q) return q; }
        d->ini += u; d->on = d->hist + h; d->total += h;
        if (d->tam != ALZ_TAM_NO && d->total > d->tam) return ARC_E_CRC;
        if (r == AV_FIN) { d->acabado = 1; return (int)h; }
        if (r == AV_E_CORTO) return ARC_E_CORTADO;
        if (r == AV_E_CRC) return ARC_E_CRC;
        if (r < 0) return ARC_E_FORMATO;
        if (h) return (int)h;
        if (algo) continue;
        if (!u) {
            uint32_t nec = arc_vdec_necesita(d->v);
            if (nec && nec > cap - d->hist) {                    /* un bloque de bzip2 que no cabe: se agranda la salida */
                if (nec > (48u << 20)) return ARC_E_LIMITE;
                uint32_t nc = d->W + nec + 4096;
                uint8_t *nb = (uint8_t *)arc_alloc(nc);
                if (!nb) return ARC_E_MEMORIA;
                cpy(nb, d->buf, d->hist);
                arc_free(d->buf); d->buf = nb; d->bufcap = nc; d->salida = nec + 4096;
                d->on = d->hist;
                continue;
            }
            if (d->fin_in) return ARC_E_CORTADO;
            if (d->have - d->ini >= d->incap) return ARC_E_FORMATO;
        }
    }
}
/* SOMA_462_RAR: el bloque de un filtro ya esta entero: se filtra (y en RAR 3, los que van encadenados sobre el mismo bloque) */
static int vdec_filtra(struct et_vdec *d)
{
    struct ard_filtro *f = &d->fq[d->fq0];
    uint64_t ini = f->ini;
    uint32_t len = f->len;
    uint8_t *src = d->fb;
    for (;;) {
        uint8_t *r = arc_rarfil(f, src, d->fd, len, ini, d->rar == 5);
        if (!r) { aviso(&d->b, "un filtro de RAR que no se conoce"); return ARC_E_METODO; }
        d->fq0++;
        if (d->rar != 3 || d->fq0 >= d->nfq || d->fq[d->fq0].ini != ini || d->fq[d->fq0].len != len) { d->fsal = r; break; }
        if (r != d->fb) cpy(d->fb, r, len);
        f = &d->fq[d->fq0];
    }
    d->fsp = 0; d->fsn = len; d->fcol = 0;
    return 0;
}
static int vdec_lee(struct arc_et *e, uint8_t *b, uint32_t n)
{
    struct et_vdec *d = (struct et_vdec *)e;
    if (d->err) return d->err;
    uint32_t o = 0;
    while (o < n) {
        if (d->fsp < d->fsn) { uint32_t k = mn(d->fsn - d->fsp, n - o); cpy(b + o, d->fsal + d->fsp, k); d->fsp += k; o += k; continue; }
        if (d->op < d->on) {
            uint32_t av = d->on - d->op;
            if (d->rar) {
                while (d->fcol == 0 && d->fq0 < d->nfq && (d->fq[d->fq0].len == 0 || d->fq[d->fq0].ini < d->fpos)) d->fq0++;   /* atrasados: fuera */
                if (d->fq0 < d->nfq) {
                    struct ard_filtro *f = &d->fq[d->fq0];
                    if (d->fcol || f->ini == d->fpos) {
                        if (f->len > d->fcap) {
                            if (d->fb) arc_free(d->fb);
                            if (d->fd) arc_free(d->fd);
                            d->fb = (uint8_t *)arc_alloc(f->len); d->fd = (uint8_t *)arc_alloc(f->len);
                            if (!d->fb || !d->fd) { d->fcap = 0; d->err = ARC_E_MEMORIA; return o ? (int)o : d->err; }
                            d->fcap = f->len;
                        }
                        uint32_t k = mn(av, f->len - d->fcol);
                        cpy(d->fb + d->fcol, d->buf + d->op, k);
                        d->fcol += k; d->op += k; d->fpos += k;
                        if (d->fcol == f->len) { int q = vdec_filtra(d); if (q) { d->err = q; return o ? (int)o : q; } }
                        continue;
                    }
                    if (f->ini < d->fpos + av) av = (uint32_t)(f->ini - d->fpos);
                }
            }
            uint32_t k = mn(av, n - o);
            cpy(b + o, d->buf + d->op, k); d->op += k; o += k; d->fpos += k;
            continue;
        }
        if (d->acabado) { if (d->fcol) { d->err = ARC_E_FORMATO; if (!o) return d->err; } break; }
        int r = vdec_produce(d);
        if (r < 0) { d->err = r; if (!o) return r; break; }
    }
    if (!o && d->acabado && d->tam != ALZ_TAM_NO && d->total != d->tam) { d->err = ARC_E_CRC; return d->err; }
    return (int)o;
}
static uint64_t vdec_sobrante(struct arc_et *e) { struct et_vdec *d = (struct et_vdec *)e; return d->have - d->ini; }
static struct arc_et *vdec_crea(struct arc_et *arriba, int tipo, uint32_t props, uint32_t dic, uint64_t tam, int solido, int *err)
{
    const struct arc_io *io = arriba->io;
    uint32_t vmax = io->ventana_max ? io->ventana_max : ARC_VENTANA_MAX;
    uint64_t w = 0;
    if (tipo == AV_LZMA || tipo == AV_LZMA2 || tipo == AV_ZSTD || tipo == AV_RAR5 || tipo == AV_RAR3) {
        w = dic;
        if ((tipo == AV_RAR5 || tipo == AV_RAR3) && w < 0x40000) w = 0x40000;   /* SOMA_462_RAR: como unrar */
        if (!solido && tam != ALZ_TAM_NO && tam < w) w = tam;
        if (w < 4096) w = 4096;
        if (w > vmax) { *err = ARC_E_LIMITE; return 0; }
    }
    struct et_vdec *d = (struct et_vdec *)arc_alloc(sizeof *d);
    if (!d) { *err = ARC_E_MEMORIA; return 0; }
    zero(d, sizeof *d);
    d->b.lee = vdec_lee; d->b.cierra = vdec_cierra; d->b.arriba = arriba; d->b.io = io;
    d->W = (uint32_t)w; d->tam = tam;
    d->salida = (uint32_t)(w / 2 > (4u << 20) ? w / 2 : (4u << 20));
    d->incap = tipo == AV_BZ2 ? (5u << 19) : (512u << 10);
    d->bufcap = d->W + d->salida;
    d->v = (struct arc_vest *)arc_alloc(sizeof *d->v);
    d->inb = (uint8_t *)arc_alloc(d->incap);
    d->buf = (uint8_t *)arc_alloc(d->bufcap);
    if (!d->v || !d->inb || !d->buf) { vdec_cierra(&d->b); *err = ARC_E_MEMORIA; return 0; }
    if (arc_vdec_ini(d->v, tipo, props, dic, (tipo == AV_LZMA || tipo == AV_RAR5 || tipo == AV_RAR3) ? tam : ALZ_TAM_NO)) { vdec_cierra(&d->b); *err = ARC_E_METODO; return 0; }
    d->rar = tipo == AV_RAR5 ? 5 : tipo == AV_RAR3 ? 3 : 0;
    if ((tipo == AV_LZMA && (props >= 225u || props % 9 + (props / 9) % 5 > 4))) { vdec_cierra(&d->b); *err = ARC_E_METODO; return 0; }   /* lc + lp > 4: no */
    *err = 0;
    return &d->b;
}
struct arc_et *arc_et_vdec(struct arc_et *arriba, int tipo, uint32_t props, uint32_t dic, uint64_t tam, int *err)
{
    return vdec_crea(arriba, tipo, props, dic, tam, 0, err);
}
/* SOMA_462_RAR: RAR (5 o 3). solido: la historia se lleva entera (dic) de un archivo al siguiente */
struct arc_et *arc_et_rar(struct arc_et *arriba, int tipo, uint32_t props, uint32_t dic, uint64_t tam, int solido, int *err)
{
    if (tipo != AV_RAR5 && tipo != AV_RAR3) { *err = ARC_E_METODO; return 0; }
    return vdec_crea(arriba, tipo, props, dic, tam, solido, err);
}
/* SOMA_462_RAR: el siguiente archivo de un bloque solido: otra etapa de entrada, el mismo descompresor (y su historia) */
void arc_et_rar_sigue(struct arc_et *e, struct arc_et *arriba, uint64_t tam)
{
    struct et_vdec *d = (struct et_vdec *)e;
    if (d->b.arriba) arc_et_cierra(d->b.arriba);
    d->b.arriba = arriba;
    d->have = d->ini = 0; d->fin_in = 0; d->acabado = 0; d->err = 0;
    d->op = d->on;
    d->total = 0; d->tam = tam;
    d->nfq = d->fq0 = 0; d->fcol = 0; d->fsp = d->fsn = 0; d->fpos = 0;
    d->b.aviso[0] = 0;
    arc_vdec_otro(d->v, tam);
}

/* ================================================================ deflate crudo (para 7z) */
struct et_infla { struct arc_et b; struct ainf *z; uint8_t *inb, *outb; uint32_t have, ini, op, on; int fin_in, acabado, err; };
static void infla_cierra(struct arc_et *e) { struct et_infla *d = (struct et_infla *)e; if (d->z) arc_free(d->z); if (d->inb) arc_free(d->inb); if (d->outb) arc_free(d->outb); arc_free(d); }
static int infla_lee(struct arc_et *e, uint8_t *b, uint32_t n)
{
    struct et_infla *d = (struct et_infla *)e;
    const struct arc_io *io = e->io;
    uint32_t o = 0;
    while (o < n && !d->err) {
        if (d->op < d->on) { uint32_t k = mn(d->on - d->op, n - o); cpy(b + o, d->outb + d->op, k); d->op += k; o += k; continue; }
        if (d->acabado) break;
        if (!d->fin_in && d->have - d->ini < ARC_TROZO) {
            if (d->ini) { mov(d->inb, d->inb + d->ini, d->have - d->ini); d->have -= d->ini; d->ini = 0; }
            int k = arc_et_lee_todo(e->arriba, d->inb + d->have, 2 * ARC_TROZO - d->have);
            if (k < 0) { d->err = k; break; }
            if ((uint32_t)k < 2 * ARC_TROZO - d->have) d->fin_in = 1;
            d->have += (uint32_t)k;
        }
        uint32_t u = 0, h = 0;
        int q = io->infla ? io->infla(io->ictx, d->z, d->inb + d->ini, d->have - d->ini, d->fin_in, d->outb, ARC_SALIDA, &u, &h) : AINF_E_ESTADO;
        if (u > d->have - d->ini || h > ARC_SALIDA) { d->err = ARC_E_FORMATO; break; }
        d->ini += u; d->op = 0; d->on = h;
        if (q == AINF_FIN) d->acabado = 1;
        else if (q < 0) d->err = q == AINF_E_CORTO ? ARC_E_CORTADO : ARC_E_FORMATO;
        else if (!u && !h && (d->fin_in || d->have - d->ini >= 2 * ARC_TROZO)) d->err = d->fin_in ? ARC_E_CORTADO : ARC_E_FORMATO;
    }
    if (!o && d->err) return d->err;
    return (int)o;
}
struct arc_et *arc_et_infla(struct arc_et *arriba)
{
    struct et_infla *d = (struct et_infla *)arc_alloc(sizeof *d);
    if (!d) return 0;
    zero(d, sizeof *d);
    d->b.lee = infla_lee; d->b.cierra = infla_cierra; d->b.arriba = arriba; d->b.io = arriba->io;
    d->z = (struct ainf *)arc_alloc(sizeof *d->z); d->inb = (uint8_t *)arc_alloc(2 * ARC_TROZO); d->outb = (uint8_t *)arc_alloc(ARC_SALIDA);
    if (!d->z || !d->inb || !d->outb) { infla_cierra(&d->b); return 0; }
    ainf_ini(d->z);
    return &d->b;
}

/* ================================================================ filtros (BCJ, Delta) */
#define FBUF 65536u
struct et_filtro { struct arc_et b; struct arc_filtro f; uint8_t *buf; uint32_t n, listos, op; int fin_in; };
static void filtro_cierra(struct arc_et *e) { struct et_filtro *d = (struct et_filtro *)e; if (d->buf) arc_free(d->buf); arc_free(d); }
static int filtro_lee(struct arc_et *e, uint8_t *b, uint32_t n)
{
    struct et_filtro *d = (struct et_filtro *)e;
    uint32_t o = 0;
    while (o < n) {
        if (d->op < d->listos) { uint32_t k = mn(d->listos - d->op, n - o); cpy(b + o, d->buf + d->op, k); d->op += k; o += k; continue; }
        if (d->fin_in && d->listos >= d->n) break;
        /* lo no listo, al principio, y se rellena */
        uint32_t resto = d->n - d->listos;
        mov(d->buf, d->buf + d->listos, resto); d->n = resto; d->listos = 0; d->op = 0;
        if (!d->fin_in) {
            int k = arc_et_lee_todo(e->arriba, d->buf + d->n, FBUF - d->n);
            if (k < 0) return o ? (int)o : k;
            if ((uint32_t)k < FBUF - d->n) d->fin_in = 1;
            d->n += (uint32_t)k;
        }
        d->listos = arc_filtro_aplica(&d->f, d->buf, d->n);
        if (d->fin_in) d->listos = d->n;                         /* al final, lo que queda va tal cual */
    }
    return (int)o;
}
struct arc_et *arc_et_filtro(struct arc_et *arriba, int tipo, uint32_t dist)
{
    struct et_filtro *d = (struct et_filtro *)arc_alloc(sizeof *d);
    if (!d) return 0;
    zero(d, sizeof *d);
    d->b.lee = filtro_lee; d->b.cierra = filtro_cierra; d->b.arriba = arriba; d->b.io = arriba->io;
    d->buf = (uint8_t *)arc_alloc(FBUF);
    if (!d->buf) { arc_free(d); return 0; }
    arc_filtro_ini(&d->f, tipo, 0, dist);
    return &d->b;
}

/* ================================================================ AES-256-CBC (7zAES) */
struct et_aes { struct arc_et b; struct arc_aes a; uint8_t iv[16]; uint8_t buf[4096]; uint32_t n, op; int fin; };
static void aes_cierra(struct arc_et *e) { struct et_aes *d = (struct et_aes *)e; zero(d, sizeof *d); arc_free(d); }
static int aes_lee(struct arc_et *e, uint8_t *b, uint32_t n)
{
    struct et_aes *d = (struct et_aes *)e;
    uint32_t o = 0;
    while (o < n) {
        if (d->op < d->n) { uint32_t k = mn(d->n - d->op, n - o); cpy(b + o, d->buf + d->op, k); d->op += k; o += k; continue; }
        if (d->fin) break;
        int k = arc_et_lee_todo(e->arriba, d->buf, sizeof d->buf);
        if (k < 0) return o ? (int)o : k;
        if ((uint32_t)k < sizeof d->buf) d->fin = 1;
        uint32_t m = (uint32_t)k & ~15u;                          /* 7-Zip rellena hasta 16 */
        for (uint32_t i = 0; i < m; i += 16) {
            uint8_t c[16], p[16];
            cpy(c, d->buf + i, 16);
            arc_aes_descifra(&d->a, c, p);
            for (int j = 0; j < 16; j++) d->buf[i + j] = (uint8_t)(p[j] ^ d->iv[j]);
            cpy(d->iv, c, 16);
        }
        d->n = m; d->op = 0;
    }
    return (int)o;
}
struct arc_et *arc_et_aes(struct arc_et *arriba, const uint8_t clave[32], const uint8_t iv[16])
{
    struct et_aes *d = (struct et_aes *)arc_alloc(sizeof *d);
    if (!d) return 0;
    zero(d, sizeof *d);
    d->b.lee = aes_lee; d->b.cierra = aes_cierra; d->b.arriba = arriba; d->b.io = arriba->io;
    arc_aes_ini(&d->a, clave, 32); cpy(d->iv, iv, 16);
    return &d->b;
}
/* SOMA_462_RAR: AES-128-CBC (RAR 3) */
struct arc_et *arc_et_aes128(struct arc_et *arriba, const uint8_t clave[16], const uint8_t iv[16])
{
    struct et_aes *d = (struct et_aes *)arc_alloc(sizeof *d);
    if (!d) return 0;
    zero(d, sizeof *d);
    d->b.lee = aes_lee; d->b.cierra = aes_cierra; d->b.arriba = arriba; d->b.io = arriba->io;
    arc_aes_ini(&d->a, clave, 16); cpy(d->iv, iv, 16);
    return &d->b;
}

/* ================================================================ los n primeros bytes */
struct et_lim { struct arc_et b; uint64_t quedan; };
static int lim_lee(struct arc_et *e, uint8_t *b, uint32_t n)
{
    struct et_lim *d = (struct et_lim *)e;
    if (!d->quedan) return 0;
    int k = e->arriba->lee(e->arriba, b, mn(n, d->quedan));
    if (k > 0) d->quedan -= (uint32_t)k;
    else if (k == 0) return ARC_E_CORTADO;
    return k;
}
struct arc_et *arc_et_limite(struct arc_et *arriba, uint64_t n)
{
    struct et_lim *d = (struct et_lim *)arc_alloc(sizeof *d);
    if (!d) return 0;
    zero(d, sizeof *d);
    d->b.lee = lim_lee; d->b.cierra = libre; d->b.arriba = arriba; d->b.io = arriba->io; d->quedan = n;
    return &d->b;
}

/* ================================================================ lector con cache (cabeceras) */
struct lb { const struct arc_io *io; uint64_t base; uint32_t n; uint8_t b[4096]; };
static int lb_byte(struct lb *l, uint64_t pos)
{
    if (pos >= l->io->tam) return -1;
    if (pos < l->base || pos >= l->base + l->n) {
        l->base = pos; l->n = mn(sizeof l->b, l->io->tam - pos);
        if (l->io->lee(l->io->lctx, pos, l->b, l->n) != (int)l->n) { l->n = 0; return -1; }
    }
    return l->b[pos - l->base];
}
static int lb_lee(struct lb *l, uint64_t pos, uint8_t *b, uint32_t n) { for (uint32_t i = 0; i < n; i++) { int c = lb_byte(l, pos + i); if (c < 0) return -1; b[i] = (uint8_t)c; } return 0; }
static int varint(struct lb *l, uint64_t *pos, uint64_t *v)               /* xz: 7 bits por byte, hasta 9 */
{
    *v = 0;
    for (int i = 0; i < 9; i++) {
        int c = lb_byte(l, (*pos)++);
        if (c < 0) return -1;
        *v |= (uint64_t)(c & 0x7F) << (7 * i);
        if (!(c & 0x80)) return (i && !c) ? -1 : 0;
    }
    return -1;
}

/* ================================================================ xz */
#define XZ_STREAM 0
#define XZ_BLOQUE 1
#define XZ_DATOS  2
#define XZ_FIN    3
struct et_xz {
    struct arc_et b;
    struct lb l;
    uint64_t pos, ini_bloque, datos, unc, comp; int hay_unc, hay_comp;
    int fase, check, err;
    uint8_t flags[2];
    struct arc_et *sub, *rango, *dec;
    uint32_t crc32; uint64_t crc64; struct sha256_ctx sha; uint64_t total_bloque;
};
static void xz_suelta(struct et_xz *x) { if (x->sub) arc_et_cierra(x->sub); x->sub = x->rango = x->dec = 0; }
static void xz_cierra(struct arc_et *e) { struct et_xz *x = (struct et_xz *)e; xz_suelta(x); arc_free(x); }
static uint32_t xz_check_tam(int c) { return c == 0 ? 0 : c == 1 ? 4 : c == 4 ? 8 : 32; }
static int xz_stream(struct et_xz *x)
{
    uint8_t h[12];
    if (lb_lee(&x->l, x->pos, h, 12)) return ARC_E_CORTADO;
    static const uint8_t mg[6] = { 0xFD, '7', 'z', 'X', 'Z', 0 };
    for (int i = 0; i < 6; i++) if (h[i] != mg[i]) return ARC_E_FORMATO;
    if (arc_crc32(0, h + 6, 2) != r32(h + 8) || h[6] || (h[7] & 0xF0)) return ARC_E_FORMATO;
    x->check = h[7];
    if (x->check != 0 && x->check != 1 && x->check != 4 && x->check != 10) { aviso(&x->b, "xz con una suma que no se conoce"); return ARC_E_METODO; }
    x->flags[0] = h[6]; x->flags[1] = h[7];
    x->pos += 12; x->fase = XZ_BLOQUE;
    return 0;
}
static int xz_bloque(struct et_xz *x)
{
    int c = lb_byte(&x->l, x->pos);
    if (c < 0) return ARC_E_CORTADO;
    if (c == 0) {                                             /* el indice: se comprueba y se salta, y luego el final del flujo */
        uint64_t p = x->pos + 1, nreg, a, bb;
        uint32_t crc = arc_crc32(0, "\0", 1);
        uint64_t ini = x->pos;
        if (varint(&x->l, &p, &nreg)) return ARC_E_FORMATO;
        for (uint64_t i = 0; i < nreg; i++) { if (varint(&x->l, &p, &a) || varint(&x->l, &p, &bb)) return ARC_E_FORMATO; if (i > 100000000ull) return ARC_E_FORMATO; }
        while ((p - ini) & 3) { if (lb_byte(&x->l, p) != 0) return ARC_E_FORMATO; p++; }
        for (uint64_t q = ini + 1; q < p; q++) { uint8_t ch = (uint8_t)lb_byte(&x->l, q); crc = arc_crc32(crc, &ch, 1); }
        uint8_t t[4]; if (lb_lee(&x->l, p, t, 4)) return ARC_E_CORTADO;
        if (r32(t) != crc) return ARC_E_CRC;
        p += 4;
        uint8_t f[12]; if (lb_lee(&x->l, p, f, 12)) return ARC_E_CORTADO;
        if (f[10] != 'Y' || f[11] != 'Z' || f[8] != x->flags[0] || f[9] != x->flags[1] || arc_crc32(0, f + 4, 6) != r32(f)) return ARC_E_FORMATO;
        if (((uint64_t)r32(f + 4) + 1) * 4 != p - ini) return ARC_E_FORMATO;
        p += 12;
        while (p + 4 <= x->b.io->tam) { uint8_t z[4]; if (lb_lee(&x->l, p, z, 4)) break; if (r32(z)) break; p += 4; }   /* relleno entre flujos */
        x->pos = p;
        if (p >= x->b.io->tam) { x->fase = XZ_FIN; return 0; }
        x->fase = XZ_STREAM;
        return 0;
    }
    uint32_t hl = ((uint32_t)c + 1) * 4;
    uint8_t h[1024];
    if (lb_lee(&x->l, x->pos, h, hl)) return ARC_E_CORTADO;
    if (arc_crc32(0, h, hl - 4) != r32(h + hl - 4)) return ARC_E_CRC;
    uint32_t fl = h[1];
    if (fl & 0x3C) return ARC_E_FORMATO;
    uint32_t nf = (fl & 3) + 1;
    /* los campos del bloque, con un lector sobre la cabecera en memoria */
    uint64_t q = 2; uint64_t v;
#define VAR(out) do { out = 0; int ok_ = 0; for (int i_ = 0; i_ < 9 && q < hl - 4; i_++) { uint8_t c_ = h[q++]; out |= (uint64_t)(c_ & 0x7F) << (7 * i_); if (!(c_ & 0x80)) { ok_ = 1; break; } } if (!ok_) return ARC_E_FORMATO; } while (0)
    x->hay_comp = (fl & 0x40) != 0; x->hay_unc = (fl & 0x80) != 0;
    if (x->hay_comp) VAR(x->comp);
    if (x->hay_unc) VAR(x->unc);
    uint64_t ids[4], dic = 0; uint32_t fprops[4] = { 0, 0, 0, 0 };
    for (uint32_t i = 0; i < nf; i++) {
        uint64_t ps;
        VAR(ids[i]); VAR(ps);
        if (q + ps > hl - 4) return ARC_E_FORMATO;
        if (ids[i] == 0x21) { if (ps != 1 || i != nf - 1) return ARC_E_FORMATO; dic = alz_lzma2_dic(h[q]); if (!dic) return ARC_E_FORMATO; }
        else if (ids[i] == 0x03) { if (ps != 1) return ARC_E_FORMATO; fprops[i] = (uint32_t)h[q] + 1; }
        else if (ids[i] >= 0x04 && ids[i] <= 0x09 && ids[i] != 0x06) { if (ps != 0) { aviso(&x->b, "filtro BCJ con desplazamiento"); return ARC_E_METODO; } }
        else { aviso(&x->b, "xz con un filtro que todavia no se conoce"); return ARC_E_METODO; }
        q += ps;
    }
    for (; q < hl - 4; q++) if (h[q]) return ARC_E_FORMATO;
#undef VAR
    (void)v;
    if (ids[nf - 1] != 0x21) return ARC_E_FORMATO;
    x->ini_bloque = x->pos; x->datos = x->pos + hl;
    int err = 0;
    x->rango = arc_et_rango(x->b.io, x->datos, x->b.io->tam - x->datos);
    if (!x->rango) return ARC_E_MEMORIA;
    x->dec = arc_et_vdec(x->rango, AV_LZMA2, 0, (uint32_t)dic, x->hay_unc ? x->unc : ALZ_TAM_NO, &err);
    if (!x->dec) { arc_et_cierra(x->rango); x->rango = 0; if (err == ARC_E_LIMITE) aviso(&x->b, "el diccionario es demasiado grande"); return err; }
    x->sub = x->dec;
    for (int i = (int)nf - 2; i >= 0; i--) {
        int t = ids[i] == 0x03 ? ARC_F_DELTA : ids[i] == 0x04 ? ARC_F_X86 : ids[i] == 0x05 ? ARC_F_PPC : ids[i] == 0x07 ? ARC_F_ARM : ids[i] == 0x08 ? ARC_F_ARMT : ARC_F_SPARC;
        struct arc_et *f = arc_et_filtro(x->sub, t, fprops[i]);
        if (!f) { xz_suelta(x); return ARC_E_MEMORIA; }
        x->sub = f;
    }
    x->crc32 = 0; x->crc64 = 0; sha256_init(&x->sha); x->total_bloque = 0;
    x->fase = XZ_DATOS;
    return 0;
}
static int xz_fin_bloque(struct et_xz *x)
{
    struct et_rango *r = (struct et_rango *)x->rango;
    uint64_t fin_c = r->off + r->pos - vdec_sobrante(x->dec);
    uint64_t comp = fin_c - x->datos;
    if (x->hay_comp && comp != x->comp) return ARC_E_FORMATO;
    if (x->hay_unc && x->total_bloque != x->unc) return ARC_E_CRC;
    xz_suelta(x);
    uint64_t p = fin_c;
    while ((p - x->ini_bloque) & 3) { if (lb_byte(&x->l, p) != 0) return ARC_E_FORMATO; p++; }
    uint32_t ct = xz_check_tam(x->check);
    uint8_t c[32];
    if (ct && lb_lee(&x->l, p, c, ct)) return ARC_E_CORTADO;
    if (x->check == 1 && r32(c) != x->crc32) return ARC_E_CRC;
    if (x->check == 4 && r64(c) != x->crc64) return ARC_E_CRC;
    if (x->check == 10) { uint8_t s[32]; sha256_final(&x->sha, s); for (int i = 0; i < 32; i++) if (s[i] != c[i]) return ARC_E_CRC; }
    x->pos = p + ct; x->fase = XZ_BLOQUE;
    return 0;
}
static int xz_lee(struct arc_et *e, uint8_t *b, uint32_t n)
{
    struct et_xz *x = (struct et_xz *)e;
    uint32_t o = 0;
    while (o < n && !x->err) {
        int r = 0;
        if (x->fase == XZ_FIN) break;
        if (x->fase == XZ_STREAM) r = xz_stream(x);
        else if (x->fase == XZ_BLOQUE) r = xz_bloque(x);
        else {
            int k = x->sub->lee(x->sub, b + o, n - o);
            if (k < 0) { r = k; if (x->dec && x->dec->aviso[0]) aviso(e, x->dec->aviso); }
            else if (k == 0) r = xz_fin_bloque(x);
            else {
                if (x->check == 1) x->crc32 = arc_crc32(x->crc32, b + o, (uint32_t)k);
                else if (x->check == 4) x->crc64 = arc_crc64(x->crc64, b + o, (uint32_t)k);
                else if (x->check == 10) sha256_update(&x->sha, b + o, (uint32_t)k);
                x->total_bloque += (uint32_t)k; o += (uint32_t)k;
            }
        }
        if (r < 0) x->err = r;
    }
    if (!o && x->err) return x->err;
    return (int)o;
}

/* ================================================================ zstd */
struct et_zst { struct arc_et b; struct lb l; uint64_t pos, fcs; int hay_fcs, chk, fase, err; struct arc_et *rango, *dec; struct arc_xxh64 h; uint64_t total; };
static void zst_suelta(struct et_zst *z) { if (z->dec) arc_et_cierra(z->dec); z->dec = z->rango = 0; }
static void zst_cierra(struct arc_et *e) { struct et_zst *z = (struct et_zst *)e; zst_suelta(z); arc_free(z); }
/* cabecera de una trama: 0 bien (z->pos tras ella), 1 no hay mas, <0 error. ventana: el tamano de la ventana */
static int zst_trama(struct lb *l, uint64_t *pos, uint64_t *ventana, uint64_t *fcs, int *hay_fcs, int *chk)
{
    for (;;) {
        uint8_t m[4];
        if (*pos >= l->io->tam) return 1;
        if (lb_lee(l, *pos, m, 4)) return ARC_E_CORTADO;
        uint32_t mg = r32(m);
        if ((mg & 0xFFFFFFF0u) == 0x184D2A50u) { uint8_t t[4]; if (lb_lee(l, *pos + 4, t, 4)) return ARC_E_CORTADO; *pos += 8 + (uint64_t)r32(t); continue; }
        if (mg != 0xFD2FB528u) return ARC_E_FORMATO;
        int c = lb_byte(l, *pos + 4);
        if (c < 0) return ARC_E_CORTADO;
        uint64_t p = *pos + 5;
        int fcsf = c >> 6, single = (c >> 5) & 1, did = c & 3;
        *chk = (c >> 2) & 1;
        if (c & 0x08) return ARC_E_FORMATO;
        uint64_t w = 0;
        if (!single) { int wd = lb_byte(l, p++); if (wd < 0) return ARC_E_CORTADO; uint64_t base = 1ull << (10 + (wd >> 3)); w = base + (base / 8) * (uint64_t)(wd & 7); }
        static const int DIDN[4] = { 0, 1, 2, 4 };
        uint64_t dv = 0;
        for (int i = 0; i < DIDN[did]; i++) { int k = lb_byte(l, p++); if (k < 0) return ARC_E_CORTADO; dv |= (uint64_t)k << (8 * i); }
        if (dv) return ARC_E_METODO;                            /* con diccionario: no */
        int nf = fcsf == 0 ? (single ? 1 : 0) : fcsf == 1 ? 2 : fcsf == 2 ? 4 : 8;
        uint64_t v = 0;
        for (int i = 0; i < nf; i++) { int k = lb_byte(l, p++); if (k < 0) return ARC_E_CORTADO; v |= (uint64_t)k << (8 * i); }
        if (nf == 2) v += 256;
        *hay_fcs = nf > 0; *fcs = v;
        if (single) w = v;
        *ventana = w;
        *pos = p;
        return 0;
    }
}
static int zst_lee(struct arc_et *e, uint8_t *b, uint32_t n)
{
    struct et_zst *z = (struct et_zst *)e;
    uint32_t o = 0;
    while (o < n && !z->err) {
        if (z->fase == 2) break;
        if (z->fase == 0) {
            uint64_t w;
            int r = zst_trama(&z->l, &z->pos, &w, &z->fcs, &z->hay_fcs, &z->chk);
            if (r == 1) { z->fase = 2; break; }
            if (r < 0) { z->err = r; break; }
            int err = 0;
            z->rango = arc_et_rango(e->io, z->pos, e->io->tam - z->pos);
            if (!z->rango) { z->err = ARC_E_MEMORIA; break; }
            z->dec = arc_et_vdec(z->rango, AV_ZSTD, 0, (uint32_t)(w > 0xFFFFFFFFull ? 0xFFFFFFFFu : w), z->hay_fcs ? z->fcs : ALZ_TAM_NO, &err);
            if (!z->dec) { arc_et_cierra(z->rango); z->rango = 0; z->err = err ? err : ARC_E_MEMORIA; if (err == ARC_E_LIMITE) aviso(e, "la ventana de zstd es demasiado grande"); break; }
            arc_xxh64_ini(&z->h); z->total = 0; z->fase = 1;
            continue;
        }
        int k = z->dec->lee(z->dec, b + o, n - o);
        if (k < 0) { z->err = k; break; }
        if (k > 0) { arc_xxh64_pon(&z->h, b + o, (uint32_t)k); z->total += (uint32_t)k; o += (uint32_t)k; continue; }
        struct et_rango *r = (struct et_rango *)z->rango;
        uint64_t fin = r->off + r->pos - vdec_sobrante(z->dec);
        zst_suelta(z);
        if (z->hay_fcs && z->total != z->fcs) { z->err = ARC_E_CRC; break; }
        if (z->chk) {
            uint8_t c[4];
            if (lb_lee(&z->l, fin, c, 4)) { z->err = ARC_E_CORTADO; break; }
            if (r32(c) != (uint32_t)arc_xxh64_fin(&z->h)) { z->err = ARC_E_CRC; break; }
            fin += 4;
        }
        z->pos = fin; z->fase = 0;
    }
    if (!o && z->err) return z->err;
    return (int)o;
}

/* ================================================================ gzip (envoltura de arc_gzf) */
struct et_gz { struct arc_et b; struct arc_gzf g; struct arc_flujo f; };
static void gz_cierra(struct arc_et *e) { struct et_gz *d = (struct et_gz *)e; arc_gzf_cierra(&d->g); arc_free(d); }
static int gz_lee(struct arc_et *e, uint8_t *b, uint32_t n) { struct et_gz *d = (struct et_gz *)e; return d->f.lee(d->f.ctx, b, n); }

struct arc_et *arc_et_formato(const struct arc_io *io, int formato, int *err, char *av, uint32_t cap)
{
    *err = 0; if (av && cap) av[0] = 0;
    if (formato == ARC_GZ || formato == ARC_TGZ) {
        struct et_gz *d = (struct et_gz *)arc_alloc(sizeof *d);
        if (!d) { *err = ARC_E_MEMORIA; return 0; }
        zero(d, sizeof *d);
        d->b.lee = gz_lee; d->b.cierra = gz_cierra; d->b.io = io;
        int r = arc_gzf_abre(&d->g, &d->f, io);
        if (r) { arc_free(d); *err = r; return 0; }
        return &d->b;
    }
    if (formato == ARC_XZ || formato == ARC_TXZ) {
        struct et_xz *x = (struct et_xz *)arc_alloc(sizeof *x);
        if (!x) { *err = ARC_E_MEMORIA; return 0; }
        zero(x, sizeof *x);
        x->b.lee = xz_lee; x->b.cierra = xz_cierra; x->b.io = io; x->l.io = io;
        return &x->b;
    }
    if (formato == ARC_ZST || formato == ARC_TZST) {
        struct et_zst *z = (struct et_zst *)arc_alloc(sizeof *z);
        if (!z) { *err = ARC_E_MEMORIA; return 0; }
        zero(z, sizeof *z);
        z->b.lee = zst_lee; z->b.cierra = zst_cierra; z->b.io = io; z->l.io = io;
        return &z->b;
    }
    if (formato == ARC_BZ2 || formato == ARC_TBZ2) {
        struct arc_et *r = arc_et_rango(io, 0, io->tam);
        if (!r) { *err = ARC_E_MEMORIA; return 0; }
        struct arc_et *d = arc_et_vdec(r, AV_BZ2, 0, 0, ALZ_TAM_NO, err);
        if (!d) { arc_et_cierra(r); return 0; }
        return d;
    }
    if (formato == ARC_LZMA) {
        uint8_t h[13];
        if (io->tam < 13 || io->lee(io->lctx, 0, h, 13) != 13) { *err = ARC_E_CORTADO; return 0; }
        uint64_t tam = r64(h + 5);
        struct arc_et *r = arc_et_rango(io, 13, io->tam - 13);
        if (!r) { *err = ARC_E_MEMORIA; return 0; }
        struct arc_et *d = arc_et_vdec(r, AV_LZMA, h[0], r32(h + 1), tam, err);
        if (!d) { arc_et_cierra(r); if (*err == ARC_E_LIMITE && av) scpy(av, "el diccionario es demasiado grande", cap); return 0; }
        return d;
    }
    *err = ARC_E_METODO;
    return 0;
}

/* ================================================================ lo que se sabe sin descomprimir */
static int xz_tam(const struct arc_io *io, uint64_t *tam)
{
    struct lb *l = (struct lb *)arc_alloc(sizeof *l);
    if (!l) return -1;
    zero(l, sizeof *l); l->io = io;
    uint64_t fin = io->tam, total = 0;
    int r = -1;
    for (int vuelta = 0; vuelta < 10000; vuelta++) {
        while (fin >= 4) { uint8_t z[4]; if (lb_lee(l, fin - 4, z, 4) || r32(z)) break; fin -= 4; }
        if (fin < 24) break;
        uint8_t f[12];
        if (lb_lee(l, fin - 12, f, 12) || f[10] != 'Y' || f[11] != 'Z' || arc_crc32(0, f + 4, 6) != r32(f)) break;
        uint64_t isz = ((uint64_t)r32(f + 4) + 1) * 4;
        if (isz + 24 > fin) break;
        uint64_t p = fin - 12 - isz, ini = p, nreg, unp, unc, bloques = 0;
        if (lb_byte(l, p++) != 0 || varint(l, &p, &nreg)) break;
        int ok = 1;
        for (uint64_t i = 0; i < nreg && ok; i++) {
            if (varint(l, &p, &unp) || varint(l, &p, &unc) || p > fin - 12) { ok = 0; break; }
            total += unc; bloques += (unp + 3) & ~3ull;
        }
        if (!ok || bloques + isz + 24 > fin) break;
        (void)ini;
        fin = fin - 12 - isz - bloques - 12;
        if (fin == 0) { r = 0; break; }
    }
    arc_free(l);
    if (!r) *tam = total;
    return r;
}
static int zst_tam(const struct arc_io *io, uint64_t *tam)
{
    struct lb *l = (struct lb *)arc_alloc(sizeof *l);
    if (!l) return -1;
    zero(l, sizeof *l); l->io = io;
    uint64_t pos = 0, total = 0;
    int r = -1;
    for (int vuelta = 0; vuelta < 100000; vuelta++) {
        uint64_t w, fcs; int hay, chk;
        int k = zst_trama(l, &pos, &w, &fcs, &hay, &chk);
        if (k == 1) { r = 0; break; }
        if (k < 0 || !hay) break;
        total += fcs;
        int ult = 0;                                            /* los bloques se saltan por sus cabeceras */
        while (!ult) {
            uint8_t h[3];
            if (lb_lee(l, pos, h, 3)) { ult = -1; break; }
            uint32_t bh = (uint32_t)h[0] | ((uint32_t)h[1] << 8) | ((uint32_t)h[2] << 16);
            ult = bh & 1; uint32_t tipo = (bh >> 1) & 3, t = bh >> 3;
            pos += 3 + (tipo == 1 ? 1u : t);
        }
        if (ult < 0) break;
        if (chk) pos += 4;
    }
    arc_free(l);
    if (!r) *tam = total;
    return r;
}
int arc_flujo_info(const struct arc_io *io, int formato, uint64_t *tam, int *tam_ok, char *nombre, uint32_t cap, uint32_t *mtime)
{
    *tam = 0; *tam_ok = 0;
    if (nombre && cap) nombre[0] = 0;
    if (mtime) *mtime = 0;
    if (formato == ARC_GZ) {
        uint8_t h[300];
        uint32_t n = io->tam < sizeof h ? (uint32_t)io->tam : (uint32_t)sizeof h;
        if (io->lee(io->lctx, 0, h, n) != (int)n) return ARC_E_LEER;
        if (arc_gz_cabecera(h, n, nombre, cap, mtime) <= 0) { if (nombre && cap) nombre[0] = 0; }
        uint8_t t[4];
        if (io->tam >= 18 && io->lee(io->lctx, io->tam - 4, t, 4) == 4) { *tam = r32(t); *tam_ok = 1; }
        return 0;
    }
    if (formato == ARC_XZ) { if (!xz_tam(io, tam)) *tam_ok = 1; return 0; }
    if (formato == ARC_ZST) { if (!zst_tam(io, tam)) *tam_ok = 1; return 0; }
    if (formato == ARC_LZMA) {
        uint8_t h[13];
        if (io->tam >= 13 && io->lee(io->lctx, 0, h, 13) == 13 && r64(h + 5) != ALZ_TAM_NO) { *tam = r64(h + 5); *tam_ok = 1; }
        return 0;
    }
    return 0;                                                   /* bzip2: no se sabe sin descomprimir */
}

/* ================================================================ arc_flujo sobre una etapa */
static int ef_lee(void *ctx, uint8_t *b, uint32_t n) { return arc_et_lee_todo((struct arc_et *)ctx, b, n); }
static int ef_salta(void *ctx, uint64_t n) { return arc_et_salta((struct arc_et *)ctx, n); }
void arc_et_flujo(struct arc_et *e, struct arc_flujo *f) { f->lee = ef_lee; f->salta = ef_salta; f->ctx = e; f->pos = 0; }
