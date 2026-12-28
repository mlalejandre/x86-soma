/* SOMA_1275_OTRO_ARRANQUE: reiniciar con la INT 19h con el teclado y el reloj a medias: el sistema nuevo tiene que tener los dos. Lo que esta por encima de la memoria
 * de DOS (0040:0013) se respeta */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor M; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4], A[720 * 512], *img, *buf, *ram;
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_otro_arranque_1275: FALLO linea %d (perfil %d, vez %d): %s\n", __LINE__, per, vez, #x); fallos++; } } while (0)
static uint32_t w(uint32_t a) { return ram[a] | (uint32_t)ram[a + 1] << 8; }
static void corre(double s)
{
    for (double t = 0; t < s; t += .016) { K.a[0] = 16000; for (;;) { pcmo_orden(&M, PC_C_CORRE); if (!K.r[0]) break;
        int bien = !K.d_escribe && (K.d_lba + K.d_n) * 512 <= sizeof A; if (bien) memcpy(buf, A + K.d_lba * 512, K.d_n * 512); K.d_res = bien ? 0 : -1; K.d_listo = 1; K.a[0] = (uint32_t)K.r[1]; } }
}
int main(void)
{
    /* sti ; inc word [600h] ; otra: xor ax,ax ; int 16h ; cmp ah,3Bh ; je f1 ; mov [602h],ax ; jmp otra ; f1: int 19h */
    static const uint8_t S[] = { 0xFB, 0xFF, 0x06, 0x00, 0x06, 0x31, 0xC0, 0xCD, 0x16, 0x80, 0xFC, 0x3B, 0x74, 0x05, 0xA3, 0x02, 0x06, 0xEB, 0xF2, 0xCD, 0x19 };
    img = malloc(PC_IMG_MAX); buf = malloc(PC_BUF_MAX); ram = malloc(pcmo_ram(5)); memcpy(A, S, sizeof S); A[510] = 0x55; A[511] = 0xAA;
    for (int per = 0; per < 6; per++) {
        int vez = 0; static struct pc_req q; memset(&q, 0, sizeof q); q.ipms = 30000; q.perfil = (uint32_t)per; memset((void *)&K, 0, sizeof K); memset(ram, 0, 1024 * 1024); q.d[0].total = sizeof A / 512;
        OK(pcmo_enciende(&M, &K, img, buf, SON, ram, pcmo_ram((uint32_t)per), &q, archivo) == 0); struct pc_maq *m = &M.m; corre(3); OK(w(0x600) == 1);
        for (vez = 1; vez < 4; vez++) {
            /* lo que deja un DOS: sus rutinas en su memoria, que ahora no valen; una tecla sin recoger y dos avisos sin acabar */
            for (int v = 8; v < 0x78; v++) if (v != 0x13 && v != 0x19 && v != 0x1E && (v < 0x10 || v == 0x16 || v == 0x1C || v == 0x2F || v == 0x33 || v >= 0x70)) { ram[v * 4] = 0x10; ram[v * 4 + 1] = 0; ram[v * 4 + 2] = 0x80; ram[v * 4 + 3] = 0; }
            memset(ram + 0x800, 0xEB, 0x40); ram[0x811] = 0xFE;                       /* aqui: jmp aqui: no vuelve */
            ram[0x413] = 0x78; ram[0x414] = 2; ram[0x13 * 4] = 0; ram[0x13 * 4 + 1] = 0; ram[0x13 * 4 + 2] = 0; ram[0x13 * 4 + 3] = 0x9E;      /* INT 13h en 9E00:0000, por encima de los 632 KB */
            memcpy(ram + 0x9E000, "\xEA\x30\xE1\x00\xF0", 5); m->pic[0].isr = 3; m->pic[1].isr = 0x10; m->pic[0].imr = 0xFF;
            uint8_t s[] = { 0xCD, 0x19 }; memcpy(ram + 0x700, s, 2); m->c.fl &= ~(uint32_t)PF_I; m->c.parado = 0; m->alarma = 0; pcc_salta_a(&m->c, 0x70, 0); pcm_tecla(m, 0x1C, 0, 0);
            corre(1); OK(w(0x600) == (uint32_t)vez + 1); OK(w(0x13 * 4 + 2) == 0x9E00 && w(9 * 4 + 2) == 0xF000 && w(0x16 * 4 + 2) == 0xF000 && w(0x33 * 4 + 2) == 0xF000);
            uint32_t t = w(0x46C); ram[0x602] = ram[0x603] = 0; pcm_tecla(m, 0x1E, 0, 1); corre(.1); pcm_tecla(m, 0x1E, 0, 0); corre(.4); OK(w(0x602) == 0x1E61); OK(w(0x46C) - t >= 5);
        }
    }
    free(img); free(buf); free(ram); if (fallos) return 1;
    puts("test_pc_otro_arranque_1275: OK (tras la INT 19h, teclado y reloj funcionan en los seis PC)"); return 0;
}
