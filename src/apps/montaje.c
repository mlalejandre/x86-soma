/* SOMA_622_MONTAJE_DECOD: el editor de video (Montaje).
 * Este parche pone la base: cualquier archivo de video de Mi unidad, del almacen BIGFS o del sistema puede ser la fuente del
 * decodificador aislado (vplay, ring 3) en su modo "fotogramas" (vp_abi.h, vpf_*), y la orden "montaje" para probarlo:
 *   montaje fotogramas <ruta> [desde_ms] [cuantos] [ancho]   decodifica y dice el instante, el tamano y una suma de cada fotograma
 *   montaje qemu <nombre>                                    pruebas: copia el archivo opt/soma/montaje de QEMU a /montaje/<nombre> (BIGFS)
 * SOMA_623_MONTAJE_PROYECTO: el proyecto en curso (montaje_core.c) se edita con ordenes y se exporta a MP4 (H.264, codificador propio)
 * en un hilo aparte: montaje nuevo|anade|lista|corta|recorta|quita|mueve|transicion|titulo|formato|guarda|abre|exporta|estado|cancela */
#include <stdint.h>
#include <stddef.h>
#include "montaje.h"
#include "montaje_core.h"   /* SOMA_623_MONTAJE_PROYECTO */
#include "montaje_sonido.h" /* SOMA_626_MONTAJE_SONIDO */
#include "montaje_ia.h"     /* SOMA_629_MONTAJE_IA */
#include "aac_enc.h"
#include "mp4_wr.h"
#include "acceso.h"
#include "web_img.h"
#include "gui.h"
#include "fb.h"
#include "sysicon.h"
#include "mem.h"
#include "thread.h"
#include "console.h"
#include "bigfs.h"
#include "bigfs_glue.h"
#include "unidades.h"
#include "fs.h"
#include "micrec.h"           /* SOMA_630_MONTAJE_ACABADO: la voz en off */
#include "../lang/soma_str.h"
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#include "idt.h"
#include "smp.h"            /* SOMA_870_MONTAJE_NUCLEOS */
#endif

