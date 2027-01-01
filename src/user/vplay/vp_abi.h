/* SOMA_252_VIDEO_NATIVO: memoria compartida entre el nucleo (src/arch/x86_64/vplay_sys.c) y el reproductor de ring 3
 * (src/user/vplay/vp_core.c; su entrada esta al final de vp_libc.c). El proceso no tiene mas llamadas al sistema que dormir, la hora y el audio: el archivo le
 * llega por un anillo de esta region y los fotogramas decodificados salen por dos buferes de la misma region.
 *
 *   [0, 4096)                 struct vp_ctrl
 *   [VP_IN_OFF, +VP_IN_CAP)   anillo de entrada: el byte "o" del archivo esta en VP_IN_OFF + (o % VP_IN_CAP)
 *   [VP_FR_OFF, +2*VP_FR_BYTES) dos fotogramas XRGB de hasta VP_MAX_W x VP_MAX_H (filas de "w" pixeles, sin relleno)
 *
 * Reparto del anillo: el nucleo escribe [in_end, ...) mientras no pise lo que el reproductor aun necesita
 * (o < in_keep + VP_IN_CAP) y solo el nucleo mueve in_base/in_end; solo el reproductor mueve in_keep.
 * Para leer en otro sitio (un salto, o el indice al final del archivo) el reproductor pone want_off y sube want_seq; el
 * nucleo reinicia la descarga ahi (in_base = in_end = want_off) y copia want_seq en feed_seq. */
#ifndef SOMA_VP_ABI_H
#define SOMA_VP_ABI_H
#include <stdint.h>

#define VP_MAGIC     0x59415056u
#define VP_VERSION   1u
#define VP_HEAP_VA   0x8040000000ULL          /* = USER_HEAP_VA: el monton del proceso (bajo demanda) */
#define VP_HEAP_MAX  (160u << 20)              /* SOMA_580: 1080p (el H.264 guarda hasta 16 fotogramas de referencia); bajo demanda */
#define VP_SH_VA     0x8080000000ULL          /* esta region */
#define VP_MAX_W     1920u                    /* SOMA_580_MEDIA_MP4: hasta 1080p (antes 854x480); los fotogramas van bajo demanda */
#define VP_MAX_H     1088u
#define VP_IN_OFF    4096u
#define VP_IN_CAP    (8u << 20)
#define VP_FR_BYTES  ((VP_MAX_W * VP_MAX_H * 4u + 4095u) & ~4095u)
#define VP_FR_OFF    (VP_IN_OFF + VP_IN_CAP)
#define VP_SH_BYTES  (VP_FR_OFF + 2u * VP_FR_BYTES)

/* SOMA_253: modo "solo audio" (transcribir). El proceso no reproduce: decodifica la pista AAC de principio a fin, la pasa a PCM de
 * 16 bits MONO a 16 kHz (lo que pide whisper) y la deja en un anillo de salida que ocupa el sitio de los fotogramas
 * [VP_FR_OFF, +VP_OUT_CAP): el byte "o" de la salida esta en VP_FR_OFF + (o % VP_OUT_CAP). Solo el proceso mueve out_w; solo el nucleo, out_r. */
#define VP_OUT_CAP   (2u * VP_FR_BYTES)
#define VP_OUT_RATE  16000u
enum { VP_MODE_PLAY = 0, VP_MODE_AUDIO = 1, VP_MODE_FRAMES = 2, VP_MODE_CODIFICA = 3 };   /* SOMA_631: codificar (exportar del editor) */
/* SOMA_622_MONTAJE_DECOD: modo "fotogramas" (el editor de video). Sin reloj ni sonido: decodifica desde el punto pedido (VP_CMD_SEEK) y
 * publica los fotogramas de uno en uno, en orden de presentacion, cada uno en cuanto el nucleo ha recogido el anterior
 * (frame_ack == frame_seq). Cada fotograma lleva su instante (frame_pts_ms) y el salto al que pertenece (frame_gen = cmd_ack de
 * entonces): el nucleo descarta los de un salto anterior. Si max_w > 0 y el video es mas ancho, se reduce (promedio de area) a
 * max_w pixeles de ancho, conservando la proporcion. Al acabar el video: VP_ST_ENDED. */

