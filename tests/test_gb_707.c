/* SOMA_707_GAMEBOY: la Game Boy y la Color: el procesador, los mapeadores (MBC1, MBC2, MBC3 con su reloj, MBC5), el temporizador,
 * la imagen (modos, STAT, LYC, ventana, sprites, paletas y bancos de la Color, HDMA), el sonido, el mando, la doble velocidad, las
 * partidas guardadas y el cartucho de prueba de tests/gb_rom_707.py en los dos modos.
 *   test_gb_707 ROM.gb [carpeta de gb-test-roms de Blargg, opcional]  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gb.h"
#include "emu_sis.h"
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)

static const uint8_t LOGO[48] = {
    0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B, 0x03, 0x73, 0x00, 0x83, 0x00, 0x0C, 0x00, 0x0D, 0x00, 0x08, 0x11, 0x1F, 0x88, 0x89, 0x00, 0x0E,
    0xDC, 0xCC, 0x6E, 0xE6, 0xDD, 0xDD, 0xD9, 0x99, 0xBB, 0xBB, 0x67, 0x63, 0x6E, 0x0E, 0xEC, 0xCC, 0xDD, 0xDC, 0x99, 0x9F, 0xBB, 0xB9, 0x33, 0x3E };
static uint8_t R[1 << 21];
static struct gb G;
/* una ROM con cabecera; el programa en 0x150 */
static uint32_t hace_rom(uint32_t tam, uint8_t tipo, uint8_t ram, uint8_t color, const uint8_t *prog, int n)
{
    memset(R, 0, tam);
    for (uint32_t b = 0; b < tam / 0x4000; b++) R[b * 0x4000 + 0x2000] = (uint8_t)b;        /* el numero de banco en cada uno */
    R[0x100] = 0x00; R[0x101] = 0xC3; R[0x102] = 0x50; R[0x103] = 0x01;
    memcpy(R + 0x104, LOGO, 48); memcpy(R + 0x134, "PRUEBA", 6);
    R[0x143] = color; R[0x147] = tipo; R[0x149] = ram;
    uint8_t s = 0; for (int i = 0x134; i <= 0x14C; i++) s = (uint8_t)(s - R[i] - 1); R[0x14D] = s;
    if (prog) memcpy(R + 0x150, prog, (size_t)n);
    return tam;
}
static void carga(uint32_t tam, int modo) { memset(&G, 0, sizeof G); CK(gb_carga(&G, R, tam, modo, "/x/Prueba.gb") == 0, "carga"); G.pc = 0x150; }

static void prueba_cpu(void)
{
    /* DAA, ADD SP, HL+, PUSH AF (los 4 bits bajos de F a 0), CB SWAP y BIT */
    static const uint8_t p[] = { 0x3E, 0x19, 0xC6, 0x28, 0x27,                 /* A = 19 + 28 = 41 -> DAA = 47 */
                                 0x31, 0xF8, 0xFF, 0xE8, 0x08,                 /* SP = FFF8 + 8 = 0000: C y H */
                                 0x21, 0x00, 0xC0, 0x3E, 0x5A, 0x22, 0x22,     /* (HL+) dos veces */
                                 0x31, 0xFE, 0xDF, 0x01, 0xFF, 0x12, 0xC5, 0xF1, /* POP AF con F = FF: queda F0 */
                                 0x3E, 0x3C, 0xCB, 0x37, 0xCB, 0x7F, 0x76 };   /* SWAP A = C3; BIT 7,A: Z = 0 */
    carga(hace_rom(0x8000, 0, 0, 0, p, sizeof p), 0);
    for (int i = 0; i < 3; i++) gb_paso(&G);
    CK(G.a == 0x47, "DAA");
    gb_paso(&G); gb_paso(&G); CK(G.sp == 0 && (G.f & 0x30) == 0x30, "ADD SP,d: H y C del byte bajo");
    for (int i = 0; i < 4; i++) gb_paso(&G);
    CK(G.wram[0] == 0x5A && G.wram[1] == 0x5A && G.l == 0x02, "LD (HL+),A");
    for (int i = 0; i < 4; i++) gb_paso(&G);
    CK(G.a == 0x12 && G.f == 0xF0, "POP AF: los bits bajos de F siempre a 0");
    for (int i = 0; i < 3; i++) gb_paso(&G);
    CK(G.a == 0xC3 && !(G.f & 0x80), "SWAP y BIT");
    /* HALT con IME = 0 y una interrupcion pendiente: el fallo del HALT lee dos veces el byte siguiente */
    static const uint8_t h[] = { 0xF3, 0x3E, 0x04, 0xE0, 0xFF, 0xE0, 0x0F, 0x76, 0x3C, 0x00 };   /* DI; IE=IF=4; HALT; INC A */
    carga(hace_rom(0x8000, 0, 0, 0, h, sizeof h), 0);
    for (int i = 0; i < 7; i++) gb_paso(&G);
    CK(G.a == 0x06, "el fallo del HALT: INC A dos veces");
    /* EI: la interrupcion llega despues de la instruccion siguiente */
    static const uint8_t e[] = { 0x3E, 0x01, 0xE0, 0xFF, 0xE0, 0x0F, 0xFB, 0x3C, 0x3C, 0x00 };
    carga(hace_rom(0x8000, 0, 0, 0, e, sizeof e), 0);
    R[0x40] = 0x76;
    for (int i = 0; i < 5; i++) gb_paso(&G);
    CK(G.pc == 0x0158 && G.a == 0x02, "EI: una instruccion mas antes de atender");
    gb_paso(&G); CK(G.pc == 0x40 && !G.ime && !(G.ifl & 1), "y luego la interrupcion del cuadro");
}

