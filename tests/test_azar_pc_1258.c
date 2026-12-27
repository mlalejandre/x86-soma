/* SOMA_1258_AZAR: los seis PC con ROM, discos y programas al azar: hagan lo que hagan, ninguna escribe ni lee fuera de lo suyo. Lo miran los comprobadores del
 * compilador (memoria y cuentas sin definir). Con dos numeros, cuantas vueltas y por cual se empieza: asi se repite la que falle, o se le dedican horas.
 * ./build/tests/test_azar_pc_1258 5000 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static uint32_t S; static uint32_t rnd(void) { S = S * 1103515245u + 12345u; return S >> 8; }
static struct pc_maq M; static uint8_t RAM[80u << 20]; static uint32_t px[1600 * 1200]; static char T[20000];
static int sec(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)x; (void)u; (void)l; if (rnd() % 5 == 0) return 1; if (rnd() % 17 == 0) return -1; if (!e) for (uint32_t i = 0; i < n * 512; i++) b[i] = (uint8_t)rnd(); return 0; }
int main(int c, char **v)
{
    int vueltas = c > 1 ? atoi(v[1]) : 8;
    for (int k = c > 2 ? atoi(v[2]) : 0; k < vueltas; k++) {
        S = 99u + (uint32_t)k * 7919u; int p = (int)(rnd() % PCP_N); if (c > 1) fprintf(stderr, "\r%d %s      ", k, PC_PERFILES[p].clave);
        memset(&M, 0, sizeof M); M.sectores = sec; pcm_enciende(&M, &PC_PERFILES[p], RAM, sizeof RAM); pcm_disco(&M, 0, rnd() % 2 ? 2880 : 0, 0); pcm_disco(&M, 2, rnd() % 2 ? 65536 : 0, 0);
        for (int i = 0; i < 30; i++) (void)pcm_corre(&M, 10000);
        for (uint32_t i = 0; i < 65536; i++) RAM[0x20000 + i] = (uint8_t)rnd();
        /* sembrar accesos a puertos: in/out con DX al azar */
        for (int i = 0; i < 400; i++) { uint32_t a = 0x20100 + rnd() % 60000; static const uint8_t K[][3] = { { 0xBA, 0, 0 }, { 0xEE, 0x90, 0x90 }, { 0xEC, 0x90, 0x90 }, { 0xEF, 0xED, 0x90 }, { 0xCD, 0x10, 0x90 }, { 0xCD, 0x13, 0x90 }, { 0xCD, 0x15, 0x90 }, { 0xCD, 0x33, 0x90 }, { 0xCD, 0x16, 0x90 } }; int q = (int)(rnd() % 9); memcpy(RAM + a, K[q], 3); if (!q) { RAM[a + 1] = (uint8_t)rnd(); RAM[a + 2] = (uint8_t)(rnd() % 5 == 0 ? rnd() : rnd() & 3); } }
        M.c.parado = 0; for (int s = 0; s < 4; s++) { M.c.s[s].sel = 0x2000; M.c.s[s].base = 0x20000; } M.c.r[PC_SP].d = 0xFFF0; pcc_salta_a(&M.c, 0x2000, 0x100);
        for (int i = 0; i < 30; i++) { int g = 0; while (pcm_corre(&M, 5000) && g++ < 20) { } pcm_tecla(&M, (uint8_t)(rnd() & 0x7F), rnd() & 1, rnd() & 1); pcm_raton_empuja(&M, (int)(rnd() % 99) - 49, (int)(rnd() % 99) - 49); pcm_raton(&M, rnd() & 0xFFFF, rnd() & 0xFFFF, rnd() & 7);
            if (i % 7 == 0) { int w = 0, h = 0; pcm_imagen(&M, px, &w, &h, rnd()); (void)pcm_informe(&M, T, sizeof T); (void)pcm_texto(&M, T, sizeof T); M.c.parado = 0; if (!(M.c.cr0 & 1)) pcc_salta_a(&M.c, 0x2000, (uint16_t)(0x100 + rnd() % 60000)); } }
    }
    printf("test_azar_pc_1258: OK (%d vueltas)\n", vueltas); return 0;
}
