/* SOMA_985: __zip(comprimir, formato, bytes) -> Uint8Array o null, para CompressionStream (incluido en web_js_dom.c). formato: 0 deflate, 1 zlib,
 * 2 gzip. Se comprime con las tablas fijas de deflate y busqueda de repeticiones por cadenas de 3 bytes. */
#include "web_inflate.h"
/* jsrun enlaza esto sin el descompresor: ahi no hay flujos que descomprimir */
__attribute__((weak)) int wz_inflate(const uint8_t *in, uint32_t n, int fmt, struct wb *out, uint32_t max_out) { (void)in; (void)n; (void)fmt; (void)out; (void)max_out; return -1; }
struct zbit { struct wb *o; uint32_t b; int n; };
static void zb(struct zbit *z, uint32_t v, int n) { z->b |= v << z->n; z->n += n; while (z->n >= 8) { wb_addc(z->o, (char)z->b); z->b >>= 8; z->n -= 8; } }
static void zh(struct zbit *z, uint32_t c, int n) { uint32_t r = 0; for (int i = 0; i < n; i++) r |= ((c >> i) & 1) << (n - 1 - i); zb(z, r, n); }   /* los codigos van con el bit alto delante */
static void zlit(struct zbit *z, int s) { if (s < 144) zh(z, 0x30u + (uint32_t)s, 8); else if (s < 256) zh(z, 0x190u + (uint32_t)(s - 144), 9); else if (s < 280) zh(z, (uint32_t)(s - 256), 7); else zh(z, 0xC0u + (uint32_t)(s - 280), 8); }
static int zip_haz(const uint8_t *d, uint32_t n, int fmt, struct wb *o)
{
    static const uint16_t LB[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 }, DB[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    static const uint8_t LE[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 }, DE_[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
    if (fmt == 1) { wb_addc(o, 0x78); wb_addc(o, (char)0x9C); } else if (fmt == 2) { static const char G[10] = { 0x1F, (char)0x8B, 8, 0, 0, 0, 0, 0, 0, 3 }; wb_addn(o, G, 10); }
    int32_t *cab = (int32_t *)kmalloc(32768 * 4), *ant = (int32_t *)kmalloc(32768 * 4); if (!cab || !ant) { if (cab) kfree(cab); if (ant) kfree(ant); return 0; }
    for (int i = 0; i < 32768; i++) cab[i] = ant[i] = -1;
    struct zbit z = { o, 0, 0 }; zb(&z, 1, 1); zb(&z, 1, 2);
#define ZH(p) ((((uint32_t)d[p] << 10) ^ ((uint32_t)d[(p) + 1] << 5) ^ d[(p) + 2]) & 32767)
    for (uint32_t i = 0; i < n; ) {
        uint32_t ml = 0, md = 0;
        if (i + 3 <= n) {
            uint32_t h = ZH(i); int32_t q = cab[h]; uint32_t mx = n - i > 258 ? 258 : n - i;
            for (int k = 0; k < 48 && q >= 0 && i - (uint32_t)q <= 32768; k++) { uint32_t l = 0; while (l < mx && d[(uint32_t)q + l] == d[i + l]) l++; if (l > ml) { ml = l; md = i - (uint32_t)q; if (l == mx) break; } int32_t a = ant[q & 32767]; if (a >= q) break; q = a; }
            ant[i & 32767] = cab[h]; cab[h] = (int32_t)i;
        }
        if (ml < 3) { zlit(&z, d[i++]); continue; }
        int c = 28; while (LB[c] > ml) c--;
        zlit(&z, 257 + c); zb(&z, ml - LB[c], LE[c]); c = 29; while (DB[c] > md) c--;
        zh(&z, (uint32_t)c, 5); zb(&z, md - DB[c], DE_[c]);
        for (uint32_t e = i + ml, j = i + 1; j < e; j++) if (j + 3 <= n) { uint32_t h = ZH(j); ant[j & 32767] = cab[h]; cab[h] = (int32_t)j; }
        i += ml;
    }
    zlit(&z, 256); if (z.n) zb(&z, 0, 8 - z.n);
    kfree(cab); kfree(ant);
    if (fmt == 1) { uint32_t a = 1, b = 0; for (uint32_t i = 0; i < n; i++) { a = (a + d[i]) % 65521; b = (b + a) % 65521; } uint32_t v = b << 16 | a; for (int i = 3; i >= 0; i--) wb_addc(o, (char)(v >> (8 * i))); }
    else if (fmt == 2) { uint32_t c = 0xFFFFFFFFu; for (uint32_t i = 0; i < n; i++) { c ^= d[i]; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1))); } c = ~c; for (int i = 0; i < 4; i++) wb_addc(o, (char)(c >> (8 * i))); for (int i = 0; i < 4; i++) wb_addc(o, (char)(n >> (8 * i))); }
    return !o->err;
}
/* SOMA_989: un PNG con esos puntos RGBA (canvas.toDataURL y toBlob) */
static void png_trozo(struct wb *o, const char *nom, const uint8_t *d, uint32_t n)
{
    static uint32_t T[256]; if (!T[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1))); T[i] = c; }
    for (int i = 3; i >= 0; i--) wb_addc(o, (char)(n >> (8 * i)));
    uint32_t c = 0xFFFFFFFFu; for (int i = 0; i < 4; i++) c = T[(c ^ (uint8_t)nom[i]) & 255] ^ (c >> 8);
    for (uint32_t i = 0; i < n; i++) c = T[(c ^ d[i]) & 255] ^ (c >> 8);
    wb_addn(o, nom, 4); if (n) wb_addn(o, (const char *)d, n);
    c = ~c; for (int i = 3; i >= 0; i--) wb_addc(o, (char)(c >> (8 * i)));
}
static int png_haz(const uint8_t *d, uint32_t n, uint32_t w, uint32_t h, struct wb *o)
{
    if (!w || !h || w > 32767 || h > 32767 || n < (uint64_t)w * h * 4) return 0;
    int op = 1; for (uint32_t i = 3; op && i < w * h * 4; i += 4) op = d[i] == 255;
    uint32_t bp = op ? 3 : 4, fila = w * bp + 1; if ((uint64_t)fila * h > (256u << 20)) return 0;
    uint8_t *b = (uint8_t *)kmalloc((size_t)fila * h), *p = b; if (!b) return 0;
    for (uint32_t y = 0; y < h; y++) {                                     /* filtro: la diferencia con la fila de arriba */
        const uint8_t *s = d + (size_t)y * w * 4, *u = y ? s - (size_t)w * 4 : 0; *p++ = y ? 2 : 0;
        for (uint32_t x = 0; x < w; x++) for (uint32_t k = 0; k < bp; k++) *p++ = (uint8_t)(s[x * 4 + k] - (u ? u[x * 4 + k] : 0));
    }
    struct wb z = {0}; int ok = zip_haz(b, fila * h, 1, &z); kfree(b);
    if (ok) {
        static const char F[8] = { (char)0x89, 'P', 'N', 'G', 13, 10, 26, 10 }; wb_addn(o, F, 8);
        uint8_t c[13] = { (uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w, (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h, 8, (uint8_t)(op ? 2 : 6), 0, 0, 0 };
        png_trozo(o, "IHDR", c, 13); png_trozo(o, "IDAT", (const uint8_t *)z.p, z.len); png_trozo(o, "IEND", 0, 0);
    }
    wb_free(&z); return ok && !o->err;
}
static jv g_zip(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    (void)t; (void)magic; const uint8_t *d = 0; uint32_t n = 0; if (argc < 3 || !js_bin_bytes(args[2], &d, &n)) return jnull();
    int f = f64_to_i32(js_tonum(rt, args[1])); struct wb o = {0}; int ok = f == 3 ? argc > 4 && png_haz(d, n, (uint32_t)f64_to_i32(js_tonum(rt, args[3])), (uint32_t)f64_to_i32(js_tonum(rt, args[4])), &o) : js_truthy(args[0]) ? zip_haz(d, n, f, &o) : wz_inflate(d, n, f, &o, 256u << 20) == 0;
    jv r = ok ? jobjv(js_bin_u8_new(rt, o.p ? (const uint8_t *)o.p : (const uint8_t *)"", o.len)) : jnull(); wb_free(&o); return r;
}
