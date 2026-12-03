/* SOMA_454_ORTOGRAFIA: el diccionario del sistema (el de espanol, incrustado) y el personal del usuario
 * (/usuario/.diccionario_personal, una palabra por linea). Se carga la primera vez que hace falta. */
#ifndef SOMA_ORTOGRAFIA_SIS_H
#define SOMA_ORTOGRAFIA_SIS_H
#include <stdint.h>
#include "ortografia.h"
#define ORT_PERSONAL "/usuario/.diccionario_personal"
struct or_dic *ort_sistema(void);                       /* 0 si no hay diccionario (o no hay memoria) */
int  ort_anade_personal(const char *w, uint32_t n);     /* la anade y guarda el archivo: 1 si la anadio */
int  ort_quita_personal(const char *w, uint32_t n);
uint32_t ort_generacion(void);                          /* cambia cada vez que cambia el diccionario personal */
#endif