static void prueba_mbc(void)
{
    /* MBC1: los bancos 0x20/0x40/0x60 saltan al siguiente; el modo 1 cambia el banco 0 y la RAM */
    carga(hace_rom(1 << 21, 0x03, 0x03, 0, 0, 0), 0);
    CK(G.pilas && G.ram_tam == 32768, "MBC1 con RAM y pilas");
    gb_bus_esc(&G, 0x2000, 5); CK(gb_bus_lee(&G, 0x6000) == 5, "MBC1: el banco 5");
    gb_bus_esc(&G, 0x2000, 0); CK(gb_bus_lee(&G, 0x6000) == 1, "MBC1: el 0 es el 1");
    gb_bus_esc(&G, 0x4000, 1); gb_bus_esc(&G, 0x2000, 0); CK(gb_bus_lee(&G, 0x6000) == 0x21, "MBC1: 0x20 es 0x21");
    gb_bus_esc(&G, 0x6000, 1); CK(gb_bus_lee(&G, 0x2000) == 0x20, "MBC1 en modo 1: el banco 0 es el 0x20");
    gb_bus_esc(&G, 0xA000, 0x77); CK(gb_bus_lee(&G, 0xA000) == 0xFF && !G.sram_sucia, "la RAM apagada no se escribe");
    gb_bus_esc(&G, 0x0000, 0x0A); gb_bus_esc(&G, 0xA000, 0x77); CK(gb_bus_lee(&G, 0xA000) == 0x77 && G.sram_sucia && G.sram[0x2000] == 0x77, "MBC1: la RAM del banco 1 en modo 1");
    /* MBC2: 512 de 4 bits, el bit 8 de la direccion decide */
    carga(hace_rom(0x40000, 0x06, 0, 0, 0, 0), 0);
    gb_bus_esc(&G, 0x2100, 3); CK(gb_bus_lee(&G, 0x6000) == 3, "MBC2: banco con el bit 8");
    gb_bus_esc(&G, 0x0000, 0x0A); gb_bus_esc(&G, 0xA005, 0xAB); CK(gb_bus_lee(&G, 0xA005) == 0xFB && gb_bus_lee(&G, 0xA205) == 0xFB, "MBC2: 4 bits y repetida");
    /* MBC3 y su reloj */
    carga(hace_rom(1 << 21, 0x10, 0x03, 0, 0, 0), 0);
    gb_bus_esc(&G, 0x2000, 0x45); CK(gb_bus_lee(&G, 0x6000) == 0x45, "MBC3: 7 bits de banco");
    gb_bus_esc(&G, 0x0000, 0x0A); gb_bus_esc(&G, 0x4000, 0x08); gb_bus_esc(&G, 0xA000, 58);
    for (int i = 0; i < 3 * 60; i++) gb_cuadro(&G);
    gb_bus_esc(&G, 0x6000, 0); gb_bus_esc(&G, 0x6000, 1);
    CK(gb_bus_lee(&G, 0xA000) == 1 || gb_bus_lee(&G, 0xA000) == 0, "MBC3: el reloj pasa de 59 a 0 y sigue");
    gb_bus_esc(&G, 0x4000, 0x09); CK(gb_bus_lee(&G, 0xA000) == 1, "MBC3: y suma el minuto");
    gb_bus_esc(&G, 0x4000, 0x02); gb_bus_esc(&G, 0xA010, 0x33); CK(G.sram[0x4010] == 0x33, "MBC3: el banco 2 de RAM");
    /* MBC5: 9 bits, el 0 es el 0 */
    carga(hace_rom(1 << 21, 0x1B, 0x04, 0, 0, 0), 0);
    gb_bus_esc(&G, 0x2000, 0x7F); CK(gb_bus_lee(&G, 0x6000) == 0x7F, "MBC5: banco 0x7F");
    gb_bus_esc(&G, 0x2000, 0); CK(gb_bus_lee(&G, 0x6000) == 0, "MBC5: el banco 0 tambien");
    gb_bus_esc(&G, 0x0000, 0x0A); gb_bus_esc(&G, 0x4000, 0x0F); gb_bus_esc(&G, 0xA000, 0x99); CK(G.sram[0x1E000] == 0x99, "MBC5: 16 bancos de RAM");
}

