/* SOMA_252_VIDEO_NATIVO: lado del nucleo del reproductor de video nativo. Ver src/user/vplay/vp_abi.h.
 *
 *   hilo "vplay" (uno por reproduccion):  crea las dos regiones del proceso (monton bajo demanda y memoria compartida),
 *   lanza vplay.elf con un filtro de llamadas (salir, dormir, hora, audio), y mientras viva le va echando el archivo en el
 *   anillo: pide trozos a la fuente (fetch) y los copia sin pisar lo que el reproductor aun necesita. Atiende sus saltos
 *   (want_off). Al acabar para el proceso, espera a que muera y libera la memoria.
 *   La ventana (otro hilo) solo lee la pagina de control y copia el fotograma publicado. */
#include <stdint.h>
#include <stddef.h>
#include "usermode.h"
#include "vmm.h"
#include "pmm.h"
#include "mem.h"
#include "thread.h"
#include "console.h"
#include "../../user/vplay/vp_abi.h"
#include "h264_enc.h"
#include "idt.h"                                          /* timer_get_uptime_ms */                                     /* SOMA_631: h264e_max_trama */

#include "progz.h"
#include "pc_intel_calculo.h"                                 /* SOMA_1625_VIDEO_GRAFICA: pv_punto */
PROGZ_DECL(vplay);                                          /* SOMA_314_PROGZ: vplay.elf va comprimido en la imagen */

#define FEED_CHUNK   (256u * 1024u)
#define SYSMASK      ((1u << SYS_EXIT) | (1u << SYS_YIELD) | (1u << SYS_SLEEP) | (1u << SYS_UPTIME_MS) | \
                      (1u << SYS_AUDIO_OPEN) | (1u << SYS_AUDIO_WRITE) | (1u << SYS_AUDIO_CLOSE) | (1u << SYS_AUDIO_STATUS))

/* SOMA_253: hay dos instancias independientes del mismo mecanismo: la 0 reproduce (vps_*) y la 1 extrae el audio para
 * transcribirlo (vpx_*), asi se puede transcribir mientras el video sigue en pantalla. */
struct vpi {
    volatile int alive;                 /* el hilo de esta instancia existe */
    volatile uint32_t gen;              /* sube con cada start/stop: el hilo viejo se retira */
    struct vp_ctrl *volatile ctrl;      /* pagina de control en curso (0 = no hay) */
    struct uregion sh;                  /* region compartida en curso */
    struct vps_source src;
    volatile int state; char err[128];
    volatile uint64_t total;
    struct vps_source nueva; uint32_t nueva_ms; volatile int hay_nueva, cambia;      /* SOMA_1118_SALTOS: el flujo que sigue; cambia: aun no lo tiene el reproductor */
    uint32_t mode; volatile int vol; int ini_pausa;           /* SOMA_1032_VIDEO: vol: 0 a 100; ini_pausa: empieza parado */
    /* reproducir */
    uint32_t *frame, frame_px; uint32_t fw, fh, fseq; volatile int paused;
    int fyuv; uint32_t *frame_rgb, frame_rgb_px, rgb_seq; volatile uint64_t yuv_ms;     /* SOMA_1625_VIDEO_GRAFICA: lo de frame es YUV; pasado a XRGB, si alguien lo pide */
    /* extraer audio */
    uint32_t max_ms; vpx_sink_fn sink; void *sctx;
    volatile uint64_t out_bytes; volatile uint32_t pos_ms, dur_ms; volatile int truncated;
    /* SOMA_622_MONTAJE_DECOD: fotogramas para el editor */
    uint32_t max_w, start_ms; volatile uint32_t want_gen;
    uint32_t out_rate, from_ms;                               /* SOMA_626_MONTAJE_SONIDO: modo audio para el editor */
    uint32_t enc[6]; uint64_t enc_bytes;                      /* SOMA_631_MONTAJE_RING3: w, h, qp, gop, canales, kb/s; bytes por trabajo */
};
/* SOMA_622_MONTAJE_DECOD: y las 2 y 3, fotogramas para el editor de video (vpf_*) */
static struct vpi V[2 + VPF_N + 2];                         /* SOMA_626: el sonido del editor (vpa_*); SOMA_631: y el codificador (vpc_*) */
_Static_assert(sizeof(struct vp_ctrl) <= 4096, "la pagina de control de vplay ocupa una pagina");
static const char *nombre_i(uint32_t idx) { return idx == 0 ? "vplay" : idx == 1 ? "vpaudio" : idx == 2 + VPF_N ? "vpsonido" : idx == 3 + VPF_N ? "vpcodifica" : "vpframes"; }
#define CO (&V[3 + VPF_N])
#define SO (&V[2 + VPF_N])
#define PL (&V[0])
#define EX (&V[1])

static void scopy(char *d, uint32_t max, const char *s) { uint32_t i = 0; if (!max) return; for (; s && s[i] && i + 1 < max; ++i) d[i] = s[i]; d[i] = 0; }

static void region_free(struct uregion *r)
{
    if (r->frames) {
        for (uint32_t k = 0; k < r->npages; ++k) if (r->frames[k]) pmm_free_frame((uintptr_t)r->frames[k]);
        kfree(r->frames);
    }
    r->frames = 0; r->npages = 0; r->used = 0;
}
/* demand: 0 todo reservado de antemano; 1 bajo demanda salvo las "pre" primeras paginas (SOMA_580_MEDIA_MP4: el control y el
 * anillo de entrada, que escribe el nucleo, van reservados; los fotogramas solo ocupan lo que use el video) */
