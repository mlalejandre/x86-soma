/* SOMA_709_WONDERSWAN: el V30MZ (con el programa de tests/asm/ws_cpu_709.asm: banderas, MUL, DIV, IMUL, AAM, DAA, cadenas, PUSHA,
 * ENTER, desplazamientos, INT, XLAT, LOOP), la memoria y sus bancos, la imagen (planos, ventana, sprites, grises, la Color con
 * 4 bits), las interrupciones y los temporizadores, el sonido, el mando, la EEPROM, el giro de los juegos verticales y el cartucho
 * de prueba de tests/ws_rom_709.py en los dos modos.
 *   test_ws_709 ROM.ws */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ws.h"
#include "emu_sis.h"
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)

static const char CPU_HEX[] =
    "b8341205cced9c5b891e2404b9ff7f419c5a89162604b82c01bec800f7e6a3000489160204b8e80399be0700f7f6a3040489160604befbff69fe2c01"
    "893e0804b039d40aa30a04b019042827a20c0431c08ec08ed8be0002c60453c644014fc644024dc6440341bf0003b90400fcf3a4bf0003b04db90400"
    "f2ae893e0e04890e1004bc0010bd34126089e0a3120461c808000089261404c989261604b80180c1e004a31804b80080c1f803a31a04f9b080d0d0a2"
    "1c04c7060001e1008c0e0201c6061e0400cd40e81d00bb0002b002d7a22004b9050031d201cae2fc89162204f4c6061e0477cffe061e04c3";
static struct ws W;
static uint8_t R[0x40000];
/* una ROM de 'tam' con el programa en F000:0000 (el ultimo banco) y la cabecera */
static uint32_t hace_rom(uint32_t tam, const uint8_t *prog, int n, uint8_t color, uint8_t guardar, uint8_t banderas)
{
    memset(R, 0xFF, tam);
    for (uint32_t b = 0; b < tam / 0x10000; b++) R[b * 0x10000 + 0x8000] = (uint8_t)b;   /* el numero de cada banco */
    if (prog) memcpy(R + tam - 0x10000, prog, (size_t)n);
    uint8_t *h = R + tam - 16;
    h[0] = 0xEA; h[1] = 0; h[2] = 0; h[3] = 0x00; h[4] = 0xF0; h[7] = color; h[11] = guardar; h[12] = banderas;
    return tam;
}
static void carga(uint32_t tam, int modo) { memset(&W, 0, sizeof W); CK(ws_carga(&W, R, tam, modo, "/x/Prueba.ws") == 0, "carga"); }
static uint16_t w16(uint32_t a) { return (uint16_t)(W.ram[a] | W.ram[a + 1] << 8); }

static void prueba_cpu(void)
{
    static uint8_t p[512]; int n = 0;
    for (const char *s = CPU_HEX; s[0] && s[1]; s += 2) { unsigned v; sscanf(s, "%2x", &v); p[n++] = (uint8_t)v; }
    carga(hace_rom(0x10000, p, n, 0, 0, 0), 0);
    for (int i = 0; i < 400 && !W.cpu.parado; i++) v30_paso(&W.cpu);
    CK(W.cpu.parado, "el programa llega al HLT");
    CK(w16(0x424) == 0xF057, "ADD: ZF, CF, PF y AF");
    CK(w16(0x426) == 0xF897, "INC 7FFF: OF y SF, CF se queda");
    CK(w16(0x400) == 60000 && w16(0x402) == 0, "MUL");
    CK(w16(0x404) == 142 && w16(0x406) == 6, "DIV");
    CK(w16(0x408) == 0xFA24, "IMUL de tres operandos");
    CK(w16(0x40A) == 0x0507, "AAM");
    CK(W.ram[0x40C] == 0x47, "DAA");
    CK(!memcmp(W.ram + 0x300, "SOMA", 4), "REP MOVSB");
    CK(w16(0x40E) == 0x303 && w16(0x410) == 1, "REPNE SCASB");
    CK(w16(0x412) == 0x0FF0, "PUSHA");
    CK(w16(0x414) == 0x0FF6 && w16(0x416) == 0x1000, "ENTER y LEAVE");
    CK(w16(0x418) == 0x0010 && w16(0x41A) == 0xF000 && W.ram[0x41C] == 0x01, "SHL, SAR y RCL");
    CK(W.ram[0x41E] == 0x78, "INT y CALL");
    CK(W.ram[0x420] == 'M' && w16(0x422) == 15, "XLAT y LOOP");
    /* la division por cero va al vector 0 */
    static const uint8_t dz[] = { 0x31, 0xC0, 0x8E, 0xD8, 0xC7, 0x06, 0x00, 0x00, 0x20, 0x00, 0x8C, 0x0E, 0x02, 0x00, 0x31, 0xC9, 0xF7, 0xF1, 0xF4, 0xFF,
                                  0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xC6, 0x06, 0x50, 0x00, 0x99, 0xF4 };
    carga(hace_rom(0x10000, dz, sizeof dz, 0, 0, 0), 0);
    for (int i = 0; i < 50 && !W.cpu.parado; i++) v30_paso(&W.cpu);
    CK(W.ram[0x50] == 0x99, "DIV por cero: el vector 0");
}

