#ifndef SOMA_ARC_VDEC_H
#define SOMA_ARC_VDEC_H
/* SOMA_461_FORMATOS: un solo punto de entrada para los descompresores "con ventana" (LZMA, LZMA2, bzip2, zstd por bloques). Lo usa
 * el servicio aislado zdec (x86_64), el nucleo de aarch64 y las pruebas. El estado (struct arc_vest) es plano: viaja con cada trozo;
 * buf lleva la historia delante (hist bytes) y lo nuevo detras (ver arc_lzma.h). */
#include <stdint.h>
#include "arc_lzma.h"
#include "arc_bz2.h"
#include "zstd_dec.h"
#include "arc_rardec.h"     /* SOMA_462_RAR */

#define AV_LZMA  1
#define AV_LZMA2 2
#define AV_BZ2   3
#define AV_ZSTD  4
#define AV_RAR5  5                         /* SOMA_462_RAR: props bit 0 = algoritmo de RAR 7 */
#define AV_RAR3  6                         /* SOMA_462_RAR: RAR 2.9/3.x/4.x (LZ + PPMd) */
#define AV_EXTRA_MAX ((40u << 20) + 64u)    /* SOMA_462_RAR: la memoria del modelo PPMd mas grande que se acepta */
#define AV_SIGUE   0
#define AV_FIN     1
#define AV_E_DATOS (-1)
#define AV_E_CORTO (-2)
#define AV_E_ESTADO (-3)
#define AV_E_CRC   (-4)
#define AV_TRABAJO (ABZ_TRABAJO > ZSTD_TRABAJO ? ABZ_TRABAJO : ZSTD_TRABAJO)

struct arc_vest {
    uint32_t tipo, magic;
    uint32_t props, dic; uint64_t tam;   /* para preparar el descompresor en la primera llamada */
    /* SOMA_462_RAR: extra = bytes que siguen a la estructura (el monton de PPMd); pide = los que hacen falta (los pone el
     * descompresor; quien llama agranda y vuelve a llamar); otro = empieza el siguiente archivo de un bloque solido (de tam
     * bytes); fil/nfil = los filtros que ha anotado el descompresor (los recoge y los aplica quien llama) */
    uint32_t extra, pide, otro, nfil;
    struct ard_filtro fil[ARD_NFIL];
    union { struct alz_est lz; struct abz_est bz; struct zstd_est zs; struct ard5_est r5; struct ard3_est r3; } u;
};
#define AV_MAGIC 0x54534556u
#define AV_NUEVO 0x4F56554Eu
/* (en linea: el nucleo de x86_64 la usa sin enlazar los descompresores, que viven en el servicio aislado: los prepara la primera llamada) */
static inline int arc_vdec_ini(struct arc_vest *v, int tipo, uint32_t props, uint32_t dic, uint64_t tam)
{
    v->tipo = (uint32_t)tipo; v->magic = AV_NUEVO; v->props = props; v->dic = dic; v->tam = tam;
    v->extra = 0; v->pide = 0; v->otro = 0; v->nfil = 0;
    return (tipo >= AV_LZMA && tipo <= AV_RAR3) ? 0 : AV_E_ESTADO;
}
/* SOMA_462_RAR: lo que ocupa el estado entero (la estructura y lo que lleva detras) */
static inline uint32_t arc_vdec_tam(const struct arc_vest *v) { return (uint32_t)sizeof *v + v->extra; }
static inline uint32_t arc_vdec_pide(const struct arc_vest *v) { return v->magic == AV_MAGIC ? v->pide : 0; }
static inline void arc_vdec_otro(struct arc_vest *v, uint64_t tam) { v->otro = 1; v->tam = tam; }
/* recoge los filtros anotados (como mucho max) y los quita del estado */
static inline uint32_t arc_vdec_filtros(struct arc_vest *v, struct ard_filtro *dst, uint32_t max)
{
    uint32_t k = v->nfil < max ? v->nfil : max;
    if (k > ARD_NFIL) k = ARD_NFIL;
    for (uint32_t i = 0; i < k; i++) dst[i] = v->fil[i];
    v->nfil = 0;
    return k;
}
static inline uint32_t arc_vdec_necesita(const struct arc_vest *v) { return (v->tipo == AV_BZ2 && v->magic == AV_MAGIC) ? v->u.bz.necesita : 0; }
int arc_vdec(struct arc_vest *v, uint8_t *buf, uint32_t hist, uint32_t cap, const uint8_t *in, uint32_t n, int fin,
             uint32_t *usados, uint32_t *hechos, void *trabajo, uint32_t trabajo_tam);
#endif
