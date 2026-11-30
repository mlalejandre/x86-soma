/* SOMA_417_MINERO: recuperar borrados (src/core/minero_rec.c) contra imagenes de verdad. Lo maneja tests/test_minero_417.py.
 *   t IMG --busca                 lo que encuentra: estado <tab> nota <tab> tamano <tab> crc32 de lo que se lee <tab> ruta
 *   t IMG --recupera DIR [--malos A-B]   recupera los buenos y dudosos a la carpeta DIR del anfitrion; contadores e informe
 *   t IMG --robusto               buscar y leer en una imagen estropeada: solo que no casque (ASan)
 *   t --exfat                     exFAT hecho y borrado con el exfat.c de SOMA, en memoria */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include "minero_rec.h"

static FILE *g_f; static uint64_t g_tam, g_malo_a = 1, g_malo_b = 0;
static uint8_t *g_mem; static uint64_t g_mem_n;
static int lee(void *ctx, uint64_t lba, uint32_t n, void *buf)
{
    (void)ctx;
    if (n == 0 || n > 128) return -1;
    if (g_malo_a <= g_malo_b && lba <= g_malo_b && lba + n > g_malo_a) return -1;
    if (g_mem) { if ((lba + n) * 512u > g_mem_n) return -1; memcpy(buf, g_mem + lba * 512u, (size_t)n * 512u); return 0; }
    if ((lba + n) * 512u > g_tam) return -1;
    if (fseeko(g_f, (off_t)(lba * 512u), SEEK_SET)) return -1;
    return fread(buf, 1, (size_t)n * 512u, g_f) == (size_t)n * 512u ? 0 : -1;
}
static void *al(uint32_t n) { return malloc(n ? n : 1); }
static void li(void *p) { free(p); }

static char g_raiz[4096];
static void host(const char *ruta, char *o) { snprintf(o, 8192, "%s%s%s", g_raiz, ruta[0] == '/' ? "" : "/", ruta); }
static int d_existe(void *u, const char *ruta)
{
    (void)u; char h[8192]; host(ruta, h);
    char *bar = strrchr(h, '/'); if (!bar) return 0;
    *bar = 0; DIR *d = opendir(h); if (!d) return 0;
    struct dirent *e; int hay = 0;
    while ((e = readdir(d))) if (!strcasecmp(e->d_name, bar + 1)) { hay = 1; break; }
    closedir(d); return hay;
}
static int d_mkdir(void *u, const char *ruta) { (void)u; char h[8192]; host(ruta, h); return mkdir(h, 0755) == 0 || errno == EEXIST ? 0 : -1; }
static int d_escribe(void *u, const char *ruta, const void *d, uint32_t n, int primero)
{
    (void)u; char h[8192]; host(ruta, h);
    FILE *f = fopen(h, primero ? "wb" : "ab"); if (!f) return -1;
    size_t w = n ? fwrite(d, 1, n, f) : 0; fclose(f);
    return w == n ? 0 : -1;
}
static int64_t d_lee(void *u, const char *ruta, uint64_t off, void *b, uint32_t n)
{
    (void)u; char h[8192]; host(ruta, h);
    FILE *f = fopen(h, "rb"); if (!f) return -1;
    fseeko(f, (off_t)off, SEEK_SET); size_t r = fread(b, 1, n, f); fclose(f); return (int64_t)r;
}
static int d_borra(void *u, const char *ruta) { (void)u; char h[8192]; host(ruta, h); return unlink(h); }

