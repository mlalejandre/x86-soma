/* SOMA_582_MEDIA_HEVC: H.265 (HEVC) en el reproductor aislado, con libhevc (third_party/libhevc, Apache 2.0; el decodificador por
 * software de Android, de los mismos autores que libavc). La misma interfaz que vp_vdec.c (H.264) y la misma forma de usarlo: un
 * varios hilos (SOMA_864: el principal y hasta dos en los nucleos libres), rutas SSE4.2 segun la CPU (SOMA_863), salida YUV 4:2:0 de 8 bits que se pasa a XRGB. Va en su propio archivo: iv.h e ivd.h de las dos
 * bibliotecas se llaman igual. */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include "vp_abi.h"

#include "ihevc_typedefs.h"
#include "iv.h"
#include "ivd.h"
#include "ihevcd_cxa.h"
#include "ihevc_defs.h"
#include "ihevc_debug.h"
#include "ihevc_structs.h"
#include "ihevc_macros.h"
#include "ihevc_platform_macros.h"
#include "ihevc_cabac_tables.h"
#include "ihevc_disp_mgr.h"
#include "ihevc_buf_mgr.h"
#include "ihevc_dpb_mgr.h"
#include "ihevc_error.h"
#include "ihevcd_defs.h"
#include "ihevcd_function_selector.h"
#include "ihevcd_structs.h"
#include "vp_simd.h"

/* SOMA_863_VIDEO_SIMD: libhevc elige rutinas segun el procesador (vp_simd.h), como su selector para x86
 * (decoder/x86/ihevcd_function_selector.c, que no se copia). Se compila con DISABLE_AVX2 (libhevc no trae AVX2 para el
 * decodificador): con AVX2, las de SSE4.2. */
void ihevcd_init_arch(void *pv_codec)
{
    codec_t *c = (codec_t *)pv_codec;
    int n = vp_simd_nivel();
    c->e_processor_arch = n >= VP_SIMD_SSE42 ? ARCH_X86_SSE42 : ARCH_X86_GENERIC;
}
void ihevcd_init_function_ptr(void *pv_codec)
{
    codec_t *c = (codec_t *)pv_codec;
    ihevcd_init_function_ptr_generic(&c->s_func_selector);
#if VP_SIMD_X86
    if (c->e_processor_arch == ARCH_X86_SSE42) ihevcd_init_function_ptr_sse42(&c->s_func_selector);
#endif
}

static int hd_n = 1;                                          /* SOMA_864_VIDEO_HILOS: nucleos de este video (vp_nucleos_hevc al abrirlo) */
static void *vp_aalloc(void *ctx, WORD32 align, WORD32 size)
{
    (void)ctx;
    if (align < 16) align = 16;
    if (size <= 0) return 0;
    uint8_t *raw = (uint8_t *)malloc((size_t)size + (size_t)align + sizeof(void *));
    if (raw && hd_n > 1) vp_toca(raw, (size_t)size + (size_t)align + sizeof(void *));   /* SOMA_864_VIDEO_HILOS */
    if (!raw) return 0;
    uintptr_t a = ((uintptr_t)raw + sizeof(void *) + (uintptr_t)align - 1) & ~((uintptr_t)align - 1);
    ((void **)a)[-1] = raw;
    return (void *)a;
}
static void vp_afree(void *ctx, void *p) { (void)ctx; if (p) free(((void **)p)[-1]); }

/* ------------------------------------------------------------------ video */
static iv_obj_t *vd;
static uint8_t *hd_bs; static uint32_t hd_bs_cap;            /* muestra convertida a Annex B */
static uint8_t *hd_out[3]; static uint32_t hd_out_sz[3];
static uint32_t hd_nal_len, hd_w, hd_h;
static uint8_t hd_hdr[4096]; static uint32_t hd_hdr_n, hd_hdr_len;      /* hd_hdr_n != 0: hay que mandar SPS/PPS con la siguiente muestra */

