/* SOMA_1410_NEOGEO_MOTOR: lo que se hace sin programar, a datos del cartucho. Lee personajes/<nombre>.txt y niveles/<nombre>.txt (los que diga
 * proyecto.txt), convierte sus PNG (reparte los colores en paletas, junta las casillas repetidas) y escribe salida/datos.ns, que usa
 * motor/juego.ns. Los formatos se explican en docs/NEOGEO_JUEGO.md. Puro, como neo_ens.c */
#ifndef SOMA_NEO_DAT_H
#define SOMA_NEO_DAT_H
#include "deco_int.h"
#include "neo_son.h"
struct ndat_res { struct tx err; int nerr; struct tx inf; int avisos; };   /* los errores, uno por linea; inf: lo que ocupa cada cosa */
/* pt, pn: proyecto.txt; so: los nombres de los efectos y las canciones (nson_hace). 0 bien; DECO_E_ENSAMBLA (hay errores), DECO_E_MEMORIA o DECO_E_ESCRIBE. Luego, ndat_libera.
 * prueba: 1 si se puede hacer caso a salida/prueba.txt, que lo escribe el estudio (SOMA_1411): "vivo" y, si se quiere, "nivel NOMBRE" y "sitio X Y" */
int  ndat_hace(const struct deco_es *es, const uint8_t *pt, uint32_t pn, const struct nson_res *so, int prueba, struct ndat_res *r);
void ndat_libera(struct ndat_res *r);
/* piezas, para los editores y las pruebas */
#define NDAT_PALETAS 16
struct ndat_casillas {
    uint8_t *tejas; uint32_t n;           /* las casillas distintas, 128 bytes cada una; la 0, vacia */
    uint16_t *mapa; uint32_t w, h;        /* de cada trozo de 16x16 de la imagen: casilla | paleta << 12 */
    uint16_t pal[NDAT_PALETAS][16]; int npal; int reducidos;   /* reducidos: casillas a las que hubo que quitar colores */
};
/* todo: la 0 vacia y luego las distintas. junta: 0 deja las casillas en su orden, una por trozo. 0 bien */
int  ndat_casillas(const uint32_t *px, uint32_t w, uint32_t h, int junta, struct ndat_casillas *c);
void ndat_suelta(struct ndat_casillas *c);
#endif
