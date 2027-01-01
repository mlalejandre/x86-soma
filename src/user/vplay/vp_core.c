/* SOMA_252_VIDEO_NATIVO: el reproductor (lo que no depende de donde corre). Lee un MP4 que le va llegando por el anillo de
 * la memoria compartida (vp_abi.h), decodifica H.264 y AAC (vp_vdec.c, vp_adec.c) y lleva la sincronizacion:
 *   - el reloj maestro es el del AUDIO (microsegundos que ya han sonado); sin pista de audio, el reloj del sistema;
 *   - el audio se decodifica con unos 300 ms de adelanto y se escribe mientras quepa;
 *   - cada fotograma se decodifica en cuanto se puede sobre el bufer trasero y se publica cuando el reloj llega a su
 *     instante; si va tarde se decodifica igual (hace falta como referencia) pero no se convierte a color;
 *   - si faltan bytes (red lenta) no se escribe audio: el reloj se para solo y la imagen espera ("buffering").
 * El entorno (dormir, hora, audio) llega por struct vp_env: en SOMA son llamadas al sistema (al final de vp_libc.c) y en el anfitrion
 * un nucleo simulado (tests/vplay_host_252.c). */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include "vp_abi.h"
#include "mp4.h"
#include "mkv.h"           /* SOMA_583_MEDIA_WEBM */
#include "vp_simd.h"       /* SOMA_863_VIDEO_SIMD */

#define AHEAD_US     300000u          /* audio decodificado por delante del reloj */
#define EARLY_US     8000u            /* un fotograma se muestra hasta 8 ms antes de su instante */
#define LATE_US      90000u           /* con mas retraso que esto no merece la pena convertirlo */
#define FAR_BYTES    (3u << 20)       /* si lo que hace falta esta mas lejos que esto del final del anillo, se pide un salto */
#define MOOV_MAX     (7u << 20)
#ifdef VP_DEBUG
#include <stdio.h>
#define VP_DBG(...) fprintf(stderr, __VA_ARGS__)
#else
#define VP_DBG(...) do { } while (0)
#endif

static struct vp_env *E;
static struct vp_ctrl *C;
static uint8_t *ring; static uint32_t *fbuf[2];

static struct mp4_info info;
static struct mp4_sample *vs, *as; static uint32_t nv, na, vi, ai;
static uint8_t *scratch; static uint32_t scratch_cap;
static uint32_t a_rate, a_ch; static int audio_open_, audio_eof, video_eof;
static uint64_t base_us;              /* instante del video que corresponde al cero del reloj de audio */
static uint64_t wall0_ms; static uint64_t wall_paused_ms;   /* reloj sin audio */
static uint64_t target_us;            /* tras un salto: los fotogramas anteriores no se muestran */
static int pend; static uint64_t pend_pts; static uint32_t pend_w, pend_h; static int back;
static uint64_t fed_us;               /* audio escrito, en microsegundos desde base_us */
static int16_t *mix; static uint32_t mix_cap;
static const int16_t *pcm_left; static uint32_t pcm_left_n;   /* PCM decodificado que aun no ha cabido en la cola del nucleo */

/* SOMA_582_MEDIA_HEVC: el decodificador de video que toque (H.264 con libavc o H.265 con libhevc) */
static uint32_t nal_n;                /* SOMA_1118: H.264: octetos del largo de cada unidad */
static int hevc_;                     /* 0 H.264, 1 H.265, 2 VP9 (SOMA_583) */
static int dec_open(const uint8_t *h, uint32_t hn, uint32_t nal, uint32_t w, uint32_t hh) { nal_n = nal; return hevc_ == 2 ? v9_open(w, hh) : hevc_ ? hd_open(h, hn, nal, w, hh) : vd_open(h, hn, nal, w, hh); }
/* SOMA_1118_SALTOS: si el flujo nuevo lleva el mismo video (misma cabecera y tamano), el decodificador que hay sirve */
static uint8_t dc_hdr[4096]; static uint32_t dc_hn, dc_nal, dc_w, dc_h; static int dc_cual = -1;
static void dec_cierra(void) { if (dc_cual == 2) v9_close(); else if (dc_cual == 1) hd_close(); else if (dc_cual == 0) vd_close(); dc_cual = -1; }
static void dec_reset(void);
static int dec_pon(const uint8_t *h, uint32_t hn, uint32_t nal, uint32_t w, uint32_t hh)
{
    if (dc_cual == hevc_ && dc_hn == hn && dc_nal == nal && dc_w == w && dc_h == hh && (!hn || !memcmp(dc_hdr, h, hn))) { dec_reset(); return 1; }
    dec_cierra(); if (!dec_open(h, hn, nal, w, hh)) return 0;
    if (hn <= sizeof dc_hdr) { if (hn) memcpy(dc_hdr, h, hn); dc_hn = hn; dc_nal = nal; dc_w = w; dc_h = hh; dc_cual = hevc_; }
    return 1;
}
static void dec_reset(void) { if (hevc_ == 2) v9_reset(); else if (hevc_) hd_reset(); else vd_reset(); }
static int dec_decode(const uint8_t *s, uint32_t n, uint32_t ts, uint32_t *dst, uint32_t ds, int *got, uint32_t *ots, uint32_t *ow, uint32_t *oh)
{ return hevc_ == 2 ? v9_decode(s, n, ts, dst, ds, got, ots, ow, oh) : hevc_ ? hd_decode(s, n, ts, dst, ds, got, ots, ow, oh) : vd_decode(s, n, ts, dst, ds, got, ots, ow, oh); }
/* SOMA_583_MEDIA_WEBM: el sonido que toque (AAC con libxaac u Opus con libopus) */
static int acodec_; static uint32_t op_rate, op_ch;
static uint32_t adec_decode(const uint8_t *f, uint32_t n, const int16_t **pcm) { return acodec_ ? od_decode(f, n, pcm) : ad_decode(f, n, pcm); }
static int adec_format(uint32_t *r, uint32_t *c) { if (acodec_) { *r = op_rate; *c = op_ch; return 1; } return ad_format(r, c); }
static void fail(const char *m)
{
    uint32_t i = 0; for (; m[i] && i + 1 < sizeof C->err; ++i) C->err[i] = m[i];
    C->err[i] = 0; C->state = VP_ST_ERROR;
}

/* SOMA_1118_SALTOS: han pedido otro flujo: lo que se este leyendo o esperando ya no vale */
static int otro_flujo(void) { return C->cmd_seq != C->cmd_ack && C->cmd == VP_CMD_FLUJO; }

