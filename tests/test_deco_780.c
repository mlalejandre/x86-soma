/* SOMA_780_DECO_PCE: el Deconstructor de la PC Engine en el anfitrion.
 *  - el HuC6280: las 234 instrucciones con operandos al azar, de ida (bytes -> texto) y vuelta (texto -> bytes), y casos sueltos
 *    (tam, tii, tst, bbs, rmb, st0, jmp (tabla,x), (zp), bsr);
 *  - una tarjeta de 16 KB hecha con el propio ensamblador (VDC, VCE, tia, un sprite de 16x16), con lo que los 30 segundos no ven:
 *    lo que hace Select (lo encuentra la exploracion), un caso imposible en una tabla de jmp (tabla,x), otro en una tabla partida
 *    del truco de rts, otro en una de punteros (sta / jmp (puntero)), la rutina del temporizador que nadie llama, 16 tiles que
 *    nunca se cargan (parece_) y un texto y un mapa de tiles que no deben salir. La carpeta vuelve a dar la misma ROM; un cambio en
 *    el codigo llega a la ROM; un pixel cambiado en el fondo llega a su tile y uno del sprite a su patron de 16x16; y un volcado
 *    de la TurboGrafx (los bits al reves) se desmonta derecho y se vuelve a montar como estaba. */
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
    "    rom $000000\n    org $E000\n"
    "Inicio:\n    sei\n    csh\n    cld\n    ldx #$FF\n    txs\n    lda #$FF\n    tam #$01\n    lda #$F8\n    tam #$02\n    lda #$05\n    sta $1402\n"
    /* el VDC: fondo y sprites, la interrupcion del cuadro, mapa de 32x32, la tabla de sprites en $7F00 cada cuadro */
    "    st0 #$05\n    st1 #$C8\n    st2 #$00\n    st0 #$09\n    st1 #$00\n    st2 #$00\n    st0 #$0F\n    st1 #$10\n    st2 #$00\n    st0 #$13\n    st1 #$00\n    st2 #$7F\n"
    /* las paletas: la del fondo (0) y la de los sprites ($100) */
    "    stz $0402\n    stz $0403\n    tia Paleta, $0404, $0020\n    stz $0402\n    lda #$01\n    sta $0403\n    tia PalSpr, $0404, $0020\n"
    /* los tiles 1 a 4 del fondo (palabra $1010) y el patron del sprite (palabra $2000) */
    "    st0 #$00\n    st1 #$10\n    st2 #$10\n    st0 #$02\n    tia Tiles, $0002, $0080\n"
    "    st0 #$00\n    st1 #$00\n    st2 #$20\n    st0 #$02\n    tia Sprite, $0002, $0080\n"
    /* el sprite 0 en la tabla ($7F00): y, x, patron $80, atributos */
    "    st0 #$00\n    st1 #$00\n    st2 #$7F\n    st0 #$02\n    st1 #$A4\n    st2 #$00\n    st1 #$98\n    st2 #$00\n    st1 #$00\n    st2 #$01\n    st1 #$00\n    st2 #$00\n"
    /* el mapa: 1024 casillas con los tiles $101 a $104 */
    "    st0 #$00\n    st1 #$00\n    st2 #$00\n    st0 #$02\n    ldy #$04\n"
    "Mapa1:\n    ldx #$00\n"
    "Mapa2:\n    txa\n    and #$03\n    inc a\n    sta $0002\n    lda #$01\n    sta $0003\n    inx\n    bne Mapa2\n    dey\n    bne Mapa1\n"
    "    stz $10\n    stz $15\n    cli\n"
    "Bucle:\n    lda $10\n    beq Bucle\n    stz $10\n"
    "    lda #$01\n    sta $1000\n    lda #$03\n    sta $1000\n    lda #$01\n    sta $1000\n    lda $1000\n    eor #$FF\n    and #$0F\n    sta $12\n"
    "    stz $1000\n    lda $1000\n    eor #$FF\n    and #$0F\n    sta $13\n"
    "    lda $13\n    and #$04\n    beq NoSecreto\n    jsr Secreto\n"
    "NoSecreto:\n    lda $12\n    lsr a\n    and #$01\n    sta $14\n    lda $12\n    lsr a\n    lsr a\n    and #$02\n    ora $14\n    asl a\n    tax\n    jmp (Saltos,x)\n"
    "Saltos:\n    dw Caso0, Caso1, Caso2, Caso3\n"
    "Caso0:\n    inc $30\n    bra Sigue\n"
    "Caso1:\n    inc $31\n    bra Sigue\n"
    "Caso2:\n    inc $32\n    bra Sigue\n"
    "Caso3:\n    lda #$33\n    sta $28\n    bra Sigue\n"
    "Sigue:\n    inc $15\n    lda $15\n    and #$01\n    tax\n    lda RtsHi,x\n    pha\n    lda RtsLo,x\n    pha\n    rts\n"
    "RtsLo:\n    db <Rts0-1, <Rts1-1, <Rts2-1\n"
    "RtsHi:\n    db >Rts0-1, >Rts1-1, >Rts2-1\n"
    "Rts0:\n    jmp Paso3\n"
    "Rts1:\n    inc $33\n    jmp Paso3\n"
    "Rts2:\n    lda #$44\n    sta $29\n    jmp Paso3\n"
    "Paso3:\n    lda $15\n    and #$01\n    asl a\n    tax\n    lda Pun,x\n    sta $20\n    lda Pun+1,x\n    sta $21\n    jmp ($2020)\n"
    "Pun:\n    dw Pun0, Pun1, Pun2\n"
    "Pun0:\n    jmp Bucle\n"
    "Pun1:\n    inc $34\n    jmp Bucle\n"
    "Pun2:\n    lda #$66\n    sta $2A\n    jmp Bucle\n"
    "Secreto:\n    lda #$77\n    sta $26\n    rts\n"
    "Vbl:\n    pha\n    lda $0000\n    lda #$01\n    sta $10\n    pla\n    rti\n"
    "Nada:\n    rti\n"
    "Nunca:\n    lda #$55\n    sta $2B\n    tii $E000, $2200, $0010\n    rti\n"
    "Paleta:\n    dw $0000, $01FF, $0007, $0038, $01C0, $003F, $01C7, $01F8, $0092, $016D, $0004, $0020, $0100, $0024, $0104, $0120\n"
    "PalSpr:\n    dw $0000, $01C0, $0038, $0007, $01FF, $0092, $0019, $01F8, $016D, $01C7, $0100, $0020, $0004, $0120, $0104, $0024\n";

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
static void tile_pce(int t, int otros, uint8_t *b)
{
    memset(b, 0, 32);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        int c = pixel(t, x, y); if (otros && c) c = c % 15 + 1;
        for (int p = 0; p < 4; p++) if (c >> p & 1) b[(p >> 1) * 16 + y * 2 + (p & 1)] |= (uint8_t)(1 << (7 - x));
    }
}
/* un patron de sprite de 16x16: los cuatro tiles de una bola (0-3) */
static void sprite_pce(uint8_t *b)
{
    memset(b, 0, 128);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        int c = pixel((y >= 8) * 2 + (x >= 8), x & 7, y & 7);
        for (int p = 0; p < 4; p++) if (c >> p & 1) { uint32_t k = (uint32_t)(p * 16 + y) * 2; uint16_t w = (uint16_t)(b[k] | b[k + 1] << 8); w |= (uint16_t)(1 << (15 - x)); b[k] = (uint8_t)w; b[k + 1] = (uint8_t)(w >> 8); }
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
    uint8_t o[8]; const char *e = 0; int k = huc_ensambla(t, (uint16_t)pc, 0, 0, o, &e);
    if (k != n || e || memcmp(o, b, (size_t)n)) { printf("   mal: \"%s\" (%d bytes%s%s)\n", t, k, e ? ": " : "", e ? e : ""); return 0; }
    return 1;
}

