/* SOMA_418_MINERO: buscar archivos por su firma (ver minero_firmas.h). */
#include "minero_firmas.h"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t k = 0; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } if (cap) d[k] = 0; }

/* ---------------------------------------------------------------- leer bytes sueltos del disco (con una ventana) */
#define VENT (256u * 1024u)
struct lect { const struct mn_io *io; uint8_t *b; uint64_t base, fin; uint32_t n; int mal; };
static int carga(struct lect *r, uint64_t off)
{
    uint64_t s = off / 512u;
    if (s >= r->io->sectores) return -1;
    uint32_t k = VENT / 512u;
    if (r->io->sectores - s < k) k = (uint32_t)(r->io->sectores - s);
    for (uint32_t i = 0; i < k; i += 128u) {
        uint32_t m = k - i < 128u ? k - i : 128u;
        if (r->io->read(r->io->ctx, s + i, m, r->b + (uint64_t)i * 512u)) { if (i == 0) { r->mal = 1; return -1; } k = i; break; }
    }
    r->base = s * 512u; r->n = k * 512u;
    return 0;
}
static int byte(struct lect *r, uint64_t off)
{
    if (off >= r->fin) return -1;
    if (off < r->base || off >= r->base + r->n) { if (carga(r, off)) return -1; }
    return r->b[off - r->base];
}
static int lee(struct lect *r, uint64_t off, uint8_t *o, uint32_t n) { for (uint32_t i = 0; i < n; i++) { int c = byte(r, off + i); if (c < 0) return -1; o[i] = (uint8_t)c; } return 0; }
static int tiene(const char *a, const char *b)
{
    for (; *a; a++) { uint32_t k = 0; while (b[k] && a[k] == b[k]) k++; if (!b[k]) return 1; }
    return 0;
}
static uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t le16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* ---------------------------------------------------------------- cada tipo: el tamano desde s (0 = no es) */
static uint64_t jpg(struct lect *r, uint64_t s, int *bien)
{
    uint64_t p = s + 2, max = s + (100ull << 20);
    int sof = 0, sos = 0;
    while (p < max) {
        int c = byte(r, p); if (c != 0xFF) return 0;
        while ((c = byte(r, p + 1)) == 0xFF) p++;
        if (c < 0) return 0;
        uint8_t m = (uint8_t)c;
        if (m == 0xD9) { *bien = sof && sos; return sof && sos ? p + 2 - s : 0; }
        if ((m >= 0xD0 && m <= 0xD7) || m == 0x01) { p += 2; continue; }
        uint8_t l[2]; if (lee(r, p + 2, l, 2)) return 0;
        uint32_t len = be16(l); if (len < 2) return 0;
        if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) sof = 1;
        p += 2 + len;
        if (m == 0xDA) {                                                 /* datos comprimidos: hasta el siguiente marcador */
            sos = 1;
            for (;;) {
                c = byte(r, p); if (c < 0) return 0;
                if (c == 0xFF) { int d = byte(r, p + 1); if (d < 0) return 0; if (d != 0 && !(d >= 0xD0 && d <= 0xD7) && d != 0xFF) break; p += 2; continue; }
                p++;
                if (p >= max) return 0;
            }
        }
    }
    return 0;
}
static uint64_t png(struct lect *r, uint64_t s, int *bien)
{
    uint64_t p = s + 8, max = s + (256ull << 20);
    int ihdr = 0;
    while (p < max) {
        uint8_t h[8]; if (lee(r, p, h, 8)) return 0;
        uint32_t len = be32(h);
        for (int i = 4; i < 8; i++) if (!((h[i] >= 'A' && h[i] <= 'Z') || (h[i] >= 'a' && h[i] <= 'z'))) return 0;
        if (len > (64u << 20)) return 0;
        if (h[4] == 'I' && h[5] == 'H' && h[6] == 'D' && h[7] == 'R') ihdr = 1;
        /* el CRC de cada trozo: si no cuadra, el archivo no esta seguido */
        uint32_t c = 0xFFFFFFFFu;
        for (uint64_t i = 0; i < 4u + (uint64_t)len; i++) {
            int b = byte(r, p + 4 + i); if (b < 0) return 0;
            c ^= (uint32_t)b; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1u)));
        }
        uint8_t cr[4]; if (lee(r, p + 8 + len, cr, 4)) return 0;
        if ((c ^ 0xFFFFFFFFu) != be32(cr)) { *bien = 0; return ihdr ? p - s : 0; }
        p += 12 + (uint64_t)len;
        if (h[4] == 'I' && h[5] == 'E' && h[6] == 'N' && h[7] == 'D') { *bien = ihdr; return ihdr ? p - s : 0; }
    }
    return 0;
}
static uint64_t gif_sub(struct lect *r, uint64_t p)                       /* salta sub-bloques hasta el 0 */
{
    for (int i = 0; i < 1 << 22; i++) { int n = byte(r, p); if (n < 0) return 0; p += 1u + (uint32_t)n; if (!n) return p; }
    return 0;
}
static uint64_t gif(struct lect *r, uint64_t s, int *bien)
{
    uint8_t h[13]; if (lee(r, s, h, 13)) return 0;
    uint64_t p = s + 13, max = s + (64ull << 20);
    if (h[10] & 0x80) p += 3u * (2u << (h[10] & 7u));
    int imagen = 0;
    while (p < max) {
        int c = byte(r, p);
        if (c == 0x3B) { *bien = imagen; return imagen ? p + 1 - s : 0; }
        if (c == 0x21) { p = gif_sub(r, p + 2); if (!p) return 0; continue; }
        if (c == 0x2C) {
            uint8_t d[10]; if (lee(r, p, d, 10)) return 0;
            p += 10;
            if (d[9] & 0x80) p += 3u * (2u << (d[9] & 7u));
            p = gif_sub(r, p + 1); if (!p) return 0;
            imagen = 1; continue;
        }
        return 0;
    }
    return 0;
}
static uint64_t bmp(struct lect *r, uint64_t s, int *bien)
{
    uint8_t h[30]; if (lee(r, s, h, 30)) return 0;
    uint32_t tam = le32(h + 2), off = le32(h + 10), dib = le32(h + 14);
    if (le32(h + 6) != 0) return 0;
    if (dib != 12 && dib != 40 && dib != 52 && dib != 56 && dib != 108 && dib != 124) return 0;
    if (tam < 26 || tam > (256u << 20) || off < 14 + dib || off > tam) return 0;
    if (dib >= 40) { uint32_t planos = le16(h + 26), bits = le16(h + 28); if (planos != 1 || (bits != 1 && bits != 4 && bits != 8 && bits != 16 && bits != 24 && bits != 32)) return 0; }
    *bien = 1;
    return tam;
}
static uint64_t pdf(struct lect *r, uint64_t s, int *bien)
{
    uint64_t p = s + 8, max = s + (256ull << 20), ultimo = 0;
    uint32_t sin = 0;                                                    /* bytes desde el ultimo %%EOF */
    static const char eof[] = "%%EOF";
    while (p < max) {
        int c = byte(r, p);
        if (c < 0) break;
        if (c == '%' && byte(r, p + 1) == '%') {
            int ok = 1; for (int i = 2; i < 5; i++) if (byte(r, p + (uint64_t)i) != eof[i]) ok = 0;
            if (ok) {
                uint64_t e = p + 5;
                int a = byte(r, e);
                if (a == '\r') { e++; a = byte(r, e); }
                if (a == '\n') e++;
                ultimo = e; sin = 0; p = e; continue;
            }
        }
        /* otro archivo que empieza en un sector: aqui se acaba este */
        if (ultimo && (p % 512u) == 0 && c == '%' && byte(r, p + 1) == 'P' && byte(r, p + 2) == 'D' && byte(r, p + 3) == 'F') break;
        if (ultimo && ++sin > (1u << 20)) break;                        /* 1 MiB sin mas %%EOF: era el ultimo */
        p++;
    }
    *bien = ultimo != 0;
    return ultimo ? ultimo - s : 0;
}
static uint64_t zip(struct lect *r, uint64_t s, int *bien, char *ext)
{
    uint64_t p = s, max = s + (1024ull << 20);
    /* el final del directorio central (PK 5 6), que dice donde esta el directorio: tiene que cuadrar */
    for (uint64_t q = p + 30; q < max; q++) {
        int c = byte(r, q); if (c < 0) return 0;
        if (c != 'P' || byte(r, q + 1) != 'K' || byte(r, q + 2) != 5 || byte(r, q + 3) != 6) continue;
        uint8_t e[22]; if (lee(r, q, e, 22)) return 0;
        uint32_t cd_tam = le32(e + 12), cd_off = le32(e + 16), com = le16(e + 20);
        if ((uint64_t)cd_off + cd_tam != q - s) continue;
        /* que es: por lo que hay dentro */
        cpy(ext, "zip", 8);
        uint8_t nm[64]; uint32_t nl = 0;
        uint8_t lh[30];
        if (lee(r, s, lh, 30) == 0) { nl = le16(lh + 26); if (nl > 63) nl = 63; if (lee(r, s + 30, nm, nl)) nl = 0; }
        nm[nl] = 0;
        int office = nl == 19 && nm[0] == '[';                          /* [Content_Types].xml */
        if (nl == 8 && nm[0] == 'm' && nm[1] == 'i' && nm[4] == 't') {   /* mimetype (OpenDocument, epub): sin comprimir */
            uint8_t mt[64]; uint32_t ml = le32(lh + 18) < 63 ? le32(lh + 18) : 63;
            if (lee(r, s + 30 + nl + le16(lh + 28), mt, ml) == 0) {
                mt[ml] = 0;
                if (tiene((const char *)mt, "opendocument.text")) cpy(ext, "odt", 8);
                else if (tiene((const char *)mt, "opendocument.spreadsheet")) cpy(ext, "ods", 8);
                else if (tiene((const char *)mt, "opendocument.presentation")) cpy(ext, "odp", 8);
                else if (tiene((const char *)mt, "epub")) cpy(ext, "epub", 8);
            }
        }
        if (office) {                                                    /* el directorio central dice si es word/, xl/ o ppt/ */
            for (uint64_t x = s + cd_off; x + 46 < q; ) {
                uint8_t c2[46]; if (lee(r, x, c2, 46) || le32(c2) != 0x02014B50u) break;
                uint32_t n = le16(c2 + 28); uint8_t a[4] = { 0, 0, 0, 0 }; lee(r, x + 46, a, n < 4 ? n : 4);
                if (a[0] == 'w' && a[1] == 'o') { cpy(ext, "docx", 8); break; }
                if (a[0] == 'x' && a[1] == 'l' && a[2] == '/') { cpy(ext, "xlsx", 8); break; }
                if (a[0] == 'p' && a[1] == 'p' && a[2] == 't') { cpy(ext, "pptx", 8); break; }
                x += 46u + n + le16(c2 + 30) + le16(c2 + 32);
            }
        }
        *bien = 1;
        return q + 22 + com - s;
    }
    return 0;
}
static int caja_conocida(const uint8_t *t)
{
    static const char *const k[] = { "ftyp", "moov", "mdat", "free", "skip", "wide", "uuid", "meta", "pnot", "pdin", "moof", "mfra", "sidx", "styp", "udta", "PICT" };
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++) if (t[0] == (uint8_t)k[i][0] && t[1] == (uint8_t)k[i][1] && t[2] == (uint8_t)k[i][2] && t[3] == (uint8_t)k[i][3]) return 1;
    return 0;
}
static uint64_t mp4(struct lect *r, uint64_t s, int *bien, char *ext)
{
    uint8_t h[12]; if (lee(r, s, h, 12)) return 0;
    uint32_t t0 = be32(h); if (t0 < 8 || t0 > 4096) return 0;
    cpy(ext, h[8] == 'q' && h[9] == 't' ? "mov" : h[8] == 'M' && h[9] == '4' && h[10] == 'A' ? "m4a" : h[8] == '3' && h[9] == 'g' ? "3gp" : "mp4", 8);
    uint64_t p = s, max = s + (8ull << 30);
    int moov = 0, mdat = 0;
    while (p < max) {
        uint8_t b[16]; if (lee(r, p, b, 8)) break;
        if (!caja_conocida(b + 4)) break;
        uint64_t n = be32(b);
        if (n == 1) { if (lee(r, p, b, 16)) break; n = (uint64_t)be32(b + 8) << 32 | be32(b + 12); }
        if (n < 8) break;                                                /* 0 = hasta el final: no se sabe donde */
        if (b[4] == 'm' && b[5] == 'o' && b[6] == 'o') moov = 1;
        if (b[4] == 'm' && b[5] == 'd' && b[6] == 'a') mdat = 1;
        p += n;
        if (p > r->fin) { *bien = 0; return r->fin - s; }
    }
    if (p == s + t0 && !moov && !mdat) return 0;
    *bien = moov && mdat;
    return p - s;
}

