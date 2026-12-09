/* SOMA_646_ORQUESTA: acciones sobre los archivos y carpetas de la persona pedidas con sus palabras (ver orquesta.c) */
#ifndef ORQUESTA_H
#define ORQUESTA_H
#include <stdint.h>
/* 1 = era una de esas peticiones y la respuesta (lo hecho, o por que no) esta en out; 0 = no es para esto */
int orquesta_archivo(const char *mision, char *out, uint32_t cap);
#endif
