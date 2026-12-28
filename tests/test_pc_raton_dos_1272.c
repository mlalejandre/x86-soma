/* SOMA_1272_RATON_DOS: si un programa acaba y deja puesto otro controlador de raton (INT 33h), vuelve el de la BIOS; el que solo lo cambia mientras corre, no se toca */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor M; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4], *img, *buf, *ram;
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int fallos; static uint32_t BIOS;
#define OK(x) do { if (!(x)) { printf("test_pc_raton_dos_1272: FALLO linea %d (perfil %d): %s\n", __LINE__, per, #x); fallos++; } } while (0)
static uint32_t v33(void) { return ram[0xCC] | (uint32_t)ram[0xCD] << 8 | (uint32_t)ram[0xCE] << 16 | (uint32_t)ram[0xCF] << 24; }
static void pon(uint32_t v) { for (int i = 0; i < 4; i++) ram[0xCC + i] = (uint8_t)(v >> (8 * i)); }
/* mov ax,ax ; int n ; cli ; hlt, en 0060:0000, con la INT 20h, 21h y 27h en un IRET */
static void llama(int n, int ax)
{
    struct pcc *c = &M.m.c; const uint8_t p[] = { 0xB8, (uint8_t)ax, (uint8_t)(ax >> 8), 0xCD, (uint8_t)n, 0xFA, 0xF4 }; memcpy(ram + 0x600, p, sizeof p); ram[0x800] = 0xCF; ram[0xA00] = 0;
    for (int i = 0x20; i < 0x28; i++) { ram[i * 4] = 0; ram[i * 4 + 1] = 2; ram[i * 4 + 2] = 0x60; ram[i * 4 + 3] = 0; }
    c->s[PC_SS].sel = 0x60; c->s[PC_SS].base = 0x600; c->r[PC_SP].w = 0x1000; c->fl &= ~(uint32_t)PF_I; c->parado = 0; M.m.alarma = 0; pcc_salta_a(c, 0x60, 0); (void)pcm_corre(&M.m, 100);
}
static void enciende(int per)
{
    static struct pc_req q; memset(&q, 0, sizeof q); q.ipms = 54000; q.perfil = (uint32_t)per; memset(ram, 0, 1024 * 1024); OK(pcmo_enciende(&M, &K, img, buf, SON, ram, pcmo_ram((uint32_t)per), &q, archivo) == 0);
    for (int i = 0; i < 20; i++) (void)pcm_corre(&M.m, 16000);
    BIOS = v33(); OK(BIOS >> 16 == 0xF000);
}
int main(void)
{
    img = malloc(PC_IMG_MAX); buf = malloc(PC_BUF_MAX); ram = calloc(1, pcmo_ram(5)); const uint32_t MIO = 0x08001234, OTRO = 0x09005678;
    for (int per = 0; per < 6; per++) {
        enciende(per);
        static const uint16_t FIN[5][2] = { { 0x21, 0x4C00 }, { 0x21, 0x3100 }, { 0x27, 0 }, { 0x20, 0 }, { 0x21, 0 } };
        for (int i = 0; i < 5; i++) { llama(0x21, 0x4B00); pon(MIO); llama(0x21, 0x3000); OK(v33() == MIO); llama(FIN[i][0], FIN[i][1]); OK(v33() == BIOS); }      /* MOUSE.COM y CTMOUSE: se quedan */
        /* un programa que lo cambia mientras corre, y arranca otro */
        llama(0x21, 0x4B00); pon(MIO); llama(0x21, 0x4B00); OK(v33() == MIO); llama(0x21, 0x4C00); OK(v33() == MIO); llama(0x21, 0x4B00); pon(OTRO); llama(0x21, 0x4C00); OK(v33() == BIOS); pon(BIOS); llama(0x21, 0x4C00); OK(v33() == BIOS);
        llama(0x21, 0x4B01); OK(v33() == BIOS);
        enciende(per); pon(MIO); llama(0x21, 0x2533); OK(v33() == MIO); llama(0x21, 0x4B00); OK(v33() == BIOS);      /* MOUSE.SYS, del CONFIG.SYS: antes del primer programa */
        pon(0xF0001111); llama(0x21, 0x4C00); OK(v33() == 0xF0001111); pon(0); llama(0x21, 0x4C00); OK(v33() == 0);      /* lo que esta en una ROM, o quitado, se deja */
    }
    free(img); free(buf); free(ram); if (fallos) return 1;
    puts("test_pc_raton_dos_1272: OK (MOUSE.COM, CTMOUSE y MOUSE.SYS dejan sitio al raton de la BIOS)"); return 0;
}
