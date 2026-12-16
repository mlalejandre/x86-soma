/* SOMA_849_RED_ACTUAL: cuando va https directo (TLS propio) y cuando por la pasarela de QEMU. Solo la red de QEMU (10.0.2.x) usa
 * la pasarela; sin direccion todavia (WiFi conectando) tambien es directo: antes salia "pasarela del equipo anfitrion (puerto
 * 8096)" en un portatil, porque el proceso del navegador se quedaba con la direccion que habia al arrancarlo. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "web_net.h"
uint8_t net_ip[4];
int bootinfo_disabled(const char *n) { (void)n; return 0; }
void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) {}
static int mal;
static void caso(int a, int b, int c, int d, int esperado)
{
    net_ip[0] = (uint8_t)a; net_ip[1] = (uint8_t)b; net_ip[2] = (uint8_t)c; net_ip[3] = (uint8_t)d;
    int r = wn_https_directo();
    if (r != esperado) { mal++; printf("FAIL %d.%d.%d.%d: %s y deberia ir %s\n", a, b, c, d, r ? "directo" : "por la pasarela", esperado ? "directo" : "por la pasarela"); }
}
int main(void)
{
    caso(10, 0, 2, 15, 0);        /* QEMU */
    caso(192, 168, 1, 37, 1);     /* WiFi de casa */
    caso(10, 0, 0, 5, 1);         /* red de empresa 10.x que no es QEMU */
    caso(172, 20, 10, 2, 1);      /* compartir conexion del movil */
    caso(0, 0, 0, 0, 1);          /* aun sin direccion */
    printf("test_red_actual_849: %s\n", mal ? "FALLA" : "https directo en redes reales y pasarela solo en QEMU");
    return mal ? 1 : 0;
}
