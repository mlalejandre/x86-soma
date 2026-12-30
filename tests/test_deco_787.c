/* SOMA_787_DECO_NG: el Deconstructor de la Neo Geo en el anfitrion, con la BIOS de prueba de SOMA (tests/ng_rom_692.py; SOMA no trae
 * ninguna de verdad). Un .neo hecho aqui: la ROM P (64 KB) con el ensamblador del 68000 (sus vectores, la cabecera NEO-GEO con el
 * salto USER, el programa en $200 que lee el mando), la S con 32 letras, la M (el Z80 del juego de prueba del 692, que contesta a
 * las ordenes), una V1 y la C con 16 trozos de sprite. Con lo que los 30 segundos no ven: lo que hace el boton D (lo encuentra la
 * exploracion), un estado al que no se llega en una tabla de direcciones, un caso imposible en una de desplazamientos y otro en una
 * de bra.w, la rutina de un trap que nadie llama y la entrada USER de la cabecera. La carpeta vuelve a dar el mismo .neo; las
 * letras y los sprites salen enteros en PNG; un pixel cambiado en un sprite va a la ROM C; un cambio en el codigo llega.
 *   test_deco_787 JUEGO_692.neo BIOS_692.rom */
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

static uint8_t g_bios[131072]; static uint32_t g_bn;
static const uint8_t *bios_prueba(const char *nombre, uint32_t *n) { (void)nombre; if (!g_bn) return 0; *n = g_bn; return g_bios; }
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void pon32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static const char *const FUENTE =
    "    rom $000000\n    org $000000\n"
    "    dc.l $0010F300, Inicio\n    ds $5C, $00\n    dc.l Vbl, Tempo\n    ds $14, $00\n    dc.l Trampa\n    ds $7C, $00\n"
    "    dc.b $4E, $45, $4F, $2D, $47, $45, $4F, $00\n    dc.w $0999\n    dc.l $00010000\n    dc.l $00100000\n    dc.w $0000\n"
    "    ds $0E, $00\n"
    "    jmp (Usuario).l\n    jmp (Nada).l\n    jmp (Nada).l\n    jmp (Nada).l\n"
    "    ds $C6, $00\n"
    "Inicio:\n"
    "    move.w #$1234,($00100010).l\n"
    "Bucle:\n    move.b ($00300000).l,d0\n    not.b d0\n    andi.w #$00FF,d0\n    move.w d0,($00100014).l\n"
    "    btst.l #7,d0\n    beq.s NoSecreto\n    jsr (Secreto).l\n"
    "NoSecreto:\n"
    "    lea Estados(pc),a2\n"
    "    move.w ($00100000).l,d1\n    andi.w #1,d1\n    add.w d1,d1\n    add.w d1,d1\n"
    "    movea.l $00(a2,d1.w),a3\n    jsr (a3)\n"
    "    move.w ($00100014).l,d1\n    andi.w #3,d1\n    cmpi.w #3,d1\n    bhi.s Sigue\n    add.w d1,d1\n"
    "    move.w Saltos(pc,d1.w),d1\n    jmp Saltos(pc,d1.w)\n"
    "Saltos:\n    dc.w Caso0-Saltos, Caso1-Saltos, Caso2-Saltos, Caso3-Saltos\n"
    "Caso0:\n    addq.w #1,($00100004).l\n    bra.s Sigue\n"
    "Caso1:\n    addq.w #2,($00100004).l\n    bra.s Sigue\n"
    "Caso2:\n    addq.w #3,($00100004).l\n    bra.s Sigue\n"
    "Caso3:\n    move.w #$3333,($00100006).l\n"
    "Sigue:\n    move.w ($00100014).l,d1\n    andi.w #$000C,d1\n    jmp Brazos(pc,d1.w)\n"
    "Brazos:\n    bra.w Fin\n    bra.w Izq\n    bra.w Dcha\n    bra.w Ambas\n"
    "Izq:\n    subq.w #1,($00100008).l\n    bra.w Fin\n"
    "Dcha:\n    addq.w #1,($00100008).l\n    bra.w Fin\n"
    "Ambas:\n    move.w #$4444,($00100006).l\n"
    "Fin:\n    addq.l #1,($00100020).l\n    bra.w Bucle\n"
    "Estado0:\n    move.w ($00100014).l,d0\n    btst.l #4,d0\n    beq.s E0Fin\n    move.w #$0001,($00100000).l\n"
    "E0Fin:\n    rts\n"
    "Estado1:\n    addq.w #1,($0010000A).l\n    rts\n"
    "Nunca:\n    move.w #$5555,($00100006).l\n    rts\n"
    "Secreto:\n    move.w #$6666,($0010000C).l\n    rts\n"
    "Usuario:\n    move.w #$7777,($0010000E).l\n    rts\n"
    "Nada:\n    rts\n"
    "Vbl:\n    move.w #$0004,($003C000C).l\n    addq.w #1,($00100002).l\n    rte\n"
    "Tempo:\n    move.w #$0002,($003C000C).l\n    addq.w #1,($00100018).l\n    rte\n"
    "Trampa:\n    move.w #$8888,($00100006).l\n    rte\n"
    "Estados:\n    dc.l Estado0, Estado1, Nunca\n";

