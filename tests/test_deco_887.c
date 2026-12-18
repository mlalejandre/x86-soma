/* SOMA_887_DECO_MUSICA: la prueba de sonido del Deconstructor de Mega Drive, en el anfitrion. Un cartucho de prueba (128 KB) con un
 * controlador de sonido como SMPS (el de Sonic): una cola de dos huecos ($FFF00A y $FFF00B) donde el juego deja el numero de lo que
 * quiere oir; el controlador (cada cuadro) los recoge poniendolos a 0 y toca sus notas en el PSG. Tiene tres canciones ($81, $82 y
 * $83, la ultima de 7 s), dos efectos ($A0 y $A1, cortos) y un alias ($90: la misma cancion que $81). En los 30 s que se juegan el
 * juego pide $A1 por $FFF00B (como el SEGA de Sonic), $81 por $FFF00A, a los 5 s cambia a $82, y luego $A0. Como en Sonic, mientras
 * se prueba un numero el juego tiene que quedarse sin pedir nada por ningun hueco: si no, $82 taparia a $81 en su grabacion.
 * Se comprueba que el Deconstructor encuentra el buzon, saca las cinco (VGM y WAV), dice cual es cada una, cuenta el alias, que los
 * VGM tienen las notas y que la carpeta sigue dando la misma ROM. */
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
    "    rom $000000\n    org $000000\n"
    "    dc.l $00FFFE00, Inicio\n    ds $F8, $00\n"
    "    ds $100, $20\n"                                                 /* la cabecera de Sega: se pone luego */
    "Inicio:\n"
    "    move.w #$2700,sr\n"
    "    lea ($00C00004).l,a0\n"
    "    move.w #$8004,(a0)\n    move.w #$8144,(a0)\n    move.w #$8F02,(a0)\n"
    "    move.b #$9F,($00C00011).l\n    move.b #$BF,($00C00011).l\n    move.b #$DF,($00C00011).l\n    move.b #$FF,($00C00011).l\n"
    "    clr.l ($00FF0100).l\n    clr.w ($00FF0010).l\n"
    "Bucle:\n    move.w (a0),d0\n    btst.l #3,d0\n    beq.s Bucle\n"
    "Espera:\n    move.w (a0),d0\n    btst.l #3,d0\n    bne.s Espera\n"
    "    addq.w #1,($00FF0010).l\n"
    "    cmpi.w #60,($00FF0010).l\n    bne.s NoPide0\n    move.b #$A1,($00FFF00B).l\n"   /* como el SEGA, por el otro hueco */
    "NoPide0:\n"
    "    cmpi.w #120,($00FF0010).l\n    bne.s NoPide1\n    move.b #$81,($00FFF00A).l\n"   /* la cancion de la portada */
    "NoPide1:\n"
    "    cmpi.w #420,($00FF0010).l\n    bne.s NoPide3\n    move.b #$82,($00FFF00A).l\n"   /* y otra */
    "NoPide3:\n"
    "    cmpi.w #600,($00FF0010).l\n    bne.s NoPide2\n    move.b #$A0,($00FFF00A).l\n"   /* un efecto */
    "NoPide2:\n"
    "    jsr (Sonido).l\n"
    "    bra.w Bucle\n"
    /* el controlador de sonido */
    "Sonido:\n"
    "    move.b ($00FFF00B).l,d0\n    beq.s SoHueco0\n"
    "    clr.b ($00FFF00B).l\n    bra.s SoPide\n"                     /* lo recoge */
    "SoHueco0:\n"
    "    move.b ($00FFF00A).l,d0\n    beq.s SoToca\n"
    "    clr.b ($00FFF00A).l\n"
    "SoPide:\n"
    "    lea (TablaSon).l,a2\n"
    "SoBusca:\n    move.b (a2)+,d1\n    beq.s SoToca\n    addq.l #1,a2\n    movea.l (a2)+,a1\n"
    "    cmp.b d1,d0\n    bne.s SoBusca\n"
    "    move.l a1,($00FF0100).l\n    move.w #1,($00FF0104).l\n"
    "SoToca:\n    tst.l ($00FF0100).l\n    beq.s SoFin\n"
    "    subq.w #1,($00FF0104).l\n    bne.s SoFin\n"
    "    movea.l ($00FF0100).l,a1\n    move.w (a1)+,d0\n"
    "    cmpi.w #$FFFF,d0\n    beq.s SoPara\n"
    "    cmpi.w #$FFFE,d0\n    bne.s SoNota\n    movea.l (a1),a1\n    move.w (a1)+,d0\n"
    "SoNota:\n    move.w (a1)+,d1\n    move.w d1,($00FF0104).l\n    move.l a1,($00FF0100).l\n"
    "    move.b d0,d2\n    andi.b #$0F,d2\n    ori.b #$80,d2\n    move.b d2,($00C00011).l\n"
    "    lsr.w #4,d0\n    andi.b #$3F,d0\n    move.b d0,($00C00011).l\n    move.b #$90,($00C00011).l\n"
    "    bra.s SoFin\n"
    "SoPara:\n    move.b #$9F,($00C00011).l\n    clr.l ($00FF0100).l\n"
    "SoFin:\n    rts\n"
    /* numero, 0, la cancion */
    "TablaSon:\n"
    "    dc.b $81,$00\n    dc.l Cancion1\n    dc.b $82,$00\n    dc.l Cancion2\n    dc.b $83,$00\n    dc.l Cancion3\n"
    "    dc.b $90,$00\n    dc.l Cancion1\n    dc.b $A0,$00\n    dc.l Efecto1\n    dc.b $A1,$00\n    dc.l Efecto2\n    dc.b $00,$00\n"
    /* (tono, cuadros); $FFFE: vuelve a la direccion que sigue; $FFFF: se acaba */
    "Cancion1:\n    dc.w $00FE,20,$00E2,20,$00C9,20,$00BE,20,$00A9,20,$0097,20,$0086,20,$007F,20\n    dc.w $FFFE\n    dc.l Cancion1\n"
    "Cancion2:\n    dc.w $01FC,30,$017D,15,$0153,15,$011C,30,$0153,30,$017D,30\n    dc.w $FFFE\n    dc.l Cancion2\n"
    "Cancion3:\n    dc.w $0140,60,$0120,60,$0100,60,$00F0,60,$00E0,60,$00D0,60,$00C0,60\n    dc.w $FFFF\n"
    "Efecto1:\n    dc.w $0040,8,$0030,8,$0020,8\n    dc.w $FFFF\n"
    "Efecto2:\n    dc.w $03F0,4,$0380,4,$0300,4,$0280,4,$0200,4,$0180,4,$0100,4,$0080,4\n    dc.w $FFFF\n";

