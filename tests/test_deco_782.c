/* SOMA_782_DECO_A26: el Deconstructor de la Atari 2600 en el anfitrion. Un cartucho de 4 KB hecho con el propio ensamblador, con un
 * cuadro de verdad (VSYNC, VBLANK, 192 lineas con WSYNC) en el que el jugador 0 se dibuja con lda (puntero),y / sta GRP0, y con lo
 * que los 30 segundos no ven: lo que hace el interruptor Select (lo encuentra la exploracion), un caso imposible en una tabla de
 * saltos partida (jmp (zp) con el puntero sacado de dos tablas) y la rutina de BRK que nadie llama. La carpeta vuelve a dar la misma
 * ROM; las filas del jugador salen en un PNG de 8 pixeles de ancho; un pixel cambiado en el PNG va a su byte; y un cambio en el
 * codigo llega a la ROM. */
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
static const char *const FUENTE =
    "    rom $0000\n    org $F000\n"
    "Inicio:\n    sei\n    cld\n    ldx #$FF\n    txs\n    lda #$00\n    ldx #$7F\n"
    "Limpia:\n    sta $80,x\n    dex\n    bpl Limpia\n"
    "    lda #$0E\n    sta $06\n    lda #<Bola\n    sta $80\n    lda #>Bola\n    sta $81\n"
    "Cuadro:\n    lda #$02\n    sta $00\n    sta $02\n    sta $02\n    sta $02\n    lda #$00\n    sta $00\n"
    "    ldx #$25\n"
    "Arriba:\n    sta $02\n    dex\n    bne Arriba\n"
    "    lda #$00\n    sta $01\n    ldy #$00\n"
    "Linea:\n    sta $02\n    cpy #$10\n    bcs Nada\n    lda ($80),y\n    sta $1B\n    jmp Sigue\n"
    "Nada:\n    lda #$00\n    sta $1B\n"
    "Sigue:\n    iny\n    cpy #$C0\n    bne Linea\n"
    "    lda #$02\n    sta $01\n    ldx #$1E\n"
    "Abajo:\n    sta $02\n    dex\n    bne Abajo\n"
    "    lda $0282\n    and #$02\n    bne NoSelect\n    jsr Secreto\n"
    "NoSelect:\n    inc $86\n    lda $86\n    and #$01\n    tax\n    lda SaltoLo,x\n    sta $84\n    lda SaltoHi,x\n    sta $85\n    jmp ($0084)\n"
    "SaltoLo:\n    db <Paso0, <Paso1, <Paso2\n"
    "SaltoHi:\n    db >Paso0, >Paso1, >Paso2\n"
    "Paso0:\n    inc $87\n    jmp Cuadro\n"
    "Paso1:\n    inc $88\n    jmp Cuadro\n"
    "Paso2:\n    lda #$66\n    sta $89\n    jmp Cuadro\n"
    "Secreto:\n    lda #$77\n    sta $8A\n    rts\n"
    "Nunca:\n    lda #$55\n    sta $8B\n    rti\n"
    "Bola:\n    db $00, $3C, $7E, $FF, $FF, $DB, $FF, $FF, $E7, $7E, $3C, $18, $3C, $66, $C3, $00\n"
    "    rom $0FFC\n    org $FFFC\n    dw Inicio, Nunca\n";

int main(void)
{
    es_escribe(0, "prueba.asm", (const uint8_t *)FUENTE, (uint32_t)strlen(FUENTE));
    static uint8_t rom[4096]; static uint8_t escrito[sizeof rom / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_6502; e.big = 0; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_A26, rom, sizeof rom, "Prueba de Atari 2600", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; %u dibujos (%u tiles), %u pantallas, %u musicas\n",
           r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.tiles_rom, r.fondos, r.musicas);
    CHECK(!x && r.identica && r.codigo_archivos == 1 && r.graficos == 1 && r.tiles_rom == 2 && r.fondos >= 1);
    const char *b0 = texto("codigo/banco_00.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n", b0, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n", texto("mapa.txt"), texto("juego.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: Atari 2600") && strstr(texto("juego.txt"), "cartucho: 4K") && strstr(texto("mapa.txt"), "consola: a26"));
    CHECK(strstr(b0, "    org $F000") && strstr(b0, "lda ($80),y") && strstr(b0, "sta $1B") && strstr(b0, "incpng \"tiles/jugador_") && strstr(b0, "\", 1bpp, 2"));
    CHECK(busca("fotos/foto_1.png") >= 0 && busca("vista_previa.png") >= 0);
    /* lo que solo se ve explorando: Select */
    CHECK(strstr(cob, "explorando por ramas") && !strstr(cob, " 0 dieron c\303\263digo nuevo") && strstr(b0, "lda #$77"));
    /* la tabla partida de jmp (zp) y el vector de BRK */
    CHECK(strstr(b0, "lda #$66") && strstr(b0, "db <L00_F") && strstr(b0, "db >L00_F") && strstr(b0, "jmp ($0084)"));
    CHECK(strstr(b0, "lda #$55") && strstr(b0, "; vector") && strstr(cob, "llevan a c\303\263digo no ejecutado: 1"));
    deco_res_libera(&r);
    /* la carpeta da la misma ROM */
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == sizeof rom && !memcmp(r.rom_hecha, rom, sizeof rom) && !strcmp(r.rom_nombre, "reconstruida.a26"));
    deco_res_libera(&r);
    /* un pixel del jugador va a su byte */
    { int k = -1; for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "tiles/jugador_")) k = i;
      uint32_t w, h; const char *e = 0; uint32_t *px = k >= 0 ? deco_png_lee(A[k].d, A[k].n, &w, &h, &e) : 0;
      CHECK(px && w == 8 && h == 16);
      if (px) {
          uint8_t *antes = malloc(A[k].n); uint32_t an = A[k].n; memcpy(antes, A[k].d, an);
          px[0] = 0xFF000000u;                                              /* la esquina de arriba, encendida */
          uint32_t nn; uint8_t *d = deco_png_hace(px, w, h, &nn); char ruta[96]; snprintf(ruta, sizeof ruta, "%s", A[k].ruta);
          es_escribe(0, ruta, d, nn); free(d); free(px);
          memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
          uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
          printf("   jugador cambiado: %d bytes distintos (en %04X)\n", kd, pri);
          CHECK(!x && kd == 1 && r.rom_hecha[pri] == 0x80 && rom[pri] == 0x00);
          deco_res_libera(&r);
          es_escribe(0, ruta, antes, an); free(antes);
      } }
    /* el codigo: un valor cambiado llega a la ROM */
    { int k = busca("codigo/banco_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      char *p = strstr(t, "lda #$55"); CHECK(p != 0);
      if (p) p[7] = '6';
      es_escribe(0, "codigo/banco_00.asm", (uint8_t *)t, (uint32_t)strlen(t)); free(t);
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
      printf("   un byte cambiado: %d bytes distintos (el primero en %04X)\n", kd, pri);
      CHECK(!x && !r.identica && kd == 1 && r.rom_hecha[pri] == 0x56 && rom[pri] == 0x55);
      deco_res_libera(&r); }
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_782] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
