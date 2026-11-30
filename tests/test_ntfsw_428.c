/* SOMA_428_NTFSW: escribir en NTFS (src/core/ntfsw.c) contra imagenes de mkntfs. Lo maneja tests/test_ntfsw_428.py, que despues
 * lo comprueba con ntfs-3g (ntfsls, ntfscat, ntfsresize, ntfsfix) y con el lector de SOMA.
 *   t IMG --copia DIR RUTA [semilla [N]]  copia la carpeta DIR del anfitrion a RUTA (trozos de tamano al azar, con fecha);
 *                                      con N, la escritura numero N falla (una sola vez): el volumen tiene que quedar sucio
 *   t IMG --muchos RUTA N              N archivos pequenos en RUTA (nombres al azar: el arbol del indice se parte)
 *   t IMG --llena RUTA                 archivos de 3 MiB hasta que no cabe (el ultimo, a medias, se descarta)
 *   t IMG --abre                       solo abrir para escribir: "SI" o "NO motivo"
 *   t IMG --pon RUTA ARCHIVO           un archivo del anfitrion en RUTA: "bien" o el error
 *   t IMG --mkdir RUTA...              carpetas: "bien" o el error
 *   t IMG --existe RUTA...             1 archivo, 2 carpeta, 0 no esta
 *   t IMG --entrelaza RUTA KIB         dos archivos (a.bin y b.bin) escritos a la vez, de cluster en cluster: muy troceados;
 *                                      el byte i de cada uno es patron(i, 0 o 1) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <dirent.h>
#include <sys/stat.h>
#include "ntfsw.h"

static FILE *g_f; static uint64_t g_tam;
static int lee(void *c, uint64_t lba, uint32_t n, void *b) { (void)c; if ((lba + n) * 512u > g_tam || fseeko(g_f, (off_t)(lba * 512u), SEEK_SET)) return -1; return fread(b, 1, (size_t)n * 512u, g_f) == (size_t)n * 512u ? 0 : -1; }
static long g_n, g_falla;
static int escribe(void *c, uint64_t lba, uint32_t n, const void *b) { (void)c; if (++g_n == g_falla) return -1; if ((lba + n) * 512u > g_tam || fseeko(g_f, (off_t)(lba * 512u), SEEK_SET)) return -1; return fwrite(b, 1, (size_t)n * 512u, g_f) == (size_t)n * 512u ? 0 : -1; }
static uint64_t ahora(void) { return 1764500000u; }
static void *al(uint32_t n) { return malloc(n ? n : 1); }
static uint64_t semilla = 428;
static uint32_t azar(void) { semilla = semilla * 6364136223846793005ULL + 1442695040888963407ULL; return (uint32_t)(semilla >> 33); }
static struct ntfs_vol V; static struct ntfsw E;
static uint8_t patron(uint64_t i, int x) { return (uint8_t)((i >> 9) * 131u + i * 7u + (uint64_t)x * 61u); }
static int errores;

static int copia(const char *dir, const char *dst)
{
    DIR *d = opendir(dir); if (!d) return -1;
    struct dirent *de;
    while ((de = readdir(d))) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
        char h[8192], r[8192]; snprintf(h, sizeof h, "%s/%s", dir, de->d_name); snprintf(r, sizeof r, "%s/%s", dst, de->d_name);
        struct stat st; if (lstat(h, &st)) continue;
        if (S_ISDIR(st.st_mode)) {
            int k = ntfsw_mkdir(&E, r); if (k) { printf("E mkdir %s: %s\n", r, ntfsw_error(k)); errores++; if (k == NTFSW_E_LLENO) { closedir(d); return k; } continue; }
            int x = copia(h, r); if (x == NTFSW_E_LLENO) { closedir(d); return x; }
            continue;
        }
        if (!S_ISREG(st.st_mode)) continue;
        static struct ntfsw_arch a;
        int k = ntfsw_crea(&E, r, &a);
        if (k) { printf("E crea %s: %s\n", r, ntfsw_error(k)); errores++; if (k == NTFSW_E_LLENO) { closedir(d); return k; } continue; }
        FILE *f = fopen(h, "rb"); static uint8_t buf[1 << 20];
        for (;;) {
            uint32_t want = 1 + azar() % (azar() % 2 ? 4096 : sizeof buf);
            size_t n = fread(buf, 1, want, f); if (!n) break;
            k = ntfsw_escribe(&E, &a, buf, (uint32_t)n);
            if (k) { printf("E escribe %s: %s\n", r, ntfsw_error(k)); errores++; break; }
        }
        fclose(f);
        if (k) { ntfsw_descarta(&E, &a); if (k == NTFSW_E_LLENO) { closedir(d); return k; } continue; }
        k = ntfsw_termina(&E, &a);
        if (k) { printf("E termina %s: %s\n", r, ntfsw_error(k)); errores++; if (k == NTFSW_E_LLENO) { closedir(d); return k; } continue; }
        k = ntfsw_fecha(&E, r, (int64_t)st.st_mtime);
        if (k) { printf("E fecha %s: %s\n", r, ntfsw_error(k)); errores++; }
    }
    closedir(d);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    g_f = fopen(argv[1], "r+b"); if (!g_f) return 2;
    fseeko(g_f, 0, SEEK_END); g_tam = (uint64_t)ftello(g_f);
    struct ntfs_io io = { lee, 0, al, free };
    int r = ntfs_mount(&V, &io);
    if (r) { printf("NO montar %s\n", ntfs_strerror(r)); return 1; }
    struct ntfsw_io w = { escribe, 0, ahora };
    r = ntfsw_abre(&E, &V, &w);
    if (!strcmp(argv[2], "--abre")) { if (r) printf("NO %s\n", r == NTFSW_E_NO ? E.motivo : ntfsw_error(r)); else printf("SI\n"); ntfsw_cierra(&E); ntfs_unmount(&V); return 0; }
    if (r) { printf("NO %s\n", r == NTFSW_E_NO ? E.motivo : ntfsw_error(r)); return 1; }
    if (!strcmp(argv[2], "--copia") && argc >= 5) {
        if (argc >= 6) semilla = (uint64_t)atoll(argv[5]);
        if (argc >= 7) g_falla = atol(argv[6]);
        r = ntfsw_mkdir(&E, argv[4]);
        if (r) printf("E mkdir %s: %s\n", argv[4], ntfsw_error(r));
        else r = copia(argv[3], argv[4]);
        printf("R %d %s errores %d libre %llu escrituras %ld%s\n", r, ntfsw_error(r), errores, (unsigned long long)ntfsw_libre(&E), g_n, E.roto ? " roto" : "");
    } else if (!strcmp(argv[2], "--muchos") && argc >= 5) {
        r = ntfsw_mkdir(&E, argv[3]);
        int n = atoi(argv[4]), hechos = 0;
        for (int i = 0; i < n && !r; i++) {
            char p[512], nom[80]; int l = 3 + (int)(azar() % 40);
            for (int j = 0; j < l; j++) nom[j] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-"[azar() % 64];
            nom[l] = 0;
            snprintf(p, sizeof p, "%s/%s_%05d.txt", argv[3], nom, i);
            static struct ntfsw_arch a;
            r = ntfsw_crea(&E, p, &a); if (r) { printf("E crea %s: %s\n", p, ntfsw_error(r)); break; }
            char t[64]; int tl = snprintf(t, sizeof t, "archivo %d\n", i);
            r = ntfsw_escribe(&E, &a, t, (uint32_t)tl); if (!r) r = ntfsw_termina(&E, &a); else ntfsw_descarta(&E, &a);
            if (r) { printf("E %s: %s\n", p, ntfsw_error(r)); break; }
            hechos++;
        }
        printf("R %d %s hechos %d\n", r, ntfsw_error(r), hechos);
    } else if (!strcmp(argv[2], "--pon") && argc >= 5) {
        FILE *f = fopen(argv[4], "rb"); if (!f) return 2;
        static uint8_t buf[1 << 16]; static struct ntfsw_arch a; size_t n;
        r = ntfsw_crea(&E, argv[3], &a);
        while (!r && (n = fread(buf, 1, sizeof buf, f)) > 0) r = ntfsw_escribe(&E, &a, buf, (uint32_t)n);
        fclose(f);
        if (!r) r = ntfsw_termina(&E, &a); else if (a.ok) ntfsw_descarta(&E, &a);
        printf("%s: %s\n", argv[3], ntfsw_error(r));
    } else if (!strcmp(argv[2], "--existe") && argc >= 4) {
        for (int i = 3; i < argc; i++) {
            uint64_t k = 0; int q = ntfsw_registro(&E, argv[i], &k); uint8_t c[8]; int64_t l = q ? -1 : ntfs_read_mref(&V, k, 0, c, sizeof c);
            printf("%s: %d %lld\n", argv[i], ntfsw_existe(&E, argv[i]), (long long)l);
        }
    } else if (!strcmp(argv[2], "--mkdir") && argc >= 4) {
        for (int i = 3; i < argc; i++) { r = ntfsw_mkdir(&E, argv[i]); printf("%s: %s\n", argv[i], ntfsw_error(r)); }
    } else if (!strcmp(argv[2], "--entrelaza") && argc >= 5) {
        r = ntfsw_mkdir(&E, argv[3]);
        uint64_t tam = (uint64_t)atoll(argv[4]) * 1024u, hecho = 0;
        static struct ntfsw_arch a[2]; char p[2][512];
        for (int x = 0; x < 2 && !r; x++) { snprintf(p[x], sizeof p[x], "%s/%c.bin", argv[3], 'a' + x); r = ntfsw_crea(&E, p[x], &a[x]); }
        static uint8_t buf[65536];
        while (!r && hecho < tam) {
            uint32_t k = E.cl; if (k > tam - hecho) k = (uint32_t)(tam - hecho);
            for (int x = 0; x < 2 && !r; x++) { for (uint32_t i = 0; i < k; i++) buf[i] = patron(hecho + i, x); r = ntfsw_escribe(&E, &a[x], buf, k); }
            hecho += k;
        }
        for (int x = 0; x < 2; x++) {
            int q = r ? r : ntfsw_termina(&E, &a[x]);
            if (r && a[x].ok) ntfsw_descarta(&E, &a[x]);
            printf("%s: %s\n", p[x], ntfsw_error(q));
        }
    } else if (!strcmp(argv[2], "--llena") && argc >= 4) {
        r = ntfsw_mkdir(&E, argv[3]);
        static uint8_t buf[1 << 20]; for (uint32_t i = 0; i < sizeof buf; i++) buf[i] = (uint8_t)azar();
        int n = 0;
        for (; !r; n++) {
            char p[512]; snprintf(p, sizeof p, "%s/lleno%05d.bin", argv[3], n);
            static struct ntfsw_arch a;
            r = ntfsw_crea(&E, p, &a); if (r) break;
            for (int k = 0; k < 3 && !r; k++) r = ntfsw_escribe(&E, &a, buf, sizeof buf);
            if (r) { ntfsw_descarta(&E, &a); printf("el ultimo, a medias, descartado\n"); break; }
            r = ntfsw_termina(&E, &a);
        }
        printf("R %d %s archivos %d libre %llu\n", r, ntfsw_error(r), n, (unsigned long long)ntfsw_libre(&E));
    }
    ntfsw_cierra(&E);
    ntfs_unmount(&V);
    fclose(g_f);
    return 0;
}
