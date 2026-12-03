/* SOMA_462_RAR: herramienta del anfitrion para tests/test_arc_462.py: los descompresores de RAR (arc_rardec, arc_ppmd) a traves de
 * arc_vdec, como los usa el nucleo: trozos de entrada al azar, el estado copiado entre llamadas (con el monton de PPMd detras,
 * agrandado cuando lo pide), la historia recortada a la ventana y los filtros recogidos (aqui no se aplican: se cuentan). Y con el
 * estado (y el monton) estropeado a proposito: no debe romperse nada (ASan).
 *   arc_dec_462 rar5|rar3 DIC TAM ENTRADA SALIDA      (TAM: bytes que salen; la salida es la de antes de los filtros)
 *   arc_dec_462 estado rar5|rar3 DIC TAM ENTRADA */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arc_vdec.h"

static unsigned semilla = 462;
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
static unsigned long filtros;

static int corre(int tipo, uint32_t dic, uint64_t tam, const uint8_t *c, size_t cn, FILE *out, int estropea)
{
    uint32_t W = dic < 0x40000 ? 0x40000 : dic;
    if (tam < W) W = (uint32_t)(tam < 4096 ? 4096 : tam);
    size_t CAP = (size_t)W + (4u << 20) + 64;
    uint8_t *buf = malloc(CAP);
    struct arc_vest *v = malloc(sizeof *v);
    arc_vdec_ini(v, tipo, 0, dic, tam);
    size_t ip = 0; uint32_t hist = 0, salida = 4200 + rr() % (3u << 20);
    int r = 0, vueltas = 0, grande = 0;
    for (;;) {
        uint32_t trozo = 1 + rr() % 300000;
        if (rr() % 4 == 0) trozo = 1 + rr() % 40000;
        if (grande) trozo = 70000 + rr() % 1000;
        if (ip + trozo > cn) trozo = (uint32_t)(cn - ip);
        int fin = ip + trozo >= cn;
        size_t cap = hist + salida; if (cap > CAP) cap = CAP;
        uint32_t tv = arc_vdec_tam(v);
        struct arc_vest *v2 = malloc(tv); memcpy(v2, v, tv); free(v); v = v2;  /* el estado viaja (como al servicio aislado) */
        if (estropea && vueltas > 0 && rr() % 3 == 0) {
            uint8_t *e = (uint8_t *)&v->u;
            for (int k = 0; k < 1 + (int)(rr() % 6); k++) e[rr() % (uint32_t)sizeof v->u] = (uint8_t)rr();
            if (v->extra && rr() % 2) { uint8_t *m = (uint8_t *)(v + 1); for (int k = 0; k < 1 + (int)(rr() % 20); k++) m[rr() % v->extra] = (uint8_t)rr(); }
        }
        uint32_t u, h;
        r = arc_vdec(v, buf, hist, (uint32_t)cap, c + ip, trozo, fin, &u, &h, T, AV_TRABAJO);
        if (u > trozo || h > cap - hist) { printf("se pasa: u=%u h=%u\n", u, h); exit(3); }
        if (out && h) fwrite(buf + hist, 1, h, out);
        ip += u;
        uint32_t tot = hist + h, keep = tot < W ? tot : W;
        memmove(buf, buf + tot - keep, keep); hist = keep;
        struct ard_filtro fl[ARD_NFIL];
        uint32_t nf = arc_vdec_filtros(v, fl, ARD_NFIL);
        filtros += nf;
        uint32_t pide = arc_vdec_pide(v);
        if (r != AV_SIGUE) break;
        if (pide) {
            if (pide > AV_EXTRA_MAX) { r = -7; break; }
            uint32_t viejo = arc_vdec_tam(v);
            struct arc_vest *nv = calloc(1, sizeof *v + pide);
            memcpy(nv, v, viejo); free(v); v = nv; v->extra = pide; v->pide = 0;
            continue;
        }
        if (!u && !h && !nf) {
            if (fin) { r = -9; break; }
            if (estropea) break;
            grande = 1;                                         /* le falta entrada: la proxima vez, un trozo mas grande */
        } else grande = 0;
        if (++vueltas > 2000000) { r = -8; break; }
    }
    free(buf); free(v);
    return r;
}
int main(int argc, char **argv)
{
    T = malloc(AV_TRABAJO);
    if (argc >= 6 && (!strcmp(argv[1], "rar5") || !strcmp(argv[1], "rar3"))) {
        size_t cn; uint8_t *c = lee(argv[4], &cn);
        FILE *o = fopen(argv[5], "wb");
        int r = corre(argv[1][3] == '5' ? AV_RAR5 : AV_RAR3, (uint32_t)strtoul(argv[2], 0, 10), strtoull(argv[3], 0, 10), c, cn, o, 0);
        fclose(o); free(c); free(T);
        printf("r=%d filtros=%lu\n", r, filtros);
        return r == AV_FIN ? 0 : 1;
    }
    if (argc >= 6 && !strcmp(argv[1], "estado")) {
        size_t cn; uint8_t *c = lee(argv[5], &cn);
        int tipo = !strcmp(argv[2], "rar5") ? AV_RAR5 : AV_RAR3, raros = 0;
        for (int k = 0; k < 30; k++) {
            int r = corre(tipo, (uint32_t)strtoul(argv[3], 0, 10), strtoull(argv[4], 0, 10), c, cn, 0, 1);
            if (r < AV_E_CRC - 5 || r > AV_FIN) raros++;
        }
        free(c); free(T);
        printf("estado estropeado: 30 vueltas, %d codigos raros\n", raros);
        return 0;
    }
    fprintf(stderr, "uso: arc_dec_462 rar5|rar3|estado ...\n");
    return 2;
}
