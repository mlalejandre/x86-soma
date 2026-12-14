/* SOMA_777_DECO_NES: el Deconstructor de la NES en el anfitrion.
 *  - el 6502: las 151 instrucciones oficiales con operandos al azar, de ida (bytes -> texto) y vuelta (texto -> bytes); las que
 *    no son oficiales van como datos; el tamano por las cifras ($10 pagina cero, $0010 absoluto) y #<x / #>x;
 *  - un cartucho NROM de prueba (32 KB de programa y 8 KB de graficos), hecho con el propio ensamblador, con lo que los 30
 *    segundos no ven: una rutina a la que solo se llega pulsando SELECT (la encuentra la exploracion), un estado al que no se
 *    llega en una tabla del truco de rts, un caso imposible en una tabla de jmp ($0010), otro detras de un despachador
 *    (jsr Despacha / dw ...), la rutina del vector IRQ, 16 tiles en el programa que nunca se cargan (parece_) y un texto y un
 *    mapa de tiles que no deben salir. La carpeta vuelve a dar la misma ROM; un cambio en el fondo llega a su tile del CHR. */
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

static const char *const FUENTE =
    "    rom $000000\n"
    "    db $4E, $45, $53, $1A, $02, $01, $00, $00, $00, $00, $00, $00, $00, $00, $00, $00\n"
    "    rom $000010\n    org $8000\n"
    "Inicio:\n    sei\n    cld\n    ldx #$FF\n    txs\n    inx\n    stx $2000\n    stx $2001\n"
    "Espera1:\n    bit $2002\n    bpl Espera1\n"
    "Espera2:\n    bit $2002\n    bpl Espera2\n"
    "    lda #$3F\n    sta $2006\n    lda #$00\n    sta $2006\n    ldx #$00\n"
    "CopiaPal:\n    lda Paleta,x\n    sta $2007\n    inx\n    cpx #$20\n    bne CopiaPal\n"
    "    lda #$20\n    sta $2006\n    lda #$00\n    sta $2006\n    ldy #$00\n    ldx #$04\n"
    "Llena:\n    tya\n    and #$03\n    clc\n    adc #$01\n    sta $2007\n    iny\n    bne Llena\n    dex\n    bne Llena\n"
    "    lda #$00\n    sta $2005\n    sta $2005\n    sta $30\n    sta $31\n"
    "    lda #$80\n    sta $2000\n    lda #$0A\n    sta $2001\n"
    "Bucle:\n    lda $31\n    beq Bucle\n    lda #$00\n    sta $31\n"
    "    jsr LeePad\n"
    "    lda $20\n    and #$20\n    beq NoSecreto\n    jsr Secreto\n"
    "NoSecreto:\n"
    "    lda $30\n    and #$01\n    asl a\n    tax\n"
    "    lda Estados+1,x\n    pha\n    lda Estados,x\n    pha\n    rts\n"
    "Estados:\n    dw Estado0-1, Estado1-1, Nunca-1\n"
    "Estado0:\n    lda $20\n    and #$10\n    beq E0Fin\n    lda #$01\n    sta $30\n"
    "E0Fin:\n    jmp Sigue\n"
    "Estado1:\n    inc $42\n    jmp Sigue\n"
    "Nunca:\n    lda #$55\n    sta $41\n    jmp Sigue\n"
    "Sigue:\n    lda $20\n    and #$03\n    asl a\n    tax\n"
    "    lda Saltos,x\n    sta $10\n    lda Saltos+1,x\n    sta $11\n    jmp ($0010)\n"
    "Saltos:\n    dw Caso0, Caso1, Caso2, Caso3\n"
    "Caso0:\n    inc $40\n    jmp Sigue2\n"
    "Caso1:\n    dec $40\n    jmp Sigue2\n"
    "Caso2:\n    inc $44\n    jmp Sigue2\n"
    "Caso3:\n    lda #$33\n    sta $41\n    jmp Sigue2\n"
    "Sigue2:\n    lda $20\n    lsr a\n    lsr a\n    and #$03\n    jsr Despacha\n"
    "    dw Arr0, Arr1, Arr2, Arr3\n"
    "Arr0:\n    jmp Bucle\n"
    "Arr1:\n    inc $45\n    jmp Bucle\n"
    "Arr2:\n    dec $45\n    jmp Bucle\n"
    "Arr3:\n    lda #$44\n    sta $41\n    jmp Bucle\n"
    "Despacha:\n    asl a\n    tay\n    pla\n    sta $12\n    pla\n    sta $13\n    iny\n    lda ($12),y\n    sta $14\n    iny\n    lda ($12),y\n    sta $15\n    jmp ($0014)\n"
    "LeePad:\n    lda #$01\n    sta $4016\n    lda #$00\n    sta $4016\n    ldx #$08\n"
    "LeeBit:\n    lda $4016\n    lsr a\n    rol $20\n    dex\n    bne LeeBit\n    rts\n"
    "Secreto:\n    lda #$77\n    sta $43\n    inc $46\n    rts\n"
    "Nmi:\n    pha\n    lda #$01\n    sta $31\n    pla\n    rti\n"
    "Irq:\n    lda #$66\n    sta $41\n    rti\n"
    "Paleta:\n    db $0F, $16, $27, $30, $0F, $1A, $2A, $30, $0F, $12, $22, $30, $0F, $14, $24, $30\n"
    "    db $0F, $16, $27, $30, $0F, $1A, $2A, $30, $0F, $12, $22, $30, $0F, $14, $24, $30\n";