int main(void)
{
    es_escribe(0, "prueba.asm", (const uint8_t *)FUENTE, (uint32_t)strlen(FUENTE));
    static uint8_t rom[0x20000]; static uint8_t escrito[0x20000 / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_68K; e.big = 1; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    { static const char CAB[] = "SEGA MEGA DRIVE (C)SOMA 2026.DECPRUEBA DE SONIDO       ";
      memcpy(rom + 0x100, CAB, 16); memcpy(rom + 0x110, CAB + 16, 16); memcpy(rom + 0x120, CAB + 32, 24); memcpy(rom + 0x150, CAB + 32, 24);
      memcpy(rom + 0x180, "GM 00000887-00", 14);
      rom[0x1A0] = 0; rom[0x1A1] = 0; rom[0x1A2] = 0; rom[0x1A3] = 0; rom[0x1A4] = 0; rom[0x1A5] = 0x01; rom[0x1A6] = 0xFF; rom[0x1A7] = 0xFF;
      rom[0x1A8] = 0; rom[0x1A9] = 0xFF; rom[0x1AA] = 0; rom[0x1AB] = 0; rom[0x1AC] = 0; rom[0x1AD] = 0xFF; rom[0x1AE] = 0xFF; rom[0x1AF] = 0xFF;
      rom[0x1F0] = 'J'; rom[0x1F1] = 'U'; rom[0x1F2] = 'E';
      deco_md_sumas(rom, sizeof rom); }
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_MD, rom, sizeof rom, "Prueba de sonido", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    CHECK(!x && r.identica);
    const char *ps = texto("musica/prueba_de_sonido.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n", ps, texto("juego.txt")); for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "musica/")) printf("archivo %s (%u)\n", A[i].ruta, A[i].n); }
    CHECK(strstr(ps, "buzon: RAM del 68000, $FFF00B") != 0);          /* el de la primera peticion */
    { int k = busca("musica/prueba_81.vgm"); int de82 = 0;              /* en la de $81 no se cuela $82 (que el juego pide a los 5 s) */
      if (k >= 0) for (uint32_t i = 0x100; i + 3 < A[k].n; i++) if (A[k].d[i] == 0x50 && A[k].d[i + 1] == 0x8C && A[k].d[i + 2] == 0x50 && A[k].d[i + 3] == 0x1F) de82++;
      CHECK(k >= 0 && de82 == 0); }
    /* las cinco, cada una con su VGM y su WAV; el alias no */
    static const char *const N[5] = { "81", "82", "83", "A0", "A1" };
    for (int i = 0; i < 5; i++) {
        char v[64], w[64]; snprintf(v, sizeof v, "musica/prueba_%s.vgm", N[i]); snprintf(w, sizeof w, "musica/prueba_%s.wav", N[i]);
        int kv = busca(v), kw = busca(w);
        CHECK(kv >= 0 && kw >= 0);
        if (kv < 0 || kw < 0) { printf("   falta %s\n", v); continue; }
        CHECK(A[kv].n > 0x100 && !memcmp(A[kv].d, "Vgm ", 4));
        int notas = 0; for (uint32_t k = 0x100; k + 1 < A[kv].n; k++) if (A[kv].d[k] == 0x50 && (A[kv].d[k + 1] & 0xF0) == 0x80) notas++;   /* tonos del PSG, canal 0 */
        CHECK(notas >= 2);
        int pico = 0; for (uint32_t k = 44; k + 1 < A[kw].n; k += 2) { int s = (int16_t)(A[kw].d[k] | A[kw].d[k + 1] << 8); if (s < 0) s = -s; if (s > pico) pico = s; }
        CHECK(!memcmp(A[kw].d, "RIFF", 4) && pico > 300);
    }
    CHECK(busca("musica/prueba_90.vgm") < 0);
    CHECK(strstr(ps, "3 canciones y 2 efectos") && strstr(ps, "1 numeros mas suenan igual"));
    CHECK(strstr(ps, "$83") && strstr(ps, "$A0") && strstr(texto("juego.txt"), "prueba de sonido: 3 canciones y 2 efectos"));
    /* la musica de siempre (los 30 s) sigue estando */
    CHECK(busca("musica/escena_01.vgm") >= 0);
    /* y vuelve a dar la ROM */
    struct deco_res q; char e2[256] = "";
    int y = deco_rehace(&ES, &q, e2, sizeof e2);
    if (y) printf("   rehace: %d %s\n", y, e2);
    CHECK(!y && q.identica && q.rom_hecha && !memcmp(q.rom_hecha, rom, sizeof rom));
    deco_res_libera(&q); deco_res_libera(&r);
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_887] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
