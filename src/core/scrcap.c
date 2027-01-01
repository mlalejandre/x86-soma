/* SOMA_179_T480S: captura de pantalla. Ver scrcap.h */
#include "permisos.h"   /* SOMA_604_PERMISOS */
#include "acceso.h"      /* SOMA_363_ACCESO */
#include "fs.h"
#include <stdint.h>
#include <stddef.h>
#include "scrcap.h"
#include "fb.h"
#include "jpeg_enc.h"
#include "png_enc.h"
#include "avi_wr.h"
#include "wav.h"
#include "audio_sys.h"
#include "bigfs.h"
#include "bigfs_glue.h"
#include "clipboard.h"
#ifdef __x86_64__
#include "bootfb.h"
#endif
#include "thread.h"
#include "mem.h"
#include "console.h"
#include "idt.h"
#include "smp.h"        /* SOMA_869_GRABAR_NUCLEOS */
#include "arch.h"       /* SOMA_886_GRABAR_60: arch_pause */
#include "gui.h"                                                 /* SOMA_614_CAPTURA_BARRA: gui_despierta */
#include "h264_enc.h"                                              /* SOMA_616_GRABACION_HD */
#include "mp4_wr.h"
#include "aac_enc.h"                                               /* SOMA_625_AAC: el sonido en AAC */
#include "unidades.h"

#define VCH_BYTES  (512u * 1024u)
#define VMAXCH     96u                        /* 48 MiB de video como maximo */
#define VMAXF      30000u
#define ACH_SAMP   32768u                     /* muestras de 16 bits por trozo de audio (64 KiB) */
#define AMAXCH     512u                       /* 32 MiB de audio: unos 5 min 49 s a 48 kHz mono */
#define ARATE      48000u
#define QUALITY    65

static int started;
static struct scrcap_info G;                  /* lo que ve la interfaz */
static volatile int rec_on, saving, a_on, a_full, tap_in, busy_shot, quit_req;
static uint32_t rec_fps = 30;                 /* SOMA_886_GRABAR_60: el de esta grabacion (60 con una partida en marcha) */
static uint64_t ult_volcado, ult_captura;
static uint32_t rec_mode, opt_fps = 30, opt_div = 1;   /* SOMA_616_GRABACION_HD: por defecto, tamano real y 30 tramas/s (antes 10 y la mitad) */
static uint64_t t0, next_frame, fps_t0; static uint32_t fps_n, enc_sum, enc_cnt;
static uint32_t ow, oh;
static uint32_t *sbuf; static uint8_t *jbuf; static uint32_t jcap; static uint64_t last_hash; static uint32_t last_off, last_len;
static uint8_t *vch[VMAXCH]; static uint32_t nvch, vch_used;
static uint32_t *vf_off, *vf_len, *vf_ms; static uint32_t nvf, ndup, nskip; static uint64_t vbytes;
static int16_t *ach[AMAXCH]; static volatile uint64_t apos;
static struct scrcap_rs rs; static uint32_t level_peak; static uint32_t tap_calls, tap_rate;
/* peticiones */
static volatile int pend_shot, pend_start, pend_stop, hk_shot, hk_toggle; static uint64_t pend_shot_at, pend_start_at; static uint32_t pend_start_mode; static char pend_path[96];

static void setmsg(const char *s) { uint32_t i = 0; while (s && s[i] && i + 1 < sizeof G.msg) { G.msg[i] = s[i]; i++; } G.msg[i] = 0; G.msg_seq++; }
static void ap_s(char *o, uint32_t max, uint32_t *p, const char *s) { while (*s && *p + 1 < max) o[(*p)++] = *s++; o[*p < max ? *p : max - 1] = 0; }
static void ap_d(char *o, uint32_t max, uint32_t *p, uint64_t v) { char b[24]; int i = 23; b[i] = 0; if (!v) b[--i] = '0'; while (v) { b[--i] = (char)('0' + v % 10); v /= 10; } ap_s(o, max, p, b + i); }
static int seq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static uint32_t num(const char *s) { uint32_t v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + (uint32_t)(*s++ - '0'); return v; }
static int tok(const char **q, char *o, uint32_t max) { const char *s = *q; while (*s == ' ') s++; if (!*s) return 0; uint32_t i = 0; while (*s && *s != ' ') { if (i + 1 < max) o[i++] = *s; s++; } o[i] = 0; *q = s; return 1; }
static void mcopy(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; for (uint32_t i = 0; i < n; i++) a[i] = b[i]; }
static void cpy(char *d, uint32_t max, const char *s) { uint32_t i = 0; while (s[i] && i + 1 < max) { d[i] = s[i]; i++; } d[i] = 0; }
static const char *errtxt(int r)
{
    switch (r) {
    case -12: return "sin memoria";
    case -16: return "ocupado (ya hay una captura en marcha)";
    case -19: return "no hay almacen BIGFS: usa 'big format yes'";
    case -22: return "argumento no valido";
    case -28: return "sin espacio en el almacen";
    case -61: return "no hay nada que guardar (demasiado corto)";
    case -5:  return "error al codificar o escribir";
    default:  return bigfs_strerror(r);
    }
}

/* ---- audio interno ---- */
static volatile int a_anillo;                  /* SOMA_616_GRABACION_HD */
static void a_put(int16_t s)
{
    uint64_t i = apos; uint64_t c = i / ACH_SAMP;
    if (a_anillo) c %= AMAXCH;                           /* SOMA_616_GRABACION_HD: el audio se va escribiendo: los trozos se reutilizan */
    else if (c >= AMAXCH) { a_full = 1; a_on = 0; return; }
    if (!ach[c]) { ach[c] = (int16_t *)kmalloc(ACH_SAMP * 2u); if (!ach[c]) { a_full = 1; a_on = 0; return; } }
    ach[c][i % ACH_SAMP] = s; apos = i + 1;
}
static void a_pad(uint64_t upto) { while (apos < upto && a_on) a_put(0); }
/* SOMA_897_VIDEO_ENTERO: el silencio se escribe mientras se graba, no de golpe al parar. Antes, tras un rato sin sonido, el
 * audio de todo ese rato quedaba al final del archivo, lejos de su imagen, y el reproductor se colgaba a la mitad. El que graba
 * rellena hasta 400 ms antes de ahora (lo que suene despues lo pone tap() en su sitio); tap() y el relleno no se pisan. */
static volatile int a_cerrojo;
#define A_MARGEN_MS 400u
static void a_relleno_vivo(void)
{
    if (!a_on || __sync_lock_test_and_set(&a_cerrojo, 1)) return;   /* si tap() esta escribiendo, ya se rellenara la proxima vez */
    uint64_t ahora = timer_get_uptime_ms();
    if (ahora > t0 + A_MARGEN_MS) a_pad((ahora - t0 - A_MARGEN_MS) * (ARATE / 1000u));
    __sync_lock_release(&a_cerrojo);
}

static void tap(const int16_t *st, uint32_t frames, uint32_t rate, uint32_t queued)
{
    if (!a_on || !rate) return;
    __sync_fetch_and_add(&tap_in, 1);
    while (__sync_lock_test_and_set(&a_cerrojo, 1)) thread_yield();   /* SOMA_897_VIDEO_ENTERO */
    if (a_on) {
        tap_calls++; tap_rate = rate;
        if (rs.rate != rate) scrcap_rs_reset(&rs, rate);
        uint32_t pk = 0; for (uint32_t i = 0; i < frames; i++) { int32_t l = st[2 * i], r = st[2 * i + 1]; uint32_t a = (uint32_t)((l < 0 ? -l : l) > (r < 0 ? -r : r) ? (l < 0 ? -l : l) : (r < 0 ? -r : r)); if (a > pk) pk = a; }
        level_peak = pk > 32767 ? 32767 : pk;
        uint64_t now = timer_get_uptime_ms();
        uint64_t end_exp = (now - t0) * (ARATE / 1000u) + (uint64_t)queued * ARATE / rate;
        uint64_t nest = (uint64_t)frames * ARATE / rate;
        uint64_t start = end_exp > nest ? end_exp - nest : 0;
        if (apos + 960u < start) a_pad(start);                     /* hubo silencio antes de este sonido */
        int16_t tmp[512];
        uint32_t done = 0, per = 128;                               /* 128 entradas dan, como mucho, 128*48000/8000 = 768 salidas: se hacen porciones de 64 */
        per = 64;
        while (done < frames && a_on) {
            uint32_t k = frames - done < per ? frames - done : per;
            uint32_t m = scrcap_rs_run(&rs, st + 2u * done, k, tmp, 512);
            for (uint32_t i = 0; i < m && a_on; i++) a_put(tmp[i]);
            done += k;
        }
    }
    __sync_lock_release(&a_cerrojo);
    __sync_fetch_and_sub(&tap_in, 1);
}