/* Pide al nucleo que siga la descarga desde "off" y espera a que lo haga. 0 = hay que salir. */
static int refeed(uint64_t off)
{
    C->in_keep = off; C->want_off = off; C->want_seq = C->want_seq + 1;
    uint32_t s = C->want_seq;
    while (C->feed_seq != s) { if (C->quit || otro_flujo()) return 0; E->sleep_ms(4); }
    return 1;
}
/* Los bytes [off, off+len) del archivo en dst. 1 = copiados; 0 = aun no han llegado; -1 = no llegaran (error o fuera del archivo). */
static int in_read(uint64_t off, uint32_t len, uint8_t *dst)
{
    uint64_t base = C->in_base, end = C->in_end, fs = C->file_size;
    if (fs && off + len > fs) return -1;
    /* SOMA_948_VIDEO_REBOBINA: el anillo guarda los ultimos VP_IN_CAP bytes que han llegado, no todo desde in_base: lo de antes ya se ha
     * escrito encima. Sin mirarlo, al volver atras en un video de mas de 8 MiB se decodificaba lo que hubiera ahi (otro trozo del
     * archivo): errores e imagen parada o verde hasta el fotograma clave siguiente */
    if (off < base || off > end + FAR_BYTES || (end > VP_IN_CAP && off < end - VP_IN_CAP)) {   /* lejos de lo que hay: salto de la descarga */
        if (!refeed(off)) return -1;
        return 0;
    }
    if (off + len > end) return C->feed_error ? -1 : 0;
    uint32_t p = (uint32_t)(off % VP_IN_CAP), first = VP_IN_CAP - p < len ? VP_IN_CAP - p : len;
    memcpy(dst, ring + p, first);
    if (first < len) memcpy(dst + first, ring, len - first);
    return 1;
}
static int in_wait(uint64_t off, uint32_t len, uint8_t *dst)   /* como in_read pero espera; 1 o -1 */
{
    for (;;) {
        int r = in_read(off, len, dst);
        if (r) return r;
        if (C->quit || otro_flujo()) return -1;
        E->sleep_ms(2);
    }
}
/* SOMA_581_MEDIA_AUDIO: para los decodificadores de solo sonido (vp_aud.c): leer del archivo esperando, y el control y el entorno */
int vp_lee(uint64_t off, uint32_t len, uint8_t *dst) { C->in_keep = off; return in_wait(off, len, dst); }
struct vp_ctrl *vp_ctrl(void) { return C; }
struct vp_env *vp_env(void) { return E; }
void vp_falla(const char *m) { fail(m); }
static uint8_t *need_scratch(uint32_t n)
{
    if (n > scratch_cap) {
        uint32_t nc = n + n / 2 + 4096; uint8_t *nb = (uint8_t *)malloc(nc);
        if (!nb) return 0;
        free(scratch); scratch = nb; scratch_cap = nc;
    }
    return scratch;
}

/* ------------------------------------------------------------------ SOMA_583_MEDIA_WEBM: Matroska y WebM
 * Las tablas vs/as crecen segun se explora el archivo (mkv_scan, unos segundos por delante de lo que suena). */
static struct mkv mk; static int mkv_; static uint32_t cap_v, cap_a;
#define MKV_DELANTE_US 2000000u
static void *mk_alloc(uint64_t n) { return n > (64u << 20) ? 0 : malloc((size_t)n); }
static int mk_rd(uint64_t off, uint32_t n, uint8_t *d) { return in_wait(off, n, d); }
static int mk_add(int video, uint64_t off, uint32_t size, uint64_t pts, int key)
{
    if (video ? !info.v.present : !info.a.present) return 1;
    struct mp4_sample **t = video ? &vs : &as; uint32_t *n = video ? &nv : &na, *cap = video ? &cap_v : &cap_a;
    if (*n + 2 > *cap) {
        uint32_t nc = *cap ? *cap * 2u : 4096u; if (nc > (8u << 20)) return 0;
        struct mp4_sample *x = (struct mp4_sample *)malloc(sizeof *x * (size_t)nc);
        if (!x) return 0;
        if (*t) { memcpy(x, *t, sizeof *x * (size_t)*n); free(*t); }
        *t = x; *cap = nc;
    }
    (*t)[*n].off = off; (*t)[*n].size = size; (*t)[*n].pts_us = pts; (*t)[*n].key = (uint32_t)key; (*n)++;
    return 1;
}
static int vivo_;                     /* SOMA_1032_VIDEO: lo que llega es un flujo, no un archivo */
static int mk_mas(uint64_t hasta_us) { if (!mkv_ || mk.fin) return 1; if (vivo_) mk.hay = C->feed_error ? VP_VIVO : C->in_end; if (!mkv_scan(&mk, hasta_us, mk_add)) { fail("Sin memoria para el indice del video"); return 0; } return 1; }
static int load_mkv(void)
{
    if (!mkv_open(&mk, mk_rd, C->file_size, mk_alloc)) { fail("No es un MKV o WebM con video H.264, H.265 o VP9 o sonido AAC u Opus"); return 0; }
    mkv_ = 1; vivo_ = C->file_size >= VP_VIVO;
    info.duration_ms = mk.dur_us / 1000u;
    if (mk.v.present && C->mode != VP_MODE_AUDIO) {                 /* SOMA_622: tambien en modo fotogramas */
        if (mk.v.w > VP_MAX_W || mk.v.h > VP_MAX_H || mk.v.w < 16 || mk.v.h < 16) { fail("El video es mayor de 1920x1088: SOMA no lo reproduce"); return 0; }
        info.v.present = 1; info.v.width = mk.v.w; info.v.height = mk.v.h;
        hevc_ = mk.v.codec == MKV_V_VP9 ? 2 : mk.v.codec == MKV_V_HEVC ? 1 : 0;
        static uint8_t hdr[4096]; uint32_t nal = 0, hn = 0;
        if (hevc_ == 1) hn = mk.v.priv ? mp4_hvcc(mk.v.priv, mk.v.privn, hdr, sizeof hdr, &nal) : 0;
        else if (hevc_ == 0) hn = mk.v.priv ? mp4_avcc(mk.v.priv, mk.v.privn, hdr, sizeof hdr, &nal) : 0;
        if ((hevc_ != 2 && !hn) || !dec_pon(hdr, hn, nal, mk.v.w, mk.v.h)) { fail(hevc_ == 2 ? "No se puede abrir el video (VP9 de 8 bits)" : "No se puede abrir el video del MKV"); return 0; }
    }
    if (mk.a.present && C->mode != VP_MODE_FRAMES) {                 /* SOMA_622: el modo fotogramas no usa el sonido */
        info.a.present = 1; acodec_ = mk.a.codec == MKV_A_OPUS;
        int ok = acodec_ ? (mk.a.priv && od_open(mk.a.priv, mk.a.privn, &op_rate, &op_ch)) : (mk.a.priv && ad_open(mk.a.priv, mk.a.privn, &a_rate, &a_ch));
        if (acodec_ && ok) { a_rate = op_rate; a_ch = op_ch; }
        if (!ok) info.a.present = 0;                                                          /* sin sonido, pero se ve */
    }
    if (!info.v.present && !info.a.present) { fail("El MKV no tiene pistas que SOMA sepa leer"); return 0; }
    if (!mk_mas(MKV_DELANTE_US)) return 0;
    while (vivo_ && !C->feed_error && !C->quit && !otro_flujo() && ((info.v.present && !nv) || (info.a.present && !na))) {      /* que haya algo de cada pista */
        /* SOMA_1118_SALTOS: desde donde empiece el flujo. Con uno que empieza en el segundo 20 (un salto), leer "hasta el 2" era leer un bloque, y se esperaba para siempre el de la otra pista */
        if (!mk_mas(mk.last_us + MKV_DELANTE_US)) return 0;
        if ((info.v.present && !nv) || (info.a.present && !na)) E->sleep_ms(2);
    }
    C->has_video = info.v.present; C->has_audio = info.a.present; C->dur_ms = (uint32_t)info.duration_ms;
    if (C->mode == VP_MODE_PLAY && info.v.present) { C->w = info.v.width; C->h = info.v.height; }
    return 1;
}