static void prueba_memoria(void)
{
    carga(hace_rom(0x40000, 0, 0, 0, 0x02, 0), 0);
    CK(W.bancos == 4 && W.sram_tam == 32768, "4 bancos y 32 KB de SRAM");
    CK(ws_lee(&W, 0xF8000) == 3 && ws_lee(&W, 0x48000) == 0, "el banco lineal (C0 = FF): el ultimo arriba");
    ws_sal(&W, 0xC2, 1); ws_sal(&W, 0xC3, 2); CK(ws_lee(&W, 0x28000) == 1 && ws_lee(&W, 0x38000) == 2, "los bancos 0 y 1");
    ws_sal(&W, 0xC0, 0x00); CK(ws_lee(&W, 0x48000) == 0 && ws_lee(&W, 0x58000) == 1, "C0 = 0");
    ws_esc(&W, 0x10010, 0x5A); CK(W.sram[0x10] == 0x5A && W.sram_sucia, "la SRAM en 10000");
    ws_esc(&W, 0x5000, 0x11); CK(ws_lee(&W, 0x5000) == 0x90, "la WonderSwan solo tiene 16 KB de RAM");
    carga(hace_rom(0x40000, 0, 0, 1, 0x10, 1), -1);
    CK(W.color && W.vertical && W.eeprom_palabras == 64, "la Color, vertical y con EEPROM de 1 Kbit, por la cabecera");
    ws_esc(&W, 0x5000, 0x11); CK(ws_lee(&W, 0x5000) == 0x11, "la Color tiene 64 KB");
    /* la EEPROM del cartucho */
    ws_sal(&W, 0xC4, 0x34); ws_sal(&W, 0xC5, 0x12); ws_sal(&W, 0xC6, 0x45); ws_sal(&W, 0xC7, 0x01); ws_sal(&W, 0xC8, 0x20);
    CK(W.eeprom[5] == 0x1234 && W.sram_sucia, "escribir en la EEPROM (la palabra 5)");
    ws_sal(&W, 0xC4, 0); ws_sal(&W, 0xC5, 0); ws_sal(&W, 0xC8, 0x10);
    CK(ws_ent(&W, 0xC4) == 0x34 && ws_ent(&W, 0xC5) == 0x12 && (ws_ent(&W, 0xC8) & 3) == 3, "y leerla");
    /* el mando */
    W.botones = WS_X1 | WS_Y4 | WS_A;
    ws_sal(&W, 0xB5, 0x20); CK((ws_ent(&W, 0xB5) & 15) == 1, "la cruz X");
    ws_sal(&W, 0xB5, 0x10); CK((ws_ent(&W, 0xB5) & 15) == 8, "la cruz Y");
    ws_sal(&W, 0xB5, 0x40); CK((ws_ent(&W, 0xB5) & 15) == 4, "A");
}

