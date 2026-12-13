/* SOMA_774_DECO_COMPLETO: el Deconstructor completo de Game Boy en el anfitrion. Un cartucho de prueba (64 KB, MBC1) con lo que
 * los 30 segundos de siempre no ven:
 *  - codigo al que solo se llega pulsando SELECT (y con un jp hl cuya direccion se calcula): lo encuentra la exploracion por ramas;
 *  - una tabla de saltos con jp hl (ld hl, Tabla ... jp hl) de la que solo se usa la primera entrada;
 *  - un despachador en rst $28 (pop hl ... jp hl) con su tabla detras de la llamada;
 *  - una llamada a otro banco (ld a, 2 / ld [$2000], a / call $4000) por un camino que no se toma.
 * Todo sale como instrucciones (y las tablas como dw con etiquetas), cobertura.txt lo cuenta, y la carpeta vuelve a dar la ROM.
 * SOMA_775_DECO_GRAFICOS: en el banco 1 hay 12 tiles de 2048 que el cartucho nunca ensena: salen como tiles/parece_004100.png;
 * un texto y un mapa de tiles (numeros seguidos) que hay al lado, no. */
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
static const char *texto(const char *r) { int i = busca(r); return i < 0 ? "" : (const char *)A[i].d; }

static const char *const FUENTE =
    "    rom $000000\n    org $0000\n"
    "    rom $000028\n    org $0028\n"
    "Despacha:\n    add a, a\n    pop hl\n    ld e, a\n    ld d, 0\n    add hl, de\n    ld a, [hl+]\n    ld h, [hl]\n    ld l, a\n    jp hl\n"
    "    rom $000100\n    org $0100\n"
    "    nop\n    jp Inicio\n"
    "    db $CE,$ED,$66,$66,$CC,$0D,$00,$0B,$03,$73,$00,$83,$00,$0C,$00,$0D,$00,$08,$11,$1F,$88,$89,$00,$0E\n"
    "    db $DC,$CC,$6E,$E6,$DD,$DD,$D9,$99,$BB,$BB,$67,$63,$6E,$0E,$EC,$CC,$DD,$DC,$99,$9F,$BB,$B9,$33,$3E\n"
    "    db $44,$45,$43,$4F, 0,0,0,0, 0,0,0,0, 0,0,0, $00, 0,0, 0, 1, 1, 0, 0, 1, 0, 0, 0, 0\n"
    "Inicio:\n    di\n    ld sp, $FFFE\n"
    "    ld a, [$C101]\n    ld hl, Tabla\n    add a, a\n    ld e, a\n    ld d, 0\n    add hl, de\n    ld a, [hl+]\n    ld h, [hl]\n    ld l, a\n    jp hl\n"
    "Uno:\n    xor a, a\n    rst $28\n    dw CeroR, UnoR\n"
    "CeroR:\n    ld a, [$C100]\n    cp a, $55\n    jr nz, Sigue\n    ld a, 2\n    ld [$2000], a\n    call $4000\n"
    "Sigue:\n    ld a, $10\n    ldh [$FF00], a\n"
    "Bucle:\n    ldh a, [$FF00]\n    bit 2, a\n    jr nz, Bucle\n"
    "    ld a, $06\n    inc a\n    ld h, a\n    ld a, $00\n    ld l, a\n    jp hl\n"
    "Dos:\n    ld c, $22\n    jr Dos\n"
    "Tres:\n    ld c, $33\n    jr Tres\n"
    "UnoR:\n    ld c, $44\n    jr UnoR\n"
    "Tabla:\n    dw Uno, Dos, Tres\n"
    "    rom $000700\n    org $0700\n"
    "Secreto:\n    ld a, $5A\n    ld [$C200], a\n"
    "Fin:\n    jr Fin\n"
    "    rom $004100\n    org $4100\n"
    "    db $3F,$C0,$3F,$C0,$3F,$C0,$3F,$C0,$3F,$C0,$3F,$C0,$3F,$C0,$3F,$C0\n"
    "    db $FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00\n"
    "    db $FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00\n"
    "    db $FC,$03,$FC,$03,$FC,$03,$FC,$03,$FC,$03,$FC,$03,$FC,$03,$FC,$03\n"
    "    db $3F,$C0,$3F,$C0,$3F,$C0,$3F,$C0,$3F,$C0,$3F,$C0,$3F,$C0,$3F,$C0\n"
    "    db $FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00\n"
    "    db $FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00\n"
    "    db $FC,$03,$FC,$03,$FC,$03,$FC,$03,$FC,$03,$FC,$03,$FC,$03,$FC,$03\n"
    "    db $3F,$C0,$3F,$C0,$3F,$C0,$3F,$C0,$3F,$C0,$3F,$C0,$00,$FF,$00,$FF\n"
    "    db $FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$00,$FF,$00,$FF\n"
    "    db $FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$FF,$00,$00,$FF,$00,$FF\n"
    "    db $FC,$03,$FC,$03,$FC,$03,$FC,$03,$FC,$03,$FC,$03,$00,$FF,$00,$FF\n"
    "    rom $004300\n    org $4300\n"
    "    db $45,$4C,$20,$44,$45,$43,$4F,$4E,$53,$54,$52,$55,$43,$54,$4F,$52\n"
    "    db $20,$44,$45,$20,$53,$4F,$4D,$41,$20,$44,$45,$53,$4D,$4F,$4E,$54\n"
    "    db $41,$20,$4A,$55,$45,$47,$4F,$53,$20,$4C,$49,$42,$52,$45,$53,$2E\n"
    "    db $20,$50,$55,$4C,$53,$41,$20,$53,$54,$41,$52,$54,$20,$50,$41,$52\n"
    "    db $41,$20,$45,$4D,$50,$45,$5A,$41,$52,$20,$4C,$41,$20,$50,$41,$52\n"
    "    db $54,$49,$44,$41,$2E\n"
    "    rom $004400\n    org $4400\n"
    "    db $00,$00,$10,$11,$12,$13,$14,$15,$00,$00,$20,$21,$22,$23,$24,$25\n"
    "    db $00,$00,$10,$11,$12,$13,$14,$15,$00,$00,$20,$21,$22,$23,$24,$25\n"
    "    db $00,$00,$10,$11,$12,$13,$14,$15,$00,$00,$20,$21,$22,$23,$24,$25\n"
    "    db $00,$00,$10,$11,$12,$13,$14,$15,$00,$00,$20,$21,$22,$23,$24,$25\n"
    "    db $00,$00,$10,$11,$12,$13,$14,$15,$00,$00,$20,$21,$22,$23,$24,$25\n"
    "    db $00,$00,$10,$11,$12,$13,$14,$15,$00,$00,$20,$21,$22,$23,$24,$25\n"
    "    db $00,$00,$10,$11,$12,$13,$14,$15,$00,$00,$20,$21,$22,$23,$24,$25\n"
    "    db $00,$00,$10,$11,$12,$13,$14,$15,$00,$00,$20,$21,$22,$23,$24,$25\n"
    "    rom $008000\n    org $4000\n"
    "Banco2:\n    ld b, $07\n    ret\n";

