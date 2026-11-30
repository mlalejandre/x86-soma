/* SOMA_428_NTFSW: escribir en NTFS con cuidado (ver ntfsw.h). */
#include "ntfsw.h"

static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t r64(const uint8_t *p) { return (uint64_t)r32(p) | (uint64_t)r32(p + 4) << 32; }
static void w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) { w16(p, v & 0xFFFFu); w16(p + 2, v >> 16); }
static void w64(uint8_t *p, uint64_t v) { w32(p, (uint32_t)v); w32(p + 4, (uint32_t)(v >> 32)); }
static void cpy(void *d, const void *s, uint32_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; }
static void mov(void *d, const void *s, uint32_t n) { uint8_t *a = d; const uint8_t *b = s; if (a < b) while (n--) *a++ = *b++; else { a += n; b += n; while (n--) *--a = *--b; } }
static void set0(void *d, uint32_t n) { uint8_t *a = d; while (n--) *a++ = 0; }
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void dice(struct ntfsw *e, const char *m) { uint32_t k = 0; while (m[k] && k + 1 < sizeof e->motivo) { e->motivo[k] = m[k]; k++; } e->motivo[k] = 0; }
static uint32_t al8(uint32_t n) { return (n + 7u) & ~7u; }

#define T_SI    0x10u
#define T_ALIST 0x20u
#define T_FN    0x30u
#define T_SD    0x50u
#define T_VINFO 0x70u
#define T_DATA  0x80u
#define T_IROOT 0x90u
#define T_IALLOC 0xA0u
#define T_BITMAP 0xB0u
#define T_FIN   0xFFFFFFFFu
#define REC_EN_USO 1u
#define REC_CARPETA 2u
#define IE_HIJO 1u
#define IE_FIN  2u
#define MAX_RUNS 4096u
#define RESIDENTE_MAX 600u
static const uint16_t I30[4] = { '$', 'I', '3', '0' };

const char *ntfsw_error(int r)
{
    switch (r) {
    case 0: return "bien";
    case NTFSW_E_NO: return "este NTFS no esta para escribir";
    case NTFSW_E_LLENO: return "no cabe";
    case NTFSW_E_EXISTE: return "ya hay algo con ese nombre";
    case NTFSW_E_CARPETA: return "en esa carpeta no se puede escribir (comprimida, cifrada, un enlace o con lista de atributos): elige otra";
    case NTFSW_E_TROZOS: return "el archivo saldria demasiado troceado (el disco esta muy lleno o fragmentado)";
    case NTFSW_E_NOMBRE: return "ese nombre no lo admite Windows";
    default: return ntfs_strerror(r);
    }
}

/* ---------------------------------------------------------------- E/S (bytes del volumen) */
static int lee(struct ntfsw *e, uint64_t off, uint32_t n, uint8_t *b)
{
    if ((off | n) & 511u) {                                            /* sin alinear: sector a sector */
        uint8_t s[512];
        while (n) {
            uint64_t lba = off / 512u; uint32_t o = (uint32_t)(off % 512u), k = 512u - o < n ? 512u - o : n;
            if (e->v->io.read(e->v->io.ctx, lba, 1, s)) return NTFS_E_IO;
            cpy(b, s + o, k); b += k; off += k; n -= k;
        }
        return 0;
    }
    for (uint32_t i = 0; i < n; i += 65536u) { uint32_t k = n - i < 65536u ? n - i : 65536u; if (e->v->io.read(e->v->io.ctx, (off + i) / 512u, k / 512u, b + i)) return NTFS_E_IO; }
    return 0;
}
static int esc(struct ntfsw *e, uint64_t off, uint32_t n, const uint8_t *b)
{
    if ((off | n) & 511u) return NTFS_E_ARG;
    if (off / 512u + n / 512u > e->v->total_sectors) return NTFS_E_CORRUPT;
    for (uint32_t i = 0; i < n; i += 65536u) { uint32_t k = n - i < 65536u ? n - i : 65536u; if (e->w.write(e->w.ctx, (off + i) / 512u, k / 512u, b + i)) { e->roto = 1; return NTFS_E_IO; } }
    if (e->sec_ok && e->sec_lba >= off / 512u && e->sec_lba < (off + n) / 512u) e->sec_ok = 0;
    return 0;
}
/* el byte del disco donde esta el byte `off` de un flujo (tramos); 0 si cae en un hueco o fuera */
static uint64_t donde(struct ntfsw *e, const struct ntfs_run *r, uint32_t nr, uint64_t off, uint64_t *quedan)
{
    uint64_t vcn = off / e->cl;
    for (uint32_t i = 0; i < nr; i++) if ((int64_t)vcn >= r[i].vcn && (int64_t)vcn < r[i].vcn + (int64_t)r[i].len) {
        if (r[i].lcn < 0) return 0;
        if (quedan) *quedan = ((uint64_t)(r[i].vcn + (int64_t)r[i].len) - vcn) * e->cl - off % e->cl;
        return ((uint64_t)r[i].lcn + vcn - (uint64_t)r[i].vcn) * e->cl + off % e->cl;
    }
    return 0;
}

/* ---------------------------------------------------------------- correcciones (update sequence) */
static int arregla(uint8_t *b, uint32_t n, const char *magia)
{
    if (b[0] != (uint8_t)magia[0] || b[1] != (uint8_t)magia[1] || b[2] != (uint8_t)magia[2] || b[3] != (uint8_t)magia[3]) return NTFS_E_CORRUPT;
    uint32_t uo = r16(b + 4), uc = r16(b + 6);
    if (uc != n / 512u + 1u || uo + uc * 2u > n || (uo & 1u)) return NTFS_E_CORRUPT;
    uint16_t usn = r16(b + uo);
    for (uint32_t i = 1; i < uc; i++) {
        uint8_t *f = b + i * 512u - 2u;
        if (r16(f) != usn) return NTFS_E_CORRUPT;
        f[0] = b[uo + i * 2u]; f[1] = b[uo + i * 2u + 1u];
    }
    return 0;
}
static void protege(uint8_t *b, uint32_t n)
{
    uint32_t uo = r16(b + 4), uc = r16(b + 6);
    uint32_t usn = r16(b + uo) + 1u; if (usn == 0 || usn == 0xFFFFu) usn = 1;
    w16(b + uo, usn);
    for (uint32_t i = 1; i < uc && i * 512u <= n; i++) { uint8_t *f = b + i * 512u - 2u; b[uo + i * 2u] = f[0]; b[uo + i * 2u + 1u] = f[1]; w16(f, usn); }
}

/* ---------------------------------------------------------------- registros del $MFT */
static int rec_pos(struct ntfsw *e, uint64_t k, uint64_t *off)
{
    if (k >= e->v->mft_records) return NTFS_E_NOENT;
    uint64_t q = 0;
    *off = donde(e, e->v->mft_runs, e->v->mft_nruns, k * e->rs, &q);
    return *off && q >= e->rs ? 0 : NTFS_E_CORRUPT;
}
static int rec_lee(struct ntfsw *e, uint64_t k, uint8_t *b)
{
    uint64_t off; int r = rec_pos(e, k, &off); if (r) return r;
    r = lee(e, off, e->rs, b); if (r) return r;
    r = arregla(b, e->rs, "FILE"); if (r) return r;
    uint32_t usado = r32(b + 24), a0 = r16(b + 20);
    if (usado > e->rs || r32(b + 28) != e->rs || a0 < 0x30 || a0 + 8 > usado) return NTFS_E_CORRUPT;
    return 0;
}
static int marca_sucio(struct ntfsw *e);
static int rec_esc(struct ntfsw *e, uint64_t k, const uint8_t *b)
{
    int r = marca_sucio(e); if (r) return r;
    uint64_t off; r = rec_pos(e, k, &off); if (r) return r;
    cpy(e->tmp, b, e->rs); protege(e->tmp, e->rs);
    r = esc(e, off, e->rs, e->tmp); if (r) return r;
    if (k < e->mirr_n) r = esc(e, e->mirr_lcn * e->cl + k * e->rs, e->rs, e->tmp);   /* la copia de los primeros */
    return r;
}

/* ---------------------------------------------------------------- atributos de un registro (en memoria, sin correcciones) */
static int at_es(const uint8_t *a, uint32_t tipo, const uint16_t *nom, uint32_t nl)
{
    if (r32(a) != tipo || a[9] != nl) return 0;
    for (uint32_t i = 0; i < nl; i++) if (r16(a + r16(a + 10) + 2 * i) != nom[i]) return 0;
    return 1;
}
static uint8_t *at_busca(uint8_t *r, uint32_t rs, uint32_t tipo, const uint16_t *nom, uint32_t nl)
{
    uint32_t usado = r32(r + 24);
    for (uint32_t o = r16(r + 20); o + 8 <= usado && o + 8 <= rs;) {
        uint8_t *a = r + o; uint32_t t = r32(a), l = r32(a + 4);
        if (t == T_FIN) break;
        if (l < 16 || (l & 7u) || o + l > usado) return 0;
        if (at_es(a, tipo, nom, nl)) return a;
        o += l;
    }
    return 0;
}
/* cambia el largo de un atributo (moviendo los de detras); NTFSW_E_CARPETA si el registro no da para tanto */
static int at_redim(struct ntfsw *e, uint8_t *r, uint8_t *a, uint32_t nuevo)
{
    nuevo = al8(nuevo);
    uint32_t viejo = r32(a + 4), usado = r32(r + 24), fin = (uint32_t)(a - r) + viejo;
    if (usado - viejo + nuevo > e->rs) return NTFSW_E_CARPETA;
    mov(a + nuevo, r + fin, usado - fin);
    if (nuevo > viejo) set0(a + viejo, nuevo - viejo);
    w32(a + 4, nuevo); w32(r + 24, usado - viejo + nuevo);
    return 0;
}
/* anade un atributo vacio de `len` bytes (en su sitio por tipo y nombre) y le pone cabecera; 0 si no cabe */
static uint8_t *at_anade(struct ntfsw *e, uint8_t *r, uint32_t tipo, const uint16_t *nom, uint32_t nl, uint32_t len, int residente)
{
    len = al8(len);
    uint32_t usado = r32(r + 24);
    if (usado + len > e->rs) return 0;
    uint32_t o = r16(r + 20);
    while (o + 8 <= usado) { uint32_t t = r32(r + o); if (t == T_FIN || t > tipo) break; o += r32(r + o + 4); }
    mov(r + o + len, r + o, usado - o);
    uint8_t *a = r + o; set0(a, len);
    w32(a, tipo); w32(a + 4, len); a[8] = residente ? 0 : 1; a[9] = (uint8_t)nl;
    uint32_t no = residente ? 0x18u : 0x40u;
    w16(a + 10, nl ? no : 0);
    for (uint32_t i = 0; i < nl; i++) w16(a + no + 2 * i, nom[i]);
    w16(a + 14, r16(r + 0x28)); w16(r + 0x28, r16(r + 0x28) + 1u);    /* instancia */
    w32(r + 24, usado + len);
    return a;
}
/* valor de un atributo residente */
static uint8_t *at_val(uint8_t *a) { return a + r16(a + 20); }

