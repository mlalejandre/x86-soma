/* SOMA_1273_REINICIO: saltar a FFFF:0000 reinicia el PC entero (vectores, interrupciones, reloj y pantalla), tambien en caliente (0040:0072 = 1234h, sin contar la memoria) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor M; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4], *img, *buf, *ram;
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_reinicio_1273: FALLO linea %d (perfil %d, vez %d): %s\n", __LINE__, per, vez, #x); fallos++; } } while (0)
static uint32_t g32(uint32_t a) { return ram[a] | (uint32_t)ram[a + 1] << 8 | (uint32_t)ram[a + 2] << 16 | (uint32_t)ram[a + 3] << 24; }
int main(void)
{
    img = malloc(PC_IMG_MAX); buf = malloc(PC_BUF_MAX); ram = calloc(1, pcmo_ram(5));
    for (int per = 0; per < 6; per++) for (int vez = 0; vez < 4; vez++) {      /* vez & 1: en caliente; & 2: con el codigo de «volver del modo protegido» que alguien dejo puesto */
        static struct pc_req q; memset(&q, 0, sizeof q); q.ipms = 54000; q.perfil = (uint32_t)per; memset(ram, 0, 1024 * 1024); OK(pcmo_enciende(&M, &K, img, buf, SON, ram, pcmo_ram((uint32_t)per), &q, archivo) == 0);
        struct pc_maq *m = &M.m; struct pcc *c = &m->c; for (int i = 0; i < 60; i++) (void)pcm_corre(m, 16000);
        uint32_t v8 = g32(0x20), v33 = g32(0xCC); OK(v8 >> 16 == 0xF000);
        /* como DOS: sus vectores, todo tapado, una interrupcion a medias y otro modo de video; y jmp FFFF:0000 */
        static const uint8_t p[] = { 0xB8, 0x13, 0x00, 0xCD, 0x10, 0xFA, 0xB0, 0xFF, 0xE6, 0x21, 0xEA, 0x00, 0x00, 0xFF, 0xFF }; memcpy(ram + 0x600, p, sizeof p);
        for (int i = 0; i < 4; i++) { ram[0x20 + i] = 0x70; ram[0xCC + i] = 0x71; }
        ram[0x472] = vez & 1 ? 0x34 : 0; ram[0x473] = vez & 1 ? 0x12 : 0; if (vez & 2) m->cmos[0x0F] = 5; ram[0x467] = 0; ram[0x468] = 7; ram[0x469] = ram[0x46A] = 0; ram[0x700] = 0xEB; ram[0x701] = 0xFE; m->pic[0].isr = 1;
        c->s[PC_SS].sel = 0x60; c->s[PC_SS].base = 0x600; c->r[PC_SP].w = 0x1000; c->fl &= ~(uint32_t)PF_I; c->parado = 0; m->alarma = 0; pcc_salta_a(c, 0x60, 0);
        for (int i = 0; i < 6; i++) (void)pcm_corre(m, 16000);
        int contando = m->post > 0 && m->post < 11; OK(contando == !(vez & 1));
        for (int i = 0; i < 60; i++) (void)pcm_corre(m, 16000);
        OK(g32(0x20) == v8 && g32(0xCC) == v33 && !m->pic[0].isr && !(m->pic[0].imr & 1) && m->modo == 3 && m->post == 0x44);
        uint32_t t = g32(0x46C); for (int i = 0; i < 12; i++) (void)pcm_corre(m, 16000); OK(g32(0x46C) - t >= 2);      /* y el reloj anda */
    }
    free(img); free(buf); free(ram); if (fallos) return 1;
    puts("test_pc_reinicio_1273: OK (saltar a FFFF:0000 reinicia los seis PC, en frio y en caliente)"); return 0;
}
