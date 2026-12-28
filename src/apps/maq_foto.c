/* SOMA_1227_FICHAS: ver maq_foto.h */
#include <stddef.h>
#include "maq_foto.h"
#include "mem.h"
#include "idt.h"
#include "thread.h"
#ifndef WEB_HOST_TEST
#include "unidades.h"
#include "web_net.h"
#include "web_img.h"
#endif
#ifndef WEB_HOST_TEST
#define CEDE() thread_preempt_point()
#else
#define CEDE() ((void)0)
#endif
#define MAX_W 960
#define MAX_H 760
#define N_FOTOS 8
#define MAX_ARCHIVO (12u << 20)
void gui_despierta(void);
static void cat(char *d, const char *s, uint32_t cap) { uint32_t n = 0; while (n < cap && d[n]) n++; for (; *s && n + 1 < cap; s++) d[n++] = *s; if (n < cap) d[n] = 0; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static const char *base(const char *r) { const char *b = r; for (; *r; r++) if (*r == '/') b = r + 1; return b; }

/* ---------------------------------------------------------------- lo que se le pide al sistema */
#ifndef WEB_HOST_TEST
static int mft_hay(void) { return unid_activa(UNID_USUARIO); }
static int mft_lee(const char *r, uint8_t **d, uint32_t *n)
{
    uint64_t t = 0; int c = 0; if (!mft_hay() || unid_tam(r, &t, &c) || c || t < 100 || t > MAX_ARCHIVO) return -1;
    uint8_t *b = (uint8_t *)kmalloc((size_t)t); if (!b) return -1;
    if (unid_leer(r, 0, b, (uint32_t)t) != (int)t) { kfree(b); return -1; }
    *d = b; *n = (uint32_t)t; return 0;
}
static int mft_guarda(const char *r, const uint8_t *d, uint32_t n) { if (!mft_hay()) return -1; (void)unid_mkdir(MFT_CARPETA, 0); return unid_escribir(r, d, n, 0) ? -1 : 0; }
/* 0 bien; -1 no esta ahi (probar otro tamano); -2 no hay red, o nos piden esperar */
static int mft_baja(const char *url, uint8_t **d, uint32_t *n)
{
    struct wn_req q; __builtin_memset(&q, 0, sizeof q); struct wn_resp *rs = (struct wn_resp *)kmalloc(sizeof *rs); if (!rs) return -2;
    __builtin_memset(rs, 0, sizeof *rs); q.url = url; q.accept = "image/jpeg,image/*"; q.timeout_ms = 20000; q.max_body = MAX_ARCHIVO; q.want_binary = 1; q.direct = 1; q.sigue = 1;
    int e = wn_fetch_isolated(&q, rs), st = rs->status, ok = e == 0 && st == 200 && rs->body && rs->len > 100;
    if (ok) { *d = (uint8_t *)rs->body; *n = rs->len; rs->body = 0; rs->len = 0; }
    wn_free_isolated(rs); kfree(rs); return ok ? 0 : e == 0 && (st == 404 || st == 400) ? -1 : -2;
}
static int mft_decodifica(const uint8_t *d, uint32_t n, uint32_t **px, int *w, int *h)
{
    struct wimg o; __builtin_memset(&o, 0, sizeof o); if (wi_decode_fit(d, n, &o, MAX_W, MAX_H) != 0 || !o.px || o.w <= 0 || o.h <= 0) { wi_free(&o); return -1; }
    *px = o.px; *w = o.w; *h = o.h; o.px = 0; wi_free(&o); return 0;
}
#else
__attribute__((weak)) int mft_hay(void) { return 0; }
__attribute__((weak)) int mft_lee(const char *r, uint8_t **d, uint32_t *n) { (void)r; (void)d; (void)n; return -1; }
__attribute__((weak)) int mft_guarda(const char *r, const uint8_t *d, uint32_t n) { (void)r; (void)d; (void)n; return -1; }
__attribute__((weak)) int mft_baja(const char *u, uint8_t **d, uint32_t *n) { (void)u; (void)d; (void)n; return -2; }
__attribute__((weak)) int mft_decodifica(const uint8_t *d, uint32_t n, uint32_t **px, int *w, int *h) { (void)d; (void)n; (void)px; (void)w; (void)h; return -1; }
#endif

static int es_svg(const char *r) { uint32_t n = 0; while (r[n]) n++; return n > 4 && igual(r + n - 4, ".svg"); }      /* SOMA_1293_FICHAS_PC: los esquemas en SVG, Commons los da tambien en PNG */
void mft_direccion(const char *ruta, int ancho, char *o, uint32_t max)
{
    if (max) o[0] = 0;
    cat(o, "https://upload.wikimedia.org/wikipedia/commons/", max); if (!ancho) { cat(o, ruta, max); return; }
    cat(o, "thumb/", max); cat(o, ruta, max); cat(o, ancho == 500 ? "/500px-" : "/960px-", max); cat(o, base(ruta), max); if (es_svg(ruta)) cat(o, ".png", max);
}
static void en_disco(const char *ruta, char *o, uint32_t max) { if (max) o[0] = 0; cat(o, MFT_CARPETA "/", max); cat(o, base(ruta), max); if (es_svg(ruta)) cat(o, ".png", max); }
/* de Mi unidad; si no, de Internet, y a Mi unidad. guardada: 1 si se quedo (o ya estaba) en Mi unidad */
static int trae(const char *ruta, int ancho, uint8_t **d, uint32_t *n, int *guardada)
{
    char r[200], u[400]; en_disco(ruta, r, sizeof r); *guardada = 0; if (!mft_lee(r, d, n)) { *guardada = 1; return 0; }
    const int A[3] = { ancho, 500, 0 }; int e = -1;
    for (int i = 0; i < 3 && e == -1; i++) { if (i && (A[i] == ancho || !ancho || (!A[i] && es_svg(ruta)))) continue; mft_direccion(ruta, A[i], u, sizeof u); e = mft_baja(u, d, n); }      /* 960; si el original era mas estrecho, 500; y si no, el original */
    if (!e) *guardada = !mft_guarda(r, *d, *n);
    return e;
}

/* ---------------------------------------------------------------- las que hay en memoria */
static struct mft_foto g_f[N_FOTOS]; static uint32_t g_ver = 1; static volatile int g_hilo; static uint64_t g_cuenta;
static const char *const *g_tr; static const uint16_t *g_ta; static volatile int g_tn, g_thecho, g_tmal, g_tva;
uint32_t mft_version(void) { return g_ver; }
int mft_todas_va(int *h, int *t, int *m) { *h = g_thecho; *t = g_tn; *m = g_tmal; return g_tva; }
void mft_reduce(const uint32_t *s, int sw, int sh, uint32_t *d, int dw, int dh, int cede)
{
    for (int y = 0; y < dh; y++) {
        if (cede && !(y & 15)) CEDE();     /* SOMA_1230_FICHAS_LIGERAS: sin esto, el escritorio esperaba a la foto entera */
        int y0 = (int)((int64_t)y * sh / dh), y1 = (int)((int64_t)(y + 1) * sh / dh); if (y1 <= y0) y1 = y0 + 1;
        for (int x = 0; x < dw; x++) {
            int x0 = (int)((int64_t)x * sw / dw), x1 = (int)((int64_t)(x + 1) * sw / dw); if (x1 <= x0) x1 = x0 + 1;
            uint32_t r = 0, g = 0, b = 0, n = (uint32_t)((x1 - x0) * (y1 - y0)); for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) { uint32_t p = s[(size_t)j * (size_t)sw + (size_t)i]; r += p >> 16 & 255; g += p >> 8 & 255; b += p & 255; }
            d[(size_t)y * (size_t)dw + (size_t)x] = (r / n) << 16 | (g / n) << 8 | b / n;
        }
    }
}
static int carga(struct mft_foto *f)
{
    uint8_t *d = 0; uint32_t n = 0, *px = 0; int w = 0, h = 0, gu, e = trae(f->ruta, f->ancho, &d, &n, &gu); if (e) return e == -2 ? MFT_SIN_RED : MFT_MAL;
    int png = d[0] == 0x89; e = mft_decodifica(d, n, &px, &w, &h); kfree(d); if (e) return MFT_MAL;
    if (png) for (size_t i = 0, t = (size_t)w * (size_t)h; i < t; i++) {      /* SOMA_1293_FICHAS_PC: los esquemas llevan el fondo transparente: sobre papel blanco */
        uint32_t v = px[i], al = v >> 24, q = 255 - al; if (al < 255) px[i] = 0xFF000000u | ((v >> 16 & 255) * al / 255 + q) << 16 | ((v >> 8 & 255) * al / 255 + q) << 8 | ((v & 255) * al / 255 + q); if (!(i & 0xFFFF)) CEDE(); }
    if (w > MAX_W || h > MAX_H) {                /* no hace falta mas en la ventana, y la memoria se agradece */
        int dw = MAX_W, dh = (int)((int64_t)h * MAX_W / w); if (dh > MAX_H) { dh = MAX_H; dw = (int)((int64_t)w * MAX_H / h); } if (dw < 1) dw = 1; if (dh < 1) dh = 1;
        uint32_t *q = (uint32_t *)kmalloc((size_t)dw * (size_t)dh * 4u); if (q) { mft_reduce(px, w, h, q, dw, dh, 1); kfree(px); px = q; w = dw; h = dh; }
    }
    f->px = px; f->w = w; f->h = h; return MFT_LISTA;
}
static void suelta(struct mft_foto *f) { if (f->px) kfree(f->px); if (f->vis) kfree(f->vis); __builtin_memset(f, 0, sizeof *f); }
static volatile int g_sobran;                    /* SOMA_1230: se han cerrado las fichas: la que venia de camino, al llegar, se suelta */
static int trabaja(void)
{
    int algo = 0;
    for (int i = 0; i < N_FOTOS; i++) if (__atomic_load_n(&g_f[i].est, __ATOMIC_ACQUIRE) == MFT_VIENE) { int e = carga(&g_f[i]); if (g_sobran) suelta(&g_f[i]); else __atomic_store_n(&g_f[i].est, e, __ATOMIC_RELEASE); __atomic_fetch_add(&g_ver, 1, __ATOMIC_ACQ_REL); gui_despierta(); algo = 1; }
    if (!algo && g_tva) {                        /* todas: una detras de otra y sin prisa, que Wikimedia es de todos */
        uint8_t *d = 0; uint32_t n = 0; int gu = 0, i = g_thecho + g_tmal; if (i >= g_tn) { g_tva = 0; g_ver++; gui_despierta(); return 1; }
        int e = trae(g_tr[i], g_ta[i], &d, &n, &gu); if (d) kfree(d);
        if (!e && gu) g_thecho++; else g_tmal++;
        if (e == -2 && !g_thecho && g_tmal >= 3) g_tva = 0;      /* no hay red: no insistir */
        __atomic_fetch_add(&g_ver, 1, __ATOMIC_ACQ_REL); gui_despierta(); algo = 1;
    }
    return algo;
}
static void hilo(void *a)
{
    (void)a;
#ifndef WEB_HOST_TEST
    thread_set_prio(thread_current(), PRIO_FONDO);   /* SOMA_1230: bajar fotos no le quita el turno a nadie */
#endif
    for (;;) {
        while (trabaja()) thread_sleep(g_tva ? 1200 : 50);
        __atomic_store_n(&g_hilo, 0, __ATOMIC_RELEASE);
        int queda = g_tva; for (int i = 0; i < N_FOTOS; i++) queda |= g_f[i].est == MFT_VIENE;
        if (!queda || __atomic_exchange_n(&g_hilo, 1, __ATOMIC_ACQ_REL)) return;      /* llego un encargo justo al irse: o lo coge otro hilo, o este */
    }
}
#ifdef WEB_HOST_TEST
void mft_trabaja(void) { while (trabaja()) { } }
#endif
static void arranca(void) { if (!__atomic_exchange_n(&g_hilo, 1, __ATOMIC_ACQ_REL) && !thread_create("fichas-fotos", hilo, 0)) { g_hilo = 0; for (int i = 0; i < N_FOTOS; i++) if (g_f[i].est == MFT_VIENE) g_f[i].est = MFT_MAL; g_tva = 0; } }
void mft_libera(void) { g_sobran = 1; for (int i = 0; i < N_FOTOS; i++) if (g_f[i].est != MFT_VIENE) suelta(&g_f[i]); }
struct mft_foto *mft_da(const char *ruta, int ancho)
{
    g_sobran = 0;
    static struct mft_foto llena; struct mft_foto *v = 0;
    for (int i = 0; i < N_FOTOS; i++) if (g_f[i].est != MFT_NADA && igual(g_f[i].ruta, ruta)) { g_f[i].uso = ++g_cuenta; return &g_f[i]; }
    for (int i = 0; i < N_FOTOS; i++) if (g_f[i].est != MFT_VIENE && (!v || g_f[i].uso < v->uso)) v = &g_f[i];
    if (!v) { llena.est = MFT_VIENE; return &llena; }                                  /* las ocho estan viniendo: ya le tocara */
    suelta(v); cat(v->ruta, ruta, sizeof v->ruta); v->ancho = ancho; v->uso = ++g_cuenta; __atomic_store_n(&v->est, MFT_VIENE, __ATOMIC_RELEASE); arranca(); return v;
}
void mft_otra_vez(struct mft_foto *f) { if (f->est == MFT_SIN_RED || f->est == MFT_MAL) { __atomic_store_n(&f->est, MFT_VIENE, __ATOMIC_RELEASE); arranca(); } }
const uint32_t *mft_a_medida(struct mft_foto *f, int w, int h)
{
    if (f->est != MFT_LISTA || !f->px || w < 1 || h < 1) return 0;
    if (f->vis && f->vw == w && f->vh == h) return f->vis;
    if (f->vis) { kfree(f->vis); f->vis = 0; }
    f->vis = (uint32_t *)kmalloc((size_t)w * (size_t)h * 4u); if (!f->vis) return 0;
    mft_reduce(f->px, f->w, f->h, f->vis, w, h, 0); f->vw = w; f->vh = h; return f->vis;
}
int mft_todas(const char *const *rutas, const uint16_t *anchos, int n) { if (!mft_hay()) return -1; if (g_tva) return 0; g_tr = rutas; g_ta = anchos; g_thecho = g_tmal = 0; g_tn = n; __atomic_store_n(&g_tva, 1, __ATOMIC_RELEASE); arranca(); return 0; }
