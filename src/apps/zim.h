#ifndef SOMA_ZIM_H
#define SOMA_ZIM_H
/* SOMA_438_WIKIPEDIA: lectura de archivos ZIM (el formato de Kiwix con la Wikipedia entera, imagenes incluidas). Logica pura: se
 * le da una funcion para leer el archivo a trozos (el nucleo usa la unidad exFAT; las pruebas, memoria). Solo la estructura (cabecera,
 * listas de punteros y entradas, todo con limites); los clusters comprimidos los descomprime el servicio aislado (zstd) y el HTML lo
 * lee otro servicio aislado. */
#include <stdint.h>

typedef int (*zim_lee_fn)(void *ctx, uint64_t off, void *buf, uint32_t n);    /* bytes leidos (n si todo bien) */

struct zim {
    zim_lee_fn lee; void *ctx; uint64_t tam;
    uint16_t mayor, menor;
    uint32_t entradas, clusters, principal;
    uint64_t pos_url, pos_titulo, pos_cluster, pos_mime, pos_check;
    char mime[32][48]; int nmime;
    int nuevo;                                     /* espacio de nombres nuevo (C/...) */
    /* SOMA_494_WIKI_PENDRIVE: las ZIM 6.3 (libzim 9, las de Kiwix desde 2024) ya no traen la lista por titulo en la cabecera
     * (titlePtrPos = 0xFFFF...): esta en la entrada X/listing/titleOrdered/v0, comprimida. sin_titulos = 1 si falta en la cabecera;
     * quien abre la carga (zim_listado_titulos) y la da en tit/ntit (tit = 0: la de la cabecera). */
    int sin_titulos; const uint32_t *tit; uint32_t ntit;
    uint64_t tit_disco;                            /* SOMA_513_WIKI: la lista por titulo leida del archivo a demanda (no se carga) */
};
struct zim_ent {
    uint16_t mime; char ns; int redir;
    uint32_t cluster, blob, destino;
    char ruta[256], titulo[256];
};
enum { ZIM_OK = 0, ZIM_E_LEER = -1, ZIM_E_FORMATO = -2, ZIM_E_NO = -3 };

int  zim_abre(struct zim *z, zim_lee_fn lee, void *ctx, uint64_t tam);
/* SOMA_494_WIKI_PENDRIVE: la lista por titulo leida de X/listing/titleOrdered/v0 (datos = su blob ya descomprimido, n bytes): la
 * comprueba (multiplo de 4, cada indice < entradas) y la usa (los datos tienen que seguir vivos mientras la ZIM este abierta). */
int  zim_pon_titulos(struct zim *z, const uint8_t *datos, uint32_t n);
uint32_t zim_ntitulos(const struct zim *z);                 /* cuantas entradas tiene la lista por titulo */
/* SOMA_513_WIKI: la misma lista, pero sin cargarla: esta sin comprimir en el archivo a partir de off (n bytes) y se lee cada indice
 * cuando hace falta (con la Wikipedia entera son decenas de MiB: cargarla congelaba el equipo al abrir y a veces no cabia) */
int  zim_pon_titulos_disco(struct zim *z, uint64_t off, uint32_t n);
/* SOMA_513_WIKI: entradas cuya ruta empieza por q (espacios como _; tal cual y con la primera letra en mayuscula): encuentra tambien
 * las redirecciones («Einstein» -> «Albert Einstein»), que la lista por titulo de las ZIM nuevas no trae */
int  zim_busca_rutas(const struct zim *z, const char *q, uint32_t *idx, int max);
int  zim_entrada(const struct zim *z, uint32_t idx, struct zim_ent *e);              /* por orden de URL */
int  zim_entrada_titulo(const struct zim *z, uint32_t pos, struct zim_ent *e, uint32_t *idx);   /* la pos-esima por titulo */
int  zim_busca_ruta(const struct zim *z, char ns, const char *ruta, uint32_t *idx);   /* entrada exacta (ZIM_E_NO si no esta) */
int  zim_resuelve(const struct zim *z, uint32_t idx, struct zim_ent *e, uint32_t *final);   /* sigue redirecciones (como mucho 8) */
/* busqueda por titulo: hasta max entradas cuyo titulo empieza por q (sin distinguir mayusculas ni tildes), solo articulos */
int  zim_busca_titulos(const struct zim *z, const char *q, uint32_t *idx, int max);
/* el cluster: posicion, tamano y tipo de compresion (1 nada, 4 xz, 5 zstd) */
int  zim_cluster(const struct zim *z, uint32_t c, uint64_t *off, uint32_t *tam, int *compresion, int *extendido);
/* un blob dentro de un cluster ya descomprimido (o sin comprimir): [*ini, *ini + *largo) dentro de d */
int  zim_blob(const uint8_t *d, uint32_t n, int extendido, uint32_t blob, uint32_t *ini, uint32_t *largo);
const char *zim_mime(const struct zim *z, uint16_t m);
int  zim_es_articulo(const struct zim *z, const struct zim_ent *e);                  /* HTML de un articulo (no imagen ni estilo) */
/* ruta de un enlace relativo de un articulo: "../I/foto.webp" desde "A/Madrid" -> ns 'I', "foto.webp" */
int  zim_enlace(const struct zim *z, char ns_art, const char *ruta_art, const char *href, char *ns, char *ruta, uint32_t cap);
void zim_pliega(const char *s, char *o, uint32_t cap);                              /* minusculas y sin tildes (UTF-8) */
#endif
