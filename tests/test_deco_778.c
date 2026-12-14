/* SOMA_778_DECO_SMS: el Deconstructor de la Master System (y la Game Gear) en el anfitrion.
 *  - el Z80: todas las instrucciones documentadas (sin prefijo, CB, ED, DD/FD, DDCB/FDCB) con operandos al azar, de ida (bytes ->
 *    texto) y vuelta (texto -> bytes); las no documentadas van como datos;
 *  - un cartucho de 32 KB hecho con el propio ensamblador, con lo que los 30 segundos no ven: lo que hace la pausa (NMI, la
 *    encuentra la exploracion), un caso imposible en una tabla de jp (lo que hace sdcc con un switch), un estado al que no se
 *    llega en una tabla de punteros que se llama con call a un jp (hl), otro detras de un despachador en rst $10, la rutina de
 *    rst $08 que nadie llama, 16 tiles que nunca se cargan (parece_) y un texto y un mapa de tiles que no deben salir. La carpeta
 *    vuelve a dar la misma ROM; un cambio en el codigo llega a la ROM con la suma de la cabecera rehecha; un pixel cambiado en el
 *    fondo llega a su tile. */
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
    "    rom $000000\n    org $0000\n"
    "    di\n    jp Inicio\n"
    "    rom $000008\n    org $0008\n"
    "Rst08:\n    ld a, $08\n    ld ($C020), a\n    ret\n"
    "    rom $000010\n    org $0010\n"
    "Despacha:\n    pop hl\n    add a, a\n    ld e, a\n    ld d, $00\n    add hl, de\n    ld a, (hl)\n    inc hl\n    ld h, (hl)\n    ld l, a\n    jp (hl)\n"
    "    rom $000038\n    org $0038\n"
    "Irq:\n    push af\n    in a, ($BF)\n    ld a, $01\n    ld ($C010), a\n    pop af\n    ei\n    reti\n"
    "    rom $000066\n    org $0066\n"
    "Nmi:\n    push af\n    ld a, $01\n    ld ($C011), a\n    pop af\n    retn\n"
    "Inicio:\n    im 1\n    ld sp, $DFF0\n"
    "    ld hl, Registros\n    ld b, $0B\n    ld c, $80\n"
    "PonReg:\n    ld a, (hl)\n    out ($BF), a\n    ld a, c\n    out ($BF), a\n    inc hl\n    inc c\n    djnz PonReg\n"
    "    ld a, $00\n    out ($BF), a\n    ld a, $C0\n    out ($BF), a\n    ld hl, Paleta\n    ld b, $20\n    ld c, $BE\n    otir\n"
    "    ld a, $20\n    out ($BF), a\n    ld a, $40\n    out ($BF), a\n    ld hl, Tiles\n    ld b, $80\n    ld c, $BE\n    otir\n"
    "    ld a, $00\n    out ($BF), a\n    ld a, $78\n    out ($BF), a\n    ld de, $0380\n"
    "Llena:\n    ld a, e\n    and $03\n    inc a\n    out ($BE), a\n    xor a\n    out ($BE), a\n    dec de\n    ld a, d\n    or e\n    jr nz, Llena\n"
    "    ld a, $00\n    out ($BF), a\n    ld a, $7F\n    out ($BF), a\n    ld a, $D0\n    out ($BE), a\n"
    "    ld a, $E0\n    out ($BF), a\n    ld a, $81\n    out ($BF), a\n"
    "    xor a\n    ld ($C000), a\n    ei\n"
    "Bucle:\n    ld a, ($C010)\n    or a\n    jr z, Bucle\n    xor a\n    ld ($C010), a\n"
    "    in a, ($DC)\n    cpl\n    ld ($C001), a\n"
    "    ld a, ($C011)\n    or a\n    jr z, NoSecreto\n    xor a\n    ld ($C011), a\n    call Secreto\n"
    "NoSecreto:\n"
    "    ld a, ($C000)\n    and $01\n    ld l, a\n    ld h, $00\n    add hl, hl\n    ld de, Estados\n    add hl, de\n"
    "    ld a, (hl)\n    inc hl\n    ld h, (hl)\n    ld l, a\n    call JpHl\n"
    "    ld a, ($C001)\n    and $03\n    ld c, a\n    ld b, $00\n    ld hl, Saltos\n    add hl, bc\n    add hl, bc\n    add hl, bc\n    jp (hl)\n"
    "Saltos:\n    jp Caso0\n    jp Caso1\n    jp Caso2\n    jp Caso3\n"
    "Caso0:\n    ld hl, $C030\n    inc (hl)\n    jr Sigue\n"
    "Caso1:\n    ld hl, $C031\n    inc (hl)\n    jr Sigue\n"
    "Caso2:\n    ld hl, $C032\n    inc (hl)\n    jr Sigue\n"
    "Caso3:\n    ld a, $33\n    ld ($C020), a\n"
    "Sigue:\n    ld a, ($C001)\n    rrca\n    rrca\n    and $03\n    rst $10\n"
    "    dw Arr0, Arr1, Arr2, Arr3\n"
    "Arr0:\n    jp Bucle\n"
    "Arr1:\n    ld hl, $C040\n    inc (hl)\n    jp Bucle\n"
    "Arr2:\n    ld hl, $C041\n    inc (hl)\n    jp Bucle\n"
    "Arr3:\n    ld a, $44\n    ld ($C020), a\n    jp Bucle\n"
    "JpHl:\n    jp (hl)\n"
    "Estado0:\n    ld a, ($C001)\n    and $10\n    ret z\n    ld a, $01\n    ld ($C000), a\n    ret\n"
    "Estado1:\n    ld hl, $C042\n    inc (hl)\n    ret\n"
    "Nunca:\n    ld a, $55\n    ld ($C020), a\n    ret\n"
    "Secreto:\n    ld a, $77\n    ld ($C021), a\n    ld hl, $C043\n    inc (hl)\n    ret\n"
    "Estados:\n    dw Estado0, Estado1, Nunca\n"
    "Registros:\n    db $06, $A0, $FF, $FF, $FF, $FF, $FB, $00, $00, $00, $FF\n"
    "Paleta:\n    db $00, $3F, $03, $0C, $30, $0F, $33, $3C, $15, $2A, $01, $04, $10, $05, $11, $14\n"
    "    db $00, $3F, $03, $0C, $30, $0F, $33, $3C, $15, $2A, $01, $04, $10, $05, $11, $14\n";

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
static void tile_sms(int t, int otros, uint8_t *b)
{
    for (int y = 0; y < 8; y++) for (int p = 0; p < 4; p++) { uint8_t v = 0; for (int x = 0; x < 8; x++) { int c = pixel(t, x, y); if (otros && c) c = c % 15 + 1; v |= (uint8_t)((c >> p & 1) << (7 - x)); } b[y * 4 + p] = v; }
}
static void bytes_asm(char *o, size_t cap, const char *et, const uint8_t *b, size_t n)
{
    size_t k = strlen(o); if (et) k += (size_t)snprintf(o + k, cap - k, "%s:\n", et);
    for (size_t i = 0; i < n; i += 16) { k += (size_t)snprintf(o + k, cap - k, "    db "); for (size_t j = i; j < i + 16 && j < n; j++) k += (size_t)snprintf(o + k, cap - k, "$%02X%s", b[j], j + 1 < i + 16 && j + 1 < n ? ", " : "\n"); }
}
static int distintos(const uint8_t *a, const uint8_t *b, uint32_t n, uint32_t *pri) { int k = 0; for (uint32_t i = 0; i < n; i++) if (a[i] != b[i]) { if (!k) *pri = i; k++; } return k; }

