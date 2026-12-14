/* SOMA_779_DECO_SNES: el Deconstructor de la Super Nintendo en el anfitrion.
 *  - el 65C816: las 256 instrucciones con operandos al azar y las banderas M y X al azar, de ida (bytes -> texto) y vuelta
 *    (texto -> bytes); el tamano de los inmediatos y de las direcciones va en las cifras;
 *  - un cartucho LoROM de 64 KB hecho con el propio ensamblador, con lo que los 30 segundos no ven: lo que hace el boton L (lo
 *    encuentra la exploracion), un caso imposible en una tabla de jmp (tabla,x), otro en una del truco de rts (lda tabla,x / pha
 *    / rts: las direcciones menos 1), otro en una de punteros (sta puntero / jmp (puntero)), la rutina del vector COP que nadie
 *    llama (con rep/sep: los inmediatos de 16 y de 8 bits tienen que salir bien sin haberse ejecutado), 16 tiles que nunca se
 *    cargan (parece_) y un texto y un mapa de tiles que no deben salir. La carpeta vuelve a dar la misma ROM; un cambio en el
 *    codigo llega a la ROM con la suma de la cabecera rehecha; un pixel cambiado en el fondo llega a su tile. */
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
    "    rom $000000\n    org $008000\n"
    "Inicio:\n    sei\n    clc\n    xce\n    phk\n    plb\n    rep #$38\n    ldx #$1FFF\n    txs\n    lda #$0000\n    tcd\n    sep #$20\n"
    "    lda #$8F\n    sta $2100\n    stz $4200\n"
    /* la paleta, a la CGRAM */
    "    stz $2121\n    stz $4300\n    lda #$22\n    sta $4301\n    ldx #Paleta\n    stx $4302\n    lda #^Paleta\n    sta $4304\n    ldx #$0020\n    stx $4305\n    lda #$01\n    sta $420B\n"
    /* los tiles, a la VRAM (palabra $0010: el tile 1) */
    "    lda #$80\n    sta $2115\n    ldx #$0010\n    stx $2116\n    lda #$01\n    sta $4300\n    lda #$18\n    sta $4301\n    ldx #Tiles\n    stx $4302\n    lda #^Tiles\n    sta $4304\n"
    "    ldx #$0080\n    stx $4305\n    lda #$01\n    sta $420B\n"
    /* el mapa del fondo en la palabra $1000: tiles 1 a 4 */
    "    ldx #$1000\n    stx $2116\n    ldx #$0000\n"
    "Llena:\n    txa\n    and #$03\n    inc a\n    sta $2118\n    stz $2119\n    inx\n    cpx #$0400\n    bne Llena\n"
    "    lda #$01\n    sta $2105\n    lda #$10\n    sta $2107\n    stz $210B\n    lda #$01\n    sta $212C\n"
    "    stz $10\n    stz $14\n    lda #$0F\n    sta $2100\n    lda #$81\n    sta $4200\n    cli\n"
    "Bucle:\n    lda $10\n    beq Bucle\n    stz $10\n"
    "    rep #$20\n    lda $4218\n    sta $12\n    sep #$20\n"
    "    lda $12\n    and #$20\n    beq NoSecreto\n    jsr Secreto\n"
    "NoSecreto:\n    rep #$20\n    lda $12\n    xba\n    and #$0003\n    asl a\n    tax\n    sep #$20\n    jmp (Saltos,x)\n"
    "Saltos:\n    dw Caso0, Caso1, Caso2, Caso3\n"
    "Caso0:\n    inc $20\n    bra Sigue\n"
    "Caso1:\n    inc $21\n    bra Sigue\n"
    "Caso2:\n    inc $22\n    bra Sigue\n"
    "Caso3:\n    lda #$33\n    sta $28\n    bra Sigue\n"
    "Sigue:\n    inc $14\n    rep #$20\n    lda $14\n    and #$0001\n    asl a\n    tax\n    lda Rts,x\n    pha\n    rts\n"
    "Rts:\n    dw Rts0-1, Rts1-1, Rts2-1\n"
    "Rts0:\n    sep #$20\n    jmp Paso3\n"
    "Rts1:\n    sep #$20\n    inc $23\n    jmp Paso3\n"
    "Rts2:\n    sep #$20\n    lda #$44\n    sta $29\n    jmp Paso3\n"
    "Paso3:\n    rep #$20\n    lda $14\n    and #$0001\n    asl a\n    tax\n    lda Punteros,x\n    sta $16\n    sep #$20\n    jmp ($0016)\n"
    "Punteros:\n    dw Pun0, Pun1, Pun2\n"
    "Pun0:\n    jmp Bucle\n"
    "Pun1:\n    inc $24\n    jmp Bucle\n"
    "Pun2:\n    lda #$66\n    sta $2A\n    jmp Bucle\n"
    "Secreto:\n    rep #$20\n    lda #$1234\n    sta $30\n    sep #$20\n    lda #$77\n    sta $26\n    rts\n"
    "Nmi:\n    rep #$20\n    pha\n    sep #$20\n    lda $4210\n    lda #$01\n    sta $10\n    rep #$20\n    pla\n    rti\n"
    "Nunca:\n    rep #$30\n    lda #$4321\n    ldx #$5678\n    sep #$30\n    lda #$55\n    ldx #$9A\n    rti\n"
    "Paleta:\n    dw $0000, $7FFF, $001F, $03E0, $7C00, $03FF, $7C1F, $7FE0, $294A, $56B5, $0010, $0200, $4000, $0210, $4010, $4200\n";

