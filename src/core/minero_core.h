#ifndef SOMA_MINERO_CORE_H
#define SOMA_MINERO_CORE_H
/* SOMA_413_MINERO: el corazon de El Minero (explorar y rescatar los discos internos cuando SOMA arranca desde un USB).
 * Logica pura, sin nada del nucleo: la E/S de sectores de 512 bytes entra por funciones; se prueba en el anfitrion
 * (tests/test_minero_413.py) contra volumenes de verdad.
 *
 *  - Un solo modo de ver NTFS (ntfs.c), ext2/3/4 (ext4.c), FAT12/16/32 (fat.c) y exFAT (exfat.c): abrir una particion, listar,
 *    leer. Que hay en una particion (mn_detecta) reconoce tambien lo que no se puede abrir, para decirlo con su nombre: BitLocker,
 *    LUKS, LVM, intercambio de Linux, XFS, ReFS, APFS, HFS+.
 *  - Copiar (mn_copia_*): un archivo o una carpeta entera a un destino (las funciones de struct mn_dest; en SOMA, el pendrive o
 *    un USB externo). Nombres que el destino no admite se arreglan, lo que ya existe no se pisa ("nombre (2).txt"), los
 *    sectores que no se pueden leer se reintentan de 4 KiB en 4 KiB y lo que no hay manera se rellena con ceros (y se apunta),
 *    cada archivo se verifica leyendolo otra vez del destino (CRC-32), y queda un informe. Se puede cancelar.
 * Solo lectura sobre el disco de origen: aqui no hay ninguna escritura en el. */
#include <stdint.h>
#include "ntfs.h"
#include "ext4.h"
#include "fat.h"
#include "exfat.h"

enum { MN_NADA = 0, MN_NTFS, MN_EXT, MN_FAT, MN_EXFAT,
       /* reconocidos, pero no se abren */
       MN_BITLOCKER, MN_LUKS, MN_LVM, MN_SWAP, MN_XFS, MN_BTRFS, MN_REFS, MN_APFS, MN_HFS };
#define MN_CAB 4096u                            /* lo que hace falta del principio de la particion para reconocerla */

#define MN_E_IO      (-1)
#define MN_E_NOFS    (-2)
#define MN_E_UNSUP   (-3)
#define MN_E_NOENT   (-4)
#define MN_E_NOTDIR  (-5)
#define MN_E_ISDIR   (-6)
#define MN_E_CORRUPT (-7)
#define MN_E_ARG     (-8)
#define MN_E_NOMEM   (-13)
#define MN_E_CERRADO (-20)                     /* cifrado (BitLocker, LUKS): no se puede leer sin la clave */
#define MN_E_DESTINO (-21)                     /* el destino fallo (escribir, crear la carpeta) */
#define MN_E_SITIO   (-22)                     /* no cabe en el destino */
#define MN_E_CANCELA (-23)

#define MN_NOMBRE 768                          /* un nombre de NTFS (255 caracteres UTF-16) en UTF-8 */
#define MN_RUTA   2048

struct mn_io {
    int (*read)(void *ctx, uint64_t lba, uint32_t n, void *buf);   /* sectores de 512 RELATIVOS a la particion; 0 = bien; n <= 128 */
    void *ctx;
    uint64_t sectores;                                             /* tamano de la particion */
    void *(*alloc)(uint32_t n);
    void (*free)(void *p);
};
struct mn_ent {
    char nombre[MN_NOMBRE];
    uint64_t tam, id;                          /* id: registro del MFT (NTFS), inodo (ext), primer cluster (FAT/exFAT) */
    int64_t mtime;                             /* segundos desde 1970 (FAT y exFAT: la hora local que guardan, tal cual) */
    uint8_t carpeta, enlace, especial, oculto, sistema, danado;
};
struct mn_vol {
    int tipo;
    struct mn_io io;
    union { struct ntfs_vol n; struct ext4_vol e; struct fat_vol f; struct exfat_vol x; } u;
    char etiqueta[128];
    uint64_t total, libre;                     /* bytes (libre = 0 si no se sabe) */
    uint32_t aviso;                            /* MN_AVISO_* */
    uint8_t fat_b[1024]; uint32_t fat_bs;      /* FAT: dos sectores de la tabla (fat_bs = sector + 1; 0 = vacio) */
};
#define MN_AVISO_DIARIO   1                    /* ext: el diario estaba a medias y se ha repasado en memoria */
#define MN_AVISO_PENDIENTE 2                   /* ext: el diario estaba a medias y no se pudo repasar (puede estar atrasado) */

