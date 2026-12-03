/* SOMA_460_COMPRESOR: ver arc_ops.h. */
#include "arc_ops.h"

static void cpy(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void zero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint32_t mn(uint64_t a, uint64_t b) { return (uint32_t)(a < b ? a : b); }

static int infla(const struct arc_io *io, struct ainf *z, const uint8_t *in, uint32_t n, int fin, uint8_t *out, uint32_t cap, uint32_t *u, uint32_t *h)
{
    *u = 0; *h = 0;
    if (!io->infla) return AINF_E_ESTADO;
    int r = io->infla(io->ictx, z, in, n, fin, out, cap, u, h);
    if (*u > n || *h > cap) return AINF_E_ESTADO;            /* lo que diga el servicio se comprueba */
    return r;
}
static int lee(const struct arc_io *io, uint64_t off, void *b, uint32_t n)
{
    if (off > io->tam || n > io->tam - off) return ARC_E_CORTADO;
    return io->lee(io->lctx, off, b, n) == (int)n ? ARC_OK : ARC_E_LEER;
}
static int avisa(const struct arc_io *io, uint64_t n) { return (io->prog && io->prog(io->pctx, n)) ? ARC_E_CANCELA : ARC_OK; }

/* ================================================================ ZIP: sacar */
static int abre_cifra(const struct arc_io *io, const struct arc_ent *e, const char *clave, struct arc_cifra *c, uint64_t *off, uint64_t *comp)
{
    if (!clave || !*clave) return ARC_E_CLAVE;
    if (e->cifrado == ARC_C_ZIPCRYPTO) {
        uint8_t h[12];
        if (*comp < 12) return ARC_E_FORMATO;
        int r = lee(io, *off, h, 12);
        if (r) return r;
        uint8_t check = (e->flags & 8u) ? (uint8_t)((e->fecha & 0xFFFFu) >> 8) : (uint8_t)(e->crc >> 24);
        r = arc_zc_ini(c, clave, h, check);
        *off += 12; *comp -= 12;
        return r;
    }
    if (e->cifrado == ARC_C_AES) {
        uint32_t sl = arc_aes_sal_len(e->aes_fuerza);
        uint8_t s[18];
        if (*comp < sl + 2 + 10) return ARC_E_FORMATO;
        int r = lee(io, *off, s, sl + 2);
        if (r) return r;
        r = arc_aes_zip_ini(c, clave, e->aes_fuerza, s, s + sl);
        *off += sl + 2; *comp -= sl + 2 + 10;
        return r;
    }
    return ARC_E_METODO;
}

int arc_zip_prueba_clave(const struct arc_io *io, const struct arc_ent *e, const char *clave)
{
    if (!e->cifrado) return ARC_OK;
    uint64_t off, comp = e->comp;
    int r = arc_zip_datos(io->lee, io->lctx, io->tam, e, &off);
    if (r) return r;
    struct arc_cifra *c = (struct arc_cifra *)arc_alloc(sizeof *c);
    if (!c) return ARC_E_MEMORIA;
    r = abre_cifra(io, e, clave, c, &off, &comp);
    arc_free(c);
    return r;
}

int arc_zip_saca(const struct arc_io *io, const struct arc_ent *e, const char *clave, arc_sale_fn sale, void *sctx)
{
    if (e->tipo != ARC_T_ARCHIVO) return ARC_OK;
    if (e->metodo != 0 && e->metodo != 8) return ARC_E_METODO;
    uint64_t off, comp = e->comp;
    int r = arc_zip_datos(io->lee, io->lctx, io->tam, e, &off);
    if (r) return r;
    struct arc_cifra *c = 0;
    if (e->cifrado) {
        c = (struct arc_cifra *)arc_alloc(sizeof *c);
        if (!c) return ARC_E_MEMORIA;
        r = abre_cifra(io, e, clave, c, &off, &comp);
        if (r) { arc_free(c); return r; }
    }
    uint64_t mac_off = off + comp;
    uint8_t *inb = (uint8_t *)arc_alloc(2 * ARC_TROZO);
    uint8_t *outb = e->metodo == 8 ? (uint8_t *)arc_alloc(ARC_SALIDA) : 0;
    struct ainf *z = e->metodo == 8 ? (struct ainf *)arc_alloc(sizeof *z) : 0;
    uint32_t crc = 0; uint64_t total = 0;
    if (!inb || (e->metodo == 8 && (!outb || !z))) { r = ARC_E_MEMORIA; goto fin; }
    if (e->metodo == 0) {
        while (comp) {
            uint32_t k = mn(comp, ARC_TROZO);
            if ((r = lee(io, off, inb, k)) != 0) goto fin;
            off += k; comp -= k;
            if (c) arc_descifra(c, inb, k);
            crc = arc_crc32(crc, inb, k); total += k;
            if (total > e->tam) { r = ARC_E_CRC; goto fin; }
            if (sale(sctx, inb, k)) { r = ARC_E_ESCRIBIR; goto fin; }
            if ((r = avisa(io, k)) != 0) goto fin;
        }
    } else {
        ainf_ini(z);
        uint32_t have = 0; int fin_in = comp == 0;
        for (;;) {
            if (!fin_in && have < ARC_TROZO) {
                uint32_t k = mn(comp, 2 * ARC_TROZO - have);
                if ((r = lee(io, off, inb + have, k)) != 0) goto fin;
                if (c) arc_descifra(c, inb + have, k);
                have += k; off += k; comp -= k; fin_in = comp == 0;
                if ((r = avisa(io, k)) != 0) goto fin;
            }
            uint32_t u = 0, h = 0;
            int q = infla(io, z, inb, have, fin_in, outb, ARC_SALIDA, &u, &h);
            if (q == AINF_E_ESTADO) { r = ARC_E_FORMATO; goto fin; }
            if (h) {
                crc = arc_crc32(crc, outb, h); total += h;
                if (total > e->tam) { r = ARC_E_CRC; goto fin; }       /* dice medir menos de lo que sale: bomba o dano */
                if (sale(sctx, outb, h)) { r = ARC_E_ESCRIBIR; goto fin; }
            }
            if (u) { for (uint32_t i = u; i < have; i++) inb[i - u] = inb[i]; have -= u; }
            if (q == AINF_FIN) break;
            if (q < 0) { r = q == AINF_E_CORTO ? ARC_E_CORTADO : ARC_E_FORMATO; goto fin; }
            if (!u && !h && (fin_in || have >= 2 * ARC_TROZO)) { r = fin_in ? ARC_E_CORTADO : ARC_E_FORMATO; goto fin; }
        }
        /* lo cifrado que quede detras del final del deflate tambien entra en la firma */
        while (c && c->tipo == ARC_C_AES && comp) {
            uint32_t k = mn(comp, ARC_TROZO);
            if ((r = lee(io, off, inb, k)) != 0) goto fin;
            arc_descifra(c, inb, k); off += k; comp -= k;
        }
    }
    if (c && c->tipo == ARC_C_AES) {
        uint8_t mac[10];
        if ((r = lee(io, mac_off, mac, 10)) != 0) goto fin;
        if (!arc_aes_zip_mac_ok(c, mac)) { r = ARC_E_CLAVE; goto fin; }
    }
    if (total != e->tam) { r = ARC_E_CRC; goto fin; }
    if (!(e->cifrado == ARC_C_AES && e->aes_ver == 2) && crc != e->crc) { r = e->cifrado == ARC_C_ZIPCRYPTO ? ARC_E_CLAVE : ARC_E_CRC; goto fin; }
    r = ARC_OK;
fin:
    if (c) { zero(c, sizeof *c); arc_free(c); }
    if (inb) arc_free(inb);
    if (outb) arc_free(outb);
    if (z) arc_free(z);
    return r;
}

/* ================================================================ flujo sobre un archivo */
static int ff_lee(void *ctx, uint8_t *b, uint32_t n)
{
    struct arc_ff *ff = (struct arc_ff *)ctx;
    const struct arc_io *io = ff->io;
    if (ff->pos >= io->tam) return 0;
    uint32_t k = mn(n, io->tam - ff->pos);
    int r = io->lee(io->lctx, ff->pos, b, k);
    if (r < 0) return ARC_E_LEER;
    ff->pos += (uint32_t)r;
    if (avisa(io, (uint32_t)r)) return ARC_E_CANCELA;
    return r;
}
static int ff_salta(void *ctx, uint64_t n)
{
    struct arc_ff *ff = (struct arc_ff *)ctx;
    if (n > ff->io->tam - ff->pos) { ff->pos = ff->io->tam; return ARC_E_CORTADO; }
    ff->pos += n;
    return avisa(ff->io, n);
}
void arc_ff_ini(struct arc_ff *ff, struct arc_flujo *f, const struct arc_io *io)
{
    ff->io = io; ff->pos = 0;
    f->lee = ff_lee; f->salta = ff_salta; f->ctx = ff; f->pos = 0;
}

/* ================================================================ flujo gzip */
#define GZ_IN (2u * ARC_TROZO)
static int gz_rellena(struct arc_gzf *g)
{
    if (g->fin_in) return 0;
    if (g->ini) { for (uint32_t i = g->ini; i < g->have; i++) g->inb[i - g->ini] = g->inb[i]; g->have -= g->ini; g->ini = 0; }
    uint32_t k = mn(GZ_IN - g->have, g->io->tam - g->pos);
    if (k) {
        int r = lee(g->io, g->pos, g->inb + g->have, k);
        if (r) return r;
        g->pos += k; g->have += k;
        if (avisa(g->io, k)) return ARC_E_CANCELA;
    }
    if (g->pos >= g->io->tam) g->fin_in = 1;
    return (int)k;
}
static int gz_cabecera(struct arc_gzf *g, int primero)
{
    for (int v = 0; v < 64; v++) {
        int h = arc_gz_cabecera(g->inb + g->ini, g->have - g->ini, primero ? g->nombre : 0, sizeof g->nombre, primero ? &g->mtime : 0);
        if (h > 0) { g->ini += (uint32_t)h; ainf_ini(g->z); g->crc = 0; g->isize = 0; g->estado = 1; return ARC_OK; }
        if (h < 0) return ARC_E_FORMATO;
        if (g->fin_in) return ARC_E_CORTADO;
        int r = gz_rellena(g);
        if (r < 0) return r;
    }
    return ARC_E_FORMATO;
}
/* llena outb: 1 = hay salida, 0 = fin, <0 error */
static int gz_produce(struct arc_gzf *g)
{
    for (;;) {
        if (g->err) return g->err;
        if (g->estado == 3) return 0;
        if (g->estado == 0) {
            if (g->have - g->ini < 16 && !g->fin_in) { int r = gz_rellena(g); if (r < 0) return g->err = r; }
            if (g->have == g->ini && g->fin_in) { g->estado = 3; return 0; }
            int ceros = 1;                                   /* relleno de ceros detras del ultimo miembro: se acepta */
            for (uint32_t i = g->ini; i < g->have; i++) if (g->inb[i]) { ceros = 0; break; }
            if (ceros && g->fin_in) { g->ini = g->have; g->estado = 3; return 0; }
            int r = gz_cabecera(g, 0);
            if (r) return g->err = r;
            continue;
        }
        if (g->estado == 1) {
            if (!g->fin_in && g->have - g->ini < ARC_TROZO) { int r = gz_rellena(g); if (r < 0) return g->err = r; }
            uint32_t u = 0, h = 0;
            int q = infla(g->io, g->z, g->inb + g->ini, g->have - g->ini, g->fin_in, g->outb, ARC_SALIDA, &u, &h);
            if (q == AINF_E_ESTADO) return g->err = ARC_E_FORMATO;
            g->ini += u;
            if (h) { g->crc = arc_crc32(g->crc, g->outb, h); g->isize += h; g->total += h; }
            g->op = 0; g->on = h;
            if (q == AINF_FIN) g->estado = 2;
            else if (q < 0) return g->err = (q == AINF_E_CORTO ? ARC_E_CORTADO : ARC_E_FORMATO);
            else if (!u && !h && (g->fin_in || g->have - g->ini >= GZ_IN)) return g->err = (g->fin_in ? ARC_E_CORTADO : ARC_E_FORMATO);
            if (h) return 1;
            continue;
        }
        /* final del miembro: CRC32 y tamano (mod 2^32) */
        while (g->have - g->ini < 8) {
            if (g->fin_in) return g->err = ARC_E_CORTADO;
            int r = gz_rellena(g);
            if (r < 0) return g->err = r;
        }
        if (r32(g->inb + g->ini) != g->crc || r32(g->inb + g->ini + 4) != (uint32_t)g->isize) return g->err = ARC_E_CRC;
        g->ini += 8;
        g->estado = 0;
    }
}
static int gzf_lee(void *ctx, uint8_t *b, uint32_t n)
{
    struct arc_gzf *g = (struct arc_gzf *)ctx;
    uint32_t o = 0;
    while (o < n) {
        if (g->op < g->on) { uint32_t k = mn(g->on - g->op, n - o); cpy(b + o, g->outb + g->op, k); g->op += k; o += k; continue; }
        int r = gz_produce(g);
        if (r < 0) return r;
        if (r == 0) break;
    }
    return (int)o;
}
static int gzf_salta(void *ctx, uint64_t n)
{
    struct arc_gzf *g = (struct arc_gzf *)ctx;
    while (n) {
        if (g->op < g->on) { uint32_t k = mn(g->on - g->op, n); g->op += k; n -= k; continue; }
        int r = gz_produce(g);
        if (r < 0) return r;
        if (r == 0) return ARC_E_CORTADO;
    }
    return ARC_OK;
}
int arc_gzf_abre(struct arc_gzf *g, struct arc_flujo *f, const struct arc_io *io)
{
    zero(g, sizeof *g);
    g->io = io;
    g->z = (struct ainf *)arc_alloc(sizeof *g->z);
    g->inb = (uint8_t *)arc_alloc(GZ_IN);
    g->outb = (uint8_t *)arc_alloc(ARC_SALIDA);
    if (!g->z || !g->inb || !g->outb) { arc_gzf_cierra(g); return ARC_E_MEMORIA; }
    f->lee = gzf_lee; f->salta = gzf_salta; f->ctx = g; f->pos = 0;
    int r = gz_rellena(g);
    if (r < 0) { arc_gzf_cierra(g); return r; }
    r = gz_cabecera(g, 1);
    if (r) { arc_gzf_cierra(g); return r; }
    return ARC_OK;
}
void arc_gzf_cierra(struct arc_gzf *g)
{
    if (g->z) arc_free(g->z);
    if (g->inb) arc_free(g->inb);
    if (g->outb) arc_free(g->outb);
    g->z = 0; g->inb = 0; g->outb = 0;
}

int arc_flujo_copia(struct arc_flujo *f, uint64_t n, arc_sale_fn sale, void *sctx, const struct arc_io *io)
{
    (void)io;
    if (!sale) return arc_flujo_salta(f, n);
    uint8_t *b = (uint8_t *)arc_alloc(65536);
    if (!b) return ARC_E_MEMORIA;
    int r = ARC_OK;
    while (n) {
        uint32_t k = mn(n, 65536);
        r = arc_flujo_lee(f, b, k);
        if (r < 0) break;
        if (sale(sctx, b, k)) { r = ARC_E_ESCRIBIR; break; }
        n -= k; r = ARC_OK;
    }
    arc_free(b);
    return r;
}

/* ================================================================ escribir flujos */
static int sw_emite(void *ctx, const uint8_t *p, uint32_t n)
{
    struct arc_sw *s = (struct arc_sw *)ctx;
    if (s->esc(s->ctx, s->pos, p, n)) return -1;
    s->pos += n;
    return 0;
}
int arc_sw_ini(struct arc_sw *s, arc_escribe_fn esc, void *ctx, int gzip, int nivel, const char *nombre_gz, uint32_t mtime)
{
    zero(s, sizeof *s);
    s->esc = esc; s->ctx = ctx;
    if (!gzip) return ARC_OK;
    s->d = (struct adef *)arc_alloc(sizeof *s->d);
    if (!s->d) return ARC_E_MEMORIA;
    adef_ini(s->d, nivel, sw_emite, s);
    uint8_t h[10 + 256];
    int k = arc_gz_escribe_cabecera(h, sizeof h, nombre_gz, mtime);
    if (k < 0) k = arc_gz_escribe_cabecera(h, sizeof h, 0, mtime);
    if (sw_emite(s, h, (uint32_t)k)) return s->err = ARC_E_ESCRIBIR;
    return ARC_OK;
}
int arc_sw_escribe(struct arc_sw *s, const void *p, uint32_t n)
{
    if (s->err) return s->err;
    if (!s->d) { if (sw_emite(s, (const uint8_t *)p, n)) s->err = ARC_E_ESCRIBIR; return s->err; }
    s->crc = arc_crc32(s->crc, p, n); s->isize += n;
    if (adef_escribe(s->d, (const uint8_t *)p, n)) s->err = ARC_E_ESCRIBIR;
    return s->err;
}
int arc_sw_fin(struct arc_sw *s)
{
    if (s->err) return s->err;
    if (!s->d) return ARC_OK;
    if (adef_fin(s->d)) return s->err = ARC_E_ESCRIBIR;
    uint8_t t[8];
    for (int i = 0; i < 4; i++) { t[i] = (uint8_t)(s->crc >> (8 * i)); t[4 + i] = (uint8_t)(s->isize >> (8 * i)); }
    if (sw_emite(s, t, 8)) s->err = ARC_E_ESCRIBIR;
    return s->err;
}
void arc_sw_libera(struct arc_sw *s) { if (s->d) arc_free(s->d); s->d = 0; }

int arc_tar_mete(struct arc_sw *s, const char *nombre, int carpeta, uint64_t mtime, uint32_t modo, const struct arc_fuente *src,
                 arc_progreso_fn prog, void *pctx)
{
    uint64_t tam = (!carpeta && src) ? src->tam : 0;
    uint8_t *b = (uint8_t *)arc_alloc(ARC_TROZO);
    if (!b) return ARC_E_MEMORIA;
    int r = arc_tar_cabecera(b, ARC_TROZO, nombre, carpeta, tam, mtime, modo);
    if (r < 0) { arc_free(b); return r; }
    r = arc_sw_escribe(s, b, (uint32_t)r);
    uint64_t off = 0;
    while (!r && off < tam) {
        uint32_t k = mn(tam - off, ARC_TROZO);
        int q = src->lee(src->ctx, off, b, k);
        if (q != (int)k) { r = ARC_E_LEER; break; }
        r = arc_sw_escribe(s, b, k);
        off += k;
        if (!r && prog && prog(pctx, k)) r = ARC_E_CANCELA;
    }
    uint32_t rel = (uint32_t)arc_tar_relleno(tam);
    if (!r && rel) { zero(b, rel); r = arc_sw_escribe(s, b, rel); }
    arc_free(b);
    return r;
}
int arc_tar_cierra(struct arc_sw *s)
{
    uint8_t z[512]; zero(z, sizeof z);
    int r = arc_sw_escribe(s, z, 512);
    if (!r) r = arc_sw_escribe(s, z, 512);
    return r;
}

/* ================================================================ meter en un ZIP */
struct zm { struct arc_zipw *w; struct arc_cifra *c; uint8_t *tmp; uint64_t comp; };
static int zm_emite(void *ctx, const uint8_t *p, uint32_t n)
{
    struct zm *m = (struct zm *)ctx;
    while (n) {
        uint32_t k = n < ADEF_OBUF ? n : ADEF_OBUF;
        const uint8_t *q = p;
        if (m->c) { cpy(m->tmp, p, k); arc_cifra_aes(m->c, m->tmp, k); q = m->tmp; }
        if (m->w->esc(m->w->ctx, m->w->pos, q, k)) return -1;
        m->w->pos += k; m->comp += k; p += k; n -= k;
    }
    return 0;
}
int arc_zip_mete(struct arc_zipw *w, const char *nombre, int carpeta, uint32_t fecha, uint32_t modo, const struct arc_fuente *src,
                 int nivel, const char *clave, const uint8_t *sal, arc_progreso_fn prog, void *pctx)
{
    uint64_t tam = (!carpeta && src) ? src->tam : 0;
    int cifra = !carpeta && clave && *clave && sal;
    int metodo = (carpeta || nivel <= 0 || tam == 0) ? 0 : 8;
    int r = arc_zipw_entrada(w, nombre, carpeta, fecha, modo, metodo, cifra, tam >= 0xF0000000ull);
    if (r) return r;
    if (carpeta) return arc_zipw_cierra(w, 0, 0, 0);
    struct zm m; zero(&m, sizeof m); m.w = w;
    struct adef *d = 0;
    uint8_t *b = (uint8_t *)arc_alloc(ARC_TROZO);
    if (!b) return ARC_E_MEMORIA;
    if (cifra) {
        m.c = (struct arc_cifra *)arc_alloc(sizeof *m.c);
        m.tmp = (uint8_t *)arc_alloc(ADEF_OBUF);
        if (!m.c || !m.tmp) { r = ARC_E_MEMORIA; goto fin; }
        uint8_t v[2];
        arc_aes_zip_nuevo(m.c, clave, sal, v);
        if (w->esc(w->ctx, w->pos, sal, 16) || w->esc(w->ctx, w->pos + 16, v, 2)) { r = ARC_E_ESCRIBIR; goto fin; }
        w->pos += 18; m.comp += 18;
    }
    if (metodo == 8) {
        d = (struct adef *)arc_alloc(sizeof *d);
        if (!d) { r = ARC_E_MEMORIA; goto fin; }
        adef_ini(d, nivel, zm_emite, &m);
    }
    uint32_t crc = 0; uint64_t off = 0;
    while (off < tam) {
        uint32_t k = mn(tam - off, ARC_TROZO);
        int q = src->lee(src->ctx, off, b, k);
        if (q != (int)k) { r = ARC_E_LEER; goto fin; }
        crc = arc_crc32(crc, b, k);
        if (d) { if (adef_escribe(d, b, k)) { r = ARC_E_ESCRIBIR; goto fin; } }
        else if (zm_emite(&m, b, k)) { r = ARC_E_ESCRIBIR; goto fin; }
        off += k;
        if (prog && prog(pctx, k)) { r = ARC_E_CANCELA; goto fin; }
    }
    if (d && adef_fin(d)) { r = ARC_E_ESCRIBIR; goto fin; }
    if (m.c) {
        uint8_t mac[10];
        arc_aes_zip_mac(m.c, mac);
        if (w->esc(w->ctx, w->pos, mac, 10)) { r = ARC_E_ESCRIBIR; goto fin; }
        w->pos += 10; m.comp += 10;
    }
    r = arc_zipw_cierra(w, crc, tam, m.comp);
fin:
    if (d) arc_free(d);
    if (m.c) { zero(m.c, sizeof *m.c); arc_free(m.c); }
    if (m.tmp) arc_free(m.tmp);
    arc_free(b);
    if (r && !w->err) w->err = r;
    return r;
}
