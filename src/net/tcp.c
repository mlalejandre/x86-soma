#include "cortafuegos.h"   /* SOMA_611_CORTAFUEGOS */
#pragma weak cf_permite
#pragma weak cf_sigilo
#pragma weak cf_bloqueado_cerrado
#include "arch.h"
#include <stdint.h>
#include "console.h"
#include "io.h"
#include "ip.h"
#include "mem.h"
#include "net.h"
#include "thread.h"
#include "tcp.h"
#include "tcp_policy.h"

void (*volatile tcp_aviso_aceptada)(void);   /* SOMA_569_REPOSO_VACIO: una conexion entrante acaba de quedar establecida */
#include "rng.h"
#include "vpn.h"                      /* SOMA_371_VPN */

uint64_t timer_get_uptime_ms(void);

#define IP_PROTO_TCP     6
#define TCP_FIN          0x01
#define TCP_SYN          0x02
#define TCP_RST          0x04
#define TCP_PSH          0x08
#define TCP_ACK          0x10

#define TCP_HDR_MIN      20
#define TCP_HDR_MAX      60     /* SOMA_446_RED_RAPIDA: con opciones (MSS, escala de ventana, SACK) */
#define TCP_MSS_MAX      1460
#define TCP_MSS_DEFAULT  536
/* SOMA_446_RED_RAPIDA: la ventana de recepcion ya no se queda en 64 KiB. Con 64 KiB, una conexion no pasa de 64 KiB por cada viaje de
 * ida y vuelta: a 10 ms son unos 50 Mbit/s, a 30 ms unos 17, aunque la WiFi o el cable den mucho mas. Ahora cada ranura tiene un anillo
 * de 1 MiB (se pide la primera vez que se usa y se queda), se anuncia con escala de ventana (RFC 7323) y lo que llega fuera de orden se
 * guarda en hasta 4 rangos que se le dicen al otro con SACK (RFC 2018): ante una perdida solo reenvia lo que falta. Los ACK van cada dos
 * segmentos o al acabar cada tanda de tramas (no uno por segmento). Si no hay memoria, el anillo de 64 KiB de la ranura, como antes. */
#define TCP_RX_BIG       (1u << 20)
#define TCP_RX_BUFFER    65536u /* el de reserva (potencia de 2: el anillo se recorre con una mascara) */
#define TCP_WSCALE       5      /* nuestra escala: hasta 2 MiB anunciables */
#define TCP_OOO_MAX      4
#define TCP_MAX_CONN     48     /* SOMA_1101_RED_SIN_ESPERAS: 24 -> 48 (el navegador puede tener 32: USER_MAX_SOCKETS_WEB); los anillos se piden al usar cada ranura. Como mucho 62 (tcp_listos) */ /* PARCHE 133: antes 4 (un solo cliente lento ocupaba la cuarta parte); SOMA_343_DESCARGAS: 8 -> 16 (el
                                 * navegador descarga 4 recursos a la vez y guarda hasta 4 conexiones abiertas; el resto del sistema sigue
                                 * teniendo sitio para el correo, el LLM, netsvc y el panel web); SOMA_345_NAVEGADOR_REAL: 16 -> 24, el
                                 * navegador puede tener 8 a la vez (USER_MAX_SOCKETS_WEB) */
#define TCP_RTO_MS       1000
#define TCP_MAX_RETRIES  5

extern uint64_t tsc_ticks_per_ms;
#define TSC_PER_MS       (tsc_ticks_per_ms > 0 ? tsc_ticks_per_ms : 62500ULL)

enum {
    TCP_CLOSED = 0,
    TCP_LISTEN,
    TCP_SYN_SENT,
    TCP_SYN_RCVD,
    TCP_ESTABLISHED,
    TCP_FIN_WAIT_1,
    TCP_FIN_WAIT_2,
    TCP_CLOSE_WAIT,
    TCP_CLOSING,
    TCP_LAST_ACK
};
_Static_assert((int)TCP_SYN_RCVD == (int)TCPP_SYN_RCVD && (int)TCP_ESTABLISHED == (int)TCPP_ESTABLISHED && (int)TCP_FIN_WAIT_1 == (int)TCPP_FIN_WAIT_1 && (int)TCP_FIN_WAIT_2 == (int)TCPP_FIN_WAIT_2 &&
               (int)TCP_CLOSE_WAIT == (int)TCPP_CLOSE_WAIT && (int)TCP_CLOSING == (int)TCPP_CLOSING && (int)TCP_LAST_ACK == (int)TCPP_LAST_ACK && (int)TCP_LISTEN == (int)TCPP_LISTEN, "tcp_policy.h: estados desalineados");

struct tcp_conn {
    uint8_t           used;
    volatile uint8_t  state;
    volatile uint8_t  peer_fin;
    volatile uint8_t  reset;
    uint8_t           fin_sent;
    uint8_t           pad[3];
    uint32_t          owner_tid;
    uint32_t          t_ms;          /* PARCHE 133: ultima actividad (ms de actividad del sistema, con vuelta) */
    uint32_t          syn_t;         /* PARCHE 142: conexion no bloqueante: cuando se envio el ultimo SYN */
    uint8_t           syn_n;         /* PARCHE 142: SYN enviados */

    uint8_t           remote_ip[4];
    uint16_t          remote_port;
    uint16_t          local_port;
    uint16_t          mss;
    uint8_t           snd_ws, rcv_ws; /* SOMA_446: escalas de ventana (la del par y la nuestra; 0 = sin escalado) */
    uint8_t           sack_ok;       /* SOMA_446: los dos admiten SACK */
    uint8_t           ooo_n;         /* SOMA_446: rangos fuera de orden guardados */
    volatile uint8_t  ack_pend;      /* SOMA_446: segmentos en orden sin confirmar todavia (ACK retrasado) */
    uint8_t           in_rec;        /* SOMA_446: recuperacion rapida en curso (envio) */
    uint32_t          snd_wnd;       /* PARCHE 134: ventana que anuncia el par (SOMA_446: ya escalada) */

    volatile uint32_t snd_una;
    uint32_t          snd_nxt;
    uint32_t          rcv_nxt;
    struct { uint32_t s, e; } ooo[TCP_OOO_MAX];   /* SOMA_446: lo guardado fuera de orden (numeros de secuencia); el [0], el ultimo tocado */
    uint32_t          cwnd;          /* PARCHE 134: ventana de congestion en bytes (arranque lento) */
    uint32_t          ssthresh, recover;   /* SOMA_446: umbral del arranque lento y fin de la recuperacion rapida */
    volatile uint16_t dupacks;       /* SOMA_446: ACK repetidos seguidos (3 = se perdio un segmento) */

    uint32_t          rx_head;
    volatile uint32_t rx_count;
    uint32_t          rx_cap;        /* SOMA_446: tamano del anillo (potencia de 2) */
    uint32_t          last_adv;      /* SOMA_446: la ventana anunciada en el ultimo ACK (bytes) */
    uint8_t          *rxb;           /* SOMA_446: el anillo (el grande de la ranura o rx) */
    /* SOMA_1101_RED_SIN_ESPERAS: envio sin esperar (tcp_send_ya). Lo que se manda se copia aqui y se queda hasta que el otro lo confirma; lo mueven los ACK
     * que llegan (tcp_input) y el reloj (tx_reloj), no quien envia. El primer octeto, el de snd_una */
    uint8_t          *txb;
    uint32_t          tx_ini, tx_n, tx_env;   /* donde empieza, cuanto hay y cuanto de eso ya ha salido */
    uint32_t          tx_t, rto_ms, srtt8, rttvar4, rtt_seq, rtt_t, t_huerf;
    uint8_t           tx_async, tx_rein, rtt_on, tx_ocup, tx_otra, cierra, huerf;   /* cierra: FIN cuando salga todo; huerf: el dueno ya la ha soltado y se acaba de cerrar sola */
    uint8_t           rx[TCP_RX_BUFFER];
} __attribute__((aligned(8)));

