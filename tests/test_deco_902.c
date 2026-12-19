/* SOMA_902_DECO_SONIDO_RUTINA: la prueba de sonido con un controlador que pide las canciones con su direccion (como Echo, el de
 * Dragon's Castle), no con un numero. Un cartucho con su propio controlador en el Z80 (escrito aqui a mano, 54 bytes): espera un
 * 1 en $1FFF y la direccion de la cancion en $1FFD-$1FFE (por la ventana de la ROM), la borra y toca sus bytes en el PSG hasta un 0.
 * El juego solo pide la primera de una tabla de tres. Se comprueba que el buzon de numeros (SOMA_887) no vale aqui (sin direccion
 * no suena nada) y que la prueba por la rutina saca las tres (musica/sonido_XXXXXX.wav, con sonido de verdad), y la carpeta da la
 * misma ROM. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "deco.h"
#include "deco_int.h"
#include "png_enc.h"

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
static uint32_t dondeest(const uint8_t *rom, uint32_t n, const uint8_t *b, uint32_t bn) { for (uint32_t i = 0; i + bn <= n; i++) if (!memcmp(rom + i, b, bn)) return i; return 0xFFFFFFFFu; }
static const char *const CODIGO =
    "    rom $000000\n    org $000000\n"
    "    dc.l $00FFFE00, Inicio\n    ds $F8, $00\n"
    "    ds $100, $20\n"
    "Inicio:\n"
    "    move.w #$2700,sr\n"
    /* el controlador al Z80: bus pedido, en reset; se copia; $1FFF a 0; fuera de reset y bus suelto */
    "    move.w #$0100,($00A11100).l\n    move.w #$0000,($00A11200).l\n"
    "    lea (Z80prog).l,a0\n    lea ($00A00000).l,a1\n    moveq #53,d7\n"
    "Zc:\n    move.b (a0)+,(a1)+\n    dbf d7,Zc\n"
    "    move.b #0,($00A01FFF).l\n    move.w #$0100,($00A11200).l\n    move.w #$0000,($00A11100).l\n"
    "    lea ($00C00004).l,a6\n"
    "    move.w #$8004,(a6)\n    move.w #$8154,(a6)\n    move.w #$8230,(a6)\n    move.w #$8407,(a6)\n    move.w #$857C,(a6)\n"
    "    move.w #$8D3F,(a6)\n    move.w #$8F02,(a6)\n    move.w #$9000,(a6)\n"
    "    lea (Cancion0).l,a0\n    bsr.w PideSonido\n"
    "    move.w #$8144,(a6)\n"
    "Bucle:\n    move.w (a6),d0\n    btst.l #3,d0\n    beq.s Bucle\n"
    "Espera:\n    move.w (a6),d0\n    btst.l #3,d0\n    bne.s Espera\n"
    "    bra.s Bucle\n"
    /* pedir una cancion: a0 = su direccion (en los primeros 32 KB: la ventana del Z80 en el banco 0) */
    "PideSonido:\n    move.w #$0100,($00A11100).l\n"
    "PsEsp:\n    btst.b #0,($00A11100).l\n    bne.s PsEsp\n"
    "    move.l a0,d0\n    move.b d0,($00A01FFD).l\n    lsr.w #8,d0\n    or.b #$80,d0\n    move.b d0,($00A01FFE).l\n"
    "    move.b #1,($00A01FFF).l\n    move.w #$0000,($00A11100).l\n    rts\n"
    "Z80prog:\n"
    "    dc.b $F3,$31,$00,$20,$21,$00,$60,$06,$09,$36,$00,$10,$FC,$3A,$FF,$1F\n"
    "    dc.b $B7,$28,$FA,$2A,$FD,$1F,$AF,$32,$FF,$1F,$32,$FD,$1F,$32,$FE,$1F\n"
    "    dc.b $7C,$B7,$28,$E9,$7E,$B7,$28,$E5,$32,$11,$7F,$23,$01,$00,$10,$0B\n"
    "    dc.b $78,$B1,$20,$FB,$18,$EE\n"
    "Tabla:\n    dc.l Cancion0, Cancion1, Cancion2\n";

