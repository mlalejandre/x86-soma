/* SOMA_1218_PC_ASPECTO: lo que se suelta en la ventana de SOMA PC, a la carpeta que DOS ve como S: (copia en su hilo). */
#ifndef SOMA_PC_SUELTA_H
#define SOMA_PC_SUELTA_H
#include <stdint.h>
/* rutas separadas por '\n'. 0: en marcha; -1: ya hay otra copia, o no hay memoria. Al acabar llama a fin(mensaje, mal) desde su hilo */
int pcx_recibe(const char *rutas, uint32_t n, void (*fin)(const char *msg, int mal));
#endif