static int pixel(int t, int x, int y)
{
    if (t < 12) {
        int b = t / 4, q = t % 4, X = x + (q & 1) * 8, Y = y + (q >> 1) * 8, r2 = b == 0 ? 49 : b == 1 ? 36 : 56;
        int dx = 2 * X - 15, dy = 2 * Y - 15, d = (dx * dx + dy * dy) / 4;
        if (d > r2) return 0;
        if (d > r2 - 12) return 3 + b;
        if (dx < -2 && dy < -2 && d < 12) return 1;
        return 6 + b * 2;
    }
    int alto = 2 + ((x + t) % 4 == 0);
    if (y < alto) return 11;
    if (y == alto) return 3;
    return y == 6 && (x + t) % 4 < 2 ? 0 : 12;
}
static void tile_snes(int t, int otros, uint8_t *b)
{
    memset(b, 0, 32);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        int c = pixel(t, x, y); if (otros && c) c = c % 15 + 1;
        for (int p = 0; p < 4; p++) if (c >> p & 1) b[(p >> 1) * 16 + y * 2 + (p & 1)] |= (uint8_t)(1 << (7 - x));
    }
}
static void bytes_asm(char *o, size_t cap, const char *et, const uint8_t *b, size_t n)
{
    size_t k = strlen(o); if (et) k += (size_t)snprintf(o + k, cap - k, "%s:\n", et);
    for (size_t i = 0; i < n; i += 16) { k += (size_t)snprintf(o + k, cap - k, "    db "); for (size_t j = i; j < i + 16 && j < n; j++) k += (size_t)snprintf(o + k, cap - k, "$%02X%s", b[j], j + 1 < i + 16 && j + 1 < n ? ", " : "\n"); }
}
static int distintos(const uint8_t *a, const uint8_t *b, uint32_t n, uint32_t *pri) { int k = 0; for (uint32_t i = 0; i < n; i++) if (a[i] != b[i]) { if (!k) *pri = i; k++; } return k; }
static int una(const char *t, uint32_t pc, const uint8_t *b, int n)
{
    uint8_t o[8]; const char *e = 0; int k = m816_ensambla(t, pc, 0, 0, o, &e);
    if (k != n || e || memcmp(o, b, (size_t)n)) { printf("   mal: \"%s\" (%d bytes%s%s)\n", t, k, e ? ": " : "", e ? e : ""); return 0; }
    return 1;
}

