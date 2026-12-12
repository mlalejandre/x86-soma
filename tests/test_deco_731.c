/* SOMA_731_DECONSTRUCTOR: el Deconstructor en el anfitrion.
 *  - el procesador de la Game Boy: todas las instrucciones de ida (bytes -> texto) y vuelta (texto -> bytes), con operandos al azar;
 *  - PNG: lo que se escribe se vuelve a leer igual, y uno de paleta hecho a mano;
 *  - un cartucho de prueba (hecho aqui con el propio ensamblador): tiles en la ROM, un sprite, el fondo, una onda y un tono.
 *    Se deconstruye, la carpeta vuelve a dar la misma ROM, y los cambios en un PNG de tiles, en un sprite y en el codigo llegan a
 *    la ROM (y nada mas); un error en el codigo se dice con su archivo y su linea. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "deco.h"
#include "deco_int.h"

void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void  deco_free(void *p) { free(p); }

/* una carpeta en memoria */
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
static void pon_texto(const char *r, const char *t) { es_escribe(0, r, (const uint8_t *)t, (uint32_t)strlen(t)); }
static const struct deco_es ES = { 0, es_escribe, es_lee, 0, 0 };

static const char *const FUENTE =
    "    rom $000000\n    org $0000\n    ds $100, $FF\n"
    "    nop\n    jp Inicio\n"
    "    db $CE,$ED,$66,$66,$CC,$0D,$00,$0B,$03,$73,$00,$83,$00,$0C,$00,$0D,$00,$08,$11,$1F,$88,$89,$00,$0E\n"
    "    db $DC,$CC,$6E,$E6,$DD,$DD,$D9,$99,$BB,$BB,$67,$63,$6E,$0E,$EC,$CC,$DD,$DC,$99,$9F,$BB,$B9,$33,$3E\n"
    "    db $44,$45,$43,$4F, 0,0,0,0, 0,0,0,0, 0,0,0, $00, 0,0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0\n"
    "Inicio:\n    di\n    ld sp, $FFFE\n"
    "Espera:\n    ldh a, [$FF44]\n    cp a, $90\n    jr nz, Espera\n"
    "    xor a, a\n    ldh [$FF40], a\n"
    "    ld hl, $8010\n    ld de, Tiles\n    ld b, 64\n"
    "Copia:\n    ld a, [de]\n    ld [hl+], a\n    inc de\n    dec b\n    jr nz, Copia\n"
    "    ld hl, $9800\n    ld a, 1\n    ld [hl+], a\n    inc a\n    ld [hl+], a\n    inc a\n    ld [hl+], a\n    inc a\n    ld [hl+], a\n"
    "    ld hl, $FE00\n    ld a, 40\n    ld [hl+], a\n    ld [hl+], a\n    ld a, 2\n    ld [hl+], a\n    xor a, a\n    ld [hl+], a\n"
    "    ld a, $E4\n    ldh [$FF47], a\n    ldh [$FF48], a\n"
    "    ld a, $80\n    ldh [$FF26], a\n    xor a, a\n    ldh [$FF1A], a\n"
    "    ld hl, $FF30\n    ld de, Onda\n    ld b, 16\n"
    "CopiaOnda:\n    ld a, [de]\n    ld [hl+], a\n    inc de\n    dec b\n    jr nz, CopiaOnda\n"
    "    ld a, $80\n    ldh [$FF1A], a\n    ld a, $20\n    ldh [$FF1C], a\n    xor a, a\n    ldh [$FF1D], a\n    ld a, $87\n    ldh [$FF1E], a\n"
    "    ld a, $77\n    ldh [$FF24], a\n    ld a, $FF\n    ldh [$FF25], a\n"
    "    ld a, $93\n    ldh [$FF40], a\n"
    "Bucle:\n    nop\n    jr Bucle\n"
    "Tiles:\n"
    "    db $3C,$3C,$42,$7E,$81,$FF,$A5,$DB,$81,$FF,$99,$E7,$42,$7E,$3C,$3C\n"
    "    db $18,$18,$3C,$24,$7E,$42,$FF,$81,$FF,$99,$7E,$66,$3C,$24,$18,$18\n"
    "    db $F0,$0F,$F0,$0F,$F0,$0F,$F0,$0F,$0F,$F0,$0F,$F0,$0F,$F0,$0F,$F0\n"
    "    db $01,$80,$03,$C0,$07,$E0,$0F,$F0,$1F,$F8,$3F,$FC,$7F,$FE,$FF,$FF\n"
    "Onda:\n    db $01,$23,$45,$67,$89,$AB,$CD,$EF,$FE,$DC,$BA,$98,$76,$54,$32,$10\n"
    "    rom $004000\n    org $4000\n    ds $4000, $FF\n";

