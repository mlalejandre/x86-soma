/* SOMA_940_KPTI: el par de PML4 de cada proceso (src/arch/x86_64/vmm.c con -DVMM_HOST_TEST). Con KPTI (vmm_kpti_pon) cada espacio
 * son dos PML4 seguidas y alineadas a 8 KiB: la del nucleo (as) y la de usuario (as | 0x1000), que solo tiene la sombra comun en
 * PML4[0] y la MISMA PDPT del proceso en PML4[1]. Se comprueba con un PMM de verdad (marcos seguidos de un arena) que:
 *   - la alineacion sale bien empiece donde empiece el hueco de tres marcos (y el que sobra se devuelve);
 *   - la vista de usuario no tiene nada mas del nucleo y ve lo que el proceso mapea despues;
 *   - crear y destruir no fuga marcos, tampoco si el PMM falla en cualquier paso;
 *   - sin KPTI todo es como antes (una sola PML4 por proceso). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "soma_test.h"
#include "vmm.h"
#include "pmm.h"
#include "kpti.h"

char __host_text_start[1], __host_text_end[1], __host_rodata_start[1], __host_rodata_end[1], __host_data_start[1], __host_data_end[1],
     __host_bss_start[1], __host_bss_end[1];

#define NF 1024
static uint8_t arena[NF][4096] __attribute__((aligned(8192)));
static uint8_t usado[NF];
static int vivos, falla_en = -1;
static uint64_t *g_kpml4;
static uint64_t g_cr3;
void vmm_host_loaded(uint64_t as) { g_cr3 = as; }
uint64_t vmm_host_cr3(void) { return (uint64_t)(uintptr_t)g_kpml4; }

static int toca_fallar(void) { if (falla_en == 0) return 1; if (falla_en > 0) falla_en--; return 0; }
uintptr_t pmm_alloc_frame(void)
{
    if (toca_fallar()) return 0;
    for (int i = 0; i < NF; i++) if (!usado[i]) { usado[i] = 1; vivos++; memset(arena[i], 0xA5, 4096); return (uintptr_t)arena[i]; }
    return 0;
}
static int desde;                                  /* primer marco donde se busca el hueco: mueve la alineacion de un ciclo a otro */
uintptr_t pmm_alloc_contig(size_t n)
{
    if (toca_fallar()) return 0;
    for (int i = desde; i + (int)n <= NF; i++) {
        int ok = 1;
        for (size_t k = 0; k < n; k++) if (usado[i + k]) { ok = 0; break; }
        if (!ok) continue;
        for (size_t k = 0; k < n; k++) { usado[i + k] = 1; vivos++; memset(arena[i + k], 0xA5, 4096); }
        return (uintptr_t)arena[i];
    }
    return 0;
}
void pmm_free_frame(uintptr_t f)
{
    long i = (long)((f - (uintptr_t)arena[0]) / 4096);
    if (f < (uintptr_t)arena[0] || i >= NF || (f & 4095) || !usado[i]) { printf("  FALLO: libera un marco que no esta vivo\n"); soma_t_fails++; return; }
    usado[i] = 0; vivos--;
}

#define UB VMM_USER_REGION_BASE
#define RW (VMM_FLAG_PRESENT | VMM_FLAG_WRITABLE)
static uint64_t sombra;

static void prueba_forma(void)
{
    int base = vivos, pares = 0, impares = 0;
    for (int r = 0; r < 64; r++) {
        desde = r % 5;                                 /* el hueco empieza en marco par e impar */
        if (!(((uintptr_t)arena[desde] >> 12) & 1)) pares++; else impares++;
        uint64_t as = vmm_as_create();
        CHECK(as != 0);
        CHECK((as & 0x1FFF) == 0);
        const uint64_t *k = (const uint64_t *)(uintptr_t)as, *u = k + 512;
        for (int i = 0; i < 512; i++) if (i != (int)VMM_USER_PML4_INDEX) CHECK(k[i] == g_kpml4[i]);   /* la del nucleo: el nucleo */
        CHECK(u[0] == (sombra | VMM_FLAG_PRESENT | VMM_FLAG_WRITABLE));                     /* la de usuario: la sombra (sin USER) */
        CHECK(!(u[0] & VMM_FLAG_USER));
        CHECK((u[VMM_USER_PML4_INDEX] & VMM_FLAG_PRESENT) && (u[VMM_USER_PML4_INDEX] & VMM_FLAG_USER));
        CHECK(u[VMM_USER_PML4_INDEX] == k[VMM_USER_PML4_INDEX]);                            /* la misma PDPT del proceso */
        int otras = 0;
        for (int i = 2; i < 512; i++) otras += u[i] != 0;
        CHECK_EQ_INT(otras, 0);                                                            /* nada mas del nucleo */
        for (int i = 0; i < 600; i++)                                                      /* lo que se mapea luego, en las dos */
            CHECK_EQ_INT(vmm_as_map(as, UB + (uint64_t)i * 4096, 0x5000 + (uint64_t)i * 4096, RW), 0);
        CHECK(vmm_as_map(as, UB + 0x40000000ULL, 0x9000, RW) == 0);
        CHECK(vmm_as_get_pte(as | 0x1000, UB + 599 * 4096ULL) == vmm_as_get_pte(as, UB + 599 * 4096ULL));
        CHECK(vmm_as_get_pte(as | 0x1000, UB + 0x40000000ULL) != 0);
        CHECK(u[VMM_USER_PML4_INDEX] == k[VMM_USER_PML4_INDEX]);
        vmm_as_destroy(as);
        CHECK_EQ_INT(vivos, base);
    }
    CHECK(pares > 0 && impares > 0);                                                      /* se probaron las dos alineaciones */
    desde = 0;
}

static void prueba_fallos(void)
{
    int base = vivos;
    for (int n = 0; n < 4; n++) {                      /* contig, PDPT, ... cada paso falla una vez */
        falla_en = n;
        uint64_t as = vmm_as_create();
        falla_en = -1;
        if (as) vmm_as_destroy(as);
        CHECK_EQ_INT(vivos, base);
    }
    falla_en = 0;
    CHECK(vmm_as_create() == 0);
    falla_en = -1;
    CHECK_EQ_INT(vivos, base);
}

static void prueba_sin_kpti(void)
{
    vmm_kpti_pon(0);
    int base = vivos;
    uint64_t as = vmm_as_create();
    CHECK(as != 0);
    CHECK_EQ_INT(vivos, base + 1);                     /* una sola PML4, sin PDPT hasta el primer mapeo (como siempre) */
    CHECK(((const uint64_t *)(uintptr_t)as)[VMM_USER_PML4_INDEX] == 0);
    vmm_as_destroy(as);
    CHECK_EQ_INT(vivos, base);
    vmm_kpti_pon(sombra);
}

int main(void)
{
    g_kpml4 = (uint64_t *)(uintptr_t)pmm_alloc_frame();
    memset(g_kpml4, 0, 4096);
    g_kpml4[0] = 0x00ABC000ULL | RW;                    /* "el nucleo" */
    g_kpml4[300] = 0x00DEF000ULL | RW;
    vmm_init();
    sombra = (uint64_t)pmm_alloc_frame();
    memset((void *)(uintptr_t)sombra, 0, 4096);
    vmm_kpti_pon(sombra);
    prueba_forma();
    prueba_fallos();
    prueba_sin_kpti();
    prueba_forma();
    TEST_MAIN_END("kpti_940");
}