/* ------------------------------------------------------------------ apertura: indice (moov) y decodificadores */
static int load(void)
{
    while (!C->file_size) { if (C->quit || C->feed_error || otro_flujo()) { fail("No llega el video"); return 0; } E->sleep_ms(2); }
    uint64_t fs = C->file_size, at = 0, moff = 0, msize = 0;
    static uint8_t head[4096];
    if (fs >= 4 && in_wait(0, 4, head) > 0 && head[0] == 0x1A && head[1] == 0x45 && head[2] == 0xDF && head[3] == 0xA3) return load_mkv();   /* SOMA_583 */
    for (int hops = 0; ; ++hops) {
        uint32_t want = fs - at < sizeof head ? (uint32_t)(fs - at) : (uint32_t)sizeof head;
        if (hops > 32 || want < 8) { fail("El archivo no es un MP4 que SOMA sepa reproducir"); return 0; }
        C->in_keep = at;
        if (in_wait(at, want, head) < 0) { fail("La descarga del video se ha cortado"); return 0; }
        int r = mp4_find_moov(head, want, at, fs, &moff, &msize);
        if (r < 0) { fail("El archivo no es un MP4 que SOMA sepa reproducir"); return 0; }
        if (r == 1) break;
        if (moff <= at) { fail("MP4 no valido"); return 0; }
        at = moff;
    }
    if (msize > MOOV_MAX) { fail("El indice del video es demasiado grande"); return 0; }
    uint8_t *moov = (uint8_t *)malloc((size_t)msize);
    if (!moov) { fail("Sin memoria para el indice del video"); return 0; }
    for (uint64_t got = 0; got < msize;) {                     /* a trozos: el anillo puede ser menor que el indice */
        uint32_t n = msize - got > 65536 ? 65536u : (uint32_t)(msize - got);
        C->in_keep = moff + got;
        if (in_wait(moff + got, n, moov + got) < 0) { fail("La descarga del video se ha cortado"); return 0; }
        got += n;
    }
    if (!mp4_parse_moov(moov, msize, &info)) { fail("El video no tiene pistas H.264 o AAC"); return 0; }
    if (info.v.present && C->mode != VP_MODE_AUDIO) {               /* SOMA_622: tambien en modo fotogramas */
        if (info.v.width > VP_MAX_W || info.v.height > VP_MAX_H) { fail("El video es mayor de 1920x1088: SOMA no lo reproduce"); return 0; }
        vs = (struct mp4_sample *)malloc(sizeof *vs * ((size_t)info.v.nsamples + 1));
        if (!vs) { fail("Sin memoria"); return 0; }
        nv = mp4_build(&info.v, vs, info.v.nsamples);
        static uint8_t hdr[4096]; uint32_t nal = 0;
        hevc_ = info.v.codec == 1;                                                       /* SOMA_582_MEDIA_HEVC */
        uint32_t hn = hevc_ ? mp4_hvcc(info.v.cfg.p, info.v.cfg.n, hdr, sizeof hdr, &nal) : mp4_avcc(info.v.cfg.p, info.v.cfg.n, hdr, sizeof hdr, &nal);
        if (!nv || !hn || !dec_open(hdr, hn, nal, info.v.width, info.v.height)) { fail(hevc_ ? "No se puede abrir el video (H.265 de 8 bits)" : "No se puede abrir el video (H.264)"); return 0; }
    }
    if (info.a.present && C->mode != VP_MODE_FRAMES) {              /* SOMA_622 */
        as = (struct mp4_sample *)malloc(sizeof *as * ((size_t)info.a.nsamples + 1));
        if (!as) { fail("Sin memoria"); return 0; }
        na = mp4_build(&info.a, as, info.a.nsamples);
        const uint8_t *asc = 0; uint32_t an = mp4_esds_asc(info.a.cfg.p, info.a.cfg.n, &asc);
        if (!na || !an || !ad_open(asc, an, &a_rate, &a_ch)) { na = 0; }                       /* sin sonido, pero se ve */
    }
    if (!nv && !na) { fail(C->mode == VP_MODE_AUDIO ? "El video no tiene sonido AAC" : C->mode == VP_MODE_FRAMES ? "El archivo no tiene video (H.264, H.265 o VP9)" : "El video no tiene pistas H.264 o AAC"); return 0; }   /* SOMA_622 */
    if (C->mode == VP_MODE_AUDIO && !na) { fail("El video no tiene sonido AAC"); return 0; }
    C->has_video = nv != 0; C->has_audio = na != 0; C->dur_ms = (uint32_t)info.duration_ms;
    if (C->mode == VP_MODE_PLAY) { C->w = info.v.width; C->h = info.v.height; }
    /* el indice (moov) queda en memoria: las tablas de muestras ya estan copiadas en vs/as, pero cfg apunta dentro */
    return 1;
}

/* SOMA_897_VIDEO_ENTERO: el sonido lejos de la imagen dentro del archivo. Un grabador puede escribir el sonido mucho despues
 * que la imagen del mismo instante (el de SOMA, tras un silencio largo, lo escribia todo al parar). Con un solo anillo de 8 MiB
 * no caben las dos cosas: la imagen retenia el anillo (in_keep), el sonido esperaba unos bytes que nunca llegaban, el reloj (el
 * del sonido) se paraba y la imagen esperaba al reloj: el video se quedaba colgado a la mitad. Ahora, si el siguiente trozo de
 * sonido esta lejos de la imagen, se trae de una vez un bloque de sonido (hasta AQ_CAP, minutos de AAC) a su propio bufer,
 * la descarga vuelve a la imagen y el sonido deja de contar para lo que el anillo debe guardar. */
#define AQ_CAP        (2u << 20)
#define CERCA_ATRAS   (VP_IN_CAP / 4u)
#define CERCA_DELANTE (VP_IN_CAP / 2u)
static uint8_t *aq; static uint32_t aq_ini, aq_fin, aq_pos;   /* muestras [aq_ini, aq_fin) en aq, la de ai en aq_pos */
static uint32_t aq_bloques;                                    /* cuantas veces se ha traido sonido aparte (pruebas) */
static int audio_lejos(void)
{
    if (video_eof || vi >= nv || ai >= na) return 0;
    uint64_t v = vs[vi].off, a = as[ai].off;
    return a + as[ai].size > v + CERCA_DELANTE || a + CERCA_ATRAS < v;
}
static int audio_en_aq(void) { return aq && ai >= aq_ini && ai < aq_fin; }
static int aq_trae(void)                                      /* 1 = hay sonido en aq; 0 = hay que salir; -1 = no se pudo */
{
    if (!aq) { aq = (uint8_t *)malloc(AQ_CAP); if (!aq) return -1; }
    uint32_t i = ai; uint64_t o0 = as[i].off, tot = 0;
    while (i < na && tot + as[i].size <= AQ_CAP) {
        if (i > ai && (as[i].off < o0 || as[i].off + as[i].size > o0 + VP_IN_CAP / 2u)) break;   /* que quepa en el anillo */
        tot += as[i].size; i++;
    }
    if (i == ai) return -1;
    uint64_t vuelta = !video_eof && vi < nv ? vs[vi].off : 0; int con_video = !video_eof && vi < nv;
    if (!refeed(o0)) return 0;
    uint32_t pos = 0;
    for (uint32_t k = ai; k < i; ++k) {
        C->in_keep = as[k].off < o0 ? as[k].off : o0;
        if (in_wait(as[k].off, as[k].size, aq + pos) < 0) { i = k; break; }
        pos += as[k].size;
    }
    aq_ini = ai; aq_fin = i; aq_pos = 0; aq_bloques++;
    VP_DBG("audio: bloque aparte %u..%u (%u bytes) desde %llu\n", ai, i, pos, (unsigned long long)o0);
    if (con_video && !refeed(vuelta)) return 0;
    return i > ai ? 1 : -1;
}

