/* SOMA_PARCHE_023_MEDIA: ver media.h
 *
 * Reparto del trabajo:
 *   - hilo mediad: abre el archivo del almacen BIGFS, decodifica (jpeg.c / avi.c / wav.c, los mismos que usa el reproductor
 *     de usuario vidplay), alimenta la FIFO de audio sin bloquear y publica el ultimo fotograma en un buffer doble;
 *   - la ventana (GUI, ~30 fps): dibuja el buffer publicado escalado al area de video, la lista de archivos y los controles.
 * Sincronizacion: reloj maestro = reloj de audio (bytes de DATOS ya sonados); sin audio o cuando este se acaba, el tiempo
 * del sistema anclado donde se quedo. Un fotograma sale cuando reloj >= pts - 10 ms; los que van > 60 ms tarde se saltan
 * sin decodificar (el ultimo siempre se muestra). El planificador del kernel es cooperativo: el hilo cede la CPU en cada
 * espera y en cada lectura de disco; la ventana y el hilo nunca se ejecutan a la vez, por eso no hacen falta cerrojos. */
#include "media.h"
#include "fb.h"
#include "gui_font.h"
#include "sysicon.h"
#include "mem.h"
#include "thread.h"
#include "idt.h"
#include "console.h"
#include "bigfs.h"
#include "bigfs_glue.h"
#include "audio_sys.h"
#include "avi.h"
#include "jpeg.h"
#include "wav.h"
#include "unidades.h"   /* SOMA_435_MEDIA: /usuario (exFAT) */
#include "fs.h"         /* SOMA_435_MEDIA: archivos del sistema (RamFS) */
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#define ME_VP 1         /* SOMA_580_MEDIA_MP4: MP4 (H.264 + AAC) y demas en el reproductor aislado de ring 3 (vplay, el de YouTube) */
#include "../user/vplay/vp_abi.h"
#endif

#define MAXF        160             /* SOMA_435_MEDIA: 160 (eran 24): tambien las carpetas Videos, Audio y Descargas de /usuario */
#define MAXPIX      (1280u * 720u)
#define VBUF_BYTES  (256u * 1024u)
#define LATE_US     60000u
#define EARLY_US    10000u
#define LEAD_MS     400u            /* audio que se mantiene por delante en la FIFO */
#define IDLE_STOP_MS 2500u          /* sin dibujar la ventana durante tanto tiempo: se asume cerrada */

enum { ST_IDLE = 0, ST_LOADING, ST_PLAYING, ST_PAUSED, ST_ENDED, ST_ERROR };

struct entry { char path[BIGFS_PATH_MAX + 1]; uint8_t kind, usu; uint64_t size; };   /* kind 1 = AVI, 2 = WAV, 3 = otro formato (no se puede reproducir), 4 = lo reproduce vplay (SOMA_580); usu: de /usuario */

static struct entry files[MAXF];
static int nfiles, sel, list_scroll, scanned;

/* ---- estado compartido hilo <-> ventana ---- */
static volatile int state = ST_IDLE;
static volatile int thread_alive;
static volatile int cmd_stop, cmd_pause, cmd_open;
static volatile int64_t cmd_seek_us = -1;
static char cmd_path[BIGFS_PATH_MAX + 1];
static char cur_path[BIGFS_PATH_MAX + 1];
static char msg[112];
static uint32_t *fbuf[2];
static uint32_t fbuf_px;
static volatile int front = -1;
static uint32_t fw, fh;
static volatile uint64_t pos_us, dur_us;
static uint32_t st_frames, st_shown, st_dropped, st_bad, st_late_ms, st_gaps;
static uint32_t st_simd;                     /* SOMA_863_VIDEO_SIMD: rutinas de video del reproductor aislado (vps_info.simd) */
static uint64_t st_audio_bytes;
static volatile uint64_t last_render_ms;
static volatile int gui_seen;                /* la ventana se ha dibujado alguna vez: solo entonces vale la deteccion de 'ventana cerrada' */
static int is_audio_only;
static uint32_t me_ver = 1, me_anima;                     /* SOMA_557_MEDIA_QUIETA: la version de la ventana */
static volatile uint32_t me_fseq;                         /* SOMA_579_MEDIA_COMPLETA: sube con cada fotograma publicado */
static volatile int me_completa_pide;                     /* SOMA_579: la pantalla completa, pedida (la atiende el escritorio) */
static uint64_t me_clic_ms; static int32_t me_clic_x, me_clic_y;   /* SOMA_579: doble clic en la imagen */
/* SOMA_250_YOUTUBE: fuente que CRECE mientras se reproduce (la da quien descarga, p. ej. la aplicacion YouTube). El reproductor
 * solo lee lo que ya ha llegado; si se queda sin datos espera ("cargando") en vez de dar el video por terminado. */
static struct media_stream g_stream;                 /* la pedida con media_play_stream */
static struct media_stream ses_stream;               /* la de la sesion en curso */
static volatile int stream_on;                       /* la sesion en curso lee de ses_stream */
static volatile int stream_pending;                  /* pedido un flujo que la sesion aun no ha tomado */
static volatile int buffering;                       /* esperando datos de la fuente */
static uint64_t movi_decl;                           /* final de movi segun la cabecera (en un flujo: "abierto") */
static uint64_t stall_ms;                            /* reloj de pared: instante en que empezo la espera (0 = no espera) */
#define STREAM_TAG "yt:"
static int is_stream_path(const char *p) { return p && p[0] == 'y' && p[1] == 't' && p[2] == ':'; }
static uint8_t vu[48];                       /* niveles del ultimo audio para la visualizacion de los WAV */
static int vu_n;

