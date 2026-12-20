/* SOMA_692_NEOGEO: prueba de anfitrion de la Neo Geo (ng.c con el 68000 y el Z80 de la Mega Drive) y de su sitio en Consolas.
 *   build/tests/test_ng_692 JUEGO.neo BIOS.rom
 * Los dos los genera tests/ng_rom_692.py (codigo propio: SOMA no trae ninguna BIOS). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <stdlib.h>
#include "ng.h"
#include "emu_sis.h"

int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct ng N, N2;
static uint8_t *rom, *bios; static uint32_t nrom, nbios;
static uint32_t img[NG_ANCHO * NG_ALTO];

static uint8_t *lee(const char *r, uint32_t *n)
{
    FILE *f = fopen(r, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long t = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)t); *n = (uint32_t)fread(b, 1, (size_t)t, f); fclose(f); return b;
}
static uint16_t ram16(const struct ng *n, uint32_t o) { return (uint16_t)(n->ram[o] << 8 | n->ram[o + 1]); }
static uint32_t px(const struct ng *n, int x, int y) { return n->pantalla[y * NG_ANCHO + x]; }

static void prueba_piezas(void)
{
    struct ng_neo h;
    CK(ng_neo_cabecera(rom, nrom, &h) == 0 && h.p == 0x100000 && h.s == 0x20000 && h.m == 0x10000 && h.c == 0x1000, "cabecera .neo");
    CK(!strncmp(h.nombre, "PRUEBA NEO GEO", 14) && !strcmp(h.fabricante, "SOMA") && h.anio == 2026, "nombre y fabricante: %s / %s", h.nombre, h.fabricante);
    CK(ng_neo_cabecera(rom, nrom - 1, &h) != 0, "un .neo cortado no vale");
    CK(ng_pieza_valida(NGP_BIOS, bios, nbios) && !ng_pieza_valida(NGP_BIOS, bios, nbios - 2), "la BIOS: 128 KB y su PC");
    const uint8_t *pz[NGP_N] = { 0 }; uint32_t pt[NGP_N] = { 0 };
    CK(ng_carga(&N, rom, nrom, pz, pt, 0) == -2, "sin BIOS: no");
    CK(ng_color(0x0F00) == 0xF70000 && ng_color(0x00F0) == 0x00F700 && ng_color(0x000F) == 0x0000F7 && ng_color(0x7FFF) == 0xFFFFFF, "colores %06X", ng_color(0x0F00));
    CK(ng_color(0x8000 | 0x7FFF) < 0xFFFFFF, "el bit oscuro");
    /* bytes cambiados: la BIOS y la ROM P como las da MAME */
    uint8_t *bs = malloc(nbios); for (uint32_t i = 0; i < nbios; i += 2) { bs[i] = bios[i + 1]; bs[i + 1] = bios[i]; }
    uint8_t *rs = malloc(nrom); memcpy(rs, rom, nrom); for (uint32_t i = 4096; i < 4096 + 0x100000; i += 2) { rs[i] = rom[i + 1]; rs[i + 1] = rom[i]; }
    pz[NGP_BIOS] = bs; pt[NGP_BIOS] = nbios;
    CK(ng_carga(&N2, rs, nrom, pz, pt, 0) == 0 && N2.bios_swap && N2.p_swap, "con los bytes cambiados");
    CK(ng_lee16(&N2, 4) == 0x00C0 && ng_lee16(&N2, 0xC00006) == 0x0100 && ng_lee16(&N2, 0x200) == 0x33FC, "se leen igual: %04X %04X", ng_lee16(&N2, 4), ng_lee16(&N2, 0x200));
    N2.destino = N2.pantalla;
    for (int i = 0; i < 20; i++) ng_cuadro(&N2);
    CK(ram16(&N2, 0x10) == 0x1234, "y el juego arranca igual");
    free(bs); free(rs);
}

