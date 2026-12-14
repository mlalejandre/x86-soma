/* SOMA_380_SNES: la Super Nintendo / Super Famicom. CPU 65C816 (cpu65816.c) con los tiempos de acceso de cada zona, DMA y
 * HDMA, multiplicador y divisor, mandos con lectura automatica, cartuchos LoROM, HiROM y ExHiROM con su memoria;
 * PPU por lineas (snes_ppu.c): modos 0 a 7, mosaico, desplazamiento por columna, ventanas, suma y resta de colores, pantalla
 * principal y secundaria, alta resolucion y modo 7 con su matriz; sonido (snes_apu.c): SPC700 con sus temporizadores y el
 * DSP de 8 voces (BRR, interpolacion gaussiana, ADSR, ruido, eco con su filtro FIR).
 * Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_snes_380.c). */
#ifndef SOMA_SNES_H
#define SOMA_SNES_H
#include <stdint.h>
#include "cpu65816.h"
#include "spc700.h"

#define SNES_ROM_MAX (8u << 20)
#define SNES_ANCHO 512                 /* con alta resolucion; si no, 256 */
#define SNES_ALTO 478                  /* 239 lineas, dobladas en alta resolucion */

/* botones en el orden de la lectura automatica ($4218: el bit 15 es B) */
enum { SN_B = 0x8000, SN_Y = 0x4000, SN_SELECT = 0x2000, SN_START = 0x1000, SN_ARRIBA = 0x0800, SN_ABAJO = 0x0400,
       SN_IZQ = 0x0200, SN_DCHA = 0x0100, SN_A = 0x0080, SN_X = 0x0040, SN_L = 0x0020, SN_R = 0x0010 };

struct snes_dma {
    uint8_t ctrl, dest, banco, hbanco;     /* $43x0, $43x1, $43x4, $43x7 */
    uint16_t a, cuenta, ha;                /* $43x2/3, $43x5/6 (tambien direccion indirecta de HDMA), $43x8/9 */
    uint8_t linea, sin_uso;                /* $43xA, $43xB/F */
    uint8_t hdma_hacer, hdma_fin;
};

struct snes_ppu {
    uint8_t vram[0x10000], cgram[512], oam[544];
    uint8_t inidisp, obsel, bgmode, mosaico, bgsc[4], bgnba[2], vmain, m7sel, w12sel, w34sel, wobjsel;
    uint16_t hofs[4], vofs[4], m7hofs, m7vofs; uint8_t ofs_ant, ofs_ant2, m7ant;
    int16_t m7a, m7b, m7c, m7d, m7x, m7y;
    uint8_t wh0, wh1, wh2, wh3, wbglog, wobjlog, tm, ts, tmw, tsw, cgwsel, cgadsub, setini;
    uint16_t fijo;                        /* COLDATA en BGR555 */
    uint16_t vaddr; uint16_t vbuf;
    uint16_t oamaddr, oamaddr_ini; uint8_t oam_lo, oam_prio;
    uint8_t cgaddr, cg_lo, cg_flip;
    int32_t mult;
    uint16_t hcont, vcont; uint8_t hflip, vflip, latch;
    uint8_t ppu1_ob, ppu2_ob;             /* bus abierto de cada PPU */
    uint8_t stat77;                       /* rango y tiempo de los sprites */
    uint8_t mosaico_ini;                  /* linea donde empezo el mosaico */
};

struct snes_voz {
    uint16_t dir, bloque; int brr_pos, brr_cab;
    int16_t buf[12]; int buf_pos;         /* muestras decodificadas (anillo) */
    uint32_t pos;                         /* posicion con 12 bits de fraccion */
    int env, env_modo, env_cont;          /* 0 ataque 1 decaimiento 2 sostenimiento 3 liberacion */
    int kon_retraso, fin;
    int salida;                           /* ultima muestra (para la modulacion de tono) */
};
struct snes_apu {
    struct spc700 cpu;
    uint8_t ram[0x10000];
    uint8_t dsp[128]; uint8_t dsp_dir;
    uint8_t puerto_in[4], puerto_out[4];  /* in: lo que escribe la CPU principal; out: lo que escribe el SPC700 */
    uint8_t control, t_obj[3], t_cont[3], t_div[3]; int t_sub[3];
    int rom_on;
    uint64_t ciclos_hechos;
    int resto32;                          /* ciclos hasta la siguiente muestra del DSP (cada 32) */
    struct snes_voz v[8];
    int ruido, ruido_cont, comun_cont;
    int eco_pos, eco_hist_pos; int16_t eco_hist[8][2]; uint16_t eco_base; int eco_tam;
    uint8_t kon, koff, endx;
};