int main(void)
{
    /* ---------------------------------------------------------------- el 65C816, ida y vuelta */
    { int buenas = 0, malas = 0; srand(779);
      for (int c = 0; c < 256; c++) for (int r = 0; r < 24; r++) {
          uint8_t b[4] = { (uint8_t)c, (uint8_t)rand(), (uint8_t)rand(), (uint8_t)rand() }, o[4]; char t[64];
          uint32_t pc = (uint32_t)(rand() & 0xFF) << 16 | (uint32_t)(0x8000 + rand() % 0x7000); int m8 = rand() & 1, x8 = rand() & 1;
          int l = m816_dis(b, 4, pc, m8, x8, t, sizeof t, 0, 0, 0, 0);
          const char *e = 0; int n = l ? m816_ensambla(t, pc, 0, 0, o, &e) : 0;
          if (!l || n != l || e || memcmp(o, b, (size_t)l)) { if (malas < 5) printf("   mal: %02X %s\n", c, t); malas++; } else buenas++;
      }
      printf("   65C816: 256 instrucciones, %d de ida y vuelta, %d mal\n", buenas, malas);
      CHECK(!malas && buenas == 256 * 24);
      static const uint8_t I1[] = { 0xA9, 0x12 }, I2[] = { 0xA9, 0x34, 0x12 }, I3[] = { 0xAF, 0x34, 0x12, 0x7E }, I4[] = { 0x54, 0x7F, 0x7E }, I5[] = { 0x22, 0x00, 0x80, 0x80 },
                           I6[] = { 0x7C, 0x34, 0x12 }, I7[] = { 0xB3, 0x12 }, I8[] = { 0xB7, 0x12 }, I9[] = { 0xDC, 0x34, 0x12 }, I10[] = { 0xC2, 0x30 }, I11[] = { 0xA5, 0x12 },
                           I12[] = { 0xBF, 0x56, 0x34, 0x12 }, I13[] = { 0xD4, 0x12 }, I14[] = { 0x80, 0xFE }, I15[] = { 0x0A };
      CHECK(una("lda #$12", 0x8000, I1, 2) && una("LDA #$1234", 0x8000, I2, 3) && una("lda $7E1234", 0x8000, I3, 4) && una("mvn $7E,$7F", 0x8000, I4, 3));
      CHECK(una("jsl $808000", 0x8000, I5, 4) && una("jmp ($1234,x)", 0x8000, I6, 3) && una("lda ($12,s),y", 0x8000, I7, 2) && una("lda [$12],y", 0x8000, I8, 2));
      CHECK(una("jml [$1234]", 0x8000, I9, 3) && una("rep #$30", 0x8000, I10, 2) && una("lda $12", 0x8000, I11, 2) && una("lda $123456,x", 0x8000, I12, 4));
      CHECK(una("pei ($12)", 0x8000, I13, 2) && una("bra $8000", 0x808000, I14, 2) && una("asl a", 0x8000, I15, 1));
      uint8_t o[8]; const char *e = 0; char t[64];
      CHECK(m816_ensambla("bra $9000", 0x808000, 0, 0, o, &e) == 2 && e);  /* no llega */
      uint8_t x16[3] = { 0xA2, 0x34, 0x12 }; CHECK(m816_dis(x16, 3, 0x8000, 1, 0, t, sizeof t, 0, 0, 0, 0) == 3 && !strcmp(t, "ldx #$1234"));
      CHECK(m816_dis(x16, 3, 0x8000, 0, 1, t, sizeof t, 0, 0, 0, 0) == 2 && !strcmp(t, "ldx #$34"));
      uint8_t br[2] = { 0xD0, 0xFE }; uint32_t d = 0; int fl = 0;
      CHECK(m816_dis(br, 2, 0x7E8123, 1, 1, t, sizeof t, 0, 0, &d, &fl) == 2 && d == 0x7E8123 && fl == DECO_FL_SI);
      uint8_t jl[4] = { 0x5C, 0x56, 0x34, 0x12 }; CHECK(m816_dis(jl, 4, 0x8000, 1, 1, t, sizeof t, 0, 0, &d, &fl) == 4 && d == 0x123456 && fl == DECO_FL_SALTO && !strcmp(t, "jml $123456")); }

    /* ---------------------------------------------------------------- un cartucho */
    static char fuente[262144];
    snprintf(fuente, sizeof fuente, "%s", FUENTE);
    { uint8_t vis[4 * 32]; for (int t = 0; t < 4; t++) tile_snes(t + 4, 0, vis + t * 32);
      bytes_asm(fuente, sizeof fuente, "Tiles", vis, sizeof vis);
      size_t k = strlen(fuente);
      snprintf(fuente + k, sizeof fuente - k, "    rom $007FC0\n    org $00FFC0\n"
               "    db $50, $52, $55, $45, $42, $41, $20, $44, $45, $43, $4F, $20, $53, $4E, $45, $53, $20, $53, $4F, $4D, $41\n"   /* PRUEBA DECO SNES SOMA */
               "    db $20, $00, $07, $00, $01, $00, $00, $FF, $FF, $00, $00\n"
               "    dw $0000, $0000, Nunca, $0000, $0000, Nmi, $0000, $0000\n"
               "    dw $0000, $0000, $0000, $0000, $0000, Nmi, Inicio, $0000\n");
      uint8_t esc[16 * 32]; for (int t = 0; t < 16; t++) tile_snes(t, 1, esc + t * 32);   /* otros colores: no son los bytes de los que se ven */
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $008000\n    org $018000\n");
      bytes_asm(fuente, sizeof fuente, "Escondidos", esc, sizeof esc);
      const char *tx = "UN TEXTO QUE NO ES UN DIBUJO: 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ, Y MAS LETRAS.";
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $008400\n    org $018400\n");
      bytes_asm(fuente, sizeof fuente, "Textos", (const uint8_t *)tx, strlen(tx));
      uint8_t mapa[256]; for (int i = 0; i < 128; i++) { mapa[i * 2] = (uint8_t)(i + 1); mapa[i * 2 + 1] = 0; }
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $008500\n    org $018500\n");
      bytes_asm(fuente, sizeof fuente, "Mapa", mapa, sizeof mapa); }
    es_escribe(0, "prueba.asm", (const uint8_t *)fuente, (uint32_t)strlen(fuente));
    static uint8_t rom[65536]; static uint8_t escrito[sizeof rom / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_65816; e.big = 0; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    deco_snes_sumas(rom, sizeof rom);
    CHECK((uint16_t)(rom[0x7FDC] | rom[0x7FDD] << 8) == (uint16_t)~(rom[0x7FDE] | rom[0x7FDF] << 8) && (rom[0x7FDE] | rom[0x7FDF]));
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_SNES, rom, sizeof rom, "Prueba de Super Nintendo", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; graficos %u (%u tiles, %u vistos, %u fuera); %u sprites, %u fondos, %u paletas, %u musicas\n",
           r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.tiles_rom, r.tiles_vistos, r.tiles_fuera, r.sprites, r.fondos, r.paletas, r.musicas);
    CHECK(!x && r.identica && r.codigo_archivos == 2 && r.fondos >= 1 && r.graficos >= 2);
    const char *b0 = texto("codigo/banco_00.asm"), *b1 = texto("codigo/banco_01.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n", b0, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n", texto("mapa.txt"), texto("juego.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: Super Nintendo") && strstr(texto("juego.txt"), "(bien)") && strstr(texto("juego.txt"), "LoROM") && strstr(texto("mapa.txt"), "sumas: si"));
    CHECK(strstr(b0, "    org $008000") && strstr(b0, "incpng \"tiles/rom_") && strstr(b0, "\", snes, 4") && strstr(b0, "; la cabecera:") && strstr(b1, "    org $018000"));
    CHECK(strstr(b0, "incpal \"paletas/rom_") && busca("paletas/paletas.png") >= 0);
    /* lo que solo se ve explorando: el boton L */
    CHECK(strstr(cob, "explorando por ramas") && !strstr(cob, " 0 dieron c\303\263digo nuevo") && strstr(b0, "lda #$77"));
    /* las tablas */
    CHECK(strstr(b0, "lda #$33") && strstr(b0, "jmp ($") && strstr(b0, "dw L00_"));        /* Caso3, en la tabla de jmp (tabla,x) */
    CHECK(strstr(b0, "lda #$44") && strstr(b0, "-1    ; tabla de saltos (truco de rts"));   /* Rts2 */
    CHECK(strstr(b0, "lda #$66") != 0);                                                     /* Pun2, de la tabla de punteros */
    /* el vector COP: nadie lo llama, y sus inmediatos salen de 16 y de 8 bits por rep y sep */
    CHECK(strstr(b0, "lda #$4321") && strstr(b0, "ldx #$5678") && strstr(b0, "lda #$55") && strstr(b0, "ldx #$9A") && strstr(cob, "llevan a c\303\263digo no ejecutado: 1"));
    CHECK(strstr(cob, "tablas de saltos (jmp/jsr (tabla,x), el truco de rts y jmp (puntero)): 3"));
    CHECK(strstr(b0, "dw L00_") && strstr(b0, "; vector") && strstr(b0, "xce") && strstr(b0, "sta $420B"));
    /* los graficos que no se vieron: los 16 de Escondidos; el texto y el mapa, no */
    { int n = 0; for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "tiles/parece_")) n++; CHECK(n == 1); }
    CHECK(busca("tiles/parece_008000.png") >= 0 && strstr(b1, "incpng \"tiles/parece_008000.png\", snes, 16"));
    deco_res_libera(&r);
    /* la carpeta da la misma ROM */
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == sizeof rom && !memcmp(r.rom_hecha, rom, sizeof rom) && !strcmp(r.rom_nombre, "reconstruida.sfc"));
    deco_res_libera(&r);
    /* el codigo: un valor cambiado llega a la ROM, y la suma de la cabecera se rehace */
    { int k = busca("codigo/banco_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      uint8_t *orig = malloc(A[k].n); uint32_t on = A[k].n; memcpy(orig, A[k].d, on);
      char *p = strstr(t, "lda #$55"); CHECK(p != 0);
      if (p) p[7] = '6';
      es_escribe(0, "codigo/banco_00.asm", (uint8_t *)t, (uint32_t)strlen(t));
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
      printf("   un byte cambiado: %d bytes distintos (el primero en %04X)\n", kd, pri);
      CHECK(!x && !r.identica && kd >= 2 && kd <= 5 && r.rom_hecha[pri] == 0x56 && rom[pri] == 0x55);
      if (!x) { uint16_t s = 0; for (uint32_t i = 0; i < sizeof rom; i++) { uint8_t v = r.rom_hecha[i]; if (i >= 0x7FDC && i < 0x7FE0) v = i < 0x7FDE ? 0xFF : 0x00; s = (uint16_t)(s + v); }
                CHECK(s == (uint16_t)(r.rom_hecha[0x7FDE] | r.rom_hecha[0x7FDF] << 8) && (uint16_t)~s == (uint16_t)(r.rom_hecha[0x7FDC] | r.rom_hecha[0x7FDD] << 8)); }
      deco_res_libera(&r);
      es_escribe(0, "codigo/banco_00.asm", orig, on); free(orig); free(t); }
    /* un pixel cambiado en el fondo va a su tile */
    { int k = busca("fondos/fondo_001.png"); uint32_t w, h; const char *e = 0; uint32_t *px = k >= 0 ? deco_png_lee(A[k].d, A[k].n, &w, &h, &e) : 0;
      CHECK(px != 0);
      if (px) {
          uint32_t i = 1; while (i < 8 && px[i] == px[0]) i++;
          uint32_t y0 = 0; while (i == 8 && y0 < 7) { y0++; for (i = 0; i < 8 && px[y0 * w + i] == px[0]; i++) { } }
          px[0] = px[y0 * w + (i < 8 ? i : 0)];
          uint32_t n; uint8_t *d = deco_png_hace(px, w, h, &n); es_escribe(0, "fondos/fondo_001.png", d, n); free(d); free(px);
          memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
          uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
          printf("   fondo cambiado: %d bytes distintos (en %04X); %s\n", kd, pri, err);
          CHECK(!x && r.cambios == 1 && kd >= 1 && kd <= 8);
          deco_res_libera(&r);
      } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_779] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
