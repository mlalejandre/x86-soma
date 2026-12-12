/* SOMA_703_SG1000: el TMS9918A (los cuatro modos, sprites, quinto sprite, colision, lectura anticipada, estado), el SN76489AN (tono
 * y ruido) y la SG-1000 entera con la ROM de prueba de tests/sg_rom_703.py (pantalla, interrupcion de cuadro, NMI de la pausa,
 * mandos, RAM del cartucho, sonido, partidas guardadas y el mapeador de Sega).
 *   test_sg_703 ROM.sg */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tms9918.h"
#include "sn76489.h"
#include "sg.h"
#include "emu_sis.h"
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)

static struct tms9918 T;
static void reg(int r, int v) { tms_ctrl(&T, (uint8_t)v); tms_ctrl(&T, (uint8_t)(0x80 | r)); }
static void dir(int a) { tms_ctrl(&T, (uint8_t)a); tms_ctrl(&T, (uint8_t)(0x40 | (a >> 8))); }
static void pon(int a, const uint8_t *b, int n) { dir(a); for (int i = 0; i < n; i++) tms_dato(&T, b[i]); }
static void pon1(int a, int v) { uint8_t b = (uint8_t)v; pon(a, &b, 1); }
static uint32_t L[TMS_ANCHO];

static void prueba_vdp(void)
{
    tms_reinicia(&T);
    /* registros, escritura, lectura anticipada */
    reg(7, 0x1F); CK(T.reg[7] == 0x1F, "registro 7");
    pon1(0x1234, 0xAB); pon1(0x1235, 0xCD);
    tms_ctrl(&T, 0x34); tms_ctrl(&T, 0x12);                             /* leer desde 0x1234 */
    CK(tms_lee(&T) == 0xAB && tms_lee(&T) == 0xCD, "lectura anticipada");
    /* estado e interrupcion */
    reg(1, 0x20); tms_fin_cuadro(&T); CK(T.irq && (T.estado & 0x80), "fin de cuadro con interrupcion");
    uint8_t e = tms_estado(&T); CK((e & 0x80) && !T.irq && !(T.estado & 0x80), "leer el estado la borra");
    tms_ctrl(&T, 0x00); e = tms_estado(&T); CK(T.latch == 0, "leer el estado reinicia el segundo byte");
    /* pantalla apagada: el color de fondo */
    reg(1, 0x00); reg(7, 0x04); tms_linea(&T, 0, L); CK(L[0] == tms_color(4) && L[255] == tms_color(4), "apagada: fondo");
    /* grafico I: NT 0x1800, CT 0x2000, PG 0x0000 */
    tms_reinicia(&T); reg(1, 0x40); reg(2, 0x06); reg(3, 0x80); reg(4, 0x00); reg(5, 0x36); reg(6, 0x07); reg(7, 0x01);
    pon1(0x1B00, 0xD0);                                                 /* sin sprites */
    uint8_t pat[8] = { 0xF0, 0x0F, 0, 0, 0, 0, 0, 0 }; pon(8 * 9, pat, 8);  /* el patron 9 */
    pon1(0x2001, 0x2A);                                                 /* patrones 8-15: verde (2) sobre amarillo (10) */
    pon1(0x1800 + 3, 9);                                                /* fila 0, columna 3 */
    tms_linea(&T, 0, L);
    CK(L[24] == tms_color(2) && L[28] == tms_color(10) && L[0] == tms_color(1), "grafico I: color por grupo de 8 patrones");
    tms_linea(&T, 1, L); CK(L[24] == tms_color(10) && L[28] == tms_color(2), "grafico I: segunda fila del patron");
    pon1(0x2001, 0x20); tms_linea(&T, 0, L); CK(L[28] == tms_color(1), "el color 0 deja ver el fondo");
    /* texto: 40 columnas de 6, borde de 8 */
    reg(1, 0x50); reg(7, 0xF4);
    uint8_t a[8] = { 0xFC, 0, 0, 0, 0, 0, 0, 0 }; pon(8 * 65, a, 8);
    pon1(0x1800, 65); pon1(0x1801, 65);
    tms_linea(&T, 0, L);
    CK(L[0] == tms_color(4) && L[8] == tms_color(15) && L[13] == tms_color(15) && L[14] == tms_color(15) && L[19] == tms_color(15) && L[20] == tms_color(4), "texto: 6 pixeles por letra");
    /* multicolor: dos colores por byte, bloques de 4x4 */
    reg(1, 0x48); pon1(0x1800, 2); pon1(16 + 0, 0x6C); pon1(16 + 1, 0x3D);
    tms_linea(&T, 0, L); CK(L[0] == tms_color(6) && L[4] == tms_color(12), "multicolor: arriba");
    tms_linea(&T, 4, L); CK(L[0] == tms_color(3) && L[4] == tms_color(13), "multicolor: abajo");
    /* grafico II: tercios y mascaras */
    tms_reinicia(&T); reg(0, 0x02); reg(1, 0x40); reg(2, 0x0E); reg(3, 0xFF); reg(4, 0x03); reg(5, 0x76); reg(6, 0x03); reg(7, 0x00);
    pon1(0x3B00, 0xD0);
    pon1(0x3800 + 8 * 32, 5);                                           /* fila 8 (segundo tercio), columna 0: patron 5 */
    pon1(0x0800 + 5 * 8, 0xFF); pon1(0x2800 + 5 * 8, 0x70);             /* patron y color del segundo tercio */
    pon1(0x0000 + 5 * 8, 0x00); pon1(0x2000 + 5 * 8, 0x0D);
    tms_linea(&T, 64, L); CK(L[0] == tms_color(7), "grafico II: el segundo tercio usa su parte de la tabla");
    reg(4, 0x00); reg(3, 0x9F); tms_linea(&T, 64, L); CK(L[0] == tms_color(13), "grafico II: con la mascara del registro 4, el primer tercio");
    /* sprites */
    tms_reinicia(&T); reg(1, 0x40); reg(2, 0x06); reg(5, 0x36); reg(6, 0x07); reg(7, 0x01);
    uint8_t lleno[32]; memset(lleno, 0xFF, 32); pon(0x3800, lleno, 32);    /* patrones 0-3 de sprite llenos */
    uint8_t sat[6 * 4 + 1];
    for (int i = 0; i < 6; i++) { sat[i * 4] = 49; sat[i * 4 + 1] = (uint8_t)(i * 20); sat[i * 4 + 2] = 0; sat[i * 4 + 3] = (uint8_t)(i + 2); }
    sat[24] = 0xD0; pon(0x1B00, sat, 25);
    tms_linea(&T, 50, L);
    CK(L[0] == tms_color(2) && L[60] == tms_color(5) && L[80] == tms_color(1), "4 sprites por linea, el quinto no");
    CK((T.estado & 0x40) && (T.estado & 0x1F) == 4, "quinto sprite: bandera y numero");
    tms_estado(&T); tms_linea(&T, 49, L); CK(L[0] == tms_color(1) && !(T.estado & 0x40), "la linea Y+1 es la primera");
    /* colision y prioridad; color 0 transparente */
    sat[1 * 4 + 1] = 4; sat[2 * 4] = 0xD0; pon(0x1B00, sat, 12);
    tms_estado(&T); tms_linea(&T, 50, L); CK((T.estado & 0x20) && L[4] == tms_color(2) && L[9] == tms_color(3), "colision; el de menor numero delante");
    sat[3] = 0; pon(0x1B00, sat, 12); tms_linea(&T, 50, L); CK(L[4] == tms_color(3), "un sprite de color 0 no tapa");
    /* ampliado, 16x16 y EC */
    sat[0] = 49; sat[1] = 100; sat[3] = 0x88; sat[4] = 0xD0; pon(0x1B00, sat, 5);
    reg(1, 0x41); tms_linea(&T, 50, L); CK(L[67] == tms_color(1) && L[68] == tms_color(8) && L[84] == tms_color(1) && L[83] == tms_color(8), "EC y ampliado (16 pixeles)");
    reg(1, 0x42); uint8_t q[8] = { 0, 0, 0, 0, 0, 0, 0, 0 }; pon(0x3800 + 16, q, 8);   /* el cuadrante 2 (arriba a la derecha) vacio */
    tms_linea(&T, 50, L); CK(L[68] == tms_color(8) && L[76] == tms_color(1) && L[83] == tms_color(1), "16x16: el cuadrante de la derecha es el patron +2");
    tms_linea(&T, 58, L); CK(L[76] == tms_color(8), "y el de abajo a la derecha, el +3");
}

