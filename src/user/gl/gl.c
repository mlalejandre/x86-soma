/* SOMA_1136_WEBGL: formatos, texturas, destinos de dibujo, borrar, leer y enlazar programas. */
#include "gl.h"
#include "cad.h"
#include <emmintrin.h>
void *kmalloc(size_t n);
void kfree(void *p);
float srgb_lin[256]; static uint8_t lin8[4097]; static float hft[2]; static int tablas;
#define GL_MEM (768u << 20)                                                /* entre texturas, bufers y pantallas de un contexto */
float gl_hf(uint32_t h) { uint32_t s = (h & 0x8000u) << 16, e = h >> 10 & 31, m = h & 1023; union { uint32_t u; float f; } r; if (e == 31) r.u = s | 0x7F800000u | m << 13; else if (e) r.u = s | (e + 112) << 23 | m << 13; else { r.f = (float)m * 5.9604644775390625e-8f; r.u |= s; } return r.f; }
uint32_t gl_fh(float f) { uint32_t u; memcpy(&u, &f, 4); uint32_t s = u >> 16 & 0x8000u, e = u >> 23 & 255, m = u & 0x7FFFFF; if (e == 255) return s | 0x7C00 | (m ? 0x200 : 0); int x = (int)e - 112; if (x >= 31) return s | 0x7C00; if (x <= 0) { if (x < -10) return s; m |= 0x800000; uint32_t k = (uint32_t)(14 - x), v = m >> k, r = m & ((1u << k) - 1), h = 1u << (k - 1); return s | (v + (r > h || (r == h && (v & 1)))); } uint32_t v = (uint32_t)x << 10 | m >> 13, r = m & 0x1FFF; return s | (v + (r > 0x1000 || (r == 0x1000 && (v & 1)))); }
static float potf(float b, float ex)                                       /* b^ex para las tablas */
{
    float r[4 * SL_N] __attribute__((aligned(64))); for (int i = 0; i < 8; i++) { r[i] = b; r[SL_N + i] = ex; } struct sl_in q = { OP_POW, 2, 0, 1, 0, 0, 0 }; struct sl_ej e; memset(&e, 0, sizeof e); e.r = (uint32_t *)r; sl_corre4(0, &e, &q, 1, 8); return r[2 * SL_N];
}
void gl_tablas(void)
{
    if (tablas) return; tablas = 1; (void)hft; for (int i = 0; i < 256; i++) { float c = (float)i / 255.f; srgb_lin[i] = c <= .04045f ? c / 12.92f : potf((c + .055f) / 1.055f, 2.4f); }
    for (int i = 0; i <= 4096; i++) { float c = (float)i / 4096.f; c = c <= .0031308f ? c * 12.92f : 1.055f * potf(c, 1.f / 2.4f) - .055f; lin8[i] = (uint8_t)(c * 255.f + .5f); }
#if defined(__x86_64__)
    unsigned a, b, c, d; __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
    if ((c & (1u << 27)) && (c & (1u << 28))) { unsigned x, y; __asm__ volatile("xgetbv" : "=a"(x), "=d"(y) : "c"(0)); if ((x & 6) == 6) { __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(7), "c"(0)); if (b & (1u << 5)) sl_corre = sl_corre8; } }
#endif
}
uint32_t lin_srgb(float v) { if (!(v > 0)) return 0; if (v >= 1) return 255; if (v < .02f) { float c = v <= .0031308f ? v * 12.92f : 1.055f * potf(v, 1.f / 2.4f) - .055f; return (uint32_t)(c * 255.f + .5f); } return lin8[(int)(v * 4096.f + .5f)]; }
void gl_error(struct gl *g, uint32_t e) { if (!g->err) g->err = e; }

/* ------------------------------------------------------------ formatos */
#define F_RGBA 0x1908
#define F_RGB 0x1907
static const struct { uint32_t i; uint8_t sf, can, srgb, uns; } FM[] = {          /* uns en enteros: 1 sin signo, 2 de 8 bits, 4 de 16 */
    { 0x1908, SF_RGBA8, 15, 0, 0 }, { 0x1907, SF_RGBA8, 7, 0, 0 }, { 0x1909, SF_RGBA8, 7, 0, 0 }, { 0x1906, SF_RGBA8, 8, 0, 0 }, { 0x190A, SF_RGBA8, 15, 0, 0 }, { 0x8058, SF_RGBA8, 15, 0, 0 }, { 0x8051, SF_RGBA8, 7, 0, 0 }, { 0x8229, SF_RGBA8, 1, 0, 0 }, { 0x822B, SF_RGBA8, 3, 0, 0 }, { 0x8D62, SF_RGBA8, 7, 0, 0 }, { 0x8056, SF_RGBA8, 15, 0, 0 }, { 0x8057, SF_RGBA8, 15, 0, 0 },
    { 0x8C43, SF_RGBA8, 15, 1, 0 }, { 0x8C41, SF_RGBA8, 7, 1, 0 }, { 0x8C42, SF_RGBA8, 15, 1, 0 }, { 0x8C40, SF_RGBA8, 7, 1, 0 }, { 0x8059, SF_F32, 15, 0, 0 },
    { 0x8814, SF_F32, 15, 0, 0 }, { 0x8815, SF_F32, 7, 0, 0 }, { 0x822E, SF_F32, 1, 0, 0 }, { 0x8230, SF_F32, 3, 0, 0 }, { 0x881A, SF_F32, 15, 0, 0 }, { 0x881B, SF_F32, 7, 0, 0 }, { 0x822D, SF_F32, 1, 0, 0 }, { 0x822F, SF_F32, 3, 0, 0 }, { 0x8C3A, SF_F32, 7, 0, 0 }, { 0x8C3D, SF_F32, 7, 0, 0 }, { 0x8F94, SF_F32, 1, 0, 0 }, { 0x8F95, SF_F32, 3, 0, 0 }, { 0x8F96, SF_F32, 7, 0, 0 }, { 0x8F97, SF_F32, 15, 0, 0 },
    { 0x8D7C, SF_I32, 15, 0, 3 }, { 0x8D8E, SF_I32, 15, 0, 2 }, { 0x8D76, SF_I32, 15, 0, 5 }, { 0x8D88, SF_I32, 15, 0, 4 }, { 0x8D70, SF_I32, 15, 0, 1 }, { 0x8D82, SF_I32, 15, 0, 0 }, { 0x906F, SF_I32, 15, 0, 1 }, { 0x8D7D, SF_I32, 7, 0, 3 }, { 0x8D8F, SF_I32, 7, 0, 2 }, { 0x8D77, SF_I32, 7, 0, 5 }, { 0x8D89, SF_I32, 7, 0, 4 }, { 0x8D71, SF_I32, 7, 0, 1 }, { 0x8D83, SF_I32, 7, 0, 0 },
    { 0x8232, SF_I32, 1, 0, 3 }, { 0x8231, SF_I32, 1, 0, 2 }, { 0x8234, SF_I32, 1, 0, 5 }, { 0x8233, SF_I32, 1, 0, 4 }, { 0x8236, SF_I32, 1, 0, 1 }, { 0x8235, SF_I32, 1, 0, 0 }, { 0x8238, SF_I32, 3, 0, 3 }, { 0x8237, SF_I32, 3, 0, 2 }, { 0x823A, SF_I32, 3, 0, 5 }, { 0x8239, SF_I32, 3, 0, 4 }, { 0x823C, SF_I32, 3, 0, 1 }, { 0x823B, SF_I32, 3, 0, 0 },
    { 0x1902, SF_PROF, 16, 0, 0 }, { 0x81A5, SF_PROF, 16, 0, 0 }, { 0x81A6, SF_PROF, 16, 0, 0 }, { 0x8CAC, SF_PROF, 16, 0, 0 }, { 0x84F9, SF_PROF, 48, 0, 0 }, { 0x88F0, SF_PROF, 48, 0, 0 }, { 0x8CAD, SF_PROF, 48, 0, 0 }, { 0x8D48, SF_PROF, 32, 0, 0 } };