static void a_free(void) { for (uint32_t i = 0; i < AMAXCH; i++) if (ach[i]) { kfree(ach[i]); ach[i] = 0; } apos = 0; }
static void v_free(void)
{
    for (uint32_t i = 0; i < nvch; i++) { kfree(vch[i]); vch[i] = 0; }
    nvch = 0; vch_used = 0; nvf = 0; ndup = 0; nskip = 0; vbytes = 0; last_len = 0; last_hash = 0;
    if (sbuf) { kfree(sbuf); sbuf = 0; }
    if (jbuf) { kfree(jbuf); jbuf = 0; }
    if (vf_off) { kfree(vf_off); vf_off = 0; }
    if (vf_len) { kfree(vf_len); vf_len = 0; }
    if (vf_ms) { kfree(vf_ms); vf_ms = 0; }
}

/* ---- BIGFS ---- */
static int ensure_dir(struct bigfs *fs, const char *d) { uint32_t ino; if (bigfs_lookup(fs, d, &ino) == (int)BIGFS_T_DIR) return 0; return bigfs_mkdir(fs, d); }
static void next_name(struct bigfs *fs, const char *dir, const char *pr, const char *ext, char *name, uint32_t max)
{
    for (uint32_t i = 1; i < 1000; ++i) {
        uint32_t p = 0; ap_s(name, max, &p, dir); ap_s(name, max, &p, "/"); ap_s(name, max, &p, pr);
        if (i < 100) ap_s(name, max, &p, "0");
        if (i < 10) ap_s(name, max, &p, "0");
        ap_d(name, max, &p, i); ap_s(name, max, &p, ext);
        uint32_t ino; if (bigfs_lookup(fs, name, &ino) < 0) break;
    }
}
struct bsink { struct bigfs *fs; uint32_t ino; };
static int sink_cb(void *u, uint64_t off, const void *b, uint32_t n)
{
    struct bsink *s = (struct bsink *)u;
    return bigfs_write(s->fs, s->ino, off, b, n) == (int64_t)n ? 0 : -1;
}
static void remember(const char *name) { cpy(G.last, sizeof G.last, name); }

/* ---- imagen ---- */
int scrcap_shot(const char *path, char *used, uint32_t max)
{
    if (fb_plano_cede(1500)) thread_sleep(200);                       /* SOMA_1617_INTEL_PLANO: el video o el juego, pintados por SOMA para la captura */
    if (!perm_ok(PR_PANTALLA)) return PERM_DENEGADO;                 /* SOMA_604_PERMISOS */
    if (!fb_is_active()) return -19 - 1000;                                   /* -1019: sin pantalla grafica */
    if (__sync_lock_test_and_set(&busy_shot, 1)) return -16;
    int e = 0; struct bigfs *fs = bigfs_sys(&e);
    int rc = 0;
    int usu = (!path || !*path) && acceso_usuario();               /* SOMA_363_ACCESO: las capturas, a /usuario/Imagenes/Capturas */
    if (!fs && !usu) { rc = -19; goto out; }
    uint32_t W = fb_get_width(), H = fb_get_height();
    if (!W || !H) { rc = -22; goto out; }
    uint32_t *px = (uint32_t *)kmalloc((size_t)W * H * 4u);
    size_t cap = (size_t)W * H * 4u + 4096u, wk = png_work_size((int)W, (int)H);
    uint8_t *png = (uint8_t *)kmalloc(cap); void *work = kmalloc(wk);
    if (!px || !png || !work) { rc = -12; goto free3; }
    if (!fb_read_rect(0, 0, (int32_t)W, (int32_t)H, px)) { rc = -22; goto free3; }
    size_t pn = png_encode_rgb(px, (int)W, (int)H, png, cap, work);
    if (!pn) { rc = -5; goto free3; }
    char name[BIGFS_PATH_MAX + 1]; uint32_t p = 0;
    if (usu) {
        char dir[64]; acceso_carpeta(ACC_CAPTURAS, dir, sizeof dir);
        if (acceso_libre(dir, "captura_", ".png", name, sizeof name) != 0 || vfs_write(name, (const char *)png, (uint32_t)pn) < 0) rc = -28;
        else { rc = 0; if (used) { uint32_t q = 0; ap_s(used, max, &q, name); } remember(name); }
        goto free3;
    }
    if (path && *path) ap_s(name, sizeof name, &p, path);
    else { ensure_dir(fs, "/capturas"); next_name(fs, "/capturas", "captura_", ".png", name, sizeof name); }
    uint32_t ino; rc = bigfs_create(fs, name, &ino);
    if (rc >= 0) {
        int64_t w = bigfs_write(fs, ino, 0, png, (uint32_t)pn);
        if (w != (int64_t)pn) { bigfs_unlink(fs, name); rc = w < 0 ? (int)w : -28; }
        else { rc = 0; if (used) { uint32_t q = 0; ap_s(used, max, &q, name); } remember(name); }
    }
free3:
    if (px) { kfree(px); }
    if (png) { kfree(png); }
    if (work) { kfree(work); }
out:
    busy_shot = 0;
    return rc;
}

/* ---- video ---- */
static int rec_alloc(void)
{
    uint32_t W = fb_get_width(), H = fb_get_height(), d = opt_div;
    ow = W / d; oh = H / d;
    if (!fb_is_active() || ow < 16 || oh < 16) return -19;
    sbuf = (uint32_t *)kmalloc((size_t)ow * oh * 4u);
    jcap = ow * oh * 2u + 65536u; jbuf = (uint8_t *)kmalloc(jcap);
    vf_off = (uint32_t *)kmalloc(VMAXF * 4u); vf_len = (uint32_t *)kmalloc(VMAXF * 4u); vf_ms = (uint32_t *)kmalloc(VMAXF * 4u);
    if (!sbuf || !jbuf || !vf_off || !vf_len || !vf_ms) { v_free(); return -12; }
    return 0;
}

static void grab_frame(void)
{
    uint64_t a = timer_get_uptime_ms();
    uint32_t W = fb_get_width(), H = fb_get_height(), d = opt_div;
    const volatile uint32_t *fbp = fb_get_buffer();
    if (!fb_is_active() || !fbp || W / d != ow || H / d != oh) { nskip++; return; }       /* cambio de resolucion: no se mezclan tamanos */
    scrcap_box((const uint32_t *)fbp, W, ow, oh, d, sbuf);
    uint64_t h = 1469598103934665603ull; const uint32_t *q = sbuf; uint32_t n = ow * oh;
    for (uint32_t i = 0; i < n; i++) { h ^= q[i]; h *= 1099511628211ull; }
    if (nvf >= VMAXF) { rec_on = 0; setmsg("Limite de tramas: grabacion detenida"); return; }
    uint32_t off, len;
    if (nvf && h == last_hash && last_len) { off = last_off; len = last_len; ndup++; }           /* pantalla quieta: se repite la trama sin gastar memoria */
    else {
        size_t jn = jpeg_encode_rgb(sbuf, (int)ow, (int)oh, (int)ow, QUALITY, jbuf, jcap);
        if (!jn || jn > VCH_BYTES) { nskip++; if (!nvf) return; off = last_off; len = last_len; ndup++; }
        else {
            if (!nvch || vch_used + (uint32_t)jn > VCH_BYTES) {
                if (nvch >= VMAXCH) { rec_on = 0; setmsg("Memoria llena: grabacion detenida"); return; }
                uint8_t *c = (uint8_t *)kmalloc(VCH_BYTES);
                if (!c) { rec_on = 0; setmsg("Sin memoria: grabacion detenida"); return; }
                vch[nvch++] = c; vch_used = 0;
            }
            mcopy(vch[nvch - 1] + vch_used, jbuf, (uint32_t)jn);
            off = (nvch - 1) * VCH_BYTES + vch_used; len = (uint32_t)jn; vch_used += len; vbytes += len;
            last_hash = h; last_off = off; last_len = len;
        }
    }
    vf_off[nvf] = off; vf_len[nvf] = len; vf_ms[nvf] = (uint32_t)(a - t0); nvf++;
    uint64_t b = timer_get_uptime_ms();
    enc_sum += (uint32_t)(b - a); enc_cnt++; fps_n++;
    if (!fps_t0) fps_t0 = b;
    if (b - fps_t0 >= 1000) { G.fps_x10 = (uint32_t)((uint64_t)fps_n * 10000u / (b - fps_t0)); fps_n = 0; fps_t0 = b; }
}

