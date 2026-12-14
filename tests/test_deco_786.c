/* SOMA_786_DECO_A78: el Deconstructor del Atari 7800 en el anfitrion. Un SuperGame de 64 KB (con su cabecera .a78) hecho con el
 * propio ensamblador: el banco 3 fijo en $C000 con el programa, una lista de zonas (DLL) y de objetos (DL) para MARIA y dos dibujos
 * en 160A en las paginas $D000-$D7FF (una linea por pagina, como los lee MARIA); una rutina en el banco 1, que el programa pone en
 * $8000 antes de llamarla. Con lo que los 30 segundos no ven: lo que hace el interruptor Select (lo encuentra la exploracion), un caso
 * imposible en una tabla partida de jmp (zp) y la rutina de IRQ que nadie llama. La carpeta vuelve a dar la misma ROM (cabecera
 * incluida); los dibujos salen en una hoja de 8 filas; un pixel cambiado en la hoja va a su byte; un cambio en el codigo llega. */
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
    "    rom $4000\n    org $8000\n"
    "Lejos:\n    lda #$5A\n    sta $2210\n    rts\n"
    "    rom $C000\n    org $C000\n"
    "Inicio:\n    sei\n    cld\n    ldx #$FF\n    txs\n    lda #$7F\n    sta $3C\n    lda #$86\n    sta $20\n"
    "    lda #$34\n    sta $21\n    lda #$C8\n    sta $22\n    lda #$0F\n    sta $23\n"
    "    ldx #$00\n    ldy #$00\n"
    "Dll:\n    lda #$07\n    sta $1800,x\n    lda #$19\n    sta $1801,x\n    lda #$10\n    cpy #$00\n    bne DllV\n    lda #$00\n"
    "DllV:\n    sta $1802,x\n    inx\n    inx\n    inx\n    iny\n    cpy #$19\n    bne Dll\n"
    "    lda #$00\n    sta $1900\n    lda #$1E\n    sta $1901\n    lda #$D0\n    sta $1902\n    lda #$28\n    sta $1903\n"
    "    lda #$10\n    sta $1904\n    lda #$1C\n    sta $1905\n    lda #$D0\n    sta $1906\n    lda #$50\n    sta $1907\n"
    "    lda #$00\n    sta $1908\n    sta $1909\n    sta $1910\n    sta $1911\n"
    "    lda #$18\n    sta $2C\n    lda #$00\n    sta $30\n"
    "    lda #$01\n    sta $8000\n    jsr Lejos\n"
    "Espera:\n    bit $28\n    bpl Espera\n    lda #$40\n    sta $3C\n"
    "Bucle:\n    bit $28\n    bmi Bucle\n"
    "Bucle2:\n    bit $28\n    bpl Bucle2\n"
    "    lda $0282\n    and #$02\n    bne NoSelect\n    jsr Secreto\n"
    "NoSelect:\n    lda $0280\n    eor #$FF\n    sta $40\n    lsr a\n    lsr a\n    lsr a\n    lsr a\n    and #$01\n    tax\n"
    "    lda SaltoLo,x\n    sta $44\n    lda SaltoHi,x\n    sta $45\n    jmp ($0044)\n"
    "SaltoLo:\n    db <Paso0, <Paso1, <Paso2\n"
    "SaltoHi:\n    db >Paso0, >Paso1, >Paso2\n"
    "Paso0:\n    inc $46\n    jmp Bucle\n"
    "Paso1:\n    inc $47\n    jmp Bucle\n"
    "Paso2:\n    lda #$66\n    sta $48\n    jmp Bucle\n"
    "Secreto:\n    lda #$77\n    sta $49\n    rts\n"
    "Nmi:\n    rti\n"
    "Irq:\n    lda #$55\n    sta $4A\n    rti\n"
    "    rom $FFFA\n    org $FFFA\n    dw Nmi, Inicio, Irq\n";

/* los dibujos, en 160A (4 pixeles de 2 bits por byte): una bola de 8x8 (2 bytes) y una nave de 16x8 (4 bytes) */
static int bola(int x, int y) { int dx = 2 * x - 7, dy = 2 * y - 7, d = dx * dx + dy * dy; return d > 60 ? 0 : d > 30 ? 1 : d > 10 ? 2 : 3; }
static int nave(int x, int y) { int c = x < 8 ? x : 15 - x; return y < 2 ? (c >= 6 ? 2 : 0) : y < 6 ? (c >= 7 - y ? (y == 4 ? 3 : 1) : 0) : (c % 3 == 0 ? 2 : 0); }

