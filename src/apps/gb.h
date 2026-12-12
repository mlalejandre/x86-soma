/* SOMA_707_GAMEBOY: la Game Boy (1989) y la Game Boy Color (1998) de Nintendo.
 *   - el Sharp SM83 (LR35902): el juego de instrucciones entero con el prefijo CB, HALT (con su fallo), STOP y la doble velocidad
 *     de la Color;
 *   - la imagen: el fondo, la ventana (con su contador de lineas propio) y 40 sprites (10 por linea, de 8x8 u 8x16), con los modos
 *     del STAT y sus interrupciones; en la Color, los dos bancos de VRAM, los atributos del fondo, las 8+8 paletas de 15 bits y la
 *     HDMA;
 *   - el sonido: dos canales cuadrados (el 1 con barrido), el de onda, el de ruido, la secuencia de 512 Hz, en estereo;
 *   - el temporizador (DIV, TIMA con el flanco), el mando, el puerto serie sin cable, la DMA de los sprites;
 *   - los cartuchos: sin mapeador, MBC1, MBC2, MBC3 (con el reloj) y MBC5, con su RAM a pilas;
 *   - partidas guardadas.
 * Sin ROM de arranque: los registros empiezan como los deja la de verdad. Puro, sin memoria dinamica; se prueba en el anfitrion
 * (tests/test_gb_707.c). */
#ifndef SOMA_GB_H
#define SOMA_GB_H
#include <stdint.h>
#include "dmg_son.h"        /* SOMA_710: el sonido, compartido con la Advance */

#define GB_ANCHO 160
#define GB_ALTO 144
#define GB_ROM_MAX (8u << 20)
#define GB_RAM_MAX (128u * 1024u)
enum { GB_DCHA = 1, GB_IZQ = 2, GB_ARRIBA = 4, GB_ABAJO = 8, GB_A = 16, GB_B = 32, GB_SELECT = 64, GB_START = 128 };

struct gb {
    /* el procesador */
    uint8_t a, f, b, c, d, e, h, l; uint16_t sp, pc;
    uint8_t ime, ime_pend, parado, fallo_halt, detenido;
    uint8_t ie, ifl;
    /* la memoria */
    uint8_t vram[0x4000], wram[0x8000], oam[0xA0], hram[0x80], io[0x80];
    uint8_t cram_bg[64], cram_obj[64];
    uint8_t vbanco, wbanco, doble, cgb;
    /* el cartucho */
    uint8_t mbc, ram_on, modo1, banco2, rtc_sel, rtc_latch_ant;
    uint16_t banco;
    uint8_t rtc[5], rtc_lat[5]; uint32_t rtc_ciclos;
    uint8_t sram[GB_RAM_MAX];
    /* la imagen */
    int32_t ppu_ciclos; uint8_t ventana_linea, stat_linea_ant, hdma_on; uint16_t hdma_org, hdma_dst; uint8_t hdma_n;
    /* el temporizador, el serie */
    uint16_t div; int32_t serie;
    uint8_t botones;
    /* el sonido */
    struct dmg_son son;
    uint64_t cuadros;
    /* lo que no va en las partidas guardadas */
    uint8_t *rom; uint32_t rom_tam, rom_bancos, ram_tam;
    int pilas, sram_sucia, cuadro_listo;
    int32_t usados;                    /* los ciclos ya gastados en la instruccion que va */
    int frec_salida; uint32_t frac; int32_t pa_l, pa_r, hp_l, hp_r;
    int16_t buf[4096]; int n;
    uint32_t paleta_dmg[4];
    uint32_t pantalla[GB_ANCHO * GB_ALTO];
    uint32_t *destino;
    char titulo[40];
    /* SOMA_731_DECONSTRUCTOR: quien quiera oir lo que se escribe en el sonido (FF10-FF3F): el Deconstructor graba el VGM. No va en
     * las partidas guardadas y gb_reinicia no lo toca */
    void (*oye)(void *ctx, uint8_t reg, uint8_t v);
    void *oye_ctx;
};

/* modo: -1 segun el cartucho, 0 Game Boy, 1 Game Boy Color. 0 bien */
int  gb_carga(struct gb *g, uint8_t *rom, uint32_t tam, int modo, const char *ruta);
void gb_reinicia(struct gb *g);
void gb_cuadro(struct gb *g);
void gb_pon_salida(struct gb *g, int frec);
int  gb_saca(struct gb *g, int16_t *o, int max);
uint32_t gb_estado_tam(void);
uint32_t gb_estado_guarda(const struct gb *g, uint8_t *b, uint32_t cap);
int  gb_estado_carga(struct gb *g, const uint8_t *b, uint32_t n);
int  gb_es_color(const uint8_t *rom, uint32_t tam);     /* 2 solo Color, 1 tambien Color, 0 de la Game Boy */
int  gb_cabecera_ok(const uint8_t *rom, uint32_t tam);  /* el logotipo de Nintendo y la suma de la cabecera */
const char *gb_mbc_nombre(int mbc);
/* piezas (pruebas) */
uint8_t gb_bus_lee(struct gb *g, uint16_t a);
void gb_bus_esc(struct gb *g, uint16_t a, uint8_t v);
int  gb_paso(struct gb *g);                              /* una instruccion (o interrupcion); los ciclos */
/* SOMA_731_DECONSTRUCTOR: donde esta en la ROM la direccion a (0000-7FFF) con los bancos de ahora; 0xFFFFFFFF si no es ROM */
uint32_t gb_rom_dir(const struct gb *g, uint16_t a);
#endif
