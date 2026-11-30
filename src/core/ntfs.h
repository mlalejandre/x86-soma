#ifndef SOMA_NTFS_H
#define SOMA_NTFS_H
/* SOMA_408_NTFS: NTFS de solo lectura (los discos internos de un PC con Windows; El Minero).
 * Logica pura, como exfat.c: la E/S de sectores entra por funciones (sectores de 512 bytes en la interfaz, aunque el volumen use
 * sectores de 4096) y se prueba en el anfitrion contra volumenes de mkntfs + ntfs-3g (tests/test_ntfs_408.py).
 *
 * Que hace: montar (comprobando el sector de arranque y que el $MFT se lee), listar carpetas ($INDEX_ROOT y $INDEX_ALLOCATION con
 * su $BITMAP), buscar rutas (sin distinguir mayusculas), y leer archivos por trozos: residentes, no residentes, fragmentados,
 * dispersos (sparse), comprimidos (LZNT1) y con $ATTRIBUTE_LIST (archivos muy fragmentados). Nombres UTF-8.
 * Todo lo que viene del disco se comprueba (correcciones de los registros, longitudes, tramos, limites): un disco danado o
 * manipulado da un error, nunca lee fuera de sus bufferes.
 * No hace: escribir (llegara despues, con cuidado), archivos cifrados (EFS), seguir enlaces simbolicos o uniones (se listan
 * marcados), flujos alternativos con nombre, volumenes con sectores distintos de 512 o 4096. */
#include <stdint.h>

#define NTFS_NAME_MAX 768                        /* bytes UTF-8 de un nombre (255 caracteres UTF-16) + 0 */
#define NTFS_PATH_MAX 1024
#define NTFS_E_IO       (-1)
#define NTFS_E_NOFS     (-2)    /* no es NTFS */
#define NTFS_E_UNSUP    (-3)    /* NTFS valido pero no soportado (cifrado, sector raro...) */
#define NTFS_E_NOENT    (-4)
#define NTFS_E_NOTDIR   (-5)
#define NTFS_E_ISDIR    (-6)
#define NTFS_E_CORRUPT  (-7)
#define NTFS_E_ARG      (-8)
#define NTFS_E_NOMEM    (-13)

#define NTFS_ROOT 5u                             /* registro de la carpeta raiz */

struct ntfs_io {
    int (*read)(void *ctx, uint64_t lba, uint32_t n, void *buf);   /* sectores de 512 bytes; 0 = bien; n <= 128 */
    void *ctx;
    void *(*alloc)(uint32_t n);
    void (*free)(void *p);
};
struct ntfs_run { int64_t vcn, lcn; uint64_t len; };   /* lcn < 0: hueco (sparse) */
struct ntfs_vol {
    struct ntfs_io io;
    uint32_t sector, cluster, rec_size, idx_size;
    uint64_t total_sectors, total_clusters, mft_lcn;
    struct ntfs_run *mft_runs; uint32_t mft_nruns;   /* donde esta el propio $MFT (puede estar fragmentado) */
    uint64_t mft_records;                            /* cuantos registros tiene */
    uint8_t *rec, *rec2, *blk;                       /* bufferes de trabajo: registro, otro registro, bloque de indice */
    uint8_t ver_mayor, ver_menor;
    char etiqueta[128];
    uint64_t serie;
};
struct ntfs_dirent {
    char name[NTFS_NAME_MAX];
    uint64_t mref;                                   /* numero de registro (sin el numero de secuencia) */
    uint64_t size;
    int64_t mtime;                                   /* segundos desde 1970 (UTC) */
    uint32_t attr;                                   /* atributos de Windows: 0x02 oculto, 0x04 sistema, 0x400 reparse... */
    uint8_t is_dir, is_link;
};

int  ntfs_detect(const uint8_t *boot512);          /* 1 si el sector de arranque es de NTFS */
int  ntfs_mount(struct ntfs_vol *v, const struct ntfs_io *io);
void ntfs_unmount(struct ntfs_vol *v);
/* Lista una carpeta (ruta "/a/b" o "" = raiz). cb devuelve != 0 para parar. Devuelve cuantas entradas o un NTFS_E_*.
 * No lista los archivos del sistema de la raiz ($MFT, $Bitmap...) salvo con `todo`. Una sola entrada por archivo (sin nombres 8.3). */
int  ntfs_list(struct ntfs_vol *v, const char *path, int todo, int (*cb)(void *u, const struct ntfs_dirent *e), void *u);
int  ntfs_stat(struct ntfs_vol *v, const char *path, struct ntfs_dirent *out);
/* Lee hasta n bytes desde off. Devuelve los leidos (0 al final) o un NTFS_E_*. */
int64_t ntfs_read(struct ntfs_vol *v, const char *path, uint64_t off, void *buf, uint32_t n);
int64_t ntfs_read_mref(struct ntfs_vol *v, uint64_t mref, uint64_t off, void *buf, uint32_t n);
const char *ntfs_strerror(int e);

/* --- piezas internas expuestas para las pruebas --- */
int ntfs_runs_decode(const uint8_t *p, uint32_t n, int64_t vcn0, struct ntfs_run *out, uint32_t max, uint32_t *count);
int ntfs_fixup(uint8_t *rec, uint32_t size, uint32_t sector, const char magic[4]);
int ntfs_lznt1(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t cap);   /* bytes escritos o -1 */
int ntfs_utf16_utf8(const uint8_t *u16, uint32_t nchars, char *out, uint32_t cap);
#endif
