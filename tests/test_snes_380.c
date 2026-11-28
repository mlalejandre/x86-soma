/* SOMA_380_SNES: prueba de anfitrion de la Super Nintendo (cpu65816.c, spc700.c, snes.c, snes_ppu.c, snes_apu.c) y de su
 * sitio en la aplicacion Consolas (emu_sis.c).
 *   build/tests/test_snes_380 ROM_PROPIA [--sst65 CARPETA] [--sstspc CARPETA]
 * ROM_PROPIA la genera tests/snes_rom_380.py. Con --sst65 / --sstspc (las pruebas de SingleStepTests convertidas con
 * tools/sst_convierte.py, que no van en el repositorio) comprueba ademas cada instruccion de las dos CPU: estado final,
 * memoria y numero de ciclos (y en el SPC700, la secuencia exacta de accesos al bus). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <dirent.h>
#include "snes.h"
#include "emu_sis.h"

int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct snes S;
static uint8_t rom[SNES_ROM_MAX + 512];
static int16_t audio[1 << 20];

static int rojo(uint32_t c) { return (c >> 16) & 255; }
static int verde(uint32_t c) { return (c >> 8) & 255; }
static int azul(uint32_t c) { return c & 255; }
static void cuadros(int n) { for (int i = 0; i < n; i++) { snes_cuadro(&S); snes_saca(&S, audio, 8192); } }

static void prueba_rom(const char *ruta)
{
    FILE *f = fopen(ruta, "rb"); if (!f) { CK(0, "no esta %s", ruta); return; }
    uint32_t t = (uint32_t)fread(rom, 1, sizeof rom, f); fclose(f);
    int mapa; uint32_t ini; const char *chip;
    CK(snes_cabecera(rom, t, &mapa, &ini, &chip) == 1 && mapa == 0 && ini == 0 && !chip, "cabecera LoROM sin chip");
    CK(snes_carga(&S, rom, t, -1) == 0, "carga");
    CK(!strcmp(S.titulo, "SOMA PRUEBA SNES") && !S.region_pal && S.sram_tam == 2048, "titulo, NTSC y 2 KB de memoria: '%s'", S.titulo);
    snes_pon_salida(&S, 48000);
    S.destino = S.pantalla;
    cuadros(30);
    CK((S.wram[0x20] | (S.wram[0x21] << 8)) == 143, "13 x 11 = %d", S.wram[0x20] | (S.wram[0x21] << 8));
    CK((S.wram[0x22] | (S.wram[0x23] << 8)) == 142 && (S.wram[0x24] | (S.wram[0x25] << 8)) == 6, "1000 / 7 = %d resto %d", S.wram[0x22] | (S.wram[0x23] << 8), S.wram[0x24] | (S.wram[0x25] << 8));
    CK(S.sram[0] == 0xA5 && S.sram[1] == 0x5A && S.sram_sucia, "memoria del cartucho en $70:0000");
    CK(S.apu.puerto_out[0] == 0x5A, "el programa del SPC700 se subio por la ROM de arranque y corre: %02X", S.apu.puerto_out[0]);
    int n0 = S.wram[0x10];
    uint64_t m0 = S.maestro;
    cuadros(60);
    int nmis = (uint8_t)(S.wram[0x10] - n0);
    CK(nmis == 60, "60 NMI en 60 cuadros: %d", nmis);
    CK(llabs((long long)(S.maestro - m0) - 60ll * 1364 * 262) < 100, "ciclos maestros por cuadro NTSC: %llu", (unsigned long long)((S.maestro - m0) / 60));
    CK(abs((int)S.wram[0x30] - (int)S.wram[0x10]) <= 1, "una IRQ de linea por cuadro: %d IRQ, %d NMI", S.wram[0x30], S.wram[0x10]);
    /* la imagen */
    CK(snes_ancho(&S) == 256 && snes_alto(&S) == 224, "256x224");
    uint32_t arriba = S.pantalla[10 * SNES_ANCHO + 10], abajo = S.pantalla[150 * SNES_ANCHO + 10], bla = S.pantalla[122 * SNES_ANCHO + 129], roj = S.pantalla[122 * SNES_ANCHO + 135];
    CK(rojo(arriba) < 10 && verde(arriba) < 10 && azul(arriba) < 10, "arriba el fondo negro: %06X", arriba);
    CK(rojo(abajo) < 10 && verde(abajo) < 10 && azul(abajo) > 240, "abajo azul (HDMA al color fijo y suma sobre el fondo): %06X", abajo);
    { int fila = -1; for (int y = 40; y < 90; y++) if (azul(S.pantalla[y * SNES_ANCHO + 10]) > 200) { fila = y; break; } CK(fila == 64, "el azul empieza en la fila 64: %d", fila); }
    CK(rojo(bla) > 240 && verde(bla) > 240 && azul(bla) > 240, "bloque de fondo blanco: %06X", bla);
    CK(rojo(roj) > 240 && verde(roj) < 10 && azul(roj) < 10, "sprite rojo encima: %06X", roj);
    CK(S.pantalla[118 * SNES_ANCHO + 129] == abajo && S.pantalla[119 * SNES_ANCHO + 129] == bla && S.pantalla[126 * SNES_ANCHO + 129] == bla && S.pantalla[127 * SNES_ANCHO + 129] == abajo, "el bloque ocupa las filas 119 a 126");
    CK(S.pantalla[122 * SNES_ANCHO + 131] == bla && S.pantalla[122 * SNES_ANCHO + 132] == roj && S.pantalla[122 * SNES_ANCHO + 139] == roj && S.pantalla[122 * SNES_ANCHO + 140] == abajo, "el sprite va de x=132 a 139");
    /* el mando por la lectura automatica */
    S.botones[0] = SN_A | SN_START | SN_IZQ;
    cuadros(3);
    CK(S.wram[0x12] == 0x80 && S.wram[0x13] == 0x12, "mando A + Start + izquierda: %02X%02X", S.wram[0x13], S.wram[0x12]);
    S.botones[0] = 0;
    /* el APU: el temporizador 0 (62,5 Hz) y la onda cuadrada de 500 Hz */
    int c0 = S.wram[0x40];
    int n = 0;
    for (int i = 0; i < 60; i++) { snes_cuadro(&S); n += snes_saca(&S, audio + n * 2, 8192); }
    int cuenta = (uint8_t)(S.wram[0x40] - c0);
    CK(cuenta >= 60 && cuenta <= 65, "temporizador 0 del SPC700: %d cuentas en 60 cuadros (62,5 Hz)", cuenta);
    CK(n > 47500 && n < 48500, "48000 marcos por segundo: %d", n);
    double media = 0; for (int i = 0; i < n; i++) media += audio[i * 2]; media /= n;
    int cruces = 0, pico = 0;
    for (int i = 1; i < n; i++) { if ((audio[i * 2 - 2] - media < 0) != (audio[i * 2] - media < 0)) cruces++; int a = abs(audio[i * 2]); if (a > pico) pico = a; }
    double hz = cruces / 2.0 * 48000.0 / n;
    CK(fabs(hz - 500) < 8, "tono de 500 Hz del DSP: %.1f Hz", hz);
    CK(pico > 8000 && pico < 32767, "volumen: %d", pico);
    /* partidas guardadas */
    static uint8_t est[1 << 20];
    uint32_t et = snes_estado_guarda(&S, est, sizeof est);
    CK(et == snes_estado_tam() && et > 300000 && et < 700000, "tamano del estado: %u", et);
    int cnt = S.wram[0x10];
    static uint32_t img[SNES_ANCHO * 224];
    cuadros(5);
    memcpy(img, S.pantalla, sizeof img); uint64_t m1 = S.maestro; uint8_t p1 = S.apu.puerto_out[1];
    CK(snes_estado_carga(&S, est, et) == 0 && S.wram[0x10] == cnt, "cargar devuelve el contador");
    cuadros(5);
    CK(!memcmp(img, S.pantalla, sizeof img) && S.maestro == m1 && S.apu.puerto_out[1] == p1, "tras cargar, los mismos cuadros y el mismo APU");
    est[0] ^= 1; CK(snes_estado_carga(&S, est, et) != 0, "un estado roto no se carga"); est[0] ^= 1;
    /* PAL */
    CK(snes_carga(&S, rom, t, 2) == 0 && S.region_pal, "PAL a la fuerza");
    cuadros(5); m0 = S.maestro; cuadros(10);
    CK(llabs((long long)(S.maestro - m0) - 10ll * 1364 * 312) < 100, "ciclos por cuadro PAL: %llu", (unsigned long long)((S.maestro - m0) / 10));
    /* lo que no sabe */
    { static uint8_t r2[0x10000]; memcpy(r2, rom, 0x8000); r2[0x7FD6] = 0x13; const char *c2 = 0;
      snes_cabecera(r2, 0x8000, 0, 0, &c2); CK(c2 && !strcmp(c2, "Super FX"), "detecta el Super FX: %s", c2 ? c2 : "-");
      CK(snes_carga(&S, r2, 0x8000, -1) == -2, "y no lo carga (-2)");
      memset(r2, 0, sizeof r2); CK(snes_carga(&S, r2, 0x10000, -1) == -1, "sin cabecera no carga"); }
    /* HiROM con cabecera de copiadora */
    { static uint8_t r3[0x10000 + 512]; memset(r3, 0, sizeof r3); memcpy(r3 + 512 + 0x8000, rom, 0x8000);
      uint8_t *h = r3 + 512 + 0xFFC0; h[0x15] = 0x21;
      uint16_t sum = 0; h[0x1C] = 0xFF; h[0x1D] = 0xFF; h[0x1E] = 0; h[0x1F] = 0; for (int i = 0; i < 0x10000; i++) sum = (uint16_t)(sum + r3[512 + i]);
      h[0x1C] = (uint8_t)~sum; h[0x1D] = (uint8_t)(~sum >> 8); h[0x1E] = (uint8_t)sum; h[0x1F] = (uint8_t)(sum >> 8);
      int mp; uint32_t in; CK(snes_cabecera(r3, sizeof r3, &mp, &in, 0) && mp == 1 && in == 512, "HiROM con 512 bytes de copiadora: mapa %d, inicio %u", mp, in); }
    /* el sitio en Consolas */
    CK(snes_carga(&S, rom, t, -1) == 0, "carga otra vez");
    CK(emu_detecta("/roms/juego.sfc", rom, 0x200, t) == &EMU_SNES && emu_detecta("/roms/juego.smc", rom, 0x200, t) == &EMU_SNES, "Consolas reconoce .sfc y .smc");
    CK(emu_es_rom("x/Juego.SFC") && strstr(emu_extensiones(), ".sfc"), "extension .sfc");
    static uint8_t e[sizeof(struct snes)];
    CK(EMU_SNES.tam == sizeof(struct snes) && EMU_SNES.carga(e, rom, t, -1, "x.sfc") == 0, "carga por la aplicacion");
    struct snes *es = (struct snes *)e;
    EMU_SNES.mandos(e, EB_ARRIBA | EB_B | EB_C | EB_A | EB_Y | EB_X | EB_Z | EB_START | EB_MODO, EB_DCHA, 0);
    CK(es->botones[0] == (SN_ARRIBA | SN_B | SN_A | SN_Y | SN_X | SN_L | SN_R | SN_START | SN_SELECT) && es->botones[1] == SN_DCHA, "mandos: %04X %04X", es->botones[0], es->botones[1]);
    for (int i = 0; i < 4; i++) EMU_SNES.cuadro(e, 1);
    int w, h, st; const uint32_t *im = EMU_SNES.imagen(e, &w, &h, &st);
    CK(w == 256 && h == 224 && st == SNES_ANCHO && im == es->pantalla, "imagen de 256x224");
    uint32_t sr; int sucia; CK(EMU_SNES.sram(e, &sr, &sucia) == es->sram && sr == 2048, "memoria del cartucho: 2 KB");
    CK(!strcmp(EMU_SNES.carpeta, "/snes") && !strcmp(EMU_SNES.region_txt(e), "NTSC, 60 Hz"), "carpeta y region");
}