/* ---------------------------------------------------------------- SOMA_424_MINERO: mas tipos
 * RIFF (WAV, AVI con sus extensiones AVIX, WebP), TIFF y los RAW que son TIFF (CR2, NEF, ARW, DNG), OLE2 (DOC, XLS, PPT, MSG),
 * SQLite, 7z, MP3 (con ID3), Ogg (Vorbis, Opus), Matroska (MKV, WebM) y PSD. Cada uno hasta su final exacto. */
static uint64_t le64(const uint8_t *p) { return (uint64_t)le32(p) | (uint64_t)le32(p + 4) << 32; }
static int igual4(const uint8_t *p, const char *s) { return p[0] == (uint8_t)s[0] && p[1] == (uint8_t)s[1] && p[2] == (uint8_t)s[2] && p[3] == (uint8_t)s[3]; }
static uint64_t riff(struct lect *r, uint64_t s, int *bien, char *ext)
{
    uint8_t h[12]; if (lee(r, s, h, 12)) return 0;
    uint64_t n = le32(h + 4);
    if (n < 4 || n & 1u) return 0;
    if (igual4(h + 8, "WAVE")) cpy(ext, "wav", 8); else if (igual4(h + 8, "AVI ")) cpy(ext, "avi", 8); else if (igual4(h + 8, "WEBP")) cpy(ext, "webp", 8); else return 0;
    uint64_t fin = s + 8 + n, p = s + 12;
    if (fin > r->fin) { *bien = 0; return r->fin - s; }
    int ok = 1, trozos = 0;
    while (p + 8 <= fin) {                                              /* los trozos de dentro tienen que llegar justo al final */
        uint8_t c[8]; if (lee(r, p, c, 8)) { ok = 0; break; }
        for (int k = 0; k < 4; k++) if (c[k] < 32 || c[k] > 126) ok = 0;
        uint64_t m = le32(c + 4);
        p += 8 + m + (m & 1u); trozos++;
        if (!ok || p > fin) { ok = 0; break; }
    }
    if (p != fin || !trozos) ok = 0;
    if (ext[0] == 'a') for (int v = 0; v < 64; v++) {                    /* AVI de mas de 1 GiB: le siguen RIFF AVIX */
        uint8_t x[12]; if (lee(r, fin, x, 12) || !igual4(x, "RIFF") || !igual4(x + 8, "AVIX")) break;
        uint64_t m = le32(x + 4); if (m < 4 || fin + 8 + m > r->fin) break;
        fin += 8 + m;
    }
    *bien = ok;
    return fin - s;
}
/* TIFF: el final es lo mas lejos que llega cualquiera de sus partes (tiras, teselas, miniatura, valores largos, IFD de dentro) */
struct tif { struct lect *r; uint64_t s, max; int be, ok, imagen, raw; uint32_t ifds; };
static uint32_t tu16(const struct tif *t, const uint8_t *p) { return t->be ? be16(p) : le16(p); }
static uint32_t tu32(const struct tif *t, const uint8_t *p) { return t->be ? be32(p) : le32(p); }
static void tif_hasta(struct tif *t, uint64_t a) { if (a > t->max) t->max = a; }
static void tif_ifd(struct tif *t, uint32_t off, int hondo)
{
    static const uint8_t ancho[13] = { 0, 1, 1, 2, 4, 8, 1, 1, 2, 4, 8, 4, 8 };
    while (off && t->ok && hondo < 4) {
        if (++t->ifds > 64u || off & 1u) { t->ok = 0; return; }
        uint8_t c[2]; if (lee(t->r, t->s + off, c, 2)) { t->ok = 0; return; }
        uint32_t n = tu16(t, c);
        if (!n || n > 1000u) { t->ok = 0; return; }
        tif_hasta(t, (uint64_t)off + 2 + n * 12u + 4);
        uint32_t ofs[2][64], lens[2][64]; uint32_t nofs[2] = { 0, 0 }, nlen[2] = { 0, 0 };   /* 0 tiras, 1 teselas */
        uint32_t jpg_off = 0, jpg_len = 0, sub[8], nsub = 0;
        for (uint32_t i = 0; i < n && t->ok; i++) {
            uint8_t e[12]; if (lee(t->r, t->s + off + 2 + i * 12u, e, 12)) { t->ok = 0; return; }
            uint32_t tag = tu16(t, e), tipo = tu16(t, e + 2), cnt = tu32(t, e + 4), val = tu32(t, e + 8);
            if (tipo == 0 || tipo > 12) continue;
            uint64_t bytes = (uint64_t)cnt * ancho[tipo];
            if (bytes > 4) { if (bytes > (256ull << 20)) { t->ok = 0; return; } tif_hasta(t, (uint64_t)val + bytes); }
            if (tag == 50706) t->raw = 4;                                /* DNGVersion */
            if (tag == 271 && bytes > 4 && bytes < 64) {                 /* el fabricante */
                uint8_t m[64]; if (!lee(t->r, t->s + val, m, (uint32_t)bytes)) { m[bytes - 1] = 0; if (tiene((const char *)m, "NIKON") && !t->raw) t->raw = 2; if (tiene((const char *)m, "SONY") && !t->raw) t->raw = 3; }
            }
            int k = tag == 273 ? 0 : tag == 324 ? 1 : tag == 279 ? 2 : tag == 325 ? 3 : -1;
            if (k >= 0) {
                uint32_t *dst = k < 2 ? ofs[k] : lens[k - 2], *cuenta = k < 2 ? &nofs[k] : &nlen[k - 2];
                uint32_t an = ancho[tipo] == 2 ? 2u : 4u, m = cnt < 64u ? cnt : 64u;
                if (cnt > 64u) { t->ok = 0; return; }                    /* muchas tiras: se miran solo hasta 64 */
                for (uint32_t j = 0; j < m; j++) {
                    uint8_t x[4];
                    if (bytes <= 4) { x[0] = e[8 + j * an]; x[1] = e[9 + j * an]; if (an == 4) { x[2] = e[10 + j * an]; x[3] = e[11 + j * an]; } }
                    else if (lee(t->r, t->s + val + j * an, x, an)) { t->ok = 0; return; }
                    dst[j] = an == 2 ? tu16(t, x) : tu32(t, x);
                }
                *cuenta = m;
            }
            if (tag == 513) jpg_off = val;
            if (tag == 514) jpg_len = val;
            if ((tag == 330 || tag == 34665 || tag == 34853) && nsub < 8u) {
                if (tag == 330 && cnt > 1 && bytes > 4) { for (uint32_t j = 0; j < cnt && nsub < 8u; j++) { uint8_t x[4]; if (!lee(t->r, t->s + val + j * 4u, x, 4)) sub[nsub++] = tu32(t, x); } }
                else sub[nsub++] = val;
            }
        }
        for (int k = 0; k < 2; k++) {
            if (nofs[k] != nlen[k]) { if (nofs[k]) t->ok = 0; continue; }
            for (uint32_t j = 0; j < nofs[k]; j++) { tif_hasta(t, (uint64_t)ofs[k][j] + lens[k][j]); t->imagen = 1; }
        }
        if (jpg_off && jpg_len) { tif_hasta(t, (uint64_t)jpg_off + jpg_len); t->imagen = 1; }
        for (uint32_t j = 0; j < nsub; j++) tif_ifd(t, sub[j], hondo + 1);
        uint8_t x[4]; if (lee(t->r, t->s + off + 2 + n * 12u, x, 4)) { t->ok = 0; return; }
        off = tu32(t, x);
        if (hondo) break;                                                /* de los de dentro, solo el primero de su cadena */
    }
}
static uint64_t tiff(struct lect *r, uint64_t s, int *bien, char *ext)
{
    uint8_t h[16]; if (lee(r, s, h, 16)) return 0;
    struct tif t = { r, s, 8, h[0] == 'M', 1, 0, 0, 0 };
    if (h[8] == 'C' && h[9] == 'R' && h[10] == 2) t.raw = 1;             /* Canon CR2 */
    tif_ifd(&t, tu32(&t, h + 4), 0);
    if (!t.ok || !t.imagen) return 0;
    static const char *const ex[] = { "tif", "cr2", "nef", "arw", "dng" };
    cpy(ext, ex[t.raw], 8);
    if (s + t.max > r->fin) { *bien = 0; return r->fin - s; }
    *bien = 1;
    return t.max;
}
/* OLE2 (documentos viejos de Office, correos de Outlook): el ultimo sector que la FAT da por usado */
static uint64_t ole(struct lect *r, uint64_t s, int *bien, char *ext)
{
    uint8_t h[512]; if (lee(r, s, h, 512)) return 0;
    uint32_t shift = le16(h + 0x1E), nfat = le32(h + 0x2C), dir = le32(h + 0x30), dif = le32(h + 0x44), ndif = le32(h + 0x48);
    if ((shift != 9 && shift != 12) || le16(h + 0x1C) != 0xFFFEu || !nfat || nfat > 65536u) return 0;
    uint32_t ss = 1u << shift, por = ss / 4u;
    uint64_t usado = 0; int ok = 1;
    uint8_t *x = r->io->alloc(ss); if (!x) return 0;
    for (uint32_t i = 0; i < nfat && ok; i++) {                         /* los sectores de la FAT: 109 en la cabecera, el resto en la DIFAT */
        uint32_t fs;
        if (i < 109u) fs = le32(h + 0x4C + i * 4u);
        else {
            uint32_t k = (i - 109u) / (por - 1u), j = (i - 109u) % (por - 1u), d = dif;
            if (k >= ndif) { ok = 0; break; }
            for (uint32_t z = 0; z < k && ok; z++) { if (lee(r, s + (uint64_t)(d + 1u) * ss + (por - 1u) * 4u, x, 4)) ok = 0; else d = le32(x); }
            if (!ok || lee(r, s + (uint64_t)(d + 1u) * ss + j * 4u, x, 4)) { ok = 0; break; }
            fs = le32(x);
        }
        if (fs >= 0xFFFFFFFAu || lee(r, s + (uint64_t)(fs + 1u) * ss, x, ss)) { ok = 0; break; }
        for (uint32_t j = 0; j < por; j++) if (le32(x + j * 4u) != 0xFFFFFFFFu) { uint64_t sec = (uint64_t)i * por + j; if (sec + 1u > usado) usado = sec + 1u; }
    }
    cpy(ext, "ole", 8);
    for (uint32_t vuelta = 0; ok && vuelta < 16u && dir < 0xFFFFFFFAu && ext[0] == 'o' && !lee(r, s + (uint64_t)(dir + 1u) * ss, x, ss); vuelta++) {   /* por las entradas del directorio, que es */
        for (uint32_t e = 0; e < ss / 128u; e++) {
            char nom[32]; uint32_t nl = le16(x + e * 128u + 64);
            if (nl < 2 || nl > 64) continue;
            for (uint32_t k = 0; k < nl / 2u && k < 31u; k++) nom[k] = (char)x[e * 128u + k * 2u];
            nom[nl / 2u - 1u < 31u ? nl / 2u - 1u : 31u] = 0;
            if (tiene(nom, "WordDocument")) { cpy(ext, "doc", 8); break; }
            if (tiene(nom, "Workbook") || (nom[0] == 'B' && nom[1] == 'o' && nom[2] == 'o' && nom[3] == 'k' && !nom[4])) { cpy(ext, "xls", 8); break; }
            if (tiene(nom, "PowerPoint Document")) { cpy(ext, "ppt", 8); break; }
            if (tiene(nom, "__substg1.0_")) { cpy(ext, "msg", 8); break; }
        }
        uint32_t k = dir / por; uint8_t y[4];                             /* el siguiente sector del directorio, por la FAT */
        if (k >= 109u || lee(r, s + (uint64_t)(le32(h + 0x4C + k * 4u) + 1u) * ss + (dir % por) * 4u, y, 4)) break;
        dir = le32(y);
    }
    r->io->free(x);
    if (!ok || !usado) return 0;
    uint64_t n = (usado + 1u) * ss;
    if (s + n > r->fin) { *bien = 0; return r->fin - s; }
    *bien = 1;
    return n;
}
static uint64_t sqlite(struct lect *r, uint64_t s, int *bien)
{
    uint8_t h[100]; if (lee(r, s, h, 100)) return 0;
    uint32_t ps = be16(h + 16); if (ps == 1) ps = 65536;
    if (ps < 512 || (ps & (ps - 1u))) return 0;
    uint32_t np = be32(h + 28);
    if (!np || be32(h + 92) != be32(h + 24)) return 0;                  /* sin cuenta de paginas fiable no se sabe el final */
    uint64_t n = (uint64_t)ps * np;
    if (s + n > r->fin) { *bien = 0; return r->fin - s; }
    *bien = 1;
    return n;
}
static uint32_t crc32_ieee(uint32_t c, const uint8_t *p, uint32_t n) { c = ~c; while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c & 1u ? (c >> 1) ^ 0xEDB88320u : c >> 1; } return ~c; }
static uint64_t siete(struct lect *r, uint64_t s, int *bien)
{
    uint8_t h[32]; if (lee(r, s, h, 32)) return 0;
    if (crc32_ieee(0, h + 12, 20) != le32(h + 8)) return 0;
    uint64_t off = le64(h + 12), n = le64(h + 20);
    if (!n || n > (64u << 20) || off > (64ull << 30)) return 0;
    uint64_t fin = 32 + off + n;
    if (s + fin > r->fin) { *bien = 0; return r->fin - s; }
    uint32_t c = 0; uint8_t b[512];
    for (uint64_t p = 0; p < n; p += 512) { uint32_t k = n - p < 512 ? (uint32_t)(n - p) : 512u; if (lee(r, s + 32 + off + p, b, k)) return 0; c = crc32_ieee(c, b, k); }
    *bien = c == le32(h + 28);
    return fin;
}
/* MP3: la etiqueta ID3v2 y despues tramas MPEG seguidas (y la etiqueta ID3v1 del final, si la hay) */
static uint32_t mp3_trama(const uint8_t *b)
{
    static const uint16_t kb1[16] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 };
    static const uint16_t kb2[16] = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 };
    static const uint32_t hz[3] = { 44100, 48000, 32000 };
    if (b[0] != 0xFF || (b[1] & 0xE0u) != 0xE0u) return 0;
    uint32_t ver = (b[1] >> 3) & 3u, capa = (b[1] >> 1) & 3u, br = b[2] >> 4, sr = (b[2] >> 2) & 3u, pad = (b[2] >> 1) & 1u;
    if (ver == 1 || capa != 1 || !br || br == 15 || sr == 3) return 0;   /* solo capa III */
    uint32_t f = hz[sr] >> (ver == 3 ? 0 : ver == 2 ? 1 : 2);
    return ver == 3 ? 144000u * kb1[br] / f + pad : 72000u * kb2[br] / f + pad;
}
static uint64_t mp3(struct lect *r, uint64_t s, int *bien)
{
    uint8_t h[10]; if (lee(r, s, h, 10)) return 0;
    if (h[3] < 2 || h[3] > 4 || (h[6] | h[7] | h[8] | h[9]) & 0x80u) return 0;
    uint64_t p = s + 10 + ((uint64_t)h[6] << 21 | (uint64_t)h[7] << 14 | (uint64_t)h[8] << 7 | h[9]) + (h[5] & 0x10u ? 10u : 0u);
    uint32_t tramas = 0;
    for (;;) {
        uint8_t b[4]; if (lee(r, p, b, 4)) break;
        uint32_t n = mp3_trama(b);
        if (!n) {
            if (!tramas) { uint64_t q = p; for (uint32_t k = 0; k < 4096u && !n; k++) { q = p + k; if (lee(r, q, b, 4)) break; n = mp3_trama(b); } if (!n) break; p = q; }   /* relleno tras la etiqueta */
            else break;
        }
        p += n; tramas++;
        if (p > r->fin) { *bien = 0; return r->fin - s; }
    }
    if (tramas < 8u) return 0;
    uint8_t t[3]; if (!lee(r, p, t, 3) && t[0] == 'T' && t[1] == 'A' && t[2] == 'G' && p + 128 <= r->fin) p += 128;
    *bien = 1;
    return p - s;
}
static uint32_t crc_ogg(uint32_t c, const uint8_t *p, uint32_t n) { while (n--) { c ^= (uint32_t)*p++ << 24; for (int k = 0; k < 8; k++) c = c & 0x80000000u ? (c << 1) ^ 0x04C11DB7u : c << 1; } return c; }
static uint64_t ogg(struct lect *r, uint64_t s, int *bien, char *ext)
{
    uint64_t p = s; uint32_t paginas = 0; int fin_visto = 0;
    uint8_t *b = r->io->alloc(65536u + 512u); if (!b) return 0;
    cpy(ext, "ogg", 8);
    for (;;) {
        if (lee(r, p, b, 27) || !igual4(b, "OggS") || b[4] != 0) break;
        uint32_t ns = b[26];
        if (lee(r, p + 27, b + 27, ns)) break;
        uint32_t datos = 0; for (uint32_t k = 0; k < ns; k++) datos += b[27 + k];
        uint32_t tam = 27 + ns + datos;
        if (lee(r, p + 27 + ns, b + 27 + ns, datos)) break;
        uint32_t c = le32(b + 22); b[22] = b[23] = b[24] = b[25] = 0;
        if (crc_ogg(0, b, tam) != c) break;
        if (!paginas && !(b[5] & 2u)) break;                             /* la primera tiene que ser de principio */
        if (!paginas && datos >= 8 && b[27 + ns] == 'O' && b[28 + ns] == 'p' && b[29 + ns] == 'u' && b[30 + ns] == 's') cpy(ext, "opus", 8);
        paginas++; p += tam;
        if (b[5] & 4u) { fin_visto = 1; uint8_t x[4]; if (lee(r, p, x, 4) || !igual4(x, "OggS")) break; }
    }
    r->io->free(b);
    if (!paginas) return 0;
    *bien = fin_visto;
    return p - s;
}
/* Matroska y WebM: la cabecera EBML y el segmento (si su tamano es "desconocido", sus elementos de primer nivel) */
static int vint(struct lect *r, uint64_t p, uint64_t *v, uint32_t *n, int id)
{
    uint8_t b[8]; if (lee(r, p, b, 1) || !b[0]) return -1;
    uint32_t k = 1; while (!(b[0] & (0x80u >> (k - 1)))) k++;
    if (k > 8 || lee(r, p, b, k)) return -1;
    uint64_t x = id ? b[0] : (b[0] & (0xFFu >> k)); int todo1 = (x == (0xFFu >> k)) && !id;
    for (uint32_t i = 1; i < k; i++) { x = x << 8 | b[i]; if (b[i] != 0xFF) todo1 = 0; }
    *v = todo1 ? ~0ull : x; *n = k;
    return 0;
}
static uint64_t mkv(struct lect *r, uint64_t s, int *bien, char *ext)
{
    uint64_t id, tam; uint32_t a, b;
    if (vint(r, s, &id, &a, 1) || id != 0x1A45DFA3u || vint(r, s + a, &tam, &b, 0) || tam > 4096u) return 0;
    uint8_t h[4096]; if (lee(r, s + a + b, h, (uint32_t)tam)) return 0;
    cpy(ext, "mkv", 8);
    for (uint32_t k = 0; k + 6 <= tam; k++) if (h[k] == 'w' && h[k + 1] == 'e' && h[k + 2] == 'b' && h[k + 3] == 'm') { cpy(ext, "webm", 8); break; }
    uint64_t p = s + a + b + tam;
    if (vint(r, p, &id, &a, 1) || id != 0x18538067u || vint(r, p + a, &tam, &b, 0)) return 0;
    p += a + b;
    if (tam != ~0ull) { p += tam; if (p > r->fin) { *bien = 0; return r->fin - s; } *bien = 1; return p - s; }
    static const uint32_t nivel1[] = { 0x114D9B74u, 0x1549A966u, 0x1654AE6Bu, 0x1F43B675u, 0x1C53BB6Bu, 0x1941A469u, 0x1043A770u, 0x1254C367u, 0xEC };
    for (;;) {                                                          /* tamano desconocido: se siguen sus elementos */
        if (vint(r, p, &id, &a, 1) || vint(r, p + a, &tam, &b, 0)) break;
        int conocido = 0; for (unsigned k = 0; k < sizeof nivel1 / sizeof nivel1[0]; k++) if (id == nivel1[k]) conocido = 1;
        if (!conocido || tam == ~0ull) break;
        p += a + b + tam;
        if (p > r->fin) { *bien = 0; return r->fin - s; }
    }
    *bien = 0;                                                          /* sin tamano no hay forma de saber si esta entero */
    return p - s;
}
static uint64_t psd(struct lect *r, uint64_t s, int *bien)
{
    uint8_t h[26]; if (lee(r, s, h, 26)) return 0;
    uint32_t ver = be16(h + 4), ch = be16(h + 12), alto = be32(h + 14), ancho = be32(h + 18), prof = be16(h + 22);
    if ((ver != 1 && ver != 2) || !ch || ch > 56 || !alto || !ancho || (prof != 1 && prof != 8 && prof != 16 && prof != 32)) return 0;
    uint64_t p = s + 26;
    for (int k = 0; k < 3; k++) {                                       /* colores, recursos y capas */
        uint8_t x[8]; uint32_t an = k == 2 && ver == 2 ? 8u : 4u;
        if (lee(r, p, x, an)) return 0;
        uint64_t n = an == 8 ? (uint64_t)be32(x) << 32 | be32(x + 4) : be32(x);
        p += an + n;
        if (p > r->fin) { *bien = 0; return r->fin - s; }
    }
    uint8_t c[2]; if (lee(r, p, c, 2)) return 0;
    uint32_t comp = be16(c); p += 2;
    uint64_t filas = (uint64_t)ch * alto;
    if (comp == 0) p += filas * ((uint64_t)ancho * prof + 7u) / 8u;
    else if (comp == 1) {                                               /* RLE: la tabla dice cuanto ocupa cada fila */
        uint32_t an = ver == 2 ? 4u : 2u; uint64_t total = 0;
        if (filas > (16u << 20)) return 0;
        for (uint64_t i = 0; i < filas; i++) { uint8_t x[4]; if (lee(r, p + i * an, x, an)) { *bien = 0; return r->fin - s; } total += an == 4 ? be32(x) : be16(x); }
        p += filas * an + total;
    } else return 0;
    if (p > r->fin) { *bien = 0; return r->fin - s; }
    *bien = 1;
    return p - s;
}
static uint32_t tipo_de_424(const uint8_t *b, uint32_t tipos)
{
    if ((tipos & MF_RIFF) && igual4(b, "RIFF") && (igual4(b + 8, "WAVE") || igual4(b + 8, "AVI ") || igual4(b + 8, "WEBP"))) return MF_RIFF;
    if ((tipos & MF_TIFF) && ((b[0] == 'I' && b[1] == 'I' && b[2] == 42 && b[3] == 0) || (b[0] == 'M' && b[1] == 'M' && b[2] == 0 && b[3] == 42))) return MF_TIFF;
    if ((tipos & MF_OLE) && b[0] == 0xD0 && b[1] == 0xCF && b[2] == 0x11 && b[3] == 0xE0 && b[4] == 0xA1 && b[5] == 0xB1 && b[6] == 0x1A && b[7] == 0xE1) return MF_OLE;
    if ((tipos & MF_SQLITE) && igual4(b, "SQLi") && igual4(b + 4, "te f") && igual4(b + 8, "orma") && b[12] == 't' && b[13] == ' ' && b[14] == '3' && b[15] == 0) return MF_SQLITE;
    if ((tipos & MF_7Z) && b[0] == '7' && b[1] == 'z' && b[2] == 0xBC && b[3] == 0xAF && b[4] == 0x27 && b[5] == 0x1C) return MF_7Z;
    if ((tipos & MF_MP3) && b[0] == 'I' && b[1] == 'D' && b[2] == '3' && b[3] >= 2 && b[3] <= 4 && b[4] != 0xFF) return MF_MP3;
    if ((tipos & MF_OGG) && igual4(b, "OggS") && b[4] == 0 && (b[5] & 2u)) return MF_OGG;
    if ((tipos & MF_MKV) && b[0] == 0x1A && b[1] == 0x45 && b[2] == 0xDF && b[3] == 0xA3) return MF_MKV;
    if ((tipos & MF_PSD) && igual4(b, "8BPS") && b[4] == 0 && (b[5] == 1 || b[5] == 2)) return MF_PSD;
    return 0;
}
static uint64_t mide_424(struct lect *r, uint64_t s, uint32_t t, char *ext, int *bien)
{
    switch (t) {
    case MF_RIFF: return riff(r, s, bien, ext);
    case MF_TIFF: return tiff(r, s, bien, ext);
    case MF_OLE: return ole(r, s, bien, ext);
    case MF_SQLITE: cpy(ext, "sqlite", 8); return sqlite(r, s, bien);
    case MF_7Z: cpy(ext, "7z", 8); return siete(r, s, bien);
    case MF_MP3: cpy(ext, "mp3", 8); return mp3(r, s, bien);
    case MF_OGG: return ogg(r, s, bien, ext);
    case MF_MKV: return mkv(r, s, bien, ext);
    case MF_PSD: cpy(ext, "psd", 8); return psd(r, s, bien);
    }
    return 0;
}
static uint32_t grupos_424(const char *w)                                   /* los nombres nuevos y lo que se suma a los grupos */
{
    static const struct { const char *n; uint32_t t; } m[] = {
        { "wav", MF_RIFF }, { "avi", MF_RIFF }, { "webp", MF_RIFF }, { "tif", MF_TIFF }, { "tiff", MF_TIFF }, { "raw", MF_TIFF }, { "cr2", MF_TIFF },
        { "nef", MF_TIFF }, { "arw", MF_TIFF }, { "dng", MF_TIFF }, { "doc", MF_OLE }, { "xls", MF_OLE }, { "ppt", MF_OLE }, { "msg", MF_OLE },
        { "sqlite", MF_SQLITE }, { "7z", MF_7Z }, { "mp3", MF_MP3 }, { "ogg", MF_OGG }, { "opus", MF_OGG }, { "mkv", MF_MKV }, { "webm", MF_MKV },
        { "psd", MF_PSD }, { "fotos", MF_RIFF | MF_TIFF | MF_PSD }, { "documentos", MF_OLE | MF_SQLITE | MF_7Z }, { "videos", MF_RIFF | MF_MKV },
        { "musica", MF_RIFF | MF_MP3 | MF_OGG }, { "audio", MF_RIFF | MF_MP3 | MF_OGG } };
    for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++) { const char *a = m[i].n, *b = w; while (*a && *a == *b) { a++; b++; } if (!*a && !*b) return m[i].t; }
    return 0;
}