/* ==== SOMA_616_GRABACION_HD: video H.264 a tamano real, escrito en MP4 (o MOV si lleva sonido) mientras se graba ====
 * Lo que no cambia de una trama a otra no ocupa casi nada, asi que una hora de escritorio cabe en poco. Ni el video ni el audio
 * se quedan en memoria: van al archivo por trozos (bufer de 1 MiB). Una trama clave cada 5 s para poder saltar en el reproductor. */
#define HD_QP      20
#define HD_CLAVE_MS 5000u
#define HD_BUF     (1u << 20)
#define HD_HORAS   3u
struct hd_sumidero { int usu; struct bigfs *fs; uint32_t ino; char ruta[BIGFS_PATH_MAX + 1]; uint8_t *buf; uint32_t n; uint64_t base; int err; };
static struct hd_sumidero hs;
static int hd_on;                               /* la grabacion en curso es HD */
static int opt_hd = 1;                          /* 1 = H.264 (MP4/MOV); 0 = como antes (AVI MJPG en memoria) */
static struct h264e *he; static void *he_mem; static uint8_t *he_out; static uint32_t he_cap;
static struct mp4w hm; static void *hm_mem;
static uint64_t hd_ult_ms, hd_clave_ms, a_hecho;
static int16_t *a_tmp;

static int hs_vuelca(void)
{
    if (hs.err) return -1;
    if (!hs.n) return 0;
    int r = hs.usu ? unid_anadir(hs.ruta, hs.buf, hs.n, 0) : (bigfs_write(hs.fs, hs.ino, hs.base, hs.buf, hs.n) == (int64_t)hs.n ? 0 : -1);
    if (r) { hs.err = 1; return -1; }
    hs.base += hs.n; hs.n = 0;
    return 0;
}
static int hs_pon(void *u, uint64_t off, const void *b, uint32_t n)
{
    (void)u; (void)off;
    const uint8_t *q = (const uint8_t *)b;
    while (n) {
        if (hs.n == HD_BUF && hs_vuelca()) return -1;
        uint32_t k = HD_BUF - hs.n < n ? HD_BUF - hs.n : n;
        mcopy(hs.buf + hs.n, q, k); hs.n += k; q += k; n -= k;
    }
    return hs.err ? -1 : 0;
}
static int hs_reescribe(void *u, uint64_t off, const void *b, uint32_t n)
{
    (void)u;
    if (hs_vuelca()) return -1;
    if (hs.usu) return unid_pwrite(hs.ruta, off, b, n, 0) == 0 ? 0 : -1;
    return bigfs_write(hs.fs, hs.ino, off, b, n) == (int64_t)n ? 0 : -1;
}
/* SOMA_625_AAC */
static struct aac_enc *hd_aac; static int16_t *hd_abuf; static uint32_t hd_an; static uint8_t *hd_aout;
static void hc_termina(void);
static void hd_libera(int borra)
{
    hc_termina();                                                 /* SOMA_886_GRABAR_60 */
    if (borra && hs.ruta[0]) { if (hs.usu) (void)unid_borrar(hs.ruta, 0); else if (hs.fs) (void)bigfs_unlink(hs.fs, hs.ruta); }
    if (hs.buf) { kfree(hs.buf); hs.buf = 0; }
    if (he_mem) { kfree(he_mem); he_mem = 0; } he = 0;
    if (he_out) { kfree(he_out); he_out = 0; }
    if (hm_mem) { kfree(hm_mem); hm_mem = 0; }
    if (a_tmp) { kfree(a_tmp); a_tmp = 0; }
    if (hd_aac) { kfree(hd_aac); hd_aac = 0; }                   /* SOMA_625_AAC */
    if (hd_abuf) { kfree(hd_abuf); hd_abuf = 0; }
    if (hd_aout) { kfree(hd_aout); hd_aout = 0; }
    if (sbuf) { kfree(sbuf); sbuf = 0; }
    hs.ruta[0] = 0; hd_on = 0; a_anillo = 0;
}
/* SOMA_625_AAC: el sonido va en AAC (mono, 96 kb/s) dentro de un .mp4 normal en vez de PCM en .mov: ocupa 8 veces menos y se ve en
 * cualquier sitio. Las muestras se juntan de 1024 en 1024 */
static void hd_aac_trama(void)
{
    if (!hd_aac) return;
    uint32_t b = aac_enc_trama(hd_aac, hd_abuf, hd_aout, AAC_MAX_BYTES);
    if (b) (void)mp4w_audio_aac(&hm, hd_aout, b);
    hd_an = 0;
}
/* SOMA_869_GRABAR_NUCLEOS: los cortes de cada trama, uno en cada nucleo libre (smp_parallel decide cuantos: con la IA o una
 * consola en marcha, menos; con 'cpus 1', solo este). Antes toda la codificacion iba en el nucleo 0, el que pinta el escritorio. */
static void hd_reparte(void (*fn)(int, int, void *), void *arg, void *ctx) { (void)ctx; smp_parallel(fn, arg); }

/* ================================================================ SOMA_886_GRABAR_60: la codificacion fuera del nucleo 0
 * Antes, cada trama se codificaba en el hilo de la grabadora (nucleo 0) repartiendo los cortes con smp_parallel: el nucleo 0 quedaba
 * parado mientras tanto, y con eso el escritorio, el volcado de la consola y el sonido. Ahora, si hay nucleos para reservar
 * (smp_kjob), el H.264 lo hacen uno o dos nucleos reservados mientras dura la grabacion: el nucleo 0 solo copia la imagen a una de
 * HC_N ranuras (a trozos repartidos, smp_parallel: unos pocos ms) y despues escribe en el MP4 lo ya codificado. Las ranuras van en
 * orden: hc_w (capturadas) >= hc_r (codificadas) >= hc_c (escritas). Sin nucleos que reservar, como antes. */
