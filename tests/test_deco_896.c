/* SOMA_896_DECO_ORIGEN: el rastreo de origen del Deconstructor de la Mega Drive, en el anfitrion. Un cartucho de prueba que lleva
 * sus dibujos a la memoria de video por los tres caminos de los juegos:
 *  - un tile suelto, con DMA desde la ROM (la busqueda por contenido no lo encuentra: solo busca grupos de 2 o mas);
 *  - cuatro tiles copiados a la RAM con move.l y de ahi con DMA a la VRAM;
 *  - ocho tiles guardados con una compresion inventada (pares veces/byte) que descomprime el propio juego en la RAM y escribe por el
 *    puerto de datos del VDP.
 * Se comprueba que el tile suelto sale como grafico (con su region, encontrado solo por el rastreo), que los cuatro salen como tal cual
 * aunque pasaran por la RAM, y que los ocho salen como de un trozo comprimido desconocido justo donde esta en la ROM (tiles/origen.txt).
 * Y que la carpeta sigue dando la misma ROM. */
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


static void dibuja(uint8_t *t, uint32_t n, uint32_t semilla)
{
    for (uint32_t k = 0; k < n; k++) {
        uint8_t idx[64];
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)(((uint32_t)x * 3 + (uint32_t)y * 5 + k * 7 + semilla) % 13 + 1);
        teja_pon(TEJA_4BPP, idx, t + k * 32);
    }
}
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
    /* 1: un tile suelto, DMA desde la ROM a la VRAM $0020 */
    "    move.w #$9310,(a6)\n    move.w #$9400,(a6)\n    move.w #$95%02X,(a6)\n    move.w #$96%02X,(a6)\n    move.w #$97%02X,(a6)\n"
    "    move.l #$40200080,(a6)\n"
    /* 2: cuatro tiles a la RAM ($FF1000) y DMA desde ahi a la VRAM $0040 */
    "    lea (Cuatro).l,a0\n    lea ($00FF1000).l,a1\n    move.w #31,d7\n"
    "C1:\n    move.l (a0)+,(a1)+\n    dbf d7,C1\n"
    "    move.w #$9340,(a6)\n    move.w #$9400,(a6)\n    move.w #$9500,(a6)\n    move.w #$9688,(a6)\n    move.w #$977F,(a6)\n"
    "    move.l #$40400080,(a6)\n"
    /* 3: la compresion del juego: pares (veces, byte) hasta un 0; a la RAM ($FF2000) y por el puerto de datos a la VRAM $0100 */
    "    lea (Rle).l,a0\n    lea ($00FF2000).l,a1\n"
    "R1:\n    moveq #0,d0\n    move.b (a0)+,d0\n    beq.s R3\n    move.b (a0)+,d1\n    subq.w #1,d0\n"
    "R2:\n    move.b d1,(a1)+\n    dbf d0,R2\n    bra.s R1\n"
    "R3:\n    move.l #$41000000,(a6)\n    lea ($00FF2000).l,a1\n    move.w #127,d7\n"
    "C2:\n    move.w (a1)+,($00C00000).l\n    dbf d7,C2\n"
    "    move.l #$C0000000,(a6)\n    lea (Paleta).l,a1\n    moveq #15,d7\n"
    "Pal:\n    move.w (a1)+,($00C00000).l\n    dbf d7,Pal\n"
    "    move.l #$40000003,(a6)\n    moveq #1,d0\n    move.w #15,d7\n"
    "Mapa:\n    move.w d0,($00C00000).l\n    addq.w #1,d0\n    dbf d7,Mapa\n"
    "    move.w #$8144,(a6)\n"
    "Bucle:\n    move.w (a6),d0\n    btst.l #3,d0\n    beq.s Bucle\n"
    "Espera:\n    move.w (a6),d0\n    btst.l #3,d0\n    bne.s Espera\n"
    "    bra.s Bucle\n"
    "Paleta:\n    dc.w $0000,$0EEE,$0CCC,$0AAA,$0888,$0E00,$0C00,$0A00,$0800,$00E0,$00C0,$00A0,$0E0E,$0EE0,$00EE,$0444\n";

