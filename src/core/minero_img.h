#ifndef SOMA_MINERO_IMG_H
#define SOMA_MINERO_IMG_H
/* SOMA_416_MINERO: imagen de un disco o de una particion, como ddrescue, sin dependencias del nucleo (la prueba en el anfitrion es
 * tests/test_minero_416.c).
 *   fase 1 (copia):   se lee en trozos de 1 MiB y se anade a la imagen. Si un trozo falla se prueba de 64 KiB en 64 KiB; lo que
 *                     sigue fallando se deja a ceros y se apunta como PENDIENTE (no se insiste: primero se salva lo que se lee bien).
 *   fase 2 (rescate): los pendientes se leen sector a sector (dos intentos); lo que sale se escribe en su sitio de la imagen y lo
 *                     que no, queda ILEGIBLE (a ceros).
 *   fase 3 (comprobacion): la imagen se lee entera del destino y se calcula su SHA-256. Si no hubo sectores malos se compara con
 *                     el SHA-256 de lo leido del disco en la fase 1: tienen que ser iguales.
 * Todo se apunta en un mapa de texto junto a la imagen (<imagen>.mapa): si se corta (se cancela, se quita el USB, se apaga), la
 * siguiente vez sigue donde se quedo. El mapa guarda tambien el estado del SHA-256 de la fase 1.
 * Sobre el origen solo se lee. */
#include <stdint.h>
#include <stddef.h>
#include "tlscrypto.h"

#define MI_TROZO   2048u               /* sectores por lectura en la fase 1 (1 MiB) */
#define MI_SUB     128u                /* si falla: de 64 KiB en 64 KiB */
#define MI_RANGOS_MAX 4096u

enum { MI_E_ARG = -1, MI_E_NOMEM = -2, MI_E_DESTINO = -3, MI_E_SITIO = -4, MI_E_OTRO = -5, MI_E_MAPA = -6, MI_E_CANCELA = -7,
       MI_E_DEMASIADOS = -8 };
enum { MI_FASE_COPIA = 1, MI_FASE_RESCATE = 2, MI_FASE_COMPRUEBA = 3, MI_FASE_HECHA = 4 };
enum { MI_PENDIENTE = 0, MI_ILEGIBLE = 1 };

struct mi_rango { uint64_t lba, n; uint8_t estado; };
struct mi_trabajo {
    /* origen: sectores de 512 */
    int (*lee)(void *ctx, uint64_t lba, uint32_t n, void *buf);   /* 0 = bien */
    void *ctx;
    uint64_t sectores;
    char ident[128];                   /* que es el origen ("sda2 lba 2048 n 409600 crc 1a2b3c4d"); si no coincide, no se sigue */
    /* destino: la imagen y su mapa (los da quien llama) */
    void *u;
    int64_t (*tam)(void *u);                                   /* tamano de la imagen; <0 si no existe */
    int (*anade)(void *u, const void *d, uint32_t n);          /* al final de la imagen */
    int (*escribe_en)(void *u, uint64_t off, const void *d, uint32_t n);   /* dentro (multiplos de 512) */
    int64_t (*lee_img)(void *u, uint64_t off, void *b, uint32_t n);
    int (*guarda_mapa)(void *u, const char *t, uint32_t n);
    int (*lee_mapa)(void *u, char *t, uint32_t cap);           /* bytes leidos; <0 si no hay */
    uint64_t (*libre)(void *u);                                /* bytes libres en el destino (0 = no se sabe) */
    void *(*alloc)(uint32_t n);
    void (*free)(void *p);
    /* estado */
    volatile int cancelar;
    int fase;
    uint64_t hecho;                    /* fase 1: sectores ya en la imagen; fase 2 y 3: progreso de la fase (sectores) */
    uint64_t fase_total;
    uint64_t pendientes, ilegibles;   /* sectores */
    struct mi_rango *r; uint32_t nr, cap;
    struct sha256_ctx sha1;            /* lo leido del disco en la fase 1 */
    struct sha256_ctx sha3;            /* la imagen leida del destino en la fase 3 */
    uint8_t sha[32]; int sha_igual;    /* al terminar: el de la imagen; 1 coincide con la fase 1, 0 no, -1 no se puede comparar
                                          (hubo sectores malos), -2 (por dentro) el de la fase 1 ya no vale */
    int seguida;                       /* 1 si se ha retomado una imagen a medias */
    uint8_t *buf;                      /* MI_TROZO * 512 */
    uint32_t desde_mapa;               /* sectores escritos desde que se guardo el mapa */
    uint64_t rr;                       /* fase 2: el rango y el sector por el que va */
    uint32_t ri;
};

/* prepara el trabajo: si hay mapa de este mismo origen, sigue donde se quedo; si no, empieza (la imagen no debe existir) */
int  mi_empieza(struct mi_trabajo *t);
/* un paso (un trozo en la fase 1, unos sectores en la 2, un trozo en la 3): 0 = sigue, 1 = terminado, <0 = parado (MI_E_*) */
int  mi_paso(struct mi_trabajo *t);
int  mi_guarda_mapa(struct mi_trabajo *t);
void mi_libera(struct mi_trabajo *t);
const char *mi_error(int e);
void mi_hex(const uint8_t *b, uint32_t n, char *o);            /* o: 2n + 1 */
/* el mapa en texto (para la prueba): escribe en o; devuelve los bytes */
uint32_t mi_mapa_texto(const struct mi_trabajo *t, char *o, uint32_t cap);
int  mi_mapa_lee(struct mi_trabajo *t, const char *s, uint32_t n);
#endif