static int hd_ctl_params(int header_only)
{
    ihevcd_cxa_ctl_set_config_ip_t ip; ihevcd_cxa_ctl_set_config_op_t op;
    memset(&ip, 0, sizeof ip); memset(&op, 0, sizeof op);
    ip.s_ivd_ctl_set_config_ip_t.u4_disp_wd = 0;
    ip.s_ivd_ctl_set_config_ip_t.e_frm_skip_mode = IVD_SKIP_NONE;
    ip.s_ivd_ctl_set_config_ip_t.e_frm_out_mode = IVD_DISPLAY_FRAME_OUT;
    ip.s_ivd_ctl_set_config_ip_t.e_vid_dec_mode = header_only ? IVD_DECODE_HEADER : IVD_DECODE_FRAME;
    ip.s_ivd_ctl_set_config_ip_t.e_cmd = IVD_CMD_VIDEO_CTL;
    ip.s_ivd_ctl_set_config_ip_t.e_sub_cmd = IVD_CMD_CTL_SETPARAMS;
    ip.s_ivd_ctl_set_config_ip_t.u4_size = sizeof ip;
    op.s_ivd_ctl_set_config_op_t.u4_size = sizeof op;
    return ihevcd_cxa_api_function(vd, &ip, &op) == IV_SUCCESS;
}
static int hd_call(const uint8_t *bs, uint32_t n, uint32_t ts, ihevcd_cxa_video_decode_op_t *op)
{
    ihevcd_cxa_video_decode_ip_t ip;
    memset(&ip, 0, sizeof ip); memset(op, 0, sizeof *op);
    ip.s_ivd_video_decode_ip_t.e_cmd = IVD_CMD_VIDEO_DECODE;
    ip.s_ivd_video_decode_ip_t.u4_ts = ts;
    ip.s_ivd_video_decode_ip_t.pv_stream_buffer = (void *)bs;
    ip.s_ivd_video_decode_ip_t.u4_num_Bytes = n;
    ip.s_ivd_video_decode_ip_t.u4_size = sizeof ip;
    ip.s_ivd_video_decode_ip_t.s_out_buffer.u4_num_bufs = 3;
    for (int i = 0; i < 3; ++i) { ip.s_ivd_video_decode_ip_t.s_out_buffer.pu1_bufs[i] = hd_out[i]; ip.s_ivd_video_decode_ip_t.s_out_buffer.u4_min_out_buf_size[i] = hd_out_sz[i]; }
    op->s_ivd_video_decode_op_t.u4_size = sizeof *op;
    return ihevcd_cxa_api_function(vd, &ip, op) == IV_SUCCESS;
}

void hd_close(void)
{
    if (vd) {
        ihevcd_cxa_delete_ip_t ip; ihevcd_cxa_delete_op_t op;
        memset(&ip, 0, sizeof ip); memset(&op, 0, sizeof op);
        ip.s_ivd_delete_ip_t.e_cmd = IVD_CMD_DELETE; ip.s_ivd_delete_ip_t.u4_size = sizeof ip; op.s_ivd_delete_op_t.u4_size = sizeof op;
        ihevcd_cxa_api_function(vd, &ip, &op);
        vd = 0;
    }
    free(hd_bs); hd_bs = 0; hd_bs_cap = 0;
    for (int i = 0; i < 3; ++i) { free(hd_out[i]); hd_out[i] = 0; }
}