#define HC_N 3
struct hc_ranura { uint32_t *px; uint8_t *out; int32_t len; int clave, forzar; uint64_t ms; };
static struct hc_ranura hc[HC_N];
static volatile uint32_t hc_w, hc_r, hc_c;
static volatile int hc_para;
static int hc_on, hc_nuc = -1, hc_nuc2 = -1;
static int hc_ult_nucleos;                                         /* la ultima grabacion: nucleos reservados (0 = en el nucleo 0) */
static uint64_t hc_clave_ms;                                       /* la ultima trama que se pidio clave */
struct hc_par { void (*fn)(int, int, void *); void *arg; volatile uint32_t seq, hecho; volatile int para; };
static struct hc_par hc_p;
static void hc_reparte(void (*fn)(int, int, void *), void *arg, void *ctx)   /* en el nucleo del codificador: la mitad en el otro */
{
    struct hc_par *p = (struct hc_par *)ctx;
    if (hc_nuc2 < 1) { fn(0, 1, arg); return; }
    p->fn = fn; p->arg = arg;
    uint32_t s = p->seq + 1u;
    __atomic_store_n(&p->seq, s, __ATOMIC_RELEASE);
    fn(0, 2, arg);
    while (__atomic_load_n(&p->hecho, __ATOMIC_ACQUIRE) != s) arch_pause();
}
static void hc_ayudante(int idx, int n, void *a)
{
    (void)idx; (void)n;
    struct hc_par *p = (struct hc_par *)a; uint32_t visto = __atomic_load_n(&p->seq, __ATOMIC_ACQUIRE);
    for (;;) {
        uint32_t s = __atomic_load_n(&p->seq, __ATOMIC_ACQUIRE);
        if (s != visto) { p->fn(1, 2, p->arg); visto = s; __atomic_store_n(&p->hecho, s, __ATOMIC_RELEASE); continue; }
        if (__atomic_load_n(&p->para, __ATOMIC_ACQUIRE)) break;
        arch_pause();
    }
}
static void hc_codificador(int idx, int n, void *a)
{
    (void)idx; (void)n; (void)a;
    for (;;) {
        uint32_t r = hc_r;
        if (r != __atomic_load_n(&hc_w, __ATOMIC_ACQUIRE)) {
            struct hc_ranura *x = &hc[r % HC_N]; int clave = 0;
            x->len = h264e_trama(he, x->px, ow, x->forzar, 0, x->out, he_cap, &clave);
            x->clave = clave;
            __atomic_store_n(&hc_r, r + 1u, __ATOMIC_RELEASE);
            continue;
        }
        if (__atomic_load_n(&hc_para, __ATOMIC_ACQUIRE)) break;
        arch_pause();
    }
}
struct hc_copia { const uint32_t *src; uint32_t st; uint32_t *dst; };
static void hc_copia_parte(int i, int n, void *a)
{
    struct hc_copia *c = (struct hc_copia *)a;
    uint32_t y0 = oh * (uint32_t)i / (uint32_t)n, y1 = oh * (uint32_t)(i + 1) / (uint32_t)n;
    for (uint32_t y = y0; y < y1; y++) memcpy(c->dst + (uint64_t)y * ow, c->src + (uint64_t)y * c->st, (size_t)ow * 4u);
}
static void hc_libera_ranuras(void)
{
    for (int i = 0; i < HC_N; i++) { if (hc[i].px) kfree(hc[i].px); if (hc[i].out) kfree(hc[i].out); hc[i].px = 0; hc[i].out = 0; }
}
/* para los nucleos del codificador (despues de que acabe lo que tenga entre manos) */
static void hc_termina(void)
{
    if (!hc_on) return;
    __atomic_store_n(&hc_para, 1, __ATOMIC_RELEASE);
    smp_kjob_release(hc_nuc);                                       /* espera a que el codificador salga de su bucle */
    __atomic_store_n(&hc_p.para, 1, __ATOMIC_RELEASE);
    if (hc_nuc2 > 0) smp_kjob_release(hc_nuc2);
    hc_nuc = hc_nuc2 = -1; hc_on = 0;
    hc_libera_ranuras();
}
static int hc_empieza(void)
{
    hc_on = 0; hc_w = hc_r = hc_c = 0; hc_para = 0; hc_clave_ms = 0; hc_ult_nucleos = 0;
    hc_p.seq = hc_p.hecho = 0; hc_p.para = 0;
    for (int i = 0; i < HC_N; i++) {
        hc[i].px = (uint32_t *)kmalloc((size_t)ow * oh * 4u); hc[i].out = (uint8_t *)kmalloc(he_cap);
        if (!hc[i].px || !hc[i].out) { hc_libera_ranuras(); return -1; }
    }
    hc_nuc = smp_kjob_reserve();
    if (hc_nuc < 1) { hc_libera_ranuras(); hc_nuc = -1; return -1; }
    hc_nuc2 = smp_kjob_reserve();                                   /* el segundo, si lo hay (si no, un nucleo solo) */
    h264e_cortes(he, 8, hc_reparte, &hc_p);
    if (hc_nuc2 > 0) smp_kjob_start(hc_nuc2, hc_ayudante, &hc_p);
    smp_kjob_start(hc_nuc, hc_codificador, 0);
    hc_on = 1; hc_ult_nucleos = hc_nuc2 > 0 ? 2 : 1;
    return 0;
}
static void hd_escribe(const uint8_t *buf, int32_t r, int clave, uint64_t a)   /* una trama codificada, al MP4 (en el nucleo 0) */
{
    if (r < 0) { nskip++; return; }
    if (clave) hd_clave_ms = a;
    if (mp4w_video(&hm, buf, (uint32_t)r, nvf ? (uint32_t)(a - hd_ult_ms) : 0, clave)) {
        pend_stop = 1; setmsg(hm.n >= hm.c.max_tramas ? "Grabacion demasiado larga: se para y se guarda" : "No cabe mas en el disco: se para y se guarda");
        return;
    }
    hd_ult_ms = a; nvf++; vbytes = hm.pos; if (r < 64) ndup++;
}
static int hd_empieza(uint32_t mode)
{
    uint32_t W = fb_get_width(), H = fb_get_height(), d = opt_div;
    if (!fb_is_active()) return -19;
    ow = (W / d) & ~1u; oh = (H / d) & ~1u;
    if (ow < 16 || oh < 16) return -19;
    for (uint32_t i = 0; i < sizeof hs; i++) ((uint8_t *)&hs)[i] = 0;
    uint32_t maxf = rec_fps * 3600u * HD_HORAS + 64u, maxa = (uint32_t)((uint64_t)ARATE * 3600u * HD_HORAS / AAC_TRAMA + 64u);   /* SOMA_625_AAC: tramas AAC */
    he_mem = kmalloc((size_t)h264e_tam(ow, oh)); he_cap = h264e_max_trama(ow, oh); he_out = (uint8_t *)kmalloc(he_cap);
    hm_mem = kmalloc((size_t)mp4w_tam_indices(maxf, maxa)); hs.buf = (uint8_t *)kmalloc(HD_BUF);
    a_tmp = (int16_t *)kmalloc(ACH_SAMP * 2u);
    if (d > 1) sbuf = (uint32_t *)kmalloc((size_t)ow * oh * 4u);
    int au = (mode & SC_AUDIO) != 0;
    if (au) { hd_aac = (struct aac_enc *)kmalloc(sizeof *hd_aac); hd_abuf = (int16_t *)kmalloc(AAC_TRAMA * 2u); hd_aout = (uint8_t *)kmalloc(AAC_MAX_BYTES); hd_an = 0; }
    if (!he_mem || !he_out || !hm_mem || !hs.buf || !a_tmp || (d > 1 && !sbuf) || (au && (!hd_aac || !hd_abuf || !hd_aout))) { hd_libera(0); return -12; }
    if (au && aac_enc_abre(hd_aac, ARATE, 1, 96) != 0) { hd_libera(0); return -22; }
    he = h264e_init(he_mem, ow, oh, HD_QP, 0x7FFFFFFFu);
    if (!he) { hd_libera(0); return -22; }
    h264e_cortes(he, 8, hd_reparte, 0);                          /* SOMA_869_GRABAR_NUCLEOS: 8 cortes (sirve con cualquier numero de nucleos) */
    (void)hc_empieza();                                          /* SOMA_886_GRABAR_60: en nucleos reservados, si los hay */
    /* el archivo: Mi unidad (Videos) si hay pendrive de SOMA; si no, /capturas del almacen */
    const char *ext = ".mp4";                                   /* SOMA_625_AAC: con sonido tambien (AAC) */
    hs.usu = acceso_usuario();
    if (hs.usu) {
        char dir[64]; acceso_carpeta(ACC_VIDEOS, dir, sizeof dir);
        struct acc_sec as;
        if (acceso_libre(dir, "pantalla_", ext, hs.ruta, sizeof hs.ruta) != 0 || acceso_sec_abre(&as, hs.ruta) != 0) { hs.ruta[0] = 0; hd_libera(0); return -28; }
    } else {
        int e = 0; hs.fs = bigfs_sys(&e);
        if (!hs.fs) { hd_libera(0); return -19; }
        ensure_dir(hs.fs, "/capturas"); next_name(hs.fs, "/capturas", "pantalla_", ext, hs.ruta, sizeof hs.ruta);
        if (bigfs_create(hs.fs, hs.ruta, &hs.ino) < 0) { hs.ruta[0] = 0; hd_libera(0); return -28; }
    }
    static uint8_t sps[64], pps[32];
    struct mp4w_cfg c = { ow, oh, maxf, au ? ARATE : 0u, 0, sps, pps, h264e_sps(he, sps, sizeof sps), h264e_pps(he, pps, sizeof pps), hs_pon, hs_reescribe, 0,
                          au, 1, 96, AAC_TRAMA, { 0, 0 } };                           /* SOMA_625_AAC */
    if (au) aac_enc_asc(hd_aac, c.asc);
    if (mp4w_abre(&hm, &c, hm_mem, maxa)) { hd_libera(1); return -28; }
    a_hecho = 0; hd_clave_ms = 0; hd_ult_ms = 0;
    a_anillo = au; hd_on = 1;
    return 0;
}
/* el audio que ya esta completo (trozos enteros), o todo lo que haya si `todo` */
static void hd_audio(int todo)
{
    if (!(rec_mode & SC_AUDIO)) return;
    if (!todo) a_relleno_vivo();                                  /* SOMA_897_VIDEO_ENTERO */
    for (;;) {
        uint64_t hay = apos > a_hecho ? apos - a_hecho : 0;
        uint64_t ini = a_hecho % ACH_SAMP; uint32_t k = (uint32_t)(ACH_SAMP - ini);
        if (hay < k) { if (!todo || !hay) return; k = (uint32_t)hay; }
        uint32_t c = (uint32_t)((a_hecho / ACH_SAMP) % AMAXCH);
        if (ach[c]) { mcopy(a_tmp, ach[c] + ini, k * 2u); }
        else for (uint32_t i = 0; i < k; i++) a_tmp[i] = 0;
        for (uint32_t i = 0; i < k; i++) { hd_abuf[hd_an++] = a_tmp[i]; if (hd_an == AAC_TRAMA) hd_aac_trama(); }   /* SOMA_625_AAC */
        a_hecho += k;
        if (a_hecho % ACH_SAMP == 0 && ach[c]) { int16_t *f = ach[c]; ach[c] = 0; kfree(f); }   /* el trozo se puede reutilizar */
    }
}
static void hd_trama(void)
{
    uint64_t a = timer_get_uptime_ms();
    uint32_t W = fb_get_width(), H = fb_get_height(), d = opt_div;
    const volatile uint32_t *fbp = fb_get_buffer();
    if (!fb_is_active() || !fbp || (W / d & ~1u) != ow || (H / d & ~1u) != oh) { nskip++; return; }   /* cambio de resolucion */
    const uint32_t *src = (const uint32_t *)fbp; uint32_t st = W;
    if (d > 1) { scrcap_box((const uint32_t *)fbp, W, ow, oh, d, sbuf); src = sbuf; st = ow; }
    int clave = 0, forzar = !nvf || a - hd_clave_ms >= HD_CLAVE_MS;
    int32_t r = h264e_trama(he, src, st, forzar, 0, he_out, he_cap, &clave);
    if (r < 0) { nskip++; return; }
    hd_escribe(he_out, r, clave, a);                              /* SOMA_886_GRABAR_60 */
    if (pend_stop) return;
    hd_audio(0);
    uint64_t b = timer_get_uptime_ms();
    enc_sum += (uint32_t)(b - a); enc_cnt++; fps_n++;
    if (!fps_t0) fps_t0 = b;
    if (b - fps_t0 >= 1000) { G.fps_x10 = (uint32_t)((uint64_t)fps_n * 10000u / (b - fps_t0)); fps_n = 0; fps_t0 = b; }
}
/* SOMA_886_GRABAR_60: con la tuberia. Recoge (en orden) lo ya codificado y lo escribe; despues, si toca, captura otra trama */
static void hd_recoge(void)
{
    while (hc_c != __atomic_load_n(&hc_r, __ATOMIC_ACQUIRE)) {
        struct hc_ranura *x = &hc[hc_c % HC_N];
        uint64_t b0 = timer_get_uptime_ms();
        hd_escribe(x->out, x->len, x->clave, x->ms);
        __atomic_store_n(&hc_c, hc_c + 1u, __ATOMIC_RELEASE);
        uint64_t b = timer_get_uptime_ms();
        enc_sum += (uint32_t)(b - b0); enc_cnt++; fps_n++;
        if (!fps_t0) fps_t0 = b;
        if (b - fps_t0 >= 1000) { G.fps_x10 = (uint32_t)((uint64_t)fps_n * 10000u / (b - fps_t0)); fps_n = 0; fps_t0 = b; }
        if (pend_stop) return;
    }
    hd_audio(0);
}
static void hd_captura(void)
{
    uint64_t a = timer_get_uptime_ms();
    uint32_t W = fb_get_width(), H = fb_get_height(), d = opt_div;
    const volatile uint32_t *fbp = fb_get_buffer();
    if (!fb_is_active() || !fbp || (W / d & ~1u) != ow || (H / d & ~1u) != oh) { nskip++; return; }   /* cambio de resolucion */
    if (hc_w - __atomic_load_n(&hc_c, __ATOMIC_ACQUIRE) >= HC_N) { nskip++; return; }   /* el codificador no da abasto: esta se pierde */
    struct hc_ranura *x = &hc[hc_w % HC_N];
    if (d > 1) scrcap_box((const uint32_t *)fbp, W, ow, oh, d, x->px);
    else { struct hc_copia c = { (const uint32_t *)fbp, W, x->px }; smp_parallel(hc_copia_parte, &c); }
    x->ms = a; x->forzar = hc_w == 0 || a - hc_clave_ms >= HD_CLAVE_MS;
    if (x->forzar) hc_clave_ms = a;
    __atomic_store_n(&hc_w, hc_w + 1u, __ATOMIC_RELEASE);
}
static int hd_guarda(char *used, uint32_t max)
{
    if (hc_on) {                                                  /* SOMA_886_GRABAR_60: lo que quede por codificar y escribir */
        uint64_t lim = timer_get_uptime_ms() + 3000;
        while (hc_r != hc_w && timer_get_uptime_ms() < lim) thread_sleep(1);
        pend_stop = 0; hd_recoge(); pend_stop = 0;
        hc_termina();
    }
    uint64_t fin = timer_get_uptime_ms();
    if (nvf < 1) { hd_libera(1); return -61; }
    if (rec_mode & SC_AUDIO) { a_on = 1; a_pad((fin - t0) * (ARATE / 1000u)); }
    a_on = 0; for (int i = 0; i < 200 && tap_in; i++) thread_sleep(2);
    hd_audio(1);
    if (hd_aac) {                                                 /* SOMA_625_AAC: lo que queda, y la trama que saca lo retenido */
        if (hd_an) { while (hd_an < AAC_TRAMA) hd_abuf[hd_an++] = 0; hd_aac_trama(); }
        for (uint32_t i = 0; i < AAC_TRAMA; i++) hd_abuf[i] = 0;
        hd_aac_trama();
    }
    int rc = mp4w_cierra(&hm, (uint32_t)(fin - hd_ult_ms));
    if (rc == 0) rc = hs_vuelca();
    if (rc != 0) { hd_libera(1); return -28; }
    char nm[BIGFS_PATH_MAX + 1]; cpy(nm, sizeof nm, hs.ruta);
    if (used) { uint32_t q = 0; ap_s(used, max, &q, nm); }
    remember(nm);
    hd_libera(0);
    return 0;
}

