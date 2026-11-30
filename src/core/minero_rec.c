/* SOMA_417_MINERO: recuperar archivos borrados (ver minero_rec.h). */
#include "minero_rec.h"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t k = 0; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } if (cap) d[k] = 0; }
static void cat(char *d, const char *s, uint32_t cap) { uint32_t i = sl(d), j = 0; while (s && s[j] && i + 1 < cap) d[i++] = s[j++]; if (cap) d[i < cap ? i : cap - 1] = 0; }
static void set0(void *p, uint32_t n) { uint8_t *a = p; while (n--) *a++ = 0; }
static void mcpy(void *d, const void *s, uint32_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; }
static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t u64(const uint8_t *p) { return (uint64_t)u32(p) | (uint64_t)u32(p + 4) << 32; }

const char *mr_estado_nombre(int e) { return e == MR_BUENO ? "bueno" : e == MR_DUDOSO ? "dudoso" : "perdido"; }
const char *mr_nota(int n)
{
    switch (n) {
    case MR_NOTA_OCUPADO: return "parte de su sitio lo usa ya otro archivo";
    case MR_NOTA_SUPUESTO: return "se supone que estaba seguido (al borrar se perdio la cadena)";
    case MR_NOTA_SIN_SITIO: return "no queda donde estaban los datos";
    case MR_NOTA_COMPRIMIDO: return "estaba comprimido (NTFS): no se puede rescatar asi";
    case MR_NOTA_FUERA: return "apunta fuera del disco";
    case MR_NOTA_LISTA: return "sus datos estaban en otro registro del MFT";
    default: return "";
    }
}

/* ---------------------------------------------------------------- E/S */
static int rd(const struct mn_io *io, uint64_t lba, uint32_t n, void *buf)
{
    uint8_t *b = buf;
    while (n) {
        uint32_t k = n > 128u ? 128u : n;
        if (lba + k > io->sectores) return -1;
        if (io->read(io->ctx, lba, k, b)) return -1;
        lba += k; n -= k; b += (uint64_t)k * 512u;
    }
    return 0;
}

/* ---------------------------------------------------------------- la lista */
static int pool_pon(struct mr_lista *l, const void *d, uint32_t n, uint32_t *off)
{
    if (l->pn + n + 1u > l->pcap) {
        uint32_t nc = l->pcap ? l->pcap * 2u : 65536u;
        while (nc < l->pn + n + 1u) nc *= 2u;
        uint8_t *p = l->alloc(nc);
        if (!p) return MN_E_NOMEM;
        if (l->pool) { mcpy(p, l->pool, l->pn); l->free(l->pool); }
        l->pool = p; l->pcap = nc;
    }
    *off = l->pn;
    if (n) mcpy(l->pool + l->pn, d, n);
    l->pn += n;
    l->pool[l->pn++] = 0;
    return 0;
}
static struct mr_item *item_nuevo(struct mr_lista *l)
{
    if (l->n >= MR_MAX) { l->demasiados++; return 0; }
    if (l->n == l->cap) {
        uint32_t nc = l->cap ? l->cap * 2u : 256u;
        struct mr_item *p = l->alloc(nc * (uint32_t)sizeof *p);
        if (!p) return 0;
        if (l->it) { mcpy(p, l->it, l->n * (uint32_t)sizeof *p); l->free(l->it); }
        l->it = p; l->cap = nc;
    }
    struct mr_item *x = &l->it[l->n];
    set0(x, sizeof *x);
    return x;
}
void mr_libera(struct mr_lista *l)
{
    if (l->it) l->free(l->it);
    if (l->pool) l->free(l->pool);
    l->it = 0; l->pool = 0; l->n = l->cap = l->pn = l->pcap = 0;
}
const char *mr_ruta(const struct mr_lista *l, uint32_t i) { return i < l->n ? (const char *)l->pool + l->it[i].ruta : ""; }

/* UTF-16LE a UTF-8 */
static uint32_t utf16_a_8(const uint8_t *s, uint32_t n, char *o, uint32_t cap)
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t c = u16(s + 2 * i);
        if (c == 0) break;
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < n) { uint32_t d = u16(s + 2 * i + 2); if (d >= 0xDC00 && d < 0xE000) { c = 0x10000u + ((c - 0xD800u) << 10) + (d - 0xDC00u); i++; } }
        if (c >= 0xD800 && c < 0xE000) c = '_';
        if (c == '/' || c < 32) c = '_';
        char t[4]; uint32_t m;
        if (c < 0x80) { t[0] = (char)c; m = 1; }
        else if (c < 0x800) { t[0] = (char)(0xC0 | c >> 6); t[1] = (char)(0x80 | (c & 63)); m = 2; }
        else if (c < 0x10000) { t[0] = (char)(0xE0 | c >> 12); t[1] = (char)(0x80 | (c >> 6 & 63)); t[2] = (char)(0x80 | (c & 63)); m = 3; }
        else { t[0] = (char)(0xF0 | c >> 18); t[1] = (char)(0x80 | (c >> 12 & 63)); t[2] = (char)(0x80 | (c >> 6 & 63)); t[3] = (char)(0x80 | (c & 63)); m = 4; }
        if (k + m + 1 > cap) break;
        for (uint32_t j = 0; j < m; j++) o[k++] = t[j];
    }
    o[k] = 0;
    return k;
}

/* un borrado encontrado: ruta completa (o, en NTFS, solo el nombre y el padre), tramos o datos */
static int apunta(struct mr_lista *l, const char *ruta, uint64_t tam, int64_t mtime, uint64_t id, uint32_t padre,
                  const struct mr_tramo *t, uint32_t nt, const uint8_t *res, uint32_t nres, int estado, int nota)
{
    struct mr_item *x = item_nuevo(l);
    if (!x) return l->demasiados ? 0 : MN_E_NOMEM;
    if (pool_pon(l, ruta, sl(ruta), &x->ruta)) return MN_E_NOMEM;
    if (res) { if (pool_pon(l, res, nres, &x->datos)) return MN_E_NOMEM; x->ndatos = nres; x->residente = 1; }
    else if (nt) {
        uint32_t al = (8u - (l->pn & 7u)) & 7u;                          /* tramos alineados */
        if (al) { uint8_t z[8] = { 0 }; uint32_t o; if (pool_pon(l, z, al - 1u, &o)) return MN_E_NOMEM; }
        if (pool_pon(l, t, nt * (uint32_t)sizeof *t, &x->datos)) return MN_E_NOMEM;
        x->ndatos = nt;
    }
    x->tam = tam; x->mtime = mtime; x->id = id; x->padre = padre; x->estado = (uint8_t)estado; x->nota = (uint8_t)nota;
    l->n++;
    if (estado == MR_BUENO) l->buenos++; else if (estado == MR_DUDOSO) l->dudosos++; else l->perdidos++;
    return 0;
}
/* SOMA_418_MINERO: lo encontrado por firmas (un trozo seguido del disco) */
int mr_pon(struct mr_lista *l, const char *ruta, uint64_t tam, uint64_t sec, int estado, int nota)
{
    struct mr_tramo t = { sec, (tam + 511u) / 512u };
    return apunta(l, ruta, tam, 0, sec, 0, &t, 1, 0, 0, estado, nota);
}
static const struct mr_tramo *tramos(const struct mr_lista *l, const struct mr_item *x) { return (const struct mr_tramo *)(const void *)(l->pool + x->datos); }

