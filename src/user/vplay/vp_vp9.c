/* SOMA_583_MEDIA_WEBM: VP9 en el reproductor aislado, con libvpx (third_party/libvpx, BSD; solo el decodificador VP9, en C
 * generico, 8 bits; SOMA_865: varios hilos; SOMA_866: SSE2, SSSE3 y AVX2 en x86_64). La misma interfaz que vp_vdec.c: una muestra entra, como mucho un fotograma sale. VP9 no reordena:
 * el fotograma que sale es el de la muestra que acaba de entrar (los fotogramas ocultos no salen). */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include "vp_abi.h"
#include "vpx/vpx_decoder.h"
#include "vpx/vp8dx.h"

#include "vpx_util/vpx_thread.h"
#include "vp9/vp9_dx_iface.h"
#include "vp9/decoder/vp9_decoder.h"
#include "vp_simd.h"

static vpx_codec_ctx_t v9; static int v9_on; static uint32_t v9_w, v9_h;

/* SOMA_866_VP9_SIMD: libvpx elige sus rutinas SSE2, SSSE3 o AVX2 al arrancar (vpx_ports/x86.h, x86_simd_caps: CPUID y XCR0) y deja
 * acotarlas con la variable VPX_SIMD_CAPS_MASK. Esta es la cota que corresponde al nivel de SOMA (vp_simd.h): forzado a C, ninguna
 * (el banco compara con el C generico); sin AVX2, hasta SSE4.1; si no, todas. Aunque la CPU no llegue a SSE4.2 (el minimo de
 * libavc y libhevc), el VP9 usa SSE2, que tiene todo x86_64. En ring 3 la lee getenv (vp_libc.c); el banco del anfitrion la pone
 * con setenv. Vale para todo el proceso: libvpx elige una vez. */
const char *vp_vpx_mascara(void)
{
#if VPX_ARCH_X86_64
    if (vp_simd_forzado == 0 || vp_simd_forzado == 1) return "0";
    if (vp_simd_nivel() < VP_SIMD_AVX2) return "0x3f";       /* HAS_MMX .. HAS_SSE4_1, sin HAS_AVX ni HAS_AVX2 */
#endif
    return 0;
}
static int v9_hilos = 1;                                       /* SOMA_865: los pedidos al abrir */

/* ------------------------------------------------------------------ SOMA_865_VP9_HILOS: VP9 en varios nucleos
 * libvpx reparte cada fotograma por columnas de tiles y filtra por filas con "trabajadores" (VPxWorker). Los suyos son hilos que se
 * quedan esperando una condicion entre trabajo y trabajo, y en SOMA un hilo de calculo no puede esperar asi (no hace llamadas al
 * sistema). Esta interfaz convierte cada encargo (launch) en un hilo de calculo nuevo que hace ese trabajo y termina; sync lo recoge.
 * Van sobre los ithread_* del reproductor (vp_libc.c, los del 864: nucleos secundarios, pilas tocadas, fallos vigilados). Los
 * trabajadores del filtro se esperan unos a otros, asi que o corren todos a la vez o ninguno: antes de cada fotograma, v9_decode
 * mira si hay nucleos libres para todos y, si no, ese fotograma va con un solo hilo (como siempre). */