static struct tcp_conn conns[TCP_MAX_CONN] __attribute__((aligned(8)));
static uint8_t *rx_big[TCP_MAX_CONN];             /* SOMA_446: el anillo de 1 MiB de cada ranura (se queda: nadie lo esta leyendo al liberarla) */
static uint8_t *tx_big[TCP_MAX_CONN];             /* SOMA_1101: el de envio de cada ranura */
#define TCP_TX_CAP       (128u * 1024u)
#define TCP_CW_INI       10u    /* SOMA_1101: segmentos de salida (RFC 6928); con tcp_send siguen siendo 2 */
#define TCP_HUERF_MS     5000u
static void tx_confirma(struct tcp_conn *c, uint32_t vieja);
static void tx_repetidos(struct tcp_conn *c);
static void tx_empuja(struct tcp_conn *c);
static void tx_reloj(void);
static uint32_t stat_ooo, stat_dup, stat_fastrx;  /* SOMA_446: segmentos fuera de orden, repetidos y reenvios rapidos */
static uint32_t stat_syn_rep, stat_dat_rep;           /* SOMA_1108: saludos y datos que hubo que repetir (se perdieron o tardaron) */
void tcp_perdidas(uint32_t *syn, uint32_t *datos) { *syn = stat_syn_rep; *datos = stat_dat_rep; }
static uint32_t stat_conns, stat_ws, stat_sack;    /* SOMA_446: conexiones abiertas, y cuantas con escala de ventana y con SACK */
/* SOMA_1629_ANILLOS: los anillos de una ranura que nadie usa se devuelven. Con 48 ranuras, una pagina pesada del navegador dejaba hasta
 * 54 MiB cogidos para siempre. Se espera TCP_ANILLO_MS para no pedirlos y soltarlos en cada recurso de una pagina. */
#define TCP_ANILLO_MS    10000u
static uint8_t  libre_ya[TCP_MAX_CONN];            /* ya se vio libre (libre_t vale) */
static uint32_t libre_t[TCP_MAX_CONN];             /* cuando se vio libre por primera vez */
static uint32_t stat_anillos;                      /* anillos devueltos desde el arranque */
static void anillos_sueltan(uint32_t now)
{
    for (int i = 0; i < TCP_MAX_CONN; ++i) {
        struct tcp_conn *c = &conns[i];
        if (c->used || (!rx_big[i] && !tx_big[i])) { libre_ya[i] = 0; continue; }
        if (!libre_ya[i]) { libre_ya[i] = 1; libre_t[i] = now; continue; }
        if ((uint32_t)(now - libre_t[i]) < TCP_ANILLO_MS) continue;
        uint8_t *r = rx_big[i], *t = tx_big[i];
        rx_big[i] = tx_big[i] = 0; libre_ya[i] = 0;
        c->rxb = c->rx; c->rx_cap = TCP_RX_BUFFER; c->rx_head = 0; c->rx_count = 0;      /* que no quede nada apuntando a ellos */
        c->txb = 0; c->tx_n = c->tx_env = c->tx_ini = 0; c->tx_async = 0;
        if (r) { kfree(r); stat_anillos++; }
        if (t) { kfree(t); stat_anillos++; }
    }
}
uint32_t tcp_anillos(uint32_t *devueltos)          /* octetos que tienen cogidos ahora */
{
    uint32_t n = 0; for (int i = 0; i < TCP_MAX_CONN; ++i) n += (rx_big[i] ? TCP_RX_BIG : 0u) + (tx_big[i] ? 128u * 1024u : 0u);
    if (devueltos) *devueltos = stat_anillos;
    return n;
}
/* una ranura para una conexion nueva: todo a cero menos el anillo de reserva (rx), que no se lee hasta que se escribe: eran 64 KiB de
 * ceros por conexion, y le daban memoria aunque no se usara (1628) */
static void conn_cero(struct tcp_conn *c)
{
    libre_ya[c - conns] = 0;                       /* si kmalloc cede la CPU, nadie le quita el anillo que va a usar */
    memset(c, 0, __builtin_offsetof(struct tcp_conn, rx));
}
/* el anillo de una conexion recien puesta a cero */
static void conn_bufs(struct tcp_conn *c)
{
    int i = (int)(c - conns);
    if (i >= 0 && i < TCP_MAX_CONN && !rx_big[i]) rx_big[i] = (uint8_t *)kmalloc(TCP_RX_BIG);
    if (i >= 0 && i < TCP_MAX_CONN && rx_big[i]) { c->rxb = rx_big[i]; c->rx_cap = TCP_RX_BIG; }
    else { c->rxb = c->rx; c->rx_cap = TCP_RX_BUFFER; }
    c->ssthresh = 0xFFFFFFFFu;
}
static uint16_t next_port = 49152;
static uint64_t isn_secret;                       /* PARCHE 133: secreto por arranque para los ISN (RFC 6528) */
static uint32_t stat_reaped, stat_syn_dropped;

static uint32_t now_ms32(void) { return (uint32_t)timer_get_uptime_ms(); }
static uint32_t make_isn(const uint8_t *rip, uint16_t rport, uint16_t lport)
{
    if (!isn_secret) {
        uint64_t v = 0;
#ifdef __x86_64__
        /* PARCHE 136: RDRAND solo si CPUID lo anuncia (sin esa comprobacion, una CPU sin RDRAND -p. ej. el QEMU por defecto- daba #UD al abrir la primera conexion) */
        uint32_t ca = 1, cb, cc = 0, cd; __asm__ volatile ("cpuid" : "+a"(ca), "=b"(cb), "+c"(cc), "=d"(cd));
        if (cc & (1u << 30))
            for (int i = 0; i < 8 && !v; ++i) { uint64_t r; unsigned char ok; __asm__ volatile ("rdrand %0; setc %1" : "=r"(r), "=qm"(ok) : : "cc"); if (ok) v = r; }
#endif
        v ^= tcpp_mix(arch_cycle_counter() ^ ((uint64_t)(uintptr_t)&isn_secret << 20) ^ timer_get_uptime_ms());
        v ^= rng_u64();                           /* SOMA_192: sin RDRAND el secreto solo dependia del contador de ciclos */
        isn_secret = v ? v : 0x5DEECE66DULL;
    }
    return tcp_isn(isn_secret, rip, rport, lport, timer_get_uptime_ms());
}

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t rd32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |  (uint32_t)p[3];
}

static void wr16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

static void wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static int seq_lt(uint32_t a, uint32_t b) { return (int32_t)(a - b) < 0; }
static int seq_le(uint32_t a, uint32_t b) { return (int32_t)(a - b) <= 0; }

static uint32_t csum_add(uint32_t sum, const uint8_t *p, uint16_t len)
{
    while (len > 1) { sum += (uint32_t)(((uint32_t)p[0] << 8) | p[1]); p += 2; len = (uint16_t)(len - 2); }
    if (len == 1) sum += (uint32_t)p[0] << 8;
    return sum;
}

static uint16_t tcp_checksum(const uint8_t *src_ip, const uint8_t *dst_ip, const uint8_t *seg, uint16_t len)
{
    uint8_t ph[12];
    memcpy(ph, src_ip, 4); memcpy(ph + 4, dst_ip, 4);
    ph[8] = 0; ph[9] = IP_PROTO_TCP; wr16(ph + 10, len);
    uint32_t sum = csum_add(0, ph, sizeof(ph));
    sum = csum_add(sum, seg, len);
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return (uint16_t)~sum;
}

static void tcp_emit_opt(const uint8_t *dst_ip, uint16_t sport, uint16_t dport, uint32_t seq, uint32_t ack, uint8_t flags, uint16_t window, const uint8_t *opt, uint8_t olen, const uint8_t *payload, uint16_t plen)
{
    if (plen > TCP_MSS_MAX || olen > TCP_HDR_MAX - TCP_HDR_MIN || (olen & 3)) return;
    uint8_t seg[TCP_HDR_MAX + TCP_MSS_MAX];
    uint16_t hlen = (uint16_t)(TCP_HDR_MIN + olen);
    wr16(seg, sport); wr16(seg + 2, dport); wr32(seg + 4, seq); wr32(seg + 8, ack);
    seg[12] = (uint8_t)((hlen / 4) << 4); seg[13] = flags; wr16(seg + 14, window);
    wr16(seg + 16, 0); wr16(seg + 18, 0);
    if (olen) memcpy(seg + TCP_HDR_MIN, opt, olen);
    if (plen > 0) memcpy(seg + hlen, payload, plen);
    uint16_t total = (uint16_t)(hlen + plen);
    wr16(seg + 16, tcp_checksum(vpn_origen(dst_ip), dst_ip, seg, total));
    ip_send(dst_ip, IP_PROTO_TCP, seg, total);
}
static void tcp_emit_raw(const uint8_t *dst_ip, uint16_t sport, uint16_t dport, uint32_t seq, uint32_t ack, uint8_t flags, uint16_t window, int mss_opt, const uint8_t *payload, uint16_t plen)
{
    uint8_t o[4] = { 2, 4, 0, 0 };
    if (mss_opt) wr16(o + 2, vpn_mss(dst_ip));                         /* SOMA_371_VPN: por el tunel caben menos */
    tcp_emit_opt(dst_ip, sport, dport, seq, ack, flags, window, o, mss_opt ? 4 : 0, payload, plen);
}