enum { VP_ST_START = 0, VP_ST_LOADING, VP_ST_PLAYING, VP_ST_ENDED, VP_ST_ERROR };
enum { VP_CMD_NONE = 0, VP_CMD_SEEK = 1, VP_CMD_FLUJO = 2 };
/* SOMA_1118_SALTOS: VP_CMD_FLUJO: otro flujo de la misma pagina (un salto, otra calidad) sin arrancar otro proceso. El reproductor suelta lo que tuviera,
 * vacia el sonido y pone flujo_visto = cmd_seq; el nucleo cambia la fuente, deja el anillo vacio y pone flujo_ok = cmd_seq; desde ahi se lee como el
 * primero, y empieza en cmd_arg ms. La ultima imagen sigue publicada hasta que sale la primera del nuevo. */

#define VP_FB_YUV    2u
struct vp_ctrl {
    uint32_t magic, version;
    /* ---- nucleo -> reproductor */
    volatile uint64_t file_size;              /* 0 = aun no se sabe */
    volatile uint64_t in_base, in_end;        /* el anillo tiene los bytes [in_base, in_end) del archivo */
    volatile uint32_t feed_seq;               /* ultimo want_seq atendido */
    volatile uint32_t feed_error;             /* 1 = la descarga ha fallado (no llegaran mas bytes) */
    volatile uint32_t cmd_seq, cmd, cmd_arg;  /* orden nueva cuando cmd_seq cambia; cmd_arg = milisegundos */
    volatile uint32_t paused, quit;
    volatile uint32_t mode;                   /* VP_MODE_*; el nucleo lo pone antes de magic */
    volatile uint32_t out_max_ms;             /* modo audio: parar tras esta cantidad de audio (0 = todo) */
    volatile uint64_t out_r;                  /* modo audio: bytes de salida ya recogidos por el nucleo */
    /* ---- reproductor -> nucleo */
    volatile uint64_t out_w;                  /* modo audio: bytes de salida producidos */
    volatile uint32_t out_ms;                 /* modo audio: milisegundos de audio decodificados */
    volatile uint64_t in_keep;                /* por debajo de aqui el nucleo puede pisar */
    volatile uint64_t want_off; volatile uint32_t want_seq;
    volatile uint32_t state, cmd_ack;
    volatile uint32_t frame_seq, frame_buf, w, h;      /* fotograma listo: bufer frame_buf (0 o 1), de w x h */
    volatile uint32_t pos_ms, dur_ms, buffering, has_audio, has_video, audio_rate;
    volatile uint32_t frames_shown, frames_late, errors;
    char err[96];
    /* ---- SOMA_622_MONTAJE_DECOD: modo fotogramas (al final: el resto no se mueve) */
    volatile uint32_t max_w;                  /* nucleo -> reproductor: ancho maximo de salida (0 = el del video) */
    volatile uint32_t frame_ack;              /* nucleo -> reproductor: ultimo frame_seq recogido */
    volatile uint32_t frame_gen, frame_pts_ms;   /* reproductor -> nucleo: salto y instante del fotograma publicado */
    /* ---- SOMA_626_MONTAJE_SONIDO: modo audio para el editor (al final): out_rate 0 = lo de siempre (16 kHz mono, para transcribir);
     * si no, PCM estereo a out_rate desde out_from_ms del archivo, de cualquier formato con sonido (MP4/MKV/WebM con AAC u Opus,
     * MP3, FLAC, Ogg Vorbis) */
    volatile uint32_t out_rate, out_from_ms;
    /* ---- SOMA_631_MONTAJE_RING3: modo codificar. El nucleo compone cada fotograma del montaje y su sonido; el proceso los codifica
     * (H.264 y AAC, los mismos codificadores enteros de src/core) en ring 3. Dos trabajos en vuelo: el nucleo llena el bufer
     * (job_seq + 1) & 1 de la zona de fotogramas (los pixeles XRGB de enc_w x enc_h y detras job_nau tramas de 1024 muestras PCM de
     * enc_ach canales) cuando job_seq - job_ack < 2, y sube job_seq; el proceso atiende job_ack + 1 y lo sube al acabar. Lo codificado
     * sale en el anillo de entrada [VP_IN_OFF, +VP_IN_CAP) como registros struct vpc_reg + datos (rellenos a 16): out_w lo mueve el
     * proceso y out_r el nucleo. Las cabeceras SPS, PPS y ASC van en esta pagina antes de enc_listo. */
    volatile uint32_t enc_w, enc_h, enc_qp, enc_gop, enc_ach, enc_kbps;
    volatile uint32_t job_seq, job_ack, job_vid[2], job_clave[2], job_nau[2];
    volatile uint32_t enc_listo, enc_sps_n, enc_pps_n;
    uint8_t enc_sps[64], enc_pps[32], enc_asc[4];
    volatile uint32_t enc_ms_cod, enc_ms_espera;   /* proceso -> nucleo: tiempo codificando y esperando trabajo */
    /* ---- SOMA_863_VIDEO_SIMD (al final): proceso -> nucleo, rutinas de video en uso: 0 = no lo dice (un vplay anterior),
     * 1 = C, 3 = SSE4.2, 4 = AVX2 (VP_SIMD_* de vp_simd.h + 1) */
    volatile uint32_t simd;
    /* ---- SOMA_1032_VIDEO (al final): nucleo -> reproductor: volumen, 0 a 100 */
    volatile uint32_t vol;
    /* ---- SOMA_1118_SALTOS (al final): el cambio de flujo */
    volatile uint32_t flujo_visto;            /* reproductor -> nucleo */
    volatile uint32_t flujo_ok;               /* nucleo -> reproductor */
    /* ---- SOMA_1625_VIDEO_GRAFICA (al final): nucleo -> reproductor: 1 = los fotogramas, sin pasar a XRGB: los colores los pone la grafica. Va
     * en el bufer la Y (w x h) y detras la U y la V ((w+1)/2 x (h+1)/2), sin relleno, y frame_buf lleva entonces el bit 1 (VP_FB_YUV) */
    volatile uint32_t quiere_yuv;
};
#define VP_VIVO (1ull << 40)               /* SOMA_1032: file_size de un flujo que se va haciendo (los videos de las webs): Matroska sin final conocido; se acaba con feed_error */
#define VPC_MAGIC   0x52435056u              /* "VPCR" */
#define VPC_AU_MAX  8u                       /* tramas AAC por trabajo */
enum { VPC_VIDEO = 1, VPC_AUDIO = 2 };
struct vpc_reg { uint32_t magic, tipo, len, clave; };

