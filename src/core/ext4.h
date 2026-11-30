#ifndef SOMA_EXT4_H
#define SOMA_EXT4_H
/* SOMA_409_EXT4: ext2, ext3 y ext4 de solo lectura (los discos de un PC con Linux; El Minero).
 * Logica pura, como ntfs.c: la E/S de sectores de 512 bytes entra por funciones y se prueba en el anfitrion contra volumenes de
 * mke2fs/debugfs/e2fsck (tests/test_ext4_409.py).
 *
 * Que hace: montar (superbloque, descriptores de grupo con y sin meta_bg, 32 o 64 bits), listar carpetas (lineales y con indice
 * htree, que se leen igual; carpetas en linea), buscar rutas (distingue mayusculas, como Linux), leer archivos: arboles de
 * extensiones de cualquier profundidad, extensiones sin inicializar (ceros), bloques directos e indirectos de ext2/ext3 (hasta
 * el triple), huecos, datos en linea (inline_data) y enlaces simbolicos (el destino es su contenido; no se siguen).
 * Diario: si el volumen no se desmonto bien (needs_recovery), se repasa el diario jbd2 (descriptores v2/v3, 32/64 bits,
 * revocaciones, bloques escapados) y las lecturas ven lo que habria tras la recuperacion, SIN escribir nada en el disco.
 * Con sumas v2/v3 (CRC32C) se comprueban como el nucleo: una transaccion con el descriptor, la revocacion o el commit mal
 * es el final del diario, y un bloque de datos con la suma mala no se aplica.
 * Todo lo que viene del disco se comprueba: un volumen danado o manipulado da un error o se salta lo roto, nunca lee fuera.
 * No hace: escribir (llegara despues, con cuidado), archivos cifrados (fscrypt), diario en otro dispositivo (se avisa: lo que se
 * lee puede estar algo atrasado), bloques de commit rapido (fast_commit). */
#include <stdint.h>

#define EXT4_NAME_MAX 256
#define EXT4_PATH_MAX 1024
#define EXT4_INO_MAX 1024                      /* bytes de un inodo que se leen (los de 256 de siempre caben de sobra) */
#define EXT4_E_IO       (-1)
#define EXT4_E_NOFS     (-2)
#define EXT4_E_UNSUP    (-3)    /* cifrado, comprimido, dirdata... */
#define EXT4_E_NOENT    (-4)
#define EXT4_E_NOTDIR   (-5)
#define EXT4_E_ISDIR    (-6)
#define EXT4_E_CORRUPT  (-7)
#define EXT4_E_ARG      (-8)
#define EXT4_E_NOMEM    (-13)

#define EXT4_ROOT 2u

/* estado del diario tras montar */
#define EXT4_DIARIO_LIMPIO     0               /* desmontado bien (o sin diario) */
#define EXT4_DIARIO_REPASADO   1               /* estaba pendiente y se ha aplicado en memoria */
#define EXT4_DIARIO_PENDIENTE  2               /* estaba pendiente y NO se pudo aplicar (externo, roto, demasiado grande) */

struct ext4_io {
    int (*read)(void *ctx, uint64_t lba, uint32_t n, void *buf);   /* sectores de 512 bytes; 0 = bien; n <= 128 */
    void *ctx;
    void *(*alloc)(uint32_t n);
    void (*free)(void *p);
};
struct ext4_jmap { uint64_t fs, jfs; uint32_t orden, escapado, suma, sec; };   /* bloque del volumen -> su copia mas nueva en el diario */
struct ext4_vol {
    struct ext4_io io;
    uint32_t bs, spb;                          /* bytes y sectores por bloque */
    uint64_t blocks, libres, total_sectors;
    uint32_t inodes, ipg, bpg, isize, dsize, first_data, ngroups, first_meta_bg, journal_ino;
    uint32_t compat, incompat, ro_compat;
    uint32_t bgs[2];                           /* sparse_super2: los dos grupos con copia del superbloque */
    uint64_t *itabla;                          /* primer bloque de la tabla de inodos de cada grupo */
    uint8_t *b_dir, *b_ino, *b_aux, *b_jnl, *b_ext, *b_ind;   /* b_ext: 5 bloques (un nivel cada uno); b_ind: 3 */
    uint64_t c_ino, c_ext[5], c_ind[3];        /* que bloque hay en cada buffer (0 = ninguno) */
    struct ext4_jmap *jmap; uint32_t njmap;
    uint32_t diario, jtrans, jmalos;           /* EXT4_DIARIO_*; transacciones repasadas; bloques con suma mala (no se aplican) */
    char etiqueta[20];
    uint8_t uuid[16];
};
struct ext4_dirent {
    char name[EXT4_NAME_MAX];
    uint32_t ino;
    uint64_t size;
    int64_t mtime;                             /* segundos desde 1970 (UTC) */
    uint32_t uid, gid, flags;
    uint16_t mode;                             /* tipo y permisos de Unix (0x4000 carpeta, 0x8000 archivo, 0xA000 enlace...) */
    uint8_t is_dir, is_link, is_special, danado;   /* danado: no se pudo leer su inodo (se lista igual) */
};

int  ext4_detect(const uint8_t *sb1024);       /* los 1024 bytes que empiezan en el byte 1024 del volumen */
int  ext4_mount(struct ext4_vol *v, const struct ext4_io *io);
void ext4_unmount(struct ext4_vol *v);
/* Lista una carpeta ("/a/b" o "" = raiz), sin "." ni "..". cb devuelve != 0 para parar. Devuelve cuantas entradas o EXT4_E_*. */
int  ext4_list(struct ext4_vol *v, const char *path, int (*cb)(void *u, const struct ext4_dirent *e), void *u);
int  ext4_list_ino(struct ext4_vol *v, uint32_t ino, int (*cb)(void *u, const struct ext4_dirent *e), void *u);
int  ext4_stat(struct ext4_vol *v, const char *path, struct ext4_dirent *out);
/* Lee hasta n bytes desde off (un enlace simbolico da su destino). Devuelve los leidos (0 al final) o EXT4_E_*. */
int64_t ext4_read(struct ext4_vol *v, const char *path, uint64_t off, void *buf, uint32_t n);
int64_t ext4_read_ino(struct ext4_vol *v, uint32_t ino, uint64_t off, void *buf, uint32_t n);
const char *ext4_strerror(int e);

/* --- piezas internas expuestas para las pruebas --- */
/* bloque fisico del bloque logico lb del inodo (0 = hueco o sin inicializar) y cuantos siguen igual */
int ext4_map(struct ext4_vol *v, uint32_t ino, uint64_t lb, uint64_t *pb, uint64_t *cont);
/* 1 si el grupo g guarda copia del superbloque y de los descriptores */
int ext4_grupo_con_super(const struct ext4_vol *v, uint64_t g);
uint32_t ext4_crc32c(uint32_t c, const void *p, uint32_t n);     /* sin invertir, como crc32c() de Linux */
#endif