static void prueba_sn(void)
{
    static struct sn76489 P; memset(&P, 0, sizeof P);
    sn_reinicia(&P, 3579545); sn_salida(&P, 48000);
    sn_escribe(&P, 0x8E); sn_escribe(&P, 0x0F); sn_escribe(&P, 0x90);
    static int16_t o[2 * 50000]; int n = 0, cruces = 0;
    for (int k = 0; k < 60; k++) { sn_avanza(&P, 3579545 / 60); n += sn_saca(&P, o + n * 2, 50000 - n); }
    for (int i = 1; i < n; i++) if ((o[i * 2] > 0) != (o[(i - 1) * 2] > 0)) cruces++;
    CK(n > 47900 && n < 48100, "un segundo de sonido");
    CK(cruces > 870 && cruces < 892, "un la de 440 Hz (periodo 0xFE)");
    sn_escribe(&P, 0x9F); sn_escribe(&P, 0xE4); sn_escribe(&P, 0xF0);   /* ruido blanco */
    n = 0; for (int k = 0; k < 6; k++) { sn_avanza(&P, 3579545 / 60); n += sn_saca(&P, o + n * 2, 50000 - n); }
    int distintos = 0; for (int i = 1; i < n; i++) if (o[i * 2] != o[(i - 1) * 2]) distintos++;
    CK(distintos > 100, "ruido");
    CK(P.lfsr && P.lfsr < 0x8000, "registro de 15 bits");
}

