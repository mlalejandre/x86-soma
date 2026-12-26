#ifndef SOMA_UNIDADES_H
#define SOMA_UNIDADES_H
/* SOMA_267_DISCOS: las unidades exFAT del pendrive dentro de SOMA.
 *   /usuario  -> particion 4 (USUARIO): los archivos del usuario. Lectura y escritura.
 *   /modelos  -> particion 3 (MODELOS): modelos de IA. Desde el VFS es de SOLO LECTURA; solo la escriben los programas del sistema
 *               (unid_*_priv) o desde fuera del sistema.
 *               SOMA_732_ROMS_UNA: salvo /modelos/roms, la carpeta de ROM de las Consolas, que SOMA si escribe.
 * Logica pura (sin dependencias del nucleo): la E/S entra por struct exfat_io (relativa a la particion) y el cerrojo por funciones.
 * La prueban tests/test_unidades_267.c sobre pendrives creados con tools/soma_disco.py.
 * El plan de particiones (unid_plan) es el mismo calculo que tools/soma_disco.py:plan_particiones (lo comprueban las pruebas). */
#include <stdint.h>
#include "exfat.h"

#define UNID_USUARIO 0
#define UNID_MODELOS 1
#define UNID_EXT0    2      /* SOMA_363_ACCESO: medios USB externos con exFAT (lectura y escritura), en /usb/<nombre> */
#define UNID_N       6

/* MODELOS y USUARIO de la imagen del repositorio (5 GiB + 1 MiB): se agrandan en el primer arranque si estan vacias */
#define UNID_SERIE_IMG_MOD 0x50AA0003u
#define UNID_SERIE_IMG_USU 0x50AA0004u
#define UNID_SERIE_AGR_MOD 0x50AA0103u     /* ya agrandadas (no se vuelve a hacer; sirven tambien para terminar uno cortado) */
#define UNID_SERIE_AGR_USU 0x50AA0104u

#define UNID_TIPO_FAT32 0x0Cu
#define UNID_TIPO_DATOS 0xDAu
#define UNID_TIPO_EXFAT 0x07u

struct unid_part { uint32_t lba, n; uint8_t tipo; };
/* las cuatro particiones para un disco de `total` sectores con DATOS de datos_n sectores. 0 = bien, -1 = no cabe */
int unid_plan(uint64_t total, uint32_t datos_n, struct unid_part p[4]);

/* ---- montaje (lo llama el pegamento del pendrive: src/arch/x86_64/usbdisk.c) */
void unid_set_lock(void (*lock)(void), void (*unlock)(void));
void unid_set_cede(void (*cede)(void));   /* SOMA_515_FLUIDEZ: entre trozos de una lectura larga */
int  unid_montar(int u, const struct exfat_io *io, uint64_t sectores);   /* 0 = montada; io relativo a la particion */
void unid_desmontar(int u);
/* SOMA_363_ACCESO: un medio externo (u >= UNID_EXT0) en /usb/<nombre> (nombre sin '/') */
int  unid_montar_ext(int u, const struct exfat_io *io, uint64_t sectores, const char *nombre);
int  unid_activa(int u);
const char *unid_nombre(int u);                                          /* "usuario" / "modelos" */
int  unid_info(int u, uint64_t *libre, uint64_t *total, char *etiqueta, uint32_t cap);
void unid_bloques(int u, uint32_t *aciertos, uint32_t *leidos, uint32_t *bloques);   /* SOMA_892_EXFAT_BLOQUES */
void unid_indices(int u, uint32_t *hechos, uint32_t *respuestas);                    /* SOMA_893_EXFAT_INDICE */

/* ---- rutas del VFS: "/usuario", "/usuario/...", "/modelos/..." -> la unidad (o -1). *resto = la ruta dentro ("/..."). */
int  unid_ruta(const char *ruta, const char **resto);

