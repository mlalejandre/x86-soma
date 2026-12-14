/* SOMA_784_DECO_MSX: el Deconstructor del MSX en el anfitrion, con la C-BIOS de third_party. Un MegaROM de Konami de 128 KB hecho
 * con el propio ensamblador: el banco 0 fijo en $4000 con la cabecera AB, los patrones en el banco 2 (que el programa pone en $8000)
 * y una rutina en el banco 3 (en $A000), el modo grafico I del TMS9918 con un sprite de 16x16, la interrupcion por el gancho H.TIMI
 * de la BIOS y el teclado leido a mano (espacio, cursores y M). Con lo que los 30 segundos no ven: lo que hace la tecla M (la
 * encuentra la exploracion), un caso imposible en una tabla de jp, un estado al que no se llega en una tabla de punteros, otro
 * detras de un despachador, la entrada STATEMENT de la cabecera (que solo usaria el BASIC), 32 patrones que nunca se cargan (banco
 * 5: parece_) y un texto y un mapa que no deben salir. La carpeta vuelve a dar la misma ROM; un cambio en el codigo llega a la ROM;
 * un pixel cambiado en el fondo y otro en el sprite llegan a su patron. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "deco.h"
#include "deco_int.h"
#include "msx.h"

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

static const uint8_t *bios_disco(const char *nombre, uint32_t *n)
{
    static uint8_t b[2][65536]; static uint32_t bn[2]; int k = nombre[6] == 'l';
    if (!bn[k]) { char r[200]; snprintf(r, sizeof r, "third_party/cbios/%s", nombre); FILE *f = fopen(r, "rb"); if (!f) return 0; bn[k] = (uint32_t)fread(b[k], 1, sizeof b[k], f); fclose(f); }
    *n = bn[k]; return b[k];
}
static const char *const FUENTE =
    "    rom $000000\n    org $4000\n"
    "    db $41, $42\n    dw Inicio, Basic, $0000, $0000\n    db $00, $00, $00, $00, $00, $00\n"
    "Inicio:\n    di\n    ld sp, $F380\n"
    "    in a, ($A8)\n    and $CF\n    ld b, a\n    and $0C\n    rlca\n    rlca\n    or b\n    out ($A8), a\n"
    "    ld a, $02\n    ld ($8000), a\n    ld a, $03\n    ld ($A000), a\n"
    "    ld hl, Registros\n    ld b, $08\n    ld c, $80\n"
    "PonReg:\n    ld a, (hl)\n    out ($99), a\n    ld a, c\n    out ($99), a\n    inc hl\n    inc c\n    djnz PonReg\n"
    "    ld a, $08\n    out ($99), a\n    ld a, $40\n    out ($99), a\n    ld hl, Fondo\n    ld b, $40\n    ld c, $98\n    otir\n"
    "    ld a, $00\n    out ($99), a\n    ld a, $60\n    out ($99), a\n    ld b, $20\n"
    "Colores:\n    ld a, $F4\n    out ($98), a\n    djnz Colores\n"
    "    call Llena\n"
    "    ld a, $00\n    out ($99), a\n    ld a, $78\n    out ($99), a\n    ld hl, Muneco\n    ld b, $20\n    ld c, $98\n    otir\n"
    "    ld a, $00\n    out ($99), a\n    ld a, $5B\n    out ($99), a\n    ld hl, Sprites\n    ld b, $05\n    ld c, $98\n    otir\n"
    "    ld a, $E2\n    out ($99), a\n    ld a, $81\n    out ($99), a\n"
    "    xor a\n    ld ($E000), a\n    ld ($E010), a\n"
    "    ld a, $C3\n    ld ($FD9F), a\n    ld hl, Irq\n    ld ($FDA0), hl\n"
    "    ei\n"
    "Bucle:\n    ld a, ($E010)\n    or a\n    jr z, Bucle\n    xor a\n    ld ($E010), a\n"
    "    in a, ($AA)\n    and $F0\n    or $08\n    out ($AA), a\n    in a, ($A9)\n    cpl\n    ld ($E001), a\n"
    "    in a, ($AA)\n    and $F0\n    or $04\n    out ($AA), a\n    in a, ($A9)\n    bit 2, a\n    jr nz, NoSecreto\n    call Secreto\n"
    "NoSecreto:\n"
    "    ld a, ($E000)\n    and $01\n    ld l, a\n    ld h, $00\n    add hl, hl\n    ld de, Estados\n    add hl, de\n"
    "    ld a, (hl)\n    inc hl\n    ld h, (hl)\n    ld l, a\n    call JpHl\n"
    "    ld a, ($E001)\n    rrca\n    rrca\n    rrca\n    rrca\n    rrca\n    and $03\n    ld c, a\n    ld b, $00\n    ld hl, Saltos\n    add hl, bc\n    add hl, bc\n    add hl, bc\n    jp (hl)\n"
    "Saltos:\n    jp Caso0\n    jp Caso1\n    jp Caso2\n    jp Caso3\n"
    "Caso0:\n    ld hl, $E030\n    inc (hl)\n    jr Sigue\n"
    "Caso1:\n    ld hl, $E031\n    inc (hl)\n    jr Sigue\n"
    "Caso2:\n    ld hl, $E032\n    inc (hl)\n    jr Sigue\n"
    "Caso3:\n    ld a, $33\n    ld ($E020), a\n"
    "Sigue:\n    ld a, ($E001)\n    ld b, a\n    rrca\n    rrca\n    rrca\n    rrca\n    and $01\n    ld c, a\n    ld a, b\n    rlca\n    and $02\n    or c\n    call Despacha\n"
    "    dw Arr0, Arr1, Arr2, Arr3\n"
    "Arr0:\n    jp Bucle\n"
    "Arr1:\n    ld hl, $E040\n    inc (hl)\n    jp Bucle\n"
    "Arr2:\n    ld hl, $E041\n    inc (hl)\n    jp Bucle\n"
    "Arr3:\n    ld a, $44\n    ld ($E020), a\n    jp Bucle\n"
    "Despacha:\n    pop hl\n    add a, a\n    ld e, a\n    ld d, $00\n    add hl, de\n    ld a, (hl)\n    inc hl\n    ld h, (hl)\n    ld l, a\n    jp (hl)\n"
    "JpHl:\n    jp (hl)\n"
    "Irq:\n    ld a, $01\n    ld ($E010), a\n    ret\n"
    "Estado0:\n    ld a, ($E001)\n    and $01\n    ret z\n    ld a, $01\n    ld ($E000), a\n    ret\n"
    "Estado1:\n    ld hl, $E042\n    inc (hl)\n    ret\n"
    "Nunca:\n    ld a, $55\n    ld ($E020), a\n    ret\n"
    "Secreto:\n    ld a, $77\n    ld ($E021), a\n    ld hl, $E043\n    inc (hl)\n    ret\n"
    "Basic:\n    ld a, $66\n    ld ($E022), a\n    scf\n    ret\n"
    "Estados:\n    dw Estado0, Estado1, Nunca\n"
    "Registros:\n    db $00, $A2, $06, $80, $00, $36, $07, $01\n"
    "Sprites:\n    db $50, $60, $00, $0A, $D0\n"
    "    rom $006000\n    org $A000\n"
    "Llena:\n    ld a, $00\n    out ($99), a\n    ld a, $58\n    out ($99), a\n    ld de, $0300\n"
    "LlenaB:\n    ld a, e\n    and $07\n    inc a\n    out ($98), a\n    dec de\n    ld a, d\n    or e\n    jr nz, LlenaB\n    ret\n"
    "    rom $01FFFF\n    org $BFFF\n    db $FF\n";

/* los dibujos: una bola de 16x16 en 4 patrones (y el sprite, otra) y ladrillos; los escondidos, rombos y anillos */
static int pixel(int t, int x, int y)
{
    if (t < 4) { int X = x + (t >> 1) * 8, Y = y + (t & 1) * 8, dx = 2 * X - 15, dy = 2 * Y - 15; return dx * dx + dy * dy <= 200; }
    if (t < 8) { int fila = y / 4, des = (fila & 1) * 4 + t; return !(y % 4 == 3 || (x + des) % 8 == 0); }
    if (t < 12) { int X = x + (t & 1) * 8, Y = y + ((t >> 1) & 1) * 8, dx = 2 * X - 15, dy = 2 * Y - 15; int d = dx * dx + dy * dy; return d <= 220 && d >= 50 && !(dx > 0 && dy > 0 && X == 12); }
    int k = t - 12, X = x + (k & 1) * 8, Y = y + ((k >> 1) & 1) * 8, cx = 7 + (k >> 2) % 3, cy = 8;
    int ax = X > cx ? X - cx : cx - X, ay = Y > cy ? Y - cy : cy - Y;
    return ax + ay <= 6 + (k >> 3) || (Y >= 13 && X >= 2 && X <= 13);
}
static void patron(int t, uint8_t *b) { for (int y = 0; y < 8; y++) { uint8_t v = 0; for (int x = 0; x < 8; x++) v |= (uint8_t)(pixel(t, x, y) << (7 - x)); b[y] = v; } }
static void bytes_asm(char *o, size_t cap, const char *et, const uint8_t *b, size_t n)
{
    size_t k = strlen(o); if (et) k += (size_t)snprintf(o + k, cap - k, "%s:\n", et);
    for (size_t i = 0; i < n; i += 16) { k += (size_t)snprintf(o + k, cap - k, "    db "); for (size_t j = i; j < i + 16 && j < n; j++) k += (size_t)snprintf(o + k, cap - k, "$%02X%s", b[j], j + 1 < i + 16 && j + 1 < n ? ", " : "\n"); }
}
static int distintos(const uint8_t *a, const uint8_t *b, uint32_t n, uint32_t *pri) { int k = 0; for (uint32_t i = 0; i < n; i++) if (a[i] != b[i]) { if (!k) *pri = i; k++; } return k; }

