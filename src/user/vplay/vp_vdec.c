/* SOMA_252_VIDEO_NATIVO: los dos decodificadores del reproductor nativo, detras de una interfaz minima.
 *   video: H.264 con libavc (third_party/libavc, Apache 2.0), un solo hilo; rutas SSE4.2 segun la CPU (SOMA_863);
 *   audio: AAC con libxaac (third_party/libxaac, Apache 2.0), salida PCM de 16 bits.
 * El audio va aparte (vp_adec.c): los tipos basicos de las dos bibliotecas chocan.
 * Se compila igual para ring 3 (vplay.elf, con vp_libc.c) y para el anfitrion (tests/vplay_host_252.c). */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include "vp_abi.h"

#include "ih264_typedefs.h"
#include "iv.h"
#include "ivd.h"
#include "ih264d.h"
#include "ih264_defs.h"
#include "ih264_size_defs.h"
#include "ih264_error.h"
#include "ih264_trans_quant_itrans_iquant.h"
#include "ih264_inter_pred_filters.h"
#include "ih264_deblk_edge_filters.h"
#include "ih264d_structs.h"
#include "ih264d_function_selector.h"
#include "vp_simd.h"

/* SOMA_863_VIDEO_SIMD: libavc elige rutinas segun el procesador (vp_simd.h). Como el selector de libavc para x86
 * (decoder/x86/ih264d_function_selector.c, que no se copia): primero las de C y encima las de SSE4.2. Las de AVX2 de libavc NO
 * se usan: con ellas la imagen no sale igual que con las de C (tests/test_video_simd_863.py lo vio en los dos videos H.264). */
int vp_simd_forzado = -1;
int vp_nucleos_video = -1;           /* SOMA_864_VIDEO_HILOS: nucleos para decodificar (vp_simd.h; -1 = automatico) */
void ih264d_init_arch(dec_struct_t *ps_codec)
{
    int n = vp_simd_nivel();
    ps_codec->e_processor_arch = n >= VP_SIMD_SSE42 ? ARCH_X86_SSE42 : ARCH_X86_GENERIC;
}
void ih264d_init_function_ptr(dec_struct_t *ps_codec)
{
    ih264d_init_function_ptr_generic(ps_codec);
#if VP_SIMD_X86
    switch (ps_codec->e_processor_arch) {
    case ARCH_X86_SSE42: ih264d_init_function_ptr_ssse3(ps_codec); ih264d_init_function_ptr_sse42(ps_codec); break;
    default: break;
    }
#endif
}

/* ------------------------------------------------------------------ memoria alineada para libavc */
static void *vp_aalloc(void *ctx, WORD32 align, WORD32 size)
{
    (void)ctx;
    if (align < 16) align = 16;
    if (size <= 0) return 0;
    uint8_t *raw = (uint8_t *)malloc((size_t)size + (size_t)align + sizeof(void *));
    if (!raw) return 0;
    uintptr_t a = ((uintptr_t)raw + sizeof(void *) + (uintptr_t)align - 1) & ~((uintptr_t)align - 1);
    ((void **)a)[-1] = raw;
    return (void *)a;
}
static void vp_afree(void *ctx, void *p) { (void)ctx; if (p) free(((void **)p)[-1]); }

/* ------------------------------------------------------------------ video */
static iv_obj_t *vd;
static uint8_t *vd_bs; static uint32_t vd_bs_cap;            /* muestra convertida a Annex B */
static uint8_t *vd_out[3]; static uint32_t vd_out_sz[3];
static uint32_t vd_nal_len, vd_w, vd_h;
static uint8_t vd_hdr[1024]; static uint32_t vd_hdr_n, vd_hdr_len;      /* vd_hdr_n != 0: hay que mandar SPS/PPS con la siguiente muestra */

