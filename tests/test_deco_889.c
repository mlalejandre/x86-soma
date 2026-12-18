/* SOMA_889_DECO_MD_COMPRIMIDOS: los graficos comprimidos de la Mega Drive en el Deconstructor, en el anfitrion. Un cartucho de prueba
 * (128 KB) que guarda sus dibujos como Sonic: dos trozos con Nemesis (uno normal y otro con cada fila en XOR con la anterior) y uno
 * con Kosinski que el juego descomprime al arrancar (con su propio descompresor de 68000) y pone en pantalla. Ademas, un trozo con
 * Kosinski que no son dibujos (una tabla de numeros seguidos): no tiene que salir como grafico. El primer Nemesis empieza al final
 * de los primeros 64 KB y acaba en los siguientes (en dos archivos de codigo).
 * Se comprueba que los tres salen descomprimidos (tiles/nem_*.png y tiles/kos_*.png, iguales al dibujo de verdad), que los tiles que
 * se vieron en pantalla ya no faltan (no_en_rom.png), que la carpeta da la misma ROM, que un dibujo editado se vuelve a comprimir
 * (y la ROM nueva lo trae) y que uno que ya no cabe da un error claro. Tambien que los compresores y descompresores se entienden. */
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

/* dibujos de prueba: manchas de pocos colores, como los de un juego */
static void dibuja(uint8_t *t, uint32_t n, uint32_t semilla)
{
    for (uint32_t k = 0; k < n; k++) {
        uint8_t idx[64]; uint32_t s = semilla + k * 7;
        uint32_t cx = s % 8, cy = (s / 8) % 8, r2 = 4 + s % 9, a = 1 + s % 5, b = 6 + (s / 3) % 6, c = 11 + s % 4;
        for (uint32_t y = 0; y < 8; y++) for (uint32_t x = 0; x < 8; x++) {
            uint32_t dx = x > cx ? x - cx : cx - x, dy = y > cy ? y - cy : cy - y, d2 = dx * dx + dy * dy;
            idx[y * 8 + x] = (uint8_t)(d2 < r2 ? a : d2 < r2 + 6 ? b : (y + k) % 5 == 0 ? c : 0);
        }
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
static const char *const CODIGO =
    "    rom $000000\n    org $000000\n"
    "    dc.l $00FFFE00, Inicio\n    ds $F8, $00\n"
    "    ds $100, $20\n"
    "Inicio:\n"
    "    move.w #$2700,sr\n"
    "    lea ($00C00004).l,a6\n"
    "    move.w #$8004,(a6)\n    move.w #$8230,(a6)\n    move.w #$8407,(a6)\n    move.w #$857C,(a6)\n    move.w #$8D3F,(a6)\n    move.w #$8F02,(a6)\n    move.w #$9000,(a6)\n"
    "    lea (KosArte).l,a0\n    lea ($00FF2000).l,a1\n    jsr (KosDec).l\n"      /* lo descomprime en la RAM */
    "    move.l #$40000000,(a6)\n"                                       /* y lo pasa a la VRAM, desde 0 */
    "    lea ($00FF2000).l,a1\n    move.w #%u,d7\n"
    "Copia:\n    move.w (a1)+,($00C00000).l\n    dbf d7,Copia\n"
    "    move.l #$C0000000,(a6)\n    lea (Paleta).l,a1\n    moveq #15,d7\n"
    "Pal:\n    move.w (a1)+,($00C00000).l\n    dbf d7,Pal\n"
    "    move.l #$40000003,(a6)\n    moveq #0,d0\n    move.w #%u,d7\n"   /* el plano A ($C000): los tiles uno tras otro */
    "Mapa:\n    move.w d0,($00C00000).l\n    addq.w #1,d0\n    dbf d7,Mapa\n"
    "    move.w #$8144,(a6)\n"
    "Bucle:\n    move.w (a6),d0\n    btst.l #3,d0\n    beq.s Bucle\n"
    "Espera:\n    move.w (a6),d0\n    btst.l #3,d0\n    bne.s Espera\n"
    "    bra.s Bucle\n"
    /* Kosinski: a0 lo comprimido, a1 donde va */
    "KosDec:\n    bsr.w KLee\n"
    "KBucle:\n    bsr.w KBit\n    tst.b d0\n    beq.s KCopia\n    move.b (a0)+,(a1)+\n    bra.s KBucle\n"
    "KCopia:\n    bsr.w KBit\n    tst.b d0\n    bne.s KLarga\n"
    "    bsr.w KBit\n    move.b d0,d3\n    add.b d3,d3\n    bsr.w KBit\n    or.b d0,d3\n    andi.w #3,d3\n    addq.w #1,d3\n"
    "    moveq #-1,d2\n    move.b (a0)+,d2\n    bra.s KCopiaBucle\n"
    "KLarga:\n    moveq #0,d0\n    move.b (a0)+,d0\n    moveq #0,d1\n    move.b (a0)+,d1\n"
    "    move.w d1,d2\n    andi.w #$F8,d2\n    lsl.w #5,d2\n    or.w d0,d2\n    subi.w #$2000,d2\n    ext.l d2\n"
    "    andi.w #7,d1\n    beq.s KExt\n    move.w d1,d3\n    addq.w #1,d3\n    bra.s KCopiaBucle\n"
    "KExt:\n    moveq #0,d3\n    move.b (a0)+,d3\n    beq.s KFin\n    cmpi.b #1,d3\n    beq.s KBucle\n"
    "KCopiaBucle:\n    movea.l a1,a2\n    adda.l d2,a2\n    move.b (a2),d0\n    move.b d0,(a1)+\n    dbf d3,KCopiaBucle\n    bra.s KBucle\n"
    "KFin:\n    rts\n"
    "KLee:\n    moveq #0,d5\n    move.b (a0)+,d5\n    moveq #0,d1\n    move.b (a0)+,d1\n    lsl.w #8,d1\n    or.w d1,d5\n    moveq #16,d4\n    rts\n"
    "KBit:\n    moveq #0,d0\n    lsr.w #1,d5\n    roxl.b #1,d0\n    subq.w #1,d4\n    bne.s KBitFin\n    bsr.s KLee\n"
    "KBitFin:\n    rts\n"
    "Paleta:\n    dc.w $0000,$0EEE,$0CCC,$0AAA,$0888,$0E00,$0C00,$0A00,$0800,$00E0,$00C0,$00A0,$0E0E,$0EE0,$00EE,$0444\n";

#define T_NEM1 96
#define T_NEM2 80
#define T_KOS  64
static int tejas_de_png(const char *ruta, uint8_t *t, uint32_t n)
{
    int k = busca(ruta); if (k < 0) return -1;
    uint32_t w, h; const char *pe = 0; uint32_t *px = deco_png_lee(A[k].d, A[k].n, &w, &h, &pe);
    if (!px) return -1;
    uint32_t col[16]; for (int i = 0; i < 16; i++) { uint32_t g = (uint32_t)(255 - i * 255 / 15); col[i] = 0xFF000000u | g << 16 | g << 8 | g; }
    for (uint32_t q = 0; q < n; q++) { uint8_t idx[64]; uint32_t x0 = (q % (w / 8)) * 8, y0 = (q / (w / 8)) * 8;
        for (uint32_t y = 0; y < 8; y++) for (uint32_t x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)color_cerca(px[(y0 + y) * w + x0 + x], col, 16);
        teja_pon(TEJA_4BPP, idx, t + q * 32); }
    free(px); return 0;
}
static void pon_png(const char *ruta, const uint8_t *t, uint32_t n)
{
    uint32_t col[16]; for (int i = 0; i < 16; i++) { uint32_t g = (uint32_t)(255 - i * 255 / 15); col[i] = 0xFF000000u | g << 16 | g << 8 | g; }
    uint32_t w, h; uint32_t *px = hoja_hace(TEJA_4BPP, t, n, col, &w, &h); uint32_t bn = 0; uint8_t *d = deco_png_hace(px, w, h, &bn);
    es_escribe(0, ruta, d, bn); free(d); free(px);
}
static uint32_t dondeest(const uint8_t *rom, uint32_t n, const uint8_t *b, uint32_t bn)
{
    for (uint32_t i = 0; i + bn <= n; i++) if (!memcmp(rom + i, b, bn)) return i;
    return 0xFFFFFFFFu;
}
int main(void)
{
    static uint8_t nem1[T_NEM1 * 32], nem2[T_NEM2 * 32], kos[T_KOS * 32], datos[2048], z[65536], z2[65536];
    dibuja(nem1, T_NEM1, 3); dibuja(kos, T_KOS, 1000);
    for (uint32_t k = 0; k < T_NEM2; k++) {                              /* con filas parecidas: el XOR comprime mejor */
        uint8_t idx[64]; for (uint32_t y = 0; y < 8; y++) for (uint32_t x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)((x + k) % 3 == 0 ? 2 + k % 3 : x < 2 + y % 3 ? 9 : 0);
        teja_pon(TEJA_4BPP, idx, nem2 + k * 32);
    }
    for (uint32_t i = 0; i < sizeof datos / 2; i++) { datos[i * 2] = (uint8_t)(i >> 8); datos[i * 2 + 1] = (uint8_t)i; }
    /* los compresores y descompresores se entienden (y Nemesis elige XOR cuando conviene) */
    static uint8_t c1[8192], c2[8192], c3[8192], c4[8192]; uint32_t u;
    int n1 = md_nem_hace(nem1, T_NEM1, c1, sizeof c1), n2 = md_nem_hace(nem2, T_NEM2, c2, sizeof c2), n3 = md_kos_hace(kos, sizeof kos, c3, sizeof c3), n4 = md_kos_hace(datos, sizeof datos, c4, sizeof c4);
    CHECK(n1 > 0 && n1 < (int)sizeof nem1 && md_nem_lee(c1, (uint32_t)n1, z, sizeof z, &u, 1) == (int)sizeof nem1 && !memcmp(z, nem1, sizeof nem1) && u == (uint32_t)n1);
    CHECK(n2 > 0 && (c2[0] & 0x80) && md_nem_lee(c2, (uint32_t)n2, z, sizeof z, &u, 1) == (int)sizeof nem2 && !memcmp(z, nem2, sizeof nem2) && u == (uint32_t)n2);
    CHECK(n3 > 0 && md_kos_lee(c3, (uint32_t)n3, z, sizeof z, &u) == (int)sizeof kos && !memcmp(z, kos, sizeof kos) && u == (uint32_t)n3);
    CHECK(n4 > 0 && md_kos_lee(c4, (uint32_t)n4, z, sizeof z, &u) == (int)sizeof datos && !memcmp(z, datos, sizeof datos));
    if (getenv("DECO_VER")) printf("   nemesis %d y %d (xor %d), kosinski %d y %d\n", n1, n2, c2[0] >> 7, n3, n4);
    /* el cartucho */
    static char fuente[200000]; snprintf(fuente, sizeof fuente, CODIGO, (unsigned)sizeof kos / 2 - 1, T_KOS - 1);
    lineas(fuente, sizeof fuente, "Relleno1", (const uint8_t *)"\x4E\x71\x4E\x71\x4E\x75\x00\x00", 8);
    { size_t q = strlen(fuente); snprintf(fuente + q, sizeof fuente - q, "    rom $00FE00\n    org $00FE00\n"); }   /* el primero pasa de un archivo de 64 KB al siguiente */
    lineas(fuente, sizeof fuente, "NemArte1", c1, (uint32_t)n1);
    lineas(fuente, sizeof fuente, "KosDatos", c4, (uint32_t)n4);
    lineas(fuente, sizeof fuente, "KosArte", c3, (uint32_t)n3);
    lineas(fuente, sizeof fuente, "NemArte2", c2, (uint32_t)n2);
    es_escribe(0, "prueba.asm", (const uint8_t *)fuente, (uint32_t)strlen(fuente));
    static uint8_t rom[0x20000]; static uint8_t escrito[0x20000 / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_68K; e.big = 1; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    { static const char CAB[] = "SEGA MEGA DRIVE (C)SOMA 2026.DECCOMPRIMIDOS            ";
      memcpy(rom + 0x100, CAB, 16); memcpy(rom + 0x110, CAB + 16, 16); memcpy(rom + 0x120, CAB + 32, 24); memcpy(rom + 0x150, CAB + 32, 24);
      memcpy(rom + 0x180, "GM 00000889-00", 14);
      rom[0x1A0] = 0; rom[0x1A1] = 0; rom[0x1A2] = 0; rom[0x1A3] = 0; rom[0x1A4] = 0; rom[0x1A5] = 0x01; rom[0x1A6] = 0xFF; rom[0x1A7] = 0xFF;
      rom[0x1A8] = 0; rom[0x1A9] = 0xFF; rom[0x1AA] = 0; rom[0x1AB] = 0; rom[0x1AC] = 0; rom[0x1AD] = 0xFF; rom[0x1AE] = 0xFF; rom[0x1AF] = 0xFF;
      rom[0x1F0] = 'J'; rom[0x1F1] = 'U'; rom[0x1F2] = 'E';
      deco_md_sumas(rom, sizeof rom); }
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    uint32_t o1 = dondeest(rom, sizeof rom, c1, (uint32_t)n1), o2 = dondeest(rom, sizeof rom, c2, (uint32_t)n2), o3 = dondeest(rom, sizeof rom, c3, (uint32_t)n3), o4 = dondeest(rom, sizeof rom, c4, (uint32_t)n4);
    CHECK(o1 == 0xFE00 && o1 + (uint32_t)n1 > 0x10000 && o2 < sizeof rom && o2 < sizeof rom && o3 < sizeof rom && o4 < sizeof rom);
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_MD, rom, sizeof rom, "Comprimidos", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    CHECK(!x && r.identica);
    if (getenv("DECO_VER")) { printf("%s\n", texto("juego.txt")); for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "tiles/")) printf("archivo %s (%u)\n", A[i].ruta, A[i].n); }
    char p1[64], p2[64], p3[64], p4[64];
    snprintf(p1, sizeof p1, "tiles/nem_%06X.png", o1); snprintf(p2, sizeof p2, "tiles/nem_%06X.png", o2); snprintf(p3, sizeof p3, "tiles/kos_%06X.png", o3); snprintf(p4, sizeof p4, "tiles/kos_%06X.png", o4);
    /* salen los tres, con el dibujo de verdad; la tabla de numeros no */
    CHECK(!tejas_de_png(p1, z, T_NEM1) && !memcmp(z, nem1, sizeof nem1));
    CHECK(!tejas_de_png(p2, z, T_NEM2) && !memcmp(z, nem2, sizeof nem2));
    CHECK(!tejas_de_png(p3, z, T_KOS) && !memcmp(z, kos, sizeof kos));
    CHECK(busca(p4) < 0);
    CHECK(strstr(texto("juego.txt"), "comprimidos: 2 con Nemesis y 1 con Kosinski, 240 tiles") != 0);
    /* lo que se vio en pantalla sale del Kosinski: ya no falta nada */
    CHECK(busca("tiles/no_en_rom.png") < 0 && r.tiles_fuera == 0 && r.tiles_vistos > 0);
    { const char *j = strstr(texto("juego.txt"), "arriba); "); int v = j ? atoi(j + 9) : 0; CHECK(v > 0 && (uint32_t)v <= r.tiles_vistos); }
    { int k = busca("tiles/comprimidos.bin"); CHECK(k >= 0 && A[k].n == (uint32_t)(n1 + n2 + n3)); }
    { char l[96]; snprintf(l, sizeof l, "incpng \"%s\", nemesis, %d, %d, ", p1, n1, T_NEM1); int hay = 0; for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "codigo/") && strstr((const char *)A[i].d, l)) hay = 1; CHECK(hay); }
    /* la misma ROM */
    struct deco_res q; char e2[256] = "";
    int y = deco_rehace(&ES, &q, e2, sizeof e2);
    if (y) printf("   rehace: %d %s\n", y, e2);
    CHECK(!y && q.identica && q.rom_hecha && !memcmp(q.rom_hecha, rom, sizeof rom));
    deco_res_libera(&q);
    /* un dibujo editado (Nemesis y Kosinski): se vuelve a comprimir y la ROM nueva lo trae; lo demas, igual */
    memcpy(z, nem1, sizeof nem1); for (int i = 0; i < 32; i++) z[5 * 32 + i] = 0x11; pon_png(p1, z, T_NEM1);
    memcpy(z2, kos, sizeof kos); for (int i = 0; i < 32; i++) z2[7 * 32 + i] = (uint8_t)(i & 4 ? 0x22 : 0x33); pon_png(p3, z2, T_KOS);
    y = deco_rehace(&ES, &q, e2, sizeof e2);
    if (y) printf("   rehace editado: %d %s\n", y, e2);
    CHECK(!y && q.rom_hecha && !q.identica);
    if (!y && q.rom_hecha) {
        static uint8_t w[65536];
        CHECK(md_nem_lee(q.rom_hecha + o1, (uint32_t)n1, w, sizeof w, 0, 0) == (int)sizeof nem1 && !memcmp(w, z, sizeof nem1));
        CHECK(md_kos_lee(q.rom_hecha + o3, (uint32_t)n3, w, sizeof w, 0) == (int)sizeof kos && !memcmp(w, z2, sizeof kos));
        int fuera = 0; for (uint32_t i = 0x200; i < sizeof rom; i++) if (!(i >= o1 && i < o1 + (uint32_t)n1) && !(i >= o3 && i < o3 + (uint32_t)n3) && q.rom_hecha[i] != rom[i]) fuera++;
        CHECK(fuera == 0);
    }
    deco_res_libera(&q);
    /* uno que ya no cabe: ruido en todos los tiles */
    { uint32_t s = 1; for (uint32_t i = 0; i < sizeof nem1; i++) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; z[i] = (uint8_t)s; } pon_png(p1, z, T_NEM1); }
    y = deco_rehace(&ES, &q, e2, sizeof e2);
    CHECK(y && strstr(e2, "solo caben") != 0);
    if (getenv("DECO_VER")) printf("   no cabe: %s\n", e2);
    deco_res_libera(&q); deco_res_libera(&r);
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_889] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
