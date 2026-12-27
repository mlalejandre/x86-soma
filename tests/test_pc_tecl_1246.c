/* SOMA_1246_PC_TECLADO: en los seis ordenadores, lo que se teclea llega siempre: con el raton quieto, moviendose con su controlador en marcha, encendido sin que nadie lea lo suyo
 * (como lo deja Windows al salir a DOS), y con el aviso del teclado perdido. Un programa de arranque apunta en 8000h cada letra que le da la BIOS. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pc_maq.h"
static struct pc_maq M; static uint8_t D[512]; static int mal;
static int sec(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)x; if (u || e) return -1; for (uint32_t i = 0; i < n; i++) memcpy(b + i * 512, l + i ? b : D, l + i ? 0 : 512); return 0; }
static void o8(uint32_t p, uint32_t v) { M.c.sal(&M, (uint16_t)p, v, 1); }
static void anda(int ms, int raton) { for (int i = 0; i < ms; i += 16) { if (raton) pcm_raton(&M, rand() & 65535, rand() & 65535, rand() & 1); (void)pcm_corre(&M, 16000); } }
int main(void)
{
    static const uint8_t K[] = { 0x31, 0xC0, 0x8E, 0xD8, 0xBF, 0x00, 0x80, 0xFB, 0xB4, 0x00, 0xCD, 0x16, 0x88, 0x05, 0x47, 0xEB, 0xF7 }, S[] = { 0x23, 0x18, 0x26, 0x1E }; static const char *const CASO[] = { "raton quieto", "con controlador", "raton sin nadie que lo lea", "raton sin aviso", "aviso perdido" };
    memcpy(D, K, sizeof K); D[510] = 0x55; D[511] = 0xAA;
    for (int p = 0; p < PCP_N; p++) for (int k = 0; k < 5; k++) {
        struct pc_perfil q = PC_PERFILES[p]; uint32_t rn = (q.ram_kb + q.video_kb) * 1024u; uint8_t *r = calloc(1, rn); if (!r) return 1;
        memset(&M, 0, sizeof M); M.sectores = sec; pcm_disco(&M, 0, 2880, 1); pcm_enciende(&M, &q, r, rn); anda(p ? 3000 : 12000, 0);
        if (k == 1) { M.ps2.man = 0xF000FF53u; r[0x7DF0] = 0xCB; M.ps2.man = 0x7DF0; struct pcc *c = &M.c; uint32_t a = c->r[PC_AX].d, b = c->r[PC_BX].d; c->r[PC_AX].d = 0xC200; c->r[PC_BX].d = 0x100; (void)pcp_c2(&M); c->r[PC_AX].d = a; c->r[PC_BX].d = b; }
        if (k == 2 || k == 3) { pcp_orden(&M, 0xF4); if (k == 3) { o8(0x64, 0x60); o8(0x60, 0x47); o8(0xA1, 0xFF); } }
        for (int v = 0; v < 6; v++) for (int i = 0; i < 4; i++) { pcm_tecla(&M, S[i], 0, 1); anda(48, k && k < 4); if (k == 4 && v == 2) M.pic[0].irr &= (uint8_t)~2; pcm_tecla(&M, S[i], 0, 0); if (k == 4 && v == 2) { M.pic[0].irr &= (uint8_t)~2; M.c.intr = 0; } anda(48, k && k < 4); }
        anda(400, 0); if (memcmp(r + 0x8000, "holaholaholaholaholahola", 24)) { mal++; printf("  MAL: %s, %s: «%.24s»\n", q.nombre, CASO[k], (const char *)r + 0x8000); }
        free(r);
    }
    printf("test_pc_tecl_1246: %s\n", mal ? "MAL" : "OK (seis ordenadores, cinco situaciones)"); return mal != 0;
}
