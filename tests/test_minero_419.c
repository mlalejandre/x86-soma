/* SOMA_419_MINERO: lo copiado y lo recuperado conserva la fecha del original. Lo maneja tests/test_minero_419.py.
 *   t --piezas          mn_unix_dos <-> mn_dos_unix, y exfat_fecha (escribir, leer, montar otra vez)
 *   t IMG               copia todo IMG (NTFS, ext4, FAT, exFAT) con minero_core a un exFAT en memoria (el exfat.c de SOMA) y mira
 *                       que cada archivo copiado tiene la fecha del original */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "minero_core.h"

static int fallos, vistos;
#define CK(c, ...) do { if (!(c)) { fallos++; printf("FALLA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void *al(uint32_t n) { return malloc(n ? n : 1); }
static void li(void *p) { free(p); }

/* el destino: un exFAT en memoria */
static uint8_t *g_x; static uint64_t g_xn;
static int xr(void *c, uint64_t l, uint32_t n, void *b) { (void)c; if ((l + n) * 512u > g_xn) return -1; memcpy(b, g_x + l * 512u, (size_t)n * 512u); return 0; }
static int xw(void *c, uint64_t l, uint32_t n, const void *b) { (void)c; if ((l + n) * 512u > g_xn) return -1; memcpy(g_x + l * 512u, b, (size_t)n * 512u); return 0; }
static uint32_t ahora(void) { return (46u << 25) | (11u << 21) | (30u << 16); }
static struct exfat_vol X;
static int d_mkdir(void *u, const char *r) { (void)u; int e = exfat_mkdir(&X, r); return e == 0 || e == EXFAT_E_EXIST ? 0 : -1; }
static int d_existe(void *u, const char *r) { (void)u; struct exfat_dirent e; return exfat_stat(&X, r, &e) == 0; }
static int d_escribe(void *u, const char *r, const void *d, uint32_t n, int primero) { (void)u; return (primero ? exfat_write(&X, r, d, n) : exfat_append(&X, r, d, n)) ? -1 : 0; }
static int64_t d_lee(void *u, const char *r, uint64_t off, void *b, uint32_t n) { (void)u; return exfat_read(&X, r, off, b, n); }
static int d_borra(void *u, const char *r) { (void)u; return exfat_remove(&X, r); }
static int g_utc_visto[2];
static int d_fecha(void *u, const char *r, int64_t mt, int utc) { (void)u; g_utc_visto[utc != 0]++; return exfat_fecha(&X, r, mn_unix_dos(mt), utc ? 0x80 : 0); }

/* el origen */
static FILE *g_f; static uint64_t g_tam;
static int lee(void *c, uint64_t lba, uint32_t n, void *b) { (void)c; if ((lba + n) * 512u > g_tam || fseeko(g_f, (off_t)(lba * 512u), SEEK_SET)) return -1; return fread(b, 1, (size_t)n * 512u, g_f) == (size_t)n * 512u ? 0 : -1; }
static struct mn_vol V;
struct junta { char n[64][MN_NOMBRE]; uint8_t carpeta[64]; int64_t mt[64]; int k; };
static int junta_cb(void *u, const struct mn_ent *e) { struct junta *j = u; if (j->k < 64) { snprintf(j->n[j->k], MN_NOMBRE, "%s", e->nombre); j->carpeta[j->k] = e->carpeta || e->enlace || e->especial; j->mt[j->k] = e->mtime; j->k++; } return 0; }
static void mira(const char *ruta, const char *dst, int nivel)
{
    static struct junta js[8];
    if (nivel >= 8) return;
    struct junta *j = &js[nivel]; j->k = 0;
    if (mn_lista(&V, ruta, junta_cb, j) < 0) return;
    for (int i = 0; i < j->k; i++) {
        char r[MN_RUTA], d[MN_RUTA]; snprintf(r, sizeof r, "%s/%s", ruta, j->n[i]); snprintf(d, sizeof d, "%s/%s", dst, j->n[i]);
        if (j->carpeta[i]) { mira(r, d, nivel + 1); continue; }
        struct exfat_dirent e;
        if (exfat_stat(&X, d, &e)) continue;                             /* nombres que exFAT no admite: van con otro nombre */
        vistos++;
        if (j->mt[i] > 0) CK(e.mtime == mn_unix_dos(j->mt[i]), "%s: fecha %08x, la del original %08x", d, e.mtime, mn_unix_dos(j->mt[i]));
    }
}

