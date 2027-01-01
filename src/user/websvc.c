/* SOMA_202: NAVEGADOR AISLADO. El motor web completo en un proceso de ring 3 (ver src/core/web_r3_abi.h).
 *
 * Este programa enlaza el mismo codigo que antes vivia en el nucleo: web_page.c, web_html.c, web_css.c, web_layout.c, web_js_*.c,
 * web_font.c, web_net.c, los decodificadores de imagen, el TLS 1.3 con su validacion de certificados y las primitivas de dibujo
 * (fb.c, gui_font.c) apuntando a una superficie propia. El nucleo solo le manda ordenes (navega, clic, tecla, desplaza...) y lee
 * de vuelta un estado y los pixeles ya pintados.
 *
 * No hay nada aqui que el nucleo necesite creer: si una pagina consigue ejecutar codigo en este proceso, tiene un monton, una
 * superficie y la red; no tiene archivos, ni dispositivos, ni la memoria de nadie mas. */
#include <stdint.h>
#include <stddef.h>
#include "web_r3_abi.h"
#include "../arch/x86_64/usermode.h"
#include "memfn.h"
#include "../apps/web_page.h"
#include "../apps/web_font.h"
#include "../apps/web_img.h"
#include "../drivers/fb.h"
#include "../drivers/fb_simd.h"
#include "../core/tls13.h"
#include "../core/x509.h"
#include "../core/tlscrypto.h"   /* SOMA_300_CI: sha256 (gcc 14 no admite llamadas sin declarar) */
#include "../core/tls_roots.h"
#include "../core/crypto.h"
#include "../core/smp.h"

static inline long ws3(long nr, long a, long b, long c)
{
    long r;
    __asm__ volatile ("syscall" : "=a"(r), "+D"(a), "+S"(b), "+d"(c) : "0"(nr) : "rcx", "r11", "r8", "r9", "r10", "memory");
    return r;
}
__attribute__((noreturn)) static void ws_exit(long code) { ws3(SYS_EXIT, code, 0, 0); for (;;) { } }
uint64_t timer_get_uptime_ms(void);                    /* unet.c */

/* ------------------------------------------------------------ monton
 * Clases de tamano con listas libres (lo habitual en un navegador: millones de bloques pequenos) y, para lo grande, una lista
 * ordenada por direccion con fusion de vecinos. Cabecera de 16 bytes: tamano del bloque y una marca que delata dobles liberaciones. */
#define H_MAGIC  0x57334845ULL
#define H_NCLASS 22
static const uint32_t H_SZ[H_NCLASS] = { 32, 48, 64, 96, 128, 192, 256, 384, 512, 768, 1024, 1536, 2048, 3072, 4096, 6144, 8192, 12288, 16384, 24576, 32768, 65536 };
struct hblk { uint64_t size; uint64_t tag; };          /* en libres, tag = siguiente de la lista */
static struct hblk *h_free[H_NCLASS], *h_big;
/* SOMA_341_NAVEGADOR_MEMORIA: hasta W3C_INIT, lo minimo que el nucleo siempre concede; despues, lo que diga (a[4], en MiB) */
static uint64_t h_brk = W3_HEAP_VA, h_end = W3_HEAP_VA + W3_HEAP_MIN, h_used;
/* SOMA_1031_NUCLEOS: con ayudantes en marcha, el monton es de varios nucleos: cerrojo de espera activa (lo de dentro son decenas de instrucciones). Sin ellos,
 * nada: el hilo principal los lanza y los recoge, asi que wh_vivos no puede dejar de ser 0 a medias de un kmalloc suyo */
