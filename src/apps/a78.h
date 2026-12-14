/* SOMA_708_ATARI7800: el Atari 7800 ProSystem (1986).
 *   - el 6502 (cpu6502.c) a 1,79 MHz, parado mientras MARIA lee la memoria (DMA) y con WSYNC;
 *   - MARIA: la lista de zonas (DLL) y las listas de objetos (DL) de cabecera de 4 o 5 bytes, los modos 160A, 160B, 320A, 320B,
 *     320C y 320D, el modo de caracteres (indirecto, de 1 o 2 bytes), el DMA con huecos (holey), el modo canguro, las 8 paletas de
 *     3 colores y el fondo, VBLANK en MSTAT y la interrupcion de lista (DLI, por NMI);
 *   - la TIA solo para el sonido (los dos canales del 2600, a26_canal_tick) y los botones; el RIOT para los joysticks, los
 *     interruptores de la consola y su temporizador;
 *   - los cartuchos con la cabecera de 128 bytes (.a78) o sin ella: hasta 48 KB tal cual, y SuperGame de 128 a 512 KB, con RAM en
 *     4000 si la cabecera la pide;
 *   - NTSC y PAL, y partidas guardadas.
 * Sin la BIOS: empieza en el vector del cartucho. Puro; se prueba en el anfitrion (tests/test_a78_708.c). */
#ifndef SOMA_A78_H
#define SOMA_A78_H
#include <stdint.h>
#include "cpu6502.h"
#include "a26.h"

#define A78_ANCHO 320
#define A78_ALTO 240
#define A78_ROM_MAX (512u * 1024u + 128u)
enum { A78_ARRIBA = 1, A78_ABAJO = 2, A78_IZQ = 4, A78_DCHA = 8, A78_B1 = 16, A78_B2 = 32 };
enum { A78_RESET = 1, A78_SELECT = 2, A78_PAUSA = 4 };

struct a78 {
    struct c6502 cpu;
    uint8_t ram[4096];                 /* 1800-27FF */
    uint8_t xram[16384];               /* la del cartucho en 4000, si la tiene */
    uint8_t maria[32];                 /* 20-3F */
    uint8_t audc[2], audf[2], audv[2];
    struct a26_canal son[2];
    uint8_t swcha_dir, swacnt, swbcnt, vblank_tia;
    /* RIOT: el temporizador */
    uint8_t riot_ram[128];
    int32_t t_cnt; uint16_t t_div; uint8_t t_irq;
    /* la DLL */
    uint16_t dll, dl; uint8_t zona_ofs, zona_dli, zona_h16, zona_h8;
    int linea, lineas, wsync, cuadro_listo;
    int32_t frac_cpu;
    uint8_t banco;
    uint8_t botones[2], consola, consola_ant;
    uint64_t cuadros;
    /* lo que no va en las partidas guardadas */
    const uint8_t *rom; uint32_t rom_tam, bancos;
    int supergame, ram4000, pal;
    int wm;                            /* SOMA_725_CONSOLAS_REVISION: el modo de escritura de MARIA (lo pone una cabecera de 5 bytes y se queda) */
    int sg144;                         /* SOMA_725: SuperGame de 144 KB: el banco 0 en 4000 y los demas uno mas arriba */
    int frec_salida; uint32_t frac; int32_t hp_x, hp_y;
    int16_t buf[4096]; int n;
    uint32_t paleta[256];
    uint32_t pantalla[A78_ANCHO * A78_ALTO];
    uint32_t *destino;
    uint8_t celdas[160], previa[160]; int previa_hay;   /* SOMA_740_A7800_MARIA: la linea que prepara MARIA y la que ensena */
    uint8_t cpal, hpos;                /* la paleta (en los bits 4-2) y la posicion del objeto en curso */
    char titulo[40];
    /* SOMA_786_DECO_A78: el Deconstructor ve cada instruccion (antes de hacerla) y cada byte de graficos que lee MARIA (su direccion,
     * el modo de escritura y el de lectura de CTRL); fuera de la partida guardada (a78_carga los pone a cero) */
    void (*deco_traza)(void *ctx, uint16_t pc);
    void (*deco_graf)(void *ctx, uint16_t dir, int wm, int rm);
    void *deco_ctx;
};

/* region: -1 la de la cabecera, 0/1 NTSC, 2 PAL. 0 bien */
int  a78_carga(struct a78 *m, const uint8_t *rom, uint32_t tam, int region, const char *ruta);
void a78_reinicia(struct a78 *m);
void a78_cuadro(struct a78 *m);
void a78_pon_salida(struct a78 *m, int frec);
int  a78_saca(struct a78 *m, int16_t *o, int max);
uint32_t a78_rom_dir(const struct a78 *m, uint16_t a);             /* SOMA_786: el sitio en la ROM (sin la cabecera) de la direccion a, o 0xFFFFFFFF */
uint32_t a78_estado_tam(void);
uint32_t a78_estado_guarda(const struct a78 *m, uint8_t *b, uint32_t cap);
int  a78_estado_carga(struct a78 *m, const uint8_t *b, uint32_t n);
int  a78_cabecera(const uint8_t *rom, uint32_t tam);   /* 1 si lleva la cabecera "ATARI7800" */
/* piezas (pruebas) */
uint8_t a78_lee(struct a78 *m, uint16_t a);
void a78_esc(struct a78 *m, uint16_t a, uint8_t v);
int  a78_linea_dma(struct a78 *m, uint32_t *o);       /* pinta una linea con la zona en curso; los ciclos de DMA */
#endif