int  mn_detecta(const uint8_t *cab, uint32_t n);                  /* los primeros n (>= MN_CAB) bytes: MN_* */
const char *mn_tipo_nombre(int tipo);                             /* "NTFS", "ext4", "BitLocker"... */
const char *mn_error(int e);
int  mn_abre(struct mn_vol *v, const struct mn_io *io);           /* 0 = abierta; MN_E_CERRADO si es BitLocker/LUKS */
void mn_cierra(struct mn_vol *v);
/* lista una carpeta ("" o "/" = la raiz). cb devuelve != 0 para parar. Devuelve las entradas o MN_E_*. Sin "." ni "..";
 * en NTFS sin los archivos de sistema ($MFT...). */
int  mn_lista(struct mn_vol *v, const char *ruta, int (*cb)(void *u, const struct mn_ent *e), void *u);
int  mn_stat(struct mn_vol *v, const char *ruta, struct mn_ent *e);
/* lectura secuencial de un archivo (rapida en archivos grandes: no se busca la ruta en cada trozo) */
struct mn_arch {
    struct mn_ent e;
    char ruta[MN_RUTA];
    struct exfat_file xf;
    uint32_t fat_cl, fat_idx;                  /* FAT: cluster en curso y su numero de orden en la cadena */
};
int     mn_abre_arch(struct mn_vol *v, const char *ruta, struct mn_arch *a);
int64_t mn_lee(struct mn_vol *v, struct mn_arch *a, uint64_t off, void *buf, uint32_t n);   /* leidos (0 al final) o MN_E_* */

/* ---------------------------------------------------------------- copiar */
struct mn_dest {
    void *u;
    int  (*mkdir)(void *u, const char *ruta);                       /* 0 tambien si ya existe */
    int  (*existe)(void *u, const char *ruta);                      /* 1 = hay algo con ese nombre */
    int  (*escribe)(void *u, const char *ruta, const void *d, uint32_t n, int primero);   /* primero: crear (vacio) */
    int64_t (*lee)(void *u, const char *ruta, uint64_t off, void *b, uint32_t n);         /* para verificar (0 = no se verifica) */
    uint64_t (*libre)(void *u);                                     /* bytes libres (0 = no se sabe) */
    int  (*borra)(void *u, const char *ruta);                       /* lo que quedo a medias (puede ser 0) */
    int  (*fecha)(void *u, const char *ruta, int64_t mtime, int utc);   /* SOMA_419_MINERO: la fecha del original (puede ser 0); utc: mtime en UTC (NTFS, ext) o en hora local (FAT, exFAT) */
};
struct mn_copia {
    struct mn_vol *v;
    const struct mn_dest *d;
    char destino[MN_RUTA];                     /* carpeta del destino donde se deja (se crea) */
    volatile int cancelar;
    int verificar;                             /* 1 = leer otra vez cada archivo del destino y comparar */
    uint64_t bytes_total, bytes_hechos, ilegibles;   /* ilegibles: bytes rellenos con ceros */
    uint32_t arch_total, arch_hechos, carpetas, errores, saltados, renombrados, verificados, parciales;
    char actual[MN_RUTA];                      /* lo que se esta copiando (para la ventana) */
    char *log; uint32_t log_n, log_cap;        /* informe (lo da quien llama; puede ser 0) */
    uint8_t *buf; uint32_t buf_tam;            /* trozo de lectura (>= 64 KiB, multiplo de 4 KiB) */
    uint8_t *vbuf;                             /* otro igual para verificar */
};
int  mn_copia_cuenta(struct mn_copia *c, const char *ruta);       /* suma archivos y bytes (para el progreso); <0 si no existe */
/* copia el archivo o la carpeta (con todo lo que tiene) a destino/<su nombre>; 0, o MN_E_* si hubo que parar
 * (sin sitio, el destino falla, cancelado). Los errores de archivos sueltos se cuentan y se apuntan, y se sigue. */
int  mn_copia(struct mn_copia *c, const char *ruta);
void mn_copia_informe(struct mn_copia *c);                        /* el resumen al final del informe */

/* piezas puras (pruebas) */
int  mn_nombre_seguro(const char *in, char *out, uint32_t cap);   /* 1 si lo ha cambiado */
int  mn_nombre_libre(const struct mn_dest *d, const char *carpeta, const char *nombre, char *ruta, uint32_t cap);   /* 1 = renombrado */
int64_t mn_dos_unix(uint32_t dos);                                /* fecha y hora DOS (fecha << 16 | hora) a segundos */
uint32_t mn_crc32(uint32_t c, const void *p, uint32_t n);
uint32_t mn_unix_dos(int64_t t);                                  /* SOMA_419_MINERO: segundos a fecha y hora DOS (de 1980 a 2107) */
#endif
