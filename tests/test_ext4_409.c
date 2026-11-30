/* SOMA_409_EXT4: recorre un volumen ext2/ext3/ext4 (archivo de imagen) con src/core/ext4.c y saca, por cada entrada,
 *     D|F|L <tab> ruta <tab> tamano <tab> crc32          (L = enlace simbolico: el crc es el de su destino)
 * Lo compara tests/test_ext4_409.py con los archivos con los que se hizo la imagen (mke2fs -d, debugfs, e2fsck).
 *   ./test_ext4_409 imagen            listado (la primera linea, V, dice etiqueta, bloque y estado del diario)
 *   ./test_ext4_409 imagen --robusto  no compara nada: solo que no casca con una imagen estropeada (fuzz)
 *   ./test_ext4_409 imagen --mapa INO cuantos bloques hay de cada clase en el inodo (huecos, tramos)
 *   ./test_ext4_409 --piezas          pruebas de las piezas sueltas */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "ext4.h"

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

static struct ext4_vol V; static int g_robusto; static long g_archivos, g_errores;
struct hijo { char nombre[EXT4_NAME_MAX]; uint32_t ino; int dir; };
struct lista { struct hijo *h; int n, cap; };
static int junta(void *u, const struct ext4_dirent *e)
{
    struct lista *L = (struct lista *)u;
    if (L->n == L->cap) { L->cap = L->cap ? L->cap * 2 : 64; L->h = realloc(L->h, (size_t)L->cap * sizeof *L->h); }
    snprintf(L->h[L->n].nombre, sizeof L->h[L->n].nombre, "%s", e->name);
    L->h[L->n].ino = e->ino; L->h[L->n].dir = e->is_dir; L->n++;
    return 0;
}
static uint8_t g_buf[1 << 20];
static void recorre(const char *ruta, uint32_t ino, int nivel)
{
    if (nivel > 40) return;
    struct lista L = { 0, 0, 0 };
    /* la raiz por ruta y el resto por inodo, alternando, para probar las dos entradas */
    int r = (nivel & 1) ? ext4_list_ino(&V, ino, junta, &L) : ext4_list(&V, ruta, junta, &L);
    if (r < 0) { g_errores++; if (!g_robusto) printf("E\t%s\t%s\n", ruta, ext4_strerror(r)); free(L.h); return; }
    for (int i = 0; i < L.n; i++) {
        char sub[EXT4_PATH_MAX * 2];
        snprintf(sub, sizeof sub, "%s/%s", ruta, L.h[i].nombre);
        if (L.h[i].dir) { if (!g_robusto) printf("D\t%s\t0\t0\n", sub); recorre(sub, L.h[i].ino, nivel + 1); continue; }
        struct ext4_dirent d;
        if (ext4_stat(&V, sub, &d)) { g_errores++; if (!g_robusto) printf("E\t%s\tstat\n", sub); continue; }
        if (d.ino != L.h[i].ino) { g_errores++; if (!g_robusto) printf("E\t%s\tinodo distinto\n", sub); continue; }
        static const uint32_t trozos[] = { 1u << 20, 4097, 511, 70001, 1, 65536, 12345 };
        uint32_t k = (uint32_t)g_archivos, c = 0; uint64_t off = 0; int mal = 0;
        while (off < d.size) {
            uint32_t pide = trozos[k++ % (sizeof trozos / sizeof trozos[0])];
            if (pide == 1 && off > 4096) pide = 333333;
            int64_t n = (k & 1) ? ext4_read_ino(&V, d.ino, off, g_buf, pide) : ext4_read(&V, sub, off, g_buf, pide);
            if (n <= 0) { mal = 1; break; }
            c = crc(c, g_buf, (size_t)n); off += (uint64_t)n;
            if (g_robusto && off > (64u << 20)) break;
        }
        g_archivos++;
        if (mal) { g_errores++; if (!g_robusto) printf("E\t%s\tlectura\n", sub); continue; }
        if (!g_robusto && !d.is_special) printf("%c\t%s\t%llu\t%08x\n", d.is_link ? 'L' : 'F', sub, (unsigned long long)d.size, c);
    }
    free(L.h);
}

