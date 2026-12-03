#ifndef SOMA_ARC_FLUJOS_H
#define SOMA_ARC_FLUJOS_H
/* SOMA_461_FORMATOS: "etapas": flujos de bytes que se leen de principio a fin y se encadenan (archivo -> descifrar -> descomprimir ->
 * filtro). Con ellas se leen los .xz, .lzma, .bz2, .zst y .gz (y los TAR que llevan dentro) y las carpetas de los 7z. Las
 * cabeceras (las de xz con su CRC, las tramas de zstd, la de .lzma) se leen aqui con los limites comprobados; descomprimir va por
 * io->vdec (aislado en x86_64) o io->infla. Las sumas (CRC32, CRC64, SHA-256 de xz; XXH64 de zstd) se comprueban aqui. Puro. */
#include <stdint.h>
#include "arc_ops.h"
#include "arc_util.h"

struct arc_et {
    int  (*lee)(struct arc_et *e, uint8_t *b, uint32_t n);   /* bytes (>0), 0 = se acabo, <0 = ARC_E_* */
    void (*cierra)(struct arc_et *e);                        /* libera esta etapa (no la de arriba) */
    struct arc_et *arriba;
    const struct arc_io *io;
    char aviso[96];                                          /* el porque de un error, si se sabe */
};
int  arc_et_lee_todo(struct arc_et *e, uint8_t *b, uint32_t n);   /* n, o menos solo al final; <0 error */
void arc_et_cierra(struct arc_et *e);                              /* cierra toda la cadena (hacia arriba) */
int  arc_et_salta(struct arc_et *e, uint64_t n);

/* las piezas */
struct arc_et *arc_et_rango(const struct arc_io *io, uint64_t off, uint64_t len);
struct arc_et *arc_et_vdec(struct arc_et *arriba, int tipo, uint32_t props, uint32_t dic, uint64_t tam, int *err);
/* SOMA_462_RAR: RAR 5 (AV_RAR5) o RAR 2.9-4.x (AV_RAR3), con sus filtros; solido = la historia sigue al siguiente archivo
 * (arc_et_rar_sigue: otra etapa de entrada, el mismo descompresor; la de antes se cierra) */
struct arc_et *arc_et_rar(struct arc_et *arriba, int tipo, uint32_t props, uint32_t dic, uint64_t tam, int solido, int *err);
void arc_et_rar_sigue(struct arc_et *e, struct arc_et *arriba, uint64_t tam);
struct arc_et *arc_et_infla(struct arc_et *arriba);                                   /* deflate crudo (7z) */
struct arc_et *arc_et_filtro(struct arc_et *arriba, int tipo, uint32_t dist);
struct arc_et *arc_et_aes(struct arc_et *arriba, const uint8_t clave[32], const uint8_t iv[16]);   /* AES-256-CBC (7zAES) */
struct arc_et *arc_et_aes128(struct arc_et *arriba, const uint8_t clave[16], const uint8_t iv[16]);  /* SOMA_462_RAR: AES-128-CBC (RAR 3) */
struct arc_et *arc_et_limite(struct arc_et *arriba, uint64_t n);                     /* solo los n primeros bytes */
/* el contenido de un archivo comprimido entero (ARC_GZ, ARC_XZ, ARC_LZMA, ARC_BZ2, ARC_ZST). *err: el porque si devuelve 0 */
struct arc_et *arc_et_formato(const struct arc_io *io, int formato, int *err, char *aviso, uint32_t cap);
/* lo que se sabe sin descomprimir: tamano original (0 = no se sabe) y, en gzip, el nombre de dentro y la fecha */
int  arc_flujo_info(const struct arc_io *io, int formato, uint64_t *tam, int *tam_ok, char *nombre, uint32_t cap, uint32_t *mtime);
/* un arc_flujo (para arc_tar_*) que lee de una etapa */
void arc_et_flujo(struct arc_et *e, struct arc_flujo *f);
#endif
