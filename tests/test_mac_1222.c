/* SOMA_1222_MAC: la maquina de SOMA MAC con una ROM de prueba propia (tests/asm/mac_rom_1222.c), en los tres modelos: memoria, temporizadores, reloj, discos por
 * el controlador que sustituye al de la ROM, teclado del Plus, ADB, pantalla, sonido y puntero.     test_mac_1222 [informe] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mac_maq.h"
static int fallos, linea_f;
#define OK(x) do { if (!(x)) { printf("test_mac_1222: FALLO linea %d (%s): %s\n", __LINE__, M ? M->p->corto : "", #x); if (++fallos > 20) exit(1); } } while (0)
static struct mac_maq *M; static uint8_t *ram, *rom, *D[6]; static uint32_t rn, tarda, pasadas;
static int sectores(void *x, int u, uint32_t lba, uint32_t n, uint8_t *b, int esc) { (void)x; static int va; if (tarda && ++va % 3) return 1; pasadas++; if (!D[u]) return -1; if (esc) memcpy(D[u] + lba * 512, b, n * 512); else memcpy(b, D[u] + lba * 512, n * 512); return 0; }
static uint32_t res(uint32_t i) { return mac_l32(M, 0x3000 + i * 4); }
static void corre(uint32_t us) { uint32_t f; while (mac_corre(M, us, &f)) us = f; }
static void hasta(uint32_t v, int ms) { for (int i = 0; i < ms && res(0) != v; i++) { corre(1000); if (res(0) == 0xBAD || res(0) >> 16 == 0xBAD0) break; } if (res(0) != v) { static char t[17000]; mac_informe(M, t, sizeof t); printf("%s", t); OK(!"se ha quedado parada"); exit(1); } }
static uint8_t sec[64 * 512]; static uint32_t pi; static uint32_t sig(void) { return res(1 + pi++); }
#define ES(v) do { uint32_t q_ = sig(), w_ = (uint32_t)(v); if (q_ != w_) { printf("test_mac_1222: FALLO linea %d (%s): dato %u, %08X, y se esperaba %08X\n", __LINE__, M->p->corto, pi - 1, q_, w_); if (++fallos > 20) exit(1); } } while (0)
#define ENTRE(a, b) do { uint32_t q_ = sig(); if (q_ < (uint32_t)(a) || q_ > (uint32_t)(b)) { printf("test_mac_1222: FALLO linea %d (%s): dato %u, %u, fuera de %u a %u\n", __LINE__, M->p->corto, pi - 1, q_, (uint32_t)(a), (uint32_t)(b)); if (++fallos > 20) exit(1); } } while (0)

static int g_fotos, g_malas; static void al_cuadro(void *x) { (void)x; g_fotos++; if (M->linea != MAC_H) g_malas++; }
int main(int n, char **v)
{
    (void)linea_f; (void)v; rom = calloc(1, 524288); FILE *f = fopen("tests/mac_rom_1222.dat", "rb"); if (!f) return 2; rn = (uint32_t)fread(rom, 1, 524288, f); fclose(f); ram = malloc(4u << 20); M = calloc(1, sizeof *M);
    { const char *q; int b; uint8_t *z = calloc(1, 131072); memcpy(z, "\x4D\x1E\xEE\xE1", 4); OK(mac_rom_que(z, 131072, &q, &b) == 1u << MACP_PLUS && !b && strstr(q, "Plus")); uint32_t s = 0x4D1EEEE1; uint32_t i = 4; while (s) { uint32_t k = s > 0xFFFF ? 0xFFFF : s; if (i >= 131072) break; z[i] = (uint8_t)(k >> 8); z[i + 1] = (uint8_t)k; s -= k; i += 2; } OK(mac_rom_que(z, 131072, &q, &b) == 1u << MACP_PLUS && b == !s); z[0] = 0x35; z[1] = 0x0E; z[2] = 0xAC; z[3] = 0xF0; OK(mac_rom_que(z, 131072, &q, &b) == 0 && strstr(q, "LC")); z[0] = 9; OK(mac_rom_que(z, 131072, &q, &b) == 0 && !q); free(z); }
    for (int vez = 0; vez < 6; vez++) {
        int mod = vez % 3; tarda = vez >= 3; pi = 0; memset(M, 0, sizeof *M); M->factor = vez >= 3 ? 4 : 1; M->sectores = sectores; M->sec = sec; rom[8] = mod ? 2 : 0;
        static const uint32_t T[6] = { 1600, 0, 0, 80000, 2000, 0 }; for (int u = 0; u < 6; u++) { free(D[u]); D[u] = T[u] ? malloc(T[u] * 512) : 0; for (uint32_t i = 0; i < T[u] * 512; i++) D[u][i] = (uint8_t)(i * 7 + (i >> 9) * 13); mac_disco(M, u, u == 3 ? 10 : 0, u == 3 ? T[u] - 10 : T[u], u == 4); }
        for (int i = 0; i < 256; i++) M->rtc.pram[i] = (uint8_t)(i ^ 0x3C);
        OK(mac_enciende(M, mod, ram, 4u << 20, rom, 524288, 0xA1B2C3D4) == 0 && M->sony > 0x400000 && M->sony < 0x400000 + rn);
        hasta(1, 6000);
        ES(0x1222); ES(4u << 20); ENTRE(48, 51); { uint32_t e = (0x3FFFu * 10) / (vez >= 3 ? 1 : 1); ENTRE(e / 90 * (vez >= 3 ? 3 : 1) / 2, e / 20 * (vez >= 3 ? 5 : 1)); } ES(0);
        ENTRE(0xA1B2C3D4, 0xA1B2C3D8); ES(0x5AA577); ES(0x5AA5); ES(16 ^ 0x3C);
        ES(0); ES(6); for (int i = 0; i < 6; i++) { uint32_t dentro = i == 0 ? 1 : i == 3 || i == 4 ? 8 : 0, t = i == 3 ? 79990 : i == 4 ? 2000 : 1600; ES(dentro << 24 | (uint32_t)(t > 65535) << 20 | (uint32_t)(i + 1) << 16 | (t & 0xFFFF)); }
        ES(1); ES(0); ES(1024); ES(1024); { uint32_t s = 0; for (int i = 0; i < 1024; i++) s = s * 3 + D[0][i]; ES(s); }
        ES(0); ES(0); ES(0); { int m = 0; for (int i = 0; i < 1024; i++) m += D[3][17 * 512 + i] != (uint8_t)(i * 5); OK(!m); }
        ES((uint32_t)-65); ES((uint32_t)-50); ES((uint32_t)-44); ES((uint32_t)-56);
        ES(0); sig(); ES((uint32_t)-17); ES(0); ES((uint32_t)-65); ES(0xFFEE);
        OK(M->u[0].saca && !M->u[0].sect);
        D[1] = malloc(2880 * 512); memset(D[1], 0x55, 2880 * 512); mac_disco(M, 1, 0, 2880, 0);
        if (mod) { mac_tecla(M, 0x00, 0); mac_tecla(M, 0x00, 1); mac_tecla(M, 0x38, 0); } else { mac_tecla(M, 0x00, 0); mac_tecla(M, 0x00, 1); mac_tecla(M, 0x3B, 0); mac_tecla(M, 0x51, 1); }
        hasta(2, 3000); ES(7u << 16 | 2); ES(0);
        if (mod) hasta(3, 3000);
        if (!mod) hasta(4, 6000);
        if (!mod) { ES(0x0B); ES(0x7D); ES(0x01); ES(0x81); ES(0x79); ES(0x0D); ES(0xF1); ES(0x79); ES(0x91); ES(0x7B); ES(0x7B); }
        else { ES(2); ES(0x6202); ES(2); ES(0x6301); ES(0); ES(2); ES(0); ES(2); ES(2u << 16 | 0x0080); ES(2u << 16 | 0x38FF); ES(0); corre(50000); mac_tecla(M, 0x31, 0); hasta(4, 3000); ES(0x2C); ES(1); ES(0x31FF); ES(1); }
        mac_raton(M, 100, 200, 0); M->son_n = 0; hasta(0x600D, 3000); ES(200u << 16 | 100); ES(0xFF); ES(1);
        static uint32_t px[MAC_W * MAC_H]; mac_imagen(M, px); OK(px[0] == 0xFFFFFF && px[4] == 0 && px[8 * MAC_W] == 0 && px[8 * MAC_W + 4] == 0xFFFFFF);
        int sube = 0; for (uint32_t i = 1; i < M->son_n; i++) sube += M->son[i] > 0 && M->son[i - 1] < 0; OK(M->son_n > 1000 && sube > (int)(M->son_n / 74) - 4 && sube < (int)(M->son_n / 74) + 4);
        if (n > 1) { static char t[17000]; mac_informe(M, t, sizeof t); printf("%s", t); }
        mac_reinicia(M); OK(M->cubre || mod);
    }
    /* SOMA_1241_MAC_MAS: el 128K y el 512K, con la ROM en 64 KB, dos disquetes y su poca memoria */
    for (int mod = MACP_128; mod <= MACP_512; mod++) {
        const char *q; int b; uint32_t k = MAC_PERFILES[mod].ram_kb * 1024u; { uint8_t *z = calloc(1, 65536); memcpy(z, "\x28\xBA\x4E\x50", 4); OK(mac_rom_que(z, 65536, &q, &b) == (1u << MACP_128 | 1u << MACP_512) && !b); free(z); }
        tarda = mod == MACP_512; pi = 0; memset(M, 0, sizeof *M); memset(ram, 0x77, 4u << 20); M->factor = 1; M->sectores = sectores; M->sec = sec; rom[8] = 1; for (int u = 0; u < 6; u++) { free(D[u]); D[u] = 0; }
        D[0] = malloc(409600); for (uint32_t i = 0; i < 409600; i++) D[0][i] = (uint8_t)(i * 7 + (i >> 9) * 13); mac_disco(M, 0, 0, 800, 0); mac_disco(M, 5, 0, 800, 0);
        OK(!mac_enciende(M, mod, ram, k, rom, 65536, 0xA1B2C3D4) && M->sony); mac_disco(M, 2, 0, 800, 0); hasta(2, 6000);
        ES(0x1222); ES(k); ENTRE(48, 51); sig(); ES(0); ENTRE(0xA1B2C3D4, 0xA1B2C3D8); ES(0x5AA577); ES(0x5AA5); sig();
        ES(0); ES(2); ES(1u << 24 | 800); ES(1600); ES(0); { uint32_t s = 0; for (int i = 0; i < 1024; i++) s = s * 3 + D[0][512 + i]; ES(s); } ES((uint32_t)-65); ES((uint32_t)-56); ES(0);
        mac_tecla(M, 0x00, 0); hasta(4, 6000); ES(0x0B); ES(0x7D); ES(0x01); for (int i = 0; i < 8; i++) sig();
        mac_raton(M, 100, 200, 0); hasta(0x600D, 3000); ES(200u << 16 | 100); ES(0xFF); ES(1); static uint32_t px[MAC_W * MAC_H]; mac_imagen(M, px); OK(px[0] == 0xFFFFFF && px[4] == 0 && px[8 * MAC_W] == 0); OK(ram[k] == 0x77 && ram[k + 4096] == 0x77);
    }
    /* cuanto da de si */
    /* SOMA_1255_CUADRO: la foto, una por cuadro y justo al acabar la imagen */
    { M->cuadro = al_cuadro; uint64_t c0 = M->cuadros; corre(1000000); if (g_fotos != (int)(M->cuadros - c0) || g_fotos < 58 || g_fotos > 62 || g_malas) { printf("test_mac_1222: FALLO: %d fotos, %d a destiempo\n", g_fotos, g_malas); return 1; } }
    free(M); free(ram); free(rom); for (int i = 0; i < 6; i++) free(D[i]);
    if (fallos) return 1;
    printf("test_mac_1222: OK (Mac 128K, 512K, Plus, SE y Classic; %u ordenes de disco)\n", pasadas);
    return 0;
}
