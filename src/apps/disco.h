/* SOMA_715_NEOGEO_CD: los discos de las consolas con CD (Neo Geo CD, y Mega-CD despues).
 *
 * El usuario abre un .cue (con sus .bin, uno o uno por pista) o un .iso. La aplicacion Consolas no le manda al proceso del juego
 * esos archivos sueltos, que no puede abrir: le manda un contenedor, una cabecera de DISCO_CAB bytes con la tabla de pistas y
 * detras los archivos seguidos, tal cual. La cabecera la arma disco_arma (con el .cue y los tamanos) y la completa disco_completa
 * (leyendo del propio contenedor el volumen, si en la raiz esta IPL.TXT y el principio del sector 0), que es lo que miran las
 * consolas para reconocer el disco.
 *
 * Contenedor (enteros en little endian):
 *   0   "SOMACD01"
 *   8   pistas, 12 sector final (el lead-out), 16 marcas (DM_*), 20 el volumen ISO 9660 (32 letras)
 *   64  DISCO_PISTAS x 16 bytes: numero, tipo (DP_*), bytes por sector, LBA de su INDEX 01, desplazamiento en el contenedor, sectores
 *   2048 los 512 primeros bytes de datos del sector 0 (el Mega-CD se reconoce por ellos)
 *   DISCO_CAB los archivos
 * Puro: sin memoria dinamica ni sistema; lo usan la aplicacion (al abrir), el proceso de las consolas y las pruebas. */
#ifndef SOMA_DISCO_H
#define SOMA_DISCO_H
#include <stdint.h>

#define DISCO_CAB     4096u
#define DISCO_PISTAS  99
#define DISCO_ARCH    40                  /* archivos de un .cue (SOMA_1219_PC_CD: hay juegos con uno por pista) */
#define DISCO_NOMBRE  128
enum { DP_DATOS = 0, DP_MODO1 = 1, DP_MODO2 = 2, DP_AUDIO = 3 };   /* 2048 por sector; 2352 crudos MODE1 o MODE2; audio CD */
enum { DM_IPL = 1 };                      /* en la raiz hay un IPL.TXT (Neo Geo CD) */

struct disco_pista { uint8_t num, tipo; uint16_t tam_sector; uint32_t lba, off, sectores; };

/* lo que dice un .cue */
struct disco_cue {
    int narch, n;
    char arch[DISCO_ARCH][DISCO_NOMBRE];
    struct { uint8_t num, tipo, archivo; uint16_t tam_sector; uint32_t idx1, pregap; } p[DISCO_PISTAS];   /* idx1: sector en su archivo */
};
/* un disco abierto (en el proceso de la consola) */
struct disco {
    const uint8_t *img; uint32_t tam;
    int n; uint32_t fin, marcas;
    char volumen[33];
    struct disco_pista p[DISCO_PISTAS];
};
typedef int (*disco_lee_fn)(void *ctx, uint64_t off, uint8_t *b, uint32_t n);

int  disco_es_ext(const char *ruta);                                  /* .cue o .iso */
int  disco_cue(const char *txt, uint32_t n, struct disco_cue *c);     /* 0 bien */
/* la cabecera de un .cue (tam: lo que mide cada archivo) o de un .iso (c = 0, tam[0]); devuelve los bytes del contenedor (0 mal) */
uint64_t disco_arma(const struct disco_cue *c, const uint64_t *tam, uint8_t *cab);
int  disco_completa(uint8_t *cab, disco_lee_fn lee, void *ctx);       /* 0 bien */
int  disco_es_cab(const uint8_t *cab, uint32_t n);                    /* es la cabecera de un contenedor */
uint32_t disco_marcas(const uint8_t *cab);
const uint8_t *disco_sector0(const uint8_t *cab);                     /* los 512 primeros bytes del sector 0 */

int  disco_abre(struct disco *d, const uint8_t *img, uint32_t tam);   /* 0 bien */
int  disco_pista(const struct disco *d, uint32_t lba);                /* la pista de ese sector (indice en p) o -1 */
const uint8_t *disco_datos(const struct disco *d, uint32_t lba);      /* 2048 bytes de datos, o 0 */
const uint8_t *disco_audio(const struct disco *d, uint32_t lba);      /* 2352 bytes de audio (588 pares de 16 bits), o 0 */
/* un archivo de la raiz del ISO 9660 (sin la version ";1" y sin distinguir mayusculas): 0 si esta */
int  disco_busca(const struct disco *d, const char *nombre, uint32_t *lba, uint32_t *tam);
#endif
