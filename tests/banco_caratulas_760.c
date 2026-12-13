/* SOMA_760_CARATULAS_YA: cuanto disco cuesta pintar las caratulas de la Juegoteca al desplazarse, con el codigo de verdad
 * (src/apps/jt_caratula.c) sobre el exFAT de verdad de Mi unidad (src/core/exfat.c) en un disco en memoria que cuenta cada
 * lectura. En el T480s, Mi unidad esta en el pendrive: cada orden de lectura es tiempo de USB.
 *   build/tests/banco_caratulas_760 [JUEGOS]              (por omision 600)
 *   build/tests/banco_caratulas_760 --comprueba [JUEGOS]  (make test: sale con 1 si una fila nueva vuelve a esperar al disco)
 * Escenario: JUEGOS caratulas de libretro en una carpeta, la cuadricula de 8 x 4 tarjetas de 156 x 200, una primera visita que
 * deja todo preparado (miniaturas o album) y despues, en una sesion nueva (memoria vacia), bajar por toda la lista fila a fila y
 * volver a subir. Se cuenta lo que hay que leer del disco para que aparezca cada fila nueva (lo que se ve como espera).
 * Con -DANTES compila contra la interfaz del 759 (miniaturas sueltas), para comparar. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "jt_caratula.h"
#include "exfat.h"

#define SEC (1u << 21)                                                   /* 1 GiB */
static uint8_t *D;
static uint64_t g_ordenes, g_sectores;
static int d_rd(void *c, uint64_t lba, uint32_t n, void *b) { (void)c; if (lba + n > SEC) return -1; g_ordenes++; g_sectores += n; memcpy(b, D + lba * 512, (size_t)n * 512); return 0; }
static int d_wr(void *c, uint64_t lba, uint32_t n, const void *b) { (void)c; if (lba + n > SEC) return -1; memcpy(D + lba * 512, b, (size_t)n * 512); return 0; }
static void *al(uint32_t n) { return malloc(n ? n : 1); }
static uint32_t ahora(void) { return (46u << 25) | (11u << 21) | (27u << 16); }
static struct exfat_vol V;

static int64_t o_tam(const char *r) { struct exfat_dirent e; if (exfat_stat(&V, r, &e)) return -1; return e.is_dir ? -1 : (int64_t)e.size; }
static int o_trozo(const char *r, uint64_t off, uint8_t *b, uint32_t n) { return exfat_read(&V, r, off, b, n) == (int)n ? 0 : -1; }
static int g_decs;
/* "decodificar": las de prueba son un color y un tamano (el contenido no importa aqui; el tiempo de imgdec no es de disco) */
static int o_dec(const uint8_t *d, uint32_t n, int mw, int mh, uint32_t **px, int *w, int *h)
{
    (void)mw; (void)mh; g_decs++;
    if (n < 16) return -1;
    int W = d[8] | d[9] << 8, H = d[10] | d[11] << 8; uint32_t col; memcpy(&col, d + 12, 4);
    *px = malloc((size_t)W * H * 4); for (int i = 0; i < W * H; i++) (*px)[i] = col;
    *w = W; *h = H; return 0;
}
static void o_libimg(uint32_t *p) { free(p); }
static int o_desc(const char *u, uint8_t **d, uint32_t *n) { (void)u; (void)d; (void)n; return -1; }
static int o_escribe(const char *r, const uint8_t *d, uint32_t n) { return exfat_write(&V, r, d, n) ? -1 : 0; }
static int o_carpeta(const char *r) { (void)exfat_mkdir(&V, r); return 0; }
#ifndef ANTES
static int o_anade(const char *r, const uint8_t *d, uint32_t n) { return exfat_append(&V, r, d, n) ? -1 : 0; }
#endif
static void o_libera(void *p) { free(p); }
static const struct jtc_ops OPS = { .tam = o_tam, .trozo = o_trozo, .decodifica = o_dec, .libera_img = o_libimg, .descarga = o_desc,
                                    .escribe = o_escribe, .carpeta = o_carpeta, .reserva = al, .libera = o_libera,
#ifndef ANTES
                                    .anade = o_anade,
#endif
};