/* ------------------------------------------------------------------ decodificadores (vp_vdec.c, vp_adec.c) */
int      vd_open(const uint8_t *hdr_annexb, uint32_t hdr_n, uint32_t nal_len, uint32_t w, uint32_t h);
int      vd_decode(const uint8_t *s, uint32_t n, uint32_t ts, uint32_t *dst, uint32_t dstride, int *got, uint32_t *out_ts, uint32_t *ow, uint32_t *oh);
void     vd_reset(void);
void     vd_close(void);
/* SOMA_582_MEDIA_HEVC: lo mismo para H.265 (vp_hdec.c, libhevc); y la conversion de color que comparten */
int      hd_open(const uint8_t *hdr_annexb, uint32_t hdr_n, uint32_t nal_len, uint32_t w, uint32_t h);
int      hd_decode(const uint8_t *s, uint32_t n, uint32_t ts, uint32_t *dst, uint32_t dstride, int *got, uint32_t *out_ts, uint32_t *ow, uint32_t *oh);
void     hd_reset(void);
void     hd_close(void);
/* SOMA_583_MEDIA_WEBM: VP9 (vp_vp9.c, libvpx) y Opus (vp_opus.c, libopus) */
int      v9_open(uint32_t w, uint32_t h);
int      v9_decode(const uint8_t *s, uint32_t n, uint32_t ts, uint32_t *dst, uint32_t dstride, int *got, uint32_t *out_ts, uint32_t *ow, uint32_t *oh);
void     v9_reset(void);
void     v9_close(void);
int      od_open(const uint8_t *opushead, uint32_t n, uint32_t *rate, uint32_t *channels);
uint32_t od_decode(const uint8_t *p, uint32_t n, const int16_t **pcm);
void     od_reset(void);
void     od_close(void);
extern int vp_crudo;                                                       /* SOMA_1625: 1 = vp_yuv_a_xrgb deja la Y, la U y la V tal cual */
void     vp_yuv_a_xrgb(const uint8_t *y, uint32_t ys, const uint8_t *u, const uint8_t *v, uint32_t cs, uint32_t w, uint32_t h, uint32_t *dst, uint32_t dstride);
int      ad_open(const uint8_t *asc, uint32_t asc_n, uint32_t *rate, uint32_t *channels);
int      ad_format(uint32_t *rate, uint32_t *channels);
uint32_t ad_decode(const uint8_t *frame, uint32_t n, const int16_t **pcm);
void     ad_close(void);