/* los bytes distintos, sin las sumas de la cabecera (14D-14F), que se rehacen */
static int igual_menos(const uint8_t *a, const uint8_t *b, uint32_t n, uint32_t *dif) { int k = 0; for (uint32_t i = 0; i < n; i++) if (a[i] != b[i] && (i < 0x14D || i > 0x14F)) { if (k < 32) dif[k] = i; k++; } return k; }

int main(void)
{
    /* ---------------------------------------------------------------- el procesador, ida y vuelta */
    { int malas = 0, hechas = 0; srand(731);
      for (int cb = 0; cb < 2; cb++) for (int op = 0; op < 256; op++) for (int rep = 0; rep < 6; rep++) {
          uint8_t b[4] = { (uint8_t)op, (uint8_t)rand(), (uint8_t)rand(), (uint8_t)rand() };
          if (cb) { b[0] = 0xCB; b[1] = (uint8_t)op; }
          if (!cb && op == 0x10) b[1] = 0;
          int l = lr_largo(b, 4); if (!l) continue;
          char t[96]; uint16_t pc = (uint16_t)(0x4000 + rand() % 0x3F00);
          lr_dis(b, 4, pc, t, sizeof t, 0, 0);
          uint8_t o[8]; const char *e = 0; int n = lr_ensambla(t, pc, 0, 0, o, &e);
          hechas++;
          if (n != l || memcmp(o, b, (size_t)l) || e) { if (malas++ < 5) printf("   no vuelve: %02X %02X %02X -> \"%s\" -> %d\n", b[0], b[1], b[2], t, n); }
      }
      printf("   %d instrucciones de ida y vuelta\n", hechas);
      CHECK(hechas > 2500 && !malas); }
    { char t[96]; uint8_t b[3] = { 0xF8, 0xFD, 0 }; lr_dis(b, 3, 0, t, sizeof t, 0, 0); CHECK(!strcmp(t, "ld hl, sp-3"));
      b[0] = 0xE0; b[1] = 0x80; lr_dis(b, 3, 0, t, sizeof t, 0, 0); CHECK(!strcmp(t, "ldh [$FF80], a"));
      b[0] = 0x18; b[1] = 0xFE; lr_dis(b, 3, 0x150, t, sizeof t, 0, 0); CHECK(!strcmp(t, "jr $0150"));
      uint8_t o[4]; const char *e = 0;
      CHECK(lr_ensambla("LD A , [ HL+ ]", 0, 0, 0, o, &e) == 1 && o[0] == 0x2A);
      CHECK(lr_ensambla("jr $0300", 0x100, 0, 0, o, &e) == 2 && e);                    /* demasiado lejos: se dice */
      CHECK(lr_ensambla("ld a, [hl]", 0, 0, 0, o, &e) == 1 && o[0] == 0x7E);
      CHECK(lr_ensambla("ld a, [$C000]", 0, 0, 0, o, &e) == 3 && o[0] == 0xFA && o[1] == 0 && o[2] == 0xC0);
      CHECK(lr_ensambla("jp hl", 0, 0, 0, o, &e) == 1 && o[0] == 0xE9);
      CHECK(lr_ensambla("mov a, b", 0, 0, 0, o, &e) == 0);
      b[0] = 0xD3; CHECK(lr_largo(b, 3) == 0);                                     /* no existe: va como dato */
      b[0] = 0x10; b[1] = 1; CHECK(lr_largo(b, 3) == 0); }
    /* ---------------------------------------------------------------- PNG */
    { uint32_t px[37 * 21]; for (int i = 0; i < 37 * 21; i++) px[i] = 0xFF000000u | (uint32_t)(i * 2654435761u >> 8);
      uint32_t n = 0; uint8_t *d = deco_png_hace(px, 37, 21, &n); uint32_t w = 0, h = 0; const char *e = 0;
      uint32_t *q = d ? deco_png_lee(d, n, &w, &h, &e) : 0;
      CHECK(q && w == 37 && h == 21 && !memcmp(px, q, sizeof px));
      free(d); free(q);
      /* uno de paleta de 2 bits, sin comprimir (bloque guardado), hecho a mano */
      static const uint8_t P[] = { 0x89,'P','N','G',13,10,26,10, 0,0,0,13,'I','H','D','R', 0,0,0,4, 0,0,0,1, 2, 3, 0,0,0, 0,0,0,0,
                                   0,0,0,6,'P','L','T','E', 255,0,0, 0,0,255, 0,0,0,0,
                                   0,0,0,13,'I','D','A','T', 0x78,0x01, 0x01, 2,0, 0xFD,0xFF, 0, 0x1B, 0,0,0,0, 0,0,0,0,
                                   0,0,0,0,'I','E','N','D', 0,0,0,0 };
      q = deco_png_lee(P, sizeof P, &w, &h, &e);
      CHECK(q && w == 4 && h == 1 && q[0] == 0xFFFF0000u && q[1] == 0xFF0000FFu);
      free(q); }
    /* ---------------------------------------------------------------- un cartucho de prueba */
    pon_texto("prueba.asm", FUENTE);
    static uint8_t rom[32768]; static uint8_t escrito[32768 / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_LR; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e);
      deco_gb_sumas(rom, sizeof rom); }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_GB, rom, sizeof rom, "Prueba del Deconstructor", "anio: 2026\nsinopsis: un cartucho de prueba.\n", &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    printf("   %u archivos, %u bytes; codigo %u archivos, %u instrucciones, %u datos; graficos %u (%u tiles, %u vistos, %u fuera); %u sprites, %u fondos, %u paletas, %u musicas, %u ondas; %u ejecutados\n",
           r.archivos, r.bytes, r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.tiles_rom, r.tiles_vistos, r.tiles_fuera, r.sprites, r.fondos, r.paletas, r.musicas, r.ondas, r.ejecutado);
    CHECK(!x && r.identica);
    CHECK(r.codigo_archivos == 2 && r.instrucciones > 60 && r.graficos >= 1 && r.tiles_rom >= 4 && r.sprites >= 1 && r.fondos >= 1 && r.musicas >= 1 && r.ondas >= 1);
    CHECK(r.previa && r.prev_w == 320 && r.prev_h == 180);
    deco_res_libera(&r);
    static const char *const DEBEN[] = { "juego.txt", "mapa.txt", "LEEME.txt", "vistas.txt", "codigo/banco_00.asm", "codigo/banco_01.asm", "sprites/sprite_001.png",
                                         "fondos/fondo_001.png", "musica/escena_01.vgm", "musica/escena_01.wav", "vista_previa.png", "paletas/paletas.png", 0 };
    for (int i = 0; DEBEN[i]; i++) { int k = busca(DEBEN[i]); if (k < 0) printf("   falta %s\n", DEBEN[i]); CHECK(k >= 0); }
    CHECK(busca("reconstruida.gb") < 0);
    int ti = -1, on = -1; for (int i = 0; i < nA; i++) { if (!strncmp(A[i].ruta, "tiles/rom_", 10)) ti = i; if (!strncmp(A[i].ruta, "sonidos/onda_0", 14)) on = i; }
    CHECK(ti >= 0 && on >= 0);
    { int k = busca("codigo/banco_00.asm"); const char *t = k >= 0 ? (const char *)A[k].d : "";
      CHECK(strstr(t, "ldh a, [$FF44]") && strstr(t, "jr nz, L00_") && strstr(t, "incpng \"tiles/rom_") && strstr(t, "incwave \"sonidos/onda_"));
      k = busca("juego.txt"); t = k >= 0 ? (const char *)A[k].d : "";
      CHECK(strstr(t, "titulo: Prueba del Deconstructor") && strstr(t, "sha256: ") && strstr(t, "nombre interno: DECO") && strstr(t, "sinopsis: un cartucho"));
      k = busca("musica/escena_01.vgm"); CHECK(k >= 0 && A[k].n > 0x100 && !memcmp(A[k].d, "Vgm ", 4) && A[k].d[0x80] == 0 && A[k].d[0x82] == 0x40);
      }
    /* la carpeta da la misma ROM */
    memset(&r, 0, sizeof r);
    x = deco_rehace(&ES, &r, err, sizeof err);
    CHECK(!x && r.identica && r.rom_hecha && !memcmp(r.rom_hecha, rom, sizeof rom) && !strcmp(r.rom_nombre, "reconstruida.gb") && busca("reconstruida.gb") >= 0);
    deco_res_libera(&r);
    /* un pixel de la hoja de tiles */
    uint32_t off_t = (uint32_t)strtoul(A[ti].ruta + 10, 0, 16);
    { uint32_t w, h; const char *e = 0; uint32_t *px = deco_png_lee(A[ti].d, A[ti].n, &w, &h, &e);
      uint8_t *viejo = malloc(A[ti].n); uint32_t vn = A[ti].n; memcpy(viejo, A[ti].d, vn);
      px[0] = px[0] == 0xFF000000u ? 0xFFFFFFFFu : 0xFF000000u;            /* el primer pixel, al reves */
      uint32_t n; uint8_t *d = deco_png_hace(px, w, h, &n); es_escribe(0, A[ti].ruta, d, n); free(d); free(px);
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t dif[32]; int k = x ? -1 : igual_menos(r.rom_hecha, rom, sizeof rom, dif);
      printf("   tile cambiado: %d bytes distintos (%05X...)\n", k, k > 0 ? dif[0] : 0);
      CHECK(!x && !r.identica && k >= 1 && k <= 2 && (dif[0] == off_t || dif[0] == off_t + 1));   /* de blanco a negro: los dos planos del tile */
      deco_res_libera(&r);
      es_escribe(0, A[ti].ruta, viejo, vn); free(viejo); }
    /* un pixel del sprite (el tile 2, en $8020: el segundo de la region) */
    { int k = busca("sprites/sprite_001.png"); uint32_t w, h; const char *e = 0; uint32_t *px = deco_png_lee(A[k].d, A[k].n, &w, &h, &e);
      uint8_t *viejo = malloc(A[k].n); uint32_t vn = A[k].n; memcpy(viejo, A[k].d, vn);
      for (int i = 0; i < 8; i++) px[i] = 0xFF000000u;                    /* la primera fila, negra */
      uint32_t n; uint8_t *d = deco_png_hace(px, w, h, &n); es_escribe(0, "sprites/sprite_001.png", d, n); free(d); free(px);
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t dif[32]; int kd = x ? -1 : igual_menos(r.rom_hecha, rom, sizeof rom, dif);
      printf("   sprite cambiado: %d bytes distintos (%05X), %u trozos; %s\n", kd, kd > 0 ? dif[0] : 0, r.cambios, err);
      CHECK(!x && r.cambios == 1 && kd >= 1 && dif[0] >= off_t + 16 && dif[0] < off_t + 32);
      /* y el mismo tile, distinto en la hoja: se dice */
      { uint32_t w2, h2; uint32_t *p2 = deco_png_lee(A[ti].d, A[ti].n, &w2, &h2, &e); p2[8] = 0xFF555555u; p2[9] = 0xFFAAAAAAu;
        uint8_t *vt = malloc(A[ti].n); uint32_t vtn = A[ti].n; memcpy(vt, A[ti].d, vtn);
        uint32_t n2; uint8_t *d2 = deco_png_hace(p2, w2, h2, &n2); es_escribe(0, A[ti].ruta, d2, n2); free(d2); free(p2);
        deco_res_libera(&r); memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
        CHECK(!x);                                                         /* la hoja va primero y la vista encima: no chocan */
        es_escribe(0, A[ti].ruta, vt, vtn); free(vt); }
      deco_res_libera(&r);
      es_escribe(0, "sprites/sprite_001.png", viejo, vn); free(viejo); }
    /* el codigo */
    { int k = busca("codigo/banco_00.asm"); char *t = malloc(A[k].n + 64); memcpy(t, A[k].d, A[k].n + 1);
      char *p = strstr(t, "ld a, $E4"); CHECK(p != 0);
      if (p) { p[7] = '1'; p[8] = 'B'; }
      es_escribe(0, "codigo/banco_00.asm", (uint8_t *)t, (uint32_t)strlen(t));
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      uint32_t dif[32]; int kd = x ? -1 : igual_menos(r.rom_hecha, rom, sizeof rom, dif);
      CHECK(!x && kd == 1 && r.rom_hecha[dif[0]] == 0x1B);
      deco_res_libera(&r);
      /* un error, con su archivo y su linea */
      if (p) { p[0] = 'x'; p[1] = 'x'; }
      es_escribe(0, "codigo/banco_00.asm", (uint8_t *)t, (uint32_t)strlen(t));
      memset(&r, 0, sizeof r); x = deco_rehace(&ES, &r, err, sizeof err);
      printf("   error: %s\n", err);
      CHECK(x == DECO_E_ENSAMBLA && strstr(err, "codigo/banco_00.asm, l\303\255nea "));
      deco_res_libera(&r);
      free(t); }
    /* el resumen de una carpeta ya hecha */
    { int k = busca("mapa.txt"); struct deco_res q; CHECK(deco_resumen_de((const char *)A[k].d, A[k].n, &q) && q.codigo_archivos == 2 && q.rom_tam == 32768); }
    /* una ROM con las sumas de la cabecera mal (como las de prueba): se dejan como estaban y vuelve a dar la misma */
    { for (int i = 0; i < nA; i++) free(A[i].d);
      nA = 0;
      rom[0x14E] ^= 0x5A; rom[0x14D] ^= 0x01;
      struct deco_res q; char e[256] = "";
      int y = deco_deshace(DECO_GB, rom, sizeof rom, "Sumas mal", 0, &ES, &q, e, sizeof e);
      if (y) printf("   sumas mal: %d %s\n", y, e);
      CHECK(!y && q.identica);
      deco_res_libera(&q);
      int k = busca("mapa.txt"); CHECK(k >= 0 && memmem(A[k].d, A[k].n, "sumas: no", 9));
      y = deco_rehace(&ES, &q, e, sizeof e);
      CHECK(!y && q.identica && q.rom_hecha && q.rom_hecha[0x14E] == rom[0x14E] && q.rom_hecha[0x14D] == rom[0x14D]);
      deco_res_libera(&q); }
    for (int i = 0; i < nA; i++) free(A[i].d);
    TEST_MAIN_END("deco_731");
}