static void prueba_juego(void)
{
    const uint8_t *pz[NGP_N] = { bios, 0, 0, 0 }; uint32_t pt[NGP_N] = { nbios, 0, 0, 0 };
    CK(ng_carga(&N, rom, nrom, pz, pt, 0) == 0, "carga");
    CK(!strcmp(N.titulo, "PRUEBA NEO GEO"), "titulo: '%s'", N.titulo);
    CK(ng_lee16(&N, 0) == 0x0010 && ng_lee16(&N, 4) == 0x00C0, "al arrancar, los vectores de la BIOS");
    N.destino = N.pantalla;
    for (int i = 0; i < 60; i++) ng_cuadro(&N);
    CK(N.vec_cart && N.fix_cart, "la BIOS paso a los vectores y a la capa fija del cartucho");
    CK(ram16(&N, 0x10) == 0x1234, "el juego corre desde la ROM P ($%04X)", ram16(&N, 0x10));
    int vbl = ram16(&N, 0), tim = ram16(&N, 2);
    CK(vbl >= 57 && vbl <= 60, "60 cuadros, IRQ1 de VBL: %d", vbl);
    CK(tim >= 56 && tim <= 60, "temporizador de linea, una IRQ2 por cuadro: %d", tim);
    CK(N.ram[0x12] == 0x43, "el Z80 respondio a la orden $42 con $43 ($%02X)", N.ram[0x12]);
    CK(N.zram[0] >= 45 && N.zram[0] <= 60, "el temporizador A del YM2610 da la INT del Z80: %d", N.zram[0]);
    CK(N.ram[0x14] == 0xFF, "mando suelto");
    {                                                                   /* SOMA_693_NEOGEO_SONIDO: el tono del SSG que pone el Z80 */
        static int16_t snd[1 << 16]; int ns = 0;
        ng_son_pon_salida(&N.son, 48000);
        for (int i = 0; i < 30; i++) { ng_cuadro(&N); ns += ng_son_saca(&N.son, snd + 2 * ns, (int)(sizeof snd / 4) - ns); }
        long e = 0; int cr = 0;
        for (int i = 1000; i < ns; i++) { e += labs(snd[2 * i]); if ((snd[2 * i] >= 0) != (snd[2 * i - 2] >= 0)) cr++; }
        double hz = cr / 2.0 / ((ns - 1000) / 48000.0);
        CK(ns > 48000 / 2 * 9 / 10 && ns < 48000 / 2 * 11 / 10, "medio segundo de sonido: %d pares", ns);
        CK(e / (ns - 1000) > 500 && hz > 950 && hz < 1050, "el tono del SSG por el Z80: %.0f Hz", hz);
    }
    N.mandos[0] = NG_DCHA | NG_A; ng_cuadro(&N); ng_cuadro(&N);
    CK(N.ram[0x14] == (uint8_t)~(8u | 16u), "derecha y A: $%02X", N.ram[0x14]);
    N.mandos[0] = 0;
    /* la imagen */
    uint32_t fondo = ng_color(0x000F), rojo = ng_color(0x0F00), verde = ng_color(0x00F0), blanco = ng_color(0x7FFF);
    CK(px(&N, 0, 0) == fondo && px(&N, 319, 223) == fondo, "fondo azul (%06X)", px(&N, 0, 0));
    CK(px(&N, 40, 64) == rojo && px(&N, 47, 71) == rojo && px(&N, 39, 64) == fondo && px(&N, 48, 64) == fondo && px(&N, 40, 72) == fondo && px(&N, 40, 63) == fondo,
       "la letra de la capa fija en x 40-47, y 64-71 (%06X %06X)", px(&N, 40, 64), px(&N, 48, 64));
    CK(px(&N, 200, 100) == verde && px(&N, 207, 115) == verde && px(&N, 208, 100) == blanco && px(&N, 215, 115) == blanco,
       "el sprite: izquierda verde, derecha blanca (%06X %06X)", px(&N, 200, 100), px(&N, 208, 100));
    CK(px(&N, 199, 100) == fondo && px(&N, 216, 100) == fondo && px(&N, 200, 99) == fondo && px(&N, 200, 116) == fondo, "y nada fuera");
    /* volteo horizontal, contraccion y encadenado, a mano en la VRAM */
    N.vram[65] = 0x0201; ng_linea(&N, 100);
    CK(px(&N, 200, 100) == blanco && px(&N, 215, 100) == verde, "volteo horizontal");
    N.vram[65] = 0x0200; N.vram[0x8001] = 0x07FF; ng_linea(&N, 100);   /* contraccion horizontal 7: 8 pixeles */
    int n = 0; for (int x = 195; x < 220; x++) if (px(&N, x, 100) != fondo) n++;
    CK(n == 8, "contraido a 8 pixeles: %d", n);
    N.vram[0x8001] = 0x0F7F; ng_linea(&N, 100 + 7); ng_linea(&N, 100 + 8);   /* vertical a la mitad: 128 lineas de 256 */
    CK(px(&N, 200, 107) == verde && px(&N, 200, 108) == fondo, "contraccion vertical a la mitad: 8 lineas");
    N.vram[0x8001] = 0x0FFF;
    N.vram[128] = 2; N.vram[129] = 0x0200; N.vram[0x8002] = 0x0FFF; N.vram[0x8202] = 0x40;   /* sprite 2 pegado al 1 */
    ng_linea(&N, 100);
    CK(px(&N, 216, 100) == verde && px(&N, 231, 100) == blanco, "encadenado: el sprite 2 a la derecha del 1");
    N.vram[0x8202] = 0;
    /* VRAM: el modulo y la lectura */
    ng_esc16(&N, 0x3C0000, 0x0100); ng_esc16(&N, 0x3C0004, 32); ng_esc16(&N, 0x3C0002, 0xAAAA); ng_esc16(&N, 0x3C0002, 0xBBBB);
    CK(N.vram[0x100] == 0xAAAA && N.vram[0x120] == 0xBBBB && ng_lee16(&N, 0x3C0004) == 32, "VRAM con modulo 32");
    ng_esc16(&N, 0x3C0000, 0x0120); CK(ng_lee16(&N, 0x3C0002) == 0xBBBB, "leer la VRAM");
    /* RAM, BIOS, SRAM bloqueada */
    ng_esc8(&N, 0xD00010, 0x55); CK(N.sram[0x10] != 0x55, "SRAM bloqueada al arrancar");
    ng_esc8(&N, 0x3A001D, 0); ng_esc8(&N, 0xD00010, 0x55); CK(N.sram[0x10] == 0x55 && N.sram_sucia, "y desbloqueada");
    ng_esc8(&N, 0x3A000F, 0); CK(N.pal_banco == 1, "banco de paletas 1");
    ng_esc8(&N, 0x3A001F, 0);
    CK(ng_lee16(&N, 0xC00000) == 0x0010 && ng_lee16(&N, 0xC20000) == 0x0010, "BIOS y su espejo");
    uint16_t lc = ng_lee16(&N, 0x3C0006); CK((lc >> 7) >= 0xF8 && (lc >> 7) <= 0x1FF, "contador de linea %X", lc >> 7);
    /* partida guardada */
    static uint8_t est[1 << 20];
    uint32_t t = ng_estado_guarda(&N, est, sizeof est);
    CK(t == ng_estado_tam() && t < 512u * 1024u, "estado de %u bytes (cabe en la region compartida)", t);
    for (int i = 0; i < 5; i++) ng_cuadro(&N);
    memcpy(img, N.pantalla, sizeof img); uint16_t v5 = ram16(&N, 0);
    CK(ng_estado_carga(&N, est, t) == 0, "carga el estado");
    N.destino = N.pantalla;
    for (int i = 0; i < 5; i++) ng_cuadro(&N);
    CK(!memcmp(img, N.pantalla, sizeof img) && ram16(&N, 0) == v5, "mismo resultado tras cargar el estado (%d %d)", ram16(&N, 0), v5);
    CK(ng_estado_carga(&N, est, t - 1) != 0, "estado corto: no");
    {   /* SOMA_917_PARTIDAS_SEGURAS: el rastreo de la 68000 (896) viene en la partida: punteros cualquiera, que se usaban */
        static uint8_t e2[1 << 20]; memcpy(e2, est, t);
        memset(e2 + 8 + offsetof(struct ng, cpu) + offsetof(struct m68k, ti), 0xFF, sizeof(uint32_t *));
        memset(e2 + 8 + offsetof(struct ng, cpu) + offsetof(struct m68k, ti_mem), 0x41, sizeof(void *));
        memset(e2 + 8 + offsetof(struct ng, cpu) + offsetof(struct m68k, ti_esc), 0x41, sizeof(void *));
        CK(ng_estado_carga(&N, e2, t) == 0 && !N.cpu.ti && !N.cpu.ti_mem && !N.cpu.ti_esc, "SOMA_917: los punteros del rastreo no vienen de la partida");
        for (int i = 0; i < 2; i++) ng_cuadro(&N);
        CK(ng_estado_carga(&N, est, t) == 0, "SOMA_917: y la buena otra vez");
    }
    est[8 + 100] ^= 0xFF; memset(est + 8 + offsetof(struct ng, linea), 0x7F, 16); (void)ng_estado_carga(&N, est, t);
    for (int i = 0; i < 3; i++) ng_cuadro(&N);
    /* MVS: Select es una moneda */
    N.mvs = 1; N.mandos[0] = NG_SELECT;
    CK(!(ng_lee8(&N, 0x320001) & 1) && (ng_lee8(&N, 0x380000) & 0x80), "MVS: moneda y el bit de recreativa");
    N.mvs = 0; CK(!(ng_lee8(&N, 0x380000) & 2), "AES: Select");
    N.mandos[0] = 0;
}

