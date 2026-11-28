/* SOMA_370_SSH: ver ssh_tun.h */
#include "ssh_tun.h"
#include "mem.h"

static void cpy(char *d, uint32_t cap, const char *a)
{
    uint32_t k = 0; if (!d || !cap) return;
    for (; a && *a && k + 1 < cap; ) d[k++] = *a++;
    d[k] = 0;
}
#define BAR() __asm__ volatile ("" ::: "memory")

#if defined(__x86_64__) && !defined(WEB_HOST_TEST) && !defined(SOMA_HOST_TEST)
#include "sandbox.h"
#include "usermode.h"
#include "rng.h"
#include "thread.h"
uint64_t timer_get_uptime_ms(void);
extern const uint8_t _binary_sshtun_elf_start[], _binary_sshtun_elf_end[];
struct ssht { struct sbx_call c; struct uregion sh; int idx; struct ssht_ctl *ctl; };

static void sh_cp(struct ssht *t, uint32_t off, uint8_t *p, uint32_t n, int escribe)
{
    while (n) {
        uint32_t k = off >> 12, o = off & 0xFFFu, c = 4096u - o; if (c > n) c = n;
        uint8_t *f = (uint8_t *)(uintptr_t)t->sh.frames[k] + o;
        if (escribe) memcpy(f, p, c); else memcpy(p, f, c);
        off += c; p += c; n -= c;
    }
}
static int vivo(const struct ssht *t) { return t->idx >= 0 && usermode_proc_alive(t->idx); }
static void orden(struct ssht *t, uint32_t c) { t->ctl->cmd = c; BAR(); t->ctl->cmd_seq = t->ctl->cmd_seq + 1; }

