/* SOMA_1288_RATON_WINDOWS: la IRQ del raton en la BIOS, con un vigilante delante, como Windows 3.x: en modo virtual 8086 y con los puertos del teclado vigilados. Cada lectura tiene que
 * pasar por el; si no lo ve leer el dato, repite el aviso sin fin. Aqui el vigilante es la propia prueba: atiende las faltas de IN y OUT, y cuenta */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor MO; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4]; static uint8_t *ram;
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_raton_win_1288: FALLO linea %d, modelo %d: %s\n", __LINE__, p, #x); fallos++; } } while (0)
static uint32_t l32(uint32_t a) { uint32_t v; memcpy(&v, ram + a, 4); return v; }
int main(void)
{
    uint8_t *img = malloc(PC_IMG_MAX), *buf = malloc(PC_BUF_MAX); static const int P[4] = { PCP_VGA, PCP_GOLD, PCP_TURBO, PCP_MMX };
    for (int i = 0; i < 4; i++) {
        int p = P[i]; ram = calloc(1, pcmo_ram(p)); static struct pc_req q; memset(&q, 0, sizeof q); q.ipms = 30000; q.perfil = (uint32_t)p;
        OK(pcmo_enciende(&MO, &K, img, buf, SON, ram, pcmo_ram(p), &q, archivo) == 0); struct pc_maq *M = &MO.m; struct pcc *C = &M->c; for (int k = 0; k < 20; k++) (void)pcm_corre(M, 16000); M->alarma = 0; C->parado = 0;
        /* la rutina del programa, en 0:A00h: inc word cs:[B00h]; guarda los cuatro datos; retf */
        static const uint8_t r[] = { 0x2E, 0xFF, 0x06, 0, 0x0B, 0x55, 0x89, 0xE5, 0x8B, 0x46, 0x0C, 0x2E, 0xA3, 2, 0x0B, 0x8B, 0x46, 0x0A, 0x2E, 0xA3, 4, 0x0B, 0x8B, 0x46, 8, 0x2E, 0xA3, 6, 0x0B, 0x5D, 0xCB }; memcpy(ram + 0xA00, r, sizeof r); ram[0xB00] = 0;
        M->ps2.man = 0xA00; M->ps2.c2 = 1; M->ps2.tam = 3; M->ps2.on = 1; M->ps2.pn = 0;
        /* al anillo 0 con una TSS que veda todos los puertos, y el raton a V86 */
        static const uint32_t G[8] = { 0, 0, 0xFFFF, 0xCF9B00, 0xFFFF, 0xCF9300, 0x20002068, 0x8B00 }; memcpy(ram + 0x9000, G, sizeof G); memset(ram + 0x2000, 0, 0x68); uint32_t v = 0x8000; memcpy(ram + 0x2004, &v, 4); v = 0x10; memcpy(ram + 0x2008, &v, 4); ram[0x2066] = 0x68; ram[0x2067] = 0; memset(ram + 0x2068, 0xFF, 0x2002);
        for (uint32_t n = 0; n < 32; n++) { uint32_t g[2] = { 0x00080000u | 0x7F0, 0x8E00 }; memcpy(ram + 0x9100 + n * 8, g, 8); } ram[0x7F0] = 0xF4;
        C->gdt.base = 0x9000; C->gdt.lim = 0x1F; C->idt.base = 0x9100; C->idt.lim = 0xFF; C->cr0 |= 1; C->tr.sel = 0x18; C->tr.base = 0x2000; C->tr.lim = 0x2069; C->tr.attr = 0x8B; pcc_tlb_vacia(C);
        static const uint8_t D[3] = { 0x08, 0x05, 0xFE }; int in64 = 0, in60 = 0, eoi = 0, otras = 0;
        for (int b = 0; b < 3; b++) {
            /* el vigilante ya ha leido el dato del 8042 de verdad: alli no queda nada, y solo el lo sabe */
            M->k_lleno = M->k_aux = 0; static const uint8_t fin[] = { 0xF4 }; ram[0x700] = fin[0]; uint16_t pi[3] = { 0x700, 0, 0x202 }; memcpy(ram + 0x7000, pi, 6);
            uint32_t ip = 0xF980, cs = 0xF000, sp = 0x7000, ss = 0, fl = 0x23002, ds = 0, es = 0; int hecho = 0;
            for (int k = 0; k < 200 && !hecho; k++) {
                C->cpl = 3; C->t = C->tlb[1]; C->fl = (C->fl & ~0xFFFFu) | (fl & 0x3000) | PF_VM; C->fl &= ~0x3000u; C->fl |= 0x3000; C->r[PC_SP].d = sp; C->parado = 0;
                struct { int s; uint32_t v; } S[6] = { { PC_CS, cs }, { PC_SS, ss }, { PC_DS, ds }, { PC_ES, es }, { PC_FS, 0 }, { PC_GS, 0 } };
                for (int j = 0; j < 6; j++) { struct pcc_seg *z = &C->s[S[j].s]; z->sel = (uint16_t)S[j].v; z->base = S[j].v << 4; z->lim = 0xFFFF; z->attr = 0xF3; z->nr = z->nw = 0x10000; }
                C->fp = C->fe = C->fw = 0; C->fbias = (uintptr_t)0 - ip; for (int j = 0; j < 4000 && !C->parado; j++) (void)pcc_corre(C, 1);
                uint32_t f = 0x8000 - 40; ip = l32(f + 4); cs = l32(f + 8) & 0xFFFF; fl = l32(f + 12); sp = l32(f + 16); ss = l32(f + 20) & 0xFFFF; es = l32(f + 24) & 0xFFFF; ds = l32(f + 28) & 0xFFFF;      /* error, EIP, CS, FL, ESP, SS, ES, DS, FS, GS */
                const uint8_t *o = (cs << 4) + ip >= 0xF0000 ? M->rom + (((cs << 4) + ip) & 0xFFFF) : ram + (cs << 4) + ip;
                if (o[0] == 0xE4 && o[1] == 0x64) { in64++; C->r[PC_AX].b[0] = 0x35; ip += 2; } else if (o[0] == 0xE4 && o[1] == 0x60) { in60++; C->r[PC_AX].b[0] = D[b]; ip += 2; }
                else if (o[0] == 0xE6 && (o[1] == 0xA0 || o[1] == 0x20)) { eoi++; ip += 2; } else if (o[0] == 0xF4) hecho = 1; else { otras++; break; }
            }
            OK(hecho);
        }
        OK(in64 == 3 && in60 == 3 && eoi == 6 && !otras); OK(ram[0xB00] == 1 && ram[0xB02] == 0x08 && ram[0xB04] == 0x05 && ram[0xB06] == 0xFE);      /* un paquete, entero, a la rutina */
        if (fallos) printf("  in64 %d in60 %d eoi %d otras %d, llamadas %d: %02X %02X %02X\n", in64, in60, eoi, otras, ram[0xB00], ram[0xB02], ram[0xB04], ram[0xB06]);
        free(ram);
    }
    free(img); free(buf); if (fallos) return 1;
    printf("test_pc_raton_win_1288: OK (un paquete del raton, con los puertos vigilados, en cuatro ordenadores)\n"); return 0;
}
