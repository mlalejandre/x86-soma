/* SOMA_528_WIKI_SWK: convierte una ZIM de Kiwix (entera o partida en .zimaa, .zimab...) a una carpeta "SOMA Wiki" (ver
 * src/apps/swk.h), que es lo unico que abre la aplicacion Wikipedia de SOMA. Es la misma conversion que hace SOMA por su cuenta
 * (src/apps/swk_conv.c), pero en el ordenador va mucho mas deprisa. Linux o macOS, sin bibliotecas:
 *
 *     cc -O2 -Isrc/apps -o zim_a_soma tools/zim_a_soma.c src/apps/swk_conv.c src/apps/swk.c src/apps/zim.c \
 *        src/apps/zstd_dec.c src/apps/arc_deflate.c
 *     ./zim_a_soma wikipedia_es_all_maxi_2025-01.zim /Volumes/USUARIO/Wikipedia
 *
 * Crea /Volumes/USUARIO/Wikipedia/wikipedia_es_all_maxi_2025-01.swk/. Opciones: --sin-imagenes (solo el texto: mucho mas
 * pequena), --rapido (comprime menos, tarda menos). Necesita memoria para las fichas y los nombres (con la Wikipedia en espanol
 * entera, del orden de 1 GiB). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include "zim.h"
#include "zstd_dec.h"
#include "swk.h"
#include "swk_conv.h"

void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }

#define NPARTES 128
struct host { FILE *pt[NPARTES]; uint64_t base[NPARTES], tam[NPARTES]; int np; char dir[4096]; FILE *sal[1100]; time_t t0; int callado, fase; };
static int lee_zim(void *ctx, uint64_t off, void *b, uint32_t n)
{
    struct host *H = (struct host *)ctx; uint8_t *o = (uint8_t *)b; uint32_t hecho = 0;
    while (hecho < n) {
        int i = 0; while (i < H->np && !(off >= H->base[i] && off < H->base[i] + H->tam[i])) i++;
        if (i >= H->np) break;
        uint64_t dentro = off - H->base[i], queda = H->tam[i] - dentro; uint32_t k = n - hecho; if ((uint64_t)k > queda) k = (uint32_t)queda;
        if (fseeko(H->pt[i], (off_t)dentro, SEEK_SET)) break;
        size_t r = fread(o + hecho, 1, k, H->pt[i]); if (!r) break;
        hecho += (uint32_t)r; off += r;
    }
    return (int)hecho;
}
static int abre(void *ctx, int f)
{
    struct host *H = (struct host *)ctx; char n[64], p[4200]; swk_nombre_fich(f, n, sizeof n); snprintf(p, sizeof p, "%s/%s", H->dir, n);
    if (f < 0 || f >= 1100) return -1;
    H->sal[f] = fopen(p, "wb"); if (!H->sal[f]) { fprintf(stderr, "\nno se puede crear %s\n", p); return -1; }
    return 0;
}
static int escribe(void *ctx, int f, const void *p, uint32_t n) { struct host *H = (struct host *)ctx; return (f >= 0 && f < 1100 && H->sal[f] && fwrite(p, 1, n, H->sal[f]) == n) ? 0 : -1; }
static int cierra(void *ctx, int f) { struct host *H = (struct host *)ctx; if (f < 0 || f >= 1100 || !H->sal[f]) return 0; int r = fclose(H->sal[f]); H->sal[f] = 0; return r ? -1 : 0; }
static int64_t zstd(void *ctx, const uint8_t *in, uint32_t n, uint8_t **out)
{
    (void)ctx; *out = 0;
    for (uint32_t cap = 32u << 20; cap <= (1024u << 20); cap *= 4) {
        uint8_t *b = malloc(cap); if (!b) return -1;
        int64_t r = zstd_descomprime(in, n, b, cap);
        if (r >= 0) { *out = b; return r; }
        free(b);
        if (r != ZSTD_E_SITIO) return r;
    }
    return -1;
}
static int progreso(void *ctx, int fase, uint64_t h, uint64_t t)
{
    struct host *H = (struct host *)ctx; if (H->callado || !fase) return 0;
    static time_t ult; time_t ah = time(0); if (fase == H->fase && ah == ult && h + 1 < t) return 0;   /* como mucho una linea por segundo */
    ult = ah;
    static const char *const F[] = { "", "fichas", "datos", "indices" };
    if (fase != H->fase) { if (H->fase) printf("\n"); H->fase = fase; }
    printf("\r  %-8s %5.1f %%  (%.0f s)", F[fase & 3], t ? 100.0 * (double)h / (double)t : 100.0, difftime(time(0), H->t0)); fflush(stdout);
    return 0;
}