static void prueba_tiempo(void)
{
    static const uint8_t bucle[] = { 0x18, 0xFE };                     /* JR -2 */
    carga(hace_rom(0x8000, 0, 0, 0, bucle, sizeof bucle), 0);
    gb_bus_esc(&G, 0xFF06, 0); gb_bus_esc(&G, 0xFF05, 0); gb_bus_esc(&G, 0xFF07, 0x05);      /* 262144 Hz: cada 16 ciclos */
    gb_bus_esc(&G, 0xFF04, 0);
    int c = 0; while (c < 16 * 100) c += gb_paso(&G);
    CK(G.io[5] >= 99 && G.io[5] <= 101, "TIMA a 262144 Hz");
    gb_bus_esc(&G, 0xFF05, 0xFF); G.ifl = 0; c = 0; while (c < 40) c += gb_paso(&G);
    CK((G.ifl & 4) && G.io[5] <= 3, "TIMA se desborda: carga TMA e interrumpe");
    gb_bus_esc(&G, 0xFF04, 0x55); CK(gb_bus_lee(&G, 0xFF04) == 0, "escribir en DIV lo pone a 0");
    c = 0; while (c < 256 * 10) c += gb_paso(&G); CK(gb_bus_lee(&G, 0xFF04) == 10, "DIV a 16384 Hz");
    /* la imagen: 154 lineas de 456 */
    G.ifl = 0; c = 0; while (G.io[0x44] != 0) c += gb_paso(&G);
    c = 0; while (G.io[0x44] != 1) c += gb_paso(&G); CK(c >= 452 && c <= 460, "456 ciclos por linea");
    c = 0; while (G.io[0x44] != 144) c += gb_paso(&G); CK((G.ifl & 1) && (G.io[0x41] & 3) == 1, "la linea 144: el retrazado");
    /* STAT: LYC y el modo 0 */
    gb_bus_esc(&G, 0xFF45, 10); gb_bus_esc(&G, 0xFF41, 0x40); G.ifl = 0;
    while (G.io[0x44] != 10) gb_paso(&G);
    CK((G.ifl & 2) && (gb_bus_lee(&G, 0xFF41) & 4), "STAT: LY = LYC");
    while ((G.io[0x41] & 3) != 3) gb_paso(&G);
    CK(G.io[0x44] == 10, "modo 3 en la misma linea");
    /* el mando */
    G.botones = GB_ARRIBA | GB_A;
    gb_bus_esc(&G, 0xFF00, 0x20); CK((gb_bus_lee(&G, 0xFF00) & 15) == 0x0B, "el mando: arriba");
    gb_bus_esc(&G, 0xFF00, 0x10); CK((gb_bus_lee(&G, 0xFF00) & 15) == 0x0E, "el mando: A");
    gb_bus_esc(&G, 0xFF00, 0x30); CK((gb_bus_lee(&G, 0xFF00) & 15) == 0x0F, "sin elegir fila, nada");
    /* la DMA de los sprites */
    for (int i = 0; i < 160; i++) G.wram[0x100 + i] = (uint8_t)i;
    gb_bus_esc(&G, 0xFF46, 0xC1); CK(G.oam[0] == 0 && G.oam[159] == 159, "la DMA de los sprites");
    /* el puerto serie sin cable */
    gb_bus_esc(&G, 0xFF01, 0x42); gb_bus_esc(&G, 0xFF02, 0x81); G.ifl = 0; c = 0; while (c < 5000) c += gb_paso(&G);
    CK(G.io[1] == 0xFF && !(G.io[2] & 0x80) && (G.ifl & 8), "serie sin cable: llega FF");
}

