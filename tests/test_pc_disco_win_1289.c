/* SOMA_1289_DISCO_WINDOWS: la INT 13h del disco duro, con un vigilante en los puertos del disco, como el controlador de Windows 95: tiene que verla dar la orden, y lo leido y lo escrito
 * tiene que ser lo mismo que sin vigilante. Aqui el vigilante es la prueba: atiende cada falta de IN, OUT, REP INSW y REP OUTSW con los puertos de verdad */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor MO; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4]; static uint8_t *ram, *disco; static uint32_t DT; static struct pc_maq *M; static struct pcc *C;
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int sect(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)x; if (u != 2 || l + n > DT) return -1; if (e) memcpy(disco + l * 512u, b, n * 512u); else memcpy(b, disco + l * 512u, n * 512u); return 0; }
static int fallos, p, ordenes, puertos;
#define OK(x) do { if (!(x)) { printf("test_pc_disco_win_1289: FALLO linea %d, modelo %d: %s\n", __LINE__, p, #x); fallos++; } } while (0)
static uint32_t l32(uint32_t a) { uint32_t v; memcpy(&v, ram + a, 4); return v; }
/* INT 13h desde el modo virtual 8086. AX que queda; el acarreo, en el bit 16 */
static uint32_t int13(uint32_t ax, uint32_t bx, uint32_t cx, uint32_t dx, uint32_t es0, int vigila)
{
    static const uint8_t in[] = { 0x9C, 0x9A, 0x30, 0xE1, 0, 0xF0, 0xF4 }; memcpy(ram + 0x700, in, sizeof in); memset(ram + 0x2068, vigila ? 0xFF : 0, 0x2002); ram[0x206A + 0x2000 - 2] = 0xFF;
    uint32_t ip = 0x700, cs = 0, sp = 0x7000, ss = 0, fl = 0x23202, ds = 0x1234, es = es0; C->r[PC_AX].d = ax; C->r[PC_BX].d = bx; C->r[PC_CX].d = cx; C->r[PC_DX].d = dx; C->r[PC_SI].d = 0x5151; C->r[PC_DI].d = 0xD1D1; C->r[PC_BP].d = 0xB0B0; pcc_flags_pon(C, 0x23202);
    for (int k = 0; k < 400000; k++) {
        C->cpl = 3; C->t = C->tlb[1]; C->fl = (C->fl & ~0x200u) | PF_VM | 0x3000; C->r[PC_SP].d = sp; C->parado = 0; (void)fl;
        struct { int s; uint32_t v; } S[6] = { { PC_CS, cs }, { PC_SS, ss }, { PC_DS, ds }, { PC_ES, es }, { PC_FS, 0 }, { PC_GS, 0 } };
        for (int j = 0; j < 6; j++) { struct pcc_seg *z = &C->s[S[j].s]; z->sel = (uint16_t)S[j].v; z->base = S[j].v << 4; z->lim = 0xFFFF; z->attr = 0xF3; z->nr = z->nw = 0x10000; }
        C->fp = C->fe = C->fw = 0; C->fbias = (uintptr_t)0 - ip; for (int j = 0; j < 400000 && !C->parado && C->cpl == 3; j++) (void)pcm_corre(M, 20); (void)pcc_corre(C, 1);
        uint32_t f = 0x8000 - 40; ip = l32(f + 4); cs = l32(f + 8) & 0xFFFF; fl = l32(f + 12); sp = l32(f + 16); ss = l32(f + 20) & 0xFFFF; es = l32(f + 24) & 0xFFFF; ds = l32(f + 28) & 0xFFFF; C->fl &= ~(uint32_t)PF_VM; pcc_flags_pon(C, (fl & ~(uint32_t)PF_VM) | (pcc_flags(C) & 0)); C->cpl = 0;
        const uint8_t *o = (cs << 4) + ip >= 0xF0000 ? M->rom + (((cs << 4) + ip) & 0xFFFF) : ram + (cs << 4) + ip; uint16_t dp = C->r[PC_DX].w; puertos++;
        if (o[0] == 0xEC) { C->r[PC_AX].b[0] = (uint8_t)C->ent(M, dp, 1); if (dp == 0x1F7) for (int j = 0; j < 2; j++) M->t += 60; ip++; }
        else if (o[0] == 0xEE) { C->sal(M, dp, C->r[PC_AX].b[0], 1); if (dp == 0x1F7) ordenes++; ip++; }
        else if (o[0] == 0xF3 && o[1] == 0x6D) { for (; C->r[PC_CX].w; C->r[PC_CX].w--, C->r[PC_DI].w += 2) { uint32_t v = C->ent(M, dp, 2); ram[(es << 4) + C->r[PC_DI].w] = (uint8_t)v; ram[(es << 4) + C->r[PC_DI].w + 1] = (uint8_t)(v >> 8); } ip += 2; }
        else if (o[0] == 0xF3 && o[1] == 0x6F) { for (; C->r[PC_CX].w; C->r[PC_CX].w--, C->r[PC_SI].w += 2) C->sal(M, dp, ram[(ds << 4) + C->r[PC_SI].w] | (uint32_t)ram[(ds << 4) + C->r[PC_SI].w + 1] << 8, 2); ip += 2; }
        else if (o[0] == 0xF4) { OK(ip == 0x706 && C->r[PC_BX].w == (uint16_t)bx && C->r[PC_CX].w == (uint16_t)cx && C->r[PC_DX].w == (uint16_t)dx && C->r[PC_SI].w == 0x5151 && C->r[PC_DI].w == 0xD1D1 && C->r[PC_BP].w == 0xB0B0 && ds == 0x1234 && es == es0 && sp == 0x7000); return C->r[PC_AX].w | (fl & 1) << 16; }
        else { printf("  se para en %04X:%04X %02X %02X\n", cs, ip, o[0], o[1]); break; }
        (void)pcm_corre(M, 100);
    }
    OK(!"acaba"); return 0;
}
int main(void)
{
    uint8_t *img = malloc(PC_IMG_MAX), *buf = malloc(PC_BUF_MAX); static const int P[4] = { PCP_VGA, PCP_GOLD, PCP_TURBO, PCP_MMX };
    for (int i = 0; i < 8; i++) {
        p = P[i & 3]; int cab = i < 4 ? 16 : 32; DT = 300u * (uint32_t)cab * 63u; disco = malloc(DT * 512u); for (uint32_t k = 0; k < DT * 128u; k++) ((uint32_t *)(void *)disco)[k] = k * 2654435761u; ram = calloc(1, pcmo_ram(p));
        static struct pc_req q; memset(&q, 0, sizeof q); q.ipms = 30000; q.perfil = (uint32_t)p; OK(pcmo_enciende(&MO, &K, img, buf, SON, ram, pcmo_ram(p), &q, archivo) == 0); M = &MO.m; C = &M->c; for (int k = 0; k < 20; k++) (void)pcm_corre(M, 16000);
        M->sectores = sect; pcm_disco(M, 2, DT, 0); M->d[2].cil = 300; M->d[2].cab = (uint16_t)cab; M->d[2].sec = 63; M->alarma = 0; M->esperando = 0; C->parado = 0; for (int s = 0; s < 2; s++) { M->ide.k[0].cab[s] = 16; M->ide.k[0].spt[s] = 63; } M->pic[0].imr = M->pic[1].imr = 0xFF;
        static const uint32_t G[8] = { 0, 0, 0xFFFF, 0xCF9B00, 0xFFFF, 0xCF9300, 0x20002068, 0x8B00 }; memcpy(ram + 0x9000, G, sizeof G); memset(ram + 0x2000, 0, 0x68); uint32_t v = 0x8000; memcpy(ram + 0x2004, &v, 4); v = 0x10; memcpy(ram + 0x2008, &v, 4); ram[0x2066] = 0x68;
        for (uint32_t n = 0; n < 32; n++) { uint32_t g[2] = { 0x00080000u | 0x7F0, 0x8E00 }; memcpy(ram + 0x9100 + n * 8, g, 8); } ram[0x7F0] = 0xF4;
        C->gdt.base = 0x9000; C->gdt.lim = 0x1F; C->idt.base = 0x9100; C->idt.lim = 0xFF; C->cr0 |= 1; C->tr.sel = 0x18; C->tr.base = 0x2000; C->tr.lim = 0x2069; C->tr.attr = 0x8B; pcc_tlb_vacia(C);
        /* leer: cilindro 260, cabeza 9 (o 29), sector 60, siete sectores (cruza de pista) a 3000:0123 */
        uint32_t h = cab == 16 ? 9 : 29, l = (260u * (uint32_t)cab + h) * 63u + 59u, cx = 4u << 8 | 0x40 | 60, dx = h << 8 | 0x80;
        for (int w = 0; w < 2; w++) {
            ordenes = 0; memset(ram + 0x30000, 0, 0x2000); OK(int13(0x0207, 0x123, cx, dx, 0x3000, w) == 7); OK(!memcmp(ram + 0x30123, disco + l * 512u, 7 * 512)); OK(!ram[0x30122] && !ram[0x30123 + 7 * 512]); OK(ordenes == w);
            for (uint32_t k = 0; k < 7 * 512; k++) ram[0x40000 + k] = (uint8_t)(k * 31 + k / 7 + (uint32_t)w);
            ordenes = 0; OK(int13(0x0307, 0, cx, dx, 0x4000, w) == 7); OK(!memcmp(ram + 0x40000, disco + l * 512u, 7 * 512) && ordenes == w);
            ordenes = 0; OK(int13(0x0401, 0, cx, dx, 0x4000, w) >> 8 == 0 && ordenes == w); OK(int13(0x1000, 0, cx, dx, 0x4000, w) >> 8 == 0);
            OK(int13(0x0201, 0, 0xFFFF, dx, 0x4000, w) >> 8 == 0x104);      /* un cilindro que no hay: el mismo error por los dos sitios */
        }
        if (fallos) { printf("  ordenes %d, puertos %d\n", ordenes, puertos); break; } free(ram); free(disco);
    }
    free(img); free(buf); if (fallos) return 1;
    printf("test_pc_disco_win_1289: OK (leer, escribir y comprobar, con los puertos vigilados y sin vigilar, en cuatro ordenadores y con discos de 16 y 32 cabezas)\n"); return 0;
}
