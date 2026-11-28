/* SOMA_379_NES: prueba de anfitrion del nucleo de NES (cpu6502.c + nes.c) y de su sitio en la aplicacion Consolas (emu_sis.c).
 *   build/tests/test_nes_379 ROM_PROPIA [CARPETA_DE_ROMS_DE_PRUEBA]
 * ROM_PROPIA la genera tests/nes_rom_379.py. Con la segunda ruta (la coleccion nes-test-roms, que no va en el repositorio)
 * pasa ademas las pruebas publicas de la comunidad: nestest, instr_test-v5, ppu_vbl_nmi, apu_test, mmc3_test_2 y sprite_hit. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "nes.h"
#include "cpu6502.h"
#include "emu_sis.h"

/* la de verdad esta en md_app.c (con todo el sistema); aqui basta con que ninguna ROM de NES pase por Mega Drive */
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)n; (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct nes N;
static uint8_t rom[NES_ROM_MAX + 528];
static int16_t audio[1 << 20];

static uint32_t lee_archivo(const char *r, uint8_t *b, uint32_t cap)
{
    FILE *f = fopen(r, "rb"); if (!f) return 0;
    uint32_t t = (uint32_t)fread(b, 1, cap, f); fclose(f); return t;
}
static int rojo(uint32_t c) { return (c >> 16) & 255; }
static int verde(uint32_t c) { return (c >> 8) & 255; }
static int azul(uint32_t c) { return c & 255; }

/* ---------------------------------------------------------------- una ROM de mapeador: cada banco de 8 KB lleva su numero */
static uint32_t rom_mapeador(int mapper, int prg16, int chr8, int espejo_v)
{
    memset(rom, 0, 16);
    memcpy(rom, "NES\x1A", 4); rom[4] = (uint8_t)prg16; rom[5] = (uint8_t)chr8;
    rom[6] = (uint8_t)(((mapper & 15) << 4) | (espejo_v ? 1 : 0)); rom[7] = (uint8_t)(mapper & 0xF0);
    uint8_t *p = rom + 16; uint32_t pt = (uint32_t)prg16 * 16384u;
    for (uint32_t i = 0; i < pt; i++) p[i] = 0xEA;
    for (uint32_t b = 0; b < pt / 8192u; b++) { p[b * 8192u] = (uint8_t)b; p[b * 8192u + 1] = 0xB0; }
    /* en el ultimo banco: un bucle en $FFF0 y los vectores apuntando a el */
    uint8_t *u = p + pt - 16; u[0] = 0x4C; u[1] = 0xF0; u[2] = 0xFF;
    u[10] = 0xF0; u[11] = 0xFF; u[12] = 0xF0; u[13] = 0xFF; u[14] = 0xF0; u[15] = 0xFF;
    uint8_t *c = p + pt;
    for (int b = 0; b < chr8 * 8; b++) for (int i = 0; i < 1024; i++) c[b * 1024 + i] = i ? 0x11 : (uint8_t)b;   /* bancos de 1 KB */
    return 16 + pt + (uint32_t)chr8 * 8192u;
}
static int banco_prg(uint16_t a) { return nes_lee(&N, a); }         /* el numero de banco de 8 KB que se ve en a */
static int banco_chr(uint16_t a) { return nes_ppu_lee(&N, a); }     /* el de 1 KB */

static void prueba_mapeadores(void)
{
    uint32_t t;
    /* UxROM (2): 128 KB; $8000 cambia, $C000 fija al ultimo */
    t = rom_mapeador(2, 8, 0, 1); CK(nes_carga(&N, rom, t, -1) == 0, "UxROM carga");
    CK(banco_prg(0xC000) == 14, "UxROM: $C000 es el ultimo (%d)", banco_prg(0xC000));
    nes_esc(&N, 0x8000, 5); CK(banco_prg(0x8000) == 10 && banco_prg(0xA000) == 11, "UxROM banco 5: %d", banco_prg(0x8000));
    /* CNROM (3): CHR de 32 KB en bancos de 8 */
    t = rom_mapeador(3, 2, 4, 0); CK(nes_carga(&N, rom, t, -1) == 0, "CNROM carga");
    nes_esc(&N, 0x8000, 2); CK(banco_chr(0x0000) == 16 && banco_chr(0x1C00) == 23, "CNROM CHR 2: %d %d", banco_chr(0), banco_chr(0x1C00));
    /* MMC1 (1): escritura en serie de 5 bits */
    t = rom_mapeador(1, 8, 2, 0); CK(nes_carga(&N, rom, t, -1) == 0, "MMC1 carga");
    CK(banco_prg(0xC000) == 14, "MMC1: $C000 fija al ultimo al encender (%d)", banco_prg(0xC000));
    { int v = 3; for (int i = 0; i < 5; i++) nes_esc(&N, 0xE000, (uint8_t)((v >> i) & 1)); }
    CK(banco_prg(0x8000) == 6, "MMC1 PRG 3: %d", banco_prg(0x8000));
    { int v = 0x10 | 0x0C | 0x02; for (int i = 0; i < 5; i++) nes_esc(&N, 0x8000, (uint8_t)((v >> i) & 1)); }   /* CHR de 4 KB, espejo vertical */
    { int v = 3; for (int i = 0; i < 5; i++) nes_esc(&N, 0xC000, (uint8_t)((v >> i) & 1)); }                     /* CHR 1 = banco 3 de 4 KB */
    CK(banco_chr(0x1000) == 12, "MMC1 CHR1 de 4 KB: %d", banco_chr(0x1000));
    CK(N.espejo == 1, "MMC1 espejo vertical: %d", N.espejo);
    nes_esc(&N, 0x8000, 0x80); CK(banco_prg(0xC000) == 14, "MMC1: el reinicio fija el ultimo banco");
    /* MMC3 (4): bancos de 8 KB y de 1-2 KB, y el modo cambiado */
    t = rom_mapeador(4, 16, 8, 0); CK(nes_carga(&N, rom, t, -1) == 0, "MMC3 carga");
    CK(banco_prg(0xE000) == 31 && banco_prg(0xC000) == 30, "MMC3 fijos: %d %d", banco_prg(0xC000), banco_prg(0xE000));
    nes_esc(&N, 0x8000, 6); nes_esc(&N, 0x8001, 9); nes_esc(&N, 0x8000, 7); nes_esc(&N, 0x8001, 12);
    CK(banco_prg(0x8000) == 9 && banco_prg(0xA000) == 12, "MMC3 R6/R7: %d %d", banco_prg(0x8000), banco_prg(0xA000));
    nes_esc(&N, 0x8000, 0x46); CK(banco_prg(0xC000) == 9 && banco_prg(0x8000) == 30, "MMC3 modo PRG 1: %d %d", banco_prg(0x8000), banco_prg(0xC000));
    nes_esc(&N, 0x8000, 0); nes_esc(&N, 0x8001, 10); nes_esc(&N, 0x8000, 2); nes_esc(&N, 0x8001, 33);
    CK(banco_chr(0x0000) == 10 && banco_chr(0x0400) == 11 && banco_chr(0x1000) == 33, "MMC3 CHR: %d %d %d", banco_chr(0), banco_chr(0x400), banco_chr(0x1000));
    nes_esc(&N, 0xA000, 1); CK(N.espejo == 0, "MMC3 espejo horizontal: %d", N.espejo);
    /* la interrupcion por lineas: fondo en $0000, sprites en $1000, contador a 20 */
    nes_esc(&N, 0x8000, 0);
    while (!(N.ppu.linea == 261 && N.ppu.punto > 300)) nes_paso(&N);
    nes_esc(&N, 0xC000, 20); nes_esc(&N, 0xC001, 0); nes_esc(&N, 0xE000, 0); nes_esc(&N, 0xE001, 0);
    nes_esc(&N, 0x2000, 0x08); nes_esc(&N, 0x2001, 0x18);
    int lin = -1; for (int i = 0; i < 40000 && lin < 0; i++) { nes_paso(&N); if (N.m3_irq) lin = N.ppu.linea; }
    CK(lin == 20, "MMC3: la IRQ llega en la linea 20 (llega en %d)", lin);
    nes_esc(&N, 0xE000, 0); CK(!N.m3_irq, "MMC3: $E000 la apaga");
    /* AxROM (7): 32 KB y una sola pantalla */
    t = rom_mapeador(7, 8, 0, 0); CK(nes_carga(&N, rom, t, -1) == 0, "AxROM carga");
    nes_esc(&N, 0x8000, 0x12); CK(banco_prg(0x8000) == 8 && banco_prg(0xE000) == 11 && N.espejo == 3, "AxROM 2 + pantalla B: %d %d", banco_prg(0x8000), N.espejo);
    /* Color Dreams (11), GxROM (66), Camerica (71) */
    t = rom_mapeador(11, 8, 4, 0); CK(nes_carga(&N, rom, t, -1) == 0, "Color Dreams carga");
    nes_esc(&N, 0x8000, 0x31); CK(banco_prg(0x8000) == 4 && banco_chr(0) == 24, "Color Dreams: %d %d", banco_prg(0x8000), banco_chr(0));
    t = rom_mapeador(66, 8, 4, 0); CK(nes_carga(&N, rom, t, -1) == 0, "GxROM carga");
    nes_esc(&N, 0x8000, 0x23); CK(banco_prg(0x8000) == 8 && banco_chr(0) == 24, "GxROM: %d %d", banco_prg(0x8000), banco_chr(0));
    t = rom_mapeador(71, 8, 0, 0); CK(nes_carga(&N, rom, t, -1) == 0, "Camerica carga");
    nes_esc(&N, 0xC000, 3); CK(banco_prg(0x8000) == 6 && banco_prg(0xC000) == 14, "Camerica: %d %d", banco_prg(0x8000), banco_prg(0xC000));
    /* lo que no sabe */
    t = rom_mapeador(5, 8, 2, 0); CK(nes_carga(&N, rom, t, -1) == -2, "MMC5 no se puede jugar (-2)");
    memcpy(rom, "NOP\x1A", 4); CK(nes_carga(&N, rom, t, -1) == -1, "sin cabecera iNES no carga");
}

/* ---------------------------------------------------------------- la ROM propia */
static void prueba_rom(const char *ruta)
{
    uint32_t t = lee_archivo(ruta, rom, sizeof rom);
    CK(t == 16 + 32768, "la ROM propia (%u bytes)", t);
    if (t != 16 + 32768) return;
    int m; uint32_t pt, ct;
    CK(nes_cabecera(rom, t, &m, &pt, &ct) == 1 && m == 0 && pt == 32768 && ct == 0, "cabecera: mapeador %d, PRG %u, CHR %u", m, pt, ct);
    CK(nes_carga(&N, rom, t, -1) == 0, "carga");
    CK(!N.pal && N.bateria && N.chr_es_ram, "NTSC, con pila y CHR en RAM");
    nes_pon_salida(&N, 48000);
    N.destino = N.pantalla;
    uint64_t c0 = 0;
    for (int i = 0; i < 20; i++) { if (i == 10) c0 = N.cpu.ciclos; nes_cuadro(&N); nes_saca(&N, audio, 4096); }
    double cpc = (double)(N.cpu.ciclos - c0) / 10.0;
    /* la copia de la OAM de cada NMI ($4014) para la CPU 513 o 514 ciclos que no son de instrucciones */
    CK(fabs(cpc + 513.5 - 29780.5) < 4, "NTSC: %.1f ciclos de CPU por cuadro (29780,5 menos la copia de la OAM)", cpc);
    CK(N.ram[0x10] >= 15 && N.ram[0x10] <= 20, "las NMI cuentan los cuadros: %d", N.ram[0x10]);
    CK(nes_lee(&N, 0x6000) == 0xA5 && nes_lee(&N, 0x6001) == 0x5A && N.prg_ram_sucia, "RAM del cartucho escrita");
    CK(N.ram[0x12] >= 10, "impacto del sprite 0 en cada cuadro: %d", N.ram[0x12]);
    /* la imagen: fondo negro, bloque blanco en (128..131, 120..127), sprite rojo desde x=132 */
    uint32_t neg = N.pantalla[10 * 256 + 10], bla = N.pantalla[124 * 256 + 129], roj = N.pantalla[124 * 256 + 134];
    CK(rojo(neg) < 40 && verde(neg) < 40 && azul(neg) < 40, "fondo negro: %06X", neg);
    CK(rojo(bla) > 200 && verde(bla) > 200 && azul(bla) > 200, "bloque blanco: %06X", bla);
    CK(rojo(roj) > 120 && verde(roj) < 80 && azul(roj) < 80, "sprite rojo: %06X", roj);
    CK(N.pantalla[124 * 256 + 140] == neg && N.pantalla[119 * 256 + 134] == neg && N.pantalla[128 * 256 + 134] == neg, "el sprite mide 8x8 y esta una linea por debajo de su Y");
    /* el mando */
    N.botones[0] = NES_A | NES_START | NES_IZQ;
    for (int i = 0; i < 3; i++) { nes_cuadro(&N); nes_saca(&N, audio, 4096); }
    CK(N.ram[0x11] == 0x92 && nes_lee(&N, 0x6002) == 0x92, "mando A+Start+Izquierda = 92: %02X", N.ram[0x11]);
    N.botones[0] = 0;
    /* el sonido: un La de 440 Hz en el primer pulso */
    int n = 0;
    for (int i = 0; i < 60; i++) { nes_cuadro(&N); n += nes_saca(&N, audio + n * 2, 8192); }
    CK(n > 47000 && n < 49000, "48000 marcos por segundo de sonido: %d", n);
    double media = 0; for (int i = 0; i < n; i++) media += audio[i * 2]; media /= n;
    int cruces = 0, pico = 0; for (int i = 1; i < n; i++) { if ((audio[i * 2 - 2] - media < 0) != (audio[i * 2] - media < 0)) cruces++; int a = abs(audio[i * 2]); if (a > pico) pico = a; }
    double hz = cruces / 2.0 * 48000.0 / n;
    CK(fabs(hz - 440.4) < 6, "tono de 440 Hz: %.1f Hz", hz);
    CK(pico > 2000 && pico < 32767, "volumen razonable: %d", pico);
    CK(audio[0] == audio[1], "mono en los dos canales");
    /* partidas guardadas: guardar, seguir, volver y que salga lo mismo */
    static uint8_t est[1 << 16], est2[1 << 16];
    uint32_t et = nes_estado_guarda(&N, est, sizeof est);
    CK(et == nes_estado_tam() && et > 20000 && et < 40000, "tamano del estado: %u", et);
    int cuenta = N.ram[0x10];
    static uint32_t img[256 * 240];
    for (int i = 0; i < 5; i++) { nes_cuadro(&N); nes_saca(&N, audio, 4096); }
    memcpy(img, N.pantalla, sizeof img); uint64_t ciclos = N.cpu.ciclos;
    CK(nes_estado_carga(&N, est, et) == 0 && N.ram[0x10] == cuenta, "cargar devuelve el contador: %d", N.ram[0x10]);
    for (int i = 0; i < 5; i++) { nes_cuadro(&N); nes_saca(&N, audio, 4096); }
    CK(!memcmp(img, N.pantalla, sizeof img) && N.cpu.ciclos == ciclos, "tras cargar, los mismos cuadros");
    CK(nes_estado_guarda(&N, est2, sizeof est2) == et, "guardar otra vez");
    est[0] ^= 1; CK(nes_estado_carga(&N, est, et) != 0, "un estado roto no se carga"); est[0] ^= 1;
    CK(nes_estado_carga(&N, est, et - 1) != 0, "uno corto tampoco");
    /* enfasis del rojo ($2001 bit 5): el blanco pierde verde y azul */
    nes_esc(&N, 0x2001, 0x3E); nes_cuadro(&N); nes_saca(&N, audio, 4096);
    { uint32_t c = N.pantalla[124 * 256 + 129]; CK(rojo(c) > 200 && verde(c) < rojo(c) * 85 / 100 && azul(c) < rojo(c) * 85 / 100, "enfasis del rojo: %06X", c); }
    nes_esc(&N, 0x2001, 0x1F); nes_cuadro(&N);
    { uint32_t c = N.pantalla[124 * 256 + 134]; CK(rojo(c) == verde(c) && verde(c) == azul(c), "modo gris: %06X", c); }
    /* PAL */
    CK(nes_carga(&N, rom, t, 2) == 0 && N.pal, "PAL a la fuerza");
    for (int i = 0; i < 20; i++) { if (i == 10) c0 = N.cpu.ciclos; nes_cuadro(&N); }
    cpc = (double)(N.cpu.ciclos - c0) / 10.0;
    CK(fabs(cpc + 513.5 - 33247.5) < 4, "PAL: %.1f ciclos por cuadro (33247,5)", cpc);
    /* el sitio en Consolas */
    CK(emu_detecta("/roms/juego.nes", rom, 0x200, t) == &EMU_NES, "Consolas reconoce .nes");
    CK(emu_detecta("/roms/sin_extension.bin", rom, 0x200, t) == &EMU_NES, "y la cabecera iNES aunque se llame .bin");
    CK(emu_es_rom("x/Juego.NES") && strstr(emu_extensiones(), ".nes"), "extension .nes");
    static uint8_t e[sizeof(struct nes)];
    CK(EMU_NES.tam == sizeof(struct nes) && EMU_NES.carga(e, rom, t, -1, "x.nes") == 0, "carga por la aplicacion");
    struct nes *en = (struct nes *)e;
    EMU_NES.mandos(e, EB_ARRIBA | EB_ABAJO | EB_B | EB_C | EB_START | EB_MODO, EB_DCHA | EB_A, 0);
    CK(en->botones[0] == (NES_ARRIBA | NES_B | NES_A | NES_START | NES_SELECT) && en->botones[1] == (NES_DCHA | NES_B), "mandos: %02X %02X", en->botones[0], en->botones[1]);
    for (int i = 0; i < 4; i++) EMU_NES.cuadro(e, 1);
    int w, h, st; const uint32_t *im = EMU_NES.imagen(e, &w, &h, &st);
    CK(w == 256 && h == 224 && st == 256 && im == en->pantalla + 8 * 256, "imagen de 256x224 (sin las 8 lineas de arriba y abajo)");
    uint32_t sr; int sucia; CK(EMU_NES.sram(e, &sr, &sucia) == en->prg_ram && sr == 8192 && sucia, "memoria del cartucho con pila: 8 KB");
    CK(!strcmp(EMU_NES.carpeta, "/nes") && !strcmp(EMU_NES.region_txt(e), "NTSC, 60 Hz"), "carpeta y region");
}

/* ---------------------------------------------------------------- las pruebas publicas (si estan) */
static uint32_t carga_r(const char *dir, const char *nom)
{
    char r[600]; snprintf(r, sizeof r, "%s/%s", dir, nom);
    uint32_t t = lee_archivo(r, rom, sizeof rom);
    if (!t) { printf("   (no esta %s: se salta)\n", nom); return 0; }
    if (nes_carga(&N, rom, t, -1)) { CK(0, "%s no carga", nom); return 0; }
    nes_pon_salida(&N, 48000);
    return t;
}
static void blargg(const char *dir, const char *nom, int max_cuadros)
{
    if (!carga_r(dir, nom)) return;
    int fin = 0;
    for (int i = 0; i < max_cuadros && !fin; i++) {
        nes_cuadro(&N); nes_saca(&N, audio, 8192);
        if (i > 5 && N.prg_ram[1] == 0xDE && N.prg_ram[2] == 0xB0 && N.prg_ram[3] == 0x61 && N.prg_ram[0] < 0x80) fin = 1;
        if (i > 5 && N.prg_ram[0] == 0x81 && i % 30 == 0) { nes_reinicia(&N); }   /* "pulsa reset" */
    }
    CK(fin && N.prg_ram[0] == 0, "%s: %s%s", nom, fin ? "" : "(sin terminar) ", (const char *)N.prg_ram + 4);
}
static void viejas(const char *dir, const char *nom, uint16_t dir_res)
{
    if (!carga_r(dir, nom)) return;
    for (int i = 0; i < 400; i++) nes_cuadro(&N);
    CK(N.ram[dir_res] == 1, "%s: resultado %d", nom, N.ram[dir_res]);
}
static void publicas(const char *dir)
{
    printf("   pruebas publicas en %s\n", dir);
    /* nestest en modo automatico: empieza en $C000 y deja los errores en $02 y $03 */
    if (carga_r(dir, "other/nestest.nes")) {
        N.cpu.pc = 0xC000; N.cpu.s = 0xFD; N.cpu.p = 0x24;
        for (int i = 0; i < 9000 && N.cpu.pc != 0xC66E; i++) nes_paso(&N);
        CK(N.cpu.pc == 0xC66E && N.ram[2] == 0 && N.ram[3] == 0, "nestest: errores %02X %02X", N.ram[2], N.ram[3]);
    }
    blargg(dir, "instr_test-v5/official_only.nes", 6000);
    blargg(dir, "instr_test-v5/all_instrs.nes", 8000);
    blargg(dir, "instr_timing/instr_timing.nes", 3000);
    static const char *const V[] = { "01-vbl_basics", "02-vbl_set_time", "03-vbl_clear_time", "04-nmi_control", "05-nmi_timing", "06-suppression", "08-nmi_off_timing", "09-even_odd_frames", 0 };
    for (int i = 0; V[i]; i++) { char r[80]; snprintf(r, sizeof r, "ppu_vbl_nmi/rom_singles/%s.nes", V[i]); blargg(dir, r, 3000); }
    static const char *const A[] = { "1-len_ctr", "2-len_table", "3-irq_flag", "7-dmc_basics", "8-dmc_rates", 0 };
    for (int i = 0; A[i]; i++) { char r[80]; snprintf(r, sizeof r, "apu_test/rom_singles/%s.nes", A[i]); blargg(dir, r, 3000); }
    static const char *const M[] = { "1-clocking", "2-details", "5-MMC3", 0 };
    for (int i = 0; M[i]; i++) { char r[80]; snprintf(r, sizeof r, "mmc3_test_2/rom_singles/%s.nes", M[i]); blargg(dir, r, 3000); }
    static const char *const S[] = { "01.basics", "02.alignment", "03.corners", "04.flip", "05.left_clip", "06.right_edge", "07.screen_bottom",
                                     "08.double_height", "09.timing_basics", "10.timing_order", "11.edge_timing", 0 };
    for (int i = 0; S[i]; i++) { char r[80]; snprintf(r, sizeof r, "sprite_hit_tests_2005.10.05/%s.nes", S[i]); viejas(dir, r, 0xF8); }
    static const char *const P[] = { "palette_ram", "sprite_ram", "vbl_clear_time", "vram_access", 0 };
    for (int i = 0; P[i]; i++) { char r[80]; snprintf(r, sizeof r, "blargg_ppu_tests_2005.09.15b/%s.nes", P[i]); viejas(dir, r, 0xF0); }
}

int main(int argc, char **argv)
{
    if (argc < 2) { printf("uso: test_nes_379 rom_propia.nes [carpeta nes-test-roms]\n"); return 2; }
    prueba_mapeadores();
    prueba_rom(argv[1]);
    if (argc > 2) publicas(argv[2]);
    printf("%s NES (379): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
