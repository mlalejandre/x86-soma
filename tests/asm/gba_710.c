/* SOMA_710_GBA: el cartucho de prueba de la Game Boy Advance (arm-none-eabi-gcc, en Thumb). */
#include <stdint.h>
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))
volatile uint32_t cuadros, tiempos;
volatile uint32_t resultados[16];
extern void irq_juego(void);
static const char guarda[] __attribute__((used, aligned(4))) = "SRAM_V113";
static const uint8_t lz[] __attribute__((aligned(4))) = { 0x10, 16, 0, 0, 0x08, 'S', 'O', 'M', 'A', 0x90, 0x03 };   /* SOMA y 12 copiados: SOMA x 4 */
static int8_t onda[64] __attribute__((aligned(4)));
static inline uint32_t swi_div(int32_t a, int32_t b) { register int32_t r0 asm("r0") = a; register int32_t r1 asm("r1") = b; asm volatile("swi 6" : "+r"(r0), "+r"(r1) :: "r3"); return (uint32_t)r0; }
static inline uint32_t swi_raiz(uint32_t a) { register uint32_t r0 asm("r0") = a; asm volatile("swi 8" : "+r"(r0) :: "r1", "r3"); return r0; }
static inline void swi_lz77(const void *o, void *d) { register const void *r0 asm("r0") = o; register void *r1 asm("r1") = d; asm volatile("swi 0x11" : "+r"(r0), "+r"(r1) :: "r2", "r3", "memory"); }
static inline void swi_vblank(void) { asm volatile("swi 5" ::: "r0", "r1", "r2", "r3", "memory"); }
void principal(void)
{
    /* paleta: el fondo azul, el color 1 rojo; sprites: el 1 verde */
    R16(0x05000000) = 0x7C00; R16(0x05000002) = 0x001F; R16(0x05000202) = 0x03E0;
    /* la casilla 1 de BG0 (4 bits): la mitad izquierda del color 1 */
    for (int f = 0; f < 8; f++) R32(0x06000000 + 32 + f * 4) = 0x00001111;
    /* el mapa de BG0 en el bloque 31: todo la casilla 1 */
    for (int i = 0; i < 1024; i++) R16(0x0600F800 + i * 2) = 1;
    R16(0x04000008) = 31 << 8;                                   /* BG0CNT */
    /* el sprite 0: 8x8 del color 1 en (100, 60) */
    for (int f = 0; f < 8; f++) R32(0x06010000 + 32 + f * 4) = 0x11111111;
    R16(0x07000000) = 60; R16(0x07000002) = 100; R16(0x07000004) = 1;
    for (int i = 1; i < 128; i++) R16(0x07000000 + i * 8) = 0x200;   /* los demas, apagados */
    R16(0x04000000) = 0x1140;                                    /* modo 0, BG0, sprites, 1D */
    /* las cuentas de la BIOS */
    resultados[0] = swi_div(-1000, 7);
    resultados[1] = swi_raiz(1000000);
    static uint8_t destino[20];
    swi_lz77(lz, destino);
    resultados[2] = destino[0] | destino[1] << 8 | destino[2] << 16 | (uint32_t)destino[3] << 24;
    resultados[3] = destino[8] | destino[15] << 8;
    /* la DMA 3: 16 palabras */
    static uint32_t org[16], dst[16]; for (int i = 0; i < 16; i++) org[i] = 0x1000u + (uint32_t)i;
    R32(0x040000D4) = (uint32_t)org; R32(0x040000D8) = (uint32_t)dst; R32(0x040000DC) = 16 | 0x84000000u;
    resultados[4] = dst[15];
    /* la SRAM */
    *(volatile uint8_t *)0x0E000010 = 0x5A; resultados[5] = *(volatile uint8_t *)0x0E000010;
    /* el sonido: el canal 2 de la Game Boy a 440 Hz y Direct Sound A con una onda cuadrada de 64 muestras por el temporizador 1 */
    R16(0x04000084) = 0x80;                                      /* SOUNDCNT_X: encendido */
    R16(0x04000080) = 0x2277;                                    /* el canal 2 a los dos lados, volumen 7 */
    R16(0x04000068) = 0xF080;                                    /* duty 50 %, volumen 15 */
    R16(0x0400006C) = 0x8000 | 1750;                             /* 131072 / (2048 - 1750) = 440 Hz */
    for (int i = 0; i < 64; i++) onda[i] = i < 32 ? 100 : -100;
    R16(0x04000082) = 0x0B0E | 0x0400;                           /* PSG al 100 %, A al 100 % a los dos lados, temporizador 1, vaciar */
    R32(0x040000BC) = (uint32_t)onda; R32(0x040000C0) = 0x040000A0;
    R16(0x040000C6) = 0xB640;                                    /* DMA1: repetir, 32 bits, sonido, origen creciente */
    R16(0x04000104) = 0x10000 - 595; R16(0x04000106) = 0x80;      /* 16777216 / 595 = 28197 muestras por segundo: 440 Hz con 64 */
    /* las interrupciones: el retrazado y el temporizador 0 (cada 1/256 s) */
    R32(0x03007FFC) = (uint32_t)irq_juego;
    R16(0x04000100) = 0x10000 - 65536 / 4; R16(0x04000102) = 0xC1;   /* /64, IRQ: 16777216 / 64 / 16384 = 16 por segundo */
    R16(0x04000004) = 8;                                         /* DISPSTAT: IRQ del retrazado */
    R16(0x04000200) = 1 | 8; R16(0x04000208) = 1;
    for (;;) {
        swi_vblank();
        resultados[6] = R16(0x04000130);
        resultados[7] = cuadros; resultados[8] = tiempos;
    }
}
