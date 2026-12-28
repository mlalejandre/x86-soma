/* SOMA_1284_VUELTA: la vuelta de un programa que no sale de un bucle: la encuentra, la copia con lo que cambia y no se pierde en el bucle de dentro */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor MO; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4];
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_vuelta_1284: FALLO linea %d: %s\n", __LINE__, #x); fallos++; } } while (0)
int main(void)
{
    uint8_t *img = malloc(PC_IMG_MAX), *buf = malloc(PC_BUF_MAX), *ram = calloc(1, pcmo_ram(PCP_GOLD)); static struct pc_req q; q.ipms = 30000; q.perfil = PCP_GOLD;
    OK(pcmo_enciende(&MO, &K, img, buf, SON, ram, pcmo_ram(PCP_GOLD), &q, archivo) == 0); struct pc_maq *M = &MO.m; struct pcc *C = &M->c;
    for (int i = 0; i < 20; i++) (void)pcm_corre(M, 16000);
    static const uint8_t p[] = { /* 0600 */ 0xB8, 0x34, 0x12, 0xE8, 0x03, 0x00, 0x40, 0xEB, 0xF7, /* 0609 */ 0xB9, 0x0A, 0x00, 0x43, 0xE2, 0xFD, 0xC3 }; memcpy(ram + 0x600, p, sizeof p);
    C->parado = 0; M->alarma = 0; C->fl &= ~(uint32_t)PF_I; C->r[PC_SP].d = 0x7000; C->r[PC_BX].d = 0; pcc_salta_a(C, 0, 0x600); (void)pcc_corre(C, 5000);
    K.a[0] = 3; pcmo_orden(&MO, PC_C_TEXTO); char *o = (char *)buf; o[K.r[0]] = 0;
    OK(K.r[0] > 100 && K.r[0] < 3000 && strstr(o, "27 sitios") == 0 && strstr(o, " 8 sitios, empieza en 0000:0000060")); OK(strstr(o, "E80300")); OK(strstr(o, "0609 B90A00 cx=000A")); OK(strstr(o, "(14 pasos ya vistos)")); OK(strstr(o, "Pasos de la vuelta: 26\n"));
    if (fallos) puts(o);
    C->parado = 1; pcmo_orden(&MO, PC_C_TEXTO); o[K.r[0]] = 0; OK(strstr(o, "no da vueltas"));
    /* un hilo del anillo 3 que llama al nucleo: se apunta con su pila, y dos iguales, una vez */
    { static struct pcc D; D = *C; C->cr0 |= 1; C->cpl = 0; pcc_tlb_vacia(C); static const uint32_t G[16] = { 0, 0, 0xFFFF, 0xCF9B00, 0xFFFF, 0xCF9300, 0xFFFF, 0xCFFB00, 0xFFFF, 0xCFF300, 0x20000067, 0x8900, 0, 0, 0, 0 };
      memcpy(ram + 0x3000, G, sizeof G); uint32_t esp0 = 0x6000, ss0 = 0x10; memset(ram + 0x2000, 0, 0x68); memcpy(ram + 0x2004, &esp0, 4); memcpy(ram + 0x2008, &ss0, 4); uint32_t idt[2] = { 0x00080000u | 0x700, 0xEE00 }; memcpy(ram + 0x4000 + 0x30 * 8, idt, 8); ram[0x700] = 0xCF;
      static const uint8_t u[] = { 0xB8, 0x44, 0x33, 0x22, 0x11, 0x50, 0x58, 0xCD, 0x30, 0xEB, 0xF5 }; memcpy(ram + 0x800, u, sizeof u); uint32_t pi[2] = { 0xBFF71234u, 0x55 }; memcpy(ram + 0x5010, pi, 8);
      C->gdt.base = 0x3000; C->gdt.lim = 0x3F; C->idt.base = 0x4000; C->idt.lim = 0x7FF; C->tr.sel = 0x28; C->tr.base = 0x2000; C->tr.lim = 0x67; C->tr.attr = 0x8B; static const uint8_t code[] = { 0x66, 0xEA, 0, 0x9, 0, 0, 8, 0 }; memcpy(ram + 0x600, code, sizeof code);
      static const uint8_t k[] = { 0x66, 0xB8, 0x10, 0, 0x8E, 0xD0, 0xBC, 0, 0x60, 0, 0, 0x6A, 0x23, 0x68, 0x10, 0x50, 0, 0, 0x6A, 2, 0x6A, 0x1B, 0x68, 0, 8, 0, 0, 0xCF }; memcpy(ram + 0x900, k, sizeof k);
      C->parado = 0; pcc_salta_a(C, 0, 0x600); (void)pcc_corre(C, 40); K.a[0] = 4; pcmo_orden(&MO, PC_C_TEXTO); o[K.r[0]] = 0;
      char *h = strstr(o, "] 00006000 INT 30 ax=11223344 001B:0807 pila BFF71234 0055"); OK(!C->muerto && h && strstr(h + 1, "] 00006000 INT 30") && !strstr(strstr(h + 1, "] 00006000 INT 30") + 20, "INT 30")); if (fallos) puts(o); *C = D; }
    free(img); free(buf); free(ram); if (fallos) return 1;
    printf("test_pc_vuelta_1284: OK\n"); return 0;
}
