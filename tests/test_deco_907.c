/* SOMA_907_DECO_RECORRIDO: el Deconstructor de la Mega Drive juega tambien desde tus partidas (partidas/NN.est en la carpeta: las
 * copia Consolas de tus ranuras y de las que guarda por el camino). Un cartucho de prueba con dos "fases": en la primera (la palabra
 * $FF0000 a 0, como al encender) lleva a la VRAM cuatro tiles (A); en la segunda (a 1), otros cuatro (B). Jugando desde el principio
 * nunca se llega a la segunda: sin partidas, B no sale. Con una partida guardada en la segunda fase, salen A y B, juego.txt lo cuenta y
 * la carpeta sigue dando la misma ROM. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "deco.h"
#include "deco_int.h"
#include "md_core.h"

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


static void dibuja(uint8_t *t, uint32_t n, uint32_t semilla)
{
    for (uint32_t k = 0; k < n; k++) {
        uint8_t idx[64];
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)(((uint32_t)x * 3 + (uint32_t)y * 5 + k * 7 + semilla) % 13 + 1);
        teja_pon(TEJA_4BPP, idx, t + k * 32);
    }
}
static void lineas(char *o, size_t cap, const char *et, const uint8_t *d, uint32_t n)
{
    size_t p = strlen(o); p += (size_t)snprintf(o + p, cap - p, "%s:\n", et);
    for (uint32_t i = 0; i < n; i += 16) {
        p += (size_t)snprintf(o + p, cap - p, "    dc.b ");
        for (uint32_t k = i; k < n && k < i + 16; k++) p += (size_t)snprintf(o + p, cap - p, "%s$%02X", k > i ? "," : "", d[k]);
        p += (size_t)snprintf(o + p, cap - p, "\n");
    }
    if (n & 1) p += (size_t)snprintf(o + p, cap - p, "    dc.b $00\n");
}
static const char *const CODIGO =
    "    rom $000000\n    org $000000\n"
    "    dc.l $00FFFE00, Inicio\n    ds $F8, $00\n"
    "    ds $100, $20\n"
    "Inicio:\n"
    "    move.w #$2700,sr\n"
    "    lea ($00C00004).l,a6\n"
    "    move.w #$8004,(a6)\n    move.w #$8154,(a6)\n    move.w #$8230,(a6)\n    move.w #$8407,(a6)\n    move.w #$857C,(a6)\n"
    "    move.w #$8D3F,(a6)\n    move.w #$8F02,(a6)\n    move.w #$9000,(a6)\n"
    "    move.l #$C0000000,(a6)\n    lea (Paleta).l,a1\n    moveq #15,d7\n"
    "Pal:\n    move.w (a1)+,($00C00000).l\n    dbf d7,Pal\n"
    "    move.w #$8174,(a6)\n"
    "Bucle:\n    tst.w ($00FF0000).l\n    bne.s Otra\n"
    "    move.w #$9340,(a6)\n    move.w #$9400,(a6)\n    move.w #$9500,(a6)\n    move.w #$9640,(a6)\n    move.w #$9700,(a6)\n"
    "    move.l #$40200080,(a6)\n    bra.s Espera\n"
    "Otra:\n"
    "    move.w #$9340,(a6)\n    move.w #$9400,(a6)\n    move.w #$9500,(a6)\n    move.w #$9648,(a6)\n    move.w #$9700,(a6)\n"
    "    move.l #$44000080,(a6)\n"
    "Espera:\n    move.w (a6),d0\n    btst.l #3,d0\n    beq.s Espera\n"
    "Espera2:\n    move.w (a6),d0\n    btst.l #3,d0\n    bne.s Espera2\n"
    "    bra.s Bucle\n"
    "Paleta:\n    dc.w $0000,$0EEE,$0CCC,$0AAA,$0888,$0E00,$0C00,$0A00,$0800,$00E0,$00C0,$00A0,$0E0E,$0EE0,$00EE,$0444\n";

static uint8_t rom[0x20000];
static struct md M;
static int deshace(struct deco_res *r, int con_partida)
{
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    if (con_partida) {                                   /* una partida en la segunda fase: la consola un rato, y la palabra a 1 */
        static uint8_t copia[0x20000]; memcpy(copia, rom, sizeof rom);
        memset(&M, 0, sizeof M);
        if (md_carga(&M, copia, sizeof rom, -1)) return -100;
        for (int f = 0; f < 60; f++) md_cuadro(&M);
        M.ram[0] = 0; M.ram[1] = 1;
        uint32_t t = md_estado_tam(); uint8_t *e = malloc(t);
        if (!e || md_estado_guarda(&M, e, t) != t) return -101;
        es_escribe(0, "partidas/00.est", e, t);
        uint8_t basura[100]; memset(basura, 0x5A, sizeof basura);
        es_escribe(0, "partidas/01.est", basura, sizeof basura);   /* una que no es de esta consola: se salta */
        free(e);
    }
    char err[256] = "";
    int x = deco_deshace(DECO_MD, rom, sizeof rom, "Recorrido", 0, &ES, r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    return x;
}

