/* SOMA_425_MINERO: buscar por firmas solo en lo libre (src/core/minero_libre.c y mf_busca_libre). Lo maneja tests/test_minero_425.py.
 *   t IMG --libre [tipos]   lo encontrado en lo libre (como en test_minero_418.c) y "LIBRES n" (sectores libres)
 *   t IMG --todo [tipos]    lo encontrado en todo el volumen
 *   t IMG --tramos          los tramos libres (sector inicial y cuantos) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "minero_firmas.h"
#include "minero_libre.h"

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

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    g_f = fopen(argv[1], "rb"); if (!g_f) return 2;
    fseeko(g_f, 0, SEEK_END); g_tam = (uint64_t)ftello(g_f);
    struct mn_io io = { lee, 0, g_tam / 512u, al, li };
    static struct mn_vol v;
    int r = mn_abre(&v, &io);
    if (r) { printf("NO %s\n", mn_error(r)); return 1; }
    static struct ml_mapa m;
    r = ml_abre(&m, &v);
    if (r) { printf("NO MAPA %s\n", mn_error(r)); mn_cierra(&v); return 1; }
    if (!strcmp(argv[2], "--tramos")) {
        uint64_t s = 0, i, n;
        while (ml_siguiente(&m, s, &i, &n) == 0) { printf("%llu %llu\n", (unsigned long long)i, (unsigned long long)n); s = i + n; }
    } else {
        struct mr_lista l; memset(&l, 0, sizeof l); l.alloc = al; l.free = li;
        uint32_t tipos = mf_tipos(argc >= 4 ? argv[3] : "");
        r = !strcmp(argv[2], "--libre") ? mf_busca_libre(&io, &l, tipos, ml_siguiente, &m) : mf_busca(&io, &l, tipos);
        if (r < 0) printf("ERROR %d\n", r);
        static uint8_t buf[1 << 20];
        for (uint32_t i = 0; i < l.n; i++) {
            uint32_t c = 0; uint64_t off = 0;
            while (off < l.it[i].tam) { int64_t n = mr_lee(&io, &l, i, off, buf, sizeof buf); if (n <= 0) break; c = mn_crc32(c, buf, (uint32_t)n); off += (uint64_t)n; }
            printf("%s\t%llu\t%08x\t%s\n", mr_estado_nombre(l.it[i].estado), (unsigned long long)l.it[i].tam, c, mr_ruta(&l, i));
        }
        printf("LIBRES %llu\n", (unsigned long long)ml_libres(&m));
        if (v.tipo == MN_EXFAT) printf("EXFAT_LIBRES %llu\n", (unsigned long long)((uint64_t)v.u.x.free_count << v.u.x.spc_shift));   /* lo que cuenta el lector de exFAT */
        mr_libera(&l);
    }
    ml_cierra(&m);
    mn_cierra(&v);
    fclose(g_f);
    return 0;
}