static int vd_ctl_params(int header_only)
{
    ih264d_ctl_set_config_ip_t ip; ih264d_ctl_set_config_op_t op;
    memset(&ip, 0, sizeof ip); memset(&op, 0, sizeof op);
    ip.s_ivd_ctl_set_config_ip_t.u4_disp_wd = 0;
    ip.s_ivd_ctl_set_config_ip_t.e_frm_skip_mode = IVD_SKIP_NONE;
    ip.s_ivd_ctl_set_config_ip_t.e_frm_out_mode = IVD_DISPLAY_FRAME_OUT;
    ip.s_ivd_ctl_set_config_ip_t.e_vid_dec_mode = header_only ? IVD_DECODE_HEADER : IVD_DECODE_FRAME;
    ip.s_ivd_ctl_set_config_ip_t.e_cmd = IVD_CMD_VIDEO_CTL;
    ip.s_ivd_ctl_set_config_ip_t.e_sub_cmd = IVD_CMD_CTL_SETPARAMS;
    ip.s_ivd_ctl_set_config_ip_t.u4_size = sizeof ip;
    op.s_ivd_ctl_set_config_op_t.u4_size = sizeof op;
    return ih264d_api_function(vd, &ip, &op) == IV_SUCCESS;
}
static int vd_call(const uint8_t *bs, uint32_t n, uint32_t ts, ih264d_video_decode_op_t *op)
{
    ih264d_video_decode_ip_t ip;
    memset(&ip, 0, sizeof ip); memset(op, 0, sizeof *op);
    ip.s_ivd_video_decode_ip_t.e_cmd = IVD_CMD_VIDEO_DECODE;
    ip.s_ivd_video_decode_ip_t.u4_ts = ts;
    ip.s_ivd_video_decode_ip_t.pv_stream_buffer = (void *)bs;
    ip.s_ivd_video_decode_ip_t.u4_num_Bytes = n;
    ip.s_ivd_video_decode_ip_t.u4_size = sizeof ip;
    ip.s_ivd_video_decode_ip_t.s_out_buffer.u4_num_bufs = 3;
    for (int i = 0; i < 3; ++i) { ip.s_ivd_video_decode_ip_t.s_out_buffer.pu1_bufs[i] = vd_out[i]; ip.s_ivd_video_decode_ip_t.s_out_buffer.u4_min_out_buf_size[i] = vd_out_sz[i]; }
    op->s_ivd_video_decode_op_t.u4_size = sizeof *op;
    return ih264d_api_function(vd, &ip, op) == IV_SUCCESS;
}

void vd_close(void)
{
    if (vd) {
        ih264d_delete_ip_t ip; ih264d_delete_op_t op;
        memset(&ip, 0, sizeof ip); memset(&op, 0, sizeof op);
        ip.s_ivd_delete_ip_t.e_cmd = IVD_CMD_DELETE; ip.s_ivd_delete_ip_t.u4_size = sizeof ip; op.s_ivd_delete_op_t.u4_size = sizeof op;
        ih264d_api_function(vd, &ip, &op);
        vd = 0;
    }
    free(vd_bs); vd_bs = 0; vd_bs_cap = 0;
    for (int i = 0; i < 3; ++i) { free(vd_out[i]); vd_out[i] = 0; }
}