static int start_now(uint32_t mode)
{
    if (rec_on || saving) return -16;
    if (!(mode & (SC_VIDEO | SC_AUDIO))) return -22;
    if (!bigfs_sys(&(int){0}) && !((mode & SC_VIDEO) && opt_hd && acceso_usuario())) { return -19; }   /* SOMA_616: en HD basta Mi unidad */
    v_free(); a_free(); a_full = 0; a_on = 0; G.frames = 0;
    rec_fps = opt_fps;                                           /* SOMA_886_GRABAR_60: con una partida en marcha, 60 (cada cuadro del juego) */
    if (fb_juego_activo() && rec_fps < 60 && opt_hd) rec_fps = 60;
    if ((mode & SC_VIDEO) && opt_hd) {                       /* SOMA_616_GRABACION_HD */
        if ((mode & SC_AUDIO) && !audio_sys_available()) { mode &= ~SC_AUDIO; setmsg("No hay salida de audio: se graba solo la imagen"); }
        int r = hd_empieza(mode); if (r < 0) return r;
    } else if (mode & SC_VIDEO) { int r = rec_alloc(); if (r < 0) return r; }
    if (mode & SC_AUDIO) {
        if (!audio_sys_available()) {
            if (!(mode & SC_VIDEO)) return -19 - 1000 + 1;                    /* -1018: sin salida de audio */
            mode &= ~SC_AUDIO; setmsg("No hay salida de audio: se graba solo la imagen");
        }
    }
    rec_mode = mode; scrcap_rs_reset(&rs, 0); rs.rate = 0;
    level_peak = 0; tap_calls = 0; enc_sum = enc_cnt = 0; fps_t0 = 0; fps_n = 0; G.fps_x10 = 0;
    t0 = timer_get_uptime_ms(); next_frame = t0;
    ult_volcado = 0; ult_captura = 0;
    if (mode & SC_AUDIO) a_on = 1;
    if (mode & SC_VIDEO) rec_on = 1; else rec_on = 2;                        /* 2 = solo audio */
    return 0;
}

struct vsrc { int dummy; };
static uint32_t gv_cb(void *u, uint32_t i, uint8_t *dst, uint32_t cap)
{
    (void)u; uint32_t l = vf_len[i]; if (l > cap) return 0;
    mcopy(dst, vch[vf_off[i] / VCH_BYTES] + vf_off[i] % VCH_BYTES, l);
    return l;
}
static uint32_t ga_cb(void *u, uint64_t off, void *dst, uint32_t n)
{
    (void)u; uint64_t total = apos * 2u; if (off >= total) return 0;
    if (n > total - off) n = (uint32_t)(total - off);
    uint8_t *d = (uint8_t *)dst; uint32_t k = 0;
    while (k < n) {
        uint64_t o = off + k, c = o / (ACH_SAMP * 2u); uint32_t in = (uint32_t)(o % (ACH_SAMP * 2u)), m = ACH_SAMP * 2u - in;
        if (m > n - k) m = n - k;
        if (!ach[c]) break;
        mcopy(d + k, (const uint8_t *)ach[c] + in, m); k += m;
    }
    return k;
}