static struct mn_io io;
static uint8_t g_buf[1 << 20];
static uint32_t crc_de(const struct mr_lista *l, uint32_t i, int *mal)
{
    uint32_t c = 0; uint64_t off = 0; *mal = 0;
    static const uint32_t trozos[] = { 1u << 20, 4097, 511, 65536, 70001, 12345 };
    for (uint32_t k = i;; k++) {
        int64_t n = mr_lee(&io, l, i, off, g_buf, trozos[k % 6]);
        if (n == MN_E_IO) { *mal = 1; n = l->it[i].tam - off < trozos[k % 6] ? (int64_t)(l->it[i].tam - off) : trozos[k % 6]; }
        if (n <= 0) break;
        c = mn_crc32(c, g_buf, (uint32_t)n); off += (uint64_t)n;
    }
    return c;
}
static int busca(int robusto)
{
    struct mr_lista l; memset(&l, 0, sizeof l); l.alloc = al; l.free = li;
    int r = mr_busca(&io, &l);
    if (r < 0) { printf("ERROR %s\n", mn_error(r)); mr_libera(&l); return robusto ? 0 : 1; }
    printf("TIPO %s %u\n", mn_tipo_nombre(l.tipo), l.n);
    for (uint32_t i = 0; i < l.n; i++) {
        int mal; uint32_t c = l.it[i].estado == MR_PERDIDO ? 0 : crc_de(&l, i, &mal);
        if (!robusto) printf("%s\t%d\t%llu\t%08x\t%s\n", mr_estado_nombre(l.it[i].estado), l.it[i].nota, (unsigned long long)l.it[i].tam, c, mr_ruta(&l, i));
    }
    mr_libera(&l);
    return 0;
}
static int recupera(const char *dir)
{
    struct mr_lista l; memset(&l, 0, sizeof l); l.alloc = al; l.free = li;
    int r = mr_busca(&io, &l);
    if (r < 0) { printf("ERROR %s\n", mn_error(r)); return 1; }
    snprintf(g_raiz, sizeof g_raiz, "%s", dir);
    struct mn_dest d = { 0, d_mkdir, d_existe, d_escribe, d_lee, 0, d_borra };
    static struct mr_rec rc; memset(&rc, 0, sizeof rc);
    rc.d = &d; snprintf(rc.destino, sizeof rc.destino, "/Recuperados");
    rc.buf_tam = 256 * 1024; rc.buf = malloc(rc.buf_tam); rc.vbuf = malloc(rc.buf_tam);
    rc.log_cap = 1 << 20; rc.log = malloc(rc.log_cap); rc.log[0] = 0;
    r = mr_recupera(&io, &l, 0, &rc);
    printf("R %d total %u hechos %u errores %u renombrados %u verificados %u parciales %u ilegibles %llu\n", r, rc.total, rc.hechos, rc.errores,
           rc.renombrados, rc.verificados, rc.parciales, (unsigned long long)rc.ilegibles);
    printf("%s", rc.log);
    free(rc.buf); free(rc.vbuf); free(rc.log); mr_libera(&l);
    return 0;
}