int vd_open(const uint8_t *hdr_annexb, uint32_t hdr_n, uint32_t nal_len, uint32_t w, uint32_t h)
{
    vd_close();
    if (w < 16 || h < 16 || w > VP_MAX_W || h > VP_MAX_H || hdr_n > sizeof vd_hdr) return 0;
    ih264d_create_ip_t cip; ih264d_create_op_t cop;
    memset(&cip, 0, sizeof cip); memset(&cop, 0, sizeof cop);
    cip.s_ivd_create_ip_t.e_cmd = IVD_CMD_CREATE;
    cip.s_ivd_create_ip_t.u4_share_disp_buf = 0;
    cip.s_ivd_create_ip_t.e_output_format = IV_YUV_420P;
    cip.s_ivd_create_ip_t.pf_aligned_alloc = vp_aalloc;
    cip.s_ivd_create_ip_t.pf_aligned_free = vp_afree;
    cip.s_ivd_create_ip_t.u4_size = sizeof cip;
    cop.s_ivd_create_op_t.u4_size = sizeof cop;
    if (ih264d_api_function(0, &cip, &cop) != IV_SUCCESS) return 0;
    vd = (iv_obj_t *)cop.s_ivd_create_op_t.pv_handle;
    vd->pv_fxns = (void *)ih264d_api_function; vd->u4_size = sizeof(iv_obj_t);
    {
        ih264d_ctl_set_num_cores_ip_t ip; ih264d_ctl_set_num_cores_op_t op;
        memset(&ip, 0, sizeof ip); memset(&op, 0, sizeof op);
        ip.e_cmd = IVD_CMD_VIDEO_CTL; ip.e_sub_cmd = (IVD_CONTROL_API_COMMAND_TYPE_T)IH264D_CMD_CTL_SET_NUM_CORES; ip.u4_num_cores = (UWORD32)vp_nucleos_h264();
        ip.u4_size = sizeof ip; op.u4_size = sizeof op;
        ih264d_api_function(vd, &ip, &op);
    }
    /* salidas: planos Y, U, V con margen (el decodificador copia ahi el fotograma que toca mostrar) */
    uint32_t aw = (w + 63u) & ~63u, ah = (h + 63u) & ~63u;
    vd_out_sz[0] = aw * ah + 4096; vd_out_sz[1] = vd_out_sz[2] = aw * ah / 4 + 4096;
    for (int i = 0; i < 3; ++i) { vd_out[i] = (uint8_t *)malloc(vd_out_sz[i]); if (!vd_out[i]) { vd_close(); return 0; } }
    vd_bs_cap = 256u * 1024u; vd_bs = (uint8_t *)malloc(vd_bs_cap);
    if (!vd_bs) { vd_close(); return 0; }
    vd_nal_len = nal_len; vd_w = w; vd_h = h;
    memcpy(vd_hdr, hdr_annexb, hdr_n); vd_hdr_n = vd_hdr_len = hdr_n;
    if (!vd_ctl_params(0)) { vd_close(); return 0; }
    return 1;
}

/* Tras un salto: el decodificador olvida sus referencias; la siguiente muestra debe ser clave. */
void vd_reset(void)
{
    if (!vd) return;
    ivd_ctl_reset_ip_t ip; ivd_ctl_reset_op_t op;
    memset(&ip, 0, sizeof ip); memset(&op, 0, sizeof op);
    ip.e_cmd = IVD_CMD_VIDEO_CTL; ip.e_sub_cmd = IVD_CMD_CTL_RESET; ip.u4_size = sizeof ip; op.u4_size = sizeof op;
    ih264d_api_function(vd, &ip, &op);
    {
        ih264d_ctl_set_num_cores_ip_t cip; ih264d_ctl_set_num_cores_op_t cop;
        memset(&cip, 0, sizeof cip); memset(&cop, 0, sizeof cop);
        cip.e_cmd = IVD_CMD_VIDEO_CTL; cip.e_sub_cmd = (IVD_CONTROL_API_COMMAND_TYPE_T)IH264D_CMD_CTL_SET_NUM_CORES; cip.u4_num_cores = (UWORD32)vp_nucleos_h264();
        cip.u4_size = sizeof cip; cop.u4_size = sizeof cop;
        ih264d_api_function(vd, &cip, &cop);
    }
    vd_ctl_params(0);
    vd_hdr_n = vd_hdr_len;                                       /* el reinicio tambien olvida SPS y PPS */
}