/* devuelve 0 si todo bien */
int zim_a_soma(const char *zim, const char *destino, int sin_imagenes, int callado)
{
    struct host *H = calloc(1, sizeof *H); if (!H) return 1;
    H->callado = callado; H->t0 = time(0);
    size_t l = strlen(zim); int partida = l > 6 && !strcmp(zim + l - 6, ".zimaa"); uint64_t tot = 0;
    for (int k = 0; k < (partida ? NPARTES : 1); k++) {
        char rp[4096]; snprintf(rp, sizeof rp, "%s", zim);
        if (partida) { rp[l - 2] = (char)('a' + k / 26); rp[l - 1] = (char)('a' + k % 26); }
        FILE *f = fopen(rp, "rb"); if (!f) break;
        fseeko(f, 0, SEEK_END); off_t t = ftello(f);
        if (t <= 0) { fclose(f); break; }
        H->pt[H->np] = f; H->base[H->np] = tot; H->tam[H->np] = (uint64_t)t; tot += (uint64_t)t; H->np++;
    }
    if (!H->np) { fprintf(stderr, "no se puede abrir %s\n", zim); free(H); return 1; }
    const char *base = zim; for (const char *p = zim; *p; p++) if (*p == '/') base = p + 1;
    char nb[512]; snprintf(nb, sizeof nb, "%s", base); { char *pt = strstr(nb, ".zim"); if (pt) *pt = 0; }
    snprintf(H->dir, sizeof H->dir, "%s/%s.swk", destino, nb);
    mkdir(destino, 0755);
    struct stat st; mkdir(H->dir, 0755);
    if (stat(H->dir, &st) || !S_ISDIR(st.st_mode)) { fprintf(stderr, "no se puede crear %s\n", H->dir); free(H); return 1; }
    if (!callado) printf("%s (%.1f GiB) -> %s\n", zim, tot / 1073741824.0, H->dir);
    struct swk_conv_io io; memset(&io, 0, sizeof io);
    io.ctx = H; io.lee_zim = lee_zim; io.tam_zim = tot; io.abre = abre; io.escribe = escribe; io.cierra = cierra; io.zstd = zstd; io.progreso = progreso;
    io.fuente = base; io.sin_imagenes = sin_imagenes; io.nivel = getenv("ZIM_A_SOMA_NIVEL") ? atoi(getenv("ZIM_A_SOMA_NIVEL")) : 6;
    struct swk_conv_res res; int r = swk_convierte(&io, &res);
    for (int i = 0; i < H->np; i++) fclose(H->pt[i]);
    if (!callado) printf("\n");
    if (r) fprintf(stderr, "No se pudo convertir: %s\n", swk_conv_error(r));
    else if (!callado) printf("Hecho en %.0f s: %u entradas, %u titulos, %u bloques en %u archivos (%.0f MiB de %.0f MiB).%s%s\n",
                              difftime(time(0), H->t0), res.entradas, res.titulos, res.bloques, res.ficheros, res.bytes_out / 1048576.0, res.bytes_in / 1048576.0,
                              res.xz ? " Aviso: clusters con xz (ZIM antigua) sin datos." : "", res.sin_datos ? " Aviso: algunas entradas sin datos." : "");
    free(H);
    return r ? 1 : 0;
}

#ifndef ZIM_A_SOMA_SIN_MAIN
int main(int argc, char **argv)
{
    int sin = 0; const char *a[2]; int na = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--sin-imagenes")) sin = 1;
        else if (!strcmp(argv[i], "--rapido")) setenv("ZIM_A_SOMA_NIVEL", "4", 1);
        else if (na < 2) a[na++] = argv[i];
    }
    if (na < 2) { fprintf(stderr, "uso: %s [--sin-imagenes] [--rapido] ARCHIVO.zim CARPETA_DESTINO\n", argv[0]); return 2; }
    return zim_a_soma(a[0], a[1], sin, 0);
}
#endif
