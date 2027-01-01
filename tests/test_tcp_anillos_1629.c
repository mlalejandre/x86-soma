/* SOMA_1629_ANILLOS: los anillos de 1 MiB (recepcion) y 128 KiB (envio) de las conexiones TCP se devuelven cuando la ranura lleva diez
 * segundos sin usarse, y nunca antes ni con la conexion viva. Con el tcp.c de verdad y un kmalloc que cuenta. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static size_t vivos, bytes, peticiones;
static uint64_t g_ms = 1000;
static void *cuenta_malloc(size_t n) { size_t *p = malloc(n + 16); if (!p) abort(); p[0] = n; vivos++; bytes += n; peticiones++; return (char *)p + 16; }
static void cuenta_free(void *q) { if (!q) return; size_t *p = (size_t *)(void *)((char *)q - 16); vivos--; bytes -= p[0]; free(p); }
#define kmalloc cuenta_malloc
#define kfree cuenta_free
#include "../src/net/tcp.c"
#undef kmalloc
#undef kfree
#include "stubs_netif.c"
#include "thread.h"

uint64_t tsc_ticks_per_ms = 1000000;
uint64_t timer_get_uptime_ms(void) { return g_ms; }
uint8_t net_ip[4] = { 10, 0, 2, 15 };
static struct tcb yo = { .tid = 7 };
struct tcb *thread_current(void) { return &yo; }
void net_wait_step(void) { g_ms++; }
int ip_send(const uint8_t *dst, uint8_t proto, const void *carga, uint16_t n) { (void)dst; (void)proto; (void)carga; (void)n; return 1; }
static int n_comp, fallos;
#define CHECK(c, m) do { n_comp++; if (!(c)) { printf("FALLO: %s (linea %d)\n", m, __LINE__); fallos++; } } while (0)
static void pasa(uint32_t ms) { for (uint32_t i = 0; i < ms; i += 500) { g_ms += 500; tcp_reap_tick(); } }

int main(void)
{
    const uint8_t ip[4] = { 10, 0, 2, 2 };
    int h[6];
    for (int i = 0; i < 6; i++) { h[i] = tcp_connect_start(ip, 80); CHECK(h[i] >= 0, "abre"); conns[h[i]].state = TCP_ESTABLISHED; conns[h[i]].t_ms = (uint32_t)g_ms; }
    for (int i = 0; i < 6; i++) CHECK(tcp_send_ya(h[i], "hola", 4) == 4, "envia");
    CHECK(vivos == 12 && tcp_anillos(0) == 6u * ((1u << 20) + (128u << 10)), "seis conexiones: doce anillos");
    CHECK(bytes == tcp_anillos(0), "lo que dice es lo que tiene");
    for (int i = 0; i < 5; i++) tcp_abort(h[i]);
    pasa(9000);
    CHECK(vivos == 12, "a los 9 s siguen ahi: la pagina siguiente los aprovecha");
    int r = tcp_connect_start(ip, 443);
    CHECK(r == h[0] && vivos == 12, "una conexion nueva usa los de una ranura recien libre, sin pedir otros");
    conns[r].state = TCP_ESTABLISHED;
    pasa(2500);
    CHECK(vivos == 2 * 2, "pasados 10 s quedan los de las dos conexiones vivas");
    CHECK(conns[h[1]].rxb == conns[h[1]].rx && !conns[h[1]].txb, "las ranuras soltadas no apuntan a memoria devuelta");
    CHECK(conns[h[5]].rxb == rx_big[h[5]] && conns[h[5]].used, "la conexion viva conserva el suyo");
    for (int k = 0; k < 120; k++) { conns[h[5]].t_ms = conns[r].t_ms = (uint32_t)g_ms; pasa(1000); }
    CHECK(vivos == 4 && rx_big[h[5]] && tx_big[h[5]], "dos minutos callada: sigue con sus anillos");
    size_t antes = peticiones; int z = tcp_connect_start(ip, 80);
    CHECK(z >= 0 && peticiones == antes + 1 && conns[z].rx_cap == TCP_RX_BIG && conns[z].rx_count == 0, "una ranura soltada vuelve a pedir el suyo");
    /* la ranura empieza a cero aunque no se toque su anillo de reserva */
    memset(&conns[z], 0xA5, sizeof conns[z]); conn_cero(&conns[z]);
    int mal = 0; for (size_t i = 0; i < __builtin_offsetof(struct tcp_conn, rx); i++) if (((uint8_t *)&conns[z])[i]) mal++;
    CHECK(!mal && __builtin_offsetof(struct tcp_conn, rx) + TCP_RX_BUFFER <= sizeof(struct tcp_conn), "todo a cero menos el anillo de reserva, que va al final");
    tcp_abort(h[5]); tcp_abort(r); pasa(11000);
    CHECK(vivos == 0 && tcp_anillos(0) == 0, "sin conexiones no queda nada cogido");
    printf("[tcp_anillos_1629] %d comprobaciones, %d fallos\n", n_comp, fallos);
    return fallos ? 1 : 0;
}
