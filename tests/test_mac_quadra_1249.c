/* SOMA_1249_MAC_QUADRA: los Mac del 68040 (LC 475, Centris 650, Quadra 650, Performa 580 y 630) con una ROM de prueba propia (tests/asm/mac_rom_1249.c): el numero de cada placa, la
 * memoria, las ranuras vacias, Cuda, el monitor, la pantalla de DAFB y la de Valkyrie, el SCSI sin nadie, los discos, el sonido, la MMU en 24 bits y MOVE16.     [informe] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mac_maq.h"
static int fallos; static struct mac_maq *M; static uint8_t *ram, *rom, *D, sec[64 * 512]; static uint32_t pi, px[1024 * 768];
#define OK(x) do { if (!(x)) { printf("test_mac_quadra_1249: FALLO linea %d (%s): %s\n", __LINE__, M && M->p ? M->p->corto : "", #x); if (++fallos > 20) exit(1); } } while (0)
static int sectores(void *x, int u, uint32_t lba, uint32_t n, uint8_t *b, int esc) { static int va; (void)x; if (++va % 3) return 1; if (u) return -1; if (esc) memcpy(D + lba * 512, b, n * 512); else memcpy(b, D + lba * 512, n * 512); return 0; }
static uint32_t g32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t res(uint32_t i) { return g32(ram + 0x3000 + i * 4); }
static void corre(uint32_t us) { uint32_t f; while (mac_corre(M, us, &f)) us = f; }
static void hasta(uint32_t v, int ms) { for (int i = 0; i < ms && res(0) != v; i++) { corre(1000); if (res(0) == 0xBAD || res(0) >> 20 == 0xBAD) break; } if (res(0) != v) { static char t[17000]; mac_informe(M, t, sizeof t); printf("%s%X %X %X\n", t, res(0x100), res(0x101), res(0x102)); for (int i = 0; i < 50; i++) printf("%d:%X ", i, res((uint32_t)i)); puts(""); OK(!"se ha quedado parada"); exit(1); } }
static uint32_t suma3(const uint8_t *p, int n) { uint32_t s = 0; while (n--) s = s * 3 + *p++; return s; }
#define ES(v) do { uint32_t q_ = res(1 + pi++), w_ = (uint32_t)(v); if (q_ != w_) { printf("test_mac_quadra_1249: FALLO linea %d, %s: dato %u, %08X, y se esperaba %08X\n", __LINE__, p->corto, pi - 1, q_, w_); fallos++; } } while (0)
#define ENTRE(a, b) do { uint32_t q_ = res(1 + pi++); if (q_ < (uint32_t)(a) || q_ > (uint32_t)(b)) { printf("test_mac_quadra_1249: FALLO linea %d, %s: dato %u, %u, fuera de %u a %u\n", __LINE__, p->corto, pi - 1, q_, (uint32_t)(a), (uint32_t)(b)); fallos++; } } while (0)
int main(int n, char **v)
{
    (void)v; uint8_t *r0 = calloc(1, 1048576); FILE *f = fopen("tests/mac_rom_1249.dat", "rb"); if (!f) return 2; OK(fread(r0, 1, 1048576, f) > 3000); fclose(f);
    rom = malloc(1048576); ram = malloc((32u << 20) + MAI_MAS); M = calloc(1, sizeof *M); D = malloc(819200);
    static const struct { uint32_t suma, para; } S[] = { { 0xFF7439EE, 1u << MACP_LC475 }, { 0xF1A6F343, 1u << MACP_C650 | 1u << MACP_Q650 }, { 0xF1ACAD13, 1u << MACP_C650 | 1u << MACP_Q650 }, { 0x06684214, 1u << MACP_P580 | 1u << MACP_P630 }, { 0x064DC91D, 1u << MACP_P580 | 1u << MACP_P630 } };
    memcpy(rom, r0, 1048576); for (uint32_t i = 0; i < 5; i++) { const char *q; int b; for (int k = 0; k < 4; k++) rom[k] = (uint8_t)(S[i].suma >> (24 - 8 * k)); OK(mac_rom_que(rom, 1048576, &q, &b) == S[i].para && q && !b); }
    for (int vez = 0; vez < 9; vez++) {
        static const int MO[9] = { MACP_LC475, MACP_C650, MACP_Q650, MACP_P580, MACP_P630, MACP_LC475, MACP_Q650, MACP_P630, MACP_P580 }; int mod = MO[vez], pant = vez < 5 ? 0 : vez == 6 || vez == 8 ? 2 : 1; const struct mac_perfil *p = &MAC_PERFILES[mod];
        int jr = p->lc == LC_JR, dj = p->lc == LC_DJ, val = p->lc == LC_F108; uint32_t rn = p->ram_kb * 1024, w = !pant ? 640 : pant == 1 ? 832 : val ? 512 : 1024, h = !pant ? 480 : pant == 1 ? 624 : val ? 384 : 768;
        memcpy(rom, r0, 1048576); pi = 0; memset(M, 0, sizeof *M); memset(ram, 0xAA, rn + MAI_MAS); M->factor = vez == 6 ? 4 : 1; M->sectores = sectores; M->sec = sec; for (int i = 0; i < 819200; i++) D[i] = (uint8_t)(i * 7 + (i >> 9) * 13);
        mac_disco(M, 0, 0, 1600, 0); mac_monitor(M, (uint32_t)pant); OK(!mac_enciende(M, mod, ram, rn, rom, 1048576, 0xA1B2C300) && M->sony && M->ii.sony_b && M->c30.modelo == 40 && M->c30.con_fpu == dj); hasta(1, 9000);
        ES(jr ? 0xA55A2221 : dj ? 0xA55A2BAD : mod == MACP_P580 ? 0xA55A225A : 0xA55A2252); ES(!dj ? 0x80 : mod == MACP_C650 ? 0xC6 : 0xD2); ES(rn >> 22); ES(1); ES(0); ES(0);
        if (dj) { ES(8); ES(0); ES(0); ES(0); } else { ES(8); ENTRE(0xA1B2C300, 0xA1B2C305); ES(6); ES(0x002F6202); OK(M->rtc.pram[0x10] == 0xCA && M->rtc.pram[0x12] == 0x42); }
        ES(!pant ? 0x6666 : val && pant == 2 ? 0x2222 : pant == 1 ? 0x7673 : 0x7765); if (!val) { ES(100 + w / 2); ES(3); }
        ES(0x1180EF); ENTRE(27, 32); ES(7); ES(1); ES(1); ES(0x20); ES(0);
        ES(0); ES(0); ES(suma3(D + 512, 1024)); ES(0xB0); ES(0); ES(0); ES(1); ES(5);
        ES(0x77); ES(1); ES(0x30); ES(1); ES(0x00020001 | (0x7F021234 & 0x1000)); ES(1);
        mac_raton(M, 300, 200, 0); hasta(0x600D, 3000); ES(200u << 16 | 300);
        OK(M->w == w && M->h == h && M->ii.modo == 3); mac_imagen(M, px); OK(px[0] == 0x0080FF && px[16] == 0x1180EF && px[48] == 0x3380CF && px[w * (h - 1) + w - 1] == 0x3380CF);
        if (n > 1) { static char t[17000]; mac_informe(M, t, sizeof t); printf("%s", t); }
        ram[0x3000] = ram[0x3001] = ram[0x3002] = 0; ram[0x3003] = 1; corre(60000); OK(M->ii.apagado == !dj);
    }
    /* cualquier cosa en cualquier registro: ni se sale de la memoria ni se cuelga */
    for (int k = 0; k < 3; k++) { static const int MO[3] = { MACP_LC475, MACP_Q650, MACP_P630 }; memset(M, 0, sizeof *M); M->sectores = sectores; M->sec = sec; (void)mac_enciende(M, MO[k], ram, 32u << 20, rom, 1048576, 0); uint32_t z = 7 + (uint32_t)k, q, f_;
        for (int i = 0; i < 400000; i++) { z ^= z << 13; z ^= z >> 17; z ^= z << 5; uint32_t t = z >> 29, w = 1u << (z >> 5 & 3) % 3, a = t < 3 ? 0x50000000u | (z & 0x3FFFF) : t < 4 ? 0x50F20000u | (z >> 3 & 0xBFFF) : t < 7 ? 0xF9800000u | (z >> 4 & 0x3FF) : z * 77; a &= ~(w - 1); if (z >> 28 & 1) (void)m40_escribe(M, a, (int)w, z * 31 >> (32 - 8 * w)); else (void)m40_lee(M, a, (int)w, &q);
            if (!(i % 3000)) { mac_imagen(M, px); OK(M->w <= 1024 && M->h <= 768); (void)mac_corre(M, 2000, &f_); } } }
    free(M); free(ram); free(rom); free(r0); free(D); if (fallos) return 1;
    puts("test_mac_quadra_1249: OK (LC 475, Centris 650, Quadra 650, Performa 580 y 630: memoria, ranuras, Cuda, pantalla, SCSI, discos, sonido y MMU)"); return 0;
}
