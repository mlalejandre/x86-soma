/* SOMA_413_MINERO: el corazon de El Minero (src/core/minero_core.c) contra imagenes de verdad. Lo maneja tests/test_minero_413.py.
 *   t IMG [--lba N] --lista                    recorre el volumen: "V tipo etiqueta", y D|F|L <tab> ruta <tab> tamano <tab> crc32
 *   t IMG [--lba N] --copia RUTA DIR [op...]   copia RUTA a la carpeta DIR del anfitrion (que se porta como exFAT: no distingue
 *                                              mayusculas) y escribe los contadores y el informe. op: --malos A-B (sectores que
 *                                              fallan), --libre BYTES, --cancela-tras N (escrituras), --sin-verificar
 *   t IMG [--lba N] --robusto                  abrir y recorrer una imagen estropeada: solo que no casque (ASan)
 *   t --hazexfat IMG MIB DIR                   crea un exFAT con lo que hay en DIR (con el exfat.c de SOMA)
 *   t --piezas                                 piezas sueltas */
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
#include "minero_core.h"

static FILE *g_f; static uint64_t g_lba, g_tam, g_malo_a = 1, g_malo_b = 0; static long g_lecturas_malas;
static int lee(void *ctx, uint64_t lba, uint32_t n, void *buf)
{
    (void)ctx;
    if (n == 0 || n > 128) return -1;
    uint64_t abs = g_lba + lba;
    if (abs <= g_malo_b && abs + n > g_malo_a) { g_lecturas_malas++; return -1; }
    if ((abs + n) * 512u > g_tam) return -1;
    if (fseeko(g_f, (off_t)(abs * 512u), SEEK_SET)) return -1;
    return fread(buf, 1, (size_t)n * 512u, g_f) == (size_t)n * 512u ? 0 : -1;
}
static void *al(uint32_t n) { return malloc(n ? n : 1); }
static void li(void *p) { free(p); }

/* ---------------------------------------------------------------- destino: una carpeta del anfitrion, como si fuera exFAT */
static char g_raiz[4096]; static uint64_t g_libre; static long g_escrituras, g_cancela_tras = -1; static struct mn_copia *g_c;
static void host(const char *ruta, char *o) { snprintf(o, 8192, "%s%s%s", g_raiz, ruta[0] == '/' ? "" : "/", ruta); }
/* exFAT no distingue mayusculas: hay algo si en la carpeta hay un nombre igual sin mirar mayusculas (ASCII) */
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
    if (g_cancela_tras >= 0 && ++g_escrituras > g_cancela_tras && g_c) g_c->cancelar = 1;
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
static uint64_t d_libre(void *u) { (void)u; return g_libre; }
static int d_borra(void *u, const char *ruta) { (void)u; char h[8192]; host(ruta, h); return unlink(h); }

/* ---------------------------------------------------------------- recorrer */
static uint32_t crc(uint32_t c, const void *p, size_t n) { return mn_crc32(c, p, (uint32_t)n); }
static struct mn_vol V; static int g_robusto; static long g_err;
struct hijo { char n[MN_NOMBRE]; uint8_t dir, enl, esp; };
struct lista { struct hijo *h; int n, cap; };
static int junta(void *u, const struct mn_ent *e)
{
    struct lista *L = u;
    if (L->n == L->cap) { L->cap = L->cap ? L->cap * 2 : 64; L->h = realloc(L->h, (size_t)L->cap * sizeof *L->h); }
    snprintf(L->h[L->n].n, MN_NOMBRE, "%s", e->nombre); L->h[L->n].dir = e->carpeta; L->h[L->n].enl = e->enlace; L->h[L->n].esp = e->especial; L->n++;
    return 0;
}
static uint8_t g_buf[1 << 20];
static void recorre(const char *ruta, int nivel)
{
    if (nivel > 40) return;
    struct lista L = { 0, 0, 0 };
    int r = mn_lista(&V, ruta, junta, &L);
    if (r < 0) { g_err++; if (!g_robusto) printf("E\t%s\t%s\n", ruta, mn_error(r)); free(L.h); return; }
    for (int i = 0; i < L.n; i++) {
        char sub[MN_RUTA * 2]; snprintf(sub, sizeof sub, "%s/%s", ruta, L.h[i].n);
        if (L.h[i].dir) { if (!g_robusto) printf("D\t%s\t0\t0\n", sub); recorre(sub, nivel + 1); continue; }
        if (L.h[i].esp) continue;
        static struct mn_arch a;
        if (mn_abre_arch(&V, sub, &a)) { g_err++; if (!g_robusto) printf("E\t%s\tabrir\n", sub); continue; }
        static const uint32_t trozos[] = { 1u << 20, 4097, 511, 65536, 70001, 12345 };
        uint32_t c = 0, k = (uint32_t)i; uint64_t off = 0; int mal = 0;
        while (off < a.e.tam) {
            int64_t n = mn_lee(&V, &a, off, g_buf, trozos[k++ % 6]);
            if (n <= 0) { mal = 1; break; }
            c = crc(c, g_buf, (size_t)n); off += (uint64_t)n;
            if (g_robusto && off > (32u << 20)) break;
        }
        if (mal) { g_err++; if (!g_robusto) printf("E\t%s\tleer\n", sub); continue; }
        if (!g_robusto) printf("%c\t%s\t%llu\t%08x\n", L.h[i].enl ? 'L' : 'F', sub, (unsigned long long)a.e.tam, c);
    }
    free(L.h);
}

