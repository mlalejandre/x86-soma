/* SOMA_757_CI_MAC_ENLAZA: la pila de red sin el cortafuegos (pruebas de red en el anfitrion que no enlazan src/net/cortafuegos.c):
 * todo permitido y sin sigilo, que es lo que hacian ip.c y tcp.c con los simbolos debiles sin definir. El enlazador de macOS no
 * acepta un simbolo debil sin definir, y estas pruebas no enlazaban en la CI del Mac. */
#include <stdint.h>
int  cf_permite(int servicio, const uint8_t ip[4]) { (void)servicio; (void)ip; return 1; }
int  cf_sigilo(void) { return 0; }
void cf_bloqueado_cerrado(void) { }
