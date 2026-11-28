/* SOMA_371_VPN: la pila de red sin el tunel (pruebas de red en el anfitrion que no enlazan src/net/vpn.c): la VPN siempre apagada. */
#include <stdint.h>
extern uint8_t net_ip[4];
int vpn_ruta(const uint8_t dst[4]) { (void)dst; return 0; }
int vpn_envia(const uint8_t dst[4], uint8_t proto, const void *d, uint16_t n) { (void)dst; (void)proto; (void)d; (void)n; return -1; }
const uint8_t *vpn_origen(const uint8_t dst[4]) { (void)dst; return net_ip; }
int vpn_udp_entrada(const uint8_t src[4], uint16_t sport, uint16_t dport, const uint8_t *d, uint16_t n) { (void)src; (void)sport; (void)dport; (void)d; (void)n; return 0; }
uint16_t vpn_mss(const uint8_t dst[4]) { (void)dst; return 1460; }
const uint8_t *vpn_dns(void) { return 0; }
const uint8_t *vpn_ip(void) { return 0; }
