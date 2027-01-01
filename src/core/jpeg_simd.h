#ifndef SOMA_JPEG_SIMD_H
#define SOMA_JPEG_SIMD_H
/* SOMA_1638_FOTOS_SIMD: los bucles de web_jpeg.c y jpeg.c con SSE2, para los programas de ring 3 que lo tienen (imgdec, pdfsvc, el navegador). Las cuentas son enteras y exactas
 * hasta el mismo redondeo, asi que los puntos salen identicos (tests/test_jpeg_simd_1638.c). En el nucleo y en aarch64 se usan los de siempre. */
#include <emmintrin.h>
/* la IDCT de idct(), las ocho columnas a la vez. Cada salida es la misma suma de productos, con las constantes ya juntas (caben en 16 bits) y sin redondear hasta
 * el final; los coeficientes, acotados a +-16383 como en DQ, y lo del medio tambien */
static inline __m128i js_acota(__m128i v) { return _mm_max_epi16(_mm_min_epi16(v, _mm_set1_epi16(16383)), _mm_set1_epi16(-16383)); }
static inline __m128i js_dq(const int16_t *c, const uint16_t *q, __m128i *fuera)     /* *fuera: donde se ha pasado del limite */
{
    __m128i a = _mm_loadu_si128((const __m128i *)(const void *)c), b = _mm_loadu_si128((const __m128i *)(const void *)q);
    /* c (con signo) por q (sin signo): 32 bits. La parte alta de la multiplicacion sin signo, menos q donde c es negativo */
    __m128i lo = _mm_mullo_epi16(a, b), hi = _mm_sub_epi16(_mm_mulhi_epu16(a, b), _mm_and_si128(_mm_srai_epi16(a, 15), b));
    __m128i v = _mm_packs_epi32(_mm_unpacklo_epi16(lo, hi), _mm_unpackhi_epi16(lo, hi)), w = js_acota(v);
    *fuera = _mm_or_si128(*fuera, _mm_xor_si128(v, w));
    return w;
}
#define JS_PAR(a, b) _mm_set_epi16(b, a, b, a, b, a, b, a)
static inline void js_media(const __m128i p[8], __m128i s[8], int n, int media)      /* media: 0 las columnas 0..3, 1 las 4..7. Ocho salidas de 32 bits */
{
#define JS_J(x, y) (media ? _mm_unpackhi_epi16(p[x], p[y]) : _mm_unpacklo_epi16(p[x], p[y]))
    const __m128i p26 = JS_J(2, 6), p04 = JS_J(0, 4), p73 = JS_J(7, 3), p51 = JS_J(5, 1), r = _mm_set1_epi32(1 << (n - 1)), k = _mm_cvtsi32_si128(n);
    const __m128i t3 = _mm_madd_epi16(p26, JS_PAR(10703, 4433)), t2 = _mm_madd_epi16(p26, JS_PAR(4433, -10704));
    const __m128i t0 = _mm_madd_epi16(p04, JS_PAR(8192, 8192)), t1 = _mm_madd_epi16(p04, JS_PAR(8192, -8192));
    const __m128i e[4] = { _mm_add_epi32(_mm_add_epi32(t0, t3), r), _mm_add_epi32(_mm_add_epi32(t1, t2), r), _mm_add_epi32(_mm_sub_epi32(t1, t2), r), _mm_add_epi32(_mm_sub_epi32(t0, t3), r) };
    const __m128i o[4] = {
        _mm_add_epi32(_mm_madd_epi16(p73, JS_PAR(2260, 9633)), _mm_madd_epi16(p51, JS_PAR(6437, 11363))),
        _mm_add_epi32(_mm_madd_epi16(p73, JS_PAR(-6436, -2259)), _mm_madd_epi16(p51, JS_PAR(-11362, 9633))),
        _mm_add_epi32(_mm_madd_epi16(p73, JS_PAR(9633, -11362)), _mm_madd_epi16(p51, JS_PAR(2261, 6437))),
        _mm_add_epi32(_mm_madd_epi16(p73, JS_PAR(-11363, -6436)), _mm_madd_epi16(p51, JS_PAR(9633, 2260))) };
    for (int i = 0; i < 4; i++) { s[i] = _mm_sra_epi32(_mm_add_epi32(e[i], o[i]), k); s[7 - i] = _mm_sra_epi32(_mm_sub_epi32(e[i], o[i]), k); }
#undef JS_J
}
static inline void js_gira(__m128i r[8])
{
    __m128i a[8], b[8];
    for (int i = 0; i < 4; i++) { a[2 * i] = _mm_unpacklo_epi16(r[i], r[i + 4]); a[2 * i + 1] = _mm_unpackhi_epi16(r[i], r[i + 4]); }
    for (int i = 0; i < 4; i++) { b[2 * i] = _mm_unpacklo_epi16(a[i], a[i + 4]); b[2 * i + 1] = _mm_unpackhi_epi16(a[i], a[i + 4]); }
    for (int i = 0; i < 4; i++) { r[2 * i] = _mm_unpacklo_epi16(b[i], b[i + 4]); r[2 * i + 1] = _mm_unpackhi_epi16(b[i], b[i + 4]); }
}
/* estricta: 0 y sin tocar nada si algo se pasa del limite (jpeg.c no acota: con datos corruptos hay que hacer las cuentas de siempre) */
static inline int js_idct(const int16_t *in, const uint16_t *q, uint8_t *out, int stride, int estricta)
{
    __m128i p[8], a[8], b[8], f = _mm_setzero_si128(); const __m128i z = f;
    { __m128i o = _mm_and_si128(_mm_loadu_si128((const __m128i *)(const void *)in), _mm_set_epi16(-1, -1, -1, -1, -1, -1, -1, 0)); for (int i = 8; i < 64; i += 8) o = _mm_or_si128(o, _mm_loadu_si128((const __m128i *)(const void *)(in + i)));
      if (_mm_movemask_epi8(_mm_cmpeq_epi8(o, z)) == 0xFFFF) {          /* liso: un solo valor. (w * 8192 + 2^17) >> 18 con w = 4 * dc = (dc + 4) >> 3 */
          int v = (int)in[0] * (int)q[0]; if (v > 4095 || v < -4096) { if (estricta) { if (v > 1 << 24 || v < -(1 << 24)) return 0; } else v = v > 0 ? 4095 : -4096; }
          v = ((v + 4) >> 3) + 128; v = v < 0 ? 0 : v > 255 ? 255 : v; __m128i w = _mm_set1_epi8((char)v); for (int i = 0; i < 8; i++) _mm_storel_epi64((__m128i *)(void *)(out + i * stride), w);
          return 1; } }
    for (int i = 0; i < 8; i++) p[i] = js_dq(in + i * 8, q + i * 8, &f);
    if (estricta && _mm_movemask_epi8(_mm_cmpeq_epi8(f, z)) != 0xFFFF) return 0;
    js_media(p, a, 11, 0); js_media(p, b, 11, 1);
    for (int i = 0; i < 8; i++) { __m128i v = _mm_packs_epi32(a[i], b[i]); p[i] = js_acota(v); f = _mm_or_si128(f, _mm_xor_si128(v, p[i])); }
    if (estricta && _mm_movemask_epi8(_mm_cmpeq_epi8(f, z)) != 0xFFFF) return 0;
    js_gira(p); js_media(p, a, 18, 0); js_media(p, b, 18, 1);
    for (int i = 0; i < 8; i++) p[i] = _mm_adds_epi16(_mm_packs_epi32(a[i], b[i]), _mm_set1_epi16(128));
    js_gira(p);
    for (int i = 0; i < 8; i += 2) { __m128i v = _mm_packus_epi16(p[i], p[i + 1]); _mm_storel_epi64((__m128i *)(void *)(out + i * stride), v); _mm_storel_epi64((__m128i *)(void *)(out + (i + 1) * stride), _mm_srli_si128(v, 8)); }
    return 1;
}
/* una fila de muestras a enteros; y dos filas de croma mezcladas a lo alto: r0 * (256 - ay) + r1 * ay. Devuelven cuantas han hecho */
__attribute__((unused)) static int js_abre(int *f, const uint8_t *r, int n)
{
    const __m128i z = _mm_setzero_si128(); int x = 0;
    for (; x + 16 <= n; x += 16) {
        __m128i v = _mm_loadu_si128((const __m128i *)(const void *)(r + x)), l = _mm_unpacklo_epi8(v, z), h = _mm_unpackhi_epi8(v, z);
        _mm_storeu_si128((__m128i *)(void *)(f + x), _mm_unpacklo_epi16(l, z)); _mm_storeu_si128((__m128i *)(void *)(f + x + 4), _mm_unpackhi_epi16(l, z));
        _mm_storeu_si128((__m128i *)(void *)(f + x + 8), _mm_unpacklo_epi16(h, z)); _mm_storeu_si128((__m128i *)(void *)(f + x + 12), _mm_unpackhi_epi16(h, z));
    }
    return x;
}
__attribute__((unused)) static int js_alto(int *al, const uint8_t *r0, const uint8_t *r1, int ay, int n)
{
    const __m128i z = _mm_setzero_si128(), a = _mm_set1_epi16((short)ay), b = _mm_set1_epi16((short)(256 - ay)); int x = 0;
    for (; x + 8 <= n; x += 8) {
        __m128i u = _mm_unpacklo_epi8(_mm_loadl_epi64((const __m128i *)(const void *)(r0 + x)), z), v = _mm_unpacklo_epi8(_mm_loadl_epi64((const __m128i *)(const void *)(r1 + x)), z);
        u = _mm_add_epi16(_mm_mullo_epi16(u, b), _mm_mullo_epi16(v, a));             /* como mucho 65280: sin signo */
        _mm_storeu_si128((__m128i *)(void *)(al + x), _mm_unpacklo_epi16(u, z)); _mm_storeu_si128((__m128i *)(void *)(al + x + 4), _mm_unpackhi_epi16(u, z));
    }
    return x;
}
/* el doble de ancho, pesos 192 y 64: (a * 192 + b * 64 + 32768) >> 16 = (3a + b + 512) >> 10. De n parejas, las de cuatro en cuatro; devuelve cuantas */
__attribute__((unused)) static int js_ancho2(int *f, const int *al, int n)
{
    const __m128i r = _mm_set1_epi32(512); int k = 0;
    for (; k + 4 <= n; k += 4) {
        __m128i a = _mm_loadu_si128((const __m128i *)(const void *)(al + k)), b = _mm_loadu_si128((const __m128i *)(const void *)(al + k + 1)), s = _mm_add_epi32(_mm_add_epi32(a, b), r);
        __m128i u = _mm_srli_epi32(_mm_add_epi32(s, _mm_slli_epi32(a, 1)), 10), v = _mm_srli_epi32(_mm_add_epi32(s, _mm_slli_epi32(b, 1)), 10);
        _mm_storeu_si128((__m128i *)(void *)(f + 2 * k), _mm_unpacklo_epi32(u, v)); _mm_storeu_si128((__m128i *)(void *)(f + 2 * k + 4), _mm_unpackhi_epi32(u, v));
    }
    return k;
}
/* YCbCr a color. 91881 = 65536 + 26345, 46802 = 65536 - 18734 y 116130 = 131072 - 14942: lo que es multiplo de 65536 sale entero del desplazamiento */
__attribute__((unused)) static int js_color(uint32_t *dst, const int *y, const int *cb_, const int *cr_, int n)
{
    const __m128i m = _mm_set1_epi16(128), r = _mm_set1_epi32(32768), al = _mm_set1_epi16(0xFF), z = _mm_setzero_si128(); int x = 0;
#define JS_16(p) _mm_packs_epi32(_mm_loadu_si128((const __m128i *)(const void *)((p) + x)), _mm_loadu_si128((const __m128i *)(const void *)((p) + x + 4)))
    for (; x + 8 <= n; x += 8) {
        const __m128i Y = JS_16(y), cb = _mm_sub_epi16(JS_16(cb_), m), cr = _mm_sub_epi16(JS_16(cr_), m), rl = _mm_unpacklo_epi16(cr, z), rh = _mm_unpackhi_epi16(cr, z), bl = _mm_unpacklo_epi16(cb, z), bh = _mm_unpackhi_epi16(cb, z);
        const __m128i gl = _mm_unpacklo_epi16(cb, cr), gh = _mm_unpackhi_epi16(cb, cr);
#define JS_M(v, a, b, c) _mm_srai_epi32(_mm_add_epi32(_mm_madd_epi16(v, JS_PAR(a, b)), c), 16)
        const __m128i R = _mm_add_epi16(Y, _mm_add_epi16(cr, _mm_packs_epi32(JS_M(rl, 26345, 0, r), JS_M(rh, 26345, 0, r))));
        const __m128i nr = _mm_set1_epi32(-32768), G = _mm_sub_epi16(Y, _mm_add_epi16(cr, _mm_packs_epi32(JS_M(gl, 22554, -18734, nr), JS_M(gh, 22554, -18734, nr))));
        const __m128i B = _mm_add_epi16(Y, _mm_add_epi16(_mm_add_epi16(cb, cb), _mm_packs_epi32(JS_M(bl, -14942, 0, r), JS_M(bh, -14942, 0, r))));
        const __m128i br = _mm_packus_epi16(B, R), ga = _mm_packus_epi16(G, al), u = _mm_unpacklo_epi8(br, ga), w = _mm_unpackhi_epi8(br, ga);    /* B G.. y R A.. */
        _mm_storeu_si128((__m128i *)(void *)(dst + x), _mm_unpacklo_epi16(u, w)); _mm_storeu_si128((__m128i *)(void *)(dst + x + 4), _mm_unpackhi_epi16(u, w));
    }
#undef JS_16
#undef JS_M
    return x;
}
/* lo mismo para jpeg.c: ocho puntos de una fila (octetos), sin alfa y con el verde redondeado como alli: Y + ((-22554 cb - 46802 cr + 32768) >> 16) */
__attribute__((unused)) static inline void js_color8(uint32_t *dst, __m128i Y, __m128i cb, __m128i cr)
{
    const __m128i m = _mm_set1_epi16(128), r = _mm_set1_epi32(32768), z = _mm_setzero_si128();
    Y = _mm_unpacklo_epi8(Y, z); cb = _mm_sub_epi16(_mm_unpacklo_epi8(cb, z), m); cr = _mm_sub_epi16(_mm_unpacklo_epi8(cr, z), m);
    const __m128i gl = _mm_unpacklo_epi16(cb, cr), gh = _mm_unpackhi_epi16(cb, cr);
#define JS_M(a, b) _mm_packs_epi32(_mm_srai_epi32(_mm_add_epi32(_mm_madd_epi16(gl, JS_PAR(a, b)), r), 16), _mm_srai_epi32(_mm_add_epi32(_mm_madd_epi16(gh, JS_PAR(a, b)), r), 16))
    const __m128i R = _mm_add_epi16(Y, _mm_add_epi16(cr, JS_M(0, 26345))), G = _mm_add_epi16(Y, _mm_sub_epi16(JS_M(-22554, 18734), cr)), B = _mm_add_epi16(Y, _mm_add_epi16(_mm_add_epi16(cb, cb), JS_M(-14942, 0)));
#undef JS_M
    const __m128i br = _mm_packus_epi16(B, R), ga = _mm_packus_epi16(G, z), u = _mm_unpacklo_epi8(br, ga), w = _mm_unpackhi_epi8(br, ga);
    _mm_storeu_si128((__m128i *)(void *)dst, _mm_unpacklo_epi16(u, w)); _mm_storeu_si128((__m128i *)(void *)(dst + 4), _mm_unpackhi_epi16(u, w));
}
#endif
