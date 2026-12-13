#ifndef SOMA_FOP_H
#define SOMA_FOP_H
/* SOMA_762_MOTOR_ARCHIVOS: copiar y mover archivos y carpetas enteras, por trozos, con progreso, cancelar y conflictos.
 * El motor no sabe de discos: todo lo hace a traves de struct fop_ops (fop_soma.c en SOMA, un sistema de archivos en memoria en
 * tests/test_fop_762.c). Se ejecuta en un hilo; la ventana lee el progreso y contesta las preguntas.
 *
 * Reglas (lo mejor para quien lo usa, como en los gestores de archivos habituales):
 * - Pegar en la misma carpeta crea "nombre (copia).ext", "nombre (copia 2).ext"...; mover a la misma carpeta no hace nada.
 * - Una carpeta no se copia ni se mueve dentro de si misma.
 * - Si ya existe un archivo con ese nombre se pregunta: reemplazar, conservar los dos (nombre nuevo) o saltar; la respuesta puede
 *   valer para todos. Dos carpetas con el mismo nombre se juntan (y lo de dentro pregunta archivo a archivo).
 * - Reemplazar escribe primero en un nombre temporal y solo al acabar quita el viejo: si algo falla, el original sigue ahi.
 * - Mover dentro del mismo volumen es renombrar (al momento); entre volumenes, copiar y borrar el original solo si se copio bien.
 * - Un archivo que falla no para el resto: se cuenta y se dice al final. Cancelar borra el archivo a medias. */
#include <stdint.h>

#define FOP_RUTA     1024u          /* exFAT: 255 caracteres por nombre, hasta 3 bytes cada uno */
#define FOP_PROF     32             /* carpetas dentro de carpetas */

enum { FOP_COPIAR = 0, FOP_MOVER = 1 };

/* respuestas a un conflicto; | FOP_D_TODOS = lo mismo para los siguientes */
enum { FOP_D_PREGUNTAR = 0, FOP_D_REEMPLAZAR = 1, FOP_D_AMBOS = 2, FOP_D_SALTAR = 3, FOP_D_CANCELAR = 4 };
#define FOP_D_TODOS 0x10

enum { FOP_BIEN = 0, FOP_E_CANCELADO = -1, FOP_E_ALGUNOS = -2, FOP_E_DENTRO = -3, FOP_E_DESTINO = -4, FOP_E_MEMORIA = -5,
       FOP_E_ORIGEN = -6 };

struct fop_ops {
    void *ctx;
    void *(*reserva)(void *ctx, uint32_t n);
    void  (*libera)(void *ctx, void *p);
    int (*info)(void *ctx, const char *ruta, uint64_t *tam, int *es_dir);            /* 0 = existe */
    /* los nombres de una carpeta, cada uno terminado en '\0' (sin "." ni ".."). Devuelve los bytes escritos; si no caben,
     * los que harian falta (> max); <0 si no se puede leer */
    int (*lista)(void *ctx, const char *dir, char *out, uint32_t max);
    int (*lee)(void *ctx, const char *ruta, uint64_t off, void *buf, uint32_t n);       /* bytes o <0 */
    /* off == 0 crea el archivo (o lo vacia); total = lo que medira; fin = 1 en el ultimo trozo (un archivo vacio: n = 0 y fin = 1).
     * <0 = error. Borrar un archivo a medio escribir suelta lo que se llevara guardado para el. */
    int (*escribe)(void *ctx, const char *ruta, uint64_t off, const void *buf, uint32_t n, uint64_t total, int fin);
    int (*mkdir)(void *ctx, const char *ruta);                                          /* 0 = bien */
    int (*borra)(void *ctx, const char *ruta, int es_dir);                              /* un archivo o una carpeta vacia */
    int (*renombra)(void *ctx, const char *de, const char *a);                          /* mismo volumen; 0 = bien */
    int (*mismo_vol)(void *ctx, const char *a, const char *b);                          /* 1 = se puede renombrar de a a b */
    int (*escribible)(void *ctx, const char *ruta);                                     /* 1 = la persona puede cambiarlo */
    void (*cede)(void *ctx);                            /* entre trozos y archivos (puede ser 0): deja correr a los demas */
};

struct fop_trabajo {
    const struct fop_ops *o;
    int modo;                                   /* FOP_COPIAR o FOP_MOVER */
    const char *const *fuentes; int nf;         /* rutas completas */
    const char *destino;                        /* carpeta donde se pega */
    /* conflicto: la ruta que ya existe y si es carpeta; devuelve FOP_D_* (| FOP_D_TODOS). En SOMA espera a la ventana. */
    int (*pregunta)(struct fop_trabajo *t, const char *ruta, int es_dir);
    void *dueno;
    int politica;                               /* FOP_D_TODOS ya contestado: la decision para los siguientes (0 = preguntar) */
    volatile int cancelar;
    uint32_t trozo;                             /* bytes por lectura (0 = 256 KiB) */
    /* progreso (lo lee la ventana mientras corre) */
    volatile uint64_t bytes_tot, bytes_hechos;
    volatile uint32_t arch_tot, arch_hechos;
    volatile int fase;                          /* 0 contando, 1 copiando, 2 acabado */
    char actual[256];                           /* nombre de lo que se esta copiando */
    /* resultado */
    uint32_t fallos, saltados, sin_borrar;      /* archivos que fallaron, saltados, originales que no se pudieron borrar */
    char error[160];                            /* el primer error, para decirlo */
    char primero[FOP_RUTA];                     /* donde quedo la primera fuente (para seleccionarla) */
    /* interno */
    char *rs, *rd; uint8_t *buf; uint32_t nbuf;
};

int  fop_prepara(struct fop_trabajo *t);        /* cuenta archivos y bytes y comprueba destino; FOP_BIEN o FOP_E_* */
int  fop_ejecuta(struct fop_trabajo *t);        /* hace el trabajo; FOP_BIEN, FOP_E_ALGUNOS, FOP_E_CANCELADO o FOP_E_* */
void fop_termina(struct fop_trabajo *t);        /* libera lo reservado (se puede llamar siempre) */
int  fop_haz(struct fop_trabajo *t);            /* prepara + ejecuta + termina */

/* SOMA_767_BUSCAR: busca en `raiz` y sus subcarpetas los nombres que contienen `patron` (sin distinguir mayusculas ni tildes;
 * las carpetas que empiezan por "." no se miran). Llama a `encontrado` por cada uno (lo que devuelva distinto de 0 para la
 * busqueda). *carpetas cuenta las recorridas. Devuelve 0, FOP_E_CANCELADO o FOP_E_MEMORIA. */
int  fop_busca(const struct fop_ops *o, const char *raiz, const char *patron,
               int (*encontrado)(void *ctx, const char *ruta, int es_dir, uint64_t tam), void *ctx,
               volatile int *cancelar, volatile uint32_t *carpetas);
int  fop_contiene(const char *nombre, const char *patron);     /* 1 si nombre contiene patron (sin mayusculas ni tildes) */

/* "nombre (copia).ext", "nombre (copia 2).ext"... que no exista en la carpeta `dir`. 0 = bien */
int  fop_nombre_libre(const struct fop_ops *o, const char *dir, const char *nombre, int es_dir, char *out, uint32_t max);
/* 1 si `ruta` es `dir` o esta dentro */
int  fop_dentro(const char *ruta, const char *dir);
const char *fop_base(const char *ruta);

#endif
