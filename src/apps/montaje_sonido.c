/* SOMA_626_MONTAJE_SONIDO: el sonido del editor de video (ver montaje_sonido.h) */
#include <stdint.h>
#include <stddef.h>
#include "montaje_sonido.h"
#include "montaje.h"
#include "montaje_core.h"
#include "audio_sys.h"
#include "mem.h"
#include "thread.h"
#include "console.h"
#include "../lang/soma_str.h"
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#include "idt.h"
#endif

#ifdef MONTAJE_VIDEO
#define CH_F      32768u                         /* muestras (estereo) por trozo: 128 KiB */
#define MAX_TROZOS 4096u                         /* 46 minutos por archivo */
#define N_ENT     24
#define TOPE_BYTES (448ull << 20)                /* lo que puede ocupar todo el almacen */
#define PICO_F    512u
struct trozo { int16_t pcm[CH_F * 2]; uint8_t pico[CH_F / PICO_F]; };
struct ent {
    char ruta[MJ_RUTA];
    volatile uint8_t estado;                     /* 0 libre, 1 pendiente, 2 decodificando, 3 listo, 4 sin sonido o error */
    uint32_t desde_ms, hasta_ms;                 /* tramo pedido del archivo (hasta 0 = hasta el final) */
    uint64_t desde_f; volatile uint64_t n_f;     /* muestras decodificadas desde desde_f */
    struct trozo **t; uint32_t nt;
    uint32_t dur_ms;                             /* del archivo, segun el decodificador */
    uint32_t parcial;                            /* bytes de una muestra a medias (el sumidero no tiene por que cortar en 4) */
    uint8_t medio[4];
    uint64_t usado;
    char err[96];
};
static struct ent S[N_ENT];
static volatile int cerrojo;                     /* el almacen: la mezcla y los picos leen; el hilo libera */
static void toma(void) { while (__sync_lock_test_and_set(&cerrojo, 1)) thread_sleep(1); }
static void deja(void) { __sync_lock_release(&cerrojo); }
static volatile int vivo, mirar; static volatile uint32_t sver = 1;
static uint64_t bytes_tot;

static int scmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
static void scp(char *d, uint32_t n, const char *s) { uint32_t i = 0; for (; s[i] && i + 1 < n; i++) d[i] = s[i]; d[i] = 0; }
static struct ent *busca(const char *ruta) { for (int i = 0; i < N_ENT; i++) if (S[i].estado && !scmp(S[i].ruta, ruta)) return &S[i]; return 0; }
static void libera(struct ent *e)
{
    if (e->t) { for (uint32_t i = 0; i < e->nt; i++) if (e->t[i]) { kfree(e->t[i]); bytes_tot -= sizeof(struct trozo); } kfree(e->t); }
    e->t = 0; e->nt = 0; e->n_f = 0; e->estado = 0;
}

/* lo que necesita un proyecto: por archivo, el tramo [lo, hi) en ms (hi 0 = hasta el final) */
struct nec { const char *ruta; uint32_t lo, hi; };
static char extra[MJ_RUTA];                      /* SOMA_629: un archivo que pide el montaje automatico (entero), aunque no este en el proyecto */
static uint32_t necesita(const struct mj_proy *p, struct nec *n, uint32_t max)
{
    uint32_t k = 0;
    if (extra[0] && max) { n[0].ruta = extra; n[0].lo = 0; n[0].hi = 0; k = 1; }
    for (uint32_t i = 0; i < p->n + p->nm; i++) {
        const char *r; uint32_t lo, hi;
        if (i < p->n) { const struct mj_clip *c = &p->c[i]; if (c->tipo != MJ_VIDEO) continue; r = c->ruta; lo = c->ent; hi = c->sal; }
        else { const struct mj_musica *m = &p->m[i - p->n]; r = m->ruta; lo = m->ent; hi = 0; }
        lo = lo > 1000u ? lo - 1000u : 0; if (hi) hi += 1000u;
        uint32_t j = 0; for (; j < k; j++) if (!scmp(n[j].ruta, r)) break;
        if (j < k) { if (lo < n[j].lo) n[j].lo = lo; if (!hi || !n[j].hi) n[j].hi = 0; else if (hi > n[j].hi) n[j].hi = hi; }
        else if (k < max) { n[k].ruta = r; n[k].lo = lo; n[k].hi = hi; k++; }
    }
    return k;
}
static int cubre(const struct ent *e, const struct nec *n)
{
    if (e->desde_ms > n->lo) return 0;
    if (!e->hasta_ms) return 1;
    if (!n->hi) return 0;
    return e->hasta_ms >= n->hi || (e->dur_ms && e->hasta_ms >= e->dur_ms);
}