static void cancion(uint8_t *d, uint32_t *n, int k)
{
    uint32_t w = 0;
    d[w++] = 0x90;                                                    /* canal 0 a todo volumen */
    for (int i = 0; i < 24; i++) { d[w++] = (uint8_t)(0x80 | ((k * 5 + i * 3) & 15)); d[w++] = (uint8_t)(((k * 7 + i * 5) & 0x3F) | 0x01); }
    d[w++] = 0x9F;                                                    /* y se calla */
    d[w++] = 0;
    *n = w;
}
static void monta(uint8_t *rom, const char *fuente)
{
    static uint8_t escrito[0x20000 / 8 + 1];
    es_escribe(0, "prueba.asm", (const uint8_t *)fuente, (uint32_t)strlen(fuente));
    struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_68K; e.big = 1; e.rom = rom; e.escrito = escrito; e.rom_tam = 0x20000;
    memset(rom, 0xFF, 0x20000); memset(escrito, 0, sizeof escrito);
    const char *ar[1] = { "prueba.asm" };
    int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
    CHECK(!r); e.escrito = 0; ens_libera(&e);
    static const char CAB[] = "SEGA MEGA DRIVE (C)SOMA 2026.DECSONIDO                  ";
    memcpy(rom + 0x100, CAB, 16); memcpy(rom + 0x110, CAB + 16, 16); memcpy(rom + 0x120, CAB + 32, 24); memcpy(rom + 0x150, CAB + 32, 24);
    memcpy(rom + 0x180, "GM 00000902-00", 14);
    rom[0x1A0] = 0; rom[0x1A1] = 0; rom[0x1A2] = 0; rom[0x1A3] = 0; rom[0x1A4] = 0; rom[0x1A5] = 0x01; rom[0x1A6] = 0xFF; rom[0x1A7] = 0xFF;
    rom[0x1A8] = 0; rom[0x1A9] = 0xFF; rom[0x1AA] = 0; rom[0x1AB] = 0; rom[0x1AC] = 0; rom[0x1AD] = 0xFF; rom[0x1AE] = 0xFF; rom[0x1AF] = 0xFF;
    rom[0x1F0] = 'J'; rom[0x1F1] = 'U'; rom[0x1F2] = 'E';
    deco_md_sumas(rom, 0x20000);
}
static int con_sonido(const char *ruta)
{
    int i = busca(ruta); if (i < 0 || A[i].n < 44 + 2000) return 0;
    int pico = 0; for (uint32_t k = 44; k + 1 < A[i].n; k += 2) { int v = (int16_t)(A[i].d[k] | A[i].d[k + 1] << 8); if (v < 0) v = -v; if (v > pico) pico = v; }
    return pico > 500;
}

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    static uint8_t can[3][64]; uint32_t ncan[3];
    for (int k = 0; k < 3; k++) cancion(can[k], &ncan[k], k);
    static char fuente[200000];
    snprintf(fuente, sizeof fuente, "%s", CODIGO);
    for (int k = 0; k < 3; k++) { char et[24]; snprintf(et, sizeof et, "Cancion%d", k); lineas(fuente, sizeof fuente, et, can[k], ncan[k]); }
    static uint8_t rom[0x20000];
    monta(rom, fuente);
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    uint32_t o[3]; for (int k = 0; k < 3; k++) { o[k] = dondeest(rom, sizeof rom, can[k], ncan[k]); CHECK(o[k] < 0x8000); }
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_MD, rom, sizeof rom, "Sonido", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    CHECK(!x && r.identica);
    const char *j = texto("juego.txt");
    if (getenv("DECO_VER")) printf("%s\n%s\n", j, texto("musica/prueba_de_sonido.txt"));
    CHECK(strstr(j, "pedidos a la rutina del juego con la direcci") != 0);
    CHECK(strstr(j, "0 canciones y 3 efectos") != 0);
    for (int k = 0; k < 3; k++) { char p[64]; snprintf(p, sizeof p, "musica/sonido_%06X.wav", o[k]); CHECK(con_sonido(p)); snprintf(p, sizeof p, "musica/sonido_%06X.vgm", o[k]); CHECK(busca(p) >= 0); }
    struct deco_res q; char e2[256] = "";
    int y = deco_rehace(&ES, &q, e2, sizeof e2);
    if (y) printf("   rehace: %d %s\n", y, e2);
    CHECK(!y && q.identica && q.rom_hecha && !memcmp(q.rom_hecha, rom, sizeof rom));
    deco_res_libera(&q); deco_res_libera(&r);
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_902] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