static int fallos, comprobaciones;
#define CK(c) do { comprobaciones++; if (!(c)) { fallos++; fprintf(stderr, "FALLA %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static int piezas(void)
{
    struct ext4_vol v; memset(&v, 0, sizeof v);
    v.ro_compat = 1;                                                  /* sparse_super: grupos 0, 1 y potencias de 3, 5 y 7 */
    CK(ext4_grupo_con_super(&v, 0) && ext4_grupo_con_super(&v, 1) && ext4_grupo_con_super(&v, 3) && ext4_grupo_con_super(&v, 9));
    CK(ext4_grupo_con_super(&v, 25) && ext4_grupo_con_super(&v, 49) && ext4_grupo_con_super(&v, 343));
    CK(!ext4_grupo_con_super(&v, 2) && !ext4_grupo_con_super(&v, 6) && !ext4_grupo_con_super(&v, 15) && !ext4_grupo_con_super(&v, 100));
    v.ro_compat = 0;
    CK(ext4_grupo_con_super(&v, 2) && ext4_grupo_con_super(&v, 100));
    v.compat = 0x200; v.bgs[0] = 1; v.bgs[1] = 77;                    /* sparse_super2 */
    CK(ext4_grupo_con_super(&v, 0) && ext4_grupo_con_super(&v, 77) && !ext4_grupo_con_super(&v, 3));
    uint8_t sb[1024]; memset(sb, 0, sizeof sb);
    CK(!ext4_detect(sb));
    sb[0x38] = 0x53; sb[0x39] = 0xEF; sb[0x18] = 2; sb[0x20] = 1; sb[0x28] = 1; sb[4] = 1;
    CK(ext4_detect(sb));
    sb[0x18] = 9;                                                     /* bloques de 512 KiB: no */
    CK(!ext4_detect(sb));
    CK(!strcmp(ext4_strerror(EXT4_E_NOENT), "no existe"));
    CK(~ext4_crc32c(0xFFFFFFFFu, "123456789", 9) == 0xE3069283u);   /* el vector de siempre de CRC32C */
    CK(ext4_crc32c(0x1234u, "", 0) == 0x1234u);
    printf("[ext4_409 piezas] %d comprobaciones, %d fallos\n", comprobaciones, fallos);
    return fallos ? 1 : 0;
}

int main(int argc, char **argv)
{
    crc_init();
    if (argc > 1 && !strcmp(argv[1], "--piezas")) return piezas();
    if (argc < 2) { fprintf(stderr, "uso: test_ext4_409 imagen [--robusto | --mapa INO] | --piezas\n"); return 2; }
    g_robusto = argc > 2 && !strcmp(argv[2], "--robusto");
    g_f = fopen(argv[1], "rb"); if (!g_f) { perror(argv[1]); return 2; }
    fseeko(g_f, 0, SEEK_END); g_tam = (uint64_t)ftello(g_f);
    struct ext4_io io = { lee, 0, al, li };
    int e = ext4_mount(&V, &io);
    if (e) { if (!g_robusto) printf("M\t%s\n", ext4_strerror(e)); fclose(g_f); return g_robusto ? 0 : 1; }
    if (argc > 3 && !strcmp(argv[2], "--mapa")) {
        uint32_t ino = (uint32_t)strtoul(argv[3], 0, 0); uint64_t lb = 0, tramos = 0, huecos = 0, pb, cont;
        struct ext4_dirent d; char ruta[32]; (void)ruta; (void)d;
        while (lb < (1ull << 26)) {
            if (ext4_map(&V, ino, lb, &pb, &cont)) { printf("mapa: error en %llu\n", (unsigned long long)lb); break; }
            if (pb) tramos++; else huecos++;
            lb += cont ? cont : 1;
            if (!pb && cont > (1ull << 25)) break;
        }
        printf("mapa\t%llu\t%llu\n", (unsigned long long)tramos, (unsigned long long)huecos);
        ext4_unmount(&V); fclose(g_f); return 0;
    }
    if (!g_robusto) printf("V\t%s\t%u\t%u\t%u\t%u\n", V.etiqueta, V.bs, V.diario, V.jtrans, V.njmap);
    recorre("", EXT4_ROOT, 0);
    ext4_unmount(&V);
    fclose(g_f);
    if (g_robusto) printf("robusto: %ld archivos, %ld errores (sin fallos de memoria)\n", g_archivos, g_errores);
    return 0;
}