/* ---------------------------------------------------------------- una cache pequena de sectores (FAT, mapa de bits) */
struct cache { uint64_t sec; int ok; uint8_t b[4096]; };
static const uint8_t *cache_sec(const struct mn_io *io, struct cache *c, uint64_t sec)   /* los 4 KiB que empiezan en sec & ~7 */
{
    uint64_t s = sec & ~(uint64_t)7;
    if (c->ok && c->sec == s) return c->b + (sec - s) * 512u;
    uint32_t n = io->sectores - s < 8u ? (uint32_t)(io->sectores - s) : 8u;
    if (s >= io->sectores || rd(io, s, n, c->b)) { c->ok = 0; return 0; }
    c->sec = s; c->ok = 1;
    return c->b + (sec - s) * 512u;
}

/* ================================================================ FAT */
struct fat {
    const struct mn_io *io; struct mr_lista *l;
    uint32_t k, spc, bps, clusters, bits, root_sec, root_n, root_cl;   /* k: sectores de 512 por sector del FAT */
    uint64_t fat_sec, data_sec;
    uint32_t cb;                                                         /* bytes por cluster */
    struct cache c;
    uint8_t *dir; uint32_t dir_cap;
};
#define FAT_DIR_MAX (1u << 20)
struct nivel { char nom[MN_NOMBRE], sub[MN_RUTA]; uint8_t lfn[20 * 26]; };   /* por nivel, fuera de la pila */
static uint32_t fat_ent(struct fat *f, uint32_t cl)
{
    uint64_t off = f->bits == 12 ? (uint64_t)cl * 3u / 2u : f->bits == 16 ? (uint64_t)cl * 2u : (uint64_t)cl * 4u;
    uint64_t sec = f->fat_sec + off / 512u; uint32_t o = (uint32_t)(off % 512u);
    const uint8_t *p = cache_sec(f->io, &f->c, sec);
    if (!p) return 0xFFFFFFFFu;
    uint8_t b[4];
    for (int i = 0; i < 4; i++) {
        if (o + (uint32_t)i < 512u) b[i] = p[o + (uint32_t)i];
        else { const uint8_t *q = cache_sec(f->io, &f->c, sec + 1); if (!q) return 0xFFFFFFFFu; b[i] = q[o + (uint32_t)i - 512u]; p = cache_sec(f->io, &f->c, sec); if (!p) return 0xFFFFFFFFu; }
    }
    if (f->bits == 12) { uint32_t v = u16(b); return cl & 1u ? v >> 4 : v & 0xFFFu; }
    if (f->bits == 16) return u16(b);
    return u32(b) & 0x0FFFFFFFu;
}
static int fat_fin(struct fat *f, uint32_t v) { return f->bits == 12 ? v >= 0xFF8u : f->bits == 16 ? v >= 0xFFF8u : v >= 0x0FFFFFF8u; }
static uint64_t cl_sec(struct fat *f, uint32_t cl) { return f->data_sec + (uint64_t)(cl - 2u) * f->spc * f->k; }
/* lee una carpeta entera al buffer: viva (cadena de la FAT) o borrada (seguida, mientras sus clusters esten libres) */
static int64_t fat_lee_dir(struct fat *f, uint32_t cl, int borrada)
{
    uint64_t n = 0;
    for (uint32_t i = 0; cl >= 2u && cl < f->clusters + 2u && i < 65536u; i++) {
        if (n + f->cb > FAT_DIR_MAX) break;
        if (n + f->cb > f->dir_cap) {
            uint32_t nc = f->dir_cap ? f->dir_cap * 2u : 65536u; while (nc < n + f->cb) nc *= 2u;
            uint8_t *p = f->l->alloc(nc); if (!p) return MN_E_NOMEM;
            if (f->dir) { mcpy(p, f->dir, (uint32_t)n); f->l->free(f->dir); }
            f->dir = p; f->dir_cap = nc;
        }
        if (borrada && fat_ent(f, cl) != 0) break;
        if (rd(f->io, cl_sec(f, cl), f->spc * f->k, f->dir + n)) break;
        n += f->cb;
        if (borrada) {
            int fin = 0; for (uint32_t e = 0; e < f->cb; e += 32) if (f->dir[n - f->cb + e] == 0) fin = 1;
            if (fin || i >= 255u) break;
            cl++;
        } else {
            uint32_t nx = fat_ent(f, cl);
            if (fat_fin(f, nx) || nx < 2u) break;
            cl = nx;
        }
    }
    return (int64_t)n;
}
static uint8_t sfn_suma(const uint8_t *n)
{
    uint8_t s = 0;
    for (int i = 0; i < 11; i++) s = (uint8_t)(((s & 1) ? 0x80 : 0) + (s >> 1) + n[i]);
    return s;
}
static void sfn_texto(const uint8_t *e, uint8_t nt, char *o)                   /* nt: byte 12 (Windows: nombre o extension en minusculas) */
{
    int k = 0;
    for (int i = 0; i < 11; i++) {
        if (i == 8) { if (e[8] == ' ') break; o[k++] = '.'; }
        if (e[i] == ' ') { if (i < 8) { i = 7; continue; } break; }
        char c = (char)(e[i] >= 32 && e[i] < 127 && e[i] != '/' ? e[i] : '_');
        if (c >= 'A' && c <= 'Z' && (nt & (i < 8 ? 0x08 : 0x10))) c = (char)(c + 32);
        o[k++] = c;
    }
    o[k] = 0;
}
static int fat_dir(struct fat *f, uint32_t cl, int fija, int borrada, const char *ruta, int prof);
static int fat_entradas(struct fat *f, uint32_t n, const char *ruta, int prof)
{
    uint8_t *d = f->dir; f->dir = 0; uint32_t cap = f->dir_cap; f->dir_cap = 0;   /* la carpeta es nuestra: las de dentro usan otro */
    struct nivel *nv = f->l->alloc(sizeof *nv);
    if (!nv) { f->dir = d; f->dir_cap = cap; return MN_E_NOMEM; }
    uint8_t *lfn = nv->lfn; char *nom = nv->nom, *sub = nv->sub;
    uint32_t lfn_n = 0; uint8_t lfn_suma = 0; int lfn_ok = 0;
    int r = 0;
    for (uint32_t o = 0; o + 32u <= n && !r; o += 32u) {
        const uint8_t *e = d + o;
        if (f->l->cancelar && *f->l->cancelar) { r = MN_E_CANCELA; break; }
        if (e[0] == 0) break;
        if (e[11] == 0x0F) {                                            /* trozo de nombre largo (viene del final al principio) */
            if (lfn_n >= 20u) { lfn_n = 0; lfn_ok = 0; }
            if (!lfn_n || e[13] != lfn_suma) { lfn_n = 0; lfn_suma = e[13]; }
            /* se guarda al principio: el que viene despues va delante */
            for (uint32_t i = lfn_n * 26u; i > 0; i--) lfn[i + 25u] = lfn[i - 1u];
            mcpy(lfn, e + 1, 10); mcpy(lfn + 10, e + 14, 12); mcpy(lfn + 22, e + 28, 4);
            lfn_n++; lfn_ok = 1;
            continue;
        }
        int borrado = e[0] == 0xE5;
        uint8_t at = e[11];
        if ((at & 0x08) || (e[0] == '.' && !borrado)) { lfn_n = 0; lfn_ok = 0; continue; }
        /* el nombre: el largo si su suma cuadra (en un borrado, probando la primera letra perdida) */
        uint8_t sfn[11]; mcpy(sfn, e, 11);
        int con_lfn = 0;
        if (lfn_ok && lfn_n) {
            if (!borrado) con_lfn = sfn_suma(sfn) == lfn_suma;
            else for (int c = 0x21; c < 0x7F && !con_lfn; c++) { sfn[0] = (uint8_t)c; if (sfn_suma(sfn) == lfn_suma) con_lfn = 1; }
        }
        if (con_lfn) utf16_a_8(lfn, lfn_n * 13u, nom, MN_NOMBRE);
        else { if (borrado) sfn[0] = '_'; sfn_texto(sfn, e[12], nom); }
        lfn_n = 0; lfn_ok = 0;
        if (!nom[0] || (borrado && nom[0] == '.')) continue;
        uint32_t first = u16(e + 26) | (f->bits == 32 ? (uint32_t)u16(e + 20) << 16 : 0u);
        cpy(sub, ruta, MN_RUTA); if (sl(sub) > 1) cat(sub, "/", MN_RUTA); else cpy(sub, "/", MN_RUTA); cat(sub, nom, MN_RUTA);
        if (at & 0x10) {
            if (prof < 24 && first >= 2u && first < f->clusters + 2u) r = fat_dir(f, first, 0, borrado, sub, prof + 1);
            continue;
        }
        if (!borrado) continue;
        uint64_t tam = u32(e + 28);
        int64_t mt = mn_dos_unix((uint32_t)u16(e + 24) << 16 | u16(e + 22));
        uint32_t nc = (uint32_t)((tam + f->cb - 1u) / f->cb);
        if (!tam) { r = apunta(f->l, sub, 0, mt, o, 0, 0, 0, 0, 0, MR_BUENO, 0); continue; }
        if (first < 2u || first >= f->clusters + 2u || first + (uint64_t)nc > f->clusters + 2u) { r = apunta(f->l, sub, tam, mt, o, 0, 0, 0, 0, 0, MR_PERDIDO, first < 2u ? MR_NOTA_SIN_SITIO : MR_NOTA_FUERA); continue; }
        int ocupado = 0;
        for (uint32_t i = 0; i < nc && !ocupado; i++) if (fat_ent(f, first + i) != 0) ocupado = 1;
        struct mr_tramo t = { cl_sec(f, first), (tam + 511u) / 512u };
        r = apunta(f->l, sub, tam, mt, o, 0, &t, 1, 0, 0, ocupado ? MR_DUDOSO : MR_BUENO, ocupado ? MR_NOTA_OCUPADO : nc > 1 ? MR_NOTA_SUPUESTO : 0);
    }
    if (f->dir) f->l->free(f->dir);
    f->dir = d; f->dir_cap = cap;
    f->l->free(nv);
    return r;
}
static int fat_dir(struct fat *f, uint32_t cl, int fija, int borrada, const char *ruta, int prof)
{
    f->l->vistos++;
    int64_t n;
    if (fija) {                                                          /* raiz de FAT12/16: zona fija */
        uint32_t bytes = f->root_n * 512u;
        if (bytes > f->dir_cap) { uint8_t *p = f->l->alloc(bytes); if (!p) return MN_E_NOMEM; if (f->dir) f->l->free(f->dir); f->dir = p; f->dir_cap = bytes; }
        if (rd(f->io, f->root_sec, f->root_n, f->dir)) return MN_E_IO;
        n = bytes;
    } else n = fat_lee_dir(f, cl, borrada);
    if (n < 0) return (int)n;
    return fat_entradas(f, (uint32_t)n, ruta, prof);
}
static int busca_fat(const struct mn_io *io, struct mr_lista *l, const uint8_t *b)
{
    struct fat *f = l->alloc(sizeof *f);
    if (!f) return MN_E_NOMEM;
    set0(f, sizeof *f);
    f->io = io; f->l = l;
    f->bps = u16(b + 11); f->spc = b[13];
    uint32_t rsv = u16(b + 14), nf = b[16], rootent = u16(b + 17), tot = u16(b + 19) ? u16(b + 19) : u32(b + 32);
    uint32_t fsz = u16(b + 22) ? u16(b + 22) : u32(b + 36);
    int r = 0;
    if (f->bps < 512 || f->bps > 4096 || (f->bps & (f->bps - 1)) || !f->spc || !nf || !fsz) { l->free(f); return MN_E_NOFS; }
    f->k = f->bps / 512u;
    uint32_t root_s = (rootent * 32u + f->bps - 1u) / f->bps;
    uint32_t data = rsv + nf * fsz + root_s;
    if (tot <= data) { l->free(f); return MN_E_NOFS; }
    f->clusters = (tot - data) / f->spc;
    f->bits = f->clusters < 4085u ? 12 : f->clusters < 65525u ? 16 : 32;
    f->fat_sec = (uint64_t)rsv * f->k; f->data_sec = (uint64_t)data * f->k;
    f->root_sec = (rsv + nf * fsz) * f->k; f->root_n = root_s * f->k; f->root_cl = u32(b + 44);
    f->cb = f->spc * f->bps;
    if (f->cb > 256u * 1024u) { l->free(f); return MN_E_UNSUP; }
    l->tipo = MN_FAT;
    r = f->bits == 32 ? fat_dir(f, f->root_cl, 0, 0, "/", 0) : fat_dir(f, 0, 1, 0, "/", 0);
    if (f->dir) l->free(f->dir);
    l->free(f);
    return r;
}

