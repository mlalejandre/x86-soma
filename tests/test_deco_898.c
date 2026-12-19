/* SOMA_898_DECO_TABLAS: el Deconstructor lee la compresion propia de un juego con el codigo del juego, y encuentra lo que no se vio.
 * Un cartucho de prueba con una compresion inventada (pares veces/byte hasta un 0) y una tabla de tres trozos comprimidos (tres
 * dibujos de 8 tiles). Al jugar solo se descomprime el primero: su rutina recibe el trozo en a0 y deja lo descomprimido en la RAM, y
 * el juego lo lleva por el puerto de datos a la memoria de video. Se comprueba:
 *  - que los tres salen como graficos editables (tiles/juego_*.png), con lo mismo que se dibujo, y que dos no se vieron al jugar;
 *  - que juego.txt lo cuenta y que ya no quedan trozos sin leer en tiles/origen.txt;
 *  - que la carpeta da la misma ROM, y que con un dibujo cambiado el montaje dice que esa compresion aun no se sabe rehacer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "deco.h"
#include "deco_int.h"

void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void  deco_free(void *p) { free(p); }

#define NA 4096
static struct { char ruta[96]; uint8_t *d; uint32_t n; } A[NA]; static int nA;
static int busca(const char *r) { for (int i = 0; i < nA; i++) if (!strcmp(A[i].ruta, r)) return i; return -1; }
static int es_escribe(void *ctx, const char *r, const uint8_t *d, uint32_t n)
{
    (void)ctx; int i = busca(r); if (i < 0) { if (nA >= NA) return -1; i = nA++; snprintf(A[i].ruta, sizeof A[i].ruta, "%s", r); } else free(A[i].d);
    A[i].d = malloc(n + 1); memcpy(A[i].d, d, n); A[i].d[n] = 0; A[i].n = n; return 0;
}
static int es_lee(void *ctx, const char *r, uint8_t **d)
{
    (void)ctx; int i = busca(r); if (i < 0) return -1;
    *d = malloc(A[i].n + 1); memcpy(*d, A[i].d, A[i].n); (*d)[A[i].n] = 0; return (int)A[i].n;
}
static const struct deco_es ES = { 0, es_escribe, es_lee, 0, 0 };
static const char *texto(const char *r) { int k = busca(r); return k >= 0 ? (const char *)A[k].d : ""; }


static void lineas(char *o, size_t cap, const char *et, const uint8_t *d, uint32_t n)
{
    size_t p = strlen(o); p += (size_t)snprintf(o + p, cap - p, "%s:\n", et);
    for (uint32_t i = 0; i < n; i += 16) {
        p += (size_t)snprintf(o + p, cap - p, "    dc.b ");
        for (uint32_t k = i; k < n && k < i + 16; k++) p += (size_t)snprintf(o + p, cap - p, "%s$%02X", k > i ? "," : "", d[k]);
        p += (size_t)snprintf(o + p, cap - p, "\n");
    }
    if (n & 1) p += (size_t)snprintf(o + p, cap - p, "    dc.b $00\n");
}
static uint32_t dondeest(const uint8_t *rom, uint32_t n, const uint8_t *b, uint32_t bn) { for (uint32_t i = 0; i + bn <= n; i++) if (!memcmp(rom + i, b, bn)) return i; return 0xFFFFFFFFu; }
static const char *const CODIGO =
    "    rom $000000\n    org $000000\n"
    "    dc.l $00FFFE00, Inicio\n    ds $F8, $00\n"
    "    ds $100, $20\n"
    "Inicio:\n"
    "    move.w #$2700,sr\n"
    "    lea ($00C00004).l,a6\n"
    "    move.w #$8004,(a6)\n    move.w #$8154,(a6)\n    move.w #$8230,(a6)\n    move.w #$8407,(a6)\n    move.w #$857C,(a6)\n"
    "    move.w #$8D3F,(a6)\n    move.w #$8F02,(a6)\n    move.w #$9000,(a6)\n"
    /* el primero de la tabla, descomprimido por la rutina del juego en la RAM y de ahi por el puerto de datos a la VRAM $0100 */
    "    lea (Tabla).l,a2\n    movea.l (a2),a0\n    lea ($00FF2000).l,a1\n    bsr.w Descomprime\n"
    "    move.l #$41000000,(a6)\n    lea ($00FF2000).l,a1\n    move.w #127,d7\n"
    "C2:\n    move.w (a1)+,($00C00000).l\n    dbf d7,C2\n"
    "    move.l #$C0000000,(a6)\n    lea (Paleta).l,a1\n    moveq #15,d7\n"
    "Pal:\n    move.w (a1)+,($00C00000).l\n    dbf d7,Pal\n"
    "    move.l #$40000003,(a6)\n    moveq #8,d0\n    move.w #15,d7\n"
    "Mapa:\n    move.w d0,($00C00000).l\n    addq.w #1,d0\n    dbf d7,Mapa\n"
    "    move.w #$8144,(a6)\n"
    "Bucle:\n    move.w (a6),d0\n    btst.l #3,d0\n    beq.s Bucle\n"
    "Espera:\n    move.w (a6),d0\n    btst.l #3,d0\n    bne.s Espera\n"
    "    bra.s Bucle\n"
    /* la compresion del juego: pares (veces, byte) hasta un 0; de (a0) a (a1) */
    "Descomprime:\n"
    "    moveq #0,d0\n    move.b (a0)+,d0\n    beq.s Dfin\n    move.b (a0)+,d1\n    subq.w #1,d0\n"
    "Drep:\n    move.b d1,(a1)+\n    dbf d0,Drep\n    bra.s Descomprime\n"
    "Dfin:\n    rts\n"
    "Paleta:\n    dc.w $0000,$0EEE,$0CCC,$0AAA,$0888,$0E00,$0C00,$0A00,$0800,$00E0,$00C0,$00A0,$0E0E,$0EE0,$00EE,$0444\n"
    "Tabla:\n    dc.l Rle0, Rle1, Rle2\n";

