/* SOMA_795_SEGURIDAD_RED: dhcp_build no escribe nunca fuera de los 300 bytes del mensaje, aunque el nombre del equipo sea el maximo
 * (32 caracteres) y ademas haya req_ip y server. Antes escribia hasta 305: los 5 ultimos caian detras del bufer del llamante, en su
 * pila. La prueba se compila con ASan (TEST_CFLAGS), asi que un byte de mas aborta aqui. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/net/dhcp_proto.h"

int main(void)
{
    uint8_t b[300];
    uint8_t mac[6] = { 0xdc, 0xa6, 0x32, 1, 2, 3 };
    uint8_t ip[4] = { 192, 168, 1, 42 }, srv[4] = { 192, 168, 1, 1 };
    const char *largo = "0123456789abcdef0123456789abcdef";          /* 32: lo maximo que copia dhcp_build */

    /* El caso peor: DISCOVER con IP pedida, servidor y el nombre mas largo. */
    memset(b, 0xA5, sizeof b);
    size_t n = dhcp_build(b, DHCP_REQUEST, 0x11223344u, mac, ip, srv, largo);
    assert(n == 300);
    assert(b[299] == 255);                                           /* el fin de opciones va siempre en el ultimo byte */
    assert(b[0] == 1 && b[1] == 1 && b[2] == 6);
    assert(b[4] == 0x11 && b[7] == 0x44);
    assert(b[236] == 99 && b[237] == 130 && b[238] == 83 && b[239] == 99);
    assert(b[240] == 53 && b[242] == DHCP_REQUEST);
    assert(b[252] == 50 && b[254] == 192 && b[257] == 42);           /* req_ip */
    assert(b[258] == 54 && b[260] == 192 && b[263] == 1);            /* server */
    assert(b[264] == 12 && b[265] == 32);                            /* hostname, 32 bytes */

    /* La cadena de opciones, bien formada y dentro de los 300: entre 240 y 298, o una opcion completa o relleno 0. */
    {
        size_t p = 240; int fin = 0;
        while (p < 300) {
            if (b[p] == 0) { p++; continue; }
            if (b[p] == 255) { assert(p == 299); fin = 1; break; }
            assert(p + 2 <= 300);
            uint8_t l = b[p + 1];
            assert(p + 2 + (size_t)l <= 299);
            p += 2u + (size_t)l;
        }
        assert(fin);
    }

    /* Sin nombre ni servidor: mismo tamano, mismo fin, y la lista de parametros (55) sigue estando. */
    n = dhcp_build(b, DHCP_DISCOVER, 1, mac, 0, 0, 0);
    assert(n == 300 && b[299] == 255 && b[240] == 53 && b[242] == DHCP_DISCOVER);
    assert(b[252] == 55 && b[253] == 4 && b[254] == 1 && b[257] == 51);

    /* Un nombre de 40 se recorta a 32: no cabe medio byte de mas. */
    n = dhcp_build(b, DHCP_REQUEST, 2, mac, 0, 0, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    assert(n == 300 && b[299] == 255);
    assert(b[252] == 12 && b[253] == 32);

    printf("test_dhcp_795: OK\n");
    return 0;
}