static int region_init_pre(struct uregion *r, uint64_t va, uint32_t npages, int demand, uint32_t pre)
{
    r->va = va; r->npages = npages; r->used = 0; r->demand = demand;
    r->flags = VMM_FLAG_PRESENT | VMM_FLAG_USER | VMM_FLAG_WRITABLE | VMM_FLAG_NX;
    r->frames = (uint64_t *)kmalloc((size_t)npages * sizeof(uint64_t));
    if (!r->frames) { r->npages = 0; return -1; }
    for (uint32_t k = 0; k < npages; ++k) r->frames[k] = 0;
    if (demand) { if (pre > npages) pre = npages; } else pre = npages;
    for (uint32_t k = 0; k < pre; ++k) {
        uintptr_t f = pmm_alloc_frame();
        if (!f) return -1;
        uint64_t *p = (uint64_t *)f; for (int b = 0; b < 512; ++b) p[b] = 0;
        r->frames[k] = f; r->used++;
    }
    return 0;
}
static int region_init(struct uregion *r, uint64_t va, uint32_t npages, int demand) { return region_init_pre(r, va, npages, demand, 0); }
/* los marcos de la region compartida estan mapeados 1:1 en el nucleo: se copia pagina a pagina */
static void sh_write(struct uregion *r, uint64_t off, const uint8_t *s, uint64_t n)
{
    while (n) {
        uint64_t k = off >> 12, o = off & 0xFFF, c = 4096 - o; if (c > n) c = n;
        uint8_t *d = (uint8_t *)(uintptr_t)r->frames[k] + o;
        __builtin_memcpy(d, s, (size_t)c);
        s += c; off += c; n -= c;
    }
}
static void sh_read(const struct uregion *r, uint64_t off, uint8_t *d, uint64_t n)
{
    while (n) {
        uint64_t k = off >> 12, o = off & 0xFFF, c = 4096 - o; if (c > n) c = n;
        if (r->frames[k]) __builtin_memcpy(d, (const uint8_t *)(uintptr_t)r->frames[k] + o, (size_t)c);
        else __builtin_memset(d, 0, (size_t)c);                       /* SOMA_580: pagina bajo demanda que el proceso no ha tocado */
        d += c; off += c; n -= c;
    }
}