int main(void)
{
    static uint8_t solo[32], cuatro[128], ocho[256], rle[600];
    dibuja(solo, 1, 5); dibuja(cuatro, 4, 40);
    for (int k = 0; k < 8; k++) for (int i = 0; i < 32; i++) ocho[k * 32 + i] = (uint8_t)((i / 3 + k) % 5 == 0 ? 0x12 + k : 0x30 + (i % 4) * 0x11);
    uint32_t nrle = 0;
    for (uint32_t i = 0; i < sizeof ocho; ) { uint32_t j = i; while (j < sizeof ocho && j - i < 255 && ocho[j] == ocho[i]) j++; rle[nrle++] = (uint8_t)(j - i); rle[nrle++] = ocho[i]; i = j; }
    rle[nrle++] = 0;
    /* el tile suelto va lejos de todo (la DMA necesita saber donde: se monta dos veces) */
    const uint32_t SOLO = 0x8000;
    static char fuente[200000];
    snprintf(fuente, sizeof fuente, CODIGO, (SOLO >> 1) & 0xFF, (SOLO >> 9) & 0xFF, (SOLO >> 17) & 0x7F);
    lineas(fuente, sizeof fuente, "Cuatro", cuatro, sizeof cuatro);
    { size_t q = strlen(fuente); snprintf(fuente + q, sizeof fuente - q, "    ds $400, $00\n"); }
    lineas(fuente, sizeof fuente, "Rle", rle, nrle);
    { size_t q = strlen(fuente); snprintf(fuente + q, sizeof fuente - q, "    rom $%06X\n    org $%06X\n", SOLO, SOLO); }
    lineas(fuente, sizeof fuente, "Solo", solo, sizeof solo);
    es_escribe(0, "prueba.asm", (const uint8_t *)fuente, (uint32_t)strlen(fuente));
    static uint8_t rom[0x20000]; static uint8_t escrito[0x20000 / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_68K; e.big = 1; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    { static const char CAB[] = "SEGA MEGA DRIVE (C)SOMA 2026.DECORIGEN                  ";
      memcpy(rom + 0x100, CAB, 16); memcpy(rom + 0x110, CAB + 16, 16); memcpy(rom + 0x120, CAB + 32, 24); memcpy(rom + 0x150, CAB + 32, 24);
      memcpy(rom + 0x180, "GM 00000896-00", 14);
      rom[0x1A0] = 0; rom[0x1A1] = 0; rom[0x1A2] = 0; rom[0x1A3] = 0; rom[0x1A4] = 0; rom[0x1A5] = 0x01; rom[0x1A6] = 0xFF; rom[0x1A7] = 0xFF;
      rom[0x1A8] = 0; rom[0x1A9] = 0xFF; rom[0x1AA] = 0; rom[0x1AB] = 0; rom[0x1AC] = 0; rom[0x1AD] = 0xFF; rom[0x1AE] = 0xFF; rom[0x1AF] = 0xFF;
      rom[0x1F0] = 'J'; rom[0x1F1] = 'U'; rom[0x1F2] = 'E';
      deco_md_sumas(rom, sizeof rom); }
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    uint32_t o_solo = dondeest(rom, sizeof rom, solo, 32), o_cuatro = dondeest(rom, sizeof rom, cuatro, 128), o_rle = dondeest(rom, sizeof rom, rle, nrle);
    CHECK(o_solo == SOLO && o_cuatro < sizeof rom && o_rle < sizeof rom);
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_MD, rom, sizeof rom, "Origen", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    CHECK(!x && r.identica);
    if (getenv("DECO_VER")) { printf("%s\n%s\n", texto("juego.txt"), texto("tiles/origen.txt")); for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "tiles/")) printf("archivo %s (%u)\n", A[i].ruta, A[i].n); }
    const char *j = texto("juego.txt");
    /* el suelto: su region y la cuenta de los encontrados solo por el rastreo */
    char p[64]; snprintf(p, sizeof p, "tiles/rom_%06X.png", SOLO);
    CHECK(busca(p) >= 0);
    { const char *q = strstr(j, "tiles tal cual en la ROM ("); int nuevos = q ? atoi(q + 26) : -1; int tal = -1;
      const char *q2 = strstr(j, "rastreado desde la ROM): "); if (q2) tal = atoi(q2 + 25);
      CHECK(nuevos >= 1); CHECK(tal >= 5); }
    /* los cuatro, por la RAM: tal cual (su region) */
    snprintf(p, sizeof p, "tiles/rom_%06X.png", o_cuatro);
    CHECK(busca(p) >= 0);
    /* los ocho: un trozo desconocido donde esta la compresion */
    const char *og = texto("tiles/origen.txt");
    { const char *q = strstr(og, "comprimido_desconocido $"); unsigned lo = 0, hi = 0, tj = 0;
      CHECK(q && sscanf(q, "comprimido_desconocido $%x $%x %u", &lo, &hi, &tj) == 3);
      CHECK(lo >= o_rle && hi <= o_rle + nrle + 1 && hi > lo && tj == 8);
      if (getenv("DECO_VER")) printf("   rle en $%06X-$%06X: trozo $%06X-$%06X, %u tiles\n", o_rle, o_rle + nrle, lo, hi, tj); }
    CHECK(strstr(j, "8 de 1 trozos con una compresi") != 0);
    CHECK(strstr(j, "la ROM: ") != 0);
    /* la misma ROM */
    struct deco_res q; char e2[256] = "";
    int y = deco_rehace(&ES, &q, e2, sizeof e2);
    if (y) printf("   rehace: %d %s\n", y, e2);
    CHECK(!y && q.identica && q.rom_hecha && !memcmp(q.rom_hecha, rom, sizeof rom));
    deco_res_libera(&q); deco_res_libera(&r);
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_896] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