static uint32_t comprime(const uint8_t *d, uint32_t n, uint8_t *o)
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < n; ) { uint32_t j = i; while (j < n && j - i < 255 && d[j] == d[i]) j++; o[k++] = (uint8_t)(j - i); o[k++] = d[i]; i = j; }
    o[k++] = 0;
    return k;
}
static int png_igual(const char *a, const char *b)
{
    int i = busca(a), j = busca(b);
    return i >= 0 && j >= 0 && A[i].n == A[j].n && !memcmp(A[i].d, A[j].d, A[i].n);
}

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    static uint8_t dib[3][256], rle[3][600]; uint32_t nrle[3];
    for (int k = 0; k < 3; k++) {                                   /* tres dibujos con zonas lisas (la compresion gana algo) */
        uint8_t idx[64];
        for (int t = 0; t < 8; t++) {
            for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)(y < 3 + k ? 1 + (uint32_t)(k * 4 + t) % 14 : (x + y + t) % 3 == 0 ? 15 : 2 + (uint32_t)k);
            teja_pon(TEJA_4BPP, idx, dib[k] + t * 32);
        }
        nrle[k] = comprime(dib[k], 256, rle[k]);
    }
    static char fuente[200000];
    snprintf(fuente, sizeof fuente, "%s", CODIGO);
    lineas(fuente, sizeof fuente, "Rle0", rle[0], nrle[0]);
    { size_t q = strlen(fuente); snprintf(fuente + q, sizeof fuente - q, "    ds $200, $00\n"); }
    lineas(fuente, sizeof fuente, "Rle1", rle[1], nrle[1]);
    { size_t q = strlen(fuente); snprintf(fuente + q, sizeof fuente - q, "    ds $300, $00\n"); }
    lineas(fuente, sizeof fuente, "Rle2", rle[2], nrle[2]);
    es_escribe(0, "prueba.asm", (const uint8_t *)fuente, (uint32_t)strlen(fuente));
    static uint8_t rom[0x20000]; static uint8_t escrito[0x20000 / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_68K; e.big = 1; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    { static const char CAB[] = "SEGA MEGA DRIVE (C)SOMA 2026.DECTABLAS                  ";
      memcpy(rom + 0x100, CAB, 16); memcpy(rom + 0x110, CAB + 16, 16); memcpy(rom + 0x120, CAB + 32, 24); memcpy(rom + 0x150, CAB + 32, 24);
      memcpy(rom + 0x180, "GM 00000898-00", 14);
      rom[0x1A0] = 0; rom[0x1A1] = 0; rom[0x1A2] = 0; rom[0x1A3] = 0; rom[0x1A4] = 0; rom[0x1A5] = 0x01; rom[0x1A6] = 0xFF; rom[0x1A7] = 0xFF;
      rom[0x1A8] = 0; rom[0x1A9] = 0xFF; rom[0x1AA] = 0; rom[0x1AB] = 0; rom[0x1AC] = 0; rom[0x1AD] = 0xFF; rom[0x1AE] = 0xFF; rom[0x1AF] = 0xFF;
      rom[0x1F0] = 'J'; rom[0x1F1] = 'U'; rom[0x1F2] = 'E';
      deco_md_sumas(rom, sizeof rom); }
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    uint32_t o[3]; for (int k = 0; k < 3; k++) { o[k] = dondeest(rom, sizeof rom, rle[k], nrle[k]); CHECK(o[k] < sizeof rom); }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_MD, rom, sizeof rom, "Tablas", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    CHECK(!x && r.identica);
    if (getenv("DECO_VER")) { printf("%s\n%s\n", texto("juego.txt"), texto("tiles/origen.txt")); for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "tiles/")) printf("archivo %s (%u)\n", A[i].ruta, A[i].n); }
    const char *j = texto("juego.txt");
    /* los tres, como graficos con la compresion del juego, y su PNG es el dibujo */
    char p[3][64];
    for (int k = 0; k < 3; k++) {
        snprintf(p[k], sizeof p[k], "tiles/juego_%06X.png", o[k]);
        CHECK(busca(p[k]) >= 0);
        uint32_t w = 0, h = 0; const char *pe = 0; int i = busca(p[k]);
        uint32_t *px = i >= 0 ? deco_png_lee(A[i].d, A[i].n, &w, &h, &pe) : 0;
        CHECK(px && w % 8 == 0 && h % 8 == 0 && (w / 8) * (h / 8) >= 8);
        if (px) {
            uint32_t col[16]; for (int z = 0; z < 16; z++) { uint32_t g = (uint32_t)(255 - z * 255 / 15); col[z] = 0xFF000000u | g << 16 | g << 8 | g; }
            uint8_t t[256]; uint32_t pf = w / 8;
            for (uint32_t q = 0; q < 8; q++) { uint8_t idx[64]; uint32_t x0 = (q % pf) * 8, y0 = (q / pf) * 8;
                for (uint32_t y = 0; y < 8; y++) for (uint32_t xx = 0; xx < 8; xx++) idx[y * 8 + xx] = (uint8_t)color_cerca(px[(y0 + y) * w + x0 + xx], col, 16);
                teja_pon(TEJA_4BPP, idx, t + q * 32); }
            CHECK(!memcmp(t, dib[k], 256));
            free(px);
        }
    }
    CHECK(strstr(j, "c\303\263digo del juego: 1 compresi\303\263n propia") != 0);
    CHECK(strstr(j, "3 trozos de gr\303\241ficos con 24 tiles") != 0);
    CHECK(strstr(j, "2 de esos trozos no se vieron") != 0);
    CHECK(strstr(texto("tiles/origen.txt"), "comprimido_desconocido") == 0);
    CHECK(strstr(texto("codigo/rom_00.asm"), "\", juego, ") != 0);
    { int k = busca("tiles/comprimidos.bin"); CHECK(k >= 0 && A[k].n == nrle[0] + nrle[1] + nrle[2]);   /* cada trozo, justo lo que lee la rutina */
      if (k >= 0 && getenv("DECO_VER")) printf("   comprimidos.bin: %u bytes (los tres: %u)\n", A[k].n, nrle[0] + nrle[1] + nrle[2]); }
    /* la misma ROM */
    struct deco_res q; char e2[256] = "";
    int y = deco_rehace(&ES, &q, e2, sizeof e2);
    if (y) printf("   rehace: %d %s\n", y, e2);
    CHECK(!y && q.identica && q.rom_hecha && !memcmp(q.rom_hecha, rom, sizeof rom));
    deco_res_libera(&q);
    /* un dibujo cambiado (el del segundo en el sitio del primero): se dice que no se sabe rehacer */
    CHECK(!png_igual(p[0], p[1]));
    { int a = busca(p[0]), b = busca(p[1]); free(A[a].d); A[a].d = malloc(A[b].n); memcpy(A[a].d, A[b].d, A[b].n); A[a].n = A[b].n; }
    struct deco_res q2; char e3[256] = "";
    int z = deco_rehace(&ES, &q2, e3, sizeof e3);
    if (getenv("DECO_VER")) printf("   rehace con un dibujo cambiado: %d %s\n", z, e3);
    CHECK(z != 0 && strstr(e3, "compresi\303\263n propia") != 0);
    deco_res_libera(&q2); deco_res_libera(&r);
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_898] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
