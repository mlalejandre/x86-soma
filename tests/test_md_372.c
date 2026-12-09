/* SOMA_372_MEGADRIVE: la consola entera en el anfitrion, con las ROM de prueba de tests/md_roms (incrustadas en md_rom_prueba.h):
 *  - VDP: planos, desplazamiento por linea y por columnas, ventana a la derecha y abajo, 70 sprites (limites por linea), sombra y
 *    brillo, DMA de 68000/relleno/copia, interrupcion H, H32 y planos de 128 celdas: el cuadro es IGUAL (pixel a pixel) al de
 *    Genesis Plus GX (el hash de referencia sale de ahi)
 *  - sonido: FM, PSG y una sierra por el DAC que mueve el Z80 con el temporizador A: las frecuencias que tienen que sonar
 *  - mandos: B, Start y C, igual que en Genesis Plus GX; el protocolo de 6 botones
 *  - partidas guardadas: guardar, seguir, cargar y seguir da lo mismo; estados rotos no rompen nada
 *  - ROM SMD entrelazada y con los bytes cambiados; SRAM; ROM al azar (ASan) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "md_core.h"
#include "tlscrypto.h"
#include "md_rom_prueba.h"

static int fallos, n;
#define OK(c, m) do { n++; if (!(c)) { fallos++; printf("FALLO %s (linea %d)\n", m, __LINE__); } fflush(stdout); } while (0)
static struct md M;
static uint8_t rom[MD_ROM_MAX];

static void carga(const uint8_t *d, uint32_t len) { memset(rom, 0, 0x20000); memcpy(rom, d, len); OK(md_carga(&M, rom, 0x20000, 1) == 0, "carga la ROM"); }
static void hash(char out[65])
{
    int w = md_ancho(&M), h = md_alto(&M); static uint8_t b[320 * 240 * 3]; uint32_t k = 0;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { uint32_t v = M.pantalla[y * VDP_ANCHO + x]; b[k++] = (uint8_t)(((v >> 16 & 255) + 8) / 17); b[k++] = (uint8_t)(((v >> 8 & 255) + 8) / 17); b[k++] = (uint8_t)(((v & 255) + 8) / 17); }
    uint8_t d[32]; sha256(b, k, d);
    for (int i = 0; i < 32; i++) snprintf(out + 2 * i, 3, "%02x", d[i]);
}
static double goertzel(const int16_t *x, int nm, double f, double fs)
{
    double w = 2 * M_PI * f / fs, c = 2 * cos(w), s1 = 0, s2 = 0;
    for (int i = 0; i < nm; i++) { double s0 = x[i * 2] + c * s1 - s2; s2 = s1; s1 = s0; }
    return sqrt(s1 * s1 + s2 * s2 - c * s1 * s2) / nm;
}

int main(void)
{
    char h[65];
    /* ---- VDP: igual que Genesis Plus GX */
    carga(ROM_VDP, sizeof ROM_VDP);
    for (int c = 0; c < 300; c++) md_cuadro(&M);
    hash(h);
    OK(md_ancho(&M) == 256 && md_alto(&M) == 224, "H32 x 224");
    OK(!strcmp(h, "efdb68be66b63c4236b8bfe9da813f2693df56bb7a75d67de0631a551f901e7a"), "el cuadro del VDP es igual al de Genesis Plus GX");
    if (strcmp(h, "efdb68be66b63c4236b8bfe9da813f2693df56bb7a75d67de0631a551f901e7a")) printf("  hash %s\n", h);
    OK(!strcmp(M.titulo, "PRUEBA SOMA"), "titulo de la cabecera");

    /* ---- partidas guardadas: deterministas */
    {
        static uint8_t est[1 << 20]; uint32_t t = md_estado_tam();
        OK(t < sizeof est, "el estado cabe");
        uint32_t k = md_estado_guarda(&M, est, sizeof est);
        OK(k == t, "guardar");
        for (int c = 0; c < 40; c++) md_cuadro(&M);
        char h1[65]; hash(h1); uint64_t c1 = M.cuadros; uint32_t pc1 = M.cpu.pc;
        OK(md_estado_carga(&M, est, k) == 0, "cargar");
        for (int c = 0; c < 40; c++) md_cuadro(&M);
        char h2[65]; hash(h2);
        OK(!strcmp(h1, h2) && M.cuadros == c1 && M.cpu.pc == pc1, "guardar, seguir, cargar y seguir da lo mismo");
        OK(md_estado_carga(&M, est, k - 1) != 0, "estado cortado: fuera");
        est[0] ^= 1; OK(md_estado_carga(&M, est, k) != 0, "estado de otra cosa: fuera"); est[0] ^= 1;
        /* estados rotos a proposito (lo que valga la cabecera): nada se sale de sus tablas */
        srand(372);
        for (int r = 0; r < 25; r++) {
            for (uint32_t i = 8; i < k; i++) if (rand() % 50 == 0) est[i] = (uint8_t)rand();
            if (md_estado_carga(&M, est, k) == 0) for (int c = 0; c < 3; c++) md_cuadro(&M);
        }
        OK(1, "25 estados rotos sin salirse de la memoria (ASan)");
    }

    /* ---- sonido: FM (250,8 Hz), DAC del Z80 con el temporizador A (104,2 Hz y armonicos) y PSG (1 kHz) */
    carga(ROM_SON, sizeof ROM_SON);
    son_pon_salida(&M.son, 44100);
    static int16_t aud[44100 * 2 * 3]; int na = 0; static int16_t tmp[8192];
    for (int c = 0; c < 120; c++) { md_cuadro(&M); int k = son_saca(&M.son, tmp, 4096); if (na + k <= 44100 * 3) { memcpy(aud + na * 2, tmp, (size_t)k * 4); na += k; } }
    OK(na > 44100 * 19 / 10 && na < 44100 * 21 / 10, "120 cuadros = 2 s de sonido a 44,1 kHz");
    {
        const int16_t *x = aud + 44100 * 2 / 2; int nm = 44100;          /* de 0,5 a 1,5 s */
        double fm = goertzel(x, nm, 250.8, 44100), dac = goertzel(x, nm, 104.2, 44100), psg = goertzel(x, nm, 998.3, 44100);
        double nada = (goertzel(x, nm, 700, 44100) + goertzel(x, nm, 1700, 44100) + goertzel(x, nm, 3333, 44100)) / 3 + 1e-9;
        printf("  FM %.0f  DAC %.0f  PSG %.0f  ruido %.0f\n", fm, dac, psg, nada);
        OK(fm / nada > 30 && dac / nada > 30 && psg / nada > 10, "suenan el FM, la sierra del DAC (Z80 + temporizador A) y el PSG");
        OK(fm > dac && dac > psg, "en el orden de Genesis Plus GX (FM 0 dB, DAC -3,9 dB, PSG -19 dB)");
    }
    hash(h); OK(!strcmp(h, "009f360763fbd2544e85608f5b92b6c25b1b1b9e312cbc281d00577354a53a92"), "el fondo (bit 2 del registro 0 a cero: colores oscuros) como en Genesis Plus GX");

    /* ---- mandos de 3 botones: lo que lee el juego, como en Genesis Plus GX */
    {
        static const struct { uint16_t b; const char *h; } P[] = {
            { MD_B, "6adde3211bfe4d2b63e198610e59752b22d4967e8da69c69f5c8e8008e994a2f" },
            { MD_START, "ac4abbb5fd8562f6ecf08a9eeec003bfcbccb10918459e87405eafaabe7db0d3" },
            { MD_C, "f1cb06c9e9ed1d0b31251f3bc12f3d335c877c623bace7f2860243f434e7970d" } };
        for (int i = 0; i < 3; i++) {
            carga(ROM_PAD, sizeof ROM_PAD);
            for (int c = 0; c < 30; c++) { M.pad[0].botones = P[i].b; md_cuadro(&M); }
            hash(h); OK(!strcmp(h, P[i].h), "mando: igual que en Genesis Plus GX");
        }
    }
    /* ---- protocolo de 6 botones (lecturas de A10003 con TH alternando) */
    {
        carga(ROM_PAD, sizeof ROM_PAD);
        M.pad[0].seis = 1; M.pad[0].botones = MD_X | MD_A; M.lineas_hechas = 1000;
        md_esc8(&M, 0xA10009, 0x40);
        uint8_t v[8];
        for (int i = 0; i < 8; i++) { md_esc8(&M, 0xA10003, (i & 1) ? 0x00 : 0x40); v[i] = md_lee8(&M, 0xA10003); }
        OK((v[0] & 0x3F) == 0x3F && (v[1] & 0x30) == 0x20, "6 botones: fases 1 normales (A pulsado)");
        OK((v[5] & 0x0F) == 0x00, "6 botones: la tercera fase baja se identifica con 0000");
        OK((v[6] & 0x0F) == 0x0B, "6 botones: la cuarta alta trae Modo X Y Z (X pulsado)");
        OK((v[7] & 0x0F) == 0x0F, "6 botones: la cuarta baja, 1111");
        M.pad[0].seis = 0;
        for (int i = 0; i < 8; i++) { md_esc8(&M, 0xA10003, (i & 1) ? 0x00 : 0x40); v[i] = md_lee8(&M, 0xA10003); }
        OK((v[5] & 0x0F) != 0, "3 botones: nunca 0000");
    }
    /* ---- SRAM, RAM y el bus del Z80 */
    {
        carga(ROM_VDP, sizeof ROM_VDP);
        md_esc8(&M, 0x200001, 0x5A); OK(md_lee8(&M, 0x200001) == 0x5A && M.sram_sucia, "SRAM del cartucho");
        md_esc16(&M, 0xFF1234, 0xBEEF); OK(md_lee16(&M, 0xE01234) == 0xBEEF, "RAM con sus espejos");
        md_esc16(&M, 0xA11100, 0x100); md_esc16(&M, 0xA11200, 0x100);
        OK((md_lee16(&M, 0xA11100) & 0x100) == 0, "bus del Z80 cedido");
        md_esc8(&M, 0xA00010, 0x77); OK(M.zram[0x10] == 0x77 && md_lee8(&M, 0xA02010) == 0x77, "RAM del Z80 desde la 68000 (y su espejo)");
        md_esc16(&M, 0xA11200, 0x000); OK((md_lee16(&M, 0xA11100) & 0x100) != 0, "con el Z80 en reset no se cede el bus (como en Genesis Plus GX)");
        OK((md_lee8(&M, 0xA10001) & 0xC0) == 0x80, "region: America, NTSC");
    }
    /* ---- SMD entrelazada y bytes cambiados */
    {
        static uint8_t smd[0x20000 + 512], sw[0x20000];
        memset(rom, 0, 0x20000); memcpy(rom, ROM_VDP, sizeof ROM_VDP);
        memset(smd, 0, sizeof smd); smd[0] = 0x10; smd[8] = 0xAA; smd[9] = 0xBB;
        for (uint32_t b = 0; b < 0x20000; b += 16384) for (uint32_t i = 0; i < 8192; i++) { smd[512 + b + i] = rom[b + i * 2 + 1]; smd[512 + b + 8192 + i] = rom[b + i * 2]; }
        uint32_t t = md_prepara_rom(smd, sizeof smd);
        OK(t == 0x20000 && !memcmp(smd, rom, 0x20000), "SMD: se quita la cabecera y se desentrelaza");
        for (uint32_t i = 0; i < 0x20000; i += 2) { sw[i] = rom[i + 1]; sw[i + 1] = rom[i]; }
        t = md_prepara_rom(sw, 0x20000);
        OK(t == 0x20000 && !memcmp(sw, rom, 0x20000), "bytes cambiados: se dan la vuelta");
        static uint8_t malo[0x400]; memset(malo, 0x4E, sizeof malo);
        OK(md_carga(&M, malo, sizeof malo, -1) != 0, "algo que no es una ROM: fuera");
    }
    /* ---- ROM al azar: nada se sale (ASan) */
    {
        srand(1372);
        for (int r = 0; r < 24; r++) {
            for (uint32_t i = 0; i < 0x20000; i++) rom[i] = (uint8_t)rand();
            memcpy(rom + 0x100, "SEGA MEGA DRIVE ", 16);
            rom[0] = 0x00; rom[1] = 0xFF; rom[2] = 0xFE; rom[3] = 0x00; rom[4] = 0; rom[5] = 0; rom[6] = 0x02; rom[7] = 0x00;
            if (r & 1) { rom[0x1B0] = 'R'; rom[0x1B1] = 'A'; }
            if (md_carga(&M, rom, (r & 2) ? 0x20000 : 0x1000 + (uint32_t)r * 77, -1) == 0) {
                M.pad[0].seis = r & 1;
                for (int c = 0; c < 20; c++) { M.pad[0].botones = (uint16_t)rand(); md_cuadro(&M); }
            }
        }
        OK(1, "24 ROM al azar x 20 cuadros sin salirse de la memoria (ASan)");
    }
    printf("test_md_372: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos != 0;
}
