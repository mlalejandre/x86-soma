/* SOMA_690_ATARI2600: el Atari 2600 (VCS). El 6507 es el 6502 de cpu6502.c con modo decimal y 13 lineas de direccion; aqui va el
 * resto: la TIA dibujada por relojes de color (campo de juego con reflejo, marcador y prioridad; dos jugadores con sus copias,
 * tamanos, reflejo y retardo vertical; dos misiles con su bloqueo al jugador; la bola; HMOVE con su barra negra; las 15
 * colisiones; WSYNC; VBLANK con el enclavamiento de los botones y la descarga de los paddles), su sonido (dos canales con los
 * polinomios de 4, 5 y 9 bits), la RIOT 6532 (128 bytes de RAM, el temporizador y los puertos de los mandos y de los interruptores
 * de la consola) y los cartuchos: 2K, 4K, F8, F6, F4 (con o sin SuperChip), FA (CBS), E0 (Parker Brothers), E7 (M-Network) y 3F
 * (Tigervision). Paletas NTSC, PAL y SECAM.
 * Puro: sin memoria dinamica ni sistema; corre en el proceso de ring 3 de las consolas (src/user/emusvc.c) y se prueba en el
 * anfitrion (tests/test_a26_690.c). */
#ifndef SOMA_A26_H
#define SOMA_A26_H
#include <stdint.h>
#include "cpu6502.h"

#define A26_ANCHO   160
#define A26_LINEAS  312                 /* lineas que se guardan de un cuadro (PAL) */
#define A26_ROM_MAX (512u * 1024u)

/* tipos de cartucho */
enum { A26_2K = 0, A26_4K, A26_F8, A26_F6, A26_F4, A26_FA, A26_E0, A26_E7, A26_3F, A26_TIPOS };
/* mandos: bits de cada jugador */
enum { A26_ARRIBA = 1, A26_ABAJO = 2, A26_IZQ = 4, A26_DCHA = 8, A26_FUEGO = 16 };
/* interruptores de la consola (se mantienen mientras se pulsan) */
enum { A26_RESET = 1, A26_SELECT = 2 };
enum { A26_NTSC = 0, A26_PAL = 1, A26_SECAM = 2 };

struct a26_tia {
    uint8_t vsync, vblank, nusiz[2], colup[2], colupf, colubk, ctrlpf, refp[2], pf[3];
    uint8_t grp[2], grp_v[2], enam[2], enabl, enabl_v, vdelp[2], vdelbl, resmp[2];
    int8_t  hm[5];                      /* P0 P1 M0 M1 BL: -8..7 (positivo mueve a la izquierda) */
    int16_t pos[5];                     /* posicion de cada objeto, 0..159 */
    uint8_t cx[8];                      /* colisiones: los bits 7 y 6 de CXM0P..CXPPMM */
    uint8_t audc[2], audf[2], audv[2];
    uint8_t enclave[2];                 /* VBLANK bit 6: el boton queda pulsado hasta que se quita */
    int linea, punto;                   /* el haz: linea desde el VSYNC, reloj de color dentro de la linea (0..227) */
    int hmove_negro;                    /* HMOVE en el borrado horizontal: los 8 primeros pixeles de la linea, negros */
    int wsync;
};
struct a26_canal { int div, c31, p5, p4, p9, div3, sal; };
void a26_canal_tick(struct a26_canal *c, uint8_t audc, uint8_t audf);   /* SOMA_708_ATARI7800: un tic de un canal de sonido de la TIA */