/* ---- decodificar: el sumidero va metiendo en trozos */
static struct ent *dec;
static int sumidero(void *ctx, const uint8_t *pcm, uint32_t n)
{
    struct ent *e = (struct ent *)ctx;
    while (n) {
        if (e->parcial || n < 4) { while (n && e->parcial < 4) { e->medio[e->parcial++] = *pcm++; n--; } if (e->parcial < 4) return 0; }
        const uint8_t *m; uint32_t cuantas;
        if (e->parcial == 4) { m = e->medio; cuantas = 1; e->parcial = 0; }
        else { m = pcm; cuantas = n / 4u; }
        for (uint32_t i = 0; i < cuantas; ) {
            uint64_t f = e->n_f; uint32_t ti = (uint32_t)(f / CH_F), off = (uint32_t)(f % CH_F);
            if (ti >= MAX_TROZOS) return 0;                         /* mas de 46 min: el resto, en silencio */
            if (ti >= e->nt) {
                if (bytes_tot + sizeof(struct trozo) > TOPE_BYTES) return -1;
                struct trozo *t = (struct trozo *)kmalloc(sizeof *t); if (!t) return -1;
                for (uint32_t z = 0; z < CH_F / PICO_F; z++) t->pico[z] = 0;
                e->t[ti] = t; e->nt = ti + 1; bytes_tot += sizeof *t;
            }
            struct trozo *t = e->t[ti];
            uint32_t k = CH_F - off; if (k > cuantas - i) k = cuantas - i;
            const int16_t *s = (const int16_t *)(const void *)(m + (size_t)i * 4u);
            for (uint32_t j = 0; j < k; j++) {
                int16_t l = s[2 * j], r = s[2 * j + 1];
                t->pcm[2 * (off + j)] = l; t->pcm[2 * (off + j) + 1] = r;
                uint32_t a = (uint32_t)(l < 0 ? -(int32_t)l : l), b = (uint32_t)(r < 0 ? -(int32_t)r : r); if (b > a) a = b;
                uint8_t pk = (uint8_t)(a >> 7 > 255 ? 255 : a >> 7); uint8_t *pp = &t->pico[(off + j) / PICO_F]; if (pk > *pp) *pp = pk;
            }
            i += k; e->n_f = f + k;
        }
        if (m == e->medio) continue;
        pcm += (size_t)cuantas * 4u; n -= cuantas * 4u;
    }
    return 0;
}
static void decodifica(struct ent *e)
{
    struct vps_source src; char err[128]; err[0] = 0;
    e->n_f = 0; e->nt = 0; e->parcial = 0; e->err[0] = 0; e->desde_f = (uint64_t)e->desde_ms * 48u;
    if (!e->t) { e->t = (struct trozo **)kmalloc(MAX_TROZOS * sizeof *e->t); if (!e->t) { scp(e->err, sizeof e->err, "Sin memoria"); e->estado = 4; return; } }
    if (!montaje_fuente(e->ruta, &src, 0, err, sizeof err)) { scp(e->err, sizeof e->err, err); e->estado = 4; return; }
    uint32_t max = e->hasta_ms > e->desde_ms ? e->hasta_ms - e->desde_ms : 0;
    if (!vpa_start(&src, 48000u, e->desde_ms, max, sumidero, e, err, sizeof err)) { scp(e->err, sizeof e->err, err); e->estado = 4; return; }
    struct vpx_info in; uint64_t ult = 0, quieto = timer_get_uptime_ms();
    for (;;) {
        thread_sleep(20);
        vpa_get_info(&in);
        if (in.dur_ms) e->dur_ms = in.dur_ms;
        if (in.state == VPS_ENDED || in.state == VPS_ERROR || in.state == VPS_IDLE) break;
        if (e->n_f != ult) { ult = e->n_f; quieto = timer_get_uptime_ms(); sver++; }
        else if (timer_get_uptime_ms() - quieto > 20000u) { scp(e->err, sizeof e->err, "El decodificador de sonido no avanza"); break; }
    }
    vpa_stop();
    if (in.state == VPS_ERROR && !e->n_f) { scp(e->err, sizeof e->err, in.err[0] ? in.err : "Sin sonido"); e->estado = 4; }
    else { if (!e->dur_ms) e->dur_ms = (uint32_t)((e->desde_f + e->n_f) / 48u); e->estado = 3; }
    sver++;
    char l[300]; uint32_t q = 0;
    soma_str_put(l, sizeof l, &q, "[MONTAJE] sonido "); soma_str_put(l, sizeof l, &q, e->ruta);
    if (e->estado == 3) { soma_str_put(l, sizeof l, &q, ": "); soma_str_put_dec(l, sizeof l, &q, (uint32_t)(e->n_f / 48u)); soma_str_put(l, sizeof l, &q, " ms\n"); }
    else { soma_str_put(l, sizeof l, &q, ": "); soma_str_put(l, sizeof l, &q, e->err); soma_str_put(l, sizeof l, &q, "\n"); }
    kprint(l);
}
/* el resultado en el proyecto: los videos sin sonido no bajan la musica; la musica sabe cuanto dura */
static void anota(const struct ent *e)
{
    struct mj_proy *p = montaje_proyecto();
    for (uint32_t i = 0; i < p->n; i++) if (!scmp(p->c[i].ruta, e->ruta)) p->c[i].nosnd = e->estado == 4;
    for (uint32_t i = 0; i < p->nm; i++) if (!scmp(p->m[i].ruta, e->ruta) && e->estado == 3 && e->dur_ms && p->m[i].fuente_ms != e->dur_ms) p->m[i].fuente_ms = e->dur_ms;
}