static int save_all(const char *path, char *used, uint32_t max)
{
    int rc = 0; int e = 0; struct bigfs *fs = bigfs_sys(&e);
    uint64_t stop_ms = timer_get_uptime_ms() - t0;
    if (rec_mode & SC_AUDIO) { a_on = 1; a_pad(stop_ms * (ARATE / 1000u)); }
    a_on = 0; for (int i = 0; i < 200 && tap_in; i++) thread_sleep(2);
    int usu = (!path || !*path) && acceso_usuario();               /* SOMA_363_ACCESO: videos y audio, a /usuario/Videos y /usuario/Audio */
    if (!fs && !usu) return -19;
    char name[BIGFS_PATH_MAX + 1]; uint32_t p = 0; struct bsink bs = { fs, 0 };
    struct acc_sec as; char dir[64];
    if (rec_mode & SC_VIDEO) {
        uint32_t n = nvf; if (n < 2) return -61;
        uint32_t first = vf_ms[0], last = vf_ms[n - 1], span = last > first ? last - first : 1u;
        uint32_t upf = (uint32_t)((uint64_t)span * 1000u / (n - 1u)); if (upf < 1000u) upf = 1000u;
        uint32_t maxf = 0; for (uint32_t i = 0; i < n; i++) if (vf_len[i] > maxf) maxf = vf_len[i];
        uint64_t dur_ms = (uint64_t)span + upf / 1000u, ab = 0;
        if (rec_mode & SC_AUDIO) { ab = apos * 2u; uint64_t want = (dur_ms + 50u) * (ARATE / 1000u) * 2u; if (ab > want) ab = want; ab &= ~1ull; }
        struct avi_wr_src src = { .w = ow, .h = oh, .nframes = n, .usec_per_frame = upf, .lens = vf_len, .has_audio = ab >= 2, .arate = ARATE,
                                  .audio_bytes = ab, .get_video = gv_cb, .get_audio = ga_cb, .u = 0 };
        uint32_t tcap = maxf + 65536u + 64u;
        uint8_t *tmp = (uint8_t *)kmalloc(tcap), *idx = (uint8_t *)kmalloc(16u * (2u * n + 2u));
        if (!tmp || !idx) { if (tmp) { kfree(tmp); } if (idx) { kfree(idx); } return -12; }
        if (usu) {
            acceso_carpeta(ACC_VIDEOS, dir, sizeof dir);
            if (acceso_libre(dir, "pantalla_", ".avi", name, sizeof name) != 0 || acceso_sec_abre(&as, name) != 0) rc = -28;
            else { rc = avi_write(&src, acceso_sec_pon, &as, tmp, tcap, idx); if (acceso_sec_fin(&as, rc == 0) != 0) rc = rc == 0 || rc == AVI_WR_E_SINK ? -28 : -5; }
            kfree(tmp); kfree(idx);
            if (rc == 0) { if (used) { uint32_t q = 0; ap_s(used, max, &q, name); } remember(name); }
            return rc;
        }
        if (path && *path) ap_s(name, sizeof name, &p, path);
        else { ensure_dir(fs, "/capturas"); next_name(fs, "/capturas", (rec_mode & SC_AUDIO) ? "pantalla_" : "pantalla_", ".avi", name, sizeof name); }
        rc = bigfs_create(fs, name, &bs.ino);
        if (rc >= 0) {
            rc = avi_write(&src, sink_cb, &bs, tmp, tcap, idx);
            if (rc != 0) { bigfs_unlink(fs, name); rc = rc == AVI_WR_E_SINK ? -28 : -5; }
        }
        kfree(tmp); kfree(idx);
    } else {
        uint64_t bytes = apos * 2u;
        if (bytes < (uint64_t)ARATE / 5u * 2u) return -61;                       /* menos de 0,2 s */
        if (usu) {
            acceso_carpeta(ACC_AUDIO, dir, sizeof dir);
            if (acceso_libre(dir, "audio_", ".wav", name, sizeof name) != 0 || acceso_sec_abre(&as, name) != 0) return -28;
            uint8_t hdr[44]; wav_make_header(hdr, 1, ARATE, (uint32_t)bytes);
            rc = acceso_sec_pon(&as, 0, hdr, 44) ? -28 : 0;
            uint8_t *buf = (uint8_t *)kmalloc(65536u); if (!buf) rc = -12;
            for (uint64_t off = 0; rc >= 0 && off < bytes; ) {
                uint32_t k = ga_cb(0, off, buf, 65536u); if (!k) { rc = -5; break; }
                if (acceso_sec_pon(&as, 44u + off, buf, k)) { rc = -28; break; }
                off += k;
            }
            if (buf) kfree(buf);
            if (acceso_sec_fin(&as, rc == 0) != 0 && rc == 0) rc = -28;
            if (rc == 0) { if (used) { uint32_t q = 0; ap_s(used, max, &q, name); } remember(name); }
            return rc;
        }
        if (path && *path) ap_s(name, sizeof name, &p, path);
        else { ensure_dir(fs, "/capturas"); next_name(fs, "/capturas", "audio_", ".wav", name, sizeof name); }
        rc = bigfs_create(fs, name, &bs.ino);
        if (rc >= 0) {
            uint8_t hdr[44]; wav_make_header(hdr, 1, ARATE, (uint32_t)bytes);
            if (bigfs_write(fs, bs.ino, 0, hdr, 44) != 44) rc = -28;
            uint8_t *buf = (uint8_t *)kmalloc(65536u); if (!buf) rc = -12;
            for (uint64_t off = 0; rc >= 0 && off < bytes; ) {
                uint32_t k = ga_cb(0, off, buf, 65536u); if (!k) { rc = -5; break; }
                if (bigfs_write(fs, bs.ino, 44u + off, buf, k) != (int64_t)k) { rc = -28; break; }
                off += k;
            }
            if (buf) kfree(buf);
            if (rc < 0) bigfs_unlink(fs, name); else rc = 0;
        }
    }
    if (rc == 0) { if (used) { uint32_t q = 0; ap_s(used, max, &q, name); } remember(name); }
    return rc;
}

int scrcap_discard(void)
{
    rec_on = 0; a_on = 0; for (int i = 0; i < 200 && tap_in; i++) thread_sleep(2);
    if (hd_on) hd_libera(1);                                     /* SOMA_616_GRABACION_HD */
    v_free(); a_free(); G.frames = 0;
    return 0;
}

int scrcap_stop(const char *path, char *used, uint32_t max)
{
    if (!rec_on) return -61;
    if (saving) return -16;
    saving = 1; rec_on = 0;
    int rc = hd_on ? hd_guarda(used, max) : save_all(path, used, max);   /* SOMA_616_GRABACION_HD */
    saving = 0;
    if (rc != -12 && rc != -28) scrcap_discard();                             /* si falta sitio se conserva lo grabado para reintentar */
    return rc;
}

/* ---- estado para la interfaz ---- */
void scrcap_info_get(struct scrcap_info *o)
{
    uint64_t now = timer_get_uptime_ms();
    G.state = saving ? SC_SAVING : rec_on ? SC_REC : (pend_start || pend_shot) ? SC_WAIT : SC_IDLE;
    G.mode = rec_on || saving ? rec_mode : 0;
    G.wait_ms = (pend_start && pend_start_at > now) ? (uint32_t)(pend_start_at - now) : (pend_shot && pend_shot_at > now) ? (uint32_t)(pend_shot_at - now) : 0;
    G.rec_ms = (rec_on || saving) ? (uint32_t)(now - t0) : 0;
    G.w = ow; G.h = oh; G.fps = (rec_on || saving) ? rec_fps : opt_fps;   /* SOMA_886 */ G.div = opt_div; G.frames = nvf; G.dup = ndup; G.skipped = nskip;
    G.enc_ms = enc_cnt ? enc_sum / enc_cnt : 0; G.bytes = vbytes + apos * 2u; G.audio_ms = (uint32_t)(apos / (ARATE / 1000u));
    G.level = level_peak; level_peak = level_peak > 600 ? level_peak - level_peak / 8 : 0;
    G.audio_calls = tap_calls; G.audio_rate = tap_rate; G.busy_shot = busy_shot;
    *o = G;
}
int scrcap_formato_hd(void) { return opt_hd; }
int scrcap_estado(uint32_t *rec_ms)                            /* SOMA_614_CAPTURA_BARRA: para la barra (cada fotograma) */
{
    uint64_t now = timer_get_uptime_ms();
    if (rec_ms) *rec_ms = (rec_on || saving) ? (uint32_t)(now - t0) : 0;
    return saving ? SC_SAVING : rec_on ? SC_REC : (pend_start || pend_shot) ? SC_WAIT : SC_IDLE;
}
void scrcap_set_options(uint32_t fps, uint32_t div)
{
    if (rec_on || saving) return;
    if (fps >= 1 && fps <= 60) opt_fps = fps;                   /* SOMA_886_GRABAR_60: hasta 60 (antes 30) */
    if (div >= 1 && div <= 4) opt_div = div;
}

