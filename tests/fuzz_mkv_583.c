/* SOMA_583_MEDIA_WEBM: el analizador de Matroska (src/user/vplay/mkv.h) contra archivos danados: abre, explora y salta en miles
 * de variantes de un MKV real con bytes cambiados, cortes y tamanos imposibles. Con ASan y UBSan: ningun acceso fuera, ningun
 * bucle sin fin (tope de vueltas), ninguna muestra fuera del archivo.
 *   cc -O1 -g -fsanitize=address,undefined -Isrc/user/vplay tests/fuzz_mkv_583.c -o build/tests/fuzz_mkv && build/tests/fuzz_mkv semilla.mkv 20000 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mkv.h"

static uint8_t *dat; static uint64_t len; static uint64_t malas;
static int rd(uint64_t off, uint32_t n, uint8_t *d) { if (off > len || n > len - off) return -1; memcpy(d, dat + off, n); return 1; }
static void *al(uint64_t n) { return malloc(n ? n : 1); }
static uint64_t muestras;
static int add(int video, uint64_t off, uint32_t size, uint64_t pts, int key)
{
    (void)video; (void)pts; (void)key;
    if (off > len || size > len - off) malas++;
    muestras++;
    return muestras < 2000000;
}
static uint32_t semilla = 12345;
static uint32_t azar(void) { semilla = semilla * 1103515245u + 12345u; return semilla >> 8; }
int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    FILE *f = fopen(argv[1], "rb"); if (!f) return 2;
    fseek(f, 0, SEEK_END); uint64_t n0 = (uint64_t)ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *orig = malloc(n0); if (fread(orig, 1, n0, f) != n0) return 2; fclose(f);
    int it = atoi(argv[2]), abiertos = 0;
    dat = malloc(n0);
    for (int i = 0; i < it; i++) {
        memcpy(dat, orig, n0); len = n0;
        int cambios = 1 + (int)(azar() % 12);
        for (int c = 0; c < cambios; c++) {
            uint64_t p = azar() % (n0 < 4096 || (azar() & 1) ? n0 : 4096);
            switch (azar() % 4) {
            case 0: dat[p] = (uint8_t)azar(); break;
            case 1: dat[p] = 0xFF; break;
            case 2: dat[p] ^= (uint8_t)(1u << (azar() % 8)); break;
            case 3: len = p; break;
            }
        }
        struct mkv k;
        if (mkv_open(&k, rd, len, al)) {
            abiertos++;
            muestras = 0;
            (void)mkv_scan(&k, 3000000, add);
            k.pos = mkv_seek_pos(&k, 5000000); k.fin = 0; k.last_us = 0;
            (void)mkv_scan(&k, ~0ULL, add);
        }
        free(k.v.priv); free(k.a.priv); free(k.cues);
    }
    free(orig); free(dat);
    printf("fuzz_mkv_583: %d variantes, %d se abren, %llu muestras fuera del archivo\n", it, abiertos, (unsigned long long)malas);
    return malas ? 1 : 0;
}