static uint32_t L[GB_ANCHO * GB_ALTO];
static void prueba_imagen(void)
{
    static const uint8_t bucle[] = { 0x18, 0xFE };
    carga(hace_rom(0x8000, 0, 0, 0x80, bucle, sizeof bucle), 0);
    G.destino = L;
    /* la casilla 1: la columna 0 del color 3; el mapa entero con ella */
    for (int r = 0; r < 8; r++) { G.vram[16 + r * 2] = 0x80; G.vram[16 + r * 2 + 1] = 0x80; }
    for (int i = 0; i < 1024; i++) G.vram[0x1800 + i] = 1;
    gb_bus_esc(&G, 0xFF47, 0xE4);
    gb_bus_esc(&G, 0xFF40, 0x91);
    gb_cuadro(&G); gb_cuadro(&G);
    CK(L[0] == G.paleta_dmg[3] && L[1] == G.paleta_dmg[0] && L[8] == G.paleta_dmg[3], "fondo de la Game Boy");
    gb_bus_esc(&G, 0xFF43, 1); gb_cuadro(&G); CK(L[7] == G.paleta_dmg[3] && L[0] == G.paleta_dmg[0], "SCX");
    gb_bus_esc(&G, 0xFF43, 0);
    /* la ventana desde (40, 20) con el mapa 9C00 vacio (casilla 0) */
    for (int i = 0; i < 1024; i++) G.vram[0x1C00 + i] = 0;
    gb_bus_esc(&G, 0xFF4A, 20); gb_bus_esc(&G, 0xFF4B, 47); gb_bus_esc(&G, 0xFF40, 0x91 | 0x20 | 0x40);
    gb_cuadro(&G);
    CK(L[19 * GB_ANCHO + 40] == G.paleta_dmg[3] && L[20 * GB_ANCHO + 40] == G.paleta_dmg[0] && L[20 * GB_ANCHO + 32] == G.paleta_dmg[3], "la ventana");
    gb_bus_esc(&G, 0xFF40, 0x91);
    /* sprites: 11 en la misma linea, solo salen 10; detras del fondo */
    for (int r = 0; r < 16; r++) G.vram[32 + r] = 0xFF;                  /* la casilla 2 del color 3 */
    gb_bus_esc(&G, 0xFF48, 0xE4); gb_bus_esc(&G, 0xFF47, 0x00);                  /* fondo todo blanco para ver los sprites */
    memset(G.oam, 0, sizeof G.oam);
    for (int i = 0; i < 11; i++) { G.oam[i * 4] = 16 + 50; G.oam[i * 4 + 1] = (uint8_t)(8 + i * 10); G.oam[i * 4 + 2] = 2; }
    gb_bus_esc(&G, 0xFF40, 0x93); gb_cuadro(&G);
    CK(L[50 * GB_ANCHO + 90] == G.paleta_dmg[3] && L[50 * GB_ANCHO + 100] == G.paleta_dmg[0], "10 sprites por linea");
    G.oam[3] = 0x80; gb_bus_esc(&G, 0xFF47, 0xE4); gb_bus_esc(&G, 0xFF48, 0x54); gb_cuadro(&G);
    CK(L[50 * GB_ANCHO + 0] == G.paleta_dmg[3] && L[50 * GB_ANCHO + 1] == G.paleta_dmg[1] && L[50 * GB_ANCHO + 7] == G.paleta_dmg[1], "detras del fondo: solo donde el fondo es 0");
    /* 8x16 */
    memset(G.oam, 0, sizeof G.oam); G.oam[0] = 16 + 30; G.oam[1] = 8 + 30; G.oam[2] = 3; gb_bus_esc(&G, 0xFF40, 0x97); gb_bus_esc(&G, 0xFF47, 0); gb_bus_esc(&G, 0xFF48, 0xE4);
    for (int r = 0; r < 16; r++) G.vram[48 + r] = 0x00;
    gb_cuadro(&G); CK(L[30 * GB_ANCHO + 30] == G.paleta_dmg[3] && L[45 * GB_ANCHO + 30] == G.paleta_dmg[0], "8x16: la casilla par arriba (2) y la impar abajo (3, vacia)");
    /* la Color: paletas, atributos, bancos */
    carga(hace_rom(0x8000, 0, 0, 0x80, bucle, sizeof bucle), 1);
    G.destino = L;
    gb_bus_esc(&G, 0xFF68, 0x80 | 8);                                        /* la paleta 1, color 0 */
    gb_bus_esc(&G, 0xFF69, 0x1F); gb_bus_esc(&G, 0xFF69, 0x00);                  /* rojo */
    gb_bus_esc(&G, 0xFF69, 0xE0); gb_bus_esc(&G, 0xFF69, 0x03);                  /* verde */
    CK(G.cram_bg[8] == 0x1F && G.cram_bg[11] == 0x03 && (gb_bus_lee(&G, 0xFF68) & 63) == 12, "la Color: paleta con autoincremento");
    gb_bus_esc(&G, 0xFF4F, 1); CK(G.vbanco == 1, "el banco 1 de VRAM");
    for (int i = 0; i < 1024; i++) gb_bus_esc(&G, (uint16_t)(0x9800 + i), 0x09);   /* paleta 1, casillas del banco 1 */
    for (int r = 0; r < 8; r++) { gb_bus_esc(&G, (uint16_t)(0x8000 + r * 2), 0x80); gb_bus_esc(&G, (uint16_t)(0x8001 + r * 2), 0x00); }
    gb_bus_esc(&G, 0xFF4F, 0);
    for (int i = 0; i < 1024; i++) gb_bus_esc(&G, (uint16_t)(0x9800 + i), 0);
    gb_bus_esc(&G, 0xFF40, 0x91); gb_cuadro(&G); gb_cuadro(&G);
    CK(L[0] == 0x00FF00 && L[1] == 0xFF0000, "la Color: atributos (paleta y banco de la casilla)");
    gb_bus_esc(&G, 0xFF70, 3); gb_bus_esc(&G, 0xD000, 0x33); gb_bus_esc(&G, 0xFF70, 0); gb_bus_esc(&G, 0xD000, 0x11);
    CK(G.wram[0x3000] == 0x33 && G.wram[0x1000] == 0x11, "los bancos de WRAM (el 0 es el 1)");
    /* HDMA general */
    for (int i = 0; i < 48; i++) G.wram[i] = (uint8_t)(i + 1);
    gb_bus_esc(&G, 0xFF51, 0xC0); gb_bus_esc(&G, 0xFF52, 0x00); gb_bus_esc(&G, 0xFF53, 0x01); gb_bus_esc(&G, 0xFF54, 0x00); gb_bus_esc(&G, 0xFF55, 0x01);
    CK(G.vram[0x100] == 1 && G.vram[0x11F] == 32 && gb_bus_lee(&G, 0xFF55) == 0xFF, "HDMA general: 2 bloques");
    /* HDMA en el retrazado horizontal */
    gb_bus_esc(&G, 0xFF51, 0xC0); gb_bus_esc(&G, 0xFF52, 0x00); gb_bus_esc(&G, 0xFF53, 0x02); gb_bus_esc(&G, 0xFF54, 0x00); gb_bus_esc(&G, 0xFF55, 0x82);
    CK(G.hdma_on && G.vram[0x200] == 0, "HDMA de linea: espera");
    gb_cuadro(&G); gb_cuadro(&G); CK(!G.hdma_on && G.vram[0x22F] == 0x30 && G.vram[0x200] == 1, "HDMA de linea: 3 bloques, uno por linea");
    /* la doble velocidad: KEY1 y STOP */
    static const uint8_t d[] = { 0x3E, 0x01, 0xE0, 0x4D, 0x10, 0x00, 0x18, 0xFE };
    carga(hace_rom(0x8000, 0, 0, 0x80, d, sizeof d), 1);
    for (int i = 0; i < 3; i++) gb_paso(&G);
    CK(G.doble && (gb_bus_lee(&G, 0xFF4D) & 0x81) == 0x80, "STOP con KEY1: doble velocidad");
    int c = 0; while (G.io[0x44] != 0) gb_paso(&G);
    c = 0; while (G.io[0x44] != 1) c += gb_paso(&G); CK(c >= 900 && c <= 920, "a doble velocidad, 912 ciclos por linea");
}