/* ================================================================ exFAT */
struct xf {
    const struct mn_io *io; struct mr_lista *l;
    uint32_t k, spc_sh, clusters, cb;
    uint64_t fat_sec, heap_sec;
    uint32_t bm_cl; uint64_t bm_len;
    struct cache cf, cb_;
    uint8_t *dir; uint32_t dir_cap;
};
static uint64_t x_sec(struct xf *x, uint32_t cl) { return x->heap_sec + ((uint64_t)(cl - 2u) << x->spc_sh) * x->k; }
static uint32_t x_fat(struct xf *x, uint32_t cl)
{
    const uint8_t *p = cache_sec(x->io, &x->cf, x->fat_sec + (uint64_t)cl * 4u / 512u);
    return p ? u32(p + (cl * 4u) % 512u) : 0xFFFFFFFFu;
}
static int x_libre(struct xf *x, uint32_t cl)                            /* 1 libre, 0 usado, -1 no se sabe */
{
    if (!x->bm_cl || cl < 2u) return -1;
    uint64_t bit = cl - 2u, byte = bit / 8u;
    if (byte >= x->bm_len) return -1;
    uint64_t off = byte;                                                 /* el mapa de bits es seguido (lo normal) */
    uint64_t sec = x_sec(x, x->bm_cl) + off / 512u;
    const uint8_t *p = cache_sec(x->io, &x->cb_, sec);
    if (!p) return -1;
    return !(p[off % 512u] >> (bit % 8u) & 1u);
}
static int64_t x_lee_dir(struct xf *x, uint32_t cl, uint64_t len, int nofat, int borrada)
{
    uint64_t n = 0, max = len ? len : (uint64_t)FAT_DIR_MAX;
    if (max > FAT_DIR_MAX) max = FAT_DIR_MAX;
    for (uint32_t i = 0; cl >= 2u && cl < x->clusters + 2u && n < max && i < 65536u; i++) {
        if (n + x->cb > x->dir_cap) {
            uint32_t nc = x->dir_cap ? x->dir_cap * 2u : 65536u; while (nc < n + x->cb) nc *= 2u;
            uint8_t *p = x->l->alloc(nc); if (!p) return MN_E_NOMEM;
            if (x->dir) { mcpy(p, x->dir, (uint32_t)n); x->l->free(x->dir); }
            x->dir = p; x->dir_cap = nc;
        }
        if (rd(x->io, x_sec(x, cl), x->cb / 512u, x->dir + n)) break;
        n += x->cb;
        if (nofat || borrada) cl++;
        else { uint32_t nx = x_fat(x, cl); if (nx < 2u || nx >= 0xFFFFFFF7u) break; cl = nx; }
    }
    return (int64_t)n;
}
static int x_dir(struct xf *x, uint32_t cl, uint64_t len, int nofat, int borrada, const char *ruta, int prof);
/* un borrado en cadena de la FAT: si la cadena sigue ahi (Windows no la borra), de nc clusters y todos libres, es exacta */
static int x_cadena(struct xf *x, uint32_t first, uint64_t nc, uint64_t tam, const char *ruta, int64_t mt, uint64_t id, int *r)
{
    struct mr_tramo *t = x->l->alloc(512u * (uint32_t)sizeof *t);
    if (!t) return 0;
    uint32_t nt = 0, cl = first; uint64_t i = 0; int ok = 1;
    for (; i < nc; i++) {
        if (cl < 2u || cl >= x->clusters + 2u || x_libre(x, cl) != 1) { ok = 0; break; }
        uint64_t s = x_sec(x, cl), n = x->cb / 512u;
        if (nt && t[nt - 1].sec + t[nt - 1].n == s) t[nt - 1].n += n;
        else { if (nt == 512u) { ok = 0; break; } t[nt].sec = s; t[nt].n = n; nt++; }
        uint32_t nx = x_fat(x, cl);
        if (i + 1 < nc && (nx < 2u || nx >= 0xFFFFFFF7u)) { ok = 0; break; }
        if (i + 1 == nc && nx != 0xFFFFFFFFu) { ok = 0; break; }
        cl = nx;
    }
    if (ok) {                                                            /* el ultimo tramo, recortado al tamano */
        uint64_t total = 0; for (uint32_t k = 0; k < nt; k++) total += t[k].n;
        uint64_t sobra = total - (tam + 511u) / 512u;
        t[nt - 1].n -= sobra;
        *r = apunta(x->l, ruta, tam, mt, id, 0, t, nt, 0, 0, MR_BUENO, 0);
    }
    x->l->free(t);
    return ok;
}
static int x_entradas(struct xf *x, uint32_t n, const char *ruta, int prof)
{
    uint8_t *d = x->dir; x->dir = 0; uint32_t cap = x->dir_cap; x->dir_cap = 0;
    struct nivel *nv = x->l->alloc(sizeof *nv);
    if (!nv) { x->dir = d; x->dir_cap = cap; return MN_E_NOMEM; }
    char *nom = nv->nom, *sub = nv->sub;
    int r = 0;
    for (uint32_t o = 0; o + 32u <= n && !r; o += 32u) {
        const uint8_t *e = d + o;
        if (x->l->cancelar && *x->l->cancelar) { r = MN_E_CANCELA; break; }
        if (e[0] == 0) break;
        if ((e[0] & 0x7Fu) != 0x05u) continue;                         /* solo el principio de un grupo de archivo */
        int borrado = !(e[0] & 0x80u);
        uint32_t sec = e[1];
        if (sec < 2u || sec > 18u || o + 32u * (sec + 1u) > n) continue;
        const uint8_t *s = e + 32;
        if ((s[0] & 0x7Fu) != 0x40u || (int)!(s[0] & 0x80u) != borrado) continue;
        uint32_t nl = s[3];
        uint8_t *nb = nv->lfn; uint32_t got = 0;
        for (uint32_t i = 2; i <= sec && got < nl; i++) {
            const uint8_t *q = e + 32u * i;
            if ((q[0] & 0x7Fu) != 0x41u) break;
            for (uint32_t c = 0; c < 15u && got < nl; c++, got++) { nb[got * 2] = q[2 + c * 2]; nb[got * 2 + 1] = q[3 + c * 2]; }
        }
        if (!got) continue;
        utf16_a_8(nb, got, nom, MN_NOMBRE);
        cpy(sub, ruta, MN_RUTA); if (sl(sub) > 1) cat(sub, "/", MN_RUTA); else cpy(sub, "/", MN_RUTA); cat(sub, nom, MN_RUTA);
        uint16_t at = u16(e + 4);
        int nofat = (s[1] >> 1) & 1;
        uint32_t first = u32(s + 20); uint64_t tam = u64(s + 24);
        if (at & 0x10) {
            if (prof < 24 && first >= 2u && first < x->clusters + 2u) r = x_dir(x, first, tam, nofat, borrado, sub, prof + 1);
            o += 32u * sec; continue;
        }
        if (borrado) {
            int64_t mt = mn_dos_unix(u32(e + 12));
            uint64_t nc = (tam + x->cb - 1u) / x->cb;
            if (!tam) r = apunta(x->l, sub, 0, mt, o, 0, 0, 0, 0, 0, MR_BUENO, 0);
            else if (first < 2u || first >= x->clusters + 2u || first + nc > (uint64_t)x->clusters + 2u)
                r = apunta(x->l, sub, tam, mt, o, 0, 0, 0, 0, 0, MR_PERDIDO, first < 2u ? MR_NOTA_SIN_SITIO : MR_NOTA_FUERA);
            else if (!nofat && nc > 1u && x_cadena(x, first, nc, tam, sub, mt, o, &r)) { /* la cadena de la FAT seguia entera */ }
            else {
                /* seguido: si era de clusters seguidos (NoFatChain) se sabe; si no, es una suposicion (y suele estar troceado) */
                int ocupado = 0;
                for (uint64_t i = 0; i < nc && !ocupado; i++) if (x_libre(x, first + (uint32_t)i) == 0) ocupado = 1;
                struct mr_tramo t = { x_sec(x, first), (tam + 511u) / 512u };
                int supuesto = !nofat && nc > 1u;
                int nota = ocupado ? MR_NOTA_OCUPADO : supuesto ? MR_NOTA_SUPUESTO : 0;
                r = apunta(x->l, sub, tam, mt, o, 0, &t, 1, 0, 0, ocupado || supuesto ? MR_DUDOSO : MR_BUENO, nota);
            }
        }
        o += 32u * sec;
    }
    if (x->dir) x->l->free(x->dir);
    x->dir = d; x->dir_cap = cap;
    x->l->free(nv);
    return r;
}
static int x_dir(struct xf *x, uint32_t cl, uint64_t len, int nofat, int borrada, const char *ruta, int prof)
{
    x->l->vistos++;
    int64_t n = x_lee_dir(x, cl, len, nofat, borrada);
    if (n < 0) return (int)n;
    return x_entradas(x, (uint32_t)n, ruta, prof);
}
static int busca_exfat(const struct mn_io *io, struct mr_lista *l, const uint8_t *b)
{
    struct xf *x = l->alloc(sizeof *x);
    if (!x) return MN_E_NOMEM;
    set0(x, sizeof *x);
    x->io = io; x->l = l;
    uint32_t bps_sh = b[108]; x->spc_sh = b[109];
    if (bps_sh < 9 || bps_sh > 12 || x->spc_sh > 16) { l->free(x); return MN_E_NOFS; }
    x->k = 1u << (bps_sh - 9u);
    x->fat_sec = (uint64_t)u32(b + 80) * x->k; x->heap_sec = (uint64_t)u32(b + 88) * x->k; x->clusters = u32(b + 92);
    x->cb = 512u * x->k << x->spc_sh;
    if (x->cb > 1024u * 1024u) { l->free(x); return MN_E_UNSUP; }
    uint32_t root = u32(b + 96);
    l->tipo = MN_EXFAT;
    /* el mapa de bits: entrada 0x81 de la raiz */
    int64_t n = x_lee_dir(x, root, 0, 0, 0);
    if (n > 0) for (uint32_t o = 0; o + 32u <= (uint32_t)n; o += 32u) if (x->dir[o] == 0x81) { x->bm_cl = u32(x->dir + o + 20); x->bm_len = u64(x->dir + o + 24); break; }
    int r = x_dir(x, root, 0, 0, 0, "/", 0);
    if (x->dir) l->free(x->dir);
    l->free(x);
    return r;
}

