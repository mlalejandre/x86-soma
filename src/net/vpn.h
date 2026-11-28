/* SOMA_371_VPN: el tunel WireGuard dentro de la pila de red de SOMA.
 * Con la VPN encendida, lo que va a una direccion de AllowedIPs sale cifrado hacia el servidor (ip_send -> vpn_envia) con la
 * direccion del tunel como origen; lo que llega del servidor se descifra al vuelo (udp_input -> vpn_udp_entrada) y entra en la pila
 * como si hubiera llegado por la tarjeta (ip_entrada_tunel). La red local sigue yendo directa (la impresora, el SSH de casa) salvo
 * que AllowedIPs la nombre expresamente; el servidor de la VPN, siempre directo. Con DNS en el perfil, las consultas van por el tunel.
 * Si el servidor deja de contestar, no se vuelve a salir por fuera sin avisar: el trafico del tunel se para hasta que vuelve o se apaga. */
#ifndef SOMA_VPN_H
#define SOMA_VPN_H
#include <stdint.h>
#include "wg_core.h"

enum { VPN_APAGADA = 0, VPN_CONECTANDO = 1, VPN_ACTIVA = 2, VPN_SIN_RESPUESTA = 3, VPN_ERROR = 4 };
struct vpn_info {
    int estado;
    char nombre[64], servidor[140], err[160];
    uint8_t ip[4], pref, srv_ip[4], dns[4];
    uint16_t puerto;
    int hay_dns, todo;                       /* todo = AllowedIPs 0.0.0.0/0 */
    uint64_t bytes_env, bytes_rec, paq_env, paq_rec;
    uint32_t saludo_hace_s;                  /* desde el ultimo saludo bueno (0xFFFFFFFF = nunca) */
    uint32_t encendida_s;
};
/* enciende con un perfil (resuelve el nombre del servidor, si hace falta, y manda el saludo). No espera: mira vpn_estado. */
int  vpn_enciende(const struct wg_conf *c, const char *nombre, char *err, uint32_t ecap);
void vpn_apaga(void);
int  vpn_estado(void);
void vpn_info(struct vpn_info *i);
int  vpn_espera(uint32_t ms);                /* espera a ACTIVA o a ERROR; devuelve el estado */

/* ganchos de la pila */
int  vpn_ruta(const uint8_t dst[4]);                                         /* 1 = va por el tunel */
int  vpn_envia(const uint8_t dst[4], uint8_t proto, const void *d, uint16_t n);
const uint8_t *vpn_origen(const uint8_t dst[4]);                             /* la IP de origen para ese destino */
int  vpn_udp_entrada(const uint8_t src[4], uint16_t sport, uint16_t dport, const uint8_t *d, uint16_t n);   /* 1 = era del tunel */
void vpn_tick(void);                                                         /* hilo de red: saludos, keepalive, caducidad */
uint16_t vpn_mss(const uint8_t dst[4]);                                      /* MSS de TCP hacia ese destino */
const uint8_t *vpn_dns(void);                                                /* el DNS del perfil, si la VPN esta activa; si no, 0 */
const uint8_t *vpn_ip(void);                                                 /* la IP del tunel (0 si apagada) */
#endif
