/* SOMA_1628_BSS_PEREZOSO: memoria bajo demanda para los arrays grandes del nucleo. Ver perezosa.h.
 *
 * Quien puede fallar aqui: el nucleo 0 (un hilo, o una interrupcion encima de el) y los secundarios mientras calculan su trozo de
 * smp_parallel. Por eso no se usa nada que no aguante a otro nucleo a la vez: los marcos salen del PMM con su cerrojo, las tablas
 * estan hechas desde el arranque y la entrada se publica con una comparacion atomica (si otro nucleo llego antes, su marco vale y el
 * de este vuelve). El marco se pone a cero ANTES de publicarlo, por una pagina de raspado propia de cada nucleo.
 * Pasar una entrada de "no presente" a "presente" no obliga a vaciar ninguna TLB: la CPU no guarda las ausencias. */
#include <stdint.h>
#include "perezosa.h"
#include "pmm.h"
#include "vmm.h"
#include "console.h"

/* los extremos los pone el enlazador a mas de 2 GiB de la imagen: hay que cargarlos con los 64 bits */
#define PZ_SIMBOLO(s) ({ uint64_t v_; __asm__ ("movabsq $" #s ", %0" : "=r"(v_)); v_; })

#define PZ_RASPA 64                       /* una pagina de raspado por nucleo (los 6 bits bajos de su APIC id) */
static uint64_t pz_ini, pz_fin, pz_raspa;
static uint64_t *pz_raspa_pte[PZ_RASPA];
static volatile uint32_t pz_raspa_de[PZ_RASPA];
static volatile uint32_t pz_paginas;

static inline uint32_t apic_bajo(void)
{
    uint32_t a = 1, b, c = 0, d;
    __asm__ volatile ("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    return (b >> 24) % PZ_RASPA;
}

void pz_inicia(void)
{
    uint64_t a = PZ_SIMBOLO(__pz_ini), b = (PZ_SIMBOLO(__pz_fin) + 4095) & ~4095ULL;
    if (b <= a) return;
    uint64_t r = (b + 0x1FFFFFULL) & ~0x1FFFFFULL;                    /* el raspado, en su propia tabla */
    for (uint64_t va = a; va < r; va += 0x200000ULL) if (vmm_map_page(va, 0, 0) != 0) return;      /* crea las tablas, sin paginas */
    for (int i = 0; i < PZ_RASPA; i++) {
        if (vmm_map_page(r + (uint64_t)i * 4096, 0, 0) != 0) return;
        pz_raspa_pte[i] = vmm_entrada(r + (uint64_t)i * 4096);
        if (!pz_raspa_pte[i]) return;
    }
    pz_raspa = r; pz_ini = a; pz_fin = b;
    kprint("NUCLEO: "); kprint_dec((uint32_t)((b - a) >> 10)); kprint(" KiB de tablas grandes, con memoria solo cuando se usen\n");
}

static void a_cero(void *p)
{
    uint64_t n = 512;
    __asm__ volatile ("rep stosq" : "+D"(p), "+c"(n) : "a"(0ULL) : "memory");
}

int pz_fallo(uint64_t cr2, uint64_t err)
{
    if (cr2 < pz_ini || cr2 >= pz_fin || (err & 0x1D)) return 0;      /* presente, usuario, bits reservados o ejecucion: fallo de verdad */
    uint64_t va = cr2 & ~4095ULL, *pte = vmm_entrada(va);
    if (!pte) return 0;
    if (__atomic_load_n(pte, __ATOMIC_ACQUIRE) & VMM_FLAG_PRESENT) return 1;      /* otro nucleo acaba de servirla */
    uint64_t f = (uint64_t)pmm_alloc_frame_pz();
    if (!f) return 0;                                                  /* sin memoria: se trata como un fallo de esa aplicacion (221) */
    /* Dos nucleos con el mismo hueco (APIC id a 64 de distancia): el segundo espera. Aqui IF=0 y nadie lo retiene sin soltarlo */
    uint32_t k = apic_bajo();
    while (__atomic_exchange_n(&pz_raspa_de[k], 1, __ATOMIC_ACQUIRE)) __asm__ volatile ("pause");
    uint64_t rv = pz_raspa + (uint64_t)k * 4096;
    *pz_raspa_pte[k] = f | VMM_FLAG_PRESENT | VMM_FLAG_WRITABLE | VMM_FLAG_NX;
    __asm__ volatile ("invlpg (%0)" : : "r"(rv) : "memory");
    a_cero((void *)(uintptr_t)rv);
    *pz_raspa_pte[k] = 0;
    __asm__ volatile ("invlpg (%0)" : : "r"(rv) : "memory");
    __atomic_store_n(&pz_raspa_de[k], 0, __ATOMIC_RELEASE);
    uint64_t cero = 0;
    if (!__atomic_compare_exchange_n(pte, &cero, f | VMM_FLAG_PRESENT | VMM_FLAG_WRITABLE | VMM_FLAG_NX, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        pmm_free_frame((uintptr_t)f);
        return 1;
    }
    __atomic_add_fetch(&pz_paginas, 1, __ATOMIC_RELAXED);
    /* como las tablas del nucleo, estos marcos no se devuelven: las pruebas de fugas los descuentan (640) */
    __atomic_add_fetch(&vmm_tablas_nucleo, 1, __ATOMIC_RELAXED);
    return 1;
}

void pz_cuenta(uint64_t *total, uint64_t *usada)
{
    if (total) *total = pz_fin - pz_ini;
    if (usada) *usada = (uint64_t)pz_paginas * 4096;
}