/* ------------------------------------------------------------------ reloj */
static int espera_;                   /* SOMA_1032_VIDEO: sin sonido, tras un salto: el reloj no anda hasta que sale la primera imagen */
static int mira_;                     /* SOMA_1032_VIDEO: en pausa y recien saltado: falta ensenar la imagen de ese sitio */
static uint64_t drained_ms;           /* cuando se acabo el audio y la cola quedo vacia (0 = aun suena) */
static uint64_t clock_us(void)
{
    if (audio_open_) {
        uint64_t fr, us;
        if (E->audio_status(&fr, &us) == 0) {
            if (audio_eof && !pcm_left_n && us + 20000u >= fed_us) {            /* el video sigue tras el final del audio: reloj del sistema */
                if (!drained_ms) drained_ms = E->now_ms();
                return base_us + fed_us + (E->now_ms() - drained_ms) * 1000u;
            }
            return base_us + us;
        }
    }
    if (espera_ && !video_eof) return base_us;
    if (na && !audio_eof) return base_us;                                       /* el audio aun no ha arrancado: el reloj espera */
    return base_us + (E->now_ms() - wall0_ms - wall_paused_ms) * 1000u;
}

static void seek_to(uint64_t t_us)
{
    uint64_t dur = info.duration_ms * 1000u;
    if (dur && t_us > dur) t_us = dur > 500000u ? dur - 500000u : 0;
    if (mkv_) {                                                  /* SOMA_583: las tablas vuelven a empezar en el Cluster de antes */
        nv = na = 0; mk.pos = mkv_seek_pos(&mk, t_us); mk.fin = 0; mk.last_us = 0; mk.cl_tc = 0;
        (void)mk_mas(t_us + MKV_DELANTE_US);
        while (vivo_ && !C->feed_error && !C->quit && !otro_flujo() && (mk.last_us < t_us || (na && as[na - 1].pts_us < t_us) || (nv && vs[nv - 1].pts_us < t_us)) && C->in_end - C->in_keep < VP_IN_CAP - 65536u) { E->sleep_ms(2); if (!mk_mas(t_us + MKV_DELANTE_US)) break; }      /* SOMA_1032: un flujo: que haya llegado hasta alli */
        if (acodec_) od_reset();
    }
    /* el video arranca en la clave anterior a t (se decodifica sin mostrar hasta llegar a t); el audio y el reloj, en t */
    if (nv) { vi = mp4_seek_index(vs, nv, t_us, 1); dec_reset(); if (vi == 0 && vs[0].pts_us > t_us) t_us = vs[0].pts_us; }      /* SOMA_1032: tambien sin sonido, justo donde se pide */
    espera_ = nv && !na; mira_ = nv != 0;
    base_us = t_us;
    if (na) { ai = mp4_seek_index(as, na, t_us, 0); if (as[ai].pts_us < t_us && ai + 1 < na) ai++; base_us = as[ai].pts_us; }
    target_us = t_us; pend = 0; fed_us = 0; drained_ms = 0; audio_eof = na == 0; video_eof = nv == 0; pcm_left_n = 0;
    if (audio_open_) { E->audio_close(); audio_open_ = 0; }
    wall0_ms = E->now_ms(); wall_paused_ms = 0;
    aq_ini = aq_fin = 0;                                         /* SOMA_897_VIDEO_ENTERO */
    uint64_t lo = ~0ULL;
    if (nv && vi < nv) lo = vs[vi].off;
    if (na && ai < na && as[ai].off < lo && !audio_lejos()) lo = as[ai].off;
    if (lo != ~0ULL) C->in_keep = lo;
    C->pos_ms = (uint32_t)(base_us / 1000u);
    C->state = VP_ST_PLAYING;
}

/* ------------------------------------------------------------------ audio: hasta AHEAD_US por delante del reloj */
static int audio_start(void)                                    /* el decodificador ya sabe frecuencia y canales */
{
    if (!adec_format(&a_rate, &a_ch)) return 0;
    if (E->audio_open(a_rate) != 0) { na = 0; audio_eof = 1; C->has_audio = 0; return 0; }      /* frecuencia no admitida: sin sonido */
    audio_open_ = 1; C->audio_rate = a_rate;
    return 1;
}
static int audio_step(uint64_t now)                             /* 1 = ha hecho algo; -1 = faltan bytes */
{
    if (audio_eof) return 0;
    if (pcm_left_n) {                                           /* lo que no cupo antes */
        uint64_t fr = 0, us = 0;
        if (E->audio_status(&fr, &us) != 0 || fr < 4) return 0;
        uint32_t n = pcm_left_n < fr ? pcm_left_n : (uint32_t)(fr & ~3ULL);
        int64_t w = E->audio_write(pcm_left, n);
        if (w <= 0) return 0;
        pcm_left += (uint32_t)w / 2; pcm_left_n -= (uint32_t)w;
        return 1;
    }
    if (ai >= na) { if (mkv_ && !mk.fin) return -1; audio_eof = 1; return 0; }   /* SOMA_583: aun no se ha explorado */
    if (base_us + fed_us > now + AHEAD_US) return 0;
    uint8_t *b;
    if (!audio_en_aq() && audio_lejos()) {                      /* SOMA_897_VIDEO_ENTERO */
        int t = aq_trae();
        if (t == 0) return 0;
        if (t < 0) { audio_eof = 1; return 0; }
    }
    if (audio_en_aq()) {
        b = aq + aq_pos; aq_pos += as[ai].size;
    } else {
        b = need_scratch(as[ai].size + 16);
        if (!b) { audio_eof = 1; return 0; }
        int r = in_read(as[ai].off, as[ai].size, b);
        if (r == 0) return -1;
        if (r < 0) { audio_eof = 1; return 0; }
    }
    const int16_t *pcm = 0; uint32_t bytes = adec_decode(b, as[ai].size, &pcm);
    ai++;
    if (!bytes) { if (ai > 2) C->errors = C->errors + 1; VP_DBG("audio: cuadro %u sin salida\n", ai - 1); return 1; }   /* los primeros cuadros pueden no dar salida */
    if (!audio_open_ && !audio_start()) return 1;
    uint32_t frames = bytes / (2u * a_ch);
    if (a_ch != 2) {                                            /* la cola del nucleo es estereo */
        if (frames * 2 > mix_cap) { free(mix); mix_cap = frames * 2 + 4096; mix = (int16_t *)malloc(sizeof(int16_t) * mix_cap); if (!mix) { mix_cap = 0; return 1; } }
        for (uint32_t i = 0; i < frames; ++i) {
            if (a_ch == 1) { mix[2 * i] = mix[2 * i + 1] = pcm[i]; }
            else { mix[2 * i] = pcm[(size_t)i * a_ch]; mix[2 * i + 1] = pcm[(size_t)i * a_ch + 1]; }
        }
        pcm = mix;
    }
    fed_us += (uint64_t)frames * 1000000u / a_rate;
    pcm_left = pcm; pcm_left_n = frames * 4;
    return 1;
}