/* ================================================================ NTFS */
struct run { uint64_t vcn, lcn, n; };                                    /* lcn = MR_HUECO: hueco */
struct nt {
    const struct mn_io *io; struct mr_lista *l;
    uint32_t k, spc, rs, cbytes;                                         /* k: sectores de 512 por sector; rs: bytes por registro */
    struct run *mft; uint32_t nmft;
    struct run *bm; uint32_t nbm; uint64_t bm_len;
    struct cache cb;
    uint64_t registros;
    /* carpetas: registro -> padre y nombre (ordenadas: el MFT se recorre en orden) */
    uint32_t *dreg, *dpad, *dnom; uint32_t nd, dcap;
    char *dpool; uint32_t dpn, dpcap;
};
static int runs_lee(const uint8_t *p, const uint8_t *fin, uint64_t vcn0, struct run *o, uint32_t max, uint32_t *n)
{
    int64_t lcn = 0; uint64_t vcn = vcn0; uint32_t k = 0;
    while (p < fin && *p) {
        uint32_t ln = *p & 15u, lo = *p >> 4; p++;
        if (!ln || ln > 8 || lo > 8 || p + ln + lo > fin) return -1;
        uint64_t len = 0; for (uint32_t i = 0; i < ln; i++) len |= (uint64_t)p[i] << (8 * i);
        p += ln;
        int64_t d = 0;
        if (lo) { for (uint32_t i = 0; i < lo; i++) d |= (int64_t)((uint64_t)p[i] << (8 * i)); if (p[lo - 1] & 0x80) d |= (int64_t)(~(uint64_t)0 << (8 * lo)); }
        p += lo;
        if (k >= max) return -2;
        o[k].vcn = vcn; o[k].n = len;
        if (lo) { lcn += d; if (lcn < 0) return -1; o[k].lcn = (uint64_t)lcn; } else o[k].lcn = MR_HUECO;
        vcn += len; k++;
    }
    *n = k;
    return 0;
}
static int fixup(uint8_t *r, uint32_t rs)
{
    if (r[0] != 'F' || r[1] != 'I' || r[2] != 'L' || r[3] != 'E') return -1;
    uint32_t uo = u16(r + 4), un = u16(r + 6);
    if (un < 2 || uo + un * 2u > rs || (un - 1u) * 512u > rs) return -1;
    for (uint32_t i = 1; i < un; i++) {
        uint32_t p = i * 512u - 2u;
        if (r[p] != r[uo] || r[p + 1] != r[uo + 1]) return -1;
        r[p] = r[uo + i * 2u]; r[p + 1] = r[uo + i * 2u + 1];
    }
    return 0;
}
/* busca un atributo del registro: devuelve su posicion o 0 */
static const uint8_t *attr(const uint8_t *r, uint32_t rs, uint32_t tipo, int sin_nombre, const uint8_t *desde)
{
    uint32_t o = desde ? (uint32_t)(desde - r) + u32(desde + 4) : u16(r + 20);
    while (o + 16u <= rs) {
        uint32_t t = u32(r + o), len = u32(r + o + 4);
        if (t == 0xFFFFFFFFu || len < 16u || o + len > rs) return 0;
        if (t == tipo && (!sin_nombre || r[o + 9] == 0)) return r + o;
        o += len;
    }
    return 0;
}
static int nt_mft_lee(struct nt *t, uint64_t rec, uint8_t *b)            /* un registro (con fixup) */
{
    uint64_t byte = rec * t->rs, vcn = byte / t->cbytes;
    for (uint32_t i = 0; i < t->nmft; i++) {
        const struct run *u = &t->mft[i];
        if (vcn >= u->vcn && vcn < u->vcn + u->n) {
            if (u->lcn == MR_HUECO) return -1;
            uint64_t sec = ((u->lcn + (vcn - u->vcn)) * t->cbytes + byte % t->cbytes) / 512u;
            if (rd(t->io, sec, t->rs / 512u, b)) return -1;
            return fixup(b, t->rs);
        }
    }
    return -1;
}
static int nt_cl_usado(struct nt *t, uint64_t lcn)                       /* 1 usado, 0 libre, -1 no se sabe */
{
    uint64_t byte = lcn / 8u;
    if (!t->nbm || byte >= t->bm_len) return -1;
    uint64_t vcn = byte / t->cbytes;
    for (uint32_t i = 0; i < t->nbm; i++) {
        const struct run *u = &t->bm[i];
        if (vcn >= u->vcn && vcn < u->vcn + u->n) {
            if (u->lcn == MR_HUECO) return 0;
            uint64_t off = (u->lcn + (vcn - u->vcn)) * t->cbytes + byte % t->cbytes;
            const uint8_t *p = cache_sec(t->io, &t->cb, off / 512u);
            if (!p) return -1;
            return p[off % 512u] >> (lcn % 8u) & 1u;
        }
    }
    return -1;
}
static int nt_carpeta(struct nt *t, uint32_t rec, uint32_t padre, const char *nom)
{
    if (t->nd == t->dcap) {
        uint32_t nc = t->dcap ? t->dcap * 2u : 1024u;
        uint32_t *a = t->l->alloc(nc * 4u), *b = t->l->alloc(nc * 4u), *c = t->l->alloc(nc * 4u);
        if (!a || !b || !c) { if (a) t->l->free(a); if (b) t->l->free(b); if (c) t->l->free(c); return MN_E_NOMEM; }
        if (t->dreg) { mcpy(a, t->dreg, t->nd * 4u); mcpy(b, t->dpad, t->nd * 4u); mcpy(c, t->dnom, t->nd * 4u); t->l->free(t->dreg); t->l->free(t->dpad); t->l->free(t->dnom); }
        t->dreg = a; t->dpad = b; t->dnom = c; t->dcap = nc;
    }
    uint32_t n = sl(nom);
    if (t->dpn + n + 1u > t->dpcap) {
        uint32_t nc = t->dpcap ? t->dpcap * 2u : 65536u; while (nc < t->dpn + n + 1u) nc *= 2u;
        char *p = t->l->alloc(nc); if (!p) return MN_E_NOMEM;
        if (t->dpool) { mcpy(p, t->dpool, t->dpn); t->l->free(t->dpool); }
        t->dpool = p; t->dpcap = nc;
    }
    t->dreg[t->nd] = rec; t->dpad[t->nd] = padre; t->dnom[t->nd] = t->dpn;
    mcpy(t->dpool + t->dpn, nom, n + 1u); t->dpn += n + 1u;
    t->nd++;
    return 0;
}
static int nt_busca_carpeta(struct nt *t, uint32_t rec)
{
    uint32_t a = 0, b = t->nd;
    while (a < b) { uint32_t m = (a + b) / 2u; if (t->dreg[m] < rec) a = m + 1u; else b = m; }
    return a < t->nd && t->dreg[a] == rec ? (int)a : -1;
}
static void nt_ruta(struct nt *t, uint32_t padre, const char *nom, char *o, uint32_t cap)
{
    const char *seg[40]; int ns = 0, ok = 1;
    uint32_t p = padre;
    while (p != 5u && ns < 40) {
        int i = nt_busca_carpeta(t, p);
        if (i < 0) { ok = 0; break; }
        seg[ns++] = t->dpool + t->dnom[i];
        if (t->dpad[i] == p) { ok = 0; break; }
        p = t->dpad[i];
    }
    if (ns >= 40) ok = 0;
    o[0] = 0;
    if (!ok) cat(o, "/(sin carpeta)", cap);
    for (int i = ns - 1; i >= 0; i--) { cat(o, "/", cap); cat(o, seg[i], cap); }
    cat(o, "/", cap); cat(o, nom, cap);
}
#define NT_RUNS 512
static int busca_ntfs(const struct mn_io *io, struct mr_lista *l, const uint8_t *b)
{
    struct nt *t = l->alloc(sizeof *t);
    if (!t) return MN_E_NOMEM;
    set0(t, sizeof *t);
    t->io = io; t->l = l;
    uint32_t bps = u16(b + 11), spc = b[13];
    if (spc > 0x80u) spc = 1u << (256u - spc);
    int8_t cpr = (int8_t)b[64];
    if (bps < 512 || bps > 4096 || (bps & (bps - 1)) || !spc) { l->free(t); return MN_E_NOFS; }
    t->k = bps / 512u; t->spc = spc; t->cbytes = bps * spc;
    t->rs = cpr < 0 ? 1u << (uint32_t)(-cpr) : (uint32_t)cpr * t->cbytes;
    if (t->rs < 512u || t->rs > 4096u) { l->free(t); return MN_E_UNSUP; }
    l->tipo = MN_NTFS;
    uint8_t *r = l->alloc(t->rs), *rr = l->alloc(t->rs);
    struct run *runs = l->alloc(NT_RUNS * (uint32_t)sizeof *runs);
    struct mr_tramo *trs = l->alloc(NT_RUNS * (uint32_t)sizeof *trs);
    t->mft = l->alloc(NT_RUNS * (uint32_t)sizeof *t->mft); t->bm = l->alloc(NT_RUNS * (uint32_t)sizeof *t->bm);
    int res = 0;
    if (!r || !rr || !runs || !trs || !t->mft || !t->bm) { res = MN_E_NOMEM; goto fin; }
    /* el propio MFT (registro 0) */
    uint64_t mft_lcn = u64(b + 48);
    if (rd(io, mft_lcn * t->cbytes / 512u, t->rs / 512u, r) || fixup(r, t->rs)) { res = MN_E_CORRUPT; goto fin; }
    {
        const uint8_t *a = attr(r, t->rs, 0x80, 1, 0);
        if (!a || !a[8]) { res = MN_E_CORRUPT; goto fin; }
        if (runs_lee(a + u16(a + 32), a + u32(a + 4), 0, t->mft, NT_RUNS, &t->nmft)) { res = MN_E_CORRUPT; goto fin; }
        t->registros = u64(a + 48) / t->rs;
    }
    /* $Bitmap (registro 6) */
    if (nt_mft_lee(t, 6, r) == 0) {
        const uint8_t *a = attr(r, t->rs, 0x80, 1, 0);
        if (a && a[8] && runs_lee(a + u16(a + 32), a + u32(a + 4), 0, t->bm, NT_RUNS, &t->nbm) == 0) t->bm_len = u64(a + 48);
        else t->nbm = 0;
    }
    l->total = t->registros;
    for (uint64_t rec = 0; rec < t->registros && rec < 0xFFFFFFFFull; rec++) {
        l->vistos = rec;
        if (l->cancelar && *l->cancelar) { res = MN_E_CANCELA; break; }
        if (nt_mft_lee(t, rec, r)) continue;
        uint16_t fl = u16(r + 22);
        if (u64(r + 32)) continue;                                       /* registro de extension */
        /* el nombre: el que no es DOS (8.3) */
        const uint8_t *fn = 0, *a = 0;
        while ((a = attr(r, t->rs, 0x30, 0, a)) != 0) {
            if (a[8]) continue;
            const uint8_t *v = a + u16(a + 20);
            if (v + 66 > r + t->rs) continue;
            if (!fn || v[65] != 2) fn = v;
        }
        if (!fn || rec < 16u) continue;
        char nom[MN_NOMBRE];
        uint32_t nl = fn[64];
        if (fn + 66 + nl * 2u > r + t->rs) continue;
        utf16_a_8(fn + 66, nl, nom, sizeof nom);
        uint32_t padre = (uint32_t)(u64(fn) & 0xFFFFFFFFFFFFull);
        if (fl & 2u) { if (nt_carpeta(t, (uint32_t)rec, padre, nom)) { res = MN_E_NOMEM; break; } continue; }
        if (fl & 1u) continue;                                           /* en uso: no esta borrado */
        int64_t mt = 0;
        const uint8_t *si = attr(r, t->rs, 0x10, 0, 0);
        if (si && !si[8]) { uint64_t ft = u64(si + u16(si + 20) + 8); mt = ft > 116444736000000000ull ? (int64_t)((ft - 116444736000000000ull) / 10000000ull) : 0; }
        const uint8_t *d = attr(r, t->rs, 0x80, 1, 0);
        int e;
        if (!d) e = apunta(l, nom, 0, mt, rec, padre, 0, 0, 0, 0, MR_PERDIDO, attr(r, t->rs, 0x20, 0, 0) ? MR_NOTA_LISTA : MR_NOTA_SIN_SITIO);
        else if (!d[8]) {                                                 /* residente: los datos estan en el registro */
            uint32_t vl = u32(d + 16), vo = u16(d + 20);
            if (d + vo + vl > r + t->rs) vl = 0;
            e = apunta(l, nom, vl, mt, rec, padre, 0, 0, d + vo, vl, MR_BUENO, 0);
        } else {
            uint64_t tam = u64(d + 48);
            uint32_t nr = 0;
            if (u16(d + 12) & 0x0001u) e = apunta(l, nom, tam, mt, rec, padre, 0, 0, 0, 0, MR_PERDIDO, MR_NOTA_COMPRIMIDO);
            else if (u64(d + 16) != 0 || runs_lee(d + u16(d + 32), d + u32(d + 4), 0, runs, NT_RUNS, &nr))
                e = apunta(l, nom, tam, mt, rec, padre, 0, 0, 0, 0, MR_PERDIDO, MR_NOTA_LISTA);
            else {
                /* a tramos de sectores, y si algun cluster ya es de otro */
                struct mr_tramo *tr = trs; uint32_t nt2 = 0; int ocupado = 0, fuera = 0;
                uint64_t quedan = (tam + 511u) / 512u;
                for (uint32_t i = 0; i < nr && quedan; i++) {
                    uint64_t ns = runs[i].n * t->cbytes / 512u; if (ns > quedan) ns = quedan;
                    if (runs[i].lcn == MR_HUECO) tr[nt2].sec = MR_HUECO;
                    else {
                        tr[nt2].sec = runs[i].lcn * t->cbytes / 512u;
                        if (tr[nt2].sec + ns > io->sectores) fuera = 1;
                        for (uint64_t c = 0; c < runs[i].n && !ocupado && !fuera; c++) if (nt_cl_usado(t, runs[i].lcn + c) == 1) ocupado = 1;
                    }
                    tr[nt2].n = ns; nt2++; quedan -= ns;
                }
                if (fuera) e = apunta(l, nom, tam, mt, rec, padre, 0, 0, 0, 0, MR_PERDIDO, MR_NOTA_FUERA);
                else e = apunta(l, nom, tam, mt, rec, padre, tr, nt2, 0, 0, ocupado ? MR_DUDOSO : MR_BUENO, ocupado ? MR_NOTA_OCUPADO : 0);
            }
        }
        if (e) { res = e; break; }
    }
    if (!res) {                                                          /* las rutas, ahora que se conocen todas las carpetas */
        char *ru = l->alloc(MN_RUTA);
        if (!ru) res = MN_E_NOMEM;
        for (uint32_t i = 0; ru && i < l->n; i++) {
            nt_ruta(t, l->it[i].padre, (const char *)l->pool + l->it[i].ruta, ru, MN_RUTA);
            uint32_t o; if (pool_pon(l, ru, sl(ru), &o)) { res = MN_E_NOMEM; break; }
            l->it[i].ruta = o;
        }
        if (ru) l->free(ru);
    }
fin:
    if (r) l->free(r);
    if (rr) l->free(rr);
    if (runs) l->free(runs);
    if (trs) l->free(trs);
    if (t->mft) l->free(t->mft);
    if (t->bm) l->free(t->bm);
    if (t->dreg) { l->free(t->dreg); l->free(t->dpad); l->free(t->dnom); }
    if (t->dpool) l->free(t->dpool);
    l->free(t);
    return res;
}

