/* SOMA_1223_MAC_HFS: los discos de los Mac (HFS, 1985), escrito a partir de «Inside Macintosh: Files». Tres cosas: hacer un volumen nuevo, vacio o con archivos;
 * ensenarselo al Mac sector a sector, sin copiarlo entero, guardando aparte lo que el Mac escriba; y leer un volumen, el nuestro o uno cualquiera, para sacar sus
 * archivos. Puro: los datos, por funciones. */
#ifndef SOMA_MAC_HFS_H
#define SOMA_MAC_HFS_H
#include <stdint.h>
#define MHF_NOM 31                                              /* letras de un nombre en el Mac */
struct mhf_ent {                                               /* un archivo o una carpeta */
    char nom[MHF_NOM + 1];                                     /* en MacRoman */
    uint32_t padre, id;                                        /* al hacerlo: padre es el indice + 1 de su carpeta en la lista (0: la raiz); al leerlo, los numeros del volumen (la raiz es 2) */
    uint8_t dir; uint32_t tipo, creador; uint16_t marcas;      /* lo del Finder */
    uint32_t datos, recursos, fecha;                           /* bytes de cada una de sus dos partes; segundos desde 1904 */
    uint32_t origen;                                           /* para quien lo hace: lo que quiera; al leerlo, su sitio en el catalogo */
    uint32_t b_d, b_r;                                         /* al hacerlo: su primer bloque de cada parte */
    uint32_t ext[2][6];                                        /* al leerlo: los tres primeros trozos de cada parte (bloque, cuantos) */
};
/* ---- hacer */
struct mhf_vol {
    uint32_t sect, bloque, n_bl, bl0;                          /* sectores; bytes por bloque; cuantos; sector del primero */
    uint8_t *meta; uint32_t meta_n;                            /* los primeros sectores, ya hechos: arranque, cabecera, mapa y los dos arboles */
    struct mhf_ent *e; uint32_t n;
    uint8_t *mdb2;                                             /* el penultimo sector: la copia de la cabecera */
    uint8_t **tr; uint32_t n_tr;                               /* lo que ha escrito el Mac, por trozos de 4 KB */
    int (*lee)(void *ctx, const struct mhf_ent *e, int rec, uint32_t off, uint8_t *b, uint32_t n); void *ctx;      /* n bytes de una parte. 0 bien */
};
/* cuanta memoria pide meta para n entradas en ese volumen; 0: no cabe en HFS */
uint32_t mhf_meta(uint32_t sect, uint32_t n);
/* v->sect, meta (con sitio para mhf_meta), e, n y lee, puestos; nombre en MacRoman. 0 bien; -1 no caben */
int  mhf_haz(struct mhf_vol *v, const char *nombre, uint32_t fecha);
int  mhf_lee(struct mhf_vol *v, uint32_t s, uint32_t n, uint8_t *b);      /* un sector del volumen hecho, con lo que haya escrito el Mac encima */
int  mhf_escribe(struct mhf_vol *v, uint32_t s, uint32_t n, const uint8_t *b, void *(*pide)(uint32_t));      /* -1: no hay memoria */
/* ---- leer */
struct mhf_lector { int (*sector)(void *ctx, uint32_t s, uint8_t *b); void *ctx; uint32_t bloque, n_bl, bl0, raiz_hojas, ext_hojas; uint32_t cat[6], exv[6]; char nombre[28]; };
int  mhf_abre(struct mhf_lector *l);                           /* 0: es un volumen HFS */
/* llama a cada con cada archivo y carpeta. Devuelve cuantos, o -1 si esta estropeado */
int  mhf_recorre(struct mhf_lector *l, int (*cada)(void *x, const struct mhf_ent *e), void *x);
int  mhf_saca(struct mhf_lector *l, const struct mhf_ent *e, int rec, uint32_t off, uint8_t *b, uint32_t n);      /* 0 bien */
/* ---- nombres y archivos */
void mhf_a_mac(const char *utf8, char *o);                     /* hasta 31 letras de MacRoman, sin dos puntos */
void mhf_de_mac(const char *mac, char *o, uint32_t cap);       /* a UTF-8, sin barras */
void mhf_adivina(const char *nombre, uint32_t *tipo, uint32_t *creador);      /* por la terminacion */
/* MacBinary, como viajan los archivos de Mac con sus dos partes: 1 si esa cabecera (128 bytes) lo es, y rellena e (datos detras de la cabecera; recursos, detras, a 128) */
int  mhf_macbin(const uint8_t *h, uint64_t tam, struct mhf_ent *e);
void mhf_macbin_haz(const struct mhf_ent *e, uint8_t *h);
#endif
