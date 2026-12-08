/* SOMA_583_MEDIA_WEBM: VP9 en el reproductor aislado, con libvpx (third_party/libvpx, BSD; solo el decodificador VP9, en C
 * generico, un hilo, 8 bits). La misma interfaz que vp_vdec.c: una muestra entra, como mucho un fotograma sale. VP9 no reordena:
 * el fotograma que sale es el de la muestra que acaba de entrar (los fotogramas ocultos no salen). */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "vp_abi.h"
#include "vpx/vpx_decoder.h"
#include "vpx/vp8dx.h"

static vpx_codec_ctx_t v9; static int v9_on; static uint32_t v9_w, v9_h;

void v9_close(void) { if (v9_on) { vpx_codec_destroy(&v9); v9_on = 0; } }
int v9_open(uint32_t w, uint32_t h)
{
    v9_close();
    if (w < 16 || h < 16 || w > VP_MAX_W || h > VP_MAX_H) return 0;
    vpx_codec_dec_cfg_t cfg; memset(&cfg, 0, sizeof cfg); cfg.threads = 1; cfg.w = w; cfg.h = h;
    if (vpx_codec_dec_init(&v9, vpx_codec_vp9_dx(), &cfg, 0) != VPX_CODEC_OK) return 0;
    v9_on = 1; v9_w = w; v9_h = h;
    return 1;
}
void v9_reset(void) { if (v9_on) { uint32_t w = v9_w, h = v9_h; v9_close(); (void)v9_open(w, h); } }
int v9_decode(const uint8_t *s, uint32_t n, uint32_t ts, uint32_t *dst, uint32_t dstride, int *got, uint32_t *out_ts, uint32_t *ow, uint32_t *oh)
{
    *got = 0;
    if (!v9_on || !n) return n ? 0 : 1;
    if (vpx_codec_decode(&v9, s, n, 0, 0) != VPX_CODEC_OK) return 0;
    vpx_codec_iter_t it = 0; vpx_image_t *img = vpx_codec_get_frame(&v9, &it);
    if (!img) return 1;
    if (img->fmt != VPX_IMG_FMT_I420) return 0;                         /* 4:2:2, 4:4:4 o 10 bits: no */
    uint32_t w = img->d_w, h = img->d_h;
    if (w > v9_w) w = v9_w;
    if (h > v9_h) h = v9_h;
    *got = 1; *out_ts = ts; *ow = w; *oh = h;
    if (dst && w && h && w <= dstride)
        vp_yuv_a_xrgb(img->planes[0], (uint32_t)img->stride[0], img->planes[1], img->planes[2], (uint32_t)img->stride[1], w, h, dst, dstride);
    return 1;
}