static uint32_t tipo_de(const uint8_t *b, uint32_t tipos)
{
    if ((tipos & MF_JPG) && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF && b[3] >= 0xC0) return MF_JPG;
    if ((tipos & MF_PNG) && b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G' && b[4] == 13 && b[5] == 10 && b[6] == 26 && b[7] == 10) return MF_PNG;
    if ((tipos & MF_GIF) && b[0] == 'G' && b[1] == 'I' && b[2] == 'F' && b[3] == '8' && (b[4] == '7' || b[4] == '9') && b[5] == 'a') return MF_GIF;
    if ((tipos & MF_BMP) && b[0] == 'B' && b[1] == 'M' && b[6] == 0 && b[7] == 0 && b[8] == 0 && b[9] == 0) return MF_BMP;
    if ((tipos & MF_PDF) && b[0] == '%' && b[1] == 'P' && b[2] == 'D' && b[3] == 'F' && b[4] == '-' && (b[5] == '1' || b[5] == '2') && b[6] == '.') return MF_PDF;
    if ((tipos & MF_ZIP) && b[0] == 'P' && b[1] == 'K' && b[2] == 3 && b[3] == 4) return MF_ZIP;
    if ((tipos & MF_MP4) && b[4] == 'f' && b[5] == 't' && b[6] == 'y' && b[7] == 'p') return MF_MP4;
    if (tipos & ~0x7Fu) return tipo_de_424(b, tipos);                  /* SOMA_424_MINERO */
    return 0;
}
static uint64_t mide(struct lect *r, uint64_t s, uint32_t t, char *ext, int *bien)
{
    *bien = 0;
    switch (t) {
    case MF_JPG: cpy(ext, "jpg", 8); return jpg(r, s, bien);
    case MF_PNG: cpy(ext, "png", 8); return png(r, s, bien);
    case MF_GIF: cpy(ext, "gif", 8); return gif(r, s, bien);
    case MF_BMP: cpy(ext, "bmp", 8); return bmp(r, s, bien);
    case MF_PDF: cpy(ext, "pdf", 8); return pdf(r, s, bien);
    case MF_ZIP: return zip(r, s, bien, ext);
    case MF_MP4: return mp4(r, s, bien, ext);
    default: return mide_424(r, s, t, ext, bien);                       /* SOMA_424_MINERO */
    }
    return 0;
}
uint32_t mf_tipos(const char *s)
{
    if (!s || !s[0]) return MF_TODOS;
    uint32_t t = 0;
    while (*s) {
        while (*s == ',' || *s == ' ') s++;
        if (!*s) break;
        char w[12]; uint32_t k = 0;
        while (*s && *s != ',' && *s != ' ') { if (k + 1 < sizeof w) w[k++] = (char)(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s); s++; }
        w[k] = 0;
        static const struct { const char *n; uint32_t t; } m[] = {
            { "jpg", MF_JPG }, { "jpeg", MF_JPG }, { "fotos", MF_JPG | MF_PNG | MF_GIF | MF_BMP }, { "png", MF_PNG }, { "gif", MF_GIF },
            { "bmp", MF_BMP }, { "pdf", MF_PDF }, { "zip", MF_ZIP }, { "docx", MF_ZIP }, { "xlsx", MF_ZIP }, { "pptx", MF_ZIP },
            { "odt", MF_ZIP }, { "ods", MF_ZIP }, { "office", MF_ZIP }, { "documentos", MF_PDF | MF_ZIP }, { "mp4", MF_MP4 },
            { "mov", MF_MP4 }, { "videos", MF_MP4 }, { "todo", MF_TODOS } };
        uint32_t x = 0;
        for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++) { const char *a = m[i].n, *b = w; while (*a && *a == *b) { a++; b++; } if (!*a && !*b) x = m[i].t; }
        x |= grupos_424(w);                                              /* SOMA_424_MINERO */
        if (!x) return 0;
        t |= x;
    }
    return t;
}
uint64_t mf_mide(const struct mn_io *io, uint64_t off, uint32_t tipos, char *ext, int *bien)
{
    struct lect r = { io, 0, 0, io->sectores * 512u, 0, 0 };
    r.b = io->alloc(VENT); if (!r.b) return 0;
    uint8_t h[16]; uint64_t n = 0;
    *bien = 0; ext[0] = 0;
    if (lee(&r, off, h, 16) == 0) { uint32_t t = tipo_de(h, tipos); if (t) n = mide(&r, off, t, ext, bien); }
    io->free(r.b);
    return n;
}

