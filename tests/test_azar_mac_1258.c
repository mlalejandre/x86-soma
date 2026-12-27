/* SOMA_1258_AZAR: los Mac, el Lisa y los Apple 1 y II con ROM, discos y programas al azar: hagan lo que hagan, ninguna escribe ni lee fuera de lo suyo. Lo miran los comprobadores del
 * compilador (memoria y cuentas sin definir). Con un numero, cuantas vueltas; el segundo cambia el azar. La que falle sale siempre igual con los mismos numeros.
 * ./build/tests/test_azar_mac_1258 5000 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mac_maq.h"
#include "lisa_maq.h"
#include "ap_maq.h"
static uint32_t S; static uint32_t rnd(void) { S = S * 1103515245u + 12345u; return S >> 8; }
static int sec(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)x; (void)u; (void)l; if (rnd() % 5 == 0) return 1; if (rnd() % 17 == 0) return -1; if (!e) for (uint32_t i = 0; i < n * 512; i++) b[i] = (uint8_t)rnd(); return 0; }
static void llena(uint8_t *b, uint32_t n, uint32_t base) { for (uint32_t i = 0; i < n; i++) b[i] = (uint8_t)rnd(); /* vectores a la propia ROM, y saltos y accesos frecuentes */
    for (uint32_t i = 0; i + 4 <= 1024 && i + 4 <= n; i += 4) { uint32_t v = base + (rnd() % (n - 16) & ~1u); b[i] = v >> 24; b[i + 1] = v >> 16; b[i + 2] = v >> 8; b[i + 3] = v; } b[0] = 0; b[1] = 0; b[2] = 0x20; b[3] = 0; }
int main(int c, char **v)
{
    int vueltas = c > 1 ? atoi(v[1]) : 60; uint32_t s0 = c > 2 ? (uint32_t)atoi(v[2]) : 1; static struct mac_maq M; static struct lisa_maq L; static struct ap_maq A; static uint8_t SEC[64 * 512]; static uint32_t px[1152 * 870]; static char inf[16000];
    uint8_t *ram = malloc(64u << 20), *rom = malloc(1u << 20);
    for (int k = 0; k < vueltas; k++) {
        S = s0 + (uint32_t)k * 7919u; int mod = (int)(rnd() % MACP_N); const struct mac_perfil *p = &MAC_PERFILES[mod]; uint32_t f; if (c > 1) fprintf(stderr, "\r%d %s            ", k, p->largo);
        if (p->ap == 3) { uint8_t pr[64] = { 0 }; llena(rom, 16384, 0xFE0000); memset(&L, 0, sizeof L); L.sectores = sec; L.factor = 1 + rnd() % 4; lisa_disco(&L, 0, rnd() % 3 ? 819 : 0, 0); lisa_disco(&L, 2, rnd() % 3 ? 9728 * 532 / 512 : 0, 0); lisa_enciende(&L, ram, rom, 16384, rnd(), pr);
            for (int i = 0; i < 40; i++) { uint32_t us = 5000; int g = 0; while (lisa_corre(&L, us, &f) && g++ < 50) us = f ? f : 1; L.son_n = 0; lisa_tecla(&L, rnd() & 127, rnd() & 1); lisa_raton(&L, rnd() % 800 - 40, rnd() % 400 - 20, rnd() & 1); if (i % 13 == 0) { lisa_imagen(&L, px); lisa_informe(&L, inf, sizeof inf); L.apagado = 0; L.c.doble_fallo = 0; L.c.pc = 0xFE0000 + (rnd() % 16000 & ~1u); } } continue; }
        if (p->ap) { llena(rom, 12288 + 256, 0); memset(&A, 0, sizeof A); A.sectores = sec; A.factor = 1; ap_disco(&A, 0, 280, 0); ap_enciende(&A, p->ap, ram, rom, 12288 + 256);
            for (int i = 0; i < 40; i++) { uint32_t us = 5000; int g = 0; while (ap_corre(&A, us, &f) && g++ < 50) us = f ? f : 1; A.son_n = 0; ap_tecla(&A, rnd() & 255); if (i % 13 == 0) { ap_imagen(&A, px); ap_informe(&A, inf, sizeof inf); A.c.pc = (uint16_t)rnd(); } } continue; }
        uint32_t base = p->ii ? 0x40800000u : p->rom_n > 131072 && !p->viejo ? 0x400000u : 0x400000u; llena(rom, p->rom_n, base); memset(&M, 0, sizeof M); M.sectores = sec; M.sec = SEC; M.factor = 1; mac_monitor(&M, rnd() % 3);
        if (mac_enciende(&M, mod, ram, p->ram_kb * 1024u, rom, p->rom_n, rnd())) continue;
        for (int u = 0; u < 4; u++) mac_disco(&M, u, 0, rnd() % 2 ? 1600 : 0, 0);
        for (int i = 0; i < 40; i++) { uint32_t us = 5000; int g = 0; while (mac_corre(&M, us, &f) && g++ < 50) us = f ? f : 1; M.son_n = 0; mac_tecla(&M, rnd() & 127, rnd() & 1); mac_raton(&M, (int)(rnd() % 700), (int)(rnd() % 500), rnd() & 1);
            if (i % 13 == 0) { mac_imagen(&M, px); mac_informe(&M, inf, sizeof inf); if (p->cpu) { M.c30.doble_fallo = 0; M.c30.parado = 0; M.c30.pc = base + (rnd() % (p->rom_n - 64) & ~1u); } else { M.c.doble_fallo = 0; M.c.parado = 0; M.c.pc = base + (rnd() % (p->rom_n - 64) & ~1u); } } }
    }
    printf("test_azar_mac_1258: OK (%d vueltas)\n", vueltas); return 0;
}
