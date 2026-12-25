#ifndef MYOS_NET_H
#define MYOS_NET_H

#include <stdint.h>

extern uint8_t net_mac[6];
void net_arp_flush(void);                       /* SOMA_170: olvida las MAC aprendidas (cambio de red) */
extern uint8_t net_ip[4];
extern uint8_t net_gateway[4];
extern uint8_t net_netmask[4];    /* PARCHE 081 */
extern uint8_t net_dns[4];

/* Inicializa el driver y la capa Ethernet. 1 = OK. */
int net_init(void);

/* Procesa como maximo una trama pendiente. 1 si habia trama. */
int net_poll(void);

/* Paso de espera: recibe una trama y cede la CPU (salvo dentro de un handler RX). */
void net_wait_step(void);
void net_drena(void);          /* SOMA_1101_RED_SIN_ESPERAS: atiende lo que haya llegado y vuelve, sin dormir */

/* Cerrojo global de red (recursivo): serializa http/dns/icmp/llm entre hilos. */
void net_lock(void);
void net_client_lock(void);    /* SOMA_PARCHE_013_NETLOCK */
void net_client_unlock(void);
void net_unlock(void);

/* Resuelve ip -> MAC (cache + ARP request). 1 = OK, 0 = timeout. */
int arp_resolve(const uint8_t *ip, uint8_t *mac_out, uint32_t timeout_ms);

/* Vuelca la tabla de cache ARP real a out. Devuelve longitud. */
int arp_format_cache(char *out, uint32_t max);

/* Prueba de la capa Ethernet/ARP. */
void net_run_arp_test(void);

/* SOMA_370_SSH: pregunta por ARP a toda la red local (una /24 como mucho) y devuelve cuantos equipos contestaron en ms */
int arp_barrido(uint8_t ips[][4], int max, uint32_t ms);

/* SOMA_437_RED: barrido ARP de la red local (red24 = los tres primeros octetos). No toca la cache ARP. */
void arp_barrido_empieza(const uint8_t red24[3]);
void arp_barrido_pide(uint8_t ultimo);
int  arp_barrido_visto(uint8_t ultimo, uint8_t mac[6]);
void arp_barrido_acaba(void);
const char *net_describe(void);          /* SOMA_162: IP y tarjeta, para la portada */
#endif
