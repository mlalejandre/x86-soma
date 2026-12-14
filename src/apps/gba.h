/* SOMA_710_GBA: la Game Boy Advance (2001) de Nintendo.
 *   - el ARM7TDMI (arm7.c) a 16,78 MHz, con el coste de cada zona de memoria y el bufer de precarga de la ROM;
 *   - la imagen de 240 x 160: los modos 0 a 5 (cuatro planos de casillas, los afines con su giro y su zoom, y los tres de mapa de
 *     bits), 128 sprites normales y afines (con el tamano doble), las ventanas 0, 1, la de sprites y la de fuera, la mezcla alfa y el
 *     aclarado y oscurecido, los sprites semitransparentes y el mosaico;
 *   - las 228 lineas de 1232 ciclos con el retrazado, el horizontal y la linea elegida, y sus interrupciones;
 *   - las cuatro DMA (inmediata, en el retrazado, en el horizontal y la del sonido), los cuatro temporizadores (con el encadenado);
 *   - el sonido: los cuatro canales de la Game Boy (dmg_son.c) y los dos de muestras (Direct Sound) con sus colas de 32 bytes, en
 *     estereo;
 *   - las partidas del cartucho: SRAM, Flash de 64 y 128 KB y EEPROM de 512 bytes y 8 KB, adivinadas por la cadena que deja la
 *     biblioteca de Nintendo en la ROM;
 *   - la BIOS: la del usuario si la pone (gba_bios.bin) o una propia: los vectores, la interrupcion que llama a la del juego, la
 *     espera de interrupciones en codigo ARM y el resto de llamadas (division, raiz, arcotangente, copias, descompresion LZ77, Huffman
 *     y RLE, desfiltros, giros y zooms) hechas aqui;
 *   - partidas guardadas.
 * Puro: sin memoria dinamica ni coma flotante; se prueba en tests/test_gba_710.c. */
#ifndef SOMA_GBA_H
#define SOMA_GBA_H
#include <stdint.h>
#include "arm7.h"
#include "dmg_son.h"

#define GBA_ANCHO 240
#define GBA_ALTO 160
#define GBA_ROM_MAX (32u << 20)
#define GBA_BIOS_TAM 16384u
enum { GBA_A = 1, GBA_B = 2, GBA_SELECT = 4, GBA_START = 8, GBA_DCHA = 16, GBA_IZQ = 32, GBA_ARRIBA = 64, GBA_ABAJO = 128, GBA_R = 256, GBA_L = 512 };
enum { GG_NADA, GG_SRAM, GG_FLASH64, GG_FLASH128, GG_EEPROM };

struct gba_dma { uint32_t org, dst, n; uint8_t activa; };
struct gba_tem { uint16_t cnt; int32_t resto; };
struct gba {
    struct arm7 cpu;
    uint8_t ewram[256 * 1024], iwram[32 * 1024], vram[96 * 1024], oam[1024], pal[1024];
    uint8_t io[0x400];
    struct gba_dma dma[4];
    struct gba_tem tem[4];
    int8_t fifo[2][32]; uint8_t fifo_lee[2], fifo_n[2]; int8_t ds[2];
    struct dmg_son son; int32_t son_resto, son_sec;
    int linea; int32_t ciclo;
    int32_t ref[2][2];                  /* los puntos de referencia internos de BG2 y BG3 (x, y) */
    uint32_t bios_ultimo;
    /* las partidas del cartucho */
    uint8_t guarda[128 * 1024];
    uint8_t fl_paso, fl_orden, fl_id, fl_banco, fl_borrar;
    uint8_t ee_bits_dir;                /* 6 o 14 (0: aun no se sabe) */
    uint8_t ee_modo, ee_op; uint16_t ee_n; uint32_t ee_dir; uint64_t ee_buf, ee_dato;
    uint16_t teclas;
    uint64_t cuadros;
    /* lo que no va en las partidas guardadas */
    const uint8_t *rom; uint32_t rom_tam;
    const uint8_t *bios_usuario;
    int tipo_guarda, guarda_sucia, cuadro_listo;
    int frec_salida; uint32_t frac; int32_t hp_l, hp_r, pa_l, pa_r;
    int16_t buf[4096]; int n;
    /* SOMA_781_DECO_GBA: el Deconstructor ve cada instruccion (la direccion y el CPSR: el modo Thumb), antes de hacerla. Fuera de
     * la partida guardada; gba_carga lo pone a 0 */
    void (*deco_traza)(void *ctx, uint32_t pc, uint32_t cpsr);
    void *deco_ctx;
    uint32_t pantalla[GBA_ANCHO * GBA_ALTO];
    uint32_t *destino;
    char titulo[40], codigo[8];
};

/* bios: la del usuario (16 KB) o 0 para la propia. 0 bien */
int  gba_carga(struct gba *g, const uint8_t *rom, uint32_t tam, const uint8_t *bios, uint32_t bios_tam, const char *ruta);
void gba_reinicia(struct gba *g);
void gba_cuadro(struct gba *g);
void gba_pon_salida(struct gba *g, int frec);
int  gba_saca(struct gba *g, int16_t *o, int max);
uint32_t gba_estado_tam(void);
uint32_t gba_estado_guarda(const struct gba *g, uint8_t *b, uint32_t cap);
int  gba_estado_carga(struct gba *g, const uint8_t *b, uint32_t n);
int  gba_cabecera(const uint8_t *rom, uint32_t tam);    /* 1 si la cabecera tiene el 0x96 y la suma bien */
const char *gba_guarda_nombre(int tipo);
uint32_t gba_guarda_tam(const struct gba *g);
/* piezas (pruebas) */
uint32_t gba_lee32(struct gba *g, uint32_t a);
uint16_t gba_lee16(struct gba *g, uint32_t a);
uint8_t gba_lee8(struct gba *g, uint32_t a);
void gba_esc32(struct gba *g, uint32_t a, uint32_t v);
void gba_esc16(struct gba *g, uint32_t a, uint16_t v);
void gba_esc8(struct gba *g, uint32_t a, uint8_t v);
void gba_linea(struct gba *g, int y, uint32_t *o);
int  gba_paso(struct gba *g);
#endif
