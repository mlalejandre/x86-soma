/* SOMA_418_MINERO: buscar archivos por su firma (src/core/minero_firmas.c). Lo maneja tests/test_minero_418.py.
 *   t IMG --firmas [tipos]     lo encontrado: estado <tab> tamano <tab> crc32 de lo que se lee <tab> ruta
 *   t IMG --recupera DIR       lo recupera a DIR (contadores)
 *   t IMG --robusto            buscar en algo estropeado: solo que no casque (ASan) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include "minero_firmas.h"

static FILE *g_f; static uint64_t g_tam;
static int lee(void *ctx, uint64_t lba, uint32_t n, void *buf)
{
    (void)ctx;
    if (n == 0 || n > 128 || (lba + n) * 512u > g_tam) return -1;
    if (fseeko(g_f, (off_t)(lba * 512u), SEEK_SET)) return -1;
    return fread(buf, 1, (size_t)n * 512u, g_f) == (size_t)n * 512u ? 0 : -1;
}
static void *al(uint32_t n) { return malloc(n ? n : 1); }
static void li(void *p) { free(p); }
static char g_raiz[4096];
static void host(const char *ruta, char *o) { snprintf(o, 8192, "%s%s%s", g_raiz, ruta[0] == '/' ? "" : "/", ruta); }
static int d_existe(void *u, const char *ruta) { (void)u; char h[8192]; host(ruta, h); struct stat st; return stat(h, &st) == 0; }
static int d_mkdir(void *u, const char *ruta) { (void)u; char h[8192]; host(ruta, h); return mkdir(h, 0755) == 0 || errno == EEXIST ? 0 : -1; }
static int d_escribe(void *u, const char *ruta, const void *d, uint32_t n, int primero)
{
    (void)u; char h[8192]; host(ruta, h);
    FILE *f = fopen(h, primero ? "wb" : "ab"); if (!f) return -1;
    size_t w = n ? fwrite(d, 1, n, f) : 0; fclose(f); return w == n ? 0 : -1;
}
static int64_t d_lee(void *u, const char *ruta, uint64_t off, void *b, uint32_t n)
{
    (void)u; char h[8192]; host(ruta, h); FILE *f = fopen(h, "rb"); if (!f) return -1;
    fseeko(f, (off_t)off, SEEK_SET); size_t r = fread(b, 1, n, f); fclose(f); return (int64_t)r;
}
static int d_borra(void *u, const char *ruta) { (void)u; char h[8192]; host(ruta, h); return remove(h); }

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    g_f = fopen(argv[1], "rb"); if (!g_f) return 2;
    fseeko(g_f, 0, SEEK_END); g_tam = (uint64_t)ftello(g_f);
    struct mn_io io = { lee, 0, g_tam / 512u, al, li };
    struct mr_lista l; memset(&l, 0, sizeof l); l.alloc = al; l.free = li;
    uint32_t tipos = mf_tipos(argc >= 4 && !strcmp(argv[2], "--firmas") ? argv[3] : "");
    if (!tipos) { printf("TIPOS MAL\n"); return 1; }
    int r = mf_busca(&io, &l, tipos);
    if (r < 0) { printf("ERROR %d\n", r); mr_libera(&l); return 1; }
    static uint8_t buf[1 << 20];
    if (!strcmp(argv[2], "--firmas") || !strcmp(argv[2], "--robusto")) {
        for (uint32_t i = 0; i < l.n; i++) {
            uint32_t c = 0; uint64_t off = 0;
            while (off < l.it[i].tam) { int64_t n = mr_lee(&io, &l, i, off, buf, sizeof buf); if (n <= 0) break; c = mn_crc32(c, buf, (uint32_t)n); off += (uint64_t)n; }
            if (argv[2][2] == 'f') printf("%s\t%llu\t%08x\t%s\n", mr_estado_nombre(l.it[i].estado), (unsigned long long)l.it[i].tam, c, mr_ruta(&l, i));
        }
        printf("N %u\n", l.n);
    } else if (!strcmp(argv[2], "--recupera") && argc >= 4) {
        snprintf(g_raiz, sizeof g_raiz, "%s", argv[3]);
        struct mn_dest d = { 0, d_mkdir, d_existe, d_escribe, d_lee, 0, d_borra };
        static struct mr_rec rc; memset(&rc, 0, sizeof rc);
        rc.d = &d; snprintf(rc.destino, sizeof rc.destino, "/Firmas");
        rc.buf_tam = 256 * 1024; rc.buf = malloc(rc.buf_tam); rc.vbuf = malloc(rc.buf_tam);
        r = mr_recupera(&io, &l, 0, &rc);
        printf("R %d total %u hechos %u errores %u verificados %u\n", r, rc.total, rc.hechos, rc.errores, rc.verificados);
        free(rc.buf); free(rc.vbuf);
    }
    mr_libera(&l);
    return 0;
}