#define COLS 8
#define FILAS 4
#define CW 156
#define CH 200
static int N;
static void trabaja_todo(void) { while (jtc_trabaja()) {} }
static int lista(int i) { return i < N && jtc_estado(i, CW, CH) == JTC_LISTA; }
/* pinta la vista que empieza en la fila f0, como md_juegoteca.inc: las de la vista, y (con el 760) las de alrededor y el resto */
static void vista(int f0)
{
    jtc_cuadro();
    int iw, ih;
    for (int k = f0 * COLS; k < (f0 + FILAS) * COLS && k < N; k++) (void)jtc_imagen(k, CW, CH, &iw, &ih);
#ifndef ANTES
    for (int k = (f0 + FILAS) * COLS; k < (f0 + FILAS + 2) * COLS && k < N; k++) jtc_precarga(k, CW, CH, 1);
    for (int k = (f0 - 1) * COLS; k < f0 * COLS; k++) if (k >= 0) jtc_precarga(k, CW, CH, 1);
#endif
}
/* lo que cuesta, en disco, que aparezca la fila nueva: lo que falte por preparar de la vista */
struct res { uint64_t ordenes, sectores, total_o, total_s; int filas, esperas; };
static int g_fondo = 40;                                                 /* trabajo de fondo entre fila y fila (lo que da tiempo) */
static void paso(int f0, struct res *r)
{
    vista(f0);
    int falta = 0;
    for (int k = f0 * COLS; k < (f0 + FILAS) * COLS && k < N; k++) falta += !lista(k);
    uint64_t o0 = g_ordenes, s0 = g_sectores;
    while (1) {                                                           /* hasta que se ve entera (lo que de verdad se espera) */
        int faltan = 0;
        for (int k = f0 * COLS; k < (f0 + FILAS) * COLS && k < N; k++) faltan += !lista(k);
        if (!faltan || !jtc_trabaja()) break;
    }
    r->ordenes += g_ordenes - o0; r->sectores += g_sectores - s0; r->filas++; r->esperas += falta > 0;
    /* y, mientras se mira, el trabajo de fondo (precarga): no cuenta como espera */
    for (int q = 0; q < g_fondo && jtc_trabaja(); q++) {}
    r->total_o += g_ordenes - o0; r->total_s += g_sectores - s0;
}
static int g_mal;
static void exige(const char *que, const struct res *r)                /* --comprueba: lo que no puede volver a pasar */
{
    double o = (double)r->ordenes / r->filas, t = (double)r->total_o / r->filas;
    if (r->esperas > 3 || o > 20 || t > 120) { g_mal = 1; printf("  MAL %s: %d filas esperan, %.1f ordenes por fila a la espera, %.1f en total\n", que, r->esperas, o, t); }
}
static void informe(const char *que, const struct res *r)
{
    /* el pendrive del T480s por USB 3: ~0,3 ms por orden y ~40 MB/s */
    double ms = r->ordenes * 0.3 + r->sectores * 512.0 / 40e6 * 1e3;
    printf("  %-34s espera %7.1f ordenes y %7.1f KB por fila (~%4.0f ms en el pendrive); %2d de %d filas esperan; en total %6.1f ordenes y %6.1f KB por fila\n", que,
           (double)r->ordenes / r->filas, r->sectores * 0.5 / r->filas, ms / r->filas, r->esperas, r->filas, (double)r->total_o / r->filas, r->total_s * 0.5 / r->filas);
}