/* ================================================================ todo junto */
int mr_busca(const struct mn_io *io, struct mr_lista *l)
{
    if (!io || !io->read || !l || !l->alloc || !l->free) return MN_E_ARG;
    uint8_t *b = l->alloc(MN_CAB);
    if (!b) return MN_E_NOMEM;
    if (rd(io, 0, MN_CAB / 512u, b)) { l->free(b); return MN_E_IO; }
    int tipo = mn_detecta(b, MN_CAB), r;
    l->vistos = 0; l->total = 0;
    if (tipo == MN_NTFS) r = busca_ntfs(io, l, b);
    else if (tipo == MN_FAT) r = busca_fat(io, l, b);
    else if (tipo == MN_EXFAT) r = busca_exfat(io, l, b);
    else r = tipo == MN_EXT ? MN_E_UNSUP : MN_E_NOFS;
    l->free(b);
    return r < 0 ? r : (int)l->n;
}

int64_t mr_lee(const struct mn_io *io, const struct mr_lista *l, uint32_t i, uint64_t off, void *buf, uint32_t n)
{
    if (i >= l->n) return MN_E_ARG;
    const struct mr_item *x = &l->it[i];
    if (off >= x->tam) return 0;
    if (n > x->tam - off) n = (uint32_t)(x->tam - off);
    uint8_t *o = buf;
    if (x->residente) { uint32_t k = x->ndatos > off ? (uint32_t)(x->ndatos - off) : 0; if (k > n) k = n; mcpy(o, l->pool + x->datos + off, k); set0(o + k, n - k); return n; }
    if (!x->ndatos) return MN_E_IO;
    const struct mr_tramo *t = tramos(l, x);
    uint8_t sec[512]; int mal = 0;
    uint32_t hecho = 0;
    uint64_t base = 0; uint32_t ti = 0;
    while (hecho < n) {
        uint64_t p = off + hecho, s = p / 512u;
        while (ti < x->ndatos && s >= base + t[ti].n) { base += t[ti].n; ti++; }
        uint32_t in = (uint32_t)(p % 512u), k = 512u - in; if (k > n - hecho) k = n - hecho;
        if (ti >= x->ndatos) { set0(o + hecho, n - hecho); break; }
        uint64_t queda = base + t[ti].n - s;
        if (t[ti].sec == MR_HUECO) set0(o + hecho, k);
        else if (!in && k == 512u && n - hecho >= 1024u && queda > 1u) {   /* varios sectores seguidos de una vez */
            uint64_t m = (n - hecho) / 512u; if (m > queda) m = queda; if (m > 128u) m = 128u;
            if (rd(io, t[ti].sec + (s - base), (uint32_t)m, o + hecho)) { set0(o + hecho, (uint32_t)m * 512u); mal = 1; }
            hecho += (uint32_t)m * 512u; continue;
        } else if (rd(io, t[ti].sec + (s - base), 1, sec)) { set0(o + hecho, k); mal = 1; }
        else mcpy(o + hecho, sec + in, k);
        hecho += k;
    }
    return mal ? MN_E_IO : (int64_t)n;
}

