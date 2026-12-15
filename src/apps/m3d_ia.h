/* SOMA_813_MODELADO_3D: la IA en Modelado 3D. Se le pide en castellano ("una mesa de comedor con cuatro sillas", "pon la lampara
 * mas alta", "anade una estanteria detras") y el modelo escribe la escena en el formato de texto de m3d.h, que pasa a la vista.
 * Antes de darla por buena se comprueba (lineas que no se entienden, objetos que atraviesan el suelo o flotan sin nada debajo, medidas
 * cero) y, si algo falla, se le pide UNA vez que la corrija diciendole exactamente que. El modelo no toca la escena: solo devuelve
 * texto (como en Partituras, ver partitura_ia.h).
 *  - m3d_ia_disena: todo de una vez (bloquea: para el hilo del agente)
 *  - m3d_ia_pide / _estado / _toma: lo mismo en un hilo propio (la ventana no se para y dice en que fase esta)
 *  - m3d_ia_orbe: desde el orbe o el agente ("disena una silla en 3D"): la disena, la guarda y la abre en la ventana */
#ifndef SOMA_M3D_IA_H
#define SOMA_M3D_IA_H
#include <stdint.h>
#include "m3d.h"

/* quien contesta (el modelo de SOMA; las pruebas ponen uno falso). Devuelve 1 si hay respuesta */
typedef int (*m3d_ia_modelo_fn)(const char *sistema, const char *peticion, char *resp, uint32_t cap);
extern m3d_ia_modelo_fn m3d_ia_modelo;
extern m3d_lee_fn m3d_ia_lector;                                   /* para las mallas que nombre la escena (0: no se cargan) */
extern const char *const M3D_IA_SISTEMA;

/* disena (o cambia la escena actual, si actual != 0: su texto). 0 bien (E rehecha, texto = lo que ha salido); -1 mal (texto = por que) */
int m3d_ia_disena(const char *peticion, const char *actual, struct m3d_escena *E, char *texto, uint32_t cap);

#define M3D_IA_LIBRE 0
#define M3D_IA_PENSANDO 1
#define M3D_IA_LISTA 2
#define M3D_IA_FALLO 3
int m3d_ia_pide(const char *peticion, const char *actual);        /* 0 lanzada; -1 ya hay una o sin memoria */
int m3d_ia_estado(void);
int m3d_ia_toma(struct m3d_escena *E, char *texto, uint32_t cap);  /* LISTA: la escena pasa a E (0); FALLO: solo el texto (-1) */
uint32_t m3d_ia_segundos(void);
const char *m3d_ia_fase(void);

/* desde el orbe o el agente */
int m3d_ia_quiere(const char *mision);                             /* 1 si es de Modelado 3D ("... en 3D", "modela ...") */
int m3d_ia_orbe(const char *peticion, char *out, uint32_t cap);
#endif