static struct mj_proy *H;                        /* copia del proyecto para el hilo */
static void hilo(void *arg)
{
    (void)arg;
    static struct nec N[MJ_MAX + MJ_MUS_MAX];
    while (vivo) {
        if (!mirar) { thread_sleep(60); continue; }
        mirar = 0;
        *H = *montaje_proyecto();
        uint32_t nn = necesita(H, N, MJ_MAX + MJ_MUS_MAX);
        /* lo que falta o no llega: pendiente */
        for (uint32_t k = 0; k < nn; k++) {
            struct ent *e = busca(N[k].ruta);
            if (e && (e->estado == 4 || cubre(e, &N[k]))) { e->usado = timer_get_uptime_ms(); anota(e); continue; }
            if (e && e->estado == 3) {                           /* hay que ampliar el tramo: se vuelve a decodificar */
                toma(); uint32_t lo = e->desde_ms < N[k].lo ? e->desde_ms : N[k].lo, hi = (!e->hasta_ms || !N[k].hi) ? 0 : e->hasta_ms > N[k].hi ? e->hasta_ms : N[k].hi;
                libera(e); scp(e->ruta, sizeof e->ruta, N[k].ruta); e->desde_ms = lo; e->hasta_ms = hi; e->estado = 1; deja();
                continue;
            }
            if (e) continue;                                     /* pendiente o en ello */
            int libre = -1; uint64_t viejo = ~0ull;
            for (int i = 0; i < N_ENT; i++) { if (!S[i].estado) { libre = i; break; } }
            if (libre < 0) for (int i = 0; i < N_ENT; i++) {      /* el que hace mas que no se usa y no esta en el proyecto */
                int usa = 0; for (uint32_t j = 0; j < nn; j++) if (!scmp(N[j].ruta, S[i].ruta)) usa = 1;
                if (!usa && S[i].estado != 2 && S[i].usado < viejo) { viejo = S[i].usado; libre = i; }
            }
            if (libre < 0) continue;
            toma(); libera(&S[libre]); deja();
            struct ent *n = &S[libre]; scp(n->ruta, sizeof n->ruta, N[k].ruta); n->desde_ms = N[k].lo; n->hasta_ms = N[k].hi; n->dur_ms = 0; n->usado = timer_get_uptime_ms(); n->estado = 1;
        }
        /* si se pasa del tope: fuera lo que no usa el proyecto */
        while (bytes_tot > TOPE_BYTES * 3 / 4) {
            int v = -1; uint64_t viejo = ~0ull;
            for (int i = 0; i < N_ENT; i++) if (S[i].estado == 3 || S[i].estado == 4) {
                int usa = 0; for (uint32_t j = 0; j < nn; j++) if (!scmp(N[j].ruta, S[i].ruta)) usa = 1;
                if (!usa && S[i].usado < viejo) { viejo = S[i].usado; v = i; }
            }
            if (v < 0) break;
            toma(); libera(&S[v]); deja();
        }
        /* decodificar los pendientes, de uno en uno */
        for (int i = 0; i < N_ENT && vivo; i++) if (S[i].estado == 1) {
            S[i].estado = 2; dec = &S[i];
            decodifica(&S[i]);
            dec = 0; anota(&S[i]);
            mirar = 1;                                           /* el proyecto puede haber cambiado mientras */
            break;
        }
    }
}
void montaje_sonido_despierta(void)
{
    mirar = 1;
    if (!vivo) {
        if (!H) H = (struct mj_proy *)kmalloc(sizeof *H);
        if (!H) return;
        vivo = 1;
        struct tcb *th = thread_create("montaje_sonido", hilo, 0);
        if (th) thread_set_prio(th, PRIO_FONDO); else vivo = 0;   /* SOMA_950: la onda, por detras: antes la imagen */
    }
}
int montaje_sonido_listo(const struct mj_proy *p, uint32_t *hechos, uint32_t *total)
{
    static struct nec N[MJ_MAX + MJ_MUS_MAX];
    uint32_t nn = necesita(p, N, MJ_MAX + MJ_MUS_MAX), h = 0;
    for (uint32_t k = 0; k < nn; k++) { struct ent *e = busca(N[k].ruta); if (e && (e->estado == 4 || (e->estado == 3 && cubre(e, &N[k])))) h++; }
    if (hechos) *hechos = h;
    if (total) *total = nn;
    if (h < nn) montaje_sonido_despierta();
    return h == nn;
}
static const int16_t *fuente(void *u, const char *ruta, uint64_t m, uint32_t *n)
{
    (void)u;
    struct ent *e = busca(ruta);
    if (!e || e->estado != 3) { *n = 4096; return 0; }
    if (m < e->desde_f) { uint64_t k = e->desde_f - m; *n = k > 4096 ? 4096 : (uint32_t)k; return 0; }
    uint64_t r = m - e->desde_f;
    if (r >= e->n_f) { *n = 4096; return 0; }
    uint32_t ti = (uint32_t)(r / CH_F), off = (uint32_t)(r % CH_F);
    uint64_t k = CH_F - off; if (k > e->n_f - r) k = e->n_f - r;
    *n = (uint32_t)k;
    return e->t[ti]->pcm + 2u * off;
}
void montaje_sonido_mezcla(const struct mj_proy *p, uint64_t f0, uint32_t n, int16_t *out)
{
    toma(); mj_mezcla(p, f0, n, out, fuente, 0); deja();
}
int montaje_sonido_pico(const char *ruta, uint32_t desde_ms, uint32_t hasta_ms)
{
    toma();
    struct ent *e = busca(ruta); int r = -1;
    if (e && e->estado == 4) r = -2;
    else if (e && (e->estado == 2 || e->estado == 3) && e->t) {
        uint64_t a = (uint64_t)desde_ms * 48u, b = (uint64_t)hasta_ms * 48u, nf = e->n_f;
        if (b <= a) b = a + 1;
        if (a >= e->desde_f && a < e->desde_f + nf) {
            uint64_t i0 = (a - e->desde_f) / PICO_F, i1 = (b - e->desde_f + PICO_F - 1) / PICO_F, lim = nf / PICO_F;
            if (i1 > lim) i1 = lim;
            r = 0;
            for (uint64_t i = i0; i < i1 || i == i0; i++) { if (i >= lim + 1) break; struct trozo *t = e->t[i / (CH_F / PICO_F)]; if (!t) break; int v = t->pico[i % (CH_F / PICO_F)]; if (v > r) r = v; }
        }
    }
    deja();
    return r;
}
/* SOMA_629_MONTAJE_IA: la envolvente (un pico cada 512 muestras) de un archivo entero; espera a que este decodificado */
int montaje_sonido_envolvente(const char *ruta, uint8_t *dst, uint32_t max, uint32_t *n, uint32_t *dur_ms, uint32_t espera_ms)
{
    scp(extra, sizeof extra, ruta); mirar = 1; montaje_sonido_despierta();
    uint64_t t0 = timer_get_uptime_ms(); int r = -1;
    *n = 0; *dur_ms = 0;
    while (timer_get_uptime_ms() - t0 < espera_ms) {
        toma();
        struct ent *e = busca(ruta);
        if (e && e->estado == 4) { deja(); break; }
        if (e && e->estado == 3 && !e->desde_ms) {
            uint64_t np = e->n_f / PICO_F; uint32_t k = 0;
            for (uint64_t i = 0; i < np && k < max; i++) { struct trozo *t = e->t[i / (CH_F / PICO_F)]; if (!t) break; dst[k++] = t->pico[i % (CH_F / PICO_F)]; }
            *n = k; *dur_ms = e->dur_ms ? e->dur_ms : (uint32_t)(e->n_f / 48u); r = 0; deja(); break;
        }
        deja();
        thread_sleep(50);
    }
    extra[0] = 0;
    return r;
}
int montaje_sonido_hay(const struct mj_proy *p)
{
    for (uint32_t i = 0; i < p->n; i++) if (mj_vol_clip(&p->c[i])) { struct ent *e = busca(p->c[i].ruta); if (!e || e->estado != 4) return 1; }
    return p->nm > 0;
}
uint32_t montaje_sonido_version(void) { return sver; }
uint32_t montaje_sonido_dur(const char *ruta) { struct ent *e = busca(ruta); return e && e->estado == 3 ? e->dur_ms : 0; }
void montaje_sonido_estado(char *out, uint32_t max)
{
    uint32_t p = 0; out[0] = 0;
    soma_str_put(out, max, &p, "Sonido: "); soma_str_put_dec(out, max, &p, (uint32_t)(bytes_tot >> 20)); soma_str_put(out, max, &p, " MB en memoria\n");
    static const char *const EST[5] = { "", "pendiente", "decodificando", "listo", "sin sonido" };
    for (int i = 0; i < N_ENT; i++) if (S[i].estado) {
        soma_str_put(out, max, &p, "  "); soma_str_put(out, max, &p, EST[S[i].estado]); soma_str_put(out, max, &p, "  ");
        soma_str_put_dec(out, max, &p, (uint32_t)(S[i].n_f / 48u)); soma_str_put(out, max, &p, " ms  "); soma_str_put(out, max, &p, S[i].ruta);
        if (S[i].estado == 4) { soma_str_put(out, max, &p, "  ("); soma_str_put(out, max, &p, S[i].err); soma_str_put(out, max, &p, ")"); }
        soma_str_put(out, max, &p, "\n");
    }
}

