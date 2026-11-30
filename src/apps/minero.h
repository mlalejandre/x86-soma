#ifndef SOMA_MINERO_H
#define SOMA_MINERO_H
/* SOMA_414_MINERO: El Minero en el equipo: los discos internos (AHCI, NVMe) y sus particiones, abiertos con src/core/minero_core.c;
 * NUNCA el disco del sistema ni el pendrive del que arranco SOMA (discos_es_sistema). Solo lectura sobre ellos.
 * Destinos: las unidades que se pueden escribir (el pendrive /usuario y los USB externos /usb/<nombre>, exFAT).
 * Una copia a la vez, en su hilo y con su propio volumen abierto (no bloquea a quien explora el mismo disco); las lecturas de
 * disco van por un cerrojo (el controlador AHCI tiene un solo bufer de DMA). La orden `minero` y, en el 415, la ventana. */
#include <stdint.h>
#include "minero_core.h"

#define MINERO_VOL_MAX 32
struct minero_vol {
    char id[24];                       /* "sda1", "nvme0p2"; el disco entero si no tiene tabla ("sda") */
    char disco[16], driver[12];
    int dev, part;                     /* indice en la capa de bloque; particion (1..) o 0 */
    uint64_t lba, n;                   /* donde esta (sectores de 512) */
    int tipo;                          /* MN_* (lo que se ve en los primeros 4 KiB) */
    char etiqueta[64];
    uint64_t total, libre;
    char aviso[120];                   /* Windows hibernado, diario a medias, cifrado... ("" si nada) */
};
int  minero_volumenes(void);                                   /* vuelve a mirar los discos; cuantos volumenes */
const struct minero_vol *minero_vol(int i);
int  minero_busca(const char *id);                             /* indice o -1 */
/* explorar (con el cerrojo del volumen; lo abre la primera vez) */
int  minero_lista(int i, const char *ruta, int (*cb)(void *u, const struct mn_ent *e), void *u);
int  minero_stat(int i, const char *ruta, struct mn_ent *e);
int64_t minero_lee(int i, const char *ruta, uint64_t off, void *buf, uint32_t n);   /* para ver un archivo (despacio: abre cada vez) */
/* destinos: rutas del VFS donde se puede escribir ("/usuario", "/usb/RESCATE") */
int  minero_destinos(char rutas[][48], uint64_t *libre, int max);

enum { MINERO_LIBRE = 0, MINERO_CONTANDO, MINERO_COPIANDO, MINERO_HECHO, MINERO_PARADO };
struct minero_estado {
    int estado, resultado;             /* MINERO_*; MN_E_* al parar (0 = bien) */
    uint64_t bytes_total, bytes_hechos, ilegibles;
    uint32_t arch_total, arch_hechos, errores, parciales, saltados, verificados;
    uint64_t ms;                       /* tiempo desde que empezo */
    char origen[160], actual[160], destino[160], informe[200];
};
/* copia vol:ruta a la carpeta destino (se crea; dentro queda una carpeta con el nombre de lo copiado e INFORME_MINERO.txt).
 * 0 = empezada (en su hilo); <0 con el motivo en err */
int  minero_copia(int vol, const char *ruta, const char *destino, char *err, uint32_t cap);
#define MINERO_ITEMS_MAX 64
int  minero_copia_varias(int vol, const char *const *rutas, int n, const char *destino, char *err, uint32_t cap);   /* lo elegido en la ventana */
void minero_estado(struct minero_estado *e);
void minero_cancela(void);
uint32_t minero_version(void);                                 /* cambia cuando hay algo nuevo que pintar */
/* SOMA_416_MINERO: imagen de un volumen o de un disco entero (minero_img.c): <carpeta>/<origen>.img, .img.mapa (para seguir si se
 * corta), .img.sha256 y .img.txt (el informe). Si en esa carpeta hay una imagen a medias del mismo origen, se sigue. */
