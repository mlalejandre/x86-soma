/* SOMA_1214_PC_SVGA: la SVGA y su BIOS VESA: los modos de tests/asm/pc_svga_1214.asm (pintados por la ventana de 64 KB) contra la cuenta de cada punto, la memoria
 * seguida en E0000000h, paginas, paleta, guardar y recuperar, y el interfaz de 32 bits. Con QEMU se compara en tools/pc_prueba_vga.py svga. */
#include <stdio.h>
#include <string.h>
#include "../src/apps/pc_maq.h"
static struct pc_maq M; static uint8_t RAM[(32768 + 4096) * 1024], D[8192]; static uint32_t px[PC_IMG_W * PC_IMG_H]; static int mal;
#define OK(c, ...) do { if (!(c)) { mal++; printf("  MAL (%d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int sec(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)x; (void)u; if (e || (l + n) * 512 > sizeof D) return -1; memcpy(b, D + l * 512, n * 512); return 0; }
static struct pc_perfil P;
static void arranca(int escena, int ms)
{
    memset(&M, 0, sizeof M); M.sectores = sec; D[3] = (uint8_t)escena; P = PC_PERFILES[PCP_TURBO]; P.ipms = 150000; pcm_disco(&M, 0, 2880, 1); pcm_enciende(&M, &P, RAM, sizeof RAM);
    for (int i = 0; i < ms / 10; i++) (void)pcm_corre(&M, 10000);
}
/* INT 10h desde un programa: los registros van y vuelven en M.c.r; ES:DI, en 2000:0000 */
static uint32_t vesa(uint32_t ax, uint32_t bx, uint32_t cx, uint32_t dx)
{
    static const uint8_t K[] = { 0xCD, 0x10, 0xFA, 0xF4 }; struct pcc *c = &M.c; memcpy(RAM + 0x600, K, 4);
    c->r[PC_AX].d = ax; c->r[PC_BX].d = bx; c->r[PC_CX].d = cx; c->r[PC_DX].d = dx; c->r[PC_DI].d = 0; c->s[PC_ES].sel = 0x2000; c->s[PC_ES].base = 0x20000; c->parado = 0; c->fl |= PF_I; pcc_salta_a(c, 0, 0x600);
    for (int i = 0; i < 20 && !(c->parado && !(c->fl & PF_I)); i++) (void)pcm_corre(&M, 5000);
    return c->r[PC_AX].w;
}
static uint32_t l16(uint32_t a) { return pcc_l16(&M.c, a); }
static uint32_t l32(uint32_t a) { return l16(a) | l16(a + 2) << 16; }
static uint32_t e5(uint32_t v) { v &= 31; return v << 3 | v >> 2; }
int main(void)
{
    static const struct { int w, h, b, e; } S[] = { { 640, 480, 8, 0 }, { 1280, 1024, 8, 3 }, { 800, 600, 4, 4 }, { 1024, 768, 4, 5 }, { 320, 200, 15, 6 }, { 640, 480, 16, 9 }, { 640, 480, 24, 10 }, { 640, 480, 32, 13 } };
    FILE *f = fopen("tests/pc_svga_1214.dat", "rb"); if (!f || fread(D, 1, sizeof D, f) < 1024) { puts("test_pc_svga_1214: falta tests/pc_svga_1214.dat"); return 1; }
    fclose(f);
    for (unsigned k = 0; k < sizeof S / sizeof S[0]; k++) {
        arranca(S[k].e, 2500); int w, h, n = 0; pcm_imagen(&M, px, &w, &h, 0); OK(w == S[k].w && h == S[k].h && M.sv.on, "escena %d: %dx%d", S[k].e, w, h);
        if (w != S[k].w || h != S[k].h) continue;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            uint32_t v = 0, r = (uint32_t)x & 255, g = (uint32_t)y & 255, b = (uint32_t)(x + y) & 255;
            if (S[k].b == 8) { const uint8_t *d = &M.dac[((((uint32_t)y >> 2) + (uint32_t)x) ^ (uint32_t)y) % 256 * 3]; v = (uint32_t)(d[0] << 2 | d[0] >> 4) << 16 | (uint32_t)(d[1] << 2 | d[1] >> 4) << 8 | (uint32_t)(d[2] << 2 | d[2] >> 4); }
            else if (S[k].b == 4) { uint32_t t = ((uint32_t)(x / 8 & 255) * 17 + (uint32_t)y) & 255, i = 0; for (int p = 0; p < 4; p++) i |= ((t << p | t >> (8 - p)) >> (7 - (x & 7)) & 1) << p;
                i = i == 6 ? 0x14 : i < 8 ? i : i + 0x30; const uint8_t *d = &M.dac[i * 3]; v = (uint32_t)(d[0] << 2 | d[0] >> 4) << 16 | (uint32_t)(d[1] << 2 | d[1] >> 4) << 8 | (uint32_t)(d[2] << 2 | d[2] >> 4); }
            else if (S[k].b == 15) v = e5(r >> 3) << 16 | e5(g >> 3) << 8 | e5(b >> 3); else if (S[k].b == 16) v = e5(r >> 3) << 16 | (g >> 2 << 2 | g >> 6) << 8 | e5(b >> 3); else v = r << 16 | g << 8 | b;
            n += v != px[y * w + x];
        }
        OK(!n, "escena %d: %d puntos distintos", S[k].e, n);
    }
    arranca(17, 2500); OK(M.sv.on && M.sv.dac8 && M.sv.paso == 1024 && M.sv.ini == 50 * 1024 + 104 && M.dac[5 * 3 + 2] == 5 && M.dac[5 * 3 + 1] == 250, "4F06h a 4F09h: paso %u, principio %u", M.sv.paso, M.sv.ini);
    /* las funciones, una a una */
    OK(vesa(0x4F02, 0x4101, 0, 0) == 0x4F && M.sv.on && M.sv.w == 640, "4F02h"); OK(vesa(0x4F03, 0, 0, 0) == 0x4F && M.c.r[PC_BX].w == 0x4101, "4F03h: %X", M.c.r[PC_BX].w);
    OK(vesa(0x4F01, 0, 0x101, 0) == 0x4F && l32(0x20028) == 0xE0000000u && l16(0x20010) == 640, "4F01h");
    pcc_e16(&M.c, 0xE0000000u + 640 * 3 + 5, 0x0201); { int w, h; pcm_imagen(&M, px, &w, &h, 0); OK(px[640 * 3 + 5] == 0x0000A8 || px[640 * 3 + 5] == 0x0000AA, "memoria seguida: %06X (%u, dac %u %u %u, ini %u, paso %u)", px[640 * 3 + 5], M.vga[640 * 3 + 5], M.dac[3], M.dac[4], M.dac[5], M.sv.ini, M.sv.paso); }
    OK(vesa(0x4F05, 0, 0, 4) == 0x4F && M.sv.banco == 4, "4F05h"); pcc_e8(&M.c, 0xA0010, 77); OK(M.vga[4 * 65536 + 16] == 77, "ventana"); OK(vesa(0x4F05, 0, 0, 64) == 0x14F, "ventana que no hay");
    OK(vesa(0x4F07, 0, 0, 480) == 0x4F && M.sv.ini == 480 * 640, "4F07h"); OK(vesa(0x4F07, 0x80, 0, 0) == 0x4F && M.sv.ini == 0, "4F07h en el retrazo"); OK(vesa(0x4F07, 0, 0, 65000) == 0x14F, "4F07h, fuera");
    { uint32_t n; OK(vesa(0x4F04, 0, 15, 0) == 0x4F, "4F04h"); n = M.c.r[PC_BX].w * 64u; OK(n > 900 && n < 4096, "4F04h: %u", n); OK(vesa(0x4F04, 0x100, 15, 1) == 0x4F, "guardar");
      OK(vesa(0x0003, 0, 0, 0) != 1 && !M.sv.on && M.modo == 3, "texto"); OK(vesa(0x4F04, 0x100, 15, 2) == 0x4F && M.sv.on && M.sv.w == 640 && M.gc[6] == 5, "recuperar"); }
    OK(vesa(0x4F02, 0x0003, 0, 0) == 0x4F && !M.sv.on, "4F02h con un modo de siempre"); OK(vesa(0x4F02, 0x17F, 0, 0) == 0x14F, "un modo que no hay");
    { static const char s[] = "VBE2"; memcpy(RAM + 0x20000, s, 4); OK(vesa(0x4F00, 0, 0, 0) == 0x4F && !memcmp(RAM + 0x20000, "VESA", 4) && l16(0x20004) == 0x200 && l16(0x20012) == 64, "4F00h: %u", l16(0x20012)); }
    /* el interfaz de modo protegido: las rutinas, en un segmento de 32 bits hecho a mano */
    OK(vesa(0x4F0A, 0, 0, 0) == 0x4F && M.c.r[PC_CX].w > 100, "4F0Ah"); OK(vesa(0x4F02, 0x4101, 0, 0) == 0x4F, "4F02h");
    { struct pcc *c = &M.c;
      static const uint8_t K[] = { 0xE8, 0, 0, 0, 0, 0xFA, 0xF4 }; static const uint8_t G[24] = { 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF, 0, 0, 0, 0x9A, 0xCF, 0, 0xFF, 0xFF, 0, 0, 0, 0x92, 0xCF, 0 };
      static const uint8_t A[] = { 0xFA, 0x0F, 0x01, 0x16, 0x00, 0x07, 0x0F, 0x20, 0xC0, 0x0C, 1, 0x0F, 0x22, 0xC0, 0x66, 0xEA, 0x00, 0x09, 0, 0, 8, 0 };        /* LGDT [0700h], CR0.PE, salto lejano a 8:00000900h */
      for (int k = 0; k < 2; k++) {
          memcpy(RAM + 0x8000, M.rom + 0x8150, 200); uint32_t en = RAM[0x8000 + k * 2] | (uint32_t)RAM[0x8001 + k * 2] << 8, d; memcpy(RAM + 0x700, "\27\0\0\11\0\0", 6); RAM[0x702] = 0x40; RAM[0x703] = 7; memcpy(RAM + 0x740, G, 24); memcpy(RAM + 0x600, A, sizeof A);
          memcpy(RAM + 0x900, K, sizeof K); d = 0x8000 + en - 0x905; memcpy(RAM + 0x901, &d, 4);
          c->r[PC_BX].d = 0; c->r[PC_CX].d = 0x4000; c->r[PC_DX].d = k ? 1 : 3; c->r[PC_SP].d = 0x7000; c->s[PC_SS].base = 0; c->s[PC_DS].base = 0; c->parado = 0; pcc_salta_a(c, 0, 0x600); (void)pcm_corre(&M, 5000);
          if (k) OK(M.sv.ini == 0x14000 * 4, "principio desde 32 bits: %X", M.sv.ini); else OK(M.sv.banco == 3, "ventana desde 32 bits: %u", M.sv.banco);
          pcm_reinicia(&M); for (int i = 0; i < 100; i++) (void)pcm_corre(&M, 10000);
          (void)vesa(0x4F02, 0x4101, 0, 0);
      } }
    if (mal) { puts("test_pc_svga_1214: MAL"); return 1; }
    puts("test_pc_svga_1214: OK (VESA 2.0: 8 modos de 4 a 32 bits punto por punto, ventana, memoria seguida, paginas, paleta, guardar y el interfaz de 32 bits)");
    return 0;
}