/* ---------------------------------------------------------------- tramos */
static uint32_t bytes_con_signo(int64_t v) { uint32_t n = 1; while (n < 8 && !(v >= -((int64_t)1 << (8 * n - 1)) && v < ((int64_t)1 << (8 * n - 1)))) n++; return n; }
/* codifica los tramos (mapping pairs); los bytes o 0 si no cabe en cap */
static uint32_t codifica(const struct ntfs_run *r, uint32_t n, uint8_t *o, uint32_t cap)
{
    uint32_t p = 0; int64_t ant = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t bl = bytes_con_signo((int64_t)r[i].len), bo = 0; int64_t d = 0;
        if (r[i].lcn >= 0) { d = r[i].lcn - ant; bo = bytes_con_signo(d); ant = r[i].lcn; }
        if (p + 1u + bl + bo + 1u > cap) return 0;
        o[p++] = (uint8_t)(bl | bo << 4);
        for (uint32_t k = 0; k < bl; k++) o[p++] = (uint8_t)((uint64_t)r[i].len >> (8 * k));
        for (uint32_t k = 0; k < bo; k++) o[p++] = (uint8_t)((uint64_t)d >> (8 * k));
    }
    o[p++] = 0;
    return p;
}
/* pone tramos nuevos a un atributo no residente (su largo cambia si hace falta) y sus tamanos */
static int nr_pon(struct ntfsw *e, uint8_t *r, uint8_t **pa, const struct ntfs_run *runs, uint32_t n, uint64_t asig, uint64_t tam, uint64_t ini)
{
    uint8_t *a = *pa; uint8_t mp[1024];
    uint32_t mpo = r16(a + 32), len = codifica(runs, n, mp, sizeof mp);
    if (!len) return NTFSW_E_TROZOS;
    uint32_t off = (uint32_t)(a - r);
    int k = at_redim(e, r, a, mpo + len); if (k) return k == NTFSW_E_CARPETA ? NTFSW_E_TROZOS : k;
    a = r + off; *pa = a;
    cpy(a + mpo, mp, len);
    uint64_t vcns = 0; for (uint32_t i = 0; i < n; i++) vcns += runs[i].len;
    w64(a + 16, 0); w64(a + 24, vcns ? vcns - 1u : 0);
    w64(a + 40, asig); w64(a + 48, tam); w64(a + 56, ini);
    return 0;
}
static int nr_tramos(struct ntfsw *e, uint8_t *a, struct ntfs_run *out, uint32_t max, uint32_t *n)
{
    uint32_t mpo = r16(a + 32), l = r32(a + 4);
    if (!a[8] || mpo >= l || r64(a + 16) != 0) return NTFS_E_CORRUPT;
    *n = 0;
    int k = ntfs_runs_decode(a + mpo, l - mpo, 0, out, max, n);
    (void)e;
    return k ? (k == NTFS_E_NOMEM ? NTFSW_E_TROZOS : k) : 0;
}
static void tramo_mas(struct ntfs_run *r, uint32_t *n, uint64_t lcn, uint64_t len)
{
    if (*n && r[*n - 1].lcn >= 0 && (uint64_t)r[*n - 1].lcn + r[*n - 1].len == lcn) { r[*n - 1].len += len; return; }
    int64_t vcn = *n ? r[*n - 1].vcn + (int64_t)r[*n - 1].len : 0;
    r[*n].vcn = vcn; r[*n].lcn = (int64_t)lcn; r[*n].len = len; (*n)++;
}

/* ---------------------------------------------------------------- $Bitmap (clusters) */
static int bm_sec(struct ntfsw *e, uint64_t lcn, uint8_t **byte)
{
    uint64_t q = 0, off = donde(e, e->bm, e->nbm, lcn / 8u, &q);
    if (!off) return NTFS_E_CORRUPT;
    if (!e->sec_ok || e->sec_lba != off / 512u) { if (e->v->io.read(e->v->io.ctx, off / 512u, 1, e->sec)) return NTFS_E_IO; e->sec_lba = off / 512u; e->sec_ok = 1; }
    *byte = e->sec + off % 512u;
    return 0;
}
static int bm_usado(struct ntfsw *e, uint64_t lcn)
{
    if (lcn >= e->ncl) return 1;
    uint8_t *b; int r = bm_sec(e, lcn, &b); if (r) return r;
    return *b >> (lcn % 8u) & 1u;
}
static int bm_vuelca(struct ntfsw *e)                                   /* el sector de $Bitmap que hay en memoria, al disco */
{
    uint64_t lba = e->sec_lba;
    int r = esc(e, lba * 512u, 512, e->sec);
    e->sec_lba = lba; e->sec_ok = 1;
    return r;
}
static int bm_pon(struct ntfsw *e, uint64_t lcn, uint64_t n, int usado)
{
    int r = marca_sucio(e); if (r) return r;
    int cambiado = 0;
    while (n) {
        uint64_t off = donde(e, e->bm, e->nbm, lcn / 8u, 0);
        if (!off) return NTFS_E_CORRUPT;
        if (!e->sec_ok || e->sec_lba != off / 512u) {
            if (cambiado) { r = bm_vuelca(e); if (r) return r; cambiado = 0; }
            if (e->v->io.read(e->v->io.ctx, off / 512u, 1, e->sec)) return NTFS_E_IO;
            e->sec_lba = off / 512u; e->sec_ok = 1;
        }
        uint8_t *b = e->sec + off % 512u;
        if (!(lcn % 8u) && n >= 8u) { *b = usado ? 0xFF : 0; lcn += 8u; n -= 8u; }
        else { if (usado) *b |= (uint8_t)(1u << (lcn % 8u)); else *b &= (uint8_t)~(1u << (lcn % 8u)); lcn++; n--; }
        cambiado = 1;
    }
    return cambiado ? bm_vuelca(e) : 0;
}
/* busca hasta `quiero` clusters seguidos libres, cerca de `cerca`: primero huecos de un tamano decente */
/* meta: para el $MFT y los indices, que pueden usar lo guardado para Windows (asi una carpeta a medias nunca se queda sin sitio) */
static int reserva(struct ntfsw *e, uint64_t cerca, uint64_t quiero, uint64_t *lcn, uint64_t *n, int meta)
{
    uint64_t guarda = meta ? 0 : e->reserva;
    if (!quiero) return NTFS_E_ARG;
    if (e->libres <= guarda) return NTFSW_E_LLENO;
    if (quiero > e->libres - guarda) quiero = e->libres - guarda;
    if (cerca >= e->ncl) cerca = 0;
    for (uint64_t minimo = quiero < 16u ? quiero : 16u;; minimo = 1) {
        for (int vuelta = 0; vuelta < 2; vuelta++) {
            uint64_t ini = vuelta ? 0 : cerca, fin = vuelta ? cerca : e->ncl;
            for (uint64_t c = ini; c < fin;) {
                if (!(c % 8u)) {                                         /* bytes enteros ocupados: de 8 en 8 */
                    uint8_t *b; int r = bm_sec(e, c, &b); if (r) return r;
                    if (*b == 0xFF && c + 8u <= fin) { c += 8u; continue; }
                }
                int u = bm_usado(e, c); if (u < 0) return u;
                if (u) { c++; continue; }
                uint64_t f = c;
                while (f < fin && f - c < quiero) { int u2 = bm_usado(e, f); if (u2 < 0) return u2; if (u2) break; f++; }
                if (f - c < minimo) { c = f; continue; }
                int r = bm_pon(e, c, f - c, 1); if (r) return r;
                e->libres -= f - c; e->hint = f;
                *lcn = c; *n = f - c;
                return 0;
            }
        }
        if (minimo == 1) break;
    }
    return NTFSW_E_LLENO;
}
static int suelta(struct ntfsw *e, uint64_t lcn, uint64_t n)
{
    int r = bm_pon(e, lcn, n, 0); if (r) return r;
    e->libres += n;
    return 0;
}

/* ---------------------------------------------------------------- $Volume: sucio mientras se escribe */
static int vol_flags(struct ntfsw *e, int poner)
{
    int r = rec_lee(e, 3, e->rn); if (r) return r;
    uint8_t *a = at_busca(e->rn, e->rs, T_VINFO, 0, 0);
    if (!a || a[8] || r32(a + 16) < 12) return NTFS_E_CORRUPT;
    uint8_t *val = at_val(a);
    uint32_t f = r16(val + 10);
    w16(val + 10, poner ? f | 1u : f & ~1u);
    return rec_esc(e, 3, e->rn);
}
static int marca_sucio(struct ntfsw *e)
{
    if (e->sucio) return 0;
    e->sucio = 1;
    int r = vol_flags(e, 1);
    if (r) e->sucio = 0;
    return r;
}

