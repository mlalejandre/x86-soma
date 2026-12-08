/* SOMA_600_IMPRESION: escritor de PWG Raster (ver pwg.h). */
#include "pwg.h"

static void w_put(struct pwg *w, const void *v, uint32_t n)
{
    if (w->err) return;
    if (n > w->cap - w->n) {
        if (!w->crece) { w->err = 1; return; }
        uint32_t nc = w->cap ? w->cap : 65536u;
        while (nc - w->n < n) { if (nc > 0x7FFFFFFFu) { w->err = 1; return; } nc *= 2u; }
        uint8_t *nb = (uint8_t *)w->crece(w->b, w->n, nc);
        if (!nb) { w->err = 1; return; }
        w->b = nb; w->cap = nc;
    }
    const uint8_t *s = (const uint8_t *)v; for (uint32_t i = 0; i < n; i++) w->b[w->n + i] = s[i];
    w->n += n;
}
void pwg_empieza(struct pwg *w, uint8_t *buf, uint32_t cap, void *(*crece)(void *, uint32_t, uint32_t))
{
    w->b = buf; w->n = 0; w->cap = buf ? cap : 0; w->err = 0; w->crece = crece;
    w_put(w, "RaS2", 4);
}
static void be32(uint8_t *h, uint32_t off, uint32_t v) { h[off] = (uint8_t)(v >> 24); h[off + 1] = (uint8_t)(v >> 16); h[off + 2] = (uint8_t)(v >> 8); h[off + 3] = (uint8_t)v; }
static void str(uint8_t *h, uint32_t off, const char *s) { for (uint32_t i = 0; s && s[i] && i < 63; i++) h[off + i] = (uint8_t)s[i]; }

int pwg_pagina_empieza(struct pwg *w, uint32_t ancho, uint32_t alto, uint32_t ppp, int espacio, uint32_t total, const char *papel)
{
    uint8_t h[1796]; for (uint32_t i = 0; i < sizeof h; i++) h[i] = 0;
    uint32_t bpp = espacio == PWG_SGRAY8 ? 1u : 3u;
    str(h, 0, "PwgRaster");                                     /* MediaClass */
    be32(h, 276, ppp); be32(h, 280, ppp);                       /* HWResolution */
    be32(h, 340, 1);                                            /* NumCopies: las copias las hace la impresora (atributo copies) */
    be32(h, 352, ancho * 72u / ppp); be32(h, 356, alto * 72u / ppp);   /* PageSize en puntos */
    be32(h, 372, ancho); be32(h, 376, alto);                    /* cupsWidth, cupsHeight */
    be32(h, 384, 8); be32(h, 388, 8u * bpp);                    /* bits por color y por pixel */
    be32(h, 392, ancho * bpp);                                  /* bytes por linea */
    be32(h, 396, 0);                                            /* cupsColorOrder: chunky */
    be32(h, 400, (uint32_t)espacio);                            /* cupsColorSpace */
    be32(h, 420, bpp);                                          /* cupsNumColors */
    be32(h, 452, total);                                        /* TotalPageCount */
    be32(h, 456, 1); be32(h, 460, 1);                           /* CrossFeedTransform, FeedTransform */
    be32(h, 480, 0x00FFFFFFu);                                  /* AlternatePrimary */
    str(h, 1732, papel);                                        /* PageSizeName (p. ej. iso_a4_210x297mm) */
    w_put(w, h, sizeof h);
    return w->err ? -1 : 0;
}
/* un pixel en el espacio de destino */
static void pixel(uint32_t c, int espacio, uint8_t *o)
{
    uint8_t r = (uint8_t)(c >> 16), g = (uint8_t)(c >> 8), b = (uint8_t)c;
    if (espacio == PWG_SGRAY8) o[0] = (uint8_t)((r * 77u + g * 150u + b * 29u) >> 8);
    else { o[0] = r; o[1] = g; o[2] = b; }
}
static int px_igual(uint32_t a, uint32_t b, int espacio)
{
    if (espacio != PWG_SGRAY8) return (a & 0xFFFFFFu) == (b & 0xFFFFFFu);
    uint8_t x, y; pixel(a, espacio, &x); pixel(b, espacio, &y); return x == y;
}
static int linea_igual(const uint32_t *a, const uint32_t *b, uint32_t n, int espacio)
{
    for (uint32_t i = 0; i < n; i++) if (!px_igual(a[i], b[i], espacio)) return 0;
    return 1;
}
int pwg_lineas(struct pwg *w, const uint32_t *px, uint32_t ancho, uint32_t nlineas, int espacio)
{
    uint32_t bpp = espacio == PWG_SGRAY8 ? 1u : 3u;
    for (uint32_t y = 0; y < nlineas;) {
        const uint32_t *l = px + (uint64_t)y * ancho;
        uint32_t rep = 0;                                       /* lineas iguales que siguen (como mucho 255) */
        while (rep < 255 && y + rep + 1 < nlineas && linea_igual(l, px + (uint64_t)(y + rep + 1) * ancho, ancho, espacio)) rep++;
        uint8_t rb = (uint8_t)rep; w_put(w, &rb, 1);
        for (uint32_t x = 0; x < ancho;) {
            uint32_t k = 1;                                     /* pixeles iguales seguidos */
            while (k < 128 && x + k < ancho && px_igual(l[x], l[x + k], espacio)) k++;
            uint32_t m = 1;                                     /* literales hasta que empiece una repeticion (como mucho 128) */
            if (k == 1) while (m < 128 && x + m < ancho && !(x + m + 1 < ancho && px_igual(l[x + m], l[x + m + 1], espacio))) m++;
            if (k > 1 || m == 1) {                              /* repeticion (un pixel suelto es una "repeticion" de 1) */
                uint8_t c = (uint8_t)(k - 1), o[3]; pixel(l[x], espacio, o);
                w_put(w, &c, 1); w_put(w, o, bpp); x += k;
            } else {
                uint8_t c = (uint8_t)(257u - m); w_put(w, &c, 1);
                for (uint32_t i = 0; i < m; i++) { uint8_t o[3]; pixel(l[x + i], espacio, o); w_put(w, o, bpp); }
                x += m;
            }
        }
        y += rep + 1;
    }
    return w->err ? -1 : 0;
}
int pwg_pagina(struct pwg *w, const uint32_t *px, uint32_t ancho, uint32_t alto, uint32_t ppp, int espacio, uint32_t total, const char *papel)
{
    if (pwg_pagina_empieza(w, ancho, alto, ppp, espacio, total, papel) != 0) return -1;
    return pwg_lineas(w, px, ancho, alto, espacio);
}