int hd_open(const uint8_t *hdr_annexb, uint32_t hdr_n, uint32_t nal_len, uint32_t w, uint32_t h)
{
    hd_close();
    if (w < 16 || h < 16 || w > VP_MAX_W || h > VP_MAX_H || hdr_n > sizeof hd_hdr) return 0;
    hd_n = vp_nucleos_hevc();                                 /* SOMA_864_VIDEO_HILOS: antes de reservar nada (vp_aalloc toca con hilos) */
    ihevcd_cxa_create_ip_t cip; ihevcd_cxa_create_op_t cop;
    memset(&cip, 0, sizeof cip); memset(&cop, 0, sizeof cop);
    cip.s_ivd_create_ip_t.e_cmd = IVD_CMD_CREATE;
    cip.s_ivd_create_ip_t.u4_share_disp_buf = 0;
    cip.s_ivd_create_ip_t.e_output_format = IV_YUV_420P;
    cip.s_ivd_create_ip_t.pf_aligned_alloc = vp_aalloc;
    cip.s_ivd_create_ip_t.pf_aligned_free = vp_afree;
    cip.s_ivd_create_ip_t.u4_size = sizeof cip;
    cop.s_ivd_create_op_t.u4_size = sizeof cop;
    if (ihevcd_cxa_api_function(0, &cip, &cop) != IV_SUCCESS) return 0;
    vd = (iv_obj_t *)cop.s_ivd_create_op_t.pv_handle;
    vd->pv_fxns = (void *)ihevcd_cxa_api_function; vd->u4_size = sizeof(iv_obj_t);
    {
        ihevcd_cxa_ctl_set_num_cores_ip_t ip; ihevcd_cxa_ctl_set_num_cores_op_t op;
        memset(&ip, 0, sizeof ip); memset(&op, 0, sizeof op);
        ip.e_cmd = IVD_CMD_VIDEO_CTL; ip.e_sub_cmd = (IVD_CONTROL_API_COMMAND_TYPE_T)IHEVCD_CXA_CMD_CTL_SET_NUM_CORES; ip.u4_num_cores = (UWORD32)hd_n;
        ip.u4_size = sizeof ip; op.u4_size = sizeof op;
        ihevcd_cxa_api_function(vd, &ip, &op);
    }
    /* salidas: planos Y, U, V con margen (el decodificador copia ahi el fotograma que toca mostrar) */
    uint32_t aw = (w + 63u) & ~63u, ah = (h + 63u) & ~63u;
    hd_out_sz[0] = aw * ah + 4096; hd_out_sz[1] = hd_out_sz[2] = aw * ah / 4 + 4096;
    for (int i = 0; i < 3; ++i) { hd_out[i] = (uint8_t *)malloc(hd_out_sz[i]); if (!hd_out[i]) { hd_close(); return 0; } if (hd_n > 1) vp_toca(hd_out[i], hd_out_sz[i]); }   /* SOMA_864: la conversion de formato la hacen los hilos */
    hd_bs_cap = 256u * 1024u; hd_bs = (uint8_t *)malloc(hd_bs_cap);
    if (!hd_bs) { hd_close(); return 0; }
    hd_nal_len = nal_len; hd_w = w; hd_h = h;
    memcpy(hd_hdr, hdr_annexb, hdr_n); hd_hdr_n = hd_hdr_len = hdr_n;
    if (!hd_ctl_params(0)) { hd_close(); return 0; }
    return 1;
}

/* Tras un salto: el decodificador olvida sus referencias; la siguiente muestra debe ser clave. */
void hd_reset(void)
{
    if (!vd) return;
    ivd_ctl_reset_ip_t ip; ivd_ctl_reset_op_t op;
    memset(&ip, 0, sizeof ip); memset(&op, 0, sizeof op);
    ip.e_cmd = IVD_CMD_VIDEO_CTL; ip.e_sub_cmd = IVD_CMD_CTL_RESET; ip.u4_size = sizeof ip; op.u4_size = sizeof op;
    ihevcd_cxa_api_function(vd, &ip, &op);
    {
        ihevcd_cxa_ctl_set_num_cores_ip_t cip; ihevcd_cxa_ctl_set_num_cores_op_t cop;
        memset(&cip, 0, sizeof cip); memset(&cop, 0, sizeof cop);
        cip.e_cmd = IVD_CMD_VIDEO_CTL; cip.e_sub_cmd = (IVD_CONTROL_API_COMMAND_TYPE_T)IHEVCD_CXA_CMD_CTL_SET_NUM_CORES; cip.u4_num_cores = (UWORD32)hd_n;
        cip.u4_size = sizeof cip; cop.u4_size = sizeof cop;
        ihevcd_cxa_api_function(vd, &cip, &cop);
    }
    hd_ctl_params(0);
    hd_hdr_n = hd_hdr_len;                                       /* el reinicio tambien olvida SPS y PPS */
}

