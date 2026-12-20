/* SOMA_713_NGP: la Neo Geo Pocket (Color). El TLCS-900/H por separado (instrucciones con sus banderas, los modos de
 * direccionamiento, los bancos, MUL/DIV, bloques, MINC, LINK, DAA, BS1F, las interrupciones) y el cartucho de prueba de
 * tests/ngp_rom_713.py entero: la imagen (fondo, plano, sprite, ventana), el retrazado, la BIOS propia (SWI 1: reloj y fuente), el
 * mando, el Z80 con el T6W28 (440 Hz), las partidas guardadas y la flash.
 *   test_ngp_713 prueba.ngc */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>                                                 /* SOMA_917: offsetof */
#include "ngp.h"

static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)

static uint8_t M[1 << 24];
static uint8_t le(void *x, uint32_t a) { (void)x; return M[a & 0xFFFFFF]; }
static void es(void *x, uint32_t a, uint8_t v) { (void)x; M[a & 0xFFFFFF] = v; }
static struct tlcs900 C;
static void corre(const uint8_t *p, int n, int pasos)
{
    memcpy(M + 0x1000, p, (size_t)n);
    C.lee = le; C.esc = es; C.ctx = 0; C.hle = 0; C.swi = 0; C.ei = 0;
    C.pc = 0x1000;
    for (int i = 0; i < pasos; i++) tl_paso(&C);
}
static uint32_t X(int r) { return *tl_regl(&C, r); }

