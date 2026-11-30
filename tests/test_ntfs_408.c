/* SOMA_408_NTFS: recorre un volumen NTFS (archivo de imagen) con src/core/ntfs.c y saca, por cada archivo y carpeta,
 *     D|F <tab> ruta <tab> tamano <tab> crc32
 * Lo compara tests/test_ntfs_408.py con los archivos con los que se hizo la imagen (mkntfs + ntfs-3g).
 *   ./test_ntfs_408 imagen            listado
 *   ./test_ntfs_408 imagen --robusto  no compara nada: solo que no casca con una imagen estropeada (fuzz)
 *   ./test_ntfs_408 --piezas          pruebas de las piezas sueltas (tramos, correcciones, LZNT1, UTF-16) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "ntfs.h"

static FILE *g_f; static uint64_t g_tam;
static int lee(void *ctx, uint64_t lba, uint32_t n, void *buf)
{
    (void)ctx;
    if (n == 0 || n > 128) return -1;
    if ((lba + n) * 512u > g_tam) { memset(buf, 0, (size_t)n * 512u); if (lba * 512u >= g_tam) return -1; }
    if (fseeko(g_f, (off_t)(lba * 512u), SEEK_SET)) return -1;
    size_t r = fread(buf, 1, (size_t)n * 512u, g_f);
    (void)r;
    return 0;
}
static void *al(uint32_t n) { return malloc(n); }
static void li(void *p) { free(p); }

static uint32_t crc_tab[256];
static void crc_init(void) { for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; crc_tab[i] = c; } }
static uint32_t crc(uint32_t c, const uint8_t *p, size_t n) { c = ~c; while (n--) c = crc_tab[(c ^ *p++) & 255] ^ (c >> 8); return ~c; }

static struct ntfs_vol V; static int g_robusto; static long g_archivos, g_errores;
struct hijo { char nombre[NTFS_NAME_MAX]; int dir; };
struct lista { struct hijo *h; int n, cap; };
static int junta(void *u, const struct ntfs_dirent *e)
{
    struct lista *L = (struct lista *)u;
    if (L->n == L->cap) { L->cap = L->cap ? L->cap * 2 : 64; L->h = realloc(L->h, (size_t)L->cap * sizeof *L->h); }
    snprintf(L->h[L->n].nombre, sizeof L->h[L->n].nombre, "%s", e->name); L->h[L->n].dir = e->is_dir; L->n++;
    return 0;
}
static uint8_t g_buf[1 << 20];
static void recorre(const char *ruta, int nivel)
{
    if (nivel > 40) return;
    struct lista L = { 0, 0, 0 };
    int r = ntfs_list(&V, ruta, 0, junta, &L);
    if (r < 0) { g_errores++; if (!g_robusto) printf("E\t%s\t%s\n", ruta, ntfs_strerror(r)); free(L.h); return; }
    for (int i = 0; i < L.n; i++) {
        char sub[NTFS_PATH_MAX * 2];
        snprintf(sub, sizeof sub, "%s/%s", ruta, L.h[i].nombre);
        if (L.h[i].dir) { if (!g_robusto) printf("D\t%s\t0\t0\n", sub); recorre(sub, nivel + 1); continue; }
        struct ntfs_dirent d;
        if (ntfs_stat(&V, sub, &d)) { g_errores++; if (!g_robusto) printf("E\t%s\tstat\n", sub); continue; }
        uint32_t c = 0; uint64_t off = 0; int mal = 0;
        /* trozos de tamanos raros (a mitad de cluster y de unidad de compresion), distintos en cada archivo */
        static const uint32_t trozos[] = { 1u << 20, 4097, 511, 70001, 1, 65536, 12345 };
        uint32_t k = (uint32_t)g_archivos;
        while (off < d.size) {
            uint32_t pide = trozos[k++ % (sizeof trozos / sizeof trozos[0])];
            if (pide == 1 && off > 4096) pide = 333333;          /* de byte en byte solo al principio */
            int64_t n = ntfs_read(&V, sub, off, g_buf, pide);
            if (n <= 0) { mal = 1; break; }
            c = crc(c, g_buf, (size_t)n); off += (uint64_t)n;
            if (g_robusto && off > (64u << 20)) break;
        }
        g_archivos++;
        if (mal) { g_errores++; if (!g_robusto) printf("E\t%s\tlectura\n", sub); continue; }
        if (!g_robusto) printf("F\t%s\t%llu\t%08x\n", sub, (unsigned long long)d.size, c);
    }
    free(L.h);
}

