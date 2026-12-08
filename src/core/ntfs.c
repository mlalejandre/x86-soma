/* SOMA_408_NTFS: NTFS de solo lectura. Ver ntfs.h. */
#include "ntfs.h"

#define RUNS_MAX (1u << 20)
#define T_ATTR_LIST 0x20u
#define T_FILE_NAME 0x30u
#define T_DATA      0x80u
#define T_IDX_ROOT  0x90u
#define T_IDX_ALLOC 0xA0u
#define T_BITMAP    0xB0u
#define T_END       0xFFFFFFFFu
#define REF(x) ((x) & 0x0000FFFFFFFFFFFFull)

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t rd64(const uint8_t *p) { return (uint64_t)rd32(p) | (uint64_t)rd32(p + 4) << 32; }
static void cpy(void *d, const void *s, uint32_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; }
static void zero(void *d, uint32_t n) { uint8_t *a = d; while (n--) *a++ = 0; }
static const uint16_t I30[4] = { '$', 'I', '3', '0' };

const char *ntfs_strerror(int e)
{
    switch (e) {
    case NTFS_E_IO: return "error de lectura del disco";
    case NTFS_E_NOFS: return "no es NTFS";
    case NTFS_E_UNSUP: return "NTFS no soportado (cifrado o formato raro)";
    case NTFS_E_NOENT: return "no existe";
    case NTFS_E_NOTDIR: return "no es una carpeta";
    case NTFS_E_ISDIR: return "es una carpeta";
    case NTFS_E_CORRUPT: return "el volumen NTFS esta danado";
    case NTFS_E_ARG: return "argumento no valido";
    case NTFS_E_NOMEM: return "sin memoria";
    default: return "error";
    }
}

/* ---------------------------------------------------------------- piezas puras */
int ntfs_detect(const uint8_t *b)
{
    static const char m[8] = { 'N', 'T', 'F', 'S', ' ', ' ', ' ', ' ' };
    for (int i = 0; i < 8; i++) if (b[3 + i] != (uint8_t)m[i]) return 0;
    uint16_t bps = rd16(b + 11);
    return (bps == 512 || bps == 1024 || bps == 2048 || bps == 4096) && b[13] != 0 && b[510] == 0x55 && b[511] == 0xAA;
}

int ntfs_runs_decode(const uint8_t *p, uint32_t n, int64_t vcn0, struct ntfs_run *out, uint32_t max, uint32_t *count)
{
    uint32_t i = 0, k = *count;
    int64_t lcn = 0, vcn = vcn0;
    while (i < n && p[i]) {
        uint8_t h = p[i++];
        uint32_t nl = h & 15u, no = h >> 4;
        if (!nl || nl > 8 || no > 8 || i + nl + no > n) return NTFS_E_CORRUPT;
        uint64_t len = 0;
        for (uint32_t j = 0; j < nl; j++) len |= (uint64_t)p[i + j] << (8 * j);
        i += nl;
        if (!len || len > (1ull << 40)) return NTFS_E_CORRUPT;
        int64_t d = 0;
        if (no) {
            uint64_t u = 0;
            for (uint32_t j = 0; j < no; j++) u |= (uint64_t)p[i + j] << (8 * j);
            if (no < 8 && (p[i + no - 1] & 0x80)) u |= ~0ull << (8 * no);    /* con signo */
            d = (int64_t)u;
            i += no;
        }
        if (k >= max) return NTFS_E_NOMEM;
        out[k].vcn = vcn; out[k].len = len;
        if (no) { lcn += d; if (lcn < 0) return NTFS_E_CORRUPT; out[k].lcn = lcn; } else out[k].lcn = -1;
        vcn += (int64_t)len; k++;
    }
    *count = k;
    return 0;
}

int ntfs_fixup(uint8_t *rec, uint32_t size, uint32_t sector, const char magic[4])
{
    for (int i = 0; i < 4; i++) if (rec[i] != (uint8_t)magic[i]) return NTFS_E_CORRUPT;
    uint32_t ofs = rd16(rec + 4), cnt = rd16(rec + 6);
    if (sector < 512 || size % sector) return NTFS_E_CORRUPT;
    if (cnt != size / sector + 1 || ofs + cnt * 2u > size || ofs < 8) return NTFS_E_CORRUPT;
    uint16_t usn = rd16(rec + ofs);
    for (uint32_t s = 1; s < cnt; s++) {
        uint8_t *e = rec + s * sector - 2;
        if (rd16(e) != usn) return NTFS_E_CORRUPT;                          /* escritura a medias: el registro no vale */
        e[0] = rec[ofs + 2 * s]; e[1] = rec[ofs + 2 * s + 1];
    }
    return 0;
}

