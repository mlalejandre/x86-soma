/* SOMA_705_MSX: el MSX (la norma de ordenadores domesticos de ASCII y Microsoft, 1983), como consola de cartuchos. El Z80 es el de
 * la Mega Drive (md_z80.c), el video el TMS9918A (tms9918.c) y el sonido el AY-3-8910 (ay8910.c); aqui va el resto:
 *   - los slots: el 0 con la BIOS (la pone el jugador: la de su MSX o la libre C-BIOS), el 1 con el cartucho, el 2 vacio y el 3 con
 *     64 KB de RAM, elegidos por pagina de 16 KB con el puerto A del PPI 8255;
 *   - el teclado (la matriz de 11 filas, que llega como las teclas del PC) y los dos joysticks por los puertos del AY;
 *   - los cartuchos: sin mapeador (8 a 64 KB, donde diga su cabecera) y con los MegaROM de Konami, Konami con SCC, ASCII 8 KB y
 *     ASCII 16 KB, adivinados por las escrituras del codigo;
 *   - el SCC de Konami (5 canales de onda de 32 muestras), el ciclo de espera del M1, NTSC o PAL y las partidas guardadas.
 * Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_msx_705.c). */
#ifndef SOMA_MSX_H
#define SOMA_MSX_H
#include <stdint.h>
#include "md_z80.h"
#include "tms9918.h"
#include "ay8910.h"

#define MSX_ROM_MAX (2u << 20)
#define MSX_BIOS 32768
enum { MSX_ARRIBA = 1, MSX_ABAJO = 2, MSX_IZQ = 4, MSX_DCHA = 8, MSX_A = 16, MSX_B = 32 };
enum { MSX_PLANO = 0, MSX_KONAMI, MSX_KONAMI_SCC, MSX_ASCII8, MSX_ASCII16 };

struct msx_scc {
    int8_t onda[5][32];
    uint16_t per[5]; uint8_t vol[5], activo;
    uint32_t cnt[5]; uint8_t pos[5];
};

struct msx {
    struct z80 z;
    struct tms9918 vdp;
    struct ay8910 psg;
    struct msx_scc scc;
    uint8_t ram[65536];
    uint8_t ppi_a, ppi_c;              /* slots por pagina; fila del teclado (bits 0-3) */
    uint8_t teclado[11];               /* la matriz: un bit a 1 = pulsada */
    uint8_t joy[2];
    uint8_t banco[4];                  /* MegaROM: el banco de cada trozo de 8 KB de 4000-BFFF (o de 16 KB en ASCII16) */
    int mapeador, pal, lineas;
    int32_t ciclo_linea, medio;        /* medio: el ciclo de la CPU que sobra (el AY va a la mitad de reloj) */
    uint64_t cuadros;
    /* lo que no va en las partidas guardadas */
    uint8_t *rom; uint32_t rom_tam, bancos8;
    uint32_t base;                     /* sin mapeador: donde empieza la ROM (0x0000, 0x4000 o 0x8000) */
    const uint8_t *bios, *bios_logo;   /* la BIOS (32 KB) y, si la hay, la ROM del logotipo de C-BIOS (16 KB, en 8000 del slot 0) */
    uint32_t pantalla[TMS_ANCHO * TMS_ALTO];
    uint32_t *destino;
    char titulo[40];
    /* SOMA_784_DECO_MSX: el Deconstructor ve cada instruccion (antes de hacerla) y lo que se manda al AY-3-8910 (puerto 0: el
     * registro; 1: el valor); fuera de la partida guardada (msx_carga los pone a cero) */
    void (*deco_traza)(void *ctx, uint16_t pc);
    void (*deco_oye)(void *ctx, int puerto, uint8_t v, int64_t ciclo);
    void *deco_ctx;
    int64_t ciclos;
};

/* bios: MSX_BIOS bytes; logo: 16 KB o 0. region: 2 = PAL. 0 bien, -1 la ROM no vale, -2 sin BIOS */
int  msx_carga(struct msx *m, uint8_t *rom, uint32_t tam, const uint8_t *bios, uint32_t bios_tam, const uint8_t *logo, uint32_t logo_tam, int region, const char *ruta);
void msx_reinicia(struct msx *m);
void msx_cuadro(struct msx *m);
void msx_pon_salida(struct msx *m, int frec);
int  msx_saca(struct msx *m, int16_t *o, int max);
void msx_teclas_pc(struct msx *m, const uint8_t *pulsadas);   /* las 256 teclas del PC (32 bytes, un bit cada una) */
uint32_t msx_rom_dir(const struct msx *m, uint16_t a);             /* SOMA_784: el sitio en el cartucho de la direccion a (0xFFFFFFFF si no es) */
uint32_t msx_estado_tam(void);
uint32_t msx_estado_guarda(const struct msx *m, uint8_t *b, uint32_t cap);
int  msx_estado_carga(struct msx *m, const uint8_t *b, uint32_t n);
int  msx_cabecera(const uint8_t *rom, uint32_t tam);          /* 1 si tiene "AB" al principio de alguna de sus paginas de 16 KB */
int  msx_adivina(const uint8_t *rom, uint32_t tam);           /* MSX_PLANO, MSX_KONAMI... */
const char *msx_mapeador_nombre(int t);
/* piezas (pruebas) */
uint8_t msx_lee(struct msx *m, uint16_t a);
void msx_esc(struct msx *m, uint16_t a, uint8_t v);
uint8_t msx_ent(struct msx *m, uint8_t p);
void msx_sal(struct msx *m, uint8_t p, uint8_t v);
#endif
