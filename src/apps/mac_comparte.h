/* SOMA_1224_MAC_VENTANA: la carpeta que SOMA y el Mac comparten. Un Mac solo entiende discos, asi que se le ensena como uno: al ponerla se hace un volumen HFS con lo
 * que hay en la carpeta (mac_hfs.c) y, al expulsarla o apagar, lo que el Mac ha cambiado se guarda en ella. Lo que se borra en el Mac no se borra aqui. */
#ifndef SOMA_MAC_COMPARTE_H
#define SOMA_MAC_COMPARTE_H
#include <stdint.h>
#define MCO_RAIZ    "/usuario/SOMA MAC"
#define MCO_ROM     MCO_RAIZ "/ROM"
#define MCO_CARPETA MCO_RAIZ "/Compartida"
void mco_carpetas(void);                                                 /* las tres, si no estan */
int  mco_monta(uint32_t fecha);                                          /* hace el volumen. Sus sectores, o -1 */
uint32_t mco_sectores(void);                                             /* 0: no esta puesta */
uint32_t mco_archivos(void);
int  mco_lee(uint32_t s, uint32_t n, uint8_t *b);
int  mco_escribe(uint32_t s, uint32_t n, const uint8_t *b);
int  mco_recoge(void);                                                   /* guarda en la carpeta lo nuevo y lo cambiado: cuantos archivos, o -1 si algo no se ha podido */
void mco_suelta(void);
#endif
