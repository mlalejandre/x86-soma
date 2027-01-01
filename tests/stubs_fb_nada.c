/* SOMA_916_STUBS_FB: las funciones del framebuffer que NO pintan (marcar zonas sucias, la pantalla de verdad, el barrido, el
 * cuadro de un juego), de mentira y en un solo sitio para las pruebas del anfitrion que pintan ventanas.
 *
 * Antes cada prueba llevaba su copia (fb_damage estaba en 28), y cada funcion nueva de fb.h que usara una aplicacion rompia
 * todas las pruebas que la compilan hasta anadirla en cada una (test_mdapp_372 se rompio asi). Ahora: una funcion nueva de fb.h
 * que no pinta se anade AQUI y basta. Las que pintan (rellenar, recortar, letras...) siguen en cada prueba, porque cada una las
 * hace a su manera (unas guardan capturas, otras cuentan llamadas).
 * Se enlaza junto a la prueba en el Makefile: ... tests/test_x.c tests/stubs_fb_nada.c ... */
#include <stdint.h>
#include <string.h>
#include "fb.h"

void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h) { (void)x; (void)y; (void)w; (void)h; }
void fb_juego_cuadro(void) {}
/* SOMA_1617_INTEL_PLANO: sin plano */
int fb_filtro_orden(int on) { (void)on; return 0; }   /* SOMA_1624_FILTRO_GRAFICA */
int fb_plano_filtro(int modo, const uint32_t *px, int32_t w, int32_t h, int32_t paso, int32_t x, int32_t y, int32_t dw, int32_t dh) { (void)modo; (void)px; (void)w; (void)h; (void)paso; (void)x; (void)y; (void)dw; (void)dh; return 0; }
int fb_plano_video(const uint8_t *yuv, int32_t w, int32_t h, int32_t x, int32_t y, int32_t dw, int32_t dh) { (void)yuv; (void)w; (void)h; (void)x; (void)y; (void)dw; (void)dh; return 0; }   /* SOMA_1625 */
int fb_plano_orden(int on) { (void)on; return 0; }
int fb_plano_imagen(const uint32_t *px, int32_t w, int32_t h, int32_t paso, int32_t x, int32_t y, int32_t dw, int32_t dh) { (void)px; (void)w; (void)h; (void)paso; (void)x; (void)y; (void)dw; (void)dh; return 0; }
uint32_t fb_hw_width(void) { return 1920; }
uint32_t fb_hw_height(void) { return 1080; }
void fb_get_info(struct fb_info *o) { memset(o, 0, sizeof *o); o->w = 1920; o->h = 1080; }
void fb_medida_cero(void) {}
int fb_medida_lee(struct barrido_medida *o) { memset(o, 0, sizeof *o); o->why = "prueba del anfitrion"; return 0; }
int32_t fb_linea_fisica(int32_t y) { return y; }
uint32_t fb_tema_color(uint32_t c) { return c; }   /* SOMA_927_TEMA_BARRA: sin tema en las pruebas */
int fb_arranque_pendiente(void) { return 0; }   /* SOMA_929_TRANSICION: en las pruebas no hay logo de arranque */
void fb_arranque_transicion(void) {}
void fb_arranque_tick(void) {}
