#ifndef SOMA_ARC_OPS_H
#define SOMA_ARC_OPS_H
/* SOMA_460_COMPRESOR: las operaciones de principio a fin (sacar una entrada, recorrer un TAR, leer un gzip, meter un archivo en
 * un ZIP, escribir TAR/gzip) con la E/S por funciones. Puro: lo usan el nucleo (arc.c) y las pruebas del host. La descompresion
 * pasa por io->infla: en x86_64 el nucleo la manda al servicio aislado; en aarch64 y en las pruebas llama a ainf_paso. */
#include <stdint.h>
#include "arc_core.h"
#include "arc_inflate.h"
#include "arc_deflate.h"
#include "arc_vdec.h"

#define ARC_TROZO  (256u * 1024u)       /* entrada comprimida por paso */
#define ARC_SALIDA (1024u * 1024u)      /* salida descomprimida por paso */

typedef int (*arc_infla_fn)(void *ctx, struct ainf *z, const uint8_t *in, uint32_t n, int fin, uint8_t *out, uint32_t cap, uint32_t *usados, uint32_t *hechos);
typedef int (*arc_sale_fn)(void *ctx, const uint8_t *p, uint32_t n);          /* 0 bien */
typedef int (*arc_progreso_fn)(void *ctx, uint64_t bytes);                      /* != 0: cancelar */

struct arc_io {
    arc_lee_fn lee; void *lctx; uint64_t tam;      /* el archivo comprimido */
    arc_infla_fn infla; void *ictx;                 /* descomprime un trozo (ainf_paso, aqui o aislado) */
    arc_progreso_fn prog; void *pctx;               /* opcional: bytes leidos del archivo comprimido */
    /* SOMA_461_FORMATOS: LZMA, LZMA2, bzip2 y zstd (en x86_64, en el servicio aislado; si no, arc_vdec aqui mismo) */
    int (*vdec)(void *ctx, struct arc_vest *v, uint8_t *buf, uint32_t hist, uint32_t cap, const uint8_t *in, uint32_t n, int fin,
                uint32_t *usados, uint32_t *hechos);
    void *vctx;
    uint32_t ventana_max;                           /* la historia mas grande que se puede llevar (0 = ARC_VENTANA_MAX) */
};
#define ARC_VENTANA_MAX (40u << 20)

/* ---- ZIP: saca una entrada (archivo) entera hacia `sale`. clave: 0 si no hay. */
int arc_zip_saca(const struct arc_io *io, const struct arc_ent *e, const char *clave, arc_sale_fn sale, void *sctx);
/* 0 si la clave abre la entrada cifrada e (sin sacarla) */
int arc_zip_prueba_clave(const struct arc_io *io, const struct arc_ent *e, const char *clave);

/* ---- flujo sobre un archivo normal (TAR sin comprimir) */
struct arc_ff { const struct arc_io *io; uint64_t pos; };
void arc_ff_ini(struct arc_ff *ff, struct arc_flujo *f, const struct arc_io *io);

/* ---- flujo gzip (uno o varios miembros seguidos); comprueba el CRC y el tamano de cada miembro */
struct arc_gzf {
    const struct arc_io *io;
    uint64_t pos;                   /* en el archivo */
    struct ainf *z;
    uint8_t *inb; uint32_t have, ini;
    uint8_t *outb; uint32_t op, on;
    int estado;                     /* 0 cabecera, 1 datos, 2 final, 3 acabado */
    int fin_in;
    uint32_t crc; uint64_t isize, total;
    int err;
    char nombre[256]; uint32_t mtime;
};
int  arc_gzf_abre(struct arc_gzf *g, struct arc_flujo *f, const struct arc_io *io);   /* lee la primera cabecera */
void arc_gzf_cierra(struct arc_gzf *g);
/* copia n bytes del flujo a `sale` (o los salta si sale == 0) */
int  arc_flujo_copia(struct arc_flujo *f, uint64_t n, arc_sale_fn sale, void *sctx, const struct arc_io *io);

/* ---- escribir un flujo (TAR, o cualquier cosa dentro de gzip) */
struct arc_sw {
    arc_escribe_fn esc; void *ctx; uint64_t pos;
    struct adef *d;                 /* 0 = sin comprimir */
    uint32_t crc; uint64_t isize;
    int err;
};
int  arc_sw_ini(struct arc_sw *s, arc_escribe_fn esc, void *ctx, int gzip, int nivel, const char *nombre_gz, uint32_t mtime);
int  arc_sw_escribe(struct arc_sw *s, const void *p, uint32_t n);
int  arc_sw_fin(struct arc_sw *s);
void arc_sw_libera(struct arc_sw *s);

/* ---- fuente de datos para meter en un archivo */
struct arc_fuente { arc_lee_fn lee; void *ctx; uint64_t tam; };
/* mete una entrada en un TAR (cabecera, datos y relleno). src = 0 para carpetas. */
int arc_tar_mete(struct arc_sw *s, const char *nombre, int carpeta, uint64_t mtime, uint32_t modo, const struct arc_fuente *src,
                 arc_progreso_fn prog, void *pctx);
int arc_tar_cierra(struct arc_sw *s);      /* los dos bloques de ceros del final */
/* mete un archivo (o carpeta, src = 0) en un ZIP. nivel 0..9 (0 = guardado); clave: 0 = sin cifrar, si no AES-256 con sal (16 bytes al azar) */
int arc_zip_mete(struct arc_zipw *w, const char *nombre, int carpeta, uint32_t fecha, uint32_t modo, const struct arc_fuente *src,
                 int nivel, const char *clave, const uint8_t *sal, arc_progreso_fn prog, void *pctx);
#endif
