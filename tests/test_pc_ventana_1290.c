/* SOMA_1290_VENTANA_DOS: la INT 10h de un programa que corre en una ventana de Windows. Tres ordenadores: el de Windows (W), con su pantalla puesta, donde corre el programa en modo virtual con los
 * puertos vedados y las paginas de la pantalla sin poner; una grafica aparte (V), que es la de la ventana: el vigilante le pasa cada IN y cada OUT; y uno suelto (R) que hace lo mismo sin vigilante.
 * Despues de cada orden, V tiene que estar como R, y la pantalla de Windows, intacta: tambien en mitad de una falta de pagina */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor MO[3]; static struct pc_ctl K[3]; static uint8_t SON[3][PC_SON_MAX * 4], *RAM[3]; static uint8_t *ram; static struct pc_maq *M, *V; static struct pcc *C; static uint32_t AX_, BX_, CX_, DX_;
static uint8_t *(*PAG)(void *, uint32_t, int); static uint8_t (*LEE)(void *, uint32_t); static void (*ESC)(void *, uint32_t, uint8_t);
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int fallos, p, faltas, ordenes; static uint32_t que;
#define OK(x) do { if (!(x)) { printf("test_pc_ventana_1290: FALLO linea %d, modelo %d, orden %05X: %s\n", __LINE__, p, que, #x); if (++fallos > 20) exit(1); } } while (0)
static uint32_t l32(uint32_t a) { uint32_t v; memcpy(&v, ram + a, 4); return v; }
static void e32(uint32_t a, uint32_t v) { memcpy(ram + a, &v, 4); }
static uint8_t *w_pag(void *x, uint32_t f, int e) { return f >= 0xA0000 && f < 0xC0000 ? PAG(V, f, e) : PAG(x, f, e); }
static uint8_t w_lee(void *x, uint32_t f) { return f >= 0xA0000 && f < 0xC0000 ? LEE(V, f) : LEE(x, f); }
static void w_esc(void *x, uint32_t f, uint8_t v) { if (f >= 0xA0000 && f < 0xC0000) ESC(V, f, v); else ESC(x, f, v); }
/* la pantalla de Windows, para ver que nadie la toca */
static struct { struct pc_svga sv; struct pc_cirrus cir; uint8_t r[1000], vram[32768], *vga; } F;
static void foto(void) { F.sv = M->sv; F.cir = M->cir; memcpy(F.r, &M->crtc_i, VIG_REGS(M)); memcpy(F.vram, M->vram, 32768); if (!F.vga) F.vga = malloc(8 << 20); memcpy(F.vga, M->vga, M->vga_n); }
static int intacta(void) { return !memcmp(&F.sv, &M->sv, sizeof F.sv) && !memcmp(&F.cir, &M->cir, sizeof F.cir) && !memcmp(F.r, &M->crtc_i, VIG_REGS(M)); }
static int memoria_intacta(void) { return !memcmp(F.vram, M->vram, 32768) && !memcmp(F.vga, M->vga, M->vga_n); }
static void quien(int n) { M = &MO[n].m; C = &M->c; ram = RAM[n]; }
static void int10(int vigila, uint32_t ax, uint32_t bx, uint32_t cx, uint32_t dx)
{
    static const uint8_t in[] = { 0x9C, 0x9A, 0x00, 0xE1, 0, 0xF0, 0xF4 }; memcpy(ram + 0x700, in, sizeof in); memset(ram + 0x2068, vigila ? 0xFF : 0, 0x2002); ram[0x206A + 0x2000 - 2] = 0xFF; que = ax;
    uint32_t ip = 0x700, cs = 0, sp = 0x7000, ss = 0, fl, ds = 0x1234, es = 0x3000; C->r[PC_AX].d = ax; C->r[PC_BX].d = bx; C->r[PC_CX].d = cx; C->r[PC_DX].d = dx; C->r[PC_SI].d = 0x5151; C->r[PC_DI].d = 0xD1D1; C->r[PC_BP].d = 0x20; pcc_flags_pon(C, 0x23202);
    for (uint32_t i = 0xA0; i < 0xC0; i++) e32(0x101000 + i * 4, i << 12 | (vigila ? 6 : 7));
    pcc_tlb_vacia(C); C->cr2 = 0;
    for (int k = 0; k < 400000; k++) {
        C->cpl = 3; C->t = C->tlb[1]; C->fl = (C->fl & ~0x200u) | PF_VM | 0x3000; C->r[PC_SP].d = sp; C->parado = 0;
        struct { int s; uint32_t v; } S[6] = { { PC_CS, cs }, { PC_SS, ss }, { PC_DS, ds }, { PC_ES, es }, { PC_FS, 0 }, { PC_GS, 0 } };
        for (int j = 0; j < 6; j++) { struct pcc_seg *z = &C->s[S[j].s]; z->sel = (uint16_t)S[j].v; z->base = S[j].v << 4; z->lim = 0xFFFF; z->attr = 0xF3; z->nr = z->nw = 0x10000; }
        C->fp = C->fe = C->fw = 0; C->fbias = (uintptr_t)0 - ip; for (int j = 0; j < 400000 && !C->parado && C->cpl == 3; j++) (void)pcm_corre(M, 20);
        (void)pcc_corre(C, 1);
        uint32_t f = 0x8000 - 40; ip = l32(f + 4); cs = l32(f + 8) & 0xFFFF; fl = l32(f + 12); sp = l32(f + 16); ss = l32(f + 20) & 0xFFFF; es = l32(f + 24) & 0xFFFF; ds = l32(f + 28) & 0xFFFF; C->fl &= ~(uint32_t)PF_VM; pcc_flags_pon(C, fl & ~(uint32_t)PF_VM); C->cpl = 0;
        if (C->cr2) { uint32_t g = C->cr2 >> 12; C->cr2 = 0; OK(vigila && g >= 0xA0 && g < 0xC0); faltas++; OK(intacta()); e32(0x101000 + g * 4, g << 12 | 7); pcc_tlb_vacia(C); continue; }
        const uint8_t *o = (cs << 4) + ip >= 0xF0000 ? M->rom + (((cs << 4) + ip) & 0xFFFF) : ram + (cs << 4) + ip; uint16_t dp = C->r[PC_DX].w;
        if (o[0] == 0xEC) { OK(vigila); C->r[PC_AX].b[0] = pcv_in(V, dp); ip++; }
        else if (o[0] == 0xEE) { OK(vigila); ordenes++; OK(intacta()); pcv_out(V, dp, C->r[PC_AX].b[0]); pcc_tlb_vacia(C); ip++; }
        else if (o[0] == 0xF4) { OK(ip == 0x706 && C->r[PC_SI].w == 0x5151 && C->r[PC_DI].w == 0xD1D1 && C->r[PC_BP].w == 0x20 && ds == 0x1234 && es == 0x3000 && sp == 0x7000); AX_ = C->r[PC_AX].w; BX_ = C->r[PC_BX].w; CX_ = C->r[PC_CX].w; DX_ = C->r[PC_DX].w; return; }
        else { printf("  se para en %04X:%04X %02X %02X\n", cs, ip, o[0], o[1]); break; }
    }
    OK(!"acaba");
}
/* lo mismo en la ventana y en el ordenador suelto */
static void los_dos(uint32_t ax, uint32_t bx, uint32_t cx, uint32_t dx)
{
    quien(2); int10(0, ax, bx, cx, dx); uint32_t a = AX_, b = BX_, c = CX_, d = DX_; quien(0); int10(1, ax, bx, cx, dx); OK(a == AX_ && b == BX_ && c == CX_ && d == DX_);
    if ((ax >> 8) != 0x4F) OK(!memcmp(RAM[0] + 0x449, RAM[2] + 0x449, 0x1E) && !memcmp(RAM[0] + 0x484, RAM[2] + 0x484, 0x25));
    OK(intacta()); struct pc_maq *R = &MO[2].m; uint32_t md = R->modo;
    for (uint32_t i = 0; i < 25; i++) if (!(i == 0 || (i >= 2 && i < 7) || i == 0x10 || i == 0x15 || i == 0x16 || i == 8) && V->crtc[i] != R->crtc[i] && !(i == 0x11)) { printf("  crtc %02X: %02X y %02X, modo %02X\n", i, V->crtc[i], R->crtc[i], md); OK(!"crtc"); }
    for (uint32_t i = 0; i < 21; i++) if (V->attr[i] != R->attr[i]) { printf("  attr %02X: %02X y %02X, modo %02X\n", i, V->attr[i], R->attr[i], md); OK(!"attr"); }
    for (uint32_t i = 4; i < 8; i++) if (V->gc[i] != R->gc[i]) { printf("  gc %02X: %02X y %02X, modo %02X\n", i, V->gc[i], R->gc[i], md); OK(!"gc"); }
    OK(!memcmp(V->dac, R->dac, 768) && V->misc == R->misc && V->seq[1] == R->seq[1] && (V->seq[4] & 12) == (R->seq[4] & 12) && V->attr_i & 0x20 && V->dac_m == 0xFF && !V->sv.on);
    if (md <= 7) OK(!memcmp(V->vram, R->vram, md <= 3 || md == 7 ? 32768 : 16384)); else if (md == 0x13) OK(!memcmp(V->vga, R->vga, 64000));
    if (md <= 3 || md == 7) { int mal = 0; for (uint32_t i = 0; i < 8192; i++) mal += V->vga[i * 4 + 2] != R->vga[i * 4 + 2]; if (mal) printf("  letras: %d\n", mal); OK(!mal); }
}
int main(void)
{
    uint8_t *img = malloc(PC_IMG_MAX), *buf = malloc(PC_BUF_MAX); static const int P[4] = { PCP_VGA, PCP_GOLD, PCP_TURBO, PCP_MMX }; static const uint8_t MD[] = { 3, 0x83, 1, 0, 2, 7, 4, 5, 6, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x93, 3 };
    for (int i = 0; i < 4 && !fallos; i++) {
        p = P[i];
        for (int n = 0; n < 3; n++) {
            static struct pc_req q; memset(&q, 0, sizeof q); q.ipms = 30000; q.perfil = (uint32_t)p; RAM[n] = calloc(1, pcmo_ram(p)); OK(pcmo_enciende(&MO[n], &K[n], img, buf, SON[n], RAM[n], pcmo_ram(p), &q, archivo) == 0); quien(n);
            for (int k = 0; k < 20; k++) (void)pcm_corre(M, 16000);
            M->alarma = 0; M->esperando = 0; C->parado = 0; M->pic[0].imr = M->pic[1].imr = 0xFF;
            static const uint32_t G[8] = { 0, 0, 0xFFFF, 0xCF9B00, 0xFFFF, 0xCF9300, 0x20002068, 0x8B00 }; memcpy(ram + 0x9000, G, sizeof G); memset(ram + 0x2000, 0, 0x68); e32(0x2004, 0x8000); e32(0x2008, 0x10); ram[0x2066] = 0x68;
            for (uint32_t k = 0; k < 32; k++) { e32(0x9100 + k * 8, 0x00080000u | 0x7F0); e32(0x9104 + k * 8, 0x8E00); } ram[0x7F0] = 0xF4;
            for (uint32_t k = 0; k < 1024; k++) e32(0x101000 + k * 4, k << 12 | 7);
            e32(0x100000, 0x101007); for (uint32_t k = 0; k < 1024; k++) ram[0x30020 + k] = (uint8_t)(k * 37 % 61 + 32);
            C->gdt.base = 0x9000; C->gdt.lim = 0x1F; C->idt.base = 0x9100; C->idt.lim = 0xFF; C->a20 = 0xFFFFFFFFu; C->cr3 = 0x100000; C->cr0 |= 0x80000001u; C->tr.sel = 0x18; C->tr.base = 0x2000; C->tr.lim = 0x2069; C->tr.attr = 0x8B; pcc_tlb_vacia(C);
        }
        V = &MO[1].m; quien(0); PAG = C->pagina; LEE = C->lee; ESC = C->esc;
        int10(0, i ? 0x5F : 0x12, 0, 0, 0); for (uint32_t k = 0; k < M->vga_n; k++) M->vga[k] = (uint8_t)(k * 7 + k / 255); for (uint32_t k = 0; k < 768; k++) M->dac[k] = (uint8_t)(k * 5 & 63);
        memcpy(ram + 0x449, RAM[2] + 0x449, 0x1E); memcpy(ram + 0x484, RAM[2] + 0x484, 0x25); foto(); C->pagina = w_pag; C->lee = w_lee; C->esc = w_esc; pcc_tlb_vacia(C);
        for (uint32_t z = 0; z < sizeof MD && !fallos; z++) {
            uint32_t md = MD[z] & 0x7F, tx = md <= 3 || md == 7, dib = md <= 7 || md == 0x13; los_dos(MD[z], 0, 0, 0);
            if (tx) { los_dos(0x0100, 0, 0x0D0E, 0); los_dos(0x0100, 0, 0x0607, 0); los_dos(0x0100, 0, 0x2000, 0); }
            los_dos(0x0200, 0, 0, 0x0A05); los_dos(0x0300, 0, 0, 0);
            if (dib) {
                for (int k = 0; k < 6; k++) los_dos(0x0E41u + (uint32_t)k, 0x0002, 0, 0);
                los_dos(0x0943, 0x0003, 7, 0); los_dos(0x0A44, 0x0001, 3, 0); los_dos(0x0800, 0, 0, 0); los_dos(0x0603, 0x1700, 0x0102, 0x1420); los_dos(0x0702, 0x0100, 0x0203, 0x1521);
                los_dos(0x0200, 0, 0, 0x1826); for (int k = 0; k < 4; k++) los_dos(k == 2 ? 0x0E0A : 0x0E61, 0x0001, 0, 0);      /* el ultimo renglon: la pantalla sube */
                los_dos(0x1301, 0x001E, 20, 0x0304); los_dos(0x0600, 0x0700, 0, 0x184F);
                if (!tx) { los_dos(0x0C02, 0, 33, 45); los_dos(0x0C81, 0, 33, 45); los_dos(0x0D00, 0, 33, 45); }
            }
            if (tx) { los_dos(0x0501, 0, 0, 0); los_dos(0x0E51, 0, 0, 0); los_dos(0x0500, 0, 0, 0); los_dos(0x1003, 0x0000, 0, 0); los_dos(0x1003, 0x0001, 0, 0); los_dos(0x1112, 0, 0, 0); los_dos(0x0200, 0, 0, 0x3005); los_dos(0x0E51, 0, 0, 0); los_dos(0x1111, 0, 0, 0); los_dos(0x1114, 0, 0, 0); }
            else if (md <= 6) { los_dos(0x0B00, 0x0004, 0, 0); los_dos(0x0B00, 0x0101, 0, 0); }
            los_dos(MD[z] & 0x7F, 0, 0, 0); los_dos(0x1000, 0x2503, 0, 0); los_dos(MD[z] & 0x7F, 0, 0, 0); los_dos(0x1010, 5, 0x1122, 0x3300); los_dos(MD[z] & 0x7F, 0, 0, 0); los_dos(0x1012, 16, 32, 0x40); los_dos(MD[z] & 0x7F, 0, 0, 0); los_dos(0x1002, 0, 0, 0x20);
            OK(memoria_intacta());
        }
        quien(0); int10(1, 0x4F02, 0x101, 0, 0); OK(AX_ == 0x014F && intacta()); int10(1, 0x5F, 0, 0, 0); OK(intacta() && memoria_intacta());      /* alta resolucion en una ventana, no */
        for (int n = 0; n < 3; n++) free(RAM[n]);
    }
    free(img); free(buf); free(F.vga); if (fallos) return 1;
    printf("test_pc_ventana_1290: OK (%d ordenes a la grafica de la ventana y %d paginas puestas a medias: queda como la de un ordenador suelto, y la de Windows no se toca)\n", ordenes, faltas); return 0;
}