/* ---------------------------------------------------------------- nombres */
/* UTF-8 a UTF-16; estricto: lo que Windows admite en un nombre nuevo (para buscar lo que ya hay, no) */
static int nombre16(const char *s, uint32_t n, uint16_t *o, uint32_t *nl, int estricto)
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < n;) {
        uint32_t c = (uint8_t)s[i], m = 0;
        if (c < 0x80) m = 0; else if ((c & 0xE0) == 0xC0) { c &= 0x1F; m = 1; } else if ((c & 0xF0) == 0xE0) { c &= 0x0F; m = 2; } else if ((c & 0xF8) == 0xF0) { c &= 0x07; m = 3; } else return NTFSW_E_NOMBRE;
        if (m && i + m >= n) return NTFSW_E_NOMBRE;
        for (uint32_t j = 1; j <= m; j++) { if (((uint8_t)s[i + j] & 0xC0) != 0x80) return NTFSW_E_NOMBRE; c = c << 6 | ((uint8_t)s[i + j] & 0x3F); }
        i += m + 1u;
        if ((c >= 0xD800 && c < 0xE000) || c > 0x10FFFF || !c || c == '/') return NTFSW_E_NOMBRE;
        if (estricto && (c < 0x20 || c == '"' || c == '*' || c == '/' || c == ':' || c == '<' || c == '>' || c == '?' || c == '\\' || c == '|')) return NTFSW_E_NOMBRE;
        if (c >= 0x10000) { if (k + 2 > 255) return NTFSW_E_NOMBRE; c -= 0x10000; o[k++] = (uint16_t)(0xD800 | c >> 10); o[k++] = (uint16_t)(0xDC00 | (c & 0x3FF)); }
        else { if (k + 1 > 255) return NTFSW_E_NOMBRE; o[k++] = (uint16_t)c; }
    }
    if (!k || (estricto && (o[k - 1] == ' ' || o[k - 1] == '.'))) return NTFSW_E_NOMBRE;   /* Windows no admite acabar en espacio o punto */
    *nl = k;
    return 0;
}
/* el orden de NTFS: sin mayusculas ($UpCase) y, si empatan, tal cual */
static int compara(const struct ntfsw *e, const uint16_t *a, uint32_t al, const uint8_t *b, uint32_t bl)
{
    uint32_t n = al < bl ? al : bl;
    for (uint32_t i = 0; i < n; i++) { uint16_t x = e->up[a[i]], y = e->up[r16(b + 2 * i)]; if (x != y) return x < y ? -1 : 1; }
    if (al != bl) return al < bl ? -1 : 1;
    return 0;                                                          /* mismo nombre sin mirar mayusculas: Win32 no deja dos */
}

/* ---------------------------------------------------------------- abrir y cerrar */
static uint64_t ahora100(struct ntfsw *e, int64_t t)
{
    if (!t) t = e->w.ahora ? (int64_t)e->w.ahora() : 0;
    return (uint64_t)(t + 11644473600ll) * 10000000ull;
}
int ntfsw_abre(struct ntfsw *e, struct ntfs_vol *v, const struct ntfsw_io *w)
{
    set0(e, sizeof *e);
    e->v = v; e->w = *w;
    if (!w->write) return NTFS_E_ARG;
    e->cl = v->cluster; e->rs = v->rec_size; e->is = v->idx_size;
    e->ivcn = e->is >= e->cl ? e->cl : 512u;
    if (v->ver_mayor != 3 || v->ver_menor != 1) { dice(e, "no es NTFS 3.1 (el de Windows XP en adelante)"); return NTFSW_E_NO; }
    if (v->sector != 512) { dice(e, "sectores de 4096 bytes: de momento no se escribe ahi"); return NTFSW_E_NO; }
    uint8_t b0[512];
    if (v->io.read(v->io.ctx, 0, 1, b0)) return NTFS_E_IO;
    uint32_t spc = b0[13]; if (spc > 0x80) spc = 1u << (256u - spc);
    e->ncl = r64(b0 + 40) / spc;
    e->mirr_lcn = r64(b0 + 56);
    e->r0 = v->io.alloc(e->rs); e->rd = v->io.alloc(e->rs); e->rn = v->io.alloc(e->rs); e->tmp = v->io.alloc(e->is > e->rs ? e->is : e->rs);
    e->blk = v->io.alloc(e->is); e->blk2 = v->io.alloc(e->is); e->ent = v->io.alloc(2u * e->is + 1024u); e->ir = v->io.alloc(256u * (uint32_t)sizeof *e->ir);   /* los tramos del indice de la carpeta: fuera de la pila */
    e->up = v->io.alloc(131072u); e->bm = v->io.alloc(MAX_RUNS * (uint32_t)sizeof *e->bm);
    if (!e->r0 || !e->rd || !e->rn || !e->tmp || !e->blk || !e->blk2 || !e->ent || !e->ir || !e->up || !e->bm) { ntfsw_cierra(e); return NTFS_E_NOMEM; }
    int r;
    /* sucio? */
    if ((r = rec_lee(e, 3, e->rn)) != 0) { ntfsw_cierra(e); return r; }
    uint8_t *a = at_busca(e->rn, e->rs, T_VINFO, 0, 0);
    if (!a || a[8] || r32(a + 16) < 12) { ntfsw_cierra(e); return NTFS_E_CORRUPT; }
    if (r16(at_val(a) + 10) & 1u) { dice(e, "Windows no lo cerro bien (esta marcado como sucio): arranca Windows y deja que pase chkdsk, o pasale chkdsk /f"); ntfsw_cierra(e); return NTFSW_E_NO; }
    /* el diario ($LogFile) tiene que estar limpio: de sus dos paginas de reinicio, cuenta la mas nueva (la de mayor LSN) */
    uint8_t *lg = e->tmp;
    if (ntfs_read_mref(v, 2, 0, lg, 512) != 512) { ntfsw_cierra(e); return NTFS_E_CORRUPT; }
    int vacio = 1; for (int i = 0; i < 512; i++) if (lg[i] != 0xFF) vacio = 0;
    if (!vacio) {                                                      /* todo 0xFF: vaciado (lo hace ntfs-3g), limpio */
        uint32_t ps = r32(lg + 0x10);
        if (ps < 512u || ps > 65536u || (ps & (ps - 1u))) ps = 4096u;
        int validas = 0, limpio = 0; uint64_t lsn = 0;
        for (uint32_t pg = 0; pg < 2; pg++) {
            if (ntfs_read_mref(v, 2, pg * ps, lg, 512) != 512) continue;
            if (!((lg[0] == 'R' && lg[1] == 'S' && lg[2] == 'T' && lg[3] == 'R') || (lg[0] == 'C' && lg[1] == 'H' && lg[2] == 'K' && lg[3] == 'D'))) continue;
            uint32_t ra = r16(lg + 0x18);
            if (ra < 0x1E || ra + 16 > 510) continue;
            uint64_t l = r64(lg + ra);
            if (validas && l < lsn) continue;
            validas++; lsn = l;
            limpio = r16(lg + ra + 0x0C) == 0xFFFFu || (r16(lg + ra + 0x0E) & 2u);
        }
        if (!validas) { dice(e, "el diario ($LogFile) no se entiende: pasale chkdsk en Windows"); ntfsw_cierra(e); return NTFSW_E_NO; }
        if (!limpio) { dice(e, "el diario de Windows tiene cosas pendientes (no se apago del todo): arranca Windows y apagalo bien"); ntfsw_cierra(e); return NTFSW_E_NO; }
    }
    /* hibernado o con inicio rapido */
    struct ntfs_dirent d;
    if (ntfs_stat(v, "/hiberfil.sys", &d) == 0 && d.size >= 4096u) {
        uint8_t h[4];
        if (ntfs_read(v, "/hiberfil.sys", 0, h, 4) == 4 && ((h[0] == 'h' && h[1] == 'i' && h[2] == 'b' && h[3] == 'r') || (h[0] == 'H' && h[1] == 'I' && h[2] == 'B' && h[3] == 'R'))) {
            dice(e, "Windows esta hibernado o con inicio rapido: arrancalo y apagalo con Mayus pulsada (o desactiva el inicio rapido)"); ntfsw_cierra(e); return NTFSW_E_NO;
        }
    }
    /* $UpCase */
    if (ntfs_read_mref(v, 10, 0, e->up, 131072u) != 131072) { dice(e, "no se pudo leer $UpCase"); ntfsw_cierra(e); return NTFSW_E_NO; }
    for (uint32_t i = 0; i < 65536u; i++) e->up[i] = r16((uint8_t *)e->up + 2u * i);
    /* $Bitmap (6) y $MFTMirr (1) */
    if ((r = rec_lee(e, 6, e->rn)) != 0) { ntfsw_cierra(e); return r; }
    a = at_busca(e->rn, e->rs, T_DATA, 0, 0);
    if (!a || !a[8] || nr_tramos(e, a, e->bm, MAX_RUNS, &e->nbm) || r64(a + 48) * 8u < e->ncl) { dice(e, "$Bitmap no se entiende"); ntfsw_cierra(e); return NTFSW_E_NO; }
    if ((r = rec_lee(e, 1, e->rn)) != 0) { ntfsw_cierra(e); return r; }
    a = at_busca(e->rn, e->rs, T_DATA, 0, 0);
    if (!a || !a[8]) { dice(e, "$MFTMirr no se entiende"); ntfsw_cierra(e); return NTFSW_E_NO; }
    e->mirr_n = (uint32_t)(r64(a + 48) / e->rs);
    if (e->mirr_n < 4 || e->mirr_lcn >= e->ncl) { dice(e, "$MFTMirr no se entiende"); ntfsw_cierra(e); return NTFSW_E_NO; }
    /* lo libre: el mapa entero, a trozos */
    uint64_t bytes = (e->ncl + 7u) / 8u, libres = 0;
    for (uint64_t o = 0; o < bytes; o += 4096u) {
        uint32_t k = bytes - o < 4096u ? (uint32_t)(bytes - o) : 4096u;
        uint64_t q = 0, off = donde(e, e->bm, e->nbm, o, &q);
        if (!off || lee(e, off, k <= q ? k : (uint32_t)q, e->tmp)) { dice(e, "$Bitmap no se lee"); ntfsw_cierra(e); return NTFSW_E_NO; }
        if (k > q) k = (uint32_t)q;
        for (uint32_t i = 0; i < k; i++) {
            uint8_t x = e->tmp[i];
            if (x == 0xFF) continue;                                    /* lo normal: bytes enteros usados o libres */
            if (!x && (o + i + 1u) * 8u <= e->ncl) { libres += 8u; continue; }
            for (int b = 0; b < 8; b++) if (!(x >> b & 1u) && (o + i) * 8u + (uint32_t)b < e->ncl) libres++;
        }
        if (k < 4096u && o + k < bytes) o -= 4096u - k;
    }
    e->libres = libres;
    e->reserva = e->ncl / 50u; if (e->reserva > (64ull << 20) / e->cl) e->reserva = (64ull << 20) / e->cl;   /* lo que se deja a Windows */
    e->hint = 0; e->mft_hint = 24;
    return 0;
}
void ntfsw_cierra(struct ntfsw *e)
{
    if (e->sucio && e->rn && !e->roto) { (void)vol_flags(e, 0); e->sucio = 0; }   /* si algo quedo a medias, sigue sucio */
    struct ntfs_vol *v = e->v;
    uint8_t **p[] = { &e->r0, &e->rd, &e->rn, &e->tmp, &e->blk, &e->blk2, &e->ent };
    if (e->ir) { e->v->io.free(e->ir); e->ir = 0; }
    for (unsigned i = 0; i < sizeof p / sizeof p[0]; i++) if (*p[i]) { v->io.free(*p[i]); *p[i] = 0; }
    if (e->up) v->io.free(e->up);
    if (e->bm) v->io.free(e->bm);
    e->up = 0; e->bm = 0;
}
uint64_t ntfsw_libre(const struct ntfsw *e) { return e->libres > e->reserva ? (e->libres - e->reserva) * e->cl : 0; }

