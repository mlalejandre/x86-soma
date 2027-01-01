#ifndef MYOS_TCP_H
#define MYOS_TCP_H

#include <stdint.h>

#define TCP_EOF   (-1)
#define TCP_ERR   (-2)

int tcp_connect(const uint8_t *dst_ip, uint16_t dst_port, uint32_t timeout_ms);
int tcp_send(int h, const void *data, uint32_t len);
int tcp_recv(int h, void *buf, uint16_t max, uint32_t timeout_ms);
int tcp_close(int h);
int tcp_abort(int h);                                              /* SOMA_250_YOUTUBE: cierre inmediato con RST (descarga cancelada) */
/* PARCHE 142: conexion no bloqueante y propiedad (syscalls de red de los procesos de ring 3) */
int tcp_connect_start(const uint8_t *dst_ip, uint16_t dst_port);   /* descriptor o -1 */
int tcp_connect_poll(int h);                                       /* 1 establecida, 0 pendiente, -1 fallida (liberada) */
int tcp_connect_mira(int h);                                       /* SOMA_1101_RED_SIN_ESPERAS: lo mismo, sin esperar */
int tcp_send_ya(int h, const void *data, uint32_t len);            /* SOMA_1101: copia lo que quepa y vuelve: octetos aceptados, 0 lleno, -1 */
int tcp_close_ya(int h);                                           /* SOMA_1101: la suelta; el cierre se acaba solo */
uint64_t tcp_listos(uint32_t tid);                                 /* SOMA_1101: un bit por conexion de tid con algo que leer */
int tcp_pendiente(void);                                           /* SOMA_1101: hay envios sin confirmar o cierres a medias (netd mira mas a menudo) */
uint32_t tcp_owner(int h);                                         /* tid dueno (0 = no existe) */
int tcp_count_owned(uint32_t tid);
int tcp_listen(uint16_t port);
/* SOMA_611_CORTAFUEGOS: las conexiones (para verlas): estado (el de tcp_policy.h), puertos, IP del otro y si vino de fuera */
void tcp_perdidas(uint32_t *syn, uint32_t *datos);      /* SOMA_1108: repetidos desde el arranque */
struct tcp_info_c { uint8_t estado, entrante; uint16_t puerto_local, puerto_remoto; uint8_t ip[4]; uint32_t dueno; };
int tcp_lista(struct tcp_info_c *o, int max);
int tcp_accept(int listen_h, uint32_t timeout_ms);
extern void (*volatile tcp_aviso_aceptada)(void);   /* SOMA_569_REPOSO_VACIO: se llama al establecerse una conexion entrante */
int tcp_accept_listo(int listen_h);                 /* SOMA_522_RED_REPOSO: sin esperar ni sondear */
int tcp_peer_ip(int h, uint8_t ip[4]);                             /* SOMA_197: direccion del otro extremo; 0 = bien */
void tcp_cleanup_for_thread(uint32_t tid);
int  tcp_reap(void);                 /* PARCHE 133: descarta conexiones atascadas; devuelve cuantas */
uint32_t tcp_anillos(uint32_t *devueltos);   /* SOMA_1629_ANILLOS: memoria de los anillos de las conexiones */
void tcp_reap_tick(void);            /* idem, como mucho cada 500 ms */
void tcp_get_stats(uint32_t *reaped, uint32_t *syn_dropped, int *halfopen, int *in_use);
void tcp_get_stats2(uint32_t *ooo, uint32_t *dup, uint32_t *fastrx, uint32_t *conns, uint32_t *ws, uint32_t *sack);   /* SOMA_446_RED_RAPIDA */
void tcp_flush_acks(void);           /* SOMA_446_RED_RAPIDA: los ACK retrasados (al acabar una tanda de tramas) */

void tcp_input(
    const uint8_t *src_ip,
    const uint8_t *dst_ip,
    const uint8_t *tcp,
    uint16_t len
);

void net_run_tcp_test(void);

#endif
