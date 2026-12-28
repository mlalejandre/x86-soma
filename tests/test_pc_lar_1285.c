/* SOMA_1285_LAR: LAR con los bits altos del limite, como un Intel: Windows lee asi los permisos de un bloque y los vuelve a escribir. Y un ADC a caballo de dos paginas que falta en
 * la segunda: al repetirlo, el acarreo es el de antes */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor MO; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4]; static uint8_t *ram; static struct pcc *C;
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_lar_1285: FALLO linea %d: %s (eax %08X cr2 %08X)\n", __LINE__, #x, C->r[0].d, C->cr2); fallos++; } } while (0)
static void prot(const uint8_t *p, uint32_t n)       /* al anillo 0, con codigo y datos planos de 32 bits, y a correr p en 800h */
{
    static const uint8_t sal[] = { 0x66, 0xEA, 0, 0x9, 0, 0, 8, 0 }, k[] = { 0x66, 0xB8, 0x10, 0, 0x8E, 0xD0, 0x8E, 0xD8, 0x8E, 0xC0, 0xBC, 0, 0x60, 0, 0, 0xE9, 0xEC, 0xFE, 0xFF, 0xFF };
    memcpy(ram + 0x600, sal, sizeof sal); memcpy(ram + 0x900, k, sizeof k); memcpy(ram + 0x800, p, n); C->parado = 0; C->fl &= ~(uint32_t)PF_I; C->cr0 &= 0x7FFFFFFEu; pcc_tlb_vacia(C); C->cpl = 0; for (int s = 0; s < 6; s++) { C->s[s].attr = 0x93; C->s[s].lim = 0xFFFF; C->s[s].nr = C->s[s].nw = 0x10000; }
    pcc_salta_a(C, 0, 0x600); C->cr0 |= 1; (void)pcc_corre(C, 200);
}
int main(void)
{
    uint8_t *img = malloc(PC_IMG_MAX), *buf = malloc(PC_BUF_MAX); ram = calloc(1, pcmo_ram(PCP_TURBO)); static const int P[4] = { PCP_VGA, PCP_GOLD, PCP_TURBO, PCP_MMX };
    for (int q = 0; q < 4; q++) {
        static struct pc_req r; memset(&r, 0, sizeof r); r.ipms = 30000; r.perfil = (uint32_t)P[q]; memset(ram, 0, 1 << 20); if (pcmo_ram(P[q]) > pcmo_ram(PCP_TURBO)) { free(ram); ram = calloc(1, pcmo_ram(P[q])); }
        OK(pcmo_enciende(&MO, &K, img, buf, SON, ram, pcmo_ram(P[q]), &r, archivo) == 0); struct pc_maq *M = &MO.m; C = &M->c; for (int i = 0; i < 20; i++) (void)pcm_corre(M, 16000); M->alarma = 0;
        /* 18h: un bloque de 13480h bytes, como el que guarda Windows con un trozo de pantalla; 20h, uno de 4 GB */
        static const uint32_t G[10] = { 0, 0, 0xFFFF, 0xCF9B00, 0xFFFF, 0xCF9300, 0x0000347F, 0x0001F302, 0xFFFF, 0xCFF300 }; memcpy(ram + 0x3000, G, sizeof G); C->gdt.base = 0x3000; C->gdt.lim = 0x27; C->idt.base = 0x4000; C->idt.lim = 0x7FF;
        for (uint32_t i = 0; i < 32; i++) { uint32_t g[2] = { 0x00080000u | 0x7F0, 0x8E00 }; memcpy(ram + 0x4000 + i * 8, g, 8); } ram[0x7F0] = 0xF4;
        /* mov eax,-1; lar eax,[sel 18h]; mov [5000h],eax; shr eax,8; mov [301Dh],ax (los permisos, otra vez a su sitio); mov ax,18h; mov es,ax; mov word es:[347Fh],1234h; lar ecx,20h; hlt */
        static const uint8_t p[] = { 0xBB, 0x18, 0, 0, 0, 0x0F, 0x02, 0xC3, 0xA3, 0, 0x50, 0, 0, 0xC1, 0xE8, 8, 0x66, 0xA3, 0x1D, 0x30, 0, 0, 0x66, 0xB8, 0x18, 0, 0x8E, 0xC0, 0x26, 0x66, 0xC7, 0x05, 0x7F, 0x34, 0, 0, 0x34, 0x12, 0xB3, 0x20, 0x0F, 0x02, 0xCB, 0xF4 };
        prot(p, sizeof p); uint32_t v; memcpy(&v, ram + 0x5000, 4); OK((v & 0xFFFFFEFFu) == 0x0001F200); OK(C->parado && pcc_eip(C) == 0x800 + sizeof p); OK(ram[0x2347F] == 0x34 && ram[0x23480] == 0x12); OK((C->r[PC_CX].d & 0xFFFFFEFFu) == 0x00CFF200);
        /* stc; adc dword [7FFEh],0 con la pagina 8000h sin permiso: falta, se pone y se repite */
        static const uint8_t t[] = { 0xF9, 0x81, 0x15, 0xFE, 0x7F, 0, 0, 0, 0, 0, 0, 0x0F, 0x92, 0xC0, 0xF4 }, f[] = { 0x50, 0xB8, 0x07, 0x80, 0, 0, 0xA3, 0x20, 0xB0, 0, 0, 0x0F, 0x20, 0xD8, 0x0F, 0x22, 0xD8, 0x58, 0x83, 0xC4, 4, 0xCF };
        uint32_t *pd = (uint32_t *)(ram + 0xA000), *pt = (uint32_t *)(ram + 0xB000); memset(pd, 0, 4096); for (uint32_t i = 0; i < 1024; i++) pt[i] = i << 12 | 7; pd[0] = 0xB007; memcpy(ram + 0x780, f, sizeof f); uint32_t g[2] = { 0x00080000u | 0x780, 0x8E00 }; memcpy(ram + 0x4000 + 14 * 8, g, 8);
        uint32_t z = 0xFFFFFFFEu; memcpy(ram + 0x7FFE, &z, 4); static const uint8_t h[] = { 0xF4 }; prot(h, 1); C->cr3 = 0xA000; pt[8] = 0; C->cr0 |= 0x80000000u; pcc_tlb_vacia(C); memcpy(ram + 0x800, t, sizeof t); C->parado = 0; C->fp = C->fe = C->fw = 0; C->fbias = (uintptr_t)0 - 0x800; (void)pcc_corre(C, 40);
        memcpy(&v, ram + 0x7FFE, 4); OK(v == 0xFFFFFFFFu && (C->r[0].d & 0xFF) == 0 && C->cr2 == 0x8000 && C->parado);
    }
    free(img); free(buf); free(ram); if (fallos) return 1;
    printf("test_pc_lar_1285: OK\n"); return 0;
}