static void vplay_thread(void *arg)
{
    uint32_t idx = (uint32_t)((uint64_t)(uintptr_t)arg >> 32), my = (uint32_t)(uintptr_t)arg;
    struct vpi *I = &V[idx];
    struct vps_source src = I->src;
    struct uregion heap, sh; heap.frames = 0; sh.frames = 0; heap.npages = sh.npages = 0;
    uint8_t *buf = (uint8_t *)kmalloc(FEED_CHUNK);
    int pid = -1; const char *why = 0; char ferr[128]; ferr[0] = 0;
    if (!buf || region_init(&heap, VP_HEAP_VA, VP_HEAP_MAX >> 12, 1) != 0 || region_init_pre(&sh, VP_SH_VA, VP_SH_BYTES >> 12, 1, VP_FR_OFF >> 12) != 0) why = "Sin memoria para el reproductor de video";
    if (!why && I->mode == VP_MODE_CODIFICA)                   /* SOMA_631: los dos buferes de trabajo los escribe el nucleo: reservados ya */
        for (uint32_t b = 0; b < 2 && !why; ++b)
            for (uint64_t o = 0; o < I->enc_bytes && !why; o += 4096) {
                uint32_t k = (uint32_t)((VP_FR_OFF + (uint64_t)b * VP_FR_BYTES + o) >> 12);
                if (sh.frames[k]) continue;
                uintptr_t f = pmm_alloc_frame(); if (!f) { why = "Sin memoria para codificar"; break; }
                uint64_t *z = (uint64_t *)f; for (int q = 0; q < 512; ++q) z[q] = 0;
                sh.frames[k] = f; sh.used++;
            }
    if (!why) {
        struct vp_ctrl *c = (struct vp_ctrl *)(uintptr_t)sh.frames[0];
        c->version = VP_VERSION; c->paused = (uint32_t)I->paused; c->vol = idx ? 100u : (uint32_t)I->vol; c->mode = I->mode; c->out_max_ms = I->max_ms;
        if (I->mode == VP_MODE_AUDIO) { c->out_rate = I->out_rate; c->out_from_ms = I->from_ms; }   /* SOMA_626 */
        if (I->mode == VP_MODE_CODIFICA) { c->enc_w = I->enc[0]; c->enc_h = I->enc[1]; c->enc_qp = I->enc[2]; c->enc_gop = I->enc[3]; c->enc_ach = I->enc[4]; c->enc_kbps = I->enc[5]; }
        if (I->mode == VP_MODE_FRAMES) {                       /* SOMA_622: el primer salto ya va pedido */
            c->max_w = I->max_w; c->cmd = VP_CMD_SEEK; c->cmd_arg = I->start_ms; c->cmd_seq = 1; I->want_gen = 1;
        }
        if (I->mode == VP_MODE_PLAY && idx == 0 && I->start_ms) { c->cmd = VP_CMD_SEEK; c->cmd_arg = I->start_ms; c->cmd_seq = 1; }      /* SOMA_1032: empieza ya en su sitio */
        c->magic = VP_MAGIC;
        struct uexec_spec sp = {0}; sp.may_thr = 2;   /* SOMA_352: entera a cero (max_sockets quedaba con basura de la pila) */
        /* SOMA_864_VIDEO_HILOS: hilos de calculo en los nucleos secundarios para el H.265 (llamada 32). El 2 no exige AVX2: los hilos
         * del video usan SSE, que cada nucleo deja listo al empezar un hilo (smp.c, smp_user_job) */
        sp.sysmask = SYSMASK; sp.nregions = 2; sp.regions[0] = &heap; sp.regions[1] = &sh; sp.regions[2] = sp.regions[3] = 0;
        sp.reserve_frames = 4096;                              /* el monton no crece si quedan menos de 16 MiB libres */
        sp.nucleo_propio = 1;                                  /* SOMA_872_VIDEO_NUCLEO: decodificar en su propio nucleo, si hay de sobra */
        int e = 0;
        pid = -1;                                              /* SOMA_314_PROGZ: se descomprime, se lanza y se libera */
        { struct progz pz; if (progz_abre(PROGZ(vplay), "vplay", &pz) == 0) { pid = usermode_exec_ex(nombre_i(idx), pz.elf, pz.len, 8u * 3600u * 1000u, &sp, &e); progz_cierra(&pz); } }
        if (pid < 0) why = "No se pudo lanzar el reproductor de video (sin procesos libres o memoria)";
        else if (I->gen == my) { I->sh = sh; I->ctrl = c; }
    }
    if (why) { if (I->gen == my) { scopy(I->err, sizeof I->err, why); I->state = VPS_ERROR; } }
    else {
        struct vp_ctrl *c = (struct vp_ctrl *)(uintptr_t)sh.frames[0];
        uint32_t fseq = 0; int feed_dead = 0, reintentos = 0;   /* SOMA_897_VIDEO_ENTERO: un fallo de lectura suelto se reintenta */
        while (I->gen == my) {
            if (!usermode_proc_alive(pid)) {                   /* el proceso ha muerto: un video que rompe el decodificador */
                if (c->state != VP_ST_ENDED) { scopy(I->err, sizeof I->err, "El reproductor de video se ha detenido (video no valido o sin memoria)"); I->state = VPS_ERROR; }
                break;
            }
            if (I->hay_nueva) {                                /* SOMA_1118_SALTOS: otro flujo, con el mismo proceso (vp_abi.h) */
                if (src.close) src.close(src.ctx);
                src = I->nueva; uint32_t ms = I->nueva_ms; I->hay_nueva = 0;
                c->cmd = VP_CMD_FLUJO; c->cmd_arg = ms; uint32_t s = c->cmd_seq + 1; c->cmd_seq = s;
                int v = 0; for (; v < 3000 && c->flujo_visto != s && I->gen == my && usermode_proc_alive(pid); ++v) thread_sleep(1);
                if (I->gen != my) break;
                if (c->flujo_visto != s) { if (usermode_proc_alive(pid)) { scopy(I->err, sizeof I->err, "El reproductor de video no responde"); I->state = VPS_ERROR; break; } continue; }
                fseq = c->want_seq; c->feed_seq = fseq; c->in_base = 0; c->in_end = 0; c->feed_error = 0; c->file_size = 0; I->total = 0; feed_dead = 0; reintentos = 0;
                c->flujo_ok = s; if (!I->hay_nueva) I->cambia = 0;
                continue;
            }
            if (I->mode == VP_MODE_CODIFICA) {                 /* SOMA_631: nada que echar; el que exporta lee y escribe la region */
                if (c->state == VP_ST_ERROR && I->state != VPS_ERROR) {
                    char e[96]; for (uint32_t i = 0; i < sizeof e; ++i) e[i] = c->err[i];
                    e[sizeof e - 1] = 0; scopy(I->err, sizeof I->err, e[0] ? e : "El codificador ha fallado"); I->state = VPS_ERROR;
                }
                thread_sleep(10); continue;
            }
            if (I->mode == VP_MODE_AUDIO) {                    /* extraccion de audio: se recoge lo que haya salido (SOMA_626: tambien la del editor) */
                uint64_t w = c->out_w, r = c->out_r; int bad = 0;
                if (w < r || w - r > VP_OUT_CAP) bad = 1;      /* el proceso no es de fiar */
                while (!bad && r < w) {
                    uint64_t p = r % VP_OUT_CAP, n = w - r; if (n > VP_OUT_CAP - p) n = VP_OUT_CAP - p; if (n > FEED_CHUNK) n = FEED_CHUNK;
                    sh_read(&sh, VP_FR_OFF + p, buf, n);
                    if (I->sink && I->sink(I->sctx, buf, (uint32_t)n) < 0) { scopy(I->err, sizeof I->err, "No se pudo guardar el sonido (sin sitio en el almacen?)"); I->state = VPS_ERROR; bad = 2; break; }
                    r += n; c->out_r = r; I->out_bytes = r;
                    if (I->gen != my) break;
                }
                if (bad) { if (bad == 1) { scopy(I->err, sizeof I->err, "El decodificador de audio ha fallado"); I->state = VPS_ERROR; } break; }
                I->pos_ms = c->out_ms; I->dur_ms = c->dur_ms;
                if (c->state == VP_ST_ERROR) {
                    char e[96]; for (uint32_t i = 0; i < sizeof e; ++i) e[i] = c->err[i];
                    e[sizeof e - 1] = 0; scopy(I->err, sizeof I->err, e[0] ? e : "No se pudo decodificar el sonido"); I->state = VPS_ERROR; break;
                }
                if (c->state == VP_ST_PLAYING && I->state == VPS_LOADING) I->state = VPS_PLAYING;
                if (c->state == VP_ST_ENDED && c->out_r == c->out_w) { I->truncated = c->feed_error != 0; I->pos_ms = c->out_ms; I->state = VPS_ENDED; break; }
            }
            if (c->want_seq != fseq) {                         /* salto: la descarga sigue desde otro sitio */
                fseq = c->want_seq;
                uint64_t o = c->want_off;
                c->in_base = o; c->in_end = o; c->feed_seq = fseq;
                if (feed_dead && (!I->total || o < I->total)) { feed_dead = 0; c->feed_error = 0; }
                reintentos = 0;
            }
            uint64_t end = c->in_end, keep = c->in_keep, total = I->total;
            if (keep > end) keep = end;                        /* el proceso no es de fiar: nunca se escribe fuera del anillo */
            uint64_t room = keep + VP_IN_CAP > end ? keep + VP_IN_CAP - end : 0;
            if (feed_dead || (total && end >= total) || room < 4096) { for (int q = room < 4096 ? 3 : 6; q > 0 && !I->hay_nueva && c->want_seq == fseq; --q) thread_sleep(5); continue; }
            uint32_t want = room > FEED_CHUNK ? FEED_CHUNK : (uint32_t)room;
            uint64_t tot = total;
            int64_t n = src.fetch(src.ctx, end, buf, want, &tot, ferr, sizeof ferr);
            if (I->gen != my) break;
            if (I->hay_nueva) continue;                        /* SOMA_1118_SALTOS: lo que ha llegado es de lo de antes */
            if (tot && !I->total) { I->total = tot; c->file_size = tot; }
            if (c->want_seq != fseq) continue;                 /* ha saltado mientras llegaba: este trozo ya no vale */
            /* SOMA_948_VIDEO_REBOBINA: ha vuelto atras (sin salir de lo que hay) mientras llegaba: escribirlo taparia lo que va a leer */
            if (n > 0 && c->in_keep < keep && c->in_keep + VP_IN_CAP < end + (uint64_t)n) { thread_yield(); continue; }
            if (n > 0) {
                uint64_t done = 0;
                while (done < (uint64_t)n) {                    /* el anillo da la vuelta */
                    uint64_t p = (end + done) % VP_IN_CAP, k = VP_IN_CAP - p; if (k > (uint64_t)n - done) k = (uint64_t)n - done;
                    sh_write(&sh, VP_IN_OFF + p, buf + done, k);
                    done += k;
                }
                c->in_end = end + (uint64_t)n; reintentos = 0;
            } else if (n == 0 && I->total && end >= I->total) { /* fin del archivo */ }
            else if (n == -2) { feed_dead = 1; c->feed_error = 1; }      /* SOMA_1032_VIDEO: se acabo el flujo: lo que hay se ve entero y termina */
            else if (reintentos < 6 && c->state != VP_ST_START && c->state != VP_ST_LOADING) {
                /* SOMA_897_VIDEO_ENTERO: el pendrive ocupado un momento (otra lectura, la busqueda de ROMs...) no deja el video
                 * sin datos para siempre: se vuelve a pedir, cada vez esperando mas (40 ms ... 1,3 s, unos 2,5 s en total) */
                thread_sleep(40u << reintentos); reintentos++;
                continue;
            } else {
                feed_dead = 1; c->feed_error = 1;
                if (c->state == VP_ST_START || c->state == VP_ST_LOADING) { scopy(I->err, sizeof I->err, ferr[0] ? ferr : "No llega el video"); I->state = VPS_ERROR; }
            }
            thread_yield();
        }
        c->quit = 1;
    }
    if (I->gen == my) I->ctrl = 0; else if (I->ctrl == (struct vp_ctrl *)(uintptr_t)(sh.frames ? sh.frames[0] : 0)) I->ctrl = 0;
    if (pid >= 0) {
        for (int w = 0; w < 40 && usermode_proc_alive(pid); ++w) thread_sleep(5);
        if (usermode_proc_alive(pid)) usermode_stop(pid);
        (void)usermode_wait(pid);
    }
    thread_sleep(30);                                          /* la ventana puede estar copiando un fotograma */
    region_free(&heap); region_free(&sh);
    if (buf) kfree(buf);
    if (src.close) src.close(src.ctx);
    if (I->hay_nueva) { I->hay_nueva = 0; if (I->nueva.close) I->nueva.close(I->nueva.ctx); }      /* SOMA_1118_SALTOS: no ha dado tiempo a empezarlo */
    I->alive--;
}

