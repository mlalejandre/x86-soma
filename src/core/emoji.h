/* SOMA_620_EMOJI: emoji en color (imagenes de Noto Emoji, 32x32) en todo el texto del sistema y un selector (Control+.).
 * El texto que contiene un emoji conocido lo dibuja en color al tamano de la letra (web_font.c y gui_font.c preguntan aqui);
 * los selectores de variante (U+FE00..FE0F) y la union de anchura cero no ocupan. */
#ifndef SOMA_EMOJI_H
#define SOMA_EMOJI_H
#include <stdint.h>
int  emoji_tiene(uint32_t cp);                                 /* 1 si hay imagen para ese punto de codigo */
int  emoji_n(void);
uint32_t emoji_cp(int i);                                      /* el i-esimo, en el orden del selector */
int  emoji_cat(int i);
int  emoji_ncat(void);
const char *emoji_nombre_cat(int c);
/* la imagen 32x32 (0xAARRGGBB, alfa directo) en out; 0 = bien */
int  emoji_decodifica(uint32_t cp, uint32_t out[32 * 32]);
/* reduce/amplia la imagen a t x t (filtro de area/bilineal) */
void emoji_escala(const uint32_t in[32 * 32], uint32_t *out, int t);
int  emoji_utf8(uint32_t cp, char out[5]);                     /* bytes */
/* dibuja el emoji con su esquina en (x, y) y lado t (pixeles); alfa 0..255 */
void emoji_dibuja(int32_t x, int32_t y, int t, uint32_t cp, uint32_t alfa);
/* selector */
extern volatile int emoji_selector_pedido;
#endif