/* dibujos de 8x8 con cuatro colores (bolas y suelo) */
static int pixel(int t, int x, int y)
{
    if (t < 12) {                                                      /* tres bolas de 16x16 (2x2 tiles cada una) */
        int b = t / 4, q = t % 4, X = x + (q & 1) * 8, Y = y + (q >> 1) * 8, r2 = b == 0 ? 49 : b == 1 ? 36 : 56;
        int dx = 2 * X - 15, dy = 2 * Y - 15, d = (dx * dx + dy * dy) / 4;
        if (d > r2) return 0;
        if (d > r2 - 12) return 3;
        if (dx < -2 && dy < -2 && d < 12) return 1;
        return 2;
    }
    int alto = 2 + ((x + t) % 4 == 0);                                 /* suelo: hierba arriba, tierra abajo */
    if (y < alto) return 1;
    if (y == alto) return 3;
    return y == 6 && (x + t) % 4 < 2 ? 0 : 2;
}
static void tile_nes(int t, uint8_t *b) { for (int y = 0; y < 8; y++) { uint8_t lo = 0, hi = 0; for (int x = 0; x < 8; x++) { int v = pixel(t, x, y); lo |= (uint8_t)((v & 1) << (7 - x)); hi |= (uint8_t)((v >> 1 & 1) << (7 - x)); } b[y] = lo; b[y + 8] = hi; } }
static void bytes_asm(char *o, size_t cap, const char *et, const uint8_t *b, size_t n)
{
    size_t k = strlen(o); k += (size_t)snprintf(o + k, cap - k, "%s:\n", et);
    for (size_t i = 0; i < n; i += 16) { k += (size_t)snprintf(o + k, cap - k, "    db "); for (size_t j = i; j < i + 16 && j < n; j++) k += (size_t)snprintf(o + k, cap - k, "$%02X%s", b[j], j + 1 < i + 16 && j + 1 < n ? ", " : "\n"); }
}
static int distintos(const uint8_t *a, const uint8_t *b, uint32_t n, uint32_t *pri) { int k = 0; for (uint32_t i = 0; i < n; i++) if (a[i] != b[i]) { if (!k) *pri = i; k++; } return k; }