/* SOMA_446: lo que cabe desde rcv_nxt (bytes) */
static uint32_t rx_window(const struct tcp_conn *c) { return c->rx_cap - c->rx_count; }

/* syn: el SYN o SYN+ACK, con MSS, escala de ventana y SACK permitido (el nuestro siempre; el de respuesta, lo que ofrecio el otro) */
static void conn_emit(struct tcp_conn *c, uint8_t flags, uint32_t seq, int syn, const uint8_t *payload, uint16_t plen)
{
    uint8_t o[40]; uint8_t k = 0; uint32_t w = rx_window(c); uint16_t wf;
    if (syn) {
        o[k++] = 2; o[k++] = 4; wr16(o + k, vpn_mss(c->remote_ip)); k += 2;   /* SOMA_371_VPN */
        int act = !(flags & TCP_ACK);                                   /* el SYN nuestro ofrece todo */
        if (act || c->rcv_ws) { o[k++] = 1; o[k++] = 3; o[k++] = 3; o[k++] = TCP_WSCALE; }
        if (act || c->sack_ok) { o[k++] = 1; o[k++] = 1; o[k++] = 4; o[k++] = 2; }
        wf = (uint16_t)(w > 65535u ? 65535u : w);                       /* en el SYN la ventana nunca va escalada */
    } else {
        uint32_t a = w >> c->rcv_ws; if (a > 65535u) a = 65535u;
        wf = (uint16_t)a;
        if ((flags & TCP_ACK) && c->sack_ok && c->ooo_n) {              /* SACK: lo que ya tenemos de mas alla del hueco (el ultimo, primero) */
            uint8_t nb = c->ooo_n > 3 ? 3 : c->ooo_n;
            o[k++] = 1; o[k++] = 1; o[k++] = 5; o[k++] = (uint8_t)(2 + 8 * nb);
            for (uint8_t b = 0; b < nb; b++) { wr32(o + k, c->ooo[b].s); wr32(o + k + 4, c->ooo[b].e); k += 8; }
        }
    }
    if (flags & TCP_ACK) { c->ack_pend = 0; c->last_adv = (uint32_t)wf << (syn ? 0 : c->rcv_ws); }
    tcp_emit_opt(c->remote_ip, c->local_port, c->remote_port, seq, (flags & TCP_ACK) ? c->rcv_nxt : 0, flags, wf, o, k, payload, plen);
}
/* SOMA_446: los ACK retrasados, al acabar cada tanda de tramas (net_poll sin nada mas) */
void tcp_flush_acks(void)
{
    tx_reloj();                                                         /* SOMA_1101 */
    for (int i = 0; i < TCP_MAX_CONN; ++i) {
        struct tcp_conn *c = &conns[i];
        if (c->used && c->ack_pend && c->state != TCP_CLOSED && c->state != TCP_SYN_SENT && c->state != TCP_LISTEN) conn_emit(c, TCP_ACK, c->snd_nxt, 0, 0, 0);
    }
}

static void send_reset_unknown(const uint8_t *remote_ip, uint16_t remote_port, uint16_t local_port, uint32_t seq, uint32_t ack, uint8_t flags, uint16_t plen)
{
    if (flags & TCP_RST) return;
    if (flags & TCP_ACK) tcp_emit_raw(remote_ip, local_port, remote_port, ack, 0, TCP_RST, 0, 0, 0, 0);
    else {
        uint32_t a = seq + plen + ((flags & TCP_SYN) ? 1U : 0U) + ((flags & TCP_FIN) ? 1U : 0U);
        tcp_emit_raw(remote_ip, local_port, remote_port, 0, a, TCP_RST | TCP_ACK, 0, 0, 0, 0);
    }
}

static struct tcp_conn *get_conn(int h)
{
    if (h < 0 || h >= TCP_MAX_CONN || !conns[h].used) return 0;
    return &conns[h];
}

static struct tcp_conn *find_conn(const uint8_t *remote_ip, uint16_t remote_port, uint16_t local_port)
{
    for (int i = 0; i < TCP_MAX_CONN; ++i) {
        struct tcp_conn *c = &conns[i];
        if (c->used && c->local_port == local_port && c->remote_port == remote_port && memcmp(c->remote_ip, remote_ip, 4) == 0) return c;
    }
    return 0;
}

/* SOMA_446: n bytes en el anillo, rel bytes despues de rcv_nxt (con la vuelta del anillo) */
static void rx_put(struct tcp_conn *c, uint32_t rel, const uint8_t *p, uint32_t n)
{
    uint32_t m = c->rx_cap - 1u, pos = (c->rx_head + c->rx_count + rel) & m, a = c->rx_cap - pos;
    if (a > n) a = n;
    memcpy(c->rxb + pos, p, a);
    if (n > a) memcpy(c->rxb, p + a, n - a);
}
/* un rango [s, e) fuera de orden: se une a los que toca y queda el primero; si no caben, se olvida el mas viejo (se volvera a pedir) */
static void ooo_add(struct tcp_conn *c, uint32_t s, uint32_t e)
{
    for (int i = 0; i < c->ooo_n; ) {
        if (seq_le(c->ooo[i].s, e) && seq_le(s, c->ooo[i].e)) {
            if (seq_lt(c->ooo[i].s, s)) s = c->ooo[i].s;
            if (seq_lt(e, c->ooo[i].e)) e = c->ooo[i].e;
            for (int j = i; j + 1 < c->ooo_n; j++) c->ooo[j] = c->ooo[j + 1];
            c->ooo_n--;
        } else i++;
    }
    int n = c->ooo_n < TCP_OOO_MAX ? c->ooo_n : TCP_OOO_MAX - 1;
    for (int j = n; j > 0; j--) c->ooo[j] = c->ooo[j - 1];
    c->ooo[0].s = s; c->ooo[0].e = e; c->ooo_n = (uint8_t)(n + 1);
}
/* tras avanzar rcv_nxt: lo guardado que ya va seguido pasa a estar en orden. Devuelve los bytes que se sumaron */
static uint32_t ooo_merge(struct tcp_conn *c)
{
    uint32_t add = 0; int otra = 1;
    while (otra) {
        otra = 0;
        for (int i = 0; i < c->ooo_n; i++) {
            if (!seq_le(c->ooo[i].s, c->rcv_nxt)) continue;
            if (seq_lt(c->rcv_nxt, c->ooo[i].e)) { uint32_t x = c->ooo[i].e - c->rcv_nxt; __sync_fetch_and_add(&c->rx_count, x); c->rcv_nxt = c->ooo[i].e; add += x; }
            for (int j = i; j + 1 < c->ooo_n; j++) c->ooo[j] = c->ooo[j + 1];
            c->ooo_n--; otra = 1; break;
        }
    }
    return add;
}

static int conn_alive(const struct tcp_conn *c) { return c->state != TCP_CLOSED && c->state != TCP_SYN_SENT; }

/* las opciones del SYN del otro: MSS, escala de ventana (-1 = no la ofrece) y SACK permitido */
static uint16_t parse_opts(const uint8_t *tcp, uint16_t hlen, int *ws, int *sackp)
{
    uint16_t i = TCP_HDR_MIN, mss = 0; *ws = -1; *sackp = 0;
    while (i < hlen) {
        uint8_t kind = tcp[i];
        if (kind == 0) break;
        if (kind == 1) { ++i; continue; }
        if (i + 1 >= hlen) break;
        uint8_t l = tcp[i + 1];
        if (l < 2 || i + l > hlen) break;
        if (kind == 2 && l == 4) mss = rd16(tcp + i + 2);
        else if (kind == 3 && l == 3) *ws = tcp[i + 2] > 14 ? 14 : tcp[i + 2];
        else if (kind == 4 && l == 2) *sackp = 1;
        i = (uint16_t)(i + l);
    }
    return mss;
}
static uint16_t parse_peer_mss(const uint8_t *tcp, uint16_t hlen) { int ws, sp; return parse_opts(tcp, hlen, &ws, &sp); }

