/* SOMA_781_DECO_GBA: el Deconstructor de la Game Boy Advance en el anfitrion.
 *  - el ARM7TDMI: palabras y medias palabras al azar en ARM y en Thumb, de ida (bytes -> texto) y vuelta (texto -> bytes): lo que
 *    se escribe da los mismos bytes; lo que no es de un ARMv4T va como datos; y casos sueltos de cada forma;
 *  - un cartucho hecho con gcc (tests/gba_rom_781.py; fuente en tests/asm/gba_781): el arranque en ARM salta a Thumb por un literal,
 *    el switch de gcc en Thumb (mov pc) y en ARM (ldrls pc, [pc, r0, lsl #2]) con un caso al que no se llega, una tabla de punteros
 *    a funciones, lo que solo hace el boton L (lo encuentra la exploracion), 16 tiles que nunca se cargan (parece_) y un texto que
 *    no sale. La carpeta vuelve a dar la misma ROM; un cambio en el codigo llega a la ROM con el byte de la cabecera rehecho; un
 *    pixel cambiado en el fondo llega a su tile. */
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

static int distintos(const uint8_t *a, const uint8_t *b, uint32_t n, uint32_t *pri) { int k = 0; for (uint32_t i = 0; i < n; i++) if (a[i] != b[i]) { if (!k) *pri = i; k++; } return k; }
static uint32_t azar32(void) { return (uint32_t)rand() << 17 ^ (uint32_t)rand() << 5 ^ (uint32_t)rand(); }
static int una(const char *t, uint32_t pc, int modo, uint32_t v, int n)
{
    uint8_t o[8]; const char *e = 0; int k = arm_ensambla(t, pc, modo, 0, 0, o, &e);
    uint32_t w = n == 4 ? (uint32_t)(o[0] | o[1] << 8 | o[2] << 16 | (uint32_t)o[3] << 24) : (uint32_t)(o[0] | o[1] << 8);
    if (k != n || e || w != v) { printf("   mal: \"%s\" -> %d bytes %08X%s%s\n", t, k, w, e ? ": " : "", e ? e : ""); return 0; }
    return 1;
}
static const char *ve(const uint8_t *b, int n, int modo, uint32_t pc) { static char t[96]; if (!arm_dis(b, (uint32_t)n, pc, modo, t, sizeof t, 0, 0, 0, 0)) t[0] = 0; return t; }