int ntfs_lznt1(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t cap)
{
    uint32_t i = 0, o = 0;
    while (i + 2 <= n) {
        uint16_t h = rd16(in + i); i += 2;
        if (!h) break;                                                       /* fin */
        uint32_t clen = (h & 0x0FFFu) + 1u, fin = i + clen;
        if (fin > n) return -1;
        uint32_t base = o;
        if (!(h & 0x8000u)) {                                                /* trozo sin comprimir */
            if (o + clen > cap) return -1;
            cpy(out + o, in + i, clen); o += clen; i = fin; continue;
        }
        while (i < fin) {
            uint8_t flags = in[i++];
            for (int b = 0; b < 8 && i < fin; b++, flags >>= 1) {
                if (!(flags & 1)) { if (o >= cap) return -1; out[o++] = in[i++]; continue; }
                if (i + 2 > fin) return -1;
                uint16_t t = rd16(in + i); i += 2;
                uint32_t pos = o - base, l = 12;
                for (uint32_t q = pos - 1; q >= 0x10; q >>= 1) l--;
                if (!pos) return -1;
                uint32_t off = (t >> l) + 1u, len = (t & ((1u << l) - 1u)) + 3u;
                if (off > pos || o + len > cap) return -1;
                for (uint32_t k = 0; k < len; k++, o++) out[o] = out[o - off];
            }
        }
        i = fin;
    }
    return (int)o;
}

int ntfs_utf16_utf8(const uint8_t *u, uint32_t nc, char *out, uint32_t cap)
{
    uint32_t o = 0;
    if (!cap) return 0;
    for (uint32_t i = 0; i < nc; i++) {
        uint32_t c = rd16(u + 2 * i);
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < nc) {
            uint32_t d = rd16(u + 2 * i + 2);
            if (d >= 0xDC00 && d < 0xE000) { c = 0x10000u + ((c - 0xD800u) << 10) + (d - 0xDC00u); i++; }
        }
        if (c >= 0xD800 && c < 0xE000) c = 0xFFFD;                           /* suelto: caracter de sustitucion */
        uint8_t b[4]; uint32_t k;
        if (c < 0x80) { b[0] = (uint8_t)c; k = 1; }
        else if (c < 0x800) { b[0] = (uint8_t)(0xC0 | c >> 6); b[1] = (uint8_t)(0x80 | (c & 63)); k = 2; }
        else if (c < 0x10000) { b[0] = (uint8_t)(0xE0 | c >> 12); b[1] = (uint8_t)(0x80 | ((c >> 6) & 63)); b[2] = (uint8_t)(0x80 | (c & 63)); k = 3; }
        else { b[0] = (uint8_t)(0xF0 | c >> 18); b[1] = (uint8_t)(0x80 | ((c >> 12) & 63)); b[2] = (uint8_t)(0x80 | ((c >> 6) & 63)); b[3] = (uint8_t)(0x80 | (c & 63)); k = 4; }
        if (o + k + 1 > cap) break;
        for (uint32_t j = 0; j < k; j++) out[o++] = (char)b[j];
    }
    out[o] = 0;
    return (int)o;
}

/* sin mayusculas: ASCII, Latin-1, Latin extendido A, griego y cirilico basicos */
static uint32_t may(uint32_t c)
{
    if (c >= 'a' && c <= 'z') return c - 32;
    if ((c >= 0xE0 && c <= 0xFE && c != 0xF7)) return c - 32;
    if (c == 0xFF) return 0x178;
    if (c >= 0x100 && c <= 0x17F && (c & 1) && c != 0x131 && c != 0x138 && c != 0x149 && c != 0x17F) return c - 1;
    if (c >= 0x3B1 && c <= 0x3C9 && c != 0x3C2) return c - 32;
    if (c >= 0x430 && c <= 0x44F) return c - 32;
    if (c >= 0x450 && c <= 0x45F) return c - 80;
    return c;
}
static uint32_t u8sig(const char **s)
{
    const uint8_t *p = (const uint8_t *)*s; uint32_t c = *p++;
    if (c >= 0xF0 && p[0] && p[1] && p[2]) { c = (c & 7) << 18 | (uint32_t)(p[0] & 63) << 12 | (uint32_t)(p[1] & 63) << 6 | (p[2] & 63); p += 3; }
    else if (c >= 0xE0 && p[0] && p[1]) { c = (c & 15) << 12 | (uint32_t)(p[0] & 63) << 6 | (p[1] & 63); p += 2; }
    else if (c >= 0xC0 && p[0]) { c = (c & 31) << 6 | (p[0] & 63); p += 1; }
    *s = (const char *)p;
    return c;
}
static int igual_ci(const char *a, const char *b, uint32_t nb)
{
    const char *fb = b + nb;
    while (*a && b < fb) if (may(u8sig(&a)) != may(u8sig(&b))) return 0;
    return !*a && b == fb;
}