/* ---------------------------------------------------------------- registros nuevos del $MFT */
/* el bit i del $BITMAP del $MFT (atributo a del registro 0): lee y, si poner >= 0, cambia */
static int mft_bit(struct ntfsw *e, uint8_t *a, uint64_t i, int poner)
{
    if (!a[8]) {
        if (i / 8u >= r32(a + 16)) return 1;
        uint8_t *p = at_val(a) + i / 8u; int v = *p >> (i % 8u) & 1u;
        if (poner >= 0) { if (poner) *p |= (uint8_t)(1u << (i % 8u)); else *p &= (uint8_t)~(1u << (i % 8u)); }
        return v;                                                       /* el registro 0 lo escribe quien llama */
    }
    struct ntfs_run rr[64]; uint32_t n;
    int r = nr_tramos(e, a, rr, 64, &n); if (r) return r;
    if (i / 8u >= r64(a + 48)) return 1;
    uint64_t off = donde(e, rr, n, i / 8u, 0); if (!off) return NTFS_E_CORRUPT;
    uint8_t s[512]; if (lee(e, off & ~511ull, 512, s)) return NTFS_E_IO;
    uint8_t *p = s + off % 512u; int v = *p >> (i % 8u) & 1u;
    if (poner >= 0) { if (poner) *p |= (uint8_t)(1u << (i % 8u)); else *p &= (uint8_t)~(1u << (i % 8u)); r = marca_sucio(e); if (!r) r = esc(e, off & ~511ull, 512, s); if (r) return r; }
    return v;
}
static void rec_vacio(struct ntfsw *e, uint8_t *b, uint64_t k, uint16_t seq)
{
    set0(b, e->rs);
    b[0] = 'F'; b[1] = 'I'; b[2] = 'L'; b[3] = 'E';
    uint32_t uc = e->rs / 512u + 1u, a0 = al8(0x30u + 2u * uc);
    w16(b + 4, 0x30); w16(b + 6, uc); w16(b + 0x10, seq); w16(b + 0x14, a0); w32(b + 0x18, a0 + 8u); w32(b + 0x1C, e->rs);
    w32(b + 0x2C, (uint32_t)k);
    w32(b + a0, T_FIN);
}
/* el $MFT crece (registro 0: tramos y tamanos de $DATA y de su $BITMAP) */
static int mft_crece(struct ntfsw *e)
{
    int r = rec_lee(e, 0, e->r0); if (r) return r;
    uint8_t *ad = at_busca(e->r0, e->rs, T_DATA, 0, 0);
    if (!ad || !ad[8] || at_busca(e->r0, e->rs, T_ALIST, 0, 0)) { dice(e, "el $MFT tiene lista de atributos"); return NTFSW_E_NO; }
    struct ntfs_run *rr = e->v->io.alloc(MAX_RUNS * (uint32_t)sizeof *rr); if (!rr) return NTFS_E_NOMEM;
    uint32_t n; r = nr_tramos(e, ad, rr, MAX_RUNS - 1u, &n);
    uint64_t tam = r64(ad + 48), nrec0 = tam / e->rs;
    uint64_t cuantos = nrec0 / 8u; if (cuantos < 64u) cuantos = 64u; if (cuantos > 4096u) cuantos = 4096u;   /* crece un octavo: pocos trozos */
    uint64_t bytes = cuantos * e->rs; if (bytes % e->cl) bytes += e->cl - bytes % e->cl;
    uint64_t quiero = bytes / e->cl, lcn = 0, got = 0;
    if (!r) {
        uint64_t cerca = n && rr[n - 1].lcn >= 0 ? (uint64_t)rr[n - 1].lcn + rr[n - 1].len : 0;
        r = reserva(e, cerca, quiero, &lcn, &got, 1);
        if (!r) {                                                      /* lo que haya seguido, en registros enteros */
            bytes = got * e->cl / e->rs * e->rs;
            uint64_t usa = (bytes + e->cl - 1u) / e->cl;
            if (!bytes) { (void)suelta(e, lcn, got); r = NTFSW_E_LLENO; }
            else if (usa < got) { (void)suelta(e, lcn + usa, got - usa); got = usa; }
        }
    }
    if (r) { e->v->io.free(rr); return r; }
    uint64_t nuevos = bytes / e->rs;
    for (uint64_t i = 0; i < nuevos; i++) {                            /* registros vacios en lo nuevo */
        rec_vacio(e, e->rn, nrec0 + i, 1);
        cpy(e->tmp, e->rn, e->rs); protege(e->tmp, e->rs);
        r = marca_sucio(e); if (!r) r = esc(e, lcn * e->cl + i * e->rs, e->rs, e->tmp);
        if (r) { (void)suelta(e, lcn, got); e->v->io.free(rr); return r; }
    }
    tramo_mas(rr, &n, lcn, got);
    r = nr_pon(e, e->r0, &ad, rr, n, r64(ad + 40) + bytes, tam + bytes, r64(ad + 56) + bytes);
    if (r) { (void)suelta(e, lcn, got); e->v->io.free(rr); return r == NTFSW_E_TROZOS ? (dice(e, "el $MFT esta demasiado troceado"), NTFSW_E_NO) : r; }
    /* su $BITMAP tiene que cubrir los registros nuevos */
    uint8_t *ab = at_busca(e->r0, e->rs, T_BITMAP, 0, 0);
    uint64_t hace = ((tam + bytes) / e->rs + 63u) / 64u * 8u;
    if (!ab) r = NTFS_E_CORRUPT;
    else if (!ab[8]) {
        if (r32(ab + 16) < hace) { uint32_t off = (uint32_t)(ab - e->r0); r = at_redim(e, e->r0, ab, r16(ab + 20) + (uint32_t)hace); ab = e->r0 + off; if (!r) w32(ab + 16, (uint32_t)hace); }
    } else if (r64(ab + 48) < hace) {
        struct ntfs_run br[64]; uint32_t bn; r = nr_tramos(e, ab, br, 63, &bn);
        uint64_t asig = r64(ab + 40), viejo = r64(ab + 56);
        while (!r && asig < hace) {                                    /* un cluster mas para el mapa */
            uint64_t l2, g2; r = reserva(e, 0, 1, &l2, &g2, 1); if (r) break;
            for (uint32_t q = 0; q < e->cl && !r; q += 512u) { uint8_t z[512]; set0(z, 512); r = esc(e, l2 * e->cl + q, 512, z); }
            tramo_mas(br, &bn, l2, 1); asig += e->cl;
        }
        for (uint64_t q = viejo & ~511ull; !r && q < hace; q += 512u) {   /* lo que pasa a estar inicializado, a ceros */
            uint64_t off = donde(e, br, bn, q, 0); uint8_t s[512];
            if (!off) { r = NTFS_E_CORRUPT; break; }
            r = lee(e, off, 512, s); if (r) break;
            for (uint32_t z = 0; z < 512u; z++) if (q + z >= viejo) s[z] = 0;
            r = esc(e, off, 512, s);
        }
        if (!r) r = nr_pon(e, e->r0, &ab, br, bn, asig, hace, hace);
    }
    if (!r) r = rec_esc(e, 0, e->r0);
    if (r) { (void)suelta(e, lcn, got); e->v->io.free(rr); return r; }
    /* el lector tambien tiene que ver el $MFT nuevo */
    struct ntfs_run *viejos = e->v->mft_runs;
    struct ntfs_run *nv = e->v->io.alloc((n + 1u) * (uint32_t)sizeof *nv);
    if (!nv) { e->v->io.free(rr); return NTFS_E_NOMEM; }
    cpy(nv, rr, n * (uint32_t)sizeof *nv);
    e->v->mft_runs = nv; e->v->mft_nruns = n; e->v->mft_records = (tam + bytes) / e->rs;
    if (viejos) e->v->io.free(viejos);
    e->v->io.free(rr);
    e->mft_hint = nrec0;
    return 0;
}
/* un registro libre (ya marcado en el $BITMAP del $MFT) y su numero de secuencia */
static int mft_nuevo(struct ntfsw *e, uint64_t *k, uint16_t *seq)
{
    for (int vuelta = 0; vuelta < 3; vuelta++) {
        int r = rec_lee(e, 0, e->r0); if (r) return r;
        uint8_t *ab = at_busca(e->r0, e->rs, T_BITMAP, 0, 0);
        if (!ab) return NTFS_E_CORRUPT;
        uint64_t nrec = e->v->mft_records;
        for (uint64_t i = e->mft_hint < 24 ? 24 : e->mft_hint; i < nrec; i++) {
            int b = mft_bit(e, ab, i, -1); if (b < 0) return b;
            if (b) continue;
            uint64_t off; uint8_t *x = e->rn; uint16_t s = 1;
            if (rec_pos(e, i, &off) == 0 && lee(e, off, e->rs, x) == 0 && x[0] == 'F' && x[1] == 'I' && x[2] == 'L' && x[3] == 'E') {
                if (arregla(x, e->rs, "FILE") == 0 && (r16(x + 0x16) & REC_EN_USO)) continue;   /* marcado libre pero en uso: no se toca */
                s = r16(x + 0x10); if (!s) s = 1;
            }
            b = mft_bit(e, ab, i, 1); if (b < 0) return b;
            if (!ab[8]) { r = rec_esc(e, 0, e->r0); if (r) return r; }
            *k = i; *seq = s; e->mft_hint = i + 1u;
            return 0;
        }
        r = mft_crece(e); if (r) return r;
    }
    return NTFSW_E_LLENO;
}
static int mft_suelta(struct ntfsw *e, uint64_t k)
{
    int r = rec_lee(e, 0, e->r0); if (r) return r;
    uint8_t *ab = at_busca(e->r0, e->rs, T_BITMAP, 0, 0);
    if (!ab) return NTFS_E_CORRUPT;
    int b = mft_bit(e, ab, k, 0); if (b < 0) return b;
    if (!ab[8]) r = rec_esc(e, 0, e->r0);
    if (k < e->mft_hint) e->mft_hint = k;
    return r;
}

