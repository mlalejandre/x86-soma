/* SOMA_776_DECO_MD_COMPLETO: el Deconstructor completo de Mega Drive en el anfitrion. Un cartucho de prueba (128 KB) con lo que
 * los 30 segundos de siempre no ven:
 *  - una rutina a la que solo se llega pulsando A, B y C a la vez (y que carga unos tiles): la encuentra la exploracion por ramas,
 *    y esos tiles salen como graficos de la ROM (se vieron);
 *  - una tabla de direcciones (lea Estados(pc),a2 ... movea.l 0(a2,d1.w),a3 / jsr (a3)) con un estado al que no se llega;
 *  - una tabla de desplazamientos (move.w Saltos(pc,d1.w),d1 / jmp Saltos(pc,d1.w)) con un caso que no pasa (arriba y abajo);
 *  - una tabla de bra.w (jmp Brazos(pc,d1.w)) con otro (izquierda y derecha);
 *  - el vector de TRAP #0, que lleva a una rutina que nadie llama.
 * Todo sale como instrucciones (las tablas como dc.l L_ y dc.w L_-L_), cobertura.txt lo cuenta, y la carpeta vuelve a dar la ROM.
 * Ademas, 16 tiles que el cartucho nunca ensena salen como tiles/parece_*.png; un texto y un mapa de tiles (numeros seguidos), no. */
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
    "    dc.l $00FFFE00, Inicio\n    ds $78, $00\n    dc.l Trampa\n    ds $7C, $00\n"
    "    ds $100, $20\n"                                                 /* la cabecera de Sega: se pone luego */
    "Inicio:\n"
    "    move.w #$2700,sr\n"
    "    lea ($00C00004).l,a0\n    lea ($00C00000).l,a1\n"
    "    move.w #$8004,(a0)\n    move.w #$8144,(a0)\n    move.w #$8230,(a0)\n    move.w #$8407,(a0)\n"
    "    move.w #$856C,(a0)\n    move.w #$8700,(a0)\n    move.w #$8C81,(a0)\n    move.w #$8F02,(a0)\n    move.w #$9001,(a0)\n"
    "    move.l #$C0000000,(a0)\n    lea (Paleta).l,a2\n    moveq #15,d0\n"
    "CopiaPal:\n    move.w (a2)+,(a1)\n    dbf d0,CopiaPal\n"
    "    move.l #$40200000,(a0)\n    lea (Tiles).l,a2\n    move.w #31,d0\n"
    "CopiaTiles:\n    move.l (a2)+,(a1)\n    dbf d0,CopiaTiles\n"
    "    move.l #$40000003,(a0)\n    moveq #0,d2\n    move.w #255,d0\n"
    "Plano:\n    move.w d2,d1\n    andi.w #3,d1\n    addq.w #1,d1\n    move.w d1,(a1)\n    addq.w #1,d2\n    dbf d0,Plano\n"
    "    move.b #$40,($00A10009).l\n"
    "    move.w #$0000,($00FF0000).l\n"
    "Bucle:\n    move.w (a0),d0\n    btst.l #3,d0\n    beq.s Bucle\n"
    "Espera:\n    move.w (a0),d0\n    btst.l #3,d0\n    bne.s Espera\n"
    "    bsr.w LeePad\n"
    "    move.w d0,($00FF0002).l\n"
    "    andi.w #$0070,d0\n    cmpi.w #$0070,d0\n    bne.s NoSecreto\n"
    "    jsr (Secreto).l\n"
    "NoSecreto:\n"
    "    lea Estados(pc),a2\n"
    "    move.w ($00FF0000).l,d1\n    andi.w #1,d1\n    add.w d1,d1\n    add.w d1,d1\n"
    "    movea.l $00(a2,d1.w),a3\n    jsr (a3)\n"
    "    move.w ($00FF0002).l,d1\n    andi.w #3,d1\n    cmpi.w #3,d1\n    bhi.s Sigue\n    add.w d1,d1\n"
    "    move.w Saltos(pc,d1.w),d1\n    jmp Saltos(pc,d1.w)\n"
    "Saltos:\n    dc.w Caso0-Saltos, Caso1-Saltos, Caso2-Saltos, Caso3-Saltos\n"
    "Caso0:\n    addq.w #1,($00FF0004).l\n    bra.s Sigue\n"
    "Caso1:\n    addq.w #2,($00FF0004).l\n    bra.s Sigue\n"
    "Caso2:\n    addq.w #3,($00FF0004).l\n    bra.s Sigue\n"
    "Caso3:\n    move.w #$3333,($00FF0006).l\n"
    "Sigue:\n    move.w ($00FF0002).l,d1\n    andi.w #$000C,d1\n    jmp Brazos(pc,d1.w)\n"
    "Brazos:\n    bra.w Fin\n    bra.w Izq\n    bra.w Dcha\n    bra.w Ambas\n"
    "Izq:\n    subq.w #1,($00FF0008).l\n    bra.w Fin\n"
    "Dcha:\n    addq.w #1,($00FF0008).l\n    bra.w Fin\n"
    "Ambas:\n    move.w #$4444,($00FF0006).l\n"
    "Fin:\n    addq.l #1,($00FF0010).l\n    bra.w Bucle\n"
    /* el mando: SACBRLDU, 1 pulsado */
    "LeePad:\n    move.b #$40,($00A10003).l\n    nop\n    nop\n    move.b ($00A10003).l,d0\n"
    "    move.b #$00,($00A10003).l\n    nop\n    nop\n    move.b ($00A10003).l,d1\n"
    "    andi.w #$003F,d0\n    andi.w #$0030,d1\n    lsl.w #2,d1\n    or.w d1,d0\n    not.w d0\n    andi.w #$00FF,d0\n    rts\n"
    "Estado0:\n    move.w ($00FF0002).l,d0\n    btst.l #7,d0\n    beq.s E0Fin\n    move.w #$0001,($00FF0000).l\n"
    "E0Fin:\n    rts\n"
    "Estado1:\n    addq.w #1,($00FF000A).l\n    rts\n"
    "Nunca:\n    move.w #$5555,($00FF0006).l\n    rts\n"
    "Trampa:\n    move.w #$6666,($00FF0006).l\n    rte\n"
    "Secreto:\n    move.l #$44000000,($00C00004).l\n    lea (Vistos).l,a2\n    move.w #63,d0\n"
    "CopiaVistos:\n    move.l (a2)+,($00C00000).l\n    dbf d0,CopiaVistos\n    rts\n"
    "Estados:\n    dc.l Estado0, Estado1, Nunca\n";