/* ---------------------------------------------------------------- E/S */
static int leer_bytes(struct ntfs_vol *v, uint64_t off, uint32_t len, uint8_t *buf)
{
    while (len) {
        uint64_t lba = off >> 9; uint32_t salto = (uint32_t)(off & 511u);
        if (!salto && len >= 512) {                                         /* alineado: directo al buffer, hasta 64 KiB */
            uint32_t ns = len / 512u; if (ns > 128u) ns = 128u;
            if (lba + ns > v->total_sectors + 8u) return NTFS_E_CORRUPT;
            if (v->io.read(v->io.ctx, lba, ns, buf)) return NTFS_E_IO;
            buf += ns * 512u; off += ns * 512u; len -= ns * 512u; continue;
        }
        uint8_t s[512];
        if (lba >= v->total_sectors + 8u) return NTFS_E_CORRUPT;
        if (v->io.read(v->io.ctx, lba, 1, s)) return NTFS_E_IO;
        uint32_t k = 512u - salto; if (k > len) k = len;
        cpy(buf, s + salto, k); buf += k; off += k; len -= k;
    }
    return 0;
}
/* lee del flujo descrito por los tramos (huecos = ceros) */
static int leer_flujo(struct ntfs_vol *v, const struct ntfs_run *r, uint32_t nr, uint64_t off, uint32_t len, uint8_t *buf)
{
    uint32_t c = v->cluster;
    while (len) {
        uint64_t vcn = off / c; uint32_t dentro = (uint32_t)(off % c);
        const struct ntfs_run *t = 0;
        for (uint32_t i = 0; i < nr; i++) if ((int64_t)vcn >= r[i].vcn && (int64_t)vcn < r[i].vcn + (int64_t)r[i].len) { t = &r[i]; break; }
        if (!t) return NTFS_E_CORRUPT;
        uint64_t quedan = ((uint64_t)(t->vcn + (int64_t)t->len) - vcn) * c - dentro;
        uint32_t k = len < quedan ? len : (uint32_t)(quedan > 0x40000000u ? 0x40000000u : quedan);
        if (t->lcn < 0) zero(buf, k);
        else {
            uint64_t lcn = (uint64_t)t->lcn + (vcn - (uint64_t)t->vcn);
            if (lcn >= v->total_clusters + 1u) return NTFS_E_CORRUPT;
            int e = leer_bytes(v, lcn * c + dentro, k, buf); if (e) return e;
        }
        buf += k; off += k; len -= k;
    }
    return 0;
}

/* registro k del $MFT en buf (con las correcciones aplicadas) */
static int leer_registro(struct ntfs_vol *v, uint64_t k, uint8_t *buf)
{
    if (k >= v->mft_records) return NTFS_E_NOENT;
    int e = leer_flujo(v, v->mft_runs, v->mft_nruns, k * v->rec_size, v->rec_size, buf);
    if (e) return e;
    if (buf[0] == 0 && buf[1] == 0 && buf[2] == 0 && buf[3] == 0) return NTFS_E_NOENT;   /* registro sin estrenar */
    if (ntfs_fixup(buf, v->rec_size, v->sector, "FILE")) return NTFS_E_CORRUPT;
    uint32_t usado = rd32(buf + 24), a0 = rd16(buf + 20);
    if (usado > v->rec_size || a0 < 24 || a0 + 8 > usado) return NTFS_E_CORRUPT;
    return 0;
}