/* Decodifica una muestra del MP4 (NAL con longitud delante; n == 0 = vaciar lo que quede dentro al final).
 * ts viaja con el fotograma: cuando sale uno (*got = 1), *out_ts es el ts de la muestra a la que pertenece.
 * Si dst != 0 el fotograma se convierte a XRGB (dstride pixeles por fila). 0 = error del flujo (se puede seguir). */
int hd_decode(const uint8_t *s, uint32_t n, uint32_t ts, uint32_t *dst, uint32_t dstride, int *got, uint32_t *out_ts, uint32_t *ow, uint32_t *oh)
{
    *got = 0;
    if (!vd) return 0;
    uint32_t o = 0;
    if (hd_hdr_n) { memcpy(hd_bs, hd_hdr, hd_hdr_n); o = hd_hdr_n; }          /* SPS y PPS delante de la primera muestra */
    if (n) {
        uint32_t p = 0;
        if ((uint64_t)n + n / 2 + o + 64 > hd_bs_cap) {
            uint32_t nc = n + n / 2 + o + 4096; uint8_t *nb = (uint8_t *)malloc(nc);
            if (!nb) return 0;
            free(hd_bs); hd_bs = nb; hd_bs_cap = nc;
            if (hd_hdr_n) memcpy(hd_bs, hd_hdr, hd_hdr_n);
        }
        while (p + hd_nal_len <= n) {
            uint32_t l = 0; for (uint32_t k = 0; k < hd_nal_len; ++k) l = (l << 8) | s[p + k];
            p += hd_nal_len;
            if (l > n - p) break;                                             /* muestra truncada o corrupta */
            if (o + 4 + l > hd_bs_cap) break;
            hd_bs[o++] = 0; hd_bs[o++] = 0; hd_bs[o++] = 0; hd_bs[o++] = 1;
            memcpy(hd_bs + o, s + p, l); o += l; p += l;
        }
        if (o == 0) return 0;
    } else {
        ivd_ctl_flush_ip_t ip; ivd_ctl_flush_op_t op;
        memset(&ip, 0, sizeof ip); memset(&op, 0, sizeof op);
        ip.e_cmd = IVD_CMD_VIDEO_CTL; ip.e_sub_cmd = IVD_CMD_CTL_FLUSH; ip.u4_size = sizeof ip; op.u4_size = sizeof op;
        ihevcd_cxa_api_function(vd, &ip, &op);
        o = 0;
    }
    hd_hdr_n = 0;
    ihevcd_cxa_video_decode_op_t op;
    uint32_t done = 0; int ok = 1, guard = 0;
    do {                                                                       /* una llamada consume un NAL o un fotograma */
        int r = hd_call(hd_bs + done, o - done, ts, &op);
        uint32_t used = op.s_ivd_video_decode_op_t.u4_num_bytes_consumed;
        if (op.s_ivd_video_decode_op_t.u4_output_present && !*got) {
            *got = 1; *out_ts = op.s_ivd_video_decode_op_t.u4_ts;
            iv_yuv_buf_t *f = &op.s_ivd_video_decode_op_t.s_disp_frm_buf;
            uint32_t w = f->u4_y_wd, h = f->u4_y_ht;
            if (w > hd_w) w = hd_w;
            if (h > hd_h) h = hd_h;
            *ow = w; *oh = h;
            if (dst && w && h && w <= dstride) vp_yuv_a_xrgb((const uint8_t *)f->pv_y_buf, f->u4_y_strd, (const uint8_t *)f->pv_u_buf, (const uint8_t *)f->pv_v_buf, f->u4_u_strd, w, h, dst, dstride);
        }
        if (!r) { ok = 0; if (!used) break; }
        if (!n) break;
        done += used ? used : (o - done);
    } while (done < o && ++guard < 64);
    return ok;
}