static void prueba_sonido(void)
{
    static const uint8_t bucle[] = { 0x18, 0xFE };
    carga(hace_rom(0x8000, 0, 0, 0, bucle, sizeof bucle), 0);
    gb_pon_salida(&G, 48000);
    gb_bus_esc(&G, 0xFF26, 0x00); CK((gb_bus_lee(&G, 0xFF26) & 0x80) == 0, "NR52: apagado");
    gb_bus_esc(&G, 0xFF12, 0xF0); CK(gb_bus_lee(&G, 0xFF12) == 0, "apagado no se escriben los registros");
    gb_bus_esc(&G, 0xFF26, 0x80); gb_bus_esc(&G, 0xFF25, 0x20); gb_bus_esc(&G, 0xFF24, 0x77);
    gb_bus_esc(&G, 0xFF16, 0x80); gb_bus_esc(&G, 0xFF17, 0xF0); gb_bus_esc(&G, 0xFF18, 0xD6); gb_bus_esc(&G, 0xFF19, 0x86);
    CK(gb_bus_lee(&G, 0xFF26) & 2, "el canal 2 suena");
    static int16_t o[48000 * 2]; int n = 0;
    for (int f = 0; f < 60; f++) { gb_cuadro(&G); n += gb_saca(&G, o + n * 2, 48000 - n); }
    CK(n > 46000 && n < 49000, "un segundo de sonido");
    int cr = 0, dcha = 0; for (int i = 1; i < n; i++) { if ((o[i * 2] > 0) != (o[i * 2 - 2] > 0)) cr++; if (o[i * 2 + 1]) dcha++; }
    CK(cr > 860 && cr < 900, "440 Hz");
    CK(dcha == 0, "NR51: solo a la izquierda");
    /* la longitud lo apaga */
    gb_bus_esc(&G, 0xFF16, 0x3E); gb_bus_esc(&G, 0xFF19, 0xC6);                   /* 2 de longitud */
    gb_cuadro(&G); CK(!(gb_bus_lee(&G, 0xFF26) & 2), "la longitud apaga el canal");
    /* el de ruido */
    gb_bus_esc(&G, 0xFF25, 0x88); gb_bus_esc(&G, 0xFF21, 0xF0); gb_bus_esc(&G, 0xFF22, 0x10); gb_bus_esc(&G, 0xFF23, 0x80);
    gb_saca(&G, o, 4096); gb_cuadro(&G); n = gb_saca(&G, o, 2048);
    int dist = 0; for (int i = 1; i < n; i++) if (o[i * 2] != o[i * 2 - 2]) dist++;
    CK(dist > 100, "ruido");
}

