/* SOMA_1221_PC_VOODOO: una aceleradora 3D como la 3dfx Voodoo Graphics (SST-1) de 1996, en el bus PCI del Pentium: 2 MB de imagen y 2 MB de texturas.
 * Todo por programa y con enteros: registros en memoria, triangulos, texturas con filtro y perspectiva, niebla, mezcla y profundidad.
 * La tarjeta de verdad llevaba un cable: la VGA pasa a su traves y, cuando un juego la enciende, en el monitor sale ella. Aqui igual (pcz_sale). */
#ifndef SOMA_PC_VUDU_H
#define SOMA_PC_VUDU_H
#include <stdint.h>
struct pc_maq;
#define PCZ_FB  (2u << 20)
#define PCZ_TEX (2u << 20)
#define PCZ_MEM (PCZ_FB + PCZ_TEX)
struct pcz_nivel { uint32_t base; uint16_t sm, tm; };
struct pc_vudu {
    uint8_t *fb, *tex;                                          /* 0: no hay tarjeta */
    uint32_t r[256];                                            /* los registros, por su numero (desplazamiento / 4) */
    uint32_t base, orden_pci, activa;                           /* donde esta en la memoria (BAR 0), y los registros de configuracion 04h y 40h */
    uint32_t pci_dir;                                           /* CF8h */
    int32_t ini[8], dx[8], dy[8];                               /* R G B Z A S T W: el valor en el vertice A y lo que cambia por punto. R, G, B y A, 12.12; Z, 20.12; S y T, 14.18; W, 2.30 */
    int32_t wt, wtx, wty;                                       /* la W de las texturas, que puede ser otra */
    int32_t v[6];                                               /* los tres vertices, 12.4 */
    uint32_t off[3], paso;                                      /* los dos bufferes de color y el de profundidad, en bytes; puntos por linea */
    uint8_t delante, dac[8], dac_i, dac_lee, pll[32], niebla[64], niebla_d[64];
    uint64_t hecho[8]; uint32_t hn;                             /* cuando acaba cada cambio de buffer que esta pendiente */
    uint64_t pal[256], ncc[2][256], *tabla, fijas[4][256]; uint32_t tab16; uint8_t sucia[2]; uint32_t clut[33]; uint8_t gam[3][256]; int gam_mal;
    struct pcz_nivel nv[9]; uint32_t niveles; int tex_mal, exacto;                      /* exacto: la perspectiva, punto por punto (para las pruebas) */
    uint32_t veces, tri, puntos;                                /* veces: cambia con cada cosa que se ve; las otras dos, para el informe */
};
void pcz_enciende(struct pc_maq *m, uint8_t *mem);              /* mem: PCZ_MEM bytes, o 0 */
int  pcz_sale(const struct pc_maq *m);                          /* 1: en el monitor sale ella */
void pcz_mide(const struct pc_maq *m, int *w, int *h);
void pcz_imagen(struct pc_maq *m, uint32_t *px);
uint32_t pcz_lee(void *m, uint32_t fis, int n);
void pcz_esc(void *m, uint32_t fis, uint32_t v, int n);
/* el bus PCI: los puertos CF8h y CFCh, y la BIOS (INT 1Ah, AH = B1h) */
int  pcz_pci_in(struct pc_maq *m, uint32_t p, int n, uint32_t *v);
int  pcz_pci_out(struct pc_maq *m, uint32_t p, uint32_t v, int n);
int  pcz_bios(struct pc_maq *m);
#endif
