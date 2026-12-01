#ifndef SOMA_RED_H
#define SOMA_RED_H
/* SOMA_437_RED: explorador de la red local. Un hilo ("red") barre la red con ARP, pregunta el nombre de cada equipo (DNS inverso
 * del router, mDNS y NetBIOS), prueba unos pocos puertos TCP conocidos, mide el ping y clasifica cada equipo (red_proto.c).
 * Los nombres que pone el usuario se guardan en /etc/red_equipos.conf (MAC y nombre). */
#include <stdint.h>
#include "red_proto.h"

#define RED_MAX 96
struct red_disp {
    uint8_t ip[4], mac[6];
    int clase, privada, router, yo;
    int listo;                       /* 0 recien encontrado, 1 con nombre, 2 con puertos, 3 terminado */
    int ping_ms;                     /* -1 no contesta al ping */
    uint32_t puertos;                /* mascara de RED_PUERTOS */
    char nombre[48];                 /* el de la red (DNS, mDNS o NetBIOS) */
    char alias[48];                  /* el que le pone el usuario */
    char via[12];                    /* de donde salio el nombre: "DNS", "mDNS", "NetBIOS" */
    const char *fab;                 /* fabricante (por la MAC) o 0 */
    uint64_t t_visto;
};
enum { RF_PARADO = 0, RF_BARRIDO, RF_NOMBRES, RF_PUERTOS, RF_LISTO };
struct red_vista {
    int activo, hecho, fase, progreso;           /* progreso 0..1000 */
    int n;
    uint8_t mi_ip[4], gw[4], mascara[4], dns[4];
    int primero, ultimo;                         /* rango barrido (ultimo octeto) */
    char msg[160], err[160];
    uint32_t ver;
    uint64_t t_fin;                              /* uptime del ultimo barrido terminado (0 = nunca) */
};
int  red_escanea(void);                          /* 0 empieza; -2 ya hay un barrido; -1 sin red */
void red_cancela(void);
void red_vista(struct red_vista *v);
int  red_disp_lee(int i, struct red_disp *o);    /* 1 = hay */
int  red_renombra(int i, const char *alias);     /* "" quita el nombre */
int  red_repasa(int i);                          /* vuelve a probar puertos y ping de un equipo (en segundo plano) */
const char *red_titulo(const struct red_disp *d);   /* alias, nombre, o el tipo y la IP */
void red_ip_txt(const uint8_t ip[4], char *o, uint32_t cap);
void red_mac_txt(const uint8_t mac[6], char *o, uint32_t cap);
uint32_t red_resumen(char *o, uint32_t cap);     /* para el orbe y el terminal (Markdown) */
int  red_espera(uint32_t ms);                    /* espera a que acabe el barrido (1 = acabo) */
int  red_cmd(const char *args, char *out, uint32_t cap);   /* orden "red" */
#endif