int fmt_info(uint32_t f, int *sf, int *can, int *srgb, int *uns) { for (unsigned i = 0; i < sizeof FM / sizeof *FM; i++) if (FM[i].i == f) { *sf = FM[i].sf; *can = FM[i].can; *srgb = FM[i].srgb; *uns = FM[i].uns; return 1; } return 0; }
void img_quita(struct gl *g, struct glimg *m) { if (m->px) kfree(m->px); if (m->st) kfree(m->st); g->bytes -= m->bytes; memset(m, 0, sizeof *m); }
int img_pon(struct gl *g, struct glimg *m, int w, int h, int d, int ms, uint32_t ifmt)
{
    int sf, can, srgb, uns; if (!fmt_info(ifmt, &sf, &can, &srgb, &uns)) return 0; const size_t n = (size_t)w * (size_t)h * (size_t)d * (size_t)ms, bp = sf == SF_RGBA8 ? 4 : 16; const size_t b = sf == SF_PROF ? n * ((can & 16 ? 4 : 0) + (can & 32 ? 1 : 0)) : n * bp;
    if (m->px || m->st) { if (m->w == w && m->h == h && m->d == d && m->ms == ms && m->ifmt == ifmt) { if (m->px) memset(m->px, 0, sf == SF_PROF ? n * 4 : n * bp); if (m->st) memset(m->st, 0, n); goto listo; } }
    img_quita(g, m); if (b > GL_MEM - g->bytes || g->bytes > GL_MEM) return 0; m->w = w; m->h = h; m->d = d; m->ms = ms; m->sf = (uint8_t)sf; m->can = (uint8_t)can; m->srgb = (uint8_t)srgb; m->uns = (uint8_t)uns; m->ifmt = ifmt; m->hayp = (can & 16) != 0; m->hays = (can & 32) != 0; if (!n) return 1;
    if (sf != SF_PROF || m->hayp) { m->px = kmalloc((sf == SF_PROF ? n * 4 : n * bp) + 16); if (!m->px) { memset(m, 0, sizeof *m); return 0; } memset(m->px, 0, sf == SF_PROF ? n * 4 : n * bp); } if (m->hays) { m->st = (uint8_t *)kmalloc(n + 16); if (!m->st) { if (m->px) kfree(m->px); memset(m, 0, sizeof *m); return 0; } memset(m->st, 0, n); } m->bytes = (uint32_t)b; g->bytes += m->bytes;
listo: if (sf == SF_RGBA8 && !(can & 8)) { uint32_t *p = (uint32_t *)m->px; for (size_t i = 0; i < n; i++) p[i] = 0xFF000000u; } else if ((sf == SF_F32 || sf == SF_I32) && !(can & 8)) { uint32_t *p = (uint32_t *)m->px; const uint32_t uno = sf == SF_F32 ? 0x3F800000u : 1; for (size_t i = 0; i < n; i++) p[i * 4 + 3] = uno; } return 1;
}
int fmt_bytes(uint32_t f, uint32_t t)                                       /* bytes de un pixel tal como llega; 0: no va */
{
    int c; switch (f) { case 0x1908: case 0x8D99: case 0x8C42: c = 4; break; case 0x1907: case 0x8D98: case 0x8C40: c = 3; break; case 0x190A: case 0x8227: case 0x8228: c = 2; break; case 0x1909: case 0x1906: case 0x1903: case 0x8D94: case 0x1902: c = 1; break; case 0x84F9: return t == 0x84FA ? 4 : t == 0x8DAD ? 8 : 0; default: return 0; }
    switch (t) { case 0x1400: case 0x1401: return c; case 0x1402: case 0x1403: case 0x140B: case 0x8D61: return 2 * c; case 0x1404: case 0x1405: case 0x1406: return 4 * c; case 0x8363: return c == 3 ? 2 : 0; case 0x8033: case 0x8034: return c == 4 ? 2 : 0; case 0x8368: return c == 4 ? 4 : 0; case 0x8C3B: case 0x8C3E: return c == 3 ? 4 : 0; } return 0;
}
static inline float f11(uint32_t v, int mb) { uint32_t e = v >> mb & 31, m = v & ((1u << mb) - 1); union { uint32_t u; float f; } r; if (e == 31) r.u = 0x7F800000u | m << (23 - mb); else if (e) r.u = (e + 112) << 23 | m << (23 - mb); else r.f = (float)m / (float)(1 << mb) * 6.103515625e-05f; return r.f; }
static void un_px(const uint8_t *p, uint32_t f, uint32_t t, int ent, float o[4], int32_t e[4])          /* un pixel de los de la pagina: o normalizado, e enteros */
{
    int c = 0; int32_t v[4] = { 0, 0, 0, 1 }; o[0] = o[1] = o[2] = 0; o[3] = 1; const int n = f == 0x1908 || f == 0x8D99 || f == 0x8C42 ? 4 : f == 0x1907 || f == 0x8D98 || f == 0x8C40 ? 3 : f == 0x190A || f == 0x8227 || f == 0x8228 ? 2 : 1; uint32_t u = 0;
    if (t == 0x8363) { uint16_t s; memcpy(&s, p, 2); o[0] = (float)(s >> 11) / 31.f; o[1] = (float)(s >> 5 & 63) / 63.f; o[2] = (float)(s & 31) / 31.f; return; } if (t == 0x8033) { uint16_t s; memcpy(&s, p, 2); for (c = 0; c < 4; c++) o[c] = (float)(s >> (12 - 4 * c) & 15) / 15.f; return; }
    if (t == 0x8034) { uint16_t s; memcpy(&s, p, 2); for (c = 0; c < 3; c++) o[c] = (float)(s >> (11 - 5 * c) & 31) / 31.f; o[3] = (float)(s & 1); return; } if (t == 0x8368) { memcpy(&u, p, 4); for (c = 0; c < 4; c++) { v[c] = (int32_t)(c < 3 ? u >> (10 * c) & 1023 : u >> 30); o[c] = (float)v[c] / (c < 3 ? 1023.f : 3.f); e[c] = v[c]; } return; }
    if (t == 0x8C3B) { memcpy(&u, p, 4); o[0] = f11(u & 2047, 6); o[1] = f11(u >> 11 & 2047, 6); o[2] = f11(u >> 22, 5); return; } if (t == 0x8C3E) { memcpy(&u, p, 4); union { uint32_t u; float f; } k; k.u = ((u >> 27) + 127 - 15 - 9) << 23; for (c = 0; c < 3; c++) o[c] = (float)(u >> (9 * c) & 511) * k.f; return; }
    for (c = 0; c < n; c++) switch (t) { case 0x1401: v[c] = p[c]; o[c] = (float)p[c] * (1.f / 255); break; case 0x1400: v[c] = (int8_t)p[c]; o[c] = v[c] < -127 ? -1 : (float)v[c] / 127.f; break; case 0x1403: { uint16_t s; memcpy(&s, p + c * 2, 2); v[c] = s; o[c] = (float)s / 65535.f; break; } case 0x1402: { int16_t s; memcpy(&s, p + c * 2, 2); v[c] = s; o[c] = (float)s / 32767.f; break; }
        case 0x1405: case 0x1404: memcpy(&v[c], p + c * 4, 4); o[c] = (float)((double)(uint32_t)v[c] / 4294967295.0); break; case 0x1406: memcpy(&o[c], p + c * 4, 4); break; case 0x140B: case 0x8D61: { uint16_t s; memcpy(&s, p + c * 2, 2); o[c] = gl_hf(s); break; } }
    if (f == 0x1909) { o[1] = o[2] = o[0]; } else if (f == 0x1906) { o[3] = o[0]; o[0] = 0; } else if (f == 0x190A) { o[3] = o[1]; o[1] = o[2] = o[0]; } if (n < 4 && !ent) { } for (c = 0; c < 4; c++) e[c] = v[c];
}
static void mete(struct glimg *m, size_t k, const float o[4], const int32_t e[4])
{
    if (m->sf == SF_PROF) return;
    if (m->sf == SF_RGBA8) { uint32_t v = 0; for (int c = 0; c < 4; c++) { float x = o[c]; x = x > 0 ? x < 1 ? x : 1 : 0; v |= (uint32_t)(x * 255.f + .5f) << (8 * c); } if (!(m->can & 8)) v |= 0xFF000000u; if (m->can == 1) v &= 0xFF0000FFu; else if (m->can == 3) v &= 0xFF00FFFFu; ((uint32_t *)m->px)[k] = v; return; }
    if (m->sf == SF_I32) { int32_t *p = (int32_t *)m->px + k * 4; for (int c = 0; c < 4; c++) p[c] = m->can >> c & 1 ? e[c] : c == 3; return; }
    float *p = (float *)m->px + k * 4; const int medio = m->ifmt == 0x881A || m->ifmt == 0x881B || m->ifmt == 0x822D || m->ifmt == 0x822F; for (int c = 0; c < 4; c++) p[c] = m->can >> c & 1 ? medio ? gl_hf(gl_fh(o[c])) : o[c] : c == 3;
}
int gl_sube(struct gl *g, struct glimg *m, int x, int y, int z, int w, int h, int d, uint32_t f, uint32_t t, const uint8_t *px, uint32_t n)
{
    const int bp = fmt_bytes(f, t); if (!bp || w < 0 || h < 0) return E_ENUM; if (!w || !h || !d) return 0; const uint64_t fila = ((uint64_t)(g->url ? g->url : w) * (uint64_t)bp + (uint64_t)g->upa - 1) / (uint64_t)g->upa * (uint64_t)g->upa, plano = fila * (uint64_t)(g->uih && m->d >= 1 ? g->uih : h), ini = (uint64_t)g->usi * plano + (uint64_t)g->usr * fila + (uint64_t)g->usp * (uint64_t)bp;
    if (ini + (uint64_t)(d - 1) * plano + (uint64_t)(h - 1) * fila + (uint64_t)w * (uint64_t)bp > n) return E_OPER; const int flip = g->flip, pre = g->uprem && (f == F_RGBA || f == 0x190A) && m->sf != SF_I32;
    for (int k = 0; k < d; k++) for (int j = 0; j < h; j++) {
        const uint8_t *s = px + ini + (uint64_t)k * plano + (uint64_t)j * fila; size_t q = img_ix(m, x, y + (flip ? h - 1 - j : j), z + k);
        if (m->sf == SF_PROF) { for (int i = 0; i < w; i++, s += bp, q++) { float v = 0; uint32_t u = 0; if (t == 0x1403) { uint16_t c; memcpy(&c, s, 2); v = (float)c / 65535.f; } else if (t == 0x1405) { memcpy(&u, s, 4); v = (float)((double)u / 4294967295.0); } else if (t == 0x84FA) { memcpy(&u, s, 4); v = (float)(u >> 8) / 16777215.f; if (m->st) m->st[q] = (uint8_t)u; } else { memcpy(&v, s, 4); if (t == 0x8DAD) { memcpy(&u, s + 4, 4); if (m->st) m->st[q] = (uint8_t)u; } v = v > 0 ? v < 1 ? v : 1 : 0; } if (m->hayp) ((float *)m->px)[q] = v; } continue; }
        if (m->sf == SF_RGBA8 && t == 0x1401 && (f == F_RGBA || f == 0x8C42) && (m->can & 15) == 15 && !pre) { memcpy((uint32_t *)m->px + q, s, (size_t)w * 4); continue; }
        if (m->sf == SF_RGBA8 && t == 0x1401 && (f == F_RGB || f == 0x8C40) && m->can == 7) { uint32_t *o = (uint32_t *)m->px + q; for (int i = 0; i < w; i++, s += 3) o[i] = s[0] | (uint32_t)s[1] << 8 | (uint32_t)s[2] << 16 | 0xFF000000u; continue; }
        for (int i = 0; i < w; i++, s += bp, q++) { float o[4]; int32_t e[4] = { 0, 0, 0, 1 }; un_px(s, f, t, m->sf == SF_I32, o, e); if (pre) { o[0] *= o[3]; o[1] *= o[3]; o[2] *= o[3]; } mete(m, q, o, e); }
    }
    return 0;
}
void gl_sube_argb(struct gl *g, struct glimg *m, int x, int y, int z, const uint32_t *px, int pw, int sx, int sy, int w, int h, uint32_t f, uint32_t t)
{
    for (int j = 0; j < h; j++) {
        const uint32_t *s = px + (size_t)(sy + j) * (size_t)pw + sx; size_t q = img_ix(m, x, y + (g->flip ? h - 1 - j : j), z);
        for (int i = 0; i < w; i++, q++) {
            uint32_t v = s[i], a = v >> 24, r = v >> 16 & 255, b = v & 255, c = v >> 8 & 255; if (g->uprem && a < 255) { r = (r * a + 127) / 255; c = (c * a + 127) / 255; b = (b * a + 127) / 255; }
            if (m->sf == SF_RGBA8 && (m->can & 7) == 7 && f != 0x1909 && f != 0x190A && t == 0x1401) { ((uint32_t *)m->px)[q] = r | c << 8 | b << 16 | (m->can & 8 ? a : 255u) << 24; continue; }
            float o[4] = { (float)r / 255.f, (float)c / 255.f, (float)b / 255.f, (float)a / 255.f }; int32_t e[4] = { (int32_t)r, (int32_t)c, (int32_t)b, (int32_t)a }; if (f == 0x1909 || f == 0x190A) o[1] = o[2] = o[0]; if (f == 0x1909) o[3] = 1; if (f == 0x1906) o[0] = o[1] = o[2] = 0;
            if (t == 0x8363) { o[0] = (float)(int)(o[0] * 31 + .5f) / 31; o[1] = (float)(int)(o[1] * 63 + .5f) / 63; o[2] = (float)(int)(o[2] * 31 + .5f) / 31; } else if (t == 0x8033) for (int k = 0; k < 4; k++) o[k] = (float)(int)(o[k] * 15 + .5f) / 15; else if (t == 0x8034) { for (int k = 0; k < 3; k++) o[k] = (float)(int)(o[k] * 31 + .5f) / 31; o[3] = o[3] >= .5f; }
            mete(m, q, o, e);
        }
    }
}
/* ------------------------------------------------------------ texturas completas y mipmaps */
int tex_completa(const struct gl *g, const struct gltex *t, const struct glsam *s)
{
    const int nc = t->dest == 0x8513 ? 6 : 1; int b = t->inmut && t->base >= t->niveles ? t->niveles - 1 : t->base; if (b >= GL_NIV || (!t->inmut && t->base > t->maxn)) return 0; const struct glimg *m = &t->im[0][b]; if (!m->w || !m->h || !m->d || (!m->px && !m->st)) return 0;
    const int mip = s->minf >= 0x2700, filtra = s->magf != 0x2600 || (s->minf != 0x2600 && s->minf != 0x2700); if (nc == 6) { if (m->w != m->h) return 0; for (int c = 1; c < 6; c++) { const struct glimg *q = &t->im[c][b]; if (q->w != m->w || q->h != m->h || q->ifmt != m->ifmt) return 0; } }
    if (filtra && (m->sf == SF_I32 || (m->sf == SF_PROF && !s->cmpm && g->v2))) return 0; if (filtra && m->sf == SF_F32 && (m->ifmt == 0x8814 || m->ifmt == 0x8815 || m->ifmt == 0x822E || m->ifmt == 0x8230) && !(g->ext & (1u << 8))) return 0; if (filtra && !g->v2 && (m->ifmt == 0x881A || m->ifmt == 0x881B) && !(g->ext & 1u << 17)) return 0;
    if (!g->v2 && ((m->w & (m->w - 1)) || (m->h & (m->h - 1)))) { if (mip || s->ws != 0x812F || s->wt != 0x812F) return 0; }
    if (mip) { int w = m->w, h = m->h, d = m->d; for (int l = b + 1; w > 1 || h > 1 || (t->dest == 0x806F && d > 1); l++) { if (l > t->maxn || (t->inmut && l >= t->niveles)) break; if (l >= GL_NIV) return 0; w = w > 1 ? w >> 1 : 1; h = h > 1 ? h >> 1 : 1; if (t->dest == 0x806F) d = d > 1 ? d >> 1 : 1; for (int c = 0; c < nc; c++) { const struct glimg *q = &t->im[c][l]; if (q->w != w || q->h != h || q->d != d || q->ifmt != m->ifmt) return 0; } } }
    return 1;
}
void gl_mipmap(struct gl *g, struct gltex *t)
{
    const int nc = t->dest == 0x8513 ? 6 : 1, b = t->base; for (int c = 0; c < nc; c++) for (int l = b + 1; l < GL_NIV && l <= t->maxn; l++) {
        const struct glimg *a = &t->im[c][l - 1]; if (a->w <= 1 && a->h <= 1 && (t->dest != 0x806F || a->d <= 1)) break; const int w = a->w > 1 ? a->w >> 1 : 1, h = a->h > 1 ? a->h >> 1 : 1, d = t->dest == 0x806F ? a->d > 1 ? a->d >> 1 : 1 : a->d; struct glimg *m = &t->im[c][l]; if (!img_pon(g, m, w, h, d, 1, a->ifmt)) { gl_error(g, E_MEM); return; }
        const int dx = a->w > 1, dy = a->h > 1, dz = t->dest == 0x806F && a->d > 1;
        for (int z = 0; z < d; z++) for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            const size_t q = img_ix(m, x, y, z); const int X = x << dx, Y = y << dy, Z = z << dz;
            if (m->sf == SF_RGBA8 && !m->srgb && !dz) { const uint32_t *p = (const uint32_t *)a->px + img_ix(a, 0, Y, Z), *r = (const uint32_t *)a->px + img_ix(a, 0, Y + dy, Z); const uint32_t A = p[X], B = p[X + dx], C = r[X], D = r[X + dx]; const uint32_t lo = (A & 0xFF00FF) + (B & 0xFF00FF) + (C & 0xFF00FF) + (D & 0xFF00FF) + 0x20002, hi = (A >> 8 & 0xFF00FF) + (B >> 8 & 0xFF00FF) + (C >> 8 & 0xFF00FF) + (D >> 8 & 0xFF00FF) + 0x20002; ((uint32_t *)m->px)[q] = (lo >> 2 & 0xFF00FF) | (hi << 6 & 0xFF00FF00u); continue; }
            float s[4] = { 0 }; for (int k = 0; k < 8; k++) { float o[4]; resuelve(a, Z + (k >> 2) * dz, X + (k & 1) * dx, Y + (k >> 1 & 1) * dy, o); for (int i = 0; i < 4; i++) s[i] += o[i] * .125f; }
            if (m->srgb) ((uint32_t *)m->px)[q] = lin_srgb(s[0]) | lin_srgb(s[1]) << 8 | lin_srgb(s[2]) << 16 | (uint32_t)(s[3] * 255 + .5f) << 24; else { int32_t e[4] = { 0 }; mete(m, q, s, e); }
        }
    }
}
/* ------------------------------------------------------------ destinos */
struct glimg *at_img(struct glat *a)
{
    struct glimg *m = a->t ? &a->t->im[a->cara][a->nivel] : a->r ? &a->r->im : 0; return m && m->w && (m->px || m->st) ? m : 0;
}
struct glimg *fb_col(struct gl *g, struct glfb *f, int i)
{
    if (!f) return i == 0 && g->draw0 ? &g->bc : 0; if (f->draw[i] != 0x8CE0u + (uint32_t)i) return 0;
    struct glimg *m = at_img(&f->col[i]); if (m && f->col[i].t && f->col[i].capa && m->d > 1) { static struct glimg c[GL_COL]; c[i] = *m; const size_t k = (size_t)f->col[i].capa * (size_t)m->w * (size_t)m->h; if (f->col[i].capa >= m->d) return 0; c[i].px = (uint8_t *)m->px + k * (m->sf == SF_RGBA8 ? 4 : 16); c[i].d = 1; return &c[i]; } return m;
}
struct glimg *fb_prof(struct gl *g, struct glfb *f, int pl)
{
    if (!f) return (pl ? g->plan : g->prof) ? &g->bp : 0; struct glat *a = !g->v2 && (f->ds.t || f->ds.r) ? &f->ds : pl ? &f->plan : &f->prof; struct glimg *m = at_img(a); if (!m || (pl ? !m->hays : !m->hayp)) return 0;
    if (a->t && a->capa && m->d > 1) { static struct glimg c[2]; if (a->capa >= m->d) return 0; c[pl] = *m; const size_t k = (size_t)a->capa * (size_t)m->w * (size_t)m->h; if (m->px) c[pl].px = (float *)m->px + k; if (m->st) c[pl].st = m->st + k; c[pl].d = 1; return &c[pl]; } return m;
}
static int pintable(const struct gl *g, const struct glimg *m)
{
    if (m->sf == SF_RGBA8) { if (m->srgb && !(m->can & 8)) return 0; switch (m->ifmt) { case 0x1909: case 0x1906: case 0x190A: return 0; } return 1; } if (m->sf == SF_I32) return m->can != 7 || 0;
    if (m->sf == SF_F32) { if (m->ifmt == 0x8059) return 1; if (m->ifmt >= 0x8F94 && m->ifmt <= 0x8F97) return 0; if (m->ifmt == 0x8C3D || m->ifmt == 0x8815 || m->ifmt == 0x881B) return 0; if (m->uns & 8) return 0; return (g->ext & (1u << 9)) != 0 || ((g->ext & (1u << 10)) != 0 && (m->ifmt == 0x881A || m->ifmt == 0x822D || m->ifmt == 0x822F)); } return 0;
}
uint32_t fb_estado(struct gl *g, struct glfb *f)
{
    if (!f) return 0x8CD5; int hay = 0, w = 0, h = 0, ms = 0;
    for (int i = 0; i < GL_COL + 3; i++) {
        struct glat *a = i < GL_COL ? &f->col[i] : i == GL_COL ? &f->prof : i == GL_COL + 1 ? &f->plan : &f->ds; if (!a->t && !a->r) continue; struct glimg *m = at_img(a); if (!m) return 0x8CD6; if (a->t && a->capa >= m->d) return 0x8CD6; if (i < GL_COL ? !pintable(g, m) : i == GL_COL ? !m->hayp : !m->hays) return 0x8CD6; if (!g->v2 && i >= GL_COL && (i == GL_COL + 2) != (m->hayp && m->hays)) return 0x8CD6;
        if (!hay) { w = m->w; h = m->h; ms = m->ms; } else { if (!g->v2 && (w != m->w || h != m->h)) return 0x8CD9; if (ms != m->ms) return 0x8D56; } hay = 1;
    }
    if (hay) for (int i = 0; i < GL_COL; i++) for (int k = i + 1; k < GL_COL; k++) { const struct glat *a = &f->col[i], *b = &f->col[k]; if ((a->t && a->t == b->t && a->cara == b->cara && a->nivel == b->nivel && a->capa == b->capa) || (a->r && a->r == b->r)) return 0x8CDD; }
    if (!hay) return 0x8CD7; if (!g->v2) { if (((f->prof.t || f->prof.r) != 0) + ((f->plan.t || f->plan.r) != 0) + ((f->ds.t || f->ds.r) != 0) > 1) return 0x8CDD; } else if ((f->prof.t || f->prof.r) && (f->plan.t || f->plan.r) && (f->prof.t != f->plan.t || f->prof.r != f->plan.r)) return 0x8CDD; return 0x8CD5;
}
static int corta(struct gl *g, const struct glimg *m, int *q) { q[0] = q[1] = 0; q[2] = m->w; q[3] = m->h; if (g->c_sc) { int64_t a = (int64_t)g->sc[0] + g->sc[2], b = (int64_t)g->sc[1] + g->sc[3]; if (g->sc[0] > 0) q[0] = g->sc[0]; if (g->sc[1] > 0) q[1] = g->sc[1]; if (a < q[2]) q[2] = a < 0 ? 0 : (int)a; if (b < q[3]) q[3] = b < 0 ? 0 : (int)b; } return q[0] < q[2] && q[1] < q[3]; }
void gl_borra(struct gl *g, uint32_t bits, int cual, const float *f, const int32_t *e, float z, int s)      /* cual -1: todos los colores */
{
    int q[4]; if (bits & 0x4000) for (int i = 0; i < GL_COL; i++) {
        if (cual >= 0 && i != cual) continue; struct glimg *m = fb_col(g, g->fbd, i); if (!m || !corta(g, m, q)) continue; const uint8_t *c = g->cm[i]; uint32_t wm = 0; for (int k = 0; k < 4; k++) if (c[k] && (m->can >> k & 1)) wm |= 255u << (8 * k); if (!wm) continue;
        if (m->sf == SF_RGBA8) { uint32_t v = 0; if (!f) continue; for (int k = 0; k < 4; k++) { float x = f[k]; x = x > 0 ? x < 1 ? x : 1 : 0; v |= (m->srgb && k < 3 ? lin_srgb(x) : (uint32_t)(x * 255 + .5f)) << (8 * k); } for (int p = 0; p < m->ms; p++) for (int y = q[1]; y < q[3]; y++) { uint32_t *o = (uint32_t *)m->px + (size_t)p * (size_t)m->w * (size_t)m->h + img_ix(m, 0, y, 0); if (wm == ~0u) for (int x = q[0]; x < q[2]; x++) o[x] = v; else for (int x = q[0]; x < q[2]; x++) o[x] = (o[x] & ~wm) | (v & wm); } }
        else { uint32_t v[4]; if (m->sf == SF_I32) { if (!e) continue; memcpy(v, e, 16); } else { if (!f) continue; memcpy(v, f, 16); } for (int p = 0; p < m->ms; p++) for (int y = q[1]; y < q[3]; y++) for (int x = q[0]; x < q[2]; x++) { uint32_t *o = (uint32_t *)m->px + ((size_t)p * (size_t)m->w * (size_t)m->h + img_ix(m, x, y, 0)) * 4; for (int k = 0; k < 4; k++) if (wm >> (8 * k) & 1) o[k] = v[k]; } }
    }
    if (bits & 0x100 && g->zw) { struct glimg *m = fb_prof(g, g->fbd, 0); if (m && corta(g, m, q)) { z = z > 0 ? z < 1 ? z : 1 : 0; for (int p = 0; p < m->ms; p++) for (int y = q[1]; y < q[3]; y++) { float *o = (float *)m->px + (size_t)p * (size_t)m->w * (size_t)m->h + img_ix(m, 0, y, 0); for (int x = q[0]; x < q[2]; x++) o[x] = z; } } }
    if (bits & 0x400) { struct glimg *m = fb_prof(g, g->fbd, 1); const uint32_t wm = g->pl[0].wmk & 255; if (m && wm && corta(g, m, q)) for (int p = 0; p < m->ms; p++) for (int y = q[1]; y < q[3]; y++) { uint8_t *o = m->st + (size_t)p * (size_t)m->w * (size_t)m->h + img_ix(m, 0, y, 0); if (wm == 255) memset(o + q[0], s, (size_t)(q[2] - q[0])); else for (int x = q[0]; x < q[2]; x++) o[x] = (uint8_t)((o[x] & ~wm) | ((uint32_t)s & wm)); } }
    if (!g->fbd) g->sucio = 1;
}
static struct glimg *lectura(struct gl *g)
{
    if (!g->fbr) return g->read0 ? &g->bc : 0; if (g->fbr->read < 0x8CE0) return 0; const int i = (int)(g->fbr->read - 0x8CE0); if (i >= GL_COL) return 0; const uint32_t d = g->fbr->draw[i]; g->fbr->draw[i] = 0x8CE0u + (uint32_t)i; struct glimg *m = fb_col(g, g->fbr, i); g->fbr->draw[i] = d; return m;
}
static uint32_t mediap(const struct glimg *m, size_t k)                      /* las cuatro muestras de un punto de 8 bits */
{
    const uint32_t *p = (const uint32_t *)m->px; const size_t pl = (size_t)m->w * (size_t)m->h; if (m->ms == 1) return p[k]; const uint32_t a = p[k], b = p[k + pl], c = p[k + 2 * pl], d = p[k + 3 * pl]; if (a == b && a == c && a == d) return a;
    const uint32_t lo = (a & 0xFF00FF) + (b & 0xFF00FF) + (c & 0xFF00FF) + (d & 0xFF00FF) + 0x20002, hi = (a >> 8 & 0xFF00FF) + (b >> 8 & 0xFF00FF) + (c >> 8 & 0xFF00FF) + (d >> 8 & 0xFF00FF) + 0x20002; return (lo >> 2 & 0xFF00FF) | (hi << 6 & 0xFF00FF00u);
}
int gl_lee_float(struct gl *g) { const struct glimg *m = lectura(g); return m && m->sf == SF_F32; }
int gl_hay_lectura(struct gl *g) { return lectura(g) != 0; }
int gl_lee(struct gl *g, int x, int y, int w, int h, uint32_t f, uint32_t t, uint8_t *o, uint32_t n)
{
    struct glimg *m = lectura(g); if (!m) return E_OPER; const int bp = fmt_bytes(f, t); if (!bp) return E_ENUM; if (w < 0 || h < 0) return E_VALOR; if (f == 0x1902 || f == 0x84F9) return E_ENUM; if (!g->v2 && (f != 0x1908 || (m->sf == SF_RGBA8 && t != 0x1401))) return E_OPER; const int ent = f == 0x8D99 || f == 0x8D94 || f == 0x8228 || f == 0x8D98; if (ent != (m->sf == SF_I32)) return E_OPER; if (m->sf == SF_RGBA8 && (t == 0x1406 || t == 0x140B || t == 0x8D61) && 0) return E_OPER; if (m->sf == SF_F32 && t == 0x1401 && m->ifmt != 0x8059) return E_OPER; if (m->sf == SF_RGBA8 && t != 0x1401 && !(t == 0x8033 || t == 0x8034 || t == 0x8363)) return E_OPER; if (!w || !h) return 0;
    const uint64_t fila = ((uint64_t)(g->prl ? g->prl : w) * (uint64_t)bp + (uint64_t)g->ppa - 1) / (uint64_t)g->ppa * (uint64_t)g->ppa, ini = (uint64_t)g->psr * fila + (uint64_t)g->psp * (uint64_t)bp; if (ini + (uint64_t)(h - 1) * fila + (uint64_t)w * (uint64_t)bp > n) return E_OPER; const int nc = f == 0x1908 || f == 0x8D99 ? 4 : f == 0x1907 || f == 0x8D98 ? 3 : f == 0x8227 || f == 0x8228 ? 2 : 1;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        const int64_t X = (int64_t)x + i, Y = (int64_t)y + j; if (X < 0 || Y < 0 || X >= m->w || Y >= m->h) continue; uint8_t *d = o + ini + (uint64_t)j * fila + (uint64_t)i * (uint64_t)bp; const size_t k = img_ix(m, (int)X, (int)Y, 0);
        if (m->sf == SF_RGBA8) { uint32_t v = mediap(m, k); if (t == 0x1401) { if (nc == 4) memcpy(d, &v, 4); else for (int c = 0; c < nc; c++) d[c] = (uint8_t)(v >> (8 * (f == 0x1906 ? 3 : c))); } else { uint16_t s = t == 0x8033 ? (uint16_t)((v >> 4 & 15) << 12 | (v >> 12 & 15) << 8 | (v >> 20 & 15) << 4 | v >> 28) : t == 0x8034 ? (uint16_t)((v >> 3 & 31) << 11 | (v >> 11 & 31) << 6 | (v >> 19 & 31) << 1 | v >> 31) : (uint16_t)((v >> 3 & 31) << 11 | (v >> 10 & 63) << 5 | (v >> 19 & 31)); memcpy(d, &s, 2); } continue; }
        const float *s = (const float *)m->px + k * 4; if (m->sf == SF_I32) { for (int c = 0; c < nc; c++) { int32_t v; memcpy(&v, &s[c], 4); switch (t) { case 0x1401: case 0x1400: d[c] = (uint8_t)v; break; case 0x1402: case 0x1403: { uint16_t q = (uint16_t)v; memcpy(d + c * 2, &q, 2); break; } default: memcpy(d + c * 4, &v, 4); } } continue; }
        if (t == 0x8368) { uint32_t v = 0; for (int c = 0; c < 4; c++) v |= (uint32_t)(s[c] * (c < 3 ? 1023.f : 3.f) + .5f) << (10 * c); memcpy(d, &v, 4); } else if (t == 0x1406) memcpy(d, s, (size_t)nc * 4); else if (t == 0x1401) for (int c = 0; c < nc; c++) d[c] = (uint8_t)(s[c] > 0 ? s[c] < 1 ? s[c] * 255 + .5f : 255 : 0); else for (int c = 0; c < nc; c++) { uint16_t q = (uint16_t)gl_fh(s[c]); memcpy(d + c * 2, &q, 2); }
    }
    return 0;
}
void gl_copia_tex(struct gl *g, struct glimg *m, int dx, int dy, int dz, int x, int y, int w, int h)
{
    struct glimg *s = lectura(g); if (!s) return; for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { const int64_t X = (int64_t)x + i, Y = (int64_t)y + j; if (X < 0 || Y < 0 || X >= s->w || Y >= s->h) continue; const size_t k = img_ix(s, (int)X, (int)Y, 0), q = img_ix(m, dx + i, dy + j, dz); float o[4]; int32_t e[4] = { 0, 0, 0, 1 };
        if (s->sf == SF_RGBA8) { uint32_t v = mediap(s, k); for (int c = 0; c < 4; c++) o[c] = (float)(v >> (8 * c) & 255) / 255.f; } else { memcpy(o, (float *)s->px + k * 4, 16); memcpy(e, o, 16); } if (m->ifmt == 0x1909 || m->ifmt == 0x190A) o[1] = o[2] = o[0]; if (m->ifmt == 0x1906) o[0] = o[1] = o[2] = 0; mete(m, q, o, e); }
}
void gl_blit(struct gl *g, const int *S, const int *D, uint32_t bits, int lin)
{
    const int sw = S[2] - S[0], sh = S[3] - S[1], dw = D[2] - D[0], dh = D[3] - D[1]; if (!sw || !sh || !dw || !dh) return; const int x0 = dw > 0 ? D[0] : D[2], x1 = dw > 0 ? D[2] : D[0], y0 = dh > 0 ? D[1] : D[3], y1 = dh > 0 ? D[3] : D[1];
    for (int t = 0; t < 3; t++) {
        if (!(bits & (t == 0 ? 0x4000u : t == 1 ? 0x100u : 0x400u))) continue; struct glimg s0; { struct glimg *s = t ? fb_prof(g, g->fbr, t == 2) : lectura(g); if (!s) continue; s0 = *s; } const struct glimg *s = &s0;
        for (int c = 0; c < (t ? 1 : GL_COL); c++) {
            struct glimg *m = t ? fb_prof(g, g->fbd, t == 2) : fb_col(g, g->fbd, c); int q[4]; if (!m || !corta(g, m, q)) continue; if (x0 > q[0]) q[0] = x0; if (x1 < q[2]) q[2] = x1; if (y0 > q[1]) q[1] = y0; if (y1 < q[3]) q[3] = y1;
            for (int y = q[1]; y < q[3]; y++) for (int x = q[0]; x < q[2]; x++) {
                const float fx = (float)S[0] + ((float)x + .5f - (float)D[0]) * (float)sw / (float)dw, fy = (float)S[1] + ((float)y + .5f - (float)D[1]) * (float)sh / (float)dh; if (fx < 0 || fy < 0) continue; const int X = (int)fx, Y = (int)fy; if (X >= s->w || Y >= s->h) continue; const size_t k = img_ix(s, X, Y, 0), o = img_ix(m, x, y, 0);
                for (int p = 0; p < m->ms; p++) { const size_t O = o + (size_t)p * (size_t)m->w * (size_t)m->h; if (t == 2) m->st[O] = s->st[k]; else if (t == 1) ((float *)m->px)[O] = ((float *)s->px)[k];
                    else if (s->sf == SF_RGBA8 && m->sf == SF_RGBA8 && s->srgb == m->srgb && !(lin && (sw != dw || sh != dh))) { uint32_t v = mediap(s, k); if (!(m->can & 8)) v |= 0xFF000000u; if (!(s->can & 8)) v |= 0xFF000000u; ((uint32_t *)m->px)[O] = v; }
                    else if (m->sf == SF_I32 || s->sf == SF_I32) memcpy((float *)m->px + O * 4, (float *)s->px + k * 4, 16);
                    else { float r[4]; if (lin && s->ms == 1) { float u = fx - .5f, v = fy - .5f; if (u < 0) u = 0; if (v < 0) v = 0; int a = (int)u, b = (int)v, a1 = a + 1 < s->w ? a + 1 : a, b1 = b + 1 < s->h ? b + 1 : b; float A[4], B[4], C[4], E[4]; u -= (float)a; v -= (float)b; resuelve(s, 0, a, b, A); resuelve(s, 0, a1, b, B); resuelve(s, 0, a, b1, C); resuelve(s, 0, a1, b1, E); for (int i = 0; i < 4; i++) { float P = A[i] + (B[i] - A[i]) * u, Q = C[i] + (E[i] - C[i]) * u; r[i] = P + (Q - P) * v; } } else if (s->ms > 1) { for (int i = 0; i < 4; i++) r[i] = 0; for (int z = 0; z < s->ms; z++) { float A[4]; resuelve(s, 0, X, 0, A); struct glimg s1 = *s; s1.px = s->sf == SF_RGBA8 ? (void *)((uint32_t *)s->px + (size_t)z * (size_t)s->w * (size_t)s->h) : (void *)((float *)s->px + (size_t)z * (size_t)s->w * (size_t)s->h * 4); resuelve(&s1, 0, X, Y, A); for (int i = 0; i < 4; i++) r[i] += A[i] * .25f; } } else resuelve(s, 0, X, Y, r);
                        if (m->sf == SF_RGBA8 && m->srgb) ((uint32_t *)m->px)[O] = lin_srgb(r[0]) | lin_srgb(r[1]) << 8 | lin_srgb(r[2]) << 16 | (uint32_t)(r[3] * 255 + .5f) << 24; else { int32_t e[4] = { 0 }; mete(m, O, r, e); } } }
            }
        }
    }
    if (!g->fbd) g->sucio = 1;
}
/* ------------------------------------------------------------ programas */
int gl_al140(const struct sl_prog *P, struct sl_ty t, int *tam, int fila)
{
    int a; if (t.b == SB_STRUCT) { int o = 0; a = 16; for (int i = 0; i < P->st[t.s].nc; i++) { int s, k = gl_al140(P, P->st[t.s].c[i].t, &s, fila); o = (o + k - 1) / k * k + s; if (k > a) a = k; } *tam = (o + a - 1) / a * a; } else if (t.c > 1) { a = 16; *tam = 16 * (fila ? t.r : t.c); } else { a = t.r == 1 ? 4 : t.r == 2 ? 8 : 16; *tam = t.r * 4; }
    if (t.n) { a = 16; *tam = (*tam + 15) / 16 * 16 * t.n; } return a;
}
void prog_vacia(struct glprog *p) { for (int i = 0; i < 2; i++) { sl_libera(p->p[i]); p->p[i] = 0; } void *v[] = { p->u, p->a, p->uv[0], p->uv[1], p->vmap, p->vplano, p->bl, p->le }; for (unsigned i = 0; i < sizeof v / sizeof *v; i++) if (v[i]) kfree(v[i]); p->u = 0; p->a = 0; p->uv[0] = p->uv[1] = 0; p->vmap = 0; p->vplano = 0; p->bl = 0; p->le = 0; p->nu = p->na = p->nbl = p->nvar = 0; p->nle = 0; p->ligado = 0; }
static void dice(struct glprog *p, const char *a, const char *b, const char *c) { const char *v[3] = { a, b, c }; int n = (int)strlen(p->log); for (int i = 0; i < 3; i++) for (const char *s = v[i]; *s && n < 1020; ) p->log[n++] = *s++; p->log[n] = 0; }
static int ty_igual(const struct sl_prog *A, struct sl_ty a, const struct sl_prog *B, struct sl_ty b)
{
    if (a.b != b.b || a.c != b.c || a.r != b.r || a.n != b.n) return 0; if (a.b != SB_STRUCT) return 1; const struct sl_st *x = &A->st[a.s], *y = &B->st[b.s]; if (x->nc != y->nc) return 0; for (int i = 0; i < x->nc; i++) if (strcmp(x->c[i].nom, y->c[i].nom) || !ty_igual(A, x->c[i].t, B, y->c[i].t)) return 0; return 1;
}
static void pega(char *d, int max, const char *a, const char *b) { int n = 0; while (*a && n < max - 1) d[n++] = *a++; while (*b && n < max - 1) d[n++] = *b++; d[n] = 0; }
static void numero(char *b, int v) { char t[12]; int k = 0; do t[k++] = (char)('0' + v % 10); while (v /= 10); int n = 0; b[n++] = '['; while (k) b[n++] = t[--k]; b[n++] = ']'; b[n] = 0; }
static int hojas(struct glprog *p, const struct sl_prog *P, struct sl_ty t, const char *nom, int slot, int s, int bloque, int off, int fila, int paso2)      /* un uniforme por cada valor sencillo de una estructura */
{
    if (t.b == SB_STRUCT) {
        struct sl_ty e = t; e.n = 0; int z, ne = sl_tam(P, e); gl_al140(P, e, &z, fila); if (paso2 < 0) paso2 = 0;
        for (int k = 0; k < (t.n ? t.n : 1); k++) { char b[SL_NOM * 2], q[16]; if (t.n) { numero(q, k); pega(b, SL_NOM * 2, nom, q); } else pega(b, SL_NOM * 2, nom, ""); int o = 0; const struct sl_st *st = &P->st[t.s]; for (int i = 0; i < st->nc; i++) { char c[SL_NOM * 2]; pega(c, SL_NOM * 2, b, "."); char d[SL_NOM * 2]; pega(d, SL_NOM * 2, c, st->c[i].nom); int m, a = gl_al140(P, st->c[i].t, &m, fila); o = (o + a - 1) / a * a; if (!hojas(p, P, st->c[i].t, d, slot + k * ne + st->c[i].off, s, bloque, off + k * ((z + 15) / 16 * 16) + o, fila, 0)) return 0; o += m; } } return 1;
    }
    for (int i = 0; i < p->nu; i++) if (!strcmp(p->u[i].nom, nom)) { p->u[i].slot[s] = slot; return 1; }
    if (!(p->nu & 31)) { struct gluni *v = (struct gluni *)kmalloc(sizeof *v * (size_t)(p->nu + 32)); if (!v) return 0; if (p->u) { memcpy(v, p->u, sizeof *v * (size_t)p->nu); kfree(p->u); } p->u = v; }
    struct gluni *u = &p->u[p->nu++]; memset(u, 0, sizeof *u); pega(u->nom, SL_NOM * 2, nom, ""); u->t = t; u->slot[0] = u->slot[1] = -1; u->slot[s] = slot; u->tam = t.n ? t.n : 1; u->bloque = bloque; u->off = off; if (bloque >= 0) { int m; struct sl_ty e = t; e.n = 0; gl_al140(P, e, &m, fila); u->paso = t.n ? (m + 15) / 16 * 16 : 0; u->mpaso = t.c > 1 ? 16 : 0; u->fila = fila && t.c > 1; } return 1;
}
void gl_enlaza(struct gl *g, struct glprog *p)
{
    prog_vacia(p); p->log[0] = 0; p->rev++; for (int i = 0; i < 2; i++) { p->p[i] = p->sh[i] && p->sh[i]->p && !p->sh[i]->p->err ? p->sh[i]->p : 0; if (!p->sh[i]) { dice(p, i ? "missing fragment shader" : "missing vertex shader", "", ""); return; } if (!p->p[i]) { p->p[i] = 0; dice(p, i ? "fragment shader not compiled" : "vertex shader not compiled", "", ""); return; } p->p[i]->refs++; }
    const struct sl_prog *V = p->p[0], *F = p->p[1]; if (V->version != F->version) { dice(p, "Versions of linked shaders have to match.", "", ""); return; }
    /* valores que pasan de uno a otro */
    p->nvar = F->tent; p->vmap = (int *)kmalloc(sizeof(int) * (size_t)(F->tent + 1)); p->vplano = (uint8_t *)kmalloc((size_t)F->tent + 1); if (!p->vmap || !p->vplano) { gl_error(g, E_MEM); return; } memset(p->vplano, 0, (size_t)F->tent + 1); for (int i = 0; i < F->tent; i++) p->vmap[i] = -1; if (F->tent > SL_MAXVAR - 4) { dice(p, "too many varyings", "", ""); return; }
    for (int i = 0; i < F->nent; i++) { const struct sl_var *q = &F->ent[i]; int k = -1; for (int j = 0; j < V->nsal; j++) if (!strcmp(V->sal[j].nom, q->nom)) k = j; if (k < 0) { if (q->usado) { dice(p, "FRAGMENT varying ", q->nom, " does not match any VERTEX varying"); return; } continue; } if (!ty_igual(V, V->sal[k].t, F, q->t) || V->sal[k].plano != q->plano) { dice(p, "Types of varying '", q->nom, "' differ between VERTEX and FRAGMENT shaders."); return; } for (int c = 0; c < q->tam; c++) { const uint16_t r = V->rs[V->sal[k].slot + c]; p->vmap[q->slot + c] = r == 0xFFFF ? -1 : r; p->vplano[q->slot + c] = (uint8_t)q->plano; } }
    /* uniformes */
    for (int s = 0; s < 2; s++) { const struct sl_prog *P = p->p[s]; p->uv[s] = (uint32_t *)kmalloc((size_t)(P->tuni + 4) * 4); if (!p->uv[s]) { gl_error(g, E_MEM); return; } memset(p->uv[s], 0, (size_t)(P->tuni + 4) * 4);
        for (int i = 0; i < P->nuni; i++) { const struct sl_var *u = &P->uni[i]; for (int j = 0; s && j < V->nuni; j++) if (!strcmp(V->uni[j].nom, u->nom) && !ty_igual(V, V->uni[j].t, P, u->t)) { dice(p, "Types of uniform '", u->nom, "' differ between VERTEX and FRAGMENT shaders."); return; } if (u->usado && strcmp(u->nom, "gl_DepthRange") && !hojas(p, P, u->t, u->nom, u->slot, s, -1, 0, 0, 0)) { gl_error(g, E_MEM); return; } } }
    /* bloques: cada elemento de una lista es uno */
    { int n = 0; for (int s = 0; s < 2; s++) for (int i = 0; i < p->p[s]->nbl; i++) n += p->p[s]->bl[i].n ? p->p[s]->bl[i].n : 1; if (n) { p->bl = kmalloc(sizeof *p->bl * (size_t)n); if (!p->bl) { gl_error(g, E_MEM); return; } }
      for (int s = 0; s < 2; s++) for (int i = 0; i < p->p[s]->nbl; i++) { const struct sl_prog *P = p->p[s]; const struct sl_bloque *b = &P->bl[i]; for (int e = 0; e < (b->n ? b->n : 1); e++) { char nm[80], q[16]; numero(q, e); pega(nm, 64, b->nom, b->n ? q : ""); int k = 0; while (k < p->nbl && strcmp(p->bl[k].nom, nm)) k++; if (k == p->nbl) { memset(&p->bl[k], 0, sizeof p->bl[k]); memcpy(p->bl[k].nom, nm, 64); p->bl[k].tam = b->tam; p->bl[k].ref[0] = p->bl[k].ref[1] = -1; p->nbl++; if (!e) for (int m = 0; m < b->nm; m++) { const struct sl_miembro *M = &P->mb[b->m0 + m]; char x[SL_NOM * 2], y[SL_NOM * 2]; if (b->inst[0]) { pega(y, SL_NOM * 2, b->nom, "."); pega(x, SL_NOM * 2, y, M->nom); } else pega(x, SL_NOM * 2, M->nom, ""); if (!hojas(p, P, M->t, x, M->slot, s, k, M->off, M->fila, 0)) return; } } else if (p->bl[k].tam != b->tam) { dice(p, "Interface blocks '", b->nom, "' differ between VERTEX and FRAGMENT shaders."); return; } p->bl[k].ref[s] = i | e << 16; } } }
    /* atributos: primero los que tienen sitio pedido */
    uint32_t oc = 0; if (V->nent) { p->a = (struct glatr *)kmalloc(sizeof *p->a * (size_t)V->nent); if (!p->a) { gl_error(g, E_MEM); return; } } int nle = 0; for (int i = 0; i < V->nent; i++) if (V->ent[i].usado) { struct glatr *a = &p->a[p->na++]; memset(a, 0, sizeof *a); memcpy(a->nom, V->ent[i].nom, SL_NOM); a->t = V->ent[i].t; a->slot = V->ent[i].slot; a->tam = V->ent[i].tam; a->loc = V->ent[i].loc; if (a->loc < 0) for (int k = 0; k < p->npide; k++) if (!strcmp(p->pide[k].nom, a->nom)) a->loc = p->pide[k].loc; nle += a->tam; }
    for (int i = 0; i < p->na; i++) if (p->a[i].loc >= 0) { uint32_t m = ((1u << p->a[i].t.c) - 1) << p->a[i].loc; if (p->a[i].loc + p->a[i].t.c > GL_ATR) { dice(p, "attribute location out of range: ", p->a[i].nom, ""); return; } if (oc & m) { dice(p, "Attribute '", p->a[i].nom, "' aliases an attribute location"); return; } oc |= m; }
    for (int i = 0; i < p->na; i++) if (p->a[i].loc < 0) { const int c = p->a[i].t.c; int l = 0; for (; l + c <= GL_ATR; l++) if (!(oc >> l & ((1u << c) - 1))) break; if (l + c > GL_ATR) { dice(p, "Too many attributes (", p->a[i].nom, ")"); return; } p->a[i].loc = l; oc |= ((1u << c) - 1) << l; }
    p->le = (struct gllig *)kmalloc(sizeof *p->le * (size_t)(V->nre + 1)); if (!p->le) { gl_error(g, E_MEM); return; } for (uint32_t i = 0; i < V->nre; i++) for (int k = 0; k < p->na; k++) { const int q = V->re[i].slot - p->a[k].slot; if (q >= 0 && q < p->a[k].tam) { struct gllig *l = &p->le[p->nle++]; l->reg = V->re[i].reg; l->loc = (uint8_t)(p->a[k].loc + q / p->a[k].t.r); l->c = (uint8_t)(q % p->a[k].t.r); l->b = p->a[k].t.b; } }
    for (int i = 0; i < p->ntfv; i++) { int k = -1; p->tfv[i].slot = -1; if (!strcmp(p->tfv[i].nom, "gl_Position")) { p->tfv[i].tam = 4; p->tfv[i].t = (struct sl_ty){ SB_FLOAT, 1, 4, 0, -1, 0 }; continue; } for (int j = 0; j < V->nsal; j++) if (!strcmp(V->sal[j].nom, p->tfv[i].nom)) k = j; if (k < 0) { dice(p, "Transform feedback varying ", p->tfv[i].nom, " does not exist in the vertex shader."); return; } p->tfv[i].slot = V->sal[k].slot; p->tfv[i].tam = V->sal[k].tam; p->tfv[i].t = V->sal[k].t; }
    p->ligado = 1;
}
/* ------------------------------------------------------------ el contexto */
int gl_tamano(struct gl *g, int w, int h)
{
    if (w < 1) w = 1; if (h < 1) h = 1; const int ms = g->aa ? 4 : 1; g->w = w; g->h = h; int ok = img_pon(g, &g->bc, w, h, 1, ms, g->alfa ? 0x8058 : 0x8051); if (ok && (g->prof || g->plan)) { ok = img_pon(g, &g->bp, w, h, 1, ms, 0x88F0); if (ok) { float *z = (float *)g->bp.px; for (size_t i = 0; i < (size_t)w * (size_t)h * (size_t)ms; i++) z[i] = 1; } } g->sucio = 1; g->limpio = 1; return ok;
}
static void estado0(struct gl *g)
{
    const int w = g->w, h = g->h;
    g->vao = &g->vao0; g->tf = &g->tf0; for (int i = 0; i < GL_ATR; i++) { g->atr[i][3] = 1; g->vao0.a[i].n = 4; g->vao0.a[i].tipo = 0x1406; g->atr_b[i] = SB_FLOAT; } g->vp[2] = g->sc[2] = w; g->vp[3] = g->sc[3] = h; g->df = 1; g->cd = 1; g->zw = 1; g->zf = 0x0201; memset(g->cm, 1, sizeof g->cm); g->cull = 0x0405; g->front = 0x0901; g->lw = 1; g->cov = 1; g->c_dit = 1; g->draw0 = g->read0 = 0x0405; g->hint = g->hder = 0x1100; g->upa = g->ppa = 4; g->ucs = 0x9244;
    for (int i = 0; i < 2; i++) { g->pl[i].fun = 0x0207; g->pl[i].mk = g->pl[i].wmk = ~0u; g->pl[i].f = g->pl[i].zf = g->pl[i].zp = 0x1E00; } for (int i = 0; i < GL_COL; i++) for (int k = 0; k < 2; k++) { g->bs[i][k] = 1; g->be[i][k] = 0x8006; }
}
struct gl *gl_nuevo(int w, int h, int v2, int alfa, int prof, int plan, int aa)
{
    gl_tablas(); struct gl *g = (struct gl *)kmalloc(sizeof *g); if (!g) return 0; memset(g, 0, sizeof *g); g->v2 = v2; g->alfa = alfa; g->prof = prof; g->plan = plan; g->aa = aa; if (!gl_tamano(g, w, h)) { if (!aa) { gl_libera(g); return 0; } g->aa = 0; if (!gl_tamano(g, w, h)) { gl_libera(g); return 0; } }
    estado0(g); return g;
}
static void sin_objetos(struct gl *g, int vivos)      /* vivos: JavaScript aun los tiene: se quedan, sin contexto */
{
    while (g->objs) {
        struct glo *o = g->objs; g->objs = o->sig; switch (o->tipo) { case GO_BUF: if (((struct glbuf *)o)->d) kfree(((struct glbuf *)o)->d); break; case GO_TEX: for (int c = 0; c < 6; c++) for (int l = 0; l < GL_NIV; l++) img_quita(g, &((struct gltex *)o)->im[c][l]); break; case GO_RB: img_quita(g, &((struct glrb *)o)->im); break; case GO_SH: { struct glsh *s = (struct glsh *)o; if (s->src) kfree(s->src); sl_libera(s->p); break; }
            case GO_PROG: { struct glprog *p = (struct glprog *)o; prog_vacia(p); if (p->pide) kfree(p->pide); if (p->tfv) kfree(p->tfv); break; } } if (vivos) { o->g = 0; o->borrado = 1; o->sig = g->muertos; g->muertos = o; } else kfree(o);
    }
    if (!vivos) while (g->muertos) { struct glo *o = g->muertos; g->muertos = o->sig; kfree(o); }
}
void gl_reinicia(struct gl *g)                                              /* detras de restoreContext: como recien hecho */
{
    sin_objetos(g, 1); struct gl n; memset(&n, 0, sizeof n); n.v2 = g->v2; n.alfa = g->alfa; n.prof = g->prof; n.plan = g->plan; n.aa = g->aa; n.premul = g->premul; n.conserva = g->conserva; n.jo = g->jo; n.muertos = g->muertos; n.bc = g->bc; n.bp = g->bp; n.bytes = g->bytes; n.ej[0] = g->ej[0]; n.ej[1] = g->ej[1]; n.vb = g->vb; n.nvb = g->nvb; n.w = g->w; n.h = g->h; *g = n; gl_tamano(g, n.w, n.h); estado0(g);
}
void gl_libera(struct gl *g)
{
    sin_objetos(g, 0);
    img_quita(g, &g->bc); img_quita(g, &g->bp); for (int i = 0; i < 8; i++) if (g->ej[i].r) kfree(((void **)g->ej[i].r)[-1]); if (g->vb) kfree(g->vb); kfree(g);
}
void gl_presenta(struct gl *g, uint32_t *px, int w, int h)                   /* a la pantalla del canvas: ARGB sin premultiplicar, fila 0 arriba */
{
    const struct glimg *m = &g->bc; for (int y = 0; y < h && y < m->h; y++) { uint32_t *o = px + (size_t)y * (size_t)w; const size_t k = img_ix(m, 0, m->h - 1 - y, 0);
        for (int x = 0; x < w && x < m->w; x++) { uint32_t v = mediap(m, k + (size_t)x), a = v >> 24; if (!g->alfa || a == 255) { o[x] = 0xFF000000u | (v & 255) << 16 | (v & 0xFF00) | (v >> 16 & 255); continue; } if (!a) { o[x] = 0; if (!g->premul) continue; continue; } uint32_t r = v & 255, c = v >> 8 & 255, b = v >> 16 & 255; if (g->premul) { r = r * 255 / a; c = c * 255 / a; b = b * 255 / a; if (r > 255) r = 255; if (c > 255) c = 255; if (b > 255) b = 255; } o[x] = a << 24 | r << 16 | c << 8 | b; } }
}
