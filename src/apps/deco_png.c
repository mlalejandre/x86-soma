/* SOMA_731_DECONSTRUCTOR: leer y escribir los PNG de la carpeta de un juego deconstruido. Para escribir, el codificador de siempre
 * (png_enc.c, RGB de 8 bits). Para leer, los PNG que deje cualquier editor de imagenes: RGB y RGBA de 8 y 16 bits, gris (con o sin
 * alfa) y paleta de 1, 2, 4 u 8 bits, con los cinco filtros; sin entrelazado (se dice). La descompresion es la del Compresor
 * (arc_inflate.c). Ver deco.h. */
#include "deco.h"
#include "png_enc.h"
#include "arc_inflate.h"

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void cero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; while (n--) *b++ = 0; }

uint32_t *deco_png_lee(const uint8_t *d, uint32_t n, uint32_t *pw, uint32_t *ph, const char **err)
{
    static const uint8_t FIRMA[8] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 };
    const char *e_ = "no es un PNG";
    if (err) *err = e_;
    if (n < 33) return 0;
    for (int i = 0; i < 8; i++) if (d[i] != FIRMA[i]) return 0;
    uint32_t w = 0, h = 0, pal[256]; uint8_t prof = 0, tipo = 0, entre = 0; int npal = 0;
    for (int i = 0; i < 256; i++) pal[i] = 0xFF000000u;
    /* el tamano de los IDAT juntos */
    uint32_t total = 0;
    for (uint32_t p = 8; p + 12 <= n; ) {
        uint32_t l = be32(d + p); const uint8_t *t = d + p + 4;
        if (l > n - p - 12) return 0;
        if (t[0] == 'I' && t[1] == 'H' && t[2] == 'D' && t[3] == 'R' && l >= 13) {
            w = be32(d + p + 8); h = be32(d + p + 12); prof = d[p + 16]; tipo = d[p + 17]; entre = d[p + 20];
        } else if (t[0] == 'P' && t[1] == 'L' && t[2] == 'T' && t[3] == 'E') {
            npal = (int)(l / 3); if (npal > 256) npal = 256;
            for (int i = 0; i < npal; i++) pal[i] = 0xFF000000u | (uint32_t)d[p + 8 + i * 3] << 16 | (uint32_t)d[p + 9 + i * 3] << 8 | d[p + 10 + i * 3];
        } else if (t[0] == 't' && t[1] == 'R' && t[2] == 'N' && t[3] == 'S' && tipo == 3) {
            for (uint32_t i = 0; i < l && i < 256; i++) pal[i] = (pal[i] & 0xFFFFFFu) | (uint32_t)d[p + 8 + i] << 24;
        } else if (t[0] == 'I' && t[1] == 'D' && t[2] == 'A' && t[3] == 'T') total += l;
        else if (t[0] == 'I' && t[1] == 'E' && t[2] == 'N' && t[3] == 'D') break;
        p += 12 + l;
    }
    if (!w || !h || w > 8192 || h > 8192 || !total) return 0;
    if (entre) { if (err) *err = "PNG entrelazado (guardalo sin entrelazar)";
                 return 0; }
    int canales = tipo == 0 ? 1 : tipo == 2 ? 3 : tipo == 3 ? 1 : tipo == 4 ? 2 : tipo == 6 ? 4 : 0;
    if (!canales || !(prof == 1 || prof == 2 || prof == 4 || prof == 8 || prof == 16) || (tipo != 0 && tipo != 3 && prof < 8) || (tipo == 3 && prof == 16)) {
        if (err) *err = "tipo de PNG que no se entiende";
        return 0;
    }
    uint32_t bpp_bits = (uint32_t)canales * prof, fila = (w * bpp_bits + 7) / 8, paso = (bpp_bits + 7) / 8;
    uint32_t crudo = (fila + 1) * h;
    uint8_t *idat = (uint8_t *)deco_alloc(total), *raw = (uint8_t *)deco_alloc(crudo + 1);
    struct ainf *z = (struct ainf *)deco_alloc((uint32_t)sizeof *z);
    uint32_t *px = (uint32_t *)deco_alloc(w * h * 4);
    if (!idat || !raw || !z || !px) { if (err) *err = "sin memoria"; goto mal; }
    uint32_t k = 0;
    for (uint32_t p = 8; p + 12 <= n; ) {
        uint32_t l = be32(d + p); const uint8_t *t = d + p + 4;
        if (t[0] == 'I' && t[1] == 'D' && t[2] == 'A' && t[3] == 'T') { for (uint32_t i = 0; i < l; i++) idat[k++] = d[p + 8 + i]; }
        if (t[0] == 'I' && t[1] == 'E' && t[2] == 'N' && t[3] == 'D') break;
        p += 12 + l;
    }
    if (k < 3 || (idat[0] & 15) != 8 || (idat[1] & 0x20)) { if (err) *err = "PNG con zlib que no se entiende"; goto mal; }
    cero(z, (uint32_t)sizeof *z); ainf_ini(z);
    {   uint32_t usados = 0, hechos = 0, dentro = 2, fuera = 0;
        for (;;) {
            int r = ainf_paso(z, idat + dentro, k - dentro, 1, raw + fuera, crudo - fuera, &usados, &hechos);
            dentro += usados; fuera += hechos;
            if (r == AINF_FIN || fuera >= crudo) break;
            if (r < 0 || (!usados && !hechos)) { if (err) *err = "PNG roto"; goto mal; }
        }
        if (fuera < crudo) { if (err) *err = "PNG corto"; goto mal; }
    }
    /* los filtros */
    for (uint32_t y = 0; y < h; y++) {
        uint8_t *f = raw + y * (fila + 1), *a = y ? raw + (y - 1) * (fila + 1) + 1 : 0, tf = f[0];
        uint8_t *c = f + 1;
        for (uint32_t x = 0; x < fila; x++) {
            int iz = x >= paso ? c[x - paso] : 0, ar = a ? a[x] : 0, ai = (a && x >= paso) ? a[x - paso] : 0, v = c[x];
            switch (tf) {
            case 0: break;
            case 1: v += iz; break;
            case 2: v += ar; break;
            case 3: v += (iz + ar) / 2; break;
            case 4: { int pp = iz + ar - ai, pa = pp > iz ? pp - iz : iz - pp, pb = pp > ar ? pp - ar : ar - pp, pc = pp > ai ? pp - ai : ai - pp;
                      v += (pa <= pb && pa <= pc) ? iz : pb <= pc ? ar : ai; break; }
            default: if (err) *err = "PNG con un filtro que no existe"; goto mal;
            }
            c[x] = (uint8_t)v;
        }
        /* a ARGB */
        for (uint32_t x = 0; x < w; x++) {
            uint32_t o;
            if (prof < 8) {
                uint32_t bit = x * prof, b = c[bit / 8] >> (8 - prof - bit % 8) & ((1u << prof) - 1);
                if (tipo == 3) o = pal[b];
                else { uint32_t g = b * 255u / ((1u << prof) - 1); o = 0xFF000000u | g << 16 | g << 8 | g; }
            } else {
                const uint8_t *q = c + x * paso; uint32_t s = prof == 16 ? 2 : 1;
                if (tipo == 0) o = 0xFF000000u | (uint32_t)q[0] << 16 | (uint32_t)q[0] << 8 | q[0];
                else if (tipo == 2) o = 0xFF000000u | (uint32_t)q[0] << 16 | (uint32_t)q[s] << 8 | q[2 * s];
                else if (tipo == 3) o = pal[q[0]];
                else if (tipo == 4) o = (uint32_t)q[s] << 24 | (uint32_t)q[0] << 16 | (uint32_t)q[0] << 8 | q[0];
                else o = (uint32_t)q[3 * s] << 24 | (uint32_t)q[0] << 16 | (uint32_t)q[s] << 8 | q[2 * s];
            }
            px[y * w + x] = o;
        }
    }
    deco_free(idat); deco_free(raw); deco_free(z);
    if (err) *err = 0;
    *pw = w; *ph = h;
    return px;
mal:
    if (idat) deco_free(idat);
    if (raw) deco_free(raw);
    if (z) deco_free(z);
    if (px) deco_free(px);
    return 0;
}

uint8_t *deco_png_hace(const uint32_t *argb, uint32_t w, uint32_t h, uint32_t *n)
{
    size_t cap = (size_t)w * h * 3 + h * 8 + 4096;
    uint8_t *o = (uint8_t *)deco_alloc((uint32_t)cap);
    void *wk = deco_alloc((uint32_t)png_work_size((int)w, (int)h));
    if (!o || !wk) { if (o) deco_free(o); if (wk) deco_free(wk); return 0; }
    size_t k = png_encode_rgb(argb, (int)w, (int)h, o, cap, wk);
    deco_free(wk);
    if (!k) { deco_free(o); return 0; }
    *n = (uint32_t)k;
    return o;
}