struct ssht *ssht_abre(const struct ssht_param *p, char *err, uint32_t ecap)
{
    if (err && ecap) err[0] = 0;
    struct ssht *t = (struct ssht *)kmalloc(sizeof *t);
    struct ssht_req *q = (struct ssht_req *)kmalloc(sizeof *q);
    if (!t || !q) { if (t) kfree(t); if (q) kfree(q); cpy(err, ecap, "sin memoria"); return 0; }
    memset(t, 0, sizeof *t); t->idx = -1; memset(q, 0, sizeof *q);
    cpy(q->host, sizeof q->host, p->host); q->port = p->port ? p->port : 22; q->ms = 15000;
    q->cols = p->cols; q->filas = p->filas;
    cpy(q->usuario, sizeof q->usuario, p->usuario); cpy(q->clave, sizeof q->clave, p->clave);
    if (p->semilla) { memcpy(q->semilla, p->semilla, 32); q->hay_semilla = 1; }
    rng_bytes(q->azar, sizeof q->azar);
    cpy(q->huella_conocida, sizeof q->huella_conocida, p->huella_conocida);
    cpy(q->term, sizeof q->term, "xterm-256color");
    cpy(q->exec, sizeof q->exec, p->exec);
    sbx_prepare(&t->c, 0, (const uint8_t *)q, sizeof *q, SSHT_HEAP);
    const uint32_t caps = USER_SYS_NET_MASK | (1u << SYS_SLEEP) | (1u << SYS_UPTIME_MS);
    t->idx = sbx_lanza(&t->c, _binary_sshtun_elf_start, (size_t)(_binary_sshtun_elf_end - _binary_sshtun_elf_start), 24u * 3600u * 1000u, caps, &t->sh, SSHT_SH_VA, SSHT_SH_PAGES);
    { volatile uint8_t *v = (volatile uint8_t *)q; for (uint32_t i = 0; i < sizeof *q; ++i) v[i] = 0; }   /* clave, semilla y azar: fuera */
    kfree(q);
    if (t->idx < 0) { cpy(err, ecap, "no se pudo lanzar el cliente SSH aislado (sin procesos libres o memoria)"); kfree(t); return 0; }
    t->ctl = (struct ssht_ctl *)(uintptr_t)t->sh.frames[0];
    t->ctl->version = SSHT_VERSION; BAR(); t->ctl->magic = SSHT_MAGIC;
    return t;
}
int ssht_estado(struct ssht *t)
{
    if (!t) return SSHT_E_ERROR;
    BAR(); int e = t->ctl->estado;
    if (e >= 0 && !vivo(t)) return SSHT_E_ERROR;
    return e;
}
static void copia(char *d, const volatile char *s, uint32_t cap) { uint32_t k = 0; while (k + 1 < cap && s[k]) { char c = s[k]; d[k] = (uint8_t)c < 32 && c != '\n' ? ' ' : c; k++; } d[k] = 0; }
void ssht_info(struct ssht *t, char *huella, char *tipo, char *version, char *err, char *banner)
{
    if (huella) copia(huella, t->ctl->huella, 64);
    if (tipo) copia(tipo, t->ctl->tipo, 32);
    if (version) copia(version, t->ctl->version_srv, 96);
    if (err) { copia(err, t->ctl->err, 160); if (!err[0] && !vivo(t) && t->ctl->estado >= 0) cpy(err, 160, "el cliente SSH aislado termin\303\263"); }
    if (banner) copia(banner, t->ctl->banner, 512);
}
int ssht_intentos(struct ssht *t) { return t ? t->ctl->intentos : 0; }
void ssht_acepta(struct ssht *t, int si) { if (t && vivo(t)) orden(t, si ? SSHT_CMD_ACEPTA : SSHT_CMD_RECHAZA); }
void ssht_clave(struct ssht *t, const char *clave)
{
    if (!t || !vivo(t)) return;
    uint32_t k = 0; for (; clave && clave[k] && k + 1 < sizeof t->ctl->clave; ++k) t->ctl->clave[k] = clave[k];
    t->ctl->clave[k] = 0;
    orden(t, SSHT_CMD_CLAVE);
}
int ssht_envia(struct ssht *t, const void *d, uint32_t n)
{
    if (!t || t->ctl->estado != SSHT_E_LISTO || !vivo(t)) return -1;
    BAR();
    uint32_t w = t->ctl->tx_w, libre = SSHT_RING - (w - t->ctl->tx_r);
    if (libre > SSHT_RING) return -1;
    if (n > libre) n = libre;
    uint32_t off = w % SSHT_RING, c = SSHT_RING - off; if (c > n) c = n;
    sh_cp(t, SSHT_TX_OFF + off, (uint8_t *)(uintptr_t)d, c, 1);
    if (n > c) sh_cp(t, SSHT_TX_OFF, (uint8_t *)(uintptr_t)d + c, n - c, 1);
    BAR(); t->ctl->tx_w = w + n;
    return (int)n;
}
int ssht_recibe(struct ssht *t, void *b, uint32_t max)
{
    if (!t || !max) return 0;
    BAR();
    uint32_t r = t->ctl->rx_r, hay = t->ctl->rx_w - r;
    if (hay > SSHT_RING) return -1;                                   /* el proceso no puede mentir sobre el anillo */
    if (!hay) return 0;
    uint32_t c = hay < max ? hay : max, off = r % SSHT_RING, k = SSHT_RING - off;
    if (k > c) k = c;
    sh_cp(t, SSHT_RX_OFF + off, (uint8_t *)b, k, 0);
    if (c > k) sh_cp(t, SSHT_RX_OFF, (uint8_t *)b + k, c - k, 0);
    BAR(); t->ctl->rx_r = r + c;
    return (int)c;
}
void ssht_tamano(struct ssht *t, int cols, int filas) { if (!t || !vivo(t)) return; t->ctl->cols = cols; t->ctl->filas = filas; orden(t, SSHT_CMD_TAMANO); }
int ssht_salida(struct ssht *t) { return t ? t->ctl->salida : -1; }
void ssht_cierra(struct ssht *t)
{
    if (!t) return;
    if (vivo(t)) {
        orden(t, SSHT_CMD_CIERRA);
        uint64_t t0 = timer_get_uptime_ms();
        while (vivo(t) && timer_get_uptime_ms() - t0 < 300) thread_sleep(2);
    }
    sbx_termina(&t->c, t->idx, &t->sh);
    kfree(t);
}
#else
/* aarch64 (sin EL0) y pruebas del anfitrion: no hay cliente SSH */
struct ssht { int nada; };
struct ssht *ssht_abre(const struct ssht_param *p, char *err, uint32_t ecap) { (void)p; cpy(err, ecap, "SSH solo est\303\241 en x86_64"); return 0; }
int  ssht_estado(struct ssht *t) { (void)t; return SSHT_E_ERROR; }
void ssht_info(struct ssht *t, char *h, char *ti, char *v, char *e, char *b) { (void)t; if (h) h[0] = 0; if (ti) ti[0] = 0; if (v) v[0] = 0; if (e) e[0] = 0; if (b) b[0] = 0; }
int  ssht_intentos(struct ssht *t) { (void)t; return 0; }
void ssht_acepta(struct ssht *t, int si) { (void)t; (void)si; }
void ssht_clave(struct ssht *t, const char *c) { (void)t; (void)c; }
int  ssht_envia(struct ssht *t, const void *d, uint32_t n) { (void)t; (void)d; (void)n; return -1; }
int  ssht_recibe(struct ssht *t, void *b, uint32_t m) { (void)t; (void)b; (void)m; return 0; }
void ssht_tamano(struct ssht *t, int c, int f) { (void)t; (void)c; (void)f; }
int  ssht_salida(struct ssht *t) { (void)t; return -1; }
void ssht_cierra(struct ssht *t) { (void)t; }
#endif