void tcp_input(const uint8_t *src_ip, const uint8_t *dst_ip, const uint8_t *tcp, uint16_t len)
{
    if (len < TCP_HDR_MIN) return;
    uint16_t hlen = (uint16_t)((tcp[12] >> 4) * 4);
    if (hlen < TCP_HDR_MIN || hlen > len) return;
    if (tcp_checksum(src_ip, dst_ip, tcp, len) != 0) return;

    uint16_t sport = rd16(tcp);
    uint16_t dport = rd16(tcp + 2);
    uint32_t seq   = rd32(tcp + 4);
    uint32_t ack   = rd32(tcp + 8);
    uint8_t  flags = tcp[13];
    const uint8_t *payload = tcp + hlen;
    uint16_t plen = (uint16_t)(len - hlen);

    struct tcp_conn *c = find_conn(src_ip, sport, dport);
    if (!c) {
        struct tcp_conn *l = 0;
        for (int i = 0; i < TCP_MAX_CONN; ++i) {
            if (conns[i].used && conns[i].state == TCP_LISTEN && conns[i].local_port == dport) { l = &conns[i]; break; }
        }
        if (l && (flags & TCP_SYN) && !(flags & TCP_ACK) && cf_permite && !cf_permite(CF_WEB, src_ip)) return;   /* SOMA_611: el cortafuegos (sin contestar) */
        if (l && (flags & TCP_SYN) && !(flags & TCP_ACK)) {
            int free_idx = -1, halfopen = 0;
            for (int i = 0; i < TCP_MAX_CONN; ++i) { if (!conns[i].used) { if (free_idx < 0) free_idx = i; } else if (conns[i].state == TCP_SYN_RCVD) halfopen++; }
            if ((unsigned)halfopen >= TCPP_HALFOPEN_MAX) { stat_syn_dropped++; return; }     /* PARCHE 133: limite de semiabiertas; el cliente reintenta el SYN */
            if (free_idx >= 0) {
                struct tcp_conn *nc = &conns[free_idx];
                conn_cero(nc);                                                  /* SOMA_1629_ANILLOS */
                conn_bufs(nc);                                                  /* SOMA_446 */
                { int ws, sp; parse_opts(tcp, hlen, &ws, &sp); if (ws >= 0) { nc->snd_ws = (uint8_t)ws; nc->rcv_ws = TCP_WSCALE; stat_ws++; } nc->sack_ok = (uint8_t)sp; stat_conns++; if (sp) stat_sack++; }
                nc->used = 1;
                memcpy(nc->remote_ip, src_ip, 4);
                nc->remote_port = sport;
                nc->local_port = dport;
                nc->owner_tid = l->owner_tid;
                uint16_t peer_mss = parse_peer_mss(tcp, hlen);
                nc->mss = (peer_mss > 0 && peer_mss < TCP_MSS_MAX) ? peer_mss : TCP_MSS_DEFAULT;
                if (nc->mss > vpn_mss(src_ip)) nc->mss = vpn_mss(src_ip);    /* SOMA_371_VPN */
                nc->rcv_nxt = seq + 1;
                nc->snd_wnd = rd16(tcp + 14);
                uint32_t iss = make_isn(src_ip, sport, dport);                 /* PARCHE 133: imprevisible */
                nc->t_ms = now_ms32();
                nc->snd_una = iss;
                nc->snd_nxt = iss + 1;
                nc->state = TCP_SYN_RCVD;
                conn_emit(nc, TCP_SYN | TCP_ACK, iss, 1, 0, 0);
                return;
            }
        }
        if (!l && (flags & TCP_SYN) && !(flags & TCP_ACK)) { if (cf_bloqueado_cerrado) cf_bloqueado_cerrado(); if (cf_sigilo && cf_sigilo()) return; }   /* SOMA_611: sigilo: ni RST */
        send_reset_unknown(src_ip, sport, dport, seq, ack, flags, plen);
        return;
    }
    if (c->state == TCP_CLOSED) return;
    c->t_ms = now_ms32();                                    /* PARCHE 133: cualquier segmento de la conexion cuenta como actividad */

    if (c->state == TCP_SYN_SENT) {
        if (flags & TCP_ACK) {
            if (ack != c->snd_nxt) {
                if (!(flags & TCP_RST)) tcp_emit_raw(src_ip, dport, sport, ack, 0, TCP_RST, 0, 0, 0, 0);
                return;
            }
        }
        if (flags & TCP_RST) { if (flags & TCP_ACK) { c->reset = 1; c->state = TCP_CLOSED; } return; }
        if ((flags & TCP_SYN) && (flags & TCP_ACK)) {
            uint16_t peer_mss = parse_peer_mss(tcp, hlen);
            c->mss = (peer_mss > 0 && peer_mss < TCP_MSS_MAX) ? peer_mss : TCP_MSS_DEFAULT;
            if (c->mss > vpn_mss(src_ip)) c->mss = vpn_mss(src_ip);          /* SOMA_371_VPN */
            { int ws, sp; parse_opts(tcp, hlen, &ws, &sp); if (ws >= 0) { c->snd_ws = (uint8_t)ws; c->rcv_ws = TCP_WSCALE; stat_ws++; } else { c->snd_ws = c->rcv_ws = 0; } c->sack_ok = (uint8_t)sp; stat_conns++; if (sp) stat_sack++; }   /* SOMA_446 */
            c->rcv_nxt = seq + 1; c->snd_una = ack; c->snd_wnd = rd16(tcp + 14); c->state = TCP_ESTABLISHED;
            if (c->syn_n == 1) { uint32_t m = now_ms32() - c->syn_t; if (!m) m = 1; c->srtt8 = m * 8u; c->rttvar4 = m * 2u; m *= 3u; c->rto_ms = m < 200u ? 200u : m > 1000u ? 1000u : m; }      /* SOMA_1108: el saludo ya dice lo lejos que esta: lo primero que se pierda no espera 1 s */
            conn_emit(c, TCP_ACK, c->snd_nxt, 0, 0, 0);
        }
        return;
    }

    if (flags & TCP_RST) {
        if (seq_le(c->rcv_nxt, seq) && seq_lt(seq, c->rcv_nxt + c->rx_cap)) { c->reset = 1; c->state = TCP_CLOSED; }
        return;
    }
    if (flags & TCP_SYN) { conn_emit(c, TCP_ACK, c->snd_nxt, 0, 0, 0); return; }
    if (!(flags & TCP_ACK)) return;

    if (c->state == TCP_SYN_RCVD) { if (ack != c->snd_nxt) return; c->snd_una = ack; c->state = TCP_ESTABLISHED; { void (*a)(void) = tcp_aviso_aceptada; if (a) a(); } }   /* SOMA_569_REPOSO_VACIO */
    {   /* SOMA_446: tres ACK iguales sin datos con algo en vuelo = se perdio el primero (lo reenvia tcp_send) */
        uint32_t nw = (uint32_t)rd16(tcp + 14) << c->snd_ws;
        if (ack == c->snd_una && plen == 0 && !(flags & (TCP_SYN | TCP_FIN)) && c->snd_nxt != c->snd_una && nw == c->snd_wnd) { if (c->dupacks < 1000) c->dupacks++; }
        else if (seq_lt(c->snd_una, ack)) c->dupacks = 0;
    }
    uint32_t una_vieja = c->snd_una, wnd_vieja = c->snd_wnd;           /* SOMA_1101 */
    if (seq_lt(c->snd_una, ack) && !seq_lt(c->snd_nxt, ack)) c->snd_una = ack;
    if (!seq_lt(ack, c->snd_una) && !seq_lt(c->snd_nxt, ack)) c->snd_wnd = (uint32_t)rd16(tcp + 14) << c->snd_ws;     /* PARCHE 134: la ventana del par solo se acepta de un ACK valido (SOMA_446: escalada) */

    if (c->tx_async) {                                                  /* SOMA_1101: lo confirmado se quita y sale lo siguiente */
        if (c->snd_una != una_vieja) tx_confirma(c, una_vieja);
        else if (c->dupacks >= 3 && !c->in_rec) tx_repetidos(c);
        if (!wnd_vieja && c->snd_wnd && c->tx_env <= 1) { c->tx_env = 0; c->tx_rein = 0; }      /* la ventana estaba cerrada: el octeto de sondeo no cuenta */
        tx_empuja(c);
    }
    if (c->huerf && plen > 0) {                                         /* SOMA_1101: nadie va a leer esto: se corta, como hacen todos los sistemas */
        conn_emit(c, TCP_RST | TCP_ACK, c->snd_nxt, 0, 0, 0); c->state = TCP_CLOSED; return;
    }

    if (c->fin_sent && c->snd_una == c->snd_nxt) {
        if (c->state == TCP_FIN_WAIT_1) c->state = TCP_FIN_WAIT_2;
        else if (c->state == TCP_CLOSING || c->state == TCP_LAST_ACK) { c->state = TCP_CLOSED; return; }
    }

    if (plen == 0 && !(flags & TCP_FIN)) return;

    int can_rx = (c->state == TCP_ESTABLISHED || c->state == TCP_FIN_WAIT_1 || c->state == TCP_FIN_WAIT_2);
    int ya = 1;                                                       /* SOMA_446: ACK ahora (o retrasado) */
    if (can_rx) {
        /* PARCHE 135 / SOMA_446: recorte de lo ya recibido; en orden al anillo (y lo guardado detras que ya va seguido); fuera de orden, a su
         * sitio en el anillo y a un rango (SACK) */
        const uint8_t *pp = payload; uint32_t pl = plen; int fin = (flags & TCP_FIN) != 0;
        if (seq_lt(seq, c->rcv_nxt)) {
            uint32_t skip = c->rcv_nxt - seq;
            if (skip > pl) { fin = 0; pl = 0; }
            else { pp += skip; pl -= skip; }
            seq = c->rcv_nxt;
            if (!pl) stat_dup++;
        }
        uint32_t win = rx_window(c);
        if (seq == c->rcv_nxt && (pl || fin)) {
            uint32_t n = pl > win ? win : pl;
            if (n) { rx_put(c, 0, pp, n); __sync_fetch_and_add(&c->rx_count, n); c->rcv_nxt += n; }
            int tenia = c->ooo_n != 0;
            uint32_t extra = tenia ? ooo_merge(c) : 0;
            if (n == pl && fin && !extra) {
                c->rcv_nxt += 1; c->peer_fin = 1;
                if (c->state == TCP_ESTABLISHED) c->state = TCP_CLOSE_WAIT;
                else if (c->state == TCP_FIN_WAIT_1) c->state = TCP_CLOSING;
                else if (c->state == TCP_FIN_WAIT_2) c->state = TCP_CLOSED;
            }
            /* ACK retrasado: cada dos segmentos o al acabar la tanda; ahora si se lleno un hueco, con FIN, o si no cabia todo */
            if (!tenia && !fin && n == pl && n) { c->ack_pend++; ya = c->ack_pend >= 2; }
        } else if (pl > 0) {
            uint32_t rel = seq - c->rcv_nxt;
            stat_ooo++;
            if (rel < win) { uint32_t len = pl; if (len > win - rel) len = win - rel; rx_put(c, rel, pp, len); ooo_add(c, seq, seq + len); }
        }
    }
    if (ya) conn_emit(c, TCP_ACK, c->snd_nxt, 0, 0, 0);
}