int main(void)
{
    es_escribe(0, "prueba.asm", (const uint8_t *)FUENTE, (uint32_t)strlen(FUENTE));
    static uint8_t rom[65536]; static uint8_t escrito[65536 / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_LR; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e);
      deco_gb_sumas(rom, sizeof rom); }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_GB, rom, sizeof rom, "Prueba del Deconstructor completo", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   codigo %u archivos, %u instrucciones, %u datos; %u ejecutados\n", r.codigo_archivos, r.instrucciones, r.datos, r.ejecutado);
    CHECK(!x && r.identica && r.codigo_archivos == 4);
    const char *b0 = texto("codigo/banco_00.asm"), *b2 = texto("codigo/banco_02.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n----\n%.600s\n", b0, cob, b2); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n", texto("codigo/banco_01.asm")); }
    /* la exploracion: SELECT lleva a Secreto (por un jp hl calculado: sin ejecutarlo no se llega) */
    CHECK(strstr(b0, "ld [$C200], a") != 0);
    const char *m = strstr(cob, " m\303\241s explorando");
    int mas = 0; if (m) { const char *p = m; while (p > cob && p[-1] >= '0' && p[-1] <= '9') p--; mas = atoi(p); }
    printf("   explorando: %d bytes mas\n", mas);
    CHECK(mas >= 5);
    /* la tabla de jp hl: las tres entradas, con etiquetas, y Dos y Tres como instrucciones */
    CHECK(strstr(b0, "ld c, $22") && strstr(b0, "ld c, $33"));
    CHECK(strstr(b0, "dw L00_") && strstr(b0, "; tabla de saltos"));
    /* el despachador en rst $28: lo de detras del rst es una tabla; UnoR, instrucciones */
    CHECK(strstr(b0, "ld c, $44") != 0);
    { const char *p = strstr(b0, "rst $28"); CHECK(p && strstr(p, "\n    dw L00_") == strchr(p, '\n')); }
    /* la llamada a otro banco */
    CHECK(strstr(b2, "ld b, $07") && strstr(b2, "L02_4000:"));
    CHECK(strstr(cob, "banco 02:") && strstr(cob, "tablas de saltos (jp hl): 1") && strstr(cob, "despachador (rst o call): 1"));
    CHECK(strstr(texto("juego.txt"), "explorando por ramas") != 0);
    /* SOMA_775: los graficos que no se vieron */
    const char *b1 = texto("codigo/banco_01.asm");
    CHECK(busca("tiles/parece_004100.png") >= 0 && strstr(b1, "incpng \"tiles/parece_004100.png\", 2bpp, 12"));
    CHECK(busca("tiles/parece_004300.png") < 0 && busca("tiles/parece_004400.png") < 0);
    { int n = 0; for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "tiles/parece_")) n++; CHECK(n == 1); }
    CHECK(strstr(cob, "12 tiles en 1 zonas no se vieron") != 0);
    /* y vuelve a dar la ROM */
    struct deco_res q; char e2[256] = "";
    int y = deco_rehace(&ES, &q, e2, sizeof e2);
    if (y) printf("   rehace: %d %s\n", y, e2);
    CHECK(!y && q.identica && q.rom_hecha && !memcmp(q.rom_hecha, rom, sizeof rom));
    deco_res_libera(&q); deco_res_libera(&r);
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_774] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
