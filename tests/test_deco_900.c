/* SOMA_900_DECO_PERSONAJES: una hoja por personaje con todos sus cuadros. Un cartucho con un personaje (un sprite) que cruza la
 * pantalla con una animacion de 3 cuadros (3 tiles de la ROM: 1, 2, 3, 2...). Se comprueba:
 *  - que sale personajes/personaje_001.png con exactamente esos 3 cuadros, juego.txt lo cuenta y vistas.txt lleva la hoja;
 *  - que sin tocar nada sale la misma ROM;
 *  - que un pixel cambiado en la hoja (en el segundo cuadro) cambia justo ese tile en la ROM, y nada mas. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "deco.h"
#include "deco_int.h"
#include "png_enc.h"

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
    /* los 3 tiles del personaje, tal cual de la ROM a la VRAM $0020 (tiles 1, 2 y 3) */
    "    move.l #$40200000,(a6)\n    lea (Tejas).l,a0\n    move.w #47,d7\n"
    "T1:\n    move.w (a0)+,($00C00000).l\n    dbf d7,T1\n"
    "    move.l #$C0000000,(a6)\n    lea (Paleta).l,a1\n    moveq #15,d7\n"
    "Pal:\n    move.w (a1)+,($00C00000).l\n    dbf d7,Pal\n"
    "    move.w #$8144,(a6)\n    moveq #0,d3\n"
    "Bucle:\n    move.w (a6),d0\n    btst.l #3,d0\n    beq.s Bucle\n"
    "Espera:\n    move.w (a6),d0\n    btst.l #3,d0\n    bne.s Espera\n"
    /* el sprite 0 de la tabla ($F800): y fija, x que avanza, el tile de la animacion cada 8 cuadros */
    "    addq.w #1,d3\n    move.l #$78000003,(a6)\n"
    "    move.w #$00C0,($00C00000).l\n    move.w #$0000,($00C00000).l\n"
    "    move.w d3,d4\n    lsr.w #3,d4\n    and.w #3,d4\n    add.w d4,d4\n    lea (Cuadros).l,a0\n    move.w 0(a0,d4.w),($00C00000).l\n"
    "    move.w d3,d4\n    and.w #$FF,d4\n    add.w #$80,d4\n    move.w d4,($00C00000).l\n"
    "    bra.s Bucle\n"
    "Cuadros:\n    dc.w $0001,$0002,$0003,$0002\n"
    "Paleta:\n    dc.w $0000,$0EEE,$0CCC,$0AAA,$0888,$0E00,$0C00,$0A00,$0800,$00E0,$00C0,$00A0,$0E0E,$0EE0,$00EE,$0444\n";

