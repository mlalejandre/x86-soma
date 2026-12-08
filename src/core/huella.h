/* SOMA_619_HUELLA: lectores de huellas. Por ahora, la parte que no toca el sensor:
 *   - reconocer el lector por USB (el del T480s es un Synaptics «Prometheus» 06cb:009a) y decir que es y que le falta;
 *   - el sitio donde se enchufara el controlador del protocolo (struct huella_controlador), y
 *   - la pantalla de bloqueo ya preparada para desbloquear con el dedo cuando haya controlador, con su politica de seguridad:
 *       * nunca tras arrancar: la primera vez, contrasena (la huella no abre el llavero, que va con la contrasena);
 *       * tras 5 intentos fallidos seguidos, contrasena;
 *       * si hace mas de 48 h de la ultima contrasena, contrasena;
 *       * nunca para cambiar la contrasena ni nada que no sea desbloquear.
 * El protocolo del 06cb:009a (emparejamiento cifrado, firmware de Lenovo, huellas guardadas en el chip) vendra aparte, probado con
 * el portatil delante: escribir mal en el sensor puede dejarlo sin firmware o desemparejado. */
#ifndef SOMA_HUELLA_H
#define SOMA_HUELLA_H
#include <stdint.h>

/* lo que se sabe de un lector por su identificador USB */
struct huella_modelo { uint16_t vid, pid; const char *nombre; const char *equipos; const char *falta; };
const struct huella_modelo *huella_modelo(uint16_t vid, uint16_t pid);      /* 0 = no es un lector conocido */

/* el controlador del protocolo (cuando lo haya) */
enum { HU_ESPERA = 0, HU_COINCIDE = 1, HU_NO_COINCIDE = -1, HU_ERROR = -2 };
struct huella_controlador {
    const char *nombre;
    uint16_t vid, pid;
    int (*huellas)(void);                 /* cuantas huellas hay guardadas (0 = ninguna: no se ofrece) */
    int (*empieza)(void);                 /* empieza a esperar un dedo; 0 = bien */
    int (*mira)(void);                    /* HU_*; sin bloquear */
    void (*para)(void);
};
int huella_registra(const struct huella_controlador *c);     /* 0 = bien */

/* estado */
enum { HUELLA_NO_HAY = 0, HUELLA_SIN_CONTROLADOR, HUELLA_SIN_HUELLAS, HUELLA_LISTA };
int huella_estado(const struct huella_modelo **m, uint16_t *vid, uint16_t *pid);   /* HUELLA_*; mira el USB (x86_64) */
void huella_texto(char *o, uint32_t cap);                    /* una linea para Ajustes y la orden */
int huella_cmd(const char *args, char *out, uint32_t cap);

/* politica de la pantalla de bloqueo (pura; tests/test_huella_619.c) */
#define HU_MAX_FALLOS 5
#define HU_MAX_MS     (48ull * 3600u * 1000u)
struct huella_politica { int clave_ok; uint64_t clave_ms; uint32_t fallos; };
int  huella_politica_permite(const struct huella_politica *p, uint64_t ahora_ms, const char **por_que);
void huella_politica_clave(struct huella_politica *p, uint64_t ahora_ms);           /* se acaba de escribir bien la contrasena */
void huella_politica_fallo(struct huella_politica *p);
void huella_politica_acierto(struct huella_politica *p);

/* para la pantalla de bloqueo */
void huella_bloqueo_clave_ok(void);                          /* la contrasena se escribio bien */
int  huella_bloqueo_disponible(const char **por_que);        /* 1 = se puede ofrecer el dedo ahora */
int  huella_bloqueo_empieza(void);
int  huella_bloqueo_mira(void);                              /* HU_*: con HU_COINCIDE, se desbloquea */
void huella_bloqueo_para(void);
#endif
