/* SOMA_625_AAC: el codificador AAC en el anfitrion (tests/test_aac_625.py lo comprueba con ffmpeg).
 *   test_aac_625 adts <entrada.raw> <salida.aac> <canales> <kbps>      PCM s16 a 48 kHz -> ADTS (con la trama de arranque)
 *   test_aac_625 mp4 <entrada.raw> <salida.mp4> <kbps> <segundos>      video H.264 de 160x96 a 25 fps + el audio (estereo) en AAC */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/core/aac_enc.h"
#include "../src/core/h264_enc.h"
#include "../src/core/mp4_wr.h"

static FILE *fm;
static int m_pon(void *u, uint64_t off, const void *b, uint32_t n) { (void)u; fseek(fm, (long)off, SEEK_SET); return fwrite(b, 1, n, fm) == n ? 0 : -1; }
static struct aac_enc E;
static int lee(FILE *f, int16_t *pcm, uint32_t ch) { size_t r = fread(pcm, 2 * ch, 1024, f); for (size_t i = r * ch; i < 1024 * ch; i++) pcm[i] = 0; return (int)r; }

int main(int argc, char **argv)
{
    if (argc < 6) { fprintf(stderr, "uso\n"); return 2; }
    FILE *fi = fopen(argv[2], "rb"); if (!fi) return 2;
    int16_t pcm[2048]; uint8_t out[AAC_MAX_BYTES];
    if (!strcmp(argv[1], "adts")) {
        uint32_t ch = (uint32_t)atoi(argv[4]), kbps = (uint32_t)atoi(argv[5]);
        if (aac_enc_abre(&E, 48000, ch, kbps)) { fprintf(stderr, "abre\n"); return 1; }
        FILE *fo = fopen(argv[3], "wb"); uint64_t tot = 0, n = 0; uint32_t maxb = 0;
        for (int fin = 0; fin < 2;) {
            if (lee(fi, pcm, ch) < 1024) fin++;
            uint32_t b = aac_enc_trama(&E, pcm, out, sizeof out);
            if (!b) { fprintf(stderr, "trama %llu no cabe\n", (unsigned long long)n); return 1; }
            uint32_t L = b + 7; uint8_t h[7] = { 0xFF, 0xF1, (uint8_t)((1 << 6) | (3 << 2) | (ch >> 2)), (uint8_t)(((ch & 3) << 6) | (L >> 11)), (uint8_t)(L >> 3), (uint8_t)(((L & 7) << 5) | 0x1F), 0xFC };
            fwrite(h, 1, 7, fo); fwrite(out, 1, b, fo); tot += b; n++; if (b > maxb) maxb = b;
        }
        fclose(fo); fclose(fi);
        printf("tramas %llu, %.1f kbps, trama mayor %u bytes\n", (unsigned long long)n, (double)tot * 8.0 * 48000.0 / 1024.0 / (double)n / 1000.0, maxb);
        return 0;
    }
    /* mp4 */
    uint32_t kbps = (uint32_t)atoi(argv[4]), seg = (uint32_t)atoi(argv[5]), w = 160, h = 96, nv = seg * 25;
    if (aac_enc_abre(&E, 48000, 2, kbps)) return 1;
    void *mem = aligned_alloc(16, (h264e_tam(w, h) + 15) & ~15ull);
    struct h264e *e = h264e_init(mem, w, h, 26, 25);
    uint32_t cap = h264e_max_trama(w, h); uint8_t *vo = malloc(cap), *vo2 = malloc(cap); uint32_t *img = malloc(w * h * 4);
    uint8_t sps[64], pps[64]; uint32_t sn = h264e_sps(e, sps, sizeof sps), pn = h264e_pps(e, pps, sizeof pps);
    fm = fopen(argv[3], "w+b");
    struct mp4w_cfg mc; memset(&mc, 0, sizeof mc);
    mc.w = w; mc.h = h; mc.max_tramas = nv; mc.arate = 48000; mc.sps = sps; mc.pps = pps; mc.sps_n = sn; mc.pps_n = pn; mc.pon = m_pon; mc.reescribe = m_pon;
    mc.aac = 1; mc.ach = 2; mc.aac_kbps = kbps; mc.retraso = 1024; aac_enc_asc(&E, mc.asc);
    uint32_t maxa = seg * 48 + 8; struct mp4w M; void *im = malloc(mp4w_tam_indices(nv, maxa));
    if (mp4w_abre(&M, &mc, im, maxa)) return 1;
    uint64_t a_hechas = 0;                              /* muestras de audio codificadas */
    for (uint32_t t = 0; t < nv; t++) {
        for (uint32_t i = 0; i < w * h; i++) img[i] = ((i % w) * 255 / w) << 16 | ((t * 9) & 255) << 8 | 80;
        int k = 0; int32_t r = h264e_trama(e, img, w, 0, 1, vo, cap, &k);
        uint32_t q = 0, i = 0;
        while (i + 4 <= (uint32_t)r) {
            uint32_t j = i + 4; while (j + 4 <= (uint32_t)r && !(vo[j] == 0 && vo[j + 1] == 0 && vo[j + 2] == 0 && vo[j + 3] == 1)) j++;
            if (j + 4 > (uint32_t)r) j = (uint32_t)r;
            uint32_t l = j - i - 4; vo2[q] = (uint8_t)(l >> 24); vo2[q + 1] = (uint8_t)(l >> 16); vo2[q + 2] = (uint8_t)(l >> 8); vo2[q + 3] = (uint8_t)l;
            memcpy(vo2 + q + 4, vo + i + 4, l); q += l + 4; i = j;
        }
        if (mp4w_video(&M, vo2, q, 40, k)) return 1;
        uint64_t hasta = (uint64_t)(t + 1) * 48000u / 25u + 1024u;   /* intercalado: el audio va un poco por delante */
        while (a_hechas < hasta) { lee(fi, pcm, 2); uint32_t b = aac_enc_trama(&E, pcm, out, sizeof out); if (!b || mp4w_audio_aac(&M, out, b)) return 1; a_hechas += 1024; }
    }
    if (mp4w_cierra(&M, 40)) { fprintf(stderr, "cierra\n"); return 1; }
    fclose(fm);
    printf("mp4: %u tramas de video, %u de audio\n", nv, M.nach);
    free(mem); free(vo); free(vo2); free(img); free(im); fclose(fi);
    return 0;
}