/* ---------------------------------------------------------------- SingleStepTests */
static uint8_t *g_mem; static int g_ciclos, g_nseq; static uint32_t g_toc[1 << 16]; static int g_nt;
static uint32_t g_sa[64]; static uint8_t g_st[64];
static void anota(uint32_t a, int t) { if (g_nseq < 64) { g_sa[g_nseq] = a; g_st[g_nseq] = (uint8_t)t; } g_nseq++; }
static uint8_t m_lee(void *c, uint32_t a) { (void)c; g_ciclos++; return g_mem[a]; }
static void m_esc(void *c, uint32_t a, uint8_t v) { (void)c; g_ciclos++; g_mem[a] = v; if (g_nt < (int)(sizeof g_toc / 4)) g_toc[g_nt++] = a; }
static void m_io(void *c) { (void)c; g_ciclos++; }
static uint8_t s_lee(void *c, uint16_t a) { (void)c; anota(a, 0); return g_mem[a]; }
static void s_esc(void *c, uint16_t a, uint8_t v) { (void)c; anota(a, 1); g_mem[a] = v; }
static void s_io(void *c) { (void)c; anota(0xFFFFFFFF, 2); }
struct R { uint16_t pc, s, p, a, x, y, db, d, pb, e; };

static int lee_prueba(FILE *f, struct R *ini, struct R *fin, uint32_t *ia, uint8_t *iv, uint32_t *ni, uint32_t *fa, uint8_t *fv, uint32_t *nf, uint32_t *ca, uint8_t *ct, uint32_t *nc)
{
    if (fread(ini, 20, 1, f) != 1 || fread(ni, 4, 1, f) != 1 || *ni > 4096) return 0;
    for (uint32_t k = 0; k < *ni; k++) if (fread(&ia[k], 4, 1, f) != 1 || fread(&iv[k], 1, 1, f) != 1) return 0;
    if (fread(fin, 20, 1, f) != 1 || fread(nf, 4, 1, f) != 1 || *nf > 4096) return 0;
    for (uint32_t k = 0; k < *nf; k++) if (fread(&fa[k], 4, 1, f) != 1 || fread(&fv[k], 1, 1, f) != 1) return 0;
    if (fread(nc, 4, 1, f) != 1) return 0;
    for (uint32_t k = 0; k < *nc; k++) { uint32_t a; uint8_t t; if (fread(&a, 4, 1, f) != 1 || fread(&t, 1, 1, f) != 1) return 0; if (k < 64) { ca[k] = a; ct[k] = t; } }
    return 1;
}
static void sst(const char *dir, int es65)
{
    DIR *d = opendir(dir); if (!d) { CK(0, "no esta la carpeta %s", dir); return; }
    if (!g_mem) g_mem = calloc(1, 1 << 24);
    struct dirent *de; long pruebas = 0, malas = 0, mal_ciclos = 0, mal_seq = 0; int archivos = 0;
    static uint32_t ia[4096], fa[4096], ca[64]; static uint8_t iv[4096], fv[4096], ct[64];
    while ((de = readdir(d))) {
        size_t l = strlen(de->d_name); if (l < 5 || strcmp(de->d_name + l - 4, ".bin")) continue;
        char r[1024]; snprintf(r, sizeof r, "%s/%s", dir, de->d_name);
        FILE *f = fopen(r, "rb"); if (!f) continue; uint32_t n; if (fread(&n, 4, 1, f) != 1) { fclose(f); continue; }
        archivos++;
        for (uint32_t t = 0; t < n; t++) {
            struct R ini, fin; uint32_t ni, nf, nc;
            if (!lee_prueba(f, &ini, &fin, ia, iv, &ni, fa, fv, &nf, ca, ct, &nc)) break;
            for (uint32_t k = 0; k < ni; k++) g_mem[ia[k]] = iv[k];
            int ok;
            if (es65) {
                struct c65816 c; memset(&c, 0, sizeof c);
                c.pc = ini.pc; c.s = ini.s; c.p = (uint8_t)ini.p; c.a = ini.a; c.x = ini.x; c.y = ini.y; c.db = (uint8_t)ini.db; c.d = ini.d; c.pb = (uint8_t)ini.pb; c.e = (uint8_t)ini.e;
                if (c.e) c.s = (uint16_t)(0x100 | (c.s & 0xFF));
                c.lee = m_lee; c.esc = m_esc; c.io = m_io; g_nt = 0; g_ciclos = 0;
                uint8_t op = g_mem[((uint32_t)c.pb << 16) | c.pc]; uint16_t pc0 = c.pc;
                c65816_paso(&c);
                if (op == 0x44 || op == 0x54) for (int g = 0; g < 70000 && c.pc == pc0; g++) c65816_paso(&c);   /* MVN/MVP: el bloque entero */
                if (op == 0xCB || op == 0xDB) g_ciclos++;                                                      /* WAI/STP: el ciclo parado */
                ok = c.pc == fin.pc && c.s == fin.s && c.p == fin.p && c.a == fin.a && c.x == fin.x && c.y == fin.y && c.db == fin.db && c.d == fin.d && c.pb == fin.pb && c.e == fin.e;
                for (uint32_t k = 0; k < nf && ok; k++) if (g_mem[fa[k]] != fv[k]) ok = 0;
                if (!ok) malas++; else if ((uint32_t)g_ciclos != nc) mal_ciclos++;
                for (int k = 0; k < g_nt; k++) g_mem[g_toc[k]] = 0;
            } else {
                struct spc700 c; memset(&c, 0, sizeof c);
                c.pc = ini.pc; c.sp = (uint8_t)ini.s; c.psw = (uint8_t)ini.p; c.a = (uint8_t)ini.a; c.x = (uint8_t)ini.x; c.y = (uint8_t)ini.y;
                c.lee = s_lee; c.esc = s_esc; c.io = s_io; g_nseq = 0;
                uint8_t op = g_mem[c.pc];
                spc700_paso(&c);
                if (op == 0xEF || op == 0xFF) { spc700_paso(&c); spc700_paso(&c); g_nseq = (int)nc; }
                ok = c.pc == fin.pc && c.sp == fin.s && c.psw == fin.p && c.a == fin.a && c.x == fin.x && c.y == fin.y;
                for (uint32_t k = 0; k < nf && ok; k++) if (g_mem[fa[k]] != fv[k]) ok = 0;
                if (!ok) malas++;
                else if ((uint32_t)g_nseq != nc) mal_ciclos++;
                else if (op != 0xEF && op != 0xFF) {
                    for (uint32_t k = 0; k < nc && k < 64; k++)
                        if (ct[k] == 2 ? g_st[k] != 2 : (g_st[k] != ct[k] || g_sa[k] != ca[k])) { mal_seq++; break; }
                }
                memset(g_mem, 0, 0x10000);
            }
            for (uint32_t k = 0; k < ni; k++) g_mem[ia[k]] = 0;
            for (uint32_t k = 0; k < nf; k++) g_mem[fa[k]] = 0;
            pruebas++;
        }
        fclose(f);
    }
    closedir(d);
    printf("   SingleStepTests %s: %d archivos, %ld pruebas, %ld mal, %ld con otros ciclos, %ld con otra secuencia\n", es65 ? "65816" : "SPC700", archivos, pruebas, malas, mal_ciclos, mal_seq);
    CK(pruebas > 0 && !malas && !mal_ciclos && !mal_seq, "SingleStepTests %s", es65 ? "65816" : "SPC700");
}

int main(int argc, char **argv)
{
    if (argc < 2) { printf("uso: test_snes_380 rom_propia.sfc [--sst65 carpeta] [--sstspc carpeta]\n"); return 2; }
    prueba_rom(argv[1]);
    for (int i = 2; i + 1 < argc; i += 2) {
        if (!strcmp(argv[i], "--sst65")) sst(argv[i + 1], 1);
        else if (!strcmp(argv[i], "--sstspc")) sst(argv[i + 1], 0);
    }
    printf("%s Super Nintendo (380): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