/* ---------------------------------------------------------------- el indice $I30 de una carpeta (arbol B+) */
#define PROF_MAX 12
struct paso { int raiz; uint64_t vcn; uint32_t pos; };                 /* nodo y entrada elegida (bytes desde su cabecera) */
static uint8_t *raiz_attr(struct ntfsw *e, uint8_t *rd) { return at_busca(rd, e->rs, T_IROOT, I30, 4); }
static uint8_t *raiz_cab(uint8_t *a) { return at_val(a) + 16; }
static int ia_tramos(struct ntfsw *e, uint8_t *rd, struct ntfs_run *ir, uint32_t max, uint32_t *n)
{
    uint8_t *a = at_busca(rd, e->rs, T_IALLOC, I30, 4);
    if (!a) { *n = 0; return 0; }
    return nr_tramos(e, a, ir, max, n);
}
static int blk_lee(struct ntfsw *e, const struct ntfs_run *ir, uint32_t n, uint64_t vcn, uint8_t *b)
{
    uint64_t q = 0, off = donde(e, ir, n, vcn * e->ivcn, &q);
    if (!off || q < e->is) return NTFS_E_CORRUPT;
    int r = lee(e, off, e->is, b); if (r) return r;
    r = arregla(b, e->is, "INDX"); if (r) return r;
    if (r64(b + 0x10) != vcn || r32(b + 0x18) + 0x18u > e->is || r32(b + 0x1C) + 0x18u > e->is || r32(b + 0x20) + 0x18u > e->is) return NTFS_E_CORRUPT;
    return 0;
}
static int blk_esc(struct ntfsw *e, const struct ntfs_run *ir, uint32_t n, uint64_t vcn, const uint8_t *b)
{
    uint64_t q = 0, off = donde(e, ir, n, vcn * e->ivcn, &q);
    if (!off || q < e->is) return NTFS_E_CORRUPT;
    int r = marca_sucio(e); if (r) return r;
    cpy(e->tmp, b, e->is); protege(e->tmp, e->is);
    return esc(e, off, e->is, e->tmp);
}
static void blk_nuevo(struct ntfsw *e, uint8_t *b, uint64_t vcn, uint32_t flags)
{
    set0(b, e->is);
    b[0] = 'I'; b[1] = 'N'; b[2] = 'D'; b[3] = 'X';
    uint32_t uc = e->is / 512u + 1u, eo = al8(0x28u + 2u * uc) - 0x18u;
    w16(b + 4, 0x28); w16(b + 6, uc); w64(b + 0x10, vcn);
    w32(b + 0x18, eo); w32(b + 0x1C, eo); w32(b + 0x20, e->is - 0x18u); b[0x24] = (uint8_t)flags;
}
/* un bloque nuevo del indice de la carpeta (rd): crea $INDEX_ALLOCATION y $BITMAP si no estan, y crece si hace falta */
static int idx_nuevo(struct ntfsw *e, uint64_t dk, uint64_t *vcn)
{
    uint8_t *rd = e->rd;
    uint8_t *ia = at_busca(rd, e->rs, T_IALLOC, I30, 4), *bm = at_busca(rd, e->rs, T_BITMAP, I30, 4);
    if (!ia) {
        ia = at_anade(e, rd, T_IALLOC, I30, 4, 0x50, 0); if (!ia) return NTFSW_E_CARPETA;
        w16(ia + 32, 0x48); w64(ia + 24, ~0ull);
    }
    bm = at_busca(rd, e->rs, T_BITMAP, I30, 4);
    if (!bm) {
        bm = at_anade(e, rd, T_BITMAP, I30, 4, 0x28, 1); if (!bm) return NTFSW_E_CARPETA;
        w32(bm + 16, 8); w16(bm + 20, 0x20);
    }
    if (bm[8]) return NTFSW_E_CARPETA;                                 /* mapa no residente: carpeta enorme, no se toca */
    ia = at_busca(rd, e->rs, T_IALLOC, I30, 4);
    uint64_t nb = r64(ia + 40) / e->is;
    uint8_t *val = at_val(bm); uint32_t vl = r32(bm + 16);
    uint64_t i = 0;
    while (i < nb && i / 8u < vl && (val[i / 8u] >> (i % 8u) & 1u)) i++;
    if (i >= nb) {                                                     /* crece: un bloque mas (o un cluster con varios) */
        struct ntfs_run *ir = e->ir; uint32_t n; int r = nr_tramos(e, ia, ir, 255, &n);
        if (r == NTFS_E_CORRUPT && r64(ia + 40) == 0) { n = 0; r = 0; }
        if (r) return r;
        uint64_t ncl = e->is >= e->cl ? e->is / e->cl : 1u, lcn, got;
        uint64_t cerca = n ? (uint64_t)ir[n - 1].lcn + ir[n - 1].len : 0;
        uint64_t bloques = nb / 4u; if (bloques < 8u) bloques = 8u; if (bloques > 256u) bloques = 256u;
        r = reserva(e, cerca, ncl * bloques, &lcn, &got, 1); if (r) return r;  /* crece un cuarto (de 8 a 256 bloques): pocos trozos */
        if (got < ncl) { (void)suelta(e, lcn, got); return NTFSW_E_LLENO; }
        if (got % ncl) { (void)suelta(e, lcn + got - got % ncl, got % ncl); got -= got % ncl; }
        tramo_mas(ir, &n, lcn, got);
        uint64_t asig = r64(ia + 40) + got * e->cl;
        r = nr_pon(e, rd, &ia, ir, n, asig, asig, asig);
        if (r) { (void)suelta(e, lcn, got); return r == NTFSW_E_TROZOS ? NTFSW_E_CARPETA : r; }
        nb = asig / e->is;
        uint32_t hace = (uint32_t)((nb + 63u) / 64u * 8u);
        bm = at_busca(rd, e->rs, T_BITMAP, I30, 4);
        if (r32(bm + 16) < hace) {
            uint32_t vo = r16(bm + 20);
            r = at_redim(e, rd, bm, vo + hace); if (r) return r;
            bm = at_busca(rd, e->rs, T_BITMAP, I30, 4); w32(bm + 16, hace);
        }
        val = at_val(bm);
    }
    val[i / 8u] |= (uint8_t)(1u << (i % 8u));
    *vcn = i * (e->is / e->ivcn);
    return rec_esc(e, dk, rd);
}
/* la entrada que va al indice: mref, largos, y la clave ($FILE_NAME); con hijo, el VCN al final */
static uint32_t entrada(uint8_t *o, uint64_t mref, const uint8_t *fn, uint32_t fnl)
{
    uint32_t len = al8(0x10u + fnl);
    set0(o, len);
    w64(o, mref); w16(o + 8, len); w16(o + 10, fnl); w16(o + 12, 0);
    cpy(o + 0x10, fn, fnl);
    return len;
}
/* busca el sitio de (nom) en el indice de la carpeta dk (rd cargado): camino hasta la hoja; *hallado = 1 si ya esta */
static int busca(struct ntfsw *e, const uint16_t *nom, uint32_t nl, struct paso *cam, int *prof, int *hallado)
{
    uint8_t *ra = raiz_attr(e, e->rd); if (!ra || ra[8]) return NTFS_E_CORRUPT;
    struct ntfs_run *ir = e->ir; uint32_t nir; int r = ia_tramos(e, e->rd, ir, 256, &nir); if (r) return r;
    *prof = 0; *hallado = 0;
    uint8_t *h = raiz_cab(ra); int raiz = 1; uint64_t vcn = 0; uint32_t lim = r32(ra + 16) - 16u;
    for (;;) {
        if (*prof >= PROF_MAX) return NTFS_E_CORRUPT;
        uint32_t o = r32(h), fin = r32(h + 4);
        if (fin > lim || o >= fin) return NTFS_E_CORRUPT;
        uint8_t *p = 0;
        while (o + 0x10 <= fin) {
            p = h + o; uint32_t len = r16(p + 8), fl = r16(p + 12);
            if (len < 0x10 || o + len > fin) return NTFS_E_CORRUPT;
            if (fl & IE_FIN) break;
            uint32_t kl = r16(p + 10); if (kl < 0x42 || 0x10u + kl > len) return NTFS_E_CORRUPT;
            int c = compara(e, nom, nl, p + 0x10 + 0x42, p[0x10 + 0x40]);
            if (!c) { *hallado = 1; break; }
            if (c < 0) break;
            o += len;
        }
        if (!p || o + 0x10 > fin) return NTFS_E_CORRUPT;
        cam[*prof].raiz = raiz; cam[*prof].vcn = vcn; cam[*prof].pos = o; (*prof)++;
        if (*hallado || !(r16(p + 12) & IE_HIJO)) return 0;
        vcn = r64(p + r16(p + 8) - 8u);
        r = blk_lee(e, ir, nir, vcn, e->blk); if (r) return r;
        h = e->blk + 0x18; raiz = 0; lim = e->is - 0x18u;
    }
}
/* la raiz baja a un bloque nuevo (y queda con solo la entrada final, apuntandolo); *vb el bloque, *eo donde empiezan sus entradas */
static int raiz_baja(struct ntfsw *e, uint64_t dk, uint64_t *vb, uint32_t *beo)
{
    /* primero la raiz se queda pequena (sus entradas, aparte), para que quepan $INDEX_ALLOCATION y $BITMAP en el registro */
    uint8_t *ra = raiz_attr(e, e->rd), *h = raiz_cab(ra);
    uint32_t o = r32(h), fin = r32(h + 4), nflags = h[12] & 1u, n = fin - o;
    if (n > 2u * e->is + 1024u) return NTFSW_E_CARPETA;
    cpy(e->ent, h + o, n);
    uint32_t nuevo = 16u + 16u + 0x18u, ao = (uint32_t)(ra - e->rd);   /* la raiz: cabecera y una entrada final con hijo */
    int r = at_redim(e, e->rd, ra, r16(ra + 20) + nuevo); if (r) return r;
    ra = e->rd + ao; w32(ra + 16, nuevo); h = raiz_cab(ra);
    w32(h, 0x10); w32(h + 4, 0x10 + 0x18); w32(h + 8, 0x10 + 0x18); h[12] = 1;
    uint8_t *p = h + 0x10; set0(p, 0x18); w16(p + 8, 0x18); w16(p + 12, IE_FIN | IE_HIJO);
    uint64_t vcn; r = idx_nuevo(e, dk, &vcn);
    if (r) { int r2 = rec_lee(e, dk, e->rd); return r2 ? r2 : r; }     /* no ha escrito nada: la raiz vuelve como estaba */
    blk_nuevo(e, e->blk, vcn, nflags);                                 /* desde aqui, un fallo deja la carpeta a medias */
    uint8_t *bh = e->blk + 0x18; uint32_t eo = r32(bh);
    struct ntfs_run *ir = e->ir; uint32_t nir;
    if (eo + n > r32(bh + 8)) r = NTFSW_E_CARPETA;
    else { cpy(bh + eo, e->ent, n); w32(bh + 4, eo + n); r = ia_tramos(e, e->rd, ir, 256, &nir); }
    if (!r) r = blk_esc(e, ir, nir, vcn, e->blk);
    if (!r) { ra = raiz_attr(e, e->rd); w64(raiz_cab(ra) + 0x10 + 0x10, vcn); *vb = vcn; *beo = eo; r = rec_esc(e, dk, e->rd); }
    if (r) e->roto = 1;
    return r;
}
static int idx_mete2(struct ntfsw *e, uint64_t dk, struct paso *cam, int prof, uint8_t *ent, uint32_t len);
/* mete la entrada (ent, len) en el indice de la carpeta dk, en orden; parte nodos si hace falta */
static int idx_mete(struct ntfsw *e, uint64_t dk, const uint16_t *nom, uint32_t nl, const uint8_t *ent0, uint32_t len0)
{
    uint8_t ent[1024]; uint32_t len = len0; cpy(ent, ent0, len0);
    int r = rec_lee(e, dk, e->rd); if (r) return r;
    {   /* con el registro casi lleno, la raiz baja ya: partir un bloque puede necesitar sitio para $INDEX_ALLOCATION y $BITMAP */
        uint8_t *ra = raiz_attr(e, e->rd); if (!ra || ra[8]) return NTFS_E_CORRUPT;
        uint8_t *h = raiz_cab(ra); uint64_t vb; uint32_t beo;
        if (e->rs - r32(e->rd + 0x18) < 64u && r32(h + 4) - r32(h) > 0x18u) { r = raiz_baja(e, dk, &vb, &beo); if (r) return r; }
    }
    struct paso cam[PROF_MAX + 1]; int prof, hallado;
    r = busca(e, nom, nl, cam, &prof, &hallado); if (r) return r;
    if (hallado) return NTFSW_E_EXISTE;
    if (e->libres < (uint64_t)(prof + 2) * (e->is >= e->cl ? e->is / e->cl : 1u)) return NTFSW_E_LLENO;   /* partir todo el camino */
    r = idx_mete2(e, dk, cam, prof, ent, len);
    if (r) e->roto = 1;                                                /* a medias: el volumen se queda marcado (chkdsk lo arregla) */
    return r;
}
static int idx_mete2(struct ntfsw *e, uint64_t dk, struct paso *cam, int prof, uint8_t *ent, uint32_t len)
{
    int r, nivel = prof - 1;
    while (nivel >= 0) {
        struct paso *c = &cam[nivel];
        struct ntfs_run *ir = e->ir; uint32_t nir; r = ia_tramos(e, e->rd, ir, 256, &nir); if (r) return r;
        if (c->raiz) {
            uint8_t *ra = raiz_attr(e, e->rd); uint8_t *h = raiz_cab(ra);
            uint32_t fin = r32(h + 4), ao = (uint32_t)(ra - e->rd), vl = r32(ra + 16), reo = r32(h);
            if (at_redim(e, e->rd, ra, r16(ra + 20) + vl + len) == 0) {
                ra = e->rd + ao; w32(ra + 16, vl + len); h = raiz_cab(ra);
                mov(h + c->pos + len, h + c->pos, fin - c->pos); cpy(h + c->pos, ent, len);
                w32(h + 4, fin + len); w32(h + 8, fin + len);
                return rec_esc(e, dk, e->rd);
            }
            /* no cabe en el registro: la raiz baja a un bloque y se sigue metiendo alli (la raiz queda con sitio) */
            if (prof >= PROF_MAX) return NTFSW_E_CARPETA;
            uint32_t pos = c->pos;                                       /* c es cam[0], que se pisa abajo */
            uint64_t vb; uint32_t beo; r = raiz_baja(e, dk, &vb, &beo); if (r) return r;
            for (int k = prof; k > 0; k--) cam[k] = cam[k - 1];
            prof++;
            cam[0].raiz = 1; cam[0].vcn = 0; cam[0].pos = 0x10;
            cam[1].raiz = 0; cam[1].vcn = vb; cam[1].pos = pos - reo + beo;
            nivel = 1;
            continue;
        }
        r = blk_lee(e, ir, nir, c->vcn, e->blk); if (r) return r;
        uint8_t *h = e->blk + 0x18; uint32_t fin = r32(h + 4);
        if (fin + len <= r32(h + 8)) {                                    /* cabe en el bloque */
            mov(h + c->pos + len, h + c->pos, fin - c->pos); cpy(h + c->pos, ent, len);
            w32(h + 4, fin + len);
            return blk_esc(e, ir, nir, c->vcn, e->blk);
        }
        /* no cabe: se parte en dos y la mediana sube */
        uint32_t eo = r32(h), tot = fin - eo + len;
        uint8_t *L = e->ent; uint32_t off[600], n = 0;
        cpy(L, h + eo, c->pos - eo); cpy(L + c->pos - eo, ent, len); cpy(L + c->pos - eo + len, h + c->pos, fin - c->pos);
        for (uint32_t o = 0; o < tot && n < 600; ) { off[n++] = o; uint32_t l = r16(L + o + 8); if (l < 0x10 || (r16(L + o + 12) & IE_FIN)) break; o += l; }
        if (n < 4 || !(r16(L + off[n - 1] + 12) & IE_FIN)) return NTFS_E_CORRUPT;
        uint32_t m, acum = 0;                                            /* la mediana, a la mitad (en bytes); a la derecha queda alguna */
        for (m = 0; m + 3 < n; m++) { acum += r16(L + off[m] + 8); if (acum * 2u >= tot) break; }
        if (m < 1) m = 1;
        uint32_t flags = h[12] & 1u;
        uint8_t *med = L + off[m]; uint32_t mlen = r16(med + 8);
        uint64_t vi; r = idx_nuevo(e, dk, &vi); if (r) return r;
        r = ia_tramos(e, e->rd, ir, 256, &nir); if (r) return r;
        /* izquierda: las de antes de la mediana y una final (con el hijo que tenia la mediana) */
        blk_nuevo(e, e->blk2, vi, flags);
        uint8_t *lh = e->blk2 + 0x18; uint32_t lo = r32(lh);
        cpy(lh + lo, L, off[m]); lo += off[m];
        uint8_t *fe = lh + lo; set0(fe, 0x18);
        if (r16(med + 12) & IE_HIJO) { w16(fe + 8, 0x18); w16(fe + 12, IE_FIN | IE_HIJO); w64(fe + 0x10, r64(med + mlen - 8u)); lo += 0x18; }
        else { w16(fe + 8, 0x10); w16(fe + 12, IE_FIN); lo += 0x10; }
        w32(lh + 4, lo);
        r = blk_esc(e, ir, nir, vi, e->blk2); if (r) return r;
        /* derecha (el mismo bloque): las de despues de la mediana y la final de siempre */
        uint32_t desde = off[m] + mlen;
        cpy(h + eo, L + desde, tot - desde); w32(h + 4, eo + tot - desde);
        r = blk_esc(e, ir, nir, c->vcn, e->blk); if (r) return r;
        /* la mediana sube, apuntando a la izquierda */
        uint8_t sube[1024]; uint32_t sl2 = mlen;
        cpy(sube, med, mlen);
        if (!(r16(sube + 12) & IE_HIJO)) { sl2 = mlen + 8u; w16(sube + 8, sl2); w16(sube + 12, r16(sube + 12) | IE_HIJO); }
        w64(sube + sl2 - 8u, vi);
        cpy(ent, sube, sl2); len = sl2;
        nivel--;
        r = rec_lee(e, dk, e->rd); if (r) return r;                       /* idx_nuevo lo ha cambiado */
    }
    return NTFS_E_CORRUPT;
}