#include "../apps/web_hilos.h"
extern volatile int js_corta;                        /* SOMA_1327 (web_js_run.c) */
extern const void *wn_dueno;
static volatile int wh_vivos, h_cerrojo;                 /* h_cerrojo: 0, o 1 + quien lo tiene */
static inline int h_toma(void) { if (!wh_vivos) return 0; int yo = 1 + wh_quien(), no = 0; while (!__atomic_compare_exchange_n(&h_cerrojo, &no, yo, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) { no = 0; __asm__ volatile ("pause"); } return 1; }
static inline void h_deja(int t) { if (t) __atomic_store_n(&h_cerrojo, 0, __ATOMIC_RELEASE); }
static struct hblk *h_grow(uint64_t need) { if (h_end - h_brk < need) return 0; struct hblk *b = (struct hblk *)h_brk; h_brk += need; b->size = need; return b; }
static void *km_pide(size_t n)
{
    if (n == 0 || n > W3_HEAP_MAX) return 0;
    uint64_t need = ((uint64_t)n + 16u + 15u) & ~15ULL;
    struct hblk *b = 0;
    if (need <= 65536) {
        int c = 0; while (H_SZ[c] < need) c++;
        need = H_SZ[c];
        if (h_free[c]) { b = h_free[c]; h_free[c] = (struct hblk *)b->tag; }
        else if (!(b = h_grow(need))) return 0;
    } else {
        need = (need + 4095u) & ~4095ULL;
        struct hblk **pp = &h_big;
        for (struct hblk *f = h_big; f; pp = (struct hblk **)&f->tag, f = (struct hblk *)f->tag) {
            if (f->size < need) continue;
            if (f->size - need >= 8192) { struct hblk *r = (struct hblk *)((uint8_t *)f + need); r->size = f->size - need; r->tag = f->tag; *pp = r; f->size = need; }
            else *pp = (struct hblk *)f->tag;
            b = f; break;
        }
        if (!b && !(b = h_grow(need))) return 0;
    }
    b->tag = H_MAGIC; h_used += b->size;
    return (uint8_t *)b + 16;
}
void *kmalloc(size_t n) { int t = h_toma(); void *p = km_pide(n); h_deja(t); return p; }
static void km_suelta(void *p);
void kfree(void *p) { if (!p) return; int t = h_toma(); km_suelta(p); h_deja(t); }
static void km_suelta(void *p)
{
    struct hblk *b = (struct hblk *)((uint8_t *)p - 16);
    if (b->tag != H_MAGIC || (uint64_t)b < W3_HEAP_VA || (uint64_t)b >= h_brk) ws_exit(-77);      /* doble liberacion o puntero ajeno */
    h_used -= b->size;
    if (b->size <= 65536) { int c = 0; while (H_SZ[c] < b->size) c++; b->tag = (uint64_t)h_free[c]; h_free[c] = b; return; }
    struct hblk *prev = 0, *cur = h_big;
    while (cur && cur < b) { prev = cur; cur = (struct hblk *)cur->tag; }
    b->tag = (uint64_t)cur;
    if (prev) prev->tag = (uint64_t)b; else h_big = b;
    if (cur && (uint8_t *)b + b->size == (uint8_t *)cur) { b->size += cur->size; b->tag = cur->tag; }
    if (prev && (uint8_t *)prev + prev->size == (uint8_t *)b) { prev->size += b->size; prev->tag = b->tag; }
}
/* SOMA_1345_DEVUELVE: lo grande que lleva un rato libre, al sistema. Cerrar una pestana soltaba su memoria dentro del proceso, pero el proceso no la devolvia nunca: con las horas ocupaba lo de su
 * peor momento. De cada bloque libre se queda la primera pagina, que tiene su cabecera. Con ayudantes en marcha no se hace: pueden estar pidiendo memoria */
#define H_DEVUELTO 0x4F544C4555564544ULL
static void wh_recoge(void);
static uint64_t h_dev, h_dev_t;
static void h_devuelve(uint64_t t)
{
    const uint64_t libre = h_brk - W3_HEAP_VA - h_used; if (libre < h_dev) h_dev = libre;
    if (libre - h_dev < (24u << 20) || t - h_dev_t < 1500) return;
    wh_recoge(); if (wh_vivos) return;
    static uint32_t (*L)[2]; if (!L && !(L = kmalloc(W3_DEVUELVE_N * sizeof *L))) return;
    uint32_t n = 0; h_dev_t = t;
    for (struct hblk *b = h_big; b && n < W3_DEVUELVE_N; b = (struct hblk *)b->tag) {
        uint64_t *marca = (uint64_t *)(b + 1); if (*marca == (H_DEVUELTO ^ b->size)) continue;      /* ya se devolvio */
        const uint64_t a = ((uint64_t)(marca + 1) + 4095u) >> 12, e = ((uint64_t)b + b->size) >> 12; *marca = H_DEVUELTO ^ b->size;
        if (e > a) { L[n][0] = (uint32_t)(a - (W3_HEAP_VA >> 12)); L[n++][1] = (uint32_t)(e - a); }
    }
    if (n) (void)ws3(SYS_WEB_POST, W3P_DEVUELVE, (long)(uintptr_t)L, (long)n);
    if (n < W3_DEVUELVE_N) h_dev = libre;                    /* si no, quedan: a la siguiente */
}
size_t kheap_max_bytes(void) { return (size_t)(h_end - W3_HEAP_VA); }
volatile uint8_t kheap_owner;

/* ------------------------------------------------------------ lo que el motor espera de "el nucleo" */
static struct w3_state *const S = (struct w3_state *)W3_OUT_VA;
static const struct w3_cmd *const C = (const struct w3_cmd *)W3_IN_VA;
static struct wpage *P;
static char *s_stk_lo, *s_stk_hi;
extern char *g_co_lo, *g_co_hi;
static uint64_t s_poll_at;

uint64_t web_now_ms(void) { return wh_quien() ? 0 : timer_get_uptime_ms(); }
#include "../apps/web_dl.h"                       /* SOMA_343_DESCARGAS */
/* SOMA_1031_NUCLEOS: los ayudantes (web_hilos.h). Pedir un nucleo cuesta una ida y vuelta al nucleo 0 (uno o dos milisegundos si esta pintando), asi que el que
 * acaba espera un rato corto por si hay mas (WH_CALOR) y solo entonces se va. e: 0 sin nucleo, 1 trabajando, 2 ha acabado y espera, 3 se ha ido (hay que recogerlo) */
#define WH_CALOR 8000000ull                              /* ciclos: unos 3 ms */
char *wh_base; static struct { volatile int e; long nucleo; void (*volatile fn)(void *); void *volatile arg; uint32_t v; } WH[WH_N]; static int wh_no;     /* wh_no: el sistema no los da, o uno se ha muerto */
static inline uint64_t wh_reloj(void) { uint32_t a, d; __asm__ volatile ("rdtsc" : "=a"(a), "=d"(d)); return (uint64_t)d << 32 | a; }
void wh_cuerpo(long i); void wh_cuerpo(long i)
{
    for (;;) {
        WH[i].fn(WH[i].arg); __atomic_store_n(&WH[i].e, 2, __ATOMIC_SEQ_CST);
        uint64_t t = wh_reloj(); while (__atomic_load_n(&WH[i].e, __ATOMIC_ACQUIRE) == 2) {
            if (wh_reloj() - t > WH_CALOR) { int e = 2; if (__atomic_compare_exchange_n(&WH[i].e, &e, 3, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) return; }      /* o le acaban de dar otra */
            __asm__ volatile ("pause");
        }
    }
}
__asm__(".pushsection .text\n.global wh_entra, wh_fin\nwh_entra:\n    call wh_cuerpo\nwh_fin:\n    ud2\n.popsection\n");   /* rdi = cual; el sistema reconoce wh_fin como el final */
extern char wh_entra[], wh_fin[];
static void wh_recoge(void) { for (int i = 0; i < WH_N; i++) if (WH[i].e == 3 && ws3(SYS_SOMA_THR, 3, WH[i].nucleo, 0) != 1) { WH[i].e = 0; wh_vivos--; } }
int wh_libres(void)
{
    if (wh_no) return 0;
    wh_recoge(); int hay = 0, sitio = 0; for (int i = 0; i < WH_N; i++) { hay += WH[i].e == 2; sitio += WH[i].e == 0; }
    long n = sitio ? ws3(SYS_SOMA_THR, 0, 0, 0) : 0; return hay + (n < 0 ? 0 : n > sitio ? sitio : (int)n);
}
int wh_lanza(void (*fn)(void *), void *arg)
{
    if (wh_no) return -1;
    wh_recoge();
    for (int i = 0; i < WH_N; i++) if (WH[i].e == 2) { WH[i].fn = fn; WH[i].arg = arg; int e = 2; if (__atomic_compare_exchange_n(&WH[i].e, &e, 1, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) return i; }   /* uno que estaba esperando */
    int i = 0; while (i < WH_N && WH[i].e) i++;
    if (i == WH_N || ws3(SYS_SOMA_THR, 0, 0, 0) <= 0) return -1;
    if (!wh_base) { char *b = (char *)kmalloc((size_t)WH_N * WH_PILA + 64); if (!b) return -1; wh_base = (char *)(((uintptr_t)b + 63) & ~(uintptr_t)63); }
    static uint64_t q[4];                                                  /* fija: el sistema no lee del monton, y la pila puede estar en el */
    WH[i].fn = fn; WH[i].arg = arg; WH[i].e = 1; q[0] = (uint64_t)(uintptr_t)wh_entra; q[1] = (uint64_t)(uintptr_t)(wh_base + (i + 1) * WH_PILA - 64); q[2] = (uint64_t)i; q[3] = (uint64_t)(uintptr_t)wh_fin;
    wh_vivos++; __atomic_thread_fence(__ATOMIC_SEQ_CST);
    long c = ws3(SYS_SOMA_THR, 1, (long)(uintptr_t)q, 0);
    if (c <= 0) { WH[i].e = 0; wh_vivos--; if (c == -38 || c == -22) wh_no = 1; return -1; }
    WH[i].nucleo = c; return i;
}
int wh_sigue(int h)
{
    if (__atomic_load_n(&WH[h].e, __ATOMIC_ACQUIRE) != 1) return 0;
    if (++WH[h].v & 63 || ws3(SYS_SOMA_THR, 3, WH[h].nucleo, 0) == 1 || WH[h].e != 1) return 1;       /* de vez en cuando se mira si vive */
    WH[h].e = 0; wh_no = 1; if (h_cerrojo == 2 + h) h_cerrojo = 0; wh_vivos--; return -1;              /* se ha muerto trabajando: que no se lleve el cerrojo */
}
/* SOMA_1343_A_LA_VEZ (web_js_gc.c): lo dice el procesador, por medio del nucleo (vmm_as_sucias) */
int wh_paginas(uintptr_t lo, uintptr_t hi, uint8_t *bits)
{
    const uint64_t n = (hi - lo + 4095) >> 12; long r = ws3(SYS_WEB_POST, W3P_PAGINAS | (bits ? 0 : 256), (long)lo, (long)n); if (r <= 0 || !bits) return (int)r;
    const uint8_t *d = (const uint8_t *)(W3_IN_VA + W3_FILE_OFF); for (uint64_t i = 0; i < (n + 7) / 8; i++) bits[i] |= d[i];
    return (int)r;
}
static int medio_manda(uint32_t gen, const void *d, uint32_t n) { return (int)ws3(SYS_WEB_POST, (long)(W3P_MEDIO | (uint64_t)gen << 8), (long)(uintptr_t)d, n); }   /* SOMA_1032_VIDEO: al tubo del reproductor (web_r3.c) */
static void desplaza_ya(void);
/* SOMA_1327_ATASCOS: en mitad de un trabajo largo, la persona espera. 2: ha pulsado Parar; 3: se va a otra pagina; 4: cambia de pestana o la cierra; 5: espera cualquier otra cosa.
 * Se deja el script en marcha (js_corta: hasta que acabe la vuelta de ws_main) y, si se va, tambien lo que se esperaba de la red. Si lo que corre es de una pestana que no se ve, basta con
 * que alguien espere */
static uint64_t s_vuelta;
static void atasco(long r)
{
    const uint64_t t = timer_get_uptime_ms();
    if (r == 5) { if (P && wn_dueno && wn_dueno != (const void *)P && t - s_vuelta > 500) js_corta = 2; return; }      /* 2: esta si cuenta: a la tercera, los scripts de esa pestana se quedan parados */
    if (r <= 3 && P) P->stop = 1;
    if (r != 2 || t - s_vuelta > 200) js_corta = 1;
}
void web_yield(void)
{
    if (wh_quien()) return;
    if (wdl_inside()) { wdl_yield(); return; }          /* SOMA_343_DESCARGAS: una descarga que espera cede al bucle principal */
    uint64_t now = timer_get_uptime_ms();
    /* SOMA_523_NAVEGADOR: cada 30 ms se mira si el usuario pulso parar o si desplazo la pagina (-2: el nucleo solo entrega un
     * W3C_SCROLL). Antes la rueda esperaba a que acabase el script o la hoja de estilo en curso: segundos en una pagina pesada. */
    if (now - s_poll_at >= 30) { s_poll_at = now; long r = ws3(SYS_WEB_WAIT, -2, 0, 0); if (r == 1) desplaza_ya(); else if (r >= 2) atasco(r); }
    wdl_pump();                                          /* SOMA_1030_PRECARGA: la red avanza aunque la pagina este ejecutando o colocando: antes, un script de medio segundo la paraba entera medio segundo */
    ws3(SYS_YIELD, 0, 0, 0);
}
/* SOMA_343_DESCARGAS: dentro de una descarga, esperar a la red es ceder el turno; fuera (una hoja de estilo, un script, la pagina),
 * mientras se espera tambien avanzan las descargas de imagenes */
int unet_corta(void) { return !wdl_inside() && P && P->stop && (const void *)P == wn_dueno; }      /* SOMA_1327 */
void unet_idle(void) { if (wdl_inside()) { wdl_yield(); return; } wdl_pump(); web_yield(); uint64_t t = timer_get_uptime_ms(); ws3(SYS_SLEEP, 1, 0, 0); wn_medida.ocio += (uint32_t)(timer_get_uptime_ms() - t); }
static char *s_pstk_lo, *s_pstk_hi;                  /* SOMA_523_NAVEGADOR: pila del pintado rapido (ver desplaza_ya) */
uint32_t web_stack_left(void)
{
    char c; char *sp = &c; { int w = wh_quien(); if (w) return (uint32_t)(sp - (wh_base + (w - 1) * WH_PILA)); }
    if (s_pstk_lo && sp >= s_pstk_lo && sp < s_pstk_hi) return (uint32_t)(sp - s_pstk_lo);
    if (g_co_lo && sp >= g_co_lo && sp < g_co_hi) return (uint32_t)(sp - g_co_lo);
    if (sp >= s_stk_lo && sp < s_stk_hi) return (uint32_t)(sp - s_stk_lo);
    return 8000;
}
char *web_stack_hi(const char *sp) { return (sp >= s_stk_lo && sp < s_stk_hi) ? s_stk_hi : 0; }
static void scopy(char *d, const char *s, uint32_t max) { uint32_t i = 0; if (!max) return; for (; s && s[i] && i + 1 < max; i++) d[i] = s[i]; d[i] = 0; }
static void post_state(void) { S->magic = W3_MAGIC; ws3(SYS_WEB_POST, W3P_STATE, 0, 0); }
void wp_log(int level, const char *msg) { S->log_level = (uint32_t)(level > 0 ? level : 1); scopy(S->log_msg, msg, sizeof S->log_msg); post_state(); S->log_level = 0; }
int wp_fs_read(const char *path, char **out, uint32_t *len)
{
    scopy(S->fs_path, path, sizeof S->fs_path);
    long n = ws3(SYS_WEB_FS, 0, 0, 0);
    S->fs_path[0] = 0;
    if (n <= 0 || (uint64_t)n > W3_FILE_MAX) return -1;
    char *o = (char *)kmalloc((size_t)n + 1); if (!o) return -1;
    memcpy(o, (const void *)(W3_IN_VA + W3_FILE_OFF), (size_t)n); o[n] = 0;
    *out = o; *len = (uint32_t)n; return 0;
}
/* generador: SHA-256 en modo contador sobre la semilla que entrega el nucleo con cada orden */
static uint8_t s_seed[32]; static uint64_t s_ctr;
static void reseed(const uint8_t *more) { uint8_t b[64]; memcpy(b, s_seed, 32); memcpy(b + 32, more, 32); sha256(b, 64, s_seed); }
void rng_bytes(void *out, size_t n)
{
    uint8_t *o = (uint8_t *)out, b[40], h[32];
    while (n) { memcpy(b, s_seed, 32); memcpy(b + 32, &s_ctr, 8); s_ctr++; sha256(b, 40, h); size_t c = n < 32 ? n : 32; memcpy(o, h, c); o += c; n -= c; }
}
uint8_t net_ip[4];
int bootinfo_disabled(const char *f) { (void)f; return 0; }
static uint64_t s_unix0, s_up0;
/* SOMA_961_GALLETAS: Date.now(): sin esto valia la de repuesto de web_js_api.c, 1 de enero de 2026 mas lo que lleve encendido */
uint64_t web_epoch_ms(void) { return s_unix0 ? s_unix0 * 1000 + (timer_get_uptime_ms() - s_up0) : 1767225600000ull + timer_get_uptime_ms(); }
static uint64_t unix_now(void) { return s_unix0 ? s_unix0 + (timer_get_uptime_ms() - s_up0) / 1000 : 0; }
/* SOMA_343_DESCARGAS: "generacion" de la confianza (autoridades del usuario y verificar si/no). Una conexion TLS guardada para reutilizarla
 * solo sirve mientras no cambie: si el usuario quita una autoridad, la siguiente peticion abre otra conexion y vuelve a comprobar. */
uint32_t tls_trust_gen;
void tls_trust_setup(void)
{
    static int inited; static uint64_t last;
    if (!inited) { inited = 1; x509_set_roots(tls_roots_blob, tls_roots_len); tls13_unix_time = unix_now; }
    uint64_t now = timer_get_uptime_ms();
    if (last && now - last < 30000) return;
    last = now ? now : 1;
    char *pem = 0; uint32_t len = 0, h = 2166136261u;
    x509_clear_anchors();
    if (wp_fs_read("/etc/tls_confianza.pem", &pem, &len) == 0) { (void)x509_add_anchors_pem(pem, len); for (uint32_t i = 0; i < len; i++) { h ^= (uint8_t)pem[i]; h *= 16777619u; } kfree(pem); }
    tls_trust_gen = h ^ (uint32_t)len;
}
/* decodificadores de imagen: aqui mismo (este proceso ya esta aislado) */
int wi_decode(const uint8_t *d, uint32_t n, struct wimg *o) { return wi_decode_local(d, n, o); }
int wi_decode_fit(const uint8_t *d, uint32_t n, struct wimg *o, int maxw, int maxh) { return wi_decode_fit_local(d, n, o, maxw, maxh); }
int wi_decode_anim(const uint8_t *d, uint32_t n, struct wimg *o, uint32_t max_pixels) { return wi_decode_anim_local(d, n, o, max_pixels); }
int wi_decode_svg(const uint8_t *d, uint32_t n, struct wimg *o, int dw, int dh, uint32_t color) { return wi_decode_svg_local(d, n, o, dw, dh, color); }
void fb_offscreen_enable(void);
/* fb.c se enlaza por sus primitivas de dibujo sobre fb_target_begin(); su parte de hardware no se usa nunca */
struct bootfb_info;
const struct bootfb_info *bootfb_get(void) { return 0; }
void *bootfb_map(void) { return 0; }
void bootfb_console_stop(void) { } void bootfb_console_resume(void) { } void bootfb_swap_rb(void) { }
int bootfb_splash_puesto(void) { return 0; } int bootfb_splash_a_bufer(uint32_t *d, uint32_t w, uint32_t h) { (void)d; (void)w; (void)h; return -1; }   /* SOMA_929_TRANSICION: aqui no hay logo */
int bootfb_use_firmware(void) { return 0; } int bootinfo_efi(void) { return 0; }
void clip_overlay_draw(void) { } void console_clear(void) { }
uint32_t pci_bar0(uint8_t b, uint8_t d, uint8_t f) { (void)b; (void)d; (void)f; return 0; }
uint16_t pci_device_id(uint8_t b, uint8_t d, uint8_t f) { (void)b; (void)d; (void)f; return 0xFFFF; }
uint16_t pci_vendor_id(uint8_t b, uint8_t d, uint8_t f) { (void)b; (void)d; (void)f; return 0xFFFF; }
int vmm_map_page(uint64_t v, uint64_t p, uint64_t fl) { (void)v; (void)p; (void)fl; return -1; }
int smp_cpus(void) { return 1; }
void smp_parallel(smp_fn fn, void *arg) { fn(0, 1, arg); }

/* ------------------------------------------------------------ estado y fotogramas */
static int s_mx = -1, s_my = -1; static uint64_t s_key; static uint32_t s_shash;
static uint64_t page_key(void)
{
    uint64_t k = 1469598103934665603ull;
    #define MIX(v) do { k ^= (uint64_t)(v); k *= 1099511628211ull; } while (0)
    MIX(P->gen); MIX((uintptr_t)P->lay); MIX(P->vw); MIX(P->vh);   /* SOMA_203: el desplazamiento ya no esta aqui (ver publish) */ MIX(P->caret_on); MIX((uintptr_t)P->focus);
    MIX((uintptr_t)P->dd_sel); MIX((uintptr_t)wp_foco(P, 0, 0)->dd_sel); MIX(P->img_ok); MIX(P->img_fail); MIX(P->nimg); MIX(P->anim_todo);   /* SOMA_1113: lo que se repinta suelto (wp_trozos) no esta aqui */  MIX(P->lay ? wl_inner_gen(P->lay) : 0);
    if (P->focus) { MIX((uintptr_t)P->focus->value); MIX(P->focus->sel); MIX(P->focus->flags); }
    MIX(wp_dlg_huella(P));                                       /* SOMA_983 */
    #undef MIX
    return k;
}
/* SOMA_1334_PINZA: la ampliacion con dos dedos es de lo que se esta viendo: con otro documento u otra pestana se vuelve al 100 % */
static struct wpage *s_pin_pag; static uint32_t s_pin_doc;
static void pin_apunta(void) { s_pin_pag = P; s_pin_doc = P ? P->doc_n : 0; }
static void pin_mira(void) { if (wp_pinza_pc != 100 && P && (P != s_pin_pag || P->doc_n != s_pin_doc)) { wp_zoom(P, 0, 100, 0, 0, 0); pin_apunta(); } }
static int scan_flags(void);
static void fill_state(void)
{
    S->phase = P->phase; S->status_kind = P->status_kind; S->progress = P->progress;
    S->vw = P->vw; S->vh = P->vh; S->sx = P->sx; S->sy = P->sy; S->doc_h = wp_doc_height(P); S->doc_w = wp_doc_width(P); S->pinza = wp_pinza_pc;
    S->hn = P->hn; S->hpos = P->hpos; S->can_back = wp_can_back(P); S->can_fwd = wp_can_fwd(P);
    int fdx, fdy; struct wpage *F = wp_foco(P, &fdx, &fdy);                          /* SOMA_991: la que tiene el teclado puede ser la de un marco */
    S->focus_text = F->focus != 0; S->alert_pending = P->alert_pending;
    if (P->scroll_req) { S->scroll_req += P->scroll_req; P->scroll_req = 0; }   /* SOMA_203: suma acumulada; el nucleo aplica la diferencia (antes se repetia la ultima peticion con cada estado) */
    S->inner_scroll = P->lay_busy ? 0 : ((scan_flags() & 2) != 0 ? 1 : 0) | (P->js && (wjs_escucha(P->js, "wheel") || wjs_escucha(P->js, "mousewheel")) ? 2 : 0);      /* SOMA_1304_RUEDA: 1, cajas; 2, la escucha un script */   /* SOMA_970: si la pagina escucha la rueda, decide ella */
    S->raton_no = P->rat_no;
    S->sel_on = F->lay && !F->lay_busy && wl_sel_has(F->lay);                        /* SOMA_818_SELECCION */
    S->pest_seq = wp_pag_gen; S->pest_id = P->id;                                    /* SOMA_984 */
    S->cl_seq = P->cl_seq; scopy(S->cl_origen, P->cl_origen, sizeof S->cl_origen); scopy(S->cl_usuario, P->cl_usuario, sizeof S->cl_usuario); scopy(S->cl_clave, P->cl_clave, sizeof S->cl_clave);   /* SOMA_824 */
    if (P->baja_seq > S->baja_seq) { S->baja_n = P->baja_d ? P->baja_n : 0; scopy(S->baja_url, P->baja_url, sizeof S->baja_url); scopy(S->baja_nom, P->baja_nom, sizeof S->baja_nom); S->baja_seq = P->baja_seq; }   /* SOMA_1012 */
    S->copia_seq = P->copia_seq; S->pide_seq = P->pide_seq; S->pide_multi = P->pide_multi; scopy(S->pide_acepta, P->pide_acepta, sizeof S->pide_acepta);   /* SOMA_823_SUBIR */
    S->img_ok = P->img_ok; S->img_fail = P->img_fail; S->nimg = P->nimg; S->heap_used = (uint32_t)(h_used >> 10);
    scopy(S->url, P->url, sizeof S->url); scopy(S->title, P->title, sizeof S->title); scopy(S->status, wp_status(P), sizeof S->status);
    scopy(S->alert_msg, P->alert_msg, sizeof S->alert_msg);
    if (S->media_seq != P->media_seq) { scopy(S->media_url, P->media_url, sizeof S->media_url); S->media_x = P->media_x; S->media_y = P->media_y; S->media_w = P->media_w; S->media_h = P->media_h; S->media_seq = P->media_seq; }   /* SOMA_350; SOMA_832: y donde esta */
    S->completa = wp_completa(P);                                          /* SOMA_1037 */
    { struct wp_medio_st m; (void)wp_medio(P, &m); struct w3_medio *d = &S->medio;   /* SOMA_1032_VIDEO */
      d->gen = m.gen; d->salto = m.salto; d->tipo = m.tipo; d->pausa = m.pausa; d->vol = m.vol; d->salto_ms = m.salto_ms; d->gesto = m.gesto; d->mandos = m.mandos; d->ajuste = m.ajuste; d->dur_ms = m.dur_ms; d->x = m.x; d->y = m.y; d->w = m.w; d->h = m.h; d->elem = m.elem; scopy(S->medio_url, m.url ? m.url : "", sizeof S->medio_url); }
    S->cursor = WPK_NONE; S->hover_href[0] = 0;
    if (P->lay && !P->lay_busy && s_mx >= 0) {
        S->cursor = wp_hit_cursor(P, s_mx, s_my);
        struct wnode *lk = 0; int hx = s_mx, hy = s_my; struct wpage *B = wp_bajo(P, &hx, &hy); if (B->lay) (void)wl_hit(B->lay, hx, hy, &lk, 0);   /* SOMA_991 */
        const char *h = lk ? wd_attr(lk, "href") : 0; if (h) scopy(S->hover_href, h, sizeof S->hover_href);
    }
    S->dd_open = 0;
    if (F->dd_sel && F->lay && !F->lay_busy) {
        int x, y, w, h;
        if (wl_node_rect(F->lay, F->dd_sel, &x, &y, &w, &h)) {
            int cnt = wl_select_count(F->dd_sel); if (cnt > W3_DD_MAX) cnt = W3_DD_MAX;
            S->dd_open = 1; S->dd_x = x + fdx; S->dd_y = y + fdy; S->dd_w = w; S->dd_h = h; S->dd_count = cnt; S->dd_cur = wl_select_index(F->dd_sel);
            for (int i = 0; i < cnt; i++) {
                struct wnode *o = wl_select_option(F->dd_sel, i); struct wb b = { 0, 0, 0, 0 };
                if (o) wd_text_content(o, &b);
                scopy(S->dd_opt[i], b.p ? b.p : "", sizeof S->dd_opt[i]); wb_free(&b);
            }
        }
    }
}
static uint32_t state_hash(void)
{
    uint32_t h = 2166136261u; const uint8_t *p = (const uint8_t *)S;
    for (uint32_t i = 0; i < offsetof(struct w3_state, fs_path); i++) { h ^= p[i]; h *= 16777619u; }
    if (S->dd_open) for (uint32_t i = 0; i < sizeof S->dd_opt[0] * (uint32_t)S->dd_count; i++) { h ^= ((const uint8_t *)S->dd_opt)[i]; h *= 16777619u; }
    return h;
}
/* SOMA_1033_COMPOSITOR: DESPLAZARSE SIN REPINTAR. Lo pintado es un anillo de hasta tres vistas de alto (web_anillo.h). Al desplazarse la pagina solo se pinta la
 * tira que falta, y en los ratos libres se va llenando el margen, a tiras de vh/4, mas por el lado hacia el que se va. Antes (SOMA_203) se pintaban dos vistas
 * enteras cada vez que la vista se acercaba al borde: un tiron de 20 a 60 ms cada tres cuartos de pantalla. Si cambia el contenido se pinta la vista y poco mas, y
 * el margen despues: tarda la mitad en verse. Con fijos o pegajosos que no caben en capas (SOMA_525) se pinta la vista exacta, como siempre. */
#include "../core/web_anillo.h"
#define ORILLA 64
static int s_fw, s_fsx, s_lo, s_n, s_base, s_cap, s_over, s_falta_margen, s_last_sy, s_dir, s_scan, s_scan_h; static struct wlay *s_scan_lay; static uint32_t s_scan_gen;
static uint64_t s_scroll_ms;
static uint32_t s_capas_no_gen; static uint64_t s_capas_no_t; static struct wlay *s_capas_no_lay; static int s_capas_no_sy;   /* SOMA_525_CAPAS: ultimo intento fallido */
static int s_remi, s_remi_sy, s_ov_sucia, s_toc_min, s_toc_max;          /* SOMA_1305: remiendos que hay en la capa de los fijos, y por donde iba la pagina al pintarlos; la capa ha cambiado y no se ha dicho */
static int s_val0, s_val1;                                              /* SOMA_1305_SCROLL: lo que esta al dia de lo pintado: al cambiar la pagina se repinta la vista, y el margen, que se queda como estaba, despues */
static int s_capas_on, s_capas_min, s_capas_max;                                                /* SOMA_525_CAPAS: el fotograma publicado */
static int scan_flags(void)
{
    if (!P->lay) return 0;
    if (s_scan_lay != P->lay || s_scan_gen != P->gen || s_scan_h != P->lay->doc_h) { s_scan_lay = P->lay; s_scan_gen = P->gen; s_scan_h = P->lay->doc_h; s_scan = wl_scan_flags(P->lay); }
    return s_scan;
}
/* SOMA_342_NAVEGADOR_AGIL: cada imagen que llegaba repintaba el fotograma entero (dos pantallas de alto): en una portada con 120 fotos,
 * 121 repintados de ~45 ms en QEMU. Mientras llegan imagenes, lo que solo cambia el contenido se agrupa: como mucho un repintado cada
 * PINTA_MIN_MS. Lo que cambia la vista (desplazarse, otro tamano) se repinta al momento, como siempre. */
#define PINTA_MIN_MS 250
static uint64_t s_paint_t;
static int s_paint_due;
/* SOMA_1297_RITMO: esos 250 ms valian para todo: mientras llegaban las fotos (varios segundos en un periodico), una animacion, lo que se escribia o el boton bajo el raton
 * iban a cuatro cuadros por segundo. Desde el 1132 casi todo cambio cuesta 1 o 2 ms, asi que se espera segun lo que costo pintar la ultima vez (cuatro veces eso, entre
 * 32 y 250 ms: como mucho, un quinto del tiempo pintando), y con la mano en el raton o el teclado, un cuadro */
static uint32_t s_pinta_ms;
static uint32_t pinta_min(uint64_t now) { uint32_t m = s_pinta_ms * 4; return now - P->t_mano < 400 ? 16 : m < 32 ? 32 : m > PINTA_MIN_MS ? PINTA_MIN_MS : m; }
static void pinta_costo(uint64_t t0) { s_pinta_ms = (uint32_t)(timer_get_uptime_ms() - t0); }
static int s_fi_ok;                                                      /* SOMA_1132: 1: esta apuntado como ha quedado lo que hay pintado */
static int s_pin_fr = 100;                                               /* SOMA_1334_PINZA: la ampliacion con la que se pinto lo que hay en el anillo */
static void anuncia(int nuevo, int y0, int y1, uint64_t t0, uint32_t fl)
{
    S->frame_pinza = s_pin_fr; { int ax = 0, ay = 0; S->frame_anc = wp_ancla_donde(P, &ax, &ay); S->frame_anc_x = ax; S->frame_anc_y = ay; }      /* SOMA_1337_ANCLA */
    S->frame_w = s_fw; S->frame_h = s_n; S->frame_sx = s_fsx; S->frame_sy = s_lo; S->frame_base = s_base; S->frame_cap = s_cap; S->frame_y0 = y0; S->frame_y1 = y1; S->frame_nuevo = nuevo ? nuevo : s_ov_sucia ? 2 : 0; s_ov_sucia = 0;
    S->frame_flags = fl; S->paint_ms = (uint32_t)(timer_get_uptime_ms() - t0); S->frame_seq++;
    ws3(SYS_WEB_POST, W3P_FRAME, s_fw, s_n);
}
/* pinta las filas [y0, y1) del documento en su sitio del anillo; en la capa del fondo si los fijos van aparte */
static void tira(int y0, int y1)
{
    uint64_t t0 = timer_get_uptime_ms(); wp_vivos(P, 1);
    for (int y = y0; y < y1;) {
        int m = an_tramo(s_base, s_cap, y, y1); uint32_t *d = (uint32_t *)W3_SURF_VA + (size_t)an_fila(s_base, s_cap, y) * (size_t)s_fw;
        if (s_capas_on) { P->lay->capa = 1; P->lay->capa_dv = P->sy - y; P->lay->capa_vh = P->vh; P->lay->fij_lo = -(1 << 29); P->lay->fij_hi = 1 << 29; P->lay->fij_mal = 0; }
        fb_target_begin(d, (uint32_t)s_fw, (uint32_t)m); fb_fill_rect(0, 0, (uint32_t)s_fw, (uint32_t)m, 0x00FFFFFF); wl_paint(P->lay, 0, 0, s_fw, m, P->sx, y); fb_target_end();
        if (s_capas_on) {                                             /* un pegajoso de esta tira puede estrechar por donde vale lo pintado */
            P->lay->capa = 0; int a = P->sy + P->lay->fij_lo, b = P->sy + (P->lay->fij_hi > (1 << 28) ? (1 << 28) : P->lay->fij_hi);
            if (a > s_capas_min) S->fix_symin = s_capas_min = a;
            if (b < s_capas_max) S->fix_symax = s_capas_max = b;
            if (P->lay->fij_mal) { if (y0 >= P->sy) { if (y0 - P->vh < s_capas_max) S->fix_symax = s_capas_max = y0 - P->vh; } else if (y1 > s_capas_min) S->fix_symin = s_capas_min = y1; }      /* aqui hay algo que no va por capas: vale hasta que asome */
        }
        y += m;
    }
    s_fi_ok = 0; P->lay->scroll_x = P->sx; P->lay->scroll_y = P->sy; wp_vivos(P, -1); wn_medida.tro_n++; wn_medida.tro_ms += (uint32_t)(timer_get_uptime_ms() - t0);
    if (y0 < s_lo || y1 > s_lo + s_n) an_pon(y0, y1, s_cap, &s_lo, &s_n);
    if (y0 <= s_val1 && y1 >= s_val0) { if (y0 < s_val0) s_val0 = y0; if (y1 > s_val1) s_val1 = y1; }
    if (s_val0 < s_lo) s_val0 = s_lo;
    if (s_val1 > s_lo + s_n) s_val1 = s_lo + s_n;
    anuncia(0, y0, y1, t0, s_capas_on ? W3F_CAPAS : 0);
}
/* SOMA_1132_FIRMA: la pagina ha cambiado y la vista no: solo los cuadros distintos. 0 = hay que pintarla entera */
/* SOMA_1305_SCROLL: las filas [lo, lo + n) del documento en su sitio del anillo; con capas, sin los fijos */
static void pinta_filas(int vw, int lo, int n, int base, int cap, int capas)
{
    for (int y = lo; y < lo + n;) {
        const int m = an_tramo(base, cap, y, lo + n); uint32_t *d = (uint32_t *)W3_SURF_VA + (size_t)an_fila(base, cap, y) * (size_t)vw;
        if (capas) { P->lay->capa = 1; P->lay->capa_dv = P->sy - y; P->lay->capa_vh = P->vh; }
        fb_target_begin(d, (uint32_t)vw, (uint32_t)m); fb_fill_rect(0, 0, (uint32_t)vw, (uint32_t)m, 0x00FFFFFF); wl_paint(P->lay, 0, 0, vw, m, P->sx, y); fb_target_end(); P->lay->capa = 0; y += m;
    }
}
static int capas_valen(void) { return !P->lay->fij_mal && P->lay->fij_lo <= 0 && P->lay->fij_hi >= 0; }      /* lo que se ha visto de los fijos permite pintarlos aparte (SOMA_1305: tambien si ahora no hay ninguno a la vista) */
static void capas_publica(int vw, const uint32_t *ov)
{
    int32_t r[W3_NFIX][4]; uint32_t alfa; memset(r, 0, sizeof r); S->nfix = wp_fijos_rect(P, ov, vw, r, W3_NFIX, &alfa); S->fix_alfa = alfa; for (int i = 0; i < W3_NFIX; i++) for (int j = 0; j < 4; j++) S->fix[i][j] = r[i][j];
    S->fix_symin = s_capas_min = P->sy + P->lay->fij_lo; S->fix_symax = s_capas_max = P->sy + (P->lay->fij_hi > (1 << 28) ? (1 << 28) : P->lay->fij_hi); s_capas_on = 1;
    s_toc_min = P->sy + P->lay->toc_lo; s_toc_max = P->sy + P->lay->toc_hi; s_remi_sy = P->sy; s_remi = 0; for (int i = 0; i < P->lay->nfij; i++) s_remi += P->lay->fij[i][4];
}
/* lo que la capa de los fijos necesita cuando la pagina se mueve o cambia algo debajo: los remiendos, o toda si algo va a pasar por encima de un fijo */
static void capas_sigue(int vw, int vh, int cambio)
{
    if (!s_capas_on || P->lay_busy || !P->lay) return;
    uint32_t *ov = (uint32_t *)W3_SURF_VA + (size_t)s_fw * (size_t)s_cap; struct wlay *L = P->lay;
    if (P->sy < s_toc_min || P->sy > s_toc_max) {
        const int c0 = s_capas_min, c1 = s_capas_max; L->fij_lo = -(1 << 29); L->fij_hi = 1 << 29;      /* los pegajosos no han cambiado: su margen, el de antes */
        if (wp_fijos(P, ov, vw, 0, 0, vw, vh)) { capas_publica(vw, ov); s_ov_sucia = 1; S->fix_symin = s_capas_min = c0; S->fix_symax = s_capas_max = c1; }
        else { s_capas_min = s_capas_max = -1; s_falta_margen = 1; }      /* no se puede: en la vuelta siguiente, la vista entera */
    } else if (s_remi && (cambio || P->sy != s_remi_sy)) { if (wp_remienda(P, ov, vw, 0, 0, vw, vh)) s_ov_sucia = 1; s_remi_sy = P->sy; }
    L->scroll_x = P->sx; L->scroll_y = P->sy;
}
static int cambios(uint64_t now, int vw, int vh, int doc_h, int fl)
{
    if (s_fi_ok != 1 || s_lo + s_n > (doc_h > P->sy + vh ? doc_h : P->sy + vh)) return 0;
    int a = 0, b = 0, f = 0, k = wp_cambios(P, (uint32_t *)W3_SURF_VA, (uint32_t *)W3_SURF_VA + (size_t)s_fw * (size_t)s_cap, s_fw, s_lo, s_n, s_base, s_cap, !s_over, s_capas_on, &a, &b, &f);
    if (k < 0) { s_fi_ok = 0; return 0; }
    if (s_capas_on) {
        if (!capas_valen()) { s_fi_ok = 0; return 0; }
        int32_t antes[W3_NFIX][4]; int na = S->nfix; memcpy(antes, S->fix, sizeof antes); uint32_t *ov = (uint32_t *)W3_SURF_VA + (size_t)s_fw * (size_t)s_cap; if (wp_remienda(P, ov, vw, 0, 0, vw, vh)) f = 1;
        capas_publica(vw, ov); if (na != S->nfix || memcmp(antes, S->fix, (size_t)na * sizeof antes[0])) f = 1;
    }
    uint32_t w = s_capas_on ? W3F_CAPAS : (fl & 1) ? W3F_FIXED : 0;
    if (f) anuncia(2, a < b ? a : s_lo, a < b ? b : s_lo + 1, now, w); else if (k) anuncia(0, a, b, now, w);
    wn_medida.tro_n += (uint32_t)k; wn_medida.tro_ms += (uint32_t)(timer_get_uptime_ms() - now); return 1;
}
static void publish(int force)
{
    if (!P) return;
    pin_mira();
    s_falta_margen = 0;
    if (P->vw > 0 && P->vh > 0 && !P->lay_busy) {
        uint64_t k = page_key(), now = timer_get_uptime_ms();
        int vw = P->vw, vh = P->vh, doc_h = wp_doc_height(P), fl = scan_flags();
        if (P->sy != s_last_sy) { s_dir = P->sy > s_last_sy ? 1 : -1; s_last_sy = P->sy; s_scroll_ms = now; }
        int base_over = P->lay && doc_h > vh && !P->dlg.on && !P->dd_sel && (!P->focus || now - s_scroll_ms < 1500);
        int over = !(fl & 1) && base_over;
        /* SOMA_525_CAPAS: con fijos o pegajosos se prueba a pintar en dos capas (ver W3F_CAPAS); si no se puede (un pegajoso visible
         * que aun se mueve con la pagina, demasiados fijos, uno que tapa media vista, la superficie no da para tanto), no se vuelve a
         * probar hasta que cambie la pagina o la vista se aleje */
        int capas = 0, quieta = s_fi_ok == 1 && !s_over && (fl & 1) && vw == s_fw && P->sx == s_fsx && P->sy == s_lo && vh == s_n;      /* SOMA_1132: ya se sabe que en dos capas no va: con pintar lo que cambia basta */
        if (!quieta && (fl & 1) && base_over && wp_pinza_pc == 100 /* SOMA_1335_FIJOS: ampliada con los dedos, lo fijo se mueve con la pagina hasta que se le empuja: la vista exacta */ && (uint64_t)vw * (uint64_t)vh * 3u * 4u <= W3_SURF_MAX &&
            !(s_capas_no_gen == P->gen && s_capas_no_lay == P->lay && P->sy >= s_capas_no_sy - vh && P->sy <= s_capas_no_sy + vh) &&
            !(s_fw == vw && s_capas_no_sy == P->sy && now - s_capas_no_t < 1000)) {      /* SOMA_1113: cargando, la pagina cambia muchas veces por segundo: probarlo en cada una era pintar dos veces */ over = 1; capas = 1; }
        int vista = vw != s_fw || P->sx != s_fsx || wp_pinza_pc != s_pin_fr || over != s_over || vh > s_cap || (over ? P->sy >= s_lo + s_n || P->sy + vh <= s_lo : P->sy != s_lo || s_n != vh);
        int y0 = 0, y1 = 0, t = vh / 4 < 64 ? 64 : vh / 4, plan = vista || !over ? 0 : an_plan(P->sy, vh, doc_h, s_lo, s_n, s_cap, s_dir, t, &y0, &y1);
        const int mismo = !vista && over && now - s_scroll_ms < 1000 && s_cap >= vh + 2 * ORILLA && s_n > vh;      /* SOMA_1305: el anillo sigue valiendo aunque haya que repintar */
        if (!vista && s_capas_on && (P->sy < s_capas_min || P->sy > s_capas_max)) vista = 1;   /* SOMA_525_CAPAS: un pegajoso cambia */
        if (!vista && over && (s_val0 > s_lo || s_val1 < s_lo + s_n)) {   /* SOMA_1305: queda margen de antes de cambiar la pagina: primero ese, por el lado hacia el que se va */
            const int fin = s_lo + s_n, abajo = s_val1 < fin && (s_dir >= 0 || s_val0 <= s_lo);
            if (plan == 2) { s_lo = s_val0; s_n = s_val1 - s_val0; plan = an_plan(P->sy, vh, doc_h, s_lo, s_n, s_cap, s_dir, t, &y0, &y1); if (plan < 0) vista = 1; }      /* no ha dado tiempo: lo viejo no cuenta */
            else { plan = 1; if (abajo) { y0 = s_val1; y1 = y0 + t < fin ? y0 + t : fin; } else { y1 = s_val0; y0 = y1 - t > s_lo ? y1 - t : s_lo; } }
        }
        int repaint = vista || (k != s_key);
        s_paint_due = 0;
        if (repaint && !vista && plan != 2 && P->phase == WP_IMAGES && now - s_paint_t < pinta_min(now)) { repaint = 0; plan = 0; s_paint_due = 1; }
        /* SOMA_1305_SCROLL: desplazandose, con el anillo valido, lo que cambia (fotos que llegan, un carrusel) se lleva como mucho un cuarto del tiempo: primero, que haya pagina pintada por delante */
        const int luego = repaint && mismo && !vista && now - s_scroll_ms < 250 && now - s_paint_t < (s_pinta_ms * 4 > 150 ? 150 : s_pinta_ms * 4); if (luego) { repaint = 0; s_paint_due = 1; }
        if (repaint && !vista && capas == s_capas_on && cambios(now, vw, vh, doc_h, fl)) { s_key = k; s_paint_t = now; repaint = 0; pinta_costo(now); }
        if (repaint) {
            int n = vh, lo = P->sy, cap = vh, base = -1; s_fi_ok = 0;
            if (over) {
                cap = vh * 3; if (cap > doc_h) cap = doc_h; if (cap > W3_FRAME_MAX_H) cap = W3_FRAME_MAX_H;
                int max = (int)(W3_SURF_MAX / 4u / (uint64_t)vw) - (capas ? vh : 0); if (cap > max) cap = max;
                if (cap < vh) cap = vh;
                lo = P->sy - ORILLA; if (lo < 0) lo = 0;
                n = P->sy + vh + ORILLA - lo; if (n > doc_h - lo) n = doc_h - lo; if (n < P->sy + vh - lo) n = P->sy + vh - lo;
                if (n > cap) { n = cap; if (lo + n < P->sy + vh) lo = P->sy + vh - n; }
                /* SOMA_1305_SCROLL: si lo pintado sigue siendo de aqui, se pinta encima, en su sitio del anillo, y el margen se queda: se tiraba, y si la pagina cambiaba mientras se
                 * desplazaba (fotos que llegan, una cabecera que encoge) asomaba en blanco lo que ya estaba pintado */
                if (mismo && cap == s_cap && lo >= s_lo && lo + n <= s_lo + s_n && s_lo + s_n <= doc_h && capas == s_capas_on) base = s_base;
            }
            int otro = k != s_key; s_key = k; if (otro) s_paint_t = now;
            int ok_capas = 0; wp_vivos(P, 0);
            if (capas) {                                              /* SOMA_525_CAPAS. SOMA_1305_SCROLL: primero los fijos, que es lo barato y lo que casi siempre dice que no */
                uint32_t *ov = (uint32_t *)W3_SURF_VA + (size_t)vw * (size_t)cap; P->lay->fij_lo = -(1 << 29); P->lay->fij_hi = 1 << 29;
                ok_capas = wp_fijos(P, ov, vw, 0, 0, vw, vh) && capas_valen();
                if (ok_capas) {
                    capas_publica(vw, ov); S->frame_ovh = vh;
                    pinta_filas(vw, lo, n, base < 0 ? lo : base, cap, 1); ok_capas = capas_valen();
                    if (ok_capas) { S->fix_symin = s_capas_min = P->sy + P->lay->fij_lo; S->fix_symax = s_capas_max = P->sy + (P->lay->fij_hi > (1 << 28) ? (1 << 28) : P->lay->fij_hi); }
                }
                if (!ok_capas) {                                    /* la vista exacta, como siempre */
                    n = cap = vh; lo = P->sy; over = 0; capas = 0; base = -1; wp_vivos(P, 0);
                    s_capas_no_gen = P->gen; s_capas_no_lay = P->lay; s_capas_no_sy = P->sy; s_capas_no_t = now;
                } else wp_vivos_capas(P, 1);
                P->lay->scroll_x = P->sx; P->lay->scroll_y = P->sy;
            }
            if (!capas) {
                if (base >= 0) { pinta_filas(vw, lo, n, base, cap, 0); P->lay->scroll_x = P->sx; P->lay->scroll_y = P->sy; }
                else {
                fb_target_begin((uint32_t *)W3_SURF_VA, (uint32_t)vw, (uint32_t)n);
                fb_fill_rect(0, 0, (uint32_t)vw, (uint32_t)n, 0x00FFFFFF);
                if (P->lay) { wl_paint(P->lay, 0, 0, vw, n, P->sx, lo); P->lay->scroll_x = P->sx; P->lay->scroll_y = P->sy; }
                wp_dlg_pinta(P);                                  /* SOMA_983 */
                fb_target_end(); }
            }
            wp_vivos(P, -1); wn_medida.pin_n++; wn_medida.pin_ms += (uint32_t)(timer_get_uptime_ms() - now); pinta_costo(now);
            if (!ok_capas) { S->frame_ovh = 0; S->nfix = 0; s_capas_on = 0; }
            s_fw = vw; s_fsx = P->sx; s_pin_fr = wp_pinza_pc; s_over = over; s_cap = cap; if (base < 0) { s_base = s_lo = lo; s_n = n; } s_val0 = lo; s_val1 = lo + n;
            anuncia(base < 0 ? 1 : ok_capas ? 2 : 0, lo, lo + n, now, ok_capas ? W3F_CAPAS : (fl & 1) ? W3F_FIXED : 0);
            if (over) s_falta_margen = 1;
            { static uint64_t antes; if (now - antes < 1000 && base < 0 && !P->dlg.on && !P->dd_sel) s_fi_ok = wp_firma_fin(P, s_fw, s_lo, s_n, s_capas_on); antes = now; }      /* SOMA_1132: esta cambiando seguido */
        } else {
            if (over && s_capas_on && (k == s_key || luego)) capas_sigue(vw, vh, 0);
            if (plan > 0) {
            /* el margen, solo si no hay prisa: una pagina que cambia sin parar tira lo pintado antes de que se vea */
            if (plan == 2 || now - s_paint_t > 120 || now - s_scroll_ms < 1000) tira(y0, y1);
            s_falta_margen = 1;
            }
            if (s_ov_sucia) anuncia(2, s_lo, s_lo + 1, now, W3F_CAPAS);
        }
        if (!repaint && !vista && k == s_key && P->lay && !P->dlg.on && !P->dd_sel) {      /* SOMA_1113_TROZOS: un GIF, un marco: solo su sitio */
            int a = 0, b = 0, t = wp_trozos(P, (uint32_t *)W3_SURF_VA, s_fw, s_lo, s_n, s_base, s_cap, !s_over, s_capas_on, &a, &b);
            if (t) { capas_sigue(vw, vh, 1); anuncia(0, a, b, now, s_capas_on ? W3F_CAPAS : (fl & 1) ? W3F_FIXED : 0); wn_medida.tro_n += (uint32_t)t; wn_medida.tro_ms += (uint32_t)(timer_get_uptime_ms() - now); }
            /* SOMA_1132: con lo pintado al dia, se apunta como ha quedado, para la proxima vez que algo cambie. Mientras se desplaza, no: ya se hara */
            if (!s_fi_ok && plan <= 0) { if (now - s_scroll_ms > 120) s_fi_ok = wp_firma_fin(P, s_fw, s_lo, s_n, s_capas_on); else s_falta_margen = 1; }
        }
    }
    fill_state();
    uint32_t h = state_hash();
    if (h != s_shash || force) { s_shash = h; post_state(); }
}

/* SOMA_523_NAVEGADOR: DESPLAZAMIENTO EN MITAD DE UN TRABAJO LARGO. web_yield acaba de recibir un W3C_SCROLL: se aplica y, si la
 * maquetacion que hay es la de este documento y nadie la esta rehaciendo, se pinta y se publica el fotograma ya (como hace el
 * compositor de Chrome mientras el hilo principal ejecuta JavaScript). Si no se puede pintar ahora, al menos queda aplicado y el
 * nucleo lo sabe (seq_done): el fotograma llegara en cuanto acabe el trabajo. */
static int s_dentro_ya, s_luego;                       /* s_luego (SOMA_983): una orden que espera a que acabe el script parado en un dialogo */
static void publica_ya(void) { publish(1); }
/* el trabajo largo puede ir por una pila cualquiera (la del interprete de JavaScript, la de una funcion async): el pintado va por
 * una pila propia de 512 KiB, recien estrenada cada vez */
static void en_pila_propia(void (*fn)(void))
{
    __asm__ volatile ("movq %%rsp, %%rbx\n\tmovq %0, %%rsp\n\tcall *%1\n\tmovq %%rbx, %%rsp"
                      : : "r"((uint64_t)(uintptr_t)s_pstk_hi - 64), "r"(fn)
                      : "rbx", "rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11", "cc", "memory");
}
static void desplaza_ya(void)
{
    if (C->magic != W3_MAGIC || C->op != W3C_SCROLL || !P) { S->seq_done = C->seq; return; }
    int m = wp_doc_height(P) - P->vh; if (m < 0) m = 0;
    P->sx = C->a[0] < 0 ? 0 : C->a[0]; P->sy = C->a[1] < 0 ? 0 : C->a[1] > m ? m : C->a[1];
    S->seq_done = C->seq;
    if (!s_pstk_lo) { s_pstk_lo = (char *)kmalloc(512u << 10); if (s_pstk_lo) s_pstk_hi = s_pstk_lo + (512u << 10); }
    if (!s_dentro_ya && s_pstk_lo && P->lay && !P->lay_busy && P->doc && P->lay->d == P->doc && !P->lay->painting) {
        s_dentro_ya = 1; en_pila_propia(publica_ya); s_dentro_ya = 0;
    } else post_state();
}

/* SOMA_983_DIALOGOS: el script esta parado en alert, confirm o prompt (web_dialogo.inc). Lo que hace el usuario va al cuadro; ir a otra pagina lo
 * cierra, y la orden se atiende al volver (ws_main); el resto, lo que no toca a la pagina */
static void run_cmd(void);
static void dialogo_gira(struct wpage *p)
{
    if (!s_pstk_lo) { s_pstk_lo = (char *)kmalloc(512u << 10); if (s_pstk_lo) s_pstk_hi = s_pstk_lo + (512u << 10); }
    if (!s_dentro_ya && s_pstk_lo) { s_dentro_ya = 1; en_pila_propia(publica_ya); s_dentro_ya = 0; }
    long r = ws3(SYS_WEB_WAIT, 120, 0, 0); const int32_t *a = C->a; const char *d = (const char *)(W3_IN_VA + sizeof(struct w3_cmd));
    if (r == 2) { p->stop = 1; js_corta = 1; return; }                    /* SOMA_1327: y el script, que puede volver a preguntar sin fin */
    if (r != 1 || C->magic != W3_MAGIC || C->len > W3_CMD_DATA_MAX) return;
    switch (C->op) {
    case W3C_NAVIGATE: case W3C_HISTORY: s_luego = 1; p->dlg.on = 0; p->dlg.si = 0; p->stop = 1; js_corta = 1; return;
    case W3C_MOVE: wp_dlg_raton(p, 0, a[0], a[1]); break;
    case W3C_CLICK: wp_dlg_raton(p, a[5] ? a[5] == 2 : 1, a[0], a[1]); break;
    case W3C_KEY: wp_dlg_tecla(p, a[0], d, a[1]); break;
    case W3C_VIEWPORT: if (a[0] > 0 && a[1] > 0 && a[0] <= W3_MAX_W && a[1] <= W3_MAX_H) { p->vw = a[0]; p->vh = a[1]; p->need_style = 1; } break;
    case W3C_PESTANA: s_luego = 1; p->dlg.on = 0; p->dlg.si = 0; js_corta = 1; return;
    case W3C_HIT: case W3C_GET_HIST: case W3C_CONSOLA: case W3C_SEL_TEXT: case W3C_GET_IMG: run_cmd(); return;
    default: S->reply_len = 0; S->reply_status = 0; break;
    }
    S->seq_done = C->seq; publish(1);
}

/* SOMA_203: COOKIES Y ALMACENAMIENTO A SALVO DE UNA CAIDA. Cuando cambian, se entrega al nucleo una copia (como mucho una por
 * segundo); el nucleo la guarda sin interpretarla y se la devuelve al proceso siguiente si este se cae. */
static uint32_t s_sv_ck, s_sv_st; static uint64_t s_sv_ms;
static void save_state(void)
{
    uint64_t now = timer_get_uptime_ms();
    if (wp_es_privado()) return;                                        /* SOMA_831_PRIVADO: lo privado no sale del proceso */
    if (!P || (wn_cookie_gen() == s_sv_ck && wp_store_gen() == s_sv_st) || now - s_sv_ms < 1000) return;
    s_sv_ms = now;
    struct wb b = { 0, 0, 0, 0 }; uint32_t hd[2] = { W3_SAVE_MAGIC, 0 };
    uint32_t cn = wn_cookie_export(0, 0); uint8_t *ck = (uint8_t *)kmalloc(cn); if (!ck) return;          /* SOMA_961: lo que ocupe */
    hd[1] = wn_cookie_export(ck, cn);
    wb_addn(&b, (const char *)hd, 8); wb_addn(&b, (const char *)ck, hd[1]); kfree(ck);
    wp_store_export(P, &b);
    if (!b.err && b.p && b.len <= W3_SAVE_MAX && ws3(SYS_WEB_POST, W3P_SAVE, (long)(uintptr_t)b.p, (long)b.len) == 0) { s_sv_ck = wn_cookie_gen(); s_sv_st = wp_store_gen(); }
    wb_free(&b);
}
static void restore_state(void)
{
    long n = ws3(SYS_WEB_FS, 1, 0, 0);
    if (n < 8 || (uint64_t)n > W3_SAVE_MAX) return;
    uint8_t *d = (uint8_t *)kmalloc((size_t)n); if (!d) return;
    memcpy(d, (const void *)(W3_IN_VA + W3_FILE_OFF), (size_t)n);
    uint32_t hd[2]; memcpy(hd, d, 8);
    if (hd[0] == W3_SAVE_MAGIC && hd[1] <= (uint32_t)n - 8) {
        if (hd[1]) (void)wn_cookie_import(d + 8, hd[1]);
        (void)wp_store_import(P, d + 8 + hd[1], (uint32_t)n - 8 - hd[1]);
    }
    kfree(d);
    s_sv_ck = wn_cookie_gen(); s_sv_st = wp_store_gen();
}

/* ------------------------------------------------------------ ordenes */
static void reply(int status, const void *d, uint32_t n);
static char *texto_grande(void) { static char *t; if (!t) t = (char *)kmalloc(W3_REPLY_MAX); return t; }      /* SOMA_1324: 160 KB: en el monton; el programa no puede pasar de 12 MiB con sus datos vacios */
/* SOMA_984_PESTANAS: otra pagina pasa a ser la que se ve: lo guardado de la anterior no vale */
static void cambia_vista(struct wpage *q)
{
    P = q; s_key = 0; s_fi_ok = 0; wp_firma_olvida(); s_shash = 0; s_fw = s_n = 0; s_last_sy = P->sy; s_scan_lay = 0; s_capas_no_lay = 0; s_capas_on = 0; s_paint_due = 0; s_mx = s_my = -1;
}
static void pestana(int que, uint32_t id)
{
    if (que == 1 && id) {
        int viva = 0; struct wpage *q; if (P && P->id != id) P->dd_sel = 0;      /* SOMA_1328: un desplegable abierto se cierra al irse, y no se queda para el clic siguiente */
        if (P && !P->doc && !P->hn && !wp_pag_id(id)) { P->id = id; q = P; }      /* la que se creo al arrancar: aun sin usar */
        else { while (h_used > (h_end - W3_HEAP_VA) / 5 * 3 && wp_pags_desaloja(P)) { } q = wp_pag_ve(id, P->vw, P->vh, &viva); }
        if (q && q != P) cambia_vista(q);
        int32_t r = q ? viva : 0; publish(1); reply(1, &r, sizeof r);
    } else if (que == 2) { struct wpage *q = wp_pag_id(id); if (q && q != P) wp_free(q); }
    else if (que == 3) {
        static struct w3_pest L[24]; struct wpage *q[24]; int n = wp_pags(q, 24); memset(L, 0, sizeof L);
        for (int i = 0; i < n; i++) { L[i].id = q[i]->id; L[i].quiere = q[i]->quiere; q[i]->quiere &= WPQ_CERRAR; scopy(L[i].titulo, q[i]->title, sizeof L[i].titulo); scopy(L[i].url, q[i]->url, sizeof L[i].url); }
        reply(1, L, (uint32_t)n * sizeof L[0]);
    } else if (que == 4) { struct wpage *q[24]; int n = wp_pags(q, 24); for (int i = 0; i < n; i++) if (q[i] != P) wp_free(q[i]); }
}
static void reply(int status, const void *d, uint32_t n)
{
    if (n > W3_REPLY_MAX) n = W3_REPLY_MAX;
    if (n) memcpy(S->reply, d, n);
    S->reply_len = n; S->reply_status = status;
}
static void run_cmd(void)
{
    if (C->magic != W3_MAGIC || C->len > W3_CMD_DATA_MAX) ws_exit(-78);
    const char *d = (const char *)(W3_IN_VA + sizeof(struct w3_cmd));     /* el nucleo deja un 0 detras de los datos */
    const int32_t *a = C->a;
    reseed(C->seed);
    S->reply_len = 0; S->reply_status = 0; S->blob_len = 0; S->blob_va = 0;
    if (C->op == W3C_INIT) {
        s_unix0 = C->u64; s_up0 = timer_get_uptime_ms(); tls13_verify = a[2]; if (a[5]) wjs_zona_pon(a[5] - 10, a[6]);
        if (a[4] > 0 && (uint64_t)a[4] << 20 <= W3_HEAP_MAX && W3_HEAP_VA + ((uint64_t)a[4] << 20) > h_end)
            h_end = W3_HEAP_VA + ((uint64_t)a[4] << 20);             /* SOMA_341_NAVEGADOR_MEMORIA: solo crece (lo ya repartido sigue dentro) */
        net_ip[0] = (uint8_t)(a[3] >> 24); net_ip[1] = (uint8_t)(a[3] >> 16); net_ip[2] = (uint8_t)(a[3] >> 8); net_ip[3] = (uint8_t)a[3];
        wp_medio_manda = medio_manda;                                     /* SOMA_1032 */
        if (!P) { wf_para_webs(); P = wp_new(); if (P) restore_state(); }
        if (!P) ws_exit(-79);
        wp_set_viewport(P, a[0], a[1]);
    } else if (P && (C->op == W3C_NAVIGATE || C->op == W3C_HISTORY) && a[7] == W3_NET_MARCA) {   /* SOMA_849_RED_ACTUAL */
        if (C->u64) { s_unix0 = C->u64; s_up0 = timer_get_uptime_ms(); }          /* SOMA_961: la hora y la zona de ahora (pudo ponerse por la red despues) */
        if (a[4]) wjs_zona_pon(a[4] - 10, a[5]);
        net_ip[0] = (uint8_t)((uint32_t)a[6] >> 24); net_ip[1] = (uint8_t)((uint32_t)a[6] >> 16); net_ip[2] = (uint8_t)((uint32_t)a[6] >> 8); net_ip[3] = (uint8_t)a[6];
    }
    if (C->op != W3C_INIT && P) switch (C->op) {
    case W3C_NAVIGATE: P->stop = 0; wp_navigate(P, d, a[0]); break;
    case W3C_HISTORY: P->stop = 0; wp_history_go(P, a[0]); break;
    case W3C_VIEWPORT: if (a[0] > 0 && a[1] > 0 && a[0] <= W3_MAX_W && a[1] <= W3_MAX_H) wp_set_viewport(P, a[0], a[1]); break;
    case W3C_SCROLL: { int m = wp_doc_height(P) - P->vh; if (m < 0) m = 0; P->sx = a[0] < 0 ? 0 : a[0]; P->sy = a[1] < 0 ? 0 : a[1] > m ? m : a[1]; break; }
    case W3C_MOVE: s_mx = a[0]; s_my = a[1]; if (P->lay) (void)wp_raton(P, 0, a[0], a[1], 0, a[2], 0); break;
    case W3C_CLICK: s_mx = a[0]; s_my = a[1]; 
        if (a[5]) { int32_t r = wp_raton(P, a[5], a[0], a[1], a[2], a[3], a[4]); if (a[5] == 5) reply(1, &r, sizeof r); }   /* SOMA_970 */
        else wp_mouse_click(P, a[0], a[1], a[2], a[3], a[4]);
        break;
    case W3C_KEY: wp_key(P, a[0], d, a[1]); break;
    case W3C_SELECT: { struct wpage *F = wp_foco(P, 0, 0); if (F->dd_sel) { if (a[0] >= 0) wp_select_choose(F, F->dd_sel, a[0]); else F->dd_sel = 0; } break; }
    case W3C_EVAL: { char o[64]; wp_eval_js(P, d, o, sizeof o); break; }
    case W3C_FIND: wp_find_scroll(P, d); break;
    case W3C_ZOOM: if (a[4] == 3) wp_ancla(P, a[2], a[3], (uint32_t)a[5]); else { wp_zoom(P, a[0], a[1], a[4], a[2], a[3]); pin_apunta(); } break;   /* SOMA_532_ZOOM; SOMA_1334_PINZA: a = {zoom de la pagina, pinza (0 = 100), x, y del punto que no se mueve} */
    case W3C_ALERT_ACK: P->alert_pending = 0; break;
    case W3C_SEL: (void)wp_sel(P, a[0], a[1], a[2]); break;                          /* SOMA_818_SELECCION */
    case W3C_BUSCA: { static char q[128]; uint32_t l = C->len < sizeof q - 1 ? C->len : sizeof q - 1; memcpy(q, d, l); q[l] = 0;   /* SOMA_830 */
        int32_t r[2] = { 0, 0 }; (void)wp_busca(P, q, a[0], &r[0], &r[1]); reply(1, r, sizeof r); break; }
    case W3C_PESTANA:
        if (a[0] == 5) {                                                             /* SOMA_1332: si no hay memoria, nada: se cargara al verla */
            while (h_used > (h_end - W3_HEAP_VA) / 5 * 3 && wp_pags_desaloja(P)) { }
            if (h_used <= (h_end - W3_HEAP_VA) / 5 * 3) (void)wp_abre_fondo(P, (uint32_t)a[1], d, a[2]);
            break;
        }
        pestana(a[0], (uint32_t)a[1]); break;                          /* SOMA_984 */
    case W3C_PRIVADO: { pestana(4, 0);                                               /* lo de un modo no sigue vivo en el otro */  int32_t m = wp_privado(P, a[0]); s_sv_ck = wn_cookie_gen(); s_sv_st = wp_store_gen(); reply(1, &m, 4); break; }   /* SOMA_831_PRIVADO: lo de antes no se vuelve a entregar */
    case W3C_MEDIO: if (a[7] == 9) wp_completa_fuera(P); else if (a[7]) wp_medio_orden((uint32_t)a[0], a[7], a[2]); else wp_medio_estado((uint32_t)a[0], a[1], a[2], a[3], a[4], a[5], a[6], d); break;   /* SOMA_1032_VIDEO */
    case W3C_GUARDA: { uint32_t l = 0; while (l < C->len && d[l]) l++; int r = l < C->len ? wp_guarda(P, a[0], a[1], d, d + l + 1, a[2]) : 0; reply(r, "", 0); break; }   /* SOMA_1121_GUARDA */
    case W3C_GUARDA_VA: { char t[200]; t[0] = (char)('0' + wp_guarda_va(t + 1, sizeof t - 1)); uint32_t l = 1; while (t[l]) l++; reply(1, t, l); break; }
    case W3C_ELEMS: { static char t[48 * 1024]; int n = wp_elementos(P, t, sizeof t); reply(n > 0 ? 1 : 0, t, n > 0 ? (uint32_t)n : 0); break; }   /* SOMA_1023_ELEMENTOS */
    case W3C_MEDIDAS: { static char t[1200]; int n = wp_medidas(P, a[0], t, sizeof t); reply(n > 0 ? 1 : 0, t, n > 0 ? (uint32_t)n : 0); break; }   /* SOMA_1326 */
    case W3C_TEXTO: { char *t = texto_grande(); if (!t) { reply(0, "", 0); break; } int n = a[2] > a[1] ? wp_texto_tramo(P, t, W3_REPLY_MAX, a[1], a[2]) : wp_texto(P, t, W3_REPLY_MAX, a[0]); reply(n > 0 ? 1 : 0, t, n > 0 ? (uint32_t)n : 0); break; }   /* SOMA_828 */
    case W3C_CONSOLA: { static char t[24 * 1024]; uint32_t h = 0; uint32_t n = wp_consola((uint32_t)a[0], t + 4, sizeof t - 4, &h); memcpy(t, &h, 4); reply(1, t, n + 4); break; }   /* SOMA_827 */
    case W3C_EVAL_RES: { static char o[4096]; o[0] = 0; wp_eval_js(P, d, o, sizeof o); uint32_t ol = 0; while (ol < sizeof o && o[ol]) ol++; reply(1, o, ol); break; }
    case W3C_IMPRIME: {                                                                  /* SOMA_826_PDF */
        static uint32_t *buf; static uint32_t cap; int32_t r[3] = { -1, 0, 0 };
        int w = a[0], h = a[1];
        if (a[2] < 0) { (void)wp_imprime(P, w, h, -1, 0); r[0] = 0; reply(1, r, sizeof r); break; }
        if (w >= 200 && h >= 200 && w <= 2400 && h <= 3400) {
            uint32_t n = (uint32_t)w * (uint32_t)h;
            if (n > cap) { if (buf) kfree(buf); buf = (uint32_t *)kmalloc(n * 4u); cap = buf ? n : 0; }
            if (buf) { r[0] = wp_imprime(P, w, h, a[2], buf); r[1] = w; r[2] = h; if (r[0] >= 0) { S->blob_va = (uint64_t)(uintptr_t)buf; S->blob_len = n * 4u; } }
        }
        reply(1, r, sizeof r); break; }
    case W3C_AUTOLLENA: { char u[160], k[160]; uint32_t i = 0; while (i < C->len && d[i] && i < sizeof u - 1) { u[i] = d[i]; i++; } u[i] = 0;   /* SOMA_824_CLAVES */
        uint32_t j = 0; i++; while (i < C->len && d[i] && j < sizeof k - 1) k[j++] = d[i++]; k[j] = 0;
        int32_t r = wp_autollena(P, u, k); reply(1, &r, sizeof r); break; }
    case W3C_SET_FILES: { static char r[2048]; uint32_t l = C->len < sizeof r - 1 ? C->len : sizeof r - 1; memcpy(r, d, l); r[l] = 0;   /* SOMA_823_SUBIR */
        int32_t n = wp_set_files(P, r); reply(1, &n, sizeof n); break; }
    case W3C_SEL_TEXT: {
        char *t = texto_grande(); if (!t) { reply(0, "", 0); break; }
        struct wpage *F = wp_foco(P, 0, 0); int n = a[0] == 1 ? (int)wu_copy(t, P->copia ? P->copia : "", W3_REPLY_MAX) : a[0] == 2 ? wp_sel_text(F, t, W3_REPLY_MAX) : wp_copia(F, t, W3_REPLY_MAX);   /* SOMA_969 */
        reply(n > 0 ? 1 : 0, t, n > 0 ? (uint32_t)n : 0); break;
    }
    case W3C_INNER_SCROLL:                             /* SOMA_203: si ninguna caja bajo el cursor puede moverse mas, la rueda es de la pagina */
        if (P->lay && wp_rueda(P, a[0], a[1], a[3], a[2], a[4])) reply(1, 0, 0);
        else __atomic_add_fetch(&P->scroll_req, a[2], __ATOMIC_RELEASE);
        break;
    case W3C_GET_TEXT: {
        struct wnode *n = P->doc ? wd_by_id(P->doc->root, d) : 0; struct wb b = { 0, 0, 0, 0 };
        if (n) wd_text_content(n, &b);
        reply(n ? 1 : 0, b.p, b.p ? b.len : 0); wb_free(&b); break;
    }
    case W3C_SET_TEXT: {
        uint32_t il = 0; while (il < C->len && d[il]) il++;
        struct wnode *n = (P->doc && il < C->len) ? wd_by_id(P->doc->root, d) : 0;
        if (n) { wd_set_text(P->doc, n, d + il + 1); P->need_style = 1; }
        reply(n ? 1 : 0, 0, 0); break;
    }
    case W3C_GET_HIST: reply(1, P->hist, sizeof P->hist); break;
    case W3C_SET_HIST: if (C->len == sizeof P->hist && a[0] >= 0 && a[0] <= WP_HIST && a[1] >= -1 && a[1] < a[0]) {
            memcpy(P->hist, d, sizeof P->hist); P->hn = a[0]; P->hpos = a[1];
            for (int i = 0; i < WP_HIST; i++) { P->hist[i].url[sizeof P->hist[i].url - 1] = 0; P->hist[i].title[sizeof P->hist[i].title - 1] = 0; }
        } break;
    case W3C_HIT: {
        char b[2048 + 2100]; uint32_t n = 0; b[0] = 0;
        if (P->lay && !P->lay_busy) {
            struct wnode *lk = 0; int hx = a[0], hy = a[1]; struct wpage *B = wp_bajo(P, &hx, &hy); struct wnode *nd = B->lay ? wl_hit(B->lay, hx, hy, &lk, 0) : 0;
            const char *h = lk ? wd_attr(lk, "href") : 0, *src = nd ? wl_img_src(nd) : 0;
            scopy(b, h ? h : "", 2048); while (b[n]) n++; n++;
            scopy(b + n, src ? src : "", 2048); while (b[n]) n++; n++;
        } else { b[1] = 0; n = 2; }
        reply(1, b, n); break;
    }
    case W3C_GET_IMG: {                                /* SOMA_203: Guardar/Copiar imagen. Los pixeles se quedan en el monton; el nucleo los copia de ahi */
        static struct w3_img_reply ir; const uint32_t *px = 0; int w = 0, h = 0;
        memset(&ir, 0, sizeof ir);
        ir.ok = wp_img_get(P, d, &px, &w, &h, ir.abs, sizeof ir.abs);
        if (ir.ok && w > 0 && h > 0 && (uint64_t)w * (uint64_t)h * 4u <= W3_BLOB_MAX) {
            ir.w = w; ir.h = h;
            if (a[0]) { S->blob_va = (uint64_t)(uintptr_t)px; S->blob_len = (uint32_t)w * (uint32_t)h * 4u; }
        } else ir.ok = 0;
        reply(1, &ir, sizeof ir); break;
    }
    case W3C_BAJA: { uint32_t n = P->baja_d && P->baja_n <= W3_BLOB_MAX ? P->baja_n : 0; if (n) { S->blob_va = (uint64_t)(uintptr_t)P->baja_d; S->blob_len = n; } reply(1, &n, sizeof n); break; }   /* SOMA_1012 */
    case W3C_CRASH:                                    /* solo pruebas: un fallo de verdad DENTRO de este proceso */
        if (a[0] == 1) __asm__ volatile ("ud2");
        else if (a[0] == 2) { for (volatile int z = 0;; z++) { } }
        else if (a[0] == 3) { for (;;) { char *m = (char *)kmalloc(1u << 20); if (!m) { m = (char *)(h_brk); } for (uint32_t i = 0; i < (1u << 20); i += 4096) m[i] = 1; } }
        else { volatile uintptr_t z = 8; *(volatile int *)z = 1; }
        break;
    default: break;
    }
    S->seq_done = C->seq;
}

static int now_falta(void) { uint64_t t = timer_get_uptime_ms(); return t - s_paint_t > 120 || t - s_scroll_ms < 1000 ? 1 : (int)(121 - (t - s_paint_t)); }
static void ws_main(void)
{
    wp_dlg_gira = dialogo_gira;
    { int web_aes_pon(void); (void)web_aes_pon(); }                      /* SOMA_1002_CIFRADO */
    for (;;) {
        if (s_luego) { s_luego = 0; run_cmd(); publish(1); }
        s_vuelta = timer_get_uptime_ms(); js_corta = 0;
        int next = P ? wp_tick(P, timer_get_uptime_ms()) : 200;
        s_vuelta = timer_get_uptime_ms(); js_corta = 0;
        if (P) { int k = wp_pags_late(P, timer_get_uptime_ms()); if (k < next) next = k; }                                    /* SOMA_984 */
        const uint64_t t_vuelve = timer_get_uptime_ms();         /* SOMA_1297_RITMO: "vuelve en 16 ms" se cuenta desde aqui, no desde que se acaba de pintar */
        wn_keepalive_prune();                                    /* SOMA_343_DESCARGAS: cierra las conexiones guardadas que caducaron */
        publish(0); save_state();
        h_devuelve(timer_get_uptime_ms());      /* SOMA_1345 */
        { const uint64_t g = timer_get_uptime_ms() - t_vuelve; next = (uint64_t)next > g ? next - (int)g : 1; }      /* SOMA_1297: una animacion que tardaba 10 ms en pintarse iba a 37 por segundo */
        if (s_paint_due && P) { const uint64_t w = timer_get_uptime_ms(), t = w - s_paint_t; const uint32_t m = pinta_min(w); int falta = t < m ? (int)(m - t) : 1; if (next > falta) next = falta; }   /* SOMA_342 */
        if (s_falta_margen && next > 8) next = now_falta();      /* SOMA_1033: el margen que falta, en este rato */
        if (next < 1) next = 1;
        if (next > 250) next = 250;
        uint64_t t_w = timer_get_uptime_ms(); long r = ws3(SYS_WEB_WAIT, next, 0, 0); wn_medida.ocio += (uint32_t)(timer_get_uptime_ms() - t_w);     /* SOMA_1104_TIEMPOS */
        s_vuelta = timer_get_uptime_ms(); js_corta = 0;
        if (r == 1) { run_cmd(); publish(1); }
        else if (r == 2 && P) P->stop = 1;
    }
}

__attribute__((section(".text._start"), used)) void _start(void)
{
    const uint64_t STK = 2u << 20;
    s_stk_lo = (char *)kmalloc(STK);
    if (!s_stk_lo) ws_exit(-80);
    s_stk_hi = s_stk_lo + STK;
    fb_offscreen_enable();
    /* SOMA_1635_DIBUJO_SIMD: aqui no hay nadie con quien repartirse los registros. AVX2, si lo tiene el procesador y el sistema lo guarda */
    { unsigned a, b, c, d, x = 0, y; int v = 0; __asm__ volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
      if (c & (1u << 27)) __asm__ volatile ("xgetbv" : "=a"(x), "=d"(y) : "c"(0));
      if ((x & 6) == 6) { __asm__ volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(7), "c"(0)); v = (b >> 5) & 1; }
      fb_simd_pon(v, 0); }
    /* el resto corre sobre una pila propia de 2 MiB (la del proceso son 64 KiB: el motor es recursivo) */
    __asm__ volatile ("movq %0, %%rsp\n\txorl %%ebp, %%ebp\n\tcall *%1" : : "r"((uint64_t)(uintptr_t)s_stk_hi - 64), "r"((void (*)(void))ws_main) : "memory");
    ws_exit(0);
}
