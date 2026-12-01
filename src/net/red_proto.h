/* SOMA_437_RED: logica pura del explorador de la red local (aplicacion Red). Sin red ni memoria del nucleo: se prueba en el
 * anfitrion con datos hostiles (tests/test_red_437.c).
 *   - fabricante por el prefijo de la MAC (OUI) y si la MAC es privada (aleatoria, la de los moviles modernos);
 *   - consultas y respuestas de nombres: DNS inverso (PTR, al DNS de la red o por mDNS al propio equipo) y NetBIOS (NBSTAT);
 *   - clasificacion del equipo (router, ordenador, movil, impresora, television...) con el nombre, los puertos y el fabricante. */
#ifndef SOMA_RED_PROTO_H
#define SOMA_RED_PROTO_H
#include <stdint.h>

enum red_clase {
    RC_DESCONOCIDO = 0, RC_ROUTER, RC_SOMA, RC_PC, RC_MOVIL, RC_IMPRESORA, RC_TV, RC_ALTAVOZ, RC_CAMARA, RC_NAS, RC_IOT,
    RC_CONSOLA, RC_SERVIDOR, RC_VIRTUAL, RC_RASPBERRY, RC_AP, RC_N
};
const char *red_clase_nombre(int clase);          /* "Router", "Ordenador"... */

/* puertos TCP que se prueban (bit i de la mascara = RED_PUERTOS[i] abierto) */
#define RED_NPUERTOS 20
extern const uint16_t RED_PUERTOS[RED_NPUERTOS];
const char *red_puerto_nombre(uint16_t p);         /* "web (HTTP)", "impresora (IPP)"... */
int red_puerto_bit(uint16_t p);                    /* -1 si no esta en la lista */

/* fabricante: 0 si no se conoce; *pista = clase probable por el fabricante (RC_DESCONOCIDO si no dice nada) */
const char *red_fabricante(const uint8_t mac[6], int *pista);
int red_mac_privada(const uint8_t mac[6]);         /* bit "administrada localmente": MAC aleatoria (moviles, tabletas) */

struct red_info {
    uint8_t mac[6];
    uint32_t puertos;                              /* mascara de RED_PUERTOS */
    int router, yo;                                /* es la puerta de enlace / es este equipo */
    const char *nombre;                            /* nombre de la red (DNS, mDNS o NetBIOS), puede ser 0 */
};
int red_clasifica(const struct red_info *d);

/* nombres: consultas y respuestas. Las respuestas devuelven 1 con el nombre (solo ASCII imprimible, sin el ".local" o el
 * dominio final), 0 si no es la respuesta o no trae nombre. */
int red_ptr_consulta(uint16_t id, const uint8_t ip[4], uint8_t *buf, int cap);              /* longitud o -1 */
int red_ptr_respuesta(const uint8_t *m, int len, uint16_t id, char *nombre, int cap);
int red_nbstat_consulta(uint16_t id, uint8_t *buf, int cap);
int red_nbstat_respuesta(const uint8_t *m, int len, uint16_t id, char *nombre, int cap);
void red_limpia_nombre(const char *in, char *out, int cap);                                  /* ASCII imprimible y sin dominio */

/* la parte de la red que se barre: la /24 de nuestra IP (o menos, si la mascara es mas estrecha). primero/ultimo = ultimo octeto. */
void red_rango(const uint8_t ip[4], const uint8_t mascara[4], int *primero, int *ultimo);
#endif