/* ---------------------------------------------------------------- atributos */
struct atr {
    int residente;
    uint8_t *val; uint32_t nval;                       /* residente (copia) */
    struct ntfs_run *runs; uint32_t nruns, cap;        /* no residente */
    uint64_t tam, asig, ini; uint16_t flags; uint8_t comp; int hay;
};
static void atr_libera(struct ntfs_vol *v, struct atr *a)
{
    if (a->val) v->io.free(a->val);
    if (a->runs) v->io.free(a->runs);
    zero(a, sizeof *a);
}
/* el atributo en `p` (dentro de un registro de `fin` bytes) es de ese tipo y nombre */
static int atr_es(const uint8_t *p, uint32_t alen, uint32_t tipo, const uint16_t *nom, uint32_t nnom)
{
    if (rd32(p) != tipo) return 0;
    uint32_t nl = p[9], no = rd16(p + 10);
    if (nl != nnom) return 0;
    if (no + 2u * nl > alen) return 0;                                       /* SOMA_571_FUZZ_ARCHIVOS: el nombre, dentro del atributo */
    for (uint32_t i = 0; i < nl; i++) if (rd16(p + no + 2 * i) != nom[i]) return 0;
    return 1;
}
/* anade al atributo la instancia de `p` (comprobada) */
static int atr_anade(struct ntfs_vol *v, struct atr *a, const uint8_t *p, uint32_t alen)
{
    if (!p[8]) {                                                              /* residente */
        uint32_t vl = rd32(p + 16), vo = rd16(p + 20);
        if ((uint64_t)vo + vl > alen) return NTFS_E_CORRUPT;              /* SOMA_571_FUZZ_ARCHIVOS: sin desbordar la suma */
        if (a->val) v->io.free(a->val);
        a->val = (uint8_t *)v->io.alloc(vl ? vl : 1); if (!a->val) return NTFS_E_NOMEM;
        cpy(a->val, p + vo, vl); a->nval = vl; a->residente = 1; a->tam = vl; a->ini = vl; a->flags = rd16(p + 12); a->hay = 1;
        return 0;
    }
    if (alen < 64) return NTFS_E_CORRUPT;
    int64_t vcn0 = (int64_t)rd64(p + 16);
    uint32_t ro = rd16(p + 32);
    if (ro >= alen) return NTFS_E_CORRUPT;
    if (vcn0 == 0) { a->tam = rd64(p + 48); a->asig = rd64(p + 40); a->ini = rd64(p + 56); a->flags = rd16(p + 12); a->comp = (uint8_t)rd16(p + 34); }
    if (!a->runs) { a->cap = 64; a->runs = (struct ntfs_run *)v->io.alloc(a->cap * sizeof(struct ntfs_run)); if (!a->runs) return NTFS_E_NOMEM; }
    for (;;) {
        uint32_t n0 = a->nruns;
        int e = ntfs_runs_decode(p + ro, alen - ro, vcn0, a->runs, a->cap, &a->nruns);
        if (e != NTFS_E_NOMEM) return e ? e : (a->hay = 1, 0);
        if (a->cap >= RUNS_MAX) return NTFS_E_NOMEM;
        struct ntfs_run *m = (struct ntfs_run *)v->io.alloc(a->cap * 2u * sizeof(struct ntfs_run)); if (!m) return NTFS_E_NOMEM;
        cpy(m, a->runs, n0 * (uint32_t)sizeof(struct ntfs_run)); v->io.free(a->runs); a->runs = m; a->cap *= 2u; a->nruns = n0;
    }
}
/* busca el atributo tipo/nombre del archivo k (siguiendo $ATTRIBUTE_LIST). 0 = encontrado (a->hay), NTFS_E_NOENT si no hay. */
static int atr_lee(struct ntfs_vol *v, uint64_t k, uint32_t tipo, const uint16_t *nom, uint32_t nnom, struct atr *a)
{
    zero(a, sizeof *a);
    int e = leer_registro(v, k, v->rec); if (e) return e;
    uint32_t usado = rd32(v->rec + 24);
    const uint8_t *lista = 0; uint32_t nlista = 0; struct atr al; zero(&al, sizeof al);
    for (uint32_t o = rd16(v->rec + 20); o + 16 <= usado; ) {
        const uint8_t *p = v->rec + o; uint32_t t = rd32(p), l = rd32(p + 4);
        if (t == T_END) break;
        if (l < 16 || o + l > usado || (l & 7)) { atr_libera(v, &al); atr_libera(v, a); return NTFS_E_CORRUPT; }   /* SOMA_571_FUZZ_ARCHIVOS: antes se perdia lo ya leido */
        if (t == T_ATTR_LIST) { e = atr_anade(v, &al, p, l); if (e) { atr_libera(v, &al); return e; } }
        else if (atr_es(p, l, tipo, nom, nnom)) { e = atr_anade(v, a, p, l); if (e) { atr_libera(v, &al); atr_libera(v, a); return e; } }
        o += l;
    }
    if (!al.hay) return a->hay ? 0 : NTFS_E_NOENT;
    /* lista de atributos: las instancias pueden estar en otros registros */
    uint8_t *lb = al.val; uint32_t ln = al.nval;
    if (!al.residente) {
        if (al.tam > (16u << 20)) { atr_libera(v, &al); return NTFS_E_CORRUPT; }
        ln = (uint32_t)al.tam; lb = (uint8_t *)v->io.alloc(ln ? ln : 1);
        if (!lb) { atr_libera(v, &al); return NTFS_E_NOMEM; }
        e = leer_flujo(v, al.runs, al.nruns, 0, ln, lb);
        if (e) { v->io.free(lb); atr_libera(v, &al); return e; }
    }
    lista = lb; nlista = ln;
    atr_libera(v, a); zero(a, sizeof *a);
    e = 0;
    for (uint32_t o = 0; o + 26 <= nlista && !e; ) {
        const uint8_t *q = lista + o; uint32_t t = rd32(q), l = rd16(q + 4);
        if (l < 26 || o + l > nlista) { e = NTFS_E_CORRUPT; break; }
        uint32_t nl = q[6], no = q[7];
        int coincide = t == tipo && nl == nnom && no + 2 * nl <= l;
        for (uint32_t i = 0; coincide && i < nl; i++) if (rd16(q + no + 2 * i) != nom[i]) coincide = 0;
        if (coincide) {
            uint64_t ref = REF(rd64(q + 16)); uint16_t id = rd16(q + 24);
            e = leer_registro(v, ref, v->rec2);
            if (!e) {
                uint32_t u2 = rd32(v->rec2 + 24), hallado = 0;
                for (uint32_t o2 = rd16(v->rec2 + 20); o2 + 16 <= u2; ) {
                    const uint8_t *p = v->rec2 + o2; uint32_t t2 = rd32(p), l2 = rd32(p + 4);
                    if (t2 == T_END) break;
                    if (l2 < 16 || o2 + l2 > u2) { e = NTFS_E_CORRUPT; break; }
                    if (atr_es(p, l2, tipo, nom, nnom) && rd16(p + 14) == id) { e = atr_anade(v, a, p, l2); hallado = 1; break; }
                    o2 += l2;
                }
                if (!e && !hallado) e = NTFS_E_CORRUPT;
            }
        }
        o += l;
    }
    if (!al.residente) v->io.free(lb);
    atr_libera(v, &al);
    if (e) { atr_libera(v, a); return e; }
    return a->hay ? 0 : NTFS_E_NOENT;
}

