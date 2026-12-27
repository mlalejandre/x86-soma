/* SOMA_1224_MAC_VENTANA: los ordenadores que hay y de cual es cada ROM (separado de mac_maq.c: la ventana lo necesita y la maquina va en otro proceso). Solo sus sumas
 * de comprobacion, que son los cuatro primeros bytes de cada una */
#include "mac_maq.h"
const struct mac_perfil MAC_PERFILES[MACP_N] = {
    { "Plus", "Macintosh Plus", 131072, 4096, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0 }, { "SE", "Macintosh SE", 262144, 4096, 1, 1, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0 }, { "Classic", "Macintosh Classic", 524288, 4096, 1, 1, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0 },
    { "IIcx", "Macintosh IIcx", 262144, 8192, 1, 1, 1, 30, 3, 9, 0, 0, 0, 16, 0, 0 },
    { "128K", "Macintosh 128K", 65536, 128, 0, 0, 0, 0, 0, 0, 0, 1, 0, 8, 0, 0 }, { "512K", "Macintosh 512K", 65536, 512, 0, 0, 0, 0, 0, 0, 0, 1, 0, 8, 0, 0 },
    { "II", "Macintosh II", 262144, 8192, 1, 1, 1, 20, 2, 9, 0, 0, 0, 16, 0, 0 }, { "IIx", "Macintosh IIx", 262144, 8192, 1, 1, 1, 30, 0, 9, 0, 0, 0, 16, 0, 0 }, { "SE30", "Macintosh SE/30", 262144, 8192, 1, 1, 1, 30, 1, 14, 1, 0, 0, 16, 0, 0 }, { "IIci", "Macintosh IIci", 524288, 8192, 1, 1, 1, 30, 3, 12, 0, 0, 1, 25, 0, 0 },
    { "Apple 1", "Apple 1", 256, 64, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 0 }, { "Apple II", "Apple II", 12288, 64, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 2, 0 },
    /* SOMA_1244_MAC_LC: mhz 32 el del IIvx: anda a cuatro veces 7,83 */
    { "LC", "Macintosh LC", 524288, 4096, 1, 1, 1, 20, 3, 14, 0, 0, 0, 16, 0, LC_V8 }, { "LC II", "Macintosh LC II", 524288, 8192, 1, 1, 1, 30, 3, 14, 0, 0, 0, 16, 0, LC_V8 }, { "Classic II", "Macintosh Classic II", 524288, 8192, 1, 1, 1, 30, 3, 14, 1, 0, 0, 16, 0, LC_EAGLE },
    { "Color Classic", "Macintosh Color Classic", 1048576, 8192, 1, 1, 1, 30, 3, 14, 0, 0, 0, 16, 0, LC_SPICE }, { "LC III", "Macintosh LC III", 1048576, 8192, 1, 1, 1, 30, 3, 14, 0, 0, 0, 25, 0, LC_SONORA }, { "IIvx", "Macintosh IIvx", 1048576, 8192, 1, 1, 1, 30, 3, 14, 0, 0, 0, 32, 0, LC_VASP },
    /* SOMA_1249_MAC_QUADRA */
    { "LC 475", "Macintosh LC 475", 1048576, 32768, 1, 1, 1, 40, 4, 14, 0, 0, 0, 25, 0, LC_JR }, { "Centris 650", "Macintosh Centris 650", 1048576, 32768, 1, 1, 1, 40, 0, 14, 0, 0, 0, 25, 0, LC_DJ }, { "Quadra 650", "Macintosh Quadra 650", 1048576, 32768, 1, 1, 1, 40, 0, 14, 0, 0, 0, 33, 0, LC_DJ },
    { "Performa 580", "Macintosh Performa 580", 1048576, 32768, 1, 1, 1, 40, 4, 14, 0, 0, 0, 33, 0, LC_F108 }, { "Performa 630", "Macintosh Performa 630", 1048576, 32768, 1, 1, 1, 40, 4, 14, 0, 0, 0, 33, 0, LC_F108 },
    { "Lisa", "Apple Lisa", 16384, 2048, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 3, 0 },      /* SOMA_1251_LISA */
};
const uint8_t AP1_MONITOR[256] = {
#include "ap1_monitor.inc"
};
#define P(m) (1u << MACP_##m)
static const struct { uint32_t suma, n, para; const char *nombre; } ROMS[] = {
    { 0x4D1EEEE1, 131072, P(PLUS), "Macintosh Plus (primera)" }, { 0x4D1EEAE1, 131072, P(PLUS), "Macintosh Plus (segunda)" }, { 0x4D1F8172, 131072, P(PLUS), "Macintosh Plus (tercera)" },
    { 0xB2E362A8, 262144, P(SE), "Macintosh SE" }, { 0xB306E171, 262144, P(SE), "Macintosh SE FDHD" }, { 0xA49F9914, 524288, P(CLASSIC), "Macintosh Classic" },
    { 0x28BA61CE, 65536, P(128) | P(512), "Macintosh 128K" }, { 0x28BA4E50, 65536, P(128) | P(512), "Macintosh 512K" }, { 0x97851DB6, 262144, P(II), "Macintosh II" }, { 0x9779D2C4, 262144, P(II), "Macintosh II" },
    { 0x97221136, 262144, P(IICX) | P(IIX) | P(SE30) | P(II), "Macintosh IIx, IIcx o SE/30" }, { 0x368CADFE, 524288, P(IICI), "Macintosh IIci" }, { 0x350EACF0, 524288, P(LC), "Macintosh LC" }, { 0x35C28F5F, 524288, P(LC2), "Macintosh LC II" },
    { 0x3193670E, 524288, P(CLASSIC2), "Macintosh Classic II" }, { 0xECD99DC0, 1048576, P(COLOR), "Color Classic" }, { 0xECD99DC7, 1048576, P(COLOR), "Color Classic" }, { 0xECBBC41C, 1048576, P(LC3), "Macintosh LC III" }, { 0x4957EB49, 1048576, P(IIVX), "Macintosh IIvx o IIvi" }, { 0x49579803, 1048576, P(IIVX), "Macintosh IIvx" }, { 0xFF7439EE, 1048576, P(LC475), "LC 475 o Quadra 605" },
    { 0xF1A6F343, 1048576, P(C650) | P(Q650), "Centris 610 o 650" }, { 0xF1ACAD13, 1048576, P(C650) | P(Q650), "Quadra 610, 650 u 800" }, { 0x06684214, 1048576, P(P580) | P(P630), "Performa 580 o 630" }, { 0x064DC91D, 1048576, P(P580) | P(P630), "Performa 580 (segunda)" },
};
static uint32_t suma_de(const uint8_t *r, uint32_t n) { uint32_t s = 0; for (uint32_t i = 4; i + 1 < n; i += 2) s += (uint32_t)r[i] << 8 | r[i + 1]; return s; }
/* SOMA_1243_APPLE_1_Y_II: las de antes del Mac no llevan suma: se conocen por su tamano, a donde arrancan y sus primeras instrucciones */
static uint32_t apple(const uint8_t *r, uint32_t n, const char **nombre, int *bien)
{
    *bien = 1;
    if (n == 256 && r[0xFC] == 0 && r[0xFD] == 0xFF) { *nombre = "Apple 1"; return P(AP1); }
    if (n == 256 && r[1] == 0x20 && r[3] == 0 && r[5] == 3 && r[7] == 0x3C) { *nombre = "Disk II"; return MACR_DISCO; }
    if (n == 16384 && !r[0] && !r[4] && r[5] == 0xFE) { *nombre = "Apple Lisa"; return P(LISA); }      /* SOMA_1251_LISA: arranca en FExxxx */
    if (n == 8192 && !r[0] && (!r[2] || r[2] == 0xFE)) { *nombre = r[2] ? "Apple Lisa (la de los impares)" : "Apple Lisa (la de los pares)"; return r[2] ? MACR_LISA_B : MACR_LISA_A; }
    if (n == 4096 && r[0] == 0x4C && r[1] == 0xB0 && r[2] == 0xE2) { *nombre = "BASIC del Apple 1"; return MACR_BASIC; }
    if (n == 12288 && ((r[n - 4] == 0x62 && r[n - 3] == 0xFA) || (r[n - 4] == 0x59 && r[n - 3] == 0xFF))) { *nombre = r[n - 4] == 0x62 ? "Apple II Plus" : "Apple II"; return P(AP2); }
    *bien = 0; if (n == 16384 && r[n - 4] == 0x62 && r[n - 3] == 0xFA) { *nombre = "Apple IIe"; *bien = 1; }
    return 0;
}
uint32_t mac_rom_que(const uint8_t *r, uint32_t n, const char **nombre, int *bien)
{
    *nombre = 0; *bien = 0; if (n < 65536) return apple(r, n, nombre, bien);
    uint32_t s = (uint32_t)r[0] << 24 | (uint32_t)r[1] << 16 | (uint32_t)r[2] << 8 | r[3];
    for (uint32_t i = 0; i < sizeof ROMS / sizeof *ROMS; i++) if (ROMS[i].suma == s) { *nombre = ROMS[i].nombre; *bien = n >= ROMS[i].n && (suma_de(r, ROMS[i].n) == s || suma_de(r, 262144 < n ? 262144 : n) == s); return n >= ROMS[i].n ? ROMS[i].para : 0; }
    return 0;
}