static uint32_t L[WS_ANCHO];
static void prueba_imagen(void)
{
    carga(hace_rom(0x10000, 0, 0, 0, 0, 0), 0);
    ws_sal(&W, 0x1C, 0xF0); ws_sal(&W, 0x1D, 0x48); ws_sal(&W, 0x20, 0x10); ws_sal(&W, 0x21, 0x32); ws_sal(&W, 0x28, 0x10); ws_sal(&W, 0x29, 0x32); ws_sal(&W, 0x30, 0x10); ws_sal(&W, 0x31, 0x32);
    for (int r = 0; r < 8; r++) { W.ram[0x2010 + r * 2] = 0x80; W.ram[0x2011 + r * 2] = 0x80; }   /* la casilla 1: la columna 0 del color 3 */
    for (int i = 0; i < 1024; i++) { W.ram[0x1000 + i * 2] = 1; W.ram[0x1001 + i * 2] = 0; }
    ws_sal(&W, 0x07, 0x02); ws_sal(&W, 0x00, 0x01); ws_sal(&W, 0x01, 0x00);
    ws_linea(&W, 0, L);
    CK(L[0] == 0xBBBBBB && L[1] == 0xFFFFFF && L[8] == 0xBBBBBB, "el plano 1 en grises (el color 3 es el tono 4)");
    ws_sal(&W, 0x10, 1); ws_linea(&W, 0, L); CK(L[7] == 0xBBBBBB && L[0] == 0xFFFFFF, "SCR1_X");
    ws_sal(&W, 0x10, 0);
    /* la paleta 4: el 0 es transparente y deja ver el fondo (el tono 1: negro) */
    W.ram[0x1001] = 4 << 1; ws_sal(&W, 0x01, 0x01); ws_linea(&W, 0, L);
    CK(L[1] == 0x000000 && L[0] == 0xBBBBBB, "paleta 4: el 0 transparente");
    W.ram[0x1001] = 0; ws_sal(&W, 0x01, 0x00);
    /* el plano 2 con su ventana (dentro, de x 10 a 20) sobre el 1 */
    for (int r = 0; r < 8; r++) { W.ram[0x2020 + r * 2] = 0xFF; W.ram[0x2021 + r * 2] = 0x00; }   /* la casilla 2: el color 1 */
    for (int i = 0; i < 1024; i++) { W.ram[0x1800 + i * 2] = 2; W.ram[0x1801 + i * 2] = 0; }
    ws_sal(&W, 0x07, 0x32); ws_sal(&W, 0x08, 10); ws_sal(&W, 0x09, 0); ws_sal(&W, 0x0A, 20); ws_sal(&W, 0x0B, 143); ws_sal(&W, 0x00, 0x23);
    ws_linea(&W, 0, L); CK(L[10] == 0x000000 && L[20] == 0x000000 && L[21] == 0xFFFFFF && L[9] == 0xFFFFFF, "la ventana del plano 2");
    ws_sal(&W, 0x00, 0x33); ws_linea(&W, 0, L); CK(L[10] != 0x000000 && L[21] == 0x000000, "la ventana por fuera");
    ws_sal(&W, 0x00, 0x01);
    /* sprites: el de prioridad baja queda debajo del plano 2 */
    memset(W.ram + 0x1C00, 0, 512);
    W.ram[0x1C00] = 2; W.ram[0x1C01] = 0x00; W.ram[0x1C02] = 30; W.ram[0x1C03] = 50;
    ws_sal(&W, 0x04, 0x0E); ws_sal(&W, 0x05, 0); ws_sal(&W, 0x06, 1); ws_sal(&W, 0x00, 0x05);
    ws_linea(&W, 30, L); CK(L[50] == 0x000000 && L[57] == 0x000000 && L[58] != 0x000000, "un sprite de 8");
    ws_linea(&W, 38, L); CK(L[50] != 0x000000, "y de 8 de alto");
    /* la Color: 4 bits planos, la paleta de 12 bits */
    carga(hace_rom(0x10000, 0, 0, 1, 0, 0), 1);
    ws_sal(&W, 0x60, 0xC0);
    W.ram[0xFE00 + 3 * 32 + 9 * 2] = 0x0F; W.ram[0xFE00 + 3 * 32 + 9 * 2 + 1] = 0x0F;   /* la paleta 3, color 9: 0xF0F */
    W.ram[0x4020] = 0x80; W.ram[0x4023] = 0x80;                          /* la casilla 1, fila 0: pixel 0 = 1001 */
    for (int i = 0; i < 1024; i++) { W.ram[0x1000 + i * 2] = 1; W.ram[0x1001 + i * 2] = 3 << 1; }
    ws_sal(&W, 0x07, 0x02); ws_sal(&W, 0x00, 0x01);
    ws_linea(&W, 0, L); CK(L[0] == 0xFF00FF, "la Color: 4 bits y 4096 colores");
    ws_sal(&W, 0x60, 0xE0); W.ram[0x4020] = 0x90;                        /* empaquetada: el primer pixel en el nibble alto */
    ws_linea(&W, 0, L); CK(L[0] == 0xFF00FF, "la Color: 4 bits empaquetados");
    /* el giro de los verticales */
    carga(hace_rom(0x10000, 0, 0, 0, 0, 1), 0);
    W.pantalla[0] = 0x123456; int an, al; const uint32_t *g = ws_imagen(&W, &an, &al);
    CK(an == WS_ALTO && al == WS_ANCHO && g[(WS_ANCHO - 1) * WS_ALTO] == 0x123456, "vertical: la imagen se gira");
}