static uint8_t T[0x8000];
static void prueba_rom(const char *ruta)
{
    FILE *f = fopen(ruta, "rb"); if (!f) { CK(0, "abrir el cartucho de prueba"); return; }
    uint32_t n = (uint32_t)fread(T, 1, sizeof T, f); fclose(f);
    CK(gb_cabecera_ok(T, n) && gb_es_color(T, n) == 1, "la cabecera del cartucho de prueba");
    for (int modo = 0; modo < 2; modo++) {
        memset(&G, 0, sizeof G);
        CK(gb_carga(&G, T, n, modo, ruta) == 0, "carga el cartucho de prueba");
        G.destino = G.pantalla; gb_pon_salida(&G, 48000);
        static int16_t o[8192];
        for (int i = 0; i < 60; i++) { gb_cuadro(&G); gb_saca(&G, o, 4096); }
        CK(G.wram[4] == (modo ? 0x11 : 0x01), "A al arrancar dice que consola es");
        CK(G.wram[0] >= 57 && G.wram[0] <= 60, "una interrupcion por cuadro");
        CK(G.wram[1] >= 14 && G.wram[1] <= 16, "el temporizador: 16 por segundo");
        uint32_t c1 = modo ? 0xFF0000 : G.paleta_dmg[1], c0 = modo ? 0xFFFFFF : G.paleta_dmg[0], cs = modo ? 0x00FF00 : G.paleta_dmg[3];
        CK(G.pantalla[0] == c1 && G.pantalla[4] == c0, modo ? "el fondo de la Color" : "el fondo de la Game Boy");
        CK(G.pantalla[72 * GB_ANCHO + 80] == cs && G.pantalla[79 * GB_ANCHO + 87] == cs && G.pantalla[80 * GB_ANCHO + 80] != cs, "el sprite");
        G.botones = GB_IZQ | GB_START; gb_cuadro(&G);
        CK((G.wram[2] & 15) == 0x0D && (G.wram[3] & 15) == 0x07, "el programa lee el mando");
        int k = gb_saca(&G, o, 4096), cr = 0; for (int i = 1; i < k; i++) if ((o[i * 2] > 0) != (o[i * 2 - 2] > 0)) cr++;
        CK(k > 700 && cr > 10 && cr < 20, "el tono");
        static uint8_t e1[sizeof(struct gb) + 64];
        uint32_t t = gb_estado_guarda(&G, e1, sizeof e1);
        CK(t == gb_estado_tam(), "guardar");
        uint8_t c0r = G.wram[0];
        for (int i = 0; i < 4; i++) gb_cuadro(&G);
        CK(gb_estado_carga(&G, e1, t) == 0 && G.wram[0] == c0r, "cargar vuelve atras");
        gb_cuadro(&G); CK(G.wram[0] == (uint8_t)(c0r + 1), "y sigue");
        e1[0] ^= 1; CK(gb_estado_carga(&G, e1, t) != 0, "una partida ajena no se carga");
    }
    CK(EMU_GB.reconoce("a.gb", T, 0x150, n) == 2 && EMU_GBC.reconoce("a.gb", T, 0x150, n) == 0, ".gb: la Game Boy");
    CK(EMU_GBC.reconoce("a.gbc", T, 0x150, n) == 2 && EMU_GB.reconoce("a.gbc", T, 0x150, n) == 0, ".gbc: la Color");
    T[0x143] = 0xC0; CK(emu_detecta("a.gb", T, 0x150, n) == &EMU_GBC, "un .gb solo para la Color va a la Color"); T[0x143] = 0x80;
}