struct a26 {
    struct c6502 cpu;
    struct a26_tia tia;
    struct a26_canal son[2];
    uint8_t ram[128];
    /* RIOT */
    uint8_t swcha_out, swacnt, swchb_out, swbcnt;
    uint32_t tim_val; int tim_sh; uint64_t tim_ini; int tim_leido;
    /* el cartucho */
    int tipo, sc;                       /* sc: SuperChip (128 bytes de RAM) o RAM del FA/E7 */
    uint32_t rom_tam;
    uint32_t map[4];                    /* desplazamiento en la ROM de cada 1K de $1000-$1FFF */
    int banco, e7_sl, e7_ram;
    uint8_t cram[2048];
    /* reloj */
    uint64_t reloj, ini;                /* relojes de color: el de la TIA y el del principio de la instruccion */
    uint8_t bus;
    /* entradas */
    uint8_t joy[2];                     /* A26_* de cada jugador */
    uint8_t consola, consola_ant;       /* A26_RESET | A26_SELECT */
    uint8_t dificultad[2], color_bn;    /* 1 = A (profesional); color_bn 1 = blanco y negro */
    uint16_t tog_ant;                   /* los botones que alternan interruptores, en el cuadro anterior */
    uint8_t paddle[4], hay_paddles;     /* posicion de cada paddle (0 izquierda .. 255 derecha) */
    uint64_t descarga;                  /* reloj en el que se solto la descarga de los paddles (VBLANK bit 7) */
    /* el cuadro */
    int norma, norma_fija;              /* A26_NTSC/PAL/SECAM; norma_fija: la eligio el usuario */
    int lineas_cuadro, primera, ystart, ystart_cand, ystart_n, alto;
    int pal_votos;
    uint64_t cuadros; int cuadro_listo;
    /* sonido */
    int frec_salida; uint32_t pos_rs; int32_t acc; int acc_n; int32_t hp_x, hp_y;
    char titulo[40];
    /* desde aqui, lo que no va en las partidas guardadas */
    int16_t buf[4096]; int n;
    const uint8_t *rom;
    uint32_t *destino;
    /* SOMA_782_DECO_A26: el Deconstructor ve cada instruccion (antes de hacerla), lo que se lee del cartucho y lo que se escribe en
     * la TIA. a26_carga los pone a 0 */
    void (*deco_traza)(void *ctx, uint16_t pc);
    void (*deco_lee)(void *ctx, uint16_t dir, uint8_t v);
    void (*deco_tia)(void *ctx, uint8_t reg, uint8_t v);
    void *deco_ctx;
    uint32_t pantalla[A26_ANCHO * A26_LINEAS];
    /* SOMA_735_ATARI_FOSFORO: el fosforo de la tele. Muchos juegos (Ms. Pac-Man, los textos de 20 letras) pintan la mitad de las
     * lineas en un cuadro y la otra mitad en el siguiente: la tele las junta; aqui, la imagen es la media de los dos ultimos cuadros */
    uint32_t previa[A26_ANCHO * A26_LINEAS], mezcla[A26_ANCHO * A26_LINEAS];
    int hay_previa, sin_fosforo;        /* sin_fosforo: 1 = el cuadro tal cual (pruebas) */
};

/* rom: el archivo entero. region: -1 auto, 0/1 NTSC, 2 PAL, 3 SECAM. ruta: para adivinar la norma por el nombre. 0 si se puede
 * jugar; -1 si no es un cartucho que se sepa leer. */
int  a26_carga(struct a26 *a, const uint8_t *rom, uint32_t tam, int region, const char *ruta);
void a26_reinicia(struct a26 *a);
void a26_cuadro(struct a26 *a);
void a26_pon_salida(struct a26 *a, int frec);
int  a26_saca(struct a26 *a, int16_t *out, int max_pares);
const uint32_t *a26_imagen(struct a26 *a, int *w, int *h);
uint32_t a26_estado_tam(void);
uint32_t a26_estado_guarda(const struct a26 *a, uint8_t *b, uint32_t cap);
int  a26_estado_carga(struct a26 *a, const uint8_t *b, uint32_t len);
/* piezas puras (pruebas) */
int  a26_detecta(const uint8_t *rom, uint32_t tam, int *sc);   /* el tipo de cartucho, o -1 */
const char *a26_tipo_nombre(int tipo);
int  a26_paso(struct a26 *a);
uint8_t a26_lee(struct a26 *a, uint16_t dir);
void a26_esc(struct a26 *a, uint16_t dir, uint8_t v);
uint32_t a26_rom_dir(const struct a26 *a, uint16_t dir);   /* SOMA_782: el sitio en la ROM de una direccion (0xFFFFFFFF si no es ROM) */
#endif
