/* SOMA_1224_MAC_VENTANA: los ordenadores que hay y de cual es cada ROM (separado de mac_maq.c: la ventana lo necesita y la maquina va en otro proceso). Solo sus sumas
 * de comprobacion, que son los cuatro primeros bytes de cada una */
#include "mac_maq.h"
const struct mac_perfil MAC_PERFILES[MACP_N] = {
    { "Plus", "Macintosh Plus", 131072, 4096, 0, 0, 0 }, { "SE", "Macintosh SE", 262144, 4096, 1, 1, 0 }, { "Classic", "Macintosh Classic", 524288, 4096, 1, 1, 0 }, { "IIcx", "Macintosh IIcx", 262144, 8192, 1, 1, 1 },
};
static const struct { uint32_t suma, n; int modelo; const char *nombre; } ROMS[] = {
    { 0x4D1EEEE1, 131072, MACP_PLUS, "Macintosh Plus (primera)" }, { 0x4D1EEAE1, 131072, MACP_PLUS, "Macintosh Plus (segunda)" }, { 0x4D1F8172, 131072, MACP_PLUS, "Macintosh Plus (tercera)" },
    { 0xB2E362A8, 262144, MACP_SE, "Macintosh SE" }, { 0xB306E171, 262144, MACP_SE, "Macintosh SE FDHD" }, { 0xA49F9914, 524288, MACP_CLASSIC, "Macintosh Classic" },
    { 0x28BA61CE, 65536, -1, "Macintosh 128K" }, { 0x28BA4E50, 65536, -1, "Macintosh 512K" }, { 0x97851DB6, 262144, -1, "Macintosh II" }, { 0x9779D2C4, 262144, -1, "Macintosh II" },
    { 0x97221136, 262144, MACP_IICX, "Macintosh IIx, IIcx o SE/30" }, { 0x368CADFE, 524288, -1, "Macintosh IIci" }, { 0x350EACF0, 524288, -1, "Macintosh LC" }, { 0x35C28F5F, 524288, -1, "Macintosh LC II" },
    { 0xECD99DC7, 1048576, -1, "Color Classic" }, { 0xECBBC41C, 1048576, -1, "Macintosh LC III" }, { 0x49579803, 1048576, -1, "Macintosh IIvx" }, { 0xFF7439EE, 1048576, -1, "LC 475 o Quadra 605" },
    { 0xF1A6F343, 1048576, -1, "Centris 610 o 650" }, { 0xF1ACAD13, 1048576, -1, "Quadra 610, 650 u 800" }, { 0x06684214, 1048576, -1, "Performa 580 o 630" },
};
static uint32_t suma_de(const uint8_t *r, uint32_t n) { uint32_t s = 0; for (uint32_t i = 4; i + 1 < n; i += 2) s += (uint32_t)r[i] << 8 | r[i + 1]; return s; }
int mac_rom_que(const uint8_t *r, uint32_t n, const char **nombre, int *bien)
{
    *nombre = 0; *bien = 0; if (n < 65536) return -1;
    uint32_t s = (uint32_t)r[0] << 24 | (uint32_t)r[1] << 16 | (uint32_t)r[2] << 8 | r[3];
    for (uint32_t i = 0; i < sizeof ROMS / sizeof *ROMS; i++) if (ROMS[i].suma == s) { *nombre = ROMS[i].nombre; *bien = n >= ROMS[i].n && (suma_de(r, ROMS[i].n) == s || suma_de(r, 262144 < n ? 262144 : n) == s); return n >= ROMS[i].n ? ROMS[i].modelo : -1; }
    return -1;
}
