/* SOMA_791_DECO_C64: el Deconstructor del Commodore 64 en el anfitrion. Un cartucho .crt de 8 KB hecho con el propio ensamblador (el del
 * 6502), con el KERNAL de prueba (tests/c64_prueba_744.py, que salta al cartucho): copia un sprite y 16 caracteres del cartucho a la
 * RAM, los ensena y lee el joystick. Con lo que los 30 segundos no ven: lo que hace izquierda con disparo (lo encuentra la
 * exploracion) y un salto que nunca se da. La carpeta vuelve a dar el mismo cartucho; el sprite y los caracteres salen en PNG; un
 * pixel cambiado del sprite va a su byte; un cambio en el codigo llega; sin el KERNAL, el error. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "deco.h"
#include "deco_int.h"

void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void  deco_free(void *p) { free(p); }

#define NA 4096
#define TAM (0x50u + 0x2000u)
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

/* el cargador de cc65 (la cabecera .lnx, el cifrado y el segundo, hasta su directorio): de tests/lynx_rom_712.py */
static uint8_t g_kernal[8192]; static uint32_t g_kn;
static const uint8_t *pide(const char *nombre, uint32_t *n) { (void)nombre; *n = g_kn; return g_kn ? g_kernal : 0; }

static const char *const FUENTE =
    "    rom $0050\n    org $8000\n    dw Inicio, Inicio\n    db $C3, $C2, $CD, $38, $30\n"
    "Inicio:\n    sei\n    ldx #$FF\n    txs\n"
    "    ldx #$3E\n"
    "CopiaS:\n    lda $8800,x\n    sta $2000,x\n    dex\n    bpl CopiaS\n"
    "    ldx #$7F\n"
    "CopiaC:\n    lda $8900,x\n    sta $3000,x\n    dex\n    bpl CopiaC\n"
    "    lda #$1C\n    sta $D018\n    lda #$80\n    sta $07F8\n    lda #$01\n    sta $D015\n    lda #$64\n    sta $D000\n    sta $D001\n"
    "    ldx #$0F\n"
    "Pant:\n    txa\n    sta $0400,x\n    dex\n    bpl Pant\n"
    "    lda #$1B\n    sta $D011\n"
    "Bucle:\n    lda $DC00\n    and #$14\n    bne NoSecreto\n    jsr Secreto\n"
    "NoSecreto:\n    lda $02\n    cmp #$77\n    beq Nunca\n    inc $0410\n    jmp Bucle\n"
    "Secreto:\n    lda #$5A\n    sta $0F30\n    rts\n"
    "Nunca:\n    lda #$55\n    sta $0F31\n    jmp Bucle\n";