/* ---------------------------------------------------------------- registros de archivos y carpetas */
/* descriptor de seguridad por defecto (como ntfs-3g): duenos Administradores, Todos con control total, heredable */
static uint32_t sd_defecto(uint8_t *o)
{
    set0(o, 80);
    o[0] = 1; w16(o + 2, 0x8004); w32(o + 4, 48); w32(o + 8, 64); w32(o + 12, 0); w32(o + 16, 20);
    uint8_t *acl = o + 20; acl[0] = 2; w16(acl + 2, 28); w16(acl + 4, 1);
    uint8_t *ace = acl + 8; ace[0] = 0; ace[1] = 3; w16(ace + 2, 20); w32(ace + 4, 0x1F01FF);
    ace[8] = 1; ace[9] = 1; ace[15] = 1;                               /* S-1-1-0 */
    for (int k = 0; k < 2; k++) { uint8_t *sid = o + 48 + 16 * k; sid[0] = 1; sid[1] = 2; sid[7] = 5; w32(sid + 8, 32); w32(sid + 12, 544); }
    return 80;
}
/* el valor de $FILE_NAME */
static uint32_t fn_valor(uint8_t *o, uint64_t padre_ref, uint64_t t, uint64_t mt, uint64_t asig, uint64_t tam, uint32_t attrs, const uint16_t *nom, uint32_t nl)
{
    uint32_t n = 0x42u + 2u * nl;
    set0(o, n);
    w64(o, padre_ref); w64(o + 8, t); w64(o + 16, mt); w64(o + 24, t); w64(o + 32, t);
    w64(o + 40, asig); w64(o + 48, tam); w32(o + 56, attrs);
    o[64] = (uint8_t)nl; o[65] = 1;                                     /* espacio de nombres Win32 */
    for (uint32_t i = 0; i < nl; i++) w16(o + 66 + 2 * i, nom[i]);
    return n;
}
/* monta el registro k: $STANDARD_INFORMATION (seguridad de la carpeta pd), $FILE_NAME y, si hace falta, $SECURITY_DESCRIPTOR */
static int rec_monta(struct ntfsw *e, uint8_t *b, uint64_t k, uint16_t seq, int carpeta, uint8_t *pd, const uint8_t *fn, uint32_t fnl, uint64_t t, uint64_t mt)
{
    rec_vacio(e, b, k, seq);
    w16(b + 0x12, 1); w16(b + 0x16, REC_EN_USO | (carpeta ? REC_CARPETA : 0u));
    uint8_t *psi = at_busca(pd, e->rs, T_SI, 0, 0);
    uint32_t sid = psi && !psi[8] && r32(psi + 16) >= 72u ? r32(at_val(psi) + 0x34) : 0;
    uint32_t sil = sid ? 72u : 48u;
    uint8_t *a = at_anade(e, b, T_SI, 0, 0, 0x18u + sil, 1); if (!a) return NTFSW_E_CARPETA;
    w32(a + 16, sil); w16(a + 20, 0x18);
    uint8_t *v = at_val(a); w64(v, t); w64(v + 8, mt); w64(v + 16, t); w64(v + 24, t); w32(v + 32, 0x20);
    if (sid) w32(v + 0x34, sid);
    a = at_anade(e, b, T_FN, 0, 0, 0x18u + fnl, 1); if (!a) return NTFSW_E_CARPETA;
    w32(a + 16, fnl); w16(a + 20, 0x18); a[22] = 1; cpy(at_val(a), fn, fnl);
    if (!sid) {                                                        /* sin $Secure: su propio descriptor, el de la carpeta si es pequeno */
        uint8_t sd[1024]; uint32_t sdl = 0;
        uint8_t *psd = at_busca(pd, e->rs, T_SD, 0, 0);
        if (psd && !psd[8] && r32(psd + 16) <= 512u && r32(psd + 16) >= 20u) { sdl = r32(psd + 16); cpy(sd, at_val(psd), sdl); }
        else sdl = sd_defecto(sd);
        a = at_anade(e, b, T_SD, 0, 0, 0x18u + sdl, 1); if (!a) return NTFSW_E_CARPETA;
        w32(a + 16, sdl); w16(a + 20, 0x18); cpy(at_val(a), sd, sdl);
    }
    return 0;
}