int main(int argc, char **argv)
{
    int comprueba = argc > 1 && !strcmp(argv[1], "--comprueba");
    if (comprueba) { argv++; argc--; }
    N = argc > 1 ? atoi(argv[1]) : 600;
    if (N < 64) N = 64;
    if (N > 4000) N = 4000;
    D = calloc(SEC, 512);
    struct exfat_io io = { d_rd, d_wr, 0, al, free, ahora };
    if (!D || exfat_format(&io, 0, SEC, "USUARIO", 0x1234) || exfat_mount(&V, &io, 0, SEC)) { printf("no se pudo preparar el disco\n"); return 1; }
    exfat_mkdir(&V, "/roms"); exfat_mkdir(&V, "/roms/caratulas"); exfat_mkdir(&V, "/roms/caratulas/Sega - Mega Drive - Genesis");
    exfat_mkdir(&V, "/.consolas");
    jtc_pon_ops(&OPS);
    /* las caratulas de libretro: ~40 KB cada una (el tamano de un PNG de Named_Boxarts) */
    static uint8_t img[40000];
    for (int i = 0; i < N; i++) {
        char r[160]; snprintf(r, sizeof r, "/roms/caratulas/Sega - Mega Drive - Genesis/Juego numero %04d (USA, Europe).png", i);
        memset(img, 0, sizeof img); img[0] = 0x89; img[1] = 'P'; img[8] = 0x2C; img[9] = 1; img[10] = 0xA4; img[11] = 1;   /* 300 x 420 */
        uint32_t col = 0xFF000000u | (uint32_t)i * 2654435761u; memcpy(img + 12, &col, 4);
        if (exfat_write(&V, r, img, sizeof img)) { printf("disco lleno en %d\n", i); return 1; }
        jtc_anade(r, 1);
    }
    jtc_pon_miniaturas("/.consolas/miniaturas");
#ifndef ANTES
    jtc_pon_album("/.consolas/caratulas");
    jtc_pon_memoria(192u << 20);                                         /* como md_app en el T480s */
#endif
    printf("banco_caratulas_760 (%s): %d caratulas en una carpeta, cuadricula de %d x %d\n",
#ifdef ANTES
           "antes: miniaturas sueltas",
#else
           "760: album",
#endif
           N, COLS, FILAS);
    /* la primera visita: todo preparado (se decodifica cada una una vez y queda su miniatura) */
    int filas = (N + COLS - 1) / COLS;
    for (int f = 0; f + FILAS <= filas; f++) { vista(f); trabaja_todo(); }
    printf("  primera visita: %d decodificadas\n", g_decs);
    /* una sesion nueva: la memoria vacia (como al volver a arrancar) */
    jtc_vacia();
    for (int i = 0; i < N; i++) { char r[160]; snprintf(r, sizeof r, "/roms/caratulas/Sega - Mega Drive - Genesis/Juego numero %04d (USA, Europe).png", i); jtc_anade(r, 1); }
    int d0 = g_decs;
    for (int modo = 0; modo < 2; modo++) {                               /* con calma, y deprisa (una fila de trabajo entre fila y fila) */
        if (modo) { jtc_vacia(); for (int i = 0; i < N; i++) { char r[160]; snprintf(r, sizeof r, "/roms/caratulas/Sega - Mega Drive - Genesis/Juego numero %04d (USA, Europe).png", i); jtc_anade(r, 1); } }
        g_fondo = modo ? COLS : 40;
        struct res baja = { 0 }, sube = { 0 };
        for (int f = 0; f + FILAS <= filas; f++) paso(f, &baja);
        for (int f = filas - FILAS; f >= 0; f--) paso(f, &sube);
        printf(" %s\n", modo ? "deprisa (entre fila y fila solo da tiempo a preparar 8):" : "con calma:");
        informe("bajando por toda la lista", &baja);
        informe("y volviendo a subir", &sube);
        exige("bajando", &baja); exige("subiendo", &sube);
    }
    printf("  decodificadas en las sesiones nuevas: %d\n", g_decs - d0);
    if (g_decs != d0) { g_mal = 1; printf("  MAL: en una sesion nueva no se deberia decodificar nada (todo esta en el album)\n"); }
    if (comprueba) printf("banco_caratulas_760 comprueba: %s\n", g_mal ? "FALLA" : "bien");
    return comprueba && g_mal ? 1 : 0;
}
