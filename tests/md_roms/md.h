#include <stdint.h>
#define VDP_DATA (*(volatile uint16_t *)0xC00000)
#define VDP_CTRL (*(volatile uint16_t *)0xC00004)
#define VDP_CTRL32 (*(volatile uint32_t *)0xC00004)
#define VDP_HV (*(volatile uint16_t *)0xC00008)
#define PSG (*(volatile uint8_t *)0xC00011)
static inline void vreg(int r, int v) { VDP_CTRL = (uint16_t)(0x8000 | r << 8 | (v & 0xFF)); }
static inline void vram_dir(uint16_t a) { VDP_CTRL32 = 0x40000000u | ((uint32_t)(a & 0x3FFF) << 16) | (a >> 14); }
static inline void cram_dir(uint16_t a) { VDP_CTRL32 = 0xC0000000u | ((uint32_t)(a & 0x3FFF) << 16) | (a >> 14); }
static inline void vsram_dir(uint16_t a) { VDP_CTRL32 = 0x40000010u | ((uint32_t)(a & 0x3FFF) << 16) | (a >> 14); }
static inline void vram_lee_dir(uint16_t a) { VDP_CTRL32 = 0x00000000u | ((uint32_t)(a & 0x3FFF) << 16) | (a >> 14); }
static inline void dma_vram(uint16_t dst, const void *src, uint16_t palabras)
{
    uint32_t s = (uint32_t)src >> 1;
    vreg(1, 0x74); vreg(15, 2);
    vreg(19, palabras & 0xFF); vreg(20, palabras >> 8);
    vreg(21, s & 0xFF); vreg(22, (s >> 8) & 0xFF); vreg(23, (s >> 16) & 0x7F);
    VDP_CTRL32 = 0x40000080u | ((uint32_t)(dst & 0x3FFF) << 16) | (dst >> 14);
}
static inline void dma_cram(uint16_t dst, const void *src, uint16_t palabras)
{
    uint32_t s = (uint32_t)src >> 1;
    vreg(15, 2); vreg(19, palabras & 0xFF); vreg(20, palabras >> 8);
    vreg(21, s & 0xFF); vreg(22, (s >> 8) & 0xFF); vreg(23, (s >> 16) & 0x7F);
    VDP_CTRL32 = 0xC0000080u | ((uint32_t)(dst & 0x3FFF) << 16) | (dst >> 14);
}
static inline void dma_fill(uint16_t dst, uint16_t bytes, uint8_t valor)
{
    vreg(1, 0x74); vreg(15, 1); vreg(19, bytes & 0xFF); vreg(20, bytes >> 8); vreg(23, 0x80);
    VDP_CTRL32 = 0x40000080u | ((uint32_t)(dst & 0x3FFF) << 16) | (dst >> 14);
    VDP_DATA = (uint16_t)(valor << 8 | valor);
    while (VDP_CTRL & 2) ;
    vreg(15, 2);
}
static inline void dma_copia(uint16_t dst, uint16_t src, uint16_t bytes)
{
    vreg(1, 0x74); vreg(15, 1); vreg(19, bytes & 0xFF); vreg(20, bytes >> 8); vreg(21, src & 0xFF); vreg(22, src >> 8); vreg(23, 0xC0);
    VDP_CTRL32 = 0x000000C0u | ((uint32_t)(dst & 0x3FFF) << 16) | (dst >> 14);
    while (VDP_CTRL & 2) ;
    vreg(15, 2);
}
#define PAD1_DATA (*(volatile uint8_t *)0xA10003)
#define PAD1_CTRL (*(volatile uint8_t *)0xA10009)
#define Z80_BUSREQ (*(volatile uint16_t *)0xA11100)
#define Z80_RESET (*(volatile uint16_t *)0xA11200)
#define Z80_RAM ((volatile uint8_t *)0xA00000)
