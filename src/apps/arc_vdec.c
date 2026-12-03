/* SOMA_461_FORMATOS: ver arc_vdec.h */
#include "arc_vdec.h"

int arc_vdec(struct arc_vest *v, uint8_t *buf, uint32_t hist, uint32_t cap, const uint8_t *in, uint32_t n, int fin,
             uint32_t *usados, uint32_t *hechos, void *trabajo, uint32_t trabajo_tam)
{
    *usados = 0; *hechos = 0;
    if (v->magic == AV_NUEVO) {                                     /* la primera llamada: se prepara */
        int r0 = AV_E_ESTADO;
        if (v->tipo == AV_LZMA || v->tipo == AV_LZMA2) r0 = alz_ini(&v->u.lz, v->tipo == AV_LZMA ? ALZ_LZMA : ALZ_LZMA2, v->props, v->dic, v->tipo == AV_LZMA ? v->tam : ALZ_TAM_NO) ? AV_E_DATOS : 0;
        else if (v->tipo == AV_BZ2) { abz_ini(&v->u.bz); r0 = 0; }
        else if (v->tipo == AV_ZSTD) { zstd_est_ini(&v->u.zs); r0 = 0; }
        else if (v->tipo == AV_RAR5) r0 = ard5_ini(&v->u.r5, v->dic, (int)(v->props & 1), v->tam) ? AV_E_DATOS : 0;
        else if (v->tipo == AV_RAR3) r0 = ard3_ini(&v->u.r3, v->dic, v->tam) ? AV_E_DATOS : 0;
        if (r0) return r0;
        v->magic = AV_MAGIC;
    }
    if (v->magic != AV_MAGIC || hist > cap || v->extra > AV_EXTRA_MAX || v->nfil > ARD_NFIL) return AV_E_ESTADO;
    v->pide = 0;
    int r;
    switch (v->tipo) {
    case AV_LZMA: case AV_LZMA2:
        if (v->u.lz.modo != (v->tipo == AV_LZMA ? (uint32_t)ALZ_LZMA : (uint32_t)ALZ_LZMA2)) return AV_E_ESTADO;
        r = alz_paso(&v->u.lz, buf, hist, cap, in, n, fin, usados, hechos);
        return r == ALZ_SIGUE ? AV_SIGUE : r == ALZ_FIN ? AV_FIN : r == ALZ_E_CORTO ? AV_E_CORTO : r == ALZ_E_ESTADO ? AV_E_ESTADO : AV_E_DATOS;
    case AV_BZ2:
        r = abz_paso(&v->u.bz, in, n, fin, buf + hist, cap - hist, trabajo, trabajo_tam, usados, hechos);
        return r == ABZ_SIGUE ? AV_SIGUE : r == ABZ_FIN ? AV_FIN : r == ABZ_E_CORTO ? AV_E_CORTO : r == ABZ_E_ESTADO ? AV_E_ESTADO : r == ABZ_E_CRC ? AV_E_CRC : AV_E_DATOS;
    case AV_ZSTD:
        r = zstd_bloques(&v->u.zs, buf, hist, cap, in, n, usados, hechos, trabajo, trabajo_tam);
        if (r == 0 && fin && !*usados && !*hechos) return AV_E_CORTO;
        return r == 1 ? AV_FIN : r == 0 ? AV_SIGUE : AV_E_DATOS;
    case AV_RAR5: case AV_RAR3:                                    /* SOMA_462_RAR */
        if (v->otro) {
            if (v->tipo == AV_RAR5) ard5_archivo(&v->u.r5, v->tam); else ard3_archivo(&v->u.r3, v->tam);
            v->otro = 0;
        }
        if (v->tipo == AV_RAR5) r = ard5_paso(&v->u.r5, buf, hist, cap, in, n, fin, usados, hechos, v->fil, &v->nfil);
        else r = ard3_paso(&v->u.r3, v->extra ? (uint8_t *)(v + 1) : 0, v->extra, &v->pide, buf, hist, cap, in, n, fin, usados, hechos, v->fil, &v->nfil);
        return r == ARD_SIGUE ? AV_SIGUE : r == ARD_FIN ? AV_FIN : r == ARD_E_CORTO ? AV_E_CORTO : r == ARD_E_ESTADO ? AV_E_ESTADO : AV_E_DATOS;
    default: return AV_E_ESTADO;
    }
}