/* PARCHE 142: conexion NO bloqueante (la usan los procesos de ring 3 por syscall: el navegador aislado no se congela mientras conecta).
 * tcp_connect_start envia el SYN y devuelve el descriptor; tcp_connect_poll reenvia el SYN cada TCP_SYN_RETRY_MS (3 intentos) y devuelve
 * 1 establecida, 0 pendiente, -1 fallida (y la libera). */
static const uint16_t SYN_MS[4] = { 300, 1000, 2000, 3000 };           /* SOMA_1108: a los 0,3, 1,3 y 3,3 s (Chrome abre otra conexion de reserva a los 0,25). SOMA_1101: 1, 2 y 3; antes, cada 2 s */
int tcp_connect_start(const uint8_t *dst_ip, uint16_t dst_port)
{
    int h = -1;
    for (int i = 0; i < TCP_MAX_CONN; ++i) if (!conns[i].used) { h = i; break; }
    if (h < 0) {                                                       /* SOMA_1101: las que se estan cerrando solas dejan sitio */
        uint32_t edad = 0;
        for (int i = 0; i < TCP_MAX_CONN; ++i) if (conns[i].huerf && now_ms32() - conns[i].t_huerf >= edad) { edad = now_ms32() - conns[i].t_huerf; h = i; }
        if (h >= 0) tcp_abort(h);
    }
    if (h < 0) return -1;
    struct tcp_conn *c = &conns[h];
    conn_cero(c);                                                      /* SOMA_1629_ANILLOS */
    conn_bufs(c);                                                      /* SOMA_446 */
    c->used = 1; memcpy(c->remote_ip, dst_ip, 4); c->remote_port = dst_port;
    c->local_port = next_port++;
    if (next_port >= 65000) next_port = 49152;
    uint32_t iss = make_isn(dst_ip, dst_port, c->local_port);
    c->t_ms = now_ms32();
    c->mss = TCP_MSS_DEFAULT; c->snd_una = iss; c->snd_nxt = iss + 1; c->state = TCP_SYN_SENT;
    struct tcb *cur_t = thread_current();
    c->owner_tid = cur_t ? cur_t->tid : 0;
    conn_emit(c, TCP_SYN, iss, 1, 0, 0);
    c->syn_t = now_ms32(); c->syn_n = 1;
    return h;
}
int tcp_connect_poll(int h)
{
    if (h < 0 || h >= TCP_MAX_CONN || !conns[h].used) return -1;
    net_wait_step();
    return tcp_connect_mira(h);
}
int tcp_connect_mira(int h)                                            /* SOMA_1101: lo mismo, sin esperar ni sondear la tarjeta */
{
    if (h < 0 || h >= TCP_MAX_CONN || !conns[h].used) return -1;
    struct tcp_conn *c = &conns[h];
    if (c->state == TCP_ESTABLISHED) return 1;
    if (c->reset || c->state == TCP_CLOSED) { c->used = 0; c->owner_tid = 0; return -1; }
    if (c->state != TCP_SYN_SENT) return -1;
    if (now_ms32() - c->syn_t >= SYN_MS[(c->syn_n - 1) & 3]) {
        if (c->syn_n >= 4) { c->state = TCP_CLOSED; c->used = 0; c->owner_tid = 0; return -1; }
        conn_emit(c, TCP_SYN, c->snd_una, 1, 0, 0); stat_syn_rep++;
        c->syn_t = now_ms32(); c->syn_n++;
    }
    return 0;
}
uint32_t tcp_owner(int h) { return (h >= 0 && h < TCP_MAX_CONN && conns[h].used) ? conns[h].owner_tid : 0; }
int tcp_count_owned(uint32_t tid) { int n = 0; for (int i = 0; i < TCP_MAX_CONN; ++i) if (conns[i].used && conns[i].owner_tid == tid) n++; return n; }

int tcp_connect(const uint8_t *dst_ip, uint16_t dst_port, uint32_t timeout_ms)
{
    int h = -1;
    for (int i = 0; i < TCP_MAX_CONN; ++i) if (!conns[i].used) { h = i; break; }
    if (h < 0) return -1;

    struct tcp_conn *c = &conns[h];
    conn_cero(c);                                                      /* SOMA_1629_ANILLOS */
    conn_bufs(c);                                                      /* SOMA_446 */
    c->used = 1; memcpy(c->remote_ip, dst_ip, 4); c->remote_port = dst_port;
    c->local_port = next_port++;
    if (next_port >= 65000) next_port = 49152;
    uint32_t iss = make_isn(dst_ip, dst_port, c->local_port);       /* PARCHE 133 */
    c->t_ms = now_ms32();
    c->mss = TCP_MSS_DEFAULT; c->snd_una = iss; c->snd_nxt = iss + 1; c->state = TCP_SYN_SENT;
    struct tcb *cur_t = thread_current();
    c->owner_tid = cur_t ? cur_t->tid : 0;

    uint32_t per_attempt = timeout_ms / 3;
    if (per_attempt == 0) per_attempt = 1;

    for (int attempt = 0; attempt < 3; ++attempt) {
        conn_emit(c, TCP_SYN, iss, 1, 0, 0);
        uint64_t start = arch_cycle_counter();
        uint64_t limit = (uint64_t)per_attempt * TSC_PER_MS;
        while ((arch_cycle_counter() - start) < limit) {
            if (c->state == TCP_ESTABLISHED) return h;
            if (c->reset || c->state == TCP_CLOSED) { c->used = 0; return -1; }
            net_wait_step();
            arch_pause();
        }
    }
    c->used = 0;
    return -1;
}

/* PARCHE 134: envio con ventana. Antes cada segmento esperaba su ACK (parada y espera: ~1 segmento por RTT, ignorando la ventana del par).
 * Ahora se mantienen en vuelo hasta min(ventana del par, ventana de congestion, TCP_SEND_CAP) bytes; ante un tiempo agotado se retransmite desde el
 * primer byte sin confirmar (retroceder N) y la ventana de congestion vuelve a un segmento. Con ventana cero se envia un sondeo de 1 byte cada RTO. */
#define TCP_SEND_CAP   (256u * 1024u)                              /* SOMA_446: 16 -> 256 KiB en vuelo */
static uint32_t tcp_flight_limit(const struct tcp_conn *c)
{
    uint32_t w = c->snd_wnd, cw = c->cwnd ? c->cwnd : 2u * c->mss;
    if (cw < w) w = cw;
    if (w > TCP_SEND_CAP) w = TCP_SEND_CAP;
    return w;
}