static void stop_i(struct vpi *I)
{
    struct vp_ctrl *c = I->ctrl;
    if (c) c->quit = 1;
    I->ctrl = 0; I->gen++; I->state = VPS_IDLE; I->fseq = 0; I->cambia = 0;
}
static int start_i(struct vpi *I, uint32_t idx, const struct vps_source *src, char *err, uint32_t emax)
{
    stop_i(I);
    for (int w = 0; w < 200 && I->alive > 0; ++w) thread_sleep(10);     /* el anterior suelta el audio y la memoria */
    if (I->alive > 0) { scopy(err, emax, "El reproductor anterior aun no ha terminado"); if (src->close) src->close(src->ctx); return 0; }
    I->src = *src; I->total = 0; I->err[0] = 0; I->state = VPS_LOADING; I->fseq = 0; I->fw = I->fh = 0; I->rgb_seq = 0; I->yuv_ms = 0; I->paused = idx == 0 && I->ini_pausa;
    I->out_bytes = 0; I->pos_ms = I->dur_ms = 0; I->truncated = 0;
    uint32_t my = ++I->gen;
    I->alive++;
    if (!thread_create(nombre_i(idx), vplay_thread, (void *)(uintptr_t)(((uint64_t)idx << 32) | my))) {
        I->alive--; I->state = VPS_ERROR; scopy(I->err, sizeof I->err, "No se pudo crear el hilo del reproductor"); scopy(err, emax, I->err);
        if (src->close) { src->close(src->ctx); }
        return 0;
    }
    return 1;
}

