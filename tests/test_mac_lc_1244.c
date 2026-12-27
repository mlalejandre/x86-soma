/* SOMA_1244_MAC_LC: la familia LC de SOMA MAC (LC, LC II, Classic II, Color Classic, LC III y IIvx) con una ROM de prueba propia (tests/asm/mac_rom_1244.c): donde va cada banco
 * de memoria, que hay y que no, la conversacion con Egret y con Cuda (hora, ajustes, ADB, avisos sueltos y apagar), el monitor, la paleta y los colores, el aviso de la
 * pantalla, los discos con el controlador puesto encima del de la ROM y el sonido.     test_mac_lc_1244 [informe] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mac_maq.h"
static int fallos; static struct mac_maq *M; static uint8_t *ram, *rom, *D, sec[64 * 512]; static uint32_t pi, px[1024 * 768];
#define OK(x) do { if (!(x)) { printf("test_mac_lc_1244: FALLO linea %d: %s\n", __LINE__, #x); if (++fallos > 20) exit(1); } } while (0)
static int sectores(void *x, int u, uint32_t lba, uint32_t n, uint8_t *b, int esc) { static int va; (void)x; if (++va % 3) return 1; if (u) return -1; if (esc) memcpy(D + lba * 512, b, n * 512); else memcpy(b, D + lba * 512, n * 512); return 0; }
static uint32_t base;                                            /* donde esta la memoria baja dentro de la RAM: en los V8, en la anadida */
static uint32_t g32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t res(uint32_t i) { return g32(ram + base + 0x3000 + i * 4); }
static void pon(uint32_t v) { ram[base + 0x3000] = ram[base + 0x3001] = ram[base + 0x3002] = 0; ram[base + 0x3003] = (uint8_t)v; }
static void corre(uint32_t us) { uint32_t f; while (mac_corre(M, us, &f)) us = f; }
static void hasta(uint32_t v, int ms) { for (int i = 0; i < ms && res(0) != v; i++) { corre(1000); if (res(0) == 0xBAD || res(0) >> 20 == 0xBAD) break; } if (res(0) != v) { static char t[17000]; mac_informe(M, t, sizeof t); printf("%s%X %X %X\n", t, res(0x100), res(0x101), res(0x102)); OK(!"se ha quedado parada"); for (int i = 0; i < 60; i++) printf("%d:%X ", i, res((uint32_t)i)); puts(""); exit(1); } }
static uint32_t suma3(const uint8_t *p, int n) { uint32_t s = 0; while (n--) s = s * 3 + *p++; return s; }
#define ES(v) do { uint32_t q_ = res(1 + pi++), w_ = (uint32_t)(v); if (q_ != w_) { printf("test_mac_lc_1244: FALLO linea %d, %s: dato %u, %08X, y se esperaba %08X\n", __LINE__, p->corto, pi - 1, q_, w_); fallos++; } } while (0)
#define ENTRE(a, b) do { uint32_t q_ = res(1 + pi++); if (q_ < (uint32_t)(a) || q_ > (uint32_t)(b)) { printf("test_mac_lc_1244: FALLO linea %d, %s: dato %u, %u, fuera de %u a %u\n", __LINE__, p->corto, pi - 1, q_, (uint32_t)(a), (uint32_t)(b)); fallos++; } } while (0)
int main(int n, char **v)
{
    (void)v; uint8_t *r0 = calloc(1, 1048576); FILE *f = fopen("tests/mac_rom_1244.dat", "rb"); if (!f) return 2; OK(fread(r0, 1, 1048576, f) > 3000); fclose(f);
    rom = malloc(1048576); ram = malloc(8388608 + MAI_MAS); M = malloc(sizeof *M); D = malloc(819200);
    static const struct { uint32_t suma, n, mod; } S[] = { { 0x350EACF0, 524288, MACP_LC }, { 0x35C28F5F, 524288, MACP_LC2 }, { 0x3193670E, 524288, MACP_CLASSIC2 }, { 0xECD99DC0, 1048576, MACP_COLOR }, { 0xECBBC41C, 1048576, MACP_LC3 }, { 0x4957EB49, 1048576, MACP_IIVX }, { 0x49579803, 1048576, MACP_IIVX } };
    for (uint32_t i = 0; i < 7; i++) { const char *q; int b; for (int k = 0; k < 4; k++) rom[k] = (uint8_t)(S[i].suma >> (24 - 8 * k)); OK(mac_rom_que(rom, S[i].n, &q, &b) == 1u << S[i].mod && q && !b); }
    for (int vez = 0; vez < 9; vez++) {
        static const int MO[9] = { MACP_LC, MACP_LC2, MACP_CLASSIC2, MACP_COLOR, MACP_LC3, MACP_IIVX, MACP_LC2, MACP_LC3, MACP_LC3 }; int mod = MO[vez], pant = vez == 6 ? 1 : vez == 7 ? 1 : vez == 8 ? 2 : 0; const struct mac_perfil *p = &MAC_PERFILES[mod];
        int v8 = p->lc <= LC_SPICE, eg = p->lc == LC_EAGLE, spice = p->lc == LC_SPICE, son = p->lc == LC_SONORA; uint32_t rn = p->ram_kb * 1024, w = eg ? 512 : vez == 7 ? 832 : spice || pant ? 512 : 640, h = eg ? 342 : vez == 7 ? 624 : w == 512 ? 384 : 480;
        memcpy(rom, r0, 1048576); if (v8) { rom[0x1C] = 0; rom[0x1D] = 0xA0; } OK(g32(r0 + 0x1C) == 0x40800000);
        base = !v8 ? 0 : mod == MACP_LC ? 0x200000 : 0x400000; pi = 0; memset(M, 0, sizeof *M); memset(ram, 0xAA, rn + MAI_MAS); M->factor = vez == 6 ? 4 : 1; M->sectores = sectores; M->sec = sec; for (int i = 0; i < 819200; i++) D[i] = (uint8_t)(i * 7 + (i >> 9) * 13);
        mac_disco(M, 0, 0, 1600, 0); mac_monitor(M, (uint32_t)pant); OK(!mac_enciende(M, mod, ram, rn, rom, 1048576, 0xA1B2C300) && M->sony && M->ii.sony_b); hasta(2, 9000); corre(60000); mac_tecla(M, 0x0B, 0); hasta(1, 9000);
        ES(v8 ? eg ? 0x93 : spice ? 0x82 : 0xD5 : son ? 0x80 : 0xD5); ES(rn >> 20); ES(1); ES(0); ES(v8 ? 0 : son ? 0xA55A0001 : 0xA55A2015);
        ES(8); ENTRE(0xA1B2C300, 0xA1B2C305); ES(4u << 16 | 0x010C); ES(9); ES(0xCAFE42); ES(0xCAFE42);      /* la hora y los ajustes, que siguen hasta que el Mac corta */
        ES(6); ES(0x002F6202); ES(4u << 8 | 2); ES(4); ENTRE(0x022C0000, 0x022CFFFF); ES(0x0163); ES(2u << 8 | 3); ES(1); ES(6); ES(0x00402C0B); ES(0xFF);      /* el teclado esta, la direccion 5 no contesta, el aviso de cada segundo y una tecla */
        ES(son ? pant == 1 ? 0x7673 : pant ? 0x2202 : 0x6246 : eg ? 0 : spice || pant ? 2 : 6); ES(0x1180EF); ENTRE(27, 32);
        ES(0); ES(6); ES(0); ES(suma3(D + 512, 1024)); ES(1);
        ES(p->lc == LC_SPICE || son ? 0xBC : 0xE8); ES(spice || son ? 0x0E : 3); ES(spice || son ? 2 : 0); ES(0); ES(1); ES(spice || son ? 6 : 1);
        if (mod == MACP_LC) { ES(1); ES(1); ES(0x77); }
        ENTRE(0xA1B2C300, 0xA1B2C30F); mac_raton(M, 300, 200, 0); hasta(0x600D, 3000); ES(200u << 16 | 300);
        OK(M->w == w && M->h == h); mac_imagen(M, px); if (eg) OK(px[0] == 0 && px[4] == 0xFFFFFF && px[8] == 0 && px[512 * 342 - 1] == 0); else OK(px[0] == 0x0080FF && px[16] == 0x1180EF && px[48] == 0x3380CF && px[w * 383 + 511] == 0x3380CF);
        if (n > 1) { static char t[17000]; mac_informe(M, t, sizeof t); printf("%s", t); }
        OK(M->rtc.pram[0x10] == 0xCA && M->rtc.pram[0x12] == 0x42 && !M->ii.apagado); if (vez == 1 || vez == 3) { pon(3); for (int i = 0; i < 200 && !M->cubre; i++) mac_corre(M, 1000, &(uint32_t){ 0 }); hasta(2, 9000); OK(!M->ii.apagado); } else { pon(0); corre(60000); OK(M->ii.apagado); }      /* reiniciar y apagar, que tambien lo hace el */
    }
    free(M); free(ram); free(rom); free(r0); free(D);
    if (fallos) return 1;
    puts("test_mac_lc_1244: OK (LC, LC II, Classic II, Color Classic, LC III y IIvx: memoria, Egret y Cuda, monitor, color, discos y sonido)"); return 0;
}
