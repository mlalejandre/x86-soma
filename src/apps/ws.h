/* SOMA_709_WONDERSWAN: la WonderSwan (1999) y la WonderSwan Color (2000) de Bandai.
 *   - el NEC V30MZ (v30mz.c) a 3,072 MHz;
 *   - la imagen de 224 x 144: dos planos de casillas de 8x8 (el 2 con su ventana), 128 sprites (32 por linea, con su ventana y su
 *     prioridad), los 8 tonos de gris con sus 16 paletas de 4 en la WonderSwan; en la Color, 241 colores de 4096 con 16 + 16
 *     paletas de 16, las casillas de 2 o 4 bits (planas o empaquetadas) y la DMA;
 *   - las 159 lineas de 256 ciclos (75,47 cuadros por segundo; se emula el tiempo real: 51.200 ciclos por llamada a 60 Hz), la
 *     interrupcion de linea, la del retrazado y los dos temporizadores (por linea y por cuadro);
 *   - el sonido: 4 canales de onda de 32 muestras de 4 bits, la voz del 2 (muestras de 8 bits), el barrido del 3 y el ruido del 4,
 *     en estereo;
 *   - los cartuchos de hasta 16 MB con sus bancos, la SRAM o la EEPROM para las partidas, la EEPROM interna;
 *   - los juegos en vertical: la imagen se gira y la cruceta X tambien;
 *   - partidas guardadas.
 * Sin la ROM de arranque: empieza en FFFF:0000 como la deja ella. Puro; se prueba en tests/test_ws_709.c. */
#ifndef SOMA_WS_H
#define SOMA_WS_H
#include <stdint.h>
#include "v30mz.h"

#define WS_ANCHO 224
#define WS_ALTO 144
#define WS_ROM_MAX (16u << 20)
#define WS_SRAM_MAX (256u * 1024u)
/* los botones: las dos cruces (X1 arriba, X2 derecha, X3 abajo, X4 izquierda; Y igual), Start, A y B */
enum { WS_X1 = 1, WS_X2 = 2, WS_X3 = 4, WS_X4 = 8, WS_Y1 = 16, WS_Y2 = 32, WS_Y3 = 64, WS_Y4 = 128, WS_START = 256, WS_A = 512, WS_B = 1024 };

struct ws_canal { uint32_t cnt; uint8_t pos; };
struct ws {
    struct v30 cpu;
    uint8_t ram[65536];
    uint8_t io[256];
    uint8_t sram[WS_SRAM_MAX];
    uint16_t eeprom[1024], eeprom_int[1024];
    int linea; int32_t ciclo;
    uint16_t t_hbl, t_vbl;
    struct ws_canal ch[4];
    uint16_t lfsr; int32_t barrido;
    uint16_t botones;
    uint64_t cuadros;
    /* lo que no va en las partidas guardadas */
    const uint8_t *rom; uint32_t rom_tam, bancos;
    int color, vertical, sram_tam, eeprom_palabras, sram_sucia;
    int frec_salida; uint32_t frac; int32_t pa_l, pa_r, hp_l, hp_r;
    int16_t buf[4096]; int n;
    uint32_t trasera[WS_ANCHO * WS_ALTO];
    uint32_t pantalla[WS_ANCHO * WS_ALTO];
    uint32_t girada[WS_ANCHO * WS_ALTO];
    int dibuja;
    char titulo[40];
    /* SOMA_788_DECO_WS: el Deconstructor ve cada instruccion (CS e IP, antes de hacerla); ws_carga lo pone a cero */
    void (*deco_traza)(void *ctx, uint16_t cs, uint16_t ip);
    void *deco_ctx;
};

/* modo: -1 segun el cartucho, 0 WonderSwan, 1 Color. 0 bien */
int  ws_carga(struct ws *w, const uint8_t *rom, uint32_t tam, int modo, const char *ruta);
void ws_reinicia(struct ws *w);
void ws_cuadro(struct ws *w);              /* 1/60 de segundo */
void ws_pon_salida(struct ws *w, int frec);
int  ws_saca(struct ws *w, int16_t *o, int max);
const uint32_t *ws_imagen(struct ws *w, int *an, int *al);
uint32_t ws_rom_dir(const struct ws *w, uint32_t lineal);           /* SOMA_788: el sitio en la ROM de una direccion de 20 bits, o 0xFFFFFFFF */
uint32_t ws_estado_tam(void);
uint32_t ws_estado_guarda(const struct ws *w, uint8_t *b, uint32_t cap);
int  ws_estado_carga(struct ws *w, const uint8_t *b, uint32_t n);
int  ws_cabecera(const uint8_t *rom, uint32_t tam);   /* 1 si el final del archivo parece la cabecera de un cartucho */
/* piezas (pruebas) */
uint8_t ws_lee(struct ws *w, uint32_t a);
void ws_esc(struct ws *w, uint32_t a, uint8_t v);
uint8_t ws_ent(struct ws *w, uint8_t p);
void ws_sal(struct ws *w, uint8_t p, uint8_t v);
void ws_linea(struct ws *w, int y, uint32_t *o);
void ws_tecla(struct ws *w);                /* la interrupcion de tecla pulsada */
#endif