int tcp_send(int h, const void *data, uint32_t len)
{
    struct tcp_conn *c = get_conn(h);
    if (!c || (c->state != TCP_ESTABLISHED && c->state != TCP_CLOSE_WAIT)) return -1;
    if (len == 0) return 0;
    if (c->tx_async) {                                                  /* SOMA_1101: esta conexion ya envia sin esperar: no se mezclan las dos formas */
        uint32_t k = 0;
        while (k < len) { int n = tcp_send_ya(h, (const uint8_t *)data + k, len - k); if (n < 0) return -1; k += (uint32_t)n; if (k < len) net_wait_step(); }
        return (int)len;
    }

    const uint8_t *p = (const uint8_t *)data;
    const uint32_t base = c->snd_nxt;            /* numero de secuencia del primer byte */
    uint32_t sent = 0;                           /* bytes ya emitidos (relativo a base) */
    uint32_t last_una = c->snd_una;
    int retries = 0;
    uint64_t t_prog = arch_cycle_counter();
    const uint64_t rto = (uint64_t)TCP_RTO_MS * TSC_PER_MS;
    if (c->cwnd == 0) c->cwnd = 2u * c->mss;

    for (;;) {
        if (c->reset || c->state == TCP_CLOSED) return -1;
        uint32_t acked = c->snd_una - base;
        if (acked > len) acked = len;
        if (acked >= len) return (int)len;
        if (c->snd_una != last_una) {            /* hubo progreso: arranque lento y se reinicia el temporizador */
            uint32_t d = c->snd_una - last_una;
            /* SOMA_446: por encima del umbral, crecimiento lineal (un segmento por ventana: RFC 5681) */
            if (d < 0x10000000u) { if (c->cwnd < c->ssthresh) c->cwnd += d; else c->cwnd += (uint32_t)((uint64_t)c->mss * c->mss / (c->cwnd ? c->cwnd : 1)) + 1u; if (c->cwnd > TCP_SEND_CAP) c->cwnd = TCP_SEND_CAP; }
            last_una = c->snd_una; retries = 0; t_prog = arch_cycle_counter();
            if (c->in_rec) {                                     /* NewReno: un ACK parcial reenvia el siguiente hueco; el completo acaba */
                if (seq_le(c->recover, c->snd_una)) { c->in_rec = 0; c->cwnd = c->ssthresh; }
                else if (seq_lt(c->snd_una, base + sent)) { uint32_t o = c->snd_una - base, k = sent - o; if (k > c->mss) k = c->mss; conn_emit(c, TCP_PSH | TCP_ACK, c->snd_una, 0, p + o, (uint16_t)k); stat_fastrx++; }
            }
        }
        if (c->dupacks >= 3 && !c->in_rec && seq_lt(c->snd_una, base + sent) && !seq_lt(c->snd_una, base)) {   /* SOMA_446: reenvio rapido */
            uint32_t fl = sent - (c->snd_una - base), o = c->snd_una - base, k = fl > c->mss ? c->mss : fl;
            c->ssthresh = fl / 2 > 2u * c->mss ? fl / 2 : 2u * c->mss; c->cwnd = c->ssthresh + 3u * c->mss;
            c->in_rec = 1; c->recover = base + sent; c->dupacks = 0;
            conn_emit(c, TCP_PSH | TCP_ACK, c->snd_una, 0, p + o, (uint16_t)k); stat_fastrx++;
        }
        uint32_t lim = tcp_flight_limit(c);
        while (sent < len && sent - acked < lim) {
            uint32_t chunk = len - sent;
            if (chunk > c->mss) chunk = c->mss;
            if (chunk > lim - (sent - acked)) chunk = lim - (sent - acked);
            if (chunk == 0) break;
            uint32_t seq = base + sent;
            if (seq_lt(c->snd_nxt, seq + chunk)) c->snd_nxt = seq + chunk;
            conn_emit(c, TCP_PSH | TCP_ACK, seq, 0, p + sent, (uint16_t)chunk);
            sent += chunk;
        }
        if (arch_cycle_counter() - t_prog >= rto) {
            if (++retries > TCP_MAX_RETRIES) return -1;
            { uint32_t fl = sent - acked; c->ssthresh = fl / 2 > 2u * c->mss ? fl / 2 : 2u * c->mss; }   /* SOMA_446 */
            c->cwnd = c->mss; c->in_rec = 0;                   /* perdida: vuelta al arranque lento */
            if (sent - acked == 0 || c->snd_wnd == 0) {         /* ventana cero: sondeo de 1 byte (no cuenta como enviado) */
                uint32_t seq = base + acked;
                if (seq_lt(c->snd_nxt, seq + 1)) c->snd_nxt = seq + 1;
                conn_emit(c, TCP_PSH | TCP_ACK, seq, 0, p + acked, 1);
            } else sent = acked;                                /* retroceder N: se reenvia desde el primer byte sin confirmar */
            t_prog = arch_cycle_counter();
        }
        net_wait_step();
        arch_pause();
    }
}

/* ---- SOMA_1101_RED_SIN_ESPERAS: envio y cierre sin esperar ----
 * tcp_send no vuelve hasta que el otro confirma lo enviado: una ida y vuelta entera por cada peticion, con el navegador parado. tcp_close espera a que el
 * otro cierre tambien. Con una web de 100 peticiones a 30 ms, eso eran 3 segundos de mirar a la pared. Lo usan los procesos (usermode.c). */