/* ---- operaciones (con el cerrojo). Devuelven 0 / bytes, o un EXFAT_E_* (<0). `priv`: programa del sistema (puede escribir MODELOS). */
int  unid_tam(const char *ruta, uint64_t *tam, int *es_carpeta);
int  unid_leer(const char *ruta, uint64_t off, void *buf, uint32_t n);
int  unid_escribir(const char *ruta, const void *datos, uint64_t n, int priv);
int  unid_anadir(const char *ruta, const void *datos, uint32_t n, int priv);
int  unid_pwrite(const char *ruta, uint64_t off, const void *datos, uint32_t n, int priv);   /* SOMA_416_MINERO: exfat_pwrite */
int  unid_fecha(const char *ruta, uint32_t dos, uint8_t utc, int priv);   /* SOMA_419_MINERO: exfat_fecha */
int  unid_borrar(const char *ruta, int priv);
int  unid_mkdir(const char *ruta, int priv);
int  unid_renombrar(const char *de, const char *a, int priv);
int  unid_borrar_rec(const char *ruta, int priv);                         /* SOMA_268_ACCESO: archivo, o carpeta con todo lo que contiene (no la raiz de la unidad) */            /* las dos en la misma unidad */
int  unid_listar(const char *ruta, struct exfat_dirent *out, int max, int *total);
/* SOMA_1204_PC_DISCO: una unidad mas que no es exFAT ni un disco: el disco C: de SOMA PC (src/apps/pc_unidad.c), en UNID_OTRO_RUTA. Sus
 * operaciones reciben la ruta de dentro ("/...") y se llaman con el cerrojo cogido; para leer la imagen que hay en otra unidad usan
 * unid_dentro_*, que no lo cogen. Devuelven lo mismo que las de exFAT */
struct unid_otro_ops {
    int (*tam)(const char *r, uint64_t *t, int *carpeta);
    int (*leer)(const char *r, uint64_t off, void *b, uint32_t n);
    int (*escribir)(const char *r, const void *d, uint64_t n);
    int (*pon)(const char *r, uint64_t off, const void *d, uint32_t n, int anade);
    int (*fecha)(const char *r, uint32_t dos);
    int (*borrar)(const char *r);
    int (*mkdir)(const char *r);
    int (*renombrar)(const char *a, const char *b);
    int (*listar)(const char *r, struct exfat_dirent *o, int max, int *total);
    int (*pread)(uint32_t primero, uint64_t tam, uint64_t off, void *b, uint32_t n);
    uint32_t (*primero)(const char *r);
    void (*info)(uint64_t *libre, uint64_t *total);
};
#define UNID_OTRO      UNID_N
#define UNID_OTRO_RUTA "/usb/SOMA_PC"
void unid_otro_pon(const struct unid_otro_ops *o);                      /* 0: la quita. Con el cerrojo cogido (unid_con_cerrojo) */
void unid_con_cerrojo(void (*f)(void *), void *a);
int  unid_dentro_tam(const char *ruta, uint64_t *t, int *carpeta);
int  unid_dentro_lee(const char *ruta, uint64_t off, void *b, uint32_t n);
int  unid_dentro_escribe(const char *ruta, uint64_t off, const void *b, uint32_t n);   /* sectores enteros, dentro del archivo */
struct unid_fd { int u; uint32_t gen; struct exfat_file f; };
int  unid_abrir(const char *ruta, struct unid_fd *fd);                  /* para leer mucho (SYS_OPEN de ring 3) */
int  unid_pread(const struct unid_fd *fd, uint64_t off, void *buf, uint32_t n);
int64_t unid_fd_tam(const struct unid_fd *fd);

/* ---- primer arranque: agrandar MODELOS y USUARIO de la imagen hasta el final del pendrive (si estan vacias) */
struct unid_disco {
    int (*read)(void *ctx, uint64_t lba, uint32_t n, void *buf);         /* sectores absolutos del pendrive; n <= 128 */
    int (*write)(void *ctx, uint64_t lba, uint32_t n, const void *buf);  /* el pegamento solo deja escribir el MBR y desde p3 */
    int (*sync)(void *ctx);
    void *ctx;
    uint64_t sectores;
    void *(*alloc)(uint32_t n);
    void (*free)(void *p);
    uint32_t (*now)(void);
};
/* 0 = no habia nada que hacer (*why dice por que), 1 = agrandadas (o terminado un agrandado cortado), <0 = error */
int  unid_agrandar(const struct unid_disco *d, const char **why, uint32_t *mod_mib, uint32_t *usu_mib);
/* una unidad recien hecha: solo las carpetas de serie, vacias */
int  unid_virgen(struct exfat_vol *v, int u);
extern const char *const UNID_CARPETAS_USUARIO[];
extern const char *const UNID_CARPETAS_MODELOS[];
#endif