/* ---------------------------------------------------------------- montar */
int ntfs_mount(struct ntfs_vol *v, const struct ntfs_io *io)
{
    zero(v, sizeof *v);
    v->io = *io;
    uint8_t b[512];
    if (io->read(io->ctx, 0, 1, b)) return NTFS_E_IO;
    if (!ntfs_detect(b)) return NTFS_E_NOFS;
    v->sector = rd16(b + 11);
    if (v->sector != 512 && v->sector != 4096) return NTFS_E_UNSUP;
    uint32_t spc = b[13]; if (spc > 0x80) spc = 1u << (256u - spc);
    v->cluster = v->sector * spc;
    if (v->cluster < 512 || v->cluster > (2u << 20)) return NTFS_E_CORRUPT;
    v->total_sectors = rd64(b + 40) * (v->sector / 512u) + v->sector / 512u;
    v->total_clusters = rd64(b + 40) / spc + 1u;
    v->mft_lcn = rd64(b + 48);
    int8_t cr = (int8_t)b[64], ci = (int8_t)b[68];
    v->rec_size = cr > 0 ? (uint32_t)cr * v->cluster : (cr < -31 || cr > -9 ? 0u : 1u << (uint32_t)(-cr));
    v->idx_size = ci > 0 ? (uint32_t)ci * v->cluster : (ci < -31 || ci > -9 ? 0u : 1u << (uint32_t)(-ci));
    v->serie = rd64(b + 72);
    if (v->rec_size < 1024 || v->rec_size > 65536 || v->idx_size < 512 || v->idx_size > 65536) return NTFS_E_CORRUPT;
    if (v->mft_lcn >= v->total_clusters) return NTFS_E_CORRUPT;
    v->rec = (uint8_t *)io->alloc(v->rec_size); v->rec2 = (uint8_t *)io->alloc(v->rec_size); v->blk = (uint8_t *)io->alloc(v->idx_size);
    if (!v->rec || !v->rec2 || !v->blk) { ntfs_unmount(v); return NTFS_E_NOMEM; }
    /* arranque: el registro 0 ($MFT) esta en mft_lcn; de el salen los tramos del propio $MFT */
    struct ntfs_run r0 = { 0, (int64_t)v->mft_lcn, (v->rec_size + v->cluster - 1) / v->cluster };
    v->mft_runs = &r0; v->mft_nruns = 1; v->mft_records = 1;
    struct atr a;
    int e = atr_lee(v, 0, T_DATA, 0, 0, &a);
    v->mft_runs = 0; v->mft_nruns = 0;
    if (e || a.residente || !a.nruns) { if (!e) atr_libera(v, &a); ntfs_unmount(v); return e ? e : NTFS_E_CORRUPT; }
    v->mft_runs = a.runs; v->mft_nruns = a.nruns; a.runs = 0;
    v->mft_records = a.tam / v->rec_size;
    atr_libera(v, &a);
    if (v->mft_records < 16) { ntfs_unmount(v); return NTFS_E_CORRUPT; }
    /* $Volume (3): nombre y version */
    static const uint16_t nada[1] = { 0 };
    if (!atr_lee(v, 3, 0x60u, nada, 0, &a)) {
        if (a.residente) ntfs_utf16_utf8(a.val, a.nval / 2u, v->etiqueta, sizeof v->etiqueta);
        atr_libera(v, &a);
    }
    if (!atr_lee(v, 3, 0x70u, nada, 0, &a)) {
        if (a.residente && a.nval >= 10) { v->ver_mayor = a.val[8]; v->ver_menor = a.val[9]; }
        atr_libera(v, &a);
    }
    /* la raiz tiene que tener indice */
    e = atr_lee(v, NTFS_ROOT, T_IDX_ROOT, I30, 4, &a);
    if (e) { ntfs_unmount(v); return e == NTFS_E_NOENT ? NTFS_E_CORRUPT : e; }
    atr_libera(v, &a);
    return 0;
}