int vps_start(const struct vps_source *src, char *err, uint32_t emax) { PL->mode = VP_MODE_PLAY; PL->max_ms = 0; PL->vol = 100; PL->start_ms = 0; PL->ini_pausa = 0; return start_i(PL, 0, src, err, emax); }
int vps_start_en(const struct vps_source *src, uint32_t ms, int pausa, int vol, char *err, uint32_t emax) { PL->mode = VP_MODE_PLAY; PL->max_ms = 0; PL->vol = vol < 0 ? 0 : vol > 100 ? 100 : vol; PL->start_ms = ms; PL->ini_pausa = pausa != 0; return start_i(PL, 0, src, err, emax); }      /* SOMA_1032_VIDEO */
/* SOMA_1118_SALTOS: el flujo de una pagina empieza en otro sitio, o con otra calidad. Lanzar un proceso para cada salto costaba decenas de milisegundos en el
 * equipo (se descomprime, se reparte su memoria y se abren los decodificadores): sigue el que hay. 0 = no se puede (no hay, o ha fallado): vps_start_en.
 * `src` empieza a contar cuando el hilo suelta la de antes */
int vps_flujo(const struct vps_source *src, uint32_t ms, int pausa, int vol)
{
    struct vp_ctrl *c = PL->ctrl;
    if (!c || PL->alive != 1 || PL->mode != VP_MODE_PLAY || PL->state == VPS_IDLE || PL->state == VPS_ERROR || (c->state == VP_ST_ERROR && !PL->cambia)) return 0;
    if (PL->hay_nueva && PL->nueva.close) PL->nueva.close(PL->nueva.ctx);
    PL->cambia = 1; PL->nueva = *src; PL->nueva_ms = ms;
    PL->paused = pausa != 0; c->paused = (uint32_t)PL->paused; PL->vol = vol < 0 ? 0 : vol > 100 ? 100 : vol; c->vol = (uint32_t)PL->vol;
    PL->hay_nueva = 1; return 1;
}
void vps_stop(void) { stop_i(PL); }
int  vps_active(void) { return PL->state != VPS_IDLE; }
uint32_t vps_gen(void) { return PL->gen; }                              /* SOMA_832_VIDEO_EN_PAGINA */
void vps_pause(int on) { struct vp_ctrl *c = PL->ctrl; PL->paused = on ? 1 : 0; if (c) c->paused = (uint32_t)PL->paused; }
void vps_volumen(int v) { struct vp_ctrl *c = PL->ctrl; PL->vol = v < 0 ? 0 : v > 100 ? 100 : v; if (c) c->vol = (uint32_t)PL->vol; }   /* SOMA_1032_VIDEO */
void vps_seek(uint32_t ms) { struct vp_ctrl *c = PL->ctrl; if (!c) return; c->cmd = VP_CMD_SEEK; c->cmd_arg = ms; c->cmd_seq = c->cmd_seq + 1; }

void vps_get_info(struct vps_info *o)
{
    struct vp_ctrl *c = PL->ctrl;
    __builtin_memset(o, 0, sizeof *o);
    o->state = PL->state; o->paused = PL->paused; o->total_bytes = PL->total;
    scopy(o->err, sizeof o->err, PL->err);
    if (!c || PL->state == VPS_IDLE || PL->state == VPS_ERROR) return;
    if (PL->cambia) { o->state = VPS_LOADING; return; }           /* SOMA_1118_SALTOS: lo que diga es del flujo de antes */
    uint32_t st = c->state;
    if (st == VP_ST_ERROR) {
        char e[96]; for (uint32_t i = 0; i < sizeof e; ++i) e[i] = c->err[i];
        e[sizeof e - 1] = 0;
        o->state = VPS_ERROR; scopy(o->err, sizeof o->err, e[0] ? e : "El video no se puede reproducir");
        return;
    }
    o->state = st == VP_ST_PLAYING ? VPS_PLAYING : st == VP_ST_ENDED ? VPS_ENDED : VPS_LOADING;
    o->pos_ms = c->pos_ms; o->dur_ms = c->dur_ms; o->buffering = c->buffering != 0; o->has_audio = c->has_audio != 0;
    o->w = c->w <= VP_MAX_W ? c->w : 0; o->h = c->h <= VP_MAX_H ? c->h : 0; o->frame_seq = c->frame_seq;
    o->have_bytes = c->in_end; o->frames_shown = c->frames_shown; o->frames_late = c->frames_late; o->errors = c->errors;
    o->simd = c->simd;                                           /* SOMA_863_VIDEO_SIMD */
    if (o->dur_ms && o->pos_ms > o->dur_ms) o->pos_ms = o->dur_ms;
}