int main(void)
{
    es_escribe(0, "prueba.asm", (const uint8_t *)FUENTE, (uint32_t)strlen(FUENTE));
    static uint8_t rom[128 + 65536]; static uint8_t escrito[65536 / 8 + 1];
    memset(rom, 0xFF, sizeof rom);
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_6502; e.big = 0; e.rom = rom + 128; e.escrito = escrito; e.rom_tam = 65536;
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    /* la cabecera .a78: SuperGame (tipo 2), joysticks, NTSC */
    memset(rom, 0, 128); rom[0] = 1; memcpy(rom + 1, "ATARI7800", 9); memcpy(rom + 17, "PRUEBA DEL DECONSTRUCTOR", 24);
    rom[50] = 0x01; rom[54] = 2; rom[55] = 1; rom[56] = 1; memcpy(rom + 100, "ACTUAL CART DATA STARTS HERE", 28);
    /* los dibujos: la linea y (arriba y = 0) va en la pagina $D000 + (7 - y) * $100, como la lee MARIA en una zona de 8 lineas */
    for (int y = 0; y < 8; y++) {
        uint8_t *p = rom + 128 + 0xD000 + (uint32_t)(7 - y) * 0x100;
        for (int b = 0; b < 2; b++) { uint8_t v = 0; for (int k = 0; k < 4; k++) v |= (uint8_t)(bola(b * 4 + k, y) << (6 - 2 * k)); p[b] = v; }
        for (int b = 0; b < 4; b++) { uint8_t v = 0; for (int k = 0; k < 4; k++) v |= (uint8_t)(nave(b * 4 + k, y) << (6 - 2 * k)); p[0x10 + b] = v; }
        for (int b = 2; b < 0x10; b++) p[b] = (uint8_t)(b * 17 + y);   /* entre los dos: otros datos de la pagina */
    }
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_A78, rom, sizeof rom, "Prueba de Atari 7800", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; %u hojas (%u paginas), %u fotos, %u musicas\n",
           r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.tiles_rom, r.fondos, r.musicas);
    CHECK(!x && r.identica && r.codigo_archivos == 5 && r.graficos == 1 && r.tiles_rom == 8 && r.fondos >= 1);
    const char *b3 = texto("codigo/banco_03.asm"), *b1 = texto("codigo/banco_01.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n", b3, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n", texto("mapa.txt"), texto("juego.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: Atari 7800") && strstr(texto("juego.txt"), "PRUEBA DEL DECONSTRUCTOR") && strstr(texto("juego.txt"), "SuperGame (4 bancos") && strstr(texto("mapa.txt"), "consola: a78"));
    CHECK(strstr(texto("codigo/cabecera.asm"), "    rom $00000") && strstr(b3, "    rom $0C080") && strstr(b3, "    org $C000") && strstr(b1, "    org $8000") && strstr(texto("codigo/banco_02.asm"), "    org $4000"));
    CHECK(strstr(b3, "jsr L01_8000") && strstr(b1, "lda #$5A"));
    CHECK(busca("tiles/paginas_0D000.png") >= 0 && strstr(b3, "incpng \"tiles/paginas_0D000.png\", a78, 0, 20") && strstr(b3, "incpng \"tiles/paginas_0D000.png\", a78, 7, 20"));
    /* lo que solo se ve explorando: Select */
    CHECK(strstr(cob, "explorando por ramas") && !strstr(cob, " 0 dieron c\303\263digo nuevo") && strstr(b3, "lda #$77"));
    /* la tabla partida de jmp (zp) y el vector de IRQ */
    CHECK(strstr(b3, "lda #$66") && strstr(b3, "db <L03_C") && strstr(b3, "db >L03_C") && strstr(b3, "jmp ($0044)"));
    CHECK(strstr(b3, "lda #$55") && strstr(b3, "; vector") && strstr(cob, "llevan a c\303\263digo no ejecutado: 2"));   /* la NMI (sin DLI) y la IRQ */
    deco_res_libera(&r);
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == sizeof rom && !memcmp(r.rom_hecha, rom, sizeof rom) && !strcmp(r.rom_nombre, "reconstruida.a78"));
    deco_res_libera(&r);
    /* un pixel de la hoja va a su byte: arriba a la izquierda (la primera linea de la bola, en la pagina $D700) */
    { int k = busca("tiles/paginas_0D000.png");
      uint32_t w, h; const char *e = 0; uint32_t *px = k >= 0 ? deco_png_lee(A[k].d, A[k].n, &w, &h, &e) : 0;
      CHECK(px && w == 80 && h == 8);
      if (px) {
          uint8_t *antes = malloc(A[k].n); uint32_t an = A[k].n; memcpy(antes, A[k].d, an);
          px[0] = 0xFF000000u;                                              /* negro: el color 3 */
          uint32_t nn; uint8_t *d = deco_png_hace(px, w, h, &nn); es_escribe(0, "tiles/paginas_0D000.png", d, nn); free(d); free(px);
          memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
          uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
          printf("   hoja cambiada: %d bytes distintos (en %05X)\n", kd, pri);
          CHECK(!x && kd == 1 && pri == 128 + 0xD700 && (r.rom_hecha[pri] >> 6) == 3 && (rom[pri] >> 6) == 0);
          deco_res_libera(&r);
          es_escribe(0, "tiles/paginas_0D000.png", antes, an); free(antes);
      } }
    { int k = busca("codigo/banco_03.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      char *p = strstr(t, "lda #$55"); CHECK(p != 0);
      if (p) p[7] = '6';
      es_escribe(0, "codigo/banco_03.asm", (uint8_t *)t, (uint32_t)strlen(t)); free(t);
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
      printf("   un byte cambiado: %d bytes distintos (el primero en %05X)\n", kd, pri);
      CHECK(!x && !r.identica && kd == 1 && r.rom_hecha[pri] == 0x56 && rom[pri] == 0x55);
      deco_res_libera(&r); }
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_786] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
