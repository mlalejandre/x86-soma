#ifndef SOMA_ACPI_MAPA_H
#define SOMA_ACPI_MAPA_H
/* SOMA_443_I219_RESCATE: que hacer con una region de memoria que pide el AML (uacpi_kernel_map). En el Dell OptiPlex 5090 la
 * ventana de MMIO de 64 bits del PCI empieza en 256 GiB, donde esta el monton del nucleo: antes se rechazaba toda la ventana
 * (256..512 GiB) y el DSDT no cargaba (CNVW.CWAR). Ahora solo lo que de verdad ocupa el monton; y una direccion imposible (mas
 * alla de lo que direcciona la CPU) se lee como un dispositivo ausente (todo a FF), como pasa en el hardware. */
#include <stdint.h>
enum { ACPI_MAPA_SI, ACPI_MAPA_AUSENTE, ACPI_MAPA_NO };
static inline int acpi_mapa_clase(uint64_t addr, uint64_t len, uint64_t monton, uint64_t monton_tam)
{
    if (!len) len = 1;
    uint64_t fin = addr + len;
    if (fin < addr || fin > (1ULL << 46)) return (addr & 0xFFFu) + len <= 8192 ? ACPI_MAPA_AUSENTE : ACPI_MAPA_NO;
    uint64_t a = addr & ~0xFFFULL, e = (fin + 0xFFFULL) & ~0xFFFULL;
    uint64_t m1 = monton + ((monton_tam + (1ULL << 30) - 1) & ~((1ULL << 30) - 1)) + (1ULL << 30);   /* el monton y 1 GiB de margen */
    if (a < m1 && e > monton) return ACPI_MAPA_NO;
    return ACPI_MAPA_SI;
}
/* SOMA_817_ACPI_APARTE: una region que no se puede proyectar en su misma direccion (la de la pantalla, 0xE0000000..+64 MiB; el
 * monton del nucleo; una pagina ya ocupada por otra cosa) se proyecta APARTE, en una ventana propia al final de los primeros 512 GiB
 * (la parte de la tabla de paginas que comparten todos los procesos). En el OptiPlex 5090 el AML lee 0xE00A3000 (la configuracion
 * PCI del CNVi, en la ECAM a 0xE0000000) al cargar el DSDT: chocaba con la pantalla y el DSDT entero no cargaba. */
#define ACPI_APARTE_VA  0x0000007FC0000000ULL     /* 511 GiB */
#define ACPI_APARTE_TAM 0x0000000040000000ULL     /* 1 GiB */
#define ACPI_APARTE_MAX 32
struct acpi_aparte { uint64_t fis, va, n; };
struct acpi_apartes { struct acpi_aparte t[ACPI_APARTE_MAX]; int n; uint64_t sig; };
/* donde queda [addr, addr+len): 0 = ya proyectada (*va: la direccion de addr); 1 = hay que proyectar n bytes desde la pagina
 * fisica *fis en *va (la de esa pagina) y apuntarlo con acpi_aparte_apunta; -1 = no cabe */
static inline int acpi_aparte_busca(const struct acpi_apartes *A, uint64_t addr, uint64_t len, uint64_t *va, uint64_t *fis, uint64_t *n)
{
    if (!len) len = 1;
    if (addr + len < addr) return -1;
    uint64_t a = addr & ~0xFFFULL, e = (addr + len + 0xFFFULL) & ~0xFFFULL;
    for (int i = 0; i < A->n; i++)
        if (a >= A->t[i].fis && e <= A->t[i].fis + A->t[i].n) { *va = A->t[i].va + (addr - A->t[i].fis); return 0; }
    uint64_t sig = A->sig ? A->sig : ACPI_APARTE_VA;
    if (A->n >= ACPI_APARTE_MAX || e - a > ACPI_APARTE_TAM || sig + (e - a) > ACPI_APARTE_VA + ACPI_APARTE_TAM) return -1;
    *va = sig; *fis = a; *n = e - a;
    return 1;
}
static inline void acpi_aparte_apunta(struct acpi_apartes *A, uint64_t fis, uint64_t va, uint64_t n)
{
    if (A->n >= ACPI_APARTE_MAX) return;
    A->t[A->n].fis = fis; A->t[A->n].va = va; A->t[A->n].n = n; A->n++;
    A->sig = va + n;
}
#endif
