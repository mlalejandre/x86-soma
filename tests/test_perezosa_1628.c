/* SOMA_1628_BSS_PEREZOSO: lo que sobra de la zona reservada a la imagen del nucleo se reparte (pmmc_baja_hasta, src/arch/x86_64/pmm_core.h,
 * el mismo codigo que usa el nucleo): ni un marco por debajo del final de la imagen, ninguno que el firmware no de por RAM, las cuentas
 * cuadran y lo de antes (sin llamarla) no cambia. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pmm_core.h"

static int fallos, n_comp;
#define CHECK(c, m) do { n_comp++; if (!(c)) { printf("FALLO: %s (linea %d)\n", m, __LINE__); fallos++; } } while (0)
#define MiB (1ULL << 20)
static uint64_t bm[(512ULL << 20) / 4096 / 64];
static void *p2p(uint64_t f) { (void)f; return 0; }

int main(void)
{
    /* un modulo de GRUB ya quitado del mapa en [50, 60) MiB y un hueco del firmware en [70, 71) */
    struct pmmc_region r[] = { { 0, 0x9F000 }, { 1 * MiB, 49 * MiB }, { 60 * MiB, 10 * MiB }, { 71 * MiB, 185 * MiB } };
    int n = 4; struct pmmc s; memset(&s, 0, sizeof s);
    pmmc_build(&s, r, n, bm, sizeof bm / 8 * 64, p2p);
    CHECK(s.lower == PMMC_LOWER / 4096, "sin decir donde acaba la imagen, 96 MiB como siempre");
    size_t libres0 = s.usable - s.used;
    CHECK(libres0 == 160 * 256, "libres: de 96 a 256 MiB");
    CHECK(pmmc_baja_hasta(&s, r, n, PMMC_LOWER + 4096) == 0 && s.lower == PMMC_LOWER / 4096, "una imagen mas grande que la reserva no cambia nada");

    uint64_t fin = 36 * MiB + 0x2345;                                      /* la imagen acaba a mitad de una pagina */
    size_t d = pmmc_baja_hasta(&s, r, n, fin);
    size_t espero = (14 * 256 - 3) + 10 * 256 + 25 * 256;                  /* [36 MiB + 3 paginas, 50) + [60, 70) + [71, 96) */
    CHECK(d == espero, "marcos que se devuelven");
    CHECK(s.usable - s.used == libres0 + espero, "las cuentas cuadran");
    CHECK(s.lower == 36 * 256 + 3, "primer marco: el siguiente a la imagen");

    size_t total = 0, bajos = 0; int mal = 0; uint64_t f, ant = 0;
    while ((f = pmmc_alloc_low(&s))) {
        total++;
        if (f < fin || f <= ant) mal++;
        if ((f >= 50 * MiB && f < 60 * MiB) || (f >= 70 * MiB && f < 71 * MiB)) mal++;
        if (f < PMMC_LOWER) bajos++;
        ant = f;
    }
    CHECK(!mal, "ningun marco de la imagen, de un modulo ni de un hueco, y ninguno repetido");
    CHECK(total == libres0 + espero && bajos == espero, "se reparten todos");
    pmmc_free(&s, 1 * MiB); pmmc_free(&s, fin & ~4095ULL);
    CHECK(pmmc_alloc_low(&s) == 0, "la imagen no se puede liberar");
    pmmc_free(&s, 40 * MiB);
    CHECK(pmmc_alloc_low(&s) == 40 * MiB, "un marco de la zona devuelta se libera y se vuelve a dar");
    for (uint64_t a = 61 * MiB; a < 62 * MiB; a += 4096) pmmc_free(&s, a);
    CHECK(pmmc_alloc_contig(&s, 256) == 61 * MiB, "y sirve para pedir seguidos (DMA)");
    printf("[perezosa_1628] %d comprobaciones, %d fallos\n", n_comp, fallos);
    return fallos ? 1 : 0;
}