/* ---------------------------------------------------------------- exFAT desde una carpeta (para las pruebas) */
static FILE *g_w;
static int xr(void *c, uint64_t l, uint32_t n, void *b) { (void)c; fseeko(g_w, (off_t)(l * 512), SEEK_SET); return fread(b, 1, n * 512u, g_w) == n * 512u ? 0 : -1; }
static int xw(void *c, uint64_t l, uint32_t n, const void *b) { (void)c; fseeko(g_w, (off_t)(l * 512), SEEK_SET); return fwrite(b, 1, n * 512u, g_w) == n * 512u ? 0 : -1; }
static uint32_t xnow(void) { return (uint32_t)(((2024 - 1980) << 9 | 5 << 5 | 17) << 16 | (12 << 11 | 30 << 5)); }
static int mete(struct exfat_vol *x, const char *dir, const char *dst)
{
    DIR *d = opendir(dir); if (!d) return -1;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char h[8192], r[8192]; snprintf(h, sizeof h, "%s/%s", dir, e->d_name); snprintf(r, sizeof r, "%s/%s", dst, e->d_name);
        struct stat st; if (lstat(h, &st)) continue;
        if (S_ISDIR(st.st_mode)) { if (exfat_mkdir(x, r)) { closedir(d); return -2; } if (mete(x, h, r)) { closedir(d); return -3; } }
        else if (S_ISREG(st.st_mode)) {
            FILE *f = fopen(h, "rb"); uint8_t *b = malloc((size_t)st.st_size + 1); size_t n = fread(b, 1, (size_t)st.st_size, f); fclose(f);
            int k = exfat_write(x, r, b, n); free(b); if (k) { fprintf(stderr, "exfat_write %s: %d\n", r, k); closedir(d); return -4; }
        }
    }
    closedir(d); return 0;
}