/* ---- helpers ---- */
static void scopy(char *d, const char *s, uint32_t max) { uint32_t i = 0; while (s && s[i] && i + 1 < max) { d[i] = s[i]; i++; } d[i] = 0; }
static uint32_t slen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static int seq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static char lc(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int has_ext(const char *n, const char *ext)
{
    uint32_t a = slen(n), b = slen(ext);
    if (a < b) return 0;
    for (uint32_t i = 0; i < b; ++i) if (lc(n[a - b + i]) != ext[i]) return 0;
    return 1;
}
static void setmsg(const char *a, const char *b)
{
    uint32_t p = 0;
    while (a && *a && p + 1 < sizeof msg) msg[p++] = *a++;
    while (b && *b && p + 1 < sizeof msg) msg[p++] = *b++;
    msg[p] = 0;
}
static void put_dec(char *o, uint32_t max, uint32_t *p, uint64_t v)
{
    char b[24]; int i = 23; b[i] = 0; if (!v) b[--i] = '0';
    while (v) { b[--i] = (char)('0' + v % 10); v /= 10; }
    while (b[i] && *p + 1 < max) o[(*p)++] = b[i++];
    o[*p] = 0;
}
static void put_str(char *o, uint32_t max, uint32_t *p, const char *s) { while (*s && *p + 1 < max) o[(*p)++] = *s++; o[*p] = 0; }
static void fmt_time(char *o, uint64_t us)
{
    uint32_t s = (uint32_t)(us / 1000000u), m = s / 60; s %= 60;
    if (m > 99) m = 99;
    o[0] = (char)('0' + m / 10); o[1] = (char)('0' + m % 10); o[2] = ':'; o[3] = (char)('0' + s / 10); o[4] = (char)('0' + s % 10); o[5] = 0;
}

static int me_vp_ext(const char *n);                  /* SOMA_580 */
static int media_ext(const char *n);
/* ---- lista de archivos (BIGFS, hasta 4 niveles) ---- */
static void scan_dir(struct bigfs *fs, uint32_t dir, const char *prefix, int depth)
{
    uint32_t cur = 0; struct bigfs_stat st;
    while (nfiles < MAXF && bigfs_readdir(fs, dir, &cur, &st) == 1) {
        char path[BIGFS_PATH_MAX + 1]; uint32_t p = 0;
        put_str(path, sizeof path, &p, prefix); put_str(path, sizeof path, &p, "/"); put_str(path, sizeof path, &p, st.name);
        if (st.type == BIGFS_T_DIR) { if (depth < 4) scan_dir(fs, st.ino, path, depth + 1); }
        else if (st.type == BIGFS_T_FILE && (has_ext(st.name, ".avi") || has_ext(st.name, ".wav") || me_vp_ext(st.name))) {   /* SOMA_580 */
            scopy(files[nfiles].path, path, sizeof files[nfiles].path);
            files[nfiles].kind = (uint8_t)media_ext(st.name);
            files[nfiles].size = st.size;
            nfiles++;
        }
    }
}

/* SOMA_435_MEDIA: las carpetas de /usuario (Videos, Audio y Descargas, hasta 3 niveles). Salen todos los archivos de video y de
 * audio: los AVI (MJPG+PCM) y WAV se reproducen; los demas (MP4, MKV, MP3...) aparecen con su formato y avisan al pulsarlos. */
static void ext_tag(const char *p, char *o, uint32_t cap);
/* SOMA_580_MEDIA_MP4: lo que reproduce el proceso aislado (vplay): MP4 con H.264 y AAC (y sus parientes .m4v, .mov y .m4a) */
static int me_vp_ext(const char *n)
{
#ifdef ME_VP
    static const char *const VP[] = { ".mp4", ".m4v", ".mov", ".m4a", ".mp3", ".flac", ".ogg", ".oga", ".mkv", ".webm", 0 };   /* SOMA_581: y el sonido; SOMA_583: Matroska y WebM */
    for (int i = 0; VP[i]; i++) if (has_ext(n, VP[i])) return 1;
#else
    (void)n;
#endif
    return 0;
}
static int media_ext(const char *n)                  /* 1 AVI, 2 WAV, 3 otro de video o audio, 4 vplay, 0 no es */
{
    if (has_ext(n, ".avi")) return 1;
    if (has_ext(n, ".wav")) return 2;
    if (me_vp_ext(n)) return 4;
    static const char *const OT[] = { ".mp4", ".mkv", ".mov", ".webm", ".mpg", ".mpeg", ".m4v", ".mp3", ".ogg", ".flac", ".m4a", ".aac", ".opus", 0 };
    for (int i = 0; OT[i]; i++) if (has_ext(n, OT[i])) return 3;
    return 0;
}
static void scan_unid(const char *dir, int depth)
{
    enum { NMAX = 48 };
    struct exfat_dirent *d = (struct exfat_dirent *)kmalloc(NMAX * sizeof *d);
    if (!d) return;
    int tot = 0, n = unid_listar(dir, d, NMAX, &tot);
    for (int i = 0; i < n && nfiles < MAXF; i++) {
        if (d[i].name[0] == '.') continue;
        char path[BIGFS_PATH_MAX + 1]; uint32_t p = 0;
        put_str(path, sizeof path, &p, dir); put_str(path, sizeof path, &p, "/"); put_str(path, sizeof path, &p, d[i].name);
        if (p + 1 >= sizeof path) continue;                         /* no cabe la ruta entera */
        if (d[i].is_dir) { if (depth < 3) scan_unid(path, depth + 1); continue; }
        int k = media_ext(d[i].name);
        if (!k) continue;
        scopy(files[nfiles].path, path, sizeof files[nfiles].path);
        files[nfiles].kind = (uint8_t)k; files[nfiles].usu = 1; files[nfiles].size = d[i].size;
        nfiles++;
    }
    kfree(d);
}
static void rescan(void)
{
    me_ver++;                                                    /* SOMA_557_MEDIA_QUIETA */
    nfiles = 0; scanned = 1;
    static const char *const CARP[] = { "/usuario/V\303\255deos", "/usuario/Audio", "/usuario/Descargas", 0 };   /* SOMA_435_MEDIA: primero lo de la persona */
    for (int i = 0; CARP[i]; i++) scan_unid(CARP[i], 0);
    int e; struct bigfs *fs = bigfs_sys(&e);
    uint32_t root;
    if (fs && bigfs_lookup(fs, "/", &root) == (int)BIGFS_T_DIR) { int a = nfiles; scan_dir(fs, root, "", 0); for (int i = a; i < nfiles; i++) files[i].usu = 0; }
    if (!fs && !nfiles) setmsg("No hay v\303\255deos: copia tus .avi a la carpeta V\303\255deos (o al almac\303\251n BIGFS)", "");
    if (sel >= nfiles) sel = nfiles ? nfiles - 1 : 0;
}

/* ---- sesion de reproduccion (hilo) ---- */
static struct bigfs *fs_; static uint32_t ino_; static uint64_t fsize_;
/* SOMA_435_MEDIA: de donde se lee: 0 BIGFS, 1 /usuario (exFAT), 2 archivo del sistema (RamFS, entero en memoria) */
static int src_kind; static struct unid_fd ufd_; static char *ram_buf; static uint32_t ram_len;
static int64_t src_read(uint64_t off, void *buf, uint32_t n)
{
    if (src_kind == 1) { int r = unid_pread(&ufd_, off, buf, n); return r < 0 ? -1 : r; }
    if (src_kind == 2) {
        if (!ram_buf || off >= ram_len) return 0;
        uint32_t k = ram_len - (uint32_t)off < n ? ram_len - (uint32_t)off : n;
        for (uint32_t i = 0; i < k; i++) ((unsigned char *)buf)[i] = (unsigned char)ram_buf[off + i];
        return k;
    }
    return bigfs_read(fs_, ino_, off, buf, n);
}
#ifdef ME_VP
/* ---- SOMA_580_MEDIA_MP4: sesion con el reproductor aislado. El archivo se le da por trozos (me_vp_fetch, desde el hilo de vplay);
 * la sesion espera a que vplay suelte la fuente (me_vp_close) antes de cerrarla. Los fotogramas, el sonido, la posicion y la pausa
 * los lleva el proceso; aqui solo se traduce su estado al de la ventana. */
static volatile int me_vp, me_vp_suelta;
static int64_t src_read(uint64_t off, void *buf, uint32_t n);
static int64_t me_vp_fetch(void *ctx, uint64_t off, uint8_t *buf, uint32_t max, uint64_t *total, char *err, uint32_t emax);
static void me_vp_close(void *ctx) { (void)ctx; me_vp_suelta = 1; }
#endif
static struct avi_info av; static struct wav_info wv;
static int audio_on, audio_done, video_done, wall_mode;
static uint32_t a_rate, a_ch, a_fin;                 /* a_fin = bytes de entrada por trama (mono 2, estereo 4) */
static uint64_t a_pos;                               /* bytes de entrada leidos del flujo de audio (incluye el resto) */
static uint64_t aoff, achunk_off, achunk_rem;
static unsigned char carry[4]; static int ncarry;
static uint64_t voff; static uint32_t next_idx;
static int cn_valid; static uint64_t cn_here; static uint32_t cn_size, cn_idx;
static uint64_t A0_us;                               /* tiempo del flujo de audio en el instante en que se abrio el dispositivo */
static uint64_t wall0_ms, wall_base_us;              /* ancla del reloj de pared */
static uint64_t last_audio_us;
static unsigned char *araw; static short *aout; static unsigned char *vbuf, *hdrbuf;

static int rd(uint64_t off, void *buf, uint32_t n)
{
    if (stream_on) return ses_stream.read(ses_stream.ctx, off, buf, n) == (int64_t)n;
    return src_read(off, buf, n) == (int64_t)n;              /* SOMA_435_MEDIA */
}
/* SOMA_250_YOUTUBE */
static int src_live(void) { return stream_on && !ses_stream.eof(ses_stream.ctx); }       /* aun pueden llegar mas datos */
static void src_refresh(void)                                                               /* final de movi = lo que ha llegado */
{
    if (!stream_on) return;
    uint64_t have = ses_stream.avail(ses_stream.ctx);
    av.movi_end = (uint32_t)(have < movi_decl ? have : movi_decl);
}
static void stall_begin(void) { buffering = 1; if (wall_mode && !stall_ms) stall_ms = timer_get_uptime_ms(); }
static void stall_end(void)
{
    buffering = 0;
    if (stall_ms) { wall0_ms += timer_get_uptime_ms() - stall_ms; stall_ms = 0; }   /* el reloj de pared no cuenta la espera */
}
/* Cuando un flujo se queda sin datos no se reanuda con el primer byte que llega (el video iria a tirones): se espera a tener
 * unos 2 segundos por delante. El ritmo (bytes por segundo) se mide con lo ya reproducido. */
static uint64_t rebuf_need(void)
{
    uint64_t rate = 300u * 1024u;                                                    /* sin medida aun: 300 KiB/s */
    uint64_t played_us = (uint64_t)next_idx * av.usec_per_frame;
    if (next_idx > 15 && played_us && voff > av.movi_start) rate = (voff - av.movi_start) * 1000000u / played_us;
    uint64_t need = rate * 2u;
    if (need < 128u * 1024u) need = 128u * 1024u;
    if (need > 2048u * 1024u) need = 2048u * 1024u;
    return need;
}
/* Puntos de control del audio: (bytes de audio anteriores al chunk, desplazamiento del chunk). Sirven para recolocar el cursor
 * (pausa) sin recorrer el archivo desde el principio: en un flujo, el principio ya no esta en memoria. */
#define CK_N 256
static uint64_t ck_acc[CK_N], ck_off[CK_N]; static uint32_t ck_w, ck_cnt;
static uint64_t a_acc_next;                          /* bytes de audio de los chunks ya entregados por next_audio_chunk */
static void ck_reset(void) { ck_w = ck_cnt = 0; a_acc_next = 0; }
static void ck_push(uint64_t acc, uint64_t off) { ck_acc[ck_w] = acc; ck_off[ck_w] = off; ck_w = (ck_w + 1) % CK_N; if (ck_cnt < CK_N) ck_cnt++; }

static void free_buffers(void)
{
    front = -1;
    for (int i = 0; i < 2; ++i) if (fbuf[i]) { kfree(fbuf[i]); fbuf[i] = 0; }
    fbuf_px = 0; fw = fh = 0;
}

static int next_audio_chunk(void)
{
    src_refresh();
    while (aoff + 8 <= av.movi_end) {
        unsigned char h[8]; struct avi_chunk c;
        if (!rd(aoff, h, 8)) return 0;
        avi_chunk_parse(h, &c);
        uint64_t here = aoff;
        if (c.kind != AVI_K_LIST && here + 8 + c.size > av.movi_end && src_live()) return 0;   /* SOMA_250: a medio llegar: se reintenta */
        aoff = avi_chunk_next(aoff, &c);
        if (c.kind == AVI_K_AUDIO && c.stream == av.audio_stream && c.size > 0 && here + 8 + c.size <= av.movi_end) {
            ck_push(a_acc_next, here); a_acc_next += c.size;
            achunk_off = here + 8; achunk_rem = c.size; return 1;
        }
    }
    return 0;
}

/* Coloca el cursor del flujo de audio en el byte `target` (de entrada, multiplo de la trama). */
static void audio_cursor_set(uint64_t target)
{
    ncarry = 0; audio_done = 0; achunk_rem = 0;
    if (is_audio_only) {
        uint64_t total = wv.data_size;
        if (target >= total) { audio_done = 1; a_pos = total; return; }
        achunk_off = wv.data_offset + target; achunk_rem = total - target; a_pos = target; return;
    }
    uint64_t acc = 0; aoff = av.movi_start;
    {   /* SOMA_250_YOUTUBE: se empieza en el punto de control mas cercano por detras, no en el principio del archivo */
        int best = -1;
        for (uint32_t i = 0; i < ck_cnt; ++i) if (ck_acc[i] <= target && (best < 0 || ck_acc[i] > ck_acc[best])) best = (int)i;
        if (best >= 0) { acc = ck_acc[best]; aoff = ck_off[best]; }
        ck_w = ck_cnt = 0;
    }
    src_refresh();
    while (aoff + 8 <= av.movi_end) {
        unsigned char h[8]; struct avi_chunk c;
        if (!rd(aoff, h, 8)) break;
        avi_chunk_parse(h, &c);
        uint64_t here = aoff;
        if (c.kind != AVI_K_LIST && here + 8 + c.size > av.movi_end && src_live()) { a_acc_next = acc; a_pos = acc; return; }   /* aun no ha llegado: se sigue desde aqui */
        aoff = avi_chunk_next(aoff, &c);
        if (c.kind == AVI_K_AUDIO && c.stream == av.audio_stream && here + 8 + c.size <= av.movi_end) {
            if (acc + c.size > target) {
                uint64_t sk = target - acc; achunk_off = here + 8 + sk; achunk_rem = c.size - sk; a_pos = target;
                ck_push(acc, here); a_acc_next = acc + c.size;
                return;
            }
            acc += c.size;
        }
    }
    a_acc_next = acc; a_pos = acc;
    if (!src_live()) audio_done = 1;
}

static void vu_update(const short *s, uint32_t frames)
{
    vu_n = 48;
    for (int b = 0; b < 48; ++b) {
        uint32_t lo = (uint32_t)((uint64_t)frames * (uint32_t)b / 48u), hi = (uint32_t)((uint64_t)frames * (uint32_t)(b + 1) / 48u);
        int m = 0;
        for (uint32_t i = lo; i < hi; ++i) { int l = s[2 * i], r = s[2 * i + 1]; if (l < 0) l = -l; if (r < 0) r = -r; if (l > m) m = l; if (r > m) m = r; }
        vu[b] = (uint8_t)(m >> 7 > 255 ? 255 : m >> 7);
    }
}

/* Mete en la FIFO lo que quepa hasta mantener LEAD_MS por delante (sin bloquear). */
static void feed_audio(void)
{
    if (!audio_on || audio_done) return;
    uint64_t st[3];
    if (audio_sys_status(st) != 0) return;
    uint32_t fifo = audio_sys_fifo_bytes();
    uint64_t lead = (uint64_t)a_rate * 4u * LEAD_MS / 1000u;
    uint64_t queued = fifo > st[0] ? fifo - st[0] : 0;
    uint64_t space = st[0];
    uint32_t guard = 0;
    while (queued < lead && space >= 8192 && guard++ < 16) {
        if (achunk_rem == 0 && !next_audio_chunk()) { if (!src_live()) audio_done = 1; break; }   /* SOMA_250: en un flujo vivo, ya llegara */
        uint64_t want = achunk_rem < 8192 ? achunk_rem : 8192;
        if (a_ch == 1 && want > 4096) want = 4096;
        for (int i = 0; i < ncarry; ++i) araw[i] = carry[i];
        uint64_t got;
        if (is_audio_only) { got = src_read(achunk_off, araw + ncarry, (uint32_t)want) == (int64_t)want ? want : 0; }
        else got = rd(achunk_off, araw + ncarry, (uint32_t)want) ? want : 0;
        if (!got) { audio_done = 1; break; }
        achunk_off += got; achunk_rem -= got; a_pos += got;
        uint64_t have = got + (uint64_t)ncarry, use = have - have % a_fin;
        ncarry = (int)(have - use);
        for (int i = 0; i < ncarry; ++i) carry[i] = araw[use + (uint64_t)i];
        if (!use) continue;
        const void *out; uint64_t ob;
        if (a_ch == 2) { out = araw; ob = use; }
        else {
            uint64_t n = use / 2;
            for (uint64_t i = 0; i < n; ++i) { aout[2 * i] = ((short *)araw)[i]; aout[2 * i + 1] = ((short *)araw)[i]; }
            out = aout; ob = n * 4;
        }
        if (is_audio_only) vu_update((const short *)out, (uint32_t)(ob / 4));
        if ((uint64_t)audio_sys_write(out, (uint32_t)ob) != ob) { audio_done = 1; break; }
        st_audio_bytes += ob; queued += ob; space = space > ob ? space - ob : 0;
    }
    if (audio_sys_status(st) == 0) { last_audio_us = st[1]; st_gaps = (uint32_t)st[2]; }
}

static uint64_t clock_us(void)
{
    uint64_t now = timer_get_uptime_ms();
    if (audio_on && !wall_mode) {
        uint64_t st[3];
        if (audio_sys_status(st) == 0) last_audio_us = st[1];
        return A0_us + last_audio_us;
    }
    if (stall_ms) now = stall_ms;                        /* SOMA_250_YOUTUBE: esperando datos, el tiempo no corre */
    return wall_base_us + (now - wall0_ms) * 1000u;
}

static void clock_to_wall(void)         /* el audio dejo de alimentarse: se sigue con el tiempo del sistema desde donde estaba */
{
    if (wall_mode) return;
    uint64_t c = clock_us();
    wall_base_us = c; wall0_ms = timer_get_uptime_ms(); wall_mode = 1;
}

static int next_video_chunk(void)
{
    if (cn_valid) return 1;
    src_refresh();
    while (voff + 8 <= av.movi_end) {
        unsigned char h[8]; struct avi_chunk c;
        if (!rd(voff, h, 8)) { voff = av.movi_end; return 0; }
        avi_chunk_parse(h, &c);
        uint64_t here = voff;
        if (c.kind != AVI_K_LIST && here + 8 + c.size > av.movi_end && src_live()) return 0;   /* SOMA_250: a medio llegar: se reintenta */
        voff = avi_chunk_next(voff, &c);
        if (c.kind == AVI_K_VIDEO && c.stream == av.video_stream) {
            if (c.size && here + 8 + c.size > av.movi_end) { voff = av.movi_end; return 0; }
            cn_here = here; cn_size = c.size; cn_idx = next_idx++; cn_valid = 1; return 1;
        }
    }
    return 0;
}

static void video_cursor_set(uint32_t idx)
{
    voff = av.movi_start; next_idx = 0; cn_valid = 0; video_done = 0;
    while (next_idx < idx && next_video_chunk()) cn_valid = 0;
}

static void audio_reopen_at(uint64_t t_us)      /* (re)abre el dispositivo y coloca los cursores en el instante t */
{
    if (audio_on) { audio_sys_close(0); audio_on = 0; }
    wall_mode = 0;
    if (a_rate) {
        uint64_t frames = t_us * a_rate / 1000000u;
        audio_cursor_set(frames * a_fin);
        A0_us = frames * 1000000u / a_rate;
        last_audio_us = 0;
        if (audio_sys_open(a_rate, 0xFFFEu) == 0) audio_on = 1;
        else { audio_on = 0; }
    }
    if (!audio_on) { wall_base_us = t_us; wall0_ms = timer_get_uptime_ms(); wall_mode = 1; audio_done = 1; }
}

static void apply_pause_flush(void)             /* pausa: descarta la FIFO y rebobina el cursor lo descartado */
{
    if (!audio_on) return;
    uint32_t d = audio_sys_flush();
    uint64_t din = a_ch == 1 ? d / 2u : d;
    uint64_t fed_in = a_pos - (uint64_t)ncarry;
    uint64_t target = fed_in > din ? fed_in - din : 0;
    audio_cursor_set(target - target % a_fin);
}

/* Devuelve 1 si hay que dejar la sesion (parar / abrir otro); atiende pausa y saltos. */
static int service_commands(int *paused_state)
{
    if (cmd_stop || cmd_open) return 1;
    if (gui_seen && timer_get_uptime_ms() - last_render_ms > IDLE_STOP_MS) { setmsg("Ventana cerrada: reproducci\303\263n detenida", ""); return 1; }
    if (cmd_pause != *paused_state) {
        *paused_state = cmd_pause;
        if (cmd_pause) {
            state = ST_PAUSED;
            if (audio_on && !wall_mode) apply_pause_flush();
            else { wall_base_us = clock_us(); }
        } else {
            state = ST_PLAYING;
            wall0_ms = timer_get_uptime_ms();
            if (wall_mode) { /* wall_base_us ya guardado */ }
        }
    }
    if (cmd_seek_us >= 0 && stream_on) cmd_seek_us = -1;   /* SOMA_250_YOUTUBE: en un flujo el salto lo hace quien descarga */
    if (cmd_seek_us >= 0) {
        int64_t t = cmd_seek_us; cmd_seek_us = -1;
        uint64_t d = dur_us;
        if (d && (uint64_t)t >= d) t = (int64_t)(d > 1000000u ? d - 1000000u : 0);
        if (!is_audio_only) video_cursor_set((uint32_t)((uint64_t)t / av.usec_per_frame));
        audio_reopen_at((uint64_t)t);
        if (!audio_on) { wall_base_us = (uint64_t)t; }
        video_done = 0;
        pos_us = (uint64_t)t;
        if (cmd_pause) { wall_base_us = (uint64_t)t; }
    }
    return 0;
}

static void print_stats(const char *why)
{
    char b[300]; uint32_t p = 0;
    put_str(b, sizeof b, &p, "[media] "); put_str(b, sizeof b, &p, cur_path); put_str(b, sizeof b, &p, ": ");
    put_str(b, sizeof b, &p, why); put_str(b, sizeof b, &p, ", ");
    put_dec(b, sizeof b, &p, st_frames); put_str(b, sizeof b, &p, " fotogramas, "); put_dec(b, sizeof b, &p, st_shown); put_str(b, sizeof b, &p, " mostrados, ");
    put_dec(b, sizeof b, &p, st_dropped); put_str(b, sizeof b, &p, " saltados, "); put_dec(b, sizeof b, &p, st_bad); put_str(b, sizeof b, &p, " malos, retraso max ");
    put_dec(b, sizeof b, &p, st_late_ms); put_str(b, sizeof b, &p, " ms, audio "); put_dec(b, sizeof b, &p, st_audio_bytes);
    put_str(b, sizeof b, &p, " bytes, huecos "); put_dec(b, sizeof b, &p, st_gaps); put_str(b, sizeof b, &p, "\n");
    kprint(b);
}

#ifdef ME_VP
static int64_t me_vp_fetch(void *ctx, uint64_t off, uint8_t *buf, uint32_t max, uint64_t *total, char *err, uint32_t emax)
{
    (void)ctx;
    *total = fsize_;
    if (me_vp_suelta) return -1;
    if (off >= fsize_) return 0;
    int64_t r = src_read(off, buf, max);
    if (r < 0) scopy(err, "No se puede leer el archivo", emax);
    return r;
}
static void me_vp_sesion(void)
{
    me_vp_suelta = 0;
    struct vps_source src; src.fetch = me_vp_fetch; src.close = me_vp_close; src.ctx = 0;
    char err[128];
    if (!vps_start(&src, err, sizeof err)) { setmsg(err, ""); state = ST_ERROR; me_vp_suelta = 1; return; }
    me_vp = 1; fw = fh = 0;
    uint32_t seq0 = 0; int fin = 0, pausa = 0, otro = 0;
    const uint32_t mi_gen = vps_gen();                                   /* SOMA_832: si otro (el navegador) arranca un video, es suyo */
    for (;;) {
        struct vps_info vi; vps_get_info(&vi);
        if (cmd_stop || cmd_open) break;
        if (vps_gen() != mi_gen) { otro = 1; break; }
        if (gui_seen && timer_get_uptime_ms() - last_render_ms > IDLE_STOP_MS) break;
        if (vi.state == VPS_ERROR) { setmsg(vi.err[0] ? vi.err : "No se pudo reproducir", ""); state = ST_ERROR; break; }
        if (vi.state == VPS_PLAYING || vi.state == VPS_ENDED) {
            if (cmd_pause != pausa) { pausa = cmd_pause; vps_pause(pausa); }
            if (cmd_seek_us >= 0) { int64_t t = cmd_seek_us; cmd_seek_us = -1; if (vi.dur_ms && (uint64_t)t / 1000u >= vi.dur_ms) t = (int64_t)(vi.dur_ms > 1000u ? vi.dur_ms - 1000u : 0) * 1000; vps_seek((uint32_t)((uint64_t)t / 1000u)); }
            if (state == ST_LOADING) setmsg("", "");
            state = pausa ? ST_PAUSED : ST_PLAYING;
        }
        pos_us = (uint64_t)vi.pos_ms * 1000u; dur_us = (uint64_t)vi.dur_ms * 1000u;
        buffering = vi.buffering; st_shown = vi.frames_shown; st_dropped = vi.frames_late; st_bad = vi.errors; st_simd = vi.simd;
        if (vi.w && vi.h) { fw = vi.w; fh = vi.h; }
        is_audio_only = vi.state == VPS_PLAYING && !vi.w;
        if (vi.frame_seq != seq0) { seq0 = vi.frame_seq; me_fseq++; }
        if (vi.state == VPS_ENDED) { fin = 1; break; }
        thread_sleep(15);
    }
    if (fin) { pos_us = dur_us; state = ST_ENDED; setmsg("", ""); }
    else { if (!otro) vps_stop(); if (state != ST_ERROR) { state = ST_IDLE; pos_us = 0; me_vp = 0; } }
    for (int i = 0; i < 300 && !me_vp_suelta; i++) thread_sleep(10);   /* vplay suelta la fuente antes de cerrarla */
    kprint(fin ? "[media] fin (reproductor aislado)\n" : "[media] parado (reproductor aislado)\n");
}
#endif
static void run_session(const char *path)
{
    state = ST_LOADING; setmsg("Abriendo...", "");
    cmd_stop = 0; cmd_open = 0; cmd_seek_us = -1;
    st_frames = st_shown = st_dropped = st_bad = st_late_ms = st_gaps = 0; st_audio_bytes = 0; st_simd = 0;
    pos_us = dur_us = 0; vu_n = 0; is_audio_only = 0;
    audio_on = audio_done = video_done = wall_mode = 0; ncarry = 0; cn_valid = 0; next_idx = 0;
    free_buffers();
    scopy(cur_path, path, sizeof cur_path);
    ck_reset(); buffering = 0; stall_ms = 0; stream_on = 0; movi_decl = 0;

    if (is_stream_path(path)) {                          /* SOMA_250_YOUTUBE: datos que van llegando */
        stream_pending = 0;
        if (!g_stream.read || !g_stream.avail || !g_stream.eof) { setmsg("Flujo no disponible", ""); state = ST_ERROR; return; }
        ses_stream = g_stream; stream_on = 1; fsize_ = 0;
    } else {
    if (ram_buf) { kfree(ram_buf); ram_buf = 0; ram_len = 0; }
    const char *resto;
#ifdef ME_VP
    me_vp = 0;                                           /* SOMA_580: la imagen vuelve a ser la de este hilo */
#endif
    if (media_ext(path) == 3) { char t[8]; ext_tag(path, t, sizeof t); setmsg(t, ": formato no compatible (AVI, WAV, MP4, MKV, WebM, MP3, FLAC y Ogg Vorbis)"); state = ST_ERROR; return; }
    if (unid_ruta(path, &resto) >= 0) {                  /* SOMA_435_MEDIA: /usuario/... */
        src_kind = 1;
        if (unid_abrir(path, &ufd_) != 0) { setmsg("No se encuentra el archivo", ""); state = ST_ERROR; return; }
        int64_t t = unid_fd_tam(&ufd_);
        if (t <= 0) { setmsg("Archivo vac\303\255o", ""); state = ST_ERROR; return; }
        fsize_ = (uint64_t)t;
    } else {
    int e; fs_ = bigfs_sys(&e); src_kind = 0;
    if (!fs_ || bigfs_lookup(fs_, path, &ino_) != (int)BIGFS_T_FILE) {
        int sz = vfs_size(path);                         /* SOMA_435_MEDIA: un archivo del sistema (RamFS) */
        if (sz <= 0 || (uint32_t)sz > (96u << 20)) { setmsg(sz > 0 ? "Archivo demasiado grande para leerlo del sistema" : "No se encuentra el archivo", ""); state = ST_ERROR; return; }
        ram_buf = vfs_read_alloc(path, &ram_len);
        if (!ram_buf) { setmsg("No se puede leer el archivo", ""); state = ST_ERROR; return; }
        src_kind = 2; fsize_ = ram_len;
    } else {
    struct bigfs_stat st;
    if (bigfs_stat(fs_, ino_, &st) < 0) { setmsg("No se puede leer el archivo", ""); state = ST_ERROR; return; }
    fsize_ = st.size;
    }
    }
    }

#ifdef ME_VP
    if (!stream_on && media_ext(path) == 4) { me_vp_sesion(); goto done; }   /* SOMA_580_MEDIA_MP4 */
#endif
    hdrbuf = (unsigned char *)kmalloc(65536); araw = (unsigned char *)kmalloc(16384 + 8);
    aout = (short *)kmalloc(16384 * 2 + 16); vbuf = (unsigned char *)kmalloc(VBUF_BYTES);
    if (!hdrbuf || !araw || !aout || !vbuf) { setmsg("Sin memoria", ""); state = ST_ERROR; goto done; }
    int64_t n; int r;
    if (stream_on) {                                     /* se espera a que llegue la cabecera completa (hasta 30 s) */
        uint64_t t0 = timer_get_uptime_ms();
        for (;;) {
            uint64_t have = ses_stream.avail(ses_stream.ctx);
            n = (int64_t)(have > 65536 ? 65536 : have);
            r = n >= 12 && rd(0, hdrbuf, (uint32_t)n) ? avi_parse(hdrbuf, (size_t)n, &av) : AVI_E_TRUNC;
            if (r != AVI_E_TRUNC) break;
            if (cmd_stop || cmd_open) goto done;
            if (ses_stream.eof(ses_stream.ctx) || timer_get_uptime_ms() - t0 > 30000u) { setmsg("El v\303\255deo no ha llegado", ""); state = ST_ERROR; goto done; }
            if (gui_seen && timer_get_uptime_ms() - last_render_ms > IDLE_STOP_MS) goto done;
            thread_sleep(20);
        }
        if (r != AVI_OK) { setmsg("Flujo no v\303\241lido: ", avi_strerror(r)); state = ST_ERROR; goto done; }
        fsize_ = (uint64_t)n;
    } else {
    n = src_read(0, hdrbuf, 65536);                      /* SOMA_435_MEDIA */
    if (n <= 0) { setmsg("Archivo vac\303\255o", ""); state = ST_ERROR; goto done; }
    r = avi_parse(hdrbuf, (size_t)n, &av);
    }
    if (r == AVI_OK) {
        movi_decl = av.movi_end;
        if (stream_on) src_refresh();
        else if ((uint64_t)av.movi_end > fsize_) av.movi_end = (uint32_t)fsize_;
        if ((uint64_t)av.width * av.height > MAXPIX) { setmsg("V\303\255deo demasiado grande (m\303\241ximo 1280x720)", ""); state = ST_ERROR; goto done; }
        fbuf_px = av.width * av.height;
        fbuf[0] = (uint32_t *)kmalloc((size_t)fbuf_px * 4); fbuf[1] = (uint32_t *)kmalloc((size_t)fbuf_px * 4);
        if (!fbuf[0] || !fbuf[1]) { setmsg("Sin memoria para los fotogramas", ""); state = ST_ERROR; goto done; }
        fw = av.width; fh = av.height; front = -1;
        dur_us = (uint64_t)av.total_frames * av.usec_per_frame;
        a_rate = av.has_audio ? av.rate : 0; a_ch = av.channels; a_fin = a_ch == 2 ? 4u : 2u;
        voff = av.movi_start; aoff = av.movi_start;
    } else {
        int wr = wav_parse(hdrbuf, (size_t)n, &wv);
        if (wr != WAV_OK) { setmsg("Formato no soportado: ", r == AVI_E_FORMAT ? wav_strerror(wr) : avi_strerror(r)); state = ST_ERROR; goto done; }
        is_audio_only = 1;
        uint64_t sz = wv.data_size;
        if (sz == 0 || wv.data_offset + sz > fsize_) sz = fsize_ - wv.data_offset;
        wv.data_size = (uint32_t)sz;
        a_rate = wv.rate; a_ch = wv.channels; a_fin = a_ch == 2 ? 4u : 2u;
        dur_us = (uint64_t)(sz / a_fin) * 1000000u / a_rate;
    }
    audio_reopen_at(0);
    if (!audio_on && a_rate) setmsg("Sin audio (dispositivo ocupado o ausente): se reproduce en silencio", "");
    else setmsg("", "");
    if (is_audio_only && !audio_on) { setmsg("No se puede abrir el audio", ""); state = ST_ERROR; goto done; }
    if (stream_on) stall_begin();                        /* SOMA_250_YOUTUBE: un flujo empieza cuando hay un par de segundos recibidos */
    else feed_audio();
    state = ST_PLAYING;

    {
        int paused = 0; uint32_t last_idx = 0; int have_frame = 0, back = 0;
        for (;;) {
            if (service_commands(&paused)) break;
            if (paused) { thread_sleep(15); continue; }
            if (buffering) {                             /* SOMA_250_YOUTUBE: esperando datos; ni audio ni video hasta tener margen */
                src_refresh();
                uint64_t ahead = av.movi_end > voff ? av.movi_end - voff : 0;
                if (src_live() && ahead < rebuf_need()) { thread_sleep(20); pos_us = clock_us(); continue; }
                stall_end();
            }
            feed_audio();
            if (is_audio_only) {
                uint64_t c = clock_us();
                pos_us = c;
                if (audio_done && c >= dur_us) break;
                if (audio_done && audio_on) { clock_to_wall(); }
                thread_sleep(10);
                continue;
            }
            if (audio_done && audio_on && !wall_mode) clock_to_wall();
            if (video_done) {
                if (audio_done) break;
                thread_sleep(10); pos_us = clock_us(); continue;
            }
            if (!next_video_chunk()) {
                if (src_live()) { stall_begin(); thread_sleep(15); pos_us = clock_us(); continue; }   /* SOMA_250_YOUTUBE: aun no ha llegado */
                video_done = 1; continue;
            }
            uint64_t pts = (uint64_t)cn_idx * av.usec_per_frame;
            uint64_t clk = clock_us();
            if (clk + EARLY_US < pts) {                  /* aun no es la hora: se espera un poco y se vuelve a mirar */
                uint64_t w = (pts - clk - EARLY_US) / 1000u;
                thread_sleep(w > 4 ? 4 : (w ? (uint32_t)w : 1));
                pos_us = clk;
                continue;
            }
            cn_valid = 0; st_frames++;
            int late = clk > pts + LATE_US;
            if (late && have_frame) { st_dropped++; continue; }
            if (cn_size == 0) { st_shown++; continue; }
            if (cn_size > VBUF_BYTES || !rd(cn_here + 8, vbuf, cn_size)) { st_bad++; continue; }
            struct jpeg_info ji;
            int jr = jpeg_decode_isolated(vbuf, cn_size, fbuf[back], fw, fbuf_px / fw, &ji);   /* PARCHE 139: en ring 3 */
            if (jr != JPEG_OK || ji.width != fw || ji.height != fh) { st_bad++; continue; }
            front = back; back ^= 1; have_frame = 1; st_shown++; last_idx = cn_idx; me_fseq++;   /* SOMA_579 */
            uint64_t now = clock_us();
            if (now > pts && (now - pts) / 1000u > st_late_ms) st_late_ms = (uint32_t)((now - pts) / 1000u);
            pos_us = now;
        }
        (void)last_idx;
    }
    if (!cmd_stop && !cmd_open && state != ST_ERROR) {
        /* final natural: se deja sonar lo que quede y se mantiene el ultimo fotograma */
        if (audio_on) { audio_sys_close(1); audio_on = 0; }
        pos_us = dur_us;
        state = ST_ENDED;
        setmsg("", "");
        print_stats("fin");
    } else {
        if (audio_on) { audio_sys_close(0); audio_on = 0; }
        print_stats(cmd_stop ? "parado" : (cmd_open ? "sustituido" : "interrumpido"));
        if (cmd_stop || (gui_seen && timer_get_uptime_ms() - last_render_ms > IDLE_STOP_MS)) { free_buffers(); state = ST_IDLE; pos_us = 0; }
    }
done:
    stream_on = 0; buffering = 0;                        /* SOMA_250_YOUTUBE: la fuente ya no se lee */
    if (state == ST_LOADING) { state = ST_IDLE; free_buffers(); }
    if (audio_on) { audio_sys_close(0); audio_on = 0; }
    if (hdrbuf) { kfree(hdrbuf); hdrbuf = 0; }
    if (ram_buf) { kfree(ram_buf); ram_buf = 0; ram_len = 0; }   /* SOMA_435_MEDIA */
    if (araw) { kfree(araw); araw = 0; }
    if (aout) { kfree(aout); aout = 0; }
    if (vbuf) { kfree(vbuf); vbuf = 0; }
}

static void mediad_main(void *arg)
{
    (void)arg;
    for (;;) {
        char p[BIGFS_PATH_MAX + 1];
        scopy(p, cmd_path, sizeof p);
        cmd_pause = 0;
        run_session(p);
        if (!cmd_open) break;
    }
    thread_alive = 0;
}

/* ---- API ---- */
int media_play(const char *path)
{
    me_ver++;                                                    /* SOMA_557_MEDIA_QUIETA */
    if (!path || !*path || slen(path) > BIGFS_PATH_MAX) return -22;
    scopy(cmd_path, path, sizeof cmd_path);
    for (int i = 0; i < nfiles; ++i) if (seq(files[i].path, path)) { sel = i; break; }   /* SOMA_435_MEDIA: en la lista, el que suena */
    stream_pending = 0;                                  /* SOMA_250_YOUTUBE: lo pone media_play_stream tras esta llamada */
    last_render_ms = timer_get_uptime_ms();
    if (thread_alive) { cmd_open = 1; cmd_pause = 0; return 0; }
    cmd_stop = 0; cmd_open = 0; cmd_pause = 0;
    thread_alive = 1;
    state = ST_LOADING;
    if (!thread_create("mediad", mediad_main, 0)) { thread_alive = 0; state = ST_ERROR; setmsg("No se pudo crear el hilo", ""); return -12; }
    return 0;
}

/* SOMA_250_YOUTUBE: reproduce un AVI (MJPG + PCM) que va llegando. Ver media.h. */
int media_play_stream(const struct media_stream *s, const char *title)
{
    me_ver++;                                                    /* SOMA_557_MEDIA_QUIETA */
    if (!s || !s->read || !s->avail || !s->eof) return -22;
    char p[BIGFS_PATH_MAX + 1]; uint32_t k = 0;
    put_str(p, sizeof p, &k, STREAM_TAG); put_str(p, sizeof p, &k, title && *title ? title : "video");
    for (uint32_t i = 3; p[i]; ++i) if (p[i] == '/') p[i] = '-';          /* el titulo se muestra como nombre de archivo */
    g_stream = *s;
    int r = media_play(p);
    if (r == 0) stream_pending = 1;
    return r;
}
int media_stream_busy(void) { return thread_alive && (stream_on || stream_pending); }
void media_keepalive(void) { last_render_ms = timer_get_uptime_ms(); gui_seen = 1; }
/* SOMA_579_MEDIA_COMPLETA: pantalla completa (la dibuja el escritorio: src/ui/gui_media_completa.c) */
void media_pide_completa(void) { me_completa_pide = 1; }
int  media_completa_pedida(void) { int r = me_completa_pide; me_completa_pide = 0; return r; }
uint32_t media_frame_seq(void) { return me_fseq; }
static const char *base_name(const char *p);
const char *media_titulo(void) { return cur_path[0] ? (is_stream_path(cur_path) ? cur_path + 3 : base_name(cur_path)) : ""; }
int media_frame_yuv(const uint8_t **yuv, uint32_t *w, uint32_t *h)
{
#ifdef ME_VP
    if (me_vp) { uint32_t s; const uint8_t *p = vps_frame_yuv(w, h, &s); if (!p || !*w || !*h) return 0; *yuv = p; return 1; }
#endif
    (void)yuv; (void)w; (void)h; return 0;
}
int media_frame(const uint32_t **px, uint32_t *w, uint32_t *h)
{
#ifdef ME_VP
    if (me_vp) {                                                 /* SOMA_580: el ultimo del reproductor aislado */
        uint32_t s; const uint32_t *p = vps_frame(w, h, &s);
        if (!p || !*w || !*h) return 0;
        *px = p; return 1;
    }
#endif
    if (front < 0 || !fbuf[front] || !fw || !fh) return 0;
    *px = fbuf[front]; *w = fw; *h = fh;
    return 1;
}
void media_get_info(struct media_info *o)
{
    o->state = stream_pending ? ST_LOADING : state;
    o->stream = stream_pending || (is_stream_path(cur_path) && state != ST_IDLE); o->buffering = buffering && state == ST_PLAYING;
    o->paused = state == ST_PAUSED;
    o->pos_us = pos_us; o->dur_us = dur_us; o->frames = st_shown; o->dropped = st_dropped; o->width = fw; o->height = fh;
    o->msg = msg;
}

void media_pause_toggle(void)
{
    me_ver++;                                                    /* SOMA_557_MEDIA_QUIETA */
    if (!thread_alive) { if (state == ST_ENDED || state == ST_IDLE) { if (nfiles) media_play(files[sel].path); } return; }
    cmd_pause = !cmd_pause;
}

void media_stop(void)
{
    me_ver++;                                                    /* SOMA_557_MEDIA_QUIETA */
    stream_pending = 0;
    if (thread_alive) { cmd_stop = 1; cmd_pause = 0; return; }
    free_buffers(); state = ST_IDLE; pos_us = 0; setmsg("", "");
}

void media_seek_abs(uint32_t sec) { me_ver++; /* SOMA_557_MEDIA_QUIETA */ if (thread_alive) cmd_seek_us = (int64_t)sec * 1000000; }
void media_seek_rel(int32_t sec)
{
    me_ver++;                                                    /* SOMA_557_MEDIA_QUIETA */
    if (!thread_alive) return;
    int64_t t = (int64_t)pos_us + (int64_t)sec * 1000000;
    if (t < 0) t = 0;
    cmd_seek_us = t;
}

void media_init(void)
{
    me_ver++;                                                    /* SOMA_557_MEDIA_QUIETA */
    last_render_ms = timer_get_uptime_ms();
    rescan();
}

/* ---- ventana ---- (SOMA_240_ICONOS: rediseno con iconos vectoriales del sistema, mismo estilo que la Grabadora) */
#define ACCENT  0x00FB7185u
#define LIST_W  250
#define ROW_H   38
enum { MB_STOP, MB_PREV, MB_BACK, MB_PLAY, MB_FWD, MB_NEXT, MB_RESCAN, MB_N };
struct lay {
    int lx, ly, lw, lh, row_y, rows;                 /* biblioteca */
    int mx, mw, hdr_y, vx, vy, vw, vh;               /* cabecera y video */
    int px, py, pw;                                  /* barra de progreso */
    int cy, bcx[MB_N], br[MB_N], labels;             /* controles redondos */
    int status_y;
};

static void make_layout(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, struct lay *L)
{
    L->lw = ww >= 760 ? LIST_W : (ww >= 600 ? 190 : 0);
    L->lx = (int)wx; L->ly = (int)wy; L->lh = (int)wh;
    L->row_y = (int)wy + 58; L->rows = ((int)wh - 58 - 64) / ROW_H; if (L->rows < 1) L->rows = 1;
    L->mx = (int)wx + L->lw + 20;
    L->mw = (int)wx + (int)ww - 20 - L->mx; if (L->mw < 240) L->mw = 240;
    L->hdr_y = (int)wy + 16;
    L->status_y = (int)wy + (int)wh - 30;
    L->cy = L->status_y - 68;
    L->py = L->cy - 70;
    L->px = L->mx; L->pw = L->mw;
    L->vx = L->mx; L->vy = (int)wy + 74; L->vw = L->mw;
    L->vh = L->py - 18 - L->vy; if (L->vh < 40) L->vh = 40;
    int cx = L->mx + L->mw / 2, sp = L->mw / 7; if (sp > 92) sp = 92; if (sp < 40) sp = 40;
    L->labels = sp >= 80;                            /* con poco ancho solo iconos (los nombres se solaparian) */
    static const int rr[MB_N] = { 19, 20, 22, 30, 22, 20, 19 };
    for (int i = 0; i < MB_N; ++i) { L->bcx[i] = cx + (i - MB_PLAY) * sp; L->br[i] = rr[i]; }
}

static const char *base_name(const char *p) { const char *n = p; for (; *p; ++p) if (*p == '/') n = p + 1; return n; }
/* SOMA_435_MEDIA: la extension en mayusculas ("AVI", "MP4") y la carpeta de /usuario ("Videos", "Descargas/clase") */
static void ext_tag(const char *p, char *o, uint32_t cap)
{
    const char *b = base_name(p), *d = 0; for (const char *q = b; *q; q++) if (*q == '.') d = q + 1;
    uint32_t k = 0; if (d) for (; d[k] && k + 1 < cap && k < 4; k++) o[k] = (char)(d[k] >= 'a' && d[k] <= 'z' ? d[k] - 32 : d[k]);
    o[k] = 0;
}
static int media_ext_video(const char *n) { return has_ext(n, ".mp4") || has_ext(n, ".mkv") || has_ext(n, ".mov") || has_ext(n, ".webm") || has_ext(n, ".mpg") || has_ext(n, ".mpeg") || has_ext(n, ".m4v"); }
static const char *lib_folder(const char *p)
{
    static char f[96]; const char *a = p; if (a[0] == '/' && a[1] == 'u') { a++; while (*a && *a != '/') a++; if (*a == '/') a++; }
    const char *b = base_name(p); uint32_t k = 0;
    while (a < b - 1 && k + 1 < sizeof f) f[k++] = *a++;
    f[k] = 0; return f;
}
static int is_active(void) { return state == ST_PLAYING || state == ST_PAUSED || state == ST_LOADING; }

static void draw_library(const struct lay *L)
{
    fb_fill_rect((uint32_t)L->lx, (uint32_t)L->ly, (uint32_t)L->lw, (uint32_t)L->lh, SI_SIDE);
    fb_fill_rect((uint32_t)(L->lx + L->lw - 1), (uint32_t)L->ly, 1, (uint32_t)L->lh, SI_LINE);
    si_icon(SI_LIST, L->lx + 28, L->ly + 28, 18, ACCENT);
    si_text(L->lx + 44, L->ly + 16, 24, "Biblioteca", 14, SI_TXT, 1);
    if (nfiles) { char n[12]; uint32_t p = 0; put_dec(n, sizeof n, &p, (uint64_t)nfiles); si_chip(L->lx + L->lw - 18 - si_chip_w(20, n, 0), L->ly + 18, 20, n, SI_DIM, 0); }
    if (nfiles == 0) {
        int cy = L->row_y + 70;
        si_icon(SI_FILM, L->lx + L->lw / 2, cy, 44, SI_FAINT);
        si_text_c(L->lx, cy + 34, L->lw, 20, "Biblioteca vac\303\255a", 13, SI_DIM, 1);
        si_text_c(L->lx, cy + 54, L->lw, 18, "Pon tus .avi y .wav en la", 12, SI_FAINT, 0);   /* SOMA_435_MEDIA */
        si_text_c(L->lx, cy + 72, L->lw, 18, "carpeta V\303\255deos o Audio", 12, SI_FAINT, 0);
        return;
    }
    if (sel < list_scroll) list_scroll = sel;
    if (sel >= list_scroll + L->rows) list_scroll = sel - L->rows + 1;
    if (list_scroll < 0) list_scroll = 0;
    for (int r = 0; r < L->rows && list_scroll + r < nfiles; ++r) {
        int i = list_scroll + r, y = L->row_y + r * ROW_H, h = ROW_H - 4;
        int on = i == sel, playing = is_active() && seq(cur_path, files[i].path);
        if (on) {
            fb_fill_rrect_aa(L->lx + 8, y, L->lw - 16, h, 8, si_mix(SI_SIDE, ACCENT, 46));
            fb_fill_rrect_aa(L->lx + 8, y + 9, 3, h - 18, 1, ACCENT);
        }
        int otro = files[i].kind == 3;                   /* SOMA_435_MEDIA: formato que no se puede reproducir */
        int vid = files[i].kind == 1 || ((otro || files[i].kind == 4) && media_ext_video(files[i].path));
        uint32_t ic = playing ? ACCENT : otro ? SI_FAINT : vid ? 0x0093C5FDu : 0x00C4B5FDu;
        if (!on && !playing) ic = si_mix(SI_SIDE, ic, 170);
        si_icon(playing ? (state == ST_PAUSED ? SI_PAUSE : SI_PLAY) : vid ? SI_FILM : SI_MUSIC, L->lx + 30, y + h / 2, 17, ic);
        char tag[8]; ext_tag(files[i].path, tag, sizeof tag);
        int tw = si_text_w(tag, 10, 1);
        si_text_fit(L->lx + 48, y + 2, h / 2 + 2, base_name(files[i].path), L->lw - 48 - 26 - tw, 13, otro ? SI_DIM : on ? 0x00FFFFFFu : 0x00CBD5E1u, on);
        si_text_fit(L->lx + 48, y + h / 2, h / 2, files[i].usu ? lib_folder(files[i].path) : "Almac\303\251n BIGFS", L->lw - 48 - 26 - tw, 10, SI_FAINT, 0);
        si_text_r(L->lx + L->lw - 18, y, h, tag, 10, otro ? SI_RED : SI_FAINT, 1);
    }
    if (nfiles > L->rows) {                          /* indicador de desplazamiento */
        int th = L->rows * ROW_H * L->rows / nfiles, ty = L->row_y + (L->rows * ROW_H - th) * list_scroll / (nfiles - L->rows);
        fb_fill_rrect_aa(L->lx + L->lw - 6, ty, 3, th, 1, SI_LINE);
    }
}

void media_render_window(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    (void)focused;
    last_render_ms = timer_get_uptime_ms(); gui_seen = 1;
    if (!scanned) rescan();
    struct lay L; make_layout(wx, wy, ww, wh, &L);
    fb_fill_rect(wx, wy, ww, wh, SI_WIN);
    if (L.lw) draw_library(&L);
    fb_set_clip(L.mx - 4, (int)wy, L.mw + 8, (int)wh);

    /* cabecera: icono de la app, archivo actual y estado */
    {
        const char *t = cur_path[0] && state != ST_IDLE ? (is_stream_path(cur_path) ? cur_path + 3 : base_name(cur_path)) : nfiles ? base_name(files[sel < nfiles ? sel : 0].path) : "Sin archivos";
        char sub[96]; uint32_t p = 0;
        int wav = cur_path[0] && (has_ext(cur_path, ".wav") || (media_ext(cur_path) == 4 && !media_ext_video(cur_path)));
        char tipo[16]; { char tg[8]; ext_tag(cur_path, tg, sizeof tg); uint32_t q = 0; put_str(tipo, sizeof tipo, &q, wav || is_audio_only ? "Audio " : "V\303\255deo "); put_str(tipo, sizeof tipo, &q, tg); }   /* SOMA_580 */
        if (state == ST_ERROR || state == ST_LOADING) put_str(sub, sizeof sub, &p, media_ext(cur_path) == 3 ? "Formato no compatible" : tipo);
        else if (state != ST_IDLE && cur_path[0]) { put_str(sub, sizeof sub, &p, tipo);
            if (!is_audio_only && fw) { put_str(sub, sizeof sub, &p, "  -  "); put_dec(sub, sizeof sub, &p, fw); put_str(sub, sizeof sub, &p, " x "); put_dec(sub, sizeof sub, &p, fh); }
            else if (is_audio_only && a_rate) { put_str(sub, sizeof sub, &p, "  -  "); put_dec(sub, sizeof sub, &p, a_rate); put_str(sub, sizeof sub, &p, " Hz"); } }
        else put_str(sub, sizeof sub, &p, nfiles ? "Listo para reproducir" : "Copia v\303\255deos .avi o audio .wav al almac\303\251n");
        static const char *const sn[] = { "Listo", "Cargando", "Reproduciendo", "En pausa", "Terminado", "Error" };
        static const uint32_t sc[] = { SI_DIM, 0x0093C5FDu, SI_GREEN, SI_AMBER, SI_DIM, SI_RED };
        int cw = si_chip_w(26, sn[state], 1);
        si_header(L.mx, L.hdr_y, L.mw - cw - 16, (state == ST_IDLE ? (nfiles && files[sel < nfiles ? sel : 0].kind == 2) : wav) ? SI_MUSIC : SI_FILM, ACCENT, t, sub);
        si_chip(L.mx + L.mw - cw, L.hdr_y + 9, 26, sn[state], sc[state], 1);
    }

    /* escenario: video, visualizacion de audio o marcador */
    fb_fill_rrect_aa(L.vx, L.vy, L.vw, L.vh, 12, 0x00060910u);
    fb_stroke_rrect_aa(L.vx, L.vy, L.vw, L.vh, 12, SI_LINE);
    const uint32_t *ipx = 0; uint32_t iw = 0, ih = 0;                /* SOMA_580: de este hilo o del reproductor aislado */
    if (media_frame(&ipx, &iw, &ih)) {
        uint32_t fw = iw, fh = ih;
        int aw = L.vw - 12, ah = L.vh - 12;
        uint32_t dw = (uint32_t)aw, dh = (uint32_t)((uint64_t)aw * fh / fw);
        if (dh > (uint32_t)ah) { dh = (uint32_t)ah; dw = (uint32_t)((uint64_t)ah * fw / fh); }
        if (dw >= fw && dh >= fh && dw < fw * 2) { dw = fw; dh = fh; }      /* sin ampliar un poco: se ve nitido */
        int dx = L.vx + 6 + (aw - (int)dw) / 2, dy = L.vy + 6 + (ah - (int)dh) / 2;
        fb_blit_scale_suave(dx, dy, (int32_t)dw, (int32_t)dh, ipx, (int32_t)fw, (int32_t)fh, (int32_t)fw);   /* SOMA_579: bilineal */
        {   /* SOMA_579_MEDIA_COMPLETA: el boton de pantalla completa, en la esquina de la imagen */
            int bx = L.vx + L.vw - 40, by = L.vy + 8;
            fb_fill_rrect_aa(bx, by, 32, 32, 9, si_mix(0x00060910u, 0x00FFFFFFu, 40));
            media_dibuja_completa_icono(bx + 16, by + 16, 0x00E5E7EBu);
        }
    } else if (is_audio_only && (state == ST_PLAYING || state == ST_PAUSED) && vu_n) {
        si_icon(SI_MUSIC, L.vx + L.vw / 2, L.vy + L.vh / 2, L.vh / 2 < 160 ? L.vh / 2 : 160, si_mix(0x00060910u, ACCENT, 26));
        int n = vu_n, bw = (L.vw - 40) / n; if (bw < 3) bw = 3;
        int x0 = L.vx + (L.vw - bw * n) / 2, base = L.vy + L.vh / 2;
        for (int b = 0; b < n; ++b) {
            int h = (int)vu[b] * (L.vh / 2 - 18) / 255; if (h < 2) h = 2;
            uint32_t c = si_mix(0x00A78BFAu, ACCENT, 255 * b / (n > 1 ? n - 1 : 1));
            if (state == ST_PAUSED) c = si_mix(0x00060910u, c, 110);
            fb_fill_rrect_aa(x0 + b * bw + 1, base - h, bw - 3 > 1 ? bw - 3 : 1, 2 * h, (bw - 3) / 2 > 0 ? (bw - 3) / 2 : 0, c);
        }
    } else {
        int cx = L.vx + L.vw / 2, cy = L.vy + L.vh / 2 - 14, r = L.vh / 6; if (r > 44) r = 44; if (r < 16) r = 16;
        if (state == ST_ERROR) { si_icon(SI_CLOSE, cx, cy, r * 2, si_mix(0x00060910u, SI_RED, 170)); si_text_c(L.vx, cy + r + 10, L.vw, 22, msg[0] ? msg : "No se pudo abrir el archivo", 13, 0x00FDA4AFu, 1); }
        else if (state == ST_LOADING) { si_icon(SI_TIMER, cx, cy, r * 2, 0x0093C5FDu); si_text_c(L.vx, cy + r + 10, L.vw, 22, "Cargando...", 14, SI_DIM, 1); }
        else if (state == ST_ENDED) {
            fb_fill_rrect_aa(cx - r, cy - r, 2 * r, 2 * r, r, si_mix(0x00060910u, SI_GREEN, 34));
            si_icon(SI_CHECK, cx, cy, r, si_mix(0x00060910u, SI_GREEN, 210));
            si_text_c(L.vx, cy + r + 12, L.vw, 24, "Reproducci\303\263n terminada", 16, SI_TXT, 1);
            si_text_c(L.vx, cy + r + 36, L.vw, 20, "Pulsa Reproducir para empezar de nuevo o elige otro archivo", 12, SI_FAINT, 0);
        } else {
            fb_fill_rrect_aa(cx - r, cy - r, 2 * r, 2 * r, r, si_mix(0x00060910u, ACCENT, 40));
            si_icon(SI_PLAY, cx + r / 10, cy, r, si_mix(0x00060910u, ACCENT, 200));
            si_text_c(L.vx, cy + r + 12, L.vw, 24, "SOMA Media", 16, SI_TXT, 1);
            si_text_c(L.vx, cy + r + 36, L.vw, 20, nfiles ? "Elige un v\303\255deo o una canci\303\263n de la biblioteca" : "La biblioteca est\303\241 vac\303\255a", 12, SI_FAINT, 0);
        }
    }

    /* progreso con tirador y tiempos */
    uint64_t pu = pos_us, du = dur_us; if (pu > du && du) pu = du;
    fb_fill_rrect_aa(L.px, L.py - 3, L.pw, 6, 3, SI_LINE);
    if (du) {
        int fx = (int)((uint64_t)L.pw * pu / du);
        if (fx > 0) fb_fill_rrect_aa(L.px, L.py - 3, fx < 6 ? 6 : fx, 6, 3, ACCENT);
        int kx = L.px + fx; if (kx < L.px + 7) kx = L.px + 7; if (kx > L.px + L.pw - 7) kx = L.px + L.pw - 7;
        fb_fill_rrect_aa(kx - 7, L.py - 7, 14, 14, 7, 0x00FFFFFFu);
        fb_fill_rrect_aa(kx - 3, L.py - 3, 6, 6, 3, ACCENT);
    }
    { char a[16], b[16]; fmt_time(a, pu); fmt_time(b, du);
      si_text(L.px, L.py + 10, 18, a, 12, SI_DIM, 1); si_text_r(L.px + L.pw, L.py + 10, 18, du ? b : "--:--", 12, SI_FAINT, 0); }

    /* controles */
    {
        int act = is_active(), playing = state == ST_PLAYING;
        static const char *const lb[MB_N] = { "Detener", "Anterior", "-10 s", "", "+10 s", "Siguiente", "Recargar" };
        static const int ic[MB_N] = { SI_STOP, SI_SKIP_PREV, SI_REWIND, SI_PLAY, SI_FFWD, SI_SKIP_NEXT, SI_RESTART };
        for (int i = 0; i < MB_N; ++i) {
            int cx = L.bcx[i], r = L.br[i];
            if (cx - r < L.mx - 4 || cx + r > L.mx + L.mw + 4) continue;
            if (i == MB_PLAY) {
                si_round(cx, L.cy, r, playing ? SI_PAUSE : SI_PLAY, SIB_ON, ACCENT, nfiles == 0);
                if (L.labels) si_text_c(cx - 60, L.cy + 38, 120, 16, playing ? "Pausa" : "Reproducir", 12, nfiles ? SI_TXT : SI_FAINT, 1);
                continue;
            }
            int dis = (i == MB_STOP && !act) || ((i == MB_BACK || i == MB_FWD) && !act) || ((i == MB_PREV || i == MB_NEXT) && nfiles < 2);
            si_round(cx, L.cy, r, ic[i], i == MB_RESCAN ? SIB_GHOST : SIB_NEUTRAL, ACCENT, dis);
            if (L.labels) si_text_c(cx - 50, L.cy + 38, 100, 16, lb[i], 12, dis ? SI_FAINT : SI_DIM, 0);   /* misma linea base para todos */
        }
    }

    /* linea de estado */
    {
        char sl[128]; uint32_t p = 0; uint32_t col = SI_FAINT;
        if (msg[0]) { put_str(sl, sizeof sl, &p, msg); col = state == ST_ERROR ? 0x00FDA4AFu : SI_DIM; }
        else if (state == ST_PLAYING || state == ST_PAUSED || state == ST_ENDED) {
            if (!is_audio_only) { put_dec(sl, sizeof sl, &p, st_shown); put_str(sl, sizeof sl, &p, " fotogramas  -  "); put_dec(sl, sizeof sl, &p, st_dropped); put_str(sl, sizeof sl, &p, " saltados  -  retraso max "); put_dec(sl, sizeof sl, &p, st_late_ms); put_str(sl, sizeof sl, &p, " ms  -  "); }
            put_str(sl, sizeof sl, &p, "huecos de audio "); put_dec(sl, sizeof sl, &p, st_gaps);
        } else put_str(sl, sizeof sl, &p, "Espacio reproducir/pausa  -  S detener  -  , y . saltar 10 s  -  N / P siguiente y anterior  -  F pantalla completa");
        fb_fill_rect((uint32_t)L.mx, (uint32_t)(L.status_y - 6), (uint32_t)L.mw, 1, SI_LINE);
        si_text_fit(L.mx, L.status_y, 22, sl, L.mw, 11, col, 0);
    }
    fb_reset_clip();
}

static int inside(int32_t x, int32_t y, int rx, int ry, int rw, int rh) { return x >= rx && x < rx + rw && y >= ry && y < ry + rh; }
/* SOMA_579_MEDIA_COMPLETA: cuatro esquinas (entrar en pantalla completa) */
void media_dibuja_completa_icono(int cx, int cy, uint32_t col)
{
    int a = 7, l = 5, g = 2;
    fb_fill_rect((uint32_t)(cx - a), (uint32_t)(cy - a), (uint32_t)l, (uint32_t)g, col); fb_fill_rect((uint32_t)(cx - a), (uint32_t)(cy - a), (uint32_t)g, (uint32_t)l, col);
    fb_fill_rect((uint32_t)(cx + a - l), (uint32_t)(cy - a), (uint32_t)l, (uint32_t)g, col); fb_fill_rect((uint32_t)(cx + a - g), (uint32_t)(cy - a), (uint32_t)g, (uint32_t)l, col);
    fb_fill_rect((uint32_t)(cx - a), (uint32_t)(cy + a - g), (uint32_t)l, (uint32_t)g, col); fb_fill_rect((uint32_t)(cx - a), (uint32_t)(cy + a - l), (uint32_t)g, (uint32_t)l, col);
    fb_fill_rect((uint32_t)(cx + a - l), (uint32_t)(cy + a - g), (uint32_t)l, (uint32_t)g, col); fb_fill_rect((uint32_t)(cx + a - g), (uint32_t)(cy + a - l), (uint32_t)g, (uint32_t)l, col);
}
static int in_round(int32_t x, int32_t y, int cx, int cy, int r) { int dx = x - cx, dy = y - cy; r += 4; return dx * dx + dy * dy <= r * r; }

int media_handle_click(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    me_ver++;                                                    /* SOMA_557_MEDIA_QUIETA */
    struct lay L; make_layout(wx, wy, ww, wh, &L);
    if (L.lw && inside(mx, my, L.lx, L.row_y, L.lw, L.rows * ROW_H)) {
        int i = list_scroll + (my - L.row_y) / ROW_H;
        if (i >= 0 && i < nfiles) { sel = i; media_play(files[i].path); }
        return 0;
    }
    for (int i = 0; i < MB_N; ++i) {
        if (L.bcx[i] - L.br[i] < L.mx - 4 || L.bcx[i] + L.br[i] > L.mx + L.mw + 4) continue;
        if (!in_round(mx, my, L.bcx[i], L.cy, L.br[i])) continue;
        switch (i) {
        case MB_PLAY:
            if (state == ST_PLAYING || state == ST_PAUSED) media_pause_toggle();
            else if (nfiles) media_play(files[sel].path);
            break;
        case MB_STOP: media_stop(); break;
        case MB_BACK: media_seek_rel(-10); break;
        case MB_FWD:  media_seek_rel(10); break;
        case MB_PREV: if (nfiles) { sel = (sel + nfiles - 1) % nfiles; media_play(files[sel].path); } break;
        case MB_NEXT: if (nfiles) { sel = (sel + 1) % nfiles; media_play(files[sel].path); } break;
        case MB_RESCAN: rescan(); break;
        }
        return 0;
    }
    const uint32_t *ipx; uint32_t iw, ih;
    if (media_frame(&ipx, &iw, &ih) && inside(mx, my, L.vx, L.vy, L.vw, L.vh)) {   /* SOMA_579: el boton o doble clic en la imagen */
        uint64_t now = timer_get_uptime_ms();
        int boton = inside(mx, my, L.vx + L.vw - 40, L.vy + 8, 32, 32);
        int doble = now - me_clic_ms < 450 && mx - me_clic_x < 8 && me_clic_x - mx < 8 && my - me_clic_y < 8 && me_clic_y - my < 8;
        me_clic_ms = doble ? 0 : now; me_clic_x = mx; me_clic_y = my;
        if (boton || doble) media_pide_completa();
        return 0;
    }
    if (dur_us && inside(mx, my, L.px, L.py - 10, L.pw, 20)) {
        uint64_t t = dur_us * (uint64_t)(mx - L.px) / (uint64_t)L.pw;
        if (thread_alive) cmd_seek_us = (int64_t)t;
        return 0;
    }
    return 0;
}

void media_handle_key(char c)
{
    me_ver++;                                                    /* SOMA_557_MEDIA_QUIETA */
    if (c == ' ') media_pause_toggle();
    else if (c == 's' || c == 'S') media_stop();
    else if (c == ',') media_seek_rel(-10);
    else if (c == '.') media_seek_rel(10);
    else if (c == 'n' && nfiles) { sel = (sel + 1) % nfiles; media_play(files[sel].path); }
    else if (c == 'p' && nfiles) { sel = (sel + nfiles - 1) % nfiles; media_play(files[sel].path); }
    else if (c == 'r') rescan();
    else if (c == 'f' || c == 'F') { const uint32_t *ipx; uint32_t iw, ih; if (media_frame(&ipx, &iw, &ih)) media_pide_completa(); }   /* SOMA_579_MEDIA_COMPLETA */
}

/* ---- comando de shell: media gui|list|play|pause|stop|seek|status ---- */
int media_command(const char *args, char *out, uint32_t max)
{
    me_ver++;                                                    /* SOMA_557_MEDIA_QUIETA */
    uint32_t p = 0;
    while (*args == ' ') args++;
    char verb[12]; uint32_t v = 0;
    while (*args && *args != ' ' && v < sizeof verb - 1) verb[v++] = *args++;
    verb[v] = 0;
    while (*args == ' ') args++;
    if (seq(verb, "list")) {
        rescan();
        put_dec(out, max, &p, (uint64_t)nfiles); put_str(out, max, &p, " archivo(s) de audio/video (carpetas Videos, Audio y Descargas, y BIGFS)\n");
        for (int i = 0; i < nfiles; ++i) { put_str(out, max, &p, files[i].kind == 1 ? "  [AVI] " : files[i].kind == 2 ? "  [WAV] " : files[i].kind == 4 ? "  [aislado] " : "  [no compatible] "); put_str(out, max, &p, files[i].path); put_str(out, max, &p, "\n"); }
    } else if (seq(verb, "play")) {
        int r = media_play(args);
        put_str(out, max, &p, r == 0 ? "media: reproduciendo en segundo plano (media status)\n" : "media: ruta no valida\n");
    } else if (seq(verb, "pause")) { media_pause_toggle(); put_str(out, max, &p, "media: pausa/continuar\n"); }
    else if (seq(verb, "stop")) { media_stop(); put_str(out, max, &p, "media: parado\n"); }
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
    else if (seq(verb, "qemu")) {                             /* SOMA_579: pruebas: -fw_cfg name=opt/soma/media,file=... -> /videos/qemu.<ext> */
        extern uint32_t fwcfg_open(const char *name);
        extern void fwcfg_read_seq(void *buf, uint32_t n);
        char dst[40]; uint32_t q = 0; put_str(dst, sizeof dst, &q, "/videos/qemu."); put_str(dst, sizeof dst, &q, *args ? args : "avi");
        uint32_t n = fwcfg_open("opt/soma/media"); int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino;
        uint8_t *b = n ? (uint8_t *)kmalloc(n) : 0;
        if (!b || !fs) { put_str(out, max, &p, "media: QEMU no trae opt/soma/media (o no hay BIGFS)\n"); if (b) kfree(b); }
        else {
            fwcfg_read_seq(b, n);
            if (bigfs_lookup(fs, "/videos", &ino) != (int)BIGFS_T_DIR) (void)bigfs_mkdir(fs, "/videos");
            if (bigfs_lookup(fs, dst, &ino) >= 0) bigfs_unlink(fs, dst);
            int ok = bigfs_create(fs, dst, &ino) >= 0 && bigfs_write(fs, ino, 0, b, n) == (int64_t)n;
            kfree(b);
            if (ok && media_play(dst) == 0) { put_str(out, max, &p, "media: reproduciendo "); put_str(out, max, &p, dst); put_str(out, max, &p, "\n"); }
            else put_str(out, max, &p, "media: no se pudo copiar o abrir\n");
        }
    }
#endif
    else if (seq(verb, "completa")) {                         /* SOMA_579_MEDIA_COMPLETA */
        const uint32_t *ipx; uint32_t iw, ih;
        if (media_frame(&ipx, &iw, &ih)) { media_pide_completa(); put_str(out, max, &p, "media: pantalla completa (Esc para salir)\n"); }
        else put_str(out, max, &p, "media: no hay ningun video en marcha\n");
    }
    else if (seq(verb, "seek")) {
        uint32_t s = 0; while (*args >= '0' && *args <= '9') s = s * 10 + (uint32_t)(*args++ - '0');
        media_seek_abs(s); put_str(out, max, &p, "media: salto pedido\n");
    } else if (seq(verb, "status")) {
        static const char *const names[] = { "inactivo", "cargando", "reproduciendo", "en pausa", "terminado", "error" };
        put_str(out, max, &p, "media: "); put_str(out, max, &p, names[state]); put_str(out, max, &p, "  ");
        put_str(out, max, &p, cur_path); put_str(out, max, &p, "\n  pos ");
        put_dec(out, max, &p, pos_us / 1000u); put_str(out, max, &p, " ms de "); put_dec(out, max, &p, dur_us / 1000u);
        put_str(out, max, &p, " ms, fotogramas "); put_dec(out, max, &p, st_frames); put_str(out, max, &p, ", mostrados "); put_dec(out, max, &p, st_shown);
        put_str(out, max, &p, ", saltados "); put_dec(out, max, &p, st_dropped); put_str(out, max, &p, ", malos "); put_dec(out, max, &p, st_bad);
        put_str(out, max, &p, ", retraso max "); put_dec(out, max, &p, st_late_ms); put_str(out, max, &p, " ms, audio ");
        put_dec(out, max, &p, st_audio_bytes); put_str(out, max, &p, " bytes, huecos "); put_dec(out, max, &p, st_gaps);
        if (msg[0]) { put_str(out, max, &p, "\n  "); put_str(out, max, &p, msg); }
        if (st_simd && !is_audio_only) {                           /* SOMA_863_VIDEO_SIMD */
            put_str(out, max, &p, "\n  rutinas de video: ");
            put_str(out, max, &p, st_simd >= 4 ? "SSE4.2 + AVX2" : st_simd == 3 ? "SSE4.2" : "C (el procesador no tiene SSE4.2)");
        }
        put_str(out, max, &p, "\n");
    } else return 0;       /* 'gui' lo gestiona el shell (abre la ventana) */
    kprint(out);
    return 1;
}

/* SOMA_557_MEDIA_QUIETA: la version de la ventana, para que el escritorio no la vuelva a pintar si no ha cambiado nada.
 * Reproduciendo, cargando o esperando datos cambia en cada consulta, como hasta ahora. Parada, en pausa o terminada es un resumen
 * de lo que pinta y escribe el hilo reproductor (estado, posicion, imagen, medidores, contadores, aviso, archivo) mas me_ver, que
 * suben las funciones de entrada y la busqueda de archivos. La ventana avisa de que sigue abierta al pintarse (si no, el
 * reproductor se para); como ahora puede no pintarse, tambien avisa aqui: el escritorio pregunta la version de cada ventana
 * visible en cada latido. */
static uint32_t me_mezcla(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    for (uint32_t i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
    return h;
}
uint32_t media_version(void)
{
    last_render_ms = timer_get_uptime_ms(); gui_seen = 1;
    int st = state;
    if (st == ST_PLAYING || st == ST_LOADING || buffering || stream_pending || cmd_open) return me_ver * 2654435761u + ++me_anima;
    uint64_t pu = pos_us, du = dur_us;
    uint32_t e[18] = { me_ver, (uint32_t)st, (uint32_t)front, fw, fh, (uint32_t)pu, (uint32_t)(pu >> 32), (uint32_t)du, (uint32_t)(du >> 32),
                       st_shown, st_dropped, st_gaps, a_rate, (uint32_t)is_audio_only, (uint32_t)vu_n, (uint32_t)nfiles, (uint32_t)sel,
                       (uint32_t)list_scroll };
    uint32_t h = me_mezcla(2166136261u, e, sizeof e);
    h = me_mezcla(h, vu, sizeof vu);
    h = me_mezcla(h, msg, sizeof msg);
    return me_mezcla(h, cur_path, sizeof cur_path);
}