/* SOMA_863_VIDEO_SIMD: la conversion a XRGB se llevaba casi la mitad del tiempo de reproducir un 720p una vez decodificado con
 * SSE4.2 (el compilador no la vectoriza). Las mismas cuentas en enteros de 32 bits, 8 pixeles por vuelta con AVX2 y 4 con SSE4.1:
 * el mismo resultado, bit a bit, que el bucle de C (tests/test_video_simd_863.py). Cada funcion lleva su juego de instrucciones
 * (atributo target): el resto del archivo sigue en SSE2. */
#if VP_SIMD_X86
#include <immintrin.h>
__attribute__((target("avx2"))) static uint32_t fila_avx2(const uint8_t *py, const uint8_t *pu, const uint8_t *pv, uint32_t *d, uint32_t w)
{
    const __m256i k16 = _mm256_set1_epi32(16), k128 = _mm256_set1_epi32(128), k255 = _mm256_set1_epi32(255), k0 = _mm256_setzero_si256();
    const __m256i c298 = _mm256_set1_epi32(298), c409 = _mm256_set1_epi32(409), c100 = _mm256_set1_epi32(100), c208 = _mm256_set1_epi32(208), c516 = _mm256_set1_epi32(516);
    const __m256i dup = _mm256_setr_epi32(0, 0, 1, 1, 2, 2, 3, 3);
    uint32_t i = 0;
    for (; i + 8 <= w; i += 8) {
        int64_t y8; int32_t u4, v4;
        memcpy(&y8, py + i, 8); memcpy(&u4, pu + (i >> 1), 4); memcpy(&v4, pv + (i >> 1), 4);
        __m256i c = _mm256_sub_epi32(_mm256_cvtepu8_epi32(_mm_cvtsi64_si128(y8)), k16);
        __m256i dd = _mm256_sub_epi32(_mm256_permutevar8x32_epi32(_mm256_cvtepu8_epi32(_mm_cvtsi32_si128(u4)), dup), k128);
        __m256i e = _mm256_sub_epi32(_mm256_permutevar8x32_epi32(_mm256_cvtepu8_epi32(_mm_cvtsi32_si128(v4)), dup), k128);
        __m256i yy = _mm256_add_epi32(_mm256_mullo_epi32(c, c298), k128);
        __m256i r = _mm256_srai_epi32(_mm256_add_epi32(yy, _mm256_mullo_epi32(e, c409)), 8);
        __m256i g = _mm256_srai_epi32(_mm256_sub_epi32(_mm256_sub_epi32(yy, _mm256_mullo_epi32(dd, c100)), _mm256_mullo_epi32(e, c208)), 8);
        __m256i b = _mm256_srai_epi32(_mm256_add_epi32(yy, _mm256_mullo_epi32(dd, c516)), 8);
        r = _mm256_max_epi32(_mm256_min_epi32(r, k255), k0); g = _mm256_max_epi32(_mm256_min_epi32(g, k255), k0); b = _mm256_max_epi32(_mm256_min_epi32(b, k255), k0);
        _mm256_storeu_si256((__m256i *)(d + i), _mm256_or_si256(_mm256_or_si256(_mm256_slli_epi32(r, 16), _mm256_slli_epi32(g, 8)), b));
    }
    return i;
}
__attribute__((target("sse4.2"))) static uint32_t fila_sse41(const uint8_t *py, const uint8_t *pu, const uint8_t *pv, uint32_t *d, uint32_t w)
{
    const __m128i k16 = _mm_set1_epi32(16), k128 = _mm_set1_epi32(128), k255 = _mm_set1_epi32(255), k0 = _mm_setzero_si128();
    const __m128i c298 = _mm_set1_epi32(298), c409 = _mm_set1_epi32(409), c100 = _mm_set1_epi32(100), c208 = _mm_set1_epi32(208), c516 = _mm_set1_epi32(516);
    uint32_t i = 0;
    for (; i + 4 <= w; i += 4) {
        int32_t y4; uint16_t u2, v2;
        memcpy(&y4, py + i, 4); memcpy(&u2, pu + (i >> 1), 2); memcpy(&v2, pv + (i >> 1), 2);
        __m128i c = _mm_sub_epi32(_mm_cvtepu8_epi32(_mm_cvtsi32_si128(y4)), k16);
        __m128i dd = _mm_sub_epi32(_mm_shuffle_epi32(_mm_cvtepu8_epi32(_mm_cvtsi32_si128(u2)), _MM_SHUFFLE(1, 1, 0, 0)), k128);
        __m128i e = _mm_sub_epi32(_mm_shuffle_epi32(_mm_cvtepu8_epi32(_mm_cvtsi32_si128(v2)), _MM_SHUFFLE(1, 1, 0, 0)), k128);
        __m128i yy = _mm_add_epi32(_mm_mullo_epi32(c, c298), k128);
        __m128i r = _mm_srai_epi32(_mm_add_epi32(yy, _mm_mullo_epi32(e, c409)), 8);
        __m128i g = _mm_srai_epi32(_mm_sub_epi32(_mm_sub_epi32(yy, _mm_mullo_epi32(dd, c100)), _mm_mullo_epi32(e, c208)), 8);
        __m128i b = _mm_srai_epi32(_mm_add_epi32(yy, _mm_mullo_epi32(dd, c516)), 8);
        r = _mm_max_epi32(_mm_min_epi32(r, k255), k0); g = _mm_max_epi32(_mm_min_epi32(g, k255), k0); b = _mm_max_epi32(_mm_min_epi32(b, k255), k0);
        _mm_storeu_si128((__m128i *)(d + i), _mm_or_si128(_mm_or_si128(_mm_slli_epi32(r, 16), _mm_slli_epi32(g, 8)), b));
    }
    return i;
}
#endif

