#ifndef SOMA_PERMISOS_H
#define SOMA_PERMISOS_H
/* SOMA_604_PERMISOS: quien puede usar la camara, el microfono, la pantalla (capturas y grabaciones), Mi unidad y los USB.
 * Tres "quienes": las aplicaciones de SOMA (lo que abres tu), el agente de IA (lo que hace SOMA por su cuenta o cuando se lo pides)
 * y tus programas (Python, C y JavaScript que ejecutas: procesos de ring 3, que ya iban por capacidades). Se eligen en
 * Ajustes > Privacidad (y con la orden permisos); por defecto, todo permitido, como antes. Cuando la camara, el microfono o la
 * grabacion de pantalla estan en uso se ve en la barra. /etc/permisos.conf. */
#include <stdint.h>
enum { PR_CAMARA = 0, PR_MICRO, PR_PANTALLA, PR_USUARIO, PR_USB, PR_N };
enum { PQ_APPS = 0, PQ_AGENTE, PQ_PROGRAMAS, PQ_N };
#define PERM_DENEGADO (-13)
int  perm_ok(int recurso);                         /* para quien llama ahora (hilo del agente, proceso de usuario o aplicacion) */
int  perm_ok_de(int recurso, int quien);
int  perm_quien(void);
void perm_pon(int recurso, int quien, int si);     /* y lo guarda */
int  perm_de(int recurso, int quien);
uint32_t perm_version(void);
const char *perm_recurso_nombre(int r);
const char *perm_quien_nombre(int q);
/* en uso ahora: bits 1 << PR_CAMARA | PR_MICRO | PR_PANTALLA */
uint32_t perm_en_uso(void);
/* ultimo uso denegado (para avisar): recurso, quien y cuando (ms); 0 si nunca */
uint64_t perm_ultima_negativa(int *recurso, int *quien);
int  perm_cmd(const char *args, char *out, uint32_t max);
#endif
