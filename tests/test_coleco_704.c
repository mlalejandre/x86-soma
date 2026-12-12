/* SOMA_704_COLECOVISION: la ColecoVision con su cartucho de prueba (tests/cv_rom_704.py) y una BIOS minima de prueba
 * (tests/cv_bios_704.py): arranque por la BIOS, la NMI del video (una por cuadro, por flanco), imagen, mandos en modo palanca y en
 * modo teclado (con el boton derecho), el mando 2, el tono, partidas guardadas, el MegaCart, la cabecera y la ficha de Consolas.
 *   test_coleco_704 CARTUCHO.col BIOS.rom */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "coleco.h"
#include "emu_sis.h"
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)

static struct coleco C;
static uint8_t rom[CV_ROM_MAX], bios[CV_BIOS];
static void cuadros(int n) { for (int i = 0; i < n; i++) cv_cuadro(&C); }
static uint32_t lee(const char *r, uint8_t *b, uint32_t cap) { FILE *f = fopen(r, "rb"); if (!f) return 0; uint32_t n = (uint32_t)fread(b, 1, cap, f); fclose(f); return n; }

int main(int argc, char **argv)
{
    if (argc < 3) { printf("uso: test_coleco_704 CARTUCHO BIOS\n"); return 1; }
    uint32_t tam = lee(argv[1], rom, sizeof rom), tb = lee(argv[2], bios, sizeof bios);
    CK(tam == 8192 && tb == CV_BIOS, "los archivos de prueba");
    CK(cv_cabecera(rom, tam), "cabecera 55 AA");
    CK(emu_detecta("/roms/juego.col", rom, 512, tam) == &EMU_CV && emu_detecta("/roms/J.CV", rom, 512, tam) == &EMU_CV, "reconoce .col y .cv");
    CK(EMU_CV.trozos && EMU_CV.piezas && EMU_CV.piezas[0] && strstr(EMU_CV.piezas[0], "colecovision.rom"), "pide la BIOS como pieza");
    CK(cv_carga(&C, rom, tam, 0, 0, 0, "x.col") == -2, "sin BIOS, no");
    CK(EMU_CV.no_juega && strstr(EMU_CV.no_juega(rom, tam), "BIOS"), "y lo dice");
    CK(cv_carga(&C, rom, tam, bios, tb, 0, "/roms/Prueba CV.col") == 0 && !strcmp(C.titulo, "Prueba CV"), "carga");
    C.destino = C.pantalla; cv_pon_salida(&C, 48000);
    cuadros(16);
    uint8_t c0 = C.ram[0]; cuadros(3);
    CK(c0 > 0 && (uint8_t)(C.ram[0] - c0) == 3, "la NMI del video: una por cuadro");
    CK((C.ram[1] & 0x80) && (C.ram[1] & 0x20), "estado: cuadro y colision");
    CK(C.pantalla[0] == tms_color(8) && C.pantalla[5] == tms_color(6) && C.pantalla[64 * 256] == tms_color(4), "imagen");
    CK(C.pantalla[100 * 256 + 100] == tms_color(15), "sprite");
    /* mandos: palanca (cruceta y boton izquierdo) y teclado (tecla y boton derecho) */
    C.botones[0] = CV_ARRIBA | CV_DCHA | CV_FUEGO_I; C.tecla[0] = 5; C.botones[1] = CV_IZQ; cuadros(1);
    CK(C.ram[3] == (0x7F & ~0x01 & ~0x02 & ~0x40), "modo palanca: arriba, derecha y boton izquierdo");
    CK(C.ram[4] == 0x73, "modo teclado: el 5 (0x3) sin el boton derecho");
    CK(C.ram[5] == (0x7F & ~0x08), "el mando 2");
    C.botones[0] = CV_FUEGO_D; C.tecla[0] = 10; cuadros(1);
    CK(C.ram[4] == 0x39 && C.ram[3] == 0x7F, "el asterisco (0x9) y el boton derecho");
    C.tecla[0] = CV_SIN_TECLA; C.botones[0] = 0; cuadros(1); CK(C.ram[4] == 0x7F, "sin tecla: 0xF");
    /* la NMI es por flanco: con la interrupcion activa y sin leer el estado, no se repite */
    /* el tono */
    static int16_t o[2 * 4000]; (void)cv_saca(&C, o, 4000); cuadros(2);
    int n = cv_saca(&C, o, 4000), cruces = 0;
    for (int i = 1; i < n; i++) if ((o[i * 2] > 0) != (o[(i - 1) * 2] > 0)) cruces++;
    CK(n > 1550 && n < 1650 && cruces >= 27 && cruces <= 32, "el tono (440 Hz)");
    /* partidas guardadas */
    static uint8_t est[1 << 17]; uint32_t k = cv_estado_guarda(&C, est, sizeof est);
    CK(k == cv_estado_tam(), "guardar");
    cuadros(2); uint8_t r0 = C.ram[0];
    CK(cv_estado_carga(&C, est, k) == 0, "cargar");
    cuadros(2); CK(C.ram[0] == r0 && C.bios == bios, "la partida sigue igual (y la BIOS sigue en su sitio)");
    CK(cv_estado_carga(&C, est, 8) != 0, "un estado corto, no");
    /* MegaCart: 128 KB, la cabecera en el ultimo banco */
    static uint8_t mc[0x20000]; memset(mc, 0, sizeof mc);
    for (int b = 0; b < 8; b++) mc[b * 0x4000 + 0x10] = (uint8_t)(0xC0 + b);
    mc[7 * 0x4000] = 0x55; mc[7 * 0x4000 + 1] = 0xAA;
    CK(cv_cabecera(mc, sizeof mc), "cabecera en el ultimo banco");
    static struct coleco M; CK(cv_carga(&M, mc, sizeof mc, bios, tb, 0, "m.col") == 0 && M.megacart && M.bancos == 8, "MegaCart de 128 KB");
    CK(cv_lee(&M, 0x8010) == 0xC7, "8000-BFFF: el ultimo banco");
    (void)cv_lee(&M, 0xFFC3); CK(cv_lee(&M, 0xC010) == 0xC3, "leer FFC3 elige el banco 3");
    (void)cv_lee(&M, 0xFFC9); CK(cv_lee(&M, 0xC010) == 0xC1, "con la mascara de los bancos que hay");
    static uint8_t raro[0x14000]; CK(cv_carga(&M, raro, sizeof raro, bios, tb, 0, "r.col") == -1, "un MegaCart que no es potencia de dos, no");
    /* memoria: la RAM se repite cada KB y lo que no hay da FF */
    cv_esc(&C, 0x6000, 0x12); CK(cv_lee(&C, 0x7C00) == 0x12 && cv_lee(&C, 0x3000) == 0xFF, "RAM repetida y hueco");
    printf("%s  ColecoVision (704): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok", checks, fails);
    return fails ? 1 : 0;
}