/* ------------------------------------------------------------------ video */
static uint64_t ult_pub_ms;           /* SOMA_581: cuando se publico el ultimo fotograma */
static int pend_yuv;                  /* SOMA_1625_VIDEO_GRAFICA: el fotograma pendiente va sin pasar a XRGB */
static void publish(void)
{
    C->w = pend_w; C->h = pend_h; C->frame_buf = (uint32_t)back | (pend_yuv ? VP_FB_YUV : 0u); C->frame_seq = C->frame_seq + 1;
    C->frames_shown = C->frames_shown + 1;
    back ^= 1; pend = 0;
    ult_pub_ms = E->now_ms(); mira_ = 0;
    if (espera_) { espera_ = 0; wall0_ms = ult_pub_ms; wall_paused_ms = 0; if (pend_pts > base_us) base_us = pend_pts; }
}
/* SOMA_1118_SALTOS: camino del punto del salto se decodifica desde la clave de antes (hasta cinco segundos en YouTube). Los fotogramas H.264 de los que
 * ninguno depende (nal_ref_idc 0) no hacen falta: ni se decodifican. Suelen ser la mitad */
static int sobra_h264(const uint8_t *s, uint32_t n)
{
    uint32_t p = 0, hay = 0;
    if (hevc_ || nal_n < 1 || nal_n > 4) return 0;
    while (p + nal_n < n) {
        uint32_t z = 0; for (uint32_t i = 0; i < nal_n; ++i) z = z << 8 | s[p + i];
        p += nal_n; if (!z || z > n - p) return 0;
        uint32_t t = s[p] & 31u; if (t == 7 || t == 8) return 0;
        if (t >= 1 && t <= 5) { if (s[p] >> 5 & 3u) return 0; hay = 1; }
        p += z;
    }
    return (int)hay;
}
static int video_step(uint64_t now)                             /* 1 = ha hecho algo; -1 = faltan bytes */
{
    if (pend) {
        if (espera_ || now + EARLY_US >= pend_pts) { publish(); return 1; }
        return 0;
    }
    if (video_eof) return 0;
    if (vi >= nv && mkv_ && !mk.fin) return -1;                 /* SOMA_583: aun no se ha explorado */
    int flush = vi >= nv; uint8_t *b = 0;
    if (!flush) {
        b = need_scratch(vs[vi].size + 16);
        if (!b) { video_eof = 1; return 0; }
        int r = in_read(vs[vi].off, vs[vi].size, b);
        if (r == 0) return -1;
        if (r < 0) { video_eof = 1; return 0; }
    }
    if (!flush && vs[vi].pts_us < target_us && sobra_h264(b, vs[vi].size)) { vi++; return 1; }
    /* se convierte a color solo si se va a ver: ni antes del punto del salto ni con mucho retraso */
    uint64_t pts_guess = flush ? now : vs[vi].pts_us;
    int show = pts_guess >= target_us && (pts_guess + LATE_US >= now || vi + 1 >= nv);
    if (!show && pts_guess >= target_us && E->now_ms() - ult_pub_ms > 250u) show = 1;   /* SOMA_581: con el equipo justo, a saltos, pero se ve */
    int got = 0; uint32_t ts = 0, w = 0, h = 0;
    vp_crudo = C->quiere_yuv != 0;                              /* SOMA_1625_VIDEO_GRAFICA */
    int ok = flush ? dec_decode(0, 0, 0, fbuf[back], info.v.width, &got, &ts, &w, &h)
                   : dec_decode(b, vs[vi].size, vi, show ? fbuf[back] : 0, info.v.width, &got, &ts, &w, &h);
    if (!ok && !flush) { C->errors = C->errors + 1; VP_DBG("video: error en la muestra %u\n", vi); }
    if (!flush) vi++;
    if (got && ts < nv) {
        uint64_t pts = vs[ts].pts_us;
        if (pts >= target_us && (show || flush)) { pend = 1; pend_pts = pts; pend_w = w; pend_h = h; pend_yuv = vp_crudo; }
        else if (pts >= target_us) { C->frames_late = C->frames_late + 1; VP_DBG("video: tarde ts %u\n", ts); }
    } else if (got) { VP_DBG("video: ts raro %u\n", ts);
    } else if (flush && !got) video_eof = 1;
    return 1;
}

/* ------------------------------------------------------------------ SOMA_253: solo audio -> PCM 16 kHz mono */
/* Reduccion por promedio de area (cada muestra de salida es la media del tramo de entrada que le toca): filtra lo que sobra por
 * encima de 8 kHz sin necesitar un filtro aparte, y con 48000 o 44100 Hz de entrada es mas que suficiente para voz. */
