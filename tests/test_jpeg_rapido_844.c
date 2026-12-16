/* SOMA_844_IMAGENES_RAPIDAS: el JPEG y el PNG mas rapidos tienen que dar exactamente los mismos pixeles que antes.
 * tests/datos/img_844/ tiene 36 imagenes pequenas (JPEG 4:4:4, 4:2:2, 4:2:0, progresivos, grises y CMYK de tamanos impares, y PNG con
 * los cinco filtros, RGBA, gris, gris+alfa y paleta) y huellas.txt la huella de los pixeles que daba el decodificador de antes del
 * 844 (cada JPEG a escala 1, 2, 4 y 8). Este programa decodifica todas con el de ahora y las compara.
 *   test_jpeg_rapido_844 [--tiempo fichero...]   (mide ms por imagen) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include "web_img.h"
#include "web_jpeg.h"
void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
static uint64_t us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u; }
uint64_t web_now_ms(void) { return us() / 1000; }
void web_yield(void) {}
static const char *DIRD = "tests/datos/img_844/";
static uint8_t *lee(const char *r, uint32_t *n)
{
    FILE *f = fopen(r, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long l = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = (uint8_t *)malloc((size_t)l); if (fread(b, 1, (size_t)l, f) != (size_t)l) { fclose(f); free(b); return 0; }
    fclose(f); *n = (uint32_t)l; return b;
}
static uint64_t huella(const uint8_t *b, uint32_t n, int png, int s, int *rc, int *w, int *h, uint64_t *usd)
{
    struct wimg o; memset(&o, 0, sizeof o);
    uint64_t t = us(); *rc = png ? wi_decode(b, n, &o) : wj_decode(b, n, &o, s); if (usd) *usd = us() - t;
    uint64_t hh = 1469598103934665603ull; *w = o.w; *h = o.h;
    if (*rc == 0) { for (size_t k = 0; k < (size_t)o.w * o.h; k++) { hh ^= o.px[k]; hh *= 1099511628211ull; } wi_free(&o); }
    return hh;
}
int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--tiempo")) {
        for (int i = 2; i < argc; i++) { uint32_t n; uint8_t *b = lee(argv[i], &n); if (!b) continue; int png = strstr(argv[i], ".png") != 0;
            for (int s = 1; s <= (png ? 1 : 8); s *= 2) { uint64_t m = ~0ull; int rc, w, h; for (int r = 0; r < 5; r++) { uint64_t u; huella(b, n, png, s, &rc, &w, &h, &u); if (u < m) m = u; } printf("%s s%d %dx%d %.2f ms\n", argv[i], s, w, h, m / 1000.0); }
            free(b); }
        return 0;
    }
    char ruta[300]; snprintf(ruta, sizeof ruta, "%shuellas.txt", DIRD);
    FILE *f = fopen(ruta, "r"); if (!f) { printf("FAIL: falta %s\n", ruta); return 1; }
    char nm[100], hx[40]; int s, rc0, w0, h0, total = 0, mal = 0;
    while (fscanf(f, "%99s s%d rc=%d %dx%d %39s", nm, &s, &rc0, &w0, &h0, hx) == 6) {
        snprintf(ruta, sizeof ruta, "%s%s", DIRD, nm); uint32_t n; uint8_t *b = lee(ruta, &n);
        if (!b) { printf("FAIL: falta %s\n", ruta); mal++; continue; }
        int rc, w, h; uint64_t hh = huella(b, n, strstr(nm, ".png") != 0, s, &rc, &w, &h, 0); free(b);
        char mio[40]; snprintf(mio, sizeof mio, "%016llx", (unsigned long long)hh);
        total++;
        if (rc != rc0 || w != w0 || h != h0 || (rc == 0 && strcmp(mio, hx))) { mal++; printf("FAIL %s escala %d: antes rc=%d %dx%d %s, ahora rc=%d %dx%d %s\n", nm, s, rc0, w0, h0, hx, rc, w, h, mio); }
    }
    fclose(f);
    if (mal || !total) { printf("test_jpeg_rapido_844: %d de %d distintas\n", mal, total); return 1; }
    printf("test_jpeg_rapido_844: %d decodificaciones con los mismos pixeles que antes\n", total);
    return 0;
}
