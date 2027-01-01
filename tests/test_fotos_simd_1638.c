/* SOMA_1638_FOTOS_SIMD: escribe una huella por cada imagen de tests/datos/img_844 tal cual y estropeada de muchas maneras (y por cada trozo DEFLATE de sus PNG, cortado y
 * estropeado). Se compila dos veces, con los caminos rapidos y sin ellos (-DWJ_SIN_SIMD -DWZ_SIN_RAPIDO), y las dos salidas tienen que ser iguales: los mismos puntos, los mismos
 * errores (tests/test_fotos_simd_1638.py las compara). Con "banco FOTO...", los tiempos. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include "web_util.h"
#include "web_img.h"
#include "web_jpeg.h"
#include "web_inflate.h"
#include "jpeg.h"
void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) {}
static uint64_t sem; static uint32_t az(void) { sem ^= sem << 13; sem ^= sem >> 7; sem ^= sem << 17; return (uint32_t)(sem >> 16); }
static uint64_t suma(const void *p, size_t n) { const uint8_t *b = (const uint8_t *)p; uint64_t h = 1469598103934665603ull; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ull; return h; }
static uint8_t *lee(const char *r, uint32_t *n)
{
    FILE *f = fopen(r, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long l = ftell(f); rewind(f); uint8_t *b = (uint8_t *)malloc((size_t)l + 1); if (!b || fread(b, 1, (size_t)l, f) != (size_t)l) { fclose(f); free(b); return 0; }
    fclose(f); *n = (uint32_t)l; return b;
}
static void sale(const char *que, int rc, struct wimg *o) { printf("%s %d %dx%d %016llx\n", que, rc, rc ? 0 : o->w, rc ? 0 : o->h, rc ? 0ull : (unsigned long long)suma(o->px, (size_t)o->w * (size_t)o->h * 4)); wi_free(o); }
static void una(const uint8_t *d, uint32_t n, int png)
{
    uint8_t *c = (uint8_t *)malloc(n ? n : 1); if (!c) return;              /* justo: ASan ve si se lee un octeto de mas */
    memcpy(c, d, n); struct wimg o;
    memset(&o, 0, sizeof o); int r = wi_decode_local(c, n, &o); sale("foto", r, &o);
    if (!png) for (int s = 1; s <= 8; s *= 2) { memset(&o, 0, sizeof o); r = wj_decode(c, n, &o, s); sale("jpeg", r, &o); }
    if (!png) { struct jpeg_info i; if (jpeg_get_info(c, n, &i) == JPEG_OK && i.width < 700 && i.height < 700) { uint32_t *px = (uint32_t *)calloc((size_t)(i.width + 3) * i.height, 4); if (px) { r = jpeg_decode(c, n, px, i.width + 3, i.height, &i); printf("base %d %016llx\n", r, (unsigned long long)suma(px, (size_t)(i.width + 3) * i.height * 4)); free(px); } } }
    free(c);
}
static void hincha(const uint8_t *d, uint32_t n, uint32_t tope, int fmt)
{
    uint8_t *c = (uint8_t *)malloc(n ? n : 1); if (!c) return;
    memcpy(c, d, n); struct wb o; memset(&o, 0, sizeof o); int r = wz_inflate(c, n, fmt, &o, tope);
    printf("zlib %d %u %016llx\n", r, o.len, (unsigned long long)suma(o.p ? o.p : "", o.len)); wb_free(&o); free(c);
}
int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "banco")) {
        for (int i = 2; i < argc; i++) { uint32_t n; uint8_t *b = lee(argv[i], &n); double m = 1e9; if (!b) continue;
            for (int k = 0; k < 7; k++) { struct wimg o; memset(&o, 0, sizeof o); struct timespec t, u; clock_gettime(CLOCK_MONOTONIC, &t); wi_decode_local(b, n, &o); clock_gettime(CLOCK_MONOTONIC, &u); double v = (double)(u.tv_sec - t.tv_sec) * 1e3 + (double)(u.tv_nsec - t.tv_nsec) / 1e6; if (v < m) m = v; wi_free(&o); }
            printf("%s %.1f ms\n", argv[i], m); free(b); }
        return 0;
    }
    for (int i = 1; i < argc; i++) {
        uint32_t n; uint8_t *b = lee(argv[i], &n); if (!b) { printf("falta %s\n", argv[i]); return 1; }
        size_t l = strlen(argv[i]); int png = l > 4 && !strcmp(argv[i] + l - 4, ".png"), z = l > 2 && !strcmp(argv[i] + l - 2, ".z"); sem = 0x9E3779B97F4A7C15ull + (uint64_t)i * 7919u; printf("== %d\n", i);
        if (z) hincha(b, n, 0, 1); else una(b, n, png);
        uint8_t *c = (uint8_t *)malloc(n); if (!c) return 1;
        for (int k = 0; k < (z ? 110 : 46); k++) {
            memcpy(c, b, n); uint32_t m = n, q = az() % 5; if (q == 0) m = az() % n + 1;
            if (q) for (uint32_t j = 0, e = 1 + az() % (q == 1 ? 40 : 4); j < e; j++) { uint32_t p = az() % n; if (q == 4) c[p] ^= (uint8_t)(1u << (az() & 7)); else c[p] = (uint8_t)az(); }
            if (q == 3 && n > 40) c[20 + az() % (n < 600 ? n - 40 : 560)] = 0xFF;
            if (z) hincha(c, m, az() % 3 ? 0 : az() % 90000 + 1, 1); else una(c, m, png);
        }
        free(c); free(b);
    }
    return 0;
}
