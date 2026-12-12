/* SOMA_741_CBIOS: las BIOS libres incrustadas en SOMA (C-BIOS del MSX1) */
#ifndef SOMA_EMU_BIOS_LIBRES_H
#define SOMA_EMU_BIOS_LIBRES_H
#include <stdint.h>
/* la BIOS libre con ese nombre de archivo ("cbios_main_msx1.rom"...), o 0; *n, su tamano */
const uint8_t *emu_bios_libre(const char *nombre, uint32_t *n);
#endif
