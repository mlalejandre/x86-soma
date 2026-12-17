/* SOMA_616_GRABACION_HD: el codificador H.264 en el anfitrion. Genera tramas de escritorio de mentira (degradados, rectangulos,
 * "texto", una ventana que se mueve, ruido en una zona), las codifica y escribe:
 *   <salida>.h264  el flujo (anexo B)        <salida>.yuv  lo que reconstruye el codificador (yuv420p, recortado)
 * tests/test_h264_616.py lo decodifica con ffmpeg y exige que salga exactamente igual. Uso: test_h264_616 salida w h qp tramas clave */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/core/h264_enc.h"
#include "../src/core/mp4_wr.h"

static FILE *fm;
static int m_pon(void *u, uint64_t off, const void *b, uint32_t n) { (void)u; fseek(fm, (long)off, SEEK_SET); return fwrite(b, 1, n, fm) == n ? 0 : -1; }
static uint32_t azar = 12345;
/* SOMA_869_GRABAR_NUCLEOS: reparte los cortes en 3 trozos y los hace al reves (en el nucleo, cada trozo va a un nucleo a la vez):
 * si un corte dependiera de otro, se veria aqui */
static void al_reves(void (*fn)(int, int, void *), void *arg, void *ctx) { (void)ctx; for (int i = 2; i >= 0; i--) fn(i, 3, arg); }
static uint32_t rnd(void) { azar = azar * 1103515245u + 12345u; return azar >> 8; }

static void pinta(uint32_t *p, uint32_t w, uint32_t h, int t)
{
    for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) {
        uint32_t r = (x * 255u) / w, g = (y * 255u) / h, b = 96;
        p[y * w + x] = (r << 16) | (g << 8) | b;
    }
    /* "texto": filas de puntos blancos y negros con bordes duros */
    for (uint32_t y = 20; y < h / 2 && y < 200; y++) for (uint32_t x = 10; x < w - 10; x++)
        if (((x / 3 + y / 7 * 13 + (x * y) % 11) % 5) < 2) p[y * w + x] = ((y / 9) % 2) ? 0x00FFFFFFu : 0x00101010u;
    /* una ventana que se mueve */
    uint32_t wx = (uint32_t)(30 + t * 7) % (w > 120 ? w - 100 : 1), wy = h / 2;
    for (uint32_t y = wy; y < wy + 60 && y < h; y++) for (uint32_t x = wx; x < wx + 90 && x < w; x++)
        p[y * w + x] = (y == wy || x == wx) ? 0x00E2E8F0u : 0x00203050u + (uint32_t)((x + y + t) & 15);
    /* ruido en una esquina (un video) */
    if (t % 3 == 0) for (uint32_t y = h - 40; y < h; y++) for (uint32_t x = w - 64; x < w; x++) p[y * w + x] = rnd() & 0x00FFFFFFu;
    /* colores saturados */
    for (uint32_t y = 4; y < 18 && y < h; y++) for (uint32_t x = 0; x < w; x++) p[y * w + x] = (x / 16) % 3 == 0 ? 0x00FF0000u : (x / 16) % 3 == 1 ? 0x0000FF00u : 0x000000FFu;
}