/* ------------------------------------------------------------------ el reproductor y su entorno (vp_core.c) */
struct vp_env {
    uint64_t (*now_ms)(void);
    void     (*sleep_ms)(uint32_t ms);
    int      (*audio_open)(uint32_t rate);                          /* 0 = abierto (PCM de 16 bits estereo) */
    int64_t  (*audio_write)(const void *pcm, uint32_t bytes);        /* bytes aceptados */
    int      (*audio_status)(uint64_t *free_bytes, uint64_t *played_us);   /* 0 = bien */
    void     (*audio_close)(void);
};
int vp_run(struct vp_env *env, void *shared);
/* SOMA_581_MEDIA_AUDIO: archivos de solo sonido (vp_aud.c: MP3 con minimp3, FLAC con dr_flac, Ogg Vorbis con stb_vorbis) */
int  vp_aud_tipo(const uint8_t *head, uint32_t n);            /* 0 no es de los suyos; 1 MP3, 2 FLAC, 3 Ogg Vorbis, -1 Ogg Opus */
int  vp_aud_run(int tipo);
int  vp_lee(uint64_t off, uint32_t len, uint8_t *dst);       /* 1 = copiados (espera); -1 = no llegaran */
struct vp_ctrl *vp_ctrl(void);
struct vp_env *vp_env(void);
void vp_falla(const char *m);                 /* lee C->mode: reproduce o extrae el audio */
int  vp_out_put(const int16_t *s, uint32_t n);  /* SOMA_626: n muestras de 16 bits al anillo de salida (0 = hay que salir) */
int  vp_aud_extrae(int tipo);                 /* SOMA_626: modo audio con MP3, FLAC u Ogg Vorbis (vp_aud.c) */
int  vp_codifica(void);                        /* SOMA_631: modo codificar (vp_cod.c) */

/* ------------------------------------------------------------------ lado del nucleo (src/arch/x86_64/vplay_sys.c)
 * El nucleo lanza vplay.elf en ring 3, le da el archivo por la memoria compartida (lo va pidiendo a "fetch": red o
 * almacen) y recoge los fotogramas. Un video cada vez. */
/* De donde sale el archivo. fetch lee hasta "max" bytes a partir de "off" (puede bloquear, corre en un hilo propio):
 * devuelve los bytes leidos (> 0), 0 si off esta al final o mas alla, < 0 si falla (-2, SOMA_1032: se acabo el flujo); deja en *total el tamano del archivo.
 * close (opcional) se llama una vez, al terminar. */
struct vps_source {
    int64_t (*fetch)(void *ctx, uint64_t off, uint8_t *buf, uint32_t max, uint64_t *total, char *err, uint32_t emax);
    void (*close)(void *ctx);
    void *ctx;
};
enum { VPS_IDLE = 0, VPS_LOADING, VPS_PLAYING, VPS_ENDED, VPS_ERROR };
struct vps_info {
    int state;                      /* VPS_* */
    uint32_t pos_ms, dur_ms, w, h, frame_seq;
    int buffering, paused, has_audio;
    uint64_t have_bytes, total_bytes;   /* descargado hasta aqui (desplazamiento en el archivo) y tamano */
    uint32_t frames_shown, frames_late, errors;
    char err[128];
    uint32_t simd;                  /* SOMA_863_VIDEO_SIMD: el de vp_ctrl */
};
int  vps_start(const struct vps_source *src, char *err, uint32_t emax);    /* 1 = en marcha (para antes lo que hubiera) */
void vps_stop(void);                                                       /* no bloquea mas de medio segundo */
int  vps_active(void);
void vps_pause(int on);
int  vps_flujo(const struct vps_source *src, uint32_t ms, int pausa, int vol);     /* SOMA_1118_SALTOS: otro flujo con el reproductor que ya esta en marcha; 0 = no se puede: vps_start_en */
int  vps_start_en(const struct vps_source *src, uint32_t ms, int pausa, int vol, char *err, uint32_t emax);      /* SOMA_1032_VIDEO: desde ese ms, parado o no, y con ese volumen */
void vps_volumen(int v);                                                    /* SOMA_1032_VIDEO: 0 a 100; cada vps_start empieza en 100 */
void vps_seek(uint32_t ms);
void vps_get_info(struct vps_info *o);
const uint32_t *vps_frame(uint32_t *w, uint32_t *h, uint32_t *seq);        /* el ultimo fotograma (XRGB, w pixeles por fila) o 0 */
/* SOMA_1625_VIDEO_GRAFICA: el ultimo, en YUV 4:2:0 sin relleno, para que los colores los ponga la grafica. Pedirlo hace que el reproductor los de
 * asi durante medio segundo; mientras no llegue uno, 0 (sirve vps_frame, que siempre da XRGB) */
const uint8_t *vps_frame_yuv(uint32_t *w, uint32_t *h, uint32_t *seq);
uint32_t vps_gen(void);                                                    /* SOMA_832: sube con cada start/stop (quien lo usa ve si se lo han quitado) */