static void tx_empuja(struct tcp_conn *c)
{
    if (c->tx_ocup) { c->tx_otra = 1; return; }                         /* ip_send puede esperar a ARP y atender la red entretanto: no se entra dos veces */
    c->tx_ocup = 1;
    do {
        c->tx_otra = 0;
        while (c->used && c->txb && c->tx_env < c->tx_n && c->state >= TCP_ESTABLISHED && c->state != TCP_FIN_WAIT_2) {
            uint32_t lim = tcp_flight_limit(c); if (c->tx_env >= lim) break;
            uint32_t k = c->tx_n - c->tx_env, pos = (c->tx_ini + c->tx_env) & (TCP_TX_CAP - 1u), seq = c->snd_una + c->tx_env;
            if (k > c->mss) k = c->mss;
            if (k > lim - c->tx_env) { if (c->tx_env && lim - c->tx_env < c->mss) break; k = lim - c->tx_env; }      /* sin trocitos: ya saldra cuando confirme algo */
            if (k > TCP_TX_CAP - pos) k = TCP_TX_CAP - pos;
            if (!c->tx_env) c->tx_t = now_ms32();
            c->tx_env += k; if (seq_lt(c->snd_nxt, seq + k)) { c->snd_nxt = seq + k; if (!c->rtt_on) { c->rtt_on = 1; c->rtt_seq = seq + k; c->rtt_t = now_ms32(); } }     /* solo se cronometra lo que sale por primera vez (Karn) */
            conn_emit(c, TCP_PSH | TCP_ACK, seq, 0, c->txb + pos, (uint16_t)k);
        }
        if (c->used && c->cierra && !c->fin_sent && c->tx_env == c->tx_n && (c->state == TCP_ESTABLISHED || c->state == TCP_CLOSE_WAIT)) {
            uint32_t s = c->snd_nxt; c->snd_nxt = s + 1; c->fin_sent = 1; c->tx_t = now_ms32();
            c->state = c->state == TCP_ESTABLISHED ? TCP_FIN_WAIT_1 : TCP_LAST_ACK;
            conn_emit(c, TCP_FIN | TCP_ACK, s, 0, 0, 0);
        }
    } while (c->used && c->tx_otra);
    c->tx_ocup = 0;
}
static uint32_t tx_rto(const struct tcp_conn *c) { uint32_t r = c->rto_ms ? c->rto_ms : TCP_RTO_MS; r <<= c->tx_rein > 6 ? 6 : c->tx_rein; return r > 16000u ? 16000u : r; }
static void tx_primero(struct tcp_conn *c)                              /* otra vez el primer segmento sin confirmar */
{
    uint32_t k = c->tx_env < c->mss ? c->tx_env : c->mss; if (!k || !c->txb) return;
    if (k > TCP_TX_CAP - c->tx_ini) k = TCP_TX_CAP - c->tx_ini;
    c->rtt_on = 0; stat_fastrx++; conn_emit(c, TCP_PSH | TCP_ACK, c->snd_una, 0, c->txb + c->tx_ini, (uint16_t)k);
}
static void tx_confirma(struct tcp_conn *c, uint32_t vieja)
{
    uint32_t d = c->snd_una - vieja, n = d < c->tx_n ? d : c->tx_n;
    c->tx_ini = (c->tx_ini + n) & (TCP_TX_CAP - 1u); c->tx_n -= n; c->tx_env = c->tx_env > n ? c->tx_env - n : 0;
    c->tx_t = now_ms32(); c->tx_rein = 0; if (c->huerf) c->t_huerf = c->tx_t;
    if (c->rtt_on && seq_le(c->rtt_seq, c->snd_una)) {                  /* RFC 6298 */
        uint32_t m = now_ms32() - c->rtt_t; c->rtt_on = 0; if (!m) m = 1;
        if (!c->srtt8) { c->srtt8 = m * 8u; c->rttvar4 = m * 2u; }
        else { uint32_t s = c->srtt8 / 8u, e = m > s ? m - s : s - m; c->rttvar4 = c->rttvar4 - c->rttvar4 / 4u + e; c->srtt8 = c->srtt8 - s + m; }
        uint32_t r = c->srtt8 / 8u + (c->rttvar4 < 40u ? 40u : c->rttvar4); c->rto_ms = r < 200u ? 200u : r > 8000u ? 8000u : r;
    }
    if (c->in_rec) {
        if (seq_le(c->recover, c->snd_una)) { c->in_rec = 0; c->cwnd = c->ssthresh; } else tx_primero(c);      /* NewReno: el siguiente hueco */
    } else if (d < 0x10000000u) {
        if (c->cwnd < c->ssthresh) c->cwnd += d; else c->cwnd += (uint32_t)((uint64_t)c->mss * c->mss / (c->cwnd ? c->cwnd : 1)) + 1u;
        if (c->cwnd > TCP_SEND_CAP) c->cwnd = TCP_SEND_CAP;
    }
}
static void tx_repetidos(struct tcp_conn *c)                            /* tres ACK iguales: se ha perdido el primero */
{
    if (!c->tx_env) return;
    c->ssthresh = c->tx_env / 2u > 2u * c->mss ? c->tx_env / 2u : 2u * c->mss; c->cwnd = c->ssthresh + 3u * c->mss;
    c->in_rec = 1; c->recover = c->snd_nxt; c->dupacks = 0; stat_dat_rep++; tx_primero(c);
}
static uint8_t tx_vivas;                                                /* hay algo esperando confirmacion o cerrandose */
int tcp_pendiente(void) { return tx_vivas; }
static void tx_reloj(void)                                              /* al acabar cada tanda de tramas; como mucho cada 10 ms */
{
    static uint32_t ult; static uint8_t dentro; uint32_t now = now_ms32(); if (dentro || now - ult < 10u) return;
    ult = now; dentro = 1; int hay = 0;
    for (int i = 0; i < TCP_MAX_CONN; ++i) {
        struct tcp_conn *c = &conns[i]; if (!c->used || !c->tx_async) continue;
        if (c->huerf && (c->state == TCP_CLOSED || now - (c->tx_n ? c->tx_t : c->t_huerf) >= (c->tx_n ? 4u : 1u) * TCP_HUERF_MS)) { tcp_abort(i); continue; }      /* con algo aun por confirmar, mientras avance */
        if (c->state == TCP_CLOSED) continue;
        int fin = c->fin_sent && c->snd_una != c->snd_nxt; hay |= c->huerf || fin || c->tx_n;
        if (!(c->tx_env || fin || c->tx_n) || now - c->tx_t < tx_rto(c)) continue;
        if (++c->tx_rein > TCP_MAX_RETRIES + 1) { conn_emit(c, TCP_RST | TCP_ACK, c->snd_nxt, 0, 0, 0); c->reset = 1; c->state = TCP_CLOSED; continue; }
        c->tx_t = now; c->rtt_on = 0; c->in_rec = 0; stat_dat_rep++;
        if (c->tx_n && !c->snd_wnd) {                                   /* ventana cerrada: un octeto de sondeo */
            if (!c->tx_env) { c->tx_env = 1; if (seq_lt(c->snd_nxt, c->snd_una + 1)) c->snd_nxt = c->snd_una + 1; }
            conn_emit(c, TCP_PSH | TCP_ACK, c->snd_una, 0, c->txb + c->tx_ini, 1); c->tx_rein = c->tx_rein > 4 ? 4 : c->tx_rein; continue;
        }
        if (c->tx_env) { c->ssthresh = c->tx_env / 2u > 2u * c->mss ? c->tx_env / 2u : 2u * c->mss; c->cwnd = c->mss; c->tx_env = 0; }
        tx_empuja(c); c->tx_t = now;
        if (c->used && c->fin_sent && c->tx_env == c->tx_n && c->snd_una != c->snd_nxt) conn_emit(c, TCP_FIN | TCP_ACK, c->snd_nxt - 1u, 0, 0, 0);
    }
    tx_vivas = (uint8_t)hay; dentro = 0;
}
/* copia lo que quepa y vuelve: octetos aceptados (0 = lleno, mas tarde) o -1 */
int tcp_send_ya(int h, const void *data, uint32_t len)
{
    struct tcp_conn *c = get_conn(h);
    if (!c || c->cierra || c->reset || (c->state != TCP_ESTABLISHED && c->state != TCP_CLOSE_WAIT)) return -1;
    if (!c->tx_async) {
        if (!tx_big[h]) tx_big[h] = (uint8_t *)kmalloc(TCP_TX_CAP);
        if (!tx_big[h]) return tcp_send(h, data, len);                  /* sin memoria: como siempre */
        c->txb = tx_big[h]; c->tx_ini = c->tx_n = c->tx_env = 0; c->tx_async = 1; if (!c->cwnd) c->cwnd = TCP_CW_INI * c->mss;
    }
    uint32_t n = TCP_TX_CAP - c->tx_n, pos = (c->tx_ini + c->tx_n) & (TCP_TX_CAP - 1u); if (n > len) n = len;
    uint32_t a = TCP_TX_CAP - pos; if (a > n) a = n;
    memcpy(c->txb + pos, data, a); if (n > a) memcpy(c->txb, (const uint8_t *)data + a, n - a);
    c->tx_n += n; if (n) { tx_vivas = 1; tx_empuja(c); }
    return (int)n;
}
/* suelta la conexion ya: lo que quede por enviar, el FIN y el cierre del otro se acaban solos (tx_reloj la libera) */
int tcp_close_ya(int h)
{
    struct tcp_conn *c = get_conn(h);
    if (!c) return -1;
    if ((c->state != TCP_ESTABLISHED && c->state != TCP_CLOSE_WAIT) || c->rx_count) return tcp_abort(h);
    if (!c->tx_async) { c->tx_async = 1; c->tx_n = c->tx_env = 0; }
    c->cierra = 1; c->huerf = 1; c->t_huerf = now_ms32(); c->owner_tid = 0; tx_vivas = 1;
    tx_empuja(c);
    return 0;
}
/* las conexiones de tid con algo que leer (datos, el cierre o el corte), un bit por ranura */
uint64_t tcp_listos(uint32_t tid)
{
    uint64_t r = 0;
    for (int i = 0; i < TCP_MAX_CONN; ++i) { const struct tcp_conn *c = &conns[i]; if (c->used && c->owner_tid == tid && (c->rx_count || c->reset || c->peer_fin || c->state == TCP_CLOSED)) r |= 1ull << i; }
    return r;
}

int tcp_recv(int h, void *buf, uint16_t max, uint32_t timeout_ms)
{
    struct tcp_conn *c = get_conn(h);
    if (!c) return TCP_ERR;
    if (max == 0) return 0;
    uint8_t *out = (uint8_t *)buf;
    uint64_t start = arch_cycle_counter();
    uint64_t limit = (uint64_t)timeout_ms * TSC_PER_MS;

    for (;;) {
        if (c->rx_count > 0) {
            uint32_t cnt = c->rx_count, n = cnt < max ? cnt : max, m = c->rx_cap - 1u, a = c->rx_cap - c->rx_head;
            if (a > n) a = n;
            memcpy(out, c->rxb + c->rx_head, a);                        /* SOMA_446: de golpe (antes, byte a byte con %) */
            if (n > a) memcpy(out + a, c->rxb, n - a);
            c->rx_head = (c->rx_head + n) & m;
            __sync_fetch_and_sub(&c->rx_count, n);
            /* la ventana que se abre se anuncia si crecio mucho desde la ultima vez (o estaba casi cerrada) */
            uint32_t w = rx_window(c) >> c->rcv_ws, tope = 65535u << c->rcv_ws;
            if (w > 65535u) w = 65535u;
            w <<= c->rcv_ws;                                            /* lo que se puede anunciar de verdad (el campo es de 16 bits) */
            uint32_t paso = (tope < c->rx_cap ? tope : c->rx_cap) / 4u;
            if (conn_alive(c) && w > c->last_adv && (c->last_adv < 2u * TCP_MSS_MAX || w - c->last_adv >= paso)) conn_emit(c, TCP_ACK, c->snd_nxt, 0, 0, 0);
            return (int)n;
        }
        if (c->reset) return TCP_ERR;
        if (c->peer_fin || c->state == TCP_CLOSED) return TCP_EOF;
        if ((arch_cycle_counter() - start) >= limit) return 0;
        net_wait_step();
        arch_pause();
    }
}

