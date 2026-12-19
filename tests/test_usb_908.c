/* SOMA_908_ISSUES: issue #6 (el anclaje de USB de Android por RNDIS): los avisos INDICATE_STATUS del dispositivo dicen si el enlace se
 * conecta o se cae (antes se tiraban). La parte del controlador (CSC de los puertos, issue #5) solo se ve con un movil de verdad. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "usbnet_proto.h"
static int fallos, total;
#define CK(c, m) do { total++; if (!(c)) { fallos++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static void le32(uint8_t *b, uint32_t v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); b[2] = (uint8_t)(v >> 16); b[3] = (uint8_t)(v >> 24); }
static uint32_t aviso(uint8_t *b, uint32_t estado) { memset(b, 0, 64); le32(b, RNDIS_MSG_INDICATE); le32(b + 4, 20); le32(b + 8, estado); return 20; }
int main(void)
{
    uint8_t b[64]; uint32_t n;
    n = aviso(b, RNDIS_STATUS_MEDIA_CONNECT);    CK(rndis_indicate_link(b, n) == 1, "conectado");
    n = aviso(b, RNDIS_STATUS_MEDIA_DISCONNECT); CK(rndis_indicate_link(b, n) == 0, "desconectado");
    n = aviso(b, 0x40010012u);                   CK(rndis_indicate_link(b, n) == -1, "otro aviso (velocidad): no toca el enlace");
    n = aviso(b, RNDIS_STATUS_MEDIA_CONNECT); le32(b, RNDIS_MSG_QUERY | RNDIS_CMPLT);
    CK(rndis_indicate_link(b, n) == -1, "una respuesta no es un aviso");
    n = aviso(b, RNDIS_STATUS_MEDIA_CONNECT);
    CK(rndis_indicate_link(b, 11) == -1 && rndis_indicate_link(0, 20) == -1, "corto o sin datos");
    le32(b + 4, 200); CK(rndis_indicate_link(b, n) == -1, "dice ser mas largo de lo que llego");
    le32(b + 4, 8);   CK(rndis_indicate_link(b, n) == -1, "dice ser mas corto que un aviso");
    printf("%s  usb (908): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
