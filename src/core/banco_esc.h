/* SOMA_1601_BANCO: el banco del escritorio (escritorio banco). Ver banco_esc.c */
#ifndef SOMA_BANCO_ESC_H
#define SOMA_BANCO_ESC_H
#include <stdint.h>
int banco_esc_orden(const char *args, char *out, uint32_t max);   /* "" lo pone en marcha (0 = en marcha); "estado" dice como va o donde se guardo */
#endif