int main(void)
{
    /* ---------------------------------------------------------------- el 6502, ida y vuelta */
    { int buenas = 0, malas = 0, nulas = 0; srand(777);
      for (int c = 0; c < 256; c++) for (int r = 0; r < 40; r++) {
          uint8_t b[3] = { (uint8_t)c, (uint8_t)rand(), (uint8_t)rand() }, o[4]; char t[64]; uint16_t pc = (uint16_t)(0x8000 + rand() % 0x7000);
          int l = m65_dis(b, 3, pc, t, sizeof t, 0, 0, 0, 0);
          if (!l) { nulas++; continue; }
          const char *e = 0; int k = m65_ensambla(t, pc, 0, 0, o, &e);
          if (k != l || e || memcmp(o, b, (size_t)l)) { if (malas < 5) printf("   mal: %02X %s\n", c, t); malas++; } else buenas++;
      }
      printf("   6502: %d de ida y vuelta, %d mal, %d no oficiales\n", buenas, malas, nulas);
      CHECK(buenas == 151 * 40 && !malas && nulas == 105 * 40);
      uint8_t o[4]; const char *e = 0;
      CHECK(m65_ensambla("lda $10", 0x8000, 0, 0, o, &e) == 2 && o[0] == 0xA5 && o[1] == 0x10);
      CHECK(m65_ensambla("lda $0010", 0x8000, 0, 0, o, &e) == 3 && o[0] == 0xAD && o[1] == 0x10 && o[2] == 0x00);
      CHECK(m65_ensambla("LDA ($10),Y", 0x8000, 0, 0, o, &e) == 2 && o[0] == 0xB1);
      CHECK(m65_ensambla("lda #>$1234", 0x8000, 0, 0, o, &e) == 2 && o[0] == 0xA9 && o[1] == 0x12);
      CHECK(m65_ensambla("asl", 0x8000, 0, 0, o, &e) == 1 && o[0] == 0x0A);
      CHECK(m65_ensambla("bne $8100", 0x8000, 0, 0, o, &e) == 2 && e);   /* no llega */
      uint8_t nop_ilegal[2] = { 0x04, 0x10 }; char t[32]; CHECK(m65_dis(nop_ilegal, 2, 0x8000, t, sizeof t, 0, 0, 0, 0) == 0); }

    /* ---------------------------------------------------------------- un cartucho */
    static char fuente[131072];
    snprintf(fuente, sizeof fuente, "%s", FUENTE);
    { uint8_t esc[16 * 16]; for (int t = 0; t < 16; t++) tile_nes(t, esc + t * 16);
      size_t k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $001010\n    org $9000\n");
      bytes_asm(fuente, sizeof fuente, "Escondidos", esc, sizeof esc);
      const char *tx = "UN TEXTO QUE NO ES UN DIBUJO: 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ, Y MAS LETRAS.";
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $001210\n    org $9200\n");
      bytes_asm(fuente, sizeof fuente, "Textos", (const uint8_t *)tx, strlen(tx));
      uint8_t mapa[128]; for (int i = 0; i < 128; i++) mapa[i] = (uint8_t)(0x20 + i);
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $001310\n    org $9300\n");
      bytes_asm(fuente, sizeof fuente, "Mapa", mapa, sizeof mapa);
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $00800A\n    org $FFFA\n    dw Nmi, Inicio, Irq\n");
      /* el CHR: el tile 0 vacio, del 1 al 16 los dibujos; el resto vacio */
      uint8_t chr[17 * 16]; memset(chr, 0, sizeof chr); for (int t = 0; t < 16; t++) tile_nes((t + 5) % 16, chr + 16 + t * 16);
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $008010\n");
      bytes_asm(fuente, sizeof fuente, "Chr", chr, sizeof chr); }
    es_escribe(0, "prueba.asm", (const uint8_t *)fuente, (uint32_t)strlen(fuente));
    static uint8_t rom[16 + 32768 + 8192]; static uint8_t escrito[sizeof rom / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_6502; e.big = 0; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom); memset(rom + 0x8010 + 17 * 16, 0, 8192 - 17 * 16);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    CHECK(rom[0x800A] != 0xFF && rom[0x800C] == 0x00 && rom[0x800D] == 0x80);   /* el vector de arranque: $8000 */
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_NES, rom, sizeof rom, "Prueba de NES", "anio: 2026\n", &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; graficos %u (%u tiles, %u vistos); %u sprites, %u fondos, %u paletas, %u musicas\n",
           r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.tiles_rom, r.tiles_vistos, r.sprites, r.fondos, r.paletas, r.musicas);
    CHECK(!x && r.identica && r.codigo_archivos == 6 && r.fondos >= 1);
    const char *p0 = texto("codigo/prg_00.asm"), *p3 = texto("codigo/prg_03.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n----\n%s\n", p0, p3, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n", texto("mapa.txt")); }
    static const char *const DEBEN[] = { "juego.txt", "mapa.txt", "LEEME.txt", "vistas.txt", "cobertura.txt", "codigo/cabecera.asm", "codigo/prg_00.asm", "codigo/prg_03.asm",
                                         "codigo/chr.asm", "tiles/chr_00.png", "fondos/fondo_001.png", "paletas/paletas.png", "vista_previa.png", 0 };
    for (int i = 0; DEBEN[i]; i++) { int k = busca(DEBEN[i]); if (k < 0) printf("   falta %s\n", DEBEN[i]); CHECK(k >= 0); }
    CHECK(strstr(texto("juego.txt"), "consola: NES") && strstr(texto("juego.txt"), "mapeador: 0") && strstr(texto("mapa.txt"), "consola: nes"));
    CHECK(strstr(p0, "    org $8000") && strstr(p3, "    org $E000") && strstr(p3, "; los vectores"));
    CHECK(strstr(texto("codigo/chr.asm"), "incpng \"tiles/chr_00.png\", nes, 512") != 0);
    /* lo que solo se ve explorando: SELECT lleva a Secreto */
    CHECK(strstr(cob, "explorando por ramas") && !strstr(cob, " 0 dieron c\303\263digo nuevo"));
    /* las tablas: el truco de rts (con su estado al que no se llega), jmp ($0010) y el despachador */
    CHECK(strstr(p0, "; tabla de saltos (3 direcciones, menos 1: el truco de rts)") && strstr(p0, "    dw L00_") && strstr(p0, "-1\n"));
    CHECK(strstr(p0, "; tabla de saltos (4 direcciones)") != 0);
    CHECK(strstr(p0, "jsr L00_") && strstr(cob, "detr\303\241s de un despachador: 1"));
    CHECK(strstr(p0, "lda #$55") != 0);                                  /* Nunca */
    CHECK(strstr(p0, "lda #$33") != 0);                                  /* Caso3 */
    CHECK(strstr(p0, "lda #$44") != 0);                                  /* Arr3 */
    CHECK(strstr(p0, "lda #$66") && strstr(p0, "rti"));                   /* Irq, por su vector */
    CHECK(strstr(cob, "tablas de saltos (rts, jmp (zp), despachadores): 3") && strstr(cob, "que llevan a c\303\263digo no ejecutado: 1"));
    CHECK(strstr(p0, "jmp ($0010)") && strstr(p0, "lda $20") && strstr(p0, "sta $0200") == 0);
    /* los graficos que no se vieron: los 16 de Escondidos; el texto y el mapa, no */
    { int n = 0; for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "tiles/parece_")) n++; CHECK(n == 1); }
    CHECK(busca("tiles/parece_001010.png") >= 0 && strstr(texto("codigo/prg_00.asm"), "incpng \"tiles/parece_001010.png\", nes, 16"));
    deco_res_libera(&r);
    /* la carpeta da la misma ROM */
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == sizeof rom && !memcmp(r.rom_hecha, rom, sizeof rom) && !strcmp(r.rom_nombre, "reconstruida.nes"));
    deco_res_libera(&r);
    /* el codigo: un valor cambiado llega a la ROM */
    { int k = busca("codigo/prg_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      uint8_t *orig = malloc(A[k].n); uint32_t on = A[k].n; memcpy(orig, A[k].d, on);
      char *p = strstr(t, "lda #$55"); CHECK(p != 0);
      if (p) p[7] = '6';
      es_escribe(0, "codigo/prg_00.asm", (uint8_t *)t, (uint32_t)strlen(t));
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
      CHECK(!x && !r.identica && kd == 1 && r.rom_hecha[pri] == 0x56 && rom[pri] == 0x55);
      deco_res_libera(&r);
      es_escribe(0, "codigo/prg_00.asm", orig, on); free(orig); free(t); }
    /* un pixel cambiado en el fondo va a su tile del CHR */
    { int k = busca("fondos/fondo_001.png"); uint32_t w, h; const char *e = 0; uint32_t *px = k >= 0 ? deco_png_lee(A[k].d, A[k].n, &w, &h, &e) : 0;
      CHECK(px != 0);
      if (px) {
          uint32_t i = 1; while (i < 8 && px[i] == px[0]) i++;                /* otro color del mismo tile (el de arriba a la izquierda) */
          uint32_t y0 = 0; while (i == 8 && y0 < 7) { y0++; for (i = 0; i < 8 && px[y0 * w + i] == px[0]; i++) { } }
          px[0] = px[y0 * w + (i < 8 ? i : 0)];
          uint32_t n; uint8_t *d = deco_png_hace(px, w, h, &n); es_escribe(0, "fondos/fondo_001.png", d, n); free(d); free(px);
          memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
          uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
          printf("   fondo cambiado: %d bytes distintos (en %05X); %s\n", kd, pri, err);
          CHECK(!x && r.cambios == 1 && kd >= 1 && kd <= 2 && pri >= 0x8010 && pri < 0x8010 + 2 * 16);
          deco_res_libera(&r);
      } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_777] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
