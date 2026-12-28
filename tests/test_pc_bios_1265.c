/* SOMA_1265_BIOS: quien dice que esta parado (INT 2Fh, 1680h) descansa, aunque use INT propias (GEM); y el joystick, que no hay */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor M; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4];
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_bios_1265: FALLO linea %d: %s\n", __LINE__, #x); fallos++; } } while (0)
int main(void)
{
    uint8_t *img = malloc(PC_IMG_MAX), *buf = malloc(PC_BUF_MAX), *ram = calloc(1, pcmo_ram(2)); uint32_t v[2];
    static const uint8_t gem[24] = { 0xCD, 0xEF, 0xB8, 0x80, 0x16, 0xCD, 0x2F, 0xB4, 0x01, 0xCD, 0x16, 0x2E, 0xFF, 0x06, 0x00, 0x03, 0x75, 0xEE, 0x2E, 0xFF, 0x06, 0x02, 0x03, 0xEB };   /* INT EFh, «no tengo nada que hacer» y pregunta por una tecla */
    static const uint8_t palanca[] = { 0xB4, 0x84, 0xBA, 1, 0, 0xCD, 0x15, 0x2E, 0xA3, 0x00, 0x03, 0x2E, 0x89, 0x1E, 0x02, 0x03, 0xB8, 0x00, 0x84, 0xBA, 0, 0, 0xCD, 0x15, 0x2E, 0xA3, 0x04, 0x03, 0x9C, 0x2E, 0x8F, 0x06, 0x06, 0x03, 0xFA, 0xF4 };
    for (int k = 0; k < 3; k++) {                                           /* 0: lo dice; 1: hace lo mismo sin decirlo; 2: el joystick */
        static struct pc_req q; memset(&q, 0, sizeof q); q.ipms = 54000; q.perfil = 2; memset(ram, 0, 1024 * 1024);
        OK(pcmo_enciende(&M, &K, img, buf, SON, ram, pcmo_ram(2), &q, archivo) == 0);
        struct pc_maq *m = &M.m; struct pcc *c = &m->c; for (int i = 0; i < 20; i++) (void)pcm_corre(m, 16000);
        static const uint8_t V[] = { 0xEF, 0x2F }; for (int i = 0; i < 2; i++) { ram[V[i] * 4] = 0; ram[V[i] * 4 + 1] = 2; ram[V[i] * 4 + 2] = 0x60; ram[V[i] * 4 + 3] = 0; }
        ram[0x800] = 0xCF; memcpy(ram + 0x600, gem, sizeof gem); ram[0x618] = 0xE7; if (k == 1) ram[0x603] = 0; if (k == 2) { memcpy(ram + 0x600, palanca, sizeof palanca); memset(ram + 0x900, 0xAA, 8); }
        c->s[PC_SS].sel = 0x60; c->s[PC_SS].base = 0x600; c->r[PC_SP].w = 0x1000; c->fl |= PF_I; c->parado = 0; m->alarma = 0; pcc_salta_a(c, 0x60, 0);
        for (int i = 0; i < 16; i++) (void)pcm_corre(m, 16000);
        if (k < 2) v[k] = ram[0x900] | (uint32_t)ram[0x901] << 8 | (uint32_t)ram[0x902] << 16 | (uint32_t)ram[0x903] << 24;
        else OK(!ram[0x900] && !ram[0x901] && !ram[0x902] && !ram[0x903] && ram[0x904] == 0xF0 && !(ram[0x906] & 1));
    }
    printf("en un cuarto de segundo, %u preguntas diciendo que esta parado y %u sin decirlo\n", v[0], v[1]); OK(v[0] > 60 && v[0] < 2000 && v[1] > 100000);
    free(img); free(buf); free(ram); if (fallos) return 1;
    printf("test_pc_bios_1265: OK\n"); return 0;
}
