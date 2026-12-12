/* SOMA_705_MSX: el AY-3-8910 (tono, ruido, envolventes), el MSX con su cartucho de prueba (tests/msx_rom_705.py) y una BIOS minima
 * de prueba (tests/msx_bios_705.py): slots, la interrupcion con JIFFY y el gancho H.TIMI, imagen, teclado del PC en la matriz,
 * joystick por el AY, tono, partidas guardadas; donde va cada cartucho sin mapeador; los MegaROM (Konami, Konami SCC, ASCII 8 y
 * 16) adivinados y con sus bancos; y el SCC.
 *   test_msx_705 CARTUCHO.rom BIOS.rom */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "msx.h"
#include "emu_sis.h"
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)

static int cruces(const int16_t *o, int n) { int c = 0; for (int i = 1; i < n; i++) if ((o[i * 2] > 0) != (o[(i - 1) * 2] > 0)) c++; return c; }
static void ay(struct ay8910 *a, int r, int v) { ay_dir(a, (uint8_t)r); ay_escribe(a, (uint8_t)v); }

static void prueba_ay(void)
{
    static struct ay8910 A; memset(&A, 0, sizeof A);
    ay_reinicia(&A, 1789772); ay_salida(&A, 48000);
    ay(&A, 0, 0xFE); ay(&A, 1, 0); ay(&A, 7, 0xBE); ay(&A, 8, 15);
    static int16_t o[2 * 50000]; int n = 0;
    for (int k = 0; k < 60; k++) { ay_avanza(&A, 1789772 / 60); n += ay_saca(&A, o + n * 2, 50000 - n); }
    CK(n > 47900 && n < 48100, "un segundo");
    int c = cruces(o + 4000, n - 2000);
    CK(c > 830 && c < 856, "un la de 440 Hz (periodo 254)");
    CK(ay_lee_reg(&A) == 15 && (ay_dir(&A, 1), ay_lee_reg(&A)) == 0, "leer registros");
    ay(&A, 1, 0xFF); CK((ay_dir(&A, 1), ay_lee_reg(&A)) == 0x0F, "mascara del periodo grueso");
    /* envolvente: forma 0 (baja y se queda en 0) y forma 14 (triangulo) */
    ay(&A, 8, 16); ay(&A, 11, 10); ay(&A, 12, 0); ay(&A, 13, 0);
    CK(A.envol == 15, "la forma 0 empieza arriba");
    ay_avanza(&A, 16 * 10 * 20);
    CK(A.envol == 0 && A.para, "y se queda en 0");
    ay(&A, 13, 14); ay_avanza(&A, 16 * 10 * 16 + 8);
    CK(A.envol == 15 || A.envol == 14, "la 14 sube");
    ay_avanza(&A, 16 * 10 * 8); CK(A.envol < 10 && !A.para, "y luego baja, sin parar");
    /* ruido */
    ay(&A, 7, 0xB7); ay(&A, 6, 1); ay(&A, 8, 15);
    (void)ay_saca(&A, o, 50000); ay_avanza(&A, 1789772 / 30); n = ay_saca(&A, o, 50000);
    int distintos = 0; for (int i = 1; i < n; i++) if (o[i * 2] != o[(i - 1) * 2]) distintos++;
    CK(distintos > 100, "ruido");
}

static struct msx M;
static uint8_t rom[MSX_ROM_MAX], bios[MSX_BIOS];
static uint32_t lee(const char *r, uint8_t *b, uint32_t cap) { FILE *f = fopen(r, "rb"); if (!f) return 0; uint32_t n = (uint32_t)fread(b, 1, cap, f); fclose(f); return n; }
static void cuadros(int n) { for (int i = 0; i < n; i++) msx_cuadro(&M); }
static uint8_t pc_teclas[32];
static void tecla(int k, int on) { if (on) pc_teclas[k >> 3] |= (uint8_t)(1 << (k & 7)); else pc_teclas[k >> 3] &= (uint8_t)~(1 << (k & 7)); }