int main(int argc, char **argv)
{
    g_xn = 96u << 20; g_x = calloc(1, g_xn);
    struct exfat_io xio = { xr, xw, 0, al, li, ahora };
    if (argc >= 2 && !strcmp(argv[1], "--piezas")) {
        uint64_t s = 419;
        for (int i = 0; i < 100000; i++) {
            s = s * 6364136223846793005ULL + 1442695040888963407ULL;
            uint32_t y = (uint32_t)(s >> 33) % 128, m = 1 + (uint32_t)(s >> 40) % 12, d = 1 + (uint32_t)(s >> 44) % 28, h = (uint32_t)(s >> 50) % 24, mi = (uint32_t)(s >> 20) % 60, se = (uint32_t)(s >> 10) % 30;
            uint32_t dos = y << 25 | m << 21 | d << 16 | h << 11 | mi << 5 | se;
            CK(mn_unix_dos(mn_dos_unix(dos)) == dos, "ida y vuelta %08x -> %08x", dos, mn_unix_dos(mn_dos_unix(dos)));
            if (fallos > 5) break;
        }
        CK(mn_unix_dos(0) == (1u << 21 | 1u << 16), "antes de 1980: 1980-01-01");
        CK(exfat_format(&xio, 0, g_xn / 512u, "FECHAS", 1) == 0 && exfat_mount(&X, &xio, 0, g_xn / 512u) == 0, "exfat");
        exfat_mkdir(&X, "/c"); exfat_write(&X, "/c/a.txt", "hola", 4);
        uint32_t f = (44u << 25) | (2u << 21) | (29u << 16) | (23u << 11) | (59u << 5) | 29u;
        CK(exfat_fecha(&X, "/c/a.txt", f, 0x80) == 0, "fecha");
        CK(exfat_fecha(&X, "/c", f, 0) == 0, "fecha de una carpeta");
        CK(exfat_fecha(&X, "/no", f, 0) == EXFAT_E_NOENT, "no existe");
        CK(exfat_fecha(&X, "/", f, 0) == EXFAT_E_ARG, "la raiz");
        exfat_umount(&X);
        CK(exfat_mount(&X, &xio, 0, g_xn / 512u) == 0, "montar otra vez");
        struct exfat_dirent e;
        CK(exfat_stat(&X, "/c/a.txt", &e) == 0 && e.mtime == f, "la fecha sigue: %08x", e.mtime);
        char b[8] = { 0 }; CK(exfat_read(&X, "/c/a.txt", 0, b, 8) == 4 && !memcmp(b, "hola", 4), "y el contenido");
        CK(exfat_stat(&X, "/c", &e) == 0 && e.mtime == f, "carpeta");
        printf("  mn_unix_dos y mn_dos_unix: 100000 fechas de ida y vuelta; exfat_fecha en archivo y carpeta, tras montar otra vez\n");
        printf(fallos ? "piezas: %d FALLOS\n" : "piezas: bien\n", fallos);
        return fallos ? 1 : 0;
    }
    if (argc < 2) return 2;
    g_f = fopen(argv[1], "rb"); if (!g_f) return 2;
    fseeko(g_f, 0, SEEK_END); g_tam = (uint64_t)ftello(g_f);
    struct mn_io io = { lee, 0, g_tam / 512u, al, li };
    if (mn_abre(&V, &io)) { printf("no abre\n"); return 2; }
    CK(exfat_format(&xio, 0, g_xn / 512u, "FECHAS", 1) == 0 && exfat_mount(&X, &xio, 0, g_xn / 512u) == 0, "exfat");
    struct mn_dest d = { 0, d_mkdir, d_existe, d_escribe, d_lee, 0, d_borra, d_fecha };
    static struct mn_copia c; memset(&c, 0, sizeof c);
    c.v = &V; c.d = &d; snprintf(c.destino, sizeof c.destino, "/copia"); c.buf_tam = 256 * 1024; c.buf = malloc(c.buf_tam); c.vbuf = malloc(c.buf_tam); c.verificar = 1;
    int r = mn_copia(&c, "/");
    CK(r == 0, "copiar: %d", r);
    char raiz[MN_RUTA]; snprintf(raiz, sizeof raiz, "/copia");
    /* mn_copia de "/" deja todo en /copia/<nada>: la raiz se copia dentro con su nombre (vacio) */
    struct exfat_dirent e;
    const char *dentro = exfat_stat(&X, "/copia", &e) == 0 ? "/copia" : "/";
    mira("", dentro, 0);
    printf("  %s: %u archivos copiados, %d mirados con la fecha del original (%s)\n", mn_tipo_nombre(V.tipo), c.arch_hechos, vistos,
           g_utc_visto[1] ? "en UTC" : "en hora local");
    CK(vistos >= 3, "pocos mirados");
    printf(fallos ? "copia: %d FALLOS\n" : "copia: bien\n", fallos);
    return fallos ? 1 : 0;
}