static int pre(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static const char *salta(const char *s) { while (*s == ' ') s++; return s; }
static const char *palabra(const char *s, char *d, uint32_t cap)
{
    uint32_t n = 0; s = salta(s);
    while (*s && *s != ' ' && n + 1 < cap) d[n++] = *s++;
    d[n] = 0; return salta(s);
}
static uint32_t num(const char **s, uint32_t def)
{
    const char *p = salta(*s); if (*p < '0' || *p > '9') return def;
    uint32_t v = 0; while (*p >= '0' && *p <= '9') v = v * 10u + (uint32_t)(*p++ - '0');
    *s = p; return v;
}

#ifdef MONTAJE_VIDEO
/* ---- un archivo como fuente del decodificador: /usuario (exFAT), BIGFS o el sistema (RamFS, entero en memoria) */
struct mfu { int tipo; struct unid_fd fd; struct bigfs *fs; uint32_t ino; char *ram; uint32_t ram_n; uint64_t tam; };
static int64_t mfu_lee(void *ctx, uint64_t off, uint8_t *buf, uint32_t max, uint64_t *total, char *err, uint32_t emax)
{
    struct mfu *f = (struct mfu *)ctx;
    *total = f->tam;
    if (off >= f->tam) return 0;
    if (max > f->tam - off) max = (uint32_t)(f->tam - off);
    int64_t r;
    if (f->tipo == 1) r = unid_pread(&f->fd, off, buf, max);
    else if (f->tipo == 2) { for (uint32_t i = 0; i < max; i++) buf[i] = (uint8_t)f->ram[off + i]; r = max; }
    else r = bigfs_read(f->fs, f->ino, off, buf, max);
    if (r < 0) { uint32_t p = 0; if (emax) err[0] = 0; soma_str_put(err, emax, &p, "No se puede leer el archivo"); return -1; }
    return r;
}
static void mfu_suelta(void *ctx)
{
    struct mfu *f = (struct mfu *)ctx;
    if (f->ram) kfree(f->ram);
    kfree(f);
}
int montaje_fuente(const char *ruta, struct vps_source *src, uint64_t *tam, char *err, uint32_t emax)
{
    uint32_t p = 0; if (emax) err[0] = 0;
    struct mfu *f = (struct mfu *)kmalloc(sizeof *f);
    if (!f) { soma_str_put(err, emax, &p, "Sin memoria"); return 0; }
    __builtin_memset(f, 0, sizeof *f);
    const char *resto;
    if (unid_ruta(ruta, &resto) >= 0) {
        if (unid_abrir(ruta, &f->fd) != 0) { kfree(f); soma_str_put(err, emax, &p, "No se encuentra el archivo"); return 0; }
        int64_t t = unid_fd_tam(&f->fd);
        if (t <= 0) { kfree(f); soma_str_put(err, emax, &p, "Archivo vac\303\255o"); return 0; }
        f->tipo = 1; f->tam = (uint64_t)t;
    } else {
        int e = 0; f->fs = bigfs_sys(&e);
        struct bigfs_stat st;
        if (f->fs && bigfs_lookup(f->fs, ruta, &f->ino) == (int)BIGFS_T_FILE && bigfs_stat(f->fs, f->ino, &st) >= 0) { f->tipo = 0; f->tam = st.size; }
        else {
            extern int vfs_size(const char *name);
            int sz = vfs_size(ruta);
            if (sz <= 0 || (uint32_t)sz > (96u << 20)) { kfree(f); soma_str_put(err, emax, &p, sz > 0 ? "Archivo demasiado grande para leerlo del sistema" : "No se encuentra el archivo"); return 0; }
            f->ram = vfs_read_alloc(ruta, &f->ram_n);
            if (!f->ram) { kfree(f); soma_str_put(err, emax, &p, "No se puede leer el archivo"); return 0; }
            f->tipo = 2; f->tam = f->ram_n;
        }
    }
    src->fetch = mfu_lee; src->close = mfu_suelta; src->ctx = f;
    if (tam) *tam = f->tam;
    return 1;
}

/* ---- montaje fotogramas: decodifica n fotogramas desde un instante y los describe (para las pruebas y para ver si un archivo vale) */
static int fotogramas(const char *args, char *out, uint32_t max)
{
    char ruta[256]; uint32_t p = 0;
    args = palabra(args, ruta, sizeof ruta);
    uint32_t desde = num(&args, 0), cuantos = num(&args, 5), ancho = num(&args, 0);
    if (!ruta[0]) { soma_str_put(out, max, &p, "uso: montaje fotogramas <ruta> [desde_ms] [cuantos] [ancho]\n"); return 1; }
    if (cuantos > 600) cuantos = 600;
    struct vps_source src; char err[128];
    if (!montaje_fuente(ruta, &src, 0, err, sizeof err)) { soma_str_put(out, max, &p, "montaje: "); soma_str_put(out, max, &p, err); soma_str_put(out, max, &p, "\n"); return 1; }
    uint32_t cap = VP_MAX_W * VP_MAX_H;
    uint32_t *px = (uint32_t *)kmalloc((size_t)cap * 4u);
    if (!px) { if (src.close) src.close(src.ctx); soma_str_put(out, max, &p, "montaje: sin memoria\n"); return 1; }
    if (!vpf_start(0, &src, ancho, desde, err, sizeof err)) { kfree(px); soma_str_put(out, max, &p, "montaje: "); soma_str_put(out, max, &p, err); soma_str_put(out, max, &p, "\n"); return 1; }
    uint64_t t0 = timer_get_uptime_ms(), tult = t0; uint32_t n = 0, ult = 0, orden = 1; int r = 0;
    while (n < cuantos) {
        uint32_t w, h, pts;
        r = vpf_next(0, px, cap, &w, &h, &pts);
        if (r == 1) {
            uint64_t s = 0; for (uint32_t i = 0; i < w * h; i += 61) s += px[i] & 0xFFFFFFu;
            if (n && pts <= ult) orden = 0;
            ult = pts; n++; tult = timer_get_uptime_ms();
            char l[120]; uint32_t q = 0;
            soma_str_put(l, sizeof l, &q, "[MONTAJE] fotograma "); soma_str_put_dec(l, sizeof l, &q, pts); soma_str_put(l, sizeof l, &q, " ms ");
            soma_str_put_dec(l, sizeof l, &q, w); soma_str_put(l, sizeof l, &q, "x"); soma_str_put_dec(l, sizeof l, &q, h);
            soma_str_put(l, sizeof l, &q, " suma "); soma_str_put_dec(l, sizeof l, &q, s); soma_str_put(l, sizeof l, &q, "\n");
            if (n <= 12 || n == cuantos) soma_str_put(out, max, &p, l);
            continue;
        }
        if (r < 0) break;
        if (timer_get_uptime_ms() - tult > 20000u) { r = -3; break; }
        thread_sleep(2);
    }
    struct vps_info vi; vpf_get_info(0, &vi);
    uint64_t ms = timer_get_uptime_ms() - t0;
    vpf_stop(0);
    kfree(px);
    soma_str_put(out, max, &p, "[MONTAJE] ");
    soma_str_put_dec(out, max, &p, n); soma_str_put(out, max, &p, " fotogramas en "); soma_str_put_dec(out, max, &p, ms); soma_str_put(out, max, &p, " ms");
    soma_str_put(out, max, &p, orden ? ", en orden" : ", DESORDENADOS");
    soma_str_put(out, max, &p, ", duraci\303\263n "); soma_str_put_dec(out, max, &p, vi.dur_ms); soma_str_put(out, max, &p, " ms");
    if (r == -1) soma_str_put(out, max, &p, ", fin del v\303\255deo");
    if (r == -2) { soma_str_put(out, max, &p, ", error: "); soma_str_put(out, max, &p, vi.err); }
    if (r == -3) soma_str_put(out, max, &p, ", sin respuesta del decodificador");
    soma_str_put(out, max, &p, "\n");
    return r == -2 || r == -3 ? 1 : 0;
}

static int qemu(const char *args, char *out, uint32_t max)
{
    extern uint32_t fwcfg_open(const char *name);
    extern void fwcfg_read_seq(void *buf, uint32_t n);
    uint32_t p = 0; char nom[64]; palabra(args, nom, sizeof nom);
    if (!nom[0]) { soma_str_put(out, max, &p, "uso: montaje qemu <nombre>\n"); return 1; }
    char dst[96]; uint32_t q = 0; soma_str_put(dst, sizeof dst, &q, "/montaje/"); soma_str_put(dst, sizeof dst, &q, nom);
    uint32_t n = fwcfg_open("opt/soma/montaje"); int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino;
    uint8_t *b = n ? (uint8_t *)kmalloc(n) : 0;
    if (!b || !fs) { if (b) kfree(b); soma_str_put(out, max, &p, "montaje: QEMU no trae opt/soma/montaje (o no hay BIGFS)\n"); return 1; }
    fwcfg_read_seq(b, n);
    if (bigfs_lookup(fs, "/montaje", &ino) != (int)BIGFS_T_DIR) (void)bigfs_mkdir(fs, "/montaje");
    if (bigfs_lookup(fs, dst, &ino) >= 0) bigfs_unlink(fs, dst);
    int ok = bigfs_create(fs, dst, &ino) >= 0 && bigfs_write(fs, ino, 0, b, n) == (int64_t)n;
    kfree(b);
    soma_str_put(out, max, &p, ok ? "montaje: copiado " : "montaje: no se pudo copiar "); soma_str_put(out, max, &p, dst); soma_str_put(out, max, &p, "\n");
    return ok ? 0 : 1;
}

/* ==== SOMA_623_MONTAJE_PROYECTO: el proyecto en curso, sus ordenes y la exportacion ==== */
static struct mj_proy P; static int P_ok;
static volatile uint32_t P_ver = 1;                    /* SOMA_624: sube con cada cambio del proyecto (la ventana y la vista previa lo miran) */
static void hist_guarda(void);
static void proy(void) { if (!P_ok) { mj_nuevo(&P, "Mi montaje"); P_ok = 1; hist_guarda(); } }
uint32_t montaje_version(void) { return P_ver; }
/* SOMA_628_MONTAJE_PRO: deshacer y rehacer. Cada cambio guarda una copia del proyecto (los cambios seguidos en menos de 0,7 s, como
 * arrastrar un deslizador, cuentan como uno). Hasta HIST copias en un anillo */
#define HIST 48
static struct mj_proy *H_[HIST]; static uint32_t h_ini, h_n, h_pos; static uint64_t h_ult; static int h_quieto;
static void hist_guarda(void)
{
    if (h_quieto) return;
    uint64_t ahora = timer_get_uptime_ms();
    if (h_n > 1 && h_pos + 1 == h_n && ahora - h_ult < 700u) { *H_[(h_ini + h_pos) % HIST] = P; h_ult = ahora; return; }   /* el mismo gesto */
    if (h_n && h_pos + 1 < h_n) h_n = h_pos + 1;                   /* lo rehecho se pierde */
    if (h_n == HIST) { h_ini = (h_ini + 1) % HIST; h_n--; }
    uint32_t k = (h_ini + h_n) % HIST;
    if (!H_[k]) { H_[k] = (struct mj_proy *)kmalloc(sizeof(struct mj_proy)); if (!H_[k]) return; }
    *H_[k] = P; h_pos = h_n; h_n++; h_ult = ahora;
}
static void hist_aplica(void) { P = *H_[(h_ini + h_pos) % HIST]; h_quieto = 1; P_ver++; montaje_sonido_despierta(); h_quieto = 0; h_ult = 0; }
int montaje_deshacer(void) { if (!h_n || !h_pos) return 0; h_pos--; hist_aplica(); return 1; }
int montaje_rehacer(void) { if (h_pos + 1 >= h_n) return 0; h_pos++; hist_aplica(); return 1; }
void montaje_historia(int *puede_deshacer, int *puede_rehacer) { *puede_deshacer = h_n && h_pos > 0; *puede_rehacer = h_pos + 1 < h_n; }
void montaje_tocado(void) { P_ver++; montaje_sonido_despierta(); hist_guarda(); }   /* SOMA_626: el sonido mira que le falta; SOMA_628: historia */
struct mj_proy *montaje_proyecto(void) { proy(); return &P; }

static int es_foto(const char *r)
{
    uint32_t n = 0; while (r[n]) n++;
    static const char *const E[] = { ".jpg", ".jpeg", ".png", ".gif", ".bmp", ".webp", 0 };
    for (int k = 0; E[k]; k++) {
        uint32_t m = 0; while (E[k][m]) m++;
        if (n < m) continue;
        int ok = 1; for (uint32_t i = 0; i < m; i++) { char c = r[n - m + i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != E[k][i]) { ok = 0; break; } }
        if (ok) return 1;
    }
    return 0;
}
/* el archivo entero en memoria (fotos y proyectos); hasta max bytes */
static uint8_t *lee_todo(const char *ruta, uint32_t max, uint32_t *n, char *err, uint32_t emax)
{
    struct vps_source src; uint64_t tam = 0;
    if (!montaje_fuente(ruta, &src, &tam, err, emax)) return 0;
    uint8_t *b = 0; uint32_t p = 0;
    if (!tam || tam > max) { soma_str_put(err, emax, &p, tam ? "El archivo es demasiado grande" : "Archivo vac\303\255o"); }
    else if ((b = (uint8_t *)kmalloc((size_t)tam + 1)) != 0) {
        uint64_t off = 0, t2;
        while (off < tam) { int64_t r = src.fetch(src.ctx, off, b + off, (uint32_t)(tam - off > (1u << 20) ? (1u << 20) : tam - off), &t2, err, emax); if (r <= 0) break; off += (uint64_t)r; }
        if (off != tam) { kfree(b); b = 0; if (!err[0]) soma_str_put(err, emax, &p, "No se puede leer el archivo"); }
        else { b[tam] = 0; *n = (uint32_t)tam; }
    } else soma_str_put(err, emax, &p, "Sin memoria");
    src.close(src.ctx);
    return b;
}
/* duracion de un video: se abre el decodificador (instancia 1, a 64 de ancho) hasta que la sabe */
static volatile int dec2_ocupado;                      /* SOMA_624: la instancia 2 (duraciones y miniaturas), de uno en uno */
static volatile int dec2_espera;                       /* SOMA_949_MONTAJE_AGIL: alguien la quiere (las miniaturas la dejan abierta entre una y otra) */
static void dec2_toma(void)
{
    __sync_fetch_and_add(&dec2_espera, 1);
    while (__sync_lock_test_and_set(&dec2_ocupado, 1)) thread_sleep(2);
    __sync_fetch_and_sub(&dec2_espera, 1);
}
static void dec2_deja(void) { __sync_lock_release(&dec2_ocupado); }
static uint32_t duracion(const char *ruta, char *err, uint32_t emax)
{
    struct vps_source src;
    if (!montaje_fuente(ruta, &src, 0, err, emax)) return 0;
    dec2_toma();
    /* SOMA_640_GITHUB: los buferes de fotogramas, prestados del monton (eran 1,1 MiB fijos en la imagen del nucleo) */
    uint32_t *px = (uint32_t *)kmalloc(64u * VP_MAX_H * 4u);
    if (!px) { dec2_deja(); uint32_t p = 0; soma_str_put(err, emax, &p, "Sin memoria"); return 0; }
    if (!vpf_start(2, &src, 64, 0, err, emax)) { kfree(px); dec2_deja(); return 0; }
    uint32_t d = 0; uint64_t t0 = timer_get_uptime_ms();
    while (timer_get_uptime_ms() - t0 < 15000u) {
        struct vps_info vi; vpf_get_info(2, &vi);
        if (vi.dur_ms) { d = vi.dur_ms; break; }
        uint32_t w, h, pts; int r = vpf_next(2, px, 64 * VP_MAX_H, &w, &h, &pts);
        if (r < 0 && r != -1) { vpf_get_info(2, &vi); uint32_t p = 0; soma_str_put(err, emax, &p, vi.err[0] ? vi.err : "No se puede abrir el v\303\255deo"); break; }
        thread_sleep(5);
    }
    vpf_stop(2); dec2_deja(); kfree(px);
    if (!d && !err[0]) { uint32_t p = 0; soma_str_put(err, emax, &p, "No se sabe cu\303\241nto dura el v\303\255deo"); }
    return d;
}

/* ---- SOMA_629_MONTAJE_IA: la nota de los fotogramas de un video (uno cada paso_ms, hasta max_ms) y la de una foto */
#include "montaje_ia_core.h"
int montaje_nota_video(const char *ruta, uint32_t paso_ms, uint32_t max_ms, uint16_t *nota, uint32_t max, uint32_t *nn, uint32_t *dur, volatile int *cancela)
{
    struct vps_source src; char err[128]; *nn = 0; *dur = 0;
    if (!montaje_fuente(ruta, &src, 0, err, sizeof err)) return -1;
    dec2_toma();
    uint32_t *px = (uint32_t *)kmalloc(96u * VP_MAX_H * 4u * 2u), *prev = px ? px + 96u * VP_MAX_H : 0;   /* SOMA_640_GITHUB: del monton */
    if (!px) { dec2_deja(); return -1; }
    if (!vpf_start(2, &src, 96, 0, err, sizeof err)) { kfree(px); dec2_deja(); return -1; }
    int hay_prev = 0; uint32_t pw = 0, ph = 0;
    uint32_t sig = 0; uint64_t t0 = timer_get_uptime_ms(), ult = t0; int r = 0;
    for (;;) {
        if (cancela && *cancela) { r = -1; break; }
        uint32_t w, h, pts; int q = vpf_next(2, px, 96 * VP_MAX_H, &w, &h, &pts);
        if (q == 1) {
            ult = timer_get_uptime_ms();
            if (pts >= sig) {
                struct mj_ia_nota n; mj_ia_puntua(px, hay_prev && pw == w && ph == h ? prev : 0, w, h, &n);
                if (*nn < max) nota[(*nn)++] = (uint16_t)n.total;
                for (uint32_t i = 0; i < w * h; i++) prev[i] = px[i];
                hay_prev = 1; pw = w; ph = h; sig = pts - pts % paso_ms + paso_ms;
            }
            if (pts >= max_ms || *nn >= max) break;
            continue;
        }
        if (q == -1) break;
        if (q < 0) { r = -1; break; }
        if (timer_get_uptime_ms() - ult > 15000u) { r = -1; break; }
        thread_sleep(2);
    }
    struct vps_info vi; vpf_get_info(2, &vi); *dur = vi.dur_ms;
    vpf_stop(2); dec2_deja(); kfree(px);
    (void)t0;
    return r;
}
int montaje_nota_foto(const char *ruta, uint16_t *nota)
{
    uint32_t n = 0; char e[96]; uint8_t *d = lee_todo(ruta, 48u << 20, &n, e, sizeof e);
    *nota = 0;
    if (!d) return -1;
    struct wimg im; int r = wi_decode_fit(d, n, &im, 96, 96);
    kfree(d);
    if (r != 0 || !im.px) { wi_free(&im); return -1; }
    struct mj_ia_nota nt; mj_ia_puntua(im.px, 0, (uint32_t)im.w, (uint32_t)im.h, &nt);
    nt.mov = 700; nt.total = (nt.expo * 35u + nt.contraste * 20u + nt.nitidez * 30u + nt.mov * 15u) / 100u;
    if (nt.expo < 200) nt.total = nt.total * nt.expo / 200u;
    *nota = (uint16_t)nt.total;
    wi_free(&im);
    return 0;
}

/* ---- exportar: hilo aparte; un fotograma tras otro: lo que hay en ese instante (mj_momento), las imagenes de los clips, la
 * composicion, el titulo y el codificador H.264; al MP4 por trozos (bufer de 1 MiB) */
enum { EX_NADA = 0, EX_EN_CURSO, EX_HECHO, EX_ERROR, EX_CANCELADO };
static struct { volatile int estado, cancela, fase; volatile uint32_t hechos, total; char ruta[192]; char err[128]; uint64_t t0, t1; } X;
#define EX_BUF (1u << 20)
static struct { int usu; struct bigfs *fs; uint32_t ino; uint8_t *buf; uint32_t n; uint64_t base; int err; struct acc_sec sec; } ES;
static int es_vuelca(void)
{
    if (ES.err) return -1;
    if (!ES.n) return 0;
    int r = ES.usu ? unid_anadir(ES.sec.ruta, ES.buf, ES.n, 0) : (bigfs_write(ES.fs, ES.ino, ES.base, ES.buf, ES.n) == (int64_t)ES.n ? 0 : -1);
    if (r) { ES.err = 1; return -1; }
    ES.base += ES.n; ES.n = 0; return 0;
}
static int es_pon(void *u, uint64_t off, const void *b, uint32_t n)
{
    (void)u; (void)off; const uint8_t *q = (const uint8_t *)b;
    while (n) {
        if (ES.n == EX_BUF && es_vuelca()) return -1;
        uint32_t k = EX_BUF - ES.n < n ? EX_BUF - ES.n : n;
        for (uint32_t i = 0; i < k; i++) ES.buf[ES.n + i] = q[i];
        ES.n += k; q += k; n -= k;
    }
    return ES.err ? -1 : 0;
}
static int es_reescribe(void *u, uint64_t off, const void *b, uint32_t n)
{
    (void)u; if (es_vuelca()) return -1;
    if (ES.usu) return unid_pwrite(ES.sec.ruta, off, b, n, 0) == 0 ? 0 : -1;
    return bigfs_write(ES.fs, ES.ino, off, b, n) == (int64_t)n ? 0 : -1;
}
/* la ruta del archivo nuevo: Mi unidad/Videos/<nombre>NNN.mp4 o, sin Mi unidad, /montaje del almacen */
static int es_abre(const char *nombre, const char *pedida, char *ruta, uint32_t cap)
{
    char ped[192]; if (pedida) { uint32_t z = 0; ped[0] = 0; soma_str_put(ped, sizeof ped, &z, pedida); pedida = ped; }   /* puede ser la misma memoria que ruta */
    char pre[48]; uint32_t k = 0;
    for (uint32_t i = 0; nombre[i] && k + 2 < sizeof pre; i++) { char c = nombre[i]; pre[k++] = (c == '/' || c == '\\' || c == ':' || (unsigned char)c < 0x20) ? '_' : c; }
    if (!k) pre[k++] = 'm';
    pre[k++] = ' '; pre[k] = 0;
    ES.n = 0; ES.base = 0; ES.err = 0; ES.fs = 0;
    ES.usu = pedida ? unid_ruta(pedida, 0) >= 0 : acceso_usuario();
    if (ES.usu) {
        uint32_t p = 0;
        if (pedida) { ruta[0] = 0; soma_str_put(ruta, cap, &p, pedida); }
        else { char dir[96]; acceso_carpeta(ACC_VIDEOS, dir, sizeof dir); if (acceso_libre(dir, pre, ".mp4", ruta, cap) != 0) return -1; }
        return acceso_sec_abre(&ES.sec, ruta);
    }
    int e = 0; ES.fs = bigfs_sys(&e); if (!ES.fs) return -1;
    uint32_t ino;
    if (pedida) { uint32_t p = 0; ruta[0] = 0; soma_str_put(ruta, cap, &p, pedida); }
    else {
        if (bigfs_lookup(ES.fs, "/montaje", &ino) != (int)BIGFS_T_DIR) (void)bigfs_mkdir(ES.fs, "/montaje");
        for (uint32_t i = 1; i < 1000; i++) {
            uint32_t p = 0; ruta[0] = 0; soma_str_put(ruta, cap, &p, "/montaje/"); soma_str_put(ruta, cap, &p, pre);
            if (i < 100) soma_str_putc(ruta, cap, &p, '0');
            if (i < 10) soma_str_putc(ruta, cap, &p, '0');
            soma_str_put_dec(ruta, cap, &p, i); soma_str_put(ruta, cap, &p, ".mp4");
            if (bigfs_lookup(ES.fs, ruta, &ino) < 0) break;
        }
    }
    if (bigfs_lookup(ES.fs, ruta, &ino) >= 0) bigfs_unlink(ES.fs, ruta);
    return bigfs_create(ES.fs, ruta, &ES.ino) >= 0 ? 0 : -1;
}
static void es_borra(const char *ruta) { if (ES.usu) (void)unid_borrar(ruta, 0); else if (ES.fs) (void)bigfs_unlink(ES.fs, ruta); }

/* ---- SOMA_624_MONTAJE_APP: el "motor" que da el fotograma de cualquier instante del proyecto. Lo usan la exportacion y la vista
 * previa de la ventana (nunca a la vez: las dos usan las instancias 0 y 1 del decodificador). */
/* SOMA_949_MONTAJE_AGIL: ruta, lo que tiene abierto (ya no el numero del clip: al cortar, mover o ajustar un clip el archivo es el mismo y
 * no hace falta otro proceso); pedido y primero: el ultimo salto y el primer fotograma que dio */
struct ranura { int clip; char ruta[MJ_RUTA]; uint32_t pedido, primero; int foto; uint32_t *cur, *sig; uint32_t cw, ch, cpts, sw, sh, spts; int hay_cur, hay_sig, fin; struct wimg im; };
struct titulo_capa { int de; uint32_t *txt, *sombra; uint32_t w, h; int32_t x, y; uint32_t pw, ph; int banda, cred; };   /* SOMA_630: banda, creditos */
struct mj_motor { struct ranura R[2]; struct titulo_capa TC; uint32_t W, H, cap_px; char err[160]; volatile int *cancela; int abierto; };
static void ranura_suelta(struct ranura *r, int k)
{
    if (!r->foto && r->clip >= 0) vpf_stop(k);
    if (r->foto) wi_free(&r->im);
    r->clip = -1; r->foto = 0; r->hay_cur = r->hay_sig = r->fin = 0; r->ruta[0] = 0;
}
static int igual_r(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void ranura_ruta(struct ranura *r, const char *ruta) { uint32_t p = 0; r->ruta[0] = 0; soma_str_put(r->ruta, sizeof r->ruta, &p, ruta); }
/* hay que saltar para llegar a ta: hacia atras (salvo si lo primero que dio el ultimo salto ya caia despues) o lejos hacia delante */
static int ranura_salta(const struct ranura *r, uint32_t ta)
{
    if (!r->hay_cur) return ta + 40u < r->pedido;
    if (ta + 40u < r->cpts) return !(ta >= r->pedido && r->cpts == r->primero);
    return r->cpts + 3000u < ta;
}
static void m_err(struct mj_motor *M, const char *ruta, const char *e)
{
    uint32_t p = 0; M->err[0] = 0;
    if (ruta) { soma_str_put(M->err, sizeof M->err, &p, ruta); soma_str_put(M->err, sizeof M->err, &p, ": "); }
    soma_str_put(M->err, sizeof M->err, &p, e);
}
static int siguiente(struct mj_motor *M, int k, uint32_t *dst, uint32_t *w, uint32_t *h, uint32_t *pts)   /* espera; 1, -1 fin o -2 error */
{
    uint64_t t0 = timer_get_uptime_ms();
    for (;;) {
        int r = vpf_next(k, dst, M->cap_px, w, h, pts);
        if (r) return r;
        if (M->cancela && *M->cancela) return -4;
        if (timer_get_uptime_ms() - t0 > 30000u) return -3;
        thread_sleep(1);
    }
}
/* deja en o la imagen del clip idx en el instante ta (del archivo o de la foto). 0 = bien; -1 error (M->err); -4 cancelado */
static int ranura_pon(struct mj_motor *M, int k, const struct mj_clip *c, int idx, uint32_t ta, struct mj_img *o)
{
    struct ranura *r = &M->R[k];
    o->px = 0;
    if (c->tipo == MJ_FOTO) {
        if (!r->foto || !igual_r(r->ruta, c->ruta)) {                /* SOMA_949: la foto ya abierta vale para otro clip */
            ranura_suelta(r, k);
            uint32_t n = 0; char e[96]; e[0] = 0;
            uint8_t *d = lee_todo(c->ruta, 48u << 20, &n, e, sizeof e);
            if (!d) { m_err(M, c->ruta, e); return -1; }
            int rr = wi_decode_fit(d, n, &r->im, (int)(M->W * 112u / 100u) + 2, (int)(M->H * 112u / 100u) + 2);
            kfree(d);
            if (rr != 0 || !r->im.px) { wi_free(&r->im); m_err(M, c->ruta, "no es una imagen que SOMA sepa abrir"); return -1; }
            r->foto = 1; ranura_ruta(r, c->ruta);
        }
        r->clip = idx;
        o->px = r->im.px; o->w = (uint32_t)r->im.w; o->h = (uint32_t)r->im.h; o->stride = (uint32_t)r->im.w;
        return 0;
    }
    /* SOMA_949_MONTAJE_AGIL: el mismo archivo en otro instante es un salto del decodificador ya abierto (vpf_seek), no otro proceso:
     * antes cada movimiento del cabezal, y cada cambio del proyecto, lo cerraba y lo volvia a lanzar (descomprimir el programa, cargarlo,
     * leer el indice del video): cientos de ms cada vez, y casi todo en el nucleo del escritorio */
    int abierto = r->clip >= 0 && !r->foto && igual_r(r->ruta, c->ruta);
    if (!abierto || ranura_salta(r, ta)) {
        uint32_t desde = ta > 120u ? ta - 120u : 0;               /* SOMA_627: un poco antes (el ultimo fotograma de un video, tambien) */
        if (!abierto || !vpf_seek(k, desde)) {
            ranura_suelta(r, k);
            struct vps_source src; char e[128];
            if (!montaje_fuente(c->ruta, &src, 0, e, sizeof e) || !vpf_start(k, &src, M->W, desde, e, sizeof e)) { m_err(M, c->ruta, e); return -1; }
            ranura_ruta(r, c->ruta);
        }
        r->hay_cur = r->hay_sig = r->fin = 0; r->pedido = desde;
    }
    r->clip = idx;
    int q;
    for (;;) {
        if (!r->hay_cur) {
            q = siguiente(M, k, r->cur, &r->cw, &r->ch, &r->cpts);
            if (q == 1) { r->hay_cur = 1; r->primero = r->cpts; continue; }
            if (q == -1) { r->fin = 1; break; }
            goto fallo;
        }
        if (r->fin) break;
        if (!r->hay_sig) {
            q = siguiente(M, k, r->sig, &r->sw, &r->sh, &r->spts);
            if (q == 1) r->hay_sig = 1;
            else if (q == -1) { r->fin = 1; break; }
            else goto fallo;
        }
        if (r->spts <= ta) { uint32_t *t = r->cur; r->cur = r->sig; r->sig = t; r->cw = r->sw; r->ch = r->sh; r->cpts = r->spts; r->hay_sig = 0; continue; }
        break;
    }
    if (r->hay_cur) { o->px = r->cur; o->w = r->cw; o->h = r->ch; o->stride = r->cw; }
    return 0;
fallo:
    if (q == -4) { ranura_suelta(r, k); return -4; }
    { struct vps_info vi; vpf_get_info(k, &vi); m_err(M, c->ruta, vi.err[0] ? vi.err : "el decodificador no responde"); }
    ranura_suelta(r, k);
    return -1;
}
/* el titulo de un clip como dos capas (sombra y texto) con alfa, dibujado con la letra del sistema en un bufer propio */
static void titulo_suelta(struct titulo_capa *t) { if (t->txt) kfree(t->txt); if (t->sombra) kfree(t->sombra); t->txt = t->sombra = 0; t->de = -1; }
/* SOMA_630_MONTAJE_ACABADO: varias lineas (separadas por '|') y cuatro estilos: abajo, centro, banda (rotulo a la izquierda sobre
 * una banda oscura con una raya del color de Montaje) y creditos (centrados, suben de abajo arriba durante el clip) */
static void titulo_prepara(struct titulo_capa *t, const struct mj_proy *p, int idx, uint32_t W, uint32_t H)
{
    titulo_suelta(t); t->de = idx; t->pw = W; t->ph = H;
    const struct mj_clip *c = &p->c[idx];
    int pos = c->tit_pos, banda = pos == MJ_TIT_BANDA, cred = pos == MJ_TIT_CREDITOS;
    /* las lineas */
    char lin[8][MJ_TITULO]; int nl = 0; { uint32_t k = 0; lin[0][0] = 0;
      for (const char *q = c->titulo; *q && nl < 8; q++) { if (*q == '|') { lin[nl][k] = 0; nl++; k = 0; if (nl < 8) lin[nl][0] = 0; continue; } if (k + 1 < MJ_TITULO) lin[nl][k++] = *q; }
      if (nl < 8) { lin[nl][k] = 0; nl++; } }
    for (int i = 0; i < nl; i++) { char *z = lin[i]; while (*z == ' ') z++; if (z != lin[i]) { uint32_t j = 0; while (z[j]) { lin[i][j] = z[j]; j++; } lin[i][j] = 0; } }
    int H_ = (int)(W < H ? W : H);                                 /* el lado corto manda (vertical tambien) */
    int px = (int)(pos == MJ_TIT_CENTRO ? (uint32_t)H_ / 9u : cred ? (uint32_t)H_ / 16u : banda ? (uint32_t)H_ / 17u : (uint32_t)H_ / 13u);
    if (px < 10) px = 10;
    if (px > 140) px = 140;
    int tok = gui_turn_begin();
    int tw = 0; for (int i = 0; i < nl; i++) { int w0 = si_text_w(lin[i], px, 1); if (w0 > tw) tw = w0; }
    int lim = (int)(W * (banda ? 7u : 9u) / 10u);
    while (tw > lim && px > 10) { px -= 2; tw = 0; for (int i = 0; i < nl; i++) { int w0 = si_text_w(lin[i], px, 1); if (w0 > tw) tw = w0; } }
    int lh = px * 3 / 2, pad = banda ? px * 2 / 3 : 0;
    uint32_t w = (uint32_t)tw + (uint32_t)px + (uint32_t)(2 * pad), h = (uint32_t)(lh * nl + (banda ? 0 : px / 2) + 2 * pad);
    if (w > W) w = W;
    if (h > H * 3u) h = H * 3u;
    uint32_t *b = (uint32_t *)kmalloc((size_t)w * h * 4u);
    t->txt = (uint32_t *)kmalloc((size_t)w * h * 4u); t->sombra = (uint32_t *)kmalloc((size_t)w * h * 4u);
    if (!b || !t->txt || !t->sombra) { gui_turn_end(tok); if (b) kfree(b); titulo_suelta(t); t->de = idx; return; }
    for (uint32_t i = 0; i < w * h; i++) b[i] = 0;
    fb_target_begin(b, w, h);
    for (int i = 0; i < nl; i++) {
        int lw = si_text_w(lin[i], px, 1), x0 = banda ? pad + px / 2 : ((int)w - lw) / 2;
        si_text(x0, pad + i * lh, lh, lin[i], px, 0x00FFFFFFu, 1);
    }
    fb_target_end();
    gui_turn_end(tok);
    for (uint32_t i = 0; i < w * h; i++) {
        uint32_t v = b[i], l = (v >> 16) & 255u; if (((v >> 8) & 255u) > l) l = (v >> 8) & 255u; if ((v & 255u) > l) l = v & 255u;
        t->txt[i] = l << 24 | 0x00FFFFFFu; t->sombra[i] = banda ? 0xA0101826u : (l * 3u / 4u) << 24;
    }
    if (banda) for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < (uint32_t)(px / 5 + 2) && x < w; x++) t->sombra[y * w + x] = 0xFFF472B6u;   /* la raya */
    kfree(b);
    t->w = w; t->h = h; t->banda = banda; t->cred = cred;
    t->x = banda ? (int32_t)(W / 16u) : (int32_t)(W - w) / 2;
    t->y = pos == MJ_TIT_CENTRO ? (int32_t)(H - h) / 2 : banda ? (int32_t)H - (int32_t)h - (int32_t)(H / 9u) : (int32_t)H - (int32_t)h - (int32_t)(H / 14u);
}
static int motor_abre(struct mj_motor *M, uint32_t W, uint32_t H, volatile int *cancela)
{
    mj_pon_reparte(smp_parallel);                              /* SOMA_870_MONTAJE_NUCLEOS: componer en todos los nucleos libres */
    __builtin_memset(M, 0, sizeof *M);
    M->W = W; M->H = H; M->cancela = cancela; M->TC.de = -1;
    M->cap_px = (W < VP_MAX_W ? W : VP_MAX_W) * VP_MAX_H;          /* los fotogramas llegan con W de ancho como mucho */
    for (int k = 0; k < 2; k++) {
        M->R[k].clip = -1;
        M->R[k].cur = (uint32_t *)kmalloc((size_t)M->cap_px * 4u); M->R[k].sig = (uint32_t *)kmalloc((size_t)M->cap_px * 4u);
        if (!M->R[k].cur || !M->R[k].sig) return -1;
    }
    M->abierto = 1;
    return 0;
}
static void motor_cierra(struct mj_motor *M)
{
    for (int k = 0; k < 2; k++) { ranura_suelta(&M->R[k], k); if (M->R[k].cur) kfree(M->R[k].cur); if (M->R[k].sig) kfree(M->R[k].sig); M->R[k].cur = M->R[k].sig = 0; }
    titulo_suelta(&M->TC);
    M->abierto = 0;
}
/* el fotograma del instante t del proyecto en out (W x H). 0 = bien; -1 error (M->err); -4 cancelado */
static int motor_fotograma(struct mj_motor *M, const struct mj_proy *p, uint32_t t, uint32_t *out)
{
    struct mj_mom m; mj_momento(p, t, &m);
    struct mj_img ia, ib; ia.px = ib.px = 0;
    int r;
    if (m.a >= 0 && (r = ranura_pon(M, m.a & 1, &p->c[m.a], m.a, m.ta, &ia)) != 0) return r;
    if (m.b >= 0 && (r = ranura_pon(M, m.b & 1, &p->c[m.b], m.b, m.tb, &ib)) != 0) return r;
    mj_compone(p, &m, ia.px ? &ia : 0, ib.px ? &ib : 0, out, M->W, M->H);
    if (m.tit >= 0) {
        if (M->TC.de != m.tit) titulo_prepara(&M->TC, p, m.tit, M->W, M->H);
        if (M->TC.txt) {
            int32_t y = M->TC.y;
            if (M->TC.cred) {                                        /* SOMA_630: los creditos suben de abajo arriba durante el clip */
                uint32_t r = m.tit == m.a ? m.ra : m.rb, d = mj_dur_clip(&p->c[m.tit]); if (!d) d = 1;
                y = (int32_t)M->H - (int32_t)((uint64_t)(M->H + M->TC.h) * (r > d ? d : r) / d);
            }
            mj_capa(out, M->W, M->H, M->TC.sombra, M->TC.w, M->TC.h, M->TC.x + (M->TC.banda ? 0 : 2), y + (M->TC.banda ? 0 : 3), m.tit_alfa);
            mj_capa(out, M->W, M->H, M->TC.txt, M->TC.w, M->TC.h, M->TC.x, y, m.tit_alfa);
        }
    }
    return 0;
}
static void motor_olvida_titulo(struct mj_motor *M) { titulo_suelta(&M->TC); }

static void vista_suelta(void);     /* SOMA_624: la vista previa suelta el decodificador mientras se exporta */
static void vista_recupera(void);
/* SOMA_631_MONTAJE_RING3: lo que sale codificado de ring 3 va al MP4, en el orden en que llega */
struct sumi { struct mp4w *mw; uint32_t nv, fps; };
static int sumidero(void *ctx, int tipo, const uint8_t *d, uint32_t n, int clave)
{
    struct sumi *u = (struct sumi *)ctx;
    if (tipo == VPC_AUDIO) return mp4w_audio_aac(u->mw, d, n) ? -1 : 0;
    uint32_t k = u->nv++;
    uint32_t dur = k ? (uint32_t)((uint64_t)k * 1000u / u->fps) - (uint32_t)((uint64_t)(k - 1) * 1000u / u->fps) : 0;
    return mp4w_video(u->mw, d, n, dur, clave) ? -1 : 0;
}
static void exporta_hilo(void *arg)
{
    (void)arg;
    vista_suelta();
    struct mj_proy *E = (struct mj_proy *)kmalloc(sizeof *E);
    struct mj_motor *M = (struct mj_motor *)kmalloc(sizeof *M);
    if (!E || !M) { if (E) kfree(E); if (M) kfree(M); X.estado = EX_ERROR; uint32_t p = 0; soma_str_put(X.err, sizeof X.err, &p, "Sin memoria"); vista_recupera(); return; }
    *E = P;
    /* SOMA_626_MONTAJE_SONIDO: antes de nada, el sonido de todos los archivos (el hilo del sonido lo decodifica) */
    { uint32_t h = 0, t = 0; X.fase = 1;
      while (!montaje_sonido_listo(E, &h, &t) && !X.cancela) { X.hechos = h; X.total = t; thread_sleep(50); }
      X.fase = 0; *E = P; }                       /* con lo que se sabe ahora (videos sin sonido, duracion de la musica) */
    uint32_t gnorm = 32768u;                     /* SOMA_630_MONTAJE_ACABADO: una pasada que mide la mezcla y la ganancia que la lleva a -16 dBFS */
    if (E->normaliza && montaje_sonido_hay(E) && !X.cancela) {
        int16_t *b = (int16_t *)kmalloc(4096u * 4u);
        uint64_t tot = (uint64_t)mj_total(E) * 48u, s2 = 0, nn = 0; uint32_t pico = 0;
        X.fase = 2; X.total = (uint32_t)(tot / 4096u + 1u); X.hechos = 0;
        for (uint64_t f = 0; b && f < tot && !X.cancela; f += 4096u) {
            uint32_t k = tot - f < 4096u ? (uint32_t)(tot - f) : 4096u;
            montaje_sonido_mezcla(E, f, k, b);
            uint64_t s = 0;
            for (uint32_t z = 0; z < 2u * k; z++) { int32_t v = b[z]; uint32_t av = (uint32_t)(v < 0 ? -v : v); if (av > pico) pico = av; s += (uint64_t)((int64_t)v * v); }
            s2 += s / 64u; nn += 2u * k;                              /* /64 para que quepa en 64 bits en montajes largos */
            X.hechos = (uint32_t)(f / 4096u + 1u);
            if (((f / 4096u) & 15u) == 15u) thread_yield();
        }
        if (b) kfree(b);
        if (nn && !X.cancela) gnorm = mj_normaliza(s2 * 64u / nn, pico);
        X.fase = 0;
        char l[96]; uint32_t q = 0; soma_str_put(l, sizeof l, &q, "[MONTAJE] normalizar: ganancia ");
        soma_str_put_dec(l, sizeof l, &q, gnorm * 100u / 32768u); soma_str_put(l, sizeof l, &q, " %, pico "); soma_str_put_dec(l, sizeof l, &q, pico); soma_str_put(l, sizeof l, &q, "\n"); kprint(l);
    }
    uint32_t W = E->w, H = E->h, fps = E->fps, total = mj_total(E);
    uint32_t nf = (uint32_t)(((uint64_t)total * fps + 999u) / 1000u); if (!nf) nf = 1;
    X.total = nf; X.hechos = 0;
    uint32_t *out = (uint32_t *)kmalloc((size_t)W * H * 4u);
    int con_son = montaje_sonido_hay(E);                              /* SOMA_626 */
    uint32_t na = con_son ? (uint32_t)((uint64_t)total * 48u / 1024u + 8u) : 1u;
    void *mmem = kmalloc((size_t)mp4w_tam_indices(nf + 8u, na)); ES.buf = (uint8_t *)kmalloc(EX_BUF);
    int16_t *apcm = con_son ? (int16_t *)kmalloc(VPC_AU_MAX * AAC_TRAMA * 4u) : 0;
    uint64_t af = 0, af_tot = (uint64_t)total * 48u;
    static struct mp4w mw; int abierto = 0, ok = 0, co = 0;
    struct sumi su = { &mw, 0, fps };
    uint32_t p0 = 0;
    int mo = motor_abre(M, W, H, &X.cancela);
    if (mo != 0 || !out || !mmem || !ES.buf || (con_son && !apcm)) { soma_str_put(X.err, sizeof X.err, &p0, "Sin memoria para exportar"); goto fin; }
    /* SOMA_631_MONTAJE_RING3: H.264 y AAC se codifican en ring 3 (vplay, modo codificar) mientras aqui se compone el siguiente fotograma */
    static uint8_t sps[64], pps[32]; uint32_t sn = 0, pn = 0; uint8_t asc[2] = { 0, 0 };
    { char e2[128]; if (vpc_abre(W, H, E->calidad ? 19u : 23u, fps * 2u, con_son ? 2u : 0u, 160u, sps, &sn, pps, &pn, asc, e2, sizeof e2) != 0) { soma_str_put(X.err, sizeof X.err, &p0, e2); goto fin; } }
    co = 1;
    if (es_abre(E->nombre, X.ruta[0] ? X.ruta : 0, X.ruta, sizeof X.ruta) != 0) { p0 = 0; X.err[0] = 0; soma_str_put(X.err, sizeof X.err, &p0, "No se puede crear el archivo de salida"); goto fin; }
    abierto = 1;
    struct mp4w_cfg cfg = { W, H, nf + 8u, con_son ? 48000u : 0u, 0, sps, pps, sn, pn, es_pon, es_reescribe, 0,
                            con_son, 2, 160, AAC_TRAMA, { asc[0], asc[1] } };     /* SOMA_626: AAC estereo a 160 kb/s */
    if (mp4w_abre(&mw, &cfg, mmem, na)) { soma_str_put(X.err, sizeof X.err, &p0, "No se puede escribir el archivo"); goto fin; }
    for (uint32_t n = 0; n < nf; ++n) {
        if (X.cancela) goto fin;
        uint32_t t = (uint32_t)((uint64_t)n * 1000u / fps);
        int r = motor_fotograma(M, E, t, out);
        if (r != 0) { if (r == -1) { p0 = 0; X.err[0] = 0; soma_str_put(X.err, sizeof X.err, &p0, M->err); } goto fin; }
        /* SOMA_626: el sonido hasta este fotograma (y un poco mas), intercalado con la imagen; al final, todo y la trama que saca lo retenido */
        uint32_t nau = 0; int vid = 1;
        if (con_son) {
            uint64_t hasta = n + 1 == nf ? af_tot + 2u * AAC_TRAMA : (uint64_t)(n + 1) * 48000u / fps + AAC_TRAMA;
            while (af < hasta) {
                int16_t *ap = apcm + (uint64_t)nau * AAC_TRAMA * 2u;
                if (af < af_tot) montaje_sonido_mezcla(E, af, AAC_TRAMA, ap); else for (uint32_t z = 0; z < 2u * AAC_TRAMA; z++) ap[z] = 0;
                if (af < af_tot && af + AAC_TRAMA > af_tot) for (uint64_t z = af_tot - af; z < AAC_TRAMA; z++) ap[2 * z] = ap[2 * z + 1] = 0;
                if (gnorm != 32768u) for (uint32_t z = 0; z < 2u * AAC_TRAMA; z++) {   /* SOMA_630 */
                    int32_t v = (int32_t)(((int64_t)ap[z] * gnorm) >> 15); ap[z] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
                af += AAC_TRAMA; nau++;
                if (nau == VPC_AU_MAX) {                                 /* lleno: este trabajo sale ya y se sigue en otro sin imagen */
                    int rr = vpc_trabajo(vid ? out : 0, apcm, nau, n == 0, sumidero, &su, &X.cancela);
                    if (rr) { if (rr == -1) { p0 = 0; X.err[0] = 0; soma_str_put(X.err, sizeof X.err, &p0, vpc_error()); } goto fin; }
                    vid = 0; nau = 0;
                }
            }
        }
        if (vid || nau) {
            int rr = vpc_trabajo(vid ? out : 0, apcm, nau, n == 0, sumidero, &su, &X.cancela);
            if (rr) { if (rr == -1) { p0 = 0; X.err[0] = 0; soma_str_put(X.err, sizeof X.err, &p0, vpc_error()); } goto fin; }
        }
        X.hechos = n + 1;
    }
    { uint32_t a1, a2, a3; vpc_estad(&a1, &a2, &a3); char l[128]; uint32_t q = 0; soma_str_put(l, sizeof l, &q, "[MONTAJE] ring 3: codificando ");
      soma_str_put_dec(l, sizeof l, &q, a1); soma_str_put(l, sizeof l, &q, " ms, esperando "); soma_str_put_dec(l, sizeof l, &q, a2); soma_str_put(l, sizeof l, &q, " ms; el n\303\272cleo espera ");
      soma_str_put_dec(l, sizeof l, &q, a3); soma_str_put(l, sizeof l, &q, " ms\n"); kprint(l); }
    { int rr = vpc_cierra(1, sumidero, &su, &X.cancela); co = 0;
      if (rr) { if (rr == -1) { p0 = 0; X.err[0] = 0; soma_str_put(X.err, sizeof X.err, &p0, vpc_error()); } goto fin; } }
    if (su.nv != nf) { soma_str_put(X.err, sizeof X.err, &p0, "Faltan fotogramas"); goto fin; }
    if (mp4w_cierra(&mw, (uint32_t)(1000u / fps)) == 0 && es_vuelca() == 0) ok = 1;
    else soma_str_put(X.err, sizeof X.err, &p0, "No se pudo terminar el archivo");
fin:
    if (co) (void)vpc_cierra(0, 0, 0, 0);                             /* SOMA_631 */
    if (M->abierto || mo != 0) motor_cierra(M);
    if (abierto && !ok) es_borra(X.ruta);
    if (out) kfree(out);
    if (mmem) kfree(mmem);
    if (apcm) kfree(apcm);
    if (ES.buf) { kfree(ES.buf); ES.buf = 0; }
    kfree(E); kfree(M);
    X.t1 = timer_get_uptime_ms();
    X.estado = ok ? EX_HECHO : X.cancela ? EX_CANCELADO : EX_ERROR;
    char l[256]; uint32_t q = 0;
    soma_str_put(l, sizeof l, &q, "[MONTAJE] exportacion ");
    soma_str_put(l, sizeof l, &q, ok ? "terminada: " : X.cancela ? "cancelada" : "fallida: ");
    soma_str_put(l, sizeof l, &q, ok ? X.ruta : X.cancela ? "" : X.err);
    soma_str_put(l, sizeof l, &q, " ("); soma_str_put_dec(l, sizeof l, &q, X.hechos); soma_str_put(l, sizeof l, &q, con_son ? " fotogramas con sonido en " : " fotogramas en ");
    soma_str_put_dec(l, sizeof l, &q, X.t1 - X.t0); soma_str_put(l, sizeof l, &q, " ms)\n");
    kprint(l);
    vista_recupera();
}
int montaje_exporta(const char *ruta, char *err, uint32_t emax)
{
    uint32_t p = 0; proy();
    if (X.estado == EX_EN_CURSO) { soma_str_put(err, emax, &p, "Ya se esta exportando"); return -1; }
    if (!P.n) { soma_str_put(err, emax, &p, "El proyecto est\303\241 vac\303\255o"); return -1; }
    X.cancela = 0; X.hechos = 0; X.total = 0; X.err[0] = 0; X.ruta[0] = 0;
    if (ruta && *ruta) { uint32_t q = 0; soma_str_put(X.ruta, sizeof X.ruta, &q, ruta); }
    X.t0 = timer_get_uptime_ms(); X.estado = EX_EN_CURSO;
    if (!thread_create("montaje_exp", exporta_hilo, 0)) { X.estado = EX_ERROR; soma_str_put(err, emax, &p, "No se pudo crear el hilo"); return -1; }
    return 0;
}
void montaje_exporta_estado(int *estado, uint32_t *hechos, uint32_t *total, const char **ruta, const char **err)
{
    *estado = X.estado; *hechos = X.hechos; *total = X.total; *ruta = X.ruta; *err = X.err;
}
void montaje_cancela(void) { if (X.estado == EX_EN_CURSO) X.cancela = 1; }
int montaje_exporta_fase(void) { return X.fase; }   /* SOMA_626: 1 = preparando el sonido (hechos/total son archivos) */

/* ---- guardar y abrir el proyecto (.montaje): Mi unidad/Proyectos o /montaje del almacen */
int montaje_guarda(const char *ruta, char *usada, uint32_t ucap)
{
    proy();
    char def[192]; def[0] = 0;
    if (!ruta || !*ruta) {
        uint32_t p = 0;
        if (acceso_usuario()) { char dir[96]; acceso_carpeta(ACC_PROYECTOS, dir, sizeof dir); soma_str_put(def, sizeof def, &p, dir); soma_str_put(def, sizeof def, &p, "/"); }
        else soma_str_put(def, sizeof def, &p, "/montaje/");
        for (uint32_t i = 0; P.nombre[i]; i++) { char c[2] = { P.nombre[i], 0 }; if (c[0] == '/' || c[0] == '\\' || c[0] == ':') c[0] = '_'; if (p + 10 >= sizeof def) break; soma_str_put(def, sizeof def, &p, c); }   /* SOMA_642_GCC15 */
        soma_str_put(def, sizeof def, &p, ".montaje");
        ruta = def;
    }
    static char txt[MJ_MAX * 560 + 4096];                      /* SOMA_628: con sonido, color, marcadores y musica */
    int n = mj_guarda(&P, txt, sizeof txt);
    if (n < 0) return -1;
    int r;
    if (unid_ruta(ruta, 0) >= 0) r = unid_escribir(ruta, txt, (uint64_t)n, 0);
    else {
        int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino;
        if (!fs) r = vfs_write(ruta, txt, (uint32_t)n) < 0 ? -1 : 0;
        else {
            if (bigfs_lookup(fs, "/montaje", &ino) != (int)BIGFS_T_DIR) (void)bigfs_mkdir(fs, "/montaje");
            if (bigfs_lookup(fs, ruta, &ino) >= 0) bigfs_unlink(fs, ruta);
            r = bigfs_create(fs, ruta, &ino) >= 0 && bigfs_write(fs, ino, 0, txt, (uint64_t)n) == n ? 0 : -1;
        }
    }
    if (usada) { uint32_t q = 0; usada[0] = 0; soma_str_put(usada, ucap, &q, ruta); }
    { char l[240]; uint32_t q = 0; soma_str_put(l, sizeof l, &q, r == 0 ? "[MONTAJE] guardado " : "[MONTAJE] no se pudo guardar "); soma_str_put(l, sizeof l, &q, ruta); soma_str_put(l, sizeof l, &q, "\n"); kprint(l); }   /* SOMA_628 */
    return r;
}
int montaje_abre(const char *ruta, char *err, uint32_t emax)
{
    uint32_t n = 0; uint8_t *d = lee_todo(ruta, 1u << 20, &n, err, emax);
    if (!d) return -1;
    static struct mj_proy q;
    int r = mj_lee(&q, (const char *)d, n);
    kfree(d);
    if (r != 0) { uint32_t p = 0; err[0] = 0; soma_str_put(err, emax, &p, "No es un proyecto de Montaje v\303\241lido"); return -1; }
    P = q; P_ok = 1; montaje_tocado();
    return 0;
}
int montaje_anade(const char *ruta, char *err, uint32_t emax)
{
    proy(); uint32_t p = 0;
    if (es_foto(ruta)) {
        uint32_t n = 0; uint8_t *d = lee_todo(ruta, 48u << 20, &n, err, emax);
        if (!d) return -1;
        kfree(d);
        if (mj_anade(&P, ruta, MJ_FOTO, 0) != 0) { soma_str_put(err, emax, &p, "El proyecto est\303\241 lleno (64 clips)"); return -1; }
        montaje_tocado();
        return 0;
    }
    uint32_t d = duracion(ruta, err, emax);
    if (!d) return -1;
    if (mj_anade(&P, ruta, MJ_VIDEO, d) != 0) { soma_str_put(err, emax, &p, P.n >= MJ_MAX ? "El proyecto est\303\241 lleno (64 clips)" : "El v\303\255deo es demasiado corto"); return -1; }
    montaje_tocado();
    return 0;
}

static void pon_t(char *o, uint32_t max, uint32_t *p, uint32_t ms)
{
    uint32_t s = ms / 1000u, m = s / 60u; s %= 60u;
    soma_str_put_dec(o, max, p, m); soma_str_putc(o, max, p, ':'); if (s < 10) soma_str_putc(o, max, p, '0'); soma_str_put_dec(o, max, p, s);
    soma_str_putc(o, max, p, ','); soma_str_put_dec(o, max, p, (ms % 1000u) / 100u);
}
static void lista(char *out, uint32_t max, uint32_t *p)
{
    proy();
    soma_str_put(out, max, p, "Montaje \""); soma_str_put(out, max, p, P.nombre); soma_str_put(out, max, p, "\": ");
    soma_str_put_dec(out, max, p, P.n); soma_str_put(out, max, p, " clips, "); pon_t(out, max, p, mj_total(&P));
    soma_str_put(out, max, p, ", "); soma_str_put_dec(out, max, p, P.w); soma_str_put(out, max, p, "x"); soma_str_put_dec(out, max, p, P.h);
    soma_str_put(out, max, p, " a "); soma_str_put_dec(out, max, p, P.fps); soma_str_put(out, max, p, " fps\n");
    for (uint32_t i = 0; i < P.n; i++) {
        const struct mj_clip *c = &P.c[i];
        soma_str_put(out, max, p, "  "); soma_str_put_dec(out, max, p, i + 1); soma_str_put(out, max, p, ". ");
        pon_t(out, max, p, mj_inicio(&P, i)); soma_str_put(out, max, p, c->tipo == MJ_FOTO ? "  foto  " : "  video ");
        if (c->tipo == MJ_VIDEO) { pon_t(out, max, p, c->ent); soma_str_put(out, max, p, "-"); pon_t(out, max, p, c->sal); }
        else { pon_t(out, max, p, c->sal); soma_str_put(out, max, p, c->kb ? " (Ken Burns)" : ""); }
        if (i) { soma_str_put(out, max, p, "  entra: "); soma_str_put(out, max, p, mj_nombre_trans(c->trans)); if (c->trans) { soma_str_putc(out, max, p, ' '); soma_str_put_dec(out, max, p, c->trans_ms); soma_str_put(out, max, p, " ms"); } }
        soma_str_put(out, max, p, "  "); soma_str_put(out, max, p, c->ruta);
        if (c->titulo[0]) { soma_str_put(out, max, p, "  titulo: \""); soma_str_put(out, max, p, c->titulo); soma_str_put(out, max, p, "\""); }
        if (mj_tiene_color(c)) {                                     /* SOMA_627_MONTAJE_FILTROS */
            soma_str_put(out, max, p, "  filtro "); soma_str_put(out, max, p, mj_nombre_filtro(c->filtro));
            if (c->brillo || c->contraste || c->satur || c->temp || c->vineta) soma_str_put(out, max, p, " con ajustes");
        }
        if (mj_vel(c) != 100u) { soma_str_put(out, max, p, "  velocidad "); soma_str_put_dec(out, max, p, mj_vel(c)); soma_str_put(out, max, p, " %"); }
        if (c->tipo == MJ_VIDEO) {                                   /* SOMA_626_MONTAJE_SONIDO */
            if (c->nosnd) soma_str_put(out, max, p, "  (sin sonido)");
            else if (c->mudo) soma_str_put(out, max, p, "  silenciado");
            else if (c->vol) { soma_str_put(out, max, p, "  volumen "); soma_str_put_dec(out, max, p, c->vol); soma_str_put(out, max, p, " %"); }
            if (c->fin || c->fout) { soma_str_put(out, max, p, "  fundidos "); soma_str_put_dec(out, max, p, c->fin); soma_str_putc(out, max, p, '/'); soma_str_put_dec(out, max, p, c->fout); soma_str_put(out, max, p, " ms"); }
        }
        soma_str_put(out, max, p, "\n");
    }
    for (uint32_t k = 0; k < P.nm; k++) {
        const struct mj_musica *m = &P.m[k];
        soma_str_put(out, max, p, m->voz ? "  voz    " : "  musica ");   /* SOMA_630 */ soma_str_put_dec(out, max, p, k + 1); soma_str_put(out, max, p, ". "); pon_t(out, max, p, m->ini); soma_str_put(out, max, p, "-");
        pon_t(out, max, p, mj_musica_fin(&P, k)); soma_str_put(out, max, p, "  volumen "); soma_str_put_dec(out, max, p, mj_vol_mus(m)); soma_str_put(out, max, p, " %");
        if (m->bucle) soma_str_put(out, max, p, "  en bucle");
        if (!m->fuente_ms) soma_str_put(out, max, p, "  (midiendo)");
        soma_str_put(out, max, p, "  "); soma_str_put(out, max, p, m->ruta); soma_str_put(out, max, p, "\n");
    }
    if (P.nmarca) { soma_str_put(out, max, p, "  marcadores:"); for (uint32_t k = 0; k < P.nmarca; k++) { soma_str_putc(out, max, p, ' '); pon_t(out, max, p, P.marca[k]); } soma_str_put(out, max, p, "\n"); }   /* SOMA_628 */
    if (P.nm) { soma_str_put(out, max, p, "  la musica baja al "); soma_str_put_dec(out, max, p, P.atenua ? P.atenua : MJ_ATENUA); soma_str_put(out, max, p, " % bajo el sonido de los clips\n"); }
}
/* indice de clip (1..n en las ordenes) */
static int clip_i(const char **a, uint32_t *i)
{
    uint32_t v = num(a, 0); proy();
    if (!v || v > P.n) return 0;
    *i = v - 1; return 1;
}
static int proyecto_orden(const char *a, char *out, uint32_t max)
{
    uint32_t p = 0; char w[24], err[160]; err[0] = 0; proy();
    a = palabra(a, w, sizeof w);
    int r = 0; uint32_t i = 0;
#define MAL(t) do { soma_str_put(out, max, &p, "montaje: "); soma_str_put(out, max, &p, t); soma_str_put(out, max, &p, "\n"); return 1; } while (0)
    if (soma_sbuf_eq(w, "nuevo")) { mj_nuevo(&P, *a ? a : "Mi montaje"); P_ok = 1; montaje_tocado(); soma_str_put(out, max, &p, "montaje: proyecto nuevo\n"); return 0; }
    if (soma_sbuf_eq(w, "anade") || soma_sbuf_eq(w, "a\xc3\xb1" "ade")) {
        if (!*a) MAL("uso: montaje anade <ruta>");
        if (montaje_anade(a, err, sizeof err) != 0) MAL(err);
        soma_str_put(out, max, &p, "montaje: anadido "); soma_str_put(out, max, &p, a); soma_str_put(out, max, &p, "\n");
        lista(out, max, &p); return 0;
    }
    if (soma_sbuf_eq(w, "lista")) { lista(out, max, &p); return 0; }
    if (soma_sbuf_eq(w, "corta")) { if (!clip_i(&a, &i)) MAL("uso: montaje corta <clip> <ms desde su principio>"); r = mj_corta(&P, i, num(&a, 0)); }
    else if (soma_sbuf_eq(w, "recorta")) { if (!clip_i(&a, &i)) MAL("uso: montaje recorta <clip> <ent_ms> <sal_ms> (foto: <clip> 0 <duracion_ms>)"); uint32_t e = num(&a, 0), s = num(&a, 0); r = mj_recorta(&P, i, e, s); }
    else if (soma_sbuf_eq(w, "quita")) { if (!clip_i(&a, &i)) MAL("uso: montaje quita <clip>"); r = mj_borra(&P, i); }
    else if (soma_sbuf_eq(w, "mueve")) { uint32_t j; if (!clip_i(&a, &i) || !clip_i(&a, &j)) MAL("uso: montaje mueve <clip> <posicion>"); r = mj_mueve(&P, i, j); }
    else if (soma_sbuf_eq(w, "transicion")) {
        char t[16]; if (!clip_i(&a, &i)) MAL("uso: montaje transicion <clip> corte|fundido|negro|desliza [ms]");
        a = palabra(a, t, sizeof t); int k = -1; for (int z = 0; z < MJ_T_N; z++) if (soma_sbuf_eq(t, mj_nombre_trans(z))) k = z;
        if (k < 0) MAL("transiciones: corte, fundido, negro, desliza");
        r = mj_transicion(&P, i, k, num(&a, 0));
    } else if (soma_sbuf_eq(w, "titulo")) {
        if (!clip_i(&a, &i)) MAL("uso: montaje titulo <clip> [centro|banda|creditos] <texto> (// separa lineas)");
        a = salta(a); int pos = MJ_TIT_ABAJO;
        for (int k = 1; k < MJ_TIT_N; k++) { const char *nn = mj_nombre_titulo(k); uint32_t ln = 0; while (nn[ln]) ln++;   /* SOMA_630: banda, creditos */
            if (pre(a, nn) && a[ln] == ' ') { pos = k; a = salta(a + ln); break; } }
        { char tt[MJ_TITULO]; uint32_t k = 0;                        /* SOMA_630: en el shell '|' es una tuberia: "//" separa las lineas */
          while (*a && k + 1 < sizeof tt) { if (a[0] == '/' && a[1] == '/') { while (k && tt[k - 1] == ' ') k--; tt[k++] = '|'; a += 2; while (*a == ' ') a++; continue; } tt[k++] = *a++; }
          tt[k] = 0; r = mj_titulo(&P, i, tt, pos); }
    } else if (soma_sbuf_eq(w, "formato")) {
        /* SOMA_628: montaje formato [horizontal|vertical|cuadrado] 480|720|1080 [24|25|30] */
        char fo[16]; const char *a0 = a; a = palabra(a, fo, sizeof fo); int asp = -1;
        if (soma_sbuf_eq(fo, "horizontal")) asp = 0; else if (soma_sbuf_eq(fo, "vertical")) asp = 1; else if (soma_sbuf_eq(fo, "cuadrado")) asp = 2; else a = a0;
        if (asp < 0) asp = P.h > P.w ? 1 : P.h == P.w ? 2 : 0;
        uint32_t f = num(&a, 0), fps = num(&a, P.fps), lado = f == 1080 ? 1080 : f == 720 ? 720 : f == 480 ? 480 : 0, largo = f == 1080 ? 1920 : f == 720 ? 1280 : 854;
        if (!lado) MAL("uso: montaje formato [horizontal|vertical|cuadrado] 480|720|1080 [24|25|30]");
        if (fps != 24 && fps != 25 && fps != 30) MAL("fotogramas por segundo: 24, 25 o 30");
        r = mj_formato(&P, asp == 1 ? lado : asp == 2 ? lado : largo, asp == 1 ? largo : lado, fps);
    } else if (soma_sbuf_eq(w, "guarda")) {
        char u[192]; if (montaje_guarda(a, u, sizeof u) != 0) MAL("no se pudo guardar el proyecto");
        soma_str_put(out, max, &p, "montaje: guardado "); soma_str_put(out, max, &p, u); soma_str_put(out, max, &p, "\n"); return 0;
    } else if (soma_sbuf_eq(w, "abre")) {
        if (montaje_abre(a, err, sizeof err) != 0) MAL(err);
        lista(out, max, &p); return 0;
    } else if (soma_sbuf_eq(w, "exporta")) {
        if (montaje_exporta(a, err, sizeof err) != 0) MAL(err);
        soma_str_put(out, max, &p, "montaje: exportando "); soma_str_put_dec(out, max, &p, P.w); soma_str_put(out, max, &p, "x"); soma_str_put_dec(out, max, &p, P.h);
        soma_str_put(out, max, &p, " (montaje estado; al terminar se avisa)\n"); return 0;
    } else if (soma_sbuf_eq(w, "estado")) {
        int e; uint32_t h, t; const char *ru, *er; montaje_exporta_estado(&e, &h, &t, &ru, &er);
        static const char *const N[] = { "sin exportar", "exportando", "terminado", "error", "cancelado" };
        soma_str_put(out, max, &p, "montaje: "); soma_str_put(out, max, &p, N[e < 0 || e > 4 ? 0 : e]);
        if (e) { soma_str_put(out, max, &p, ", "); soma_str_put_dec(out, max, &p, h); soma_str_put(out, max, &p, " de "); soma_str_put_dec(out, max, &p, t); soma_str_put(out, max, &p, " fotogramas"); }
        if (e == EX_HECHO || e == EX_EN_CURSO) { soma_str_put(out, max, &p, ", "); soma_str_put(out, max, &p, ru); }
        if (e == EX_ERROR) { soma_str_put(out, max, &p, ": "); soma_str_put(out, max, &p, er); }
        soma_str_put(out, max, &p, "\n"); return 0;
    } else if (soma_sbuf_eq(w, "cancela")) { montaje_cancela(); soma_str_put(out, max, &p, "montaje: se cancela la exportacion\n"); return 0; }
    /* SOMA_626_MONTAJE_SONIDO */
    else if (soma_sbuf_eq(w, "volumen")) { if (!clip_i(&a, &i)) MAL("uso: montaje volumen <clip> <0-200 %>"); uint32_t v = num(&a, 1000); if (v > 200) MAL("volumen: de 0 a 200 %"); r = mj_volumen(&P, i, v); }
    else if (soma_sbuf_eq(w, "silencio")) { if (!clip_i(&a, &i)) MAL("uso: montaje silencio <clip>"); r = mj_volumen(&P, i, 0); }
    else if (soma_sbuf_eq(w, "fundidos")) { if (!clip_i(&a, &i)) MAL("uso: montaje fundidos <clip> <entrada_ms> <salida_ms>"); uint32_t fi = num(&a, 0), fo = num(&a, 0); r = mj_fundidos(&P, i, fi, fo); }
    else if (soma_sbuf_eq(w, "atenua")) { uint32_t v = num(&a, 1000); if (v < 1 || v > 100) MAL("uso: montaje atenua <1-100 %> (lo que baja la musica bajo el sonido de los clips; 100 = nada)"); P.atenua = (uint16_t)v; }
    else if (soma_sbuf_eq(w, "sonido")) { montaje_sonido_estado(out, max); return 0; }
    /* SOMA_627_MONTAJE_FILTROS */
    else if (soma_sbuf_eq(w, "filtro")) {
        char f[16]; if (!clip_i(&a, &i)) MAL("uso: montaje filtro <clip> ninguno|bn|sepia|vivo|calido|frio|cine|antiguo|drama");
        a = palabra(a, f, sizeof f); int k = -1; for (int z = 0; z < MJ_F_N; z++) if (soma_sbuf_eq(f, mj_nombre_filtro(z))) k = z;
        if (k < 0) MAL("filtros: ninguno, bn, sepia, vivo, calido, frio, cine, antiguo, drama");
        r = mj_filtro(&P, i, k);
    } else if (soma_sbuf_eq(w, "color")) {
        char q2[16]; if (!clip_i(&a, &i)) MAL("uso: montaje color <clip> brillo|contraste|saturacion|temperatura|vineta <valor> (-100..100; vineta 0..100)");
        a = palabra(a, q2, sizeof q2); a = salta(a); int neg = 0; if (*a == '-') { neg = 1; a++; } else if (*a == '+') a++;
        uint32_t v0 = num(&a, 1000); if (v0 > 100) MAL("valor: de -100 a 100");
        int v = neg ? -(int)v0 : (int)v0; struct mj_clip *c = &P.c[i]; int x[5] = { c->brillo, c->contraste, c->satur, c->temp, c->vineta };
        if (soma_sbuf_eq(q2, "brillo")) x[0] = v; else if (soma_sbuf_eq(q2, "contraste")) x[1] = v; else if (soma_sbuf_eq(q2, "saturacion")) x[2] = v;
        else if (soma_sbuf_eq(q2, "temperatura")) x[3] = v; else if (soma_sbuf_eq(q2, "vineta")) x[4] = v; else MAL("ajustes: brillo, contraste, saturacion, temperatura, vineta");
        r = mj_color(&P, i, x[0], x[1], x[2], x[3], x[4]);
    } else if (soma_sbuf_eq(w, "deshaz")) { if (!montaje_deshacer()) MAL("no hay nada que deshacer"); lista(out, max, &p); return 0; }   /* SOMA_628 */
    else if (soma_sbuf_eq(w, "rehaz")) { if (!montaje_rehacer()) MAL("no hay nada que rehacer"); lista(out, max, &p); return 0; }
    else if (soma_sbuf_eq(w, "marca")) { uint32_t t = num(&a, 0xFFFFFFFFu); if (t == 0xFFFFFFFFu) MAL("uso: montaje marca <ms>"); r = mj_marca(&P, t) < 0 ? -1 : 0; }
    else if (soma_sbuf_eq(w, "encaje")) {
        char e2[12]; if (!clip_i(&a, &i)) MAL("uso: montaje encaje <clip> auto|llenar|ajustar");
        a = palabra(a, e2, sizeof e2); int k = soma_sbuf_eq(e2, "auto") ? 0 : soma_sbuf_eq(e2, "llenar") ? 1 : soma_sbuf_eq(e2, "ajustar") ? 2 : -1;
        if (k < 0) MAL("encaje: auto, llenar o ajustar");
        r = mj_encaje(&P, i, k);
    } else if (soma_sbuf_eq(w, "calidad")) { char e2[12]; a = palabra(a, e2, sizeof e2); if (soma_sbuf_eq(e2, "alta")) P.calidad = 1; else if (soma_sbuf_eq(e2, "normal")) P.calidad = 0; else MAL("calidad: normal o alta"); }
    else if (soma_sbuf_eq(w, "velocidad")) {
        if (!clip_i(&a, &i)) MAL("uso: montaje velocidad <clip> <25-400 %>");
        r = mj_velocidad(&P, i, num(&a, 0));
    }
    else if (soma_sbuf_eq(w, "normaliza")) {                        /* SOMA_630_MONTAJE_ACABADO */
        char e2[8]; a = palabra(a, e2, sizeof e2);
        if (soma_sbuf_eq(e2, "si") || soma_sbuf_eq(e2, "s\xc3\xad")) P.normaliza = 1; else if (soma_sbuf_eq(e2, "no")) P.normaliza = 0; else MAL("uso: montaje normaliza si|no");
    }
    else if (soma_sbuf_eq(w, "voz")) {                              /* SOMA_630: voz en off: grabarla en el cabezal o poner un archivo */
        char o[16]; const char *a0 = a; a = palabra(a, o, sizeof o);
        if (soma_sbuf_eq(o, "graba")) { uint32_t t = num(&a, 0) * 1000u; char e2[128]; if (montaje_voz_empieza(t, e2, sizeof e2)) MAL(e2); soma_str_put(out, max, &p, "montaje: grabando la voz (montaje voz para)\n"); return 0; }
        if (soma_sbuf_eq(o, "para")) { char e2[192]; int k = montaje_voz_termina(e2, sizeof e2); if (k < 0) MAL(e2); soma_str_put(out, max, &p, "montaje: voz en off "); soma_str_put(out, max, &p, e2); soma_str_put(out, max, &p, "\n"); lista(out, max, &p); return 0; }
        if (soma_sbuf_eq(o, "estado")) { uint32_t ms; int nv; int g = montaje_voz_grabando(&ms, &nv); soma_str_put(out, max, &p, g ? "grabando " : "parada "); soma_str_put_dec(out, max, &p, ms); soma_str_put(out, max, &p, " ms\n"); return 0; }
        a = salta(a0); uint32_t ini = 0;
        if (*a >= '0' && *a <= '9') { ini = num(&a, 0) * 1000u; a = salta(a); }
        if (!*a) MAL("uso: montaje voz graba [segundo] | para | estado | [segundo] <archivo>");
        struct vps_source src; char e2[128]; if (!montaje_fuente(a, &src, 0, e2, sizeof e2)) MAL(e2);
        if (src.close) src.close(src.ctx);
        int k = mj_musica_pon(&P, a, ini, 0); if (k < 0) MAL("caben 8 musicas y voces");
        P.m[k].voz = 1; P.m[k].fin = P.m[k].fout = 0;
    }
    else if (soma_sbuf_eq(w, "musica") || soma_sbuf_eq(w, "m\xc3\xbasica")) {
        char o[16]; a = palabra(a, o, sizeof o);
        if (soma_sbuf_eq(o, "anade") || soma_sbuf_eq(o, "a\xc3\xb1" "ade")) {
            a = salta(a); uint32_t ini = 0;
            if (*a >= '0' && *a <= '9') { ini = num(&a, 0) * 1000u; a = salta(a); }
            if (!*a) MAL("uso: montaje musica anade [segundo] <ruta>");
            struct vps_source src; char e2[128]; if (!montaje_fuente(a, &src, 0, e2, sizeof e2)) MAL(e2);
            if (src.close) src.close(src.ctx);
            if (mj_musica_pon(&P, a, ini, 0) < 0) MAL("caben 8 musicas");
        } else if (soma_sbuf_eq(o, "quita")) { uint32_t k = num(&a, 0); r = k ? mj_musica_quita(&P, k - 1) : -1; }
        else if (soma_sbuf_eq(o, "volumen")) { uint32_t k = num(&a, 0), v = num(&a, 1000); if (!k || k > P.nm || v > 200) MAL("uso: montaje musica volumen <n> <0-200 %>"); P.m[k - 1].vol = (uint16_t)(v ? v : 1); }
        else if (soma_sbuf_eq(o, "bucle")) { uint32_t k = num(&a, 0); if (!k || k > P.nm) MAL("uso: montaje musica bucle <n>"); P.m[k - 1].bucle ^= 1; }
        else if (soma_sbuf_eq(o, "mueve")) { uint32_t k = num(&a, 0), ini = num(&a, 0); if (!k || k > P.nm) MAL("uso: montaje musica mueve <n> <segundo>"); r = mj_musica_ajusta(&P, k - 1, ini * 1000u, P.m[k - 1].ent, P.m[k - 1].dur); }
        else if (soma_sbuf_eq(o, "fundidos")) { uint32_t k = num(&a, 0), fi = num(&a, 0), fo = num(&a, 0); if (!k || k > P.nm || fi > 60000 || fo > 60000) MAL("uso: montaje musica fundidos <n> <entrada_ms> <salida_ms>"); P.m[k - 1].fin = (uint16_t)fi; P.m[k - 1].fout = (uint16_t)fo; }
        else MAL("uso: montaje musica anade|quita|volumen|bucle|mueve|fundidos");
    }
    else return -2;
#undef MAL
    if (r != 0) { soma_str_put(out, max, &p, "montaje: no se puede (clip o valores fuera de sitio)\n"); return 1; }
    montaje_tocado();
    lista(out, max, &p);
    return 0;
}

/* ==== SOMA_624_MONTAJE_APP: la vista previa (hilo), las miniaturas (hilo) y la biblioteca, para la ventana ==== */
#define VISTA_W 640u
#define VISTA_H 360u
static struct {
    volatile uint32_t vw, vh, fw, fh;                          /* SOMA_628: tamano de la vista (segun el formato) y del fotograma publicado */
    volatile uint32_t mult;                                    /* SOMA_628: J/K/L: 1, 2 o 4 veces */
    uint32_t copia_w, copia_h;                                 /* SOMA_628: el tamano de lo ultimo copiado */
    volatile int vivo, salir, suelta, suelto, jugando, leyendo;
    volatile uint32_t pedido_t, t_mostrado, seq, ver_hecha, play_desde_t; uint64_t play_desde_ms;
    uint32_t *buf[2]; volatile int frente;
    char err[160]; volatile int hay_err;
    volatile uint32_t hecho_h;                               /* SOMA_950: de que archivo es lo que se ve (0 = el negro de no tener nada) */
    volatile uint32_t hecho_p; volatile uint64_t pedido_ms;    /* SOMA_949: el ultimo instante pedido que ya se ve, y cuando se pidio el de ahora */
} V;
static void vista_suelta(void)
{
    if (!V.vivo) return;
    V.suelta = 1;
    for (int i = 0; i < 2000 && V.vivo && !V.suelto; i++) thread_sleep(5);
}
static void vista_recupera(void) { V.suelta = 0; }
/* SOMA_626_MONTAJE_SONIDO: mientras suena, el reloj de la vista previa es el del sonido (si la tarjeta esta libre); si no, el del sistema */
static uint32_t reloj_vista(void)
{
    uint32_t ms, tm = (uint32_t)(timer_get_uptime_ms() - V.play_desde_ms) * (V.mult ? V.mult : 1u);   /* SOMA_628: J/K/L */
    /* el del sonido solo si avanza (una tarjeta parada o sin sonido no deja la imagen quieta) y no se separa mas de medio segundo */
    if (montaje_sonido_reloj(&ms) && ms && ms + 500u > tm && ms < tm + 500u) return V.play_desde_t + ms;
    return V.play_desde_t + tm;
}
/* SOMA_950: el archivo que se ve en t (para saber si lo que hay en pantalla es del clip de ahora) */
static uint32_t clip_h(const struct mj_proy *p, uint32_t t)
{
    int k = mj_clip_en(p, t, 0); if (k < 0) return 0;
    uint32_t h = 2166136261u; for (const char *r = p->c[k].ruta; *r; ++r) h = (h ^ (uint8_t)*r) * 16777619u;
    return h ? h : 1u;
}
static void vista_hilo(void *arg)
{
    (void)arg;
    struct mj_proy *E = (struct mj_proy *)kmalloc(sizeof *E);
    struct mj_motor *M = (struct mj_motor *)kmalloc(sizeof *M);
    uint32_t mi_ver = 0, ult_t = 0xFFFFFFFFu;
    if (!E || !M || !V.buf[0] || !V.buf[1]) goto fin;
    M->abierto = 0;
    while (!V.salir) {
        if (V.suelta) {                                          /* se exporta: fuera del decodificador hasta que acabe */
            if (M->abierto) motor_cierra(M);
            V.suelto = 1; thread_sleep(20); continue;
        }
        V.suelto = 0;
        {   /* SOMA_628: la vista con la forma del montaje (16:9, 9:16, 1:1...) dentro de VISTA_W x VISTA_H */
            proy(); uint32_t vw = VISTA_W, vh = (uint32_t)((uint64_t)VISTA_W * P.h / P.w);
            if (vh > VISTA_H) { vh = VISTA_H; vw = (uint32_t)((uint64_t)VISTA_H * P.w / P.h); }
            vw &= ~1u; vh &= ~1u; if (vw < 32) vw = 32; if (vh < 32) vh = 32;
            if (vw != V.vw || vh != V.vh) { if (M->abierto) motor_cierra(M); V.vw = vw; V.vh = vh; mi_ver = 0; }
        }
        if (!M->abierto && motor_abre(M, V.vw, V.vh, &V.salir) != 0) { motor_cierra(M); thread_sleep(200); continue; }
        uint32_t ver = P_ver;
        if (ver != mi_ver) {                                     /* el proyecto ha cambiado: copia nueva y nada de lo de antes vale */
            proy(); *E = P; mi_ver = ver; ult_t = 0xFFFFFFFFu;
            motor_olvida_titulo(M);                              /* SOMA_949: los archivos abiertos siguen valiendo (ranura_pon mira la ruta) */
        }
        uint32_t total = mj_total(E), t;
        if (V.jugando) {
            t = reloj_vista();
            if (!total || t >= total) { V.jugando = 0; montaje_sonido_calla(); t = total ? total - 1 : 0; V.pedido_t = t; }
        } else t = V.pedido_t;
        uint32_t pd = V.pedido_t;                                /* SOMA_949 */
        if (total && t >= total) t = total - 1;
        if (!E->n) {                                             /* nada que ver: negro */
            V.hecho_h = 0;
            if (ult_t != 0) { int b = V.frente ^ 1; for (uint32_t i = 0; i < VISTA_W * VISTA_H; i++) V.buf[b][i] = 0; while (V.leyendo) thread_sleep(1); V.frente = b; V.fw = V.vw; V.fh = V.vh; V.seq++; ult_t = 0; V.t_mostrado = 0; }
            thread_sleep(30); continue;
        }
        /* SOMA_949_MONTAJE_AGIL: reproduciendo, un fotograma por cuadro del montaje (30 por segundo como mucho en la vista). Antes el
         * bucle no paraba: componia y publicaba el mismo cuadro una y otra vez, y cada uno repintaba la ventana entera */
        uint32_t paso = 1000u / (E->fps ? E->fps : 30u); if (paso < 33u) paso = 33u;
        if (V.jugando) t = t / paso * paso;
        if (t == ult_t) { V.hecho_p = pd; thread_sleep(V.jugando ? 4 : 15); continue; }
        int b = V.frente ^ 1;
        int r = motor_fotograma(M, E, t, V.buf[b]);
        if (r == -1) { uint32_t p = 0; V.err[0] = 0; soma_str_put(V.err, sizeof V.err, &p, M->err); V.hay_err = 1; V.jugando = 0; ult_t = t; thread_sleep(50); continue; }
        if (r != 0) continue;
        while (V.leyendo) thread_sleep(1);
        V.frente = b; V.fw = V.vw; V.fh = V.vh; V.t_mostrado = t; V.hecho_h = clip_h(E, t); V.hecho_p = pd; V.seq++; ult_t = t; V.hay_err = 0;
        gui_despierta();
        if (!V.jugando) thread_sleep(5);
        else { uint32_t ya = reloj_vista(), sig = t + paso; if (sig > ya + 1u && sig - ya <= paso) thread_sleep((sig - ya) / (V.mult ? V.mult : 1u)); else thread_yield(); }
    }
fin:
    if (M && M->abierto) motor_cierra(M);
    if (E) kfree(E);
    if (M) kfree(M);
    V.vivo = 0;
}
void montaje_vista_pide(uint32_t t_ms, int reproducir)
{
    if (!V.buf[0]) { V.buf[0] = (uint32_t *)kmalloc(VISTA_W * VISTA_H * 4u); V.buf[1] = (uint32_t *)kmalloc(VISTA_W * VISTA_H * 4u); }
    if (!V.buf[0] || !V.buf[1]) return;
    if (V.pedido_t != t_ms) V.pedido_ms = timer_get_uptime_ms();
    V.pedido_t = t_ms;
    if (reproducir) { V.play_desde_t = t_ms; V.play_desde_ms = timer_get_uptime_ms(); V.mult = 1; V.jugando = 1; montaje_sonido_toca(t_ms); }   /* SOMA_626: con sonido */
    else { if (V.jugando) montaje_sonido_calla(); V.jugando = 0; }
    if (!V.vivo) { V.salir = 0; V.vivo = 1; if (!thread_create("montaje_vista", vista_hilo, 0)) V.vivo = 0; }
}
int montaje_vista_jugando(uint32_t *t_ms) { if (t_ms) *t_ms = V.jugando ? reloj_vista() : V.pedido_t; return V.jugando; }
/* copia el ultimo fotograma de la vista previa (VISTA_W x VISTA_H) en dst; devuelve su numero (0 = aun no hay) */
uint32_t montaje_vista_copia(uint32_t *dst, uint32_t *t_ms)
{
    if (!V.seq || !V.buf[0]) return 0;
    V.leyendo = 1;
    const uint32_t *s = V.buf[V.frente];
    for (uint32_t i = 0; i < VISTA_W * VISTA_H; i++) dst[i] = s[i];
    uint32_t q = V.seq; if (t_ms) *t_ms = V.t_mostrado;
    V.copia_w = V.fw; V.copia_h = V.fh;                          /* SOMA_628 */
    V.leyendo = 0;
    return q;
}
uint32_t montaje_vista_seq(void) { return V.seq; }
/* SOMA_949: cuantos ms lleva esperando el instante pedido (0 = el que se ve es ese, o se esta reproduciendo) */
uint32_t montaje_vista_pendiente(void) { if (P.n && !V.jugando && !V.hay_err && V.hecho_h != clip_h(&P, V.pedido_t)) return 1000u; return V.jugando || V.hay_err || V.hecho_p == V.pedido_t ? 0 : (uint32_t)(timer_get_uptime_ms() - V.pedido_ms) + 1u; }
void montaje_vista_dim(uint32_t *w, uint32_t *h) { *w = V.copia_w ? V.copia_w : VISTA_W; *h = V.copia_h ? V.copia_h : VISTA_H; }   /* SOMA_628 */
void montaje_vista_rapido(uint32_t mult)                         /* SOMA_628: L dos y cuatro veces mas deprisa (sin sonido) */
{
    if (!V.jugando || !mult) return;
    uint32_t t = reloj_vista();
    V.play_desde_t = t; V.play_desde_ms = timer_get_uptime_ms(); V.mult = mult;
    if (mult > 1) montaje_sonido_calla(); else montaje_sonido_toca(t);
}
const char *montaje_vista_error(void) { return V.hay_err ? V.err : 0; }
void montaje_vista_apaga(void) { montaje_sonido_calla(); V.salir = 1; V.jugando = 0; for (int i = 0; i < 400 && V.vivo; i++) thread_sleep(5); }

/* ---- miniaturas: el primer segundo de cada video y cada foto, a 160x90, en un hilo; se piden por ruta */
#define MINI_N 256
#define MINI_PRIMERA 0xFFFFFFFFu                         /* SOMA_630: "la de siempre" (el primer segundo); si no, el instante pedido */
static struct mini { char ruta[MJ_RUTA]; volatile uint8_t estado; uint32_t dur; uint32_t *px; uint32_t ms; uint64_t uso; } MI[MINI_N];   /* estado: 0 libre 1 pendiente 2 lista 3 error */
static volatile int mini_vivo; static volatile uint32_t mini_listas;
static int scmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
/* la duracion de un video si alguna miniatura suya ya la sabe (0 = no) */
static uint32_t dur_sabida(const char *ruta)
{
    for (int i = 0; i < MINI_N; i++) if (MI[i].estado && MI[i].dur && !scmp(MI[i].ruta, ruta)) return MI[i].dur;
    return 0;
}
/* SOMA_949_MONTAJE_AGIL: el decodificador de las miniaturas (la instancia 2) se queda abierto mientras toquen del mismo video: la tira
 * de un clip son diez o veinte instantes del mismo archivo, y cada una era un proceso nuevo */
static char md_ruta[MJ_RUTA]; static uint32_t *md_px;
static void md_cierra(void) { if (!md_ruta[0]) return; vpf_stop(2); md_ruta[0] = 0; if (md_px) kfree(md_px); md_px = 0; dec2_deja(); }
static uint32_t *md_abre(const char *ruta)
{
    if (md_ruta[0] && !scmp(md_ruta, ruta)) return md_px;
    md_cierra();
    struct vps_source src; char e[128];
    if (!montaje_fuente(ruta, &src, 0, e, sizeof e)) return 0;
    dec2_toma();
    md_px = (uint32_t *)kmalloc((size_t)MINI_W * 2u * VP_MAX_H * 4u);
    if (!md_px || !vpf_start(2, &src, MINI_W * 2u, 0, e, sizeof e)) { if (md_px) kfree(md_px); md_px = 0; dec2_deja(); return 0; }
    uint32_t p = 0; soma_str_put(md_ruta, sizeof md_ruta, &p, ruta);
    return md_px;
}
static void mini_hace(struct mini *m)
{
    uint32_t *px = (uint32_t *)kmalloc(MINI_W * MINI_H * 4u);
    if (!px) { m->estado = 3; return; }
    struct mj_proy *T = (struct mj_proy *)kmalloc(sizeof *T);
    if (!T) { kfree(px); m->estado = 3; return; }
    mj_nuevo(T, ""); T->w = MINI_W; T->h = MINI_H;
    int ok = 0;
    if (es_foto(m->ruta)) {
        uint32_t n = 0; char e[64]; e[0] = 0; uint8_t *d = lee_todo(m->ruta, 48u << 20, &n, e, sizeof e);
        struct wimg im; im.px = 0;
        if (d && wi_decode_fit(d, n, &im, MINI_W, MINI_H) == 0 && im.px) {
            (void)mj_anade(T, m->ruta, MJ_FOTO, 0); T->c[0].kb = 0;
            struct mj_mom mo; mj_momento(T, 0, &mo); struct mj_img ii = { im.px, (uint32_t)im.w, (uint32_t)im.h, (uint32_t)im.w };
            mj_compone(T, &mo, &ii, 0, px, MINI_W, MINI_H); ok = 1;
        }
        wi_free(&im); if (d) kfree(d);
    } else {
        uint32_t dur = dur_sabida(m->ruta);                      /* SOMA_630: ya sabida */
        uint32_t *f = md_abre(m->ruta);
        if (f) {
            uint64_t t0 = timer_get_uptime_ms(); uint32_t w, h, pts;
            while (!dur && timer_get_uptime_ms() - t0 < 15000u) {  /* SOMA_949: la duracion, del mismo decodificador (antes, un proceso para ella y otro para la imagen) */
                struct vps_info vi; vpf_get_info(2, &vi); dur = vi.dur_ms;
                if (!dur) { int r = vpf_next(2, f, MINI_W * 2u * VP_MAX_H, &w, &h, &pts); if (r < 0 && r != -1) break; thread_sleep(3); }
            }
            if (dur) {
                m->dur = dur;
                (void)mj_anade(T, m->ruta, MJ_VIDEO, dur);
                uint32_t en = m->ms != MINI_PRIMERA ? (m->ms + 200u < dur ? m->ms : (dur > 200u ? dur - 200u : 0u)) : dur > 2000u ? 1000u : 0u;
                (void)vpf_seek(2, en); t0 = timer_get_uptime_ms();
                while (timer_get_uptime_ms() - t0 < 20000u) {
                    int r = vpf_next(2, f, MINI_W * 2u * VP_MAX_H, &w, &h, &pts);
                    if (r == 1) {
                        struct mj_mom mo; mj_momento(T, 0, &mo); struct mj_img ii = { f, w, h, w };
                        mj_compone(T, &mo, &ii, 0, px, MINI_W, MINI_H); ok = 1; break;
                    }
                    if (r < 0) break;
                    thread_sleep(3);
                }
            }
            if (!ok || dec2_espera) md_cierra();                 /* un fallo no se arrastra a la siguiente; y si alguien la quiere, se deja */
        }
    }
    kfree(T);
    if (ok) { m->px = px; m->estado = 2; } else { kfree(px); m->estado = 3; }
    mini_listas++; gui_despierta();
}
static void mini_hilo(void *arg)
{
    (void)arg;
    for (int vacio = 0; vacio < 3000; ) {
        if (V.jugando || (V.vivo && montaje_vista_pendiente())) { md_cierra(); thread_sleep(60); continue; }   /* SOMA_949: reproduciendo, la CPU es de la vista; ya se haran */
        /* SOMA_630: lo ultimo pedido, antes; SOMA_949: con un video abierto, primero las suyas */
        int j = -1, mia = 0;
        for (int i = 0; i < MINI_N; i++) {
            if (MI[i].estado != 1) continue;
            int m = md_ruta[0] && !scmp(MI[i].ruta, md_ruta);
            if (j < 0 || m > mia || (m == mia && MI[i].uso > MI[j].uso)) { j = i; mia = m; }
        }
        if (j >= 0) { mini_hace(&MI[j]); vacio = 0; thread_sleep(2); continue; }
        if (++vacio > 25 || dec2_espera) md_cierra();                 /* medio segundo sin nada que hacer: fuera */
        thread_sleep(20);
    }
    md_cierra();
    mini_vivo = 0;
}
/* la miniatura de una ruta (MINI_W x MINI_H) o 0 si aun no esta (se pide); *dur = duracion del video si se sabe.
 * SOMA_630_MONTAJE_ACABADO: tambien de un instante (para la tira de la linea de tiempo); cuando no hay sitio se reutiliza la que lleve
 * mas tiempo sin pedirse (nunca una pedida en los ultimos 2 s: la ventana aun puede estar pintandola) */
static const uint32_t *mini_pide(const char *ruta, uint32_t ms, uint32_t *dur)
{
    int libre = -1; uint64_t ahora = timer_get_uptime_ms();
    for (int i = 0; i < MINI_N; i++) {
        if (MI[i].estado && MI[i].ms == ms && !scmp(MI[i].ruta, ruta)) { MI[i].uso = ahora; if (dur) *dur = MI[i].dur; return MI[i].estado == 2 ? MI[i].px : 0; }
        if (!MI[i].estado && libre < 0) libre = i;
    }
    if (dur) *dur = 0;
    if (libre < 0) {
        for (int i = 0; i < MINI_N; i++)
            if ((MI[i].estado == 2 || MI[i].estado == 3) && MI[i].uso + 2000u < ahora && (libre < 0 || MI[i].uso < MI[libre].uso)) libre = i;
        if (libre < 0) return 0;
        MI[libre].estado = 0; if (MI[libre].px) kfree(MI[libre].px);
    }
    uint32_t p = 0; MI[libre].ruta[0] = 0; soma_str_put(MI[libre].ruta, sizeof MI[libre].ruta, &p, ruta); MI[libre].dur = 0; MI[libre].px = 0;
    MI[libre].ms = ms; MI[libre].uso = ahora;
    MI[libre].estado = 1;
    if (!mini_vivo) { mini_vivo = 1; struct tcb *t = thread_create("montaje_mini", mini_hilo, 0); if (t) thread_set_prio(t, PRIO_FONDO); else mini_vivo = 0; }   /* SOMA_949: de fondo */
    return 0;
}
const uint32_t *montaje_miniatura(const char *ruta, uint32_t *dur) { return mini_pide(ruta, MINI_PRIMERA, dur); }
const uint32_t *montaje_miniatura_en(const char *ruta, uint32_t ms) { return mini_pide(ruta, ms, 0); }
uint32_t montaje_miniaturas_listas(void) { return mini_listas; }
/* SOMA_949: la miniatura ya hecha de ese video mas cercana a ms (a menos de 3 s), sin pedir ninguna; 0 = no hay */
const uint32_t *montaje_miniatura_cerca(const char *ruta, uint32_t ms)
{
    const uint32_t *m = 0; uint32_t mejor = 3000;
    for (int i = 0; i < MINI_N; i++) {
        if (MI[i].estado != 2) continue;
        uint32_t t = MI[i].ms == MINI_PRIMERA ? (MI[i].dur > 2000u ? 1000u : 0u) : MI[i].ms, d = t > ms ? t - ms : ms - t;
        if (d < mejor && !scmp(MI[i].ruta, ruta)) { mejor = d; m = MI[i].px; MI[i].uso = timer_get_uptime_ms(); }
    }
    return m;
}

/* ---- SOMA_949_MONTAJE_AGIL: anadir al montaje sin parar el escritorio. Saber cuanto dura un video es arrancar el decodificador y
 * esperarlo; antes esperaba el hilo del escritorio (el raton, las teclas y las demas ventanas, parados). Lo que ya se sabe entra en el
 * acto; lo demas, en un hilo, por orden, y la ventana recoge el resultado. pos: delante de que clip (negativo = al final) */
#define AN_N 16
static struct { char ruta[MJ_RUTA]; int pos; } AN[AN_N]; static volatile uint32_t an_mete, an_saca; static volatile int an_vivo;
static struct { int clip; char msg[160]; } AR_[AN_N]; static volatile uint32_t ar_mete, ar_saca;
static int an_inserta(const char *ruta, uint32_t dur, int pos, char *err, uint32_t emax)
{
    proy(); uint32_t p = 0, n = P.n;
    if (mj_anade(&P, ruta, dur ? MJ_VIDEO : MJ_FOTO, dur) != 0) { err[0] = 0; soma_str_put(err, emax, &p, n >= MJ_MAX ? "El proyecto est\303\241 lleno (64 clips)" : "El v\303\255" "deo es demasiado corto"); return -1; }
    if (pos >= 0 && (uint32_t)pos < n) (void)mj_mueve(&P, n, (uint32_t)pos); else pos = (int)n;
    montaje_tocado();
    return pos;
}
static void an_hilo(void *arg)
{
    (void)arg;
    while (an_saca != an_mete) {
        char ruta[MJ_RUTA]; uint32_t q = 0; ruta[0] = 0; soma_str_put(ruta, sizeof ruta, &q, AN[an_saca % AN_N].ruta); int pos = AN[an_saca % AN_N].pos;
        char e[160]; e[0] = 0; int r = -1;
        if (es_foto(ruta)) { uint32_t n = 0; uint8_t *d = lee_todo(ruta, 48u << 20, &n, e, sizeof e); if (d) { kfree(d); r = an_inserta(ruta, 0, pos, e, sizeof e); } }
        else { uint32_t d = dur_sabida(ruta); if (!d) d = duracion(ruta, e, sizeof e); if (d) r = an_inserta(ruta, d, pos, e, sizeof e); }
        if (ar_mete - ar_saca < AN_N) {
            uint32_t k = ar_mete % AN_N, z = 0; AR_[k].clip = r; AR_[k].msg[0] = 0;
            if (r < 0) soma_str_put(AR_[k].msg, sizeof AR_[k].msg, &z, e[0] ? e : "No se pudo a\303\261" "adir");
            else { const char *nom = ruta; for (const char *c = ruta; *c; c++) if (*c == '/') nom = c + 1; soma_str_put(AR_[k].msg, sizeof AR_[k].msg, &z, nom); }
            ar_mete++;
        }
        an_saca++; gui_despierta();
    }
    an_vivo = 0;
}
/* >= 0: puesto ya en ese sitio; -1: error (err); -2: en marcha (montaje_anade_fin lo dira) */
int montaje_anade_en(const char *ruta, int pos, char *err, uint32_t emax)
{
    uint32_t d = es_foto(ruta) ? 0 : dur_sabida(ruta), p = 0; int lista = 0;
    if (es_foto(ruta)) for (int i = 0; i < MINI_N && !lista; i++) lista = MI[i].estado == 2 && !scmp(MI[i].ruta, ruta);   /* su miniatura ya esta: se sabe leer */
    if ((d || lista) && an_saca == an_mete) return an_inserta(ruta, d, pos, err, emax);
    err[0] = 0;
    if (an_mete - an_saca >= AN_N) { soma_str_put(err, emax, &p, "Espera a que acaben los anteriores"); return -1; }
    { uint32_t k = an_mete % AN_N, z = 0; AN[k].ruta[0] = 0; soma_str_put(AN[k].ruta, sizeof AN[k].ruta, &z, ruta); AN[k].pos = pos; an_mete++; }
    if (!an_vivo) { an_vivo = 1; if (!thread_create("montaje_mete", an_hilo, 0)) { an_vivo = 0; an_mete--; soma_str_put(err, emax, &p, "Sin memoria para a\303\261" "adirlo"); return -1; } }
    return -2;
}
int montaje_anadiendo(void) { return (int)(an_mete - an_saca); }
/* 1 = ha acabado uno de los que iban en marcha: su sitio (o -1) y su nombre (o el error) */
int montaje_anade_fin(int *clip, char *msg, uint32_t max)
{
    if (ar_saca == ar_mete) return 0;
    uint32_t k = ar_saca % AN_N, p = 0; *clip = AR_[k].clip; msg[0] = 0; soma_str_put(msg, max, &p, AR_[k].msg); ar_saca++;
    return 1;
}

/* ---- la biblioteca: lo que se puede anadir (videos, fotos) o abrir (proyectos) */
static int ext_video(const char *r)
{
    uint32_t n = 0; while (r[n]) n++;
    static const char *const E[] = { ".mp4", ".m4v", ".mov", ".mkv", ".webm", 0 };
    for (int k = 0; E[k]; k++) { uint32_t m = 0; while (E[k][m]) m++; if (n < m) continue; int ok = 1; for (uint32_t i = 0; i < m; i++) { char c = r[n - m + i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != E[k][i]) { ok = 0; break; } } if (ok) return 1; }
    return 0;
}
static int ext_proy(const char *r) { uint32_t n = 0; while (r[n]) n++; return n > 8 && !scmp(r + n - 8, ".montaje"); }
static int ext_musica(const char *r)                          /* SOMA_626_MONTAJE_SONIDO */
{
    uint32_t n = 0; while (r[n]) n++;
    static const char *const E[] = { ".mp3", ".flac", ".ogg", ".oga", ".m4a", ".aac", ".wav", 0 };
    for (int k = 0; E[k]; k++) { uint32_t m = 0; while (E[k][m]) m++; if (n < m) continue; int ok = 1; for (uint32_t i = 0; i < m; i++) { char c = r[n - m + i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != E[k][i]) { ok = 0; break; } } if (ok) return 1; }
    return 0;
}
int montaje_que_es(const char *r) { return ext_video(r) ? 0 : es_foto(r) ? 1 : ext_proy(r) ? 2 : ext_musica(r) ? 3 : -1; }
static int quiere(int tipo, const char *nombre) { return tipo == 0 ? ext_video(nombre) : tipo == 1 ? es_foto(nombre) : tipo == 3 ? ext_musica(nombre) : ext_proy(nombre); }
static void bib_mete(struct montaje_bib *b, int max, int *n, const char *dir, const char *nombre, uint64_t tam)
{
    if (*n >= max) return;
    uint32_t p = 0, ini; b[*n].ruta[0] = 0;
    soma_str_put(b[*n].ruta, sizeof b[*n].ruta, &p, dir); soma_str_putc(b[*n].ruta, sizeof b[*n].ruta, &p, '/'); ini = p;
    soma_str_put(b[*n].ruta, sizeof b[*n].ruta, &p, nombre);
    if (p + 1 >= sizeof b[*n].ruta) return;                     /* ruta demasiado larga para el proyecto */
    b[*n].nombre = b[*n].ruta + ini;
    b[*n].tam = tam; (*n)++;
}
static void bib_unid(struct montaje_bib *b, int max, int *n, const char *dir, int tipo, int hondo)
{
    int tot = 0; struct exfat_dirent *e = (struct exfat_dirent *)kmalloc(sizeof *e * 96u);
    if (!e) return;
    int k = unid_listar(dir, e, 96, &tot);
    for (int i = 0; i < k; i++) {
        if (e[i].name[0] == '.') continue;
        if (e[i].is_dir) {
            if (hondo) { char sub[MJ_RUTA]; uint32_t p = 0; sub[0] = 0; soma_str_put(sub, sizeof sub, &p, dir); soma_str_putc(sub, sizeof sub, &p, '/'); soma_str_put(sub, sizeof sub, &p, e[i].name); bib_unid(b, max, n, sub, tipo, 0); }
            continue;
        }
        if (quiere(tipo, e[i].name)) bib_mete(b, max, n, dir, e[i].name, e[i].size);
    }
    kfree(e);
}
int montaje_biblioteca(int tipo, struct montaje_bib *b, int max)
{
    int n = 0;
    if (acceso_usuario()) {
        char dir[96];
        if (tipo == 0) { acceso_carpeta(ACC_VIDEOS, dir, sizeof dir); bib_unid(b, max, &n, dir, 0, 1); }
        else if (tipo == 1) { acceso_carpeta(ACC_IMAGENES, dir, sizeof dir); bib_unid(b, max, &n, dir, 1, 1); }
        else if (tipo == 3) { acceso_carpeta(ACC_AUDIO, dir, sizeof dir); bib_unid(b, max, &n, dir, 3, 1); }   /* SOMA_626: musica */
        else { acceso_carpeta(ACC_PROYECTOS, dir, sizeof dir); bib_unid(b, max, &n, dir, 2, 0); }
        if (tipo != 2) { acceso_carpeta(ACC_DESCARGAS, dir, sizeof dir); bib_unid(b, max, &n, dir, tipo, 0); }
    }
    int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t dir;
    if (fs && bigfs_lookup(fs, "/montaje", &dir) == (int)BIGFS_T_DIR) {
        uint32_t cur = 0; struct bigfs_stat st;
        while (n < max && bigfs_readdir(fs, dir, &cur, &st) == 1) if (st.type == BIGFS_T_FILE && quiere(tipo, st.name)) bib_mete(b, max, &n, "/montaje", st.name, st.size);
    }
    return n;
}
/* ================================================================== SOMA_630_MONTAJE_ACABADO: la voz en off
 * Se graba con el microfono (micrec, mono a 48 kHz) mientras la vista previa corre desde el cabezal; al parar se guarda como WAV
 * (Mi unidad/Audio o /grabaciones del almacen) y entra en la pista de musica marcada como voz: baja la musica como lo hace el
 * sonido de un clip y ella no se baja. */
static struct { volatile int activa; uint32_t t; uint64_t t0; } VZ;
int montaje_voz_empieza(uint32_t t_ms, char *err, uint32_t emax)
{
    uint32_t p = 0; err[0] = 0; proy();
    if (VZ.activa) { soma_str_put(err, emax, &p, "ya se est\xc3\xa1 grabando"); return -1; }
    if (!micrec_available()) { soma_str_put(err, emax, &p, "no hay micr\xc3\xb3" "fono"); return -1; }
    if (micrec_busy()) { soma_str_put(err, emax, &p, "el micr\xc3\xb3" "fono est\xc3\xa1 ocupado (Grabadora)"); return -1; }
    if (P.nm >= MJ_MUS_MAX) { soma_str_put(err, emax, &p, "caben 8 m\xc3\xbasicas y voces"); return -1; }
    micrec_clear();
    if (micrec_record(48000) != 0) { soma_str_put(err, emax, &p, "no se pudo empezar a grabar"); return -1; }
    VZ.t = t_ms > mj_total(&P) ? mj_total(&P) : t_ms; VZ.t0 = timer_get_uptime_ms(); VZ.activa = 1;
    kprint("[MONTAJE] voz: grabando\n");
    return 0;
}
int montaje_voz_grabando(uint32_t *ms, int *nivel)
{
    struct micrec_info in; micrec_info(&in);
    if (ms) *ms = VZ.activa ? in.ms : 0;
    if (nivel) *nivel = VZ.activa ? in.level : 0;
    return VZ.activa;
}
uint32_t montaje_voz_inicio(void) { return VZ.t; }
/* para y la anade; en msg, la ruta (o el motivo). 1 = anadida, 0 = demasiado corta (se descarta), < 0 error */
int montaje_voz_termina(char *msg, uint32_t mmax)
{
    uint32_t p = 0; msg[0] = 0;
    if (!VZ.activa) { soma_str_put(msg, mmax, &p, "no se est\xc3\xa1 grabando"); return -1; }
    micrec_stop(); VZ.activa = 0;
    for (int i = 0; i < 100 && micrec_busy(); i++) thread_sleep(5);
    struct micrec_info in; micrec_info(&in);
    if (in.ms < 300u) { micrec_clear(); soma_str_put(msg, mmax, &p, "demasiado corta: no se a\xc3\xb1" "ade"); return 0; }
    char ruta[MJ_RUTA]; ruta[0] = 0;
    int rc = micrec_save(0, ruta, sizeof ruta);
    if (rc != 0 || !ruta[0]) { soma_str_put(msg, mmax, &p, "no se pudo guardar la grabaci\xc3\xb3n"); return -1; }
    micrec_clear();
    int k = mj_musica_pon(&P, ruta, VZ.t, in.ms);
    if (k < 0) { soma_str_put(msg, mmax, &p, "caben 8 m\xc3\xbasicas y voces"); return -1; }
    P.m[k].voz = 1; P.m[k].fin = P.m[k].fout = 0;
    montaje_tocado();
    soma_str_put(msg, mmax, &p, ruta);
    char l[MJ_RUTA + 64]; uint32_t q = 0; soma_str_put(l, sizeof l, &q, "[MONTAJE] voz en off: "); soma_str_put(l, sizeof l, &q, ruta);
    soma_str_put(l, sizeof l, &q, " ("); soma_str_put_dec(l, sizeof l, &q, in.ms); soma_str_put(l, sizeof l, &q, " ms)\n"); kprint(l);
    return 1;
}
#endif

int cmd_montaje(const char *args, char *out, uint32_t max)
{
    uint32_t p = 0; args = salta(args ? args : "");
#ifdef MONTAJE_VIDEO
    if (pre(args, "fotogramas")) return fotogramas(args + 10, out, max);
    if (pre(args, "qemu")) return qemu(args + 4, out, max);
    if (!*args || pre(args, "ventana")) {                                   /* SOMA_624_MONTAJE_APP */
        gui_open_montaje(); soma_str_put(out, max, &p, "montaje: ventana abierta\n"); return 0;
    }
    if (pre(args, "auto")) {                                                /* SOMA_629_MONTAJE_IA: montaje auto <frase> | estado | cancela */
        const char *a = salta(args + 4);
        if (pre(a, "estado")) {
            const char *f, *res; uint32_t h, t; int e = montaje_ia_estado(&f, &h, &t, &res);
            static const char *const N[] = { "sin hacer", "en marcha", "hecho", "no se pudo" };
            soma_str_put(out, max, &p, "montaje auto: "); soma_str_put(out, max, &p, N[e & 3]);
            if (e == 1 && f[0]) { soma_str_put(out, max, &p, ": "); soma_str_put(out, max, &p, f); if (t) { soma_str_put(out, max, &p, " ("); soma_str_put_dec(out, max, &p, h); soma_str_put(out, max, &p, " de "); soma_str_put_dec(out, max, &p, t); soma_str_put(out, max, &p, ")"); } }
            if (e >= 2) { soma_str_put(out, max, &p, ": "); soma_str_put(out, max, &p, res); }
            soma_str_put(out, max, &p, "\n"); return 0;
        }
        if (pre(a, "cancela")) { montaje_ia_cancela(); soma_str_put(out, max, &p, "montaje auto: se cancela\n"); return 0; }
        char t[200]; int rr = montaje_ia_lanza(a, t, sizeof t);
        soma_str_put(out, max, &p, t); soma_str_put(out, max, &p, " (montaje auto estado)\n"); return rr ? 1 : 0;
    }
    { int r = proyecto_orden(args, out, max); if (r != -2) return r; }      /* SOMA_623_MONTAJE_PROYECTO */
    soma_str_put(out, max, &p, "uso: montaje [ventana] | nuevo|anade|lista|corta|recorta|quita|mueve|transicion|titulo|formato|guarda|abre|exporta|estado|cancela|fotogramas\n"
                               "       volumen|silencio|fundidos <clip> ... | musica anade|quita|volumen|bucle|mueve|fundidos | atenua <%> | sonido\n"
                               "       filtro|color|velocidad|encaje <clip> ... | formato [horizontal|vertical|cuadrado] 480|720|1080 | calidad | marca <ms> | deshaz | rehaz\n"
                               "       auto <lo que quieras: 'de ayer, dinamico, un minuto, con musica, vertical'> | auto estado | auto cancela\n"
                               "       titulo <clip> [centro|banda|creditos] <linea // linea> | voz graba [s]|para|estado|[s] <wav> | normaliza si|no\n");   /* SOMA_630 */
#else
    (void)pre;
    (void)palabra; (void)num;
    soma_str_put(out, max, &p, "montaje: el editor de video necesita el decodificador aislado (solo en PC x86_64)\n");
#endif
    return 1;
}