struct vp_rs { uint32_t rate; uint32_t fill; int64_t acc; };
static uint32_t rs_run(struct vp_rs *r, const int16_t *pcm, uint32_t frames, uint32_t ch, int16_t *out, uint32_t outmax)
{
    uint32_t no = 0;
    for (uint32_t i = 0; i < frames; ++i) {
        int32_t x = 0;
        if (ch == 1) x = pcm[i];
        else { x = ((int32_t)pcm[(size_t)i * ch] + (int32_t)pcm[(size_t)i * ch + 1]) / 2; }
        uint32_t left = VP_OUT_RATE;                              /* cada muestra de entrada "dura" 16000 unidades; cada de salida, "rate" */
        while (left) {
            uint32_t take = r->rate - r->fill; if (take > left) take = left;
            r->acc += (int64_t)x * take; r->fill += take; left -= take;
            if (r->fill == r->rate) {
                if (no < outmax) out[no++] = (int16_t)(r->acc / (int64_t)r->rate);
                r->acc = 0; r->fill = 0;
            }
        }
    }
    return no;
}
static int out_put(const int16_t *s, uint32_t n)                 /* al anillo de salida; 0 = hay que salir */
{
    uint32_t bytes = n * 2u, done = 0;
    uint8_t *ob = (uint8_t *)C + VP_FR_OFF;
    const uint8_t *sb = (const uint8_t *)s;
    while (done < bytes) {
        uint64_t w = C->out_w, r = C->out_r;
        uint64_t room = r <= w && w - r <= VP_OUT_CAP ? VP_OUT_CAP - (w - r) : 0;
        if (room < 2) { if (C->quit) return 0; E->sleep_ms(4); continue; }
        uint32_t c = bytes - done; if ((uint64_t)c > room) c = (uint32_t)room;
        uint32_t p = (uint32_t)(w % VP_OUT_CAP), first = VP_OUT_CAP - p < c ? VP_OUT_CAP - p : c;
        memcpy(ob + p, sb + done, first);
        if (first < c) memcpy(ob, sb + done + first, c - first);
        done += c;
        C->out_w = w + c;
    }
    return 1;
}
int vp_out_put(const int16_t *s, uint32_t n) { return out_put(s, n); }
/* SOMA_626_MONTAJE_SONIDO: remuestreo estereo lineal (de cualquier frecuencia a out_rate), con lo que quedo de la vuelta anterior */
struct vp_rs2 { uint64_t pos; int16_t prev[2]; int hay; };
static uint32_t rs2_run(struct vp_rs2 *r, const int16_t *pcm, uint32_t n, uint32_t ch, uint32_t rin, uint32_t rout, int16_t *o, uint32_t cap)
{
    uint32_t k = 0;
    if (rin == rout) {
        for (; k < n && k < cap; ++k) { o[2 * k] = pcm[(size_t)k * ch]; o[2 * k + 1] = ch > 1 ? pcm[(size_t)k * ch + 1] : pcm[(size_t)k * ch]; }
        return k;
    }
    uint64_t paso = ((uint64_t)rin << 16) / rout;
    if (!r->hay && n) { r->prev[0] = pcm[0]; r->prev[1] = ch > 1 ? pcm[1] : pcm[0]; r->hay = 1; }
    while (k < cap) {
        uint64_t i = r->pos >> 16; int32_t f = (int32_t)(r->pos & 0xFFFF);
        if (i >= n) break;
        int32_t a0, a1, b0 = pcm[i * ch], b1 = ch > 1 ? pcm[i * ch + 1] : pcm[i * ch];
        if (i == 0) { a0 = r->prev[0]; a1 = r->prev[1]; } else { a0 = pcm[(i - 1) * ch]; a1 = ch > 1 ? pcm[(i - 1) * ch + 1] : a0; }
        o[2 * k] = (int16_t)(a0 + ((b0 - a0) * f >> 16)); o[2 * k + 1] = (int16_t)(a1 + ((b1 - a1) * f >> 16));
        k++; r->pos += paso;
    }
    if (n) { r->prev[0] = pcm[(size_t)(n - 1) * ch]; r->prev[1] = ch > 1 ? pcm[(size_t)(n - 1) * ch + 1] : r->prev[0]; }
    r->pos -= (uint64_t)n << 16;
    return k;
}
static int vp_extract(void)
{
    C->state = VP_ST_LOADING;
    if (C->out_rate) {                                             /* SOMA_626: MP3, FLAC y Ogg Vorbis por su camino */
        while (!C->file_size) { if (C->quit || C->feed_error) { fail("No llega el archivo"); while (!C->quit) E->sleep_ms(20); return 1; } E->sleep_ms(5); }
        uint8_t head[64]; uint32_t hn = C->file_size < sizeof head ? (uint32_t)C->file_size : (uint32_t)sizeof head;
        if (in_wait(0, hn, head) > 0) { int t = vp_aud_tipo(head, hn); if (t > 0) return vp_aud_extrae(t); if (t < 0) { fail("Ogg Opus: SOMA aun no tiene su decodificador"); while (!C->quit) E->sleep_ms(20); return 1; } }
    }
    if (!load()) { while (!C->quit) E->sleep_ms(20); return 1; }
    if (mkv_ && !mk_mas(~0ULL)) { while (!C->quit) E->sleep_ms(20); return 1; }   /* SOMA_583: entero (se lee todo de todas formas) */
    uint64_t limit_us = C->out_max_ms ? (uint64_t)C->out_max_ms * 1000u : 0, pcm_us = 0;
    struct vp_rs rs; memset(&rs, 0, sizeof rs);
    static int16_t ob[8192];
    C->state = VP_ST_PLAYING; C->out_ms = 0;
    C->dur_ms = info.duration_ms;
    uint32_t n_ok = 0;
    /* SOMA_626: estereo a out_rate desde out_from_ms: se empieza dos tramas antes (el decodificador necesita arrancar) y se tira
     * lo de antes del punto */
    uint32_t orate = C->out_rate; uint64_t desde_us = orate ? (uint64_t)C->out_from_ms * 1000u : 0;
    struct vp_rs2 r2; memset(&r2, 0, sizeof r2);
    ai = 0;
    if (desde_us) { while (ai < na && as[ai].pts_us + 1000u < desde_us) ai++; ai = ai >= 2 ? ai - 2 : 0; }
    if (limit_us && orate) limit_us += desde_us;
    for (; ai < na && !C->quit; ++ai) {
        if (limit_us && as[ai].pts_us >= limit_us) break;
        uint8_t *b = need_scratch(as[ai].size + 16);
        if (!b) { fail("Sin memoria"); break; }
        C->in_keep = as[ai].off;
        int r = in_wait(as[ai].off, as[ai].size, b);
        if (r < 0) { if (!n_ok) fail("La descarga del video se ha cortado"); break; }       /* se corto con algo hecho: se entrega lo que hay */
        const int16_t *pcm = 0; uint32_t bytes = adec_decode(b, as[ai].size, &pcm);
        if (!bytes) { if (ai > 2) C->errors = C->errors + 1; continue; }
        if (!adec_format(&a_rate, &a_ch)) continue;
        if (!rs.rate) rs.rate = a_rate;
        uint32_t frames = bytes / (2u * a_ch);
        if (orate) {                                                /* SOMA_626 */
            uint64_t t_us = as[ai].pts_us; uint32_t salto = 0;
            if (t_us < desde_us) { uint64_t s = (desde_us - t_us) * a_rate / 1000000u; if (s >= frames) { n_ok++; continue; } salto = (uint32_t)s; }
            for (uint32_t f0 = salto; f0 < frames; ) {
                uint32_t nf = frames - f0 > 1024u ? 1024u : frames - f0;
                uint32_t no = rs2_run(&r2, pcm + (size_t)f0 * a_ch, nf, a_ch, a_rate, orate, ob, 4096);
                if (no && !out_put(ob, no * 2u)) goto fin;
                f0 += nf;
            }
            n_ok++;
            pcm_us = t_us + (uint64_t)frames * 1000000u / a_rate;
            C->out_ms = (uint32_t)((pcm_us > desde_us ? pcm_us - desde_us : 0) / 1000u); C->pos_ms = (uint32_t)(pcm_us / 1000u);
            if ((n_ok & 31u) == 0) E->sleep_ms(1);
            continue;
        }
        for (uint32_t f0 = 0; f0 < frames; ) {                    /* a trozos: la salida cabe en ob */
            uint32_t nf = frames - f0 > 4096u ? 4096u : frames - f0;
            uint32_t no = rs_run(&rs, pcm + (size_t)f0 * a_ch, nf, a_ch, ob, 8192);
            if (no && !out_put(ob, no)) goto fin;
            f0 += nf;
        }
        n_ok++;
        pcm_us += (uint64_t)frames * 1000000u / a_rate;
        C->out_ms = (uint32_t)(pcm_us / 1000u); C->pos_ms = C->out_ms;
        if ((n_ok & 31u) == 0) E->sleep_ms(1);                    /* deja respirar al resto del sistema */
    }
fin:
    if (C->state == VP_ST_ERROR) { while (!C->quit) E->sleep_ms(20); return 1; }
    if (!n_ok) { fail("No se ha podido decodificar el sonido del video"); while (!C->quit) E->sleep_ms(20); return 1; }
    C->state = VP_ST_ENDED;
    while (!C->quit) E->sleep_ms(15);
    return 0;
}

/* ------------------------------------------------------------------ SOMA_622_MONTAJE_DECOD: modo fotogramas (el editor de video)
 * Sin reloj: se decodifica tan deprisa como el nucleo recoja. Cada fotograma con instante >= el punto pedido se convierte a color
 * (directamente en el bufer que toca o, si hay que reducirlo, en "entero" y de ahi se reduce) y espera a que el nucleo haya recogido
 * el anterior para publicarse. Los de antes del punto se decodifican sin convertir (hacen falta como referencia). */
static uint32_t *entero; static uint32_t entero_px;
static uint32_t *tmp_h; static uint32_t tmp_px;              /* la pasada horizontal (dw x sh) */
/* un eje de la reduccion por promedio de area exacto (pesos en 16.16): n_out muestras de salida a partir de n_in de entrada.
 * get(i) da la muestra i de entrada; put(o, r, g, b) recibe la de salida */
static uint32_t ar_w; static uint64_t ar_step;
static inline void ar_pix(uint32_t o, uint32_t *ini, uint32_t *fin, uint64_t *a, uint64_t *b)
{
    *a = (uint64_t)o * ar_step; *b = (uint64_t)(o + 1) * ar_step;
    *ini = (uint32_t)(*a >> 16); *fin = (uint32_t)((*b - 1) >> 16); if (*fin >= ar_w) *fin = ar_w - 1;
}
/* reduce s (sw x sh, fila de ss pixeles) a d (dw x dh, fila de dw): cada pixel de salida es la media, ponderada por la superficie
 * que cubre, de los pixeles de origen que caen en su rectangulo (como "area" de ffmpeg o BOX de Pillow) */