int vp_crudo;                                                    /* SOMA_1625_VIDEO_GRAFICA */
/* YUV 4:2:0 (BT.601, rango de video) -> XRGB, con enteros */
void vp_yuv_a_xrgb(const uint8_t *y, uint32_t ys, const uint8_t *u, const uint8_t *v, uint32_t cs, uint32_t w, uint32_t h, uint32_t *dst, uint32_t dstride)
{
    static int nivel = -1;                                       /* SOMA_863: se pregunta a la CPU una vez */
    if (vp_crudo) {                                              /* SOMA_1625_VIDEO_GRAFICA: los planos seguidos, sin relleno */
        uint8_t *d = (uint8_t *)dst; const uint32_t cw = (w + 1u) / 2u, ch = (h + 1u) / 2u;
        for (uint32_t j = 0; j < h; ++j, d += w) memcpy(d, y + (size_t)j * ys, w);
        for (uint32_t j = 0; j < ch; ++j, d += cw) memcpy(d, u + (size_t)j * cs, cw);
        for (uint32_t j = 0; j < ch; ++j, d += cw) memcpy(d, v + (size_t)j * cs, cw);
        return;
    }
    if (nivel < 0) nivel = vp_simd_nivel();
    for (uint32_t j = 0; j < h; ++j) {
        const uint8_t *py = y + (size_t)j * ys, *pu = u + (size_t)(j >> 1) * cs, *pv = v + (size_t)(j >> 1) * cs;
        uint32_t *d = dst + (size_t)j * dstride;
        uint32_t i0 = 0;
#if VP_SIMD_X86
        if (nivel >= VP_SIMD_AVX2) i0 = fila_avx2(py, pu, pv, d, w);
        else if (nivel >= VP_SIMD_SSE42) i0 = fila_sse41(py, pu, pv, d, w);
#endif
        for (uint32_t i = i0; i < w; ++i) {
            int c = (int)py[i] - 16, dd = (int)pu[i >> 1] - 128, e = (int)pv[i >> 1] - 128;
            int yy = 298 * c + 128;
            int r = (yy + 409 * e) >> 8, g = (yy - 100 * dd - 208 * e) >> 8, b = (yy + 516 * dd) >> 8;
            if (r < 0) r = 0; else if (r > 255) r = 255;
            if (g < 0) g = 0; else if (g > 255) g = 255;
            if (b < 0) b = 0; else if (b > 255) b = 255;
            d[i] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
        }
    }
}