int mf_busca(const struct mn_io *io, struct mr_lista *l, uint32_t tipos)
{
    if (!io || !io->read || !l || !l->alloc || !l->free || !tipos) return MN_E_ARG;
    uint8_t *trozo = l->alloc(1024u * 1024u);
    struct lect r = { io, 0, 0, io->sectores * 512u, 0, 0 };
    r.b = l->alloc(VENT);
    if (!trozo || !r.b) { if (trozo) l->free(trozo); if (r.b) l->free(r.b); return MN_E_NOMEM; }
    l->tipo = 0; l->total = io->sectores; l->vistos = 0;
    int res = 0;
    char ruta[64], ext[8];
    uint64_t sec = 0;
    while (sec < io->sectores) {
        if (l->cancelar && *l->cancelar) { res = MN_E_CANCELA; break; }
        uint32_t n = io->sectores - sec < 2048u ? (uint32_t)(io->sectores - sec) : 2048u;
        int ok = 1;
        for (uint32_t i = 0; i < n && ok; i += 128u) { uint32_t m = n - i < 128u ? n - i : 128u; if (io->read(io->ctx, sec + i, m, trozo + (uint64_t)i * 512u)) ok = 0; }
        if (!ok) {                                                       /* sectores malos: de uno en uno, saltando los que fallan */
            for (uint32_t i = 0; i < n; i++) if (io->read(io->ctx, sec + i, 1, trozo + (uint64_t)i * 512u)) { for (uint32_t k = 0; k < 512u; k++) trozo[(uint64_t)i * 512u + k] = 0; }
        }
        uint64_t siguiente = sec + n;
        for (uint32_t i = 0; i < n; i++) {
            uint32_t t = tipo_de(trozo + (uint64_t)i * 512u, tipos);
            if (!t) continue;
            uint64_t s = sec + i; int bien = 0;
            uint64_t tam = mide(&r, s * 512u, t, ext, &bien);
            if (!tam) continue;
            /* "/jpg/f0001234.jpg" */
            char numero[24]; int k = 0; uint64_t v = s; char tmp[24]; do { tmp[k++] = (char)('0' + v % 10u); v /= 10u; } while (v); while (k < 7) tmp[k++] = '0';
            for (int j = 0; j < k; j++) numero[j] = tmp[k - 1 - j];
            numero[k] = 0;
            ruta[0] = '/'; cpy(ruta + 1, ext, 8); uint32_t p = sl(ruta); ruta[p++] = '/'; ruta[p++] = 'f'; cpy(ruta + p, numero, sizeof ruta - p);
            p = sl(ruta); ruta[p++] = '.'; cpy(ruta + p, ext, sizeof ruta - p);
            int e = mr_pon(l, ruta, tam, s, bien ? MR_BUENO : MR_DUDOSO, bien ? 0 : MR_NOTA_SUPUESTO);
            if (e) { res = e; break; }
            if (l->demasiados) break;
            uint64_t fin = s + (tam + 511u) / 512u;                      /* lo de dentro (miniaturas, imagenes de un docx) no se repite */
            if (fin > sec + i + 1) { if (fin >= siguiente) { siguiente = fin; break; } i = (uint32_t)(fin - sec) - 1u; }
        }
        if (res || l->demasiados) break;
        sec = siguiente;
        l->vistos = sec;
    }
    l->free(trozo); l->free(r.b);
    return res < 0 ? res : (int)l->n;
}

