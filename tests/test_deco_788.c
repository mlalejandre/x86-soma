/* SOMA_788_DECO_WS: el Deconstructor de la WonderSwan en el anfitrion. Un cartucho de 256 KB (4 bancos de 64 KB) hecho con el propio
 * ensamblador (el del V30MZ): el banco 3 (el del arranque, en $F0000) con el programa, que copia 8 casillas de 2 bits del banco 0
 * (por la ventana $40000) a la memoria de video, llena el plano y enciende la pantalla; en cada retrazado llama lejos a una rutina
 * del banco 1 ($50000) que salta por una tabla (call word cs:[bx+tabla]) a dos de sus cuatro pasos. Con lo que los 30 segundos no
 * ven: lo que hace la cruz Y (lo encuentra la exploracion), los otros dos pasos de la tabla y un salto que nunca se da. La carpeta
 * vuelve a dar la misma ROM (cabecera y suma incluidas); las casillas salen en un PNG; un pixel cambiado va a su byte; un cambio en el
 * codigo llega (y la suma se rehace). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "deco.h"
#include "deco_int.h"

void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void  deco_free(void *p) { free(p); }

#define NA 4096
#define TAM (256u * 1024u)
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
static uint16_t suma(const uint8_t *r, uint32_t n) { uint16_t s = 0; for (uint32_t i = 0; i + 2 < n; i++) s = (uint16_t)(s + r[i]); return s; }

static const char *const FUENTE =
    "    rom $010000\n    org $0000\n"
    "Lejos:\n    mov al, [$0040]\n    and al, $02\n    xor ah, ah\n    mov bx, ax\n    call word cs:[bx+$0100]\n    retf\n"
    "Paso0:\n    inc byte [$0041]\n    ret\n"
    "Paso1:\n    inc byte [$0042]\n    ret\n"
    "Paso2:\n    mov byte [$0043], $66\n    ret\n"
    "Paso3:\n    mov byte [$0044], $77\n    ret\n"
    "    rom $010100\n    org $0100\n    dw Paso0, Paso1, Paso2, Paso3\n"
    "    rom $030000\n    org $0000\n"
    "Inicio:\n    cli\n    xor ax, ax\n    mov ds, ax\n    mov es, ax\n    mov ss, ax\n    mov sp, $2000\n"
    "    mov al, $F0\n    out $1C, al\n    mov al, $48\n    out $1D, al\n    mov al, $10\n    out $20, al\n    mov al, $32\n    out $21, al\n"
    "    mov ax, $4000\n    mov ds, ax\n    mov si, $0100\n    mov di, $2010\n    mov cx, $0040\n    cld\n    rep movsw\n"
    "    xor ax, ax\n    mov ds, ax\n    mov al, $03\n    out $07, al\n"
    "    mov di, $1800\n    mov cx, $0400\n    xor bx, bx\n"
    "Mapa:\n    mov ax, bx\n    and ax, $0007\n    inc ax\n    stosw\n    inc bx\n    loop Mapa\n"
    "    mov al, $01\n    out $14, al\n    out $00, al\n"
    "Bucle:\n    in al, $02\n    cmp al, $90\n    jnz Bucle\n"
    "    inc byte [$0040]\n    call far $5000:$0000\n"
    "    mov al, $10\n    out $B5, al\n    in al, $B5\n    test al, $0F\n    jz NoY\n    call Secreto\n"
    "NoY:\n    mov al, [$0040]\n    cmp al, $FF\n    jnz Espera\n    mov al, [$0041]\n    cmp al, $FE\n    jz Nunca\n"
    "Espera:\n    in al, $02\n    cmp al, $90\n    jz Espera\n    jmp short Bucle\n"
    "Secreto:\n    mov byte [$0045], $5A\n    ret\n"
    "Nunca:\n    mov byte [$0046], $55\n    jmp Bucle\n"
    "    rom $03FFF0\n    org $FFF0\n    jmp far $F000:$0000\n    db $00, $42, $00, $01, $00, $02, $00, $04, $00\n    dw $0000\n";

/* las 8 casillas de 2 bits (dos bytes por fila: el plano 0 y el 1; el bit 7, el pixel de la izquierda) */
static int casilla(int t, int x, int y) { int d = (x - 4) * (x - 4) + (y - 4) * (y - 4); return (d + t + (x ^ y) * (t & 3)) & 3; }

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    es_escribe(0, "prueba.asm", (const uint8_t *)FUENTE, (uint32_t)strlen(FUENTE));
    static uint8_t rom[TAM]; static uint8_t escrito[TAM / 8 + 1];
    memset(rom, 0xFF, sizeof rom);
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_V30; e.big = 0; e.rom = rom; e.escrito = escrito; e.rom_tam = TAM;
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    for (int t = 0; t < 8; t++) for (int y = 0; y < 8; y++) {
        uint8_t p0 = 0, p1 = 0;
        for (int x = 0; x < 8; x++) { int c = casilla(t, x, y); p0 |= (uint8_t)((c & 1) << (7 - x)); p1 |= (uint8_t)((c >> 1) << (7 - x)); }
        rom[0x100 + t * 16 + y * 2] = p0; rom[0x100 + t * 16 + y * 2 + 1] = p1;
    }
    for (int i = 0; i < 0x80; i++) rom[0x20000 + i] = (uint8_t)(i * 7 + 3);   /* el banco 2: unos datos */
    { uint16_t s = suma(rom, TAM); rom[TAM - 2] = (uint8_t)s; rom[TAM - 1] = (uint8_t)(s >> 8); }
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_WS, rom, sizeof rom, "Prueba de WonderSwan", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; %u regiones (%u casillas), %u fotos, %u musicas\n",
           r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.tiles_rom, r.fondos, r.musicas);
    CHECK(!x && r.identica && r.codigo_archivos == 4 && r.graficos == 1 && r.tiles_rom == 8 && r.fondos >= 1);
    const char *b3 = texto("codigo/banco_03.asm"), *b1 = texto("codigo/banco_01.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n----\n%s\n", b3, b1, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n", texto("mapa.txt"), texto("juego.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: WonderSwan\n") && strstr(texto("juego.txt"), "(bien)") && strstr(texto("juego.txt"), "jmp far $F000:$0000") && strstr(texto("mapa.txt"), "consola: ws") && strstr(texto("mapa.txt"), "sumas: si"));
    CHECK(strstr(b3, "    rom $030000") && strstr(b3, "    org $0000") && strstr(b1, "    rom $010000") && strstr(texto("codigo/banco_02.asm"), "    rom $020000"));
    CHECK(strstr(b3, "call far $5000:$0000") && strstr(b3, "rep movsw") && strstr(b3, "jnz L03_00") && strstr(b3, "jmp far $F000:$0000") && strstr(b1, "L01_0000:"));
    CHECK(busca("tiles/rom_000100.png") >= 0 && strstr(texto("codigo/banco_00.asm"), "incpng \"tiles/rom_000100.png\", 2bpp, 8"));
    /* lo que solo se ve explorando: la cruz Y */
    CHECK(strstr(cob, "explorando por ramas") && !strstr(cob, " 0 dieron c\303\263digo nuevo") && strstr(b3, "mov byte [$0045], $5A"));
    /* la tabla de saltos (con los dos pasos que no se ejecutan) y el salto que nunca se da */
    CHECK(strstr(b1, "call word cs:[bx+$0100]") && strstr(b1, "dw L01_00") && strstr(b1, "; tabla de saltos") && strstr(b1, "mov byte [$0043], $66") && strstr(b1, "mov byte [$0044], $77"));
    CHECK(strstr(b3, "mov byte [$0046], $55") && strstr(cob, "tablas de saltos (jmp/call word [bx+tabla]): 1; 4 entradas"));
    deco_res_libera(&r);
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == sizeof rom && !memcmp(r.rom_hecha, rom, sizeof rom) && !strcmp(r.rom_nombre, "reconstruida.ws"));
    deco_res_libera(&r);
    /* un pixel de la hoja va a su byte: arriba a la izquierda de la primera casilla (color 3: los dos planos) */
    { int k = busca("tiles/rom_000100.png");
      uint32_t w, h; const char *e = 0; uint32_t *px = k >= 0 ? deco_png_lee(A[k].d, A[k].n, &w, &h, &e) : 0;
      CHECK(px && w == 128 && h == 8);
      if (px) {
          uint8_t *antes = malloc(A[k].n); uint32_t an = A[k].n; memcpy(antes, A[k].d, an);
          int c0 = casilla(0, 0, 0), nuevo = c0 == 3 ? 0 : 3;
          px[0] = nuevo == 3 ? 0xFF000000u : 0xFFFFFFFFu;
          uint32_t nn; uint8_t *d = deco_png_hace(px, w, h, &nn); es_escribe(0, "tiles/rom_000100.png", d, nn); free(d); free(px);
          memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
          uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
          printf("   hoja cambiada: %d bytes distintos (el primero en %05X)\n", kd, pri);
          CHECK(!x && kd >= 2 && kd <= 4 && pri >= 0x100 && pri <= 0x101 && (r.rom_hecha[0x100] >> 7 | (r.rom_hecha[0x101] >> 7) << 1) == nuevo
                && suma(r.rom_hecha, TAM) == (uint16_t)(r.rom_hecha[TAM - 2] | r.rom_hecha[TAM - 1] << 8));
          deco_res_libera(&r);
          es_escribe(0, "tiles/rom_000100.png", antes, an); free(antes);
      } }
    { int k = busca("codigo/banco_03.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      char *p = strstr(t, "mov byte [$0046], $55"); CHECK(p != 0);
      if (p) p[20] = '6';
      es_escribe(0, "codigo/banco_03.asm", (uint8_t *)t, (uint32_t)strlen(t)); free(t);
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
      printf("   un byte cambiado: %d bytes distintos (el primero en %05X)\n", kd, pri);
      CHECK(!x && !r.identica && kd >= 2 && kd <= 3 && r.rom_hecha[pri] == 0x56 && rom[pri] == 0x55 && r.rom_hecha[TAM - 2] == (uint8_t)(rom[TAM - 2] + 1));
      deco_res_libera(&r); }
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_788] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