/* ---- peticiones asincronas y hilo ---- */
static struct despertador sc_desp;                             /* SOMA_564_CAPTURA_AVISADA */
int scrcap_shot_async(const char *path, uint32_t delay_ms)
{
    if (!perm_ok(PR_PANTALLA)) return PERM_DENEGADO;                 /* SOMA_604_PERMISOS */
    if (!started) return -19;
    if (pend_shot || busy_shot) return -16;
    pend_path[0] = 0; if (path) cpy(pend_path, sizeof pend_path, path);
    pend_shot_at = timer_get_uptime_ms() + delay_ms; pend_shot = 1;
    despertador_avisa(&sc_desp);                                 /* SOMA_564_CAPTURA_AVISADA */
    return 0;
}
int scrcap_start(uint32_t mode, uint32_t delay_ms)
{
    if (!perm_ok(PR_PANTALLA)) return PERM_DENEGADO;                 /* SOMA_604_PERMISOS */
    if (!started) return -19;
    if (rec_on || saving || pend_start) return -16;
    if (!delay_ms) { int r = start_now(mode); despertador_avisa(&sc_desp); return r; }   /* SOMA_564_CAPTURA_AVISADA */
    pend_start_mode = mode; pend_start_at = timer_get_uptime_ms() + delay_ms; pend_start = 1;
    despertador_avisa(&sc_desp);
    return 0;
}
int scrcap_stop_async(void) { if (pend_start) { pend_start = 0; despertador_avisa(&sc_desp); return 0; } if (!rec_on) return -61; pend_stop = 1; despertador_avisa(&sc_desp); return 0; }   /* SOMA_564 */
void scrcap_hotkey(int ctrl) { if (ctrl) hk_toggle = 1; else hk_shot = 1; despertador_avisa(&sc_desp); }   /* SOMA_564_CAPTURA_AVISADA */

static void report(const char *what, int r, const char *name)
{
    char m[112]; uint32_t p = 0;
    if (r == 0) { ap_s(m, sizeof m, &p, what); ap_s(m, sizeof m, &p, " guardado en "); ap_s(m, sizeof m, &p, name); }
    else { ap_s(m, sizeof m, &p, "No se pudo guardar: "); ap_s(m, sizeof m, &p, r <= -1000 ? (r == -1019 ? "no hay pantalla grafica" : "no hay salida de audio") : errtxt(r)); }
    setmsg(m); clip_toast(m);
    gui_despierta();                                             /* SOMA_614_CAPTURA_BARRA: la camara de la barra cambia */
}

static void daemon_main(void *arg)
{
    (void)arg;
    for (;;) {
        uint64_t now = timer_get_uptime_ms();
        if (hk_shot) { hk_shot = 0; if (!pend_shot) { pend_path[0] = 0; pend_shot_at = now; pend_shot = 1; } }
        if (hk_toggle) {
            hk_toggle = 0;
            if (rec_on) pend_stop = 1;
            else { int r = start_now(SC_VIDEO | SC_AUDIO); gui_despierta(); if (r == 0) clip_toast("Grabando pantalla y audio: Control+ImprPant para parar"); else report("Video", r, ""); }
        }
        if (pend_shot && now >= pend_shot_at) {
            char name[96]; name[0] = 0; char pth[96]; cpy(pth, sizeof pth, pend_path);
            pend_shot = 0;
            int r = scrcap_shot(pth[0] ? pth : 0, name, sizeof name);
            report("Imagen", r, name);
        }
        if (pend_start && now >= pend_start_at) {
            pend_start = 0; int r = start_now(pend_start_mode);
            if (r == 0) { setmsg("Grabando..."); gui_despierta(); } else report("Captura", r, "");   /* SOMA_614_CAPTURA_BARRA */
        }
        if (pend_stop) {
            pend_stop = 0; char name[96]; name[0] = 0;
            setmsg("Guardando..."); gui_despierta(); int r = scrcap_stop(0, name, sizeof name);
            report((rec_mode & SC_VIDEO) ? "Video" : "Audio", r, name);
        }
        if (rec_on == 1 && (rec_mode & SC_VIDEO)) (void)fb_plano_cede(1000);   /* SOMA_1617: grabando, tambien */
        if (rec_on == 1 && hd_on && hc_on) {
            /* SOMA_886_GRABAR_60: con la tuberia. Con una partida en marcha (fb_juego_activo) se captura justo despues de cada volcado
             * (el que trae el cuadro nuevo del juego), hasta rec_fps por segundo: cada cuadro del juego una vez, sin repetidos ni
             * saltos por ir con otro reloj. Sin partida, con el reloj, como antes */
            hd_recoge();
            uint32_t periodo = 1000u / rec_fps;
            uint64_t v = fb_volcados(), t = timer_get_uptime_ms();
            if (fb_juego_activo()) {
                if (v != ult_volcado && t + 1 >= ult_captura + periodo) { ult_volcado = v; ult_captura = t; hd_captura(); }
                thread_sleep(1);
            } else {
                if (t >= next_frame) { hd_captura(); next_frame += periodo; if (next_frame + periodo < t) next_frame = t; }
                uint64_t w = next_frame > timer_get_uptime_ms() ? next_frame - timer_get_uptime_ms() : 0;
                thread_sleep(w > 5 ? 5 : (uint32_t)(w ? w : 1));
            }
        } else if (rec_on == 1) {
            if (now >= next_frame) {
                if (hd_on) hd_trama(); else grab_frame();          /* SOMA_616_GRABACION_HD */
                uint32_t period = 1000u / rec_fps; uint64_t after = timer_get_uptime_ms();
                next_frame += period; if (next_frame + period < after) next_frame = after;
            }
            uint64_t w = next_frame > timer_get_uptime_ms() ? next_frame - timer_get_uptime_ms() : 0;
            thread_sleep(w > 10 ? 10 : (uint32_t)(w ? w : 1));
        } else if (rec_on == 2 && a_full) { rec_on = 2; thread_sleep(50); }
        else if (rec_on) thread_sleep(30);
        else {   /* SOMA_564_CAPTURA_AVISADA: sin grabar miraba cada 50 ms (SOMA_522); ahora duerme hasta que le piden algo (las
                  * funciones de arriba le avisan) o hasta la hora de una captura con retardo; como mucho 1 s */
            uint64_t t = timer_get_uptime_ms(), lim = t + 1000u;
            if (pend_shot && pend_shot_at < lim) lim = pend_shot_at;
            if (pend_start && pend_start_at < lim) lim = pend_start_at;
            despertador_espera(&sc_desp, lim > t ? (uint32_t)(lim - t) : 1u);
        }
        if (quit_req) break;
    }
}

void scrcap_init(void)
{
    if (started) return;
#ifdef __x86_64__
    if (bootinfo_disabled("scrcap")) return;
#endif
    if (thread_create("scrcapd", daemon_main, 0)) { started = 1; audio_sys_set_tap(tap); }
}