/* SOMA_425_MINERO: buscar solo en los tramos que da sig (lo libre de un volumen: minero_libre.c). Lo que empieza en lo libre se
 * mide entero aunque siga por lo ocupado. */
int mf_busca_libre(const struct mn_io *io, struct mr_lista *l, uint32_t tipos, int (*sig)(void *c, uint64_t sec, uint64_t *ini, uint64_t *n), void *c)
{
    if (!io || !io->read || !l || !l->alloc || !l->free || !tipos || !sig) return MN_E_ARG;
    uint8_t *trozo = l->alloc(1024u * 1024u);
    struct lect r = { io, 0, 0, io->sectores * 512u, 0, 0 };
    r.b = l->alloc(VENT);
    if (!trozo || !r.b) { if (trozo) l->free(trozo); if (r.b) l->free(r.b); return MN_E_NOMEM; }
    l->tipo = 0; l->total = io->sectores; l->vistos = 0;
    int res = 0;
    char ruta[64], ext[8];
    uint64_t sec = 0;
    for (;;) {
        uint64_t ini, largo;
        int k = sig(c, sec, &ini, &largo);
        if (k < 0) { res = k; break; }
        if (k) break;
        if (ini < sec) { largo = ini + largo > sec ? ini + largo - sec : 0; ini = sec; }
        if (!largo) { sec = ini + 1; continue; }
        uint64_t fin_tramo = ini + largo;
        sec = ini;
        while (sec < fin_tramo && !res) {
            if (l->cancelar && *l->cancelar) { res = MN_E_CANCELA; break; }
            uint32_t n = fin_tramo - sec < 2048u ? (uint32_t)(fin_tramo - sec) : 2048u;
            int ok = 1;
            for (uint32_t i = 0; i < n && ok; i += 128u) { uint32_t m = n - i < 128u ? n - i : 128u; if (io->read(io->ctx, sec + i, m, trozo + (uint64_t)i * 512u)) ok = 0; }
            if (!ok) for (uint32_t i = 0; i < n; i++) if (io->read(io->ctx, sec + i, 1, trozo + (uint64_t)i * 512u)) { for (uint32_t z = 0; z < 512u; z++) trozo[(uint64_t)i * 512u + z] = 0; }
            uint64_t siguiente = sec + n;
            for (uint32_t i = 0; i < n; i++) {
                uint32_t t = tipo_de(trozo + (uint64_t)i * 512u, tipos);
                if (!t) continue;
                uint64_t s = sec + i; int bien = 0;
                uint64_t tam = mide(&r, s * 512u, t, ext, &bien);
                if (!tam) continue;
                char numero[24]; int q = 0; uint64_t v = s; char tmp[24]; do { tmp[q++] = (char)('0' + v % 10u); v /= 10u; } while (v); while (q < 7) tmp[q++] = '0';
                for (int j = 0; j < q; j++) numero[j] = tmp[q - 1 - j];
                numero[q] = 0;
                ruta[0] = '/'; cpy(ruta + 1, ext, 8); uint32_t p = sl(ruta); ruta[p++] = '/'; ruta[p++] = 'f'; cpy(ruta + p, numero, sizeof ruta - p);
                p = sl(ruta); ruta[p++] = '.'; cpy(ruta + p, ext, sizeof ruta - p);
                int e = mr_pon(l, ruta, tam, s, bien ? MR_BUENO : MR_DUDOSO, bien ? 0 : MR_NOTA_SUPUESTO);
                if (e) { res = e; break; }
                if (l->demasiados) break;
                uint64_t fin = s + (tam + 511u) / 512u;
                if (fin > sec + i + 1) { if (fin >= siguiente) { siguiente = fin; break; } i = (uint32_t)(fin - sec) - 1u; }
            }
            if (l->demasiados) break;
            sec = siguiente;
            l->vistos = sec;
        }
        if (res || l->demasiados) break;
    }
    l->free(trozo); l->free(r.b);
    return res < 0 ? res : (int)l->n;
}