int main(int argc, char **argv)
{
    prueba_ay();
    if (argc < 3) { printf("uso: test_msx_705 CARTUCHO BIOS\n"); return 1; }
    uint32_t tam = lee(argv[1], rom, sizeof rom), tb = lee(argv[2], bios, sizeof bios);
    CK(tam == 16384 && tb == MSX_BIOS, "los archivos de prueba");
    CK(msx_cabecera(rom, tam) && msx_adivina(rom, tam) == MSX_PLANO, "cabecera AB, sin mapeador");
    CK(emu_detecta("/roms/juego.rom", rom, 512, tam) == &EMU_MSX && emu_detecta("/roms/j.MX1", rom, 512, tam) == &EMU_MSX, "reconoce .rom (con AB) y .mx1");
    { static uint8_t nada[16384]; CK(emu_detecta("/roms/otra.rom", nada, 512, sizeof nada) != &EMU_MSX, "un .rom sin AB no es suyo"); }
    CK(EMU_MSX.trozos && EMU_MSX.piezas && strstr(EMU_MSX.piezas[0], "cbios_main_msx1.rom") && strstr(EMU_MSX.piezas[1], "cbios_logo_msx1.rom"), "pide la BIOS (y el logotipo de C-BIOS)");
    CK(msx_carga(&M, rom, tam, 0, 0, 0, 0, 0, "x.rom") == -2, "sin BIOS, no");
    CK(msx_carga(&M, rom, tam, bios, tb, 0, 0, 0, "/roms/Prueba MSX.rom") == 0 && M.base == 0x4000 && !strcmp(M.titulo, "Prueba MSX"), "carga en 4000");
    M.destino = M.pantalla; msx_pon_salida(&M, 48000);
    cuadros(16);
    uint8_t c0 = M.ram[0xE000], j0 = M.ram[0xFC9E]; cuadros(3);
    CK(c0 > 0 && (uint8_t)(M.ram[0xE000] - c0) == 3, "una interrupcion por cuadro, por el gancho H.TIMI");
    CK((uint8_t)(M.ram[0xFC9E] - j0) == 3, "JIFFY");
    CK(M.ppi_a == 0xD4 && msx_ent(&M, 0xA8) == 0xD4, "los slots del PPI");
    CK(M.pantalla[0] == tms_color(8) && M.pantalla[64 * 256] == tms_color(4) && M.pantalla[100 * 256 + 100] == tms_color(15), "imagen");
    tecla(0x39, 1); tecla(0xC8, 1); msx_teclas_pc(&M, pc_teclas); cuadros(1);
    CK(M.ram[0xE001] == 0xDE, "espacio y cursor arriba en la fila 8");
    tecla(0x39, 0); tecla(0xC8, 0); tecla(0x1E, 1); msx_teclas_pc(&M, pc_teclas);
    CK(M.teclado[2] == 0x40 && M.teclado[8] == 0, "la A en la fila 2");
    M.joy[0] = MSX_ARRIBA | MSX_A; cuadros(1);
    CK(M.ram[0xE002] == (0x7F & ~0x11), "joystick 1 por el registro 14 del AY");
    static int16_t o[2 * 4000]; (void)msx_saca(&M, o, 4000); cuadros(2);
    int n = msx_saca(&M, o, 4000);
    CK(n > 1550 && n < 1650 && cruces(o, n) >= 27 && cruces(o, n) <= 32, "el tono del AY (440 Hz)");
    static uint8_t est[1 << 18]; uint32_t k = msx_estado_guarda(&M, est, sizeof est);
    CK(k == msx_estado_tam(), "guardar");
    cuadros(2); uint8_t r0 = M.ram[0xE000];
    CK(msx_estado_carga(&M, est, k) == 0, "cargar");
    cuadros(2); CK(M.ram[0xE000] == r0 && M.bios == bios, "la partida sigue igual");
    CK(msx_estado_carga(&M, est, 9) != 0, "uno corto, no");
    /* donde va un cartucho sin mapeador */
    static struct msx P; static uint8_t r2[0x10000];
    memset(r2, 0, sizeof r2); r2[0] = 'A'; r2[1] = 'B'; r2[2] = 0x10; r2[3] = 0x80;
    CK(msx_carga(&P, r2, 0x4000, bios, tb, 0, 0, 0, "b.rom") == 0 && P.base == 0x8000, "BASIC (INIT en 8000): en 8000");
    r2[3] = 0x40; CK(msx_carga(&P, r2, 0x8000, bios, tb, 0, 0, 0, "c.rom") == 0 && P.base == 0x4000, "32 KB: en 4000");
    r2[0] = 0; r2[0x4000] = 'A'; r2[0x4001] = 'B'; CK(msx_carga(&P, r2, 0xC000, bios, tb, 0, 0, 0, "d.rom") == 0 && P.base == 0x0000, "48 KB con la cabecera en el segundo trozo: desde 0000");
    /* MegaROM: adivinar y cambiar de banco */
    static uint8_t mr[0x20000];
    struct { int tipo; uint16_t dirs[3]; } T[4] = { { MSX_KONAMI, { 0x6000, 0x8000, 0xA000 } }, { MSX_KONAMI_SCC, { 0x5000, 0x9000, 0xB000 } },
                                                    { MSX_ASCII8, { 0x6800, 0x7800, 0x6000 } }, { MSX_ASCII16, { 0x6000, 0x7000, 0x77FF } } };
    for (int t = 0; t < 4; t++) {
        memset(mr, 0, sizeof mr);
        for (int b = 0; b < 16; b++) mr[b * 0x2000 + 0x100] = (uint8_t)(0x40 + b);
        for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) { uint32_t p = 0x1000u + (uint32_t)(i * 16 + j * 3); mr[p] = 0x32; mr[p + 1] = (uint8_t)T[t].dirs[i]; mr[p + 2] = (uint8_t)(T[t].dirs[i] >> 8); }
        mr[0] = 'A'; mr[1] = 'B';
        CK(msx_adivina(mr, sizeof mr) == T[t].tipo, msx_mapeador_nombre(T[t].tipo));
        CK(msx_carga(&P, mr, sizeof mr, bios, tb, 0, 0, 0, "m.rom") == 0 && P.mapeador == T[t].tipo, "carga del MegaROM");
        P.ppi_a = 0xD4;
        if (T[t].tipo == MSX_KONAMI) { msx_esc(&P, 0x8000, 5); CK(msx_lee(&P, 0x8100) == 0x45 && msx_lee(&P, 0x4100) == 0x40, "Konami: 8000 elegido, 4000 fijo"); }
        if (T[t].tipo == MSX_KONAMI_SCC) { msx_esc(&P, 0x5000, 7); msx_esc(&P, 0xB000, 9); CK(msx_lee(&P, 0x4100) == 0x47 && msx_lee(&P, 0xA100) == 0x49, "Konami SCC: 5000 y B000"); }
        if (T[t].tipo == MSX_ASCII8) { msx_esc(&P, 0x7000, 3); msx_esc(&P, 0x6800, 2); CK(msx_lee(&P, 0x8100) == 0x43 && msx_lee(&P, 0x6100) == 0x42, "ASCII 8: 7000 a 8000, 6800 a 6000"); }
        if (T[t].tipo == MSX_ASCII16) { msx_esc(&P, 0x7000, 3); CK(msx_lee(&P, 0x8100) == 0x46 && msx_lee(&P, 0xA100) == 0x47, "ASCII 16: bancos de 16 KB"); }
    }
    /* el SCC: solo con el banco 3F en 9000 */
    memset(mr, 0, sizeof mr); mr[0] = 'A'; mr[1] = 'B';
    for (int j = 0; j < 5; j++) { uint32_t p = 0x1000u + (uint32_t)j * 3; mr[p] = 0x32; mr[p + 1] = 0x00; mr[p + 2] = 0x90; }
    CK(msx_carga(&P, mr, sizeof mr, bios, tb, 0, 0, 0, "scc.rom") == 0 && P.mapeador == MSX_KONAMI_SCC, "un juego con SCC");
    P.ppi_a = 0xD4; msx_pon_salida(&P, 48000);
    msx_esc(&P, 0x9800, 0x55); CK(P.scc.onda[0][0] == 0, "sin el banco 3F el SCC no esta");
    msx_esc(&P, 0x9000, 0x3F);
    for (int i = 0; i < 32; i++) msx_esc(&P, (uint16_t)(0x9800 + i), (uint8_t)(i < 16 ? 100 : -100));
    CK(msx_lee(&P, 0x9805) == 100 && msx_lee(&P, 0x9815) == (uint8_t)-100, "la onda se lee");
    msx_esc(&P, 0x9880, 0xFD); msx_esc(&P, 0x9881, 0x00); msx_esc(&P, 0x988A, 15); msx_esc(&P, 0x988F, 1);
    CK(P.scc.per[0] == 0xFD && P.scc.vol[0] == 15 && P.scc.activo == 1, "periodo, volumen y canales");
    msx_esc(&P, 0x9860, 7); CK(P.scc.onda[3][0] == 7 && P.scc.onda[4][0] == 7, "los canales 4 y 5 comparten onda");
    printf("%s  MSX (705): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok", checks, fails);
    return fails ? 1 : 0;
}
