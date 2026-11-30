/* SOMA_420_EXT4W: escribir en ext4 (src/core/ext4w.c) contra imagenes de mke2fs. Lo maneja tests/test_ext4w_420.py, que despues
 * pasa e2fsck -fn y saca lo escrito con debugfs para compararlo.
 *   t IMG --copia DIR RUTA [semilla]   copia la carpeta DIR del anfitrion a RUTA del ext4 (trozos de tamano al azar, con fecha)
 *   t IMG --borra RUTA...              borra esos archivos
 *   t IMG --llena RUTA                 escribe archivos en RUTA hasta que no quepa (y borra el ultimo, a medias)
 *   t IMG --abre                       solo abrir para escribir: "SI" o "NO motivo"
 *   t IMG --mkdir RUTA                 una carpeta */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <dirent.h>
#include <sys/stat.h>
#include "ext4w.h"

static FILE *g_f; static uint64_t g_tam;
static int lee(void *c, uint64_t lba, uint32_t n, void *b) { (void)c; if ((lba + n) * 512u > g_tam || fseeko(g_f, (off_t)(lba * 512u), SEEK_SET)) return -1; return fread(b, 1, (size_t)n * 512u, g_f) == (size_t)n * 512u ? 0 : -1; }
static int escribe(void *c, uint64_t lba, uint32_t n, const void *b) { (void)c; if ((lba + n) * 512u > g_tam || fseeko(g_f, (off_t)(lba * 512u), SEEK_SET)) return -1; return fwrite(b, 1, (size_t)n * 512u, g_f) == (size_t)n * 512u ? 0 : -1; }
static uint32_t ahora(void) { return 1764500000u; }
static void *al(uint32_t n) { return malloc(n ? n : 1); }
static uint64_t semilla = 420;
static uint32_t azar(void) { semilla = semilla * 6364136223846793005ULL + 1442695040888963407ULL; return (uint32_t)(semilla >> 33); }
static struct ext4_vol V; static struct ext4w E;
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
            int k = ext4w_mkdir(&E, r); if (k) { printf("E mkdir %s: %s\n", r, ext4w_error(k)); errores++; if (k == EXT4W_E_LLENO) { closedir(d); return k; } continue; }
            int x = copia(h, r); if (x == EXT4W_E_LLENO) { closedir(d); return x; }
            continue;
        }
        if (!S_ISREG(st.st_mode)) continue;
        static struct ext4w_arch a;
        int k = ext4w_crea(&E, r, &a);
        if (k) { printf("E crea %s: %s\n", r, ext4w_error(k)); errores++; if (k == EXT4W_E_LLENO) { closedir(d); return k; } continue; }
        FILE *f = fopen(h, "rb"); static uint8_t buf[1 << 20];
        for (;;) {
            uint32_t want = 1 + azar() % (azar() % 2 ? 4096 : sizeof buf);
            size_t n = fread(buf, 1, want, f); if (!n) break;
            k = ext4w_escribe(&E, &a, buf, (uint32_t)n);
            if (k) { printf("E escribe %s: %s\n", r, ext4w_error(k)); errores++; break; }
        }
        fclose(f);
        int t = ext4w_termina(&E, &a);
        if (t && !k) { printf("E termina %s: %s\n", r, ext4w_error(t)); errores++; }
        if (k || t) { int b = ext4w_borra(&E, r); if (b) { printf("E borra lo que quedo a medias %s: %s\n", r, ext4w_error(b)); errores++; } }
        if (k == EXT4W_E_LLENO || t == EXT4W_E_LLENO) { closedir(d); return EXT4W_E_LLENO; }
        if (k || t) continue;
        k = ext4w_fecha(&E, r, (int64_t)st.st_mtime);
        if (k) { printf("E fecha %s: %s\n", r, ext4w_error(k)); errores++; }
    }
    closedir(d);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    g_f = fopen(argv[1], "r+b"); if (!g_f) return 2;
    fseeko(g_f, 0, SEEK_END); g_tam = (uint64_t)ftello(g_f);
    struct ext4_io io = { lee, 0, al, free };
    int r = ext4_mount(&V, &io);
    if (r) { printf("NO montar %s\n", ext4_strerror(r)); return 1; }
    struct ext4w_io w = { escribe, 0, ahora };
    r = ext4w_abre(&E, &V, &w);
    if (!strcmp(argv[2], "--abre")) { if (r) printf("NO %s\n", r == EXT4W_E_NO ? E.motivo : ext4w_error(r)); else printf("SI\n"); ext4w_cierra(&E); return 0; }
    if (r) { printf("NO %s\n", r == EXT4W_E_NO ? E.motivo : ext4w_error(r)); return 1; }
    if (!strcmp(argv[2], "--copia") && argc >= 5) {
        if (argc >= 6) semilla = (uint64_t)atoll(argv[5]);
        r = ext4w_mkdir(&E, argv[4]);
        if (r) printf("E mkdir %s: %s\n", argv[4], ext4w_error(r));
        else r = copia(argv[3], argv[4]);
        printf("R %d %s errores %d libre %llu\n", r, ext4w_error(r), errores, (unsigned long long)ext4w_libre(&E));
    } else if (!strcmp(argv[2], "--borra")) {
        for (int i = 3; i < argc; i++) { r = ext4w_borra(&E, argv[i]); printf("borra %s: %s\n", argv[i], ext4w_error(r)); }
    } else if (!strcmp(argv[2], "--elimina") || !strcmp(argv[2], "--elimina1")) {   /* SOMA_422_EXT4W: borrar cualquier cosa */
        for (int i = 3; i < argc; i++) { uint32_t n = 0; r = ext4w_elimina(&E, argv[i], argv[2][9] != '1', 0, &n); printf("elimina %s: %s (%u)\n", argv[i], ext4w_error(r), n); }
    } else if (!strcmp(argv[2], "--mkdir") && argc >= 4) {
        r = ext4w_mkdir(&E, argv[3]); printf("mkdir %s: %s\n", argv[3], ext4w_error(r));
    } else if (!strcmp(argv[2], "--llena") && argc >= 4) {
        r = ext4w_mkdir(&E, argv[3]);
        static uint8_t buf[1 << 20]; for (uint32_t i = 0; i < sizeof buf; i++) buf[i] = (uint8_t)azar();
        int n = 0;
        for (; !r; n++) {
            char p[512]; snprintf(p, sizeof p, "%s/lleno%05d.bin", argv[3], n);
            static struct ext4w_arch a;
            r = ext4w_crea(&E, p, &a); if (r) break;
            for (int k = 0; k < 3 && !r; k++) r = ext4w_escribe(&E, &a, buf, sizeof buf);
            int t = ext4w_termina(&E, &a); if (!r) r = t;
            if (r == EXT4W_E_LLENO) { int b = ext4w_borra(&E, p); printf("el ultimo, a medias, borrado: %s\n", ext4w_error(b)); }
        }
        printf("R %d %s archivos %d libre %llu\n", r, ext4w_error(r), n, (unsigned long long)ext4w_libre(&E));
    }
    ext4w_cierra(&E);
    ext4_unmount(&V);
    fclose(g_f);
    return 0;
}