/* ---------------------------------------------------------------- rutas */
/* la entrada que ha encontrado busca (en la raiz de e->rd o en e->blk) */
static uint8_t *hallada(struct ntfsw *e, const struct paso *c)
{
    return c->raiz ? raiz_cab(raiz_attr(e, e->rd)) + c->pos : e->blk + 0x18 + c->pos;
}
/* una ruta, componente a componente por el arbol B+ de cada carpeta (no recorre las carpetas enteras) */
static int resuelve(struct ntfsw *e, const char *ruta, uint64_t *k, uint64_t *ref, uint32_t *attrs)
{
    *k = NTFS_ROOT; *attrs = 0x10000000u;
    int r = rec_lee(e, *k, e->rd); if (r) return r;
    *ref = *k | (uint64_t)r16(e->rd + 0x10) << 48;
    for (const char *p = ruta; *p;) {
        while (*p == '/') p++;
        if (!*p) break;
        uint32_t l = 0; while (p[l] && p[l] != '/') l++;
        if (!(*attrs & 0x10000000u)) return NTFS_E_NOTDIR;
        uint16_t nom[256]; uint32_t nl;
        r = nombre16(p, l, nom, &nl, 0); if (r) return NTFS_E_NOENT;
        r = rec_lee(e, *k, e->rd); if (r) return r;
        if (!(r16(e->rd + 0x16) & REC_CARPETA)) return NTFS_E_NOTDIR;
        struct paso cam[PROF_MAX + 1]; int prof, h;
        r = busca(e, nom, nl, cam, &prof, &h); if (r) return r;
        if (!h) return NTFS_E_NOENT;
        uint8_t *q = hallada(e, &cam[prof - 1]);
        *ref = r64(q); *k = *ref & 0xFFFFFFFFFFFFull; *attrs = r32(q + 0x10 + 56);
        p += l;
    }
    return 0;
}
static int parte(const char *ruta, char *dir, uint32_t cap, const char **nom, uint32_t *nl)
{
    uint32_t n = sl(ruta);
    while (n > 1 && ruta[n - 1] == '/') n--;
    uint32_t i = n; while (i > 0 && ruta[i - 1] != '/') i--;
    if (i == n || i == 0) return NTFS_E_ARG;
    uint32_t dl = i > 1 ? i - 1u : 1u; if (dl + 1u > cap) return NTFS_E_ARG;
    cpy(dir, ruta, dl); dir[dl] = 0;
    *nom = ruta + i; *nl = n - i;
    return 0;
}
/* la carpeta de arriba: su registro (en e->rd) y su referencia con secuencia */
static int padre_de(struct ntfsw *e, const char *ruta, uint64_t *dk, uint64_t *dref, uint16_t *nom, uint32_t *nl)
{
    char dir[NTFS_PATH_MAX]; const char *n8; uint32_t l8;
    int r = parte(ruta, dir, sizeof dir, &n8, &l8); if (r) return r;
    r = nombre16(n8, l8, nom, nl, 1); if (r) return r;
    uint32_t at; uint64_t ref0;
    r = resuelve(e, dir, dk, &ref0, &at); if (r) return r;
    if (!(at & 0x10000000u)) return NTFS_E_NOTDIR;
    r = rec_lee(e, *dk, e->rd); if (r) return r;
    if (!(r16(e->rd + 0x16) & REC_CARPETA) || at_busca(e->rd, e->rs, T_ALIST, 0, 0) || r64(e->rd + 0x20)) return NTFSW_E_CARPETA;
    uint8_t *ra = raiz_attr(e, e->rd); if (!ra || ra[8]) return NTFSW_E_CARPETA;
    uint8_t *si = at_busca(e->rd, e->rs, T_SI, 0, 0);
    if (si && !si[8] && (r32(at_val(si) + 32) & 0x4C00u)) return NTFSW_E_CARPETA;   /* comprimida, cifrada o un enlace (reparse) */
    *dref = *dk | (uint64_t)r16(e->rd + 0x10) << 48;
    return 0;
}
/* 1 si en la carpeta dk ya hay ese nombre (sin mirar mayusculas), con sus atributos de $FILE_NAME */
static int existe(struct ntfsw *e, uint64_t dk, const uint16_t *nom, uint32_t nl, uint32_t *attrs)
{
    int r = rec_lee(e, dk, e->rd); if (r) return r;
    struct paso cam[PROF_MAX + 1]; int prof, hallado;
    r = busca(e, nom, nl, cam, &prof, &hallado); if (r) return r;
    if (hallado && attrs) *attrs = r32(hallada(e, &cam[prof - 1]) + 0x10 + 56);
    return hallado;
}

