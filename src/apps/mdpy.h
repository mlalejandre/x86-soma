/* SOMA_723_CREADOR_MD: el puente para crear juegos de Mega Drive en Python.
 * Un juego es un archivo .py con "from megadrive import *": Python de verdad (lo que se escribe es Python valido), pero de un
 * subconjunto que se compila a la Mega Drive: enteros, listas de enteros fijas, if/elif/else, while, for ... in range(...) o en una
 * lista, def con parametros y return, y las funciones del modulo megadrive (sprites, fondos, texto, mandos, sonido...). Las imagenes
 * se dibujan con texto ("..11..") y las paletas son listas de colores 0xRGB. mdpy_compila lo convierte en una ROM: el motor
 * (mdpy_motor.s, 68000) y detras el juego compilado a su codigo de pila. Puro: sin memoria dinamica ni sistema; en x86_64 corre
 * en el proceso de la consola (ring 3) al cargar el juego. La referencia del lenguaje esta en mdpy_ref.c (MDPY_REFERENCIA). */
#ifndef SOMA_MDPY_H
#define SOMA_MDPY_H
#include <stdint.h>

#define MDPY_ROM_MAX   (1u << 20)                /* la ROM que sale, como mucho */
#define MDPY_FUENTE_MAX (256u << 10)             /* el .py, como mucho */
struct mdpy_error { int linea; char msg[200]; };
/* 0 = bien (la ROM en rom, *tam bytes); si no, -1 y err con la linea (1...) y el motivo, en castellano */
int mdpy_compila(const char *src, uint32_t n, const char *nombre, uint8_t *rom, uint32_t cap, uint32_t *tam, struct mdpy_error *err);
/* es un juego para el puente: un .py que importa megadrive */
int mdpy_es_juego(const char *ruta, const uint8_t *cab, uint32_t n);
/* el ultimo fallo de mdpy_compila (para emu_sis: por que no se juega) */
const char *mdpy_ultimo_error(void);
extern const char MDPY_REFERENCIA[];             /* mdpy_ref.c: lo que necesita saber quien escribe un juego (y la IA) */
extern const char MDPY_EJEMPLO[];                /* un juego entero, corto, que compila */
#endif