static int fallos, n_ck;
#define CK(c) do { n_ck++; if (!(c)) { fallos++; fprintf(stderr, "FALLA %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static int ex_set[64][MN_NOMBRE]; static int n_ex;
static int ex_existe(void *u, const char *ruta) { (void)u; for (int i = 0; i < n_ex; i++) if (!strcasecmp((char *)ex_set[i], ruta)) return 1; return 0; }
static int piezas(void)
{
    char o[MN_NOMBRE];
    CK(!mn_nombre_seguro("normal.txt", o, sizeof o) && !strcmp(o, "normal.txt"));
    CK(mn_nombre_seguro("a:b*c?.txt", o, sizeof o) && !strcmp(o, "a_b_c_.txt"));
    CK(mn_nombre_seguro("con<>|\"\\.txt", o, sizeof o) && !strcmp(o, "con_____.txt"));    /* los raros (no es CON: lleva mas) */
    CK(mn_nombre_seguro("CON", o, sizeof o) && !strcmp(o, "_CON"));
    CK(mn_nombre_seguro("lpt1.doc", o, sizeof o) && !strcmp(o, "_lpt1.doc"));
    CK(!mn_nombre_seguro("console.txt", o, sizeof o) && !strcmp(o, "console.txt"));
    CK(!mn_nombre_seguro("COM10", o, sizeof o));
    CK(mn_nombre_seguro("acaba en punto.", o, sizeof o) && !strcmp(o, "acaba en punto_"));
    CK(mn_nombre_seguro("espacio ", o, sizeof o) && !strcmp(o, "espacio_"));
    CK(mn_nombre_seguro("", o, sizeof o) && !strcmp(o, "_"));
    CK(mn_nombre_seguro("tab\there", o, sizeof o) && !strcmp(o, "tab_here"));
    CK(!mn_nombre_seguro("ni\303\261o \360\237\230\200.txt", o, sizeof o) && !strcmp(o, "ni\303\261o \360\237\230\200.txt"));   /* UTF-8 bueno */
    CK(mn_nombre_seguro("mal\377utf8", o, sizeof o) && !strcmp(o, "mal_utf8"));
    CK(mn_nombre_seguro("corto\303", o, sizeof o) && !strcmp(o, "corto_"));            /* UTF-8 cortado */
    { char largo[700]; memset(largo, 'x', 600); largo[600] = 0;                          /* 255 caracteres como mucho */
      CK(mn_nombre_seguro(largo, o, sizeof o) && strlen(o) == 255); }
    { char largo[1200]; int k = 0; for (int i = 0; i < 300; i++) { largo[k++] = '\303'; largo[k++] = '\261'; } largo[k] = 0;
      CK(mn_nombre_seguro(largo, o, sizeof o) && strlen(o) == 510); }                    /* 255 enes (2 bytes cada una) */
    { char largo[1300]; int k = 0; for (int i = 0; i < 200; i++) { memcpy(largo + k, "\360\237\230\200", 4); k += 4; } largo[k] = 0;
      CK(mn_nombre_seguro(largo, o, sizeof o) && strlen(o) == 127 * 4); }                /* emoji = 2 unidades UTF-16 */
    /* nombres libres: "nombre (2).ext" */
    struct mn_dest d; memset(&d, 0, sizeof d); d.existe = ex_existe;
    char r[MN_RUTA];
    n_ex = 0; CK(mn_nombre_libre(&d, "/D", "foto.jpg", r, sizeof r) == 0 && !strcmp(r, "/D/foto.jpg"));
    strcpy((char *)ex_set[n_ex++], "/D/FOTO.JPG");
    CK(mn_nombre_libre(&d, "/D", "foto.jpg", r, sizeof r) == 1 && !strcmp(r, "/D/foto (2).jpg"));
    strcpy((char *)ex_set[n_ex++], "/D/foto (2).jpg");
    CK(mn_nombre_libre(&d, "/D", "foto.jpg", r, sizeof r) == 1 && !strcmp(r, "/D/foto (3).jpg"));
    strcpy((char *)ex_set[n_ex++], "/D/.bashrc");
    CK(mn_nombre_libre(&d, "/D", ".bashrc", r, sizeof r) == 1 && !strcmp(r, "/D/.bashrc (2)"));
    strcpy((char *)ex_set[n_ex++], "/D/sin extension");
    CK(mn_nombre_libre(&d, "/D", "sin extension", r, sizeof r) == 1 && !strcmp(r, "/D/sin extension (2)"));
    strcpy((char *)ex_set[n_ex++], "/D/a.tar.gz");
    CK(mn_nombre_libre(&d, "/D", "a.tar.gz", r, sizeof r) == 1 && !strcmp(r, "/D/a.tar (2).gz"));
    /* fechas DOS */
    CK(mn_dos_unix(((1980u - 1980u) << 9 | 1u << 5 | 1u) << 16) == 315532800);          /* 1 de enero de 1980 */
    CK(mn_dos_unix(((2024u - 1980u) << 9 | 2u << 5 | 29u) << 16 | (13u << 11 | 45u << 5 | 30u / 2u)) == 1709214330);   /* 29-2-2024 13:45:30 */
    CK(mn_dos_unix(0) == 0);
    /* reconocer */
    static uint8_t c[MN_CAB]; memset(c, 0, sizeof c);
    CK(mn_detecta(c, sizeof c) == MN_NADA && mn_detecta(c, 100) == MN_NADA);
    memcpy(c + 3, "-FVE-FS-", 8); CK(mn_detecta(c, sizeof c) == MN_BITLOCKER); memset(c, 0, sizeof c);
    memcpy(c, "LUKS\272\276", 6); CK(mn_detecta(c, sizeof c) == MN_LUKS); memset(c, 0, sizeof c);
    memcpy(c + 512, "LABELONE", 8); CK(mn_detecta(c, sizeof c) == MN_LVM); memset(c, 0, sizeof c);
    memcpy(c + 4086, "SWAPSPACE2", 10); CK(mn_detecta(c, sizeof c) == MN_SWAP); memset(c, 0, sizeof c);
    memcpy(c, "XFSB", 4); CK(mn_detecta(c, sizeof c) == MN_XFS); memset(c, 0, sizeof c);
    memcpy(c + 3, "ReFS", 4); CK(mn_detecta(c, sizeof c) == MN_REFS); memset(c, 0, sizeof c);
    memcpy(c + 32, "NXSB", 4); CK(mn_detecta(c, sizeof c) == MN_APFS); memset(c, 0, sizeof c);
    c[1024] = 'H'; c[1025] = '+'; CK(mn_detecta(c, sizeof c) == MN_HFS); memset(c, 0, sizeof c);
    memcpy(c + 3, "NTFS    ", 8); CK(mn_detecta(c, sizeof c) == MN_NTFS); memset(c, 0, sizeof c);
    memcpy(c + 3, "EXFAT   ", 8); CK(mn_detecta(c, sizeof c) == MN_EXFAT); memset(c, 0, sizeof c);
    c[0] = 0xEB; c[11] = 0; c[12] = 2; c[13] = 8; memcpy(c + 0x52, "FAT32   ", 8); c[510] = 0x55; c[511] = 0xAA;
    CK(mn_detecta(c, sizeof c) == MN_FAT);
    c[13] = 3; CK(mn_detecta(c, sizeof c) == MN_NADA);                                  /* sectores por cluster no es potencia de 2 */
    CK(!strcmp(mn_tipo_nombre(MN_BITLOCKER), "BitLocker") && !strcmp(mn_tipo_nombre(99), "?"));
    CK(mn_crc32(0, "123456789", 9) == 0xCBF43926u);
    printf("[minero_413 piezas] %d comprobaciones, %d fallos\n", n_ck, fallos);
    return fallos ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--piezas")) return piezas();
    if (argc > 4 && !strcmp(argv[1], "--hazexfat")) {
        uint64_t mib = strtoull(argv[3], 0, 10);
        g_w = fopen(argv[2], "w+b"); if (!g_w) return 2;
        if (ftruncate(fileno(g_w), (off_t)(mib << 20))) return 2;
        struct exfat_io io = { xr, xw, 0, al, li, xnow };
        if (exfat_format(&io, 0, (mib << 20) / 512, "MINERO", 0x12345678u)) { fprintf(stderr, "format\n"); return 3; }
        static struct exfat_vol x;
        if (exfat_mount(&x, &io, 0, (mib << 20) / 512)) { fprintf(stderr, "mount\n"); return 3; }
        int r = mete(&x, argv[4], ""); exfat_umount(&x); fclose(g_w);
        return r ? 4 : 0;
    }
    if (argc < 3) { fprintf(stderr, "uso: ver el comentario del principio\n"); return 2; }
    int i = 2;
    if (!strcmp(argv[i], "--lba") && argc > i + 2) { g_lba = strtoull(argv[i + 1], 0, 10); i += 2; }
    g_f = fopen(argv[1], "rb"); if (!g_f) { perror(argv[1]); return 2; }
    fseeko(g_f, 0, SEEK_END); g_tam = (uint64_t)ftello(g_f);
    struct mn_io io = { lee, 0, g_tam / 512u - g_lba, al, li };
    g_robusto = !strcmp(argv[i], "--robusto");
    int e = mn_abre(&V, &io);
    if (e) { if (!g_robusto) printf("M\t%s\n", mn_error(e)); fclose(g_f); return g_robusto ? 0 : 1; }
    if (!strcmp(argv[i], "--lista") || g_robusto) {
        if (!g_robusto) printf("V\t%s\t%s\t%u\n", mn_tipo_nombre(V.tipo), V.etiqueta, V.aviso);
        recorre("", 0);
        mn_cierra(&V); fclose(g_f);
        return 0;
    }
    if (!strcmp(argv[i], "--copia") && argc > i + 2) {
        const char *ruta = argv[i + 1]; snprintf(g_raiz, sizeof g_raiz, "%s", argv[i + 2]);
        static struct mn_copia c; memset(&c, 0, sizeof c); g_c = &c;
        static char log[1 << 20];
        struct mn_dest d = { 0, d_mkdir, d_existe, d_escribe, d_lee, d_libre, d_borra };
        c.v = &V; c.d = &d; snprintf(c.destino, sizeof c.destino, "/Minero"); c.verificar = 1;
        c.log = log; c.log_cap = sizeof log; c.buf_tam = 256 * 1024; c.buf = malloc(c.buf_tam); c.vbuf = malloc(c.buf_tam);
        for (int k = i + 3; k < argc; k++) {
            if (!strcmp(argv[k], "--malos") && k + 1 < argc) { sscanf(argv[++k], "%llu-%llu", (unsigned long long *)&g_malo_a, (unsigned long long *)&g_malo_b); }
            else if (!strcmp(argv[k], "--libre") && k + 1 < argc) g_libre = strtoull(argv[++k], 0, 10);
            else if (!strcmp(argv[k], "--cancela-tras") && k + 1 < argc) g_cancela_tras = strtol(argv[++k], 0, 10);
            else if (!strcmp(argv[k], "--sin-verificar")) c.verificar = 0;
        }
        int r0 = mn_copia_cuenta(&c, ruta);
        int r = mn_copia(&c, ruta);
        mn_copia_informe(&c);
        printf("R\t%d\t%d\n", r0, r);
        printf("C\t%u\t%u\t%llu\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%llu\n", c.arch_total, c.arch_hechos, (unsigned long long)c.bytes_total,
               (unsigned long long)c.bytes_hechos, c.carpetas, c.errores, c.saltados, c.renombrados, c.verificados, c.parciales,
               (unsigned long long)c.ilegibles);
        printf("%s", log);
        mn_cierra(&V); fclose(g_f); free(c.buf); free(c.vbuf);
        return 0;
    }
    return 2;
}
