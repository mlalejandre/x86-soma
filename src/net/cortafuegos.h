/* SOMA_611_CORTAFUEGOS: cortafuegos de entrada sencillo. Por servicio (el servidor web del puerto 80, el ping): todos, solo la red
 * local o nadie; un interruptor que corta todo lo que entra; y «sigilo»: a un puerto cerrado no se contesta (sin RST), de modo que
 * desde fuera no se sabe ni que el equipo esta ahi. Lo que sale (y sus respuestas) no se toca. Se recuerda en /etc/cortafuegos.conf.
 * Las conexiones abiertas y las reglas se ven en Red local > Conexiones (y con la orden `cortafuegos`). */
#ifndef SOMA_CORTAFUEGOS_H
#define SOMA_CORTAFUEGOS_H
#include <stdint.h>
#include "cortafuegos_pol.h"

enum { CF_WEB = 0, CF_PING, CF_NSERV };
int  cf_permite(int servicio, const uint8_t ip[4]);     /* y cuenta lo bloqueado */
int  cf_sigilo(void);                                   /* 1 = a lo que no escucha, ni RST */
void cf_bloqueado_cerrado(void);                         /* un intento a un puerto cerrado (se cuenta) */
int  cf_regla(int servicio);
void cf_pon_regla(int servicio, int regla);
int  cf_cerrado(void);
void cf_pon_cerrado(int si);
void cf_pon_sigilo(int si);
uint32_t cf_bloqueados(int servicio);                   /* CF_NSERV = los de puertos cerrados */
const char *cf_nombre(int servicio);
uint32_t cf_firma(void);
int  cf_cmd(const char *args, char *out, uint32_t cap);  /* orden "cortafuegos" */
#endif