int  ithread_join(void *h, void **v);
int  vp_hilo_crea(void *h, void *fn, void *arg);            /* vp_libc.c: crea el hilo o, tras insistir, termina el reproductor */
extern int vp_tocar_monton;
struct v9w { long h; int en_marcha; };
static void v9w_corre(void *a)
{
    VPxWorker *w = (VPxWorker *)a;
    if (w->hook && !w->hook(w->data1, w->data2)) w->had_error = 1;
}
static void v9w_init(VPxWorker *const w) { memset(w, 0, sizeof *w); w->status_ = VPX_WORKER_STATUS_NOT_OK; }
static int v9w_sync(VPxWorker *const w)
{
    struct v9w *t = (struct v9w *)w->impl_;
    if (t && t->en_marcha) { ithread_join(&t->h, 0); t->en_marcha = 0; }
    if (w->status_ == VPX_WORKER_STATUS_WORKING) w->status_ = VPX_WORKER_STATUS_OK;
    return !w->had_error;
}
static int v9w_reset(VPxWorker *const w)
{
    w->had_error = 0;
    if (w->status_ < VPX_WORKER_STATUS_OK) {
        struct v9w *t = (struct v9w *)malloc(sizeof *t);
        if (!t) return 0;
        memset(t, 0, sizeof *t);
        w->impl_ = (VPxWorkerImpl *)t;
        w->status_ = VPX_WORKER_STATUS_OK;
        return 1;
    }
    return v9w_sync(w);
}
static void v9w_execute(VPxWorker *const w) { v9w_corre(w); }   /* como el de libvpx: tambien sin reset (el ultimo trabajador no lo tiene) */
static void v9w_launch(VPxWorker *const w)
{
    struct v9w *t = (struct v9w *)w->impl_;
    if (w->status_ < VPX_WORKER_STATUS_OK || !t) return;
    /* no se puede hacer aqui mismo en su lugar: los trabajadores del filtro se esperan entre si (v9_decode solo pide hilos cuando hay
     * nucleos para todos) */
    if (vp_hilo_crea(&t->h, (void *)v9w_corre, w) == 0) { t->en_marcha = 1; w->status_ = VPX_WORKER_STATUS_WORKING; }
    else v9w_corre(w);                                         /* solo en el banco del anfitrion sin hilos (en SOMA, vp_hilo_crea no vuelve) */
}
static void v9w_end(VPxWorker *const w)
{
    if (w->status_ >= VPX_WORKER_STATUS_OK) v9w_sync(w);
    free(w->impl_); w->impl_ = 0;
    w->status_ = VPX_WORKER_STATUS_NOT_OK;
}
static const VPxWorkerInterface v9w_if = { v9w_init, v9w_reset, v9w_sync, v9w_launch, v9w_execute, v9w_end };

void v9_close(void) { if (v9_on) { vpx_codec_destroy(&v9); v9_on = 0; } }
int v9_open(uint32_t w, uint32_t h)
{
    v9_close();
    if (w < 16 || h < 16 || w > VP_MAX_W || h > VP_MAX_H) return 0;
    unsigned hilos = (unsigned)vp_nucleos_vp9();                /* SOMA_865_VP9_HILOS */
    if (hilos > 1 && 1u + (unsigned)vp_nucleos_libres() < hilos) hilos = 1;   /* el primer fotograma va con estos: que haya nucleos */
    v9_hilos = (int)hilos;
    if (hilos > 1) { vpx_set_worker_interface(&v9w_if); vp_tocar_monton = 1; }   /* antes de reservar nada */
    vpx_codec_dec_cfg_t cfg; memset(&cfg, 0, sizeof cfg); cfg.threads = hilos; cfg.w = w; cfg.h = h;
    if (vpx_codec_dec_init(&v9, vpx_codec_vp9_dx(), &cfg, 0) != VPX_CODEC_OK) return 0;
    v9_on = 1; v9_w = w; v9_h = h;
    return 1;
}
void v9_reset(void) { if (v9_on) { uint32_t w = v9_w, h = v9_h; v9_close(); (void)v9_open(w, h); } }
int v9_decode(const uint8_t *s, uint32_t n, uint32_t ts, uint32_t *dst, uint32_t dstride, int *got, uint32_t *out_ts, uint32_t *ow, uint32_t *oh)
{
    *got = 0;
    if (!v9_on || !n) return n ? 0 : 1;
    if (v9_hilos > 1) {                                        /* SOMA_865_VP9_HILOS: este fotograma, con todos los hilos o con uno */
        VP9Decoder *pbi = v9.priv ? ((vpx_codec_alg_priv_t *)v9.priv)->pbi : 0;
        if (pbi) {
            int todos = pbi->num_tile_workers > 0 ? pbi->num_tile_workers : v9_hilos;   /* el filtro usa todos los que se reservaron */
            /* con una sola columna de tiles (el fotograma anterior: no cambia dentro de un video) los hilos no ganan: solo filtran a
             * la vez que se decodifica, y lo que cuesta repartir se lo come (tests/test_video_hilos_864.py, vp9_1col) */
            int una_columna = pbi->common.log2_tile_cols == 0 && pbi->common.width > 0;
            pbi->max_threads = !una_columna && 1 + vp_nucleos_libres() >= todos ? todos : 1;
        }
    }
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