int main(int argc, char **argv)
{
    if (argc < 7) { fprintf(stderr, "uso: %s salida w h qp tramas clave\n", argv[0]); return 2; }
    uint32_t w = (uint32_t)atoi(argv[2]), h = (uint32_t)atoi(argv[3]), n = (uint32_t)atoi(argv[5]), cl = (uint32_t)atoi(argv[6]);
    int qp = atoi(argv[4]);
    void *mem = aligned_alloc(16, (h264e_tam(w, h) + 15) & ~15ull);
    struct h264e *e = h264e_init(mem, w, h, qp, cl);
    if (!e) { fprintf(stderr, "init\n"); return 1; }
    { const char *c = getenv("SOMA_H264_CORTES"); if (c && atoi(c) > 1) h264e_cortes(e, (uint32_t)atoi(c), al_reves, 0); }   /* SOMA_869 */
    uint32_t cap = h264e_max_trama(w, h); uint8_t *out = malloc(cap);
    uint32_t *img = malloc((size_t)w * h * 4);
    char nb[512]; snprintf(nb, sizeof nb, "%s.h264", argv[1]); FILE *fh = fopen(nb, "wb");
    snprintf(nb, sizeof nb, "%s.yuv", argv[1]); FILE *fy = fopen(nb, "wb");
    snprintf(nb, sizeof nb, "%s.%s", argv[1], argc > 7 ? "mov" : "mp4"); fm = fopen(nb, "w+b");
    uint8_t sps[64], pps[64]; uint32_t sn = h264e_sps(e, sps, sizeof sps), pn = h264e_pps(e, pps, sizeof pps);
    struct mp4w_cfg mc = { w, h, n, argc > 7 ? 48000u : 0u, argc > 7, sps, pps, sn, pn, m_pon, m_pon, 0, 0, 0, 0, 0, { 0, 0 } };   /* SOMA_640_GITHUB: con los campos del AAC (625) */
    struct mp4w M; void *im = malloc(mp4w_tam_indices(n, 64));
    if (mp4w_abre(&M, &mc, im, 64)) { fprintf(stderr, "mp4w_abre\n"); return 1; }
    uint8_t *out2 = malloc(cap); int16_t au[4800]; uint32_t fase = 0;
    double mse = 0; uint64_t tot = 0, bytes = 0; uint32_t cod_tot = 0, salt_tot = 0;
    for (uint32_t t = 0; t < n; t++) {
        pinta(img, w, h, t < n / 2 ? (int)t : (int)(n / 2));     /* la segunda mitad, quieta: todo saltado */
        int k = 0; int32_t r = h264e_trama(e, img, w, 0, 1, out, cap, &k);
        if (r < 0) { fprintf(stderr, "trama %u no cabe\n", t); return 1; }
        fwrite(out, 1, (size_t)r, fh); bytes += (uint64_t)r;
        {   /* lo mismo con longitudes (MP4): se reconvierte el anexo B (codigos de 4 bytes) */
            uint32_t q = 0, i = 0;
            while (i + 4 <= (uint32_t)r) {
                uint32_t j = i + 4; while (j + 4 <= (uint32_t)r && !(out[j] == 0 && out[j + 1] == 0 && out[j + 2] == 0 && out[j + 3] == 1)) j++;
                if (j + 4 > (uint32_t)r) j = (uint32_t)r;
                uint32_t l = j - i - 4; out2[q] = (uint8_t)(l >> 24); out2[q + 1] = (uint8_t)(l >> 16); out2[q + 2] = (uint8_t)(l >> 8); out2[q + 3] = (uint8_t)l;
                memcpy(out2 + q + 4, out + i + 4, l); q += l + 4; i = j;
            }
            if (mp4w_video(&M, out2, q, 0, k)) { fprintf(stderr, "mp4w_video\n"); return 1; }
            if (t) M.dur[t - 1] = 40 + (t % 3) * 10;        /* duraciones variables, como al grabar */
            if (argc > 7) { for (int z = 0; z < 2400; z++) { au[z] = (int16_t)(8000.0 * sin(fase * 2.0 * 3.14159265 * 440.0 / 48000.0)); fase++; } mp4w_audio(&M, au, 2400); }
        }
        uint32_t c, s; h264e_estad(e, &c, &s); cod_tot += c; salt_tot += s;
        const uint8_t *Y, *U, *V; uint32_t yw, yh; h264e_recon(e, &Y, &U, &V, &yw, &yh);
        for (uint32_t y = 0; y < h; y++) fwrite(Y + (size_t)y * yw, 1, w, fy);
        for (uint32_t y = 0; y < h / 2; y++) fwrite(U + (size_t)y * (yw / 2), 1, w / 2, fy);
        for (uint32_t y = 0; y < h / 2; y++) fwrite(V + (size_t)y * (yw / 2), 1, w / 2, fy);
        for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) {
            uint32_t c0 = img[y * w + x]; int r0 = (int)((c0 >> 16) & 255), g0 = (int)((c0 >> 8) & 255), b0 = (int)(c0 & 255);
            int yy = 16 + ((47 * r0 + 157 * g0 + 16 * b0 + 128) >> 8);
            double d = (double)yy - Y[(size_t)y * yw + x]; mse += d * d; tot++;
        }
    }
    fclose(fh); fclose(fy);
    if (mp4w_cierra(&M, 50)) { fprintf(stderr, "mp4w_cierra\n"); return 1; }
    fclose(fm);
    double psnr = 10.0 * log10(255.0 * 255.0 / (mse / (double)tot + 1e-9));
    printf("tramas %u, %llu bytes, PSNR luma %.2f dB, macrobloques codificados %u, saltados %u\n", n, (unsigned long long)bytes, psnr, cod_tot, salt_tot);
    return 0;
}