int main(int argc, char **argv)
{
    /* ---------------------------------------------------------------- el ARM7TDMI, ida y vuelta */
    { srand(781);
      for (int modo = 0; modo < 2; modo++) {
          int buenas = 0, malas = 0, datos = 0;
          for (int i = 0; i < 200000; i++) {
              uint32_t w = azar32(); uint8_t b[4] = { (uint8_t)w, (uint8_t)(w >> 8), (uint8_t)(w >> 16), (uint8_t)(w >> 24) }, o[4]; char t[96];
              uint32_t pc = 0x08000000u + (azar32() & 0x1FFFFC);
              int l = arm_dis(b, 4, pc, modo, t, sizeof t, 0, 0, 0, 0); if (!l) { datos++; continue; }
              const char *e = 0; int k = arm_ensambla(t, pc, modo, 0, 0, o, &e);
              if (k != l || e || memcmp(o, b, (size_t)l)) { if (malas < 5) printf("   mal: %08X %s\n", w, t); malas++; } else buenas++;
          }
          printf("   %s: %d de ida y vuelta, %d mal, %d datos\n", modo ? "Thumb" : "ARM", buenas, malas, datos);
          CHECK(!malas && buenas > (modo ? 150000 : 100000));
      }
      CHECK(una("addeqs r0, r1, #$3F0", 0x08000000, 0, 0x02910E3F, 4) && una("mov r0, r1, lsl #2", 0x08000000, 0, 0xE1A00101, 4) && una("mov r0, r1, lsr #32", 0x08000000, 0, 0xE1A00021, 4));
      CHECK(una("movs pc, lr", 0x08000000, 0, 0xE1B0F00E, 4) && una("mov r0, r1, rrx", 0x08000000, 0, 0xE1A00061, 4) && una("add r0, r1, r2, asr r3", 0x08000000, 0, 0xE0810352, 4));
      CHECK(una("ldrb r0, [r1, #-$4]!", 0x08000000, 0, 0xE5710004, 4) && una("ldr r0, [r1], -r2, lsl #2", 0x08000000, 0, 0xE6110102, 4) && una("ldrh r0, [r1, #$6]", 0x08000000, 0, 0xE1D100B6, 4));
      CHECK(una("ldrsb r0, [r1, -r2]", 0x08000000, 0, 0xE11100D2, 4) && una("stmdb sp!, {r4-r7, lr}", 0x08000000, 0, 0xE92D40F0, 4) && una("ldmia r0!, {r1, r4}^", 0x08000000, 0, 0xE8F00012, 4));
      CHECK(una("bl $08000100", 0x08000000, 0, 0xEB00003E, 4) && una("bx lr", 0x08000000, 0, 0xE12FFF1E, 4) && una("swi $000005", 0x08000000, 0, 0xEF000005, 4) && una("mrs r0, cpsr", 0x08000000, 0, 0xE10F0000, 4));
      CHECK(una("msr cpsr_fc, r0", 0x08000000, 0, 0xE129F000, 4) && una("umull r0, r1, r2, r3", 0x08000000, 0, 0xE0810392, 4) && una("mla r0, r1, r2, r3", 0x08000000, 0, 0xE0203291, 4));
      CHECK(una("swpb r0, r1, [r2]", 0x08000000, 0, 0xE1420091, 4) && una("ldrls pc, [pc, r0, lsl #2]", 0x08000000, 0, 0x979FF100, 4) && una("add r0, r1, #$3F, ror #28", 0x08000000, 0, 0xE2810E3F, 4));   /* la forma con el giro, tambien */
      CHECK(una("lsl r0, r1, #2", 0x08000000, 1, 0x0088, 2) && una("lsr r0, r1, #32", 0x08000000, 1, 0x0808, 2) && una("add r0, r1, #3", 0x08000000, 1, 0x1CC8, 2) && una("add r0, #$12", 0x08000000, 1, 0x3012, 2));
      CHECK(una("and r0, r1", 0x08000000, 1, 0x4008, 2) && una("add r8, r1", 0x08000000, 1, 0x4488, 2) && una("mov pc, r3", 0x08000000, 1, 0x469F, 2) && una("bx lr", 0x08000000, 1, 0x4770, 2));
      CHECK(una("ldr r0, [pc, #$10]", 0x08000000, 1, 0x4804, 2) && una("ldrsh r0, [r1, r2]", 0x08000000, 1, 0x5E88, 2) && una("ldrb r0, [r1, #$5]", 0x08000000, 1, 0x7948, 2) && una("ldr r0, [sp, #$8]", 0x08000000, 1, 0x9802, 2));
      CHECK(una("add r0, sp, #$8", 0x08000000, 1, 0xA802, 2) && una("add sp, #-$10", 0x08000000, 1, 0xB084, 2) && una("push {r4, lr}", 0x08000000, 1, 0xB510, 2) && una("pop {r4, pc}", 0x08000000, 1, 0xBD10, 2));
      CHECK(una("stmia r0!, {r1, r2}", 0x08000000, 1, 0xC006, 2) && una("beq $08000010", 0x08000000, 1, 0xD006, 2) && una("swi $05", 0x08000000, 1, 0xDF05, 2) && una("b $08000000", 0x08000000, 1, 0xE7FE, 2));
      uint8_t bl[4] = { 0x00, 0xF0, 0x7E, 0xF8 }; CHECK(!strcmp(ve(bl, 4, 1, 0x08000000), "bl $08000100"));
      uint8_t sb[4] = { 0x3F, 0x0E, 0x81, 0xE2 }; CHECK(!strcmp(ve(sb, 4, 0, 0x08000000), "add r0, r1, #$3F0"));
      uint8_t nc[4] = { 0x24, 0x08, 0x81, 0xE2 }; CHECK(!strcmp(ve(nc, 4, 0, 0x08000000), "add r0, r1, #$24, ror #16"));   /* $240000 escrito con otro giro */
      uint8_t cp[4] = { 0x00, 0x00, 0x00, 0xEE }; CHECK(!strcmp(ve(cp, 4, 0, 0x08000000), ""));   /* un coprocesador: datos */
      uint8_t cm[2] = { 0x1A, 0x45 }; CHECK(!strcmp(ve(cm, 2, 1, 0x08000000), "")); }           /* cmp de dos registros bajos en la forma alta: datos */

    /* ---------------------------------------------------------------- un cartucho de verdad (gcc) */
    const char *ruta = argc > 1 ? argv[1] : "build/tests/gba_prueba_781.gba";
    FILE *f = fopen(ruta, "rb"); CHECK(f != 0);
    if (!f) { printf("[deco_781] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails); return 1; }
    static uint8_t rom[65536]; uint32_t n = (uint32_t)fread(rom, 1, sizeof rom, f); fclose(f);
    CHECK(n > 0xC0 && rom[0xB2] == 0x96);
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_GBA, rom, n, "Prueba de GBA", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; graficos %u (%u tiles, %u vistos, %u fuera); %u sprites, %u fondos, %u paletas, %u musicas\n",
           r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.tiles_rom, r.tiles_vistos, r.tiles_fuera, r.sprites, r.fondos, r.paletas, r.musicas);
    CHECK(!x && r.identica && r.codigo_archivos == 1 && r.fondos >= 1 && r.sprites >= 1 && r.graficos >= 2);
    const char *b0 = texto("codigo/rom_00.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n", b0, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n", texto("mapa.txt"), texto("juego.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: Game Boy Advance") && strstr(texto("juego.txt"), "(bien)") && strstr(texto("juego.txt"), "SOMA PRUEBA") && strstr(texto("mapa.txt"), "sumas: si"));
    CHECK(strstr(b0, "    org $08000000") && strstr(b0, "    arm\n") && strstr(b0, "    thumb\n") && strstr(b0, "msr cpsr_fc, r0") && strstr(b0, "bx r0"));
    CHECK(strstr(b0, "\", gba, 4") && strstr(b0, "incpal \"paletas/rom_") && strstr(texto("vistas.txt"), "\" gba"));
    /* bx a Thumb por un literal: dd L...+1 */
    CHECK(strstr(b0, "+1    ; c\303\263digo Thumb") != 0);
    /* el switch de gcc: en Thumb (mov pc) la tabla de 7 y en ARM (ldrls pc) la de 5, con el caso 4 ($3344) que no se ejecuta */
    CHECK(strstr(b0, "mov pc, r3") && strstr(b0, "ldrls pc, [pc, r0, lsl #2]") && strstr(b0, "    ; c\303\263digo ARM\n"));
    CHECK(strstr(b0, "ldr r0, [pc, #$") && strstr(cob, "tablas de saltos y de punteros a funciones: 3"));
    /* lo que solo hace el boton L: calcula() con k & 7 = 6 (1234: ldr de un literal $000004D2) lo encuentra explorando */
    CHECK(strstr(cob, "explorando por ramas") && !strstr(cob, " 0 dieron c\303\263digo nuevo"));
    CHECK(strstr(b0, "dd $000004D2") != 0);
    /* los graficos que no se vieron; el texto, no */
    { int k = 0; for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "tiles/parece_")) k++; CHECK(k == 1); }
    CHECK(strstr(b0, "\", gba, 16") != 0);
    deco_res_libera(&r);
    /* la carpeta da la misma ROM */
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == n && !memcmp(r.rom_hecha, rom, n) && !strcmp(r.rom_nombre, "reconstruida.gba"));
    deco_res_libera(&r);
    /* el codigo: un valor cambiado (mov r0, #$63: el caso 3 del switch de Thumb) llega a la ROM, y el byte $BD se rehace */
    { int k = busca("codigo/rom_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      uint8_t *orig = malloc(A[k].n); uint32_t on = A[k].n; memcpy(orig, A[k].d, on);
      char *p = strstr(t, "mov r0, #$63"); CHECK(p != 0);
      if (p) p[11] = '4';
      char *q = strstr(t, "SOMA PRUEBA") ; (void)q;
      es_escribe(0, "codigo/rom_00.asm", (uint8_t *)t, (uint32_t)strlen(t));
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, n, &pri);
      printf("   un byte cambiado: %d bytes distintos (el primero en %04X)\n", kd, pri);
      CHECK(!x && !r.identica && kd == 1 && r.rom_hecha[pri] == 0x64 && rom[pri] == 0x63);
      if (!x) { uint8_t s = 0; for (int i = 0xA0; i <= 0xBC; i++) s = (uint8_t)(s - r.rom_hecha[i]); CHECK((uint8_t)(s - 0x19) == r.rom_hecha[0xBD]); }
      deco_res_libera(&r);
      es_escribe(0, "codigo/rom_00.asm", orig, on); free(orig); free(t); }
    /* un pixel cambiado en el fondo va a su tile */
    { int k = busca("fondos/fondo_001.png"); uint32_t w, h; const char *e = 0; uint32_t *px = k >= 0 ? deco_png_lee(A[k].d, A[k].n, &w, &h, &e) : 0;
      CHECK(px != 0);
      if (px) {
          uint32_t i = 1; while (i < 8 && px[i] == px[0]) i++;
          uint32_t y0 = 0; while (i == 8 && y0 < 7) { y0++; for (i = 0; i < 8 && px[y0 * w + i] == px[0]; i++) { } }
          px[0] = px[y0 * w + (i < 8 ? i : 0)];
          uint32_t nn; uint8_t *d = deco_png_hace(px, w, h, &nn); es_escribe(0, "fondos/fondo_001.png", d, nn); free(d); free(px);
          memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
          uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, n, &pri);
          printf("   fondo cambiado: %d bytes distintos (en %04X); %s\n", kd, pri, err);
          CHECK(!x && r.cambios == 1 && kd >= 1 && kd <= 3);
          deco_res_libera(&r);
      } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_781] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
