#ifndef SOMA_ARC_INFLATE_H
#define SOMA_ARC_INFLATE_H
/* SOMA_460_COMPRESOR: DEFLATE (RFC 1951) por trozos, con todo su estado en una estructura plana.
 * Sirve para descomprimir entradas de cualquier tamano con memoria fija: el llamante va dando la entrada a trozos y recoge la
 * salida a trozos. En x86_64 corre en el servicio aislado zdec (sin estado entre peticiones): el estado (struct ainf_est, sin
 * punteros) viaja con cada trozo y vuelve con la respuesta. Como el estado puede venir de un servicio comprometido, ainf_paso
 * lo sanea al empezar (las tablas de Huffman se reconstruyen siempre a partir de las longitudes).
 *
 * Unidades indivisibles: un simbolo (literal, o longitud + distancia), una cabecera de bloque, un trozo guardado. Si la entrada
 * se acaba a mitad de una, se vuelve al principio de esa unidad y se pide mas (*usados dice cuantos bytes se tragaron de verdad:
 * el llamante vuelve a dar los demas). Por eso cada trozo de entrada debe traer al menos AINF_MIN_ENTRADA bytes salvo el ultimo. */
#include <stdint.h>

#define AINF_MAGIC       0x464E4941u      /* "AINF" */
#define AINF_VENTANA     32768u
#define AINF_MIN_ENTRADA 1024u

#define AINF_SIGUE     0     /* hace falta mas entrada o mas sitio en la salida */
#define AINF_FIN       1     /* bloque final terminado: *usados apunta justo detras (alineado a byte) */
#define AINF_E_DATOS  (-1)   /* datos no validos */
#define AINF_E_CORTO  (-2)   /* se acabo la entrada (fin_entrada) a mitad del flujo */
#define AINF_E_ESTADO (-3)   /* estado no valido */

struct ainf_est {
    uint32_t magic, modo, final, bitcnt;
    uint64_t bitbuf;
    uint32_t guardados;                  /* bytes que faltan del bloque guardado */
    uint32_t copia_len, copia_dist;      /* copia a medias (la salida se lleno) */
    uint32_t wpos;
    uint64_t total;                      /* bytes producidos desde el principio */
    uint8_t  lon_lit[288], lon_dist[32]; /* longitudes de codigo del bloque actual */
    uint8_t  ventana[AINF_VENTANA];
};
struct ainf_tab { uint16_t count[16]; uint16_t symbol[288]; uint16_t fast[1024]; };
struct ainf { struct ainf_est e; struct ainf_tab lit, dist; int tablas_ok; };

/* (en linea: el nucleo de x86_64 prepara el estado sin enlazar el descompresor, que vive en el servicio aislado) */
static inline void ainf_ini(struct ainf *z)
{
    uint8_t *b = (uint8_t *)&z->e;
    for (uint32_t i = 0; i < (uint32_t)(sizeof z->e - sizeof z->e.ventana); i++) b[i] = 0;
    z->e.magic = AINF_MAGIC;
    z->tablas_ok = 0;
}
/* in[0..n): entrada; fin_entrada: no hay mas. out[0..cap): salida. */
int  ainf_paso(struct ainf *z, const uint8_t *in, uint32_t n, int fin_entrada, uint8_t *out, uint32_t cap, uint32_t *usados, uint32_t *hechos);
#endif
