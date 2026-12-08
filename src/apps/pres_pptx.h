#ifndef SOMA_PRES_PPTX_H
#define SOMA_PRES_PPTX_H
/* SOMA_635_PRES_PPTX: PowerPoint (.pptx, Office Open XML) para Presentaciones.
 *   escribir (pres_pptx.c, en el nucleo: la presentacion es de SOMA): un PPTX que abren PowerPoint, Keynote, Google Slides y
 *            LibreOffice, con el tema (colores y letras), cada diapositiva con su fondo, sus textos (vinetas, niveles, alineacion,
 *            letra, color), formas, imagenes (llenar recortando o encajar), transiciones y notas del orador.
 *   leer    (pres_pptx_lee.c: en x86_64 SOLO en el servicio aislado mimesvc, ring 3; en aarch64 en el nucleo): un PPTX de fuera a
 *            la presentacion de SOMA (diapositivas, textos, formas, imagenes, grupos aplanados, fondos, transiciones y notas). Las
 *            imagenes salen aparte (pr_medios) y su ruta queda como "pptx:N" hasta que el nucleo las guarda. */
#include <stdint.h>
#include "pres_core.h"

/* escribir: los bytes de una imagen de la presentacion (y su tamano en pixeles, para recortar al llenar); 0 si no se puede */
struct pr_pptx_fuente {
    void *u;
    const uint8_t *(*archivo)(void *u, const char *ruta, uint32_t *n, char ext[8], uint32_t *w, uint32_t *h);
    void (*suelta)(void *u, const uint8_t *d);
};
uint8_t *pr_escribe_pptx(const struct pr_pres *p, const struct pr_pptx_fuente *f, uint32_t *n);   /* hj_alloc; 0 sin memoria */

#define PR_MEDIOS 48
struct pr_medio { char ext[8]; uint32_t n; uint8_t *d; };      /* d: hj_alloc */
struct pr_medios { int n; struct pr_medio m[PR_MEDIOS]; };
/* leer: 0 bien (p rellena), -1 no es un PPTX valido (err dice por que). avisos: cuantas cosas no han cabido o no se entienden */
int  pr_lee_pptx(struct pr_pres *p, const uint8_t *d, uint32_t n, struct pr_medios *m, int *avisos, char *err, uint32_t cap);
void pr_medios_suelta(struct pr_medios *m);
#endif
