/* SOMA_461_FORMATOS: herramienta del anfitrion para tests/test_arc_461.py: los descompresores por trozos (arc_lzma, arc_bz2, zstd por
 * bloques) con trozos de tamanos al azar, el estado copiado entre llamadas (como cuando viaja al servicio aislado) y la historia
 * recortada a la ventana; y con el estado estropeado a proposito (no debe romper nada: ASan).
 *   arc_dec_461 lzma1|lzma2 PROPS DIC ENTRADA SALIDA
 *   arc_dec_461 bz2 ENTRADA SALIDA
 *   arc_dec_461 zst ENTRADA SALIDA        (una o varias tramas zstd)
 *   arc_dec_461 estado lzma1|lzma2|bz2|zst ENTRADA [PROPS DIC] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arc_vdec.h"

static unsigned semilla = 461;
static unsigned rr(void) { semilla = semilla * 1103515245u + 12345u; return semilla >> 8; }
static uint8_t *lee(const char *f, size_t *n)
{
    FILE *x = fopen(f, "rb"); if (!x) { perror(f); exit(2); }
    fseek(x, 0, SEEK_END); *n = (size_t)ftell(x); rewind(x);
    uint8_t *b = malloc(*n + 1);
    if (fread(b, 1, *n, x) != *n) { perror(f); exit(2); }
    fclose(x); return b;
}
static void *T;

/* descomprime todo; devuelve 1 bien. W = ventana; tope = estropear el estado cada tanto (0 = no) */
static int corre(struct arc_vest *v0, uint32_t W, const uint8_t *c, size_t cn, FILE *out, int estropea)
{
    size_t CAP = (size_t)W + (4u << 20) + 64;
    uint8_t *buf = malloc(CAP);
    struct arc_vest *v = malloc(sizeof *v); memcpy(v, v0, sizeof *v);
    size_t ip = 0; uint32_t hist = 0, salida = 1 + rr() % (3u << 20);
    int r = 0, vueltas = 0;
    for (;;) {
        uint32_t minin = v->tipo == AV_BZ2 ? ABZ_MIN_IN : v->tipo == AV_ZSTD ? ZSTD_MIN_IN : ALZ_MIN_IN;
        uint32_t trozo = minin + rr() % 200000; if (ip + trozo > cn) trozo = (uint32_t)(cn - ip);
        int fin = ip + trozo >= cn;
        size_t cap = hist + salida; if (cap > CAP) cap = CAP;
        struct arc_vest *v2 = malloc(sizeof *v2); memcpy(v2, v, sizeof *v); free(v); v = v2;
        if (estropea && vueltas > 0 && rr() % 3 == 0) { uint8_t *e = (uint8_t *)&v->u; for (int k = 0; k < 1 + (int)(rr() % 4); k++) e[rr() % 700] = (uint8_t)rr(); }   /* (SOMA_462_RAR: el estado del descompresor, tras la cabecera comun) */
        uint32_t u, h;
        r = arc_vdec(v, buf, hist, (uint32_t)cap, c + ip, trozo, fin, &u, &h, T, AV_TRABAJO);
        if (u > trozo || h > cap - hist) { printf("se pasa: u=%u h=%u\n", u, h); exit(3); }
        if (out && h) fwrite(buf + hist, 1, h, out);
        ip += u;
        uint32_t tot = hist + h, keep = tot < W ? tot : W;
        memmove(buf, buf + tot - keep, keep); hist = keep;
        if (r != AV_SIGUE) break;
        if (!u && !h) {
            uint32_t nec = arc_vdec_necesita(v);
            if (nec > salida) { salida = nec; if ((size_t)W + salida > CAP) { CAP = (size_t)W + salida + 64; buf = realloc(buf, CAP); } continue; }
            if (estropea) break;
            printf("atasco\n"); r = -9; break;
        }
        if (++vueltas > 2000000) { r = -8; break; }
    }
    free(buf); free(v);
    return r;
}
static uint32_t zst_cabecera(const uint8_t *c, size_t cn, size_t *i, uint32_t *W)
{
    if (*i + 6 > cn || c[*i] != 0x28 || c[*i + 1] != 0xB5 || c[*i + 2] != 0x2F || c[*i + 3] != 0xFD) return 0;
    *i += 4; int fhd = c[(*i)++], fcs = fhd >> 6, single = (fhd >> 5) & 1, chk = (fhd >> 2) & 1;
    uint64_t w = 0;
    if (!single) { int wd = c[(*i)++]; uint64_t b = 1ull << (10 + (wd >> 3)); w = b + (b / 8) * (uint64_t)(wd & 7); }
    int fn = fcs == 0 ? (single ? 1 : 0) : fcs == 1 ? 2 : fcs == 2 ? 4 : 8; uint64_t fv = 0;
    for (int q = 0; q < fn; q++) fv |= (uint64_t)c[*i + q] << (8 * q);
    if (fcs == 1) fv += 256;
    *i += (size_t)fn;
    if (single) w = fv;
    if (w < 1024) w = 1024;
    *W = (uint32_t)w;
    return 1u + (uint32_t)chk;
}
int main(int argc, char **argv)
{
    T = malloc(AV_TRABAJO);
    if (argc >= 6 && (!strcmp(argv[1], "lzma1") || !strcmp(argv[1], "lzma2"))) {
        size_t cn; uint8_t *c = lee(argv[4], &cn);
        struct arc_vest v; arc_vdec_ini(&v, argv[1][4] == '1' ? AV_LZMA : AV_LZMA2, (uint32_t)atoi(argv[2]), (uint32_t)atol(argv[3]), ALZ_TAM_NO);
        FILE *o = fopen(argv[5], "wb");
        int r = corre(&v, (uint32_t)atol(argv[3]), c, cn, o, 0);
        fclose(o); free(c); free(T);
        printf("r=%d\n", r); return r == AV_FIN ? 0 : 1;
    }
    if (argc >= 4 && !strcmp(argv[1], "bz2")) {
        size_t cn; uint8_t *c = lee(argv[2], &cn);
        struct arc_vest v; arc_vdec_ini(&v, AV_BZ2, 0, 0, ALZ_TAM_NO);
        FILE *o = fopen(argv[3], "wb");
        int r = corre(&v, 0, c, cn, o, 0);
        fclose(o); free(c); free(T);
        printf("r=%d\n", r); return r == AV_FIN ? 0 : 1;
    }
    if (argc >= 4 && !strcmp(argv[1], "zst")) {
        size_t cn; uint8_t *c = lee(argv[2], &cn);
        FILE *o = fopen(argv[3], "wb");
        size_t i = 0; int r = AV_FIN;
        while (i < cn) {
            uint32_t W; uint32_t k = zst_cabecera(c, cn, &i, &W);
            if (!k) { r = -7; break; }
            struct arc_vest v; arc_vdec_ini(&v, AV_ZSTD, 0, W, ALZ_TAM_NO);
            /* el resto de la trama: se busca cuanto ocupa descomprimiendo con trozos al azar */
            size_t CAP = (size_t)W + (1u << 20); uint8_t *buf = malloc(CAP); uint32_t hist = 0;
            struct arc_vest *vv = malloc(sizeof *vv); memcpy(vv, &v, sizeof v);
            for (;;) {
                uint32_t trozo = ZSTD_MIN_IN + rr() % 100000; if (i + trozo > cn) trozo = (uint32_t)(cn - i);
                struct arc_vest *v2 = malloc(sizeof *v2); memcpy(v2, vv, sizeof *v2); free(vv); vv = v2;
                uint32_t u, h; r = arc_vdec(vv, buf, hist, (uint32_t)CAP, c + i, trozo, i + trozo >= cn, &u, &h, T, AV_TRABAJO);
                fwrite(buf + hist, 1, h, o); i += u;
                uint32_t tot = hist + h, keep = tot < W ? tot : W; memmove(buf, buf + tot - keep, keep); hist = keep;
                if (r != AV_SIGUE) break;
                if (!u && !h) { r = -9; break; }
            }
            free(buf); free(vv);
            if (r != AV_FIN) break;
            if (k == 2) i += 4;
        }
        fclose(o); free(c); free(T);
        printf("r=%d\n", r); return r == AV_FIN ? 0 : 1;
    }
    if (argc >= 4 && !strcmp(argv[1], "estado")) {
        size_t cn; uint8_t *c = lee(argv[3], &cn);
        int tipo = !strcmp(argv[2], "lzma1") ? AV_LZMA : !strcmp(argv[2], "lzma2") ? AV_LZMA2 : !strcmp(argv[2], "bz2") ? AV_BZ2 : AV_ZSTD;
        uint32_t props = argc > 4 ? (uint32_t)atoi(argv[4]) : 0, dic = argc > 5 ? (uint32_t)atol(argv[5]) : 1u << 20;
        size_t i = 0;
        if (tipo == AV_ZSTD) { zst_cabecera(c, cn, &i, &dic); }
        int malos = 0;
        for (int k = 0; k < 40; k++) {
            struct arc_vest v; arc_vdec_ini(&v, tipo, props, dic, ALZ_TAM_NO);
            int r = corre(&v, tipo == AV_BZ2 ? 0 : dic, c + i, cn - i, 0, 1);
            if (r < AV_E_CRC || r > AV_FIN) malos++;
        }
        free(c); free(T);
        printf("estado estropeado: 40 vueltas, %d codigos raros\n", malos);
        return malos ? 1 : 0;
    }
    fprintf(stderr, "uso: arc_dec_461 lzma1|lzma2|bz2|zst|estado ...\n");
    return 2;
}