void ntfs_unmount(struct ntfs_vol *v)
{
    if (v->rec) v->io.free(v->rec);
    if (v->rec2) v->io.free(v->rec2);
    if (v->blk) v->io.free(v->blk);
    if (v->mft_runs) v->io.free(v->mft_runs);
    v->rec = v->rec2 = v->blk = 0; v->mft_runs = 0;
}

/* ---------------------------------------------------------------- carpetas */
typedef int (*entrada_fn)(struct ntfs_vol *v, void *u, uint64_t mref, const uint8_t *fn, uint32_t fnlen);
/* recorre las entradas de un nodo de indice (cabecera en h, `fin` bytes validos desde h) */
static int nodo(struct ntfs_vol *v, const uint8_t *h, uint32_t fin, entrada_fn f, void *u)
{
    if (fin < 16) return NTFS_E_CORRUPT;
    uint32_t o = rd32(h), total = rd32(h + 4);
    if (total > fin) total = fin;
    while ((uint64_t)o + 16 <= total) {                                    /* SOMA_571_FUZZ_ARCHIVOS: en 64 bits (o viene del disco) */
        const uint8_t *e = h + o;
        uint32_t el = rd16(e + 8), kl = rd16(e + 10), fl = rd16(e + 12);
        if (el < 16 || (uint64_t)o + el > total) return NTFS_E_CORRUPT;
        if (fl & 2) break;                                                  /* la ultima: no tiene clave */
        if (kl >= 66 && 16 + kl <= el) {
            int r = f(v, u, REF(rd64(e)), e + 16, kl);
            if (r) return r;
        }
        o += el;
    }
    return 0;
}
static int recorre_carpeta(struct ntfs_vol *v, uint64_t k, entrada_fn f, void *u)
{
    struct atr raiz, asig, bm;
    int e = atr_lee(v, k, T_IDX_ROOT, I30, 4, &raiz);
    if (e) return e == NTFS_E_NOENT ? NTFS_E_NOTDIR : e;
    if (!raiz.residente || raiz.nval < 32) { atr_libera(v, &raiz); return NTFS_E_CORRUPT; }
    int grande = raiz.val[16 + 12] & 1;
    e = nodo(v, raiz.val + 16, raiz.nval - 16, f, u);
    atr_libera(v, &raiz);
    if (e || !grande) return e > 0 ? 0 : e;
    e = atr_lee(v, k, T_IDX_ALLOC, I30, 4, &asig);
    if (e) return e == NTFS_E_NOENT ? 0 : e;
    int eb = atr_lee(v, k, T_BITMAP, I30, 4, &bm);
    if (eb && eb != NTFS_E_NOENT) { atr_libera(v, &asig); return eb; }
    uint8_t *bits = 0; uint32_t nbits = 0;
    if (!eb) {
        if (bm.residente) { bits = bm.val; nbits = bm.nval; }
        else if (bm.tam <= (1u << 20)) {
            nbits = (uint32_t)bm.tam; bits = (uint8_t *)v->io.alloc(nbits ? nbits : 1);
            if (!bits || leer_flujo(v, bm.runs, bm.nruns, 0, nbits, bits)) { if (bits) v->io.free(bits); bits = 0; nbits = 0; }
        }
    }
    uint64_t nblk = asig.tam / v->idx_size;
    for (uint64_t i = 0; i < nblk && !e; i++) {
        if (bits && (i / 8 >= nbits || !(bits[i / 8] & (1u << (i % 8))))) continue;
        int r = leer_flujo(v, asig.runs, asig.nruns, i * v->idx_size, v->idx_size, v->blk);
        if (r) { e = r; break; }
        if (ntfs_fixup(v->blk, v->idx_size, v->sector, "INDX")) continue;   /* bloque danado: se salta (lo demas se lista) */
        e = nodo(v, v->blk + 24, v->idx_size - 24, f, u);
    }
    if (bits && !(bm.residente && bits == bm.val)) v->io.free(bits);
    if (!eb) atr_libera(v, &bm);
    atr_libera(v, &asig);
    return e > 0 ? 0 : e;
}