int main(int argc, char **argv)
{
    setvbuf(stdout, 0, _IONBF, 0);
    if (argc < 2) { printf("uso: test_deco_791 kernal_744.rom\n"); return 1; }
    { FILE *f = fopen(argv[1], "rb"); if (!f) return 1; g_kn = (uint32_t)fread(g_kernal, 1, sizeof g_kernal, f); fclose(f); }
    deco_pide_bios = pide;
    es_escribe(0, "prueba.asm", (const uint8_t *)FUENTE, (uint32_t)strlen(FUENTE));
    static uint8_t rom[TAM]; static uint8_t escrito[TAM / 8 + 1];
    memset(rom, 0xFF, sizeof rom);
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_6502; e.big = 0; e.rom = rom; e.escrito = escrito; e.rom_tam = TAM;
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    /* la cabecera del .crt y la del CHIP */
    memset(rom, 0, 0x50); memcpy(rom, "C64 CARTRIDGE   ", 16); rom[0x13] = 0x40; rom[0x14] = 1; rom[0x18] = 0; rom[0x19] = 1;
    memcpy(rom + 0x20, "PRUEBA DECO C64", 15);
    memcpy(rom + 0x40, "CHIP", 4); rom[0x46] = 0x20; rom[0x47] = 0x10; rom[0x4C] = 0x80; rom[0x4E] = 0x20;
    /* el sprite (24x21) y 16 caracteres */
    for (int i = 0; i < 63; i++) rom[0x50 + 0x800 + i] = (uint8_t)(i % 3 == 1 ? 0x3C : i / 3 < 10 ? 0x81 : 0xFF ^ (uint8_t)(i * 7));
    for (int i = 0; i < 128; i++) rom[0x50 + 0x900 + i] = (uint8_t)((i * 37 + 11) ^ (i >> 3));
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_C64, rom, sizeof rom, "Prueba del C64", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; %u PNG (%u sprites, %u caracteres), %u fotos, %u musicas\n",
           r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.sprites, r.tiles_rom, r.fondos, r.musicas);
    CHECK(!x && r.identica && r.codigo_archivos == 1 && r.graficos == 2 && r.sprites == 1 && r.tiles_rom == 16 && r.fondos >= 1);
    const char *c0 = texto("codigo/c64_00.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n", c0, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n", texto("mapa.txt"), texto("juego.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: Commodore 64") && strstr(texto("juego.txt"), "cartucho (.crt)") && strstr(texto("juego.txt"), "PRUEBA DECO C64") && strstr(texto("mapa.txt"), "consola: c64"));
    CHECK(strstr(c0, "    org $8009") && strstr(c0, "lda $8800,x") && strstr(c0, "bpl L00_80") && strstr(c0, "sta $D018"));
    CHECK(busca("tiles/sprites_00850.png") >= 0 && strstr(c0, "incpng \"tiles/sprites_00850.png\", c64spr, 1, 0") && busca("tiles/caracteres_00950.png") >= 0 && strstr(c0, "incpng \"tiles/caracteres_00950.png\", 1bpp, 16"));
    CHECK(strstr(cob, "explorando por ramas") && !strstr(cob, " 0 dieron c\303\263digo nuevo") && strstr(c0, "lda #$5A"));
    CHECK(strstr(c0, "lda #$55") && strstr(cob, "encontradas siguiendo el c\303\263digo: "));
    deco_res_libera(&r);
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == sizeof rom && !memcmp(r.rom_hecha, rom, sizeof rom) && !strcmp(r.rom_nombre, "reconstruida.crt"));
    deco_res_libera(&r);
    { int k = busca("tiles/sprites_00850.png");
      uint32_t w, h; const char *e = 0; uint32_t *px = k >= 0 ? deco_png_lee(A[k].d, A[k].n, &w, &h, &e) : 0;
      CHECK(px && w == 24 && h == 21);
      if (px) {
          uint8_t *antes = malloc(A[k].n); uint32_t an = A[k].n; memcpy(antes, A[k].d, an);
          int era = (rom[0x850] >> 7) & 1; px[0] = era ? 0xFFFFFFFFu : 0xFF000000u;
          uint32_t nn; uint8_t *d = deco_png_hace(px, w, h, &nn); es_escribe(0, "tiles/sprites_00850.png", d, nn); free(d); free(px);
          memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
          uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
          printf("   sprite cambiado: %d bytes distintos (en %05X)\n", kd, pri);
          CHECK(!x && kd == 1 && pri == 0x850 && ((r.rom_hecha[pri] >> 7) & 1) == !era);
          deco_res_libera(&r);
          es_escribe(0, "tiles/sprites_00850.png", antes, an); free(antes);
      } }
    { int k = busca("codigo/c64_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      char *p = strstr(t, "lda #$55"); CHECK(p != 0);
      if (p) p[7] = '6';
      es_escribe(0, "codigo/c64_00.asm", (uint8_t *)t, (uint32_t)strlen(t)); free(t);
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
      printf("   un byte cambiado: %d bytes distintos (en %05X)\n", kd, pri);
      CHECK(!x && !r.identica && kd == 1 && r.rom_hecha[pri] == 0x56 && rom[pri] == 0x55);
      deco_res_libera(&r); }
    /* sin el KERNAL */
    g_kn = 0;
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    memset(&r, 0, sizeof r);
    x = deco_deshace(DECO_C64, rom, sizeof rom, "Prueba del C64", 0, &ES, &r, err, sizeof err);
    CHECK(x == DECO_E_BIOS && strstr(err, "KERNAL"));
    deco_res_libera(&r);
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_791] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