static int trae(void)                                            /* el ultimo fotograma, tal como lo de el reproductor. 1 = hay */
{
    struct vp_ctrl *c = PL->ctrl;
    if (c) {
        c->quiere_yuv = PL->yuv_ms && timer_get_uptime_ms() - PL->yuv_ms < 500u;   /* SOMA_1625_VIDEO_GRAFICA */
        uint32_t s = c->frame_seq;
        if (s != PL->fseq) {
            uint32_t fw = c->w, fh = c->h, fq = c->frame_buf, fb = fq & 1u; const int yuv = (fq & VP_FB_YUV) != 0;
            if (fw >= 16 && fh >= 16 && fw <= VP_MAX_W && fh <= VP_MAX_H) {   /* lo que dice el proceso se comprueba siempre */
                if (fw * fh > PL->frame_px) {                           /* SOMA_580: el bufer, del tamano del video (hasta 1080p) */
                    if (PL->frame) kfree(PL->frame);
                    PL->frame = (uint32_t *)kmalloc((size_t)fw * fh * 4u); PL->frame_px = PL->frame ? fw * fh : 0;
                    PL->fseq = 0; PL->fw = PL->fh = 0;
                }
                if (PL->frame) {
                    sh_read(&PL->sh, VP_FR_OFF + (uint64_t)fb * VP_FR_BYTES, (uint8_t *)PL->frame, yuv ? (uint64_t)fw * fh + 2ull * ((fw + 1u) / 2u) * ((fh + 1u) / 2u) : (uint64_t)fw * fh * 4u);
                    PL->fw = fw; PL->fh = fh; PL->fseq = s; PL->fyuv = yuv;
                }
            }
        }
    }
    return PL->fseq && PL->fw;
}
const uint8_t *vps_frame_yuv(uint32_t *w, uint32_t *h, uint32_t *seq)   /* SOMA_1625_VIDEO_GRAFICA */
{
    PL->yuv_ms = timer_get_uptime_ms();
    if (!trae() || !PL->fyuv) return 0;
    *w = PL->fw; *h = PL->fh; *seq = PL->fseq;
    return (const uint8_t *)PL->frame;
}
const uint32_t *vps_frame(uint32_t *w, uint32_t *h, uint32_t *seq)
{
    if (!trae()) return 0;
    const uint32_t W = PL->fw, H = PL->fh;
    *w = W; *h = H; *seq = PL->fseq;
    if (!PL->fyuv) return PL->frame;
    /* SOMA_1625: el ultimo vino sin colores (se acaba de salir de la pantalla completa, o una captura): se le ponen aqui, una vez */
    if (PL->rgb_seq == PL->fseq && PL->frame_rgb) return PL->frame_rgb;
    if (W * H > PL->frame_rgb_px) { if (PL->frame_rgb) kfree(PL->frame_rgb); PL->frame_rgb = (uint32_t *)kmalloc((size_t)W * H * 4u); PL->frame_rgb_px = PL->frame_rgb ? W * H : 0; }
    if (!PL->frame_rgb) return 0;
    for (uint32_t y = 0; y < H; y++) for (uint32_t x = 0; x < W; x++) PL->frame_rgb[y * W + x] = pv_punto((const uint8_t *)PL->frame, (int)W, (int)H, (int)x, (int)y);
    PL->rgb_seq = PL->fseq;
    return PL->frame_rgb;
}

/* ---- SOMA_253: extraccion del audio */
int vpx_start(const struct vps_source *src, uint32_t max_ms, vpx_sink_fn sink, void *sctx, char *err, uint32_t emax)
{
    EX->mode = VP_MODE_AUDIO; EX->max_ms = max_ms; EX->sink = sink; EX->sctx = sctx; EX->out_rate = 0; EX->from_ms = 0;
    return start_i(EX, 1, src, err, emax);
}
void vpx_stop(void)                                            /* espera (hasta 2 s) a que el hilo suelte el sumidero y la memoria */
{
    stop_i(EX);
    for (int w = 0; w < 200 && EX->alive > 0; ++w) thread_sleep(10);
}
void vpx_get_info(struct vpx_info *o)
{
    __builtin_memset(o, 0, sizeof *o);
    o->state = EX->state; o->pos_ms = EX->pos_ms; o->dur_ms = EX->dur_ms; o->out_bytes = EX->out_bytes;
    o->total_bytes = EX->total; o->truncated = EX->truncated;
    struct vp_ctrl *c = EX->ctrl; if (c) o->have_bytes = c->in_end;
    scopy(o->err, sizeof o->err, EX->err);
}

/* ---- SOMA_626_MONTAJE_SONIDO: el sonido para el editor (estereo a "rate" desde "desde_ms"; cualquier formato con sonido) */
int vpa_start(const struct vps_source *src, uint32_t rate, uint32_t desde_ms, uint32_t max_ms, vpx_sink_fn sink, void *sctx, char *err, uint32_t emax)
{
    SO->mode = VP_MODE_AUDIO; SO->max_ms = max_ms; SO->sink = sink; SO->sctx = sctx; SO->out_rate = rate ? rate : 48000u; SO->from_ms = desde_ms;
    return start_i(SO, 2 + VPF_N, src, err, emax);
}
void vpa_stop(void) { stop_i(SO); for (int w = 0; w < 200 && SO->alive > 0; ++w) thread_sleep(10); }
void vpa_get_info(struct vpx_info *o)
{
    __builtin_memset(o, 0, sizeof *o);
    o->state = SO->state; o->pos_ms = SO->pos_ms; o->dur_ms = SO->dur_ms; o->out_bytes = SO->out_bytes;
    o->total_bytes = SO->total; o->truncated = SO->truncated;
    struct vp_ctrl *c = SO->ctrl; if (c) o->have_bytes = c->in_end;
    scopy(o->err, sizeof o->err, SO->err);
}

