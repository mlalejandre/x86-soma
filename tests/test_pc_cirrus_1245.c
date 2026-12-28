/* SOMA_1245_PC_CIRRUS: la grafica Cirrus: las escenas de tests/asm/pc_cirrus_1245.asm (400 copias al azar en cada una) contra la imagen que dio tools/pc_prueba_cirrus.py cuando salio igual
 * que en QEMU; sus registros con valores al azar, sin salirse de la memoria; el bus PCI; las escrituras de la VGA de 16 colores contra la cuenta plano a plano; la TLB al cambiar de
 * paginas; y lo nuevo de la Sound Blaster 16: la identificacion por DMA y el MPU-401. */
#include <stdio.h>
#include <string.h>
#include "../src/apps/pc_maq.h"
static struct pc_maq M; static uint8_t RAM[(65536 + 4096) * 1024], D[8192]; static uint32_t px[PC_IMG_W * PC_IMG_H], sem = 7; static int mal;
#define OK(c, ...) do { if (!(c)) { mal++; printf("  MAL (%d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t az(void) { sem ^= sem << 13; sem ^= sem >> 17; sem ^= sem << 5; return sem; }
static int sec(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)x; (void)u; if (e || (l + n) * 512 > sizeof D) return -1; memcpy(b, D + l * 512, n * 512); return 0; }
static struct pc_perfil P;
static void arranca(int perfil, int escena, int ms)
{
    memset(&M, 0, sizeof M); M.sectores = sec; D[3] = (uint8_t)escena; P = PC_PERFILES[perfil]; P.ipms = 150000; pcm_disco(&M, 0, 2880, 1); pcm_enciende(&M, &P, RAM, (P.ram_kb + P.video_kb) * 1024u);
    for (int i = 0; i < ms / 10; i++) (void)pcm_corre(&M, 10000);
}
static void o8(uint32_t p, uint32_t v) { M.c.sal(&M, (uint16_t)p, v & 255, 1); }
static uint32_t i8(uint32_t p) { return M.c.ent(&M, (uint16_t)p, 1) & 255; }
static void gr(uint32_t i, uint32_t v) { o8(0x3CE, i); o8(0x3CF, v); }
static void sr(uint32_t i, uint32_t v) { o8(0x3C4, i); o8(0x3C5, v); }
static uint32_t pci(uint32_t dev, uint32_t r) { M.c.sal(&M, 0xCF8, 0x80000000u | dev << 11 | r, 4); return M.c.ent(&M, 0xCFC, 4); }
static void pci_e(uint32_t dev, uint32_t r, uint32_t v) { M.c.sal(&M, 0xCF8, 0x80000000u | dev << 11 | r, 4); M.c.sal(&M, 0xCFC, v, 4); }

