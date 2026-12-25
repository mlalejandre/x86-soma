/* SOMA_1110_COLA_WIFI: lo que espera para salir por la WiFi. La tarjeta saca de SOMA una trama por turno de radio (sin A-MPDU de envio) y el punto de acceso, decenas: al bajar una
 * web, los acuses de TCP se amontonaban y todo lo demas (nombres, saludos, peticiones) esperaba detras, en una sola fila dentro de la tarjeta. Ahora en la tarjeta hay pocas y el
 * resto espera aqui, donde se puede ordenar:
 *  - lo que no es un acuse suelto sale antes; un acuse por cada cuatro, para que subir no pare lo que baja;
 *  - un acuse que confirma mas ocupa el sitio del que ya esperaba de la misma conexion: decia menos y ya no hace falta (como "ack-filter" de CAKE en Linux). Los repetidos, que
 *    son la senal de que falta un trozo, van los tres primeros; despues, con SACK, el nuevo ocupa el sitio del ultimo (como tcp_comp_sack de Linux).
 * Sin memoria propia ni nada de la tarjeta: lo prueba tests/test_aire_1110.c. Quien lo use pone el cerrojo. */
#ifndef SOMA_WIFI_COLA_H
#define SOMA_WIFI_COLA_H
#include <stdint.h>
#define WIFI_COLA_N      256u
#define WIFI_COLA_HUECO  1600u
#define WIFI_COLA_VUELO  16u             /* tramas a la vez en la tarjeta */
struct wifi_cola {
    uint8_t *mem;                        /* WIFI_COLA_N huecos de WIFI_COLA_HUECO */
    uint16_t len[WIFI_COLA_N], sig[WIFI_COLA_N]; uint32_t t[WIFI_COLA_N];
    uint16_t libre, ini[2], fin[2]; uint16_t n[2];      /* 0: lo que va antes; 1: acuses sueltos */
    uint8_t seguidas;
    uint32_t juntados, tiradas, espera_max;  /* contadores: acuses que ya no hizo falta mandar, tramas que no cupieron, lo que mas ha esperado una (ms) */
};
void wifi_cola_pon(struct wifi_cola *c, uint8_t *mem);                                          /* vacia; los contadores siguen */
int wifi_cola_llena(const struct wifi_cola *c);                                                  /* no cabe ni quitando acuses */
int wifi_cola_mete(struct wifi_cola *c, const uint8_t *trama, uint32_t n, uint64_t ahora_ms);    /* trama Ethernet; 0 = no cabe */
const uint8_t *wifi_cola_saca(struct wifi_cola *c, uint32_t *n, uint64_t ahora_ms);              /* la siguiente o 0. Vale hasta el siguiente mete */
static inline uint32_t wifi_cola_lleva(const struct wifi_cola *c) { return (uint32_t)c->n[0] + c->n[1]; }
#endif
