/* SOMA_1270_APAGAR: la gestion de energia (APM 1.2): presentarse, apagar, descansar y preguntar, por la INT 15h y por las puertas de 16 y de 32 bits; y en el 386, que no la hay */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_motor.h"
static struct pc_motor MO; static struct pc_ctl K; static uint8_t SON[PC_SON_MAX * 4]; static struct pc_maq *M; static struct pcc *C; static uint8_t *ram;
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; (void)d; o->res = -2; return 0; }
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_apm_1270: FALLO linea %d: %s (AX %04X BX %04X CX %04X DX %04X CF %d)\n", __LINE__, #x, C->r[0].w, C->r[3].w, C->r[1].w, C->r[2].w, (int)cf); fallos++; } } while (0)
static uint32_t cf;
static void llama(int puerta, uint32_t ax, uint32_t bx, uint32_t cx)      /* 0: INT 15h; 1: puerta de 16; 2: de 32 */
{
    static const uint8_t p[2][8] = { { 0xCD, 0x15, 0x90, 0xF4 }, { 0x9A, 0x60, 0xF8, 0x00, 0xF0, 0xF4 } }; memcpy(ram + 0x600, p[puerta == 1], 8); C->parado = 0; M->alarma = 0;
    C->r[PC_AX].d = ax; C->r[PC_BX].d = bx; C->r[PC_CX].d = cx; C->r[PC_DX].d = 0; C->r[PC_SP].d = 0x7000; C->s[PC_SS].sel = 0; C->s[PC_SS].base = 0; C->fl &= ~(uint32_t)PF_I;
    if (puerta < 2) { pcc_salta_a(C, 0x60, 0); (void)pcc_corre(C, puerta ? 3 : 3); }
    else { uint32_t v[2] = { 0, 0x60 }; memcpy(ram + 0x7000, v, 8); pcc_salta_a(C, 0xF000, 0xF868); C->s[PC_CS].attr |= 0x4000; (void)pcc_corre(C, 2); C->s[PC_CS].attr &= (uint16_t)~0x4000; }
    cf = pcc_flags(C) & 1;
}
int main(void)
{
    uint8_t *img = malloc(PC_IMG_MAX), *buf = malloc(PC_BUF_MAX); ram = malloc(pcmo_ram(PCP_TURBO));
    for (int k = 0; k < 2; k++) {
        static struct pc_req q; memset(&q, 0, sizeof q); q.ipms = 30000; q.perfil = k ? PCP_VGA : PCP_GOLD; memset(ram, 0, 1024 * 1024); OK(pcmo_enciende(&MO, &K, img, buf, SON, ram, pcmo_ram((int)q.perfil), &q, archivo) == 0); M = &MO.m; C = &M->c;
        for (int i = 0; i < 20; i++) (void)pcm_corre(M, 16000);
        llama(0, 0x5300, 0, 0); if (k) { OK(cf && C->r[PC_AX].b[1] == 0x86); llama(0, 0x53FF, 0x534F, 0); OK(cf && !M->apagar); llama(0, 0x53FF, 0x534F, 0x4D41); OK(M->apagar && C->parado); continue; }      /* SOMA_1281: C:\SOMA\FIN.COM apaga en todos */
        OK(!cf && C->r[PC_AX].w == 0x0102 && C->r[PC_BX].w == 0x504D && (C->r[PC_CX].w & 3) == 3);
        llama(0, 0x5305, 0, 0); OK(cf && C->r[PC_AX].b[1] == 3);                                   /* sin presentarse, no */
        llama(0, 0x5303, 0, 0); OK(!cf && C->r[PC_AX].w == 0xF000 && C->r[PC_BX].d == 0xF868 && C->r[PC_CX].w == 0xF000 && C->r[PC_DX].w == 0x40); llama(0, 0x5301, 0, 0); OK(cf && C->r[PC_AX].b[1] == 2);
        llama(2, 0x530E, 0, 0x0102); OK(!cf && C->r[PC_AX].w == 0x0102 && C->s[PC_CS].sel == 0x60);
        llama(2, 0x5305, 0, 0); OK(!cf && !C->parado && !(C->fl & PF_I));      /* SOMA_1282: con los avisos cortados, ni para ni los abre */
        llama(2, 0x530B, 0, 0); OK(cf && C->r[PC_AX].b[1] == 0x80);
        {   /* SOMA_1282_WINDOWS_APM: como Windows 95: en modo protegido, con paginas y la BIOS vista en C00F0000 */
            uint32_t *pd = (uint32_t *)(ram + 0x3000), *pt = (uint32_t *)(ram + 0x4000); memset(pd, 0, 4096); for (uint32_t i = 0; i < 1024; i++) pt[i] = i << 12 | 7; pd[0] = pd[0x300] = 0x4007;
            static const uint32_t G[8] = { 0, 0, 0x0000FFFF, 0xC0409B0F, 0x0000FFFF, 0x00CF9B00, 0x0000FFFF, 0x00CF9300 }; memcpy(ram + 0x2000, G, sizeof G); struct pcc era = *C;
            C->gdt.base = 0x2000; C->gdt.lim = 0x1F; C->cr3 = 0x3000; C->cr0 |= 0x80000001u; pcc_tlb_vacia(C); static const uint8_t p[] = { 0x9A, 0x68, 0xF8, 0, 0, 8, 0, 0xF4 }; memcpy(ram + 0x600, p, sizeof p);
            for (int s = 0; s < 6; s++) { C->s[s].sel = s == PC_CS ? 0x10 : 0x18; C->s[s].base = 0; C->s[s].lim = 0xFFFFFFFFu; C->s[s].attr = s == PC_CS ? 0xC09B : 0xC093; C->s[s].nr = 1ull << 32; C->s[s].nw = s == PC_CS ? 0 : 1ull << 32; }
            C->fp = C->fe = C->fw = 0; C->fbias = (uintptr_t)0 - 0x600; C->r[PC_AX].d = 0x530E; C->r[PC_BX].d = 0; C->r[PC_CX].d = 0x0102; C->r[PC_SP].d = 0x7000; C->parado = 0; (void)pcc_corre(C, 4); cf = pcc_flags(C) & 1;
            OK(!cf && C->r[PC_AX].w == 0x0102 && C->s[PC_CS].sel == 0x10 && pcc_eip(C) == 0x607 + 1 && !C->muerto);
            static char o[4096]; int n = pcm_informe(M, o, sizeof o); OK(n > 500 && n < 3600 && strstr(o, "9A 68 F8 00 00 08 00 F4 >") && strstr(o, "\nSitios: ") && strstr(o, "530E=00") && strstr(o, "\nFallos (")); C->sal(M, 0x64, 0xAE, 1); C->sal(M, 0x1F6, 0xA0, 1); (void)C->ent(M, 0x1F7, 1); (void)C->ent(M, 0x1F7, 1); (void)C->ent(M, 0x0A21, 1); n = pcm_caja(M, o, sizeof o);
            OK(n > 200 && n < 4000 && strstr(o, "064>AE") && strstr(o, "1F6>A0 1F7<") && strstr(o, "x2\nCD:") && strstr(o, "A21<FF") && strstr(o, "\nAvisos:")); uint64_t h = C->hechas; *C = era; C->hechas = h; pcc_tlb_vacia(C); C->fp = C->fe = C->fw = 0; }
        llama(0, 0x5304, 0, 0); OK(!cf); llama(0, 0x5302, 0, 0); OK(!cf && C->r[PC_BX].w == 0xF860);
        llama(1, 0x530A, 1, 0); OK(!cf && C->r[PC_BX].w == 0x01FF && C->r[PC_CX].w == 0x80FF);
        llama(1, 0x5307, 1, 9); OK(cf && C->r[PC_AX].b[1] == 0x0A && !M->apagar); llama(1, 0x5307, 1, 2); OK(!cf && !M->apagar);
        /* descansar: en un cuarto de segundo se vuelve unas 60 veces, no millones */
        { static const uint8_t b[] = { 0xB8, 0x05, 0x53, 0xCD, 0x15, 0x2E, 0xFF, 0x06, 0x00, 0x03, 0xEB, 0xF4 }; memcpy(ram + 0x600, b, sizeof b); ram[0x900] = ram[0x901] = 0; C->parado = 0; pcc_salta_a(C, 0x60, 0); for (int i = 0; i < 16; i++) (void)pcm_corre(M, 16000); uint32_t n = ram[0x900] | (uint32_t)ram[0x901] << 8; OK(n > 50 && n < 200); }
        K.a[0] = 16000; pcmo_orden(&MO, PC_C_CORRE); OK(!K.apaga); llama(0, 0x5307, 1, 3); K.a[0] = 16000; pcmo_orden(&MO, PC_C_CORRE); OK(K.apaga && C->parado);      /* y apagar: la ventana se entera */
        pcmo_orden(&MO, PC_C_REINICIA); K.a[0] = 16000; pcmo_orden(&MO, PC_C_CORRE); OK(!K.apaga);
    }
    free(img); free(buf); free(ram); if (fallos) return 1;
    printf("test_pc_apm_1270: OK\n"); return 0;
}