static void vga16(void)                                          /* la VGA: 40000 escrituras y lecturas con los registros al azar */
{
    static uint8_t v[262144]; uint8_t pe[4] = { 0 }; int n = 0; arranca(PCP_TURBO, 0, 0); (void)pcv_modo(&M, 0x12, 1); memset(v, 0, sizeof v); memset(M.pestillo, 0, 4);
    for (int k = 0; k < 40000; k++) {
        if (!(k & 7)) { gr(az() % 9 == 6 ? 0 : az() % 9, 0); gr(0, az()); gr(1, az() & az()); gr(2, az()); gr(3, az() & 31); gr(4, az() & 3); gr(5, (az() & 11)); gr(7, az()); gr(8, az() & 1 ? 0xFF : az()); sr(2, az()); gr(6, 5); }
        uint32_t a = az() & 0xFF; const uint8_t *g = M.gc;
        if (az() & 1) {
            uint8_t r = M.c.lee(&M, 0xA0000 + a), q; memcpy(pe, v + a * 4, 4); if (g[5] & 8) { q = 0; for (int b = 0; b < 8; b++) { int si = 1; for (int p = 0; p < 4; p++) if (g[7] >> p & 1 && (pe[p] >> b & 1) != (g[2] >> p & 1)) si = 0; q |= (uint8_t)(si << b); } } else q = pe[g[4] & 3];
            n += r != q; continue;
        }
        uint8_t d = (uint8_t)az(), gi = g[3] & 7, r = (uint8_t)((d | d << 8) >> gi), mb = g[8]; M.c.esc(&M, 0xA0000 + a, d); if ((g[5] & 3) == 3) mb &= r;
        for (int p = 0; p < 4; p++) if (M.seq[2] >> p & 1) {
            uint8_t x = 0, *q = &v[a * 4 + (uint32_t)p]; switch (g[5] & 3) { case 0: x = g[1] >> p & 1 ? (g[0] >> p & 1 ? 255 : 0) : r; break; case 1: *q = pe[p]; continue; case 2: x = d >> p & 1 ? 255 : 0; break; default: x = g[0] >> p & 1 ? 255 : 0; }
            switch (g[3] >> 3 & 3) { case 1: x &= pe[p]; break; case 2: x |= pe[p]; break; case 3: x ^= pe[p]; break; default: break; }
            *q = (uint8_t)((x & mb) | (pe[p] & ~mb));
        }
    }
    OK(!n && !memcmp(v, M.vga, 1024), "la VGA de 16 colores: %d lecturas distintas, memoria %s", n, memcmp(v, M.vga, 1024) ? "distinta" : "igual");
}
/* un programita de modo real en 0600h, hasta el HLT */
static void corre(const uint8_t *k, uint32_t n) { memcpy(RAM + 0x600, k, n); M.c.parado = 0; M.c.fl &= ~(uint32_t)PF_I; pcc_salta_a(&M.c, 0, 0x600); for (int i = 0; i < 50 && !M.c.parado; i++) (void)pcm_corre(&M, 1000); }
static void tlb(void)                                            /* lo que se lee tras cambiar las tablas y CR3, con mas paginas que huecos se apuntan */
{
    arranca(PCP_TURBO, 0, 0); struct pcc *c = &M.c; uint32_t pd = 0x200000, n = 0; for (uint32_t i = 0; i < 1024; i++) { uint32_t e = 0; if (i < 2) e = (0x201000 + i * 4096) | 7; memcpy(RAM + pd + i * 4, &e, 4); }
    for (uint32_t v = 0; v < 6; v++) {
        for (uint32_t i = 0; i < 2048; i++) { uint32_t f = i < 256 || (i >= 0x200 && i < 0x203) ? i : 0x400 + ((i * 7 + v * 131) & 2047), e = f << 12 | 7; memcpy(RAM + 0x201000 + i * 4, &e, 4); }
        for (uint32_t f = 0x400; f < 0x400 + 2048; f++) memcpy(RAM + (f << 12), &f, 4);
        c->cr0 |= 0x80000001u; c->cr3 = pd; pcc_tlb_vacia(c);
        for (uint32_t t = 0; t < (v & 1 ? 3000u : 60u); t++) { uint32_t i = 0x400 + az() % 1024, q = pcc_l16(c, i << 12) | (uint32_t)pcc_l16(c, (i << 12) + 2) << 16; n += q != 0x400 + ((i * 7 + v * 131) & 2047); }
    }
    OK(!n, "la TLB: %u lecturas de la pagina vieja", n); c->cr0 &= ~0x80000001u; pcc_tlb_vacia(c);
}
static void al_azar(int perfil, uint32_t veces)
{
    static const uint16_t PU[] = { 0x3C0, 0x3C2, 0x3C4, 0x3C5, 0x3C6, 0x3C7, 0x3C8, 0x3C9, 0x3CE, 0x3CF, 0x3D4, 0x3D5, 0x3DA };
    arranca(perfil, 0, 0); (void)pcir_modo(&M, 0x5F); int w, h, pc = P.nivel >= PCN_486; if (pc) pci_e(2, 4, 7); uint32_t lfb = pcir_lfb(&M);
    for (uint32_t k = 0; k < veces; k++) {
        uint32_t r = az() % 100;
        if (r < 30) o8(PU[az() % 13], az()); else if (r < 50) { gr(az() % 0x3A, az()); if (!(az() & 3)) { gr(0x21, az() & 3); gr(0x23, az() & 1); gr(0x31, 2); } }
        else if (r < 60) sr(az() & 31, az()); else if (r < 66) { o8(0x3D4, az() & 1 ? az() % 0x19 : 0x19 + az() % 14); o8(0x3D5, az()); } else if (r < 68) { for (int i = 0; i < 4; i++) (void)i8(0x3C6); o8(0x3C6, az()); }
        else if (r < 80) M.c.esc(&M, 0xA0000 + az() % 0x20000, (uint8_t)az()); else if (r < 88) (void)M.c.lee(&M, 0xA0000 + az() % 0x20000);
        else if (r < 94) pcc_e8(&M.c, lfb + (az() & 1 ? az() % 0x2000000 : M.vga_n - az() % 300), (uint8_t)az()); else if (r < 98) (void)pcc_l8(&M.c, lfb + az() % 0x2000000); else (void)i8(PU[az() % 13]);
        if (!(k % 500)) { sr(6, 0x12); sr(7, az() & 15); pcir_mira(&M); pcm_imagen(&M, px, &w, &h, 0); OK(w > 0 && h >= 0 && w <= PC_IMG_W && h <= PC_IMG_H, "imagen de %dx%d", w, h); if (!(k % 5000)) (void)pcir_modo(&M, az() & 127); }
    }
}
int main(void)
{
    static const struct { uint8_t e; uint32_t h; } S[] = { { 0, 0xEA96522D }, { 1, 0x61BA419E }, { 2, 0xACCAF934 }, { 4, 0xF1E489CF } };
    FILE *f = fopen("tests/pc_cirrus_1245.dat", "rb"); if (!f || fread(D, 1, sizeof D, f) < 1024) { puts("test_pc_cirrus_1245: falta tests/pc_cirrus_1245.dat"); return 1; }
    fclose(f);
    for (unsigned k = 0; k < sizeof S / sizeof S[0]; k++) {
        arranca(PCP_TURBO, S[k].e, 2500); int w, h; pcm_imagen(&M, px, &w, &h, 0); uint32_t c = 0x811C9DC5u; for (int i = 0; i < w * h; i++) c = (c ^ px[i]) * 0x01000193u;
        OK(w == 640 && h == 480 && c == S[k].h, "escena %d: %dx%d, %08X", S[k].e, w, h, c);
        if (!k) { static uint32_t p2[640 * 480]; int n = 0; memcpy(p2, px, sizeof p2); arranca(PCP_VGA, S[k].e, 2500); pcm_imagen(&M, px, &w, &h, 0); for (int i = 0; i < 640 * 480; i++) n += p2[i] != px[i];
            OK(w == 640 && h == 480 && n <= 32 * 32, "la del 386: %d puntos distintos", n); }      /* con 1 MB, la prueba no llega a los dibujos del puntero */
    }
    vga16(); tlb(); for (int i = 0; i < 3; i++) al_azar(i == 0 ? PCP_VGA : i == 1 ? PCP_GOLD : PCP_TURBO, 60000);
    /* el bus PCI: la encuentra, dice cuanto ocupa y se cambia de sitio */
    arranca(PCP_GOLD, 0, 0); OK(pci(2, 0) == 0x00B81013 && pci(2, 8) >> 16 == 0x0300, "PCI: %08X %08X", pci(2, 0), pci(2, 8)); { uint32_t b = pci(2, 16); pci_e(2, 16, 0xFFFFFFFF); OK((pci(2, 16) & 0xFFFFFFF0) == 0xFE000000, "PCI: tamano %08X", pci(2, 16)); pci_e(2, 16, 0xD0000000); pci_e(2, 4, 3);
      (void)pcir_modo(&M, 0x5F); pcc_e8(&M.c, 0xD0000123, 0x5A); OK(M.vga[0x123] == 0x5A, "PCI: la memoria en su sitio nuevo"); pci_e(2, 4, 0); pcc_e8(&M.c, 0xD0000123, 0xA5); OK(M.vga[0x123] == 0x5A, "PCI: apagada"); pci_e(2, 16, b); }
    /* la Sound Blaster 16: E2h por DMA, el MPU-401 y su aviso */
    arranca(PCP_GOLD, 0, 0); { static const uint8_t K[] = { 0xFA, 0xB0, 5, 0xE6, 0x0A, 0xE6, 0x0C, 0xB0, 0x45, 0xE6, 0x0B, 0xB0, 0, 0xE6, 2, 0xB0, 0x10, 0xE6, 2, 0xB0, 1, 0xE6, 0x83, 0xB0, 3, 0xE6, 3, 0xB0, 0, 0xE6, 3, 0xB0, 1, 0xE6, 0x0A, 0xF4 }; corre(K, sizeof K);
      uint8_t q[4], a = 0xAA, x = 0x96; static const uint8_t E[4] = { 0x3C, 0xC5, 0x00, 0xFF }; for (int i = 0; i < 4; i++) { o8(0x22C, 0xE2); o8(0x22C, E[i]); int s = x; for (int b = 0; b < 8; b++) if (E[i] >> b & 1) s += x >> b & 1 ? -(1 << b) : 1 << b; a = (uint8_t)(a + s); q[i] = a; x = (uint8_t)(x >> 2 | x << 6); }
      OK(!memcmp(RAM + 0x11000, q, 4), "E2h: %02X %02X %02X %02X", RAM[0x11000], RAM[0x11001], RAM[0x11002], RAM[0x11003]); }
    o8(0x331, 0xFF); OK(!(i8(0x331) & 0xC0) && (o8(0x224, 0x82), i8(0x225) & 4) && i8(0x330) == 0xFE && (i8(0x331) & 0x80) && !(i8(0x225) & 4), "MPU-401: el reinicio"); o8(0x331, 0x3F); OK(i8(0x330) == 0xFE, "MPU-401: el modo UART"); o8(0x331, 0xFF); OK(i8(0x331) & 0x80, "MPU-401: desde el UART no contesta");
    o8(0x22C, 0x08); o8(0x22C, 3); OK(i8(0x22A) == 0x18, "orden 08h"); arranca(PCP_VGA, 0, 0);
    { static const uint8_t N[] = { 0xC0, 73, 0x90, 69, 100 }; o8(0x331, 0x3F); OK(i8(0x330) == 0xFE, "MPU-401 en el 386"); for (uint32_t i = 0; i < sizeof N; i++) { OK(!(i8(0x331) & 0x40), "sitio para otro"); o8(0x330, N[i]); }      /* SOMA_1268_MIDI: y suena */
      M.son.n = 0; pcs_hasta(&M, M.son.t + PC_HZ / 10); int alto = 0; for (uint32_t i = 0; i < M.son.n * 2; i++) if (M.son.buf[i] > alto) alto = M.son.buf[i]; OK(alto > 800, "una nota por el MPU-401"); }
    arranca(PCP_CLASSIC, 0, 0); OK(i8(0x331) == 0xFF, "el 8086 no lleva MPU-401");
    printf("test_pc_cirrus_1245: %s\n", mal ? "MAL" : "OK"); return mal != 0;
}