/* ================================================================ recuperar */
static void apunta_log(struct mr_rec *r, const char *a, const char *b, const char *c)
{
    if (!r->log) return;
    char t[MN_RUTA + 200]; t[0] = 0; cat(t, a, sizeof t); cat(t, b, sizeof t); cat(t, c, sizeof t); cat(t, "\r\n", sizeof t);
    uint32_t n = sl(t);
    if (r->log_n + n + 1u > r->log_cap) return;
    mcpy(r->log + r->log_n, t, n); r->log_n += n; r->log[r->log_n] = 0;
}
static int una(const struct mn_io *io, const struct mr_lista *l, uint32_t i, struct mr_rec *r)
{
    const struct mr_item *x = &l->it[i];
    const char *orig = mr_ruta(l, i);
    /* la carpeta en el destino (cada trozo con un nombre que el destino admita) y el archivo, sin pisar nada */
    char dir[MN_RUTA], seg[MN_NOMBRE], seg2[MN_NOMBRE], dst[MN_RUTA];
    cpy(dir, r->destino, sizeof dir);
    { uint32_t dl = sl(dir); while (dl > 1 && dir[dl - 1] == '/') dir[--dl] = 0; }
    const char *p = orig; seg2[0] = 0;
    while (*p) {
        while (*p == '/') p++;
        if (!*p) break;
        const char *q = p; while (*q && *q != '/') q++;
        uint32_t k = (uint32_t)(q - p); if (k >= sizeof seg) k = sizeof seg - 1u;
        mcpy(seg, p, k); seg[k] = 0;
        (void)mn_nombre_seguro(seg, seg2, sizeof seg2);
        if (!*q) break;                                                  /* el ultimo trozo es el archivo */
        cat(dir, "/", sizeof dir); cat(dir, seg2, sizeof dir);
        if (r->d->mkdir(r->d->u, dir)) { r->errores++; apunta_log(r, "ERROR (no se pudo crear la carpeta) ", orig, ""); return 0; }
        p = q;
    }
    if (!seg2[0]) { r->errores++; return 0; }
    if (mn_nombre_libre(r->d, dir, seg2, dst, sizeof dst)) { r->renombrados++; apunta_log(r, "RENOMBRADO ", orig, ""); }
    cpy(r->actual, orig, sizeof r->actual);
    uint32_t crc = 0; uint64_t off = 0, malos = 0;
    int primero = 1;
    while (1) {
        if (r->cancelar) { if (r->d->borra) r->d->borra(r->d->u, dst); return MN_E_CANCELA; }
        uint32_t n = x->tam - off > r->buf_tam ? r->buf_tam : (uint32_t)(x->tam - off);
        if (!n && !primero) break;
        if (n) {
            int64_t k = mr_lee(io, l, i, off, r->buf, n);
            if (k == MN_E_IO) {                                          /* trozo con sectores malos: de 512 en 512 */
                for (uint32_t s = 0; s < n; s += 512u) { uint32_t m = n - s < 512u ? n - s : 512u; if (mr_lee(io, l, i, off + s, r->buf + s, m) < 0) { set0(r->buf + s, m); malos += m; } }
            } else if (k < 0) { r->errores++; apunta_log(r, "ERROR ", orig, ""); if (r->d->borra && !primero) r->d->borra(r->d->u, dst); return 0; }
        }
        if (r->d->libre) { uint64_t lb = r->d->libre(r->d->u); if (lb && lb < (uint64_t)n + 65536u) { if (r->d->borra && !primero) r->d->borra(r->d->u, dst); return MN_E_SITIO; } }
        if (r->d->escribe(r->d->u, dst, r->buf, n, primero)) { if (r->d->borra && !primero) r->d->borra(r->d->u, dst); return MN_E_DESTINO; }
        crc = mn_crc32(crc, r->buf, n);
        primero = 0; off += n; r->bytes_hechos += n;
        if (!n) break;
    }
    if (malos) { r->parciales++; r->ilegibles += malos; apunta_log(r, "CON SECTORES ILEGIBLES (a ceros) ", orig, ""); }
    if (r->d->lee && r->vbuf) {                                           /* se lee otra vez del destino */
        uint32_t c2 = 0; uint64_t o2 = 0; int bien = 1;
        while (o2 < x->tam) {
            uint32_t n = x->tam - o2 > r->buf_tam ? r->buf_tam : (uint32_t)(x->tam - o2);
            if (r->d->lee(r->d->u, dst, o2, r->vbuf, n) != (int64_t)n) { bien = 0; break; }
            c2 = mn_crc32(c2, r->vbuf, n); o2 += n;
        }
        if (bien && c2 == crc) r->verificados++;
        else { r->errores++; apunta_log(r, "ERROR AL COMPROBAR ", orig, ""); }
    }
    if (x->estado != MR_BUENO) apunta_log(r, "DUDOSO ", orig, x->nota ? (x->nota == MR_NOTA_OCUPADO ? " (parte puede ser de otro archivo)" : " (sitio supuesto)") : "");
    if (r->d->fecha && x->mtime > 0) (void)r->d->fecha(r->d->u, dst, x->mtime, l->tipo == MN_NTFS);   /* SOMA_419_MINERO */
    r->hechos++;
    return 0;
}
int mr_recupera(const struct mn_io *io, const struct mr_lista *l, const uint8_t *elige, struct mr_rec *r)
{
    if (!r->d || !r->buf || r->buf_tam < 65536u || (r->buf_tam & 4095u)) return MN_E_ARG;
    r->total = 0; r->bytes_total = 0;
    for (uint32_t i = 0; i < l->n; i++) {
        int si = elige ? elige[i] != 0 : l->it[i].estado != MR_PERDIDO;
        if (si && l->it[i].estado != MR_PERDIDO) { r->total++; r->bytes_total += l->it[i].tam; }
    }
    if (r->d->mkdir(r->d->u, r->destino)) return MN_E_DESTINO;
    for (uint32_t i = 0; i < l->n; i++) {
        int si = elige ? elige[i] != 0 : l->it[i].estado != MR_PERDIDO;
        if (!si) continue;
        if (l->it[i].estado == MR_PERDIDO) { apunta_log(r, "PERDIDO ", mr_ruta(l, i), ""); continue; }
        int e = una(io, l, i, r);
        if (e) return e;
    }
    return 0;
}