/* ---- orden de shell ---- */
static void status_text(char *o, uint32_t max, uint32_t *p)
{
    struct scrcap_info i; scrcap_info_get(&i);
    ap_s(o, max, p, "captura: ");
    ap_s(o, max, p, !started ? "NO ACTIVA (soma.scrcap=off o sin hilo)" : i.state == SC_REC ? "grabando" : i.state == SC_SAVING ? "guardando" : i.state == SC_WAIT ? "cuenta atras" : "lista");
    if (i.state == SC_REC || i.state == SC_SAVING) {
        ap_s(o, max, p, " ("); ap_s(o, max, p, (i.mode & SC_VIDEO) ? "video" : ""); ap_s(o, max, p, (i.mode & SC_VIDEO) && (i.mode & SC_AUDIO) ? " + " : ""); ap_s(o, max, p, (i.mode & SC_AUDIO) ? "audio interno" : ""); ap_s(o, max, p, ")");
        ap_s(o, max, p, ", "); ap_d(o, max, p, i.rec_ms / 1000u); ap_s(o, max, p, " s");
    }
    ap_s(o, max, p, "\n  ajustes: "); ap_d(o, max, p, i.fps); ap_s(o, max, p, " tramas/s, escala 1/"); ap_d(o, max, p, i.div);
    ap_s(o, max, p, opt_hd ? ", formato H.264 (MP4; MOV con sonido)" : ", formato AVI (MJPG)");   /* SOMA_616_GRABACION_HD */
    ap_s(o, max, p, "\n  video: "); ap_d(o, max, p, i.w); ap_s(o, max, p, "x"); ap_d(o, max, p, i.h); ap_s(o, max, p, ", tramas "); ap_d(o, max, p, i.frames);
    ap_s(o, max, p, " (repetidas "); ap_d(o, max, p, i.dup); ap_s(o, max, p, ", perdidas "); ap_d(o, max, p, i.skipped); ap_s(o, max, p, "), ritmo "); ap_d(o, max, p, i.fps_x10 / 10u); ap_s(o, max, p, ","); ap_d(o, max, p, i.fps_x10 % 10u);
    ap_s(o, max, p, " /s, "); ap_d(o, max, p, i.enc_ms); ap_s(o, max, p, " ms por trama");
    if (opt_hd) { ap_s(o, max, p, hc_ult_nucleos ? ", codifica en " : ", codifica en el nucleo 0");   /* SOMA_886_GRABAR_60 */
                  if (hc_ult_nucleos) { ap_d(o, max, p, (uint64_t)hc_ult_nucleos); ap_s(o, max, p, hc_ult_nucleos == 1 ? " nucleo reservado" : " nucleos reservados"); } }
    ap_s(o, max, p, "\n  audio interno: "); ap_d(o, max, p, i.audio_ms); ap_s(o, max, p, " ms guardados, porciones "); ap_d(o, max, p, i.audio_calls); ap_s(o, max, p, ", frecuencia vista "); ap_d(o, max, p, i.audio_rate); ap_s(o, max, p, " Hz, nivel "); ap_d(o, max, p, i.level);
    ap_s(o, max, p, "\n  memoria usada: "); ap_d(o, max, p, i.bytes / 1024u); ap_s(o, max, p, " KiB");
    if (i.last[0]) { ap_s(o, max, p, "\n  ultimo archivo: "); ap_s(o, max, p, i.last); }
    if (i.msg[0]) { ap_s(o, max, p, "\n  mensaje: "); ap_s(o, max, p, i.msg); }
    ap_s(o, max, p, "\n");
}

static void wait_secs(uint32_t s)
{
    uint64_t t = timer_get_uptime_ms() + s * 1000u;
    while (timer_get_uptime_ms() < t && rec_on) thread_sleep(50);
}

int scrcap_command(const char *args, char *out, uint32_t max)
{
    const char *q = args ? args : ""; char sub[24], a1[96], a2[24]; uint32_t p = 0; out[0] = 0; sub[0] = a1[0] = a2[0] = 0;
    if (!tok(&q, sub, sizeof sub) || seq(sub, "estado") || seq(sub, "info")) { status_text(out, max, &p); goto end; }
    if (!started) { ap_s(out, max, &p, "captura: no esta activa (soma.scrcap=off o no se pudo crear el hilo)"); goto end; }
    if (seq(sub, "foto") || seq(sub, "imagen")) {
        char used[96]; used[0] = 0; tok(&q, a1, sizeof a1);
        int r = scrcap_shot(a1[0] ? a1 : 0, used, sizeof used);
        if (r == 0) { ap_s(out, max, &p, "captura: imagen guardada en "); ap_s(out, max, &p, used); }
        else { ap_s(out, max, &p, "captura: no se pudo guardar la imagen: "); ap_s(out, max, &p, r == -1019 ? "no hay pantalla grafica" : errtxt(r)); }
    } else if (seq(sub, "video") || seq(sub, "audio") || seq(sub, "av")) {
        uint32_t mode = seq(sub, "video") ? SC_VIDEO : seq(sub, "audio") ? SC_AUDIO : (SC_VIDEO | SC_AUDIO), s = 5;
        if (tok(&q, a1, sizeof a1)) s = num(a1);
        if (s < 1) s = 1;
        if (s > 120) s = 120;
        int r = start_now(mode);
        if (r != 0) { ap_s(out, max, &p, "captura: no se puede grabar: "); ap_s(out, max, &p, r == -1018 ? "no hay salida de audio" : errtxt(r)); goto end; }
        wait_secs(s);
        char used[96]; used[0] = 0; uint32_t nf = nvf, calls = tap_calls;
        r = scrcap_stop(0, used, sizeof used);
        if (r == 0) {
            ap_s(out, max, &p, "captura: guardado en "); ap_s(out, max, &p, used);
            if (mode & SC_VIDEO) { ap_s(out, max, &p, " ("); ap_d(out, max, &p, nf); ap_s(out, max, &p, " tramas)"); }
            if ((mode & SC_AUDIO)) { ap_s(out, max, &p, calls ? "" : " (SIN SONIDO: nada se reprodujo mientras grababa)"); }
        } else { ap_s(out, max, &p, "captura: no se pudo guardar: "); ap_s(out, max, &p, errtxt(r)); }
        ap_s(out, max, &p, "\n"); status_text(out, max, &p);
    } else if (seq(sub, "iniciar")) {
        tok(&q, a1, sizeof a1);
        uint32_t mode = seq(a1, "video") ? SC_VIDEO : seq(a1, "audio") ? SC_AUDIO : (seq(a1, "av") || !a1[0]) ? (SC_VIDEO | SC_AUDIO) : 0;
        if (!mode) { ap_s(out, max, &p, "uso: captura iniciar video|audio|av"); goto end; }
        int r = scrcap_start(mode, 0);
        if (r == 0) ap_s(out, max, &p, "captura: grabando. Para y guarda con: captura parar");
        else { ap_s(out, max, &p, "captura: no se puede grabar: "); ap_s(out, max, &p, r == -1018 ? "no hay salida de audio" : errtxt(r)); }
    } else if (seq(sub, "parar")) {
        char used[96]; used[0] = 0; int r = scrcap_stop(0, used, sizeof used);
        if (r == 0) { ap_s(out, max, &p, "captura: guardado en "); ap_s(out, max, &p, used); }
        else { ap_s(out, max, &p, "captura: "); ap_s(out, max, &p, r == -61 ? "no hay ninguna grabacion en marcha o es demasiado corta" : errtxt(r)); }
    } else if (seq(sub, "descartar")) { scrcap_discard(); ap_s(out, max, &p, "captura: grabacion descartada"); }
    else if (seq(sub, "fps") || seq(sub, "escala")) {
        tok(&q, a1, sizeof a1); uint32_t v = num(a1);
        if (rec_on) ap_s(out, max, &p, "captura: para la grabacion antes de cambiar ajustes");
        else if (seq(sub, "fps")) { if (v < 1 || v > 60) ap_s(out, max, &p, "uso: captura fps 1..60 (con una partida en marcha se graba a 60)"); else { scrcap_set_options(v, opt_div); ap_s(out, max, &p, "captura: tramas por segundo cambiado"); } }
        else { if (v < 1 || v > 4) ap_s(out, max, &p, "uso: captura escala 1..4 (1 = tamano completo, 2 = mitad...)"); else { scrcap_set_options(opt_fps, v); ap_s(out, max, &p, "captura: escala cambiada"); } }
    } else if (seq(sub, "formato")) {                                     /* SOMA_616_GRABACION_HD */
        tok(&q, a1, sizeof a1);
        if (rec_on) ap_s(out, max, &p, "captura: para la grabacion antes de cambiar el formato");
        else if (seq(a1, "hd") || seq(a1, "mp4") || seq(a1, "h264")) { opt_hd = 1; ap_s(out, max, &p, "captura: los videos se guardan en H.264 (MP4, o MOV si llevan sonido)"); }
        else if (seq(a1, "avi") || seq(a1, "mjpg")) { opt_hd = 0; ap_s(out, max, &p, "captura: los videos se guardan en AVI (MJPG, como antes)"); }
        else ap_s(out, max, &p, "uso: captura formato hd|avi");
    } else if (seq(sub, "abrir")) {
        extern void gui_open_capture(void); gui_open_capture(); ap_s(out, max, &p, "Captura abierta.");
    } else ap_s(out, max, &p, "uso: captura estado|foto [ruta]|video [seg]|audio [seg]|av [seg]|iniciar video|audio|av|parar|descartar|fps N|escala N|formato hd|avi|abrir");
end:
    kprint(out); kprint("\n");
    return 1;
}
