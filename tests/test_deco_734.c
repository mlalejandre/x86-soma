/* SOMA_734_DECONSTRUCTOR_MD: el Deconstructor de la Mega Drive en el anfitrion.
 *  - el 68000: todas las palabras de instruccion (65536), con extensiones al azar, de ida (bytes -> texto) y vuelta (texto -> bytes);
 *    las que no son instrucciones se dicen (y van como datos);
 *  - un cartucho de prueba (hecho aqui con el propio ensamblador del 68000): paleta y tiles en la ROM, el plano A, un sprite y un
 *    tono del PSG. Se deconstruye, la carpeta vuelve a dar la misma ROM, y un cambio en el codigo llega a la ROM (con la suma de
 *    la cabecera rehecha); un error en el codigo se dice con su archivo y su linea. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "deco.h"
#include "deco_int.h"

void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void  deco_free(void *p) { free(p); }

/* una carpeta en memoria */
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
static void pon_texto(const char *r, const char *t) { es_escribe(0, r, (const uint8_t *)t, (uint32_t)strlen(t)); }
static void libera_todo(void) { for (int i = 0; i < nA; i++) free(A[i].d); nA = 0; }
static const struct deco_es ES = { 0, es_escribe, es_lee, 0, 0 };

static const char *const FUENTE =
    "    rom $000000\n    org $000000\n"
    "    dc.l $00FFFE00, Inicio\n    ds $F8, $00\n"
    "    ds $100, $20\n"                                                 /* la cabecera de Sega: se pone luego */
    "Inicio:\n"
    "    move.w #$2700,sr\n"
    "    lea ($00C00004).l,a0\n    lea ($00C00000).l,a1\n"
    "    move.w #$8004,(a0)\n    move.w #$8144,(a0)\n    move.w #$8230,(a0)\n    move.w #$8407,(a0)\n"
    "    move.w #$856C,(a0)\n    move.w #$8700,(a0)\n    move.w #$8C81,(a0)\n    move.w #$8F02,(a0)\n    move.w #$9001,(a0)\n"
    "    move.l #$C0000000,(a0)\n    lea (Paleta).l,a2\n    moveq #15,d0\n"
    "CopiaPal:\n    move.w (a2)+,(a1)\n    dbf d0,CopiaPal\n"
    "    move.l #$40200000,(a0)\n    lea (Tiles).l,a2\n    move.w #31,d0\n"
    "CopiaTiles:\n    move.l (a2)+,(a1)\n    dbf d0,CopiaTiles\n"
    "    move.l #$40000003,(a0)\n    moveq #0,d2\n    move.w #255,d0\n"
    "Plano:\n    move.w d2,d1\n    andi.w #3,d1\n    addq.w #1,d1\n    move.w d1,(a1)\n    addq.w #1,d2\n    dbf d0,Plano\n"
    "    move.l #$58000003,(a0)\n    move.w #$00E4,(a1)\n    move.w #$0000,(a1)\n    move.w #$0002,(a1)\n    move.w #$00E4,(a1)\n"
    "    lea ($00C00011).l,a3\n    move.b #$8E,(a3)\n    move.b #$0F,(a3)\n    move.b #$90,(a3)\n"
    "Bucle:\n    move.w (a0),d0\n    btst.l #3,d0\n    beq.s Bucle\n"
    "Espera:\n    move.w (a0),d0\n    btst.l #3,d0\n    bne.s Espera\n"
    "    addq.l #1,($00FF0000).l\n    bra.s Bucle\n"
    "Paleta:\n"
    "    dc.w $0000,$0EEE,$000E,$00E0,$0E00,$0EE0,$00EE,$0E0E,$0888,$0444,$0008,$0080,$0800,$0880,$0088,$0808\n"
    "Tiles:\n"
    "    dc.l $00111100,$01222210,$12233221,$12344321,$12344321,$12233221,$01222210,$00111100\n"
    "    dc.l $55555555,$56666665,$56777765,$56788765,$56788765,$56777765,$56666665,$55555555\n"
    "    dc.l $9ABCDEF1,$A9BCDEF1,$AB9CDEF1,$ABC9DEF1,$ABCD9EF1,$ABCDE9F1,$ABCDEF91,$ABCDEF19\n"
    "    dc.l $00000001,$00000012,$00000123,$00001234,$00012345,$00123456,$01234567,$12345678\n";

