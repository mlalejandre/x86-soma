/* SOMA_899_DECO_SLZ: un juego con graficos en SLZ (la compresion de los juegos de Sik): el Deconstructor reconoce el formato (lo que
 * da su descompresor es lo mismo que da la rutina del juego) y un dibujo cambiado se vuelve a comprimir al montar. Un cartucho con su
 * propio descompresor SLZ (escrito aqui, en 68000) y una tabla de dos trozos comprimidos con md_slz_hace. Se comprueba:
 *  - que los dos salen como SLZ (", slz, " en el codigo) y juego.txt dice que se pueden cambiar; sin cambios, la misma ROM;
 *  - que con el dibujo del primero cambiado (el que se ve al jugar), la ROM nueva lo lleva comprimido en su sitio y el resto igual, y
 *    que al deconstruirla de nuevo lo que el juego pone en pantalla, con SU descompresor, es el dibujo nuevo;
 *  - que un dibujo que no cabe da el aviso. */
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
    "    lea ($00C00004).l,a4\n"
    "    move.w #$8004,(a4)\n    move.w #$8154,(a4)\n    move.w #$8230,(a4)\n    move.w #$8407,(a4)\n    move.w #$857C,(a4)\n"
    "    move.w #$8D3F,(a4)\n    move.w #$8F02,(a4)\n    move.w #$9000,(a4)\n"
    "    lea (Tabla).l,a2\n    movea.l (a2),a6\n    lea ($00FF2000).l,a5\n    bsr.w Slz\n"
    "    move.l #$41000000,(a4)\n    lea ($00FF2000).l,a1\n    move.w #127,d7\n"
    "C2:\n    move.w (a1)+,($00C00000).l\n    dbf d7,C2\n"
    "    move.l #$C0000000,(a4)\n    lea (Paleta).l,a1\n    moveq #15,d7\n"
    "Pal:\n    move.w (a1)+,($00C00000).l\n    dbf d7,Pal\n"
    "    move.l #$40000003,(a4)\n    moveq #8,d0\n    move.w #15,d7\n"
    "Mapa:\n    move.w d0,($00C00000).l\n    addq.w #1,d0\n    dbf d7,Mapa\n"
    "    move.w #$8144,(a4)\n"
    "Bucle:\n    move.w (a4),d0\n    btst.l #3,d0\n    beq.s Bucle\n"
    "Espera:\n    move.w (a4),d0\n    btst.l #3,d0\n    bne.s Espera\n"
    "    bra.s Bucle\n"
    /* SLZ: de (a6) a (a5) */
    "Slz:\n    moveq #0,d7\n    move.b (a6)+,d7\n    lsl.w #8,d7\n    move.b (a6)+,d7\n    moveq #1,d6\n"
    "SzBucle:\n    tst.w d7\n    beq.s SzFin\n    subq.w #1,d6\n    bne.s SzTok\n    move.b (a6)+,d5\n    moveq #8,d6\n"
    "SzTok:\n    add.b d5,d5\n    bcc.s SzLit\n"
    "    moveq #0,d3\n    move.b (a6)+,d3\n    lsl.w #8,d3\n    move.b (a6)+,d3\n    move.w d3,d4\n    lsr.w #4,d3\n    and.w #$0F,d4\n"
    "    addq.w #3,d3\n    neg.w d3\n    sub.w d4,d7\n    subq.w #3,d7\n    addq.w #2,d4\n"
    "SzCopia:\n    move.b 0(a5,d3.w),(a5)+\n    dbf d4,SzCopia\n    bra.s SzBucle\n"
    "SzLit:\n    move.b (a6)+,(a5)+\n    subq.w #1,d7\n    bra.s SzBucle\n"
    "SzFin:\n    rts\n"
    "Paleta:\n    dc.w $0000,$0EEE,$0CCC,$0AAA,$0888,$0E00,$0C00,$0A00,$0800,$00E0,$00C0,$00A0,$0E0E,$0EE0,$00EE,$0444\n"
    "Tabla:\n    dc.l Slz0, Slz1\n";

