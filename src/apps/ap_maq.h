/* SOMA_1243_APPLE_1_Y_II: los Apple de antes del Mac, dentro de SOMA MAC: el Apple 1 (1976) y el Apple II (1977), con un 6502 a 1,02 MHz. Puro: los sectores los
 * pide fuera, como mac_maq.h. Las ROM las pone el autor.
 *   Apple 1: 32 KB, un 6821 para el teclado y la pantalla, que es un terminal de 40 x 24 al que solo se le mandan letras. ROM: los 256 bytes del monitor de Wozniak y,
 *            si estan, los 4 KB de su BASIC, en E000h.
 *   Apple II: 48 KB y los 16 de la tarjeta de lenguaje; texto, bloques de 16 colores y 280 x 192; altavoz; mandos (el raton), y dos disqueteras Disk II en la ranura 6,
 *            leidas y escritas grupo a grupo, como las de verdad. ROM: 12 KB y, si esta, la de 256 bytes de la disquetera; si no, vale la propia (mac_rom.c las conoce). */
#ifndef SOMA_AP_MAQ_H
#define SOMA_AP_MAQ_H
#include <stdint.h>
#include "cpu6502.h"
#define AP_HZ   1020484u
#define AP_W    560u                              /* cada punto, dos de ancho y dos de alto */
#define AP_H    384u
#define AP_RAM  65536u
#define AP_PISTA 6656u
enum { AP_UNO = 1, AP_DOS = 2 };
struct ap_disco { uint32_t sect, largo, ult_e; int media, pista; int64_t ref, leido; uint8_t solo, po, nib, sucia, n[AP_PISTA], s[AP_PISTA]; };      /* media: el cabezal, en medias pistas; pista: la que hay en n (los grupos) y en s (los sectores), o -1 */
struct ap_maq {
    struct c6502 c; int modelo; uint8_t *ram; const uint8_t *rom; uint32_t rom_n, factor, resto; uint64_t t, linea_t; uint32_t linea, cuadros;
    uint8_t *rd[256], *wr[256], prom[256], prom_mia;
    uint8_t tecla, modos, lc, lc_pre, pant, modo_l[192], pinta;      /* modos: 1 texto, 2 mixto, 4 pagina 2, 8 alta; lc: 1 leer RAM, 2 escribir, 4 banco 1 */
    uint8_t cra, crb, ddrb, dsp, dsp_va, txt[24][40], cx, cy;      /* el Apple 1 */
    uint32_t mx, my; uint8_t bot; uint64_t mando_t;
    uint64_t son_fin, son_ult; uint32_t son_alto; int32_t son_med; uint8_t alt; int16_t son[4096]; uint32_t son_n;
    struct ap_disco d[2]; uint8_t fases, q6, q7, unidad, motor, sin, dato, pide, escribiendo; uint64_t motor_fin, esc_t;
    void *ctx; int (*sectores)(void *ctx, int u, uint32_t lba, uint32_t n, uint8_t *b, int esc);      /* 0, hecho; 1, hay que esperar; -1, mal */
    void (*cuadro)(void *);      /* SOMA_1255_CUADRO: justo al acabar de pintarse la imagen, para hacerle la foto entera */
};
int  ap_enciende(struct ap_maq *m, int modelo, uint8_t *ram, const uint8_t *rom, uint32_t rom_n);      /* ram: AP_RAM bytes. -1: la ROM no vale */
void ap_reinicia(struct ap_maq *m, int del_todo);      /* 0: la tecla RESET */
int  ap_corre(struct ap_maq *m, uint32_t us, uint32_t *faltan);      /* 1: espera un sector */
int  ap_tecla(struct ap_maq *m, uint8_t c);            /* una letra (80h: la tecla RESET); 0 si aun no ha recogido la anterior */
int  ap_guarda(struct ap_maq *m);           /* SOMA_1253: lo que quede por escribir en los disquetes. 1: atiende el disco y repite */
void ap_disco(struct ap_maq *m, int u, uint32_t sect, int modo);      /* modo: 1, solo leer; 2, en orden de ProDOS */
void ap_imagen(const struct ap_maq *m, uint32_t *px);
uint64_t ap_firma(const struct ap_maq *m);
uint32_t ap_informe(const struct ap_maq *m, char *o, uint32_t cap);
#endif
