/* PARCHE 080: capa de interfaces de red (ver netif.h). Logica pura salvo el registro: se prueba en el host (tests/test_netif.c). */
#include "netif.h"

static const struct netif_ops *g_if[NETIF_MAX];
static int g_n, g_up[NETIF_MAX], g_tried[NETIF_MAX], g_active = -1;
static const uint8_t g_zero[6];

int netif_register(const struct netif_ops *o)
{
    if (!o || g_n >= NETIF_MAX) return -1;
    for (int i = 0; i < g_n; i++) if (g_if[i] == o) return 0;
    g_if[g_n++] = o;
    return 0;
}
static int start(int i)
{
    if (g_up[i]) return 1;
    if (g_tried[i] > 0) return 0;                  /* no se reintenta un dispositivo que fallo (algunos no son reentrantes) */
    g_tried[i] = 1;
    g_up[i] = g_if[i]->init && g_if[i]->init() ? 1 : 0;
    return g_up[i];
}
void netif_retry(int i) { if (i >= 0 && i < g_n && !g_up[i]) g_tried[i] = 0; }   /* SOMA_171: dispositivos que aparecen en caliente */
void netif_mark_down(int i) { if (i >= 0 && i < g_n) { g_up[i] = 0; g_tried[i] = 0; } }
int netif_start(int i) { return i >= 0 && i < g_n ? start(i) : 0; }   /* SOMA_170: arrancar sin activarla */
int netif_start_first(void)
{
    if (g_active >= 0) return 1;
    for (int i = 0; i < g_n; i++) if (start(i)) { g_active = i; return 1; }
    return 0;
}
int netif_use(const char *name)
{
    for (int i = 0; i < g_n; i++) {
        const char *a = g_if[i]->name, *b = name; while (*a && *a == *b) { a++; b++; }
        if (*a || *b) continue;
        if (g_tried[i] && !g_up[i]) g_tried[i] = 0;     /* peticion explicita: se reintenta (p. ej. el Wi-Fi tras conectar) */
        if (!start(i)) return 0;
        g_active = i;
        return 1;
    }
    return 0;
}
const struct netif_ops *netif_active(void) { return g_active >= 0 ? g_if[g_active] : 0; }
int netif_count(void) { return g_n; }
const struct netif_ops *netif_get(int i) { return i >= 0 && i < g_n ? g_if[i] : 0; }
int netif_is_up(int i) { return i >= 0 && i < g_n && g_up[i]; }
/* SOMA_569_REPOSO_VACIO: quien quiera saber que se acaba de enviar algo (netd: la respuesta llegara enseguida) */
void (*volatile netif_aviso_tx)(void);
int netif_send(const void *frame, uint16_t len)
{
    const struct netif_ops *o = netif_active();
    int r = o && o->send ? o->send(frame, len) : -1;
    void (*a)(void) = netif_aviso_tx; if (a) a();
    return r;
}
/* SOMA_575_RED_AVISA */
void (*volatile netif_aviso_irq)(void);
volatile uint32_t netif_irq_cuenta;
static const struct netif_ops *volatile g_irq_de, *g_irq_intentado;
static void (*volatile g_irq_confirma)(void);
void netif_irq_confirma_pon(void (*f)(void)) { g_irq_confirma = f; }
int netif_irq_prepara(uint8_t vector)
{
    const struct netif_ops *o = netif_active();
    if (!o) return 0;
    if (g_irq_de == o) return 1;
    if (g_irq_intentado == o) return 0;                             /* ya se probo con esta interfaz y no sabe */
    g_irq_intentado = o;
    if (!o->irq_on || !o->irq_on(vector)) return 0;
    g_irq_de = o;
    return 1;
}
int netif_irq_activa(void) { const struct netif_ops *o = netif_active(); return o && o == g_irq_de; }
void netif_irq(void)
{
    netif_irq_cuenta++;
    void (*c)(void) = g_irq_confirma; if (c) c();
    void (*a)(void) = netif_aviso_irq; if (a) a();
}
int netif_poll(void *out, uint16_t max, uint16_t *len_out) { const struct netif_ops *o = netif_active(); return o && o->poll ? o->poll(out, max, len_out) : 0; }
const uint8_t *netif_mac(void) { const struct netif_ops *o = netif_active(); return o && o->mac ? o->mac() : g_zero; }
void netif_stats(uint32_t *tx, uint32_t *rx, uint64_t *txb, uint64_t *rxb)
{
    const struct netif_ops *o = netif_active();
    if (o && o->stats) { o->stats(tx, rx, txb, rxb); return; }
    if (tx) *tx = 0;
    if (rx) *rx = 0;
    if (txb) *txb = 0;
    if (rxb) *rxb = 0;
}