/* ---- SOMA_622_MONTAJE_DECOD: fotogramas para el editor de video */
static struct vpi *fr_i(int k) { return k >= 0 && k < VPF_N ? &V[2 + k] : 0; }
int vpf_start(int k, const struct vps_source *src, uint32_t max_w, uint32_t start_ms, char *err, uint32_t emax)
{
    struct vpi *I = fr_i(k);
    if (!I) { scopy(err, emax, "Instancia de fotogramas no valida"); if (src->close) src->close(src->ctx); return 0; }
    I->mode = VP_MODE_FRAMES; I->max_ms = 0; I->max_w = max_w > VP_MAX_W ? VP_MAX_W : max_w; I->start_ms = start_ms; I->want_gen = 0;
    return start_i(I, (uint32_t)(2 + k), src, err, emax);
}
void vpf_stop(int k)
{
    struct vpi *I = fr_i(k); if (!I) return;
    stop_i(I);
}
int vpf_seek(int k, uint32_t ms)
{
    struct vpi *I = fr_i(k); if (!I) return 0;
    struct vp_ctrl *c = I->ctrl;
    if (!c) return 0;
    c->cmd = VP_CMD_SEEK; c->cmd_arg = ms; uint32_t s = c->cmd_seq + 1; c->cmd_seq = s; I->want_gen = s;
    return 1;
}
int vpf_next(int k, uint32_t *dst, uint32_t dst_px, uint32_t *w, uint32_t *h, uint32_t *pts_ms)
{
    struct vpi *I = fr_i(k); if (!I) return -2;
    if (I->state == VPS_ERROR) return -2;
    struct vp_ctrl *c = I->ctrl;
    if (!c) return I->state == VPS_IDLE ? -2 : 0;               /* aun arrancando */
    if (c->state == VP_ST_ERROR) {
        char e[96]; for (uint32_t i = 0; i < sizeof e; ++i) e[i] = c->err[i];
        e[sizeof e - 1] = 0; scopy(I->err, sizeof I->err, e[0] ? e : "No se puede decodificar el video"); I->state = VPS_ERROR;
        return -2;
    }
    if (c->state == VP_ST_PLAYING && I->state == VPS_LOADING) I->state = VPS_PLAYING;
    uint32_t gen = I->want_gen;
    if (c->cmd_ack != gen) return 0;                              /* el salto aun no se ha atendido */
    uint32_t s = c->frame_seq;
    if (s != c->frame_ack) {
        if (c->frame_gen != gen) { c->frame_ack = s; return 0; } /* de un salto anterior: fuera */
        uint32_t fw = c->w, fh = c->h, fb = c->frame_buf & 1u;    /* lo que dice el proceso se comprueba siempre */
        if (fw < 16 || fh < 16 || fw > VP_MAX_W || fh > VP_MAX_H) { scopy(I->err, sizeof I->err, "El decodificador ha dado un fotograma no valido"); I->state = VPS_ERROR; return -2; }
        if ((uint64_t)fw * fh > dst_px) { scopy(I->err, sizeof I->err, "El fotograma no cabe en el bufer"); I->state = VPS_ERROR; return -2; }
        sh_read(&I->sh, VP_FR_OFF + (uint64_t)fb * VP_FR_BYTES, (uint8_t *)dst, (uint64_t)fw * fh * 4u);
        *w = fw; *h = fh; *pts_ms = c->frame_pts_ms;
        I->pos_ms = c->frame_pts_ms; I->dur_ms = c->dur_ms;
        c->frame_ack = s;
        return 1;
    }
    if (c->state == VP_ST_ENDED) { I->state = VPS_ENDED; return -1; }
    return 0;
}
void vpf_get_info(int k, struct vps_info *o)
{
    __builtin_memset(o, 0, sizeof *o);
    struct vpi *I = fr_i(k); if (!I) return;
    o->state = I->state; o->total_bytes = I->total; scopy(o->err, sizeof o->err, I->err);
    struct vp_ctrl *c = I->ctrl;
    if (c) { o->pos_ms = c->pos_ms; o->dur_ms = c->dur_ms; o->w = c->w <= VP_MAX_W ? c->w : 0; o->h = c->h <= VP_MAX_H ? c->h : 0; o->have_bytes = c->in_end; o->frames_shown = c->frames_shown; o->errors = c->errors; }
}

