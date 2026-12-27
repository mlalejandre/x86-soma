/* SOMA_1220_PC_IDE: los puertos de los discos de SOMA PC. 1) la misma lista de escrituras y lecturas que tools/pc_prueba_ide.py ha hecho en QEMU: tienen que
 * contestar lo mismo, byte a byte (tests/pc_ide_1220.dat); 2) el raton PS/2, por el 8042 y por la BIOS; 3) puertos al azar.
 *     test_pc_ide_1220 lista.dat [nombres.txt [salida]]     necesita tests/pc_cd_1219.py en build/tests/cd_1219 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_maq.h"
#include "pc_cd.h"
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_ide_1220: FALLO linea %d: %s\n", __LINE__, #x); if (++fallos > 15) exit(1); } } while (0)
static struct pc_maq *M; static struct pc_cd *D; static uint8_t *ram, *hd, *fd, *iso; static uint32_t hn = 16 * 63 * 20, in, tarda;
static int sectores(void *x, int u, uint32_t lba, uint32_t n, uint8_t *b, int esc)
{
    static int va; (void)x; if (tarda && ++va % 3) return 1;                    /* lo de fuera tarda */
    uint8_t *d = u == 0 ? fd : u == 2 ? hd : 0; uint32_t t = u == 0 ? 2880 : hn; if (!d || lba + n > t || n > 128) return -1;
    if (esc) memcpy(d + lba * 512, b, n * 512); else memcpy(b, d + lba * 512, n * 512); return 0;
}
static int pide(void *x, struct pcr_op *o, uint8_t *d)
{
    (void)x; o->res = -1;
    if (o->op == PCR_CD_TOC) { struct pcr_toc t; memset(&t, 0, sizeof t); t.n = 1; t.fin = in; t.p[0].num = 1; memcpy(d, &t, sizeof t); o->res = sizeof t; }
    else if (o->op == PCR_CD_LEE && o->off + o->n <= in) { memcpy(d, iso + o->off * 2048, o->n * 2048); o->res = (int)o->n * 2048; }
    return 0;
}
static uint32_t E(uint32_t p, int n) { return M->c.ent(M, (uint16_t)p, n); }
static void S(uint32_t p, uint32_t v, int n) { M->c.sal(M, (uint16_t)p, v, n); }
static void corre(uint32_t us) { M->c.parado = 1; M->c.fl &= ~(uint32_t)PF_I; while (pcm_corre(M, us)) { } M->c.parado = 1; }
static int veces[16];
static void avisos(void) { for (int k = 0; k < 20; k++) { int v = M->c.acepta(M); if (v < 0) break; if (v >= 0x70) { veces[v - 0x70 + 8]++; S(0xA0, 0x20, 1); } else veces[v - 8]++; S(0x20, 0x20, 1); } }
static uint8_t *q; static uint32_t qn;
static void dice(uint32_t v) { q[qn++] = (uint8_t)v; }
static void resumen(const uint8_t *b, uint32_t n) { uint16_t s = 0; for (uint32_t i = 0; i < n && i < 16; i++) dice(b[i]); for (uint32_t i = 0; i < n; i++) s = (uint16_t)((uint16_t)(s << 1 | s >> 15) + b[i]); dice(s); dice(s >> 8); }
static void lista(const uint8_t *o, uint32_t n)
{
    static uint8_t b[65536];
    for (uint32_t i = 0; i < n; i++, o += 6) {
        uint32_t p = o[1] | o[2] << 8, a = o[3], c = o[4] | o[5] << 8;
        switch (o[0]) {
        case 1: S(p, a, 1); break; case 2: dice(E(p, 1)); break; case 10: S(p, c, 2); break;
        case 3: for (uint32_t k = 0; k < c; k++) { uint16_t v = (uint16_t)E(p, 2); memcpy(b + k * 2, &v, 2); } resumen(b, c * 2); break;
        case 4: for (uint32_t k = 0; k < c; k++, a += 6) S(p, (a & 255) | ((a + 3) << 8 & 0xFF00), 2); break;
        case 5: { uint32_t v = 0; for (int k = 0; k < 20000; k++) { v = E(p, 1); if ((v & a) == c) break; corre(20); } dice(v); break; }
        case 6: for (int k = 0; k < 20000 && !veces[c]; k++) { avisos(); if (!veces[c]) corre(20); } dice((uint32_t)veces[c]); veces[c] = 0; break;
        case 7: S(0x0A, 6, 1); S(0x0C, 0, 1); S(0x0B, a, 1); S(4, 0, 1); S(4, 0, 1); S(0x81, 1, 1); S(5, c - 1, 1); S(5, (c - 1) >> 8, 1); for (uint32_t k = 0; k < 0x4800; k++) ram[0x10000 + k] = (uint8_t)(p + k * 3); S(0x0A, 2, 1); break;
        case 8: resumen(ram + 0x10000, c); break; case 9: corre(c * 1000); break; default: break;
        }
    }
}
/* tests/asm/pc_ps2_1220.asm */
static const uint8_t PS2[] = {
    0x31, 0xC0, 0x8E, 0xD8, 0x8E, 0xC0, 0x8E, 0xD0, 0xBC, 0x00, 0x7C, 0xBF, 0x00, 0x05, 0xFC, 0xCD, 0x11, 0xAB, 0xB7, 0x01, 0xB8, 0x00, 0xC2, 0xE8, 0x47,
    0x00, 0xB7, 0x03, 0xB8, 0x05, 0xC2, 0xE8, 0x3F, 0x00, 0xB8, 0x01, 0xC2, 0xE8, 0x39, 0x00, 0xB7, 0x03, 0xB8, 0x03, 0xC2, 0xE8, 0x31, 0x00, 0xB7, 0x02,
    0xB8, 0x02, 0xC2, 0xE8, 0x29, 0x00, 0xBB, 0x7B, 0x7C, 0xB8, 0x07, 0xC2, 0xE8, 0x20, 0x00, 0xB7, 0x01, 0xB8, 0x00, 0xC2, 0xE8, 0x18, 0x00, 0x30, 0xFF,
    0xB8, 0x06, 0xC2, 0xE8, 0x10, 0x00, 0xB8, 0x09, 0xC2, 0xE8, 0x0A, 0x00, 0xC7, 0x06, 0xF2, 0x05, 0x20, 0x12, 0xFB, 0xF4, 0xEB, 0xFC, 0xB9, 0x99, 0x99,
    0xBA, 0x99, 0x99, 0xCD, 0x15, 0x9C, 0x86, 0xC4, 0xAA, 0x58, 0x24, 0x01, 0xAA, 0x89, 0xD8, 0xAB, 0x88, 0xC8, 0xAA, 0x88, 0xD0, 0xAA, 0xC3, 0x55, 0x89,
    0xE5, 0x60, 0x1E, 0x06, 0x31, 0xC0, 0x8E, 0xD8, 0x8E, 0xC0, 0x8B, 0x3E, 0xF0, 0x05, 0xC1, 0xE7, 0x03, 0x81, 0xE7, 0xFF, 0x03, 0x81, 0xC7, 0x00, 0x06,
    0xFF, 0x06, 0xF0, 0x05, 0xFC, 0x8B, 0x46, 0x0C, 0xAB, 0x8B, 0x46, 0x0A, 0xAB, 0x8B, 0x46, 0x08, 0xAB, 0x8B, 0x46, 0x06, 0xAB, 0x07, 0x1F, 0x61, 0x5D,
    0xCB };