int main(void)
{
    /* ---------------------------------------------------------------- el Z80, ida y vuelta */
    { int buenas = 0, malas = 0, cuantas = 0; srand(778); static const uint8_t PRE[7][2] = { { 0, 0 }, { 0xCB, 0 }, { 0xED, 0 }, { 0xDD, 0 }, { 0xFD, 0 }, { 0xDD, 0xCB }, { 0xFD, 0xCB } };
      for (int pre = 0; pre < 7; pre++) for (int c = 0; c < 256; c++) {
          if (!pre && (c == 0xCB || c == 0xED || c == 0xDD || c == 0xFD)) continue;   /* los prefijos: con su tabla */
          int vale = 0;
          for (int r = 0; r < 12; r++) {
              uint8_t b[8]; int k = 0; if (pre) b[k++] = PRE[pre][0];
              if (pre >= 5) { b[k++] = 0xCB; b[k++] = (uint8_t)rand(); b[k++] = (uint8_t)c; } else b[k++] = (uint8_t)c;
              while (k < 8) b[k++] = (uint8_t)rand();
              uint8_t o[8]; char t[64]; uint16_t pc = (uint16_t)(rand() % 0xC000);
              int l = z80_dis(b, 8, pc, t, sizeof t, 0, 0); if (!l) break;
              vale = 1;
              const char *e = 0; int n = z80_ensambla(t, pc, 0, 0, o, &e);
              if (n != l || e || memcmp(o, b, (size_t)l)) { if (malas < 5) printf("   mal: %s\n", t); malas++; } else buenas++;
          }
          cuantas += vale;
      }
      printf("   Z80: %d instrucciones documentadas, %d de ida y vuelta, %d mal\n", cuantas, buenas, malas);
      CHECK(!malas && cuantas == 696 && buenas == 696 * 12);
      uint8_t o[8]; const char *e = 0; char t[64];
      CHECK(z80_ensambla("ld (ix+$05), $12", 0, 0, 0, o, &e) == 4 && o[0] == 0xDD && o[1] == 0x36 && o[2] == 0x05 && o[3] == 0x12);
      CHECK(z80_ensambla("BIT 3, (IY-$04)", 0, 0, 0, o, &e) == 4 && o[0] == 0xFD && o[1] == 0xCB && o[2] == 0xFC && o[3] == 0x5E);
      CHECK(z80_ensambla("jp (ix)", 0, 0, 0, o, &e) == 2 && o[0] == 0xDD && o[1] == 0xE9);
      CHECK(z80_ensambla("ex af, af'", 0, 0, 0, o, &e) == 1 && o[0] == 0x08);
      CHECK(z80_ensambla("in a, (c)", 0, 0, 0, o, &e) == 2 && o[0] == 0xED && o[1] == 0x78);
      CHECK(z80_ensambla("ld sp, ix", 0, 0, 0, o, &e) == 2 && o[0] == 0xDD && o[1] == 0xF9);
      CHECK(z80_ensambla("jr $0200", 0, 0, 0, o, &e) == 2 && e);           /* no llega */
      uint8_t ixh[2] = { 0xDD, 0x24 }; CHECK(z80_dis(ixh, 2, 0, t, sizeof t, 0, 0) == 0);   /* inc ixh: no documentada */
      uint8_t ld[3] = { 0xDD, 0x66, 0x02 }; CHECK(z80_dis(ld, 3, 0, t, sizeof t, 0, 0) == 3 && !strcmp(t, "ld h, (ix+$02)")); }

    /* ---------------------------------------------------------------- un cartucho */
    static char fuente[131072];
    snprintf(fuente, sizeof fuente, "%s", FUENTE);
    { uint8_t vis[4 * 32]; for (int t = 0; t < 4; t++) tile_sms(t + 4, 0, vis + t * 32);
      bytes_asm(fuente, sizeof fuente, "Tiles", vis, sizeof vis);
      uint8_t esc[16 * 32]; for (int t = 0; t < 16; t++) tile_sms(t, 1, esc + t * 32);   /* otros colores: no son los bytes de los que se ven */
      size_t k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $002000\n    org $2000\n");
      bytes_asm(fuente, sizeof fuente, "Escondidos", esc, sizeof esc);
      const char *tx = "UN TEXTO QUE NO ES UN DIBUJO: 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ, Y MAS LETRAS.";
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $002400\n    org $2400\n");
      bytes_asm(fuente, sizeof fuente, "Textos", (const uint8_t *)tx, strlen(tx));
      uint8_t mapa[256]; for (int i = 0; i < 128; i++) { mapa[i * 2] = (uint8_t)(i + 1); mapa[i * 2 + 1] = 0; }
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $002500\n    org $2500\n");
      bytes_asm(fuente, sizeof fuente, "Mapa", mapa, sizeof mapa);
      k = strlen(fuente); snprintf(fuente + k, sizeof fuente - k, "    rom $007FF0\n    org $7FF0\n    db $54, $4D, $52, $20, $53, $45, $47, $41, $FF, $FF, $00, $00, $78, $07, $00, $4C\n"); }
    es_escribe(0, "prueba.asm", (const uint8_t *)fuente, (uint32_t)strlen(fuente));
    static uint8_t rom[32768]; static uint8_t escrito[sizeof rom / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_Z80; e.big = 0; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    deco_sms_sumas(rom, sizeof rom);
    CHECK(rom[0x7FFA] || rom[0x7FFB]);
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_SMS, rom, sizeof rom, "Prueba de Master System", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos de codigo, %u instrucciones, %u datos; graficos %u (%u tiles, %u vistos, %u fuera); %u sprites, %u fondos, %u paletas, %u musicas\n",
           r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.tiles_rom, r.tiles_vistos, r.tiles_fuera, r.sprites, r.fondos, r.paletas, r.musicas);
    CHECK(!x && r.identica && r.codigo_archivos == 2 && r.fondos >= 1 && r.graficos >= 2);
    const char *b0 = texto("codigo/banco_00.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n", b0, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n%s\n", texto("mapa.txt"), texto("juego.txt")); }
    CHECK(strstr(texto("juego.txt"), "consola: Master System") && strstr(texto("juego.txt"), "(bien)") && strstr(texto("mapa.txt"), "sumas: si"));
    CHECK(strstr(b0, "    org $0000") && strstr(b0, "incpng \"tiles/rom_") && strstr(texto("codigo/banco_01.asm"), "; la cabecera: TMR SEGA") && strstr(texto("codigo/banco_01.asm"), "    org $4000"));
    /* lo que solo se ve explorando: la pausa */
    CHECK(strstr(cob, "explorando por ramas") && !strstr(cob, " 0 dieron c\303\263digo nuevo") && strstr(b0, "ld a, $77"));
    /* las tablas */
    CHECK(strstr(b0, "ld a, $33") != 0);                                   /* Caso3, en la tabla de jp */
    CHECK(strstr(b0, "ld a, $55") && strstr(b0, "dw L00_"));                /* Nunca, en la tabla que se llama con call JpHl */
    CHECK(strstr(b0, "ld a, $44") && strstr(cob, "detr\303\241s de un despachador: 1"));   /* Arr3, detras de rst $10 */
    CHECK(strstr(b0, "ld a, $08") && strstr(cob, "llevan a c\303\263digo no ejecutado: 1"));   /* rst $08 */
    CHECK(strstr(cob, "tablas de saltos (ld hl, tabla ... jp (hl), y detr\303\241s de un despachador): 3"));
    CHECK(strstr(b0, "jp (hl)") && strstr(b0, "rst $10") && strstr(b0, "out ($BF), a") && strstr(b0, "otir"));
    /* los graficos que no se vieron: los 16 de Escondidos; el texto y el mapa, no */
    { int n = 0; for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "tiles/parece_")) n++; CHECK(n == 1); }
    CHECK(busca("tiles/parece_002000.png") >= 0 && strstr(b0, "incpng \"tiles/parece_002000.png\", sms, 16"));
    deco_res_libera(&r);
    /* la carpeta da la misma ROM */
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    if (x) printf("   rehace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.rom_hecha && r.rom_tam == sizeof rom && !memcmp(r.rom_hecha, rom, sizeof rom) && !strcmp(r.rom_nombre, "reconstruida.sms"));
    deco_res_libera(&r);
    /* el codigo: un valor cambiado llega a la ROM, y la suma de la cabecera se rehace */
    { int k = busca("codigo/banco_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      uint8_t *orig = malloc(A[k].n); uint32_t on = A[k].n; memcpy(orig, A[k].d, on);
      char *p = strstr(t, "ld a, $55"); CHECK(p != 0);
      if (p) p[8] = '6';
      es_escribe(0, "codigo/banco_00.asm", (uint8_t *)t, (uint32_t)strlen(t));
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t pri = 0; int kd = x ? -1 : distintos(r.rom_hecha, rom, sizeof rom, &pri);
      printf("   un byte cambiado: %d bytes distintos (el primero en %04X)\n", kd, pri);
      CHECK(!x && !r.identica && kd >= 2 && kd <= 3 && r.rom_hecha[pri] == 0x56 && rom[pri] == 0x55);
      { uint16_t s = 0; for (uint32_t i = 0; i < 0x7FF0; i++) s = (uint16_t)(s + r.rom_hecha[i]); CHECK(!x && s == (uint16_t)(r.rom_hecha[0x7FFA] | r.rom_hecha[0x7FFB] << 8)); }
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
          CHECK(!x && r.cambios == 1 && kd >= 1 && kd <= 6);
          deco_res_libera(&r);
      } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_778] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
