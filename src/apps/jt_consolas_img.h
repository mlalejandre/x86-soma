/* SOMA_739_RAPIDO: la imagen (PNG) de cada consola, por su clave de la Juegoteca ("md", "snes"...); 0 si no hay */
#ifndef SOMA_JT_CONSOLAS_IMG_H
#define SOMA_JT_CONSOLAS_IMG_H
#include <stdint.h>
const uint8_t *jt_consola_png(const char *clave, uint32_t *n);
#endif