static int distintos(const uint8_t *a, const uint8_t *b, uint32_t n, uint32_t *pri)
{ int k = 0; for (uint32_t i = 0; i < n; i++) if (a[i] != b[i] && (i < 0x18E || i > 0x18F)) { if (!k) *pri = i; k++; } return k; }

int main(void)
{
    /* ---------------------------------------------------------------- el 68000, ida y vuelta */
    { int validas = 0, malas = 0, nulas = 0; srand(734);
      for (uint32_t w = 0; w < 65536; w++) for (int rep = 0; rep < 2; rep++) {
          uint8_t b[22], o[22]; char t[200]; b[0] = (uint8_t)(w >> 8); b[1] = (uint8_t)w; for (int i = 2; i < 22; i++) b[i] = (uint8_t)rand();
          uint32_t de = 0; uint32_t pc = 0x1000 + (uint32_t)(rand() % 0x8000) * 2;
          int n = m68_dis(b, sizeof b, pc, t, sizeof t, 0, 0, &de); if (n <= 0) { nulas++; continue; }
          validas++;
          const char *e = 0; int k = m68_ensambla(t, pc, 0, 0, o, &e);
          if (k != n || memcmp(o, b, (size_t)n) || e) { if (malas++ < 5) printf("   no vuelve: %02X%02X -> \"%s\" -> %d (%s)\n", b[0], b[1], t, k, e ? e : ""); }
      }
      printf("   %d instrucciones de ida y vuelta, %d palabras que no lo son\n", validas, nulas);
      CHECK(validas > 70000 && nulas > 1000 && !malas); }
    { char t[200]; uint32_t de = 0; uint8_t b[8] = { 0x4E, 0x71 };
      CHECK(m68_dis(b, 8, 0x200, t, sizeof t, 0, 0, &de) == 2 && !strcmp(t, "nop"));
      b[0] = 0x60; b[1] = 0xFE; CHECK(m68_dis(b, 8, 0x200, t, sizeof t, 0, 0, &de) == 2 && strstr(t, "bra.s") && de == 0x200);
      b[0] = 0xFF; b[1] = 0xFF; CHECK(m68_dis(b, 8, 0x200, t, sizeof t, 0, 0, &de) <= 0);          /* linea F: va como dato */
      uint8_t o[22]; const char *e = 0;
      CHECK(m68_ensambla("moveq #-1,d3", 0, 0, 0, o, &e) == 2 && o[0] == 0x76 && o[1] == 0xFF);
      CHECK(m68_ensambla("move.w #$2700,sr", 0, 0, 0, o, &e) == 4 && o[0] == 0x46 && o[1] == 0xFC && o[2] == 0x27 && o[3] == 0x00);
      CHECK(m68_ensambla("mov.w d0,d1", 0, 0, 0, o, &e) <= 0); }
    /* ---------------------------------------------------------------- un cartucho de prueba */
    pon_texto("prueba.asm", FUENTE);
    static uint8_t rom[0x20000]; static uint8_t escrito[0x20000 / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_68K; e.big = 1; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    { static const char CAB[] = "SEGA MEGA DRIVE (C)SOMA 2026.DECDECONSTRUCTOR DE PRUEBA";
      memcpy(rom + 0x100, CAB, 16); memcpy(rom + 0x110, CAB + 16, 16); memcpy(rom + 0x120, CAB + 32, 24); memcpy(rom + 0x150, CAB + 32, 24);
      memcpy(rom + 0x180, "GM 00000734-00", 14);
      rom[0x1A0] = 0; rom[0x1A4] = 0; rom[0x1A5] = 0x01; rom[0x1A6] = 0xFF; rom[0x1A7] = 0xFF;
      rom[0x1A8] = 0; rom[0x1A9] = 0xFF; rom[0x1AA] = 0; rom[0x1AB] = 0; rom[0x1AC] = 0; rom[0x1AD] = 0xFF; rom[0x1AE] = 0xFF; rom[0x1AF] = 0xFF;
      rom[0x1F0] = 'J'; rom[0x1F1] = 'U'; rom[0x1F2] = 'E';
      deco_md_sumas(rom, sizeof rom); }
    libera_todo();
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_MD, rom, sizeof rom, "Prueba del Deconstructor", "anio: 2026\nsinopsis: un cartucho de prueba.\n", &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos, %u bytes; codigo %u archivos, %u instrucciones, %u datos; graficos %u (%u tiles, %u vistos, %u fuera); %u sprites, %u fondos, %u paletas, %u musicas; %u ejecutados\n",
           r.archivos, r.bytes, r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.tiles_rom, r.tiles_vistos, r.tiles_fuera, r.sprites, r.fondos, r.paletas, r.musicas, r.ejecutado);
    CHECK(!x && r.identica);
    CHECK(r.codigo_archivos == 2 && r.instrucciones > 40 && r.graficos >= 1 && r.tiles_rom >= 4 && r.sprites >= 1 && r.fondos >= 1 && r.paletas >= 1);
    CHECK(r.previa && r.prev_w == 320 && r.prev_h == 180);
    deco_res_libera(&r);
    static const char *const DEBEN[] = { "juego.txt", "mapa.txt", "LEEME.txt", "vistas.txt", "codigo/rom_00.asm", "codigo/rom_01.asm", "vista_previa.png", 0 };
    for (int i = 0; DEBEN[i]; i++) { int k = busca(DEBEN[i]); if (k < 0) printf("   falta %s\n", DEBEN[i]); CHECK(k >= 0); }
    CHECK(busca("reconstruida.md") < 0);
    { int k = busca("codigo/rom_00.asm"); const char *t = k >= 0 ? (const char *)A[k].d : "";
      CHECK(strstr(t, "move.w #$2700,sr") && strstr(t, "dbf d0,L_") && strstr(t, "beq.s L_") && strstr(t, "incpng \"tiles/"));
      k = busca("juego.txt"); t = k >= 0 ? (const char *)A[k].d : "";
      CHECK(strstr(t, "titulo: Prueba del Deconstructor") && strstr(t, "consola: Mega Drive") && strstr(t, "sha256: ") && strstr(t, "sinopsis: un cartucho"));
      k = busca("mapa.txt"); CHECK(k >= 0 && memmem(A[k].d, A[k].n, "sumas: si", 9)); }
    /* la carpeta da la misma ROM */
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == sizeof rom && !memcmp(r.rom_hecha, rom, sizeof rom) && !strcmp(r.rom_nombre, "reconstruida.md"));
    deco_res_libera(&r);
    /* el codigo: un valor cambiado llega a la ROM, y la suma de la cabecera se rehace */
    { int k = busca("codigo/rom_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      uint8_t *orig = malloc(A[k].n); uint32_t on = A[k].n; memcpy(orig, A[k].d, on);
      char *p = strstr(t, "move.w #$8C81,(a0)"); CHECK(p != 0);
      if (p) p[12] = '0';                                                /* H40 -> H32 */
      es_escribe(0, "codigo/rom_00.asm", (uint8_t *)t, (uint32_t)strlen(t));
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
      CHECK(!x && !r.identica && kd == 1 && r.rom_hecha[pri] == 0x80 && rom[pri] == 0x81);
      { uint32_t s = 0; for (uint32_t i = 0x200; i + 1 < sizeof rom; i += 2) s += (uint32_t)(r.rom_hecha[i] << 8 | r.rom_hecha[i + 1]);
        CHECK(!x && (uint16_t)s == (uint16_t)(r.rom_hecha[0x18E] << 8 | r.rom_hecha[0x18F]) && r.rom_hecha[0x18F] != rom[0x18F]); }
      deco_res_libera(&r);
      /* un error, con su archivo y su linea */
      if (p) { p[0] = 'x'; p[1] = 'x'; }
      es_escribe(0, "codigo/rom_00.asm", (uint8_t *)t, (uint32_t)strlen(t));
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      printf("   error: %s\n", err);
      CHECK(x == DECO_E_ENSAMBLA && strstr(err, "codigo/rom_00.asm, l\303\255nea "));
      deco_res_libera(&r);
      es_escribe(0, "codigo/rom_00.asm", orig, on); free(orig);
      free(t); }
    /* un tile de la ROM, cambiado en su PNG: cambia ese tile (y nada mas) */
    { int ti = -1; for (int i = 0; i < nA; i++) if (!strncmp(A[i].ruta, "tiles/", 6) && strstr(A[i].ruta, ".png")) { ti = i; break; }
      CHECK(ti >= 0);
      if (ti >= 0) {
          uint32_t w, h; const char *e = 0; uint32_t *px = deco_png_lee(A[ti].d, A[ti].n, &w, &h, &e);
          CHECK(px != 0);
          if (px) { { uint32_t i = 1; while (i < w * h && px[i] == px[0]) i++; if (i < w * h) px[0] = px[i]; }   /* el primer pixel, de otro color */
                    uint32_t n; uint8_t *d = deco_png_hace(px, w, h, &n); es_escribe(0, A[ti].ruta, d, n); free(d); free(px);
                    memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
                    uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
                    printf("   tile cambiado: %d bytes distintos (%05X); %s\n", kd, pri, err);
                    CHECK(!x && kd == 1 && (r.rom_hecha[pri] & 0x0F) == (rom[pri] & 0x0F));
                    deco_res_libera(&r); } } }
    /* el resumen de una carpeta ya hecha */
    { int k = busca("mapa.txt"); struct deco_res q; CHECK(k >= 0 && deco_resumen_de((const char *)A[k].d, A[k].n, &q) && q.codigo_archivos == 2 && q.rom_tam == sizeof rom); }
    /* una ROM con la suma de la cabecera mal: se deja como estaba y vuelve a dar la misma */
    { libera_todo();
      rom[0x18E] ^= 0x5A;
      struct deco_res q; char e[256] = "";
      int y = deco_deshace(DECO_MD, rom, sizeof rom, "Suma mal", 0, &ES, &q, e, sizeof e);
      if (y) printf("   suma mal: %d %s\n", y, e);
      CHECK(!y && q.identica);
      deco_res_libera(&q);
      int k = busca("mapa.txt"); CHECK(k >= 0 && memmem(A[k].d, A[k].n, "sumas: no", 9));
      y = deco_rehace(&ES, &q, e, sizeof e);
      CHECK(!y && q.identica && q.rom_hecha && q.rom_hecha[0x18E] == rom[0x18E]);
      deco_res_libera(&q);
      rom[0x18E] ^= 0x5A; }
    /* una .smd (intercalada, con su cabecera de 512 bytes): se dice que no es el formato */
    { libera_todo();
      static uint8_t smd[512 + sizeof rom]; memset(smd, 0, 512); smd[0] = sizeof rom / 16384; smd[1] = 3; smd[8] = 0xAA; smd[9] = 0xBB;
      for (uint32_t bl = 0; bl < sizeof rom; bl += 16384) for (uint32_t i = 0; i < 8192; i++) { smd[512 + bl + i] = rom[bl + i * 2 + 1]; smd[512 + bl + 8192 + i] = rom[bl + i * 2]; }
      struct deco_res q; char e[256] = "";
      int y = deco_deshace(DECO_MD, smd, sizeof smd, "SMD", 0, &ES, &q, e, sizeof e);
      printf("   smd: %s\n", e);
      CHECK(y == DECO_E_FORMATO && e[0]);
      deco_res_libera(&q); }
    libera_todo();
    TEST_MAIN_END("deco_734");
}
