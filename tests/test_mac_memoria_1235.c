/* SOMA_1235_MAC_MEMORIA: la prueba de memoria de una ROM al encender (tests/asm/mac_memoria_1235.s) en el Plus, el SE y el Classic, a cada velocidad, con el raton quieto y
 * moviendose. Antes, el puntero que SOMA escribe en la memoria baja caia en medio de la prueba: la cara triste 03FFFF. Y con el sistema en marcha, el puntero sigue. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mac_maq.h"
static const uint8_t K[] = {
    0x00, 0x00, 0x20, 0x00, 0x00, 0x40, 0x00, 0x08, 0x46, 0xFC, 0x27, 0x00, 0x4E, 0xF9, 0x00, 0x40, 0x00, 0x12, 0x13, 0xFC, 0x00, 0x7F, 0x00, 0xEF, 0xE7,
    0xFE, 0x13, 0xFC, 0x00, 0x0F, 0x00, 0xEF, 0xFF, 0xFE, 0x7E, 0x00, 0x20, 0x3C, 0xB6, 0xDB, 0x6D, 0xB6, 0x22, 0x3C, 0xDB, 0x6D, 0xB6, 0xDB, 0x24, 0x3C,
    0x6D, 0xB6, 0xDB, 0x6D, 0x26, 0x3C, 0x00, 0x3F, 0xFF, 0xF0, 0x91, 0xC8, 0x20, 0xC0, 0x20, 0xC1, 0x20, 0xC2, 0xB1, 0xC3, 0x65, 0xF6, 0x91, 0xC8, 0xB0,
    0x98, 0x66, 0x10, 0xB2, 0x98, 0x66, 0x0C, 0xB4, 0x98, 0x66, 0x08, 0xB1, 0xC3, 0x65, 0xF0, 0x7E, 0x01, 0x60, 0xFE, 0x7E, 0x02, 0x60, 0xFA
};
static int sectores(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)x; (void)u; (void)l; (void)n; (void)b; (void)e; return -1; }
int main(void)
{
    static uint8_t sec[64 * 512]; uint8_t *rom = calloc(1, 524288), *ram = malloc(4u << 20); struct mac_maq *m = calloc(1, sizeof *m); memcpy(rom, K, sizeof K); int mal = 0; uint32_t f;
    for (int mod = 0; mod < 3; mod++) for (uint32_t vel = 1; vel <= 8; vel *= 2) for (int mueve = 0; mueve < 2; mueve++) {
        memset(m, 0, sizeof *m); m->factor = vel; m->sectores = sectores; m->sec = sec;
        if (mac_enciende(m, mod, ram, 4u << 20, rom, 524288, 0)) { puts("test_mac_memoria_1235: no enciende"); return 1; }
        for (int i = 0; i < 4000 && !m->c.d[7]; i++) { mac_raton(m, mueve ? i % 512 : 256, 171, 0); (void)mac_corre(m, 16000, &f); }
        if (m->c.d[7] != 1) { printf("test_mac_memoria_1235: FALLO: %s a x%u, raton %s: %s (%06X)\n", m->p->corto, vel, mueve ? "moviendose" : "quieto", m->c.d[7] ? "memoria mal" : "no acaba", m->c.a[0]); mal++; }
        /* el sistema, ya en marcha */
        mac_e32(m, 0x2AE, 0x400000); mac_e8(m, 0x8CF, 0xFF); mac_raton(m, 33, 44, 0); (void)mac_corre(m, 16000, &f); if (mac_l32(m, 0x82C) != (44u << 16 | 33)) { puts("test_mac_memoria_1235: FALLO: el puntero no sigue"); mal++; }
    }
    free(rom); free(ram); free(m); if (mal) return 1;
    puts("test_mac_memoria_1235: OK (la prueba de memoria pasa en los tres, con el raton como sea)"); return 0;
}
