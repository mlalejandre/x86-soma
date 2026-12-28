/* SOMA_1263_EMM386: D: y S: tambien con DOS en modo virtual (EMM386, JEMM386) o con el interprete por encima de los 640 KB; en modo protegido, no, y dentro de Windows tampoco */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor M; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4];
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_emm_1263: FALLO linea %d: %s\n", __LINE__, #x); fallos++; } } while (0)
static void pon(uint8_t *ram, uint32_t v, uint32_t s, uint32_t o) { ram[v * 4] = (uint8_t)o; ram[v * 4 + 1] = (uint8_t)(o >> 8); ram[v * 4 + 2] = (uint8_t)s; ram[v * 4 + 3] = (uint8_t)(s >> 8); }
int main(void)
{
    uint8_t *img = malloc(PC_IMG_MAX), *buf = malloc(PC_BUF_MAX), *ram = calloc(1, pcmo_ram(2));
    for (int k = 0; k < 6; k++) {                                           /* modo real; virtual; protegido; interprete arriba; dentro de Windows; fuera de el */
        static struct pc_req q; memset(&q, 0, sizeof q); q.compartida = 1; q.ipms = 8000; q.perfil = 2; memset(ram, 0, 1024 * 1024);
        OK(pcmo_enciende(&M, &K, img, buf, SON, ram, pcmo_ram(2), &q, archivo) == 0);
        struct pc_maq *m = &M.m; struct pcc *c = &m->c; for (int i = 0; i < 20; i++) (void)pcm_corre(m, 16000);
        uint32_t alto = k == 3 ? 0xC4A0 : 0x0800; OK(!M.red.gancho);
        pon(ram, 0x20, 0x70, 0x10); pon(ram, 0x21, 0x60, 0x40); pon(ram, 0x23, alto, 0x100); pon(ram, 0x24, alto, 0x120); pon(ram, 0x2F, 0x60, 0x80); pon(ram, 0x28, 0x60, 0x90);
        static const uint8_t p21[] = { 0x2E, 0xFE, 0x06, 0x00, 0x01, 0xB0, 0x03, 0xCF }, p2f[] = { 0x80, 0xFC, 0x16, 0x75, 0x02, 0xB0, 0x03, 0xCF }, prog[] = { 0xCD, 0x28, 0xF4, 0xEB, 0xFD };
        memcpy(ram + 0x640, p21, sizeof p21); memcpy(ram + 0x680, p2f, sizeof p2f); if (k != 4) ram[0x686] = 0; ram[0x690] = 0xCF; memcpy(ram + 0x780, prog, sizeof prog);      /* INT 21h: cuenta y dice «DOS 3»; INT 2Fh, 1600h: 3, Windows en marcha */
        uint32_t cr = c->cr0, fl = c->fl; if (k == 1) { c->cr0 |= 1; c->fl |= PF_VM; } if (k == 2) c->cr0 |= 1;
        pcn_vigila(&M.red, m); c->cr0 = cr; c->fl = fl;
        OK(M.red.gancho == (k != 2)); if (k < 4) continue;
        c->s[PC_SS].sel = 0x60; c->s[PC_SS].base = 0x600; c->r[PC_SP].w = 0x1000; c->fl &= ~(uint32_t)PF_I; c->parado = 0; pcc_salta_a(c, 0x60, 0x180); (void)pcm_corre(m, 20000);
        OK(c->parado && ram[0x700] == (k == 4 ? 0 : 1));                    /* en Windows no se llama a DOS para nada */
    }
    free(img); free(buf); free(ram); if (fallos) return 1;
    printf("test_pc_emm_1263: OK\n"); return 0;
}
