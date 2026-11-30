#ifndef SOMA_EXT4W_H
#define SOMA_EXT4W_H
/* SOMA_420_EXT4W: escribir en ext4, con cuidado (El Minero: rescatar a otro disco interno con Linux).
 * Logica pura: la lectura va por la struct ext4_vol montada con ext4.c y la escritura por una funcion; se prueba en el
 * anfitrion contra volumenes de mke2fs, y cada prueba termina con e2fsck -fn sin nada que decir (tests/test_ext4w_420.py).
 *
 * Que hace: crear carpetas y archivos (y escribirlos de seguido, como al copiar), poner su fecha, y borrar un archivo creado a
 * medias (si se cancela una copia). Nada mas: no cambia ni borra lo que ya habia.
 * Con cuidado:
 *   - Solo si el volumen esta en orden: desmontado bien (sin diario pendiente ni errores apuntados), con extensiones, y sin nada
 *     que no se sepa escribir (bigalloc, cuotas, meta_bg, MMP, carpetas cifradas o sin distinguir mayusculas...). Si no, se dice
 *     por que y no se toca. Las sumas de control del superbloque y de los descriptores se comprueban antes de empezar: si no
 *     cuadran, tampoco.
 *   - Dentro de una carpeta con indice (htree) o en linea no se escribe (se pide otra carpeta); las que se crean aqui son
 *     sencillas.
 *   - Orden seguro: primero se reservan los bloques y el inodo (mapas de bits y descriptores), luego los datos, luego el inodo y
 *     al final la entrada en la carpeta. Si se corta a medias, lo peor es espacio reservado de mas, que e2fsck recupera.
 *   - Todas las sumas de control (metadata_csum: inodos, mapas, descriptores, bloques de carpeta y de extensiones, superbloque;
 *     o gdt_csum), los grupos sin inicializar (BLOCK_UNINIT, INODE_UNINIT, itable_unused) y los contadores.
 *   - El diario no se usa ni se toca: el volumen queda como estaba, desmontado bien. */
#include <stdint.h>
#include "ext4.h"

#define EXT4W_E_NO      (-30)                   /* el volumen no esta para escribir (ver ext4w.motivo) */
#define EXT4W_E_LLENO   (-31)                   /* no cabe */
#define EXT4W_E_EXISTE  (-32)
#define EXT4W_E_CARPETA (-33)                   /* en esa carpeta no se escribe (htree, en linea, cifrada) */
#define EXT4W_E_TROZOS  (-34)                   /* el archivo saldria demasiado troceado */
#define EXT4W_E_CANCELA (-35)                   /* SOMA_422_EXT4W: se paro a medias */
#define EXT4W_E_HONDO   (-36)                   /* SOMA_422_EXT4W: carpetas metidas a mas de 64 niveles */
#define EXT4W_E_ATRIB   (-37)                   /* SOMA_422_EXT4W: atributos en otros inodos (ea_inode) */

struct ext4w_io {
    int (*write)(void *ctx, uint64_t lba, uint32_t n, const void *buf);   /* sectores de 512 */
    void *ctx;
    uint32_t (*ahora)(void);                    /* segundos desde 1970 (0 si no se sabe) */
};
struct ext4w {
    struct ext4_vol *v;
    struct ext4w_io w;
    uint8_t sb[1024];
    uint8_t *gd; uint32_t gd_blocks;            /* los descriptores de grupo, tal cual estan en el disco */
    uint32_t seed, csum, gdt_csum, cpg, gen;
    uint8_t *b1, *b2, *b3;                      /* bloques de trabajo */
    uint32_t sucios;                            /* superbloque por escribir */
    char motivo[160];
};
struct ext4w_arch {                             /* un archivo que se esta escribiendo */
    uint32_t ino, padre;
    uint64_t tam, bloques;                      /* bytes escritos; bloques de datos */
    void *exts;                                 /* sus extensiones mientras se escribe (por dentro) */
    uint8_t in[1024];                           /* su inodo en memoria */
    uint8_t *cola; uint32_t ncola;              /* lo que no llena un bloque */
    uint64_t ultimo;                            /* ultimo bloque fisico (para seguir seguido) */
    int ok;
};

int  ext4w_abre(struct ext4w *e, struct ext4_vol *v, const struct ext4w_io *w);   /* 0, o EXT4W_E_NO con e->motivo */
void ext4w_cierra(struct ext4w *e);                                  /* escribe el superbloque y suelta */
int  ext4w_mkdir(struct ext4w *e, const char *ruta);                 /* 0 tambien si ya existe como carpeta */
int  ext4w_crea(struct ext4w *e, const char *ruta, struct ext4w_arch *a);
int  ext4w_escribe(struct ext4w *e, struct ext4w_arch *a, const void *d, uint32_t n);   /* al final */
int  ext4w_termina(struct ext4w *e, struct ext4w_arch *a);           /* lo que quede y el inodo */
int  ext4w_fecha(struct ext4w *e, const char *ruta, int64_t mtime);
int  ext4w_borra(struct ext4w *e, const char *ruta);                 /* solo archivos normales con extensiones */
uint64_t ext4w_libre(const struct ext4w *e);                         /* bytes libres */
/* SOMA_422_EXT4W: borra un archivo, un enlace o (recursivo) una carpeta entera; cuantos: nombres quitados. No toca la raiz, lost+found
 * ni lo que use inodos de atributos (ea_inode) o este cifrado. */
int  ext4w_elimina(struct ext4w *e, const char *ruta, int recursivo, volatile int *cancelar, uint32_t *cuantos);
const char *ext4w_error(int r);
#endif
