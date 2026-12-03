#ifndef SOMA_PARTITURA_IA_H
#define SOMA_PARTITURA_IA_H
/* SOMA_463_PARTITURA_IA: la IA en las Partituras. Se le pide musica en castellano ("una melodia allegro en do mayor, 3/4, doce
 * compases", "anade un bajo", "continua 8 compases") y el modelo la escribe en notacion ABC (partitura_abc.h), que pasa al
 * pentagrama. Antes de darla por buena se comprueba (cada compas suma lo que debe; los compases que se pidieron) y, si no,
 * se le pide UNA vez que la corrija diciendole exactamente que falla. El modelo no toca la partitura: solo devuelve texto.
 *  - pt_ia_compone: todo de una vez (bloquea: para el hilo del agente o el de la ventana)
 *  - partitura_ia_pide / _estado / _toma: lo mismo en un hilo propio (la ventana no se para)
 *  - partitura_ia_orbe: desde el orbe o el agente ("crea una melodia..."): compone, la pone en la ventana y la guarda */
#include <stdint.h>
#include "partitura.h"

/* quien contesta (el modelo de SOMA; las pruebas ponen uno falso). 0 = no hay modelo. Devuelve 1 si hay respuesta */
typedef int (*pt_ia_modelo_fn)(const char *sistema, const char *peticion, char *resp, uint32_t cap);
extern pt_ia_modelo_fn pt_ia_modelo;
extern const char *const PT_IA_SISTEMA;

/* lo que se puede saber de la peticion sin el modelo */
int pt_ia_compases_pedidos(const char *peticion);                 /* "doce compases" -> 12; 0 si no lo dice */
int pt_ia_tempo_pedido(const char *peticion);                    /* "allegro" -> 132; 0 si no lo dice */
/* compone (o cambia la partitura actual, si actual != 0: su ABC). 0 bien (P hecha, texto = lo que ha salido); -1 mal (texto = por que) */
int pt_ia_compone(const char *peticion, const char *actual, struct pt_part *P, char *texto, uint32_t cap);

/* en un hilo: 0 = lanzada, -1 = ya hay una en marcha o no hay memoria */
#define PT_IA_LIBRE 0
#define PT_IA_PENSANDO 1
#define PT_IA_LISTA 2
#define PT_IA_FALLO 3
int partitura_ia_pide(const char *peticion, const char *actual);
int partitura_ia_estado(void);
/* recoge el resultado (LISTA: la partitura pasa a *P; FALLO: solo el texto) y deja libre. 0 si habia partitura */
int partitura_ia_toma(struct pt_part *P, char *texto, uint32_t cap);
uint32_t partitura_ia_segundos(void);                             /* desde que se pidio (para la ventana) */
const char *partitura_ia_fase(void);                              /* "componiendo", "comprobando", "corrigiendo" */

/* desde el orbe o el agente */
int partitura_ia_orbe(const char *peticion, char *out, uint32_t cap);
#endif