struct minero_img_estado {
    int estado, resultado, fase, seguida, sha_igual;                   /* MINERO_*; MI_E_* al parar; MI_FASE_* */
    uint64_t sectores, hecho, fase_total, pendientes, ilegibles, ms, fase_ms, fase_hecho;
    char origen[160], img[200], informe[200], sha[65];
};
int  minero_imagen(const char *fuente, const char *destino, char *err, uint32_t cap, char *aviso, uint32_t acap);
void minero_imagen_estado(struct minero_img_estado *e);
void minero_imagen_cancela(void);
int  minero_imagen_activa(void);
int  minero_ultimo(void);                                     /* 1 = lo ultimo fue una copia, 2 = una imagen */
/* SOMA_417_MINERO: archivos borrados (minero_rec.c): buscar en un volumen (NTFS, FAT, exFAT) y recuperar a una unidad */
struct mr_lista;
struct minero_rec_estado {
    int estado, resultado, que;                                       /* que: 1 = buscando, 2 = recuperando */
    uint64_t vistos, total, bytes_hechos, bytes_total, ms;
    uint32_t encontrados, buenos, dudosos, perdidos, hechos, a_recuperar, errores, verificados, parciales;
    char vol[24], destino[200], informe[200], actual[200];
};
int  minero_borrados_busca(int vol, char *err, uint32_t cap);
int  minero_borrados_recupera(const uint8_t *elige, const char *filtro, const char *destino, char *err, uint32_t cap);
void minero_borrados_cancela(void);
int  minero_borrados_activo(void);
void minero_borrados_estado(struct minero_rec_estado *e);
const struct mr_lista *minero_borrados_lista(char *vol, uint32_t cap);   /* lo encontrado (0 si no hay o se esta buscando) */
/* SOMA_418_MINERO: buscar por firmas (minero_firmas.c) en un volumen o un disco entero; lo encontrado va a la misma lista (que = 3) */
int  minero_firmas_busca(const char *fuente, const char *tipos, char *err, uint32_t cap);
int  minero_firmas_libre(const char *fuente, const char *tipos, char *err, uint32_t cap);   /* SOMA_425_MINERO: solo en lo libre de un volumen */
/* SOMA_421_MINERO: escribir en otro disco interno (de momento ext4), solo si se desbloquea a mano. Como destino: "nvme0p2:/RESCATE"
 * (el volumen, dos puntos y la carpeta). Nunca en el mismo volumen de donde se copia, ni en el mismo disco de donde se recupera. */
int  minero_escribible(int vol, char *motivo, uint32_t cap);   /* 0 = se puede desbloquear; si no, por que */
int  minero_desbloquea(int vol, int si, char *err, uint32_t cap);   /* si = 1 permite escribir, 0 lo vuelve a bloquear */
int  minero_desbloqueado(int vol);
int  minero_hay_desbloqueados(void);
/* SOMA_423_MINERO: cortar = copiar, comprobar y, solo si todo salio bien, quitar del origen (desbloqueado, ext4). minero_corte: 0 si
 * lo ultimo no fue cortar; 1 si se corto (o se esta cortando); 2 si no se quito nada o solo una parte (txt dice por que). */
int  minero_corta_varias(int vol, const char *const *rutas, int n, const char *destino, char *err, uint32_t cap);
int  minero_corte(char *txt, uint32_t cap);
/* SOMA_427_MINERO: restaurar una imagen (que = 1, origen = su ruta) o clonar un disco o volumen (que = 2) a otro disco o volumen.
 * Borra el destino: confirma tiene que ser su nombre otra vez (si no, devuelve -2 y err dice lo que se perderia). */
struct minero_clon_estado {
    int estado, resultado, que, fase, sha_igual, img_igual;
    uint64_t sectores, hecho, fase_total, pendientes, ilegibles, ms;
    char origen[200], destino[48];
};
int  minero_clona(int que, const char *origen, const char *destino, const char *confirma, char *err, uint32_t cap);
int  minero_clon_activo(void);
void minero_clon_cancela(void);
void minero_clon_estado(struct minero_clon_estado *e);
/* la orden `minero` */
int  minero_cmd(const char *args, char *out, uint32_t max);
#endif