static uint8_t raton(void) { for (int i = 0; i < 100 && !(E(0x64, 1) & 1); i++) corre(50); OK((E(0x64, 1) & 0x21) == 0x21); return (uint8_t)E(0x60, 1); }
static void al_raton(uint8_t v) { S(0x64, 0xD4, 1); S(0x60, v, 1); }

int main(int n, char **v)
{
    FILE *f = fopen(n > 1 ? v[1] : "tests/pc_ide_1220.dat", "rb"); if (!f) return 2;
    static uint8_t L[100000]; uint32_t t = (uint32_t)fread(L, 1, sizeof L, f), no, nd; fclose(f); memcpy(&no, L, 4); memcpy(&nd, L + 4, 4); OK(t == 8 + no * 6 + nd);
    f = fopen("build/tests/cd_1219/cd.iso", "rb"); if (!f) return 2; iso = malloc(1 << 20); in = (uint32_t)fread(iso, 1, 1 << 20, f) / 2048; fclose(f);
    char (*nom)[80] = calloc(nd + 1, 80); if (n > 2 && (f = fopen(v[2], "r"))) { for (uint32_t i = 0; i < nd && fgets(nom[i], 80, f); i++) nom[i][strcspn(nom[i], "\n")] = 0; fclose(f); }
    M = calloc(1, sizeof *M); D = calloc(1, sizeof *D); ram = malloc(4u << 20); hd = malloc(hn * 512); fd = malloc(1474560); q = malloc(nd + 100000);
    for (tarda = 0; tarda < 2; tarda++) {
        for (uint32_t i = 0; i < hn * 512; i++) hd[i] = (uint8_t)(i * 7 + (i >> 9) * 5 + (i >> 17));
        for (uint32_t i = 0; i < 1474560; i++) fd[i] = (uint8_t)(i * 7 + (i >> 9) * 11 + (i >> 17));
        D->pide = pide; pcd_reinicia(D); pcd_disco(D, 1); M->cd = D; M->sectores = sectores; pcm_disco(M, 0, 2880, 0); pcm_disco(M, 2, hn, 0);
        pcm_enciende(M, &PC_PERFILES[PCP_VGA], ram, 4u << 20); corre(10); static const uint16_t P[][2] = { { 0x20, 0x11 }, { 0x21, 8 }, { 0x21, 4 }, { 0x21, 1 }, { 0xA0, 0x11 }, { 0xA1, 0x70 }, { 0xA1, 2 }, { 0xA1, 1 }, { 0x21, 0xBB }, { 0xA1, 0x3F } };
        for (uint32_t i = 0; i < 10; i++) S(P[i][0], P[i][1], 1);
        qn = 0; lista(L + 8, no); if (n > 3) { f = fopen(v[3], "wb"); if (f) { fwrite(q, 1, qn, f); fclose(f); } _Exit(0); }
        OK(qn == nd); int mal = 0; const uint8_t *g = L + 8 + no * 6;
        for (uint32_t i = 0; i < nd && i < qn; i++) if (q[i] != g[i]) { if (n > 2 && mal < 300) printf("%5u  QEMU %02x  SOMA %02x  %s\n", i, g[i], q[i], nom[i]); mal++; }
        if (mal) { printf("test_pc_ide_1220: %d de %u distintos de QEMU\n", mal, nd); fallos++; }
    }
    tarda = 0;
    /* el raton, por el 8042 */
    al_raton(0xFF); OK(raton() == 0xFA && raton() == 0xAA && raton() == 0); al_raton(0xF2); OK(raton() == 0xFA && raton() == 0); al_raton(0xE9); OK(raton() == 0xFA && raton() == 0 && raton() == 2 && raton() == 100);
    al_raton(0xF3); OK(raton() == 0xFA); al_raton(40); OK(raton() == 0xFA); al_raton(0xE9); OK(raton() == 0xFA && raton() == 0 && raton() == 2 && raton() == 40); al_raton(0xF1); OK(raton() == 0xFE);
    pcm_raton(M, 9000, 9000, 1); corre(1000); OK(!(E(0x64, 1) & 1));                /* sin encender, callado */
    S(0x64, 0x60, 1); S(0x60, 0x47, 1); al_raton(0xF4); OK(raton() == 0xFA); veces[12] = 0; S(0xA1, 0x2F, 1);
    { int x = 320, y = 200, b = 0, w = 640, h = 400; static const int R[][3] = { { 40000, 1000, 0 }, { 40000, 1000, 1 }, { 65535, 65535, 1 }, { 0, 0, 0 }, { 32768, 32768, 4 }, { 100, 60000, 0 } };
      for (uint32_t i = 0; i < 6; i++) { pcm_raton(M, R[i][0], R[i][1], R[i][2]); for (int k = 0; k < 12000; k++) { corre(20); avisos(); if (!veces[12]) continue; veces[12] = 0; b = (int)raton(); OK(b & 8); int dx = (int)raton(), dy = (int)raton(); if (b & 16) dx -= 256; if (b & 32) dy -= 256; OK(dx >= -5 && dx <= 5 && dy >= -5 && dy <= 5); x += dx; y -= dy; x = x < 0 ? 0 : x >= w ? w - 1 : x; y = y < 0 ? 0 : y >= h ? h - 1 : y; }
          OK(x == R[i][0] * (w - 1) / 65535 && y == R[i][1] * (h - 1) / 65535 && (b & 7) == R[i][2]); } }
    /* y por la BIOS, desde un programa: las respuestas, como las de SeaBIOS en QEMU */
    memset(fd, 0, 512); memcpy(fd, PS2, sizeof PS2); fd[510] = 0x55; fd[511] = 0xAA; pcm_reinicia(M); M->d[0].cambiado = 0;
    for (int i = 0; i < 400 && (ram[0x5F2] != 0x20 || ram[0x5F3] != 0x12); i++) while (pcm_corre(M, 20000)) { }
    { static const uint8_t R[] = { 5, 1, 0, 1, 0x99, 0x99, 0, 0, 0xAA, 0, 0x99, 0x99, 0, 0, 0xAA, 0, 0x99, 0x99 }; OK((ram[0x500] & 4) && !memcmp(ram + 0x502, R, sizeof R)); const uint8_t *a = ram + 0x502 + 6 * 7; OK(a[0] == 0 && a[1] == 0 && a[2] == 0x20 && a[4] == 3 && a[5] == 40); OK(a[6] == 1 && a[7] == 1); }
    { pcm_raton(M, 32768 + 1024, 32768 - 1640, 2); for (int i = 0; i < 50; i++) while (pcm_corre(M, 1000)) { } int k = ram[0x5F0] | ram[0x5F1] << 8, x = 0, y = 0; OK(k >= 2 && k < 6); for (int i = 0; i < k; i++) { const uint8_t *a = ram + 0x600 + i * 8; OK((a[0] & 0xCF) == 0x0A && !a[1] && !a[3] && !a[5] && !a[6]); x += a[2] - (a[0] & 16 ? 256 : 0); y += a[4] - (a[0] & 32 ? 256 : 0); } OK(x == 9 && y == 11); }
    /* SOMA_1260_RATON_PILA: con el raton moviendose y una rutina lenta, los avisos no se amontonan (tests/asm/pc_raton_pila_1260.asm) */
    { static const uint8_t RP[] = { 0xFA,0x31,0xC0,0x8E,0xD8,0x8E,0xC0,0x8E,0xD0,0xBC,0x00,0x7C,0xC7,0x06,0x00,0x06,0x00,0x00,0xC7,0x06,0x02,0x06,0x00,0x00,0xC7,0x06,0x04,0x06,0x00,0x00,0x66,0xA1,0xD0,0x01,0x66,0xA3,0x85,0x7C,0xC7,0x06,0xD0,0x01,0x57,0x7C,0xA3,0xD2,0x01,0xC7,0x06,0xD2,0x01,0x00,0x00,0xFB,0xB8,0x05,0xC2,0xB7,0x03,0xCD,0x15,0xB8,0x07,0xC2,0xBB,0x4F,0x7C,0xCD,0x15,0xB8,0x00,0xC2,0xB7,0x01,0xCD,0x15,0xF4,0xEB,0xFD,0x51,0xB9,0x20,0x4E,0xE2,0xFE,0x59,0xCB,0x50,0x2E,0xFF,0x06,0x04,0x06,0x2E,0xFF,0x06,0x00,0x06,0x2E,0xA1,0x00,0x06,0x2E,0x3B,0x06,0x02,0x06,0x76,0x04,0x2E,0xA3,0x02,0x06,0x9C,0x2E,0xFF,0x1E,0x85,0x7C,0x51,0xB9,0xB8,0x0B,0xE2,0xFE,0x59,0x2E,0xFF,0x0E,0x00,0x06,0x58,0xCF,0x00,0x00,0x00,0x00 }; memset(fd, 0, 512); memcpy(fd, RP, sizeof RP); fd[510] = 0x55; fd[511] = 0xAA; pcm_reinicia(M); M->d[0].cambiado = 0; for (int i = 0; i < 300 && !M->ps2.man; i++) while (pcm_corre(M, 20000)) { }
      for (int i = 0; i < 200; i++) { pcm_raton(M, i & 1 ? 60000 : 3000, i * 300, 0); while (pcm_corre(M, 10000)) { } } int hondo = ram[0x602], n = ram[0x604] | ram[0x605] << 8; OK(n > 300 && hondo == 1); if (hondo != 1) printf("  %d avisos, %d uno dentro de otro\n", n, hondo); }
    /* basura por todos los puertos, y la maquina sigue */
    { uint32_t x = 777; static const uint16_t B[] = { 0x1F0, 0x170, 0x3F0, 0x3F6, 0x376, 0x60, 0x64, 0x1F0 }; tarda = 1; for (int k = 0; k < 2000000; k++) { x = x * 1103515245 + 12345; uint32_t p = B[x >> 16 & 7] + (x >> 20 & 7), a = x >> 8; int w = x >> 28 & 1 ? 2 : 1; if (p == 0x64 && (a & 0xF1) == 0xF0) continue; if (x >> 29 & 1) S(p, a, w); else (void)E(p, w); if (!(k & 15)) corre(30); if (!(k & 63)) avisos(); } }
    free(M); free(D); free(ram); free(hd); free(fd); free(q); free(iso); free(nom);
    if (fallos) return 1;
    printf("test_pc_ide_1220: OK (%u respuestas como las de QEMU; raton PS/2)\n", nd);
    return 0;
}
