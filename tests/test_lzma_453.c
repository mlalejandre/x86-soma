/* SOMA_453_SRCFS_LZMA: el descompresor LZMA propio (src/apps/lzma_dec.c) frente al de xz (vectores hechos por liblzma con
 * tests/lzma_vectores_453.py): todo sale igual con distintas propiedades (lc, lp, pb) y diccionarios; con datos rotos, recortados o
 * con el tamano mal puesto devuelve error sin salirse nunca de los buferes (ASan); y lo que tarda.
 *   test_lzma_453 VECTORES */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include "lzma_dec.h"

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t le(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t sem = 453;
static uint32_t rnd(void) { sem = sem * 6364136223846793005ull + 1442695040888963407ull; return (uint32_t)(sem >> 33); }
static double ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

int main(int argc, char **argv)
{
    if (argc < 2) { printf("uso: test_lzma_453 VECTORES\n"); return 2; }
    FILE *f = fopen(argv[1], "rb"); if (!f) { printf("no se puede abrir %s\n", argv[1]); return 2; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)n); if (fread(b, 1, (size_t)n, f) != (size_t)n) return 2; fclose(f);
    CK(n > 8 && !memcmp(b, "LZV1", 4), "cabecera");
    uint32_t nv = le(b + 4), pos = 8;
    void *w = malloc(LZMA_TRABAJO);
    uint64_t total = 0; double t_total = 0;
    for (uint32_t v = 0; v < nv; v++) {
        uint32_t props = le(b + pos), tam = le(b + pos + 4), ct = le(b + pos + 8); pos += 12;
        const uint8_t *orig = b + pos, *cz = b + pos + tam; pos += tam + ct;
        /* exacto: las entradas en bufer propio (justo de tamano, para que ASan vea cualquier lectura de mas) */
        uint8_t *in = malloc(ct ? ct : 1); memcpy(in, cz, ct);
        uint8_t *out = malloc(tam ? tam : 1);
        double t0 = ahora();
        int64_t r = lzma_descomprime(in, ct, props, out, tam, w, LZMA_TRABAJO);
        t_total += ahora() - t0; total += tam;
        CK(r == (int64_t)tam && !memcmp(out, orig, tam), "vector %u (props %u, %u -> %u bytes): %lld", v, props, ct, tam, (long long)r);
        /* tamano de mas: faltan datos -> error, sin leer fuera */
        uint8_t *out2 = malloc(tam + 64);
        int64_t r2 = lzma_descomprime(in, ct, props, out2, tam + 64, w, LZMA_TRABAJO);
        CK(r2 < 0, "vector %u con 64 bytes de mas: error (%lld)", v, (long long)r2);
        /* recortado */
        if (ct > 6) { int64_t r3 = lzma_descomprime(in, ct / 2, props, out, tam, w, LZMA_TRABAJO); CK(tam < 64 || r3 < 0, "vector %u recortado: error (%lld)", v, (long long)r3); }
        /* roto: bytes cambiados al azar (nunca debe salirse de los buferes; ASan lo vigila) */
        for (int k = 0; k < 60; k++) {
            uint8_t *m = malloc(ct ? ct : 1); memcpy(m, in, ct);
            int cambios = 1 + (int)(rnd() % 4);
            for (int c = 0; c < cambios && ct; c++) m[rnd() % ct] ^= (uint8_t)(1 + rnd() % 255);
            uint32_t cn = (k % 7 == 0 && ct) ? rnd() % ct : ct;
            (void)lzma_descomprime(m, cn, props, out2, tam + (k & 1 ? 64 : 0), w, LZMA_TRABAJO);
            free(m);
        }
        free(in); free(out); free(out2);
    }
    /* parametros malos */
    uint8_t x[16] = { 0 }, o[16];
    CK(lzma_descomprime(x, 16, 225, o, 16, w, LZMA_TRABAJO) == -1, "props fuera de rango");
    CK(lzma_descomprime(x, 16, 4 + 9 * 1, o, 16, w, LZMA_TRABAJO) == -1, "lc + lp > 4");
    CK(lzma_descomprime(x, 16, 3, o, 16, w, 100) == -1, "poco espacio de trabajo");
    x[0] = 1; CK(lzma_descomprime(x, 16, 3, o, 16, w, LZMA_TRABAJO) == -2, "el primer byte debe ser 0");
    CK(lzma_descomprime(x, 3, 3, o, 0, w, LZMA_TRABAJO) < 0, "flujo de menos de 5 bytes");
    printf("  %u vectores, %.1f MB descomprimidos a %.0f MB/s\n", nv, total / 1e6, t_total > 0 ? total / 1e6 / t_total : 0);
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    free(w); free(b);
    return fails ? 1 : 0;
}