/* las de Blargg, si se dan (no van en el repositorio) */
static void blargg(const char *dir)
{
    static const char *const P[] = { "cpu_instrs/cpu_instrs.gb", "mem_timing/mem_timing.gb", "halt_bug.gb", 0 };
    static uint8_t r[1 << 20];
    for (int k = 0; P[k]; k++) {
        char ruta[512]; snprintf(ruta, sizeof ruta, "%s/%s", dir, P[k]);
        FILE *f = fopen(ruta, "rb"); if (!f) { printf("   (no esta %s)\n", ruta); continue; }
        uint32_t n = (uint32_t)fread(r, 1, sizeof r, f); fclose(f);
        memset(&G, 0, sizeof G); gb_carga(&G, r, n, -1, ruta); G.destino = G.pantalla;
        char sal[2048]; int ns = 0; sal[0] = 0;
        for (int fr = 0; fr < 4000 && !strstr(sal, "Passed") && !strstr(sal, "Failed"); fr++) {
            G.cuadro_listo = 0; int c = 0;
            while (!G.cuadro_listo && c < 80000) { int32_t s0 = G.serie; c += gb_paso(&G); if (G.serie > s0 && ns < 2047) { sal[ns++] = (char)G.io[1]; sal[ns] = 0; } }
            sal[ns] = 0;
            if (k == 2 && fr == 300) break;
        }
        if (k == 2) {                                                   /* este lo dice en la pantalla: la fila de Passed */
            const uint32_t *f129 = &G.pantalla[129 * GB_ANCHO];       /* la P de Passed tiene el lado derecho; la F de Failed no */
            CK(f129[1] == f129[5] && f129[3] != f129[1] && f129[1] != f129[0], "Blargg halt_bug");
        } else CK(strstr(sal, "Passed") != 0, P[k]);
    }
}

int main(int argc, char **argv)
{
    prueba_cpu();
    prueba_mbc();
    prueba_tiempo();
    prueba_imagen();
    prueba_sonido();
    if (argc > 1) prueba_rom(argv[1]);
    if (argc > 2) blargg(argv[2]);
    printf("%s  Game Boy (707): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok", checks, fails);
    return fails ? 1 : 0;
}