static void prueba_consolas(void)
{
    CK(emu_detecta("/roms/juego.neo", rom, 0x200, nrom) == &EMU_NG, ".neo por su cabecera");
    CK(emu_es_rom("x.NEO") && EMU_NG.trozos && EMU_NG.piezas && EMU_NG.carga_piezas, "Neo Geo a trozos y con BIOS");
    CK(strstr(EMU_NG.piezas[0], "*sp-s2.sp1") && strstr(EMU_NG.piezas[0], "neo-epo.bin"), "los nombres de la BIOS (MVS con *)");
    const struct emu_sis *s = &EMU_NG;
    void *e = calloc(1, s->tam);
    CK(s->carga(e, rom, nrom, -1, "x.neo") != 0, "sin piezas no se carga");
    const uint8_t *pz[4] = { bios, 0, 0, 0 }; uint32_t pt[4] = { nbios, 0, 0, 0 };
    CK(s->carga_piezas(e, rom, nrom, pz, pt, EMU_VARIANTE, "x.neo") == 0 && ((struct ng *)e)->mvs, "con la BIOS de MVS");
    CK(s->carga_piezas(e, rom, nrom, pz, pt, -1, "x.neo") == 0 && !((struct ng *)e)->mvs, "con la de AES");
    s->mandos(e, EB_A | EB_B | EB_C | EB_Y | EB_START | EB_ARRIBA | EB_ABAJO, 0, 0);
    CK(((struct ng *)e)->mandos[0] == (NG_A | NG_B | NG_C | NG_D | NG_START | NG_ARRIBA), "mandos: %X", ((struct ng *)e)->mandos[0]);
    for (int i = 0; i < 3; i++) s->cuadro(e, 1);
    int w, h, st; const uint32_t *p = s->imagen(e, &w, &h, &st);
    CK(p && w == 320 && h == 224 && st == 320 && s->ancho_tv(e, w) == 320, "imagen %dx%d", w, h);
    uint32_t sr; int su; uint8_t *m = s->sram(e, &sr, &su);
    CK(m && sr == 2048, "AES: la tarjeta de memoria (%u)", sr);
    CK(s->estado_tam() <= 512u * 1024u, "el estado cabe");
    CK(s->no_juega(rom, nrom) && strstr(s->no_juega(rom, nrom), "BIOS"), "dice que falta la BIOS");
    free(e);
}

