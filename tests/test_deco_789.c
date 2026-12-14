/* SOMA_789_DECO_LYNX: el Deconstructor del Atari Lynx en el anfitrion. Un cartucho .lnx con el cargador de cc65 (el cifrado y el
 * segundo, de tests/lynx_rom_712.py) y un programa hecho con el propio ensamblador (el del 65SC02) que el cargador copia a $0200:
 * pone la paleta y la imagen, pinta un sprite empaquetado con Suzy y, antes de quitar la ROM, lee del cartucho otro trozo a $3000 y
 * lo llama. En el bucle salta por una tabla (jmp ($1234,x)) a dos de sus tres pasos. Con lo que los 30 segundos no ven: lo que hace
 * el boton Opcion 2 (lo encuentra la exploracion) y el tercer paso. La carpeta vuelve a dar el mismo cartucho; el sprite sale en un
 * PNG (con sus bytes de verdad al lado); un pixel cambiado se vuelve a empaquetar; un cambio en el codigo llega. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "deco.h"
#include "deco_int.h"

void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void  deco_free(void *p) { free(p); }

#define NA 4096
#define TAM (64u + 1024u)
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
static const char *const CARGADOR =
    "4c594e5800040000010043617274206e616d6520202020202020202020202020202020202020202020004d616e756661637475726572202020000000"
    "00000000ff81ca33be80a2c46d98fe8dbc66c07a0950232818c80670584f1be1c79008cd1a6e5a4532d76dc68ae5d85ca0e84f7a5f738d22a200a008"
    "adb2fc950ce888d0f7a50c851420cafba50e49ffa8a50d49ffaa20a1fba510a61185178618a51349ffa8a51249ffaa20acfb6c1000e8d003c8f05720"
    "bffb80f5e8d003c8f04c20bffb9217e617d0f1e61880edadb2fce615d038e616d03448da5aa50029fca80902aaa514e61438800b90048e8bfd18e88e"
    "87fdca8e87fd2a8c8bfdd0eca5008d8bfd6415a9fc85167afa686000";

static const char *const FUENTE =
    "    rom $0113\n    org $0200\n"
    "Inicio:\n    sei\n    ldx #$FF\n    txs\n"
    /* antes de quitar la ROM: el trozo de $0300 del cartucho, a $3000 */
    "    lda #$00\n    jsr $FE00\n    ldy #$00\n    ldx #$03\n"
    "Salta:\n    lda $FCB2\n    iny\n    bne Salta\n    dex\n    bne Salta\n    ldy #$00\n"
    "Copia:\n    lda $FCB2\n    sta $3000,y\n    iny\n    cpy #$40\n    bne Copia\n    jsr $3000\n"
    "    lda #$0C\n    sta $FFF9\n    lda #<Irq\n    sta $FFFE\n    lda #>Irq\n    sta $FFFF\n"
    "    ldx #$00\n"
    "Pal:\n    lda Verdes,x\n    sta $FDA0,x\n    lda Azules,x\n    sta $FDB0,x\n    inx\n    cpx #$06\n    bne Pal\n"
    "    lda #$00\n    sta $00\n    lda #$A0\n    sta $01\n    ldx #$20\n    ldy #$00\n"
    "Borra:\n    lda #$33\n    sta ($00),y\n    iny\n    bne Borra\n    inc $01\n    dex\n    bne Borra\n"
    "    lda #$00\n    sta $FD94\n    lda #$A0\n    sta $FD95\n    lda #$09\n    sta $FD92\n"
    "    lda #$9E\n    sta $FD00\n    lda #$18\n    sta $FD01\n    lda #$68\n    sta $FD08\n    lda #$9F\n    sta $FD09\n"
    "    lda #$00\n    sta $FC08\n    lda #$A0\n    sta $FC09\n    lda #$00\n    sta $FC0A\n    lda #$C0\n    sta $FC0B\n"
    "    stz $FC04\n    stz $FC05\n    stz $FC06\n    stz $FC07\n    lda #$7F\n    sta $FC28\n    stz $FC29\n    sta $FC2A\n    stz $FC2B\n"
    "    lda #$20\n    sta $FC24\n    stz $FC25\n    stz $FC92\n    lda #$01\n    sta $FC90\n"
    "    cli\n"
    "Bucle:\n    lda #<Scb\n    sta $FC10\n    lda #>Scb\n    sta $FC11\n    lda #$01\n    sta $FC91\n    stz $FD90\n    stz $FD91\n"
    "    lda $FCB0\n    and #$04\n    beq NoOp\n    jsr Secreto\n"
    "NoOp:\n    lda $0F20\n    and #$01\n    asl a\n    tax\n    jmp ($0400,x)\n"
    "Paso0:\n    inc $0F21\n    jmp Bucle\n"
    "Paso1:\n    inc $0F22\n    jmp Bucle\n"
    "Paso2:\n    lda #$66\n    sta $0F23\n    jmp Bucle\n"
    "Secreto:\n    lda #$5A\n    sta $0F30\n    rts\n"
    "Irq:\n    pha\n    lda $FD81\n    sta $FD80\n    inc $0F20\n    pla\n    rti\n"
    "Verdes:\n    db $00, $00, $0F, $00, $0F, $0F\n"
    "Azules:\n    db $00, $0F, $00, $F0, $FF, $0F\n"
    "Scb:\n    db $C4, $10, $01\n    dw $0000, Datos, $0028, $0014, $0100, $0200\n    db $01, $23, $45, $67, $89, $AB, $CD, $EF\n"
    "Datos:\n    db $04, $4A, $00, $00, $04, $4A, $00, $00, $04, $4A, $00, $00, $04, $4A, $00, $00\n"
    "    db $04, $4A, $00, $00, $04, $4A, $00, $00, $04, $4A, $00, $00, $04, $4A, $00, $00, $00\n"
    "    rom $0313\n    org $0400\n    dw Paso0, Paso1, Paso2\n"
    /* el trozo que se lee a mano: cart $0300 */
    "    rom $0340\n    org $3000\n"
    "Lejos:\n    lda #$A5\n    sta $0F40\n    ldx #$04\n"
    "Lejos2:\n    dex\n    bne Lejos2\n    rts\n";

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    es_escribe(0, "prueba.asm", (const uint8_t *)FUENTE, (uint32_t)strlen(FUENTE));
    static uint8_t rom[TAM]; static uint8_t escrito[TAM / 8 + 1];
    memset(rom, 0xFF, sizeof rom);
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_C02; e.big = 0; e.rom = rom; e.escrito = escrito; e.rom_tam = TAM;
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    uint32_t nc = (uint32_t)strlen(CARGADOR) / 2;
    for (uint32_t i = 0; i < nc; i++) { unsigned v; sscanf(CARGADOR + i * 2, "%2x", &v); rom[i] = (uint8_t)v; }
    memcpy(rom + 10, "PRUEBA DECO LYNX", 16);
    /* el directorio del cargador (cart $CB): pagina 0, desde $00D3, a $0200, $022D bytes (hasta el trozo de $0300) */
    { static const uint8_t DIR[8] = { 0x00, 0xD3, 0x00, 0x88, 0x00, 0x02, 0x2D, 0x02 }; memcpy(rom + 64 + 0xCB, DIR, 8); }
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_LYNX, rom, sizeof rom, "Prueba de Lynx", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; %u sprites en PNG, %u fotos, %u musicas\n",
           r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.fondos, r.musicas);
    CHECK(!x && r.identica && r.codigo_archivos == 2 && r.graficos == 1 && r.fondos >= 1);
    const char *c0 = texto("codigo/cart_00.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n----\n%s\n", c0, cob, texto("codigo/cargador.txt")); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n", texto("mapa.txt"), texto("juego.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: Atari Lynx") && strstr(texto("juego.txt"), "PRUEBA DECO LYNX") && strstr(texto("mapa.txt"), "consola: lynx") && strstr(texto("codigo/cabecera.asm"), "    rom $00000"));
    CHECK(strstr(c0, "    org $0200") && strstr(c0, "    org $3000") && strstr(c0, "jsr $FE00") && strstr(c0, "lda #$A5") && strstr(c0, "el cargador cifrado"));
    CHECK(strstr(texto("codigo/cargador.txt"), "$0200    ") && strstr(texto("codigo/cargador.txt"), "lda $FCB2"));
    CHECK(busca("tiles/sprite_00247.png") >= 0 && busca("tiles/sprite_00247.bin") >= 0 && strstr(c0, "incpng \"tiles/sprite_00247.png\", lynx, 4, 0, 33, 8"));
    /* lo que solo se ve explorando: Opcion 2 */
    CHECK(strstr(cob, "explorando por ramas") && !strstr(cob, " 0 dieron c\303\263digo nuevo") && strstr(c0, "lda #$5A"));
    /* la tabla de saltos (con el paso que no se ejecuta) */
    CHECK(strstr(c0, "jmp ($0400,x)") && strstr(c0, "dw L0") && strstr(c0, "; tabla de saltos") && strstr(c0, "lda #$66") && strstr(cob, "tablas de saltos (jmp ($1234,x)): 1; 3 entradas"));
    deco_res_libera(&r);
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == sizeof rom && !memcmp(r.rom_hecha, rom, sizeof rom) && !strcmp(r.rom_nombre, "reconstruida.lnx"));
    deco_res_libera(&r);
    /* un pixel del sprite: el sprite se vuelve a empaquetar (mas corto: el resto, a cero) y Suzy lo lee con el cambio */
    { int k = busca("tiles/sprite_00247.png");
      uint32_t w, h; const char *e = 0; uint32_t *px = k >= 0 ? deco_png_lee(A[k].d, A[k].n, &w, &h, &e) : 0;
      CHECK(px && w == 10 && h == 8);
      if (px) {
          uint8_t *antes = malloc(A[k].n); uint32_t an = A[k].n; memcpy(antes, A[k].d, an);
          px[0] = lnx_gris(4, 9);
          uint32_t nn; uint8_t *d = deco_png_hace(px, w, h, &nn); es_escribe(0, "tiles/sprite_00247.png", d, nn); free(d); free(px);
          memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
          if (x) printf("   rehace: %d %s\n", x, err);
          uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
          printf("   sprite cambiado: %d bytes distintos (el primero en %05X)\n", kd, pri);
          uint8_t t[512 * 16]; uint32_t tw = 0, th = 0, lq[4], by = 0; int nq = 0;
          int lr = x ? -1 : lnx_spr_lee(r.rom_hecha + 0x247, 33, 4, 0, t, 512, 16, &tw, &th, &nq, lq, &by);
          CHECK(!x && kd > 0 && pri >= 0x247 && pri < 0x247 + 33 && !lr && tw == 10 && th == 8 && t[0] == 9 && t[1] == 4 && t[512] == 4 && by <= 33);
          deco_res_libera(&r);
          es_escribe(0, "tiles/sprite_00247.png", antes, an); free(antes);
      } }
    { int k = busca("codigo/cart_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      char *p = strstr(t, "lda #$66"); CHECK(p != 0);
      if (p) p[7] = '7';
      es_escribe(0, "codigo/cart_00.asm", (uint8_t *)t, (uint32_t)strlen(t)); free(t);
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
      printf("   un byte cambiado: %d bytes distintos (el primero en %05X)\n", kd, pri);
      CHECK(!x && !r.identica && kd == 1 && r.rom_hecha[pri] == 0x67 && rom[pri] == 0x66);
      deco_res_libera(&r); }
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_789] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
