/* SOMA_372_MEGADRIVE: la consola entera: el mapa de memoria de la 68000 y del Z80, la cesion del bus al Z80, el banco, los mandos
 * (3 y 6 botones), la memoria de partidas del cartucho (SRAM), la ROM (bin, md, gen y smd entrelazada), los cuadros (lineas,
 * interrupciones, reparto de ciclos entre 68000, Z80 y VDP), el sonido y las partidas guardadas (estados).
 * Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_md_372.py). */
#ifndef SOMA_MD_CORE_H
#define SOMA_MD_CORE_H
#include <stdint.h>
#include "md_m68k.h"
#include "md_z80.h"
#include "md_vdp.h"
#include "md_son.h"

enum { MD_ARRIBA = 1, MD_ABAJO = 2, MD_IZQ = 4, MD_DCHA = 8, MD_B = 16, MD_C = 32, MD_A = 64, MD_START = 128,
       MD_Z = 256, MD_Y = 512, MD_X = 1024, MD_MODO = 2048 };
struct md_mando { uint16_t botones; uint8_t datos, ctrl; int seis, cont, th_ant; int linea_th; };

#define MD_ROM_MAX (8u << 20)
/* SOMA_711_32X: lo que se engancha a la Mega Drive (el 32X): el bus de la 68000, los otros procesadores (corren hasta mclk, a
 * tramos de linea) y cada linea (despues de dibujar la de la Mega Drive). Las funciones reciben la struct md, que va al principio de
 * la del que se engancha. */
#define MD_TRAMOS 6
struct md;
struct md_ext {
    uint8_t  (*lee8)(struct md *m, uint32_t a);
    uint16_t (*lee16)(struct md *m, uint32_t a);
    void (*esc8)(struct md *m, uint32_t a, uint8_t v);
    void (*esc16)(struct md *m, uint32_t a, uint16_t v);
    void (*tramo)(struct md *m, int64_t mclk);
    void (*linea)(struct md *m, int linea, int alto);
    uint16_t (*dma16)(struct md *m, uint32_t a);   /* SOMA_716_MEGACD: (opcional) lo que lee la DMA del VDP */
};
struct md {
    struct m68k cpu;
    struct z80 z;
    struct vdp vdp;
    struct md_son son;
    uint8_t *rom; uint32_t rom_tam;
    uint8_t ram[65536];
    uint8_t zram[8192];
    uint8_t sram[65536]; uint32_t sram_ini, sram_fin; int hay_sram, sram_on, sram_sucia;
    int z80_busreq, z80_reset;          /* el 68000 tiene el bus del Z80 / el Z80 esta en reset */
    uint32_t banco;
    struct md_mando pad[2];
    int pal, extranjera;                /* region: PAL; fuera de Japon */
    uint32_t ssf2[8]; int hay_ssf2;      /* mapeador de Super Street Fighter II (ROM de mas de 4 MB) */
    int64_t mclk_68k, mclk_z80, mclk_linea;
    int lineas_hechas;
    uint64_t cuadros;
    uint32_t pantalla[VDP_ANCHO * VDP_ALTO];
    char titulo[49];
    const struct md_ext *ext;                  /* SOMA_711_32X (0 = Mega Drive sola); no va en las partidas */
    /* SOMA_734_DECONSTRUCTOR_MD: el Deconstructor mira cada instruccion y cada escritura al sonido (0 = nadie); no van en las partidas */
    void (*deco_traza)(void *ctx, uint32_t pc);
    void (*deco_oye)(void *ctx, int chip, int puerto, uint8_t v, int64_t mclk);   /* chip 0 YM2612 (puerto 0-3), 1 SN76489 */
    void *deco_ctx;
    /* SOMA_887_DECO_MUSICA: cada escritura en la RAM: dir < 0x10000, la del 68000; 0x10000 + n, la del Z80 (la escriba el 68000 con
     * el bus pedido o el propio Z80). pc: el del 68000, o 0x80000000 | el del Z80. Devuelve 1 para que no se escriba */
    int (*deco_esc)(void *ctx, uint32_t dir, uint8_t v, uint32_t pc);
    /* SOMA_896_DECO_ORIGEN: el rastreo de origen (md_origen_pon). De cada byte de la RAM de la 68000, de donde vino (direccion de la
     * ROM + 1, o 0); la VRAM y la CRAM, en el VDP; los registros, en la 68000. No va en las partidas */
    uint32_t *ti_ram;
    uint32_t ti_l2[2]; int ti_hay_l2;                                    /* la segunda palabra de un move.l al puerto de datos */
    /* SOMA_898_DECO_TABLAS: con el rastreo puesto, cada dato que la 68000 lee de la ROM (no las instrucciones); y cada palabra que va
     * al puerto de datos del VDP. 0 = nadie; no van en las partidas */
    void (*deco_lee)(void *ctx, uint32_t dir);
    void (*deco_dato)(void *ctx, uint16_t v);
};
/* SOMA_896_DECO_ORIGEN: empieza (o, con 0, deja) el rastreo. ram: 65536 etiquetas; vram: 65536; cram: 64; regs: 64 */
void md_origen_pon(struct md *m, uint32_t *ram, uint32_t *vram, uint32_t *cram, uint32_t *regs);
/* rom: buffer de MD_ROM_MAX bytes (se puede desentrelazar en el sitio). Devuelve 0 si es una ROM de Mega Drive. */
int  md_carga(struct md *m, uint8_t *rom, uint32_t tam, int region);   /* region: -1 auto, 0 Japon, 1 America, 2 Europa */
void md_reinicia(struct md *m);
void md_cuadro(struct md *m);                    /* un cuadro entero (1/60 o 1/50 s) con su sonido */
int  md_ancho(const struct md *m);
int  md_alto(const struct md *m);
/* estados: tamano y guardar/cargar en un buffer */
uint32_t md_estado_tam(void);
uint32_t md_estado_guarda(const struct md *m, uint8_t *b, uint32_t cap);
int  md_estado_carga(struct md *m, const uint8_t *b, uint32_t n);
/* piezas puras (pruebas) */
uint32_t md_prepara_rom(uint8_t *rom, uint32_t tam);     /* quita la cabecera SMD y desentrelaza; da la vuelta a las ROM con los bytes cambiados */
uint8_t  md_lee8(struct md *m, uint32_t a);
uint16_t md_lee16(struct md *m, uint32_t a);
void md_esc8(struct md *m, uint32_t a, uint8_t v);
void md_esc16(struct md *m, uint32_t a, uint16_t v);
#endif