/* ---------------------------------------------------------------- lo que se usa desde fuera */
int ntfsw_mkdir(struct ntfsw *e, const char *ruta)
{
    uint64_t dk, dref; uint16_t nom[256]; uint32_t nl, at = 0;
    int r = padre_de(e, ruta, &dk, &dref, nom, &nl); if (r) return r;
    r = existe(e, dk, nom, nl, &at); if (r) return r < 0 ? r : (at & 0x10000000u) ? 0 : NTFSW_E_EXISTE;
    uint8_t cpib = at_val(raiz_attr(e, e->rd))[12];                     /* clusters por bloque de indice, como en la de arriba */
    uint64_t k; uint16_t seq; r = mft_nuevo(e, &k, &seq); if (r) return r;
    r = rec_lee(e, dk, e->rd); if (r) { (void)mft_suelta(e, k); return r; }
    uint64_t t = ahora100(e, 0);
    uint8_t fn[0x42 + 512]; uint32_t fnl = fn_valor(fn, dref, t, t, 0, 0, 0x10000020u, nom, nl);
    uint8_t *b = e->rn;
    r = rec_monta(e, b, k, seq, 1, e->rd, fn, fnl, t, t);
    uint8_t *a = r ? 0 : at_anade(e, b, T_IROOT, I30, 4, 0x20u + 48u, 1);
    if (!a) { (void)mft_suelta(e, k); return r ? r : NTFSW_E_CARPETA; }
    w32(a + 16, 48); w16(a + 20, 0x20);
    uint8_t *v = at_val(a); w32(v, T_FN); w32(v + 4, 1); w32(v + 8, e->is); v[12] = cpib;
    uint8_t *h = v + 16; w32(h, 0x10); w32(h + 4, 0x20); w32(h + 8, 0x20); h[12] = 0;
    uint8_t *p = h + 0x10; w16(p + 8, 0x10); w16(p + 12, IE_FIN);
    r = rec_esc(e, k, b); if (r) { (void)mft_suelta(e, k); return r; }
    uint8_t ent[1024]; uint32_t el = entrada(ent, k | (uint64_t)seq << 48, fn, fnl);
    r = idx_mete(e, dk, nom, nl, ent, el);
    if (r) { rec_vacio(e, b, k, (uint16_t)(seq + 1u)); (void)rec_esc(e, k, b); (void)mft_suelta(e, k); }
    return r;
}
int ntfsw_crea(struct ntfsw *e, const char *ruta, struct ntfsw_arch *a)
{
    set0(a, sizeof *a);
    uint64_t dk, dref;
    int r = padre_de(e, ruta, &dk, &dref, a->nom, &a->nl); if (r) return r;
    r = existe(e, dk, a->nom, a->nl, 0); if (r) return r < 0 ? r : NTFSW_E_EXISTE;
    r = mft_nuevo(e, &a->k, &a->seq); if (r) return r;
    a->padre = dref;
    a->cap = 64; a->runs = e->v->io.alloc(a->cap * (uint32_t)sizeof *a->runs);
    a->cola = e->v->io.alloc(e->cl);
    if (!a->runs || !a->cola) { ntfsw_descarta(e, a); return NTFS_E_NOMEM; }
    a->ok = 1;
    return 0;
}
/* n clusters enteros de datos al disco (pedidos seguidos si se puede) */
static int datos(struct ntfsw *e, struct ntfsw_arch *a, const uint8_t *d, uint64_t n)
{
    while (n) {
        uint64_t cerca = a->nruns ? (uint64_t)a->runs[a->nruns - 1].lcn + a->runs[a->nruns - 1].len : e->hint, lcn, got;
        int r = reserva(e, cerca, n > 65536u ? 65536u : n, &lcn, &got, 0); if (r) return r;
        r = marca_sucio(e); if (!r) r = esc(e, lcn * e->cl, (uint32_t)(got * e->cl), d);
        if (r) { (void)suelta(e, lcn, got); return r; }
        if (a->nruns + 1u >= a->cap) {
            if (a->cap >= MAX_RUNS) { (void)suelta(e, lcn, got); return NTFSW_E_TROZOS; }
            struct ntfs_run *m = e->v->io.alloc(a->cap * 2u * (uint32_t)sizeof *m);
            if (!m) { (void)suelta(e, lcn, got); return NTFS_E_NOMEM; }
            cpy(m, a->runs, a->nruns * (uint32_t)sizeof *m); e->v->io.free(a->runs); a->runs = m; a->cap *= 2u;
        }
        tramo_mas(a->runs, &a->nruns, lcn, got);
        a->ncl += got; d += got * e->cl; n -= got;
    }
    return 0;
}
int ntfsw_escribe(struct ntfsw *e, struct ntfsw_arch *a, const void *dd, uint32_t n)
{
    const uint8_t *d = dd;
    if (!a->ok) return NTFS_E_ARG;
    while (n) {
        if (a->ncola || n < e->cl) {
            uint32_t k = e->cl - a->ncola < n ? e->cl - a->ncola : n;
            cpy(a->cola + a->ncola, d, k); a->ncola += k; d += k; n -= k; a->tam += k;
            if (a->ncola == e->cl) { int r = datos(e, a, a->cola, 1); if (r) return r; a->ncola = 0; }
            continue;
        }
        uint32_t nc = n / e->cl; if (nc > 256u) nc = 256u;
        int r = datos(e, a, d, nc); if (r) return r;
        d += nc * e->cl; n -= nc * e->cl; a->tam += (uint64_t)nc * e->cl;
    }
    return 0;
}
void ntfsw_descarta(struct ntfsw *e, struct ntfsw_arch *a)
{
    for (uint32_t i = 0; i < a->nruns; i++) (void)suelta(e, (uint64_t)a->runs[i].lcn, a->runs[i].len);
    if (a->k) (void)mft_suelta(e, a->k);
    if (a->runs) e->v->io.free(a->runs);
    if (a->cola) e->v->io.free(a->cola);
    set0(a, sizeof *a);
}
int ntfsw_termina(struct ntfsw *e, struct ntfsw_arch *a)
{
    if (!a->ok) return NTFS_E_ARG;
    int r = 0, residente = !a->nruns && a->tam <= RESIDENTE_MAX;
    uint64_t t = ahora100(e, 0), mt = a->mtime ? ahora100(e, a->mtime) : t;
    uint8_t fn[0x42 + 512]; uint32_t fnl = fn_valor(fn, a->padre, t, mt, 0, a->tam, 0x20u, a->nom, a->nl);
    uint64_t dk = a->padre & 0xFFFFFFFFFFFFull;
    r = rec_lee(e, dk, e->rd);
    uint8_t *b = e->rn;
    if (!r) r = rec_monta(e, b, a->k, a->seq, 0, e->rd, fn, fnl, t, mt);
    if (!r && residente) {                                             /* dentro del registro, si cabe (con un nombre largo, no siempre) */
        uint8_t *at = at_anade(e, b, T_DATA, 0, 0, 0x18u + (uint32_t)a->tam, 1);
        if (at) { w32(at + 16, (uint32_t)a->tam); w16(at + 20, 0x18); cpy(at_val(at), a->cola, (uint32_t)a->tam); }
        else residente = 0;
    }
    if (!r && !residente) {
        if (a->ncola) { set0(a->cola + a->ncola, e->cl - a->ncola); r = datos(e, a, a->cola, 1); if (!r) a->ncola = 0; }
        uint8_t *at = r ? 0 : at_anade(e, b, T_DATA, 0, 0, 0x48, 0);
        if (!r && !at) r = NTFSW_E_TROZOS;
        if (!r) { w16(at + 32, 0x40); r = nr_pon(e, b, &at, a->runs, a->nruns, a->ncl * e->cl, a->tam, a->tam); }
    }
    if (!r) {                                                          /* lo asignado, tambien en $FILE_NAME (registro e indice) */
        w64(fn + 40, residente ? al8((uint32_t)a->tam) : a->ncl * e->cl);
        cpy(at_val(at_busca(b, e->rs, T_FN, 0, 0)), fn, fnl);
    }
    if (!r) r = rec_esc(e, a->k, b);
    if (!r) {
        uint8_t ent[1024]; uint32_t el = entrada(ent, a->k | (uint64_t)a->seq << 48, fn, fnl);
        r = idx_mete(e, dk, a->nom, a->nl, ent, el);
        if (r) { rec_vacio(e, b, a->k, (uint16_t)(a->seq + 1u)); (void)rec_esc(e, a->k, b); }
    }
    if (r) { ntfsw_descarta(e, a); return r; }
    e->v->io.free(a->runs); e->v->io.free(a->cola);
    set0(a, sizeof *a);
    return 0;
}
/* 1 si la ruta existe (2 si es una carpeta), 0 si no; bajando por los indices, sin recorrer carpetas enteras */
int ntfsw_existe(struct ntfsw *e, const char *ruta)
{
    uint64_t k, ref; uint32_t at;
    int r = resuelve(e, ruta, &k, &ref, &at);
    if (r == NTFS_E_NOENT || r == NTFS_E_NOTDIR) return 0;
    return r ? r : (at & 0x10000000u) ? 2 : 1;
}
/* el registro de una ruta (para leerla con ntfs_read_mref sin recorrer carpetas enteras) */
int ntfsw_registro(struct ntfsw *e, const char *ruta, uint64_t *mref)
{
    uint64_t ref; uint32_t at;
    return resuelve(e, ruta, mref, &ref, &at);
}
/* la fecha de modificacion: en el registro ($STANDARD_INFORMATION y $FILE_NAME) y en su entrada de la carpeta */
int ntfsw_fecha(struct ntfsw *e, const char *ruta, int64_t mtime)
{
    uint64_t dk, dref; uint16_t nom[256]; uint32_t nl;
    int r = padre_de(e, ruta, &dk, &dref, nom, &nl); if (r) return r;
    uint64_t mt = ahora100(e, mtime);
    struct paso cam[PROF_MAX + 1]; int prof, hallado;
    r = busca(e, nom, nl, cam, &prof, &hallado); if (r) return r;     /* padre_de deja la carpeta en e->rd */
    if (!hallado) return NTFS_E_NOENT;
    struct paso *c = &cam[prof - 1];
    uint8_t *q = hallada(e, c); uint64_t k = r64(q) & 0xFFFFFFFFFFFFull;
    w64(q + 0x10 + 16, mt);                                            /* la entrada de la carpeta */
    if (c->raiz) r = rec_esc(e, dk, e->rd);
    else { struct ntfs_run *ir = e->ir; uint32_t nir; r = ia_tramos(e, e->rd, ir, 256, &nir); if (!r) r = blk_esc(e, ir, nir, c->vcn, e->blk); }
    if (r) return r;
    r = rec_lee(e, k, e->rn); if (r) return r;                         /* y el registro */
    uint8_t *si = at_busca(e->rn, e->rs, T_SI, 0, 0), *fn = at_busca(e->rn, e->rs, T_FN, 0, 0);
    if (!si || si[8] || !fn || fn[8]) return NTFS_E_CORRUPT;
    w64(at_val(si) + 8, mt); w64(at_val(fn) + 16, mt);
    return rec_esc(e, k, e->rn);
}
