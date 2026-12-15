/* SOMA_817_ACPI_APARTE: las regiones del AML que no caben en su misma direccion se proyectan aparte (acpi_mapa.h). En el OptiPlex
 * 5090 el DSDT lee 0xE00A3000 (ECAM del CNVi), que cae en la ventana de la pantalla (0xE0000000): el DSDT entero no cargaba.
 *   cc ... tests/test_acpi_aparte_817.c */
#include <stdio.h>
#include <string.h>
#include "../src/arch/x86_64/acpi_mapa.h"
static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
int main(void)
{
    struct acpi_apartes A; memset(&A, 0, sizeof A);
    uint64_t va = 0, fis = 0, n = 0;
    /* la del Dell: 256 bytes en 0xE00A3000 */
    CK(acpi_aparte_busca(&A, 0xE00A3000ULL, 256, &va, &fis, &n) == 1, "nueva: hay que proyectarla");
    CK(va == ACPI_APARTE_VA && fis == 0xE00A3000ULL && n == 4096, "una pagina, al principio de la ventana aparte");
    acpi_aparte_apunta(&A, fis, va, n);
    CK(acpi_aparte_busca(&A, 0xE00A3000ULL, 256, &va, &fis, &n) == 0 && va == ACPI_APARTE_VA, "otra vez: la misma (no se gasta sitio)");
    CK(acpi_aparte_busca(&A, 0xE00A3010ULL, 4, &va, &fis, &n) == 0 && va == ACPI_APARTE_VA + 0x10, "dentro: con su desplazamiento");
    /* a caballo de dos paginas */
    CK(acpi_aparte_busca(&A, 0xE00A4FF0ULL, 0x20, &va, &fis, &n) == 1 && fis == 0xE00A4000ULL && n == 8192 && va == ACPI_APARTE_VA + 4096, "dos paginas, detras de la anterior");
    acpi_aparte_apunta(&A, fis, va, n);
    CK(acpi_aparte_busca(&A, 0xE00A5008ULL, 8, &va, &fis, &n) == 0 && va == ACPI_APARTE_VA + 4096 + 0x1008, "la segunda pagina de esa");
    /* lo que no esta entero en una ya hecha, va a otra */
    CK(acpi_aparte_busca(&A, 0xE00A3F00ULL, 0x200, &va, &fis, &n) == 1 && fis == 0xE00A3000ULL && n == 8192, "a caballo de una hecha y otra: nueva");
    /* limites */
    CK(acpi_aparte_busca(&A, 0x1000, ACPI_APARTE_TAM + 1, &va, &fis, &n) == -1, "mas grande que la ventana: no");
    CK(acpi_aparte_busca(&A, 0xFFFFFFFFFFFFFFF0ULL, 0x100, &va, &fis, &n) == -1, "da la vuelta: no");
    { struct acpi_apartes B; memset(&B, 0, sizeof B);
      for (int i = 0; i < ACPI_APARTE_MAX; i++) { CK(acpi_aparte_busca(&B, 0x100000000ULL + (uint64_t)i * 0x10000, 16, &va, &fis, &n) == 1, "caben 32"); acpi_aparte_apunta(&B, fis, va, n); }
      CK(acpi_aparte_busca(&B, 0x900000000ULL, 16, &va, &fis, &n) == -1, "la 33: no cabe");
      CK(acpi_aparte_busca(&B, 0x100000000ULL + 5 * 0x10000, 16, &va, &fis, &n) == 0, "pero las hechas se siguen encontrando"); }
    { struct acpi_apartes C; memset(&C, 0, sizeof C);
      CK(acpi_aparte_busca(&C, 0x2000, ACPI_APARTE_TAM, &va, &fis, &n) == 1, "1 GiB justo cabe"); acpi_aparte_apunta(&C, fis, va, n);
      CK(acpi_aparte_busca(&C, 0x80000000ULL, 16, &va, &fis, &n) == -1, "y despues ya no queda sitio"); }
    /* y la clase de siempre no cambia: la del Dell es "si" (el choque con la pantalla lo ve acpi_sys.c al proyectar) */
    CK(acpi_mapa_clase(0xE00A3000ULL, 256, 0x4000000000ULL, 3963ULL << 20) == ACPI_MAPA_SI, "0xE00A3000 no es del monton");
    CK(ACPI_APARTE_VA + ACPI_APARTE_TAM == 0x8000000000ULL, "la ventana aparte acaba justo donde empieza la de los procesos (512 GiB)");
    printf("test_acpi_aparte_817: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