/* SOMA_622_MONTAJE_DECOD: fotogramas para el editor de video. VPF_N instancias independientes (k = 0..VPF_N-1: dos videos a la vez
 * para encadenar uno con otro). vpf_start lanza el proceso y pide los fotogramas desde start_ms; vpf_seek los pide desde otro punto
 * (los que estuvieran listos se descartan). vpf_next copia en dst el siguiente fotograma (XRGB, w pixeles por fila; dst_px = lo que
 * cabe en dst): 1 = copiado; 0 = aun no hay (volver a llamar); -1 = se acabo el video; -2 = error (vpf_get_info dice cual). */
#define VPF_N 3            /* SOMA_624_MONTAJE_APP: la 2, para las miniaturas y medir duraciones (la 0 y la 1 son de la vista previa o de exportar) */
int  vpf_start(int k, const struct vps_source *src, uint32_t max_w, uint32_t start_ms, char *err, uint32_t emax);
void vpf_stop(int k);
int  vpf_seek(int k, uint32_t ms);                                         /* 0 = el proceso aun no esta (llamar otra vez) */
int  vpf_next(int k, uint32_t *dst, uint32_t dst_px, uint32_t *w, uint32_t *h, uint32_t *pts_ms);
void vpf_get_info(int k, struct vps_info *o);

/* SOMA_253: extraer el audio. Una segunda instancia del mismo proceso, independiente de la que reproduce: no abre el audio del
 * sistema ni decodifica video; entrega PCM de 16 bits mono a 16 kHz (VP_OUT_RATE) al "sumidero" segun se va produciendo.
 * Mientras tanto la reproduccion puede seguir. sink devuelve < 0 si no puede guardar (se aborta con error). */
typedef int (*vpx_sink_fn)(void *ctx, const uint8_t *pcm, uint32_t n);
struct vpx_info {
    int state;                          /* VPS_*: LOADING, PLAYING (decodificando), ENDED (todo entregado), ERROR */
    uint32_t pos_ms, dur_ms;            /* audio entregado y duracion del archivo */
    uint64_t out_bytes, have_bytes, total_bytes;   /* PCM entregado; descargado hasta aqui; tamano del archivo */
    int truncated;                      /* la descarga se corto: el audio entregado esta incompleto */
    char err[128];
};
int  vpx_start(const struct vps_source *src, uint32_t max_ms, vpx_sink_fn sink, void *sctx, char *err, uint32_t emax);
void vpx_stop(void);                                                       /* bloquea hasta 2 s: despues el sumidero ya no se llama */
void vpx_get_info(struct vpx_info *o);
/* SOMA_626_MONTAJE_SONIDO: lo mismo para el editor, en su propia instancia: PCM estereo a "rate" desde "desde_ms" del archivo */
int  vpa_start(const struct vps_source *src, uint32_t rate, uint32_t desde_ms, uint32_t max_ms, vpx_sink_fn sink, void *sctx, char *err, uint32_t emax);
void vpa_stop(void);
void vpa_get_info(struct vpx_info *o);
/* SOMA_631_MONTAJE_RING3: codificar en ring 3 (una instancia). vpc_abre lanza el proceso y espera sus cabeceras (sps/pps/asc,
 * con sus tamanos). vpc_trabajo entrega un fotograma (o ninguno: rgb = 0) y nau tramas de sonido; espera sitio si hay dos en vuelo y
 * mientras tanto vacia lo codificado con "sumidero". vpc_vacia recoge lo que haya; vpc_cierra espera a que todo salga (fin = 1) y para
 * el proceso. Devuelven 0 bien, < 0 error (vpc_error dice cual). */
typedef int (*vpc_sumidero)(void *ctx, int tipo, const uint8_t *d, uint32_t n, int clave);
int  vpc_abre(uint32_t w, uint32_t h, uint32_t qp, uint32_t gop, uint32_t ach, uint32_t kbps, uint8_t *sps, uint32_t *sps_n, uint8_t *pps, uint32_t *pps_n, uint8_t asc[2], char *err, uint32_t emax);
int  vpc_trabajo(const uint32_t *rgb, const int16_t *pcm, uint32_t nau, int clave, vpc_sumidero s, void *ctx, const volatile int *cancela);
int  vpc_vacia(vpc_sumidero s, void *ctx);
int  vpc_cierra(int fin, vpc_sumidero s, void *ctx, const volatile int *cancela);
const char *vpc_error(void);
void vpc_estad(uint32_t *cod_ms, uint32_t *espera_proceso_ms, uint32_t *espera_nucleo_ms);
#endif
