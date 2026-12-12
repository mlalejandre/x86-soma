/* SOMA_718_MD_FLUIDEZ: la Mega Drive con mucho en pantalla.
 *  - el cartucho de prueba (tests/md_rom_718.py: 80 sprites que se mueven y dos DMA por cuadro en la interrupcion V) avanza un cuadro
 *    del juego por cada cuadro de la consola y a su 68000 le queda casi todo el cuadro (antes la DMA se cobraba como si fuese con
 *    imagen y le quedaba un 16 %: los juegos con muchos objetos se ralentizaban);
 *  - lo que para la DMA a la 68000 segun donde ocurre: borrado vertical, con imagen, imagen apagada, VRAM o CRAM, y una DMA que
 *    empieza en el borrado y sigue con imagen;
 *  - la imagen del cartucho (huella fijada al hacer el parche: el VDP nuevo y el de antes se compararon punto a punto en 20 000
 *    lineas al azar, con todos los registros, la VRAM y los sprites al azar, y salieron iguales).
 *    ./test_md_718 cartucho.md */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "md_core.h"

static int ok_n, mal_n;
#define OK(c, m) do { if (c) ok_n++; else { mal_n++; printf("FALLO: %s (linea %d)\n", m, __LINE__); } } while (0)

static uint8_t g_rom[MD_ROM_MAX];
static struct md M;

static uint32_t huella(const uint32_t *p, uint32_t n) { uint32_t h = 2166136261u; for (uint32_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; } return h; }
static uint32_t vueltas(void) { return (uint32_t)M.ram[2] << 24 | (uint32_t)M.ram[3] << 16 | (uint32_t)M.ram[4] << 8 | M.ram[5]; }

/* lo que cuesta una DMA de n palabras desde la 68000, empezando en la linea l (al principio de la linea) */
static int64_t dma(int l, uint32_t n, int destino_vram, int imagen, int h40)
{
    md_reinicia(&M);
    M.vdp.reg[1] = (uint8_t)(0x14 | (imagen ? 0x40 : 0));          /* modo 5, DMA permitida */
    M.vdp.reg[12] = (uint8_t)(h40 ? 0x81 : 0x00);
    M.vdp.reg[15] = 2;
    M.vdp.linea = l; M.lineas_hechas = l; M.mclk_linea = (int64_t)l * 3420; M.mclk_68k = M.mclk_linea;
    md_esc16(&M, 0xC00004, (uint16_t)(0x9300 | (n & 0xFF)));
    md_esc16(&M, 0xC00004, (uint16_t)(0x9400 | ((n >> 8) & 0xFF)));
    md_esc16(&M, 0xC00004, 0x9500); md_esc16(&M, 0xC00004, 0x9680); md_esc16(&M, 0xC00004, 0x977F);   /* desde la RAM (0xFF0000) */
    int64_t t0 = M.mclk_68k;
    md_esc16(&M, 0xC00004, destino_vram ? 0x4000 : 0xC000);
    md_esc16(&M, 0xC00004, 0x0080);
    return M.mclk_68k - t0;
}

int main(int argc, char **argv)
{
    if (argc < 2) { printf("uso: test_md_718 cartucho.md\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { printf("no se puede abrir %s\n", argv[1]); return 2; }
    uint32_t n = (uint32_t)fread(g_rom, 1, sizeof g_rom, f); fclose(f);
    M.son.frec_salida = 48000;
    OK(md_carga(&M, g_rom, n, -1) == 0, "el cartucho de prueba carga");

    /* ---- el juego con 80 sprites y 2368 palabras de DMA por cuadro */
    for (int i = 0; i < 120; i++) { md_cuadro(&M); M.son.n = 0; }
    int cu = M.ram[0] << 8 | M.ram[1];
    OK(cu >= 119 && cu <= 120, "un cuadro del juego por cada cuadro de la consola (no se ralentiza)");
    uint32_t vu = vueltas();                                         /* 34 ciclos por vuelta; un cuadro NTSC son ~128 000 */
    printf("   vueltas por cuadro: %u (%u%% de la 68000 libre)\n", vu, vu * 34u * 100u / 128000u);
    OK(vu >= 3150 && vu <= 3760, "a la 68000 le queda casi todo el cuadro (la DMA va en el borrado vertical, deprisa)");
    uint32_t h = huella(M.pantalla, VDP_ANCHO * VDP_ALTO);
    printf("   huella de la imagen: %08x\n", h);
    OK(h == 0x1bdb8d85u, "la imagen de los 80 sprites es la de siempre");

    /* ---- lo que para la DMA a la 68000 */
    int64_t vb = dma(230, 1000, 1, 1, 1), act = dma(20, 100, 1, 1, 1), apag = dma(20, 1000, 1, 0, 1);
    printf("   1000 palabras en el borrado: %lld; 100 con imagen: %lld; 1000 con la imagen apagada: %lld (reloj maestro)\n", (long long)vb, (long long)act, (long long)apag);
    OK(vb >= 1000 * 3420 / 102 - 3420 && vb <= 1000 * 3420 / 102 + 3420, "en el borrado vertical: ~102 palabras por linea a la VRAM (40 columnas)");
    OK(act >= 100 * 3420 / 9 - 3420 && act <= 100 * 3420 / 9 + 3420, "con imagen: 9 palabras por linea");
    OK(apag == vb, "con la imagen apagada, tan deprisa como en el borrado");
    int64_t cram = dma(20, 100, 0, 1, 1);
    OK(cram * 2 >= act - 3420 && cram * 2 <= act + 3420, "a la CRAM, el doble de deprisa (una palabra por hueco)");
    int64_t h32 = dma(230, 1000, 1, 1, 0);
    OK(h32 > vb, "en 32 columnas hay menos huecos que en 40");
    int64_t mixta = dma(260, 500, 1, 1, 1);                         /* NTSC: 262 lineas; 2 de borrado y el resto con imagen */
    OK(mixta > 2 * 3420 + (500 - 2 * 102) * 3420 / 9 - 2 * 3420 && mixta < 2 * 3420 + (500 - 2 * 102) * 3420 / 9 + 2 * 3420, "una DMA que empieza en el borrado y sigue con imagen paga cada parte a su precio");

    printf("test_md_718: %d comprobaciones, %d fallos\n", ok_n, mal_n);
    return mal_n ? 1 : 0;
}