/* ================================================================== SOMA_631_MONTAJE_RING3: codificar en ring 3 */
static uint8_t *co_reg; static uint32_t co_cap;               /* un registro (el mayor: una trama H.264) */
static uint64_t co_job_bytes, co_pix, co_ms_espera_k;
static int nulo_fetch_dummy;
static int64_t nulo_fetch(void *ctx, uint64_t off, uint8_t *b, uint32_t max, uint64_t *total, char *err, uint32_t emax) { (void)ctx; (void)off; (void)b; (void)max; *total = 1; (void)err; (void)emax; return 0; }
const char *vpc_error(void) { return CO->err[0] ? CO->err : "El codificador ha fallado"; }
static int co_falla(const char *m) { if (CO->state != VPS_ERROR) { scopy(CO->err, sizeof CO->err, m); CO->state = VPS_ERROR; } return -1; }
static int co_vivo(void)
{
    if (CO->state == VPS_ERROR) return 0;
    struct vp_ctrl *c = CO->ctrl;
    if (!c || CO->alive <= 0) { co_falla("El codificador se ha detenido"); return 0; }
    if (c->state == VP_ST_ERROR) {
        char e[96]; for (uint32_t i = 0; i < sizeof e; ++i) e[i] = c->err[i];
        e[sizeof e - 1] = 0; co_falla(e[0] ? e : "El codificador ha fallado"); return 0;
    }
    return 1;
}
int vpc_abre(uint32_t w, uint32_t h, uint32_t qp, uint32_t gop, uint32_t ach, uint32_t kbps, uint8_t *sps, uint32_t *sps_n, uint8_t *pps, uint32_t *pps_n, uint8_t asc[2], char *err, uint32_t emax)
{
    co_pix = (uint64_t)w * h;
    co_job_bytes = co_pix * 4u + (uint64_t)VPC_AU_MAX * 1024u * 2u * 2u;
    if (w < 16 || h < 16 || w > VP_MAX_W || h > VP_MAX_W || ach > 2 || co_job_bytes > VP_FR_BYTES)   /* vertical: hasta 1080x1920 (cuenta el area) */ { scopy(err, emax, "Ese tama\xc3\xb1o no se puede codificar"); return -1; }
    if (co_reg) { kfree(co_reg); co_reg = 0; }
    co_cap = h264e_max_trama(w, h) + 16u;                        /* el mayor registro: una trama H.264 */
    co_reg = (uint8_t *)kmalloc(co_cap);
    if (!co_reg) { scopy(err, emax, "Sin memoria para exportar"); return -1; }
    CO->mode = VP_MODE_CODIFICA; CO->max_ms = 0; CO->enc[0] = w; CO->enc[1] = h; CO->enc[2] = qp; CO->enc[3] = gop; CO->enc[4] = ach; CO->enc[5] = kbps;
    CO->enc_bytes = co_job_bytes; co_ms_espera_k = 0;
    struct vps_source src = { nulo_fetch, 0, &nulo_fetch_dummy };
    if (!start_i(CO, 3 + VPF_N, &src, err, emax)) return -1;
    for (int t = 0; t < 1000; ++t) {                              /* hasta 10 s: lanzar, reservar y preparar */
        struct vp_ctrl *c = CO->ctrl;
        if (CO->state == VPS_ERROR || (c && c->state == VP_ST_ERROR)) break;
        if (c && c->enc_listo) {
            uint32_t a = c->enc_sps_n, b = c->enc_pps_n;           /* lo que dice el proceso se comprueba siempre */
            if (a < 4 || a > sizeof c->enc_sps || b < 2 || b > sizeof c->enc_pps) break;
            for (uint32_t i = 0; i < a; ++i) sps[i] = c->enc_sps[i];
            for (uint32_t i = 0; i < b; ++i) pps[i] = c->enc_pps[i];
            *sps_n = a; *pps_n = b; asc[0] = c->enc_asc[0]; asc[1] = c->enc_asc[1];
            CO->state = VPS_PLAYING;
            return 0;
        }
        thread_sleep(10);
    }
    (void)co_vivo();
    scopy(err, emax, CO->state == VPS_ERROR ? CO->err : "El codificador no arranca");
    vpc_cierra(0, 0, 0, 0);
    return -1;
}
int vpc_vacia(vpc_sumidero s, void *ctx)
{
    struct vp_ctrl *c = CO->ctrl; if (!c) return co_falla("El codificador se ha detenido");
    uint64_t w = c->out_w, r = c->out_r;
    if (w < r || w - r > VP_IN_CAP || ((w - r) & 15u)) return co_falla("El codificador ha dado datos no validos");
    while (r < w) {
        struct vpc_reg g; uint8_t *gb = (uint8_t *)&g;
        for (uint32_t i = 0; i < 16; ++i) { uint64_t p = (r + i) % VP_IN_CAP; sh_read(&CO->sh, VP_IN_OFF + p, gb + i, 1); }
        uint64_t total = 16u + (((uint64_t)g.len + 15u) & ~15ull);
        if (g.magic != VPC_MAGIC || (g.tipo != VPC_VIDEO && g.tipo != VPC_AUDIO) || 16u + (uint64_t)g.len > co_cap || total > w - r)
            return co_falla("El codificador ha dado datos no validos");
        uint64_t hecho = 0, o = r + 16u;
        while (hecho < g.len) {
            uint64_t p = (o + hecho) % VP_IN_CAP, k = VP_IN_CAP - p; if (k > g.len - hecho) k = g.len - hecho;
            sh_read(&CO->sh, VP_IN_OFF + p, co_reg + hecho, k); hecho += k;
        }
        if (s && s(ctx, (int)g.tipo, co_reg, g.len, g.clave ? 1 : 0) != 0) return co_falla("No cabe en el disco");
        r += total; c->out_r = r;
    }
    return 0;
}
int vpc_trabajo(const uint32_t *rgb, const int16_t *pcm, uint32_t nau, int clave, vpc_sumidero s, void *ctx, const volatile int *cancela)
{
    if (nau > VPC_AU_MAX || (nau && !CO->enc[4])) return co_falla("Trabajo no valido");
    for (;;) {                                                    /* sitio: como mucho dos en vuelo */
        if (!co_vivo()) return -1;
        if (cancela && *cancela) return -2;
        struct vp_ctrl *c = CO->ctrl;
        if (vpc_vacia(s, ctx) != 0) return -1;
        if (c->job_seq - c->job_ack < 2u) break;
        uint64_t t0 = timer_get_uptime_ms(); thread_sleep(8); co_ms_espera_k += timer_get_uptime_ms() - t0;
    }
    struct vp_ctrl *c = CO->ctrl;
    uint32_t n = c->job_seq + 1u, b = n & 1u; uint64_t base = VP_FR_OFF + (uint64_t)b * VP_FR_BYTES;
    if (rgb) sh_write(&CO->sh, base, (const uint8_t *)rgb, co_pix * 4u);
    if (nau) sh_write(&CO->sh, base + co_pix * 4u, (const uint8_t *)pcm, (uint64_t)nau * 1024u * CO->enc[4] * 2u);
    c->job_vid[b] = rgb ? 1u : 0u; c->job_clave[b] = clave ? 1u : 0u; c->job_nau[b] = nau;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    c->job_seq = n;
    return 0;
}
void vpc_estad(uint32_t *cod, uint32_t *espera_p, uint32_t *espera_k) { struct vp_ctrl *c = CO->ctrl; *cod = c ? c->enc_ms_cod : 0; *espera_p = c ? c->enc_ms_espera : 0; *espera_k = (uint32_t)co_ms_espera_k; }
int vpc_cierra(int fin, vpc_sumidero s, void *ctx, const volatile int *cancela)
{
    int r = 0;
    if (fin) {
        for (;;) {
            if (!co_vivo()) { r = -1; break; }
            if (cancela && *cancela) { r = -2; break; }
            if (vpc_vacia(s, ctx) != 0) { r = -1; break; }
            struct vp_ctrl *c = CO->ctrl;
            if (c->job_ack == c->job_seq && c->out_r == c->out_w) break;
            thread_sleep(1);
        }
    }
    stop_i(CO);
    for (int w = 0; w < 200 && CO->alive > 0; ++w) thread_sleep(10);
    if (co_reg) { kfree(co_reg); co_reg = 0; }
    return r;
}