static int fallos, comprobaciones;
#define CK(c) do { comprobaciones++; if (!(c)) { fallos++; fprintf(stderr, "FALLA %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static int piezas(void)
{
    struct ntfs_run r[8]; uint32_t n = 0;
    /* 21 = 1 byte de longitud, 2 de desplazamiento: 0x18 cluster en 0x5634; luego hueco de 4 y otro hacia atras */
    static const uint8_t t1[] = { 0x21, 0x18, 0x34, 0x56, 0x01, 0x04, 0x21, 0x02, 0x00, 0xF0, 0x00 };
    CK(ntfs_runs_decode(t1, sizeof t1, 0, r, 8, &n) == 0 && n == 3);
    CK(r[0].vcn == 0 && r[0].lcn == 0x5634 && r[0].len == 0x18);
    CK(r[1].vcn == 0x18 && r[1].lcn < 0 && r[1].len == 4);
    CK(r[2].vcn == 0x1C && r[2].lcn == 0x5634 - 0x1000 && r[2].len == 2);
    static const uint8_t malo1[] = { 0x31, 0x01 };                                  /* corto */
    n = 0; CK(ntfs_runs_decode(malo1, sizeof malo1, 0, r, 8, &n) < 0);
    static const uint8_t malo2[] = { 0x11, 0x01, 0x80, 0x00 };                      /* lcn negativo */
    n = 0; CK(ntfs_runs_decode(malo2, sizeof malo2, 0, r, 8, &n) < 0);
    static const uint8_t malo3[] = { 0x90, 0x00 };                                  /* 9 bytes de longitud */
    n = 0; CK(ntfs_runs_decode(malo3, sizeof malo3, 0, r, 8, &n) < 0);
    /* correcciones de un registro de 1024 con sectores de 512 */
    uint8_t rec[1024]; memset(rec, 0, sizeof rec); memcpy(rec, "FILE", 4);
    rec[4] = 48; rec[6] = 3; rec[48] = 0x11; rec[49] = 0x22; rec[50] = 0xAA; rec[51] = 0xBB; rec[52] = 0xCC; rec[53] = 0xDD;
    rec[510] = 0x11; rec[511] = 0x22; rec[1022] = 0x11; rec[1023] = 0x22;
    CK(ntfs_fixup(rec, 1024, 512, "FILE") == 0 && rec[510] == 0xAA && rec[511] == 0xBB && rec[1022] == 0xCC && rec[1023] == 0xDD);
    rec[1022] = 0x99; rec[48] = 0x11;                                              /* escritura a medias */
    uint8_t rec2[1024]; memcpy(rec2, rec, sizeof rec); rec2[510] = 0x11; rec2[511] = 0x22; rec2[1022] = 0x00; rec2[1023] = 0x00;
    CK(ntfs_fixup(rec2, 1024, 512, "FILE") < 0);
    CK(ntfs_fixup(rec2, 1024, 512, "INDX") < 0);
    /* LZNT1: un trozo sin comprimir y uno comprimido "abcabcabcabc..." */
    static const uint8_t z1[] = { 0x02, 0x30, 'x', 'y', 'z', 0x00, 0x00 };
    uint8_t o[64]; CK(ntfs_lznt1(z1, sizeof z1, o, sizeof o) == 3 && !memcmp(o, "xyz", 3));
    /* flags 0x08: a b c y luego referencia (desp 3, largo 9): pos 3 -> l = 12, token = ((3-1) << 12) | (9-3) */
    uint16_t tok = (uint16_t)(((3 - 1) << 12) | (9 - 3));
    uint8_t z2[] = { 0x00, 0xB0, 0x08, 'a', 'b', 'c', (uint8_t)(tok & 255), (uint8_t)(tok >> 8), 0x00, 0x00 };
    uint16_t h = (uint16_t)(0xB000 | (6 - 1)); z2[0] = (uint8_t)(h & 255); z2[1] = (uint8_t)(h >> 8);
    int d = ntfs_lznt1(z2, sizeof z2, o, sizeof o);
    CK(d == 12 && !memcmp(o, "abcabcabcabc", 12));
    CK(ntfs_lznt1(z2, sizeof z2, o, 5) < 0);                                        /* no cabe */
    /* UTF-16 -> UTF-8: n con tilde, sinograma y emoji (par sustituto) */
    static const uint8_t u[] = { 0xF1, 0x00, 0xE5, 0x65, 0x3D, 0xD8, 0x00, 0xDE, 'a', 0 };
    char s[32]; ntfs_utf16_utf8(u, 5, s, sizeof s);
    CK(!strcmp(s, "\xC3\xB1\xE6\x97\xA5\xF0\x9F\x98\x80" "a"));
    printf("[ntfs_408 piezas] %d comprobaciones, %d fallos\n", comprobaciones, fallos);
    return fallos != 0;
}

int main(int argc, char **argv)
{
    crc_init();
    if (argc > 1 && !strcmp(argv[1], "--piezas")) return piezas();
    if (argc < 2) { fprintf(stderr, "uso: test_ntfs_408 imagen [--robusto] | --piezas\n"); return 2; }
    g_robusto = argc > 2 && !strcmp(argv[2], "--robusto");
    g_f = fopen(argv[1], "rb"); if (!g_f) { perror(argv[1]); return 2; }
    fseeko(g_f, 0, SEEK_END); g_tam = (uint64_t)ftello(g_f);
    struct ntfs_io io = { lee, 0, al, li };
    int e = ntfs_mount(&V, &io);
    if (e) { if (!g_robusto) printf("M\t%s\n", ntfs_strerror(e)); fclose(g_f); return g_robusto ? 0 : 1; }
    if (!g_robusto) printf("V\t%s\t%u\t%u\t%u.%u\n", V.etiqueta, V.cluster, V.rec_size, V.ver_mayor, V.ver_menor);
    recorre("", 0);
    ntfs_unmount(&V);
    fclose(g_f);
    if (g_robusto) printf("robusto: %ld archivos, %ld errores (sin fallos de memoria)\n", g_archivos, g_errores);
    return 0;
}