static void prueba_tiempo(void)
{
    static const uint8_t bucle[] = { 0xEB, 0xFE };
    carga(hace_rom(0x10000, bucle, 2, 0, 0, 0), 0);
    ws_sal(&W, 0xB2, 0x50); ws_sal(&W, 0x03, 100);
    ws_cuadro(&W); ws_cuadro(&W);
    CK((W.io[0xB4] & 0x50) == 0x50, "la interrupcion de linea y la del retrazado");
    ws_sal(&W, 0xB6, 0x50); CK(!W.io[0xB4] && !W.cpu.irq, "B6 las reconoce");
    ws_sal(&W, 0xA6, 2); ws_sal(&W, 0xA7, 0); ws_sal(&W, 0xA2, 0x0C); ws_sal(&W, 0xB2, 0x20);
    ws_cuadro(&W); ws_cuadro(&W); CK(W.io[0xB4] & 0x20, "el temporizador de cuadros");
    CK(W.cuadros >= 2, "75 cuadros por segundo: mas de uno por llamada a veces");
    /* el sonido: el ruido */
    ws_pon_salida(&W, 48000);
    ws_sal(&W, 0x86, 0x00); ws_sal(&W, 0x87, 0x07); ws_sal(&W, 0x8B, 0xFF); ws_sal(&W, 0x8E, 0x18); ws_sal(&W, 0x90, 0x88);
    int16_t o[4096]; ws_saca(&W, o, 2048); ws_cuadro(&W); int k = ws_saca(&W, o, 2048);
    int dist = 0; for (int i = 1; i < k; i++) if (o[i * 2] != o[i * 2 - 2]) dist++;
    CK(k > 700 && dist > 100, "el ruido del canal 4");
}

static uint8_t T[0x10000];
static void prueba_rom(const char *ruta)
{
    FILE *f = fopen(ruta, "rb"); if (!f) { CK(0, "abrir el cartucho de prueba"); return; }
    uint32_t n = (uint32_t)fread(T, 1, sizeof T, f); fclose(f);
    CK(ws_cabecera(T, n), "la cabecera");
    for (int modo = 0; modo < 2; modo++) {
        memset(&W, 0, sizeof W);
        CK(ws_carga(&W, T, n, modo, ruta) == 0, "carga el cartucho de prueba");
        ws_pon_salida(&W, 48000);
        static int16_t o[48000 * 2]; int k = 0;
        for (int i = 0; i < 60; i++) { ws_cuadro(&W); k += ws_saca(&W, o + k * 2, 48000 - k); }
        CK(W.ram[0x1802] == (modo ? 0x87 : 0x85), "el programa sabe que consola es");
        int vbl = W.ram[0x1800] | W.ram[0x1801] << 8, hbl = W.ram[0x1806] | W.ram[0x1807] << 8;
        CK(vbl >= 74 && vbl <= 76, "75 retrazados por segundo");
        CK(hbl >= 1190 && hbl <= 1210, "el temporizador de linea: cada 10 lineas");
        uint32_t c1 = modo ? 0xFF0000 : 0x000000, c0 = 0xFFFFFF, cs = modo ? 0x00FF00 : 0xBBBBBB;
        CK(W.pantalla[0] == c1 && W.pantalla[5] == c0, modo ? "el plano de la Color" : "el plano en grises");
        CK(W.pantalla[60 * WS_ANCHO + 100] == cs && W.pantalla[67 * WS_ANCHO + 107] == cs && W.pantalla[60 * WS_ANCHO + 108] != cs, "el sprite");
        CK(k > 46000 && k < 49000, "un segundo de sonido");
        int cr = 0; for (int i = 1; i < k; i++) if ((o[i * 2] > 0) != (o[i * 2 - 2] > 0)) cr++;
        CK(cr > 860 && cr < 900, "440 Hz");
        W.botones = WS_X2 | WS_A | WS_Y3; ws_cuadro(&W);
        CK((W.ram[0x1804] & 15) == 2 && (W.ram[0x1805] & 15) == 4 && (W.ram[0x1808] & 15) == 4, "el programa lee las cruces y A");
        static uint8_t e1[sizeof(struct ws) + 64];
        uint32_t t = ws_estado_guarda(&W, e1, sizeof e1);
        CK(t == ws_estado_tam(), "guardar");
        uint16_t v0 = (uint16_t)(W.ram[0x1800] | W.ram[0x1801] << 8);
        for (int i = 0; i < 3; i++) ws_cuadro(&W);
        CK(ws_estado_carga(&W, e1, t) == 0 && (uint16_t)(W.ram[0x1800] | W.ram[0x1801] << 8) == v0, "cargar vuelve atras");
        e1[0] ^= 1; CK(ws_estado_carga(&W, e1, t) != 0, "una partida ajena no se carga");
    }
    CK(EMU_WS.reconoce("a.ws", T, 64, n) == 2 && EMU_WSC.reconoce("a.ws", T, 64, n) == 0, ".ws: la WonderSwan");
    CK(EMU_WSC.reconoce("a.wsc", T, 64, n) == 2, ".wsc: la Color");
}

int main(int argc, char **argv)
{
    prueba_cpu();
    prueba_memoria();
    prueba_imagen();
    prueba_tiempo();
    if (argc > 1) prueba_rom(argv[1]);
    printf("%s  WonderSwan (709): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok", checks, fails);
    return fails ? 1 : 0;
}