static void reduce(const uint32_t *s, uint32_t ss, uint32_t sw, uint32_t sh, uint32_t *d, uint32_t dw, uint32_t dh)
{
    if ((uint64_t)dw * sh > tmp_px) { free(tmp_h); tmp_h = (uint32_t *)malloc((size_t)dw * sh * 4u); tmp_px = tmp_h ? dw * sh : 0; if (!tmp_h) return; }
    ar_w = sw; ar_step = ((uint64_t)sw << 16) / dw;
    for (uint32_t y = 0; y < sh; ++y) {                          /* horizontal: fila a fila */
        const uint32_t *f = s + (size_t)y * ss; uint32_t *o = tmp_h + (size_t)y * dw;
        for (uint32_t x = 0; x < dw; ++x) {
            uint32_t i0, i1; uint64_t a, b; ar_pix(x, &i0, &i1, &a, &b);
            uint64_t r = 0, g = 0, bl = 0, tw = 0;
            for (uint32_t i = i0; i <= i1; ++i) {
                uint64_t lo = (uint64_t)i << 16, hi = lo + 65536u; if (lo < a) lo = a; if (hi > b) hi = b;
                uint64_t wgt = hi > lo ? hi - lo : 0; uint32_t v = f[i];
                r += wgt * ((v >> 16) & 255u); g += wgt * ((v >> 8) & 255u); bl += wgt * (v & 255u); tw += wgt;
            }
            if (!tw) tw = 1;
            o[x] = (uint32_t)((r + tw / 2) / tw) << 16 | (uint32_t)((g + tw / 2) / tw) << 8 | (uint32_t)((bl + tw / 2) / tw);
        }
    }
    ar_w = sh; ar_step = ((uint64_t)sh << 16) / dh;
    for (uint32_t y = 0; y < dh; ++y) {                          /* vertical */
        uint32_t i0, i1; uint64_t a, b; ar_pix(y, &i0, &i1, &a, &b);
        for (uint32_t x = 0; x < dw; ++x) {
            uint64_t r = 0, g = 0, bl = 0, tw = 0;
            for (uint32_t i = i0; i <= i1; ++i) {
                uint64_t lo = (uint64_t)i << 16, hi = lo + 65536u; if (lo < a) lo = a; if (hi > b) hi = b;
                uint64_t wgt = hi > lo ? hi - lo : 0; uint32_t v = tmp_h[(size_t)i * dw + x];
                r += wgt * ((v >> 16) & 255u); g += wgt * ((v >> 8) & 255u); bl += wgt * (v & 255u); tw += wgt;
            }
            if (!tw) tw = 1;
            d[(size_t)y * dw + x] = (uint32_t)((r + tw / 2) / tw) << 16 | (uint32_t)((g + tw / 2) / tw) << 8 | (uint32_t)((bl + tw / 2) / tw);
        }
    }
}
static int vp_frames(void)
{
    C->state = VP_ST_LOADING;
    if (!load()) { while (!C->quit) E->sleep_ms(20); return 1; }
    if (!nv) { fail("El archivo no tiene video que SOMA sepa leer"); while (!C->quit) E->sleep_ms(20); return 1; }
    if (mkv_ && !mk_mas(~0ULL)) { while (!C->quit) E->sleep_ms(20); return 1; }       /* el indice entero: se salta a cualquier sitio */
    uint32_t sw = info.v.width, mw = C->max_w;
    int red = mw >= 16 && mw < sw;
    if (red) {
        entero_px = info.v.width * info.v.height;
        entero = (uint32_t *)malloc((size_t)entero_px * 4u);
        if (!entero) { fail("Sin memoria para el video"); while (!C->quit) E->sleep_ms(20); return 1; }
    }
    vi = 0; target_us = 0; video_eof = 0; dec_reset();
    int pendf = 0, bk = 0; uint32_t pw = 0, ph = 0, pms = 0, hechos = 0;
    C->state = VP_ST_PLAYING;
    while (!C->quit) {
        if (C->cmd_seq != C->cmd_ack) {
            uint32_t sq = C->cmd_seq;
            if (C->cmd == VP_CMD_SEEK) {
                uint64_t t = (uint64_t)C->cmd_arg * 1000u;
                vi = mp4_seek_index(vs, nv, t, 1); dec_reset(); target_us = t; pendf = 0; video_eof = 0;
                C->state = VP_ST_PLAYING;
            }
            C->cmd_ack = sq;
            continue;
        }
        if (pendf) {                                             /* listo: se publica cuando el nucleo ha recogido el anterior */
            if (C->frame_ack != C->frame_seq) { E->sleep_ms(1); continue; }
            C->w = pw; C->h = ph; C->frame_pts_ms = pms; C->frame_gen = C->cmd_ack; C->frame_buf = (uint32_t)bk;
            C->frame_seq = C->frame_seq + 1; C->frames_shown = C->frames_shown + 1; C->pos_ms = pms;
            bk ^= 1; pendf = 0;
            continue;
        }
        if (video_eof) { C->state = VP_ST_ENDED; E->sleep_ms(5); continue; }
        int flush = vi >= nv; uint8_t *b = 0;
        if (!flush) {
            b = need_scratch(vs[vi].size + 16);
            if (!b) { fail("Sin memoria"); continue; }
            C->in_keep = vs[vi].off;
            int r = in_wait(vs[vi].off, vs[vi].size, b);
            if (r < 0) { video_eof = 1; continue; }
        }
        if (!flush && vs[vi].pts_us < target_us && sobra_h264(b, vs[vi].size)) { vi++; continue; }      /* SOMA_1118 */
        /* con fotogramas B el orden de salida no es el de entrada: se convierte desde un poco antes del punto pedido */
        int conv = flush || vs[vi].pts_us + 1000000u >= target_us;
        uint32_t *dst = conv ? (red ? entero : fbuf[bk]) : 0;
        int got = 0; uint32_t ts = 0, w = 0, h = 0;
        int ok = dec_decode(flush ? 0 : b, flush ? 0 : vs[vi].size, flush ? 0 : vi, dst, sw, &got, &ts, &w, &h);
        if (!ok && !flush) C->errors = C->errors + 1;
        if (!flush) vi++;
        if (got && ts < nv && dst) {
            uint64_t pts = vs[ts].pts_us;
            if (pts >= target_us && w >= 16 && h >= 16 && w <= sw && h <= info.v.height) {
                if (red) {
                    uint32_t ow = mw & ~1u, oh = (uint32_t)(((uint64_t)h * ow + w / 2) / w) & ~1u; if (oh < 16) oh = 16;
                    reduce(entero, sw, w, h, fbuf[bk], ow, oh); pw = ow; ph = oh;
                } else { pw = w; ph = h; }
                /* el bufer publicado tiene filas de "w" pixeles: si el decodificador escribio con paso sw > w, se compactan */
                if (!red && sw != w) for (uint32_t y = 1; y < h; ++y) memmove(fbuf[bk] + (size_t)y * w, fbuf[bk] + (size_t)y * sw, (size_t)w * 4u);
                pms = (uint32_t)(pts / 1000u); pendf = 1;
            }
        } else if (flush && !got) video_eof = 1;
        if ((++hechos & 7u) == 0) E->sleep_ms(0);               /* deja respirar al resto del sistema */
    }
    return 0;
}
/* SOMA_1118_SALTOS: fuera el flujo de antes y a esperar a que el nucleo ponga el nuevo. Se quedan el proceso, el decodificador y la ultima imagen.
 * Devuelve desde donde se quiere ver (us); 0 = hay que salir */