/* SOMA_724_BARRAS_NEOGEO: el reloj uPD4990 del MVS, por sus registros, como lo usa la BIOS */
static void rtc_bit(struct ng *n, int d, int stb) { ng_esc8(n, 0x380051, (uint8_t)(d | (stb ? 4 : 0))); ng_esc8(n, 0x380051, (uint8_t)(d | 2 | (stb ? 4 : 0))); }
static void rtc_orden(struct ng *n, int o, const uint8_t *datos)
{
    if (datos) for (int i = 0; i < 48; i++) rtc_bit(n, (datos[i / 8] >> (i % 8)) & 1, 0);
    for (int i = 0; i < 4; i++) rtc_bit(n, (o >> i) & 1, 0);
    ng_esc8(n, 0x380051, 0); ng_esc8(n, 0x380051, 4); ng_esc8(n, 0x380051, 0);   /* STB */
}
static void rtc_lee(struct ng *n, uint8_t *t)
{
    rtc_orden(n, 3, 0);
    memset(t, 0, 6);
    for (int i = 0; i < 48; i++) { if (ng_lee8(n, 0x320001) & 0x80) t[i / 8] |= (uint8_t)(1 << (i % 8)); ng_esc8(n, 0x380051, 2); ng_esc8(n, 0x380051, 0); }
}
static void prueba_reloj(void)
{
    const uint8_t *pz[NGP_N] = { bios, 0, 0, 0 }; uint32_t pt[NGP_N] = { nbios, 0, 0, 0 };
    static struct ng R; CK(ng_carga(&R, rom, nrom, pz, pt, 1) == 0, "MVS: carga");
    ng_rtc_pon(&R, 1765454400 + 59);                                   /* jueves 11/12/2025 12:00:59 */
    uint8_t t[6]; rtc_lee(&R, t);
    CK(t[0] == 0x59 && t[1] == 0x00 && t[2] == 0x12 && t[3] == 0x11 && t[4] == 0xC4 && t[5] == 0x25,
       "la BIOS lee la hora por DATA OUT: %02X %02X %02X %02X %02X %02X", t[0], t[1], t[2], t[3], t[4], t[5]);
    for (int i = 0; i < 61; i++) ng_cuadro(&R);
    rtc_lee(&R, t);
    CK(t[0] == 0x00 && t[1] == 0x01 && t[2] == 0x12, "un segundo despues (61 cuadros): 12:01:00 (%02X:%02X:%02X)", t[2], t[1], t[0]);
    static const uint8_t PON[6] = { 0x58, 0x59, 0x23, 0x31, 0xC3, 0x99 };     /* 31/12/1999 23:59:58, miercoles */
    rtc_orden(&R, 2, PON);
    for (int i = 0; i < 120; i++) ng_cuadro(&R);
    rtc_lee(&R, t);
    CK(t[0] == 0x00 && t[1] == 0x00 && t[2] == 0x00 && t[3] == 0x01 && t[4] == 0x14 && t[5] == 0x00,
       "la BIOS la pone, y pasa al anio 2000: %02X %02X %02X %02X %02X %02X", t[0], t[1], t[2], t[3], t[4], t[5]);
    ng_rtc_pon(&R, 951782400 + 86399);                                 /* 29/2/2000 23:59:59 (bisiesto) */
    for (int i = 0; i < 60; i++) ng_cuadro(&R);
    rtc_lee(&R, t);
    CK(t[3] == 0x01 && (t[4] >> 4) == 3, "el 29 de febrero de un anio bisiesto pasa al 1 de marzo (%02X/%X)", t[3], t[4] >> 4);
    rtc_orden(&R, 0, 0);
    int cambios = 0, ant = ng_lee8(&R, 0x320001) & 0x40;
    for (int i = 0; i < 240; i++) { ng_cuadro(&R); int v = ng_lee8(&R, 0x320001) & 0x40; if (v != ant) cambios++; ant = v; }
    CK(cambios >= 7 && cambios <= 9, "TP: 1 Hz al encender (%d cambios en 4 s)", cambios);
    rtc_orden(&R, 7, 0);                                               /* 4096 Hz: medio periodo, unas 2 lineas */
    int lin = R.linea; cambios = 0; R.linea = 0; ant = ng_lee8(&R, 0x320001) & 0x40;
    for (int l = 1; l < 264; l++) { R.linea = l; int v = ng_lee8(&R, 0x320001) & 0x40; if (v != ant) cambios++; ant = v; }
    R.linea = lin;
    CK(cambios >= 120 && cambios <= 150, "TP a 4096 Hz con la orden 7 (%d cambios en un cuadro)", cambios);
    CK((ng_lee16(&R, 0x380000) >> 8) & 0x80, "MVS: el bit 7 de REG_STATUS_B");
    static struct ng A; CK(ng_carga(&A, rom, nrom, pz, pt, 0) == 0 && !((ng_lee16(&A, 0x380000) >> 8) & 0x80), "AES: sin el bit");
}

int main(int argc, char **argv)
{
    if (argc < 3) { printf("uso: test_ng_692 juego.neo bios.rom\n"); return 2; }
    rom = lee(argv[1], &nrom); bios = lee(argv[2], &nbios);
    if (!rom || !bios) { printf("no puedo leer las ROM de prueba\n"); return 2; }
    prueba_piezas();
    prueba_juego();
    prueba_consolas();
    prueba_reloj();
    printf("%s Neo Geo (692): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