/* ---- el sonido de la vista previa: un hilo que vive mientras haga falta. toca/calla solo cambian variables (no bloquean la ventana):
 * cada toca sube o_gen y el hilo vuelve a empezar desde o_desde; calla lo para y suelta la tarjeta */
static volatile int o_vivo, o_jugar, o_reloj; static volatile uint32_t o_gen, o_desde, o_ms;
static void oido(void *arg)
{
    (void)arg;
    static int16_t buf[1024 * 2];
    struct mj_proy *E = (struct mj_proy *)kmalloc(sizeof *E);
    uint32_t mi_ver = 0, gen = 0; int abierta = 0, nada = 0;
    uint64_t f = 0, escrito = 0, base_us = 0;
    if (!E) { o_vivo = 0; return; }
    for (;;) {
        if (!o_jugar) {                                            /* parado: fuera la tarjeta; al rato sin uso, fuera el hilo */
            if (abierta) { audio_sys_close(0); abierta = 0; }
            o_reloj = 0;
            if (++nada > 400) break;                               /* 4 s */
            thread_sleep(10); continue;
        }
        nada = 0;
        if (gen != o_gen || !abierta) {                            /* empezar (o volver a empezar) desde o_desde */
            gen = o_gen;
            if (!abierta) {
                int r = audio_sys_open(48000, 0xFFFDu);
                if (r != 0) { o_reloj = 0; thread_sleep(r == -16 ? 30 : 200); if (r != -16) { o_jugar = 0; } continue; }   /* ocupada: se reintenta; sin tarjeta: muda */
                abierta = 1;
            } else (void)audio_sys_flush();
            uint64_t st[3]; base_us = audio_sys_status(st) == 0 ? st[1] : 0;
            f = (uint64_t)o_desde * 48u; escrito = 0; o_ms = 0; o_reloj = 1;
        }
        if (montaje_version() != mi_ver) { mi_ver = montaje_version(); *E = *montaje_proyecto(); }
        uint64_t st[3]; if (audio_sys_status(st) != 0) { audio_sys_close(0); abierta = 0; o_reloj = 0; o_jugar = 0; continue; }
        uint64_t son = st[1] > base_us ? st[1] - base_us : 0;
        o_ms = (uint32_t)(son / 1000u);
        if (!son && escrito > 48u * 1000u) o_reloj = 0;            /* la tarjeta no avanza: manda el reloj del sistema */
        if (escrito < son * 48u / 1000u + 48u * 200u && st[0] >= sizeof buf && f / 48u < mj_total(E) + 500u) {   /* unos 200 ms por delante */
            montaje_sonido_mezcla(E, f, 1024, buf);
            if (audio_sys_write(buf, sizeof buf) <= 0) { audio_sys_close(0); abierta = 0; o_reloj = 0; o_jugar = 0; continue; }
            f += 1024; escrito += 1024;
            continue;
        }
        thread_sleep(6);
    }
    o_reloj = 0;
    kfree(E);
    o_vivo = 0;
}
void montaje_sonido_toca(uint32_t t_ms)
{
    o_desde = t_ms; o_reloj = 0; o_ms = 0; o_gen++; o_jugar = 1;
    if (!o_vivo) { o_vivo = 1; if (!thread_create("montaje_oido", oido, 0)) o_vivo = 0; }
}
void montaje_sonido_calla(void) { o_jugar = 0; o_reloj = 0; }
int montaje_sonido_reloj(uint32_t *ms) { if (!o_reloj) return 0; *ms = o_ms; return 1; }
#else
int montaje_sonido_envolvente(const char *r, uint8_t *d, uint32_t m, uint32_t *n, uint32_t *dur, uint32_t e) { (void)r; (void)d; (void)m; (void)e; *n = 0; *dur = 0; return -1; }
void montaje_sonido_despierta(void) {}
int montaje_sonido_listo(const struct mj_proy *p, uint32_t *h, uint32_t *t) { (void)p; if (h) *h = 0; if (t) *t = 0; return 1; }
void montaje_sonido_mezcla(const struct mj_proy *p, uint64_t f0, uint32_t n, int16_t *out) { (void)p; (void)f0; for (uint32_t i = 0; i < 2 * n; i++) out[i] = 0; }
int montaje_sonido_pico(const char *r, uint32_t a, uint32_t b) { (void)r; (void)a; (void)b; return -1; }
int montaje_sonido_hay(const struct mj_proy *p) { (void)p; return 0; }
uint32_t montaje_sonido_version(void) { return 1; }
uint32_t montaje_sonido_dur(const char *r) { (void)r; return 0; }
void montaje_sonido_estado(char *out, uint32_t max) { if (max) out[0] = 0; }
void montaje_sonido_toca(uint32_t t) { (void)t; }
void montaje_sonido_calla(void) {}
int montaje_sonido_reloj(uint32_t *ms) { (void)ms; return 0; }
#endif
