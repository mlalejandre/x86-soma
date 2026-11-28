/* SOMA_378_MASTER_SYSTEM: la Master System y la Game Gear en el anfitrion: la ROM de prueba de tests/sms_rom_378.py (interrupciones
 * de cuadro y de linea, NMI de la pausa, el VDP en modo 4 con patrones, paleta y un sprite, un tono en el PSG y el mando), el
 * mapeador Sega con la RAM del cartucho, el de Codemasters, el desbordamiento y la colision de sprites, el bloqueo del desplazamiento,
 * la Game Gear (paleta de 12 bits, ventana de 160x144, Start, estereo) y las partidas guardadas.
 *   ./build/tests/test_sms_378 ROM.sms [captura.ppm] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sms.h"

static int fallos, n;
#define CK(c, ...) do { ++n; if (!(c)) { ++fallos; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static struct sms S, S2;
static uint8_t rom[SMS_ROM_MAX], rom2[SMS_ROM_MAX];
static uint32_t px(struct sms *s, int x, int y) { return s->pantalla[y * SMS_ANCHO + x] & 0xFFFFFF; }
static void vdp_reg(struct sms *s, int r, int v) { sms_sal(s, 0xBF, (uint8_t)v); sms_sal(s, 0xBF, (uint8_t)(0x80 | r)); }
static void vram_dir(struct sms *s, int a, int cod) { sms_sal(s, 0xBF, (uint8_t)a); sms_sal(s, 0xBF, (uint8_t)((cod << 6) | (a >> 8))); }

int main(int argc, char **argv)
{
    if (argc < 2) { printf("uso: test_sms_378 ROM.sms\n"); return 2; }
    FILE *f = fopen(argv[1], "rb"); if (!f) { printf("no puedo abrir %s\n", argv[1]); return 2; }
    uint32_t tam = (uint32_t)fread(rom, 1, sizeof rom, f); fclose(f);
    memcpy(rom2, rom, tam);
    CK(sms_carga(&S, rom, tam, -1, -1) == 0, "carga la ROM");
    int cod = 0; CK(sms_cabecera(rom, tam, &cod) && cod == 4, "cabecera TMR SEGA, region exportacion (%d)", cod);
    CK(!S.gg && !S.pal && !S.japon && S.bancos == 4, "Master System americana de 4 bancos");
    sms_pon_salida(&S, 48000);
    S.destino = S.pantalla;
    static int16_t au[40000]; int m = 0;
    for (int i = 0; i < 10; i++) { sms_cuadro(&S); m += sms_saca(&S, au + m * 2, 4096); }
    int cuadros = S.ram[0], lineas = S.ram[3];
    CK(cuadros >= 8 && cuadros <= 10, "interrupciones de cuadro: %d en 10 cuadros", cuadros);
    CK(lineas >= 8 * 12 && lineas <= 10 * 13, "interrupciones de linea (cada 16 lineas): %d", lineas);
    CK(S.vdp.reg[1] == 0xE0 && S.vdp.reg[10] == 0x0F, "registros del VDP escritos por la ROM");
    /* la imagen: rayas de 8 pixeles (negro y rojo) y el sprite verde en (120, 100) */
    CK(px(&S, 3, 50) == 0x000000 && px(&S, 11, 50) == 0xFF0000 && px(&S, 19, 50) == 0x000000, "rayas: %06X %06X", px(&S, 3, 50), px(&S, 11, 50));
    CK(px(&S, 123, 103) == 0x00FF00 && px(&S, 120, 100) == 0x00FF00 && px(&S, 127, 107) == 0x00FF00, "sprite verde: %06X", px(&S, 123, 103));
    CK(px(&S, 123, 99) != 0x00FF00 && px(&S, 123, 108) != 0x00FF00 && px(&S, 128, 103) != 0x00FF00, "solo 8x8");
    CK(sms_ancho(&S) == 256 && sms_alto(&S) == 192, "256x192");
    /* el sonido: un tono de 3579545 / (32 * 256) = 437 Hz */
    CK(m > 7000 && m < 8200, "muestras de 10 cuadros a 48 kHz: %d", m);
    int ini = m / 5, cruces = 0; for (int i = ini + 1; i < m; i++) if ((au[i * 2] >= 0) != (au[i * 2 - 2] >= 0)) cruces++;   /* sin los primeros cuadros */
    double hz = cruces / 2.0 / ((m - ini) / 48000.0);
    CK(hz > 400 && hz < 470, "tono de %.0f Hz (esperado 437)", hz);
    /* el mando: la ROM lo copia en C002 (activo en bajo) */
    S.botones[0] = SMS_ARRIBA | SMS_B1; sms_cuadro(&S);
    CK(S.ram[2] == (uint8_t)~(SMS_ARRIBA | SMS_B1), "mando en el puerto DC: %02X", S.ram[2]);
    /* la pausa: NMI en el flanco */
    S.botones[0] = SMS_PAUSA; sms_cuadro(&S); sms_cuadro(&S); S.botones[0] = 0; sms_cuadro(&S); S.botones[0] = SMS_PAUSA; sms_cuadro(&S);
    CK(S.ram[1] == 2, "dos pulsaciones de pausa, dos NMI: %d", S.ram[1]);
    S.botones[0] = 0;
    /* partida guardada: guardar, seguir, cargar y repetir da lo mismo */
    static uint8_t est[1 << 17]; uint32_t et = sms_estado_guarda(&S, est, sizeof est);
    CK(et == sms_estado_tam() && et > 16384, "estado de %u bytes", et);
    for (int i = 0; i < 5; i++) sms_cuadro(&S);
    static uint32_t img[SMS_ANCHO * SMS_ALTO]; memcpy(img, S.pantalla, sizeof img); uint8_t r0 = S.ram[0];
    CK(sms_estado_carga(&S, est, et) == 0, "carga el estado");
    for (int i = 0; i < 5; i++) sms_cuadro(&S);
    CK(S.ram[0] == r0 && !memcmp(img, S.pantalla, sizeof img), "el mismo cuadro tras cargar");
    est[100] ^= 0xFF; CK(sms_estado_carga(&S, est, et - 1) != 0, "un estado corto no se carga");
    /* el mapeador Sega */
    CK(sms_lee(&S, 0x7000) == 0xB1 && sms_lee(&S, 0xB000) == 0xB2, "bancos 1 y 2 al empezar");
    sms_esc(&S, 0xFFFE, 3); CK(sms_lee(&S, 0x7000) == 0xB3, "FFFE elige el banco 3 en 4000-7FFF");
    sms_esc(&S, 0xFFFF, 0); CK(sms_lee(&S, 0xB000) == 0xB0, "FFFF elige el banco 0 en 8000-BFFF");
    sms_esc(&S, 0xFFFD, 2); CK(sms_lee(&S, 0x3000) == 0xB2 && sms_lee(&S, 0x0000) == 0xF3, "FFFD: el primer KB no cambia");
    sms_esc(&S, 0xFFFE, 7); CK(sms_lee(&S, 0x7000) == 0xB3, "bancos fuera de la ROM: se repiten (7 = 3)");
    sms_esc(&S, 0xFFFC, 0x08); sms_esc(&S, 0x8000, 0x5A); CK(sms_lee(&S, 0x8000) == 0x5A && S.sram_usada && S.sram_sucia, "RAM del cartucho en 8000");
    sms_esc(&S, 0xFFFC, 0x00); CK(sms_lee(&S, 0x8000) != 0x5A, "y se quita");
    CK(sms_lee(&S, 0xC123) == sms_lee(&S, 0xE123), "RAM repetida en E000");
    /* Codemasters: una ROM de 128 KB con su cabecera */
    memset(rom2, 0, 0x20000);
    for (int b = 0; b < 8; b++) rom2[b * 0x4000 + 0x100] = (uint8_t)(0xC0 + b);
    rom2[0x7FE0] = 0x01; rom2[0x7FE6] = 0x34; rom2[0x7FE7] = 0x12; rom2[0x7FE8] = 0xCC; rom2[0x7FE9] = 0xED;
    CK(sms_carga(&S2, rom2, 0x20000, 0, 1) == 0 && S2.codemasters, "detecta Codemasters");
    sms_esc(&S2, 0x8000, 5); CK(sms_lee(&S2, 0x8100) == 0xC5, "Codemasters: 8000 elige el banco del tercer hueco");
    sms_esc(&S2, 0x4000, 6); CK(sms_lee(&S2, 0x4100) == 0xC6, "Codemasters: 4000");
    sms_esc(&S2, 0x0000, 7); CK(sms_lee(&S2, 0x0100) == 0xC7, "Codemasters: 0000 (sin el KB fijo)");
    /* el VDP directamente: desbordamiento (9 sprites en una linea), colision, bloqueo del desplazamiento */
    memset(rom2, 0, 0x8000); sms_carga(&S2, rom2, 0x8000, 0, 1); S2.destino = S2.pantalla;
    vdp_reg(&S2, 0, 0x04); vdp_reg(&S2, 1, 0xC0); vdp_reg(&S2, 2, 0xFF); vdp_reg(&S2, 5, 0xFF); vdp_reg(&S2, 6, 0xFB); vdp_reg(&S2, 7, 0);
    vram_dir(&S2, 32, 1); for (int i = 0; i < 8; i++) { sms_sal(&S2, 0xBE, 0xFF); sms_sal(&S2, 0xBE, 0); sms_sal(&S2, 0xBE, 0); sms_sal(&S2, 0xBE, 0); }   /* patron 1 lleno */
    vram_dir(&S2, 0x3F00, 1); for (int i = 0; i < 9; i++) sms_sal(&S2, 0xBE, 49); sms_sal(&S2, 0xBE, 0xD0);
    vram_dir(&S2, 0x3F80, 1); for (int i = 0; i < 9; i++) { sms_sal(&S2, 0xBE, (uint8_t)(i * 20)); sms_sal(&S2, 0xBE, 1); }
    vram_dir(&S2, 0x3F80, 1); sms_sal(&S2, 0xBE, 0); sms_sal(&S2, 0xBE, 1); sms_sal(&S2, 0xBE, 4); sms_sal(&S2, 0xBE, 1);  /* los dos primeros se pisan */
    sms_ent(&S2, 0xBF);
    sms_linea(&S2, 52);
    uint8_t st = sms_ent(&S2, 0xBF);
    CK((st & 0x40) && (st & 0x20), "9 sprites: desbordamiento y colision (%02X)", st);
    CK((sms_ent(&S2, 0xBF) & 0x60) == 0, "leer el estado lo borra");
    /* la ventana de la Game Gear y su paleta de 12 bits */
    memcpy(rom2, rom, tam); rom2[0x7FFF] = 0x6C;
    CK(sms_carga(&S2, rom2, tam, -1, -1) == 0 && S2.gg, "Game Gear por la cabecera");
    vram_dir(&S2, 2, 3); sms_sal(&S2, 0xBE, 0x5A); sms_sal(&S2, 0xBE, 0x03);       /* color 1: R=A G=5 B=3 */
    CK(S2.vdp.cram[2] == 0x5A && S2.vdp.cram[3] == 0x03, "CRAM de 12 bits");
    S2.destino = S2.pantalla;
    for (int i = 0; i < 3; i++) sms_cuadro(&S2);
    int st2; const uint32_t *im = sms_imagen(&S2, &st2);
    CK(sms_ancho(&S2) == 160 && sms_alto(&S2) == 144 && st2 == 256 && im == S2.pantalla + 24 * 256 + 48, "ventana 160x144");
    S2.botones[0] = SMS_PAUSA; CK(!(sms_ent(&S2, 0x00) & 0x80), "Start de la Game Gear en el puerto 0");
    sms_sal(&S2, 0x06, 0xF0); CK(S2.psg_pan == 0xF0, "estereo de la Game Gear");
    /* captura */
    if (argc > 2) { FILE *o = fopen(argv[2], "wb"); if (o) { fprintf(o, "P6\n256 192\n255\n"); for (int i = 0; i < 256 * 192; i++) { uint32_t c = S.pantalla[i]; fputc((c >> 16) & 255, o); fputc((c >> 8) & 255, o); fputc(c & 255, o); } fclose(o); } }
    printf("%s  master system y game gear (378): %d comprobaciones, %d fallos\n", fallos ? "FALLO" : "ok", n, fallos);
    return fallos != 0;
}