/* ---------------------------------------------------------------- exFAT de SOMA, en memoria */
static int fallos;
#define CK(c, ...) do { if (!(c)) { fallos++; printf("FALLA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int mwr(void *c, uint64_t lba, uint32_t n, const void *b) { (void)c; if ((lba + n) * 512u > g_mem_n) return -1; memcpy(g_mem + lba * 512u, b, (size_t)n * 512u); return 0; }
static int mrd(void *c, uint64_t lba, uint32_t n, void *b) { (void)c; if ((lba + n) * 512u > g_mem_n) return -1; memcpy(b, g_mem + lba * 512u, (size_t)n * 512u); return 0; }
static uint32_t ahora(void) { return (46u << 25) | (11u << 21) | (30u << 16) | (8u << 11); }
static uint64_t semilla = 417;
static uint32_t azar(void) { semilla = semilla * 6364136223846793005ULL + 1442695040888963407ULL; return (uint32_t)(semilla >> 33); }
static uint32_t crc_buf(const uint8_t *b, uint64_t n) { return mn_crc32(0, b, (uint32_t)n); }
static int exfat_prueba(void)
{
    g_mem_n = 48u << 20; g_mem = calloc(1, g_mem_n);
    struct exfat_io xio = { mrd, mwr, 0, al, li, ahora };
    CK(exfat_format(&xio, 0, g_mem_n / 512u, "BORRADOS", 417) == 0, "formatear");
    struct exfat_vol v; CK(exfat_mount(&v, &xio, 0, g_mem_n / 512u) == 0, "montar");
    struct { char ruta[96]; uint32_t tam, crc; int borrar, troceado; } a[40]; int na = 0;
    exfat_mkdir(&v, "/Otra"); exfat_mkdir(&v, "/Otra2"); exfat_mkdir(&v, "/Fotos"); exfat_mkdir(&v, "/Fotos/2024"); exfat_mkdir(&v, "/Viejo"); exfat_mkdir(&v, "/Viejo/dentro");
    const char *dirs[] = { "", "/Fotos", "/Fotos/2024", "/Viejo", "/Viejo/dentro" };
    for (int i = 0; i < 30; i++) {
        snprintf(a[na].ruta, sizeof a[na].ruta, "%s/archivo %02d %s.bin", dirs[i % 5], i, i % 3 ? "largo con espacios y acentos \303\241\303\261" : "c");
        uint32_t t = i % 7 == 0 ? 0 : 1 + azar() % (i % 4 == 0 ? 900000 : 9000);
        uint8_t *b = malloc(t + 1); for (uint32_t k = 0; k < t; k++) b[k] = (uint8_t)azar();
        int troceado = i % 6 == 5;
        if (troceado) {                                                 /* a trozos, alternando con otro: queda en cadena de la FAT */
            char otro[96]; snprintf(otro, sizeof otro, "%s/relleno %02d", dirs[i % 5], i);
            for (uint32_t o = 0; o < t; o += 40000) { uint32_t n = t - o < 40000 ? t - o : 40000; exfat_append(&v, a[na].ruta, b + o, n); static const uint8_t relleno[4096] = { 1 }; exfat_append(&v, otro, relleno, 4096); }
            if (!t) exfat_write(&v, a[na].ruta, b, 0);
        } else CK(exfat_write(&v, a[na].ruta, b, t) == 0, "escribir %s", a[na].ruta);
        a[na].tam = t; a[na].crc = crc_buf(b, t); a[na].borrar = i % 2 == 0 || i % 5 == 3; a[na].troceado = troceado; free(b); na++;
    }
    for (int i = 0; i < na; i++) if (a[i].borrar) CK(exfat_remove(&v, a[i].ruta) == 0, "borrar %s", a[i].ruta);
    /* la carpeta /Viejo/dentro entera (primero lo de dentro, como hace Windows) */
    for (int i = 0; i < 30; i++) { char t[64]; snprintf(t, sizeof t, "/Viejo/dentro/relleno %02d", i); exfat_remove(&v, t); }
    for (int i = 0; i < na; i++) if (!a[i].borrar && !strncmp(a[i].ruta, "/Viejo/dentro/", 14)) { CK(exfat_remove(&v, a[i].ruta) == 0, "borrar"); a[i].borrar = 1; }
    int rd_ = exfat_remove(&v, "/Viejo/dentro");
    CK(rd_ == 0, "borrar la carpeta: %d", rd_);
    /* uno borrado y su sitio ocupado despues por otro */
    uint8_t *z = malloc(300000); memset(z, 0x5A, 300000);
    CK(exfat_write(&v, "/Otra/pisado.bin", z, 300000) == 0, "pisado"); uint32_t crc_pisado = crc_buf(z, 300000);
    CK(exfat_remove(&v, "/Otra/pisado.bin") == 0, "borrar pisado");
    memset(z, 0xA5, 300000); CK(exfat_write(&v, "/Otra2/nuevo.bin", z, 300000) == 0, "nuevo");
    free(z);
    exfat_umount(&v);
    io.read = lee; io.sectores = g_mem_n / 512u; io.alloc = al; io.free = li;
    struct mr_lista l; memset(&l, 0, sizeof l); l.alloc = al; l.free = li;
    int r = mr_busca(&io, &l);
    CK(r > 0 && l.tipo == MN_EXFAT, "busca: %d", r);
    int vistos = 0, bien = 0;
    for (int i = 0; i < na; i++) {
        int hallado = -1;
        for (uint32_t k = 0; k < l.n; k++) if (!strcmp(mr_ruta(&l, k), a[i].ruta)) hallado = (int)k;
        if (!a[i].borrar) { CK(hallado < 0, "vivo listado como borrado: %s", a[i].ruta); continue; }
        vistos++;
        CK(hallado >= 0, "no aparece: %s", a[i].ruta);
        if (hallado < 0) continue;
        int mal; uint32_t c = crc_de(&l, (uint32_t)hallado, &mal);
        CK(l.it[hallado].tam == a[i].tam, "tamano %s", a[i].ruta);
        if (l.it[hallado].estado == MR_BUENO) { CK(c == a[i].crc, "contenido de un BUENO: %s", a[i].ruta); bien += c == a[i].crc; }
        if (!a[i].troceado) CK(l.it[hallado].estado == MR_BUENO, "seguido y libre: BUENO (%s: %s)", a[i].ruta, mr_estado_nombre(l.it[hallado].estado));
        else if (a[i].tam > 40000) CK(l.it[hallado].nota == MR_NOTA_SUPUESTO || l.it[hallado].estado == MR_DUDOSO, "troceado: supuesto (%s)", a[i].ruta);
    }
    int pis = -1; for (uint32_t k = 0; k < l.n; k++) if (!strcmp(mr_ruta(&l, k), "/Otra/pisado.bin")) pis = (int)k;
    CK(pis >= 0, "pisado aparece");
    if (pis >= 0) { int mal; uint32_t c = crc_de(&l, (uint32_t)pis, &mal); CK(l.it[pis].estado == MR_DUDOSO || c == crc_pisado, "pisado: DUDOSO, nunca BUENO con otros datos"); }
    printf("  exFAT (el de SOMA): %d borrados, %d buenos con su contenido, el pisado dudoso, los vivos no salen\n", vistos, bien);
    mr_libera(&l); free(g_mem); g_mem = 0;
    /* un disco pequeno: lo borrado se ocupa por fuerza con lo nuevo */
    g_mem_n = 16u << 20; g_mem = calloc(1, g_mem_n);
    CK(exfat_format(&xio, 0, g_mem_n / 512u, "PEQUENO", 1) == 0 && exfat_mount(&v, &xio, 0, g_mem_n / 512u) == 0, "pequeno");
    uint8_t *g = malloc(14u << 20); memset(g, 0x11, 14u << 20);
    exfat_mkdir(&v, "/a"); exfat_mkdir(&v, "/b");
    CK(exfat_write(&v, "/a/viejo.bin", g, 6u << 20) == 0, "viejo");
    CK(exfat_remove(&v, "/a/viejo.bin") == 0, "borrar viejo");
    memset(g, 0x22, 14u << 20);
    CK(exfat_write(&v, "/b/nuevo.bin", g, 12u << 20) == 0, "nuevo grande");
    free(g); exfat_umount(&v);
    io.sectores = g_mem_n / 512u;
    memset(&l, 0, sizeof l); l.alloc = al; l.free = li;
    CK(mr_busca(&io, &l) == 1 && !strcmp(mr_ruta(&l, 0), "/a/viejo.bin") && l.it[0].estado == MR_DUDOSO && l.it[0].nota == MR_NOTA_OCUPADO, "ocupado: DUDOSO");
    printf("  exFAT: lo que ya ocupa otro archivo sale DUDOSO\n");
    mr_libera(&l); free(g_mem); g_mem = 0;
    return fallos;
}

int main(int argc, char **argv)
{
    if (argc >= 2 && !strcmp(argv[1], "--exfat")) { int f = exfat_prueba(); printf(f ? "exfat: %d FALLOS\n" : "exfat: bien\n", f); return f ? 1 : 0; }
    if (argc < 3) { fprintf(stderr, "uso: t IMG --busca|--recupera DIR|--robusto\n"); return 2; }
    g_f = fopen(argv[1], "rb"); if (!g_f) { perror(argv[1]); return 2; }
    fseeko(g_f, 0, SEEK_END); g_tam = (uint64_t)ftello(g_f);
    io.read = lee; io.sectores = g_tam / 512u; io.alloc = al; io.free = li;
    for (int i = 2; i < argc; i++) if (!strcmp(argv[i], "--malos") && i + 1 < argc) { unsigned long long a, b; if (sscanf(argv[i + 1], "%llu-%llu", &a, &b) == 2) { g_malo_a = a; g_malo_b = b; } }
    if (!strcmp(argv[2], "--busca")) return busca(0);
    if (!strcmp(argv[2], "--robusto")) return busca(1);
    if (!strcmp(argv[2], "--recupera") && argc >= 4) return recupera(argv[3]);
    return 2;
}
