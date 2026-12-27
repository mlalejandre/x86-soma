/* SOMA_1226_MAC_IICX y SOMA_1241_MAC_MAS: el Macintosh IIcx de SOMA MAC, y el II, el IIx, el SE/30 y el IIci (SOMA_1242), con una ROM de prueba propia (tests/asm/mac_rom_1226.c): que hay enchufado y que no, la ROM de la tarjeta de video y su
 * controlador, los colores, el aviso de cada cuadro, los discos en 32 y en 24 bits con la MMU, el 68882, el sonido, el ADB y apagarse solo.     test_mac_ii_1226 [informe] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mac_maq.h"
static int fallos; static struct mac_maq *M; static uint8_t *ram, *rom, *D; static uint32_t tarda; static uint8_t sec[64 * 512];
#define OK(x) do { if (!(x)) { printf("test_mac_ii_1226: FALLO linea %d: %s\n", __LINE__, #x); if (++fallos > 20) exit(1); } } while (0)
static int sectores(void *x, int u, uint32_t lba, uint32_t n, uint8_t *b, int esc) { static int va; (void)x; if (tarda && ++va % 3) return 1; if (u) return -1; if (esc) memcpy(D + lba * 512, b, n * 512); else memcpy(b, D + lba * 512, n * 512); return 0; }
static uint32_t res(uint32_t i) { const uint8_t *p = ram + 0x3000 + i * 4; return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void corre(uint32_t us) { uint32_t f; while (mac_corre(M, us, &f)) us = f; }
static void hasta(uint32_t v, int ms) { for (int i = 0; i < ms && res(0) != v; i++) { corre(1000); if (res(0) == 0xBAD || res(0) >> 16 == 0xBAD0) break; } if (res(0) != v) { static char t[17000]; mac_informe(M, t, sizeof t); printf("%s%X %X %X\n", t, res(0x100), res(0x101), res(0x102)); OK(!"se ha quedado parada"); for (int i = 1; i < 50; i++) printf("%d:%X ", i, res((uint32_t)i)); puts(""); exit(1); } }
static uint32_t pi;
#define ES(v) do { uint32_t q_ = res(1 + pi++), w_ = (uint32_t)(v); if (q_ != w_) { printf("test_mac_ii_1226: FALLO linea %d: dato %u, %08X, y se esperaba %08X\n", __LINE__, pi - 1, q_, w_); fallos++; } } while (0)
#define ENTRE(a, b) do { uint32_t q_ = res(1 + pi++); if (q_ < (uint32_t)(a) || q_ > (uint32_t)(b)) { printf("test_mac_ii_1226: FALLO linea %d: dato %u, %u, fuera de %u a %u\n", __LINE__, pi - 1, q_, (uint32_t)(a), (uint32_t)(b)); fallos++; } } while (0)
static uint32_t suma3(const uint8_t *p, int n) { uint32_t s = 0; while (n--) s = s * 3 + *p++; return s; }
int main(int n, char **v)
{
    (void)v; uint32_t rn = MAC_PERFILES[MACP_IICX].ram_kb * 1024; rom = calloc(1, 524288); FILE *f = fopen("tests/mac_rom_1226.dat", "rb"); if (!f) return 2; size_t k = fread(rom, 1, 262144, f); fclose(f); ram = malloc(rn + MAI_MAS); M = calloc(1, sizeof *M); D = malloc(819200); (void)k;
    { const char *q; int b; OK(mac_rom_que(rom, 262144, &q, &b) == (1u << MACP_IICX | 1u << MACP_IIX | 1u << MACP_SE30 | 1u << MACP_II) && strstr(q, "IIcx")); }
    static uint32_t px[1024 * 768];
    for (int vez = 0; vez < 7; vez++) {
        int mod = vez == 3 ? MACP_II : vez == 4 ? MACP_IIX : vez == 5 ? MACP_SE30 : vez == 6 ? MACP_IICI : MACP_IICX, se = vez == 5; const struct mac_perfil *p = &MAC_PERFILES[mod]; uint32_t an = vez == 2 ? 1024 : se ? 512 : 640, al = vez == 2 ? 768 : se ? 342 : 480;
        tarda = (uint32_t)(vez == 1); pi = 0; memset(M, 0, sizeof *M); memset(ram, 0xAA, rn + MAI_MAS); M->factor = vez == 1 ? 4 : 1; M->sectores = sectores; M->sec = sec; for (int i = 0; i < 819200; i++) D[i] = (uint8_t)(i * 7 + (i >> 9) * 13); mac_disco(M, 0, 0, 1600, 0); if (vez == 2) mac_monitor(M, 2);
        OK(!mac_enciende(M, mod, ram, rn, rom, 524288, 0xA1B2C3D4) && M->sony); corre(200000); mac_tecla(M, 0x00, 0); hasta(1, 9000);
        ES(p->id & 1); ES(p->id >> 1); ES(p->rbv ? rn / 2 : rn); if (p->rbv) { ES(1); ES(1); ES(7); } ES(0); ES(1); ES(1);
        ES(1); ES(1); ES(0x00010000); ES(0x00030001); ES(0x5341); ES(1); ES(0xAAAAAAAA); ES(vez == 2 ? 0xAAAAAAAA : 0x55555555); ES(1); ES(0); ES(1);
        ES(0); ES(0xF0000000u | (uint32_t)p->ranura << 24); ES(0); ES(0); ES((se ? 128u : 131u) << 16); ES((uint32_t)-17); ES((uint32_t)-17); ES((se ? 64u : an) << 16 | al); ES(an << 16 | (se ? 1 : 8));
        ENTRE(27, 32); ES(p->ranura); ES(0); ES(6); ES(0); ES(suma3(D + 512, 1024));
        ES(0x97221136); ES(1); ES(vez == 3); ES(0); ES(suma3(D + 1024, 512)); ES(1); ES(0); ES(841470); ES(0); ENTRE(2, 3); ES(0x0F); ES(2); ES(0x6202);
        mac_raton(M, 300, 200, 0); hasta(0x600D, 3000); ES(200u << 16 | 300);
        mac_imagen(M, px); if (se) { OK(M->w == 512 && M->h == 342 && px[0] == 0x1180EF && px[4] == 0x0080FF && px[8] == 0x1180EF && px[512 * 342 - 1] == 0x1180EF); } else if (vez != 2) { OK(M->w == 640 && M->h == 480 && px[0] == 0x0080FF && px[16] == 0x1180EF && px[48] == 0x3380CF && px[640 * 479] == 0x0080FF); } else OK(M->w == 1024 && M->h == 768);
        if (n > 1) { static char t[17000]; mac_informe(M, t, sizeof t); printf("%s", t); }
        OK(!M->ii.apagado); memset(ram + 0x3000, 0, 4); corre(20000); OK(M->ii.apagado == !se); mac_reinicia(M); OK(M->cubre && !M->ii.apagado);
    }
    free(M); free(ram); free(rom); free(D); if (fallos) return 1;
    printf("test_mac_ii_1226: OK (Macintosh II, IIx, SE/30, IIcx e IIci: ranuras, video en color, discos en 24 y 32 bits, sonido y ADB)\n"); return 0;
}