int main(int argc, char **argv)
{
    if (argc < 3) { printf("uso: test_deco_787 JUEGO_692.neo BIOS_692.rom\n"); return 1; }
    static uint8_t j692[4 << 20]; uint32_t n692 = 0;
    { FILE *f = fopen(argv[1], "rb"); if (f) { n692 = (uint32_t)fread(j692, 1, sizeof j692, f); fclose(f); } }
    { FILE *f = fopen(argv[2], "rb"); if (f) { g_bn = (uint32_t)fread(g_bios, 1, sizeof g_bios, f); fclose(f); } }
    CHECK(n692 > 4096 && g_bn == 131072);
    deco_pide_bios = bios_prueba;
    uint32_t p692 = le32(j692 + 4), s692 = le32(j692 + 8), m692 = le32(j692 + 12);
    const uint8_t *zm = j692 + 4096 + p692 + s692;                       /* el Z80 del juego de prueba del 692 */
    es_escribe(0, "prueba.asm", (const uint8_t *)FUENTE, (uint32_t)strlen(FUENTE));
    uint32_t P = 0x10000, S = 32 * 32, M = m692, V1 = 4096, C = 16 * 128, N = 4096 + P + S + M + V1 + C;
    static uint8_t neo[4096 + 0x10000 + 1024 + 0x20000 + 4096 + 2048]; CHECK(N <= sizeof neo);
    memset(neo, 0, sizeof neo);
    neo[0] = 'N'; neo[1] = 'E'; neo[2] = 'O'; neo[3] = 1; pon32(neo + 4, P); pon32(neo + 8, S); pon32(neo + 12, M); pon32(neo + 16, V1); pon32(neo + 20, 0); pon32(neo + 24, C);
    pon32(neo + 28, 2026); pon32(neo + 32, 0); pon32(neo + 40, 0x999); memcpy(neo + 44, "PRUEBA DEL DECONSTRUCTOR", 24); memcpy(neo + 77, "SOMA", 4);
    { struct ens e; memset(&e, 0, sizeof e); static uint8_t escrito[0x10000 / 8 + 1]; e.es = &ES; e.cpu = ENS_68K; e.big = 1; e.rom = neo + 4096; e.escrito = escrito; e.rom_tam = P;
      memset(neo + 4096, 0xFF, P);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    uint8_t *s = neo + 4096 + P;                                       /* la capa fija: 32 letras, cada una un dibujo distinto */
    for (int t = 0; t < 32; t++) { uint8_t idx[64]; for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)(((x + y + t) % 5 == 0) ? (t % 15) + 1 : (x == y ? 15 : 0)); teja_pon(TEJA_NEOFIX, idx, s + t * 32); }
    memcpy(neo + 4096 + P + S, zm, M);
    for (uint32_t i = 0; i < V1; i++) neo[4096 + P + S + M + i] = (uint8_t)(i * 37 + (i >> 5));
    uint8_t *cc = neo + 4096 + P + S + M + V1;                          /* los sprites: 16 trozos de 16x16 */
    for (int t = 0; t < 16; t++) { uint8_t idx[256]; for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) { int dx = 2 * x - 15, dy = 2 * y - 15; idx[y * 16 + x] = (uint8_t)(dx * dx + dy * dy < 160 + t * 8 ? 1 + (t + x / 4) % 15 : 0); } teja_pon(TEJA_NEOSPR, idx, cc + t * 128); }
    { uint8_t idx[256], b[128]; teja_lee(TEJA_NEOSPR, cc + 3 * 128, idx); teja_pon(TEJA_NEOSPR, idx, b); CHECK(!memcmp(b, cc + 3 * 128, 128)); }
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(neo, 1, N, f); fclose(f); } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    { uint32_t g = g_bn; g_bn = 0; int x0 = deco_deshace(DECO_NG, neo, N, "Prueba", 0, &ES, &r, err, sizeof err);
      CHECK(!x0 && r.identica && texto("cobertura.txt") && strstr(texto("cobertura.txt"), "con la BIOS de SOMA")); if (!x0) deco_res_libera(&r); g_bn = g;   /* SOMA_1402_NEOGEO_BIOS */
      for (int i = 0; i < nA; i++) free(A[i].d); nA = 0; err[0] = 0; }
    int x = deco_deshace(DECO_NG, neo, N, "Prueba de Neo Geo", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; %u hojas (%u letras, %u sprites), %u fotos, %u musicas\n",
           r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.tiles_rom, r.sprites, r.fondos, r.musicas);
    CHECK(!x && r.identica && r.graficos == 2 && r.tiles_rom == 32 && r.sprites == 16 && r.fondos >= 1);
    const char *p0 = texto("codigo/p_00.asm"), *cob = texto("cobertura.txt"), *ma = texto("codigo/m.asm");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n----\n%.3000s\n", p0, cob, ma); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n", texto("mapa.txt"), texto("juego.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: Neo Geo") && strstr(texto("juego.txt"), "PRUEBA DEL DECONSTRUCTOR") && strstr(texto("mapa.txt"), "consola: ng"));
    CHECK(strstr(p0, "    rom $001000") && strstr(p0, "    org $000000") && strstr(p0, "move.w #$1234,($00100010).l"));
    CHECK(strstr(ma, "    cpu z80") && strstr(ma, "jp M_0") && strstr(texto("codigo/s.asm"), "incpng \"tiles/fija_00.png\", neofix, 32") && strstr(texto("codigo/c.asm"), "incpng \"tiles/sprites_000.png\", neospr, 16"));
    CHECK(busca("muestras/v1.bin") >= 0 && strstr(texto("codigo/v.asm"), "incbin \"muestras/v1.bin\", 4096"));
    /* lo que solo se ve explorando: el boton D */
    CHECK(strstr(cob, "explorando por ramas") && !strstr(cob, " 0 dieron c\303\263digo nuevo") && strstr(p0, "move.w #$6666"));
    /* las tablas, el trap y la entrada USER */
    CHECK(strstr(p0, "move.w #$5555") && strstr(p0, "dc.l L_"));
    CHECK(strstr(p0, "move.w #$3333") && strstr(p0, "dc.w L_"));
    CHECK(strstr(p0, "move.w #$4444"));
    CHECK(strstr(p0, "move.w #$8888") && strstr(p0, "move.w #$7777") && strstr(p0, "jmp (L_"));
    deco_res_libera(&r);
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == N && !memcmp(r.rom_hecha, neo, N) && !strcmp(r.rom_nombre, "reconstruida.neo"));
    deco_res_libera(&r);
    /* SOMA_1421_NEOGEO_CALIBRA: la ROM P como la guarda MAME, con los bytes de cada palabra cambiados: la misma carpeta, y el .neo sale como estaba */
    { static uint8_t rev[sizeof neo]; memcpy(rev, neo, N); for (uint32_t i = 4096; i < 4096 + P; i += 2) { rev[i] = neo[i + 1]; rev[i + 1] = neo[i]; }
      char *antes = strdup(p0); struct deco_res q; for (int i = 0; i < nA; i++) free(A[i].d);
      nA = 0; x = deco_deshace(DECO_NG, rev, N, "Prueba de Neo Geo", 0, &ES, &q, err, sizeof err); if (x) printf("   al reves: %d %s\n", x, err);
      CHECK(!x && q.identica && !strcmp(antes, texto("codigo/p_00.asm")) && strstr(texto("mapa.txt"), "bits: al reves")); if (!x) deco_res_libera(&q);
      x = deco_rehace(&ES, &q, err, sizeof err); CHECK(!x && q.identica && q.rom_tam == N && !memcmp(q.rom_hecha, rev, N)); if (!x) deco_res_libera(&q);
      free(antes); for (int i = 0; i < nA; i++) free(A[i].d);
      nA = 0; x = deco_deshace(DECO_NG, neo, N, "Prueba de Neo Geo", 0, &ES, &q, err, sizeof err); CHECK(!x); if (!x) deco_res_libera(&q); p0 = texto("codigo/p_00.asm"); }
    /* un pixel de un sprite va a la ROM C */
    { int k = busca("tiles/sprites_000.png");
      uint32_t w, h; const char *e = 0; uint32_t *px = k >= 0 ? deco_png_lee(A[k].d, A[k].n, &w, &h, &e) : 0;
      CHECK(px && w == 256 && h == 16);
      if (px) {
          uint8_t *antes = malloc(A[k].n); uint32_t an = A[k].n; memcpy(antes, A[k].d, an);
          px[0] = 0xFF000000u;                                              /* la esquina del primer trozo: el color 15 */
          uint32_t nn; uint8_t *d = deco_png_hace(px, w, h, &nn); es_escribe(0, "tiles/sprites_000.png", d, nn); free(d); free(px);
          memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
          uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, neo, N, &pri);
          printf("   sprite cambiado: %d bytes distintos (el primero en %05X)\n", kd, pri);
          CHECK(!x && kd == 4 && pri == 4096 + P + S + M + V1 + 0x40);
          deco_res_libera(&r);
          es_escribe(0, "tiles/sprites_000.png", antes, an); free(antes);
      } }
    { int k = busca("codigo/p_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      char *p = strstr(t, "move.w #$5555"); CHECK(p != 0);
      if (p) p[12] = '6';
      es_escribe(0, "codigo/p_00.asm", (uint8_t *)t, (uint32_t)strlen(t)); free(t);
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, neo, N, &pri);
      printf("   un byte cambiado: %d bytes distintos (el primero en %05X)\n", kd, pri);
      CHECK(!x && !r.identica && kd == 1 && r.rom_hecha[pri] == 0x56 && neo[pri] == 0x55);
      deco_res_libera(&r); }
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_787] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