int main(void)
{
    /* ---------------------------------------------------------------- el HuC6280, ida y vuelta */
    { int buenas = 0, malas = 0, cuantas = 0; srand(780);
      for (int c = 0; c < 256; c++) { int vale = 0; for (int r = 0; r < 24; r++) {
          uint8_t b[8] = { (uint8_t)c }, o[8]; for (int i = 1; i < 8; i++) b[i] = (uint8_t)rand();
          char t[64]; uint16_t pc = (uint16_t)(0x4000 + rand() % 0xB000);
          int l = huc_dis(b, 8, pc, t, sizeof t, 0, 0, 0, 0); if (!l) break;
          vale = 1;
          const char *e = 0; int n = huc_ensambla(t, pc, 0, 0, o, &e);
          if (n != l || e || memcmp(o, b, (size_t)l)) { if (malas < 5) printf("   mal: %02X %s\n", c, t); malas++; } else buenas++;
      } cuantas += vale; }
      printf("   HuC6280: %d instrucciones, %d de ida y vuelta, %d mal\n", cuantas, buenas, malas);
      CHECK(!malas && cuantas == 234 && buenas == 234 * 24);
      static const uint8_t I1[] = { 0x53, 0x04 }, I2[] = { 0x73, 0x00, 0xE0, 0x00, 0x22, 0x10, 0x00 }, I3[] = { 0x83, 0x12, 0x34 }, I4[] = { 0x93, 0x12, 0x34, 0x22 },
                           I5[] = { 0x8F, 0x20, 0xFD }, I6[] = { 0x57, 0x20 }, I7[] = { 0x03, 0x05 }, I8[] = { 0x7C, 0x00, 0xE1 }, I9[] = { 0xB2, 0x20 }, I10[] = { 0x44, 0x00 };
      CHECK(una("tam #$04", 0xE000, I1, 2) && una("tii $E000, $2200, $0010", 0xE000, I2, 7) && una("tst #$12, $34", 0xE000, I3, 3) && una("tst #$12, $2234", 0xE000, I4, 4));
      CHECK(una("bbs0 $20, $E000", 0xE000, I5, 3) && una("rmb5 $20", 0xE000, I6, 2) && una("st0 #$05", 0xE000, I7, 2) && una("jmp ($E100,x)", 0xE000, I8, 3));
      CHECK(una("lda ($20)", 0xE000, I9, 2) && una("bsr $E002", 0xE000, I10, 2));
      uint8_t o[8]; const char *e = 0;
      CHECK(huc_ensambla("bra $E100", 0xE000, 0, 0, o, &e) == 2 && e); }

    /* ---------------------------------------------------------------- una tarjeta */
    static char fuente[262144];
    snprintf(fuente, sizeof fuente, "%s", FUENTE);
    { uint8_t vis[4 * 32]; for (int t = 0; t < 4; t++) tile_pce(t + 4, 0, vis + t * 32);
      bytes_asm(fuente, sizeof fuente, "Tiles", vis, sizeof vis);
      uint8_t spr[128]; sprite_pce(spr); bytes_asm(fuente, sizeof fuente, "Sprite", spr, sizeof spr);
      size_t k = strlen(fuente);
      snprintf(fuente + k, sizeof fuente - k, "    rom $001FF6\n    org $FFF6\n    dw Nada, Vbl, Nunca, Nada, Inicio\n");
      uint8_t esc[16 * 32]; for (int t = 0; t < 16; t++) tile_pce(t, 1, esc + t * 32);
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $002000\n    org $4000\n");
      bytes_asm(fuente, sizeof fuente, "Escondidos", esc, sizeof esc);
      const char *tx = "UN TEXTO QUE NO ES UN DIBUJO: 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ, Y MAS LETRAS.";
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $002400\n    org $4400\n");
      bytes_asm(fuente, sizeof fuente, "Textos", (const uint8_t *)tx, strlen(tx));
      uint8_t mapa[256]; for (int i = 0; i < 128; i++) { mapa[i * 2] = (uint8_t)(i + 1); mapa[i * 2 + 1] = 0; }
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $002500\n    org $4500\n");
      bytes_asm(fuente, sizeof fuente, "Mapa", mapa, sizeof mapa); }
    es_escribe(0, "prueba.asm", (const uint8_t *)fuente, (uint32_t)strlen(fuente));
    static uint8_t rom[16384]; static uint8_t escrito[sizeof rom / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_HUC; e.big = 0; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_PCE, rom, sizeof rom, "Prueba de PC Engine", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; graficos %u (%u tiles, %u vistos, %u fuera); %u sprites, %u fondos, %u paletas, %u musicas\n",
           r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.tiles_rom, r.tiles_vistos, r.tiles_fuera, r.sprites, r.fondos, r.paletas, r.musicas);
    CHECK(!x && r.identica && r.codigo_archivos == 2 && r.fondos >= 1 && r.sprites >= 1 && r.graficos >= 3);
    const char *b0 = texto("codigo/banco_00.asm"), *b1 = texto("codigo/banco_01.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n", b0, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n%s\n", texto("mapa.txt"), texto("juego.txt"), texto("vistas.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: PC Engine") && strstr(texto("mapa.txt"), "cpu: huc6280") && !strstr(texto("mapa.txt"), "bits:"));
    CHECK(strstr(b0, "    org $E000") && strstr(b0, "incpng \"tiles/rom_") && strstr(b0, "\", snes, 4") && strstr(b0, "\", pcespr, 1") && strstr(b0, "; los vectores"));
    CHECK(strstr(b0, "incpal \"paletas/rom_") && busca("paletas/paletas.png") >= 0 && strstr(texto("vistas.txt"), "\" pcespr"));
    /* lo que solo se ve explorando: Select */
    CHECK(strstr(cob, "explorando por ramas") && !strstr(cob, " 0 dieron c\303\263digo nuevo") && strstr(b0, "lda #$77"));
    /* las tablas */
    CHECK(strstr(b0, "lda #$33") && strstr(b0, "jmp ($E") && strstr(b0, "dw L00_"));        /* Caso3, en la tabla de jmp (tabla,x) */
    CHECK(strstr(b0, "lda #$44") && strstr(b0, "db <L00_") && strstr(b0, "db >L00_"));      /* Rts2, en la tabla partida del truco de rts */
    CHECK(strstr(b0, "lda #$66") != 0);                                                     /* Pun2, de la tabla de punteros */
    CHECK(strstr(b0, "lda #$55") && strstr(b0, "tii $E000, $2200, $0010") && strstr(cob, "llevan a c\303\263digo no ejecutado: 2"));   /* el temporizador (y el rti de IRQ2 y NMI) */
    CHECK(strstr(cob, "el truco de rts): 3"));
    CHECK(strstr(b0, "st0 #$05") && strstr(b0, "tia $E") && strstr(b0, "tam #$02") && strstr(b0, "csh"));
    /* los graficos que no se vieron: los 16 de Escondidos; el texto y el mapa, no */
    { int n = 0; for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "tiles/parece_")) n++; CHECK(n == 1); }
    CHECK(busca("tiles/parece_002000.png") >= 0 && strstr(b1, "incpng \"tiles/parece_002000.png\", snes, 16"));
    deco_res_libera(&r);
    /* la carpeta da la misma ROM */
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == sizeof rom && !memcmp(r.rom_hecha, rom, sizeof rom) && !strcmp(r.rom_nombre, "reconstruida.pce"));
    deco_res_libera(&r);
    /* el codigo: un valor cambiado llega a la ROM */
    { int k = busca("codigo/banco_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      uint8_t *orig = malloc(A[k].n); uint32_t on = A[k].n; memcpy(orig, A[k].d, on);
      char *p = strstr(t, "lda #$55"); CHECK(p != 0);
      if (p) p[7] = '6';
      es_escribe(0, "codigo/banco_00.asm", (uint8_t *)t, (uint32_t)strlen(t));
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
      printf("   un byte cambiado: %d bytes distintos (el primero en %04X)\n", kd, pri);
      CHECK(!x && !r.identica && kd == 1 && r.rom_hecha[pri] == 0x56 && rom[pri] == 0x55);
      deco_res_libera(&r);
      es_escribe(0, "codigo/banco_00.asm", orig, on); free(orig); free(t); }
    /* un pixel cambiado en el fondo va a su tile, y uno del sprite a su patron de 16x16 */
    for (int cual = 0; cual < 2; cual++) {
      int k = busca(cual ? "sprites/sprite_001.png" : "fondos/fondo_001.png"); uint32_t w, h; const char *e = 0; uint32_t *px = k >= 0 ? deco_png_lee(A[k].d, A[k].n, &w, &h, &e) : 0;
      uint8_t *antes = k >= 0 ? malloc(A[k].n) : 0; uint32_t antes_n = k >= 0 ? A[k].n : 0; if (antes) memcpy(antes, A[k].d, antes_n);
      CHECK(px != 0);
      if (px) {
          uint32_t i0 = cual ? 7 * w + 7 : 0;
          uint32_t i = 1; while (i < 8 && px[i0 + i] == px[i0]) i++;
          px[i0] = px[i0 + (i < 8 ? i : 1)] != px[i0] ? px[i0 + (i < 8 ? i : 1)] : (px[i0] ^ 0x00FFFFFFu);
          if (cual) { uint32_t q = 0; while (q < w * h && (px[q] == 0xFFFF00FFu || q == i0)) q++; if (q < w * h) px[i0] = px[q] != px[i0] ? px[q] : px[i0]; }
          uint32_t n; uint8_t *d = deco_png_hace(px, w, h, &n); es_escribe(0, cual ? "sprites/sprite_001.png" : "fondos/fondo_001.png", d, n); free(d); free(px);
          memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
          uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
          printf("   %s cambiado: %d bytes distintos (en %04X); %s\n", cual ? "sprite" : "fondo", kd, pri, err);
          CHECK(!x && r.cambios == 1 && kd >= 1 && kd <= 8);
          deco_res_libera(&r);
          es_escribe(0, cual ? "sprites/sprite_001.png" : "fondos/fondo_001.png", antes, antes_n);
      }
      free(antes); }
    /* un volcado de la TurboGrafx (los bits al reves): se desmonta derecho y se monta como estaba */
    { static uint8_t rev[sizeof rom]; for (uint32_t i = 0; i < sizeof rom; i++) { uint8_t v = rom[i], q = 0; for (int b = 0; b < 8; b++) if (v >> b & 1) q |= (uint8_t)(0x80 >> b); rev[i] = q; }
      for (int i = 0; i < nA; i++) free(A[i].d);
      nA = 0;
      x = deco_deshace(DECO_PCE, rev, sizeof rev, "Prueba al reves", 0, &ES, &r, err, sizeof err);
      if (x) printf("   deshace (al reves): %d %s\n", x, err);
      CHECK(!x && r.identica && strstr(texto("mapa.txt"), "bits: al reves") && strstr(texto("codigo/banco_00.asm"), "lda #$77") && strstr(texto("juego.txt"), "TurboGrafx"));
      deco_res_libera(&r);
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      CHECK(!x && r.identica && r.rom_hecha && !memcmp(r.rom_hecha, rev, sizeof rev));
      deco_res_libera(&r); }
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_780] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