static int64_t tiempo(uint64_t t) { return (int64_t)(t / 10000000ull) - 11644473600ll; }
/* tamano de verdad: el $DATA del registro (el del indice puede estar atrasado) */
static int tam_real(struct ntfs_vol *v, uint64_t k, uint64_t *tam)
{
    if (leer_registro(v, k, v->rec2)) return -1;
    uint32_t usado = rd32(v->rec2 + 24);
    for (uint32_t o = rd16(v->rec2 + 20); o + 16 <= usado; ) {
        const uint8_t *p = v->rec2 + o; uint32_t t = rd32(p), l = rd32(p + 4);
        if (t == T_END || l < 16 || o + l > usado) break;
        if (t == T_ATTR_LIST) return -1;                                    /* fragmentadisimo: el del indice vale */
        if (t == T_DATA && p[9] == 0) {
            if (!p[8]) { *tam = rd32(p + 16); return 0; }
            if (l >= 64 && rd64(p + 16) == 0) { *tam = rd64(p + 48); return 0; }
        }
        o += l;
    }
    return -1;
}
static void a_dirent(struct ntfs_vol *v, uint64_t mref, const uint8_t *fn, struct ntfs_dirent *d, int exacto)
{
    uint32_t nc = fn[64];
    ntfs_utf16_utf8(fn + 66, nc, d->name, sizeof d->name);
    d->mref = mref;
    d->attr = rd32(fn + 56);
    d->is_dir = (d->attr & 0x10000000u) ? 1 : 0;
    d->is_link = (d->attr & 0x400u) ? 1 : 0;
    d->mtime = tiempo(rd64(fn + 16));
    d->size = d->is_dir ? 0 : rd64(fn + 48);
    if (exacto && !d->is_dir) { uint64_t t; if (!tam_real(v, mref, &t)) d->size = t; }
}

struct lista_u { int todo, n, raiz; int (*cb)(void *u, const struct ntfs_dirent *e); void *u; struct ntfs_dirent d; };
static int lista_f(struct ntfs_vol *v, void *uu, uint64_t mref, const uint8_t *fn, uint32_t fnlen)
{
    struct lista_u *L = (struct lista_u *)uu;
    uint32_t nc = fn[64];
    if (66 + 2 * nc > fnlen) return NTFS_E_CORRUPT;
    if (fn[65] == 2) return 0;                                               /* nombre 8.3 aparte: ya sale el largo */
    if (!L->todo && L->raiz && mref < 24) return 0;                         /* $MFT, $Bitmap... y la propia raiz (".") */
    a_dirent(v, mref, fn, &L->d, 1);
    L->n++;
    return L->cb ? (L->cb(L->u, &L->d) ? 1 : 0) : 0;
}
struct busca_u { const char *nom; uint64_t mref; int hallado; struct ntfs_dirent d; };
static int busca_f(struct ntfs_vol *v, void *uu, uint64_t mref, const uint8_t *fn, uint32_t fnlen)
{
    struct busca_u *B = (struct busca_u *)uu;
    uint32_t nc = fn[64];
    if (66 + 2 * nc > fnlen) return NTFS_E_CORRUPT;
    char n[NTFS_NAME_MAX]; int nl = ntfs_utf16_utf8(fn + 66, nc, n, sizeof n);
    if (!igual_ci(B->nom, n, (uint32_t)nl)) return 0;
    B->mref = mref; B->hallado = 1; a_dirent(v, mref, fn, &B->d, 0);
    return 1;
}
/* ruta -> registro (y su entrada) */
static int resuelve(struct ntfs_vol *v, const char *path, uint64_t *mref, struct ntfs_dirent *d)
{
    uint64_t k = NTFS_ROOT;
    if (d) { zero(d, sizeof *d); d->mref = NTFS_ROOT; d->is_dir = 1; }
    if (!path) return NTFS_E_ARG;
    const char *p = path;
    for (;;) {
        while (*p == '/') p++;
        if (!*p) break;
        const char *q = p; while (*q && *q != '/') q++;
        uint32_t nl = (uint32_t)(q - p);
        if (nl >= NTFS_NAME_MAX) return NTFS_E_NOENT;
        if (nl == 1 && p[0] == '.') { p = q; continue; }
        char nom[NTFS_NAME_MAX]; cpy(nom, p, nl); nom[nl] = 0;
        struct busca_u B; zero(&B, sizeof B); B.nom = nom;
        int e = recorre_carpeta(v, k, busca_f, &B);
        if (e) return e;
        if (!B.hallado) return NTFS_E_NOENT;
        k = B.mref;
        if (d) *d = B.d;
        p = q;
        while (*p == '/') p++;
        if (*p && !B.d.is_dir) return NTFS_E_NOTDIR;
    }
    *mref = k;
    return 0;
}

int ntfs_list(struct ntfs_vol *v, const char *path, int todo, int (*cb)(void *u, const struct ntfs_dirent *e), void *u)
{
    uint64_t k; struct ntfs_dirent d;
    int e = resuelve(v, path, &k, &d);
    if (e) return e;
    if (!d.is_dir) return NTFS_E_NOTDIR;
    struct lista_u L; zero(&L, sizeof L); L.todo = todo; L.cb = cb; L.u = u; L.raiz = k == NTFS_ROOT;
    e = recorre_carpeta(v, k, lista_f, &L);
    return e ? e : L.n;
}

