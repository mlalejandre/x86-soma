/* PARCHE 139: servicio aislado de descompresion (ring 3, solo exit + svc_next). Lo usa el kernel desde web_inflate_sbx.c:
 * cuerpos HTTP con Content-Encoding gzip/deflate y flujos FlateDecode de los PDF. Un inflate malicioso (bomba de descompresion,
 * tablas Huffman corruptas...) solo puede matar este proceso o agotar SU monton. */
#include "sbxrt.h"
#include "../apps/web_inflate.h"
#include "../apps/zstd_dec.h"   /* SOMA_438_WIKIPEDIA */
#include "../apps/lzma_dec.h"   /* SOMA_453_SRCFS_LZMA */
#include "../apps/arc_inflate.h" /* SOMA_460_COMPRESOR */
#include "../apps/arc_vdec.h"    /* SOMA_461_FORMATOS */

uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }

int sbx_main(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    if (in->op == SBX_ZSTD_DECODE) {                                   /* SOMA_438_WIKIPEDIA: un cluster de una ZIM */
        uint32_t max_out = (uint32_t)in->arg[0];
        if (max_out < 1 || max_out > (64u << 20)) { out->status = -1; return 0; }
        uint8_t *o = (uint8_t *)kmalloc(max_out);
        if (!o) { out->status = -2; return 0; }
        int64_t r = zstd_descomprime(data, in->len, o, max_out);
        out->val[0] = (int32_t)r; out->status = 0;
        if (r > 0) { out->data_va = (uint64_t)(uintptr_t)o; out->data_len = (uint64_t)r; }
        return 0;
    }
    if (in->op == SBX_ARC_VDEC) {                                      /* SOMA_461_FORMATOS: un trozo de xz, 7z, bzip2 o zstd */
        uint32_t es = (uint32_t)sizeof(struct arc_vest), hist = (uint32_t)in->arg[0], n = (uint32_t)in->arg[1], cap = (uint32_t)in->arg[2];
        if (in->len < es) { out->status = -1; return 0; }
        uint32_t extra = ((const struct arc_vest *)(const void *)data)->extra;    /* SOMA_462_RAR: el monton de PPMd va detras */
        if (extra > AV_EXTRA_MAX) { out->status = -1; return 0; }
        es += extra;
        if (in->arg[0] < 0 || in->arg[1] < 0 || in->arg[2] < 0 || hist > cap || cap > (120u << 20) || (uint64_t)es + hist + n != in->len) { out->status = -1; return 0; }
        uint8_t *o = (uint8_t *)kmalloc(es + cap + 16);
        void *t = kmalloc(AV_TRABAJO);
        if (!o || !t) { out->status = -2; return 0; }
        struct arc_vest *v = (struct arc_vest *)(void *)o;            /* el estado se copia y lo sanea el descompresor */
        memcpy(v, data, es);
        uint8_t *buf = o + es;
        memcpy(buf, data + es, hist);
        uint32_t u = 0, h = 0;
        int r = arc_vdec(v, buf, hist, cap, data + es + hist, n, in->arg[3] != 0, &u, &h, t, AV_TRABAJO);
        if (h > cap - hist) h = 0;
        memmove(buf, buf + hist, h);                                   /* estado + lo nuevo, seguidos */
        out->val[0] = r; out->val[1] = (int32_t)u; out->val[2] = (int32_t)h; out->status = 0;
        out->data_va = (uint64_t)(uintptr_t)o; out->data_len = (uint64_t)es + h;
        return 0;
    }
    if (in->op == SBX_ARC_INFLA) {                                     /* SOMA_460_COMPRESOR: un trozo de una entrada de un ZIP/gzip */
        uint32_t es = (uint32_t)sizeof(struct ainf_est), cap = (uint32_t)in->arg[0];
        if (in->len < es || cap > (8u << 20)) { out->status = -1; return 0; }
        struct ainf *z = (struct ainf *)kmalloc(sizeof *z);
        uint8_t *o = (uint8_t *)kmalloc(es + cap + 1);
        if (!z || !o) { out->status = -2; return 0; }
        memcpy(&z->e, data, es);                                      /* el estado lo sanea ainf_paso */
        uint32_t u = 0, h = 0;
        int r = ainf_paso(z, data + es, in->len - es, in->arg[1] != 0, o + es, cap, &u, &h);
        memcpy(o, &z->e, es);
        out->val[0] = r; out->val[1] = (int32_t)u; out->val[2] = (int32_t)h; out->status = 0;
        out->data_va = (uint64_t)(uintptr_t)o; out->data_len = (uint64_t)es + h;
        return 0;
    }
    if (in->op == SBX_LZMA_DECODE) {                                   /* SOMA_453_SRCFS_LZMA: un bloque de las fuentes del sistema */
        uint32_t tam = (uint32_t)in->arg[0], props = (uint32_t)in->arg[1];
        if (tam < 1 || tam > (64u << 20)) { out->status = -1; return 0; }
        uint8_t *o = (uint8_t *)kmalloc(tam); void *w = kmalloc(LZMA_TRABAJO);
        if (!o || !w) { out->status = -2; return 0; }
        int64_t r = lzma_descomprime(data, in->len, props, o, tam, w, LZMA_TRABAJO);
        kfree(w);
        out->val[0] = (int32_t)r; out->status = 0;
        if (r == (int64_t)tam) { out->data_va = (uint64_t)(uintptr_t)o; out->data_len = (uint64_t)r; }
        return 0;
    }
    if (in->op != SBX_ZLIB_INFLATE) { out->status = -1; return 0; }
    struct wb o; memset(&o, 0, sizeof o);
    uint32_t max_out = (uint32_t)in->arg[1];
    int r = wz_inflate(data, in->len, in->arg[0], &o, max_out);
    out->val[0] = r; out->val[1] = o.err;
    out->status = 0;
    if (o.p && o.len) { out->data_va = (uint64_t)(uintptr_t)o.p; out->data_len = o.len; }
    return 0;
}