static struct sg S;
static uint8_t rom[SG_ROM_MAX];
static void cuadros(int n) { for (int i = 0; i < n; i++) sg_cuadro(&S); }

int main(int argc, char **argv)
{
    prueba_vdp();
    prueba_sn();
    if (argc < 2) { printf("falta la ROM\n"); return 1; }
    FILE *f = fopen(argv[1], "rb"); if (!f) { printf("no puedo abrir %s\n", argv[1]); return 1; }
    uint32_t tam = (uint32_t)fread(rom, 1, sizeof rom, f); fclose(f);
    CK(emu_detecta("/roms/juego.sg", rom, 512, tam) == &EMU_SG && emu_detecta("/roms/juego.SC", rom, 512, tam) == &EMU_SG, "reconoce .sg y .sc");
    CK(emu_es_rom("x.sg") && !emu_es_rom("x.sgx"), "extension");
    CK(sg_carga(&S, rom, tam, 0, "/roms/Prueba SG.sg") == 0 && !strcmp(S.titulo, "Prueba SG"), "carga");
    S.destino = S.pantalla; sg_pon_salida(&S, 48000);
    cuadros(15);                                                        /* lo que tarda en borrar la VRAM */
    uint8_t c0 = S.ram[0]; cuadros(3);
    CK(c0 > 0 && (uint8_t)(S.ram[0] - c0) == 3, "una interrupcion por cuadro");
    CK((S.ram[1] & 0x80) && (S.ram[1] & 0x20), "estado: cuadro y colision");
    CK(S.pantalla[0] == tms_color(8) && S.pantalla[5] == tms_color(6) && S.pantalla[8] == tms_color(8) && S.pantalla[64 * 256] == tms_color(4), "el patron de grafico II (solo en el primer tercio) y el fondo");
    CK(S.pantalla[100 * 256 + 100] == tms_color(15) && S.pantalla[100 * 256 + 108] == tms_color(4), "el sprite");
    S.botones[0] = SG_ARRIBA | SG_B1; S.botones[1] = SG_ABAJO | SG_B2; cuadros(1);
    CK(S.ram[3] == (uint8_t)~(0x11 | 0x80) && S.ram[4] == (uint8_t)~0x08, "mandos");
    uint8_t nmi = S.ram[2];
    S.botones[0] = SG_PAUSA; cuadros(2); CK(S.ram[2] == (uint8_t)(nmi + 1), "la pausa es una NMI (una por pulsacion)");
    S.botones[0] = 0; cuadros(1); S.botones[0] = SG_PAUSA; cuadros(1); CK(S.ram[2] == (uint8_t)(nmi + 2), "y otra al volver a pulsar");
    CK(S.ram[5] == S.ram[0] || S.ram[5] == (uint8_t)(S.ram[0] - 1), "la RAM del cartucho (8000)");
    static int16_t o[2 * 4000]; (void)sg_saca(&S, o, 4000); cuadros(2);
    int n = sg_saca(&S, o, 4000), cruces = 0;
    for (int i = 1; i < n; i++) if ((o[i * 2] > 0) != (o[(i - 1) * 2] > 0)) cruces++;
    CK(n > 1550 && n < 1650 && cruces >= 27 && cruces <= 32, "el tono de la ROM (440 Hz)");
    /* partidas guardadas */
    static uint8_t est[1 << 17]; uint32_t k = sg_estado_guarda(&S, est, sizeof est);
    CK(k == sg_estado_tam(), "guardar");
    cuadros(2); uint8_t r0 = S.ram[0]; uint32_t p0 = S.pantalla[0];
    CK(sg_estado_carga(&S, est, k) == 0, "cargar");
    cuadros(2); CK(S.ram[0] == r0 && S.pantalla[0] == p0, "la partida sigue igual");
    est[9] ^= 0xFF; CK(sg_estado_carga(&S, est, k) == 0, "un estado tocado se sanea"); est[9] ^= 0xFF;
    CK(sg_estado_carga(&S, est, 10) != 0, "uno corto, no");
    /* el mapeador de Sega (mas de 48 KB) */
    static uint8_t grande[0x20000]; memset(grande, 0, sizeof grande);
    for (int b = 0; b < 8; b++) grande[b * 0x4000 + 0x10] = (uint8_t)(0xB0 + b);
    static struct sg M; CK(sg_carga(&M, grande, sizeof grande, 0, "g.sg") == 0 && M.mapeador, "mapeador para 128 KB");
    sg_esc(&M, 0xFFFF, 5); CK(sg_lee(&M, 0x8010) == 0xB5, "banco del marco 2");
    sg_esc(&M, 0xFFFE, 7); CK(sg_lee(&M, 0x4010) == 0xB7, "banco del marco 1");
    CK(sg_lee(&M, 0x0010) == 0xB0, "el primer KB, fijo");
    printf("%s  SG-1000 (703): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok", checks, fails);
    return fails ? 1 : 0;
}