/* Decodifica una muestra del MP4 (NAL con longitud delante; n == 0 = vaciar lo que quede dentro al final).
 * ts viaja con el fotograma: cuando sale uno (*got = 1), *out_ts es el ts de la muestra a la que pertenece.
 * Si dst != 0 el fotograma se convierte a XRGB (dstride pixeles por fila). 0 = error del flujo (se puede seguir). */
int vd_decode(const uint8_t *s, uint32_t n, uint32_t ts, uint32_t *dst, uint32_t dstride, int *got, uint32_t *out_ts, uint32_t *ow, uint32_t *oh)
{
    *got = 0;
    if (!vd) return 0;
    uint32_t o = 0;
    if (vd_hdr_n) { memcpy(vd_bs, vd_hdr, vd_hdr_n); o = vd_hdr_n; }          /* SPS y PPS delante de la primera muestra */
    if (n) {
        uint32_t p = 0;
        if ((uint64_t)n + n / 2 + o + 64 > vd_bs_cap) {
            uint32_t nc = n + n / 2 + o + 4096; uint8_t *nb = (uint8_t *)malloc(nc);
            if (!nb) return 0;
            free(vd_bs); vd_bs = nb; vd_bs_cap = nc;
            if (vd_hdr_n) memcpy(vd_bs, vd_hdr, vd_hdr_n);
        }
        while (p + vd_nal_len <= n) {
            uint32_t l = 0; for (uint32_t k = 0; k < vd_nal_len; ++k) l = (l << 8) | s[p + k];
            p += vd_nal_len;
            if (l > n - p) break;                                             /* muestra truncada o corrupta */
            if (o + 4 + l > vd_bs_cap) break;
            vd_bs[o++] = 0; vd_bs[o++] = 0; vd_bs[o++] = 0; vd_bs[o++] = 1;
            memcpy(vd_bs + o, s + p, l); o += l; p += l;
        }
        if (o == 0) return 0;
    } else {
        ivd_ctl_flush_ip_t ip; ivd_ctl_flush_op_t op;
        memset(&ip, 0, sizeof ip); memset(&op, 0, sizeof op);
        ip.e_cmd = IVD_CMD_VIDEO_CTL; ip.e_sub_cmd = IVD_CMD_CTL_FLUSH; ip.u4_size = sizeof ip; op.u4_size = sizeof op;
        ih264d_api_function(vd, &ip, &op);
        o = 0;
    }
    vd_hdr_n = 0;
    ih264d_video_decode_op_t op;
    uint32_t done = 0; int ok = 1, guard = 0;
    do {                                                                       /* una llamada consume un NAL o un fotograma */
        int r = vd_call(vd_bs + done, o - done, ts, &op);
        uint32_t used = op.s_ivd_video_decode_op_t.u4_num_bytes_consumed;
        if (op.s_ivd_video_decode_op_t.u4_output_present && !*got) {
            *got = 1; *out_ts = op.s_ivd_video_decode_op_t.u4_ts;
            iv_yuv_buf_t *f = &op.s_ivd_video_decode_op_t.s_disp_frm_buf;
            uint32_t w = f->u4_y_wd, h = f->u4_y_ht;
            if (w > vd_w) w = vd_w;
            if (h > vd_h) h = vd_h;
            *ow = w; *oh = h;
            if (dst && w && h && w <= dstride) vp_yuv_a_xrgb((const uint8_t *)f->pv_y_buf, f->u4_y_strd, (const uint8_t *)f->pv_u_buf, (const uint8_t *)f->pv_v_buf, f->u4_u_strd, w, h, dst, dstride);
        }
        if (!r) { ok = 0; if (!used) break; }
        if (!n) break;
        done += used ? used : (o - done);
    } while (done < o && ++guard < 64);
    return ok;
}
