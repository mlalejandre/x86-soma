#ifndef SOMA_COPIAS_H
#define SOMA_COPIAS_H
/* SOMA_605_COPIAS: copias de seguridad de Mi unidad, cifradas e incrementales, en una memoria USB (ver copias.c). Orden: copia. */
#include <stdint.h>
int copia_hacer(const char *destino, const char *clave, char *msg, uint32_t cap);
int copia_restaura(const char *destino, const char *conjunto, const char *que, int en_su_sitio, const char *clave, char *msg, uint32_t cap);
int copia_lista(const char *destino, char *out, uint32_t cap);
int copia_cmd(const char *args, char *out, uint32_t max);
#endif
