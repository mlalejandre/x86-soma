/* SOMA_1286_QUE_TECLADO: preguntar al teclado cual es como el KEYB de MS-DOS (bit 7 de 0040:0096 y F2h): la BIOS apunta que es de 102 teclas, no se cuela ninguna tecla y lo que se
 * teclea despues sigue llegando */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor MO; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4];
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_que_teclado_1286: FALLO linea %d, modelo %d: %s (96h=%02X 97h=%02X, cola %02X-%02X)\n", __LINE__, p, #x, ram[0x496], ram[0x497], ram[0x41A], ram[0x41C]); fallos++; } } while (0)
int main(void)
{
    uint8_t *img = malloc(PC_IMG_MAX), *buf = malloc(PC_BUF_MAX); static const int P[5] = { PCP_286, PCP_VGA, PCP_GOLD, PCP_TURBO, PCP_MMX };
    for (int i = 0; i < 5; i++) {
        int p = P[i]; uint8_t *ram = calloc(1, pcmo_ram(p)); static struct pc_req q; memset(&q, 0, sizeof q); q.ipms = 5000; q.perfil = (uint32_t)p;
        OK(pcmo_enciende(&MO, &K, img, buf, SON, ram, pcmo_ram(p), &q, archivo) == 0); struct pc_maq *M = &MO.m; struct pcc *C = &M->c; for (int k = 0; k < 40; k++) (void)pcm_corre(M, 16000);
        /* cli; mov ax,40h; mov es,ax; mov byte es:[96h],80h; mov al,F2h; out 60h,al; sti; mov cx,3F00h; test byte es:[96h],10h; loopz; and byte es:[96h],3Fh; mov ds:[500h],1; jmp $ */
        static const uint8_t k[] = { 0xFA, 0xB8, 0x40, 0, 0x8E, 0xC0, 0x31, 0xC0, 0x8E, 0xD8, 0x26, 0xC6, 0x06, 0x96, 0, 0x80, 0xB0, 0xF2, 0xE6, 0x60, 0xFB, 0xB9, 0, 0x3F, 0x26, 0xF6, 0x06, 0x96, 0, 0x10, 0xE1, 0xF8, 0x89, 0x0E, 2, 5, 0x26, 0x80, 0x26, 0x96, 0, 0x3F, 0xC6, 0x06, 0, 5, 1, 0xEB, 0xFE };
        memcpy(ram + 0x600, k, sizeof k); ram[0x500] = 0; C->parado = 0; M->alarma = 0; C->r[PC_SP].d = 0x7000; pcc_salta_a(C, 0, 0x600); for (int j = 0; j < 20; j++) (void)pcm_corre(M, 16000);
        OK(ram[0x500] == 1 && ram[0x496] == 0x10 && (ram[0x497] & 0x10) && ram[0x503] > 0x20); OK(ram[0x41A] == ram[0x41C]);      /* contesto con tiempo de sobra, y nada en la cola */
        pcm_tecla(M, 0x1E, 0, 1); pcm_tecla(M, 0x1E, 0, 0); pcm_tecla(M, 0x38, 1, 1); for (int j = 0; j < 4; j++) (void)pcm_corre(M, 16000);
        OK((uint8_t)(ram[0x41C] - ram[0x41A]) == 2 && ram[0x400 + ram[0x41A]] == 'a'); OK(ram[0x496] == 0x18);                    /* la a, y el AltGr apretado */
        /* y preguntandolo a la BIOS (INT 16h, 09h y 0Ah), y meter teclas (05h) hasta llenar la cola: caben quince */
        static const uint8_t j[] = { 0xB8, 0, 9, 0xCD, 0x16, 0xA3, 4, 5, 0x31, 0xDB, 0xB4, 0x0A, 0xCD, 0x16, 0x89, 0x1E, 6, 5, 0x31, 0xF6, 0xB4, 5, 0xB9, 0x61, 0x1E, 0xCD, 0x16, 0x46, 0x3C, 0, 0x74, 0xF4, 0x89, 0x36, 8, 5, 0xEB, 0xFE };
        memcpy(ram + 0x600, j, sizeof j); ram[0x41A] = ram[0x41C] = 0x1E; C->parado = 0; pcc_salta_a(C, 0, 0x600); (void)pcm_corre(M, 16000); int nuevo = p != PCP_286; OK((ram[0x504] == 0x34) == nuevo && (ram[0x506] == 0xAB && ram[0x507] == 0x41) == nuevo); OK(ram[0x508] == 16);
        free(ram);
    }
    free(img); free(buf); if (fallos) return 1;
    printf("test_pc_que_teclado_1286: OK\n"); return 0;
}
