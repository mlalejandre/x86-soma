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
#endif