static void dibujo(uint8_t *d, int k)
{
    uint8_t idx[64];
    for (int t = 0; t < 8; t++) {
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)(y < 3 + k ? 1 + (uint32_t)(k * 4 + t) % 14 : (x + y + t) % 3 == 0 ? 15 : 2 + (uint32_t)k);
        teja_pon(TEJA_4BPP, idx, d + t * 32);
    }
}
static uint8_t *tejas_png(const char *ruta, uint32_t nt)
{
    int i = busca(ruta); if (i < 0) return 0;
    uint32_t w = 0, h = 0; const char *pe = 0; uint32_t *px = deco_png_lee(A[i].d, A[i].n, &w, &h, &pe);
    if (!px) return 0;
    uint32_t col[16]; for (int z = 0; z < 16; z++) { uint32_t g = (uint32_t)(255 - z * 255 / 15); col[z] = 0xFF000000u | g << 16 | g << 8 | g; }
    uint8_t *t = malloc(nt * 32); uint32_t pf = w / 8;
    for (uint32_t q = 0; q < nt; q++) { uint8_t idx[64]; uint32_t x0 = (q % pf) * 8, y0 = (q / pf) * 8;
        for (uint32_t y = 0; y < 8; y++) for (uint32_t x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)color_cerca(px[(y0 + y) * w + x0 + x], col, 16);
        teja_pon(TEJA_4BPP, idx, t + q * 32); }
    free(px);
    return t;
}
static void copia_archivo(const char *de, const char *a) { int i = busca(de), j = busca(a); if (i < 0 || j < 0) return; free(A[j].d); A[j].d = malloc(A[i].n); memcpy(A[j].d, A[i].d, A[i].n); A[j].n = A[i].n; }
static void monta(uint8_t *rom, const char *fuente)
{
    static uint8_t escrito[0x20000 / 8 + 1];
    es_escribe(0, "prueba.asm", (const uint8_t *)fuente, (uint32_t)strlen(fuente));
    struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_68K; e.big = 1; e.rom = rom; e.escrito = escrito; e.rom_tam = 0x20000;
    memset(rom, 0xFF, 0x20000); memset(escrito, 0, sizeof escrito);
    const char *ar[1] = { "prueba.asm" };
    int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
    CHECK(!r); e.escrito = 0; ens_libera(&e);
    static const char CAB[] = "SEGA MEGA DRIVE (C)SOMA 2026.DECSLZ                     ";
    memcpy(rom + 0x100, CAB, 16); memcpy(rom + 0x110, CAB + 16, 16); memcpy(rom + 0x120, CAB + 32, 24); memcpy(rom + 0x150, CAB + 32, 24);
    memcpy(rom + 0x180, "GM 00000899-00", 14);
    rom[0x1A0] = 0; rom[0x1A1] = 0; rom[0x1A2] = 0; rom[0x1A3] = 0; rom[0x1A4] = 0; rom[0x1A5] = 0x01; rom[0x1A6] = 0xFF; rom[0x1A7] = 0xFF;
    rom[0x1A8] = 0; rom[0x1A9] = 0xFF; rom[0x1AA] = 0; rom[0x1AB] = 0; rom[0x1AC] = 0; rom[0x1AD] = 0xFF; rom[0x1AE] = 0xFF; rom[0x1AF] = 0xFF;
    rom[0x1F0] = 'J'; rom[0x1F1] = 'U'; rom[0x1F2] = 'E';
    deco_md_sumas(rom, 0x20000);
}
static void vacia(void) { for (int i = 0; i < nA; i++) free(A[i].d); nA = 0; }

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    static uint8_t dib[3][256], comp[2][1024]; int nc[2];
    for (int k = 0; k < 3; k++) dibujo(dib[k], k);
    for (int k = 0; k < 2; k++) { nc[k] = md_slz_hace(dib[k], 256, comp[k], sizeof comp[k]); CHECK(nc[k] > 2 && nc[k] < 256); }
    static char fuente[200000];
    snprintf(fuente, sizeof fuente, "%s", CODIGO);
    lineas(fuente, sizeof fuente, "Slz0", comp[0], (uint32_t)nc[0]);
    { size_t q = strlen(fuente); snprintf(fuente + q, sizeof fuente - q, "    ds $200, $00\n"); }
    lineas(fuente, sizeof fuente, "Slz1", comp[1], (uint32_t)nc[1]);
    static uint8_t rom[0x20000];
    monta(rom, fuente);
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    uint32_t o[2]; for (int k = 0; k < 2; k++) { o[k] = dondeest(rom, sizeof rom, comp[k], (uint32_t)nc[k]); CHECK(o[k] < sizeof rom); }
    vacia();
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_MD, rom, sizeof rom, "Slz", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    CHECK(!x && r.identica);
    const char *j = texto("juego.txt"), *asmt = texto("codigo/rom_00.asm");
    if (getenv("DECO_VER")) printf("%s\n", j);
    CHECK(strstr(j, "2 son SLZ: se pueden cambiar") != 0);
    char p[2][64]; for (int k = 0; k < 2; k++) { snprintf(p[k], sizeof p[k], "tiles/juego_%06X.png", o[k]); CHECK(busca(p[k]) >= 0); }
    { char l[96]; snprintf(l, sizeof l, "\"%s\", slz, %d, 8, ", p[0], nc[0]); CHECK(strstr(asmt, l) != 0); }
    /* sin cambios: la misma ROM */
    struct deco_res q; char e2[256] = "";
    int y = deco_rehace(&ES, &q, e2, sizeof e2);
    if (y) printf("   rehace: %d %s\n", y, e2);
    CHECK(!y && q.identica && q.rom_hecha && !memcmp(q.rom_hecha, rom, sizeof rom));
    deco_res_libera(&q);
    /* el primero (el que se ve) con el dibujo del segundo: se vuelve a comprimir en su sitio */
    copia_archivo(p[1], p[0]);
    struct deco_res q2; char e3[256] = "";
    int z = deco_rehace(&ES, &q2, e3, sizeof e3);
    if (z) printf("   rehace con el dibujo cambiado: %d %s\n", z, e3);
    CHECK(!z && q2.rom_hecha);
    static uint8_t rom2[0x20000];
    if (!z && q2.rom_hecha) {
        memcpy(rom2, q2.rom_hecha, sizeof rom2);
        uint8_t sal[512]; uint32_t u = 0; int k = md_slz_lee(rom2 + o[0], (uint32_t)nc[0], sal, sizeof sal, &u);
        CHECK(k == 256 && !memcmp(sal, dib[1], 256) && u <= (uint32_t)nc[0]);
        int fuera = 0; for (uint32_t i = 0; i < sizeof rom; i++) if ((i < o[0] || i >= o[0] + (uint32_t)nc[0]) && i != 0x18E && i != 0x18F && rom2[i] != rom[i]) fuera++;
        CHECK(fuera == 0);
        /* SOMA_901_DECO_IPS: y el mod como parche: original.bin es la ROM de antes y mod.ips, aplicado a ella, da la nueva */
        { int io = busca("original.bin"), ip = busca("mod.ips"); static uint8_t c[0x20000 + 64];
          CHECK(io >= 0 && A[io].n == sizeof rom && !memcmp(A[io].d, rom, sizeof rom));
          CHECK(ip >= 0 && q2.ips_tam == A[ip].n && deco_ips_aplica(rom, sizeof rom, A[ip].d, A[ip].n, c, sizeof c) == (int)sizeof rom && !memcmp(c, rom2, sizeof rom)); }
    }
    deco_res_libera(&q2);
    /* y el juego, con su descompresor, pone en pantalla el dibujo nuevo */
    vacia();
    struct deco_res r2; char e4[256] = "";
    int w = deco_deshace(DECO_MD, rom2, sizeof rom2, "Slz2", 0, &ES, &r2, e4, sizeof e4);
    CHECK(!w);
    { uint8_t *t = tejas_png(p[0], 8); CHECK(t && !memcmp(t, dib[1], 256)); free(t); }
    deco_res_libera(&r2);
    /* un dibujo que no cabe: ruido en el sitio del primero */
    {   uint8_t ruido[256]; uint32_t s = 12345; for (int i = 0; i < 256; i++) { s = s * 1103515245u + 12345u; ruido[i] = (uint8_t)(s >> 16); }
        uint32_t w2, h2;
        uint32_t gris[16]; for (int z2 = 0; z2 < 16; z2++) { uint32_t g = (uint32_t)(255 - z2 * 255 / 15); gris[z2] = 0xFF000000u | g << 16 | g << 8 | g; }
        uint32_t *px = hoja_hace(TEJA_4BPP, ruido, 8, gris, &w2, &h2);
        uint32_t cap = w2 * h2 * 4 + 4096; uint8_t *png = malloc(cap); void *wk = malloc(png_work_size((int)w2, (int)h2));
        uint32_t npng = px ? (uint32_t)png_encode_rgb(px, (int)w2, (int)h2, png, cap, wk) : 0; free(wk);
        CHECK(npng > 0);
        int i = busca(p[0]); if (i >= 0 && png) { free(A[i].d); A[i].d = png; A[i].n = npng; }
        free(px);
        struct deco_res q3; char e5[256] = "";
        int v = deco_rehace(&ES, &q3, e5, sizeof e5);
        if (getenv("DECO_VER")) printf("   no cabe: %d %s\n", v, e5);
        CHECK(v != 0 && strstr(e5, "solo caben") != 0);
        deco_res_libera(&q3);
    }
    deco_res_libera(&r);
    vacia();
    printf("[deco_899] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