int main(void)
{
    deco_pide_bios = bios_disco;
    { uint32_t n = 0; CHECK(bios_disco("cbios_main_msx1.rom", &n) && n == 32768); }
    static char fuente[131072];
    snprintf(fuente, sizeof fuente, "%s", FUENTE);
    { uint8_t f[8 * 8]; for (int t = 0; t < 8; t++) patron(t, f + t * 8);
      size_t k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $004000\n    org $8000\n");
      bytes_asm(fuente, sizeof fuente, "Fondo", f, sizeof f);
      uint8_t mu[4 * 8]; for (int t = 0; t < 4; t++) patron(8 + t, mu + t * 8);
      { uint8_t o[32]; memcpy(o, mu, 8); memcpy(o + 8, mu + 16, 8); memcpy(o + 16, mu + 8, 8); memcpy(o + 24, mu + 24, 8); memcpy(mu, o, 32); }
      bytes_asm(fuente, sizeof fuente, "Muneco", mu, sizeof mu);
      uint8_t esc[32 * 8]; for (int t = 0; t < 32; t++) patron(12 + t, esc + t * 8);
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $00A000\n    org $8000\n");
      bytes_asm(fuente, sizeof fuente, "Escondidos", esc, sizeof esc);
      const char *tx = "UN TEXTO QUE NO ES UN DIBUJO: 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ, Y MAS LETRAS.";
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $00C000\n    org $8000\n");
      bytes_asm(fuente, sizeof fuente, "Textos", (const uint8_t *)tx, strlen(tx));
      uint8_t mapa[256]; for (int i = 0; i < 256; i++) mapa[i] = (uint8_t)((i * 7) % 24 + 1);
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $00C100\n    org $8100\n");
      bytes_asm(fuente, sizeof fuente, "Mapa", mapa, sizeof mapa); }
    es_escribe(0, "prueba.asm", (const uint8_t *)fuente, (uint32_t)strlen(fuente));
    static uint8_t rom[131072]; static uint8_t escrito[sizeof rom / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_Z80; e.big = 0; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    CHECK(msx_adivina(rom, sizeof rom) == MSX_KONAMI);
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_MSX, rom, sizeof rom, "Prueba de MSX", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; graficos %u (%u patrones, %u vistos, %u fuera); %u sprites, %u fondos, %u musicas\n",
           r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.tiles_rom, r.tiles_vistos, r.tiles_fuera, r.sprites, r.fondos, r.musicas);
    uint32_t nfon = r.fondos;
    CHECK(!x && r.identica && r.codigo_archivos == 16 && r.fondos >= 1 && r.sprites >= 1 && r.graficos == 2 && r.tiles_rom == 44);
    const char *b0 = texto("codigo/banco_00.asm"), *b3 = texto("codigo/banco_03.asm"), *b2 = texto("codigo/banco_02.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n----\n%s\n", b0, b3, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n", texto("mapa.txt"), texto("juego.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: MSX") && strstr(texto("juego.txt"), "mapeador: Konami (bancos de 8 KB)") && strstr(texto("juego.txt"), "INIT $4010, STATEMENT $") && strstr(texto("mapa.txt"), "consola: msx"));
    CHECK(strstr(b0, "    org $4000") && strstr(b0, "; la cabecera del cartucho") && strstr(b0, "    dw L00_4010    ; cabecera"));
    CHECK(strstr(b2, "    org $8000") && strstr(b2, "incpng \"tiles/rom_004000.png\", 1bpp, 12"));
    CHECK(strstr(b3, "    org $A000") && strstr(b3, "out ($98), a") && strstr(b0, "call L03_A000"));
    CHECK(strstr(texto("vistas.txt"), "\" 1bpp\n") != 0);
    /* lo que solo se ve explorando: la tecla M */
    CHECK(strstr(cob, "explorando por ramas") && !strstr(cob, " 0 dieron c\303\263digo nuevo") && strstr(b0, "ld a, $77"));
    /* las tablas y la cabecera */
    CHECK(strstr(b0, "ld a, $33") != 0);
    CHECK(strstr(b0, "ld a, $55") && strstr(b0, "dw L00_"));
    CHECK(strstr(b0, "ld a, $44") && strstr(cob, "detr\303\241s de un despachador: 1"));
    CHECK(strstr(b0, "ld a, $66") && strstr(cob, "que llevan a c\303\263digo no ejecutado: 1"));
    /* los patrones que no se vieron: los 32 de Escondidos; el texto y el mapa, no */
    { int n = 0; for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "tiles/parece_")) n++; CHECK(n == 1); }
    CHECK(busca("tiles/parece_00A000.png") >= 0 && strstr(texto("codigo/banco_05.asm"), "incpng \"tiles/parece_00A000.png\", 1bpp, 32"));
    deco_res_libera(&r);
    /* la carpeta da la misma ROM */
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == sizeof rom && !memcmp(r.rom_hecha, rom, sizeof rom) && !strcmp(r.rom_nombre, "reconstruida.rom"));
    deco_res_libera(&r);
    /* el codigo: un valor cambiado llega a la ROM */
    { int k = busca("codigo/banco_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      uint8_t *orig = malloc(A[k].n); uint32_t on = A[k].n; memcpy(orig, A[k].d, on);
      char *p = strstr(t, "ld a, $55"); CHECK(p != 0);
      if (p) p[8] = '6';
      es_escribe(0, "codigo/banco_00.asm", (uint8_t *)t, (uint32_t)strlen(t));
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
      printf("   un byte cambiado: %d bytes distintos (el primero en %05X)\n", kd, pri);
      CHECK(!x && !r.identica && kd == 1 && r.rom_hecha[pri] == 0x56 && rom[pri] == 0x55);
      deco_res_libera(&r);
      es_escribe(0, "codigo/banco_00.asm", orig, on); free(orig); free(t); }
    for (int cual = 0; cual < 2; cual++) {
        char rf[40]; snprintf(rf, sizeof rf, "fondos/fondo_%03u.png", nfon);    /* el ultimo: el del juego (antes, las pantallas de C-BIOS) */
        const char *ruta = cual ? "sprites/sprite_001.png" : rf;
        int k = busca(ruta); uint32_t w, h; const char *e = 0; uint32_t *px = k >= 0 ? deco_png_lee(A[k].d, A[k].n, &w, &h, &e) : 0;
        CHECK(px != 0);
        if (!px) continue;
        uint8_t *orig = malloc(A[k].n); uint32_t on = A[k].n; memcpy(orig, A[k].d, on);
        uint32_t i = cual ? 7 * w + 1 : 0, otro = 0;
        if (cual) otro = 0xFFFF00FFu; else { for (uint32_t q = 0; q < 64 && !otro; q++) if (px[(q / 8) * w + q % 8] != px[0]) otro = px[(q / 8) * w + q % 8]; }
        CHECK(otro != 0 && px[i] != otro);
        px[i] = otro;
        uint32_t n; uint8_t *d = deco_png_hace(px, w, h, &n); es_escribe(0, ruta, d, n); free(d); free(px);
        memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
        uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
        int bits = 0; if (kd == 1) { uint8_t xo = r.rom_hecha[pri] ^ rom[pri]; while (xo) { bits += xo & 1; xo >>= 1; } }
        printf("   %s cambiado: %d bytes distintos (en %05X, %d bits); %s\n", cual ? "sprite" : "fondo", kd, pri, bits, err);
        CHECK(!x && r.cambios == 1 && kd == 1 && bits == 1);
        deco_res_libera(&r);
        es_escribe(0, ruta, orig, on); free(orig);
    }
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_784] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