static const char *const FUENTE2 =
    "Paleta:\n"
    "    dc.w $0000,$0EEE,$000E,$00E0,$0E00,$0EE0,$00EE,$0E0E,$0888,$0444,$0008,$0080,$0800,$0880,$0088,$0808\n"
    "Tiles:\n"
    "    dc.l $00111100,$01222210,$12233221,$12344321,$12344321,$12233221,$01222210,$00111100\n"
    "    dc.l $55555555,$56666665,$56777765,$56788765,$56788765,$56777765,$56666665,$55555555\n"
    "    dc.l $9ABCDEF1,$A9BCDEF1,$AB9CDEF1,$ABC9DEF1,$ABCD9EF1,$ABCDE9F1,$ABCDEF91,$ABCDEF19\n"
    "    dc.l $00000001,$00000012,$00000123,$00001234,$00012345,$00123456,$01234567,$12345678\n";

/* 16 tiles de dibujos (dos bolas de 16x16, ladrillos y suelo) */
static int pixel(int t, int x, int y)
{
    if (t < 8) {                                                       /* bolas: 2x2 tiles cada una */
        int b = t / 4, q = t % 4, X = x + (q & 1) * 8, Y = y + (q >> 1) * 8, r2 = b ? 36 : 49;
        int dx = 2 * X - 15, dy = 2 * Y - 15, d = (dx * dx + dy * dy) / 4;
        if (d > r2) return 0;
        if (d > r2 - 12) return b ? 4 : 2;
        if (dx < -2 && dy < -2 && d < 12) return 1;
        return b ? 12 : 3;
    }
    if (t < 12) {                                                      /* ladrillos */
        if (y == 0 || y == 4) return 9;
        if ((y < 4 && x == (t & 1) * 3) || (y > 4 && x == 4 + (t & 1) * 2)) return 9;
        return (x + y + t) % 5 ? 13 : 5;
    }
    int alto = 2 + ((x + t) % 4 == 0);                                 /* suelo: hierba arriba, tierra abajo */
    if (y < alto) return 11;
    if (y == alto) return 3;
    return ((x * 3 + y + t) % 7) ? 14 : 8;
}
static void texto_asm(char *o, size_t cap, const char *et, const char *t)
{
    size_t n = strlen(o); n += (size_t)snprintf(o + n, cap - n, "%s:\n", et);
    size_t l = strlen(t);
    for (size_t i = 0; i < l; i += 16) {
        n += (size_t)snprintf(o + n, cap - n, "    dc.b ");
        for (size_t k = i; k < i + 16 && k < l; k++) n += (size_t)snprintf(o + n, cap - n, "$%02X%s", (unsigned char)t[k], (k + 1 < i + 16 && k + 1 < l) ? "," : "\n");
    }
    if (l & 1) snprintf(o + n, cap - n, "    dc.b $00\n");                /* lo de detras, en direccion par */
}
static void tiles_asm(char *o, size_t cap, const char *et, int base)
{
    size_t n = strlen(o); n += (size_t)snprintf(o + n, cap - n, "%s:\n", et);
    for (int t = 0; t < 16; t++) {
        n += (size_t)snprintf(o + n, cap - n, "    dc.b ");
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x += 2) {
            int a = pixel((t + base) % 16, x, y), b = pixel((t + base) % 16, x + 1, y);
            if (!base) { a = a ? (a * 7) % 15 + 1 : 0; b = b ? (b * 7) % 15 + 1 : 0; }   /* otros colores: no son los mismos bytes */
            int v = a << 4 | b;
            n += (size_t)snprintf(o + n, cap - n, "$%02X%s", v, (y == 7 && x == 6) ? "\n" : ",");
        }
    }
}

