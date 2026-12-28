/* SOMA_1218_PC_ASPECTO: lo que se suelta en la ventana de SOMA PC, a la carpeta que DOS ve como S: (copia en su hilo). */
#ifndef SOMA_PC_SUELTA_H
#define SOMA_PC_SUELTA_H
#include <stdint.h>
/* rutas separadas por '\n'. 0: en marcha; -1: ya hay otra copia, o no hay memoria. Al acabar llama a fin(mensaje, mal) desde su hilo */
int pcx_recibe(const char *rutas, uint32_t n, void (*fin)(const char *msg, int mal));
/* SOMA_1224_MAC_VENTANA: a otra carpeta (madre, por si no esta, y carpeta: constantes); uno y varios: lo que se dice detras del numero de archivos */
int pcx_recibe_en(const char *rutas, uint32_t n, const char *madre, const char *carpeta, const char *uno, const char *varios, void (*fin)(const char *msg, int mal));
/* SOMA_1281_INSTALAR: un juego nuevo para la lista: su carpeta, un comprimido con ella o un programa suelto (rutas separadas por '\n'). Cada uno acaba en su carpeta, dentro de JUEGOS */
int pcx_juego(const char *rutas, uint32_t n, void (*fin)(const char *msg, int mal));
/* SOMA_1294_QUITAR_JUEGOS: borra una carpeta de JUEGOS (su nombre corto) con todo lo que tiene */
int pcx_borra(const char *corto, void (*fin)(const char *msg, int mal));
#endif
