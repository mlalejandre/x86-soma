#ifndef SOMA_NTFSW_H
#define SOMA_NTFSW_H
/* SOMA_428_NTFSW: escribir en NTFS con cuidado (para que El Minero copie a otro disco interno con Windows).
 *
 * Que hace: crear carpetas y archivos nuevos (de cualquier tamano, escribiendo a trozos, con su fecha) en un NTFS 3.1 que se cerro
 * bien. Lo que toca, y como lo deja:
 *   - $Bitmap (los clusters), con huecos de tamano decente primero para no trocear;
 *   - $MFT: registros libres de su $BITMAP y, si no quedan, lo hace crecer (y lo apunta en el registro 0 y en su copia, $MFTMirr);
 *   - el indice $I30 de la carpeta (un arbol B+): mete la entrada en su hoja y, si no cabe, parte el nodo y sube la mediana; si la
 *     raiz (dentro del registro) no cabe, pasa a un bloque INDX nuevo;
 *   - cada registro nuevo: $STANDARD_INFORMATION (con el mismo descriptor de seguridad que la carpeta de arriba), $FILE_NAME
 *     (espacio de nombres Win32) y $DATA (residente si es pequeno) o $INDEX_ROOT;
 *   - mientras escribe, el volumen queda marcado como "sucio" en $Volume (si se corta, Windows pasa chkdsk); al cerrar, limpio.
 * Orden: clusters y su mapa, los datos, el registro y, al final, la entrada en la carpeta. Si se corta, como mucho quedan clusters
 * o registros marcados que nadie usa (chkdsk los devuelve), nunca una entrada que apunta a algo a medias.
 * Lo que no toca (y lo dice): un NTFS que no se cerro bien (sucio, diario pendiente) o con Windows hibernado / inicio rapido,
 * versiones distintas de 3.1, carpetas con $ATTRIBUTE_LIST, comprimidas o cifradas, y nombres que Windows no admite.
 * Borrar: solo lo que todavia no tiene entrada (lo que se estaba escribiendo y fallo). Prueba: tests/test_ntfsw_428.py. */
#include <stdint.h>
#include "ntfs.h"

#define NTFSW_E_NO      (-40)                   /* el volumen no esta para escribir (ver ntfsw.motivo) */
#define NTFSW_E_LLENO   (-41)
#define NTFSW_E_EXISTE  (-42)
#define NTFSW_E_CARPETA (-43)                   /* en esa carpeta no se escribe (lista de atributos, comprimida...) */
#define NTFSW_E_TROZOS  (-44)                   /* el archivo saldria demasiado troceado para su registro */
#define NTFSW_E_NOMBRE  (-45)                   /* nombre que Windows no admite */

struct ntfsw_io {
    int (*write)(void *ctx, uint64_t lba, uint32_t n, const void *buf);   /* sectores de 512 */
    void *ctx;
    uint64_t (*ahora)(void);                    /* segundos desde 1970 (UTC); 0 = sin reloj */
};
struct ntfsw {
    struct ntfs_vol *v;
    struct ntfsw_io w;
    uint32_t cl, rs, is, ivcn;                  /* cluster, registro, bloque de indice, unidad de los VCN del indice */
    uint64_t ncl;                               /* clusters del volumen */
    uint16_t *up;                               /* $UpCase (65536) */
    struct ntfs_run *bm; uint32_t nbm;          /* donde esta $Bitmap */
    uint64_t mirr_lcn; uint32_t mirr_n;         /* $MFTMirr */
    uint8_t *r0, *rd, *rn, *tmp, *blk, *blk2, *ent; struct ntfs_run *ir;   /* registros (MFT, carpeta, nuevo), escritura, bloques de indice, entradas */
    uint8_t sec[512]; uint64_t sec_lba; int sec_ok;    /* un sector de $Bitmap */
    uint64_t libres, hint, reserva;             /* clusters */
    uint64_t mft_hint;                          /* por donde buscar registros libres */
    int sucio, roto;
    char motivo[160];
};
struct ntfsw_arch {
    uint64_t k, padre;                          /* registro y registro de la carpeta */
    uint16_t seq, nom[256]; uint32_t nl;
    uint64_t tam, ncl;                          /* bytes; clusters ya escritos */
    struct ntfs_run *runs; uint32_t nruns, cap;
    uint8_t *cola; uint32_t ncola;              /* lo que no llena un cluster */
    int64_t mtime;                              /* 0 = ahora */
    int ok;
};

int  ntfsw_abre(struct ntfsw *e, struct ntfs_vol *v, const struct ntfsw_io *w);   /* 0, o NTFSW_E_NO con e->motivo */
void ntfsw_cierra(struct ntfsw *e);                                  /* deja el volumen limpio y suelta */
int  ntfsw_mkdir(struct ntfsw *e, const char *ruta);                 /* 0 tambien si ya es una carpeta */
int  ntfsw_crea(struct ntfsw *e, const char *ruta, struct ntfsw_arch *a);
int  ntfsw_escribe(struct ntfsw *e, struct ntfsw_arch *a, const void *d, uint32_t n);
int  ntfsw_termina(struct ntfsw *e, struct ntfsw_arch *a);           /* el registro y su entrada en la carpeta */
void ntfsw_descarta(struct ntfsw *e, struct ntfsw_arch *a);          /* lo que se estaba escribiendo, fuera */
int  ntfsw_fecha(struct ntfsw *e, const char *ruta, int64_t mtime);
int  ntfsw_existe(struct ntfsw *e, const char *ruta);                /* 1 archivo, 2 carpeta, 0 no esta (por los indices, rapido) */
int  ntfsw_registro(struct ntfsw *e, const char *ruta, uint64_t *mref);   /* su numero de registro (para ntfs_read_mref) */
uint64_t ntfsw_libre(const struct ntfsw *e);                         /* bytes libres (menos lo que se deja a Windows) */
const char *ntfsw_error(int r);
#endif