int main(void)
{
    static uint8_t ta[128], tb[128];
    dibuja(ta, 4, 3); dibuja(tb, 4, 77);
    static char fuente[200000];
    snprintf(fuente, sizeof fuente, "%s", CODIGO);
    { size_t q = strlen(fuente); snprintf(fuente + q, sizeof fuente - q, "    rom $008000\n    org $008000\n"); }
    lineas(fuente, sizeof fuente, "SetA", ta, sizeof ta);
    { size_t q = strlen(fuente); snprintf(fuente + q, sizeof fuente - q, "    rom $009000\n    org $009000\n"); }
    lineas(fuente, sizeof fuente, "SetB", tb, sizeof tb);
    es_escribe(0, "prueba.asm", (const uint8_t *)fuente, (uint32_t)strlen(fuente));
    static uint8_t escrito[0x20000 / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_68K; e.big = 1; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    { static const char CAB[] = "SEGA MEGA DRIVE (C)SOMA 2026.DECRECORRIDO              ";
      memcpy(rom + 0x100, CAB, 16); memcpy(rom + 0x110, CAB + 16, 16); memcpy(rom + 0x120, CAB + 32, 24); memcpy(rom + 0x150, CAB + 32, 24);
      memcpy(rom + 0x180, "GM 00000907-00", 14);
      rom[0x1A0] = 0; rom[0x1A1] = 0; rom[0x1A2] = 0; rom[0x1A3] = 0; rom[0x1A4] = 0; rom[0x1A5] = 0x01; rom[0x1A6] = 0xFF; rom[0x1A7] = 0xFF;
      rom[0x1A8] = 0; rom[0x1A9] = 0xFF; rom[0x1AA] = 0; rom[0x1AB] = 0; rom[0x1AC] = 0; rom[0x1AD] = 0xFF; rom[0x1AE] = 0xFF; rom[0x1AF] = 0xFF;
      rom[0x1F0] = 'J'; rom[0x1F1] = 'U'; rom[0x1F2] = 'E';
      deco_md_sumas(rom, sizeof rom); }
    CHECK(!memcmp(rom + 0x8000, ta, 128) && !memcmp(rom + 0x9000, tb, 128));
    struct deco_res r;
    /* sin partidas: solo la primera fase */
    int x = deshace(&r, 0);
    CHECK(!x && r.identica);
    CHECK(busca("tiles/rom_008000.png") >= 0);
    CHECK(busca("tiles/rom_009000.png") < 0);
    CHECK(strstr(texto("juego.txt"), "partidas: ninguna") != 0);
    deco_res_libera(&r);
    /* con una partida en la segunda fase: tambien B */
    x = deshace(&r, 1);
    CHECK(!x && r.identica);
    if (getenv("DECO_VER")) { printf("%s\n", texto("juego.txt")); for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "tiles/")) printf("archivo %s (%u)\n", A[i].ruta, A[i].n); }
    CHECK(busca("tiles/rom_008000.png") >= 0);
    CHECK(busca("tiles/rom_009000.png") >= 0);
    CHECK(strstr(texto("juego.txt"), "partidas: 1, jugadas 900 cuadros") != 0);
    struct deco_res q; char e2[256] = "";
    int y = deco_rehace(&ES, &q, e2, sizeof e2);
    if (y) printf("   rehace: %d %s\n", y, e2);
    CHECK(!y && q.identica && q.rom_hecha && !memcmp(q.rom_hecha, rom, sizeof rom));
    deco_res_libera(&q); deco_res_libera(&r);
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_907] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