int ntfs_stat(struct ntfs_vol *v, const char *path, struct ntfs_dirent *out)
{
    uint64_t k;
    int e = resuelve(v, path, &k, out);
    if (e) return e;
    if (!out->is_dir) { uint64_t t; if (!tam_real(v, k, &t)) out->size = t; }
    return 0;
}

/* ---------------------------------------------------------------- leer */
static int64_t lee_comprimido(struct ntfs_vol *v, const struct atr *a, uint64_t off, uint8_t *buf, uint32_t n)
{
    if (a->comp > 8) return NTFS_E_UNSUP;                                   /* SOMA_571_FUZZ_ARCHIVOS: antes de desplazar */
    uint32_t uc = 1u << a->comp, ub = uc * v->cluster;
    if (ub > (1u << 20)) return NTFS_E_UNSUP;
    uint8_t *cmp = (uint8_t *)v->io.alloc(ub), *dec = (uint8_t *)v->io.alloc(ub);
    if (!cmp || !dec) { if (cmp) v->io.free(cmp); if (dec) v->io.free(dec); return NTFS_E_NOMEM; }
    uint32_t hecho = 0; int e = 0;
    while (hecho < n) {
        uint64_t pos = off + hecho, u = pos / ub; int64_t vcn0 = (int64_t)(u * uc);
        uint32_t dentro = (uint32_t)(pos % ub), k = ub - dentro; if (k > n - hecho) k = n - hecho;
        /* cuantos cluster de esta unidad estan en disco */
        uint32_t ocupados = 0;
        for (uint32_t c = 0; c < uc; c++) {
            int64_t vc = vcn0 + (int64_t)c; int en = -1;
            for (uint32_t i = 0; i < a->nruns; i++) if (vc >= a->runs[i].vcn && vc < a->runs[i].vcn + (int64_t)a->runs[i].len) { en = a->runs[i].lcn >= 0; break; }
            if (en == 1) ocupados++;
        }
        if (!ocupados) zero(dec, ub);                                        /* unidad vacia */
        else if (ocupados == uc) { e = leer_flujo(v, a->runs, a->nruns, (uint64_t)vcn0 * v->cluster, ub, dec); if (e) break; }   /* guardada sin comprimir */
        else {
            e = leer_flujo(v, a->runs, a->nruns, (uint64_t)vcn0 * v->cluster, ocupados * v->cluster, cmp); if (e) break;
            int d = ntfs_lznt1(cmp, ocupados * v->cluster, dec, ub);
            if (d < 0) { e = NTFS_E_CORRUPT; break; }
            if ((uint32_t)d < ub) zero(dec + d, ub - (uint32_t)d);
        }
        cpy(buf + hecho, dec + dentro, k); hecho += k;
    }
    v->io.free(cmp); v->io.free(dec);
    return e ? e : (int64_t)hecho;
}

int64_t ntfs_read_mref(struct ntfs_vol *v, uint64_t mref, uint64_t off, void *buf, uint32_t n)
{
    struct atr a;
    int e = atr_lee(v, mref, T_DATA, 0, 0, &a);
    if (e == NTFS_E_NOENT) { struct atr r; if (!atr_lee(v, mref, T_IDX_ROOT, I30, 4, &r)) { atr_libera(v, &r); return NTFS_E_ISDIR; } return 0; }
    if (e) return e;
    int64_t res;
    if (a.flags & 0x4000u) res = NTFS_E_UNSUP;                              /* cifrado (EFS) */
    else if (off >= a.tam) res = 0;
    else {
        if ((uint64_t)n > a.tam - off) n = (uint32_t)(a.tam - off);
        if (a.residente) { cpy(buf, a.val + off, n); res = n; }
        else if ((a.flags & 0x00FFu) && a.comp) res = lee_comprimido(v, &a, off, (uint8_t *)buf, n);
        else {
            uint32_t valido = n;                                             /* lo que pasa de init_size es cero */
            if (off >= a.ini) valido = 0; else if (off + n > a.ini) valido = (uint32_t)(a.ini - off);
            e = valido ? leer_flujo(v, a.runs, a.nruns, off, valido, (uint8_t *)buf) : 0;
            if (!e && valido < n) zero((uint8_t *)buf + valido, n - valido);
            res = e ? e : (int64_t)n;
        }
    }
    atr_libera(v, &a);
    return res;
}

int64_t ntfs_read(struct ntfs_vol *v, const char *path, uint64_t off, void *buf, uint32_t n)
{
    uint64_t k; struct ntfs_dirent d;
    int e = resuelve(v, path, &k, &d);
    if (e) return e;
    if (d.is_dir) return NTFS_E_ISDIR;
    return ntfs_read_mref(v, k, off, buf, n);
}
