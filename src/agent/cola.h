#ifndef SOMA_COLA_H
#define SOMA_COLA_H
/* SOMA_496_COLA: la cola de peticiones a SOMA (como la cola de impresion). Lo que se pide mientras SOMA trabaja no se pierde: se apunta
 * y empieza solo cuando acaba lo anterior. Una tarea se puede pausar para hacer antes otra; despues se reanuda con lo que ya se habia
 * hecho como contexto. Esta parte es pura (sin reloj, hilos ni memoria dinamica): se prueba en el anfitrion (tests/test_cola_496.c).
 * El escritorio (src/ui/gui_agente.c) la alimenta y arranca las misiones; la orden "agentes cola" la lista.
 *
 * Carriles: cuantas tareas pueden usar el modelo de lenguaje a la vez. Dependen del modelo enlazado (un servidor local con N ranuras
 * de llama.cpp --parallel N, un proveedor en la nube que atiende varias peticiones). cola_siguiente() ya reparte segun los carriles que
 * se le den; el escritorio usa min(carriles del modelo, nucleos del agente), y el agente (src/agent/agent.c) atiende hoy una mision
 * a la vez porque guarda su estado en variables globales. Las tareas que siguen solas en su aplicacion (un dibujo en Paint) si corren
 * en paralelo con la mision del agente: quedan en la cola como "en segundo plano". */
#include <stdint.h>

#define COLA_MAX          8
#define COLA_TXT          256                 /* lo que admite el orbe (SOMA_AGENT_CMD_MAX) */
#define COLA_HECHO        640                 /* pasos ya hechos de una tarea pausada */
#define COLA_RESP         2048                /* la respuesta que se guarda de una tarea terminada */
#define COLA_CARRILES_MAX 4

enum { CT_LIBRE = 0, CT_ESPERA, CT_MARCHA, CT_PAUSANDO, CT_PAUSADA, CT_FONDO, CT_HECHA, CT_ERROR };

struct cola_t {
    uint32_t id; int est;
    char txt[COLA_TXT];
    char hecho[COLA_HECHO]; uint32_t npasos;  /* ordenes que ya se hicieron (una por linea) */
    uint32_t pausas;                          /* veces que se ha pausado */
    uint64_t alta_ms, ini_ms, fin_ms;
    char resp[COLA_RESP]; int vista;          /* la respuesta (tareas terminadas) y si ya se ha visto */
};
struct cola { struct cola_t t[COLA_MAX]; int n; uint32_t sig, ver; };

void cola_inicia(struct cola *c);
int  cola_mete(struct cola *c, const char *txt, uint64_t ms);      /* al final, en espera: indice, -1 llena (de pendientes) */
int  cola_busca(const struct cola *c, uint32_t id);                /* indice o -1 */
int  cola_cuantas(const struct cola *c, int est);
int  cola_pendientes(const struct cola *c);                        /* en espera + pausadas */
int  cola_marcha(const struct cola *c);                            /* la que usa el agente (en marcha o pausando), -1 ninguna */
int  cola_siguiente(const struct cola *c, int carriles);           /* la que toca arrancar (por orden de la lista), -1 ninguna o sin carril */
void cola_estado(struct cola *c, int i, int est, uint64_t ms);
void cola_paso(struct cola *c, int i, const char *orden);          /* un paso hecho (orden del agente) */
void cola_fin(struct cola *c, int i, int ok, const char *resp, uint64_t ms);
void cola_quita(struct cola *c, int i);
void cola_delante(struct cola *c, int i);                          /* pasa delante de las pendientes y de la que esta en marcha */
int  cola_mision(const struct cola *c, int i, char *out, uint32_t cap);   /* el texto de la mision (con lo hecho si se reanuda); longitud */
int  cola_larga(const char *txt);                                  /* tarea larga (dibujo, partitura, documento, programa, informe) */
int  cola_dibujo(const char *txt);                                 /* un dibujo (lo hace Paint por su cuenta) */
int  cola_recomienda_pausa(const char *actual, uint64_t lleva_ms, const char *nueva);   /* 1 = mejor pausar la actual */
int  cola_carriles(int ranuras_local, int nubes);                  /* carriles del modelo enlazado (1..COLA_CARRILES_MAX) */
int  cola_ranuras_props(const char *json);                         /* "total_slots" de /props de llama.cpp; 0 si no viene */
const char *cola_est_nombre(int est);
void cola_corto(const char *txt, char *out, uint32_t cap, uint32_t maxc);   /* el texto en una linea, cortado con "..." */
int  cola_lista(const struct cola *c, int carriles, int nucleo, char *out, uint32_t cap);   /* para "agentes cola" */

/* ---- en SOMA ---- */
extern struct cola cola_sis;                                       /* la de SOMA (la toca solo el hilo del escritorio) */
extern volatile uint32_t cola_pide_quitar;                         /* "agentes cola quita N" desde otro hilo: id a quitar */
extern int cola_carriles_sis, cola_nucleo_sis;
int cola_cmd(const char *args, char *out, uint32_t cap);
#endif
