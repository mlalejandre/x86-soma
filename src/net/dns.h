#ifndef MYOS_DNS_H
#define MYOS_DNS_H

#include <stdint.h>

/* Servidor DNS (SLIRP: 10.0.2.3). */
extern uint8_t net_dns[4];

/* Resuelve un registro A. 1 = OK, 0 = fallo/timeout. */
int dns_resolve(const char *name, uint8_t *ip_out, uint32_t timeout_ms);
void dns_tardanza(uint32_t *n, uint32_t *media, uint32_t *peor);   /* SOMA_1110: lo que tarda el servidor de nombres, desde la ultima vez */
uint32_t dns_repetidas(void);                    /* SOMA_1108: preguntas que hubo que repetir, desde el arranque */
int dns_ya(const char *name, uint8_t *ip_out);   /* SOMA_1101_RED_SIN_ESPERAS: sin esperar: 1 resuelto, 0 todavia no (se vuelve a llamar), -1 no hay */

#endif
