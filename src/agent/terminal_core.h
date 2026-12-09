/* SOMA_647_TERMINAL: lo que hace comoda la Terminal, sin nucleo (prueba en el anfitrion: tests/test_terminal_647.c).
 *   - la carpeta actual (cd, pwd): rutas relativas, "~" (Mi unidad), "." y ".."
 *   - reescribir los argumentos de las ordenes de archivos con la carpeta actual
 *   - completar con Tab ordenes y rutas (con la lista de opciones si hay varias)
 *   - sugerir la orden que se quiso escribir ("lsit" -> listar, ls) */
#ifndef TERMINAL_CORE_H
#define TERMINAL_CORE_H
#include <stdint.h>
#include "arch_lista.h"

#define TC_CASA "/usuario"                          /* "~" */

/* une la carpeta actual y lo escrito (absoluto, relativo, ~, ., ..) en una ruta absoluta limpia. 0 = bien */
int tc_ruta(const char *cwd, const char *arg, char *out, uint32_t cap);
/* "/usuario/Documentos" -> "~/Documentos" (para el indicador) */
void tc_ruta_corta(const char *ruta, char *out, uint32_t cap);
/* la linea con las rutas relativas de las ordenes de archivos ya completas con la carpeta actual. 1 = cambiada, 0 = igual
 * (no se toca si lleva ; | > && o no es una orden de archivos) */
int tc_reescribe(const char *cwd, const char *linea, char *out, uint32_t cap);

/* distancia de edicion (con transposiciones), cortada en max+1 */
int tc_distancia(const char *a, const char *b, int max);
/* las ordenes mas parecidas (distancia <= 2, o la palabra es su comienzo): hasta max nombres en out, las mejores primero */
int tc_sugiere(const char *palabra, const char *const *nombres, int n, const char **out, int max);

/* 1 si la palabra es claramente una errata de una orden (en *mejor): "agneda" -> agenda, "lsit" -> listar */
int tc_errata_clara(const char *palabra, const char *const *nombres, int n, const char **mejor);
/* Tab. `ordenes`: los nombres de las ordenes; lee: para las carpetas (puede ser 0). Escribe en `nueva` la linea completada y, si
 * hay varias opciones, en `lista` las opciones separadas por dos espacios. 0 = nada que hacer, 1 = completada, 2 = varias */
int tc_completa(const char *linea, const char *cwd, const char *const *ordenes, int n_ordenes, al_lee_fn lee, void *ctx,
                struct al_ent *ents, int max_ents, char *nueva, uint32_t ncap, char *lista, uint32_t lcap);
/* SOMA_649_TERMINAL_VIVA: la linea de estado mientras algo trabaja. fase != 0: una mision de SOMA (fase de gui_fase, orden
 * en curso); fase == 0: una orden lenta (orden = la orden). Escribe " SOMA: buscando - 12 s   (Ctrl+C para parar)". */
void tc_estado(const char *fase, const char *orden, uint32_t segundos, char *out, uint32_t cap);
#endif
