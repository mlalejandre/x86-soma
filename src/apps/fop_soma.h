#ifndef SOMA_FOP_SOMA_H
#define SOMA_FOP_SOMA_H
/* SOMA_762_MOTOR_ARCHIVOS: las operaciones del motor de archivos (fop.h) sobre los discos de SOMA. */
#include "fop.h"

int  fop_soma_abre(struct fop_ops *o);          /* 0 = bien; reserva el contexto */
void fop_soma_cierra(struct fop_ops *o);
int  fop_soma_es_big(const char *p);            /* "/big" o "/big/...": el almacen BIGFS */
int  fop_soma_escribible(const char *p);        /* lo que la persona puede cambiar (Mi unidad, /tmp, USB exFAT, carpeta de ROM, BIGFS) */
int  fop_soma_mismo_disco(const char *a, const char *b);   /* SOMA_764: arrastrar entre dos rutas del mismo disco mueve */

#endif
