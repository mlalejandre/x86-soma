/* SOMA_1227_FICHAS: las fotos de la enciclopedia de SOMA PC y SOMA MAC. Son de Wikimedia Commons y no van en la imagen de SOMA: la primera vez que hace falta una,
 * se baja (en netsvc, ring 3), se decodifica (en imgdec, ring 3) y se guarda en Mi unidad, para tenerla siempre, con Internet o sin el. Todo lo de liberar memoria
 * es del hilo de la ventana; el de las descargas solo rellena la foto que se le ha encargado. */
#ifndef SOMA_MAQ_FOTO_H
#define SOMA_MAQ_FOTO_H
#include <stdint.h>
#define MFT_CARPETA "/usuario/SOMA FICHAS"
enum { MFT_NADA = 0, MFT_VIENE, MFT_LISTA, MFT_SIN_RED, MFT_MAL };
struct mft_foto { char ruta[120]; int ancho; volatile int est; uint32_t *px; int w, h; uint32_t *vis; int vw, vh; uint64_t uso; };
/* la foto de esa ruta de Commons («6/69/IBM_PC_5150.jpg»). ancho: la version que se pide (0, el original). Si no esta, la encarga; una que fallo no se vuelve a pedir
 * hasta mft_otra_vez(). Nunca es 0 */
struct mft_foto *mft_da(const char *ruta, int ancho);
void mft_otra_vez(struct mft_foto *f);
const uint32_t *mft_a_medida(struct mft_foto *f, int w, int h);                  /* reducida con cuidado a w x h, para pintarla punto por punto; 0 si no se puede */
uint32_t mft_version(void);                                                       /* cambia cuando llega una foto */
/* bajarlas todas y guardarlas. Hace falta Mi unidad: -1 si no esta */
int  mft_todas(const char *const *rutas, const uint16_t *anchos, int n);
int  mft_todas_va(int *hechas, int *total, int *mal);                             /* 1 si esta en ello */
void mft_direccion(const char *ruta, int ancho, char *o, uint32_t max);           /* la direccion de Internet */
void mft_reduce(const uint32_t *s, int sw, int sh, uint32_t *d, int dw, int dh, int cede);   /* media de los puntos que caen en cada uno; cede: deja pasar a otros hilos (no, si se esta pintando) */
void mft_libera(void);                                                            /* SOMA_1230_FICHAS_LIGERAS: ya no se ve ninguna ficha: fuera de la memoria (en Mi unidad siguen) */
#ifdef WEB_HOST_TEST
void mft_trabaja(void);                                                           /* una vuelta entera del hilo */
int  mft_lee(const char *r, uint8_t **d, uint32_t *n); int mft_guarda(const char *r, const uint8_t *d, uint32_t n); int mft_hay(void);
int  mft_baja(const char *url, uint8_t **d, uint32_t *n); int mft_decodifica(const uint8_t *d, uint32_t n, uint32_t **px, int *w, int *h);
#endif
#endif
