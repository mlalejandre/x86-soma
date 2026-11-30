#ifndef SOMA_DNS_IP_H
#define SOMA_DNS_IP_H
/* SOMA_411_DNS_IP: "192.168.1.99" no es un nombre: es la direccion. dns_resolve() lo preguntaba al servidor DNS como si fuera un
 * nombre; el de QEMU contestaba (lo resuelve el Mac), pero el router de casa no, y la aplicacion SSH decia "no encuentro el equipo"
 * para un equipo que "Buscar en mi red" si veia. Pura: la prueba tests/test_dns_ip_411.c. */
#include <stdint.h>
/* 1 y la direccion en ip si s es una IPv4 escrita a.b.c.d (cada parte de 1 a 3 cifras decimales, hasta 255; nada mas) */
static inline int dns_ip_literal(const char *s, uint8_t ip[4])
{
    uint8_t t[4];
    if (!s) return 0;
    for (int i = 0; i < 4; i++) {
        uint32_t v = 0; int d = 0;
        while (*s >= '0' && *s <= '9') { if (++d > 3) return 0; v = v * 10u + (uint32_t)(*s++ - '0'); }
        if (!d || v > 255u) return 0;
        t[i] = (uint8_t)v;
        if (i < 3) { if (*s != '.') return 0; s++; }
    }
    if (*s) return 0;
    for (int i = 0; i < 4; i++) ip[i] = t[i];
    return 1;
}
#endif