int main(void)
{
    static char fuente[65536];
    snprintf(fuente, sizeof fuente, "%s", FUENTE);
    texto_asm(fuente, sizeof fuente, "Textos", "PRUEBA DEL DECONSTRUCTOR DE SOMA: ESTO ES UN TEXTO, NO UN DIBUJO.  ");
    { size_t n = strlen(fuente); snprintf(fuente + n, sizeof fuente - n, "%s", FUENTE2); }
    tiles_asm(fuente, sizeof fuente, "Vistos", 3);                     /* los que carga Secreto (64 dc.l: 8 tiles, y 8 mas que no) */
    { size_t n = strlen(fuente); n += (size_t)snprintf(fuente + n, sizeof fuente - n, "Mapa:\n");     /* un mapa de tiles: numeros seguidos */
      for (int i = 0; i < 128; i += 8) { n += (size_t)snprintf(fuente + n, sizeof fuente - n, "    dc.w ");
          for (int k = 0; k < 8; k++) n += (size_t)snprintf(fuente + n, sizeof fuente - n, "$%04X%s", 0x2001 + i + k, k == 7 ? "\n" : ","); } }
    { size_t n = strlen(fuente); snprintf(fuente + n, sizeof fuente - n, "    rom $002000\n    org $002000\n"); }   /* lo de en medio queda en $FF */
    tiles_asm(fuente, sizeof fuente, "Escondidos", 0);                 /* los que nadie carga */
    texto_asm(fuente, sizeof fuente, "Textos2", "OTRO TEXTO QUE NO ES UN DIBUJO: 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ.");
    es_escribe(0, "prueba.asm", (const uint8_t *)fuente, (uint32_t)strlen(fuente));
    static uint8_t rom[0x20000]; static uint8_t escrito[0x20000 / 8 + 1];
    { struct ens e; memset(&e, 0, sizeof e); e.es = &ES; e.cpu = ENS_68K; e.big = 1; e.rom = rom; e.escrito = escrito; e.rom_tam = sizeof rom;
      memset(rom, 0xFF, sizeof rom);
      const char *ar[1] = { "prueba.asm" };
      int r = ens_monta(&e, ar, 1); if (r) printf("   ensamblar: %s\n", e.err);
      CHECK(!r); e.escrito = 0; ens_libera(&e); }
    { static const char CAB[] = "SEGA MEGA DRIVE (C)SOMA 2026.DECDECONSTRUCTOR COMPLETO  ";
      memcpy(rom + 0x100, CAB, 16); memcpy(rom + 0x110, CAB + 16, 16); memcpy(rom + 0x120, CAB + 32, 24); memcpy(rom + 0x150, CAB + 32, 24);
      memcpy(rom + 0x180, "GM 00000776-00", 14);
      rom[0x1A0] = 0; rom[0x1A1] = 0; rom[0x1A2] = 0; rom[0x1A3] = 0; rom[0x1A4] = 0; rom[0x1A5] = 0x01; rom[0x1A6] = 0xFF; rom[0x1A7] = 0xFF;
      rom[0x1A8] = 0; rom[0x1A9] = 0xFF; rom[0x1AA] = 0; rom[0x1AB] = 0; rom[0x1AC] = 0; rom[0x1AD] = 0xFF; rom[0x1AE] = 0xFF; rom[0x1AF] = 0xFF;
      rom[0x1F0] = 'J'; rom[0x1F1] = 'U'; rom[0x1F2] = 'E';
      deco_md_sumas(rom, sizeof rom); }
    if (getenv("DECO_ROM")) { FILE *f = fopen(getenv("DECO_ROM"), "wb"); if (f) { fwrite(rom, 1, sizeof rom, f); fclose(f); } }
    for (int i = 0; i < nA; i++) free(A[i].d);
    nA = 0;
    struct deco_res r; char err[256] = "";
    int x = deco_deshace(DECO_MD, rom, sizeof rom, "Deconstructor completo", 0, &ES, &r, err, sizeof err);
    if (x) printf("   deshace: %d %s\n", x, err);
    CHECK(!x && r.identica && r.codigo_archivos == 2);
    const char *c0 = texto("codigo/rom_00.asm"), *cob = texto("cobertura.txt");
    if (getenv("DECO_VER")) { printf("%s\n----\n%s\n", c0, cob); for (int i = 0; i < nA; i++) printf("archivo %s\n", A[i].ruta); printf("%s\n", texto("mapa.txt")); }
    /* lo que solo se ve explorando: A, B y C a la vez llevan a Secreto, que carga 8 tiles */
    CHECK(strstr(cob, "explorando por ramas") && !strstr(cob, " 0 dieron c\303\263digo nuevo"));
    CHECK(strstr(c0, "incpng \"tiles/rom_") != 0);
    /* las tablas: de direcciones, de desplazamientos y de bra.w; cada una con lo que no se ejecuto */
    CHECK(strstr(c0, "    dc.l L_") && strstr(c0, "; tabla de saltos (3 direcciones)"));
    CHECK(strstr(c0, "; tabla de saltos (4 desplazamientos)") && strstr(c0, "-L_"));
    CHECK(strstr(c0, "move.w #$5555,($00FF0006).l") != 0);            /* Nunca */
    CHECK(strstr(c0, "move.w #$3333,($00FF0006).l") != 0);            /* Caso3 */
    CHECK(strstr(c0, "move.w #$4444,($00FF0006).l") != 0);            /* Ambas */
    CHECK(strstr(c0, "move.w #$6666,($00FF0006).l") && strstr(c0, "rte"));   /* Trampa, por su vector */
    CHECK(strstr(c0, "jmp L_") && strstr(c0, "(pc,d1.w)"));
    CHECK(strstr(cob, "tablas de saltos (jmp/jsr con una tabla de direcciones, de desplazamientos o de bra): 3")
          && strstr(cob, "vectores del 68000 que llevan a c\303\263digo no ejecutado: 1") && strstr(cob, "rom_01.asm:"));
    CHECK(strstr(texto("juego.txt"), "explorando por ramas") != 0);
    /* los graficos que no se vieron: los 16 de Escondidos; el texto y el mapa, no */
    CHECK(busca("tiles/parece_002000.png") >= 0 && strstr(c0, "incpng \"tiles/parece_002000.png\", 4bpp, 16"));
    CHECK(strstr(cob, "tiles en") && strstr(cob, "no se vieron al jugar pero lo parecen"));
    { int n = 0; for (int i = 0; i < nA; i++) if (strstr(A[i].ruta, "tiles/parece_")) n++; CHECK(n == 2); }   /* y los 8 de Vistos que no se cargan */
    CHECK(strstr(cob, "24 tiles en 2 zonas no se vieron") != 0);
    /* y vuelve a dar la ROM */
    struct deco_res q; char e2[256] = "";
    int y = deco_rehace(&ES, &q, e2, sizeof e2);
    if (y) printf("   rehace: %d %s\n", y, e2);
    CHECK(!y && q.identica && q.rom_hecha && !memcmp(q.rom_hecha, rom, sizeof rom));
    deco_res_libera(&q); deco_res_libera(&r);
    for (int i = 0; i < nA; i++) free(A[i].d);
    printf("[deco_776] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