static int suelta_flujo(uint64_t *t_us)
{
    if (audio_open_) { E->audio_close(); audio_open_ = 0; }
    pcm_left_n = 0; pend = 0; nv = na = vi = ai = 0; aq_ini = aq_fin = 0; audio_eof = video_eof = 1; mira_ = espera_ = 0; drained_ms = 0;
    free(mk.v.priv); free(mk.a.priv); free(mk.cues); memset(&mk, 0, sizeof mk); memset(&info, 0, sizeof info); mkv_ = vivo_ = 0;
    C->err[0] = 0; C->buffering = 0; C->in_keep = 0; C->state = VP_ST_LOADING;
    uint32_t s = C->cmd_seq; *t_us = (uint64_t)C->cmd_arg * 1000u; C->flujo_visto = s;
    while (C->flujo_ok != s) { if (C->quit) return 0; E->sleep_ms(1); }
    C->cmd_ack = s;
    return 1;
}
static void suelta_anillo(void)
{
    uint64_t lo = ~0ULL;
    if (!video_eof && vi < nv) lo = vs[vi].off;
    if (!audio_eof && ai < na && as[ai].off < lo && !audio_en_aq() && !audio_lejos()) lo = as[ai].off;   /* SOMA_897 */
    if (lo != ~0ULL && lo > C->in_keep) C->in_keep = lo;
}

int vp_run(struct vp_env *env, void *shared)
{
    E = env; C = (struct vp_ctrl *)shared; ring = (uint8_t *)shared + VP_IN_OFF;
    fbuf[0] = (uint32_t *)((uint8_t *)shared + VP_FR_OFF); fbuf[1] = (uint32_t *)((uint8_t *)shared + VP_FR_OFF + VP_FR_BYTES);
    while (C->magic != VP_MAGIC) { E->sleep_ms(5); }
    C->simd = (uint32_t)vp_simd_nivel() + 1u;                            /* SOMA_863_VIDEO_SIMD: que rutinas de video se usan */
    if (C->mode == VP_MODE_AUDIO) return vp_extract();
    if (C->mode == VP_MODE_FRAMES) return vp_frames();           /* SOMA_622_MONTAJE_DECOD */
    if (C->mode == VP_MODE_CODIFICA) return vp_codifica();      /* SOMA_631_MONTAJE_RING3 */
    C->state = VP_ST_LOADING;
    {   /* SOMA_581_MEDIA_AUDIO: MP3, FLAC y Ogg Vorbis van por su propio camino (vp_aud.c) */
        while (!C->file_size && !otro_flujo()) { if (C->quit || C->feed_error) { fail("No llega el archivo"); while (!C->quit) E->sleep_ms(20); return 1; } E->sleep_ms(5); }
        uint8_t head[64]; uint32_t hn = C->file_size < sizeof head ? (uint32_t)C->file_size : (uint32_t)sizeof head;
        if (!otro_flujo() && in_wait(0, hn, head) > 0) { int t = vp_aud_tipo(head, hn); if (t) return vp_aud_run(t); }
    }
    uint64_t otro_us = 0; int otro = 0;                          /* SOMA_1118_SALTOS */
nuevo:
    if (!load()) { while (!C->quit && !otro_flujo()) E->sleep_ms(5); if (C->quit || !suelta_flujo(&otro_us)) return 1; otro = 1; goto nuevo; }
    if (otro) seek_to(otro_us);
    else if (!otro_flujo()) {   /* SOMA_1032_VIDEO: donde se pide desde el principio; un flujo empieza en su primer sonido (la imagen, en la clave de antes) */
        uint32_t s = C->cmd_seq; seek_to(s != C->cmd_ack && C->cmd == VP_CMD_SEEK ? (uint64_t)C->cmd_arg * 1000u : vivo_ && na ? as[0].pts_us : 0); C->cmd_ack = s;
    }
    uint64_t pause_t0 = 0, antes_ms = 0; int was_paused = 0;
    while (!C->quit) {
        if (otro_flujo()) { if (!suelta_flujo(&otro_us)) break; otro = 1; goto nuevo; }      /* SOMA_1118_SALTOS */
        if (C->cmd_seq != C->cmd_ack) {
            uint32_t s = C->cmd_seq;
            if (C->cmd == VP_CMD_FLUJO) continue;               /* ha llegado justo ahora: lo mira la vuelta siguiente */
            if (C->cmd == VP_CMD_SEEK) seek_to((uint64_t)C->cmd_arg * 1000u);
            C->cmd_ack = s;
            was_paused = 0;
        }
        if (C->state == VP_ST_ERROR) { E->sleep_ms(20); continue; }
        if (C->paused) {
            if (!was_paused) { was_paused = 1; pause_t0 = E->now_ms(); }
            antes_ms = 0;
            if (mira_) {                                         /* SOMA_1032: un salto en pausa ensena la imagen de alli, como en cualquier reproductor */
                if (mkv_ && !mk.fin && mk.last_us < target_us + MKV_DELANTE_US) (void)mk_mas(target_us + 2u * MKV_DELANTE_US);
                int v = video_step(pend ? pend_pts : target_us); suelta_anillo(); C->pos_ms = (uint32_t)(base_us / 1000u);
                if (video_eof && !pend) mira_ = 0;
                if (v > 0) continue;
            }
            E->sleep_ms(12); continue;
        }
        if (was_paused) { was_paused = 0; wall_paused_ms += E->now_ms() - pause_t0; }
        uint64_t now = clock_us();
        if (mkv_ && !mk.fin && mk.last_us < now + MKV_DELANTE_US) (void)mk_mas(now + 2u * MKV_DELANTE_US);   /* SOMA_583 */
        int a = audio_step(now);
        for (int k = 0; k < 16 && a > 0; k++) { int a2 = audio_step(now); if (a2 <= 0) break; }   /* SOMA_581: el sonido primero (un video pesado ya no lo corta) */
        int v = video_step(now);
        int starving = (a < 0 && (video_eof || v <= 0)) || (v < 0 && a <= 0 && !pend);
        if (C->feed_error && (a < 0 || v < 0)) { if (a < 0) audio_eof = 1; if (v < 0) video_eof = 1; }
        C->buffering = starving && !C->feed_error;
        if (vivo_ && starving && !info.a.present && antes_ms) wall_paused_ms += E->now_ms() - antes_ms;      /* SOMA_1032: sin sonido el reloj es el del sistema: parado mientras no llega nada */
        antes_ms = E->now_ms();
        /* lo que el nucleo puede soltar del anillo: por debajo de la siguiente muestra de cada pista */
        suelta_anillo();
        uint64_t dur = info.duration_ms;
        uint32_t pos = (uint32_t)(now / 1000u); if (dur && pos > dur) pos = (uint32_t)dur;
        C->pos_ms = pos;
        if (audio_eof && video_eof && !pend && !pcm_left_n) {
            int drained = 1;
            if (audio_open_) { uint64_t fr, us; drained = E->audio_status(&fr, &us) != 0 || us + 30000u >= fed_us; }
            if (drained || C->feed_error) { C->state = VP_ST_ENDED; if (dur) C->pos_ms = (uint32_t)dur; E->sleep_ms(15); continue; }
        }
        if (a <= 0 && v <= 0) E->sleep_ms(starving ? 8 : 2);
    }
    if (audio_open_) E->audio_close();
    return 0;
}
