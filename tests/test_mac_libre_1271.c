/* SOMA_1271_MAC_LIBRE: lo que enseno NetBSD (un Unix libre que habla con el hierro sin pasar por la ROM) al arrancar en SOMA MAC: las paginas de mas de 256 bytes de la MMU del 68030,
 * dos ordenes seguidas al ADB, la tecla que nadie habia recogido, el aviso con el registro hacia fuera, y el VIA1 por el nivel 6 en los de 68040.     [informe] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mac_maq.h"
static int fallos; static struct mac_maq *M; static uint8_t *ram, *rom, sec[64 * 512];
#define OK(x) do { if (!(x)) { printf("test_mac_libre_1271: FALLO linea %d (%s): %s\n", __LINE__, M->p->corto, #x); fallos++; } } while (0)
static int sectores(void *x, int u, uint32_t lba, uint32_t n, uint8_t *b, int esc) { (void)x; (void)u; (void)lba; (void)n; (void)b; (void)esc; return -1; }
static void p32(uint32_t a, uint32_t v) { for (int i = 0; i < 4; i++) ram[a + (uint32_t)i] = (uint8_t)(v >> (24 - 8 * i)); }
static void corre(uint32_t us) { uint32_t f; while (mac_corre(M, us, &f)) us = f; }
static void via(uint32_t r, uint8_t d) { mac_via_e(M, &M->v, r, d); }
/* espera a que el ADB avise, y da el aviso por visto */
static int avisa(int ms) { while (ms-- > 0) { corre(1000); if (M->v.ifr & 4) { via(13, 4); return 1; } } return 0; }
static void enciende(int mod)
{
    uint32_t rn = MAC_PERFILES[mod].ram_kb * 1024; memset(M, 0, sizeof *M); M->factor = 1; M->sectores = sectores; M->sec = sec; OK(!mac_enciende(M, mod, ram, rn, rom, 1048576, 0)); corre(1000);
    M->cubre = 0; struct mcpu *c = &M->c30; mcpu_reinicia(c); mcpu_vacia(c); ram[0x1000] = 0x60; ram[0x1001] = 0xFE; c->pc = 0x1000; c->r[15] = 0x8000; mcpu_pon_sr(c, 0x2700);      /* aqui: bra.s aqui */
    via(14, 0x7F); via(13, 0x7F);
}
static void adb(void)                                           /* como lo lleva NetBSD: solo lee cuando le avisan, y no vuelve a poner el registro hacia dentro */
{
    via(2, 0x30); via(0, 0x30); via(11, 0x0C); corre(20000); via(13, 0x7F);
    via(11, 0x1C); via(10, 0x3C); via(0, 0); OK(avisa(5)); OK(!avisa(20));                      /* que hable el raton: no tiene nada */
    via(10, 0x2C); OK(avisa(5)); OK(M->adb.cmd == 0x2C);                                         /* otra detras, sin mover los hilos */
    via(10, 0x3C); OK(avisa(5)); via(0, 0x30); OK(!avisa(60));                                   /* en reposo y con el registro hacia fuera: nadie toca nada, nadie avisa */
    mac_tecla(M, 0x04, 0); OK(avisa(40)); OK(M->adb.irq && M->v.sr == 0x3C);                     /* avisa igual, y en el registro sigue lo que habia */
    via(11, 0x0C); via(0, 0x10); OK(avisa(5)); OK(M->v.sr == 0xFF && M->adb.irq);                /* pero no era el raton: que pregunten al siguiente */
    via(11, 0x1C); via(10, 0x2C); via(0, 0); OK(avisa(5)); via(0, 0x30);                         /* se le pregunta al teclado y no se espera a que conteste */
    OK(avisa(40)); OK(M->v.sr == 0x2C); via(11, 0x0C); via(0, 0x10); OK(avisa(5)); OK(M->v.sr == 0x04); via(0, 0x20); OK(avisa(5)); OK(M->v.sr == 0xFF); via(0, 0x10); OK(avisa(5)); via(0, 0x30);      /* y la tecla no se ha perdido */
    OK(!avisa(60)); mac_tecla(M, 0x04, 1); OK(avisa(40));
}
int main(void)
{
    ram = calloc(1, (32u << 20) + MAI_MAS); rom = calloc(1, 1048576); M = calloc(1, sizeof *M); FILE *f = fopen("tests/mac_rom_1226.dat", "rb"); if (!f) return 2; OK(fread(rom, 1, 262144, f) > 1000); fclose(f);
    static const int II[4] = { MACP_IICX, MACP_SE30, MACP_IICI, MACP_Q650 }; for (int i = 0; i < 4; i++) { enciende(II[i]); adb(); }
    /* paginas de 256 bytes a 32 KB: lo que sobra por debajo en su descriptor no cuenta (MC68030UM, 9.5.1) */
    enciende(MACP_IICX); struct mcpu *c = &M->c30;
    for (uint32_t ps = 8; ps < 16; ps++) {
        uint32_t tib = 23 - ps, pag = 1u << ps, k = 5; memset(ram + 0x10000, 0, 0x50000); p32(0x10000, 0x20000 | 2); p32(0x20000 + k * 4, 0x100000 | ((pag - 1) & 0xFFFFFF00u) | 1);
        c->crp = (uint64_t)0x80000002u << 32 | 0x10000; c->tc = 0x80000000u | ps << 20 | 9u << 12 | tib << 8; mcpu_vacia(c);
        for (uint32_t o = 0; o < pag; o += pag / 4 + 3) { ram[0x100000 + o] = (uint8_t)(ps * 16 + o / 7); OK(mcpu_l8(c, k * pag + o) == ram[0x100000 + o]); }
        mcpu_e8(c, k * pag + 9, 0x5A); OK(ram[0x100009] == 0x5A);
        /* y un programa que lee y escribe a caballo de dos paginas que en la memoria no estan juntas, y que el mismo tambien cruza: move.l d16(a0),d1 ; move.l d1,d16(a1) ; bra.s */
        p32(0x20000 + (k + 1) * 4, 0x140000 | 1); p32(0x100000 + pag - 6, 0x22282000); p32(0x100000 + pag - 2, 0x23410000); ram[0x140000] = 0x20; ram[0x140001] = 8; ram[0x140002] = 0x60; ram[0x140003] = 0xFE;
        p32(0x20000 + (k + 2) * 4, 0x180000 | 1); p32(0x20000 + (k + 3) * 4, 0x1C0000 | 1); memcpy(ram + 0x180000 + pag - 2, "\x12\x34", 2); memcpy(ram + 0x1C0000, "\x56\x78", 2); memset(ram + 0x180000 + pag - 6, 0, 4);
        mcpu_vacia(c); mcpu_pon_sr(c, 0x2700); c->r[8] = (k + 3) * pag - 2 - 0x2000; c->r[9] = (k + 3) * pag - 6 - 0x2008; c->pc = (k + 1) * pag - 6; corre(100);
        OK(c->r[1] == 0x12345678 && !memcmp(ram + 0x180000 + pag - 6, "\x12\x34\x56\x78", 4) && c->pc == (k + 1) * pag + 2);
    }
    /* el VIA1 y su nivel */
    static const int M4[5] = { MACP_LC475, MACP_C650, MACP_Q650, MACP_P580, MACP_P630 };
    for (int i = 0; i < 6; i++) {
        enciende(i < 5 ? M4[i] : MACP_IICX); via(0, 0x78); via(2, 0x70); via(14, 0x82); mac_via_pide(M, 2); OK(M->c30.ipl == 1);
        via(0, 0x38); OK(M->c30.ipl == (i < 5 ? 6 : 1)); via(2, 0x30); OK(M->c30.ipl == 1); via(2, 0x70); via(13, 2); OK(M->c30.ipl == 0);
    }
    free(M); free(ram); free(rom); if (fallos) return 1;
    puts("test_mac_libre_1271: OK (paginas de 256 bytes a 32 KB, ADB sin la ROM y el VIA1 por el nivel 6)"); return 0;
}
