/* SOMA_443_I219_RESCATE: que regiones del AML se proyectan (acpi_mapa.h). El Dell OptiPlex 5090 tiene el MMIO de 64 bits del
 * PCI a partir de 256 GiB, junto al monton del nucleo: el DSDT no cargaba porque se rechazaba toda la ventana.
 *   cc ... tests/test_acpi_mapa_443.c */
#include <stdio.h>
#include "../src/arch/x86_64/acpi_mapa.h"
static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
int main(void)
{
    const uint64_t M = 0x0000004000000000ULL, T = 3963ULL << 20;   /* el monton del Dell: 3963 MiB */
    CK(acpi_mapa_clase(0x6001110000ULL, 0x100, M, T) == ACPI_MAPA_SI, "el MMIO del PCI a 384 GiB (el audio, CNVi...): se proyecta");
    CK(acpi_mapa_clase(0xFED40000ULL, 0x1000, M, T) == ACPI_MAPA_SI, "el MMIO de siempre, bajo 4 GiB");
    CK(acpi_mapa_clase(M + 0x1000, 16, M, T) == ACPI_MAPA_NO, "dentro del monton: no");
    CK(acpi_mapa_clase(M + (5ULL << 30) - 16, 16, M, T) == ACPI_MAPA_NO, "en el margen del monton: no");
    CK(acpi_mapa_clase(M + (5ULL << 30), 16, M, T) == ACPI_MAPA_SI, "pasado el margen: si");
    CK(acpi_mapa_clase(M - 8, 16, M, T) == ACPI_MAPA_NO, "a caballo del principio: no");
    CK(acpi_mapa_clase(0xFFFFFFFFFFFFF000ULL, 0x100, M, T) == ACPI_MAPA_AUSENTE, "un BAR de un dispositivo ausente (todo unos): FF");
    CK(acpi_mapa_clase(1ULL << 50, 0x10, M, T) == ACPI_MAPA_AUSENTE, "mas alla de lo que direcciona la CPU: FF");
    CK(acpi_mapa_clase(1ULL << 50, 0x100000, M, T) == ACPI_MAPA_NO, "y si es grande, no");
    CK(acpi_mapa_clase(0xFFFFFFFFFFFFFFF0ULL, 0x100, M, T) == ACPI_MAPA_AUSENTE, "una que da la vuelta: FF");
    CK(acpi_mapa_clase(0x1000, 0, M, T) == ACPI_MAPA_SI, "longitud 0 cuenta como 1");
    printf("test_acpi_mapa_443: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