static void cuadro(uint8_t *d, int k)
{
    uint8_t idx[64];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        int dentro = x >= 1 && x <= 6 && y >= 1 && y <= 6;
        idx[y * 8 + x] = (uint8_t)(!dentro ? 0 : (x == 2 + k || y == 3 + (k & 1)) ? 5 + k * 2 : 1 + (x + y + k) % 4);
    }
    teja_pon(TEJA_4BPP, idx, d);
}
static void monta(uint8_t *rom, const char *fuente)
{
    static uint8_t escrito[0x20000 / 8 + 1];
    es_escribe(0, "prueba.asm", (const uint8_t *)fuente, (uint32_t)strlen(fuente));
    struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_68K; e.big = 1; e.rom = rom; e.escrito = escrito; e.rom_tam = 0x20000;
    memset(rom, 0xFF, 0x20000); memset(escrito, 0, sizeof escrito);
    const char *ar[1] = { "prueba.asm" };
    int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
    CHECK(!r); e.escrito = 0; ens_libera(&e);
    static const char CAB[] = "SEGA MEGA DRIVE (C)SOMA 2026.DECPERSONAJES              ";
    memcpy(rom + 0x100, CAB, 16); memcpy(rom + 0x110, CAB + 16, 16); memcpy(rom + 0x120, CAB + 32, 24); memcpy(rom + 0x150, CAB + 32, 24);
    memcpy(rom + 0x180, "GM 00000900-00", 14);
    rom[0x1A0] = 0; rom[0x1A1] = 0; rom[0x1A2] = 0; rom[0x1A3] = 0; rom[0x1A4] = 0; rom[0x1A5] = 0x01; rom[0x1A6] = 0xFF; rom[0x1A7] = 0xFF;
    rom[0x1A8] = 0; rom[0x1A9] = 0xFF; rom[0x1AA] = 0; rom[0x1AB] = 0; rom[0x1AC] = 0; rom[0x1AD] = 0xFF; rom[0x1AE] = 0xFF; rom[0x1AF] = 0xFF;
    rom[0x1F0] = 'J'; rom[0x1F1] = 'U'; rom[0x1F2] = 'E';
    deco_md_sumas(rom, 0x20000);
}

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    static uint8_t tejas[96];
    for (int k = 0; k < 3; k++) cuadro(tejas + k * 32, k);
    static char fuente[200000];
    snprintf(fuente, sizeof fuente, "%s", CODIGO);
    lineas(fuente, sizeof fuente, "Tejas", tejas, sizeof tejas);
    static uint8_t rom[0x20000];
    monta(rom, fuente);
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    uint32_t ot = dondeest(rom, sizeof rom, tejas, sizeof tejas);
    CHECK(ot < sizeof rom);
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_MD, rom, sizeof rom, "Personajes", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    CHECK(!x && r.identica);
    const char *j = texto("juego.txt");
    if (getenv("DECO_VER")) printf("%s\n%s\n", j, texto("personajes/personajes.txt"));
    CHECK(strstr(j, "personajes: 1 con 3 cuadros") != 0);
    const char *hoja = "personajes/personaje_001.png";
    CHECK(busca(hoja) >= 0);
    CHECK(strstr(texto("vistas.txt"), "vista \"personajes/personaje_001.png\" 4bpp") != 0);
    /* los 3 cuadros, cada uno su tile, en la hoja (de 3 en una fila, cada uno en su celda de 12x12) */
    uint32_t w = 0, h = 0; const char *pe = 0; int ih = busca(hoja);
    uint32_t *px = ih >= 0 ? deco_png_lee(A[ih].d, A[ih].n, &w, &h, &pe) : 0;
    CHECK(px && w == 36 && h == 12);
    /* sin tocar nada: la misma ROM */
    struct deco_res q; char e2[256] = "";
    int y = deco_rehace(&ES, &q, e2, sizeof e2);
    if (y) printf("   rehace: %d %s\n", y, e2);
    CHECK(!y && q.identica && q.rom_hecha && !memcmp(q.rom_hecha, rom, sizeof rom));
    deco_res_libera(&q);
    if (px && w == 36 && h == 12) {
        /* en el segundo cuadro de la hoja, el pixel (3,1) de su tile pasa a otro color de la paleta (el 9) */
        int cel = -1, tt = -1;
        /* que tile es el segundo cuadro de la hoja: se lee de la hoja y se busca entre los tres */
        uint32_t paleta[16]; static const uint16_t P[16] = { 0x0000,0x0EEE,0x0CCC,0x0AAA,0x0888,0x0E00,0x0C00,0x0A00,0x0800,0x00E0,0x00C0,0x00A0,0x0E0E,0x0EE0,0x00EE,0x0444 };
        for (int z = 0; z < 16; z++) { uint32_t rr = (P[z] >> 1 & 7) * 36, gg = (P[z] >> 5 & 7) * 36, bb = (P[z] >> 9 & 7) * 36; paleta[z] = 0xFF000000u | rr << 16 | gg << 8 | bb; }
        uint8_t idx[64]; for (int yy = 0; yy < 8; yy++) for (int xx = 0; xx < 8; xx++) { uint32_t c = px[(2 + yy) * w + 12 + 2 + xx]; int k = 0; for (; k < 16; k++) if (paleta[k] == c) break; idx[yy * 8 + xx] = (uint8_t)(k == 16 ? 0 : k); }
        uint8_t tb[32]; teja_pon(TEJA_4BPP, idx, tb);
        for (int k = 0; k < 3; k++) if (!memcmp(tb, tejas + k * 32, 32)) tt = k;
        CHECK(tt >= 0); cel = tt;
        px[(2 + 1) * w + 12 + 2 + 3] = paleta[9];
        uint32_t cap = w * h * 4 + 4096; uint8_t *png = malloc(cap); void *wk = malloc(png_work_size((int)w, (int)h));
        uint32_t npng = (uint32_t)png_encode_rgb(px, (int)w, (int)h, png, cap, wk); free(wk);
        CHECK(npng > 0);
        free(A[ih].d); A[ih].d = png; A[ih].n = npng;
        struct deco_res q2; char e3[256] = "";
        int z = deco_rehace(&ES, &q2, e3, sizeof e3);
        if (z) printf("   rehace con la hoja cambiada: %d %s\n", z, e3);
        CHECK(!z && q2.rom_hecha);
        if (!z && q2.rom_hecha && cel >= 0) {
            uint8_t esp[32]; memcpy(esp, tejas + cel * 32, 32);
            uint8_t ix2[64]; for (int q3 = 0; q3 < 32; q3++) { ix2[q3 * 2] = esp[q3] >> 4; ix2[q3 * 2 + 1] = esp[q3] & 15; }
            ix2[1 * 8 + 3] = 9; teja_pon(TEJA_4BPP, ix2, esp);
            CHECK(!memcmp(q2.rom_hecha + ot + (uint32_t)cel * 32, esp, 32));
            int fuera = 0; for (uint32_t i = 0; i < sizeof rom; i++) if ((i < ot + (uint32_t)cel * 32 || i >= ot + (uint32_t)cel * 32 + 32) && i != 0x18E && i != 0x18F && q2.rom_hecha[i] != rom[i]) fuera++;
            CHECK(fuera == 0);
        }
        deco_res_libera(&q2);
    }
    free(px);
    deco_res_libera(&r);
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_900] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
