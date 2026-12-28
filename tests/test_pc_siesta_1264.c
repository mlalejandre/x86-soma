/* SOMA_1264_SIESTA: preguntar por una tecla no frena a quien trabaja, y quien no hace nada deja descansar al anfitrion */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor M; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4];
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_siesta_1264: FALLO linea %d: %s\n", __LINE__, #x); fallos++; } } while (0)
int main(void)
{
    uint8_t *img = malloc(PC_IMG_MAX), *buf = malloc(PC_BUF_MAX), *ram = calloc(1, pcmo_ram(2)); uint32_t v[3][3];
    static const uint8_t lee[24] = { 0xB4, 0x3F, 0xCD, 0x21, 0xB4, 0x11, 0xCD, 0x16, 0x2E, 0xFF, 0x06, 0x00, 0x03, 0x75, 0xF1, 0x2E, 0xFF, 0x06, 0x02, 0x03, 0xEB, 0xEA };       /* lee una letra (INT 21h, 3Fh) y pregunta; cuenta en CS:300 */
    static const uint8_t cuenta[24] = { 0xB9, 0x20, 0x03, 0xE2, 0xFE, 0x42, 0xB4, 0x11, 0xCD, 0x16, 0x2E, 0xFF, 0x06, 0x00, 0x03, 0x75, 0xEF, 0x2E, 0xFF, 0x06, 0x02, 0x03, 0xEB, 0xE8 };   /* 800 vueltas de cuentas, DX = DX + 1 y pregunta */
    static const uint8_t nada[24] = { 0xB4, 0x0B, 0xCD, 0x21, 0xB4, 0x11, 0xCD, 0x16, 0x2E, 0xFF, 0x06, 0x00, 0x03, 0x75, 0xF1, 0x2E, 0xFF, 0x06, 0x02, 0x03, 0xEB, 0xEA };      /* solo pregunta */
    for (int p = 0; p < 3; p++) for (int k = 0; k < 3; k++) {
        static struct pc_req q; memset(&q, 0, sizeof q); q.ipms = p == 0 ? 8000 : p == 1 ? 54000 : 200000; q.perfil = 2; memset(ram, 0, 1024 * 1024);
        OK(pcmo_enciende(&M, &K, img, buf, SON, ram, pcmo_ram(2), &q, archivo) == 0);
        struct pc_maq *m = &M.m; struct pcc *c = &m->c; for (int i = 0; i < 20; i++) (void)pcm_corre(m, 16000);
        ram[0x84] = 0x00; ram[0x85] = 0x02; ram[0x86] = 0x60; ram[0x87] = 0; ram[0x800] = 0xCF;
        memcpy(ram + 0x600, k == 0 ? lee : k == 1 ? cuenta : nada, 24);
        c->s[PC_SS].sel = 0x60; c->s[PC_SS].base = 0x600; c->r[PC_SP].w = 0x1000; c->fl |= PF_I; c->parado = 0; m->alarma = 0; pcc_salta_a(c, 0x60, 0);
        for (int i = 0; i < 16; i++) (void)pcm_corre(m, 16000);
        v[p][k] = ram[0x900] | (uint32_t)ram[0x901] << 8 | (uint32_t)ram[0x902] << 16 | (uint32_t)ram[0x903] << 24;
    }
    for (int p = 0; p < 3; p++) printf("%d instrucciones/ms, en un cuarto de segundo: %u letras leidas, %u cuentas, %u preguntas en vano\n", p == 0 ? 8000 : p == 1 ? 54000 : 200000, v[p][0], v[p][1], v[p][2]);
    OK(v[0][0] > 150000 && v[1][0] > 1000000 && v[2][0] > 4000000);             /* leer no se frena */
    OK(v[0][1] > 2000 && v[1][1] > 14000 && v[2][1] > 50000);                                      /* ni quien calcula (antes, 60 en los tres) */
    OK(v[0][2] < 2000 && v[1][2] < 2000 && v[2][2] < 2000 && v[2][2] > 60);   /* sin hacer nada, unas pocas preguntas por milisegundo */
    free(img); free(buf); free(ram); if (fallos) return 1;
    printf("test_pc_siesta_1264: OK\n"); return 0;
}