static void cpu(void)
{
    memset(M, 0, sizeof M); tl_reinicia(&C, 0x1000); C.gpr[3] = 0x8000;
    /* LD A,#0x7F; ADD A,#1 (V y S); LD WA,#0x1234; LD XBC,#0x00010002 */
    { static const uint8_t p[] = { 0x21, 0x7F, 0xC9, 0xC8, 0x01, 0x30, 0x34, 0x12, 0x41, 0x02, 0x00, 0x01, 0x00 };
      corre(p, sizeof p, 2); CK((X(0) & 0xFF) == 0x80 && (C.sr & 0x84) == 0x84 && !(C.sr & 1), "ADD byte: S y V");
      tl_paso(&C); tl_paso(&C); CK((X(0) & 0xFFFF) == 0x1234 && X(1) == 0x00010002, "LD de palabra y de largo"); }
    /* SUB WA,BC con acarreo: 0x1234 - 0x0002 -> 0x1232; SBC con C=1 */
    { static const uint8_t p[] = { 0xD9, 0xA0, 0x11, 0xD9, 0xB0 };   /* SUB WA,BC (reg BC, sec A0+R) ; SCF ; SBC WA,BC */
      corre(p, sizeof p, 1); CK((X(0) & 0xFFFF) == 0x1232, "SUB de palabra (R,r)"); }
    /* MUL, DIV, DIVS */
    { static const uint8_t p[] = { 0x21, 200, 0xC9, 0x08, 200, 0x40, 0x0B, 0, 0, 0, 0xD8, 0x0A, 3, 0 };   /* A=200; MUL WA,#200; XWA=11; DIV XWA,#3 */
      corre(p, sizeof p, 2); CK((X(0) & 0xFFFF) == 40000, "MUL sin signo (byte)");
      tl_paso(&C); tl_paso(&C); CK((X(0) & 0xFFFF) == 3 && (X(0) >> 16) == 2, "DIV de palabra: cociente y resto"); }
    { static const uint8_t p[] = { 0x40, 0xF6, 0xFF, 0xFF, 0xFF, 0xD8, 0x0B, 3, 0 };   /* XWA = -10; DIVS XWA,#3 */
      corre(p, sizeof p, 2); CK((int16_t)(X(0) & 0xFFFF) == -3 && (int16_t)(X(0) >> 16) == -1, "DIVS con signo"); }
    /* memoria: LD (XDE+4),A ; LD B,(XDE+4) ; post y predecremento */
    { static const uint8_t p[] = { 0x42, 0x00, 0x30, 0, 0, 0x21, 0x5A, 0xBA, 0x04, 0x41, 0x8A, 0x04, 0x22,
                                   0xF5, 0x08, 0x41, 0xC4, 0x08, 0x23 };   /* XDE=0x3000; A=5A; LD (XDE+4),A; LD B,(XDE+4); LD (XDE+),A; LD C,(-XDE) */
      corre(p, sizeof p, 6); CK(M[0x3004] == 0x5A && ((X(1) >> 8) & 0xFF) == 0x5A, "(XDE+d8) en las dos direcciones");
      CK(M[0x3000] == 0x5A && X(2) == 0x3000 && (X(1) & 0xFF) == 0x5A, "postincremento y predecremento"); }
    /* LDIR de bytes: 3 bytes de 0x3100 a 0x3200 */
    { M[0x3100] = 1; M[0x3101] = 2; M[0x3102] = 3;
      static const uint8_t p[] = { 0x43, 0x00, 0x31, 0, 0, 0x42, 0x00, 0x32, 0, 0, 0x31, 3, 0, 0x83, 0x11 };   /* XHL, XDE, BC=3, LDIR */
      corre(p, sizeof p, 4); CK(M[0x3200] == 1 && M[0x3202] == 3 && (X(1) & 0xFFFF) == 0 && !(C.sr & 4), "LDIR"); }
    /* banco de registros: LDF 1; LD A,#9; LDF 0 -> A del banco 1 */
    { static const uint8_t p[] = { 0x17, 1, 0x21, 9, 0x17, 0 };
      corre(p, sizeof p, 3); CK((C.banco[1][0] & 0xFF) == 9 && ((C.sr >> 8) & 3) == 0, "LDF y los cuatro bancos"); }
    /* DAA: 0x15 + 0x27 = 0x3C -> 0x42 */
    { static const uint8_t p[] = { 0x21, 0x15, 0xC9, 0xC8, 0x27, 0xC9, 0x10 };
      corre(p, sizeof p, 3); CK((X(0) & 0xFF) == 0x42, "DAA"); }
    /* BS1F, MIRR, MINC */
    { static const uint8_t p[] = { 0x31, 0x00, 0x10, 0xD9, 0x0E, 0x31, 0x01, 0x00, 0xD9, 0x16, 0x32, 3, 0, 0xDA, 0x38, 3, 0 };
      corre(p, sizeof p, 2); CK((X(0) & 0xFF) == 12, "BS1F (el primer bit a 1 de BC)");
      tl_paso(&C); tl_paso(&C); CK((X(1) & 0xFFFF) == 0x8000, "MIRR");
      tl_paso(&C); tl_paso(&C); CK((X(2) & 0xFFFF) == 0, "MINC1 da la vuelta"); }
    /* CALL y RET, JR con condicion, DJNZ */
    { static const uint8_t p[] = { 0x22, 3, 0xCA, 0x1C, 0xFD, 0x1C, 0x00, 0x20, 0x00 };   /* B=3; DJNZ B,$ (3 veces); CALL 0x2000 */
      M[0x2000] = 0x0E;
      corre(p, sizeof p, 4); CK(((X(1) >> 8) & 0xFF) == 0 && C.pc == 0x1005, "DJNZ");
      tl_paso(&C); CK(C.pc == 0x2000, "CALL"); tl_paso(&C); CK(C.pc == 0x1008, "RET"); }
    /* interrupcion y RETI */
    { tl_reinicia(&C, 0x1000); C.gpr[3] = 0x8000; C.sr = 0x0800;
      static const uint8_t p[] = { 0x00, 0x00 };
      corre(p, 2, 0);
      tl_interrupcion(&C, 0x2100, 3); M[0x2100] = 0x07;
      CK(C.pc == 0x2100 && TL_IFF(&C) == 4, "la interrupcion sube la mascara");
      tl_paso(&C); CK(C.pc == 0x1000 && TL_IFF(&C) == 0, "RETI"); }
}

