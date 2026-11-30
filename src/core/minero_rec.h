#ifndef SOMA_MINERO_REC_H
#define SOMA_MINERO_REC_H
/* SOMA_417_MINERO: recuperar archivos borrados de NTFS, FAT12/16/32 y exFAT, sin dependencias del nucleo (la prueba en el
 * anfitrion es tests/test_minero_417.py, con imagenes hechas por ntfs-3g, mtools y el exFAT de SOMA).
 *
 * Al borrar, estos sistemas no borran los datos: solo marcan la entrada como libre (FAT: el primer byte del nombre a 0xE5; exFAT:
 * el bit "en uso" de cada entrada; NTFS: el registro del MFT deja de estar "en uso") y dan sus clusters por libres. Mientras nada
 * nuevo ocupe esos clusters, el archivo sigue ahi.
 *   - NTFS: se recorre el MFT entero. Del registro salen el nombre, la carpeta donde estaba, el tamano, la fecha y los trozos del
 *     disco que ocupaba (o los datos mismos, si era pequeno). Con $Bitmap se mira si algun cluster ya lo usa otro archivo.
 *   - FAT: se recorren las carpetas (tambien las borradas). Del nombre largo sale el nombre entero; la primera letra del nombre
 *     corto (perdida al borrar) se averigua con la suma de control del nombre largo. Los datos se suponen seguidos desde el primer
 *     cluster (al borrar se pierde la cadena), y se mira en la FAT que esos clusters sigan libres.
 *   - exFAT: igual; si el archivo era de clusters seguidos (lo normal), se sabe exactamente donde esta.
 * Cada archivo queda como BUENO (sus clusters siguen libres), DUDOSO (alguno lo usa ya otro archivo, o el sitio es una suposicion
 * que no cuadra) o PERDIDO (no hay donde mirar). Sobre el disco solo se lee. */
#include <stdint.h>
#include "minero_core.h"

enum { MR_BUENO = 0, MR_DUDOSO = 1, MR_PERDIDO = 2 };
#define MR_MAX 200000u                          /* como mucho, archivos borrados que se apuntan */

struct mr_tramo { uint64_t sec, n; };            /* sectores de 512 relativos a la particion; sec = MR_HUECO: ceros */
#define MR_HUECO UINT64_MAX
struct mr_item {
    uint32_t ruta;                               /* en el pool: "/Fotos/2019/a.jpg" (sin carpeta conocida: "/(sin carpeta)/a.jpg") */
    uint32_t datos, ndatos;                      /* en el pool: los tramos (struct mr_tramo) o los datos (residente) */
    uint64_t tam, id;                            /* id: registro del MFT / posicion de la entrada */
    int64_t mtime;
    uint32_t padre;                              /* NTFS: registro de la carpeta (para montar la ruta al final) */
    uint8_t estado, residente, nota;            /* nota: MR_NOTA_* (por que es dudoso o perdido) */
};
enum { MR_NOTA_NADA = 0, MR_NOTA_OCUPADO, MR_NOTA_SUPUESTO, MR_NOTA_SIN_SITIO, MR_NOTA_COMPRIMIDO, MR_NOTA_FUERA, MR_NOTA_LISTA };
struct mr_lista {
    struct mr_item *it; uint32_t n, cap;
    uint8_t *pool; uint32_t pn, pcap;
    int tipo;                                    /* MN_NTFS, MN_FAT, MN_EXFAT */
    void *(*alloc)(uint32_t n);
    void (*free)(void *p);
    volatile int *cancelar;
    volatile uint64_t vistos, total;             /* progreso de la busqueda (registros o carpetas) */
    uint32_t buenos, dudosos, perdidos, demasiados;
};
/* busca los borrados de la particion (io). La lista la da quien llama, con alloc/free puestos. n encontrados o MN_E_* */
int  mr_busca(const struct mn_io *io, struct mr_lista *l);
void mr_libera(struct mr_lista *l);
const char *mr_ruta(const struct mr_lista *l, uint32_t i);
const char *mr_estado_nombre(int e);
const char *mr_nota(int n);
/* lee del archivo i: bytes (0 al final) o MN_E_IO si algun sector no se lee (lo demas del trozo, en buf) */
int64_t mr_lee(const struct mn_io *io, const struct mr_lista *l, uint32_t i, uint64_t off, void *buf, uint32_t n);

/* recuperar: los elegidos (elige[i] != 0; 0 = todos los BUENO y DUDOSO) a destino, cada uno en su carpeta de antes */
struct mr_rec {
    const struct mn_dest *d;
    char destino[MN_RUTA];
    volatile int cancelar;
    uint64_t bytes_total, bytes_hechos, ilegibles;
    uint32_t total, hechos, errores, renombrados, verificados, parciales;
    char actual[MN_RUTA];
    char *log; uint32_t log_n, log_cap;
    uint8_t *buf, *vbuf; uint32_t buf_tam;       /* >= 64 KiB, multiplo de 4 KiB */
};
int  mr_recupera(const struct mn_io *io, const struct mr_lista *l, const uint8_t *elige, struct mr_rec *r);
/* SOMA_418_MINERO: apunta un archivo de tam bytes seguido desde el sector sec (para la busqueda por firmas, minero_firmas.c) */
int  mr_pon(struct mr_lista *l, const char *ruta, uint64_t tam, uint64_t sec, int estado, int nota);
#endif
