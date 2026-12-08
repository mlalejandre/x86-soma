/* fuzz_archivos_571.c: SOMA_571_FUZZ_ARCHIVOS: fuzzer del Compresor (cabeceras y datos de ZIP, TAR, GZ, 7z, RAR 4 y 5, xz, bz2...),
 * con la capa del sistema de verdad (arc.c) sobre la unidad /usuario falsa de tests/arc_sis_host.h, con ASan y UBSan.
 * Estropea unos pocos bytes de una muestra valida (o la corta, o pega un trozo al azar), la abre, la lista y la extrae; un bucle sin
 * fin cuenta como fallo (10 s). Al fallar deja la muestra estropeada en RAIZ/usuario/fallo.<ext>.
 *     fuzz_archivos_571 RAIZ MUESTRA ITERACIONES [SEMILLA] [CLAVE]      (MUESTRA: ruta del anfitrion; se copia a /usuario) */
#define _GNU_SOURCE
#include <signal.h>
#include <ftw.h>
#include "arc_sis_host.h"
#include "arc.h"

static struct arc_prog P;
static uint8_t *dato, *mal; static size_t ndato, nmal;
static char ext[16], ruta_host[1100];
static uint64_t rng = 0x9E3779B97F4A7C15ull;
static long iter_actual = -1;
static uint64_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }
static void guarda_fallo(void)
{
    char r[1200]; snprintf(r, sizeof r, "%s/usuario/fallo.%s", RAIZ, ext);
    FILE *f = fopen(r, "wb"); if (f) { fwrite(mal, 1, nmal, f); fclose(f); }
    fprintf(stderr, "fuzz_archivos: fallo en la iteracion %ld; muestra en %s\n", iter_actual, r);
}
static void alarma(int s) { (void)s; fprintf(stderr, "fuzz_archivos: mas de 10 s (bucle sin fin?)\n"); guarda_fallo(); _exit(3); }
static int borra1(const char *p, const struct stat *s, int t, struct FTW *f) { (void)s; (void)t; (void)f; return remove(p); }

static void estropea(void)
{
    memcpy(mal, dato, ndato); nmal = ndato;
    switch (rnd() % 8) {
    case 0: nmal = (size_t)(rnd() % ndato); break;                                         /* cortado */
    case 1: { size_t p = (size_t)(rnd() % ndato), n = 1 + (size_t)(rnd() % 64); for (size_t i = 0; i < n && p + i < nmal; ++i) mal[p + i] = (uint8_t)rnd(); } break;
    case 2: case 3: {                                                                      /* bytes de las cabeceras (el principio y el final) */
        int veces = 1 + (int)(rnd() % 4);
        for (int k = 0; k < veces; ++k) {
            size_t zona = ndato < 512 ? ndato : 512;
            size_t p = rnd() % 2 ? (size_t)(rnd() % zona) : ndato - 1 - (size_t)(rnd() % zona);
            mal[p] = rnd() % 2 ? (uint8_t)rnd() : (uint8_t)(mal[p] ^ (1u << (rnd() % 8)));
        } } break;
    case 4: { size_t p = (size_t)(rnd() % ndato); if (p + 4 <= nmal) { static const uint32_t v[] = { 0, 0xFFFFFFFFu, 0x7FFFFFFFu, 0x80000000u, 1, 0xFFFFu }; uint32_t x = v[rnd() % 6]; memcpy(mal + p, &x, 4); } } break;
    default: { int veces = 1 + (int)(rnd() % 8); for (int k = 0; k < veces; ++k) { size_t p = (size_t)(rnd() % ndato); mal[p] = (uint8_t)rnd(); } } break;
    }
}
static void prueba(const char *clave)
{
    char r[1200]; snprintf(r, sizeof r, "%s/usuario/x.%s", RAIZ, ext);
    FILE *f = fopen(r, "wb"); if (!f) { perror(r); exit(2); } fwrite(mal, 1, nmal, f); fclose(f);
    char ruta[64]; snprintf(ruta, sizeof ruta, "/usuario/x.%s", ext);
    struct arc_abierto *a = calloc(1, sizeof *a); char err[400];
    if (arc_abre_clave(ruta, a, clave, &P, err, sizeof err) == 0) {
        for (uint32_t i = 0; i < a->l.n; i++) (void)strlen(arc_nombre(&a->l, i));
        memset(&P, 0, sizeof P);
        (void)arc_extrae(a, 0, 0, "/usuario/ox", clave, ARC_X_SOBRESCRIBE, &P, err, sizeof err);
        arc_cierra(a);
    }
    free(a);
    snprintf(r, sizeof r, "%s/usuario/ox", RAIZ); nftw(r, borra1, 16, FTW_DEPTH | FTW_PHYS);
}
int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "uso: fuzz_archivos_571 RAIZ MUESTRA ITERACIONES [SEMILLA] [CLAVE]\n"); return 2; }
    snprintf(RAIZ, sizeof RAIZ, "%s", argv[1]);
    snprintf(ruta_host, sizeof ruta_host, "%s", argv[2]);
    long n = atol(argv[3]);
    if (argc > 4) rng ^= (uint64_t)strtoull(argv[4], 0, 0) * 0x2545F4914F6CDD1Dull;
    const char *clave = argc > 5 && argv[5][0] ? argv[5] : 0;
    const char *pto = strrchr(ruta_host, '.'); snprintf(ext, sizeof ext, "%s", pto ? pto + 1 : "bin");
    if (strstr(ruta_host, ".tar.")) snprintf(ext, sizeof ext, "tar.%s", pto + 1);
    FILE *f = fopen(ruta_host, "rb"); if (!f) { perror(ruta_host); return 2; }
    fseek(f, 0, SEEK_END); ndato = (size_t)ftell(f); fseek(f, 0, SEEK_SET);
    dato = malloc(ndato + 1); mal = malloc(ndato + 1);
    if (!ndato || fread(dato, 1, ndato, f) != ndato) { fprintf(stderr, "muestra vacia\n"); return 2; }
    fclose(f);
    {   extern void __sanitizer_set_death_callback(void (*)(void)) __attribute__((weak));
        if (__sanitizer_set_death_callback) __sanitizer_set_death_callback(guarda_fallo); }
    signal(SIGALRM, alarma);
    memcpy(mal, dato, ndato); nmal = ndato;
    alarm(60); prueba(clave); alarm(0);
    if (P.ok == 0) { fprintf(stderr, "fuzz_archivos %s: la muestra sin estropear no se extrae (ok=%u mal=%u)\n", ext, P.ok, P.mal); return 1; }
    unsigned ok0 = P.ok;
    for (long i = 0; i < n; ++i) { iter_actual = i; estropea(); alarm(10); prueba(clave); alarm(0); }
    printf("fuzz_archivos_571 %s: %ld iteraciones limpias (la muestra: %u archivos, %zu bytes)\n", ext, n, ok0, ndato);
    return 0;
}
