/* SOMA_366_AGENDA_IA: Contactos y Calendario entienden frases libres con el modelo de lenguaje (si lo hay).
 *
 *   "mi tia Ana Garcia vive en Cacabelos en el numero 12 de la calle Melancolia, nacio el 22 de noviembre de 1970"
 *     -> nombre Ana, apellidos Garcia, calle Melancolia 12, ciudad Cacabelos, nacimiento 1970-11-22, grupo Familia, nota "Tia"
 *   "el jueves que viene a las cinco y media dentista en la calle Ancha, avisame una hora antes"
 *     -> cita con fecha, hora, lugar y aviso
 *
 * El modelo contesta con lineas "campo: valor" (mas robusto que JSON con modelos pequenos). Este modulo prepara las peticiones y
 * convierte la respuesta en la ficha o la cita; sin nucleo (tests/test_agenda_ia_366.c). Si no hay modelo o no se entiende su
 * respuesta, Contactos y Calendario usan sus reglas de siempre. */
#ifndef SOMA_AGENDA_IA_H
#define SOMA_AGENDA_IA_H
#include <stdint.h>
#include "contactos_core.h"
#include "agenda_core.h"

extern const char AIA_SYS_CONTACTO[];
extern const char AIA_SYS_CITA[];
/* La respuesta del modelo -> ficha (vacia antes de llamar). Devuelve los campos puestos (0 = no entendi nada util). */
int  aia_contacto(const char *resp, struct ct_contacto *c);
/* Completa lo que el modelo no dio con lo que sacan las reglas de siempre (emails y telefonos sobre todo). */
void aia_completa_contacto(struct ct_contacto *c, const struct ct_contacto *reglas);
/* El texto para pedir una cita: la frase y la fecha y hora de ahora (y = ano...; dsem 0 = lunes) */
void aia_prompt_cita(char *o, uint32_t cap, const char *frase, int y, int m, int d, int h, int mi, int dsem);
/* La respuesta del modelo -> cita (ini en minutos locales). 0 = bien; -1 = sin fecha o sin titulo */
int  aia_cita(const char *resp, struct ag_ev *e);
#endif
