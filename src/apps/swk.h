#ifndef SOMA_SWK_H
#define SOMA_SWK_H
/* SOMA_528_WIKI_SWK: la Wikipedia en un formato propio, troceado y ligero ("SOMA Wiki", carpeta NOMBRE.swk).
 *
 * Las ZIM de Kiwix estan pensadas para leerse con mucha memoria y un disco rapido: cada busqueda son cientos de lecturas cortas
 * (punteros, entradas, la lista por titulo) y cada articulo obliga a descomprimir un cluster de varios MiB. En un pendrive, con
 * el nucleo cooperativo, eso dejaba el escritorio a 1 fotograma por segundo. La ZIM se convierte una vez (tools/zim_a_soma.c, en
 * el ordenador; o en SOMA) a una carpeta con:
 *
 *   wiki.swk       cabecera (SWK_CAB bytes): cuentas, entrada principal, titulo, fecha, tipos MIME
 *   entradas.dat   una ficha de SWK_ENT bytes por entrada, en el orden de la ZIM (= orden por espacio de nombres y ruta)
 *   nombres.dat    ruta\0titulo\0 de cada entrada
 *   rutas.pag      paginas de SWK_PAG bytes con [largo][ns+ruta][entrada], ordenadas: buscar una ruta = 1 pagina
 *   rutas.idx      la primera clave de cada pagina (SWK_IDX bytes), entera en memoria
 *   titulos.pag    igual, con el titulo plegado (minusculas, sin tildes): buscar por titulo o por prefijo = 1 pagina
 *   titulos.idx
 *   bloques.dat    una ficha de SWK_BLQ bytes por bloque: archivo, compresion, posicion, tamanos
 *   datos_NNN.dat  los bloques (como mucho SWK_FICH bytes cada archivo, por FAT32): texto en DEFLATE de ~64 KiB, imagenes tal cual
 *
 * Leer un articulo: su ficha (24 bytes), la del bloque (16) y el bloque (unas decenas de KiB). Todo con limites: lo que viene del
 * disco se comprueba antes de usarlo. */
#include <stdint.h>
#include "zim.h"

#define SWK_MAGIA   "SOMAWIKI"
#define SWK_VERSION 1u
#define SWK_CAB     4096u
#define SWK_ENT     24u
#define SWK_BLQ     16u
#define SWK_PAG     4096u
#define SWK_IDX     64u
#define SWK_CLAVE   250u                    /* clave mas larga en una pagina */
#define SWK_FICH    (1024u << 20)
#define SWK_TEXTO   (64u << 10)             /* tamano objetivo de un bloque de texto */
#define SWK_BLOQUE_MAX (16u << 20)          /* ningun bloque descomprimido mayor */

/* archivos de la carpeta */
enum { SWK_F_CAB = 0, SWK_F_ENT, SWK_F_NOM, SWK_F_RPAG, SWK_F_RIDX, SWK_F_TPAG, SWK_F_TIDX, SWK_F_BLQ, SWK_F_DATOS = 100 };
const char *swk_nombre_fich(int f, char *buf, uint32_t cap);          /* "entradas.dat", "datos_007.dat"... */

/* ficha de una entrada (entradas.dat, little endian) */
enum { SWK_T_DATOS = 0, SWK_T_REDIR = 1, SWK_T_NADA = 2 };
struct swk_ficha { uint32_t bloque, desp, tam, destino, nombre; uint16_t mime; uint8_t ns, tipo; };
/* ficha de un bloque (bloques.dat) */
enum { SWK_C_NADA = 0, SWK_C_DEFLATE = 1 };
struct swk_blq { uint16_t fich; uint8_t comp; uint32_t desp, clen, ulen; };

typedef int (*swk_lee_fn)(void *ctx, int fich, uint64_t off, void *buf, uint32_t n);   /* bytes leidos */

struct swk {
    swk_lee_fn lee; void *ctx;
    uint32_t entradas, principal, bloques, ficheros, pag_rutas, pag_titulos, titulos;
    char titulo[96], fecha[16], idioma[16], fuente[128];
    struct zim z;                           /* solo tipos MIME y espacio de nombres: para zim_es_articulo, zim_mime y zim_enlace */
    uint8_t *ridx, *tidx;                   /* primeras claves de cada pagina (pag_* x SWK_IDX bytes) */
};
enum { SWK_OK = 0, SWK_E_LEER = -1, SWK_E_FORMATO = -2, SWK_E_NO = -3, SWK_E_MEM = -4 };

/* abrir: lee la cabecera y los dos indices de paginas (reserva ridx y tidx; swk_cierra los suelta) */
int  swk_abre(struct swk *w, swk_lee_fn lee, void *ctx);
void swk_cierra(struct swk *w);
int  swk_ficha(const struct swk *w, uint32_t idx, struct swk_ficha *f);
int  swk_entrada(const struct swk *w, uint32_t idx, struct zim_ent *e);              /* con ruta y titulo, como zim_entrada */
int  swk_busca_ruta(const struct swk *w, char ns, const char *ruta, uint32_t *idx);
int  swk_resuelve(const struct swk *w, uint32_t idx, struct zim_ent *e, uint32_t *final);
/* titulos (y redirecciones) que empiezan por q, sin mayusculas ni tildes; como mucho max, sin repetir el destino */
int  swk_busca_titulos(const struct swk *w, const char *q, uint32_t *idx, int max);
int  swk_al_azar(const struct swk *w, uint32_t azar, uint32_t *idx);                   /* un articulo cualquiera */
int  swk_blq(const struct swk *w, uint32_t b, struct swk_blq *o);
/* donde estan los datos de una entrada dentro de su bloque ya descomprimido */
int  swk_trozo(const struct swk_ficha *f, const struct swk_blq *b, uint32_t *ini, uint32_t *largo);

/* para el conversor y las pruebas */
void swk_pon16(uint8_t *p, uint16_t v);
void swk_pon32(uint8_t *p, uint32_t v);
uint16_t swk_le16(const uint8_t *p);
uint32_t swk_le32(const uint8_t *p);
int  swk_cmp_clave(const uint8_t *a, uint32_t an, const uint8_t *b, uint32_t bn);
#endif