int tcp_close(int h)
{
    struct tcp_conn *c = get_conn(h);
    if (!c) return -1;
    if (c->tx_async) return tcp_close_ya(h);                            /* SOMA_1101 */
    if (c->state == TCP_ESTABLISHED || c->state == TCP_CLOSE_WAIT) {
        uint32_t fin_seq = c->snd_nxt;
        conn_emit(c, TCP_FIN | TCP_ACK, fin_seq, 0, 0, 0);
        c->snd_nxt = fin_seq + 1; c->fin_sent = 1;
        c->state = (c->state == TCP_ESTABLISHED) ? TCP_FIN_WAIT_1 : TCP_LAST_ACK;
        for (int round = 0; round < 3; ++round) {
            uint64_t start = arch_cycle_counter();
            uint64_t limit = (uint64_t)TCP_RTO_MS * TSC_PER_MS;
            while ((arch_cycle_counter() - start) < limit) {
                if (c->state == TCP_CLOSED) break;
                net_wait_step();
                arch_pause();
            }
            if (c->state == TCP_CLOSED) break;
            conn_emit(c, TCP_FIN | TCP_ACK, fin_seq, 0, 0, 0);
        }
        if (c->state != TCP_CLOSED) conn_emit(c, TCP_RST | TCP_ACK, c->snd_nxt, 0, 0, 0);
    }
    c->state = TCP_CLOSED; c->used = 0; c->owner_tid = 0;
    return 0;
}

/* SOMA_250_YOUTUBE: cierre inmediato. tcp_close espera el cierre ordenado del otro extremo (hasta 3 s si este sigue enviando,
 * como al cancelar una descarga a medias); aqui se corta con RST y la conexion queda libre al momento. */
int tcp_abort(int h)
{
    struct tcp_conn *c = get_conn(h);
    if (!c) return -1;
    if (c->state != TCP_CLOSED && c->state != TCP_LISTEN) conn_emit(c, TCP_RST | TCP_ACK, c->snd_nxt, 0, 0, 0);
    c->state = TCP_CLOSED; c->used = 0; c->owner_tid = 0;
    return 0;
}

void tcp_cleanup_for_thread(uint32_t tid)
{
    for (int i = 0; i < TCP_MAX_CONN; ++i) {
        struct tcp_conn *c = &conns[i];
        if (c->used && c->owner_tid == tid) {
            if (c->state != TCP_CLOSED) conn_emit(c, TCP_RST | TCP_ACK, c->snd_nxt, 0, 0, 0);
            c->state = TCP_CLOSED; c->used = 0; c->owner_tid = 0;
        }
    }
}

int tcp_lista(struct tcp_info_c *o, int max)          /* SOMA_611_CORTAFUEGOS */
{
    int n = 0;
    for (int i = 0; i < TCP_MAX_CONN && n < max; ++i) {
        const struct tcp_conn *c = &conns[i];
        if (!c->used || c->state == TCP_CLOSED) continue;
        o[n].estado = c->state; o[n].puerto_local = c->local_port; o[n].puerto_remoto = c->remote_port; memcpy(o[n].ip, c->remote_ip, 4);
        o[n].dueno = c->owner_tid; o[n].entrante = 0;
        for (int k = 0; k < TCP_MAX_CONN; ++k) if (conns[k].used && conns[k].state == TCP_LISTEN && conns[k].local_port == c->local_port && k != i) o[n].entrante = 1;
        n++;
    }
    return n;
}
int tcp_listen(uint16_t port)
{
    for (int i = 0; i < TCP_MAX_CONN; ++i) {
        if (conns[i].used && conns[i].state == TCP_LISTEN && conns[i].local_port == port) return -1;
    }
    int h = -1;
    for (int i = 0; i < TCP_MAX_CONN; ++i) if (!conns[i].used) { h = i; break; }
    if (h < 0) return -1;
    struct tcp_conn *c = &conns[h];
    conn_cero(c);                                                      /* SOMA_1629_ANILLOS */
    c->used = 1; c->state = TCP_LISTEN; c->local_port = port;
    struct tcb *cur = thread_current();
    c->owner_tid = cur ? cur->tid : 0;
    return h;
}

int tcp_accept(int listen_h, uint32_t timeout_ms)
{
    struct tcp_conn *l = get_conn(listen_h);
    if (!l || l->state != TCP_LISTEN) return -1;
    uint64_t start = arch_cycle_counter();
    uint64_t limit = (uint64_t)timeout_ms * TSC_PER_MS;
    while ((arch_cycle_counter() - start) < limit) {
        net_wait_step();
        for (int i = 0; i < TCP_MAX_CONN; ++i) {
            struct tcp_conn *c = &conns[i];
            if (c->used && i != listen_h && c->local_port == l->local_port &&
                (c->state == TCP_ESTABLISHED || c->state == TCP_CLOSE_WAIT)) return i;
        }
        arch_pause();
    }
    return -1;
}

/* SOMA_522_RED_REPOSO: lo mismo que tcp_accept pero sin esperar ni sondear la tarjeta (eso ya lo hace netd): una sola mirada a la
 * tabla. Para quien duerme entre miradas (httpd), sin gastar un milisegundo dando vueltas en cada una. */
int tcp_accept_listo(int listen_h)
{
    struct tcp_conn *l = get_conn(listen_h);
    if (!l || l->state != TCP_LISTEN) return -1;
    for (int i = 0; i < TCP_MAX_CONN; ++i) {
        struct tcp_conn *c = &conns[i];
        if (c->used && i != listen_h && c->local_port == l->local_port &&
            (c->state == TCP_ESTABLISHED || c->state == TCP_CLOSE_WAIT)) return i;
    }
    return -1;
}

int tcp_peer_ip(int h, uint8_t ip[4])                              /* SOMA_197 */
{
    struct tcp_conn *c = get_conn(h);
    if (!c) return -1;
    for (int i = 0; i < 4; i++) ip[i] = c->remote_ip[i];
    return 0;
}

/* PARCHE 133: descarta conexiones atascadas (semiabiertas sin ACK final, cierres que no avanzan, cierre del par sin respuesta de la aplicacion). */
int tcp_reap(void)
{
    int n = 0; uint32_t now = now_ms32();
    for (int i = 0; i < TCP_MAX_CONN; ++i) {
        struct tcp_conn *c = &conns[i];
        if (!c->used || !tcp_should_reap(c->state, now, c->t_ms)) continue;
        if (c->state != TCP_SYN_RCVD) conn_emit(c, TCP_RST | TCP_ACK, c->snd_nxt, 0, 0, 0);
        c->state = TCP_CLOSED; c->used = 0; c->owner_tid = 0;
        stat_reaped++; n++;
    }
    return n;
}

/* se llama con frecuencia desde la espera de red; solo trabaja cada 500 ms */
void tcp_reap_tick(void)
{
    static uint32_t last;
    uint32_t now = now_ms32();
    if ((uint32_t)(now - last) < 500) return;
    last = now;
    tcp_reap();
    anillos_sueltan(now);                          /* SOMA_1629_ANILLOS */
}

/* SOMA_446: lo de la recepcion rapida (para "red"), desde el arranque: segmentos fuera de orden, repetidos, reenvios rapidos, y de las
 * conexiones abiertas, cuantas llevaban escala de ventana (ventana de 1 MiB) y SACK */
void tcp_get_stats2(uint32_t *ooo, uint32_t *dup, uint32_t *fastrx, uint32_t *conns_n, uint32_t *ws, uint32_t *sack)
{
    if (ooo) *ooo = stat_ooo;
    if (dup) *dup = stat_dup;
    if (fastrx) *fastrx = stat_fastrx;
    if (conns_n) *conns_n = stat_conns;
    if (ws) *ws = stat_ws;
    if (sack) *sack = stat_sack;
}
void tcp_get_stats(uint32_t *reaped, uint32_t *syn_dropped, int *halfopen, int *in_use)
{
    int h = 0, u = 0;
    for (int i = 0; i < TCP_MAX_CONN; ++i) if (conns[i].used) { u++; if (conns[i].state == TCP_SYN_RCVD) h++; }
    if (reaped) *reaped = stat_reaped;
    if (syn_dropped) *syn_dropped = stat_syn_dropped;
    if (halfopen) *halfopen = h;
    if (in_use) *in_use = u;
}