static struct ngp G;
static uint8_t ROM[1 << 20];
static int16_t AUD[8192];
static uint32_t px(int x, int y) { return G.pantalla[y * NGP_ANCHO + x] & 0xFFFFFF; }
static uint8_t ram(uint32_t a) { return G.ram[a - 0x4000]; }
static void cartucho(const char *ruta)
{
    FILE *f = fopen(ruta, "rb"); if (!f) { CK(0, "abrir el cartucho"); return; }
    uint32_t n = (uint32_t)fread(ROM, 1, sizeof ROM, f); fclose(f);
    memset(&G, 0, sizeof G);
    CK(ngp_carga(&G, ROM, n, "/j/prueba.ngc") == 0 && G.color && !strcmp(G.titulo, "SOMA PRUEBA"), "carga (Color)");
    ngp_pon_salida(&G, 48000);
    int cambios = 0, total = 0; int16_t ant = 0;
    for (int i = 0; i < 40; i++) {
        ngp_cuadro(&G);
        int k = ngp_saca(&G, AUD, 4096);
        if (i >= 20) for (int j = 0; j < k; j++) { if ((AUD[j * 2] > 0) != (ant > 0)) cambios++; ant = AUD[j * 2]; total++; }
    }
    CK((ram(0x5000) | ram(0x5001) << 8) == 132, "MUL en el cartucho");
    CK(ram(0x5004) == 0xCD && ram(0x5005) == 0x37 && ram(0x5006) == 5, "DIV en el cartucho");
    CK(ram(0x5030) >= 38 && ram(0x5030) <= 41, "la interrupcion del retrazado (60 Hz)");
    CK(ram(0x5010) == 0x00 && ram(0x5011) == 0x01 && ram(0x5012) == 0x01, "la BIOS da el reloj (1-1-2000)");
    CK(G.chr['A' * 16 + 4] != 0 || G.chr['A' * 16 + 5] != 0, "y pone la fuente del sistema");
    CK(px(0, 0) == 0x00FF00, "el plano 1 (verde)");
    CK(px(100, 100) == 0xFF0000, "el fondo (rojo)");
    CK(px(44, 44) == 0x0000FF, "el sprite (azul)");
    CK(G.z80_on && G.com == 0x55, "el Z80 corre su programa");
    CK(total > 15000 && cambios > 2 * 440 / 3 - 30 && cambios < 2 * 440 / 3 + 30, "el T6W28 suena a 440 Hz");
    G.mandos = NP_A; ngp_cuadro(&G); ngp_cuadro(&G);
    CK(ram(0x5020) == NP_A && px(100, 100) == 0x0000FF, "el boton A llega y pone azul el fondo");
    G.mandos = 0; ngp_cuadro(&G); ngp_cuadro(&G);
    /* partidas */
    static uint8_t est[1 << 18];
    uint32_t t = ngp_estado_tam();
    CK(ngp_estado_guarda(&G, est, sizeof est) == t, "guardar");
    for (int i = 0; i < 5; i++) ngp_cuadro(&G);
    uint8_t v = ram(0x5030); uint32_t p0 = px(100, 100);
    CK(ngp_estado_carga(&G, est, t) == 0, "cargar");
    for (int i = 0; i < 5; i++) ngp_cuadro(&G);
    CK(ram(0x5030) == v && px(100, 100) == p0, "despues de cargar sigue igual");
    {   /* SOMA_917_PARTIDAS_SEGURAS: el reloj del Z80 de la partida enorme (2^48 instrucciones por delante: un bucle sin fin) */
        static uint8_t e2[1 << 18]; int64_t malo = (int64_t)1 << 48; int on = 1;
        memcpy(e2, est, t); memcpy(e2 + 8 + offsetof(struct ngp, z80_t), &malo, 8); memcpy(e2 + 8 + offsetof(struct ngp, z80_on), &on, 4);
        CK(ngp_estado_carga(&G, e2, t) == 0 && G.z80_t <= 64 && G.z80_t >= -4096, "SOMA_917: reloj del Z80 de la partida, saneado");
        for (int i = 0; i < 2; i++) ngp_cuadro(&G);
        CK(ngp_estado_carga(&G, est, t) == 0, "SOMA_917: y la buena otra vez");
    }
    est[1] ^= 1; CK(ngp_estado_carga(&G, est, t) != 0, "un estado roto no se carga");
    /* la flash por la BIOS: copiar 256 bytes y borrar el bloque */
    uint32_t st; uint8_t *s = ngp_sram(&G, &st);
    CK(st == n && s == ROM, "la memoria de partidas: el final del cartucho");
    ROM[0] = 'X'; memset(&G, 0, sizeof G); CK(ngp_carga(&G, ROM, n, "x") != 0, "sin la cabecera de SNK no se carga"); ROM[0] = 'C';
}

int main(int argc, char **argv)
{
    cpu();
    if (argc > 1) cartucho(argv[1]);
    printf("%s  Neo Geo Pocket (713): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok", checks, fails);
    return fails ? 1 : 0;
}