struct snes {
    struct c65816 cpu;
    struct snes_ppu ppu;
    struct snes_apu apu;
    struct snes_dma dma[8];
    uint8_t wram[0x20000]; uint32_t wram_dir;
    uint8_t sram[0x20000]; uint32_t sram_tam; int sram_sucia;
    /* cartucho */
    uint8_t *rom; uint32_t rom_tam; int mapa;   /* 0 LoROM, 1 HiROM, 2 ExHiROM */
    int region_pal;
    /* registros de la CPU */
    uint8_t nmitimen, wrio, wrmpya, memsel, rdnmi, timeup, hdmaen, mdr;
    uint16_t wrdiv, rddiv, rdmpy, htime, vtime;
    uint16_t joy[4]; uint32_t sh_joy[2]; uint8_t estrobo, auto_joy;
    int auto_joy_cont;
    /* tiempo */
    int64_t h, prox;                      /* ciclos maestros dentro de la linea y el siguiente suceso */
    int v, lineas;
    uint64_t maestro;                     /* ciclos maestros desde el encendido */
    int renderizada, hdma_hecha, refresco_hecho, irq_hecha;
    int vblank, cuadro_listo, en_dma, en_evento, alta_res, alto;
    uint8_t linea_alta[480];             /* filas pintadas a 512 */
    int entrelazado;                     /* este cuadro va entrelazado: 448 o 478 filas */
    uint64_t apu_maestro;                /* tiempo maestro hasta donde va el SPC700 */
    uint64_t cuadros;
    /* mandos (bits SN_*) */
    uint16_t botones[2];
    /* sonido */
    int frec_salida; uint32_t pos_rs; int32_t acc_l, acc_r; int acc_n;
    int16_t buf[8192]; int n;
    /* SOMA_779_DECO_SNES: el Deconstructor ve cada instruccion (pb:pc, P y E, antes de hacerla). Despues de buf: fuera de la partida
     * guardada; antes de pantalla: snes_carga lo pone a 0 */
    void (*deco_traza)(void *ctx, uint32_t pc, uint8_t p, uint8_t e);
    void *deco_ctx;
    /* imagen */
    uint32_t pantalla[SNES_ANCHO * SNES_ALTO];
    uint32_t *destino;
    char titulo[24];
    /* mapa de memoria por paginas de 8 KB (se rehace al cargar; no va en las partidas) */
    uint8_t *pag[2048]; uint8_t pag_t[2048];
};

/* rom: el archivo entero (.sfc/.smc, con o sin los 512 bytes de copiadora). region: -1 auto, 0/1 NTSC, 2 PAL.
 * 0 bien, -1 no es una ROM de Super Nintendo, -2 lleva un chip que no se emula (Super FX, SA-1, DSP...). */
int  snes_carga(struct snes *s, uint8_t *rom, uint32_t tam, int region);
void snes_reinicia(struct snes *s);
void snes_cuadro(struct snes *s);
int  snes_ancho(const struct snes *s);
int  snes_alto(const struct snes *s);
void snes_pon_salida(struct snes *s, int frec);
int  snes_saca(struct snes *s, int16_t *out, int max_marcos);
uint32_t snes_estado_tam(void);
uint32_t snes_estado_guarda(const struct snes *s, uint8_t *b, uint32_t cap);
int  snes_estado_carga(struct snes *s, const uint8_t *b, uint32_t len);
int  snes_cabecera(const uint8_t *rom, uint32_t tam, int *mapa, uint32_t *inicio, const char **chip);   /* 1 si lo parece */
/* para las pruebas */
uint8_t snes_lee(struct snes *s, uint32_t a);
uint32_t snes_rom_dir(const struct snes *s, uint32_t a);      /* SOMA_779: el sitio en la ROM de la direccion a (0xFFFFFFFF si no es ROM) */
void snes_esc(struct snes *s, uint32_t a, uint8_t v);

/* entre los ficheros de la consola */
void snes_ppu_reinicia(struct snes *s);
uint8_t snes_ppu_lee(struct snes *s, uint8_t r);
void snes_ppu_esc(struct snes *s, uint8_t r, uint8_t v);
void snes_ppu_linea(struct snes *s, int y);          /* pinta la linea y (1..alto) */
void snes_ppu_vblank(struct snes *s);
void snes_apu_reinicia(struct snes *s);
void snes_apu_reinicia_punteros(struct snes *s);   /* tras cargar una partida */
void snes_apu_pon_al_dia(struct snes *s);             /* corre el SPC700 hasta el tiempo de la CPU */
uint8_t snes_apu_lee_puerto(struct snes *s, int p);
void snes_apu_esc_puerto(struct snes *s, int p, uint8_t v);
void snes_apu_muestra(struct snes *s, int16_t l, int16_t r);   /* una muestra de 32 kHz del DSP */
#endif
