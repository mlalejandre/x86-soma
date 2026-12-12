/* SOMA_741_CBIOS: las BIOS libres que trae SOMA, incrustadas con .incbin (la ruta es relativa a la raiz del proyecto, desde donde
 * corre make). De momento, C-BIOS 0.33 del MSX1 (third_party/cbios: BSD; ver su LICENCIA.txt): la usa Consolas si no hay
 * otra BIOS del MSX en roms/bios. */
#include "emu_bios_libres.h"
__asm__(".section .rodata\n"
        ".balign 4\n.globl bl_cbios_main_ini\n.globl bl_cbios_main_fin\nbl_cbios_main_ini:\n.incbin \"third_party/cbios/cbios_main_msx1.rom\"\nbl_cbios_main_fin:\n"
        ".balign 4\n.globl bl_cbios_logo_ini\n.globl bl_cbios_logo_fin\nbl_cbios_logo_ini:\n.incbin \"third_party/cbios/cbios_logo_msx1.rom\"\nbl_cbios_logo_fin:\n"
        ".previous\n");
extern const uint8_t bl_cbios_main_ini[], bl_cbios_main_fin[], bl_cbios_logo_ini[], bl_cbios_logo_fin[];
static const struct { const char *nombre; const uint8_t *ini, *fin; } T[] = {
    { "cbios_main_msx1.rom", bl_cbios_main_ini, bl_cbios_main_fin },
    { "cbios_logo_msx1.rom", bl_cbios_logo_ini, bl_cbios_logo_fin },
};
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
const uint8_t *emu_bios_libre(const char *nombre, uint32_t *n)
{
    for (unsigned i = 0; nombre && i < sizeof T / sizeof T[0]; i++)
        if (igual(T[i].nombre, nombre)) { if (n) *n = (uint32_t)(T[i].fin - T[i].ini); return T[i].ini; }
    if (n) *n = 0;
    return 0;
}
