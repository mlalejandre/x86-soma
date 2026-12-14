/* SOMA_379_NES: la Nintendo Entertainment System (Famicom). El 6502 esta en cpu6502.c; aqui va el resto: la PPU punto a punto
 * (fondo con su tuberia de registros de desplazamiento y los registros v/t/x/w, 8 sprites por linea con el sprite 0 y el
 * desbordamiento, recorte de los 8 pixeles de la izquierda, gris, cuadros impares mas cortos), la APU (dos pulsos con barrido,
 * triangulo, ruido, DMC con su IRQ y el contador de cuadros de 4 y 5 pasos, mezcla no lineal), los mandos, el DMA de OAM y los
 * cartuchos (iNES y NES 2.0): NROM (0), MMC1 (1), UxROM (2), CNROM (3), MMC3 (4, con su IRQ de linea), AxROM (7), Color Dreams
 * (11), GxROM (66) y Camerica (71), con la RAM de partidas (bateria) y las partidas guardadas.
 * Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_nes_379.c). */
#ifndef SOMA_NES_H
#define SOMA_NES_H
#include <stdint.h>
#include "cpu6502.h"

#define NES_ANCHO 256
#define NES_ALTO  240
#define NES_ROM_MAX (4u << 20)

/* botones en el orden del mando: A B Select Start Arriba Abajo Izquierda Derecha */
enum { NES_A = 1, NES_B = 2, NES_SELECT = 4, NES_START = 8, NES_ARRIBA = 16, NES_ABAJO = 32, NES_IZQ = 64, NES_DCHA = 128 };

struct nes_ppu {
    uint8_t ctrl, mask, estado, oam_dir, buffer, bus;
    uint16_t v, t; uint8_t x, w;
    int linea, punto, impar;
    uint8_t oam[256];
    int nspr, spr0;
    uint8_t spr_x[8], spr_attr[8], spr_lo[8], spr_hi[8];
    uint8_t pal[32];
    uint8_t vram[4096];
    uint16_t sh_lo, sh_hi, sh_alo, sh_ahi;
    uint8_t nt, at, plo, phi;
    int nmi_linea;
    int suprime;                       /* leer $2002 justo antes de la vblank la anula en este cuadro */
};
struct nes_pulso { int on, duty, paso, timer, periodo, largo, halt, env_ini, env_div, env_nivel, env_per, constante, vol;
                   int sw_on, sw_per, sw_neg, sw_sh, sw_div, sw_recarga; };
struct nes_apu {
    struct nes_pulso p[2];
    int t_on, t_timer, t_periodo, t_largo, t_ctrl, t_lin, t_lin_per, t_lin_recarga, t_paso;
    int r_on, r_timer, r_periodo, r_largo, r_halt, r_modo, r_env_ini, r_env_div, r_env_nivel, r_env_per, r_constante, r_vol; uint16_t r_lfsr;
    int d_on, d_irq_on, d_bucle, d_timer, d_periodo, d_nivel, d_dir_ini, d_largo_ini, d_dir, d_quedan, d_buffer, d_hay_buffer, d_sh, d_bits, d_silencio, d_irq;
    int fc_modo, fc_inhibe, fc_ciclo, fc_irq;
    int ciclo_par;
};
struct nes {
    struct c6502 cpu;
    struct nes_ppu ppu;
    struct nes_apu apu;
    uint8_t ram[2048];
    uint8_t prg_ram[8192]; int bateria, prg_ram_sucia, prg_ram_on;
    uint8_t chr_ram[8192];
    /* el cartucho */
    uint8_t *prg; uint32_t prg_tam;
    uint8_t *chr; uint32_t chr_tam; int chr_es_ram;
    int mapper, espejo;                /* espejo: 0 horizontal, 1 vertical, 2 una pantalla A, 3 una pantalla B, 4 cuatro pantallas */
    uint32_t prg_off[4], chr_off[8];
    /* registros de los mapeadores */
    uint8_t m1_sh, m1_n, m1_ctrl, m1_chr0, m1_chr1, m1_prg;
    uint8_t m3_sel, m3_r[8], m3_latch, m3_cont, m3_recarga, m3_irq_on, m3_irq;
    uint8_t m_reg;
    int a12_ant; uint64_t a12_bajo, ppu_t;   /* SOMA_379: la linea A12 del bus de la PPU (el MMC3 cuenta sus subidas) */
    /* mandos */
    uint8_t botones[2], sh_mando[2], estrobo;
    /* la consola */
    int pal;
    int64_t puntos_resto;              /* PAL: 3,2 puntos por ciclo */
    uint64_t cuadros; int cuadro_listo;
    /* sonido */
    int frec_salida; uint32_t pos_rs; int64_t acc; int acc_n; int32_t hp_x, hp_y;
    int16_t buf[8192]; int n;
    /* SOMA_777_DECO_NES: el Deconstructor oye lo que se manda a la APU ($4000-$4017; ciclo de la CPU). Despues de buf: fuera de la
     * partida guardada; antes de pantalla: nes_carga lo pone a 0 */
    void (*deco_oye)(void *ctx, uint16_t reg, uint8_t v, uint64_t ciclo);
    void *deco_ctx;
    uint32_t pantalla[NES_ANCHO * NES_ALTO];
    uint32_t *destino;
    char titulo[40];
};

/* rom: buffer con el archivo .nes entero (cabecera iNES). region: -1 auto, 0/1 NTSC, 2 PAL. 0 si se puede jugar. */
int  nes_carga(struct nes *n, uint8_t *rom, uint32_t tam, int region);
void nes_reinicia(struct nes *n);
void nes_cuadro(struct nes *n);
void nes_pon_salida(struct nes *n, int frec);
int  nes_saca(struct nes *n, int16_t *out, int max_marcos);
uint32_t nes_estado_tam(void);
uint32_t nes_estado_guarda(const struct nes *n, uint8_t *b, uint32_t cap);
int  nes_estado_carga(struct nes *n, const uint8_t *b, uint32_t len);
/* piezas puras (pruebas) */
uint8_t nes_lee(struct nes *n, uint16_t a);
void nes_esc(struct nes *n, uint16_t a, uint8_t v);
uint8_t nes_ppu_lee(struct nes *n, uint16_t a);
int  nes_cabecera(const uint8_t *rom, uint32_t tam, int *mapper, uint32_t *prg, uint32_t *chr);   /* 1 si es iNES */
int  nes_paso(struct nes *n);       /* una instruccion con la PPU y la APU que le tocan; devuelve los ciclos */
uint32_t nes_color(int i);          /* SOMA_777: un color de la paleta de la 2C02 (0-63), RGB */
#endif
